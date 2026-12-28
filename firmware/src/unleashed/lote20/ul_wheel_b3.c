/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Lote 5C: #7 WHEEL (ENG_WHEEL_UL) — OrganVave B3 Upgrades
 * Wraps upstream firmware/engines/src/eng_wheel.c without modifying the
 * Felucca-Engines submodule:
 *   - 32 curated B3 registrations & 32 B3 presets (UL_OV_B3_PRESETS)
 *   - 9-drawbar Q15 gain table (UL_OV_B3_LV_Q15)
 *   - Multi-contact key-click transient (ul_ov_b3_click_t)
 *   - 9-stage Scanner Chorus/Vibrato V1..V3, C1..C3 (ul_ov_b3_cv_t)
 *   - Dual-rotor Leslie Horn/Drum crossover + stereo Doppler/AM (ul_ov_b3_leslie_t)
 */
#ifndef UNLEASHED_UL_WHEEL_B3_C
#define UNLEASHED_UL_WHEEL_B3_C

#include "ul_guru_b3_ext.h"

static int32_t wheel_b3_side[NPART][CTL];
static uint8_t wheel_b3_sd[NPART];

static ul_ov_b3_click_t wheel_b3_click[NPART][NVOICE];
static ul_ov_b3_cv_t    wheel_b3_cv[NPART];
static ul_ov_b3_leslie_t wheel_b3_leslie[NPART];
static uint8_t          wheel_b3_init[NPART];
static int32_t          wheel_b3_rwet[NPART];
static fm_adaa2_t       wheel_b3_drv_adaa[NPART][NVOICE];
static dsp_hiir_2x_t    wheel_b3_hiir_up[NPART][NVOICE];
static dsp_hiir_2x_t    wheel_b3_hiir_dn[NPART][NVOICE];
static uint16_t         wheel_b3_fade_pos[NPART][NVOICE];
static uint16_t         wheel_b3_fade_len[NPART][NVOICE];
static uint16_t         wheel_b3_perc_pos[NPART][NVOICE];
static uint16_t         wheel_b3_perc_len[NPART][NVOICE];
static int32_t          wheel_b3_perc_start[NPART][NVOICE];

/* Cubic Hermite4 Scanner Chorus/Vibrato (replaces linear delay read in ul_guru_b3_ext.h) */
static inline float wheel_cv_tick_h4(ul_ov_b3_cv_t *cv, float in, uint32_t mode, float fs_hz)
{
    static const float DEPTH_SMP[UL_B3_CV_N] = { 0.0f, 3.2f, 3.2f, 6.4f, 6.4f, 10.5f, 10.5f };
    static const float WET_MIX[UL_B3_CV_N]   = { 0.0f, 1.0f, 0.50f, 1.0f, 0.50f, 1.0f, 0.50f };
    uint32_t m = mode % UL_B3_CV_N;
    uint32_t mask = UL_OV_B3_CV_DLEN - 1u;
    cv->line[cv->w & mask] = in;
    if (m == UL_B3_CV_OFF) {
        cv->w++;
        return in;
    }
    float fs = (fs_hz > 1000.0f) ? fs_hz : 44100.0f;
    uint32_t inc = (uint32_t)(6.90f / fs * 4294967296.0f);
    cv->ph += inc;
    float lfo = 0.5f + 0.5f * fm_sin_turns((float)cv->ph * (1.0f / 4294967296.0f));
    float d = 4.0f + lfo * DEPTH_SMP[m];
    uint32_t di = (uint32_t)d;
    float df = d - (float)di;
    float s0 = cv->line[(cv->w - di + 1u) & mask];
    float s1 = cv->line[(cv->w - di)      & mask];
    float s2 = cv->line[(cv->w - di - 1u) & mask];
    float s3 = cv->line[(cv->w - di - 2u) & mask];
    float vib = fm_hermite4(df, s0, s1, s2, s3);
    cv->w++;
    float w = WET_MIX[m];
    return fm_flush(in * (1.0f - w) + vib * w);
}

static inline float wheel_leslie_rd_h4(const float *buf, uint32_t w, float d)
{
    uint32_t mask = UL_OV_B3_LESLIE_DLEN - 1u;
    uint32_t di = (uint32_t)d;
    float df = d - (float)di;
    return fm_hermite4(df,
                       buf[(w - di + 1u) & mask],
                       buf[(w - di)      & mask],
                       buf[(w - di - 1u) & mask],
                       buf[(w - di - 2u) & mask]);
}

