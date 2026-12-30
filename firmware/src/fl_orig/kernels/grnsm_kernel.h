/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #50 GRNSM
 * Polyphonic sample / granular / WSOLA overlap-add stretch / live-buffer engine:
 * Hann windowing, 4-pt Catmull-Rom Hermite & 8-tap Kaiser windowed-sinc interpolation,
 * grain scheduler with fade-steal & safe live-buffer age bounds, loop crossfading,
 * ADAA1 cubic soft-clipper feedback, and TPT ZDF SVF stereo voice renderer.
 * Zero dependency on any host shell; zero mutable static globals. */
#ifndef FL_ORIG_GRNSM_KERNEL_H
#define FL_ORIG_GRNSM_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_GRN_LIVE_GR 4u
#define FL_GRN_POLY_GR 6u

enum {
    FL_GRN_MODE_SAMPLE = 0,
    FL_GRN_MODE_SCAN,
    FL_GRN_MODE_CLOUD,
    FL_GRN_MODE_HIT,
    FL_GRN_MODE_FREEZE,
    FL_GRN_MODE_SPLAT,
    FL_GRN_MODE_STRETCH,
    FL_GRN_MODE_LIVEIN,
    FL_GRN_MODE_N
};

/* sin^2(pi * i / 256), Q15 grain window table */
static const int16_t FL_GRN_HANN_Q15[257] = {
    0, 5, 20, 44, 79, 123, 177, 241, 315, 398, 491, 593, 705, 827, 958, 1098,
    1247, 1406, 1573, 1749, 1935, 2128, 2331, 2542, 2761, 2989, 3224, 3468, 3719, 3978, 4244, 4518,
    4799, 5086, 5381, 5682, 5990, 6304, 6624, 6950, 7281, 7618, 7961, 8308, 8660, 9017, 9379, 9744,
    10114, 10487, 10864, 11244, 11628, 12014, 12403, 12794, 13187, 13583, 13980, 14378, 14778, 15178, 15580, 15981,
    16383, 16786, 17187, 17589, 17989, 18389, 18787, 19184, 19580, 19973, 20364, 20753, 21139, 21523, 21903, 22280,
    22653, 23023, 23388, 23750, 24107, 24459, 24806, 25149, 25486, 25817, 26143, 26463, 26777, 27085, 27386, 27681,
    27968, 28249, 28523, 28789, 29048, 29299, 29543, 29778, 30006, 30225, 30436, 30639, 30832, 31018, 31194, 31361,
    31520, 31669, 31809, 31940, 32062, 32174, 32276, 32369, 32452, 32526, 32590, 32644, 32688, 32723, 32747, 32762,
    32767, 32762, 32747, 32723, 32688, 32644, 32590, 32526, 32452, 32369, 32276, 32174, 32062, 31940, 31809, 31669,
    31520, 31361, 31194, 31018, 30832, 30639, 30436, 30225, 30006, 29778, 29543, 29299, 29048, 28789, 28523, 28249,
    27968, 27681, 27386, 27085, 26777, 26463, 26143, 25817, 25486, 25149, 24806, 24459, 24107, 23750, 23388, 23023,
    22653, 22280, 21903, 21523, 21139, 20753, 20364, 19973, 19580, 19184, 18787, 18389, 17989, 17589, 17187, 16786,
    16384, 15981, 15580, 15178, 14778, 14378, 13980, 13583, 13187, 12794, 12403, 12014, 11628, 11244, 10864, 10487,
    10114, 9744, 9379, 9017, 8660, 8308, 7961, 7618, 7281, 6950, 6624, 6304, 5990, 5682, 5381, 5086,
    4799, 4518, 4244, 3978, 3719, 3468, 3224, 2989, 2761, 2542, 2331, 2128, 1935, 1749, 1573, 1406,
    1247, 1098, 958, 827, 705, 593, 491, 398, 315, 241, 177, 123, 79, 44, 20, 5,
    0,
};

