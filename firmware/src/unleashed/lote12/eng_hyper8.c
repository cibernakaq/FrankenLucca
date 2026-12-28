/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Engine #55 HYPER8 v2 — Leviasynth-Class 8-Operator Polyphonic Synthesizer:
 *   - 96 Band-Limited Waveforms (0..95) + Per-Op Key-Scaling, Stereo Pan & ADAA2 Self-Feedback
 *   - 7 Modulation Modes per Operator (PM, Linear FM, PW-Mod, HTE Sync, PD1-3)
 *   - 32 8-Op Topologies + Continuous 8-Slot Algorithm Morph (1.00..8.00) + Custom 8x8 Grid
 *   - 13 Per-Voice DAHDSR Envelopes (8 Operator + 5 Assignable Group DAHDSRs)
 *   - Dual Voice Filter: FLT1 (12 Digital Modes) + FLT2 (ZDF 24 dB Ladder w/ ADAA2 Drive)
 *   - 3 Polyphonic Per-Voice LFOs (incl. 8-Step Programmable Step-LFO)
 *   - Native Float32 Stereo Renderer (hyper8_render_f32) + Int32 Fallback + ED_CRV Op 90 Bridge */
#ifndef UNLEASHED_ENG_HYPER8_C
#define UNLEASHED_ENG_HYPER8_C

#include "../dsp_float.h"
#include "../stallion/fmx_mipmap.h"
#include "../../fl_simd.h"

#define H8_COMB_LEN 128u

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
    uint8_t flt_mode;   /* H8F_* voice filter 1 */
    uint8_t flt_cut;    /* 0..127 */
    uint8_t flt_res;    /* 0..127 */
    uint8_t flt_env;    /* 0..127 */
    /* v2 preset extensions (zero-initialized on legacy presets 0..31) */
    uint8_t      has_v2;
    uint8_t      flt2_mode, flt2_cut, flt2_res, flt2_drive, flt2_env, flt_route, flt_mix;
    uint8_t      op_pan[H8_NOP];
    int8_t       op_kbd[H8_NOP];
    uint8_t      op_fb[H8_NOP];
    h8_grp_env_t grp_env[2]; /* up to 2 curated group DAHDSRs per preset */
    h8_lfo_t     lfo[H8_LFO_N];
    int8_t       lfo3_step[H8_LFO_STEPS];
} h8_preset_def_t;