/* Cubic Hermite4 Dual-Rotor Leslie Horn & Drum Stereo Simulator */
static inline void wheel_leslie_tick_h4(ul_ov_b3_leslie_t *ls, float in, uint32_t speed, float fs_hz,
                                        float *out_l, float *out_r)
{
    static const float HORN_TGT[3] = { 0.0f, 0.80f, 6.70f };
    static const float DRUM_TGT[3] = { 0.0f, 0.70f, 5.80f };
    float fs = (fs_hz > 1000.0f) ? fs_hz : 44100.0f;
    uint32_t sp = speed % 3u;
    float g_xo = 1.0f - fm_expf(-FM_TWO_PI * 800.0f / fs);
    ls->xover_lp = fm_flush(ls->xover_lp + g_xo * (in - ls->xover_lp));
    float low  = ls->xover_lp;
    float high = in - low;
    uint32_t mask = UL_OV_B3_LESLIE_DLEN - 1u;
    ls->horn_line[ls->w & mask] = high;
    ls->drum_line[ls->w & mask] = low;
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
    float h_l = wheel_leslie_rd_h4(ls->horn_line, ls->w, 16.0f + 9.5f * hs_l) * (0.76f + 0.24f * hs_l);
    float h_r = wheel_leslie_rd_h4(ls->horn_line, ls->w, 16.0f + 9.5f * hs_r) * (0.76f + 0.24f * hs_r);
    float d_l = wheel_leslie_rd_h4(ls->drum_line, ls->w, 12.0f + 5.0f * ds_l) * (0.86f + 0.14f * ds_l);
    float d_r = wheel_leslie_rd_h4(ls->drum_line, ls->w, 12.0f + 5.0f * ds_r) * (0.86f + 0.14f * ds_r);
    ls->w++;
    *out_l = fm_flush(h_l + d_l);
    *out_r = fm_flush(h_r + d_r);
}

#define UL_WHEEL_B3_NPRESETS 55u

static const char *const N_UL_WHEEL_B3_REG[UL_WHEEL_B3_NPRESETS] = {
    "JAZZ 888", "GREEN ON", "GOSPEL",  "FULL B3", "WHISTLE", "FLUTE 8", "ERROLL",  "BOOKER T",
    "BLUES 4",  "SOUL 3",   "CHURCH",  "THEATER", "MELLOW",  "REED B3", "CLARI",   "BRITE 8",
    "ROCK DRV", "PROG 88",  "SHIMMER", "SQUAWK",  "SUB BASS","SOFT FL", "TIBIA",   "OBOE 8",
    "HORN B3",  "BALLAD",   "COMPING", "SHOUT",   "DARK 16", "HI TOPS", "OCTAVES", "CATHEDRL",
    /* 32..51: OSS setBfree-inspired Jazz, Gospel, Rock, Prog, Theater & Pipe registrations */
    "MCGRIFF",  "PATTON",   "DR LONNY","CHURCH2", "AMEN B3", "PRAISE",  "JON LORD","EMERSON",
    "WAKEMAN",  "DOORSTOP", "THEATER2","KINURA",  "PRINCPL", "MIXTURE", "DIAPASN", "BOURDON",
    "FARFISA",  "COMBO 60", "PEDAL 16","FULL SWELL",
    "BLUES B3", "HARD ORG", "PROG B3"
};

/* 52 authentic 9-drawbar registrations: 16' 5 1/3' 8' 4' 2 2/3' 2' 1 3/5' 1 1/3' 1' */
static const char UL_WHEEL_B3_REG[UL_WHEEL_B3_NPRESETS][UL_OV_B3_NBARS + 1u] = {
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
    /* 32..51: setBfree Jazz/Gospel/Rock/Prog/Theater/Pipe */
    "888000004", /* 32: MCGRIFF   (Jimmy McGriff) */
    "868000006", /* 33: PATTON    (Big John Patton) */
    "888300005", /* 34: DR LONNY  (Lonnie Smith) */
    "888440408", /* 35: CHURCH2   (Gospel Church II) */
    "888840448", /* 36: AMEN B3   (Gospel Shout) */
    "688642006", /* 37: PRAISE    (Sunday Praise) */
    "888642448", /* 38: JON LORD  (Classic Rock Crunch) */
    "888884468", /* 39: EMERSON   (Prog Lead) */
    "848644246", /* 40: WAKEMAN   (Symphonic Prog) */
    "888866688", /* 41: DOORSTOP  (Full Overdrive) */
    "808060408", /* 42: THEATER2  (Cinema Tibia) */
    "008060806", /* 43: KINURA    (Theater Reed) */
    "008644200", /* 44: PRINCPL   (Pipe Principal) */
    "004466644", /* 45: MIXTURE   (Pipe Mixture IV) */
    "008844000", /* 46: DIAPASN   (Open Diapason) */
    "804020000", /* 47: BOURDON   (16' Bourdon) */
    "008808808", /* 48: FARFISA   (60s Transistor) */
    "006808088", /* 49: COMBO 60  (Vox/Combo Bright) */
    "860000000", /* 50: PEDAL 16  (Bass Pedals) */
    "868644446", /* 51: FULL SWELL(Warm Full Swell) */
    "888400004", /* 52: BLUES B3  (Classic Rock Blues) */
    "888864248", /* 53: HARD ORG  (Hard Rock Overdrive) */
    "888846468", /* 54: PROG B3   (Arena Prog Rock) */
};

