/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #83 WAVELET (ENG_WAVELET, ENGI_WAVELET = 83u) — thin Felucca adapter
 * delegating pure C11 dyadic wavelet packet synthesis to
 * firmware/src/fl_orig/kernels/wavelet_kernel.h. */
#ifndef UNLEASHED_ENG_WAVELET_C
#define UNLEASHED_ENG_WAVELET_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"
#include "../../fl_orig/kernels/wavelet_kernel.h"

#ifndef ENGI_WAVELET
#define ENGI_WAVELET 83u
#endif

#define WAVELET_MOTHER_N  FL_WV_MOTHER_N
#define WAVELET_BANDS     FL_WV_BANDS
#define N_WAVELET_PRESETS 26u

enum {
    WV_HAAR   = FL_WV_HAAR,
    WV_DB4    = FL_WV_DB4,
    WV_SYM4   = FL_WV_SYM4,
    WV_MORLET = FL_WV_MORLET,
    WV_MEXHAT = FL_WV_MEXHAT,
    WV_MEYER  = FL_WV_MEYER
};

static const char *const N_WAVELET_MOTHER[WAVELET_MOTHER_N] = {
    "HAAR", "DB4", "SYM4", "MORLET", "MEXHAT", "MEYER"
};

typedef fl_wavelet_vst_t wavelet_vst_t;

typedef struct {
    wavelet_vst_t v[NVOICE];
    uint8_t       inited;
} wavelet_part_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("WAVELET", sizeof(wavelet_part_t));
#endif
_Static_assert(sizeof(wavelet_part_t) <= 16384u, "WAVELET state exceeds 16384 B");

static void wavelet_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    wavelet_part_t *pm;
    int16_t pp[8];
    uint32_t k;

    if (ti >= NPART) {
        ti %= NPART;
    }
    if (vi >= NVOICE) {
        return;
    }

    pm = (wavelet_part_t *)ENG_MEM(ti);
    for (k = 0u; k < 8u; k++) {
        pp[k] = t->p[P_E0 + k];
    }
    fl_wavelet_note_on(&pm->v[vi], pp, vi, (uint8_t)v->vel);
}

static void wavelet_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    wavelet_part_t *pm;
    wavelet_vst_t *vs;
    const int16_t *p = t->p;
    int16_t pp[8];
    uint32_t k, n_act = 0u, vi_k;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= NVOICE) {
        return;
    }
    if (ti >= NPART) {
        ti %= NPART;
    }

    pm = (wavelet_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    if (!vs->inited) {
        wavelet_note_on(t, v);
    }

    for (k = 0u; k < 8u; k++) {
        pp[k] = p[P_E0 + k];
    }
    for (vi_k = 0u; vi_k < NVOICE; vi_k++) {
        if (t->v[vi_k].active) {
            n_act++;
        }
    }

    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;
    float cut_mod   = m ? ((float)m->cutoff * (0.50f / (127.0f * 256.0f))) : 0.0f;
    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u) {
        base_inc = 1u;
    }
    float dt_1x = (float)base_inc * (1.0f / 4294967296.0f);
    float dec_01 = (float)clamp(p[P_DEC], 0, 127) * (1.0f / 127.0f);
    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    uint8_t is_mono = (uint8_t)(p[P_VOICE] == V_MONO ? 1u : 0u);

    fl_wavelet_render_f32(vs, pp, (float)FS, vi, dt_1x, cut_mod, shape_mod, dec_01,
                          is_mono, n_act, amp0, amp1, (float)VOICE_FS * (1.0f / 32768.0f),
                          out_l, out_r, n);
}

static void wavelet_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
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
    wavelet_render_f32(t, v, fl, fr, n, m);

    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]);
        float sf = 0.5f * (fr[i] - fl[i]);
        out[i] += (int32_t)(mf >= 0.0f ? (mf * 32768.0f + 0.5f) : (mf * 32768.0f - 0.5f));
        if (sf != 0.0f) {
            vside[i] = (int32_t)(sf >= 0.0f ? (sf * 32768.0f + 0.5f) : (sf * 32768.0f - 0.5f));
            has_side = 1;
        } else {
            vside[i] = 0;
        }
    }
    if (has_side) {
        ul_voice_side_commit();
    }
}