static const h8_preset_def_t H8_PRESETS[] = {
    /* 0: H8 INIT — Clean classic 4x2 FM keys/electric piano base */
    { "HYPER8 INIT",   {2,3,4,5,8,9,0,1},
      {H8W_SINE,H8W_SINE,H8W_SINE,H8W_SINE,H8W_TRI,H8W_SINE,H8W_SINE,H8W_SINE},
      {0,0,0,0,0,0,0,0}, {1,1,2,2,1,3,4,1}, {0,2,0,4,0,1,3,0},
      {120,102,104,90,92,82,72,78}, {0,0,0,0,2,2,0,0}, {70,56,64,48,60,44,40,36},
      {106,52,92,36,78,24,18,16}, {36,28,34,24,30,20,18,16}, {100,0,80,0,40,0,0,0},
      0, 64, 10, 64, 0, 0, H8F_BYPASS, 100, 12, 0 },
    /* 1: PW MORPH — Silky animated pulse-width & PD pad */
    { "PULSE WIDTH MORPH",  {2,14,9,17,3,5,1,0},
      {H8W_SAWWRM,H8W_SINE,H8W_PLS25,H8W_SINE,H8W_SAW,H8W_SINE,H8W_FLUTE,H8W_SINE},
      {H8M_PW,0,H8M_PW,0,H8M_PD1,0,H8M_PW,0}, {1,1,1,2,2,1,3,1}, {0,5,3,8,0,4,7,11},
      {118,106,110,98,100,92,84,80}, {6,4,10,6,12,8,6,10}, {82,70,80,62,74,56,62,52},
      {114,88,108,78,100,68,82,60}, {46,38,44,34,40,30,32,28}, {100,0,90,0,60,0,40,0},
      42, 74, 14, 86, 0, 3, H8F_LP12, 92, 24, 34 },
    /* 2: HTE SYNC — Sharp mono hard-sync cutting solo lead */
    { "HARD EDGE SYNC",  {9,10,4,18,15,2,5,0},
      {H8W_SYNCPK,H8W_SINE,H8W_SAWFAT,H8W_SINE,H8W_CHEB3,H8W_SINE,H8W_TRI,H8W_SINE},
      {H8M_SYNC,0,H8M_SYNC,0,H8M_PD2,0,0,0}, {1,1,2,1,1,3,2,4}, {0,0,5,12,0,6,18,0},
      {120,108,112,106,96,94,90,78}, {0,0,0,0,2,4,0,2}, {66,58,64,52,58,46,44,40},
      {110,86,104,76,90,62,54,42}, {28,24,26,22,24,20,18,16}, {110,0,80,0,50,0,0,0},
      18, 82, 18, 72, 1, 1, H8F_LP12, 102, 34, 40 },
    /* 3: PD BRASS — Expressive poly brass swell with resonant LP filter */
    { "PHASE DIST BRASS",  {14,2,3,17,7,1,0,5},
      {H8W_SAWWRM,H8W_SINE,H8W_FORM_B,H8W_SAW,H8W_CHEB2,H8W_SINE,H8W_TRI,H8W_SINE},
      {H8M_PD2,0,H8M_PD2,0,H8M_PD3,0,0,0}, {1,1,1,2,1,1,2,1}, {0,4,8,2,12,6,10,3},
      {120,108,114,102,104,98,90,84}, {18,24,20,28,22,30,18,26}, {82,76,80,72,78,68,74,64},
      {114,92,110,86,106,80,100,68}, {38,34,36,30,34,28,30,24}, {100,0,90,0,70,0,60,0},
      26, 70, 8, 80, 0, 0, H8F_LP12, 68, 28, 56 },
    /* 4: CRYSTAL 8 — Glassy sparkling FM bell + upper harmonics */
    { "CRYSTAL 8-OP", {5,7,15,8,23,27,1,0},
      {H8W_SINE,H8W_CHIME,H8W_GLASSH,H8W_SINE,H8W_BELL17,H8W_SINE,H8W_TX6,H8W_SINE},
      {0,0,0,H8M_PD1,0,0,0,0}, {1,2,3,5,7,11,13,1}, {0,3,0,7,2,5,8,0},
      {120,106,82,96,92,84,58,84}, {0,0,0,0,0,0,0,0}, {88,72,66,58,48,42,38,52},
      {72,44,32,24,12,8,16,24}, {70,58,52,44,36,30,26,48}, {110,0,60,0,0,0,40,0},
      0, 74, 4, 76, 0, 2, H8F_LP12, 114, 10, 12 },
    /* 5: NEBULA PD — Lush evolving stereo harmonic choir/pad */
    { "NEBULA PAD", {0,1,12,20,25,31,14,5},
      {H8W_FORM_C,H8W_SINE,H8W_VOW_O,H8W_TRI,H8W_FLUTE,H8W_SINE,H8W_TX4,H8W_SINE},
      {H8M_PD1,0,H8M_PW,0,H8M_PD3,0,H8M_PW,0}, {1,0,1,2,1,3,1,4}, {2,8,12,4,16,6,22,10},
      {118,82,114,78,108,74,102,68}, {22,26,24,28,26,30,22,28}, {96,92,94,88,90,84,86,80},
      {118,104,114,100,110,94,106,86}, {76,72,74,68,70,64,66,60}, {90,60,90,50,80,40,70,30},
      64, 64, 8, 92, 0, 3, H8F_LP12, 94, 18, 36 },
    /* 6: SUB MONO — Deep warm clean FM sub bass with subtle punch */
    { "SUB MONO",  {4,3,11,13,5,2,9,1},
      {H8W_SINE,H8W_SUBOCT,H8W_SINE,H8W_TRI,H8W_PARAB,H8W_SINE,H8W_TX2,H8W_SINE},
      {0,H8M_PW,0,0,H8M_PD1,0,0,0}, {0,1,1,2,1,3,2,4}, {0,2,0,4,1,6,0,0},
      {122,106,86,94,98,84,78,84}, {0,0,0,0,0,0,0,0}, {58,42,38,32,30,26,22,30},
      {116,70,58,44,36,24,18,28}, {24,20,18,16,14,12,10,16}, {116,0,42,0,0,0,0,0},
      8, 68, 12, 68, 1, 1, H8F_LP12, 54, 18, 42 },
    /* 7: STAR LATT — Shimmering lattice metallic & crystalline pluck */
    { "STAR LATTICE", {5,28,23,15,8,4,2,0},
      {H8W_GLASSH,H8W_TRI,H8W_SINFOLD,H8W_CHEB4,H8W_BELLRG,H8W_SINE,H8W_TX7,H8W_SINE},
      {0,H8M_PD1,H8M_PW,0,0,H8M_FM,H8M_PD2,0}, {1,2,3,4,5,6,7,1}, {0,4,9,14,19,26,32,0},
      {120,86,80,74,70,84,78,86}, {0,2,4,6,8,10,12,0}, {76,70,64,58,52,46,40,60},
      {92,68,60,50,40,32,22,42}, {52,46,42,36,32,28,24,40}, {100,20,20,10,10,0,0,0},
      52, 72, 12, 82, 0, 2, H8F_BP12, 74, 24, 30 },
    /* 8: GLAS EP 8 — Clean glassy tine FM electric piano */
    { "GLASS EP 8-OP", {2,19,0,7,14,3,1,5},
      {H8W_SINE,H8W_SINE,H8W_PARAB,H8W_SINE,H8W_BELL17,H8W_SINE,H8W_TX5,H8W_SINE},
      {0,0,H8M_PD1,0,0,0,0,0}, {1,1,1,14,2,4,1,2}, {0,2,0,0,4,0,8,0},
      {122,98,114,84,86,78,80,72}, {0,0,0,0,0,0,0,0}, {74,62,68,34,62,38,58,32},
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
      {122,102,118,98,94,84,82,76}, {0,0,0,0,0,0,0,0}, {84,62,80,32,76,46,54,28},
      {38,8,32,0,22,0,16,0}, {50,42,48,26,44,28,36,22}, {108,0,98,0,52,0,34,0},
      0, 66, 6, 64, 0, 1, H8F_LP12, 108, 12, 24 },
    /* 11: CLAVINET8 — Funky tight clavinet with narrow pulse & snappy decay */
    { "CLAVINET 8-OP", {2,10,3,17,4,1,0,5},
      {H8W_PLS12,H8W_SINE,H8W_SAWWRM,H8W_TRI,H8W_CHEB3,H8W_SINE,H8W_ABS,H8W_SINE},
      {H8M_PW,0,H8M_PD1,0,0,0,H8M_PD2,0}, {1,3,1,2,2,5,1,4}, {0,0,5,0,3,0,7,0},
      {122,106,108,96,88,88,82,80}, {0,0,0,0,0,0,0,0}, {68,48,60,38,52,34,42,30},
      {42,0,28,0,18,0,10,0}, {24,18,22,16,18,14,16,14}, {110,0,84,0,50,0,28,0},
      12, 74, 14, 46, 0, 2, H8F_LP12, 92, 24, 38 },
    /* 12: SLAP FM 8 — Punchy mono slap FM bass */
    { "SLAP FM 8-OP", {3,11,4,2,7,1,0,5},
      {H8W_SINE,H8W_SINE,H8W_CHEB2,H8W_TRI,H8W_SUBOCT,H8W_HALF,H8W_SINE,H8W_SINE},
      {0,0,H8M_FM,0,0,0,0,0}, {1,1,4,7,0,2,3,1}, {0,3,0,0,0,4,0,6},
      {122,106,106,94,110,100,86,78}, {0,0,0,0,0,0,0,0}, {66,44,32,22,72,46,34,26},
      {64,16,0,0,86,20,0,0}, {24,18,16,14,26,18,14,12}, {116,0,0,0,76,0,0,0},
      8, 78, 16, 64, 1, 2, H8F_LP12, 66, 26, 62 },
    /* 13: ACID FM 8 — Squelchy resonant LP12 acid FM bass */
    { "ACID FM 8-OP", {4,3,10,18,2,11,5,0},
      {H8W_SAWFAT,H8W_SINE,H8W_PLS25,H8W_SINE,H8W_SINE,H8W_SAW,H8W_TRI,H8W_SINE},
      {H8M_PD2,H8M_FM,H8M_PD1,0,0,0,0,0}, {1,1,2,3,1,4,2,1}, {0,0,4,0,2,0,6,0},
      {122,110,96,100,86,88,82,84}, {0,0,0,0,0,0,0,0}, {52,44,40,34,46,32,28,36},
      {42,16,10,0,28,8,0,12}, {20,18,16,14,16,14,12,14}, {118,0,20,0,30,0,0,0},
      16, 84, 22, 88, 1, 2, H8F_LP12, 36, 76, 84 },
    /* 14: REESE 8X — Thick detuned dual-stack supersaw + sub */
    { "REESE 8-OP BASS", {14,2,15,3,1,7,0,5},
      {H8W_SUPERSW,H8W_SINE,H8W_OCTSAW,H8W_SINE,H8W_SAWFAT,H8W_SINE,H8W_SUBOCT,H8W_SINE},
      {H8M_PW,0,H8M_PD2,0,0,0,0,0}, {1,1,1,2,0,1,1,2}, {0,6,11,0,2,14,4,8},
      {118,102,114,98,112,92,104,86}, {4,6,4,8,2,6,4,8}, {86,74,84,68,90,70,80,66},
      {114,84,110,76,116,72,104,68}, {34,28,32,26,36,26,30,24}, {104,0,100,0,86,0,74,0},
      10, 68, 12, 74, 0, 0, H8F_LP12, 58, 32, 36 },
    /* 15: TUBULAR 8 — Inharmonic cathedral tubular bells */
    { "TUBULAR BELL 8-OP", {7,15,8,23,5,2,1,0},
      {H8W_SINE,H8W_CHIME,H8W_SINE,H8W_BELLRG,H8W_SINE,H8W_SINE,H8W_TRI,H8W_SINE},
      {0,0,0,0,0,0,0,0}, {1,3,5,1,7,11,2,1}, {0,41,73,19,53,87,12,0},
      {122,104,106,116,100,94,90,86}, {0,0,0,0,0,0,0,0}, {96,76,68,90,56,48,80,62},
      {0,0,0,0,0,0,0,0}, {84,66,58,78,48,42,72,56}, {112,0,0,96,0,0,66,0},
      0, 78, 6, 64, 0, 1, H8F_BYPASS, 120, 8, 0 },
    /* 16: MARIMBA 8 — Woody acoustic mallet marimba */
    { "MARIMBA 8-OP", {2,7,3,6,0,1,4,5},
      {H8W_SINE,H8W_SINE,H8W_PARAB,H8W_SINE,H8W_SINE,H8W_HALF,H8W_SINE,H8W_SINE},
      {0,0,0,0,0,0,0,0}, {1,4,1,10,2,7,3,1}, {0,0,3,18,0,24,0,0},
      {122,102,110,92,88,80,88,74}, {0,0,0,0,0,0,0,0}, {74,34,62,22,48,18,34,20},
      {26,10,18,0,8,0,0,0}, {50,24,44,16,36,14,26,18}, {116,0,88,0,44,0,0,0},
      0, 68, 4, 64, 0, 1, H8F_LP12, 88, 14, 34 },
    /* 17: DX BRASS8 — Lush polyphonic 8-op FM horn ensemble */
    { "DX BRASS 8-OP", {14,2,3,17,11,1,0,5},
      {H8W_SAWWRM,H8W_SINE,H8W_FORM_B,H8W_SINE,H8W_SAW,H8W_SINE,H8W_SINE,H8W_SINE},
      {0,0,0,0,H8M_PD2,0,0,0}, {1,1,1,1,1,2,1,3}, {0,4,9,13,3,7,15,5},
      {122,104,118,106,110,100,100,90}, {18,28,22,30,20,32,16,26}, {84,78,82,74,80,70,76,68},
      {118,92,114,86,108,78,98,70}, {38,34,36,30,34,28,32,26}, {104,0,98,0,80,0,70,0},
      14, 72, 10, 68, 0, 0, H8F_LP12, 74, 22, 48 },
    /* 18: FM8 LEAD — Cutting mono sync + linear FM solo lead */
    { "FM8 LEAD", {10,3,9,4,18,2,1,0},
      {H8W_SAW,H8W_SINE,H8W_PLS25,H8W_SINE,H8W_CHEB3,H8W_SINE,H8W_TRI,H8W_SINE},
      {H8M_SYNC,H8M_FM,H8M_PW,0,0,0,0,0}, {1,1,2,1,1,3,2,4}, {0,5,0,11,4,0,8,0},
      {120,106,110,102,92,94,76,82}, {0,0,0,0,2,4,0,2}, {74,64,70,56,62,48,50,42},
      {112,88,106,78,90,64,68,52}, {26,22,24,20,22,18,18,16}, {112,0,78,0,54,0,24,0},
      12, 82, 18, 76, 1, 1, H8F_LP12, 98, 28, 36 },
    /* 19: KOTO PLK8 — Plucked eastern string with crisp harmonic transient */
    { "KOTO PLUCK 8-OP", {11,7,2,3,8,1,0,5},
      {H8W_BENT,H8W_SINE,H8W_SAWWRM,H8W_SINE,H8W_TRI,H8W_HALF,H8W_SINE,H8W_CRISP},
      {H8M_PD3,0,0,0,H8M_PD1,0,0,0}, {1,2,1,5,3,1,4,8}, {0,3,6,11,0,4,0,0},
      {122,108,110,98,106,110,88,76}, {0,0,0,0,0,0,0,0}, {84,52,74,40,56,78,44,24},
      {44,12,28,8,14,32,8,0}, {48,32,40,22,30,44,24,14}, {112,0,60,0,0,92,0,0},
      0, 76, 10, 72, 0, 2, H8F_LP12, 96, 24, 52 },
    /* 20: CHOIR 8OP — Formant Row vowel choir pad */
    { "CHOIR 8-OP", {12,1,0,14,19,20,5,2},
      {H8W_VOW_A,H8W_VOW_O,H8W_VOW_E,H8W_SINE,H8W_FORM_C,H8W_SINE,H8W_SINE,H8W_PINK},
      {H8M_PW,H8M_PD3,H8M_PW,0,0,0,0,0}, {1,2,3,1,2,4,1,1}, {0,7,14,3,9,17,5,0},
      {120,112,106,102,96,90,84,68}, {18,22,24,26,28,30,24,18}, {94,92,90,86,84,80,78,72},
      {118,114,110,98,92,86,80,60}, {72,70,68,62,58,54,52,44}, {104,94,82,0,0,0,0,0},
      10, 62, 4, 78, 0, 3, H8F_BP12, 76, 22, 20 },
    /* 21: SHIMR TX8 — TX81Z crystal shimmer ambient pad */
    { "SHIMMER TX 8-OP", {8,27,15,23,1,0,12,5},
      {H8W_TX3,H8W_SINE,H8W_TX7,H8W_SINE,H8W_TX5,H8W_SINE,H8W_GLASSH,H8W_SINE},
      {H8M_PD3,0,H8M_PW,H8M_PD1,0,H8M_FM,0,0}, {1,2,4,5,8,1,12,3}, {0,9,17,23,31,4,43,13},
      {120,84,82,96,92,114,66,88}, {22,20,24,22,28,24,28,20}, {98,92,94,88,86,96,82,84},
      {116,92,88,80,74,112,66,76}, {82,76,74,68,64,78,60,66}, {102,28,20,0,0,94,18,0},
      28, 74, 8, 84, 0, 3, H8F_LP12, 98, 22, 32 },
    /* 22: POLY BRAS8 — Warm lush 8-op polyphonic analog-FM brass */
    { "POLY BRASS 8-OP", {14,2,3,17,11,1,0,5},
      {H8W_SAWWRM,H8W_SINE,H8W_SAWFAT,H8W_SINE,H8W_TRI,H8W_SINE,H8W_SINE,H8W_SINE},
      {H8M_PD2,0,H8M_PD2,0,0,0,0,0}, {1,1,1,2,1,2,1,3}, {0,5,11,4,17,8,23,6},
      {120,110,116,104,108,100,102,92}, {16,24,18,26,20,28,14,22}, {82,76,80,72,78,68,74,66},
      {114,90,110,84,106,76,100,68}, {38,34,36,30,34,28,30,24}, {104,0,98,0,82,0,72,0},
      20, 68, 8, 72, 0, 0, H8F_LP12, 72, 24, 46 },
    /* 23: DX BELLS 8 — Sparkling crystalline 8-op chime bells */
    { "DX BELLS 8-OP", {7,15,8,23,5,2,1,0},
      {H8W_SINE,H8W_CHIME,H8W_GLASSH,H8W_SINE,H8W_BELL17,H8W_TRI,H8W_SINE,H8W_SINE},
      {0,0,0,H8M_PD1,0,0,0,0}, {1,3,7,1,11,14,2,5}, {0,11,23,4,37,19,7,13},
      {122,108,104,116,98,92,94,88}, {0,0,0,0,0,0,0,0}, {90,72,62,86,52,44,76,58},
      {16,8,0,12,0,0,6,0}, {78,64,54,74,46,40,68,52}, {108,0,0,94,0,0,58,0},
      12, 76, 4, 68, 0, 1, H8F_BYPASS, 120, 8, 0 },
    /* 24: FLUTE 8OP — Breathy expressive woodwind lead */
    { "FLUTE 8-OP", {4,3,10,18,2,11,5,0},
      {H8W_FLUTE,H8W_SINE,H8W_VOW_U,H8W_SINE,H8W_TRI,H8W_SINE,H8W_PINK,H8W_CRISP},
      {0,0,H8M_PW,0,0,0,0,0}, {1,2,1,3,2,1,1,2}, {0,2,5,0,3,0,7,0},
      {120,104,96,92,78,88,54,68}, {14,18,16,20,18,22,8,4}, {82,76,78,68,74,64,46,24},
      {112,96,104,76,92,68,42,16}, {32,28,30,24,26,22,20,16}, {114,0,56,0,28,0,24,0},
      6, 56, 4, 64, 1, 3, H8F_LP12, 92, 16, 22 },
    /* 25: GLASS PAD8 — Airy shimmering glass vector-like pad */
    { "GLASS PAD 8-OP", {0,1,12,20,25,31,14,5},
      {H8W_GLASSH,H8W_TRI,H8W_HOLLOW,H8W_SINE,H8W_ABS,H8W_SINE,H8W_VOW_I,H8W_SINE},
      {H8M_PW,H8M_PD1,H8M_PW,0,H8M_PD3,0,H8M_PW,0}, {1,2,1,3,4,1,2,6}, {0,6,13,3,19,8,25,11},
      {118,86,114,80,108,76,102,70}, {18,22,20,24,22,26,18,22}, {94,90,92,86,88,82,84,78},
      {114,102,110,96,106,90,102,84}, {72,68,70,64,66,60,62,56}, {96,58,92,48,84,40,72,30},
      48, 66, 8, 86, 0, 3, H8F_LP12, 102, 18, 28 },
    /* 26: WOOD PERC8 — Woody resonant mallet/kalimba percussive synth */
    { "WOOD PERC 8-OP", {2,7,3,6,0,1,4,5},
      {H8W_PARAB,H8W_SINE,H8W_HALF,H8W_SINE,H8W_REED,H8W_QUART,H8W_SINE,H8W_NOISE},
      {0,0,H8M_PD1,0,0,0,0,0}, {1,3,1,7,2,5,4,9}, {0,0,4,14,0,18,0,0},
      {122,106,112,96,90,86,90,74}, {0,0,0,0,0,0,0,0}, {68,30,58,20,44,16,30,14},
      {34,12,24,0,10,0,0,0}, {44,22,38,14,32,12,22,12}, {114,0,86,0,42,0,0,0},
      6, 72, 4, 64, 0, 1, H8F_LP12, 84, 20, 40 },
    /* 27: AIR CHOIR8 — Breathy formant choir pad with airy noise exciter */
    { "AIR CHOIR 8-OP", {12,1,0,14,19,20,5,2},
      {H8W_FORM_C,H8W_SINE,H8W_VOW_E,H8W_SINE,H8W_VOW_O,H8W_HALF,H8W_SINE,H8W_CRISP},
      {H8M_PW,H8M_PD3,H8M_PW,0,0,0,0,0}, {1,2,3,1,2,4,1,1}, {0,8,16,4,11,19,6,0},
      {120,112,108,104,98,92,88,70}, {16,20,22,24,26,28,22,16}, {94,92,90,86,84,80,78,70},
      {116,112,108,96,92,86,80,64}, {68,66,64,58,54,50,48,40}, {104,94,84,0,0,0,0,0},
      16, 66, 6, 80, 0, 3, H8F_LP12, 94, 18, 28 },
    /* 28: METL IND 8 — Metallic FM clang & gong partials */
    { "METAL INDUST 8-OP", {15,13,5,28,8,1,0,4},
      {H8W_METCL,H8W_SAW,H8W_GONG,H8W_SINE,H8W_PLS12,H8W_SINE,H8W_CHEB5,H8W_NOISE},
      {H8M_FM,H8M_PD3,H8M_SYNC,0,H8M_PD2,0,0,0}, {1,2,3,5,7,11,13,17}, {0,29,47,61,73,83,91,17},
      {120,94,120,106,96,98,94,84}, {0,0,0,2,0,4,0,0}, {78,66,70,58,62,50,46,38},
      {68,44,50,28,36,20,16,10}, {52,44,48,36,40,30,26,22}, {112,82,0,0,64,0,0,0},
      24, 82, 20, 84, 0, 1, H8F_LP12, 104, 30, 36 },
    /* 29: WARM KEYS8 — Rich vintage 8-op hybrid electric keyboard */
    { "WARM KEYS 8-OP", {2,19,14,0,3,7,1,5},
      {H8W_SINE,H8W_TRI,H8W_PARAB,H8W_SINE,H8W_HALF,H8W_SINE,H8W_FLUTE,H8W_SINE},
      {H8M_PD1,0,0,0,H8M_PD2,0,0,0}, {1,1,1,6,2,3,1,8}, {0,3,6,2,9,5,12,4},
      {122,106,116,98,98,88,86,80}, {0,0,0,0,0,0,0,0}, {82,64,78,42,72,48,58,36},
      {54,22,46,0,32,0,24,0}, {48,40,46,28,42,30,36,24}, {108,0,98,0,60,0,38,0},
      8, 62, 6, 66, 0, 1, H8F_LP12, 92, 16, 30 },
    /* 30: DONK SUB8 — Hollow UK-garage FM donk bass */
    { "DONK SUB 8-OP",  {3,4,2,11,5,1,0,7},
      {H8W_SINE,H8W_SINFOLD,H8W_HOLLOW,H8W_SINE,H8W_SUBOCT,H8W_SINE,H8W_TRI,H8W_SINE},
      {0,H8M_PD1,0,0,0,0,0,0}, {0,2,1,4,1,3,2,5}, {0,0,2,0,0,4,0,0},
      {124,116,96,96,92,84,82,76}, {0,0,0,0,0,0,0,0}, {54,34,40,22,46,20,24,18},
      {72,8,12,0,36,0,0,0}, {22,16,18,14,20,14,12,12}, {116,0,38,0,32,0,0,0},
      4, 76, 10, 64, 1, 2, H8F_LP12, 68, 22, 48 },
    /* 31: STEEL DRM8 — Bright Caribbean steelpan metallic mallet */
    { "STEEL DRUM 8-OP", {7,8,15,2,5,1,0,3},
      {H8W_SINE,H8W_CHIME,H8W_SINFOLD,H8W_SINE,H8W_BELLRG,H8W_TRI,H8W_SINE,H8W_SINE},
      {0,H8M_PD2,0,H8M_PD1,0,0,0,0}, {1,2,4,1,3,6,2,5}, {0,3,7,0,11,17,4,9},
      {122,106,108,112,98,88,84,80}, {0,0,0,0,0,0,0,0}, {82,66,58,76,48,38,60,44},
      {44,18,12,32,12,8,18,12}, {46,36,30,42,26,20,34,22}, {112,0,0,88,0,0,42,0},
      10, 74, 8, 68, 0, 2, H8F_HP12, 14, 24, 0 },

    /* =====================================================================
     * HYPER8 v2 +16 Curated Musical Presets (32..47)
     * Showcasing Dual Filter, 13 DAHDSR, 3 LFOs/Step-LFO, Waves 64..95
     * ===================================================================== */
    /* 32: LUSH GLASS — Glassy FM bell pad with stereo spread & ZDF LP24 */
    { "LUSH GLASS", {0,2,14,15,8,5,1,3},
      {H8W_GLASS_PURE,H8W_BELL_TINE,H8W_TYNE_CORE,H8W_SINE,H8W_VOX_ALTO,H8W_SINE,H8W_CHEB_EVEN,H8W_NOISE_AIR},
      {H8M_PM,0,H8M_PW,0,H8M_PD1,0,0,0}, {1,2,1,3,2,4,1,1}, {0,7,14,3,9,18,5,0},
      {118,106,112,98,104,92,96,72}, {16,12,20,16,24,18,14,6}, {94,86,92,80,88,76,82,64},
      {114,88,108,76,102,68,94,32}, {74,66,70,58,66,54,62,48}, {104,0,94,0,84,0,70,0},
      18, 66, 6, 74, 0, 3, H8F_LP12, 102, 18, 28,
      1, H8_FLT2_LP24, 96, 22, 14, 30, H8_FLT_SERIES, 127,
      {38, 64, 90, 64, 46, 64, 82, 64}, {-12,-18,-8,-16,-10,-14,-6,-20}, {0,16,0,8,0,0,0,0},
      { {8, 28, 12, 72, 64, 54, 28, H8G_DST_FLT1_CUT, 24}, {0, 42, 0, 68, 84, 58, 18, H8G_DST_PAN_WIDTH, 0} },
      { {H8L_SIN, 36, 18, H8L_DST_MORPH, 0, 48}, {H8L_TRI, 24, 14, H8L_DST_FLT2_CUT, 0, 40}, {H8L_SIN, 42, 6, H8L_DST_PITCH, 1, 52} },
      {0} },

    /* 33: JADE PLUCK — Clean acoustic/koto hybrid with Comb+ & ZDF LP24 */
    { "JADE PLUCK", {11,7,2,3,8,1,0,5},
      {H8W_HARP_PLK,H8W_ASYM_SIN1,H8W_MARIMBA_W,H8W_SINE,H8W_TRI,H8W_SINE,H8W_NOISE_BP,H8W_SINE},
      {H8M_PD3,0,0,0,H8M_PD1,0,0,0}, {1,2,1,4,3,1,2,6}, {0,3,7,11,0,4,0,0},
      {120,106,112,94,108,96,82,72}, {0,0,0,0,0,0,0,0}, {88,54,78,42,58,72,32,26},
      {42,14,28,0,14,24,0,0}, {50,36,44,28,34,42,20,16}, {112,0,76,0,0,70,0,0},
      8, 72, 8, 70, 0, 2, H8F_COMB_POS, 92, 24, 34,
      1, H8_FLT2_LP24, 98, 18, 12, 36, H8_FLT_SERIES, 127,
      {48, 64, 80, 64, 56, 72, 64, 64}, {-10,-22,-12,-24,-14,-10,-16,-20}, {0,12,0,0,0,0,0,0},
      { {0, 0, 6, 46, 20, 38, 34, H8G_DST_FLT2_CUT, 32}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 48, 5, H8L_DST_PITCH, 1, 32}, {0}, {0} },
      {0} },

    /* 34: OBX HYBRID — Warm ZDF 24dB Ladder polyphonic brass */
    { "OBX HYBRID", {14,2,3,17,11,1,0,5},
      {H8W_STR_ENSEM,H8W_SINE,H8W_SAWWRM,H8W_SINE,H8W_HORN_FR,H8W_SINE,H8W_SAWFAT,H8W_SINE},
      {H8M_PD2,0,H8M_PW,0,0,0,H8M_PD2,0}, {1,1,1,2,1,2,1,3}, {0,5,11,3,16,7,22,9},
      {120,104,116,98,108,94,98,86}, {10,18,12,20,14,22,10,16}, {84,78,82,72,78,68,74,64},
      {116,90,112,84,106,78,98,68}, {38,34,36,30,34,28,30,24}, {104,0,98,0,84,0,72,0},
      16, 68, 8, 72, 0, 0, H8F_LP12, 86, 20, 32,
      1, H8_FLT2_LP24, 80, 30, 20, 46, H8_FLT_SERIES, 127,
      {42, 64, 86, 64, 52, 64, 76, 64}, {-8,-16,-8,-16,-10,-16,-8,-16}, {12,0,12,0,8,0,8,0},
      { {0, 18, 8, 74, 72, 38, 42, H8G_DST_FLT2_CUT, 28}, {0, 12, 0, 56, 40, 32, 20, H8G_DST_FM_DEPTH, 20} },
      { {H8L_SIN, 52, 7, H8L_DST_PITCH, 1, 44}, {H8L_TRI, 28, 12, H8L_DST_PW_SYNC, 0, 24}, {0} },
      {0} },

    /* 35: FORMNT VOC — Dual vowel formant sweep choir/synth */
    { "FORMANT VOCAL", {12,1,0,14,19,20,5,2},
      {H8W_VOX_SOP,H8W_VOX_TENOR,H8W_VOX_ALTO,H8W_SINE,H8W_FORM_C,H8W_SINE,H8W_NOISE_AIR,H8W_SINE},
      {H8M_PW,H8M_PD3,H8M_PW,0,0,0,0,0}, {1,1,2,1,1,3,1,2}, {0,6,13,3,9,16,4,0},
      {118,110,108,96,108,88,54,78}, {18,22,20,24,22,26,14,20}, {94,90,92,84,86,80,72,74},
      {116,112,110,94,98,84,48,70}, {68,66,64,58,60,54,44,48}, {102,94,88,0,0,0,28,0},
      14, 60, 4, 76, 0, 3, H8F_FORMANT_VOW, 62, 46, 36,
      1, H8_FLT2_LP24, 90, 20, 14, 24, H8_FLT_SERIES, 127,
      {38, 64, 90, 64, 54, 64, 74, 64}, {-6,-10,-8,-16,-10,-16,-14,-16}, {0,0,0,0,0,0,0,0},
      { {6, 32, 10, 78, 64, 62, 34, H8G_DST_FLT1_CUT, 16}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 32, 26, H8L_DST_FLT1_CUT, 0, 32}, {H8L_TRI, 46, 5, H8L_DST_PITCH, 1, 48}, {0} },
      {0} },

    /* 36: STEP PULSE — 8-Step LFO rhythmic gated arp synth */
    { "STEP PULSE", {2,10,3,17,14,1,0,5},
      {H8W_ASYM_SIN1,H8W_SINE,H8W_PLS25,H8W_SINE,H8W_CHEB_ODD,H8W_SINE,H8W_SUBOCT,H8W_SINE},
      {H8M_PW,0,H8M_PD1,0,0,0,0,0}, {1,2,1,3,2,4,0,1}, {0,3,6,0,9,4,0,0},
      {120,106,110,94,94,88,98,80}, {0,0,0,0,0,0,0,0}, {76,58,72,48,64,42,74,40},
      {106,68,98,54,82,42,96,38}, {30,26,28,22,26,20,28,18}, {104,0,92,0,66,0,74,0},
      12, 74, 10, 68, 0, 1, H8F_LP12, 68, 36, 30,
      1, H8_FLT2_LP24, 74, 32, 18, 28, H8_FLT_SERIES, 127,
      {44, 64, 84, 64, 54, 64, 64, 64}, {-8,-18,-10,-20,-12,-20,-6,-18}, {8,0,10,0,0,0,0,0},
      { {0, 2, 0, 52, 48, 28, 24, H8G_DST_FM_DEPTH, 24}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_TRI, 28, 12, H8L_DST_PW_SYNC, 0, 0}, {0}, {H8L_STEP8, 72, 42, H8L_DST_FLT1_CUT, 1, 0} },
      {48, -24, 32, -16, 56, 12, -32, 24} },

    /* 37: TINE GRAND — Velocity-layered warm tine electric grand */
    { "TINE GRAND", {2,19,0,7,14,3,1,5},
      {H8W_TYNE_CORE,H8W_SINE,H8W_PARAB,H8W_SINE,H8W_BELL_TINE,H8W_SINE,H8W_HARP_PLK,H8W_SINE},
      {0,0,H8M_PD1,0,0,0,0,0}, {1,1,1,14,2,4,1,7}, {0,2,4,0,6,2,8,0},
      {122,102,116,92,90,82,84,74}, {0,0,0,0,0,0,0,0}, {86,62,82,30,74,36,64,28},
      {44,12,38,0,22,0,20,0}, {50,40,46,24,40,26,38,22}, {108,0,98,0,58,0,46,0},
      6, 64, 4, 62, 0, 1, H8F_LP12, 104, 14, 24,
      1, H8_FLT2_LP24, 108, 12, 10, 22, H8_FLT_SERIES, 127,
      {52, 64, 76, 64, 46, 64, 82, 64}, {-10,-22,-10,-28,-14,-24,-12,-24}, {0,0,0,0,0,0,0,0},
      { {0, 0, 0, 44, 18, 36, 22, H8G_DST_FM_DEPTH, 40}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 42, 4, H8L_DST_PITCH, 1, 24}, {H8L_SIN, 30, 10, H8L_DST_AMP, 0, 20}, {0} },
      {0} },

    /* 38: BOWED CELL — Coupled bowed string / FM cello */
    { "BOWED CELLO", {3,4,14,2,11,5,1,0},
      {H8W_STR_CELLO,H8W_ASYM_SIN2,H8W_SAWWRM,H8W_SINE,H8W_BASSOON,H8W_SINE,H8W_NOISE_BP,H8W_SINE},
      {H8M_PD2,H8M_FM,0,0,0,0,0,0}, {1,1,1,2,1,3,1,2}, {0,4,7,2,11,5,0,0},
      {120,108,112,98,96,90,48,80}, {24,28,22,26,26,30,8,20}, {88,84,86,78,82,74,38,70},
      {118,104,114,94,106,86,20,76}, {54,50,52,44,48,40,26,38}, {108,0,90,0,64,0,22,0},
      12, 66, 8, 70, 0, 3, H8F_PEAK, 64, 30, 20,
      1, H8_FLT2_LP24, 78, 24, 18, 36, H8_FLT_SERIES, 127,
      {54, 64, 74, 64, 58, 64, 64, 64}, {-8,-16,-10,-18,-10,-16,-18,-18}, {10,14,0,0,0,0,0,0},
      { {4, 34, 8, 82, 88, 48, 26, H8G_DST_FM_DEPTH, 28}, {0, 24, 0, 74, 78, 46, 28, H8G_DST_FLT2_CUT, 24} },
      { {H8L_SIN, 56, 8, H8L_DST_PITCH, 1, 48}, {0}, {0} },
      {0} },

    /* 39: SUB CATHED — Deep warm cathedral sub organ/bass */
    { "SUB CATHEDRAL", {0,4,3,1,19,2,5,7},
      {H8W_ORG_CHURCH,H8W_SUBOCT,H8W_SINE,H8W_HORN_FR,H8W_ORG_B3,H8W_SINE,H8W_TRI,H8W_SINE},
      {0,0,H8M_PD1,0,0,0,0,0}, {0,1,1,2,1,3,2,4}, {0,2,0,4,3,0,5,0},
      {122,94,104,96,92,86,98,78}, {4,2,6,4,6,4,4,2}, {74,66,70,56,66,50,58,46},
      {118,96,110,72,102,60,84,48}, {36,30,34,26,32,24,28,22}, {114,88,68,0,56,0,0,0},
      4, 58, 6, 66, 1, 3, H8F_LP12, 64, 18, 28,
      1, H8_FLT2_LP24, 54, 28, 16, 40, H8_FLT_SERIES, 127,
      {64, 64, 64, 64, 64, 64, 64, 64}, {-12,-14,-10,-18,-12,-18,-14,-18}, {0,8,0,0,0,0,0,0},
      { {0, 4, 8, 68, 72, 34, 30, H8G_DST_FLT2_CUT, 22}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_TRI, 24, 10, H8L_DST_FLT1_CUT, 0, 24}, {0}, {0} },
      {0} },

    /* 40: MARIMB STR — Split-filter woody marimba (Ops 0..3->FLT1) + string pad (Ops 4..7->FLT2) */
    { "MARIMBA STRINGS", {19,2,7,3,0,1,5,14},
      {H8W_MARIMBA_W,H8W_SINE,H8W_PARAB,H8W_SINE,H8W_STR_ENSEM,H8W_SINE,H8W_VOX_ALTO,H8W_SINE},
      {0,0,0,0,H8M_PW,0,H8M_PD1,0}, {1,4,1,9,1,2,2,3}, {0,0,3,12,6,11,15,4},
      {122,102,110,90,112,94,102,86}, {0,0,0,0,16,18,14,16}, {78,38,66,26,94,88,92,84},
      {34,12,24,0,114,96,108,88}, {48,26,42,18,72,66,68,60}, {114,0,88,0,104,0,92,0},
      0, 66, 4, 72, 0, 1, H8F_LP12, 96, 16, 36,
      1, H8_FLT2_LP24, 86, 20, 10, 30, H8_FLT_SPLIT_OP_03_47, 64,
      {50, 64, 78, 64, 36, 64, 92, 64}, {-10,-20,-12,-24,-8,-14,-10,-16}, {0,0,0,0,0,0,0,0},
      { {0, 28, 8, 86, 84, 62, 32, H8G_DST_FLT2_CUT, 16}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 32, 14, H8L_DST_FLT2_CUT, 0, 48}, {0}, {0} },
      {0} },

    /* 41: CRYSTL ARP — Shimmer step-LFO vibraphone/bell arpeggio */
    { "CRYSTAL ARP", {7,15,8,23,5,2,1,0},
      {H8W_VIBES,H8W_SINE,H8W_GLASS_PURE,H8W_SINE,H8W_CHEB_EVEN,H8W_SINE,H8W_BELL_TINE,H8W_SINE},
      {0,0,H8M_PD1,0,0,0,0,0}, {1,4,2,7,3,1,5,2}, {0,6,12,3,18,5,24,8},
      {120,106,108,96,92,88,84,78}, {0,0,0,0,0,0,0,0}, {94,74,86,62,76,54,72,50},
      {72,38,56,22,42,16,34,14}, {68,54,60,44,52,38,48,34}, {112,0,90,0,64,0,50,0},
      10, 72, 6, 70, 0, 2, H8F_LP12, 108, 14, 22,
      1, H8_FLT2_LP24, 94, 26, 12, 24, H8_FLT_SERIES, 127,
      {34, 64, 94, 64, 48, 64, 80, 64}, {-12,-18,-10,-22,-14,-20,-12,-20}, {0,0,0,0,0,0,0,0},
      { {0, 0, 4, 64, 32, 48, 20, H8G_DST_PAN_WIDTH, 0}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 38, 6, H8L_DST_PITCH, 0, 24}, {0}, {H8L_STEP8, 68, 40, H8L_DST_FLT2_CUT, 1, 0} },
      {36, -18, 52, 10, -28, 44, -8, 60} },

    /* 42: WARM ANLG8 — Zero-aliasing dual-ladder warm analog pad */
    { "WARM ANALOG 8-OP", {14,2,0,1,15,3,5,7},
      {H8W_SAWWRM,H8W_SINE,H8W_STR_ENSEM,H8W_SINE,H8W_CHEB2,H8W_SINE,H8W_SUBOCT,H8W_SINE},
      {H8M_PW,0,H8M_PD2,0,0,0,0,0}, {1,1,1,2,1,2,0,1}, {0,7,14,4,21,8,3,11},
      {118,100,114,96,106,92,96,84}, {14,16,18,18,16,20,12,16}, {94,90,92,86,88,82,86,78},
      {116,102,112,96,108,90,104,82}, {68,64,66,60,62,56,60,52}, {104,0,98,0,86,0,74,0},
      20, 58, 6, 74, 0, 3, H8F_LP24, 86, 20, 26,
      1, H8_FLT2_LP24, 82, 24, 16, 32, H8_FLT_SERIES, 127,
      {36, 64, 92, 64, 48, 64, 80, 64}, {-8,-14,-8,-16,-10,-16,-8,-16}, {8,0,8,0,0,0,0,0},
      { {0, 28, 12, 84, 78, 58, 30, H8G_DST_FLT1_CUT, 20}, {8, 36, 0, 88, 72, 62, 26, H8G_DST_FLT2_CUT, 16} },
      { {H8L_TRI, 22, 18, H8L_DST_FLT2_CUT, 0, 40}, {H8L_SIN, 34, 14, H8L_DST_PW_SYNC, 0, 32}, {H8L_SIN, 44, 5, H8L_DST_PITCH, 1, 56} },
      {0} },

    /* 43: HARP WIND — Comb+ + ZDF Ladder organic plucked harp */
    { "HARP WIND",  {19,2,7,3,11,1,0,5},
      {H8W_HARP_PLK,H8W_SINE,H8W_FLUTE,H8W_SINE,H8W_STR_CELLO,H8W_SINE,H8W_NOISE_AIR,H8W_SINE},
      {0,0,H8M_PW,0,0,0,0,0}, {1,2,1,3,1,4,1,2}, {0,3,6,2,9,4,0,0},
      {122,104,108,92,96,88,54,72}, {0,0,6,0,10,4,0,0}, {90,58,82,46,84,52,32,28},
      {48,18,62,12,52,16,0,0}, {58,40,52,30,50,34,20,18}, {114,0,86,0,72,0,28,0},
      6, 64, 4, 68, 0, 2, H8F_COMB_POS, 84, 24, 30,
      1, H8_FLT2_LP24, 96, 16, 10, 34, H8_FLT_SERIES, 127,
      {42, 64, 86, 64, 52, 64, 76, 64}, {-10,-20,-10,-22,-12,-20,-14,-20}, {0,0,0,0,0,0,0,0},
      { {0, 0, 4, 60, 24, 48, 32, H8G_DST_FLT1_CUT, 28}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 36, 12, H8L_DST_FLT1_CUT, 0, 36}, {0}, {0} },
      {0} },

    /* 44: VOX MORPH8 — Group-Env morphing vocal choir pad */
    { "VOX MORPH 8-OP", {12,20,1,0,14,19,5,2},
      {H8W_VOX_ALTO,H8W_VOX_BASS,H8W_VOX_SOP,H8W_SINE,H8W_VOX_TENOR,H8W_SINE,H8W_NOISE_LP,H8W_SINE},
      {H8M_PW,0,H8M_PD3,0,H8M_PW,0,0,0}, {1,0,1,2,1,3,1,2}, {0,7,14,4,9,17,3,0},
      {120,110,114,96,104,90,48,76}, {20,24,22,26,24,28,16,22}, {96,94,94,86,90,82,76,74},
      {118,114,112,96,106,86,44,72}, {74,72,70,62,66,56,48,50}, {104,92,96,0,80,0,22,0},
      24, 62, 6, 76, 0, 3, H8F_FORMANT_VOW, 58, 42, 44,
      1, H8_FLT2_LP24, 84, 22, 12, 28, H8_FLT_SERIES, 127,
      {34, 64, 94, 64, 52, 64, 76, 64}, {-6,-10,-8,-14,-8,-14,-12,-14}, {0,0,0,0,0,0,0,0},
      { {10, 38, 12, 76, 68, 56, 38, H8G_DST_FOLD_MORPH, 16}, {0, 26, 8, 70, 58, 52, 34, H8G_DST_FLT1_CUT, 20} },
      { {H8L_SIN, 28, 22, H8L_DST_FLT1_CUT, 0, 44}, {H8L_TRI, 46, 5, H8L_DST_PITCH, 1, 48}, {0} },
      {0} },

    /* 45: CLARINET 8 — Odd-harmonic reed + HP12/LP24 dual woodwind */
    { "CLARINET 8-OP", {4,3,10,18,2,11,5,0},
      {H8W_CLARINET,H8W_SINE,H8W_OBOE,H8W_SINE,H8W_REED,H8W_SINE,H8W_NOISE_BP,H8W_SINE},
      {0,0,H8M_PW,0,0,0,0,0}, {1,2,1,3,2,1,1,2}, {0,2,4,0,3,0,6,0},
      {122,102,98,90,84,84,52,68}, {10,14,12,18,14,20,4,12}, {82,76,78,66,72,62,24,54},
      {114,96,104,74,90,66,10,42}, {34,28,30,24,26,22,16,18}, {114,0,66,0,34,0,20,0},
      8, 60, 4, 66, 1, 3, H8F_HP12, 16, 18, 0,
      1, H8_FLT2_LP24, 82, 22, 14, 34, H8_FLT_SERIES, 127,
      {60, 64, 68, 64, 62, 64, 64, 64}, {-12,-18,-14,-20,-14,-20,-18,-20}, {0,10,0,0,0,0,0,0},
      { {0, 6, 4, 38, 28, 24, 24, H8G_DST_FM_DEPTH, 30}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 54, 6, H8L_DST_PITCH, 1, 36}, {0}, {0} },
      {0} },

    /* 46: SYNC LEVA — Clean expressive mono sync + wavefold lead */
    { "SYNC LEVA",  {9,10,4,18,15,2,5,0},
      {H8W_FOLD_SIN2,H8W_SINE,H8W_CHEB_ODD,H8W_SINE,H8W_ASYM_SIN1,H8W_SINE,H8W_TRI,H8W_SINE},
      {H8M_SYNC,0,H8M_SYNC,0,H8M_PD2,0,0,0}, {1,1,2,1,1,3,2,4}, {0,0,4,11,0,6,15,0},
      {120,106,110,104,96,92,94,80}, {0,0,0,0,2,4,0,2}, {72,62,68,54,62,48,46,42},
      {112,88,106,78,92,66,58,48}, {30,24,28,22,26,20,18,16}, {110,0,82,0,54,0,0,0},
      16, 78, 14, 72, 1, 1, H8F_LP12, 96, 26, 36,
      1, H8_FLT2_LP24, 88, 30, 18, 38, H8_FLT_SERIES, 127,
      {64, 64, 64, 64, 64, 64, 64, 64}, {-10,-16,-10,-18,-10,-18,-12,-18}, {12,18,10,0,8,0,0,0},
      { {0, 10, 0, 48, 36, 28, 22, H8G_DST_FOLD_MORPH, 24}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 58, 8, H8L_DST_PITCH, 1, 40}, {H8L_TRI, 34, 16, H8L_DST_PW_SYNC, 0, 28}, {0} },
      {0} },

    /* 47: AMBI DRIFT — 3-LFO evolving stereo crystalline ambient bed */
    { "AMBIENT DRIFT", {0,1,12,20,25,31,14,5},
      {H8W_GAMELAN,H8W_SINE,H8W_GLASS_PURE,H8W_SINE,H8W_FOLD_SIN3,H8W_SINE,H8W_VOX_ALTO,H8W_NOISE_VELV},
      {H8M_PW,0,H8M_PD1,0,H8M_PD3,0,H8M_PW,0}, {1,2,1,3,2,4,1,1}, {0,8,15,4,21,9,27,5},
      {118,110,112,108,104,104,100,84}, {16,20,14,18,18,20,14,12}, {98,94,96,90,92,86,90,74},
      {118,106,114,98,110,92,108,36}, {82,78,80,72,76,68,74,58}, {102,0,96,0,88,0,82,0},
      36, 62, 6, 80, 0, 3, H8F_MORPH_LP_HP, 44, 18, 30,
      1, H8_FLT2_LP24, 92, 22, 12, 26, H8_FLT_PARALLEL, 64,
      {28, 64, 100, 64, 42, 64, 86, 64}, {-10,-16,-10,-18,-12,-18,-10,-20}, {0,10,0,0,0,0,0,0},
      { {12, 42, 16, 88, 76, 70, 26, H8G_DST_PAN_WIDTH, 16}, {0, 36, 0, 84, 68, 64, 28, H8G_DST_FLT2_CUT, 20} },
      { {H8L_RND_SMOOTH, 24, 24, H8L_DST_FLT1_CUT, 0, 56}, {H8L_SIN, 18, 28, H8L_DST_MORPH, 0, 48}, {H8L_STEP8, 44, 26, H8L_DST_FLT2_CUT, 0, 40} },
      {24, -12, 40, 8, -24, 32, -16, 48} },

    /* =====================================================================
     * +8 Clean-Room ASM Leviasynth Multi-Archetype Showcase Presets (48..55)
     * ===================================================================== */
    /* 48: HYBRID BASS 8 — Punchy 8-op wavefold sub + resonant LP24 growl bass */
    { "HYBRID BASS 8", {4,11,3,18,2,10,5,0},
      {H8W_SUBOCT,H8W_CHEB3,H8W_SAWFAT,H8W_SINE,H8W_FOLD_SIN2,H8W_HALF,H8W_ASYM_SIN2,H8W_NOISE_BP},
      {0,H8M_FM,H8M_PD2,0,H8M_SYNC,0,0,0}, {0,1,1,2,1,3,2,4}, {0,0,3,7,0,4,0,0},
      {124,114,116,108,118,104,100,66}, {0,0,0,0,0,0,0,0}, {60,36,48,28,44,24,26,16},
      {118,28,68,14,54,10,0,0}, {22,18,20,16,18,14,14,12}, {116,0,82,0,36,0,0,0},
      12, 88, 26, 76, 1, 2, H8F_LP12, 44, 56, 78,
      1, H8_FLT2_LP24, 62, 46, 36, 54, H8_FLT_SERIES, 127,
      {64, 64, 48, 64, 80, 64, 64, 64}, {-6,-14,-8,-18,-10,-16,-14,-18}, {16,18,0,0,12,0,0,0},
      { {0, 0, 4, 46, 36, 20, 44, H8G_DST_FM_DEPTH, 36}, {0, 0, 2, 42, 30, 22, 38, H8G_DST_FLT2_CUT, 32} },
      { {H8L_TRI, 34, 16, H8L_DST_PW_SYNC, 0, 20}, {0}, {0} },
      {0} },

    /* 49: FM BELL TINE — Pure glassy DX tine + shimmering high harmonics */
    { "FM BELL TINE", {2,6,19,7,14,3,1,5},
      {H8W_TYNE_CORE,H8W_CHIME,H8W_SINE,H8W_BELL_TINE,H8W_GLASS_PURE,H8W_SINE,H8W_TX6,H8W_SINE},
      {0,H8M_PD1,0,0,0,H8M_FM,0,0}, {1,14,1,7,2,11,3,9}, {0,4,2,11,5,19,0,13},
      {122,112,116,108,106,104,96,94}, {0,0,0,0,0,0,0,0}, {84,48,80,32,68,26,56,22},
      {42,10,36,0,22,0,14,0}, {54,38,48,26,42,22,36,20}, {110,0,94,0,66,0,38,0},
      8, 76, 6, 64, 0, 1, H8F_PEAK, 96, 28, 30,
      1, H8_FLT2_LP24, 108, 16, 8, 22, H8_FLT_SERIES, 127,
      {50, 64, 78, 64, 40, 64, 88, 64}, {-10,-22,-10,-26,-14,-24,-14,-24}, {0,10,0,0,0,0,0,0},
      { {0, 0, 6, 48, 24, 40, 30, H8G_DST_FM_DEPTH, 44}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 36, 8, H8L_DST_AMP, 0, 32}, {H8L_SIN, 24, 14, H8L_DST_FLT1_CUT, 0, 28}, {0} },
      {0} },

    /* 50: CLAVINET SYNC — Crisp funky hard-sync + comb string pickup snap */
    { "CLAVINET SYNC", {10,2,17,3,4,1,0,5},
      {H8W_SYNCPK,H8W_SINE,H8W_PLS12,H8W_HALF,H8W_CHEB_EVEN,H8W_QUART,H8W_SINE,H8W_CRISP},
      {H8M_SYNC,0,H8M_PW,0,H8M_PD3,0,0,0}, {1,3,1,5,2,7,1,4}, {0,0,4,0,7,0,3,0},
      {122,114,114,106,108,104,96,92}, {0,0,0,0,0,0,0,0}, {76,48,72,34,64,28,46,20},
      {64,0,50,0,34,0,0,0}, {32,22,28,18,22,16,18,14}, {114,0,92,0,56,0,0,0},
      16, 86, 20, 48, 0, 2, H8F_COMB_POS, 94, 34, 36,
      1, H8_FLT2_LP24, 114, 22, 18, 34, H8_FLT_SERIES, 127,
      {48, 64, 80, 64, 58, 64, 68, 64}, {-10,-20,-10,-22,-12,-22,-16,-20}, {14,0,8,0,0,0,0,0},
      { {0, 0, 2, 40, 18, 28, 32, H8G_DST_FM_DEPTH, 36}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_TRI, 44, 18, H8L_DST_PW_SYNC, 0, 0}, {0}, {0} },
      {0} },

    /* 51: KARP PLUCK 8 — Acoustic nylon/zither Karplus + Comb- harmonic pluck */
    { "KARP PLUCK 8", {19,7,11,2,8,1,0,5},
      {H8W_HARP_PLK,H8W_SINE,H8W_BENT,H8W_TRI,H8W_MARIMBA_W,H8W_SINE,H8W_NOISE_BP,H8W_NOISE_AIR},
      {0,H8M_PD1,H8M_PD3,0,0,0,0,0}, {1,2,1,3,2,5,1,1}, {0,3,6,9,2,5,0,0},
      {122,110,114,104,104,98,94,88}, {0,0,0,0,0,0,0,0}, {84,52,78,36,64,28,18,12},
      {54,0,42,0,26,0,0,0}, {48,30,42,22,34,18,16,14}, {116,0,90,0,54,0,34,0},
      10, 74, 8, 66, 0, 2, H8F_COMB_NEG, 96, 30, 42,
      1, H8_FLT2_LP24, 102, 20, 10, 32, H8_FLT_PARALLEL, 56,
      {38, 64, 90, 64, 52, 64, 76, 64}, {-12,-22,-12,-24,-14,-24,-18,-22}, {0,12,0,0,0,0,0,0},
      { {0, 0, 4, 48, 22, 40, 36, H8G_DST_FLT2_CUT, 28}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 30, 8, H8L_DST_AMP, 0, 36}, {0}, {0} },
      {0} },

    /* 52: FORMANT LEAD — Expressive vocaloid mono saw-formant solo lead */
    { "FORMANT LEAD", {9,12,4,10,18,2,1,0},
      {H8W_VOX_ALTO,H8W_SAWFAT,H8W_FORM_C,H8W_SINE,H8W_ASYM_SIN1,H8W_CHEB2,H8W_TRI,H8W_NOISE_AIR},
      {H8M_PW,H8M_FM,H8M_PD2,0,0,0,0,0}, {1,1,2,1,1,3,2,1}, {0,5,0,9,4,0,7,0},
      {122,114,112,106,104,100,96,86}, {8,4,10,6,6,8,4,2}, {74,62,68,54,60,48,44,28},
      {114,88,108,76,94,64,58,20}, {28,22,26,18,22,16,16,14}, {112,0,86,0,58,0,28,0},
      20, 84, 18, 72, 1, 3, H8F_FORMANT_VOW, 46, 52, 54,
      1, H8_FLT2_LP24, 94, 24, 20, 36, H8_FLT_SERIES, 127,
      {64, 64, 64, 64, 64, 64, 64, 64}, {-8,-16,-10,-18,-10,-16,-12,-18}, {12,16,0,0,8,0,0,0},
      { {8, 22, 6, 62, 54, 34, 34, H8G_DST_FLT1_CUT, 28}, {0, 14, 0, 52, 46, 28, 22, H8G_DST_FOLD_MORPH, 20} },
      { {H8L_SIN, 56, 7, H8L_DST_PITCH, 1, 44}, {H8L_RND_SMOOTH, 28, 22, H8L_DST_FLT1_CUT, 0, 32}, {0} },
      {0} },

    /* 53: VECTOR CHORD — Dual-scene harmonic wavetable + choir chord morph pad */
    { "VECTOR CHORD", {0,14,12,20,25,31,15,5},
      {H8W_STR_ENSEM,H8W_CHEB_EVEN,H8W_VOX_SOP,H8W_TRI,H8W_GLASSH,H8W_SINE,H8W_VOW_O,H8W_SINE},
      {H8M_PW,0,H8M_PD3,0,H8M_PD1,0,H8M_PW,0}, {1,2,1,3,2,4,1,5}, {0,7,14,4,19,9,24,12},
      {118,108,114,104,110,100,104,96}, {22,26,24,28,24,30,20,26}, {94,88,92,84,88,80,84,76},
      {118,104,114,98,110,92,106,86}, {76,70,74,66,70,62,66,58}, {104,0,96,0,88,0,76,0},
      48, 72, 10, 88, 0, 3, H8F_MORPH_LP_HP, 56, 28, 38,
      1, H8_FLT2_LP24, 88, 24, 14, 28, H8_FLT_PARALLEL, 64,
      {24, 64, 104, 64, 36, 64, 92, 64}, {-8,-14,-8,-16,-10,-16,-10,-18}, {0,10,0,8,0,0,0,0},
      { {10, 36, 12, 82, 74, 64, 28, H8G_DST_PAN_WIDTH, 16}, {4, 32, 8, 78, 66, 60, 26, H8G_DST_FLT2_CUT, 22} },
      { {H8L_SIN, 22, 26, H8L_DST_MORPH, 0, 56}, {H8L_TRI, 30, 20, H8L_DST_FLT1_CUT, 0, 48}, {H8L_STEP8, 40, 24, H8L_DST_FLT2_CUT, 0, 40} },
      {-28, 12, 36, -12, 48, 20, -36, 28} },

    /* 54: SPECTRAL BRASS — Brass ensemble splitting Formant Peak + ZDF 24dB Ladder */
    { "SPECTRAL BRASS", {14,2,3,17,11,1,0,5},
      {H8W_HORN_FR,H8W_SAWWRM,H8W_FORM_B,H8W_SINE,H8W_SAWFAT,H8W_CHEB2,H8W_TRI,H8W_SINE},
      {H8M_PD2,0,H8M_PD1,0,H8M_PW,0,0,0}, {1,1,1,2,1,2,2,3}, {0,5,10,3,15,8,21,6},
      {120,112,116,106,112,104,102,96}, {14,20,16,22,18,24,14,20}, {84,76,82,72,78,68,74,64},
      {116,96,112,88,108,82,102,74}, {38,34,36,30,34,28,32,26}, {104,0,98,0,92,0,76,0},
      24, 78, 12, 74, 0, 0, H8F_PEAK, 68, 34, 48,
      1, H8_FLT2_LP24, 72, 32, 24, 52, H8_FLT_SPLIT_OP_03_47, 72,
      {36, 64, 92, 64, 44, 64, 84, 64}, {-8,-16,-8,-16,-10,-16,-10,-18}, {10,8,0,0,12,0,0,0},
      { {4, 22, 8, 72, 68, 42, 40, H8G_DST_FLT2_CUT, 32}, {0, 18, 0, 60, 50, 34, 24, H8G_DST_FM_DEPTH, 26} },
      { {H8L_SIN, 48, 8, H8L_DST_PITCH, 1, 48}, {H8L_TRI, 26, 14, H8L_DST_PW_SYNC, 0, 28}, {0} },
      {0} },

    /* 55: CHAOS KERNEL FX — Stepping ring-FM + cross-feedback sci-fi modular texture */
    { "CHAOS KERNEL FX", {15,28,8,23,13,5,2,4},
      {H8W_METCL,H8W_FOLD_SIN3,H8W_GONG,H8W_PLS12,H8W_CHEB5,H8W_SINFOLD,H8W_CRISP,H8W_NOISE_VELV},
      {H8M_FM,H8M_SYNC,H8M_PD3,H8M_FM,H8M_PW,H8M_PD2,0,0}, {1,3,5,7,11,13,17,2}, {0,37,61,83,19,47,73,29},
      {122,116,114,112,110,106,100,94}, {2,8,4,12,6,14,8,4}, {88,76,82,70,76,64,68,52},
      {102,84,92,72,78,64,52,44}, {64,54,58,46,52,42,44,36}, {116,84,0,72,0,60,0,0},
      44, 94, 34, 82, 0, 2, H8F_PEAK, 68, 48, 64,
      1, H8_FLT2_LP24, 98, 36, 46, 44, H8_FLT_PARALLEL, 62,
      {22, 106, 44, 88, 30, 98, 52, 78}, {-6,-12,-8,-14,-10,-14,-12,-16}, {26,22,18,16,20,14,12,8},
      { {8, 30, 10, 84, 72, 58, 46, H8G_DST_FM_DEPTH, 24}, {12, 24, 8, 76, 60, 52, 38, H8G_DST_FLT1_CUT, 20} },
      { {H8L_RND_SMOOTH, 38, 34, H8L_DST_FLT1_CUT, 0, 24}, {H8L_SH, 54, 28, H8L_DST_MORPH, 0, 18}, {H8L_STEP8, 76, 48, H8L_DST_PITCH, 0, 12} },
      {42, -36, 64, -18, 52, -48, 28, 58} },

    /* =====================================================================
     * Lote 2 +32 Presets (56..87): ASM Leviasynth Archetypes + 8 World Instruments
     * ===================================================================== */
    /* --- Group A: Morphing Wavetable-FM Hybrids (56..59) --- */
    /* 56: LEVIA MORPH PAD — Continuous 8-slot topology morph wavetable-FM hybrid pad */
    { "LEVIA MORPH PAD", {0,1,12,20,14,19,25,31},
      {H8W_KFOLD,H8W_GLASS_PURE,H8W_KHYPR,H8W_SINE,H8W_VOX_SOP,H8W_TRI,H8W_CHEB_EVEN,H8W_NOISE_AIR},
      {H8M_PW,0,H8M_PD1,0,H8M_PD3,0,H8M_PW,0}, {1,2,1,3,2,4,1,1}, {0,6,13,4,19,9,24,0},
      {120,104,114,98,108,92,102,68}, {14,18,16,20,18,22,12,8}, {96,90,92,86,88,82,84,64},
      {116,100,112,92,106,86,100,32}, {76,70,74,64,68,60,64,46}, {104,0,96,0,86,0,74,0},
      38, 70, 8, 82, 0, 3, H8F_MORPH_LP_HP, 52, 24, 34,
      1, H8_FLT2_LP24, 90, 22, 10, 28, H8_FLT_PARALLEL, 68,
      {26, 64, 102, 64, 40, 64, 88, 64}, {-8,-14,-10,-16,-10,-16,-12,-18}, {0,10,0,8,0,0,0,0},
      { {12, 34, 14, 82, 74, 62, 26, H8G_DST_PAN_WIDTH, 18}, {6, 30, 8, 78, 66, 58, 28, H8G_DST_FLT2_CUT, 22} },
      { {H8L_SIN, 24, 28, H8L_DST_MORPH, 0, 48}, {H8L_TRI, 32, 18, H8L_DST_FLT1_CUT, 0, 40}, {H8L_SIN, 44, 5, H8L_DST_PITCH, 1, 52} },
      {0} },

    /* 57: PHASE WAVEFOLD — West-coast wavefolder + split-filter PD lead */
    { "PHASE WAVEFOLD", {9,17,4,10,3,18,2,0},
      {H8W_FOLD_SIN2,H8W_SINE,H8W_FOLD_SIN3,H8W_SINE,H8W_SINFOLD,H8W_CHEB_ODD,H8W_ASYM_SIN1,H8W_SINE},
      {H8M_PD1,0,H8M_PD2,0,H8M_PD3,0,0,0}, {1,1,2,1,1,3,2,4}, {0,3,0,8,5,0,11,0},
      {112,106,108,100,104,96,94,82}, {0,2,0,4,4,6,2,4}, {80,68,74,58,68,52,56,44},
      {108,86,100,74,90,64,68,48}, {36,28,32,24,28,22,22,18}, {96,0,74,0,58,0,0,0},
      22, 80, 14, 74, 1, 1, H8F_LP24, 78, 26, 36,
      1, H8_FLT2_LP12, 86, 22, 14, 32, H8_FLT_SPLIT_OP_03_47, 54,
      {52, 64, 76, 64, 42, 64, 86, 64}, {-10,-18,-10,-20,-12,-18,-14,-20}, {12,14,8,0,10,0,0,0},
      { {0, 14, 4, 54, 42, 32, 28, H8G_DST_FOLD_MORPH, 26}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_TRI, 34, 16, H8L_DST_PW_SYNC, 0, 24}, {H8L_SIN, 52, 6, H8L_DST_PITCH, 1, 40}, {0} },
      {0} },

    /* 58: KERNEL VECTOR — Cross-morphing Chebyshev harmonic chord pad */
    { "KERNEL VECTOR", {12,20,0,14,25,31,15,5},
      {H8W_CHEB_EVEN,H8W_SINE,H8W_GLASSH,H8W_VOW_E,H8W_CHEB_ODD,H8W_SINE,H8W_TYNE_CORE,H8W_TRI},
      {H8M_PW,0,H8M_PD3,0,H8M_PD1,0,H8M_PW,0}, {1,2,1,3,2,4,1,5}, {0,8,15,4,21,10,27,13},
      {118,104,114,98,108,94,104,88}, {14,18,16,20,18,22,14,18}, {94,88,92,84,88,80,84,76},
      {116,102,112,96,108,90,104,82}, {74,68,72,64,68,60,64,56}, {104,0,94,0,86,0,76,0},
      44, 72, 8, 86, 0, 3, H8F_NOTCH, 64, 34, 28,
      1, H8_FLT2_LP24, 92, 24, 10, 30, H8_FLT_SERIES, 118,
      {28, 64, 100, 64, 38, 64, 90, 64}, {-8,-14,-8,-16,-10,-16,-10,-18}, {0,8,0,6,0,0,0,0},
      { {10, 32, 10, 78, 70, 58, 28, H8G_DST_FOLD_MORPH, 18}, {4, 28, 6, 74, 62, 54, 24, H8G_DST_PAN_WIDTH, 16} },
      { {H8L_SIN, 20, 24, H8L_DST_FLT1_CUT, 0, 44}, {H8L_TRI, 28, 22, H8L_DST_MORPH, 0, 40}, {0} },
      {0} },

    /* 59: SPECTRAL HYDRA — Evolving formant-resonant spectral hybrid texture */
    { "SPECTRAL HYDRA", {13,12,28,8,20,1,5,0},
      {H8W_RESPK,H8W_SINE,H8W_RESNT,H8W_VOX_TENOR,H8W_TYNE_CORE,H8W_SINE,H8W_ASYM_SIN2,H8W_NOISE_LP},
      {H8M_PD2,0,H8M_PW,0,H8M_PD1,0,0,0}, {1,2,1,3,2,5,1,1}, {0,5,11,3,17,7,23,0},
      {120,106,112,98,108,92,96,68}, {12,16,14,18,16,20,12,8}, {94,88,90,84,86,80,82,66},
      {116,102,110,94,104,88,96,36}, {72,66,70,60,64,56,60,44}, {106,0,92,0,82,0,64,0},
      30, 68, 10, 78, 0, 3, H8F_FORMANT_VOW, 54, 42, 36,
      1, H8_FLT2_BP24, 72, 26, 12, 24, H8_FLT_PARALLEL, 54,
      {34, 64, 94, 64, 46, 64, 82, 64}, {-8,-14,-10,-16,-10,-16,-12,-18}, {8,0,10,0,0,0,0,0},
      { {8, 30, 10, 76, 68, 56, 26, H8G_DST_FLT1_CUT, 18}, {0, 24, 6, 70, 58, 50, 22, H8G_DST_FLT2_CUT, 16} },
      { {H8L_RND_SMOOTH, 26, 26, H8L_DST_FLT1_CUT, 0, 48}, {H8L_SIN, 18, 22, H8L_DST_MORPH, 0, 40}, {0} },
      {0} },

    /* --- Group B: Punchy Basses (60..63) --- */
    /* 60: SUBWAVE PUNCH — Mono punchy sub + wavefolded FM transient bass */
    { "SUBWAVE PUNCH", {4,3,11,2,18,10,5,0},
      {H8W_SUBOCT,H8W_FOLD_SIN2,H8W_SINE,H8W_CHEB2,H8W_ASYM_SIN1,H8W_HALF,H8W_TRI,H8W_SINE},
      {0,H8M_FM,H8M_PD1,0,0,0,0,0}, {0,1,1,2,1,3,2,4}, {0,2,0,4,1,0,3,0},
      {124,110,112,96,96,88,82,74}, {0,0,0,0,0,0,0,0}, {64,38,52,26,40,22,26,20},
      {118,32,68,14,44,10,12,0}, {22,18,20,16,18,14,14,12}, {118,0,76,0,32,0,0,0},
      8, 76, 14, 68, 1, 1, H8F_LP24, 52, 26, 56,
      1, H8_FLT2_LP24, 64, 30, 28, 48, H8_FLT_SERIES, 127,
      {64, 64, 56, 64, 72, 64, 64, 64}, {-6,-14,-8,-18,-10,-16,-14,-18}, {12,14,0,0,8,0,0,0},
      { {0, 0, 2, 44, 28, 20, 40, H8G_DST_FM_DEPTH, 32}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 30, 10, H8L_DST_PW_SYNC, 0, 20}, {0}, {0} },
      {0} },

    /* 61: NEURO REESE 8 — Split-filter clean sub (LP24) + swept notch FM saw mid */
    { "NEURO REESE 8", {14,2,15,3,11,7,1,0},
      {H8W_SINE,H8W_SUBOCT,H8W_SINE,H8W_TRI,H8W_SAWFAT,H8W_CHEB3,H8W_OCTSAW,H8W_SINE},
      {0,0,0,0,H8M_PW,H8M_FM,H8M_PD2,0}, {0,1,1,2,1,1,1,2}, {0,3,6,2,11,17,23,8},
      {122,104,106,92,116,102,110,92}, {2,4,2,4,2,4,2,4}, {82,72,76,64,86,70,82,66},
      {116,88,108,76,114,82,108,74}, {30,26,28,22,32,24,28,22}, {116,0,76,0,104,0,88,0},
      12, 74, 14, 76, 0, 0, H8F_LP12, 58, 22, 34,
      1, H8_FLT2_LP24, 82, 38, 24, 38, H8_FLT_SPLIT_OP_03_47, 72,
      {64, 64, 58, 64, 42, 64, 86, 64}, {-6,-12,-8,-16,-8,-16,-10,-16}, {8,0,8,0,14,12,0,0},
      { {0, 8, 4, 64, 56, 36, 26, H8G_DST_FLT2_CUT, 24}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_TRI, 34, 24, H8L_DST_FLT2_CUT, 0, 24}, {H8L_SIN, 24, 18, H8L_DST_PW_SYNC, 0, 20}, {0} },
      {0} },

    /* 62: RUBBER PLUCK BS — Snappy mono resonant rubbery FM pluck bass */
    { "RUBBER PLUCK BS", {3,4,2,11,18,1,0,5},
      {H8W_PARAB,H8W_ASYM_SIN1,H8W_TX3,H8W_SINE,H8W_HOLLOW,H8W_SINE,H8W_TRI,H8W_SINE},
      {H8M_PD1,H8M_FM,0,0,H8M_PD2,0,0,0}, {0,1,1,3,1,2,2,4}, {0,2,0,5,0,3,0,0},
      {122,112,106,96,98,86,84,76}, {0,0,0,0,0,0,0,0}, {66,38,54,28,48,24,28,20},
      {92,20,44,0,28,0,0,0}, {24,16,20,14,18,14,12,12}, {116,0,66,0,28,0,0,0},
      6, 80, 12, 72, 1, 1, H8F_LP12, 58, 38, 68,
      1, H8_FLT2_LP12, 74, 28, 14, 48, H8_FLT_SERIES, 127,
      {64, 64, 64, 64, 64, 64, 64, 64}, {-6,-14,-8,-18,-10,-16,-14,-18}, {10,12,0,0,0,0,0,0},
      { {0, 0, 0, 38, 18, 22, 36, H8G_DST_FLT1_CUT, 36}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_EXP_DEC, 64, 22, H8L_DST_FM_DEPTH, 1, 0}, {0}, {0} },
      {0} },

    /* 63: BOWED UPRIGHT 8 — Acoustic-FM upright pizzicato/arco wood bass */
    { "BOWED UPRIGHT 8", {2,11,3,7,19,1,0,5},
      {H8W_STR_CELLO,H8W_SINE,H8W_HARP_PLK,H8W_HALF,H8W_BASSOON,H8W_SINE,H8W_NOISE_LP,H8W_NOISE_BP},
      {0,0,H8M_PD1,0,0,0,0,0}, {0,1,1,2,1,3,1,1}, {0,2,4,1,6,3,0,0},
      {122,104,114,92,98,84,68,58}, {2,0,0,0,4,2,0,0}, {76,46,66,34,68,36,22,14},
      {86,28,54,10,48,14,0,0}, {34,26,30,20,28,20,16,12}, {114,0,84,0,54,0,20,0},
      4, 64, 6, 66, 1, 3, H8F_COMB_POS, 54, 26, 28,
      1, H8_FLT2_LP24, 62, 18, 8, 34, H8_FLT_SERIES, 127,
      {58, 64, 70, 64, 60, 64, 64, 64}, {-8,-16,-10,-20,-10,-18,-14,-18}, {0,8,0,0,0,0,0,0},
      { {0, 4, 2, 54, 34, 30, 26, H8G_DST_FLT2_CUT, 34}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 44, 5, H8L_DST_PITCH, 1, 42}, {0}, {0} },
      {0} },

    /* --- Group C: Brutal & Expressive Leads (64..67) --- */
    /* 64: INDUSTRIAL SYNC — Cutting mono hard-sync + linear FM lead w/ ZDF drive */
    { "INDUSTRIAL SYNC", {9,10,18,4,17,2,5,0},
      {H8W_SYNCPK,H8W_CHEB5,H8W_SAWFAT,H8W_SINE,H8W_FOLD_SIN3,H8W_METCL,H8W_PLS12,H8W_SINE},
      {H8M_SYNC,H8M_FM,H8M_SYNC,0,H8M_PD2,0,0,0}, {1,1,2,1,1,3,2,4}, {0,4,0,13,6,19,9,0},
      {120,112,114,104,104,96,88,80}, {0,0,0,0,2,2,0,2}, {74,62,70,54,62,48,46,38},
      {110,82,102,70,88,58,52,40}, {28,22,26,18,22,18,16,14}, {112,0,84,0,58,0,0,0},
      16, 86, 20, 78, 1, 1, H8F_HP12, 18, 22, 0,
      1, H8_FLT2_LP24, 92, 34, 40, 42, H8_FLT_SERIES, 127,
      {64, 64, 64, 64, 64, 64, 64, 64}, {-10,-16,-10,-18,-12,-18,-14,-18}, {18,22,12,0,10,0,0,0},
      { {0, 6, 0, 52, 40, 26, 30, H8G_DST_FM_DEPTH, 28}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_EXP_DEC, 68, 14, H8L_DST_PITCH, 1, 0}, {H8L_SAW, 42, 20, H8L_DST_PW_SYNC, 0, 20}, {0} },
      {0} },

    /* 65: CYBER SHRED LD — Screaming stepped-wavefolder solo lead */
    { "CYBER SHRED LD", {10,3,17,9,4,18,2,0},
      {H8W_BIT4,H8W_FOLD_SIN3,H8W_STAIR8,H8W_SINE,H8W_CHEB4,H8W_SINE,H8W_HARD,H8W_SINE},
      {H8M_PD2,H8M_FM,H8M_SYNC,0,H8M_PD3,0,0,0}, {1,2,1,3,1,4,2,1}, {0,0,5,11,0,7,14,0},
      {120,110,112,102,102,94,90,78}, {0,0,0,2,2,4,0,2}, {72,60,68,52,60,46,48,38},
      {108,80,100,72,88,60,56,44}, {26,20,24,18,22,16,18,14}, {110,0,80,0,56,0,0,0},
      14, 82, 16, 74, 1, 1, H8F_PEAK, 72, 38, 36,
      1, H8_FLT2_LP24, 96, 30, 32, 38, H8_FLT_SERIES, 127,
      {64, 64, 64, 64, 64, 64, 64, 64}, {-10,-16,-12,-18,-12,-18,-14,-18}, {14,16,0,0,12,0,0,0},
      { {0, 8, 2, 50, 36, 24, 28, H8G_DST_FM_DEPTH, 30}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 56, 7, H8L_DST_PITCH, 1, 38}, {H8L_TRI, 38, 18, H8L_DST_FLT1_CUT, 0, 24}, {0} },
      {0} },

    /* 66: SILK HORN LEAD — Expressive mellow analog-FM solo horn */
    { "SILK HORN LEAD", {14,2,3,11,17,1,0,5},
      {H8W_HORN_FR,H8W_SINE,H8W_SAX_WARM,H8W_SINE,H8W_SAWWRM,H8W_SINE,H8W_FLUTE,H8W_SINE},
      {H8M_PD2,0,H8M_PW,0,0,0,0,0}, {1,1,1,2,1,2,2,1}, {0,4,8,2,12,5,0,0},
      {122,106,114,98,104,92,86,76}, {10,14,12,16,14,18,8,12}, {82,74,78,68,74,64,58,52},
      {114,92,108,82,100,74,66,54}, {34,28,32,24,28,22,22,18}, {112,0,88,0,64,0,28,0},
      12, 66, 8, 70, 1, 3, H8F_LP12, 74, 20, 38,
      1, H8_FLT2_LP24, 82, 24, 14, 42, H8_FLT_SERIES, 127,
      {60, 64, 68, 64, 62, 64, 64, 64}, {-8,-16,-10,-18,-10,-16,-14,-18}, {8,0,8,0,0,0,0,0},
      { {0, 18, 4, 64, 54, 34, 32, H8G_DST_FLT2_CUT, 40}, {0, 10, 0, 48, 36, 26, 22, H8G_DST_FM_DEPTH, 36} },
      { {H8L_SIN, 52, 6, H8L_DST_PITCH, 1, 48}, {0}, {0} },
      {0} },

    /* 67: RAZOR POLY LEAD — Polyphonic detuned supersaw-FM anthem lead */
    { "RAZOR POLY LEAD", {14,15,2,19,1,0,3,5},
      {H8W_SUPERSW,H8W_SINE,H8W_OCTSAW,H8W_SINE,H8W_CHEB3,H8W_SINE,H8W_SAWFAT,H8W_SINE},
      {H8M_PW,0,H8M_PD2,0,H8M_PW,0,0,0}, {1,1,1,2,1,2,1,3}, {0,7,14,4,21,9,27,11},
      {118,104,114,98,106,94,102,86}, {0,2,0,4,2,4,0,4}, {80,70,78,64,74,60,70,56},
      {112,86,108,78,100,72,94,64}, {36,30,34,26,30,24,28,22}, {108,0,98,0,82,0,72,0},
      18, 72, 10, 76, 0, 0, H8F_LP24, 96, 22, 34,
      1, H8_FLT2_HP24, 24, 18, 12, 16, H8_FLT_PARALLEL, 28,
      {34, 64, 94, 64, 44, 64, 84, 64}, {-8,-16,-8,-16,-10,-16,-10,-16}, {10,0,10,0,8,0,0,0},
      { {0, 10, 2, 56, 44, 30, 26, H8G_DST_FLT1_CUT, 24}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_TRI, 32, 12, H8L_DST_PW_SYNC, 0, 24}, {H8L_SIN, 48, 5, H8L_DST_PITCH, 1, 44}, {0} },
      {0} },

    /* --- Group D: Glassy Keys & Organs (68..71) --- */
    /* 68: CRYSTAL CELESTA — Sparkling orchestral celesta/glockenspiel */
    { "CRYSTAL CELESTA", {7,15,8,23,2,5,1,0},
      {H8W_BELL_TINE,H8W_SINE,H8W_GLASS_PURE,H8W_SINE,H8W_CHIME,H8W_SINE,H8W_TYNE_CORE,H8W_SINE},
      {0,0,H8M_PD1,0,0,0,0,0}, {1,4,2,8,3,12,1,6}, {0,3,6,11,4,17,2,8},
      {122,104,110,94,96,86,98,78}, {0,0,0,0,0,0,0,0}, {84,54,74,38,60,28,70,32},
      {34,8,22,0,12,0,18,0}, {58,42,50,28,40,22,46,24}, {112,0,84,0,48,0,64,0},
      6, 68, 4, 66, 0, 1, H8F_BYPASS, 120, 8, 0,
      1, H8_FLT2_LP12, 112, 12, 4, 18, H8_FLT_SERIES, 127,
      {48, 64, 80, 64, 40, 64, 88, 64}, {-14,-24,-14,-28,-18,-30,-12,-26}, {0,0,0,0,0,0,0,0},
      { {0, 0, 0, 36, 12, 30, 20, H8G_DST_FM_DEPTH, 36}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 36, 6, H8L_DST_AMP, 0, 28}, {0}, {0} },
      {0} },

    /* 69: WURLI BARK 8-OP — Velocity-sensitive reed EP with warm mid bark & tremolo */
    { "WURLI BARK 8-OP", {2,19,0,7,14,3,1,5},
      {H8W_REED,H8W_SINE,H8W_TYNE_CORE,H8W_SINE,H8W_CHEB_ODD,H8W_SINE,H8W_PARAB,H8W_SINE},
      {H8M_PD1,0,0,0,H8M_PD2,0,0,0}, {1,1,1,5,2,1,3,7}, {0,2,4,0,6,2,0,4},
      {122,106,116,96,98,88,88,78}, {0,0,0,0,0,0,0,0}, {80,54,76,34,62,40,56,28},
      {48,14,42,0,22,0,18,0}, {46,36,42,24,34,26,32,20}, {110,0,96,0,54,0,40,0},
      8, 68, 6, 66, 0, 1, H8F_PEAK, 66, 32, 24,
      1, H8_FLT2_LP24, 98, 16, 18, 28, H8_FLT_SERIES, 127,
      {54, 64, 74, 64, 48, 64, 80, 64}, {-10,-20,-10,-24,-12,-22,-14,-22}, {0,10,0,0,8,0,0,0},
      { {0, 0, 2, 46, 18, 32, 28, H8G_DST_FM_DEPTH, 48}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 46, 18, H8L_DST_AMP, 0, 12}, {0}, {0} },
      {0} },

    /* 70: GOSPEL B3 PERC — Hammond drawbar organ + 2nd/3rd harmonic percussion click */
    { "GOSPEL B3 PERC", {0,6,19,1,2,3,14,5},
      {H8W_ORG_B3,H8W_SINE,H8W_ORG84,H8W_SINE,H8W_ORG822,H8W_SINE,H8W_ORGFULL,H8W_NOISE_VELV},
      {0,0,0,0,0,0,0,0}, {0,1,2,3,4,6,8,12}, {0,2,0,3,0,2,4,0},
      {120,112,102,94,88,76,72,62}, {0,0,0,0,0,0,0,0}, {60,50,48,26,44,24,38,10},
      {120,120,116,0,112,0,98,0}, {24,24,22,16,20,16,18,10}, {106,94,82,66,68,54,48,30},
      4, 44, 2, 64, 0, 0, H8F_LP12, 102, 16, 12,
      1, H8_FLT2_LP24, 96, 18, 22, 14, H8_FLT_SERIES, 127,
      {50, 64, 78, 64, 44, 64, 84, 64}, {-6,-10,-8,-14,-10,-16,-12,-18}, {0,0,0,0,0,0,0,0},
      { {0, 0, 0, 0, 0, 0, 0, H8G_DST_NONE, 0}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 68, 7, H8L_DST_PITCH, 0, 0}, {H8L_SIN, 68, 12, H8L_DST_AMP, 0, 0}, {0} },
      {0} },

    /* 71: HARPSICHORD 8 — Crisp baroque plucked string keyboard */
    { "HARPSICHORD 8", {2,10,19,3,7,1,0,5},
      {H8W_CLAV_RICH,H8W_SINE,H8W_PLS12,H8W_HALF,H8W_HARP_PLK,H8W_SINE,H8W_CRISP,H8W_NOISE_VELV},
      {H8M_PW,0,H8M_PD1,0,0,0,0,0}, {1,2,2,4,1,3,4,8}, {0,0,3,0,2,0,0,0},
      {122,106,112,96,104,88,78,66}, {0,0,0,0,0,0,0,0}, {84,50,76,36,78,40,26,16},
      {46,10,32,0,36,0,0,0}, {34,22,30,18,32,20,16,12}, {114,0,88,0,80,0,24,0},
      8, 74, 8, 48, 0, 1, H8F_COMB_POS, 96, 22, 30,
      1, H8_FLT2_HP24, 22, 18, 8, 16, H8_FLT_PARALLEL, 28,
      {44, 64, 84, 64, 54, 64, 74, 64}, {-10,-20,-12,-22,-12,-22,-16,-20}, {10,0,8,0,0,0,0,0},
      { {0, 0, 0, 40, 14, 28, 24, H8G_DST_FLT1_CUT, 28}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_TRI, 30, 8, H8L_DST_PW_SYNC, 0, 20}, {0}, {0} },
      {0} },

    /* --- Group E: Evolving Cinematic Pads (72..75) --- */
    /* 72: SOLARIS DRIFT — Slow-blooming stereo cinematic string & vocal pad */
    { "SOLARIS DRIFT", {0,1,14,12,20,25,31,5},
      {H8W_STR_ENSEM,H8W_SINE,H8W_VOX_ALTO,H8W_TRI,H8W_FLUTE,H8W_SINE,H8W_GLASS_PURE,H8W_SINE},
      {H8M_PW,0,H8M_PD3,0,H8M_PW,0,H8M_PD1,0}, {1,2,1,3,2,4,1,6}, {0,7,14,5,20,10,26,12},
      {120,102,114,96,108,92,100,84}, {16,20,18,22,18,24,14,20}, {96,90,94,86,90,82,86,78},
      {118,104,114,98,110,92,106,84}, {80,74,78,68,72,64,68,58}, {104,0,96,0,86,0,76,0},
      28, 64, 6, 80, 0, 3, H8F_LP12, 86, 18, 28,
      1, H8_FLT2_LP24, 88, 22, 10, 30, H8_FLT_PARALLEL, 64,
      {24, 64, 104, 64, 38, 64, 90, 64}, {-8,-14,-8,-16,-10,-16,-12,-18}, {0,8,0,6,0,0,0,0},
      { {16, 36, 12, 84, 76, 66, 26, H8G_DST_FLT2_CUT, 20}, {24, 34, 10, 80, 70, 60, 22, H8G_DST_PAN_WIDTH, 16} },
      { {H8L_SIN, 20, 22, H8L_DST_MORPH, 0, 52}, {H8L_TRI, 28, 16, H8L_DST_FLT1_CUT, 0, 44}, {H8L_SIN, 42, 5, H8L_DST_PITCH, 1, 56} },
      {0} },

    /* 73: ICE CATHEDRAL — Frozen crystalline choir + cathedral pipe organ pad */
    { "ICE CATHEDRAL", {12,0,1,20,25,31,15,5},
      {H8W_ORG_CHURCH,H8W_SINE,H8W_VOX_SOP,H8W_SINE,H8W_GLASS_PURE,H8W_TRI,H8W_VOW_I,H8W_NOISE_AIR},
      {0,0,H8M_PW,0,H8M_PD1,0,H8M_PW,0}, {1,2,1,4,2,6,1,1}, {0,5,11,3,17,8,23,0},
      {120,104,114,96,108,92,100,66}, {14,18,16,20,16,22,14,10}, {96,90,94,86,90,82,86,68},
      {118,104,114,96,108,88,104,34}, {78,72,76,66,70,62,68,48}, {106,0,96,0,84,0,72,0},
      20, 64, 6, 78, 0, 3, H8F_FORMANT_VOW, 62, 18, 22,
      1, H8_FLT2_LP24, 82, 16, 8, 20, H8_FLT_SERIES, 127,
      {30, 64, 98, 64, 40, 64, 88, 64}, {-8,-14,-10,-16,-12,-18,-10,-18}, {0,0,0,0,0,0,0,0},
      { {10, 32, 10, 82, 72, 62, 24, H8G_DST_FLT1_CUT, 16}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_RND_SMOOTH, 24, 22, H8L_DST_FLT2_CUT, 0, 48}, {H8L_SIN, 44, 5, H8L_DST_PITCH, 1, 52}, {0} },
      {0} },

    /* 74: VELVET HORIZON — Warm analog-style 8-op string & cello ensemble pad */
    { "VELVET HORIZON", {14,2,0,1,15,3,5,7},
      {H8W_SAWWRM,H8W_SINE,H8W_STR_CELLO,H8W_SINE,H8W_PARAB,H8W_TRI,H8W_STR_ENSEM,H8W_SINE},
      {H8M_PW,0,H8M_PD2,0,H8M_PW,0,0,0}, {1,1,1,2,1,2,1,3}, {0,6,12,3,18,7,24,10},
      {120,100,114,96,108,92,102,86}, {12,16,14,18,14,20,12,18}, {94,88,92,84,88,80,86,76},
      {118,104,114,98,110,92,106,84}, {72,66,70,62,66,58,64,54}, {106,0,98,0,86,0,76,0},
      24, 58, 6, 74, 0, 3, H8F_LP24, 84, 22, 26,
      1, H8_FLT2_LP24, 80, 26, 16, 32, H8_FLT_SERIES, 127,
      {32, 64, 96, 64, 44, 64, 84, 64}, {-8,-14,-8,-16,-10,-16,-8,-16}, {8,0,8,0,0,0,0,0},
      { {6, 28, 10, 82, 74, 60, 24, H8G_DST_FLT1_CUT, 22}, {0, 34, 8, 86, 70, 62, 20, H8G_DST_FLT2_CUT, 18} },
      { {H8L_TRI, 24, 16, H8L_DST_PW_SYNC, 0, 36}, {H8L_SIN, 42, 6, H8L_DST_PITCH, 1, 52}, {0} },
      {0} },

    /* 75: DARK ABYSS PAD — Deep ominous cinematic sub-drone & gong pad */
    { "DARK ABYSS PAD", {15,28,13,5,8,1,0,4},
      {H8W_GONG_DEEP,H8W_SUBOCT,H8W_VOX_BASS,H8W_SINE,H8W_ASYM_SIN2,H8W_SINE,H8W_NOISE_LP,H8W_SINE},
      {H8M_FM,0,H8M_PD3,0,H8M_PD2,0,0,0}, {0,1,1,2,1,3,1,2}, {0,9,17,4,23,11,0,0},
      {122,110,114,98,108,92,72,82}, {8,14,10,16,12,18,8,14}, {96,90,94,86,90,82,78,74},
      {118,104,114,94,108,86,44,72}, {78,72,76,66,70,60,54,52}, {110,0,94,0,80,0,28,0},
      32, 74, 14, 78, 0, 3, H8F_LP12, 68, 24, 32,
      1, H8_FLT2_LP24, 84, 26, 22, 34, H8_FLT_SERIES, 127,
      {34, 64, 94, 64, 46, 64, 64, 64}, {-6,-12,-8,-16,-10,-16,-12,-18}, {12,14,8,0,0,0,0,0},
      { {10, 36, 12, 86, 76, 66, 26, H8G_DST_FLT2_CUT, 22}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_TRI, 18, 24, H8L_DST_MORPH, 0, 40}, {H8L_SIN, 26, 20, H8L_DST_FLT1_CUT, 0, 36}, {0} },
      {0} },

    /* --- Group F: Rhythmic Step8 Arps, Sequences & Sci-Fi Matrix (76..79) --- */
    /* 76: STEP8 POLY ARP — Rhythmic 8-step LFO filter & FM arp synth */
    { "STEP8 POLY ARP", {2,10,3,17,14,1,0,5},
      {H8W_PLS25,H8W_SINE,H8W_CHEB_EVEN,H8W_SINE,H8W_TX5,H8W_SINE,H8W_SUBOCT,H8W_SINE},
      {H8M_PW,0,H8M_PD1,0,0,0,0,0}, {1,2,1,3,2,4,0,1}, {0,3,6,2,11,5,0,0},
      {120,108,112,96,98,88,96,80}, {0,0,0,0,0,0,0,0}, {78,56,72,44,62,38,70,36},
      {98,58,86,44,70,34,82,30}, {32,26,28,22,26,20,26,18}, {108,0,92,0,66,0,70,0},
      12, 74, 10, 68, 0, 1, H8F_LP12, 76, 32, 34,
      1, H8_FLT2_LP24, 84, 28, 14, 30, H8_FLT_SERIES, 127,
      {42, 64, 86, 64, 52, 64, 74, 64}, {-10,-18,-10,-20,-12,-20,-8,-18}, {8,0,8,0,0,0,0,0},
      { {0, 0, 0, 48, 36, 24, 24, H8G_DST_FM_DEPTH, 26}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_EXP_DEC, 64, 18, H8L_DST_FM_DEPTH, 1, 0}, {H8L_SIN, 36, 6, H8L_DST_PITCH, 0, 20}, {H8L_STEP8, 74, 44, H8L_DST_FLT1_CUT, 1, 0} },
      {52, -20, 36, -12, 60, 18, -28, 42} },

    /* 77: STEP8 BASS GATE — Driving 8-step gated FM bassline */
    { "STEP8 BASS GATE", {4,3,11,2,18,10,5,0},
      {H8W_SAWFAT,H8W_SINE,H8W_SUBOCT,H8W_CHEB3,H8W_PLS25,H8W_SINE,H8W_TRI,H8W_SINE},
      {H8M_PD2,H8M_FM,0,0,H8M_PW,0,0,0}, {0,1,1,2,1,3,2,4}, {0,0,2,0,4,0,6,0},
      {122,110,114,98,100,88,84,74}, {0,0,0,0,0,0,0,0}, {66,42,58,30,48,26,30,20},
      {106,42,82,22,56,16,24,12}, {22,18,20,16,18,14,14,12}, {116,0,84,0,48,0,0,0},
      10, 78, 16, 74, 1, 2, H8F_LP12, 64, 34, 48,
      1, H8_FLT2_LP24, 68, 36, 24, 44, H8_FLT_SERIES, 127,
      {64, 64, 64, 64, 54, 64, 74, 64}, {-6,-14,-8,-18,-10,-16,-14,-18}, {12,12,0,0,8,0,0,0},
      { {0, 0, 2, 46, 32, 22, 34, H8G_DST_FM_DEPTH, 28}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SQR, 58, 20, H8L_DST_PW_SYNC, 1, 0}, {0}, {H8L_STEP8, 78, 46, H8L_DST_FLT2_CUT, 1, 0} },
      {58, -32, 44, -18, 52, -26, 36, 14} },

    /* 78: STEP8 CHIME SEQ — Sparkling rhythmic mallet/bell 8-step sequence */
    { "STEP8 CHIME SEQ", {7,15,8,23,2,1,0,5},
      {H8W_VIBES,H8W_SINE,H8W_BELL17,H8W_SINE,H8W_TX7,H8W_SINE,H8W_GLASS_PURE,H8W_SINE},
      {0,0,H8M_PD1,0,0,0,0,0}, {1,3,2,7,4,1,5,2}, {0,4,9,2,14,6,19,5},
      {122,106,108,96,94,88,92,80}, {0,0,0,0,0,0,0,0}, {90,66,80,50,68,42,74,40},
      {68,28,48,14,34,10,40,12}, {62,48,54,36,44,30,50,28}, {114,0,86,0,58,0,66,0},
      8, 70, 6, 68, 0, 2, H8F_LP12, 104, 18, 24,
      1, H8_FLT2_LP24, 96, 22, 8, 24, H8_FLT_SERIES, 127,
      {36, 64, 92, 64, 46, 64, 82, 64}, {-12,-20,-12,-24,-14,-24,-14,-22}, {0,0,0,0,0,0,0,0},
      { {0, 0, 2, 56, 24, 42, 22, H8G_DST_PAN_WIDTH, 16}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 42, 14, H8L_DST_AMP, 1, 0}, {0}, {H8L_STEP8, 72, 42, H8L_DST_MORPH, 1, 0} },
      {44, -22, 56, -14, 38, -28, 60, 12} },

    /* 79: QUANTUM MATRIX — Polyrhythmic S&H + Step8 sci-fi FM texture */
    { "QUANTUM MATRIX", {15,28,8,23,13,5,2,4},
      {H8W_METCL,H8W_RESNT,H8W_SINFOLD,H8W_PLS12,H8W_CHEB5,H8W_SINE,H8W_GONG,H8W_NOISE_VELV},
      {H8M_FM,H8M_PW,H8M_PD3,H8M_FM,H8M_SYNC,0,0,0}, {1,3,5,7,11,13,2,1}, {0,23,41,67,13,37,19,0},
      {120,110,112,102,104,96,94,82}, {0,4,2,6,4,8,2,0}, {86,74,80,66,72,58,64,42},
      {94,76,84,64,70,54,56,28}, {60,50,54,42,48,38,40,30}, {112,82,0,68,0,54,0,0},
      36, 86, 22, 76, 0, 2, H8F_NOTCH, 66, 44, 42,
      1, H8_FLT2_BP24, 82, 30, 18, 36, H8_FLT_PARALLEL, 58,
      {24, 104, 40, 88, 30, 98, 50, 78}, {-8,-14,-10,-16,-10,-16,-12,-18}, {14,16,12,0,12,0,0,0},
      { {6, 24, 8, 76, 66, 52, 24, H8G_DST_FM_DEPTH, 22}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SH, 56, 24, H8L_DST_PITCH, 0, 16}, {H8L_SAW, 44, 26, H8L_DST_PW_SYNC, 0, 12}, {H8L_STEP8, 76, 46, H8L_DST_FLT1_CUT, 1, 0} },
      {54, -42, 38, -26, 62, -16, 46, -52} },

    /* =====================================================================
     * 8 Non-Western / Traditional World Instruments (80..87, 25% of batch)
     * ===================================================================== */
    /* 80: SHAKUHACHI WIND — Japanese bamboo flute w/ breath chiff & attack pitch bend */
    { "SHAKUHACHI WIND", {4,3,10,18,2,11,5,0},
      {H8W_FLUTE,H8W_SINE,H8W_VOW_U,H8W_SINE,H8W_HOLLOW,H8W_SINE,H8W_NOISE_BP,H8W_NOISE_LP},
      {0,0,H8M_PW,0,0,0,0,0}, {1,2,1,3,2,1,1,1}, {0,2,5,0,3,0,0,0},
      {122,104,100,92,84,84,78,66}, {10,14,12,18,14,20,0,2}, {84,76,78,68,72,64,22,28},
      {114,96,104,76,92,68,26,34}, {36,28,32,24,28,22,18,20}, {114,0,62,0,34,0,38,24},
      6, 58, 4, 64, 1, 3, H8F_BP12, 68, 22, 24,
      1, H8_FLT2_LP24, 92, 16, 8, 28, H8_FLT_PARALLEL, 62,
      {60, 64, 68, 64, 58, 64, 54, 74}, {-10,-18,-12,-20,-12,-18,-14,-16}, {0,8,0,0,0,0,0,0},
      { {0, 0, 0, 26, 0, 14, -14, H8G_DST_PITCH, 36}, {2, 16, 6, 54, 42, 32, 24, H8G_DST_FLT2_CUT, 32} },
      { {H8L_SIN, 48, 7, H8L_DST_PITCH, 1, 52}, {H8L_RND_SMOOTH, 24, 10, H8L_DST_AMP, 0, 32}, {0} },
      {0} },

    /* 81: KORA HARP 8-OP — West African 21-string calabash bridge harp */
    { "KORA HARP 8-OP", {19,7,11,2,8,1,0,5},
      {H8W_HARP_PLK,H8W_SINE,H8W_BENT,H8W_TRI,H8W_PARAB,H8W_SINE,H8W_NOISE_BP,H8W_NOISE_VELV},
      {0,H8M_PD1,H8M_PD3,0,0,0,0,0}, {1,2,1,4,2,3,1,1}, {0,3,6,9,2,5,0,0},
      {122,108,114,98,104,92,82,74}, {0,0,0,0,0,0,0,0}, {86,52,80,36,70,32,16,10},
      {38,8,28,0,18,0,0,0}, {52,32,46,22,38,20,16,12}, {114,0,88,0,58,0,26,18},
      6, 68, 6, 66, 0, 2, H8F_COMB_POS, 78, 28, 36,
      1, H8_FLT2_LP24, 98, 18, 8, 30, H8_FLT_SERIES, 127,
      {38, 64, 90, 64, 48, 64, 78, 64}, {-12,-22,-12,-24,-14,-24,-18,-22}, {0,10,0,0,0,0,0,0},
      { {0, 0, 2, 44, 18, 34, 30, H8G_DST_FLT2_CUT, 28}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 32, 6, H8L_DST_AMP, 0, 32}, {0}, {0} },
      {0} },

    /* 82: BALAFON GOURD — West African wooden bar xylophone w/ calabash resonator */
    { "BALAFON GOURD", {2,7,3,6,19,1,0,5},
      {H8W_MARIMBA_W,H8W_SINE,H8W_PARAB,H8W_HALF,H8W_HOLLOW,H8W_SINE,H8W_NOISE_BP,H8W_NOISE_VELV},
      {0,0,H8M_PD1,0,0,0,0,0}, {1,4,1,9,2,7,1,3}, {0,0,3,14,0,19,0,0},
      {122,106,112,94,96,86,78,70}, {0,0,0,0,0,0,0,0}, {84,40,74,26,62,22,16,10},
      {44,12,30,0,18,0,0,0}, {48,26,42,18,34,16,16,12}, {116,0,88,0,52,0,24,14},
      4, 68, 6, 64, 0, 1, H8F_PEAK, 68, 32, 30,
      1, H8_FLT2_BP24, 74, 22, 10, 26, H8_FLT_PARALLEL, 28,
      {46, 64, 82, 64, 52, 64, 74, 64}, {-10,-22,-12,-24,-14,-24,-18,-22}, {0,0,0,0,0,0,0,0},
      { {0, 0, 0, 36, 12, 26, 26, H8G_DST_FLT1_CUT, 30}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 38, 8, H8L_DST_AMP, 0, 24}, {0}, {0} },
      {0} },

    /* 83: SITAR JAWARI 8 — Indian plucked lute w/ buzzing jawari bridge & drone shimmer */
    { "SITAR JAWARI 8", {11,7,19,2,8,1,0,5},
      {H8W_SYNCPK,H8W_CHEB_ODD,H8W_BENT,H8W_SINE,H8W_HARP_PLK,H8W_RESPK,H8W_GLASS_PURE,H8W_NOISE_VELV},
      {H8M_PD3,H8M_FM,H8M_PD1,0,0,0,0,0}, {1,2,1,5,2,7,3,1}, {0,4,7,13,2,9,17,0},
      {122,110,114,98,104,92,88,70}, {0,0,0,0,0,2,4,0}, {92,66,86,52,78,60,68,14},
      {62,24,48,14,34,22,18,0}, {56,40,50,30,44,38,36,14}, {114,0,86,0,62,0,46,16},
      10, 78, 12, 74, 0, 1, H8F_PEAK, 88, 28, 36,
      1, H8_FLT2_LP24, 102, 22, 14, 34, H8_FLT_SERIES, 127,
      {42, 64, 86, 64, 52, 64, 78, 64}, {-10,-20,-10,-22,-12,-20,-14,-20}, {14,16,0,0,0,0,0,0},
      { {0, 0, 0, 28, 0, 16, -10, H8G_DST_PITCH, 28}, {0, 0, 2, 48, 22, 36, 26, H8G_DST_FLT1_CUT, 24} },
      { {H8L_SIN, 42, 10, H8L_DST_FLT1_CUT, 0, 28}, {0}, {0} },
      {0} },

    /* 84: TANPURA DRONE — Indian harmonic drone w/ slow jawari overtone bloom */
    { "TANPURA DRONE", {12,1,0,14,19,20,5,2},
      {H8W_ASYM_SIN2,H8W_SINE,H8W_VOW_A,H8W_SINE,H8W_FORM_N,H8W_SINE,H8W_TYNE_CORE,H8W_SINE},
      {H8M_PD1,0,H8M_PW,0,H8M_PD3,0,0,0}, {1,2,1,3,2,4,0,5}, {0,3,7,2,11,5,2,8},
      {120,104,112,96,104,90,106,84}, {10,14,12,16,14,18,8,16}, {96,90,94,86,90,82,92,78},
      {118,104,114,96,108,88,112,82}, {78,72,76,66,70,62,74,58}, {108,0,94,0,82,0,88,0},
      26, 68, 8, 76, 0, 3, H8F_FORMANT_VOW, 58, 38, 30,
      1, H8_FLT2_LP12, 92, 20, 10, 24, H8_FLT_SERIES, 127,
      {36, 64, 92, 64, 46, 64, 82, 64}, {-6,-12,-8,-16,-10,-16,-8,-16}, {8,10,0,0,0,0,0,0},
      { {4, 28, 12, 84, 76, 66, 26, H8G_DST_FLT1_CUT, 16}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 18, 28, H8L_DST_MORPH, 0, 36}, {H8L_TRI, 24, 20, H8L_DST_FLT1_CUT, 0, 28}, {0} },
      {0} },

    /* 85: OUD LUTE 8-OP — Middle Eastern fretless wood lute w/ risha plectrum snap */
    { "OUD LUTE 8-OP", {19,2,11,7,3,1,0,5},
      {H8W_HARP_PLK,H8W_SINE,H8W_STR_CELLO,H8W_TRI,H8W_PARAB,H8W_SINE,H8W_NOISE_VELV,H8W_NOISE_BP},
      {0,H8M_PD1,0,0,H8M_PD2,0,0,0}, {1,2,1,3,2,4,1,2}, {0,4,8,2,6,3,0,0},
      {122,106,114,96,102,90,78,68}, {0,0,0,0,0,0,0,0}, {84,50,76,36,68,32,14,10},
      {36,10,26,0,18,0,0,0}, {48,30,42,22,36,20,14,12}, {116,0,88,0,58,0,22,14},
      6, 68, 6, 66, 0, 2, H8F_LP12, 82, 24, 38,
      1, H8_FLT2_LP24, 86, 20, 10, 34, H8_FLT_SERIES, 127,
      {46, 64, 82, 64, 54, 64, 72, 64}, {-10,-20,-12,-22,-14,-22,-18,-20}, {0,8,0,0,0,0,0,0},
      { {0, 0, 0, 42, 16, 30, 30, H8G_DST_FLT2_CUT, 32}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 36, 5, H8L_DST_PITCH, 1, 36}, {0}, {0} },
      {0} },

    /* 86: BALI GAMELAN 8 — Indonesian bronze metallophone w/ ombak paired detuning */
    { "BALI GAMELAN 8", {7,8,15,23,5,2,1,0},
      {H8W_GAMELAN,H8W_SINE,H8W_GONG_DEEP,H8W_SINE,H8W_BELL_TINE,H8W_SINE,H8W_CHIME,H8W_SINE},
      {0,H8M_PD1,0,0,0,H8M_FM,0,0}, {1,2,1,5,3,9,2,4}, {0,9,18,7,25,13,11,5},
      {122,108,116,98,104,92,96,82}, {0,0,0,0,0,0,0,0}, {88,62,84,48,68,36,72,38},
      {34,12,28,6,14,0,18,0}, {56,40,52,30,42,24,44,26}, {114,0,96,0,58,0,66,0},
      10, 74, 6, 68, 0, 2, H8F_PEAK, 82, 28, 28,
      1, H8_FLT2_LP24, 104, 18, 10, 24, H8_FLT_SERIES, 127,
      {38, 64, 90, 64, 46, 64, 82, 64}, {-10,-22,-10,-24,-14,-24,-14,-22}, {0,8,0,0,0,0,0,0},
      { {0, 0, 2, 46, 20, 36, 26, H8G_DST_FLT2_CUT, 28}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 34, 8, H8L_DST_AMP, 0, 20}, {0}, {0} },
      {0} },

    /* 87: ZAMPONA PANPIPE — Andean bamboo panpipe ensemble w/ breathy chiflado attack */
    { "ZAMPONA PANPIPE", {4,3,10,18,2,11,5,0},
      {H8W_FLUTE,H8W_SINE,H8W_HOLLOW,H8W_SINE,H8W_VOW_O,H8W_SINE,H8W_NOISE_AIR,H8W_NOISE_BP},
      {0,0,H8M_PW,0,0,0,0,0}, {1,2,2,4,1,3,1,1}, {0,4,9,2,6,3,0,0},
      {122,104,104,92,94,86,78,72}, {5,10,8,12,8,14,0,0}, {84,74,78,66,76,62,24,16},
      {114,94,100,72,96,68,26,14}, {36,28,30,22,28,22,18,14}, {112,0,72,0,54,0,36,24},
      8, 60, 4, 64, 1, 3, H8F_LP12, 86, 18, 24,
      1, H8_FLT2_BP24, 76, 18, 6, 22, H8_FLT_PARALLEL, 28,
      {48, 64, 80, 64, 56, 64, 42, 86}, {-10,-18,-12,-20,-12,-18,-14,-16}, {0,0,0,0,0,0,0,0},
      { {0, 4, 2, 40, 28, 22, 22, H8G_DST_FLT2_CUT, 30}, {0, 0, 0, 0, 0, 0, 0, 0, 0} },
      { {H8L_SIN, 50, 6, H8L_DST_PITCH, 1, 44}, {H8L_RND_SMOOTH, 22, 12, H8L_DST_AMP, 0, 28}, {0} },
      {0} },

    /* =====================================================================
     * 88..90 (+3): Cross-Engine Cosmic Horror / Eldritch Monster Presets
     * ===================================================================== */
    /* 88: COSMIC:CTHULHU FM — abyssal 0.5x sub mass + irrational 1:1.414/2.73 FM + glacial formant swell */
    { "COSMIC:CTHULHU FM", {15,10,5,13,18,27,1,0},
      {H8W_GONG_DEEP,H8W_SINE,H8W_VOW_O,H8W_ASYM_SIN1,H8W_VOX_BASS,H8W_FOLD_SIN2,H8W_SUBOCT,H8W_NOISE_LP},
      {0,H8M_FM,H8M_PD3,H8M_FM,0,H8M_PM,0,0}, {0,1,0,2,1,1,0,1}, {0,41,7,73,3,27,0,0},
      {122,102,114,96,108,92,102,72}, {38,44,48,54,42,50,36,46}, {108,96,104,92,102,88,100,82},
      {120,108,116,104,114,98,114,88}, {86,78,84,74,82,70,84,68}, {116,0,84,0,66,0,88,0},
      34, 78, 16, 70, 0, 3, H8F_FORMANT_VOW, 52, 46, 36,
      1, H8_FLT2_LP24, 68, 34, 24, 32, H8_FLT_SERIES, 127,
      {34, 64, 94, 64, 42, 64, 86, 64}, {-6,-14,-8,-18,-10,-18,-4,-16}, {16,12,8,0,10,0,0,0},
      { {8, 48, 20, 96, 84, 76, 34, H8G_DST_FLT2_CUT, 20}, {0, 36, 16, 88, 70, 68, 28, H8G_DST_FM_DEPTH, 16} },
      { {H8L_RND_SMOOTH, 14, 32, H8L_DST_MORPH, 0, 48}, {H8L_SIN, 20, 26, H8L_DST_FLT1_CUT, 0, 40}, {0} },
      {0} },

    /* 89: COSMIC:AZATHOTH — blind idiot chaos: irrational 1.732/3.14 ratios + comb/BP duality */
    { "COSMIC:AZATHOTH", {13,5,21,28,15,10,4,2},
      {H8W_KFOLD,H8W_KHYPR,H8W_GONG,H8W_METCL,H8W_CHEB_ODD,H8W_BELLRG,H8W_SUBOCT,H8W_NOISE_BP},
      {H8M_FM,H8M_FM,H8M_PD2,H8M_FM,0,H8M_SYNC,0,0}, {0,1,1,3,0,2,0,1}, {0,73,41,14,11,62,0,0},
      {120,106,110,98,104,94,106,78}, {32,40,44,48,38,44,30,36}, {106,96,100,90,98,88,96,80},
      {118,108,112,102,110,96,112,84}, {84,78,80,72,78,68,82,66}, {112,0,76,0,64,0,92,0},
      42, 86, 22, 74, 0, 3, H8F_COMB_NEG, 64, 52, 32,
      1, H8_FLT2_BP24, 72, 38, 28, 30, H8_FLT_PARALLEL, 62,
      {28, 64,100, 64, 38, 64, 90, 64}, {-6,-16,-8,-20,-10,-18,-4,-16}, {20,16,12,0,14,0,0,0},
      { {6, 42, 18, 92, 80, 74, 36, H8G_DST_FM_DEPTH, 22}, {10, 52, 20, 96, 82, 78, 32, H8G_DST_FLT1_CUT, 18} },
      { {H8L_RND_SMOOTH, 18, 38, H8L_DST_MORPH, 0, 44}, {H8L_RND_SMOOTH, 24, 28, H8L_DST_FLT2_CUT, 0, 36}, {0} },
      {0} },

    /* 90: COSMIC:YOG-SOTHOTH — impossible shifting gate: formant + metallic bell partials + glacial morph */
    { "COSMIC:YOG-SOTHOTH", {27,15,12,18,5,10,1,0},
      {H8W_VOX_BASS,H8W_BELL_TINE,H8W_FORM_N,H8W_CHEB_EVEN,H8W_VOW_E,H8W_GLASS_PURE,H8W_SUBOCT,H8W_NOISE_AIR},
      {H8M_PD1,H8M_FM,H8M_PW,H8M_FM,0,H8M_PM,0,0}, {0,1,1,2,0,2,0,1}, {0,41,19,73,6,41,0,0},
      {122,100,112,92,108,88,104,70}, {44,50,52,58,48,54,40,48}, {110,98,106,94,104,90,102,84},
      {120,106,114,102,116,96,114,86}, {90,82,86,76,84,72,86,70}, {114,0,82,0,72,0,84,0},
      48, 76, 14, 72, 0, 3, H8F_MORPH_LP_HP, 60, 42, 34,
      1, H8_FLT2_LP12, 78, 30, 18, 28, H8_FLT_SERIES, 127,
      {32, 64, 96, 64, 40, 64, 88, 64}, {-6,-14,-8,-18,-8,-18,-4,-16}, {12,10,8,0,10,0,0,0},
      { {10, 54, 22, 98, 86, 80, 38, H8G_DST_FOLD_MORPH, 20}, {4, 44, 18, 92, 78, 72, 30, H8G_DST_FLT1_CUT, 18} },
      { {H8L_SIN, 12, 36, H8L_DST_MORPH, 0, 52}, {H8L_RND_SMOOTH, 16, 28, H8L_DST_FLT1_CUT, 0, 44}, {0} },
      {0} },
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
    dsp_hiir_2x_t hiir_r;
    dsp_hiir_2x_t hiir_hi_l;
    dsp_hiir_2x_t hiir_hi_r;
    fm_adaa2_t    fb_adaa[H8_NOP];
    fm_adaa2_t    flt2_adaa_l, flt2_adaa_r;
    fm_adaa2_t    out_adaa_l, out_adaa_r;
    float         y1_f[H8_NOP], y2_f[H8_NOP];
    float         g_f[H8_NOP];
    float         sync_prev[H8_NOP];
    float         n_lp[H8_NOP];
    int32_t       grp_env[H8_GRP_ENV_N];
    uint16_t      grp_tmr[H8_GRP_ENV_N];
    uint8_t       grp_st[H8_GRP_ENV_N];
    float         grp_g[H8_GRP_ENV_N];
    float         lfo_ph[H8_LFO_N];
    float         lfo_fade[H8_LFO_N];
    float         lfo_sh[H8_LFO_N];
    float         lfo_prev[H8_LFO_N];
    float         lfo_val[H8_LFO_N];
    uint32_t      lfo_rnd[H8_LFO_N];
    float         svf1_ic1_l, svf1_ic2_l, svf1_ic1_r, svf1_ic2_r;
    float         svf2_ic1_l, svf2_ic2_l, svf2_ic1_r, svf2_ic2_r;
    float         flt2_s_l[4], flt2_s_r[4];
    float         dc_x_l, dc_y_l, dc_x_r, dc_y_r;
    float         comb_l[H8_COMB_LEN], comb_r[H8_COMB_LEN];
    float         f1_cut_prev, f2_cut_prev;
    uint16_t      fade_pos, fade_len;
    uint8_t       comb_w;
    uint8_t       flt_slew_init;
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
    float    gain_f;
    uint8_t  carriers;
    uint8_t  flt_mode, flt_cut, flt_res, flt_env;
    uint8_t  ok;
    int16_t  e_cache[8];
    uint32_t v2_sig;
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

