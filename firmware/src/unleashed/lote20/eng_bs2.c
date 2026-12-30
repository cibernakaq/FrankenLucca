/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #59 BS-MONO (ENG_BSMONO, ENGI_BSMONO = 59u) — thin Felucca adapter
 * delegating pure C11 dual-DCO / sub / acid diode-ladder bass synthesis to
 * firmware/src/fl_orig/kernels/bs2_kernel.h.
 * Credits: inspired by and crediting imijes/bass-something-2 (Bass Station 2, MPL-2.0)
 *          and Guizmoh/K-WASUB (GPL-3.0-only / MPL-2.0 compatible clean-room implementation). */
#ifndef UNLEASHED_ENG_BSMONO_C
#define UNLEASHED_ENG_BSMONO_C

#include "../dsp_float.h"
#include "../../fl_orig/kernels/bs2_kernel.h"

#ifndef ENGI_BSMONO
#define ENGI_BSMONO 59u
#endif

#define BSMONO_POLY 8u

enum {
    BS2_SUB_OFF = FL_BS2_SUB_OFF,
    BS2_SUB_M1_SIN = FL_BS2_SUB_M1_SIN,
    BS2_SUB_M1_TRI = FL_BS2_SUB_M1_TRI,
    BS2_SUB_M1_PLS = FL_BS2_SUB_M1_PLS,
    BS2_SUB_M1_SAW = FL_BS2_SUB_M1_SAW,
    BS2_SUB_M2_SIN = FL_BS2_SUB_M2_SIN,
    BS2_SUB_M2_TRI = FL_BS2_SUB_M2_TRI,
    BS2_SUB_M2_PLS = FL_BS2_SUB_M2_PLS,
    BS2_SUB_M2_SAW = FL_BS2_SUB_M2_SAW,
    BS2_SUB_N = FL_BS2_SUB_N
};

static const char *const N_BS2_SUB[BS2_SUB_N] = {
    "OFF", "-1 SIN", "-1 TRI", "-1 PLS", "-1 SAW", "-2 SIN", "-2 TRI", "-2 PLS", "-2 SAW"
};

enum {
    BS2_GRID_OFF = FL_BS2_GRID_OFF,
    BS2_GRID_1_1 = FL_BS2_GRID_1_1,
    BS2_GRID_1_2 = FL_BS2_GRID_1_2,
    BS2_GRID_1_2D = FL_BS2_GRID_1_2D,
    BS2_GRID_1_4 = FL_BS2_GRID_1_4,
    BS2_GRID_1_4T = FL_BS2_GRID_1_4T,
    BS2_GRID_1_4D = FL_BS2_GRID_1_4D,
    BS2_GRID_1_8 = FL_BS2_GRID_1_8,
    BS2_GRID_1_8T = FL_BS2_GRID_1_8T,
    BS2_GRID_1_16 = FL_BS2_GRID_1_16,
    BS2_GRID_1_16T = FL_BS2_GRID_1_16T,
    BS2_GRID_1_32 = FL_BS2_GRID_1_32,
    BS2_GRID_N = FL_BS2_GRID_N
};

static const char *const N_BS2_GRID[BS2_GRID_N] = {
    "OFF", "1/1", "1/2", "1/2D", "1/4", "1/4T", "1/4D", "1/8", "1/8T", "1/16", "1/16T", "1/32"
};

typedef fl_bs2_vst_t bs2_vst_t;

typedef struct {
    bs2_vst_t v[BSMONO_POLY];
    float     part_lfo_ph;
} bs2_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("BS-MONO", sizeof(bs2_mem_t));
#else
_Static_assert(sizeof(bs2_mem_t) <= 34816u, "BS-MONO state over ENG_MEM_PART");
#endif

