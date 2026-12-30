/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #82 PLATE-2D (ENG_PLATE_2D, ENGI_PLATE_2D = 82u) — thin Felucca adapter
 * delegating pure C11 2D Kirchhoff stiff-plate & drum membrane FDTD physics to
 * firmware/src/fl_orig/kernels/plate_2d_kernel.h. */
#ifndef UNLEASHED_ENG_PLATE_2D_C
#define UNLEASHED_ENG_PLATE_2D_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"
#include "../../fl_orig/kernels/plate_2d_kernel.h"

#ifndef ENGI_PLATE_2D
#define ENGI_PLATE_2D 82u
#endif

#define P2D_NX             FL_P2D_NX
#define P2D_NY             FL_P2D_NY
#define P2D_MODES          FL_P2D_MODES
#define P2D_POLY           NVOICE
#define P2D_MAT_N          FL_P2D_MAT_N
#define P2D_MODE_RATIOS    FL_P2D_MODE_RATIOS
#define p2d_is_circular    fl_p2d_is_circular
#define N_PLATE_2D_PRESETS 46u

_Static_assert(P2D_POLY == FL_P2D_POLY, "PLATE-2D poly mismatch");
_Static_assert(CTL == FL_P2D_CTL, "PLATE-2D CTL mismatch");

enum {
    P2D_MAT_STEEL    = FL_P2D_MAT_STEEL,
    P2D_MAT_BRONZE   = FL_P2D_MAT_BRONZE,
    P2D_MAT_GLASS    = FL_P2D_MAT_GLASS,
    P2D_MAT_MYLAR    = FL_P2D_MAT_MYLAR,
    P2D_MAT_CALFSKIN = FL_P2D_MAT_CALFSKIN,
    P2D_MAT_GONG     = FL_P2D_MAT_GONG,
    P2D_MAT_TAKO     = FL_P2D_MAT_TAKO,
    P2D_MAT_CYMBAL   = FL_P2D_MAT_CYMBAL,
    P2D_MAT_WOODBX   = FL_P2D_MAT_WOODBX,
    P2D_MAT_RATTLE   = FL_P2D_MAT_RATTLE
};

static const char *const N_P2D_MATERIAL[P2D_MAT_N] = {
    "STEEL", "BRONZE", "GLASS", "MYLAR", "CALFSKIN", "GONG", "TAKO", "CYMBAL", "WOODBX", "RATTLE"
};

typedef fl_plate_2d_vst_t  plate_2d_vst_t;
typedef fl_plate_2d_part_t plate_2d_part_t;

_Static_assert(sizeof(plate_2d_part_t) <= 34816u, "PLATE-2D state over 34816 B");
#ifdef ENG_MEM_FITS
ENG_MEM_FITS("PLATE-2D", sizeof(plate_2d_part_t));
#endif

static void plate_2d_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    plate_2d_part_t *pm;
    int16_t pp[8];
    uint32_t k, other_held = 0u;

    if (ti >= NPART) {
        ti %= NPART;
    }
    if (vi >= P2D_POLY) {
        return;
    }

    pm = (plate_2d_part_t *)ENG_MEM(ti);
    for (k = 0u; k < 8u; k++) {
        pp[k] = t->p[P_E0 + k];
    }
    for (k = 0u; k < P2D_POLY; k++) {
        if (k != vi && t->v[k].active && t->v[k].stage != 0u && t->v[k].gate) {
            other_held++;
        }
    }

    uint32_t b_inc = pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    float dt_v = (float)b_inc * (1.0f / 4294967296.0f);
    uint8_t is_mono_or_leg = (uint8_t)((t->p[P_VOICE] == V_MONO || t->p[P_VOICE] == V_LEGATO) ? 1u : 0u);
    uint8_t do_fade = (uint8_t)((v->env != 0 || v->env_out != 0) ? 1u : 0u);

    fl_plate_2d_note_on(pm, pp, ti, vi, (float)FS, ul_blk_id, dt_v,
                        (uint8_t)v->vel, t->p[P_ATK], is_mono_or_leg, other_held, do_fade);
}

