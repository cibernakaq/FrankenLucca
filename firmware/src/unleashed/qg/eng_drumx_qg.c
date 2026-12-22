/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Copyright (C) 2026 Frederic Valente (@fvalente), Guillermo Lauria (Quantum GammaWave)
 * Ported to Felucca Unleashed as engine #34 DRUM-X (8-lane Microtonic-style A/B morphable drums). */
#include "drumx_voice_qg.c"

typedef struct {
    qdx_voice_t x;
    uint8_t owner;
    int8_t st;
    fm_adaa2_t adaa_out;
    dsp_hiir_2x_t hiir_up, hiir_dn;
} qdx_slot_t;

typedef struct {
    qdx_slot_t lane[DV_NLANE];
} qdx_part_t;

ENG_MEM_FITS("DRUM-X", sizeof(qdx_part_t));

static inline qdx_part_t *qdx_part(const track_t *t)
{
    return (qdx_part_t *)ENG_MEM((uint32_t)(t - trk) % NPART);
}

typedef struct {
    qdx_lane_t lane[DV_NLANE];
    uint8_t lay[DV_NLANE];      /* low nibble: clang layer 0..15, high nibble: osc feedback 0..15 */
    uint8_t mdl[DV_NLANE];      /* bits 0..1: QDXX_CLASSIC/SNARE/CLAP, bits 2..5: clip 0..15 */
} qdx_kit_t;

#define QDXM(m, c) ((uint8_t)(((m) & 3u) | (((c) & 15u) << 2)))

