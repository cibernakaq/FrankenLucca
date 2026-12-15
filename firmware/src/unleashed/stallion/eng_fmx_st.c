/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 3dSam (Clipper), Eberon Limited (John Gorman / Stallion)
 * Ported to Felucca Unleashed (#46 FMX, 16 voices).
 *
 * 6-operator multi-waveform FM / PM / Ring synthesizer:
 *   - 10 per-operator waveforms (SINE, TRI, SAW, SQR, HALF, ABS, QUART, PULSE, SIN8, NOISE)
 *     with band-limited 8-harmonic upper-octave copies for SAW/SQR/PULSE
 *   - 3 per-operator modulation modes (PM, true linear FM, RING) + FIXED frequency mode
 *   - 40 algorithm templates + free 6x6 routing matrix, per-op ADSR & velocity/key scaling
 *   - 26 factory 6-op patches + 32 curated performance presets (INIT at index 0). */
#ifndef UNLEASHED_STALLION_FMX_C
#define UNLEASHED_STALLION_FMX_C

#include "../dsp_float.h"
#include "fmx_tables.h"
#include "fmx_mipmap.h"

#define FMX_NOP      6u
#define FMX_MAX_V    16u
#define FMX_NFACTORY 26u

enum { FXM_PM, FXM_FM, FXM_RING, FXM_N };
#define FXM_FIX 4u
/* FXW_SINE..FXW_NOISE (0..9) already declared in eng_wseq.c */
enum { FXW_SAW8 = 10, FXW_SQR8 = 11, FXW_PULS8 = 12 };
_Static_assert(FXW_PULS8 + 1u == FMX_WN && FXW_NOISE + 1u == FMX_NWAVE, "fmx_tables.h waves");

typedef struct {
    uint8_t wave, mode, coarse, fine, level;
    uint8_t adsr[4];
    uint8_t vel, ksc, dtn;
} fmx_op_t;

typedef struct {
    fmx_op_t op[FMX_NOP];
    uint8_t mod[FMX_NOP][FMX_NOP];
    uint8_t out[FMX_NOP];
    uint8_t alg;
    uint8_t peg, ptime;
    uint8_t level;
    char name[10];
} fmx_patch_t;

#define FMX_OP(w, md, c, f, l, a, d, s, r, ve, k) {w, md, c, f, l, {a, d, s, r}, ve, k, 7}
#define FMX_OPD(w, md, c, f, l, a, d, s, r, ve, k, dt) {w, md, c, f, l, {a, d, s, r}, ve, k, dt}
#define FMX_NOOP {0, 0, 1, 0, 0, {0, 0, 0, 0}, 0, 0, 7}

static const fmx_patch_t FMX_FACTORY[FMX_NFACTORY] = {
    {   /* F1: FMX EP */
        {FMX_OP(FXW_SINE, FXM_PM, 1, 0, 124, 0, 88, 24, 70, 45, 20), FMX_OP(FXW_SINE, FXM_PM, 14, 0, 114, 0, 56, 0, 50, 85, 50),
         FMX_OP(FXW_TRI, FXM_PM, 1, 0, 118, 0, 90, 32, 70, 40, 20), FMX_OP(FXW_HALF, FXM_PM, 1, 0, 116, 0, 80, 24, 60, 70, 40),
         FMX_NOOP, FMX_NOOP},
        {{0, 112}, {0}, {0, 0, 0, 114}, {0}, {0}, {0}}, {106, 0, 92, 0, 0, 0}, 8, 64, 0, 100, "FMX EP"},
    {   /* F2: DRIFT PAD */
        {FMX_OPD(FXW_TRI, FXM_PM, 1, 0, 120, 64, 92, 118, 86, 0, 0, 5), FMX_OP(FXW_SAW, FXM_PM, 1, 0, 114, 78, 100, 96, 86, 0, 10),
         FMX_OPD(FXW_HALF, FXM_PM, 2, 0, 112, 68, 92, 114, 86, 0, 10, 12), FMX_OP(FXW_SINE, FXM_PM, 3, 0, 110, 82, 100, 84, 86, 0, 20),
         FMX_NOOP, FMX_NOOP},
        {{0, 92}, {0}, {0, 0, 0, 88}, {0}, {0}, {0}}, {96, 0, 78, 0, 0, 0}, 12, 64, 0, 100, "DRIFT PAD"},
    {   /* F3: SAW BASS */
        {FMX_OP(FXW_SAW, FXM_PM, 1, 0, 122, 0, 70, 56, 30, 40, 0), FMX_OP(FXW_SINE, FXM_PM, 0, 0, 116, 0, 56, 18, 30, 80, 20),
         FMX_NOOP, FMX_NOOP, FMX_NOOP, FMX_NOOP},
        {{0, 108}, {0, 90}, {0}, {0}, {0}, {0}}, {112, 0, 0, 0, 0, 0}, 18, 64, 0, 100, "SAW BASS"},
    {   /* F4: FMX BRASS */
        {FMX_OP(FXW_SAW, FXM_PM, 1, 0, 124, 18, 82, 112, 40, 30, 10), FMX_OP(FXW_SINE, FXM_PM, 1, 0, 114, 30, 76, 94, 40, 60, 20),
         FMX_OP(FXW_HALF, FXM_PM, 1, 1, 108, 26, 72, 86, 40, 50, 20), FMX_OP(FXW_SINE, FXM_PM, 2, 0, 106, 28, 70, 78, 40, 50, 20),
         FMX_NOOP, FMX_NOOP},
        {{0, 116, 92, 74}, {0, 86}, {0}, {0}, {0}, {0}}, {110, 0, 0, 0, 0, 0}, 42, 64, 0, 100, "FMX BRASS"},
    {   /* F5: FMX ORGAN */
        {FMX_OP(FXW_SINE, FXM_PM, 0, 0, 120, 0, 0, 127, 20, 0, 0), FMX_OP(FXW_SINE, FXM_PM, 1, 0, 124, 0, 0, 127, 20, 0, 0),
         FMX_OP(FXW_SINE, FXM_PM, 2, 0, 116, 0, 0, 127, 20, 0, 0), FMX_OP(FXW_SINE, FXM_PM, 3, 0, 108, 0, 0, 127, 20, 0, 0),
         FMX_OP(FXW_SINE, FXM_PM, 4, 0, 112, 0, 0, 127, 20, 0, 0), FMX_OP(FXW_SINE, FXM_PM, 8, 0, 108, 0, 40, 0, 20, 0, 0)},
        {{0}, {0}, {0}, {0}, {0}, {0, 0, 0, 0, 0, 54}}, {60, 70, 60, 50, 50, 44}, 32, 64, 0, 100, "FMX ORGAN"},
    {   /* F6: PERC ORGAN */
        {FMX_OP(FXW_SINE, FXM_PM, 1, 0, 124, 0, 0, 127, 22, 0, 0), FMX_OP(FXW_SINE, FXM_PM, 0, 0, 116, 0, 0, 127, 22, 0, 0),
         FMX_OP(FXW_SINE, FXM_PM, 2, 0, 112, 0, 0, 127, 22, 0, 0), FMX_OP(FXW_SINE, FXM_PM, 3, 0, 120, 0, 72, 0, 22, 30, 0),
         FMX_OP(FXW_SINE, FXM_PM, 4, 0, 100, 0, 0, 127, 22, 0, 0), FMX_NOOP},
        {{0}, {0}, {0}, {0}, {0}, {0}}, {70, 60, 55, 70, 35, 0}, 0, 64, 0, 100, "PERC ORGAN"},
    {   /* F7: HOUSE BASS */
        {FMX_OP(FXW_SINE, FXM_PM, 1, 0, 124, 0, 76, 40, 30, 30, 0), FMX_OP(FXW_HALF, FXM_PM, 1, 0, 118, 0, 60, 24, 30, 70, 10),
         FMX_OP(FXW_SINE, FXM_PM, 2, 0, 112, 0, 48, 0, 30, 60, 10), FMX_NOOP, FMX_NOOP, FMX_NOOP},
        {{0, 116, 78}, {0, 74}, {0}, {0}, {0}, {0}}, {110, 0, 0, 0, 0, 0}, 16, 64, 0, 100, "HOUSE BASS"},
    {   /* F8: CHIP LEAD */
        {FMX_OP(FXW_SIN8, FXM_PM, 1, 0, 120, 0, 60, 100, 30, 20, 0), FMX_OP(FXW_SQR, FXM_PM, 1, 0, 108, 0, 50, 72, 30, 40, 0),
         FMX_NOOP, FMX_NOOP, FMX_NOOP, FMX_NOOP},
        {{0, 88}, {0, 76}, {0}, {0}, {0}, {0}}, {110, 0, 0, 0, 0, 0}, 28, 64, 0, 100, "CHIP LEAD"},
    {   /* F9: CHIP KEYS */
        {FMX_OP(FXW_QUART, FXM_PM, 1, 0, 124, 0, 84, 34, 50, 40, 10), FMX_OP(FXW_HALF, FXM_PM, 2, 0, 112, 0, 66, 28, 40, 60, 20),
         FMX_NOOP, FMX_NOOP, FMX_NOOP, FMX_NOOP},
        {{0, 108}, {0}, {0}, {0}, {0}, {0}}, {115, 0, 0, 0, 0, 0}, 12, 64, 0, 100, "CHIP KEYS"},
    {   /* F10: FMX PAD */
        {FMX_OP(FXW_SINE, FXM_PM, 1, 0, 120, 60, 90, 110, 80, 0, 0), FMX_OP(FXW_TRI, FXM_PM, 2, 0, 108, 72, 100, 94, 80, 0, 20),
         FMX_OP(FXW_SINE, FXM_PM, 1, 1, 120, 60, 90, 110, 80, 0, 0), FMX_OP(FXW_ABS, FXM_PM, 3, 0, 104, 76, 100, 86, 80, 0, 20),
         FMX_NOOP, FMX_NOOP},
        {{0, 104}, {0}, {0, 0, 0, 102}, {0}, {0}, {0}}, {90, 0, 90, 0, 0, 0}, 10, 64, 0, 100, "FMX PAD"},
    {   /* F11: SOLID BASS */
        {FMX_OP(FXW_SINE, FXM_PM, 1, 0, 127, 0, 80, 70, 30, 30, 0), FMX_OP(FXW_PULSE, FXM_PM, 1, 0, 116, 0, 64, 44, 30, 60, 10),
         FMX_OP(FXW_SINE, FXM_PM, 0, 0, 120, 0, 80, 80, 30, 20, 0), FMX_NOOP, FMX_NOOP, FMX_NOOP},
        {{0, 114}, {0, 64}, {0}, {0}, {0}, {0}}, {102, 0, 64, 0, 0, 0}, 20, 64, 0, 100, "SOLID BASS"},
    {   /* F12: PULSE CLAV */
        {FMX_OP(FXW_PULSE, FXM_PM, 1, 0, 122, 0, 82, 32, 24, 30, 10), FMX_OP(FXW_ABS, FXM_PM, 3, 0, 112, 0, 62, 16, 24, 80, 20),
         FMX_NOOP, FMX_NOOP, FMX_NOOP, FMX_NOOP},
        {{0, 98}, {0}, {0}, {0}, {0}, {0}}, {106, 0, 0, 0, 0, 0}, 14, 64, 0, 100, "PULSE CLAV"},
    {   /* F13: FM SYNC (true linear FM) */
        {FMX_OP(FXW_SAW, FXM_FM, 1, 0, 118, 0, 72, 102, 30, 20, 0), FMX_OP(FXW_SQR, FXM_PM, 2, 0, 114, 0, 82, 68, 30, 60, 10),
         FMX_NOOP, FMX_NOOP, FMX_NOOP, FMX_NOOP},
        {{0, 98}, {0}, {0}, {0}, {0}, {0}}, {106, 0, 0, 0, 0, 0}, 34, 64, 0, 100, "FM SYNC"},
    {   /* F14: FMX PLUCK */
        {FMX_OP(FXW_SINE, FXM_PM, 1, 0, 124, 0, 72, 0, 50, 40, 10), FMX_OP(FXW_HALF, FXM_PM, 3, 0, 116, 0, 52, 0, 42, 70, 30),
         FMX_OP(FXW_SINE, FXM_PM, 5, 0, 112, 0, 66, 0, 46, 40, 10), FMX_OP(FXW_TRI, FXM_PM, 1, 0, 108, 0, 46, 0, 40, 70, 30),
         FMX_NOOP, FMX_NOOP},
        {{0, 114}, {0}, {0, 0, 0, 108}, {0}, {0}, {0}}, {102, 0, 72, 0, 0, 0}, 18, 64, 0, 100, "FMX PLUCK"},
    {   /* F15: FM BASS */
        {FMX_OP(FXW_SINE, FXM_PM, 1, 0, 124, 0, 80, 96, 28, 30, 0), FMX_OP(FXW_QUART, FXM_PM, 1, 0, 118, 0, 56, 42, 28, 80, 10),
         FMX_OP(FXW_SINE, FXM_PM, 0, 0, 108, 0, 80, 100, 28, 20, 0), FMX_NOOP, FMX_NOOP, FMX_NOOP},
        {{0, 116}, {0, 66}, {0}, {0}, {0}, {0}}, {110, 0, 64, 0, 0, 0}, 24, 64, 0, 100, "FM BASS"},
    {   /* F16: WARM BASS */
        {FMX_OP(FXW_SINE, FXM_PM, 1, 0, 124, 0, 80, 110, 30, 20, 0), FMX_OP(FXW_SAW, FXM_PM, 1, 0, 108, 0, 72, 92, 30, 50, 10),
         FMX_OP(FXW_SINE, FXM_PM, 0, 0, 110, 0, 80, 110, 30, 10, 0), FMX_OP(FXW_SINE, FXM_PM, 2, 0, 104, 0, 44, 0, 30, 70, 10),
         FMX_NOOP, FMX_NOOP},
        {{0, 98, 0, 86}, {0}, {0}, {0}, {0}, {0}}, {108, 0, 66, 0, 0, 0}, 16, 64, 0, 100, "WARM BASS"},
    {   /* F17: BRASS LEAD */
        {FMX_OPD(FXW_SINE, FXM_PM, 1, 0, 124, 16, 80, 116, 40, 30, 10, 5), FMX_OP(FXW_HALF, FXM_PM, 1, 0, 114, 32, 76, 100, 40, 60, 20),
         FMX_OPD(FXW_SAW, FXM_PM, 1, 0, 108, 18, 80, 112, 40, 30, 10, 10), FMX_OP(FXW_SINE, FXM_PM, 3, 0, 104, 38, 80, 92, 40, 50, 20),
         FMX_NOOP, FMX_NOOP},
        {{0, 108}, {0, 72}, {0, 0, 0, 86}, {0}, {0}, {0}}, {96, 0, 64, 0, 0, 0}, 28, 64, 0, 100, "BRASS LD"},
    {   /* F18: STRINGS */
        {FMX_OPD(FXW_SAW, FXM_PM, 1, 0, 114, 58, 90, 120, 85, 0, 10, 5), FMX_NOOP,
         FMX_OPD(FXW_SAW, FXM_PM, 1, 0, 112, 60, 90, 120, 85, 0, 10, 11), FMX_NOOP,
         FMX_OPD(FXW_HALF, FXM_PM, 2, 0, 102, 64, 90, 120, 85, 0, 20, 7), FMX_NOOP},
        {{0}, {0}, {0}, {0}, {0}, {0}}, {82, 0, 82, 0, 54, 0}, 0, 64, 0, 100, "STRINGS"},
    {   /* F19: CHOIR */
        {FMX_OP(FXW_SINE, FXM_PM, 1, 0, 120, 64, 90, 120, 90, 0, 0), FMX_OP(FXW_ABS, FXM_PM, 1, 0, 106, 62, 90, 112, 90, 0, 0),
         FMX_OP(FXW_SINE, FXM_PM, 3, 0, 100, 68, 90, 120, 90, 0, 20), FMX_NOOP,
         FMX_OP(FXW_HALF, FXM_PM, 5, 0, 96, 70, 90, 120, 90, 0, 30), FMX_NOOP},
        {{0, 82}, {0}, {0}, {0}, {0}, {0}}, {90, 0, 64, 0, 50, 0}, 14, 64, 0, 100, "CHOIR"},
    {   /* F20: SYN PLUCK */
        {FMX_OP(FXW_SINE, FXM_PM, 1, 0, 127, 0, 92, 0, 56, 40, 10), FMX_OP(FXW_SAW, FXM_PM, 1, 0, 114, 0, 62, 0, 44, 80, 20),
         FMX_OP(FXW_SINE, FXM_PM, 2, 0, 108, 0, 80, 0, 50, 40, 20), FMX_OP(FXW_QUART, FXM_PM, 1, 0, 108, 0, 52, 0, 44, 70, 20),
         FMX_NOOP, FMX_NOOP},
        {{0, 112}, {0}, {0, 0, 0, 104}, {0}, {0}, {0}}, {104, 0, 60, 0, 0, 0}, 20, 64, 0, 100, "SYN PLUCK"},
    {   /* F21: FM PIANO */
        {FMX_OPD(FXW_SINE, FXM_PM, 1, 0, 126, 0, 112, 0, 60, 40, 30, 5), FMX_OP(FXW_SINE, FXM_PM, 1, 0, 114, 0, 92, 24, 50, 90, 30),
         FMX_OPD(FXW_TRI, FXM_PM, 1, 0, 116, 0, 110, 0, 60, 40, 30, 9), FMX_OP(FXW_SINE, FXM_PM, 3, 0, 106, 0, 52, 0, 40, 90, 30),
         FMX_NOOP, FMX_NOOP},
        {{0, 104}, {0}, {0, 0, 0, 92}, {0}, {0}, {0}}, {102, 0, 80, 0, 0, 0}, 8, 64, 0, 100, "FM PIANO"},
    {   /* F22: FM LEAD */
        {FMX_OP(FXW_SINE, FXM_PM, 1, 0, 124, 0, 80, 116, 36, 20, 0), FMX_OP(FXW_HALF, FXM_PM, 1, 0, 114, 0, 80, 104, 36, 40, 10),
         FMX_OP(FXW_SINE, FXM_PM, 2, 0, 108, 0, 58, 36, 36, 60, 10), FMX_NOOP, FMX_NOOP, FMX_NOOP},
        {{0, 110, 86}, {0, 88}, {0}, {0}, {0}, {0}}, {108, 0, 0, 0, 0, 0}, 32, 64, 0, 100, "FM LEAD"},
    {   /* F23: SOFT LEAD */
        {FMX_OP(FXW_TRI, FXM_PM, 1, 0, 124, 14, 80, 118, 40, 30, 10), FMX_OP(FXW_SINE, FXM_PM, 1, 0, 104, 30, 80, 100, 40, 50, 20),
         FMX_OP(FXW_SINE, FXM_PM, 2, 0, 104, 20, 80, 110, 40, 30, 20), FMX_NOOP, FMX_NOOP, FMX_NOOP},
        {{0, 98}, {0}, {0}, {0}, {0}, {0}}, {110, 0, 54, 0, 0, 0}, 16, 64, 0, 100, "SOFT LEAD"},
    {   /* F24: REED ORGAN */
        {FMX_OP(FXW_QUART, FXM_PM, 1, 0, 120, 24, 0, 127, 40, 0, 10), FMX_OP(FXW_HALF, FXM_PM, 2, 0, 106, 24, 0, 127, 40, 0, 20),
         FMX_OPD(FXW_HALF, FXM_PM, 1, 0, 110, 24, 0, 127, 40, 0, 10, 12), FMX_NOOP, FMX_NOOP, FMX_NOOP},
        {{0}, {0}, {0}, {0}, {0}, {0}}, {82, 62, 72, 0, 0, 0}, 0, 64, 0, 100, "REED ORGAN"},
    {   /* F25: STR PAD */
        {FMX_OPD(FXW_SINE, FXM_PM, 1, 0, 120, 58, 90, 120, 86, 0, 10, 3), FMX_OP(FXW_SAW, FXM_PM, 1, 0, 108, 70, 96, 106, 86, 0, 20),
         FMX_OPD(FXW_SINE, FXM_PM, 1, 0, 120, 60, 90, 120, 86, 0, 10, 11), FMX_OP(FXW_TRI, FXM_PM, 1, 0, 108, 72, 96, 106, 86, 0, 20),
         FMX_NOOP, FMX_NOOP},
        {{0, 100}, {0, 54}, {0, 0, 0, 100}, {0, 0, 0, 54}, {0}, {0}}, {92, 0, 92, 0, 0, 0}, 10, 64, 0, 100, "STR PAD"},
    {   /* F26: INIT (pure sine) */
        {FMX_OP(FXW_SINE, FXM_PM, 1, 0, 127, 0, 0, 127, 30, 0, 0), FMX_NOOP, FMX_NOOP, FMX_NOOP, FMX_NOOP, FMX_NOOP},
        {{0}, {0}, {0}, {0}, {0}, {0}}, {110, 0, 0, 0, 0, 0}, 0, 64, 0, 100, "INIT"},
};
#undef FMX_OP
#undef FMX_OPD
#undef FMX_NOOP

static const char *const N_FMX_PATCH[FMX_NFACTORY + 1u] = {
    "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12", "F13",
    "F14", "F15", "F16", "F17", "F18", "F19", "F20", "F21", "F22", "F23", "F24", "F25", "F26", 0
};

static fmx_patch_t fmx_cur[NPART];
static int16_t fmx_slot_seen[NPART];

typedef struct {
    uint8_t ok, n[FMX_NOP], src[FMX_NOP][FMX_NOP];
    int16_t amt[FMX_NOP][FMX_NOP];
    int16_t outg[FMX_NOP];
    uint8_t carriers, wave[FMX_NOP], mode[FMX_NOP], adsr[FMX_NOP][4];
    uint32_t ratio[FMX_NOP];
    int16_t e[8];
} fmx_eff_t;

static fmx_eff_t fmx_eff[NPART];

typedef struct {
    uint32_t ph[FMX_NOP];
    int32_t e[FMX_NOP];
    int32_t g[FMX_NOP];
    int16_t y1[FMX_NOP], y2[FMX_NOP];
    uint8_t st[FMX_NOP];
    uint8_t live;
    int32_t peg;
    uint32_t rnd;
    adaa1_q15_t fb_adaa[FMX_NOP];
#if !defined(__PI32V2__)
    dsp_hiir_2x_t hiir;
#endif
} fmx_voice_t;

typedef struct {
    fmx_voice_t v[FMX_MAX_V];
} fmx_part_t;

ENG_MEM_FITS("FMX", sizeof(fmx_part_t));

static uint32_t fmx_ratio(const fmx_op_t *o)
{
    uint32_t f = o->fine > 99u ? 99u : o->fine;
    if (o->mode & FXM_FIX) {
        static const uint32_t HZ_INC[4] = {97391u, 973911u, 9739112u, 97391116u};
        return (uint32_t)(((uint64_t)HZ_INC[o->coarse & 3u] * FMX_P10[f]) >> 16);
    }
    {
        uint32_t c = o->coarse > 31u ? 31u : o->coarse;
        uint32_t r = c ? c << 16 : 1u << 15;
        r += (uint32_t)(((uint64_t)r * f) * 655u >> 16);
        r += (uint32_t)(((int32_t)(o->dtn > 14u ? 14 : o->dtn) - 7) * (int32_t)(r >> 11));
        return r;
    }
}

static void fmx_compile(uint32_t tr, const int16_t *e)
{
    const fmx_patch_t *p = &fmx_cur[tr];
    fmx_eff_t *f = &fmx_eff[tr];
    uint32_t d, s, alg = (uint32_t)clamp(e[1], 0, (int32_t)FMX_NALG);
    int32_t modk = clamp(e[2], 0, 127), fb = clamp(e[3], -64, 63);
    int32_t tm = clamp(e[4], -64, 63), dt = clamp(e[5], 0, 127);
    uint8_t car = 0;

    for (d = 0; d < FMX_NOP; d++)
        car |= (uint8_t)((p->out[d] ? 1u : 0u) << d);
    if (alg)
        car = FMX_ALG[alg - 1u][6];
    f->carriers = car;

    for (d = 0; d < FMX_NOP; d++) {
        const fmx_op_t *o = &p->op[d];
        uint32_t k;
        f->n[d] = 0;
        for (s = 0; s < FMX_NOP; s++) {
            int32_t a = p->mod[d][s];
            if (alg)
                a = (FMX_ALG[alg - 1u][d] >> s) & 1u ? (a ? a : s == d ? 60 : 100) : 0;
            if (!a)
                continue;
            a = s == d ? a + fb : (a * modk) >> 6;
            if (a <= 0)
                continue;
            if (a > 255)
                a = 255;
            f->src[d][f->n[d]] = (uint8_t)s;
            f->amt[d][f->n[d]++] = (int16_t)(s == d ? a : a << 3);
        }
        f->outg[d] = (int16_t)(((car >> d) & 1u) ? (alg ? 100 : p->out[d]) * 258 : 0);
        f->wave[d] = o->wave < FMX_NWAVE ? o->wave : FXW_SINE;
        f->mode[d] = o->mode;
        f->ratio[d] = fmx_ratio(o);
        if (dt && !(o->mode & FXM_FIX))
            f->ratio[d] += (uint32_t)((d & 1u ? -1 : 1) * (int32_t)(f->ratio[d] >> 14) * dt / 32);
        for (k = 0; k < 4u; k++) {
            int32_t v = o->adsr[k];
            if (!((car >> d) & 1u) && k != 2u)
                v += tm;
            f->adsr[d][k] = (uint8_t)clamp(v, 0, 127);
        }
    }
    for (d = 0; d < 8u; d++)
        f->e[d] = e[d];
    f->ok = 1;
}

static void fmx_block(track_t *t)
{
    uint32_t tr = (uint32_t)(t - trk), k;
    int16_t s;
    int dirty = 0;
    if (tr >= NPART)
        return;
    s = (int16_t)clamp(t->p[P_E0], 0, (int32_t)FMX_NFACTORY - 1);
    if (fmx_slot_seen[tr] != s + 1) {
        fmx_slot_seen[tr] = (int16_t)(s + 1);
        fmx_cur[tr] = FMX_FACTORY[s];
        dirty = 1;
    }
    for (k = 0; k < 8u; k++)
        if (fmx_eff[tr].e[k] != t->p[P_E0 + k])
            dirty = 1;
    if (dirty || !fmx_eff[tr].ok)
        fmx_compile(tr, &t->p[P_E0]);
}

static inline fmx_voice_t *fmx_voice(track_t *t, voice_t *v)
{
    uint32_t part = (uint32_t)(t - trk);
    fmx_part_t *P = part < NPART ? (fmx_part_t *)ENG_MEM(part) : 0;
    return P ? &P->v[(uint32_t)(v - t->v) % FMX_MAX_V] : 0;
}

static void fmx_note_on(track_t *t, voice_t *v)
{
    fmx_voice_t *x = fmx_voice(t, v);
    uint32_t tr = (uint32_t)(t - trk), k;
    if (!x)
        return;
    if (tr < NPART)
        fmx_block(t);
    if (!x->live || (!v->env && !v->env_out)) {
        memset(x, 0, sizeof *x);
        x->rnd = 0x9E3779B9u * ((uint32_t)v->note + 1u);
#if !defined(__PI32V2__)
        dsp_hiir_2x_init(&x->hiir);
#endif
    }
    x->live = 1;
    for (k = 0; k < FMX_NOP; k++)
        x->st[k] = 1;
    x->peg = tr < NPART ? ((int32_t)fmx_cur[tr].peg - 64) * 3 * 4096 / 8 : 0;
}

static int fmx_done(track_t *t, voice_t *v)
{
    fmx_voice_t *x = fmx_voice(t, v);
    uint32_t tr = (uint32_t)(t - trk), k, car;
    if (!x || !x->live || tr >= NPART)
        return 1;
    car = fmx_eff[tr].carriers;
    for (k = 0; k < FMX_NOP; k++)
        if (((car >> k) & 1u) && x->st[k])
            return 0;
    x->live = 0;
    return 1;
}

static inline int32_t fmx_wave(uint32_t w, uint32_t ph, uint8_t band, uint32_t *rnd)
{
    const int16_t *T;
    uint32_t i;
    int32_t a, b;
    if (w == FXW_SINE)
        return sine_i(ph);
    if (w == FXW_NOISE) {
        *rnd = *rnd * 1664525u + 1013904223u;
        return (int32_t)(*rnd >> 16) - 32768;
    }
    if (w >= FXW_TRI && w <= FXW_SIN8) {
        if (band > 0u || w == FXW_HALF || w == FXW_ABS || w == FXW_QUART)
            return fmx_mip_lookup(w - 1u, band, ph);
        T = FMX_WAVE[w];
    } else {
        T = FMX_WAVE[w < FMX_WN ? w : FXW_SINE];
    }
    i = ph >> 22;
    a = T[i];
    b = T[(i + 1u) & (FMX_TN - 1u)];
    return a + (((b - a) * (int32_t)((ph >> 7) & 0x7FFFu)) >> 15);
}

static void fmx_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *ev = t->p + P_E0;
    uint32_t tr = (uint32_t)(t - trk), i, k, base;
    fmx_voice_t *x = fmx_voice(t, v);
    const fmx_eff_t *f;
    const fmx_patch_t *pt;
    uint32_t inc[FMX_NOP];
    int32_t g0[FMX_NOP], dg[FMX_NOP], vel = v->vel, ktk = clamp(ev[7], -64, 63);
    int32_t vmod = clamp(ev[6], -64, 63), keyo = (int32_t)v->note - 60;
    uint8_t band[FMX_NOP];
    uint32_t act = 0;
    int16_t amt[FMX_NOP][FMX_NOP];
    /* Both SHAPE (TIMBR/LFO/Mod) and CUTOFF (CC74) modulate operator index brightness */
    int32_t shp = clamp(((m->shape - (64 << 8)) >> 8) + (m->cutoff >> 8), -60, 63);

    if (!x || tr >= NPART || !n)
        return;
    fmx_mip_ensure();
    f = &fmx_eff[tr];
    pt = &fmx_cur[tr];
    if (!f->ok)
        return;

    if (x->peg) {
        x->peg -= (int32_t)(((int64_t)x->peg * ENV_EXP[pt->ptime & 127u]) >> 16);
        if (x->peg > -64 && x->peg < 64)
            x->peg = 0;
    }
    base = x->peg ? st_hy_inc(m->pitch16, m->fine, x->peg) : m->inc;

    for (k = 0; k < FMX_NOP; k++) {
        const fmx_op_t *o = &pt->op[k];
        int32_t e = st_hy_env(&x->e[k], &x->st[k], f->adsr[k], v->gate), lv, g;
        uint32_t j;
        int car = (f->carriers >> k) & 1u;
        for (j = 0; j < f->n[k]; j++)
            amt[k][j] = (int16_t)(f->src[k][j] == k || !shp ? f->amt[k][j] :
                                  clamp((f->amt[k][j] * (64 + shp)) >> 6, 0, 2040));
        lv = o->level;
        if (o->ksc && keyo > 0)
            lv -= (int32_t)o->ksc * keyo / 96;
        if (!car)
            lv += (vmod * (vel - 64)) / 64 - ktk * keyo / 24;
        g = FMX_LVL[clamp(lv, 0, 127)];
        g = (g * e) >> 15;
        if (o->vel)
            g = (int32_t)(((int64_t)g * (32768 - (int32_t)o->vel * (127 - vel) * 2)) >> 15);
        g0[k] = x->g[k];
        dg[k] = (g - g0[k]) / (int32_t)n;
        x->g[k] = g;
        inc[k] = (f->mode[k] & FXM_FIX) ? f->ratio[k] : (uint32_t)(((uint64_t)base * f->ratio[k]) >> 16);
        if (inc[k] > 0x7FFFFFFFu)
            inc[k] = 0x7FFFFFFFu;
        band[k] = fmx_mip_band(inc[k]);
        if (g0[k] | g) {
            act |= 1u << k;
        } else {
            x->ph[k] += inc[k] * n;
            x->y1[k] = x->y2[k] = 0;
        }
    }

    uint32_t inc_s[FMX_NOP];
    uint8_t band_s[FMX_NOP];
    uint32_t os_n = 1u;
#if !defined(__PI32V2__)
    for (k = 0; k < FMX_NOP; k++) {
        if (((act >> k) & 1u) && (f->n[k] > 0u || (f->mode[k] & 3u) == FXM_FM || (f->mode[k] & 3u) == FXM_RING)) {
            os_n = 2u;
            break;
        }
    }
#endif
    for (k = 0; k < FMX_NOP; k++) {
        inc_s[k] = (os_n == 2u) ? (inc[k] >> 1) : inc[k];
        band_s[k] = (os_n == 2u) ? fmx_mip_band(inc_s[k]) : band[k];
    }

    for (i = 0; i < n; i++) {
        int32_t s_os[2] = {0, 0};
        uint32_t os;
        for (os = 0u; os < os_n; os++) {
            int32_t y[FMX_NOP], acc, s = 0;
            uint32_t j;
            for (k = FMX_NOP; k-- > 0;) {
                uint32_t ph = x->ph[k];
                int32_t w;
                if (!((act >> k) & 1u)) {
                    y[k] = 0;
                    continue;
                }
                acc = 0;
                for (j = 0; j < f->n[k]; j++) {
                    uint32_t q = f->src[k][j];
                    int32_t in = q > k ? y[q] : q == k ? softclip_adaa1((x->y1[q] + x->y2[q]) >> 1, &x->fb_adaa[k]) : x->y1[q];
                    acc += in * amt[k][j];
                }
                switch (f->mode[k] & 3u) {
                case FXM_FM:
                    x->ph[k] = ph + inc_s[k] + (uint32_t)(int32_t)(((int64_t)(int32_t)(inc_s[k] >> 1) * acc) >> 22);
                    w = fmx_wave(f->wave[k], ph, band_s[k], &x->rnd);
                    break;
                case FXM_RING:
                    w = fmx_wave(f->wave[k], ph, band_s[k], &x->rnd);
                    if (f->n[k])
                        w = (w * clamp(acc >> 10, -32767, 32767)) >> 15;
                    x->ph[k] = ph + inc_s[k];
                    break;
                default:
                    w = fmx_wave(f->wave[k], ph + ((uint32_t)acc << 8), band_s[k], &x->rnd);
                    x->ph[k] = ph + inc_s[k];
                    break;
                }
                w = (w * (g0[k] + dg[k] * (int32_t)i)) >> 15;
                y[k] = w;
                if (f->outg[k])
                    s += (w * f->outg[k]) >> 15;
            }
            for (k = 0; k < FMX_NOP; k++) {
                if ((act >> k) & 1u) {
                    x->y2[k] = x->y1[k];
                    x->y1[k] = (int16_t)clamp(y[k], -32767, 32767);
                }
            }
            s_os[os] = clamp(s, -65535, 65535);
        }
        {
            int32_t s;
#if !defined(__PI32V2__)
            s = (os_n == 2u) ? (int32_t)dsp_hiir_2x_down(&x->hiir, (float)s_os[0], (float)s_os[1]) : s_os[0];
#else
            s = s_os[0];
#endif
            s = (s * pt->level) >> 8;
            if (s > 20000 || s < -20000)
                s = soft_knee(s, 20000);
            out[i] += mulq15(mulq15(s << 1, amp_at(m, i)), VOICE_FS) << 1;
        }
    }
}