static inline uint32_t ul_wheel_b3_reg_digit(uint32_t reg_idx, uint32_t bar)
{
    uint32_t r = reg_idx % UL_WHEEL_B3_NPRESETS;
    uint32_t b = bar % UL_OV_B3_NBARS;
    int ch = UL_WHEEL_B3_REG[r][b] - '0';
    return (uint32_t)(ch < 0 ? 0 : ch > 8 ? 8 : ch);
}

static const preset_t UL_WHEEL_B3_PRESETS[UL_WHEEL_B3_NPRESETS] = {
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

    /* 32..51: setBfree-inspired Jazz, Gospel, Rock, Prog, Theater & Pipe */
    { "JIMMY MCGRIFF", { 32, 0, 0, 0, 2, 58, 22, 1 }, { 0, 64, 127, 36 }, 0, 0, FX( 4, 42,  6, 26), PAT(3) },
    { "BIG JOHN B3",   { 33, 0, 0, 0, 1, 60, 28, 2 }, { 0, 64, 127, 38 }, 0, 0, FX( 6, 62,  6, 28), PAT(4) },
    { "DR LONNIE",     { 34, 0, 0, 0, 2, 64, 34, 2 }, { 0, 64, 127, 36 }, 0, 0, FX( 8, 84,  8, 30), PAT(3) },
    { "SUNDAY CHURCH", { 35, 0, 0, 0, 0, 48, 32, 2 }, { 0, 64, 127, 44 }, 0, 0, FX( 4, 64,  8, 44), PAT(6) },
    { "GOSPEL AMEN",   { 36, 0, 0, 0, 1, 56, 44, 2 }, { 0, 64, 127, 42 }, 0, 0, FX( 8, 88,  8, 46), PAT(6) },
    { "PRAISE CHORDS", { 37, 0, 0, 0, 5, 42, 24, 1 }, { 0, 64, 127, 46 }, 0, 0, FX( 0, 48, 10, 48), PAT(5) },
    { "JON LORD DRV",  { 38, 0, 0, 0, 0, 78,108, 2 }, { 0, 64, 127, 36 }, 0, 0, FX(24, 20, 10, 24), PAT(4) },
    { "EMERSON PROG",  { 39, 0, 0, 0, 2, 72, 84, 2 }, { 0, 64, 127, 38 }, 0, 0, FX(16, 44, 12, 28), PAT(4) },
    { "WAKEMAN SYMPH", { 40, 0, 0, 0, 4, 46, 36, 1 }, { 2, 64, 127, 50 }, 0, 0, FX( 6, 70, 16, 54), PAT(5) },
    { "DOORSTOP FULL", { 41, 0, 0, 0, 0, 82,118, 2 }, { 0, 64, 127, 38 }, 0, 0, FX(28, 50, 12, 32), PAT(4) },
    { "CINEMA TIBIA",  { 42, 0, 0, 0, 0, 16,  8, 2 }, { 2, 64, 127, 58 }, 0, 0, FX( 0, 96, 16, 60), PAT(5) },
    { "KINURA REED",   { 43, 0, 0, 0, 0, 44, 24, 1 }, { 0, 64, 127, 42 }, 0, 0, FX( 0, 54, 12, 40), PAT(6) },
    { "PIPE PRINCPL",  { 44, 0, 0, 0, 0,  8,  0, 0 }, { 4, 64, 127, 64 }, 0, 0, FX( 0, 18, 18, 68), PAT(5) },
    { "PIPE MIXTURE",  { 45, 0, 0, 0, 0, 10,  4, 0 }, { 4, 64, 127, 68 }, 0, 0, FX( 0, 22, 20, 72), PAT(5) },
    { "OPEN DIAPASON", { 46, 0, 0, 0, 0,  6,  0, 0 }, { 6, 64, 127, 70 }, 0, 0, FX( 0, 16, 16, 66), PAT(5) },
    { "BOURDON 16",    { 47, 1, 0,-1, 0,  8,  0, 0 }, { 4, 64, 127, 60 }, 0, 1, FX( 0,  0, 10, 48), PAT(8) },
    { "FARFISA 60S",   { 48, 0, 0, 0, 0, 52, 46, 1 }, { 0, 64, 127, 26 }, 0, 0, FX(10, 68, 12, 30), PAT(4) },
    { "COMBO ORGAN",   { 49, 0, 0, 0, 0, 60, 58, 1 }, { 0, 64, 127, 28 }, 0, 0, FX(14, 48, 10, 28), PAT(6) },
    { "B3 PEDAL BASS", { 50, 2, 0,-2, 0, 24, 28, 0 }, { 0, 64, 127, 34 }, 0, 1, FX( 6,  0,  0, 12), PAT(2) },
    { "FULL SWELL B3", { 51, 0, 0, 0, 1, 48, 42, 2 }, { 2, 64, 127, 48 }, 0, 0, FX( 6, 86, 14, 46), PAT(5) },
    { "BLUES ROCK B3", { 52, 0, 0, 0, 1, 68, 76, 2 }, { 0, 64, 127, 40 }, 0, 0, FX(14, 62, 12, 34), PAT(6) },
    { "HARD ROCK ORGAN", { 53, 0, 0, 0, 0, 82,114, 2 }, { 0, 64, 127, 36 }, 0, 0, FX(26, 38, 12, 28), PAT(4) },
    { "PROG ARENA B3", { 54, 0, 0, 0, 2, 74, 88, 2 }, { 0, 64, 127, 38 }, 0, 0, FX(18, 74, 16, 40), PAT(4) },
};

