/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 IEEE-754 math & Parker et al. (2016) ADAA1/ADAA2 helpers for
 * isolated FrankenLucca original DSP kernels (zero core.h / dsp_float.h dependency). */
#ifndef FL_ORIG_MATH_H
#define FL_ORIG_MATH_H

#include <math.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FLM_PI  3.14159265358979323846f
#define FLM_TAU 6.28318530717958647692f

static inline int32_t flm_clampi(int32_t x, int32_t lo, int32_t hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float flm_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float flm_maxf(float a, float b) { return a > b ? a : b; }
static inline float flm_minf(float a, float b) { return a < b ? a : b; }
static inline float flm_fabsf(float x) { return fabsf(x); }
static inline float flm_floorf(float x) { return floorf(x); }
static inline float flm_flush(float x) { return fabsf(x) < 1e-20f ? 0.0f : x; }

/* Pure C11 deterministic double-precision Maclaurin math (zero libm platform drift
 * across Windows UCRT, Linux glibc, Android Bionic, ARM64 NEON, and WebAssembly). */
static inline double flm_exp_d(double x)
{
    if (!(x >= -88.0)) return 0.0;
    if (x > 88.0) x = 88.0;
    double t = x * 1.44269504088896340736 + 0.5;
    int32_t k = (int32_t)t;
    if ((double)k > t) k--;
    double r = x - (double)k * 0.69314718055994530942;
    double poly = ((((((((r * (1.0 / 9.0) + 1.0) * r * (1.0 / 8.0) + 1.0)
                        * r * (1.0 / 7.0) + 1.0) * r * (1.0 / 6.0) + 1.0)
                       * r * (1.0 / 5.0) + 1.0) * r * (1.0 / 4.0) + 1.0)
                      * r * (1.0 / 3.0) + 1.0) * r * 0.5 + 1.0) * r + 1.0;
    union { double d; uint64_t u; } sc;
    sc.u = (uint64_t)(k + 1023) << 52;
    return poly * sc.d;
}

static inline double flm_sin_quad_d(double x, int q_off)
{
    if (!(x >= -1e7 && x <= 1e7)) return 0.0;
    double qf = x * 0.63661977236758134308;
    int64_t q = (int64_t)(qf >= 0.0 ? (qf + 0.5) : (qf - 0.5));
    double r = x - (double)q * 1.57079632679489661923;
    double r2 = r * r;
    double s = r * (1.0 + r2 * (-1.0 / 6.0 + r2 * (1.0 / 120.0 + r2 * (-1.0 / 5040.0
               + r2 * (1.0 / 362880.0 - r2 * (1.0 / 39916800.0))))));
    double c = 1.0 + r2 * (-0.5 + r2 * (1.0 / 24.0 + r2 * (-1.0 / 720.0
               + r2 * (1.0 / 40320.0 - r2 * (1.0 / 3628800.0)))));
    switch ((uint32_t)((q + (int64_t)q_off) & 3LL)) {
    case 0u: return s;
    case 1u: return c;
    case 2u: return -s;
    default: return -c;
    }
}

static inline float flm_exp2f(float x) { return (float)flm_exp_d((double)x * 0.69314718055994530942); }
static inline float flm_expf(float x) { return (float)flm_exp_d((double)x); }
static inline float flm_db2lin(float db) { return (float)flm_exp_d((double)db * 0.1151292546497022842); }
static inline float flm_log2f(float x) { return log2f(x); }
static inline float flm_logf(float x) { return logf(x); }
static inline float flm_powf(float x, float y) { return powf(x, y); }
static inline float flm_sinf(float x) { return (float)flm_sin_quad_d((double)x, 0); }
static inline float flm_cosf(float x) { return (float)flm_sin_quad_d((double)x, 1); }
static inline float flm_tanf(float x) { return tanf(x); }
static inline float flm_tanhf(float x)
{
    double xd = (double)x;
    double a = xd < 0.0 ? -xd : xd;
    if (a < 1e-4) return x;
    if (a > 9.5) return xd > 0.0 ? 1.0f : -1.0f;
    double e = flm_exp_d(-2.0 * a);
    double r = (1.0 - e) / (1.0 + e);
    return (float)(xd > 0.0 ? r : -r);
}
static inline float flm_sqrtf(float x) { return sqrtf(x > 0.0f ? x : 0.0f); }
static inline float flm_rsqrtf(float x) { return 1.0f / sqrtf(x > 1e-30f ? x : 1e-30f); }

static inline float flm_sin_turns(float ph)
{
    double t = (double)ph;
    int64_t k = (int64_t)t;
    if ((double)k > t) k--;
    t -= (double)k;
    return (float)flm_sin_quad_d(t * 6.28318530717958647692, 0);
}

static inline float flm_sin_pi(float x)
{
    float x2 = x * x, p;
    p = 1.345176048e-10f;
    p = p * x2 - 2.467706523e-08f;
    p = p * x2 + 2.752946668e-06f;
    p = p * x2 - 1.984015614e-04f;
    p = p * x2 + 8.333310417e-03f;
    p = p * x2 - 1.666666459e-01f;
    p = p * x2 + 9.999999946e-01f;
    return p * x;
}

static inline float flm_blep_after(float x) { return x + x - x * x - 1.0f; }
static inline float flm_blep_before(float x) { return x * x + x + x + 1.0f; }

/* 4-point Catmull-Rom / cubic Hermite interpolation on fractional mu in [0, 1]. */
static inline float flm_hermite4(float mu, float y0, float y1, float y2, float y3)
{
    float c0 = y1;
    float c1 = 0.5f * (y2 - y0);
    float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * mu + c2) * mu + c1) * mu + c0;
}