/* 12 curated A/B morphable DRUM-X kits (selected by preset index, morphed smoothly via E0 MRPH) */
static const qdx_kit_t QDX_KITS[] = {
    /* 0: QUANTUM — Quantum GammaWave factory Microtonic kit (clean A -> aggressive B) */
    {
        {
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 1), { 9, 70, 72,  4, 20}, {14, 100, 88, 10, 60}},  /* KICK */
            {QDX_MODE(QDXW_FM,    QDXF_BP, 0), {40, 30, 52, 80, 90}, {46,  18, 64,104, 70}},  /* SNARE */
            {QDX_MODE(QDXW_SINE,  QDXF_BP, 0), {60,  0, 46,127, 84}, {54,   0, 58,127, 76}},  /* CLAP */
            {QDX_MODE(QDXW_METAL, QDXF_HP, 0), {100, 0, 22, 96,116}, {108,  0, 14,112,122}},  /* HAT CL */
            {QDX_MODE(QDXW_METAL, QDXF_HP, 0), {100, 0, 62, 96,112}, {108,  0, 74,112,118}},  /* HAT OP */
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 1), {30, 40, 66, 10, 30}, {36,  60, 76, 20, 50}},  /* TOM */
            {QDX_MODE(QDXW_BELL,  QDXF_HP, 1), {63, 10, 14, 16, 46}, {70,  24, 20, 30, 60}},  /* RIM */
            {QDX_MODE(QDXW_METAL, QDXF_BP, 1), {64,  0, 44, 34, 50}, {68,   0, 54, 46, 62}},  /* BELL */
        },
        {0, 6, 0, 9, 9, 0, 0, 11},
        {0, 0, 0, 0, 0, 0, 0, 0},
    },
    /* 1: TRAP GW — GW-1 produced Trap SNARE & CLAP full-rate models + booming 808 kick */
    {
        {
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 1) | (QDXM_LONG << 5) | QDX_DRIVE, { 6, 64, 96, 2, 34}, {10, 88, 112, 8, 74}},
            {QDX_MODE(QDXW_SINE,  QDXF_BP, 0), {38, 54, 42, 74, 62}, {44,  76, 56, 92, 82}},
            {QDX_MODE(QDXW_SINE,  QDXF_BP, 0), {52, 48, 48,112, 68}, {58,  72, 62,120, 86}},
            {QDX_MODE(QDXW_METAL, QDXF_HP, 0), {106, 0, 18,108,118}, {114,  0, 12,118,124}},
            {QDX_MODE(QDXW_METAL, QDXF_HP, 0), {104, 0, 58,104,114}, {112,  0, 72,116,122}},
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 1), {26, 48, 62,  8, 28}, {34,  68, 72, 18, 48}},
            {QDX_MODE(QDXW_BELL,  QDXF_HP, 1), {68, 12, 14, 20, 56}, {74,  26, 20, 34, 72}},
            {QDX_MODE(QDXW_METAL, QDXF_BP, 1), {72,  0, 38, 28, 64}, {78,   0, 52, 40, 78}},
        },
        {0, 0, 0, 8, 8, 0, 4, 10},
        {0, QDXM(QDXX_SNARE, 6), QDXM(QDXX_CLAP, 5), 0, 0, 0, 0, 0},
    },
    /* 2: MICROTONIC — classic tight electro/IDM synth drums */
    {
        {
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 1), {12, 84, 58,  6, 26}, { 8, 110, 78, 16, 68}},
            {QDX_MODE(QDXW_FM,    QDXF_HP, 1), {46, 38, 44, 72, 84}, {52,  54, 58, 96,102}},
            {QDX_MODE(QDXW_FM,    QDXF_BP, 0), {58,  8, 40,118, 88}, {64,  18, 54,124, 98}},
            {QDX_MODE(QDXW_BELL,  QDXF_HP, 1), {96,  4, 16, 88,112}, {108, 12, 24,104,122}},
            {QDX_MODE(QDXW_BELL,  QDXF_HP, 0), {96,  4, 56, 92,108}, {108, 12, 74,108,118}},
            {QDX_MODE(QDXW_FM,    QDXF_LP, 1), {34, 52, 54, 12, 42}, {42,  76, 68, 28, 64}},
            {QDX_MODE(QDXW_METAL, QDXF_BP, 1), {72, 18, 12, 22, 68}, {82,  32, 22, 42, 86}},
            {QDX_MODE(QDXW_BELL,  QDXF_BP, 0), {70,  6, 48, 20, 76}, {78,  14, 66, 38, 92}},
        },
        {0x10, 0x26, 0x10, 0x0A, 0x0A, 0x12, 0x24, 0x1C},
        {0, 0, 0, 0, 0, 0, 0, 0},
    },
    /* 3: 808 MORPH — warm sub 808 -> driven saturated 808 */
    {
        {
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 1) | (QDXM_LONG << 5), { 5, 58, 98, 2, 14}, { 8, 82, 114, 6, 78}},
            {QDX_MODE(QDXW_SINE,  QDXF_HP, 0), {36, 24, 44, 78, 76}, {42,  40, 58, 96, 94}},
            {QDX_MODE(QDXW_SINE,  QDXF_BP, 0), {54, 40, 46,118, 72}, {56,  64, 58,124, 88}},
            {QDX_MODE(QDXW_METAL, QDXF_HP, 0), {104, 0, 16,102,114}, {110,  0, 22,114,122}},
            {QDX_MODE(QDXW_METAL, QDXF_HP, 0), {104, 0, 64,100,110}, {110,  0, 82,112,118}},
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 1), {24, 34, 68,  4, 18}, {32,  52, 80, 14, 46}},
            {QDX_MODE(QDXW_SINE,  QDXF_BP, 1), {74,  8, 12, 14, 40}, {80,  18, 18, 24, 58}},
            {QDX_MODE(QDXW_METAL, QDXF_BP, 1), {66,  0, 50, 16, 46}, {68,   0, 64, 28, 66}},
        },
        {0, 4, 0, 10, 10, 0, 0, 12},
        {0, 0, QDXM(QDXX_CLAP, 4), 0, 0, 0, 0, 0},
    },
    /* 4: 909 MORPH — punchy techno 909 -> overdriven acid 909 */
    {
        {
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 1) | QDX_DRIVE, {10, 92, 66, 8, 38}, {14, 116, 84, 16, 82}},
            {QDX_MODE(QDXW_FM,    QDXF_BP, 0), {42, 42, 48, 86, 84}, {48,  60, 62,102,100}},
            {QDX_MODE(QDXW_SINE,  QDXF_BP, 0), {56, 52, 44,120, 78}, {60,  76, 56,126, 92}},
            {QDX_MODE(QDXW_METAL, QDXF_HP, 0), {108, 0, 20,108,118}, {114,  0, 28,118,124}},
            {QDX_MODE(QDXW_METAL, QDXF_HP, 0), {108, 0, 68,106,114}, {114,  0, 86,116,122}},
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 1) | QDX_DRIVE, {28, 56, 62, 10, 32}, {36, 76, 74, 22, 56}},
            {QDX_MODE(QDXW_BELL,  QDXF_HP, 1), {66, 16, 16, 28, 62}, {74,  30, 24, 42, 78}},
            {QDX_MODE(QDXW_METAL, QDXF_HP, 0), {88,  0, 62, 76,104}, {96,   0, 80, 90,116}},
        },
        {0x10, 0x24, 0, 0x0C, 0x0C, 0x10, 0x14, 0x0E},
        {0, QDXM(QDXX_SNARE, 5), QDXM(QDXX_CLAP, 6), 0, 0, 0, 0, 0},
    },
    /* 5: INDUSTRIAL — metallic FM clang, feedback & distortion */
    {
        {
            {QDX_MODE(QDXW_FM,    QDXF_LP, 1) | QDX_DRIVE, {10, 88, 76, 14, 62}, {16, 118, 94, 28, 96}},
            {QDX_MODE(QDXW_METAL, QDXF_BP, 0) | QDX_DRIVE, {44, 48, 58, 74, 92}, {52,  76, 72, 98,112}},
            {QDX_MODE(QDXW_BELL,  QDXF_BP, 0) | QDX_DRIVE, {58, 22, 54, 96, 86}, {66,  44, 70,112,106}},
            {QDX_MODE(QDXW_METAL, QDXF_HP, 1), {94,  8, 24, 84,108}, {104, 22, 36,102,120}},
            {QDX_MODE(QDXW_METAL, QDXF_HP, 0), {92,  8, 70, 88,104}, {102, 24, 90,104,118}},
            {QDX_MODE(QDXW_METAL, QDXF_BP, 1) | QDX_DRIVE, {32, 62, 66, 18, 68}, {42,  88, 82, 34, 94}},
            {QDX_MODE(QDXW_BELL,  QDXF_BP, 1) | QDX_DRIVE, {62, 30, 28, 32, 82}, {74,  54, 40, 48,104}},
            {QDX_MODE(QDXW_BELL,  QDXF_BP, 0) | QDX_DRIVE, {56, 14, 64, 30, 88}, {68,  34, 84, 50,112}},
        },
        {0x34, 0x5A, 0x48, 0x3C, 0x3C, 0x46, 0x5A, 0x6E},
        {0, 0, 0, 0, 0, 0, 0, 0},
    },
    /* 6: GLITCH — noise-modulated pitch & chaotic FM bursts */
    {
        {
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 1) | (QDXM_NOISE << 5), {12, 76, 62, 12, 48}, {18, 112, 78, 34, 86}},
            {QDX_MODE(QDXW_FM,    QDXF_BP, 1) | (QDXM_NOISE << 5), {48, 64, 48, 66, 84}, {60,  98, 64, 92,108}},
            {QDX_MODE(QDXW_BELL,  QDXF_HP, 1) | (QDXM_NOISE << 5), {62, 48, 38, 88, 90}, {74,  84, 54,112,114}},
            {QDX_MODE(QDXW_METAL, QDXF_HP, 1) | (QDXM_NOISE << 5), {102,32, 16, 82,110}, {114, 68, 28,106,124}},
            {QDX_MODE(QDXW_METAL, QDXF_BP, 0) | (QDXM_SINE  << 5), {98, 40, 56, 86,104}, {110, 72, 76,108,120}},
            {QDX_MODE(QDXW_FM,    QDXF_LP, 1) | (QDXM_SINE  << 5), {34, 68, 58, 16, 56}, {46,  96, 74, 34, 88}},
            {QDX_MODE(QDXW_BELL,  QDXF_HP, 1) | (QDXM_NOISE << 5), {72, 54, 18, 26, 76}, {86,  86, 30, 44,102}},
            {QDX_MODE(QDXW_BELL,  QDXF_BP, 0) | (QDXM_SINE  << 5), {66, 42, 52, 24, 80}, {78,  78, 72, 42,106}},
        },
        {0x22, 0x38, 0x26, 0x1A, 0x1A, 0x28, 0x3A, 0x4C},
        {0, 0, 0, 0, 0, 0, 0, 0},
    },
    /* 7: FM PERC — melodic West-Coast / FM percussion morphing */
    {
        {
            {QDX_MODE(QDXW_FM,    QDXF_LP, 1), {14, 66, 68,  4, 36}, {20,  94, 84, 12, 74}},
            {QDX_MODE(QDXW_FM,    QDXF_BP, 0), {44, 34, 54, 54, 72}, {52,  58, 68, 82, 98}},
            {QDX_MODE(QDXW_BELL,  QDXF_BP, 0), {58, 16, 48, 76, 78}, {66,  34, 62, 98, 96}},
            {QDX_MODE(QDXW_BELL,  QDXF_HP, 1), {96,  6, 20, 72,106}, {108, 16, 30, 92,120}},
            {QDX_MODE(QDXW_BELL,  QDXF_HP, 0), {94,  6, 62, 74,102}, {106, 16, 80, 94,116}},
            {QDX_MODE(QDXW_FM,    QDXF_LP, 1), {36, 44, 64,  8, 48}, {44,  68, 78, 20, 82}},
            {QDX_MODE(QDXW_BELL,  QDXF_BP, 1), {70, 14, 24, 16, 66}, {78,  32, 36, 32, 92}},
            {QDX_MODE(QDXW_BELL,  QDXF_BP, 0), {64,  8, 60, 12, 74}, {72,  20, 78, 26, 98}},
        },
        {0x12, 0x24, 0x16, 0x08, 0x08, 0x14, 0x26, 0x2A},
        {0, 0, 0, 0, 0, 0, 0, 0},
    },
    /* 8: LASER ZAP — sine wobble pitch modulation (QDXM_SINE) retro synth drums */
    {
        {
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 1) | (QDXM_SINE << 5), {12, 86, 70,  6, 30}, {18, 114, 86, 16, 68}},
            {QDX_MODE(QDXW_FM,    QDXF_BP, 0) | (QDXM_SINE << 5), {46, 58, 52, 68, 82}, {56,  86, 66, 90,104}},
            {QDX_MODE(QDXW_SINE,  QDXF_BP, 0), {58, 36, 46,114, 78}, {64,  60, 58,122, 94}},
            {QDX_MODE(QDXW_METAL, QDXF_HP, 0), {102,12, 18, 94,114}, {112, 24, 28,110,122}},
            {QDX_MODE(QDXW_METAL, QDXF_HP, 0), {100,12, 60, 94,110}, {110, 24, 76,110,118}},
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 1) | (QDXM_SINE << 5), {38, 76, 64, 10, 40}, {48, 102, 78, 22, 70}},
            {QDX_MODE(QDXW_FM,    QDXF_HP, 1) | (QDXM_SINE << 5), {72, 46, 20, 20, 62}, {84,  74, 32, 36, 86}},
            {QDX_MODE(QDXW_BELL,  QDXF_BP, 0) | (QDXM_SINE << 5), {68, 34, 48, 22, 68}, {78,  60, 64, 38, 92}},
        },
        {0, 4, 0, 8, 8, 2, 4, 8},
        {0, 0, QDXM(QDXX_CLAP, 4), 0, 0, 0, 0, 0},
    },
    /* 9: DUB TECH — deep resonant sub kicks, dusty snares, long metallic hats */
    {
        {
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 1) | (QDXM_LONG << 5), { 7, 56, 88,  4, 22}, {11, 78, 104, 10, 54}},
            {QDX_MODE(QDXW_FM,    QDXF_LP, 0), {38, 28, 56, 76, 62}, {44,  44, 70, 94, 80}},
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 0), {50, 44, 52,108, 60}, {56,  66, 66,118, 78}},
            {QDX_MODE(QDXW_METAL, QDXF_BP, 0), {96,  0, 24, 92, 92}, {104,  0, 34,104,108}},
            {QDX_MODE(QDXW_METAL, QDXF_BP, 0), {94,  0, 68, 92, 88}, {102,  0, 84,104,104}},
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 1), {24, 38, 74,  8, 26}, {32,  56, 86, 18, 46}},
            {QDX_MODE(QDXW_BELL,  QDXF_BP, 1), {60, 12, 22, 22, 52}, {68,  26, 32, 34, 68}},
            {QDX_MODE(QDXW_METAL, QDXF_BP, 1), {62,  0, 54, 30, 56}, {68,   0, 68, 42, 74}},
        },
        {0, 4, 0, 6, 6, 0, 2, 8},
        {0, QDXM(QDXX_SNARE, 3), QDXM(QDXX_CLAP, 3), 0, 0, 0, 0, 0},
    },
    /* 10: LOFI CRUNCH — dusty reduced-brightness boom-bap synth kit */
    {
        {
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 1) | QDX_DRIVE, { 9, 64, 70, 14, 44}, {13, 84, 86, 26, 76}},
            {QDX_MODE(QDXW_FM,    QDXF_LP, 0) | QDX_DRIVE, {38, 26, 50, 84, 58}, {44, 42, 64,100, 76}},
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 0), {48, 38, 46,112, 56}, {54,  58, 58,120, 74}},
            {QDX_MODE(QDXW_METAL, QDXF_BP, 0), {92,  0, 18, 96, 82}, {98,   0, 26,108, 98}},
            {QDX_MODE(QDXW_METAL, QDXF_BP, 0), {90,  0, 54, 96, 78}, {96,   0, 68,108, 94}},
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 1), {26, 34, 60, 14, 34}, {34,  50, 72, 24, 56}},
            {QDX_MODE(QDXW_BELL,  QDXF_LP, 1), {58, 10, 16, 26, 48}, {66,  22, 24, 40, 66}},
            {QDX_MODE(QDXW_METAL, QDXF_LP, 1), {58,  0, 42, 34, 46}, {64,   0, 56, 46, 64}},
        },
        {0x20, 0x34, 0x20, 0x16, 0x16, 0x12, 0x22, 0x28},
        {0, QDXM(QDXX_SNARE, 7), QDXM(QDXX_CLAP, 5), 0, 0, 0, 0, 0},
    },
    /* 11: AMBIENT PRC — soft wooden/glass resonant synthetic percussion */
    {
        {
            {QDX_MODE(QDXW_SINE,  QDXF_LP, 1), {12, 42, 80,  4, 16}, {18,  64, 96, 12, 42}},
            {QDX_MODE(QDXW_BELL,  QDXF_BP, 0), {48, 18, 62, 44, 62}, {56,  34, 78, 68, 82}},
            {QDX_MODE(QDXW_FM,    QDXF_BP, 0), {60, 12, 58, 62, 68}, {68,  26, 74, 84, 88}},
            {QDX_MODE(QDXW_BELL,  QDXF_HP, 0), {94,  0, 32, 60, 96}, {104,  0, 48, 80,112}},
            {QDX_MODE(QDXW_BELL,  QDXF_HP, 0), {92,  0, 76, 64, 92}, {102,  0, 94, 82,108}},
            {QDX_MODE(QDXW_FM,    QDXF_LP, 1), {36, 28, 76,  6, 36}, {44,  48, 92, 16, 62}},
            {QDX_MODE(QDXW_BELL,  QDXF_BP, 0), {72,  8, 38, 14, 58}, {80,  20, 54, 28, 78}},
            {QDX_MODE(QDXW_BELL,  QDXF_BP, 0), {66,  4, 74, 10, 64}, {74,  14, 92, 24, 86}},
        },
        {0, 4, 2, 6, 6, 2, 6, 10},
        {0, 0, 0, 0, 0, 0, 0, 0},
    },
};
#define QDX_NKITS ((uint32_t)(sizeof(QDX_KITS) / sizeof(QDX_KITS[0])))

