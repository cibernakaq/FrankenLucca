/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Portable 4-lane float32 SIMD & FTZ/DAZ abstraction for FrankenLucca Unleashed.
 *
 * Targets:
 *   - ARM64 NEON (Android arm64-v8a, Raspberry Pi 5 Cortex-A76, Linux aarch64)
 *   - x86 / x86_64 SSE2 (Windows / Linux host & DAW builds)
 *   - Portable scalar fallback (WebAssembly / debug / -DFL_SIMD_FORCE_SCALAR=1)
 *
 * Compiles cleanly as strict C11 and C++17 with zero platform-specific OS headers. */

#ifndef FL_SIMD_H
#define FL_SIMD_H

#include <math.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------- alignment & backend select --- */
#if defined(_MSC_VER)
#  define FL_ALIGN16 __declspec(align(16))
#  define FL_SIMD_INLINE static __forceinline
#elif defined(__GNUC__) || defined(__clang__)
#  define FL_ALIGN16 __attribute__((aligned(16)))
#  define FL_SIMD_INLINE static inline __attribute__((always_inline))
#else
#  define FL_ALIGN16 _Alignas(16)
#  define FL_SIMD_INLINE static inline
#endif

#if !defined(FL_SIMD_FORCE_SCALAR)
#  define FL_SIMD_FORCE_SCALAR 0
#endif

#if !FL_SIMD_FORCE_SCALAR && (defined(__ARM_NEON) || defined(__ARM_NEON__) || defined(__aarch64__))
#  if defined(__clang__) || defined(__GNUC__)
#    pragma push_macro("__attribute__")
#    undef __attribute__
#  endif
#  include <arm_neon.h>
#  if defined(__clang__) || defined(__GNUC__)
#    pragma pop_macro("__attribute__")
#  endif
#  define FL_SIMD_BACKEND_NEON   1
#  define FL_SIMD_BACKEND_SSE2   0
#  define FL_SIMD_BACKEND_SCALAR 0
typedef float32x4_t fl_f32x4_t;
#elif !FL_SIMD_FORCE_SCALAR && (defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2))
#  if defined(__clang__) || defined(__GNUC__)
#    pragma push_macro("__attribute__")
#    undef __attribute__
#  endif
#  include <emmintrin.h>
#  include <xmmintrin.h>
#  if defined(__clang__) || defined(__GNUC__)
#    pragma pop_macro("__attribute__")
#  endif
#  define FL_SIMD_BACKEND_NEON   0
#  define FL_SIMD_BACKEND_SSE2   1
#  define FL_SIMD_BACKEND_SCALAR 0
typedef __m128 fl_f32x4_t;
#else
#  define FL_SIMD_BACKEND_NEON   0
#  define FL_SIMD_BACKEND_SSE2   0
#  define FL_SIMD_BACKEND_SCALAR 1
typedef struct {
    float v[4];
} fl_f32x4_t;
#endif

FL_SIMD_INLINE const char *fl_simd_backend_name(void)
{
#if FL_SIMD_BACKEND_NEON
    return "ARM64-NEON";
#elif FL_SIMD_BACKEND_SSE2
    return "x86-SSE2";
#else
    return "scalar";
#endif
}

/* ----------------------------------------------------- load / store / set --- */
FL_SIMD_INLINE fl_f32x4_t fl_vsplat4(float x)
{
#if FL_SIMD_BACKEND_NEON
    return vdupq_n_f32(x);
#elif FL_SIMD_BACKEND_SSE2
    return _mm_set1_ps(x);
#else
    fl_f32x4_t r;
    r.v[0] = x; r.v[1] = x; r.v[2] = x; r.v[3] = x;
    return r;
#endif
}

FL_SIMD_INLINE fl_f32x4_t fl_vload4(const float *p)
{
#if FL_SIMD_BACKEND_NEON
    return vld1q_f32(p);
#elif FL_SIMD_BACKEND_SSE2
    return _mm_load_ps(p);
#else
    fl_f32x4_t r;
    r.v[0] = p[0]; r.v[1] = p[1]; r.v[2] = p[2]; r.v[3] = p[3];
    return r;
#endif
}

