/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Tracked Unleashed fixed-point PolyBLAMP, 4-point Cubic Hermite, and
 * 1st-order ADAA softclipping helpers (keeps upstream firmware/engines submodule clean).
 */
#ifndef UNLEASHED_UL_DSP_COMPAT_H
#define UNLEASHED_UL_DSP_COMPAT_H

#include <stdint.h>

/* C1 PolyBLAMP residual (Q15 * 1/6) for a unit slope corner at distance dist < d*32768 */
static inline int32_t ul_blamp_res(uint32_t dist, uint32_t d)
{
    int32_t c = 32768 - (int32_t)(dist / d);
    if (c <= 0)
        return 0;
    c = (((c * c) >> 15) * c) >> 15;
    return (c * 5461) >> 15;
}

static inline int32_t ul_osc_tri_blamp(uint32_t ph, uint32_t inc)
{
    int32_t s = (int32_t)(ph >> 15); /* 0..131071 */
    int32_t y = s < 65536 ? s - 32768 : 98303 - s;
    uint32_t d = inc >> 15;
    if (d && inc < 0x80000000u) {
        int32_t D = (int32_t)(inc >> 14);
        uint32_t ph2 = ph ^ 0x80000000u;
        if (ph < inc)
            y += (D * ul_blamp_res(ph, d)) >> 15;
        else if (0u - ph < inc)
            y += (D * ul_blamp_res(0u - ph, d)) >> 15;
        if (ph2 < inc)
            y -= (D * ul_blamp_res(ph2, d)) >> 15;
        else if (0u - ph2 < inc)
            y -= (D * ul_blamp_res(0u - ph2, d)) >> 15;
    }
    return y;
}

/* 4-point Catmull-Rom Cubic Hermite interpolation (f in Q15: 0..32768) */
static inline int32_t hermite4_q15(int32_t f, int32_t y0, int32_t y1, int32_t y2, int32_t y3)
{
    int32_t c1 = (y2 - y0) >> 1;
    int32_t c2 = y0 - ((5 * y1) >> 1) + 2 * y2 - (y3 >> 1);
    int32_t c3 = ((y3 - y0) >> 1) + ((3 * (y1 - y2)) >> 1);
    int32_t r = (int32_t)((((int64_t)c3 * f >> 15) + c2) * f >> 15) + c1;
    return y1 + (int32_t)(((int64_t)r * f) >> 15);
}

/* Fixed-point 1st-order ADAA softclipper (C1 cubic knee on |x|<1.5, unit small-signal gain) */
typedef struct {
    int32_t x1;
    int64_t F1;
} adaa1_q15_t;

static inline int32_t softclip_adaa1(int32_t x, adaa1_q15_t *st)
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
    return clamp((int32_t)(yd >= 0.0 ? (yd * 32768.0 + 0.5) : (yd * 32768.0 - 0.5)), -32767, 32767);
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
    return clamp(y, -32767, 32767);
#endif
}

/* 8-tap Kaiser (beta=5.0) windowed-sinc resampler kernel: 64 phases x 8 taps in Q14 (row sums == 16384) */
static const int16_t UL_SINC8_TAB[64][8] = {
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

static inline int32_t ul_sinc8_dot(const int16_t *t, uint32_t frac_q15)
{
    uint32_t p = (frac_q15 >> 9) & 63u;
    int32_t sub = (int32_t)(frac_q15 & 511u);
    const int16_t *c0 = UL_SINC8_TAB[p];
    static const int16_t LAST[8] = {0, 0, 0, 0, 16384, 0, 0, 0};
    const int16_t *c1 = (p < 63u) ? UL_SINC8_TAB[p + 1u] : LAST;
    int32_t acc = 0;
    uint32_t k;
    for (k = 0u; k < 8u; k++) {
        int32_t w = (int32_t)c0[k] + ((((int32_t)c1[k] - (int32_t)c0[k]) * sub) >> 9);
        acc += (int32_t)t[k] * w;
    }
    return clamp((acc + 8192) >> 14, -32767, 32767);
}

/* 8-tap Kaiser windowed-sinc resampler with edge-clamped bounds */
static inline int32_t ul_sinc8_q15(const int16_t *pcm, uint32_t len, uint32_t idx, uint32_t frac_q15)
{
    int16_t tmp[8];
    uint32_t k;
    if (!pcm || !len)
        return 0;
    if (idx >= len)
        idx = len - 1u;
    if (idx >= 3u && idx + 4u < len)
        return ul_sinc8_dot(pcm + idx - 3u, frac_q15);
    for (k = 0u; k < 8u; k++) {
        int32_t s = (int32_t)idx + (int32_t)k - 3;
        if (s < 0) s = 0;
        else if ((uint32_t)s >= len) s = (int32_t)(len - 1u);
        tmp[k] = pcm[s];
    }
    return ul_sinc8_dot(tmp, frac_q15);
}

/* 8-tap Kaiser windowed-sinc resampler with seamless loop wrapping across [loop_start, loop_end) */
static inline int32_t ul_sinc8_loop_q15(const int16_t *pcm, uint32_t loop_start, uint32_t loop_end,
                                        uint32_t idx, uint32_t frac_q15)
{
    int16_t tmp[8];
    uint32_t k, span;
    if (!pcm || loop_end <= loop_start)
        return 0;
    span = loop_end - loop_start;
    if (idx >= loop_start + 3u && idx + 4u < loop_end)
        return ul_sinc8_dot(pcm + idx - 3u, frac_q15);
    for (k = 0u; k < 8u; k++) {
        int32_t rel = (int32_t)idx - (int32_t)loop_start + (int32_t)k - 3;
        while (rel < 0) rel += (int32_t)span;
        while ((uint32_t)rel >= span) rel -= (int32_t)span;
        tmp[k] = pcm[loop_start + (uint32_t)rel];
    }
    return ul_sinc8_dot(tmp, frac_q15);
}

/* Thread-safe per-voice stereo (R - L)/2 side bridge (matches fx.c sk_dpan_side: L -= dpan, R += dpan) */
#ifndef UL_VOICE_SIDE_BRIDGE
#define UL_VOICE_SIDE_BRIDGE
#if defined(__PI32V2__) || defined(__EMSCRIPTEN__) || defined(__wasm__) || defined(__STDC_NO_THREADS__)
#define UL_TLS
#elif defined(_MSC_VER)
#define UL_TLS __declspec(thread)
#else
#define UL_TLS _Thread_local
#endif

static UL_TLS int32_t ul_vside[CTL];
static UL_TLS uint8_t ul_vside_on;

static inline int32_t *ul_voice_side_ptr(void) { return ul_vside; }
static inline void ul_voice_side_commit(void) { ul_vside_on = 1u; }
#endif /* UL_VOICE_SIDE_BRIDGE */

#endif /* UNLEASHED_UL_DSP_COMPAT_H */