static uint32_t h8_cfg_v2_sig(const ul_h8_trk_t *c)
{
    uint32_t h = ((uint32_t)c->flt_mode << 0) ^ ((uint32_t)c->flt_cut << 5) ^
                 ((uint32_t)c->flt_res << 12) ^ ((uint32_t)c->flt_env << 19) ^
                 ((uint32_t)c->flt2_mode << 24) ^ ((uint32_t)c->flt_route << 28) ^
                 ((uint32_t)c->v2_flags << 30) ^ ((uint32_t)c->active_custom << 31);
    uint32_t k;
    for (k = 0u; k < H8_NOP; k++) {
        h = h * 16777619u ^ (((uint32_t)c->op[k].wave | ((uint32_t)c->op[k].level << 8) |
                              ((uint32_t)c->op[k].fb_amt << 16)) ^ ((uint32_t)(uint8_t)c->op[k].kbd_scale << 24));
    }
    return h;
}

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
        c->op[i].wave      = hp->op_wave[i];
        c->op[i].mode      = hp->op_mode[i];
        c->op[i].coarse    = hp->op_coarse[i];
        c->op[i].fine      = hp->op_fine[i];
        c->op[i].level     = hp->op_lvl[i];
        c->op[i].env_lvl   = hp->op_lvl[i];
        c->op[i].adsr[0]   = hp->op_atk[i];
        c->op[i].adsr[1]   = hp->op_dec[i];
        c->op[i].adsr[2]   = hp->op_sus[i];
        c->op[i].adsr[3]   = hp->op_rel[i];
        c->op[i].vel_sens  = 24u;
        c->op[i].dec_shape = hp->dec_shape;
        c->op[i].kbd_scale = hp->has_v2 ? hp->op_kbd[i] : 0;
        c->op[i].fb_amt    = hp->has_v2 ? hp->op_fb[i] : 0u;
        c->op[i].pan       = hp->has_v2 ? hp->op_pan[i] : 64u;
        c->direct_out[i]   = hp->direct_out[i];
    }
    c->flt_mode = hp->flt_mode;
    c->flt_cut  = hp->flt_cut;
    c->flt_res  = hp->flt_res;
    c->flt_env  = hp->flt_env;
    if (hp->has_v2) {
        c->v2_flags   = 1u;
        c->flt2_mode  = hp->flt2_mode;
        c->flt2_cut   = hp->flt2_cut;
        c->flt2_res   = hp->flt2_res;
        c->flt2_drive = hp->flt2_drive;
        c->flt2_env   = hp->flt2_env;
        c->flt_route  = hp->flt_route;
        c->flt_mix    = hp->flt_mix;
        c->grp_env[0] = hp->grp_env[0];
        c->grp_env[1] = hp->grp_env[1];
        for (i = 0u; i < H8_LFO_N; i++)
            c->lfo[i] = hp->lfo[i];
        for (i = 0u; i < H8_LFO_STEPS; i++)
            c->lfo3_step[i] = hp->lfo3_step[i];
    }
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
        {
            float rms_f = (float)rms_q8 * (1.0f / 256.0f);
            float tgt_f = (ncar <= 1u) ? 0.64f : (ncar == 2u ? 0.58f : 0.55f);
            f->gain_f = fm_clampf(tgt_f / rms_f, 0.30f, 1.85f);
        }
    }
    for (k = 0; k < 8u; k++) f->e_cache[k] = e[k];
    f->v2_sig = h8_cfg_v2_sig(c);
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
    if (!dirty && h8_eff[tr].v2_sig != h8_cfg_v2_sig(&ul_h8_cfg[tr]))
        dirty = 1;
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

