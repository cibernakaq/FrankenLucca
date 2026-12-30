/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #81 PHASE-VOC v2: 1024-pt Real-FFT Phase-Vocoder,
 * Dual-Source Structural Spectral Morphing & SMS Harmonic/Residual Engine.
 * Zero globals, zero mutable statics, zero heap, zero dependency on core.h / dsp_float.h / ul_dsp_compat.h. */
#ifndef FL_ORIG_PHASE_VOC_KERNEL_H
#define FL_ORIG_PHASE_VOC_KERNEL_H

#include "../fl_orig_dsp.h"
#include "../fl_orig_wdf.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_PVOC_N     1024u
#define FL_PVOC_HALF  512u
#define FL_PVOC_BINS  513u
#define FL_PVOC_HOP   256u
#define FL_PVOC_POLY  32u
#define FL_PVOC_CTL   32u
#define FL_PVOC_SRC_N 12u

enum {
    FL_PV_SRC_SAW = 0,
    FL_PV_SRC_SUPERSAW,
    FL_PV_SRC_CHOIR,
    FL_PV_SRC_BELL,
    FL_PV_SRC_GLASS,
    FL_PV_SRC_CELLO,
    FL_PV_SRC_ORGAN,
    FL_PV_SRC_SONAR,
    FL_PV_SRC_MORPH_VOX_ICE,
    FL_PV_SRC_MORPH_SUB_MTL,
    FL_PV_SRC_MORPH_CHR_VOD,
    FL_PV_SRC_MORPH_SC_ABYS
};

/* Precomputed 128-entry half-spectrum twiddle LUT for 512-pt CFFT (immutable) */
static const float FL_PV_TW_RE[FL_PVOC_HALF >> 2] = {
    1.00000000e+00f, 9.99924702e-01f, 9.99698819e-01f, 9.99322385e-01f, 9.98795456e-01f, 9.98118113e-01f, 9.97290457e-01f, 9.96312612e-01f,
    9.95184727e-01f, 9.93906970e-01f, 9.92479535e-01f, 9.90902635e-01f, 9.89176510e-01f, 9.87301418e-01f, 9.85277642e-01f, 9.83105487e-01f,
    9.80785280e-01f, 9.78317371e-01f, 9.75702130e-01f, 9.72939952e-01f, 9.70031253e-01f, 9.66976471e-01f, 9.63776066e-01f, 9.60430519e-01f,
    9.56940336e-01f, 9.53306040e-01f, 9.49528181e-01f, 9.45607325e-01f, 9.41544065e-01f, 9.37339012e-01f, 9.32992799e-01f, 9.28506080e-01f,
    9.23879533e-01f, 9.19113852e-01f, 9.14209756e-01f, 9.09167983e-01f, 9.03989293e-01f, 8.98674466e-01f, 8.93224301e-01f, 8.87639620e-01f,
    8.81921264e-01f, 8.76070094e-01f, 8.70086991e-01f, 8.63972856e-01f, 8.57728610e-01f, 8.51355193e-01f, 8.44853565e-01f, 8.38224706e-01f,
    8.31469612e-01f, 8.24589303e-01f, 8.17584813e-01f, 8.10457198e-01f, 8.03207531e-01f, 7.95836905e-01f, 7.88346428e-01f, 7.80737229e-01f,
    7.73010453e-01f, 7.65167266e-01f, 7.57208847e-01f, 7.49136395e-01f, 7.40951125e-01f, 7.32654272e-01f, 7.24247083e-01f, 7.15730825e-01f,
    7.07106781e-01f, 6.98376249e-01f, 6.89540545e-01f, 6.80600998e-01f, 6.71558955e-01f, 6.62415778e-01f, 6.53172843e-01f, 6.43831543e-01f,
    6.34393284e-01f, 6.24859488e-01f, 6.15231591e-01f, 6.05511041e-01f, 5.95699304e-01f, 5.85797857e-01f, 5.75808191e-01f, 5.65731811e-01f,
    5.55570233e-01f, 5.45324988e-01f, 5.34997620e-01f, 5.24589683e-01f, 5.14102744e-01f, 5.03538384e-01f, 4.92898192e-01f, 4.82183772e-01f,
    4.71396737e-01f, 4.60538711e-01f, 4.49611330e-01f, 4.38616239e-01f, 4.27555093e-01f, 4.16429560e-01f, 4.05241314e-01f, 3.93992040e-01f,
    3.82683432e-01f, 3.71317194e-01f, 3.59895037e-01f, 3.48418680e-01f, 3.36889853e-01f, 3.25310292e-01f, 3.13681740e-01f, 3.02005949e-01f,
    2.90284677e-01f, 2.78519689e-01f, 2.66712757e-01f, 2.54865660e-01f, 2.42980180e-01f, 2.31058108e-01f, 2.19101240e-01f, 2.07111376e-01f,
    1.95090322e-01f, 1.83039888e-01f, 1.70961889e-01f, 1.58858143e-01f, 1.46730474e-01f, 1.34580709e-01f, 1.22410675e-01f, 1.10222207e-01f,
    9.80171403e-02f, 8.57973123e-02f, 7.35645636e-02f, 6.13207363e-02f, 4.90676743e-02f, 3.68072229e-02f, 2.45412285e-02f, 1.22715383e-02f
};

static const float FL_PV_TW_IM[FL_PVOC_HALF >> 2] = {
    -0.00000000e+00f, -1.22715383e-02f, -2.45412285e-02f, -3.68072229e-02f, -4.90676743e-02f, -6.13207363e-02f, -7.35645636e-02f, -8.57973123e-02f,
    -9.80171403e-02f, -1.10222207e-01f, -1.22410675e-01f, -1.34580709e-01f, -1.46730474e-01f, -1.58858143e-01f, -1.70961889e-01f, -1.83039888e-01f,
    -1.95090322e-01f, -2.07111376e-01f, -2.19101240e-01f, -2.31058108e-01f, -2.42980180e-01f, -2.54865660e-01f, -2.66712757e-01f, -2.78519689e-01f,
    -2.90284677e-01f, -3.02005949e-01f, -3.13681740e-01f, -3.25310292e-01f, -3.36889853e-01f, -3.48418680e-01f, -3.59895037e-01f, -3.71317194e-01f,
    -3.82683432e-01f, -3.93992040e-01f, -4.05241314e-01f, -4.16429560e-01f, -4.27555093e-01f, -4.38616239e-01f, -4.49611330e-01f, -4.60538711e-01f,
    -4.71396737e-01f, -4.82183772e-01f, -4.92898192e-01f, -5.03538384e-01f, -5.14102744e-01f, -5.24589683e-01f, -5.34997620e-01f, -5.45324988e-01f,
    -5.55570233e-01f, -5.65731811e-01f, -5.75808191e-01f, -5.85797857e-01f, -5.95699304e-01f, -6.05511041e-01f, -6.15231591e-01f, -6.24859488e-01f,
    -6.34393284e-01f, -6.43831543e-01f, -6.53172843e-01f, -6.62415778e-01f, -6.71558955e-01f, -6.80600998e-01f, -6.89540545e-01f, -6.98376249e-01f,
    -7.07106781e-01f, -7.15730825e-01f, -7.24247083e-01f, -7.32654272e-01f, -7.40951125e-01f, -7.49136395e-01f, -7.57208847e-01f, -7.65167266e-01f,
    -7.73010453e-01f, -7.80737229e-01f, -7.88346428e-01f, -7.95836905e-01f, -8.03207531e-01f, -8.10457198e-01f, -8.17584813e-01f, -8.24589303e-01f,
    -8.31469612e-01f, -8.38224706e-01f, -8.44853565e-01f, -8.51355193e-01f, -8.57728610e-01f, -8.63972856e-01f, -8.70086991e-01f, -8.76070094e-01f,
    -8.81921264e-01f, -8.87639620e-01f, -8.93224301e-01f, -8.98674466e-01f, -9.03989293e-01f, -9.09167983e-01f, -9.14209756e-01f, -9.19113852e-01f,
    -9.23879533e-01f, -9.28506080e-01f, -9.32992799e-01f, -9.37339012e-01f, -9.41544065e-01f, -9.45607325e-01f, -9.49528181e-01f, -9.53306040e-01f,
    -9.56940336e-01f, -9.60430519e-01f, -9.63776066e-01f, -9.66976471e-01f, -9.70031253e-01f, -9.72939952e-01f, -9.75702130e-01f, -9.78317371e-01f,
    -9.80785280e-01f, -9.83105487e-01f, -9.85277642e-01f, -9.87301418e-01f, -9.89176510e-01f, -9.90902635e-01f, -9.92479535e-01f, -9.93906970e-01f,
    -9.95184727e-01f, -9.96312612e-01f, -9.97290457e-01f, -9.98118113e-01f, -9.98795456e-01f, -9.99322385e-01f, -9.99698819e-01f, -9.99924702e-01f
};

static const uint16_t FL_PV_BAND_EDGES[17] = {
    1u, 2u, 4u, 6u, 9u, 13u, 19u, 27u, 38u, 53u, 74u, 103u, 143u, 198u, 275u, 380u, 513u
};

