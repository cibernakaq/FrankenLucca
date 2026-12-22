/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Engine #52 VOX PRO v2 (T2-A):
 *   Realistic Singing + Polyphonic AUTO-SATB Choir Formant & FOF Vocal Tract Synthesizer
 *   - 11 Vocal Tracts (SOPRAN..SPECTR) + 5 Physiological Vocal Registers
 *     (CHEST, MIXED, HEAD, FALSETTO, FRY / GUTTURAL)
 *   - 7 Consonant Onset Articulations (VOT + Burst/Frication + F2/F3 Locus Glide)
 *   - 7 Diphthong Vowel Morphs + Expressive Onset & Release Melismas
 *   - Polyphonic AUTO-SATB / SATB+OCT Choral Stage Assignment + Physiological Humanize
 *   - End-to-End Float32 Render (voxpro_render_f32 for ENG_RENDER_F32) +
 *     Fixed-Point Fallback (vxp_render) for __PI32V2__
 *   - 74 Curated Presets (0..41 preserved + 32 new Opera, Register, Genre, SATB & Expressive) */
#ifndef UNLEASHED_ENG_VOXPRO_C
#define UNLEASHED_ENG_VOXPRO_C

#include "ul_voxpro_state.h"
#include "../ul_dsp_compat.h"

#if !defined(__PI32V2__)
#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../../fl_simd.h"
#define VXP_POLY 16u
#else
#define VXP_POLY 12u
#endif

enum {
    VXT_SOPR = 0, VXT_ALTO, VXT_TENR, VXT_BASS, VXT_CHLD, VXT_ROBT, VXT_CYBG,
    VXT_BARITN, VXT_CONTRL, VXT_MONSTR, VXT_SPECTR,
    VXT_N
};
static const char *const N_VXP_TRACT[VXT_N] = {
    "SOPRAN", "ALTO", "TENOR", "BASS", "CHILD", "ROBOT", "CYBRG",
    "BARITN", "CONTRL", "MONSTR", "SPECTR"
};

/* 8 cardinal/color vowel targets: F1..F5 center freqs (Hz) */
static const uint16_t VXP_F[8][5] = {
    { 730, 1090, 2440, 3400, 4400 }, /* 0 AA (Father) */
    { 660, 1720, 2410, 3500, 4500 }, /* 1 AE (Cat)    */
    { 530, 1840, 2480, 3500, 4450 }, /* 2 EH (Bed)    */
    { 270, 2290, 3010, 3700, 4600 }, /* 3 IY (See)    */
    { 570,  840, 2410, 3300, 4200 }, /* 4 OH (More)   */
    { 300,  870, 2240, 3200, 4150 }, /* 5 OO (Moon)   */
    { 640, 1190, 2390, 3400, 4350 }, /* 6 AH (Cup)    */
    { 440, 1020, 2240, 3350, 4250 }, /* 7 ER (Bird)   */
};

/* Per-tract formant frequency scaling Q8 (256 = 1.0x), bandwidth scaling Q8, and open quotient Q16 */
static const uint16_t VXP_TRACT_SCL[VXT_N] = {
    300u, 274u, 248u, 218u, 336u, 256u, 358u,
    232u, 260u, 172u, 316u
};
static const uint16_t VXP_TRACT_BW[VXT_N]  = {
    244u, 256u, 260u, 268u, 236u, 144u, 132u,
    264u, 262u, 304u, 118u
};
static const uint16_t VXP_TRACT_OQ[VXT_N]  = {
    38000u, 35400u, 31500u, 27600u, 40600u, 24000u, 21000u,
    29400u, 33800u, 23600u, 43600u
};
static const uint16_t VXP_BASE_BW[5] = { 68u, 96u, 138u, 200u, 280u };

static inline uint32_t vxp_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x71D34B9Au;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

/* ============================================================================
 * Presets: Indices 0..41 preserved + 32 VOX PRO v2 Presets (42..73) = 74 Total
 * ============================================================================ */

static const preset_t VOXPRO_PRESETS[] = {
    /* TRACT, VOWEL, GLIDE, NASAL, FSHFT, CONS, GROWL, CHOIR | {A D S R}, fenv, mono, FX */
    {"INIT",      {VXT_ALTO,   0,  8, 12, 64, 12,  0, 24}, {12, 82, 114, 48}, 18, 0, FX(0,  0,  0,  0), PAT(5)},
    {"SOPRANO ARIA", {VXT_SOPR,  10, 32,  8, 72, 12,  0, 54}, {24, 88, 120, 62}, 22, 0, FX(0, 22, 24, 62), PAT(5)},
    {"CATHEDRAL CHOIR",  {VXT_ALTO,  82, 20, 20, 60, 14,  4, 108},{44, 96, 122, 78}, 16, 0, FX(0, 38, 30, 82), PAT(5)},
    {"GREGORIAN BASS", {VXT_BASS,  76, 12, 26, 50, 16, 22, 72}, {36, 94, 118, 68}, 14, 0, FX(0, 18, 22, 72), PAT(5)},
    {"BOY CHOIR", {VXT_CHLD,  36, 24, 10, 78, 14,  0, 92}, {20, 86, 118, 58}, 20, 0, FX(0, 28, 20, 68), PAT(5)},
    {"ALTO SOUL", {VXT_ALTO,   6, 48, 18, 62, 20,  8, 44}, {16, 80, 112, 46}, 24, 0, FX(0, 16, 18, 44), PAT(4)},
    {"TUVAN THROAT", {VXT_BASS, 122, 24, 68, 56, 24, 108, 16},{22, 88, 122, 48}, 18, 1, FX(6, 12, 26, 56), PAT(5)},
    {"MONGOLIAN OVERTONE", {VXT_TENR,  54, 18, 96, 82, 16, 28, 14}, {26, 90, 120, 52}, 20, 1, FX(4, 14, 28, 60), PAT(4)},
    {"ROBOT KRAFTWERK", {VXT_ROBT,  36,  0, 32, 66, 24, 32,  6}, { 0, 74, 116, 24}, 26, 0, FX(4, 18, 24, 36), PAT(13)},
    {"CYBORG LEAD", {VXT_CYBG,  54, 64, 44, 84, 34, 52, 24}, { 4, 78, 114, 32}, 32, 1, FX(8, 20, 28, 42), PAT(4)},
    {"TALKBOX 2", {VXT_TENR,  14, 114, 20, 72, 46, 44, 10},{ 6, 72, 108, 30}, 36, 1, FX(14, 12, 16, 28), PAT(1)},
    {"VOWEL BASS", {VXT_BASS,  88, 92, 34, 46, 18, 72, 14}, { 0, 68,  98, 26}, 34, 1, FX(14,  8, 10, 20), PAT(1)},
    {"WHISPER GHOST", {VXT_SOPR,  74, 36, 12, 74, 118, 0, 72}, {44, 96, 112, 82}, 16, 0, FX(0, 28, 38, 76), PAT(5)},
    {"DIPHTHONG YA", {VXT_ALTO,   2, 118, 18, 68, 38, 4, 44}, { 8, 82, 116, 44}, 28, 0, FX(0, 20, 24, 48), PAT(3)},
    {"PLOSIVE PLUCK",  {VXT_TENR,  18, 86, 22, 66, 86, 10, 24}, { 0, 74,  88, 34}, 26, 0, FX(0, 14, 26, 36), PAT(6)},
    {"AMEN PAD",  {VXT_SOPR,  92, 44, 16, 64, 14,  0, 110},{50, 98, 124, 84}, 14, 0, FX(0, 38, 32, 80), PAT(5)},
    {"GOSPEL CHOIR", {VXT_ALTO,   2, 36, 24, 68, 18,  8, 98}, {18, 88, 120, 54}, 20, 0, FX(0, 34, 22, 60), PAT(5)},
    {"BULGARIAN TRIO", {VXT_SOPR,  34, 20, 82, 82, 26, 12, 52}, {10, 84, 122, 42}, 22, 0, FX(0, 18, 20, 52), PAT(4)},
    {"DARK MONK", {VXT_BASS,  96, 16, 46, 44, 16, 84, 84}, {46, 96, 120, 76}, 12, 0, FX(6, 24, 26, 72), PAT(5)},
    {"ANGEL HALO", {VXT_CHLD,  54, 32,  8, 86, 16,  0, 116},{40, 94, 122, 80}, 16, 0, FX(0, 36, 36, 80), PAT(5)},
    {"ALIEN OPERA", {VXT_CYBG,  72, 92, 56, 94, 24, 32, 76}, {24, 86, 112, 64}, 28, 0, FX(0, 30, 40, 68), PAT(5)},
    {"BRASS VOX",  {VXT_TENR,  18, 28, 42, 60, 32, 44, 48}, {10, 78, 108, 40}, 30, 0, FX(10, 22, 18, 44), PAT(6)},
    {"VOCODROID", {VXT_ROBT,  74, 42, 58, 72, 64, 48, 22}, { 2, 70, 116, 28}, 24, 0, FX(6, 20, 26, 42), PAT(13)},
    {"SOLO TENOR", {VXT_TENR,   6, 40, 18, 64, 18,  6, 42}, {18, 84, 118, 46}, 20, 1, FX(0, 16, 20, 50), PAT(4)},
    {"VOX PRO DUO", {VXT_SOPR,  38, 34, 18, 72, 16,  6, 88}, {28, 90, 120, 64}, 22, 0, FX(0, 32, 28, 68), PAT(5)},
    {"VOX FORMANT PAD", {VXT_ALTO,  14, 78, 24, 66, 22, 14, 96}, {32, 92, 122, 70}, 20, 0, FX(0, 30, 34, 72), PAT(5)},
    {"BARITONE WAIL", {VXT_BARITN, 8, 34, 20, 62, 18, 10, 48}, {18, 86, 118, 48}, 20, 1, FX(0, 18, 22, 54), PAT(4)},
    {"BARITONE ARIA",  {VXT_BARITN,68, 44, 16, 66, 16, 14, 72}, {22, 90, 120, 58}, 22, 0, FX(0, 26, 26, 66), PAT(5)},
    {"CONTRALTO OOH", {VXT_CONTRL,74, 30, 16, 62, 16,  6, 56}, {24, 88, 120, 56}, 20, 0, FX(0, 24, 24, 62), PAT(5)},
    {"CONTRALTO CHOIR", {VXT_CONTRL,14, 38, 22, 60, 18,  8,104}, {36, 94, 122, 72}, 18, 0, FX(0, 36, 28, 74), PAT(5)},
    {"BASSO PROFUNDO", {VXT_BASS,  72, 18, 28, 48, 16, 26, 64}, {26, 92, 120, 60}, 16, 0, FX(0, 20, 24, 68), PAT(8)},
    {"SOPRANO COLORATURA", {VXT_SOPR,  38, 52, 10, 76, 14,  0, 68}, {16, 86, 118, 54}, 24, 1, FX(0, 24, 28, 66), PAT(4)},
    {"GREGORIAN CHANT",{VXT_BARITN,78, 16, 24, 52, 14, 18, 96}, {44, 96, 122, 78}, 14, 0, FX(0, 32, 30, 86), PAT(5)},
    {"SPECTRAL CHOIR",  {VXT_SPECTR,86, 46, 14, 72, 56,  0, 88}, {42, 94, 118, 82}, 18, 0, FX(0, 34, 42, 84), PAT(5)},
    {"PHANTOM CHOIR", {VXT_SPECTR,48, 60, 18, 68, 92,  0,112}, {52, 98, 116, 88}, 16, 0, FX(0, 40, 48, 90), PAT(5)},
    {"GORILLA",   {VXT_MONSTR,108,28, 42, 54, 42, 96, 22}, { 6, 82, 112, 38}, 24, 1, FX(6, 10, 18, 44), PAT(8)},
    {"ALIEN XENOMORPH", {VXT_MONSTR,52,108, 68, 96, 54, 68, 76}, {18, 86, 114, 62}, 30, 0, FX(4, 30, 44, 72), PAT(3)},
    {"CHOIR AAH", {VXT_ALTO,   0, 14, 12, 64, 18,  0, 74}, {44, 90, 118, 86}, 16, 0, FX(0, 56, 16, 78), PAT(5)},
    {"CHOIR OOH", {VXT_ALTO, 118, 16, 10, 60, 16,  0, 72}, {44, 90, 118, 88}, 14, 0, FX(0, 54, 16, 78), PAT(5)},
    {"VOX HUMANA", {VXT_TENR,  22, 24, 14, 66, 14,  6, 82}, {24, 90, 118, 64}, 18, 0, FX(0, 68, 20, 68), PAT(5)},
    {"WOW BASS",  {VXT_BASS, 108, 74, 24, 48, 12, 68,  8}, { 0, 74,  82, 28}, 32, 1, FX(10, 0, 10, 14), PAT(8)},
    {"TALKBOX",   {VXT_TENR,  96, 76, 20, 70, 32, 42, 12}, { 2, 72, 112, 36}, 34, 1, FX(14,12, 28, 30), PAT(1)},

    /* ---- VOX PRO v2 (+32 Presets: 42..73) ---- */
    /* Classical Opera (42..46) */
    {"OPERA SOPRANO",  {VXT_SOPR,   8, 18,  6, 70, 14,  0, 48}, {18, 88, 120, 58}, 20, 0, FX(0, 14, 22, 64), PAT(4)},
    {"OPERA TENOR",  {VXT_TENR,   4, 20,  8, 66, 16,  4, 42}, {16, 86, 120, 54}, 22, 0, FX(0, 12, 20, 60), PAT(4)},
    {"OPERA BARITONE",  {VXT_BARITN,72, 16, 12, 62, 16,  8, 38}, {20, 88, 120, 56}, 18, 0, FX(0, 12, 18, 58), PAT(4)},
    {"OPERA BASS",  {VXT_BASS,  76, 14, 16, 54, 14, 14, 34}, {22, 90, 120, 60}, 16, 0, FX(0, 10, 16, 62), PAT(8)},
    {"BEL CANTO",  {VXT_SOPR,  34, 26,  6, 68, 12,  0, 52}, {16, 86, 122, 56}, 20, 0, FX(0, 16, 24, 66), PAT(4)},

    /* Registers (47..53) */
    {"CHEST BELT", {VXT_ALTO,   2, 14, 10, 64, 18, 12, 28}, { 6, 80, 118, 40}, 24, 0, FX(2, 10, 16, 42), PAT(3)},
    {"MIXED POP",  {VXT_TENR,  18, 22, 14, 66, 16,  4, 32}, { 8, 82, 116, 42}, 22, 0, FX(0, 14, 18, 44), PAT(4)},
    {"HEAD PURE",  {VXT_SOPR,  78, 18,  8, 68, 10,  0, 44}, {18, 88, 120, 54}, 16, 0, FX(0, 18, 22, 60), PAT(5)},
    {"FALSETTO AIR", {VXT_SOPR,  86, 20, 10, 72, 42,  0, 38}, {22, 90, 116, 60}, 14, 0, FX(0, 22, 28, 68), PAT(5)},
    {"VOCAL FRY",  {VXT_BARITN,12, 18, 18, 58, 20, 88, 18}, {10, 84, 114, 42}, 22, 1, FX(4,  8, 16, 40), PAT(8)},
    {"ROCK GRIT",  {VXT_TENR,  20, 24, 16, 66, 24, 94, 22}, { 4, 78, 118, 36}, 28, 1, FX(8, 10, 18, 38), PAT(4)},
    {"METAL GUTTURAL",  {VXT_MONSTR,96, 18, 34, 48, 32,116, 20}, { 4, 80, 114, 38}, 26, 1, FX(10, 8, 14, 36), PAT(8)},

    /* Genres (54..60) */
    {"RNB MELISMA",  {VXT_ALTO,  12, 48, 16, 64, 18,  4, 46}, {10, 82, 114, 44}, 24, 1, FX(0, 18, 22, 48), PAT(4)},
    {"SOUL DIVA",  {VXT_CONTRL, 4, 36, 14, 66, 20, 10, 52}, {10, 84, 118, 48}, 24, 0, FX(0, 20, 22, 54), PAT(4)},
    {"GOSPEL SATB",{VXT_ALTO,   6, 30, 18, 66, 18,  6, 94}, {16, 88, 120, 56}, 20, 0, FX(0, 32, 22, 62), PAT(5)},
    {"FOLK BULGARIAN",  {VXT_SOPR,  32, 18, 74, 80, 22,  8, 56}, { 8, 84, 120, 44}, 22, 0, FX(0, 16, 20, 54), PAT(4)},
    {"JAZZ SCAT",  {VXT_TENR,  28, 62, 22, 66, 64,  6, 24}, { 2, 74,  96, 32}, 28, 0, FX(0, 12, 16, 38), PAT(6)},
    {"BLUEGRASS",   {VXT_TENR,  22, 26, 62, 74, 22,  8, 38}, { 8, 80, 114, 40}, 22, 0, FX(0, 14, 16, 42), PAT(3)},
    {"POP WHISPER",  {VXT_ALTO,  70, 28, 12, 70,114,  0, 58}, {24, 88, 112, 60}, 16, 0, FX(0, 26, 30, 68), PAT(5)},

    /* Polyphonic Choirs (61..68) */
    {"SATB CATHEDRAL",  {VXT_ALTO,  74, 18, 14, 62, 14,  0,104}, {40, 94, 122, 76}, 16, 0, FX(0, 36, 28, 82), PAT(5)},
    {"SATB MADRIGAL",  {VXT_ALTO,   8, 16, 16, 64, 16,  0, 78}, {24, 88, 120, 60}, 18, 0, FX(0, 24, 18, 64), PAT(5)},
    {"CHAMBER CHOIR",  {VXT_CONTRL,78, 16, 12, 62, 14,  0, 72}, {26, 90, 120, 62}, 16, 0, FX(0, 22, 18, 62), PAT(5)},
    {"NORDIC CHOIR",  {VXT_SOPR,  92, 24, 10, 70, 26,  0, 96}, {46, 96, 122, 82}, 14, 0, FX(0, 34, 34, 80), PAT(5)},
    {"GREGORIAN",  {VXT_BARITN,82, 14, 20, 54, 14, 12, 88}, {42, 94, 122, 76}, 14, 0, FX(0, 24, 26, 80), PAT(5)},
    {"CINEMA ETHEREAL",  {VXT_SOPR,  86, 38, 10, 72, 34,  0,114}, {52, 98, 124, 86}, 16, 0, FX(0, 42, 40, 86), PAT(5)},
    {"BOYS SATB",  {VXT_CHLD,  38, 20, 10, 76, 14,  0, 92}, {22, 88, 120, 62}, 18, 0, FX(0, 28, 22, 68), PAT(5)},
    {"DOO WOP",    {VXT_TENR,  80, 28, 18, 62, 24,  4, 68}, {12, 82, 114, 44}, 22, 0, FX(0, 20, 16, 48), PAT(6)},

    /* Articulated / Expressive (69..73) */
    {"CONSONANT MA",  {VXT_ALTO,   0, 22, 32, 64, 72,  0, 38}, {10, 82, 116, 46}, 22, 0, FX(0, 16, 18, 48), PAT(3)},
    {"DIPHTHONG A-I",   {VXT_ALTO,   4, 58, 14, 66, 20,  0, 42}, {12, 84, 118, 48}, 22, 0, FX(0, 18, 22, 52), PAT(4)},
    {"SCOOP LYRIC",  {VXT_TENR,  16, 30, 14, 64, 18,  4, 48}, {14, 84, 118, 50}, 20, 1, FX(0, 18, 24, 54), PAT(4)},
    {"LEGATO OOH",  {VXT_CONTRL,92, 24, 10, 62, 12,  0, 56}, {22, 88, 120, 58}, 16, 1, FX(0, 24, 24, 60), PAT(4)},
    {"CHORAL STRINGS",  {VXT_ALTO,  12, 22, 14, 64, 16,  0,108}, {32, 92, 122, 72}, 18, 0, FX(0, 38, 28, 76), PAT(5)},
    /* v5.25 VOX PRO v3: 8 Differentiated Multitonal, Diphonic & Throat-Singing Presets (74..81) */
    {"TUVAN KHOOMEI",   {VXT_BARITN,56, 20,104, 88, 16, 82, 26}, {26, 94, 122, 58}, 18, 1, FX(4, 14, 24, 56), PAT(5)},
    {"SYGYT WHISTLE",   {VXT_TENR,  38, 16,122,114, 10, 30, 18}, {20, 92, 122, 54}, 16, 1, FX(0, 12, 28, 62), PAT(4)},
    {"KARGYRAA SUB",    {VXT_BASS,  96, 14, 88, 36, 20,124, 22}, {28, 96, 122, 62}, 14, 1, FX(6, 10, 22, 54), PAT(8)},
    {"SARDINIAN TENORE",{VXT_BARITN,64, 26, 78, 52, 24, 62, 92}, {18, 90, 120, 56}, 20, 0, FX(2, 26, 24, 68), PAT(5)},
    {"BULGARIAN DIAPHO",{VXT_SOPR,  28, 22, 86, 84, 14, 48, 86}, {10, 86, 120, 48}, 22, 0, FX(0, 20, 22, 60), PAT(4)},
    {"TIBETAN GYUTO",   {VXT_BASS,  82, 18, 94, 44, 16,108, 98}, {44, 98, 124, 84}, 14, 0, FX(0, 34, 38, 88), PAT(5)},
    {"HARMONIC CHOIR",  {VXT_ALTO,  62, 30, 68, 72, 14, 56,118}, {38, 96, 122, 82}, 16, 0, FX(0, 40, 36, 84), PAT(5)},
    {"MAQAM QTR-TONE",  {VXT_TENR,  18, 62, 54, 70, 22, 38, 58}, {16, 88, 118, 52}, 20, 1, FX(0, 22, 26, 62), PAT(4)},
};