typedef struct {
    uint8_t custom_en;
    uint8_t bars[9];
    uint8_t cv_override;  /* 0=auto(legacy P_FTYPE/P_CHOR), 1..7=UL_B3_CV_OFF..C3 */
    uint8_t leslie_mic;   /* 0=auto(legacy P_FTYPE), 1..3=CLOSE/MID/FAR */
} wheel_b3_custom_t;

static wheel_b3_custom_t wheel_b3_custom[NTRK];

static inline int32_t wheel_ul_level(const int16_t *p, uint32_t k)
{
    int32_t d = (int32_t)ul_wheel_b3_reg_digit((uint32_t)p[P_E0], k);
    d += k < 2u ? p[P_E1] : k < 4u ? p[P_E2] : p[P_E3];
    return clamp(d, 0, 8);
}

static inline int32_t wheel_ul_level_trk(uint32_t ti, const int16_t *p, uint32_t k)
{
    uint32_t t = ti % NTRK;
    if (wheel_b3_custom[t].custom_en && k < 9u) {
        int32_t d = (int32_t)wheel_b3_custom[t].bars[k];
        return clamp(d, 0, 8);
    }
    return wheel_ul_level(p, k);
}

static void ul_wheel_b3_reset(uint32_t ti)
{
    uint32_t t = ti % NTRK, k;
    wheel_b3_custom[t].custom_en = 0u;
    for (k = 0u; k < 9u; k++) wheel_b3_custom[t].bars[k] = 0u;
    wheel_b3_custom[t].cv_override = 0u;
    wheel_b3_custom[t].leslie_mic = 0u;
}

static void ul_wheel_b3_set_custom(uint32_t ti, uint8_t en, const uint8_t bars9[9],
                                   uint8_t cv_ovr, uint8_t mic_ovr)
{
    uint32_t t = ti % NTRK, k;
    wheel_b3_custom[t].custom_en = en ? 1u : 0u;
    if (bars9) {
        for (k = 0u; k < 9u; k++)
            wheel_b3_custom[t].bars[k] = bars9[k] > 8u ? 8u : bars9[k];
    }
    wheel_b3_custom[t].cv_override = cv_ovr > 7u ? 7u : cv_ovr;
    wheel_b3_custom[t].leslie_mic = mic_ovr > 3u ? 3u : mic_ovr;
}

static void ul_wheel_b3_set_bar(uint32_t ti, uint8_t bar, uint8_t lvl0_8)
{
    uint32_t t = ti % NTRK;
    if (bar >= 9u) return;
    if (!wheel_b3_custom[t].custom_en) {
        uint32_t k;
        for (k = 0u; k < 9u; k++)
            wheel_b3_custom[t].bars[k] = (uint8_t)wheel_ul_level(trk[t].p, k);
        wheel_b3_custom[t].custom_en = 1u;
    }
    wheel_b3_custom[t].bars[bar] = lvl0_8 > 8u ? 8u : lvl0_8;
}

static void ul_wheel_b3_get(uint32_t ti, wheel_b3_custom_t *out)
{
    if (!out) return;
    *out = wheel_b3_custom[ti % NTRK];
}