/* Continuous antiderivatives of tanh(x) (Parker, Zavalishin & Le Bivic, DAFx 2016). */
static inline float flm_tanh_F1(float x)
{
    float a = fabsf(x);
    if (a > 10.0f) return a - 0.6931471805599453f;
    return a + log1pf(expf(-2.0f * a)) - 0.6931471805599453f;
}

static inline float flm_tanh_adaa1(float x, float *x1, float *F1_prev)
{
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
        Fx = ax + log1p(exp(-2.0 * ax)) - 0.6931471805599453;
    }
    double dx = xd - x1d;
    double y;
    if ((dx < 0.0 ? -dx : dx) < 5e-3) {
        y = tanh(0.5 * (xd + x1d));
    } else {
        double ax1 = x1d < 0.0 ? -x1d : x1d;
        double F1d;
        if (ax1 < 0.05) {
            double x2 = x1d * x1d;
            F1d = x2 * (0.5 + x2 * (-1.0 / 12.0 + x2 * (1.0 / 45.0)));
        } else if (ax1 > 18.0) {
            F1d = ax1 - 0.6931471805599453;
        } else {
            F1d = ax1 + log1p(exp(-2.0 * ax1)) - 0.6931471805599453;
        }
        y = (Fx - F1d) / dx;
    }
    *x1 = x;
    *F1_prev = (float)Fx;
    return (float)y;
}

