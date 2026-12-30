/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Charles Vestal (X0X: charlesvestal/fm1-x0x 80b7d40) */
/* The float DSP's shared blocks (docs/DSP-SHARED.md): X0X's single-precision maths, and the float blocks the ports
 * of X0X (the 303 voice, acid/; the 909 and 808 kits, x0x/) had twice. Was acid/fastmath.h and x0x/fastmath.h,
 * both X0X's firmware/src/dsp/fastmath.h (GPL-3.0-only); they differed only in fm_tanhf, where the X0X kits'
 * copy stops its series early where that changes no bit (Optimist; tests/x0x_drums_test.c checks every float of
 * that branch): that one is kept, so ACID's tanh is bit for bit what it was; ACID's unit leaves the early stops out
 * (FM_TANH_SHORT 0: the same bits, 160 B less flash in its three inlined tanh, its code as before). Included by acid/bass303.c,
 * x0x/drum909_dsp.h and x0x/drum808.c (their own units on the FM-1, built with X0X's FPU flags). */
/* X0X single-precision maths, with no libm.
 *
 * The FM-1's FPU is float-only (-mfprev1) and the firmware links no libm, so this
 * is the whole maths library of the DSP. The same code runs in the host build,
 * which is what lets a host render stand in for the device: build the host with
 * -ffp-contract=off (the device has no fused multiply-add) and the two compute
 * the same samples.
 *
 * Accuracy (tests/host/fastmath_test.c checks every bound against libm):
 *   fm_exp2f  rel 3e-7 on [-126, 127]      fm_expf  rel 6e-7 on [-87, 88]
 *   fm_log2f  abs 3e-7 on [0.25, 4], 4e-6 on [1e-30, 1e30]
 *   fm_powf   rel 1e-5 (x > 0)             fm_tanhf abs 3e-7
 *   fm_sinf / fm_cosf abs 1e-6 on [-100, 100] (three-part 2pi reduction)
 *   fm_tanf   rel 1e-6 on (-pi/2, pi/2)   fm_sqrtf rel 2e-7
 *
 * Every function is static inline and branch-light. None may be called with
 * NaN; none returns a denormal for an in-range argument. */
#pragma once
#ifndef FELUCCA_FASTMATH_H
#define FELUCCA_FASTMATH_H
#ifndef DSPF_FAST
#define DSPF_FAST            /* (a unit whose RAM code calls these: their out-of-line copies there too, acid_dsp.c) */
#endif
#include <stdint.h>
#if !defined(__PI32V2__)
#include <math.h>
#endif

#ifndef FM_TANH_SHORT
#define FM_TANH_SHORT 1      /* fm_tanhf's early stops (the same bits): on for the X0X kits, off in ACID's unit */
#endif

/* FM_SETUP: a float unit's set-time function (init, pots, a note's coefficients) built for size while the unit
 * (-O2 for its render) keeps its flags: the same operations in the same order, so the same values; clang only
 * (minsize; the host tests build these units with any compiler) */
#if defined(__clang__)
#define FM_SETUP __attribute__((minsize))
#else
#define FM_SETUP
#endif

#define FM_PI 3.14159265358979f
#define FM_TWO_PI 6.28318530717959f
#define FM_LN2 0.693147180559945f
#define FM_LOG2E 1.44269504088896f

typedef union { float f; uint32_t u; int32_t i; } fm_bits_t;

static inline DSPF_FAST float fm_fabsf(float x) { fm_bits_t b; b.f = x; b.u &= 0x7FFFFFFFu; return b.f; }
static inline DSPF_FAST float fm_minf(float a, float b) { return a < b ? a : b; }
static inline DSPF_FAST float fm_maxf(float a, float b) { return a > b ? a : b; }
static inline DSPF_FAST float fm_clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }

/* floor for |x| < 2^31 */
static inline DSPF_FAST float fm_floorf(float x)
{
    int32_t i = (int32_t)x;
    float f = (float)i;
    return f > x ? f - 1.0f : f;
}

