// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Felucca Unleashed Contributors
// Portions adapted from KARMA (Ariel Muchnik, GPL-3.0-only).
// Wraps Emilie Gillet's MIT-licensed Mutable Instruments DSP (Plaits, Elements Ominous, Rings, Braids).
#include "mi_synth.h"

#include <new>
#include <cstring>
#include <cmath>
#include <vector>
#include <complex>
#include <algorithm>
#include <random>
#if !defined(__PI32V2__)
#if __has_include("signalsmith-linear/stft.h")
#  if __has_include("signalsmith-stretch.h")
#    include "signalsmith-stretch.h"
#  elif __has_include("signalsmith-stretch/signalsmith-stretch.h")
#    include "signalsmith-stretch/signalsmith-stretch.h"
#  else
#    include "../../../../third_party/signalsmith-stretch/signalsmith-stretch.h"
#  endif
#  define UL_HAS_SIGNALSMITH_STRETCH 1
#else
#  if __has_include("signalsmith-dsp/spectral.h")
#    include "signalsmith-dsp/spectral.h"
#  else
#    include "../../../../third_party/signalsmith-dsp/spectral.h"
#  endif
#  define UL_HAS_SIGNALSMITH_STRETCH 0
#endif
#endif

#include "stmlib/utils/buffer_allocator.h"
#include "stmlib/dsp/limiter.h"
#include "stmlib/dsp/units.h"

/* Plaits 19 C++ models + LPG/Envelope */
#include "plaits/resources.h"
#include "plaits/dsp/envelope.h"
#include "plaits/dsp/fx/low_pass_gate.h"
#include "plaits/dsp/engine/virtual_analog_engine.h"
#include "plaits/dsp/engine/fm_engine.h"
#include "plaits/dsp/engine/grain_engine.h"
#include "plaits/dsp/engine/noise_engine.h"
#include "plaits/dsp/engine/string_engine.h"
#include "plaits/dsp/engine/modal_engine.h"
#include "plaits/dsp/engine/bass_drum_engine.h"
#include "plaits/dsp/engine/snare_drum_engine.h"
#include "plaits/dsp/engine/hi_hat_engine.h"
#include "plaits/dsp/engine/speech_engine.h"
#include "plaits/dsp/engine/particle_engine.h"
#include "plaits/dsp/engine2/chiptune_engine.h"
#include "plaits/dsp/engine2/phase_distortion_engine.h"
#include "plaits/dsp/engine2/six_op_engine.h"
#include "plaits/dsp/engine2/string_machine_engine.h"
#include "plaits/dsp/engine2/virtual_analog_vcf_engine.h"
#include "plaits/dsp/engine2/wave_terrain_engine.h"

/* Elements Ominous Voice */
#include "elements/dsp/ominous_voice.h"
#include "elements/dsp/patch.h"

/* Rings Part (6 official modes, kSampleRate = 44100.0f) */
#include "rings/dsp/part.h"

/* Braids MacroOscillator (48 shapes) + VCO Jitter */
#include "braids/macro_oscillator.h"
#include "braids/vco_jitter_source.h"

