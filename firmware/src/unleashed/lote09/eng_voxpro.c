/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Engine #52 VOX PRO v2 (T2-A) — Thin Felucca adapter delegating pure C11 float32 DSP
 * to firmware/src/fl_orig/kernels/voxpro_kernel.h. */
#ifndef UNLEASHED_ENG_VOXPRO_C
#define UNLEASHED_ENG_VOXPRO_C

#include "ul_voxpro_state.h"
#include "../ul_dsp_compat.h"
#include "../../fl_orig/kernels/voxpro_kernel.h"

#define VXP_POLY FL_VXP_POLY

enum {
    VXT_SOPR = FL_VXT_SOPR, VXT_ALTO = FL_VXT_ALTO, VXT_TENR = FL_VXT_TENR,
    VXT_BASS = FL_VXT_BASS, VXT_CHLD = FL_VXT_CHLD, VXT_ROBT = FL_VXT_ROBT,
    VXT_CYBG = FL_VXT_CYBG, VXT_BARITN = FL_VXT_BARITN, VXT_CONTRL = FL_VXT_CONTRL,
    VXT_MONSTR = FL_VXT_MONSTR, VXT_SPECTR = FL_VXT_SPECTR,
    VXT_N = FL_VXT_N
};
static const char *const N_VXP_TRACT[VXT_N] = {
    "SOPRAN", "ALTO", "TENOR", "BASS", "CHILD", "ROBOT", "CYBRG",
    "BARITN", "CONTRL", "MONSTR", "SPECTR"
};

#define VXP_F         FL_VXP_F
#define VXP_TRACT_SCL FL_VXP_TRACT_SCL
#define VXP_TRACT_BW  FL_VXP_TRACT_BW
#define VXP_TRACT_OQ  FL_VXP_TRACT_OQ
#define VXP_BASE_BW   FL_VXP_BASE_BW

static inline uint32_t vxp_rng(uint32_t *s)
{
    return fl_vxp_rng(s);
}

