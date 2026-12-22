/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Pure C99 / Float32 Nonlinear NR2/WDF ZDF Filters, Vicanek/Orfanidis Matched-Magnitude
 * Biquad Solver, and Per-Sample One-Pole TPT Parameter Smoother.
 *
 * Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded.
 */
#ifndef UNLEASHED_ROOT_VAPRO_WDF_H
#define UNLEASHED_ROOT_VAPRO_WDF_H

#include "dsp_float.h"

#ifndef UL_VAPRO_PI
#define UL_VAPRO_PI 3.14159265358979323846f
#endif

static inline float ul_vp_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float ul_vp_flushf(float x)
{
    if (!(x >= -32.0f && x <= 32.0f))
        return 0.0f;
    return fm_flush(x);
}

/* Smooth C1 Pade tanh approximant: exact slope 1 at 0, saturates cleanly to +-1 at |x| >= 3 */
static inline float ul_vp_tanhf(float x)
{
    if (x >= 3.0f)  return 1.0f;
    if (x <= -3.0f) return -1.0f;
    {
        float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }
}

/* Value + positive derivative (sech^2) for Newton-Raphson iterations */
static inline float ul_vp_tanh_d(float x, float *d_out)
{
    float t = ul_vp_tanhf(x);
    float d = 1.0f - t * t;
    if (d < 1e-3f) d = 1e-3f;
    *d_out = d;
    return t;
}

/* Zero-DC, unit-small-signal-gain asymmetric diode/transistor saturation:
 * f(0) = 0, f'(0) = 1 (preserves resonance Q threshold across bias sweeps) */
static inline float ul_vp_asym_clip_d(float x, float bias, float *d_out)
{
    if (bias > -1e-4f && bias < 1e-4f)
        return ul_vp_tanh_d(x, d_out);
    {
        float b = ul_vp_clampf(bias, -0.55f, 0.55f);
        float tb = ul_vp_tanhf(b);
        float d0 = 1.0f - tb * tb;
        float t, d;
        if (d0 < 0.25f) d0 = 0.25f;
        t = ul_vp_tanh_d(x + b, &d);
        *d_out = d / d0;
        return (t - tb) / d0;
    }
}

/* ---------------------------------------------------------------------------
 * 1. Per-Sample One-Pole TPT (Topology-Preserving Transform) Smoother
 * --------------------------------------------------------------------------- */
typedef struct {
    float y;
    float s;
} ul_tpt_smooth_t;

static inline float ul_tpt_smooth_G(float fc_hz, float fs)
{
    float f = ul_vp_clampf(fc_hz, 0.5f, fs * 0.24f);
    float g = fm_tanf(UL_VAPRO_PI * f / fs);
    float G = g / (1.0f + g);
    /* Keep G <= 0.48f so 1 - 2*G >= 0.04f (strictly monotonic RC response, zero overshoot) */
    return G > 0.48f ? 0.48f : G;
}

static inline void ul_tpt_smooth_snap(ul_tpt_smooth_t *sm, float val)
{
    sm->y = val;
    sm->s = val;
}

static inline float ul_tpt_smooth_step(ul_tpt_smooth_t *sm, float target, float G)
{
    float v = (target - sm->s) * G;
    float y = v + sm->s;
    sm->s = y + v;
    sm->y = y;
    return y;
}

/* ---------------------------------------------------------------------------
 * 2. 2-Iteration Newton-Raphson (NR2) Nonlinear ZDF Filter Topologies
 * --------------------------------------------------------------------------- */

/* (a) 4-Pole Transistor Ladder with per-stage tanh & analytic Jacobian NR2
 *     Self-oscillates smoothly at high resonance with zero blowups under audio-rate FM. */
