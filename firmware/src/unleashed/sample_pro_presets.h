/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #12 SAMPLE Pro Preset Bank (64 curated acoustic & sound-design presets):
 *   - Indices 0..11 preserved verbatim from SMP_PRESET_TABLE (including aliases 1 & 4)
 *   - Indices 12..63 add 52 acoustic, orchestral, world, mallet, and lo-fi/pad presets
 *   - External SoundFont 2.04 (.sf2) targets resolve from /data/soundfonts/ when present,
 *     and fall back seamlessly to matched built-in CC0 sets when Data Pack 2 is absent.
 */
#ifndef UNLEASHED_SAMPLE_PRO_PRESETS_H
#define UNLEASHED_SAMPLE_PRO_PRESETS_H

#include <stdint.h>

#define SMP_PRO_NPRESETS 64u
#define SMP_EXT_SLOT     SMP_NALL

typedef struct {
    const char *sf2_file;     /* optional .sf2 filename in /data/soundfonts/ (0 = built-in) */
    uint8_t     sf2_preset;   /* preset index inside .sf2 */
    uint8_t     fallback_set; /* built-in SMP_SETS index (0..9) if SF2 not loaded */
    uint8_t     flt_mode;     /* 0=LP, 1=BP, 2=HP */
    uint8_t     start_pct;    /* 0..85% sample start offset */
    uint8_t     gain_q7;      /* Q7 output trim (128 = 1.0x) */
} smp_pro_meta_t;