/* ============================================================================
 * Presets: Indices 0..41 preserved + 32 VOX PRO v2 (42..73) + 8 v3 (74..81) = 82 Total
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
    {"OPERA SOPRANO",  {VXT_SOPR,   8, 18,  6, 70, 14,  0, 48}, {18, 88, 120, 58}, 20, 0, FX(0, 14, 22, 64), PAT(4)},
    {"OPERA TENOR",  {VXT_TENR,   4, 20,  8, 66, 16,  4, 42}, {16, 86, 120, 54}, 22, 0, FX(0, 12, 20, 60), PAT(4)},
    {"OPERA BARITONE",  {VXT_BARITN,72, 16, 12, 62, 16,  8, 38}, {20, 88, 120, 56}, 18, 0, FX(0, 12, 18, 58), PAT(4)},
    {"OPERA BASS",  {VXT_BASS,  76, 14, 16, 54, 14, 14, 34}, {22, 90, 120, 60}, 16, 0, FX(0, 10, 16, 62), PAT(8)},
    {"BEL CANTO",  {VXT_SOPR,  34, 26,  6, 68, 12,  0, 52}, {16, 86, 122, 56}, 20, 0, FX(0, 16, 24, 66), PAT(4)},

    {"CHEST BELT", {VXT_ALTO,   2, 14, 10, 64, 18, 12, 28}, { 6, 80, 118, 40}, 24, 0, FX(2, 10, 16, 42), PAT(3)},
    {"MIXED POP",  {VXT_TENR,  18, 22, 14, 66, 16,  4, 32}, { 8, 82, 116, 42}, 22, 0, FX(0, 14, 18, 44), PAT(4)},
    {"HEAD PURE",  {VXT_SOPR,  78, 18,  8, 68, 10,  0, 44}, {18, 88, 120, 54}, 16, 0, FX(0, 18, 22, 60), PAT(5)},
    {"FALSETTO AIR", {VXT_SOPR,  86, 20, 10, 72, 42,  0, 38}, {22, 90, 116, 60}, 14, 0, FX(0, 22, 28, 68), PAT(5)},
    {"VOCAL FRY",  {VXT_BARITN,12, 18, 18, 58, 20, 88, 18}, {10, 84, 114, 42}, 22, 1, FX(4,  8, 16, 40), PAT(8)},
    {"ROCK GRIT",  {VXT_TENR,  20, 24, 16, 66, 24, 94, 22}, { 4, 78, 118, 36}, 28, 1, FX(8, 10, 18, 38), PAT(4)},
    {"METAL GUTTURAL",  {VXT_MONSTR,96, 18, 34, 48, 32,116, 20}, { 4, 80, 114, 38}, 26, 1, FX(10, 8, 14, 36), PAT(8)},

    {"RNB MELISMA",  {VXT_ALTO,  12, 48, 16, 64, 18,  4, 46}, {10, 82, 114, 44}, 24, 1, FX(0, 18, 22, 48), PAT(4)},
    {"SOUL DIVA",  {VXT_CONTRL, 4, 36, 14, 66, 20, 10, 52}, {10, 84, 118, 48}, 24, 0, FX(0, 20, 22, 54), PAT(4)},
    {"GOSPEL SATB",{VXT_ALTO,   6, 30, 18, 66, 18,  6, 94}, {16, 88, 120, 56}, 20, 0, FX(0, 32, 22, 62), PAT(5)},
    {"FOLK BULGARIAN",  {VXT_SOPR,  32, 18, 74, 80, 22,  8, 56}, { 8, 84, 120, 44}, 22, 0, FX(0, 16, 20, 54), PAT(4)},
    {"JAZZ SCAT",  {VXT_TENR,  28, 62, 22, 66, 64,  6, 24}, { 2, 74,  96, 32}, 28, 0, FX(0, 12, 16, 38), PAT(6)},
    {"BLUEGRASS",   {VXT_TENR,  22, 26, 62, 74, 22,  8, 38}, { 8, 80, 114, 40}, 22, 0, FX(0, 14, 16, 42), PAT(3)},
    {"POP WHISPER",  {VXT_ALTO,  70, 28, 12, 70,114,  0, 58}, {24, 88, 112, 60}, 16, 0, FX(0, 26, 30, 68), PAT(5)},

    {"SATB CATHEDRAL",  {VXT_ALTO,  74, 18, 14, 62, 14,  0,104}, {40, 94, 122, 76}, 16, 0, FX(0, 36, 28, 82), PAT(5)},
    {"SATB MADRIGAL",  {VXT_ALTO,   8, 16, 16, 64, 16,  0, 78}, {24, 88, 120, 60}, 18, 0, FX(0, 24, 18, 64), PAT(5)},
    {"CHAMBER CHOIR",  {VXT_CONTRL,78, 16, 12, 62, 14,  0, 72}, {26, 90, 120, 62}, 16, 0, FX(0, 22, 18, 62), PAT(5)},
    {"NORDIC CHOIR",  {VXT_SOPR,  92, 24, 10, 70, 26,  0, 96}, {46, 96, 122, 82}, 14, 0, FX(0, 34, 34, 80), PAT(5)},
    {"GREGORIAN",  {VXT_BARITN,82, 14, 20, 54, 14, 12, 88}, {42, 94, 122, 76}, 14, 0, FX(0, 24, 26, 80), PAT(5)},
    {"CINEMA ETHEREAL",  {VXT_SOPR,  86, 38, 10, 72, 34,  0,114}, {52, 98, 124, 86}, 16, 0, FX(0, 42, 40, 86), PAT(5)},
    {"BOYS SATB",  {VXT_CHLD,  38, 20, 10, 76, 14,  0, 92}, {22, 88, 120, 62}, 18, 0, FX(0, 28, 22, 68), PAT(5)},
    {"DOO WOP",    {VXT_TENR,  80, 28, 18, 62, 24,  4, 68}, {12, 82, 114, 44}, 22, 0, FX(0, 20, 16, 48), PAT(6)},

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

static const ul_vxp2_cfg_t VXP2_PRESET_EXT[] = {
    /* 0..9 */
    {VXP2_REG_AUTO,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,      0,  0,  0,  0,  0},
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    VXP2_MEL_OUT_TRAILING_VIB,36, VXP2_POLY_SOLO,     28, 34, 64, 54, 24},
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     96, 48, 44, 38, 64},
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     76, 40, 38, 28, 56},
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     84, 36, 52, 32, 54},
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    VXP2_MEL_OUT_FALL_OFF,    48, VXP2_POLY_SOLO,     24, 28, 58, 48, 30},
    {VXP2_REG_FRY,      VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     16, 40, 36, 16, 20},
    {VXP2_REG_MIXED,    VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     16, 40, 40, 14, 18},
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,      0,  0,  0,  0,  0},
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     20,  0,  0,  0,  0},
    /* 10..19 */
    {VXP2_REG_MIXED,    VXP2_ARTIC_VOI_PLOS, VXP2_DIPH_OU,  VXP2_MEL_IN_SCOOP,    0,                        40, VXP2_POLY_SOLO,      0,  0,  0,  0,  0},
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_AU,  0,                    0,                        0,  VXP2_POLY_SOLO,      0,  0,  0,  0,  0},
    {VXP2_REG_FALSETTO, VXP2_ARTIC_BREATHY,  VXP2_DIPH_OFF, 0,                    VXP2_MEL_OUT_TRAILING_VIB,28, VXP2_POLY_SOLO,     64, 44, 48, 36, 48},
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_IA,  0,                    0,                        0,  VXP2_POLY_SOLO,     32, 24, 52, 34, 24},
    {VXP2_REG_MIXED,    VXP2_ARTIC_UNV_PLOS, VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     24,  0,  0,  0, 20},
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB_OCT, 102,52, 46, 42, 72},
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    0,                        36, VXP2_POLY_SATB,     94, 28, 62, 52, 68},
    {VXP2_REG_CHEST,    VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, VXP2_MEL_IN_GRACE_UP, 0,                        32, VXP2_POLY_SATB,     76, 16, 72, 26, 46},
    {VXP2_REG_FRY,      VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     86, 56, 36, 24, 58},
    {VXP2_REG_FALSETTO, VXP2_ARTIC_BREATHY,  VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB_OCT, 108,52, 48, 40, 74},
    /* 20..29 */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OI,  VXP2_MEL_IN_TURN,     VXP2_MEL_OUT_FLIP_UP,     60, VXP2_POLY_SOLO,     48, 22, 68, 56, 32},
    {VXP2_REG_CHEST,    VXP2_ARTIC_VOI_PLOS, VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     32, 26, 54, 32, 24},
    {VXP2_REG_CHEST,    VXP2_ARTIC_SIB,      VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,      0,  0,  0,  0,  0},
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    VXP2_MEL_OUT_TRAILING_VIB,32, VXP2_POLY_SOLO,      0, 32, 60, 48, 22},
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     74, 34, 54, 42, 48},
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_EI,  0,                    0,                        0,  VXP2_POLY_SATB,     86, 38, 50, 40, 56},
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    0,                        28, VXP2_POLY_SOLO,      0, 36, 54, 44, 24},
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    VXP2_MEL_OUT_TRAILING_VIB,34, VXP2_POLY_SOLO,     20, 34, 58, 52, 28},
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     20, 36, 54, 44, 24},
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     92, 44, 48, 40, 62},
    /* 30..41 */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     16, 40, 46, 38, 26},
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_TURN,     VXP2_MEL_OUT_TRAILING_VIB,42, VXP2_POLY_SOLO,     16, 26, 68, 58, 22},
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     84, 52, 42, 30, 60},
    {VXP2_REG_FALSETTO, VXP2_ARTIC_BREATHY,  VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     92, 48, 46, 38, 58},
    {VXP2_REG_FALSETTO, VXP2_ARTIC_BREATHY,  VXP2_DIPH_OFF, 0,                    VXP2_MEL_OUT_TRAILING_VIB,44, VXP2_POLY_SATB_OCT, 110,56, 44, 46, 76},
    {VXP2_REG_FRY,      VXP2_ARTIC_VOI_PLOS, VXP2_DIPH_OFF, 0,                    VXP2_MEL_OUT_FALL_OFF,    52, VXP2_POLY_SOLO,      0,  0,  0,  0, 28},
    {VXP2_REG_FRY,      VXP2_ARTIC_SIB,      VXP2_DIPH_UA,  VXP2_MEL_IN_TURN,     0,                        68, VXP2_POLY_SOLO,     64, 18, 76, 52, 40},
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     78, 40, 48, 36, 54},
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     78, 42, 48, 36, 54},
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     76, 36, 52, 40, 52},
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OU,  0,                    0,                        0,  VXP2_POLY_SOLO,      0,  0,  0,  0,  0},
    {VXP2_REG_MIXED,    VXP2_ARTIC_VOI_PLOS, VXP2_DIPH_AU,  0,                    0,                        0,  VXP2_POLY_SOLO,      0,  0,  0,  0,  0},
    /* 42..46 Classical Opera */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    VXP2_MEL_OUT_TRAILING_VIB,34, VXP2_POLY_SOLO,     20, 30, 68, 62, 24},
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    VXP2_MEL_OUT_TRAILING_VIB,32, VXP2_POLY_SOLO,     20, 28, 64, 58, 22},
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    VXP2_MEL_OUT_TRAILING_VIB,30, VXP2_POLY_SOLO,     20, 34, 58, 54, 24},
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     16, 38, 50, 48, 24},
    {VXP2_REG_HEAD,     VXP2_ARTIC_LIQUID,   VXP2_DIPH_OFF, VXP2_MEL_IN_TURN,     VXP2_MEL_OUT_TRAILING_VIB,40, VXP2_POLY_SOLO,     24, 26, 66, 60, 22},
    /* 47..53 Registers */
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     12, 32, 54, 34, 18},
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    0,                        28, VXP2_POLY_SOLO,     16, 28, 56, 36, 18},
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     20, 34, 54, 42, 20},
    {VXP2_REG_FALSETTO, VXP2_ARTIC_BREATHY,  VXP2_DIPH_OFF, 0,                    VXP2_MEL_OUT_TRAILING_VIB,26, VXP2_POLY_SOLO,     28, 36, 52, 38, 28},
    {VXP2_REG_FRY,      VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    0,                        38, VXP2_POLY_SOLO,      8, 40, 42, 18, 22},
    {VXP2_REG_FRY,      VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    VXP2_MEL_OUT_FALL_OFF,    44, VXP2_POLY_SOLO,     12, 30, 56, 26, 24},
    {VXP2_REG_FRY,      VXP2_ARTIC_VOI_PLOS, VXP2_DIPH_OFF, 0,                    VXP2_MEL_OUT_FALL_OFF,    56, VXP2_POLY_SOLO,      0,  0,  0,  0, 26},
    /* 54..60 Genres */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_EI,  VXP2_MEL_IN_TURN,     VXP2_MEL_OUT_FALL_OFF,    72, VXP2_POLY_SOLO,     24, 24, 62, 48, 26},
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    VXP2_MEL_OUT_FLIP_UP,     64, VXP2_POLY_SOLO,     24, 24, 60, 52, 26},
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    0,                        42, VXP2_POLY_SATB,     96, 26, 62, 50, 74},
    {VXP2_REG_CHEST,    VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, VXP2_MEL_IN_GRACE_UP, 0,                        38, VXP2_POLY_SATB,     78, 16, 74, 28, 48},
    {VXP2_REG_MIXED,    VXP2_ARTIC_VOI_PLOS, VXP2_DIPH_OI,  VXP2_MEL_IN_GRACE_DN, VXP2_MEL_OUT_FALL_OFF,    58, VXP2_POLY_SOLO,     20, 22, 58, 32, 22},
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_AU,  VXP2_MEL_IN_SCOOP,    0,                        36, VXP2_POLY_SATB,     64, 24, 58, 34, 42},
    {VXP2_REG_FALSETTO, VXP2_ARTIC_BREATHY,  VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     56, 38, 48, 26, 44},
    /* 61..68 Polyphonic Choirs */
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     104,48, 46, 38, 76},
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     86, 34, 52, 34, 62},
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     72, 36, 50, 32, 54},
    {VXP2_REG_FALSETTO, VXP2_ARTIC_BREATHY,  VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB_OCT, 108,52, 44, 34, 82},
    {VXP2_REG_CHEST,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     88, 54, 40, 26, 66},
    {VXP2_REG_FALSETTO, VXP2_ARTIC_BREATHY,  VXP2_DIPH_OFF, 0,                    VXP2_MEL_OUT_TRAILING_VIB,42, VXP2_POLY_SATB_OCT, 118,56, 44, 44, 88},
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,     88, 38, 52, 32, 58},
    {VXP2_REG_MIXED,    VXP2_ARTIC_VOI_PLOS, VXP2_DIPH_OU,  VXP2_MEL_IN_SCOOP,    0,                        38, VXP2_POLY_SATB,     80, 28, 54, 38, 54},
    /* 69..73 Articulated / Expressive */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     28, 28, 54, 34, 24},
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_AI,  0,                    0,                        0,  VXP2_POLY_SOLO,     28, 28, 54, 36, 22},
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_SCOOP,    VXP2_MEL_OUT_TRAILING_VIB,64, VXP2_POLY_SOLO,     24, 28, 58, 48, 24},
    {VXP2_REG_HEAD,     VXP2_ARTIC_LIQUID,   VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     36, 36, 52, 42, 30},
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB_OCT, 124,42, 48, 40, 84},
    /* 74..81 v5.25 VOX PRO v3 */
    {VXP2_REG_MIXED,    VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     18, 42, 34, 14, 18},
    {VXP2_REG_HEAD,     VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     12, 38, 28, 12, 16},
    {VXP2_REG_FRY,      VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SOLO,     22, 44, 32, 16, 22},
    {VXP2_REG_CHEST,    VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB,    102, 48, 44, 32, 74},
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, VXP2_MEL_IN_GRACE_UP, 0,                        38, VXP2_POLY_SOLO,     24, 32, 58, 42, 30},
    {VXP2_REG_FRY,      VXP2_ARTIC_NASAL,    VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB_OCT,116, 56, 36, 20, 86},
    {VXP2_REG_HEAD,     VXP2_ARTIC_NONE,     VXP2_DIPH_OFF, 0,                    0,                        0,  VXP2_POLY_SATB_OCT,120, 44, 48, 44, 92},
    {VXP2_REG_MIXED,    VXP2_ARTIC_NONE,     VXP2_DIPH_AI,  VXP2_MEL_IN_TURN,     VXP2_MEL_OUT_TRAILING_VIB,42, VXP2_POLY_SOLO,     28, 30, 56, 46, 24},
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