/* Shared DAHDSR state machine for all 13 per-voice envelopes (8 Operators + 5 Group Envs) */
static inline int32_t h8_dahdsr_step(int32_t *e, uint8_t *st, uint16_t *tmr,
                                     const uint8_t *adsr, uint8_t dly, uint8_t hld,
                                     uint8_t lp, uint8_t qnt, uint8_t dsh, int gate)
{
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
#if defined(__GNUC__) || defined(__clang__)
        __attribute__((fallthrough));
#endif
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

static inline int32_t h8_env_tick(int32_t *e, uint8_t *st, uint16_t *tmr,
                                    const uint8_t *adsr, const h8_op_t *op, int gate)
{
    return h8_dahdsr_step(e, st, tmr, adsr, op->delay, op->hold,
                          op->env_loop, op->env_quant, op->dec_shape, gate);
}

static void h8_note_on(track_t *t, voice_t *v)
{
    h8_voice_t *x = h8_voice(t, v);
    uint32_t tr = (uint32_t)(t - trk), k;
    if (!x) return;
    if (tr < NPART) h8_block(t);
    int was_live = (x->live && (v->env || v->env_out));
    if (!was_live) {
        memset(x, 0, sizeof *x);
        x->rnd = 0x5F3759DFu * ((uint32_t)v->note + 1u + (v->age & 255u));
#if !defined(__PI32V2__)
        x->fade_pos = 0u;
        x->fade_len = 64u;
        dsp_hiir_2x_init(&x->hiir);
        dsp_hiir_2x_init(&x->hiir_r);
        dsp_hiir_2x_init(&x->hiir_hi_l);
        dsp_hiir_2x_init(&x->hiir_hi_r);
        for (k = 0u; k < H8_NOP; k++)
            fm_adaa2_init(&x->fb_adaa[k]);
        fm_adaa2_init(&x->flt2_adaa_l);
        fm_adaa2_init(&x->flt2_adaa_r);
        fm_adaa2_init(&x->out_adaa_l);
        fm_adaa2_init(&x->out_adaa_r);
        for (k = 0u; k < H8_LFO_N; k++) {
            x->lfo_rnd[k] = 0x9E3779B9u ^ ((uint32_t)v->note * 1664525u + (v->age + k + 1u) * 2246822519u);
            x->lfo_prev[k] = ((float)(int32_t)(x->lfo_rnd[k] >> 16) - 32768.0f) * (1.0f / 32768.0f);
            x->lfo_rnd[k] = x->lfo_rnd[k] * 1664525u + 1013904223u;
            x->lfo_sh[k] = ((float)(int32_t)(x->lfo_rnd[k] >> 16) - 32768.0f) * (1.0f / 32768.0f);
        }
#endif
    }
    x->live = 1u;
    x->note_key = v->note;
    x->svf_ic1 = 0.0f;
    x->svf_ic2 = 0.0f;
    {
        uint32_t vi = (uint32_t)(v - t->v) % H8_POLY;
        for (k = 0u; k < H8_NOP; k++) {
            uint8_t dly = (tr < NPART) ? ul_h8_cfg[tr].op[k].delay : 0u;
            x->env_tmr[k] = 0u;
            if (!was_live && vi > 0u)
                x->ph[k] = (vi * 0x24924925u) + (k * 0x1B873593u) + (v->age * 0x9E3779B9u);
            if (dly > 0u) {
                x->env[k] = 0;
                x->st[k] = 4u;
            } else {
                x->st[k] = 1u;
            }
        }
    }
#if !defined(__PI32V2__)
    if (tr < NTRK) {
        const ul_h8_trk_t *cfg = &ul_h8_cfg[tr];
        for (k = 0u; k < H8_GRP_ENV_N; k++) {
            x->grp_tmr[k] = 0u;
            if (cfg->grp_env[k].delay > 0u) {
                x->grp_env[k] = 0;
                x->grp_st[k] = 4u;
            } else {
                x->grp_st[k] = 1u;
            }
        }
        for (k = 0u; k < H8_LFO_N; k++) {
            if (cfg->lfo[k].phase_mode == 1u || !was_live) {
                if (cfg->lfo[k].phase_mode == 1u) {
                    x->lfo_ph[k] = 0.0f;
                } else {
                    float seed = (float)((v->age * 37u + k * 71u + v->note * 13u) & 255u) * (1.0f / 256.0f);
                    x->lfo_ph[k] = seed;
                }
            }
            x->lfo_fade[k] = (cfg->lfo[k].fade_in == 0u) ? 1.0f : 0.0f;
        }
    }
#endif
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

#define H8_EXT_WT_N (H8W_N - 14u)
static int16_t h8_ext_wt[H8_EXT_WT_N][256] __attribute__((section(".pool")));
static uint8_t h8_ext_wt_ready = 0u;

static float h8_sum_harmonics(float rad, const float *amp, const float *ratio, int cnt)
{
    float acc = 0.0f;
    int i;
    for (i = 0; i < cnt; i++)
        acc += amp[i] * fm_sinf(ratio[i] * rad);
    return acc;
}

static void h8_build_ext_tables(void)
{
    uint32_t wi, n;
    for (wi = 0u; wi < H8_EXT_WT_N; wi++) {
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
            case H8W_HYPR:   v = 0.42f * s1 + 0.30f * fm_sinf(2.0f * rad) + 0.26f * fm_sinf(3.0f * rad) + 0.22f * fm_sinf(5.0f * rad) + 0.16f * fm_sinf(8.0f * rad); break;
            /* HYPER8 v2 Clean-Room Band-Limited Waveforms (64..95) */
            case H8W_ORG_B3: {
                static const float a[6] = {0.50f, 0.45f, 0.40f, 0.12f, 0.08f, 0.26f};
                static const float r[6] = {1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f};
                v = h8_sum_harmonics(rad, a, r, 6);
                break;
            }
            case H8W_ORG_CHURCH: {
                static const float a[6] = {0.55f, 0.40f, 0.28f, 0.24f, 0.16f, 0.12f};
                static const float r[6] = {1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f};
                v = h8_sum_harmonics(rad, a, r, 6);
                break;
            }
            case H8W_STR_ENSEM: {
                float a = 0.0f;
                for (int h = 1; h <= 12; h++) {
                    float roll = 1.0f / (float)h;
                    a += roll * fm_sinf((float)h * rad + 0.15f * (float)(h & 3));
                }
                v = a * 0.55f;
                break;
            }
            case H8W_STR_CELLO: {
                float a = 0.0f;
                for (int h = 1; h <= 10; h++) {
                    float w_c = (h == 1 ? 0.65f : (h == 2 ? 0.52f : (h == 3 ? 0.38f : 0.70f / (float)(h * h))));
                    a += w_c * fm_sinf((float)h * rad);
                }
                v = a * 0.60f;
                break;
            }
            case H8W_HARP_PLK: {
                float a = 0.0f;
                for (int h = 1; h <= 10; h++)
                    a += fm_sinf((float)h * rad) / ((float)h * fm_sqrtf((float)h));
                v = a * 0.72f;
                break;
            }
            case H8W_CLAV_RICH: {
                float a = 0.0f;
                for (int h = 1; h <= 12; h++) {
                    float w_k = (h % 3 == 0) ? 0.25f : 1.0f;
                    a += w_k * fm_sinf((float)h * rad) / (0.6f + 0.4f * (float)h);
                }
                v = a * 0.42f;
                break;
            }
            case H8W_CLARINET: {
                static const float a[6] = {0.65f, 0.42f, 0.28f, 0.18f, 0.11f, 0.06f};
                static const float r[6] = {1.0f, 3.0f, 5.0f, 7.0f, 9.0f, 11.0f};
                v = h8_sum_harmonics(rad, a, r, 6);
                break;
            }
            case H8W_OBOE: {
                static const float a[6] = {0.36f, 0.52f, 0.48f, 0.34f, 0.22f, 0.12f};
                static const float r[6] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f};
                v = h8_sum_harmonics(rad, a, r, 6);
                break;
            }
            case H8W_BASSOON: {
                static const float a[6] = {0.58f, 0.46f, 0.36f, 0.20f, 0.10f, 0.05f};
                static const float r[6] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f};
                v = h8_sum_harmonics(rad, a, r, 6);
                break;
            }
            case H8W_SAX_WARM: {
                static const float a[6] = {0.55f, 0.44f, 0.30f, 0.24f, 0.14f, 0.09f};
                static const float r[6] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 7.0f};
                v = h8_sum_harmonics(rad, a, r, 6);
                break;
            }
            case H8W_HORN_FR: {
                static const float a[5] = {0.68f, 0.38f, 0.22f, 0.12f, 0.06f};
                static const float r[5] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f};
                v = h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case H8W_BELL_TINE: {
                static const float a[4] = {0.60f, 0.34f, 0.20f, 0.12f};
                static const float r[4] = {1.0f, 2.756f, 5.404f, 8.933f};
                v = h8_sum_harmonics(rad, a, r, 4);
                break;
            }
            case H8W_MARIMBA_W: {
                static const float a[4] = {0.72f, 0.32f, 0.14f, 0.06f};
                static const float r[4] = {1.0f, 4.0f, 9.2f, 2.0f};
                v = h8_sum_harmonics(rad, a, r, 4);
                break;
            }
            case H8W_VIBES: {
                static const float a[4] = {0.66f, 0.28f, 0.18f, 0.10f};
                static const float r[4] = {1.0f, 4.0f, 10.0f, 2.0f};
                v = h8_sum_harmonics(rad, a, r, 4);
                break;
            }
            case H8W_GONG_DEEP: {
                static const float a[5] = {0.48f, 0.34f, 0.26f, 0.20f, 0.14f};
                static const float r[5] = {1.0f, 1.414f, 2.236f, 3.162f, 4.472f};
                v = h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case H8W_GAMELAN: {
                static const float a[5] = {0.50f, 0.34f, 0.24f, 0.20f, 0.14f};
                static const float r[5] = {1.0f, 2.015f, 3.04f, 4.52f, 6.08f};
                v = h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case H8W_VOX_SOP: {
                static const float a[5] = {0.48f, 0.34f, 0.32f, 0.24f, 0.16f};
                static const float r[5] = {1.0f, 2.0f, 4.0f, 7.0f, 9.0f};
                v = h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case H8W_VOX_ALTO: {
                static const float a[5] = {0.54f, 0.40f, 0.28f, 0.18f, 0.10f};
                static const float r[5] = {1.0f, 2.0f, 3.0f, 5.0f, 7.0f};
                v = h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case H8W_VOX_TENOR: {
                static const float a[5] = {0.50f, 0.42f, 0.34f, 0.22f, 0.14f};
                static const float r[5] = {1.0f, 2.0f, 3.0f, 6.0f, 8.0f};
                v = h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case H8W_VOX_BASS: {
                static const float a[5] = {0.62f, 0.44f, 0.28f, 0.16f, 0.08f};
                static const float r[5] = {1.0f, 2.0f, 4.0f, 5.0f, 6.0f};
                v = h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case H8W_FOLD_SIN2:
                v = 0.72f * fm_sinf(2.2f * s1) + 0.28f * s1;
                break;
            case H8W_FOLD_SIN3:
                v = 0.65f * fm_sinf(3.6f * s1) + 0.35f * fm_sinf(1.5f * s1);
                break;
            case H8W_CHEB_ODD: {
                float s3 = 4.0f * s1 * s1 * s1 - 3.0f * s1;
                float s5 = fm_sinf(5.0f * rad);
                v = 0.56f * s1 + 0.32f * s3 + 0.18f * s5;
                break;
            }
            case H8W_CHEB_EVEN: {
                float t2 = fm_sinf(2.0f * rad);
                float t4 = fm_sinf(4.0f * rad);
                float t6 = fm_sinf(6.0f * rad);
                v = 0.45f * s1 + 0.38f * t2 + 0.24f * t4 + 0.14f * t6;
                break;
            }
            case H8W_NOISE_LP:
                v = 0.62f * s1 + 0.26f * fm_sinf(2.3f * rad + 0.5f) + 0.18f * fm_sinf(3.7f * rad + 1.4f);
                break;
            case H8W_NOISE_BP:
                v = 0.42f * fm_sinf(3.0f * rad + 0.3f) + 0.36f * fm_sinf(5.1f * rad + 1.2f) + 0.28f * fm_sinf(7.3f * rad + 2.1f);
                break;
            case H8W_NOISE_AIR:
                v = 0.32f * s1 + 0.30f * fm_sinf(7.0f * rad + 0.9f) + 0.28f * fm_sinf(11.0f * rad + 1.8f) + 0.24f * fm_sinf(15.0f * rad);
                break;
            case H8W_NOISE_VELV:
                v = 0.38f * s1 + 0.32f * fm_sinf(4.0f * rad + 0.6f) + 0.26f * fm_sinf(9.0f * rad + 2.0f) + 0.20f * fm_sinf(13.0f * rad);
                break;
            case H8W_ASYM_SIN1:
                v = 0.70f * s1 + 0.32f * fm_sinf(2.0f * rad) + 0.14f * fm_cosf(3.0f * rad);
                break;
            case H8W_ASYM_SIN2:
                v = 0.66f * s1 + 0.36f * fm_cosf(2.0f * rad) + 0.16f * fm_sinf(3.0f * rad);
                break;
            case H8W_TYNE_CORE:
                v = 0.78f * s1 + 0.24f * fm_sinf(2.0f * rad) + 0.10f * fm_sinf(7.0f * rad);
                break;
            case H8W_GLASS_PURE:
            default:
                v = 0.58f * s1 + 0.28f * fm_sinf(4.0f * rad) + 0.18f * fm_sinf(8.0f * rad) + 0.10f * fm_sinf(12.0f * rad);
                break;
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

/* Int32 fallback renderer (for PI32V2 or when ENG_RENDER_F32 is bypassed) */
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
                } else {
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
            float yo = (flt_m == H8F_BP12) ? (v1 * (1.35f + 0.35f * (2.0f - svf_k)))
                     : (flt_m == H8F_HP12 || flt_m == H8F_HP24) ? (v0 - svf_k * v1 - v2)
                     : (flt_m == H8F_NOTCH) ? (v0 - svf_k * v1)
                     : v2;
            s = (int32_t)(fm_tanhf(yo * 1.25f) * 27500.0f);
        } else {
            float sf = (float)s * (1.0f / 20500.0f);
            s = (int32_t)(fm_tanhf(sf) * 27800.0f);
        }
        out[i] += voice_amp(s, m, i);
    }
}

/* ============================================================================
 * HYPER8 v2 Native Float32 Stereo Renderer (hyper8_render_f32)
 * ============================================================================ */
#if !defined(__PI32V2__)

static inline float h8_wrap01_f32(float p)
{
    return p - fm_floorf(p);
}

static inline float h8_polyblep_f32(float t, float dt)
{
    if (dt <= 0.0f || dt >= 0.5f) return 0.0f;
    if (t < dt) {
        float x = t / dt;
        return x + x - x * x - 1.0f;
    }
    if (t > 1.0f - dt) {
        float x = (t - 1.0f) / dt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

static inline float h8_blamp_f32(float p, float corner, float dt, float inv_dt, float slope_jump)
{
    if (dt <= 1e-6f || dt >= 0.45f) return 0.0f;
    float d = p - corner;
    d -= fm_floorf(d + 0.5f);
    float ad = fm_fabsf(d);
    if (ad < dt) {
        float c = 1.0f - ad * inv_dt;
        return (1.0f / 6.0f) * slope_jump * dt * (c * c * c);
    }
    return 0.0f;
}

static inline float h8_soft_knee_f32(float y, float k)
{
    float a = fm_fabsf(y);
    if (a <= k) return y;
    float x = (a - k) * 2.0f;
    float t = (x >= 3.0f) ? 1.0f : (x * (27.0f + x * x) / (27.0f + 9.0f * x * x));
    float s = k + 0.25f * t;
    return y < 0.0f ? -s : s;
}

static inline float h8_warp_phase_f32(uint32_t mode, float ph01, float mod_acc, float pw_bias, float dt, float inv_dt)
{
    uint32_t m = mode & 7u;
    float amt = fm_clampf((pw_bias - 64.0f) * (0.45f / 64.0f) + mod_acc * 0.38f, -0.44f, 0.44f);
    if (m == H8M_PW) {
        float duty = 0.5f + amt;
        float m1 = 0.5f / duty;
        float m2 = 0.5f / (1.0f - duty);
        float wph = (ph01 < duty) ? (ph01 * m1) : (0.5f + (ph01 - duty) * m2);
        wph += h8_blamp_f32(ph01, duty, dt, inv_dt, m2 - m1) + h8_blamp_f32(ph01, 0.0f, dt, inv_dt, m1 - m2);
        return h8_wrap01_f32(wph);
    }
    if (m == H8M_PD1) {
        float knee = fm_clampf(0.25f - amt * 0.45f, 0.03f, 0.46f);
        float s1 = 0.25f / knee, s2 = 0.5f / knee;
        float wph;
        if (ph01 < knee) wph = ph01 * s1;
        else if (ph01 < 0.5f) wph = 0.25f;
        else if (ph01 < 0.5f + knee) wph = 0.25f + (ph01 - 0.5f) * s2;
        else wph = 0.75f;
        wph += h8_blamp_f32(ph01, knee, dt, inv_dt, -s1) + h8_blamp_f32(ph01, 0.5f, dt, inv_dt, s2)
             + h8_blamp_f32(ph01, 0.5f + knee, dt, inv_dt, -s2) + h8_blamp_f32(ph01, 0.0f, dt, inv_dt, s1);
        return h8_wrap01_f32(wph);
    }
    if (m == H8M_PD2) {
        float knee = fm_clampf(0.5f + amt, 0.06f, 0.94f);
        float m1 = 0.5f / knee;
        float m2 = 0.5f / (1.0f - knee);
        float wph = (ph01 < knee) ? (ph01 * m1) : (0.5f + (ph01 - knee) * m2);
        wph += h8_blamp_f32(ph01, knee, dt, inv_dt, m2 - m1) + h8_blamp_f32(ph01, 0.0f, dt, inv_dt, m1 - m2);
        return h8_wrap01_f32(wph);
    }
    if (m == H8M_PD3) {
        float mul = 1.0f + fm_fabsf(amt) * 2.8f;
        return h8_wrap01_f32(ph01 * mul);
    }
    return ph01;
}

static float h8_wave_slow_f32(uint32_t w, uint32_t ph_u, float dt, uint8_t band, uint32_t *rnd, float *n_lp)
{
    switch (w) {
    case H8W_TRI:
        return fm_tri_blamp((float)ph_u * (1.0f / 4294967296.0f), dt);
    case H8W_SAW: {
        float ph01 = (float)ph_u * (1.0f / 4294967296.0f);
        return (2.0f * ph01 - 1.0f) - h8_polyblep_f32(ph01, dt);
    }
    case H8W_SQR: {
        float ph01 = (float)ph_u * (1.0f / 4294967296.0f);
        float ph02 = (float)(ph_u + 0x80000000u) * (1.0f / 4294967296.0f);
        float y = (ph01 < 0.5f) ? 1.0f : -1.0f;
        y += h8_polyblep_f32(ph01, dt);
        y -= h8_polyblep_f32(ph02, dt);
        return y;
    }
    case H8W_PULSE: {
        float ph01 = (float)ph_u * (1.0f / 4294967296.0f);
        float ph02 = (float)(ph_u + 0xC0000000u) * (1.0f / 4294967296.0f);
        float y = (ph01 < 0.25f) ? 0.75f : -0.25f;
        y += 0.5f * h8_polyblep_f32(ph01, dt);
        y -= 0.5f * h8_polyblep_f32(ph02, dt);
        return y * 1.25f;
    }
    case H8W_NOISE: {
        *rnd = *rnd * 1664525u + 1013904223u;
        return ((float)(int32_t)(*rnd >> 16) - 32768.0f) * (1.0f / 32768.0f);
    }
    case H8W_NOISE_LP: {
        *rnd = *rnd * 1664525u + 1013904223u;
        float wn = ((float)(int32_t)(*rnd >> 16) - 32768.0f) * (1.0f / 32768.0f);
        *n_lp += 0.14f * (wn - *n_lp);
        return fm_clampf(*n_lp * 1.85f, -1.0f, 1.0f);
    }
    case H8W_NOISE_BP: {
        *rnd = *rnd * 1664525u + 1013904223u;
        float wn = ((float)(int32_t)(*rnd >> 16) - 32768.0f) * (1.0f / 32768.0f);
        float prev = *n_lp;
        *n_lp += 0.35f * (wn - *n_lp);
        return fm_clampf((wn - prev) * 0.9f + 0.35f * fm_sin_pi((float)(int32_t)ph_u * (FM_TWO_PI * (1.0f / 4294967296.0f))), -1.0f, 1.0f);
    }
    case H8W_NOISE_AIR: {
        *rnd = *rnd * 1664525u + 1013904223u;
        float wn = ((float)(int32_t)(*rnd >> 16) - 32768.0f) * (1.0f / 32768.0f);
        *n_lp += 0.42f * (wn - *n_lp);
        return fm_clampf((wn - *n_lp) * 1.15f + 0.25f * fm_sin_pi((float)(int32_t)ph_u * (FM_TWO_PI * (1.0f / 4294967296.0f))), -1.0f, 1.0f);
    }
    case H8W_NOISE_VELV: {
        *rnd = *rnd * 1664525u + 1013904223u;
        uint32_t r = *rnd;
        float imp = ((r & 7u) == 0u) ? (((r & 8u) ? 0.95f : -0.95f)) : 0.0f;
        *n_lp += 0.22f * (imp - *n_lp);
        return fm_clampf(*n_lp * 1.4f + 0.20f * fm_sin_pi((float)(int32_t)ph_u * (FM_TWO_PI * (1.0f / 4294967296.0f))), -1.0f, 1.0f);
    }
    case H8W_BENT:
    case H8W_HOLLOW:
    case H8W_SUPERSW:
    case H8W_HALF:
    case H8W_ABS:
    case H8W_QUART:
#if H8_WAVE_WT
    case H8W_KFOLD:
    case H8W_KHYPR:
#endif
        return (float)h8_wave_eval(w, ph_u, band, rnd) * (1.0f / 32768.0f);
    default:
        return fm_sin_pi((float)(int32_t)ph_u * (FM_TWO_PI * (1.0f / 4294967296.0f)));
    }
}

static inline float h8_wave_eval_f32(uint32_t w, uint32_t ph_u, float dt, uint8_t band, uint32_t *rnd, float *n_lp)
{
    if (w == H8W_SINE)
        return fm_sin_pi((float)(int32_t)ph_u * (FM_TWO_PI * (1.0f / 4294967296.0f)));
    if (w >= 14u && w < H8W_N && (w < H8W_NOISE_LP || w > H8W_NOISE_VELV)) {
        const int16_t *T = h8_ext_wt[w - 14u];
        uint32_t i0 = ph_u >> 24;
        uint32_t i1 = (i0 + 1u) & 255u;
        float mu = (float)((ph_u >> 9) & 0x7FFFu) * (1.0f / 32768.0f);
        float a = (float)T[i0];
        float b = (float)T[i1];
        float v = (a + (b - a) * mu) * (1.0f / 32768.0f);
        if (dt > 0.05f) {
            float nyq_bl = fm_clampf((dt - 0.05f) * 3.8f, 0.0f, 0.88f);
            float s = fm_sin_pi((float)(int32_t)ph_u * (FM_TWO_PI * (1.0f / 4294967296.0f)));
            v += nyq_bl * (s - v);
        }
        return v;
    }
    return h8_wave_slow_f32(w, ph_u, dt, band, rnd, n_lp);
}

static inline float h8_lfo_eval_shape(const h8_lfo_t *lf, const int8_t *step8, float ph01, float sh, float prev_sh)
{
    switch (lf->shape % H8L_SHAPE_N) {
    case H8L_SIN:        return fm_sin_turns(ph01);
    case H8L_TRI:        return (ph01 < 0.25f) ? (4.0f * ph01) : (ph01 < 0.75f ? (2.0f - 4.0f * ph01) : (4.0f * ph01 - 4.0f));
    case H8L_SAW:        return 2.0f * ph01 - 1.0f;
    case H8L_SQR:        return (ph01 < 0.5f) ? 1.0f : -1.0f;
    case H8L_SH:         return sh;
    case H8L_RND_SMOOTH: return prev_sh + (sh - prev_sh) * (ph01 * ph01 * (3.0f - 2.0f * ph01));
    case H8L_EXP_DEC:    return 2.0f * fm_expf(-4.5f * ph01) - 1.0f;
    case H8L_STEP8: {
        uint32_t si = (uint32_t)(ph01 * (float)H8_LFO_STEPS) & (H8_LFO_STEPS - 1u);
        return (float)step8[si] * (1.0f / 64.0f);
    }
    default: return 0.0f;
    }
}

static inline void h8_svf_step_f32(float v0, float g, float k, float a1, float a2, float a3,
                                   float *ic1, float *ic2, float *lp, float *bp, float *hp)
{
    (void)g;
    float v3 = v0 - *ic2;
    float v1 = a1 * (*ic1) + a2 * v3;
    float v2 = *ic2 + a2 * (*ic1) + a3 * v3;
    *ic1 = fm_flush(fm_clampf(2.0f * v1 - *ic1, -3.0f, 3.0f));
    *ic2 = fm_flush(fm_clampf(2.0f * v2 - *ic2, -3.0f, 3.0f));
    *lp = v2;
    *bp = v1;
    *hp = v0 - k * v1 - v2;
}

typedef struct {
    uint8_t mode;
    float g1, k1, a1_1, a2_1, a3_1;
    float g2, k2, a1_2, a2_2, a3_2;
    float morph_m;
    float comb_dly, comb_fb;
} h8_flt1_coeff_t;

static void h8_flt1_calc(uint8_t mode, float cut_norm, float res01, float env_oct, float mod_oct,
                         float fs, h8_flt1_coeff_t *c)
{
    c->mode = mode % H8F_N;
    if (c->mode == H8F_BYPASS) return;
    float inv_fs = 1.0f / fs;
    float key_hz = 100.0f * fm_exp2f(fm_clampf(cut_norm * 7.2f + env_oct + mod_oct, 0.0f, 8.2f));
    float fc = fm_clampf(key_hz, 55.0f, fs * 0.42f);

    if (c->mode == H8F_FORMANT_VOW) {
        static const float F1[5] = { 730.0f, 530.0f, 270.0f, 570.0f, 300.0f };
        static const float F2[5] = { 1090.0f, 1840.0f, 2290.0f, 840.0f, 870.0f };
        float u = fm_clampf(cut_norm + env_oct * 0.16f + mod_oct * 0.16f, 0.0f, 1.0f) * 4.0f;
        uint32_t i0 = (uint32_t)u;
        if (i0 >= 4u) i0 = 3u;
        float fr = u - (float)i0;
        float fc1 = fm_clampf(F1[i0] + (F1[i0 + 1u] - F1[i0]) * fr, 120.0f, fs * 0.40f);
        float fc2 = fm_clampf(F2[i0] + (F2[i0 + 1u] - F2[i0]) * fr, 200.0f, fs * 0.40f);
        float k_f = 0.55f - 0.35f * res01;
        c->g1 = fm_tanf(FM_PI * fc1 * inv_fs);
        c->k1 = k_f;
        c->a1_1 = 1.0f / (1.0f + c->g1 * (c->g1 + k_f));
        c->a2_1 = c->g1 * c->a1_1;
        c->a3_1 = c->g1 * c->a2_1;
        c->g2 = fm_tanf(FM_PI * fc2 * inv_fs);
        c->k2 = k_f * 1.15f;
        c->a1_2 = 1.0f / (1.0f + c->g2 * (c->g2 + c->k2));
        c->a2_2 = c->g2 * c->a1_2;
        c->a3_2 = c->g2 * c->a2_2;
        return;
    }

    if (c->mode == H8F_COMB_POS || c->mode == H8F_COMB_NEG) {
        float fc_comb = fm_clampf(360.0f * fm_exp2f(fm_clampf(cut_norm * 4.2f + env_oct * 0.5f + mod_oct * 0.5f, 0.0f, 4.8f)),
                                  360.0f, fs * 0.25f);
        c->comb_dly = fm_clampf(fs / fc_comb, 4.0f, (float)(H8_COMB_LEN - 3u));
        c->comb_fb  = 0.25f + 0.65f * res01;
        return;
    }

    float g = fm_tanf(FM_PI * fc * inv_fs);
    float k = 2.0f * (1.0f - res01 * 0.88f);
    if (c->mode == H8F_LP24 || c->mode == H8F_HP24)
        k = 2.0f * (1.0f - res01 * 0.72f);
    c->g1 = g; c->k1 = k;
    c->a1_1 = 1.0f / (1.0f + g * (g + k));
    c->a2_1 = g * c->a1_1;
    c->a3_1 = g * c->a2_1;
    c->g2 = g; c->k2 = (c->mode == H8F_LP24 || c->mode == H8F_HP24) ? 1.65f : k;
    c->a1_2 = 1.0f / (1.0f + g * (g + c->k2));
    c->a2_2 = g * c->a1_2;
    c->a3_2 = g * c->a2_2;
    c->morph_m = fm_clampf((cut_norm + env_oct * 0.14f + mod_oct * 0.14f - 0.12f) * 1.32f, 0.0f, 1.0f);
}

static inline float h8_flt1_run_ch(const h8_flt1_coeff_t *c, float v0,
                                   float *ic1_a, float *ic2_a, float *ic1_b, float *ic2_b,
                                   float *comb_buf, uint8_t comb_w)
{
    if (c->mode == H8F_BYPASS) return v0;

    if (c->mode == H8F_COMB_POS || c->mode == H8F_COMB_NEG) {
        float rpos = (float)comb_w - c->comb_dly;
        while (rpos < 0.0f) rpos += (float)H8_COMB_LEN;
        uint32_t i0 = (uint32_t)rpos & (H8_COMB_LEN - 1u);
        uint32_t i1 = (i0 + 1u) & (H8_COMB_LEN - 1u);
        float fr = rpos - (float)(uint32_t)rpos;
        float dly = comb_buf[i0] + (comb_buf[i1] - comb_buf[i0]) * fr;
        float sgn = (c->mode == H8F_COMB_NEG) ? -1.0f : 1.0f;
        float w = fm_clampf(v0 + sgn * c->comb_fb * dly, -2.5f, 2.5f);
        comb_buf[comb_w] = fm_flush(w * 0.92f);
        return 0.72f * w;
    }

    if (c->mode == H8F_FORMANT_VOW) {
        float lp1, bp1, hp1, lp2, bp2, hp2;
        h8_svf_step_f32(v0, c->g1, c->k1, c->a1_1, c->a2_1, c->a3_1, ic1_a, ic2_a, &lp1, &bp1, &hp1);
        h8_svf_step_f32(v0, c->g2, c->k2, c->a1_2, c->a2_2, c->a3_2, ic1_b, ic2_b, &lp2, &bp2, &hp2);
        return 0.88f * bp1 + 0.72f * bp2;
    }

    float lp, bp, hp;
    h8_svf_step_f32(v0, c->g1, c->k1, c->a1_1, c->a2_1, c->a3_1, ic1_a, ic2_a, &lp, &bp, &hp);
    switch (c->mode) {
    case H8F_LP12:  return lp;
    case H8F_BP12:  return bp * (1.85f + 0.25f * (2.0f - c->k1));
    case H8F_HP12:  return hp;
    case H8F_NOTCH: return v0 - c->k1 * bp;
    case H8F_PEAK:  return v0 + (1.0f - 0.35f * c->k1) * bp;
    case H8F_LP24: {
        float lp2, bp2, hp2;
        h8_svf_step_f32(lp, c->g2, c->k2, c->a1_2, c->a2_2, c->a3_2, ic1_b, ic2_b, &lp2, &bp2, &hp2);
        return lp2;
    }
    case H8F_HP24: {
        float lp2, bp2, hp2;
        h8_svf_step_f32(hp, c->g2, c->k2, c->a1_2, c->a2_2, c->a3_2, ic1_b, ic2_b, &lp2, &bp2, &hp2);
        return hp2;
    }
    case H8F_MORPH_LP_HP: {
        float m = c->morph_m;
        float om = 1.0f - m;
        return (om * om) * lp + (2.0f * om * m) * bp + (m * m) * hp;
    }
    default: return v0;
    }
}

/* ZDF 4-Pole 24 dB Ladder Filter with ADAA2 Drive Saturation */
static inline float h8_flt2_ladder_run_ch(uint8_t mode, float G, float G2, float G3, float inv_den,
                                          float k_lad, float drv, float drv_comp,
                                          float x_in, float *s, fm_adaa2_t *adaa)
{
    if (mode == H8_FLT2_BYPASS) return x_in;
    float u_in = (drv > 1.01f) ? (fm_tanh_adaa2(x_in * drv, adaa) * drv_comp) : x_in;
    u_in *= (1.0f + 0.25f * k_lad);
    float S = (G3 * s[0] + G2 * s[1] + G * s[2] + s[3]) * (1.0f - G);
    float u = fm_clampf((u_in - k_lad * S) * inv_den, -2.5f, 2.5f);
    float y0, y1, y2, y3;
    {
        float v = G * (u - s[0]);  y0 = v + s[0]; s[0] = fm_flush(y0 + v);
        v = G * (y0 - s[1]); y1 = v + s[1]; s[1] = fm_flush(y1 + v);
        v = G * (y1 - s[2]); y2 = v + s[2]; s[2] = fm_flush(y2 + v);
        v = G * (y2 - s[3]); y3 = v + s[3]; s[3] = fm_flush(y3 + v);
    }
    switch (mode) {
    case H8_FLT2_LP12: return y1;
    case H8_FLT2_HP24: return u - 4.0f * y0 + 6.0f * y1 - 4.0f * y2 + y3;
    case H8_FLT2_BP24: return 4.0f * (y1 - 2.0f * y2 + y3);
    case H8_FLT2_LP24:
    default:           return y3;
    }
}

static void hyper8_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t tr, i, k;
    h8_voice_t *x;
    const h8_eff_t *f;
    const ul_h8_trk_t *cfg;

    if (!t || !v || !out_l || !out_r || n == 0u || n > CTL)
        return;
    tr = (uint32_t)(t - trk);
    if (tr >= NPART)
        return;
    x = h8_voice(t, v);
    if (!x)
        return;
    if (!x->live)
        h8_note_on(t, v);
    if (!h8_eff[tr].ok)
        h8_block(t);
    f = &h8_eff[tr];
    cfg = &ul_h8_cfg[tr];
    if (!f->ok)
        return;
    fl_audio_ftz_state_t ftz = fl_audio_ftz_enter();
    fmx_mip_ensure();
    if (!h8_ext_wt_ready)
        h8_build_ext_tables();

    float fs = (float)FS;
    float inv_fs = 1.0f / fs;
    float vel01 = fm_clampf((float)v->vel * (1.0f / 127.0f), 0.0f, 1.0f);
#ifdef UNLEASHED_UL_WAVESCAN_H
    uint8_t h8_ws_on = ul_h8_ws[tr & 7u].enabled;
    uint8_t h8_ws0 = 0u, h8_ws1 = 0u;
    float h8_wmu = 0.0f;
    if (h8_ws_on) {
        float ws_mod = (m ? ((float)m->shape * (1.0f / 16384.0f) - 1.0f) : 0.0f) + ul_smat_wscan_off[tr & 7u];
        (void)ul_ws_update_pos(&ul_h8_ws[tr & 7u], ws_mod, fs, n, &h8_ws0, &h8_ws1, &h8_wmu);
    }
#endif

    /* 1. Step 5 Assignable Group DAHDSRs (Envelopes 8..12) */
    float grp_flt1_oct = 0.0f, grp_flt2_oct = 0.0f;
    float grp_pitch_st = 0.0f, grp_fm_mod = 0.0f;
    float grp_morph_mod = 0.0f, grp_pan_mod = 0.0f;
    for (k = 0u; k < H8_GRP_ENV_N; k++) {
        const h8_grp_env_t *ge = &cfg->grp_env[k];
        if (ge->dst == H8G_DST_NONE || ge->amt == 0) {
            x->grp_g[k] = 0.0f;
            continue;
        }
        uint8_t adsr_g[4] = { ge->atk, ge->dec, ge->sus, ge->rel };
        int32_t eq15 = h8_dahdsr_step(&x->grp_env[k], &x->grp_st[k], &x->grp_tmr[k],
                                      adsr_g, ge->delay, ge->hold, 0u, 0u, 0u, v->gate);
        float ev = (float)eq15 * (1.0f / 32768.0f);
        if (ge->vel_sens)
            ev *= 1.0f - ((float)ge->vel_sens * (1.0f / 127.0f)) * (1.0f - vel01);
        x->grp_g[k] = ev;
        float val = ev * ((float)ge->amt * (1.0f / 63.0f));
        switch (ge->dst) {
        case H8G_DST_FLT1_CUT:   grp_flt1_oct  += val * 4.0f;  break;
        case H8G_DST_FLT2_CUT:   grp_flt2_oct  += val * 4.0f;  break;
        case H8G_DST_PITCH:      grp_pitch_st  += val * 12.0f; break;
        case H8G_DST_FM_DEPTH:   grp_fm_mod    += val * 1.25f; break;
        case H8G_DST_FOLD_MORPH: grp_morph_mod += val * 0.50f; break;
        case H8G_DST_PAN_WIDTH:  grp_pan_mod   += val * 1.00f; break;
        default: break;
        }
    }

    /* 2. Step 3 Per-Voice Polyphonic LFOs (incl. 8-Step Step-LFO) */
    float lfo_flt1_oct = 0.0f, lfo_flt2_oct = 0.0f;
    float lfo_pitch_st = 0.0f, lfo_fm_mod = 0.0f;
    float lfo_morph_mod = 0.0f, lfo_pw_mod = 0.0f, lfo_amp_mod = 0.0f;
    float dt_blk = (float)n * inv_fs;
    for (k = 0u; k < H8_LFO_N; k++) {
        const h8_lfo_t *lf = &cfg->lfo[k];
        if (lf->dst == H8L_DST_NONE || lf->depth == 0) {
            x->lfo_val[k] = 0.0f;
            continue;
        }
        float hz = 0.05f * fm_exp2f((float)lf->rate * (9.12f / 127.0f));
        float nph = x->lfo_ph[k] + hz * dt_blk;
        if (nph >= 1.0f) {
            nph -= fm_floorf(nph);
            x->lfo_prev[k] = x->lfo_sh[k];
            x->lfo_rnd[k] = x->lfo_rnd[k] * 1664525u + 1013904223u;
            x->lfo_sh[k] = ((float)(int32_t)(x->lfo_rnd[k] >> 16) - 32768.0f) * (1.0f / 32768.0f);
        }
        x->lfo_ph[k] = nph;
        if (lf->fade_in == 0u) {
            x->lfo_fade[k] = 1.0f;
        } else {
            float fade_s = 0.02f + ((float)lf->fade_in * (1.0f / 127.0f)) * 3.98f;
            x->lfo_fade[k] = fm_minf(1.0f, x->lfo_fade[k] + dt_blk / fade_s);
        }
        float raw = h8_lfo_eval_shape(lf, cfg->lfo3_step, nph, x->lfo_sh[k], x->lfo_prev[k]);
        float val = raw * ((float)lf->depth * (1.0f / 63.0f)) * x->lfo_fade[k];
        x->lfo_val[k] = val;
        switch (lf->dst) {
        case H8L_DST_FLT1_CUT: lfo_flt1_oct  += val * 3.0f;  break;
        case H8L_DST_FLT2_CUT: lfo_flt2_oct  += val * 3.0f;  break;
        case H8L_DST_PITCH:    lfo_pitch_st  += val * 2.0f;  break;
        case H8L_DST_FM_DEPTH: lfo_fm_mod    += val * 0.85f; break;
        case H8L_DST_MORPH:    lfo_morph_mod += val * 0.50f; break;
        case H8L_DST_PW_SYNC:  lfo_pw_mod    += val * 48.0f; break;
        case H8L_DST_AMP:      lfo_amp_mod   += val * 0.45f; break;
        default: break;
        }
    }

    /* 3. Resolve Mod Matrix & Carrier Gains (supporting per-voice MORPH modulation) */
    float fm_depth_mul = fm_clampf(1.0f + grp_fm_mod + lfo_fm_mod, 0.0f, 3.0f);
    float shp_mod = m ? fm_clampf(((float)((m->shape - (64 << 8)) >> 8) + (float)(m->cutoff >> 8)) * (1.0f / 64.0f), -0.92f, 0.98f) : 0.0f;
    float mod_scale = fm_clampf((1.0f + shp_mod) * fm_depth_mul, 0.0f, 3.5f);
    float morph_mod_tot = grp_morph_mod + lfo_morph_mod;

    float amt_f[H8_NOP][H8_NOP];
    float outg_f[H8_NOP];
    uint8_t n_mod[H8_NOP];
    uint8_t src_mod[H8_NOP][H8_NOP];
    float self_fb_pm[H8_NOP];

    if (fm_fabsf(morph_mod_tot) > 1e-3f && !cfg->active_custom) {
        float morph01 = fm_clampf((float)f->e_cache[1] * (1.0f / 127.0f) + morph_mod_tot, 0.0f, 1.0f);
        float m_pos = morph01 * (float)(H8_MORPH_SLOTS - 1u);
        uint32_t sl0 = (uint32_t)m_pos;
        if (sl0 >= H8_MORPH_SLOTS - 1u) sl0 = H8_MORPH_SLOTS - 2u;
        float frac = m_pos - (float)sl0;
        uint32_t a0 = cfg->morph_algs[sl0] % H8_NALG;
        uint32_t a1 = cfg->morph_algs[sl0 + 1u] % H8_NALG;
        float modk = (float)clamp(f->e_cache[2], 0, 127) * (1.0f / 64.0f);
        float fbk = (float)clamp(f->e_cache[3], -64, 63);
        for (k = 0u; k < H8_NOP; k++) {
            float c0 = ((H8_ALGS[a0][8] >> k) & 1u) ? 100.0f : (float)cfg->direct_out[k];
            float c1 = ((H8_ALGS[a1][8] >> k) & 1u) ? 100.0f : (float)cfg->direct_out[k];
            outg_f[k] = fm_clampf((c0 + (c1 - c0) * frac) * (1.0f / 127.0f), 0.0f, 1.0f);
            n_mod[k] = 0u;
            self_fb_pm[k] = 0.0f;
            uint32_t s;
            uint8_t alg_mask = (uint8_t)(H8_ALGS[a0][k] | H8_ALGS[a1][k]);
            if (alg_mask || cfg->active_custom) {
                for (s = 0u; s < H8_NOP; s++) {
                    if (!((alg_mask >> s) & 1u) && cfg->mat[k][s] == 0)
                        continue;
                    float w0 = ((H8_ALGS[a0][k] >> s) & 1u) ? (s == k ? 46.0f : 96.0f) : 0.0f;
                    float w1 = ((H8_ALGS[a1][k] >> s) & 1u) ? (s == k ? 46.0f : 96.0f) : 0.0f;
                    float w = w0 + (w1 - w0) * frac;
                    if (cfg->mat[k][s]) w = 0.5f * (w + (float)cfg->mat[k][s]);
                    if (s == k) {
                        if (w > 0.0f) self_fb_pm[k] = fm_clampf(w + fbk, 0.0f, 140.0f) * (1.0f / 256.0f);
                    } else {
                        w *= modk;
                        if (w > 0.5f) {
                            src_mod[k][n_mod[k]] = (uint8_t)s;
                            amt_f[k][n_mod[k]++] = fm_clampf(w * 2.5f * (1.0f / 256.0f) * mod_scale, 0.0f, 3.2f);
                        }
                    }
                }
            }
        }
    } else {
        for (k = 0u; k < H8_NOP; k++) {
            outg_f[k] = (float)f->outg[k] * (1.0f / 32512.0f);
            n_mod[k] = 0u;
            self_fb_pm[k] = 0.0f;
            uint32_t j;
            for (j = 0u; j < f->n[k]; j++) {
                uint32_t s = f->src[k][j];
                if (s == k) {
                    self_fb_pm[k] = (float)f->amt[k][j] * (1.0f / 256.0f);
                } else {
                    src_mod[k][n_mod[k]] = (uint8_t)s;
                    amt_f[k][n_mod[k]++] = (float)f->amt[k][j] * (1.0f / 256.0f) * mod_scale;
                }
            }
        }
    }

    /* 4. Step 8 Operator DAHDSRs + Per-Op Key-Scaling, Stereo Pan & Phase Increments */
    int all_pan_zero = (cfg->v2_flags & 1u) ? 0 : 1;
    if (all_pan_zero) {
        for (k = 0u; k < H8_NOP; k++)
            if (cfg->op[k].pan != 0u) { all_pan_zero = 0; break; }
    }
    float pan_width = fm_clampf(1.0f + grp_pan_mod, 0.0f, 2.0f);

    float pitch_st_tot = grp_pitch_st + lfo_pitch_st;
    float pitch_mul = (fm_fabsf(pitch_st_tot) > 1e-4f)
                    ? fm_exp2f(fm_clampf(pitch_st_tot * (1.0f / 12.0f), -4.0f, 4.0f))
                    : 1.0f;
    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    float semi_c4 = (float)v->note - 60.0f;

    float g0_f[H8_NOP], dg_f[H8_NOP], dt_os[H8_NOP], pan_l[H8_NOP], pan_r[H8_NOP];
    uint32_t inc_os_u32[H8_NOP], inc_1x_u32[H8_NOP];
    uint8_t band_s[H8_NOP];
    uint32_t act = 0u;
    int has_stereo = 0;
    float inv_n = 1.0f / (float)n;

    for (k = 0u; k < H8_NOP; k++) {
        const h8_op_t *op = &cfg->op[k];
        int32_t e_q15 = h8_env_tick(&x->env[k], &x->st[k], &x->env_tmr[k], f->adsr[k], op, v->gate);

        int32_t lv = (int32_t)op->level;
        if (outg_f[k] <= 0.01f) lv += f->elvl_bias;
        float g = (float)FMX_LVL[clamp(lv, 0, 127)] * (1.0f / 32768.0f);
        g *= (float)e_q15 * (1.0f / 32768.0f);
        /* Avoid double-attenuating carrier amplitude: voice.c m.amp1 already applies v->vel.
         * Keep vel_sens strongly expressive on modulators and gentle on carriers. */
        if (op->vel_sens) {
            float vs_w = (outg_f[k] > 0.01f) ? 0.22f : 0.85f;
            g *= 1.0f - ((float)op->vel_sens * (1.0f / 127.0f)) * (1.0f - vel01) * vs_w;
        }
        if (op->kbd_scale != 0)
            g *= fm_exp2f(fm_clampf((float)op->kbd_scale * (1.0f / 64.0f) * (semi_c4 * (1.0f / 12.0f)) * 0.5f, -3.0f, 1.5f));

        g0_f[k] = x->g_f[k];
        dg_f[k] = (g - g0_f[k]) * inv_n;
        x->g_f[k] = g;
        x->g[k] = (int32_t)(g * 32768.0f);

        float pan_raw = all_pan_zero ? 64.0f : (float)op->pan;
        float pan_norm = fm_clampf(0.5f + ((pan_raw - 64.0f) * (1.0f / 63.0f)) * 0.5f * pan_width, 0.0f, 1.0f);
        float ang = pan_norm * (0.5f * FM_PI);
        pan_l[k] = fm_cosf(ang) * 1.41421356f;
        pan_r[k] = fm_sinf(ang) * 1.41421356f;
        if (outg_f[k] > 0.001f && fm_fabsf(pan_l[k] - pan_r[k]) > 1e-3f)
            has_stereo = 1;

        uint32_t inc_1x;
        if (f->mode[k] & 0x80u) {
            float f_hz = 25.0f * fm_exp2f((float)op->coarse * 0.28f + (float)op->fine * 0.0028f);
            f_hz = fm_clampf(f_hz * pitch_mul, 10.0f, fs * 0.42f);
            inc_1x = (uint32_t)((f_hz * inv_fs) * 4294967296.0f);
        } else {
            double r_tot = ((double)base_inc * (double)f->ratio[k] / 65536.0) * (double)pitch_mul;
            if (r_tot > (double)0x7FFFFFFFu) r_tot = (double)0x7FFFFFFFu;
            inc_1x = (uint32_t)r_tot;
        }
        inc_1x_u32[k] = inc_1x;
        inc_os_u32[k] = inc_1x >> 1;
        dt_os[k] = fm_clampf((float)inc_os_u32[k] * (1.0f / 4294967296.0f), 1e-6f, 0.44f);
        band_s[k] = fmx_mip_band(inc_os_u32[k]);

        if (g0_f[k] > 1e-5f || g > 1e-5f) {
            act |= (1u << k);
        } else {
            x->ph[k] += inc_1x * n;
            x->y1_f[k] = 0.0f;
            x->y2_f[k] = 0.0f;
        }
    }

    /* Prune unreachable non-carrier operators and choose 1x vs 2x oversampling */
    float kfb_norm =
#if H8_KERNEL_EXT
        (float)f->kernel_fb * (1.0f / 127.0f);
#else
        0.0f;
#endif
    {
        uint32_t used = 0u, pass;
        for (k = 0u; k < H8_NOP; k++)
            if (outg_f[k] > 0.001f) used |= (1u << k);
        for (pass = 0u; pass < 3u; pass++) {
            for (k = 0u; k < H8_NOP; k++) {
                if ((used >> k) & 1u) {
                    uint32_t j;
                    for (j = 0u; j < n_mod[k]; j++)
                        used |= (1u << src_mod[k][j]);
                }
            }
        }
        if (kfb_norm > 0.0f) used = 0xFFu;
        act &= used;
    }

    uint32_t os_n = 1u;
    if (kfb_norm > 0.0f) os_n = 2u;
    for (k = 0u; k < H8_NOP; k++) {
        if ((act >> k) & 1u) {
            uint32_t md = f->mode[k] & 7u;
            if (md == H8M_FM || (md == H8M_PM && n_mod[k] > 0u) || md >= H8M_PW ||
                self_fb_pm[k] > 0.0f || cfg->op[k].fb_amt > 0u) {
                os_n = 2u;
                break;
            }
        }
    }
    if (os_n == 1u) {
        for (k = 0u; k < H8_NOP; k++) {
            inc_os_u32[k] = inc_1x_u32[k];
            dt_os[k] = fm_clampf((float)inc_1x_u32[k] * (1.0f / 4294967296.0f), 1e-6f, 0.44f);
            band_s[k] = fmx_mip_band(inc_1x_u32[k]);
        }
    }

    /* 5. Dual Filter Coefficients (FLT1 12 Modes + FLT2 ZDF 24 dB Ladder) */
    float env01 = (float)x->env[0] * (1.0f / 16777216.0f);
    float m_cut_oct = m ? ((float)(m->cutoff >> 8) * (1.0f / 32.0f)) : 0.0f;
    float c1_raw = (float)f->flt_cut * (1.0f / 127.0f);
    float c2_raw = (float)cfg->flt2_cut * (1.0f / 127.0f);
    if (!x->flt_slew_init) {
        x->f1_cut_prev = c1_raw;
        x->f2_cut_prev = c2_raw;
        x->flt_slew_init = 1u;
    } else {
        x->f1_cut_prev += 0.45f * (c1_raw - x->f1_cut_prev);
        x->f2_cut_prev += 0.45f * (c2_raw - x->f2_cut_prev);
    }

    h8_flt1_coeff_t flt1_c;
    h8_flt1_calc(f->flt_mode,
                 x->f1_cut_prev,
                 fm_clampf((float)f->flt_res * (1.0f / 127.0f), 0.0f, 0.92f),
                 ((float)f->flt_env * (1.0f / 127.0f)) * env01 * 4.0f,
                 m_cut_oct + grp_flt1_oct + lfo_flt1_oct,
                 fs, &flt1_c);

    uint8_t flt2_mode = cfg->flt2_mode % H8_FLT2_N;
    float f2_G = 0.0f, f2_G2 = 0.0f, f2_G3 = 0.0f, f2_inv_den = 1.0f, f2_k = 0.0f, f2_drv = 1.0f, f2_comp = 1.0f;
    if (flt2_mode != H8_FLT2_BYPASS) {
        float c2_norm = x->f2_cut_prev;
        float e2_oct  = ((float)cfg->flt2_env * (1.0f / 127.0f)) * env01 * 4.2f;
        float fc2 = fm_clampf(110.0f * fm_exp2f(fm_clampf(c2_norm * 7.2f + e2_oct + m_cut_oct + grp_flt2_oct + lfo_flt2_oct, 0.0f, 8.2f)),
                              45.0f, fs * 0.42f);
        float g2 = fm_tanf(FM_PI * fc2 * inv_fs);
        f2_G  = g2 / (1.0f + g2);
        f2_G2 = f2_G * f2_G;
        f2_G3 = f2_G2 * f2_G;
        float f2_G4 = f2_G3 * f2_G;
        f2_k  = 3.85f * fm_clampf((float)cfg->flt2_res * (1.0f / 127.0f), 0.0f, 0.96f);
        f2_inv_den = 1.0f / (1.0f + f2_k * f2_G4);
        f2_drv = 1.0f + 2.8f * ((float)cfg->flt2_drive * (1.0f / 127.0f));
        f2_comp = 1.0f / (1.0f + 0.36f * (f2_drv - 1.0f));
    }

    uint8_t flt_route = cfg->flt_route % H8_FLT_ROUTE_N;
    float flt_mix01 = (float)cfg->flt_mix * (1.0f / 127.0f);
    if (flt_route == H8_FLT_SERIES && cfg->flt_mix == 0u)
        flt_mix01 = 1.0f;

    float pw_eff = fm_clampf((float)f->pw_bias + lfo_pw_mod, 0.0f, 127.0f);
    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float d_amp = (amp1 - amp0) * inv_n;
    float vfs_scale = (float)VOICE_FS * (1.0f / 32768.0f);
    float lfo_amp_mul = fm_clampf(1.0f + lfo_amp_mod, 0.05f, 1.45f);
    float gain_f = f->gain_f;

    /* Precompute block-constant per-operator feedback, wavetable pointers & modulation scaling */
    uint8_t has_fb[H8_NOP];
    float fb_drv_k[H8_NOP], fb_gain_k[H8_NOP], mod_taper_k[H8_NOP], inv_dt_os[H8_NOP], nyq_bl_k[H8_NOP];
    const int16_t *wt_ptr[H8_NOP];
    for (k = 0u; k < H8_NOP; k++) {
        uint8_t fba = cfg->op[k].fb_amt;
        uint32_t wv = f->wave[k];
        has_fb[k] = (self_fb_pm[k] > 0.0f || fba > 0u || kfb_norm > 0.0f) ? 1u : 0u;
        if (has_fb[k]) {
            float op_fb01 = (float)fba * (1.0f / 127.0f);
            float nyq_taper = (dt_os[k] > 0.06f) ? fm_clampf((0.40f - dt_os[k]) / 0.34f, 0.14f, 1.0f) : 1.0f;
            fb_drv_k[k]  = 1.0f + 2.4f * op_fb01 + 1.4f * kfb_norm;
            fb_gain_k[k] = (self_fb_pm[k] + op_fb01 * 0.88f + kfb_norm * 0.55f) * nyq_taper;
        } else {
            fb_drv_k[k] = 1.0f;
            fb_gain_k[k] = 0.0f;
        }
        mod_taper_k[k] = (dt_os[k] > 0.08f) ? fm_clampf((0.42f - dt_os[k]) / 0.34f, 0.15f, 1.0f) : 1.0f;
        inv_dt_os[k] = 1.0f / dt_os[k];
        wt_ptr[k] = (wv >= 14u && wv < H8W_N && (wv < H8W_NOISE_LP || wv > H8W_NOISE_VELV))
                  ? h8_ext_wt[wv - 14u] : NULL;
        nyq_bl_k[k] = (dt_os[k] > 0.05f && (f->mode[k] & 7u) != H8M_FM)
                    ? fm_clampf((dt_os[k] - 0.05f) * 3.8f, 0.0f, 0.88f) : 0.0f;
    }

    float fade_f = 1.0f, fade_df = 0.0f;
    if (x->fade_pos < x->fade_len && x->fade_len > 0u) {
        float inv_fl = 1.0f / (float)x->fade_len;
        fade_f = (float)x->fade_pos * inv_fl;
        fade_df = inv_fl;
    }

    /* 6. Per-Sample 1x/2x Oversampled Synthesis + Stereo Dual Filter + Clean Headroom */
    FL_ALIGN16 float outg_l[H8_NOP];
    FL_ALIGN16 float outg_r[H8_NOP];
    FL_ALIGN16 float g_cur_a[H8_NOP];
    FL_ALIGN16 float dg_a[H8_NOP];
    FL_ALIGN16 float y_a[H8_NOP];
    FL_ALIGN16 float op_pre[H8_NOP][CTL * 2u];
    uint8_t is_pre[H8_NOP];
    uint32_t total_os = n * os_n;

    for (k = 0u; k < H8_NOP; k++) {
        outg_l[k] = has_stereo ? (outg_f[k] * pan_l[k]) : outg_f[k];
        outg_r[k] = has_stereo ? (outg_f[k] * pan_r[k]) : outg_f[k];
        g_cur_a[k] = g0_f[k];
        dg_a[k] = dg_f[k];
        y_a[k] = 0.0f;
        is_pre[k] = 0u;
    }

    /* Topological feedforward DAG SIMD pre-render (k = 7 down to 0) */
    for (k = H8_NOP; k-- > 0;) {
        if (!((act >> k) & 1u) || has_fb[k] || (f->mode[k] & 7u) != H8M_PM)
            continue;
        const int16_t *T = wt_ptr[k];
        if (!T && f->wave[k] != H8W_SINE)
            continue;
        int deps_ok = 1;
        for (uint32_t j = 0u; j < n_mod[k]; j++) {
            uint32_t q = src_mod[k][j];
            if (!(q > k && is_pre[q])) { deps_ok = 0; break; }
        }
        if (!deps_ok)
            continue;

        uint32_t ph_u = x->ph[k];
        uint32_t inc_u = inc_os_u32[k];
        float g_k = g0_f[k];
        float dg_k = dg_f[k];
        float nbl = nyq_bl_k[k];
        float mod_k = 0.48f * mod_taper_k[k];
        uint32_t idx = 0u;
        is_pre[k] = 1u;

        if (!T) {
            const float inv_u32 = 1.0f / 4294967296.0f;
            const float dt_s = (float)inc_u * inv_u32;
            float ph01 = (float)ph_u * inv_u32;
            for (; idx + 4u <= total_os; idx += 4u) {
                uint32_t i0 = (os_n == 2u) ? (idx >> 1) : idx;
                uint32_t i1 = (os_n == 2u) ? ((idx + 1u) >> 1) : (idx + 1u);
                uint32_t i2 = (os_n == 2u) ? ((idx + 2u) >> 1) : (idx + 2u);
                uint32_t i3 = (os_n == 2u) ? ((idx + 3u) >> 1) : (idx + 3u);
                FL_ALIGN16 float phs[4] = { ph01, ph01 + dt_s, ph01 + 2.0f * dt_s, ph01 + 3.0f * dt_s };
                fl_f32x4_t v_ph = fl_vload4(phs);
                if (n_mod[k] > 0u) {
                    fl_f32x4_t v_acc = fl_vsplat4(0.0f);
                    for (uint32_t j = 0u; j < n_mod[k]; j++) {
                        uint32_t q = src_mod[k][j];
                        v_acc = fl_vfma4(fl_vloadu4(&op_pre[q][idx]), fl_vsplat4(amt_f[k][j]), v_acc);
                    }
                    v_ph = fl_vfma4(v_acc, fl_vsplat4(mod_k), v_ph);
                }
                FL_ALIGN16 float gs[4] = { g_k + dg_k * (float)i0, g_k + dg_k * (float)i1,
                                           g_k + dg_k * (float)i2, g_k + dg_k * (float)i3 };
                fl_vstoreu4(&op_pre[k][idx], fl_vmul4(fl_vsin_turns4(v_ph), fl_vload4(gs)));
                ph01 += 4.0f * dt_s;
                if (ph01 >= 1.0f) ph01 -= fm_floorf(ph01);
            }
            for (; idx < total_os; idx++) {
                float acc = 0.0f;
                for (uint32_t j = 0u; j < n_mod[k]; j++)
                    acc += op_pre[src_mod[k][j]][idx] * amt_f[k][j];
                uint32_t ii = (os_n == 2u) ? (idx >> 1) : idx;
                op_pre[k][idx] = fm_sin_turns(ph01 + acc * mod_k) * (g_k + dg_k * (float)ii);
                ph01 += dt_s;
            }
        } else {
            const float inv_s15 = 1.0f / 32768.0f;
            const float inv_u32 = 1.0f / 4294967296.0f;
            uint32_t p_cur = ph_u;
            for (; idx + 4u <= total_os; idx += 4u) {
                uint32_t p0 = p_cur, p1 = p0 + inc_u, p2 = p1 + inc_u, p3 = p2 + inc_u;
                p_cur = p3 + inc_u;
                if (n_mod[k] > 0u) {
                    fl_f32x4_t v_acc = fl_vsplat4(0.0f);
                    for (uint32_t j = 0u; j < n_mod[k]; j++) {
                        uint32_t q = src_mod[k][j];
                        v_acc = fl_vfma4(fl_vloadu4(&op_pre[q][idx]), fl_vsplat4(amt_f[k][j]), v_acc);
                    }
                    FL_ALIGN16 float pm_off[4];
                    fl_vstore4(pm_off, fl_vmul4(v_acc, fl_vsplat4(mod_k * 4294967296.0f)));
                    p0 += (uint32_t)(int32_t)pm_off[0];
                    p1 += (uint32_t)(int32_t)pm_off[1];
                    p2 += (uint32_t)(int32_t)pm_off[2];
                    p3 += (uint32_t)(int32_t)pm_off[3];
                }
                uint32_t j0 = p0 >> 24, j1 = p1 >> 24, j2 = p2 >> 24, j3 = p3 >> 24;
                FL_ALIGN16 float a_v[4] = { (float)T[j0], (float)T[j1], (float)T[j2], (float)T[j3] };
                FL_ALIGN16 float b_v[4] = { (float)T[(j0 + 1u) & 255u], (float)T[(j1 + 1u) & 255u],
                                            (float)T[(j2 + 1u) & 255u], (float)T[(j3 + 1u) & 255u] };
                FL_ALIGN16 float mu_v[4] = { (float)((p0 >> 9) & 0x7FFFu) * inv_s15,
                                             (float)((p1 >> 9) & 0x7FFFu) * inv_s15,
                                             (float)((p2 >> 9) & 0x7FFFu) * inv_s15,
                                             (float)((p3 >> 9) & 0x7FFFu) * inv_s15 };
                fl_f32x4_t va = fl_vload4(a_v);
                fl_f32x4_t vw = fl_vmul4(fl_vfma4(fl_vsub4(fl_vload4(b_v), va), fl_vload4(mu_v), va),
                                         fl_vsplat4(inv_s15));
                if (nbl > 0.0f) {
                    FL_ALIGN16 float sph[4] = { (float)p0 * inv_u32, (float)p1 * inv_u32,
                                                (float)p2 * inv_u32, (float)p3 * inv_u32 };
                    fl_f32x4_t vs = fl_vsin_turns4(fl_vload4(sph));
                    vw = fl_vfma4(fl_vsplat4(nbl), fl_vsub4(vs, vw), vw);
                }
                uint32_t i0 = (os_n == 2u) ? (idx >> 1) : idx;
                uint32_t i1 = (os_n == 2u) ? ((idx + 1u) >> 1) : (idx + 1u);
                uint32_t i2 = (os_n == 2u) ? ((idx + 2u) >> 1) : (idx + 2u);
                uint32_t i3 = (os_n == 2u) ? ((idx + 3u) >> 1) : (idx + 3u);
                FL_ALIGN16 float gs[4] = { g_k + dg_k * (float)i0, g_k + dg_k * (float)i1,
                                           g_k + dg_k * (float)i2, g_k + dg_k * (float)i3 };
                fl_vstoreu4(&op_pre[k][idx], fl_vmul4(vw, fl_vload4(gs)));
            }
            for (; idx < total_os; idx++) {
                float acc = 0.0f;
                for (uint32_t j = 0u; j < n_mod[k]; j++)
                    acc += op_pre[src_mod[k][j]][idx] * amt_f[k][j];
                uint32_t pe = p_cur + (uint32_t)(int32_t)(acc * mod_k * 4294967296.0f);
                uint32_t jj0 = pe >> 24;
                uint32_t jj1 = (jj0 + 1u) & 255u;
                float mu = (float)((pe >> 9) & 0x7FFFu) * inv_s15;
                float a = (float)T[jj0];
                float w = (a + ((float)T[jj1] - a) * mu) * inv_s15;
                if (nbl > 0.0f) {
                    float s = fm_sin_turns((float)pe * inv_u32);
                    w += nbl * (s - w);
                }
                uint32_t ii = (os_n == 2u) ? (idx >> 1) : idx;
                op_pre[k][idx] = w * (g_k + dg_k * (float)ii);
                p_cur += inc_u;
            }
        }
        x->ph[k] = ph_u + inc_u * total_os;
    }

    int all_active_pre = 1;
    for (k = 0u; k < H8_NOP; k++) {
        if (((act >> k) & 1u) && !is_pre[k]) { all_active_pre = 0; break; }
    }
    (void)all_active_pre;

    const fl_f32x4_t v_ol0 = fl_vload4(&outg_l[0]);
    const fl_f32x4_t v_ol1 = fl_vload4(&outg_l[4]);
    const fl_f32x4_t v_or0 = fl_vload4(&outg_r[0]);
    const fl_f32x4_t v_or1 = fl_vload4(&outg_r[4]);
    const fl_f32x4_t v_dg0 = fl_vload4(&dg_a[0]);
    const fl_f32x4_t v_dg1 = fl_vload4(&dg_a[4]);
    const fl_f32x4_t v_y_lo = fl_vsplat4(-1.5f);
    const fl_f32x4_t v_y_hi = fl_vsplat4(1.5f);
    fl_f32x4_t v_g0 = fl_vload4(&g_cur_a[0]);
    fl_f32x4_t v_g1 = fl_vload4(&g_cur_a[4]);

    for (i = 0u; i < n; i++) {
        float lo_os_l[2] = {0.0f, 0.0f}, lo_os_r[2] = {0.0f, 0.0f};
        float hi_os_l[2] = {0.0f, 0.0f}, hi_os_r[2] = {0.0f, 0.0f};
        uint32_t os;

        if (i > 0u) {
            v_g0 = fl_vadd4(v_g0, v_dg0);
            v_g1 = fl_vadd4(v_g1, v_dg1);
            fl_vstore4(&g_cur_a[0], v_g0);
            fl_vstore4(&g_cur_a[4], v_g1);
        }

        for (os = 0u; os < os_n; os++) {
            uint32_t os_idx = i * os_n + os;

            for (k = H8_NOP; k-- > 0;) {
                if (!((act >> k) & 1u)) {
                    y_a[k] = 0.0f;
                    continue;
                }
                if (is_pre[k]) {
                    y_a[k] = op_pre[k][os_idx];
                    continue;
                }
                uint32_t ph_u = x->ph[k];
                uint32_t md = f->mode[k] & 7u;
                float acc = 0.0f;
                float sb = 0.0f;
                float dt_eval = dt_os[k];
                uint32_t ph_eval = ph_u;
                uint32_t j;

                for (j = 0u; j < n_mod[k]; j++) {
                    uint32_t q = src_mod[k][j];
                    float in_q = (q > k) ? y_a[q] : x->y1_f[q];
                    acc += in_q * amt_f[k][j];
                }

                /* ADAA2 Per-Op Self-Feedback + Kernel Cross-Feedback */
                if (has_fb[k]) {
                    float self_s = 0.5f * (x->y1_f[k] + x->y2_f[k]);
                    float fb_raw = self_s;
                    if (kfb_norm > 0.0f)
                        fb_raw = 0.75f * self_s + 0.25f * x->y1_f[k ^ 1u];
                    acc += fm_tanh_adaa2(fb_raw * fb_drv_k[k], &x->fb_adaa[k]) * fb_gain_k[k];
                }

                if (md == H8M_FM) {
                    float dt_inst = fm_clampf(dt_os[k] * (1.0f + acc * 1.15f * mod_taper_k[k]), -0.45f, 0.45f);
                    dt_eval = fm_fabsf(dt_inst);
                    x->ph[k] = ph_u + (uint32_t)(int32_t)(dt_inst * 4294967296.0f);
                } else if (md == H8M_SYNC) {
                    uint32_t m_q = n_mod[k] ? src_mod[k][0] : k;
                    float m_sig = (m_q > k) ? y_a[m_q] : x->y1_f[m_q];
                    if (n_mod[k] && m_sig >= 0.0f && x->sync_prev[k] < 0.0f) {
                        float denom = m_sig - x->sync_prev[k];
                        float frac = (denom > 1e-6f) ? fm_clampf(m_sig / denom, 0.0f, 1.0f) : 0.0f;
                        float rem = 1.0f - frac;
                        float ph_aft = dt_os[k] * frac;
                        float ph01 = (float)ph_u * (1.0f / 4294967296.0f);
                        uint32_t ph_bef_u = (uint32_t)(h8_wrap01_f32(ph01 - ph_aft) * 4294967296.0f);
                        float step = h8_wave_eval_f32(f->wave[k], 0u, dt_os[k], band_s[k], &x->rnd, &x->n_lp[k])
                                   - h8_wave_eval_f32(f->wave[k], ph_bef_u, dt_os[k], band_s[k], &x->rnd, &x->n_lp[k]);
                        sb = -0.5f * step * (rem * rem);
                        ph_u = (uint32_t)(ph_aft * 4294967296.0f);
                        ph_eval = ph_u;
                    }
                    x->sync_prev[k] = m_sig;
                    x->ph[k] = ph_u + inc_os_u32[k];
                } else if (md >= H8M_PW && md <= H8M_PD3) {
                    float ph01 = (float)ph_u * (1.0f / 4294967296.0f);
                    ph_eval = (uint32_t)(h8_warp_phase_f32(md, ph01, acc, pw_eff, dt_os[k], inv_dt_os[k]) * 4294967296.0f);
                    x->ph[k] = ph_u + inc_os_u32[k];
                } else {
                    ph_eval = ph_u + (uint32_t)(int32_t)(acc * (0.48f * 4294967296.0f) * mod_taper_k[k]);
                    x->ph[k] = ph_u + inc_os_u32[k];
                }

                float w;
                const int16_t *T = wt_ptr[k];
                if (T && md != H8M_FM) {
                    uint32_t i0 = ph_eval >> 24;
                    uint32_t i1 = (i0 + 1u) & 255u;
                    float mu = (float)((ph_eval >> 9) & 0x7FFFu) * (1.0f / 32768.0f);
                    float a = (float)T[i0];
                    w = (a + ((float)T[i1] - a) * mu) * (1.0f / 32768.0f);
                    if (nyq_bl_k[k] > 0.0f) {
                        float s = fm_sin_pi((float)(int32_t)ph_eval * (FM_TWO_PI * (1.0f / 4294967296.0f)));
                        w += nyq_bl_k[k] * (s - w);
                    }
                } else if (f->wave[k] == H8W_SINE) {
                    w = fm_sin_pi((float)(int32_t)ph_eval * (FM_TWO_PI * (1.0f / 4294967296.0f)));
                } else {
                    w = h8_wave_eval_f32(f->wave[k], ph_eval, dt_eval, band_s[k], &x->rnd, &x->n_lp[k]);
                }
#ifdef UNLEASHED_UL_WAVESCAN_H
                if (h8_ws_on && md != H8M_FM) {
                    float w0 = h8_wave_eval_f32((uint8_t)(h8_ws0 % H8W_N), ph_eval, dt_eval, band_s[k], &x->rnd, &x->n_lp[k]);
                    float w1 = h8_wave_eval_f32((uint8_t)(h8_ws1 % H8W_N), ph_eval, dt_eval, band_s[k], &x->rnd, &x->n_lp[k]);
                    w = w0 + h8_wmu * (w1 - w0);
                }
#endif
                if (sb != 0.0f)
                    w = fm_clampf(w + sb, -1.0f, 1.0f);

                y_a[k] = w * g_cur_a[k];
            }

            /* 4-lane SIMD state shift + clamp and stereo carrier reductions */
            fl_f32x4_t vy0 = fl_vload4(&y_a[0]);
            fl_f32x4_t vy1 = fl_vload4(&y_a[4]);
            fl_vstoreu4(&x->y2_f[0], fl_vloadu4(&x->y1_f[0]));
            fl_vstoreu4(&x->y2_f[4], fl_vloadu4(&x->y1_f[4]));
            fl_vstoreu4(&x->y1_f[0], fl_vclamp4(vy0, v_y_lo, v_y_hi));
            fl_vstoreu4(&x->y1_f[4], fl_vclamp4(vy1, v_y_lo, v_y_hi));

            float ll = fl_vhsum4(fl_vmul4(vy0, v_ol0));
            float hl = fl_vhsum4(fl_vmul4(vy1, v_ol1));

            if (flt_route == H8_FLT_SPLIT_OP_03_47) {
                lo_os_l[os] = ll;
                hi_os_l[os] = hl;
                if (has_stereo) {
                    lo_os_r[os] = fl_vhsum4(fl_vmul4(vy0, v_or0));
                    hi_os_r[os] = fl_vhsum4(fl_vmul4(vy1, v_or1));
                } else {
                    lo_os_r[os] = ll;
                    hi_os_r[os] = hl;
                }
            } else {
                lo_os_l[os] = ll + hl;
                if (has_stereo) {
                    lo_os_r[os] = fl_vhsum4(fl_vmul4(vy0, v_or0)) + fl_vhsum4(fl_vmul4(vy1, v_or1));
                } else {
                    lo_os_r[os] = lo_os_l[os];
                }
            }
        }

        float sig_l = (os_n == 2u ? dsp_hiir_2x_down(&x->hiir, lo_os_l[0], lo_os_l[1]) : lo_os_l[0]) * gain_f;
        float out_s_l, out_s_r;

        if (!has_stereo && flt_route != H8_FLT_SPLIT_OP_03_47) {
            float f1_l = h8_flt1_run_ch(&flt1_c, sig_l, &x->svf1_ic1_l, &x->svf1_ic2_l,
                                        &x->svf2_ic1_l, &x->svf2_ic2_l, x->comb_l, x->comb_w);
            if (flt_route == H8_FLT_PARALLEL && flt2_mode != H8_FLT2_BYPASS) {
                float f2_l = h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                   f2_drv, f2_comp, sig_l, x->flt2_s_l, &x->flt2_adaa_l);
                out_s_l = (1.0f - flt_mix01) * f1_l + flt_mix01 * f2_l;
            } else if (flt_route == H8_FLT_SERIES && flt2_mode != H8_FLT2_BYPASS) {
                float f2_l = h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                   f2_drv, f2_comp, f1_l, x->flt2_s_l, &x->flt2_adaa_l);
                out_s_l = f1_l + (f2_l - f1_l) * flt_mix01;
            } else {
                out_s_l = f1_l;
            }
            x->comb_w = (uint8_t)((x->comb_w + 1u) & (H8_COMB_LEN - 1u));
            float dc_l = out_s_l - x->dc_x_l + 0.997f * x->dc_y_l;
            x->dc_x_l = out_s_l; x->dc_y_l = fm_flush(dc_l);
            float amp_cur = (amp0 + d_amp * (float)i) * vfs_scale * lfo_amp_mul;
            float yl = h8_soft_knee_f32(dc_l * amp_cur, 0.72f) * fade_f;
            out_l[i] += yl;
            out_r[i] += yl;
            if (fade_df > 0.0f) {
                fade_f += fade_df;
                if (fade_f >= 1.0f) { fade_f = 1.0f; fade_df = 0.0f; }
            }
        } else {
            float sig_r = (os_n == 2u ? dsp_hiir_2x_down(&x->hiir_r, lo_os_r[0], lo_os_r[1]) : lo_os_r[0]) * gain_f;
            if (flt_route == H8_FLT_SPLIT_OP_03_47) {
                float hi_l = (os_n == 2u ? dsp_hiir_2x_down(&x->hiir_hi_l, hi_os_l[0], hi_os_l[1]) : hi_os_l[0]) * gain_f;
                float hi_r = (os_n == 2u ? dsp_hiir_2x_down(&x->hiir_hi_r, hi_os_r[0], hi_os_r[1]) : hi_os_r[0]) * gain_f;
                float f1_l = h8_flt1_run_ch(&flt1_c, sig_l, &x->svf1_ic1_l, &x->svf1_ic2_l,
                                            &x->svf2_ic1_l, &x->svf2_ic2_l, x->comb_l, x->comb_w);
                float f1_r = h8_flt1_run_ch(&flt1_c, sig_r, &x->svf1_ic1_r, &x->svf1_ic2_r,
                                            &x->svf2_ic1_r, &x->svf2_ic2_r, x->comb_r, x->comb_w);
                float f2_l = h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                   f2_drv, f2_comp, hi_l, x->flt2_s_l, &x->flt2_adaa_l);
                float f2_r = h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                   f2_drv, f2_comp, hi_r, x->flt2_s_r, &x->flt2_adaa_r);
                float m_sp = (cfg->flt_mix == 0u) ? 0.5f : flt_mix01;
                out_s_l = 2.0f * ((1.0f - m_sp) * f1_l + m_sp * f2_l);
                out_s_r = 2.0f * ((1.0f - m_sp) * f1_r + m_sp * f2_r);
            } else if (flt_route == H8_FLT_PARALLEL && flt2_mode != H8_FLT2_BYPASS) {
                float f1_l = h8_flt1_run_ch(&flt1_c, sig_l, &x->svf1_ic1_l, &x->svf1_ic2_l,
                                            &x->svf2_ic1_l, &x->svf2_ic2_l, x->comb_l, x->comb_w);
                float f1_r = h8_flt1_run_ch(&flt1_c, sig_r, &x->svf1_ic1_r, &x->svf1_ic2_r,
                                            &x->svf2_ic1_r, &x->svf2_ic2_r, x->comb_r, x->comb_w);
                float f2_l = h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                   f2_drv, f2_comp, sig_l, x->flt2_s_l, &x->flt2_adaa_l);
                float f2_r = h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                   f2_drv, f2_comp, sig_r, x->flt2_s_r, &x->flt2_adaa_r);
                out_s_l = (1.0f - flt_mix01) * f1_l + flt_mix01 * f2_l;
                out_s_r = (1.0f - flt_mix01) * f1_r + flt_mix01 * f2_r;
            } else {
                float f1_l = h8_flt1_run_ch(&flt1_c, sig_l, &x->svf1_ic1_l, &x->svf1_ic2_l,
                                            &x->svf2_ic1_l, &x->svf2_ic2_l, x->comb_l, x->comb_w);
                float f1_r = h8_flt1_run_ch(&flt1_c, sig_r, &x->svf1_ic1_r, &x->svf1_ic2_r,
                                            &x->svf2_ic1_r, &x->svf2_ic2_r, x->comb_r, x->comb_w);
                if (flt_route == H8_FLT_SERIES && flt2_mode != H8_FLT2_BYPASS) {
                    float f2_l = h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                       f2_drv, f2_comp, f1_l, x->flt2_s_l, &x->flt2_adaa_l);
                    float f2_r = h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                       f2_drv, f2_comp, f1_r, x->flt2_s_r, &x->flt2_adaa_r);
                    out_s_l = f1_l + (f2_l - f1_l) * flt_mix01;
                    out_s_r = f1_r + (f2_r - f1_r) * flt_mix01;
                } else {
                    out_s_l = f1_l;
                    out_s_r = f1_r;
                }
            }
            x->comb_w = (uint8_t)((x->comb_w + 1u) & (H8_COMB_LEN - 1u));

            /* 18 Hz Stereo DC Blocker */
            float dc_l = out_s_l - x->dc_x_l + 0.997f * x->dc_y_l;
            x->dc_x_l = out_s_l; x->dc_y_l = fm_flush(dc_l);
            float dc_r = out_s_r - x->dc_x_r + 0.997f * x->dc_y_r;
            x->dc_x_r = out_s_r; x->dc_y_r = fm_flush(dc_r);

            float amp_cur = (amp0 + d_amp * (float)i) * vfs_scale * lfo_amp_mul;
            float yl = h8_soft_knee_f32(dc_l * amp_cur, 0.72f) * fade_f;
            float yr = h8_soft_knee_f32(dc_r * amp_cur, 0.72f) * fade_f;
            out_l[i] += yl;
            out_r[i] += yr;
            if (fade_df > 0.0f) {
                fade_f += fade_df;
                if (fade_f >= 1.0f) { fade_f = 1.0f; fade_df = 0.0f; }
            }
        }
    }
    if (x->fade_pos < x->fade_len) {
        uint32_t np_pos = (uint32_t)x->fade_pos + n;
        x->fade_pos = (np_pos > x->fade_len) ? x->fade_len : (uint16_t)np_pos;
    }
    fl_audio_ftz_leave(ftz);
}

