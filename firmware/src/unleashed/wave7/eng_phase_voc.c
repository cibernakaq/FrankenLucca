/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #81 PHASE-VOC v2 (ENG_PHASE_VOC, ENGI_PHASE_VOC = 81u) — thin Felucca adapter
 * delegating pure C11 1024-pt Real-FFT Phase-Vocoder & Dual-Source Spectral Morphing to
 * firmware/src/fl_orig/kernels/phase_voc_kernel.h. */
#ifndef UNLEASHED_ENG_PHASE_VOC_C
#define UNLEASHED_ENG_PHASE_VOC_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"
#include "../../fl_orig/kernels/phase_voc_kernel.h"

#ifndef ENGI_PHASE_VOC
#define ENGI_PHASE_VOC 81u
#endif

#define PVOC_N              FL_PVOC_N
#define PVOC_HALF           FL_PVOC_HALF
#define PVOC_BINS           FL_PVOC_BINS
#define PVOC_HOP            FL_PVOC_HOP
#define PVOC_POLY           NVOICE
#define PVOC_SRC_N          FL_PVOC_SRC_N
#define N_PHASE_VOC_PRESETS 33u

_Static_assert(PVOC_POLY == FL_PVOC_POLY, "PHASE-VOC poly mismatch");
_Static_assert(CTL == FL_PVOC_CTL, "PHASE-VOC CTL mismatch");

enum {
    PV_SRC_SAW           = FL_PV_SRC_SAW,
    PV_SRC_SUPERSAW      = FL_PV_SRC_SUPERSAW,
    PV_SRC_CHOIR         = FL_PV_SRC_CHOIR,
    PV_SRC_BELL          = FL_PV_SRC_BELL,
    PV_SRC_GLASS         = FL_PV_SRC_GLASS,
    PV_SRC_CELLO         = FL_PV_SRC_CELLO,
    PV_SRC_ORGAN         = FL_PV_SRC_ORGAN,
    PV_SRC_SONAR         = FL_PV_SRC_SONAR,
    PV_SRC_MORPH_VOX_ICE = FL_PV_SRC_MORPH_VOX_ICE,
    PV_SRC_MORPH_SUB_MTL = FL_PV_SRC_MORPH_SUB_MTL,
    PV_SRC_MORPH_CHR_VOD = FL_PV_SRC_MORPH_CHR_VOD,
    PV_SRC_MORPH_SC_ABYS = FL_PV_SRC_MORPH_SC_ABYS
};

static const char *const N_PVOC_SOURCE[PVOC_SRC_N] = {
    "SAW", "SUPERSAW", "CHOIR", "BELL", "GLASS", "CELLO", "ORGAN", "SONAR",
    "MRP:VOX*ICE", "MRP:SUB*MTL", "MRP:CHR*VOD", "MRP:SC*ABYS"
};

typedef fl_pvoc_vst_t       pvoc_vst_t;
typedef fl_phase_voc_part_t phase_voc_part_t;

_Static_assert(sizeof(phase_voc_part_t) <= 28672u, "PHASE-VOC state over 28672 B");
#ifdef ENG_MEM_FITS
ENG_MEM_FITS("PHASE-VOC", sizeof(phase_voc_part_t));
#endif

static void phase_voc_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    phase_voc_part_t *pm;
    int16_t pp[8];
    uint32_t k, other_active = 0u, other_held = 0u, held_mask = 0u;

    if (ti >= NPART) {
        ti %= NPART;
    }
    if (vi >= PVOC_POLY) {
        return;
    }

    pm = (phase_voc_part_t *)ENG_MEM(ti);
    for (k = 0u; k < 8u; k++) {
        pp[k] = t->p[P_E0 + k];
    }
    for (k = 0u; k < PVOC_POLY; k++) {
        if (t->v[k].gate) {
            held_mask |= (1u << k);
        }
        if (k == vi) {
            continue;
        }
        if (t->v[k].active && t->v[k].stage != 0u) {
            other_active++;
            if (t->v[k].gate) {
                other_held++;
            }
        }
    }

    uint8_t mono_mode = (uint8_t)(t->p[P_VOICE] != V_POLY ? 1u : 0u);
    uint8_t v_env_zero = (uint8_t)(v->env == 0 ? 1u : 0u);

    fl_phase_voc_note_on(pm, pp, ti, vi, ul_blk_id, (uint8_t)v->note, (uint8_t)v->vel,
                         mono_mode, other_active, other_held, held_mask, v_env_zero);
}

