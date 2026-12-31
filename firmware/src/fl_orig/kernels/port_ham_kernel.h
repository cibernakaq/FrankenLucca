/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #95 PORT-HAM
 * Falaize-Helie (2016/2020) Port-Hamiltonian Coupled Nonlinear Multiphysics Resonator.
 * Zero dependency on core.h, dsp_float.h, or any GPL shell; zero static globals. */
#ifndef FL_ORIG_PORT_HAM_KERNEL_H
#define FL_ORIG_PORT_HAM_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_PHM_N_SYS 6u

typedef struct {
    float q1, p1;
    float q2, p2;
    float exc_env;
    float exc_ph;
    float bow_ph;
    float dc_lx, dc_ly, dc_rx, dc_ry;
    float f0;
    float vel_g;
    flm_hiir_2x_t hiir_l;
    flm_hiir_2x_t hiir_r;
    uint8_t active;
} fl_phm_voice_t;

static inline void fl_phm_note_on(fl_phm_voice_t *vs, const int16_t p[8], uint8_t note, uint8_t vel)
{
    uint32_t sys = (uint32_t)flm_clampi(p[0], 0, (int32_t)(FL_PHM_N_SYS - 1u));
    float vel01 = (float)(vel ? vel : 100u) * (1.0f / 127.0f);
    float hard = (float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f);
    vs->f0 = 440.0f * flm_exp2f(((float)note - 69.0f) * (1.0f / 12.0f));
    vs->vel_g = 0.32f + 0.68f * vel01;
    vs->q1 = (sys == 5u ? 0.95f : 0.72f) * (0.35f + 0.65f * hard) * vel01;
    vs->p1 = (0.35f + 0.65f * hard) * vel01 * (sys == 1u ? 0.85f : 0.40f);
    vs->q2 = (sys == 5u ? -0.68f : -0.22f) * vel01;
    vs->p2 = (sys == 1u ? 0.55f : 0.18f) * hard * vel01;
    vs->exc_env = 0.55f + 0.85f * hard;
    vs->exc_ph = 0.0f;
    vs->bow_ph = 0.0f;
    vs->dc_lx = vs->dc_ly = vs->dc_rx = vs->dc_ry = 0.0f;
    flm_hiir_2x_init(&vs->hiir_l);
    flm_hiir_2x_init(&vs->hiir_r);
    vs->active = 1u;
}

static inline void fl_phm_grad(uint32_t sys, float q1, float q2, float w2, float alpha_nl,
                               float kc, float *gH1, float *gH2)
{
    float dq = q1 - q2;
    switch (sys) {
    case 1u: {
        float q1s = q1 * q1, q2s = q2 * q2;
        *gH1 = q1 + alpha_nl * (q1 * q1s) + kc * (q1 * q2s + 0.35f * dq);
        *gH2 = w2 * q2 + alpha_nl * 0.82f * (q2 * q2s) + kc * (q2 * q1s - 0.35f * dq);
        break;
    }
    case 2u: {
        float q1s = q1 * q1;
        *gH1 = q1 * (1.0f + 0.65f * alpha_nl * q1s) + kc * 0.45f * dq;
        *gH2 = (0.35f * w2) * q2 - kc * 0.60f * dq + 0.25f * alpha_nl * (q2 * q2 * q2);
        break;
    }
    case 3u: {
        float s = 0.65f + 1.55f * alpha_nl;
        float flux = flm_tanhf(s * q1) / s;
        float cpl  = kc * 0.22f * dq;
        *gH1 = flux + cpl;
        *gH2 = w2 * q2 - cpl + 0.35f * flm_tanhf(s * q2) / s - 0.35f * q2;
        break;
    }
    case 4u: {
        float q1s = q1 * q1;
        *gH1 = q1 + 0.28f * alpha_nl * (q1 * q1s) + kc * 0.28f * dq;
        *gH2 = w2 * q2 - kc * 0.28f * dq;
        break;
    }
    case 5u: {
        float s1 = flm_sinf(q1 * 1.4f) / 1.4f;
        float s12 = flm_sinf((q1 - q2) * (1.0f + 0.65f * alpha_nl));
        *gH1 = s1 + kc * 0.52f * s12;
        *gH2 = w2 * (flm_sinf(q2 * 1.25f) / 1.25f) - kc * 0.58f * s12;
        break;
    }
    case 0u:
    default: {
        float comp = 1.0f / (1.0f + 0.14f * alpha_nl);
        float cpl = kc * 0.26f * dq;
        *gH1 = (q1 + alpha_nl * 0.90f * q1 * q1 * q1) * comp + cpl;
        *gH2 = (w2 * q2 + alpha_nl * 0.45f * q2 * q2 * q2) * comp - cpl;
        break;
    }
    }
}