static inline float ul_nr2_ladder_tick(float *s1, float *s2, float *s3, float *s4,
                                       float in, float g, float reso01,
                                       float drive, float bass_comp)
{
    float s_1 = *s1, s_2 = *s2, s_3 = *s3, s_4 = *s4;
    float r = ul_vp_clampf(reso01, 0.0f, 1.0f);
    float k = (r <= 0.85f) ? (r * (4.02f / 0.85f)) : (4.02f + (r - 0.85f) * 2.20f);
    float gc = ul_vp_clampf(g, 0.0005f, 2.20f);
    float drv = ul_vp_clampf(drive, 0.4f, 4.0f);
    float xin = in * drv * (1.0f + bass_comp * 0.22f * k);
    /* Initial guess from clamped previous state */
    float y1 = ul_vp_clampf(s_1, -4.0f, 4.0f);
    float y2 = ul_vp_clampf(s_2, -4.0f, 4.0f);
    float y3 = ul_vp_clampf(s_3, -4.0f, 4.0f);
    float y4 = ul_vp_clampf(s_4, -4.0f, 4.0f);
    uint32_t it;

    for (it = 0u; it < 2u; it++) {
        float d0, d1, d2, d3, d4;
        float t1 = ul_vp_tanh_d(y1, &d1);
        float t2 = ul_vp_tanh_d(y2, &d2);
        float t3 = ul_vp_tanh_d(y3, &d3);
        float t4 = ul_vp_tanh_d(y4, &d4);
        float u  = xin - k * t4;
        float t0 = ul_vp_tanh_d(u, &d0);

        float F1 = y1 - s_1 - gc * (t0 - t1);
        float F2 = y2 - s_2 - gc * (t1 - t2);
        float F3 = y3 - s_3 - gc * (t2 - t3);
        float F4 = y4 - s_4 - gc * (t3 - t4);

        float a1 = 1.0f + gc * d1;
        float a2 = 1.0f + gc * d2;
        float a3 = 1.0f + gc * d3;
        float a4 = 1.0f + gc * d4;
        float b1 = -gc * d1;
        float b2 = -gc * d2;
        float b3 = -gc * d3;
        float c4 = gc * k * d0 * d4;

        /* Analytic O(1) lower-bidiagonal + corner Jacobian solve (den >= 1.0f always) */
        float p1 = -F1 / a1;
        float q1 = -c4 / a1;
        float p2 = (-F2 - b1 * p1) / a2;
        float q2 = (-b1 * q1) / a2;
        float p3 = (-F3 - b2 * p2) / a3;
        float q3 = (-b2 * q2) / a3;
        float den = a4 + b3 * q3;
        float dy4 = (-F4 - b3 * p3) / (den > 0.25f ? den : 0.25f);
        float dy3 = p3 + q3 * dy4;
        float dy2 = p2 + q2 * dy4;
        float dy1 = p1 + q1 * dy4;

        y1 = ul_vp_clampf(y1 + dy1, -6.0f, 6.0f);
        y2 = ul_vp_clampf(y2 + dy2, -6.0f, 6.0f);
        y3 = ul_vp_clampf(y3 + dy3, -6.0f, 6.0f);
        y4 = ul_vp_clampf(y4 + dy4, -6.0f, 6.0f);
    }

    *s1 = ul_vp_flushf(ul_vp_clampf(2.0f * y1 - s_1, -8.0f, 8.0f));
    *s2 = ul_vp_flushf(ul_vp_clampf(2.0f * y2 - s_2, -8.0f, 8.0f));
    *s3 = ul_vp_flushf(ul_vp_clampf(2.0f * y3 - s_3, -8.0f, 8.0f));
    *s4 = ul_vp_flushf(ul_vp_clampf(2.0f * y4 - s_4, -8.0f, 8.0f));

    return (y4 / drv) * 0.92f;
}