/* 2^n * 2^f for an integer n and |f| <= 0.5 (or a little more) */
static inline DSPF_FAST float fm_exp2_nf(int32_t n, float f)
{
    fm_bits_t b;
    float p;
    if (n < -126)
        return 0.0f;                 /* flush instead of a denormal */
    p = 1.534580891e-04f;            /* 2^f on [-0.5, 0.5]: degree 6, fitted (tools/fit_fastmath.py) */
    p = p * f + 1.339993158e-03f;
    p = p * f + 9.618488972e-03f;
    p = p * f + 5.550328776e-02f;
    p = p * f + 2.402264689e-01f;
    p = p * f + 6.931472057e-01f;
    p = p * f + 1.0f;
    b.f = p;
    b.i = (int32_t)((uint32_t)b.i + ((uint32_t)n << 23));
    return b.f;
}

/* 2^x. Split x = n + f, f in [-0.5, 0.5]; fitted polynomial for 2^f. */
static inline DSPF_FAST float fm_exp2f(float x)
{
    float fl;
    if (x < -126.0f)
        return 0.0f;
    if (x > 127.0f)
        x = 127.0f;
    fl = fm_floorf(x + 0.5f);
    return fm_exp2_nf((int32_t)fl, x - fl);
}

/* e^x with Cody-Waite reduction: x = n ln2 + r, so |x| * eps never reaches the result */
static inline DSPF_FAST float fm_expf(float x)
{
    float n;
    if (x < -87.3f)
        return 0.0f;
    if (x > 88.7f)
        x = 88.7f;
    n = fm_floorf(x * FM_LOG2E + 0.5f);
    x = (x - n * 0.693145752f) - n * 1.42860677e-6f;      /* ln2 split: hi has 16 bits */
    return fm_exp2_nf((int32_t)n, x * FM_LOG2E);            /* |x log2e| <= 0.5 */
}

/* log2(x), x > 0 (denormals and 0 return -126 / -127-ish, never NaN) */
static inline DSPF_FAST float fm_log2f(float x)
{
    fm_bits_t b;
    float m, t, t2, p;
    int32_t e;
    b.f = x;
    if (b.i <= 0)
        return -127.0f;
    e = ((b.i >> 23) & 0xFF) - 127;
    b.i = (b.i & 0x007FFFFF) | 0x3F800000;     /* mantissa in [1, 2) */
    m = b.f;
    if (m > 1.41421356f) {                     /* centre on 1: m in [0.707, 1.414) */
        m *= 0.5f;
        e += 1;
    }
    /* log2(m) = 2/ln2 * atanh(t), t = (m-1)/(m+1), |t| <= 0.1716 */
    t = (m - 1.0f) / (m + 1.0f);
    t2 = t * t;
    p = 3.428278367e-01f;                       /* odd polynomial in t, fitted */
    p = p * t2 + 4.115337810e-01f;
    p = p * t2 + 5.770866525e-01f;
    p = p * t2 + 9.617966483e-01f;
    p = p * t2 + 2.885390082e+00f;
    return (float)e + p * t;
}

static inline DSPF_FAST float fm_logf(float x) { return fm_log2f(x) * FM_LN2; }

/* x^y for x > 0 (x <= 0 returns 0) */
static inline DSPF_FAST float fm_powf(float x, float y)
{
    if (x <= 0.0f)
        return 0.0f;
    return fm_exp2f(y * fm_log2f(x));
}

/* 10^(db/20) */
static inline DSPF_FAST float fm_db2lin(float db) { return fm_exp2f(db * 0.166096405f); }

