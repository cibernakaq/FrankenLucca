/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Non-duplicate per-track INSERT FX ported from Optimist:
 *   9  SFLD  - Sine wavefolder (in ins_shape)
 *   10 RECT  - Octavia rectifier (in ins_shape)
 *   11 HARM  - Harmonic exciter v + v^2/2 + v^3/4 (in ins_shape)
 *   12 RING  - Sine ring modulator (26 Hz .. 2.6 kHz)
 *   13 SUB   - Analog-style Schmitt-trigger sub-octave generator
 *   14 SLEW  - Peak-tracking slew rate limiter
 *   15 FRMT  - Melodee 3-band vowel formant filter (A E I O U)
 *   16 TAPE  - Melodee 3-SVF wandering mid-inversion & tape roll-off
 *   17 SPIT  - Melodee random resonant BP + peak-tracking crunch
 *   18 JUNO  - Roland Juno-106 MN3009 stereo BBD chorus (fm-106 / KR-106)
 *   19 EQ3   - Ableton-style 3-band Linkwitz-Riley 12 dB/oct DJ EQ
 *   20 WIDE  - Melodee 4-stage swept allpass stereo widener
 *   21 COMP  - Feed-forward track glue compressor (mc_run) */
#ifndef UNLEASHED_FX_INS_UL_H
#define UNLEASHED_FX_INS_UL_H

#include "ul_wave3_bridge.h"
#include "dsp_float.h"
#include "ul_ffb914.h"
#include "ul_fx_v530.h"
#include "ul_fx_spfrz.h"
#include "ul_fx_htune.h"
#include "ul_vocal_mc.h"
#include "ul_note_repeat.h"
#include "ul_groove_tpl.h"

static ul_htune_state_t ul_ins_htune[NTRK * 3u];

#define JUNO_CHO_WIDE 1
#include "juno_cho.h"

/* 2^(-i / 16), Q16 (SLEW) */
static const uint16_t IUL_EXPN[16] = {
    65535, 62757, 60097, 57549, 55109, 52773, 50535, 48393,
    46341, 44376, 42495, 40693, 38968, 37316, 35734, 34219,
};

/* Melodee 5-vowel 3-formant SVF table (A E I O U, 33 places, Q13), from Optimist insfx.c */
static const int16_t IUL_FMT[33][9] = {
    {8052, 458, 26, 7975, 654, 53, 7473, 1565, 327}, {8065, 421, 21, 7962, 686, 59, 7486, 1546, 319},
    {8077, 386, 18, 7947, 719, 65, 7499, 1526, 310}, {8089, 355, 15, 7932, 753, 71, 7511, 1509, 303},
    {8099, 326, 13, 7915, 790, 78, 7525, 1489, 294}, {8106, 298, 10, 7898, 827, 86, 7536, 1471, 287},
    {8114, 273, 9, 7880, 867, 95, 7548, 1453, 279},  {8122, 251, 7, 7860, 909, 105, 7560, 1435, 272},
    {8128, 230, 6, 7837, 952, 115, 7572, 1417, 265}, {8130, 222, 6, 7823, 981, 123, 7557, 1440, 274},
    {8134, 214, 5, 7806, 1013, 131, 7542, 1465, 284}, {8136, 206, 5, 7792, 1044, 139, 7526, 1488, 294},
    {8138, 200, 4, 7774, 1076, 148, 7509, 1512, 304}, {8140, 192, 4, 7756, 1109, 158, 7493, 1538, 315},
    {8142, 186, 4, 7736, 1144, 169, 7476, 1562, 326}, {8144, 178, 3, 7717, 1179, 180, 7458, 1587, 337},
    {8146, 173, 3, 7697, 1215, 191, 7440, 1612, 349}, {8142, 184, 4, 7772, 1079, 149, 7448, 1601, 344},
    {8138, 196, 4, 7836, 956, 116, 7456, 1589, 338}, {8134, 210, 5, 7889, 847, 90, 7466, 1576, 332},
    {8130, 224, 6, 7934, 751, 71, 7474, 1563, 327}, {8126, 238, 6, 7972, 663, 55, 7483, 1552, 322},
    {8120, 253, 7, 8002, 588, 43, 7491, 1539, 316}, {8116, 269, 8, 8029, 519, 33, 7499, 1528, 311},
    {8110, 287, 10, 8052, 458, 26, 7506, 1517, 306}, {8114, 275, 9, 8056, 446, 24, 7511, 1511, 303},
    {8118, 263, 8, 8060, 434, 23, 7514, 1504, 301}, {8122, 251, 7, 8064, 425, 22, 7520, 1498, 298},
    {8124, 241, 7, 8067, 413, 21, 7525, 1491, 295}, {8128, 230, 6, 8071, 403, 20, 7528, 1485, 292},
    {8132, 220, 5, 8075, 392, 19, 7531, 1480, 290}, {8134, 210, 5, 8079, 382, 18, 7536, 1473, 288},
    {8136, 202, 5, 8083, 372, 17, 7540, 1467, 285},
};

/* Pick most-recently-triggered active voice note (preferring held gates) for pitch-tracked FX */
static inline uint8_t ul_track_latest_note(uint32_t ti, uint8_t fallback)
{
    uint32_t vi, best_age = 0u, best_g_age = 0u;
    uint8_t best_n = 0u, best_g_n = 0u;
    if (ti >= NTRK) return fallback;
    for (vi = 0u; vi < NVOICE; vi++) {
        const voice_t *v = &trk[ti].v[vi];
        if (!v->active || !v->note) continue;
        if (v->gate && v->age >= best_g_age) { best_g_age = v->age; best_g_n = v->note; }
        if (v->age >= best_age) { best_age = v->age; best_n = v->note; }
    }
    return best_g_n ? best_g_n : (best_n ? best_n : fallback);
}

/* EQ3 gain curve: knob 0..127 -> Q15 gain (0=KILL, 64=1.0 (32768), 127=+6 dB (65380)) */
static inline uint32_t iul_eq_gain(int32_t v)
{
    if (v <= 0)
        return 0u;
    if (v <= 64)
        return (uint32_t)(v * v) << 3;                   /* 0 .. 32768 (square law to 0 dB) */
    return 32768u + (uint32_t)(v - 64) * 518u;           /* 32768 .. ~65402 (+6 dB) */
}

AINL int32_t iul_eq_lp(int32_t *z, int32_t x, uint32_t k)
{
    int32_t v = mulq16(x - *z, k), lp = v + *z;
    *z = lp + v;
    return lp;
}

/* Per-track extended insert state */
typedef struct {
    int32_t z[3][2];         /* SVF states (FRMT, TAPE, SPIT) */
    int32_t c[3];            /* gliding cutoffs (TAPE, SPIT) */
    int32_t bl, tb;          /* TAPE mid inversion */
    int32_t env, g, kq;      /* SUB / SLEW / SPIT detector & state */
    int32_t lo, l1;          /* SUB / SLEW filter & held output */
    int32_t eq[5];           /* EQ3: y1, lo, z1, mid, c */
    int32_t rnd, r;          /* TAPE / SPIT random place */
    uint32_t ph;             /* RING / TAPE / SPIT / WIDE phase */
    int32_t wpx[4], wpy[4];  /* WIDE 4-stage allpass state */
    juno_cho_t jc;           /* JUNO BBD chorus state */
    mc_t comp;               /* COMP track dynamics state */
    /* Stallion Lote 17 inserts (PITCH, PIT2, PHAS6, DELAY, LOCMP) */
    int32_t x6[6], y6[6], a6, dc;
    int32_t ps_ph1, ps_ph2, ps_fb, ps_in, ps_acc;
    int32_t lc_cp, lc_cg, lc_lp1, lc_lp2, lc_hd;
    uint16_t ps_wp;
    uint8_t lc_cnt;
    /* DUELL VINYL (#35) */
    uint32_t vn_rng, vn_ph;
    int32_t vn_lp, vn_hp, vn_dcx, vn_dcy, vn_clk, vn_dhp, vn_dep;
    /* Tessera TWIDTH (#36) 4-biquad stereo all-pass decorrelator */
    float tw_z1[4], tw_z2[4];
    /* Wave 3A / v1.00: MB-SPLT LR4 crossover, CONVL LP/wp, NN-TUBE slew & DC */
    float lr_lp1[2], lr_lp2[2], lr_hp1[2], lr_hp2[2];
    float nn_prev_x, nn_dc_x, nn_dc_y;
    float nn_h_x1[4], nn_h_F1[4];
    fm_adaa2_t td_tanh_st, td_fold_st, nn_out_st;
    int32_t convl_lp;
    uint16_t convl_wp;
    /* Wave 3 Sub-batch 1B: Jiles-Atherton Tape/Head-Bump, NE570 BBD Compander, LR4 Phase-Matched OTT, C99 Convl Tail */
    float ja_m, ja_h_prev, ja_dc_x, ja_dc_y, ja_hb_ic1, ja_hb_ic2, ja_hf_lp;
    float ja_ring[128];
    uint32_t ja_ph;
    uint8_t ja_wi;
    float ne_rms_in, ne_rms_out, ne_lp_in, ne_lp_out_m, ne_lp_out_s;
    float ott_lp1[2], ott_lp2[2], ott_hp1[2], ott_hp2[2];
    float ott_lp3[2], ott_lp4[2], ott_hp3[2], ott_hp4[2];
    float ott_ap_z1, ott_ap_z2;
    float ott_rms[3], ott_pk[3];
    float cnv_ap[4];
    float scrm_ic1, scrm_ic2;
    ul_ffb914_st_t ffb914;   /* v5.30: Moog 914 Fixed Filter Bank (14 sections, NEON SIMD) */
    uint8_t init;            /* nonzero once initialised for current type */
} ins_ul_t;

#define IUL_LINE_LEN 2048u
#define IUL_PS_WIN   (1024 << 16)

static ins_ul_t ins_ul[3u * NTRK];
static juno_cho_s ins_ul_jbuf[3u * NTRK][JUNO_CHO_LEN];
static int16_t ins_ul_comb[3u * NTRK][512];
static int16_t ins_ul_line[3u * NTRK][IUL_LINE_LEN];
static uint16_t ins_ul_cw[3u * NTRK];
static int32_t ins_ul_side[NPART][CTL];
static uint8_t ins_ul_sd[NPART];

#include "lote06/ul_perf6_ins.c"
#include "lote17/ul_wave3_fx.h"
#include "lote17/ul_wave3_fx.c"

static inline int32_t iul_mulq15z(int32_t a, int32_t b)
{
    int32_t m = a * b;
    return (m + ((m >> 31) & 32767)) >> 15;
}

static const int32_t IUL_PS_SEMI[49] = {
    16384, 17358, 18390, 19484, 20643, 21870, 23170, 24548, 26008, 27554, 29193, 30929, 32768, 34716, 36781, 38968,
    41285, 43740, 46341, 49097, 52016, 55109, 58386, 61858, 65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193,
    104032, 110218, 116772, 123715, 131072, 138866, 147123, 155872, 165140, 174960, 185364, 196386, 208064, 220436,
    233544, 247431, 262144,
};
static const int16_t IUL_PS_CENT[21] = {
    -1866, -1682, -1497, -1312, -1126, -940, -753, -565, -377, -189, 0, 190, 380, 570, 761, 953, 1146, 1338, 1532, 1726,
    1920,
};
static int32_t iul_ps_rate(int32_t semi, int32_t cent)
{
    int32_t r = IUL_PS_SEMI[(clamp(semi, 0, 127) * 49) >> 7];
    if (cent >= 0)
        r += (int32_t)(((int64_t)r * IUL_PS_CENT[(clamp(cent, 0, 127) * 21) >> 7]) >> 16);
    return 65536 - r;
}
static inline int32_t iul_ps_rd(const int16_t *line, uint32_t w, int32_t d)
{
    uint32_t pos = w - 1u - ((uint32_t)d >> 16);
    int32_t f_q15 = (d >> 1) & 0x7FFFu;
    int32_t y0 = line[(pos + 1u) & (IUL_LINE_LEN - 1u)];
    int32_t y1 = line[pos & (IUL_LINE_LEN - 1u)];
    int32_t y2 = line[(pos - 1u) & (IUL_LINE_LEN - 1u)];
    int32_t y3 = line[(pos - 2u) & (IUL_LINE_LEN - 1u)];
    return hermite4_q15(f_q15, y0, y1, y2, y3);
}
static inline int32_t iul_ps_voice(const int16_t *line, uint32_t w, int32_t *ph, int32_t rate)
{
    int32_t d1 = *ph + rate, d2, w1;
    if (d1 >= IUL_PS_WIN) d1 -= IUL_PS_WIN;
    else if (d1 < 0)      d1 += IUL_PS_WIN;
    *ph = d1;
    d2 = d1 + (IUL_PS_WIN >> 1);
    if (d2 >= IUL_PS_WIN) d2 -= IUL_PS_WIN;
    w1 = (d1 < (IUL_PS_WIN >> 1) ? d1 : IUL_PS_WIN - d1) >> 17;
    return (iul_ps_rd(line, w, d1) * w1 + iul_ps_rd(line, w, d2) * (256 - w1)) >> 8;
}

