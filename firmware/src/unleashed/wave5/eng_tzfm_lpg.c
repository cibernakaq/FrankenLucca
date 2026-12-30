/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #71 TZFM-LPG (ENG_TZFM_LPG, ENGI_TZFM_LPG = 71u):
 *   West Coast Through-Zero FM + Multi-Stage Buchla Wavefolder + Vactrol LPG
 *
 *   DSP Architecture:
 *     1. Dual-Oscillator Complex Through-Zero FM (2x HIIR oversampled):
 *        - Carrier + Modulator with continuous Symmetry/Morph (Sine -> Tri -> Complex)
 *        - 16-ratio West Coast quantizer (1:2 .. 7:1, PHI, SQ2, BELL) + free DETUNE
 *        - Bipolar FM IDX: (+) Linear TZFM reversing carrier phase cleanly through zero,
 *          (-) Exponential + Linear TZFM with pitch-compensated exponential core
 *     2. Multi-Stage Buchla Wavefolder (ADAA2 periodic Chebyshev fold + diode round-off):
 *        - FOLD drive + ASYM symmetry bias (even/odd harmonics) + HF tilt presence
 *        - HIIR 4-coeff polyphase halfband 2x -> 1x decimation (-63.8 dB stopband)
 *     3. Vactrol Low Pass Gate (LPG):
 *        - 3 modes: BOTH (VCA+Filter), LPF (Filter Only), PING (Vactrol Ping)
 *        - Nonlinear CdS optical memory decay (~1.8 ms LED attack, slow S-curve tail,
 *          brightness closing faster than amplitude, soft tanh-saturated liquid resonance)
 *
 *   Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 *   native ENG_RENDER_F32 float32 + legacy int32 .render wrapper, sizeof(tzfm_lpg_part_t) <= 34816 B.
 */
#ifndef UNLEASHED_ENG_TZFM_LPG_C
#define UNLEASHED_ENG_TZFM_LPG_C

#include "../ul_dsp_compat.h"
#include "../../fl_orig/kernels/tzfm_lpg_kernel.h"

#ifndef ENGI_TZFM_LPG
#define ENGI_TZFM_LPG 71u
#endif

#define TZFM_LPG_RATIO_N FL_TZFM_LPG_RATIO_N
#define TZFM_LPG_MODE_N  FL_TZFM_LPG_MODE_N

enum {
    TZFM_LPG_BOTH = FL_TZFM_LPG_BOTH,
    TZFM_LPG_LPF  = FL_TZFM_LPG_LPF,
    TZFM_LPG_PING = FL_TZFM_LPG_PING
};

static const char *const N_TZFM_RATIO[TZFM_LPG_RATIO_N] = {
    "1:2", "2:3", "3:4", "1:1", "5:4", "4:3", "3:2", "2:1",
    "5:2", "3:1", "4:1", "5:1", "7:1", "PHI", "SQ2", "BELL"
};

static const char *const N_TZFM_LPG_MODE[TZFM_LPG_MODE_N] = {
    "BOTH", "LPF", "PING"
};

typedef struct {
    fl_tzfm_voice_t v[NVOICE];
    uint8_t         inited;
} tzfm_lpg_part_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("TZFM-LPG", sizeof(tzfm_lpg_part_t));
#else
_Static_assert(sizeof(tzfm_lpg_part_t) <= 34816u, "TZFM-LPG state over ENG_MEM_PART");
#endif

static void tzfm_lpg_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    if (ti >= NPART) ti %= NPART;
    if (vi >= NVOICE) return;
    tzfm_lpg_part_t *pm = (tzfm_lpg_part_t *)ENG_MEM(ti);
    int16_t params[8];
    uint32_t k;
    for (k = 0u; k < 8u; k++) params[k] = t->p[P_E0 + k];
    int do_fade = (v->env != 0 || v->env_out != 0) ? 1 : 0;
    fl_tzfm_note_on(&pm->v[vi], params, vi, (uint8_t)v->vel, do_fade);
}