static inline const qdx_kit_t *qdx_kit_of(const track_t *t)
{
    return &QDX_KITS[(uint32_t)t->preset % QDX_NKITS];
}

static qdx_slot_t *qdx_lane_of(track_t *t, const voice_t *v)
{
    qdx_part_t *K = qdx_part(t);
    uint32_t i = (uint32_t)(v - t->v);
    qdx_slot_t *L;
    if (i >= NVOICE)
        return 0;
    L = &K->lane[(uint32_t)v->s[0] & (DV_NLANE - 1u)];
    return L->owner == i + 1u ? L : 0;
}

static voice_t *drumx_reuse(track_t *t, uint32_t note)
{
    qdx_part_t *K = qdx_part(t);
    uint32_t lane = drum_lane(note), owner = K->lane[lane].owner;
    voice_t *v;
    if (!owner || owner > NVOICE)
        return 0;
    v = &t->v[owner - 1u];
    return v->active && (uint32_t)v->s[0] == lane ? v : 0;
}

static void qdx_note_on(track_t *t, voice_t *v)
{
    qdx_part_t *K = qdx_part(t);
    uint32_t i = (uint32_t)(v - t->v), lane;
    qdx_slot_t *L;
    if (i >= NVOICE)
        return;
    lane = drum_lane(v->note);
    L = &K->lane[(uint32_t)v->s[0] & (DV_NLANE - 1u)];
    if (L->owner == i + 1u)
        L->owner = 0;
    L = &K->lane[lane];
    {
        uint32_t gn = v->note >= 35u && v->note <= 81u ? v->note : 36u + (v->note + 120u - 36u) % 12u;
        L->st = (int8_t)clamp(DRUM_GM[gn - 35u][1], -60, 60);
    }
    L->owner = (uint8_t)(i + 1u);
    v->s[0] = (int32_t)lane;
    v->env_out = v->vel * 258;
    v->env = 1 << 24;
    if (lane == DV_KICK)
        ul_duck_hit();
    if (L->x.live) {
        uint32_t ti = (uint32_t)(t - trk) % NPART;
        sk_dv_dc[ti][lane] = sk_dv_last[ti][lane];
    }
    qdx_trigger(&L->x);
    fm_adaa2_init(&L->adaa_out);
    dsp_hiir_2x_init(&L->hiir_up);
    dsp_hiir_2x_init(&L->hiir_dn);
    {
        uint32_t ti_c = (uint32_t)(t - trk) % NPART;
        uint8_t cg = ul_ext.sk[ti_c].dlane_choke[lane];
        if (cg > 0u) {
            for (uint32_t ol = 0u; ol < DV_NLANE; ol++) {
                if (ol == lane) continue;
                if (ul_ext.sk[ti_c].dlane_choke[ol] == cg)
                    qdx_choke(&K->lane[ol].x);
            }
        } else if (lane == DV_HATC) {
            qdx_choke(&K->lane[DV_HATO].x);
        }
    }
}