static void phase_voc_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    phase_voc_part_t *pm;
    pvoc_vst_t *vs;
    const int16_t *p = t->p;
    int16_t pp[8];
    float sc_buf[CTL];
    const float *sc_ptr = NULL;
    uint32_t k, i;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= PVOC_POLY) {
        return;
    }
    if (ul_in_steal_fade) {
        return;
    }
    if (ti >= NPART) {
        ti %= NPART;
    }

    pm = (phase_voc_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    if (!pm->inited || !vs->inited) {
        phase_voc_note_on(t, v);
    }
    if (vs->muted) {
        return;
    }

    for (k = 0u; k < 8u; k++) {
        pp[k] = p[P_E0 + k];
    }

    uint32_t src_idx = (uint32_t)clamp(p[P_E0], 0, (int)PVOC_SRC_N - 1);
    float cut_mod    = m ? ((float)m->cutoff * (1.0f / (127.0f * 256.0f))) : 0.0f;
    float shape_mod  = m ? ((float)(m->shape - (64 << 8)) * (0.5f / 16384.0f)) : 0.0f;

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u) {
        base_inc = 1u;
    }
    float dt = (float)base_inc * (1.0f / 4294967296.0f);

    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    uint8_t is_mono = (uint8_t)(p[P_VOICE] == V_MONO ? 1u : 0u);

    uint32_t pvi = vi;
    float prime_dt = dt;
    float prime_amp = (amp1 > 0.15f) ? amp1 : 0.15f;
    if (!pm->primed && (amp1 > 0.01f || amp0 > 0.01f)) {
        if (pm->prime_vi < PVOC_POLY && pm->v[pm->prime_vi].inited &&
            t->v[pm->prime_vi].active && !pm->v[pm->prime_vi].muted) {
            pvi = (uint32_t)pm->prime_vi;
        }
        if (pvi != vi) {
            uint32_t prime_inc = pitch_inc((uint32_t)clamp(t->v[pvi].pitch_cur, 0, 2047));
            if (prime_inc == 0u) {
                prime_inc = 1u;
            }
            prime_dt = (float)prime_inc * (1.0f / 4294967296.0f);
            float e_amp = (float)t->v[pvi].env * (1.0f / 16777216.0f);
            prime_amp = (e_amp > 0.15f) ? e_amp : 0.15f;
        }
    }

    if (src_idx == PV_SRC_MORPH_SC_ABYS) {
        for (i = 0u; i < n; i++) {
            sc_buf[i] = ul_sc_read_sample(ti, 0u, i);
        }
        sc_ptr = sc_buf;
    }

    fl_phase_voc_render_f32(pm, pp, vi, (float)FS, ul_blk_id, 0u,
                            dt, pvi, prime_dt, prime_amp,
                            cut_mod, shape_mod, is_mono,
                            amp0, amp1, (float)VOICE_FS * (1.0f / 32768.0f),
                            sc_ptr, out_l, out_r, n);
}

static void phase_voc_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    uint32_t i;

    if (!out || n == 0u || n > CTL) {
        return;
    }
    for (i = 0u; i < n; i++) {
        fl[i] = 0.0f;
        fr[i] = 0.0f;
    }
    phase_voc_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]);
        float sf = 0.5f * (fr[i] - fl[i]);
        out[i] += (int32_t)(mf >= 0.0f ? (mf * 32768.0f + 0.5f) : (mf * 32768.0f - 0.5f));
        if (vside) {
            int32_t ss = (int32_t)(sf >= 0.0f ? (sf * 32768.0f + 0.5f) : (sf * 32768.0f - 0.5f));
            vside[i] = ss;
            if (ss != 0) {
                has_side = 1;
            }
        }
    }
    if (has_side) {
        ul_voice_side_commit();
    }
}