/* Fast deterministic float helpers matching fl_simd.h (zero libm drift, zero double-precision overhead). */
static inline float fl_phm_sin_turns_f(float ph)
{
    float x = (ph - flm_floorf(ph + 0.5f)) * FLM_TAU;
    float x2 = x * x;
    float p = 1.345176048e-10f;
    p = p * x2 - 2.467706523e-08f;
    p = p * x2 + 2.752946668e-06f;
    p = p * x2 - 1.984015614e-04f;
    p = p * x2 + 8.333310417e-03f;
    p = p * x2 - 1.666666459e-01f;
    p = p * x2 + 9.999999946e-01f;
    return p * x;
}

static inline float fl_phm_sinf(float x)
{
    return fl_phm_sin_turns_f(x * (1.0f / FLM_TAU));
}

static inline float fl_phm_expf(float x)
{
    if (x < -87.3f) return 0.0f;
    float xc = x > 88.7f ? 88.7f : x;
    const float log2e = 1.44269504088896f;
    const float ln2_hi = 0.693145752f;
    const float ln2_lo = 1.42860677e-6f;
    float n = flm_floorf(xc * log2e + 0.5f);
    float red = (xc - n * ln2_hi) - n * ln2_lo;
    float tx = red * log2e;
    float fl = flm_floorf(tx + 0.5f);
    float f = tx - fl;
    float p = 1.534580891e-04f;
    p = p * f + 1.339993158e-03f;
    p = p * f + 9.618488972e-03f;
    p = p * f + 5.550328776e-02f;
    p = p * f + 2.402264689e-01f;
    p = p * f + 6.931472057e-01f;
    p = p * f + 1.0f;
    uint32_t bits;
    memcpy(&bits, &p, sizeof(bits));
    bits += (uint32_t)((int32_t)n + (int32_t)fl) << 23;
    float out;
    memcpy(&out, &bits, sizeof(out));
    return out;
}

/* Clamped [7/6] Pade rational tanh: strictly monotonic, max err 9.6e-5 (-80.4 dB) on (-inf, +inf). */
static inline float fl_phm_tanhf(float x)
{
    if (x >= 5.0f) return 1.0f;
    if (x <= -5.0f) return -1.0f;
    float x2 = x * x;
    float num = x * (((x2 + 378.0f) * x2 + 17325.0f) * x2 + 135135.0f);
    float den = ((28.0f * x2 + 3150.0f) * x2 + 62370.0f) * x2 + 135135.0f;
    float y = num / den;
    return flm_clampf(y, -1.0f, 1.0f);
}

FL_SIMD_INLINE fl_f32x4_t fl_phm_tanh4(fl_f32x4_t x)
{
    const fl_f32x4_t lo = fl_vsplat4(-5.0f);
    const fl_f32x4_t hi = fl_vsplat4(5.0f);
    const fl_f32x4_t c135135 = fl_vsplat4(135135.0f);
    const fl_f32x4_t c62370  = fl_vsplat4(62370.0f);
    const fl_f32x4_t c17325  = fl_vsplat4(17325.0f);
    const fl_f32x4_t c3150   = fl_vsplat4(3150.0f);
    const fl_f32x4_t c378    = fl_vsplat4(378.0f);
    const fl_f32x4_t c28     = fl_vsplat4(28.0f);
    fl_f32x4_t xc = fl_vclamp4(x, lo, hi);
    fl_f32x4_t x2 = fl_vmul4(xc, xc);
    fl_f32x4_t num = fl_vmul4(xc, fl_vfma4(x2, fl_vfma4(x2, fl_vadd4(x2, c378), c17325), c135135));
    fl_f32x4_t den = fl_vfma4(x2, fl_vfma4(x2, fl_vfma4(c28, x2, c3150), c62370), c135135);
    return fl_vclamp4(fl_vdiv4(num, den), fl_vsplat4(-1.0f), fl_vsplat4(1.0f));
}

