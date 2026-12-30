/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #64 NOISE PRO (ENG_NOISEPRO, ENGI_NOISEPRO = 64u) — thin Felucca adapter
 * delegating pure C11 procedural noise synthesis to
 * firmware/src/fl_orig/kernels/noisepro_kernel.h. */
#ifndef UNLEASHED_ENG_NOISEPRO_C
#define UNLEASHED_ENG_NOISEPRO_C

#include "../dsp_float.h"
#include "../../fl_orig/kernels/noisepro_kernel.h"

#ifndef ENGI_NOISEPRO
#define ENGI_NOISEPRO 64u
#endif

#define NOISEPRO_POLY   16u
#define NOISEPRO_SH_B   FL_NOISEPRO_SH_B
#define NOISEPRO_D3_LEN FL_NOISEPRO_D3_LEN

enum {
    NP_VELVET = FL_NP_VELVET,
    NP_PERLIN = FL_NP_PERLIN,
    NP_WDFNZ = FL_NP_WDFNZ,
    NP_RESO3 = FL_NP_RESO3,
    NP_SHPRD = FL_NP_SHPRD,
    NP_CRACKL = FL_NP_CRACKL,
    NP_BITGLCH = FL_NP_BITGLCH,
    NP_DUST3D = FL_NP_DUST3D,
    NP_ALGO_N = FL_NP_ALGO_N
};

static const char *const N_NOISEPRO_ALGO[NP_ALGO_N] = {
    "VELVET", "PERLIN", "WDF-NZ", "RESO-3", "SHPRD", "CRACKL", "BITGLCH", "DUST3D"
};

typedef fl_noisepro_vst_t noisepro_vst_t;

typedef struct {
    noisepro_vst_t v[NOISEPRO_POLY];
} noisepro_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("NOISEPRO", sizeof(noisepro_mem_t));
#else
_Static_assert(sizeof(noisepro_mem_t) <= 34816u, "NOISEPRO state over ENG_MEM_PART");
#endif

static void noisepro_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    if (p >= NPART || vi >= NOISEPRO_POLY) return;
    noisepro_mem_t *mem = (noisepro_mem_t *)ENG_MEM(p);
    uint32_t seed = ((uint32_t)v->note + 1u) * 0x9E3779B9u ^ (uint32_t)v->fine * 0x85EBCA6Bu;
    fl_noisepro_vst_reset(&mem->v[vi], seed);
}