static void plate_2d_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    plate_2d_part_t *pm;
    plate_2d_vst_t *vs;
    const int16_t *p = t->p;
    int16_t pp[8];
    uint32_t k;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= P2D_POLY) {
        return;
    }
    if (ti >= NPART) {
        ti %= NPART;
    }

    pm = (plate_2d_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    if (!pm->inited || !vs->inited) {
        plate_2d_note_on(t, v);
    }

    for (k = 0u; k < 8u; k++) {
        pp[k] = p[P_E0 + k];
    }

    float cut_mod = m ? ((float)m->cutoff * (1.0f / (127.0f * 256.0f))) : 0.0f;
    float shp_mod = m ? ((float)(m->shape - (64 << 8)) * (0.65f / 16384.0f)) : 0.0f;
    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u) {
        base_inc = 1u;
    }
    float dt_v = (float)base_inc * (1.0f / 4294967296.0f);

    float lead_dt_v = dt_v;
    if (pm->lead_vi != vi && pm->lead_vi < P2D_POLY && t->v[pm->lead_vi].active && pm->v[pm->lead_vi].inited) {
        uint32_t l_inc = pitch_inc((uint32_t)clamp(t->v[pm->lead_vi].pitch_cur, 0, 2047));
        if (l_inc == 0u) {
            l_inc = 1u;
        }
        lead_dt_v = (float)l_inc * (1.0f / 4294967296.0f);
    }

    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float sus01 = (float)clamp(p[P_SUS], 0, 127) * (1.0f / 127.0f);
    float dec01 = (float)clamp(p[P_DEC], 0, 127) * (1.0f / 127.0f);
    uint8_t is_mono = (uint8_t)(p[P_VOICE] == V_MONO ? 1u : 0u);
    uint8_t gate = (uint8_t)(v->gate ? 1u : 0u);

    fl_plate_2d_render_f32(pm, pp, vi, (float)FS, ul_blk_id, (uint8_t)(ul_in_steal_fade ? 1u : 0u),
                           dt_v, lead_dt_v, cut_mod, shp_mod, sus01, dec01, p[P_ATK],
                           is_mono, gate, amp0, amp1, (float)VOICE_FS * (1.0f / 32768.0f),
                           out_l, out_r, n);
}

static void plate_2d_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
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
    plate_2d_render_f32(t, v, fl, fr, n, m);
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

