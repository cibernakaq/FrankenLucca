/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #76 GENDYN (ENG_GENDYN, ENGI_GENDYN = 76u) — thin Felucca adapter
 * delegating pure C11 Xenakis dynamic stochastic synthesis to
 * firmware/src/fl_orig/kernels/gendyn_kernel.h. */
#ifndef UNLEASHED_ENG_GENDYN_C
#define UNLEASHED_ENG_GENDYN_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "../../fl_orig/kernels/gendyn_kernel.h"

#ifndef ENGI_GENDYN
#define ENGI_GENDYN 76u
#endif

#define GD_K_MIN         FL_GD_K_MIN
#define GD_K_MAX         FL_GD_K_MAX
#define GD_DIST_N        FL_GD_DIST_N
#define N_GENDYN_PRESETS 26u

enum { GD_DIST_UNIFORM = 0, GD_DIST_CAUCHY, GD_DIST_LOGISTIC, GD_DIST_SINUS, GD_DIST_ARCSINE, GD_DIST_EXPONEN };

static const char *const N_GENDYN_DIST[GD_DIST_N] = {
    "UNIFORM", "CAUCHY", "LOGISTIC", "SINUS", "ARCSINE", "EXPONEN"
};

typedef fl_gendyn_vst_t gendyn_vst_t;

typedef struct {
    gendyn_vst_t v[NVOICE];
    uint8_t      inited;
} gendyn_part_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("GENDYN", sizeof(gendyn_part_t));
#endif
_Static_assert(sizeof(gendyn_part_t) <= 24576u, "GENDYN state exceeds 24576 B");

static void gendyn_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    if (ti >= NPART) ti %= NPART;
    if (vi >= NVOICE) return;
    gendyn_part_t *pm = (gendyn_part_t *)ENG_MEM(ti);
    int16_t pp[8];
    for (int k = 0; k < 8; k++) pp[k] = t->p[P_E0 + k];
    uint32_t base_inc = pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u) base_inc = 1u;
    float dt_1x = (float)base_inc * (1.0f / 4294967296.0f);
    uint32_t seed = (v->age + 1u) * 0x9E3779B1u ^ (vi * 0x85EBCA77u) ^ (ti * 0x27D4EB2Fu) ^ (uint32_t)v->note;
    fl_gendyn_note_on(&pm->v[vi], pp, vi, (uint8_t)v->vel, dt_1x, seed);
}

static void gendyn_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    if (!out_l || !out_r || n == 0u || n > CTL || vi >= NVOICE) return;
    if (ti >= NPART) ti %= NPART;
    gendyn_part_t *pm = (gendyn_part_t *)ENG_MEM(ti);
    gendyn_vst_t *vs = &pm->v[vi];
    if (!vs->inited) gendyn_note_on(t, v);

    int16_t pp[8];
    for (int k = 0; k < 8; k++) pp[k] = t->p[P_E0 + k];
    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;
    float cut_mod   = m ? ((float)m->cutoff * (1.0f / (127.0f * 256.0f))) : 0.0f;
    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u) base_inc = 1u;
    float dt_1x = (float)base_inc * (1.0f / 4294967296.0f);
    uint32_t n_act = 0u;
    for (uint32_t k = 0u; k < NVOICE; k++) { if (t->v[k].active) n_act++; }
    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    fl_gendyn_render_f32(vs, pp, (float)FS, dt_1x, shape_mod, cut_mod,
                         (uint8_t)(t->p[P_VOICE] == V_MONO ? 1u : 0u),
                         amp0, amp1, n_act, (float)VOICE_FS * (1.0f / 32768.0f), out_l, out_r, n);
}

static void gendyn_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    if (!out || n == 0u || n > CTL) return;
    for (uint32_t i = 0u; i < n; i++) { fl[i] = 0.0f; fr[i] = 0.0f; }
    gendyn_render_f32(t, v, fl, fr, n, m);
    for (uint32_t i = 0u; i < n; i++) {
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
    if (has_side) ul_voice_side_commit();
}

