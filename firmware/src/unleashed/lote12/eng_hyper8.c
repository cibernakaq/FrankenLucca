/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Engine #55 HYPER8 — 8-Operator Polyphonic Synthesizer with:
 *   - 7 Modulation Modes per Operator (PM, Linear FM, PW-Mod on any wave, HTE Sync, PD1-3)
 *   - 32 8-Op Topologies + Continuous 8-Slot Algorithm Morph (1.00..8.00) + Custom 8x8 Grid + Direct Out
 *   - Global Osc Env Level & Time Macro Bias + Detune Spread */
#ifndef UNLEASHED_ENG_HYPER8_C
#define UNLEASHED_ENG_HYPER8_C

#include "../dsp_float.h"
#include "../stallion/fmx_mipmap.h"

/* 32 clean 8-Op topologies: [dst 0..7] bitmask of sources (bit s = op s; self-bit = feedback), [8] carrier bitmask */
static const uint16_t H8_ALGS[H8_NALG][9] = {
    /* 1: 8-Carrier Additive Drawbars (clean additive, zero self-feedback) */
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00, 0xFF},
    /* 2: 7-Carriers + Common Sub/Breath Modulator (Op8 -> all 7) */
    {0x80,0x80,0x80,0x80,0x80,0x80,0x80,0x80, 0x7F},
    /* 3: 4x 2-Op Stacks (Electric Piano / Brass) */
    {0x02,0x00,0x08,0x00,0x20,0x00,0x80,0x80, 0x55},
    /* 4: Dual 4-Op Cascade Stacks */
    {0x02,0x04,0x08,0x00,0x20,0x40,0x80,0x80, 0x11},
    /* 5: Full 8-Op Serial Cascade (Op8 -> 7 -> 6 -> 5 -> 4 -> 3 -> 2 -> 1) */
    {0x02,0x04,0x08,0x10,0x20,0x40,0x80,0x80, 0x01},
    /* 6: 7-on-1 Star Hub (Op2..8 all modulate Op1) */
    {0xFE,0x00,0x00,0x00,0x00,0x00,0x00,0x80, 0x01},
    /* 7: Cross-Coupled 4x2 Organ + Perc */
    {0x02,0x00,0x08,0x00,0x20,0x40,0x00,0x80, 0xD5},
    /* 8: Bell & Chime Dual 3-Op + Twin Sub */
    {0x06,0x00,0x00,0x30,0x00,0x00,0x80,0x80, 0x49},
    /* 9: Lattice Pyramid (Deep tree into 2 carriers) */
    {0x06,0x18,0x18,0x80,0x00,0x40,0x80,0x80, 0x21},
    /* 10: Sync/PW Twin Tower */
    {0x02,0x0C,0x00,0x00,0x20,0xC0,0x00,0x80, 0x11},
    /* 11: Quad Y-Merge into Carrier Pair */
    {0x0C,0x00,0x10,0x20,0x00,0x40,0x80,0x80, 0x03},
    /* 12: Asymmetric 5-Op + 3-Op Split */
    {0x02,0x04,0x18,0x00,0x10,0xC0,0x00,0x80, 0x21},
    /* 13: Formant Row (3 carriers modulated by 5 stacked drivers) */
    {0x18,0x30,0x60,0x80,0x80,0x80,0x80,0x80, 0x07},
    /* 14: Feedback Ring Cluster */
    {0x02,0x04,0x01,0x20,0x40,0x80,0x10,0x80, 0x09},
    /* 15: Brass & Strings Wide Blend (4 detuned pairs) */
    {0x02,0x02,0x08,0x08,0x20,0x20,0x80,0x80, 0x55},
    /* 16: Deep Metallic Gong (6 mods -> 2 carriers) */
    {0x3C,0xC0,0x40,0x80,0x00,0x00,0x80,0x80, 0x03},
    /* 17..32 procedural extended variations */
    {0x0E,0x00,0x08,0x00,0xE0,0x00,0x80,0x80, 0x11},
    {0x02,0x0C,0x08,0x00,0x20,0xC0,0x80,0x80, 0x11},
    {0x06,0x08,0x10,0x20,0x40,0x80,0x00,0x80, 0x01},
    {0x02,0x00,0x08,0x00,0x20,0x00,0x80,0x00, 0xFF}, /* all direct out + stacks */
    {0x04,0x08,0x10,0x20,0x40,0x80,0x00,0x80, 0x03},
    {0x02,0x14,0x08,0x20,0x40,0x80,0x80,0x80, 0x01},
    {0x0A,0x04,0x18,0x00,0xA0,0x40,0x80,0x80, 0x11},
    {0x3E,0x00,0x00,0x00,0x00,0xC0,0x00,0x80, 0x21},
    {0x02,0x04,0x08,0x80,0x20,0x40,0x80,0x80, 0x05},
    {0x0C,0x30,0x00,0x00,0xC0,0x00,0x00,0x80, 0x13},
    {0x02,0x04,0x00,0x10,0x20,0x00,0x80,0x80, 0x49},
    {0x06,0x18,0x60,0x80,0x00,0x00,0x00,0x80, 0x01},
    {0xFE,0x80,0x80,0x00,0x00,0x00,0x00,0x80, 0x03},
    {0x02,0x04,0x08,0x10,0x20,0x40,0x80,0x00, 0x05},
    {0x02,0x0C,0x10,0x20,0x40,0x80,0x00,0x80, 0x01},
    {0x12,0x24,0x48,0x80,0x00,0x00,0x80,0x80, 0x0F},
};

typedef struct {
    const char *name;
    uint8_t morph_algs[H8_MORPH_SLOTS];
    uint8_t op_wave[H8_NOP];
    uint8_t op_mode[H8_NOP];
    uint8_t op_coarse[H8_NOP];
    uint8_t op_fine[H8_NOP];
    uint8_t op_lvl[H8_NOP];
    uint8_t op_atk[H8_NOP];
    uint8_t op_dec[H8_NOP];
    uint8_t op_sus[H8_NOP];
    uint8_t op_rel[H8_NOP];
    uint8_t direct_out[H8_NOP];
    uint8_t morph_def, mod_def, fb_def, pw_def, mono;
    uint8_t dec_shape;  /* 0=classic, 1=punch exp, 2=snappy pluck, 3=warm log */
    uint8_t flt_mode;   /* H8F_* voice filter */
    uint8_t flt_cut;    /* 0..127 */
    uint8_t flt_res;    /* 0..127 */
    uint8_t flt_env;    /* 0..127 */
} h8_preset_def_t;

