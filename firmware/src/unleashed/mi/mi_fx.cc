/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * C++ bridge for Mutable Instruments Clouds, Beads, and Warps (MIT, Emilie Gillet)
 * plus Wave 3 C++17 OSS DSP:
 *   - Signalsmith 8x8 Hadamard/Householder True-Stereo FDN Reverb @ 44.1 kHz
 *   - Signalsmith RealFFT Partitioned Uniform Convolution (IT_CONVL)
 *   - chowdsp_wdf 12AX7 Triode Class-A Wave-Digital Tube Stage (IT_NNTUBE)
 *   - Direct Float32 MI FX entrypoints (Clouds / Beads / Warps / Vocoder) */
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif
#include "mi_fx.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <new>
#include <string.h>
#include <vector>

#include "clouds/dsp/granular_processor.h"
#include "beads/dsp/processor.h"
#include "beads/dsp/synth.h"
#include "warps/dsp/modulator.h"
#include "stmlib/dsp/units.h"

#include "../../../../third_party/signalsmith-dsp/delay.h"
#include "../../../../third_party/signalsmith-dsp/filters.h"
#include "../../../../third_party/signalsmith-dsp/fft.h"
#include "../../../../third_party/signalsmith-dsp/mix.h"
#include "../../../../third_party/chowdsp_wdf/single_include/chowdsp_wdf/chowdsp_wdf.h"

static inline float mi_clampf(float x, float lo, float hi) {
  return x < lo ? lo : (x > hi ? hi : x);
}

static inline int32_t mi_clamp32(int32_t x, int32_t lo, int32_t hi) {
  return x < lo ? lo : (x > hi ? hi : x);
}

/* ============================================================================
 * 1. Mutable Instruments CLOUDS (4 modes: Granular / Stretch / Looper / Spectral)
 * ============================================================================ */
static uint8_t cld_large_buf[118784];
static uint8_t cld_small_buf[65536 - 128];
static clouds::GranularProcessor cld_proc;
static uint8_t cld_ready = 0;

extern "C" void mi_cld_init(void) {
  memset(cld_large_buf, 0, sizeof(cld_large_buf));
  memset(cld_small_buf, 0, sizeof(cld_small_buf));
  cld_proc.Init(cld_large_buf, sizeof(cld_large_buf),
                cld_small_buf, sizeof(cld_small_buf));
  cld_proc.set_playback_mode(clouds::PLAYBACK_MODE_GRANULAR);
  cld_proc.set_quality(0); /* Stereo 16-bit */
  cld_proc.Prepare();
  cld_ready = 1;
}

extern "C" void mi_cld_clear(void) {
  if (cld_ready) {
    cld_ready = 0;
  }
}

extern "C" void mi_cld_process(int32_t mode, const int32_t *in_mono,
                               int32_t *wet_mid, int32_t *wet_side, uint32_t n,
                               float pos, float size, float pitch_st,
                               float density, float texture, float feedback,
                               float reverb, int32_t freeze) {
  if (!cld_ready) {
    mi_cld_init();
  }
  clouds::PlaybackMode pm = static_cast<clouds::PlaybackMode>(
      mode < 0 ? 0 : (mode > 3 ? 3 : mode));
  if (cld_proc.playback_mode() != pm) {
    cld_proc.set_playback_mode(pm);
    cld_proc.Prepare();
  }

  clouds::Parameters *p = cld_proc.mutable_parameters();
  p->position = mi_clampf(pos, 0.0f, 1.0f);
  p->size = mi_clampf(size, 0.0f, 1.0f);
  p->pitch = mi_clampf(pitch_st, -24.0f, 24.0f);
  p->density = mi_clampf(density, 0.0f, 1.0f);
  p->texture = mi_clampf(texture, 0.0f, 1.0f);
  p->dry_wet = 1.0f; /* 100% wet send bus */
  p->stereo_spread = 0.72f;
  p->feedback = mi_clampf(feedback, 0.0f, 0.92f);
  p->reverb = mi_clampf(reverb, 0.0f, 1.0f);
  p->freeze = (freeze != 0);
  p->trigger = false;
  p->gate = false;
  p->granular.stereo_spread = 0.75f;

  uint32_t off = 0;
  while (off < n) {
    uint32_t chunk = n - off;
    if (chunk > 32u) chunk = 32u;
    clouds::ShortFrame in_f[32];
    clouds::ShortFrame out_f[32];
    for (uint32_t i = 0; i < chunk; ++i) {
      /* Scale Felucca send bus cleanly into Q15 with headroom */
      int32_t s = mi_clamp32(in_mono[off + i] >> 1, -32767, 32767);
      in_f[i].l = static_cast<short>(s);
      in_f[i].r = static_cast<short>(s);
    }
    cld_proc.Process(in_f, out_f, chunk);
    cld_proc.Prepare();
    for (uint32_t i = 0; i < chunk; ++i) {
      int32_t l = static_cast<int32_t>(out_f[i].l);
      int32_t r = static_cast<int32_t>(out_f[i].r);
      wet_mid[off + i] += (l + r) >> 1;
      wet_side[off + i] = (l - r) >> 1;
    }
    off += chunk;
  }
}

/* ============================================================================
 * 2. Mutable Instruments BEADS (4 media: Dirty Tape / Clean Tape / Vintage / Digital)
 * ============================================================================ */
static uint8_t bds_delay_1[512 * 1024];
static uint8_t bds_delay_2[256 * 1024];
static uint16_t bds_rev_buf[32768];
static beads::Processor bds_proc;
static uint8_t bds_ready = 0;
static int32_t bds_cur_media = -1;

extern "C" void mi_bds_init(void) {
  memset(bds_delay_1, 0, sizeof(bds_delay_1));
  memset(bds_delay_2, 0, sizeof(bds_delay_2));
  memset(bds_rev_buf, 0, sizeof(bds_rev_buf));
  uint8_t *bufs[3] = {
    bds_delay_1,
    bds_delay_1 + (256 * 1024),
    bds_delay_2
  };
  bds_proc.Init(bufs, bds_rev_buf);
  bds_proc.Configure(beads::Processor::MEDIA_DIGITAL, false);
  bds_cur_media = 3;
  bds_ready = 1;
}

extern "C" void mi_bds_clear(void) {
  if (bds_ready) {
    bds_ready = 0;
    bds_cur_media = -1;
  }
}

extern "C" void mi_bds_process(int32_t media, const int32_t *in_mono,
                               int32_t *wet_mid, int32_t *wet_side, uint32_t n,
                               float time_pos, float size, float shape,
                               float pitch_st, float density, float feedback,
                               float reverb, float rnd_spread, int32_t freeze) {
  if (!bds_ready) {
    mi_bds_init();
  }
  int32_t m = media < 0 ? 0 : (media > 3 ? 3 : media);
  if (m != bds_cur_media) {
    bds_proc.Configure(static_cast<beads::Processor::Media>(m), false);
    bds_cur_media = m;
  }

  beads::Parameters p;
  p.time.base = mi_clampf(time_pos, 0.0f, 1.0f);
  p.time.attenuverter = mi_clampf(rnd_spread * 0.45f, 0.0f, 0.85f);
  p.time.cv = 0.0f;
  p.time.has_cv = false;

  p.size.base = mi_clampf(size, 0.0f, 1.0f);
  p.size.attenuverter = mi_clampf(rnd_spread * 0.25f, 0.0f, 0.5f);
  p.size.cv = 0.0f;
  p.size.has_cv = false;

  p.shape.base = mi_clampf(shape, 0.0f, 1.0f);
  p.shape.attenuverter = 0.0f;
  p.shape.cv = 0.0f;
  p.shape.has_cv = false;

  p.pitch.base = mi_clampf(pitch_st, -24.0f, 24.0f);
  p.pitch.attenuverter = 0.0f;
  p.pitch.cv = 0.0f;
  p.pitch.has_cv = false;
  p.monophonic_mode = false;

  beads::ModulatedParameter dens;
  dens.base = mi_clampf(density, 0.0f, 1.0f);
  dens.cv = 0.0f;

  beads::Processor::MixParameters mp;
  mp.feedback = mi_clampf(feedback, 0.0f, 0.92f);
  mp.dry_wet = 1.0f; /* 100% wet send bus */
  mp.reverb_amount = mi_clampf(reverb, 0.0f, 1.0f);
  mp.output_gate = false;

  uint32_t off = 0;
  while (off < n) {
    uint32_t chunk = n - off;
    if (chunk > 32u) chunk = 32u;
    beads::FloatFrame in_f[32];
    beads::FloatFrame out_f[32];
    bool frz[32];
    for (uint32_t i = 0; i < chunk; ++i) {
      float s = mi_clampf(static_cast<float>(in_mono[off + i]) * (1.0f / 42000.0f), -1.0f, 1.0f);
      in_f[i].l = s;
      in_f[i].r = s;
      frz[i] = (freeze != 0);
    }
    bds_proc.Process(
        beads::SEED_BUTTON_STATE_LOCKED,
        NULL,
        frz,
        dens,
        p,
        mp,
        in_f,
        out_f,
        chunk);
    float out_gain = (m == 0) ? 31000.0f : 24000.0f;
    for (uint32_t i = 0; i < chunk; ++i) {
      int32_t l = mi_clamp32(static_cast<int32_t>(out_f[i].l * out_gain), -32767, 32767);
      int32_t r = mi_clamp32(static_cast<int32_t>(out_f[i].r * out_gain), -32767, 32767);
      wet_mid[off + i] += (l + r) >> 1;
      wet_side[off + i] = (l - r) >> 1;
    }
    off += chunk;
  }
}