#endif /* !__PI32V2__ */

/* ============================================================================
 * ED_CRV Op 90 Handler (ready for coordinator wiring in editor_crv.c)
 *   subop 0: get_v2_summary   [90, 0, trk]
 *   subop 1: set_dual_flt     [90, 1, trk, f1_m, f1_c, f1_r, f1_e, f2_m, f2_c, f2_r, f2_d, f2_e, rte, mix]
 *   subop 2: set_grp_env      [90, 2, trk, idx(0..4), delay, atk, hold, dec, sus, rel, amt(+64), dst, vel_sens]
 *   subop 3: set_lfo          [90, 3, trk, idx(0..2 or 3=step8), ...]
 *   subop 4: set_op_ext       [90, 4, trk, op(0..7), wave(0..95), kbd_scale(+64), fb_amt, pan]
 * ============================================================================ */
static void h8_crv_ensure_loaded(uint32_t ti)
{
    if (h8_preset_seen[ti] == 0 && !ul_h8_cfg[ti].active_custom) {
        int16_t s = (int16_t)clamp(trk[ti].p[P_E0], 0, (int32_t)H8_NPRESET - 1);
        h8_load_preset(ti, (uint32_t)s);
        h8_preset_seen[ti] = (int16_t)(s + 1);
        h8_eff[ti].ok = 0u;
    }
}