static const h8_preset_def_t H8_PRESETS[] = {
    /* 0: H8 INIT — Clean classic 4x2 FM keys/electric piano base */
    { "H8 INIT",   {2,3,4,5,8,9,0,1},
      {H8W_SINE,H8W_SINE,H8W_SINE,H8W_SINE,H8W_TRI,H8W_SINE,H8W_SINE,H8W_SINE},
      {0,0,0,0,0,0,0,0}, {1,1,2,2,1,3,4,1}, {0,2,0,4,0,1,3,0},
      {120,88,104,76,92,68,58,64}, {0,0,0,0,2,2,0,0}, {70,56,64,48,60,44,40,36},
      {106,52,92,36,78,24,18,16}, {36,28,34,24,30,20,18,16}, {100,0,80,0,40,0,0,0},
      0, 64, 10, 64, 0, 0, H8F_BYPASS, 100, 12, 0 },
    /* 1: PW MORPH — Silky animated pulse-width & PD pad */
    { "PW MORPH",  {2,14,9,17,3,5,1,0},
      {H8W_SAWWRM,H8W_SINE,H8W_PLS25,H8W_SINE,H8W_SAW,H8W_SINE,H8W_FLUTE,H8W_SINE},
      {H8M_PW,0,H8M_PW,0,H8M_PD1,0,H8M_PW,0}, {1,1,1,2,2,1,3,1}, {0,5,3,8,0,4,7,11},
      {118,86,110,78,100,72,84,60}, {6,4,10,6,12,8,6,10}, {82,70,80,62,74,56,62,52},
      {114,88,108,78,100,68,82,60}, {46,38,44,34,40,30,32,28}, {100,0,90,0,60,0,40,0},
      42, 74, 14, 86, 0, 3, H8F_LP12, 92, 24, 34 },
    /* 2: HTE SYNC — Sharp mono hard-sync cutting solo lead */
    { "HTE SYNC",  {9,10,4,18,15,2,5,0},
      {H8W_SYNCPK,H8W_SINE,H8W_SAWFAT,H8W_SINE,H8W_CHEB3,H8W_SINE,H8W_TRI,H8W_SINE},
      {H8M_SYNC,0,H8M_SYNC,0,H8M_PD2,0,0,0}, {1,1,2,1,1,3,2,4}, {0,0,5,12,0,6,18,0},
      {120,96,112,86,96,74,70,58}, {0,0,0,0,2,4,0,2}, {66,58,64,52,58,46,44,40},
      {110,86,104,76,90,62,54,42}, {28,24,26,22,24,20,18,16}, {110,0,80,0,50,0,0,0},
      18, 82, 18, 72, 1, 1, H8F_LP12, 102, 34, 40 },
    /* 3: PD BRASS — Expressive poly brass swell with resonant LP filter */
    { "PD BRASS",  {14,2,3,17,7,1,0,5},
      {H8W_SAWWRM,H8W_SINE,H8W_FORM_B,H8W_SAW,H8W_CHEB2,H8W_SINE,H8W_TRI,H8W_SINE},
      {H8M_PD2,0,H8M_PD2,0,H8M_PD3,0,0,0}, {1,1,1,2,1,1,2,1}, {0,4,8,2,12,6,10,3},
      {120,88,114,82,104,78,90,64}, {18,24,20,28,22,30,18,26}, {82,76,80,72,78,68,74,64},
      {114,92,110,86,106,80,100,68}, {38,34,36,30,34,28,30,24}, {100,0,90,0,70,0,60,0},
      26, 70, 8, 80, 0, 0, H8F_LP12, 68, 28, 56 },
    /* 4: CRYSTAL 8 — Glassy sparkling FM bell + upper harmonics */
    { "CRYSTAL 8", {5,7,15,8,23,27,1,0},
      {H8W_SINE,H8W_CHIME,H8W_GLASSH,H8W_SINE,H8W_BELL17,H8W_SINE,H8W_TX6,H8W_SINE},
      {0,0,0,H8M_PD1,0,0,0,0}, {1,2,3,5,7,11,13,1}, {0,3,0,7,2,5,8,0},
      {120,86,82,76,72,64,58,64}, {0,0,0,0,0,0,0,0}, {88,72,66,58,48,42,38,52},
      {72,44,32,24,12,8,16,24}, {70,58,52,44,36,30,26,48}, {110,0,60,0,0,0,40,0},
      0, 74, 4, 76, 0, 2, H8F_LP12, 114, 10, 12 },
    /* 5: NEBULA PD — Lush evolving stereo harmonic choir/pad */
    { "NEBULA PD", {0,1,12,20,25,31,14,5},
      {H8W_FORM_C,H8W_SINE,H8W_VOW_O,H8W_TRI,H8W_FLUTE,H8W_SINE,H8W_TX4,H8W_SINE},
      {H8M_PD1,0,H8M_PW,0,H8M_PD3,0,H8M_PW,0}, {1,0,1,2,1,3,1,4}, {2,8,12,4,16,6,22,10},
      {118,82,114,78,108,74,102,68}, {22,26,24,28,26,30,22,28}, {96,92,94,88,90,84,86,80},
      {118,104,114,100,110,94,106,86}, {76,72,74,68,70,64,66,60}, {90,60,90,50,80,40,70,30},
      64, 64, 8, 92, 0, 3, H8F_LP12, 94, 18, 36 },
    /* 6: SUB MONO — Deep warm clean FM sub bass with subtle punch */
    { "SUB MONO",  {4,3,11,13,5,2,9,1},
      {H8W_SINE,H8W_SUBOCT,H8W_SINE,H8W_TRI,H8W_PARAB,H8W_SINE,H8W_TX2,H8W_SINE},
      {0,H8M_PW,0,0,H8M_PD1,0,0,0}, {0,1,1,2,1,3,2,4}, {0,2,0,4,1,6,0,0},
      {122,94,86,74,78,64,58,64}, {0,0,0,0,0,0,0,0}, {58,42,38,32,30,26,22,30},
      {116,70,58,44,36,24,18,28}, {24,20,18,16,14,12,10,16}, {116,0,42,0,0,0,0,0},
      8, 68, 12, 68, 1, 1, H8F_LP12, 54, 18, 42 },
    /* 7: STAR LATT — Shimmering lattice metallic & crystalline pluck */
    { "STAR LATT", {5,28,23,15,8,4,2,0},
      {H8W_GLASSH,H8W_TRI,H8W_SINFOLD,H8W_CHEB4,H8W_BELLRG,H8W_SINE,H8W_TX7,H8W_SINE},
      {0,H8M_PD1,H8M_PW,0,0,H8M_FM,H8M_PD2,0}, {1,2,3,4,5,6,7,1}, {0,4,9,14,19,26,32,0},
      {120,86,80,74,70,64,58,66}, {0,2,4,6,8,10,12,0}, {76,70,64,58,52,46,40,60},
      {92,68,60,50,40,32,22,42}, {52,46,42,36,32,28,24,40}, {100,20,20,10,10,0,0,0},
      52, 72, 12, 82, 0, 2, H8F_BP12, 74, 24, 30 },
    /* 8: GLAS EP 8 — Clean glassy tine FM electric piano */
    { "GLAS EP 8", {2,19,0,7,14,3,1,5},
      {H8W_SINE,H8W_SINE,H8W_PARAB,H8W_SINE,H8W_BELL17,H8W_SINE,H8W_TX5,H8W_SINE},
      {0,0,H8M_PD1,0,0,0,0,0}, {1,1,1,14,2,4,1,2}, {0,2,0,0,4,0,8,0},
      {122,78,114,64,86,58,80,52}, {0,0,0,0,0,0,0,0}, {74,62,68,34,62,38,58,32},
      {42,16,36,0,22,0,18,0}, {46,38,42,24,38,26,34,22}, {106,0,94,0,48,0,30,0},
      8, 60, 2, 58, 0, 1, H8F_BYPASS, 112, 10, 0 },
    /* 9: DRAWBARS — Pure 8-carrier additive drawbar tonewheel organ */
    { "DRAWBARS",  {0,1,19,6,2,3,14,5},
      {H8W_SINE,H8W_SINE,H8W_ORG84,H8W_SINE,H8W_ORG822,H8W_SINE,H8W_FLUTE,H8W_SINE},
      {0,0,0,0,0,0,0,0}, {0,1,2,3,4,6,8,12}, {0,0,0,0,0,0,0,0},
      {118,112,92,88,80,68,64,54}, {0,0,0,0,0,0,0,0}, {40,40,40,40,40,40,40,20},
      {122,122,122,122,122,122,122,0}, {22,22,22,22,22,22,22,16}, {100,90,75,70,65,55,48,40},
      0, 32, 0, 64, 0, 0, H8F_BYPASS, 120, 8, 0 },
    /* 10: DYNO TINE — Warm bell-tine electric piano with crisp 14:1 sparkle */
    { "DYNO TINE", {2,6,14,0,3,7,1,5},
      {H8W_SINE,H8W_SINE,H8W_PARAB,H8W_SINE,H8W_TRI,H8W_SINE,H8W_BELL17,H8W_SINE},
      {0,0,0,0,0,H8M_PD1,0,0}, {1,1,1,14,2,1,4,7}, {0,2,4,0,6,3,0,5},
      {122,82,118,78,94,64,82,56}, {0,0,0,0,0,0,0,0}, {84,62,80,32,76,46,54,28},
      {38,8,32,0,22,0,16,0}, {50,42,48,26,44,28,36,22}, {108,0,98,0,52,0,34,0},
      0, 66, 6, 64, 0, 1, H8F_LP12, 108, 12, 24 },
    /* 11: CLAVINET8 — Funky tight clavinet with narrow pulse & snappy decay */
    { "CLAVINET8", {2,10,3,17,4,1,0,5},
      {H8W_PLS12,H8W_SINE,H8W_SAWWRM,H8W_TRI,H8W_CHEB3,H8W_SINE,H8W_ABS,H8W_SINE},
      {H8M_PW,0,H8M_PD1,0,0,0,H8M_PD2,0}, {1,3,1,2,2,5,1,4}, {0,0,5,0,3,0,7,0},
      {122,86,108,76,88,68,82,60}, {0,0,0,0,0,0,0,0}, {68,48,60,38,52,34,42,30},
      {42,0,28,0,18,0,10,0}, {24,18,22,16,18,14,16,14}, {110,0,84,0,50,0,28,0},
      12, 74, 14, 46, 0, 2, H8F_LP12, 92, 24, 38 },
    /* 12: SLAP FM 8 — Punchy mono slap FM bass */
    { "SLAP FM 8", {3,11,4,2,7,1,0,5},
      {H8W_SINE,H8W_SINE,H8W_CHEB2,H8W_TRI,H8W_SUBOCT,H8W_HALF,H8W_SINE,H8W_SINE},
      {0,0,H8M_FM,0,0,0,0,0}, {1,1,4,7,0,2,3,1}, {0,3,0,0,0,4,0,6},
      {122,94,86,74,110,80,66,58}, {0,0,0,0,0,0,0,0}, {66,44,32,22,72,46,34,26},
      {64,16,0,0,86,20,0,0}, {24,18,16,14,26,18,14,12}, {116,0,0,0,76,0,0,0},
      8, 78, 16, 64, 1, 2, H8F_LP12, 66, 26, 62 },
    /* 13: ACID FM 8 — Squelchy resonant LP12 acid FM bass */
    { "ACID FM 8", {4,3,10,18,2,11,5,0},
      {H8W_SAWFAT,H8W_SINE,H8W_PLS25,H8W_SINE,H8W_SINE,H8W_SAW,H8W_TRI,H8W_SINE},
      {H8M_PD2,H8M_FM,H8M_PD1,0,0,0,0,0}, {1,1,2,3,1,4,2,1}, {0,0,4,0,2,0,6,0},
      {122,98,96,80,86,68,62,64}, {0,0,0,0,0,0,0,0}, {52,44,40,34,46,32,28,36},
      {42,16,10,0,28,8,0,12}, {20,18,16,14,16,14,12,14}, {118,0,20,0,30,0,0,0},
      16, 84, 22, 88, 1, 2, H8F_LP12, 36, 76, 84 },
    /* 14: REESE 8X — Thick detuned dual-stack supersaw + sub */
    { "REESE 8X", {14,2,15,3,1,7,0,5},
      {H8W_SUPERSW,H8W_SINE,H8W_OCTSAW,H8W_SINE,H8W_SAWFAT,H8W_SINE,H8W_SUBOCT,H8W_SINE},
      {H8M_PW,0,H8M_PD2,0,0,0,0,0}, {1,1,1,2,0,1,1,2}, {0,6,11,0,2,14,4,8},
      {118,82,114,78,112,72,104,66}, {4,6,4,8,2,6,4,8}, {86,74,84,68,90,70,80,66},
      {114,84,110,76,116,72,104,68}, {34,28,32,26,36,26,30,24}, {104,0,100,0,86,0,74,0},
      10, 68, 12, 74, 0, 0, H8F_LP12, 58, 32, 36 },
    /* 15: TUBULAR 8 — Inharmonic cathedral tubular bells */
    { "TUBULAR 8", {7,15,8,23,5,2,1,0},
      {H8W_SINE,H8W_CHIME,H8W_SINE,H8W_BELLRG,H8W_SINE,H8W_SINE,H8W_TRI,H8W_SINE},
      {0,0,0,0,0,0,0,0}, {1,3,5,1,7,11,2,1}, {0,41,73,19,53,87,12,0},
      {122,92,86,116,80,74,90,66}, {0,0,0,0,0,0,0,0}, {96,76,68,90,56,48,80,62},
      {0,0,0,0,0,0,0,0}, {84,66,58,78,48,42,72,56}, {112,0,0,96,0,0,66,0},
      0, 78, 6, 64, 0, 1, H8F_BYPASS, 120, 8, 0 },
    /* 16: MARIMBA 8 — Woody acoustic mallet marimba */
    { "MARIMBA 8", {2,7,3,6,0,1,4,5},
      {H8W_SINE,H8W_SINE,H8W_PARAB,H8W_SINE,H8W_SINE,H8W_HALF,H8W_SINE,H8W_SINE},
      {0,0,0,0,0,0,0,0}, {1,4,1,10,2,7,3,1}, {0,0,3,18,0,24,0,0},
      {122,82,110,72,88,60,68,54}, {0,0,0,0,0,0,0,0}, {74,34,62,22,48,18,34,20},
      {26,10,18,0,8,0,0,0}, {50,24,44,16,36,14,26,18}, {116,0,88,0,44,0,0,0},
      0, 68, 4, 64, 0, 1, H8F_LP12, 88, 14, 34 },
    /* 17: DX BRASS8 — Lush polyphonic 8-op FM horn ensemble */
    { "DX BRASS8", {14,2,3,17,11,1,0,5},
      {H8W_SAWWRM,H8W_SINE,H8W_FORM_B,H8W_SINE,H8W_SAW,H8W_SINE,H8W_SINE,H8W_SINE},
      {0,0,0,0,H8M_PD2,0,0,0}, {1,1,1,1,1,2,1,3}, {0,4,9,13,3,7,15,5},
      {122,92,118,86,110,80,100,70}, {18,28,22,30,20,32,16,26}, {84,78,82,74,80,70,76,68},
      {118,92,114,86,108,78,98,70}, {38,34,36,30,34,28,32,26}, {104,0,98,0,80,0,70,0},
      14, 72, 10, 68, 0, 0, H8F_LP12, 74, 22, 48 },
    /* 18: FM8 LEAD — Cutting mono sync + linear FM solo lead */
    { "FM8 LEAD", {10,3,9,4,18,2,1,0},
      {H8W_SAW,H8W_SINE,H8W_PLS25,H8W_SINE,H8W_CHEB3,H8W_SINE,H8W_TRI,H8W_SINE},
      {H8M_SYNC,H8M_FM,H8M_PW,0,0,0,0,0}, {1,1,2,1,1,3,2,4}, {0,5,0,11,4,0,8,0},
      {120,94,110,82,92,74,76,62}, {0,0,0,0,2,4,0,2}, {74,64,70,56,62,48,50,42},
      {112,88,106,78,90,64,68,52}, {26,22,24,20,22,18,18,16}, {112,0,78,0,54,0,24,0},
      12, 82, 18, 76, 1, 1, H8F_LP12, 98, 28, 36 },
    /* 19: KOTO PLK8 — Plucked eastern string with crisp harmonic transient */
    { "KOTO PLK8", {11,7,2,3,8,1,0,5},
      {H8W_BENT,H8W_SINE,H8W_SAWWRM,H8W_SINE,H8W_TRI,H8W_HALF,H8W_SINE,H8W_CRISP},
      {H8M_PD3,0,0,0,H8M_PD1,0,0,0}, {1,2,1,5,3,1,4,8}, {0,3,6,11,0,4,0,0},
      {122,88,110,78,86,110,68,56}, {0,0,0,0,0,0,0,0}, {84,52,74,40,56,78,44,24},
      {44,12,28,8,14,32,8,0}, {48,32,40,22,30,44,24,14}, {112,0,60,0,0,92,0,0},
      0, 76, 10, 72, 0, 2, H8F_LP12, 96, 24, 52 },
    /* 20: CHOIR 8OP — Formant Row vowel choir pad */
    { "CHOIR 8OP", {12,1,0,14,19,20,5,2},
      {H8W_VOW_A,H8W_VOW_O,H8W_VOW_E,H8W_SINE,H8W_FORM_C,H8W_SINE,H8W_SINE,H8W_PINK},
      {H8M_PW,H8M_PD3,H8M_PW,0,0,0,0,0}, {1,2,3,1,2,4,1,1}, {0,7,14,3,9,17,5,0},
      {120,112,106,82,76,70,64,48}, {18,22,24,26,28,30,24,18}, {94,92,90,86,84,80,78,72},
      {118,114,110,98,92,86,80,60}, {72,70,68,62,58,54,52,44}, {104,94,82,0,0,0,0,0},
      10, 62, 4, 78, 0, 3, H8F_BP12, 76, 22, 20 },
    /* 21: SHIMR TX8 — TX81Z crystal shimmer ambient pad */
    { "SHIMR TX8", {8,27,15,23,1,0,12,5},
      {H8W_TX3,H8W_SINE,H8W_TX7,H8W_SINE,H8W_TX5,H8W_SINE,H8W_GLASSH,H8W_SINE},
      {H8M_PD3,0,H8M_PW,H8M_PD1,0,H8M_FM,0,0}, {1,2,4,5,8,1,12,3}, {0,9,17,23,31,4,43,13},
      {120,84,82,76,72,114,66,68}, {22,20,24,22,28,24,28,20}, {98,92,94,88,86,96,82,84},
      {116,92,88,80,74,112,66,76}, {82,76,74,68,64,78,60,66}, {102,28,20,0,0,94,18,0},
      28, 74, 8, 84, 0, 3, H8F_LP12, 98, 22, 32 },
    /* 22: POLY BRAS8 — Warm lush 8-op polyphonic analog-FM brass */
    { "POLY BRAS8", {14,2,3,17,11,1,0,5},
      {H8W_SAWWRM,H8W_SINE,H8W_SAWFAT,H8W_SINE,H8W_TRI,H8W_SINE,H8W_SINE,H8W_SINE},
      {H8M_PD2,0,H8M_PD2,0,0,0,0,0}, {1,1,1,2,1,2,1,3}, {0,5,11,4,17,8,23,6},
      {120,90,116,84,108,80,102,72}, {16,24,18,26,20,28,14,22}, {82,76,80,72,78,68,74,66},
      {114,90,110,84,106,76,100,68}, {38,34,36,30,34,28,30,24}, {104,0,98,0,82,0,72,0},
      20, 68, 8, 72, 0, 0, H8F_LP12, 72, 24, 46 },
    /* 23: DX BELLS 8 — Sparkling crystalline 8-op chime bells */
    { "DX BELLS 8", {7,15,8,23,5,2,1,0},
      {H8W_SINE,H8W_CHIME,H8W_GLASSH,H8W_SINE,H8W_BELL17,H8W_TRI,H8W_SINE,H8W_SINE},
      {0,0,0,H8M_PD1,0,0,0,0}, {1,3,7,1,11,14,2,5}, {0,11,23,4,37,19,7,13},
      {122,88,84,116,78,72,94,68}, {0,0,0,0,0,0,0,0}, {90,72,62,86,52,44,76,58},
      {16,8,0,12,0,0,6,0}, {78,64,54,74,46,40,68,52}, {108,0,0,94,0,0,58,0},
      12, 76, 4, 68, 0, 1, H8F_BYPASS, 120, 8, 0 },
    /* 24: FLUTE 8OP — Breathy expressive woodwind lead */
    { "FLUTE 8OP", {4,3,10,18,2,11,5,0},
      {H8W_FLUTE,H8W_SINE,H8W_VOW_U,H8W_SINE,H8W_TRI,H8W_SINE,H8W_PINK,H8W_CRISP},
      {0,0,H8M_PW,0,0,0,0,0}, {1,2,1,3,2,1,1,2}, {0,2,5,0,3,0,7,0},
      {120,84,96,72,78,68,54,48}, {14,18,16,20,18,22,8,4}, {82,76,78,68,74,64,46,24},
      {112,96,104,76,92,68,42,16}, {32,28,30,24,26,22,20,16}, {114,0,56,0,28,0,24,0},
      6, 56, 4, 64, 1, 3, H8F_LP12, 92, 16, 22 },
    /* 25: GLASS PAD8 — Airy shimmering glass vector-like pad */
    { "GLASS PAD8", {0,1,12,20,25,31,14,5},
      {H8W_GLASSH,H8W_TRI,H8W_HOLLOW,H8W_SINE,H8W_ABS,H8W_SINE,H8W_VOW_I,H8W_SINE},
      {H8M_PW,H8M_PD1,H8M_PW,0,H8M_PD3,0,H8M_PW,0}, {1,2,1,3,4,1,2,6}, {0,6,13,3,19,8,25,11},
      {118,86,114,80,108,76,102,70}, {18,22,20,24,22,26,18,22}, {94,90,92,86,88,82,84,78},
      {114,102,110,96,106,90,102,84}, {72,68,70,64,66,60,62,56}, {96,58,92,48,84,40,72,30},
      48, 66, 8, 86, 0, 3, H8F_LP12, 102, 18, 28 },
    /* 26: WOOD PERC8 — Woody resonant mallet/kalimba percussive synth */
    { "WOOD PERC8", {2,7,3,6,0,1,4,5},
      {H8W_PARAB,H8W_SINE,H8W_HALF,H8W_SINE,H8W_REED,H8W_QUART,H8W_SINE,H8W_NOISE},
      {0,0,H8M_PD1,0,0,0,0,0}, {1,3,1,7,2,5,4,9}, {0,0,4,14,0,18,0,0},
      {122,86,112,76,90,66,70,54}, {0,0,0,0,0,0,0,0}, {68,30,58,20,44,16,30,14},
      {34,12,24,0,10,0,0,0}, {44,22,38,14,32,12,22,12}, {114,0,86,0,42,0,0,0},
      6, 72, 4, 64, 0, 1, H8F_LP12, 84, 20, 40 },
    /* 27: AIR CHOIR8 — Breathy formant choir pad with airy noise exciter */
    { "AIR CHOIR8", {12,1,0,14,19,20,5,2},
      {H8W_FORM_C,H8W_SINE,H8W_VOW_E,H8W_SINE,H8W_VOW_O,H8W_HALF,H8W_SINE,H8W_CRISP},
      {H8M_PW,H8M_PD3,H8M_PW,0,0,0,0,0}, {1,2,3,1,2,4,1,1}, {0,8,16,4,11,19,6,0},
      {120,112,108,84,78,72,68,50}, {16,20,22,24,26,28,22,16}, {94,92,90,86,84,80,78,70},
      {116,112,108,96,92,86,80,64}, {68,66,64,58,54,50,48,40}, {104,94,84,0,0,0,0,0},
      16, 66, 6, 80, 0, 3, H8F_LP12, 94, 18, 28 },
    /* 28: METL IND 8 — Industrial metallic FM clang & gong partials */
    { "METL IND 8", {15,13,5,28,8,1,0,4},
      {H8W_METCL,H8W_SAW,H8W_GONG,H8W_SINE,H8W_PLS12,H8W_SINE,H8W_CHEB5,H8W_NOISE},
      {H8M_FM,H8M_PD3,H8M_SYNC,0,H8M_PD2,0,0,0}, {1,2,3,5,7,11,13,17}, {0,29,47,61,73,83,91,17},
      {120,94,108,86,96,78,74,64}, {0,0,0,2,0,4,0,0}, {78,66,70,58,62,50,46,38},
      {68,44,50,28,36,20,16,10}, {52,44,48,36,40,30,26,22}, {112,82,0,0,64,0,0,0},
      24, 90, 24, 84, 0, 1, H8F_LP12, 104, 34, 36 },
    /* 29: WARM KEYS8 — Rich vintage 8-op hybrid electric keyboard */
    { "WARM KEYS8", {2,19,14,0,3,7,1,5},
      {H8W_SINE,H8W_TRI,H8W_PARAB,H8W_SINE,H8W_HALF,H8W_SINE,H8W_FLUTE,H8W_SINE},
      {H8M_PD1,0,0,0,H8M_PD2,0,0,0}, {1,1,1,6,2,3,1,8}, {0,3,6,2,9,5,12,4},
      {122,86,116,78,98,68,86,60}, {0,0,0,0,0,0,0,0}, {82,64,78,42,72,48,58,36},
      {54,22,46,0,32,0,24,0}, {48,40,46,28,42,30,36,24}, {108,0,98,0,60,0,38,0},
      8, 62, 6, 66, 0, 1, H8F_LP12, 92, 16, 30 },
    /* 30: DONK SUB8 — Hollow UK-garage FM donk bass */
    { "DONK SUB8",  {3,4,2,11,5,1,0,7},
      {H8W_SINE,H8W_SINFOLD,H8W_HOLLOW,H8W_SINE,H8W_SUBOCT,H8W_SINE,H8W_TRI,H8W_SINE},
      {0,H8M_PD1,0,0,0,0,0,0}, {0,2,1,4,1,3,2,5}, {0,0,2,0,0,4,0,0},
      {124,104,96,76,92,64,62,56}, {0,0,0,0,0,0,0,0}, {54,34,40,22,46,20,24,18},
      {72,8,12,0,36,0,0,0}, {22,16,18,14,20,14,12,12}, {116,0,38,0,32,0,0,0},
      4, 76, 10, 64, 1, 2, H8F_LP12, 68, 22, 48 },
    /* 31: STEEL DRM8 — Bright Caribbean steelpan metallic mallet */
    { "STEEL DRM8", {7,8,15,2,5,1,0,3},
      {H8W_SINE,H8W_CHIME,H8W_SINFOLD,H8W_SINE,H8W_BELLRG,H8W_TRI,H8W_SINE,H8W_SINE},
      {0,H8M_PD2,0,H8M_PD1,0,0,0,0}, {1,2,4,1,3,6,2,5}, {0,3,7,0,11,17,4,9},
      {122,94,88,112,78,68,84,60}, {0,0,0,0,0,0,0,0}, {82,66,58,76,48,38,60,44},
      {44,18,12,32,12,8,18,12}, {46,36,30,42,26,20,34,22}, {112,0,0,88,0,0,42,0},
      10, 74, 8, 68, 0, 2, H8F_HP12, 14, 24, 0 },
};
#define H8_NPRESET (sizeof(H8_PRESETS) / sizeof(H8_PRESETS[0]))