/* 26 Curated Dyadic Wavelet Presets (ZERO "INIT"):
 * {MOTHER, SCALE TILT, DETAIL, THRESHOLD, MORPH, TRANSIENT, PITCH/OCT, STEREO W}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t WAVELET_PRESETS[N_WAVELET_PRESETS] = {
    { "MORLET BELL",    { WV_MORLET,  14,  86,  18,  24,  76,   0,  68 }, {  0, 96,  78, 78 }, 22, 0, FX(0, 22, 34, 72), PAT(7)  },
    { "DB4 PAD",        { WV_DB4,    -16,  72,   6,  42,  12,   0,  86 }, { 40, 96, 120, 84 }, 14, 0, FX(0, 44, 34, 80), PAT(5)  },
    { "HAAR ACID",      { WV_HAAR,    26,  98,  28,  18,  64, -12,  24 }, {  0, 74,  82, 26 }, 42, 1, FX(10,12, 20, 26), PAT(1)  },
    { "FRACTAL PLUCK",  { WV_DB4,     18,  92,  46,  38,  84,  12,  62 }, {  0, 92,  66, 48 }, 32, 0, FX(2, 20, 32, 54), PAT(3)  },
    { "SYMLET FLUTE",   { WV_SYM4,   -10,  58,   8,  22,  24,   0,  36 }, { 14, 88, 114, 46 }, 18, 1, FX(0, 18, 26, 56), PAT(4)  },
    { "RICKER SUB",     { WV_MEXHAT, -38,  52,  10,  14,  48, -32,   8 }, {  0, 78,  98, 28 }, 28, 1, FX(6,  6,  4, 16), PAT(8)  },
    { "DYADIC CHOIR",   { WV_MEYER,    6,  76,  12,  52,  18,   0,  90 }, { 34, 96, 120, 78 }, 16, 0, FX(0, 40, 32, 78), PAT(5)  },
    { "SPARSE CRYSTAL", { WV_MORLET,  34, 102,  62,  44,  68,  28,  82 }, {  0, 96,  76, 80 }, 24, 0, FX(0, 30, 38, 78), PAT(7)  },

    { "WAVELET PERC",   { WV_HAAR,    16,  94,  54,  34, 108,  -8,  48 }, {  0, 92,  58, 38 }, 30, 0, FX(4, 12, 24, 46), PAT(12) },
    { "BRASS TRANSIENT",{ WV_DB4,     12,  82,  14,  28,  56,   0,  46 }, {  8, 86, 114, 44 }, 28, 0, FX(2, 20, 22, 48), PAT(4)  },
    { "GLASS HARP",     { WV_MORLET,  24,  78,  26,  32,  72,  16,  74 }, {  0, 96,  74, 68 }, 22, 0, FX(0, 26, 32, 68), PAT(3)  },
    { "SPECTRAL ORGAN", { WV_SYM4,     4,  84,   4,  36,  10,   0,  58 }, {  0, 84, 122, 36 }, 12, 0, FX(0, 28, 18, 52), PAT(6)  },
    { "GLITCH GRAIN",   { WV_HAAR,    30, 108,  72,  64,  96,  24,  78 }, {  0, 90,  72, 44 }, 34, 0, FX(6, 24, 36, 56), PAT(13) },
    { "SILK PAD",       { WV_MEYER,  -12,  66,   4,  46,  14,  -6,  88 }, { 42, 96, 120, 86 }, 14, 0, FX(0, 44, 34, 82), PAT(5)  },
    { "BAMBOO PIPE",    { WV_SYM4,    -4,  62,  22,  16,  64,   8,  42 }, {  2, 88,  98, 44 }, 22, 1, FX(0, 14, 24, 52), PAT(4)  },
    { "TIBET CHIME",    { WV_MORLET,  20,  90,  30,  58,  82,  20,  84 }, {  0, 98,  72, 88 }, 24, 0, FX(0, 32, 40, 84), PAT(7)  },

    { "MODULAR FOLD",   { WV_DB4,     28, 104,  34,  78,  52,  12,  64 }, {  2, 86, 108, 44 }, 32, 1, FX(6, 24, 28, 48), PAT(4)  },
    { "WAVE BASS",      { WV_MEXHAT, -24,  78,  16,  24,  58, -24,  12 }, {  0, 76,  92, 28 }, 32, 1, FX(6,  8,  8, 18), PAT(2)  },
    { "MEYER STRINGS",  { WV_MEYER,    2,  74,   8,  34,  16,   0,  84 }, { 34, 94, 120, 76 }, 16, 0, FX(0, 38, 28, 76), PAT(5)  },
    { "HAAR CLAVI",     { WV_HAAR,    18,  86,  24,  16,  76,   0,  44 }, {  0, 88,  66, 38 }, 30, 0, FX(2, 16, 22, 44), PAT(3)  },
    { "DB4 LEAD",       { WV_DB4,     22,  90,  20,  48,  46,   8,  52 }, {  2, 84, 112, 42 }, 28, 1, FX(4, 22, 26, 48), PAT(4)  },
    { "SHIMMER DWT",    { WV_MORLET,  38,  96,  38,  62,  44,  32,  96 }, { 36, 96, 120, 86 }, 18, 0, FX(0, 46, 38, 86), PAT(5)  },
    { "KOTO PACKET",    { WV_MEXHAT,  12,  84,  42,  26,  88,   6,  56 }, {  0, 94,  68, 54 }, 28, 0, FX(0, 18, 30, 56), PAT(3)  },
    { "CYBER REED",     { WV_SYM4,    24,  96,  28,  72,  42,  14,  60 }, {  4, 86, 110, 44 }, 30, 1, FX(4, 24, 28, 50), PAT(4)  },

    { "KALIMBA DWT",    { WV_MEXHAT,   6,  74,  34,  20,  92,   0,  50 }, {  0, 94,  64, 52 }, 24, 0, FX(0, 18, 28, 54), PAT(12) },
    { "VOCAL PACKET",   { WV_MEYER,   10,  82,  18,  64,  28,   6,  76 }, { 18, 92, 116, 62 }, 22, 0, FX(0, 32, 30, 68), PAT(5)  },
};

static const char *const WAVELET_CAT[N_WAVELET_PRESETS] = {
    "KEYS",   "PAD",    "BASS",   "PLUCK",  "WIND",   "BASS",   "VOCAL",  "KEYS",
    "PERC",   "BRASS",  "PLUCK",  "ORGAN",  "FX",     "PAD",    "WIND",   "KEYS",
    "LEAD",   "BASS",   "STRING", "KEYS",   "LEAD",   "PAD",    "PLUCK",  "LEAD",
    "PERC",   "VOCAL"
};
_Static_assert(NELEM(WAVELET_CAT) == NELEM(WAVELET_PRESETS), "WAVELET_CAT matches presets");

static const engine_t ENG_WAVELET = {
    .name       = "WAVELET",
    .page_title = { "WAVELET", "PACKET" },
    .edit = {
        { "MOTHER",     F_ENUM,  0,  WAVELET_MOTHER_N - 1,  3, N_WAVELET_MOTHER, 0 },
        { "SCALE TILT", F_BIPCT,-64,                   63,  0, 0,                0 },
        { "DETAIL",     F_PCT,   0,                   127, 64, 0,                0 },
        { "THRESHOLD",  F_PCT,   0,                   127, 18, 0,                0 },
        { "MORPH",      F_PCT,   0,                   127, 24, 0,                0 },
        { "TRANSIENT",  F_PCT,   0,                   127, 40, 0,                0 },
        { "PITCH/OCT",  F_BIPCT,-64,                   63,  0, 0,                0 },
        { "STEREO W",   F_PCT,   0,                   127, 56, 0,                0 },
    },
    .presets  = WAVELET_PRESETS,
    .npresets = NELEM(WAVELET_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E4 },
    .poly     = NVOICE,
    .mem      = (uint16_t)sizeof(wavelet_part_t),
    .keep     = 0u,
    .note_on  = wavelet_note_on,
    .render   = wavelet_render,
};

#endif /* UNLEASHED_ENG_WAVELET_C */
