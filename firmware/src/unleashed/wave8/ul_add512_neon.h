/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * P1 Hi-Density Additive Bank (256 / 512 partials, 4-wide NEON/SSE2/scalar SIMD).
 * Sidecar .pool allocation keeps sizeof(add64_mem_t) <= 34816u untouched!
 * Academic references (docs/ENGINE_ACADEMIC_REFERENCES.md):
 *   - Serra & Smith (1990), CMJ 14(4)
 *   - Freed, Rodet & Depalle (1993), ICMC
 *   - Coupled-form quadrature phasor recurrence + periodic Newton-Raphson radius renorm
 */
#ifndef UNLEASHED_UL_ADD512_NEON_H
#define UNLEASHED_UL_ADD512_NEON_H

#include "../../fl_simd.h"
#include <math.h>
#include <stdint.h>

#define UL_ADD512_VOICES   4u
#define UL_ADD512_PARTIALS 512u

typedef struct {
    float c[UL_ADD512_PARTIALS];      /* cos(phase) state */
    float s[UL_ADD512_PARTIALS];      /* sin(phase) state */
    float cw[UL_ADD512_PARTIALS];     /* cos(omega_k) */
    float sw[UL_ADD512_PARTIALS];     /* sin(omega_k) */
    float amp[UL_ADD512_PARTIALS];    /* normalized partial amplitude */
    uint32_t active_n;                /* rounded up to multiple of 4, <= 512 (strict < 0.48*fs) */
    uint32_t renorm_ctr;              /* renormalizes every 64 samples */
    uint8_t  active;
} ul_add512_voice_t;

static ul_add512_voice_t ul_add512_pool[UL_ADD512_VOICES];
static uint8_t ul_add64_density[8]; /* 0 = legacy 64p, 1 = 256p, 2 = 512p */

static inline void ul_add512_note_on(uint32_t vi, float f0_hz, float fs, uint32_t max_partials,
                                     float tilt, float stretch_b)
{
    ul_add512_voice_t *v = &ul_add512_pool[vi % UL_ADD512_VOICES];
    uint32_t n_cap = max_partials > UL_ADD512_PARTIALS ? UL_ADD512_PARTIALS : max_partials;
    float nyq = fs * 0.48f;
    float sum_sq = 0.0f;
    uint32_t k, active = 0u;
    float slope = 0.55f + (1.0f - tilt) * 1.45f;

    for (k = 0u; k < n_cap; k++) {
        float h = (float)(k + 1u);
        float fk = f0_hz * h * sqrtf(1.0f + stretch_b * h * h);
        if (fk >= nyq) {
            v->c[k] = 1.0f; v->s[k] = 0.0f;
            v->cw[k] = 1.0f; v->sw[k] = 0.0f;
            v->amp[k] = 0.0f;
            continue;
        }
        float w = 6.2831853f * fk / fs;
        v->c[k] = 1.0f;
        v->s[k] = 0.0f;
        v->cw[k] = cosf(w);
        v->sw[k] = sinf(w);
        float a = powf(h, -slope);
        if (fk > nyq * 0.85f)
            a *= (nyq - fk) / (nyq * 0.15f);
        v->amp[k] = a;
        sum_sq += a * a;
        active = k + 1u;
    }
    /* Zero pad to multiple of 4 */
    uint32_t n4 = (active + 3u) & ~3u;
    if (n4 > UL_ADD512_PARTIALS) n4 = UL_ADD512_PARTIALS;
    for (k = active; k < n4; k++) {
        v->c[k] = 1.0f; v->s[k] = 0.0f; v->cw[k] = 1.0f; v->sw[k] = 0.0f; v->amp[k] = 0.0f;
    }
    float norm = (sum_sq > 1e-6f) ? (0.45f / sqrtf(sum_sq)) : 0.0f;
    for (k = 0u; k < n4; k++) v->amp[k] *= norm;
    v->active_n = n4;
    v->renorm_ctr = 0u;
    v->active = (n4 > 0u) ? 1u : 0u;
}