typedef struct {
    uint32_t ph[H8_NOP];
    int32_t  env[H8_NOP];
    int32_t  g[H8_NOP];
    int16_t  y1[H8_NOP], y2[H8_NOP];
    uint16_t env_tmr[H8_NOP];
    uint8_t  st[H8_NOP];
    uint8_t  prev_msb[H8_NOP];
    int16_t  m_prev[H8_NOP];
    adaa1_q15_t kfb_adaa[H8_NOP];
#if !defined(__PI32V2__)
    dsp_hiir_2x_t hiir;
#endif
    float    svf_ic1, svf_ic2;
    uint8_t  note_key;
    uint8_t  live;
    uint32_t rnd;
} h8_voice_t;

typedef struct {
    h8_voice_t v[H8_POLY];
} h8_part_t;

ENG_MEM_FITS("HYPER8", sizeof(h8_part_t));

typedef struct {
    uint8_t  n[H8_NOP];
    uint8_t  src[H8_NOP][H8_NOP];
    int16_t  amt[H8_NOP][H8_NOP];
    int16_t  outg[H8_NOP];
    uint32_t ratio[H8_NOP];
    uint8_t  wave[H8_NOP];
    uint8_t  mode[H8_NOP];
    uint8_t  adsr[H8_NOP][4];
    int32_t  elvl_bias;
    int32_t  pw_bias;
    uint16_t gain_q8;
    uint8_t  carriers;
    uint8_t  flt_mode, flt_cut, flt_res, flt_env;
    uint8_t  ok;
    int16_t  e_cache[8];
#if H8_KERNEL_EXT
    uint8_t  kernel_fb;
    uint8_t  kernel_fb_cache;
#endif
} h8_eff_t;

static uint32_t h8_isqrt(uint32_t v)
{
    uint32_t r = 0u, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
        b >>= 2;
    }
    return r;
}

static h8_eff_t h8_eff[NPART];
static int16_t  h8_preset_seen[NPART];

static void h8_load_preset(uint32_t tr, uint32_t pi)
{
    const h8_preset_def_t *hp = &H8_PRESETS[pi % H8_NPRESET];
    ul_h8_trk_t *c = &ul_h8_cfg[tr % NTRK];
    uint32_t i;
#if H8_KERNEL_EXT
    uint8_t saved_kfb = c->kernel_fb;
#endif
    memset(c, 0, sizeof(*c));
#if H8_KERNEL_EXT
    c->kernel_fb = saved_kfb;
#endif
    for (i = 0; i < H8_MORPH_SLOTS; i++) c->morph_algs[i] = hp->morph_algs[i] % H8_NALG;
    for (i = 0; i < H8_NOP; i++) {
        c->op[i].wave     = hp->op_wave[i];
        c->op[i].mode     = hp->op_mode[i];
        c->op[i].coarse   = hp->op_coarse[i];
        c->op[i].fine     = hp->op_fine[i];
        c->op[i].level    = hp->op_lvl[i];
        c->op[i].env_lvl  = hp->op_lvl[i];
        c->op[i].adsr[0]  = hp->op_atk[i];
        c->op[i].adsr[1]  = hp->op_dec[i];
        c->op[i].adsr[2]  = hp->op_sus[i];
        c->op[i].adsr[3]  = hp->op_rel[i];
        c->op[i].vel_sens = 24u;
        c->op[i].dec_shape = hp->dec_shape;
        c->direct_out[i]  = hp->direct_out[i];
    }
    c->flt_mode = hp->flt_mode;
    c->flt_cut  = hp->flt_cut;
    c->flt_res  = hp->flt_res;
    c->flt_env  = hp->flt_env;
}