static inline DSPF_FAST float fm_tanhf(float x)
{
    float a = fm_fabsf(x), e, r;
    if (a < 0.0004f)
        return x;                                /* tanh x = x - x^3/3: below float resolution here */
    if (a < 0.5f) {                              /* Taylor to x^13: the next term is 4e-8 at 0.5. No exp2, */
        float z = x * x;                         /* no divide: most clippers spend most samples here */
#if FM_TANH_SHORT
        /* Optimist: below 0.0154 (0.0456) the terms past x^5 (x^7) change no bit of the result: checked for every
         * float from 0.0004 up (tests/x0x_drums_test.c); the 808's clippers see such inputs most of the time */
        if (a < 0.0154f)
            return x * (1.0f + z * (-0.333333333f + z * 0.133333333f));
        if (a < 0.0456f)
            return x * (1.0f + z * (-0.333333333f + z * (0.133333333f + z * -0.0539682540f)));
#endif
        return x * (1.0f + z * (-0.333333333f + z * (0.133333333f + z * (-0.0539682540f + z * (0.0218694885f +
                    z * (-0.00886323552f + z * 0.00359212803f))))));
    }
    if (a > 9.0f)
        return x > 0.0f ? 1.0f : -1.0f;
    e = fm_exp2f(2.0f * FM_LOG2E * a);
    r = 1.0f - 2.0f / (e + 1.0f);
    return x > 0.0f ? r : -r;
}

/* sin on [-pi, pi]: odd polynomial, degree 13 */
static inline DSPF_FAST float fm_sin_pi(float x)
{
    float x2 = x * x, p;
    p = 1.345176048e-10f;                      /* degree 13, fitted */
    p = p * x2 - 2.467706523e-08f;
    p = p * x2 + 2.752946668e-06f;
    p = p * x2 - 1.984015614e-04f;
    p = p * x2 + 8.333310417e-03f;
    p = p * x2 - 1.666666459e-01f;
    p = p * x2 + 9.999999946e-01f;
    return p * x;
}

static inline DSPF_FAST float fm_wrap_pi(float x)                /* to [-pi, pi), 2pi in three parts */
{
    float k = fm_floorf(x * (1.0f / FM_TWO_PI) + 0.5f);
    return ((x - k * 6.28125f) - k * 1.9353071693331003e-3f) - k * 1.0253131561401567e-11f;
}

static inline DSPF_FAST float fm_sinf(float x) { return fm_sin_pi(fm_wrap_pi(x)); }
static inline DSPF_FAST float fm_cosf(float x)
{
    float r = fm_wrap_pi(x) + 0.5f * FM_PI;          /* reduce first: adding pi/2 to a big x loses bits */
    if (r >= FM_PI)
        r -= FM_TWO_PI;
    return fm_sin_pi(r);
}
/* tan on (-pi/2, pi/2), the filter-coefficient range: cos(x) = sin(pi/2 - |x|), which keeps
 * its relative accuracy next to the pole where cos is small */
static inline DSPF_FAST float fm_tanf(float x)
{
    float a = fm_fabsf(x), c = (1.57079637f - a) - 4.37113883e-8f;
    return fm_sin_pi(x) / fm_sin_pi(c);
}

/* sine of a phase in turns (0..1 = one cycle): the cheap oscillator form */
static inline DSPF_FAST float fm_sin_turns(float ph)
{
    float x = ph - fm_floorf(ph + 0.5f);          /* [-0.5, 0.5) */
    return fm_sin_pi(x * FM_TWO_PI);
}

static inline DSPF_FAST float fm_sqrtf(float x)
{
    fm_bits_t b;
    float y;
    if (x <= 0.0f)
        return 0.0f;
    b.f = x;
    b.u = 0x5F375A86u - (b.u >> 1);              /* 1/sqrt seed, then Newton x3 */
    y = b.f;
    y = y * (1.5f - 0.5f * x * y * y);
    y = y * (1.5f - 0.5f * x * y * y);
    y = y * (1.5f - 0.5f * x * y * y);
    return x * y;
}

/* 1 / sqrt(x), x > 0: the seed and two Newton steps (rel 5e-6). For gains, not for values that are
 * shown or compared: fm_sqrtf keeps three. */
static inline DSPF_FAST float fm_rsqrtf(float x)
{
    fm_bits_t b;
    float y;
    b.f = x;
    b.u = 0x5F375A86u - (b.u >> 1);
    y = b.f;
    y = y * (1.5f - 0.5f * x * y * y);
    return y * (1.5f - 0.5f * x * y * y);
}

/* denormal / tiny-value flush for filter states */
static inline DSPF_FAST float fm_flush(float x) { return fm_fabsf(x) < 1e-20f ? 0.0f : x; }