/* 8-tap Kaiser (beta=5.0) windowed-sinc kernel: 64 phases x 8 taps in Q14 (row sums == 16384) */
static const int16_t FL_GRN_SINC8_TAB[64][8] = {
    {    0,     0,     0, 16384,     0,     0,     0,     0},
    {  -19,    70,  -218, 16378,   227,   -72,    20,    -2},
    {  -37,   136,  -426, 16359,   462,  -146,    41,    -5},
    {  -55,   201,  -626, 16326,   706,  -223,    63,    -8},
    {  -71,   262,  -816, 16277,   959,  -302,    86,   -11},
    {  -86,   321,  -997, 16215,  1220,  -383,   109,   -15},
    { -101,   376, -1169, 16139,  1489,  -465,   134,   -19},
    { -114,   429, -1331, 16049,  1765,  -550,   159,   -23},
    { -126,   479, -1483, 15943,  2049,  -635,   184,   -27},
    { -138,   525, -1626, 15825,  2340,  -722,   211,   -31},
    { -148,   569, -1760, 15693,  2638,  -810,   238,   -36},
    { -157,   609, -1883, 15548,  2942,  -899,   265,   -41},
    { -166,   646, -1998, 15392,  3252,  -989,   293,   -46},
    { -173,   681, -2103, 15220,  3569, -1079,   321,   -52},
    { -180,   712, -2199, 15038,  3890, -1169,   349,   -57},
    { -185,   740, -2285, 14843,  4216, -1259,   377,   -63},
    { -190,   764, -2363, 14638,  4547, -1349,   406,   -69},
    { -194,   786, -2431, 14419,  4882, -1438,   435,   -75},
    { -197,   805, -2491, 14191,  5221, -1527,   463,   -81},
    { -199,   821, -2542, 13951,  5563, -1614,   492,   -88},
    { -200,   834, -2585, 13701,  5908, -1700,   520,   -94},
    { -201,   845, -2619, 13442,  6255, -1784,   547,  -101},
    { -201,   852, -2646, 13173,  6604, -1866,   575,  -107},
    { -200,   857, -2664, 12896,  6954, -1946,   601,  -114},
    { -199,   860, -2675, 12611,  7305, -2024,   627,  -121},
    { -197,   859, -2678, 12317,  7656, -2098,   652,  -127},
    { -194,   857, -2674, 12015,  8007, -2170,   677,  -134},
    { -191,   852, -2664, 11707,  8358, -2238,   700,  -140},
    { -188,   845, -2646, 11392,  8707, -2302,   722,  -146},
    { -184,   836, -2623, 11073,  9054, -2362,   743,  -153},
    { -179,   825, -2593, 10746,  9399, -2418,   762,  -158},
    { -175,   812, -2557, 10416,  9742, -2470,   780,  -164},
    { -170,   797, -2516, 10081, 10081, -2516,   797,  -170},
    { -164,   780, -2470,  9742, 10416, -2557,   812,  -175},
    { -158,   762, -2418,  9399, 10746, -2593,   825,  -179},
    { -153,   743, -2362,  9054, 11073, -2623,   836,  -184},
    { -146,   722, -2302,  8707, 11392, -2646,   845,  -188},
    { -140,   700, -2238,  8358, 11707, -2664,   852,  -191},
    { -134,   677, -2170,  8007, 12015, -2674,   857,  -194},
    { -127,   652, -2098,  7656, 12317, -2678,   859,  -197},
    { -121,   627, -2024,  7305, 12611, -2675,   860,  -199},
    { -114,   601, -1946,  6954, 12896, -2664,   857,  -200},
    { -107,   575, -1866,  6604, 13173, -2646,   852,  -201},
    { -101,   547, -1784,  6255, 13442, -2619,   845,  -201},
    {  -94,   520, -1700,  5908, 13701, -2585,   834,  -200},
    {  -88,   492, -1614,  5563, 13951, -2542,   821,  -199},
    {  -81,   463, -1527,  5221, 14191, -2491,   805,  -197},
    {  -75,   435, -1438,  4882, 14419, -2431,   786,  -194},
    {  -69,   406, -1349,  4547, 14638, -2363,   764,  -190},
    {  -63,   377, -1259,  4216, 14843, -2285,   740,  -185},
    {  -57,   349, -1169,  3890, 15038, -2199,   712,  -180},
    {  -52,   321, -1079,  3569, 15220, -2103,   681,  -173},
    {  -46,   293,  -989,  3252, 15392, -1998,   646,  -166},
    {  -41,   265,  -899,  2942, 15548, -1883,   609,  -157},
    {  -36,   238,  -810,  2638, 15693, -1760,   569,  -148},
    {  -31,   211,  -722,  2340, 15825, -1626,   525,  -138},
    {  -27,   184,  -635,  2049, 15943, -1483,   479,  -126},
    {  -23,   159,  -550,  1765, 16049, -1331,   429,  -114},
    {  -19,   134,  -465,  1489, 16139, -1169,   376,  -101},
    {  -15,   109,  -383,  1220, 16215,  -997,   321,   -86},
    {  -11,    86,  -302,   959, 16277,  -816,   262,   -71},
    {   -8,    63,  -223,   706, 16326,  -626,   201,   -55},
    {   -5,    41,  -146,   462, 16359,  -426,   136,   -37},
    {   -2,    20,   -72,   227, 16378,  -218,    70,   -19},
};

typedef struct {
    uint32_t pos_q12;
    uint32_t ph_q12;
    uint32_t len_q12;
    uint32_t t_step_q16;
    int32_t  step_q12;
    int16_t  rev;
    uint8_t  active;
    int8_t   pan;
    uint8_t  fade_rem;
} fl_grn_grain_t;

typedef struct {
    int32_t a1;
    int32_t a2;
    int32_t a3;
} fl_grn_tsvf_t;

typedef struct {
    int32_t x1;
    int64_t F1;
} fl_grn_adaa1_t;

typedef struct {
    int32_t *ic1;
    int32_t *ic2;
    int32_t *fbs;
    int32_t *ic1_r;
    int32_t *ic2_r;
    int32_t *fbs_r;
    fl_grn_adaa1_t *adaa;
    fl_grn_adaa1_t *adaa_r;
    int32_t *last_l;
    int32_t *last_r;
    uint32_t *xf_rem;
    int32_t xf_base_l;
    int32_t xf_base_r;
    int32_t *pk;
} fl_grn_post_state_t;

typedef struct {
    fl_grn_tsvf_t fc_0;
    fl_grn_tsvf_t fc_tgt;
    int32_t fb_0;
    int32_t fb_tgt;
    int32_t amp0;
    int32_t amp1;
    int32_t voice_fs;
    uint32_t ctl;
    uint32_t ctl_log2;
} fl_grn_block_env_t;