static const int16_t IUL_PH6_A[128] = {
    32303, 32289, 32274, 32259, 32243, 32227, 32210, 32193, 32175, 32157, 32138, 32118, 32098, 32078, 32056, 32034,
    32012, 31988, 31964, 31939, 31914, 31887, 31860, 31832, 31804, 31774, 31743, 31712, 31679, 31646, 31611, 31576,
    31539, 31502, 31463, 31423, 31382, 31339, 31296, 31251, 31204, 31157, 31107, 31057, 31005, 30951, 30896, 30839,
    30781, 30720, 30658, 30594, 30529, 30461, 30392, 30320, 30246, 30170, 30092, 30012, 29930, 29845, 29757, 29668,
    29575, 29480, 29382, 29282, 29179, 29073, 28963, 28851, 28736, 28617, 28496, 28371, 28242, 28110, 27975, 27835,
    27692, 27546, 27395, 27240, 27081, 26918, 26751, 26579, 26403, 26223, 26037, 25847, 25652, 25453, 25248, 25038,
    24823, 24602, 24377, 24145, 23908, 23665, 23417, 23163, 22902, 22636, 22363, 22084, 21798, 21506, 21207, 20901,
    20589, 20270, 19943, 19609, 19268, 18920, 18564, 18200, 17828, 17449, 17061, 16665, 16261, 15848, 15427, 14996,
};
static const uint8_t IUL_DI_MS[32] = {
    2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 14, 16, 18, 20, 22, 25,
    28, 31, 34, 37, 41, 45, 49, 53, 58, 63, 68, 73, 78, 83, 88, 92,
};
static const uint16_t IUL_LC_MAKEUP[17] = {
    4096, 4096, 4096, 4437, 5242, 6160, 7163, 8197, 9182, 10035, 10695, 11142, 11404, 11529, 11575, 11585, 11585,
};

static void ins_ul_reset(uint32_t slot, uint32_t ti)
{
    uint32_t si;
    if (ti >= NTRK)
        return;
    si = (slot % 3u) * NTRK + ti;
    memset(&ins_ul[si], 0, sizeof(ins_ul_t));
    memset(ins_ul_jbuf[si], 0, sizeof(ins_ul_jbuf[si]));
    memset(ins_ul_comb[si], 0, sizeof(ins_ul_comb[si]));
    memset(ins_ul_line[si], 0, sizeof(ins_ul_line[si]));
    ins_ul_cw[si] = 0;
    ins_ul[si].jc.ln = ins_ul_jbuf[si];
    ins_ul[si].comp.g13 = 8192;
    ins_ul[si].lc_cp = ins_ul[si].lc_cg = 32768;
    ins_ul[si].ne_rms_in = 0.02f;
    ins_ul[si].ne_rms_out = 0.02f;
    mi_wrp_reset(si);
    ul_perf6_ins_reset(slot, ti);
    ul_orbit360_reset(si);
    ul_fx_v530_reset(si);
    ul_spfrz_reset(si);
    memset(&ul_ins_htune[si % (NTRK * 3u)], 0, sizeof(ul_ins_htune[0]));
    if (!slot && ti < NPART)
        ins_ul_sd[ti] = 0;
}

/* Shared Jiles-Atherton magnetic hysteresis + head-bump SVF step for IT_TAPE & IT_TAPE2 */
static inline float ul_ja_tape_step(ins_ul_t *u, float xf, float drv, float bias_off,
                                    float hb_amt, float hf_k)
{
    const float a_ja = 0.48f, c_ja = 0.22f, k_ja = 0.35f, alpha_ja = 0.08f;
    float H = xf * drv + bias_off;
    float dH = H - u->ja_h_prev;
    float He = H + alpha_ja * u->ja_m;
    float man = fm_tanhf(He / a_ja);
    float dman_dhe = (1.0f - man * man) / a_ja;
    float delta = (dH >= 0.0f) ? 1.0f : -1.0f;
    float diff = man - u->ja_m;
    float denom = delta * k_ja - alpha_ja * diff;
    float dM_dH, irr, dc;
    float hb_g = 0.0108f; /* ~75 Hz @ 44.1 kHz */
    float hb_k = 0.90f;
    float hb_a1 = 1.0f / (1.0f + hb_g * (hb_g + hb_k));
    float hb_a2 = hb_g * hb_a1;
    float hb_a3 = hb_g * hb_a2;
    float v3, v1, v2, bp, bumped;

    u->ja_h_prev = H;
    if (fm_fabsf(denom) < 0.12f)
        denom = (denom >= 0.0f) ? 0.12f : -0.12f;
    irr = (delta * diff > 0.0f) ? ((1.0f - c_ja) * diff / (delta * denom)) : 0.0f;
    dM_dH = fm_clampf(irr + c_ja * dman_dhe, 0.0f, 3.5f);
    u->ja_m = fm_clampf(u->ja_m + dH * dM_dH, -1.35f, 1.35f);

    /* DC block removes asymmetric bias offset while preserving warm even harmonics */
    dc = u->ja_m - u->ja_dc_x + 0.995f * u->ja_dc_y;
    u->ja_dc_x = u->ja_m;
    u->ja_dc_y = dc;

    /* Head-bump resonant low-frequency SVF (~75 Hz) */
    v3 = dc - u->ja_hb_ic2;
    v1 = hb_a1 * u->ja_hb_ic1 + hb_a2 * v3;
    v2 = u->ja_hb_ic2 + hb_a2 * u->ja_hb_ic1 + hb_a3 * v3;
    u->ja_hb_ic1 = 2.0f * v1 - u->ja_hb_ic1;
    u->ja_hb_ic2 = 2.0f * v2 - u->ja_hb_ic2;
    bp = hb_k * v1;
    bumped = dc + hb_amt * bp;

    /* Tape HF gap roll-off */
    u->ja_hf_lp += hf_k * (bumped - u->ja_hf_lp);
    return u->ja_hf_lp;
}

static inline void ul_lr4_stage(float x, float a1, float a2, float a3, float k,
                                float *lp1, float *lp2, float *hp1, float *hp2,
                                float *out_lo, float *out_hi)
{
    float v3 = x - lp1[1], v1 = a1 * lp1[0] + a2 * v3, v2 = lp1[1] + a2 * lp1[0] + a3 * v3;
    float l1, l2, h1, h2;
    lp1[0] = 2.0f * v1 - lp1[0]; lp1[1] = 2.0f * v2 - lp1[1]; l1 = v2;
    v3 = l1 - lp2[1]; v1 = a1 * lp2[0] + a2 * v3; v2 = lp2[1] + a2 * lp2[0] + a3 * v3;
    lp2[0] = 2.0f * v1 - lp2[0]; lp2[1] = 2.0f * v2 - lp2[1]; l2 = v2;

    v3 = x - hp1[1]; v1 = a1 * hp1[0] + a2 * v3; v2 = hp1[1] + a2 * hp1[0] + a3 * v3;
    hp1[0] = 2.0f * v1 - hp1[0]; hp1[1] = 2.0f * v2 - hp1[1]; h1 = x - k * v1 - v2;
    v3 = h1 - hp2[1]; v1 = a1 * hp2[0] + a2 * v3; v2 = hp2[1] + a2 * hp2[0] + a3 * v3;
    hp2[0] = 2.0f * v1 - hp2[0]; hp2[1] = 2.0f * v2 - hp2[1]; h2 = h1 - k * v1 - v2;

    *out_lo = l2;
    *out_hi = h2;
}

static void ul_mbsplt_split(uint32_t slot, uint32_t ti, const int32_t *in, int32_t *lo, int32_t *hi,
                            uint32_t n, int32_t mode, int32_t freq, int32_t *w_state, int32_t tw)
{
    uint32_t si = (slot % 3u) * NTRK + (ti % NTRK);
    ins_ul_t *u = &ins_ul[si];
    float fc = 60.0f * fm_exp2f((float)clamp(freq, 0, 127) * (6.65f / 127.0f));
    float g = fm_tanf(FM_PI * fm_clampf(fc, 40.0f, 12000.0f) * (1.0f / 44100.0f));
    float k = 1.41421356f;
    float a1 = 1.0f / (1.0f + g * (g + k));
    float a2 = g * a1;
    float a3 = g * a2;
    uint32_t i;

    if (!u->init) {
        ins_ul_reset(slot, ti);
        u->init = 1u;
    }

    for (i = 0u; i < n; i++) {
        float x = (float)in[i] * (1.0f / 32768.0f);
        float v3, v1, v2, lp1_y, lp2_y, hp1_y, hp2_y;
        *w_state += clamp(tw - *w_state, -SL_SLOPE, SL_SLOPE);

        /* Stage 1 & 2 Butterworth LP -> LR4 Low */
        v3 = x - u->lr_lp1[1];
        v1 = a1 * u->lr_lp1[0] + a2 * v3;
        v2 = u->lr_lp1[1] + a2 * u->lr_lp1[0] + a3 * v3;
        u->lr_lp1[0] = 2.0f * v1 - u->lr_lp1[0];
        u->lr_lp1[1] = 2.0f * v2 - u->lr_lp1[1];
        lp1_y = v2;

        v3 = lp1_y - u->lr_lp2[1];
        v1 = a1 * u->lr_lp2[0] + a2 * v3;
        v2 = u->lr_lp2[1] + a2 * u->lr_lp2[0] + a3 * v3;
        u->lr_lp2[0] = 2.0f * v1 - u->lr_lp2[0];
        u->lr_lp2[1] = 2.0f * v2 - u->lr_lp2[1];
        lp2_y = v2;

        /* Stage 1 & 2 Butterworth HP -> LR4 High */
        v3 = x - u->lr_hp1[1];
        v1 = a1 * u->lr_hp1[0] + a2 * v3;
        v2 = u->lr_hp1[1] + a2 * u->lr_hp1[0] + a3 * v3;
        u->lr_hp1[0] = 2.0f * v1 - u->lr_hp1[0];
        u->lr_hp1[1] = 2.0f * v2 - u->lr_hp1[1];
        hp1_y = x - k * v1 - v2;

        v3 = hp1_y - u->lr_hp2[1];
        v1 = a1 * u->lr_hp2[0] + a2 * v3;
        v2 = u->lr_hp2[1] + a2 * u->lr_hp2[0] + a3 * v3;
        u->lr_hp2[0] = 2.0f * v1 - u->lr_hp2[0];
        u->lr_hp2[1] = 2.0f * v2 - u->lr_hp2[1];
        hp2_y = hp1_y - k * v1 - v2;

        lo[i] = clamp((int32_t)(fm_clampf(lp2_y, -8.0f, 8.0f) * 32768.0f), -262144, 262144);
        hi[i] = clamp((int32_t)(fm_clampf(hp2_y, -8.0f, 8.0f) * 32768.0f), -262144, 262144);
        if (mode == 1 && ti < NPART) {
            /* Mid-Side mode: inject phase-decorrelated high band into stereo side */
            int32_t sd_v = hi[i] >> 1;
            if (ins_ul_sd[ti]) ins_ul_side[ti][i] += sd_v;
            else ins_ul_side[ti][i] = sd_v;
        }
    }
    u->lr_lp1[0] = fm_flush(u->lr_lp1[0]); u->lr_lp1[1] = fm_flush(u->lr_lp1[1]);
    u->lr_lp2[0] = fm_flush(u->lr_lp2[0]); u->lr_lp2[1] = fm_flush(u->lr_lp2[1]);
    u->lr_hp1[0] = fm_flush(u->lr_hp1[0]); u->lr_hp1[1] = fm_flush(u->lr_hp1[1]);
    u->lr_hp2[0] = fm_flush(u->lr_hp2[0]); u->lr_hp2[1] = fm_flush(u->lr_hp2[1]);
    if (mode == 1 && ti < NPART)
        ins_ul_sd[ti] = 1;
}

