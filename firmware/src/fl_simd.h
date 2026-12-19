/* SPDX-License-Identifier: GPL-3.0-only */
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
#  include <arm_neon.h>
#  define FL_SIMD_BACKEND_NEON   1
#  define FL_SIMD_BACKEND_SSE2   0
#  define FL_SIMD_BACKEND_SCALAR 0
typedef float32x4_t fl_f32x4_t;
#elif !FL_SIMD_FORCE_SCALAR && (defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2))
#  include <emmintrin.h>
#  include <xmmintrin.h>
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