static int hyper8_crv_handle(const uint8_t *a, uint32_t n, void (*emit_b)(uint8_t))
{
    if (!a || n < 2u || a[0] != 90u)
        return 0;
    uint32_t sub = a[1];
    uint32_t ti = (n >= 3u ? (uint32_t)a[2] : (uint32_t)song.sel) % NTRK;
    ul_h8_trk_t *hc = &ul_h8_cfg[ti];
    h8_crv_ensure_loaded(ti);

    switch (sub) {
    case 0u: /* get_v2_summary */
        if (emit_b) {
            emit_b(90u);
            emit_b(0u);
            emit_b((uint8_t)(ti & 127u));
            emit_b((uint8_t)(H8W_N & 127u));
            emit_b((uint8_t)(H8F_N & 127u));
            emit_b((uint8_t)(H8_NPRESET & 127u));
            emit_b((uint8_t)(hc->flt_mode % H8F_N));
            emit_b((uint8_t)(hc->flt_cut & 127u));
            emit_b((uint8_t)(hc->flt_res & 127u));
            emit_b((uint8_t)(hc->flt_env & 127u));
            emit_b((uint8_t)(hc->flt2_mode % H8_FLT2_N));
            emit_b((uint8_t)(hc->flt2_cut & 127u));
            emit_b((uint8_t)(hc->flt2_res & 127u));
            emit_b((uint8_t)(hc->flt2_drive & 127u));
            emit_b((uint8_t)(hc->flt2_env & 127u));
            emit_b((uint8_t)(hc->flt_route % H8_FLT_ROUTE_N));
            emit_b((uint8_t)(hc->flt_mix & 127u));
        }
        return 1;
    case 1u: /* set_dual_flt */
        if (n >= 4u)  hc->flt_mode   = (uint8_t)(a[3] % H8F_N);
        if (n >= 5u)  hc->flt_cut    = (uint8_t)clamp(a[4], 0, 127);
        if (n >= 6u)  hc->flt_res    = (uint8_t)clamp(a[5], 0, 127);
        if (n >= 7u)  hc->flt_env    = (uint8_t)clamp(a[6], 0, 127);
        if (n >= 8u)  hc->flt2_mode  = (uint8_t)(a[7] % H8_FLT2_N);
        if (n >= 9u)  hc->flt2_cut   = (uint8_t)clamp(a[8], 0, 127);
        if (n >= 10u) hc->flt2_res   = (uint8_t)clamp(a[9], 0, 127);
        if (n >= 11u) hc->flt2_drive = (uint8_t)clamp(a[10], 0, 127);
        if (n >= 12u) hc->flt2_env   = (uint8_t)clamp(a[11], 0, 127);
        if (n >= 13u) hc->flt_route  = (uint8_t)(a[12] % H8_FLT_ROUTE_N);
        if (n >= 14u) hc->flt_mix    = (uint8_t)clamp(a[13], 0, 127);
        h8_eff[ti].ok = 0u;
        if (emit_b) {
            emit_b(90u);
            emit_b(1u);
            emit_b((uint8_t)(ti & 127u));
            emit_b((uint8_t)(hc->flt_mode % H8F_N));
            emit_b((uint8_t)(hc->flt2_mode % H8_FLT2_N));
            emit_b((uint8_t)(hc->flt_route % H8_FLT_ROUTE_N));
            emit_b((uint8_t)(hc->flt_mix & 127u));
        }
        return 1;
    case 2u: { /* set_grp_env(idx 0..4) */
        if (n < 4u) return 0;
        uint32_t idx = a[3] % H8_GRP_ENV_N;
        h8_grp_env_t *ge = &hc->grp_env[idx];
        if (n >= 5u)  ge->delay    = (uint8_t)clamp(a[4], 0, 127);
        if (n >= 6u)  ge->atk      = (uint8_t)clamp(a[5], 0, 127);
        if (n >= 7u)  ge->hold     = (uint8_t)clamp(a[6], 0, 127);
        if (n >= 8u)  ge->dec      = (uint8_t)clamp(a[7], 0, 127);
        if (n >= 9u)  ge->sus      = (uint8_t)clamp(a[8], 0, 127);
        if (n >= 10u) ge->rel      = (uint8_t)clamp(a[9], 0, 127);
        if (n >= 11u) ge->amt      = (int8_t)clamp((int32_t)a[10] - 64, -64, 63);
        if (n >= 12u) ge->dst      = (uint8_t)(a[11] % H8G_DST_N);
        if (n >= 13u) ge->vel_sens = (uint8_t)clamp(a[12], 0, 127);
        h8_eff[ti].ok = 0u;
        if (emit_b) {
            emit_b(90u);
            emit_b(2u);
            emit_b((uint8_t)(ti & 127u));
            emit_b((uint8_t)idx);
            emit_b((uint8_t)(ge->dst & 127u));
            emit_b((uint8_t)((int32_t)ge->amt + 64));
        }
        return 1;
    }
    case 3u: { /* set_lfo(idx 0..2 / 3=step8) */
        if (n < 4u) return 0;
        uint32_t idx = a[3];
        if (idx == 3u) {
            uint32_t s;
            if (n == 6u) {
                hc->lfo3_step[a[4] % H8_LFO_STEPS] = (int8_t)clamp((int32_t)a[5] - 64, -64, 63);
            } else {
                for (s = 0u; s < H8_LFO_STEPS && (4u + s) < n; s++)
                    hc->lfo3_step[s] = (int8_t)clamp((int32_t)a[4u + s] - 64, -64, 63);
            }
        } else {
            uint32_t li = idx % H8_LFO_N;
            h8_lfo_t *lf = &hc->lfo[li];
            if (n >= 5u)  lf->shape      = (uint8_t)(a[4] % H8L_SHAPE_N);
            if (n >= 6u)  lf->rate       = (uint8_t)clamp(a[5], 0, 127);
            if (n >= 7u)  lf->depth      = (int8_t)clamp((int32_t)a[6] - 64, -64, 63);
            if (n >= 8u)  lf->dst        = (uint8_t)(a[7] % H8L_DST_N);
            if (n >= 9u)  lf->phase_mode = a[8] ? 1u : 0u;
            if (n >= 10u) lf->fade_in    = (uint8_t)clamp(a[9], 0, 127);
            if (n >= 18u) {
                uint32_t s;
                for (s = 0u; s < H8_LFO_STEPS; s++)
                    hc->lfo3_step[s] = (int8_t)clamp((int32_t)a[10u + s] - 64, -64, 63);
            }
        }
        h8_eff[ti].ok = 0u;
        if (emit_b) {
            emit_b(90u);
            emit_b(3u);
            emit_b((uint8_t)(ti & 127u));
            emit_b((uint8_t)(idx & 127u));
            emit_b(1u);
        }
        return 1;
    }
    case 4u: { /* set_op_ext(op 0..7: wave, kbd_scale, fb_amt, pan) */
        if (n < 4u) return 0;
        uint32_t oi = a[3] % H8_NOP;
        h8_op_t *op = &hc->op[oi];
        if (n >= 5u) op->wave      = (uint8_t)(a[4] % H8W_N);
        if (n >= 6u) op->kbd_scale = (int8_t)clamp((int32_t)a[5] - 64, -64, 63);
        if (n >= 7u) op->fb_amt    = (uint8_t)clamp(a[6], 0, 127);
        if (n >= 8u) {
            op->pan = (uint8_t)clamp(a[7], 0, 127);
            hc->v2_flags |= 1u;
        }
        h8_eff[ti].ok = 0u;
        if (emit_b) {
            emit_b(90u);
            emit_b(4u);
            emit_b((uint8_t)(ti & 127u));
            emit_b((uint8_t)oi);
            emit_b((uint8_t)(op->wave % H8W_N));
            emit_b((uint8_t)(op->fb_amt & 127u));
            emit_b((uint8_t)(op->pan & 127u));
        }
        return 1;
    }
    default:
        return 0;
    }
}