static void wheel_ul_ensure_part(uint32_t p_idx)
{
    if (!wheel_b3_init[p_idx]) {
        uint32_t vi;
        ul_ov_b3_cv_reset(&wheel_b3_cv[p_idx]);
        ul_ov_b3_leslie_reset(&wheel_b3_leslie[p_idx]);
        wheel_b3_rwet[p_idx] = 0;
        for (vi = 0u; vi < NVOICE; vi++) {
            fm_adaa2_init(&wheel_b3_drv_adaa[p_idx][vi]);
            dsp_hiir_2x_init(&wheel_b3_hiir_up[p_idx][vi]);
            dsp_hiir_2x_init(&wheel_b3_hiir_dn[p_idx][vi]);
            wheel_b3_click[p_idx][vi].env = 0.0f;
            wheel_b3_click[p_idx][vi].ramp = 0.0f;
            wheel_b3_click[p_idx][vi].hp_z = 0.0f;
            wheel_b3_click[p_idx][vi].bp_z1 = 0.0f;
            wheel_b3_click[p_idx][vi].bp_z2 = 0.0f;
            wheel_b3_click[p_idx][vi].rng = 0u;
            wheel_b3_fade_pos[p_idx][vi] = 0u;
            wheel_b3_fade_len[p_idx][vi] = 0u;
            wheel_b3_perc_pos[p_idx][vi] = 0u;
            wheel_b3_perc_len[p_idx][vi] = 0u;
            wheel_b3_perc_start[p_idx][vi] = 0;
        }
        wheel_b3_init[p_idx] = 1u;
    }
}

static void wheel_ul_block(track_t *t)
{
    uint32_t p_idx = drw_part(t);
    drw_trk_t *T = &drw_t[p_idx];
    const int16_t *p = t->p;
    uint32_t k, perc = (uint32_t)p[P_E4] % 7u, rot = (uint32_t)p[P_E7] % 3u;
    int32_t s = 0, lv[DRW_NP];
    uint32_t norm;

    uint32_t ti_c = (uint32_t)(t - trk) % NTRK;
    wheel_ul_ensure_part(p_idx);
    for (k = 0; k < DRW_NP; k++) {
        lv[k] = (perc && k == DRW_NP - 1u) ? 0 : (int32_t)UL_OV_B3_LV_Q15[wheel_ul_level_trk(ti_c, p, k)];
        s += lv[k];
    }
    norm = (uint32_t)(2u * 39322u * 32768u) / (uint32_t)(s + 49152);
    if (perc == 1u || perc == 2u || perc == 5u || perc == 6u)
        norm = (norm * 23170u) >> 15;
    for (k = 0; k < DRW_NP; k++)
        T->g[k] = (int32_t)(((uint32_t)lv[k] * norm) >> 15);
    T->pk = perc ? (int32_t)(3u + ((perc - 1u) & 1u)) : DRW_NP;
    T->plev = (perc == 3u || perc == 4u) ? 12000 : 24000;
    T->pdec = perc >= 5u ? FE_WHEEL_PDEC_SLOW : FE_WHEEL_PDEC_FAST;
    T->clk = p[P_E5] * 180;
    if (p[P_E6]) {
        T->dg = 256 + p[P_E6] * 6;
        T->dcomp = (6 * 256 * 256) / (512 + T->dg);
    } else {
        T->dg = 0;
    }
    wheel_b3_rwet[p_idx] += ((rot ? 32767 : 0) - wheel_b3_rwet[p_idx]) >> (5 + FE_OCT);
    T->rwet = wheel_b3_rwet[p_idx];
}

static void wheel_ul_note_on(track_t *t, voice_t *v)
{
    uint32_t p_idx = drw_part(t);
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE, k, held = 0u;
    drw_vc_t *V = &drw_v[p_idx][vi];
    float clk_amp;
    int32_t prev_perc;

    wheel_ul_ensure_part(p_idx);
    for (k = 0; k < NVOICE; k++)
        if (&t->v[k] != v && t->v[k].active && t->v[k].gate && t->v[k].stage != 4u)
            held = 1u;
    if (!V->init) {
        for (k = 0; k < DRW_NP; k++)
            V->ph[k] = (k * 0x9E3779B9u) ^ (vi * 0x7F4A7C15u);
        V->nz = 0x13579BDF + (int32_t)vi;
        V->init = 1;
    }
    prev_perc = V->perc;
    V->perc = held ? 0 : 32767;
    wheel_b3_perc_start[p_idx][vi] = (v->env_out > 0) ? prev_perc : 0;
    wheel_b3_perc_pos[p_idx][vi] = 0u;
    wheel_b3_perc_len[p_idx][vi] = (!held || prev_perc > 0) ? (uint16_t)((FS * 20u + 5000u) / 10000u) : 0u;
    if (t->p[P_ATK] == 0 && v->env_out == 0) {
        wheel_b3_fade_pos[p_idx][vi] = 0u;
        wheel_b3_fade_len[p_idx][vi] = (uint16_t)((FS * 15u + 5000u) / 10000u);
    } else if (v->env_out == 0) {
        wheel_b3_fade_pos[p_idx][vi] = 0u;
        wheel_b3_fade_len[p_idx][vi] = 0u;
    }
    V->clk = 0;
    V->hp = 0;
    V->gate = 1;
    clk_amp = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    ul_ov_b3_click_trig(&wheel_b3_click[p_idx][vi], clk_amp,
                        0xB307C11Cu ^ (vi * 0x9E3779B9u) ^ (v->age * 2654435761u));
}