/* 33 Curated Phase-Vocoder, Structural Spectral Morph & SMS Presets (ZERO "INIT"):
 * {SOURCE, FREEZE, BLUR, FORMANT, PITCH/BIN, ROBOTIZE, SPECTILT, STEREO_W}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t PHASE_VOC_PRESETS[N_PHASE_VOC_PRESETS] = {
    { "SPECTRAL FREEZE", { PV_SRC_SUPERSAW, 108,  74,   6,   0,  10,   8, 108 }, { 30, 96, 120, 84 }, 14, 0, FX(0, 42, 38, 86), PAT(5)  },
    { "GHOST CHOIR",     { PV_SRC_CHOIR,     42,  86,  10,   0,   6, -10, 114 }, { 34, 96, 120, 86 }, 12, 0, FX(0, 40, 36, 88), PAT(5)  },
    { "GLASS FORMANT",   { PV_SRC_GLASS,      0,  36,  28,   0,  16,  24,  96 }, {  2, 92, 108, 74 }, 18, 0, FX(0, 28, 36, 78), PAT(6)  },
    { "METAL VOCODER",   { PV_SRC_SAW,        0,  22, -16,   0, 108,  14,  84 }, {  2, 86, 114, 42 }, 22, 0, FX(4, 24, 30, 56), PAT(1)  },
    { "CELLO SPECTRAL",  { PV_SRC_CELLO,      0,  58,  -8,   0,   4,  -8,  82 }, { 24, 92, 118, 66 }, 16, 0, FX(0, 30, 26, 72), PAT(5)  },
    { "SUB SONAR",       { PV_SRC_SONAR,     68,  64, -18,   0,  24, -14, 104 }, {  0, 94,  98, 82 }, 18, 0, FX(0, 26, 44, 86), PAT(7)  },
    { "CYBER WHISPER",   { PV_SRC_CHOIR,     18,  72,  22,   0,  86,  20, 108 }, { 16, 92, 114, 68 }, 16, 0, FX(2, 32, 38, 76), PAT(13) },
    { "GREGORIAN MORPH", { PV_SRC_CHOIR,     32,  78, -22,   0,   8, -18, 102 }, { 36, 96, 122, 84 }, 10, 0, FX(0, 36, 32, 88), PAT(5)  },
    { "CRYSTAL BLUR",    { PV_SRC_BELL,      54, 112,  16,   0,  18,  28, 120 }, { 22, 96, 118, 86 }, 14, 0, FX(0, 44, 40, 88), PAT(5)  },
    { "BRASS SPECTRAL",  { PV_SRC_SAW,        0,  28,  12,   0,  14,  18,  76 }, { 12, 88, 116, 46 }, 24, 0, FX(4, 22, 22, 54), PAT(4)  },
    { "SITAR FORMANT",   { PV_SRC_CELLO,      0,  18,  34,   0,  36,  22,  86 }, {  0, 90,  88, 56 }, 24, 0, FX(0, 20, 34, 64), PAT(3)  },
    { "ICE ORGAN",       { PV_SRC_ORGAN,     24,  48,  14,   0,  12,  26,  94 }, {  4, 90, 120, 58 }, 16, 0, FX(0, 34, 30, 76), PAT(6)  },
    { "FROZEN BELLS",    { PV_SRC_BELL,     118,  66,   8,   0,  28,  20, 116 }, {  2, 94, 112, 84 }, 18, 0, FX(0, 34, 42, 88), PAT(7)  },
    { "SPECTRAL BASS",   { PV_SRC_SAW,        0,  26, -32,   0,  18, -28,  32 }, {  2, 84, 114, 34 }, 24, 1, FX(6, 10, 14, 28), PAT(2)  },

    { "ROBOT PULSE",     { PV_SRC_SUPERSAW,   0,  16, -10,   0, 122,  10,  78 }, {  0, 82, 112, 36 }, 22, 0, FX(6, 18, 28, 48), PAT(1)  },
    { "ANGELIC PAD",     { PV_SRC_CHOIR,     88,  98,  18,   0,   0,  12, 122 }, { 40, 98, 122, 90 }, 10, 0, FX(0, 46, 40, 90), PAT(5)  },
    { "SUB ZERO BASS",   { PV_SRC_CELLO,      0,  34, -44,   0,  12, -36,  24 }, {  4, 86, 116, 36 }, 20, 1, FX(6,  8, 10, 24), PAT(8)  },
    { "PHASE PLUCK",     { PV_SRC_GLASS,      0,  20,  20,   0,  22,  16,  88 }, {  0, 90,  82, 52 }, 22, 0, FX(0, 22, 32, 62), PAT(3)  },
    { "ALIEN FORMANT",   { PV_SRC_SONAR,     20,  28,  34,   0,  58,  10, 108 }, { 10, 92, 114, 68 }, 20, 0, FX(2, 30, 42, 78), PAT(13) },
    { "NEON LEAD",       { PV_SRC_SUPERSAW,   0,  24,  16,   0,  42,  22,  80 }, {  2, 86, 116, 44 }, 24, 1, FX(4, 24, 28, 52), PAT(4)  },
    { "GLASS CHORD",     { PV_SRC_GLASS,     46,  62,   6,   0,  10,  18, 110 }, { 16, 94, 118, 76 }, 14, 0, FX(0, 36, 34, 80), PAT(6)  },
    { "HOLLOW REED",     { PV_SRC_ORGAN,      0,  44, -18,   0,  32,  -6,  84 }, { 10, 90, 116, 56 }, 18, 0, FX(0, 26, 28, 66), PAT(4)  },
    { "DRONE SHIMMER",   { PV_SRC_SUPERSAW,  96, 106,  24,   0,  20,  16, 124 }, { 38, 98, 122, 90 }, 12, 0, FX(0, 46, 42, 90), PAT(5)  },
    { "CYBERNETIC VOX",  { PV_SRC_CHOIR,      0,  32, -26,   0, 114,   8,  92 }, {  2, 86, 114, 44 }, 20, 0, FX(4, 26, 34, 60), PAT(13) },
    { "PRISM KEYS",      { PV_SRC_BELL,       0,  38,  14,   0,  16,  14,  98 }, {  2, 92, 108, 68 }, 18, 0, FX(0, 30, 34, 74), PAT(6)  },
    { "DEEP SPACE",      { PV_SRC_SONAR,     92, 116, -28,   0,  14, -22, 126 }, { 42, 98, 122, 92 }, 10, 0, FX(0, 48, 44, 92), PAT(5)  },
    /* 26 (+1): Cosmic Horror / Eldritch Monster Preset */
    { "COSMIC:SPECTRAL SHIFT", { PV_SRC_SONAR, 104, 118, -32, -12, 34, -26, 126 }, { 48, 98, 124, 96 }, 12, 0, FX(4, 44, 46, 92), PAT(13) },
    /* 27..32 (+6): PHASE-VOC v2 Dual-Source Structural Spectral Morphing + SMS */
    { "MORPH:VOX X ICE",    { PV_SRC_MORPH_VOX_ICE,  22,  68,  14,   0,  18,  16, 112 }, { 26, 94, 120, 78 }, 14, 0, FX(0, 40, 36, 86), PAT(5)  },
    { "MORPH:ABYSS X MTL",  { PV_SRC_MORPH_SUB_MTL,   0,  30, -24,   0,  72, -12,  86 }, {  4, 88, 116, 48 }, 20, 0, FX(4, 24, 30, 56), PAT(2)  },
    { "MORPH:ELDRITCH",     { PV_SRC_MORPH_CHR_VOD,  64,  92, -18,  -7,  28, -16, 120 }, { 34, 96, 122, 88 }, 12, 0, FX(2, 36, 42, 84), PAT(13) },
    { "MORPH:SIDECHAIN",    { PV_SRC_MORPH_SC_ABYS,   0,  38,   8,   0,  36,  10, 108 }, {  6, 90, 118, 62 }, 18, 0, FX(0, 32, 34, 74), PAT(6)  },
    { "SMS:CRYSTAL CHORUS", { PV_SRC_MORPH_VOX_ICE,  36,  54,  18,   0,  84,  24, 122 }, { 14, 92, 118, 76 }, 16, 0, FX(0, 42, 38, 84), PAT(5)  },
    { "COSMIC:REALITY RIFT",{ PV_SRC_MORPH_CHR_VOD,  96, 108, -28,  12,  48,  -8, 126 }, { 40, 98, 124, 92 }, 12, 0, FX(4, 44, 46, 90), PAT(13) }
};