static const preset_t GENDYN_PRESETS[N_GENDYN_PRESETS] = {
    { "ARCSINE PAD",      { 16, GD_DIST_ARCSINE,   16,  22,  92, 118,  72, 108 }, { 42, 96, 120, 92 }, 14, 0, FX(0, 44, 38, 86), PAT(5)  },
    { "BOWED WIRE",       { 15, GD_DIST_ARCSINE,   18,  34,  88, 122,  86,  64 }, { 28, 92, 114, 62 }, 18, 0, FX(0, 26, 28, 66), PAT(5)  },
    { "BREATH REED",      { 12, GD_DIST_LOGISTIC,  22,  30,  76, 120,  68,  34 }, { 14, 86, 108, 42 }, 22, 1, FX(0, 18, 22, 50), PAT(4)  },
    { "BROKEN TAPE",      { 16, GD_DIST_LOGISTIC,  58,  26,  42,  52,  58,  78 }, { 18, 92, 110, 70 }, 16, 0, FX(4, 38, 36, 74), PAT(5)  },
    { "BROWNIAN BELL",    { 14, GD_DIST_UNIFORM,   10,  46, 108, 126, 116,  72 }, {  0, 82,   8, 88 }, 28, 0, FX(0, 26, 40, 84), PAT(7)  },
    { "CAUCHY ORGAN",     { 12, GD_DIST_CAUCHY,     8,  20, 112, 127,  88,  48 }, {  2, 84, 120, 28 }, 10, 0, FX(0, 24, 16, 46), PAT(6)  },
    { "CAUCHY PERC",      {  6, GD_DIST_CAUCHY,    94, 114,  18,  44, 120,  76 }, {  0, 56,   0, 24 }, 40, 0, FX(8, 14, 24, 46), PAT(12) },
    { "CHAOTIC PLUCK",    { 10, GD_DIST_EXPONEN,   62,  82,  64, 108, 112,  56 }, {  0, 68,   0, 38 }, 36, 0, FX(2, 20, 30, 56), PAT(3)  },
    { "DRIFT LEAD",       { 12, GD_DIST_SINUS,     14,  14,  96, 124,  92,  32 }, {  2, 82, 112, 34 }, 20, 1, FX(0, 22, 28, 48), PAT(4)  },
    { "ELASTIC BRASS",    { 12, GD_DIST_SINUS,     22,  52,  94, 120,  86,  42 }, { 12, 84, 108, 36 }, 30, 0, FX(2, 18, 18, 44), PAT(6)  },
    { "ELASTIC PLUCK",    { 11, GD_DIST_SINUS,     28,  48,  98, 124, 106,  46 }, {  0, 62,   0, 30 }, 34, 0, FX(0, 18, 26, 48), PAT(3)  },
    { "ELECTRIC VIOLIN",  { 14, GD_DIST_ARCSINE,   26,  42,  84, 118,  98,  52 }, { 22, 88, 116, 48 }, 20, 1, FX(2, 22, 24, 54), PAT(4)  },
    { "FRACTAL CHIME",    { 16, GD_DIST_ARCSINE,   36,  78, 110, 118, 122,  92 }, {  0, 90,   0, 92 }, 24, 0, FX(0, 30, 42, 86), PAT(7)  },
    { "GHOST CHOIR",      { 16, GD_DIST_LOGISTIC,  28,  34,  58,  98,  64, 114 }, { 48, 96, 122, 96 }, 12, 0, FX(0, 44, 36, 88), PAT(5)  },
    { "GLASS FRACTAL",    { 16, GD_DIST_CAUCHY,    46,  92, 116, 114, 126,  84 }, {  0, 76,   0, 82 }, 32, 0, FX(0, 26, 38, 78), PAT(7)  },
    { "GLITCH BASS",      {  8, GD_DIST_CAUCHY,    76,  94,  24, 116,  54,  12 }, {  0, 66,  72, 18 }, 38, 1, FX(8,  6, 10, 18), PAT(2)  },
    { "INDUSTRIAL SWARM", { 16, GD_DIST_CAUCHY,   112, 118,  12,  24, 118, 112 }, {  4, 92, 116, 62 }, 24, 0, FX(10,28, 34, 66), PAT(13) },
    { "LOGISTIC KEYS",    { 12, GD_DIST_LOGISTIC,   4,   6, 118, 127,  84,  38 }, {  0, 74,  36, 48 }, 22, 0, FX(0, 22, 24, 52), PAT(6)  },
    { "NOISE FLUTE",      { 14, GD_DIST_UNIFORM,   64,  48,  34,  96,  76,  66 }, { 18, 88, 110, 52 }, 18, 1, FX(0, 22, 32, 66), PAT(4)  },
    { "STOCHASTIC STRING",{ 14, GD_DIST_LOGISTIC,  18,  26,  86, 122,  82,  76 }, { 30, 94, 118, 72 }, 14, 0, FX(0, 34, 24, 72), PAT(5)  },
    { "STOCHASTIC VOX",   { 14, GD_DIST_LOGISTIC,  40,  42,  68, 110,  72,  86 }, { 26, 92, 114, 68 }, 20, 0, FX(0, 32, 30, 72), PAT(5)  },
    { "SUB RUMBLE",       { 10, GD_DIST_UNIFORM,   12,  16,  92, 126,  30,   0 }, {  0, 72, 108, 22 }, 26, 1, FX(6,  4,  4, 16), PAT(2)  },
    { "SWARM PAD",        { 16, GD_DIST_SINUS,     48,  42,  64,  80,  78, 120 }, { 52, 98, 124, 96 }, 12, 0, FX(0, 46, 40, 88), PAT(5)  },
    { "TREMOR BASS",      {  8, GD_DIST_EXPONEN,   42,  58,  46, 122,  48,  10 }, {  0, 68,  86, 20 }, 34, 1, FX(6,  6,  4, 14), PAT(8)  },
    { "WATER GENDYN",     { 14, GD_DIST_EXPONEN,   44,  54,  74,  92,  84,  88 }, {  0, 76,   0, 68 }, 26, 0, FX(0, 28, 42, 82), PAT(7)  },
    { "XENAKIS LEAD",     {  7, GD_DIST_CAUCHY,    72,  88,  32,  94, 116,  36 }, {  0, 82, 112, 34 }, 26, 1, FX(6, 20, 28, 48), PAT(4)  },
};

