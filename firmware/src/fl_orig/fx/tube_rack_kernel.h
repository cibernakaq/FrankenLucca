/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance TUBE RACK (ADAA1/ADAA2 vacuum tube processor + 4 macro templates).
 * Academic references (docs/ENGINE_ACADEMIC_REFERENCES.md):
 *   - Parker, Zavalishin & Le Bivic (2016), DAFx-16 (ADAA1)
 *   - Bilbao, Esqueda, Parker & Valimaki (2017), IEEE SPL 24(10) (ADAA2)
 *   - Koren (1996), AES (vacuum tube transfer characteristics)
 * Zero dependency on core.h, dsp_float.h, or any Felucca global. */
#ifndef FL_ORIG_FX_TUBE_RACK_H
#define FL_ORIG_FX_TUBE_RACK_H

#include <math.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    FL_TUBE_OFF        = 0u,
    FL_TUBE_12AX7_WARM = 1u,
    FL_TUBE_EL34_PENT  = 2u,
    FL_TUBE_6L6_GRID   = 3u,
    FL_TUBE_STARVED    = 4u,
    FL_TUBE_CASCODE    = 5u,
    FL_TUBE_N
};

enum {
    FL_HR_MACRO_ABYSS    = 0u,
    FL_HR_MACRO_WARP     = 1u,
    FL_HR_MACRO_FRACTURE = 2u,
    FL_HR_MACRO_SPYRAL   = 3u,
    FL_HR_MACRO_N
};

typedef struct {
    uint8_t model;
    uint8_t adaa2;
    uint8_t drive;
    uint8_t bias;
    uint8_t sag;
    uint8_t mix;
    double  x1[2], x2[2];
    double  F1_1[2], F2_1[2], F2_2[2];
    float   v_sag[2];
} fl_tube_rack_t;

static inline double fl_tube_shape_f(double x, double bias, uint8_t model)
{
    double u = x + bias;
    double t = tanh(u);
    double tb = tanh(bias);
    switch (model) {
    case FL_TUBE_12AX7_WARM:
        return t - tb;
    case FL_TUBE_EL34_PENT:
        return tanh(1.45 * u) - tanh(1.45 * bias);
    case FL_TUBE_6L6_GRID: {
        double c = u > 1.0 ? 1.0 : (u < -0.75 ? -0.75 : u);
        return tanh(1.35 * c) - tanh(1.35 * (bias > 1.0 ? 1.0 : (bias < -0.75 ? -0.75 : bias)));
    }
    case FL_TUBE_STARVED:
        return tanh(0.9 * (u + 0.25 * u * u)) - tanh(0.9 * (bias + 0.25 * bias * bias));
    case FL_TUBE_CASCODE:
        return tanh(1.6 * tanh(u)) - tanh(1.6 * tanh(bias));
    default:
        return x;
    }
}

static inline double fl_tube_lncosh(double u)
{
    double au = u < 0.0 ? -u : u;
    return au + log1p(exp(-2.0 * au)) - 0.6931471805599453;
}

static inline double fl_tube_F1(double x, double bias, double gain)
{
    return (fl_tube_lncosh(gain * (x + bias)) / gain) - x * tanh(gain * bias);
}

static inline double fl_tube_F2(double x, double bias, double gain)
{
    double u = gain * (x + bias);
    double au = u < 0.0 ? -u : u;
    double base = 0.5 * u * au / (gain * gain);
    double corr = (au < 6.0)
        ? (0.4112335 * tanh(0.5 * u) / (gain * gain))
        : (0.4112335 * (u >= 0.0 ? 1.0 : -1.0) / (gain * gain));
    return base - corr - 0.5 * x * x * tanh(gain * bias);
}

static inline double fl_tube_model_gain(uint8_t model)
{
    switch (model) {
    case FL_TUBE_EL34_PENT: return 1.45;
    case FL_TUBE_6L6_GRID:  return 1.35;
    case FL_TUBE_STARVED:   return 0.90;
    case FL_TUBE_CASCODE:   return 1.80;
    default:                return 1.00;
    }
}

static inline void fl_tube_rack_reset(fl_tube_rack_t *tr)
{
    tr->model = FL_TUBE_OFF;
    tr->adaa2 = 0u;
    tr->drive = 48u;
    tr->bias = 64u;
    tr->sag = 32u;
    tr->mix = 127u;
    tr->x1[0] = tr->x1[1] = 0.0;
    tr->x2[0] = tr->x2[1] = 0.0;
    tr->F1_1[0] = tr->F1_1[1] = 0.0;
    tr->F2_1[0] = tr->F2_1[1] = 0.0;
    tr->F2_2[0] = tr->F2_2[1] = 0.0;
    tr->v_sag[0] = tr->v_sag[1] = 0.0f;
}