typedef struct {
    float dt;
    float half_dt;
    float w2;
    float alpha_nl;
    float kc;
    float damp;
    float damp2;
    float drive;
    float v_bow;
    float exc_dt;
    float exc_amp;
    float exc_dec;
    float bow_dt;
    float body_qw;
    float body_plw;
    float body_prw;
    float cpl_qw;
    float cpl_pw;
    float drv_sat;
    /* System-specific hoisted coefficients & reciprocals */
    float s0_comp, s0_a1, s0_a2, s0_kc;
    float s1_a2;
    float s2_a1, s2_a2, s2_w2, s2_kc1, s2_kc2;
    float s3_s, s3_inv_s, s3_kc, s3_035_inv_s;
    float s4_a1, s4_kc;
    float s5_k12, s5_w2_inv125, s5_kc1, s5_kc2;
} fl_phm_params_t;

static inline void fl_phm_grad_fast(uint32_t sys, float q1, float q2, const fl_phm_params_t *pm,
                                    float *gH1, float *gH2)
{
    float dq = q1 - q2;
    switch (sys) {
    case 1u: {
        float q1s = q1 * q1, q2s = q2 * q2;
        *gH1 = q1 + pm->alpha_nl * (q1 * q1s) + pm->kc * (q1 * q2s + 0.35f * dq);
        *gH2 = pm->w2 * q2 + pm->s1_a2 * (q2 * q2s) + pm->kc * (q2 * q1s - 0.35f * dq);
        break;
    }
    case 2u: {
        float q1s = q1 * q1;
        *gH1 = q1 * (1.0f + pm->s2_a1 * q1s) + pm->s2_kc1 * dq;
        *gH2 = pm->s2_w2 * q2 - pm->s2_kc2 * dq + pm->s2_a2 * (q2 * q2 * q2);
        break;
    }
    case 3u: {
        float flux = fl_phm_tanhf(pm->s3_s * q1) * pm->s3_inv_s;
        float cpl  = pm->s3_kc * dq;
        *gH1 = flux + cpl;
        *gH2 = pm->w2 * q2 - cpl + pm->s3_035_inv_s * fl_phm_tanhf(pm->s3_s * q2) - 0.35f * q2;
        break;
    }
    case 4u: {
        float q1s = q1 * q1;
        *gH1 = q1 + pm->s4_a1 * (q1 * q1s) + pm->s4_kc * dq;
        *gH2 = pm->w2 * q2 - pm->s4_kc * dq;
        break;
    }
    case 5u: {
        float s1  = fl_phm_sinf(q1 * 1.4f) * (1.0f / 1.4f);
        float s12 = fl_phm_sinf(dq * pm->s5_k12);
        *gH1 = s1 + pm->s5_kc1 * s12;
        *gH2 = pm->s5_w2_inv125 * fl_phm_sinf(q2 * 1.25f) - pm->s5_kc2 * s12;
        break;
    }
    case 0u:
    default: {
        float cpl = pm->s0_kc * dq;
        *gH1 = (q1 + pm->s0_a1 * q1 * q1 * q1) * pm->s0_comp + cpl;
        *gH2 = (pm->w2 * q2 + pm->s0_a2 * q2 * q2 * q2) * pm->s0_comp - cpl;
        break;
    }
    }
}