static void wheel_ul_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t p_idx = drw_part(t);
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    const drw_trk_t *T = &drw_t[p_idx];
    drw_vc_t *V = &drw_v[p_idx][vi];
    ul_ov_b3_click_t *clk = &wheel_b3_click[p_idx][vi];
    int32_t acc[CTL], perc1, perc_eff;
    uint32_t i, k;
    float clk_scale;

    if (n > CTL)
        n = CTL;
    for (i = 0; i < n; i++)
        acc[i] = 0;
    perc1 = (int32_t)(((uint32_t)V->perc * T->pdec) >> 16);
    perc_eff = perc1;
    if (wheel_b3_perc_pos[p_idx][vi] < wheel_b3_perc_len[p_idx][vi]) {
        uint32_t ppos = (uint32_t)wheel_b3_perc_pos[p_idx][vi] + n;
        uint32_t plen = (uint32_t)wheel_b3_perc_len[p_idx][vi];
        int32_t pstart = wheel_b3_perc_start[p_idx][vi];
        if (ppos > plen) ppos = plen;
        perc_eff = pstart + (int32_t)(((int64_t)(perc1 - pstart) * (int64_t)ppos) / (int64_t)plen);
        wheel_b3_perc_pos[p_idx][vi] = (uint16_t)ppos;
    }
    for (k = 0; k < DRW_NP; k++) {
        uint32_t x = m->inc, inc, ph = V->ph[k];
        int32_t g1 = T->g[k], g0 = V->gp[k];
        if ((int32_t)k == T->pk)
            g1 += mulq15(T->plev, perc_eff);
        while (x > DRW_FOLD_LIM[k])
            x >>= 1;
        inc = drw_ratio(k, x);
        V->gp[k] = g1;
        if (!g0 && !g1) {
            V->ph[k] = ph + inc * n;
            continue;
        }
        if (g0 == g1) {
            for (i = 0; i < n; i++) {
                ph += inc;
                acc[i] += (sine_i(ph) * g1) >> 15;
            }
        } else {
            int32_t gq = g0 << 5, dg = g1 - g0;
            for (i = 0; i < n; i++) {
                ph += inc;
                gq += dg;
                acc[i] += (sine_i(ph) * (gq >> 5)) >> 15;
            }
        }
        V->ph[k] = ph;
    }
    V->perc = perc1;

    if (wheel_b3_fade_pos[p_idx][vi] < wheel_b3_fade_len[p_idx][vi]) {
        uint32_t fpos = wheel_b3_fade_pos[p_idx][vi];
        uint32_t flen = wheel_b3_fade_len[p_idx][vi];
        for (i = 0; i < n; i++) {
            if (fpos < flen) {
                acc[i] = (int32_t)(((int64_t)acc[i] * (int64_t)fpos) / (int64_t)flen);
                fpos++;
            }
        }
        wheel_b3_fade_pos[p_idx][vi] = (uint16_t)fpos;
    }

    if (V->gate && !v->gate) {
        V->gate = 0;
        clk_scale = (float)clamp(t->p[P_E5], 0, 127) * (0.15f / 127.0f);
        ul_ov_b3_click_trig(clk, clk_scale, 0xB307C11Cu ^ (vi * 0x7F4A7C15u));
    }
    if (clk->env > 1e-4f) {
        for (i = 0; i < n; i++) {
            float cy = ul_ov_b3_click_tick(clk, (float)FS);
            acc[i] += (int32_t)(cy * 17500.0f);
        }
    }
    /* Drive is applied post-bus in wheel_ul_post() 122 tube stage for authentic chord intermodulation. */
    for (i = 0; i < n; i++)
        out[i] += shl(voice_amp(acc[i] >> 1, m, i), 1);
}