/* Extended VOX PRO v2 config table corresponding 1:1 with VOXPRO_PRESETS[0..73] */
static const ul_vxp2_cfg_t VXP2_PRESET_EXT[] = {
    /* 0..9 */
    {VXP2_REG_AUTO,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,      0,  0,  0,  0,  0}, /* 0 INIT */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    VXP2_MEL_OUT_TRAILING_VIB,36, VXP2_POLY_SOLO,     28, 34, 64, 54, 24}, /* 1 SOPR ARIA */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     96, 48, 44, 38, 64}, /* 2 CATHDRAL */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     76, 40, 38, 28, 56}, /* 3 GREGO BAS */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     84, 36, 52, 32, 54}, /* 4 BOY CHOIR */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    VXP2_MEL_OUT_FALL_OFF,    48, VXP2_POLY_SOLO,     24, 28, 58, 48, 30}, /* 5 ALTO SOUL */
    {VXP2_REG_FRY,      VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     16, 40, 36, 16, 20}, /* 6 THRT TUVA */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     16, 40, 40, 14, 18}, /* 7 MONGOL OT */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,      0,  0,  0,  0,  0}, /* 8 ROBOT KRF */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     20,  0,  0,  0,  0}, /* 9 CYBORG LD */
    /* 10..19 */
    {VXP2_REG_MIXED,    VXP2_ARTIC_VOI_PLOS, VXP2_DIPH_OU,  VXP2_MEL_IN_SCOOP,    0,                        40, VXP2_POLY_SOLO,      0,  0,  0,  0,  0}, /* 10 TALKBOX 2 */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_AU,  0,                    0,                        0,  VXP2_POLY_SOLO,      0,  0,  0,  0,  0}, /* 11 VOWL BASS */
    {VXP2_REG_FALSETTO, VXP2_ARTIC_BREATHY,  VXP2_DIPH_OFF, 0,                    VXP2_MEL_OUT_TRAILING_VIB,28, VXP2_POLY_SOLO,     64, 44, 48, 36, 48}, /* 12 WHISP GHO */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_IA,  0,                    0,                        0,  VXP2_POLY_SOLO,     32, 24, 52, 34, 24}, /* 13 DIPHTH YA */
    {VXP2_REG_MIXED,    VXP2_ARTIC_UNV_PLOS, VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     24,  0,  0,  0, 20}, /* 14 PLOSV PK */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB_OCT, 102,52, 46, 42, 72}, /* 15 AMEN PAD */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    0,                        36, VXP2_POLY_SATB,     94, 28, 62, 52, 68}, /* 16 GOSPEL CH */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, VXP2_MEL_IN_GRACE_UP, 0,                        32, VXP2_POLY_SATB,     76, 16, 72, 26, 46}, /* 17 BULGAR TR */
    {VXP2_REG_FRY,      VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     86, 56, 36, 24, 58}, /* 18 DARK MONK */
    {VXP2_REG_FALSETTO, VXP2_ARTIC_BREATHY,  VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB_OCT, 108,52, 48, 40, 74}, /* 19 ANGEL HLO */
    /* 20..29 */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OI,  VXP2_MEL_IN_TURN,     VXP2_MEL_OUT_FLIP_UP,     60, VXP2_POLY_SOLO,     48, 22, 68, 56, 32}, /* 20 ALIEN OPR */
    {VXP2_REG_CHEST,    VXP2_ARTIC_VOI_PLOS, VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     32, 26, 54, 32, 24}, /* 21 BRSS VOX */
    {VXP2_REG_CHEST,    VXP2_ARTIC_SIB,      VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,      0,  0,  0,  0,  0}, /* 22 VOCODROID */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    VXP2_MEL_OUT_TRAILING_VIB,32, VXP2_POLY_SOLO,      0, 32, 60, 48, 22}, /* 23 SOLO TENR */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     74, 34, 54, 42, 48}, /* 24 UL VXPDUO */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_EI,  0,                    0,                        0,  VXP2_POLY_SATB,     86, 38, 50, 40, 56}, /* 25 UL FRMNTP */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    0,                        28, VXP2_POLY_SOLO,      0, 36, 54, 44, 24}, /* 26 BARITN WL */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    VXP2_MEL_OUT_TRAILING_VIB,34, VXP2_POLY_SOLO,     20, 34, 58, 52, 28}, /* 27 BARIARIA */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     20, 36, 54, 44, 24}, /* 28 CONTRL OH */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     92, 44, 48, 40, 62}, /* 29 CONTRL CH */
    /* 30..41 */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     16, 40, 46, 38, 26}, /* 30 BASSO PRO */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_TURN,     VXP2_MEL_OUT_TRAILING_VIB,42, VXP2_POLY_SOLO,     16, 26, 68, 58, 22}, /* 31 SOPR COLO */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     84, 52, 42, 30, 60}, /* 32 GREGO CHNT */
    {VXP2_REG_FALSETTO, VXP2_ARTIC_BREATHY,  VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     92, 48, 46, 38, 58}, /* 33 SPECTRAL */
    {VXP2_REG_FALSETTO, VXP2_ARTIC_BREATHY,  VXP2_DIPH_OFF, 0,                    VXP2_MEL_OUT_TRAILING_VIB,44, VXP2_POLY_SATB_OCT, 110,56, 44, 46, 76}, /* 34 PHANTM CH */
    {VXP2_REG_FRY,      VXP2_ARTIC_VOI_PLOS, VXP2_DIPH_OFF, 0,                    VXP2_MEL_OUT_FALL_OFF,    52, VXP2_POLY_SOLO,      0,  0,  0,  0, 28}, /* 35 GORILLA */
    {VXP2_REG_FRY,      VXP2_ARTIC_SIB,      VXP2_DIPH_UA,  VXP2_MEL_IN_TURN,     0,                        68, VXP2_POLY_SOLO,     64, 18, 76, 52, 40}, /* 36 ALIEN XEN */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     78, 40, 48, 36, 54}, /* 37 CHOIR AAH */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     78, 42, 48, 36, 54}, /* 38 CHOIR OOH */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     76, 36, 52, 40, 52}, /* 39 VOX HUMNA */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OU,  0,                    0,                        0,  VXP2_POLY_SOLO,      0,  0,  0,  0,  0}, /* 40 WOW BASS */
    {VXP2_REG_MIXED,    VXP2_ARTIC_VOI_PLOS, VXP2_DIPH_AU,  0,                    0,                        0,  VXP2_POLY_SOLO,      0,  0,  0,  0,  0}, /* 41 TALKBOX */

    /* ---- 42..46 Classical Opera ---- */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    VXP2_MEL_OUT_TRAILING_VIB,34, VXP2_POLY_SOLO,     20, 30, 68, 62, 24}, /* 42 OPRA SOPR */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    VXP2_MEL_OUT_TRAILING_VIB,32, VXP2_POLY_SOLO,     20, 28, 64, 58, 22}, /* 43 OPRA TENR */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    VXP2_MEL_OUT_TRAILING_VIB,30, VXP2_POLY_SOLO,     20, 34, 58, 54, 24}, /* 44 OPRA BARI */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     16, 38, 50, 48, 24}, /* 45 OPRA BASS */
    {VXP2_REG_HEAD,     VXP2_ARTIC_LIQUID,   VXP2_DIPH_OFF, VXP2_MEL_IN_TURN,     VXP2_MEL_OUT_TRAILING_VIB,40, VXP2_POLY_SOLO,     24, 26, 66, 60, 22}, /* 46 BEL CANTO */

    /* ---- 47..53 Registers ---- */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     12, 32, 54, 34, 18}, /* 47 CHEST BELT */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    0,                        28, VXP2_POLY_SOLO,     16, 28, 56, 36, 18}, /* 48 MIXED POP */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     20, 34, 54, 42, 20}, /* 49 HEAD PURE */
    {VXP2_REG_FALSETTO, VXP2_ARTIC_BREATHY,  VXP2_DIPH_OFF, 0,                    VXP2_MEL_OUT_TRAILING_VIB,26, VXP2_POLY_SOLO,     28, 36, 52, 38, 28}, /* 50 FALSET AIR */
    {VXP2_REG_FRY,      VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    0,                        38, VXP2_POLY_SOLO,      8, 40, 42, 18, 22}, /* 51 VOCAL FRY */
    {VXP2_REG_FRY,      VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    VXP2_MEL_OUT_FALL_OFF,    44, VXP2_POLY_SOLO,     12, 30, 56, 26, 24}, /* 52 ROCK GRIT */
    {VXP2_REG_FRY,      VXP2_ARTIC_VOI_PLOS, VXP2_DIPH_OFF, 0,                    VXP2_MEL_OUT_FALL_OFF,    56, VXP2_POLY_SOLO,      0,  0,  0,  0, 26}, /* 53 MTL GUTRL */

    /* ---- 54..60 Genres ---- */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_EI,  VXP2_MEL_IN_TURN,     VXP2_MEL_OUT_FALL_OFF,    72, VXP2_POLY_SOLO,     24, 24, 62, 48, 26}, /* 54 RNB MELSM */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    VXP2_MEL_OUT_FLIP_UP,     64, VXP2_POLY_SOLO,     24, 24, 60, 52, 26}, /* 55 SOUL DIVA */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    0,                        42, VXP2_POLY_SATB,     96, 26, 62, 50, 74}, /* 56 GOSPEL SATB */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, VXP2_MEL_IN_GRACE_UP, 0,                        38, VXP2_POLY_SATB,     78, 16, 74, 28, 48}, /* 57 FOLK BULG */
    {VXP2_REG_MIXED,    VXP2_ARTIC_VOI_PLOS, VXP2_DIPH_OI,  VXP2_MEL_IN_GRACE_DN, VXP2_MEL_OUT_FALL_OFF,    58, VXP2_POLY_SOLO,     20, 22, 58, 32, 22}, /* 58 JAZZ SCAT */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_AU,  VXP2_MEL_IN_SCOOP,    0,                        36, VXP2_POLY_SATB,     64, 24, 58, 34, 42}, /* 59 BLUEGRSS */
    {VXP2_REG_FALSETTO, VXP2_ARTIC_BREATHY,  VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     56, 38, 48, 26, 44}, /* 60 POP WHISP */

    /* ---- 61..68 Polyphonic Choirs ---- */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     104,48, 46, 38, 76}, /* 61 SATB CATH */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     86, 34, 52, 34, 62}, /* 62 SATB MADR */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     72, 36, 50, 32, 54}, /* 63 CHAMBR CH */
    {VXP2_REG_FALSETTO, VXP2_ARTIC_BREATHY,  VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB_OCT, 108,52, 44, 34, 82}, /* 64 NORDIC CH */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     88, 54, 40, 26, 66}, /* 65 GREGORIAN */
    {VXP2_REG_FALSETTO, VXP2_ARTIC_BREATHY,  VXP2_DIPH_OFF, 0,                    VXP2_MEL_OUT_TRAILING_VIB,42, VXP2_POLY_SATB_OCT, 118,56, 44, 44, 88}, /* 66 CINM ETHR */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     88, 38, 52, 32, 58}, /* 67 BOYS SATB */
    {VXP2_REG_MIXED,    VXP2_ARTIC_VOI_PLOS, VXP2_DIPH_OU,  VXP2_MEL_IN_SCOOP,    0,                        38, VXP2_POLY_SATB,     80, 28, 54, 38, 54}, /* 68 DOO WOP */

    /* ---- 69..73 Articulated / Expressive ---- */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     28, 28, 54, 34, 24}, /* 69 CONSNT MA */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_AI,  0,                    0,                        0,  VXP2_POLY_SOLO,     28, 28, 54, 36, 22}, /* 70 DIPH A-I */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    VXP2_MEL_OUT_TRAILING_VIB,64, VXP2_POLY_SOLO,     24, 28, 58, 48, 24}, /* 71 SCOOP LYR */
    {VXP2_REG_HEAD,     VXP2_ARTIC_LIQUID,   VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     36, 36, 52, 42, 30}, /* 72 LEGTO OOH */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB_OCT, 124,42, 48, 40, 84}, /* 73 CHORL STG */
    /* ---- 74..81 v5.25 VOX PRO v3 8 Differentiated Multitonal / Diphonic / Throat-Singing Presets ---- */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     18, 42, 34, 14, 18}, /* 74 TUVAN KHOOMEI */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     12, 38, 28, 12, 16}, /* 75 SYGYT WHISTLE */
    {VXP2_REG_FRY,      VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     22, 44, 32, 16, 22}, /* 76 KARGYRAA SUB */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,    102, 48, 44, 32, 74}, /* 77 SARDINIAN TENORE */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_GRACE_UP, 0,                        38, VXP2_POLY_SOLO,     24, 32, 58, 42, 30}, /* 78 BULGARIAN DIAPHO */
    {VXP2_REG_FRY,      VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB_OCT,116, 56, 36, 20, 86}, /* 79 TIBETAN GYUTO */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB_OCT,120, 44, 48, 44, 92}, /* 80 HARMONIC CHOIR */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_AI,  VXP2_MEL_IN_TURN,     VXP2_MEL_OUT_TRAILING_VIB,42, VXP2_POLY_SOLO,     28, 30, 56, 46, 24}, /* 81 MAQAM QTR-TONE */
};