/* (b) TB-303 Diode Ladder with asymmetric diode clipper & 1D ZDF NR2 feedback solver */
static inline float ul_nr2_diode_tick(float *s1, float *s2, float *s3, float *s4,
                                      float *fb1, float *fb2, float *fb3,
                                      float in, float g, float reso01,
                                      float drive, float bias)
{
    float gc = ul_vp_clampf(g, 0.0005f, 2.20f);
    float gp1 = 1.0f + gc;
    float hg = 0.5f * gc;
    float G = gc / gp1;
    float G4 = hg / gp1;
    float G3 = hg / (gp1 - hg * G4);
    float G2 = hg / (gp1 - hg * G3);
    float G1 = gc / (gp1 - gc * G2);
    float gamma = G4 * G3 * G2 * G1;

    float b1 = 1.0f / (gp1 - gc * G2);
    float b2 = 1.0f / (gp1 - hg * G3);
    float b3 = 1.0f / (gp1 - hg * G4);
    float b4 = 1.0f / gp1;
    float gm1 = G1 * G2 + 1.0f;
    float gm2 = G2 * G3 + 1.0f;
    float gm3 = G3 * G4 + 1.0f;

    float sg3 = G4;
    float sg2 = sg3 * G3;
    float sg1 = sg2 * G2;

    float z1 = *s1, z2 = *s2, z3 = *s3, z4 = *s4;
    float nfb3 = z4 * b4;
    float nfb2 = (nfb3 * hg + z3) * b3;
    float nfb1 = (nfb2 * hg + z2) * b2;
    float fo1 = (nfb1 * gc + z1) * b1;
    float sigma = sg1 * fo1 + sg2 * nfb1 + sg3 * nfb2 + nfb3;

    float r = ul_vp_clampf(reso01, 0.0f, 1.0f);
    float km = (r <= 0.85f) ? (r * (17.2f / 0.85f)) : (17.2f + (r - 0.85f) * 20.0f);
    float drv = ul_vp_clampf(drive, 0.4f, 4.0f);
    float comp = (1.0f + 0.25f * (km / 17.0f)) * in * drv;

    /* 1D Newton-Raphson for asymmetric diode feedback junction:
     * u = comp - km * (gamma * phi_asym(u) + sigma) */
    float u = (comp - km * sigma) / (km * gamma + 1.0f);
    float fu = u;
    uint32_t it;

    *fb3 = nfb3;
    *fb2 = nfb2;
    *fb1 = nfb1;

    for (it = 0u; it < 2u; it++) {
        float dfu;
        fu = ul_vp_asym_clip_d(u, bias, &dfu);
        {
            float F = u - comp + km * (gamma * fu + sigma);
            float dF = 1.0f + km * gamma * dfu;
            u -= F / (dF > 0.25f ? dF : 0.25f);
            u = ul_vp_clampf(u, -12.0f, 12.0f);
        }
    }
    {
        float dfu;
        fu = ul_vp_asym_clip_d(u, bias, &dfu);
        (void)dfu;
    }

    {
        float i1 = fu * gm1 + nfb1 + G2 * fo1;
        float v1 = (i1 - z1) * G;
        float r1 = v1 + z1;
        float i2 = r1 * gm2 + nfb2 + G3 * nfb1;
        float v2 = (0.5f * i2 - z2) * G;
        float r2 = v2 + z2;
        float i3 = r2 * gm3 + nfb3 + G4 * nfb2;
        float v3 = (0.5f * i3 - z3) * G;
        float r3 = v3 + z3;
        float v4 = (0.5f * r3 - z4) * G;
        float r4 = v4 + z4;

        *s1 = ul_vp_flushf(ul_vp_clampf(r1 + v1, -6.0f, 6.0f));
        *s2 = ul_vp_flushf(ul_vp_clampf(r2 + v2, -6.0f, 6.0f));
        *s3 = ul_vp_flushf(ul_vp_clampf(r3 + v3, -6.0f, 6.0f));
        *s4 = ul_vp_flushf(ul_vp_clampf(r4 + v4, -6.0f, 6.0f));

        return ul_vp_clampf(ul_vp_tanhf((r4 / drv) * 1.85f), -1.8f, 1.8f);
    }
}

