/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #73 TEXTURA (ENG_TEXTURA, ENGI_TEXTURA = 73u) — Clean-Room Procedural Biome,
 * Nature & Foley Soundscape Engine:
 *   - 8 Selectable Biomes (P_E0):
 *       0: RAIN   — Gentle mist, tropical downpour, roof drizzle, harmonic rainpad
 *       1: STORM  — Monsoon thunder, distant squalls, volcanic rumble, tempest choir
 *       2: WIND   — Pine canopy, desert sandstorm, icy aurora wind, alpine howl
 *       3: FIRE   — Cozy hearth, raging wildfire, ember drone, sparks & ash
 *       4: STREAM — Mountain brook, cave drops, crystal creek, glacial melt
 *       5: OCEAN  — Pacific surf, deep undertow, tidal shimmer, rocky cove
 *       6: FOREST — Night jungle, bamboo wind chime, leafy canopy, moss sanctuary
 *       7: URBAN  — Subway drizzle, ventilation hum, neon rainpad, frosted glass
 *   - 3-Layer Stereo Procedural DSP:
 *       Layer 1: Continuous Bed — Kellet pink noise + Brownian sub-rumble +
 *                2-octave Perlin/fBm turbulence + dual ZDF SVF air-shear sweeps +
 *                TONE_TRACK pitched sub-drone & 4-partial harmonic halo (0%->100%)
 *       Layer 2: Stochastic Poisson / Velvet Micro-Events — 6-slot polyphonic
 *                event pool (chirped water bubbles, fire crackles, twig/gravel snaps,
 *                leaf/tin impulses, thunder/wave thumps, bamboo/ice chimes) with
 *                exact exponential Poisson inter-arrival (DENS) & stereo pan (SPREAD)
 *       Layer 3: Resonant Canopy / Space Modal Filterbank — 6 tunable ZDF SVF
 *                bandpass resonators with biome-specific & pitch-tracked modes (RESO)
 *   - Direct float32 stereo render (textura_render_f32 for ENG_RENDER_F32) plus
 *     int32/int16 fallback wrapper (textura_render via ul_voice_side_ptr())
 *   - 44 curated factory presets calibrated in the 0.12-0.24 RMS pocket
 *
 * Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 * sizeof(textura_part_t) <= 34816u.
 */
#ifndef UNLEASHED_ENG_TEXTURA_C
#define UNLEASHED_ENG_TEXTURA_C

#include "../ul_dsp_compat.h"
#include "../../fl_orig/kernels/textura_kernel.h"

#ifndef ENGI_TEXTURA
#define ENGI_TEXTURA 73u
#endif

#define TEXTURA_POLY       16u
#define TX_EV_SLOTS        FL_TX_EV_SLOTS
#define TX_MODES           FL_TX_MODES
#define N_TEXTURA_PRESETS  44u

enum {
    TX_BIOME_RAIN   = FL_TX_BIOME_RAIN,
    TX_BIOME_STORM  = FL_TX_BIOME_STORM,
    TX_BIOME_WIND   = FL_TX_BIOME_WIND,
    TX_BIOME_FIRE   = FL_TX_BIOME_FIRE,
    TX_BIOME_STREAM = FL_TX_BIOME_STREAM,
    TX_BIOME_OCEAN  = FL_TX_BIOME_OCEAN,
    TX_BIOME_FOREST = FL_TX_BIOME_FOREST,
    TX_BIOME_URBAN  = FL_TX_BIOME_URBAN,
    TX_BIOME_N      = FL_TX_BIOME_N
};

static const char *const TEXTURA_BIOME_NAMES[TX_BIOME_N] = {
    "RAIN", "STORM", "WIND", "FIRE", "STREAM", "OCEAN", "FOREST", "URBAN"
};

typedef struct {
    fl_tx_voice_t v[TEXTURA_POLY];
    uint32_t      part_rng;
    uint32_t      ev_seq;
} textura_part_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("TEXTURA", sizeof(textura_part_t));
#else
_Static_assert(sizeof(textura_part_t) <= 34816u, "TEXTURA state over ENG_MEM_PART");
#endif