static void h8_compile(uint32_t tr, const int16_t *e)
{
    const ul_h8_trk_t *c = &ul_h8_cfg[tr % NTRK];
    h8_eff_t *f = &h8_eff[tr % NPART];
    int32_t morph = clamp(e[1], 0, 127);
    int32_t modk  = clamp(e[2], 0, 127);
    int32_t fb    = clamp(e[3], -64, 63);
    int32_t pw_p  = clamp(e[4], 0, 127);
    int32_t elvl  = clamp(e[5], -64, 63);
    int32_t etim  = clamp(e[6], -64, 63);
    int32_t dtn   = clamp(e[7], 0, 127);

    /* Algo Morph interpolation index: 0..127 -> slots 0.00..7.00 */
    int32_t m_q8 = (morph * (int32_t)((H8_MORPH_SLOTS - 1u) << 8)) / 127;
    uint32_t sl0 = (uint32_t)clamp(m_q8 >> 8, 0, (int32_t)H8_MORPH_SLOTS - 2);
    int32_t frac = m_q8 & 255;
    uint32_t a0 = c->morph_algs[sl0] % H8_NALG;
    uint32_t a1 = c->morph_algs[sl0 + 1u] % H8_NALG;

    uint32_t d, s, k;
    uint8_t cars = 0u;

    for (d = 0; d < H8_NOP; d++) {
        f->n[d] = 0u;
        int32_t car0 = ((H8_ALGS[a0][8] >> d) & 1u) ? 100 : (int32_t)c->direct_out[d];
        int32_t car1 = ((H8_ALGS[a1][8] >> d) & 1u) ? 100 : (int32_t)c->direct_out[d];
        int32_t cout = c->active_custom ? (int32_t)c->direct_out[d] : ((car0 * (256 - frac) + car1 * frac) >> 8);
        f->outg[d] = (int16_t)(clamp(cout, 0, 127) * 256);
        if (cout > 4) cars |= (uint8_t)(1u << d);

        for (s = 0; s < H8_NOP; s++) {
            int32_t w;
            if (c->active_custom) {
                w = (int32_t)c->mat[d][s];
            } else {
                int32_t w0 = ((H8_ALGS[a0][d] >> s) & 1u) ? (s == d ? 46 : 96) : 0;
                int32_t w1 = ((H8_ALGS[a1][d] >> s) & 1u) ? (s == d ? 46 : 96) : 0;
                w = (w0 * (256 - frac) + w1 * frac) >> 8;
                if (c->mat[d][s]) w = (w + c->mat[d][s]) >> 1;
            }
            if (s == d) {
                /* Only apply feedback to designated feedback operator(s), never globally to all 8 ops */
                if (w > 0) w = clamp(w + fb, 0, 140);
                else w = 0;
            } else {
                w = (w * modk) >> 6;
            }
            if (w <= 0) continue;
            w = clamp(w, 1, 255);
            f->src[d][f->n[d]] = (uint8_t)s;
            /* Recalibrated PM index: nominal w=96 -> 240 (~2.95 rad at full mod), self-fb -> w */
            f->amt[d][f->n[d]++] = (int16_t)(s == d ? w : ((w * 5) >> 1));
        }

        const h8_op_t *op = &c->op[d];
        f->wave[d] = op->wave % H8W_N;
        f->mode[d] = op->mode;
        uint32_t co = op->coarse > 31u ? 31u : op->coarse;
        uint32_t fn = op->fine > 99u ? 99u : op->fine;
        uint32_t r  = co ? (co << 16) : (1u << 15);
        r += (uint32_t)(((uint64_t)r * fn) * 655u >> 16);
        if (dtn) r += (uint32_t)(((d & 1u) ? -1 : 1) * (int32_t)(r >> 13) * dtn / 28);
        f->ratio[d] = r;

        for (k = 0; k < 4u; k++) {
            int32_t av = (int32_t)op->adsr[k];
            if ((k == 1u || k == 3u) && etim != 0) av += etim; /* Global Env Time Bias */
            f->adsr[d][k] = (uint8_t)clamp(av, 0, 127);
        }
    }

    f->carriers = cars ? cars : 1u;
    f->elvl_bias = elvl;
    f->pw_bias = pw_p;
    f->flt_mode = c->flt_mode % H8F_N;
    f->flt_cut  = c->flt_cut;
    f->flt_res  = c->flt_res;
    f->flt_env  = c->flt_env;
    {
        uint32_t car_e2 = 0u, ncar = 0u;
        for (d = 0; d < H8_NOP; d++) {
            if (f->outg[d] > 0) {
                int32_t lv = clamp((int32_t)c->op[d].level, 0, 127);
                int32_t cg = (FMX_LVL[lv] * f->outg[d]) >> 15;
                if (cg > 256) {
                    uint32_t cg8 = (uint32_t)(cg >> 7);
                    car_e2 += cg8 * cg8;
                    ncar++;
                }
            }
        }
        uint32_t rms_q8 = h8_isqrt(car_e2);
        if (rms_q8 < 48u) rms_q8 = 48u;
        /* Calibrate carrier sum for 0.14..0.22 RMS pocket with peak headroom < 0.85 */
        uint32_t tgt_q8 = (ncar <= 1u) ? 330u : (ncar == 2u ? 300u : (ncar <= 4u ? 275u : 290u));
        f->gain_q8 = (uint16_t)clamp((int32_t)((tgt_q8 * 256u) / rms_q8), 220, 620);
    }
    for (k = 0; k < 8u; k++) f->e_cache[k] = e[k];
#if H8_KERNEL_EXT
    f->kernel_fb = (uint8_t)clamp((int32_t)c->kernel_fb, 0, 127);
    f->kernel_fb_cache = c->kernel_fb;
#endif
    f->ok = 1u;
}

static void h8_block(track_t *t)
{
    uint32_t tr = (uint32_t)(t - trk), k;
    if (tr >= NPART) return;
    fmx_mip_ensure();
    int16_t s = (int16_t)clamp(t->p[P_E0], 0, (int32_t)H8_NPRESET - 1);
    if (h8_preset_seen[tr] != s + 1) {
        int initial_sync = (h8_preset_seen[tr] == 0);
        uint8_t dly[H8_NOP], hld[H8_NOP], elp[H8_NOP], eq[H8_NOP];
        if (initial_sync) {
            for (k = 0; k < H8_NOP; k++) {
                dly[k] = ul_h8_cfg[tr].op[k].delay;
                hld[k] = ul_h8_cfg[tr].op[k].hold;
                elp[k] = ul_h8_cfg[tr].op[k].env_loop;
                eq[k]  = ul_h8_cfg[tr].op[k].env_quant;
            }
        }
        h8_preset_seen[tr] = (int16_t)(s + 1);
        if (!ul_h8_cfg[tr].active_custom) {
            h8_load_preset(tr, (uint32_t)s);
            if (initial_sync) {
                for (k = 0; k < H8_NOP; k++) {
                    ul_h8_cfg[tr].op[k].delay     = dly[k];
                    ul_h8_cfg[tr].op[k].hold      = hld[k];
                    ul_h8_cfg[tr].op[k].env_loop  = elp[k];
                    ul_h8_cfg[tr].op[k].env_quant = eq[k];
                }
            }
        }
        h8_eff[tr].ok = 0u;
    }
    int dirty = !h8_eff[tr].ok;
    for (k = 0; k < 8u; k++)
        if (h8_eff[tr].e_cache[k] != t->p[P_E0 + k]) { dirty = 1; break; }
#if H8_KERNEL_EXT
    if (!dirty && h8_eff[tr].kernel_fb_cache != ul_h8_cfg[tr].kernel_fb)
        dirty = 1;
#endif
    if (dirty) h8_compile(tr, &t->p[P_E0]);
}

static inline h8_voice_t *h8_voice(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    h8_part_t *P = p < NPART ? (h8_part_t *)ENG_MEM(p) : 0;
    return P ? &P->v[(uint32_t)(v - t->v) % H8_POLY] : 0;
}

static inline uint16_t h8_dahdsr_blocks(uint8_t val)
{
    uint32_t v = val > 127u ? 127u : val;
    if (!v) return 0u;
    uint32_t max_blk = (2u * (uint32_t)FS) / (uint32_t)CTL;
    uint32_t blk = (v * v * max_blk + 8064u) / (127u * 127u);
    return (uint16_t)(blk ? blk : 1u);
}

static inline int32_t h8_env_tick(int32_t *e, uint8_t *st, uint16_t *tmr,
                                    const uint8_t *adsr, const h8_op_t *op, int gate)
{
    uint8_t dly = op->delay;
    uint8_t hld = op->hold;
    uint8_t lp  = op->env_loop;
    uint8_t qnt = op->env_quant;
    uint8_t dsh = op->dec_shape;

    if (!dly && !hld && !lp && !qnt && !dsh && *st <= 3u)
        return st_hy_env(e, st, adsr, gate);

    int32_t sus = (int32_t)(adsr[2] & 127u) << 17;
    uint16_t delay_blk = h8_dahdsr_blocks(dly);
    uint16_t hold_blk  = h8_dahdsr_blocks(hld);

    if (!gate && *st && *st != 3u)
        *st = 3u;

    switch (*st) {
    case 4: /* Pre-attack Delay */
        *e = 0;
        if (*tmr < delay_blk) {
            (*tmr)++;
            if (*tmr >= delay_blk) {
                *st = 1u;
                *tmr = 0u;
            }
            break;
        }
        *st = 1u;
        *tmr = 0u;
        /* fall through if delay_blk == 0 */
    case 1: /* Attack */
        *e += (int32_t)ul_env_lin(adsr[0]);
        if (*e >= (1 << 24)) {
            *e = 1 << 24;
            if (hold_blk > 0u) {
                *st = 5u;
                *tmr = 0u;
            } else {
                *st = 2u;
                *tmr = 0u;
            }
        }
        break;
    case 5: /* Peak Hold */
        *e = 1 << 24;
        if (*tmr < hold_blk) {
            (*tmr)++;
            if (*tmr >= hold_blk) {
                *st = 2u;
                *tmr = 0u;
            }
        } else {
            *st = 2u;
            *tmr = 0u;
        }
        break;
    case 2: /* Decay / Sustain (with optional Loop) */
        if (lp == 1u) { /* STAGE D->A loop */
            *e += mulq16(sus - *e, ul_env_exp(adsr[1]));
            if (gate && *e <= sus + (1 << 16)) {
                *st = 1u;
                *tmr = 0u;
            }
        } else if (lp == 2u) { /* FULL A..D loop while gate held */
            *e += mulq16(0 - *e, ul_env_exp(adsr[1]));
            if (gate && *e <= (1 << 16)) {
                *e = 0;
                *tmr = 0u;
                *st = (delay_blk > 0u) ? 4u : 1u;
            }
        } else {
            uint8_t dec_idx = adsr[1];
            if (dsh == 1u) dec_idx = (uint8_t)clamp((int32_t)dec_idx - 8, 0, 127);       /* Punchy exp decay */
            else if (dsh == 2u) dec_idx = (uint8_t)clamp((int32_t)dec_idx - 16, 0, 127); /* Snappy pluck decay */
            else if (dsh == 3u) dec_idx = (uint8_t)clamp((int32_t)dec_idx + 10, 0, 127); /* Warm log decay */
            *e += mulq16(sus - *e, ul_env_exp(dec_idx));
        }
        break;
    case 3: /* Release */
        *e -= mulq16(*e, ul_env_exp(adsr[3]));
        if (*e < (1 << 12)) {
            *e = 0;
            *st = 0u;
            *tmr = 0u;
        }
        break;
    default:
        *e = 0;
        *tmr = 0u;
        break;
    }

    int32_t q = *e >> 9;
    if (qnt > 0u) {
        int32_t nq = (int32_t)(qnt > 15u ? 15u : qnt);
        int32_t bin = (q * nq + 16384) >> 15;
        if (bin > nq) bin = nq;
        q = (bin << 15) / nq;
    }
    return q;
}

static void h8_note_on(track_t *t, voice_t *v)
{
    h8_voice_t *x = h8_voice(t, v);
    uint32_t tr = (uint32_t)(t - trk), k;
    if (!x) return;
    if (tr < NPART) h8_block(t);
    if (!x->live || (!v->env && !v->env_out)) {
        memset(x, 0, sizeof *x);
        x->rnd = 0x5F3759DFu * ((uint32_t)v->note + 1u);
#if !defined(__PI32V2__)
        dsp_hiir_2x_init(&x->hiir);
#endif
    }
    x->live = 1u;
    x->note_key = v->note;
    x->svf_ic1 = 0.0f;
    x->svf_ic2 = 0.0f;
    for (k = 0; k < H8_NOP; k++) {
        uint8_t dly = (tr < NPART) ? ul_h8_cfg[tr].op[k].delay : 0u;
        x->env_tmr[k] = 0u;
        if (dly > 0u) {
            x->env[k] = 0;
            x->st[k] = 4u;
        } else {
            x->st[k] = 1u;
        }
    }
}

static int h8_done(track_t *t, voice_t *v)
{
    h8_voice_t *x = h8_voice(t, v);
    uint32_t tr = (uint32_t)(t - trk), k;
    if (!x || !x->live || tr >= NPART) return 1;
    uint32_t car = h8_eff[tr].carriers;
    for (k = 0; k < H8_NOP; k++)
        if (((car >> k) & 1u) && x->st[k]) return 0;
    x->live = 0u;
    return 1;
}

static int16_t h8_ext_wt[50][256] __attribute__((section(".pool")));
static uint8_t h8_ext_wt_ready = 0u;