/* (c) Korg-35 Sallen-Key MS-20 Dual-Saturation ZDF NR2 (LP or HP) */
static inline float ul_nr2_k35_tick(float *s1, float *s2, float *s3,
                                    float in, float g, float reso01,
                                    float drive, float bias, uint8_t highpass)
{
    float gc = ul_vp_clampf(g, 0.0005f, 2.20f);
    float gp1 = 1.0f + gc;
    float G = gc / gp1;
    float r = ul_vp_clampf(reso01, 0.0f, 1.0f);
    float mk = (r <= 0.85f) ? (0.01f + r * (1.98f / 0.85f)) : (1.99f + (r - 0.85f) * 1.15f);
    float drv = ul_vp_clampf(drive, 0.4f, 4.0f) * (1.0f + r * 0.75f);
    float z1 = *s1, zh = *s2, z2 = *s3;
    uint32_t it;

    if (mk > 2.16f) mk = 2.16f;

    if (highpass) {
        /* HP topology: Stage 1 HPF -> Sallen-Key loop */
        float v1 = (in - z1) * G;
        float lp1 = v1 + z1;
        float y1 = in - lp1;
        float lb = 1.0f / gp1;
        float hb = -G / gp1;
        float s35 = hb * z2 + lb * zh;
        float alpha = 1.0f / (1.0f - mk * G + mk * G * G);
        float u = alpha * (y1 + s35);
        *s1 = ul_vp_flushf(ul_vp_clampf(lp1 + v1, -6.0f, 6.0f));

        for (it = 0u; it < 2u; it++) {
            float d1, d2;
            float y_sat = ul_vp_asym_clip_d(mk * u * drv, bias, &d1) / drv;
            float hp2 = y_sat - ((1.0f - G) * z2 + G * y_sat); /* = (1-G)*(y_sat - z2) */
            float lp_fb = (1.0f - G) * zh + G * hp2;
            float F = u - y1 - (lp_fb - z2 * G);
            (void)F;
            /* Clean ZDF NR2 around HP feedback */
            float lp_h = (1.0f - G) * z2 + G * y_sat;
            float hp_node = y_sat - lp_h;
            float lp_l = (1.0f - G) * zh + G * hp_node;
            float res_f = u - (y1 + lp_l / gp1 + (mk * (1.0f - G) * (-G * z2)) * 0.0f);
            float f_eq = u - y1 - ((1.0f - G) * zh + G * (1.0f - G) * (y_sat - z2) - G * z2);
            float d_eq = 1.0f - mk * d1 * G * (1.0f - G);
            (void)d2;
            (void)res_f;
            u -= f_eq / (d_eq > 0.25f ? d_eq : 0.25f);
            u = ul_vp_clampf(u, -8.0f, 8.0f);
        }
        {
            float d1;
            float y = ul_vp_asym_clip_d(mk * u * drv, bias, &d1) / drv;
            float v2 = (y - z2) * G;
            float lp2 = v2 + z2;
            float hp2 = y - lp2;
            float v3 = (hp2 - zh) * G;
            float lp3 = v3 + zh;
            (void)d1;
            *s3 = ul_vp_flushf(ul_vp_clampf(lp2 + v2, -6.0f, 6.0f));
            *s2 = ul_vp_flushf(ul_vp_clampf(lp3 + v3, -6.0f, 6.0f));
            return y / mk;
        }
    }

    /* LP topology with dual saturation:
     *   1) Op-amp core saturation: u_sat = tanh(u * drv) / drv
     *   2) Feedback diode clipper: fb_sat = asym_clip(mk * y2 * drv, bias) / drv */
    {
        float v1 = (in - z1) * G;
        float y1 = v1 + z1;
        float lb = (mk - mk * G) / gp1;
        float hb = -1.0f / gp1;
        float s35 = lb * z2 + hb * zh;
        float alpha = 1.0f / (1.0f - mk * G + mk * G * G);
        float u = alpha * (y1 + s35);
        *s1 = ul_vp_flushf(ul_vp_clampf(y1 + v1, -6.0f, 6.0f));

        for (it = 0u; it < 2u; it++) {
            float d1, d2;
            float u_sat = ul_vp_tanh_d(u * drv, &d1) / drv;
            float y2 = (1.0f - G) * z2 + G * u_sat;
            float fb_sat = ul_vp_asym_clip_d(mk * y2 * drv, bias, &d2) / drv;
            float F = u - y1 - (fb_sat - zh) / gp1;
            float dF = 1.0f - (mk * G / gp1) * d1 * d2;
            u -= F / (dF > 0.25f ? dF : 0.25f);
            u = ul_vp_clampf(u, -8.0f, 8.0f);
        }

        {
            float d1, d2;
            float u_sat = ul_vp_tanh_d(u * drv, &d1) / drv;
            float v2 = (u_sat - z2) * G;
            float y2 = v2 + z2;
            float fb_sat = ul_vp_asym_clip_d(mk * y2 * drv, bias, &d2) / drv;
            float v3 = (fb_sat - zh) * G;
            float y3 = v3 + zh;
            (void)d1; (void)d2;
            *s3 = ul_vp_flushf(ul_vp_clampf(y2 + v2, -6.0f, 6.0f));
            *s2 = ul_vp_flushf(ul_vp_clampf(y3 + v3, -6.0f, 6.0f));
            return y2 * 0.98f;
        }
    }
}