_Static_assert(NELEM(VXP2_PRESET_EXT) == NELEM(VOXPRO_PRESETS), "VXP2_PRESET_EXT matches VOXPRO_PRESETS");
#define N_VOXPRO_PRESETS ((uint32_t)NELEM(VOXPRO_PRESETS))

static inline uint8_t vxp2_clamp_u8(uint32_t v, uint32_t maxv)
{
    return (uint8_t)(v > maxv ? maxv : v);
}

static void vxp2_sanitize_cfg(ul_vxp2_cfg_t *c)
{
    c->reg_mode     = vxp2_clamp_u8(c->reg_mode,     VXP2_REG_N - 1u);
    c->artic_type   = vxp2_clamp_u8(c->artic_type,   VXP2_ARTIC_N - 1u);
    c->diphthong_id = vxp2_clamp_u8(c->diphthong_id, VXP2_DIPH_N - 1u);
    c->melisma_in   = vxp2_clamp_u8(c->melisma_in,   VXP2_MEL_IN_N - 1u);
    c->melisma_out  = vxp2_clamp_u8(c->melisma_out,  VXP2_MEL_OUT_N - 1u);
    c->melisma_amt  = vxp2_clamp_u8(c->melisma_amt,  127u);
    c->poly_mode    = vxp2_clamp_u8(c->poly_mode,    VXP2_POLY_N - 1u);
    c->stage_pan    = vxp2_clamp_u8(c->stage_pan,    127u);
    c->vib_delay    = vxp2_clamp_u8(c->vib_delay,    127u);
    c->vib_rate     = vxp2_clamp_u8(c->vib_rate,     127u);
    c->vib_depth    = vxp2_clamp_u8(c->vib_depth,    127u);
    c->humanize     = vxp2_clamp_u8(c->humanize,     127u);
}

static void vxp2_apply_preset(uint32_t ti, uint32_t pi)
{
    uint32_t t_idx = ti % NTRK;
    uint32_t p_idx = pi < N_VOXPRO_PRESETS ? pi : 0u;
    ul_vxp2_cfg[t_idx] = VXP2_PRESET_EXT[p_idx];
    ul_vxp2_preset_sync[t_idx] = (uint8_t)(p_idx + 1u);
}

/* Lazy preset auto-sync if params.c has not yet called vxp2_apply_preset() */
static inline void vxp2_lazy_preset_sync(const track_t *t, uint32_t ti)
{
    uint32_t p_idx = (uint32_t)t->preset;
    uint8_t want_tag;
    if (p_idx >= N_VOXPRO_PRESETS)
        return;
    want_tag = (uint8_t)(p_idx + 1u);
    if (ul_vxp2_preset_sync[ti] == want_tag)
        return;
    {
        uint32_t k;
        for (k = 0u; k < 8u; k++) {
            if (t->p[P_E0 + k] != (int16_t)VOXPRO_PRESETS[p_idx].e[k])
                return;
        }
    }
    {
        ul_vxp2_cfg_t ref;
        if (ul_vxp2_preset_sync[ti] == 0u) {
            memset(&ref, 0, sizeof ref);
            if (memcmp(&ul_vxp2_cfg[ti], &ref, sizeof ref) != 0) {
                ul_vxp2_preset_sync[ti] = want_tag;
                return;
            }
        } else {
            uint32_t prev_p = (uint32_t)(ul_vxp2_preset_sync[ti] - 1u);
            if (prev_p < N_VOXPRO_PRESETS) {
                ref = VXP2_PRESET_EXT[prev_p];
                if (memcmp(&ul_vxp2_cfg[ti], &ref, sizeof ref) != 0) {
                    ul_vxp2_preset_sync[ti] = want_tag;
                    return;
                }
            }
        }
        ul_vxp2_cfg[ti] = VXP2_PRESET_EXT[p_idx];
        ul_vxp2_preset_sync[ti] = want_tag;
    }
}

static void vxp2_emit_cfg(void (*emit_b)(uint8_t), uint8_t sub, uint8_t rc, uint32_t ti, const ul_vxp2_cfg_t *c)
{
    emit_b(VXP2_ED_CRV_OP);
    emit_b(sub & 0x7Fu);
    emit_b(rc & 0x7Fu);
    emit_b((uint8_t)(ti & 0x7Fu));
    emit_b(c->reg_mode & 0x7Fu);
    emit_b(c->artic_type & 0x7Fu);
    emit_b(c->diphthong_id & 0x7Fu);
    emit_b(c->melisma_in & 0x7Fu);
    emit_b(c->melisma_out & 0x7Fu);
    emit_b(c->melisma_amt & 0x7Fu);
    emit_b(c->poly_mode & 0x7Fu);
    emit_b(c->stage_pan & 0x7Fu);
    emit_b(c->vib_delay & 0x7Fu);
    emit_b(c->vib_rate & 0x7Fu);
    emit_b(c->vib_depth & 0x7Fu);
    emit_b(c->humanize & 0x7Fu);
}

/* ED_CRV op 89 handler:
 *   - Probe [89] (n < 2)                    -> [89, 1]
 *   - subop 0 (get):  [89, 0, trk]          -> [89, 0, rc, trk, f0..f11]
 *   - subop 1 (field):[89, 1, trk, fid, val]-> [89, 1, rc, trk, f0..f11]
 *   - subop 1 (bulk): [89, 1, trk, f0..f11] -> [89, 1, rc, trk, f0..f11]
 *   - subop 2 (sync): [89, 2, trk, pi]      -> [89, 2, rc, trk, f0..f11] */
