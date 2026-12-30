/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #85 TAPE-TRON (ENG_TAPETRON, ENGI_TAPETRON = 85u) — thin Felucca adapter
 * delegating pure C11 Mellotron M400 / MkII mechanical tape-replay synthesis to
 * firmware/src/fl_orig/kernels/tapetron_kernel.h. */
#ifndef UNLEASHED_ENG_TAPETRON_C
#define UNLEASHED_ENG_TAPETRON_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../../fl_simd.h"
#include "../ul_dsp_compat.h"
#include "../../fl_orig/kernels/tapetron_kernel.h"

#ifndef ENGI_TAPETRON
#define ENGI_TAPETRON 85u
#endif

#define TAPETRON_POLY      FL_TT_POLY
#define TT_STRIP_N         FL_TT_STRIP_N
#define TT_PLAY_N          FL_TT_PLAY_N
#define N_TAPETRON_PRESETS 33u

enum {
    TT_STRIP_0 = FL_TT_STRIP_0, /* 3-VIOLINS */
    TT_STRIP_1 = FL_TT_STRIP_1, /* MKII FLUTE */
    TT_STRIP_2 = FL_TT_STRIP_2, /* M400 CELLO */
    TT_STRIP_3 = FL_TT_STRIP_3, /* 8-VOX CHOIR */
    TT_STRIP_4 = FL_TT_STRIP_4, /* BOYS CHOIR */
    TT_STRIP_5 = FL_TT_STRIP_5, /* MKII BRASS */
    TT_STRIP_6 = FL_TT_STRIP_6, /* COMB STRINGS */
    TT_STRIP_7 = FL_TT_STRIP_7, /* VIBES/CELEST */
    TT_STRIP_8 = FL_TT_STRIP_8, /* CHAMBER REED */
    TT_STRIP_9 = FL_TT_STRIP_9  /* MANDOLIN/GTR */
};

enum {
    TT_PLAY_LOOP    = FL_TT_PLAY_LOOP,
    TT_PLAY_8S_STOP = FL_TT_PLAY_8S_STOP,
    TT_PLAY_8S_FADE = FL_TT_PLAY_8S_FADE
};

static const char *const N_TT_STRIP[TT_STRIP_N] = {
    "3-VIOLINS", "MKII FLUTE", "M400 CELLO", "8-VOX CHOIR", "BOYS CHOIR",
    "MKII BRASS", "COMB STRINGS", "VIBES/CELEST", "CHAMBER REED", "MANDOLIN/GTR"
};

static const char *const N_TT_PLAY[TT_PLAY_N] = {
    "LOOP", "8S STOP", "8S FADE"
};

typedef fl_tapetron_vst_t tapetron_vst_t;

typedef struct {
    tapetron_vst_t v[TAPETRON_POLY];
    float          capstan_sag;
    uint8_t        inited;
} tapetron_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("TAPE-TRON", sizeof(tapetron_mem_t));
#endif
_Static_assert(sizeof(tapetron_mem_t) <= 34816u, "TAPE-TRON state exceeds 34816 B");

static void tapetron_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    tapetron_mem_t *pm;
    int16_t pp[8];
    uint32_t k;

    if (ti >= NPART) {
        ti %= NPART;
    }
    if (vi >= TAPETRON_POLY) {
        return;
    }

    pm = (tapetron_mem_t *)ENG_MEM(ti);
    for (k = 0u; k < 8u; k++) {
        pp[k] = t->p[P_E0 + k];
    }
    fl_tapetron_note_on(&pm->v[vi], pp, vi, v->age, (uint8_t)v->vel);
}

