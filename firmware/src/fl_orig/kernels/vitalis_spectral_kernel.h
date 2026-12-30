/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #61 VITALIS
 * Radix-2 256-pt real / 128-pt complex IFFT & DFT, 8 spectral morph modes + PADsynth,
 * 8 time-domain wave warps (PolyBLEP / PolyBLAMP), dual-warp chaining, optional 2x
 * elliptic halfband decimation, nonlinear-damped ZDF SVF, and ADAA1 stereo voice render.
 * Zero dependency on any host shell; zero mutable static globals. */
#ifndef FL_ORIG_VITALIS_SPECTRAL_KERNEL_H
#define FL_ORIG_VITALIS_SPECTRAL_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_VTL_WT_N       256u
#define FL_VTL_FFT_M      128u
#define FL_VTL_HARM       64u
#define FL_VTL_UNISON_MAX 8u

enum {
    FL_VTL_SPCT_NONE = 0,
    FL_VTL_SPCT_VOCODE,
    FL_VTL_SPCT_FORMNT,
    FL_VTL_SPCT_HARM,
    FL_VTL_SPCT_INHARM,
    FL_VTL_SPCT_SMEAR,
    FL_VTL_SPCT_PHASE,
    FL_VTL_SPCT_SHEPRD,
    FL_VTL_SPCT_PADSNT,
    FL_VTL_SPCT_N
};

enum {
    FL_VTL_WARP_NONE = 0,
    FL_VTL_WARP_SYNC,
    FL_VTL_WARP_FM_SLF,
    FL_VTL_WARP_BEND,
    FL_VTL_WARP_SQUEEZ,
    FL_VTL_WARP_PWM,
    FL_VTL_WARP_QUANT,
    FL_VTL_WARP_FM_OSC,
    FL_VTL_WARP_RM_OSC,
    FL_VTL_WARP_N
};

enum {
    FL_VTL_MOD_OFF = 0,
    FL_VTL_MOD_FM_OSC,
    FL_VTL_MOD_RM_OSC,
    FL_VTL_MOD_N
};

enum {
    FL_VTL_D2_OFF = 0,
    FL_VTL_D2_LAYER,
    FL_VTL_D2_MORPH,
    FL_VTL_D2_SUB,
    FL_VTL_D2_N
};

static const float FL_VTL_TWID_COS[128] = {
    1.00000000f, 0.99969882f, 0.99879546f, 0.99729046f, 0.99518473f, 0.99247953f, 0.98917651f, 0.98527764f,
    0.98078528f, 0.97570213f, 0.97003125f, 0.96377607f, 0.95694034f, 0.94952818f, 0.94154407f, 0.93299280f,
    0.92387953f, 0.91420976f, 0.90398929f, 0.89322430f, 0.88192126f, 0.87008699f, 0.85772861f, 0.84485357f,
    0.83146961f, 0.81758481f, 0.80320753f, 0.78834643f, 0.77301045f, 0.75720885f, 0.74095113f, 0.72424708f,
    0.70710678f, 0.68954054f, 0.67155895f, 0.65317284f, 0.63439328f, 0.61523159f, 0.59569930f, 0.57580819f,
    0.55557023f, 0.53499762f, 0.51410274f, 0.49289819f, 0.47139674f, 0.44961133f, 0.42755509f, 0.40524131f,
    0.38268343f, 0.35989504f, 0.33688985f, 0.31368174f, 0.29028468f, 0.26671276f, 0.24298018f, 0.21910124f,
    0.19509032f, 0.17096189f, 0.14673047f, 0.12241068f, 0.09801714f, 0.07356456f, 0.04906767f, 0.02454123f,
    0.00000000f, -0.02454123f, -0.04906767f, -0.07356456f, -0.09801714f, -0.12241068f, -0.14673047f, -0.17096189f,
    -0.19509032f, -0.21910124f, -0.24298018f, -0.26671276f, -0.29028468f, -0.31368174f, -0.33688985f, -0.35989504f,
    -0.38268343f, -0.40524131f, -0.42755509f, -0.44961133f, -0.47139674f, -0.49289819f, -0.51410274f, -0.53499762f,
    -0.55557023f, -0.57580819f, -0.59569930f, -0.61523159f, -0.63439328f, -0.65317284f, -0.67155895f, -0.68954054f,
    -0.70710678f, -0.72424708f, -0.74095113f, -0.75720885f, -0.77301045f, -0.78834643f, -0.80320753f, -0.81758481f,
    -0.83146961f, -0.84485357f, -0.85772861f, -0.87008699f, -0.88192126f, -0.89322430f, -0.90398929f, -0.91420976f,
    -0.92387953f, -0.93299280f, -0.94154407f, -0.94952818f, -0.95694034f, -0.96377607f, -0.97003125f, -0.97570213f,
    -0.98078528f, -0.98527764f, -0.98917651f, -0.99247953f, -0.99518473f, -0.99729046f, -0.99879546f, -0.99969882f,
};

static const float FL_VTL_TWID_SIN[128] = {
    0.00000000f, 0.02454123f, 0.04906767f, 0.07356456f, 0.09801714f, 0.12241068f, 0.14673047f, 0.17096189f,
    0.19509032f, 0.21910124f, 0.24298018f, 0.26671276f, 0.29028468f, 0.31368174f, 0.33688985f, 0.35989504f,
    0.38268343f, 0.40524131f, 0.42755509f, 0.44961133f, 0.47139674f, 0.49289819f, 0.51410274f, 0.53499762f,
    0.55557023f, 0.57580819f, 0.59569930f, 0.61523159f, 0.63439328f, 0.65317284f, 0.67155895f, 0.68954054f,
    0.70710678f, 0.72424708f, 0.74095113f, 0.75720885f, 0.77301045f, 0.78834643f, 0.80320753f, 0.81758481f,
    0.83146961f, 0.84485357f, 0.85772861f, 0.87008699f, 0.88192126f, 0.89322430f, 0.90398929f, 0.91420976f,
    0.92387953f, 0.93299280f, 0.94154407f, 0.94952818f, 0.95694034f, 0.96377607f, 0.97003125f, 0.97570213f,
    0.98078528f, 0.98527764f, 0.98917651f, 0.99247953f, 0.99518473f, 0.99729046f, 0.99879546f, 0.99969882f,
    1.00000000f, 0.99969882f, 0.99879546f, 0.99729046f, 0.99518473f, 0.99247953f, 0.98917651f, 0.98527764f,
    0.98078528f, 0.97570213f, 0.97003125f, 0.96377607f, 0.95694034f, 0.94952818f, 0.94154407f, 0.93299280f,
    0.92387953f, 0.91420976f, 0.90398929f, 0.89322430f, 0.88192126f, 0.87008699f, 0.85772861f, 0.84485357f,
    0.83146961f, 0.81758481f, 0.80320753f, 0.78834643f, 0.77301045f, 0.75720885f, 0.74095113f, 0.72424708f,
    0.70710678f, 0.68954054f, 0.67155895f, 0.65317284f, 0.63439328f, 0.61523159f, 0.59569930f, 0.57580819f,
    0.55557023f, 0.53499762f, 0.51410274f, 0.49289819f, 0.47139674f, 0.44961133f, 0.42755509f, 0.40524131f,
    0.38268343f, 0.35989504f, 0.33688985f, 0.31368174f, 0.29028468f, 0.26671276f, 0.24298018f, 0.21910124f,
    0.19509032f, 0.17096189f, 0.14673047f, 0.12241068f, 0.09801714f, 0.07356456f, 0.04906767f, 0.02454123f,
};