static void h8_build_ext_tables(void)
{
    uint32_t wi, n;
    for (wi = 0u; wi < 50u; wi++) {
        uint32_t w = 14u + wi;
        int32_t pk = 1;
        int32_t tmp[256];
        for (n = 0u; n < 256u; n++) {
            float ph = (float)n * (1.0f / 256.0f);
            float rad = ph * 6.28318530718f;
            float s1 = fm_sinf(rad);
            float v = 0.0f;
            switch (w) {
            case H8W_TX2:   v = (ph < 0.5f) ? s1 : 0.0f; break;
            case H8W_TX3:   v = fm_fabsf(s1); break;
            case H8W_TX4:   v = (ph < 0.5f) ? fm_sinf(2.0f * rad) : 0.0f; break;
            case H8W_TX5:   v = (ph < 0.25f) ? fm_sinf(4.0f * rad) : (ph < 0.5f ? -fm_sinf(4.0f * rad) : 0.0f); break;
            case H8W_TX6:   v = fm_sinf(2.0f * rad) * (ph < 0.5f ? 1.0f : -0.5f); break;
            case H8W_TX7:   v = 0.65f * s1 + 0.35f * fm_sinf(2.0f * rad) + 0.25f * fm_sinf(4.0f * rad); break;
            case H8W_TX8: { int q = (int)(ph * 8.0f); v = fm_sinf(((float)q + 0.5f) * (6.2831853f / 8.0f)); break; }
            case H8W_PARAB: { float x = ph * 2.0f - 1.0f; v = 1.0f - 2.0f * x * x; break; }
            case H8W_ORG84:  v = 0.65f * s1 + 0.45f * fm_sinf(2.0f * rad); break;
            case H8W_ORG822: v = 0.55f * s1 + 0.35f * fm_sinf(3.0f * rad) + 0.30f * fm_sinf(4.0f * rad); break;
            case H8W_ORGFULL:v = 0.45f * s1 + 0.30f * fm_sinf(2.0f * rad) + 0.22f * fm_sinf(3.0f * rad) + 0.20f * fm_sinf(4.0f * rad) + 0.14f * fm_sinf(6.0f * rad); break;
            case H8W_REED:   v = 0.55f * s1 + 0.32f * fm_sinf(3.0f * rad) + 0.22f * fm_sinf(5.0f * rad) + 0.12f * fm_sinf(7.0f * rad); break;
            case H8W_FLUTE:  v = 0.78f * s1 + 0.22f * fm_sinf(2.0f * rad) + 0.06f * fm_sinf(3.0f * rad); break;
            case H8W_CHIME:  v = 0.62f * s1 + 0.34f * fm_sinf(2.756f * rad) + 0.18f * fm_sinf(5.404f * rad); break;
            case H8W_BELL17: v = 0.60f * s1 + 0.28f * fm_sinf(7.0f * rad) + 0.16f * fm_sinf(14.0f * rad); break;
            case H8W_METCL:  v = 0.48f * s1 + 0.36f * fm_sinf(2.41f * rad) + 0.28f * fm_sinf(3.87f * rad) + 0.20f * fm_sinf(6.13f * rad); break;
            case H8W_SUBOCT: v = 0.62f * s1 + 0.44f * fm_sinf(2.0f * rad) + 0.18f * fm_sinf(3.0f * rad); break;
            case H8W_FIFTH:  v = 0.65f * s1 + 0.48f * fm_sinf(1.5f * rad) + 0.20f * fm_sinf(3.0f * rad); break;
            case H8W_VOW_A:  v = 0.45f * s1 + 0.42f * fm_sinf(3.0f * rad) + 0.35f * fm_sinf(5.0f * rad) + 0.18f * fm_sinf(9.0f * rad); break;
            case H8W_VOW_E:  v = 0.50f * s1 + 0.38f * fm_sinf(2.0f * rad) + 0.32f * fm_sinf(7.0f * rad) + 0.16f * fm_sinf(11.0f * rad); break;
            case H8W_VOW_I:  v = 0.58f * s1 + 0.22f * fm_sinf(2.0f * rad) + 0.34f * fm_sinf(10.0f * rad); break;
            case H8W_VOW_O:  v = 0.62f * s1 + 0.42f * fm_sinf(2.0f * rad) + 0.22f * fm_sinf(4.0f * rad); break;
            case H8W_VOW_U:  v = 0.72f * s1 + 0.32f * fm_sinf(2.0f * rad) + 0.10f * fm_sinf(5.0f * rad); break;
            case H8W_FORM_N: v = 0.40f * s1 + 0.44f * fm_sinf(4.0f * rad) + 0.36f * fm_sinf(6.0f * rad) + 0.20f * fm_sinf(8.0f * rad); break;
            case H8W_FORM_C: v = 0.54f * s1 + 0.32f * fm_sinf(2.0f * rad) + 0.24f * fm_sinf(3.0f * rad) + 0.16f * fm_sinf(5.0f * rad); break;
            case H8W_FORM_B: v = 0.42f * s1 + 0.36f * fm_sinf(2.0f * rad) + 0.30f * fm_sinf(3.0f * rad) + 0.24f * fm_sinf(4.0f * rad) + 0.18f * fm_sinf(5.0f * rad); break;
            case H8W_CHEB2:  v = 0.65f * s1 + 0.35f * (2.0f * s1 * s1 - 1.0f); break;
            case H8W_CHEB3:  v = 0.55f * s1 + 0.45f * (4.0f * s1 * s1 * s1 - 3.0f * s1); break;
            case H8W_CHEB4:  v = 0.50f * s1 + 0.45f * fm_cosf(4.0f * rad); break;
            case H8W_CHEB5:  v = 0.48f * s1 + 0.32f * fm_sinf(3.0f * rad) + 0.32f * fm_sinf(5.0f * rad); break;
            case H8W_SYNCPK: v = fm_sinf(rad * 3.5f) * (1.0f - ph); break;
            case H8W_SAWWRM: { float a = 0.0f; for (int h = 1; h <= 8; h++) a += fm_sinf((float)h * rad) / (float)h; v = a * 0.55f; break; }
            case H8W_SAWFAT: { float a = 0.0f; for (int h = 1; h <= 16; h++) a += fm_sinf((float)h * rad) / (float)h; v = a * 0.55f; break; }
            case H8W_PLS25:  { float a = 0.0f; for (int h = 1; h <= 12; h++) if (h % 4 != 0) a += fm_sinf((float)h * rad) / (float)h; v = a * 0.65f; break; }
            case H8W_PLS12:  { float a = 0.0f; for (int h = 1; h <= 14; h++) if (h % 8 != 0) a += fm_sinf((float)h * rad) / (float)h; v = a * 0.55f; break; }
            case H8W_TRIFLD: v = fm_sinf(2.4f * (ph < 0.5f ? (4.0f * ph - 1.0f) : (3.0f - 4.0f * ph))); break;
            case H8W_SINFOLD:v = fm_sinf(3.1f * s1); break;
            case H8W_HARD:   v = fm_tanhf(2.8f * s1); break;
            case H8W_RESPK:  v = 0.30f * s1 + 0.48f * fm_sinf(5.0f * rad) + 0.42f * fm_sinf(6.0f * rad) + 0.25f * fm_sinf(7.0f * rad); break;
            case H8W_RESNT:  { float a = 0.0f; for (int h = 1; h <= 12; h++) if (h < 3 || h > 5) a += fm_sinf((float)h * rad) / (float)h; v = a * 0.65f; break; }
            case H8W_BIT4:   v = (float)((int)(s1 * 7.0f)) / 7.0f; break;
            case H8W_STAIR8: v = (float)((int)((1.0f - 2.0f * ph) * 4.0f)) / 4.0f; break;
            case H8W_BELLRG: v = s1 * fm_cosf(3.41f * rad); break;
            case H8W_GONG:   v = 0.45f * s1 + 0.32f * fm_sinf(1.59f * rad) + 0.28f * fm_sinf(2.92f * rad) + 0.22f * fm_sinf(4.15f * rad); break;
            case H8W_PINK:   v = 0.55f * s1 + 0.28f * fm_sinf(3.0f * rad + 0.7f) + 0.22f * fm_sinf(7.0f * rad + 1.9f) + 0.16f * fm_sinf(11.0f * rad + 2.4f); break;
            case H8W_CRISP:  v = 0.35f * s1 + 0.30f * fm_sinf(6.0f * rad + 1.1f) + 0.28f * fm_sinf(9.0f * rad + 0.4f) + 0.24f * fm_sinf(13.0f * rad); break;
            case H8W_WARPS:  v = fm_sinf(rad + 0.65f * fm_sinf(rad)); break;
            case H8W_OCTSAW: { float a = 0.0f; for (int h = 1; h <= 8; h++) a += (fm_sinf((float)h * rad) + 0.6f * fm_sinf((float)(h * 2) * rad)) / (float)h; v = a * 0.42f; break; }
            case H8W_GLASSH: v = 0.50f * s1 + 0.28f * fm_sinf(4.0f * rad) + 0.26f * fm_sinf(8.0f * rad) + 0.22f * fm_sinf(12.0f * rad); break;
            case H8W_HYPR:
            default:         v = 0.42f * s1 + 0.30f * fm_sinf(2.0f * rad) + 0.26f * fm_sinf(3.0f * rad) + 0.22f * fm_sinf(5.0f * rad) + 0.16f * fm_sinf(8.0f * rad); break;
            }
            int32_t q = (int32_t)(v * 32000.0f);
            tmp[n] = q;
            int32_t aq = q < 0 ? -q : q;
            if (aq > pk) pk = aq;
        }
        /* Normalize each table cleanly to ~31500 peak */
        for (n = 0u; n < 256u; n++)
            h8_ext_wt[wi][n] = (int16_t)((tmp[n] * 31500) / pk);
    }
    h8_ext_wt_ready = 1u;
}

static inline int32_t h8_wave_eval(uint32_t w, uint32_t ph, uint8_t band, uint32_t *rnd)
{
    switch (w) {
    case H8W_SINE:   return sine_i(ph);
    case H8W_NOISE:
        *rnd = *rnd * 1664525u + 1013904223u;
        return (int32_t)(*rnd >> 16) - 32768;
    case H8W_BENT:
        return fmx_mip_lookup(FMIP_BENT, band, ph);
    case H8W_HOLLOW:
        return band >= 5u ? sine_i(ph) : ((sine_i(ph) * 3 + sine_i(ph * 3u)) >> 2);
    case H8W_SUPERSW:
        return (fmx_mip_lookup(FMIP_SAW, band, ph) + fmx_mip_lookup(FMIP_SAW, band, ph + 0x20000000u) / 2) * 2 / 3;
#if H8_WAVE_WT
    case H8W_KFOLD:
        return fmx_mip_lookup(FMIP_KFOLD, band, ph);
    case H8W_KHYPR:
        return fmx_mip_lookup(FMIP_KHYPR, band, ph);
#endif
    default: {
        if (w >= 14u && w < H8W_N) {
            if (!h8_ext_wt_ready) h8_build_ext_tables();
            const int16_t *T = h8_ext_wt[w - 14u];
            uint32_t i = ph >> 24;
            int32_t a = T[i], b = T[(i + 1u) & 255u];
            int32_t v = a + (((b - a) * (int32_t)((ph >> 9) & 0x7FFFu)) >> 15);
            /* Nyquist-aware smoothing on upper bands */
            if (band >= 4u) {
                int32_t s = sine_i(ph);
                uint32_t bl = (band >= 6u) ? 3u : (band - 3u);
                v = v + (((s - v) * (int32_t)bl) >> 2);
            }
            return v;
        }
        if (w >= FXW_TRI && w <= FXW_SIN8) {
            if (band > 0u || w == FXW_HALF || w == FXW_ABS || w == FXW_QUART)
                return fmx_mip_lookup(w - 1u, band, ph);
        }
        const int16_t *T = FMX_WAVE[w < FMX_WN ? w : FXW_SINE];
        uint32_t i = ph >> 22;
        int32_t a = T[i], b = T[(i + 1u) & (FMX_TN - 1u)];
        return a + (((b - a) * (int32_t)((ph >> 7) & 0x7FFFu)) >> 15);
    }
    }
}

static inline int32_t h8_blamp_ph(uint32_t ph, uint32_t corner_ph, uint32_t inc, float slope_jump)
{
    if (inc < 4096u || inc >= 0x70000000u)
        return 0;
    uint32_t d = ph - corner_ph;
    uint32_t ad = (d <= 0x80000000u) ? d : (0u - d);
    if (ad < inc) {
        float c = 1.0f - (float)ad / (float)inc;
        float dt = (float)inc * (1.0f / 4294967296.0f);
        return (int32_t)(4294967296.0f * (1.0f / 6.0f) * slope_jump * dt * (c * c * c));
    }
    return 0;
}

