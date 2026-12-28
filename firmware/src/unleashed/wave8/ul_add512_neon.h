/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * P1 Hi-Density Additive Bank (256 / 512 partials, 4-wide NEON/SSE2/scalar SIMD).
 * Sidecar allocation keeps sizeof(add64_mem_t) <= 34816u untouched!
 * v5.48: Track-isolated 32-voice pool (8 tracks x 4 voices), full parameter parity
 * (SHAPE, TILT, ODD/EVN, STRETCH, COMB, WARP, DECAY, Sethares, SPREAD), and live pitch_mul.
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

#define UL_ADD512_VOICES   32u
#define UL_ADD512_PARTIALS 512u

typedef struct {
    float c[UL_ADD512_PARTIALS];       /* cos(phase) state */
    float s[UL_ADD512_PARTIALS];       /* sin(phase) state */
    float cw[UL_ADD512_PARTIALS];      /* cos(omega_k) */
    float sw[UL_ADD512_PARTIALS];      /* sin(omega_k) */
    float base_hz[UL_ADD512_PARTIALS]; /* base partial frequencies (Hz) before pitch_mul */
    float amp[UL_ADD512_PARTIALS];     /* normalized partial amplitude */
    float dec[UL_ADD512_PARTIALS];     /* per-partial exponential decay factor */
    float dec_env[UL_ADD512_PARTIALS]; /* per-partial live decay envelope */
    float fs;
    float last_pm;
    uint32_t active_n;                 /* rounded up to multiple of 4, <= 512 (strict < 0.48*fs) */
    uint32_t active_raw;               /* exact count below Nyquist */
    uint32_t renorm_ctr;               /* renormalizes every 64 samples */
    uint8_t  active;
} ul_add512_voice_t;

static ul_add512_voice_t ul_add512_pool[UL_ADD512_VOICES];
static uint8_t ul_add64_density[8]; /* 0 = legacy 64p, 1 = 256p, 2 = 512p */

static inline float ul_add512_absf(float x) { return x < 0.0f ? -x : x; }

static inline void ul_add512_update_omega(ul_add512_voice_t *v, float pitch_mul)
{
    float fs = v->fs > 8000.0f ? v->fs : 44100.0f;
    float nyq = fs * 0.48f;
    float pm = pitch_mul < 0.25f ? 0.25f : (pitch_mul > 4.0f ? 4.0f : pitch_mul);
    uint32_t k, n4 = v->active_n;
    for (k = 0u; k < n4; k++) {
        float fk = v->base_hz[k] * pm;
        if (fk <= 0.0f || fk >= nyq) {
            v->cw[k] = 1.0f;
            v->sw[k] = 0.0f;
        } else {
            float w = 6.2831853f * fk / fs;
            v->cw[k] = cosf(w);
            v->sw[k] = sinf(w);
        }
    }
    v->last_pm = pm;
}