static void textura_note_on(track_t *t, voice_t *v)
{
    if (!t || !v) return;
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= TEXTURA_POLY) return;
    textura_part_t *pm = (textura_part_t *)ENG_MEM(ti);
    int16_t params[8];
    uint32_t k;
    for (k = 0u; k < 8u; k++) params[k] = t->p[P_E0 + k];
    uint32_t seed = (v->age * 2654435761u) ^ ((ti + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x54585452u;
    fl_tx_note_on(&pm->v[vi], params, (float)FS, (uint8_t)v->note, seed);
}

static void textura_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    if (!t || !v || !out_l || !out_r || n == 0u || n > CTL) return;
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= TEXTURA_POLY) return;
    textura_part_t *pm = (textura_part_t *)ENG_MEM(ti);
    fl_tx_voice_t *vs = &pm->v[vi];
    if (!vs->inited) textura_note_on(t, v);

    float fs = (float)FS;
    float cut_mod = m ? ((float)(m->cutoff - (64 << 8)) * (0.35f / 256.0f) * (1.0f / 127.0f)) : 0.0f;
    float shp_mod = m ? ((float)(m->shape - (64 << 8)) * (0.35f / 256.0f) * (1.0f / 127.0f)) : 0.0f;
    uint32_t base_inc = (m && m->inc) ? m->inc : 1u;
    float f0_hz = flm_clampf((float)base_inc * (fs * (1.0f / 4294967296.0f)), 24.0f, 4800.0f);
    if (m && m->fine) f0_hz *= 1.0f + (float)m->fine * (1.0f / 4096.0f);
    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float voice_sc = (float)VOICE_FS * (1.0f / 32768.0f);

    fl_orig_voice_in_t in;
    uint32_t k;
    memset(&in, 0, sizeof(in));
    in.sample_rate = fs;
    in.note = (uint8_t)v->note;
    in.gate = v->gate ? 1u : 0u;
    for (k = 0u; k < 8u; k++) in.p[k] = t->p[P_E0 + k];

    fl_tx_render_f32(vs, &in, f0_hz, cut_mod, shp_mod, a0, a1, voice_sc, out_l, out_r, n);
}

/* int16/int32 bus fallback wrapper using ul_voice_side_ptr() / ul_voice_side_commit() */
static void textura_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;

    if (!out || n == 0u || n > CTL)
        return;
    for (i = 0u; i < n; i++)
        fl[i] = fr[i] = 0.0f;
    textura_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++) {
        float mid  = 0.5f * (fl[i] + fr[i]);
        float side = 0.5f * (fr[i] - fl[i]);
        int32_t ms = (int32_t)(mid * 32768.0f + (mid >= 0.0f ? 0.5f : -0.5f));
        out[i] += ms;
        if (vside) {
            int32_t ss = (int32_t)(side * 32768.0f + (side >= 0.0f ? 0.5f : -0.5f));
            vside[i] = ss;
            if (ss != 0)
                has_side = 1;
        }
    }
    if (has_side)
        ul_voice_side_commit();
}

