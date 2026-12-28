/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * Clean-Room TUBE RACK (HellRaiser-inspired extreme tube processor + 4 macro templates).
 * Academic references (docs/ENGINE_ACADEMIC_REFERENCES.md):
 *   - Parker, Zavalishin & Le Bivic (2016), DAFx-16 (ADAA1)
 *   - Bilbao, Esqueda, Parker & Valimaki (2017), IEEE SPL 24(10) (ADAA2)
 *   - Koren (1996), AES (vacuum tube transfer characteristics)
 * Pure portable C11, zero heap, zero locks, default model=0 (bit-identical bypass).
 */
#ifndef UNLEASHED_UL_TUBE_RACK_H
#define UNLEASHED_UL_TUBE_RACK_H

#include <math.h>
#include <stdint.h>

enum {
    UL_TUBE_OFF = 0u,
    UL_TUBE_12AX7_WARM = 1u,
    UL_TUBE_EL34_PENT  = 2u,
    UL_TUBE_6L6_GRID   = 3u,
    UL_TUBE_STARVED    = 4u,
    UL_TUBE_CASCODE    = 5u,
    UL_TUBE_N
};

enum {
    UL_HR_MACRO_ABYSS    = 0u, /* Sub-dark starved warmth */
    UL_HR_MACRO_WARP     = 1u, /* High-drive pentode twist */
    UL_HR_MACRO_FRACTURE = 2u, /* Grid clip + heavy sag */
    UL_HR_MACRO_SPYRAL   = 3u, /* Dual cascode asymmetric edge */
    UL_HR_MACRO_N
};

typedef struct {
    uint8_t model;    /* UL_TUBE_* (0 = bypass) */
    uint8_t adaa2;    /* 0 = ADAA1, 1 = ADAA2 */
    uint8_t drive;    /* 0..127 -> 1.0x..10.0x */
    uint8_t bias;     /* 0..127 -> -0.6..+0.6 (64 = 0.0 symmetric) */
    uint8_t sag;      /* 0..127 -> PSU rail sag strength */
    uint8_t mix;      /* 0..127 dry/wet */
    /* Runtime state (independent Mid/Left + Side/Right channels — zero stereo crosstalk) */
    double  x1[2], x2[2];
    double  F1_1[2], F2_1[2], F2_2[2];
    float   v_sag[2];
} ul_tube_rack_t;

static ul_tube_rack_t ul_tube_rack[8];

static inline double ul_tube_shape_f(double x, double bias, uint8_t model)
{
    double u = x + bias;
    double t = tanh(u);
    double tb = tanh(bias);
    switch (model) {
    case UL_TUBE_12AX7_WARM:
        return t - tb;
    case UL_TUBE_EL34_PENT:
        return tanh(1.45 * u) - tanh(1.45 * bias);
    case UL_TUBE_6L6_GRID: {
        double c = u > 1.0 ? 1.0 : (u < -0.75 ? -0.75 : u);
        return tanh(1.35 * c) - tanh(1.35 * (bias > 1.0 ? 1.0 : (bias < -0.75 ? -0.75 : bias)));
    }
    case UL_TUBE_STARVED:
        return tanh(0.9 * (u + 0.25 * u * u)) - tanh(0.9 * (bias + 0.25 * bias * bias));
    case UL_TUBE_CASCODE:
        return tanh(1.6 * tanh(u)) - tanh(1.6 * tanh(bias));
    default:
        return x;
    }
}

/* Exact first antiderivative F1(x) = ln(cosh(g*(x+b)))/g - x*tanh(g*b) (numerically stable form). */
static inline double ul_tube_lncosh(double u)
{
    double au = u < 0.0 ? -u : u;
    return au + log1p(exp(-2.0 * au)) - 0.6931471805599453;
}

static inline double ul_tube_F1(double x, double bias, double gain)
{
    return (ul_tube_lncosh(gain * (x + bias)) / gain) - x * tanh(gain * bias);
}