/* ---- Optimist: float blocks the 303 voice and the 909 / 808 kits each had (docs/DSP-SHARED.md) -------------- */
/* (every one the same operations in the same order as each copy: the same bits with -ffp-contract=off) */

/* one step of a 3rd-order transposed direct form II, c = {b0, b1, b2, b3, a1, a2, a3}, z[3] its state. Was the
 * 303's RAT op-amp stage (acid/bass303.c drive_rat, inline) and the 808 cymbal's band-passes (x0x/drum808.c
 * bq3_run) */
static inline __attribute__((always_inline)) float fm_tdf3(const float *c, float *z, float x)
{
    float y = c[0] * x + z[0];
    z[0] = c[1] * x - c[4] * y + z[1];
    z[1] = c[2] * x - c[5] * y + z[2];
    z[2] = c[3] * x - c[6] * y;
    return y;
}

/* the polyBLEP residual's two halves, x the distance to the step in increments: just after it (x in [0, 1)) and
 * just before it (x in (-1, 0]). Was the 303's blep (float phase) and the 808 metal bank's blep_fix (uint32 phase) */
static inline DSPF_FAST float fm_blep_after(float x) { return x + x - x * x - 1.0f; }
static inline DSPF_FAST float fm_blep_before(float x) { return x * x + x + x + 1.0f; }

/* C1 PolyBLAMP triangle in [-1, 1] for phase p in [0, 1) and phase increment dt in (0, 0.5) */
static inline DSPF_FAST float fm_tri_blamp(float p, float dt)
{
    float y = (p < 0.5f) ? (4.0f * p - 1.0f) : (3.0f - 4.0f * p);
    if (dt > 0.0f && dt < 0.5f) {
        float idt = 1.0f / dt;
        float k = (4.0f / 3.0f) * dt;
        float d0 = p < 0.5f ? p : (1.0f - p);
        float d1 = p > 0.5f ? (p - 0.5f) : (0.5f - p);
        if (d0 < dt) { float c = 1.0f - d0 * idt; y += k * c * c * c; }
        if (d1 < dt) { float c = 1.0f - d1 * idt; y -= k * c * c * c; }
    }
    return y;
}

/* 4-point Catmull-Rom Cubic Hermite interpolation between y1 (mu=0) and y2 (mu=1) */
static inline DSPF_FAST float fm_hermite4(float mu, float y0, float y1, float y2, float y3)
{
    float c0 = y1;
    float c1 = 0.5f * (y2 - y0);
    float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * mu + c2) * mu + c1) * mu + c0;
}

/* overflow-safe antiderivative of tanh(x): ln(cosh(x)) = |x| + ln(1 + e^-2|x|) - ln 2 */
static inline DSPF_FAST float fm_ln_cosh(float x)
{
    float ax = fm_fabsf(x);
    if (ax < 0.05f) {
        float x2 = x * x;
        return x2 * (0.5f + x2 * (-0.083333333f + x2 * 0.022222222f));
    }
    if (ax > 16.0f)
        return ax - FM_LN2;
    return ax + fm_logf(1.0f + fm_expf(-2.0f * ax)) - FM_LN2;
}

/* 1st-order ADAA tanh saturator with Chowdhury/Parker ill-conditioning guard */
static inline DSPF_FAST float fm_tanh_adaa1(float x, float *x1, float *F1)
{
#if !defined(__PI32V2__)
    double xd = (double)x;
    double x1d = (double)(*x1);
    double ax = xd < 0.0 ? -xd : xd;
    double Fx;
    if (ax < 0.05) {
        double x2 = xd * xd;
        Fx = x2 * (0.5 + x2 * (-1.0 / 12.0 + x2 * (1.0 / 45.0)));
    } else if (ax > 18.0) {
        Fx = ax - 0.6931471805599453;
    } else {
        Fx = ax + log(1.0 + exp(-2.0 * ax)) - 0.6931471805599453;
    }
    double dx = xd - x1d;
    double y;
    if ((dx < 0.0 ? -dx : dx) < 5e-3) {
        y = tanh(0.5 * (xd + x1d));
    } else {
        double F1d;
        double ax1 = x1d < 0.0 ? -x1d : x1d;
        if (ax1 < 0.05) {
            double x2 = x1d * x1d;
            F1d = x2 * (0.5 + x2 * (-1.0 / 12.0 + x2 * (1.0 / 45.0)));
        } else if (ax1 > 18.0) {
            F1d = ax1 - 0.6931471805599453;
        } else {
            F1d = ax1 + log(1.0 + exp(-2.0 * ax1)) - 0.6931471805599453;
        }
        y = (Fx - F1d) / dx;
    }
    *x1 = x;
    *F1 = (float)Fx;
    return (float)y;
#else
    float Fx = fm_ln_cosh(x);
    float dx = x - *x1;
    float y = fm_fabsf(dx) < 5e-3f
        ? fm_tanhf(0.5f * (x + *x1))
        : (Fx - *F1) / dx;
    *x1 = x;
    *F1 = Fx;
    return y;
#endif
}