#define FMXP(name, ptch, alg, mod, fb, tm, dtn, vel, ktrk, mono) \
    {name, {ptch, alg, mod, fb, tm, dtn, vel, ktrk}, {0, 0, 127, 20}, 0, mono, FX(0, 0, 0, 0)}

static const preset_t FMX_PRESETS[] = {
    FMXP("INIT",              25,  0,  64,  0,   0,  0,  0, 0, 0),
    FMXP("FMX EP",             0,  5,  78,  8, -10,  4, 10, 0, 0),
    FMXP("BRIGHT EP",          0,  5, 108, 18,  -8,  8, 16, 0, 0),
    FMXP("SOFT EP",            0, 17,  44,  0,  16,  6,  6, 0, 0),
    FMXP("CHIP KEYS",          8,  0,  86, 22, -16,  0,  0, 0, 0),
    FMXP("PULSE CLAV",        11,  0,  94, 26, -12,  0, 10, 0, 0),
    FMXP("PERCUSSIVE ORGAN",   5, 32,  64,  0,   0,  4,  0, 0, 0),
    FMXP("FMX ORGAN",          4, 32,  76, 14,   4,  8,  0, 0, 0),
    FMXP("REED ORGAN",        23, 19,  82, 16,  14, 12,  0, 0, 0),
    FMXP("SAW FM BASS",        2,  1,  92, 24, -18,  0, 10, 0, 1),
    FMXP("HOUSE BASS",         6,  3, 104, 28, -22,  0, 10, 0, 1),
    FMXP("SOLID BASS",        10,  5,  88, 18, -16,  4, 10, 0, 1),
    FMXP("FM BASS",           14, 16,  98, 20, -24,  0, 10, 0, 1),
    FMXP("WARM BASS",         15,  5,  54,  8,  10,  6,  6, 0, 1),
    FMXP("SYNTH BASS",        10,  7, 118, 44, -14,  8, 10, 0, 1),
    FMXP("FMX BRASS",          3,  1,  86, 16,  18,  6, 10, 0, 0),
    FMXP("SYNTH BRASS",        3,  3, 106, 28,  14, 10, 10, 0, 0),
    FMXP("BRASS SWELL",        3,  5,  90, 18,  36, 14, 10, 0, 0),
    FMXP("BRASS LEAD",        16,  5,  96, 24,   8,  8, 10, 0, 1),
    FMXP("FMX PAD",            9,  5,  72, 10,  28, 16,  0, 0, 0),
    FMXP("STRINGS",           17, 32,  78,  8,  32, 20,  0, 0, 0),
    FMXP("CHOIR",             18, 22,  82, 14,  38, 14,  0, 0, 0),
    FMXP("DRIFT PAD",          1,  5,  88, 16,  30, 18,  0, 0, 0),
    FMXP("SOFT STRINGS",      24,  5,  68,  6,  36, 22,  0, 0, 0),
    FMXP("FM PIANO",          20,  5,  84, 10,  -8,  8, 10, 0, 0),
    FMXP("FMX PLUCK",         13,  5, 102, 22, -18,  4, 10, 0, 0),
    FMXP("SYNTH PLUCK",       19,  3, 110, 26, -20,  6, 10, 0, 0),
    FMXP("BRIGHT CLAV",       11,  1, 114, 34, -14,  0, 16, 0, 0),
    FMXP("CHIP FM LEAD",       7,  1, 100, 32,  -6,  0,  0, 0, 1),
    FMXP("FM SYNC LEAD",      12,  1, 112, 36,  -8,  6, 10, 0, 1),
    FMXP("FM LEAD",           21,  3, 104, 28,   4,  8, 10, 0, 1),
    FMXP("SOFT LEAD",         22,  5,  62, 10,  16,  6,  6, 0, 1),
    FMXP("FMX WARP FOLD",     18,  7,  96, 22,   6, 12, 12, 0, 0),
    FMXP("FMX MSEG SWELL",    19, 12, 108, 28,  22, 16, 16, 0, 0),
    FMXP("FMX WAVESHAPER",    16, 14, 114, 34,  12, 14, 14, 0, 0),
};
#undef FMXP