/* Numerical-quadrature-free approximation of second antiderivative F2 for ADAA2 smoothness */
static inline double ul_tube_F2(double x, double bias, double gain)
{
    double u = gain * (x + bias);
    double au = u < 0.0 ? -u : u;
    /* Integral of |u| is 0.5*u*|u|; smooth residual via polylog-free bounded correction */
    double base = 0.5 * u * au / (gain * gain);
    double corr = (au < 6.0) ? (0.4112335 * tanh(0.5 * u) / (gain * gain)) : (0.4112335 * (u >= 0.0 ? 1.0 : -1.0) / (gain * gain));
    return base - corr - 0.5 * x * x * tanh(gain * bias);
}

static inline double ul_tube_model_gain(uint8_t model)
{
    switch (model) {
    case UL_TUBE_EL34_PENT: return 1.45;
    case UL_TUBE_6L6_GRID:  return 1.35;
    case UL_TUBE_STARVED:   return 0.90;
    case UL_TUBE_CASCODE:   return 1.80;
    default:                return 1.00;
    }
}

static inline void ul_tube_rack_init(void)
{
    uint32_t i;
    for (i = 0u; i < 8u; i++) {
        ul_tube_rack[i].model = UL_TUBE_OFF;
        ul_tube_rack[i].adaa2 = 0u;
        ul_tube_rack[i].drive = 48u;
        ul_tube_rack[i].bias = 64u;
        ul_tube_rack[i].sag = 32u;
        ul_tube_rack[i].mix = 127u;
        ul_tube_rack[i].x1[0] = ul_tube_rack[i].x1[1] = 0.0;
        ul_tube_rack[i].x2[0] = ul_tube_rack[i].x2[1] = 0.0;
        ul_tube_rack[i].F1_1[0] = ul_tube_rack[i].F1_1[1] = 0.0;
        ul_tube_rack[i].F2_1[0] = ul_tube_rack[i].F2_1[1] = 0.0;
        ul_tube_rack[i].F2_2[0] = ul_tube_rack[i].F2_2[1] = 0.0;
        ul_tube_rack[i].v_sag[0] = ul_tube_rack[i].v_sag[1] = 0.0f;
    }
}

static inline void ul_tube_apply_macro(uint32_t ti, uint32_t macro, uint8_t amt)
{
    ul_tube_rack_t *tr = &ul_tube_rack[ti & 7u];
    uint8_t a = amt > 127u ? 127u : amt;
    if (a == 0u) { tr->model = UL_TUBE_OFF; return; }
    tr->mix = 127u;
    switch (macro % UL_HR_MACRO_N) {
    case UL_HR_MACRO_ABYSS:
        tr->model = UL_TUBE_STARVED; tr->adaa2 = 1u;
        tr->drive = (uint8_t)(24u + (a * 80u) / 127u);
        tr->bias  = (uint8_t)(64u - (a * 28u) / 127u);
        tr->sag   = (uint8_t)(48u + (a * 70u) / 127u);
        break;
    case UL_HR_MACRO_WARP:
        tr->model = UL_TUBE_EL34_PENT; tr->adaa2 = 1u;
        tr->drive = (uint8_t)(32u + (a * 90u) / 127u);
        tr->bias  = (uint8_t)(64u + (a * 20u) / 127u);
        tr->sag   = (uint8_t)(24u + (a * 48u) / 127u);
        break;
    case UL_HR_MACRO_FRACTURE:
        tr->model = UL_TUBE_6L6_GRID; tr->adaa2 = 0u;
        tr->drive = (uint8_t)(40u + (a * 87u) / 127u);
        tr->bias  = (uint8_t)(64u + (a * 32u) / 127u);
        tr->sag   = (uint8_t)(64u + (a * 63u) / 127u);
        break;
    case UL_HR_MACRO_SPYRAL:
        tr->model = UL_TUBE_CASCODE; tr->adaa2 = 1u;
        tr->drive = (uint8_t)(36u + (a * 88u) / 127u);
        tr->bias  = (uint8_t)(64u - (a * 22u) / 127u);
        tr->sag   = (uint8_t)(32u + (a * 64u) / 127u);
        break;
    }
}

