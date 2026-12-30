/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #77 CHEBYSHEV (ENG_CHEBYSHEV, ENGI_CHEBYSHEV = 77u) — thin Felucca adapter
 * delegating pure C11 Chebyshev waveshaper synthesis to
 * firmware/src/fl_orig/kernels/chebyshev_kernel.h. */
#ifndef UNLEASHED_ENG_CHEBYSHEV_C
#define UNLEASHED_ENG_CHEBYSHEV_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"
#include "../../fl_orig/kernels/chebyshev_kernel.h"

#ifndef ENGI_CHEBYSHEV
#define ENGI_CHEBYSHEV 77u
#endif

#define CHEBY_BANKS         FL_CHEBY_BANKS
#define CHEBY_SNAPS         FL_CHEBY_SNAPS
#define CHEBY_ORDER         FL_CHEBY_ORDER
#define N_CHEBYSHEV_PRESETS 26u

enum { CHEBY_BANK_HARM = 0, CHEBY_BANK_VOCAL, CHEBY_BANK_METAL, CHEBY_BANK_ORGAN };

static const char *const N_CHEBYSHEV_BANK[CHEBY_BANKS] = {
    "HARMONIC", "VOCAL", "METALLIC", "ORGAN"
};

typedef fl_chebyshev_vst_t chebyshev_vst_t;

typedef struct {
    chebyshev_vst_t v[NVOICE];
    uint8_t         inited;
} chebyshev_part_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("CHEBYSHEV", sizeof(chebyshev_part_t));
#endif
_Static_assert(sizeof(chebyshev_part_t) <= 16384u, "CHEBYSHEV state exceeds 16384 B");

static void chebyshev_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    if (ti >= NPART) ti %= NPART;
    if (vi >= NVOICE) return;
    chebyshev_part_t *pm = (chebyshev_part_t *)ENG_MEM(ti);
    int16_t pp[8];
    for (int k = 0; k < 8; k++) pp[k] = t->p[P_E0 + k];
    fl_cheby_note_on(&pm->v[vi], pp, vi, (uint8_t)v->vel);
}

static void chebyshev_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    if (!out_l || !out_r || n == 0u || n > CTL || vi >= NVOICE) return;
    if (ti >= NPART) ti %= NPART;

    fl_audio_ftz_state_t ftz = fl_audio_ftz_enter();
    chebyshev_part_t *pm = (chebyshev_part_t *)ENG_MEM(ti);
    chebyshev_vst_t *vs = &pm->v[vi];
    if (!vs->inited) chebyshev_note_on(t, v);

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
    fl_cheby_render_f32(vs, pp, (float)FS, vi, dt_1x, shape_mod, cut_mod,
                        (uint8_t)(t->p[P_VOICE] == V_MONO ? 1u : 0u),
                        amp0, amp1, n_act, (float)VOICE_FS * (1.0f / 32768.0f), out_l, out_r, n);
    fl_audio_ftz_leave(ftz);
}

static void chebyshev_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    if (!out || n == 0u || n > CTL) return;
    for (uint32_t i = 0u; i < n; i++) { fl[i] = 0.0f; fr[i] = 0.0f; }
    chebyshev_render_f32(t, v, fl, fr, n, m);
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