/* e[8]: {SET, TUNE, BITS, LOOP(0=OFF,1=LOOP,2=SUS,3=1SHOT), CUT, RES, DRV, WID} */
static const preset_t SMP_PRO_PRESETS[SMP_PRO_NPRESETS] = {
    /* 0..11: Preserved verbatim from SMP_PRESET_TABLE */
    {"PIANO",      {0,   0,  0, 1, 127,  0,  0,  0}, { 0, 127, 127, 70},  0, 0},
    {"PIANO",      {0,   0,  0, 1, 127,  0,  0,  0}, { 0, 127, 127, 70},  0, 0},
    {"FLUTE",      {2,   0,  0, 1, 127,  0,  0,  0}, {12,  80, 120, 60},  0, 0},
    {"SAX",        {3,   0,  0, 1, 127,  0,  0,  0}, {12,  80, 120, 60},  0, 0},
    {"PIANO",      {0,   0,  0, 1, 127,  0,  0,  0}, { 0, 127, 127, 70},  0, 0},
    {"UPRIGHT BASS",    {5,   0,  0, 1, 118,  0, 12,  0}, { 0, 127, 127, 26},  0, 1, FX(0,  0,  0,  4)},
    {"VIBES",      {6,   0,  0, 1, 127,  0,  0,  0}, { 0, 127, 127, 72},  0, 0, FX(0, 24, 22, 30)},
    {"HORN STAB",  {7,   0,  0, 1, 120,  0, 20,  0}, { 0, 127, 127, 22},  0, 0, FX(28, 0, 14, 18)},
    {"STRING STAB", {8,   0,  0, 1, 122,  0, 10,  0}, { 0, 127, 127, 26},  0, 0, FX(0, 10, 12, 24)},
    {"SCRATCH",    {9,   0,  0, 1, 127,  0,  8,  0}, { 0, 127, 127, 18},  0, 0, FX(0,  0,  0,  0)},
    {"DUSTY PIANO",  {0,   0, 34, 1,  96,  0, 24,  0}, { 0,  98,   0, 52},  0, 0, FX(0,  8, 10, 22)},
    {"DEEP BASS",  {5, -12,  0, 1,  90,  0, 40,  0}, { 0, 127, 127, 30},  0, 1, FX(0,  0,  0,  0)},

    /* 12..63: 52 Acoustic, Orchestral, World & Modern Sound-Design Presets */
    {"CONCERT GRAND", {SMP_EXT_SLOT,   0,  0, 3, 127,  0,  0, 36}, { 0, 124, 112, 68},  0, 0, FX(0,  6, 10, 28)},
    {"FELT UPRIGHT", {SMP_EXT_SLOT,   0,  0, 3,  86,  6,  8, 28}, { 4, 112,  94, 58},  8, 0, FX(0,  8,  8, 26)},
    {"WARM RHODES", {SMP_EXT_SLOT,   0,  0, 1,  94, 10, 14, 44}, { 0, 110,  96, 60}, 10, 0, FX(0, 36, 18, 26)},
    {"WURLI REED", {SMP_EXT_SLOT,   0,  0, 3, 108, 18, 26, 32}, { 0, 104,  88, 52}, 14, 0, FX(8, 22, 12, 18)},
    {"CLAVI FUNK", {SMP_EXT_SLOT,   0,  0, 3, 114, 34, 22, 24}, { 0,  74,  38, 30}, 20, 0, FX(6, 12,  8, 12)},
    {"PIPE ORGAN", {SMP_EXT_SLOT,   0,  0, 1, 120,  6,  4, 56}, { 4, 127, 127, 46},  0, 0, FX(0, 14,  8, 48)},
    {"CATHEDRAL",  {SMP_EXT_SLOT, -12,  0, 1, 110,  8, 10, 72}, {16, 127, 127, 68},  0, 0, FX(0, 20, 18, 66)},
    {"CHAMBER STRINGS", {SMP_EXT_SLOT,   0,  0, 1, 118,  8,  0, 54}, {26, 127, 127, 54},  6, 0, FX(0, 18, 10, 42)},
    {"LUSH STRINGS", {SMP_EXT_SLOT,   0,  0, 2, 108, 12,  6, 76}, {38, 127, 127, 66},  8, 0, FX(0, 34, 18, 56)},
    {"PIZZICATO",  {SMP_EXT_SLOT,   0,  0, 3, 116, 10,  4, 32}, { 0,  64,  28, 34}, 10, 0, FX(0,  0, 12, 24)},
    {"CELLO SOLO", {SMP_EXT_SLOT, -12,  0, 1, 102, 14,  8, 24}, {20, 127, 122, 48},  8, 0, FX(0,  8,  8, 36)},
    {"FRENCH HORN", {SMP_EXT_SLOT,   0,  0, 1, 106, 10,  6, 38}, {14, 127, 124, 42}, 12, 0, FX(0,  0, 10, 40)},
    {"BRASS SECTION", {SMP_EXT_SLOT,   0,  0, 1, 116, 12, 14, 64}, { 4, 127, 122, 34}, 16, 0, FX(0, 14, 10, 32)},
    {"MUTED TRUMPET", {SMP_EXT_SLOT,   0,  0, 1,  82, 58, 28, 24}, { 6, 110, 102, 36}, 14, 0, FX(0,  0, 16, 28)},
    {"OCARINA",    {SMP_EXT_SLOT,   0,  0, 1, 116,  8,  0, 32}, {12, 118, 118, 52},  0, 0, FX(0,  8, 24, 44)},
    {"PAN FLUTE",  {SMP_EXT_SLOT,   0,  0, 1, 102, 12,  6, 40}, {16, 114, 110, 56},  6, 0, FX(0, 14, 32, 52)},
    {"CONCERT FLUTE", {SMP_EXT_SLOT,   0,  0, 1, 124,  4,  0, 34}, {12, 120, 118, 48},  0, 0, FX(0,  6, 14, 36)},
    {"BAMBOO FLUTE", {SMP_EXT_SLOT,  12,  0, 1, 110, 14,  6, 36}, {10, 110, 106, 50},  6, 0, FX(0,  0, 26, 46)},
    {"CLARINET",   {SMP_EXT_SLOT, -12,  0, 1,  98, 18,  8, 24}, { 8, 122, 118, 40},  8, 0, FX(0,  0, 10, 28)},
    {"TENOR SAX",  {SMP_EXT_SLOT,   0,  0, 1, 112, 10, 12, 30}, { 8, 120, 118, 42}, 10, 0, FX(0,  6, 12, 30)},
    {"ALTO SAX",   {SMP_EXT_SLOT,   5,  0, 1, 118, 12, 10, 34}, { 6, 118, 114, 40}, 10, 0, FX(0,  8, 14, 32)},
    {"CHOIR AAHS", {SMP_EXT_SLOT,   0,  0, 1,  96, 16,  4, 68}, {34, 127, 127, 68},  6, 0, FX(0, 24, 18, 60)},
    {"CONCERT HARP", {SMP_EXT_SLOT,   0,  0, 3, 122,  6,  0, 48}, { 0,  98,  64, 64},  6, 0, FX(0,  8, 20, 46)},
    {"CELESTA",    {SMP_EXT_SLOT,  12,  0, 3, 114, 10,  0, 42}, { 0,  88,  48, 58},  0, 0, FX(0, 12, 18, 44)},
    {"MARIMBA",    {SMP_EXT_SLOT, -12,  0, 3, 104, 12,  6, 36}, { 0,  78,  44, 42}, 10, 0, FX(0,  0, 14, 24)},
    {"VIBRAPHONE", {SMP_EXT_SLOT,   0,  0, 1, 118,  8,  0, 52}, { 0, 102,  74, 68},  0, 0, FX(0, 28, 22, 42)},
    {"GLOCKENSPIEL", {SMP_EXT_SLOT,  12,  0, 3, 127,  6,  0, 44}, { 0,  82,  42, 62},  0, 0, FX(0, 10, 22, 42)},
    {"TUBULAR BELL", {SMP_EXT_SLOT, -12,  0, 3, 116, 14,  6, 58}, { 0, 114,  72, 74},  6, 0, FX(0, 14, 20, 60)},
    {"UPRIGHT ACOUSTIC", {SMP_EXT_SLOT,   0,  0, 3, 106,  8, 10, 12}, { 0,  86,  60, 28}, 10, 1, FX(0,  0,  0,  8)},
    {"FINGERED BASS", {SMP_EXT_SLOT,   0,  0, 1,  94, 14, 18, 10}, { 0,  92,  76, 26}, 14, 1, FX(6,  0,  0,  6)},
    {"NYLON GUITAR",  {SMP_EXT_SLOT,   0,  0, 3, 112,  8,  6, 38}, { 0,  94,  62, 52},  8, 0, FX(0,  8, 16, 32)},
    {"LO-FI VINYL", {0,              0, 44, 3,  78, 26, 32, 40}, { 0,  96,  64, 54},  8, 0, FX(0, 18, 14, 36)},
    {"12-BIT BRASS", {7,              0, 38, 1,  88, 28, 28, 48}, { 4, 120, 116, 34}, 14, 0, FX(6, 14, 10, 24)},
    {"SHIMMER PAD", {8,             12,  0, 1,  92, 34,  6, 84}, {52, 127, 127, 78}, 12, 0, FX(0, 44, 36, 70)},
    {"TAPE HORIZON", {2,              0, 24, 1,  76, 22, 18, 72}, {44, 127, 122, 72},  8, 0, FX(0, 36, 40, 62)},
    {"SUB CHOIR",  {8,            -12,  0, 1,  68, 24, 24, 64}, {46, 127, 124, 68},  6, 0, FX(0, 28, 18, 56)},
    {"PERCUSSION MALLET", {6,              0,  0, 3, 118, 32, 20, 44}, { 0,  62,  32, 38}, 16, 0, FX(0, 10, 26, 28)},
    {"VHS KEYS",   {0,              0, 30, 3,  82, 18, 22, 56}, { 2, 100,  72, 56},  8, 0, FX(0, 42, 24, 38)},
    {"DARK CELLO", {8,            -12,  0, 1,  74, 30, 24, 38}, {28, 127, 120, 56}, 10, 0, FX(0, 14, 12, 46)},
    {"ACID SAX",   {3,              0,  0, 1,  72, 86, 40, 24}, { 0,  86,  72, 24}, 36, 1, FX(14, 0, 22, 14)},
    {"SPACE HARP",  {SMP_EXT_SLOT,  12,  0, 3, 116, 16,  0, 78}, { 4, 104,  76, 72},  8, 0, FX(0, 32, 50, 66)},
    {"WARM HORNS", {SMP_EXT_SLOT,   0,  0, 1,  84, 18, 10, 62}, {24, 127, 122, 52}, 10, 0, FX(0, 24, 14, 48)},
    {"GHOST FLUTE",  {SMP_EXT_SLOT,   0, 18, 1,  80, 36, 12, 74}, {36, 127, 120, 74},  8, 0, FX(0, 28, 46, 68)},
    {"GLASS BELL", {SMP_EXT_SLOT,   0,  0, 3, 104, 52, 12, 64}, { 0, 108,  68, 70}, 10, 0, FX(0, 18, 34, 54)},
    {"FUNK BASS",  {SMP_EXT_SLOT,   0,  0, 1,  86, 52, 34, 10}, { 0,  82,  64, 22}, 28, 1, FX(10, 0,  0,  6)},
    {"DUST STRINGS", {SMP_EXT_SLOT,   0, 36, 1,  78, 22, 20, 66}, {32, 127, 120, 60},  8, 0, FX(0, 22, 20, 44)},
    {"NOIR SAX",   {SMP_EXT_SLOT,   0, 20, 1,  76, 20, 24, 42}, {12, 118, 112, 54}, 10, 0, FX(0, 10, 28, 52)},
    {"AMBIENT PIANO",  {SMP_EXT_SLOT,   0,  0, 3,  92, 12,  6, 64}, {16, 122, 102, 76},  6, 0, FX(0, 22, 42, 66)},
    {"CHURCH ORGAN", {SMP_EXT_SLOT, -12,  0, 1, 104, 10, 12, 68}, { 8, 127, 127, 66},  0, 0, FX(0, 18, 16, 72)},
    {"ETHEREAL PLUCK", {SMP_EXT_SLOT,   0,  0, 3, 108, 26, 10, 72}, { 0,  80,  52, 62}, 12, 0, FX(0, 24, 44, 56)},
    {"TAPE SCRATCH", {9,              0, 28, 1,  96, 34, 30, 48}, { 0, 102,  82, 24}, 14, 0, FX(8,  0, 26, 18)},
    {"FM1 CHORUS", {7,              0,  0, 1, 108, 16, 14, 80}, { 8, 124, 120, 44},  8, 0, FX(0, 56, 16, 42)},
};