static inline void ul_add512_build_full(uint32_t slot, float f0_hz, float fs, uint32_t max_partials,
                                        uint32_t shape, float tilt01, float oddev01, float stretch01,
                                        float comb01, float warp01, float decay01,
                                        int seth_on, float period_exp, int reset_phase)
{
    static const float BELL_RATIOS[12] = { 0.500f, 1.000f, 1.189f, 1.500f, 2.000f, 2.514f, 3.000f, 3.742f, 4.205f, 5.146f, 6.082f, 7.210f };
    static const float METL_RATIOS[12] = { 1.000f, 1.593f, 2.136f, 2.295f, 2.653f, 2.756f, 3.155f, 3.647f, 5.404f, 6.512f, 8.933f, 11.41f };
    static const float PRSM_RATIOS[12] = { 1.000f, 1.618f, 2.618f, 3.236f, 4.236f, 5.236f, 6.854f, 8.090f, 9.708f, 11.09f, 13.71f, 16.18f };
    static const float DMASK[12] = { 1.0f, 0.85f, 0.6f, 0.9f, 0.15f, 0.55f, 0.1f, 0.7f, 0.08f, 0.2f, 0.06f, 0.4f };

    ul_add512_voice_t *v = &ul_add512_pool[slot % UL_ADD512_VOICES];
    uint32_t n_cap = max_partials > UL_ADD512_PARTIALS ? UL_ADD512_PARTIALS : max_partials;
    float nyq = fs * 0.48f;
    float slope = 0.55f + (1.0f - tilt01) * 1.45f;
    float st_b = stretch01 * stretch01 * 0.025f;
    float warp_exp = (warp01 >= 0.5f)
        ? (1.0f + (warp01 - 0.5f) * 2.0f)
        : (0.55f + warp01 * 2.0f * 0.45f);
    float exp_tot = (seth_on ? period_exp : 1.0f) * warp_exp;
    float sum_sq = 0.0f;
    uint32_t k, active = 0u;
    float pm_cur = (!reset_phase && v->last_pm > 0.25f) ? v->last_pm : 1.0f;

    v->fs = fs > 8000.0f ? fs : 44100.0f;
    for (k = 0u; k < n_cap; k++) {
        float h = (float)(k + 1u);
        float h_phys = h;
        if (shape == 3u) {
            float pr = (k < 12u) ? BELL_RATIOS[k] : (0.5f + 0.58f * h);
            h_phys = h + stretch01 * (pr - h);
        } else if (shape == 6u) {
            float pr = (k < 12u) ? METL_RATIOS[k] : (h * (1.0f + 0.045f * stretch01 * h));
            h_phys = h + stretch01 * (pr - h);
        } else if (shape == 7u) {
            float h_pair = (float)((k >> 1) + 1u);
            float ombak = (k & 1u) ? (1.0f + 0.012f * stretch01) : (1.0f - 0.008f * stretch01);
            h_phys = h_pair * ombak;
        } else if (shape == 5u) {
            float pr = (k < 12u) ? PRSM_RATIOS[k] : (h * 1.12f);
            h_phys = h + 0.65f * stretch01 * (pr - h);
        }
        float h_base = (k > 0u) ? powf(h_phys > 0.25f ? h_phys : 0.25f, exp_tot) : h_phys;
        float h_eff = h_base * sqrtf(1.0f + st_b * h * h);
        float fk = f0_hz * (h_eff > 0.25f ? h_eff : 0.25f);
        if (fk >= nyq || fk < 1.0f) {
            v->base_hz[k] = 0.0f;
            v->cw[k] = 1.0f; v->sw[k] = 0.0f;
            v->amp[k] = reset_phase ? 0.0f : (v->amp[k] * 0.65f);
            v->dec[k] = 0.999f;
            if (reset_phase) { v->c[k] = 1.0f; v->s[k] = 0.0f; v->dec_env[k] = 0.0f; }
            continue;
        }
        v->base_hz[k] = fk;
        if (reset_phase) {
            float ph = (float)((k * 37u) & 255u) * (6.2831853f / 256.0f);
            v->c[k] = cosf(ph);
            v->s[k] = sinf(ph);
            v->dec_env[k] = 1.0f;
        }
        float fkp = fk * pm_cur;
        if (fkp >= nyq) {
            v->cw[k] = 1.0f; v->sw[k] = 0.0f;
        } else {
            float w = 6.2831853f * fkp / v->fs;
            v->cw[k] = cosf(w);
            v->sw[k] = sinf(w);
        }
        float a = powf(h, -slope);
        switch (shape) {
        case 1u: a *= (k & 1u) ? 0.12f : 1.15f; break;
        case 2u: a = (k < 12u) ? DMASK[k] : a * 0.18f; break;
        case 3u: a *= (0.45f + 0.55f * ul_add512_absf(sinf(6.2831853f * h * 0.37f))); break;
        case 4u: {
            float d1 = (fk - 620.0f) * (1.0f / 220.0f);
            float d2 = (fk - 1250.0f) * (1.0f / 320.0f);
            float d3 = (fk - 2650.0f) * (1.0f / 500.0f);
            a *= (0.12f + expf(-d1 * d1) + 0.75f * expf(-d2 * d2) + 0.45f * expf(-d3 * d3));
            break;
        }
        case 5u: a *= 0.3f + 0.7f * ul_add512_absf(sinf(6.2831853f * (h * 0.21f + 0.12f))); break;
        case 6u: a *= (k < 2u ? 0.85f : (0.25f + 0.85f * ul_add512_absf(sinf(6.2831853f * h * 0.618f)))); break;
        case 7u: a *= ((k == 0u || k == 2u || k == 4u || k == 7u || k == 11u || k == 16u || k == 23u) ? 1.0f : 0.14f); break;
        default: break;
        }
        float odd_g = (k & 1u) ? (oddev01 * 1.6f) : ((1.0f - oddev01) * 1.6f);
        if (odd_g < 0.0f) odd_g = 0.0f;
        if (odd_g > 1.5f) odd_g = 1.5f;
        a *= 0.25f + 0.75f * odd_g;
        if (comb01 > 0.02f) {
            float cw = 0.5f + 0.5f * sinf(6.2831853f * h * (0.08f + comb01 * 0.45f));
            a *= (1.0f - comb01 * 0.80f) + comb01 * 0.95f * cw;
        }
        if (fk > nyq * 0.85f)
            a *= (nyq - fk) / (nyq * 0.15f);
        sum_sq += a * a;
        if (reset_phase) v->amp[k] = a;
        else v->amp[k] = v->amp[k] + 0.35f * (a - v->amp[k]);
        float d_rate = (0.000004f + decay01 * 0.000055f) * (1.0f + 0.06f * h);
        float df = 1.0f - d_rate;
        v->dec[k] = df < 0.995f ? 0.995f : (df > 0.99999f ? 0.99999f : df);
        active = k + 1u;
    }
    uint32_t n4 = (active + 3u) & ~3u;
    if (n4 > UL_ADD512_PARTIALS) n4 = UL_ADD512_PARTIALS;
    for (k = active; k < n4; k++) {
        v->base_hz[k] = 0.0f;
        v->c[k] = 1.0f; v->s[k] = 0.0f; v->cw[k] = 1.0f; v->sw[k] = 0.0f;
        v->amp[k] = 0.0f; v->dec[k] = 1.0f; v->dec_env[k] = 0.0f;
    }
    if (reset_phase) {
        float norm = (sum_sq > 1e-6f) ? (0.45f / sqrtf(sum_sq)) : 0.0f;
        for (k = 0u; k < n4; k++) v->amp[k] *= norm;
        v->renorm_ctr = 0u;
    }
    v->active_raw = active;
    v->active_n = n4;
    v->last_pm = pm_cur;
    v->active = (n4 > 0u) ? 1u : 0u;
}