static const preset_t CHEBYSHEV_PRESETS[N_CHEBYSHEV_PRESETS] = {
    { "POLY BELL",       { CHEBY_BANK_METAL,   38,  68, -12,  16,  38,  14,  68 }, {  0, 96,  86, 78 }, 22, 0, FX(0, 24, 34, 72), PAT(7)  },
    { "CHEBYSHEV BRASS", { CHEBY_BANK_HARM,    44,  64,  18,  14,  48,  12,  46 }, { 10, 86, 114, 44 }, 28, 0, FX(2, 20, 22, 48), PAT(4)  },
    { "EP TINES",        { CHEBY_BANK_METAL,   14,  42,   8,   6,  42,   6,  54 }, {  0, 92,  76, 62 }, 20, 0, FX(0, 28, 24, 56), PAT(6)  },
    { "WEST SHAPER",     { CHEBY_BANK_HARM,    92,  92, -18,  22,  52,  16,  58 }, {  0, 88,  82, 48 }, 34, 0, FX(4, 22, 28, 52), PAT(3)  },
    { "VOWEL MORPH",     { CHEBY_BANK_VOCAL,   54,  58,   6,   8,  32,  14,  74 }, { 18, 92, 116, 62 }, 24, 0, FX(0, 32, 30, 68), PAT(5)  },
    { "ORGAN HARMONICS", { CHEBY_BANK_ORGAN,   36,  46,  14,   4,   8,   8,  52 }, {  0, 84, 120, 36 }, 12, 0, FX(0, 30, 18, 50), PAT(6)  },
    { "SILKY LEAD",      { CHEBY_BANK_HARM,    28,  54, -22, -10,  28,  10,  42 }, {  4, 86, 112, 44 }, 20, 1, FX(0, 22, 28, 52), PAT(4)  },
    { "FM CLAVINET",     { CHEBY_BANK_METAL,   68,  78, -28,  20,  56,   0,  38 }, {  0, 86,  66, 36 }, 34, 0, FX(2, 16, 20, 40), PAT(3)  },
    { "HOLLOW REED",     { CHEBY_BANK_HARM,    82,  76, -38,  -4,  30,   4,  34 }, {  8, 86, 114, 44 }, 22, 1, FX(0, 16, 22, 48), PAT(4)  },
    { "HARMONIC BASS",   { CHEBY_BANK_HARM,    48,  76, -16, -18,  46,   8,  12 }, {  0, 76,  92, 28 }, 32, 1, FX(6,  8,  8, 18), PAT(2)  },
    { "CRYSTAL PAD",     { CHEBY_BANK_METAL,   52,  38,  24,  26,  24,  22,  96 }, { 38, 96, 120, 84 }, 16, 0, FX(0, 42, 36, 82), PAT(5)  },
    { "ACID SHAPER",     { CHEBY_BANK_HARM,   110, 108,  26,  18,  58,   0,  20 }, {  0, 74,  78, 24 }, 42, 1, FX(10,12, 20, 26), PAT(1)  },
    { "BAMBOO MARIMBA",  { CHEBY_BANK_METAL,    8,  44, -36, -12,  40,   0,  48 }, {  0, 90,  54, 42 }, 26, 0, FX(0, 14, 24, 48), PAT(12) },
    { "KOTO HARMONICS",  { CHEBY_BANK_METAL,   74,  68,  -8,  18,  50,   6,  52 }, {  0, 96,  84, 58 }, 30, 0, FX(0, 18, 28, 56), PAT(3)  },
    { "SITAR BUZZ",      { CHEBY_BANK_METAL,  118,  98,  12,  28,  42,  28,  58 }, {  2, 92,  86, 56 }, 28, 1, FX(4, 18, 32, 58), PAT(4)  },
    { "ERHU HARMONICS",  { CHEBY_BANK_VOCAL,   66,  62, -24,  12,  34,  10,  44 }, { 20, 88, 116, 48 }, 22, 1, FX(0, 20, 26, 54), PAT(4)  },
    { "CHOIR MORPH",     { CHEBY_BANK_VOCAL,   36,  44,  10,  -6,  20,  20,  88 }, { 32, 96, 120, 78 }, 14, 0, FX(0, 38, 32, 78), PAT(5)  },
    { "DUB CHORD",       { CHEBY_BANK_ORGAN,   54,  68, -14, -20,  44,  16,  72 }, {  0, 92,  84, 62 }, 30, 0, FX(2, 26, 44, 72), PAT(6)  },
    { "CHURCH ORGAN",    { CHEBY_BANK_ORGAN,   88,  78,  20,  12,   8,  14,  68 }, {  2, 88, 122, 46 }, 10, 0, FX(0, 24, 20, 72), PAT(6)  },
    { "GLASS PLUCK",     { CHEBY_BANK_METAL,   48,  60,  18,  24,  46,   8,  64 }, {  0, 96,  84, 62 }, 28, 0, FX(0, 22, 32, 64), PAT(3)  },
    { "SOLO FLUTE",      { CHEBY_BANK_VOCAL,   10,  46, -44,  -8,  22,   4,  32 }, { 14, 88, 114, 44 }, 16, 1, FX(0, 16, 24, 54), PAT(4)  },
    { "CYBER LEAD",      { CHEBY_BANK_HARM,   116,  96,  22,  26,  48,  24,  64 }, {  2, 84, 108, 42 }, 32, 1, FX(6, 26, 30, 48), PAT(13) },
    { "SUB OCTAVE",      { CHEBY_BANK_ORGAN,    6,  54, -34, -36,  28,   0,   8 }, {  0, 80,  96, 30 }, 24, 1, FX(6,  6,  4, 16), PAT(8)  },
    { "STEEL DRUM",      { CHEBY_BANK_METAL,   86,  66,  32,  14,  50,  12,  56 }, {  0, 96,  82, 54 }, 26, 0, FX(0, 20, 28, 54), PAT(12) },
    { "WARM STRINGS",    { CHEBY_BANK_HARM,    34,  46,   8,  -8,  18,  24,  86 }, { 34, 94, 120, 76 }, 14, 0, FX(0, 38, 26, 74), PAT(5)  },
    { "NEON KEYS",       { CHEBY_BANK_VOCAL,   84,  68,  28,  16,  42,  12,  66 }, {  0, 90,  84, 56 }, 26, 0, FX(0, 28, 28, 60), PAT(6)  },
};