/* 46 Curated World Percussion, Melodic Plate, Physical Membrane, Afro-Peruvian & Andean Presets (ZERO "INIT"):
 * {MATERIAL, STIFFNESS, DAMPING, STRIKE_POS, MALLET_HRD, INHARMON, PICKUP, STEREO_W}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t PLATE_2D_PRESETS[N_PLATE_2D_PRESETS] = {
    { "BURMESE GONG",            { P2D_MAT_GONG,     54,  18,  86,  42,  82,  88, 112 }, {  2, 92,  24, 86 }, 16, 0, FX(0, 26, 36, 86), PAT(8)  },
    { "STEELPAN",                { P2D_MAT_STEEL,    46,  48,  68,  96,  24,  62,  84 }, {  0, 56,  10, 48 }, 20, 0, FX(0, 22, 30, 68), PAT(3)  },
    { "INDIAN TABLA",            { P2D_MAT_CALFSKIN, 14,  76,  32,  74,  38,  38,  68 }, {  0, 60,   0, 36 }, 24, 0, FX(0, 12, 22, 48), PAT(12) },
    { "JAPANESE TAIKO",          { P2D_MAT_TAKO,     18,  62,  14,  36,  54,  28,  76 }, {  0, 60,   4, 42 }, 28, 1, FX(4, 10, 20, 64), PAT(12) },
    { "HANG HANDPAN",            { P2D_MAT_BRONZE,   38,  30,  40,  44,  18,  52,  96 }, {  0, 74,  22, 68 }, 18, 0, FX(0, 28, 34, 78), PAT(6)  },
    { "THUNDER SHEET",           { P2D_MAT_STEEL,    98,  10, 112,  68, 120, 112, 124 }, {  4, 98,  38, 92 }, 18, 0, FX(2, 32, 42, 92), PAT(8)  },
    { "SPLASH CYMBAL",           { P2D_MAT_CYMBAL,   92,  46, 118, 122, 108, 108, 118 }, {  0, 52,   4, 58 }, 22, 0, FX(0, 20, 32, 76), PAT(12) },
    { "VIBRAPHONE",              { P2D_MAT_STEEL,    52,  24,  26,  28,   8,  40,  88 }, {  0, 78,  18, 70 }, 14, 0, FX(0, 30, 32, 74), PAT(6)  },
    { "CAST BELL",               { P2D_MAT_BRONZE,   76,  14,  78, 112,  52,  82,  94 }, {  0, 88,  20, 82 }, 20, 0, FX(0, 24, 38, 84), PAT(7)  },
    { "WATERPHONE",              { P2D_MAT_STEEL,    96,  16,  92,  64,  92,  92, 118 }, { 24, 96, 118, 86 }, 16, 0, FX(0, 38, 42, 88), PAT(5)  },
    { "TIBETAN BOWL",            { P2D_MAT_BRONZE,   48,  12,  62,  34,  38,  66, 104 }, { 28, 98, 120, 88 }, 12, 0, FX(0, 34, 36, 86), PAT(5)  },
    { "SNARE MYLAR",             { P2D_MAT_MYLAR,    26,  86, 108, 120,  94,  92,  72 }, {  0, 58,   0, 34 }, 26, 0, FX(4,  8, 18, 44), PAT(12) },
    { "BODHRAN SKIN",            { P2D_MAT_CALFSKIN, 10,  78,  44,  34,  28,  32,  64 }, {  0, 62,   0, 38 }, 24, 0, FX(2, 10, 16, 46), PAT(12) },
    { "CRYSTAL PLATE",           { P2D_MAT_GLASS,    96,  14,  68,  82,  26,  78, 112 }, {  4, 86,  24, 80 }, 16, 0, FX(0, 34, 38, 84), PAT(6)  },

    { "METALLIC BASS",           { P2D_MAT_STEEL,    32,  66,  38,  98,  54,  44,  28 }, {  0, 50,  14, 30 }, 26, 1, FX(6, 10, 14, 28), PAT(2)  },
    { "AMBIENT PLATE PAD",       { P2D_MAT_GLASS,    68,  18,  54,  32,  30,  74, 120 }, { 36, 98, 120, 90 }, 12, 0, FX(0, 44, 40, 90), PAT(5)  },
    { "MARIMBA PLATE",           { P2D_MAT_WOODBX,   28,  88,  18,  26,   8,  30,  78 }, {  0, 56,   0, 36 }, 18, 0, FX(0, 18, 26, 56), PAT(3)  },
    { "KALIMBA 2D",              { P2D_MAT_STEEL,    40,  58,  58, 106,  12,  68,  82 }, {  0, 54,   8, 42 }, 20, 0, FX(0, 20, 30, 62), PAT(3)  },
    { "TAM-TAM GONG",            { P2D_MAT_GONG,     88,  12, 106,  42, 116, 108, 120 }, {  6, 96,  28, 90 }, 16, 0, FX(2, 30, 40, 90), PAT(8)  },
    { "TIMPANI SKIN",            { P2D_MAT_MYLAR,    12,  48,  18,  24,  16,  34,  62 }, {  0, 66,   6, 48 }, 22, 1, FX(0, 12, 18, 56), PAT(2)  },
    { "GLASS BOWED",             { P2D_MAT_GLASS,    84,  12,  76,  46,  28,  84, 116 }, { 34, 96, 120, 86 }, 14, 0, FX(0, 38, 38, 86), PAT(5)  },
    { "RIDE CYMBAL",             { P2D_MAT_CYMBAL,   86,  22, 102, 114,  92,  98, 112 }, {  0, 74,  14, 72 }, 18, 0, FX(0, 22, 34, 78), PAT(7)  },
    { "STEEL DRUM",              { P2D_MAT_BRONZE,   34,  54,  56, 102,  58,  56,  36 }, {  0, 52,   8, 34 }, 28, 1, FX(6, 12, 16, 32), PAT(1)  },
    { "CHURCH BELL",             { P2D_MAT_BRONZE,   88,  10,  86,  98,  46,  86, 108 }, {  2, 94,  24, 90 }, 16, 0, FX(0, 28, 40, 90), PAT(7)  },
    { "ANALOG TOM 2D",           { P2D_MAT_TAKO,     14,  74,  28,  52,  24,  34,  66 }, {  0, 62,   0, 38 }, 24, 0, FX(2, 10, 18, 48), PAT(12) },
    { "SHIMMER PLATE",           { P2D_MAT_STEEL,    94,  16,  82,  58,  64,  94, 124 }, { 30, 96, 118, 88 }, 14, 0, FX(0, 42, 42, 90), PAT(5)  },

    /* 8 Afro-Peruvian Physical Percussion Presets (26..33) */
    { "PERUVIAN CAJON DRY",      { P2D_MAT_WOODBX,   20,  72,  16,  42,  12,  34,  58 }, {  0, 58,   0, 34 }, 24, 0, FX(0,  8, 16, 42), PAT(12) },
    { "PERUVIAN CAJON SNARE",    { P2D_MAT_WOODBX,   46,  58, 108, 104,  88,  78,  72 }, {  0, 60,   0, 36 }, 24, 0, FX(2,  8, 18, 46), PAT(12) },
    { "QUIJADA DE MULA HIT",     { P2D_MAT_RATTLE,   58,  64,  48,  96,  74,  68,  76 }, {  0, 64,   0, 42 }, 22, 0, FX(0, 10, 20, 48), PAT(12) },
    { "QUIJADA DE MULA SCRAPE",  { P2D_MAT_RATTLE,   78,  52, 112, 116, 122,  86,  84 }, {  0, 56,   4, 38 }, 20, 0, FX(0, 12, 24, 54), PAT(12) },
    { "AFRO-PERUVIAN CAJITA",    { P2D_MAT_WOODBX,   96,  66,  82, 118,  42,  68,  68 }, {  0, 58,   0, 34 }, 22, 0, FX(0,  8, 18, 44), PAT(12) },
    { "CHECO GOURD BASS",        { P2D_MAT_RATTLE,   14,  58,  12,  26,   8,  30,  52 }, {  0, 54,   4, 36 }, 26, 1, FX(2,  6, 14, 44), PAT(12) },
    { "PERUVIAN COWBELL",        { P2D_MAT_BRONZE,   88,  44,  92, 122,  76,  86,  76 }, {  0, 64,   0, 40 }, 20, 0, FX(0, 10, 22, 52), PAT(12) },
    { "ZAPATEO CRIOLLO WOOD",    { P2D_MAT_WOODBX,   76,  78,  68, 112,  48,  64,  66 }, {  0, 58,   0, 34 }, 24, 0, FX(2,  8, 18, 42), PAT(12) },
    /* 34..35 (+2): Cosmic Horror / Eldritch Monster Presets */
    { "COSMIC:SUNKEN MONOLITH",  { P2D_MAT_GONG,     14,  10,  22,  36, 108,  34, 116 }, { 38, 98, 120, 92 }, 16, 0, FX(4, 34, 42, 82), PAT(5)  },
    { "COSMIC:CIPACTLI",         { P2D_MAT_BRONZE,   22,  14,  32,  44, 118,  48, 120 }, { 42, 98, 122, 94 }, 18, 0, FX(6, 36, 44, 84), PAT(13) },
    /* 36..39 (+4): Pre-Columbian Andean Percussion Presets */
    { "WANKAR CEREMONIAL",       { P2D_MAT_TAKO,     12,  52,  16,  24,  42,  34,  68 }, {  0, 62,   6, 46 }, 24, 0, FX(2, 12, 22, 62), PAT(12) },
    { "TINYA RITUAL DRUM",       { P2D_MAT_CALFSKIN, 24,  76,  54,  78,  36,  50,  62 }, {  0, 56,   0, 34 }, 22, 0, FX(0,  8, 16, 48), PAT(12) },
    { "SICAN TUMBAGA BELL",      { P2D_MAT_BRONZE,   72,  18,  72, 108,  64,  80,  98 }, {  0, 76,  16, 68 }, 18, 0, FX(0, 22, 32, 78), PAT(7)  },
    { "CHAJCHAS RATTLE",         { P2D_MAT_RATTLE,   92,  82,  88, 114, 104,  96,  96 }, {  0, 58,   0, 34 }, 20, 0, FX(0, 14, 24, 52), PAT(12) },
    /* 40..43 (+4): Contemporary Traditional Andean Percussion Presets */
    { "BOMBO LEGUERO",           { P2D_MAT_CALFSKIN,  8,  42,  12,  18,  16,  26,  52 }, {  0, 68,  10, 54 }, 26, 1, FX(2,  8, 16, 56), PAT(12) },
    { "CAJA CHAYERA",            { P2D_MAT_WOODBX,   38,  72,  88,  84,  68,  62,  64 }, {  0, 58,   0, 34 }, 24, 0, FX(2, 10, 18, 48), PAT(12) },
    { "BOMBO ANDINO ARO",        { P2D_MAT_WOODBX,   68,  64,  34, 122,  18,  56,  60 }, {  0, 60,   0, 36 }, 24, 0, FX(2,  8, 16, 46), PAT(12) },
    { "RONCADORA CAJA",          { P2D_MAT_WOODBX,   22,  46, 116,  68, 108,  74,  78 }, {  0, 58,   6, 42 }, 22, 0, FX(4, 10, 20, 54), PAT(12) },
    /* 44..45: v5.32 Xenharmonic Gamelan Plates (+2) */
    { "PELOG BRONZE GONG",       { P2D_MAT_GONG,     48,  14,  82,  46,  92,  86, 114 }, {  2, 94,  28, 88 }, 16, 0, FX(0, 28, 36, 86), PAT(7)  },
    { "SLENDRO METALLOPH",       { P2D_MAT_BRONZE,   62,  26,  64,  86,  68,  72,  96 }, {  0, 74,  18, 62 }, 20, 0, FX(0, 24, 32, 74), PAT(6)  }
};