FL_SIMD_INLINE fl_f32x4_t fl_vloadu4(const float *p)
{
#if FL_SIMD_BACKEND_NEON
    return vld1q_f32(p);
#elif FL_SIMD_BACKEND_SSE2
    return _mm_loadu_ps(p);
#else
    fl_f32x4_t r;
    r.v[0] = p[0]; r.v[1] = p[1]; r.v[2] = p[2]; r.v[3] = p[3];
    return r;
#endif
}

FL_SIMD_INLINE void fl_vstore4(float *p, fl_f32x4_t a)
{
#if FL_SIMD_BACKEND_NEON
    vst1q_f32(p, a);
#elif FL_SIMD_BACKEND_SSE2
    _mm_store_ps(p, a);
#else
    p[0] = a.v[0]; p[1] = a.v[1]; p[2] = a.v[2]; p[3] = a.v[3];
#endif
}

FL_SIMD_INLINE void fl_vstoreu4(float *p, fl_f32x4_t a)
{
#if FL_SIMD_BACKEND_NEON
    vst1q_f32(p, a);
#elif FL_SIMD_BACKEND_SSE2
    _mm_storeu_ps(p, a);
#else
    p[0] = a.v[0]; p[1] = a.v[1]; p[2] = a.v[2]; p[3] = a.v[3];
#endif
}

/* ------------------------------------------------------------- arithmetic --- */
FL_SIMD_INLINE fl_f32x4_t fl_vadd4(fl_f32x4_t a, fl_f32x4_t b)
{
#if FL_SIMD_BACKEND_NEON
    return vaddq_f32(a, b);
#elif FL_SIMD_BACKEND_SSE2
    return _mm_add_ps(a, b);
#else
    fl_f32x4_t r;
    r.v[0] = a.v[0] + b.v[0]; r.v[1] = a.v[1] + b.v[1];
    r.v[2] = a.v[2] + b.v[2]; r.v[3] = a.v[3] + b.v[3];
    return r;
#endif
}

FL_SIMD_INLINE fl_f32x4_t fl_vsub4(fl_f32x4_t a, fl_f32x4_t b)
{
#if FL_SIMD_BACKEND_NEON
    return vsubq_f32(a, b);
#elif FL_SIMD_BACKEND_SSE2
    return _mm_sub_ps(a, b);
#else
    fl_f32x4_t r;
    r.v[0] = a.v[0] - b.v[0]; r.v[1] = a.v[1] - b.v[1];
    r.v[2] = a.v[2] - b.v[2]; r.v[3] = a.v[3] - b.v[3];
    return r;
#endif
}

FL_SIMD_INLINE fl_f32x4_t fl_vmul4(fl_f32x4_t a, fl_f32x4_t b)
{
#if FL_SIMD_BACKEND_NEON
    return vmulq_f32(a, b);
#elif FL_SIMD_BACKEND_SSE2
    return _mm_mul_ps(a, b);
#else
    fl_f32x4_t r;
    r.v[0] = a.v[0] * b.v[0]; r.v[1] = a.v[1] * b.v[1];
    r.v[2] = a.v[2] * b.v[2]; r.v[3] = a.v[3] * b.v[3];
    return r;
#endif
}

FL_SIMD_INLINE fl_f32x4_t fl_vdiv4(fl_f32x4_t a, fl_f32x4_t b)
{
#if FL_SIMD_BACKEND_NEON
#  if defined(__aarch64__)
    return vdivq_f32(a, b);
#  else
    float32x4_t est = vrecpeq_f32(b);
    est = vmulq_f32(vrecpsq_f32(b, est), est);
    est = vmulq_f32(vrecpsq_f32(b, est), est);
    return vmulq_f32(a, est);
#  endif
#elif FL_SIMD_BACKEND_SSE2
    return _mm_div_ps(a, b);
#else
    fl_f32x4_t r;
    r.v[0] = a.v[0] / b.v[0]; r.v[1] = a.v[1] / b.v[1];
    r.v[2] = a.v[2] / b.v[2]; r.v[3] = a.v[3] / b.v[3];
    return r;
#endif
}