static inline void ul_tube_rack_process_f32_ch_mod(uint32_t ti, uint32_t ch, float *buf, uint32_t n, float drv_mod)
{
    ul_tube_rack_t *tr = &ul_tube_rack[ti & 7u];
    uint32_t c = ch & 1u;
    if (tr->model == UL_TUBE_OFF || !buf || n == 0u) return;

    double drv01 = ((double)tr->drive / 127.0) + (double)drv_mod;
    if (drv01 < 0.0) drv01 = 0.0;
    if (drv01 > 1.0) drv01 = 1.0;
    double drv = 1.0 + drv01 * 9.0;
    double bias = (((double)tr->bias - 64.0) / 64.0) * 0.6;
    double g = ul_tube_model_gain(tr->model);
    float beta = ((float)tr->sag / 127.0f) * 1.4f;
    float wet = (float)tr->mix * (1.0f / 127.0f);
    float dry = 1.0f - wet;
    double out_norm = 1.0 / (drv > 2.5 ? 1.45 : (1.0 + 0.18 * drv));

    double x1 = tr->x1[c], x2 = tr->x2[c], F1_1 = tr->F1_1[c], F2_1 = tr->F2_1[c], F2_2 = tr->F2_2[c];
    float vs = tr->v_sag[c];

    for (uint32_t i = 0u; i < n; i++) {
        float dry_s = buf[i];
        float ax = dry_s < 0.0f ? -dry_s : dry_s;
        vs += 0.0022f * (ax - vs); /* ~10 ms PSU sag envelope @ 44.1 kHz */
        float g_rail = 1.0f / (1.0f + beta * vs);
        double x0 = (double)(dry_s * g_rail) * drv;
        double y;
        if (tr->adaa2) {
            double F2_0 = ul_tube_F2(x0, bias, g);
            double d02 = x0 - x2;
            double d01 = x0 - x1;
            double d12 = x1 - x2;
            if (fabs(d02) > 1e-4 && fabs(d01) > 1e-4 && fabs(d12) > 1e-4) {
                double s01 = (F2_0 - F2_1) / d01;
                double s12 = (F2_1 - F2_2) / d12;
                y = (2.0 / d02) * (s01 - s12);
                /* Clamp numerical overshoot near sharp corners */
                if (y > 1.5 || y < -1.5) y = ul_tube_shape_f(0.5 * (x0 + x1), bias, tr->model);
            } else {
                y = ul_tube_shape_f(0.5 * (x0 + x1), bias, tr->model);
            }
            F2_2 = F2_1; F2_1 = F2_0; x2 = x1; x1 = x0;
        } else {
            double F1_0 = ul_tube_F1(x0, bias, g);
            double dx = x0 - x1;
            if (fabs(dx) > 1e-5) {
                y = (F1_0 - F1_1) / dx;
            } else {
                y = tanh(g * (0.5 * (x0 + x1) + bias)) - tanh(g * bias);
            }
            if (tr->model >= UL_TUBE_6L6_GRID) {
                double ref = ul_tube_shape_f(x0, bias, tr->model);
                y = 0.5 * y + 0.5 * ref;
            }
            F1_1 = F1_0; x1 = x0;
        }
        buf[i] = dry * dry_s + wet * (float)(y * out_norm * (double)g_rail);
    }
    tr->x1[c] = x1; tr->x2[c] = x2; tr->F1_1[c] = F1_1; tr->F2_1[c] = F2_1; tr->F2_2[c] = F2_2;
    tr->v_sag[c] = vs;
}

static inline void ul_tube_rack_process_f32_mod(uint32_t ti, float *buf, uint32_t n, float drv_mod)
{
    ul_tube_rack_process_f32_ch_mod(ti, 0u, buf, n, drv_mod);
}

static inline void ul_tube_rack_process_f32(uint32_t ti, float *buf, uint32_t n)
{
    ul_tube_rack_process_f32_mod(ti, buf, n, 0.0f);
}

#endif /* UNLEASHED_UL_TUBE_RACK_H */