static void bs2_note_on(track_t *t, voice_t *v)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    bs2_mem_t *bm = (bs2_mem_t *)ENG_MEM(p_idx);
    uint32_t rng_seed;
    int preserve_filter;

    if (vi >= BSMONO_POLY)
        return;
    preserve_filter = (v->env || v->env_out) ? 1 : 0;
    rng_seed = (v->age * 2654435761u) ^ ((p_idx + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0xB5200059u;
    fl_bs2_note_on(&bm->v[vi], v->ph[0], rng_seed, preserve_filter);
}

static void bs2_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    bs2_mem_t *bm = (bs2_mem_t *)ENG_MEM(p_idx);
    const int16_t *p = t->p;
    float buf[CTL];
    float shp_p, shp01, flt_fm01, res01, dt1, bpm, cut_base;
    int32_t det_p, acid_p, bpm_i, cut_q8;
    uint32_t sub_md, grid_i, base_inc, i;

    if (vi >= BSMONO_POLY || n == 0u || n > CTL)
        return;

    shp_p    = fl_bs2_clampf((float)p[P_E0] + (float)(m->shape - (64 << 8)) * (1.0f / 256.0f), 0.0f, 127.0f);
    shp01    = shp_p * (1.0f / 127.0f);
    det_p    = clamp(p[P_E1], -64, 63);
    sub_md   = (uint32_t)clamp(p[P_E2], 0, BS2_SUB_N - 1);
    flt_fm01 = (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f);
    res01    = (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f);
    acid_p   = clamp(p[P_E6], 0, 127);
    grid_i   = (uint32_t)clamp(p[P_E7], 0, BS2_GRID_N - 1);

    base_inc = m->inc ? m->inc : 1u;
    dt1      = (float)base_inc * (1.0f / 4294967296.0f);
    bpm_i    = song.g[G_BPM];
    bpm      = (bpm_i >= 40 && bpm_i <= 300) ? (float)bpm_i : 120.0f;
    cut_q8   = (p[P_E4] << 8) + m->cutoff + ((v->pitch16 - 48 * 16) << 1);
    cut_base = (float)cut_q8 * (1.0f / 256.0f);

    fl_bs2_render(&bm->v[vi], (float)FS, dt1, shp01, det_p, sub_md, flt_fm01,
                  cut_base, res01, acid_p, grid_i, bpm, (int32_t)p[P_FTYPE], buf, n);

    for (i = 0u; i < n; i++)
        out[i] += voice_amp((int32_t)(buf[i] * 30000.0f), m, i);
}

/* ---------------------------------------------------------------------------
 * 24 Modern Bass & Acid Presets (Reese, Neuro, Wobble, 808 Sub, Acid 303, BS2 Classic)
 * {WAVE, DET/O2, SUB, FLT FM, CUT, RES, ACID/OD, LFO GRD}, {A,D,S,R}, fenv, mono, FX, PAT
 * --------------------------------------------------------------------------- */