/* Computes a * b + c */
FL_SIMD_INLINE fl_f32x4_t fl_vfma4(fl_f32x4_t a, fl_f32x4_t b, fl_f32x4_t c)
{
#if FL_SIMD_BACKEND_NEON
#  if defined(__aarch64__)
    return vfmaq_f32(c, a, b);
#  else
    return vmlaq_f32(c, a, b);
#  endif
#elif FL_SIMD_BACKEND_SSE2
    return _mm_add_ps(_mm_mul_ps(a, b), c);
#else
    fl_f32x4_t r;
    r.v[0] = a.v[0] * b.v[0] + c.v[0];
    r.v[1] = a.v[1] * b.v[1] + c.v[1];
    r.v[2] = a.v[2] * b.v[2] + c.v[2];
    r.v[3] = a.v[3] * b.v[3] + c.v[3];
    return r;
#endif
}

FL_SIMD_INLINE fl_f32x4_t fl_vmin4(fl_f32x4_t a, fl_f32x4_t b)
{
#if FL_SIMD_BACKEND_NEON
    return vminq_f32(a, b);
#elif FL_SIMD_BACKEND_SSE2
    return _mm_min_ps(a, b);
#else
    fl_f32x4_t r;
    r.v[0] = a.v[0] < b.v[0] ? a.v[0] : b.v[0];
    r.v[1] = a.v[1] < b.v[1] ? a.v[1] : b.v[1];
    r.v[2] = a.v[2] < b.v[2] ? a.v[2] : b.v[2];
    r.v[3] = a.v[3] < b.v[3] ? a.v[3] : b.v[3];
    return r;
#endif
}

FL_SIMD_INLINE fl_f32x4_t fl_vmax4(fl_f32x4_t a, fl_f32x4_t b)
{
#if FL_SIMD_BACKEND_NEON
    return vmaxq_f32(a, b);
#elif FL_SIMD_BACKEND_SSE2
    return _mm_max_ps(a, b);
#else
    fl_f32x4_t r;
    r.v[0] = a.v[0] > b.v[0] ? a.v[0] : b.v[0];
    r.v[1] = a.v[1] > b.v[1] ? a.v[1] : b.v[1];
    r.v[2] = a.v[2] > b.v[2] ? a.v[2] : b.v[2];
    r.v[3] = a.v[3] > b.v[3] ? a.v[3] : b.v[3];
    return r;
#endif
}

FL_SIMD_INLINE fl_f32x4_t fl_vclamp4(fl_f32x4_t x, fl_f32x4_t lo, fl_f32x4_t hi)
{
    return fl_vmin4(fl_vmax4(x, lo), hi);
}

FL_SIMD_INLINE fl_f32x4_t fl_vabs4(fl_f32x4_t a)
{
#if FL_SIMD_BACKEND_NEON
    return vabsq_f32(a);
#elif FL_SIMD_BACKEND_SSE2
    return _mm_andnot_ps(_mm_set1_ps(-0.0f), a);
#else
    fl_f32x4_t r;
    r.v[0] = fabsf(a.v[0]); r.v[1] = fabsf(a.v[1]);
    r.v[2] = fabsf(a.v[2]); r.v[3] = fabsf(a.v[3]);
    return r;
#endif
}

FL_SIMD_INLINE float fl_vhsum4(fl_f32x4_t a)
{
#if FL_SIMD_BACKEND_NEON
#  if defined(__aarch64__)
    return vaddvq_f32(a);
#  else
    float32x2_t pair = vadd_f32(vget_low_f32(a), vget_high_f32(a));
    return vget_lane_f32(vpadd_f32(pair, pair), 0);
#  endif
#elif FL_SIMD_BACKEND_SSE2
    __m128 shuf = _mm_shuffle_ps(a, a, _MM_SHUFFLE(2, 3, 0, 1));
    __m128 sums = _mm_add_ps(a, shuf);
    shuf = _mm_movehl_ps(shuf, sums);
    sums = _mm_add_ss(sums, shuf);
    return _mm_cvtss_f32(sums);
#else
    return (a.v[0] + a.v[1]) + (a.v[2] + a.v[3]);
#endif
}