static uint32_t wheel_ul_post(track_t *t, int32_t *out, uint32_t n)
{
    uint32_t p_idx = drw_part(t), i;
    uint32_t rot = (uint32_t)t->p[P_E7] % 3u;
    uint32_t cv_mode = UL_B3_CV_OFF;
    float rwet_f;
    int any = 0;

    wheel_ul_ensure_part(p_idx);
    wheel_b3_sd[p_idx] = 0u;
    if (n == 0u || n > CTL)
        return 0u;

    uint32_t ti_c = (uint32_t)(t - trk) % NTRK;
    if (wheel_b3_custom[ti_c].custom_en && wheel_b3_custom[ti_c].cv_override > 0u) {
        uint32_t cm = (uint32_t)(wheel_b3_custom[ti_c].cv_override - 1u);
        cv_mode = cm < UL_B3_CV_N ? cm : UL_B3_CV_OFF;
    } else if (t->p[P_FTYPE] == 1)
        cv_mode = UL_B3_CV_C2;
    else if (t->p[P_FTYPE] == 2)
        cv_mode = UL_B3_CV_C3;
    else if (t->p[P_CHOR] > 0)
        cv_mode = 1u + ((uint32_t)clamp(t->p[P_CHOR], 1, 127) * (UL_B3_CV_N - 2u)) / 127u;

    for (i = 0; i < n; i++) {
        if (out[i] != 0) {
            any = 1;
            break;
        }
    }
    if (!any && wheel_b3_rwet[p_idx] == 0)
        return 0u;

    rwet_f = (float)wheel_b3_rwet[p_idx] * (1.0f / 32768.0f);
    /* v5.30 Nord Electro 7-inspired: global polyphonic 122 tube overdrive pre-Leslie + horn-angle directional LPF + 3 mic distances */
    static uint32_t b3_wind_rng[NPART];
    static float b3_wind_lp1[NPART], b3_wind_lp2[NPART], b3_wind_env[NPART];
    static uint8_t b3_last_reg[NPART];
    static fm_adaa2_t b3_122_adaa[NPART];
    static float b3_horn_lp_l[NPART], b3_horn_lp_r[NPART];
    static float b3_122_dcx[NPART], b3_122_dcy[NPART];
    uint8_t cur_reg = (uint8_t)clamp(t->p[P_E0], 0, UL_WHEEL_B3_NPRESETS - 1);
    if (b3_last_reg[p_idx] != cur_reg) {
        b3_last_reg[p_idx] = cur_reg;
        b3_wind_lp1[p_idx] = 0.0f;
        b3_wind_lp2[p_idx] = 0.0f;
        b3_wind_env[p_idx] = 0.0f;
        b3_horn_lp_l[p_idx] = 0.0f;
        b3_horn_lp_r[p_idx] = 0.0f;
        b3_122_dcx[p_idx] = 0.0f;
        b3_122_dcy[p_idx] = 0.0f;
    }
    uint32_t wrng = b3_wind_rng[p_idx] ? b3_wind_rng[p_idx] : (0x57494E44u + p_idx * 97u);
    float wlp1 = b3_wind_lp1[p_idx], wlp2 = b3_wind_lp2[p_idx], wenv = b3_wind_env[p_idx];
    float hlp_l = b3_horn_lp_l[p_idx], hlp_r = b3_horn_lp_r[p_idx];
    float dcx = b3_122_dcx[p_idx], dcy = b3_122_dcy[p_idx];
    float drv122 = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);
    float tube_g = 1.0f + drv122 * 2.15f;
    float tube_comp = 1.0f / (1.0f + drv122 * 0.65f);
    /* 3 mic distance modes: CLOSE (wide swish), MID (balanced), FAR (roomy soft treble) */
    uint32_t mic_dist = (wheel_b3_custom[ti_c].custom_en && wheel_b3_custom[ti_c].leslie_mic > 0u)
                            ? (uint32_t)((wheel_b3_custom[ti_c].leslie_mic - 1u) % 3u)
                            : (uint32_t)(clamp(t->p[P_FTYPE], 0, 2));
    float swish_base = (mic_dist == 0u) ? 0.78f : (mic_dist == 1u ? 0.64f : 0.46f);
    float width_mul  = (mic_dist == 0u) ? 1.15f : (mic_dist == 1u ? 1.00f : 0.72f);
    float wind_g = (rot == 2u) ? (0.0012f * rwet_f) : (rot == 1u ? (0.0004f * rwet_f) : 0.0f);
    for (i = 0; i < n; i++) {
        float x = (float)out[i] * (1.0f / 32768.0f);
        float cv_out = wheel_cv_tick_h4(&wheel_b3_cv[p_idx], x, cv_mode, (float)FS);
        /* Global polyphonic Leslie 122 tube stage (intermodulation across full chord!) */
        if (drv122 > 0.02f) {
            float tx = cv_out * tube_g;
            float asym = 0.08f * drv122 * tx * tx / (1.0f + tx * tx);
            float ty = fm_tanh_adaa2(tx + asym, &b3_122_adaa[p_idx]) * tube_comp;
            float td = ty - dcx + 0.996f * dcy; dcx = ty; dcy = td;
            cv_out = cv_out * (1.0f - 0.55f * drv122) + td * (0.55f * drv122);
        }
        float ls_l = cv_out, ls_r = cv_out;
        wheel_leslie_tick_h4(&wheel_b3_leslie[p_idx], cv_out, rot, (float)FS, &ls_l, &ls_r);
        /* Horn-angle directional LPF ("swish") driven by Leslie rotor phase */
        float h_ang = wheel_b3_leslie[p_idx].horn_ph;
        float cl = swish_base + 0.22f * (0.5f + 0.5f * fm_sin_turns(h_ang));
        float cr = swish_base + 0.22f * (0.5f + 0.5f * fm_sin_turns(h_ang + 0.35f));
        if (cl > 0.98f) cl = 0.98f;
        if (cr > 0.98f) cr = 0.98f;
        hlp_l += cl * (ls_l - hlp_l);
        hlp_r += cr * (ls_r - hlp_r);
        ls_l = hlp_l;
        ls_r = hlp_r;
        /* v5.38: gated aerodynamic rotor whoosh (120-480 Hz BP, silent when idle, no audio-rate ring-mod) */
        float ax = (x < 0.0f) ? -x : x;
        wenv += (ax > wenv ? 0.02f : 0.0005f) * (ax - wenv);
        float wind_air = 0.0f;
        if (wind_g > 1e-6f && wenv > 1e-4f) {
            wrng = wrng * 1664525u + 1013904223u;
            float wn = ((float)(int32_t)(wrng >> 16) - 32768.0f) * (1.0f / 32768.0f);
            wlp1 += 0.068f * (wn - wlp1);   /* ~480 Hz LP */
            wlp2 += 0.017f * (wlp1 - wlp2); /* ~120 Hz HP */
            float eg = wenv * 6.0f;
            if (eg > 1.0f) eg = 1.0f;
            wind_air = (wlp1 - wlp2) * wind_g * eg;
        }
        float mid = cv_out + rwet_f * (0.5f * (ls_l + ls_r) - cv_out);
        float side = rwet_f * (0.5f * (ls_l - ls_r) * width_mul) + wind_air;
        out[i] = (int32_t)(fm_flush(mid) * 1.12f * 32768.0f);
        wheel_b3_side[p_idx][i] = (int32_t)(fm_flush(side) * 1.12f * 32768.0f);
    }
    b3_wind_rng[p_idx] = wrng;
    b3_wind_lp1[p_idx] = fm_flush(wlp1);
    b3_wind_lp2[p_idx] = fm_flush(wlp2);
    b3_wind_env[p_idx] = fm_flush(wenv);
    b3_horn_lp_l[p_idx] = fm_flush(hlp_l);
    b3_horn_lp_r[p_idx] = fm_flush(hlp_r);
    b3_122_dcx[p_idx] = fm_flush(dcx);
    b3_122_dcy[p_idx] = fm_flush(dcy);
    if (wheel_b3_rwet[p_idx] > 0)
        wheel_b3_sd[p_idx] = 1u;
    return 0u;
}