static inline int32_t fl_grn_clampi(int32_t x, int32_t lo, int32_t hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline int32_t fl_grn_mulq15(int32_t a, int32_t b)
{
    return (a * b) >> 15;
}

static inline int32_t fl_grn_amp_at(int32_t amp0, int32_t amp1, uint32_t ctl, uint32_t ctl_log2, uint32_t i)
{
    int32_t x = (amp1 - amp0) * (int32_t)i;
    return amp0 + ((x + ((x >> 31) & (int32_t)(ctl - 1u))) >> ctl_log2);
}

static inline int32_t fl_grn_voice_amp(int32_t s, const fl_grn_block_env_t *e, uint32_t i)
{
    return fl_grn_mulq15(fl_grn_mulq15(s, fl_grn_amp_at(e->amp0, e->amp1, e->ctl, e->ctl_log2, i)), e->voice_fs);
}

static inline int32_t fl_grn_hermite4_q15(int32_t f, int32_t y0, int32_t y1, int32_t y2, int32_t y3)
{
    int32_t c1 = (y2 - y0) >> 1;
    int32_t c2 = y0 - ((5 * y1) >> 1) + 2 * y2 - (y3 >> 1);
    int32_t c3 = ((y3 - y0) >> 1) + ((3 * (y1 - y2)) >> 1);
    int32_t r = (int32_t)((((int64_t)c3 * f >> 15) + c2) * f >> 15) + c1;
    return y1 + (int32_t)(((int64_t)r * f) >> 15);
}

static inline int32_t fl_grn_softclip_adaa1_q15(int32_t x, fl_grn_adaa1_t *st)
{
#if !defined(__PI32V2__)
    double xd = (double)x * (1.0 / 32768.0);
    double x1d = (double)st->x1 * (1.0 / 32768.0);
    double ax = xd < 0.0 ? -xd : xd;
    double ax1 = x1d < 0.0 ? -x1d : x1d;
    double Fx = (ax < 1.5) ? (xd * xd * (0.5 - (1.0 / 27.0) * xd * xd)) : (ax - 0.5625);
    double F1 = (ax1 < 1.5) ? (x1d * x1d * (0.5 - (1.0 / 27.0) * x1d * x1d)) : (ax1 - 0.5625);
    double dx = xd - x1d;
    double yd;
    if ((dx < 0.0 ? -dx : dx) < 1e-3) {
        double m = 0.5 * (xd + x1d);
        double am = m < 0.0 ? -m : m;
        yd = (am >= 1.5) ? (m < 0.0 ? -1.0 : 1.0) : (m * (1.0 - (4.0 / 27.0) * m * m));
    } else {
        yd = (Fx - F1) / dx;
    }
    st->x1 = x;
    st->F1 = (int64_t)(Fx * 32768.0 * 32768.0);
    return fl_grn_clampi((int32_t)(yd >= 0.0 ? (yd * 32768.0 + 0.5) : (yd * 32768.0 - 0.5)), -32767, 32767);
#else
    int32_t ax = x < 0 ? -x : x;
    int64_t Fx;
    int32_t dx = x - st->x1;
    int32_t y;
    if (ax < 49152) {
        int64_t x2 = (int64_t)x * x;
        int64_t x2_15 = x2 >> 15;
        Fx = (x2 >> 1) - (x2_15 * x2_15) / 27;
    } else {
        Fx = ((int64_t)(ax - 18432)) << 15;
    }
    if (dx > -64 && dx < 64) {
        int32_t m = (x + st->x1) >> 1;
        int32_t am = m < 0 ? -m : m;
        if (am >= 49152) {
            y = m < 0 ? -32767 : 32767;
        } else {
            int64_t m2_15 = ((int64_t)m * m) >> 15;
            int32_t m3 = (int32_t)((m2_15 * m) >> 15);
            y = m - ((m3 * 4) / 27);
        }
    } else {
        y = (int32_t)((Fx - st->F1) / dx);
    }
    st->x1 = x;
    st->F1 = Fx;
    return fl_grn_clampi(y, -32767, 32767);
#endif
}

static inline int32_t fl_grn_sinc8_dot_q15(const int16_t *t, uint32_t frac_q15)
{
    uint32_t p = (frac_q15 >> 9) & 63u;
    int32_t sub = (int32_t)(frac_q15 & 511u);
    const int16_t *c0 = FL_GRN_SINC8_TAB[p];
    static const int16_t LAST[8] = {0, 0, 0, 0, 16384, 0, 0, 0};
    const int16_t *c1 = (p < 63u) ? FL_GRN_SINC8_TAB[p + 1u] : LAST;
    int32_t acc = 0;
    uint32_t k;
    for (k = 0u; k < 8u; k++) {
        int32_t w = (int32_t)c0[k] + ((((int32_t)c1[k] - (int32_t)c0[k]) * sub) >> 9);
        acc += (int32_t)t[k] * w;
    }
    return fl_grn_clampi((acc + 8192) >> 14, -32767, 32767);
}

static inline int32_t fl_grn_sinc8_q15(const int16_t *pcm, uint32_t len, uint32_t idx, uint32_t frac_q15)
{
    int16_t tmp[8];
    uint32_t k;
    if (!pcm || !len)
        return 0;
    if (idx >= len)
        idx = len - 1u;
    if (idx >= 3u && idx + 4u < len)
        return fl_grn_sinc8_dot_q15(pcm + idx - 3u, frac_q15);
    for (k = 0u; k < 8u; k++) {
        int32_t s = (int32_t)idx + (int32_t)k - 3;
        if (s < 0) s = 0;
        else if ((uint32_t)s >= len) s = (int32_t)(len - 1u);
        tmp[k] = pcm[s];
    }
    return fl_grn_sinc8_dot_q15(tmp, frac_q15);
}

static inline int32_t fl_grn_sinc8_loop_q15(
    const int16_t *pcm, uint32_t loop_start, uint32_t loop_end,
    uint32_t idx, uint32_t frac_q15)
{
    int16_t tmp[8];
    uint32_t k, span;
    if (!pcm || loop_end <= loop_start)
        return 0;
    span = loop_end - loop_start;
    if (idx >= loop_start + 3u && idx + 4u < loop_end)
        return fl_grn_sinc8_dot_q15(pcm + idx - 3u, frac_q15);
    for (k = 0u; k < 8u; k++) {
        int32_t rel = (int32_t)idx - (int32_t)loop_start + (int32_t)k - 3;
        while (rel < 0) rel += (int32_t)span;
        while ((uint32_t)rel >= span) rel -= (int32_t)span;
        tmp[k] = pcm[loop_start + (uint32_t)rel];
    }
    return fl_grn_sinc8_dot_q15(tmp, frac_q15);
}

static inline uint32_t fl_grn_rand_step(uint32_t *rng_st, uint32_t seed_mix)
{
    uint32_t st = *rng_st;
    if (!st)
        st = 0x5A3C91D7u ^ seed_mix;
    st = st * 1664525u + 1013904223u;
    *rng_st = st;
    return st;
}

static inline int32_t fl_grn_hann_q15(uint32_t ph_q12, uint32_t t_step_q16)
{
    uint32_t pos = (ph_q12 >> 12) * t_step_q16;
    uint32_t t = pos >> 16;
    if (t >= 256u) return 0;
    int32_t fr = (int32_t)(pos & 0xFFFFu);
    int32_t a = FL_GRN_HANN_Q15[t], b = FL_GRN_HANN_Q15[t + 1u];
    return a + (int32_t)(((int64_t)(b - a) * fr) >> 16);
}

static inline int32_t fl_grn_read_pcm_loop_bounds(
    const int16_t *pcm, uint32_t lo, uint32_t hi,
    uint32_t pos_q12, int use_sinc8)
{
    uint32_t span = (hi > lo) ? (hi - lo) : 1u;
    uint32_t i1 = pos_q12 >> 12;
    if (i1 < lo || i1 >= hi)
        i1 = lo + ((i1 >= lo ? (i1 - lo) : 0u) % span);
    uint32_t f_q15 = (pos_q12 & 4095u) << 3;
#if !defined(__PI32V2__)
    if (use_sinc8)
        return fl_grn_sinc8_loop_q15(pcm, lo, hi, i1, f_q15);
#else
    (void)use_sinc8;
#endif
    uint32_t i0 = (i1 > lo) ? (i1 - 1u) : (hi - 1u);
    uint32_t i2 = (i1 + 1u < hi) ? (i1 + 1u) : lo;
    uint32_t i3 = (i2 + 1u < hi) ? (i2 + 1u) : lo;
    return fl_grn_hermite4_q15((int32_t)f_q15, pcm[i0], pcm[i1], pcm[i2], pcm[i3]);
}

static inline int32_t fl_grn_read_pcm_clamp(
    const int16_t *pcm, uint32_t len, uint32_t pos_q12, int use_sinc8)
{
    uint32_t i1 = pos_q12 >> 12;
    if (i1 >= len) i1 = len - 1u;
    uint32_t f_q15 = (pos_q12 & 4095u) << 3;
#if !defined(__PI32V2__)
    if (use_sinc8)
        return fl_grn_sinc8_q15(pcm, len, i1, f_q15);
#else
    (void)use_sinc8;
#endif
    uint32_t i0 = i1 > 0u ? (i1 - 1u) : 0u;
    uint32_t i2 = (i1 + 1u < len) ? (i1 + 1u) : (len - 1u);
    uint32_t i3 = (i2 + 1u < len) ? (i2 + 1u) : (len - 1u);
    return fl_grn_hermite4_q15((int32_t)f_q15, pcm[i0], pcm[i1], pcm[i2], pcm[i3]);
}

/* Pure grain scheduler with oldest-grain fade-steal and safe live-buffer age bounds. */
static inline int fl_grn_spawn_grain(
    fl_grn_grain_t gr[FL_GRN_POLY_GR],
    uint32_t *rng_st,
    uint32_t seed_mix,
    uint32_t gr_lo, uint32_t gr_hi, uint32_t len,
    uint32_t center_s, uint32_t glen_s, int32_t step_q12,
    uint32_t mode, int32_t dens,
    uint32_t use_live, uint32_t live_w, uint32_t live_len)
{
    uint32_t k, live_cnt = 0u, max_ph = 0u;
    int32_t free_slot = -1, oldest_live = -1;

    for (k = 0u; k < FL_GRN_POLY_GR; k++) {
        if (!gr[k].active) {
            if (free_slot < 0) free_slot = (int32_t)k;
        } else if (gr[k].fade_rem == 0u) {
            live_cnt++;
            if (gr[k].ph_q12 >= max_ph) {
                max_ph = gr[k].ph_q12;
                oldest_live = (int32_t)k;
            }
        }
    }
    if (live_cnt >= FL_GRN_LIVE_GR && oldest_live >= 0)
        gr[oldest_live].fade_rem = 32u;
    if (free_slot < 0) {
        if (oldest_live >= 0)
            gr[oldest_live].fade_rem = 32u;
        return 0;
    }

    fl_grn_grain_t *g = &gr[free_slot];
    uint32_t r = fl_grn_rand_step(rng_st, seed_mix);
    int32_t jitter = 0;
    uint32_t gspan = (gr_hi > gr_lo) ? (gr_hi - gr_lo) : len;
    if (!gspan) gspan = 1u;
    if (mode == FL_GRN_MODE_CLOUD || mode == FL_GRN_MODE_SPLAT) {
        uint32_t span_len = use_live ? (live_len - 256u) : gspan;
        int32_t span = (int32_t)((span_len * (uint32_t)(16 + dens * 2)) >> 9);
        if (span > 0) jitter = ((int32_t)(r % (uint32_t)(span * 2 + 1)) - span);
    }

    int32_t ratio = step_q12;
    int16_t rev = 0;
    if (mode == FL_GRN_MODE_CLOUD && dens > 10) {
        int32_t dt = (int32_t)((r >> 12) & 63u) - 32;
        ratio = (int32_t)(((int64_t)ratio * (4096 + (dt * dens >> 6))) >> 12);
    } else if (mode == FL_GRN_MODE_SPLAT) {
        if (((r >> 8) & 127u) < (uint32_t)(dens >> 1)) rev = 1;
        if (((r >> 16) & 127u) < (uint32_t)(dens >> 2))
            ratio = ((r >> 23) & 1u) ? (ratio << 1) : (ratio >> 1);
    }
    if (ratio < 256) ratio = 256;
    if (ratio > 16384) ratio = 16384;

    uint32_t glen = glen_s < 128u ? 128u : glen_s;
    int32_t st;
    if (use_live) {
        uint32_t live_mask = live_len - 1u;
        int32_t frozen = (mode == FL_GRN_MODE_FREEZE || (mode == FL_GRN_MODE_LIVEIN && dens >= 96)) ? 1 : 0;
        int32_t wp_rate = frozen ? 0 : 4096;
        int32_t d_age = rev ? (ratio + wp_rate) : (ratio - wp_rate);
        uint32_t abs_d = (uint32_t)(d_age < 0 ? -d_age : d_age);
        uint32_t safe_span = live_len - 160u;
        if (abs_d > 0u && (((uint64_t)glen * (uint64_t)abs_d) >> 12) > safe_span) {
            glen = (uint32_t)(((uint64_t)safe_span << 12) / (uint64_t)abs_d);
            if (glen < 64u) glen = 64u;
        }
        uint32_t min_age = 64u;
        uint32_t max_age = live_len - 64u;
        if (!rev) {
            if (ratio > wp_rate) {
                uint32_t adv_age = (uint32_t)((((uint64_t)glen * (uint64_t)(ratio - wp_rate)) + 4095u) >> 12);
                min_age += adv_age;
            } else {
                uint32_t rec_age = (uint32_t)((((uint64_t)glen * (uint64_t)(wp_rate - ratio)) + 4095u) >> 12);
                max_age = (max_age > rec_age + 64u) ? (max_age - rec_age) : 64u;
            }
        } else {
            uint32_t rec_age = (uint32_t)((((uint64_t)glen * (uint64_t)(ratio + wp_rate)) + 4095u) >> 12);
            max_age = (max_age > rec_age + 64u) ? (max_age - rec_age) : 64u;
        }
        if (min_age > max_age) min_age = max_age = (min_age + max_age) >> 1;
        uint32_t cand = (uint32_t)((int32_t)center_s + jitter) & live_mask;
        uint32_t age = (live_w - cand) & live_mask;
        if (age < min_age) age = min_age;
        if (age > max_age) age = max_age;
        st = (int32_t)((live_w + live_len - age) & live_mask);
    } else {
        int32_t rel = ((int32_t)center_s - (int32_t)gr_lo) + jitter;
        while (rel < 0) rel += (int32_t)gspan;
        rel %= (int32_t)gspan;
        st = (int32_t)gr_lo + rel;
    }

    int32_t spread = (mode == FL_GRN_MODE_CLOUD || mode == FL_GRN_MODE_SPLAT || mode == FL_GRN_MODE_FREEZE)
                   ? ((dens >> 2) + 8) : 12;
    g->pos_q12    = (uint32_t)st << 12;
    g->ph_q12     = 0u;
    g->len_q12    = glen << 12;
    g->t_step_q16 = (256u << 16) / glen;
    g->step_q12   = ratio;
    g->rev        = rev;
    g->active     = 1u;
    g->pan        = (int8_t)((free_slot & 1 ? 1 : -1) * spread);
    g->fade_rem   = 0u;
    return 1;
}

static inline int32_t fl_grn_post_sample_val(
    int32_t dry, int32_t fb_q15, const fl_grn_tsvf_t *fc,
    const fl_grn_block_env_t *env, uint32_t i,
    int32_t *ic1, int32_t *ic2, int32_t *fbs,
    fl_grn_adaa1_t *adaa, int32_t *pk)
{
    if (fb_q15) {
        dry = fl_grn_clampi(dry + fl_grn_mulq15(*fbs, fb_q15), -32767, 32767);
        *fbs = fl_grn_softclip_adaa1_q15(dry, adaa);
    }
    int32_t smp = fl_grn_voice_amp(dry, env, i);
    int32_t v3 = smp - *ic2;
    int32_t v1 = (int32_t)(((int64_t)fc->a1 * *ic1 + (int64_t)fc->a2 * v3) >> 14);
    int32_t v2 = *ic2 + (int32_t)(((int64_t)fc->a2 * *ic1 + (int64_t)fc->a3 * v3) >> 14);
    *ic1 = fl_grn_clampi(v1 + v1 - *ic1, -131072, 131072);
    *ic2 = fl_grn_clampi(v2 + v2 - *ic2, -131072, 131072);
    int32_t y = fl_grn_clampi(v2, -65535, 65535);
    int32_t ay = y < 0 ? -y : y;
    if (ay > *pk) *pk = ay;
    return y;
}

/* Pure SAMPLE mode renderer (oneshot, programmable loop w/ crossfade, optional stereo ZDF SVF). */
static inline void fl_grn_render_sample_mode(
    const int16_t *pcm, const int16_t *pcm_r, uint32_t len, uint32_t is_stereo,
    uint32_t is_oneshot, int32_t *oneshot_done,
    uint32_t any_smpl_loop, uint32_t sl_s, uint32_t sl_e,
    uint32_t xf, uint32_t xf_pre, uint32_t xf_inv_q16,
    uint32_t center_s, uint32_t size_s, int32_t step_q12, int use_sinc8,
    uint32_t *pos_io,
    const fl_grn_block_env_t *env,
    fl_grn_post_state_t *ps,
    int32_t *out, int32_t *vside, uint32_t n)
{
    uint32_t pos = *pos_io;
    uint32_t len_q12 = len << 12;
    uint32_t sl_len = sl_e - sl_s;
    uint32_t l_len = size_s < 64u ? (len < 64u ? len : 64u) : size_s;
    if (l_len > len) l_len = len;
    uint32_t l_start = center_s;
    if (l_start + l_len > len) l_start = len - l_len;
    uint32_t l_start_q12 = l_start << 12;
    uint32_t l_end_q12 = (l_start + l_len) << 12;
    uint32_t l_len_q12 = l_len << 12;
    uint32_t l_xf = l_len >> 2;
    if (l_xf > 128u) l_xf = 128u;
    if (l_xf < 64u && l_len >= 256u) l_xf = 64u;
    uint32_t l_xf_inv_q16 = l_xf > 0u ? ((256u << 16) / (l_xf << 12)) : 0u;
    uint32_t sl_s_q12 = sl_s << 12, sl_e_q12 = sl_e << 12, sl_len_q12 = sl_len << 12;
    int32_t inv_n_s = n > 0u ? (int32_t)n : 1;
    uint32_t i;

    for (i = 0u; i < n; i++) {
        fl_grn_tsvf_t fc_cur;
        int32_t step_i = (int32_t)(i + 1u);
        fc_cur.a1 = env->fc_0.a1 + ((env->fc_tgt.a1 - env->fc_0.a1) * step_i) / inv_n_s;
        fc_cur.a2 = env->fc_0.a2 + ((env->fc_tgt.a2 - env->fc_0.a2) * step_i) / inv_n_s;
        fc_cur.a3 = env->fc_0.a3 + ((env->fc_tgt.a3 - env->fc_0.a3) * step_i) / inv_n_s;
        int32_t fb_cur = env->fb_0 + ((env->fb_tgt - env->fb_0) * step_i) / inv_n_s;
        int32_t dry = 0, dry_r = 0;

        if (is_oneshot) {
            if (!(*oneshot_done) && pos < len_q12) {
                dry = fl_grn_read_pcm_clamp(pcm, len, pos, use_sinc8);
                if (is_stereo)
                    dry_r = fl_grn_read_pcm_clamp(pcm_r, len, pos, use_sinc8);
                if (len >= 64u && (pos >> 12) >= len - 32u) {
                    uint32_t rem_q12 = len_q12 - pos;
                    int32_t tp = (int32_t)(rem_q12 >> 9);
                    if (tp > 256) tp = 256;
                    dry = (dry * tp) >> 8;
                    if (is_stereo) dry_r = (dry_r * tp) >> 8;
                }
                pos += (uint32_t)step_q12;
                if (pos >= len_q12) {
                    pos = len_q12;
                    *oneshot_done = 1;
                }
            }
        } else if (any_smpl_loop) {
            if (pos < sl_s_q12 || pos >= sl_e_q12) {
                uint32_t off_q12 = pos >= sl_s_q12 ? (pos - sl_s_q12) : 0u;
                pos = sl_s_q12 + (off_q12 % sl_len_q12);
            }
            uint32_t rel = pos >> 12;
            dry = fl_grn_read_pcm_clamp(pcm, len, pos, use_sinc8);
            if (is_stereo)
                dry_r = fl_grn_read_pcm_clamp(pcm_r, len, pos, use_sinc8);
            if (xf > 0u && rel >= sl_e - xf) {
                uint32_t xf_start_q12 = (sl_e - xf) << 12;
                uint32_t alt_pq = xf_pre ? (pos - sl_len_q12) : (sl_s_q12 + (pos - xf_start_q12));
                int32_t dry2 = fl_grn_read_pcm_clamp(pcm, len, alt_pq, use_sinc8);
                int32_t a = (int32_t)(((pos - xf_start_q12) * xf_inv_q16) >> 16);
                if (a < 0) a = 0; else if (a > 256) a = 256;
                dry = dry + (((dry2 - dry) * a) >> 8);
                if (is_stereo) {
                    int32_t dry2_r = fl_grn_read_pcm_clamp(pcm_r, len, alt_pq, use_sinc8);
                    dry_r = dry_r + (((dry2_r - dry_r) * a) >> 8);
                }
            }
            pos += (uint32_t)step_q12;
            if (pos >= sl_e_q12) {
                uint32_t wrap_base = (xf > 0u && !xf_pre) ? (sl_s + xf) : sl_s;
                uint32_t wrap_len_q12 = (sl_e > wrap_base) ? ((sl_e - wrap_base) << 12) : sl_len_q12;
                pos = (wrap_base << 12) + ((pos - sl_e_q12) % wrap_len_q12);
            }
        } else {
            if (pos < l_start_q12 || pos >= l_end_q12) {
                uint32_t off_q12 = pos >= l_start_q12 ? (pos - l_start_q12) : 0u;
                pos = l_start_q12 + (off_q12 % l_len_q12);
            }
            dry = fl_grn_read_pcm_clamp(pcm, len, pos, use_sinc8);
            if (is_stereo)
                dry_r = fl_grn_read_pcm_clamp(pcm_r, len, pos, use_sinc8);
            if (l_xf > 0u && (pos >> 12) >= l_start + l_len - l_xf) {
                uint32_t xf_start_q12 = (l_start + l_len - l_xf) << 12;
                uint32_t alt_pq = l_start_q12 + (pos - xf_start_q12);
                int32_t dry2 = fl_grn_read_pcm_clamp(pcm, len, alt_pq, use_sinc8);
                int32_t a = (int32_t)(((pos - xf_start_q12) * l_xf_inv_q16) >> 16);
                if (a < 0) a = 0; else if (a > 256) a = 256;
                dry = dry + (((dry2 - dry) * a) >> 8);
                if (is_stereo) {
                    int32_t dry2_r = fl_grn_read_pcm_clamp(pcm_r, len, alt_pq, use_sinc8);
                    dry_r = dry_r + (((dry2_r - dry_r) * a) >> 8);
                }
            }
            pos += (uint32_t)step_q12;
            if (pos >= l_end_q12) {
                uint32_t wrap_base = (l_len > l_xf) ? (l_start + l_xf) : l_start;
                uint32_t wrap_len_q12 = (l_start + l_len > wrap_base) ? ((l_start + l_len - wrap_base) << 12) : l_len_q12;
                pos = (wrap_base << 12) + ((pos - l_end_q12) % wrap_len_q12);
            }
        }

        int32_t y_l = fl_grn_post_sample_val(dry, fb_cur, &fc_cur, env, i, ps->ic1, ps->ic2, ps->fbs, ps->adaa, ps->pk);
        if (is_stereo) {
            int32_t y_r = fl_grn_post_sample_val(dry_r, fb_cur, &fc_cur, env, i, ps->ic1_r, ps->ic2_r, ps->fbs_r, ps->adaa_r, ps->pk);
            if (*ps->xf_rem > 0u) {
                int32_t a = (int32_t)(*ps->xf_rem);
                y_l = ((ps->xf_base_l * a) + (y_l * (32 - a))) >> 5;
                y_r = ((ps->xf_base_r * a) + (y_r * (32 - a))) >> 5;
                (*ps->xf_rem)--;
            }
            *ps->last_l = y_l;
            *ps->last_r = y_r;
            out[i] += (y_l + y_r) >> 1;
            if (vside)
                vside[i] = fl_grn_clampi((y_r - y_l) >> 1, -28000, 28000);
        } else {
            if (*ps->xf_rem > 0u) {
                int32_t a = (int32_t)(*ps->xf_rem);
                y_l = ((ps->xf_base_l * a) + (y_l * (32 - a))) >> 5;
                (*ps->xf_rem)--;
            }
            *ps->last_l = y_l;
            *ps->last_r = y_l;
            out[i] += y_l;
        }
    }
    *pos_io = pos;
}

/* Pure polyphonic granular / WSOLA overlap-add stretch / live-buffer renderer. */
static inline void fl_grn_render_grain_mode(
    const int16_t *pcm, const int16_t *pcm_r, uint32_t len, uint32_t is_stereo,
    uint32_t mode, uint32_t gr_lo, uint32_t gr_hi,
    uint32_t center_s, uint32_t size_s, uint32_t interval_s,
    int32_t dens, int32_t step_q12, int use_sinc8,
    uint32_t use_live, uint32_t live_w, uint32_t live_len,
    fl_grn_grain_t gr[FL_GRN_POLY_GR],
    uint32_t *rng_st, uint32_t seed_mix,
    uint32_t *spawn_cd_io, uint32_t *scan_q12_io, int32_t *hit_cnt_io,
    const fl_grn_block_env_t *env,
    fl_grn_post_state_t *ps,
    int32_t *out, int32_t *vside, uint32_t n)
{
    uint32_t len_q12 = len << 12;
    uint32_t gr_lo_q12 = gr_lo << 12;
    uint32_t gr_hi_q12 = gr_hi << 12;
    uint32_t gr_span = gr_hi - gr_lo;
    uint32_t gr_span_q12 = gr_hi_q12 - gr_lo_q12;
    uint32_t g_xf = (!use_live && gr_span >= 128u) ? (gr_span >> 3) : 0u;
    if (g_xf > 64u) g_xf = 64u;
    uint32_t g_xf_inv_q16 = g_xf > 0u ? ((256u << 16) / (g_xf << 12)) : 0u;
    uint32_t spawn_cd = *spawn_cd_io;
    uint32_t scan_q12 = *scan_q12_io;
    uint32_t adv = (uint32_t)(dens * 64);
    uint32_t live_mask = live_len ? (live_len - 1u) : 0u;
    int32_t inv_n_s = n > 0u ? (int32_t)n : 1;
    uint32_t i, k;

    for (i = 0u; i < n; i++) {
        fl_grn_tsvf_t fc_cur;
        int32_t step_i = (int32_t)(i + 1u);
        fc_cur.a1 = env->fc_0.a1 + ((env->fc_tgt.a1 - env->fc_0.a1) * step_i) / inv_n_s;
        fc_cur.a2 = env->fc_0.a2 + ((env->fc_tgt.a2 - env->fc_0.a2) * step_i) / inv_n_s;
        fc_cur.a3 = env->fc_0.a3 + ((env->fc_tgt.a3 - env->fc_0.a3) * step_i) / inv_n_s;
        int32_t fb_cur = env->fb_0 + ((env->fb_tgt - env->fb_0) * step_i) / inv_n_s;
        int32_t acc = 0, acc_r = 0, acc_pan = 0;

        if (mode == FL_GRN_MODE_STRETCH) {
            scan_q12 += adv;
            if (scan_q12 >= gr_hi_q12)
                scan_q12 = gr_lo_q12 + ((scan_q12 - gr_lo_q12) % gr_span_q12);
            else if (scan_q12 < gr_lo_q12)
                scan_q12 = gr_lo_q12;
            center_s = scan_q12 >> 12;
        }
        if (spawn_cd == 0u) {
            if (mode != FL_GRN_MODE_HIT || *hit_cnt_io < 1 + (dens >> 4)) {
                if (fl_grn_spawn_grain(gr, rng_st, seed_mix, gr_lo, gr_hi, len,
                                       center_s, size_s, step_q12, mode, dens,
                                       use_live, live_w, live_len)) {
                    (*hit_cnt_io)++;
                    spawn_cd = interval_s;
                } else {
                    spawn_cd = 1u;
                }
            } else {
                spawn_cd = interval_s;
            }
        } else {
            spawn_cd--;
        }

        for (k = 0u; k < FL_GRN_POLY_GR; k++) {
            fl_grn_grain_t *g = &gr[k];
            if (!g->active) continue;
            int32_t w = fl_grn_hann_q15(g->ph_q12, g->t_step_q16);
            if (g->fade_rem > 0u) {
                w = (w * (int32_t)g->fade_rem) >> 5;
                g->fade_rem--;
                if (g->fade_rem == 0u) {
                    g->active = 0u;
                    continue;
                }
            }
            uint32_t gp = g->pos_q12;
            if (use_live) {
                gp &= (len_q12 - 1u);
                uint32_t age = (live_w - (gp >> 12)) & live_mask;
                if (age < 32u || age > live_len - 32u) {
                    uint32_t safe_age = (age < 32u) ? 32u : (live_len - 32u);
                    gp = (((live_w + live_len - safe_age) & live_mask) << 12) | (gp & 4095u);
                    if (!g->fade_rem) g->fade_rem = 24u;
                }
            } else {
                if (gp < gr_lo_q12) {
                    uint32_t under = (gr_lo_q12 - gp) % gr_span_q12;
                    gp = under ? (gr_hi_q12 - under) : gr_lo_q12;
                } else if (gp >= gr_hi_q12) {
                    gp = gr_lo_q12 + ((gp - gr_lo_q12) % gr_span_q12);
                }
            }
#if !defined(__PI32V2__)
            int g_sinc8 = use_sinc8 || (g->step_q12 > 6144);
#else
            int g_sinc8 = 0;
            (void)use_sinc8;
#endif
            int32_t sp, spr = 0;
            if (use_live) {
                sp = fl_grn_read_pcm_loop_bounds(pcm, 0u, len, gp, g_sinc8);
                if (is_stereo)
                    spr = fl_grn_read_pcm_loop_bounds(pcm_r, 0u, len, gp, g_sinc8);
            } else {
                sp = fl_grn_read_pcm_clamp(pcm, len, gp, g_sinc8);
                if (is_stereo)
                    spr = fl_grn_read_pcm_clamp(pcm_r, len, gp, g_sinc8);
                if (g_xf > 0u && (gp >> 12) >= gr_hi - g_xf) {
                    uint32_t xf_start_q12 = (gr_hi - g_xf) << 12;
                    uint32_t alt_pq = gr_lo_q12 + (gp - xf_start_q12);
                    int32_t sp2 = fl_grn_read_pcm_clamp(pcm, len, alt_pq, g_sinc8);
                    int32_t a = (int32_t)(((gp - xf_start_q12) * g_xf_inv_q16) >> 16);
                    if (a < 0) a = 0; else if (a > 256) a = 256;
                    sp = sp + (((sp2 - sp) * a) >> 8);
                    if (is_stereo) {
                        int32_t spr2 = fl_grn_read_pcm_clamp(pcm_r, len, alt_pq, g_sinc8);
                        spr = spr + (((spr2 - spr) * a) >> 8);
                    }
                }
            }
            int32_t gw = (sp * w) >> 15;
            acc += gw;
            if (is_stereo) {
                int32_t gwr = (spr * w) >> 15;
                acc_r += gwr;
                acc_pan += (((gw + gwr) >> 1) * (int32_t)g->pan) >> 6;
            } else {
                acc_pan += (gw * (int32_t)g->pan) >> 6;
            }
            if (g->rev) {
                uint32_t stp = (uint32_t)g->step_q12;
                if (use_live) {
                    gp = (gp + len_q12 - (stp & (len_q12 - 1u))) & (len_q12 - 1u);
                } else if (gp >= gr_lo_q12 + stp) {
                    gp -= stp;
                } else {
                    uint32_t under = (gr_lo_q12 + stp) - gp;
                    uint32_t wrap_hi = (gr_span > g_xf && g_xf > 0u) ? (gr_hi_q12 - (g_xf << 12)) : gr_hi_q12;
                    uint32_t wrap_sp = (wrap_hi > gr_lo_q12) ? (wrap_hi - gr_lo_q12) : gr_span_q12;
                    gp = wrap_hi - (under % wrap_sp);
                    if (gp >= gr_hi_q12) gp = gr_lo_q12;
                }
            } else {
                gp += (uint32_t)g->step_q12;
                if (use_live) {
                    gp &= (len_q12 - 1u);
                } else if (gp >= gr_hi_q12) {
                    uint32_t wrap_lo = (gr_span > g_xf && g_xf > 0u) ? (gr_lo_q12 + (g_xf << 12)) : gr_lo_q12;
                    uint32_t wrap_sp = (gr_hi_q12 > wrap_lo) ? (gr_hi_q12 - wrap_lo) : gr_span_q12;
                    gp = wrap_lo + ((gp - gr_hi_q12) % wrap_sp);
                }
            }
            g->pos_q12 = gp;
            g->ph_q12 += 4096u;
            if (g->ph_q12 >= g->len_q12) g->active = 0u;
        }

        int32_t y_l = fl_grn_post_sample_val(acc, fb_cur, &fc_cur, env, i, ps->ic1, ps->ic2, ps->fbs, ps->adaa, ps->pk);
        if (is_stereo) {
            int32_t y_r = fl_grn_post_sample_val(acc_r, fb_cur, &fc_cur, env, i, ps->ic1_r, ps->ic2_r, ps->fbs_r, ps->adaa_r, ps->pk);
            if (*ps->xf_rem > 0u) {
                int32_t a = (int32_t)(*ps->xf_rem);
                y_l = ((ps->xf_base_l * a) + (y_l * (32 - a))) >> 5;
                y_r = ((ps->xf_base_r * a) + (y_r * (32 - a))) >> 5;
                (*ps->xf_rem)--;
            }
            *ps->last_l = y_l;
            *ps->last_r = y_r;
            out[i] += (y_l + y_r) >> 1;
            if (vside)
                vside[i] = fl_grn_clampi(((y_r - y_l) >> 1) + (fl_grn_voice_amp(acc_pan, env, i) >> 1), -28000, 28000);
        } else {
            if (*ps->xf_rem > 0u) {
                int32_t a = (int32_t)(*ps->xf_rem);
                y_l = ((ps->xf_base_l * a) + (y_l * (32 - a))) >> 5;
                (*ps->xf_rem)--;
            }
            *ps->last_l = y_l;
            *ps->last_r = y_l;
            out[i] += y_l;
            if (vside)
                vside[i] = fl_grn_clampi(fl_grn_voice_amp(acc_pan, env, i), -28000, 28000);
        }
    }
    *spawn_cd_io = spawn_cd;
    *scan_q12_io = scan_q12;
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_GRNSM_KERNEL_H */