/* Computes floor(x) for |x| < 2^31 */
FL_SIMD_INLINE fl_f32x4_t fl_vfloor4(fl_f32x4_t x)
{
#if FL_SIMD_BACKEND_NEON
#  if defined(__aarch64__)
    return vrndmq_f32(x);
#  else
    float32x4_t t = vcvtq_f32_s32(vcvtq_s32_f32(x));
    uint32x4_t mask = vcgtq_f32(t, x);
    return vsubq_f32(t, vbslq_f32(mask, vdupq_n_f32(1.0f), vdupq_n_f32(0.0f)));
#  endif
#elif FL_SIMD_BACKEND_SSE2
    __m128 t = _mm_cvtepi32_ps(_mm_cvttps_epi32(x));
    __m128 mask = _mm_cmpgt_ps(t, x);
    return _mm_sub_ps(t, _mm_and_ps(mask, _mm_set1_ps(1.0f)));
#else
    fl_f32x4_t r;
    r.v[0] = floorf(x.v[0]); r.v[1] = floorf(x.v[1]);
    r.v[2] = floorf(x.v[2]); r.v[3] = floorf(x.v[3]);
    return r;
#endif
}

/* Branchless select: (a > b) ? t_val : f_val */
FL_SIMD_INLINE fl_f32x4_t fl_vselect_gt4(fl_f32x4_t a, fl_f32x4_t b, fl_f32x4_t t_val, fl_f32x4_t f_val)
{
#if FL_SIMD_BACKEND_NEON
    return vbslq_f32(vcgtq_f32(a, b), t_val, f_val);
#elif FL_SIMD_BACKEND_SSE2
    __m128 m = _mm_cmpgt_ps(a, b);
    return _mm_or_ps(_mm_and_ps(m, t_val), _mm_andnot_ps(m, f_val));
#else
    fl_f32x4_t r;
    r.v[0] = a.v[0] > b.v[0] ? t_val.v[0] : f_val.v[0];
    r.v[1] = a.v[1] > b.v[1] ? t_val.v[1] : f_val.v[1];
    r.v[2] = a.v[2] > b.v[2] ? t_val.v[2] : f_val.v[2];
    r.v[3] = a.v[3] > b.v[3] ? t_val.v[3] : f_val.v[3];
    return r;
#endif
}

/* Branchless wrap to [0, 1) */
FL_SIMD_INLINE fl_f32x4_t fl_vwrap01_4(fl_f32x4_t x)
{
    fl_f32x4_t y = fl_vsub4(x, fl_vfloor4(x));
    return fl_vclamp4(y, fl_vsplat4(0.0f), fl_vsplat4(0.99999994f));
}

/* 4-lane sine of phase in turns (0..1 = one cycle); matches fm_sin_turns in dsp_float.h */
FL_SIMD_INLINE fl_f32x4_t fl_vsin_turns4(fl_f32x4_t ph)
{
    const fl_f32x4_t half = fl_vsplat4(0.5f);
    const fl_f32x4_t twopi = fl_vsplat4(6.28318530717959f);
    fl_f32x4_t x = fl_vmul4(fl_vsub4(ph, fl_vfloor4(fl_vadd4(ph, half))), twopi);
    fl_f32x4_t x2 = fl_vmul4(x, x);
    fl_f32x4_t p = fl_vsplat4(1.345176048e-10f);
    p = fl_vfma4(p, x2, fl_vsplat4(-2.467706523e-08f));
    p = fl_vfma4(p, x2, fl_vsplat4(2.752946668e-06f));
    p = fl_vfma4(p, x2, fl_vsplat4(-1.984015614e-04f));
    p = fl_vfma4(p, x2, fl_vsplat4(8.333310417e-03f));
    p = fl_vfma4(p, x2, fl_vsplat4(-1.666666459e-01f));
    p = fl_vfma4(p, x2, fl_vsplat4(9.999999946e-01f));
    return fl_vmul4(p, x);
}

