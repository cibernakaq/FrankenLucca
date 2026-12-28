/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* The reverb's other tanks (registry.h FELUCCA_REV_PLATE, FELUCCA_REV_FDN8): PLATE and FDN8, beside the ROOM's
 * four lines and SPRING (FX > REVERB > TYPE picks one at run time: fx.c rev_bus, rev_type.c). Included by fx.c.
 * Both run at 22.05 kHz behind fx.c's half-band filters (rev_half_pair):
 * the same RAM holds twice the delay time, the top octave (> 11 kHz) is gone, and the in-loop damping took it
 * anyway. One ring of int16 for every line and allpass (RV_N, a power of two), one write
 * index that counts down: line k is written at p + base_k and read d samples later at p + base_k + d
 * (Mutable Instruments' FxEngine layout: one mask per access, no per-line wrap).
 *
 * PLATE (after J. Dattorro, "Effect Design Part 1", JAES 45(9), 1997, his plate after Griesinger): four input
 * allpasses (0.75, 0.75, 0.625, 0.625), then a figure-of-eight tank: each half a modulated allpass (-0.7), a
 * delay, the damping low-pass and the decay gain, an allpass (0.5), a delay, into the other half. The output:
 * seven taps per side across both halves (Dattorro's table, scaled). Lengths: Dattorro's at 29761 Hz, scaled
 * to fill RV_N at 22.05 kHz (0.49 of his plate's time), each the nearest unused prime.
 *
 * FDN8 (after J.-M. Jot's feedback delay networks and S. Costello's ReverbSc, all lines modulated), long and
 * lush: a pre-delay, four input allpasses, eight lines (62..117 ms in the pool's 32 KB ring, REV_POOL; 29..57 ms in
 * 16 KB), each read through a slowly
 * moving tap (its own LFO, ~0.6..1.2 Hz, the depth growing with SIZE) whose fraction goes through a first-order
 * allpass (flat: the modulation takes no treble), damped by its own one-pole (Jot: per length), its own decay
 * gain for its length (the same dB per second on every line), mixed by the 8 x 8 Householder matrix (I - 2/8:
 * one sum, a shift and a subtract per line, no multiply). Left: lines 0, 2, 4, 6; right: 1, 3, 5, 7. Above SIZE
 * 90 the decay time grows exponentially to ~15 s and a near-freeze at 127 (the FDN8 section below).
 *
 * SIZE: the decay time, the ROOM's for the same value (its loop gain 17000 + 104 SIZE over its 49 ms mean line:
 * RV_KT below, a cubic in SIZE within 0.4 %); each element's gain is 2^(-kt L) for its length L. DAMP: a
 * one-pole per pass whose dB per second best matches the ROOM's (100 Hz .. 9 kHz, least squares; a cubic in
 * DAMP per tank). Both are recomputed only when SIZE or DAMP changes (rv_params, per block).
 * Every product rounds toward 0 (mul_tz; FDN8's damping and gains at random above RV_RT, rv_rnd) and every
 * low-pass steps at least 1 (fx_step; FDN8's moves toward its input, its allpasses shrink a lone value): a tail
 * with no input reaches exactly 0, and the bus' idle skip (fx.c) works as for the ROOM. */
#if !defined(__PI32V2__)
#define RV_FULL_44K 1
#include "ul_wave3_bridge.h"
#include "dsp_float.h"
#else
#define RV_FULL_44K 0
#endif

#if FELUCCA_REV_FDN8             /* FDN8: twice the ring in the pool (REV_POOL); 2x again at 44.1 kHz */
#define RV_N (8192u << ((FELUCCA_REV_POOL ? 1 : 0) + RV_FULL_44K))
#else
#define RV_N (8192u << RV_FULL_44K)
#endif
#define RV_M (RV_N - 1u)
#define REV_LINE_N (FELUCCA_FX_REVERB ? (RV_N > REV_LINE_OWN ? RV_N : REV_LINE_OWN) : 1u)   /* (its samples) */
#if FXM_NEED
static int16_t *rev_line;       /* (in the arena while the reverb is used: fx/fx_arena.c) */
#else
static int16_t rev_line[REV_LINE_N] REV_SECTION;   /* (shared: the ROOM's lines and SPRING's loop too, fx.c) */
#endif
static struct {                 /* (one tank runs at a time: PLATE's and FDN8's fields side by side, fx.c's switch clears) */
    uint32_t p;                  /* the write index (counts down, masked on access) */
#if FELUCCA_REV_FDN8
    uint32_t ph[8];              /* the LFOs (FDN8: one per line; PLATE: ph[0]) */
#else
    uint32_t ph[4];              /* the LFOs */
#endif
    int32_t mod[8];              /* this block's read offsets (PLATE: modulated, Q8 samples; FDN8: whole samples, the
                                  * allpass interpolation's D) */
    int32_t lp[8];               /* the damping low-passes */
    int32_t gain[8];             /* the decay gain per line (PLATE: per half), Q15 */
#if FELUCCA_REV_PLATE
    int32_t k;                   /* PLATE's damping coefficient, Q15 */
#endif
#if FELUCCA_REV_FDN8
    int32_t ap[8];               /* FDN8: the interpolating allpasses' last outputs */
    int16_t eta[8];              /* this block's interpolating allpass coefficients, Q15 */
    uint16_t kl[8];              /* the damping low-pass' memory per line, Q15 (0: none) */
    uint32_t rq;                 /* the random rounding's generator */
    int32_t in, g1, g2, pd, dq;  /* the send, the diffusers' coefficients, the pre-delay, the depth (Q8) */
#if FXZ_REV_N > 1u
    uint32_t m;                  /* FX MEMORY: the ring's mask, the eight lines' bases, the wet level (rvf_layout) */
    uint16_t rb[8];
    int32_t out;
#endif
#endif
    int32_t size, damp;          /* the SIZE / DAMP the gains are for (-1: not yet) */
#if FELUCCA_REV_FDN8             /* (FDN8's LFOs start apart: no two lines move together) */
} rv = {.size = -1, .ph = {0x00000000u, 0x9E3779B9u, 0x3C6EF372u, 0xDAA66D2Bu, 0x78DDE6E4u, 0x1715609Du,
                           0xB54CDA56u, 0x5384540Fu}};
#else
} rv = {.size = -1};
#endif
#define RV_RD(b, d) rev_line[(rv.p + (uint32_t)(b) + (uint32_t)(d)) & RV_M]
#define RV_WR(b, v) (rev_line[(rv.p + (uint32_t)(b)) & RV_M] = (int16_t)(v))
#define RV_Q (2u * RV_N)         /* the longest a value stays in the ring, in output samples */
#if FELUCCA_REV_FDN8
#define RV_LP_BUSY() (rv.lp[0] | rv.lp[1] | rv.lp[2] | rv.lp[3] | rv.lp[4] | rv.lp[5] | rv.lp[6] | rv.lp[7] | \
                      rv.ap[0] | rv.ap[1] | rv.ap[2] | rv.ap[3] | rv.ap[4] | rv.ap[5] | rv.ap[6] | rv.ap[7])
#else
#define RV_LP_BUSY() (rv.lp[0] | rv.lp[1] | rv.lp[2] | rv.lp[3] | rv.lp[4] | rv.lp[5] | rv.lp[6] | rv.lp[7])
#endif

AINL int32_t rv_sat(int32_t x)                          /* (min, then max: two instructions, no branch) */
{
    int32_t t = x < 32767 ? x : 32767;
    return t > -32768 ? t : -32768;
}
#define RV_RT 32                 /* FDN8's random rounding down to this size, toward 0 below */
/* a * b / 2^15: rounded at random (u: uniform 0 .. 2^15 - 1) while |a| >= RV_RT, toward 0 below it */
AINL int32_t rv_rnd(int32_t a, int32_t b, int32_t u)
{
    int32_t p = a * b;                                   /* (one add of a select: no branch in the FDN8 lines) */
    return (p + ((uint32_t)(a + RV_RT - 1) < 2u * RV_RT - 1u ? (p >> 31) & 0x7FFF : u)) >> 15;
}
/* a Schroeder allpass of len samples at base, coefficient g (Q15): v = x + g b stored, out b - g v */
AINL int32_t rv_ap(int32_t x, uint32_t base, uint32_t len, int32_t g, int32_t *wr)
{
    int32_t b = RV_RD(base, len), v = rv_sat(x + mul_tz(b, g));
    RV_WR(base, v);
    *wr |= v;
    return b - mul_tz(v, g);
}
AINL int32_t rv_tap(uint32_t base, int32_t d)            /* a read d samples back, d in Q8 */
{
#if RV_FULL_44K
    uint32_t di = (uint32_t)d >> 8;
    int32_t f_q15 = (d & 255) << 7;
    return hermite4_q15(f_q15,
                        RV_RD(base, di > 0u ? di - 1u : 0u),
                        RV_RD(base, di),
                        RV_RD(base, di + 1u),
                        RV_RD(base, di + 2u));
#else
    int32_t a = RV_RD(base, (uint32_t)d >> 8), b = RV_RD(base, ((uint32_t)d >> 8) + 1u);
    return a + (((b - a) * (d & 255)) >> 8);
#endif
}
AINL int32_t rv_apm(int32_t x, uint32_t base, int32_t d, int32_t g, int32_t *wr)   /* modulated: d in Q8 */
{
    int32_t b = rv_tap(base, d), v = rv_sat(x + mul_tz(b, g));
    RV_WR(base, v);
    *wr |= v;
    return b - mul_tz(v, g);
}

/* (rv_exp2n: rev_math.c, shared with the ROOM's long tails) */
/* the ROOM's decay per 22.05 kHz sample at SIZE s, Q24 of log2 (fitted: -log2((17000 + 104 s) / 32768) / 2167.5
 * x 2) */
AINL uint32_t rv_kt(int32_t s) { return (uint32_t)(14647 - 135 * s + ((s * s * (23109 - 44 * s)) >> 16)); }
AINL int32_t rv_damp(int32_t d, int32_t c0, int32_t c1, int32_t c2, int32_t c3)   /* the fitted cubic, Q15 */
{
    int32_t k = c0 - ((c1 * d) >> 8) - ((d * d * (c2 - c3 * d)) >> 16);
    return k > 32767 ? 32767 : k < 1 ? 1 : k;
}

#if FELUCCA_REV_FDN8 || FELUCCA_REV_AIRWIN
/* The damping per line (FDN8's and AIRWIN's rv_params only: XIP, rare). The one-pole lp = o + c (lp - o) loses
 * 10 log10(1 + K c / (1 - c)^2) dB at w (K = 2 - 2 cos w); its dB scale with neither c nor the line. rv_lpc: the c
 * whose loss at 4 kHz is sc / 2^15 times c's (the line's length over the mean, the decay's slowing above the knee) */
#define RV_K4 76311u             /* K at 4 kHz of 22.05 kHz, Q16 */
static uint32_t rv_log2q16(uint32_t v)                   /* log2(v / 2^16), Q24, for v >= 2^16 */
{
    uint64_t m;
    uint32_t r = 0, i;
    int32_t e = 31;
    while (!(v & 0x80000000u))
        v <<= 1, e--;
    m = v;                                               /* the mantissa, Q31, squared bit by bit */
    for (i = 0; i < 24u; i++) {
        m = (m * m) >> 31;
        if (m >> 32)
            m >>= 1, r |= 1u << (23u - i);
    }
    return ((uint32_t)(e - 16) << 24) + r;
}
static uint32_t rv_isqrt(uint64_t x)
{
    uint64_t r = 0, b = 1ull << 62;
    while (b > x)
        b >>= 2;
    for (; b; b >>= 2)
        if (x >= r + b)
            x -= r + b, r = (r >> 1) + b;
        else
            r >>= 1;
    return (uint32_t)r;
}
static int32_t rv_lpc(int32_t c, uint32_t sc)            /* (32-bit divides only: the target has no 64-bit one) */
{
    uint32_t q, v, p, r;
    if (c <= 0)
        return 0;
    c = c > 31000 ? 31000 : c;
    r = 32768u - (uint32_t)c;
    q = ((uint32_t)c << 16) / ((r * r) >> 15);                                  /* c / (1 - c)^2, Q16 */
    v = rv_log2q16(65536u + (uint32_t)(((uint64_t)q * RV_K4) >> 16));          /* the loss, log2 */
    p = (uint32_t)rv_exp2n((uint32_t)(((uint64_t)v * sc) >> 15));               /* the new loss, as 2^-loss */
    v = 0x80000000u / (p ? p : 1u);                                             /* 1 + K q, Q16 */
    v = v > (1u << 23) ? 1u << 23 : v;                                          /* (21 dB a pass: past any DAMP) */
    q = v > 65536u ? ((v - 65536u) << 8) / (RV_K4 >> 8) : 0;                   /* q, Q16 */
    v = ((2u * q) << 7) / ((2u * q + 65536u + rv_isqrt(((uint64_t)4u * q + 65536u) << 16)) >> 8);   /* c, Q15 */
    return v > 32767u ? 32767 : (int32_t)v;
}
#if RV_FULL_44K
#define RV_K4_44 20714u          /* K at 4 kHz of 44.1 kHz, Q16 */
static int32_t rv_lpc_44k(int32_t c22, uint32_t sc)
{
    uint32_t q, v, p, r;
    if (c22 <= 0)
        return 0;
    c22 = c22 > 31000 ? 31000 : c22;
    r = 32768u - (uint32_t)c22;
    q = ((uint32_t)c22 << 16) / ((r * r) >> 15);
    v = rv_log2q16(65536u + (uint32_t)(((uint64_t)q * RV_K4) >> 16));
    p = (uint32_t)rv_exp2n((uint32_t)(((uint64_t)v * sc) >> 15));
    v = 0x80000000u / (p ? p : 1u);
    v = v > (1u << 23) ? 1u << 23 : v;
    q = v > 65536u ? ((v - 65536u) << 8) / (RV_K4_44 >> 8) : 0;
    v = ((2u * q) << 7) / ((2u * q + 65536u + rv_isqrt(((uint64_t)4u * q + 65536u) << 16)) >> 8);
    return v > 32767u ? 32767 : (int32_t)v;
}
#endif
#endif

/* Each tank's own names: rv_params, rv_lfo, rv_step, RB_END below are rvp_* / RBP_END (PLATE), rvf_* / RBF_END (FDN8);
 * the state rv is shared (one tank runs at a time; fx.c's switch clears it) */
#if FELUCCA_REV_PLATE
#define rv_params rvp_params
#define rv_lfo rvp_lfo
#define rv_step rvp_step
#define RB_END RBP_END
/* ---------------------------------------------------------------------------------------------- PLATE --- */
#if RV_FULL_44K
#define RV_EXC 12
enum { RV_I1 = 107, RV_I2 = 83, RV_I3 = 277, RV_I4 = 199, RV_M1 = 479, RV_D1 = 3217, RV_A2 = 1307, RV_D2 = 2657,
       RV_M3 = 661, RV_D3 = 3049, RV_A4 = 1907, RV_D4 = 2297 };
enum { RV_TL0 = 192, RV_TL1 = 2146, RV_TL2 = 1382, RV_TL3 = 1440, RV_TL4 = 1436, RV_TL5 = 134, RV_TL6 = 770,
       RV_TR0 = 254, RV_TR1 = 2618, RV_TR2 = 886, RV_TR3 = 1930, RV_TR4 = 1524, RV_TR5 = 242, RV_TR6 = 88 };
#else
#define RV_EXC 6
enum { RV_I1 = 53, RV_I2 = 41, RV_I3 = 137, RV_I4 = 101, RV_M1 = 241, RV_D1 = 1607, RV_A2 = 653, RV_D2 = 1327,
       RV_M3 = 331, RV_D3 = 1523, RV_A4 = 953, RV_D4 = 1151 };
enum { RV_TL0 = 96, RV_TL1 = 1073, RV_TL2 = 691, RV_TL3 = 720, RV_TL4 = 718, RV_TL5 = 67, RV_TL6 = 385,
       RV_TR0 = 127, RV_TR1 = 1309, RV_TR2 = 443, RV_TR3 = 965, RV_TR4 = 762, RV_TR5 = 121, RV_TR6 = 44 };
#endif
#define RV_DAMP(d) rv_damp(d, 32801, 61866, 61770, 499)
#if FXZ_REV_N > 1u              /* (FX MEMORY: PLATE fits the half-size ring, so it masks to it in either) */
#undef RV_M
#define RV_M ((8192u << RV_FULL_44K) - 1u)
#endif
/* the ring: each element's base (its length + 1; the modulated two + 2 RV_EXC + 4 for Hermite4 margin) */
enum { RB_I1 = 0, RB_I2 = RB_I1 + RV_I1 + 1, RB_I3 = RB_I2 + RV_I2 + 1, RB_I4 = RB_I3 + RV_I3 + 1,
       RB_M1 = RB_I4 + RV_I4 + 1, RB_D1 = RB_M1 + RV_M1 + 2 * RV_EXC + 4, RB_A2 = RB_D1 + RV_D1 + 1,
       RB_D2 = RB_A2 + RV_A2 + 1, RB_M3 = RB_D2 + RV_D2 + 1, RB_D3 = RB_M3 + RV_M3 + 2 * RV_EXC + 4,
       RB_A4 = RB_D3 + RV_D3 + 1, RB_D4 = RB_A4 + RV_A4 + 1, RB_END = RB_D4 + RV_D4 + 1 };
_Static_assert(RB_END <= RV_N && (FXZ_REV_N < 2u || RB_END <= (8192u << RV_FULL_44K)), "PLATE: the ring holds every element");
#define RV_IN 13000              /* the send into the tank, Q15 (the ROOM's) */
#define RV_OUT 8920   /* the seven taps' sum, Q17: the wet level as the ROOM's */

static __attribute__((noinline)) void rv_params(void)   /* SIZE / DAMP -> the gains, the damping (XIP: rare; FAR) */
{
    int32_t s = song.g[G_RSIZE], d = song.g[G_RDAMP];
    uint32_t kt;
    rv.size = s, rv.damp = d;
    kt = rv_kt(s);
#if RV_FULL_44K
    rv.gain[0] = rv_exp2n((kt * (RV_M1 + RV_EXC + RV_D1 + RV_A2 + RV_D2)) >> 1);
    rv.gain[1] = rv_exp2n((kt * (RV_M3 + RV_EXC + RV_D3 + RV_A4 + RV_D4)) >> 1);
    rv.k = 32768 - rv_lpc_44k(32768 - RV_DAMP(d), 32768u);
#else
    rv.gain[0] = rv_exp2n(kt * (RV_M1 + RV_EXC + RV_D1 + RV_A2 + RV_D2));
    rv.gain[1] = rv_exp2n(kt * (RV_M3 + RV_EXC + RV_D3 + RV_A4 + RV_D4));
    rv.k = RV_DAMP(d);
#endif
}
AINL void rv_lfo(void)                                    /* the two tank allpasses' read offsets, per block */
{
    int32_t m;
    rv.ph[0] += LFO_INC[46];                             /* (~0.55 Hz; the right half's a quarter turn on) */
    m = osc_sine(rv.ph[0]);
    rv.mod[0] = ((RV_M1 + RV_EXC) << 8) + ((m * RV_EXC) >> 7);
    m = osc_sine(rv.ph[0] + 0x40000000u);
    rv.mod[1] = ((RV_M3 + RV_EXC) << 8) + ((m * RV_EXC) >> 7);
}
FX_STEP int32_t rv_step(int32_t in, int32_t *yr, int32_t *wr)
{
    int32_t x = mulq15(in, RV_IN), d2 = RV_RD(RB_D2, RV_D2), d4 = RV_RD(RB_D4, RV_D4), t, l, r;
    x = rv_ap(x, RB_I1, RV_I1, 24576, wr);
    x = rv_ap(x, RB_I2, RV_I2, 24576, wr);
    x = rv_ap(x, RB_I3, RV_I3, 20480, wr);
    x = rv_ap(x, RB_I4, RV_I4, 20480, wr);
    t = rv_sat(rv_apm(x + d4, RB_M1, rv.mod[0], -22938, wr));   /* the left half */
    RV_WR(RB_D1, t);
    *wr |= t;
    t = RV_RD(RB_D1, RV_D1);
    rv.lp[0] += fx_step(t - rv.lp[0], rv.k);
    t = rv_sat(rv_ap(mul_tz(rv.lp[0], rv.gain[0]), RB_A2, RV_A2, 16384, wr));
    RV_WR(RB_D2, t);
    *wr |= t;
    t = rv_sat(rv_apm(x + d2, RB_M3, rv.mod[1], -22938, wr));   /* the right half */
    RV_WR(RB_D3, t);
    *wr |= t;
    t = RV_RD(RB_D3, RV_D3);
    rv.lp[1] += fx_step(t - rv.lp[1], rv.k);
    t = rv_sat(rv_ap(mul_tz(rv.lp[1], rv.gain[1]), RB_A4, RV_A4, 16384, wr));
    RV_WR(RB_D4, t);
    *wr |= t;
    /* the outputs: Dattorro's table 2 (his node names: 24_30 D1, 31_33 A2, 33_39 D2, 48_54 D3, 55_59 A4, 59_63 D4) */
    l = RV_RD(RB_D3, RV_TL0) + RV_RD(RB_D3, RV_TL1) - RV_RD(RB_A4, RV_TL2) + RV_RD(RB_D4, RV_TL3) -
        RV_RD(RB_D1, RV_TL4) - RV_RD(RB_A2, RV_TL5) - RV_RD(RB_D2, RV_TL6);
    r = RV_RD(RB_D1, RV_TR0) + RV_RD(RB_D1, RV_TR1) - RV_RD(RB_A2, RV_TR2) + RV_RD(RB_D2, RV_TR3) -
        RV_RD(RB_D3, RV_TR4) - RV_RD(RB_A4, RV_TR5) - RV_RD(RB_D4, RV_TR6);
    rv.p--;
    *yr = mulq15(r, RV_OUT) << 2;
    return mulq15(l, RV_OUT) << 2;
}

#undef rv_params
#undef rv_lfo
#undef rv_step
#undef RB_END
#undef RV_DAMP
#undef RV_IN
#undef RV_OUT
#undef RV_EXC
#undef RV_M
#define RV_M (RV_N - 1u)
#endif

#if FELUCCA_REV_FDN8
#define rv_params rvf_params
#define rv_lfo rvf_lfo
#define rv_step rvf_step
#define RB_END RBF_END
/* ----------------------------------------------------------------------------------------------- FDN8 --- */
/* SIZE up to RV_KNEE (90, the default): the decay as before, the ROOM's. Above it the decay time doubles every
 * RV_STEPS / 10 steps (exponential in RT60, even to the ear) to ~13 s at 126; 127 adds RV_FRZ8 / 8 doublings, a
 * near-freeze. Above the knee too: the damping per pass shrinks with the decay (the treble's RT60 keeps its
 * ratio to the bass', DAMP still sets it: a long tail does not go dull), the modulation deepens from RV_FEXC to
 * RV_EXC samples, the diffusers grow from 0.75 / 0.625 to 0.8 / 0.7, a pre-delay grows to RV_PD and the send
 * comes down a little (2^(-doublings / 8): the build-up of a long tail keeps its headroom). Measured
 * (tests/reverb_proto.c, DAMP 30): RT60 0.5 .. 1.5 s at SIZE 0..90, 9.2 s at 120, 13.0 s at 126, ~48 s at 127; its
 * treble at 4 kHz as long as DAMP says.
 * Why the pool's ring is twice as long (2026-10-07, fdn8-ring): a long tail rang. The eight lines held 0.34 s, a mode
 * every ~2.9 Hz, each ~0.2 Hz wide at 10 s; only the moving reads spread them, by a share of their frequency, so
 * the low modes (200 .. 600 Hz) stood still. Deeper modulation smoothed them but bent the pitch more (a chorus);
 * twice the lines halves the mode spacing and the passes a second, so the same modulation smooths more and bends
 * less: ring_db at long / huge 1.37 / 0.87 dB (16 KB 1.76 / 1.08; before 1.61 / 1.11), a held sine's spread 7 /
 * 15 cents RMS (before 16 / 30). A Hadamard matrix, a turning one, allpasses in the loop, noise or triangle LFOs
 * and a deeper low band did not measurably help.
 * And why the random rounding (rv_rnd): rounding toward 0 took ~1/2 LSB a product, a steady hiss in the tail
 * (against the same tank with 8 more bits: ~-62 dBFS of the wet at SIZE 120, ~-44 at 127); at random it is
 * unbiased and the hiss ~-74 dBFS (~-66 at 127). Below RV_RT toward 0 again, so a tail still rings out to exactly
 * 0 (unbiased rounding alone kept a floor alive). The unbiased decay is a little longer than the biased one was,
 * hence RV_STEPS 110 and RV_FRZ8 18 (before 100 and 4 doublings). */
#define RV_KNEE 90
#define RV_STEPS 110             /* SIZE steps per doubling of the decay time above the knee, x 10 */
#define RV_FRZ8 18               /* SIZE 127: this many eighths of a doubling more */
#define RV_RATES 50, 58, 46, 55, 60, 49, 52, 47   /* LFO_INC, a line each: ~0.6 .. 1.2 Hz (RV_EXC: 4.6 cents at most) */
#define RV_KG 31                 /* the loop gains' share of the decay, / 32 (the low-passes add the rest) */
#define RV_INSH 3                /* the send above the knee: x 2^(-doublings / 2^RV_INSH) */
/* 16 KB / 32 KB (22.05 kHz on __PI32V2__, 44.1 kHz elsewhere) */
#if RV_FULL_44K
#define RV_EXC 16
#define RV_FEXC 8
#define RV_PD 440                /* (10 ms @ 44.1 kHz) */
#define RV_LREF 1956
#define RV_DAMP(d) rv_damp(d, 32779, 15872, 28161, -150)
enum { RV_IA = 97, RV_IB = 73, RV_IC = 227, RV_ID = 167 };
#define RV_SP (2 * RV_EXC + 4)   /* Hermite4 margin */
#define RV_C (RV_EXC + 1)
#ifndef RV_OUT32
#define RV_OUT32 7670
#endif
#define RV_OUT16 6020
#define RVL_S 1297, 1439, 1571, 1753, 1951, 2179, 2371, 2477
#define RVL_B 2719, 2999, 3271, 3643, 4079, 4523, 4951, 5153
#else
#define RV_EXC 8
#define RV_FEXC 4
#define RV_PD 220                /* (10 ms) */
#define RV_LREF 978
#define RV_DAMP(d) rv_damp(d, 32779, 15872, 28161, -150)
enum { RV_IA = 47, RV_IB = 37, RV_IC = 113, RV_ID = 83 };
#define RV_SP (2 * RV_EXC + 2)   /* a line's span past its length: reads at L .. L + 2 RV_EXC + 1 */
#define RV_C (RV_EXC + 1)        /* the read's centre past the length */
#ifndef RV_OUT32
#define RV_OUT32 7670
#endif
#define RV_OUT16 6020            /* the four lines' sum per side, Q17: the wet level as the ROOM's (per ring) */
#define RVL_S 647, 719, 787, 877, 977, 1087, 1187, 1249            /* (the 16 KB ring's lines) */
#define RVL_B 1361, 1499, 1637, 1823, 2039, 2267, 2477, 2579       /* (the 32 KB ring's) */
#endif
enum { RB_PD = 0, RB_IA = RV_PD + 1, RB_IB = RB_IA + RV_IA + 1, RB_IC = RB_IB + RV_IB + 1, RB_ID = RB_IC + RV_IC + 1,
       RB_0 = RB_ID + RV_ID + 1 };
#if FXZ_REV_N > 1u
static const uint16_t RV_LT[2][8] = {{RVL_B}, {RVL_S}};
#define RV_L (RV_LT[fxsz_rev & 1u])
#undef RV_M
#define RV_M rv.m
#define RV_OUT rv.out
#define RVB(k) rv.rb[k]
static void rvf_layout(void)
{
    uint32_t k, b = RB_0, sm = fxsz_rev & 1u;
    rv.m = sm ? ((8192u << RV_FULL_44K) - 1u) : RV_N - 1u;
    rv.out = sm ? RV_OUT16 : RV_OUT32;
    for (k = 0; k < 8u; k++) {
        rv.rb[k] = (uint16_t)b;
        b += RV_LT[sm][k] + RV_SP;
    }
}
#else
#if RV_N == (8192u << RV_FULL_44K)
#if RV_FULL_44K
enum { RV_L0 = 1297, RV_L1 = 1439, RV_L2 = 1571, RV_L3 = 1753, RV_L4 = 1951, RV_L5 = 2179, RV_L6 = 2371, RV_L7 = 2477 };
#else
enum { RV_L0 = 647, RV_L1 = 719, RV_L2 = 787, RV_L3 = 877, RV_L4 = 977, RV_L5 = 1087, RV_L6 = 1187, RV_L7 = 1249 };
#endif
#else
#if RV_FULL_44K
enum { RV_L0 = 2719, RV_L1 = 2999, RV_L2 = 3271, RV_L3 = 3643, RV_L4 = 4079, RV_L5 = 4523, RV_L6 = 4951, RV_L7 = 5153 };
#else
enum { RV_L0 = 1361, RV_L1 = 1499, RV_L2 = 1637, RV_L3 = 1823, RV_L4 = 2039, RV_L5 = 2267, RV_L6 = 2477, RV_L7 = 2579 };
#endif
#endif
enum { RB_1 = RB_0 + RV_L0 + RV_SP, RB_2 = RB_1 + RV_L1 + RV_SP, RB_3 = RB_2 + RV_L2 + RV_SP,
       RB_4 = RB_3 + RV_L3 + RV_SP, RB_5 = RB_4 + RV_L4 + RV_SP, RB_6 = RB_5 + RV_L5 + RV_SP,
       RB_7 = RB_6 + RV_L6 + RV_SP, RB_END = RB_7 + RV_L7 + RV_SP };
_Static_assert(RB_END <= RV_N, "FDN8: the ring holds every line");
static const uint16_t RV_L[8] = {RV_L0, RV_L1, RV_L2, RV_L3, RV_L4, RV_L5, RV_L6, RV_L7};
#define RV_OUT (RV_N == (4096u << RV_FULL_44K) ? 4770 : RV_N == (8192u << RV_FULL_44K) ? RV_OUT16 : RV_OUT32)
#define RVB(k) RB_##k
#define rvf_layout() ((void)0)
#endif

static __attribute__((noinline)) void rv_params(void)   /* (XIP: rare; fx.c calls it FAR) */
{
    int32_t s = song.g[G_RSIZE], d = song.g[G_RDAMP], y = s > RV_KNEE ? s - RV_KNEE : 0, rho = 32768, a;
    uint32_t kt, e = 0, i;
    rvf_layout();
    rv.size = s, rv.damp = d;
    kt = rv_kt(s - y);
    if (y) {                                             /* above the knee: the decay time x 2^(e / 2^24) */
        e = (uint32_t)y * ((10u << 24) / RV_STEPS) + (s >= 127 ? (uint32_t)RV_FRZ8 << 21 : 0u);
        rho = rv_exp2n(e);
        kt = (kt * (uint32_t)rho) >> 15;
        kt = kt < 1u ? 1u : kt;
    }
    a = 32768 - RV_DAMP(d);                              /* DAMP's low-pass, for the mean line */
    for (i = 0; i < 8u; i++) {
#if RV_FULL_44K
        rv.gain[i] = rv_exp2n(((kt * RV_KG >> 5) * (RV_L[i] + RV_C)) >> 1);
        rv.kl[i] = (uint16_t)rv_lpc_44k(a, RV_L[i] * (uint32_t)rho / RV_LREF);
#else
        rv.gain[i] = rv_exp2n((kt * RV_KG >> 5) * (RV_L[i] + RV_C));   /* (the low-passes add to the decay) */
        rv.kl[i] = (uint16_t)rv_lpc(a, RV_L[i] * (uint32_t)rho / RV_LREF);   /* (Jot) */
#endif
    }
    rv.dq = (RV_FEXC << 8) + y * (((RV_EXC - RV_FEXC) << 8) / (127 - RV_KNEE));
    rv.pd = y * RV_PD / (127 - RV_KNEE);
    rv.g1 = 24576 + y * (1638 / (127 - RV_KNEE));        /* 0.75 .. 0.8 */
    rv.g2 = 20480 + y * (2458 / (127 - RV_KNEE));        /* 0.625 .. 0.7 */
    rv.in = y ? (13000 * rv_exp2n(e >> RV_INSH)) >> 15 : 13000;
}
AINL void rv_lfo(void)          /* per block: each line's read */
{
    static const uint8_t RATE[8] = {RV_RATES};
    uint32_t j;
    for (j = 0; j < 8u; j++) {
        int32_t t;
        rv.ph[j] += LFO_INC[RATE[j]];
#if RV_FULL_44K
        t = ((RV_L[j] + RV_C) << 8) + ((osc_sine(rv.ph[j]) * rv.dq) >> 15);   /* Q8 delay for Hermite4 */
        rv.mod[j] = t;
#else
        int32_t h;
        t = ((RV_L[j] + RV_C) << 8) + ((osc_sine(rv.ph[j]) * rv.dq) >> 15) - 128;   /* Q8, the fraction 0.5 .. 1.5 */
        rv.mod[j] = t >> 8;
        h = ((t & 255) - 128) << 6;                       /* (fraction - 1) / 2, Q15 */
        rv.eta[j] = (int16_t)(-((h * (32768 - h + ((h * h) >> 15))) >> 15));   /* (1 - f) / (1 + f), its series */
#endif
    }
}
FX_STEP int32_t rv_step(int32_t in, int32_t *yr, int32_t *wr)
{
    int32_t x = rv_sat(mulq15(in, rv.in)), g1 = rv.g1, g2 = rv.g2, f[8], s = 0, w, l, r, any = x;
    uint32_t rq = rv.rq;
    RV_WR(RB_PD, x);                                     /* the pre-delay */
    x = RV_RD(RB_PD, rv.pd);
    x = rv_ap(x, RB_IA, RV_IA, g1, &any);
    x = rv_ap(x, RB_IB, RV_IB, g1, &any);
    x = rv_ap(x, RB_IC, RV_IC, g2, &any);
    x = rv_ap(x, RB_ID, RV_ID, g2, &any);
    /* a line: D samples back, then a first-order allpass for the fraction (Dattorro: a flat response, no treble
     * lost to the modulation as through a linear interpolation; its correction to the nearest: |eta| <= 1/3, at 0
     * in it still shrinks to 0; held to int16, the low-pass' product fits),
     * damped (lp = o + c (lp - o), toward o: exact where the damping is slight), its decay gain. The damping's
     * and the gain's products round at random (floor of the product plus a uniform 0 .. 2^15 - 1: unbiased, the
     * error a noise with no pattern): rounding toward 0 took ~1/2 LSB a product, a fixed hiss floor ~12 dB higher
     * and a tail that sank out early below ~-50 dB. A 0 still stays 0 (0 + u < 2^15), and a lone small value
     * dies at random, so the tail still rings out to exactly 0.
     * Few values live at once (2026-10-12, revcrack: the eight o and eight f held to the end spilled ~140 words a
     * sample to the stack on the target): each line adds its o to the outputs and its f to the sum at once, the
     * f kept in a small array for the writes. The same sums, the same samples */
#if RV_FULL_44K
#define RV_LN(k, ol) { int32_t o_, lp_; \
                       o_ = rv_tap(RVB(k), rv.mod[k]); \
                       rq = rq * 1664525u + 1013904223u; \
                       lp_ = rv.lp[k] = o_ + rv_rnd(rv.lp[k] - o_, rv.kl[k], (int32_t)(rq >> 17)); \
                       s += f[k] = rv_rnd(lp_, rv.gain[k], (int32_t)((rq >> 2) & 0x7FFFu)); \
                       ol; }
#else
#define RV_LN(k, ol) { int32_t d_ = rv.mod[k], u0_ = RV_RD(RVB(k), d_), u1_ = RV_RD(RVB(k), d_ + 1), o_, lp_; \
                       o_ = rv.ap[k] = rv_sat(u1_ + ((rv.eta[k] * (u0_ - rv.ap[k]) + 0x4000) >> 15)); \
                       rq = rq * 1664525u + 1013904223u; \
                       lp_ = rv.lp[k] = o_ + rv_rnd(rv.lp[k] - o_, rv.kl[k], (int32_t)(rq >> 17)); \
                       s += f[k] = rv_rnd(lp_, rv.gain[k], (int32_t)((rq >> 2) & 0x7FFFu)); \
                       ol; }
