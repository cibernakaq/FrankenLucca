/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #81 PHASE-VOC v2 (ENG_PHASE_VOC, ENGI_PHASE_VOC = 81u):
 *   Clean-Room 1024-pt Real-FFT Phase-Vocoder, Dual-Source Structural Spectral
 *   Morphing & SMS Harmonic/Residual Synthesis Engine (float32)
 *
 *   DSP Architecture:
 *     - Pitch-tracked multi-source excitation generator across 12 models (P_E0):
 *       0..7:  SAW, SUPERSAW, CHOIR, BELL, GLASS, CELLO, ORGAN, SONAR
 *       8..11: MRP:VOX*ICE, MRP:SUB*MTL, MRP:CHR*VOD, MRP:SC*ABYS (Dual-Source A x B)
 *     - 1024-pt Real-FFT / 513-bin STFT analysis & synthesis (computed via 512-pt complex
 *       packed radix-2 FFT) with 4x Overlap-Add (hop = 256 samples) & periodic Hann window
 *       (exact 1.5 constant-OLA normalization, 0 dB passband ripple)
 *     - Dual-Source Structural Spectral Morphing (1024-pt Source B STFT + 16-band perceptual
 *       spectral envelope cross-synthesis, controlled by FORMANT, BLUR & FREEZE)
 *     - SMS (Sinusoidal Modeling Synthesis) Harmonic-Peak vs. Stochastic-Noise Residual
 *       decomposition & sculpting controlled by ROBOTIZE
 *     - Real-time Spectral Domain Processors:
 *         * FREEZE:   Crossfades live spectrum with captured magnitude + phase-advance frame
 *         * BLUR:     Exponential inter-frame magnitude smoothing + morph envelope smoothing
 *         * FORMANT:  Cepstral-style sliding spectral envelope shift (+-24 st) / morph warp
 *         * PITCH/BIN:Bin resampling & instantaneous-frequency scaling (+-12 st)
 *         * ROBOTIZE: SMS harmonic-vs-residual sculpting + Schroeder phase locking
 *         * SPECTILT: Log-frequency spectral tilt + odd/even harmonic comb sculpting
 *         * STEREO W: Antisymmetric bin-wise stereo phase decorrelation (L/R packed IFFT)
 *     - Adaptive frame RMS leveling, DC blocker, ADAA1 tanh soft limiter & clean headroom
 *
 *   Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 *   native ENG_RENDER_F32 float32 + legacy int32 .render wrapper, sizeof(phase_voc_part_t) <= 28672 B.
 */
#ifndef UNLEASHED_ENG_PHASE_VOC_C
#define UNLEASHED_ENG_PHASE_VOC_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"

#ifndef ENGI_PHASE_VOC
#define ENGI_PHASE_VOC 81u
#endif

#define PVOC_N            1024u
#define PVOC_HALF         512u
#define PVOC_BINS         513u
#define PVOC_HOP          256u
#define PVOC_POLY         NVOICE
#define PVOC_SRC_N          12u
#define N_PHASE_VOC_PRESETS 33u

enum {
    PV_SRC_SAW = 0,
    PV_SRC_SUPERSAW,
    PV_SRC_CHOIR,
    PV_SRC_BELL,
    PV_SRC_GLASS,
    PV_SRC_CELLO,
    PV_SRC_ORGAN,
    PV_SRC_SONAR,
    PV_SRC_MORPH_VOX_ICE,
    PV_SRC_MORPH_SUB_MTL,
    PV_SRC_MORPH_CHR_VOD,
    PV_SRC_MORPH_SC_ABYS
};

static const char *const N_PVOC_SOURCE[PVOC_SRC_N] = {
    "SAW", "SUPERSAW", "CHOIR", "BELL", "GLASS", "CELLO", "ORGAN", "SONAR",
    "MRP:VOX*ICE", "MRP:SUB*MTL", "MRP:CHR*VOD", "MRP:SC*ABYS"
};

typedef struct {
    float    ph;
    float    ph2;
    float    ph3;
    float    ph4;
    float    ph5;
    float    f1_s1;
    float    f1_s2;
    float    f2_s1;
    float    f2_s2;
    float    tr_env;
    float    vel01;
    float    fade_l;
    float    fade_r;
    uint8_t  fade_rem;
    uint8_t  inited;
    uint8_t  muted;
    uint8_t  rsv;
} pvoc_vst_t;

typedef struct {
    float           in_ring[PVOC_N];
    int16_t         in_ring_b[PVOC_N];
    float           ola_l[PVOC_N];
    float           ola_r[PVOC_N];
    float           prev_phi[PVOC_BINS];
    float           syn_phi[PVOC_BINS];
    float           blur_mag[PVOC_BINS];
    float           frz_mag[PVOC_BINS];
    float           frz_dphi[PVOC_BINS];
    float           exc_acc[CTL];
    float           exc_b_acc[CTL];
    float           blk_l[CTL];
    float           blk_r[CTL];
    pvoc_vst_t      v[PVOC_POLY];
    ul_tpt_smooth_t sm_frz;
    ul_tpt_smooth_t sm_blur;
    ul_tpt_smooth_t sm_form;
    ul_tpt_smooth_t sm_pbin;
    ul_tpt_smooth_t sm_robo;
    ul_tpt_smooth_t sm_tilt;
    ul_tpt_smooth_t sm_wid;
    float           rms_env;
    float           env_gate;
    float           sc_env;
    float           max_amp_blk;
    float           frz_peak_rms;
    float           makeup_sm;
    float           last_out_l, last_out_r;
    float           fade_l, fade_r;
    float           dc_xl, dc_yl;
    float           dc_xr, dc_yr;
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_r_x1, adaa_r_F1;
    uint32_t        rendered_mask;
    uint32_t        last_blk_id;
    uint32_t        rng;
    uint16_t        in_pos;
    uint16_t        ola_pos;
    uint16_t        hop_cnt;
    uint8_t         fade_rem;
    uint8_t         last_note;
    uint8_t         prime_vi;
    uint8_t         frz_captured;
    uint8_t         frz_cnt;
    uint8_t         primed;
    uint8_t         inited;
} phase_voc_part_t;

_Static_assert(sizeof(phase_voc_part_t) <= 28672u, "PHASE-VOC state over 28672 B");
#ifdef ENG_MEM_FITS
ENG_MEM_FITS("PHASE-VOC", sizeof(phase_voc_part_t));
#endif