/* Pulse-Width & Phase Distortion nonlinear phase remapper with PolyBLAMP corner smoothing */
static inline uint32_t h8_warp_phase(uint32_t mode, uint32_t ph, int32_t mod_acc, int32_t pw_bias, uint32_t inc)
{
    uint32_t m = mode & 7u;
    int32_t amt = clamp((pw_bias - 64) * 5 + (mod_acc >> 8), -460, 460); /* Q9 +/-90% */
    if (m == H8M_PW) {
        /* Duty = 512 + amt (range ~52..972 out of 1024) */
        uint32_t duty = (uint32_t)(512 + amt);
        uint32_t p10 = ph >> 22;
        uint32_t wph = (p10 < duty)
                     ? (uint32_t)(((uint64_t)ph * 512u) / duty)
                     : (0x80000000u + (uint32_t)(((uint64_t)(ph - (duty << 22)) * 512u) / (1024u - duty)));
        float m1 = 512.0f / (float)duty;
        float m2 = 512.0f / (float)(1024u - duty);
        int32_t bl = h8_blamp_ph(ph, duty << 22, inc, m2 - m1) + h8_blamp_ph(ph, 0u, inc, m1 - m2);
        return wph + (uint32_t)bl;
    }
    if (m == H8M_PD1) { /* Resonant Square knee */
        uint32_t knee = (uint32_t)clamp(256 - (amt >> 1), 32, 480);
        uint32_t p10 = ph >> 22;
        uint32_t wph;
        if (p10 < knee) wph = (uint32_t)(((uint64_t)ph * 256u) / knee);
        else if (p10 < 512u) wph = 0x40000000u;
        else if (p10 < 512u + knee) wph = 0x40000000u + (uint32_t)(((uint64_t)(ph - 0x80000000u) * 512u) / knee);
        else wph = 0xC0000000u;
        float s1 = 256.0f / (float)knee;
        float s2 = 512.0f / (float)knee;
        int32_t bl = h8_blamp_ph(ph, knee << 22, inc, -s1)
                   + h8_blamp_ph(ph, 0x80000000u, inc, s2)
                   + h8_blamp_ph(ph, (512u + knee) << 22, inc, -s2)
                   + h8_blamp_ph(ph, 0u, inc, s1);
        return wph + (uint32_t)bl;
    }
    if (m == H8M_PD2) { /* Sawtooth knee */
        uint32_t knee = (uint32_t)clamp(512 + amt, 64, 960);
        uint32_t p10 = ph >> 22;
        uint32_t wph = (p10 < knee)
                     ? (uint32_t)(((uint64_t)ph * 512u) / knee)
                     : (0x80000000u + (uint32_t)(((uint64_t)(ph - (knee << 22)) * 512u) / (1024u - knee)));
        float m1 = 512.0f / (float)knee;
        float m2 = 512.0f / (float)(1024u - knee);
        int32_t bl = h8_blamp_ph(ph, knee << 22, inc, m2 - m1) + h8_blamp_ph(ph, 0u, inc, m1 - m2);
        return wph + (uint32_t)bl;
    }
    if (m == H8M_PD3) { /* Double-pulse / formant fold */
        int32_t mul = 1024 + (amt < 0 ? -amt * 3 : amt * 3);
        return (uint32_t)(((uint64_t)ph * (uint32_t)mul) >> 10);
    }
    return ph;
}

static void h8_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t tr = (uint32_t)(t - trk), i, k;
    h8_voice_t *x = h8_voice(t, v);
    if (!x || tr >= NPART || !n) return;
    const h8_eff_t *f = &h8_eff[tr];
    const ul_h8_trk_t *cfg = &ul_h8_cfg[tr];
    if (!f->ok) return;
    fmx_mip_ensure();

    uint32_t inc[H8_NOP];
    int32_t  g0[H8_NOP], dg[H8_NOP], vel = v->vel;
    uint8_t  band[H8_NOP];
    uint32_t act = 0u;
    int32_t  shp = clamp(((m->shape - (64 << 8)) >> 8) + (m->cutoff >> 8), -60, 63);
    int16_t  amt[H8_NOP][H8_NOP];

    for (k = 0; k < H8_NOP; k++) {
        const h8_op_t *op = &cfg->op[k];
        int32_t e = h8_env_tick(&x->env[k], &x->st[k], &x->env_tmr[k], f->adsr[k], op, v->gate);
        uint32_t j;
        for (j = 0; j < f->n[k]; j++) {
            amt[k][j] = (int16_t)(f->src[k][j] == k || !shp ? f->amt[k][j] :
                                  clamp((f->amt[k][j] * (64 + shp)) >> 6, 0, 2040));
        }
        int32_t lv = (int32_t)op->level;
        if (!((f->carriers >> k) & 1u)) lv += f->elvl_bias; /* Osc Env Level Bias */
        int32_t g = FMX_LVL[clamp(lv, 0, 127)];
        g = (g * e) >> 15;
        if (op->vel_sens)
            g = (int32_t)(((int64_t)g * (32768 - (int32_t)op->vel_sens * (127 - vel) * 2)) >> 15);
        g0[k] = x->g[k];
        dg[k] = (g - g0[k]) / (int32_t)n;
        x->g[k] = g;
        inc[k] = (uint32_t)(((uint64_t)m->inc * f->ratio[k]) >> 16);
        if (inc[k] > 0x7FFFFFFFu) inc[k] = 0x7FFFFFFFu;
        band[k] = fmx_mip_band(inc[k]);
        if (g0[k] | g) {
            act |= (1u << k);
        } else {
            x->ph[k] += inc[k] * n;
            x->y1[k] = x->y2[k] = 0;
        }
    }

    uint32_t inc_s[H8_NOP];
    uint8_t  band_s[H8_NOP];
    uint32_t os_n = 1u;
#if !defined(__PI32V2__)
#if H8_KERNEL_EXT
    if (f->kernel_fb > 0) os_n = 2u;
#endif
    for (k = 0; k < H8_NOP; k++) {
        if (((act >> k) & 1u)) {
            uint32_t md = f->mode[k] & 7u;
            if (md == H8M_FM || (md == H8M_PM && f->n[k] > 0u) || md >= H8M_PW)
                os_n = 2u;
        }
    }
#endif
    for (k = 0; k < H8_NOP; k++) {
        inc_s[k] = (os_n == 2u) ? (inc[k] >> 1) : inc[k];
        band_s[k] = (os_n == 2u) ? fmx_mip_band(inc_s[k]) : band[k];
    }

    /* Per-voice ZDF multimode SVF coefficients (computed once per 32-sample block) */
    uint8_t flt_m = f->flt_mode;
    float svf_g = 0.0f, svf_k = 1.8f, svf_a1 = 0.0f, svf_a2 = 0.0f, svf_a3 = 0.0f;
    if (flt_m != H8F_BYPASS) {
        float env01 = (float)x->env[0] * (1.0f / 16777216.0f);
        float cut_norm = (float)f->flt_cut * (1.0f / 127.0f);
        float env_oct = ((float)f->flt_env * (1.0f / 127.0f)) * env01 * 4.0f;
        float mod_oct = (float)(m->cutoff >> 8) * (1.0f / 32.0f);
        float key_hz = 200.0f * fm_exp2f(fm_clampf(cut_norm * 6.5f + env_oct + mod_oct, 0.0f, 7.6f));
        float fc = fm_clampf(key_hz, 80.0f, (float)FS * 0.42f);
        float res01 = fm_clampf((float)f->flt_res * (1.0f / 127.0f), 0.0f, 0.88f);
        svf_g = fm_tanf(3.14159265f * fc / (float)FS);
        svf_k = 2.0f * (1.0f - res01 * 0.90f);
        svf_a1 = 1.0f / (1.0f + svf_g * (svf_g + svf_k));
        svf_a2 = svf_g * svf_a1;
        svf_a3 = svf_g * svf_a2;
    }

    for (i = 0; i < n; i++) {
        int32_t s_os[2] = {0, 0};
        uint32_t os;
        for (os = 0u; os < os_n; os++) {
            int32_t y[H8_NOP], acc, s_acc = 0;
            uint32_t j;
            for (k = H8_NOP; k-- > 0;) {
                uint32_t ph = x->ph[k];
                uint32_t md = f->mode[k] & 7u;
                int32_t w;
                if (!((act >> k) & 1u)) { y[k] = 0; continue; }
                acc = 0;
                for (j = 0; j < f->n[k]; j++) {
                    uint32_t q = f->src[k][j];
                    int32_t in = q > k ? y[q] : (q == k ? ((x->y1[q] + x->y2[q]) >> 1) : x->y1[q]);
                    acc += in * amt[k][j];
                }
#if H8_KERNEL_EXT
                if (f->kernel_fb) {
                    uint32_t cr = k ^ 1u;
                    int32_t self_s = (x->y1[k] + x->y2[k]) >> 1;
                    int32_t cross_s = (x->y1[cr] + x->y2[cr]) >> 1;
                    int32_t fb_raw = (self_s * 3 + cross_s) >> 2;
                    int32_t fb_sat = softclip_adaa1((fb_raw * (64 + (int32_t)f->kernel_fb * 2)) >> 6, &x->kfb_adaa[k]);
                    int32_t k_scale = (band_s[k] >= 2u) ? ((int32_t)f->kernel_fb >> 1) : (int32_t)f->kernel_fb;
                    acc = clamp(acc + fb_sat * k_scale, -8388608, 8388608);
                }
#endif
                if (md == H8M_FM) {
                    x->ph[k] = ph + inc_s[k] + (uint32_t)(int32_t)(((int64_t)(int32_t)(inc_s[k] >> 1) * acc) >> 22);
                    w = h8_wave_eval(f->wave[k], ph, band_s[k], &x->rnd);
                } else if (md == H8M_SYNC) {
                    /* HTE Edge Sync driven by dominant modulator zero-crossing with sub-sample PolyBLEP */
                    uint32_t m_q = f->n[k] ? f->src[k][0] : k;
                    int32_t m_sig = (m_q > k ? y[m_q] : x->y1[m_q]);
                    uint8_t cur_msb = m_sig >= 0 ? 1u : 0u;
                    int32_t sb = 0;
                    if (f->n[k] && cur_msb && !x->prev_msb[k]) {
                        int32_t denom = m_sig - (int32_t)x->m_prev[k];
                        int32_t frac_q15 = denom > 0 ? clamp((m_sig << 15) / denom, 0, 32767) : 0;
                        int32_t rem_q15 = 32768 - frac_q15;
                        uint32_t ph_aft = (uint32_t)(((uint64_t)inc_s[k] * (uint32_t)frac_q15) >> 15);
                        uint32_t ph_bef = ph - ph_aft;
                        int32_t step = h8_wave_eval(f->wave[k], 0u, band_s[k], &x->rnd) - h8_wave_eval(f->wave[k], ph_bef, band_s[k], &x->rnd);
                        sb = -(((step >> 1) * ((rem_q15 * rem_q15) >> 15)) >> 15);
                        ph = ph_aft;
                    }
                    x->m_prev[k] = (int16_t)clamp(m_sig, -32767, 32767);
                    x->prev_msb[k] = cur_msb;
                    w = clamp(h8_wave_eval(f->wave[k], ph, band_s[k], &x->rnd) + sb, -32767, 32767);
                    x->ph[k] = ph + inc_s[k];
                } else if (md >= H8M_PW && md <= H8M_PD3) {
                    uint32_t wph = h8_warp_phase(md, ph, acc, f->pw_bias, inc_s[k]);
                    w = h8_wave_eval(f->wave[k], wph, band_s[k], &x->rnd);
                    x->ph[k] = ph + inc_s[k];
                } else { /* H8M_PM */
                    w = h8_wave_eval(f->wave[k], ph + ((uint32_t)acc << 8), band_s[k], &x->rnd);
                    x->ph[k] = ph + inc_s[k];
                }
                w = (w * (g0[k] + dg[k] * (int32_t)i)) >> 15;
                y[k] = w;
                if (f->outg[k]) s_acc += (w * f->outg[k]) >> 15;
            }
            for (k = 0; k < H8_NOP; k++) {
                if ((act >> k) & 1u) {
                    x->y2[k] = x->y1[k];
                    x->y1[k] = (int16_t)clamp(y[k], -32767, 32767);
                }
            }
            s_os[os] = clamp(s_acc, -65535, 65535);
        }
        int32_t s;
#if !defined(__PI32V2__)
        if (os_n == 2u) {
            s = (int32_t)dsp_hiir_2x_down(&x->hiir, (float)s_os[0], (float)s_os[1]);
        } else {
            s = s_os[0];
        }
#else
        s = s_os[0];
#endif
        s = (s * (int32_t)f->gain_q8) >> 8;
        if (flt_m != H8F_BYPASS) {
            float v0 = (float)s * (1.0f / 32768.0f);
            float v3 = v0 - x->svf_ic2;
            float v1 = svf_a1 * x->svf_ic1 + svf_a2 * v3;
            float v2 = x->svf_ic2 + svf_a2 * x->svf_ic1 + svf_a3 * v3;
            x->svf_ic1 = fm_clampf(2.0f * v1 - x->svf_ic1, -2.5f, 2.5f);
            x->svf_ic2 = fm_clampf(2.0f * v2 - x->svf_ic2, -2.5f, 2.5f);
            float yo = (flt_m == H8F_LP12) ? v2
                     : (flt_m == H8F_BP12) ? (v1 * (1.35f + 0.35f * (2.0f - svf_k)))
                     : (flt_m == H8F_HP12) ? (v0 - svf_k * v1 - v2)
                     : /* H8F_NOTCH */       (v0 - svf_k * v1);
            s = (int32_t)(fm_tanhf(yo * 1.25f) * 27500.0f);
        } else {
            float sf = (float)s * (1.0f / 20500.0f);
            s = (int32_t)(fm_tanhf(sf) * 27800.0f);
        }
        out[i] += voice_amp(s, m, i);
    }
}