static const preset_t BSMONO_PRESETS[] = {
    /* Reese */
    { "REESE 98", { 56,  18, BS2_SUB_M1_SIN,  8, 56, 36,  42, BS2_GRID_OFF  }, { 0,  78, 108, 28 }, 38, 1, FX( 4, 24, 12, 16), PAT(2) },
    { "DARK REESE", { 46,  24, BS2_SUB_M2_SIN, 12, 46, 44,  58, BS2_GRID_OFF  }, { 0,  82, 112, 30 }, 42, 1, FX( 8, 28, 14, 22), PAT(2) },
    { "NEURO REESE", { 68,  28, BS2_SUB_M1_TRI, 42, 62, 68,  84, BS2_GRID_1_8  }, { 0,  84, 114, 26 }, 44, 1, FX(10, 18, 12, 14), PAT(2) },
    { "SUB REESE", { 38,  14, BS2_SUB_M1_SAW,  6, 52, 32,  36, BS2_GRID_OFF  }, { 0,  76, 106, 26 }, 40, 1, FX( 2, 16,  0, 10), PAT(2) },

    /* Neuro */
    { "NEURO BASS", { 78,  20, BS2_SUB_M1_PLS, 76, 66, 74,  98, BS2_GRID_OFF  }, { 0,  76, 104, 24 }, 46, 1, FX(12, 14, 10, 14), PAT(1) },
    { "FM GROWL",  { 92,  36, BS2_SUB_M1_TRI, 94, 58, 82, 108, BS2_GRID_1_4  }, { 0,  80, 110, 26 }, 48, 1, FX(14, 10, 14, 16), PAT(2) },
    { "TECH BASS", { 64, -22, BS2_SUB_M1_SIN, 58, 60, 62,  86, BS2_GRID_OFF  }, { 0,  70,  92, 22 }, 50, 1, FX( 8,  0, 12, 12), PAT(1) },
    { "CYBER FM", {102,  44, BS2_SUB_M2_PLS, 88, 70, 72, 112, BS2_GRID_1_16 }, { 0,  78, 100, 24 }, 42, 1, FX(12, 12, 18, 18), PAT(1) },

    /* Wobble (tempo-synced LFO GRID) */
    { "WOBBLE 1/8",  { 84,  16, BS2_SUB_M1_SIN, 18, 56, 76,  74, BS2_GRID_1_8  }, { 0,  84, 116, 26 }, 30, 1, FX( 8, 14,  8, 14), PAT(2) },
    { "WOBBLE 1/4 TRIPLET", { 96,  22, BS2_SUB_M1_TRI, 24, 54, 82,  88, BS2_GRID_1_4T }, { 0,  86, 118, 28 }, 28, 1, FX(10, 12, 12, 14), PAT(2) },
    { "KWA SUB 8", { 34,   8, BS2_SUB_M2_SIN, 14, 50, 56,  62, BS2_GRID_1_8T }, { 0,  82, 112, 26 }, 34, 1, FX( 6,  8, 10, 12), PAT(2) },
    { "DUBSTEP",  { 88, -36, BS2_SUB_M1_PLS, 64, 52, 86, 104, BS2_GRID_1_16 }, { 0,  80, 114, 24 }, 36, 1, FX(14, 16, 14, 18), PAT(1) },

    /* 808 Sub & K-WASUB */
    { "808 SUB",  {  4,   0, BS2_SUB_M1_SIN,  0, 48, 18,  28, BS2_GRID_OFF  }, { 0,  74,  96, 32 }, 32, 1, FX( 2,  0,  0,  6), PAT(2) },
    { "808 DISTORTED", { 16,   4, BS2_SUB_M1_TRI,  8, 54, 28,  92, BS2_GRID_OFF  }, { 0,  76,  98, 30 }, 36, 1, FX(12,  0,  0,  8), PAT(2) },
    { "KWA DEEP SUB", { 12,   6, BS2_SUB_M2_SIN,  4, 46, 24,  44, BS2_GRID_OFF  }, { 0,  78, 104, 34 }, 38, 1, FX( 4,  8,  0, 10), PAT(2) },
    { "SUB SINK", { 24, -44, BS2_SUB_M2_TRI, 10, 50, 34,  52, BS2_GRID_OFF  }, { 0,  74,  94, 28 }, 42, 1, FX( 6,  0,  0,  8), PAT(2) },

    /* Acid 303 */
    { "ACID 303", { 42,   0, BS2_SUB_OFF,     6, 48,104,  84, BS2_GRID_OFF  }, { 0,  68,  72, 18 }, 58, 1, FX( 8,  0, 16, 10), PAT(1) },
    { "DIODE SQUARE", { 84,   2, BS2_SUB_OFF,    12, 44,110, 116, BS2_GRID_OFF  }, { 0,  66,  68, 16 }, 60, 1, FX(12,  0, 18, 12), PAT(1) },
    { "ACID 12",  { 52,   4, BS2_SUB_M1_SAW, 14, 52, 96, 108, BS2_GRID_OFF  }, { 0,  70,  76, 20 }, 54, 1, FX(10,  0, 14, 10), PAT(1) },
    { "RAVE 303", { 62, -18, BS2_SUB_M1_PLS, 26, 56,114, 120, BS2_GRID_1_16 }, { 0,  72,  82, 20 }, 56, 1, FX(16,  0, 22, 14), PAT(1) },

    /* BS2 Classic */
    { "BS2 SYNC", { 54, -24, BS2_SUB_M1_SIN, 16, 84, 46,  48, BS2_GRID_OFF  }, { 0,  78, 108, 30 }, 36, 1, FX( 4, 16, 20, 22), PAT(4) },
    { "BS2 FUNK", { 94,  10, BS2_SUB_M1_PLS, 10, 52, 58,  38, BS2_GRID_OFF  }, { 0,  74,  96, 20 }, 52, 1, FX( 8, 16,  8, 14), PAT(3) },
    { "BS2 LEAD", { 58,  12, BS2_SUB_M1_SAW, 22, 88, 42,  54, BS2_GRID_OFF  }, { 0,  76, 110, 32 }, 32, 1, FX( 6, 20, 24, 26), PAT(4) },
    { "BS2 SUB",  { 40, -48, BS2_SUB_M1_SIN,  8, 60, 40,  46, BS2_GRID_OFF  }, { 0,  74,  96, 26 }, 44, 1, FX( 4,  8,  0, 12), PAT(2) },

    /* Folded ACID + Optional Polyphonic Modes */
    { "ACID LINE",{ 44,   0, BS2_SUB_OFF,     8, 42,104,  72, BS2_GRID_OFF  }, { 0,  68,  84, 16 }, 58, 1, FX( 8,  0, 20, 10), PAT(1) },
    { "ACID SQUARE", { 96,   0, BS2_SUB_OFF,     6, 36, 94,  68, BS2_GRID_OFF  }, { 0,  64,  76, 14 }, 54, 1, FX( 8,  0, 20, 10), PAT(1) },
    { "ACID RAGE",{ 52,   0, BS2_SUB_M1_SAW, 18, 56,116, 116, BS2_GRID_OFF  }, { 0,  68,  88, 18 }, 60, 1, FX(14,  0, 12,  4), PAT(1) },
    { "ACID DUB", { 38,   0, BS2_SUB_M1_SIN, 10, 32, 74,  52, BS2_GRID_OFF  }, { 0,  82,  92, 24 }, 46, 1, FX( 4,  0, 48, 28), PAT(1) },
    { "BASS STATION POLY", { 56,   7, BS2_SUB_M1_SAW, 14, 78, 36,  32, BS2_GRID_OFF  }, { 6,  82, 110, 44 }, 32, 0, FX( 4, 28, 22, 40), PAT(6) },
    { "ACID POLY",{ 84,  12, BS2_SUB_OFF,    18, 58, 92,  78, BS2_GRID_OFF  }, { 0,  74,  88, 28 }, 48, 0, FX( 8, 22, 26, 32), PAT(3) },
    /* v5.24 Modern BASS Repertoire & Clean-Room Prophet 12 Character Presets */
    { "REESE NEURO",    { 64,  28, BS2_SUB_M1_SAW, 34, 62, 68,  92, BS2_GRID_1_16 }, { 0,  80, 118, 26 }, 42, 1, FX(14, 24, 18, 22), PAT(2) },
    { "FM GROWL BS",    { 78, -12, BS2_SUB_M1_PLS, 84, 58, 86, 108, BS2_GRID_1_8  }, { 0,  74, 102, 20 }, 56, 1, FX(18, 14, 16, 18), PAT(1) },
    { "SUB ACID 303",   { 46,   0, BS2_SUB_M1_SIN, 12, 40,108,  88, BS2_GRID_OFF  }, { 0,  66,  72, 16 }, 62, 1, FX(10,  0, 22, 12), PAT(1) },
    { "PLUCK SUB BS",   { 52,   5, BS2_SUB_M1_SIN, 16, 48, 52,  64, BS2_GRID_OFF  }, { 0,  58,  28, 22 }, 52, 1, FX( 6, 10, 14, 18), PAT(3) },
    { "P12 BRASS POLY", { 60,   9, BS2_SUB_M1_SAW, 24, 74, 48,  46, BS2_GRID_OFF  }, { 8,  84, 114, 48 }, 38, 0, FX( 8, 28, 24, 46), PAT(6) },
    { "P12 HACK LEAD",  { 88,  14, BS2_SUB_OFF,    46, 86, 62,  84, BS2_GRID_OFF  }, { 0,  76, 108, 28 }, 46, 1, FX(16, 18, 28, 36), PAT(4) },
    { "P12 TFB PAD",    { 54,  18, BS2_SUB_M1_PLS, 20, 68, 54,  42, BS2_GRID_OFF  }, {28,  94, 120, 74 }, 24, 0, FX( 4, 34, 36, 68), PAT(5) },
    { "P12 GIRTH BASS", { 48,  -8, BS2_SUB_M1_SAW, 28, 50, 64,  96, BS2_GRID_OFF  }, { 0,  72, 104, 22 }, 54, 1, FX(14, 12, 14, 20), PAT(2) },
    /* v5.31 Rock Bass Pack (+4) */
    { "ROCK P-BASS PICK", { 68,   0, BS2_SUB_M1_PLS, 18, 46, 52,  68, BS2_GRID_OFF  }, { 0,  64,  78, 18 }, 54, 1, FX( 8,  6,  8, 16), PAT(2) },
    { "ROCK FUZZ BASS",   { 74,  -6, BS2_SUB_M1_SAW, 36, 54, 96, 116, BS2_GRID_OFF  }, { 0,  72,  96, 22 }, 58, 1, FX(16, 10, 12, 20), PAT(1) },
    { "ROCK SUB FINGER",  { 44, -12, BS2_SUB_M1_SIN, 10, 38, 36,  42, BS2_GRID_OFF  }, { 0,  76, 104, 24 }, 46, 1, FX( 4,  8,  6, 14), PAT(2) },
    { "PROG RICK BASS",   { 82,   4, BS2_SUB_M1_SAW, 26, 56, 78,  92, BS2_GRID_OFF  }, { 0,  68,  86, 20 }, 56, 1, FX(12, 18, 14, 24), PAT(1) },
    /* v5.33 Hip-Hop / Trap / Drill / Phonk / West Coast 808 Pack (+6) */
    { "DRILL 808 SLIDE",  {  6,   0, BS2_SUB_M1_SIN,  6, 44, 22,  68, BS2_GRID_OFF  }, { 0,  86, 108, 38 }, 36, 1, FX( 8,  0,  0,  8), PAT(2) },
    { "TRAP ZAY 808",     { 10,   0, BS2_SUB_M1_SIN,  4, 48, 20,  54, BS2_GRID_OFF  }, { 0,  82,  98, 34 }, 34, 1, FX( 6,  0,  0,  6), PAT(2) },
    { "SPINZ 808 PUNCH",  {  8,   2, BS2_SUB_M1_TRI,  8, 52, 26,  62, BS2_GRID_OFF  }, { 0,  80,  94, 30 }, 40, 1, FX( 8,  0,  0,  6), PAT(2) },
    { "METRO REESE 808",  { 28,  18, BS2_SUB_M1_SAW, 14, 46, 36,  74, BS2_GRID_OFF  }, { 0,  86, 112, 36 }, 38, 1, FX(10, 10,  4, 12), PAT(2) },
    { "PHONK DIST 808",   { 20,   4, BS2_SUB_M1_TRI, 18, 56, 44, 112, BS2_GRID_OFF  }, { 0,  82, 104, 32 }, 44, 1, FX(16,  0,  0, 10), PAT(2) },
    { "WEST COAST G-WHINE",{ 2,   0, BS2_SUB_OFF,     0,104, 18,  16, BS2_GRID_OFF  }, { 4,  90, 120, 38 }, 12, 1, FX( 2, 14, 24, 28), PAT(4) },
    /* v5.34 City Pop & Nu Metal Basses (+2 -> 50) */
    { "TOKYO FUNK SLAP",   {18,   6, BS2_SUB_M1_TRI,  8, 76, 46,  42, BS2_GRID_OFF  }, { 0,  58,  28, 22 }, 52, 1, FX( 4, 14,  6, 14), PAT(2) },
    { "FIELDY CLANK 5STR", {22,   4, BS2_SUB_M1_SIN, 16, 98, 56, 108, BS2_GRID_OFF  }, { 0,  52,  24, 18 }, 56, 1, FX(14,  0,  0, 10), PAT(2) },
};