#endif
    RV_LN(0, l = o_); RV_LN(1, r = o_); RV_LN(2, l -= o_); RV_LN(3, r -= o_);
    RV_LN(4, l += o_); RV_LN(5, r += o_); RV_LN(6, l -= o_); RV_LN(7, r -= o_);
#undef RV_LN
    s = (s + ((s >> 31) & 3)) >> 2;                      /* 2/8 of the sum, toward 0 */
    rv.rq = rq;
#define RV_WL(k, v) w = rv_sat(s - f[k] + (v)); RV_WR(RVB(k), w); any |= w
    RV_WL(0, x); RV_WL(1, -x); RV_WL(2, x); RV_WL(3, -x); RV_WL(4, x); RV_WL(5, -x); RV_WL(6, x); RV_WL(7, -x);
#undef RV_WL
    *wr |= any;
    rv.p--;
    *yr = mulq15(r, RV_OUT) << 2;
    return mulq15(l, RV_OUT) << 2;
}
#undef rv_params
#undef rv_lfo
#undef rv_step
#undef RB_END
#undef RV_DAMP
#undef RV_IN
#undef RV_OUT
#if FXZ_REV_N > 1u
#undef RV_L
#endif
#undef RV_M
#define RV_M (RV_N - 1u)
#endif

#if RV_FULL_44K
static int16_t rv_vn_buf[1024];
static uint16_t rv_vn_w;
static int32_t rv_lc_hp, rv_lc_he;
/* 16 sparse ternary (+-1) velvet-noise taps across ~23 ms @ 44.1 kHz (balanced: 8 +, 8 -, zero DC) */
static const uint16_t RV_VN_OFF[16] = {
    13u, 59u, 107u, 163u, 223u, 281u, 347u, 409u,
    479u, 547u, 613u, 683u, 751u, 823u, 893u, 967u
};
static const int8_t RV_VN_SGN[16] = {
    1, -1, -1, 1, 1, -1, 1, -1, -1, 1, 1, -1, -1, 1, -1, 1
};