#define H8P(nm, idx, mrp, mod, fb, pw, elv, etm, dtn, mono) \
    {nm, {idx, mrp, mod, fb, pw, elv, etm, dtn}, {0, 0, 127, 24}, 0, mono, FX(0, 18, 20, 42)}
#define H8PFX(nm, idx, mrp, mod, fb, pw, elv, etm, dtn, mono, fx_, pt) \
    {nm, {idx, mrp, mod, fb, pw, elv, etm, dtn}, {0, 0, 127, 24}, 0, mono, fx_, PAT(pt)}

static const preset_t HYPER8_PRESETS[] = {
    H8P("HYPER8 INIT",    0,   0, 64, 10, 64,   0,   0,  0, 0),
    H8P("PULSE WIDTH MORPH",   1,  42, 74, 14, 86,   0,   0, 14, 0),
    H8P("HARD EDGE SYNC",   2,  18, 82, 18, 72,   6,   0,  8, 1),
    H8P("PHASE DIST BRASS",   3,  26, 70,  8, 80,   4,   4, 18, 0),
    H8P("CRYSTAL 8-OP",  4,   0, 74,  4, 76,   0,  10, 12, 0),
    H8P("NEBULA PAD",  5,  64, 64,  8, 92,  -4,  18, 24, 0),
    H8P("SUB MONO",   6,   8, 68, 12, 68,  10, -10,  6, 1),
    H8P("STAR LATTICE",  7,  52, 72, 12, 82,   0,   8, 16, 0),
    H8P("GLASS EP 8-OP",  8,   8, 60,  2, 58,   0,   0,  8, 0),
    H8P("DRAWBARS",   9,   0, 32,  0, 64,   0,   0,  4, 0),
    H8PFX("DYNO TINE", 10,  0, 66,  6, 64,   0,   4, 10, 0, FX(0, 32, 20, 38), 6),
    H8PFX("CLAVINET 8-OP", 11, 12, 74, 14, 46,   4,  -6,  4, 0, FX(4,  0, 12, 18), 6),
    H8PFX("SLAP FM 8-OP", 12,  8, 78, 16, 64,   8,  -8,  6, 1, FX(4,  0,  8, 12), 2),
    H8PFX("ACID FM 8-OP", 13, 16, 84, 22, 88,  10, -12,  4, 1, FX(6,  0, 14, 16), 1),
    H8PFX("REESE 8-OP BASS",  14, 10, 68, 12, 74,   4,   6, 26, 0, FX(4, 24, 16, 28), 8),
    H8PFX("TUBULAR BELL 8-OP", 15,  0, 78,  6, 64,   0,  12,  8, 0, FX(0, 18, 28, 56), 7),
    H8PFX("MARIMBA 8-OP", 16,  0, 68,  4, 64,   0,  -4,  4, 0, FX(0, 12, 22, 34), 7),
    H8PFX("DX BRASS 8-OP", 17, 14, 72, 10, 68,   2,   4, 18, 0, FX(0, 26, 18, 36), 6),
    H8PFX("FM8 LEAD",  18, 12, 82, 18, 76,   6,   0, 12, 1, FX(4, 16, 28, 34), 4),
    H8PFX("KOTO PLUCK 8-OP", 19,  0, 76, 10, 72,   2,  -4,  6, 0, FX(0, 14, 26, 38), 3),
    H8PFX("CHOIR 8-OP", 20, 10, 62,  4, 78,  -4,  16, 22, 0, FX(0, 36, 24, 62), 5),
    H8PFX("SHIMMER TX 8-OP", 21, 28, 74,  8, 84,   0,  20, 24, 0, FX(0, 34, 42, 68), 5),
    H8PFX("POLY BRASS 8-OP",22, 20, 68,  8, 72,   2,   4, 18, 0, FX(0, 28, 18, 38), 6),
    H8PFX("DX BELLS 8-OP",23, 12, 76,  4, 68,   0,  10, 10, 0, FX(0, 20, 30, 54), 7),
    H8PFX("FLUTE 8-OP", 24,  6, 56,  4, 64,   0,   2,  8, 1, FX(0, 24, 30, 48), 4),
    H8PFX("GLASS PAD 8-OP",25, 48, 66,  8, 86,  -2,  16, 22, 0, FX(0, 36, 30, 60), 5),
    H8PFX("WOOD PERC 8-OP",26,  6, 72,  4, 64,   2,  -6,  6, 0, FX(0, 12, 22, 32), 7),
    H8PFX("AIR CHOIR 8-OP",27, 16, 66,  6, 80,  -2,  14, 20, 0, FX(0, 38, 26, 64), 5),
    H8PFX("METAL INDUST 8-OP",28, 24, 82, 20, 84,   6,   0, 22, 0, FX(6, 18, 28, 44), 8),
    H8PFX("WARM KEYS 8-OP",29,  8, 62,  6, 66,   0,   2, 12, 0, FX(0, 26, 20, 36), 6),
    H8PFX("DONK SUB 8-OP", 30,  4, 76, 10, 64,   8,  -8,  4, 1, FX(4,  0,  8, 12), 2),
    H8PFX("STEEL DRUM 8-OP",31, 10, 74,  8, 68,   0,   4, 12, 0, FX(0, 18, 24, 40), 7),
    /* +16 HYPER8 v2 Presets (32..47) */
    H8PFX("LUSH GLASS",32, 18, 66,  6, 74,   0,  12, 16, 0, FX(0, 32, 34, 62), 5),
    H8PFX("JADE PLUCK",33,  8, 72,  8, 70,   0,  -4,  8, 0, FX(0, 14, 28, 44), 3),
    H8PFX("OBX HYBRID",34, 16, 68,  8, 72,   2,   4, 18, 0, FX(0, 26, 18, 38), 6),
    H8PFX("FORMANT VOCAL",35, 14, 60,  4, 76,  -2,  14, 20, 0, FX(0, 34, 28, 58), 5),
    H8PFX("STEP PULSE",36, 12, 74, 10, 68,   4,  -4, 12, 0, FX(0, 16, 28, 32), 13),
    H8PFX("TINE GRAND",37,  6, 64,  4, 62,   0,   2, 10, 0, FX(0, 28, 20, 36), 6),
    H8PFX("BOWED CELLO",38, 12, 66,  8, 70,   0,  10, 12, 0, FX(0, 22, 24, 48), 5),
    H8PFX("SUB CATHEDRAL",39,  4, 58,  6, 66,   6,  -4,  6, 1, FX(0, 12, 12, 26), 8),
    H8PFX("MARIMBA STRINGS",40,  0, 66,  4, 72,   0,   4, 12, 0, FX(0, 20, 26, 46), 7),
    H8PFX("CRYSTAL ARP",41, 10, 72,  6, 70,   0,   6, 14, 0, FX(0, 24, 34, 52), 13),
    H8PFX("WARM ANALOG 8-OP",42, 20, 58,  6, 74,  -2,  14, 20, 0, FX(0, 34, 24, 54), 5),
    H8PFX("HARP WIND", 43,  6, 64,  4, 68,   0,   2, 10, 0, FX(0, 18, 30, 50), 3),
    H8PFX("VOX MORPH 8-OP",44, 24, 62,  6, 76,  -2,  16, 22, 0, FX(0, 36, 28, 62), 5),
    H8PFX("CLARINET 8-OP",45,  8, 60,  4, 66,   0,   2,  8, 1, FX(0, 18, 22, 38), 4),
    H8PFX("SYNC LEVA", 46, 16, 78, 14, 72,   4,   0, 10, 1, FX(2, 14, 26, 32), 4),
    H8PFX("AMBIENT DRIFT",47, 36, 62,  6, 80,  -2,  18, 24, 0, FX(0, 38, 40, 70), 5),
    /* +8 ASM Leviasynth Archetype Presets (48..55) */
    H8PFX("HYBRID BASS 8", 48, 12, 88, 26, 76,  8, -10,  8, 1, FX(6,  0, 10, 14), 2),
    H8PFX("FM BELL TINE",  49,  8, 76,  6, 64,  0,   4, 12, 0, FX(0, 26, 26, 46), 6),
    H8PFX("CLAVINET SYNC", 50, 16, 86, 20, 48,  4,  -8,  6, 0, FX(6, 12, 14, 20), 6),
    H8PFX("KARP PLUCK 8",  51, 10, 74,  8, 66,  0,  -6,  8, 0, FX(0, 14, 26, 42), 3),
    H8PFX("FORMANT LEAD",  52, 20, 84, 18, 72,  4,   2, 10, 1, FX(4, 22, 28, 40), 4),
    H8PFX("VECTOR CHORD",  53, 48, 72, 10, 88, -2,  16, 22, 0, FX(0, 36, 32, 64), 5),
    H8PFX("SPECTRAL BRASS",54, 24, 78, 12, 74,  2,   6, 18, 0, FX(0, 28, 20, 42), 6),
    H8PFX("CHAOS KERNEL FX",55,44, 94, 34, 82,  6,   0, 26, 0, FX(12, 24, 36, 58), 13),
    /* +32 Lote 2 Presets (56..87): ASM Leviasynth Archetypes + 8 World Instruments */
    H8PFX("LEVIA MORPH PAD",56,38, 70,  8, 82, -2,  16, 22, 0, FX(0, 36, 32, 64), 5),
    H8PFX("PHASE WAVEFOLD", 57,22, 80, 14, 74,  4,   2, 10, 1, FX(2, 18, 24, 36), 4),
    H8PFX("KERNEL VECTOR",  58,44, 72,  8, 86, -2,  16, 20, 0, FX(0, 34, 30, 62), 5),
    H8PFX("SPECTRAL HYDRA", 59,30, 68, 10, 78, -2,  14, 18, 0, FX(0, 32, 34, 60), 5),
    H8PFX("SUBWAVE PUNCH",  60, 8, 76, 14, 68,  6,  -8,  6, 1, FX(4,  0,  8, 12), 2),
    H8PFX("NEURO REESE 8",  61,12, 74, 14, 76,  4,   4, 24, 0, FX(4, 22, 14, 26), 8),
    H8PFX("RUBBER PLUCK BS",62, 6, 80, 12, 72,  8, -10,  4, 1, FX(2,  0, 10, 14), 1),
    H8PFX("BOWED UPRIGHT 8",63, 4, 64,  6, 66,  2,  -2,  6, 1, FX(0,  8, 14, 28), 2),
    H8PFX("INDUSTRIAL SYNC",64,16, 86, 20, 78,  6,   0, 12, 1, FX(6, 14, 26, 32), 4),
    H8PFX("CYBER SHRED LD", 65,14, 82, 16, 74,  6,  -2, 10, 1, FX(6, 12, 24, 30), 4),
    H8PFX("SILK HORN LEAD", 66,12, 66,  8, 70,  2,   4, 12, 1, FX(0, 24, 22, 40), 4),
    H8PFX("RAZOR POLY LEAD",67,18, 72, 10, 76,  2,   2, 20, 0, FX(2, 28, 26, 42), 6),
    H8PFX("CRYSTAL CELESTA",68, 6, 68,  4, 66,  0,   8, 10, 0, FX(0, 20, 30, 56), 7),
    H8PFX("WURLI BARK 8-OP",69, 8, 68,  6, 66,  0,   2,  8, 0, FX(2, 26, 18, 36), 6),
    H8PFX("GOSPEL B3 PERC", 70, 4, 44,  2, 64,  0,   0,  6, 0, FX(2, 32, 14, 34), 6),
    H8PFX("HARPSICHORD 8",  71, 8, 74,  8, 48,  2,  -6,  8, 0, FX(0, 14, 22, 38), 3),
    H8PFX("SOLARIS DRIFT",  72,28, 64,  6, 80, -2,  18, 22, 0, FX(0, 38, 34, 68), 5),
    H8PFX("ICE CATHEDRAL",  73,20, 64,  6, 78, -2,  16, 20, 0, FX(0, 34, 36, 70), 5),
    H8PFX("VELVET HORIZON", 74,24, 58,  6, 74, -2,  14, 20, 0, FX(0, 36, 26, 58), 5),
    H8PFX("DARK ABYSS PAD", 75,32, 74, 14, 78, -2,  16, 18, 0, FX(0, 30, 38, 66), 5),
    H8PFX("STEP8 POLY ARP", 76,12, 74, 10, 68,  2,  -2, 12, 0, FX(0, 22, 32, 40), 13),
    H8PFX("STEP8 BASS GATE",77,10, 78, 16, 74,  6,  -6,  8, 1, FX(4, 12, 22, 24), 1),
    H8PFX("STEP8 CHIME SEQ",78, 8, 70,  6, 68,  0,   4, 12, 0, FX(0, 24, 34, 48), 13),
    H8PFX("QUANTUM MATRIX", 79,36, 86, 22, 76,  4,   2, 20, 0, FX(4, 24, 36, 56), 13),
    H8PFX("SHAKUHACHI WIND",80, 6, 58,  4, 64,  0,   2,  8, 1, FX(0, 16, 28, 52), 4),
    H8PFX("KORA HARP 8-OP", 81, 6, 68,  6, 66,  0,  -2,  8, 0, FX(0, 16, 26, 44), 3),
    H8PFX("BALAFON GOURD",  82, 4, 68,  6, 64,  0,  -4,  6, 0, FX(0, 12, 22, 36), 7),
    H8PFX("SITAR JAWARI 8", 83,10, 78, 12, 74,  2,   0, 12, 0, FX(0, 18, 28, 46), 3),
    H8PFX("TANPURA DRONE",  84,26, 68,  8, 76, -2,  14, 14, 0, FX(0, 26, 24, 54), 5),
    H8PFX("OUD LUTE 8-OP",  85, 6, 68,  6, 66,  0,  -4,  8, 0, FX(0, 14, 24, 42), 3),
    H8PFX("BALI GAMELAN 8", 86,10, 74,  6, 68,  0,   4, 16, 0, FX(0, 18, 26, 52), 7),
    H8PFX("ZAMPONA PANPIPE",87, 8, 60,  4, 64,  0,   2, 10, 1, FX(0, 18, 28, 48), 4),
    /* +3 Cosmic Horror / Eldritch Monster Presets (88..90) */
    H8PFX("COSMIC:CTHULHU FM",  88,34, 78, 16, 70,  0,  16, 24, 0, FX(4, 34, 38, 72), 5),
    H8PFX("COSMIC:AZATHOTH",    89,42, 86, 22, 74,  2,  14, 26, 0, FX(6, 36, 42, 74), 13),
    H8PFX("COSMIC:YOG-SOTHOTH", 90,48, 76, 14, 72, -2,  18, 24, 0, FX(2, 38, 40, 76), 5),
    /* v5.34 Nu Metal Turntable Scratch (+1 -> 92) */
    H8PFX("DJ SCRATCH CUTS",    64,62, 74, 48, 72, 16,  44, 10, 1, FX(12, 8, 12, 18), 1),
};
#undef H8PFX
#undef H8P