static int32_t qdx_amp(track_t *t, voice_t *v, int32_t adsr)
{
    const qdx_slot_t *L = qdx_lane_of(t, v);
    if (!v->active)
        return 0;
    if (v->stage == 4u)
        return adsr;
    if (!L || (!L->x.live && !L->x.trig)) {
        v->active = v->gate = 0;
        v->stage = 0;
        v->env = 0;
        return 0;
    }
    v->env = 1 << 24;
    return 32767;
}

static void qdx_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    const qdx_kit_t *kit = qdx_kit_of(t);
    qdx_slot_t *L = qdx_lane_of(t, v);
    uint32_t ln = (uint32_t)v->s[0] & (DV_NLANE - 1u), i;
    int32_t y[CTL], lv = clamp(p[P_LN0 + ln], 0, 127), drv = p[P_E7];
    int32_t lfo = mulq15(t->lfo_val, t->lfo_fade);
    int32_t lfo_pit = (lfo * p[P_LD_PIT] * 3) >> 15;
    int32_t lfo_shp = (lfo * p[P_LD_SHP]) >> 15;
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    int32_t lpan = ul_ext.sk[ti].dlane_pan[ln];
    int32_t ldec = ul_ext.sk[ti].dlane_decay[ln];
    int32_t mo = p[P_E0] + lfo_shp, tu = L ? (L->st * 16 + (p[P_E1] - 64) * 3 + ul_ext.sk[ti].dlane_tune[ln] * 16 + lfo_pit) : 0;
    vmod_t ml;
    if (!L || ((drum_mute[ti] >> ln) & 1u))
        return;
    if (n > CTL)
        n = CTL;
    if (ln == DV_BELL)
        lv = lv * 100 / 127;
    if (lv < 127) {
        int32_t gl = lv * lv * 2 + ((lv * lv) >> 6);
        ml = *m;
        ml.amp0 = ((m->amp0 >> 4) * gl) >> 11;
        ml.amp1 = ((m->amp1 >> 4) * gl) >> 11;
        m = &ml;
    }
    if ((kit->mdl[ln] & 3u) != QDXX_CLASSIC)
        qdx_run_sn(&kit->lane[ln], &L->x, mo, tu, clamp(p[P_E3] - 64 + ldec, -64, 63), p[P_E2] - 64, p[P_E4] - 64, kit->mdl[ln], y, n);
    else
        qdx_run(&kit->lane[ln], &L->x, mo, tu, clamp(p[P_E3] - 64 + ldec, -64, 63), p[P_E2] - 64, p[P_E4] - 64, p[P_E6], p[P_E5],
                kit->lay[ln], y, n);
    {
        int32_t dc = sk_dv_dc[ti][ln];
        float g = 0.0f, mk = 1.0f;
        if (lpan) sk_dpan_on[ti] = 1u;
        if (drv > 0) {
            g = (1.0f + 3.0f * (float)drv / 127.0f) * (1.0f / (1.5f * 32768.0f));
            mk = 19661.0f / fm_sc_f(19661.0f * g);
        }
        for (i = 0; i < n; i++) {
            int32_t s = y[i];
            if (drv > 0) {
                float u0, u1, y0, y1;
                dsp_hiir_2x_up(&L->hiir_up, (float)clamp(s, -131071, 131071) * g, &u0, &u1);
                y0 = fm_tanh_adaa2(u0, &L->adaa_out);
                y1 = fm_tanh_adaa2(u1, &L->adaa_out);
                s = (int32_t)(dsp_hiir_2x_down(&L->hiir_dn, y0, y1) * mk);
            }
            if (dc) { s += dc; dc -= dc >> 5; }
            int32_t vo = voice_amp(soft_knee(s + (s >> 2), 24000), m, i) * 2;
            out[i] += vo;
            if (lpan) sk_dpan_side[ti][i] += (vo * lpan) / 64;
            sk_dv_last[ti][ln] = s;
        }
        sk_dv_dc[ti][ln] = (dc > 8 || dc < -8) ? dc : 0;
    }
}