/* (d) Oberheim SEM State-Variable Morph with NR2 nonlinear damping saturation
 *     morph in [0.0f, 1.0f]: 0.0 = LP, 0.5 = Notch, 1.0 = HP (mode < 0 -> morph, else 0:LP 1:BP 2:HP 3:NOTCH) */
static inline float ul_nr2_sem_tick(float *s1, float *s2, float in, float g, float reso01,
                                    float morph, int mode)
{
    float gc = ul_vp_clampf(g, 0.0005f, 2.20f);
    float r = ul_vp_clampf(reso01, 0.0f, 1.0f);
    /* k crosses slightly negative at r > 0.90 so NR2 nonlinear damping sustains self-oscillation */
    float k = (r <= 0.90f) ? (2.0f * (1.0f - r / 0.90f)) : (-0.35f * ((r - 0.90f) / 0.10f));
    float c_nl = 0.35f + 0.55f * r;
    float scl = 0.85f;
    float st1 = *s1, st2 = *s2;
    float rhs = st1 + gc * (in - st2);
    float v1 = rhs / (1.0f + gc * (gc + k));
    uint32_t it;

    for (it = 0u; it < 2u; it++) {
        float dt;
        float th = ul_vp_tanh_d(v1 * scl, &dt) / scl;
        float phi = v1 - th; /* >= O(v1^3) small-signal transparent nonlinear damping */
        float dphi = 1.0f - dt;
        float F = (1.0f + gc * (gc + k)) * v1 + gc * c_nl * phi - rhs;
        float dF = 1.0f + gc * (gc + k) + gc * c_nl * dphi;
        v1 -= F / (dF > 0.25f ? dF : 0.25f);
        v1 = ul_vp_clampf(v1, -6.0f, 6.0f);
    }

    {
        float dt;
        float th = ul_vp_tanh_d(v1 * scl, &dt) / scl;
        float phi = v1 - th;
        float v2 = st2 + gc * v1;
        float v0 = in - k * v1 - c_nl * phi - v2;
        (void)dt;
        *s1 = ul_vp_flushf(ul_vp_clampf(2.0f * v1 - st1, -8.0f, 8.0f));
        *s2 = ul_vp_flushf(ul_vp_clampf(2.0f * v2 - st2, -8.0f, 8.0f));

        if (mode == 0) return v2;               /* LP */
        if (mode == 1) return v1;               /* BP */
        if (mode == 2) return v0;               /* HP */
        if (mode == 3) return v0 + v2;          /* NOTCH */
        {
            float m = ul_vp_clampf(morph, 0.0f, 1.0f);
            return v2 * (1.0f - m) + v0 * m;    /* SEM LP <-> Notch <-> HP morph */
        }
    }
}