static const char *const PHASE_VOC_CAT[N_PHASE_VOC_PRESETS] = {
    "PAD",   "VOCAL", "KEYS",  "FX",    "STRING","FX",    "VOCAL", "VOCAL",
    "PAD",   "BRASS", "PLUCK", "ORGAN", "KEYS",  "BASS",
    "LEAD",  "PAD",   "BASS",  "PLUCK", "FX",    "LEAD",  "CHORD", "WIND",
    "PAD",   "VOCAL", "KEYS",  "PAD",
    "FX",
    "VOCAL", "BASS",  "PAD",   "FX",    "CHORD", "FX"
};
_Static_assert(NELEM(PHASE_VOC_CAT) == NELEM(PHASE_VOC_PRESETS), "PHASE_VOC_CAT matches presets");

static const engine_t ENG_PHASE_VOC = {
    .name       = "PHASE-VOC",
    .page_title = { "PHASE-VOC", "SPECTRAL" },
    .edit = {
        { "SOURCE",    F_ENUM,   0, PVOC_SRC_N - 1,  1, N_PVOC_SOURCE, 0 },
        { "FREEZE",    F_PCT,    0, 127,            36, 0,             0 },
        { "BLUR",      F_PCT,    0, 127,            48, 0,             0 },
        { "FORMANT",   F_BIPCT,-64, 63,              0, 0,             0 },
        { "PITCH/BIN", F_BIPCT,-64, 63,              0, 0,             0 },
        { "ROBOTIZE",  F_PCT,    0, 127,            12, 0,             0 },
        { "SPECTILT",  F_BIPCT,-64, 63,              6, 0,             0 },
        { "STEREO W",  F_PCT,    0, 127,            96, 0,             0 },
    },
    .presets  = PHASE_VOC_PRESETS,
    .npresets = NELEM(PHASE_VOC_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E5 },
    .poly     = PVOC_POLY,
    .mem      = (uint16_t)sizeof(phase_voc_part_t),
    .keep     = 0u,
    .note_on  = phase_voc_note_on,
    .render   = phase_voc_render,
};

#endif /* UNLEASHED_ENG_PHASE_VOC_C */
