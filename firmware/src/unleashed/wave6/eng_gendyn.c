/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #76 GENDYN (ENG_GENDYN, ENGI_GENDYN = 76u):
 *   Clean-Room Xenakis Dynamic Stochastic Synthesis (GENDYN) at 44.1 kHz
 *
 *   DSP Architecture:
 *     1. K = 6..16 Breakpoint Stochastic Cycle (default 12..16):
 *        - Per-segment duration (dT_k) & amplitude (dA_k) governed by 2nd-order
 *          elastic-mirrored stochastic random walks (primary velocity walk z_k +
 *          position walk, bounded symmetrically by configurable elastic BARRIER).
 *        - 6 selectable probability distributions (DIST):
 *            UNIFORM, CAUCHY, LOGISTIC, SINUS, ARCSINE, EXPONEN
 *     2. Pitch-Locked / Free-Chaos Period Control (PITCH LK):
 *        - Smoothly blends between free-walking Xenakis cycle period and
 *          normalized pitch-locked fundamental period T0 = FS / f0.
 *        - Sub-sample carry-over + 4-point Catmull-Rom cubic Hermite interpolation
 *          at 2x oversampling with HIIR 4-coeff polyphase halfband decimation.
 *     3. Stereo Phase-Decorrelated Stochastic Walk (STEREO W):
 *        - Independent Right-channel amplitude random walk coupled gently to Left
 *          for mono-compatible stereo shimmer without DC divergence.
 *     4. Post-Walk DC Blocker + Key-Tracked ZDF 2-Pole SVF (CUTOFF) + Headroom Guard.
 *
 *   Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 *   native ENG_RENDER_F32 float32 + legacy int32 .render wrapper, sizeof(gendyn_part_t) <= 16384 B.
 */
#ifndef UNLEASHED_ENG_GENDYN_C
#define UNLEASHED_ENG_GENDYN_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"

#ifndef ENGI_GENDYN
#define ENGI_GENDYN 76u
#endif

#define GD_K_MIN        6u
#define GD_K_MAX        16u
#define GD_DIST_N       6u
#define N_GENDYN_PRESETS 26u

enum {
    GD_DIST_UNIFORM = 0,
    GD_DIST_CAUCHY,
    GD_DIST_LOGISTIC,
    GD_DIST_SINUS,
    GD_DIST_ARCSINE,
    GD_DIST_EXPONEN
};

static const char *const N_GENDYN_DIST[GD_DIST_N] = {
    "UNIFORM", "CAUCHY", "LOGISTIC", "SINUS", "ARCSINE", "EXPONEN"
};

typedef struct {
    float           dt[GD_K_MAX];
    float           zt[GD_K_MAX];
    float           da_l[GD_K_MAX];
    float           za_l[GD_K_MAX];
    float           da_r[GD_K_MAX];
    dsp_hiir_2x_t   hiir_l;
    dsp_hiir_2x_t   hiir_r;
    ul_tpt_smooth_t sm_tstep;
    ul_tpt_smooth_t sm_astep;
    ul_tpt_smooth_t sm_cut;
    float           seg_pos;
    float           seg_len;
    float           svf_l1;
    float           svf_l2;
    float           svf_r1;
    float           svf_r2;
    float           dc_xl;
    float           dc_yl;
    float           dc_xr;
    float           dc_yr;
    float           vel01;
    uint32_t        rng_l;
    uint32_t        rng_r;
    uint8_t         seg_idx;
    uint8_t         inited;
    uint8_t         last_k;
    uint8_t         rsv;
} gendyn_vst_t;

typedef struct {
    gendyn_vst_t v[NVOICE];
    uint8_t      inited;
} gendyn_part_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("GENDYN", sizeof(gendyn_part_t));
#endif
_Static_assert(sizeof(gendyn_part_t) <= 16384u, "GENDYN state exceeds 16384 B");

static inline float gd_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float gd_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