static const engine_t ENG_WHEEL_UL = {
    .name = "TONEWHEEL",
    .page_title = {"BARS", "TONE"},
    .edit = {
        {"REG", F_ENUM, 0, UL_WHEEL_B3_NPRESETS - 1, 0, N_UL_WHEEL_B3_REG, 0},
        {"SUB", F_INT, -8, 8, 0, 0, 0},
        {"BODY", F_INT, -8, 8, 0, 0, 0},
        {"TOP", F_INT, -8, 8, 0, 0, 0},
        {"PERC", F_ENUM, 0, 6, 0, N_DRW_PERC, 0},
        {"CLICK", F_PCT, 0, 127, 40, 0, 0},
        {"DRV", F_PCT, 0, 127, 0, 0, 0},
        {"ROTR", F_ENUM, 0, 2, 1, N_DRW_ROTR, 0},
    },
    .presets = UL_WHEEL_B3_PRESETS,
    .npresets = NELEM(UL_WHEEL_B3_PRESETS),
    .note_on = wheel_ul_note_on,
    .render = wheel_ul_render,
    .knob = {P_E0, P_E4, P_E6, P_E7},
    .block = wheel_ul_block,
    .post = wheel_ul_post,
};

#endif /* UNLEASHED_UL_WHEEL_B3_C */