/* ============================================================================
 * 3. Mutable Instruments WARPS (per-track Xmod + 20-Band Vocoder + Freq Shifter)
 * ============================================================================ */
static warps::Modulator wrp_mod[12];
static uint8_t wrp_init_flag[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

extern "C" void mi_wrp_reset(uint32_t ti) {
  if (ti >= 12u) return;
  wrp_mod[ti].Init(44100.0f);
  wrp_init_flag[ti] = 1;
}

extern "C" void mi_wrp_process(uint32_t ti, int32_t easter_egg, const int32_t *in_mono,
                               int32_t *out_mid, int32_t *out_side, uint32_t n,
                               float p_a, float p_b, float p_c, float note_midi) {
  if (ti >= 12u) return;
  if (!wrp_init_flag[ti]) {
    mi_wrp_reset(ti);
  }
  warps::Modulator &mod = wrp_mod[ti];
  warps::Parameters *p = mod.mutable_parameters();

  if (easter_egg) {
    mod.set_easter_egg(true);
    p->carrier_shape = 1; /* Internal quadrature oscillator shifts incoming track */
    p->frequency_shift_pot = mi_clampf(p_a, 0.0f, 1.0f);
    p->frequency_shift_cv = 0.0f;
    p->phase_shift = 0.0f;
    p->modulation_parameter = mi_clampf(p_b, 0.0f, 1.0f); /* Up/Down sideband mix */
    p->channel_drive[0] = mi_clampf(p_c * 0.85f, 0.0f, 0.90f); /* Feedback */
    p->channel_drive[1] = 1.0f; /* 100% wet (Felucca P_IMIX handles dry/wet) */
  } else {
    mod.set_easter_egg(false);
    p->modulation_algorithm = mi_clampf(p_a, 0.0f, 1.0f);
    p->modulation_parameter = mi_clampf(p_b, 0.0f, 1.0f);
    int32_t cs = static_cast<int32_t>(mi_clampf(p_c, 0.0f, 0.999f) * 4.0f);
    /* In Vocoder region (algo >= 0.72), always engage an internal carrier (Saw/Pulse/Noise)
     * if user left CARR at 0 so the 20-band vocoder works immediately! */
    if (p->modulation_algorithm >= 0.72f && cs == 0) {
      cs = 1;
    }
    p->carrier_shape = cs;
    p->channel_drive[0] = 0.75f;
    p->channel_drive[1] = 0.75f;
    p->note = mi_clampf(note_midi, 24.0f, 96.0f);
  }

  uint32_t off = 0;
  while (off < n) {
    uint32_t chunk = n - off;
    if (chunk > 32u) chunk = 32u;
    warps::ShortFrame in_f[32];
    warps::ShortFrame out_f[32];
    for (uint32_t i = 0; i < chunk; ++i) {
      int32_t s = mi_clamp32(in_mono[off + i], -32767, 32767);
      if (easter_egg) {
        /* Easter egg adds in.l + in.r when carrier_shape != 0, so put half on each */
        int32_t h = s >> 1;
        in_f[i].l = static_cast<short>(h);
        in_f[i].r = static_cast<short>(h);
      } else {
        /* Channel 0 = carrier (or self-mod / FM input when internal carrier active),
         * Channel 1 = modulator (the track signal) */
        in_f[i].l = (p->carrier_shape == 0) ? static_cast<short>(s) : static_cast<short>(s >> 3);
        in_f[i].r = static_cast<short>(s);
      }
    }
    mod.Process(in_f, out_f, chunk);
    for (uint32_t i = 0; i < chunk; ++i) {
      int32_t l = static_cast<int32_t>(out_f[i].l);
      int32_t r = static_cast<int32_t>(out_f[i].r);
      if (easter_egg) {
        out_mid[off + i] = (l + r) >> 1;
        out_side[off + i] = (l - r) >> 1;
      } else {
        out_mid[off + i] = l;
        out_side[off + i] = (l - r) >> 2;
      }
    }
    off += chunk;
  }
}

#define MI_NTRK 8u

/* Dedicated 20-Band Vocoder instances with true dual-input carrier & modulator */
static warps::Modulator wrp_voc[MI_NTRK];
static uint8_t wrp_voc_ready[MI_NTRK] = {0};
static uint8_t wrp_voc_dirty[MI_NTRK] = {0};

extern "C" void mi_wrp_vocoder_reset(uint32_t ti) {
  if (ti >= MI_NTRK) return;
  wrp_voc[ti].Init(44100.0f);
  wrp_voc_ready[ti] = 1;
  wrp_voc_dirty[ti] = 1;
}

extern "C" void mi_wrp_vocoder(uint32_t ti, const int32_t *carrier, const int32_t *modulator,
                               int32_t *out_l, int32_t *out_r, uint32_t n,
                               float release01, float formant01, float mod_gain, float car_gain) {
  if (ti >= MI_NTRK) return;
  if (!wrp_voc_ready[ti]) {
    mi_wrp_vocoder_reset(ti);
  }
  warps::Modulator &mod = wrp_voc[ti];
  warps::Parameters *p = mod.mutable_parameters();
  mod.set_easter_egg(false);
  p->carrier_shape = 0; /* External Carrier = in_f.l, External Modulator = in_f.r */
  p->modulation_algorithm = 0.76f + 0.23f * mi_clampf(release01, 0.0f, 1.0f);
  p->modulation_parameter = mi_clampf(formant01, 0.0f, 1.0f);
  p->channel_drive[0] = mi_clampf(car_gain, 0.0f, 1.0f);
  p->channel_drive[1] = mi_clampf(mod_gain, 0.0f, 1.0f);
  p->note = 60.0f;

  uint32_t off = 0;
  while (off < n) {
    uint32_t chunk = n - off;
    if (chunk > 32u) chunk = 32u;
    warps::ShortFrame in_f[32];
    warps::ShortFrame out_f[32];
    for (uint32_t i = 0; i < chunk; ++i) {
      in_f[i].l = static_cast<short>(mi_clamp32(carrier[off + i], -32767, 32767));
      in_f[i].r = static_cast<short>(mi_clamp32(modulator[off + i], -32767, 32767));
    }
    mod.Process(in_f, out_f, chunk);
    for (uint32_t i = 0; i < chunk; ++i) {
      int32_t l = static_cast<int32_t>(out_f[i].l);
      int32_t r = static_cast<int32_t>(out_f[i].r);
      out_l[off + i] = l;
      out_r[off + i] = (l - r) >> 2;
    }
    off += chunk;
  }
}

/* ============================================================================
 * 4. Mutable Instruments BEADS Hidden Wavetable Granular Synth (#39 BEADS)
 * ============================================================================ */
struct BdsVoiceInst {
  beads::WavetableVoice voice;
  beads::WavetableGranularPlayer grains;
  beads::TriggerGenerator trig;
};
static_assert(sizeof(BdsVoiceInst) <= MI_BSV_STRIDE, "MI_BSV_STRIDE too small for BdsVoiceInst");

static beads::Reverb bsv_rev[MI_NTRK];
static beads::Limiter bsv_lim[MI_NTRK];
static uint16_t bsv_rev_buf[MI_NTRK][32768];
static uint8_t bsv_rev_ready[MI_NTRK] = {0};

extern "C" void mi_bsv_init(void *mem) {
  BdsVoiceInst *v = new (mem) BdsVoiceInst();
  v->voice.Init(44100.0f);
  v->grains.Init(44100.0f);
  v->trig.Init(44100.0f);
}

extern "C" void mi_bsv_render(void *mem, int32_t bank, int32_t res_mode,
                              float note_midi, float wave_pos, float g_size,
                              float g_shape, float g_dens, float g_wet,
                              int32_t freeze, float *out_l, float *out_r, uint32_t n) {
  BdsVoiceInst *v = static_cast<BdsVoiceInst *>(mem);
  static const int cont_shift[4] = { 4, 16, 7, 16 };
  static const int grain_shift[4] = { 4, 6, 7, 16 };
  int b = bank < 0 ? 0 : (bank >= static_cast<int>(beads::kNumBanks) ? static_cast<int>(beads::kNumBanks) - 1 : bank);
  int rm = res_mode < 0 ? 0 : (res_mode > 3 ? 3 : res_mode);

  /* kWavetableRootNote = 130.81 Hz = MIDI 48 (C3) */
  beads::Parameters p;
  p.time.base = mi_clampf(wave_pos, 0.0f, 1.0f);
  p.time.attenuverter = 0.08f;
  p.time.cv = 0.0f;
  p.time.has_cv = false;

  p.size.base = mi_clampf(g_size, 0.0f, 0.95f);
  p.size.attenuverter = 0.0f;
  p.size.cv = 0.0f;
  p.size.has_cv = false;

  p.shape.base = mi_clampf(g_shape, 0.0f, 1.0f);
  p.shape.attenuverter = 0.0f;
  p.shape.cv = 0.0f;
  p.shape.has_cv = false;

  p.pitch.base = mi_clampf(note_midi - 48.0f, -36.0f, 60.0f);
  p.pitch.attenuverter = 0.0f;
  p.pitch.cv = 0.0f;
  p.pitch.has_cv = false;
  p.monophonic_mode = false;

  float dry_w = (1.0f - g_wet) * (1.0f + g_wet) * 0.55f;
  float wet_w = g_wet * (2.0f - g_wet) * 0.95f;

  uint32_t off = 0;
  while (off < n) {
    uint32_t chunk = n - off;
    if (chunk > 32u) chunk = 32u;
    beads::FloatFrame buf[32];
    beads::TriggerGenerator::Output trigs[32];
    bool frz[32];
    for (uint32_t i = 0; i < chunk; ++i) {
      buf[i].l = 0.0f;
      buf[i].r = 0.0f;
      frz[i] = (freeze != 0);
    }
    v->voice.Render(b, cont_shift[rm], frz, p, buf, chunk);
    if (g_wet > 0.01f) {
      v->trig.Render(beads::SEED_BUTTON_STATE_LOCKED, NULL,
                     mi_clampf(g_dens, 0.0f, 1.0f), 0.0f, 0.0f, trigs, chunk);
      for (uint32_t i = 0; i < chunk; ++i) {
        beads::FloatFrame w;
        w.l = 0.0f;
        w.r = 0.0f;
        v->grains.Render(b, grain_shift[rm], trigs[i], frz[i], p, &w);
        out_l[off + i] = buf[i].l * dry_w + w.l * wet_w;
        out_r[off + i] = buf[i].r * dry_w + w.r * wet_w;
      }
    } else {
      for (uint32_t i = 0; i < chunk; ++i) {
        out_l[off + i] = buf[i].l * dry_w;
        out_r[off + i] = buf[i].r * dry_w;
      }
    }
    off += chunk;
  }
}

extern "C" void mi_bsv_rev_init(uint32_t part) {
  if (part >= MI_NTRK) return;
  memset(bsv_rev_buf[part], 0, sizeof(bsv_rev_buf[part]));
  bsv_rev[part].Init(bsv_rev_buf[part], 44100.0f);
  bsv_lim[part].Init(1.0f / (44100.0f * 6.0f), 0.9f);
  bsv_rev_ready[part] = 1;
}

extern "C" void mi_bsv_rev_process(uint32_t part, float rev_amt,
                                   float *io_l, float *io_r, uint32_t n) {
  if (part >= MI_NTRK) return;
  if (!bsv_rev_ready[part]) {
    mi_bsv_rev_init(part);
  }
  float rv = mi_clampf(rev_amt, 0.0f, 1.0f);
  bsv_rev[part].set_mix(rv * rv * 0.8f);
  bsv_rev[part].set_time(0.32f + 0.60f * rv * rv * rv);
  bsv_rev[part].set_lp(0.62f);

  uint32_t off = 0;
  while (off < n) {
    uint32_t chunk = n - off;
    if (chunk > 32u) chunk = 32u;
    beads::FloatFrame f[32];
    for (uint32_t i = 0; i < chunk; ++i) {
      f[i].l = io_l[off + i];
      f[i].r = io_r[off + i];
    }
    if (rv > 0.005f) {
      bsv_rev[part].Process(f, chunk);
    }
    bsv_lim[part].Process(f, chunk);
    for (uint32_t i = 0; i < chunk; ++i) {
      io_l[off + i] = f[i].l;
      io_r[off + i] = f[i].r;
    }
    off += chunk;
  }
}

/* ============================================================================
 * 5. Wave 3 C++17 OSS DSP: Signalsmith 8x8 FDN, RealFFT Convolution,
 *    chowdsp_wdf 12AX7 Triode WDF, and Direct Float32 MI FX Hooks
 * ============================================================================ */
namespace {

inline float w3_flush(float x) {
  return (std::isfinite(x) && std::fabs(x) >= 1.0e-20f) ? x : 0.0f;
}

inline float w3_soft_knee(float x, float thr = 0.85f) {
  float ax = std::fabs(x);
  if (ax <= thr) return x;
  float excess = ax - thr;
  float comp = thr + (1.0f - thr) * std::tanh(excess / (1.0f - thr));
  return (x < 0.0f) ? -comp : comp;
}

/* ---- 5A. Signalsmith 8x8 Hadamard/Householder True-Stereo FDN Reverb @ 44.1 kHz ---- */
struct W3FdnReverb {
  static constexpr int kLines = 8;
  static constexpr float kFs = 44100.0f;

  signalsmith::delay::Delay<float, signalsmith::delay::InterpolatorLinear> predelay;
  signalsmith::delay::Delay<float, signalsmith::delay::InterpolatorLinear> ap[4];
  signalsmith::delay::Delay<float, signalsmith::delay::InterpolatorCubic> lines[kLines];
  signalsmith::delay::Delay<float, signalsmith::delay::InterpolatorCubic> shim_buf;
  signalsmith::filters::BiquadStatic<float> in_hpf;
  signalsmith::filters::BiquadStatic<float> shim_hpf;

  float lp[kLines] = {};
  float lfo_ph[kLines] = {};
  float shim_ph = 0.0f;
  float cloud_ph = 0.0f;
  float ap_g[4] = {0.72f, 0.72f, 0.625f, 0.625f};
  bool ready = false;

  void init() {
    predelay.resize(4800);
    static const int kApLens[4] = {113, 167, 241, 337};
    for (int i = 0; i < 4; ++i) {
      ap[i].resize(kApLens[i] + 16);
    }
    for (int k = 0; k < kLines; ++k) {
      lines[k].resize(9600);
      lp[k] = 0.0f;
      lfo_ph[k] = static_cast<float>(k) * (2.0f * static_cast<float>(M_PI) / static_cast<float>(kLines));
    }
    shim_buf.resize(8192);
    in_hpf.highpass(95.0 / static_cast<double>(kFs));
    shim_hpf.highpass(130.0 / static_cast<double>(kFs));
    shim_ph = 0.0f;
    cloud_ph = 0.0f;
    ready = true;
  }

  void process(uint32_t mode, const float *in_mono, float *wet_m, float *wet_s,
               uint32_t n, float decay, float damp, float mod, float size, float pre_ms) {
    if (!ready) init();
    if (!in_mono || !wet_m || !wet_s || n == 0u) return;

    const float dec01 = mi_clampf(decay, 0.0f, 1.0f);
    const float dmp01 = mi_clampf(damp, 0.0f, 1.0f);
    const float mod01 = mi_clampf(mod, 0.0f, 1.0f);
    const float sz01 = mi_clampf(size, 0.05f, 1.5f);
    const float pre_samp = mi_clampf(pre_ms * (kFs * 0.001f), 0.0f, 4410.0f);

    /* Base mutually prime FDN lengths @ 44.1 kHz (30..115 ms scaled by size) */
    static const float kBaseLen[kLines] = {
      1361.0f, 1571.0f, 1811.0f, 2089.0f, 2399.0f, 2749.0f, 3137.0f, 3583.0f
    };
    static const float kPlateLen[kLines] = {
      887.0f, 1031.0f, 1193.0f, 1381.0f, 1597.0f, 1847.0f, 2129.0f, 2447.0f
    };
    static const float kLfoHz[kLines] = {
      0.53f, 0.61f, 0.71f, 0.83f, 0.91f, 1.03f, 1.13f, 1.27f
    };
    static const int kApLens[4] = {113, 167, 241, 337};

    const bool is_plate = (mode == 1u);
    const bool is_shimmer = (mode == 2u);
    const bool is_cloud = (mode == 3u);
    const float size_scale = (is_plate ? 0.65f : 0.55f) + 0.75f * sz01;

    /* RT60 from 0.45 s .. 24 s (+ near-freeze at dec01 >= 0.99) */
    float rt60 = 0.45f * std::pow(2.0f, dec01 * 5.2f);
    if (dec01 >= 0.985f) rt60 = 42.0f;

    float dly_len[kLines];
    float line_gain[kLines];
    float damp_k[kLines];
    const float d_base = 0.08f + dmp01 * 0.72f;
    for (int k = 0; k < kLines; ++k) {
      float base = (is_plate ? kPlateLen[k] : kBaseLen[k]) * size_scale;
      dly_len[k] = mi_clampf(base, 64.0f, 8800.0f);
      float g = std::pow(10.0f, (-3.0f * dly_len[k]) / (kFs * rt60));
      line_gain[k] = mi_clampf(g, 0.1f, 0.996f);
      /* Length-proportional Jot damping */
      float ratio = dly_len[k] / 2200.0f;
      damp_k[k] = mi_clampf(1.0f - std::pow(1.0f - d_base, ratio), 0.03f, 0.92f);
    }

    const float mod_depth = (is_plate ? 5.5f : 11.0f) * mod01;
    const float ap_k = is_plate ? 0.70f : 0.65f;
    float dly_inc[kLines];
    for (int k = 0; k < kLines; ++k) {
      dly_inc[k] = 2.0f * static_cast<float>(M_PI) * kLfoHz[k] / kFs;
    }

    const float shim_mix = is_shimmer ? (0.30f + 0.42f * dec01) : (is_cloud ? (0.24f + 0.34f * dec01) : 0.0f);
    constexpr float kGrainLen = 2048.0f;
    const float shim_step = 1.0f / kGrainLen;

    for (uint32_t i = 0u; i < n; ++i) {
      float x = in_hpf(in_mono[i]);
      predelay.write(x);
      float xd = (pre_samp > 1.0f) ? predelay.read(pre_samp) : x;

      /* 4-stage series Schroeder allpass input diffuser */
      for (int a = 0; a < 4; ++a) {
        float buf_out = ap[a].read(static_cast<float>(kApLens[a]));
        float v = xd + ap_k * buf_out;
        ap[a].write(w3_soft_knee(v, 0.92f));
        xd = buf_out - ap_k * v;
      }

      /* Read & damp all 8 modulated delay lines */
      std::array<float, kLines> y{};
      for (int k = 0; k < kLines; ++k) {
        lfo_ph[k] += dly_inc[k];
        if (lfo_ph[k] >= 2.0f * static_cast<float>(M_PI)) {
          lfo_ph[k] -= 2.0f * static_cast<float>(M_PI);
        }
        float tap = dly_len[k] + mod_depth * (0.5f + 0.5f * std::sin(lfo_ph[k]));
        float raw = lines[k].read(tap);
        lp[k] += damp_k[k] * (raw - lp[k]);
        y[k] = lp[k] * line_gain[k];
      }

      /* True-stereo decorrelated output tap matrix + gentle diffused early presence (-3.5 dB rebalance) */
      float out_l = (y[0] - y[2] + y[4] - y[6]) * 0.38f + xd * 0.09f;
      float out_r = (y[1] - y[3] + y[5] - y[7]) * 0.38f - xd * 0.09f;

      /* Optional Shimmer (+12 st) / Cloud (+12 st + -12 st) grain feedback */
      float fb_shim_l = 0.0f;
      float fb_shim_r = 0.0f;
      if (is_shimmer || is_cloud) {
        /* Tap full tank energy (0.28 = 0.5 * 0.56) so -3.5 dB wet out rebalance preserves shimmer harmonic bloom */
        float mono_tank = 0.28f * ((y[0] - y[2] + y[4] - y[6]) + (y[1] - y[3] + y[5] - y[7]));
        shim_buf.write(mono_tank);
        float sh_sum = 0.0f;
        for (int g = 0; g < 2; ++g) {
          float ph = shim_ph + static_cast<float>(g) * 0.5f;
          if (ph >= 1.0f) ph -= 1.0f;
          float win = 0.5f - 0.5f * std::cos(2.0f * static_cast<float>(M_PI) * ph);
          float d_rd = 32.0f + (1.0f - ph) * kGrainLen; /* +1 octave read speed 2x */
          sh_sum += shim_buf.read(d_rd) * win;
        }
        if (is_cloud) {
          /* Add sub-octave / fifth grain texture in Cloud mode */
          float ph_sub = cloud_ph;
          float win_sub = 0.5f - 0.5f * std::cos(2.0f * static_cast<float>(M_PI) * ph_sub);
          float d_sub = 32.0f + ph_sub * (kGrainLen * 0.5f);
          sh_sum = 0.68f * sh_sum + 0.42f * shim_buf.read(d_sub) * win_sub;
          cloud_ph += shim_step * 0.5f;
          if (cloud_ph >= 1.0f) cloud_ph -= 1.0f;
        }
        shim_ph += shim_step;
        if (shim_ph >= 1.0f) shim_ph -= 1.0f;
        float sh_clean = shim_hpf(sh_sum) * shim_mix;
        fb_shim_l = sh_clean;
        fb_shim_r = sh_clean * 0.96f;
      }

      /* Orthogonal 8x8 feedback mixing: Householder for Plate, Hadamard for Hall/Shimmer/Cloud */
      std::array<float, kLines> mixed = y;
      if (is_plate) {
        signalsmith::mix::Householder<float, kLines>::inPlace(mixed);
      } else {
        signalsmith::mix::Hadamard<float, kLines>::inPlace(mixed);
      }

      const float in_l = xd * 0.48f + fb_shim_l * 0.45f;
      const float in_r = xd * 0.48f + fb_shim_r * 0.45f;
      for (int k = 0; k < kLines; ++k) {
        float inj = (k & 1) ? -in_r : in_l;
        if (k >= 4) inj = -inj;
        lines[k].write(w3_soft_knee(mixed[k] + inj, 0.95f));
      }

      wet_m[i] = 0.5f * (out_l + out_r);
      wet_s[i] = 0.5f * (out_l - out_r);
    }

    for (int k = 0; k < kLines; ++k) {
      lp[k] = w3_flush(lp[k]);
    }
  }
};

static W3FdnReverb w3_fdn_rev;

static void w3_fdn_rev_f32(uint32_t mode, const float *in_mono, float *wet_m, float *wet_s,
                           uint32_t n, float decay, float damp, float mod, float size, float pre_ms) {
  w3_fdn_rev.process(mode, in_mono, wet_m, wet_s, n, decay, damp, mod, size, pre_ms);
}

/* ---- 5B. Signalsmith RealFFT Zero-Latency Partitioned Uniform Convolution (IT_CONVL) ---- */
struct W3ConvolverBank {
  static constexpr int kBlk = 256;
  static constexpr int kFft = 512;
  static constexpr int kBins = kFft / 2;
  static constexpr int kParts = 20; /* 20 * 256 = 5120 samples (~116 ms @ 44.1 kHz) */
  static constexpr int kIrCount = 8;
  static constexpr int kMaxTracks = 12;

  signalsmith::fft::RealFFT<float> fft{kFft};
  std::vector<float> ir_p0[kIrCount]; /* Time-domain partition 0 (256 taps) for zero latency */
  std::vector<std::vector<std::complex<float>>> ir_spec[kIrCount]; /* Partitions 1..kParts-1 */
  bool irs_built = false;

  struct TrackState {
    std::array<float, kBlk> in_ring{};
    std::array<float, kBlk> fft_blk{};
    std::array<float, kBlk> ola_cur{};
    std::array<float, kBlk> ola_nxt{};
    std::vector<std::vector<std::complex<float>>> fdl;
    std::vector<float> pre_ring;
    signalsmith::filters::BiquadStatic<float> tone_lpf;
    uint32_t in_pos = 0u;
    uint32_t ring_w = 0u;
    uint32_t fdl_w = 0u;
    uint32_t pre_w = 0u;
    float last_tone = -1.0f;
    bool init = false;
  };
  TrackState trk_st[kMaxTracks];

  void build_factory_irs() {
    if (irs_built) return;
    const int total_len = kParts * kBlk;
    std::vector<float> td(total_len, 0.0f);
    std::vector<float> pad(kFft, 0.0f);

    for (int id = 0; id < kIrCount; ++id) {
      std::fill(td.begin(), td.end(), 0.0f);
      uint32_t rng = 0x9E3779B9u ^ (static_cast<uint32_t>(id + 1) * 0x85EBCA6Bu);
      auto next_f = [&]() -> float {
        rng = rng * 1664525u + 1013904223u;
        return static_cast<float>(static_cast<int32_t>(rng >> 8) - 8388608) * (1.0f / 8388608.0f);
      };

      if (id == 0) {
        /* 0: Room (early reflection cluster + short diffuse decay) */
        td[0] = 0.55f;
        static const int kTaps[10] = {17, 43, 79, 131, 197, 271, 359, 467, 613, 787};
        for (int t = 0; t < 10; ++t) {
          td[kTaps[t]] += ((t & 1) ? -0.28f : 0.32f) * std::exp(-static_cast<float>(t) * 0.25f);
        }
        for (int i = 120; i < 2800; ++i) {
          float env = std::exp(-static_cast<float>(i - 120) / 720.0f);
          td[i] += next_f() * env * 0.055f;
        }
      } else if (id == 1) {
        /* 1: Hall (lush rising-then-decaying diffuse bloom) */
        td[0] = 0.28f;
        float lp = 0.0f;
        for (int i = 1; i < total_len; ++i) {
          float rise = 1.0f - std::exp(-static_cast<float>(i) / 380.0f);
          float dec = std::exp(-static_cast<float>(i) / 1650.0f);
          lp += 0.28f * (next_f() - lp);
          td[i] += lp * rise * dec * 0.072f;
        }
      } else if (id == 2) {
        /* 2: Spring (dispersive frequency-swept chirp bounces) */
        td[0] = 0.42f;
        for (int bounce = 0; bounce < 10; ++bounce) {
          int center = 140 + bounce * 380;
          float amp = 0.26f * std::exp(-static_cast<float>(bounce) * 0.24f);
          for (int k = -48; k <= 48; ++k) {
            int idx = center + k;
            if (idx >= 1 && idx < total_len) {
              float t = static_cast<float>(k) / 48.0f;
              float phase = 2.0f * static_cast<float>(M_PI) * (0.04f + 0.14f * (1.0f - t)) * static_cast<float>(k);
              float win = 0.5f * (1.0f + std::cos(static_cast<float>(M_PI) * t));
              td[idx] += amp * win * std::cos(phase);
            }
          }
        }
      } else if (id == 3) {
        /* 3: Plate (dense bright initial transient + smooth metallic shimmer tail) */
        td[0] = 0.48f;
        float hp_prev = 0.0f;
        for (int i = 1; i < total_len; ++i) {
          float nz = next_f();
          float bright = nz - 0.35f * hp_prev;
          hp_prev = nz;
          float env = std::exp(-static_cast<float>(i) / 1400.0f);
          td[i] += bright * env * 0.068f;
        }
      } else if (id == 4) {
        /* 4: Cabinet 4x12 (resonant speaker cone bandpass + woody cab modes) */
        for (int i = 0; i < 384; ++i) {
          float t = static_cast<float>(i) / 44100.0f;
          float env = std::exp(-static_cast<float>(i) / 38.0f);
          float cone = std::sin(2.0f * static_cast<float>(M_PI) * 115.0f * t) * 0.45f
                     + std::sin(2.0f * static_cast<float>(M_PI) * 1850.0f * t) * 0.32f
                     + std::sin(2.0f * static_cast<float>(M_PI) * 3400.0f * t) * 0.18f;
          float air = (i == 0) ? 0.52f : ((i < 64) ? next_f() * 0.14f : 0.0f);
          td[i] = (cone + air) * env;
        }
      } else if (id == 5) {
        /* 5: Acoustic Body (wood Helmholtz + top-plate modal decay) */
        static const float kModes[5] = {108.0f, 214.0f, 412.0f, 780.0f, 1490.0f};
        static const float kAmps[5] = {0.42f, 0.34f, 0.24f, 0.16f, 0.10f};
        td[0] = 0.38f;
        for (int i = 1; i < 1600; ++i) {
          float t = static_cast<float>(i) / 44100.0f;
          float s = 0.0f;
          for (int m = 0; m < 5; ++m) {
            s += kAmps[m] * std::sin(2.0f * static_cast<float>(M_PI) * kModes[m] * t)
                 * std::exp(-static_cast<float>(i) / (420.0f - static_cast<float>(m) * 55.0f));
          }
          td[i] += s * 0.25f;
        }
      } else if (id == 6) {
        /* 6: Space / Vocal Throat (formant modal resonances + cavernous air tail) */
        static const float kFmt[3] = {680.0f, 1180.0f, 2650.0f};
        td[0] = 0.35f;
        for (int i = 1; i < total_len; ++i) {
          float t = static_cast<float>(i) / 44100.0f;
          float f = 0.0f;
          for (int m = 0; m < 3; ++m) {
            f += std::sin(2.0f * static_cast<float>(M_PI) * kFmt[m] * t) * std::exp(-static_cast<float>(i) / 360.0f);
          }
          float space = next_f() * std::exp(-static_cast<float>(i) / 1850.0f) * 0.052f;
          td[i] += f * 0.14f + space;
        }
      } else {
        /* 7: Shimmer / Metallic Comb Space (harmonic octave/fifth shimmer tail) */
        td[0] = 0.34f;
        static const float kShHz[4] = {440.0f, 660.0f, 880.0f, 1320.0f};
        for (int i = 1; i < total_len; ++i) {
          float t = static_cast<float>(i) / 44100.0f;
          float h = 0.0f;
          for (int m = 0; m < 4; ++m) {
            h += std::sin(2.0f * static_cast<float>(M_PI) * kShHz[m] * t) * 0.055f;
          }
          float env = (1.0f - std::exp(-static_cast<float>(i) / 220.0f))
                    * std::exp(-static_cast<float>(i) / 1950.0f);
          td[i] += (h + next_f() * 0.045f) * env;
        }
      }

      /* Normalize IR by both broadband L2 energy and exact FFT peak spectral gain */
      double energy = 0.0;
      for (int i = 0; i < total_len; ++i) {
        double v = static_cast<double>(td[i]);
        energy += v * v;
      }
      constexpr int kNormFft = 8192;
      signalsmith::fft::RealFFT<float> norm_fft(kNormFft);
      std::vector<float> norm_td(kNormFft, 0.0f);
      std::vector<std::complex<float>> norm_fd(kNormFft / 2);
      std::copy(td.begin(), td.begin() + std::min(total_len, kNormFft), norm_td.begin());
      norm_fft.fft(norm_td.data(), norm_fd.data());
      float max_mag = std::max(std::fabs(norm_fd[0].real()), std::fabs(norm_fd[0].imag()));
      for (int b = 1; b < kNormFft / 2; ++b) {
        float m = std::abs(norm_fd[b]);
        if (m > max_mag) max_mag = m;
      }
      float norm_l2 = (energy > 1.0e-8) ? static_cast<float>(0.85 / std::sqrt(energy)) : 1.0f;
      float norm_spec = (max_mag > 1.0e-5f) ? (1.35f / max_mag) : 1.0f;
      float norm = std::min(norm_l2, norm_spec);
      for (int i = 0; i < total_len; ++i) {
        td[i] *= norm;
      }

      ir_p0[id].assign(td.begin(), td.begin() + kBlk);
      ir_spec[id].resize(kParts - 1);
      for (int p = 1; p < kParts; ++p) {
        std::fill(pad.begin(), pad.end(), 0.0f);
        std::copy(td.begin() + p * kBlk, td.begin() + (p + 1) * kBlk, pad.begin());
        ir_spec[id][p - 1].resize(kBins);
        fft.fft(pad.data(), ir_spec[id][p - 1].data());
      }
    }
    irs_built = true;
  }

  void ensure_track(uint32_t ti) {
    TrackState &s = trk_st[ti];
    if (s.init) return;
    s.in_ring.fill(0.0f);
    s.fft_blk.fill(0.0f);
    s.ola_cur.fill(0.0f);
    s.ola_nxt.fill(0.0f);
    s.fdl.assign(kParts - 1, std::vector<std::complex<float>>(kBins, {0.0f, 0.0f}));
    s.pre_ring.assign(4800, 0.0f);
    s.tone_lpf.lowpass(0.25);
    s.in_pos = 0u;
    s.ring_w = 0u;
    s.fdl_w = 0u;
    s.pre_w = 0u;
    s.last_tone = -1.0f;
    s.init = true;
  }

  void process(uint32_t ti, float *buf, uint32_t n, uint32_t ir_id,
               float wet, float pre_ms, float tone) {
    if (!buf || n == 0u) return;
    build_factory_irs();
    const uint32_t slot = ti % static_cast<uint32_t>(kMaxTracks);
    ensure_track(slot);

    TrackState &s = trk_st[slot];
    const uint32_t ir = ir_id % static_cast<uint32_t>(kIrCount);
    const float wet01 = mi_clampf(wet, 0.0f, 1.0f);
    const float tone01 = mi_clampf(tone, 0.0f, 1.0f);
    const uint32_t pre_samp = static_cast<uint32_t>(mi_clampf(pre_ms * 44.1f, 0.0f, 4410.0f));

    if (std::fabs(tone01 - s.last_tone) > 0.005f) {
      /* 1.2 kHz .. 18 kHz Butterworth tone damping */
      double hz = 1200.0 * std::pow(15.0, static_cast<double>(tone01));
      s.tone_lpf.lowpass(hz / 44100.0);
      s.last_tone = tone01;
    }

    const float *p0 = ir_p0[ir].data();
    std::array<float, kFft> fft_in{};
    std::array<float, kFft> ifft_out{};
    std::array<std::complex<float>, kBins> accum{};
    constexpr float kIfftScale = 1.0f / static_cast<float>(kFft);

    for (uint32_t i = 0u; i < n; ++i) {
      const float dry = buf[i];
      s.pre_ring[s.pre_w] = dry;
      const uint32_t rd_pre = (s.pre_w + 4800u - pre_samp) % 4800u;
      const float x = s.pre_ring[rd_pre];
      s.pre_w = (s.pre_w + 1u) % 4800u;

      s.in_ring[s.ring_w] = x;
      s.fft_blk[s.in_pos] = x;

      /* Partition 0 direct time-domain FIR (zero-latency direct reflections) */
      float conv_y = s.ola_cur[s.in_pos];
      uint32_t rp = s.ring_w;
      for (int k = 0; k < kBlk; ++k) {
        conv_y += s.in_ring[rp] * p0[k];
        rp = (rp == 0u) ? static_cast<uint32_t>(kBlk - 1) : (rp - 1u);
      }

      s.ring_w = (s.ring_w + 1u) & static_cast<uint32_t>(kBlk - 1);
      s.in_pos++;

      if (s.in_pos >= static_cast<uint32_t>(kBlk)) {
        s.in_pos = 0u;
        std::copy(s.fft_blk.begin(), s.fft_blk.end(), fft_in.begin());
        std::fill(fft_in.begin() + kBlk, fft_in.end(), 0.0f);
        fft.fft(fft_in.data(), s.fdl[s.fdl_w].data());

        /* Accumulate spectral tail partitions 1..kParts-1 */
        std::fill(accum.begin(), accum.end(), std::complex<float>{0.0f, 0.0f});
        for (int p = 0; p < kParts - 1; ++p) {
          const uint32_t idx = (s.fdl_w + static_cast<uint32_t>(kParts - 1 - p))
                             % static_cast<uint32_t>(kParts - 1);
          const auto &X = s.fdl[idx];
          const auto &H = ir_spec[ir][p];
          /* Bin 0 packs real DC (real) and real Nyquist (imag) in Signalsmith RealFFT */
          accum[0] += std::complex<float>{X[0].real() * H[0].real(), X[0].imag() * H[0].imag()};
          for (int b = 1; b < kBins; ++b) {
            accum[b] += X[b] * H[b];
          }
        }
        fft.ifft(accum.data(), ifft_out.data());
        for (int k = 0; k < kBlk; ++k) {
          s.ola_cur[k] = s.ola_nxt[k] + ifft_out[k] * kIfftScale;
          s.ola_nxt[k] = ifft_out[k + kBlk] * kIfftScale;
        }
        s.fdl_w = (s.fdl_w + 1u) % static_cast<uint32_t>(kParts - 1);
      }

      const float wet_sig = w3_soft_knee(w3_flush(s.tone_lpf(conv_y)), 0.94f);
      buf[i] = dry * (1.0f - wet01) + wet_sig * wet01;
    }
  }
};

static W3ConvolverBank w3_convl_bank;

static void w3_convl_f32(uint32_t ti, float *buf, uint32_t n, uint32_t ir_id,
                         float wet, float pre_ms, float tone) {
  w3_convl_bank.process(ti, buf, n, ir_id, wet, pre_ms, tone);
}

/* ---- 5C. chowdsp_wdf 12AX7 Triode Class-A Wave-Digital Tube Stage (IT_NNTUBE) ---- */
struct W3Triode12AX7Stage {
  static constexpr int kOs = 4;
  static constexpr float kFsOs = 44100.0f * static_cast<float>(kOs);
  static constexpr float kBPlus = 250.0f;

  /* Grid input WDF network: Vin(68k) -- Cin(22nF) || Rleak(1M) -> Grid-Cathode Diode */
  chowdsp::wdft::ResistiveVoltageSourceT<float> vin{68000.0f};
  chowdsp::wdft::CapacitorT<float> c_in{22.0e-9f, kFsOs};
  chowdsp::wdft::ResistorT<float> r_leak{1.0e6f};
  chowdsp::wdft::WDFSeriesT<float, decltype(vin), decltype(c_in)> s_in{vin, c_in};
  chowdsp::wdft::WDFParallelT<float, decltype(s_in), decltype(r_leak)> p_grid{s_in, r_leak};
  chowdsp::wdft::DiodeT<float, decltype(p_grid)> grid_diode{p_grid, 2.5e-9f, 25.85e-3f, 1.0f};

  /* Plate & Cathode WDF network: Vbb(100k plate load) -- (Rk 1.5k || Ck 25uF) -> Koren 12AX7 Root */
  chowdsp::wdft::ResistiveVoltageSourceT<float> vbb{100000.0f};
  chowdsp::wdft::ResistorCapacitorParallelT<float> rk_ck{1500.0f, 25.0e-6f, kFsOs};
  chowdsp::wdft::WDFSeriesT<float, decltype(vbb), decltype(rk_ck)> s_pk{vbb, rk_ck};

  signalsmith::filters::BiquadStatic<float> aa_up;
  signalsmith::filters::BiquadStatic<float> aa_dn;
  signalsmith::filters::BiquadStatic<float> tone_lpf;

  float vpk_guess = 165.0f;
  float dc_x = 0.0f;
  float dc_y = 0.0f;
  float vp_quiescent = 175.0f;
  float last_tone = -1.0f;
  bool init = false;

  /* Norman Koren 12AX7 triode plate current Ip(Vpk, Vgk) and dIp/dVpk */
  static inline void koren_12ax7(float vpk, float vgk, float &ip, float &dip_dvpk) {
    constexpr float kMu = 100.0f;
    constexpr float kKp = 600.0f;
    constexpr float kKvb = 300.0f;
    constexpr float kKg1 = 780.0f;
    constexpr float kEx = 1.4f;

    float v_clamped = std::max(0.0f, vpk);
    float sq = std::sqrt(kKvb + v_clamped * v_clamped);
    float arg = kKp * ((1.0f / kMu) + (vgk / sq));
    float soft, dsoft_darg;
    if (arg > 20.0f) {
      soft = arg;
      dsoft_darg = 1.0f;
    } else if (arg < -20.0f) {
      soft = 0.0f;
      dsoft_darg = 0.0f;
    } else {
      float ex = std::exp(arg);
      soft = std::log1p(ex);
      dsoft_darg = ex / (1.0f + ex);
    }

    float e1 = (v_clamped / kKp) * soft;
    if (e1 <= 1.0e-7f) {
      ip = 0.0f;
      dip_dvpk = 0.0f;
      return;
    }

    float de1_dvpk = (soft / kKp) - (v_clamped * v_clamped * vgk * dsoft_darg) / (sq * sq * sq);
    if (de1_dvpk < 0.0f) de1_dvpk = 0.0f;
    float pow_m1 = std::pow(e1, kEx - 1.0f);
    ip = (e1 * pow_m1) / kKg1;
    dip_dvpk = (kEx * pow_m1 * de1_dvpk) / kKg1;
  }

  void reset() {
    c_in.reset();
    rk_ck.reset();
    vbb.setVoltage(-kBPlus); /* Polarity aligns S_pk open-circuit voltage to +BPlus - Vk */
    aa_up.lowpass(19000.0 / static_cast<double>(kFsOs));
    aa_dn.lowpass(19000.0 / static_cast<double>(kFsOs));
    tone_lpf.lowpass(14000.0 / 44100.0);
    vpk_guess = 165.0f;
    dc_x = 0.0f;
    dc_y = 0.0f;
    last_tone = -1.0f;

    /* Warm up DC bias point silently so the first real sample has zero startup thump */
    for (int i = 0; i < 256; ++i) {
      vp_quiescent = step_os(0.0f, -1.2f);
    }
    dc_x = vp_quiescent;
    dc_y = 0.0f;
    init = true;
  }

  inline float step_os(float v_in, float v_bias) {
    /* 1. Grid WDF tree with grid-cathode diode conduction */
    vin.setVoltage(v_in);
    float a_grid = p_grid.reflected();
    grid_diode.incident(a_grid);
    float b_grid = grid_diode.reflected();
    p_grid.incident(b_grid);
    float vg_ac = 0.5f * (a_grid + b_grid);

    /* 2. Plate-Cathode WDF scattering + damped Newton-Raphson for 12AX7 */
    float a_pk = s_pk.reflected();
    float r0 = s_pk.wdf.R;
    float vk = 0.5f * (rk_ck.wdf.a + rk_ck.wdf.b);
    float vgk = (vg_ac + v_bias) - vk;

    float vpk = mi_clampf(vpk_guess, 0.0f, 340.0f);
    float ip = 0.0f, dip = 0.0f;
    for (int it = 0; it < 5; ++it) {
      koren_12ax7(vpk, vgk, ip, dip);
      float f = vpk - a_pk + r0 * ip;
      float df = 1.0f + r0 * dip;
      float dv = f / std::max(df, 1.0f);
      vpk = mi_clampf(vpk - dv, 0.0f, 340.0f);
      if (std::fabs(dv) < 1.0e-3f) break;
    }
    koren_12ax7(vpk, vgk, ip, dip);
    vpk_guess = vpk;

    float b_pk = 2.0f * vpk - a_pk;
    s_pk.incident(b_pk);

    /* Plate voltage Vp = B+ - Ip * Rp */
    return kBPlus - ip * 100000.0f;
  }

  void process(float *buf, uint32_t n, float drive, float bias, float tone) {
    if (!init) reset();
    if (!buf || n == 0u) return;

    const float drv = (drive <= 1.0f)
        ? (1.0f + std::max(0.0f, drive) * 5.0f)
        : mi_clampf(drive, 0.5f, 8.0f);
    const float v_bias = -1.35f + mi_clampf(bias, -1.0f, 1.0f) * 1.15f;
    const float tone01 = mi_clampf(tone, 0.0f, 1.0f);
    if (std::fabs(tone01 - last_tone) > 0.005f) {
      double hz = 1600.0 * std::pow(11.0, static_cast<double>(tone01));
      tone_lpf.lowpass(hz / 44100.0);
      last_tone = tone01;
    }

    /* Map unity audio [-1..1] to 12AX7 grid swing (~2.4 V * drive) and normalize plate output */
    const float in_scale = 2.4f * drv;
    const float out_norm = (1.0f / 68.0f) / (0.65f + 0.35f * drv);

    for (uint32_t i = 0u; i < n; ++i) {
      float x = mi_clampf(buf[i], -4.0f, 4.0f) * in_scale;
      float y_dn = 0.0f;
      for (int os = 0; os < kOs; ++os) {
        float x_os = aa_up((os == 0) ? (x * static_cast<float>(kOs)) : 0.0f);
        float vp = step_os(x_os, v_bias);
        y_dn = aa_dn(vp);
      }
      /* Phase-invert plate (common-cathode) + AC coupling DC block (~15 Hz) */
      float ac = -(y_dn - dc_x) + 0.9978f * dc_y;
      dc_x = y_dn;
      dc_y = ac;
      float out_v = tone_lpf(ac * out_norm);
      buf[i] = w3_flush(w3_soft_knee(out_v, 0.92f));
    }
    dc_y = w3_flush(dc_y);
  }
};

static W3Triode12AX7Stage w3_tube_stages[12];

static void w3_wdf_tube_f32(uint32_t ti, float *buf, uint32_t n,
                            float drive, float bias, float tone) {
  w3_tube_stages[ti % 12u].process(buf, n, drive, bias, tone);
}

/* ---- 5D. Direct Float32 Mutable Instruments Clouds / Beads / Warps / Vocoder ---- */
static void w3_cld_f32(int32_t mode, const float *in_mono, float *wet_m, float *wet_s, uint32_t n,
                       float pos, float size, float pitch_st, float density,
                       float texture, float feedback, float reverb, int32_t freeze) {
  if (!in_mono || !wet_m || !wet_s || n == 0u) return;
  if (!cld_ready) {
    mi_cld_init();
  }
  clouds::PlaybackMode pm = static_cast<clouds::PlaybackMode>(
      mode < 0 ? 0 : (mode > 3 ? 3 : mode));
  if (cld_proc.playback_mode() != pm) {
    cld_proc.set_playback_mode(pm);
    cld_proc.Prepare();
  }

  clouds::Parameters *p = cld_proc.mutable_parameters();
  p->position = mi_clampf(pos, 0.0f, 1.0f);
  p->size = mi_clampf(size, 0.0f, 1.0f);
  p->pitch = mi_clampf(pitch_st, -24.0f, 24.0f);
  p->density = mi_clampf(density, 0.0f, 1.0f);
  p->texture = mi_clampf(texture, 0.0f, 1.0f);
  p->dry_wet = 1.0f;
  p->stereo_spread = 0.72f;
  p->feedback = mi_clampf(feedback, 0.0f, 0.92f);
  p->reverb = mi_clampf(reverb, 0.0f, 1.0f);
  p->freeze = (freeze != 0);
  p->trigger = false;
  p->gate = false;
  p->granular.stereo_spread = 0.75f;

  uint32_t off = 0u;
  while (off < n) {
    uint32_t chunk = n - off;
    if (chunk > 32u) chunk = 32u;
    clouds::ShortFrame in_f[32];
    clouds::ShortFrame out_f[32];
    for (uint32_t i = 0u; i < chunk; ++i) {
      float s = mi_clampf(in_mono[off + i], -1.0f, 1.0f) * 32767.0f;
      short sv = static_cast<short>(std::lrintf(s));
      in_f[i].l = sv;
      in_f[i].r = sv;
    }
    cld_proc.Process(in_f, out_f, chunk);
    cld_proc.Prepare();
    for (uint32_t i = 0u; i < chunk; ++i) {
      float l = static_cast<float>(out_f[i].l) * (1.0f / 32768.0f);
      float r = static_cast<float>(out_f[i].r) * (1.0f / 32768.0f);
      wet_m[off + i] = 0.5f * (l + r);
      wet_s[off + i] = 0.5f * (l - r);
    }
    off += chunk;
  }
}

static void w3_bds_f32(int32_t media, const float *in_mono, float *wet_m, float *wet_s, uint32_t n,
                       float time_pos, float size, float shape, float pitch_st,
                       float density, float feedback, float reverb, float rnd_spread, int32_t freeze) {
  if (!in_mono || !wet_m || !wet_s || n == 0u) return;
  if (!bds_ready) {
    mi_bds_init();
  }
  int32_t m = media < 0 ? 0 : (media > 3 ? 3 : media);
  if (m != bds_cur_media) {
    bds_proc.Configure(static_cast<beads::Processor::Media>(m), false);
    bds_cur_media = m;
  }

  beads::Parameters p;
  p.time.base = mi_clampf(time_pos, 0.0f, 1.0f);
  p.time.attenuverter = mi_clampf(rnd_spread * 0.45f, 0.0f, 0.85f);
  p.time.cv = 0.0f;
  p.time.has_cv = false;

  p.size.base = mi_clampf(size, 0.0f, 1.0f);
  p.size.attenuverter = mi_clampf(rnd_spread * 0.25f, 0.0f, 0.5f);
  p.size.cv = 0.0f;
  p.size.has_cv = false;

  p.shape.base = mi_clampf(shape, 0.0f, 1.0f);
  p.shape.attenuverter = 0.0f;
  p.shape.cv = 0.0f;
  p.shape.has_cv = false;

  p.pitch.base = mi_clampf(pitch_st, -24.0f, 24.0f);
  p.pitch.attenuverter = 0.0f;
  p.pitch.cv = 0.0f;
  p.pitch.has_cv = false;
  p.monophonic_mode = false;

  beads::ModulatedParameter dens;
  dens.base = mi_clampf(density, 0.0f, 1.0f);
  dens.cv = 0.0f;

  beads::Processor::MixParameters mp;
  mp.feedback = mi_clampf(feedback, 0.0f, 0.92f);
  mp.dry_wet = 1.0f;
  mp.reverb_amount = mi_clampf(reverb, 0.0f, 1.0f);
  mp.output_gate = false;

  const float out_gain = (m == 0) ? 0.95f : 0.75f;
  uint32_t off = 0u;
  while (off < n) {
    uint32_t chunk = n - off;
    if (chunk > 32u) chunk = 32u;
    beads::FloatFrame in_f[32];
    beads::FloatFrame out_f[32];
    bool frz[32];
    for (uint32_t i = 0u; i < chunk; ++i) {
      float s = mi_clampf(in_mono[off + i], -1.0f, 1.0f);
      in_f[i].l = s;
      in_f[i].r = s;
      frz[i] = (freeze != 0);
    }
    bds_proc.Process(
        beads::SEED_BUTTON_STATE_LOCKED,
        NULL,
        frz,
        dens,
        p,
        mp,
        in_f,
        out_f,
        chunk);
    for (uint32_t i = 0u; i < chunk; ++i) {
      float l = out_f[i].l * out_gain;
      float r = out_f[i].r * out_gain;
      wet_m[off + i] = 0.5f * (l + r);
      wet_s[off + i] = 0.5f * (l - r);
    }
    off += chunk;
  }
}

static void w3_wrp_f32(uint32_t ti, int32_t easter_egg, const float *in_mono,
                       float *out_m, float *out_s, uint32_t n,
                       float p_a, float p_b, float p_c, float note_midi) {
  if (ti >= 12u || !in_mono || !out_m || !out_s || n == 0u) return;
  if (!wrp_init_flag[ti]) {
    mi_wrp_reset(ti);
  }
  warps::Modulator &mod = wrp_mod[ti];
  warps::Parameters *p = mod.mutable_parameters();

  if (easter_egg) {
    mod.set_easter_egg(true);
    p->carrier_shape = 1;
    p->frequency_shift_pot = mi_clampf(p_a, 0.0f, 1.0f);
    p->frequency_shift_cv = 0.0f;
    p->phase_shift = 0.0f;
    p->modulation_parameter = mi_clampf(p_b, 0.0f, 1.0f);
    p->channel_drive[0] = mi_clampf(p_c * 0.85f, 0.0f, 0.90f);
    p->channel_drive[1] = 1.0f;
  } else {
    mod.set_easter_egg(false);
    p->modulation_algorithm = mi_clampf(p_a, 0.0f, 1.0f);
    p->modulation_parameter = mi_clampf(p_b, 0.0f, 1.0f);
    int32_t cs = static_cast<int32_t>(mi_clampf(p_c, 0.0f, 0.999f) * 4.0f);
    if (p->modulation_algorithm >= 0.72f && cs == 0) {
      cs = 1;
    }
    p->carrier_shape = cs;
    p->channel_drive[0] = 0.75f;
    p->channel_drive[1] = 0.75f;
    p->note = mi_clampf(note_midi, 24.0f, 96.0f);
  }

  uint32_t off = 0u;
  while (off < n) {
    uint32_t chunk = n - off;
    if (chunk > 32u) chunk = 32u;
    warps::ShortFrame in_f[32];
    warps::ShortFrame out_f[32];
    for (uint32_t i = 0u; i < chunk; ++i) {
      float s = mi_clampf(in_mono[off + i], -1.0f, 1.0f) * 32767.0f;
      if (easter_egg) {
        short h = static_cast<short>(std::lrintf(s * 0.5f));
        in_f[i].l = h;
        in_f[i].r = h;
      } else {
        in_f[i].l = (p->carrier_shape == 0)
            ? static_cast<short>(std::lrintf(s))
            : static_cast<short>(std::lrintf(s * 0.125f));
        in_f[i].r = static_cast<short>(std::lrintf(s));
      }
    }
    mod.Process(in_f, out_f, chunk);
    for (uint32_t i = 0u; i < chunk; ++i) {
      float l = static_cast<float>(out_f[i].l) * (1.0f / 32768.0f);
      float r = static_cast<float>(out_f[i].r) * (1.0f / 32768.0f);
      if (easter_egg) {
        out_m[off + i] = 0.5f * (l + r);
        out_s[off + i] = 0.5f * (l - r);
      } else {
        out_m[off + i] = l;
        out_s[off + i] = 0.25f * (l - r);
      }
    }
    off += chunk;
  }
}

struct W3VocoderStage {
  static constexpr uint32_t kBlk = 24u; /* Multiple of 12 (3*4) <= kMaxFilterBankBlockSize (96) */
  warps::FilterBank mod_fb_;
  warps::FilterBank car_fb_;
  warps::Limiter limiter_;
  warps::EnvelopeFollower mod_follower_[warps::kNumBands];
  warps::EnvelopeFollower car_follower_[warps::kNumBands];
  warps::BandGain prev_gain_[warps::kNumBands];
  warps::BandGain gain_[warps::kNumBands];
  float env_tmp_[warps::kMaxFilterBankBlockSize];
  float car_env_tmp_[warps::kMaxFilterBankBlockSize];
  float in_car_[kBlk];
  float in_mod_[kBlk];
  float out_m_[kBlk];
  float out_s_[kBlk];
  float ap_x1_ = 0.0f;
  float ap_y1_ = 0.0f;
  uint32_t pos_ = 0u;
  bool ready_ = false;

  void init() {
    mod_fb_.Init(44100.0f);
    car_fb_.Init(44100.0f);
    limiter_.Init();
    for (int32_t i = 0; i < warps::kNumBands; ++i) {
      mod_follower_[i].Init();
      car_follower_[i].Init();
      prev_gain_[i].carrier = 0.0f;
      prev_gain_[i].vocoder = 0.0f;
      gain_[i].carrier = 0.0f;
      gain_[i].vocoder = 0.0f;
    }
    for (uint32_t i = 0u; i < kBlk; ++i) {
      in_car_[i] = 0.0f;
      in_mod_[i] = 0.0f;
      out_m_[i] = 0.0f;
      out_s_[i] = 0.0f;
    }
    ap_x1_ = 0.0f;
    ap_y1_ = 0.0f;
    pos_ = 0u;
    ready_ = true;
  }

  void process_chunk(float rel01, float frm01) {
    mod_fb_.Analyze(in_mod_, kBlk);
    car_fb_.Analyze(in_car_, kBlk);

    float rel = mi_clampf(rel01, 0.0f, 1.0f);
    rel = rel * (2.0f - rel);
    float frm = mi_clampf(frm01, 0.0f, 1.0f);

    float f = 80.0f * stmlib::SemitonesToRatio(-72.0f * rel);
    for (int32_t i = 0; i < warps::kNumBands; ++i) {
      float decay = f / mod_fb_.band(i).sample_rate;
      float att = decay * 2.0f;
      float dec = decay * 0.5f;
      bool frz = (rel > 0.995f);
      mod_follower_[i].set_attack(att);
      mod_follower_[i].set_decay(dec);
      mod_follower_[i].set_freeze(frz);
      car_follower_[i].set_attack(att);
      car_follower_[i].set_decay(dec);
      car_follower_[i].set_freeze(frz);
      f *= 1.2599f;
    }

    float formant_shift_amount = 2.0f * std::fabs(frm - 0.5f);
    formant_shift_amount *= (2.0f - formant_shift_amount);
    formant_shift_amount *= (2.0f - formant_shift_amount);
    float envelope_increment = 4.0f * stmlib::SemitonesToRatio(-48.0f * frm);
    float envelope = 0.0f;
    const float kLastBand = static_cast<float>(warps::kNumBands) - 1.0001f;
    for (int32_t i = 0; i < warps::kNumBands; ++i) {
      float source_band = envelope;
      if (source_band < 0.0f) source_band = 0.0f;
      if (source_band > kLastBand) source_band = kLastBand;
      int32_t sb_i = static_cast<int32_t>(source_band);
      float sb_f = source_band - static_cast<float>(sb_i);
      float a = mod_follower_[sb_i].peak();
      float b = mod_follower_[sb_i + 1].peak();
      float band_gain = a + (b - a) * sb_f;
      float attenuation = envelope - kLastBand;
      if (attenuation >= 0.0f) {
        band_gain *= 1.0f / (1.0f + attenuation);
      }
      envelope += envelope_increment;

      gain_[i].carrier = band_gain * formant_shift_amount;
      gain_[i].vocoder = 1.0f - formant_shift_amount;
    }

    for (int32_t i = 0; i < warps::kNumBands; ++i) {
      size_t band_size = static_cast<size_t>(kBlk) / static_cast<size_t>(mod_fb_.band(i).decimation_factor);
      const float step = 1.0f / static_cast<float>(band_size);
      float *car_s = car_fb_.band(i).samples;
      float *mod_s = mod_fb_.band(i).samples;

      mod_follower_[i].Process(mod_s, env_tmp_, band_size);
      car_follower_[i].Process(car_s, car_env_tmp_, band_size);

      float voc_g = prev_gain_[i].vocoder;
      float voc_inc = (gain_[i].vocoder - voc_g) * step;
      float car_g = prev_gain_[i].carrier;
      float car_inc = (gain_[i].carrier - car_g) * step;
      for (size_t j = 0; j < band_size; ++j) {
        car_s[j] *= (car_g + voc_g * env_tmp_[j]);
        voc_g += voc_inc;
        car_g += car_inc;
      }
      prev_gain_[i] = gain_[i];
    }

    car_fb_.Synthesize(out_m_, kBlk);
    limiter_.Process(out_m_, 1.4f, kBlk);
    for (uint32_t i = 0u; i < kBlk; ++i) {
      float x = w3_flush(out_m_[i]);
      out_m_[i] = x;
      /* Pure-wet allpass stereo side decorrelation (zero dry modulator bleed) */
      const float kAp = 0.45f;
      float ap_y = -kAp * x + ap_x1_ + kAp * ap_y1_;
      ap_x1_ = x;
      ap_y1_ = w3_flush(ap_y);
      out_s_[i] = 0.22f * (ap_y - x);
    }
  }
};

static W3VocoderStage w3_voc_stages[MI_NTRK];

static void w3_vocoder_f32(uint32_t ti, const float *carrier, const float *modulator,
                           float *out_l, float *out_r, uint32_t n,
                           float release01, float formant01, float mod_gain, float car_gain,
                           uint8_t *mod_bands20, uint8_t *car_bands20) {
  if (ti >= MI_NTRK || !carrier || !modulator || !out_l || !out_r || n == 0u) return;
  W3VocoderStage &v = w3_voc_stages[ti];
  if (!v.ready_ || wrp_voc_dirty[ti]) {
    v.init();
    wrp_voc_dirty[ti] = 0u;
  }
  const float cg = mi_clampf(car_gain, 0.0f, 1.5f);
  const float mg = mi_clampf(mod_gain, 0.0f, 1.5f);
  for (uint32_t i = 0u; i < n; ++i) {
    out_l[i] = v.out_m_[v.pos_];
    out_r[i] = v.out_s_[v.pos_];
    v.in_car_[v.pos_] = mi_clampf(carrier[i] * cg, -2.0f, 2.0f);
    v.in_mod_[v.pos_] = mi_clampf(modulator[i] * mg, -2.0f, 2.0f);
    v.pos_++;
    if (v.pos_ >= W3VocoderStage::kBlk) {
      v.process_chunk(release01, formant01);
      v.pos_ = 0u;
    }
  }
  if (mod_bands20) {
    for (int32_t b = 0; b < 20; ++b) {
      float lv = mi_clampf(v.mod_follower_[b].peak() * 127.0f, 0.0f, 127.0f);
      mod_bands20[b] = static_cast<uint8_t>(std::lrintf(lv));
    }
  }
  if (car_bands20) {
    for (int32_t b = 0; b < 20; ++b) {
      float lv = mi_clampf(v.car_follower_[b].peak() * 127.0f, 0.0f, 127.0f);
      car_bands20[b] = static_cast<uint8_t>(std::lrintf(lv));
    }
  }
}

} // namespace

extern "C" void mi_w3_bind_fx(ul_w3_hooks_t *h) {
  if (!h) return;
  /* Phase 1A RT-safety: eagerly allocate/precompute FDN & convolution IR buffers
   * on the init thread so zero heap allocations happen inside audio callbacks. */
  if (!w3_fdn_rev.ready) w3_fdn_rev.init();
  w3_convl_bank.build_factory_irs();
  for (uint32_t t = 0u; t < static_cast<uint32_t>(W3ConvolverBank::kMaxTracks); ++t) {
    w3_convl_bank.ensure_track(t);
  }
  h->fdn_rev_f32 = w3_fdn_rev_f32;
  h->convl_f32 = w3_convl_f32;
  h->wdf_tube_f32 = w3_wdf_tube_f32;
  h->cld_f32 = w3_cld_f32;
  h->bds_f32 = w3_bds_f32;
  h->wrp_f32 = w3_wrp_f32;
  h->vocoder_f32 = w3_vocoder_f32;
}