FL_SIMD_INLINE void fl_phm_render_sys(
    const uint32_t sys,
    fl_phm_voice_t *vs,
    const fl_phm_params_t *pm,
    float gain_cur,
    float gain_step,
    float *out_l,
    float *out_r,
    uint32_t n)
{
    const float dt = pm->dt;
    const float half_dt = pm->half_dt;
    const float damp = pm->damp;
    const float damp2 = pm->damp2;
    const float drive = pm->drive;
    const float v_bow = pm->v_bow;
    const float exc_dt = pm->exc_dt;
    const float exc_amp = pm->exc_amp;
    const float exc_dec = pm->exc_dec;
    const float bow_dt = pm->bow_dt;
    const float body_qw = pm->body_qw;
    const float body_plw = pm->body_plw;
    const float body_prw = pm->body_prw;
    const float cpl_qw = pm->cpl_qw;
    const float cpl_pw = pm->cpl_pw;
    const fl_f32x4_t v_drv_sat = fl_vsplat4(pm->drv_sat);
    const fl_f32x4_t v_out90   = fl_vsplat4(0.90f);
    const int has_drive = (drive > 0.0f);

    float q1 = vs->q1, p1 = vs->p1, q2 = vs->q2, p2 = vs->p2;
    float exc_env = vs->exc_env, exc_ph = vs->exc_ph, bow_ph = vs->bow_ph;
    float dclx = vs->dc_lx, dcly = vs->dc_ly, dcrx = vs->dc_rx, dcry = vs->dc_ry;
    flm_hiir_2x_t hiir_l = vs->hiir_l;
    flm_hiir_2x_t hiir_r = vs->hiir_r;
    FL_ALIGN16 float sat_buf[4];
    uint32_t i;

    for (i = 0u; i < n; i++) {
        float u = 0.0f;
        if (exc_env > 1e-4f) {
            u += exc_env * exc_amp * fl_phm_sin_turns_f(exc_ph + 0.25f);
            exc_ph += exc_dt;
            if (exc_ph >= 1.0f) exc_ph -= 1.0f;
            exc_env *= exc_dec;
        }
        if (sys != 4u && has_drive) {
            u += drive * fl_phm_sin_turns_f(bow_ph);
            bow_ph += bow_dt;
            if (bow_ph >= 1.0f) bow_ph -= 1.0f;
        }

        /* Sub-step 0 */
        float sin_bow0 = 0.0f, sin_bow1 = 0.0f;
        float u_bow0 = u, u_mid0 = u;
        if (sys == 4u && has_drive) {
            sin_bow0 = fl_phm_sin_turns_f(bow_ph);
            bow_ph += bow_dt;
            if (bow_ph >= 1.0f) bow_ph -= 1.0f;
            sin_bow1 = fl_phm_sin_turns_f(bow_ph);
            float slip0 = v_bow - p1;
            float mu0 = 1.60f * fl_phm_expf(-slip0 * slip0 * 0.85f) + 0.22f;
            u_bow0 = u + drive * (1.85f * slip0 * mu0 + 0.22f * sin_bow0);
        }
        float gH1a, gH2a, gH1m, gH2m;
        fl_phm_grad_fast(sys, q1, q2, pm, &gH1a, &gH2a);
        float p1_h = p1 + half_dt * (-gH1a - damp * p1 + u_bow0);
        float p2_h = p2 + half_dt * (-gH2a - damp2 * p2);
        float q1_h = q1 + half_dt * p1_h;
        float q2_h = q2 + half_dt * p2_h;
        if (sys == 4u && has_drive) {
            float slip_h = v_bow - p1_h;
            float mu_h = 1.60f * fl_phm_expf(-slip_h * slip_h * 0.85f) + 0.22f;
            u_mid0 = u + drive * (1.85f * slip_h * mu_h + 0.22f * sin_bow1);
        }
        fl_phm_grad_fast(sys, q1_h, q2_h, pm, &gH1m, &gH2m);
        p1 += dt * (-gH1m - damp * p1_h + u_mid0);
        p2 += dt * (-gH2m - damp2 * p2_h);
        q1 += dt * p1_h;
        q2 += dt * p2_h;
        if (sys == 5u || sys == 3u) {
            if (q1 > 2.2f) { q1 = 2.2f; if (p1 > 0.0f) p1 *= -0.35f; }
            else if (q1 < -2.2f) { q1 = -2.2f; if (p1 < 0.0f) p1 *= -0.35f; }
            if (q2 > 2.2f) { q2 = 2.2f; if (p2 > 0.0f) p2 *= -0.35f; }
            else if (q2 < -2.2f) { q2 = -2.2f; if (p2 < 0.0f) p2 *= -0.35f; }
        }
        q1 = flm_clampf(q1, -2.6f, 2.6f);
        p1 = flm_clampf(p1, -2.6f, 2.6f);
        q2 = flm_clampf(q2, -2.6f, 2.6f);
        p2 = flm_clampf(p2, -2.6f, 2.6f);
        float cpl0 = q2 * cpl_qw + p2 * cpl_pw;
        sat_buf[0] = (q1 * body_qw + p1 * body_plw) + cpl0;
        sat_buf[1] = (q1 * body_qw + p1 * body_prw) - cpl0;

        /* Sub-step 1 (sin_bow1 unchanged from sub-step 0 midpoint) */
        float u_bow1 = u, u_mid1 = u;
        if (sys == 4u && has_drive) {
            float slip1 = v_bow - p1;
            float mu1 = 1.60f * fl_phm_expf(-slip1 * slip1 * 0.85f) + 0.22f;
            u_bow1 = u + drive * (1.85f * slip1 * mu1 + 0.22f * sin_bow1);
        }
        fl_phm_grad_fast(sys, q1, q2, pm, &gH1a, &gH2a);
        p1_h = p1 + half_dt * (-gH1a - damp * p1 + u_bow1);
        p2_h = p2 + half_dt * (-gH2a - damp2 * p2);
        q1_h = q1 + half_dt * p1_h;
        q2_h = q2 + half_dt * p2_h;
        if (sys == 4u && has_drive) {
            float slip_h = v_bow - p1_h;
            float mu_h = 1.60f * fl_phm_expf(-slip_h * slip_h * 0.85f) + 0.22f;
            u_mid1 = u + drive * (1.85f * slip_h * mu_h + 0.22f * sin_bow1);
        }
        fl_phm_grad_fast(sys, q1_h, q2_h, pm, &gH1m, &gH2m);
        p1 += dt * (-gH1m - damp * p1_h + u_mid1);
        p2 += dt * (-gH2m - damp2 * p2_h);
        q1 += dt * p1_h;
        q2 += dt * p2_h;
        if (sys == 5u || sys == 3u) {
            if (q1 > 2.2f) { q1 = 2.2f; if (p1 > 0.0f) p1 *= -0.35f; }
            else if (q1 < -2.2f) { q1 = -2.2f; if (p1 < 0.0f) p1 *= -0.35f; }
            if (q2 > 2.2f) { q2 = 2.2f; if (p2 > 0.0f) p2 *= -0.35f; }
            else if (q2 < -2.2f) { q2 = -2.2f; if (p2 < 0.0f) p2 *= -0.35f; }
        }
        q1 = flm_clampf(q1, -2.6f, 2.6f);
        p1 = flm_clampf(p1, -2.6f, 2.6f);
        q2 = flm_clampf(q2, -2.6f, 2.6f);
        p2 = flm_clampf(p2, -2.6f, 2.6f);
        float cpl1 = q2 * cpl_qw + p2 * cpl_pw;
        sat_buf[2] = (q1 * body_qw + p1 * body_plw) + cpl1;
        sat_buf[3] = (q1 * body_qw + p1 * body_prw) - cpl1;

        /* 4-lane SIMD saturation for both oversampled stereo pairs */
        fl_vstore4(sat_buf, fl_vmul4(fl_phm_tanh4(fl_vmul4(fl_vload4(sat_buf), v_drv_sat)), v_out90));

        float sl = flm_hiir_2x_down(&hiir_l, sat_buf[0], sat_buf[2]);
        float sr = flm_hiir_2x_down(&hiir_r, sat_buf[1], sat_buf[3]);
        float yl = sl - dclx + 0.9965f * dcly; dclx = sl; dcly = yl;
        float yr = sr - dcrx + 0.9965f * dcry; dcrx = sr; dcry = yr;
        out_l[i] += yl * gain_cur;
        out_r[i] += yr * gain_cur;
        gain_cur += gain_step;
    }

    vs->q1 = flm_flush(q1); vs->p1 = flm_flush(p1);
    vs->q2 = flm_flush(q2); vs->p2 = flm_flush(p2);
    vs->exc_env = exc_env; vs->exc_ph = exc_ph; vs->bow_ph = bow_ph;
    vs->dc_lx = flm_flush(dclx); vs->dc_ly = flm_flush(dcly);
    vs->dc_rx = flm_flush(dcrx); vs->dc_ry = flm_flush(dcry);
    vs->hiir_l = hiir_l;
    vs->hiir_r = hiir_r;
}