static void noisepro_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    if (ti >= NPART || vi >= NOISEPRO_POLY || n == 0u || n > CTL) return;
    noisepro_mem_t *mem = (noisepro_mem_t *)ENG_MEM(ti);
    noisepro_vst_t *vs = &mem->v[vi];
    if (!vs->inited) {
        uint32_t seed = ((uint32_t)v->note + 1u) * 0x9E3779B9u ^ ((vi + 1u) * 0x243F6A88u);
        fl_noisepro_vst_reset(vs, seed);
    }

    const int16_t *p = t->p;
    uint32_t algo   = (uint32_t)clamp(p[P_E0], 0, NP_ALGO_N - 1);
    float color01   = flm_clampf(((float)p[P_E1] + (m ? (float)(m->shape - (64 << 8)) * (0.5f / 256.0f) : 0.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);
    float dens01    = (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f);
    float cut_v     = flm_clampf((float)p[P_E3] + (m ? (float)m->cutoff * (1.0f / 256.0f) : 0.0f), 0.0f, 127.0f);
    float res01     = (float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f);
    float trk01     = (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f);
    float turb01    = (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f);
    float space01   = (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f);
    float pitch_st  = (m ? (float)m->pitch16 * (1.0f / 16.0f) : 60.0f) - 60.0f;

    float y_mid[CTL], y_side[CTL];
    int is_dust3d = (algo == NP_DUST3D);
    fl_noisepro_render_f32(vs, (float)FS, algo, color01, dens01, cut_v, res01,
                           trk01, turb01, space01, pitch_st, y_mid, is_dust3d ? y_side : NULL, n);
    int32_t *vside = ul_voice_side_ptr();
    for (uint32_t i = 0u; i < n; i++) {
        out[i] += voice_amp((int32_t)(y_mid[i] * 31000.0f), m, i);
        if (is_dust3d && vside)
            vside[i] = voice_amp((int32_t)(y_side[i] * 24000.0f), m, i);
    }
    if (is_dust3d) ul_voice_side_commit();
}

static const preset_t NOISEPRO_PRESETS[] = {
    { "VELVET AIR",   { NP_VELVET,  88, 112, 104,  18,  48,  34,  46 }, { 42, 90, 118, 82 }, 12, 0, FX(0, 32, 24, 72), PAT(5)  },
    { "SILK WIND",  { NP_PERLIN,  44,  58,  72,  82,  96,  64,  38 }, { 64, 92, 116, 88 }, 18, 0, FX(0, 28, 30, 76), PAT(5)  },
    { "WDF VINYL",  { NP_WDFNZ,   24,  48,  82,  26,  16,  32,  68 }, {  8, 78, 116, 58 },  8, 0, FX(4, 12, 16, 42), PAT(5)  },
    { "GLASS FRIC", { NP_RESO3,  112,  86,  92, 108, 116,  48,  44 }, { 14, 86, 104, 74 }, 16, 0, FX(0, 26, 36, 72), PAT(7)  },
    { "RISER SHEPARD", { NP_SHPRD,   84, 108,  76,  84,  64,  42,  52 }, { 48, 94, 120, 78 }, 22, 0, FX(0, 38, 34, 78), PAT(5)  },
    { "HEARTH FIRE", { NP_CRACKL,  64,  54,  86,  42,  12,  56,  34 }, { 18, 88, 118, 72 }, 10, 0, FX(4, 14, 20, 56), PAT(5)  },
    { "XOR TELEMETRY",  { NP_BITGLCH, 42,  76,  96,  52, 118,  72,  28 }, {  0, 68,  82, 42 }, 24, 0, FX(6, 18, 34, 44), PAT(3)  },
    { "3D SPARKS",  { NP_DUST3D,  92,  74, 102,  66,  84,  62,  84 }, { 12, 86, 112, 76 }, 14, 0, FX(0, 44, 38, 80), PAT(7)  },
    { "VELVET SNARE", { NP_VELVET,  74, 118,  98,  34,  32,  48,  52 }, {  0, 44,   0, 28 }, 34, 0, FX(12, 0, 12, 36), PAT(12) },
    { "CANYON BREEZE", { NP_PERLIN,  32,  42,  58,  94,  88,  86,  54 }, { 56, 94, 118, 92 }, 16, 0, FX(0, 36, 36, 82), PAT(5)  },
    { "TUBE NOISE", { NP_WDFNZ,   38,  28,  74,  22,  24,  28,  96 }, { 28, 86, 118, 68 }, 12, 0, FX(8, 20, 22, 54), PAT(5)  },
    { "BAMBOO RAIN",  { NP_RESO3,   64,  72,  84,  96, 104,  38,  36 }, {  0, 74,  88, 56 }, 22, 0, FX(0, 22, 30, 62), PAT(6)  },
    { "FALL ABYSS", { NP_SHPRD,   28,  20,  64,  78,  48,  46,  62 }, { 16, 98,  92, 94 }, 20, 0, FX(4, 34, 40, 84), PAT(8)  },
    { "DISTANT THUNDER", { NP_CRACKL,  14,  38,  44,  38,  16,  92,  48 }, { 14, 96,  64, 96 }, 28, 0, FX(10, 12, 32, 86), PAT(8) },
    { "CYBER GLITCH", { NP_BITGLCH, 86,  94, 108,  68, 124,  96,  42 }, {  0, 62,  64, 36 }, 28, 0, FX(8, 22, 32, 48), PAT(1)  },
    { "AURORA CLOUD", { NP_DUST3D,  78,  96,  88,  72,  92,  76,  96 }, { 46, 94, 120, 88 }, 14, 0, FX(0, 48, 42, 84), PAT(5)  },
    { "CRISP HAT",  { NP_VELVET, 114, 124, 116,  28,  24,  54,  24 }, {  0, 32,   0, 22 }, 18, 0, FX(4,  0,  8, 26), PAT(12) },
    { "BREATH PAD", { NP_PERLIN,  68,  72,  84,  74, 112,  52,  48 }, { 48, 92, 118, 84 }, 14, 0, FX(0, 34, 28, 72), PAT(5)  },
    { "VIOLET SATURATION", { NP_WDFNZ,  118,  64, 106,  44,  76,  40,  88 }, {  6, 78, 108, 52 }, 24, 0, FX(8, 24, 26, 54), PAT(3)  },
    { "TURBINE",    { NP_RESO3,  104, 118,  78, 102,  92,  74,  58 }, { 38, 90, 116, 78 }, 26, 0, FX(6, 28, 26, 66), PAT(5)  },
    { "HOVER MIST", { NP_SHPRD,   54,  64,  72,  68,  72,  64,  68 }, { 52, 94, 120, 90 }, 12, 0, FX(0, 42, 36, 82), PAT(5)  },
    { "GEIGER CLICK", { NP_CRACKL, 112,  68,  98,  84,  20,  28,  18 }, {  0, 56, 104, 34 }, 16, 0, FX(0,  0, 18, 38), PAT(12) },
    { "RING ZAP",   { NP_BITGLCH, 24,  48,  92,  46, 127, 118,  34 }, {  0, 52,  32, 32 }, 32, 1, FX(8, 16, 24, 40), PAT(1)  },
    { "COSMIC DUST", { NP_DUST3D,  58,  52,  76,  86,  64,  84, 104 }, { 34, 92, 118, 86 }, 16, 0, FX(0, 46, 44, 86), PAT(5)  },
    { "WIND ANALOG",  { NP_PERLIN,  64,  64,  70,  96, 118,  72,  44 }, { 80, 90, 110, 90 }, 16, 0, FX(0, 30, 20, 80), PAT(5)  },
    { "RAIN DUST",  { NP_DUST3D,  30, 105,  88,  80,  64,  40,  52 }, { 10, 90, 127, 70 }, 14, 0, FX(0,  0, 20, 70), PAT(5)  },
    { "ARCADE 7-BIT",  { NP_BITGLCH, 16, 112, 118,  24, 127,  84,  28 }, {  0, 80,   0, 50 }, 24, 0, FX(0,  0, 10, 20), PAT(3)  },
    { "METAL NOISE",  { NP_RESO3,   24,  44, 100,  48, 100,  36,  38 }, {  0, 75,  40, 60 }, 20, 0, FX(0, 20, 30, 45), PAT(7)  },
    { "NUMBERS STATION",    { NP_BITGLCH,  58,  34,  76,  78, 120, 110,  72 }, {  4, 84, 108, 52 }, 18, 1, FX(0, 14, 42, 68), PAT(3)  },
    { "ALIEN CICADA HIVE",  { NP_RESO3,   118, 102,  96,  94, 108,  92,  68 }, {  2, 76, 112, 54 }, 28, 0, FX(0, 34, 28, 64), PAT(7)  },
    { "ESCHER VORTEX",      { NP_SHPRD,    96, 116,  82,  70,  96,  68,  40 }, { 46, 96, 112, 86 }, 24, 0, FX(0, 34, 32, 74), PAT(5)  },
    { "MRI MAGNETRON",      { NP_RESO3,    38,  66,  52,  84,  88,  46,  62 }, {  0, 82, 118, 44 }, 20, 0, FX(0, 18, 22, 62), PAT(1)  },
    { "GLACIER FRACTURE",   { NP_CRACKL,   42,  46,  64,  76,  36,  82,  54 }, { 16, 98,  96, 102 }, 22, 0, FX(0, 22, 36, 90), PAT(8)  },
    { "EVP SHORTWAVE",      { NP_WDFNZ,    52,  78,  70,  96,  74,  58,  68 }, { 22, 88, 108, 74 }, 16, 0, FX(0, 28, 44, 78), PAT(5)  },
    { "TESLA PLASMA ARC",   { NP_BITGLCH, 106, 112, 114,  44,  96, 122,  76 }, {  0, 72, 106, 38 }, 26, 0, FX(4, 24, 18, 48), PAT(1)  },
    { "BIOMECH HEARTBEAT",  { NP_PERLIN,   18,  20,  50,  78,  64, 112,  84 }, {  4, 72, 108, 64 }, 36, 1, FX(0, 12, 24, 58), PAT(12) },
    { "ZERO-G GLASS SHARD", { NP_DUST3D,   24,  78, 116,  76, 118,  92,  98 }, {  0, 84, 102, 88 }, 24, 0, FX(0, 42, 46, 86), PAT(7)  },
    { "MODEM HANDSHAKE",    { NP_BITGLCH, 122,  72, 102,  86, 127,  88,  58 }, {  0, 64, 102, 28 }, 30, 1, FX(0,  8, 16, 28), PAT(3)  },
    { "ABYSSAL HYDROPHONE", { NP_PERLIN,   10,  26,  40,  62,  42,  94,  72 }, { 74, 98, 122, 98 }, 14, 0, FX(0, 38, 36, 88), PAT(8)  },
    { "GEIGER DRONE",       { NP_CRACKL,   98,  62, 104, 102,  86,  24,  38 }, { 10, 86, 118, 68 }, 12, 0, FX(0, 16, 28, 66), PAT(6)  },
    { "MARTIAN DUST DEVIL", { NP_DUST3D,   86, 118,  66,  76,  54, 122,  86 }, { 54, 94, 118, 88 }, 20, 0, FX(0, 46, 38, 82), PAT(5)  },
    { "QUANTUM STATIC",     { NP_VELVET,  124,  82, 120,  68,  92,  12,  62 }, {  6, 74,  96, 56 }, 18, 0, FX(0, 32, 34, 70), PAT(7)  },
    { "STEAM VALVE HISS",   { NP_VELVET,   96, 126, 100,  26,  28,  98,  78 }, {  2, 78, 116, 52 }, 32, 0, FX(0, 10, 14, 54), PAT(12) },
    { "NEURAL FEEDBACK",    { NP_SHPRD,    46,  14,  60,  74, 108, 104,  42 }, { 38, 96, 110, 92 }, 26, 0, FX(0, 30, 34, 74), PAT(5)  },
    { "RADIO JUPITER",      { NP_WDFNZ,    22, 114,  54, 104, 112, 116,  88 }, { 38, 94, 120, 86 }, 22, 0, FX(0, 36, 40, 84), PAT(5)  },
    { "INSECT MANDIBLES",   { NP_CRACKL,  120, 102, 112,  58,  48,  92,  74 }, {  0, 72,  86, 38 }, 28, 0, FX(0,  8, 18, 36), PAT(12) },
    { "SONAR PING VOID",    { NP_RESO3,    16,  42,  84,  96, 127,  58,  86 }, {  0, 86,  88, 94 }, 20, 0, FX(0, 26, 56, 94), PAT(6)  },
    { "SOLAR WIND CORONA",  { NP_DUST3D,  114,  90,  94,  48,  76, 106, 110 }, { 62, 98, 124, 96 }, 14, 0, FX(0, 48, 42, 90), PAT(5)  },
    { "ARCTIC WHITEOUT",    { NP_PERLIN,   78,  88,  90,  92,  72, 108,  66 }, { 52, 96, 122, 94 }, 18, 0, FX(0, 38, 34, 86), PAT(5)  },
    { "HAIL ON GLASS",      { NP_CRACKL,  108,  86, 106, 104,  96,  44,  42 }, {  0, 74,  88, 62 }, 22, 0, FX(0, 22, 32, 72), PAT(7)  },
    { "TORNADO FUNNEL",     { NP_SHPRD,    36,  90,  62,  88,  54, 112,  78 }, { 44, 96, 120, 92 }, 26, 0, FX(4, 34, 36, 84), PAT(8)  },
    { "SAHARA SIROCCO",     { NP_PERLIN,   56,  66,  76,  76,  84,  96,  58 }, { 64, 94, 118, 90 }, 16, 0, FX(0, 32, 38, 82), PAT(5)  },
    { "VOLCANIC FISSURE",   { NP_WDFNZ,    12,  48,  46,  62,  24,  88, 112 }, { 32, 96, 122, 94 }, 24, 1, FX(10, 14, 28, 84), PAT(8) },
    { "GEYSER ERUPTION",    { NP_VELVET,   96,  94, 106,  32,  36,  96,  94 }, {  4, 86, 108, 76 }, 30, 0, FX(4, 18, 24, 74), PAT(12) },
    { "WATERFALL MIST",     { NP_DUST3D,   64, 114,  84,  34,  42,  68,  96 }, { 42, 94, 122, 88 }, 12, 0, FX(0, 36, 32, 84), PAT(5)  },
    { "STALACTITE DRIPS",   { NP_RESO3,    78,  46,  86,  98, 112,  48,  86 }, {  0, 82,  96, 84 }, 14, 0, FX(0, 16, 48, 92), PAT(7)  },
    { "ALPINE AVALANCHE",   { NP_CRACKL,   24,  74,  58,  52,  28, 116,  78 }, { 28, 98, 118, 98 }, 26, 1, FX(8, 16, 26, 86), PAT(8)  },
    { "OCEAN SQUALL",       { NP_PERLIN,   42,  52,  68,  64,  56, 118,  74 }, { 68, 98, 120, 96 }, 22, 0, FX(0, 34, 34, 88), PAT(5)  },
    { "LIGHTNING CRACK",    { NP_CRACKL,   68,  56,  78,  62,  18, 104,  88 }, {  0, 42,  48, 108 }, 38, 0, FX(10, 12, 38, 92), PAT(12) },
    { "TROPICAL MONSOON",   { NP_VELVET,   62,  76,  96,  24,  32,  94,  82 }, { 24, 92, 124, 82 }, 10, 0, FX(0, 30, 28, 80), PAT(5)  },
    { "POLAR AURORA HISS",  { NP_DUST3D,  102,  92,  96,  48,  96,  86, 114 }, { 58, 96, 122, 94 }, 16, 0, FX(0, 46, 44, 90), PAT(5)  },
    { "CANYON WIND SHEAR",  { NP_SHPRD,    72,  46,  84, 106,  94, 114,  58 }, { 48, 94, 116, 88 }, 20, 0, FX(0, 34, 42, 86), PAT(5)  },
    { "WILDFIRE UPDRAFT",   { NP_WDFNZ,    48,  98,  80,  54,  42,  96,  98 }, { 24, 92, 120, 84 }, 24, 0, FX(6, 18, 22, 72), PAT(8)  },
    { "TECTONIC TREMOR",    { NP_PERLIN,    6,  14,  36,  52,  16, 102,  82 }, { 36, 98, 124, 96 }, 18, 1, FX(8, 10, 20, 78), PAT(8)  },
};

static const engine_t ENG_NOISEPRO = {
    .name       = "NOISE PRO",
    .page_title = { "NOISE PRO", "SPACE" },
    .edit = {
        { "ALGO",  F_ENUM,   0, NP_ALGO_N - 1, 0, N_NOISEPRO_ALGO, 0 },
        { "COLOR", F_PCT,    0, 127,          64, 0,               0 },
        { "DENS",  F_PCT,    0, 127,          64, 0,               0 },
        { "CUT",   F_CUTOFF, 0, 127,          84, 0,               0 },
        { "RES",   F_PCT,    0, 127,          32, 0,               0 },
        { "TRK",   F_PCT,    0, 127,          64, 0,               0 },
        { "TURB",  F_PCT,    0, 127,          36, 0,               0 },
        { "SPACE", F_PCT,    0, 127,          32, 0,               0 },
    },
    .presets  = NOISEPRO_PRESETS,
    .npresets = NELEM(NOISEPRO_PRESETS),
    .knob     = { P_E3, P_E4, P_E1, P_E2 },
    .poly     = NOISEPRO_POLY,
    .mem      = (uint16_t)sizeof(noisepro_mem_t),
    .keep     = 0u,
    .note_on  = noisepro_note_on,
    .render   = noisepro_render,
};

#endif /* UNLEASHED_ENG_NOISEPRO_C */
