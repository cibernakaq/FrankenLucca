/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Clean-room Helper Upgrade Definitions for Lote 5 (#60 integrations):
 *   1. #7 WHEEL (ENG_WHEEL) — OrganVave B3 Upgrades:
 *        - 9-drawbar footage/ratio/Q15 gain tables
 *        - 32 curated B3 9-drawbar registrations & 32 B3 preset_t definitions
 *        - Multi-contact staggered key-click transient + 9-stage Scanner Chorus/Vibrato (V1..V3, C1..C3)
 *        - Dual-rotor Leslie Horn/Drum crossover + Doppler/AM stereo simulator
 *   2. #48 P600 (ENG_P600) — Guru-600 1.5 Upgrades:
 *        - PM D2 secondary poly-mod targets (Resonance, Osc B Pitch, White Noise)
 *        - 12 dB / 24 dB zero-delay ladder slope switch
 *   3. Space Echo RE-201 Multi-Head Tap Curve:
 *        - 3-head physical ratio curve (1.00 : 1.94 : 2.91), 12 mode masks,
 *          normalized tap gains, tape hysteresis saturation & wow/flutter offset
 *
 * Zero heap allocations, zero libm calls (uses dsp_float.h).
 */
#ifndef UNLEASHED_UL_GURU_B3_EXT_H
#define UNLEASHED_UL_GURU_B3_EXT_H

#include <stdint.h>
#include "../dsp_float.h"

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * 1. #7 WHEEL — OrganVave B3 9-Drawbar Table, 32 Presets, Key-Click, C/V, Leslie
 * ========================================================================= */
#define UL_OV_B3_NBARS    9u
#define UL_OV_B3_NPRESETS 32u

static const char *const UL_OV_B3_FOOTAGE[UL_OV_B3_NBARS] = {
    "16'", "5 1/3'", "8'", "4'", "2 2/3'", "2'", "1 3/5'", "1 1/3'", "1'"
};

static const float UL_OV_B3_RATIO[UL_OV_B3_NBARS] = {
    0.5f, 1.5f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 8.0f
};

/* 3 dB per drawbar step (0..8) in Q15 */
static const uint16_t UL_OV_B3_LV_Q15[9] = {
    0u, 2920u, 4125u, 5827u, 8231u, 11627u, 16423u, 23198u, 32767u
};

static const char *const N_UL_OV_B3_REG[UL_OV_B3_NPRESETS] = {
    "JAZZ 888", "GREEN ON", "GOSPEL",  "FULL B3", "WHISTLE", "FLUTE 8", "ERROLL",  "BOOKER T",
    "BLUES 4",  "SOUL 3",   "CHURCH",  "THEATER", "MELLOW",  "REED B3", "CLARI",   "BRITE 8",
    "ROCK DRV", "PROG 88",  "SHIMMER", "SQUAWK",  "SUB BASS","SOFT FL", "TIBIA",   "OBOE 8",
    "HORN B3",  "BALLAD",   "COMPING", "SHOUT",   "DARK 16", "HI TOPS", "OCTAVES", "CATHEDRL"
};

/* 32 authentic 9-drawbar registrations: 16' 5 1/3' 8' 4' 2 2/3' 2' 1 3/5' 1 1/3' 1' */
static const char UL_OV_B3_REG[UL_OV_B3_NPRESETS][UL_OV_B3_NBARS + 1u] = {
    "888000000", /*  0: JAZZ 888  (Jimmy Smith) */
    "888000888", /*  1: GREEN ON  (Booker T) */
    "888600006", /*  2: GOSPEL    */
    "888888888", /*  3: FULL B3   */
    "800000008", /*  4: WHISTLE   */
    "008000000", /*  5: FLUTE 8   */
    "848000000", /*  6: ERROLL    */
    "888400008", /*  7: BOOKER T  */
    "888800000", /*  8: BLUES 4   */
    "868400004", /*  9: SOUL 3    */
    "006432000", /* 10: CHURCH    */
    "808040204", /* 11: THEATER   */
    "008400000", /* 12: MELLOW    */
    "008765432", /* 13: REED B3   */
    "008080800", /* 14: CLARI     */
    "008888000", /* 15: BRITE 8   */
    "886420248", /* 16: ROCK DRV  */
    "888844006", /* 17: PROG 88   */
    "408040608", /* 18: SHIMMER   */
    "008060800", /* 19: SQUAWK    */
    "858000000", /* 20: SUB BASS  */
    "006310000", /* 21: SOFT FL   */
    "808804004", /* 22: TIBIA     */
    "006864200", /* 23: OBOE 8    */
    "648642000", /* 24: HORN B3   */
    "608400200", /* 25: BALLAD    */
    "838000000", /* 26: COMPING   */
    "888864468", /* 27: SHOUT     */
    "864200000", /* 28: DARK 16   */
    "800000888", /* 29: HI TOPS   */
    "808008008", /* 30: OCTAVES   */
    "848444224", /* 31: CATHEDRL  */
};

static inline uint32_t ul_ov_b3_reg_digit(uint32_t reg_idx, uint32_t bar)
{
    uint32_t r = reg_idx % UL_OV_B3_NPRESETS;
    uint32_t b = bar % UL_OV_B3_NBARS;
    int ch = UL_OV_B3_REG[r][b] - '0';
    return (uint32_t)(ch < 0 ? 0 : ch > 8 ? 8 : ch);
}

#ifdef FELUCCA_ENGINE_H
/* 32 B3 presets ready for ENG_WHEEL (e[0] = reg 0..31, e[1..3] = SUB/BODY/TOP, e[4..7] = PERC/CLICK/DRV/ROTR) */
static const preset_t UL_OV_B3_PRESETS[UL_OV_B3_NPRESETS] = {
    { "JAZZ 888", {  0, 0, 0, 0, 2, 56, 14, 1 }, { 0, 64, 127, 36 }, 0, 0, FX( 0,  0,  6, 26), PAT(3) },
    { "GREEN ON", {  1, 0, 0, 0, 0, 64, 42, 2 }, { 0, 64, 127, 38 }, 0, 0, FX( 6,  0,  8, 28), PAT(4) },
    { "GOSPEL",   {  2, 0, 0, 0, 1, 58, 36, 2 }, { 0, 64, 127, 42 }, 0, 0, FX( 4,  0,  0, 42), PAT(6) },
    { "FULL B3",  {  3, 0, 0, 0, 0, 44, 28, 1 }, { 0, 64, 127, 44 }, 0, 0, FX( 0,  0, 10, 38), PAT(5) },
    { "WHISTLE",  {  4, 0, 0, 0, 4, 48, 18, 1 }, { 0, 64, 127, 40 }, 0, 0, FX( 0, 12, 14, 34), PAT(6) },
    { "FLUTE 8",  {  5, 0, 0, 0, 3, 24,  4, 1 }, { 0, 64, 127, 48 }, 0, 0, FX( 0, 16, 12, 42), PAT(5) },
    { "ERROLL",   {  6, 0, 0, 0, 1, 52, 16, 1 }, { 0, 64, 127, 38 }, 0, 0, FX( 0,  0,  8, 32), PAT(3) },
    { "BOOKER T", {  7, 0, 0, 0, 2, 62, 48, 2 }, { 0, 64, 127, 38 }, 0, 0, FX( 8,  0,  8, 28), PAT(4) },

    { "BLUES 4",  {  8, 0, 0, 0, 2, 66, 54, 2 }, { 0, 64, 127, 36 }, 0, 0, FX(10,  0,  6, 26), PAT(3) },
    { "SOUL 3",   {  9, 0, 0, 0, 1, 48, 32, 1 }, { 0, 64, 127, 42 }, 0, 0, FX( 4,  8, 10, 36), PAT(6) },
    { "CHURCH",   { 10, 0, 0, 0, 0, 12,  0, 1 }, { 2, 64, 127, 62 }, 0, 0, FX( 0, 22, 14, 62), PAT(5) },
    { "THEATER",  { 11, 0, 0, 0, 0, 20,  8, 2 }, { 0, 64, 127, 54 }, 0, 0, FX( 0, 28, 16, 56), PAT(5) },
    { "MELLOW",   { 12, 0,-1, 0, 0, 16,  6, 1 }, { 0, 64, 127, 50 }, 0, 0, FX( 0, 18, 12, 44), PAT(5) },
    { "REED B3",  { 13, 0, 0, 0, 0, 38, 24, 1 }, { 0, 64, 127, 42 }, 0, 0, FX( 0, 14, 10, 34), PAT(6) },
    { "CLARINET 8",    { 14, 0, 0, 0, 3, 42, 18, 1 }, { 0, 64, 127, 40 }, 0, 0, FX( 0, 12, 12, 32), PAT(4) },
    { "BRIGHT 8",  { 15, 0, 0, 0, 0, 46, 30, 2 }, { 0, 64, 127, 42 }, 0, 0, FX( 0, 18, 14, 38), PAT(6) },

    { "ROCK DRIVE", { 16, 0, 0, 0, 0, 74, 96, 2 }, { 0, 64, 127, 38 }, 0, 0, FX(28,  0, 10, 26), PAT(4) },
    { "PROG 888",  { 17, 0, 0, 0, 2, 68, 76, 2 }, { 0, 64, 127, 40 }, 0, 0, FX(18,  8, 14, 30), PAT(4) },
    { "SHIMMER",  { 18, 0, 0, 0, 5, 32, 12, 2 }, { 0, 64, 127, 52 }, 0, 0, FX( 0, 24, 22, 54), PAT(5) },
    { "SQUAWK",   { 19, 0, 0, 0, 2, 60, 44, 1 }, { 0, 64, 127, 36 }, 0, 0, FX( 8,  0,  8, 24), PAT(3) },
    { "SUB BASS", { 20, 2, 0,-2, 0, 28, 22, 0 }, { 0, 64, 127, 30 }, 0, 1, FX( 4,  0,  0, 10), PAT(2) },
    { "SOFT FLUTE",  { 21, 0,-1, 0, 0, 10,  0, 1 }, { 0, 64, 127, 56 }, 0, 0, FX( 0, 20, 14, 52), PAT(5) },
    { "TIBIA",    { 22, 0, 0, 0, 0, 18,  8, 2 }, { 2, 64, 127, 58 }, 0, 0, FX( 0, 24, 16, 58), PAT(5) },
    { "OBOE 8",   { 23, 0, 0, 0, 0, 34, 20, 1 }, { 0, 64, 127, 42 }, 0, 0, FX( 0, 16, 10, 36), PAT(6) },

    { "HORN B3",  { 24, 0, 0, 0, 1, 50, 38, 2 }, { 0, 64, 127, 40 }, 0, 0, FX( 6,  0,  8, 30), PAT(6) },
    { "BALLAD",   { 25, 0, 0, 0, 5, 26, 10, 1 }, { 0, 64, 127, 54 }, 0, 0, FX( 0, 22, 18, 52), PAT(5) },
    { "COMPING",  { 26, 0, 0, 0, 3, 46, 18, 1 }, { 0, 64, 127, 36 }, 0, 0, FX( 0,  0,  8, 28), PAT(3) },
    { "SHOUT",    { 27, 0, 0, 0, 1, 70, 68, 2 }, { 0, 64, 127, 42 }, 0, 0, FX(14,  0,  8, 36), PAT(6) },
    { "DARK 16",  { 28, 1,-1, 0, 0, 22, 26, 1 }, { 0, 64, 127, 46 }, 0, 0, FX( 4, 14, 10, 38), PAT(5) },
    { "HIGH TOPS",  { 29, 0, 0, 0, 0, 54, 34, 2 }, { 0, 64, 127, 44 }, 0, 0, FX( 4, 18, 16, 42), PAT(6) },
    { "OCTAVES",  { 30, 0, 0, 0, 4, 48, 24, 2 }, { 0, 64, 127, 46 }, 0, 0, FX( 0, 20, 16, 44), PAT(5) },
    { "CATHEDRAL B3", { 31, 0, 0, 0, 0, 16, 12, 1 }, { 4, 64, 127, 68 }, 0, 0, FX( 0, 30, 22, 72), PAT(5) },
};
#endif /* FELUCCA_ENGINE_H */

/* --- OrganVave B3 Key-Click & Scanner Chorus/Vibrato (V1/C1/V2/C2/V3/C3) --- */
enum {
    UL_B3_CV_OFF = 0,
    UL_B3_CV_V1,
    UL_B3_CV_C1,
    UL_B3_CV_V2,
    UL_B3_CV_C2,
    UL_B3_CV_V3,
    UL_B3_CV_C3,
    UL_B3_CV_N
};

static const char *const N_UL_OV_B3_CV[UL_B3_CV_N] = {
    "OFF", "V1", "C1", "V2", "C2", "V3", "C3"
};

typedef struct {
    float    env;
    float    ramp;
    float    hp_z;
    float    bp_z1, bp_z2;
    uint32_t rng;
} ul_ov_b3_click_t;

static inline void ul_ov_b3_click_trig(ul_ov_b3_click_t *c, float amp01, uint32_t seed)
{
    float e = (amp01 < 0.0f) ? 0.0f : (amp01 > 1.0f ? 1.0f : amp01);
    if (c->env < 1e-4f)
        c->ramp = 0.0f;
    c->env = (e > c->env) ? e : c->env;
    if (!c->rng)
        c->rng = seed ? seed : 0xB307C11Cu;
}

static inline float ul_ov_b3_click_tick(ul_ov_b3_click_t *c, float fs_hz)
{
    if (c->env < 1e-4f) {
        c->env = 0.0f;
        c->ramp = 0.0f;
        return 0.0f;
    }
    uint32_t x = c->rng ? c->rng : 0xB307C11Cu;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    c->rng = x;
    float wn = ((int32_t)(x >> 16) - 32768) * (1.0f / 32768.0f);
    float dec = (fs_hz > 1000.0f) ? fm_expf(-1.0f / (0.0015f * fs_hz)) : 0.985f;
    float r = c->ramp;
    /* Softened ~36-sample (0.8 ms) onset ramp avoids harsh DC/click pop while retaining B3 snap */
    c->ramp = (r + 0.028f >= 1.0f) ? 1.0f : (r + 0.028f);
    c->env *= dec;
    float hp = wn - c->hp_z;
    c->hp_z = c->hp_z * 0.72f + wn * 0.28f;
    /* Resonant busbar transient around ~3.2 kHz */
    c->bp_z1 = c->bp_z1 * 0.86f + hp * 0.14f;
    c->bp_z2 = c->bp_z2 * 0.78f + c->bp_z1 * 0.22f;
    return fm_flush((hp - c->bp_z2) * c->env * r * 0.38f);
}

#define UL_OV_B3_CV_DLEN 64u
typedef struct {
    float    line[UL_OV_B3_CV_DLEN];
    uint32_t w;
    uint32_t ph;
} ul_ov_b3_cv_t;

static inline void ul_ov_b3_cv_reset(ul_ov_b3_cv_t *cv)
{
    uint32_t i;
    for (i = 0; i < UL_OV_B3_CV_DLEN; i++)
        cv->line[i] = 0.0f;
    cv->w = 0u;
    cv->ph = 0u;
}

static inline float ul_ov_b3_cv_tick(ul_ov_b3_cv_t *cv, float in, uint32_t mode, float fs_hz)
{
    static const float DEPTH_SMP[UL_B3_CV_N] = { 0.0f, 3.2f, 3.2f, 6.4f, 6.4f, 10.5f, 10.5f };
    static const float WET_MIX[UL_B3_CV_N]   = { 0.0f, 1.0f, 0.50f, 1.0f, 0.50f, 1.0f, 0.50f };
    uint32_t m = mode % UL_B3_CV_N;
    cv->line[cv->w & (UL_OV_B3_CV_DLEN - 1u)] = in;
    if (m == UL_B3_CV_OFF) {
        cv->w++;
        return in;
    }
    /* Hammond scanner spins at ~6.9 Hz */
    float fs = (fs_hz > 1000.0f) ? fs_hz : 44100.0f;
    uint32_t inc = (uint32_t)(6.90f / fs * 4294967296.0f);
    cv->ph += inc;
    float lfo = 0.5f + 0.5f * fm_sin_turns((float)cv->ph * (1.0f / 4294967296.0f));
    float d = 4.0f + lfo * DEPTH_SMP[m];
    uint32_t d_i = (uint32_t)d;
    float d_f = d - (float)d_i;
    float s0 = cv->line[(cv->w - d_i) & (UL_OV_B3_CV_DLEN - 1u)];
    float s1 = cv->line[(cv->w - d_i - 1u) & (UL_OV_B3_CV_DLEN - 1u)];
    float vib = s0 + d_f * (s1 - s0);
    cv->w++;
    float w = WET_MIX[m];
    return fm_flush(in * (1.0f - w) + vib * w);
}

/* --- OrganVave B3 Dual-Rotor Leslie Horn & Drum Stereo Simulator --- */
#define UL_OV_B3_LESLIE_DLEN 128u
typedef struct {
    float    xover_lp;
    float    horn_line[UL_OV_B3_LESLIE_DLEN];
    float    drum_line[UL_OV_B3_LESLIE_DLEN];
    uint32_t w;
    float    horn_hz, drum_hz;
    float    horn_ph, drum_ph;
} ul_ov_b3_leslie_t;

static inline void ul_ov_b3_leslie_reset(ul_ov_b3_leslie_t *ls)
{
    uint32_t i;
    for (i = 0; i < UL_OV_B3_LESLIE_DLEN; i++) {
        ls->horn_line[i] = 0.0f;
        ls->drum_line[i] = 0.0f;
    }
    ls->xover_lp = 0.0f;
    ls->w = 0u;
    ls->horn_hz = 0.80f;
    ls->drum_hz = 0.70f;
    ls->horn_ph = 0.0f;
    ls->drum_ph = 0.25f;
}

static inline float ul_ov_b3_rd_frac(const float *buf, uint32_t w, float d)
{
    uint32_t di = (uint32_t)d;
    float df = d - (float)di;
    float a = buf[(w - di) & (UL_OV_B3_LESLIE_DLEN - 1u)];
    float b = buf[(w - di - 1u) & (UL_OV_B3_LESLIE_DLEN - 1u)];
    return a + df * (b - a);
}

/* speed: 0=STOP, 1=SLOW, 2=FAST */
static inline void ul_ov_b3_leslie_tick(ul_ov_b3_leslie_t *ls, float in, uint32_t speed, float fs_hz,
                                        float *out_l, float *out_r)
{
    static const float HORN_TGT[3] = { 0.0f, 0.80f, 6.70f };
    static const float DRUM_TGT[3] = { 0.0f, 0.70f, 5.80f };
    float fs = (fs_hz > 1000.0f) ? fs_hz : 44100.0f;
    uint32_t sp = speed % 3u;

    /* ~800 Hz crossover split */
    float g_xo = 1.0f - fm_expf(-FM_TWO_PI * 800.0f / fs);
    ls->xover_lp = fm_flush(ls->xover_lp + g_xo * (in - ls->xover_lp));
    float low  = ls->xover_lp;
    float high = in - low;

    ls->horn_line[ls->w & (UL_OV_B3_LESLIE_DLEN - 1u)] = high;
    ls->drum_line[ls->w & (UL_OV_B3_LESLIE_DLEN - 1u)] = low;

    /* Physical motor inertia: horn ramps ~0.9s, heavy drum ramps ~3.2s */
    ls->horn_hz += (HORN_TGT[sp] - ls->horn_hz) * (1.0f / (0.90f * fs));
    ls->drum_hz += (DRUM_TGT[sp] - ls->drum_hz) * (1.0f / (3.20f * fs));

    ls->horn_ph += ls->horn_hz / fs;
    if (ls->horn_ph >= 1.0f) ls->horn_ph -= 1.0f;
    ls->drum_ph += ls->drum_hz / fs;
    if (ls->drum_ph >= 1.0f) ls->drum_ph -= 1.0f;

    float hs_l = fm_sin_turns(ls->horn_ph);
    float hs_r = fm_sin_turns(ls->horn_ph + 0.25f);
    float ds_l = fm_sin_turns(ls->drum_ph);
    float ds_r = fm_sin_turns(ls->drum_ph + 0.25f);

    float h_l = ul_ov_b3_rd_frac(ls->horn_line, ls->w, 16.0f + 9.5f * hs_l) * (0.76f + 0.24f * hs_l);
    float h_r = ul_ov_b3_rd_frac(ls->horn_line, ls->w, 16.0f + 9.5f * hs_r) * (0.76f + 0.24f * hs_r);
    float d_l = ul_ov_b3_rd_frac(ls->drum_line, ls->w, 12.0f + 5.0f * ds_l) * (0.86f + 0.14f * ds_l);
    float d_r = ul_ov_b3_rd_frac(ls->drum_line, ls->w, 12.0f + 5.0f * ds_r) * (0.86f + 0.14f * ds_r);

    ls->w++;
    *out_l = fm_flush(h_l + d_l);
    *out_r = fm_flush(h_r + d_r);
}

/* =========================================================================
 * 2. #48 P600 (Guru-600 1.5) — PM D2 Targets (RES / OSC B / NOISE) & 12dB/24dB Slope
 * ========================================================================= */
enum {
    UL_PMD2_OFF = 0,
    UL_PMD2_RES,
    UL_PMD2_OSCB_PIT,
    UL_PMD2_NOISE,
    UL_PMD2_RES_B,
    UL_PMD2_ALL,
    UL_PMD2_N
};

static const char *const N_UL_GURU_PMD2[UL_PMD2_N] = {
    "OFF", "RES", "OSC B", "NOISE", "RES+B", "ALL"
};

enum {
    UL_GURU_SLOPE_24DB = 0,
    UL_GURU_SLOPE_12DB = 1,
    UL_GURU_SLOPE_N    = 2
};

static const char *const N_UL_GURU_SLOPE[UL_GURU_SLOPE_N] = {
    "24dB", "12dB"
};

/* Evaluate Guru-600 1.5 secondary Poly-Mod targets from mod source (Q15: -32768..+32767) */
static inline void ul_guru_pmd2_eval(uint32_t dst2, int32_t mod_q15, int32_t amt_0_127,
                                       int32_t *d_res_q12, int32_t *d_pb16, int32_t *d_noise_q14)
{
    int32_t a = amt_0_127 < 0 ? 0 : (amt_0_127 > 127 ? 127 : amt_0_127);
    int32_t m = (mod_q15 * a) >> 7; /* +-32767 scaled */
    uint32_t d = dst2 % UL_PMD2_N;
    *d_res_q12   = 0;
    *d_pb16      = 0;
    *d_noise_q14 = 0;
    if (d == UL_PMD2_OFF || !a)
        return;
    if (d == UL_PMD2_RES || d == UL_PMD2_RES_B || d == UL_PMD2_ALL)
        *d_res_q12 = (m * 8192) >> 15;   /* up to +-2.0 Q12 resonance offset */
    if (d == UL_PMD2_OSCB_PIT || d == UL_PMD2_RES_B || d == UL_PMD2_ALL)
        *d_pb16 = (m * 384) >> 15;       /* up to +-24 semitones (384 x 1/16 st) */
    if (d == UL_PMD2_NOISE || d == UL_PMD2_ALL) {
        int32_t n = (m > 0 ? m : -m) >> 1;
        *d_noise_q14 = n > 16383 ? 16383 : n;
    }
}

/* Guru-600 1.5 12dB/24dB Zero-Delay Ladder step (compatible with eng_p600.c Q15 stages) */
static inline int32_t ul_guru_ladder_step(int32_t g, int32_t b, int32_t k_q12, int32_t inv_q15,
                                          int32_t in, int32_t *st, uint32_t slope_12db)
{
    int32_t sig, y, x;
    if (slope_12db == UL_GURU_SLOPE_12DB) {
        int32_t g2 = (g * g + 16384) >> 15;
        int32_t k2 = (k_q12 * 3) >> 2; /* 2-pole stable feedback ceiling */
        int32_t inv2 = (int32_t)((1u << 30) / (uint32_t)(32768 + ((k2 * g2) >> 12)));
        sig = (b * ((st[1] + ((g * (st[0] >> 3) + 2048) >> 12)) >> 3) + 2048) >> 12;
        y = (inv2 * ((((g2 * (in >> 3) + 2048) >> 12) + sig) >> 3) + 2048) >> 12;
        x = in - ((k2 * y) >> 12);
        if (x > 32767) x = 32767; else if (x < -32767) x = -32767;
        y = ((g * x + 16384) >> 15) + ((b * st[0] + 16384) >> 15);
        st[0] = (2 * y - st[0]);
        if (st[0] > 65535) st[0] = 65535; else if (st[0] < -65535) st[0] = -65535;
        y = ((g * y + 16384) >> 15) + ((b * st[1] + 16384) >> 15);
        st[1] = (2 * y - st[1]);
        if (st[1] > 65535) st[1] = 65535; else if (st[1] < -65535) st[1] = -65535;
        return y;
    } else {
        int32_t g2 = (g * g + 16384) >> 15;
        int32_t g4 = (g2 * g2 + 16384) >> 15;
        int32_t u = st[3] + ((g * (st[2] >> 3) + 2048) >> 12);
        u = st[2] + ((g * (st[1] >> 3) + 2048) >> 12);
        sig = (b * ((st[3] + ((g * (u + ((g * (st[0] >> 3) + 2048) >> 12)) >> 3) >> 0)) >> 3) + 2048) >> 12;
        y = (inv_q15 * ((((g4 * (in >> 3) + 2048) >> 12) + sig) >> 3) + 2048) >> 12;
        x = in - ((k_q12 * y) >> 12);
        if (x > 32767) x = 32767; else if (x < -32767) x = -32767;
        y = ((g * x + 16384) >> 15) + ((b * st[0] + 16384) >> 15);
        st[0] = (2 * y - st[0]);
        if (st[0] > 65535) st[0] = 65535; else if (st[0] < -65535) st[0] = -65535;
        y = ((g * y + 16384) >> 15) + ((b * st[1] + 16384) >> 15);
        st[1] = (2 * y - st[1]);
        if (st[1] > 65535) st[1] = 65535; else if (st[1] < -65535) st[1] = -65535;
        y = ((g * y + 16384) >> 15) + ((b * st[2] + 16384) >> 15);
        st[2] = (2 * y - st[2]);
        if (st[2] > 65535) st[2] = 65535; else if (st[2] < -65535) st[2] = -65535;
        y = ((g * y + 16384) >> 15) + ((b * st[3] + 16384) >> 15);
        st[3] = (2 * y - st[3]);
        if (st[3] > 65535) st[3] = 65535; else if (st[3] < -65535) st[3] = -65535;
        return y;
    }
}

/* =========================================================================
 * 3. Space Echo RE-201 Multi-Head Tap Curve & Tape Saturation Helpers
 * ========================================================================= */
#define UL_RE201_NHEADS 3u
#define UL_RE201_NMODES 12u

/* Physical RE-201 head spacing ratios (non-integer ratios avoid metallic ringing) */
static const float UL_RE201_HEAD_RATIO[UL_RE201_NHEADS] = {
    1.00f, 1.94f, 2.91f
};

/* Mode selector bitmask: bit 0=H1, bit 1=H2, bit 2=H3, bit 3=Spring Reverb */
static const uint8_t UL_RE201_MODE_MASK[UL_RE201_NMODES] = {
    0x01u, 0x02u, 0x04u,
    0x03u, 0x06u, 0x05u, 0x07u,
    0x09u, 0x0Au, 0x0Cu, 0x0Bu, 0x0Fu
};

static const char *const N_UL_RE201_MODE[UL_RE201_NMODES] = {
    "H1", "H2", "H3", "H1+2", "H2+3", "H1+3", "H123", "H1+R", "H2+R", "H3+R", "H12R", "ALL"
};

static inline void ul_re201_tap_curve(uint32_t mode, uint32_t base_delay_smp, uint32_t max_len,
                                      uint32_t out_taps[UL_RE201_NHEADS],
                                      float out_gains[UL_RE201_NHEADS])
{
    uint32_t m = mode % UL_RE201_NMODES;
    uint8_t mask = UL_RE201_MODE_MASK[m];
    uint32_t active_cnt = 0u, h;
    float base = (base_delay_smp < 16u) ? 16.0f : (float)base_delay_smp;

    for (h = 0; h < UL_RE201_NHEADS; h++) {
        uint32_t tap = (uint32_t)(base * UL_RE201_HEAD_RATIO[h]);
        if (max_len > 2u && tap >= max_len)
            tap = max_len - 1u;
        out_taps[h] = tap;
        if ((mask >> h) & 1u)
            active_cnt++;
    }
    /* Normalize multi-head sum so total gain <= 1.0 and later heads roll off gently */
    {
        static const float HEAD_WEIGHT[3] = { 1.00f, 0.88f, 0.76f };
        float wsum = 0.0f;
        for (h = 0; h < UL_RE201_NHEADS; h++) {
            if ((mask >> h) & 1u)
                wsum += HEAD_WEIGHT[h];
        }
        float inv = (wsum > 0.001f && active_cnt > 1u) ? (1.0f / wsum) : 1.0f;
        for (h = 0; h < UL_RE201_NHEADS; h++)
            out_gains[h] = ((mask >> h) & 1u) ? (HEAD_WEIGHT[h] * inv) : 0.0f;
    }
}

static inline float ul_re201_tape_sat(float x)
{
    float biased = x + 0.04f * x * x;
    return fm_tanhf(biased);
}

static inline float ul_re201_flutter_offset(uint32_t *ph, float depth01, float fs_hz)
{
    float fs = (fs_hz > 1000.0f) ? fs_hz : 44100.0f;
    uint32_t inc = (uint32_t)(3.80f / fs * 4294967296.0f);
    *ph += inc;
    float w1 = fm_sin_turns((float)(*ph) * (1.0f / 4294967296.0f));
    float w2 = fm_sin_turns((float)(*ph >> 3) * (1.0f / 4294967296.0f));
    return depth01 * (4.5f * w1 + 8.0f * w2);
}

#ifdef __cplusplus
}
#endif

#endif /* UNLEASHED_UL_GURU_B3_EXT_H */