static inline void fl_phm_render_f32(
    fl_phm_voice_t *vs,
    const fl_orig_voice_in_t *in,
    float a0,
    float a1,
    float tgt_hz,
    float cut_mod,
    float shape_mod,
    float sartic_pitch_mul,
    float damp_add,
    float damp_mul,
    float *out_l,
    float *out_r,
    uint32_t n)
{
    if (!vs || !vs->active || !in || !out_l || !out_r || n == 0u) return;
    if (a0 <= 1e-6f && a1 <= 1e-6f && !in->gate) return;

    uint32_t sys    = (uint32_t)flm_clampi(in->p[0], 0, (int32_t)(FL_PHM_N_SYS - 1u));
    float hard01    = (float)flm_clampi(in->p[1], 0, 127) * (1.0f / 127.0f);
    float nl01      = (float)flm_clampi(in->p[2], 0, 127) * (1.0f / 127.0f);
    float cpl01     = (float)flm_clampi(in->p[3], 0, 127) * (1.0f / 127.0f);
    float ratio01   = (float)flm_clampi(in->p[4], 0, 127) * (1.0f / 127.0f);
    float damp01    = (float)flm_clampi(in->p[5], 0, 127) * (1.0f / 127.0f);
    float sustain01 = (float)flm_clampi(in->p[6], 0, 127) * (1.0f / 127.0f);
    float spread    = (float)flm_clampi(in->p[7], 0, 127) * (1.0f / 127.0f);

    nl01 = flm_clampf(nl01 + shape_mod * 0.65f, 0.0f, 1.0f);

    float da = (a1 - a0) / (float)n;
    float gain_cur = a0 * vs->vel_g * 0.52f;
    float gain_step = da * vs->vel_g * 0.52f;

    float fs = in->sample_rate > 1000.0f ? in->sample_rate : 44100.0f;
    float inv_fs = 1.0f / fs;
    float f0 = (tgt_hz > 20.0f && tgt_hz < 4200.0f) ? tgt_hz : vs->f0;
    f0 *= (sartic_pitch_mul > 0.0f ? sartic_pitch_mul : 1.0f);

    float f0_clamped = flm_clampf(f0, 24.0f, 3600.0f);
    float dt = 0.5f * (FLM_TAU * f0_clamped) * inv_fs;
    if (dt > 0.28f) dt = 0.28f;

    float r_sec = (sys == 1u) ? (1.414f + ratio01 * 2.40f)
                : (sys == 2u) ? (0.58f  + ratio01 * 1.15f)
                : (sys == 3u) ? (1.00f  + ratio01 * 2.00f)
                : (sys == 4u) ? (1.50f  + ratio01 * 2.00f)
                : (sys == 5u) ? (0.72f  + ratio01 * 2.60f)
                :               (1.00f  + ratio01 * 3.00f);
    float w2 = r_sec * r_sec;
    float alpha_nl = nl01 * ((sys == 1u) ? 2.8f : (sys == 3u ? 2.2f : (sys == 5u ? 1.8f : 1.6f)));
    float kc = cpl01 * ((sys == 1u) ? 1.15f : 0.72f);

    float damp = ((0.0018f + damp01 * damp01 * 0.085f) * damp_mul + damp_add) * (220.0f / flm_clampf(f0_clamped, 55.0f, 3600.0f));
    if (damp > 0.25f) damp = 0.25f;
    float bright_mix = flm_clampf(0.10f + 0.55f * hard01 + cut_mod * 0.45f, 0.05f, 0.85f);

    fl_phm_params_t pm;
    pm.dt       = dt;
    pm.half_dt  = 0.5f * dt;
    pm.w2       = w2;
    pm.alpha_nl = alpha_nl;
    pm.kc       = kc;
    pm.damp     = damp;
    pm.damp2    = damp * (sys == 2u ? 1.65f : (sys == 1u ? 0.72f : 1.18f));
    pm.drive    = (in->gate && sustain01 > 0.02f) ? (sustain01 * (sys == 4u ? 0.22f : 0.14f)) : 0.0f;
    pm.v_bow    = 0.85f + 0.45f * sustain01;
    pm.exc_dt   = (f0_clamped * (1.0f + 1.5f * hard01)) * inv_fs;
    pm.exc_amp  = 0.18f + 0.16f * hard01;
    pm.exc_dec  = flm_expf(-inv_fs / (0.004f + 0.028f * (1.0f - hard01)));
    pm.bow_dt   = f0_clamped * inv_fs;
    pm.body_qw  = 1.0f - 0.32f * bright_mix;
    pm.body_plw = 0.48f * bright_mix;
    pm.body_prw = 0.42f * bright_mix;
    pm.cpl_qw   = (sys == 1u ? 0.85f : 0.62f) * spread;
    pm.cpl_pw   = (sys == 1u ? 0.35f : 0.22f) * spread;
    pm.drv_sat  = (sys == 4u) ? 1.05f : 1.35f;

    pm.s0_comp      = 1.0f / (1.0f + 0.14f * alpha_nl);
    pm.s0_a1        = 0.90f * alpha_nl;
    pm.s0_a2        = 0.45f * alpha_nl;
    pm.s0_kc        = kc * 0.26f;
    pm.s1_a2        = 0.82f * alpha_nl;
    pm.s2_a1        = 0.65f * alpha_nl;
    pm.s2_a2        = 0.25f * alpha_nl;
    pm.s2_w2        = 0.35f * w2;
    pm.s2_kc1       = kc * 0.45f;
    pm.s2_kc2       = kc * 0.60f;
    pm.s3_s         = 0.65f + 1.55f * alpha_nl;
    pm.s3_inv_s     = 1.0f / pm.s3_s;
    pm.s3_kc        = kc * 0.22f;
    pm.s3_035_inv_s = 0.35f * pm.s3_inv_s;
    pm.s4_a1        = 0.28f * alpha_nl;
    pm.s4_kc        = kc * 0.28f;
    pm.s5_k12       = 1.0f + 0.65f * alpha_nl;
    pm.s5_w2_inv125 = w2 * (1.0f / 1.25f);
    pm.s5_kc1       = kc * 0.52f;
    pm.s5_kc2       = kc * 0.58f;

    switch (sys) {
    case 0u: fl_phm_render_sys(0u, vs, &pm, gain_cur, gain_step, out_l, out_r, n); break;
    case 1u: fl_phm_render_sys(1u, vs, &pm, gain_cur, gain_step, out_l, out_r, n); break;
    case 2u: fl_phm_render_sys(2u, vs, &pm, gain_cur, gain_step, out_l, out_r, n); break;
    case 3u: fl_phm_render_sys(3u, vs, &pm, gain_cur, gain_step, out_l, out_r, n); break;
    case 4u: fl_phm_render_sys(4u, vs, &pm, gain_cur, gain_step, out_l, out_r, n); break;
    default: fl_phm_render_sys(5u, vs, &pm, gain_cur, gain_step, out_l, out_r, n); break;
    }
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_PORT_HAM_KERNEL_H */