static inline void fl_tube_apply_macro(fl_tube_rack_t *tr, uint32_t macro, uint8_t amt)
{
    uint8_t a = amt > 127u ? 127u : amt;
    if (a == 0u) { tr->model = FL_TUBE_OFF; return; }
    tr->mix = 127u;
    switch (macro % FL_HR_MACRO_N) {
    case FL_HR_MACRO_ABYSS:
        tr->model = FL_TUBE_STARVED; tr->adaa2 = 1u;
        tr->drive = (uint8_t)(24u + (a * 80u) / 127u);
        tr->bias  = (uint8_t)(64u - (a * 28u) / 127u);
        tr->sag   = (uint8_t)(48u + (a * 70u) / 127u);
        break;
    case FL_HR_MACRO_WARP:
        tr->model = FL_TUBE_EL34_PENT; tr->adaa2 = 1u;
        tr->drive = (uint8_t)(32u + (a * 90u) / 127u);
        tr->bias  = (uint8_t)(64u + (a * 20u) / 127u);
        tr->sag   = (uint8_t)(24u + (a * 48u) / 127u);
        break;
    case FL_HR_MACRO_FRACTURE:
        tr->model = FL_TUBE_6L6_GRID; tr->adaa2 = 0u;
        tr->drive = (uint8_t)(40u + (a * 87u) / 127u);
        tr->bias  = (uint8_t)(64u + (a * 32u) / 127u);
        tr->sag   = (uint8_t)(64u + (a * 63u) / 127u);
        break;
    case FL_HR_MACRO_SPYRAL:
        tr->model = FL_TUBE_CASCODE; tr->adaa2 = 1u;
        tr->drive = (uint8_t)(36u + (a * 88u) / 127u);
        tr->bias  = (uint8_t)(64u - (a * 22u) / 127u);
        tr->sag   = (uint8_t)(32u + (a * 64u) / 127u);
        break;
    }
}

static inline void fl_tube_rack_process_f32_ch_mod(
    fl_tube_rack_t *tr, uint32_t ch, float *buf, uint32_t n, float drv_mod)
{
    uint32_t c = ch & 1u;
    if (tr->model == FL_TUBE_OFF || !buf || n == 0u) return;

    double drv01 = ((double)tr->drive / 127.0) + (double)drv_mod;
    if (drv01 < 0.0) drv01 = 0.0;
    if (drv01 > 1.0) drv01 = 1.0;
    double drv = 1.0 + drv01 * 9.0;
    double bias = (((double)tr->bias - 64.0) / 64.0) * 0.6;
    double g = fl_tube_model_gain(tr->model);
    float beta = ((float)tr->sag / 127.0f) * 1.4f;
    float wet = (float)tr->mix * (1.0f / 127.0f);
    float dry = 1.0f - wet;
    double out_norm = 1.0 / (drv > 2.5 ? 1.45 : (1.0 + 0.18 * drv));

    double x1 = tr->x1[c], x2 = tr->x2[c], F1_1 = tr->F1_1[c], F2_1 = tr->F2_1[c], F2_2 = tr->F2_2[c];
    float vs = tr->v_sag[c];

    for (uint32_t i = 0u; i < n; i++) {
        float dry_s = buf[i];
        float ax = dry_s < 0.0f ? -dry_s : dry_s;
        vs += 0.0022f * (ax - vs);
        float g_rail = 1.0f / (1.0f + beta * vs);
        double x0 = (double)(dry_s * g_rail) * drv;
        double y;
        if (tr->adaa2) {
            double F2_0 = fl_tube_F2(x0, bias, g);
            double d02 = x0 - x2;
            double d01 = x0 - x1;
            double d12 = x1 - x2;
            if (fabs(d02) > 1e-4 && fabs(d01) > 1e-4 && fabs(d12) > 1e-4) {
                double s01 = (F2_0 - F2_1) / d01;
                double s12 = (F2_1 - F2_2) / d12;
                y = (2.0 / d02) * (s01 - s12);
                if (y > 1.5 || y < -1.5) y = fl_tube_shape_f(0.5 * (x0 + x1), bias, tr->model);
            } else {
                y = fl_tube_shape_f(0.5 * (x0 + x1), bias, tr->model);
            }
            F2_2 = F2_1; F2_1 = F2_0; x2 = x1; x1 = x0;
        } else {
            double F1_0 = fl_tube_F1(x0, bias, g);
            double dx = x0 - x1;
            if (fabs(dx) > 1e-5) {
                y = (F1_0 - F1_1) / dx;
            } else {
                y = tanh(g * (0.5 * (x0 + x1) + bias)) - tanh(g * bias);
            }
            if (tr->model >= FL_TUBE_6L6_GRID) {
                double ref = fl_tube_shape_f(x0, bias, tr->model);
                y = 0.5 * y + 0.5 * ref;
            }
            F1_1 = F1_0; x1 = x0;
        }
        buf[i] = dry * dry_s + wet * (float)(y * out_norm * (double)g_rail);
    }
    tr->x1[c] = x1; tr->x2[c] = x2; tr->F1_1[c] = F1_1; tr->F2_1[c] = F2_1; tr->F2_2[c] = F2_2;
    tr->v_sag[c] = vs;
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_FX_TUBE_RACK_H */