static int voxpro_crv_handle(const uint8_t *a, uint32_t n, void (*emit_b)(uint8_t))
{
    uint32_t sub, ti;
    uint8_t rc = 0u;
    if (!emit_b)
        return 0;
    if (!a || n < 2u) {
        emit_b(VXP2_ED_CRV_OP);
        emit_b(1u);
        return 1;
    }
    sub = a[1];
    ti = (n >= 3u && a[2] < NTRK) ? (uint32_t)a[2] : (uint32_t)(song.sel % NTRK);
    if (n >= 3u && a[2] >= NTRK)
        rc = 1u;

    if (sub == 0u) {
        vxp2_lazy_preset_sync(&trk[ti], ti);
        vxp2_emit_cfg(emit_b, 0u, rc, ti, &ul_vxp2_cfg[ti]);
        return 1;
    }
    if (sub == 1u) {
        if (rc == 0u) {
            ul_vxp2_cfg_t *c = &ul_vxp2_cfg[ti];
            uint8_t *raw = &c->reg_mode;
            if (n == 5u) {
                uint32_t fid = a[3];
                if (fid < VXP2_CFG_FIELDS)
                    raw[fid] = a[4] & 0x7Fu;
                else
                    rc = 1u;
            } else if (n >= 3u + VXP2_CFG_FIELDS) {
                uint32_t k;
                for (k = 0u; k < VXP2_CFG_FIELDS; k++)
                    raw[k] = a[3u + k] & 0x7Fu;
            } else {
                rc = 1u;
            }
            vxp2_sanitize_cfg(c);
            ul_vxp2_preset_sync[ti] = (uint8_t)((trk[ti].preset % N_VOXPRO_PRESETS) + 1u);
        }
        vxp2_emit_cfg(emit_b, 1u, rc, ti, &ul_vxp2_cfg[ti]);
        return 1;
    }
    if (sub == 2u) {
        uint32_t pi = (n >= 4u) ? (uint32_t)a[3] : (uint32_t)trk[ti].preset;
        if (pi >= N_VOXPRO_PRESETS)
            rc = 1u;
        else if (rc == 0u)
            vxp2_apply_preset(ti, pi);
        vxp2_emit_cfg(emit_b, 2u, rc, ti, &ul_vxp2_cfg[ti]);
        return 1;
    }

    emit_b(VXP2_ED_CRV_OP);
    emit_b(sub & 0x7Fu);
    emit_b(1u);
    return 1;
}

/* ============================================================================
 * Legacy Fixed-Point Helpers & Voice State
 * ============================================================================ */

static inline void vxp_svf_coef(int32_t hz, int32_t bw_hz, int32_t *a1, int32_t *a2, int32_t *a3, int32_t *kq)
{
    int32_t f = clamp(hz, 90, (int32_t)(FS / 2 - 600));
    uint32_t ph_f = (uint32_t)(((uint64_t)(uint32_t)f << 31) / (uint32_t)FS);
    int32_t s = sine_i(ph_f);
    int32_t c = sine_i(ph_f + 0x40000000u);
    int32_t g = c > 256 ? ((s << 12) + (c >> 1)) / c : 16384;
    int32_t k = clamp((bw_hz << 12) / f, 120, 4096);
    int32_t den = 4096 + ((g * (g + k)) >> 12);
    *kq = k;
    *a1 = (int32_t)((4096u << 13) / (uint32_t)den);
    *a2 = (*a1 * g) >> 12;
    *a3 = (*a2 * g) >> 12;
}

static inline int32_t vxp_glottal_pulse(uint32_t ph, uint32_t inc, uint32_t te, uint32_t tp,
                                        uint32_t ta, int32_t rp, int32_t rn)
{
    int32_t e;
    int32_t abrupt_q15 = (ta <= inc) ? 32767
                       : (ta < (inc << 2) ? (int32_t)(((uint64_t)((inc << 2) - ta) * 32767u) / (3u * (inc ? inc : 1u))) : 0);
    if (ph < tp) {
        e = (sine_i(((ph >> 16) * (uint32_t)rp) << 1) * 17644) >> 15;
    } else if (ph < te) {
        e = -sine_i(((ph - tp) >> 16) * (uint32_t)rn);
    } else if (ta > 0u && ph - te < ta) {
        uint32_t rem = ta - (ph - te);
        uint32_t u = (uint32_t)(((uint64_t)rem << 15) / ta);
        e = -(int32_t)(((uint64_t)u * u) >> 15);
    } else {
        e = 0;
    }
    return e + ((blep(ph - te, inc) * abrupt_q15) >> 16);
}

typedef struct {
    int32_t  s1[5], s2[5];
    int32_t  prev_a1[5], prev_a2[5], prev_a3[5], prev_kq[5];
    int32_t  nas_s1, nas_s2;
    int32_t  choir_s1, choir_s2;
    int32_t  choir_lp;
    int32_t  fof_e1, fof_e2;
    uint32_t fof_p1, fof_p2;
    uint32_t sub_ph, vib_ph;
    int32_t  dip_q12;
    int32_t  cons_env;
    int32_t  br_lp;
    uint32_t rng;
    uint8_t  svf_primed;
} vxp_vst_t;

static vxp_vst_t vxp_vst[NTRK][VXP_POLY] __attribute__((section(".pool")));

/* ============================================================================
 * Float32 Acoustic Vocal Engine (VOX PRO v2)
 * ============================================================================ */

#if !defined(__PI32V2__)

typedef struct {
    uint8_t  inited;
    uint32_t rng;

    float ph, ph_ch1, ph_ch2, ph_oct;
    float sub_ph, rob_ph;
    float vib_ph, drift_ph;
    float drift_g0, drift_g1;
    float fof_p1, fof_p2, fof_e1, fof_e2;
    float ot_ph;

    float s1[5], s2[5];
    float nas_s1, nas_s2;
    float sib_s1, sib_s2, sib2_s1, sib2_s2;
    float ch_s1, ch_s2, ch_lp;

    float tilt_lp, br_lp;
    float pink0, pink1, pink2;
    float rms_env;
    float dc_x, dc_y;
    float fry_x1, fry_F1;
    float adaa_l_x1, adaa_l_F1;
    float adaa_r_x1, adaa_r_F1;

    float age_sec, rel_sec;
    float stagger_sec;
    float pitch_st_cur;
    float vib_env;
    float dip_q;

    float prev_f[5], prev_k[5], prev_w[5];
    uint8_t svf_primed;

    ul_tpt_smooth_t sm_tilt;
    ul_tpt_smooth_t sm_oq;
} vxp2_vst_t;

static vxp2_vst_t vxp2_vst[NTRK][VXP_POLY] __attribute__((section(".pool")));

static inline float vxp2_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float vxp2_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float vxp2_bipo(uint32_t *s)
{
    return (float)(vxp_rng(s) >> 8) * (1.0f / 8388608.0f) - 1.0f;
}

static inline float vxp2_perlin(float *ph, float *g0, float *g1, float inc, uint32_t *rng)
{
    *ph += inc;
    while (*ph >= 1.0f) {
        *ph -= 1.0f;
        *g0 = *g1;
        *g1 = vxp2_bipo(rng);
    }
    float t = *ph;
    float s = t * t * (3.0f - 2.0f * t);
    return *g0 + s * (*g1 - *g0);
}

static inline void vxp2_svf_coef(float fc_hz, float bw_hz, float fs, float *a1, float *a2, float *a3, float *kq)
{
    float f = vxp2_clampf(fc_hz, 40.0f, fs * 0.43f);
    float k = vxp2_clampf(bw_hz / f, 0.03f, 1.45f);
    float g = fm_tanf(FM_PI * f / fs);
    float den = 1.0f + g * (g + k);
    *kq = k;
    *a1 = 1.0f / (den > 1e-4f ? den : 1e-4f);
    *a2 = g * (*a1);
    *a3 = g * (*a2);
}

static inline void vxp2_svf_step(float in, float a1, float a2, float a3, float *s1, float *s2, float *lp, float *bp)
{
    float v3 = in - *s2;
    float v1 = a1 * (*s1) + a2 * v3;
    float v2 = (*s2) + a2 * (*s1) + a3 * v3;
    *s1 = vxp2_clampf(2.0f * v1 - (*s1), -6.0f, 6.0f);
    *s2 = vxp2_clampf(2.0f * v2 - (*s2), -6.0f, 6.0f);
    *lp = v2;
    *bp = v1;
}

/* Zero-DC Fant LF glottal derivative pulse in float32 with PolyBLEP closure */
static inline float vxp2_lf_pulse(float ph, float dt, float tp, float te, float ta)
{
    float e = 0.0f;
    float a_pos = ((te - tp) + (FM_PI / 6.0f) * ta) / (tp > 0.05f ? tp : 0.05f);
    if (ph < tp) {
        float u = ph / tp;
        e = a_pos * fm_sin_turns(0.5f * u);
    } else if (ph < te) {
        float u = (ph - tp) / (te - tp);
        e = -fm_sin_turns(0.25f * u);
    } else if (ta > 1e-5f && (ph - te) < ta) {
        float u = 1.0f - (ph - te) / ta;
        e = -(u * u);
    }

    if (dt > 1e-5f && ta < 3.5f * dt) {
        float abrupt = (ta <= dt) ? 1.0f : vxp2_clampf((3.5f * dt - ta) / (2.5f * dt), 0.0f, 1.0f);
        float d_after = ph - te;
        if (d_after < 0.0f) d_after += 1.0f;
        float d_before = te - ph;
        if (d_before < 0.0f) d_before += 1.0f;
        if (d_after < dt)
            e += 0.5f * abrupt * fm_blep_after(d_after / dt);
        else if (d_before < dt)
            e += 0.5f * abrupt * fm_blep_before(-d_before / dt);
    }
    return e;
}