AINL int32_t rv_vn_diffuse(int32_t x)
{
    uint32_t w = rv_vn_w, k;
    int32_t sum = 0;
    rv_vn_buf[w] = (int16_t)rv_sat(x >> 2);
    for (k = 0u; k < 16u; k++) {
        int32_t s = rv_vn_buf[(w - RV_VN_OFF[k]) & 1023u];
        sum += RV_VN_SGN[k] > 0 ? s : -s;
    }
    rv_vn_w = (uint16_t)((w + 1u) & 1023u);
    return (int32_t)(((int64_t)(x + sum) * 23170) >> 15);
}

/* Pure-C99 Float32 8x8 Hadamard FDN + Crystal Allpass Diffusion fallback @ 44.1 kHz */
#define RV_F32_LINE_CAP 8192u
#define RV_F32_AP_CAP   512u
static struct {
    float line[8][RV_F32_LINE_CAP];
    float ap[4][RV_F32_AP_CAP];
    float lp[8];
    float hp_x, hp_y;
    uint32_t w[8], ap_w[4], ph[8];
} rv_f32;

static void rv_f32_clear(void)
{
    uint32_t k;
    memset(&rv_f32, 0, sizeof rv_f32);
    for (k = 0u; k < 8u; k++)
        rv_f32.ph[k] = k * 0x20000000u;
}