/* 44 Expressive Biome, Nature, Foley & Harmonic Soundscape Presets (ZERO "INIT"):
 * {BIOME, DENS, TONETRK, ATMOS, BODY, RESO, MOTION, SPREAD}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t TEXTURA_PRESETS[N_TEXTURA_PRESETS] = {
    /* RAIN (0..3) */
    { "GENTLE MIST",   { TX_BIOME_RAIN,   34,   0,  76,  62,  30,  44,  78 }, { 18, 92, 114, 72 },  0, 0, FX(0, 18, 22, 64), PAT(5) },
    { "TROPIC DOWNPOUR", { TX_BIOME_RAIN,  114,   0,  90,  84,  38,  58,  92 }, {  6, 94, 118, 56 },  0, 0, FX(0, 12, 14, 52), PAT(5) },
    { "HARMONIC RAIN", { TX_BIOME_RAIN,   78, 108,  72,  74,  68,  46,  88 }, { 24, 96, 118, 78 }, 10, 0, FX(0, 32, 34, 76), PAT(5) },
    { "TIN ROOF DRIZZLE", { TX_BIOME_RAIN,   72,  14,  62,  92,  74,  38,  74 }, {  2, 88, 110, 48 },  0, 0, FX(0, 16, 26, 62), PAT(4) },

    /* STORM (4..7) */
    { "MONSOON THUNDER", { TX_BIOME_STORM,  92,   0,  96,  56,  48,  86,  96 }, {  8, 94, 118, 68 },  0, 0, FX(2, 16, 24, 68), PAT(5) },
    { "DISTANT SQUALL", { TX_BIOME_STORM,  54,  22,  86,  48,  52,  74,  84 }, { 22, 96, 116, 76 },  6, 0, FX(0, 24, 30, 74), PAT(5) },
    { "VOLCANIC RUMBLE", { TX_BIOME_STORM,  36,  18, 108,  34,  62,  68,  64 }, { 14, 94, 118, 66 },  0, 1, FX(6, 12, 18, 58), PAT(2) },
    { "TEMPEST CHOIR", { TX_BIOME_STORM,  64, 116,  88,  68,  78,  76,  98 }, { 28, 96, 120, 84 }, 12, 0, FX(0, 38, 36, 82), PAT(5) },

    /* WIND (8..11) */
    { "PINE CANOPY",   { TX_BIOME_WIND,   28,   0,  86,  66,  54,  72,  82 }, { 24, 96, 116, 74 },  0, 0, FX(0, 22, 24, 66), PAT(5) },
    { "SANDSTORM",     { TX_BIOME_WIND,   86,   0,  94,  86,  44,  88,  76 }, { 10, 92, 116, 58 },  0, 0, FX(2, 18, 22, 56), PAT(4) },
    { "AURORA WIND",   { TX_BIOME_WIND,   32,  98,  86,  78,  82,  64,  96 }, { 32, 98, 120, 86 }, 14, 0, FX(0, 40, 38, 84), PAT(5) },
    { "ALPINE HOWL",   { TX_BIOME_WIND,   22,  56,  90,  58,  88,  84,  80 }, { 18, 94, 114, 72 }, 12, 1, FX(0, 28, 34, 72), PAT(4) },

    /* FIRE (12..15) */
    { "COZY HEARTH",   { TX_BIOME_FIRE,   66,   0,  72,  54,  34,  44,  68 }, {  8, 90, 114, 54 },  0, 0, FX(0, 10, 14, 46), PAT(4) },
    { "RAGING WILDFIRE", { TX_BIOME_FIRE,  118,   0,  96,  82,  44,  92,  88 }, {  4, 92, 118, 52 },  0, 0, FX(4, 14, 18, 54), PAT(1) },
    { "EMBER DRONE",   { TX_BIOME_FIRE,   58,  94,  74,  52,  64,  52,  78 }, { 20, 96, 118, 76 },  8, 0, FX(0, 30, 32, 72), PAT(5) },
    { "SPARKS & ASH",  { TX_BIOME_FIRE,   98,  36,  58,  96,  58,  66,  92 }, {  0, 86,  98, 44 }, 14, 0, FX(0, 22, 30, 60), PAT(7) },

    /* STREAM (16..19) */
    { "MOUNTAIN BROOK", { TX_BIOME_STREAM, 96,   0,  74,  76,  46,  62,  84 }, {  6, 92, 114, 56 },  0, 0, FX(0, 18, 20, 58), PAT(4) },
    { "CAVE DROPS",    { TX_BIOME_STREAM, 58,  22,  66,  64,  96,  34,  94 }, {  0, 92, 106, 68 },  0, 0, FX(0, 24, 42, 86), PAT(7) },
    { "CRYSTAL CREEK", { TX_BIOME_STREAM, 82,  88,  66,  84,  76,  54,  88 }, {  4, 92, 108, 66 }, 12, 0, FX(0, 30, 36, 74), PAT(6) },
    { "GLACIAL MELT",  { TX_BIOME_STREAM, 56,  64,  70,  88,  84,  48,  90 }, { 16, 94, 114, 74 }, 10, 0, FX(0, 34, 34, 78), PAT(5) },

    /* OCEAN (20..23) */
    { "PACIFIC SURF",  { TX_BIOME_OCEAN,  48,   0,  94,  62,  38,  78,  92 }, { 22, 96, 118, 78 },  0, 0, FX(0, 20, 22, 68), PAT(5) },
    { "DEEP UNDERTOW", { TX_BIOME_OCEAN,  26,  44, 102,  36,  68,  62,  86 }, { 20, 96, 118, 72 },  8, 1, FX(4, 24, 26, 70), PAT(2) },
    { "TIDAL SHIMMER", { TX_BIOME_OCEAN,  52, 112,  84,  74,  78,  66,  96 }, { 28, 98, 120, 84 }, 12, 0, FX(0, 38, 36, 82), PAT(5) },
    { "ROCKY COVE",    { TX_BIOME_OCEAN,  74,   0,  86,  70,  56,  82,  90 }, { 12, 94, 116, 68 },  0, 0, FX(0, 20, 26, 66), PAT(5) },

    /* FOREST (24..27) */
    { "NIGHT JUNGLE",  { TX_BIOME_FOREST, 88,   0,  76,  72,  52,  56,  94 }, { 12, 94, 114, 66 },  0, 0, FX(0, 22, 28, 72), PAT(5) },
    { "BAMBOO CHIME",  { TX_BIOME_FOREST, 66, 102,  56,  78,  92,  48,  90 }, {  2, 90, 100, 68 }, 12, 0, FX(0, 28, 38, 78), PAT(7) },
    { "LEAFY CANOPY",  { TX_BIOME_FOREST, 76,  28,  78,  68,  62,  64,  86 }, { 18, 94, 114, 70 },  6, 0, FX(0, 24, 28, 68), PAT(5) },
    { "MOSS SANCTUARY", { TX_BIOME_FOREST, 44, 118,  82,  58,  80,  40,  94 }, { 30, 98, 120, 84 }, 10, 0, FX(0, 36, 34, 80), PAT(5) },

    /* URBAN (28..31) */
    { "SUBWAY DRIZZLE", { TX_BIOME_URBAN,  68,   0,  84,  56,  72,  46,  80 }, { 10, 92, 114, 62 },  0, 0, FX(0, 16, 28, 74), PAT(4) },
    { "VENTILATION HUM", { TX_BIOME_URBAN,  24,  76,  90,  44,  86,  32,  68 }, { 14, 96, 118, 60 },  6, 1, FX(4, 20, 18, 62), PAT(2) },
    { "NEON RAINPAD",  { TX_BIOME_URBAN,  62, 120,  78,  78,  74,  54,  94 }, { 24, 96, 118, 80 }, 14, 0, FX(0, 36, 36, 82), PAT(5) },
    { "FROSTED GLASS", { TX_BIOME_URBAN,  54,  92,  68,  92,  88,  58,  96 }, {  6, 92, 108, 72 }, 16, 0, FX(0, 30, 38, 80), PAT(6) },

    /* NATURAL PHENOMENA & ATMOSPHERIC (32..43) */
    { "ANDEAN PUNA WIND",   { TX_BIOME_WIND,   44,  36,  84,  74,  76,  86,  92 }, { 20, 96, 116, 78 },  8, 0, FX(0, 24, 32, 74), PAT(5) },
    { "ARCTIC BLIZZARD",    { TX_BIOME_STORM,  82,  18,  98,  94,  78,  96,  94 }, { 16, 96, 118, 80 }, 10, 0, FX(0, 28, 30, 76), PAT(5) },
    { "HAILSTORM TENT",     { TX_BIOME_RAIN,  122,   0,  68, 104,  64,  76,  86 }, {  1, 86, 108, 42 },  0, 0, FX(0, 14, 18, 52), PAT(4) },
    { "TROPICAL WATERFALL", { TX_BIOME_STREAM,118,   0, 108,  86,  36,  78,  96 }, { 12, 96, 120, 72 },  0, 0, FX(0, 20, 22, 70), PAT(5) },
    { "CALDERA FUMAROLE",   { TX_BIOME_FIRE,   46,  48, 104,  32,  84,  60,  66 }, { 14, 94, 118, 64 },  6, 1, FX(5, 14, 20, 64), PAT(2) },
    { "COASTAL FOG & SURF", { TX_BIOME_OCEAN,  38,  86,  92,  54,  68,  48,  94 }, { 34, 98, 120, 88 },  8, 0, FX(0, 38, 36, 86), PAT(5) },
    { "CICADA TWILIGHT",    { TX_BIOME_FOREST,110,  74,  78,  80,  74,  68,  96 }, { 22, 96, 118, 80 }, 10, 0, FX(0, 32, 34, 78), PAT(5) },
    { "SUBTERRANEAN RIVER", { TX_BIOME_STREAM, 78,  12,  96,  44,  90,  52,  92 }, { 14, 94, 116, 74 },  0, 0, FX(0, 22, 42, 88), PAT(5) },
    { "DESERT NIGHT WIND",  { TX_BIOME_WIND,   26, 112,  76,  72,  70,  42,  98 }, { 28, 98, 120, 88 }, 12, 0, FX(0, 36, 40, 86), PAT(5) },
    { "SPRING THAW BROOK",  { TX_BIOME_STREAM, 90, 104,  60,  98,  86,  64,  90 }, {  2, 90, 104, 64 }, 14, 0, FX(0, 28, 34, 76), PAT(6) },
    { "MOUNTAIN LIGHTNING", { TX_BIOME_STORM, 104,   0,  88,  78,  68,  94,  98 }, {  0, 90, 112, 74 }, 10, 0, FX(3, 18, 44, 86), PAT(4) },
    { "BAMBOO MONSOON",     { TX_BIOME_FOREST,116,  30,  92,  70,  94,  74,  94 }, {  4, 92, 114, 64 },  6, 0, FX(0, 22, 30, 74), PAT(5) }
};