/* 4-lane 2^x; matches fm_exp2f in dsp_float.h (rel error < 1e-6 on [-125, 126]) */
FL_SIMD_INLINE fl_f32x4_t fl_vexp2_4(fl_f32x4_t x)
{
    const fl_f32x4_t lo = fl_vsplat4(-126.0f);
    const fl_f32x4_t hi = fl_vsplat4(127.0f);
    fl_f32x4_t xc = fl_vclamp4(x, lo, hi);
    fl_f32x4_t fl = fl_vfloor4(fl_vadd4(xc, fl_vsplat4(0.5f)));
    fl_f32x4_t f = fl_vsub4(xc, fl);
    fl_f32x4_t p = fl_vsplat4(1.534580891e-04f);
    p = fl_vfma4(p, f, fl_vsplat4(1.339993158e-03f));
    p = fl_vfma4(p, f, fl_vsplat4(9.618488972e-03f));
    p = fl_vfma4(p, f, fl_vsplat4(5.550328776e-02f));
    p = fl_vfma4(p, f, fl_vsplat4(2.402264689e-01f));
    p = fl_vfma4(p, f, fl_vsplat4(6.931472057e-01f));
    p = fl_vfma4(p, f, fl_vsplat4(1.0f));
#if FL_SIMD_BACKEND_NEON
    int32x4_t n = vcvtq_s32_f32(fl);
    float32x4_t out = vreinterpretq_f32_s32(vaddq_s32(vreinterpretq_s32_f32(p), vshlq_n_s32(n, 23)));
    return vbslq_f32(vcltq_f32(x, lo), vdupq_n_f32(0.0f), out);
#elif FL_SIMD_BACKEND_SSE2
    __m128i n = _mm_cvttps_epi32(fl);
    __m128 out = _mm_castsi128_ps(_mm_add_epi32(_mm_castps_si128(p), _mm_slli_epi32(n, 23)));
    __m128 under = _mm_cmplt_ps(x, lo);
    return _mm_andnot_ps(under, out);
#else
    fl_f32x4_t r;
    for (int i = 0; i < 4; i++) {
        if (x.v[i] < -126.0f) {
            r.v[i] = 0.0f;
        } else {
            union { float f; uint32_t u; } u;
            u.f = p.v[i];
            u.u += (uint32_t)((int32_t)fl.v[i]) << 23;
            r.v[i] = u.f;
        }
    }
    return r;
#endif
}

/* 4-lane e^x; matches fm_expf in dsp_float.h using Cody-Waite reduction */
FL_SIMD_INLINE fl_f32x4_t fl_vexp_4(fl_f32x4_t x)
{
    const fl_f32x4_t lo = fl_vsplat4(-87.3f);
    const fl_f32x4_t hi = fl_vsplat4(88.7f);
    const fl_f32x4_t log2e = fl_vsplat4(1.44269504088896f);
    const fl_f32x4_t ln2_hi = fl_vsplat4(0.693145752f);
    const fl_f32x4_t ln2_lo = fl_vsplat4(1.42860677e-6f);
    fl_f32x4_t xc = fl_vclamp4(x, lo, hi);
    fl_f32x4_t n = fl_vfloor4(fl_vfma4(xc, log2e, fl_vsplat4(0.5f)));
    fl_f32x4_t red = fl_vsub4(fl_vsub4(xc, fl_vmul4(n, ln2_hi)), fl_vmul4(n, ln2_lo));
    fl_f32x4_t res = fl_vexp2_4(fl_vadd4(n, fl_vmul4(red, log2e)));
    return fl_vselect_gt4(lo, x, fl_vsplat4(0.0f), res);
}