static const preset_t QDX_PRESETS[] = {
    /* name, {MRPH, TUNE, TONE, DECY, NOIS, FM, FOLD, DRV}, {A D S R}, fenv, mono */
    {"QUANTUM X",  {  0, 64, 64, 64, 64,  0,  0,  8}, {0, 100, 127, 100}, 0, 0, FX( 4,  0,  0, 18), PAT(12)},
    {"TRAP GW-1",  { 16, 62, 68, 66, 66,  8,  6, 22}, {0, 100, 127, 100}, 0, 0, FX( 6,  0,  8, 16), PAT(12)},
    {"MICROTONIC", { 32, 64, 72, 60, 64, 18, 16, 18}, {0, 100, 127, 100}, 0, 0, FX( 8,  0, 10, 20), PAT(12)},
    {"808 MORPH",  { 20, 60, 60, 74, 60,  4,  0, 14}, {0, 100, 127, 100}, 0, 0, FX( 4,  0,  4, 16), PAT(12)},
    {"909 MORPH",  { 24, 64, 70, 64, 66, 16, 10, 24}, {0, 100, 127, 100}, 0, 0, FX( 8,  0,  8, 18), PAT(12)},
    {"INDUSTRIAL", { 64, 58, 76, 68, 68, 36, 44, 42}, {0, 100, 127, 100}, 0, 0, FX(22,  8, 24, 28), PAT(12)},
    {"GLITCH X",   { 72, 68, 74, 58, 70, 30, 36, 26}, {0, 100, 127, 100}, 0, 0, FX(14, 12, 28, 26), PAT(12)},
    {"FM PERC X",  { 48, 64, 72, 66, 60, 28, 20, 16}, {0, 100, 127, 100}, 0, 0, FX( 6,  8, 22, 30), PAT(12)},
    {"LASER ZAP",  { 56, 66, 70, 64, 64, 22, 18, 20}, {0, 100, 127, 100}, 0, 0, FX(10, 10, 26, 28), PAT(12)},
    {"DUB TECH X", { 36, 56, 56, 76, 62,  8,  6, 16}, {0, 100, 127, 100}, 0, 0, FX( 6,  6, 30, 32), PAT(12)},
    {"LOFI X",     { 40, 58, 54, 62, 68, 12, 14, 30}, {0, 100, 127, 100}, 0, 0, FX(16,  4, 12, 20), PAT(12)},
    {"AMBIENT X",  { 44, 64, 62, 78, 56, 10,  4,  6}, {0, 100, 127, 100}, 0, 0, FX( 0, 18, 34, 46), PAT(12)},
    {"BOOMBAP X",  { 18, 56, 58, 70, 66,  6,  8, 24}, {0, 100, 127, 100}, 0, 0, FX(10,  4, 10, 20), PAT(12)},
    {"BREAKBEAT X",{ 28, 66, 74, 56, 72, 14, 12, 20}, {0, 100, 127, 100}, 0, 0, FX( 8,  6, 16, 22), PAT(12)},
    {"ELECTRO X",  { 52, 68, 76, 62, 64, 24, 22, 18}, {0, 100, 127, 100}, 0, 0, FX(10,  8, 18, 24), PAT(12)},
    {"GABBER X",   { 68, 54, 80, 66, 70, 32, 48, 52}, {0, 100, 127, 100}, 0, 0, FX(26,  0, 14, 20), PAT(12)},
    {"IDM MORPH X",{ 60, 70, 72, 54, 68, 34, 28, 22}, {0, 100, 127, 100}, 0, 0, FX(12, 14, 28, 30), PAT(12)},
    {"TECHNO PUNCH",{22, 60, 68, 64, 66, 18, 16, 28}, {0, 100, 127, 100}, 0, 0, FX(14,  0, 12, 18), PAT(12)},
    {"HEAVY ROCK X",{30, 58, 70, 72, 72, 14, 20, 32}, {0, 100, 127, 100}, 0, 0, FX(12,  0, 10, 26), PAT(12)},
    {"IND ROCK X",  {46, 56, 76, 62, 78, 26, 34, 42}, {0, 100, 127, 100}, 0, 0, FX(18,  8, 14, 22), PAT(12)},
    {"PROG DRUM X", {54, 66, 72, 68, 64, 22, 16, 22}, {0, 100, 127, 100}, 0, 0, FX( 8, 10, 18, 28), PAT(12)},
    /* v5.33 Hip-Hop / Drill / Dilla Kits (+2) */
    {"NY DRILL SLIDE KIT", {18, 58, 72, 64, 74, 12, 14, 26}, {0, 100, 127, 100}, 0, 0, FX(10, 0,  6, 14), PAT(12)},
    {"J-DILLA DUSTY KIT",  {20, 54, 52, 66, 62,  4,  8, 22}, {0, 100, 127, 100}, 0, 0, FX(12, 6, 10, 22), PAT(12)},
    /* v5.34 Nu Metal Kit (+1 -> 24) */
    {"NU METAL GROOVE X",  {32, 68, 80, 60, 78, 16, 22, 34}, {0, 100, 127, 100}, 0, 0, FX(14, 0,  6, 20), PAT(12)},
};

static const engine_t ENG_DRUMX = {
    .name = "DRUM-X",
    .mem = sizeof(qdx_part_t),
    .page_title = {"KIT", "KIT 2"},
    .edit = {
        {"MRPH", F_PCT, 0, 127,  0, 0, 0},
        {"TUNE", F_PCT, 0, 127, 64, 0, 0},
        {"TONE", F_PCT, 0, 127, 64, 0, 0},
        {"DECY", F_PCT, 0, 127, 64, 0, 0},
        {"NOIS", F_PCT, 0, 127, 64, 0, 0},
        {"FM",   F_PCT, 0, 127,  0, 0, 0},
        {"FOLD", F_PCT, 0, 127,  0, 0, 0},
        {"DRV",  F_PCT, 0, 127,  0, 0, 0},
    },
    .presets = QDX_PRESETS,
    .npresets = NELEM(QDX_PRESETS),
    .note_on = qdx_note_on,
    .render = qdx_render,
    .amp = qdx_amp,
    .knob = {P_E0, P_E1, P_E2, P_E3},
    .poly = DV_NLANE,
    .oneshot = 1,
    .keys = drum_keys,
};