static void vxp2_init_voice(track_t *t, voice_t *v, vxp2_vst_t *vs, uint32_t ti, uint32_t vi)
{
    const ul_vxp2_cfg_t *cfg = &ul_vxp2_cfg[ti];
    memset(vs, 0, sizeof *vs);
    vs->rng = (v->age * 2654435761u) ^ ((uint32_t)v->note * 1597334677u) ^ ((ti + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x56505832u;

    float hum = (float)cfg->humanize * (1.0f / 127.0f);
    if (cfg->poly_mode >= VXP2_POLY_SATB && hum < 0.32f)
        hum = 0.32f;
    vs->vib_ph = (float)(vxp_rng(&vs->rng) & 0xFFFFu) * (1.0f / 65536.0f);
    vs->drift_ph = (float)(vxp_rng(&vs->rng) & 0xFFFFu) * (1.0f / 65536.0f);
    vs->drift_g0 = vxp2_bipo(&vs->rng);
    vs->drift_g1 = vxp2_bipo(&vs->rng);
    vs->stagger_sec = (vi > 0u && hum > 0.05f) ? (0.0012f + 0.0075f * hum * ((float)(vxp_rng(&vs->rng) & 255u) * (1.0f / 255.0f))) : 0.0f;

    vs->dip_q = t->p[P_E2] ? 1.0f : 0.0f;
    vs->rms_env = 0.008f;
    vs->fof_e1 = 1.0f;
    vs->fof_e2 = 1.0f;
    vs->inited = 1u;

    ul_tpt_smooth_snap(&vs->sm_tilt, 2600.0f);
    ul_tpt_smooth_snap(&vs->sm_oq, 0.54f);
}

static inline uint32_t vxp2_resolve_tract(uint32_t base_tract, uint32_t poly_mode, uint8_t note)
{
    if (poly_mode >= VXP2_POLY_SATB) {
        if (note < 52u)       return VXT_BASS;
        else if (note <= 62u) return VXT_TENR;
        else if (note <= 71u) return VXT_ALTO;
        else                  return VXT_SOPR;
    }
    return base_tract;
}

static inline uint32_t vxp2_resolve_reg(const ul_vxp2_cfg_t *cfg, uint32_t eff_tract, uint8_t note, uint8_t vel, int32_t growl)
{
    if (cfg->reg_mode >= VXP2_REG_CHEST && cfg->reg_mode <= VXP2_REG_FRY)
        return cfg->reg_mode;
    if (growl >= 72 || eff_tract == VXT_MONSTR)
        return VXP2_REG_FRY;
    if (eff_tract == VXT_SPECTR || (vel < 48u && note >= 67u))
        return VXP2_REG_FALSETTO;
    if (note < 56u || (note < 65u && vel >= 92u))
        return VXP2_REG_CHEST;
    if (note <= 70u)
        return VXP2_REG_MIXED;
    return (vel < 52u) ? VXP2_REG_FALSETTO : VXP2_REG_HEAD;
}

static const uint8_t VXP2_DIPH_V[VXP2_DIPH_N][2] = {
    {0, 0}, /* OFF */
    {0, 3}, /* AI: AA -> IY */
    {2, 3}, /* EI: EH -> IY */
    {4, 3}, /* OI: OH -> IY */
    {0, 5}, /* AU: AA -> OO */
    {4, 5}, /* OU: OH -> OO */
    {3, 0}, /* IA: IY -> AA */
    {5, 0}, /* UA: OO -> AA */
};

static inline void vxp2_interp_vowel(float pos07, float f_out[5])
{
    float p = vxp2_clampf(pos07, 0.0f, 7.0f);
    uint32_t i0 = (uint32_t)p;
    if (i0 > 6u) i0 = 6u;
    float frac = p - (float)i0;
    uint32_t k;
    for (k = 0u; k < 5u; k++) {
        float f0 = (float)VXP_F[i0][k];
        float f1 = (float)VXP_F[i0 + 1u][k];
        f_out[k] = f0 + frac * (f1 - f0);
    }
}

static void voxpro_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti, vi, i, k;
    if (!t || !v || !out_l || !out_r || n == 0u || n > CTL)
        return;
    ti = (uint32_t)(t - trk) % NTRK;
    vi = (uint32_t)(v - t->v);
    if (vi >= VXP_POLY)
        return;

    vxp2_lazy_preset_sync(t, ti);
    const ul_vxp2_cfg_t *cfg = &ul_vxp2_cfg[ti];
    vxp2_vst_t *vs = &vxp2_vst[ti][vi];
    if (!vs->inited)
        vxp2_init_voice(t, v, vs, ti, vi);

    const int16_t *pr = t->p;
    uint32_t base_tract = (uint32_t)clamp(pr[P_E0], 0, VXT_N - 1);
    float vow_base = vxp2_clampf((float)pr[P_E1] + (m ? (float)((m->shape >> 8) - 64) : 0.0f), 0.0f, 127.0f);
    int32_t glide_p = clamp(pr[P_E2], 0, 127);
    int32_t nasal_p = clamp(pr[P_E3], 0, 127);
    float fshft_p   = vxp2_clampf((float)pr[P_E4] + (m ? (float)((m->cutoff >> 8) - 64) * 0.5f : 0.0f), 0.0f, 127.0f);
    int32_t cons_p  = clamp(pr[P_E5], 0, 127);
    int32_t growl_p = clamp(pr[P_E6], 0, 127);
    int32_t choir_p = clamp(pr[P_E7], 0, 127);

    uint32_t eff_tract = vxp2_resolve_tract(base_tract, cfg->poly_mode, v->note);
    uint32_t reg = vxp2_resolve_reg(cfg, eff_tract, v->note, v->vel, growl_p);

    const float fs = (float)FS;
    const float inv_fs = 1.0f / fs;
    const float block_sec = (float)n * inv_fs;

    uint32_t act_voices = 0u;
    for (k = 0u; k < VXP_POLY; k++) {
        if (t->v[k].active) act_voices++;
    }
    if (act_voices < 1u) act_voices = 1u;
    float poly_comp = 1.0f / fm_sqrtf(1.0f + 0.45f * (float)(act_voices - 1u));

    float age_now = vs->age_sec;
    if (!v->gate)
        vs->rel_sec += block_sec;
    else
        vs->rel_sec = 0.0f;

    float t_el = age_now - vs->stagger_sec;
    if (t_el < 0.0f) t_el = 0.0f;

    float f_target[5];
    if (cfg->diphthong_id >= VXP2_DIPH_AI && cfg->diphthong_id < VXP2_DIPH_N) {
        float f_v1[5], f_v2[5];
        uint8_t v1 = VXP2_DIPH_V[cfg->diphthong_id][0];
        uint8_t v2 = VXP2_DIPH_V[cfg->diphthong_id][1];
        float dur = 0.20f + 0.30f * ((float)glide_p * (1.0f / 127.0f));
        float u = vxp2_clampf((t_el - 0.035f) / dur, 0.0f, 1.0f);
        float s = u * u * (3.0f - 2.0f * u);
        vxp2_interp_vowel((float)v1, f_v1);
        vxp2_interp_vowel((float)v2, f_v2);
        for (k = 0u; k < 5u; k++)
            f_target[k] = f_v1[k] + s * (f_v2[k] - f_v1[k]);
    } else {
        if (vs->dip_q > 0.0f) {
            float rate = 1.8f + 10.0f * (1.0f - (float)glide_p * (1.0f / 127.0f));
            vs->dip_q -= rate * block_sec;
            if (vs->dip_q < 0.0f) vs->dip_q = 0.0f;
        }
        float dip_off = vs->dip_q * (12.0f + (float)glide_p * (44.0f / 127.0f));
        float vpos = vxp2_clampf(vow_base + (vow_base > 64.0f ? -dip_off : dip_off), 0.0f, 127.0f);
        vxp2_interp_vowel(vpos * (7.0f / 127.0f), f_target);
    }

    uint32_t artic = cfg->artic_type % VXP2_ARTIC_N;
    float cons01 = (float)cons_p * (1.0f / 127.0f);
    float cons_dur = (artic == VXP2_ARTIC_SIB)      ? (0.075f + 0.045f * cons01)
                   : (artic == VXP2_ARTIC_UNV_PLOS) ? (0.068f + 0.036f * cons01)
                   : (artic == VXP2_ARTIC_VOI_PLOS) ? (0.055f + 0.025f * cons01)
                   : (artic == VXP2_ARTIC_NASAL)    ? (0.060f + 0.030f * cons01)
                   : (artic == VXP2_ARTIC_LIQUID)   ? (0.068f + 0.032f * cons01)
                   : (artic == VXP2_ARTIC_BREATHY)  ? (0.070f + 0.045f * cons01) : 0.0f;
    float u_cons = (cons_dur > 0.0f) ? vxp2_clampf(t_el / cons_dur, 0.0f, 1.0f) : 1.0f;
    float locus_w = (1.0f - u_cons) * (1.0f - u_cons);

    if (artic != VXP2_ARTIC_NONE && locus_w > 0.001f) {
        float l_f1 = 260.0f, l_f2 = 1350.0f, l_f3 = 2450.0f;
        if (artic == VXP2_ARTIC_NASAL)        { l_f1 = 250.0f; l_f2 = 1220.0f; l_f3 = 2380.0f; }
        else if (artic == VXP2_ARTIC_LIQUID)  { l_f1 = 340.0f; l_f2 = 980.0f;  l_f3 = 2180.0f; }
        else if (artic == VXP2_ARTIC_SIB)     { l_f1 = 300.0f; l_f2 = 1780.0f; l_f3 = 2720.0f; }
        else if (artic == VXP2_ARTIC_UNV_PLOS){ l_f1 = 240.0f; l_f2 = 1650.0f; l_f3 = 2580.0f; }
        else if (artic == VXP2_ARTIC_VOI_PLOS){ l_f1 = 220.0f; l_f2 = 1480.0f; l_f3 = 2480.0f; }
        f_target[0] += locus_w * (l_f1 - f_target[0]);
        f_target[1] += locus_w * (l_f2 - f_target[1]);
        f_target[2] += locus_w * (l_f3 - f_target[2]);
    }

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u) base_inc = 1u;
    float f0_base_hz = vxp2_clampf((float)base_inc * (fs * (1.0f / 4294967296.0f)), 24.0f, 4500.0f);

    float mel_scale = (cfg->melisma_amt > 0u) ? ((float)cfg->melisma_amt * (1.0f / 127.0f)) : 0.55f;
    float mel_in_st = 0.0f;
    if (cfg->melisma_in == VXP2_MEL_IN_SCOOP) {
        float dur = 0.09f + 0.11f * mel_scale;
        float u = vxp2_clampf(t_el / dur, 0.0f, 1.0f);
        mel_in_st = -(1.2f + 2.2f * mel_scale) * (1.0f - u) * (1.0f - u);
    } else if (cfg->melisma_in == VXP2_MEL_IN_GRACE_UP) {
        float dur = 0.045f + 0.045f * mel_scale;
        if (t_el < dur) mel_in_st = -(1.0f + 1.5f * mel_scale);
        else if (t_el < dur + 0.028f) {
            float u = (t_el - dur) / 0.028f;
            mel_in_st = -(1.0f + 1.5f * mel_scale) * (1.0f - u);
        }
    } else if (cfg->melisma_in == VXP2_MEL_IN_GRACE_DN) {
        float dur = 0.045f + 0.045f * mel_scale;
        if (t_el < dur) mel_in_st = +(1.0f + 1.5f * mel_scale);
        else if (t_el < dur + 0.028f) {
            float u = (t_el - dur) / 0.028f;
            mel_in_st = +(1.0f + 1.5f * mel_scale) * (1.0f - u);
        }
    } else if (cfg->melisma_in == VXP2_MEL_IN_TURN) {
        float dur = 0.16f + 0.12f * mel_scale;
        if (t_el < dur) {
            float u = t_el / dur;
            mel_in_st = (1.1f + 1.2f * mel_scale) * fm_sin_turns(u);
        }
    }

    float mel_out_st = 0.0f;
    float rel_vib_boost = 1.0f;
    float rel_falsetto_blend = 0.0f;
    if (!v->gate && cfg->melisma_out != VXP2_MEL_OUT_OFF) {
        float rs = vs->rel_sec;
        if (cfg->melisma_out == VXP2_MEL_OUT_FALL_OFF) {
            float u = vxp2_clampf(rs / (0.11f + 0.08f * mel_scale), 0.0f, 1.0f);
            mel_out_st = -(2.0f + 3.0f * mel_scale) * u;
        } else if (cfg->melisma_out == VXP2_MEL_OUT_TRAILING_VIB) {
            rel_vib_boost = 1.0f + (0.65f + 1.15f * mel_scale) * vxp2_clampf(rs / 0.15f, 0.0f, 1.0f);
        } else if (cfg->melisma_out == VXP2_MEL_OUT_FLIP_UP) {
            float u = vxp2_clampf(rs / 0.08f, 0.0f, 1.0f);
            mel_out_st = (2.2f + 2.8f * mel_scale) * u;
            rel_falsetto_blend = u;
        }
    }

    float hum = (float)cfg->humanize * (1.0f / 127.0f);
    if (cfg->poly_mode >= VXP2_POLY_SATB && hum < 0.32f)
        hum = 0.32f;
    float det_cents = (vi > 0u) ? ((((float)(vi & 3u) - 1.5f) * 3.5f) * hum) : 0.0f;

    float mw01 = (float)clamp((int32_t)t->mw, 0, 127) * (1.0f / 127.0f);
    float vib_hz = (cfg->vib_rate > 0u)
                 ? (2.5f + 6.0f * ((float)cfg->vib_rate * (1.0f / 127.0f)))
                 : (5.1f + 1.5f * ((float)choir_p * (1.0f / 127.0f)));
    if (vi > 0u)
        vib_hz *= (1.0f + (((float)(vi & 3u) - 1.5f) * 0.035f) * (0.3f + 0.7f * hum));

    float vib_depth_st = (cfg->vib_depth > 0u)
                       ? ((float)cfg->vib_depth * (0.80f / 127.0f))
                       : ((float)choir_p * (0.28f / 127.0f));
    vib_depth_st += 0.40f * mw01;
    vib_depth_st *= rel_vib_boost;

    float vib_delay_sec = (cfg->vib_delay > 0u)
                        ? (0.01f + 0.85f * ((float)cfg->vib_delay * (1.0f / 127.0f)))
                        : ((cfg->vib_depth > 0u) ? 0.07f : 0.0f);
    float vib_tgt = (vib_delay_sec > 0.005f)
                  ? vxp2_clampf((t_el - vib_delay_sec) / (0.12f + 0.25f * vib_delay_sec), 0.0f, 1.0f)
                  : 1.0f;
    vib_tgt = vib_tgt * vib_tgt * (3.0f - 2.0f * vib_tgt);

    float tract_scl = (float)VXP_TRACT_SCL[eff_tract] * (1.0f / 256.0f);
    float shft_scl  = 0.625f + 0.75f * (fshft_p * (1.0f / 127.0f));
    float total_scl = tract_scl * shft_scl;
    float bw_scl    = (float)VXP_TRACT_BW[eff_tract] * (1.0f / 256.0f);
    float f0_est    = f0_base_hz * fm_exp2f((mel_in_st + mel_out_st) * (1.0f / 12.0f));

    float f_hz[5], bw_hz[5], f_w[5];
    static const float BASE_W[5] = { 1.00f, 0.76f, 0.52f, 0.24f, 0.10f };
    for (k = 0u; k < 5u; k++) {
        float f_sc = vxp2_clampf(f_target[k] * total_scl, 140.0f, fs * 0.42f);
        if (k == 0u && f_sc < f0_est * 1.08f)
            f_sc = vxp2_clampf(f0_est * 1.08f, 140.0f, fs * 0.42f);
        f_hz[k] = f_sc;
        bw_hz[k] = vxp2_clampf((float)VXP_BASE_BW[k] * bw_scl, 28.0f, 650.0f);
        f_w[k] = BASE_W[k];
    }

    float vel01 = (float)clamp((int32_t)v->vel, 1, 127) * (1.0f / 127.0f);
    float env01 = m ? vxp2_clampf((float)m->envq15 * (1.0f / 32768.0f), 0.0f, 1.0f) : 1.0f;
    float effort = 0.62f * vel01 + 0.38f * env01;

    float reg_oq = 0.54f, reg_ta = 0.045f, reg_tilt_hz = 2600.0f, reg_asp = 0.03f, reg_fry = 0.0f;
    float reg_gain = 1.0f, singers_boost = 0.15f;

    switch (reg) {
    case VXP2_REG_CHEST:
        reg_oq = 0.42f - 0.05f * effort;
        reg_ta = 0.014f + 0.012f * (1.0f - effort);
        reg_tilt_hz = 4400.0f + 900.0f * effort;
        reg_asp = 0.015f;
        reg_gain = 0.86f;
        singers_boost = 0.28f;
        f_w[0] *= 1.12f;
        f_w[1] *= 1.06f;
        break;
    case VXP2_REG_MIXED:
        reg_oq = 0.52f - 0.04f * effort;
        reg_ta = 0.034f + 0.016f * (1.0f - effort);
        reg_tilt_hz = 2750.0f + 650.0f * effort;
        reg_asp = 0.035f;
        reg_gain = 0.96f;
        singers_boost = 0.24f;
        break;
    case VXP2_REG_HEAD:
        reg_oq = 0.64f;
        reg_ta = 0.072f + 0.018f * (1.0f - effort);
        reg_tilt_hz = 1520.0f + 350.0f * effort;
        reg_asp = 0.05f;
        reg_gain = 1.12f;
        singers_boost = 0.32f;
        f_w[0] *= 1.15f;
        f_w[1] *= 0.82f;
        break;
    case VXP2_REG_FALSETTO:
        reg_oq = 0.80f;
        reg_ta = 0.125f;
        reg_tilt_hz = 780.0f + 220.0f * effort;
        reg_asp = 0.22f;
        reg_gain = 1.32f;
        singers_boost = 0.04f;
        f_w[0] *= 1.24f;
        f_w[1] *= 0.68f;
        f_w[2] *= 0.50f;
        break;
    case VXP2_REG_FRY:
        reg_oq = 0.36f;
        reg_ta = 0.016f;
        reg_tilt_hz = 2050.0f + 500.0f * effort;
        reg_asp = 0.02f;
        reg_fry = 0.58f + 0.42f * ((float)growl_p * (1.0f / 127.0f));
        reg_gain = 0.90f;
        singers_boost = 0.14f;
        f_w[0] *= 1.18f;
        break;
    default:
        break;
    }

    if (rel_falsetto_blend > 0.01f) {
        reg_oq += rel_falsetto_blend * (0.80f - reg_oq);
        reg_ta += rel_falsetto_blend * (0.12f - reg_ta);
        reg_tilt_hz += rel_falsetto_blend * (850.0f - reg_tilt_hz);
        reg_asp += rel_falsetto_blend * (0.20f - reg_asp);
    }

    if (eff_tract == VXT_ROBT || eff_tract == VXT_CYBG) {
        reg_ta = 0.004f;
        reg_tilt_hz = 6500.0f;
    } else if (eff_tract == VXT_SPECTR) {
        reg_asp += 0.14f;
        reg_tilt_hz *= 0.78f;
    }

    f_w[2] *= (1.0f + singers_boost);
    f_w[3] *= (1.0f + singers_boost * 1.15f);

    float gv = (cons_p >= 112) ? 0.0f
             : (cons_p > 76 ? vxp2_clampf(1.0f - (float)((cons_p - 76) * (cons_p - 76)) * 0.00080f, 0.0f, 1.0f) : 1.0f);
    float asp_base = reg_asp + (cons_p > 16 ? (float)(cons_p - 16) * (0.18f / 111.0f) : 0.0f);
    if (gv < 0.05f) asp_base = 0.72f;

    float eff_nasal = (eff_tract == VXT_MONSTR) ? vxp2_clampf((float)(nasal_p + 44) * (1.0f / 127.0f), 0.0f, 1.0f)
                                                : ((float)nasal_p * (1.0f / 127.0f));
    float nas_a1, nas_a2, nas_a3, nas_k;
    vxp2_svf_coef((eff_tract == VXT_MONSTR) ? 185.0f : 275.0f, (eff_tract == VXT_MONSTR) ? 95.0f : 72.0f,
                  fs, &nas_a1, &nas_a2, &nas_a3, &nas_k);

    float sib1_a1, sib1_a2, sib1_a3, sib1_k, sib2_a1, sib2_a2, sib2_a3, sib2_k;
    float sib1_fc = (artic == VXP2_ARTIC_UNV_PLOS) ? 2400.0f : 4400.0f;
    float sib2_fc = (artic == VXP2_ARTIC_UNV_PLOS) ? 950.0f  : 2700.0f;
    vxp2_svf_coef(sib1_fc, sib1_fc * 0.32f, fs, &sib1_a1, &sib1_a2, &sib1_a3, &sib1_k);
    vxp2_svf_coef(sib2_fc, sib2_fc * 0.40f, fs, &sib2_a1, &sib2_a2, &sib2_a3, &sib2_k);

    if (!vs->svf_primed) {
        for (k = 0u; k < 5u; k++) {
            vs->prev_f[k] = f_hz[k];
            vs->prev_k[k] = bw_hz[k];
            vs->prev_w[k] = f_w[k];
        }
        vs->svf_primed = 1u;
    }

    float fa1[5], fa2[5], fa3[5], fkq[5];
    for (k = 0u; k < 5u; k++) {
        float fm_hz = 0.5f * (vs->prev_f[k] + f_hz[k]);
        float bm_hz = 0.5f * (vs->prev_k[k] + bw_hz[k]);
        vxp2_svf_coef(fm_hz, bm_hz, fs, &fa1[k], &fa2[k], &fa3[k], &fkq[k]);
    }
    float ch_a1, ch_a2, ch_a3, ch_k;
    vxp2_svf_coef(f_hz[1], bw_hz[1] * 1.15f, fs, &ch_a1, &ch_a2, &ch_a3, &ch_k);

    float choir01 = (float)choir_p * (1.0f / 127.0f);
    float ch_det = 0.0012f + 0.0068f * choir01 + 0.0025f * hum;
    float rob_hz = (eff_tract == VXT_ROBT) ? 96.0f : (eff_tract == VXT_MONSTR ? 34.0f : (eff_tract == VXT_SPECTR ? 4.0f : 210.0f));
    float rob_dt = rob_hz * inv_fs;

    float pan_pos = 0.0f;
    if (cfg->poly_mode >= VXP2_POLY_SATB) {
        float sec_pan = (v->note < 52u)  ? +0.62f
                      : (v->note <= 62u) ? +0.22f
                      : (v->note <= 71u) ? -0.22f
                      :                    -0.62f;
        float micro = ((float)(vi & 3u) - 1.5f) * 0.09f;
        float w = (cfg->stage_pan == 0u) ? 0.72f : ((float)cfg->stage_pan * (1.0f / 127.0f));
        pan_pos = vxp2_clampf((sec_pan + micro) * w, -0.95f, 0.95f);
    } else if (cfg->stage_pan > 0u) {
        float w = (float)cfg->stage_pan * (1.0f / 127.0f);
        float sgn = (vi & 1u) ? 1.0f : -1.0f;
        float spread = 0.25f + 0.55f * ((float)((vi >> 1) & 3u) * (1.0f / 3.0f));
        pan_pos = vxp2_clampf(sgn * spread * w, -0.92f, 0.92f);
    }
    float ang = (pan_pos + 1.0f) * 0.25f * FM_PI;
    float pan_l = fm_cosf(ang) * 1.41421356f;
    float pan_r = fm_sinf(ang) * 1.41421356f;

    float inv_n = 1.0f / (float)n;
    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float da = (a1 - a0) * inv_n;
    float voice_sc = (float)VOICE_FS * (1.0f / 32768.0f) * 1.15f * poly_comp;

    float g_sm = ul_tpt_smooth_G(85.0f, fs);
    float fof_dt1 = vxp2_clampf(f_hz[0] * inv_fs, 0.002f, 0.42f);
    float fof_dt2 = vxp2_clampf(f_hz[1] * inv_fs, 0.002f, 0.42f);

    for (i = 0u; i < n; i++) {
        vs->age_sec += inv_fs;
        float samp_el = vs->age_sec - vs->stagger_sec;
        if (samp_el < 0.0f) {
            continue;
        }

        vs->vib_env += (vib_tgt - vs->vib_env) * 0.0045f;
        vs->vib_ph += vib_hz * inv_fs;
        if (vs->vib_ph >= 1.0f) vs->vib_ph -= 1.0f;
        float vib_st = fm_sin_turns(vs->vib_ph) * vib_depth_st * vs->vib_env;
        float drift_st = vxp2_perlin(&vs->drift_ph, &vs->drift_g0, &vs->drift_g1, (0.65f + 0.8f * hum) * inv_fs, &vs->rng) * (0.14f * hum);

        float tgt_st = mel_in_st + mel_out_st + vib_st + drift_st + det_cents * 0.01f;
        vs->pitch_st_cur += (tgt_st - vs->pitch_st_cur) * 0.065f;

        float dt = vxp2_clampf((f0_base_hz * fm_exp2f(vs->pitch_st_cur * (1.0f / 12.0f))) * inv_fs, 0.0004f, 0.42f);
        float prev_ph = vs->ph;
        vs->ph += dt;
        if (vs->ph >= 1.0f) vs->ph -= 1.0f;
        vs->ph_ch1 += dt * (1.0f + ch_det);
        if (vs->ph_ch1 >= 1.0f) vs->ph_ch1 -= 1.0f;
        vs->ph_ch2 += dt * (1.0f - ch_det);
        if (vs->ph_ch2 >= 1.0f) vs->ph_ch2 -= 1.0f;
        vs->ph_oct += dt * 0.5f;
        if (vs->ph_oct >= 1.0f) vs->ph_oct -= 1.0f;
        vs->sub_ph += 0.5f * dt;
        if (vs->sub_ph >= 1.0f) vs->sub_ph -= 1.0f;
        vs->rob_ph += rob_dt;
        if (vs->rob_ph >= 1.0f) vs->rob_ph -= 1.0f;

        if (vs->ph < prev_ph) {
            vs->fof_e1 = 1.0f;
            vs->fof_e2 = 1.0f;
            vs->fof_p1 = 0.0f;
            vs->fof_p2 = 0.0f;
        }
        vs->fof_p1 += fof_dt1;
        if (vs->fof_p1 >= 1.0f) vs->fof_p1 -= 1.0f;
        vs->fof_p2 += fof_dt2;
        if (vs->fof_p2 >= 1.0f) vs->fof_p2 -= 1.0f;
        vs->fof_e1 *= 0.9924f;
        vs->fof_e2 *= 0.9852f;

        float oq_cur   = ul_tpt_smooth_step(&vs->sm_oq, reg_oq, g_sm);
        float tilt_cur = ul_tpt_smooth_step(&vs->sm_tilt, reg_tilt_hz, g_sm);
        float te = vxp2_clampf(oq_cur, 0.25f, 0.88f);
        float tp = te * 0.65f;
        float ta = vxp2_clampf(reg_ta, 0.002f, 0.96f - te);
        float tilt_g = vxp2_clampf(1.0f - fm_expf(-FM_TWO_PI * tilt_cur * inv_fs), 0.02f, 0.85f);

        float e0 = vxp2_lf_pulse(vs->ph, dt, tp, te, ta);
        float e_side = 0.0f;
        if (choir01 > 0.01f) {
            float e1 = vxp2_lf_pulse(vs->ph_ch1, dt, tp, te, ta);
            float e2 = vxp2_lf_pulse(vs->ph_ch2, dt, tp, te, ta);
            float ch_m = 0.5f * (e1 + e2);
            e0 = e0 + choir01 * 0.72f * (ch_m - e0);
            e_side = (e1 - e2) * choir01 * 0.5f;
        }
        if (cfg->poly_mode == VXP2_POLY_SATB_OCT) {
            /* Keep consistent musical sub-octave (0.5x), fading smoothly below C3 (48) — never flip +1 OCT mid-keyboard */
            float sub_g = (v->note < 40u) ? 0.0f : (v->note < 48u ? ((float)(v->note - 40u) * (1.0f / 8.0f)) : 1.0f);
            if (sub_g > 0.001f) {
                float eo = vxp2_lf_pulse(vs->ph_oct, dt * 0.5f, tp, te, ta * 1.25f) * sub_g;
                e0 += 0.22f * eo;
                e_side += (((vi & 1u) ? 0.14f : -0.14f) * eo);
            }
        }
        /* v5.28 Clean-room Khoomei / Kargyraa overtone singing (zero GPLv3/AGPL code):
         * Integer-locked overtone whistle H2..H13 + Kargyraa f0/2,f0/3 subharmonic + ModW/XYZ Y control. */
        if (eff_nasal > 0.45f && fshft_p != 64) {
            float mw_y = (float)t->mw * (1.0f / 127.0f);
            float ot_sel = (fshft_p > 64)
                ? (2.0f + (float)(fshft_p - 64) * (11.0f / 63.0f) + mw_y * 3.0f)
                : (0.5f + (float)fshft_p * (0.5f / 64.0f));
            /* Quantize whistle partial to exact integer harmonic H2..H13 (Khoomei throat lock!) */
            float d_mul = (fshft_p > 64) ? (float)((int32_t)(ot_sel + 0.5f)) : ot_sel;
            if (fshft_p > 64 && d_mul > 13.0f) d_mul = 13.0f;
            float ot_dt = dt * d_mul;
            if (ot_dt < 0.42f) {
                vs->ot_ph += ot_dt;
                if (vs->ot_ph >= 1.0f) vs->ot_ph -= fm_floorf(vs->ot_ph);
                float q_w = (fshft_p > 64) ? (0.48f + 0.34f * mw_y) : 0.42f;
                float e_b = fm_sin_turns(vs->ot_ph) * (eff_nasal - 0.42f) * q_w;
                if (eff_tract == VXT_BASS || eff_tract == VXT_BARITN || eff_tract == VXT_MONSTR) {
                    /* Kargyraa false-vocal-fold undertone f0/2 + subtle f0/3 resonance */
                    float sub_k = 0.24f * fm_sin_turns(vs->sub_ph) + 0.12f * fm_sin_turns(vs->sub_ph * (2.0f / 3.0f));
                    e_b += sub_k * (eff_nasal - 0.42f);
                }
                e0 += e_b;
                e_side += ((vi & 1u) ? 0.28f : -0.28f) * e_b;
            }
        }

        vs->tilt_lp += (e0 - vs->tilt_lp) * tilt_g;
        vs->ch_lp   += (e_side - vs->ch_lp) * tilt_g;
        float glot = vs->tilt_lp;

        if (eff_tract == VXT_ROBT) {
            float sq = (vs->ph < 0.28f) ? 0.72f : -0.28f;
            float rm = sq * fm_sin_turns(vs->rob_ph);
            glot = 0.30f * glot + 0.45f * sq + 0.25f * rm;
        } else if (eff_tract == VXT_CYBG) {
            float saw = 1.0f - 2.0f * vs->ph;
            float rm = saw * fm_sin_turns(vs->rob_ph);
            glot = 0.45f * glot + 0.25f * saw + 0.40f * rm;
        } else if (eff_tract == VXT_MONSTR) {
            float diplo = fm_sin_turns(vs->sub_ph) * (0.5f + 0.25f * fm_sin_turns(vs->rob_ph));
            glot = fm_asym_tanh_adaa1(glot * 1.35f + diplo * (0.28f + 0.35f * (float)growl_p * (1.0f / 127.0f)),
                                      0.20f, &vs->fry_x1, &vs->fry_F1);
        }

        if (reg_fry > 0.001f || growl_p > 0) {
            float fry_amt = reg_fry > 0.0f ? reg_fry : ((float)growl_p * (0.65f / 127.0f));
            float sub_lf = vxp2_lf_pulse(vs->sub_ph, 0.5f * dt, 0.42f, 0.64f, 0.04f);
            float creak_mod = 0.65f + 0.35f * fm_sin_turns(vs->sub_ph);
            float combined = glot * creak_mod + fry_amt * 0.48f * sub_lf;
            glot = fm_asym_tanh_adaa1(combined * (1.0f + 0.85f * fry_amt), 0.18f * fry_amt, &vs->fry_x1, &vs->fry_F1) * 0.85f;
        }

        float voi_g = gv;
        float nz_w = vxp2_bipo(&vs->rng);
        vs->pink0 = 0.99765f * vs->pink0 + nz_w * 0.0990460f;
        vs->pink1 = 0.96300f * vs->pink1 + nz_w * 0.2965164f;
        vs->pink2 = 0.57000f * vs->pink2 + nz_w * 1.0526913f;
        float nz_pink = (vs->pink0 + vs->pink1 + vs->pink2 + nz_w * 0.1848f) * 0.24f;
        vs->br_lp += (nz_w - vs->br_lp) * 0.35f;

        float cons_tract_inj = 0.0f;
        float sib_post_inj = 0.0f;
        float nasal_mul = eff_nasal;
        float voice_bar_lp = 0.0f;

        if (artic != VXP2_ARTIC_NONE && samp_el < cons_dur) {
            float c_str = 0.45f + 0.55f * cons01;
            if (artic == VXP2_ARTIC_NASAL) {
                float w_n = (1.0f - u_cons);
                nasal_mul = vxp2_clampf(eff_nasal + 0.85f * w_n, 0.0f, 1.0f);
            } else if (artic == VXP2_ARTIC_LIQUID) {
                voi_g *= (0.78f + 0.22f * u_cons);
            } else if (artic == VXP2_ARTIC_SIB) {
                float env_s = fm_sin_turns(0.5f * u_cons);
                float lp1, bp1, lp2, bp2;
                vxp2_svf_step(nz_w, sib1_a1, sib1_a2, sib1_a3, &vs->sib_s1, &vs->sib_s2, &lp1, &bp1);
                vxp2_svf_step(nz_w, sib2_a1, sib2_a2, sib2_a3, &vs->sib2_s1, &vs->sib2_s2, &lp2, &bp2);
                sib_post_inj = (bp1 * sib1_k * 0.65f + bp2 * sib2_k * 0.35f) * env_s * c_str * 0.42f;
                voi_g *= vxp2_clampf((u_cons - 0.35f) / 0.65f, 0.0f, 1.0f);
            } else if (artic == VXP2_ARTIC_UNV_PLOS) {
                if (u_cons < 0.15f) {
                    voi_g = 0.0f;
                } else if (u_cons < 0.32f) {
                    float b_u = (u_cons - 0.15f) / 0.17f;
                    float lp1, bp1, lp2, bp2;
                    vxp2_svf_step(nz_w, sib1_a1, sib1_a2, sib1_a3, &vs->sib_s1, &vs->sib_s2, &lp1, &bp1);
                    vxp2_svf_step(nz_w, sib2_a1, sib2_a2, sib2_a3, &vs->sib2_s1, &vs->sib2_s2, &lp2, &bp2);
                    cons_tract_inj = (bp1 * sib1_k * 0.6f + bp2 * sib2_k * 0.4f) * (1.0f - b_u) * c_str * 1.85f;
                    voi_g = 0.0f;
                } else {
                    float vot_u = (u_cons - 0.32f) / 0.68f;
                    cons_tract_inj = nz_pink * (1.0f - vot_u) * c_str * 0.85f;
                    voi_g *= vot_u;
                }
            } else if (artic == VXP2_ARTIC_VOI_PLOS) {
                if (u_cons < 0.35f) {
                    voice_bar_lp = 1.0f - u_cons * 2.5f;
                } else if (u_cons < 0.52f) {
                    float b_u = (u_cons - 0.35f) / 0.17f;
                    float lp1, bp1;
                    vxp2_svf_step(nz_w, sib2_a1, sib2_a2, sib2_a3, &vs->sib2_s1, &vs->sib2_s2, &lp1, &bp1);
                    cons_tract_inj = bp1 * sib2_k * (1.0f - b_u) * c_str * 0.95f;
                }
            } else if (artic == VXP2_ARTIC_BREATHY) {
                cons_tract_inj = nz_pink * (1.0f - u_cons) * c_str * 0.80f;
                voi_g *= (0.35f + 0.65f * u_cons);
            }
        }

        float glot_open = (vs->ph < te) ? fm_sin_turns(0.5f * (vs->ph / te)) : 0.0f;
        float asp = nz_pink * asp_base * (0.35f + 0.95f * glot_open);
        if (eff_tract == VXT_SPECTR)
            asp += (nz_w - vs->br_lp) * (0.04f + 0.08f * cons01);

        float x_in = glot * voi_g + asp + cons_tract_inj;
        if (voice_bar_lp > 0.01f)
            x_in *= (1.0f - 0.65f * voice_bar_lp);

        /* v5.28: 4-lane SIMD formant output mix (F0..F3 + F4 tail) */
        float form_sum = 0.0f, form_side = 0.0f;
        FL_ALIGN16 float fw_a[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        FL_ALIGN16 static const float FS_PAN[4] = { 0.0f, -0.22f, 0.22f, -0.35f };
        for (k = 0u; k < 5u; k++) {
            float flp, fbp;
            vxp2_svf_step(x_in, fa1[k], fa2[k], fa3[k], &vs->s1[k], &vs->s2[k], &flp, &fbp);
            float bp_norm = fbp * fkq[k];
            if (k == 0u && nasal_mul > 0.0f)
                bp_norm *= (1.0f - 0.26f * nasal_mul);
            if (k == 2u && artic == VXP2_ARTIC_LIQUID && samp_el < cons_dur)
                bp_norm *= (0.45f + 0.55f * u_cons);
            float fw = bp_norm * f_w[k];
            if (k < 4u) fw_a[k] = fw;
            else form_sum += fw;
        }
        {
            fl_f32x4_t v_fw = fl_vload4(fw_a);
            form_sum += fl_vhsum4(v_fw);
            form_side = fl_vhsum4(fl_vmul4(v_fw, fl_vload4(FS_PAN)));
        }

        /* v5.25: Smooth raised-cosine onset skirt on FOF grains + Nyquist guard on SPECTRAL */
        float fof_sk = (vs->fof_e1 > 0.90f) ? (1.0f - (vs->fof_e1 - 0.90f) * 10.0f) : 1.0f;
        float fof1 = fm_sin_turns(vs->fof_p1) * vs->fof_e1 * fof_sk * 0.16f;
        float fof2 = fm_sin_turns(vs->fof_p2) * vs->fof_e2 * fof_sk * 0.09f;
        float fof_mix = (fof1 + fof2) * voi_g;
        if (eff_tract == VXT_BARITN || eff_tract == VXT_CONTRL)
            fof_mix += fof1 * 0.45f * voi_g;
        else if (eff_tract == VXT_SPECTR && fof_dt2 < 0.22f)
            fof_mix += fm_sin_turns(vs->fof_p2 * 2.0f) * vs->fof_e2 * fof_sk * (0.5f + 0.5f * fm_sin_turns(vs->rob_ph)) * 0.14f * voi_g;

        float nas_out = 0.0f;
        if (nasal_mul > 0.005f) {
            float nlp, nbp;
            vxp2_svf_step(x_in, nas_a1, nas_a2, nas_a3, &vs->nas_s1, &vs->nas_s2, &nlp, &nbp);
            nas_out = nbp * nas_k * nasal_mul * 0.48f;
        }

        float y_post = (form_sum * 0.56f + fof_mix * 0.36f + nas_out + sib_post_inj) * reg_gain;

        vs->rms_env += 0.00120f * (y_post * y_post - vs->rms_env);
        float rms_cur = fm_sqrtf(vs->rms_env > 1e-6f ? vs->rms_env : 1e-6f);
        /* v5.25: Cap AGC at 2.6x with higher noise floor to stop aspiration hiss pumping (+14 -> +8 dB max) */
        float norm_g = vxp2_clampf(0.39f / (0.065f + rms_cur), 0.72f, 2.60f);
        float y_mono = y_post * norm_g;

        float side_v = ((vi & 1u) ? -form_side : form_side) * 0.16f * (0.25f + 0.75f * choir01);
        if (choir01 > 0.01f) {
            float clp, cbp;
            vxp2_svf_step(vs->ch_lp * voi_g, ch_a1, ch_a2, ch_a3, &vs->ch_s1, &vs->ch_s2, &clp, &cbp);
            side_v += cbp * ch_k * 0.35f;
        }
        side_v *= norm_g * 0.48f;

        float dc_y = y_mono - vs->dc_x + 0.9915f * vs->dc_y;
        vs->dc_x = y_mono;
        vs->dc_y = dc_y;

        float in_l = dc_y * pan_l + side_v;
        float in_r = dc_y * pan_r - side_v;

        float sat_l = fm_tanh_adaa1(in_l * 1.60f, &vs->adaa_l_x1, &vs->adaa_l_F1) * 0.54f;
        float sat_r = fm_tanh_adaa1(in_r * 1.60f, &vs->adaa_r_x1, &vs->adaa_r_F1) * 0.54f;

        float amp = (a0 + da * (float)i) * voice_sc;
        out_l[i] += vxp2_clampf(sat_l * amp, -0.92f, 0.92f);
        out_r[i] += vxp2_clampf(sat_r * amp, -0.92f, 0.92f);
    }

    for (k = 0u; k < 5u; k++) {
        vs->prev_f[k] = f_hz[k];
        vs->prev_k[k] = bw_hz[k];
        vs->prev_w[k] = f_w[k];
        vs->s1[k] = vxp2_flushf(vs->s1[k]);
        vs->s2[k] = vxp2_flushf(vs->s2[k]);
    }
    vs->nas_s1  = vxp2_flushf(vs->nas_s1);  vs->nas_s2  = vxp2_flushf(vs->nas_s2);
    vs->sib_s1  = vxp2_flushf(vs->sib_s1);  vs->sib_s2  = vxp2_flushf(vs->sib_s2);
    vs->sib2_s1 = vxp2_flushf(vs->sib2_s1); vs->sib2_s2 = vxp2_flushf(vs->sib2_s2);
    vs->ch_s1   = vxp2_flushf(vs->ch_s1);   vs->ch_s2   = vxp2_flushf(vs->ch_s2);
    vs->ch_lp   = vxp2_flushf(vs->ch_lp);
    vs->tilt_lp = vxp2_flushf(vs->tilt_lp);
    vs->br_lp   = vxp2_flushf(vs->br_lp);
    vs->pink0   = vxp2_flushf(vs->pink0);
    vs->pink1   = vxp2_flushf(vs->pink1);
    vs->pink2   = vxp2_flushf(vs->pink2);
    vs->dc_x    = vxp2_flushf(vs->dc_x);
    vs->dc_y    = vxp2_flushf(vs->dc_y);
}

#endif /* !defined(__PI32V2__) */

/* ============================================================================
 * Note-On & Legacy Fixed-Point Renderer
 * ============================================================================ */

static void vxp_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= VXP_POLY)
        return;

    vxp2_lazy_preset_sync(t, ti);

    vxp_vst_t *st = &vxp_vst[ti][vi];
    uint32_t k;
    for (k = 0; k < 5u; k++)
        st->s1[k] = st->s2[k] = 0;
    st->nas_s1 = st->nas_s2 = 0;
    st->choir_s1 = st->choir_s2 = st->choir_lp = 0;
    st->svf_primed = 0u;
    st->fof_e1 = st->fof_e2 = 32767;
    st->fof_p1 = st->fof_p2 = 0u;
    st->dip_q12 = t->p[P_E2] ? 4096 : 0;
    st->cons_env = t->p[P_E5] * 256;
    st->br_lp = 0;
    st->rng = (v->age * 1664525u) ^ ((uint32_t)v->note * 2654435761u) ^ 0x55AA1357u;
    if (!v->env && !v->env_out) {
        v->ph[0] = v->ph[1] = v->ph[2] = 0u;
        v->s[0] = 0;
        v->s[1] = 0;
    }