/* Zero-DC, unit-small-signal-gain asymmetric ADAA1 tanh saturator */
static inline DSPF_FAST float fm_asym_tanh_adaa1(float x, float bias, float *x1, float *F1)
{
    if (bias > -1e-4f && bias < 1e-4f)
        return fm_tanh_adaa1(x, x1, F1);
#if !defined(__PI32V2__)
    double xd = (double)x;
    double x1d = (double)(*x1);
    double b = (double)fm_clampf(bias, -0.55f, 0.55f);
    double tb = tanh(b);
    double d0 = 1.0 - tb * tb;
    if (d0 < 0.25) d0 = 0.25;
    double dx = xd - x1d;
    double y;
    {
        double u0 = xd + b, au0 = u0 < 0.0 ? -u0 : u0;
        double u1 = x1d + b, au1 = u1 < 0.0 ? -u1 : u1;
        double ab = b < 0.0 ? -b : b;
        double l0 = (au0 < 0.05) ? (u0 * u0 * (0.5 + u0 * u0 * (-1.0 / 12.0 + u0 * u0 * (1.0 / 45.0))))
                  : ((au0 > 18.0) ? (au0 - 0.6931471805599453) : (au0 + log(1.0 + exp(-2.0 * au0)) - 0.6931471805599453));
        double l1 = (au1 < 0.05) ? (u1 * u1 * (0.5 + u1 * u1 * (-1.0 / 12.0 + u1 * u1 * (1.0 / 45.0))))
                  : ((au1 > 18.0) ? (au1 - 0.6931471805599453) : (au1 + log(1.0 + exp(-2.0 * au1)) - 0.6931471805599453));
        double lb = (ab < 0.05) ? (b * b * (0.5 + b * b * (-1.0 / 12.0 + b * b * (1.0 / 45.0))))
                  : (ab + log(1.0 + exp(-2.0 * ab)) - 0.6931471805599453);
        double Fx = (l0 - lb - tb * xd) / d0;
        double F1d = (l1 - lb - tb * x1d) / d0;
        y = ((dx < 0.0 ? -dx : dx) < 5e-3)
            ? (tanh(0.5 * (xd + x1d) + b) - tb) / d0
            : (Fx - F1d) / dx;
        *x1 = x;
        *F1 = (float)Fx;
    }
    return (float)y;
#else
    float b = fm_clampf(bias, -0.55f, 0.55f);
    float tb = fm_tanhf(b);
    float d0 = 1.0f - tb * tb;
    if (d0 < 0.25f) d0 = 0.25f;
    float Fx = (fm_ln_cosh(x + b) - fm_ln_cosh(b) - tb * x) / d0;
    float dx = x - *x1;
    float y = fm_fabsf(dx) < 5e-3f
        ? (fm_tanhf(0.5f * (x + *x1) + b) - tb) / d0
        : (Fx - *F1) / dx;
    *x1 = x;
    *F1 = Fx;
    return y;
#endif
}