static void tzfm_lpg_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    if (!out_l || !out_r || n == 0u || n > CTL || vi >= NVOICE) return;
    if (ti >= NPART) ti %= NPART;
    tzfm_lpg_part_t *pm = (tzfm_lpg_part_t *)ENG_MEM(ti);
    fl_tzfm_voice_t *vs = &pm->v[vi];
    if (!vs->inited) tzfm_lpg_note_on(t, v);

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u) base_inc = 1u;
    float dt_c_1x   = flm_clampf((float)base_inc * (1.0f / 4294967296.0f), 1e-5f, 0.42f);
    float dec01     = (float)clamp(t->p[P_DEC], 0, 127) * (1.0f / 127.0f);
    float amp0      = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1      = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float env_q15   = m ? flm_clampf((float)m->envq15 * (1.0f / 32768.0f), 0.0f, 1.0f) : 1.0f;
    float vfs_scale = (float)VOICE_FS * (1.0f / 32768.0f) * 0.38f;
    float cut_mod   = m ? ((float)m->cutoff * (1.0f / (127.0f * 256.0f))) : 0.0f;
    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.55f / 16384.0f)) : 0.0f;

    fl_orig_voice_in_t in;
    uint32_t k;
    memset(&in, 0, sizeof(in));
    in.sample_rate = (float)FS;
    in.vel_raw = (float)v->vel;
    in.gate = v->gate ? 1u : 0u;
    for (k = 0u; k < 8u; k++) in.p[k] = t->p[P_E0 + k];

    fl_tzfm_render_f32(vs, &in, vi, dt_c_1x, dec01, amp0, amp1, env_q15, vfs_scale,
                       cut_mod, shape_mod, (t->p[P_VOICE] == V_MONO), out_l, out_r, n);
}

static void tzfm_lpg_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    uint32_t i;

    if (!out || n == 0u || n > CTL)
        return;

    for (i = 0u; i < n; i++) {
        fl[i] = 0.0f;
        fr[i] = 0.0f;
    }
    tzfm_lpg_render_f32(t, v, fl, fr, n, m);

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
    if (has_side)
        ul_voice_side_commit();
}