static __attribute__((noinline)) void ins_ul_run(uint32_t slot, ins_t *s, const track_t *t, uint32_t ti, int32_t *b, uint32_t n,
                                                 int32_t tw, uint32_t ty, int32_t va, int32_t vb, int32_t vc)
{
    uint32_t si = (slot % 3u) * NTRK + (ti % NTRK);
    ins_ul_t *u = &ins_ul[si];
    int32_t a = clamp(va, 0, 127), pb = clamp(vb, 0, 127), pc = clamp(vc, 0, 127);
    uint32_t i;

    if (!u->init) {
        ins_ul_reset(slot, ti);
        u->init = 1;
    }

    switch (ty) {
    case 12: { /* RING: A = FREQ (26 Hz..2.6 kHz), B = TONE, C = LEVEL */
        uint32_t inc = (LFO_INC[clamp(40 + ((a * 177) >> 8), 0, 127)] >> CTL_LOG2) << 6;
        int32_t k = ins_lpk(pb), lvl = LEVEL_Q12[pc & 127];
        for (i = 0; i < n; i++) {
            int32_t x = b[i], y, v;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            y = 2 * mulq16(x, (uint32_t)(sine_i(u->ph) + 32768)) - x;
            u->ph += inc;
            y <<= 4;
            v = mulq16(y - s->lp1, (uint32_t)k);
            y = v + s->lp1;
            s->lp1 = y + v;
            y = (((y + 8) >> 4) * lvl) >> 12;
            b[i] = ul_ins_mix(x, y, s->w);
        }
        break;
    }
    case 13: { /* SUB: A = SUB LVL, B = TONE, C = DRY/SUB BALANCE (LEVEL) */
        uint32_t ksub = (uint32_t)a << 9;
        int32_t k = ins_lpk(pb), lvl = LEVEL_Q12[pc & 127];
        int32_t lp = u->lo, l1 = u->l1, e = u->env;
        uint32_t ph = u->ph;
        for (i = 0; i < n; i++) {
            int32_t x = b[i], al, y, v, d_lp, tgt, d_l1;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            d_lp = x - lp;
            lp += (d_lp >= 0) ? ((d_lp + 15) >> 4) : -((-d_lp + 15) >> 4);
            al = lp < 0 ? -lp : lp;
            e += (al > e) ? (((al - e) + 7) >> 3) : -(((e - al) + 1023) >> 10);
            if (!(ph & 2u) && lp > (e >> 3))
                ph ^= 3u;
            else if ((ph & 2u) && lp < -(e >> 3))
                ph &= ~2u;
            tgt = (ph & 1u) ? e : -e;
            d_l1 = tgt - l1;
            l1 += (d_l1 >= 0) ? ((d_l1 + 31) >> 5) : -((-d_l1 + 31) >> 5);
            y = x + mulq16(l1, ksub);
            y <<= 4;
            v = mulq16(y - s->lp1, (uint32_t)k);
            y = v + s->lp1;
            s->lp1 = y + v;
            y = (((y + 8) >> 4) * lvl) >> 12;
            b[i] = ul_ins_mix(x, y, s->w);
        }
        u->lo = lp; u->l1 = l1; u->env = e; u->ph = ph;
        break;
    }
    case 14: { /* SLEW: A = AMOUNT, B = TONE, C = LEVEL */
        int32_t m = 0, e = u->env, z = u->l1, aa, lim;
        int32_t k = ins_lpk(pb), lvl = LEVEL_Q12[pc & 127];
        for (i = 0; i < n; i++) {
            int32_t v = b[i] < 0 ? -b[i] : b[i];
            if (v > m) m = v;
        }
        e -= e >> 6;
        if (m > e) e = m;
        aa = (a * 21) >> 4;
        lim = mulq16(e, IUL_EXPN[aa & 15]) >> (aa >> 4);
        if (lim < 1) lim = 1;
        for (i = 0; i < n; i++) {
            int32_t x = b[i], y, v;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            z += clamp(x - z, -lim, lim);
            y = z << 4;
            v = mulq16(y - s->lp1, (uint32_t)k);
            y = v + s->lp1;
            s->lp1 = y + v;
            y = (((y + 8) >> 4) * lvl) >> 12;
            b[i] = ul_ins_mix(x, y, s->w);
        }
        u->env = e; u->l1 = z;
        break;
    }
    case 15: { /* FRMT: A = VOWEL (A..U), B = TONE, C = LEVEL */
        tsvf_t c[3];
        uint32_t p = (uint32_t)(a * 2081) >> 8, j = p >> 5, f = p & 31u, kk;
        int32_t lpk = ins_lpk(pb), lvl = LEVEL_Q12[pc & 127];
        if (j > 32u) j = 32u;
        for (kk = 0; kk < 3u; kk++) {
            const int16_t *t0 = &IUL_FMT[j][3u * kk], *t1 = &IUL_FMT[j < 32u ? j + 1u : 32u][3u * kk];
            c[kk].a1 = t0[0] + (((t1[0] - t0[0]) * (int32_t)f) >> 5);
            c[kk].a2 = t0[1] + (((t1[1] - t0[1]) * (int32_t)f) >> 5);
            c[kk].a3 = t0[2] + (((t1[2] - t0[2]) * (int32_t)f) >> 5);
        }
        for (i = 0; i < n; i++) {
            int32_t x = b[i], xs = clamp(x >> 3, -37500, 37500), sum = 0, bp, y, v;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            for (kk = 0; kk < 3u; kk++) {
                tsvf_tick(&c[kk], xs, &u->z[kk][0], &u->z[kk][1], &bp);
                sum += bp;
            }
            y = (x >> 1) + ((((sum >> 2) * 9175) >> 13) << 3);
            y <<= 4;
            v = mulq16(y - s->lp1, (uint32_t)lpk);
            y = v + s->lp1;
            s->lp1 = y + v;
            y = (((y + 8) >> 4) * lvl) >> 12;
            b[i] = ul_ins_mix(x, y, s->w);
        }
        break;
    }
    case 16: { /* IT_TAPE: Jiles-Atherton magnetic hysteresis + head bump SVF + wandering tape roll-off (A=CHAR, B=RATE, C=TONE) */
        uint32_t old = u->ph;
        int32_t fresh = (u->rnd == 0);
        float drv = 1.15f + (float)a * (2.65f / 127.0f);
        float bias_off, hf_k, hb_amt, comp;
        if (fresh)
            u->rnd = (int32_t)(0x2545F491u ^ (ti * 2654435761u));
        u->ph += (LFO_INC[clamp(18 + (pb >> 2), 0, 127)] >> CTL_LOG2) * n;
        if (fresh || u->ph < old)
            u->r = (int32_t)(noise32(&u->rnd) >> 25);
        bias_off = ((float)(u->r - 64) * (1.0f / 64.0f)) * ((float)a * (0.14f / 127.0f));
        hf_k = fm_clampf(0.18f + (float)pc * (0.72f / 127.0f) - (float)a * (0.12f / 127.0f), 0.12f, 0.92f);
        hb_amt = 0.22f + (float)a * (0.35f / 127.0f);
        comp = 1.0f / (0.85f + 0.38f * drv);
        for (i = 0; i < n; i++) {
            int32_t x = b[i];
            float xf = fm_clampf((float)x * (1.0f / 32768.0f), -4.0f, 4.0f);
            float yt = ul_ja_tape_step(u, xf, drv, bias_off, hb_amt, hf_k) * comp;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            b[i] = ul_ins_mix(x, clamp((int32_t)(yt * 32768.0f), -262144, 262144), s->w);
        }
        u->ja_m = fm_flush(u->ja_m);
        u->ja_dc_y = fm_flush(u->ja_dc_y);
        u->ja_hb_ic1 = fm_flush(u->ja_hb_ic1);
        u->ja_hb_ic2 = fm_flush(u->ja_hb_ic2);
        u->ja_hf_lp = fm_flush(u->ja_hf_lp);
        break;
    }
    case 17: { /* SPIT: A = AMT, B = RATE, C = TONE */
        uint32_t spit = 1u, old = u->ph, kk;
        int32_t rate_idx = 40 + (pb >> 1);
        int32_t tv[3], pk = 0, drv = 1 + (a >> 3), m = 64 + (a >> 1);
        tsvf_t c[3];
        int fresh = (u->rnd == 0);
        if (fresh)
            u->rnd = (int32_t)(0x2545F491u ^ (ti * 2654435761u));
        u->ph += (LFO_INC[clamp(rate_idx, 0, 127)] >> CTL_LOG2) * n;
        if (fresh || u->ph < old)
            u->r = (int32_t)(noise32(&u->rnd) >> 25);
        for (i = 0; spit && i < n; i++) {
            int32_t v = clamp(b[i] >> 3, -37500, 37500);
            if (v < 0) v = -v;
            if (v > pk) pk = v;
        }
        tv[0] = 9277 + ((u->r * 18074) >> 7);
        tv[1] = tv[2] = tv[0];
        u->kq = 81920 / (20 + 3 * a);
        u->env = fresh ? pk : u->env - (u->env >> 4);
        if (pk > u->env) u->env = pk;
        u->g = (int32_t)(0x80000000u / (uint32_t)(u->env > 256 ? u->env : 256));
        for (kk = 0; kk < 3u; kk++) {
            u->c[kk] = fresh ? tv[kk] : u->c[kk] + ((tv[kk] - u->c[kk]) >> 3);
            tsvf_coef_k(&c[kk], u->c[kk], u->kq);
        }
        for (i = 0; i < n; i++) {
            int32_t x = b[i], xs = clamp(x >> 3, -37500, 37500), y, bp;
            int32_t uu;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            tsvf_tick(&c[0], xs >> 3, &u->z[0][0], &u->z[0][1], &bp);
            uu = clamp(((bp * u->kq) >> 9), -100000, 100000) * drv;
            y = (int32_t)(((int64_t)softclip((int32_t)(((int64_t)uu * u->g) >> 16)) * u->env) >> 15);
            y = xs + (((y - xs) * m) >> 7);
            b[i] = ul_ins_mix(x, y << 3, s->w);
        }
        break;
    }
    case 18: { /* JUNO: Roland MN3009 BBD chorus + NE570 RMS Compander + BBD clocking LPF (A=MODE, B=DEPTH, C=LEVEL) */
        int32_t mid[CTL], sd[CTL];
        uint32_t mode = a < 43 ? 0u : a < 85 ? 1u : 2u;
        int32_t lvl = LEVEL_Q12[pc & 127];
        const float rms_k = 0.00151f; /* ~15 ms NE570 RMS detector */
        const float bbd_lpk = 0.72f;  /* ~9.5 kHz BBD anti-alias / reconstruction clocking LPF */
        float rms_in = u->ne_rms_in, rms_out = u->ne_rms_out;
        float lp_in = u->ne_lp_in, lp_om = u->ne_lp_out_m, lp_os = u->ne_lp_out_s;
        for (i = 0; i < n; i++) {
            float xf = (float)b[i] * (1.0f / 32768.0f);
            float sq, r_in, cg;
            lp_in += bbd_lpk * (xf - lp_in);
            sq = lp_in * lp_in;
            rms_in += rms_k * (sq - rms_in);
            r_in = fm_sqrtf(rms_in > 1.0e-6f ? rms_in : 1.0e-6f);
            cg = 1.0f / fm_sqrtf(r_in > 0.002f ? r_in : 0.002f);
            cg = fm_clampf(cg, 0.35f, 3.2f);
            mid[i] = clamp((int32_t)(lp_in * cg * 32768.0f), -262144, 262144);
        }
        juno_cho_ms(&u->jc, mode, (uint32_t)pb, mid, sd, n, 0);
        for (i = 0; i < n; i++) {
            int32_t x = b[i];
            float mf = (float)mid[i] * (1.0f / 32768.0f);
            float sf = (float)sd[i] * (1.0f / 32768.0f);
            float r_out, eg, out_m, out_s;
            lp_om += bbd_lpk * (mf - lp_om);
            lp_os += bbd_lpk * (sf - lp_os);
            rms_out += rms_k * (lp_om * lp_om - rms_out);
            r_out = fm_sqrtf(rms_out > 1.0e-6f ? rms_out : 1.0e-6f);
            eg = fm_clampf(fm_sqrtf(r_out > 0.002f ? r_out : 0.002f), 0.15f, 1.8f);
            out_m = lp_om * eg;
            out_s = lp_os * eg;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            b[i] = ul_ins_mix(x, (clamp((int32_t)(out_m * 32768.0f), -262144, 262144) * lvl) >> 12, s->w);
            if (ti < NPART) {
                int32_t sdv = mulq16((clamp((int32_t)(out_s * 32768.0f), -262144, 262144) * lvl) >> 12,
                                     (uint32_t)s->w << 1);
                if (ins_ul_sd[ti]) ins_ul_side[ti][i] += sdv;
                else ins_ul_side[ti][i] = sdv;
            }
        }
        u->ne_rms_in = fm_flush(rms_in);
        u->ne_rms_out = fm_flush(rms_out);
        u->ne_lp_in = fm_flush(lp_in);
        u->ne_lp_out_m = fm_flush(lp_om);
        u->ne_lp_out_s = fm_flush(lp_os);
        if (ti < NPART)
            ins_ul_sd[ti] = 1;
        break;
    }
    case 19: { /* EQ3: A = LOW, B = MID, C = HIGH (0=KILL, 64=0dB, 127=+6dB) */
        uint32_t kl = (uint32_t)ins_lpk(42), kh = (uint32_t)ins_lpk(88);   /* ~250 Hz and ~2.5 kHz */
        uint32_t gl = iul_eq_gain(a), gm = iul_eq_gain(pb), gh = iul_eq_gain(pc);
        for (i = 0; i < n; i++) {
            int32_t x = b[i], y1, lo, hs, z1, mid, hi, lo2, y;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            y1 = iul_eq_lp(&u->eq[0], x, kl);
            lo = iul_eq_lp(&u->eq[1], y1, kl);
            hs = 2 * y1 - x - lo;
            z1 = iul_eq_lp(&u->eq[2], hs, kh);
            mid = iul_eq_lp(&u->eq[3], z1, kh);
            hi = 2 * z1 - hs - mid;
            lo2 = 2 * iul_eq_lp(&u->eq[4], lo, kh) - lo;
            y = (int32_t)((((int64_t)lo2 * gl + (int64_t)mid * gm + (int64_t)hi * gh)) >> 15);
            b[i] = ul_ins_mix(x, y, s->w);
        }
        break;
    }
    case 20: { /* WIDE: A = WIDTH, B = RATE, C = LEVEL (Melodee 4-stage swept allpass stereo) */
        uint32_t inc = LFO_INC[clamp(pb >> 2, 0, 127)] >> CTL_LOG2;
        uint32_t q = 16384u + (pf_tri(u->ph + (n >> 1) * inc) >> 1);
        int32_t c = PH_A[q >> 11] + (((PH_A[(q >> 11) + 1u] - PH_A[q >> 11]) * (int32_t)(q & 2047u)) >> 11);
        int32_t lvl = LEVEL_Q12[pc & 127];
        for (i = 0; i < n; i++) {
            int32_t x = b[i], uu = clamp(x, -3000000, 3000000), st, d;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            for (st = 0; st < 4; st++) {
                int32_t y = clamp(u->wpx[st] + (int32_t)(((int64_t)c * (uu - u->wpy[st]) + 8192) >> 14), -3000000, 3000000);
                u->wpx[st] = uu;
                u->wpy[st] = y;
                uu = y;
            }
            d = mulq15(uu - x, a * 258);
            d = mulq16((d * lvl) >> 12, (uint32_t)s->w << 1);
            b[i] = x + (d >> 1);
            if (ti < NPART) {
                int32_t sdv = d >> 1;
                if (ins_ul_sd[ti]) ins_ul_side[ti][i] += sdv;
                else ins_ul_side[ti][i] = sdv;
            }
        }
        u->ph += n * inc;
        if (ti < NPART)
            ins_ul_sd[ti] = 1;
        break;
    }
    case 21: { /* COMP: A = THRS (0..127 -> 0..-36 dB), B = RATIO (0..127 -> 1.5:1..inf), C = MAKEUP (0..+15 dB) */
        int32_t wetb[CTL];
        mc_set_t cs;
        int32_t thr = -(a * 36 / 127);
        int32_t rat = (pb * 7) / 127;
        int32_t gain = (pc * 15) / 127;
        for (i = 0; i < n; i++)
            wetb[i] = b[i];
        mc_settings(&cs, thr < 0 ? thr : -1, rat, 3, 6, gain);
        mc_run(&u->comp, &cs, wetb, wetb, wetb, 0, n);
        for (i = 0; i < n; i++) {
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            b[i] = ul_ins_mix(b[i], wetb[i], s->w);
        }
        break;
    }
    case 22: { /* HRTH (Quantum GammaWave Hearth): tube heat + HF sparks + sub weight */
        int32_t g = 4096 + a * a * 3, b0 = softclip(4800);
        int32_t k = ins_lpk(pb), lvl = LEVEL_Q12[pc & 127];
        for (i = 0; i < n; i++) {
            int32_t x = b[i], v, h, dx, sp, ax, wt, y, f;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            s->hp += ((x << 8) - s->hp) >> 8;
            v = clamp(x - (s->hp >> 8), -230000, 230000);
            h = softclip((((v >> 3) * g) >> 9) + 4800) - b0;
            dx = v - u->l1;
            u->l1 = v;
            sp = softclip(((dx >> 2) * g) >> 10) >> 2;
            ax = v < 0 ? -v : v;
            u->env += (ax - u->env) >> 7;
            wt = (v >= 0 ? u->env : -u->env) >> 3;
            y = clamp(h + sp + wt, -28000, 28000) << 4;
            f = mulq16(y - s->lp1, (uint32_t)k);
            y = f + s->lp1; s->lp1 = y + f;
            f = mulq16(y - s->lp2, (uint32_t)k);
            y = f + s->lp2; s->lp2 = y + f;
            y = (((y + 8) >> 4) * lvl) >> 12;
            s->dc += ((y << 8) - s->dc) >> 9;
            y -= s->dc >> 8;
            b[i] = ul_ins_mix(x, y, s->w);
        }
        break;
    }
    case 23: { /* FLUX (Quantum GammaWave Flux): thermal bias drift + stochastic quantization + tape roll-off */
        int32_t g = 4096 + a * a * 2, k = ins_lpk(pb), lvl = LEVEL_Q12[pc & 127];
        uint32_t qm = (1u << (3u + (uint32_t)a / 20u)) - 1u;
        int32_t env = u->env;
        if (!u->rnd)
            u->rnd = 0x2545F491;
        for (i = 0; i < n; i++) {
            int32_t x = b[i], ax, env_s, v, jit, q, y, f;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            s->hp += ((x << 8) - s->hp) >> 8;
            ax = x < 0 ? -x : x;
            env += (ax > env) ? (((ax - env) + 3) >> 2) : -(((env - ax) + 1023) >> 10);
            env_s = env > 4096 ? 16384 : (env << 2);
            v = clamp(((x - (s->hp >> 8)) >> 3) * g >> 9, -65000, 65000);
            if (((u->ph++) & 7u) == 0u)
                u->rnd = (int32_t)((uint32_t)u->rnd * 1664525u + 1013904223u);
            jit = (((u->rnd >> 19) * a >> 6) * env_s) >> 14;
            q = (v + jit) & ~(int32_t)qm;
            y = softclip(q + (jit >> 1)) << 4;
            f = mulq16(y - s->lp1, (uint32_t)k);
            y = f + s->lp1; s->lp1 = y + f;
            f = mulq16(y - s->lp2, (uint32_t)k);
            y = f + s->lp2; s->lp2 = y + f;
            y = (((y + 8) >> 4) * lvl) >> 12;
            s->dc += ((y << 8) - s->dc) >> 9;
            y -= s->dc >> 8;
            b[i] = ul_ins_mix(x, y, s->w);
        }
        u->env = env;
        break;
    }
    case 24: { /* COMB (Quantum Comb Filter): A = FREQ (pitch/delay), B = FDBK, C = DAMP */
        uint32_t inc = pitch_inc((uint32_t)clamp((36 + (a * 60 / 127)) * 16, 0, 2047));
        uint32_t dl = clamp((int32_t)(0xFFFFFFFFu / ((inc >> 4) | 1u)) >> 4, 16, 500);
        int32_t fb = (pb * 30400) / 127, dk = 32767 - pc * 220;
        int16_t *cb = ins_ul_comb[si];
        uint16_t wp = ins_ul_cw[si];
        for (i = 0; i < n; i++) {
            int32_t x = b[i], o = cb[(wp - dl) & 511u], v;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            u->lo = o + mulq15(u->lo - o, 32767 - dk);
            v = clamp((x >> 1) + mulq15(u->lo, fb), -32767, 32767);
            cb[wp] = (int16_t)v;
            wp = (uint16_t)((wp + 1u) & 511u);
            b[i] = ul_ins_mix(x, clamp((x >> 1) + o, -32767, 32767), s->w);
        }
        ins_ul_cw[si] = wp;
        break;
    }
    case 25: { /* SCRM (Quantum Scream SVF): A = CUT, B = RES, C = DRIVE (self-saturating integrator) */
        float g = (float)SVF_G[clamp(a, 0, 127)] * (1.0f / 4096.0f);
        float k = 2.0f - ((float)clamp(pb, 0, 127) / 127.0f) * 1.85f;
        float a1, a2, a3;
        float drv = 1.0f + ((float)(pc * pc) / 2048.0f);
        float ic1 = u->scrm_ic1, ic2 = u->scrm_ic2;
        if (g < 0.003f) g = 0.003f;
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
        for (i = 0; i < n; i++) {
            int32_t x = b[i];
            float xi = fm_clampf(((float)x * (1.0f / 32768.0f)) * drv, -3.0f, 3.0f);
            float v3 = xi - ic2;
            float v1 = a1 * ic1 + a2 * v3;
            float v2 = ic2 + a2 * ic1 + a3 * v3;
            float s1 = fm_tanhf(2.0f * v1 - ic1);
            int32_t y;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            ic1 = fm_clampf(s1, -4.5f, 4.5f);
            ic2 = fm_clampf(2.0f * v2 - ic2, -4.5f, 4.5f);
            y = soft_knee((int32_t)((v2 + 0.5f * fm_tanhf(v1)) * 32768.0f), 28000);
            b[i] = ul_ins_mix(x, y, s->w);
        }
        u->scrm_ic1 = fm_flush(ic1);
        u->scrm_ic2 = fm_flush(ic2);
        break;
    }
    case 26: { /* NTCH (Quantum Notch <-> Shelf SVF): A = FREQ, B = RES, C = SHLF morph (0=notch, 127=shelf) */
        tsvf_t c;
        int32_t k = 8192 - pb * 7600 / 127, ic1 = u->z[0][0], ic2 = u->z[0][1], sh = pc * 258;
        tsvf_coef_k(&c, a << 8, k);
        for (i = 0; i < n; i++) {
            int32_t x = b[i], v3 = x - ic2;
            int32_t v1 = (c.a1 * ic1 + c.a2 * v3) >> 13;
            int32_t v2 = ic2 + ((c.a2 * ic1 + c.a3 * v3) >> 13);
            int32_t bp = (k * v1) >> 12;
            int32_t yn = x - bp, ys = soft_knee(x + v2, 30000);
            int32_t y = yn + mulq15(ys - yn, sh);
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            ic1 = clamp(2 * v1 - ic1, -150000, 150000);
            ic2 = clamp(2 * v2 - ic2, -150000, 150000);
            b[i] = ul_ins_mix(x, y, s->w);
        }
        u->z[0][0] = ic1; u->z[0][1] = ic2;
        break;
    }
    case 27: { /* APAN (Quantum Auto-Pan): A = RATE, B = DEPTH, C = WAVE (SIN/TRI/SQR/RND) */
        uint32_t inc = LFO_INC[a & 127] >> CTL_LOG2, wv = (uint32_t)pc >> 5;
        int32_t dep = pb * 258;
        if (!u->rnd)
            u->rnd = 0x517CC1B7;
        for (i = 0; i < n; i++) {
            uint32_t old = u->ph;
            int32_t x = b[i], lv, pan, sd;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            u->ph += inc;
            if (wv == 3u && u->ph < old) {
                u->rnd = (int32_t)((uint32_t)u->rnd * 1664525u + 1013904223u);
                u->r = u->rnd >> 16;
            }
            lv = wv == 0u ? osc_sine(u->ph)
               : wv == 1u ? ul_osc_tri_blamp(u->ph, 0u)
               : wv == 2u ? (u->ph < 0x80000000u ? 32767 : -32767)
               : u->r;
            pan = mulq15(lv, dep);
            sd = mulq16(mulq15(x, pan), (uint32_t)s->w << 1);
            /* Constant-sum mid attenuation prevents +6 dB peak clip at hard L/R pan */
            {
                int32_t ap = pan < 0 ? -pan : pan;
                int32_t mg = 32767 - mulq15(ap >> 1, s->w);
                b[i] = mulq15(x, mg);
            }
            if (ti < NPART) {
                if (ins_ul_sd[ti]) ins_ul_side[ti][i] += sd;
                else ins_ul_side[ti][i] = sd;
            }
        }
        if (ti < NPART)
            ins_ul_sd[ti] = 1;
        break;
    }
    case 28:   /* WARPS (Mutable Instruments Warps: 6x-OS Xmod + 20-Band Vocoder) */
    case 29: { /* FREQS (Mutable Instruments Warps Easter Egg: Bode Frequency Shifter) */
        float note = (t->m_key >= 24u && t->m_key <= 96u) ? (float)t->m_key : 60.0f;
        float pa = (float)a * (1.0f / 127.0f), fpb = (float)pb * (1.0f / 127.0f), fpc = (float)pc * (1.0f / 127.0f);
        if (ul_w3_hooks.wrp_f32) {
            float in_f[CTL], om_f[CTL], os_f[CTL];
            uint32_t blk = n > CTL ? CTL : n;
            for (i = 0u; i < blk; i++)
                in_f[i] = (float)b[i] * (1.0f / 32768.0f);
            ul_w3_hooks.wrp_f32(si, ty == 29u ? 1 : 0, in_f, om_f, os_f, blk, pa, fpb, fpc, note);
            for (i = 0u; i < blk; i++) {
                int32_t x = b[i];
                s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
                b[i] = ul_ins_mix(x, clamp((int32_t)(om_f[i] * 32768.0f), -262144, 262144), s->w);
                if (ti < NPART) {
                    int32_t sdv = mulq16(clamp((int32_t)(os_f[i] * 32768.0f), -262144, 262144), (uint32_t)s->w << 1);
                    if (ins_ul_sd[ti]) ins_ul_side[ti][i] += sdv;
                    else ins_ul_side[ti][i] = sdv;
                }
            }
        } else {
            int32_t mid[CTL], sd[CTL];
            mi_wrp_process(si, ty == 29u ? 1 : 0, b, mid, sd, n, pa, fpb, fpc, note);
            for (i = 0; i < n; i++) {
                int32_t x = b[i];
                s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
                b[i] = ul_ins_mix(x, mid[i], s->w);
                if (ti < NPART) {
                    int32_t sdv = mulq16(sd[i], (uint32_t)s->w << 1);
                    if (ins_ul_sd[ti]) ins_ul_side[ti][i] += sdv;
                    else ins_ul_side[ti][i] = sdv;
                }
            }
        }
        if (ti < NPART)
            ins_ul_sd[ti] = 1;
        break;
    }
    case 30:   /* PITCH (TripDeck / Stallion 1-voice pitch shifter): A = SEMI, B = FINE, C = FDBK */
    case 31: { /* PIT2  (TripDeck / Stallion 2-voice harmonizer):   A = INT1, B = INT2, C = BAL */
        int two = (ty == 31u);
        int32_t r1 = iul_ps_rate(a, two ? -1 : pb);
        int32_t r2 = two ? iul_ps_rate(pb, -1) : 0;
        int32_t fbk = two ? 0 : pc * 155;
        int32_t bal = pc >= 127 ? 128 : pc;
        int32_t w = s->w, in = u->ps_in, ph1 = u->ps_ph1, ph2 = u->ps_ph2, fb = u->ps_fb;
        uint32_t wp = u->ps_wp;
        int16_t *line = ins_ul_line[si];
        for (i = 0; i < n; i++) {
            int32_t x = b[i], y;
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            in = in + SL_SLOPE < 32768 ? in + SL_SLOPE : 32768;
            line[wp & (IUL_LINE_LEN - 1u)] =
                (int16_t)clamp(mulq15(clamp(x >> 2, -32767, 32767), in) + iul_mulq15z(fb, fbk), -32767, 32767);
            wp++;
            y = iul_ps_voice(line, wp, &ph1, r1);
            if (two)
                y += ((iul_ps_voice(line, wp, &ph2, r2) - y) * bal) >> 7;
            fb = y;
            b[i] = ul_ins_mix(x, y << 2, w);
        }
        s->w = w; u->ps_in = in; u->ps_ph1 = ph1; u->ps_ph2 = ph2; u->ps_fb = fb; u->ps_wp = (uint16_t)wp;
        break;
    }
    case 32: { /* PHAS6 (CS-1 / Stallion 6-stage analog phaser): A = RATE, B = DEPTH, C = FDBK */
        uint32_t k, inc = LFO_INC[a & 127] / CTL;
        int32_t fbk = pb >= 0 ? pc * 180 : 0;
        int32_t idx = 64 + ((osc_sine(u->ph + n * inc) * pb) >> 16);
        int32_t a1 = IUL_PH6_A[clamp(idx, 0, 127)];
        int32_t w = s->w, fb = u->ps_fb, dc = u->dc;
        int32_t ac = u->a6 ? u->a6 : a1, ad = (a1 - ac) / (int32_t)n;
        for (i = 0; i < n; i++) {
            int32_t x = b[i], v = clamp((x + 4) >> 3, -16383, 16383) + mulq15(fb, fbk), y;
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            for (k = 0; k < 6u; k++) {
                y = clamp(-mulq15(v, ac) + u->x6[k] + mulq15(u->y6[k], ac), -60000, 60000);
                u->x6[k] = v; u->y6[k] = y; v = y;
            }
            fb = clamp(v, -32767, 32767);
            ac += ad;
            y = v << 2;
            dc += ((y << 8) - dc) >> 9;
            b[i] = ul_ins_mix(x, (x >> 1) + y - (dc >> 8), w);
        }
        u->ph += n * inc;
        s->w = w; u->ps_fb = fb; u->dc = dc; u->a6 = a1;
        break;
    }
    case 33: { /* DELAY (Stallion short track delay 2..92 ms): A = TIME, B = FDBK, C = TONE */
        int32_t tgt = IUL_DI_MS[(a * 32) >> 7] * 11290;
        int32_t fbk = pb * 232;
        uint32_t k = (uint32_t)ins_lpk(pc), wp = u->ps_wp, odd = u->lc_cnt;
        int32_t w = s->w, in = u->ps_in, d = u->ps_ph1 ? u->ps_ph1 : tgt;
        int32_t acc = u->ps_acc, lp = u->lc_lp1;
        int16_t *line = ins_ul_line[si];
        for (i = 0; i < n; i++) {
            int32_t x = b[i], back, e, a0, a1, tap, v;
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            in = in + SL_SLOPE < 32768 ? in + SL_SLOPE : 32768;
            d += clamp(tgt - d, -32, 32);
            back = d >> 1;
            e = (int32_t)wp - 1 - (back >> 8);
            a0 = line[(uint32_t)e & (IUL_LINE_LEN - 1u)];
            a1 = line[(uint32_t)(e - 1) & (IUL_LINE_LEN - 1u)];
            tap = hermite4_q15((back & 255) << 7,
                               line[(uint32_t)(e + 1) & (IUL_LINE_LEN - 1u)], a0, a1,
                               line[(uint32_t)(e - 2) & (IUL_LINE_LEN - 1u)]);
            v = mulq16((tap << 4) - lp, k);
            tap = v + lp;
            lp = tap + v;
            tap = (tap + 8) >> 4;
            v = clamp(mulq15(clamp(x >> 2, -32767, 32767), in) + softclip(iul_mulq15z(tap, fbk)), -32767, 32767);
            if (odd) {
                line[wp & (IUL_LINE_LEN - 1u)] = (int16_t)((acc + v) >> 1);
                wp++;
            } else {
                acc = v;
            }
            odd ^= 1u;
            b[i] = ul_ins_mix(x, x + (tap << 2), w);
        }
        s->w = w; u->ps_in = in; u->ps_ph1 = d; u->ps_acc = acc; u->lc_lp1 = lp;
        u->ps_wp = (uint16_t)wp; u->lc_cnt = (uint8_t)odd;
        break;
    }
    case 34: { /* LOCMP (Airwindows Pop3 MIT + Lo-Fi / Stallion): A = COMP, B = LOFI, C = TONE */
        int32_t xv = (127 - a) * 258, uu = mulq15(xv, xv), thr = mulq15(uu, uu);
        int32_t pk = 0, tg, g1, dg, g, w = s->w, lp1 = u->lc_lp1, lp2 = u->lc_lp2, hd = u->lc_hd;
        uint32_t sh = (uint32_t)(pb * 10) / 127u;
        uint32_t hold = pb ? INS_HOLD[15 - (pb * 8) / 127] : 1u, cnt = u->lc_cnt;
        uint32_t k = (uint32_t)ins_lpk(pc);
        if (thr < 33) thr = 33;
        for (i = 0; i < n; i++) {
            int32_t ax = b[i] < 0 ? -b[i] : b[i];
            if (ax > pk) pk = ax;
        }
        tg = pk > thr ? (int32_t)(((uint32_t)thr << 15) / (uint32_t)pk) : 32768;
        u->lc_cp += mulq15(tg - u->lc_cp, pk > thr ? 920 : 504);
        g1 = (int32_t)(((8192 + ((u->lc_cp * 3) >> 2)) * (int32_t)IUL_LC_MAKEUP[a >> 3] + 2048) >> 12);
        g = u->lc_cg;
        dg = (g1 - g) / (int32_t)n;
        for (i = 0; i < n; i++) {
            int32_t x = b[i], y, v;
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            g += dg;
            y = (int32_t)(((int64_t)x * g) >> 15);
            if (!cnt) {
                hd = ins_shape(IT_CRUSH, clamp(y, -262144, 262143), sh);
                cnt = hold;
            }
            cnt--;
            y = hd << 4;
            v = mulq16(y - lp1, k); y = v + lp1; lp1 = y + v;
            v = mulq16(y - lp2, k); y = v + lp2; lp2 = y + v;
            b[i] = ul_ins_mix(x, (y + 8) >> 4, w);
        }
        s->w = w; u->lc_cg = g1; u->lc_lp1 = lp1; u->lc_lp2 = lp2; u->lc_hd = hd; u->lc_cnt = (uint8_t)cnt;
        break;
    }
    case 35: { /* VINYL (DUELL 0.2.14): A = DUST (clicks/s), B = NOIS (hiss), C = WARP (0.556 Hz) */
        int32_t w = s->w, dep_t = pc << 8, dep = u->vn_dep, lp = u->vn_lp, hp = u->vn_hp;
        int32_t dcx = u->vn_dcx, dcy = u->vn_dcy, clk = u->vn_clk, dhp = u->vn_dhp;
        uint32_t ph = u->vn_ph, rng = u->vn_rng ? u->vn_rng : (0x6D2B79F5u ^ (slot + ti * 131u));
        uint32_t thr = 0, cw = s->ph;
        int32_t namp = (pb * pb) >> 5;
        int32_t k_lp = ins_lpk(107);
        int32_t warp_step = (dep >> 8) * 141 / 127;
        uint32_t dd0, dd1, ni = n ? n : 1u;
        if (a) {
            uint32_t q = (16u + ((uint32_t)a & 15u)) << ((uint32_t)a >> 4);
            thr = q * 6087u;
        }
        dep += ((dep_t - dep) * (int32_t)ni) >> 10;
        {
            int32_t s0 = (osc_sine(ph) * warp_step) >> 15;
            uint32_t ph1 = ph + (uint32_t)(54120u * ni);
            int32_t s1 = (osc_sine(ph1) * warp_step) >> 15;
            dd0 = (uint32_t)((4 << 8) + ((s0 + warp_step) >> 1));
            dd1 = (uint32_t)((4 << 8) + ((s1 + warp_step) >> 1));
            ph = ph1;
        }
        for (i = 0; i < n; i++) {
            int32_t x = b[i], y, dcur, c0, c1, nz, ns;
            uint32_t di, f, r;
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            s->line[cw & (IL_LEN - 1u)] = (int16_t)clamp(x >> 3, -32767, 32767);
            dcur = (int32_t)dd0 + (((int32_t)(dd1 - dd0) * (int32_t)i) / (int32_t)ni);
            if (dcur < (2 << 8)) dcur = 2 << 8;
            if (dcur > (160 << 8)) dcur = 160 << 8;
            di = (uint32_t)dcur >> 8;
            f = (uint32_t)dcur & 255u;
            c0 = s->line[(cw - di) & (IL_LEN - 1u)];
            c1 = s->line[(cw - di - 1u) & (IL_LEN - 1u)];
            y = hermite4_q15((int32_t)(f << 7),
                             s->line[(cw - di + 1u) & (IL_LEN - 1u)], c0, c1,
                             s->line[(cw - di - 2u) & (IL_LEN - 1u)]) << 3;
            {
                int32_t dhp_s = y - hp;
                hp += (dhp_s >= 0) ? ((dhp_s + 63) >> 6) : -((-dhp_s + 63) >> 6);
            }
            y -= hp;
            lp += mulq16(y - lp, (uint32_t)k_lp);
            y = lp;
            rng = rng * 1664525u + 1013904223u;
            r = rng;
            if (thr && r < thr) {
                int32_t mag = (int32_t)(4000u + ((r >> 12) & 8191u));
                clk += (r & 0x400u) ? mag : -mag;
            }
            clk -= (clk >= 0) ? (clk >> 4) : -((-clk) >> 4);
            if (clk > -16 && clk < 16) clk = 0;
            nz = ((int32_t)(rng >> 16) - 32768) * namp >> 12;
            dhp += (nz - dhp) >> 3;
            ns = nz - dhp + clk;
            y += ns;
            {
                int32_t leak = (dcy > 0) ? ((dcy + 1023) >> 10)
                             : ((dcy < 0) ? -((-dcy + 1023) >> 10) : 0);
                y = y - dcx + dcy - leak;
            }
            dcx = lp + ns;
            dcy = y;
            cw++;
            b[i] = ul_ins_mix(x, clamp(y, -65535, 65535), w);
        }
        s->w = w; s->ph = cw; u->vn_ph = ph; u->vn_rng = rng; u->vn_dep = dep;
        u->vn_lp = lp; u->vn_hp = hp; u->vn_dcx = dcx; u->vn_dcy = dcy; u->vn_clk = clk; u->vn_dhp = dhp;
        break;
    }
    case 36: { /* TWIDTH (Tessera FX_WIDTH): 4 cascaded L-only biquad all-passes (R stays dry) */
        uint32_t inc = LFO_INC[clamp(a, 0, 127)] >> CTL_LOG2;
        int32_t tri = (int32_t)pf_tri(u->ph) >> 8; /* -128..+127 */
        int32_t sweep = (tri * pb) >> 7;
        int32_t lvl = LEVEL_Q12[pc & 127], k;
        float b0[4], b1[4], b2[4];
        for (k = 0; k < 4; k++) {
            int32_t hz = clamp(180 + k * 310 + sweep * (3 + (pb >> 3)), 60, 12000);
            float w0 = 6.2831853f * (float)hz / 44100.0f;
            float alpha = sinf(w0) / (2.0f * 0.65f);
            float c0 = cosf(w0), norm = 1.0f / (1.0f + alpha);
            b0[k] = (1.0f - alpha) * norm;
            b1[k] = (-2.0f * c0) * norm;
            b2[k] = (1.0f + alpha) * norm; /* a1 = b1, a2 = b0 for 2nd-order AP */
        }
        for (i = 0; i < n; i++) {
            int32_t x = b[i], y_ap, d;
            float yf = (float)x;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            for (k = 0; k < 4; k++) {
                float yo = b0[k] * yf + u->tw_z1[k];
                u->tw_z1[k] = b1[k] * (yf - yo) + u->tw_z2[k];
                u->tw_z2[k] = b2[k] * yf - b0[k] * yo;
                yf = yo;
            }
            y_ap = clamp((int32_t)yf, -65535, 65535);
            d = mulq16(((y_ap - x) * lvl) >> 12, (uint32_t)s->w << 1);
            b[i] = x + (d >> 1);
            if (ti < NPART) {
                int32_t sdv = d >> 1;
                if (ins_ul_sd[ti]) ins_ul_side[ti][i] += sdv;
                else ins_ul_side[ti][i] = sdv;
            }
        }
        u->ph += n * inc;
        if (ti < NPART) ins_ul_sd[ti] = 1;
        break;
    }
    case 37: { /* TDRIVE (Tessera FX_DRIVE): ADAA2 soft-saturator (1x..32x) + ADAA2 triangle wavefolder + auto makeup */
        int32_t drv_q8 = 256 + ((a * a * 7936) / (127 * 127)); /* 1.0x .. 32.0x in Q8 */
        float fold_f = (float)pb * (1.0f / 127.0f);
        int32_t mk_q12 = 4096 * 256 / (256 + ((drv_q8 - 256) >> 2));
        int32_t lvl = LEVEL_Q12[pc & 127];
        float out_scale = (float)mk_q12 * (float)lvl * (32768.0f / (4096.0f * 4096.0f));
        for (i = 0; i < n; i++) {
            int32_t x = b[i], xg, y;
            float xf, ov, wf, m;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            xg = (int32_t)(((int64_t)x * drv_q8) >> 8);
            xf = fm_clampf((float)xg * (1.0f / 32768.0f), -64.0f, 64.0f);
            ov = fm_tanh_adaa2(xf, &u->td_tanh_st);
            wf = fm_fold_adaa2(xf, &u->td_fold_st);
            m = ov + (wf - ov) * fold_f;
            y = clamp((int32_t)(m * out_scale), -32767, 32767);
            b[i] = ul_ins_mix(x, y, s->w);
        }
        break;
    }
    case 38: { /* IT_OTT: Phase-Matched LR4 3-band OTT w/ RMS+Peak dual-envelope up/down compression (A=DEPTH, B=AMT, C=GAIN) */
        const float k = 1.41421356f;
        const float g_lo = 0.017811f; /* tan(pi * 250 / 44100) */
        const float a1_lo = 1.0f / (1.0f + g_lo * (g_lo + k));
        const float a2_lo = g_lo * a1_lo, a3_lo = g_lo * a2_lo;
        const float g_hi = 0.17998f;  /* tan(pi * 2500 / 44100) */
        const float a1_hi = 1.0f / (1.0f + g_hi * (g_hi + k));
        const float a2_hi = g_hi * a1_hi, a3_hi = g_hi * a2_hi;
        /* 2nd-order allpass phase-matcher at 2.5 kHz for low band (matches LR4 mid+high phase) */
        const float ap_w0 = 6.2831853f * (2500.0f / 44100.0f);
        const float ap_alpha = fm_sinf(ap_w0) / (2.0f * 0.70710678f);
        const float ap_c0 = fm_cosf(ap_w0), ap_norm = 1.0f / (1.0f + ap_alpha);
        const float ap_b0 = (1.0f - ap_alpha) * ap_norm;
        const float ap_b1 = (-2.0f * ap_c0) * ap_norm;
        const float ap_b2 = (1.0f + ap_alpha) * ap_norm;
        float depth = (float)a * (1.0f / 127.0f);
        float amt = (float)pb * (1.0f / 127.0f);
        float mk = 0.65f + (float)pc * (1.0f / 64.0f);
        for (i = 0u; i < n; i++) {
            int32_t x = b[i];
            float xf = (float)x * (1.0f / 32768.0f);
            float lo_raw, mid_hi, lo_ap, mid_b, hi_b;
            float bd[3], sum = 0.0f, y;
            uint32_t band;
            ul_lr4_stage(xf, a1_lo, a2_lo, a3_lo, k, u->ott_lp1, u->ott_lp2, u->ott_hp1, u->ott_hp2, &lo_raw, &mid_hi);
            ul_lr4_stage(mid_hi, a1_hi, a2_hi, a3_hi, k, u->ott_lp3, u->ott_lp4, u->ott_hp3, u->ott_hp4, &mid_b, &hi_b);
            lo_ap = ap_b0 * lo_raw + u->ott_ap_z1;
            u->ott_ap_z1 = ap_b1 * (lo_raw - lo_ap) + u->ott_ap_z2;
            u->ott_ap_z2 = ap_b2 * lo_raw - ap_b0 * lo_ap;
            bd[0] = lo_ap;
            bd[1] = mid_b;
            bd[2] = hi_b;
            for (band = 0u; band < 3u; band++) {
                float v = bd[band];
                float av = v < 0.0f ? -v : v;
                float pk_c = av > u->ott_pk[band] ? 0.14f : 0.0025f;
                float e, g;
                u->ott_rms[band] += 0.0009f * (v * v - u->ott_rms[band]);
                u->ott_pk[band] += (av - u->ott_pk[band]) * pk_c;
                e = 0.65f * fm_sqrtf(u->ott_rms[band] > 1.0e-8f ? u->ott_rms[band] : 1.0e-8f)
                  + 0.35f * u->ott_pk[band] + 0.0005f;
                /* Continuous piecewise-smooth OTT band gain (zero threshold jumps) */
                if (e < 0.15f) {
                    g = 1.0f + depth * (0.45f + 2.15f * ((0.15f - e) / 0.15f));
                } else if (e > 0.24f) {
                    float knee = 1.0f + depth * 0.45f;
                    g = knee * (0.24f / (0.24f + (e - 0.24f) * (1.0f + depth * 2.8f)));
                } else {
                    g = 1.0f + depth * 0.45f;
                }
                g = fm_clampf(1.0f + (g - 1.0f) * amt, 0.2f, 4.0f);
                sum += v * g;
            }
            y = fm_tanhf(sum * mk * 0.85f) * 32767.0f;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            b[i] = ul_ins_mix(x, clamp((int32_t)y, -32767, 32767), s->w);
        }
        for (i = 0u; i < 3u; i++) {
            u->ott_rms[i] = fm_flush(u->ott_rms[i]);
            u->ott_pk[i] = fm_flush(u->ott_pk[i]);
        }
        break;
    }
    case 42: { /* IT_TAPE2: Jiles-Atherton hysteresis + head bump SVF + HF bias + flutter (A=DRIVE, B=BIAS, C=FLUTT) */
        float drv = 1.0f + (float)a * (3.8f / 127.0f);
        float bias_norm = (float)pb * (1.0f / 127.0f);
        float bias_off = (bias_norm - 0.5f) * 0.28f;
        float hf_k = 0.25f + bias_norm * 0.58f;
        float fl_depth = (float)pc * (22.0f / 127.0f);
        float comp = 1.0f / (1.0f + (drv - 1.0f) * 0.42f);
        uint32_t inc_fl = 535000u; /* ~5.5 Hz flutter */
        uint8_t wi = u->ja_wi;
        for (i = 0u; i < n; i++) {
            int32_t x = b[i];
            float xf = fm_clampf((float)x * (1.0f / 32768.0f), -4.0f, 4.0f);
            float dc = ul_ja_tape_step(u, xf, drv, bias_off, 0.28f, hf_k);
            float mod = (float)osc_sine(u->ja_ph) * (1.0f / 32768.0f);
            float dly = (pc == 0) ? 0.0f : (16.0f + fl_depth * (0.5f + 0.5f * mod));
            int32_t d0 = (int32_t)dly;
            float frac = dly - (float)d0;
            uint32_t r0 = ((uint32_t)wi - (uint32_t)d0) & 127u;
            uint32_t r1 = (r0 - 1u) & 127u;
            float tap;
            u->ja_ring[wi] = dc;
            tap = u->ja_ring[r0] + frac * (u->ja_ring[r1] - u->ja_ring[r0]);
            wi = (uint8_t)((wi + 1u) & 127u);
            u->ja_ph += inc_fl;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            b[i] = ul_ins_mix(x, clamp((int32_t)(tap * comp * 32000.0f), -32767, 32767), s->w);
        }
        u->ja_wi = wi;
        u->ja_m = fm_flush(u->ja_m);
        u->ja_dc_y = fm_flush(u->ja_dc_y);
        u->ja_hb_ic1 = fm_flush(u->ja_hb_ic1);
        u->ja_hb_ic2 = fm_flush(u->ja_hb_ic2);
        u->ja_hf_lp = fm_flush(u->ja_hf_lp);
        break;
    }
    case 39: case 40: case 41: case 43: case 44: case 45:
        ul_perf6_ins_run(si, u, b, n, tw, ty, a, pb, pc, &s->w, ti);
        break;
    case UL_ORBIT360_INS_ID: { /* ORB360 (Wave 3 360 Spatial Orbit Panner): A=RATE, B=DEPTH, C=AZIM */
        int32_t sd[CTL];
        ul_orbit360_process(si, b, sd, n, tw, a, pb, pc, &s->w, ti < NPART);
        if (ti < NPART) {
            for (i = 0; i < n; i++) {
                if (ins_ul_sd[ti]) ins_ul_side[ti][i] += sd[i];
                else ins_ul_side[ti][i] = sd[i];
            }
            ins_ul_sd[ti] = 1;
        }
        break;
    }
    case 47: { /* IT_CONVL: Signalsmith RealFFT Partitioned Convolution (bound) or 32-tap FIR + 4-stage Allpass Tail fallback: A=IR(0..7), B=DAMP, C=LVL */
        uint32_t ir_idx = (uint32_t)((a * (int32_t)UL_CONVL_IR_N) >> 7);
        int32_t lvl = LEVEL_Q12[pc & 127];
        if (ir_idx >= UL_CONVL_IR_N) ir_idx = 0u;
        if (ul_w3_hooks.convl_f32) {
            float fbuf[CTL];
            uint32_t blk = n > CTL ? CTL : n;
            float tone01 = 1.0f - (float)pb * (0.85f / 127.0f);
            for (i = 0u; i < blk; i++)
                fbuf[i] = (float)b[i] * (1.0f / 32768.0f);
            ul_w3_hooks.convl_f32(si, fbuf, blk, ir_idx, 1.0f, 0.0f, tone01);
            for (i = 0u; i < blk; i++) {
                int32_t x = b[i];
                int32_t y = clamp((((int32_t)(fbuf[i] * 32768.0f)) * lvl) >> 12, -262144, 262144);
                s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
                b[i] = ul_ins_mix(x, y, s->w);
            }
        } else {
            static const uint16_t AP_LEN[4] = {113u, 179u, 263u, 373u};
            int32_t damp_k = ins_lpk(127 - ((pb * 110) >> 7));
            const int16_t *ir = UL_CONVL_IRS[ir_idx];
            int16_t *hist = ins_ul_comb[si];
            int16_t *tail = ins_ul_line[si];
            uint32_t wp = u->convl_wp & 31u, twp = u->ps_wp, k;
            int32_t lp = u->convl_lp;
            float ap_g = (ir_idx == 4u) ? 0.15f : 0.48f;
            for (i = 0u; i < n; i++) {
                int32_t x = b[i], y;
                int64_t acc = 0;
                float yf, tap;
                s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
                hist[wp] = (int16_t)clamp((x + 4) >> 3, -32767, 32767);
                for (k = 0u; k < UL_CONVL_TAPS; k++)
                    acc += (int64_t)hist[(wp - k) & 31u] * (int64_t)ir[k];
                wp = (wp + 1u) & 31u;
                yf = (float)(acc >> 14) * (8.0f / 32768.0f);
                /* 4-stage Schroeder allpass dispersion tail for C99 fallback */
                for (k = 0u; k < 4u; k++) {
                    uint32_t base = k * 512u;
                    float bo = (float)tail[base + ((twp - AP_LEN[k]) & 511u)] * (1.0f / 32768.0f);
                    float v = yf + ap_g * bo;
                    tail[base + (twp & 511u)] = (int16_t)clamp((int32_t)(fm_clampf(v, -1.0f, 1.0f) * 32767.0f), -32767, 32767);
                    yf = bo - ap_g * v;
                }
                tap = yf * 0.55f + (float)(acc >> 14) * (4.0f / 32768.0f);
                twp++;
                y = (int32_t)(tap * 32768.0f);
                lp += mulq16(y - lp, (uint32_t)damp_k);
                y = clamp((lp * lvl) >> 12, -262144, 262144);
                b[i] = ul_ins_mix(x, y, s->w);
            }
            u->convl_wp = (uint16_t)wp;
            u->ps_wp = (uint16_t)twp;
            u->convl_lp = lp;
        }
        break;
    }
    case 48: { /* IT_MBSPLT (fallback when used in Insert 2/3): LR4 crossover + M/S width */
        int32_t lo_b[CTL], hi_b[CTL];
        int32_t mode = (a * 3) >> 7;
        ul_mbsplt_split(slot, ti, b, lo_b, hi_b, n, mode, pb, &s->w, tw);
        for (i = 0u; i < n; i++) {
            int32_t dry = b[i];
            int32_t wet_v = lo_b[i] + hi_b[i];
            b[i] = ul_ins_mix(dry, wet_v, s->w);
        }
        break;
    }
    case 49: { /* IT_NNTUBE: chowdsp_wdf 12AX7 Triode WDF (bound) or C99 asymmetrical triode + MLP fallback: A=MODEL, B=DRIVE, C=BIAS */
        uint32_t mod_idx = (uint32_t)((a * (int32_t)UL_NN_MODEL_N) >> 7);
        if (mod_idx >= UL_NN_MODEL_N) mod_idx = 0u;
        if (ul_w3_hooks.wdf_tube_f32 && mod_idx < 3u) {
            float fbuf[CTL];
            uint32_t blk = n > CTL ? CTL : n;
            float drv01 = (float)pb * (1.0f / 127.0f);
            float bias_f = (((float)pc * (1.0f / 127.0f)) - 0.5f) * 2.0f;
            float tone_f = (mod_idx == 0u) ? 0.78f : (mod_idx == 1u ? 0.45f : 0.92f);
            for (i = 0u; i < blk; i++)
                fbuf[i] = (float)b[i] * (1.0f / 32768.0f);
            ul_w3_hooks.wdf_tube_f32(si, fbuf, blk, drv01, bias_f, tone_f);
            for (i = 0u; i < blk; i++) {
                int32_t x = b[i];
                s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
                b[i] = ul_ins_mix(x, clamp((int32_t)(fbuf[i] * 32768.0f), -262144, 262144), s->w);
            }
        } else {
            float drv = 0.8f + ((float)pb * (1.0f / 127.0f)) * 3.8f;
            float bias = (((float)pc * (1.0f / 127.0f)) - 0.5f) * 0.65f;
            float prev_x = u->nn_prev_x, dcx = u->nn_dc_x, dcy = u->nn_dc_y;
            float mk = 1.0f / (0.85f + 0.35f * drv);
            uint32_t h;
            for (i = 0u; i < n; i++) {
                int32_t x = b[i];
                float xf = fm_clampf((float)x * (1.0f / 32768.0f), -4.0f, 4.0f);
                float x0 = xf * drv + bias;
                float x1 = (xf - prev_x) * 0.5f * drv;
                float out_f = UL_NN_SKIP[mod_idx] * x0;
                /* Asymmetrical triode conduction blend + 2-layer Tanh MLP */
                float tri = (x0 >= 0.0f) ? fm_tanhf(x0 * 1.15f) : (fm_tanhf(x0 * 0.75f) * 0.85f);
                s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
                prev_x = xf;
                for (h = 0u; h < 4u; h++) {
                    float act = fm_tanh_adaa1(UL_NN_W1[mod_idx][h][0] * x0 + UL_NN_W1[mod_idx][h][1] * x1 + UL_NN_B1[mod_idx][h],
                                              &u->nn_h_x1[h], &u->nn_h_F1[h]);
                    out_f += UL_NN_W2[mod_idx][h] * act;
                }
                out_f = fm_tanh_adaa2(0.75f * out_f + 0.25f * tri, &u->nn_out_st) * mk * 1.15f;
                {
                    float dc = out_f - dcx + 0.995f * dcy;
                    dcx = out_f;
                    dcy = dc;
                    b[i] = ul_ins_mix(x, clamp((int32_t)(dc * 32768.0f), -262144, 262144), s->w);
                }
            }
            u->nn_prev_x = fm_flush(prev_x);
            u->nn_dc_x   = fm_flush(dcx);
            u->nn_dc_y   = fm_flush(dcy);
        }
        break;
    }
    case 50: { /* IT_USER: Programmable parameter gain/morph bridge: A=PRM1, B=MORPH, C=LVL */
        const ul_user_dsp_cfg_t *uc = &ul_user_dsp_cfg[ti % NTRK];
        uint8_t byp = uc->inited ? uc->bypass : 0u;
        float prm1 = (float)a * (1.0f / 127.0f);
        float morph = (float)pb * (1.0f / 127.0f);
        float lp_a = fm_clampf(0.12f + 0.84f * morph, 0.08f, 0.96f);
        int32_t lvl = LEVEL_Q12[pc & 127];
        float lp = u->nn_dc_x;
        float drv = 1.0f + 2.2f * prm1 + (uc->inited ? (float)uc->ins_p[3] * (1.0f / 127.0f) : 0.0f);
        for (i = 0u; i < n; i++) {
            int32_t x = b[i], y;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            if (byp) {
                y = x;
            } else {
                float xf = fm_clampf((float)x * (1.0f / 32768.0f), -4.0f, 4.0f);
                float sh = fm_tanhf(xf * drv);
                lp += lp_a * (sh - lp);
                y = clamp((((int32_t)(lp * 32768.0f)) * lvl) >> 12, -262144, 262144);
            }
            b[i] = ul_ins_mix(x, y, s->w);
        }
        u->nn_dc_x = fm_flush(lp);
        break;
    }
    case 51: { /* IT_INHARM: Pitch-tracked inharmonic modal/allpass stretch resonator (A=STRETCH, B=DECAY, C=DAMP) */
        float stretch = (float)a * (1.0f / 127.0f);
        float decay01 = (float)pb * (1.0f / 127.0f);
        float damp01  = (float)pc * (1.0f / 127.0f);
        /* Track the most-recently-triggered active voice (preferring held gates) */
        float f0 = 130.81f;
        if (ti < NTRK) {
            uint8_t ln = ul_track_latest_note(ti, 0u);
            if (ln > 0u)
                f0 = 440.0f * fm_exp2f(((float)ln - 69.0f) * (1.0f / 12.0f));
        }
        float dly_samps = (float)FS / (f0 > 40.0f ? f0 : 40.0f);
        while (dly_samps > (float)(IL_LEN - 4u)) dly_samps *= 0.5f;
        float ap_c = fm_clampf(0.10f + 0.72f * stretch, 0.08f, 0.84f);
        /* v5.33: subtract exact 4-stage cascaded allpass DC phase delay so STRETCH stays dead-on in tune */
        float ap_pd = 4.0f * (1.0f + ap_c) / (1.0f - ap_c);
        dly_samps = fm_clampf(dly_samps - ap_pd, 2.0f, (float)(IL_LEN - 4u));
        uint32_t d_i = (uint32_t)dly_samps;
        float d_f = dly_samps - (float)d_i;
        float fb_g = fm_clampf(0.32f + 0.62f * decay01, 0.20f, 0.94f);
        float lp_a = fm_clampf(0.88f - 0.72f * damp01, 0.10f, 0.92f);
        float lp = u->nn_dc_x;
        float dcx = u->nn_prev_x, dcy = u->nn_dc_y;
        for (i = 0u; i < n; i++) {
            int32_t x = b[i];
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            uint32_t rp0 = (s->wp + IL_LEN - d_i) & (IL_LEN - 1u);
            uint32_t rp1 = (rp0 + IL_LEN - 1u) & (IL_LEN - 1u);
            float rd0 = (float)s->line[rp0] * (1.0f / 16384.0f);
            float rd1 = (float)s->line[rp1] * (1.0f / 16384.0f);
            float rd = rd0 + (rd1 - rd0) * d_f; /* fractional linear interpolation */
            float ap_in = rd;
            uint32_t stg;
            /* 4-stage cascaded dispersion allpass creates authentic stiff/bell inharmonicity */
            for (stg = 0u; stg < 4u; stg++) {
                float x1 = u->nn_h_x1[stg];
                float y1 = u->nn_h_F1[stg];
                float ap_out = -ap_c * ap_in + x1 + ap_c * y1;
                u->nn_h_x1[stg] = fm_flush(ap_in);
                u->nn_h_F1[stg] = fm_flush(fm_clampf(ap_out, -4.0f, 4.0f));
                ap_in = u->nn_h_F1[stg];
            }
            lp += lp_a * (ap_in - lp);
            float dc = lp - dcx + 0.995f * dcy;
            dcx = lp;
            dcy = fm_flush(dc);
            float xf = fm_clampf((float)x * (1.0f / 32768.0f), -4.0f, 4.0f);
            float wr = fm_tanhf(xf * 0.45f + dcy * fb_g);
            s->line[s->wp] = (int16_t)clamp((int32_t)(wr * 16384.0f), -30000, 30000);
            s->wp = (uint16_t)((s->wp + 1u) & (IL_LEN - 1u));
            b[i] = ul_ins_mix(x, clamp((int32_t)((xf * 0.55f + dcy * 0.95f) * 32768.0f), -262144, 262144), s->w);
        }
        u->nn_dc_x   = fm_flush(lp);
        u->nn_prev_x = fm_flush(dcx);
        u->nn_dc_y   = fm_flush(dcy);
        break;
    }
    case 52: { /* IT_P12: Clean-room Prophet 12 Character + Tuned Feedback (A=DRIVE/GIRTH, B=HACK/DECIM, C=TFB/AIR) */
        float drv01  = (float)a * (1.0f / 127.0f);
        float hack01 = (float)pb * (1.0f / 127.0f);
        float tfb01  = (float)pc * (1.0f / 127.0f);
        /* Girth low-shelf & Air high-shelf tilt + soft asymmetric Drive (ReplicantPeak-inspired pre/post saturation) */
        float drv_g  = 1.0f + 3.2f * drv01;
        float mk_g   = 1.0f / (1.0f + 0.55f * drv01);
        float girth  = 0.35f * drv01;
        float air_g  = 0.38f * tfb01;
        /* Hack (bit depth) & Decimate (sample-rate hold) */
        uint32_t hold_n = 1u + (uint32_t)(hack01 * 7.0f);
        float quant = 32.0f + (1.0f - hack01) * 4064.0f;
        float inv_q = 1.0f / quant;
        /* Tuned Feedback pitch-tracked comb delay (tracks latest active voice) */
        float f0 = 130.81f;
        if (ti < NTRK) {
            uint8_t ln = ul_track_latest_note(ti, 0u);
            if (ln > 0u)
                f0 = 440.0f * fm_exp2f(((float)ln - 69.0f) * (1.0f / 12.0f));
        }
        float dly_samps = (float)FS / (f0 > 45.0f ? f0 : 45.0f);
        while (dly_samps > (float)(IL_LEN - 4u)) dly_samps *= 0.5f;
        uint32_t d_i = (uint32_t)fm_clampf(dly_samps, 16.0f, (float)(IL_LEN - 4u));
        float tfb_g = 0.68f * tfb01;
        float lp_g = u->nn_dc_x;
        float prev_air = u->nn_prev_x;
        float held = u->nn_dc_y;
        uint32_t cnt = (uint32_t)(u->env & 0xFF);
        for (i = 0u; i < n; i++) {
            int32_t x = b[i];
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            float xf = fm_clampf((float)x * (1.0f / 32768.0f), -4.0f, 4.0f);
            /* Subtle analog pre-drive + Tuned Feedback injection */
            uint32_t rp = (s->wp + IL_LEN - d_i) & (IL_LEN - 1u);
            float tfb = (float)s->line[rp] * (1.0f / 16384.0f);
            float sig = fm_tanhf((xf + tfb * tfb_g) * drv_g) * mk_g;
            /* Girth (low boost) + Air (high tilt) */
            lp_g += 0.045f * (sig - lp_g);
            float air = sig - prev_air;
            prev_air = sig;
            sig = sig + girth * lp_g + air_g * air;
            /* Hack + Decimate */
            if (hack01 > 0.02f) {
                if (cnt == 0u) {
                    held = fm_floorf(sig * quant + 0.5f) * inv_q;
                    cnt = hold_n;
                }
                cnt--;
                sig = sig + hack01 * (held - sig);
            }
            /* Post-filter analog warm clip + write TFB comb */
            float out_f = fm_tanhf(sig * 1.15f) * 0.90f;
            s->line[s->wp] = (int16_t)clamp((int32_t)(out_f * 16384.0f), -30000, 30000);
            s->wp = (uint16_t)((s->wp + 1u) & (IL_LEN - 1u));
            b[i] = ul_ins_mix(x, clamp((int32_t)(out_f * 32768.0f), -262144, 262144), s->w);
        }
        u->nn_dc_x   = fm_flush(lp_g);
        u->nn_prev_x = fm_flush(prev_air);
        u->nn_dc_y   = fm_flush(held);
        u->env       = (int32_t)(cnt & 0xFFu);
        break;
    }
    case 53: { /* IT_OTT3B: Clean-room 3-band upwards/downwards OTT compressor (A=DEPTH, B=UPWARD, C=TIME) */
        float depth = (float)a * (1.0f / 127.0f);
        float upwd  = (float)pb * (1.0f / 127.0f);
        float t01   = (float)pc * (1.0f / 127.0f);
        float k_lo  = 0.0308f;   /* ~220 Hz at 44.1 kHz */
        float k_hi  = 0.2896f;   /* ~2.4 kHz at 44.1 kHz */
        float atk_c = 0.018f - 0.014f * t01;
        float rel_c = 0.0022f - 0.0018f * t01;
        float lp_l  = u->nn_dc_x;
        float lp_h  = u->nn_prev_x;
        float el    = u->nn_dc_y;
        float em    = (float)(u->env & 0xFFFF) * (1.0f / 32768.0f);
        float eh    = (float)((uint32_t)u->env >> 16) * (1.0f / 32768.0f);
        const float ott_ref = 2.2f;
        const float ott_inv = 1.0f / ott_ref;
        for (i = 0u; i < n; i++) {
            int32_t x = b[i];
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            float xf = fm_clampf((float)x * (1.0f / 32768.0f), -4.0f, 4.0f) * ott_inv;
            lp_l += k_lo * (xf - lp_l);
            lp_h += k_hi * (xf - lp_h);
            float bl = lp_l;
            float bm = lp_h - lp_l;
            float bh = xf - lp_h;
            float al = bl < 0.0f ? -bl : bl;
            float am = bm < 0.0f ? -bm : bm;
            float ah = bh < 0.0f ? -bh : bh;
            el += (al > el ? atk_c : rel_c) * (al - el);
            em += (am > em ? atk_c : rel_c) * (am - em);
            eh += (ah > eh ? atk_c : rel_c) * (ah - eh);
            /* Upwards lift on quiet signal (<0.12) + downwards squash on loud signal (>0.32) */
            float gl = (el > 0.32f) ? (0.32f + (el - 0.32f) * 0.28f) / (el + 1e-4f)
                     : (el < 0.12f ? (1.0f + upwd * 1.15f * (0.12f - el) / (0.12f + 1e-4f)) : 1.0f);
            float gm = (em > 0.28f) ? (0.28f + (em - 0.28f) * 0.25f) / (em + 1e-4f)
                     : (em < 0.10f ? (1.0f + upwd * 1.25f * (0.10f - em) / (0.10f + 1e-4f)) : 1.0f);
            float gh = (eh > 0.22f) ? (0.22f + (eh - 0.22f) * 0.22f) / (eh + 1e-4f)
                     : (eh < 0.08f ? (1.0f + upwd * 1.10f * (0.08f - eh) / (0.08f + 1e-4f)) : 1.0f);
            float gl_c = fm_clampf(gl, 0.22f, 2.4f);
            float gm_c = fm_clampf(gm, 0.22f, 2.6f);
            float gh_c = fm_clampf(gh, 0.22f, 2.4f);
            float avg_g = (gl_c + gm_c + gh_c) * (1.0f / 3.0f);
            float auto_mk = (avg_g < 1.0f) ? (1.0f / sqrtf(fm_clampf(avg_g, 0.30f, 1.0f))) : 1.0f;
            float comp = (bl * gl_c + bm * gm_c + bh * gh_c) * auto_mk * (1.0f + 0.18f * upwd);
            float sig = xf + depth * (comp - xf);
            float out_f = fm_tanhf(sig * 0.90f) * (ott_ref * 1.02f);
            b[i] = ul_ins_mix(x, clamp((int32_t)(out_f * 32768.0f), -262144, 262144), s->w);
        }
        u->nn_dc_x   = fm_flush(lp_l);
        u->nn_prev_x = fm_flush(lp_h);
        u->nn_dc_y   = fm_flush(el);
        u->env = (int32_t)(((uint32_t)clamp((int32_t)(em * 32768.0f), 0, 65535)) |
                           (((uint32_t)clamp((int32_t)(eh * 32768.0f), 0, 65535)) << 16));
        break;
    }
    case 54: { /* IT_FFB914: Moog 914 Extended Range Fixed Filter Bank (A=CRV, B=TILT, C=RESO) */
        float in_f[CTL], out_f[CTL], gains[UL_FFB914_N_BANDS];
        const float ffb_ref = 2.2f;
        const float ffb_inv = 1.0f / ffb_ref;
        float reso01 = (float)pc * (1.0f / 127.0f);
        ul_ffb914_eval_gains(ti, (uint8_t)a, (uint8_t)pb, gains);
        for (i = 0u; i < n; i++)
            in_f[i] = fm_clampf((float)b[i] * (1.0f / 32768.0f), -4.0f, 4.0f) * ffb_inv;
        ul_ffb914_process_f32(&u->ffb914, in_f, out_f, n, gains, reso01, (float)FS);
        for (i = 0u; i < n; i++) {
            int32_t x = b[i];
            float y = fm_tanhf(out_f[i] * 0.96f) * (ffb_ref * 1.02f);
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            b[i] = ul_ins_mix(x, clamp((int32_t)(y * 32768.0f), -262144, 262144), s->w);
        }
        break;
    }
    case 55: { /* IT_SPRNG: Physical 6-stage allpass dispersive spring reverb */
        ul_sprng_process(si, b, n, a, pb, pc, &s->w, tw, SL_SLOPE);
        break;
    }
    case 56: { /* IT_NWDF: Lipschitz-bounded Neural Wave Digital Circuit & Amp Modeler */
        ul_nwdf_process(si, ti, b, n, a, pb, pc, &s->w, tw, SL_SLOPE);
        break;
    }
    case 57: { /* IT_SHFDN: Nonlinear Lossless Shimmer & Scattering FDN (DAFx 2025-2026) */
        ul_shfdn_process(si, b, n, a, pb, pc, &s->w, tw, SL_SLOPE);
        break;
    }
    case 58: { /* IT_SPFRZ: 16-Band Spectral Freeze & Blur (v5.32) */
        ul_spfrz_process(si, b, n, a, pb, pc, &s->w, tw, SL_SLOPE);
        break;
    }
    case 59: { /* IT_HTUNE: Real-time scale-locked Auto-Tune / Hard-Tune (v5.33) */
        float fl[CTL], fr[CTL];
        float ret01 = (float)a * (1.0f / 127.0f);
        float hum01 = (float)pb * (1.0f / 127.0f);
        float mix01 = (float)pc * (1.0f / 127.0f);
        int sc_i = (ti < NTRK) ? (int)clamp(trk[ti].p[P_SCALE], 0, 22) : 0;
        int root_pc = (ti < NTRK) ? (int)(trk[ti].p[P_ROOT] % 12) : 0;
        uint16_t smask = ul_scale_mask_12(sc_i);
        for (i = 0u; i < n; i++) {
            float x = fm_clampf((float)b[i] * (1.0f / 32768.0f), -4.0f, 4.0f);
            fl[i] = x; fr[i] = x;
        }
        ul_htune_process(&ul_ins_htune[si % (NTRK * 3u)], fl, fr, n, (float)FS, ret01, hum01, mix01, root_pc, smask);
        for (i = 0u; i < n; i++) {
            int32_t x = b[i];
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            b[i] = ul_ins_mix(x, clamp((int32_t)(fl[i] * 32768.0f), -262144, 262144), s->w);
        }
        break;
    }
    default:
        break;
    }
}

#endif /* UNLEASHED_FX_INS_UL_H */