typedef struct {
    float   ph;
    float   ph2;
    float   ph3;
    float   ph4;
    float   ph5;
    float   f1_s1;
    float   f1_s2;
    float   f2_s1;
    float   f2_s2;
    float   tr_env;
    float   vel01;
    float   fade_l;
    float   fade_r;
    uint8_t fade_rem;
    uint8_t inited;
    uint8_t muted;
    uint8_t rsv;
} fl_pvoc_vst_t;

typedef struct {
    float           in_ring[FL_PVOC_N];
    int16_t         in_ring_b[FL_PVOC_N];
    float           ola_l[FL_PVOC_N];
    float           ola_r[FL_PVOC_N];
    float           prev_phi[FL_PVOC_BINS];
    float           syn_phi[FL_PVOC_BINS];
    float           blur_mag[FL_PVOC_BINS];
    float           frz_mag[FL_PVOC_BINS];
    float           frz_dphi[FL_PVOC_BINS];
    float           exc_acc[FL_PVOC_CTL];
    float           exc_b_acc[FL_PVOC_CTL];
    float           blk_l[FL_PVOC_CTL];
    float           blk_r[FL_PVOC_CTL];
    fl_pvoc_vst_t   v[FL_PVOC_POLY];
    fl_tpt_smooth_t sm_frz;
    fl_tpt_smooth_t sm_blur;
    fl_tpt_smooth_t sm_form;
    fl_tpt_smooth_t sm_pbin;
    fl_tpt_smooth_t sm_robo;
    fl_tpt_smooth_t sm_tilt;
    fl_tpt_smooth_t sm_wid;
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
} fl_phase_voc_part_t;

static inline float fl_pv_flushf(float x)
{
    if (!(x >= -32.0f && x <= 32.0f)) {
        return 0.0f;
    }
    return flm_flush(x);
}

static inline float fl_pv_wrap01(float x)
{
    x -= flm_floorf(x);
    if (x < 0.0f) {
        x += 1.0f;
    }
    if (x >= 1.0f) {
        x -= 1.0f;
    }
    return x;
}

static inline float fl_pv_wrap_pm05(float x)
{
    return x - flm_floorf(x + 0.5f);
}

static inline float fl_pv_cos_turns(float ph)
{
    return flm_sin_turns(ph + 0.25f);
}

static inline float fl_pv_hann(uint32_t n)
{
    return 0.5f * (1.0f - fl_pv_cos_turns((float)n * (1.0f / (float)FL_PVOC_N)));
}

static inline int16_t fl_pv_f2s16(float x)
{
    float s = flm_clampf(x * 4096.0f, -32767.0f, 32767.0f);
    return (int16_t)(s >= 0.0f ? (s + 0.5f) : (s - 0.5f));
}

static inline float fl_pv_s16f(int16_t v)
{
    return (float)v * (1.0f / 4096.0f);
}

static inline float fl_pv_poly_saw(float ph, float dt)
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