static inline float rv_f32_lagrange4(const float *buf, uint32_t cap, uint32_t w, float d)
{
    int32_t di = (int32_t)d;
    float f = d - (float)di;
    uint32_t mask = cap - 1u;
    uint32_t p1 = (w - (uint32_t)di) & mask;
    float y0 = buf[(p1 + 1u) & mask];
    float y1 = buf[p1];
    float y2 = buf[(p1 - 1u) & mask];
    float y3 = buf[(p1 - 2u) & mask];
    float fm1 = f - 1.0f, fm2 = f - 2.0f, fp1 = f + 1.0f;
    float c0 = -f * fm1 * fm2 * (1.0f / 6.0f);
    float c1 = fp1 * fm1 * fm2 * 0.5f;
    float c2 = -fp1 * f * fm2 * 0.5f;
    float c3 = fp1 * f * fm1 * (1.0f / 6.0f);
    return c0 * y0 + c1 * y1 + c2 * y2 + c3 * y3;
}

static void rv_alt_c99_fdn8_f32(int32_t rt, const float *in_f, float *wm, float *ws, uint32_t n,
                                int32_t sz, int32_t dp)
{
    static const float BASE_L[8] = {1361.0f, 1571.0f, 1811.0f, 2089.0f, 2399.0f, 2749.0f, 3137.0f, 3583.0f};
    static const uint32_t AP_L[4] = {113u, 167u, 241u, 337u};
    static const uint32_t LFO_R[8] = {50u, 58u, 46u, 55u, 60u, 49u, 52u, 47u};
    float sz01 = (float)clamp(sz, 0, 127) * (1.0f / 127.0f);
    float dp01 = (float)clamp(dp, 0, 127) * (1.0f / 127.0f);
    float rt60 = sz >= 127 ? 38.0f : (0.45f * fm_exp2f(sz01 * 5.0f));
    float size_sc = (rt == 3 ? 0.62f : 0.58f) + 0.68f * sz01;
    float ap_k = rt == 3 ? 0.70f : 0.65f;
    float mod_d = rt == 3 ? 5.0f : (5.0f + 7.0f * sz01);
    float d_base = 0.08f + dp01 * 0.72f;
    float gain[8], dk[8], dlen[8];
    uint32_t i, k;
    for (k = 0u; k < 8u; k++) {
        dlen[k] = fm_clampf(BASE_L[k] * size_sc, 64.0f, (float)(RV_F32_LINE_CAP - 32u));
        gain[k] = fm_clampf(fm_exp2f((-9.965784f * dlen[k]) / (44100.0f * rt60)), 0.1f, 0.996f);
        dk[k] = fm_clampf(1.0f - fm_powf(1.0f - d_base, dlen[k] * (1.0f / 2200.0f)), 0.03f, 0.92f);
        rv_f32.ph[k] += LFO_INC[LFO_R[k]];
    }
    for (i = 0u; i < n; i++) {
        float x = in_f[i];
        float hp = x - rv_f32.hp_x + 0.986f * rv_f32.hp_y;
        float xd, y[8], h[8], ol, or_;
        rv_f32.hp_x = x;
        rv_f32.hp_y = hp;
        xd = hp;
        for (k = 0u; k < 4u; k++) {
            uint32_t aw = rv_f32.ap_w[k];
            float bo = rv_f32.ap[k][(aw - AP_L[k]) & (RV_F32_AP_CAP - 1u)];
            float v = xd + ap_k * bo;
            rv_f32.ap[k][aw & (RV_F32_AP_CAP - 1u)] = fm_clampf(v, -4.0f, 4.0f);
            rv_f32.ap_w[k] = (aw + 1u) & (RV_F32_AP_CAP - 1u);
            xd = bo - ap_k * v;
        }
        for (k = 0u; k < 8u; k++) {
            float lfo = (float)osc_sine(rv_f32.ph[k]) * (1.0f / 32768.0f);
            float tap = dlen[k] + mod_d * (0.5f + 0.5f * lfo);
            float raw = rv_f32_lagrange4(rv_f32.line[k], RV_F32_LINE_CAP, rv_f32.w[k], tap);
            rv_f32.lp[k] += dk[k] * (raw - rv_f32.lp[k]);
            y[k] = rv_f32.lp[k] * gain[k];
        }
        ol = (y[0] - y[2] + y[4] - y[6]) * 0.34f;
        or_ = (y[1] - y[3] + y[5] - y[7]) * 0.34f;
        /* Orthogonal 8x8 Hadamard butterfly (scaled by 1/sqrt(8) = 0.35355339f) */
        for (k = 0u; k < 4u; k++) {
            float a = y[2u * k], b = y[2u * k + 1u];
            h[2u * k] = a + b;
            h[2u * k + 1u] = a - b;
        }
        for (k = 0u; k < 2u; k++) {
            uint32_t b = 4u * k;
            float a0 = h[b], a1 = h[b + 1u], b0 = h[b + 2u], b1 = h[b + 3u];
            y[b] = a0 + b0; y[b + 1u] = a1 + b1; y[b + 2u] = a0 - b0; y[b + 3u] = a1 - b1;
        }
        for (k = 0u; k < 4u; k++) {
            float a = y[k], b = y[k + 4u];
            h[k] = (a + b) * 0.35355339f;
            h[k + 4u] = (a - b) * 0.35355339f;
        }
        for (k = 0u; k < 8u; k++) {
            float inj = ((k & 1u) ? -xd : xd) * (k >= 4u ? -0.35f : 0.35f);
            uint32_t lw = rv_f32.w[k];
            rv_f32.line[k][lw & (RV_F32_LINE_CAP - 1u)] = fm_clampf(h[k] + inj, -4.0f, 4.0f);
            rv_f32.w[k] = (lw + 1u) & (RV_F32_LINE_CAP - 1u);
        }
        wm[i] = 0.5f * (ol + or_);
        ws[i] = 0.5f * (ol - or_);
#ifdef UNLEASHED_UL_AMBI_VBAP_H
        if (i < UL_FOA_BUS_MAX) {
            /* Orthogonal Walsh-Hadamard 8->4 ACN/SN3D projection (1/sqrt(8) = 0.35355339f) */
            float fw = (y[0] + y[1] + y[2] + y[3] + y[4] + y[5] + y[6] + y[7]) * 0.35355339f;
            float fy = (y[0] - y[1] + y[2] - y[3] + y[4] - y[5] + y[6] - y[7]) * 0.35355339f;
            float fz = (y[0] + y[1] - y[2] - y[3] + y[4] + y[5] - y[6] - y[7]) * 0.35355339f;
            float fx = (y[0] + y[1] + y[2] + y[3] - y[4] - y[5] - y[6] - y[7]) * 0.35355339f;
            ul_foa_bus[0][i] += fw * 0.25f;
            ul_foa_bus[1][i] += fy * 0.25f;
            ul_foa_bus[2][i] += fz * 0.25f;
            ul_foa_bus[3][i] += fx * 0.25f;
        }
#endif
    }
    for (k = 0u; k < 8u; k++)
        rv_f32.lp[k] = fm_flush(rv_f32.lp[k]);
    rv_f32.hp_y = fm_flush(rv_f32.hp_y);
}