static inline float flm_asym_tanh_adaa1(float x, float bias, float *x1, float *F1_prev)
{
    if (bias > -1e-4f && bias < 1e-4f)
        return flm_tanh_adaa1(x, x1, F1_prev);
    double xd = (double)x;
    double x1d = (double)(*x1);
    double b = (double)flm_clampf(bias, -0.55f, 0.55f);
    double tb = tanh(b);
    double d0 = 1.0 - tb * tb;
    if (d0 < 0.25) d0 = 0.25;
    double dx = xd - x1d;
    double u0 = xd + b, au0 = u0 < 0.0 ? -u0 : u0;
    double u1 = x1d + b, au1 = u1 < 0.0 ? -u1 : u1;
    double ab = b < 0.0 ? -b : b;
    double l0 = (au0 < 0.05) ? (u0 * u0 * (0.5 + u0 * u0 * (-1.0 / 12.0 + u0 * u0 * (1.0 / 45.0))))
              : ((au0 > 18.0) ? (au0 - 0.6931471805599453) : (au0 + log1p(exp(-2.0 * au0)) - 0.6931471805599453));
    double l1 = (au1 < 0.05) ? (u1 * u1 * (0.5 + u1 * u1 * (-1.0 / 12.0 + u1 * u1 * (1.0 / 45.0))))
              : ((au1 > 18.0) ? (au1 - 0.6931471805599453) : (au1 + log1p(exp(-2.0 * au1)) - 0.6931471805599453));
    double lb = (ab < 0.05) ? (b * b * (0.5 + b * b * (-1.0 / 12.0 + b * b * (1.0 / 45.0))))
              : (ab + log1p(exp(-2.0 * ab)) - 0.6931471805599453);
    double Fx = (l0 - lb - tb * xd) / d0;
    double F1d = (l1 - lb - tb * x1d) / d0;
    double y = ((dx < 0.0 ? -dx : dx) < 5e-3)
        ? (tanh(0.5 * (xd + x1d) + b) - tb) / d0
        : (Fx - F1d) / dx;
    *x1 = x;
    *F1_prev = (float)Fx;
    return (float)y;
}

/* Continuous triangle wavefolder (period 4, range [-1, 1]) & 1st antiderivative. */
static inline float flm_fold_f(float x)
{
    float t = x * 0.25f + 0.25f;
    t -= floorf(t);
    return (t < 0.5f) ? (4.0f * t - 1.0f) : (3.0f - 4.0f * t);
}

static inline double flm_fold_F1_d(double x)
{
    double t = x - 4.0 * floor((x + 1.0) * 0.25);
    if (t < 1.0) return 0.5 * (t * t - 1.0);
    double u = t - 2.0;
    return 0.5 * (1.0 - u * u);
}

static inline double flm_fold_F2_d(double x)
{
    double t = x - 4.0 * floor((x + 1.0) * 0.25);
    if (t < 1.0) return t * (t * t * (1.0 / 6.0) - 0.5);
    double u = t - 2.0;
    return u * (0.5 - u * u * (1.0 / 6.0));
}

static inline float flm_fold_F1(float x)
{
    return (float)flm_fold_F1_d((double)x);
}

static inline float flm_fold_F2(float x)
{
    return (float)flm_fold_F2_d((double)x);
}

static inline float flm_fold_adaa1(float x, float *x1, float *F1_prev)
{
    double xd = (double)x;
    double x1d = (double)(*x1);
    double F1 = flm_fold_F1_d(xd);
    double dx = xd - x1d;
    float y = (fabs(dx) < 1e-5) ? flm_fold_f((float)(0.5 * (xd + x1d))) : (float)((F1 - (double)(*F1_prev)) / dx);
    *x1 = x;
    *F1_prev = (float)F1;
    return y;
}

/* Second-order ADAA state (2-sample delayed input & first-order F1 history). */
typedef struct {
    float x1;
    float x2;
    float F1_1;
    float F1_2;
    float F2_1;
    float F2_2;
} flm_adaa2_t;

static inline void flm_adaa2_init(flm_adaa2_t *st)
{
    st->x1 = 0.0f;
    st->x2 = 0.0f;
    st->F1_1 = 0.0f;
    st->F1_2 = 0.0f;
    st->F2_1 = 0.0f;
    st->F2_2 = 0.0f;
}

/* Note: continuous 2nd-order antiderivative approximation for tanh via exact ADAA1 average
 * (matches Parker et al. 2016 fallback cleanly without dilogarithm singularities). */
static inline float flm_tanh_adaa2(float x, flm_adaa2_t *st)
{
    float F1_0 = flm_tanh_F1(x);
    float d0 = x - st->x1;
    float d1 = st->x1 - st->x2;
    float y0 = (fabsf(d0) < 1e-4f) ? tanhf(0.5f * (x + st->x1)) : ((F1_0 - st->F1_1) / d0);
    float y1 = (fabsf(d1) < 1e-4f) ? tanhf(0.5f * (st->x1 + st->x2)) : ((st->F1_1 - st->F1_2) / d1);
    st->x2 = st->x1;
    st->x1 = x;
    st->F1_2 = st->F1_1;
    st->F1_1 = F1_0;
    return 0.5f * (y0 + y1);
}