static const smp_pro_meta_t SMP_PRO_META[SMP_PRO_NPRESETS] = {
    /* 0..11: Built-in legacy presets (no auto SF2 load, unity 128 Q7 trim) */
    { 0, 0, 0, 0, 0, 128 }, /* 0  PIANO */
    { 0, 0, 0, 0, 0, 128 }, /* 1  PIANO (alias) */
    { 0, 0, 2, 0, 0, 128 }, /* 2  FLUTE */
    { 0, 0, 3, 0, 0, 128 }, /* 3  SAX */
    { 0, 0, 0, 0, 0, 128 }, /* 4  PIANO (PERC alias) */
    { 0, 0, 5, 0, 0, 128 }, /* 5  UP BASS */
    { 0, 0, 6, 0, 0, 128 }, /* 6  VIBES */
    { 0, 0, 7, 0, 0, 128 }, /* 7  HORN STAB */
    { 0, 0, 8, 0, 0, 128 }, /* 8  STRING STB */
    { 0, 0, 9, 0, 0, 128 }, /* 9  SCRATCH */
    { 0, 0, 0, 0, 0, 128 }, /* 10 DUSTY PNO */
    { 0, 0, 5, 0, 0, 128 }, /* 11 DEEP BASS */

    /* 12..63: Curated acoustic + sound design metadata */
    { "GrandPiano.sf2",     0, 0, 0,  0, 144 }, /* 12 CNCRT GRND */
    { "UprightPiano.sf2",   0, 0, 0,  2, 152 }, /* 13 FELT UPRGT */
    { "FMPiano.sf2",        0, 6, 0,  0, 128 }, /* 14 WARM RHODS */
    { "FMPiano.sf2",        0, 0, 0,  0, 138 }, /* 15 WURLI REED */
    { "FMPiano.sf2",        0, 0, 0,  0, 156 }, /* 16 CLAVI FUNK */
    { "PipeOrgan.sf2",      0, 7, 0,  0,  90 }, /* 17 PIPE ORGAN */
    { "PipeOrgan.sf2",      0, 8, 0,  0,  96 }, /* 18 CATHEDRAL */
    { "ChamberStrings.sf2", 0, 8, 0,  0,  94 }, /* 19 CHMBR STGS */
    { "ChamberStrings.sf2", 0, 8, 0,  4,  92 }, /* 20 LUSH STRGS */
    { "Pizzicato.sf2",      0, 0, 0,  0, 168 }, /* 21 PIZZICATO */
    { "CelloSection.sf2",   0, 8, 0,  0, 102 }, /* 22 CELLO SOLO */
    { "FrenchHorn.sf2",     0, 7, 0,  0,  92 }, /* 23 FRNCH HORN */
    { "Trumpet.sf2",        0, 7, 0,  0,  86 }, /* 24 BRASS SECT */
    { "Trumpet.sf2",        0, 7, 0,  0, 132 }, /* 25 MUTE TRMPT */
    { "Ocarina.sf2",        0, 2, 0,  0,  92 }, /* 26 OCARINA */
    { "Ocarina.sf2",        0, 2, 0,  4,  98 }, /* 27 PAN FLUTE */
    { "ConcertFlute.sf2",   0, 2, 0,  0,  90 }, /* 28 CONCRT FLT */
    { "ConcertFlute.sf2",   0, 2, 0,  8,  98 }, /* 29 BAMBOO FLT */
    { "Clarinet.sf2",       0, 2, 0,  0, 106 }, /* 30 CLARINET */
    { "TenorSax.sf2",       0, 3, 0,  0,  90 }, /* 31 TENOR SAX */
    { "TenorSax.sf2",       0, 3, 0,  0,  92 }, /* 32 ALTO SAX */
    { "ChamberStrings.sf2", 0, 8, 0, 10, 100 }, /* 33 CHOIR AAHS */
    { "ConcertHarp.sf2",    0, 0, 0,  0, 148 }, /* 34 CNCRT HARP */
    { "Glockenspiel.sf2",   0, 6, 0,  0, 148 }, /* 35 CELESTA */
    { "Marimba.sf2",        0, 6, 0,  0, 154 }, /* 36 MARIMBA */
    { "Vibraphone.sf2",     0, 6, 0,  0, 128 }, /* 37 VIBRAPHONE */
    { "Glockenspiel.sf2",   0, 6, 0,  0, 152 }, /* 38 GLOCKENSPL */
    { "TubularBells.sf2",   0, 6, 0,  0, 124 }, /* 39 TUBLR BELL */
    { "DoubleBass.sf2",     0, 5, 0,  0, 132 }, /* 40 UPRGT ACOU */
    { "DoubleBass.sf2",     0, 5, 0,  0, 122 }, /* 41 FINGRD BAS */
    { "ConcertHarp.sf2",    0, 0, 0,  2, 152 }, /* 42 NYLON GTR */
    { 0,                    0, 0, 0,  0, 136 }, /* 43 LOFI VINYL */
    { 0,                    0, 7, 0,  0,  94 }, /* 44 12BIT BRAS */
    { 0,                    0, 8, 0,  6, 108 }, /* 45 SHIMMR PAD */
    { 0,                    0, 2, 0,  6, 112 }, /* 46 TAPE HRIZN */
    { 0,                    0, 8, 0,  4, 118 }, /* 47 SUB CHOIR */
    { 0,                    0, 6, 0,  0, 158 }, /* 48 PERC MALLT */
    { 0,                    0, 0, 0,  0, 140 }, /* 49 VHS KEYS */
    { 0,                    0, 8, 0,  0, 110 }, /* 50 DARK CELLO */
    { 0,                    0, 3, 0,  0, 104 }, /* 51 ACID SAX */
    { "ConcertHarp.sf2",    0, 0, 0,  6, 138 }, /* 52 SPCE HARP */
    { "FrenchHorn.sf2",     0, 7, 0,  4, 102 }, /* 53 WARM HORNS */
    { "Ocarina.sf2",        0, 2, 0,  4, 112 }, /* 54 GHOST FLT */
    { "TubularBells.sf2",   0, 6, 0,  0, 152 }, /* 55 GLASS BELL */
    { "DoubleBass.sf2",     0, 5, 0,  0, 118 }, /* 56 FUNK BASS */
    { "ChamberStrings.sf2", 0, 8, 0,  4, 106 }, /* 57 DUST STRGS */
    { "TenorSax.sf2",       0, 3, 0,  0, 108 }, /* 58 NOIR SAX */
    { "GrandPiano.sf2",     0, 0, 0,  2, 136 }, /* 59 AMBNT PNO */
    { "PipeOrgan.sf2",      0, 7, 0,  0,  94 }, /* 60 CHURCH ORG */
    { "ConcertHarp.sf2",    0, 0, 0, 10, 146 }, /* 61 PLUCK ETHR */
    { 0,                    0, 9, 0,  0, 112 }, /* 62 TAPE SCRCH */
    { 0,                    0, 7, 0,  0,  92 }, /* 63 FM1 CHORUS */
};

#endif /* UNLEASHED_SAMPLE_PRO_PRESETS_H */