static inline void ul_add512_render_block_spread(uint32_t vi, float *out_l, float *out_r, uint32_t n, float spread01)
{
    ul_add512_voice_t *v = &ul_add512_pool[vi % UL_ADD512_VOICES];
    if (!v->active || !out_l || !out_r) return;
    uint32_t n4 = v->active_n;
    float pan_l = 1.0f - spread01 * 0.45f;
    float pan_r = 1.0f + spread01 * 0.45f;
    const float arr_el[4] = { 1.0f, pan_l, 1.0f, pan_l };
    const float arr_er[4] = { 1.0f, pan_r, 1.0f, pan_r };
    const float arr_ol[4] = { pan_r, 1.0f, pan_r, 1.0f };
    const float arr_or[4] = { pan_l, 1.0f, pan_l, 1.0f };
    const fl_f32x4_t v_evn_l = fl_vloadu4(arr_el);
    const fl_f32x4_t v_evn_r = fl_vloadu4(arr_er);
    const fl_f32x4_t v_odd_l = fl_vloadu4(arr_ol);
    const fl_f32x4_t v_odd_r = fl_vloadu4(arr_or);
    for (uint32_t i = 0u; i < n; i++) {
        fl_f32x4_t acc_l = fl_vsplat4(0.0f);
        fl_f32x4_t acc_r = fl_vsplat4(0.0f);
        for (uint32_t k = 0u; k < n4; k += 4u) {
            fl_f32x4_t c  = fl_vloadu4(&v->c[k]);
            fl_f32x4_t s  = fl_vloadu4(&v->s[k]);
            fl_f32x4_t cw = fl_vloadu4(&v->cw[k]);
            fl_f32x4_t sw = fl_vloadu4(&v->sw[k]);
            fl_f32x4_t a  = fl_vloadu4(&v->amp[k]);

            fl_f32x4_t nc = fl_vsub4(fl_vmul4(c, cw), fl_vmul4(s, sw));
            fl_f32x4_t ns = fl_vadd4(fl_vmul4(s, cw), fl_vmul4(c, sw));
            fl_f32x4_t sa = fl_vmul4(ns, a);
            if ((k >> 2) & 1u) {
                acc_l = fl_vadd4(acc_l, fl_vmul4(sa, v_odd_l));
                acc_r = fl_vadd4(acc_r, fl_vmul4(sa, v_odd_r));
            } else {
                acc_l = fl_vadd4(acc_l, fl_vmul4(sa, v_evn_l));
                acc_r = fl_vadd4(acc_r, fl_vmul4(sa, v_evn_r));
            }

            fl_vstoreu4(&v->c[k], nc);
            fl_vstoreu4(&v->s[k], ns);
        }
        float sl = fl_vhsum4(acc_l);
        float sr = fl_vhsum4(acc_r);
        out_l[i] += sl;
        out_r[i] += sr;

        /* Periodic Newton-Raphson radius renormalization every 64 samples (prevents float32 drift) */
        if ((++v->renorm_ctr & 63u) == 0u) {
            fl_f32x4_t v15 = fl_vsplat4(1.5f);
            fl_f32x4_t v05 = fl_vsplat4(0.5f);
            for (uint32_t k = 0u; k < n4; k += 4u) {
                fl_f32x4_t c = fl_vloadu4(&v->c[k]);
                fl_f32x4_t s = fl_vloadu4(&v->s[k]);
                fl_f32x4_t r2 = fl_vadd4(fl_vmul4(c, c), fl_vmul4(s, s));
                fl_f32x4_t g = fl_vsub4(v15, fl_vmul4(v05, r2));
                fl_vstoreu4(&v->c[k], fl_vmul4(c, g));
                fl_vstoreu4(&v->s[k], fl_vmul4(s, g));
            }
        }
    }
}

static inline void ul_add512_render_block(uint32_t vi, float *out_l, float *out_r, uint32_t n)
{
    ul_add512_render_block_spread(vi, out_l, out_r, n, 0.0f);
}

#endif /* UNLEASHED_UL_ADD512_NEON_H */