static __attribute__((noinline)) void rv_alt_run_44k(int32_t rt, const int32_t *rev_in, int32_t *wet, int32_t *side, uint32_t n)
{
    uint32_t i;
    int32_t sz = song.g[G_RSIZE], dp = song.g[G_RDAMP];
    float in_f[CTL], wm[CTL], ws[CTL];
    float sz01 = (float)clamp(sz, 0, 127) * (1.0f / 127.0f);
    float dp01 = (float)clamp(dp, 0, 127) * (1.0f / 127.0f);
    uint32_t blk = n > CTL ? CTL : n;
    for (i = 0u; i < blk; i++)
        in_f[i] = (float)rev_in[i] * (1.0f / 32768.0f);
    if (ul_w3_hooks.fdn_rev_f32) {
        float mod = (rt == 3) ? 0.35f : (0.35f + (sz > 90 ? (float)(sz - 90) * (0.45f / 37.0f) : 0.0f));
        float pre_ms = (rt == 4 && sz > 90) ? ((float)(sz - 90) * (10.0f / 37.0f)) : 0.0f;
        ul_w3_hooks.fdn_rev_f32(rt == 3 ? 1u : 0u, in_f, wm, ws, blk, sz01, dp01, mod, 0.35f + 0.65f * sz01, pre_ms);
    } else {
        rv_alt_c99_fdn8_f32(rt, in_f, wm, ws, blk, sz, dp);
    }
    for (i = 0u; i < blk; i++) {
        wet[i] += clamp((int32_t)(wm[i] * 32768.0f), -262144, 262144);
        side[i] = clamp((int32_t)(ws[i] * 32768.0f), -262144, 262144);
    }
    (void)rv_vn_diffuse;
}
#endif

static void rv_cells_clear(void)                         /* the filters to 0, not the ring (fx.c rev_cells_clear) */
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        rv.lp[i] = 0;
#if FELUCCA_REV_FDN8
    for (i = 0; i < 8u; i++)
        rv.ap[i] = 0;
#endif
#if RV_FULL_44K
    rv_f32_clear();
#endif
}