#define H8P(nm, idx, mrp, mod, fb, pw, elv, etm, dtn, mono) \
    {nm, {idx, mrp, mod, fb, pw, elv, etm, dtn}, {0, 0, 127, 24}, 0, mono, FX(0, 18, 20, 42)}
#define H8PFX(nm, idx, mrp, mod, fb, pw, elv, etm, dtn, mono, fx_, pt) \
    {nm, {idx, mrp, mod, fb, pw, elv, etm, dtn}, {0, 0, 127, 24}, 0, mono, fx_, PAT(pt)}

static const preset_t HYPER8_PRESETS[] = {
    H8P("H8 INIT",   0,   0, 64, 10, 64,   0,   0,  0, 0),
    H8P("PW MORPH",  1,  42, 74, 14, 86,   0,   0, 14, 0),
    H8P("HTE SYNC",  2,  18, 82, 18, 72,   6,   0,  8, 1),
    H8P("PD BRASS",  3,  26, 70,  8, 80,   4,   4, 18, 0),
    H8P("CRYSTAL 8", 4,   0, 74,  4, 76,   0,  10, 12, 0),
    H8P("NEBULA PD", 5,  64, 64,  8, 92,  -4,  18, 24, 0),
    H8P("SUB MONO",  6,   8, 68, 12, 68,  10, -10,  6, 1),
    H8P("STAR LATT", 7,  52, 72, 12, 82,   0,   8, 16, 0),
    H8P("GLAS EP 8", 8,   8, 60,  2, 58,   0,   0,  8, 0),
    H8P("DRAWBARS",  9,   0, 32,  0, 64,   0,   0,  4, 0),
    H8PFX("DYNO TINE", 10,  0, 66,  6, 64,   0,   4, 10, 0, FX(0, 32, 20, 38), 6),
    H8PFX("CLAVINET8", 11, 12, 74, 14, 46,   4,  -6,  4, 0, FX(10, 0, 12, 18), 6),
    H8PFX("SLAP FM 8", 12,  8, 78, 16, 64,   8,  -8,  6, 1, FX(8,  0,  8, 12), 2),
    H8PFX("ACID FM 8", 13, 16, 84, 22, 88,  10, -12,  4, 1, FX(16, 0, 14, 16), 1),
    H8PFX("REESE 8X",  14, 10, 68, 12, 74,   4,   6, 26, 0, FX(10, 24, 16, 28), 8),
    H8PFX("TUBULAR 8", 15,  0, 78,  6, 64,   0,  12,  8, 0, FX(0, 18, 28, 56), 7),
    H8PFX("MARIMBA 8", 16,  0, 68,  4, 64,   0,  -4,  4, 0, FX(0, 12, 22, 34), 7),
    H8PFX("DX BRASS8", 17, 14, 72, 10, 68,   2,   4, 18, 0, FX(0, 26, 18, 36), 6),
    H8PFX("FM8 LEAD",  18, 12, 82, 18, 76,   6,   0, 12, 1, FX(8, 16, 28, 34), 4),
    H8PFX("KOTO PLK8", 19,  0, 76, 10, 72,   2,  -4,  6, 0, FX(0, 14, 26, 38), 3),
    H8PFX("CHOIR 8OP", 20, 10, 62,  4, 78,  -4,  16, 22, 0, FX(0, 36, 24, 62), 5),
    H8PFX("SHIMR TX8", 21, 28, 74,  8, 84,   0,  20, 24, 0, FX(0, 34, 42, 68), 5),
    H8PFX("POLY BRAS8",22, 20, 68,  8, 72,   2,   4, 18, 0, FX(0, 28, 18, 38), 6),
    H8PFX("DX BELLS 8",23, 12, 76,  4, 68,   0,  10, 10, 0, FX(0, 20, 30, 54), 7),
    H8PFX("FLUTE 8OP", 24,  6, 56,  4, 64,   0,   2,  8, 1, FX(0, 24, 30, 48), 4),
    H8PFX("GLASS PAD8",25, 48, 66,  8, 86,  -2,  16, 22, 0, FX(0, 36, 30, 60), 5),
    H8PFX("WOOD PERC8",26,  6, 72,  4, 64,   2,  -6,  6, 0, FX(0, 12, 22, 32), 7),
    H8PFX("AIR CHOIR8",27, 16, 66,  6, 80,  -2,  14, 20, 0, FX(0, 38, 26, 64), 5),
    H8PFX("METL IND 8",28, 24, 90, 24, 84,   6,   0, 22, 0, FX(16, 18, 28, 44), 8),
    H8PFX("WARM KEYS8",29,  8, 62,  6, 66,   0,   2, 12, 0, FX(0, 26, 20, 36), 6),
    H8PFX("DONK SUB8", 30,  4, 76, 10, 64,   8,  -8,  4, 1, FX(8,  0,  8, 12), 2),
    H8PFX("STEEL DRM8",31, 10, 74,  8, 68,   0,   4, 12, 0, FX(0, 18, 24, 40), 7),
};
#undef H8PFX
#undef H8P

static const char *const N_H8_PRST[H8_NPRESET] = {
    "INIT",   "PW MRP", "SYNC",   "PD BRS", "CRYSTL", "NEBULA", "SUB MN", "STAR",
    "EP 8",   "DRAWBR", "DYNOTN", "CLAV 8", "SLAP 8", "ACIDF8", "REESE8", "TUBULR",
    "MARIMB", "DX BRS", "FM8 LD", "KOTO 8", "CHOIR8", "SHIMR8",
    "POLYBR", "DXBELL", "FLUTE8", "GLASPD", "WDPERC", "AIRCHR", "METLIN", "WRMKEY",
    "DONKSB", "STELDR"
};

static const engine_t ENG_HYPER8 = {
    .name = "HYPER8",
    .page_title = {"HYPER8", "MORPH"},
    .edit = {
        {"MODEL", F_ENUM,  0, (int32_t)H8_NPRESET - 1, 0, N_H8_PRST, 0},
        {"MORPH", F_PCT,   0, 127,  0, 0, 0},
        {"MOD",   F_PCT,   0, 127, 68, 0, 0},
        {"FB",    F_BIPCT,-64, 63, 12, 0, 0},
        {"PW/PD", F_PCT,   0, 127, 64, 0, 0},
        {"E.LVL", F_BIPCT,-64, 63,  0, 0, 0},
        {"E.TIM", F_BIPCT,-64, 63,  0, 0, 0},
        {"DETUN", F_PCT,   0, 127,  0, 0, 0},
    },
    .presets = HYPER8_PRESETS,
    .npresets = NELEM(HYPER8_PRESETS),
    .knob = {P_E1, P_E2, P_E4, P_E5},
    .poly = H8_POLY,
    .note_on = h8_note_on,
    .render = h8_render,
    .block = h8_block,
    .ownenv = 1,
    .done = h8_done,
    .mem = (uint16_t)sizeof(h8_part_t),
};

#endif /* UNLEASHED_ENG_HYPER8_C */

/* ---------------------------------------------------------------------------
 * HYPER8 Operator DAHDSR / Loop / Quantize UI (hosted inside GR_H8_TMPL banks 2..3)
 * --------------------------------------------------------------------------- */
#if defined(T_SURF) && !defined(UNLEASHED_H8_UI_DONE)
#define UNLEASHED_H8_UI_DONE

static uint8_t h8_ui_sel_op[NTRK];
static const char *const H8_LOOP_NAMES[3] = {"OFF", "STAGE", "FULL"};
static const char *const H8_LOOP_SHORT[3] = {"OFF", "STG", "FUL"};

static void h8_ui_sync_preset(uint32_t ti)
{
    ti %= NTRK;
    if (h8_preset_seen[ti] == 0 && !ul_h8_cfg[ti].active_custom) {
        uint32_t any = 0u, k;
        for (k = 0u; k < H8_NOP; k++)
            if (ul_h8_cfg[ti].op[k].level) { any = 1u; break; }
        if (!any) {
            int16_t s = (int16_t)clamp(trk[ti].p[P_E0], 0, (int32_t)H8_NPRESET - 1);
            uint8_t dly[H8_NOP], hld[H8_NOP], elp[H8_NOP], eq[H8_NOP];
            for (k = 0u; k < H8_NOP; k++) {
                dly[k] = ul_h8_cfg[ti].op[k].delay;
                hld[k] = ul_h8_cfg[ti].op[k].hold;
                elp[k] = ul_h8_cfg[ti].op[k].env_loop;
                eq[k]  = ul_h8_cfg[ti].op[k].env_quant;
            }
            h8_load_preset(ti, (uint32_t)s);
            for (k = 0u; k < H8_NOP; k++) {
                ul_h8_cfg[ti].op[k].delay     = dly[k];
                ul_h8_cfg[ti].op[k].hold      = hld[k];
                ul_h8_cfg[ti].op[k].env_loop  = elp[k];
                ul_h8_cfg[ti].op[k].env_quant = eq[k];
            }
            h8_preset_seen[ti] = (int16_t)(s + 1);
            h8_eff[ti].ok = 0u;
        }
    }
}

static uint32_t h8_ui_sig(uint32_t ti)
{
    const h8_op_t *op = &ul_h8_cfg[ti % NTRK].op[h8_ui_sel_op[ti % NTRK] % H8_NOP];
    return ((uint32_t)h8_ui_sel_op[ti % NTRK] << 4) ^
           ((uint32_t)op->delay << 8) ^ ((uint32_t)op->hold << 16) ^
           ((uint32_t)op->env_loop << 24) ^ ((uint32_t)op->env_quant << 26) ^
           ((uint32_t)op->adsr[0] << 1) ^ ((uint32_t)op->adsr[1] << 12);
}

static int h8_ui_card(uint32_t ti, uint32_t bank, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    ti %= NTRK;
    c &= 3u;
    h8_ui_sync_preset(ti);
    uint32_t oi = h8_ui_sel_op[ti] % H8_NOP;
    const h8_op_t *op = &ul_h8_cfg[ti].op[oi];
    *lb = "";
    *unit = "";
    *ratio = -1;
    val[0] = 0;

    if (c == 0u) {
        *lb = "OP";
        val[0] = 'O';
        val[1] = 'P';
        val[2] = ' ';
        val[3] = (char)('1' + oi);
        val[4] = 0;
        *ratio = (int32_t)oi * 1000 / (int32_t)(H8_NOP - 1u);
        return 1;
    }
    if (bank == 2u) {
        if (c == 1u) {
            *lb = "DELAY";
            fmt_int(val, op->delay);
            *ratio = (int32_t)op->delay * 1000 / 127;
            return op->delay > 0u;
        }
        if (c == 2u) {
            *lb = "HOLD";
            fmt_int(val, op->hold);
            *ratio = (int32_t)op->hold * 1000 / 127;
            return op->hold > 0u;
        }
        *lb = "LOOP";
        str_cpy(val, H8_LOOP_NAMES[op->env_loop % 3u], 7);
        *ratio = (int32_t)(op->env_loop % 3u) * 500;
        return op->env_loop > 0u;
    }
    if (c == 1u) {
        *lb = "QUANT";
        if (op->env_quant) fmt_int(val, op->env_quant);
        else str_cpy(val, "OFF", 7);
        *ratio = (int32_t)(op->env_quant > 15u ? 15u : op->env_quant) * 1000 / 15;
        return op->env_quant > 0u;
    }
    if (c == 2u) {
        *lb = "ATK";
        fmt_int(val, op->adsr[0]);
        *ratio = (int32_t)op->adsr[0] * 1000 / 127;
        return op->adsr[0] > 0u;
    }
    *lb = "DEC";
    fmt_int(val, op->adsr[1]);
    *ratio = (int32_t)op->adsr[1] * 1000 / 127;
    return 1;
}

static void h8_ui_knob(uint32_t ti, uint32_t bank, uint32_t c, int32_t s)
{
    ti %= NTRK;
    c &= 3u;
    if (!s) return;
    h8_ui_sync_preset(ti);
    if (c == 0u) {
        int32_t next_op = ((int32_t)h8_ui_sel_op[ti] + s) % (int32_t)H8_NOP;
        if (next_op < 0) next_op += (int32_t)H8_NOP;
        h8_ui_sel_op[ti] = (uint8_t)next_op;
        ui.force = 1;
        return;
    }
    h8_op_t *op = &ul_h8_cfg[ti].op[h8_ui_sel_op[ti] % H8_NOP];
    if (bank == 2u) {
        if (c == 1u)      op->delay    = (uint8_t)clamp((int32_t)op->delay + s * 4, 0, 127);
        else if (c == 2u) op->hold     = (uint8_t)clamp((int32_t)op->hold + s * 4, 0, 127);
        else {
            int32_t next_lp = ((int32_t)op->env_loop + s) % 3;
            if (next_lp < 0) next_lp += 3;
            op->env_loop = (uint8_t)next_lp;
        }
    } else {
        if (c == 1u)      op->env_quant = (uint8_t)clamp((int32_t)op->env_quant + s, 0, 15);
        else if (c == 2u) op->adsr[0]   = (uint8_t)clamp((int32_t)op->adsr[0] + s * 3, 0, 127);
        else              op->adsr[1]   = (uint8_t)clamp((int32_t)op->adsr[1] + s * 3, 0, 127);
    }
    h8_eff[ti].ok = 0u;
    ui.force = 1;
}