static const uint8_t FL_VTL_BITREV7[128] = {
      0u,  64u,  32u,  96u,  16u,  80u,  48u, 112u,   8u,  72u,  40u, 104u,  24u,  88u,  56u, 120u,
      4u,  68u,  36u, 100u,  20u,  84u,  52u, 116u,  12u,  76u,  44u, 108u,  28u,  92u,  60u, 124u,
      2u,  66u,  34u,  98u,  18u,  82u,  50u, 114u,  10u,  74u,  42u, 106u,  26u,  90u,  58u, 122u,
      6u,  70u,  38u, 102u,  22u,  86u,  54u, 118u,  14u,  78u,  46u, 110u,  30u,  94u,  62u, 126u,
      1u,  65u,  33u,  97u,  17u,  81u,  49u, 113u,   9u,  73u,  41u, 105u,  25u,  89u,  57u, 121u,
      5u,  69u,  37u, 101u,  21u,  85u,  53u, 117u,  13u,  77u,  45u, 109u,  29u,  93u,  61u, 125u,
      3u,  67u,  35u,  99u,  19u,  83u,  51u, 115u,  11u,  75u,  43u, 107u,  27u,  91u,  59u, 123u,
      7u,  71u,  39u, 103u,  23u,  87u,  55u, 119u,  15u,  79u,  47u, 111u,  31u,  95u,  63u, 127u,
};

static inline float fl_vtl_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float fl_vtl_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return flm_flush(x);
}

static inline float fl_vtl_wrap01(float p)
{
    return p - flm_floorf(p);
}

static inline float fl_vtl_u16_01(uint16_t v) { return (float)v * (1.0f / 65535.0f); }

static inline uint16_t fl_vtl_01_u16(float x)
{
    if (x <= 0.0f) return 0u;
    if (x >= 1.0f) return 65535u;
    return (uint16_t)(x * 65535.0f + 0.5f);
}

static inline float fl_vtl_u16_agc(uint16_t v) { return (float)v * (1.0f / 2048.0f); }

static inline uint16_t fl_vtl_agc_u16(float x)
{
    if (x < 0.5f) x = 0.5f;
    else if (x > 15.0f) x = 15.0f;
    return (uint16_t)(x * 2048.0f + 0.5f);
}