static void tapetron_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    tapetron_mem_t *pm;
    tapetron_vst_t *vs;
    const int16_t *p = t->p;
    int16_t pp[8];
    uint32_t k, n_act = 0u, vi_k;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= TAPETRON_POLY) {
        return;
    }
    if (ti >= NPART) {
        ti %= NPART;
    }

    pm = (tapetron_mem_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    if (!vs->inited) {
        tapetron_note_on(t, v);
    }

    for (k = 0u; k < 8u; k++) {
        pp[k] = p[P_E0 + k];
    }
    for (vi_k = 0u; vi_k < TAPETRON_POLY; vi_k++) {
        if (t->v[vi_k].active) {
            n_act++;
        }
    }

    float cut_mod   = m ? ((float)m->cutoff * (0.45f / (127.0f * 256.0f))) : 0.0f;
    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;
    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u) {
        base_inc = 1u;
    }
    float dt_1x = (float)base_inc * (1.0f / 4294967296.0f);
    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    uint8_t gate = (uint8_t)(v->gate ? 1u : 0u);
    uint8_t is_mono = (uint8_t)(p[P_VOICE] == V_MONO ? 1u : 0u);

    fl_tapetron_render_f32(vs, &pm->capstan_sag, pp, (float)FS, vi, dt_1x,
                           (uint8_t)v->note, gate, is_mono, cut_mod, shape_mod,
                           n_act, amp0, amp1, (float)VOICE_FS * (1.0f / 32768.0f),
                           out_l, out_r, n);
}

static void tapetron_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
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
    tapetron_render_f32(t, v, fl, fr, n, m);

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