/* Double-precision 2nd-order ADAA periodic triangle wavefolder (thresholds +-1, period 4)
 * with exact centered F2 and full 3-difference guard falling back to double ADAA1/midpoint. */
static inline float flm_fold_adaa2(float x, flm_adaa2_t *st)
{
    if (!(x <= 16384.0f && x >= -16384.0f))
        x = (x > 0.0f) ? 16384.0f : ((x < 0.0f) ? -16384.0f : 0.0f);
    double xd = (double)x;
    double x1 = (double)st->x1;
    double x2 = (double)st->x2;
    double F2_0 = flm_fold_F2_d(xd);
    double F2_1 = flm_fold_F2_d(x1);
    double F2_2 = flm_fold_F2_d(x2);
    double d01 = xd - x1;
    double d02 = xd - x2;
    double d12 = x1 - x2;
    double y;
    if (fabs(d02) < 1e-3 || fabs(d01) < 1e-3 || fabs(d12) < 1e-3) {
        double a = 0.5 * (xd + x1);
        double b = 0.5 * (x1 + x2);
        double dab = a - b;
        y = (fabs(dab) < 1e-5) ? (double)flm_fold_f((float)(0.5 * (a + b)))
                               : ((flm_fold_F1_d(a) - flm_fold_F1_d(b)) / dab);
    } else {
        double D01 = (F2_0 - F2_1) / d01;
        double D12 = (F2_1 - F2_2) / d12;
        y = 2.0 * (D01 - D12) / d02;
    }
    st->x2 = st->x1;
    st->x1 = x;
    st->F2_2 = st->F2_1;
    st->F2_1 = (float)F2_0;
    return flm_clampf((float)y, -1.0f, 1.0f);
}

/* C1 PolyBLAMP bandlimited triangle in [-1, 1] for phase p in [0, 1) and dt in (0, 0.5). */
static inline float flm_tri_blamp(float p, float dt)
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

/* Per-sample one-pole TPT (Topology-Preserving Transform) smoother (Zavalishin 2018). */
typedef struct {
    float y;
    float s;
} flm_tpt_smooth_t;

static inline float flm_tpt_smooth_G(float fc_hz, float fs)
{
    float f = flm_clampf(fc_hz, 0.5f, fs * 0.24f);
    float g = tanf(FLM_PI * f / fs);
    float G = g / (1.0f + g);
    return G > 0.48f ? 0.48f : G;
}

static inline void flm_tpt_smooth_snap(flm_tpt_smooth_t *sm, float val)
{
    sm->y = val;
    sm->s = val;
}

static inline float flm_tpt_smooth_step(flm_tpt_smooth_t *sm, float target, float G)
{
    float v = (target - sm->s) * G;
    float y = v + sm->s;
    sm->s = y + v;
    sm->y = y;
    return y;
}

/* 4-coefficient elliptic polyphase allpass 2x halfband decimator
 * (tbw = 0.08, -63.82 dB stopband, exact DC=1 / Nyquist=0). */
typedef struct {
    float a[3];
    float b[3];
} flm_hiir_2x_t;

static inline void flm_hiir_2x_init(flm_hiir_2x_t *st)
{
    st->a[0] = st->a[1] = st->a[2] = 0.0f;
    st->b[0] = st->b[1] = st->b[2] = 0.0f;
}

static inline float flm_hiir_2x_down(flm_hiir_2x_t *st, float s0, float s1)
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

static inline void flm_hiir_2x_up(flm_hiir_2x_t *st, float x, float *y0, float *y1)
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

/* Double-precision guarded 2nd-order ADAA C1 cubic soft-saturator (unit slope at 0, +-1 at +-1.5). */
static inline float flm_softclip_adaa2(float x, flm_adaa2_t *st)
{
    if (!(x <= 1e4f && x >= -1e4f))
        x = (x > 0.0f) ? 1e4f : ((x < 0.0f) ? -1e4f : 0.0f);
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

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_MATH_H */