static const engine_t ENG_FMX = {
    .name = "FMX",
    .page_title = {"FMX", "SHAPE"},
    .edit = {
        {"PTCH", F_ENUM,  0, FMX_NFACTORY - 1,  0, N_FMX_PATCH, 0},
        {"ALG",  F_ENUM,  0, FMX_NALG,          0, N_FMX_ALG,   0},
        {"MOD",  F_PCT,   0, 127,              64, 0,           0},
        {"FB",   F_BIPCT,-64, 63,               0, 0,           0},
        {"TIME", F_BIPCT,-64, 63,               0, 0,           0},
        {"DTN",  F_PCT,   0, 127,               0, 0,           0},
        {"VEL",  F_BIPCT,-64, 63,               0, 0,           0},
        {"KTRK", F_BIPCT,-64, 63,               0, 0,           0},
    },
    .presets = FMX_PRESETS,
    .npresets = NELEM(FMX_PRESETS),
    .knob = {P_E0, P_E1, P_E2, P_E3},
    .poly = FMX_MAX_V,
    .note_on = fmx_note_on,
    .render = fmx_render,
    .block = fmx_block,
    .ownenv = 1,
    .done = fmx_done,
    .mem = (uint16_t)sizeof(fmx_part_t),
};

#endif /* UNLEASHED_STALLION_FMX_C */