namespace {

/* ==================== 1. PLAITS ==================== */
const float kPlxTuneOffset = 1.42071f; /* 12 log2(47872.34 / 44100) */

struct PlxBase {
  stmlib::Limiter limiter;
  stmlib::Limiter aux_limiter;
  plaits::Engine *engine;
  plaits::LPGEnvelope lpg_env;
  plaits::DecayEnvelope decay_env;
  plaits::LowPassGate lpg_out;
  plaits::LowPassGate lpg_aux;
};
template <class E> struct PlxInst : PlxBase {
  E e;
};

template <class E> unsigned plx_need(unsigned buffer) {
  return (unsigned)((sizeof(PlxInst<E>) + 7u) & ~7u) + buffer + 16u;
}
template <class E> PlxBase *plx_make(void *mem, unsigned n, const uint8_t *user, float gain, float aux_gain, bool env) {
  PlxInst<E> *in = new (mem) PlxInst<E>();
  unsigned head = (unsigned)((sizeof(PlxInst<E>) + 7u) & ~7u);
  stmlib::BufferAllocator a((char *)mem + head, n - head);
  in->engine = &in->e;
  in->limiter.Init();
  in->aux_limiter.Init();
  in->lpg_env.Init();
  in->decay_env.Init();
  in->lpg_out.Init();
  in->lpg_aux.Init();
  in->e.Init(&a);
  in->e.LoadUserData(user);
  in->e.Reset();
  in->e.post_processing_settings.out_gain = gain;
  in->e.post_processing_settings.aux_gain = aux_gain;
  in->e.post_processing_settings.already_enveloped = env;
  return in;
}

#define MI_PLX_MODELS(X) \
  X(MI_PLX_VA, plaits::VirtualAnalogEngine, 96, 0, 0.8f, 0.8f, 0) \
  X(MI_PLX_VCF, plaits::VirtualAnalogVCFEngine, 0, 0, 1.0f, 1.0f, 0) \
  X(MI_PLX_PD, plaits::PhaseDistortionEngine, 384, 0, 0.7f, 0.7f, 0) \
  X(MI_PLX_FM, plaits::FMEngine, 0, 0, 0.6f, 0.6f, 0) \
  X(MI_PLX_6OP_A, plaits::SixOpEngine, 5568, plaits::fm_patches_table[0], 1.0f, 1.0f, 1) \
  X(MI_PLX_6OP_B, plaits::SixOpEngine, 5568, plaits::fm_patches_table[1], 1.0f, 1.0f, 1) \
  X(MI_PLX_6OP_C, plaits::SixOpEngine, 5568, plaits::fm_patches_table[2], 1.0f, 1.0f, 1) \
  X(MI_PLX_GRAIN, plaits::GrainEngine, 0, 0, 0.46f, 0.44f, 0) \
  X(MI_PLX_TERRAIN, plaits::WaveTerrainEngine, 384, 0, 0.7f, 0.7f, 0) \
  X(MI_PLX_STRMACH, plaits::StringMachineEngine, 4332, 0, 0.8f, 0.8f, 0) \
  X(MI_PLX_CHIP, plaits::ChiptuneEngine, 236, 0, 0.5f, 0.5f, 0) \
  X(MI_PLX_STRING, plaits::StringEngine, 15520, 0, -1.0f, 0.8f, 1) \
  X(MI_PLX_MODAL, plaits::ModalEngine, 96, 0, -1.0f, 0.8f, 1) \
  X(MI_PLX_NOISE, plaits::NoiseEngine, 96, 0, -1.0f, -1.0f, 0) \
  X(MI_PLX_SPEECH, plaits::SpeechEngine, 14656, 0, -0.7f, -0.7f, 0) \
  X(MI_PLX_PARTICLE, plaits::ParticleEngine, 16384, 0, -2.0f, 1.0f, 0) \
  X(MI_PLX_BD, plaits::BassDrumEngine, 0, 0, 0.8f, 0.8f, 1) \
  X(MI_PLX_SD, plaits::SnareDrumEngine, 0, 0, 0.8f, 0.8f, 1) \
  X(MI_PLX_HH, plaits::HiHatEngine, 192, 0, 0.8f, 0.8f, 1)

/* ==================== 2. ELEMENTS OMINOUS VOICE ==================== */
const float kElxTuneOffset = 6.4493f;       /* 12 log2(32000 / 22050) */
const float kElxCutoffLift = 11.55f / 140.0f;

static float elx_shape_makeup(float m) {
  float db;
  if (m <= 0.4f) db = 0.0f;
  else if (m < 0.5f) db = (m - 0.4f) * 170.0f;
  else if (m < 0.63f) db = 17.0f;
  else db = 17.0f - (m - 0.63f) * (7.0f / 0.37f);
  return stmlib::SemitonesToRatio(db * (12.0f / 6.0206f));
}

struct ElxOmin {
  elements::OminousVoice voice;
  elements::Patch patch;
  float makeup;
  float h[3];
  float hiir_a[3];
  float hiir_b[3];
  float carry;
  int has_carry;
};

/* ==================== 3. RINGS PART ==================== */
struct RgxInst {
  rings::Part part;
  uint16_t reverb_buf[32768];
  int last_model;
  int last_poly;
};

/* ==================== 4. BRAIDS MACRO OSCILLATOR ==================== */
struct BrxInst {
  braids::MacroOscillator osc;
  braids::VcoJitterSource jitter;
  uint32_t drift_rng;
  int32_t drift_lp;
  int32_t prev_s;
#if !defined(__PI32V2__)
  float hb_a[3], hb_b[3];
#endif
};

static_assert(sizeof(ElxOmin) <= MI_ELX_STRIDE, "MI_ELX_STRIDE too small");
static_assert(sizeof(RgxInst) <= MI_RGX_STRIDE, "MI_RGX_STRIDE too small");
static_assert(sizeof(BrxInst) <= MI_BRX_STRIDE, "MI_BRX_STRIDE too small");

#if !defined(__PI32V2__)
static inline float w3_flush_f32(float x) {
  if (!(x == x)) return 0.0f;
  return (x > -1e-20f && x < 1e-20f) ? 0.0f : x;
}

static inline float w3_headroom_f32(float x) {
  x = w3_flush_f32(x);
  float ax = x < 0.0f ? -x : x;
  if (ax <= 0.85f) return x;
  float excess = (ax - 0.85f) * (1.0f / 0.14f);
  float sat = 0.85f + 0.14f * std::tanh(excess);
  return x < 0.0f ? -sat : sat;
}

static inline void w3_hiir_2x_up(float *a, float *b, float x, float *y0, float *y1) {
  const float c0 = 0.091994724f, c1 = 0.317108117f, c2 = 0.584460827f, c3 = 0.854180069f;
  float p0 = c0 * (x - a[1]) + a[0];
  float q0 = c1 * (x - b[1]) + b[0];
  float p1 = c2 * (p0 - a[2]) + a[1];
  float q1 = c3 * (q0 - b[2]) + b[1];
  a[0] = x; a[1] = p0; a[2] = p1;
  b[0] = x; b[1] = q0; b[2] = q1;
  *y0 = p1;
  *y1 = q1;
}

static inline float w3_sample_wrap(const float *src, uint32_t len, int64_t idx) {
  int64_t m = idx % (int64_t)len;
  if (m < 0) m += (int64_t)len;
  uint32_t u = (uint32_t)m;
  if (len >= 128u) {
    uint32_t xf = len >> 3;
    if (xf > 64u) xf = 64u;
    if (u >= len - xf) {
      float t = (float)(u - (len - xf)) / (float)xf;
      float w = 0.5f - 0.5f * std::cos(3.141592653589793f * t);
      return src[u] * (1.0f - w) + src[0] * w;
    }
  }
  return src[u];
}

#ifndef W3_STRETCH_SLOTS
#define W3_STRETCH_SLOTS 256u
#endif

#if UL_HAS_SIGNALSMITH_STRETCH
struct W3StretchSlot {
  signalsmith::stretch::SignalsmithStretch<float, std::minstd_rand> stretch;
  bool configured;
  int mode;
  float xfade_prev[64];
  int xfade_rem;
  int fade_in;
  W3StretchSlot() : stretch(0x5A3C91D7L), configured(false), mode(-1), xfade_rem(0), fade_in(0) {
    std::memset(xfade_prev, 0, sizeof(xfade_prev));
  }
};
static constexpr uint32_t kW3StretchPoolN = W3_STRETCH_SLOTS;
static W3StretchSlot w3_stretch_pool[kW3StretchPoolN];

static void w3_stretch_f32(uint32_t voice_id, const float *src, uint32_t src_len,
                           uint32_t reset, double *play_pos, double time_ratio,
                           float pitch_st, int formant_keep, int mode,
                           float *out, uint32_t n) {
  if (!out || n == 0u) return;
  if (!src || src_len == 0u) {
    std::memset(out, 0, n * sizeof(float));
    return;
  }
  W3StretchSlot &slot = w3_stretch_pool[voice_id & (kW3StretchPoolN - 1u)];
  int m = (mode == 1) ? 1 : 0;
  bool was_configured = slot.configured;
  if (!slot.configured || slot.mode != m) {
    if (m == 1)
      slot.stretch.configure(1, 2048, 512, false);
    else
      slot.stretch.configure(1, 4096, 1024, false);
    slot.configured = true;
    slot.mode = m;
    reset = 1u;
  }
  if (!(pitch_st == pitch_st)) pitch_st = 0.0f;
  if (pitch_st < -36.0f) pitch_st = -36.0f;
  if (pitch_st > 36.0f) pitch_st = 36.0f;
  if (!(time_ratio == time_ratio) || time_ratio < 0.0) time_ratio = 0.0;
  if (time_ratio > 8.0) time_ratio = 8.0;

  slot.stretch.setTransposeSemitones(pitch_st, 0.0f);
  slot.stretch.setFormantFactor(1.0f, formant_keep != 0);

  struct SrcWrap {
    const float *src;
    uint32_t len;
    uint32_t base;
    struct Chan {
      const float *src;
      uint32_t len;
      uint32_t base;
      float operator[](int i) const {
        return w3_sample_wrap(src, len, (int64_t)base + (int64_t)i);
      }
    };
    Chan operator[](int) const { return {src, len, base}; }
  };

  double cur_pos = play_pos ? *play_pos : 0.0;
  if (!(cur_pos >= 0.0)) cur_pos = 0.0;
  cur_pos = std::fmod(cur_pos, (double)src_len);

  if (reset) {
    if (was_configured) {
      float *p_prev[1] = {slot.xfade_prev};
      SrcWrap tail_view{src, src_len, (uint32_t)std::floor(cur_pos)};
      slot.stretch.process(tail_view, 0, p_prev, 64);
      slot.xfade_rem = 64;
      slot.fade_in = 0;
    } else {
      slot.xfade_rem = 0;
      slot.fade_in = 32;
    }
    double init_rate = time_ratio > 0.05 ? (time_ratio < 4.0 ? time_ratio : 4.0) : 1.0;
    int seek_len = slot.stretch.outputSeekLength((float)init_rate);
    int in_lat = slot.stretch.inputLatency();
    uint32_t off_lat = (uint32_t)(in_lat % (int)src_len);
    uint32_t base = ((uint32_t)std::floor(cur_pos) + src_len - off_lat) % src_len;
    SrcWrap view{src, src_len, base};
    slot.stretch.outputSeek(view, seek_len);
    int adv_seek = seek_len - in_lat;
    if (adv_seek > 0)
      cur_pos = std::fmod(cur_pos + (double)adv_seek, (double)src_len);
  }

  double next_pos = cur_pos + time_ratio * (double)n;
  int i_cur = (int)std::floor(cur_pos);
  int i_next = (int)std::floor(next_pos);
  int in_n = i_next - i_cur;
  if (in_n < 0) in_n = 0;

  float *out_ptrs[1] = {out};
  SrcWrap view{src, src_len, (uint32_t)i_cur};
  slot.stretch.process(view, in_n, out_ptrs, (int)n);

  if (play_pos)
    *play_pos = std::fmod(next_pos, (double)src_len);

  for (uint32_t i = 0; i < n; ++i) {
    float s = out[i];
    if (slot.xfade_rem > 0) {
      int idx = 64 - slot.xfade_rem;
      float a = (float)(idx + 1) * (1.0f / 64.0f);
      s = slot.xfade_prev[idx] * (1.0f - a) + s * a;
      slot.xfade_rem--;
    } else if (slot.fade_in > 0) {
      float a = (float)(33 - slot.fade_in) * (1.0f / 32.0f);
      s *= a;
      slot.fade_in--;
    }
    out[i] = w3_headroom_f32(s);
  }
}
#else
/* Phase-locked STFT spectral stretcher powered by Signalsmith DSP WindowedFFT (ModifiedRealFFT) */
struct W3StretchSlot {
  signalsmith::spectral::WindowedFFT<float> fft;
  int fft_size;
  int hop_size;
  int mode;
  bool configured;
  std::vector<float> in_win;
  std::vector<float> in_prev;
  std::vector<float> out_win;
  std::vector<float> out_ring;
  std::vector<std::complex<float>> spec_cur;
  std::vector<std::complex<float>> spec_prev;
  std::vector<std::complex<float>> spec_out;
  std::vector<float> mag;
  std::vector<float> env;
  std::vector<float> omega_true;
  std::vector<float> synth_phase;
  std::vector<float> cur_ph;
  std::vector<int> nearest_peak;
  std::vector<float> out_mag;
  std::vector<int> out_knear;
  std::vector<int> out_mpk;
  std::vector<uint8_t> peak_updated;
  float xfade_prev[64];
  int xfade_rem;
  int fade_in;
  float cola_scale;
  int ring_pos;
  int hop_rem;
  uint32_t rng;