/* 24 Curated, Level-Matched West Coast Presets (ZERO "INIT"):
 * {RATIO, DETUNE, FM_IDX, MORPH, FOLD, ASYM, LPG_MOD, VACTROL}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t TZFM_LPG_PRESETS[24] = {
    { "BUCHLA PLUCK", {  3,   2,  32,  28,  62,  14, TZFM_LPG_BOTH,  84 }, {  0, 92,  72, 54 }, 28, 0, FX(0, 22, 28, 52), PAT(3)  },
    { "TZFM BASS",  {  0,   0,  42,  18,  54, -18, TZFM_LPG_BOTH,  66 }, {  0, 76,  86, 32 }, 34, 1, FX(6, 10, 12, 22), PAT(2)  },
    { "WEST COAST BONGOS",  { 14,   6, -36,  20,  38,  12, TZFM_LPG_PING,  84 }, {  0, 94,  66, 42 }, 30, 0, FX(0, 14, 24, 46), PAT(12) },
    { "VACTROL BELL", { 15,   0,  48,  10,  28,   8, TZFM_LPG_PING,  94 }, {  0, 96,  60, 76 }, 24, 0, FX(0, 26, 36, 70), PAT(7)  },
    { "WEST COAST LEAD",  {  6,   8,  38,  56,  68,  22, TZFM_LPG_LPF,   88 }, {  2, 82, 108, 44 }, 26, 1, FX(4, 24, 26, 44), PAT(4)  },
    { "SOLAR FOLD", {  3,  10,  22,  64,  86, -24, TZFM_LPG_LPF,   72 }, { 38, 94, 118, 82 }, 18, 0, FX(0, 44, 34, 76), PAT(5)  },
    { "METALLIC",   { 13,  14,  56,  42,  78,  32, TZFM_LPG_BOTH,  96 }, {  0, 90,  76, 68 }, 22, 0, FX(4, 28, 38, 68), PAT(7)  },
    { "WOOD LPG",   {  7,  -4,  28,  46,  32, -10, TZFM_LPG_PING,  80 }, {  0, 94,  66, 44 }, 26, 0, FX(0, 12, 22, 48), PAT(3)  },

    { "SUB ZERO",   {  0,   3, -28,  12,  40,  10, TZFM_LPG_BOTH,  56 }, {  0, 78, 100, 28 }, 30, 1, FX(6,  8,  0, 16), PAT(8)  },
    { "KOTO ZERO",  {  9,   4,  44,  52,  58,  26, TZFM_LPG_PING,  86 }, {  0, 94,  64, 56 }, 32, 0, FX(0, 18, 32, 56), PAT(3)  },
    { "ACID FOLD",  {  3,  -6, -48,  78,  96, -34, TZFM_LPG_BOTH,  80 }, {  0, 76,  80, 26 }, 42, 1, FX(10,12, 22, 28), PAT(1)  },
    { "DRIFT PAD",  {  6,  12,  18,  48,  44,  16, TZFM_LPG_LPF,   68 }, { 42, 96, 118, 88 }, 14, 0, FX(0, 48, 36, 80), PAT(5)  },
    { "GLASS TINE", { 10,   2,  34,   8,  32,   6, TZFM_LPG_BOTH,  86 }, {  0, 90,  72, 62 }, 20, 0, FX(0, 26, 26, 56), PAT(6)  },
    { "WEST COAST KALIMBA", {  7,   0,  26,  38,  36, -14, TZFM_LPG_PING,  84 }, {  0, 94,  62, 52 }, 24, 0, FX(0, 18, 28, 54), PAT(3)  },
    { "LIQUID RESONATOR", {  5,  -8, -32,  62,  74,  28, TZFM_LPG_LPF,  108 }, {  2, 78,  98, 42 }, 36, 1, FX(4, 26, 30, 50), PAT(1)  },
    { "THRU FM",    {  3,   5,  58,  16,  36,   0, TZFM_LPG_BOTH,  84 }, {  0, 88,  92, 54 }, 24, 0, FX(0, 28, 24, 52), PAT(6)  },

    { "CYBER PLUCK",  { 11, -10, -52,  84,  88, -28, TZFM_LPG_BOTH,  92 }, {  0, 90,  76, 46 }, 34, 0, FX(6, 22, 34, 48), PAT(13) },
    { "WEST COAST BRASS",   {  3,   4, -34,  72,  76,  20, TZFM_LPG_LPF,   82 }, { 10, 86, 110, 44 }, 30, 0, FX(4, 22, 20, 46), PAT(4)  },
    { "KICK PING",  {  0,   0, -54,  14,  44,   8, TZFM_LPG_PING,  70 }, {  0, 92,  64, 36 }, 38, 1, FX(8,  0,  8, 18), PAT(12) },
    { "VACTROL CHIME",  { 12,   3,  40,  12,  42, -12, TZFM_LPG_PING,  98 }, {  0, 96,  62, 80 }, 22, 0, FX(0, 30, 38, 74), PAT(7)  },
    { "SHIMMER FOLD", {  7,  11,  26,  58,  92,  34, TZFM_LPG_LPF,   78 }, { 36, 94, 118, 84 }, 18, 0, FX(0, 46, 38, 82), PAT(5)  },
    { "RESONANT GONG",  { 15, -16, -46,  44,  82, -30, TZFM_LPG_PING, 104 }, {  4, 96,  66, 86 }, 26, 0, FX(4, 32, 42, 82), PAT(8)  },
    { "DARK ORGAN", {  1,   6,  24,  88,  52,  18, TZFM_LPG_LPF,   62 }, {  2, 84, 118, 42 }, 14, 0, FX(0, 34, 20, 52), PAT(6)  },
    { "WEST COAST TAPE",  {  4,   9,  30,  36,  64, -16, TZFM_LPG_BOTH,  70 }, { 24, 92, 112, 76 }, 16, 0, FX(2, 40, 34, 72), PAT(5)  },
};

static const char *const TZFM_LPG_CAT[24] = {
    "PLUCK", "BASS", "PERC", "KEYS", "LEAD", "PAD",  "FX",   "PERC",
    "BASS",  "PLUCK","BASS", "PAD",  "KEYS", "PLUCK","LEAD", "KEYS",
    "PLUCK", "LEAD", "PERC", "KEYS", "PAD",  "FX",   "KEYS", "PAD"
};
_Static_assert(NELEM(TZFM_LPG_CAT) == NELEM(TZFM_LPG_PRESETS), "TZFM_LPG_CAT matches presets");

static const engine_t ENG_TZFM_LPG = {
    .name       = "TZFM-LPG",
    .page_title = { "TZFM", "LPG" },
    .edit = {
        { "RATIO",   F_ENUM,   0, TZFM_LPG_RATIO_N - 1,  3, N_TZFM_RATIO,    0 },
        { "DETUNE",  F_BIPCT,-64,                   63,  0, 0,               0 },
        { "FM IDX",  F_BIPCT,-64,                   63, 32, 0,               0 },
        { "MORPH",   F_PCT,    0,                  127, 24, 0,               0 },
        { "FOLD",    F_PCT,    0,                  127, 48, 0,               0 },
        { "ASYM",    F_BIPCT,-64,                   63,  0, 0,               0 },
        { "LPG MOD", F_ENUM,   0,  TZFM_LPG_MODE_N - 1,  0, N_TZFM_LPG_MODE, 0 },
        { "VACTROL", F_CUTOFF, 0,                  127, 78, 0,               0 },
    },
    .presets  = TZFM_LPG_PRESETS,
    .npresets = NELEM(TZFM_LPG_PRESETS),
    .knob     = { P_E2, P_E4, P_E7, P_E0 },
    .poly     = NVOICE,
    .mem      = (uint16_t)sizeof(tzfm_lpg_part_t),
    .keep     = 0u,
    .note_on  = tzfm_lpg_note_on,
    .render   = tzfm_lpg_render,
};

#endif /* UNLEASHED_ENG_TZFM_LPG_C */