static inline float fl_vtl_catmull(float p0, float p1, float p2, float p3, float t)
{
    float t2 = t * t;
    float t3 = t2 * t;
    return 0.5f * ((2.0f * p1) +
                   (-p0 + p2) * t +
                   (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                   (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

/* Fast 256-point Real IFFT computed via 128-point Complex IFFT.
 * spec_re[0..127], spec_im[0..127] hold harmonics 0..127 (bin 0 is DC=0).
 * Produces out[n] = sum_{k=1..127} (spec_re[k]*cos(2*pi*k*n/256) - spec_im[k]*sin(2*pi*k*n/256)). */
static inline void fl_vitalis_ifft256(const float *spec_re, const float *spec_im, float *out)
{
    float zr[FL_VTL_FFT_M];
    float zi[FL_VTL_FFT_M];
    uint32_t k, i, half, step, j;

    zr[0] = 0.0f;
    zi[0] = 0.0f;
    for (k = 1u; k < FL_VTL_FFT_M; k++) {
        uint32_t mk = FL_VTL_FFT_M - k;
        float ar = spec_re[k], ai = spec_im[k];
        float br = spec_re[mk], bi = -spec_im[mk];
        float er = 0.5f * (ar + br);
        float ei = 0.5f * (ai + bi);
        float dr = 0.5f * (ar - br);
        float di = 0.5f * (ai - bi);
        float c = FL_VTL_TWID_COS[k];
        float s = FL_VTL_TWID_SIN[k];
        zr[k] = er + (-s * dr - c * di);
        zi[k] = ei + (c * dr - s * di);
    }

    float br_r[FL_VTL_FFT_M];
    float br_i[FL_VTL_FFT_M];
    for (i = 0u; i < FL_VTL_FFT_M; i++) {
        uint32_t rev = FL_VTL_BITREV7[i];
        br_r[rev] = zr[i];
        br_i[rev] = zi[i];
    }

    half = 1u;
    while (half < FL_VTL_FFT_M) {
        step = half << 1;
        uint32_t tw_stride = FL_VTL_WT_N / step;
        for (k = 0u; k < FL_VTL_FFT_M; k += step) {
            for (j = 0u; j < half; j++) {
                uint32_t tw_idx = j * tw_stride;
                float wr = FL_VTL_TWID_COS[tw_idx];
                float wi = FL_VTL_TWID_SIN[tw_idx];
                uint32_t i0 = k + j;
                uint32_t i1 = i0 + half;
                float tr = wr * br_r[i1] - wi * br_i[i1];
                float ti = wr * br_i[i1] + wi * br_r[i1];
                br_r[i1] = br_r[i0] - tr;
                br_i[i1] = br_i[i0] - ti;
                br_r[i0] = br_r[i0] + tr;
                br_i[i0] = br_i[i0] + ti;
            }
        }
        half = step;
    }

    for (i = 0u; i < FL_VTL_FFT_M; i++) {
        out[2u * i]      = br_r[i];
        out[2u * i + 1u] = br_i[i];
    }
}

/* Exact inverse of fl_vitalis_ifft256 for harmonics 1..64. */
static inline void fl_vitalis_fft256(const float *in_wt, float *out_re64, float *out_im64)
{
    uint32_t k, n;
    const float inv128 = 1.0f / 128.0f;
    for (k = 0u; k < FL_VTL_HARM; k++) {
        uint32_t h = k + 1u;
        float sr = 0.0f, si = 0.0f;
        for (n = 0u; n < FL_VTL_WT_N; n++) {
            uint32_t idx = (h * n) & 255u;
            float c = (idx < 128u) ? FL_VTL_TWID_COS[idx] : -FL_VTL_TWID_COS[idx - 128u];
            float s = (idx < 128u) ? FL_VTL_TWID_SIN[idx] : -FL_VTL_TWID_SIN[idx - 128u];
            float x = in_wt[n];
            sr += x * c;
            si -= x * s;
        }
        out_re64[k] = fl_vtl_flushf(sr * inv128);
        out_im64[k] = fl_vtl_flushf(si * inv128);
    }
}

/* Interpolate 64 harmonic (re, im) pairs across a contiguous Q14 bank of total_frames keyframes. */
static inline void fl_vtl_eval_bank_q14(
    const int16_t *bank_q14, uint32_t total_frames, float frame01, int smooth_cubic,
    float out_re[FL_VTL_HARM + 1u], float out_im[FL_VTL_HARM + 1u])
{
    const float inv_q14 = 1.0f / 16384.0f;
    uint32_t max_idx = (total_frames > 1u) ? (total_frames - 1u) : 0u;
    float pos = fl_vtl_clampf(frame01, 0.0f, 1.0f) * (float)max_idx;
    uint32_t idx0 = (uint32_t)pos;
    if (total_frames > 1u && idx0 > max_idx - 1u)
        idx0 = max_idx - 1u;
    uint32_t idx1 = (idx0 + 1u <= max_idx) ? (idx0 + 1u) : idx0;
    float frac = pos - (float)idx0;
    const uint32_t stride = FL_VTL_HARM * 2u;
    uint32_t h;

    out_re[0] = 0.0f;
    out_im[0] = 0.0f;
    if (smooth_cubic) {
        uint32_t im1 = (idx0 > 0u) ? (idx0 - 1u) : 0u;
        uint32_t ip2 = (idx0 + 2u <= max_idx) ? (idx0 + 2u) : max_idx;
        const int16_t *fm1 = bank_q14 + im1 * stride;
        const int16_t *f0  = bank_q14 + idx0 * stride;
        const int16_t *f1  = bank_q14 + idx1 * stride;
        const int16_t *fp2 = bank_q14 + ip2 * stride;
        for (h = 0u; h < FL_VTL_HARM; h++) {
            uint32_t o = h << 1;
            out_re[h + 1u] = fl_vtl_catmull(
                (float)fm1[o], (float)f0[o], (float)f1[o], (float)fp2[o], frac) * inv_q14;
            out_im[h + 1u] = fl_vtl_catmull(
                (float)fm1[o + 1u], (float)f0[o + 1u], (float)f1[o + 1u], (float)fp2[o + 1u], frac) * inv_q14;
        }
        return;
    }
    {
        const int16_t *f0 = bank_q14 + idx0 * stride;
        const int16_t *f1 = bank_q14 + idx1 * stride;
        for (h = 0u; h < FL_VTL_HARM; h++) {
            uint32_t o = h << 1;
            float r0 = (float)f0[o];
            float i0 = (float)f0[o + 1u];
            float r1 = (float)f1[o];
            float i1 = (float)f1[o + 1u];
            out_re[h + 1u] = (r0 + frac * (r1 - r0)) * inv_q14;
            out_im[h + 1u] = (i0 + frac * (i1 - i0)) * inv_q14;
        }
    }
}

/* Apply one of 8 spectral morph modes + PADsynth (indices 1..127), band-limited to max_h. */
static inline void fl_vitalis_spectral_morph(
    uint32_t spct_m, float amt, uint32_t max_h,
    const float in_re[FL_VTL_HARM + 1u], const float in_im[FL_VTL_HARM + 1u],
    float out_re[FL_VTL_FFT_M], float out_im[FL_VTL_FFT_M])
{
    float in_mag[FL_VTL_HARM + 1u];
    float in_e = 0.0f;
    uint32_t k;

    amt = fl_vtl_clampf(amt, 0.0f, 1.0f);
    if (max_h < 1u) max_h = 1u;
    if (max_h >= FL_VTL_FFT_M) max_h = FL_VTL_FFT_M - 1u;

    for (k = 0u; k < FL_VTL_FFT_M; k++) {
        out_re[k] = 0.0f;
        out_im[k] = 0.0f;
    }
    in_mag[0] = 0.0f;
    for (k = 1u; k <= FL_VTL_HARM; k++) {
        float p2 = in_re[k] * in_re[k] + in_im[k] * in_im[k];
        in_mag[k] = flm_sqrtf(p2);
        if (k <= max_h)
            in_e += p2;
    }

    if (spct_m == FL_VTL_SPCT_NONE || amt < 1e-4f) {
        uint32_t lim = max_h < FL_VTL_HARM ? max_h : FL_VTL_HARM;
        for (k = 1u; k <= lim; k++) {
            out_re[k] = in_re[k];
            out_im[k] = in_im[k];
        }
        return;
    }

    switch (spct_m) {
    case FL_VTL_SPCT_VOCODE: {
        float shift = amt * 10.0f;
        for (k = 1u; k <= FL_VTL_HARM; k++) {
            float src = (float)k - shift * 0.65f;
            if (src < 1.0f) src = 1.0f + flm_fabsf(1.0f - src) * 0.5f;
            if (src > (float)FL_VTL_HARM) src = (float)FL_VTL_HARM;
            uint32_t s0 = (uint32_t)src;
            uint32_t s1 = s0 < FL_VTL_HARM ? s0 + 1u : FL_VTL_HARM;
            float sf = src - (float)s0;
            float sh_mag = in_mag[s0] + sf * (in_mag[s1] - in_mag[s0]);
            float eo = (k & 1u) ? (1.0f - 0.64f * amt) : (1.0f + 0.56f * amt);
            float band = (1.0f - 0.45f * amt) + 0.45f * amt * (0.5f + 0.5f * flm_cosf((float)k * (0.85f + 0.90f * amt)));
            float t_mag = ((1.0f - amt) * in_mag[k] + amt * sh_mag) * eo * band;
            if (in_mag[k] > 1e-6f) {
                float sc = t_mag / in_mag[k];
                out_re[k] = in_re[k] * sc;
                out_im[k] = in_im[k] * sc;
            } else {
                out_re[k] = t_mag * flm_cosf(0.41f * (float)k);
                out_im[k] = t_mag * flm_sinf(0.41f * (float)k);
            }
        }
        break;
    }
    case FL_VTL_SPCT_FORMNT: {
        float scale = flm_exp2f(amt * 2.1f);
        uint32_t lim = max_h < 96u ? max_h : 96u;
        for (k = 1u; k <= lim; k++) {
            float src = (float)k / scale;
            float env_m = 0.0f;
            if (src < 1.0f) {
                env_m = in_mag[1] * (0.35f + 0.65f * src);
            } else if (src < (float)FL_VTL_HARM) {
                uint32_t s0 = (uint32_t)src;
                float sf = src - (float)s0;
                env_m = in_mag[s0] + sf * (in_mag[s0 + 1u] - in_mag[s0]);
            }
            if (k <= FL_VTL_HARM && in_mag[k] > 1e-6f) {
                float sc = env_m / in_mag[k];
                out_re[k] = in_re[k] * sc;
                out_im[k] = in_im[k] * sc;
            } else {
                out_re[k] = env_m * flm_cosf(-0.35f * (float)k);
                out_im[k] = env_m * flm_sinf(-0.35f * (float)k);
            }
        }
        break;
    }
    case FL_VTL_SPCT_HARM: {
        float stretch = 1.0f + 2.0f * amt;
        for (k = 1u; k <= FL_VTL_HARM; k++) {
            float dest = 1.0f + (float)(k - 1u) * stretch;
            uint32_t d0 = (uint32_t)dest;
            float df = dest - (float)d0;
            if (d0 >= 1u && d0 < FL_VTL_FFT_M) {
                out_re[d0] += in_re[k] * (1.0f - df);
                out_im[d0] += in_im[k] * (1.0f - df);
            }
            if (d0 + 1u >= 1u && d0 + 1u < FL_VTL_FFT_M) {
                out_re[d0 + 1u] += in_re[k] * df;
                out_im[d0 + 1u] += in_im[k] * df;
            }
        }
        break;
    }
    case FL_VTL_SPCT_INHARM: {
        float stiff = 0.022f * amt;
        for (k = 1u; k <= FL_VTL_HARM; k++) {
            float dest = (float)k * (1.0f + stiff * (float)(k - 1u));
            uint32_t d0 = (uint32_t)dest;
            float df = dest - (float)d0;
            float rot = df * 0.70f * FLM_PI;
            float cr = flm_cosf(rot);
            float sr = flm_sinf(rot);
            float rr = in_re[k] * cr - in_im[k] * sr;
            float ri = in_re[k] * sr + in_im[k] * cr;
            if (d0 >= 1u && d0 < FL_VTL_FFT_M) {
                out_re[d0] += rr * (1.0f - df);
                out_im[d0] += ri * (1.0f - df);
            }
            if (d0 + 1u >= 1u && d0 + 1u < FL_VTL_FFT_M) {
                out_re[d0 + 1u] += rr * df;
                out_im[d0 + 1u] += ri * df;
            }
        }
        break;
    }
    case FL_VTL_SPCT_SMEAR: {
        float tmp[FL_VTL_HARM + 1u];
        float sm_mag[FL_VTL_HARM + 1u];
        float alpha = amt * 0.86f;
        float s = 0.0f;
        for (k = 1u; k <= FL_VTL_HARM; k++) {
            s = (1.0f - alpha) * in_mag[k] + alpha * s;
            tmp[k] = s;
        }
        s = 0.0f;
        for (k = FL_VTL_HARM; k >= 1u; k--) {
            s = (1.0f - alpha) * tmp[k] + alpha * s;
            sm_mag[k] = s;
        }
        for (k = 1u; k <= FL_VTL_HARM; k++) {
            if (in_mag[k] > 1e-5f) {
                float sc = sm_mag[k] / in_mag[k];
                float rot = amt * 0.28f * (float)k;
                float cr = flm_cosf(rot), sr = flm_sinf(rot);
                float rr = in_re[k] * cr - in_im[k] * sr;
                float ri = in_re[k] * sr + in_im[k] * cr;
                out_re[k] = rr * sc;
                out_im[k] = ri * sc;
            } else {
                out_re[k] = sm_mag[k] * flm_cosf(0.73f * (float)k);
                out_im[k] = sm_mag[k] * flm_sinf(0.73f * (float)k);
            }
        }
        break;
    }
    case FL_VTL_SPCT_PHASE: {
        uint32_t lim = max_h < FL_VTL_HARM ? max_h : FL_VTL_HARM;
        for (k = 1u; k <= lim; k++) {
            float theta = amt * (3.8f * FLM_TAU * flm_log2f((float)k) + 0.14f * (float)(k * k));
            float c = flm_cosf(theta);
            float s = flm_sinf(theta);
            out_re[k] = in_re[k] * c - in_im[k] * s;
            out_im[k] = in_re[k] * s + in_im[k] * c;
        }
        return; /* Phase dispersion preserves exact harmonic magnitudes without renormalization */
    }
    case FL_VTL_SPCT_SHEPRD: {
        float w_dn = flm_cosf(amt * (0.5f * FLM_PI));
        float w_up = flm_sinf(amt * (0.5f * FLM_PI));
        for (k = 1u; k <= FL_VTL_HARM; k++) {
            out_re[k] += w_dn * in_re[k];
            out_im[k] += w_dn * in_im[k];
            if ((k << 1) < FL_VTL_FFT_M) {
                out_re[k << 1] += w_up * in_re[k];
                out_im[k << 1] += w_up * in_im[k];
            }
            if (k >= 2u && (k & 1u) == 0u) {
                float bell = 0.5f + 0.5f * flm_sinf(FLM_PI * (float)k * (1.0f / 64.0f));
                uint32_t kd = k >> 1;
                out_re[kd] += 0.42f * w_up * bell * in_re[k];
                out_im[kd] += 0.42f * w_up * bell * in_im[k];
            }
        }
        break;
    }
    case FL_VTL_SPCT_PADSNT: {
        /* Nasca Octavian Paul PADsynth Gaussian-spread harmonic synthesis */
        float bw = 0.50f + 2.80f * amt;
        float inv_2bw2 = 1.0f / (2.0f * bw * bw);
        int32_t rad = (int32_t)(bw * 2.5f) + 1;
        if (rad > 8) rad = 8;
        for (k = 1u; k <= FL_VTL_HARM; k++) {
            float mag = in_mag[k];
            if (mag < 1e-6f) continue;
            float w_sum = 0.0f;
            int32_t db;
            for (db = -rad; db <= rad; db++) {
                int32_t bi = (int32_t)k + db;
                if (bi >= 1 && (uint32_t)bi <= max_h) {
                    float d = (float)db;
                    w_sum += flm_expf(-(d * d) * inv_2bw2);
                }
            }
            if (w_sum < 1e-6f) continue;
            float scale = mag / w_sum;
            for (db = -rad; db <= rad; db++) {
                int32_t bi = (int32_t)k + db;
                if (bi >= 1 && (uint32_t)bi <= max_h) {
                    uint32_t b = (uint32_t)bi;
                    float d = (float)db;
                    float a = scale * flm_expf(-(d * d) * inv_2bw2);
                    uint32_t h = (b * 2654435761u) ^ (k * 2246822519u);
                    float ph = (float)(h & 0xFFFFu) * (FLM_TAU / 65536.0f);
                    out_re[b] += a * flm_cosf(ph);
                    out_im[b] += a * flm_sinf(ph);
                }
            }
        }
        break;
    }
    default:
        break;
    }

    /* Strict Nyquist band-limit + energy normalization */
    float out_e = 0.0f;
    for (k = max_h + 1u; k < FL_VTL_FFT_M; k++) {
        out_re[k] = 0.0f;
        out_im[k] = 0.0f;
    }
    for (k = 1u; k <= max_h; k++)
        out_e += out_re[k] * out_re[k] + out_im[k] * out_im[k];

    if (out_e > 1e-9f && in_e > 1e-9f) {
        float norm = flm_sqrtf(in_e / out_e);
        norm = fl_vtl_clampf(norm, 0.45f, 1.90f);
        for (k = 1u; k <= max_h; k++) {
            out_re[k] *= norm;
            out_im[k] *= norm;
        }
    }
}

static inline float fl_vtl_wt_lookup(const float *wt, float ph)
{
    float p = fl_vtl_wrap01(ph);
    float fidx = p * (float)FL_VTL_WT_N;
    uint32_t i1 = (uint32_t)fidx & (FL_VTL_WT_N - 1u);
    uint32_t i0 = (i1 - 1u) & (FL_VTL_WT_N - 1u);
    uint32_t i2 = (i1 + 1u) & (FL_VTL_WT_N - 1u);
    uint32_t i3 = (i1 + 2u) & (FL_VTL_WT_N - 1u);
    float frac = fidx - (float)(uint32_t)fidx;
    return flm_hermite4(frac, wt[i0], wt[i1], wt[i2], wt[i3]);
}

static inline float fl_vtl_polyblep_step(float p, float jump_ph, float dt, float step)
{
    float d = p - jump_ph;
    if (d < -0.5f) d += 1.0f;
    else if (d > 0.5f) d -= 1.0f;
    if (d >= 0.0f && d < dt)
        return (step * 0.5f) * flm_blep_after(d / dt);
    if (d < 0.0f && d > -dt)
        return (step * 0.5f) * flm_blep_before(d / dt);
    return 0.0f;
}

static inline float fl_vtl_polyblamp_corner(float p, float corner_ph, float dt, float slope_jump)
{
    float d = p - corner_ph;
    if (d < -0.5f) d += 1.0f;
    else if (d > 0.5f) d -= 1.0f;
    {
        float ad = d < 0.0f ? -d : d;
        if (dt > 1e-6f && dt < 0.45f && ad < dt) {
            float c = 1.0f - ad / dt;
            return (1.0f / 6.0f) * slope_jump * dt * (c * c * c);
        }
    }
    return 0.0f;
}

static inline uint32_t fl_vtl_map_warp_b_mode(uint32_t m)
{
    if (m == 0u) return FL_VTL_WARP_NONE;
    if (m < FL_VTL_WARP_N) return m;
    return 1u + ((m - FL_VTL_WARP_N) % (FL_VTL_WARP_N - 1u));
}

/* Apply one of 8 time-domain wave warp modes on phase p in [0, 1). */
static inline float fl_vtl_warp_sample(const float *wt, float ph, uint32_t warp_m, float w, float dt)
{
    float p = fl_vtl_wrap01(ph);
    if (warp_m == FL_VTL_WARP_NONE || w < 1e-4f)
        return fl_vtl_wt_lookup(wt, p);

    switch (warp_m) {
    case FL_VTL_WARP_SYNC: {
        float ratio = 1.0f + 5.0f * w;
        float ps = fl_vtl_wrap01(p * ratio);
        float y = fl_vtl_wt_lookup(wt, ps);
        if (dt > 1e-6f && dt < 0.45f) {
            float step = fl_vtl_wt_lookup(wt, 0.0f) - fl_vtl_wt_lookup(wt, fl_vtl_wrap01(ratio));
            y += fl_vtl_polyblep_step(p, 0.0f, dt, step);
        } else if (p > 0.88f) {
            float fade = (p - 0.88f) * (1.0f / 0.12f);
            float y0 = fl_vtl_wt_lookup(wt, 0.0f);
            y += fade * (y0 - y);
        }
        return y;
    }
    case FL_VTL_WARP_FM_SLF: {
        float m = fl_vtl_wt_lookup(wt, p);
        return fl_vtl_wt_lookup(wt, p + w * 0.11f * m);
    }
    case FL_VTL_WARP_BEND: {
        float b = 0.5f + 0.42f * w;
        float m1 = 0.5f / b;
        float m2 = 0.5f / (1.0f - b);
        float pb = (p < b) ? (p * m1) : (0.5f + (p - b) * m2);
        pb += fl_vtl_polyblamp_corner(p, b, dt, m2 - m1);
        pb += fl_vtl_polyblamp_corner(p, 0.0f, dt, m1 - m2);
        return fl_vtl_wt_lookup(wt, pb);
    }
    case FL_VTL_WARP_SQUEEZ: {
        float c = p - 0.5f;
        float sign = c < 0.0f ? -1.0f : 1.0f;
        float ac = (c < 0.0f ? -c : c) * 2.0f;
        float ac_w = ac * (1.0f - w * 0.82f * (1.0f - ac * ac));
        float psq = 0.5f + 0.5f * sign * ac_w;
        (void)dt;
        return fl_vtl_wt_lookup(wt, psq);
    }
    case FL_VTL_WARP_PWM: {
        float pw = 1.0f - 0.78f * w;
        float hold = fl_vtl_wt_lookup(wt, 0.996f);
        float raw = (p < pw) ? fl_vtl_wt_lookup(wt, p / pw) : hold;
        if (dt > 1e-6f && dt < 0.45f) {
            float y0 = fl_vtl_wt_lookup(wt, 0.0f);
            float step = hold - y0;
            raw += fl_vtl_polyblep_step(p, pw, dt, step);
            raw += fl_vtl_polyblep_step(p, 0.0f, dt, -step);
        }
        return raw - (1.0f - pw) * hold;
    }
    case FL_VTL_WARP_QUANT: {
        float steps = 48.0f * flm_exp2f(-3.8f * w);
        float pq = (flm_floorf(p * steps) + 0.5f) / steps;
        float mix = w < 0.08f ? (w * 12.5f) : 1.0f;
        return fl_vtl_wt_lookup(wt, p + mix * (pq - p));
    }
    case FL_VTL_WARP_FM_OSC: {
        float mod_s = flm_sin_turns(p * 2.0f);
        return fl_vtl_wt_lookup(wt, p + w * 0.45f * mod_s);
    }
    case FL_VTL_WARP_RM_OSC: {
        float mod_c = flm_sin_turns(p * 1.5f + 0.25f);
        return fl_vtl_wt_lookup(wt, p) * ((1.0f - w) + w * 1.35f * mod_c);
    }
    default:
        return fl_vtl_wt_lookup(wt, p);
    }
}

static inline float fl_vtl_warp_phase(const float *wt, float ph, uint32_t warp_m, float w, float mod_s, float dt)
{
    float p = fl_vtl_wrap01(ph);
    if (warp_m == FL_VTL_WARP_NONE || w < 1e-4f)
        return p;
    switch (warp_m) {
    case FL_VTL_WARP_SYNC:
        return fl_vtl_wrap01(p * (1.0f + 5.0f * w));
    case FL_VTL_WARP_FM_SLF: {
        float m = fl_vtl_wt_lookup(wt, p);
        return fl_vtl_wrap01(p + w * 0.11f * m);
    }
    case FL_VTL_WARP_BEND: {
        float b = 0.5f + 0.42f * w;
        float m1 = 0.5f / b;
        float m2 = 0.5f / (1.0f - b);
        float pb = (p < b) ? (p * m1) : (0.5f + (p - b) * m2);
        pb += fl_vtl_polyblamp_corner(p, b, dt, m2 - m1);
        pb += fl_vtl_polyblamp_corner(p, 0.0f, dt, m1 - m2);
        return fl_vtl_wrap01(pb);
    }
    case FL_VTL_WARP_SQUEEZ: {
        float c = p - 0.5f;
        float sign = c < 0.0f ? -1.0f : 1.0f;
        float ac = (c < 0.0f ? -c : c) * 2.0f;
        float ac_w = ac * (1.0f - w * 0.82f * (1.0f - ac * ac));
        return 0.5f + 0.5f * sign * ac_w;
    }
    case FL_VTL_WARP_PWM: {
        float pw = 1.0f - 0.78f * w;
        return (p < pw) ? (p / pw) : 0.996f;
    }
    case FL_VTL_WARP_QUANT: {
        float steps = 48.0f * flm_exp2f(-3.8f * w);
        float pq = (flm_floorf(p * steps) + 0.5f) / steps;
        float mix = w < 0.08f ? (w * 12.5f) : 1.0f;
        return fl_vtl_wrap01(p + mix * (pq - p));
    }
    case FL_VTL_WARP_FM_OSC:
        return fl_vtl_wrap01(p + w * 0.45f * mod_s);
    default:
        return p;
    }
}

static inline float fl_vtl_dual_warp_sample(
    const float *wt, float ph,
    uint32_t m_a, float w_a,
    uint32_t m_b, float w_b,
    uint32_t chain_order,
    float mod_s, float mod_c, float dt)
{
    float p = fl_vtl_wrap01(ph);
    float p_stage;
    uint32_t first_m, second_m;
    float first_w, second_w;
    float y;
    if (chain_order == 0u) {
        first_m = m_a; first_w = w_a;
        second_m = m_b; second_w = w_b;
    } else {
        first_m = m_b; first_w = w_b;
        second_m = m_a; second_w = w_a;
    }
    p_stage = fl_vtl_warp_phase(wt, p, first_m, first_w, mod_s, dt);
    if (second_m == FL_VTL_WARP_FM_OSC) {
        y = fl_vtl_wt_lookup(wt, fl_vtl_wrap01(p_stage + second_w * 0.45f * mod_s));
    } else if (second_m == FL_VTL_WARP_RM_OSC) {
        y = fl_vtl_wt_lookup(wt, p_stage) * ((1.0f - second_w) + second_w * 1.35f * mod_c);
    } else {
        y = fl_vtl_warp_sample(wt, p_stage, second_m, second_w, dt);
    }
    if (first_m == FL_VTL_WARP_RM_OSC && first_w >= 1e-4f)
        y *= ((1.0f - first_w) + first_w * 1.35f * mod_c);
    return y;
}

typedef struct {
    float a1;
    float a2;
    float a3;
    float k;
    float res01;
    uint8_t ftype;
} fl_vtl_svf_coef_t;

static inline void fl_vtl_calc_svf_coef(fl_vtl_svf_coef_t *c, float cut_param, float res01, uint8_t ftype, float fs)
{
    float cut_c = fl_vtl_clampf(cut_param, 0.0f, 127.0f);
    float fc_hz = 32.0f * flm_exp2f(cut_c * (9.20f / 127.0f));
    float f_lim = fs * 0.42f;
    if (fc_hz > f_lim) fc_hz = f_lim;
    float g = flm_tanf(FLM_PI * fc_hz / fs);
    float k = 2.0f - res01 * 1.88f;
    float a1 = 1.0f / (1.0f + g * (g + k));
    float a2 = g * a1;
    c->a1 = a1;
    c->a2 = a2;
    c->a3 = g * a2;
    c->k = k;
    c->res01 = res01;
    c->ftype = ftype;
}

typedef struct {
    const float *wt_cur;
    const float *wt_prev;
    const float *dt_u;
    const float *u_norm;
    uint32_t uni_n;
    float uni_gain;
    uint32_t warp_m;
    uint32_t sample_warp_m;
    float warp_prev;
    float warp_tgt;
    uint8_t crossfade;
    int use_dual_warp;
    uint32_t wb_m;
    float wb_w;
    uint32_t chain_ord;
    int use_osc_mod;
    float dt_mod;
    uint8_t aux_mod_mode;
    float aux_mod_amt;
    uint8_t d2_mode;
    float d2_mix;
    float dt_osc2;
    float d2_pan;
    int stereo_un;
    fl_vtl_svf_coef_t svf;
} fl_vtl_render_cfg_t;

typedef struct {
    float *uni_ph;
    float *mod_ph;
    float *osc2_ph;
    float *svf_s1;
    float *svf_s2;
    float *dc_x;
    float *dc_y;
    float *dc_lp;
    float *rms_sq;
    float *adaa_x1;
    float *adaa_F1;
    float *adaa_svf_x1;
    float *adaa_svf_F1;
    float *side_svf1;
    float *side_svf2;
    float *side_dc_x;
    float *side_dc_y;
    uint16_t *agc_g16;
#if !defined(__PI32V2__)
    flm_hiir_2x_t *hiir;
#endif
} fl_vtl_render_state_t;

/* Pure sample-block voice renderer: outputs normalized [-0.95, +0.95] mid/side floats. */
static inline void fl_vtl_render_block_f32(
    const fl_vtl_render_cfg_t *cfg,
    fl_vtl_render_state_t *st,
    float *out_mid,
    float *out_side,
    uint32_t n)
{
    const float inv_n = 1.0f / (float)n;
    const float a1_svf = cfg->svf.a1;
    const float a2_svf = cfg->svf.a2;
    const float a3_svf = cfg->svf.a3;
    const float k_svf  = cfg->svf.k;
    const float res01  = cfg->svf.res01;
    const uint8_t ftype = cfg->svf.ftype;

    float svf_s1 = *st->svf_s1, svf_s2 = *st->svf_s2;
    float dc_x = *st->dc_x, dc_y = *st->dc_y, dc_lp = *st->dc_lp;
    float s_svf1 = *st->side_svf1, s_svf2 = *st->side_svf2;
    float s_dc_x = *st->side_dc_x, s_dc_y = *st->side_dc_y;
    float mod_ph = *st->mod_ph;
    float osc2_ph = *st->osc2_ph;

    float w_cur = cfg->warp_prev;
    float dw = (cfg->warp_tgt - cfg->warp_prev) * inv_n;
    float xf = 0.0f;
    float dxf = cfg->crossfade ? inv_n : 0.0f;

    float rms_est_cur = flm_sqrtf(*st->rms_sq + 1e-6f);
    float agc_tgt = fl_vtl_clampf(0.70f / (rms_est_cur > 0.03f ? rms_est_cur : 0.03f), 1.15f, 4.20f);
    float agc = fl_vtl_u16_agc(*st->agc_g16);
    float dagc = (agc_tgt - agc) * inv_n;
    float blk_sq = 0.0f;

    uint32_t i, u;
    for (i = 0u; i < n; i++) {
        float mod_s = 0.0f, mod_c = 1.0f;
#if !defined(__PI32V2__)
        float mod_s2 = 0.0f, mod_c2 = 1.0f;
#endif
        if (cfg->use_osc_mod) {
            mod_s = flm_sin_turns(mod_ph);
            mod_c = flm_sin_turns(mod_ph + 0.25f);
#if !defined(__PI32V2__)
            {
                float mph2 = fl_vtl_wrap01(mod_ph + 0.5f * cfg->dt_mod);
                mod_s2 = flm_sin_turns(mph2);
                mod_c2 = flm_sin_turns(mph2 + 0.25f);
            }
#endif
            mod_ph = fl_vtl_wrap01(mod_ph + cfg->dt_mod);
        }

        float acc = 0.0f, side_acc = 0.0f;
#if !defined(__PI32V2__)
        float acc2 = 0.0f, side_acc2 = 0.0f;
        int use_fm_osc = (cfg->warp_m == FL_VTL_WARP_FM_OSC && w_cur > 1e-4f) ||
                         (cfg->aux_mod_mode == FL_VTL_MOD_FM_OSC && cfg->aux_mod_amt > 1e-4f);
        int use_hb = cfg->use_dual_warp || use_fm_osc || (cfg->sample_warp_m != FL_VTL_WARP_NONE && w_cur > 1e-4f);
#endif
        for (u = 0u; u < cfg->uni_n; u++) {
            float ph = st->uni_ph[u];
            float wu = (cfg->uni_n > 1u) ? fl_vtl_clampf(w_cur + cfg->u_norm[u] * 0.07f, 0.0f, 1.0f) : w_cur;
            float ph_eff = (cfg->uni_n > 1u && cfg->warp_m == FL_VTL_WARP_NONE)
                         ? (ph + cfg->u_norm[u] * 0.025f * flm_sin_turns(ph))
                         : ph;
            float s;
#if !defined(__PI32V2__)
            float s2 = 0.0f;
#endif
            if (cfg->use_dual_warp) {
                float ph_u0 = ph_eff;
                if (cfg->warp_m == FL_VTL_WARP_FM_OSC && cfg->uni_n > 1u)
                    ph_u0 += cfg->u_norm[u] * 0.08f * mod_c;
                if (cfg->aux_mod_mode == FL_VTL_MOD_FM_OSC && cfg->aux_mod_amt > 1e-4f)
                    ph_u0 += cfg->aux_mod_amt * 0.45f * mod_s;
#if !defined(__PI32V2__)
                float ph_u1 = ph_eff;
                if (cfg->warp_m == FL_VTL_WARP_FM_OSC && cfg->uni_n > 1u)
                    ph_u1 += cfg->u_norm[u] * 0.08f * mod_c2;
                if (cfg->aux_mod_mode == FL_VTL_MOD_FM_OSC && cfg->aux_mod_amt > 1e-4f)
                    ph_u1 += cfg->aux_mod_amt * 0.45f * mod_s2;
                float dt_h = 0.5f * cfg->dt_u[u];
                s  = fl_vtl_dual_warp_sample(cfg->wt_cur, ph_u0, cfg->warp_m, wu, cfg->wb_m, cfg->wb_w, cfg->chain_ord, mod_s, mod_c, dt_h);
                s2 = fl_vtl_dual_warp_sample(cfg->wt_cur, ph_u1 + dt_h, cfg->warp_m, wu, cfg->wb_m, cfg->wb_w, cfg->chain_ord, mod_s2, mod_c2, dt_h);
                if (cfg->crossfade) {
                    float sp  = fl_vtl_dual_warp_sample(cfg->wt_prev, ph_u0, cfg->warp_m, wu, cfg->wb_m, cfg->wb_w, cfg->chain_ord, mod_s, mod_c, dt_h);
                    float sp2 = fl_vtl_dual_warp_sample(cfg->wt_prev, ph_u1 + dt_h, cfg->warp_m, wu, cfg->wb_m, cfg->wb_w, cfg->chain_ord, mod_s2, mod_c2, dt_h);
                    s  = sp  + xf * (s  - sp);
                    s2 = sp2 + xf * (s2 - sp2);
                }
                if (cfg->aux_mod_mode == FL_VTL_MOD_RM_OSC && cfg->aux_mod_amt > 1e-4f) {
                    s  *= (1.0f - cfg->aux_mod_amt) + cfg->aux_mod_amt * 1.35f * mod_c;
                    s2 *= (1.0f - cfg->aux_mod_amt) + cfg->aux_mod_amt * 1.35f * mod_c2;
                }
#else
                s = fl_vtl_dual_warp_sample(cfg->wt_cur, ph_u0, cfg->warp_m, wu, cfg->wb_m, cfg->wb_w, cfg->chain_ord, mod_s, mod_c, cfg->dt_u[u]);
                if (cfg->crossfade) {
                    float sp = fl_vtl_dual_warp_sample(cfg->wt_prev, ph_u0, cfg->warp_m, wu, cfg->wb_m, cfg->wb_w, cfg->chain_ord, mod_s, mod_c, cfg->dt_u[u]);
                    s = sp + xf * (s - sp);
                }
                if (cfg->aux_mod_mode == FL_VTL_MOD_RM_OSC && cfg->aux_mod_amt > 1e-4f)
                    s = s * ((1.0f - cfg->aux_mod_amt) + cfg->aux_mod_amt * 1.35f * mod_c);
#endif
            } else {
                float ph_1 = ph_eff;
#if !defined(__PI32V2__)
                float ph_2 = ph_eff + 0.5f * cfg->dt_u[u];
                if (cfg->warp_m == FL_VTL_WARP_FM_OSC) {
                    ph_1 += wu * 0.45f * mod_s + (cfg->uni_n > 1u ? cfg->u_norm[u] * 0.08f * mod_c : 0.0f);
                    ph_2 += wu * 0.45f * mod_s2 + (cfg->uni_n > 1u ? cfg->u_norm[u] * 0.08f * mod_c2 : 0.0f);
                }
                if (cfg->aux_mod_mode == FL_VTL_MOD_FM_OSC && cfg->aux_mod_amt > 1e-4f) {
                    ph_1 += cfg->aux_mod_amt * 0.45f * mod_s;
                    ph_2 += cfg->aux_mod_amt * 0.45f * mod_s2;
                }
                if (use_hb) {
                    float dt_h = 0.5f * cfg->dt_u[u];
                    s  = fl_vtl_warp_sample(cfg->wt_cur, ph_1, cfg->sample_warp_m, wu, dt_h);
                    s2 = fl_vtl_warp_sample(cfg->wt_cur, ph_2, cfg->sample_warp_m, wu, dt_h);
                    if (cfg->crossfade) {
                        float sp  = fl_vtl_warp_sample(cfg->wt_prev, ph_1, cfg->sample_warp_m, wu, dt_h);
                        float sp2 = fl_vtl_warp_sample(cfg->wt_prev, ph_2, cfg->sample_warp_m, wu, dt_h);
                        s  = sp  + xf * (s  - sp);
                        s2 = sp2 + xf * (s2 - sp2);
                    }
                } else {
                    s = fl_vtl_warp_sample(cfg->wt_cur, ph_1, cfg->sample_warp_m, wu, cfg->dt_u[u]);
                    if (cfg->crossfade) {
                        float sp = fl_vtl_warp_sample(cfg->wt_prev, ph_1, cfg->sample_warp_m, wu, cfg->dt_u[u]);
                        s = sp + xf * (s - sp);
                    }
                    s2 = s;
                }
                if (cfg->warp_m == FL_VTL_WARP_RM_OSC) {
                    s  *= (1.0f - wu) + wu * 1.35f * mod_c;
                    s2 *= (1.0f - wu) + wu * 1.35f * mod_c2;
                }
                if (cfg->aux_mod_mode == FL_VTL_MOD_RM_OSC && cfg->aux_mod_amt > 1e-4f) {
                    s  *= (1.0f - cfg->aux_mod_amt) + cfg->aux_mod_amt * 1.35f * mod_c;
                    s2 *= (1.0f - cfg->aux_mod_amt) + cfg->aux_mod_amt * 1.35f * mod_c2;
                }
#else
                if (cfg->warp_m == FL_VTL_WARP_FM_OSC)
                    ph_1 += wu * 0.45f * mod_s + (cfg->uni_n > 1u ? cfg->u_norm[u] * 0.08f * mod_c : 0.0f);
                if (cfg->aux_mod_mode == FL_VTL_MOD_FM_OSC && cfg->aux_mod_amt > 1e-4f)
                    ph_1 += cfg->aux_mod_amt * 0.45f * mod_s;
                s = fl_vtl_warp_sample(cfg->wt_cur, ph_1, cfg->sample_warp_m, wu, cfg->dt_u[u]);
                if (cfg->crossfade) {
                    float sp = fl_vtl_warp_sample(cfg->wt_prev, ph_1, cfg->sample_warp_m, wu, cfg->dt_u[u]);
                    s = sp + xf * (s - sp);
                }
                if (cfg->warp_m == FL_VTL_WARP_RM_OSC)
                    s = s * ((1.0f - wu) + wu * 1.35f * mod_c);
                if (cfg->aux_mod_mode == FL_VTL_MOD_RM_OSC && cfg->aux_mod_amt > 1e-4f)
                    s = s * ((1.0f - cfg->aux_mod_amt) + cfg->aux_mod_amt * 1.35f * mod_c);
#endif
            }

            acc += s;
            if (cfg->stereo_un) side_acc += s * (cfg->u_norm[u] * 0.55f);
#if !defined(__PI32V2__)
            acc2 += s2;
            if (cfg->stereo_un) side_acc2 += s2 * (cfg->u_norm[u] * 0.55f);
#endif
            st->uni_ph[u] = fl_vtl_wrap01(ph + cfg->dt_u[u]);
        }

#if !defined(__PI32V2__)
        float sig = use_hb
            ? flm_hiir_2x_down(st->hiir, acc * cfg->uni_gain, acc2 * cfg->uni_gain)
            : (acc * cfg->uni_gain);
        float side_sig = cfg->stereo_un
            ? (use_hb ? (0.5f * (side_acc + side_acc2) * cfg->uni_gain) : (side_acc * cfg->uni_gain))
            : 0.0f;
#else
        float sig = acc * cfg->uni_gain;
        float side_sig = cfg->stereo_un ? (side_acc * cfg->uni_gain) : 0.0f;
#endif

        /* Dual-oscillator layer / morph / sub blend */
        if (cfg->d2_mode != FL_VTL_D2_OFF && cfg->d2_mix > 1e-3f) {
            float p2 = osc2_ph;
            float s_o2;
            if (cfg->d2_mode == FL_VTL_D2_SUB) {
                s_o2 = flm_sin_turns(p2) * 0.85f + 0.15f * fl_vtl_warp_sample(cfg->wt_cur, p2, FL_VTL_WARP_NONE, 0.0f, cfg->dt_osc2);
            } else if (cfg->d2_mode == FL_VTL_D2_MORPH) {
                float p2_inv = fl_vtl_wrap01(1.0f - p2 + 0.25f);
                s_o2 = fl_vtl_warp_sample(cfg->wt_cur, p2_inv, FL_VTL_WARP_BEND, 0.35f + 0.45f * cfg->d2_mix, cfg->dt_osc2);
            } else {
                s_o2 = fl_vtl_warp_sample(cfg->wt_cur, fl_vtl_wrap01(p2 + 0.25f), FL_VTL_WARP_NONE, 0.0f, cfg->dt_osc2);
            }
            sig = sig * (1.0f - 0.38f * cfg->d2_mix) + s_o2 * (0.68f * cfg->d2_mix);
            if (cfg->stereo_un) side_sig += s_o2 * (cfg->d2_pan * cfg->d2_mix);
            osc2_ph = fl_vtl_wrap01(p2 + cfg->dt_osc2);
        }

        /* Nonlinear-damped ZDF SVF (ADAA1 tanh damping) */
        float xin = sig * (1.0f + 0.16f * res01);
        float v3 = xin - svf_s2;
        float v1 = a1_svf * svf_s1 + a2_svf * v3;
        float v2 = svf_s2 + a2_svf * svf_s1 + a3_svf * v3;
        float v1_sat = flm_tanh_adaa1(v1 * 0.90f, st->adaa_svf_x1, st->adaa_svf_F1) * 1.11f;
        svf_s1 = 2.0f * v1_sat - svf_s1;
        svf_s2 = 2.0f * v2 - svf_s2;

        float fout = (ftype == 1u) ? v1_sat : (ftype == 2u ? (xin - k_svf * v1_sat - v2) : v2);

        /* Causal RMS leveler + ADAA1 soft ceiling + clean DC blocker */
        blk_sq += fout * fout;
        float y_lim = flm_tanh_adaa1(fout * agc, st->adaa_x1, st->adaa_F1);
        float dc = y_lim - dc_x + 0.9965f * dc_y;
        dc_x = y_lim;
        dc_y = dc;
        dc_lp = dc;
        out_mid[i] = fl_vtl_clampf(dc, -0.95f, 0.95f);

        if (cfg->stereo_un && out_side) {
            float sxin = side_sig * (1.0f + 0.16f * res01);
            float sv3 = sxin - s_svf2;
            float sv1 = a1_svf * s_svf1 + a2_svf * sv3;
            float sv2 = s_svf2 + a2_svf * s_svf1 + a3_svf * sv3;
            float sv1_d = flm_tanhf(sv1 * 0.90f) * 1.11f;
            s_svf1 = 2.0f * sv1_d - s_svf1;
            s_svf2 = 2.0f * sv2 - s_svf2;
            float sfout = (ftype == 1u) ? sv1_d : (ftype == 2u ? (sxin - k_svf * sv1_d - sv2) : sv2);
            float ys = flm_tanhf(sfout * agc);
            float sdc = ys - s_dc_x + 0.9965f * s_dc_y;
            s_dc_x = ys;
            s_dc_y = sdc;
            out_side[i] = fl_vtl_clampf(sdc, -0.95f, 0.95f);
        }

        agc += dagc;
        w_cur += dw;
        xf += dxf;
    }

    {
        float blk_ms = blk_sq * inv_n;
        if (!(blk_ms >= 0.0f && blk_ms <= 64.0f)) blk_ms = 0.050f;
        *st->rms_sq = fl_vtl_flushf(*st->rms_sq + 0.12f * (blk_ms - *st->rms_sq));
        *st->agc_g16 = fl_vtl_agc_u16(agc);
    }

    *st->mod_ph = mod_ph;
    *st->osc2_ph = osc2_ph;
    *st->svf_s1 = fl_vtl_flushf(svf_s1);
    *st->svf_s2 = fl_vtl_flushf(svf_s2);
    *st->dc_x   = fl_vtl_flushf(dc_x);
    *st->dc_y   = fl_vtl_flushf(dc_y);
    *st->dc_lp  = fl_vtl_flushf(dc_lp);
    if (cfg->stereo_un) {
        *st->side_svf1 = fl_vtl_flushf(s_svf1);
        *st->side_svf2 = fl_vtl_flushf(s_svf2);
        *st->side_dc_x = fl_vtl_flushf(s_dc_x);
        *st->side_dc_y = fl_vtl_flushf(s_dc_y);
    }
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_VITALIS_SPECTRAL_KERNEL_H */