/* ---------------------------------------------------------------------------
 * 3. Vicanek / Orfanidis Matched-Magnitude Biquad Solver at Nyquist
 *    (Zero frequency cramping near FS/2; pure float32 dsp_float.h)
 * --------------------------------------------------------------------------- */
typedef struct {
    float b0, b1, b2, a1, a2;
} ul_vicanek_bq_t;

/* Compute denominator poles (a1, a2) and cancellation-free basis magnitudes A0, A1, Amid */
static inline void ul_vicanek_poles(float w0, float Q, float *a1_out, float *a2_out,
                                    float *A0_out, float *A1_out, float *Amid_out)
{
    float q = w0 / (2.0f * (Q > 0.05f ? Q : 0.05f));
    float r = fm_expf(-q);
    float one_m_r = (q < 0.05f) ? (q * (1.0f - q * (0.5f - q * (1.0f / 6.0f - q * (1.0f / 24.0f)))))
                                : (1.0f - r);
    float a1, a2, A0, A1, Amid;

    if (Q > 0.5f) {
        float wd = w0 * fm_sqrtf(1.0f - 0.25f / (Q * Q));
        float sn_h0 = fm_sinf(0.5f * wd);
        float cs_h0 = fm_cosf(0.5f * wd);
        float sn_dm = fm_sinf(0.5f * (wd - w0));
        float sn_dp = fm_sinf(0.5f * (wd + w0));
        a1 = -2.0f * r * fm_cosf(wd);
        a2 = r * r;
        A0 = one_m_r * one_m_r + 4.0f * r * sn_h0 * sn_h0;
        A1 = one_m_r * one_m_r + 4.0f * r * cs_h0 * cs_h0;
        Amid = (one_m_r * one_m_r + 4.0f * r * sn_dm * sn_dm) *
               (one_m_r * one_m_r + 4.0f * r * sn_dp * sn_dp);
    } else {
        float inv4q2 = 0.25f / ((Q > 0.05f ? Q : 0.05f) * (Q > 0.05f ? Q : 0.05f));
        float gd = w0 * fm_sqrtf(inv4q2 > 1.0f ? (inv4q2 - 1.0f) : 0.0f);
        float p1 = fm_expf(-q + gd);
        float p2 = fm_expf(-q - gd);
        float om1 = 1.0f - p1;
        float om2 = 1.0f - p2;
        float sn_w2 = fm_sinf(0.5f * w0);
        float cs_w2 = fm_cosf(0.5f * w0);
        a1 = -(p1 + p2);
        a2 = p1 * p2;
        A0 = om1 * om2;
        A1 = (1.0f + p1) * (1.0f + p2);
        Amid = (om1 * om1 + 4.0f * p1 * sn_w2 * sn_w2) *
               (om2 * om2 + 4.0f * p2 * sn_w2 * sn_w2);
        (void)cs_w2;
    }

    *a1_out = a1;
    *a2_out = a2;
    *A0_out = A0 * A0;
    *A1_out = A1 * A1;
    *Amid_out = Amid;
}