/* Elastic mirroring barrier in [lo, hi] (O(1), loop-free, NaN-safe) */
static inline float gd_mirror(float x, float lo, float hi)
{
    float span = hi - lo;
    float d, q, rem, res;
    int32_t iq;
    if (!(x >= -1e6f && x <= 1e6f) || span <= 1e-6f)
        return 0.5f * (lo + hi);
    if (x >= lo && x <= hi)
        return x;
    d = (x - lo) / span;
    q = fm_floorf(d);
    iq = (int32_t)q;
    rem = (d - q) * span;
    res = (iq & 1) ? (hi - rem) : (lo + rem);
    return gd_clampf(res, lo, hi);
}

static inline uint32_t gd_hash32(uint32_t x)
{
    x += 0x9E3779B9u;
    x = (x ^ (x >> 16)) * 0x85EBCA6Bu;
    x = (x ^ (x >> 13)) * 0xC2B2AE35u;
    return x ^ (x >> 16);
}

static inline float gd_rand01(uint32_t *rng)
{
    uint32_t x = *rng;
    if (x == 0u)
        x = 0x6D2B79F5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *rng = x;
    return (float)(x >> 8) * (1.0f / 16777216.0f);
}

/* Sample stochastic step in [-1, 1] from the selected Xenakis probability distribution */
static inline float gd_sample_dist(uint32_t *rng, uint32_t dist)
{
    float u = gd_rand01(rng);
    switch (dist) {
    case GD_DIST_CAUCHY: {
        float uc = gd_clampf(u, 0.015f, 0.985f);
        float t = fm_tanf(FM_PI * (uc - 0.5f));
        return fm_tanhf(0.32f * t);
    }
    case GD_DIST_LOGISTIC: {
        float ul = gd_clampf(u, 0.004f, 0.996f);
        float lg = fm_logf(ul / (1.0f - ul));
        return gd_clampf(lg * 0.22f, -1.0f, 1.0f);
    }
    case GD_DIST_SINUS: {
        float u2 = gd_rand01(rng);
        float s = u + u2 - 1.0f;
        return fm_sin_pi(s * (0.5f * FM_PI));
    }
    case GD_DIST_ARCSINE:
        return fm_sin_turns(u);
    case GD_DIST_EXPONEN: {
        float ue = u > 0.002f ? u : 0.002f;
        float sgn = (*rng & 1u) ? 1.0f : -1.0f;
        return sgn * gd_clampf(-0.28f * fm_logf(ue), 0.0f, 1.0f);
    }
    case GD_DIST_UNIFORM:
    default:
        return 2.0f * u - 1.0f;
    }
}

static void gd_seed_wave(gendyn_vst_t *vs, uint32_t k_seg, float amp_bar, float astep01, uint32_t dist)
{
    uint32_t k;
    float inv_k = 1.0f / (float)k_seg;
    for (k = 0u; k < GD_K_MAX; k++) {
        float ph = (float)(k % k_seg) * inv_k;
        float s = (0.82f * fm_sin_turns(ph) + 0.18f * fm_sin_turns(ph * 2.0f)) * amp_bar;
        float jit = gd_sample_dist(&vs->rng_l, dist) * (0.06f + 0.12f * astep01) * amp_bar;
        float jit_r = gd_sample_dist(&vs->rng_r, dist) * (0.06f + 0.12f * astep01) * amp_bar;
        vs->dt[k] = 1.0f;
        vs->zt[k] = 0.0f;
        vs->da_l[k] = gd_mirror(s + jit, -amp_bar, amp_bar);
        vs->da_r[k] = gd_mirror(s + jit_r, -amp_bar, amp_bar);
        vs->za_l[k] = 0.0f;
    }
}