static const char *const N_H8_PRST[H8_NPRESET] = {
    "INIT",   "PW MRP", "SYNC",   "PD BRS", "CRYSTL", "NEBULA", "SUB MN", "STAR",
    "EP 8",   "DRAWBR", "DYNOTN", "CLAV 8", "SLAP 8", "ACIDF8", "REESE8", "TUBULR",
    "MARIMB", "DX BRS", "FM8 LD", "KOTO 8", "CHOIR8", "SHIMR8",
    "POLYBR", "DXBELL", "FLUTE8", "GLASPD", "WDPERC", "AIRCHR", "METLIN", "WRMKEY",
    "DONKSB", "STELDR",
    "LUSHGL", "JADEPL", "OBXHYB", "FRMVOC", "STPPUL", "TINEGR", "BOWCEL", "SUBCAT",
    "MARSTR", "CRYSAR", "WRMAN8", "HRPWND", "VOXMRP", "CLARN8", "SYNC8",  "AMBDRF",
    "HYBRBS", "FMBTIN", "CLVSYN", "KRPLK8", "FRMLD8", "VECCHD", "SPCBRS", "CHAOS8",
    "LVMRPH", "PHWFOL", "KRNVEC", "SPCHYD", "SUBWVP", "NROREZ", "RBRPLK", "UPRGHT",
    "INDSYN", "CYBSHR", "SLKHRN", "RZRPLY", "CELEST", "WURLIB", "B3PERC", "HRPSCH",
    "SOLARS", "ICECAT", "VELVET", "ABYSSP", "STP8AR", "STP8BS", "STP8CH", "QNTMMX",
    "SHAKUH", "KORA 8", "BALAFN", "SITAR8", "TANPUR", "OUD 8",  "GAMELN", "ZAMPON",
    "CTHULHU","AZATHTH","YOGSOTH"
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