/* 1st-order ADAA periodic triangle wavefolder (thresholds +-1, period 4) */
static inline DSPF_FAST float fm_fold_adaa1(float x, float *x1, float *F1)
{
    float t = x - 4.0f * fm_floorf((x + 1.0f) * 0.25f);
    float Fx = (t < 1.0f)
        ? (0.5f * (t * t - 1.0f))
        : (0.5f * (1.0f - (t - 2.0f) * (t - 2.0f)));
    float dx = x - *x1;
    float y;
    if (fm_fabsf(dx) < 1e-4f) {
        float xm = 0.5f * (x + *x1);
        float tm = xm - 4.0f * fm_floorf((xm + 1.0f) * 0.25f);
        y = (tm < 1.0f) ? tm : (2.0f - tm);
    } else {
        y = (Fx - *F1) / dx;
    }
    *x1 = x;
    *F1 = Fx;
    return y;
}

/* s clipped to +-lim (lim > 0), tested in this order (fm_clampf tests the other way round: 2 B more in each loop).
 * Was the output clip of ACID (acid/acid_dsp.c) and of the X0X kits (x0x/x0x_drums.c), to +-2^20 */
static inline DSPF_FAST float fm_clip_sym(float s, float lim) { return s > lim ? lim : s < -lim ? -lim : s; }

/* three passes of a wavefolder at +-1. Was the 909's and the 808's drive type 5 */
static inline DSPF_FAST float fm_fold3(float v)
{
    int i;
    for (i = 0; i < 3; i++) {
        if (v > 1.0f) v = 2.0f - v;
        if (v < -1.0f) v = -2.0f - v;
    }
    return v;
}

/* a linear pot: lo + (hi - lo) * pot / 127 (the divide, not a multiply by 1/127: the 303's pots differ). Was the
 * 909's d9_pot_value and the 808's pot_value */
static inline DSPF_FAST float fm_lin_pot(float lo, float hi, int pot) { return lo + (hi - lo) * ((float)pot / 127.0f); }

/* a linear discharge computed as start - n step (no sum of rounded steps), down to 0, started on its first call
 * (*ramp 0). Was the 808 cymbal's (x0x/drum808.c cy_tick); the hi-hat's (hat_tick) keeps its copy of these lines:
 * the call costs hat_tick 2 B (register allocation) */
static inline DSPF_FAST void fm_discharge(float *lvl, uint8_t *ramp, float *base, int32_t *n, float step)
{
    if (!*ramp) {
        *ramp = 1;
        *base = *lvl;
        *n = 0;
    }
    if (*lvl > 0.0f) {
        *lvl = *base - (float)(++*n) * step;
        if (*lvl < 0.0f)
            *lvl = 0.0f;
    }
}

/* ---- Wave 2 Frontier DSP: 4-coeff HIIR 2x Halfband & 2nd-Order ADAA (ADAA2) ------------------------------ */

/* Laurent de Soras HIIR 4-coefficient elliptic polyphase allpass 2x halfband filter
 * (tbw = 0.08: < 2e-6 dB passband ripple to 15 kHz, -63.82 dB stopband attenuation, exact DC=1 / Nyquist=0). */
typedef struct {
    float a[3]; /* even branch state: a0=in, a1=sec0_out/sec1_in, a2=sec1_out */
    float b[3]; /* odd branch state:  b0=in, b1=sec0_out/sec1_in, b2=sec1_out */
} dsp_hiir_2x_t;

static inline DSPF_FAST void dsp_hiir_2x_init(dsp_hiir_2x_t *st)
{
    st->a[0] = st->a[1] = st->a[2] = 0.0f;
    st->b[0] = st->b[1] = st->b[2] = 0.0f;
}

/* 2x -> 1x polyphase halfband decimator (s0 = older sample x[2n], s1 = newer sample x[2n+1]) */
static inline DSPF_FAST float dsp_hiir_2x_down(dsp_hiir_2x_t *st, float s0, float s1)
{
    const float c0 = 0.091994724f, c1 = 0.317108117f, c2 = 0.584460827f, c3 = 0.854180069f;
    float p0 = c0 * (s1 - st->a[1]) + st->a[0];
    float q0 = c1 * (s0 - st->b[1]) + st->b[0];
    float p1 = c2 * (p0 - st->a[2]) + st->a[1];
    float q1 = c3 * (q0 - st->b[2]) + st->b[1];
    st->a[0] = s1; st->a[1] = p0; st->a[2] = p1;
    st->b[0] = s0; st->b[1] = q0; st->b[2] = q1;
    return 0.5f * (p1 + q1);
}