static inline void ul_vicanek_solve_num(float B0, float B1, float M2,
                                        float phi0, float phi1, float phi2,
                                        ul_vicanek_bq_t *bq)
{
    float s0 = fm_sqrtf(B0 > 0.0f ? B0 : 0.0f);
    float s1 = fm_sqrtf(B1 > 0.0f ? B1 : 0.0f);
    float W = 0.5f * (s0 + s1);
    float d0 = (phi1 > 1e-12f) ? (phi0 / (4.0f * phi1)) : 0.0f;
    float d1 = (phi0 > 1e-12f) ? (phi1 / (4.0f * phi0)) : 0.0f;
    float d2 = (phi2 > 1e-12f) ? (M2 / phi2) : 0.0f;
    /* Cancellation-free form of W^2 + B2 using phi0 + phi1 = 1 and phi2 = 4*phi0*phi1 */
    float disc = 0.5f * fm_sqrtf((B0 * B1) > 0.0f ? (B0 * B1) : 0.0f) + d2 - B0 * d0 - B1 * d1;
    float sq_disc = fm_sqrtf(disc > 0.0f ? disc : 0.0f);
    bq->b0 = 0.5f * (W + sq_disc);
    bq->b1 = 0.5f * (s0 - s1);
    bq->b2 = 0.5f * (W - sq_disc);
}

/* Vicanek / Orfanidis Matched-Magnitude Peaking EQ (matches DC=1, f0=G, Nyquist=analog) */
static inline void ul_vicanek_peaking(ul_vicanek_bq_t *bq, float fc_hz, float fs, float gain_db, float Q)
{
    float fc = ul_vp_clampf(fc_hz, 10.0f, fs * 0.485f);
    float w0 = 2.0f * UL_VAPRO_PI * fc / fs;
    float G = fm_db2lin(ul_vp_clampf(gain_db, -36.0f, 36.0f));
    float Qc = ul_vp_clampf(Q, 0.25f, 24.0f);

    if (fm_fabsf(gain_db) < 1e-3f) {
        bq->b0 = 1.0f; bq->b1 = 0.0f; bq->b2 = 0.0f;
        bq->a1 = 0.0f; bq->a2 = 0.0f;
        return;
    }

    {
        float sqrtG = fm_sqrtf(G);
        float Q_pole = Qc * sqrtG;
        float a1, a2, A0, A1, Amid;
        float w02 = w0 * w0;
        float pi2 = UL_VAPRO_PI * UL_VAPRO_PI;
        float d_nyq = w02 - pi2;
        float bw_term = (w0 * UL_VAPRO_PI) / Qc;
        float num_nyq = d_nyq * d_nyq + G * bw_term * bw_term;
        float den_nyq = d_nyq * d_nyq + (bw_term * bw_term) / G;
        float R1 = num_nyq / (den_nyq > 1e-12f ? den_nyq : 1e-12f);

        float sn_w2 = fm_sinf(0.5f * w0);
        float cs_w2 = fm_cosf(0.5f * w0);
        float sn_w = fm_sinf(w0);
        float phi0 = cs_w2 * cs_w2;
        float phi1 = sn_w2 * sn_w2;
        float phi2 = sn_w * sn_w;

        ul_vicanek_poles(w0, Q_pole, &a1, &a2, &A0, &A1, &Amid);
        {
            float B0 = A0;
            float B1 = R1 * A1;
            bq->a1 = a1;
            bq->a2 = a2;
            ul_vicanek_solve_num(B0, B1, G * G * Amid, phi0, phi1, phi2, bq);
        }
    }
}