static inline float pv_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float pv_flushf(float x)
{
    if (!(x >= -32.0f && x <= 32.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float pv_wrap01(float x)
{
    x -= fm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

static inline float pv_wrap_pm05(float x)
{
    return x - fm_floorf(x + 0.5f);
}

static inline float pv_cos_turns(float ph)
{
    return fm_sin_turns(ph + 0.25f);
}

static inline float pv_hann(uint32_t n)
{
    return 0.5f * (1.0f - pv_cos_turns((float)n * (1.0f / (float)PVOC_N)));
}

static inline int16_t pv_f2s16(float x)
{
    float s = pv_clampf(x * 4096.0f, -32767.0f, 32767.0f);
    return (int16_t)(s >= 0.0f ? (s + 0.5f) : (s - 0.5f));
}

static inline float pv_s16f(int16_t v)
{
    return (float)v * (1.0f / 4096.0f);
}

/* Bandlimited PolyBLEP sawtooth in [-1, 1] */
static inline float pv_poly_saw(float ph, float dt)
{
    float y = 2.0f * ph - 1.0f;
    if (dt > 0.0f && dt < 0.48f) {
        if (ph < dt) {
            float x = ph / dt;
            y -= (x + x - x * x - 1.0f);
        } else if (ph > 1.0f - dt) {
            float x = (ph - 1.0f) / dt;
            y -= (x * x + x + x + 1.0f);
        }
    }
    return y;
}

/* Bandlimited PolyBLEP pulse in [-1, 1] */
static inline float pv_poly_pulse(float ph, float dt, float pw)
{
    float y = (ph < pw) ? 1.0f : -1.0f;
    if (dt > 0.0f && dt < 0.48f) {
        float ph2 = ph - pw;
        if (ph2 < 0.0f) ph2 += 1.0f;
        if (ph < dt) {
            float x = ph / dt;
            y += (x + x - x * x - 1.0f);
        } else if (ph > 1.0f - dt) {
            float x = (ph - 1.0f) / dt;
            y += (x * x + x + x + 1.0f);
        }
        if (ph2 < dt) {
            float x = ph2 / dt;
            y -= (x + x - x * x - 1.0f);
        } else if (ph2 > 1.0f - dt) {
            float x = (ph2 - 1.0f) / dt;
            y -= (x * x + x + x + 1.0f);
        }
    }
    return y;
}

/* Fast minimax atan2(y, x) returning turns in [-0.5, 0.5] (zero libm) */
static inline float pv_atan2_turns(float y, float x)
{
    float ax = fm_fabsf(x);
    float ay = fm_fabsf(y);
    if (ax < 1e-12f && ay < 1e-12f)
        return 0.0f;
    float t, u, ang;
    int swap = (ay > ax);
    t = swap ? (ax / ay) : (ay / ax);
    if (t > 0.41421356f) {
        u = (t - 1.0f) / (t + 1.0f);
        float u2 = u * u;
        ang = 0.78539816f + u * (0.99999933f + u2 * (-0.33332949f + u2 * (0.19977711f - u2 * 0.13877686f)));
    } else {
        float u2 = t * t;
        ang = t * (0.99999933f + u2 * (-0.33332949f + u2 * (0.19977711f - u2 * 0.13877686f)));
    }
    if (swap)
        ang = 1.57079633f - ang;
    if (x < 0.0f)
        ang = FM_PI - ang;
    if (y < 0.0f)
        ang = -ang;
    return ang * (1.0f / FM_TWO_PI);
}

/* v5.28: Precomputed 256-entry half-spectrum twiddle LUT for 512-pt CFFT (zero inline trig in FFT) */
static float pv_tw_re[PVOC_HALF >> 1];
static float pv_tw_im[PVOC_HALF >> 1];
static uint8_t pv_tw_ready;

static void pv_ensure_twiddle(void)
{
    if (pv_tw_ready) return;
    uint32_t j;
    for (j = 0u; j < (PVOC_HALF >> 1); j++) {
        float ang = -((float)j * (1.0f / (float)PVOC_HALF));
        pv_tw_re[j] = pv_cos_turns(ang);
        pv_tw_im[j] = fm_sin_turns(ang);
    }
    pv_tw_ready = 1u;
}

/* In-place 512-pt Radix-2 Cooley-Tukey Complex FFT (dir = +1 forward, -1 inverse unscaled) */
static void pv_cfft512(float *re, float *im, int dir)
{
    uint32_t i, j, len, half, k;
    pv_ensure_twiddle();
    /* Bit-reversal permutation */
    j = 0u;
    for (i = 0u; i < PVOC_HALF; i++) {
        if (i < j) {
            float tr = re[i], ti = im[i];
            re[i] = re[j]; im[i] = im[j];
            re[j] = tr;    im[j] = ti;
        }
        uint32_t bit = PVOC_HALF >> 1;
        while (bit && (j & bit)) {
            j ^= bit;
            bit >>= 1;
        }
        j |= bit;
    }

    float wi_sgn = (dir > 0) ? 1.0f : -1.0f;
    for (len = 2u; len <= PVOC_HALF; len <<= 1) {
        half = len >> 1;
        uint32_t stride = PVOC_HALF / len;
        if (stride == 1u) {
            /* v5.28: 4-lane SIMD final-stage butterfly (contiguous twiddles & bins) */
            fl_f32x4_t v_ws = fl_vsplat4(wi_sgn);
            for (j = 0u; j + 4u <= half; j += 4u) {
                fl_f32x4_t wr = fl_vloadu4(&pv_tw_re[j]);
                fl_f32x4_t wi = fl_vmul4(fl_vloadu4(&pv_tw_im[j]), v_ws);
                fl_f32x4_t r1 = fl_vloadu4(&re[j]);
                fl_f32x4_t i1 = fl_vloadu4(&im[j]);
                fl_f32x4_t r2 = fl_vloadu4(&re[j + half]);
                fl_f32x4_t i2 = fl_vloadu4(&im[j + half]);
                fl_f32x4_t tr = fl_vsub4(fl_vmul4(wr, r2), fl_vmul4(wi, i2));
                fl_f32x4_t ti = fl_vfma4(wr, i2, fl_vmul4(wi, r2));
                fl_vstoreu4(&re[j + half], fl_vsub4(r1, tr));
                fl_vstoreu4(&im[j + half], fl_vsub4(i1, ti));
                fl_vstoreu4(&re[j], fl_vadd4(r1, tr));
                fl_vstoreu4(&im[j], fl_vadd4(i1, ti));
            }
            continue;
        }
        for (j = 0u; j < half; j++) {
            uint32_t tw_i = j * stride;
            float wr = pv_tw_re[tw_i];
            float wi = pv_tw_im[tw_i] * wi_sgn;
            for (k = j; k < PVOC_HALF; k += len) {
                uint32_t k2 = k + half;
                float tr = wr * re[k2] - wi * im[k2];
                float ti = wr * im[k2] + wi * re[k2];
                re[k2] = re[k] - tr;
                im[k2] = im[k] - ti;
                re[k] += tr;
                im[k] += ti;
            }
        }
    }
}

/* 1024-pt Real Forward FFT via 512-pt Complex FFT -> spec_re[0..512], spec_im[0..512] */
static void pv_rfft1024_fwd(const float *x_win, float *spec_re, float *spec_im)
{
    float zre[PVOC_HALF], zim[PVOC_HALF];
    uint32_t k;
    for (k = 0u; k < PVOC_HALF; k++) {
        zre[k] = x_win[2u * k];
        zim[k] = x_win[2u * k + 1u];
    }
    pv_cfft512(zre, zim, 1);

    spec_re[0] = zre[0] + zim[0];
    spec_im[0] = 0.0f;
    spec_re[PVOC_HALF] = zre[0] - zim[0];
    spec_im[PVOC_HALF] = 0.0f;

    float inv_n = 1.0f / (float)PVOC_N;
    for (k = 1u; k < PVOC_HALF; k++) {
        uint32_t mk = PVOC_HALF - k;
        float ev_r = 0.5f * (zre[k] + zre[mk]);
        float ev_i = 0.5f * (zim[k] - zim[mk]);
        float od_r = 0.5f * (zim[k] + zim[mk]);
        float od_i = -0.5f * (zre[k] - zre[mk]);
        float ang = -((float)k * inv_n);
        float wr = pv_cos_turns(ang);
        float wi = fm_sin_turns(ang);
        spec_re[k] = ev_r + (wr * od_r - wi * od_i);
        spec_im[k] = ev_i + (wr * od_i + wi * od_r);
    }
}

/* 1024-pt Real Inverse FFT via 512-pt Complex IFFT (scaled by 1/N) */
static void pv_rfft1024_inv(const float *spec_re, const float *spec_im, float *x_out)
{
    float zre[PVOC_HALF], zim[PVOC_HALF];
    uint32_t k;

    float ev0 = 0.5f * (spec_re[0] + spec_re[PVOC_HALF]);
    float od0 = 0.5f * (spec_re[0] - spec_re[PVOC_HALF]);
    zre[0] = ev0;
    zim[0] = od0;

    float inv_n = 1.0f / (float)PVOC_N;
    for (k = 1u; k < PVOC_HALF; k++) {
        uint32_t mk = PVOC_HALF - k;
        float xr = spec_re[k], xi = spec_im[k];
        float yr = spec_re[mk], yi = -spec_im[mk];
        float ev_r = 0.5f * (xr + yr);
        float ev_i = 0.5f * (xi + yi);
        float dr = 0.5f * (xr - yr);
        float di = 0.5f * (xi - yi);
        float ang = (float)k * inv_n;
        float wr = pv_cos_turns(ang);
        float wi = fm_sin_turns(ang);
        float od_r = wr * dr - wi * di;
        float od_i = wr * di + wi * dr;
        zre[k] = ev_r - od_i;
        zim[k] = ev_i + od_r;
    }

    pv_cfft512(zre, zim, -1);

    float norm = 1.0f / (float)PVOC_HALF;
    for (k = 0u; k < PVOC_HALF; k++) {
        x_out[2u * k]      = zre[k] * norm;
        x_out[2u * k + 1u] = zim[k] * norm;
    }
}

static inline float pv_rng_uni(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x50564F43u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return (float)(x & 0xFFFFu) * (1.0f / 32768.0f) - 1.0f;
}

/* Generate 1 sample of pitch-tracked multi-source excitation for a single voice */
static inline float pv_exc_sample(pvoc_vst_t *vs, uint32_t src, float dt, float fs, uint32_t *rng)
{
    float dt1 = pv_clampf(dt, 1e-5f, 0.44f);
    vs->ph = pv_wrap01(vs->ph + dt1);
    float sig = 0.0f;

    switch (src) {
    case PV_SRC_SUPERSAW: {
        float d2 = pv_clampf(dt1 * 0.9924f, 1e-5f, 0.44f);
        float d3 = pv_clampf(dt1 * 1.0078f, 1e-5f, 0.44f);
        float d4 = pv_clampf(dt1 * 0.9852f, 1e-5f, 0.44f);
        float d5 = pv_clampf(dt1 * 1.0151f, 1e-5f, 0.44f);
        vs->ph2 = pv_wrap01(vs->ph2 + d2);
        vs->ph3 = pv_wrap01(vs->ph3 + d3);
        vs->ph4 = pv_wrap01(vs->ph4 + d4);
        vs->ph5 = pv_wrap01(vs->ph5 + d5);
        sig = 0.36f * pv_poly_saw(vs->ph, dt1)
            + 0.24f * (pv_poly_saw(vs->ph2, d2) + pv_poly_saw(vs->ph3, d3))
            + 0.16f * (pv_poly_saw(vs->ph4, d4) + pv_poly_saw(vs->ph5, d5));
        break;
    }
    case PV_SRC_CHOIR: {
        vs->ph2 = pv_wrap01(vs->ph2 + dt1 * 1.0042f);
        float glot = 0.55f * pv_poly_pulse(vs->ph, dt1, 0.32f)
                   + 0.35f * pv_poly_saw(vs->ph2, dt1 * 1.0042f)
                   + 0.06f * pv_rng_uni(rng);
        /* Dual vocal formant SVF resonators (F1 ~ 580 Hz, F2 ~ 1420 Hz) */
        float g1 = fm_tanf(FM_PI * pv_clampf(560.0f + 0.35f * dt1 * fs, 180.0f, fs * 0.36f) / fs);
        float a1 = 1.0f / (1.0f + g1 * (g1 + 0.28f));
        float v1 = a1 * vs->f1_s1 + g1 * a1 * (glot - vs->f1_s2);
        float v2 = vs->f1_s2 + g1 * v1;
        vs->f1_s1 = pv_clampf(2.0f * v1 - vs->f1_s1, -6.0f, 6.0f);
        vs->f1_s2 = pv_clampf(2.0f * v2 - vs->f1_s2, -6.0f, 6.0f);

        float g2 = fm_tanf(FM_PI * pv_clampf(1380.0f + 0.45f * dt1 * fs, 450.0f, fs * 0.40f) / fs);
        float a2 = 1.0f / (1.0f + g2 * (g2 + 0.32f));
        float u1 = a2 * vs->f2_s1 + g2 * a2 * (glot - vs->f2_s2);
        float u2 = vs->f2_s2 + g2 * u1;
        vs->f2_s1 = pv_clampf(2.0f * u1 - vs->f2_s1, -6.0f, 6.0f);
        vs->f2_s2 = pv_clampf(2.0f * u2 - vs->f2_s2, -6.0f, 6.0f);
        sig = 0.58f * v1 + 0.42f * u1 + 0.22f * fm_sin_turns(vs->ph);
        break;
    }
    case PV_SRC_BELL: {
        float d2 = dt1 * 2.0f;
        float d3 = dt1 * 2.756f;
        float d4 = dt1 * 4.070f;
        float g2 = (d2 < 0.45f) ? 0.42f : 0.0f;
        float g3 = (d3 < 0.45f) ? (0.28f + 0.25f * vs->tr_env) : 0.0f;
        float g4 = (d4 < 0.45f) ? (0.18f + 0.30f * vs->tr_env) : 0.0f;
        vs->ph2 = pv_wrap01(vs->ph2 + (d2 < 0.48f ? d2 : 0.0f));
        vs->ph3 = pv_wrap01(vs->ph3 + (d3 < 0.48f ? d3 : 0.0f));
        vs->ph4 = pv_wrap01(vs->ph4 + (d4 < 0.48f ? d4 : 0.0f));
        sig = 0.56f * fm_sin_turns(vs->ph)
            + g2 * fm_sin_turns(vs->ph2)
            + g3 * fm_sin_turns(vs->ph3)
            + g4 * fm_sin_turns(vs->ph4);
        break;
    }
    case PV_SRC_GLASS: {
        float d2 = dt1 * 3.0f;
        float d3 = dt1 * 5.0f;
        float d4 = dt1 * 1.498f;
        float g2 = (d2 < 0.45f) ? 0.34f : 0.0f;
        float g3 = (d3 < 0.45f) ? 0.22f : 0.0f;
        float g4 = (d4 < 0.45f) ? 0.30f : 0.0f;
        vs->ph2 = pv_wrap01(vs->ph2 + (d2 < 0.48f ? d2 : 0.0f));
        vs->ph3 = pv_wrap01(vs->ph3 + (d3 < 0.48f ? d3 : 0.0f));
        vs->ph4 = pv_wrap01(vs->ph4 + (d4 < 0.48f ? d4 : 0.0f));
        sig = 0.58f * fm_sin_turns(vs->ph)
            + g2 * fm_sin_turns(vs->ph2)
            + g3 * fm_sin_turns(vs->ph3)
            + g4 * fm_sin_turns(vs->ph4)
            + 0.04f * vs->tr_env * pv_rng_uni(rng);
        break;
    }
    case PV_SRC_CELLO: {
        vs->ph2 = pv_wrap01(vs->ph2 + dt1 * 0.5f);
        float bow = pv_poly_saw(vs->ph, dt1) + 0.18f * pv_poly_saw(vs->ph2, dt1 * 0.5f) * (dt1 > 0.015f ? 0.3f : 1.0f);
        float rosin = bow + 0.05f * pv_rng_uni(rng);
        /* Warm wooden body resonance ~ 280 Hz + 720 Hz */
        float g1 = fm_tanf(FM_PI * pv_clampf(290.0f + 0.25f * dt1 * fs, 120.0f, fs * 0.32f) / fs);
        float a1 = 1.0f / (1.0f + g1 * (g1 + 0.65f));
        float v1 = a1 * vs->f1_s1 + g1 * a1 * (rosin - vs->f1_s2);
        float v2 = vs->f1_s2 + g1 * v1;
        vs->f1_s1 = pv_clampf(2.0f * v1 - vs->f1_s1, -6.0f, 6.0f);
        vs->f1_s2 = pv_clampf(2.0f * v2 - vs->f1_s2, -6.0f, 6.0f);
        sig = 0.55f * rosin + 0.45f * (v1 + 0.4f * v2);
        break;
    }
    case PV_SRC_ORGAN: {
        float d2 = dt1 * 2.0f;
        float d3 = dt1 * 3.0f;
        float d4 = dt1 * 4.0f;
        float d5 = dt1 * 6.0f;
        vs->ph2 = pv_wrap01(vs->ph2 + (d2 < 0.48f ? d2 : 0.0f));
        vs->ph3 = pv_wrap01(vs->ph3 + (d3 < 0.48f ? d3 : 0.0f));
        vs->ph4 = pv_wrap01(vs->ph4 + (d4 < 0.48f ? d4 : 0.0f));
        vs->ph5 = pv_wrap01(vs->ph5 + (d5 < 0.48f ? d5 : 0.0f));
        sig = 0.45f * fm_sin_turns(vs->ph)
            + ((d2 < 0.45f) ? 0.32f * fm_sin_turns(vs->ph2) : 0.0f)
            + ((d3 < 0.45f) ? 0.22f * fm_sin_turns(vs->ph3) : 0.0f)
            + ((d4 < 0.45f) ? 0.16f * fm_sin_turns(vs->ph4) : 0.0f)
            + ((d5 < 0.45f) ? 0.12f * fm_sin_turns(vs->ph5) : 0.0f);
        break;
    }
    case PV_SRC_SONAR: {
        float d2 = dt1 * 2.0f;
        float d3 = dt1 * 1.498f;
        vs->ph2 = pv_wrap01(vs->ph2 + (d2 < 0.48f ? d2 : 0.0f));
        vs->ph3 = pv_wrap01(vs->ph3 + (d3 < 0.48f ? d3 : 0.0f));
        float ping = fm_sin_turns(vs->ph) + ((d2 < 0.45f) ? 0.35f * vs->tr_env * fm_sin_turns(vs->ph2) : 0.0f);
        float sh   = (d3 < 0.45f) ? 0.24f * fm_sin_turns(vs->ph3) : 0.0f;
        /* v5.38: decay sonar noise floor with ping transient (eliminates +26.6 dB formant noise inversion) */
        sig = 0.68f * ping + sh + 0.03f * vs->tr_env * pv_rng_uni(rng);
        break;
    }
    case PV_SRC_SAW:
    default: {
        vs->ph2 = pv_wrap01(vs->ph2 + dt1 * 0.5f);
        float sub = (dt1 > 0.01f) ? (0.16f * fm_sin_turns(vs->ph2)) : (0.20f * fm_sin_turns(vs->ph2));
        sig = 0.80f * pv_poly_saw(vs->ph, dt1) + sub;
        break;
    }
    }

    vs->tr_env *= 0.9985f;
    return sig * vs->vel01;
}

/* Generate 1 sample of dual-source (A carrier + B spectral modulator) excitation */
static inline void pv_exc_morph_sample(pvoc_vst_t *vs, uint32_t src, float dt, float fs,
                                       uint32_t *rng, float *out_a, float *out_b)
{
    float dt1 = pv_clampf(dt, 1e-5f, 0.44f);
    vs->ph = pv_wrap01(vs->ph + dt1);
    float sig_a = 0.0f;
    float sig_b = 0.0f;

    switch (src) {
    case PV_SRC_MORPH_VOX_ICE: {
        float d2 = pv_clampf(dt1 * 1.0038f, 1e-5f, 0.44f);
        float d3 = pv_clampf(dt1 * 0.9961f, 1e-5f, 0.44f);
        float d4 = dt1 * 2.756f;
        float d5 = dt1 * 4.070f;
        vs->ph2 = pv_wrap01(vs->ph2 + d2);
        vs->ph3 = pv_wrap01(vs->ph3 + d3);
        vs->ph4 = pv_wrap01(vs->ph4 + (d4 < 0.48f ? d4 : 0.0f));
        vs->ph5 = pv_wrap01(vs->ph5 + (d5 < 0.48f ? d5 : 0.0f));

        /* Source A: Dense vocal-supersaw harmonic carrier */
        sig_a = 0.44f * pv_poly_pulse(vs->ph, dt1, 0.34f)
              + 0.32f * pv_poly_saw(vs->ph2, d2)
              + 0.28f * pv_poly_saw(vs->ph3, d3);

        /* Source B: Icy crystalline vocal formant modulator */
        float glot = sig_a + 0.08f * pv_rng_uni(rng);
        float g1 = fm_tanf(FM_PI * pv_clampf(620.0f + 0.30f * dt1 * fs, 180.0f, fs * 0.36f) / fs);
        float a1 = 1.0f / (1.0f + g1 * (g1 + 0.26f));
        float v1 = a1 * vs->f1_s1 + g1 * a1 * (glot - vs->f1_s2);
        float v2 = vs->f1_s2 + g1 * v1;
        vs->f1_s1 = pv_clampf(2.0f * v1 - vs->f1_s1, -6.0f, 6.0f);
        vs->f1_s2 = pv_clampf(2.0f * v2 - vs->f1_s2, -6.0f, 6.0f);

        float g2 = fm_tanf(FM_PI * pv_clampf(2350.0f + 0.40f * dt1 * fs, 500.0f, fs * 0.42f) / fs);
        float a2 = 1.0f / (1.0f + g2 * (g2 + 0.22f));
        float u1 = a2 * vs->f2_s1 + g2 * a2 * (glot - vs->f2_s2);
        float u2 = vs->f2_s2 + g2 * u1;
        vs->f2_s1 = pv_clampf(2.0f * u1 - vs->f2_s1, -6.0f, 6.0f);
        vs->f2_s2 = pv_clampf(2.0f * u2 - vs->f2_s2, -6.0f, 6.0f);

        float ice = ((d4 < 0.45f) ? (0.42f * fm_sin_turns(vs->ph4)) : 0.0f)
                  + ((d5 < 0.45f) ? ((0.30f + 0.20f * vs->tr_env) * fm_sin_turns(vs->ph5)) : 0.0f);
        sig_b = 0.45f * v1 + 0.55f * u1 + ice + 0.06f * vs->tr_env * pv_rng_uni(rng);
        break;
    }
    case PV_SRC_MORPH_SUB_MTL: {
        float d2 = pv_clampf(dt1 * 0.5f, 1e-5f, 0.44f);
        float d3 = pv_clampf(dt1 * 1.0055f, 1e-5f, 0.44f);
        float d4 = dt1 * 1.4142f;
        float d5 = dt1 * 2.3170f;
        vs->ph2 = pv_wrap01(vs->ph2 + d2);
        vs->ph3 = pv_wrap01(vs->ph3 + d3);
        vs->ph4 = pv_wrap01(vs->ph4 + (d4 < 0.48f ? d4 : 0.0f));
        vs->ph5 = pv_wrap01(vs->ph5 + (d5 < 0.48f ? d5 : 0.0f));

        /* Source A: Heavy sub-octave + detuned saw carrier */
        sig_a = 0.48f * pv_poly_saw(vs->ph, dt1)
              + 0.34f * pv_poly_saw(vs->ph3, d3)
              + 0.32f * fm_sin_turns(vs->ph2);

        /* Source B: Metallic FM inharmonic plate + dual bandpass resonant nodes */
        float m_fm = fm_sin_turns(vs->ph4);
        float mtl_raw = ((d4 < 0.45f) ? 0.55f * m_fm : 0.0f)
                      + ((d5 < 0.45f) ? 0.50f * fm_sin_turns(vs->ph5 + 0.24f * m_fm) : 0.0f)
                      + 0.12f * pv_poly_pulse(vs->ph, dt1, 0.22f);
        float g1 = fm_tanf(FM_PI * pv_clampf(920.0f + 0.55f * dt1 * fs, 220.0f, fs * 0.38f) / fs);
        float a1 = 1.0f / (1.0f + g1 * (g1 + 0.20f));
        float v1 = a1 * vs->f1_s1 + g1 * a1 * (mtl_raw - vs->f1_s2);
        float v2 = vs->f1_s2 + g1 * v1;
        vs->f1_s1 = pv_clampf(2.0f * v1 - vs->f1_s1, -6.0f, 6.0f);
        vs->f1_s2 = pv_clampf(2.0f * v2 - vs->f1_s2, -6.0f, 6.0f);

        float g2 = fm_tanf(FM_PI * pv_clampf(3100.0f + 0.35f * dt1 * fs, 700.0f, fs * 0.42f) / fs);
        float a2 = 1.0f / (1.0f + g2 * (g2 + 0.24f));
        float u1 = a2 * vs->f2_s1 + g2 * a2 * (mtl_raw - vs->f2_s2);
        float u2 = vs->f2_s2 + g2 * u1;
        vs->f2_s1 = pv_clampf(2.0f * u1 - vs->f2_s1, -6.0f, 6.0f);
        vs->f2_s2 = pv_clampf(2.0f * u2 - vs->f2_s2, -6.0f, 6.0f);

        sig_b = 0.45f * mtl_raw + 0.55f * v1 + 0.48f * u1;
        break;
    }
    case PV_SRC_MORPH_CHR_VOD: {
        float d2 = pv_clampf(dt1 * 0.9952f, 1e-5f, 0.44f);
        float d3 = pv_clampf(dt1 * 1.0048f, 1e-5f, 0.44f);
        float d4 = dt1 * 1.498f;
        float d5 = dt1 * 3.1416f;
        vs->ph2 = pv_wrap01(vs->ph2 + d2);
        vs->ph3 = pv_wrap01(vs->ph3 + d3);
        vs->ph4 = pv_wrap01(vs->ph4 + (d4 < 0.48f ? d4 : 0.0f));
        vs->ph5 = pv_wrap01(vs->ph5 + (d5 < 0.48f ? d5 : 0.0f));

        /* Source A: Lush choir pulse-saw ensemble */
        float raw_a = 0.48f * pv_poly_pulse(vs->ph, dt1, 0.30f)
                    + 0.30f * pv_poly_saw(vs->ph2, d2)
                    + 0.30f * pv_poly_saw(vs->ph3, d3);
        float g1 = fm_tanf(FM_PI * pv_clampf(480.0f + 0.25f * dt1 * fs, 160.0f, fs * 0.34f) / fs);
        float a1 = 1.0f / (1.0f + g1 * (g1 + 0.35f));
        float v1 = a1 * vs->f1_s1 + g1 * a1 * (raw_a - vs->f1_s2);
        float v2 = vs->f1_s2 + g1 * v1;
        vs->f1_s1 = pv_clampf(2.0f * v1 - vs->f1_s1, -6.0f, 6.0f);
        vs->f1_s2 = pv_clampf(2.0f * v2 - vs->f1_s2, -6.0f, 6.0f);
        sig_a = 0.55f * raw_a + 0.45f * v1;

        /* Source B: Dark abyssal void resonator + fifth/pi partials + breath */
        float void_in = 0.45f * fm_sin_turns(vs->ph)
                      + ((d4 < 0.45f) ? 0.38f * fm_sin_turns(vs->ph4) : 0.0f)
                      + ((d5 < 0.45f) ? 0.28f * fm_sin_turns(vs->ph5) : 0.0f)
                      + 0.14f * pv_rng_uni(rng);
        float sweep_f = 360.0f + 680.0f * (0.5f + 0.5f * fm_sin_turns(vs->ph2 * 0.25f + vs->tr_env));
        float g2 = fm_tanf(FM_PI * pv_clampf(sweep_f, 160.0f, fs * 0.36f) / fs);
        float a2 = 1.0f / (1.0f + g2 * (g2 + 0.24f));
        float u1 = a2 * vs->f2_s1 + g2 * a2 * (void_in - vs->f2_s2);
        float u2 = vs->f2_s2 + g2 * u1;
        vs->f2_s1 = pv_clampf(2.0f * u1 - vs->f2_s1, -6.0f, 6.0f);
        vs->f2_s2 = pv_clampf(2.0f * u2 - vs->f2_s2, -6.0f, 6.0f);
        sig_b = 0.65f * u1 + 0.35f * void_in;
        break;
    }
    case PV_SRC_MORPH_SC_ABYS:
    default: {
        float d2 = pv_clampf(dt1 * 1.0045f, 1e-5f, 0.44f);
        float d3 = pv_clampf(dt1 * 0.5f, 1e-5f, 0.44f);
        float d4 = dt1 * 1.498f;
        float d5 = dt1 * 2.756f;
        vs->ph2 = pv_wrap01(vs->ph2 + d2);
        vs->ph3 = pv_wrap01(vs->ph3 + d3);
        vs->ph4 = pv_wrap01(vs->ph4 + (d4 < 0.48f ? d4 : 0.0f));
        vs->ph5 = pv_wrap01(vs->ph5 + (d5 < 0.48f ? d5 : 0.0f));

        /* Source A: Bold polyphonic abyssal carrier */
        sig_a = 0.46f * pv_poly_saw(vs->ph, dt1)
              + 0.34f * pv_poly_saw(vs->ph2, d2)
              + 0.28f * fm_sin_turns(vs->ph3);

        /* Source B fallback: Built-in dark abyssal harmonic exciter (active when sidechain silent) */
        float abys_in = 0.42f * fm_sin_turns(vs->ph3)
                      + ((d4 < 0.45f) ? 0.38f * fm_sin_turns(vs->ph4) : 0.0f)
                      + ((d5 < 0.45f) ? 0.32f * fm_sin_turns(vs->ph5) : 0.0f)
                      + 0.10f * pv_rng_uni(rng);
        float g1 = fm_tanf(FM_PI * pv_clampf(420.0f + 0.22f * dt1 * fs, 150.0f, fs * 0.34f) / fs);
        float a1 = 1.0f / (1.0f + g1 * (g1 + 0.26f));
        float v1 = a1 * vs->f1_s1 + g1 * a1 * (abys_in - vs->f1_s2);
        float v2 = vs->f1_s2 + g1 * v1;
        vs->f1_s1 = pv_clampf(2.0f * v1 - vs->f1_s1, -6.0f, 6.0f);
        vs->f1_s2 = pv_clampf(2.0f * v2 - vs->f1_s2, -6.0f, 6.0f);

        float g2 = fm_tanf(FM_PI * pv_clampf(1850.0f + 0.35f * dt1 * fs, 450.0f, fs * 0.40f) / fs);
        float a2 = 1.0f / (1.0f + g2 * (g2 + 0.28f));
        float u1 = a2 * vs->f2_s1 + g2 * a2 * (abys_in - vs->f2_s2);
        float u2 = vs->f2_s2 + g2 * u1;
        vs->f2_s1 = pv_clampf(2.0f * u1 - vs->f2_s1, -6.0f, 6.0f);
        vs->f2_s2 = pv_clampf(2.0f * u2 - vs->f2_s2, -6.0f, 6.0f);

        sig_b = 0.52f * v1 + 0.44f * u1 + 0.24f * abys_in;
        break;
    }
    }

    vs->tr_env *= 0.9985f;
    *out_a = sig_a * vs->vel01;
    *out_b = sig_b * vs->vel01;
}

/* Process one 1024-pt STFT analysis -> phase-vocoder spectral frame -> stereo synthesis OLA hop */
static void pv_process_frame(phase_voc_part_t *pm, uint32_t src,
                             float frz01, float blur01, float form_semi,
                             float pbin_semi, float robo01, float tilt_bi, float wid01)
{
    float x_win[PVOC_N];
    float sp_re[PVOC_BINS], sp_im[PVOC_BINS];
    float mag_a[PVOC_BINS], dphi_a[PVOC_BINS];
    float mag_w[PVOC_BINS], dphi_w[PVOC_BINS];
    float env[PVOC_BINS];
    float l_re[PVOC_BINS], l_im[PVOC_BINS];
    float r_re[PVOC_BINS], r_im[PVOC_BINS];
    float out_t[PVOC_N];
    uint32_t k;

    /* 1. Extract circular 1024-sample window ending at in_pos */
    uint32_t rpos = pm->in_pos;
    double sq_in = 0.0;
    for (k = 0u; k < PVOC_N; k++) {
        float s = pm->in_ring[(rpos + k) & (PVOC_N - 1u)];
        x_win[k] = s * pv_hann(k);
        sq_in += (double)(s * s);
    }
    float frame_rms = fm_sqrtf((float)(sq_in * (1.0 / (double)PVOC_N)));

    /* 2. Forward 1024-pt Real FFT */
    pv_rfft1024_fwd(x_win, sp_re, sp_im);

    /* 3. Analysis magnitude + instantaneous frequency (turns per hop) */
    const float hop_turns = (float)PVOC_HOP * (1.0f / (float)PVOC_N); /* 0.25 */
    for (k = 0u; k < PVOC_BINS; k++) {
        float re = sp_re[k];
        float im = sp_im[k];
        float mag = fm_sqrtf(re * re + im * im);
        float phi = pv_atan2_turns(im, re);
        float expect = (float)k * hop_turns;
        float dp = pv_wrap_pm05(phi - pm->prev_phi[k] - expect);
        pm->prev_phi[k] = phi;
        mag_a[k] = mag;
        dphi_a[k] = expect + dp;
    }

    /* 4. Spectral Freeze capture & crossfade (tracks rising attack to capture full harmonic body) */
    if (frz01 > 0.02f) {
        if (!pm->frz_captured && frame_rms > 0.002f) {
            if (frame_rms >= pm->frz_peak_rms * 0.92f || pm->frz_cnt == 0u) {
                for (k = 0u; k < PVOC_BINS; k++) {
                    pm->frz_mag[k] = mag_a[k];
                    pm->frz_dphi[k] = dphi_a[k];
                }
                if (frame_rms > pm->frz_peak_rms)
                    pm->frz_peak_rms = frame_rms;
            }
            pm->frz_cnt++;
            if ((pm->frz_peak_rms >= 0.06f && pm->frz_cnt >= 6u) || pm->frz_cnt >= 14u)
                pm->frz_captured = 1u;
        }
    } else {
        pm->frz_captured = 0u;
        pm->frz_cnt = 0u;
        pm->frz_peak_rms = 0.0f;
    }

    float frz_mix = (pm->frz_cnt > 0u) ? frz01 : 0.0f;
    for (k = 0u; k < PVOC_BINS; k++) {
        mag_w[k]  = mag_a[k] + frz_mix * (pm->frz_mag[k] - mag_a[k]);
        dphi_w[k] = dphi_a[k] + frz_mix * (pm->frz_dphi[k] - dphi_a[k]);
    }

    /* 5. Spectral Blur (exponential smoothing across FFT frames) */
    float blur_a = 1.0f - 0.94f * blur01;
    if (blur01 > 0.01f && frame_rms < 0.001f && frz_mix < 0.05f)
        blur_a = fm_maxf(blur_a, 0.14f);
    for (k = 0u; k < PVOC_BINS; k++) {
        pm->blur_mag[k] += blur_a * (mag_w[k] - pm->blur_mag[k]);
        mag_w[k] = pm->blur_mag[k];
        if (blur01 > 0.02f)
            dphi_w[k] += 0.018f * blur01 * pv_rng_uni(&pm->rng);
    }

    /* 6. Dual-Source Structural Spectral Morphing + SMS (src >= 8) OR Classic Formant Shift (src < 8) */
    if (src >= PV_SRC_MORPH_VOX_ICE) {
        static const uint16_t pv_band_edges[17] = {
            1u, 2u, 4u, 6u, 9u, 13u, 19u, 27u, 38u, 53u, 74u, 103u, 143u, 198u, 275u, 380u, 513u
        };
        float ba[16], bb[16], bbs[16];
        uint32_t b;

        /* 6a. Source B 1024-pt Real-FFT reusing transient buffers x_win & l_re/l_im (zero extra stack!) */
        for (k = 0u; k < PVOC_N; k++) {
            float sb = pv_s16f(pm->in_ring_b[(rpos + k) & (PVOC_N - 1u)]);
            x_win[k] = sb * pv_hann(k);
        }
        pv_rfft1024_fwd(x_win, l_re, l_im);
        for (k = 0u; k < PVOC_BINS; k++)
            r_re[k] = fm_sqrtf(l_re[k] * l_re[k] + l_im[k] * l_im[k]);

        /* 6b. 16-band perceptual spectral envelope extraction for Source A (mag_w) and Source B (r_re) */
        for (b = 0u; b < 16u; b++) {
            uint32_t k0 = pv_band_edges[b];
            uint32_t k1 = pv_band_edges[b + 1u];
            float sa = 0.0f, sb = 0.0f;
            float cnt = (float)(k1 - k0);
            for (k = k0; k < k1; k++) {
                sa += mag_w[k] * mag_w[k];
                sb += r_re[k] * r_re[k];
            }
            ba[b] = fm_sqrtf(sa / cnt);
            bb[b] = fm_sqrtf(sb / cnt);
        }
        for (b = 0u; b < 16u; b++) {
            float prev_b = bb[(b > 0u) ? (b - 1u) : 0u];
            float next_b = bb[(b < 15u) ? (b + 1u) : 15u];
            float sm_w = 0.38f * blur01;
            bbs[b] = (1.0f - sm_w) * bb[b] + 0.5f * sm_w * (prev_b + next_b);
        }

        /* Interpolate 16-band envelopes to all 513 bins: env[] = Source A env, r_im[] = Source B env */
        env[0] = ba[0];
        r_im[0] = bbs[0];
        for (b = 0u; b < 16u; b++) {
            uint32_t k0 = pv_band_edges[b];
            uint32_t k1 = pv_band_edges[b + 1u];
            float a0 = ba[b], a1 = (b < 15u) ? ba[b + 1u] : ba[15] * 0.85f;
            float b0 = bbs[b], b1 = (b < 15u) ? bbs[b + 1u] : bbs[15] * 0.85f;
            float inv_len = 1.0f / (float)(k1 - k0);
            for (k = k0; k < k1; k++) {
                float mu = (float)(k - k0) * inv_len;
                env[k]  = a0 + mu * (a1 - a0);
                r_im[k] = b0 + mu * (b1 - b0);
            }
        }

        /* 6c. Energy-normalized Dual-Source Structural Spectral Morphing + FORMANT warp */
        double ea_sum = 0.0, eb_sum = 0.0;
        for (k = 1u; k < PVOC_BINS; k++) {
            ea_sum += (double)(env[k] * env[k]);
            eb_sum += (double)(r_im[k] * r_im[k]);
        }
        float rms_a = fm_sqrtf((float)(ea_sum * (1.0 / (double)(PVOC_BINS - 1u))));
        float rms_b = fm_sqrtf((float)(eb_sum * (1.0 / (double)(PVOC_BINS - 1u))));

        if (rms_a > 1e-6f && rms_b > 1e-6f) {
            float inv_ra = 1.0f / rms_a;
            float inv_rb = 1.0f / rms_b;
            float f_ratio = fm_exp2f(-form_semi * (1.0f / 12.0f));
            float morph_mix = pv_clampf(0.84f + 0.16f * (1.0f - blur01) - 0.14f * frz_mix, 0.58f, 1.0f);

            for (k = 1u; k < PVOC_BINS; k++) {
                float fk = (float)k * f_ratio;
                uint32_t i0 = (uint32_t)fk;
                float eb_sh;
                if (i0 >= PVOC_BINS - 1u) {
                    eb_sh = r_im[PVOC_BINS - 1u] * 0.25f;
                } else if (i0 < 1u) {
                    eb_sh = r_im[1];
                } else {
                    float mu = fk - (float)i0;
                    eb_sh = r_im[i0] + mu * (r_im[i0 + 1u] - r_im[i0]);
                }
                float na = env[k] * inv_ra;
                float nb = eb_sh * inv_rb;
                float m_gain = pv_clampf((nb + 0.08f) / (na + 0.12f), 0.16f, 4.20f);
                mag_w[k] *= 1.0f + morph_mix * (m_gain - 1.0f);
            }
        }

        /* 6d. SMS (Sinusoidal Modeling Synthesis) Harmonic-Peak vs. Stochastic Residual Sculpting */
        for (k = 0u; k < PVOC_BINS; k++)
            r_re[k] = mag_w[k];
        for (k = 1u; k < PVOC_BINS - 1u; k++) {
            float nbr = 0.5f * (r_re[k - 1u] + r_re[k + 1u]);
            float pk_r = r_re[k] / (nbr + 1e-5f);
            float p_sc = pv_clampf((pk_r - 1.05f) * 1.45f, 0.0f, 1.0f);
            float dp_d = fm_fabsf(pv_wrap_pm05(dphi_w[k] - dphi_w[k - 1u]));
            float c_sc = pv_clampf(1.0f - dp_d * 3.5f, 0.0f, 1.0f);
            float harm_w = pv_clampf(0.65f * p_sc + 0.35f * c_sc, 0.0f, 1.0f);

            float harm_part = r_re[k] * harm_w;
            float res_part  = r_re[k] * (1.0f - harm_w);
            float harm_g = 1.0f + 0.85f * robo01;
            float res_g  = (robo01 < 0.30f)
                         ? (1.0f + 0.45f * (0.30f - robo01))
                         : pv_clampf(1.0f - 0.85f * ((robo01 - 0.30f) * 1.43f), 0.15f, 1.0f);

            mag_w[k] = harm_part * harm_g + res_part * res_g;
            if (robo01 < 0.72f)
                dphi_w[k] += (1.0f - harm_w) * (1.0f - robo01) * 0.09f * pv_rng_uni(&pm->rng);
        }
    } else if (fm_fabsf(form_semi) > 0.15f) {
        const int32_t win_r = 7;
        for (k = 0u; k < PVOC_BINS; k++) {
            float sum = 0.0f;
            float wsum = 0.0f;
            int32_t d;
            for (d = -win_r; d <= win_r; d++) {
                int32_t idx = (int32_t)k + d;
                if (idx >= 1 && idx < (int32_t)PVOC_BINS) {
                    float w = 1.0f - (float)(d < 0 ? -d : d) * (1.0f / (float)(win_r + 1));
                    sum += mag_w[idx] * w;
                    wsum += w;
                }
            }
            env[k] = (wsum > 0.0f) ? (sum / wsum) : mag_w[k];
        }
        float f_ratio = fm_exp2f(-form_semi * (1.0f / 12.0f));
        for (k = 1u; k < PVOC_BINS; k++) {
            float fk = (float)k * f_ratio;
            uint32_t i0 = (uint32_t)fk;
            float env_sh;
            if (i0 >= PVOC_BINS - 1u) {
                env_sh = env[PVOC_BINS - 1u] * 0.25f;
            } else {
                float mu = fk - (float)i0;
                env_sh = env[i0] + mu * (env[i0 + 1u] - env[i0]);
            }
            /* v5.38: floor-weight formant-shift ratio gain so empty noise bins are never boosted 3.8x */
            float mag_w_gate = (env[k] > 0.008f) ? 1.0f : (env[k] * (1.0f / 0.008f));
            float raw_g = env_sh / (env[k] + 0.0035f);
            float gain = pv_clampf(1.0f + mag_w_gate * (raw_g - 1.0f), 0.25f, 2.40f);
            mag_w[k] *= gain;
        }
    }

    /* 7. Pitch / Bin Shift (+-12 semitones; exact bypass at 0) */
    if (fm_fabsf(pbin_semi) > 0.12f) {
        float p_ratio = fm_exp2f(pbin_semi * (1.0f / 12.0f));
        float inv_pr = 1.0f / p_ratio;
        float tmp_m[PVOC_BINS], tmp_d[PVOC_BINS];
        for (k = 0u; k < PVOC_BINS; k++) {
            tmp_m[k] = mag_w[k];
            tmp_d[k] = dphi_w[k];
        }
        for (k = 1u; k < PVOC_BINS; k++) {
            float fk = (float)k * inv_pr;
            uint32_t i0 = (uint32_t)fk;
            if (i0 >= PVOC_BINS - 1u) {
                mag_w[k] = 0.0f;
                dphi_w[k] = (float)k * hop_turns;
            } else {
                float mu = fk - (float)i0;
                mag_w[k]  = tmp_m[i0] + mu * (tmp_m[i0 + 1u] - tmp_m[i0]);
                dphi_w[k] = (tmp_d[i0] + mu * (tmp_d[i0 + 1u] - tmp_d[i0])) * p_ratio;
            }
        }
    }

    /* 8. Spectral Tilt & Odd/Even Harmonic Comb + Spectral Energy Makeup */
    float comb_amt = 0.0f;
    if (src == PV_SRC_GLASS || src == PV_SRC_SONAR)
        comb_amt = 0.32f;
    if (robo01 > 0.1f)
        comb_amt = fm_maxf(comb_amt, 0.38f * robo01);

    double e_before = 0.0, e_after = 0.0;
    for (k = 1u; k < PVOC_BINS; k++)
        e_before += (double)(mag_a[k] * mag_a[k]);

    for (k = 1u; k < PVOC_BINS; k++) {
        float oct = fm_log2f((float)k * (1.0f / 8.0f));
        float tilt_g = fm_exp2f(pv_clampf(tilt_bi * 0.36f * oct, -2.6f, 2.4f));
        float comb = 1.0f - comb_amt * ((k & 1u) ? 0.0f : 0.65f);
        mag_w[k] *= tilt_g * comb;
        e_after += (double)(mag_w[k] * mag_w[k]);
    }
    if (e_after > 1e-9 && e_before > 1e-9) {
        float makeup_raw = pv_clampf(fm_sqrtf((float)(e_before / e_after)), 0.80f, 1.40f);
        float target_m = 1.0f + 0.65f * (makeup_raw - 1.0f);
        if (pm->makeup_sm <= 0.0f)
            pm->makeup_sm = 1.0f;
        pm->makeup_sm += 0.25f * (target_m - pm->makeup_sm);
        float blend_m = pv_clampf(pm->makeup_sm, 0.80f, 1.40f);
        for (k = 1u; k < PVOC_BINS; k++)
            mag_w[k] *= blend_m;
    }

    /* 9. Robotize (Schroeder low-crest phase locking) & Stereo Phase Decorrelation */
    float rob_lock = pv_clampf(robo01 * 2.0f, 0.0f, 1.0f);
    float rob_zero = pv_clampf((robo01 - 0.35f) * 1.54f, 0.0f, 1.0f);

    /* Zero DC bin */
    l_re[0] = l_im[0] = 0.0f;
    r_re[0] = r_im[0] = 0.0f;

    for (k = 1u; k < PVOC_BINS; k++) {
        float dp_k = dphi_w[k];
        /* Metallic harmonic quantization pulls dphi toward integer/half-bin hop increments */
        if (rob_lock > 0.01f) {
            float q_dp = fm_floorf(dp_k * 2.0f + 0.5f) * 0.5f;
            dp_k += rob_lock * (q_dp - dp_k);
        }
        float phi_adv = pv_wrap_pm05(pm->syn_phi[k] + dp_k);
        /* Schroeder static phase target creates crisp frame-rate robotization with low crest factor */
        float phi_sch = pv_wrap_pm05(0.5f * (float)k * (float)(k + 1u) * (1.0f / (float)PVOC_N));
        float phi_syn = pv_wrap_pm05(phi_adv + rob_zero * pv_wrap_pm05(phi_sch - phi_adv));
        pm->syn_phi[k] = phi_syn;

        /* Antisymmetric bin-wise stereo phase decorrelation (tapered at low bins for bass solidity) */
        float bass_taper = (k < 5u) ? ((float)k * 0.20f) : 1.0f;
        float h = (float)k * 0.61803399f;
        h = h - fm_floorf(h) - 0.5f;
        float d_st = h * wid01 * bass_taper * 0.85f;

        float phi_l = phi_syn + d_st;
        float phi_r = phi_syn - d_st;
        float m_k = mag_w[k];
        if (k == PVOC_HALF) {
            l_re[k] = m_k * pv_cos_turns(phi_l);
            l_im[k] = 0.0f;
            r_re[k] = m_k * pv_cos_turns(phi_r);
            r_im[k] = 0.0f;
        } else {
            l_re[k] = m_k * pv_cos_turns(phi_l);
            l_im[k] = m_k * fm_sin_turns(phi_l);
            r_re[k] = m_k * pv_cos_turns(phi_r);
            r_im[k] = m_k * fm_sin_turns(phi_r);
        }
    }

    /* 10. Inverse 1024-pt Real FFTs -> 4x OLA Hann synthesis window (norm = 1 / 1.5) */
    const float ola_norm = 1.0f / 1.5f;
    uint32_t wpos = pm->ola_pos;

    pv_rfft1024_inv(l_re, l_im, out_t);
    for (k = 0u; k < PVOC_N; k++)
        pm->ola_l[(wpos + k) & (PVOC_N - 1u)] += out_t[k] * pv_hann(k) * ola_norm;

    pv_rfft1024_inv(r_re, r_im, out_t);
    for (k = 0u; k < PVOC_N; k++)
        pm->ola_r[(wpos + k) & (PVOC_N - 1u)] += out_t[k] * pv_hann(k) * ola_norm;
}

static __attribute__((noinline)) void pv_prime_ring(phase_voc_part_t *pm, const pvoc_vst_t *src_vs,
                                                    uint32_t src_idx, float prime_dt, float prime_amp, float fs)
{
    pvoc_vst_t tmp_vs = *src_vs;
    uint32_t warm_rng = pm->rng ^ 0xA55A1234u;
    float w_buf[PVOC_N], w_re[PVOC_BINS], w_im[PVOC_BINS];
    uint32_t wi;

    for (wi = 0u; wi < PVOC_N; wi++) {
        float ramp = (wi < PVOC_HOP)
                   ? (0.5f * (1.0f - pv_cos_turns((float)wi * (0.5f / (float)PVOC_HOP))))
                   : 1.0f;
        float amp_w = ramp * prime_amp;
        if (src_idx < PV_SRC_MORPH_VOX_ICE) {
            pm->in_ring[pm->in_pos] = pv_exc_sample(&tmp_vs, src_idx, prime_dt, fs, &warm_rng) * amp_w;
        } else {
            float sa = 0.0f, sb = 0.0f;
            pv_exc_morph_sample(&tmp_vs, src_idx, prime_dt, fs, &warm_rng, &sa, &sb);
            pm->in_ring[pm->in_pos] = sa * amp_w;
            pm->in_ring_b[pm->in_pos] = pv_f2s16(sb * amp_w);
        }
        pm->in_pos = (uint16_t)((pm->in_pos + 1u) & (PVOC_N - 1u));
    }

    for (wi = 0u; wi < PVOC_N; wi++)
        w_buf[wi] = pm->in_ring[(pm->in_pos + wi) & (PVOC_N - 1u)] * pv_hann(wi);
    pv_rfft1024_fwd(w_buf, w_re, w_im);
    for (wi = 0u; wi < PVOC_BINS; wi++) {
        float re = w_re[wi], im = w_im[wi];
        pm->prev_phi[wi] = pv_atan2_turns(im, re);
        pm->syn_phi[wi]  = pm->prev_phi[wi];
        pm->blur_mag[wi] = fm_sqrtf(re * re + im * im) * 0.65f;
    }

    for (wi = 0u; wi < PVOC_HOP; wi++) {
        if (src_idx < PV_SRC_MORPH_VOX_ICE) {
            pm->in_ring[pm->in_pos] = pv_exc_sample(&tmp_vs, src_idx, prime_dt, fs, &warm_rng) * prime_amp;
        } else {
            float sa = 0.0f, sb = 0.0f;
            pv_exc_morph_sample(&tmp_vs, src_idx, prime_dt, fs, &warm_rng, &sa, &sb);
            pm->in_ring[pm->in_pos] = sa * prime_amp;
            pm->in_ring_b[pm->in_pos] = pv_f2s16(sb * prime_amp);
        }
        pm->in_pos = (uint16_t)((pm->in_pos + 1u) & (PVOC_N - 1u));
    }
}

static void phase_voc_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    phase_voc_part_t *pm;
    pvoc_vst_t *vs;
    const int16_t *p = t->p;

    if (ti >= NPART)
        ti %= NPART;
    if (vi >= PVOC_POLY)
        return;
    pv_ensure_twiddle();

    pm = (phase_voc_part_t *)ENG_MEM(ti);
    if (!pm->inited) {
        memset(pm, 0, sizeof *pm);
        pm->inited = 1u;
        pm->rng = 0x50564F43u ^ (ti * 2654435761u);
        pm->hop_cnt = PVOC_HOP - CTL;
        pm->last_blk_id = ul_blk_id - 1u;
        pm->rms_env = 0.08f;
        pm->makeup_sm = 1.0f;
        pm->last_note = v->note;
        pm->prime_vi = (uint8_t)vi;
        ul_tpt_smooth_snap(&pm->sm_frz,  (float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&pm->sm_blur, (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&pm->sm_form, (float)clamp(p[P_E3], -64, 63) * (24.0f / 63.0f));
        ul_tpt_smooth_snap(&pm->sm_pbin, (float)clamp(p[P_E4], -64, 63) * (12.0f / 63.0f));
        ul_tpt_smooth_snap(&pm->sm_robo, (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&pm->sm_tilt, (float)clamp(p[P_E6], -64, 63) * (1.0f / 63.0f));
        ul_tpt_smooth_snap(&pm->sm_wid,  (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f));
    } else {
        uint32_t k, other_active = 0u, other_held = 0u;
        for (k = 0u; k < PVOC_POLY; k++) {
            if (k == vi)
                continue;
            if (t->v[k].active && t->v[k].stage != 0u) {
                other_active++;
                if (t->v[k].gate)
                    other_held++;
            }
        }
        int frz_on = (p[P_E1] > 2);
        int mono_mode = (p[P_VOICE] != V_POLY);
        int pitch_changed = (v->note != pm->last_note);
        int from_silence = (other_active == 0u && v->env == 0);
        int staccato_retrig = (other_held == 0u && v->env == 0 && (pitch_changed || frz_on));
        int mono_note_chg = (mono_mode && pitch_changed);

        if (from_silence || staccato_retrig || mono_note_chg || (frz_on && pitch_changed)) {
            pm->frz_captured = 0u;
            pm->frz_cnt = 0u;
            pm->frz_peak_rms = 0.0f;
        }

        if (from_silence || staccato_retrig || mono_note_chg) {
            pm->fade_l = pm->last_out_l;
            pm->fade_r = pm->last_out_r;
            pm->fade_rem = 64u;

            memset(pm->in_ring, 0, sizeof pm->in_ring);
            memset(pm->in_ring_b, 0, sizeof pm->in_ring_b);
            memset(pm->ola_l, 0, sizeof pm->ola_l);
            memset(pm->ola_r, 0, sizeof pm->ola_r);
            memset(pm->prev_phi, 0, sizeof pm->prev_phi);
            memset(pm->syn_phi, 0, sizeof pm->syn_phi);
            memset(pm->blur_mag, 0, sizeof pm->blur_mag);
            memset(pm->exc_acc, 0, sizeof pm->exc_acc);
            memset(pm->exc_b_acc, 0, sizeof pm->exc_b_acc);
            pm->dc_xl = pm->dc_yl = 0.0f;
            pm->dc_xr = pm->dc_yr = 0.0f;
            pm->adaa_l_x1 = pm->adaa_l_F1 = 0.0f;
            pm->adaa_r_x1 = pm->adaa_r_F1 = 0.0f;
            pm->in_pos = 0u;
            pm->ola_pos = 0u;
            pm->hop_cnt = PVOC_HOP - CTL;
            pm->primed = 0u;
            pm->env_gate = 0.0f;
            pm->sc_env = 0.0f;
            pm->makeup_sm = 1.0f;
            if (pm->rms_env < 0.08f)
                pm->rms_env = 0.08f;
            pm->max_amp_blk = 0.0f;

            for (k = 0u; k < PVOC_POLY; k++) {
                if (k != vi && (!t->v[k].gate || mono_mode))
                    pm->v[k].muted = 1u;
            }
        } else if (frz_on && pitch_changed) {
            for (k = 0u; k < PVOC_BINS; k++)
                pm->blur_mag[k] *= 0.35f;
        }
        pm->last_note = v->note;
        pm->prime_vi = (uint8_t)vi;
    }

    pm->rendered_mask = 0u;

    vs = &pm->v[vi];
    if (!vs->inited) {
        memset(vs, 0, sizeof *vs);
        vs->inited = 1u;
    } else {
        vs->fade_l = pm->last_out_l;
        vs->fade_r = pm->last_out_r;
        vs->fade_rem = (pm->fade_rem > 0u) ? 0u : 64u;
        vs->f1_s1 = 0.0f;
        vs->f1_s2 = 0.0f;
        vs->f2_s1 = 0.0f;
        vs->f2_s2 = 0.0f;
    }

    /* Deterministic per-voice initial phase decorrelation for clean 4-note chords */
    vs->ph  = pv_wrap01((float)(vi & 7u) * 0.125f);
    vs->ph2 = pv_wrap01(vs->ph + 0.173f);
    vs->ph3 = pv_wrap01(vs->ph + 0.317f);
    vs->ph4 = pv_wrap01(vs->ph + 0.541f);
    vs->ph5 = pv_wrap01(vs->ph + 0.789f);
    vs->tr_env = 1.0f;
    vs->vel01 = pv_clampf((float)v->vel * (1.0f / 127.0f), 0.14f, 1.0f);
    pm->v[vi].muted = 0u;
}

static void phase_voc_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    phase_voc_part_t *pm;
    pvoc_vst_t *vs;
    const int16_t *p = t->p;
    float fs = (float)FS;
    uint32_t i;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= PVOC_POLY)
        return;
    if (ul_in_steal_fade)
        return;
    if (ti >= NPART)
        ti %= NPART;

    pm = (phase_voc_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    if (!pm->inited || !vs->inited)
        phase_voc_note_on(t, v);
    if (vs->muted)
        return;

    uint32_t src_idx = (uint32_t)clamp(p[P_E0], 0, (int)PVOC_SRC_N - 1);
    float cut_mod    = m ? ((float)m->cutoff * (1.0f / (127.0f * 256.0f))) : 0.0f;
    float shape_mod  = m ? ((float)(m->shape - (64 << 8)) * (0.5f / 16384.0f)) : 0.0f;

    float frz_tgt  = pv_clampf((float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float blur_tgt = pv_clampf((float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float form_tgt = pv_clampf((float)clamp(p[P_E3], -64, 63) * (24.0f / 63.0f) + shape_mod * 12.0f, -24.0f, 24.0f);
    float pbin_tgt = pv_clampf((float)clamp(p[P_E4], -64, 63) * (12.0f / 63.0f), -12.0f, 12.0f);
    float robo_tgt = pv_clampf((float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float tilt_tgt = pv_clampf((float)clamp(p[P_E6], -64, 63) * (1.0f / 63.0f) + cut_mod * 0.45f, -1.0f, 1.0f);
    float wid_tgt  = (p[P_VOICE] == V_MONO) ? 0.0f : pv_clampf((float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u)
        base_inc = 1u;
    float dt = pv_clampf((float)base_inc * (1.0f / 4294967296.0f), 1e-5f, 0.42f);

    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float d_amp = (amp1 - amp0) / (float)n;

    /* Deterministic audio-tick + voice-bitmask block guard (independent of voice allocation order) */
    int new_block = (pm->rendered_mask == 0u) ||
                    (pm->last_blk_id != ul_blk_id) ||
                    ((pm->rendered_mask & (1u << vi)) != 0u);

    if (new_block) {
        pm->rendered_mask = 0u;
        pm->last_blk_id = ul_blk_id;

        /* Pre-warm STFT analysis buffer with exact 2-frame (1280-sample) continuous priming */
        if (!pm->primed && (amp1 > 0.01f || amp0 > 0.01f)) {
            uint32_t pvi = (pm->prime_vi < PVOC_POLY && pm->v[pm->prime_vi].inited &&
                            t->v[pm->prime_vi].active && !pm->v[pm->prime_vi].muted)
                         ? (uint32_t)pm->prime_vi : vi;
            uint32_t prime_inc = (pvi == vi) ? base_inc : pitch_inc((uint32_t)clamp(t->v[pvi].pitch_cur, 0, 2047));
            if (prime_inc == 0u)
                prime_inc = 1u;
            float prime_dt = pv_clampf((float)prime_inc * (1.0f / 4294967296.0f), 1e-5f, 0.42f);
            float prime_amp = (pvi == vi)
                            ? fm_maxf(amp1, 0.15f)
                            : fm_maxf((float)t->v[pvi].env * (1.0f / 16777216.0f), 0.15f);
            pv_prime_ring(pm, &pm->v[pvi], src_idx, prime_dt, prime_amp, fs);
            pm->primed = 1u;
            pm->hop_cnt = PVOC_HOP - (uint16_t)n;
        }

        /* Step smoothers once per block at block rate */
        float g_sm = ul_tpt_smooth_G(65.0f, fs / (float)n);
        float frz_c  = ul_tpt_smooth_step(&pm->sm_frz,  frz_tgt,  g_sm);
        float blur_c = ul_tpt_smooth_step(&pm->sm_blur, blur_tgt, g_sm);
        float form_c = ul_tpt_smooth_step(&pm->sm_form, form_tgt, g_sm);
        float pbin_c = ul_tpt_smooth_step(&pm->sm_pbin, pbin_tgt, g_sm);
        float robo_c = ul_tpt_smooth_step(&pm->sm_robo, robo_tgt, g_sm);
        float tilt_c = ul_tpt_smooth_step(&pm->sm_tilt, tilt_tgt, g_sm);
        float wid_c  = ul_tpt_smooth_step(&pm->sm_wid,  wid_tgt,  g_sm);

        /* Push accumulated excitation from the previous block into STFT input ring(s) */
        for (i = 0u; i < n; i++) {
            pm->in_ring[pm->in_pos] = pm->exc_acc[i];
            pm->exc_acc[i] = 0.0f;
            if (src_idx >= PV_SRC_MORPH_VOX_ICE) {
                float eb = pm->exc_b_acc[i];
                pm->exc_b_acc[i] = 0.0f;
                if (src_idx == PV_SRC_MORPH_SC_ABYS) {
                    float sc = ul_sc_read_sample(ti, 0u, i);
                    float sc_abs = fm_fabsf(sc);
                    pm->sc_env += ((sc_abs > pm->sc_env) ? 0.025f : 0.0012f) * (sc_abs - pm->sc_env);
                    float sc_blend = pv_clampf((pm->sc_env - 0.0015f) * 35.0f, 0.0f, 1.0f);
                    eb = eb * (1.0f - sc_blend) + sc * (1.45f * sc_blend);
                }
                pm->in_ring_b[pm->in_pos] = pv_f2s16(eb);
            } else {
                pm->exc_b_acc[i] = 0.0f;
            }
            pm->in_pos = (uint16_t)((pm->in_pos + 1u) & (PVOC_N - 1u));
        }

        pm->hop_cnt += (uint16_t)n;
        if (pm->hop_cnt >= PVOC_HOP) {
            pm->hop_cnt -= (uint16_t)PVOC_HOP;
            pv_process_frame(pm, src_idx, frz_c, blur_c, form_c, pbin_c, robo_c, tilt_c, wid_c);
        }

        /* Read synthesized OLA samples, apply adaptive RMS leveler, DC blocker & ADAA1 soft limiter */
        float env_tgt = fm_maxf(pm->max_amp_blk, fm_maxf(amp0, amp1));
        pm->max_amp_blk = 0.0f;
        float vfs_scale = (float)VOICE_FS * (1.0f / 32768.0f) * 0.84f;

        for (i = 0u; i < n; i++) {
            uint16_t rp = pm->ola_pos;
            float sl = pm->ola_l[rp];
            float sr = pm->ola_r[rp];
            pm->ola_l[rp] = 0.0f;
            pm->ola_r[rp] = 0.0f;
            pm->ola_pos = (uint16_t)((rp + 1u) & (PVOC_N - 1u));

            /* Smooth gate follows max active voice ADSR so freeze cleanly releases on note-off */
            float eg_rate = (env_tgt > pm->env_gate) ? 0.015f : 0.0028f;
            pm->env_gate += eg_rate * (env_tgt - pm->env_gate);

            float sq = 0.5f * (sl * sl + sr * sr);
            pm->rms_env += 0.00085f * (sq - pm->rms_env);
            if (pm->rms_env < 0.08f)
                pm->rms_env = 0.08f;
            float rms_cur = fm_sqrtf(pm->rms_env);
            float agc_g = pv_clampf(0.58f / (0.06f + rms_cur), 0.75f, 1.65f);

            float in_l = sl * agc_g * (0.20f + 0.80f * pm->env_gate);
            float in_r = sr * agc_g * (0.20f + 0.80f * pm->env_gate);

            float dcl = in_l - pm->dc_xl + 0.9965f * pm->dc_yl;
            pm->dc_xl = in_l;
            pm->dc_yl = dcl;
            float dcr = in_r - pm->dc_xr + 0.9965f * pm->dc_yr;
            pm->dc_xr = in_r;
            pm->dc_yr = dcr;

            float sat_l = fm_tanh_adaa1(dcl * 1.15f, &pm->adaa_l_x1, &pm->adaa_l_F1);
            float sat_r = fm_tanh_adaa1(dcr * 1.15f, &pm->adaa_r_x1, &pm->adaa_r_F1);

            float out_s_l = pv_clampf(sat_l * vfs_scale, -0.43f, 0.43f);
            float out_s_r = pv_clampf(sat_r * vfs_scale, -0.43f, 0.43f);
            if (pm->fade_rem > 0u) {
                float a = (float)(64u - pm->fade_rem) * (1.0f / 64.0f);
                out_s_l = pm->fade_l + a * (out_s_l - pm->fade_l);
                out_s_r = pm->fade_r + a * (out_s_r - pm->fade_r);
                pm->fade_rem--;
            }
            pm->blk_l[i] = out_s_l;
            pm->blk_r[i] = out_s_r;
            pm->last_out_l = out_s_l;
            pm->last_out_r = out_s_r;
        }

        pm->dc_xl = pv_flushf(pm->dc_xl);
        pm->dc_yl = pv_flushf(pm->dc_yl);
        pm->dc_xr = pv_flushf(pm->dc_xr);
        pm->dc_yr = pv_flushf(pm->dc_yr);
        pm->rms_env = pv_flushf(pm->rms_env);
        if (pm->rms_env < 0.08f)
            pm->rms_env = 0.08f;
        pm->env_gate = pv_flushf(pm->env_gate);
        pm->sc_env = pv_flushf(pm->sc_env);
    }

    pm->rendered_mask |= (1u << vi);

    /* Accumulate this voice's pitch-tracked excitation for the STFT */
    if (amp1 > pm->max_amp_blk) pm->max_amp_blk = amp1;
    if (amp0 > pm->max_amp_blk) pm->max_amp_blk = amp0;
    if (src_idx < PV_SRC_MORPH_VOX_ICE) {
        for (i = 0u; i < n; i++) {
            float amp_cur = amp0 + d_amp * (float)i;
            if (vs->fade_rem > 0u) {
                amp_cur *= 1.0f - (float)vs->fade_rem * (1.0f / 64.0f);
                vs->fade_rem--;
            }
            float exc = pv_exc_sample(vs, src_idx, dt, fs, &pm->rng);
            pm->exc_acc[i] += exc * amp_cur;
        }
    } else {
        for (i = 0u; i < n; i++) {
            float amp_cur = amp0 + d_amp * (float)i;
            if (vs->fade_rem > 0u) {
                amp_cur *= 1.0f - (float)vs->fade_rem * (1.0f / 64.0f);
                vs->fade_rem--;
            }
            float exc_a = 0.0f, exc_b = 0.0f;
            pv_exc_morph_sample(vs, src_idx, dt, fs, &pm->rng, &exc_a, &exc_b);
            pm->exc_acc[i]   += exc_a * amp_cur;
            pm->exc_b_acc[i] += exc_b * amp_cur;
        }
    }

    /* Output the shared STFT block once per block (from the first active voice) */
    if (new_block) {
        for (i = 0u; i < n; i++) {
            out_l[i] += pm->blk_l[i];
            out_r[i] += pm->blk_r[i];
        }
    }
}

static void phase_voc_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    uint32_t i;

    if (!out || n == 0u || n > CTL)
        return;
    for (i = 0u; i < n; i++)
        fl[i] = fr[i] = 0.0f;
    phase_voc_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]);
        float sf = 0.5f * (fr[i] - fl[i]);
        out[i] += (int32_t)(mf >= 0.0f ? (mf * 32768.0f + 0.5f) : (mf * 32768.0f - 0.5f));
        if (vside) {
            int32_t ss = (int32_t)(sf >= 0.0f ? (sf * 32768.0f + 0.5f) : (sf * 32768.0f - 0.5f));
            vside[i] = ss;
            if (ss != 0)
                has_side = 1;
        }
    }
    if (has_side)
        ul_voice_side_commit();
}

/* 33 Curated Phase-Vocoder, Structural Spectral Morph & SMS Presets (ZERO "INIT"):
 * {SOURCE, FREEZE, BLUR, FORMANT, PITCH/BIN, ROBOTIZE, SPECTILT, STEREO_W}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t PHASE_VOC_PRESETS[N_PHASE_VOC_PRESETS] = {
    { "SPECTRAL FREEZE", { PV_SRC_SUPERSAW, 108,  74,   6,   0,  10,   8, 108 }, { 30, 96, 120, 84 }, 14, 0, FX(0, 42, 38, 86), PAT(5)  },
    { "GHOST CHOIR", { PV_SRC_CHOIR,     42,  86,  10,   0,   6, -10, 114 }, { 34, 96, 120, 86 }, 12, 0, FX(0, 40, 36, 88), PAT(5)  },
    { "GLASS FORMANT", { PV_SRC_GLASS,      0,  36,  28,   0,  16,  24,  96 }, {  2, 92, 108, 74 }, 18, 0, FX(0, 28, 36, 78), PAT(6)  },
    { "METAL VOCODER", { PV_SRC_SAW,        0,  22, -16,   0, 108,  14,  84 }, {  2, 86, 114, 42 }, 22, 0, FX(4, 24, 30, 56), PAT(1)  },
    { "CELLO SPECTRAL", { PV_SRC_CELLO,      0,  58,  -8,   0,   4,  -8,  82 }, { 24, 92, 118, 66 }, 16, 0, FX(0, 30, 26, 72), PAT(5)  },
    { "SUB SONAR",   { PV_SRC_SONAR,     68,  64, -18,   0,  24, -14, 104 }, {  0, 94,  98, 82 }, 18, 0, FX(0, 26, 44, 86), PAT(7)  },
    { "CYBER WHISPER", { PV_SRC_CHOIR,     18,  72,  22,   0,  86,  20, 108 }, { 16, 92, 114, 68 }, 16, 0, FX(2, 32, 38, 76), PAT(13) },
    { "GREGORIAN MORPH", { PV_SRC_CHOIR,     32,  78, -22,   0,   8, -18, 102 }, { 36, 96, 122, 84 }, 10, 0, FX(0, 36, 32, 88), PAT(5)  },
    { "CRYSTAL BLUR", { PV_SRC_BELL,      54, 112,  16,   0,  18,  28, 120 }, { 22, 96, 118, 86 }, 14, 0, FX(0, 44, 40, 88), PAT(5)  },
    { "BRASS SPECTRAL", { PV_SRC_SAW,        0,  28,  12,   0,  14,  18,  76 }, { 12, 88, 116, 46 }, 24, 0, FX(4, 22, 22, 54), PAT(4)  },
    { "SITAR FORMANT", { PV_SRC_CELLO,      0,  18,  34,   0,  36,  22,  86 }, {  0, 90,  88, 56 }, 24, 0, FX(0, 20, 34, 64), PAT(3)  },
    { "ICE ORGAN",   { PV_SRC_ORGAN,     24,  48,  14,   0,  12,  26,  94 }, {  4, 90, 120, 58 }, 16, 0, FX(0, 34, 30, 76), PAT(6)  },
    { "FROZEN BELLS", { PV_SRC_BELL,     118,  66,   8,   0,  28,  20, 116 }, {  2, 94, 112, 84 }, 18, 0, FX(0, 34, 42, 88), PAT(7)  },
    { "SPECTRAL BASS", { PV_SRC_SAW,        0,  26, -32,   0,  18, -28,  32 }, {  2, 84, 114, 34 }, 24, 1, FX(6, 10, 14, 28), PAT(2)  },

    { "ROBOT PULSE", { PV_SRC_SUPERSAW,   0,  16, -10,   0, 122,  10,  78 }, {  0, 82, 112, 36 }, 22, 0, FX(6, 18, 28, 48), PAT(1)  },
    { "ANGELIC PAD", { PV_SRC_CHOIR,     88,  98,  18,   0,   0,  12, 122 }, { 40, 98, 122, 90 }, 10, 0, FX(0, 46, 40, 90), PAT(5)  },
    { "SUB ZERO BASS", { PV_SRC_CELLO,      0,  34, -44,   0,  12, -36,  24 }, {  4, 86, 116, 36 }, 20, 1, FX(6,  8, 10, 24), PAT(8)  },
    { "PHASE PLUCK", { PV_SRC_GLASS,      0,  20,  20,   0,  22,  16,  88 }, {  0, 90,  82, 52 }, 22, 0, FX(0, 22, 32, 62), PAT(3)  },
    { "ALIEN FORMANT", { PV_SRC_SONAR,     20,  28,  34,   0,  58,  10, 108 }, { 10, 92, 114, 68 }, 20, 0, FX(2, 30, 42, 78), PAT(13) },
    { "NEON LEAD",   { PV_SRC_SUPERSAW,   0,  24,  16,   0,  42,  22,  80 }, {  2, 86, 116, 44 }, 24, 1, FX(4, 24, 28, 52), PAT(4)  },
    { "GLASS CHORD", { PV_SRC_GLASS,     46,  62,   6,   0,  10,  18, 110 }, { 16, 94, 118, 76 }, 14, 0, FX(0, 36, 34, 80), PAT(6)  },
    { "HOLLOW REED", { PV_SRC_ORGAN,      0,  44, -18,   0,  32,  -6,  84 }, { 10, 90, 116, 56 }, 18, 0, FX(0, 26, 28, 66), PAT(4)  },
    { "DRONE SHIMMER", { PV_SRC_SUPERSAW,  96, 106,  24,   0,  20,  16, 124 }, { 38, 98, 122, 90 }, 12, 0, FX(0, 46, 42, 90), PAT(5)  },
    { "CYBERNETIC VOX", { PV_SRC_CHOIR,      0,  32, -26,   0, 114,   8,  92 }, {  2, 86, 114, 44 }, 20, 0, FX(4, 26, 34, 60), PAT(13) },
    { "PRISM KEYS",  { PV_SRC_BELL,       0,  38,  14,   0,  16,  14,  98 }, {  2, 92, 108, 68 }, 18, 0, FX(0, 30, 34, 74), PAT(6)  },
    { "DEEP SPACE",  { PV_SRC_SONAR,     92, 116, -28,   0,  14, -22, 126 }, { 42, 98, 122, 92 }, 10, 0, FX(0, 48, 44, 92), PAT(5)  },
    /* 26 (+1): Cosmic Horror / Eldritch Monster Preset */
    { "COSMIC:SPECTRAL SHIFT", { PV_SRC_SONAR, 104, 118, -32, -12, 34, -26, 126 }, { 48, 98, 124, 96 }, 12, 0, FX(4, 44, 46, 92), PAT(13) },
    /* 27..32 (+6): PHASE-VOC v2 Dual-Source Structural Spectral Morphing + SMS */
    { "MORPH:VOX X ICE",    { PV_SRC_MORPH_VOX_ICE,  22,  68,  14,   0,  18,  16, 112 }, { 26, 94, 120, 78 }, 14, 0, FX(0, 40, 36, 86), PAT(5)  },
    { "MORPH:ABYSS X MTL",  { PV_SRC_MORPH_SUB_MTL,   0,  30, -24,   0,  72, -12,  86 }, {  4, 88, 116, 48 }, 20, 0, FX(4, 24, 30, 56), PAT(2)  },
    { "MORPH:ELDRITCH",     { PV_SRC_MORPH_CHR_VOD,  64,  92, -18,  -7,  28, -16, 120 }, { 34, 96, 122, 88 }, 12, 0, FX(2, 36, 42, 84), PAT(13) },
    { "MORPH:SIDECHAIN",    { PV_SRC_MORPH_SC_ABYS,   0,  38,   8,   0,  36,  10, 108 }, {  6, 90, 118, 62 }, 18, 0, FX(0, 32, 34, 74), PAT(6)  },
    { "SMS:CRYSTAL CHORUS", { PV_SRC_MORPH_VOX_ICE,  36,  54,  18,   0,  84,  24, 122 }, { 14, 92, 118, 76 }, 16, 0, FX(0, 42, 38, 84), PAT(5)  },
    { "COSMIC:REALITY RIFT",{ PV_SRC_MORPH_CHR_VOD,  96, 108, -28,  12,  48,  -8, 126 }, { 40, 98, 124, 92 }, 12, 0, FX(4, 44, 46, 90), PAT(13) }
};

static const char *const PHASE_VOC_CAT[N_PHASE_VOC_PRESETS] = {
    "PAD",   "VOCAL", "KEYS",  "FX",    "STRING","FX",    "VOCAL", "VOCAL",
    "PAD",   "BRASS", "PLUCK", "ORGAN", "KEYS",  "BASS",
    "LEAD",  "PAD",   "BASS",  "PLUCK", "FX",    "LEAD",  "CHORD", "WIND",
    "PAD",   "VOCAL", "KEYS",  "PAD",
    "FX",
    "VOCAL", "BASS",  "PAD",   "FX",    "CHORD", "FX"
};
_Static_assert(NELEM(PHASE_VOC_CAT) == NELEM(PHASE_VOC_PRESETS), "PHASE_VOC_CAT matches presets");

static const engine_t ENG_PHASE_VOC = {
    .name       = "PHASE-VOC",
    .page_title = { "PHASE-VOC", "SPECTRAL" },
    .edit = {
        { "SOURCE",    F_ENUM,   0, PVOC_SRC_N - 1,  1, N_PVOC_SOURCE, 0 },
        { "FREEZE",    F_PCT,    0, 127,            36, 0,             0 },
        { "BLUR",      F_PCT,    0, 127,            48, 0,             0 },
        { "FORMANT",   F_BIPCT,-64, 63,              0, 0,             0 },
        { "PITCH/BIN", F_BIPCT,-64, 63,              0, 0,             0 },
        { "ROBOTIZE",  F_PCT,    0, 127,            12, 0,             0 },
        { "SPECTILT",  F_BIPCT,-64, 63,              6, 0,             0 },
        { "STEREO W",  F_PCT,    0, 127,            96, 0,             0 },
    },
    .presets  = PHASE_VOC_PRESETS,
    .npresets = NELEM(PHASE_VOC_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E5 },
    .poly     = PVOC_POLY,
    .mem      = (uint16_t)sizeof(phase_voc_part_t),
    .keep     = 0u,
    .note_on  = phase_voc_note_on,
    .render   = phase_voc_render,
};

#endif /* UNLEASHED_ENG_PHASE_VOC_C */