  W3StretchSlot()
      : fft_size(0), hop_size(0), mode(-1), configured(false),
        xfade_rem(0), fade_in(0),
        cola_scale(1.0f), ring_pos(0), hop_rem(0), rng(0x5A3C91D7u) {
    std::memset(xfade_prev, 0, sizeof(xfade_prev));
  }

  void init(int m) {
    mode = m;
    fft_size = (m == 1) ? 2048 : 4096;
    hop_size = fft_size / 4;
    fft.setSize(fft_size, [](double x) {
      return 0.5 - 0.5 * std::cos(2.0 * 3.14159265358979323846 * x);
    }, 0.5f, 0);
    const auto &w = fft.window();
    double w2 = 0.0;
    for (int i = 0; i < fft_size; ++i)
      w2 += (double)w[i] * (double)w[i];
    cola_scale = (w2 > 1e-6) ? (float)((double)hop_size / w2) : 0.6667f;
    int bands = fft_size / 2;
    in_win.assign(fft_size, 0.0f);
    in_prev.assign(fft_size, 0.0f);
    out_win.assign(fft_size, 0.0f);
    out_ring.assign(fft_size, 0.0f);
    spec_cur.assign(bands, {0.0f, 0.0f});
    spec_prev.assign(bands, {0.0f, 0.0f});
    spec_out.assign(bands, {0.0f, 0.0f});
    mag.assign(bands, 0.0f);
    env.assign(bands, 0.0f);
    omega_true.assign(bands, 0.0f);
    synth_phase.assign(bands, 0.0f);
    cur_ph.assign(bands, 0.0f);
    nearest_peak.assign(bands, 0);
    out_mag.assign(bands, 0.0f);
    out_knear.assign(bands, -1);
    out_mpk.assign(bands, 0);
    peak_updated.assign(bands, 0u);
    ring_pos = 0;
    hop_rem = 0;
    configured = true;
  }