/* 1x -> 2x polyphase halfband interpolator (outputs y0 = x[2n], y1 = x[2n+1]) */
static inline DSPF_FAST void dsp_hiir_2x_up(dsp_hiir_2x_t *st, float x, float *y0, float *y1)
{
    const float c0 = 0.091994724f, c1 = 0.317108117f, c2 = 0.584460827f, c3 = 0.854180069f;
    float p0 = c0 * (x - st->a[1]) + st->a[0];
    float q0 = c1 * (x - st->b[1]) + st->b[0];
    float p1 = c2 * (p0 - st->a[2]) + st->a[1];
    float q1 = c3 * (q0 - st->b[2]) + st->b[1];
    st->a[0] = x; st->a[1] = p0; st->a[2] = p1;
    st->b[0] = x; st->b[1] = q0; st->b[2] = q1;
    *y0 = p1;
    *y1 = q1;
}

typedef struct {
    float x1, x2;
    float F2_1, F2_2;
} fm_adaa2_t;

static inline DSPF_FAST void fm_adaa2_init(fm_adaa2_t *st)
{
    st->x1 = st->x2 = st->F2_1 = st->F2_2 = 0.0f;
}

static inline DSPF_FAST float fm_sc_f(float x)
{
    if (x >= 1.5f) return 1.0f;
    if (x <= -1.5f) return -1.0f;
    return x * (1.0f - (4.0f / 27.0f) * x * x);
}

static inline DSPF_FAST float fm_sc_F1(float x)
{
    float ax = fm_fabsf(x);
    if (ax >= 1.5f) return ax - 0.5625f;
    {
        float x2 = x * x;
        return x2 * (0.5f - (1.0f / 27.0f) * x2);
    }
}

static inline DSPF_FAST float fm_sc_F2(float x)
{
    float ax = fm_fabsf(x);
    if (ax >= 1.5f) {
        float v = ax * (0.5f * ax - 0.5625f) + 0.225f;
        return x < 0.0f ? -v : v;
    }
    {
        float x2 = x * x;
        return x * x2 * ((1.0f / 6.0f) - (1.0f / 135.0f) * x2);
    }
}

/* 2nd-order ADAA C1 soft-saturator (unit small-signal gain, +-1 saturation at +-1.5, ChowDSP ADAA1/midpoint guard) */
static inline DSPF_FAST float fm_tanh_adaa2(float x, fm_adaa2_t *st)
{
    if (!(x <= 1e4f && x >= -1e4f))
        x = (x > 0.0f) ? 1e4f : ((x < 0.0f) ? -1e4f : 0.0f);
#if !defined(__PI32V2__)
    {
        double xd = (double)x;
        double x1 = (double)st->x1, x2 = (double)st->x2;
        double ax0 = xd < 0.0 ? -xd : xd;
        double ax1 = x1 < 0.0 ? -x1 : x1;
        double ax2 = x2 < 0.0 ? -x2 : x2;
        double F2_0 = (ax0 >= 1.5) ? ((xd < 0.0 ? -1.0 : 1.0) * (ax0 * (0.5 * ax0 - 0.5625) + 0.225))
                                   : (xd * xd * xd * ((1.0 / 6.0) - (1.0 / 135.0) * xd * xd));
        double F2_1 = (ax1 >= 1.5) ? ((x1 < 0.0 ? -1.0 : 1.0) * (ax1 * (0.5 * ax1 - 0.5625) + 0.225))
                                   : (x1 * x1 * x1 * ((1.0 / 6.0) - (1.0 / 135.0) * x1 * x1));
        double F2_2 = (ax2 >= 1.5) ? ((x2 < 0.0 ? -1.0 : 1.0) * (ax2 * (0.5 * ax2 - 0.5625) + 0.225))
                                   : (x2 * x2 * x2 * ((1.0 / 6.0) - (1.0 / 135.0) * x2 * x2));
        double d01 = xd - x1, d02 = xd - x2, d12 = x1 - x2;
        double ad01 = d01 < 0.0 ? -d01 : d01;
        double ad02 = d02 < 0.0 ? -d02 : d02;
        double ad12 = d12 < 0.0 ? -d12 : d12;
        double y;
        if (ad02 < 1e-2 || ad01 < 1e-2 || ad12 < 1e-2) {
            double m = (xd + x1 + x2) * (1.0 / 3.0);
            if (m >= 1.5) y = 1.0;
            else if (m <= -1.5) y = -1.0;
            else y = m * (1.0 - (4.0 / 27.0) * m * m);
        } else {
            double D01 = (F2_0 - F2_1) / d01;
            double D12 = (F2_1 - F2_2) / d12;
            y = 2.0 * (D01 - D12) / d02;
        }
        st->x2 = st->x1; st->x1 = x;
        st->F2_2 = st->F2_1; st->F2_1 = (float)F2_0;
        return (float)y;
    }
#else
    {
        float F2_0 = fm_sc_F2(x);
        float x1 = st->x1, x2 = st->x2;
        float d01 = x - x1, d02 = x - x2, d12 = x1 - x2;
        float y;
        if (fm_fabsf(d02) < 1e-2f || fm_fabsf(d01) < 1e-2f || fm_fabsf(d12) < 1e-2f) {
            float m = (x + x1 + x2) * (1.0f / 3.0f);
            y = fm_sc_f(m);
        } else {
            float D01 = (F2_0 - st->F2_1) / d01;
            float D12 = (st->F2_1 - st->F2_2) / d12;
            y = 2.0f * (D01 - D12) / d02;
        }
        st->x2 = x1; st->x1 = x;
        st->F2_2 = st->F2_1; st->F2_1 = F2_0;
        return y;
    }
#endif
}