#if !defined(__PI32V2__)
    vxp2_init_voice(t, v, &vxp2_vst[ti][vi], ti, vi);
#endif
}

static void vxp_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= VXP_POLY)
        return;
    vxp_vst_t *st = &vxp_vst[ti][vi];

    int tract = clamp(t->p[P_E0], 0, VXT_N - 1);
    int32_t vow_base = clamp(t->p[P_E1] + ((m->shape >> 8) - 64), 0, 127);
    int32_t glide_p = clamp(t->p[P_E2], 0, 127);
    int32_t nasal = clamp(t->p[P_E3], 0, 127);
    int32_t fshft = clamp(t->p[P_E4] + ((m->cutoff >> 8) - 64) / 2, 0, 127);
    int32_t cons_p = clamp(t->p[P_E5], 0, 127);
    int32_t growl = clamp(t->p[P_E6], 0, 127);
    int32_t choir = clamp(t->p[P_E7], 0, 127);

    if (st->dip_q12 > 0) {
        int32_t d = 127 - glide_p;
        int32_t step = 8 + ((d * d) >> 5);
        st->dip_q12 = st->dip_q12 > step ? st->dip_q12 - step : 0;
    }
    int32_t dip_off = (st->dip_q12 * (12 + (glide_p * 44 >> 7))) >> 12;
    int32_t vpos = clamp(vow_base + (vow_base > 64 ? -dip_off : dip_off), 0, 127);

    int32_t v_q8 = (vpos * (7 << 8)) / 127;
    uint32_t idx0 = (uint32_t)clamp(v_q8 >> 8, 0, 6);
    int32_t frac = v_q8 & 255;

    uint32_t tract_scl = VXP_TRACT_SCL[tract];
    uint32_t shft_q8 = 160u + ((uint32_t)fshft * 192u) / 127u;
    uint32_t total_scl = (tract_scl * shft_q8) >> 8;
    int32_t bw_scl = (int32_t)VXP_TRACT_BW[tract];
    int32_t f0_hz = (int32_t)(((uint64_t)m->inc * (uint32_t)FS) >> 32);

    int32_t fa1[5], fa2[5], fa3[5], fkq[5];
    int32_t f_hz_tab[2] = { 500, 1200 };
    uint32_t k, i;
    for (k = 0; k < 5u; k++) {
        int32_t f_hz = ((int32_t)VXP_F[idx0][k] * (256 - frac) + (int32_t)VXP_F[idx0 + 1u][k] * frac) >> 8;
        int32_t scaled_hz = clamp((f_hz * (int32_t)total_scl) >> 8, 160, (int32_t)(FS / 2 - 600));
        if (k == 0u && scaled_hz < f0_hz + (f0_hz >> 4))
            scaled_hz = clamp(f0_hz + (f0_hz >> 4), 160, (int32_t)(FS / 2 - 600));
        if (k < 2u) f_hz_tab[k] = scaled_hz;
        int32_t bw_hz = clamp(((int32_t)VXP_BASE_BW[k] * bw_scl) >> 8, 28, 600);
        vxp_svf_coef(scaled_hz, bw_hz, &fa1[k], &fa2[k], &fa3[k], &fkq[k]);
    }
    int32_t na1, na2, na3, nkq;
    int32_t eff_nasal = (tract == VXT_MONSTR) ? clamp(nasal + 44, 0, 127) : nasal;
    vxp_svf_coef((tract == VXT_MONSTR) ? 185 : 275, (tract == VXT_MONSTR) ? 95 : 75, &na1, &na2, &na3, &nkq);

    uint32_t fof_inc1 = (uint32_t)(((uint64_t)(uint32_t)f_hz_tab[0] << 32) / FS);
    uint32_t fof_inc2 = (uint32_t)(((uint64_t)(uint32_t)f_hz_tab[1] << 32) / FS);

    int32_t effort_q8 = ((int32_t)v->vel * 160 + ((m->envq15 * 96) >> 15)) >> 7;
    int32_t oq = (int32_t)VXP_TRACT_OQ[tract] - growl * 55 - ((effort_q8 - 128) * 28);
    oq = clamp(oq, 18000, 52000);
    int32_t ta_q16 = clamp(6200 - effort_q8 * 22 + cons_p * 34 - growl * 16, 256, 11000);
    if (tract == VXT_ROBT || tract == VXT_CYBG)
        ta_q16 = 256;
    else if (tract == VXT_SPECTR)
        ta_q16 = clamp(ta_q16 + 2400, 1200, 12000);
    uint32_t te = (uint32_t)oq << 16;
    uint32_t ta = (uint32_t)ta_q16 << 16;
    if (te + ta > 0xFA000000u)
        ta = 0xFA000000u - te;
    uint32_t tp = (te >> 8) * 166u;
    int32_t rp = (int32_t)((1u << 30) / ((tp >> 16) | 1u));
    int32_t rn = (int32_t)((1u << 30) / (((te - tp) >> 16) | 1u));
    int32_t tilt = (tract == VXT_ROBT || tract == VXT_CYBG) ? 12800
                 : (tract == VXT_MONSTR) ? clamp(3600 + growl * 56 + (fshft - 64) * 20, 2200, 12000)
                 : (tract == VXT_SPECTR) ? clamp(1500 + (fshft - 64) * 18, 1000, 6800)
                 : clamp(2000 + growl * 52 + (fshft - 64) * 20 + (cons_p > 40 ? (cons_p - 40) * 16 : 0), 1400, 11200);
    int32_t gv = cons_p >= 112 ? 0
               : (cons_p > 76 ? clamp(32767 - (cons_p - 76) * (cons_p - 76) * 26, 0, 32767) : 32767);
    int32_t lp = clamp(v->s[0], -32768, 32768);
    uint32_t rob_ph = (uint32_t)v->s[1];
    uint32_t rob_inc = (tract == VXT_ROBT)   ? (uint32_t)(((uint64_t)96u << 32) / FS)
                     : (tract == VXT_MONSTR) ? (uint32_t)(((uint64_t)34u << 32) / FS)
                     : (tract == VXT_SPECTR) ? (uint32_t)(((uint64_t)4u  << 32) / FS)
                     : (uint32_t)(((uint64_t)210u << 32) / FS);

    uint32_t vib_inc = (uint32_t)(520000 + choir * 2400);
    int32_t det1 = 2 + ((choir * 28) >> 7);
    int32_t *vside = ul_voice_side_ptr();
    uint32_t inv_n_q15 = n ? (32768u / n) : 32768u;
    if (!st->svf_primed) {
        for (k = 0; k < 5u; k++) {
            st->prev_a1[k] = fa1[k];
            st->prev_a2[k] = fa2[k];
            st->prev_a3[k] = fa3[k];
            st->prev_kq[k] = fkq[k];
        }
        st->svf_primed = 1u;
    }

    for (i = 0; i < n; i++) {
        int32_t t_sm = (int32_t)(((i + 1u) * inv_n_q15));
        if (t_sm > 32768) t_sm = 32768;
        st->vib_ph += vib_inc;
        int32_t vsin = sine_i(st->vib_ph);
        int32_t vmod_d = (vsin * choir) >> 12;
        uint32_t inc = (uint32_t)clamp((int32_t)m->inc + ((int32_t)(m->inc >> 8) * vmod_d >> 6), 1024, 1 << 30);

        uint32_t prev_ph = v->ph[0];
        v->ph[0] += inc;
        v->ph[1] += inc + (uint32_t)((int32_t)(inc >> 11) * det1);
        v->ph[2] += inc - (uint32_t)((int32_t)(inc >> 11) * det1);
        st->sub_ph += (inc >> 1);
        rob_ph += rob_inc;

        if (v->ph[0] < prev_ph) {
            st->fof_e1 = 32767;
            st->fof_e2 = 32767;
            st->fof_p1 = 0u;
            st->fof_p2 = 0u;
        }
        st->fof_p1 += fof_inc1;
        st->fof_p2 += fof_inc2;
        st->fof_e1 = (st->fof_e1 * 16260) >> 14;
        st->fof_e2 = (st->fof_e2 * 16140) >> 14;

        int32_t e0 = vxp_glottal_pulse(v->ph[0], inc, te, tp, ta, rp, rn);
        int32_t e_side = 0;
        if (choir > 0) {
            int32_t e1 = vxp_glottal_pulse(v->ph[1], inc, te, tp, ta, rp, rn);
            int32_t e2 = vxp_glottal_pulse(v->ph[2], inc, te, tp, ta, rp, rn);
            int32_t ch_mix = (e1 + e2) >> 1;
            e0 = ((e0 * (256 - choir)) + (ch_mix * choir)) >> 8;
            e_side = ((e1 - e2) * choir) >> 8;
        }
        lp += ((e0 - lp) * tilt) >> 14;
        st->choir_lp += ((e_side - st->choir_lp) * tilt) >> 14;
        int32_t glot = lp;
        if (tract == VXT_ROBT) {
            int32_t buzz = osc_pulse(v->ph[0], inc, 0x48000000u);
            int32_t rmod = (buzz * sine_i(rob_ph)) >> 15;
            glot = (glot >> 2) + (buzz >> 1) + (rmod >> 2);
        } else if (tract == VXT_CYBG) {
            int32_t saw = osc_saw(v->ph[0], inc);
            int32_t rmod = (saw * sine_i(rob_ph)) >> 15;
            glot = (glot >> 1) + (saw >> 2) + (rmod >> 1);
        } else if (tract == VXT_MONSTR) {
            glot = glot > 0 ? glot + (glot >> 2) : (glot * 3) >> 2;
            int32_t diplo = (sine_i(st->sub_ph) * (16384 + (sine_i(rob_ph) >> 1))) >> 15;
            glot = clamp(glot + ((diplo * (56 + growl)) >> 8), -48000, 48000);
        }
        glot = (glot * gv) >> 15;

        if (growl > 0) {
            int32_t sub = (osc_saw(st->sub_ph, inc >> 1) * 3) >> 2;
            glot += (sub * ((tract == VXT_MONSTR) ? (growl + 32) : growl)) >> 8;
        }
        int32_t raw_nz = (int32_t)(vxp_rng(&st->rng) & 0xFFFFu) - 32768;
        st->br_lp += (raw_nz - st->br_lp) >> 1;
        if (st->cons_env > 16) {
            st->cons_env = (st->cons_env * 16180) >> 14;
            glot += (raw_nz * st->cons_env) >> 14;
        }
        if (cons_p > 12) {
            int32_t br_lvl = cons_p <= 80 ? (cons_p - 12) : (68 + (cons_p - 80) * 8);
            if (!gv)
                br_lvl = 1450 + (cons_p - 112) * 35;
            glot += (st->br_lp * br_lvl) >> 9;
        }
        if (tract == VXT_SPECTR) {
            int32_t air_nz = raw_nz - st->br_lp;
            glot += (air_nz * (24 + (cons_p >> 1))) >> 9;
        }

        int32_t form_sum = 0, form_side = 0;
        static const int32_t F_WT[5] = { 13, 10, 7, 3, 1 };
        int32_t x_in = glot >> 2;
        for (k = 0; k < 5u; k++) {
            int32_t a1 = st->prev_a1[k] + (((fa1[k] - st->prev_a1[k]) * t_sm) >> 15);
            int32_t a2 = st->prev_a2[k] + (((fa2[k] - st->prev_a2[k]) * t_sm) >> 15);
            int32_t a3 = st->prev_a3[k] + (((fa3[k] - st->prev_a3[k]) * t_sm) >> 15);
            int32_t kq = st->prev_kq[k] + (((fkq[k] - st->prev_kq[k]) * t_sm) >> 15);
            int32_t v3 = x_in - st->s2[k];
            int32_t v1 = (a1 * st->s1[k] + a2 * v3) >> 13;
            int32_t v2 = st->s2[k] + ((a2 * st->s1[k] + a3 * v3) >> 13);
            st->s1[k] = clamp(2 * v1 - st->s1[k], -160000, 160000);
            st->s2[k] = clamp(2 * v2 - st->s2[k], -160000, 160000);
            int32_t bp = (v1 * kq) >> 12;
            if (k == 0u && eff_nasal > 0)
                bp = (bp * (256 - ((eff_nasal * 96) >> 7))) >> 8;
            int32_t fw = (bp * F_WT[k]) >> 4;
            form_sum += fw;
            if (k == 1u) form_side -= fw >> 2;
            else if (k == 2u) form_side += fw >> 2;
            else if (k == 3u) form_side -= fw >> 1;
        }

        int32_t fof1 = (sine_i(st->fof_p1) * st->fof_e1) >> 17;
        int32_t fof2 = (sine_i(st->fof_p2) * st->fof_e2) >> 18;
        int32_t fof_mix = (((fof1 + fof2) >> 1) * gv) >> 15;
        if (tract == VXT_BARITN)
            fof_mix += (fof1 * gv) >> 17;
        else if (tract == VXT_CONTRL)
            fof_mix += (fof1 * gv) >> 18;
        else if (tract == VXT_SPECTR) {
            int32_t shim = (sine_i(rob_ph) + 32768) >> 1;
            int32_t fof_hi = (sine_i(st->fof_p2 * 2u) * st->fof_e2) >> 18;
            fof_mix += (((fof_hi * shim) >> 15) * gv) >> 15;
        }
        int32_t out_v = form_sum + fof_mix;

        int32_t side_v = ((vi & 1u) ? -form_side : form_side);
        if (choir > 0) {
            int32_t cx = (st->choir_lp * gv) >> 17;
            int32_t cv3 = cx - st->choir_s2;
            int32_t cv1 = (fa1[1] * st->choir_s1 + fa2[1] * cv3) >> 13;
            int32_t cv2 = st->choir_s2 + ((fa2[1] * st->choir_s1 + fa3[1] * cv3) >> 13);
            st->choir_s1 = clamp(2 * cv1 - st->choir_s1, -160000, 160000);
            st->choir_s2 = clamp(2 * cv2 - st->choir_s2, -160000, 160000);
            side_v += ((cv1 * fkq[1]) >> 12);
        }

        if (eff_nasal > 0) {
            int32_t nv3 = x_in - st->nas_s2;
            int32_t nv1 = (na1 * st->nas_s1 + na2 * nv3) >> 13;
            int32_t nv2 = st->nas_s2 + ((na2 * st->nas_s1 + na3 * nv3) >> 13);
            st->nas_s1 = clamp(2 * nv1 - st->nas_s1, -160000, 160000);
            st->nas_s2 = clamp(2 * nv2 - st->nas_s2, -160000, 160000);
            out_v += (((nv1 * nkq) >> 12) * eff_nasal) >> 7;
        }
        out_v = soft_knee((out_v * 11) >> 2, 19000);
        side_v = soft_knee((side_v * (6 + (choir >> 4))) >> 2, 19000);
        out[i] += voice_amp(out_v, m, i) << 1;
        vside[i] = voice_amp(side_v, m, i) << 1;
    }
    for (k = 0; k < 5u; k++) {
        st->prev_a1[k] = fa1[k];
        st->prev_a2[k] = fa2[k];
        st->prev_a3[k] = fa3[k];
        st->prev_kq[k] = fkq[k];
    }
    ul_voice_side_commit();
    v->s[0] = lp;
    v->s[1] = (int32_t)rob_ph;
}

static const engine_t ENG_VOXPRO = {
    .name = "VOX PRO",
    .page_title = {"FORMANT", "VOCAL PRO"},
    .edit = {
        {"TRACT", F_ENUM, 0, VXT_N - 1, VXT_ALTO, N_VXP_TRACT, 0},
        {"VOWEL", F_PCT,  0, 127, 16, 0, 0},
        {"GLIDE", F_PCT,  0, 127, 12, 0, 0},
        {"NASAL", F_PCT,  0, 127, 18, 0, 0},
        {"FSHFT", F_PCT,  0, 127, 64, 0, 0},
        {"CONS",  F_PCT,  0, 127, 16, 0, 0},
        {"GROWL", F_PCT,  0, 127,  0, 0, 0},
        {"CHOIR", F_PCT,  0, 127, 32, 0, 0},
    },
    .presets = VOXPRO_PRESETS,
    .npresets = NELEM(VOXPRO_PRESETS),
    .knob = {P_E1, P_E4, P_E2, P_E7},
    .poly = VXP_POLY,
    .keep = 0,
    .note_on = vxp_note_on,
    .render = vxp_render,
    .mem = 0u,
};

#endif /* UNLEASHED_ENG_VOXPRO_C */