/* 33 Curated Mellotron M400 / MkII Tape Presets (ZERO "INIT"):
 * {TAPE A, TAPE B, A/B MIX, TONE, WOW/FLT, HISS/SAT, MECH/CHF, STRIP}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t TAPETRON_PRESETS[N_TAPETRON_PRESETS] = {
    { "3-VIOLINS",       { TT_STRIP_0, TT_STRIP_6,  12,  86, 22, 24, 34, TT_PLAY_LOOP    }, { 16, 92, 120, 56 }, 12, 0, FX(0, 22, 26, 58), PAT(5)  },
    { "STRAWBERRY FLUTE",{ TT_STRIP_1, TT_STRIP_4,   8,  82, 26, 28, 48, TT_PLAY_LOOP    }, {  8, 88, 114, 48 }, 10, 1, FX(0, 14, 30, 56), PAT(4)  },
    { "WATCHER CHOIR",   { TT_STRIP_3, TT_STRIP_4,  38,  78, 28, 30, 32, TT_PLAY_LOOP    }, { 24, 96, 122, 68 }, 12, 0, FX(0, 28, 32, 68), PAT(5)  },
    { "GENESIS CELLO",   { TT_STRIP_2, TT_STRIP_6,  18,  74, 20, 26, 36, TT_PLAY_LOOP    }, { 14, 92, 118, 54 }, 14, 0, FX(0, 18, 22, 54), PAT(5)  },
    { "BOYS SOPRANO",    { TT_STRIP_4, TT_STRIP_3,  16,  92, 24, 22, 30, TT_PLAY_LOOP    }, { 22, 94, 120, 64 }, 10, 0, FX(0, 26, 28, 66), PAT(5)  },
    { "MKII BRASS BAND", { TT_STRIP_5, TT_STRIP_6,  14,  84, 18, 32, 36, TT_PLAY_LOOP    }, {  6, 86, 116, 42 }, 16, 0, FX(2, 16, 20, 46), PAT(6)  },
    { "CRIMSON STRINGS", { TT_STRIP_6, TT_STRIP_0,  28,  88, 26, 28, 30, TT_PLAY_LOOP    }, { 26, 96, 122, 68 }, 12, 0, FX(0, 30, 28, 66), PAT(5)  },
    { "CELESTA VIBES",   { TT_STRIP_7, TT_STRIP_1,  12,  98, 18, 18, 42, TT_PLAY_LOOP    }, {  0, 96,  72, 66 }, 14, 0, FX(0, 20, 32, 60), PAT(7)  },

    { "CHAMBER REEDS",   { TT_STRIP_8, TT_STRIP_1,  16,  80, 22, 26, 44, TT_PLAY_LOOP    }, {  8, 88, 116, 44 }, 12, 1, FX(0, 14, 24, 50), PAT(4)  },
    { "M400 MANDOLIN",   { TT_STRIP_9, TT_STRIP_7,  10,  96, 16, 20, 52, TT_PLAY_LOOP    }, {  0, 92,  66, 48 }, 16, 0, FX(0, 16, 28, 48), PAT(3)  },
    { "VIOLIN + CHOIR",  { TT_STRIP_0, TT_STRIP_3,  58,  84, 26, 26, 32, TT_PLAY_LOOP    }, { 22, 94, 120, 64 }, 12, 0, FX(0, 28, 30, 64), PAT(5)  },
    { "FLUTE + CELLO",   { TT_STRIP_1, TT_STRIP_2,  54,  78, 22, 24, 40, TT_PLAY_LOOP    }, { 12, 90, 116, 52 }, 12, 0, FX(0, 18, 26, 56), PAT(5)  },
    { "BOYS + 8-VOX",    { TT_STRIP_4, TT_STRIP_3,  64,  86, 30, 28, 28, TT_PLAY_LOOP    }, { 28, 96, 122, 72 }, 10, 0, FX(0, 32, 34, 70), PAT(5)  },
    { "BRASS + STRINGS", { TT_STRIP_5, TT_STRIP_6,  62,  82, 20, 30, 34, TT_PLAY_LOOP    }, { 10, 90, 118, 52 }, 14, 0, FX(0, 24, 24, 54), PAT(6)  },
    { "CELESTA + FLUTE", { TT_STRIP_7, TT_STRIP_1,  56,  92, 24, 22, 38, TT_PLAY_LOOP    }, {  2, 92,  92, 60 }, 12, 0, FX(0, 22, 32, 62), PAT(7)  },
    { "MANDOLIN + STR",  { TT_STRIP_9, TT_STRIP_0,  52,  90, 20, 24, 46, TT_PLAY_LOOP    }, {  2, 92,  96, 56 }, 14, 0, FX(0, 22, 28, 56), PAT(3)  },

    { "8S STOP VIOLINS", { TT_STRIP_0, TT_STRIP_6,  20,  84, 28, 32, 46, TT_PLAY_8S_STOP }, { 14, 92, 120, 52 }, 12, 0, FX(0, 20, 24, 54), PAT(5)  },
    { "8S TAPE CHOIR",   { TT_STRIP_3, TT_STRIP_4,  44,  76, 32, 36, 40, TT_PLAY_8S_STOP }, { 24, 94, 120, 62 }, 10, 0, FX(0, 26, 28, 62), PAT(5)  },
    { "8S FLUTE STOP",   { TT_STRIP_1, TT_STRIP_8,  18,  80, 26, 30, 58, TT_PLAY_8S_STOP }, {  6, 88, 114, 44 }, 10, 1, FX(0, 12, 26, 50), PAT(4)  },
    { "8S FADE CELLO",   { TT_STRIP_2, TT_STRIP_6,  32,  72, 24, 34, 38, TT_PLAY_8S_FADE }, { 18, 92, 118, 58 }, 12, 0, FX(0, 20, 26, 58), PAT(5)  },
    { "8S BRASS STOP",   { TT_STRIP_5, TT_STRIP_2,  26,  82, 22, 38, 48, TT_PLAY_8S_STOP }, {  6, 86, 116, 40 }, 16, 0, FX(2, 18, 22, 48), PAT(6)  },
    { "8S FADE CHOIR",   { TT_STRIP_4, TT_STRIP_3,  56,  82, 34, 32, 36, TT_PLAY_8S_FADE }, { 30, 96, 122, 74 }, 10, 0, FX(0, 30, 34, 68), PAT(5)  },
    { "REED + CELLO",    { TT_STRIP_8, TT_STRIP_2,  48,  76, 24, 28, 42, TT_PLAY_LOOP    }, { 10, 90, 116, 48 }, 14, 0, FX(0, 18, 24, 52), PAT(6)  },
    { "VIBES + CHOIR",   { TT_STRIP_7, TT_STRIP_3,  60,  88, 26, 24, 36, TT_PLAY_LOOP    }, {  4, 94, 102, 68 }, 12, 0, FX(0, 28, 34, 66), PAT(7)  },

    { "WARPED CASSETTE", { TT_STRIP_0, TT_STRIP_1,  48,  52, 96, 86, 62, TT_PLAY_LOOP    }, { 22, 92, 118, 66 },  8, 0, FX(4, 24, 34, 60), PAT(5)  },
    { "HAUNTED CHOIR",   { TT_STRIP_3, TT_STRIP_4,  64,  58, 84, 72, 48, TT_PLAY_LOOP    }, { 36, 98, 122, 82 },  8, 0, FX(2, 32, 38, 76), PAT(5)  },
    { "ELDRITCH TAPE",   { TT_STRIP_2, TT_STRIP_8,  68,  46, 108, 92, 66, TT_PLAY_8S_FADE }, { 38, 98, 122, 84 }, 10, 0, FX(6, 28, 42, 74), PAT(13) },
    { "GHOSTLY CELESTA", { TT_STRIP_7, TT_STRIP_4,  50,  70, 76, 58, 44, TT_PLAY_LOOP    }, {  2, 96,  86, 74 }, 12, 0, FX(0, 28, 40, 72), PAT(7)  },
    { "ABYSSAL CELLO",   { TT_STRIP_2, TT_STRIP_5,  42,  48, 54, 64, 42, TT_PLAY_LOOP    }, { 28, 94, 120, 72 }, 14, 1, FX(4, 18, 24, 58), PAT(2)  },
    { "DRIFTING REEDS",  { TT_STRIP_8, TT_STRIP_6,  56,  68, 68, 44, 40, TT_PLAY_LOOP    }, { 16, 92, 116, 62 }, 12, 0, FX(0, 26, 30, 62), PAT(6)  },
    { "CHAMBERLIN GTRS", { TT_STRIP_9, TT_STRIP_6,  40,  86, 32, 36, 54, TT_PLAY_LOOP    }, {  0, 92,  82, 54 }, 14, 0, FX(0, 22, 30, 56), PAT(3)  },
    { "SYMPHONIC TAPE",  { TT_STRIP_6, TT_STRIP_5,  46,  90, 28, 28, 34, TT_PLAY_LOOP    }, { 24, 96, 122, 72 }, 14, 0, FX(0, 34, 30, 68), PAT(5)  },
    { "PROG ROCK MELLOT", { TT_STRIP_0, TT_STRIP_3,  52,  86, 24, 24, 32, TT_PLAY_LOOP   }, { 16, 94, 120, 60 }, 14, 0, FX(2, 26, 32, 64), PAT(5)  },
};

static const char *const TAPETRON_CAT[N_TAPETRON_PRESETS] = {
    "PAD",   "WIND",  "VOCAL", "STRING","VOCAL", "BRASS", "STRING","KEYS",
    "WIND",  "PLUCK", "PAD",   "WIND",  "VOCAL", "BRASS", "KEYS",  "PLUCK",
    "STRING","VOCAL", "WIND",  "STRING","BRASS", "VOCAL", "WIND",  "PAD",
    "FX",    "VOCAL", "FX",    "KEYS",  "BASS",  "WIND",  "PLUCK", "PAD",
    "STRING"
};
_Static_assert(NELEM(TAPETRON_CAT) == NELEM(TAPETRON_PRESETS), "TAPETRON_CAT matches presets");

static const engine_t ENG_TAPETRON = {
    .name       = "TAPE-TRON",
    .page_title = { "TAPE", "MECH" },
    .edit = {
        { "TAPE A",   F_ENUM,   0, TT_STRIP_N - 1,  0, N_TT_STRIP, 0 },
        { "TAPE B",   F_ENUM,   0, TT_STRIP_N - 1,  6, N_TT_STRIP, 0 },
        { "A/B MIX",  F_PCT,    0, 127,            12, 0,          0 },
        { "TONE",     F_CUTOFF, 0, 127,            86, 0,          0 },
        { "WOW/FLT",  F_PCT,    0, 127,            22, 0,          0 },
        { "HISS/SAT", F_PCT,    0, 127,            24, 0,          0 },
        { "MECH/CHF", F_PCT,    0, 127,            34, 0,          0 },
        { "STRIP",    F_ENUM,   0, TT_PLAY_N - 1,   0, N_TT_PLAY,  0 },
    },
    .presets  = TAPETRON_PRESETS,
    .npresets = NELEM(TAPETRON_PRESETS),
    .knob     = { P_E2, P_E3, P_E4, P_E5 },
    .poly     = TAPETRON_POLY,
    .mem      = (uint16_t)sizeof(tapetron_mem_t),
    .keep     = 0u,
    .note_on  = tapetron_note_on,
    .render   = tapetron_render,
};

#endif /* UNLEASHED_ENG_TAPETRON_C */