/* v5.33: auto-arm V_LEGATO + glide time for Drill/Trap/West-Coast slide presets (indices 38..43) */
static void bs2_apply_preset(uint32_t ti, uint32_t pi)
{
    static const uint8_t GLIDE_TBL[6] = { 54u, 36u, 22u, 46u, 32u, 52u };
    if (ti >= NTRK) return;
    if (pi >= 38u && pi < 44u) {
        trk[ti].p[P_VOICE] = V_LEGATO;
        trk[ti].p[P_GLIDE] = GLIDE_TBL[pi - 38u];
        trk[ti].p[P_GLMODE] = 1; /* TIME mode for consistent octave slides */
    }
}

static const engine_t ENG_BSMONO = {
    .name       = "BS-MONO",
    .page_title = { "BS2 OSC", "ACID VCF" },
    .edit = {
        { "WAVE",   F_PCT,    0, 127,            52, 0,        0 },
        { "DET/O2", F_BIPCT,-64,  63,            14, 0,        0 },
        { "SUB",    F_ENUM,   0, BS2_SUB_N - 1,   1, N_BS2_SUB, 0 },
        { "FLT FM", F_PCT,    0, 127,            16, 0,        0 },
        { "CUT",    F_CUTOFF, 0, 127,            68, 0,        0 },
        { "RES",    F_PCT,    0, 127,            48, 0,        0 },
        { "ACID/OD",F_PCT,    0, 127,            24, 0,        0 },
        { "LFO GRD",F_ENUM,   0, BS2_GRID_N - 1,  0, N_BS2_GRID,0 },
    },
    .presets  = BSMONO_PRESETS,
    .npresets = NELEM(BSMONO_PRESETS),
    .knob     = { P_E4, P_E5, P_E6, P_E3 },
    .poly     = BSMONO_POLY,
    .mem      = (uint16_t)sizeof(bs2_mem_t),
    .keep     = 1u,
    .note_on  = bs2_note_on,
    .render   = bs2_render,
};

#endif /* UNLEASHED_ENG_BSMONO_C */