static const char *const TEXTURA_CAT[N_TEXTURA_PRESETS] = {
    "FX", "FX", "PAD", "FX",
    "FX", "PAD", "BASS", "PAD",
    "FX", "FX", "PAD", "LEAD",
    "FX", "FX", "PAD", "PLUCK",
    "FX", "PLUCK", "KEYS", "PAD",
    "FX", "BASS", "PAD", "FX",
    "FX", "PLUCK", "PAD", "PAD",
    "FX", "BASS", "PAD", "KEYS",
    "FX", "FX", "FX", "FX",
    "BASS", "PAD", "PAD", "FX",
    "PAD", "KEYS", "FX", "FX"
};

static const engine_t ENG_TEXTURA = {
    .name       = "TEXTURA",
    .page_title = { "BIOME", "SPACE" },
    .edit = {
        { "BIOME",   F_ENUM,   0, TX_BIOME_N - 1, 0, TEXTURA_BIOME_NAMES, 0 },
        { "DENS",    F_PCT,    0, 127,            64, 0, 0 },
        { "TONETRK", F_PCT,    0, 127,            24, 0, 0 },
        { "ATMOS",   F_PCT,    0, 127,            76, 0, 0 },
        { "BODY",    F_CUTOFF, 0, 127,            72, 0, 0 },
        { "RESO",    F_PCT,    0, 127,            48, 0, 0 },
        { "MOTION",  F_PCT,    0, 127,            54, 0, 0 },
        { "SPREAD",  F_PCT,    0, 127,            82, 0, 0 },
    },
    .presets  = TEXTURA_PRESETS,
    .npresets = NELEM(TEXTURA_PRESETS),
    .knob     = { P_E0, P_E1, P_E2, P_E5 },
    .poly     = TEXTURA_POLY,
    .mem      = (uint16_t)sizeof(textura_part_t),
    .keep     = 0u,
    .note_on  = textura_note_on,
    .render   = textura_render,
};

#endif /* UNLEASHED_ENG_TEXTURA_C */