static const char *const GENDYN_CAT[N_GENDYN_PRESETS] = {
    "PAD",    "STRING", "WIND",   "FX",     "KEYS",   "ORGAN",  "PERC",   "PLUCK",
    "LEAD",   "BRASS",  "PLUCK",  "STRING", "KEYS",   "VOCAL",  "KEYS",   "BASS",
    "FX",     "KEYS",   "WIND",   "STRING", "VOCAL",  "BASS",   "PAD",    "BASS",
    "FX",     "LEAD"
};
_Static_assert(NELEM(GENDYN_CAT) == NELEM(GENDYN_PRESETS), "GENDYN_CAT matches presets");

static const engine_t ENG_GENDYN = {
    .name       = "GENDYN",
    .page_title = { "WALK", "TONE" },
    .edit = {
        { "SEGMENTS", F_INT,    GD_K_MIN,  GD_K_MAX, 12, 0,             0 },
        { "DIST",     F_ENUM,   0,         GD_DIST_N - 1, 0, N_GENDYN_DIST, 0 },
        { "TIME STEP",F_PCT,    0,         127,      32, 0,             0 },
        { "AMP STEP", F_PCT,    0,         127,      44, 0,             0 },
        { "BARRIER",  F_PCT,    0,         127,      72, 0,             0 },
        { "PITCH LK", F_PCT,    0,         127,      96, 0,             0 },
        { "CUTOFF",   F_CUTOFF, 0,         127,      92, 0,             0 },
        { "STEREO W", F_PCT,    0,         127,      56, 0,             0 },
    },
    .presets  = GENDYN_PRESETS,
    .npresets = NELEM(GENDYN_PRESETS),
    .knob     = { P_E2, P_E3, P_E5, P_E6 },
    .poly     = NVOICE,
    .mem      = (uint16_t)sizeof(gendyn_part_t),
    .keep     = 0u,
    .note_on  = gendyn_note_on,
    .render   = gendyn_render,
};

#endif /* UNLEASHED_ENG_GENDYN_C */