  void capture_xfade_tail() {
    for (int i = 0; i < 64; ++i) {
      int r = (ring_pos + i) & (fft_size - 1);
      float a = 1.0f - (float)i * (1.0f / 64.0f);
      xfade_prev[i] = out_ring[r] * a;
    }
  }

  void reset_state() {
    std::fill(out_ring.begin(), out_ring.end(), 0.0f);
    std::fill(synth_phase.begin(), synth_phase.end(), 0.0f);
    ring_pos = 0;
    hop_rem = 0;
  }

  static inline float wrap_pi(float x) {
    const float two_pi = 6.283185307179586f;
    const float pi = 3.141592653589793f;
    x = std::fmod(x + pi, two_pi);
    if (x < 0.0f) x += two_pi;
    return x - pi;
  }

  void synth_hop(const float *src, uint32_t src_len, double pos,
                 double time_ratio, float pitch_ratio, int formant_keep) {
    const int bands = fft_size / 2;
    const float two_pi = 6.283185307179586f;
    const int64_t center_cur = (int64_t)std::llround(pos);
    const int64_t center_prev = center_cur - (int64_t)hop_size;
    const int half = fft_size / 2;

    for (int i = 0; i < fft_size; ++i) {
      in_win[i] = w3_sample_wrap(src, src_len, center_cur - half + i);
      in_prev[i] = w3_sample_wrap(src, src_len, center_prev - half + i);
    }
    fft.fft(in_win, spec_cur);
    fft.fft(in_prev, spec_prev);

    const float inv_h = 1.0f / (float)hop_size;
    const float bin_step = two_pi / (float)fft_size;
    for (int k = 0; k < bands; ++k) {
      float cr = spec_cur[k].real(), ci = spec_cur[k].imag();
      float pr = spec_prev[k].real(), pi = spec_prev[k].imag();
      mag[k] = std::sqrt(cr * cr + ci * ci);
      cur_ph[k] = std::atan2(ci, cr);
      float xr = cr * pr + ci * pi;
      float xi = ci * pr - cr * pi;
      float dphi = std::atan2(xi, xr);
      float omega_k = ((float)k + 0.5f) * bin_step;
      float dev = wrap_pi(dphi - omega_k * (float)hop_size);
      omega_true[k] = omega_k + dev * inv_h;
    }

    if (formant_keep) {
      const int rad = 8;
      for (int k = 0; k < bands; ++k) {
        int lo = std::max(0, k - rad), hi = std::min(bands - 1, k + rad);
        float sum = 0.0f;
        for (int j = lo; j <= hi; ++j) sum += mag[j];
        env[k] = sum / (float)(hi - lo + 1);
      }
    }

    bool paul_random = (time_ratio < 0.05);
    float inv_pr = 1.0f / pitch_ratio;

    /* Identify spectral peaks for identity phase locking */
    int last_p = -1;
    for (int k = 0; k < bands; ++k) {
      bool is_pk = (k > 0 && k < bands - 1 && mag[k] >= mag[k - 1] && mag[k] >= mag[k + 1]);
      if (is_pk) last_p = k;
      nearest_peak[k] = last_p;
    }
    for (int k = bands - 2; k >= 0; --k) {
      int np1 = nearest_peak[k + 1];
      if (np1 >= 0 && (nearest_peak[k] < 0 || std::abs(k - np1) < std::abs(k - nearest_peak[k])))
        nearest_peak[k] = np1;
    }
    for (int k = 0; k < bands; ++k) {
      if (nearest_peak[k] < 0) nearest_peak[k] = k;
    }

    for (int m = 0; m < bands; ++m) {
      float fsrc = ((float)m + 0.5f) * inv_pr - 0.5f;
      if (fsrc < 0.0f || fsrc >= (float)(bands - 1)) {
        out_knear[m] = -1;
        out_mag[m] = 0.0f;
        out_mpk[m] = 0;
        continue;
      }
      int k0 = (int)std::floor(fsrc);
      float frac = fsrc - (float)k0;
      float m_amp = mag[k0] + (mag[k0 + 1] - mag[k0]) * frac;
      int k_near = (frac < 0.5f) ? k0 : (k0 + 1);
      if (formant_keep && env[k_near] > 1e-6f) {
        float fc = env[m] / env[k_near];
        if (fc > 4.0f) fc = 4.0f;
        if (fc < 0.25f) fc = 0.25f;
        m_amp *= fc;
      }
      int pk = nearest_peak[k_near];
      int m_pk = (int)std::llround(((float)pk + 0.5f) * pitch_ratio - 0.5f);
      if (m_pk < 0) m_pk = 0;
      if (m_pk >= bands) m_pk = bands - 1;
      out_mag[m] = m_amp;
      out_knear[m] = k_near;
      out_mpk[m] = m_pk;
    }

    if (paul_random) {
      for (int m = 0; m < bands; ++m) {
        int k_near = out_knear[m];
        if (k_near < 0) {
          spec_out[m] = {0.0f, 0.0f};
          continue;
        }
        rng = rng * 1664525u + 1013904223u;
        float rnd_ph = ((float)(rng >> 8) * (1.0f / 16777216.0f)) * two_pi;
        float adv_ph = synth_phase[m] + omega_true[k_near] * pitch_ratio * (float)hop_size;
        float ph = (mode == 0) ? rnd_ph : wrap_pi(adv_ph + 0.35f * wrap_pi(rnd_ph - adv_ph));
        synth_phase[m] = ph;
        spec_out[m] = {out_mag[m] * std::cos(ph), out_mag[m] * std::sin(ph)};
      }
    } else {
      std::fill(peak_updated.begin(), peak_updated.end(), 0u);
      /* Pass 1: advance all peak bins before locking non-peak bins */
      for (int m = 0; m < bands; ++m) {
        int k_near = out_knear[m];
        if (k_near < 0 || m != out_mpk[m]) continue;
        int pk = nearest_peak[k_near];
        float ph = wrap_pi(synth_phase[m] + omega_true[pk] * pitch_ratio * (float)hop_size);
        synth_phase[m] = ph;
        peak_updated[m] = 1u;
        spec_out[m] = {out_mag[m] * std::cos(ph), out_mag[m] * std::sin(ph)};
      }
      /* Pass 2: lock every non-peak bin to its already-updated peak bin */
      for (int m = 0; m < bands; ++m) {
        int k_near = out_knear[m];
        if (k_near < 0) {
          spec_out[m] = {0.0f, 0.0f};
          continue;
        }
        if (m == out_mpk[m]) continue;
        int pk = nearest_peak[k_near];
        int m_pk = out_mpk[m];
        if (!peak_updated[m_pk]) {
          synth_phase[m_pk] = wrap_pi(synth_phase[m_pk] + omega_true[pk] * pitch_ratio * (float)hop_size);
          peak_updated[m_pk] = 1u;
        }
        float ph = wrap_pi(synth_phase[m_pk] + (cur_ph[k_near] - cur_ph[pk]));
        synth_phase[m] = ph;
        spec_out[m] = {out_mag[m] * std::cos(ph), out_mag[m] * std::sin(ph)};
      }
    }

    fft.ifft(spec_out, out_win);
    for (int i = 0; i < fft_size; ++i) {
      int r = (ring_pos + i) & (fft_size - 1);
      out_ring[r] += out_win[i] * cola_scale;
    }
  }
};

static constexpr uint32_t kW3StretchPoolN = W3_STRETCH_SLOTS;
static W3StretchSlot w3_stretch_pool[kW3StretchPoolN];

static void w3_stretch_f32(uint32_t voice_id, const float *src, uint32_t src_len,
                           uint32_t reset, double *play_pos, double time_ratio,
                           float pitch_st, int formant_keep, int mode,
                           float *out, uint32_t n) {
  if (!out || n == 0u) return;
  if (!src || src_len == 0u) {
    std::memset(out, 0, n * sizeof(float));
    return;
  }
  W3StretchSlot &slot = w3_stretch_pool[voice_id & (kW3StretchPoolN - 1u)];
  int m = (mode == 1) ? 1 : 0;
  bool was_configured = slot.configured;
  if (!slot.configured || slot.mode != m) {
    slot.init(m);
    reset = 1u;
  }
  if (!(pitch_st == pitch_st)) pitch_st = 0.0f;
  if (pitch_st < -36.0f) pitch_st = -36.0f;
  if (pitch_st > 36.0f) pitch_st = 36.0f;
  if (!(time_ratio == time_ratio) || time_ratio < 0.0) time_ratio = 0.0;
  if (time_ratio > 8.0) time_ratio = 8.0;

  float pitch_ratio = std::pow(2.0f, pitch_st * (1.0f / 12.0f));
  double cur_pos = play_pos ? *play_pos : 0.0;
  if (!(cur_pos >= 0.0)) cur_pos = 0.0;
  cur_pos = std::fmod(cur_pos, (double)src_len);

  if (reset) {
    if (was_configured) {
      slot.capture_xfade_tail();
      slot.xfade_rem = 64;
      slot.fade_in = 0;
    } else {
      slot.xfade_rem = 0;
      slot.fade_in = 32;
    }
    slot.reset_state();
    int overlaps = slot.fft_size / slot.hop_size;
    for (int h = 0; h < overlaps; ++h) {
      slot.synth_hop(src, src_len, cur_pos, time_ratio, pitch_ratio, formant_keep);
      for (int i = 0; i < slot.hop_size; ++i) {
        int r = (slot.ring_pos + i) & (slot.fft_size - 1);
        slot.out_ring[r] = 0.0f;
      }
      slot.ring_pos = (slot.ring_pos + slot.hop_size) & (slot.fft_size - 1);
      cur_pos = std::fmod(cur_pos + time_ratio * (double)slot.hop_size, (double)src_len);
    }
    slot.hop_rem = 0;
  }

  for (uint32_t i = 0; i < n; ++i) {
    if (slot.hop_rem <= 0) {
      slot.synth_hop(src, src_len, cur_pos, time_ratio, pitch_ratio, formant_keep);
      slot.hop_rem = slot.hop_size;
    }
    float s = slot.out_ring[slot.ring_pos];
    if (slot.xfade_rem > 0) {
      int idx = 64 - slot.xfade_rem;
      float a = (float)(idx + 1) * (1.0f / 64.0f);
      s = slot.xfade_prev[idx] * (1.0f - a) + s * a;
      slot.xfade_rem--;
    } else if (slot.fade_in > 0) {
      float a = (float)(33 - slot.fade_in) * (1.0f / 32.0f);
      s *= a;
      slot.fade_in--;
    }
    out[i] = w3_headroom_f32(s);
    slot.out_ring[slot.ring_pos] = 0.0f;
    slot.ring_pos = (slot.ring_pos + 1) & (slot.fft_size - 1);
    slot.hop_rem--;
    cur_pos += time_ratio;
    if (cur_pos >= (double)src_len)
      cur_pos = std::fmod(cur_pos, (double)src_len);
  }
  if (play_pos)
    *play_pos = cur_pos;
}
#endif
#endif

}  // namespace