static int32_t h8_ui_quant_y(int32_t y_bot, int32_t y_top, int32_t amp_q10, uint8_t qnt)
{
    if (qnt > 0u) {
        int32_t nq = (int32_t)(qnt > 15u ? 15u : qnt);
        int32_t bin = (amp_q10 * nq + 512) >> 10;
        if (bin > nq) bin = nq;
        amp_q10 = (bin << 10) / nq;
    }
    return y_bot - ((amp_q10 * (y_bot - y_top)) >> 10);
}

static void h8_ui_graph(uint32_t ti, uint32_t bank, uint32_t c)
{
    ti %= NTRK;
    h8_ui_sync_preset(ti);
    uint32_t oi = h8_ui_sel_op[ti] % H8_NOP, i;
    const h8_op_t *op = &ul_h8_cfg[ti].op[oi];
    uint16_t tc = T_TRK(ti);
    int32_t h = (int32_t)graph_h();
    int32_t ph = (h >= 190) ? 86 : clamp(h - 76, 36, 72);
    char b[20], num[8];
    (void)c;
    cv_oy = 0;

    cv_text_on(10, 4, &AF_S, "H8 OP DAHDSR", T_THEME, T_SURF);
    str_cpy(b, bank == 2u ? "BNK 3/4" : "BNK 4/4", sizeof b);
    cv_rrect(164, 3, 66, 15, 3, T_ACCENT, T_SURF);
    cv_text_in(164, 5, 66, &AF_S, b, T_INK, T_ACCENT);

    /* 8 Operator Selector Pills */
    for (i = 0u; i < H8_NOP; i++) {
        int32_t px = 10 + (int32_t)i * 28;
        int sel = (i == oi);
        int mod = (ul_h8_cfg[ti].op[i].delay || ul_h8_cfg[ti].op[i].hold ||
                   ul_h8_cfg[ti].op[i].env_loop || ul_h8_cfg[ti].op[i].env_quant);
        num[0] = (char)('1' + i);
        num[1] = 0;
        cv_rrect(px, 22, 26, 15, 3, sel ? T_ACCENT : T_BG, T_SURF);
        cv_text_in(px, 24, 26, &AF_S, num, sel ? T_INK : (mod ? T_THEME : T_MID), sel ? T_ACCENT : T_BG);
    }

    /* DAHDSR + Loop + Env Quantize Curve Plot */
    cv_rrect(10, 42, 220, ph, 3, T_BG, T_SURF);
    {
        int32_t x0 = 16, x_end = 224, w = x_end - x0;
        int32_t y_top = 47, y_bot = 42 + ph - 5;
        int32_t wd = 8 + ((int32_t)op->delay * 32) / 127;
        int32_t wa = 14 + ((int32_t)op->adsr[0] * 38) / 127;
        int32_t wh = op->hold ? (8 + ((int32_t)op->hold * 32) / 127) : 0;
        int32_t wdec = 16 + ((int32_t)op->adsr[1] * 42) / 127;
        int32_t wr = 14 + ((int32_t)op->adsr[3] * 30) / 127;
        int32_t ws = 24;
        int32_t tot = wd + wa + wh + wdec + ws + wr;
        int32_t xd = x0 + (wd * w) / tot;
        int32_t xa = xd + (wa * w) / tot;
        int32_t xh = xa + (wh * w) / tot;
        int32_t xdec = xh + (wdec * w) / tot;
        int32_t xs = xdec + (ws * w) / tot;
        int32_t sus_q10 = (op->env_loop == 2u) ? 0 : (((int32_t)(op->adsr[2] & 127u) << 10) / 127);
        int32_t ys = h8_ui_quant_y(y_bot, y_top, sus_q10, op->env_quant);
        int32_t px = x0, py = y_bot, s_i;

        /* Delay plateau at 0 */
        if (xd > x0) {
            cv_line(x0, y_bot, xd, y_bot, op->delay ? T_ACCENT : T_DIM);
            px = xd;
        }
        /* Attack slope (quantized if env_quant > 0) */
        for (s_i = 1; s_i <= 16; s_i++) {
            int32_t nx = xd + ((xa - xd) * s_i) / 16;
            int32_t ny = h8_ui_quant_y(y_bot, y_top, (s_i * 1024) / 16, op->env_quant);
            cv_line(px, py, nx, ny, tc);
            px = nx; py = ny;
        }
        /* Hold plateau at peak */
        if (xh > xa) {
            cv_line(px, py, xh, y_top, T_ACCENT);
            px = xh; py = y_top;
        }
        /* Decay slope */
        for (s_i = 1; s_i <= 16; s_i++) {
            int32_t nx = xh + ((xdec - xh) * s_i) / 16;
            int32_t amp = 1024 - (((1024 - sus_q10) * s_i) / 16);
            int32_t ny = h8_ui_quant_y(y_bot, y_top, amp, op->env_quant);
            cv_line(px, py, nx, ny, tc);
            px = nx; py = ny;
        }
        /* Sustain + Loop indicator or Release */
        if (op->env_loop > 0u) {
            int32_t lx_tgt = (op->env_loop == 2u) ? x0 : xd;
            cv_line(px, py, lx_tgt, py, T_ACCENT);
            cv_line(lx_tgt, py, lx_tgt, y_bot, T_ACCENT);
        } else {
            cv_line(px, py, xs, ys, tc);
        }
        cv_line(xs, ys, x_end, y_bot, T_MID);
    }

    if (h >= 164) {
        int32_t by = 42 + ph + 6;
        const char *const L[4] = {"DLY:", "HLD:", "LP:", "QNT:"};
        for (i = 0u; i < 4u; i++) {
            int32_t bx = 10 + (int32_t)i * 56;
            int act = (i == 0u && op->delay > 0u) || (i == 1u && op->hold > 0u) ||
                      (i == 2u && op->env_loop > 0u) || (i == 3u && op->env_quant > 0u);
            str_cpy(b, L[i], sizeof b);
            if (i == 0u) fmt_int(b + str_len(b), op->delay);
            else if (i == 1u) fmt_int(b + str_len(b), op->hold);
            else if (i == 2u) str_cpy(b + str_len(b), H8_LOOP_SHORT[op->env_loop % 3u], sizeof b - str_len(b));
            else if (op->env_quant) fmt_int(b + str_len(b), op->env_quant);
            else str_cpy(b + str_len(b), "OFF", sizeof b - str_len(b));
            cv_rrect(bx, by, 52, 16, 3, act ? T_RAISE : T_BG, T_SURF);
            cv_text_in(bx, by + 2, 52, &AF_S, b, act ? T_ACCENT : T_MID, act ? T_RAISE : T_BG);
        }
    }
    if (h >= 196) {
        str_cpy(b, "A:", sizeof b); fmt_int(b + str_len(b), op->adsr[0]);
        str_cpy(b + str_len(b), " D:", sizeof b - str_len(b)); fmt_int(b + str_len(b), op->adsr[1]);
        str_cpy(b + str_len(b), " S:", sizeof b - str_len(b)); fmt_int(b + str_len(b), op->adsr[2]);
        str_cpy(b + str_len(b), " R:", sizeof b - str_len(b)); fmt_int(b + str_len(b), op->adsr[3]);
        cv_text_on(12, h - 14, &AF_S, b, T_DIM, T_SURF);
    }
}

static void h8_ui_graph_right(uint32_t ti, uint32_t bank, uint32_t c)
{
    ti %= NTRK;
    h8_ui_sync_preset(ti);
    uint32_t oi = h8_ui_sel_op[ti] % H8_NOP, i;
    int32_t h = (int32_t)graph_h();
    uint16_t tc = T_TRK(ti);
    char b[28], num[8];
    (void)bank;
    (void)c;
    cv_oy = 0;

    cv_text_on(10, 4, &AF_S, "ALL 8 OPS DAHDSR", T_THEME, T_SURF);
    str_cpy(b, "OP ", sizeof b);
    b[3] = (char)('1' + oi);
    b[4] = 0;
    cv_text_r(228, 4, &AF_S, b, T_ACCENT, T_SURF);
    cv_rect(10, 20, 220, 1, T_RAISE);

    for (i = 0u; i < H8_NOP; i++) {
        const h8_op_t *op = &ul_h8_cfg[ti].op[i];
        int32_t ry = 24 + (int32_t)i * 21;
        int sel = (i == oi);
        if (ry + 18 > h - 16) break;
        cv_rrect(10, ry, 220, 18, 3, T_BG, T_SURF);
        if (sel) cv_frame(10, ry, 220, 18, T_ACCENT);

        str_cpy(b, "O", sizeof b);
        b[1] = (char)('1' + i);
        b[2] = ' ';
        b[3] = 'D';
        b[4] = ':';
        b[5] = 0;
        fmt_int(num, op->delay); str_cpy(b + str_len(b), num, sizeof b - str_len(b));
        str_cpy(b + str_len(b), " H:", sizeof b - str_len(b));
        fmt_int(num, op->hold); str_cpy(b + str_len(b), num, sizeof b - str_len(b));
        cv_text_on(16, ry + 3, &AF_S, b, sel ? T_ACCENT : T_TEXT, T_BG);

        str_cpy(b, H8_LOOP_SHORT[op->env_loop % 3u], sizeof b);
        str_cpy(b + str_len(b), " Q:", sizeof b - str_len(b));
        if (op->env_quant) { fmt_int(num, op->env_quant); str_cpy(b + str_len(b), num, sizeof b - str_len(b)); }
        else str_cpy(b + str_len(b), "-", sizeof b - str_len(b));
        cv_text_r(176, ry + 3, &AF_S, b, (op->env_loop || op->env_quant) ? T_ACCENT : T_MID, T_BG);

        {
            int32_t bw = clamp((int32_t)op->level * 40 / 127, 2, 40);
            cv_rrect(184, ry + 5, 40, 7, 2, T_RAISE, T_BG);
            cv_rrect(184, ry + 5, bw, 7, 2, sel ? T_ACCENT : tc, T_RAISE);
        }
    }
    if (h >= 200)
        cv_text_on(10, h - 14, &AF_S, "K1:OP  K2-4:DELAY/HOLD/LOOP/QNT", T_DIM, T_SURF);
}

static int h8_ui_touch(uint32_t ti, uint32_t bank, uint32_t kind, int32_t rx, int32_t ry, int32_t gw, int32_t gh)
{
    uint32_t i;
    (void)gw;
    ti %= NTRK;
    h8_ui_sync_preset(ti);

    if (rx >= 240 && rx < 480) {
        if (kind == 0u) {
            for (i = 0u; i < H8_NOP; i++) {
                int32_t row_y = 24 + (int32_t)i * 21;
                if (ry >= row_y && ry < row_y + 19) {
                    h8_ui_sel_op[ti] = (uint8_t)i;
                    ui.force = 1;
                    return 1;
                }
            }
        }
        return 1;
    }
    if (rx < 0 || rx >= 240 || ry < 0 || ry >= gh)
        return 0;

    /* Top-right Bank Pill */
    if (kind == 0u && ry >= 2 && ry <= 20 && rx >= 160 && rx <= 234) {
        ul_h8_tmpl_ui_bank[ti] = (uint8_t)((bank + 1u) & 3u);
        ui.force = 1;
        return 1;
    }
    /* OP 1..8 selector pills */
    if (kind == 0u && ry >= 20 && ry <= 39) {
        for (i = 0u; i < H8_NOP; i++) {
            int32_t px = 10 + (int32_t)i * 28;
            if (rx >= px && rx < px + 26) {
                h8_ui_sel_op[ti] = (uint8_t)i;
                ui.force = 1;
                return 1;
            }
        }
    }
    /* Parameter badge taps */
    {
        int32_t ph = (gh >= 190) ? 86 : clamp(gh - 76, 36, 72);
        int32_t by = 42 + ph + 6;
        h8_op_t *op = &ul_h8_cfg[ti].op[h8_ui_sel_op[ti] % H8_NOP];
        if (kind == 0u && gh >= 164 && ry >= by && ry <= by + 18) {
            for (i = 0u; i < 4u; i++) {
                int32_t bx = 10 + (int32_t)i * 56;
                if (rx >= bx && rx < bx + 52) {
                    if (i == 0u)      op->delay     = (uint8_t)((op->delay + 16u) % 128u);
                    else if (i == 1u) op->hold      = (uint8_t)((op->hold + 16u) % 128u);
                    else if (i == 2u) op->env_loop  = (uint8_t)((op->env_loop + 1u) % 3u);
                    else              op->env_quant = (uint8_t)((op->env_quant + 1u) % 16u);
                    h8_eff[ti].ok = 0u;
                    ui.force = 1;
                    return 1;
                }
            }
        }
    }
    return 1;
}

#endif /* T_SURF && !UNLEASHED_H8_UI_DONE */