static inline float fl_pv_poly_pulse(float ph, float dt, float pw)
{
    float y = (ph < pw) ? 1.0f : -1.0f;
    if (dt > 0.0f && dt < 0.48f) {
        float ph2 = ph - pw;
        if (ph2 < 0.0f) {
            ph2 += 1.0f;
        }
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

static inline float fl_pv_atan2_turns(float y, float x)
{
    float ax = flm_fabsf(x);
    float ay = flm_fabsf(y);
    if (ax < 1e-12f && ay < 1e-12f) {
        return 0.0f;
    }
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
    if (swap) {
        ang = 1.57079633f - ang;
    }
    if (x < 0.0f) {
        ang = FLM_PI - ang;
    }
    if (y < 0.0f) {
        ang = -ang;
    }
    return ang * (1.0f / FLM_TAU);
}

static inline void fl_pv_twiddle_at(uint32_t idx, float *wr, float *wi)
{
    /* Half-spectrum symmetry: idx in [0, 255]; cos/sin of -2*pi*idx/512 */
    if (idx < (FL_PVOC_HALF >> 2)) {
        *wr = FL_PV_TW_RE[idx];
        *wi = FL_PV_TW_IM[idx];
    } else {
        uint32_t m = (FL_PVOC_HALF >> 1) - idx;
        if (m < (FL_PVOC_HALF >> 2)) {
            *wr = -FL_PV_TW_RE[m];
            *wi = FL_PV_TW_IM[m];
        } else {
            *wr = 0.0f;
            *wi = -1.0f;
        }
    }
}

/* In-place 512-pt Radix-2 Cooley-Tukey Complex FFT (dir = +1 forward, -1 inverse unscaled) */
static inline void fl_pv_cfft512(float *re, float *im, int dir)
{
    uint32_t i, j, len, half, k;
    j = 0u;
    for (i = 0u; i < FL_PVOC_HALF; i++) {
        if (i < j) {
            float tr = re[i], ti = im[i];
            re[i] = re[j];
            im[i] = im[j];
            re[j] = tr;
            im[j] = ti;
        }
        uint32_t bit = FL_PVOC_HALF >> 1;
        while (bit && (j & bit)) {
            j ^= bit;
            bit >>= 1;
        }
        j |= bit;
    }

    float wi_sgn = (dir > 0) ? 1.0f : -1.0f;
    for (len = 2u; len <= FL_PVOC_HALF; len <<= 1) {
        half = len >> 1;
        uint32_t stride = FL_PVOC_HALF / len;
        if (stride == 1u) {
            fl_f32x4_t v_ws = fl_vsplat4(wi_sgn);
            for (j = 0u; j + 4u <= half; j += 4u) {
                float wr_a[4], wi_a[4];
                if (j + 4u <= (FL_PVOC_HALF >> 2)) {
                    fl_f32x4_t wr = fl_vloadu4(&FL_PV_TW_RE[j]);
                    fl_f32x4_t wi = fl_vmul4(fl_vloadu4(&FL_PV_TW_IM[j]), v_ws);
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
                } else {
                    uint32_t q;
                    for (q = 0u; q < 4u; q++) {
                        fl_pv_twiddle_at(j + q, &wr_a[q], &wi_a[q]);
                    }
                    fl_f32x4_t wr = fl_vloadu4(wr_a);
                    fl_f32x4_t wi = fl_vmul4(fl_vloadu4(wi_a), v_ws);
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
            }
            continue;
        }
        for (j = 0u; j < half; j++) {
            float wr, wi;
            fl_pv_twiddle_at(j * stride, &wr, &wi);
            wi *= wi_sgn;
            for (k = j; k < FL_PVOC_HALF; k += len) {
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

static inline void fl_pv_rfft1024_fwd(const float *x_win, float *spec_re, float *spec_im)
{
    float zre[FL_PVOC_HALF], zim[FL_PVOC_HALF];
    uint32_t k;
    for (k = 0u; k < FL_PVOC_HALF; k++) {
        zre[k] = x_win[2u * k];
        zim[k] = x_win[2u * k + 1u];
    }
    fl_pv_cfft512(zre, zim, 1);

    spec_re[0] = zre[0] + zim[0];
    spec_im[0] = 0.0f;
    spec_re[FL_PVOC_HALF] = zre[0] - zim[0];
    spec_im[FL_PVOC_HALF] = 0.0f;

    float inv_n = 1.0f / (float)FL_PVOC_N;
    for (k = 1u; k < FL_PVOC_HALF; k++) {
        uint32_t mk = FL_PVOC_HALF - k;
        float ev_r = 0.5f * (zre[k] + zre[mk]);
        float ev_i = 0.5f * (zim[k] - zim[mk]);
        float od_r = 0.5f * (zim[k] + zim[mk]);
        float od_i = -0.5f * (zre[k] - zre[mk]);
        float ang = -((float)k * inv_n);
        float wr = fl_pv_cos_turns(ang);
        float wi = flm_sin_turns(ang);
        spec_re[k] = ev_r + (wr * od_r - wi * od_i);
        spec_im[k] = ev_i + (wr * od_i + wi * od_r);
    }
}

static inline void fl_pv_rfft1024_inv(const float *spec_re, const float *spec_im, float *x_out)
{
    float zre[FL_PVOC_HALF], zim[FL_PVOC_HALF];
    uint32_t k;

    float ev0 = 0.5f * (spec_re[0] + spec_re[FL_PVOC_HALF]);
    float od0 = 0.5f * (spec_re[0] - spec_re[FL_PVOC_HALF]);
    zre[0] = ev0;
    zim[0] = od0;

    float inv_n = 1.0f / (float)FL_PVOC_N;
    for (k = 1u; k < FL_PVOC_HALF; k++) {
        uint32_t mk = FL_PVOC_HALF - k;
        float xr = spec_re[k], xi = spec_im[k];
        float yr = spec_re[mk], yi = -spec_im[mk];
        float ev_r = 0.5f * (xr + yr);
        float ev_i = 0.5f * (xi + yi);
        float dr = 0.5f * (xr - yr);
        float di = 0.5f * (xi - yi);
        float ang = (float)k * inv_n;
        float wr = fl_pv_cos_turns(ang);
        float wi = flm_sin_turns(ang);
        float od_r = wr * dr - wi * di;
        float od_i = wr * di + wi * dr;
        zre[k] = ev_r - od_i;
        zim[k] = ev_i + od_r;
    }

    fl_pv_cfft512(zre, zim, -1);

    float norm = 1.0f / (float)FL_PVOC_HALF;
    for (k = 0u; k < FL_PVOC_HALF; k++) {
        x_out[2u * k]      = zre[k] * norm;
        x_out[2u * k + 1u] = zim[k] * norm;
    }
}

static inline float fl_pv_rng_uni(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x50564F43u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return (float)(x & 0xFFFFu) * (1.0f / 32768.0f) - 1.0f;
}

static inline float fl_pv_exc_sample(fl_pvoc_vst_t *vs, uint32_t src, float dt, float fs, uint32_t *rng)
{
    float dt1 = flm_clampf(dt, 1e-5f, 0.44f);
    vs->ph = fl_pv_wrap01(vs->ph + dt1);
    float sig = 0.0f;

    switch (src) {
    case FL_PV_SRC_SUPERSAW: {
        float d2 = flm_clampf(dt1 * 0.9924f, 1e-5f, 0.44f);
        float d3 = flm_clampf(dt1 * 1.0078f, 1e-5f, 0.44f);
        float d4 = flm_clampf(dt1 * 0.9852f, 1e-5f, 0.44f);
        float d5 = flm_clampf(dt1 * 1.0151f, 1e-5f, 0.44f);
        vs->ph2 = fl_pv_wrap01(vs->ph2 + d2);
        vs->ph3 = fl_pv_wrap01(vs->ph3 + d3);
        vs->ph4 = fl_pv_wrap01(vs->ph4 + d4);
        vs->ph5 = fl_pv_wrap01(vs->ph5 + d5);
        sig = 0.36f * fl_pv_poly_saw(vs->ph, dt1)
            + 0.24f * (fl_pv_poly_saw(vs->ph2, d2) + fl_pv_poly_saw(vs->ph3, d3))
            + 0.16f * (fl_pv_poly_saw(vs->ph4, d4) + fl_pv_poly_saw(vs->ph5, d5));
        break;
    }
    case FL_PV_SRC_CHOIR: {
        vs->ph2 = fl_pv_wrap01(vs->ph2 + dt1 * 1.0042f);
        float glot = 0.55f * fl_pv_poly_pulse(vs->ph, dt1, 0.32f)
                   + 0.35f * fl_pv_poly_saw(vs->ph2, dt1 * 1.0042f)
                   + 0.06f * fl_pv_rng_uni(rng);
        float g1 = flm_tanf(FLM_PI * flm_clampf(560.0f + 0.35f * dt1 * fs, 180.0f, fs * 0.36f) / fs);
        float a1 = 1.0f / (1.0f + g1 * (g1 + 0.28f));
        float v1 = a1 * vs->f1_s1 + g1 * a1 * (glot - vs->f1_s2);
        float v2 = vs->f1_s2 + g1 * v1;
        vs->f1_s1 = flm_clampf(2.0f * v1 - vs->f1_s1, -6.0f, 6.0f);
        vs->f1_s2 = flm_clampf(2.0f * v2 - vs->f1_s2, -6.0f, 6.0f);

        float g2 = flm_tanf(FLM_PI * flm_clampf(1380.0f + 0.45f * dt1 * fs, 450.0f, fs * 0.40f) / fs);
        float a2 = 1.0f / (1.0f + g2 * (g2 + 0.32f));
        float u1 = a2 * vs->f2_s1 + g2 * a2 * (glot - vs->f2_s2);
        float u2 = vs->f2_s2 + g2 * u1;
        vs->f2_s1 = flm_clampf(2.0f * u1 - vs->f2_s1, -6.0f, 6.0f);
        vs->f2_s2 = flm_clampf(2.0f * u2 - vs->f2_s2, -6.0f, 6.0f);
        sig = 0.58f * v1 + 0.42f * u1 + 0.22f * flm_sin_turns(vs->ph);
        break;
    }
    case FL_PV_SRC_BELL: {
        float d2 = dt1 * 2.0f;
        float d3 = dt1 * 2.756f;
        float d4 = dt1 * 4.070f;
        float g2 = (d2 < 0.45f) ? 0.42f : 0.0f;
        float g3 = (d3 < 0.45f) ? (0.28f + 0.25f * vs->tr_env) : 0.0f;
        float g4 = (d4 < 0.45f) ? (0.18f + 0.30f * vs->tr_env) : 0.0f;
        vs->ph2 = fl_pv_wrap01(vs->ph2 + (d2 < 0.48f ? d2 : 0.0f));
        vs->ph3 = fl_pv_wrap01(vs->ph3 + (d3 < 0.48f ? d3 : 0.0f));
        vs->ph4 = fl_pv_wrap01(vs->ph4 + (d4 < 0.48f ? d4 : 0.0f));
        sig = 0.56f * flm_sin_turns(vs->ph)
            + g2 * flm_sin_turns(vs->ph2)
            + g3 * flm_sin_turns(vs->ph3)
            + g4 * flm_sin_turns(vs->ph4);
        break;
    }
    case FL_PV_SRC_GLASS: {
        float d2 = dt1 * 3.0f;
        float d3 = dt1 * 5.0f;
        float d4 = dt1 * 1.498f;
        float g2 = (d2 < 0.45f) ? 0.34f : 0.0f;
        float g3 = (d3 < 0.45f) ? 0.22f : 0.0f;
        float g4 = (d4 < 0.45f) ? 0.30f : 0.0f;
        vs->ph2 = fl_pv_wrap01(vs->ph2 + (d2 < 0.48f ? d2 : 0.0f));
        vs->ph3 = fl_pv_wrap01(vs->ph3 + (d3 < 0.48f ? d3 : 0.0f));
        vs->ph4 = fl_pv_wrap01(vs->ph4 + (d4 < 0.48f ? d4 : 0.0f));
        sig = 0.58f * flm_sin_turns(vs->ph)
            + g2 * flm_sin_turns(vs->ph2)
            + g3 * flm_sin_turns(vs->ph3)
            + g4 * flm_sin_turns(vs->ph4)
            + 0.04f * vs->tr_env * fl_pv_rng_uni(rng);
        break;
    }
    case FL_PV_SRC_CELLO: {
        vs->ph2 = fl_pv_wrap01(vs->ph2 + dt1 * 0.5f);
        float bow = fl_pv_poly_saw(vs->ph, dt1) + 0.18f * fl_pv_poly_saw(vs->ph2, dt1 * 0.5f) * (dt1 > 0.015f ? 0.3f : 1.0f);
        float rosin = bow + 0.05f * fl_pv_rng_uni(rng);
        float g1 = flm_tanf(FLM_PI * flm_clampf(290.0f + 0.25f * dt1 * fs, 120.0f, fs * 0.32f) / fs);
        float a1 = 1.0f / (1.0f + g1 * (g1 + 0.65f));
        float v1 = a1 * vs->f1_s1 + g1 * a1 * (rosin - vs->f1_s2);
        float v2 = vs->f1_s2 + g1 * v1;
        vs->f1_s1 = flm_clampf(2.0f * v1 - vs->f1_s1, -6.0f, 6.0f);
        vs->f1_s2 = flm_clampf(2.0f * v2 - vs->f1_s2, -6.0f, 6.0f);
        sig = 0.55f * rosin + 0.45f * (v1 + 0.4f * v2);
        break;
    }
    case FL_PV_SRC_ORGAN: {
        float d2 = dt1 * 2.0f;
        float d3 = dt1 * 3.0f;
        float d4 = dt1 * 4.0f;
        float d5 = dt1 * 6.0f;
        vs->ph2 = fl_pv_wrap01(vs->ph2 + (d2 < 0.48f ? d2 : 0.0f));
        vs->ph3 = fl_pv_wrap01(vs->ph3 + (d3 < 0.48f ? d3 : 0.0f));
        vs->ph4 = fl_pv_wrap01(vs->ph4 + (d4 < 0.48f ? d4 : 0.0f));
        vs->ph5 = fl_pv_wrap01(vs->ph5 + (d5 < 0.48f ? d5 : 0.0f));
        sig = 0.45f * flm_sin_turns(vs->ph)
            + ((d2 < 0.45f) ? 0.32f * flm_sin_turns(vs->ph2) : 0.0f)
            + ((d3 < 0.45f) ? 0.22f * flm_sin_turns(vs->ph3) : 0.0f)
            + ((d4 < 0.45f) ? 0.16f * flm_sin_turns(vs->ph4) : 0.0f)
            + ((d5 < 0.45f) ? 0.12f * flm_sin_turns(vs->ph5) : 0.0f);
        break;
    }
    case FL_PV_SRC_SONAR: {
        float d2 = dt1 * 2.0f;
        float d3 = dt1 * 1.498f;
        vs->ph2 = fl_pv_wrap01(vs->ph2 + (d2 < 0.48f ? d2 : 0.0f));
        vs->ph3 = fl_pv_wrap01(vs->ph3 + (d3 < 0.48f ? d3 : 0.0f));
        float ping = flm_sin_turns(vs->ph) + ((d2 < 0.45f) ? 0.35f * vs->tr_env * flm_sin_turns(vs->ph2) : 0.0f);
        float sh   = (d3 < 0.45f) ? 0.24f * flm_sin_turns(vs->ph3) : 0.0f;
        sig = 0.68f * ping + sh + 0.03f * vs->tr_env * fl_pv_rng_uni(rng);
        break;
    }
    case FL_PV_SRC_SAW:
    default: {
        vs->ph2 = fl_pv_wrap01(vs->ph2 + dt1 * 0.5f);
        float sub = (dt1 > 0.01f) ? (0.16f * flm_sin_turns(vs->ph2)) : (0.20f * flm_sin_turns(vs->ph2));
        sig = 0.80f * fl_pv_poly_saw(vs->ph, dt1) + sub;
        break;
    }
    }

    vs->tr_env *= 0.9985f;
    return sig * vs->vel01;
}

static inline void fl_pv_exc_morph_sample(fl_pvoc_vst_t *vs, uint32_t src, float dt, float fs,
                                          uint32_t *rng, float *out_a, float *out_b)
{
    float dt1 = flm_clampf(dt, 1e-5f, 0.44f);
    vs->ph = fl_pv_wrap01(vs->ph + dt1);
    float sig_a = 0.0f;
    float sig_b = 0.0f;

    switch (src) {
    case FL_PV_SRC_MORPH_VOX_ICE: {
        float d2 = flm_clampf(dt1 * 1.0038f, 1e-5f, 0.44f);
        float d3 = flm_clampf(dt1 * 0.9961f, 1e-5f, 0.44f);
        float d4 = dt1 * 2.756f;
        float d5 = dt1 * 4.070f;
        vs->ph2 = fl_pv_wrap01(vs->ph2 + d2);
        vs->ph3 = fl_pv_wrap01(vs->ph3 + d3);
        vs->ph4 = fl_pv_wrap01(vs->ph4 + (d4 < 0.48f ? d4 : 0.0f));
        vs->ph5 = fl_pv_wrap01(vs->ph5 + (d5 < 0.48f ? d5 : 0.0f));

        sig_a = 0.44f * fl_pv_poly_pulse(vs->ph, dt1, 0.34f)
              + 0.32f * fl_pv_poly_saw(vs->ph2, d2)
              + 0.28f * fl_pv_poly_saw(vs->ph3, d3);

        float glot = sig_a + 0.08f * fl_pv_rng_uni(rng);
        float g1 = flm_tanf(FLM_PI * flm_clampf(620.0f + 0.30f * dt1 * fs, 180.0f, fs * 0.36f) / fs);
        float a1 = 1.0f / (1.0f + g1 * (g1 + 0.26f));
        float v1 = a1 * vs->f1_s1 + g1 * a1 * (glot - vs->f1_s2);
        float v2 = vs->f1_s2 + g1 * v1;
        vs->f1_s1 = flm_clampf(2.0f * v1 - vs->f1_s1, -6.0f, 6.0f);
        vs->f1_s2 = flm_clampf(2.0f * v2 - vs->f1_s2, -6.0f, 6.0f);

        float g2 = flm_tanf(FLM_PI * flm_clampf(2350.0f + 0.40f * dt1 * fs, 500.0f, fs * 0.42f) / fs);
        float a2 = 1.0f / (1.0f + g2 * (g2 + 0.22f));
        float u1 = a2 * vs->f2_s1 + g2 * a2 * (glot - vs->f2_s2);
        float u2 = vs->f2_s2 + g2 * u1;
        vs->f2_s1 = flm_clampf(2.0f * u1 - vs->f2_s1, -6.0f, 6.0f);
        vs->f2_s2 = flm_clampf(2.0f * u2 - vs->f2_s2, -6.0f, 6.0f);

        float ice = ((d4 < 0.45f) ? (0.42f * flm_sin_turns(vs->ph4)) : 0.0f)
                  + ((d5 < 0.45f) ? ((0.30f + 0.20f * vs->tr_env) * flm_sin_turns(vs->ph5)) : 0.0f);
        sig_b = 0.45f * v1 + 0.55f * u1 + ice + 0.06f * vs->tr_env * fl_pv_rng_uni(rng);
        break;
    }
    case FL_PV_SRC_MORPH_SUB_MTL: {
        float d2 = flm_clampf(dt1 * 0.5f, 1e-5f, 0.44f);
        float d3 = flm_clampf(dt1 * 1.0055f, 1e-5f, 0.44f);
        float d4 = dt1 * 1.4142f;
        float d5 = dt1 * 2.3170f;
        vs->ph2 = fl_pv_wrap01(vs->ph2 + d2);
        vs->ph3 = fl_pv_wrap01(vs->ph3 + d3);
        vs->ph4 = fl_pv_wrap01(vs->ph4 + (d4 < 0.48f ? d4 : 0.0f));
        vs->ph5 = fl_pv_wrap01(vs->ph5 + (d5 < 0.48f ? d5 : 0.0f));

        sig_a = 0.48f * fl_pv_poly_saw(vs->ph, dt1)
              + 0.34f * fl_pv_poly_saw(vs->ph3, d3)
              + 0.32f * flm_sin_turns(vs->ph2);

        float m_fm = flm_sin_turns(vs->ph4);
        float mtl_raw = ((d4 < 0.45f) ? 0.55f * m_fm : 0.0f)
                      + ((d5 < 0.45f) ? 0.50f * flm_sin_turns(vs->ph5 + 0.24f * m_fm) : 0.0f)
                      + 0.12f * fl_pv_poly_pulse(vs->ph, dt1, 0.22f);
        float g1 = flm_tanf(FLM_PI * flm_clampf(920.0f + 0.55f * dt1 * fs, 220.0f, fs * 0.38f) / fs);
        float a1 = 1.0f / (1.0f + g1 * (g1 + 0.20f));
        float v1 = a1 * vs->f1_s1 + g1 * a1 * (mtl_raw - vs->f1_s2);
        float v2 = vs->f1_s2 + g1 * v1;
        vs->f1_s1 = flm_clampf(2.0f * v1 - vs->f1_s1, -6.0f, 6.0f);
        vs->f1_s2 = flm_clampf(2.0f * v2 - vs->f1_s2, -6.0f, 6.0f);

        float g2 = flm_tanf(FLM_PI * flm_clampf(3100.0f + 0.35f * dt1 * fs, 700.0f, fs * 0.42f) / fs);
        float a2 = 1.0f / (1.0f + g2 * (g2 + 0.24f));
        float u1 = a2 * vs->f2_s1 + g2 * a2 * (mtl_raw - vs->f2_s2);
        float u2 = vs->f2_s2 + g2 * u1;
        vs->f2_s1 = flm_clampf(2.0f * u1 - vs->f2_s1, -6.0f, 6.0f);
        vs->f2_s2 = flm_clampf(2.0f * u2 - vs->f2_s2, -6.0f, 6.0f);

        sig_b = 0.45f * mtl_raw + 0.55f * v1 + 0.48f * u1;
        break;
    }
    case FL_PV_SRC_MORPH_CHR_VOD: {
        float d2 = flm_clampf(dt1 * 0.9952f, 1e-5f, 0.44f);
        float d3 = flm_clampf(dt1 * 1.0048f, 1e-5f, 0.44f);
        float d4 = dt1 * 1.498f;
        float d5 = dt1 * 3.1416f;
        vs->ph2 = fl_pv_wrap01(vs->ph2 + d2);
        vs->ph3 = fl_pv_wrap01(vs->ph3 + d3);
        vs->ph4 = fl_pv_wrap01(vs->ph4 + (d4 < 0.48f ? d4 : 0.0f));
        vs->ph5 = fl_pv_wrap01(vs->ph5 + (d5 < 0.48f ? d5 : 0.0f));

        float raw_a = 0.48f * fl_pv_poly_pulse(vs->ph, dt1, 0.30f)
                    + 0.30f * fl_pv_poly_saw(vs->ph2, d2)
                    + 0.30f * fl_pv_poly_saw(vs->ph3, d3);
        float g1 = flm_tanf(FLM_PI * flm_clampf(480.0f + 0.25f * dt1 * fs, 160.0f, fs * 0.34f) / fs);
        float a1 = 1.0f / (1.0f + g1 * (g1 + 0.35f));
        float v1 = a1 * vs->f1_s1 + g1 * a1 * (raw_a - vs->f1_s2);
        float v2 = vs->f1_s2 + g1 * v1;
        vs->f1_s1 = flm_clampf(2.0f * v1 - vs->f1_s1, -6.0f, 6.0f);
        vs->f1_s2 = flm_clampf(2.0f * v2 - vs->f1_s2, -6.0f, 6.0f);
        sig_a = 0.55f * raw_a + 0.45f * v1;

        float void_in = 0.45f * flm_sin_turns(vs->ph)
                      + ((d4 < 0.45f) ? 0.38f * flm_sin_turns(vs->ph4) : 0.0f)
                      + ((d5 < 0.45f) ? 0.28f * flm_sin_turns(vs->ph5) : 0.0f)
                      + 0.14f * fl_pv_rng_uni(rng);
        float sweep_f = 360.0f + 680.0f * (0.5f + 0.5f * flm_sin_turns(vs->ph2 * 0.25f + vs->tr_env));
        float g2 = flm_tanf(FLM_PI * flm_clampf(sweep_f, 160.0f, fs * 0.36f) / fs);
        float a2 = 1.0f / (1.0f + g2 * (g2 + 0.24f));
        float u1 = a2 * vs->f2_s1 + g2 * a2 * (void_in - vs->f2_s2);
        float u2 = vs->f2_s2 + g2 * u1;
        vs->f2_s1 = flm_clampf(2.0f * u1 - vs->f2_s1, -6.0f, 6.0f);
        vs->f2_s2 = flm_clampf(2.0f * u2 - vs->f2_s2, -6.0f, 6.0f);
        sig_b = 0.65f * u1 + 0.35f * void_in;
        break;
    }
    case FL_PV_SRC_MORPH_SC_ABYS:
    default: {
        float d2 = flm_clampf(dt1 * 1.0045f, 1e-5f, 0.44f);
        float d3 = flm_clampf(dt1 * 0.5f, 1e-5f, 0.44f);
        float d4 = dt1 * 1.498f;
        float d5 = dt1 * 2.756f;
        vs->ph2 = fl_pv_wrap01(vs->ph2 + d2);
        vs->ph3 = fl_pv_wrap01(vs->ph3 + d3);
        vs->ph4 = fl_pv_wrap01(vs->ph4 + (d4 < 0.48f ? d4 : 0.0f));
        vs->ph5 = fl_pv_wrap01(vs->ph5 + (d5 < 0.48f ? d5 : 0.0f));

        sig_a = 0.46f * fl_pv_poly_saw(vs->ph, dt1)
              + 0.34f * fl_pv_poly_saw(vs->ph2, d2)
              + 0.28f * flm_sin_turns(vs->ph3);

        float abys_in = 0.42f * flm_sin_turns(vs->ph3)
                      + ((d4 < 0.45f) ? 0.38f * flm_sin_turns(vs->ph4) : 0.0f)
                      + ((d5 < 0.45f) ? 0.32f * flm_sin_turns(vs->ph5) : 0.0f)
                      + 0.10f * fl_pv_rng_uni(rng);
        float g1 = flm_tanf(FLM_PI * flm_clampf(420.0f + 0.22f * dt1 * fs, 150.0f, fs * 0.34f) / fs);
        float a1 = 1.0f / (1.0f + g1 * (g1 + 0.26f));
        float v1 = a1 * vs->f1_s1 + g1 * a1 * (abys_in - vs->f1_s2);
        float v2 = vs->f1_s2 + g1 * v1;
        vs->f1_s1 = flm_clampf(2.0f * v1 - vs->f1_s1, -6.0f, 6.0f);
        vs->f1_s2 = flm_clampf(2.0f * v2 - vs->f1_s2, -6.0f, 6.0f);

        float g2 = flm_tanf(FLM_PI * flm_clampf(1850.0f + 0.35f * dt1 * fs, 450.0f, fs * 0.40f) / fs);
        float a2 = 1.0f / (1.0f + g2 * (g2 + 0.28f));
        float u1 = a2 * vs->f2_s1 + g2 * a2 * (abys_in - vs->f2_s2);
        float u2 = vs->f2_s2 + g2 * u1;
        vs->f2_s1 = flm_clampf(2.0f * u1 - vs->f2_s1, -6.0f, 6.0f);
        vs->f2_s2 = flm_clampf(2.0f * u2 - vs->f2_s2, -6.0f, 6.0f);

        sig_b = 0.52f * v1 + 0.44f * u1 + 0.24f * abys_in;
        break;
    }
    }

    vs->tr_env *= 0.9985f;
    *out_a = sig_a * vs->vel01;
    *out_b = sig_b * vs->vel01;
}

static inline void fl_pv_process_frame(fl_phase_voc_part_t *pm, uint32_t src,
                                       float frz01, float blur01, float form_semi,
                                       float pbin_semi, float robo01, float tilt_bi, float wid01)
{
    float x_win[FL_PVOC_N];
    float sp_re[FL_PVOC_BINS], sp_im[FL_PVOC_BINS];
    float mag_a[FL_PVOC_BINS], dphi_a[FL_PVOC_BINS];
    float mag_w[FL_PVOC_BINS], dphi_w[FL_PVOC_BINS];
    float env[FL_PVOC_BINS];
    float l_re[FL_PVOC_BINS], l_im[FL_PVOC_BINS];
    float r_re[FL_PVOC_BINS], r_im[FL_PVOC_BINS];
    float out_t[FL_PVOC_N];
    uint32_t k;

    uint32_t rpos = pm->in_pos;
    double sq_in = 0.0;
    for (k = 0u; k < FL_PVOC_N; k++) {
        float s = pm->in_ring[(rpos + k) & (FL_PVOC_N - 1u)];
        x_win[k] = s * fl_pv_hann(k);
        sq_in += (double)(s * s);
    }
    float frame_rms = flm_sqrtf((float)(sq_in * (1.0 / (double)FL_PVOC_N)));

    fl_pv_rfft1024_fwd(x_win, sp_re, sp_im);

    const float hop_turns = (float)FL_PVOC_HOP * (1.0f / (float)FL_PVOC_N);
    for (k = 0u; k < FL_PVOC_BINS; k++) {
        float re = sp_re[k];
        float im = sp_im[k];
        float mag = flm_sqrtf(re * re + im * im);
        float phi = fl_pv_atan2_turns(im, re);
        float expect = (float)k * hop_turns;
        float dp = fl_pv_wrap_pm05(phi - pm->prev_phi[k] - expect);
        pm->prev_phi[k] = phi;
        mag_a[k] = mag;
        dphi_a[k] = expect + dp;
    }

    if (frz01 > 0.02f) {
        if (!pm->frz_captured && frame_rms > 0.002f) {
            if (frame_rms >= pm->frz_peak_rms * 0.92f || pm->frz_cnt == 0u) {
                for (k = 0u; k < FL_PVOC_BINS; k++) {
                    pm->frz_mag[k] = mag_a[k];
                    pm->frz_dphi[k] = dphi_a[k];
                }
                if (frame_rms > pm->frz_peak_rms) {
                    pm->frz_peak_rms = frame_rms;
                }
            }
            pm->frz_cnt++;
            if ((pm->frz_peak_rms >= 0.06f && pm->frz_cnt >= 6u) || pm->frz_cnt >= 14u) {
                pm->frz_captured = 1u;
            }
        }
    } else {
        pm->frz_captured = 0u;
        pm->frz_cnt = 0u;
        pm->frz_peak_rms = 0.0f;
    }

    float frz_mix = (pm->frz_cnt > 0u) ? frz01 : 0.0f;
    for (k = 0u; k < FL_PVOC_BINS; k++) {
        mag_w[k]  = mag_a[k] + frz_mix * (pm->frz_mag[k] - mag_a[k]);
        dphi_w[k] = dphi_a[k] + frz_mix * (pm->frz_dphi[k] - dphi_a[k]);
    }

    float blur_a = 1.0f - 0.94f * blur01;
    if (blur01 > 0.01f && frame_rms < 0.001f && frz_mix < 0.05f) {
        blur_a = flm_maxf(blur_a, 0.14f);
    }
    for (k = 0u; k < FL_PVOC_BINS; k++) {
        pm->blur_mag[k] += blur_a * (mag_w[k] - pm->blur_mag[k]);
        mag_w[k] = pm->blur_mag[k];
        if (blur01 > 0.02f) {
            dphi_w[k] += 0.018f * blur01 * fl_pv_rng_uni(&pm->rng);
        }
    }

    if (src >= FL_PV_SRC_MORPH_VOX_ICE) {
        float ba[16], bb[16], bbs[16];
        uint32_t b;

        for (k = 0u; k < FL_PVOC_N; k++) {
            float sb = fl_pv_s16f(pm->in_ring_b[(rpos + k) & (FL_PVOC_N - 1u)]);
            x_win[k] = sb * fl_pv_hann(k);
        }
        fl_pv_rfft1024_fwd(x_win, l_re, l_im);
        for (k = 0u; k < FL_PVOC_BINS; k++) {
            r_re[k] = flm_sqrtf(l_re[k] * l_re[k] + l_im[k] * l_im[k]);
        }

        for (b = 0u; b < 16u; b++) {
            uint32_t k0 = FL_PV_BAND_EDGES[b];
            uint32_t k1 = FL_PV_BAND_EDGES[b + 1u];
            float sa = 0.0f, sb = 0.0f;
            float cnt = (float)(k1 - k0);
            for (k = k0; k < k1; k++) {
                sa += mag_w[k] * mag_w[k];
                sb += r_re[k] * r_re[k];
            }
            ba[b] = flm_sqrtf(sa / cnt);
            bb[b] = flm_sqrtf(sb / cnt);
        }
        for (b = 0u; b < 16u; b++) {
            float prev_b = bb[(b > 0u) ? (b - 1u) : 0u];
            float next_b = bb[(b < 15u) ? (b + 1u) : 15u];
            float sm_w = 0.38f * blur01;
            bbs[b] = (1.0f - sm_w) * bb[b] + 0.5f * sm_w * (prev_b + next_b);
        }

        env[0] = ba[0];
        r_im[0] = bbs[0];
        for (b = 0u; b < 16u; b++) {
            uint32_t k0 = FL_PV_BAND_EDGES[b];
            uint32_t k1 = FL_PV_BAND_EDGES[b + 1u];
            float a0 = ba[b], a1 = (b < 15u) ? ba[b + 1u] : ba[15] * 0.85f;
            float b0 = bbs[b], b1 = (b < 15u) ? bbs[b + 1u] : bbs[15] * 0.85f;
            float inv_len = 1.0f / (float)(k1 - k0);
            for (k = k0; k < k1; k++) {
                float mu = (float)(k - k0) * inv_len;
                env[k]  = a0 + mu * (a1 - a0);
                r_im[k] = b0 + mu * (b1 - b0);
            }
        }

        double ea_sum = 0.0, eb_sum = 0.0;
        for (k = 1u; k < FL_PVOC_BINS; k++) {
            ea_sum += (double)(env[k] * env[k]);
            eb_sum += (double)(r_im[k] * r_im[k]);
        }
        float rms_a = flm_sqrtf((float)(ea_sum * (1.0 / (double)(FL_PVOC_BINS - 1u))));
        float rms_b = flm_sqrtf((float)(eb_sum * (1.0 / (double)(FL_PVOC_BINS - 1u))));

        if (rms_a > 1e-6f && rms_b > 1e-6f) {
            float inv_ra = 1.0f / rms_a;
            float inv_rb = 1.0f / rms_b;
            float f_ratio = flm_exp2f(-form_semi * (1.0f / 12.0f));
            float morph_mix = flm_clampf(0.84f + 0.16f * (1.0f - blur01) - 0.14f * frz_mix, 0.58f, 1.0f);

            for (k = 1u; k < FL_PVOC_BINS; k++) {
                float fk = (float)k * f_ratio;
                uint32_t i0 = (uint32_t)fk;
                float eb_sh;
                if (i0 >= FL_PVOC_BINS - 1u) {
                    eb_sh = r_im[FL_PVOC_BINS - 1u] * 0.25f;
                } else if (i0 < 1u) {
                    eb_sh = r_im[1];
                } else {
                    float mu = fk - (float)i0;
                    eb_sh = r_im[i0] + mu * (r_im[i0 + 1u] - r_im[i0]);
                }
                float na = env[k] * inv_ra;
                float nb = eb_sh * inv_rb;
                float m_gain = flm_clampf((nb + 0.08f) / (na + 0.12f), 0.16f, 4.20f);
                mag_w[k] *= 1.0f + morph_mix * (m_gain - 1.0f);
            }
        }

        for (k = 0u; k < FL_PVOC_BINS; k++) {
            r_re[k] = mag_w[k];
        }
        for (k = 1u; k < FL_PVOC_BINS - 1u; k++) {
            float nbr = 0.5f * (r_re[k - 1u] + r_re[k + 1u]);
            float pk_r = r_re[k] / (nbr + 1e-5f);
            float p_sc = flm_clampf((pk_r - 1.05f) * 1.45f, 0.0f, 1.0f);
            float dp_d = flm_fabsf(fl_pv_wrap_pm05(dphi_w[k] - dphi_w[k - 1u]));
            float c_sc = flm_clampf(1.0f - dp_d * 3.5f, 0.0f, 1.0f);
            float harm_w = flm_clampf(0.65f * p_sc + 0.35f * c_sc, 0.0f, 1.0f);

            float harm_part = r_re[k] * harm_w;
            float res_part  = r_re[k] * (1.0f - harm_w);
            float harm_g = 1.0f + 0.85f * robo01;
            float res_g  = (robo01 < 0.30f)
                         ? (1.0f + 0.45f * (0.30f - robo01))
                         : flm_clampf(1.0f - 0.85f * ((robo01 - 0.30f) * 1.43f), 0.15f, 1.0f);

            mag_w[k] = harm_part * harm_g + res_part * res_g;
            if (robo01 < 0.72f) {
                dphi_w[k] += (1.0f - harm_w) * (1.0f - robo01) * 0.09f * fl_pv_rng_uni(&pm->rng);
            }
        }
    } else if (flm_fabsf(form_semi) > 0.15f) {
        const int32_t win_r = 7;
        for (k = 0u; k < FL_PVOC_BINS; k++) {
            float sum = 0.0f;
            float wsum = 0.0f;
            int32_t d;
            for (d = -win_r; d <= win_r; d++) {
                int32_t idx = (int32_t)k + d;
                if (idx >= 1 && idx < (int32_t)FL_PVOC_BINS) {
                    float w = 1.0f - (float)(d < 0 ? -d : d) * (1.0f / (float)(win_r + 1));
                    sum += mag_w[idx] * w;
                    wsum += w;
                }
            }
            env[k] = (wsum > 0.0f) ? (sum / wsum) : mag_w[k];
        }
        float f_ratio = flm_exp2f(-form_semi * (1.0f / 12.0f));
        for (k = 1u; k < FL_PVOC_BINS; k++) {
            float fk = (float)k * f_ratio;
            uint32_t i0 = (uint32_t)fk;
            float env_sh;
            if (i0 >= FL_PVOC_BINS - 1u) {
                env_sh = env[FL_PVOC_BINS - 1u] * 0.25f;
            } else {
                float mu = fk - (float)i0;
                env_sh = env[i0] + mu * (env[i0 + 1u] - env[i0]);
            }
            float mag_w_gate = (env[k] > 0.008f) ? 1.0f : (env[k] * (1.0f / 0.008f));
            float raw_g = env_sh / (env[k] + 0.0035f);
            float gain = flm_clampf(1.0f + mag_w_gate * (raw_g - 1.0f), 0.25f, 2.40f);
            mag_w[k] *= gain;
        }
    }

    if (flm_fabsf(pbin_semi) > 0.12f) {
        float p_ratio = flm_exp2f(pbin_semi * (1.0f / 12.0f));
        float inv_pr = 1.0f / p_ratio;
        float tmp_m[FL_PVOC_BINS], tmp_d[FL_PVOC_BINS];
        for (k = 0u; k < FL_PVOC_BINS; k++) {
            tmp_m[k] = mag_w[k];
            tmp_d[k] = dphi_w[k];
        }
        for (k = 1u; k < FL_PVOC_BINS; k++) {
            float fk = (float)k * inv_pr;
            uint32_t i0 = (uint32_t)fk;
            if (i0 >= FL_PVOC_BINS - 1u) {
                mag_w[k] = 0.0f;
                dphi_w[k] = (float)k * hop_turns;
            } else {
                float mu = fk - (float)i0;
                mag_w[k]  = tmp_m[i0] + mu * (tmp_m[i0 + 1u] - tmp_m[i0]);
                dphi_w[k] = (tmp_d[i0] + mu * (tmp_d[i0 + 1u] - tmp_d[i0])) * p_ratio;
            }
        }
    }

    float comb_amt = 0.0f;
    if (src == FL_PV_SRC_GLASS || src == FL_PV_SRC_SONAR) {
        comb_amt = 0.32f;
    }
    if (robo01 > 0.1f) {
        comb_amt = flm_maxf(comb_amt, 0.38f * robo01);
    }

    double e_before = 0.0, e_after = 0.0;
    for (k = 1u; k < FL_PVOC_BINS; k++) {
        e_before += (double)(mag_a[k] * mag_a[k]);
    }

    for (k = 1u; k < FL_PVOC_BINS; k++) {
        float oct = flm_log2f((float)k * (1.0f / 8.0f));
        float tilt_g = flm_exp2f(flm_clampf(tilt_bi * 0.36f * oct, -2.6f, 2.4f));
        float comb = 1.0f - comb_amt * ((k & 1u) ? 0.0f : 0.65f);
        mag_w[k] *= tilt_g * comb;
        e_after += (double)(mag_w[k] * mag_w[k]);
    }
    if (e_after > 1e-9 && e_before > 1e-9) {
        float makeup_raw = flm_clampf(flm_sqrtf((float)(e_before / e_after)), 0.80f, 1.40f);
        float target_m = 1.0f + 0.65f * (makeup_raw - 1.0f);
        if (pm->makeup_sm <= 0.0f) {
            pm->makeup_sm = 1.0f;
        }
        pm->makeup_sm += 0.25f * (target_m - pm->makeup_sm);
        float blend_m = flm_clampf(pm->makeup_sm, 0.80f, 1.40f);
        for (k = 1u; k < FL_PVOC_BINS; k++) {
            mag_w[k] *= blend_m;
        }
    }

    float rob_lock = flm_clampf(robo01 * 2.0f, 0.0f, 1.0f);
    float rob_zero = flm_clampf((robo01 - 0.35f) * 1.54f, 0.0f, 1.0f);

    l_re[0] = 0.0f;
    l_im[0] = 0.0f;
    r_re[0] = 0.0f;
    r_im[0] = 0.0f;

    for (k = 1u; k < FL_PVOC_BINS; k++) {
        float dp_k = dphi_w[k];
        if (rob_lock > 0.01f) {
            float q_dp = flm_floorf(dp_k * 2.0f + 0.5f) * 0.5f;
            dp_k += rob_lock * (q_dp - dp_k);
        }
        float phi_adv = fl_pv_wrap_pm05(pm->syn_phi[k] + dp_k);
        float phi_sch = fl_pv_wrap_pm05(0.5f * (float)k * (float)(k + 1u) * (1.0f / (float)FL_PVOC_N));
        float phi_syn = fl_pv_wrap_pm05(phi_adv + rob_zero * fl_pv_wrap_pm05(phi_sch - phi_adv));
        pm->syn_phi[k] = phi_syn;

        float bass_taper = (k < 5u) ? ((float)k * 0.20f) : 1.0f;
        float h = (float)k * 0.61803399f;
        h = h - flm_floorf(h) - 0.5f;
        float d_st = h * wid01 * bass_taper * 0.85f;

        float phi_l = phi_syn + d_st;
        float phi_r = phi_syn - d_st;
        float m_k = mag_w[k];
        if (k == FL_PVOC_HALF) {
            l_re[k] = m_k * fl_pv_cos_turns(phi_l);
            l_im[k] = 0.0f;
            r_re[k] = m_k * fl_pv_cos_turns(phi_r);
            r_im[k] = 0.0f;
        } else {
            l_re[k] = m_k * fl_pv_cos_turns(phi_l);
            l_im[k] = m_k * flm_sin_turns(phi_l);
            r_re[k] = m_k * fl_pv_cos_turns(phi_r);
            r_im[k] = m_k * flm_sin_turns(phi_r);
        }
    }

    const float ola_norm = 1.0f / 1.5f;
    uint32_t wpos = pm->ola_pos;

    fl_pv_rfft1024_inv(l_re, l_im, out_t);
    for (k = 0u; k < FL_PVOC_N; k++) {
        pm->ola_l[(wpos + k) & (FL_PVOC_N - 1u)] += out_t[k] * fl_pv_hann(k) * ola_norm;
    }

    fl_pv_rfft1024_inv(r_re, r_im, out_t);
    for (k = 0u; k < FL_PVOC_N; k++) {
        pm->ola_r[(wpos + k) & (FL_PVOC_N - 1u)] += out_t[k] * fl_pv_hann(k) * ola_norm;
    }
}

#if defined(__GNUC__) || defined(__clang__)
static __attribute__((noinline))
#else
static inline
#endif
void fl_pv_prime_ring(fl_phase_voc_part_t *pm, const fl_pvoc_vst_t *src_vs,
                      uint32_t src_idx, float prime_dt, float prime_amp, float fs)
{
    fl_pvoc_vst_t tmp_vs = *src_vs;
    uint32_t warm_rng = pm->rng ^ 0xA55A1234u;
    float w_buf[FL_PVOC_N], w_re[FL_PVOC_BINS], w_im[FL_PVOC_BINS];
    uint32_t wi;

    for (wi = 0u; wi < FL_PVOC_N; wi++) {
        float ramp = (wi < FL_PVOC_HOP)
                   ? (0.5f * (1.0f - fl_pv_cos_turns((float)wi * (0.5f / (float)FL_PVOC_HOP))))
                   : 1.0f;
        float amp_w = ramp * prime_amp;
        if (src_idx < FL_PV_SRC_MORPH_VOX_ICE) {
            pm->in_ring[pm->in_pos] = fl_pv_exc_sample(&tmp_vs, src_idx, prime_dt, fs, &warm_rng) * amp_w;
        } else {
            float sa = 0.0f, sb = 0.0f;
            fl_pv_exc_morph_sample(&tmp_vs, src_idx, prime_dt, fs, &warm_rng, &sa, &sb);
            pm->in_ring[pm->in_pos] = sa * amp_w;
            pm->in_ring_b[pm->in_pos] = fl_pv_f2s16(sb * amp_w);
        }
        pm->in_pos = (uint16_t)((pm->in_pos + 1u) & (FL_PVOC_N - 1u));
    }

    for (wi = 0u; wi < FL_PVOC_N; wi++) {
        w_buf[wi] = pm->in_ring[(pm->in_pos + wi) & (FL_PVOC_N - 1u)] * fl_pv_hann(wi);
    }
    fl_pv_rfft1024_fwd(w_buf, w_re, w_im);
    for (wi = 0u; wi < FL_PVOC_BINS; wi++) {
        float re = w_re[wi], im = w_im[wi];
        pm->prev_phi[wi] = fl_pv_atan2_turns(im, re);
        pm->syn_phi[wi]  = pm->prev_phi[wi];
        pm->blur_mag[wi] = flm_sqrtf(re * re + im * im) * 0.65f;
    }

    for (wi = 0u; wi < FL_PVOC_HOP; wi++) {
        if (src_idx < FL_PV_SRC_MORPH_VOX_ICE) {
            pm->in_ring[pm->in_pos] = fl_pv_exc_sample(&tmp_vs, src_idx, prime_dt, fs, &warm_rng) * prime_amp;
        } else {
            float sa = 0.0f, sb = 0.0f;
            fl_pv_exc_morph_sample(&tmp_vs, src_idx, prime_dt, fs, &warm_rng, &sa, &sb);
            pm->in_ring[pm->in_pos] = sa * prime_amp;
            pm->in_ring_b[pm->in_pos] = fl_pv_f2s16(sb * prime_amp);
        }
        pm->in_pos = (uint16_t)((pm->in_pos + 1u) & (FL_PVOC_N - 1u));
    }
}

static inline void fl_phase_voc_note_on(
    fl_phase_voc_part_t *pm, const int16_t p[8], uint32_t ti, uint32_t vi,
    uint32_t blk_id, uint8_t note, uint8_t vel, uint8_t mono_mode,
    uint32_t other_active, uint32_t other_held, uint32_t held_mask, uint8_t v_env_zero)
{
    if (!pm || vi >= FL_PVOC_POLY) {
        return;
    }

    if (!pm->inited) {
        memset(pm, 0, sizeof(*pm));
        pm->inited = 1u;
        pm->rng = 0x50564F43u ^ (ti * 2654435761u);
        pm->hop_cnt = (uint16_t)(FL_PVOC_HOP - FL_PVOC_CTL);
        pm->last_blk_id = blk_id - 1u;
        pm->rms_env = 0.08f;
        pm->makeup_sm = 1.0f;
        pm->last_note = note;
        pm->prime_vi = (uint8_t)vi;
        fl_tpt_smooth_snap(&pm->sm_frz,  (float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&pm->sm_blur, (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&pm->sm_form, (float)flm_clampi(p[3], -64, 63) * (24.0f / 63.0f));
        fl_tpt_smooth_snap(&pm->sm_pbin, (float)flm_clampi(p[4], -64, 63) * (12.0f / 63.0f));
        fl_tpt_smooth_snap(&pm->sm_robo, (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&pm->sm_tilt, (float)flm_clampi(p[6], -64, 63) * (1.0f / 63.0f));
        fl_tpt_smooth_snap(&pm->sm_wid,  (float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f));
    } else {
        uint32_t k;
        int frz_on = (p[1] > 2);
        int pitch_changed = (note != pm->last_note);
        int from_silence = (other_active == 0u && v_env_zero);
        int staccato_retrig = (other_held == 0u && v_env_zero && (pitch_changed || frz_on));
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

            memset(pm->in_ring, 0, sizeof(pm->in_ring));
            memset(pm->in_ring_b, 0, sizeof(pm->in_ring_b));
            memset(pm->ola_l, 0, sizeof(pm->ola_l));
            memset(pm->ola_r, 0, sizeof(pm->ola_r));
            memset(pm->prev_phi, 0, sizeof(pm->prev_phi));
            memset(pm->syn_phi, 0, sizeof(pm->syn_phi));
            memset(pm->blur_mag, 0, sizeof(pm->blur_mag));
            memset(pm->exc_acc, 0, sizeof(pm->exc_acc));
            memset(pm->exc_b_acc, 0, sizeof(pm->exc_b_acc));
            pm->dc_xl = 0.0f;
            pm->dc_yl = 0.0f;
            pm->dc_xr = 0.0f;
            pm->dc_yr = 0.0f;
            pm->adaa_l_x1 = 0.0f;
            pm->adaa_l_F1 = 0.0f;
            pm->adaa_r_x1 = 0.0f;
            pm->adaa_r_F1 = 0.0f;
            pm->in_pos = 0u;
            pm->ola_pos = 0u;
            pm->hop_cnt = (uint16_t)(FL_PVOC_HOP - FL_PVOC_CTL);
            pm->primed = 0u;
            pm->env_gate = 0.0f;
            pm->sc_env = 0.0f;
            pm->makeup_sm = 1.0f;
            if (pm->rms_env < 0.08f) {
                pm->rms_env = 0.08f;
            }
            pm->max_amp_blk = 0.0f;

            for (k = 0u; k < FL_PVOC_POLY; k++) {
                if (k != vi && (((held_mask & (1u << k)) == 0u) || mono_mode)) {
                    pm->v[k].muted = 1u;
                }
            }
        } else if (frz_on && pitch_changed) {
            for (k = 0u; k < FL_PVOC_BINS; k++) {
                pm->blur_mag[k] *= 0.35f;
            }
        }
        pm->last_note = note;
        pm->prime_vi = (uint8_t)vi;
    }

    pm->rendered_mask = 0u;

    fl_pvoc_vst_t *vs = &pm->v[vi];
    if (!vs->inited) {
        memset(vs, 0, sizeof(*vs));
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

    vs->ph  = fl_pv_wrap01((float)(vi & 7u) * 0.125f);
    vs->ph2 = fl_pv_wrap01(vs->ph + 0.173f);
    vs->ph3 = fl_pv_wrap01(vs->ph + 0.317f);
    vs->ph4 = fl_pv_wrap01(vs->ph + 0.541f);
    vs->ph5 = fl_pv_wrap01(vs->ph + 0.789f);
    vs->tr_env = 1.0f;
    vs->vel01 = flm_clampf((float)vel * (1.0f / 127.0f), 0.14f, 1.0f);
    pm->v[vi].muted = 0u;
}

static inline void fl_phase_voc_render_f32(
    fl_phase_voc_part_t *pm, const int16_t p[8], uint32_t vi,
    float fs, uint32_t blk_id, uint8_t in_steal_fade,
    float dt_in, uint32_t prime_vi, float prime_dt_in, float prime_amp_in,
    float cut_mod, float shape_mod, uint8_t is_mono,
    float amp0, float amp1, float voice_fs_scale,
    const float *sc_buf, float *out_l, float *out_r, uint32_t n)
{
    uint32_t i;
    if (!pm || !out_l || !out_r || n == 0u || n > FL_PVOC_CTL || vi >= FL_PVOC_POLY) {
        return;
    }
    if (in_steal_fade) {
        return;
    }

    fl_pvoc_vst_t *vs = &pm->v[vi];
    if (vs->muted) {
        return;
    }

    uint32_t src_idx = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_PVOC_SRC_N - 1);
    float frz_tgt  = flm_clampf((float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float blur_tgt = flm_clampf((float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float form_tgt = flm_clampf((float)flm_clampi(p[3], -64, 63) * (24.0f / 63.0f) + shape_mod * 12.0f, -24.0f, 24.0f);
    float pbin_tgt = flm_clampf((float)flm_clampi(p[4], -64, 63) * (12.0f / 63.0f), -12.0f, 12.0f);
    float robo_tgt = flm_clampf((float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float tilt_tgt = flm_clampf((float)flm_clampi(p[6], -64, 63) * (1.0f / 63.0f) + cut_mod * 0.45f, -1.0f, 1.0f);
    float wid_tgt  = is_mono ? 0.0f : flm_clampf((float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);

    float dt = flm_clampf(dt_in, 1e-5f, 0.42f);
    float d_amp = (amp1 - amp0) / (float)n;

    int new_block = (pm->rendered_mask == 0u) ||
                    (pm->last_blk_id != blk_id) ||
                    ((pm->rendered_mask & (1u << vi)) != 0u);

    if (new_block) {
        pm->rendered_mask = 0u;
        pm->last_blk_id = blk_id;

        if (!pm->primed && (amp1 > 0.01f || amp0 > 0.01f)) {
            uint32_t pvi = (prime_vi < FL_PVOC_POLY && pm->v[prime_vi].inited && !pm->v[prime_vi].muted)
                         ? prime_vi : vi;
            float p_dt  = (prime_dt_in > 0.0f) ? flm_clampf(prime_dt_in, 1e-5f, 0.42f) : dt;
            float p_amp = (prime_amp_in > 0.0f) ? prime_amp_in : flm_maxf(amp1, 0.15f);
            fl_pv_prime_ring(pm, &pm->v[pvi], src_idx, p_dt, p_amp, fs);
            pm->primed = 1u;
            pm->hop_cnt = (uint16_t)(FL_PVOC_HOP - (uint16_t)n);
        }

        float g_sm = fl_tpt_smooth_G(65.0f, fs / (float)n);
        float frz_c  = fl_tpt_smooth_step(&pm->sm_frz,  frz_tgt,  g_sm);
        float blur_c = fl_tpt_smooth_step(&pm->sm_blur, blur_tgt, g_sm);
        float form_c = fl_tpt_smooth_step(&pm->sm_form, form_tgt, g_sm);
        float pbin_c = fl_tpt_smooth_step(&pm->sm_pbin, pbin_tgt, g_sm);
        float robo_c = fl_tpt_smooth_step(&pm->sm_robo, robo_tgt, g_sm);
        float tilt_c = fl_tpt_smooth_step(&pm->sm_tilt, tilt_tgt, g_sm);
        float wid_c  = fl_tpt_smooth_step(&pm->sm_wid,  wid_tgt,  g_sm);

        for (i = 0u; i < n; i++) {
            pm->in_ring[pm->in_pos] = pm->exc_acc[i];
            pm->exc_acc[i] = 0.0f;
            if (src_idx >= FL_PV_SRC_MORPH_VOX_ICE) {
                float eb = pm->exc_b_acc[i];
                pm->exc_b_acc[i] = 0.0f;
                if (src_idx == FL_PV_SRC_MORPH_SC_ABYS && sc_buf) {
                    float sc = sc_buf[i];
                    float sc_abs = flm_fabsf(sc);
                    pm->sc_env += ((sc_abs > pm->sc_env) ? 0.025f : 0.0012f) * (sc_abs - pm->sc_env);
                    float sc_blend = flm_clampf((pm->sc_env - 0.0015f) * 35.0f, 0.0f, 1.0f);
                    eb = eb * (1.0f - sc_blend) + sc * (1.45f * sc_blend);
                }
                pm->in_ring_b[pm->in_pos] = fl_pv_f2s16(eb);
            } else {
                pm->exc_b_acc[i] = 0.0f;
            }
            pm->in_pos = (uint16_t)((pm->in_pos + 1u) & (FL_PVOC_N - 1u));
        }

        pm->hop_cnt = (uint16_t)(pm->hop_cnt + (uint16_t)n);
        if (pm->hop_cnt >= FL_PVOC_HOP) {
            pm->hop_cnt = (uint16_t)(pm->hop_cnt - (uint16_t)FL_PVOC_HOP);
            fl_pv_process_frame(pm, src_idx, frz_c, blur_c, form_c, pbin_c, robo_c, tilt_c, wid_c);
        }

        float env_tgt = flm_maxf(pm->max_amp_blk, flm_maxf(amp0, amp1));
        pm->max_amp_blk = 0.0f;
        float vfs_scale = voice_fs_scale * 0.84f;

        for (i = 0u; i < n; i++) {
            uint16_t rp = pm->ola_pos;
            float sl = pm->ola_l[rp];
            float sr = pm->ola_r[rp];
            pm->ola_l[rp] = 0.0f;
            pm->ola_r[rp] = 0.0f;
            pm->ola_pos = (uint16_t)((rp + 1u) & (FL_PVOC_N - 1u));

            float eg_rate = (env_tgt > pm->env_gate) ? 0.015f : 0.0028f;
            pm->env_gate += eg_rate * (env_tgt - pm->env_gate);

            float sq = 0.5f * (sl * sl + sr * sr);
            pm->rms_env += 0.00085f * (sq - pm->rms_env);
            if (pm->rms_env < 0.08f) {
                pm->rms_env = 0.08f;
            }
            float rms_cur = flm_sqrtf(pm->rms_env);
            float agc_g = flm_clampf(0.58f / (0.06f + rms_cur), 0.75f, 1.65f);

            float in_l = sl * agc_g * (0.20f + 0.80f * pm->env_gate);
            float in_r = sr * agc_g * (0.20f + 0.80f * pm->env_gate);

            float dcl = in_l - pm->dc_xl + 0.9965f * pm->dc_yl;
            pm->dc_xl = in_l;
            pm->dc_yl = dcl;
            float dcr = in_r - pm->dc_xr + 0.9965f * pm->dc_yr;
            pm->dc_xr = in_r;
            pm->dc_yr = dcr;

            float sat_l = flm_tanh_adaa1(dcl * 1.15f, &pm->adaa_l_x1, &pm->adaa_l_F1);
            float sat_r = flm_tanh_adaa1(dcr * 1.15f, &pm->adaa_r_x1, &pm->adaa_r_F1);

            float out_s_l = flm_clampf(sat_l * vfs_scale, -0.43f, 0.43f);
            float out_s_r = flm_clampf(sat_r * vfs_scale, -0.43f, 0.43f);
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

        pm->dc_xl = fl_pv_flushf(pm->dc_xl);
        pm->dc_yl = fl_pv_flushf(pm->dc_yl);
        pm->dc_xr = fl_pv_flushf(pm->dc_xr);
        pm->dc_yr = fl_pv_flushf(pm->dc_yr);
        pm->rms_env = fl_pv_flushf(pm->rms_env);
        if (pm->rms_env < 0.08f) {
            pm->rms_env = 0.08f;
        }
        pm->env_gate = fl_pv_flushf(pm->env_gate);
        pm->sc_env = fl_pv_flushf(pm->sc_env);
    }

    pm->rendered_mask |= (1u << vi);

    if (amp1 > pm->max_amp_blk) {
        pm->max_amp_blk = amp1;
    }
    if (amp0 > pm->max_amp_blk) {
        pm->max_amp_blk = amp0;
    }
    if (src_idx < FL_PV_SRC_MORPH_VOX_ICE) {
        for (i = 0u; i < n; i++) {
            float amp_cur = amp0 + d_amp * (float)i;
            if (vs->fade_rem > 0u) {
                amp_cur *= 1.0f - (float)vs->fade_rem * (1.0f / 64.0f);
                vs->fade_rem--;
            }
            float exc = fl_pv_exc_sample(vs, src_idx, dt, fs, &pm->rng);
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
            fl_pv_exc_morph_sample(vs, src_idx, dt, fs, &pm->rng, &exc_a, &exc_b);
            pm->exc_acc[i]   += exc_a * amp_cur;
            pm->exc_b_acc[i] += exc_b * amp_cur;
        }
    }

    if (new_block) {
        for (i = 0u; i < n; i++) {
            out_l[i] += pm->blk_l[i];
            out_r[i] += pm->blk_r[i];
        }
    }
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_PHASE_VOC_KERNEL_H */