static const char *const PLATE_2D_CAT[N_PLATE_2D_PRESETS] = {
    "FX",    "PERC",  "PERC",  "PERC",  "KEYS",  "FX",    "PERC",  "KEYS",
    "KEYS",  "FX",    "PAD",   "PERC",  "PERC",  "KEYS",
    "BASS",  "PAD",   "KEYS",  "PLUCK", "FX",    "PERC",  "PAD",   "PERC",
    "BASS",  "KEYS",  "PERC",  "PAD",
    "PERC",  "PERC",  "PERC",  "PERC",  "PERC",  "PERC",  "PERC",  "PERC",
    "PAD",   "FX",
    "PERC",  "PERC",  "KEYS",  "PERC",
    "PERC",  "PERC",  "PERC",  "PERC",
    "PAD",   "KEYS"
};
_Static_assert(NELEM(PLATE_2D_CAT) == NELEM(PLATE_2D_PRESETS), "PLATE_2D_CAT matches presets");

static const engine_t ENG_PLATE_2D = {
    .name       = "PLATE-2D",
    .page_title = { "PLATE-2D", "MEMBRANE" },
    .edit = {
        { "MATERIAL",   F_ENUM, 0, P2D_MAT_N - 1, 0, N_P2D_MATERIAL, 0 },
        { "STIFFNESS",  F_PCT,  0, 127,          52, 0,              0 },
        { "DAMPING",    F_PCT,  0, 127,          36, 0,              0 },
        { "STRIKE POS", F_PCT,  0, 127,          48, 0,              0 },
        { "MALLET HRD", F_PCT,  0, 127,          64, 0,              0 },
        { "INHARMON",   F_PCT,  0, 127,          34, 0,              0 },
        { "PICKUP",     F_PCT,  0, 127,          56, 0,              0 },
        { "STEREO W",   F_PCT,  0, 127,          88, 0,              0 },
    },
    .presets  = PLATE_2D_PRESETS,
    .npresets = NELEM(PLATE_2D_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E4 },
    .poly     = P2D_POLY,
    .mem      = (uint16_t)sizeof(plate_2d_part_t),
    .keep     = 0u,
    .note_on  = plate_2d_note_on,
    .render   = plate_2d_render,
};

#endif /* UNLEASHED_ENG_PLATE_2D_C */