/* Backward-compatible simple Note-On wrapper */
static inline void ul_add512_note_on(uint32_t vi, float f0_hz, float fs, uint32_t max_partials,
                                     float tilt, float stretch_b)
{
    float st01 = stretch_b > 0.0f ? sqrtf(stretch_b / 0.025f) : 0.0f;
    if (st01 > 1.0f) st01 = 1.0f;
    ul_add512_build_full(vi, f0_hz, fs, max_partials, 0u, tilt, 0.5f, st01, 0.0f, 0.5f, 0.0f, 0, 1.0f, 1);
}

static inline void ul_add512_render_block_spread_mod(uint32_t slot, float *out_l, float *out_r,
                                                     uint32_t n, float spread01, float pitch_mul)
{
    ul_add512_voice_t *v = &ul_add512_pool[slot % UL_ADD512_VOICES];
    if (!v->active || !out_l || !out_r) return;
    if (ul_add512_absf(pitch_mul - v->last_pm) > 1e-4f)
        ul_add512_update_omega(v, pitch_mul);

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
            fl_f32x4_t c   = fl_vloadu4(&v->c[k]);
            fl_f32x4_t s   = fl_vloadu4(&v->s[k]);
            fl_f32x4_t cw  = fl_vloadu4(&v->cw[k]);
            fl_f32x4_t sw  = fl_vloadu4(&v->sw[k]);
            fl_f32x4_t a   = fl_vloadu4(&v->amp[k]);
            fl_f32x4_t env = fl_vloadu4(&v->dec_env[k]);
            fl_f32x4_t dec = fl_vloadu4(&v->dec[k]);

            fl_f32x4_t nc = fl_vsub4(fl_vmul4(c, cw), fl_vmul4(s, sw));
            fl_f32x4_t ns = fl_vadd4(fl_vmul4(s, cw), fl_vmul4(c, sw));
            fl_f32x4_t sa = fl_vmul4(ns, fl_vmul4(a, env));
            env = fl_vmul4(env, dec);
            if ((k >> 2) & 1u) {
                acc_l = fl_vadd4(acc_l, fl_vmul4(sa, v_odd_l));
                acc_r = fl_vadd4(acc_r, fl_vmul4(sa, v_odd_r));
            } else {
                acc_l = fl_vadd4(acc_l, fl_vmul4(sa, v_evn_l));
                acc_r = fl_vadd4(acc_r, fl_vmul4(sa, v_evn_r));
            }

            fl_vstoreu4(&v->c[k], nc);
            fl_vstoreu4(&v->s[k], ns);
            fl_vstoreu4(&v->dec_env[k], env);
        }
        out_l[i] += fl_vhsum4(acc_l);
        out_r[i] += fl_vhsum4(acc_r);

        /* Periodic Newton-Raphson radius renormalization every 64 samples */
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

static inline void ul_add512_render_block_spread(uint32_t vi, float *out_l, float *out_r, uint32_t n, float spread01)
{
    ul_add512_render_block_spread_mod(vi, out_l, out_r, n, spread01, 1.0f);
}

static inline void ul_add512_render_block(uint32_t vi, float *out_l, float *out_r, uint32_t n)
{
    ul_add512_render_block_spread_mod(vi, out_l, out_r, n, 0.0f, 1.0f);
}

#endif /* UNLEASHED_UL_ADD512_NEON_H */