static const char *const CHEBYSHEV_CAT[N_CHEBYSHEV_PRESETS] = {
    "KEYS",   "BRASS",  "KEYS",   "LEAD",   "VOCAL",  "ORGAN",  "LEAD",   "KEYS",
    "WIND",   "BASS",   "PAD",    "BASS",   "PERC",   "PLUCK",  "PLUCK",  "STRING",
    "VOCAL",  "CHORD",  "ORGAN",  "PLUCK",  "WIND",   "LEAD",   "BASS",   "PERC",
    "STRING", "KEYS"
};
_Static_assert(NELEM(CHEBYSHEV_CAT) == NELEM(CHEBYSHEV_PRESETS), "CHEBYSHEV_CAT matches presets");

static const engine_t ENG_CHEBYSHEV = {
    .name       = "CHEBYSHEV",
    .page_title = { "SHAPER", "HARMONICS" },
    .edit = {
        { "BANK",     F_ENUM,  0,   CHEBY_BANKS - 1, 0, N_CHEBYSHEV_BANK, 0 },
        { "MORPH",    F_PCT,   0,   127,            36, 0,                0 },
        { "DRIVE",    F_PCT,   0,   127,            48, 0,                0 },
        { "ODD/EVEN", F_BIPCT,-64,   63,             0, 0,                0 },
        { "TILT",     F_BIPCT,-64,   63,             0, 0,                0 },
        { "ENV->DRV", F_BIPCT,-64,   63,            28, 0,                0 },
        { "DETUNE",   F_BIPCT,-64,   63,            10, 0,                0 },
        { "STEREO W", F_PCT,   0,   127,            48, 0,                0 },
    },
    .presets  = CHEBYSHEV_PRESETS,
    .npresets = NELEM(CHEBYSHEV_PRESETS),
    .knob     = { P_E1, P_E2, P_E4, P_E5 },
    .poly     = NVOICE,
    .mem      = (uint16_t)sizeof(chebyshev_part_t),
    .keep     = 0u,
    .note_on  = chebyshev_note_on,
    .render   = chebyshev_render,
};

#endif /* UNLEASHED_ENG_CHEBYSHEV_C */