extern "C" {

const int16_t *const mi_plx_waves = plaits::wav_integrated_waves;

unsigned mi_plx_size(int model) {
  switch (model) {
#define X(id, E, buf, user, gain, again, env) case id: return plx_need<E>(buf);
    MI_PLX_MODELS(X)
#undef X
  }
  return 0;
}

int mi_plx_init(int model, void *mem, unsigned n) {
  if (n < mi_plx_size(model) || !mem)
    return 1;
  switch (model) {
#define X(id, E, buf, user, gain, again, env) case id: plx_make<E>(mem, n, user, gain, again, env); return 0;
    MI_PLX_MODELS(X)
#undef X
  }
  return 1;
}

void mi_plx_render(void *mem, const mi_plx_params_t *p, float *out, float *aux, unsigned n) {
  PlxBase *b = (PlxBase *)mem;
  plaits::EngineParameters e;
  bool enveloped = b->engine->post_processing_settings.already_enveloped;
  float g = b->engine->post_processing_settings.out_gain;
  float ag = b->engine->post_processing_settings.aux_gain;
  bool pro_env = (p->decay > 0.0f) || (p->fm_amt != 0.0f);
  float short_decay = 0.0f, d = 0.0f, col = 0.0f;
  e.trigger = p->trigger;
  e.note = p->note + kPlxTuneOffset;
  e.timbre = p->timbre;
  e.morph = p->morph;
  e.harmonics = p->harmonics;
  e.accent = p->accent;
  if (n > MI_PLX_MAX_BLOCK)
    n = MI_PLX_MAX_BLOCK;
  if (pro_env) {
    if (p->trigger & MI_PLX_TRIG_RISE) {
      b->lpg_env.Trigger();
      b->decay_env.Trigger();
    }
    d = p->decay > 0.0f ? (p->decay > 1.0f ? 1.0f : p->decay) : 0.35f;
    col = p->lpg_colour < 0.0f ? 0.0f : (p->lpg_colour > 1.0f ? 1.0f : p->lpg_colour);
    short_decay = (200.0f * (float)n / 44100.0f) * stmlib::SemitonesToRatio(-96.0f * d);
    if (short_decay > 1.0f) short_decay = 1.0f;
    if (p->fm_amt != 0.0f) {
      float fa = p->fm_amt < -1.0f ? -1.0f : (p->fm_amt > 1.0f ? 1.0f : p->fm_amt);
      float abs_fa = fa < 0.0f ? -fa : fa;
      float fm = fa * (abs_fa > 0.05f ? abs_fa - 0.05f : 0.05f) * 1.05f;
      b->decay_env.Process(short_decay);
      e.note += 60.0f * fm * b->decay_env.value();
    }
  }
  b->engine->Render(e, out, aux, n, &enveloped);
  if (g < 0.0f) {
    b->limiter.Process(-g, out, n);
  } else {
    for (unsigned i = 0; i < n; ++i)
      out[i] *= g;
  }
  if (ag < 0.0f) {
    b->aux_limiter.Process(-ag, aux, n);
  } else {
    for (unsigned i = 0; i < n; ++i)
      aux[i] *= ag;
  }
  if (p->decay > 0.0f && !enveloped) {
    float attack = plaits::NoteToFrequency(e.note) * (float)n * 2.0f;
    float decay_tail;
    if (attack > 1.0f) attack = 1.0f;
    if (attack < 0.05f) attack = 0.05f;
    decay_tail = (20.0f * (float)n / 44100.0f) * stmlib::SemitonesToRatio(-72.0f * d + 12.0f * col) - short_decay;
    if (decay_tail < 0.0f) decay_tail = 0.0f;
    if (decay_tail > 1.0f) decay_tail = 1.0f;
    b->lpg_env.ProcessPing(attack, short_decay, decay_tail, col);
    b->lpg_out.Process(b->lpg_env.gain(), b->lpg_env.frequency(), b->lpg_env.hf_bleed(), out, n);
    b->lpg_aux.Process(b->lpg_env.gain(), b->lpg_env.frequency(), b->lpg_env.hf_bleed(), aux, n);
  }
#if !defined(__PI32V2__)
  for (unsigned i = 0; i < n; ++i) {
    out[i] = w3_headroom_f32(out[i]);
    aux[i] = w3_headroom_f32(aux[i]);
  }
#endif
}

/* ---- Elements Ominous ---- */
unsigned mi_elx_size(void) { return (unsigned)((sizeof(ElxOmin) + 7u) & ~7u); }

void mi_elx_init(void *mem) {
  ElxOmin *o = new (mem) ElxOmin();
  o->voice.Init();
  o->h[0] = o->h[1] = o->h[2] = o->carry = 0.0f;
  o->hiir_a[0] = o->hiir_a[1] = o->hiir_a[2] = 0.0f;
  o->hiir_b[0] = o->hiir_b[1] = o->hiir_b[2] = 0.0f;
  o->makeup = 1.0f;
  o->has_carry = 0;
  elements::Patch &p = o->patch;
  p.exciter_envelope_shape = 0.8f;
  p.exciter_bow_level = 0.0f;
  p.exciter_bow_timbre = 0.3f;
  p.exciter_blow_level = 1.0f;
  p.exciter_blow_meta = 0.5f;
  p.exciter_blow_timbre = 0.5f;
  p.exciter_strike_level = 0.8f;
  p.exciter_strike_meta = 0.5f;
  p.exciter_strike_timbre = 0.5f;
  p.exciter_signature = 0.5f;
  p.resonator_geometry = 0.3f;
  p.resonator_brightness = 0.5f;
  p.resonator_damping = 0.5f;
  p.resonator_position = 0.3f;
  p.resonator_modulation_frequency = 0.5f;
  p.resonator_modulation_offset = 0.1f;
  p.reverb_diffusion = 0.5f;
  p.reverb_lp = 0.5f;
  p.space = 0.0f;
  p.modulation_frequency = 0.5f;
}

void mi_elx_render(void *mem, const mi_elx_params_t *q, int gate, float *out, unsigned n) {
  static const float zero[elements::kMaxBlockSize] = {0};
  float raw[elements::kMaxBlockSize], sides[elements::kMaxBlockSize], half[elements::kMaxBlockSize];
  ElxOmin *o = (ElxOmin *)mem;
  elements::Patch &p = o->patch;
  unsigned i = 0, need, j;
  if (n > MI_ELX_MAX_BLOCK)
    n = MI_ELX_MAX_BLOCK;
  if (o->has_carry && n) {
    out[i++] = o->carry;
    o->has_carry = 0;
  }
  need = (n - i + 1u) / 2u;
  if (!need)
    return;
  p.exciter_blow_meta = q->ratio;
  p.exciter_strike_meta = q->ratio * 0.9f + 0.05f;
  p.exciter_blow_timbre = q->fm;
  p.exciter_strike_timbre = q->fm;
  p.exciter_bow_timbre = q->feedback;
  p.exciter_bow_level = q->detune;
  p.resonator_brightness = q->brightness + kElxCutoffLift > 1.0f ? 1.0f : q->brightness + kElxCutoffLift;
  p.resonator_geometry = q->shape;
  p.resonator_position = q->space;
  o->voice.Process(p, q->note + kElxTuneOffset, q->strength, gate != 0, zero, zero, raw, half, sides, need);
  {
    const float g1 = elx_shape_makeup(q->shape), dg = (g1 - o->makeup) / (float)need;
    float g = o->makeup;
    for (j = 0; j < need; j++) {
      g += dg;
      half[j] *= g;
    }
    o->makeup = g1;
  }
  for (j = 0; j < need; j++) {
    float x = half[j];
    float a, b;
#if !defined(__PI32V2__)
    w3_hiir_2x_up(o->hiir_a, o->hiir_b, w3_flush_f32(x), &a, &b);
    a = w3_headroom_f32(a);
    b = w3_headroom_f32(b);
#else
    a = (9.0f * (o->h[1] + o->h[2]) - o->h[0] - x) * (1.0f / 16.0f);
    b = o->h[2];
    o->h[0] = o->h[1];
    o->h[1] = o->h[2];
    o->h[2] = x;
#endif
    out[i++] = a;
    if (i < n) {
      out[i++] = b;
    } else {
      o->carry = b;
      o->has_carry = 1;
    }
  }
}

/* ---- Rings Part ---- */
unsigned mi_rgx_size(void) { return (unsigned)((sizeof(RgxInst) + 7u) & ~7u); }

void mi_rgx_init(void *mem) {
  RgxInst *r = new (mem) RgxInst();
  std::memset(r->reverb_buf, 0, sizeof(r->reverb_buf));
  r->part.Init(r->reverb_buf);
  r->part.set_model(rings::RESONATOR_MODEL_MODAL);
  r->part.set_polyphony(4);
  r->last_model = 0;
  r->last_poly = 4;
}

void mi_rgx_render(void *mem, const mi_rgx_params_t *p, float *out, float *aux, unsigned n) {
  static const float zero[MI_RGX_MAX_BLOCK] = {0};
  RgxInst *r = (RgxInst *)mem;
  rings::PerformanceState perf;
  rings::Patch patch;
  int mdl = p->model < 0 ? 0 : (p->model >= MI_RGX_COUNT ? MI_RGX_COUNT - 1 : p->model);
  int poly = p->poly <= 1 ? 1 : (p->poly <= 2 ? 2 : 4);
  if (n > MI_RGX_MAX_BLOCK)
    n = MI_RGX_MAX_BLOCK;
  if (mdl != r->last_model) {
    r->part.set_model((rings::ResonatorModel)mdl);
    r->last_model = mdl;
  }
  if (poly != r->last_poly) {
    r->part.set_polyphony(poly);
    r->last_poly = poly;
  }
  perf.strum = p->strum != 0;
  perf.internal_exciter = true;
  perf.internal_strum = false;
  perf.internal_note = false;
  perf.tonic = 12.0f;
  perf.note = p->note - 12.0f;
  perf.fm = 0.0f;
  perf.chord = (int32_t)(p->structure * (float)(rings::kNumChords - 1));
  patch.structure = p->structure;
  patch.brightness = p->brightness;
  patch.damping = p->damping;
  patch.position = p->position;
  r->part.Process(perf, patch, zero, out, aux, n);
#if !defined(__PI32V2__)
  for (unsigned i = 0; i < n; ++i) {
    if (out) out[i] = w3_headroom_f32(out[i]);
    if (aux) aux[i] = w3_headroom_f32(aux[i]);
  }
#endif
}

/* ---- Braids MacroOscillator (2x OS 88.2 kHz -> 44.1 kHz, +188 pitch comp for 96 kHz LUTs) ---- */
unsigned mi_brx_size(void) { return (unsigned)((sizeof(BrxInst) + 7u) & ~7u); }

void mi_brx_init(void *mem) {
  BrxInst *b = new (mem) BrxInst();
  b->osc.Init();
  b->osc.set_shape(braids::MACRO_OSC_SHAPE_CSAW);
  b->jitter.Init();
  b->drift_rng = 0x6A09E667u;
  b->drift_lp = 0;
  b->prev_s = 0;
#if !defined(__PI32V2__)
  b->hb_a[0] = b->hb_a[1] = b->hb_a[2] = 0.0f;
  b->hb_b[0] = b->hb_b[1] = b->hb_b[2] = 0.0f;
#endif
}

void mi_brx_render(void *mem, const mi_brx_params_t *p, int16_t *out, unsigned n) {
  static const uint8_t no_sync[24] = {0};
  int16_t os[24];
  BrxInst *b = (BrxInst *)mem;
  int sh = p->shape < 0 ? 0 : (p->shape >= (int)MI_BRX_NSHAPES ? (int)MI_BRX_NSHAPES - 1 : p->shape);
  int32_t pitch = (int32_t)p->pitch16 * 8 + 188;
  unsigned done = 0;
  if (p->drift > 0u) {
    b->drift_rng = b->drift_rng * 1664525u + 1013904223u;
    int32_t target = (int32_t)(b->drift_rng >> 16) - 32768;
    b->drift_lp += (target - b->drift_lp) >> 7;
    pitch += b->jitter.Render((int32_t)p->drift >> 2) + ((b->drift_lp * (int32_t)p->drift) >> 15);
  }
  if (pitch < 0) pitch = 0;
  if (pitch > 16383) pitch = 16383;
  b->osc.set_shape((braids::MacroOscillatorShape)sh);
  b->osc.set_pitch((int16_t)pitch);
  b->osc.set_parameters(p->timbre, p->color);
  if (p->strike)
    b->osc.Strike();
  while (done < n) {
    unsigned k = n - done;
    if (k > 12u) k = 12u;
    b->osc.Render(no_sync, os, k * 2u);
    for (unsigned i = 0; i < k; ++i) {
      int32_t s0 = os[i * 2u], s1 = os[i * 2u + 1u];
#if !defined(__PI32V2__)
      /* Exact 2-stage polyphase HIIR halfband 2x downsampler (matching dsp_float.h) */
      const float c0 = 0.091994724f, c1 = 0.317108117f, c2 = 0.584460827f, c3 = 0.854180069f;
      float x0 = (float)s0 * (1.0f / 32768.0f);
      float x1 = (float)s1 * (1.0f / 32768.0f);
      float p0 = c0 * (x1 - b->hb_a[1]) + b->hb_a[0];
      float q0 = c1 * (x0 - b->hb_b[1]) + b->hb_b[0];
      float p1 = c2 * (p0 - b->hb_a[2]) + b->hb_a[1];
      float q1 = c3 * (q0 - b->hb_b[2]) + b->hb_b[1];
      b->hb_a[0] = x1; b->hb_a[1] = p0; b->hb_a[2] = p1;
      b->hb_b[0] = x0; b->hb_b[1] = q0; b->hb_b[2] = q1;
      int32_t y = (int32_t)(0.5f * (p1 + q1) * 32768.0f);
      if (y > 32767) y = 32767;
      if (y < -32768) y = -32768;
#else
      int32_t y = (b->prev_s + 2 * s0 + s1) >> 2;
#endif
      b->prev_s = s1;
      out[done + i] = (int16_t)y;
    }
    done += k;
  }
}

void mi_w3_bind_synth(ul_w3_hooks_t *h) {
  if (!h) return;
#if !defined(__PI32V2__)
  h->stretch_f32 = w3_stretch_f32;
#else
  h->stretch_f32 = 0;
#endif
}

}  // extern "C"