/* 4-lane 1/sqrt(x) for x > 0 (rel error < 1e-5) */
FL_SIMD_INLINE fl_f32x4_t fl_vrsqrt4(fl_f32x4_t x)
{
#if FL_SIMD_BACKEND_NEON
    float32x4_t y = vrsqrteq_f32(x);
    y = vmulq_f32(y, vrsqrtsq_f32(vmulq_f32(x, y), y));
    y = vmulq_f32(y, vrsqrtsq_f32(vmulq_f32(x, y), y));
    return y;
#elif FL_SIMD_BACKEND_SSE2
    const __m128 half = _mm_set1_ps(0.5f);
    const __m128 one_half = _mm_set1_ps(1.5f);
    __m128 hx = _mm_mul_ps(x, half);
    __m128 y = _mm_rsqrt_ps(x);
    y = _mm_mul_ps(y, _mm_sub_ps(one_half, _mm_mul_ps(hx, _mm_mul_ps(y, y))));
    y = _mm_mul_ps(y, _mm_sub_ps(one_half, _mm_mul_ps(hx, _mm_mul_ps(y, y))));
    return y;
#else
    fl_f32x4_t r;
    r.v[0] = 1.0f / sqrtf(x.v[0]);
    r.v[1] = 1.0f / sqrtf(x.v[1]);
    r.v[2] = 1.0f / sqrtf(x.v[2]);
    r.v[3] = 1.0f / sqrtf(x.v[3]);
    return r;
#endif
}

/* Clamped [5/4] Pade rational tanh approximation: max error < 0.002 over [-4.5, 4.5], exact +-1 clamp outside. */
FL_SIMD_INLINE fl_f32x4_t fl_vfast_tanh4(fl_f32x4_t x)
{
    const fl_f32x4_t lo = fl_vsplat4(-4.5f);
    const fl_f32x4_t hi = fl_vsplat4(4.5f);
    const fl_f32x4_t c945 = fl_vsplat4(945.0f);
    const fl_f32x4_t c420 = fl_vsplat4(420.0f);
    const fl_f32x4_t c105 = fl_vsplat4(105.0f);
    const fl_f32x4_t c15 = fl_vsplat4(15.0f);
    fl_f32x4_t xc = fl_vclamp4(x, lo, hi);
    fl_f32x4_t x2 = fl_vmul4(xc, xc);
    fl_f32x4_t num = fl_vmul4(xc, fl_vfma4(x2, fl_vadd4(c105, x2), c945));
    fl_f32x4_t den = fl_vfma4(x2, fl_vfma4(c15, x2, c420), c945);
    return fl_vclamp4(fl_vdiv4(num, den), fl_vsplat4(-1.0f), fl_vsplat4(1.0f));
}

/* ------------------------------------------- FTZ / DAZ denormal guard --- */
typedef struct {
    uint64_t saved;
} fl_audio_ftz_state_t;

FL_SIMD_INLINE fl_audio_ftz_state_t fl_audio_ftz_enter(void)
{
    fl_audio_ftz_state_t st;
    st.saved = 0u;
#if defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
    uint64_t fpcr = 0u;
    __asm__ __volatile__("mrs %0, fpcr" : "=r"(fpcr));
    st.saved = fpcr;
    if ((fpcr & (1ull << 24)) == 0u) {
        uint64_t next = fpcr | (1ull << 24); /* FPCR.FZ = 1 */
        __asm__ __volatile__("msr fpcr, %0" : : "r"(next));
    }
#elif FL_SIMD_BACKEND_SSE2
    unsigned int mxcsr = _mm_getcsr();
    st.saved = (uint64_t)mxcsr;
    /* FTZ (bit 15 = 0x8000) | DAZ (bit 6 = 0x0040) */
    _mm_setcsr(mxcsr | 0x8040u);
#endif
    return st;
}

FL_SIMD_INLINE void fl_audio_ftz_leave(fl_audio_ftz_state_t st)
{
#if defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
    __asm__ __volatile__("msr fpcr, %0" : : "r"(st.saved));
#elif FL_SIMD_BACKEND_SSE2
    _mm_setcsr((unsigned int)st.saved);
#else
    (void)st;
#endif
}

#ifdef __cplusplus
}
#endif

#endif /* FL_SIMD_H */