static inline void vxp2_lazy_preset_sync(const track_t *t, uint32_t ti)
{
    uint32_t p_idx = (uint32_t)t->preset;
    uint8_t want_tag;
    if (p_idx >= N_VOXPRO_PRESETS) {
        return;
    }
    want_tag = (uint8_t)(p_idx + 1u);
    if (ul_vxp2_preset_sync[ti] == want_tag) {
        return;
    }
    {
        uint32_t k;
        for (k = 0u; k < 8u; k++) {
            if (t->p[P_E0 + k] != (int16_t)VOXPRO_PRESETS[p_idx].e[k]) {
                return;
            }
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

static int voxpro_crv_handle(const uint8_t *a, uint32_t n, void (*emit_b)(uint8_t))
{
    uint32_t sub, ti;
    uint8_t rc = 0u;
    if (!emit_b) {
        return 0;
    }
    if (!a || n < 2u) {
        emit_b(VXP2_ED_CRV_OP);
        emit_b(1u);
        return 1;
    }
    sub = a[1];
    ti = (n >= 3u && a[2] < NTRK) ? (uint32_t)a[2] : (uint32_t)(song.sel % NTRK);
    if (n >= 3u && a[2] >= NTRK) {
        rc = 1u;
    }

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
                if (fid < VXP2_CFG_FIELDS) {
                    raw[fid] = a[4] & 0x7Fu;
                } else {
                    rc = 1u;
                }
            } else if (n >= 3u + VXP2_CFG_FIELDS) {
                uint32_t k;
                for (k = 0u; k < VXP2_CFG_FIELDS; k++) {
                    raw[k] = a[3u + k] & 0x7Fu;
                }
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
        if (pi >= N_VOXPRO_PRESETS) {
            rc = 1u;
        } else if (rc == 0u) {
            vxp2_apply_preset(ti, pi);
        }
        vxp2_emit_cfg(emit_b, 2u, rc, ti, &ul_vxp2_cfg[ti]);
        return 1;
    }

    emit_b(VXP2_ED_CRV_OP);
    emit_b(sub & 0x7Fu);
    emit_b(1u);
    return 1;
}

/* ============================================================================
 * Legacy Fixed-Point Helpers & Adapter State (shared with eng_voxsing.c PI32V2)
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

#if !defined(__PI32V2__)
static fl_vxp2_voice_t vxp2_vst[NTRK][VXP_POLY] __attribute__((section(".pool")));

static inline void vxp2_cfg_to_k(const ul_vxp2_cfg_t *src, fl_vxp2_cfg_t *dst)
{
    dst->reg_mode     = src->reg_mode;
    dst->artic_type   = src->artic_type;
    dst->diphthong_id = src->diphthong_id;
    dst->melisma_in   = src->melisma_in;
    dst->melisma_out  = src->melisma_out;
    dst->melisma_amt  = src->melisma_amt;
    dst->poly_mode    = src->poly_mode;
    dst->stage_pan    = src->stage_pan;
    dst->vib_delay    = src->vib_delay;
    dst->vib_rate     = src->vib_rate;
    dst->vib_depth    = src->vib_depth;
    dst->humanize     = src->humanize;
}

static inline void vxp2_fill_in(const track_t *t, const voice_t *v, const vmod_t *m, fl_orig_voice_in_t *in)
{
    uint32_t k;
    in->sample_rate = (float)FS;
    in->freq_hz     = 0.0f;
    in->pitch_mul   = 1.0f;
    in->vel         = (float)clamp((int32_t)v->vel, 1, 127) * (1.0f / 127.0f);
    in->vel_raw     = (float)clamp((int32_t)v->vel, 1, 127);
    in->aftertouch  = (float)clamp((int32_t)t->at, 0, 127) * (1.0f / 127.0f);
    in->mod_cutoff  = m ? m->cutoff : 0;
    in->mod_timbre  = m ? m->shape : (64 << 8);
    in->env_amp_q15 = m ? m->envq15 : 32767;
    for (k = 0u; k < 8u; k++) {
        in->p[k] = t->p[P_E0 + k];
    }
    in->note       = v->note;
    in->preset_idx = t->preset;
    in->gate       = (uint8_t)(v->gate ? 1u : 0u);
    in->pad_       = 0u;
}

static void voxpro_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti, vi, k, act_voices = 0u;
    fl_vxp2_cfg_t kc;
    fl_orig_voice_in_t in;
    uint32_t base_inc;
    float f0_base_hz, amp0, amp1, mw01;

    if (!t || !v || !out_l || !out_r || n == 0u || n > CTL) {
        return;
    }
    ti = (uint32_t)(t - trk) % NTRK;
    vi = (uint32_t)(v - t->v);
    if (vi >= VXP_POLY) {
        return;
    }

    vxp2_lazy_preset_sync(t, ti);
    vxp2_cfg_to_k(&ul_vxp2_cfg[ti], &kc);
    vxp2_fill_in(t, v, m, &in);
    for (k = 0u; k < VXP_POLY; k++) {
        if (t->v[k].active) {
            act_voices++;
        }
    }
    base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u) {
        base_inc = 1u;
    }
    f0_base_hz = (float)base_inc * ((float)FS * (1.0f / 4294967296.0f));
    amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    mw01 = (float)clamp((int32_t)t->mw, 0, 127) * (1.0f / 127.0f);

    fl_vxp2_render_core(&vxp2_vst[ti][vi], &kc, &in, f0_base_hz, amp0, amp1, mw01,
                        act_voices, ti, vi, out_l, out_r, n);
}
#endif

static void vxp_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= VXP_POLY) {
        return;
    }

    vxp2_lazy_preset_sync(t, ti);

    vxp_vst_t *st = &vxp_vst[ti][vi];
    uint32_t k;
    for (k = 0u; k < 5u; k++) {
        st->s1[k] = 0;
        st->s2[k] = 0;
    }
    st->nas_s1 = 0;
    st->nas_s2 = 0;
    st->choir_s1 = 0;
    st->choir_s2 = 0;
    st->choir_lp = 0;
    st->svf_primed = 0u;
    st->fof_e1 = 32767;
    st->fof_e2 = 32767;
    st->fof_p1 = 0u;
    st->fof_p2 = 0u;
    st->dip_q12 = t->p[P_E2] ? 4096 : 0;
    st->cons_env = t->p[P_E5] * 256;
    st->br_lp = 0;
    st->rng = (v->age * 1664525u) ^ ((uint32_t)v->note * 2654435761u) ^ 0x55AA1357u;
    if (!v->env && !v->env_out) {
        v->ph[0] = 0u;
        v->ph[1] = 0u;
        v->ph[2] = 0u;
        v->s[0] = 0;
        v->s[1] = 0;
    }
#if !defined(__PI32V2__)
    {
        fl_vxp2_cfg_t kc;
        fl_orig_voice_in_t in;
        vxp2_cfg_to_k(&ul_vxp2_cfg[ti], &kc);
        vxp2_fill_in(t, v, NULL, &in);
        fl_vxp2_note_on(&vxp2_vst[ti][vi], &kc, &in, v->age, ti, vi);
    }
#endif
}

static void vxp_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= VXP_POLY) {
        return;
    }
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
    for (k = 0u; k < 5u; k++) {
        int32_t f_hz = ((int32_t)VXP_F[idx0][k] * (256 - frac) + (int32_t)VXP_F[idx0 + 1u][k] * frac) >> 8;
        int32_t scaled_hz = clamp((f_hz * (int32_t)total_scl) >> 8, 160, (int32_t)(FS / 2 - 600));
        if (k == 0u && scaled_hz < f0_hz + (f0_hz >> 4)) {
            scaled_hz = clamp(f0_hz + (f0_hz >> 4), 160, (int32_t)(FS / 2 - 600));
        }
        if (k < 2u) {
            f_hz_tab[k] = scaled_hz;
        }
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
    if (tract == VXT_ROBT || tract == VXT_CYBG) {
        ta_q16 = 256;
    } else if (tract == VXT_SPECTR) {
        ta_q16 = clamp(ta_q16 + 2400, 1200, 12000);
    }
    uint32_t te = (uint32_t)oq << 16;
    uint32_t ta = (uint32_t)ta_q16 << 16;
    if (te + ta > 0xFA000000u) {
        ta = 0xFA000000u - te;
    }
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
        for (k = 0u; k < 5u; k++) {
            st->prev_a1[k] = fa1[k];
            st->prev_a2[k] = fa2[k];
            st->prev_a3[k] = fa3[k];
            st->prev_kq[k] = fkq[k];
        }
        st->svf_primed = 1u;
    }

    for (i = 0u; i < n; i++) {
        int32_t t_sm = (int32_t)((i + 1u) * inv_n_q15);
        if (t_sm > 32768) {
            t_sm = 32768;
        }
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
            if (!gv) {
                br_lvl = 1450 + (cons_p - 112) * 35;
            }
            glot += (st->br_lp * br_lvl) >> 9;
        }
        if (tract == VXT_SPECTR) {
            int32_t air_nz = raw_nz - st->br_lp;
            glot += (air_nz * (24 + (cons_p >> 1))) >> 9;
        }

        int32_t form_sum = 0, form_side = 0;
        static const int32_t F_WT[5] = { 13, 10, 7, 3, 1 };
        int32_t x_in = glot >> 2;
        for (k = 0u; k < 5u; k++) {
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
            if (k == 0u && eff_nasal > 0) {
                bp = (bp * (256 - ((eff_nasal * 96) >> 7))) >> 8;
            }
            int32_t fw = (bp * F_WT[k]) >> 4;
            form_sum += fw;
            if (k == 1u) {
                form_side -= fw >> 2;
            } else if (k == 2u) {
                form_side += fw >> 2;
            } else if (k == 3u) {
                form_side -= fw >> 1;
            }
        }

        int32_t fof1 = (sine_i(st->fof_p1) * st->fof_e1) >> 17;
        int32_t fof2 = (sine_i(st->fof_p2) * st->fof_e2) >> 18;
        int32_t fof_mix = (((fof1 + fof2) >> 1) * gv) >> 15;
        if (tract == VXT_BARITN) {
            fof_mix += (fof1 * gv) >> 17;
        } else if (tract == VXT_CONTRL) {
            fof_mix += (fof1 * gv) >> 18;
        } else if (tract == VXT_SPECTR) {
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
    for (k = 0u; k < 5u; k++) {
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