static void gendyn_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    gendyn_part_t *pm;
    gendyn_vst_t *vs;
    const int16_t *p = t->p;
    uint32_t k_seg, dist;
    float bar01, amp_bar, astep01, vel01;

    if (ti >= NPART)
        ti %= NPART;
    if (vi >= NVOICE)
        return;

    pm = (gendyn_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    vel01 = gd_clampf((float)v->vel * (1.0f / 127.0f), 0.12f, 1.0f);

    k_seg = (uint32_t)clamp(p[P_E0], (int)GD_K_MIN, (int)GD_K_MAX);
    dist  = (uint32_t)clamp(p[P_E1], 0, (int)GD_DIST_N - 1);
    astep01 = gd_clampf((float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    bar01   = gd_clampf((float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    amp_bar = 0.96f - 0.50f * bar01;

    if (!vs->inited) {
        memset(vs, 0, sizeof *vs);
        vs->inited = 1u;
#if !defined(__PI32V2__)
        dsp_hiir_2x_init(&vs->hiir_l);
        dsp_hiir_2x_init(&vs->hiir_r);
#endif
        ul_tpt_smooth_snap(&vs->sm_tstep, gd_clampf((float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f));
        ul_tpt_smooth_snap(&vs->sm_astep, astep01);
        ul_tpt_smooth_snap(&vs->sm_cut, gd_clampf((float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f));
    }

    vs->rng_l = gd_hash32((v->age + 1u) * 0x9E3779B1u ^ (vi * 0x85EBCA77u) ^ (ti * 0x27D4EB2Fu) ^ (uint32_t)v->note);
    vs->rng_r = gd_hash32(vs->rng_l ^ 0xA5A55A5Au ^ (vi * 0x165667B1u));
    if (vs->rng_l == 0u) vs->rng_l = 0x12345678u;
    if (vs->rng_r == 0u) vs->rng_r = 0x87654321u;

    gd_seed_wave(vs, k_seg, amp_bar, astep01, dist);
    vs->seg_idx = (uint8_t)((vi * 3u) % k_seg);
    vs->seg_pos = 0.0f;
    vs->seg_len = 8.0f;
    vs->last_k  = (uint8_t)k_seg;
    vs->vel01   = vel01;
}

static void gendyn_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    gendyn_part_t *pm;
    gendyn_vst_t *vs;
    const int16_t *p = t->p;
    float fs = (float)FS;
    float inv_fs = 1.0f / fs;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= NVOICE)
        return;
    if (ti >= NPART)
        ti %= NPART;

    pm = (gendyn_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    if (!vs->inited)
        gendyn_note_on(t, v);

    uint32_t k_seg = (uint32_t)clamp(p[P_E0], (int)GD_K_MIN, (int)GD_K_MAX);
    uint32_t dist  = (uint32_t)clamp(p[P_E1], 0, (int)GD_DIST_N - 1);

    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;
    float cut_mod   = m ? ((float)m->cutoff * (1.0f / (127.0f * 256.0f))) : 0.0f;

    float tstep_tgt = gd_clampf((float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f) + shape_mod * 0.5f, 0.0f, 1.0f);
    float astep_tgt = gd_clampf((float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f) + shape_mod * 0.6f, 0.0f, 1.0f);
    float bar01     = gd_clampf((float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float plock01   = gd_clampf((float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float cut_tgt   = gd_clampf((float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f) + cut_mod, 0.0f, 1.25f);
    float stereo01  = (p[P_VOICE] == V_MONO) ? 0.0f : gd_clampf((float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);

    if (vs->last_k != (uint8_t)k_seg) {
        if (vs->seg_idx >= k_seg)
            vs->seg_idx %= (uint8_t)k_seg;
        vs->last_k = (uint8_t)k_seg;
    }

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u)
        base_inc = 1u;
    float dt_1x = gd_clampf((float)base_inc * (1.0f / 4294967296.0f), 1e-5f, 0.40f);
    float f0_hz = dt_1x * fs;
    float T0    = gd_clampf(1.0f / dt_1x, 4.0f, 3000.0f);

    /* Elastic barrier geometry (RMS compensated across BARRIER range) */
    float amp_bar  = 0.96f - 0.50f * bar01;
    float amp_norm = 1.0f / amp_bar;
    float dt_span  = 0.72f - 0.42f * bar01;
    float dt_lo    = 1.0f - dt_span;
    float dt_hi    = 1.0f + dt_span;
    float zt_bar   = 0.42f * dt_span;
    float za_bar   = 0.44f * amp_bar;

    /* Compute current cycle duration sum for PITCH LK normalization */
    float sum_dt = 0.0f;
    uint32_t k;
    for (k = 0u; k < k_seg; k++)
        sum_dt += vs->dt[k];
    if (sum_dt < 0.25f * (float)k_seg)
        sum_dt = 0.25f * (float)k_seg;

    float g_sm = ul_tpt_smooth_G(80.0f, fs);

    /* Polyphony headroom compensation (1.0f solo, ~0.61f on 4-chord) + VOICE_FS scale */
    uint32_t n_act = 0u, vi_k;
    for (vi_k = 0u; vi_k < NVOICE; vi_k++) {
        if (t->v[vi_k].active)
            n_act++;
    }
    float poly_comp = (n_act > 1u) ? fm_rsqrtf(1.0f + 0.55f * (float)(n_act - 1u)) : 1.0f;

    /* Outer voice_amp ramp matching voice.c VOICE_FS scale (calibrated to -16.5 LUFS, peak <= 0.44) */
    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float d_amp = (amp1 - amp0) / (float)n;
    float vfs_scale = (float)VOICE_FS * (1.0f / 32768.0f) * 0.48f * poly_comp;

    /* Key-tracked SVF post-filter coefficients */
    float kt_hz = gd_clampf(f0_hz * 1.35f, 80.0f, 2600.0f);

    float seg_pos = vs->seg_pos;
    float seg_len = vs->seg_len;
    uint32_t seg_idx = vs->seg_idx;
    float svf_l1 = vs->svf_l1, svf_l2 = vs->svf_l2;
    float svf_r1 = vs->svf_r1, svf_r2 = vs->svf_r2;
    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl;
    float dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    uint32_t i;

    if (seg_len < 0.5f) {
        float scale = plock01 * (T0 / sum_dt) + (1.0f - plock01) * (T0 / (float)k_seg);
        seg_len = gd_clampf(vs->dt[seg_idx] * scale, 0.75f, T0 * 1.5f);
    }

    for (i = 0u; i < n; i++) {
        float tstep_cur = ul_tpt_smooth_step(&vs->sm_tstep, tstep_tgt, g_sm);
        float astep_cur = ul_tpt_smooth_step(&vs->sm_astep, astep_tgt, g_sm);
        float cut_cur   = gd_clampf(ul_tpt_smooth_step(&vs->sm_cut, cut_tgt, g_sm), 0.0f, 1.25f);

        float t_step = (0.34f * tstep_cur * tstep_cur + 0.03f * tstep_cur) * dt_span;
        float a_step = (0.44f * astep_cur * astep_cur + 0.04f * astep_cur) * amp_bar;

        /* 2x oversampled piecewise Catmull-Rom breakpoint playback */
        float os_l[2], os_r[2];
        uint32_t s;
        for (s = 0u; s < 2u; s++) {
            uint32_t guard = 0u;
            seg_pos += 0.5f;
            while (seg_pos >= seg_len && guard < 4u) {
                seg_pos -= seg_len;
                guard++;
                seg_idx = (seg_idx + 1u) % k_seg;

                /* Update breakpoint k_upd 2 steps behind the active Hermite stencil for C1 continuity */
                uint32_t k_upd = (seg_idx + k_seg - 2u) % k_seg;

                if (t_step > 1e-5f) {
                    float rt = gd_sample_dist(&vs->rng_l, dist);
                    float zt = gd_mirror(vs->zt[k_upd] + t_step * rt, -zt_bar, zt_bar);
                    float old_dt = vs->dt[k_upd];
                    float new_dt = gd_mirror(old_dt + zt, dt_lo, dt_hi);
                    vs->zt[k_upd] = zt;
                    vs->dt[k_upd] = new_dt;
                    sum_dt += (new_dt - old_dt);
                    if (sum_dt < 0.25f * (float)k_seg)
                        sum_dt = 0.25f * (float)k_seg;
                } else {
                    vs->zt[k_upd] *= 0.85f;
                    float old_dt = vs->dt[k_upd];
                    float new_dt = old_dt + 0.15f * (1.0f - old_dt);
                    vs->dt[k_upd] = new_dt;
                    sum_dt += (new_dt - old_dt);
                }

                if (a_step > 1e-5f) {
                    float ra_l = gd_sample_dist(&vs->rng_l, dist);
                    float za_l = gd_mirror(vs->za_l[k_upd] + a_step * ra_l, -za_bar, za_bar);
                    float new_al = gd_mirror(vs->da_l[k_upd] + za_l, -amp_bar, amp_bar);
                    vs->za_l[k_upd] = za_l;
                    vs->da_l[k_upd] = new_al;

                    /* Stereo decorrelated Right walk with gentle coupling to Left so mid stays coherent */
                    float ra_r = gd_sample_dist(&vs->rng_r, dist);
                    float step_r = a_step * (0.65f * ra_r + 0.35f * ra_l) + 0.08f * (new_al - vs->da_r[k_upd]);
                    vs->da_r[k_upd] = gd_mirror(vs->da_r[k_upd] + step_r, -amp_bar, amp_bar);
                } else {
                    vs->za_l[k_upd] *= 0.85f;
                    vs->da_r[k_upd] += 0.20f * (vs->da_l[k_upd] - vs->da_r[k_upd]);
                }

                {
                    float scale = plock01 * (T0 / sum_dt) + (1.0f - plock01) * (T0 / (float)k_seg);
                    seg_len = gd_clampf(vs->dt[seg_idx] * scale, 0.75f, T0 * 1.5f);
                }
            }
            if (seg_pos >= seg_len)
                seg_pos = seg_len * 0.999f;

            uint32_t km1 = (seg_idx + k_seg - 1u) % k_seg;
            uint32_t k0  = seg_idx;
            uint32_t k1  = (seg_idx + 1u) % k_seg;
            uint32_t k2  = (seg_idx + 2u) % k_seg;
            float mu = gd_clampf(seg_pos / seg_len, 0.0f, 1.0f);

            float hl = fm_hermite4(mu, vs->da_l[km1], vs->da_l[k0], vs->da_l[k1], vs->da_l[k2]) * amp_norm;
            float lin_l = (vs->da_l[k0] + mu * (vs->da_l[k1] - vs->da_l[k0])) * amp_norm;
            /* Blend crisp linear GENDYN edges at low pitch/high cutoff with smooth Hermite at high pitch */
            float edge_mix = gd_clampf((0.10f - dt_1x) * 8.0f, 0.0f, 0.45f) * gd_clampf(cut_cur, 0.0f, 1.0f);
            os_l[s] = hl + edge_mix * (lin_l - hl);

            if (stereo01 > 0.002f) {
                float hr = fm_hermite4(mu, vs->da_r[km1], vs->da_r[k0], vs->da_r[k1], vs->da_r[k2]) * amp_norm;
                float lin_r = (vs->da_r[k0] + mu * (vs->da_r[k1] - vs->da_r[k0])) * amp_norm;
                float r_raw = hr + edge_mix * (lin_r - hr);
                os_r[s] = os_l[s] + stereo01 * (r_raw - os_l[s]);
            } else {
                os_r[s] = os_l[s];
            }
        }

#if !defined(__PI32V2__)
        float y_l_1x = dsp_hiir_2x_down(&vs->hiir_l, os_l[0], os_l[1]);
        float y_r_1x = (stereo01 > 0.002f) ? dsp_hiir_2x_down(&vs->hiir_r, os_r[0], os_r[1]) : y_l_1x;
#else
        float y_l_1x = 0.5f * (os_l[0] + os_l[1]);
        float y_r_1x = 0.5f * (os_r[0] + os_r[1]);
#endif

        /* DC Blocker per channel (18 Hz corner, preserves C2 65.4 Hz cleanly) */
        float dc_l = y_l_1x - dc_xl + 0.9965f * dc_yl;
        dc_xl = y_l_1x;
        dc_yl = dc_l;

        float dc_r = y_r_1x - dc_xr + 0.9965f * dc_yr;
        dc_xr = y_r_1x;
        dc_yr = dc_r;

        /* Key-tracked ZDF 2-Pole SVF Post-Filter */
        float fc = gd_clampf((130.0f + 0.55f * kt_hz) * fm_exp2f(cut_cur * 6.0f), 55.0f, fs * 0.42f);
        float g_svf = fm_tanf(FM_PI * fc * inv_fs);
        float k_svf = 1.38f - 0.55f * gd_clampf(cut_cur, 0.0f, 1.0f);
        float a1 = 1.0f / (1.0f + g_svf * (g_svf + k_svf));
        float a2 = g_svf * a1;
        float a3 = g_svf * a2;

        float v3_l = dc_l - svf_l2;
        float v1_l = a1 * svf_l1 + a2 * v3_l;
        float v2_l = svf_l2 + a2 * svf_l1 + a3 * v3_l;
        svf_l1 = gd_clampf(2.0f * v1_l - svf_l1, -6.0f, 6.0f);
        svf_l2 = gd_clampf(2.0f * v2_l - svf_l2, -6.0f, 6.0f);

        float out_lf = fm_tanhf(v2_l * 1.12f) * 0.95f;
        float out_rf;
        if (stereo01 > 0.002f) {
            float v3_r = dc_r - svf_r2;
            float v1_r = a1 * svf_r1 + a2 * v3_r;
            float v2_r = svf_r2 + a2 * svf_r1 + a3 * v3_r;
            svf_r1 = gd_clampf(2.0f * v1_r - svf_r1, -6.0f, 6.0f);
            svf_r2 = gd_clampf(2.0f * v2_r - svf_r2, -6.0f, 6.0f);
            out_rf = fm_tanhf(v2_r * 1.12f) * 0.95f;
        } else {
            svf_r1 = svf_l1;
            svf_r2 = svf_l2;
            out_rf = out_lf;
        }

        float amp_cur = amp0 + d_amp * (float)i;
        float g_voice = amp_cur * vfs_scale;

        out_l[i] += out_lf * g_voice;
        out_r[i] += out_rf * g_voice;
    }

    vs->seg_pos = (seg_pos >= 0.0f && seg_pos <= 4500.0f) ? fm_flush(seg_pos) : 0.0f;
    vs->seg_len = gd_clampf(seg_len, 0.5f, 4500.0f);
    vs->seg_idx = (uint8_t)seg_idx;
    vs->svf_l1  = gd_flushf(svf_l1);
    vs->svf_l2  = gd_flushf(svf_l2);
    vs->svf_r1  = gd_flushf(svf_r1);
    vs->svf_r2  = gd_flushf(svf_r2);
    vs->dc_xl   = gd_flushf(dc_xl);
    vs->dc_yl   = gd_flushf(dc_yl);
    vs->dc_xr   = gd_flushf(dc_xr);
    vs->dc_yr   = gd_flushf(dc_yr);
}

static void gendyn_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    uint32_t i;

    if (!out || n == 0u || n > CTL)
        return;

    for (i = 0u; i < n; i++) {
        fl[i] = 0.0f;
        fr[i] = 0.0f;
    }
    gendyn_render_f32(t, v, fl, fr, n, m);

    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]);
        float sf = 0.5f * (fr[i] - fl[i]);
        out[i] += (int32_t)(mf >= 0.0f ? (mf * 32768.0f + 0.5f) : (mf * 32768.0f - 0.5f));
        if (sf != 0.0f) {
            vside[i] = (int32_t)(sf >= 0.0f ? (sf * 32768.0f + 0.5f) : (sf * 32768.0f - 0.5f));
            has_side = 1;
        } else {
            vside[i] = 0;
        }
    }
    if (has_side)
        ul_voice_side_commit();
}

/* 26 Curated Avant-Garde & Musical GENDYN Presets (ZERO "INIT"):
 * {SEGMENTS, DIST, TIME STEP, AMP STEP, BARRIER, PITCH LK, CUTOFF, STEREO W}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t GENDYN_PRESETS[N_GENDYN_PRESETS] = {
    { "STOCHASTIC STRING",  { 14, GD_DIST_LOGISTIC,  24,  34,  68, 114,  88,  72 }, { 26, 94, 118, 68 }, 14, 0, FX(0, 34, 24, 72), PAT(5)  },
    { "XENAKIS LEAD",  { 12, GD_DIST_CAUCHY,    54,  68,  82,  92, 108,  44 }, {  2, 84, 110, 40 }, 24, 1, FX(4, 20, 28, 48), PAT(4)  },
    { "SWARM PAD",     { 16, GD_DIST_SINUS,     42,  48,  52,  76,  84, 106 }, { 40, 96, 120, 86 }, 12, 0, FX(0, 44, 36, 84), PAT(5)  },
    { "GLITCH BASS",   { 10, GD_DIST_CAUCHY,    64,  78,  94, 118,  78,  16 }, {  0, 76,  88, 26 }, 34, 1, FX(8,  8, 12, 22), PAT(2)  },
    { "BREATH REED",   { 12, GD_DIST_LOGISTIC,  28,  42,  74, 116,  86,  38 }, { 14, 88, 114, 46 }, 22, 1, FX(0, 18, 22, 50), PAT(4)  },
    { "BROWNIAN BELL",  { 14, GD_DIST_UNIFORM,   18,  52,  86, 120, 106,  64 }, {  0, 94,  68, 74 }, 26, 0, FX(0, 26, 36, 74), PAT(7)  },
    { "CAUCHY ORGAN",  { 12, GD_DIST_CAUCHY,    16,  36,  90, 124,  92,  52 }, {  2, 86, 118, 38 }, 12, 0, FX(0, 30, 18, 52), PAT(6)  },
    { "ELECTRIC VIOLIN",   { 14, GD_DIST_ARCSINE,   32,  46,  76, 112,  98,  56 }, { 20, 88, 116, 48 }, 20, 1, FX(2, 22, 24, 54), PAT(4)  },

    { "BROKEN TAPE",   { 16, GD_DIST_LOGISTIC,  46,  32,  48,  64,  72,  68 }, { 16, 92, 112, 66 }, 16, 0, FX(2, 36, 34, 70), PAT(5)  },
    { "DRIFT LEAD",    { 12, GD_DIST_SINUS,     30,  28,  62, 104,  96,  48 }, {  4, 86, 112, 46 }, 22, 1, FX(0, 24, 28, 52), PAT(4)  },
    { "CHAOTIC PLUCK",   { 12, GD_DIST_EXPONEN,   58,  74,  88, 108, 104,  60 }, {  0, 94,  82, 58 }, 32, 0, FX(2, 20, 30, 56), PAT(3)  },
    { "INDUSTRIAL SWARM",   { 16, GD_DIST_CAUCHY,    84,  92,  98,  58, 102,  96 }, {  6, 92, 116, 58 }, 24, 0, FX(8, 28, 32, 62), PAT(13) },
    { "WATER GENDYN",  { 14, GD_DIST_EXPONEN,   44,  56,  64,  88,  90,  82 }, {  0, 92,  82, 66 }, 26, 0, FX(0, 28, 40, 80), PAT(7)  },
    { "BOWED WIRE",    { 15, GD_DIST_ARCSINE,   22,  44,  84, 118,  94,  58 }, { 24, 90, 116, 56 }, 18, 0, FX(0, 24, 26, 60), PAT(5)  },
    { "GHOST CHOIR",   { 16, GD_DIST_LOGISTIC,  34,  38,  44,  94,  78,  98 }, { 38, 96, 120, 84 }, 14, 0, FX(0, 42, 34, 84), PAT(5)  },
    { "SUB RUMBLE",    { 12, GD_DIST_UNIFORM,   26,  34,  58, 118,  52,  10 }, {  2, 80, 104, 34 }, 28, 1, FX(6,  6,  8, 22), PAT(2)  },

    { "GLASS FRACTAL",   { 16, GD_DIST_CAUCHY,    48,  84, 104, 110, 116,  76 }, {  0, 94,  80, 74 }, 30, 0, FX(0, 26, 38, 76), PAT(7)  },
    { "ELASTIC BRASS",   { 12, GD_DIST_SINUS,     28,  58,  96, 116,  92,  44 }, { 10, 86, 112, 42 }, 28, 0, FX(2, 20, 20, 48), PAT(6)  },
    { "ARCSINE PAD",   { 16, GD_DIST_ARCSINE,   26,  34,  54, 102,  82,  92 }, { 34, 96, 120, 82 }, 16, 0, FX(0, 40, 32, 78), PAT(5)  },
    { "LOGISTIC KEYS",   { 12, GD_DIST_LOGISTIC,  14,  30,  78, 124,  94,  52 }, {  0, 90,  80, 56 }, 22, 0, FX(0, 24, 26, 56), PAT(6)  },
    { "CAUCHY PERC",   { 10, GD_DIST_CAUCHY,    76,  96, 110,  72, 108,  68 }, {  0, 96,  72, 52 }, 36, 0, FX(6, 14, 24, 46), PAT(12) },
    { "ELASTIC PLUCK",   { 13, GD_DIST_SINUS,     32,  52,  92, 118,  98,  54 }, {  0, 94,  78, 56 }, 30, 0, FX(0, 20, 28, 54), PAT(3)  },
    { "TREMOR BASS",   { 12, GD_DIST_EXPONEN,   38,  48,  80, 120,  68,  14 }, {  0, 78,  96, 28 }, 32, 1, FX(6,  8,  6, 18), PAT(8)  },
    { "NOISE FLUTE",   { 14, GD_DIST_UNIFORM,   52,  46,  46, 106,  86,  62 }, { 16, 90, 112, 52 }, 18, 1, FX(0, 22, 30, 62), PAT(4)  },

    { "FRACTAL CHIME",   { 16, GD_DIST_ARCSINE,   40,  72,  98, 114, 112,  84 }, {  0, 96,  78, 80 }, 24, 0, FX(0, 30, 38, 78), PAT(7)  },
    { "STOCHASTIC VOX",     { 14, GD_DIST_LOGISTIC,  36,  44,  66, 108,  84,  78 }, { 22, 92, 116, 64 }, 20, 0, FX(0, 32, 30, 70), PAT(5)  },
};

static const char *const GENDYN_CAT[N_GENDYN_PRESETS] = {
    "STRING", "LEAD",   "PAD",    "BASS",   "WIND",   "KEYS",   "ORGAN",  "STRING",
    "FX",     "LEAD",   "PLUCK",  "FX",     "FX",     "STRING", "VOCAL",  "BASS",
    "KEYS",   "BRASS",  "PAD",    "KEYS",   "PERC",   "PLUCK",  "BASS",   "WIND",
    "KEYS",   "VOCAL"
};
_Static_assert(NELEM(GENDYN_CAT) == NELEM(GENDYN_PRESETS), "GENDYN_CAT matches presets");

static const engine_t ENG_GENDYN = {
    .name       = "GENDYN",
    .page_title = { "WALK", "TONE" },
    .edit = {
        { "SEGMENTS", F_INT,    GD_K_MIN,  GD_K_MAX, 12, 0,             0 },
        { "DIST",     F_ENUM,   0,         GD_DIST_N - 1, 0, N_GENDYN_DIST, 0 },
        { "TIME STEP",F_PCT,    0,         127,      32, 0,             0 },
        { "AMP STEP", F_PCT,    0,         127,      44, 0,             0 },
        { "BARRIER",  F_PCT,    0,         127,      72, 0,             0 },
        { "PITCH LK", F_PCT,    0,         127,      96, 0,             0 },
        { "CUTOFF",   F_CUTOFF, 0,         127,      92, 0,             0 },
        { "STEREO W", F_PCT,    0,         127,      56, 0,             0 },
    },
    .presets  = GENDYN_PRESETS,
    .npresets = NELEM(GENDYN_PRESETS),
    .knob     = { P_E2, P_E3, P_E5, P_E6 },
    .poly     = NVOICE,
    .mem      = (uint16_t)sizeof(gendyn_part_t),
    .keep     = 0u,
    .note_on  = gendyn_note_on,
    .render   = gendyn_render,
};

#endif /* UNLEASHED_ENG_GENDYN_C */