static inline DSPF_FAST float fm_fold_f(float x)
{
    float t = x - 4.0f * fm_floorf((x + 1.0f) * 0.25f);
    return (t < 1.0f) ? t : (2.0f - t);
}

static inline DSPF_FAST float fm_fold_F1(float x)
{
    float t = x - 4.0f * fm_floorf((x + 1.0f) * 0.25f);
    if (t < 1.0f) return 0.5f * (t * t - 1.0f);
    {
        float u = t - 2.0f;
        return 0.5f * (1.0f - u * u);
    }
}

static inline DSPF_FAST float fm_fold_F2(float x)
{
    float t = x - 4.0f * fm_floorf((x + 1.0f) * 0.25f);
    if (t < 1.0f) return t * (t * t * (1.0f / 6.0f) - 0.5f);
    {
        float u = t - 2.0f;
        return u * (0.5f - u * u * (1.0f / 6.0f));
    }
}

/* 2nd-order ADAA periodic triangle wavefolder (thresholds +-1, period 4, ChowDSP ADAA1/midpoint guard) */
static inline DSPF_FAST float fm_fold_adaa2(float x, fm_adaa2_t *st)
{
    if (!(x <= 16384.0f && x >= -16384.0f))
        x = (x > 0.0f) ? 16384.0f : ((x < 0.0f) ? -16384.0f : 0.0f);
    {
        float F2_0 = fm_fold_F2(x);
        float x1 = st->x1, x2 = st->x2;
        float d01 = x - x1, d02 = x - x2, d12 = x1 - x2;
        float y;
        if (fm_fabsf(d02) < 3e-3f || fm_fabsf(d01) < 3e-3f || fm_fabsf(d12) < 3e-3f) {
            float a = 0.5f * (x + x1), b = 0.5f * (x1 + x2), dab = a - b;
            y = fm_fabsf(dab) < 1e-4f ? fm_fold_f(0.5f * (a + b)) : (fm_fold_F1(a) - fm_fold_F1(b)) / dab;
        } else {
            float D01 = (F2_0 - st->F2_1) / d01;
            float D12 = (st->F2_1 - st->F2_2) / d12;
            y = 2.0f * (D01 - D12) / d02;
        }
        st->x2 = x1; st->x1 = x;
        st->F2_2 = st->F2_1; st->F2_1 = F2_0;
        return y;
    }
}
#endif /* FELUCCA_FASTMATH_H */