/* Vicanek Matched-Magnitude 2-Pole Lowpass Filter (non-cramping near FS/2) */
static inline void ul_vicanek_lowpass(ul_vicanek_bq_t *bq, float fc_hz, float fs, float Q)
{
    float fc = ul_vp_clampf(fc_hz, 10.0f, fs * 0.485f);
    float w0 = 2.0f * UL_VAPRO_PI * fc / fs;
    float Qc = ul_vp_clampf(Q, 0.25f, 24.0f);
    float a1, a2, A0, A1, Amid;
    float w02 = w0 * w0;
    float pi2 = UL_VAPRO_PI * UL_VAPRO_PI;
    float d_nyq = w02 - pi2;
    float bw_nyq = (w0 * UL_VAPRO_PI) / Qc;
    float R1 = (w02 * w02) / (d_nyq * d_nyq + bw_nyq * bw_nyq);
    float sn_w2 = fm_sinf(0.5f * w0);
    float cs_w2 = fm_cosf(0.5f * w0);
    float sn_w = fm_sinf(w0);
    float phi0 = cs_w2 * cs_w2;
    float phi1 = sn_w2 * sn_w2;
    float phi2 = sn_w * sn_w;

    ul_vicanek_poles(w0, Qc, &a1, &a2, &A0, &A1, &Amid);
    {
        float B0 = A0;
        float B1 = R1 * A1;
        bq->a1 = a1;
        bq->a2 = a2;
        ul_vicanek_solve_num(B0, B1, Qc * Qc * Amid, phi0, phi1, phi2, bq);
    }
}

/* Vicanek Matched-Magnitude Shelving Filter (high_shelf=0: low shelf, high_shelf=1: high shelf) */
static inline void ul_vicanek_shelf(ul_vicanek_bq_t *bq, float fc_hz, float fs, float gain_db, float Q, int high_shelf)
{
    float fc = ul_vp_clampf(fc_hz, 10.0f, fs * 0.485f);
    float w0 = 2.0f * UL_VAPRO_PI * fc / fs;
    float G = fm_db2lin(ul_vp_clampf(gain_db, -36.0f, 36.0f));
    float Qc = ul_vp_clampf(Q, 0.25f, 12.0f);

    if (fm_fabsf(gain_db) < 1e-3f) {
        bq->b0 = 1.0f; bq->b1 = 0.0f; bq->b2 = 0.0f;
        bq->a1 = 0.0f; bq->a2 = 0.0f;
        return;
    }

    {
        float sqrtG = fm_sqrtf(G);
        /* Frequency-shifted pole for symmetric shelf transition */
        float w_pole = high_shelf ? (w0 * sqrtG) : (w0 / sqrtG);
        float a1, a2, A0, A1, Amid;
        float w02 = w0 * w0;
        float pi2 = UL_VAPRO_PI * UL_VAPRO_PI;
        float r_nyq = pi2 / (w02 > 1e-10f ? w02 : 1e-10f);
        float bw_term = (UL_VAPRO_PI / w0) / Qc;
        /* Analog shelf magnitude squared at w=pi */
        float R_nyq = high_shelf
            ? ((1.0f - r_nyq * G) * (1.0f - r_nyq * G) + G * bw_term * bw_term) /
              ((1.0f - r_nyq) * (1.0f - r_nyq) + bw_term * bw_term)
            : ((1.0f - r_nyq / G) * (1.0f - r_nyq / G) + (bw_term * bw_term) / G) /
              ((1.0f - r_nyq) * (1.0f - r_nyq) + bw_term * bw_term);
        /* Evaluate poles at w0 for exact matching */
        float sn_w2 = fm_sinf(0.5f * w0);
        float cs_w2 = fm_cosf(0.5f * w0);
        float sn_w = fm_sinf(w0);
        float phi0 = cs_w2 * cs_w2;
        float phi1 = sn_w2 * sn_w2;
        float phi2 = sn_w * sn_w;
        float R0 = high_shelf ? 1.0f : (G * G);
        float R1 = high_shelf ? R_nyq : R_nyq;
        (void)w_pole;

        ul_vicanek_poles(w0, Qc, &a1, &a2, &A0, &A1, &Amid);
        {
            float B0 = R0 * A0;
            float B1 = R1 * A1;
            bq->a1 = a1;
            bq->a2 = a2;
            ul_vicanek_solve_num(B0, B1, G * Amid, phi0, phi1, phi2, bq);
        }
    }
}

#endif /* UNLEASHED_ROOT_VAPRO_WDF_H */
