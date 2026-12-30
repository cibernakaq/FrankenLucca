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
        float flux = 0.88f * (flm_tanhf(s * q1) / s) + 0.12f * q1;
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
    float gain_cur = a0 * vs->vel_g;
    float gain_step = da * vs->vel_g;

    float fs = in->sample_rate > 1000.0f ? in->sample_rate : 44100.0f;
    float f0 = (tgt_hz > 20.0f && tgt_hz < 4200.0f) ? tgt_hz : vs->f0;
    f0 *= (sartic_pitch_mul > 0.0f ? sartic_pitch_mul : 1.0f);

    float f0_clamped = flm_clampf(f0, 24.0f, 3600.0f);
    float dt = 0.5f * (FLM_TAU * f0_clamped) / fs;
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
    float damp2 = damp * (sys == 2u ? 1.65f : (sys == 1u ? 0.72f : 1.18f));
    float drive = (in->gate && sustain01 > 0.02f) ? (sustain01 * (sys == 4u ? 0.22f : 0.14f)) : 0.0f;
    float exc_dec = flm_expf(-1.0f / (fs * (0.004f + 0.028f * (1.0f - hard01))));
    float bright_mix = flm_clampf(0.10f + 0.55f * hard01 + cut_mod * 0.45f, 0.05f, 0.85f);

    float q1 = vs->q1, p1 = vs->p1, q2 = vs->q2, p2 = vs->p2;
    float dclx = vs->dc_lx, dcly = vs->dc_ly, dcrx = vs->dc_rx, dcry = vs->dc_ry;
    uint32_t i, os;
    for (i = 0u; i < n; i++) {
        float u = 0.0f;
        if (vs->exc_env > 1e-4f) {
            u += vs->exc_env * (0.18f + 0.16f * hard01) * flm_cosf(vs->exc_ph * FLM_TAU);
            vs->exc_ph += (f0_clamped * (1.0f + 1.5f * hard01)) / fs;
            if (vs->exc_ph >= 1.0f) vs->exc_ph -= 1.0f;
            vs->exc_env *= exc_dec;
        }
        if (drive > 0.0f && sys != 4u) {
            u += drive * flm_sin_turns(vs->bow_ph);
            vs->bow_ph += (f0_clamped / fs);
            if (vs->bow_ph >= 1.0f) vs->bow_ph -= 1.0f;
        }

        float os_l[2], os_r[2];
        for (os = 0u; os < 2u; os++) {
            float u_bow = u;
            if (drive > 0.0f && sys == 4u) {
                float v_bow = 0.85f + 0.45f * sustain01;
                float slip = v_bow - p1;
                float mu_s = 1.60f * flm_expf(-slip * slip * 0.85f) + 0.22f;
                u_bow += drive * (1.85f * slip * mu_s + 0.22f * flm_sin_turns(vs->bow_ph));
                if (os == 0u) {
                    vs->bow_ph += (f0_clamped / fs);
                    if (vs->bow_ph >= 1.0f) vs->bow_ph -= 1.0f;
                }
            }
            float gH1a, gH2a, gH1m, gH2m;
            fl_phm_grad(sys, q1, q2, w2, alpha_nl, kc, &gH1a, &gH2a);
            float p1_h = p1 + 0.5f * dt * (-gH1a - damp * p1 + u_bow);
            float p2_h = p2 + 0.5f * dt * (-gH2a - damp2 * p2);
            float q1_h = q1 + 0.5f * dt * p1_h;
            float q2_h = q2 + 0.5f * dt * p2_h;

            float u_mid = u;
            if (drive > 0.0f && sys == 4u) {
                float v_bow = 0.85f + 0.45f * sustain01;
                float slip_h = v_bow - p1_h;
                float mu_h = 1.60f * flm_expf(-slip_h * slip_h * 0.85f) + 0.22f;
                u_mid += drive * (1.85f * slip_h * mu_h + 0.22f * flm_sin_turns(vs->bow_ph));
            }
            fl_phm_grad(sys, q1_h, q2_h, w2, alpha_nl, kc, &gH1m, &gH2m);
            p1 += dt * (-gH1m - damp * p1_h + u_mid);
            p2 += dt * (-gH2m - damp2 * p2_h);
            q1 += dt * (p1_h);
            q2 += dt * (p2_h);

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

            float body_l = q1 * (1.0f - 0.32f * bright_mix) + p1 * (0.48f * bright_mix);
            float body_r = q1 * (1.0f - 0.32f * bright_mix) + p1 * (0.42f * bright_mix);
            float cpl_sig = (sys == 1u ? (q2 * 0.85f + p2 * 0.35f) : (q2 * 0.62f + p2 * 0.22f)) * spread;
            float drv_sat = (sys == 4u) ? 1.05f : 1.35f;
            os_l[os] = flm_tanhf((body_l + cpl_sig) * drv_sat) * 0.90f;
            os_r[os] = flm_tanhf((body_r - cpl_sig) * drv_sat) * 0.90f;
        }

        float sl = flm_hiir_2x_down(&vs->hiir_l, os_l[0], os_l[1]);
        float sr = flm_hiir_2x_down(&vs->hiir_r, os_r[0], os_r[1]);
        float yl = sl - dclx + 0.9965f * dcly; dclx = sl; dcly = yl;
        float yr = sr - dcrx + 0.9965f * dcry; dcrx = sr; dcry = yr;
        out_l[i] += yl * gain_cur * 0.52f;
        out_r[i] += yr * gain_cur * 0.52f;
        gain_cur += gain_step;
    }
    vs->q1 = flm_flush(q1); vs->p1 = flm_flush(p1);
    vs->q2 = flm_flush(q2); vs->p2 = flm_flush(p2);
    vs->dc_lx = flm_flush(dclx); vs->dc_ly = flm_flush(dcly);
    vs->dc_rx = flm_flush(dcrx); vs->dc_ry = flm_flush(dcry);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_PORT_HAM_KERNEL_H */
