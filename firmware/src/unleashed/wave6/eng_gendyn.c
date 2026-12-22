/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #76 GENDYN (ENG_GENDYN, ENGI_GENDYN = 76u) — v5.37
 *   Clean-Room Xenakis Dynamic Stochastic Synthesis (GENDYN) at 44.1 kHz
 *
 *   v5.37 Mathematical & DSP Overhaul:
 *     - Damped 2nd-order velocity walks (za_l, za_r, zt) with velocity barriers
 *       scaled directly by AMP STEP / TIME STEP so low-step patches stay pure/tonal
 *       instead of saturating to noise buzz in 20..80 ms.
 *     - Removed algebraic cancellation of BARRIER (P_E4) on amplitude; BARRIER now
 *       controls real dynamic contrast (wide clean swing vs tightly compressed wave)
 *       with consistent time-barrier polarity.
 *     - Symmetric 2nd-order stereo walks (za_r), chord-length Hermite tangents for
 *       non-uniform dt[k], seg_len initialized from T0/K with 0.15f floor (accurate
 *       tracking above 3.6 kHz), and wired vel01 dynamics.
 *     - Redesigned 26 diverse ALL-CAPS EN presets (clean leads, plucks, bells, sub,
 *       pads, choirs, reeds, and Xenakis stochastic percussion).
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

#define GD_K_MIN         6u
#define GD_K_MAX         16u
#define GD_DIST_N        6u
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
    float           za_r[GD_K_MAX];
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
_Static_assert(sizeof(gendyn_part_t) <= 24576u, "GENDYN state exceeds 24576 B");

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

static inline float gd_hermite_nu(float mu, float y0, float y1, float y2, float y3,
                                  float d0, float d1, float d2)
{
    float h0 = d0 > 1e-4f ? d0 : 1e-4f;
    float h1 = d1 > 1e-4f ? d1 : 1e-4f;
    float h2 = d2 > 1e-4f ? d2 : 1e-4f;
    float m1 = h1 * ((y2 - y1) / h1 + (y1 - y0) / h0) * 0.5f;
    float m2 = h1 * ((y3 - y2) / h2 + (y2 - y1) / h1) * 0.5f;
    float u2 = mu * mu;
    float u3 = u2 * mu;
    float h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;
    float h10 = u3 - 2.0f * u2 + mu;
    float h01 = -2.0f * u3 + 3.0f * u2;
    float h11 = u3 - u2;
    return h00 * y1 + h10 * m1 + h01 * y2 + h11 * m2;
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

static inline float gd_sample_dist(uint32_t *rng, uint32_t dist)
{
    float u = gd_rand01(rng);
    switch (dist) {
    case GD_DIST_CAUCHY: {
        float uc = gd_clampf(u, 0.015f, 0.985f);
        float t = fm_tanf(FM_PI * (uc - 0.5f));
        return fm_tanhf(0.35f * t);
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
    float seed_amp = 0.72f * amp_bar;
    for (k = 0u; k < GD_K_MAX; k++) {
        float ph = (float)(k % k_seg) * inv_k;
        /* Vary initial harmonic profile subtly by distribution for immediate identity */
        float s = (dist == GD_DIST_CAUCHY)    ? (0.68f * fm_sin_turns(ph) + 0.30f * fm_sin_turns(ph * 3.0f))
                : (dist == GD_DIST_ARCSINE)   ? (0.70f * fm_sin_turns(ph) + 0.26f * fm_sin_turns(ph * 2.0f))
                : (dist == GD_DIST_EXPONEN)   ? (0.58f * fm_sin_turns(ph) + 0.28f * fm_sin_turns(ph * 2.0f) + 0.14f * fm_sin_turns(ph * 4.0f))
                : (dist == GD_DIST_LOGISTIC)  ? (0.88f * fm_sin_turns(ph) + 0.12f * fm_sin_turns(ph * 2.0f))
                :                               fm_sin_turns(ph);
        float jit   = gd_sample_dist(&vs->rng_l, dist) * (0.02f + 0.18f * astep01) * amp_bar;
        float jit_r = gd_sample_dist(&vs->rng_r, dist) * (0.02f + 0.18f * astep01) * amp_bar;
        vs->dt[k]   = 1.0f;
        vs->zt[k]   = 0.0f;
        vs->da_l[k] = gd_mirror(s * seed_amp + jit, -amp_bar, amp_bar);
        vs->da_r[k] = gd_mirror(s * seed_amp + jit_r, -amp_bar, amp_bar);
        vs->za_l[k] = 0.0f;
        vs->za_r[k] = 0.0f;
    }
}

static void gendyn_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    gendyn_part_t *pm;
    gendyn_vst_t *vs;
    const int16_t *p = t->p;
    uint32_t k_seg, dist, base_inc;
    float bar01, amp_bar, astep01, vel01, dt_1x, T0;

    if (ti >= NPART)
        ti %= NPART;
    if (vi >= NVOICE)
        return;

    pm = (gendyn_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    vel01 = gd_clampf((float)(v->vel ? v->vel : 100u) * (1.0f / 127.0f), 0.14f, 1.0f);

    k_seg   = (uint32_t)clamp(p[P_E0], (int)GD_K_MIN, (int)GD_K_MAX);
    dist    = (uint32_t)clamp(p[P_E1], 0, (int)GD_DIST_N - 1);
    astep01 = gd_clampf((float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    bar01   = gd_clampf((float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    amp_bar = 0.36f + 0.62f * bar01;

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

    base_inc = pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u) base_inc = 1u;
    dt_1x = gd_clampf((float)base_inc * (1.0f / 4294967296.0f), 1e-5f, 0.40f);
    T0 = gd_clampf(1.0f / dt_1x, 4.0f, 3000.0f);

    gd_seed_wave(vs, k_seg, amp_bar, astep01, dist);
    vs->seg_idx = (uint8_t)((vi * 3u) % k_seg);
    vs->seg_pos = 0.0f;
    vs->seg_len = gd_clampf(T0 / (float)k_seg, 0.15f, T0 * 0.5f);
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

    /* Non-cancelling elastic barrier geometry:
     *   - Higher BARRIER opens headroom (wider wave excursions, cleaner tone)
     *   - Lower BARRIER tightly reflects breakpoints (saturated / harmonic edge) */
    float amp_bar = 0.36f + 0.62f * bar01;
    float dt_span = 0.14f + 0.58f * (1.0f - bar01);
    float dt_lo   = 1.0f - dt_span;
    float dt_hi   = 1.0f + dt_span;

    /* Compute current cycle duration sum for PITCH LK normalization */
    float sum_dt = 0.0f;
    uint32_t k;
    for (k = 0u; k < k_seg; k++)
        sum_dt += vs->dt[k];
    if (sum_dt < 0.25f * (float)k_seg)
        sum_dt = 0.25f * (float)k_seg;

    float g_sm = ul_tpt_smooth_G(80.0f, fs);

    uint32_t n_act = 0u, vi_k;
    for (vi_k = 0u; vi_k < NVOICE; vi_k++) {
        if (t->v[vi_k].active)
            n_act++;
    }
    float poly_comp = (n_act > 1u) ? fm_rsqrtf(1.0f + 0.55f * (float)(n_act - 1u)) : 1.0f;

    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float d_amp = (amp1 - amp0) / (float)n;
    float vel_gain = 0.38f + 0.62f * vs->vel01;
    float vfs_scale = (float)VOICE_FS * (1.0f / 32768.0f) * 0.62f * poly_comp * vel_gain;

    float kt_hz = gd_clampf(f0_hz * 1.35f, 80.0f, 3200.0f);

    float seg_pos = vs->seg_pos;
    float seg_len = vs->seg_len;
    uint32_t seg_idx = vs->seg_idx;
    float svf_l1 = vs->svf_l1, svf_l2 = vs->svf_l2;
    float svf_r1 = vs->svf_r1, svf_r2 = vs->svf_r2;
    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl;
    float dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    uint32_t i;

    if (seg_len < 0.15f) {
        float scale = plock01 * (T0 / sum_dt) + (1.0f - plock01) * (T0 / (float)k_seg);
        seg_len = gd_clampf(vs->dt[seg_idx] * scale, 0.15f, T0 * 1.5f);
    }

    for (i = 0u; i < n; i++) {
        float tstep_cur = ul_tpt_smooth_step(&vs->sm_tstep, tstep_tgt, g_sm);
        float astep_cur = ul_tpt_smooth_step(&vs->sm_astep, astep_tgt, g_sm);
        float cut_cur   = gd_clampf(ul_tpt_smooth_step(&vs->sm_cut, cut_tgt, g_sm), 0.0f, 1.25f);

        /* Velocity-scaled barriers and damping keep low-step patches genuinely tonal */
        float t_step = (0.30f * tstep_cur * tstep_cur + 0.015f * tstep_cur) * dt_span;
        float a_step = (0.36f * astep_cur * astep_cur + 0.020f * astep_cur) * amp_bar * (0.65f + 0.35f * vs->vel01);
        float zt_bar = (0.04f + 0.42f * tstep_cur) * dt_span;
        float za_bar = (0.05f + 0.44f * astep_cur) * amp_bar;
        float z_damp_t = 0.68f + 0.24f * tstep_cur;
        float z_damp_a = 0.68f + 0.24f * astep_cur;

        float os_l[2], os_r[2];
        uint32_t s;
        for (s = 0u; s < 2u; s++) {
            uint32_t guard = 0u;
            seg_pos += 0.5f;
            while (seg_pos >= seg_len && guard < 16u) {
                seg_pos -= seg_len;
                guard++;
                seg_idx = (seg_idx + 1u) % k_seg;

                uint32_t k_upd = (seg_idx + k_seg - 2u) % k_seg;

                if (tstep_cur > 0.008f) {
                    float rt = gd_sample_dist(&vs->rng_l, dist);
                    float zt = gd_mirror(vs->zt[k_upd] * z_damp_t + t_step * rt, -zt_bar, zt_bar);
                    float old_dt = vs->dt[k_upd];
                    float new_dt = gd_mirror(old_dt + zt, dt_lo, dt_hi);
                    vs->zt[k_upd] = zt;
                    vs->dt[k_upd] = new_dt;
                    sum_dt += (new_dt - old_dt);
                    if (sum_dt < 0.25f * (float)k_seg)
                        sum_dt = 0.25f * (float)k_seg;
                } else {
                    vs->zt[k_upd] *= 0.80f;
                    float old_dt = vs->dt[k_upd];
                    float new_dt = old_dt + 0.20f * (1.0f - old_dt);
                    vs->dt[k_upd] = new_dt;
                    sum_dt += (new_dt - old_dt);
                }

                if (astep_cur > 0.008f) {
                    float ra_l = gd_sample_dist(&vs->rng_l, dist);
                    float za_l = gd_mirror(vs->za_l[k_upd] * z_damp_a + a_step * ra_l, -za_bar, za_bar);
                    float new_al = gd_mirror(vs->da_l[k_upd] + za_l, -amp_bar, amp_bar);
                    vs->za_l[k_upd] = za_l;
                    vs->da_l[k_upd] = new_al;

                    /* Symmetric 2nd-order stereo Right walk */
                    float ra_r = gd_sample_dist(&vs->rng_r, dist);
                    float r_drv = 0.65f * ra_r + 0.35f * ra_l;
                    float za_r = gd_mirror(vs->za_r[k_upd] * z_damp_a + a_step * r_drv, -za_bar, za_bar);
                    float new_ar = gd_mirror(vs->da_r[k_upd] + za_r + 0.06f * (new_al - vs->da_r[k_upd]), -amp_bar, amp_bar);
                    vs->za_r[k_upd] = za_r;
                    vs->da_r[k_upd] = new_ar;
                } else {
                    vs->za_l[k_upd] *= 0.80f;
                    vs->za_r[k_upd] *= 0.80f;
                    vs->da_r[k_upd] += 0.22f * (vs->da_l[k_upd] - vs->da_r[k_upd]);
                }

                {
                    float scale = plock01 * (T0 / sum_dt) + (1.0f - plock01) * (T0 / (float)k_seg);
                    seg_len = gd_clampf(vs->dt[seg_idx] * scale, 0.15f, T0 * 1.5f);
                }
            }
            if (seg_pos >= seg_len)
                seg_pos = seg_len * 0.999f;

            uint32_t km1 = (seg_idx + k_seg - 1u) % k_seg;
            uint32_t k0  = seg_idx;
            uint32_t k1  = (seg_idx + 1u) % k_seg;
            uint32_t k2  = (seg_idx + 2u) % k_seg;
            float mu = gd_clampf(seg_pos / seg_len, 0.0f, 1.0f);

            float hl = gd_hermite_nu(mu, vs->da_l[km1], vs->da_l[k0], vs->da_l[k1], vs->da_l[k2],
                                     vs->dt[km1], vs->dt[k0], vs->dt[k1]);
            float lin_l = vs->da_l[k0] + mu * (vs->da_l[k1] - vs->da_l[k0]);
            float edge_mix = gd_clampf((0.10f - dt_1x) * 8.0f, 0.0f, 0.45f) * gd_clampf(cut_cur, 0.0f, 1.0f) * astep_cur;
            os_l[s] = hl + edge_mix * (lin_l - hl);

            if (stereo01 > 0.002f) {
                float hr = gd_hermite_nu(mu, vs->da_r[km1], vs->da_r[k0], vs->da_r[k1], vs->da_r[k2],
                                         vs->dt[km1], vs->dt[k0], vs->dt[k1]);
                float lin_r = vs->da_r[k0] + mu * (vs->da_r[k1] - vs->da_r[k0]);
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

        float dc_l = y_l_1x - dc_xl + 0.9965f * dc_yl;
        dc_xl = y_l_1x;
        dc_yl = dc_l;

        float dc_r = y_r_1x - dc_xr + 0.9965f * dc_yr;
        dc_xr = y_r_1x;
        dc_yr = dc_r;

        float fc = gd_clampf((100.0f + 0.55f * kt_hz) * fm_exp2f(cut_cur * 6.4f), 45.0f, fs * 0.42f);
        float g_svf = fm_tanf(FM_PI * fc * inv_fs);
        float k_svf = 1.42f - 0.62f * gd_clampf(cut_cur, 0.0f, 1.0f);
        float a1 = 1.0f / (1.0f + g_svf * (g_svf + k_svf));
        float a2 = g_svf * a1;
        float a3 = g_svf * a2;

        float v3_l = dc_l - svf_l2;
        float v1_l = a1 * svf_l1 + a2 * v3_l;
        float v2_l = svf_l2 + a2 * svf_l1 + a3 * v3_l;
        svf_l1 = gd_clampf(2.0f * v1_l - svf_l1, -6.0f, 6.0f);
        svf_l2 = gd_clampf(2.0f * v2_l - svf_l2, -6.0f, 6.0f);

        float out_lf = fm_tanhf(v2_l * 1.25f) * 0.96f;
        float out_rf;
        if (stereo01 > 0.002f) {
            float v3_r = dc_r - svf_r2;
            float v1_r = a1 * svf_r1 + a2 * v3_r;
            float v2_r = svf_r2 + a2 * svf_r1 + a3 * v3_r;
            svf_r1 = gd_clampf(2.0f * v1_r - svf_r1, -6.0f, 6.0f);
            svf_r2 = gd_clampf(2.0f * v2_r - svf_r2, -6.0f, 6.0f);
            out_rf = fm_tanhf(v2_r * 1.25f) * 0.96f;
        } else {
            svf_r1 = svf_l1;
            svf_r2 = svf_l2;
            out_rf = out_lf;
        }

        float amp_cur = amp0 + d_amp * (float)i;
        float g_voice = amp_cur * vfs_scale;

        out_l[i] += out_lf * g_voice * 1.28f;
        out_r[i] += out_rf * g_voice * 1.28f;
    }

    vs->seg_pos = (seg_pos >= 0.0f && seg_pos <= 4500.0f) ? fm_flush(seg_pos) : 0.0f;
    vs->seg_len = gd_clampf(seg_len, 0.15f, 4500.0f);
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

/* 26 Diverse Curated GENDYN Presets (ALL-CAPS EN):
 * {SEGMENTS, DIST, TIME STEP, AMP STEP, BARRIER, PITCH LK, CUTOFF, STEREO W}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t GENDYN_PRESETS[N_GENDYN_PRESETS] = {
    { "ARCSINE PAD",      { 16, GD_DIST_ARCSINE,   16,  22,  92, 118,  72, 108 }, { 42, 96, 120, 92 }, 14, 0, FX(0, 44, 38, 86), PAT(5)  },
    { "BOWED WIRE",       { 15, GD_DIST_ARCSINE,   18,  34,  88, 122,  86,  64 }, { 28, 92, 114, 62 }, 18, 0, FX(0, 26, 28, 66), PAT(5)  },
    { "BREATH REED",      { 12, GD_DIST_LOGISTIC,  22,  30,  76, 120,  68,  34 }, { 14, 86, 108, 42 }, 22, 1, FX(0, 18, 22, 50), PAT(4)  },
    { "BROKEN TAPE",      { 16, GD_DIST_LOGISTIC,  58,  26,  42,  52,  58,  78 }, { 18, 92, 110, 70 }, 16, 0, FX(4, 38, 36, 74), PAT(5)  },
    { "BROWNIAN BELL",    { 14, GD_DIST_UNIFORM,   10,  46, 108, 126, 116,  72 }, {  0, 82,   8, 88 }, 28, 0, FX(0, 26, 40, 84), PAT(7)  },
    { "CAUCHY ORGAN",     { 12, GD_DIST_CAUCHY,     8,  20, 112, 127,  88,  48 }, {  2, 84, 120, 28 }, 10, 0, FX(0, 24, 16, 46), PAT(6)  },
    { "CAUCHY PERC",      {  6, GD_DIST_CAUCHY,    94, 114,  18,  44, 120,  76 }, {  0, 56,   0, 24 }, 40, 0, FX(8, 14, 24, 46), PAT(12) },
    { "CHAOTIC PLUCK",    { 10, GD_DIST_EXPONEN,   62,  82,  64, 108, 112,  56 }, {  0, 68,   0, 38 }, 36, 0, FX(2, 20, 30, 56), PAT(3)  },

    { "DRIFT LEAD",       { 12, GD_DIST_SINUS,     14,  14,  96, 124,  92,  32 }, {  2, 82, 112, 34 }, 20, 1, FX(0, 22, 28, 48), PAT(4)  },
    { "ELASTIC BRASS",    { 12, GD_DIST_SINUS,     22,  52,  94, 120,  86,  42 }, { 12, 84, 108, 36 }, 30, 0, FX(2, 18, 18, 44), PAT(6)  },
    { "ELASTIC PLUCK",    { 11, GD_DIST_SINUS,     28,  48,  98, 124, 106,  46 }, {  0, 62,   0, 30 }, 34, 0, FX(0, 18, 26, 48), PAT(3)  },
    { "ELECTRIC VIOLIN",  { 14, GD_DIST_ARCSINE,   26,  42,  84, 118,  98,  52 }, { 22, 88, 116, 48 }, 20, 1, FX(2, 22, 24, 54), PAT(4)  },
    { "FRACTAL CHIME",    { 16, GD_DIST_ARCSINE,   36,  78, 110, 118, 122,  92 }, {  0, 90,   0, 92 }, 24, 0, FX(0, 30, 42, 86), PAT(7)  },
    { "GHOST CHOIR",      { 16, GD_DIST_LOGISTIC,  28,  34,  58,  98,  64, 114 }, { 48, 96, 122, 96 }, 12, 0, FX(0, 44, 36, 88), PAT(5)  },
    { "GLASS FRACTAL",    { 16, GD_DIST_CAUCHY,    46,  92, 116, 114, 126,  84 }, {  0, 76,   0, 82 }, 32, 0, FX(0, 26, 38, 78), PAT(7)  },
    { "GLITCH BASS",      {  8, GD_DIST_CAUCHY,    76,  94,  24, 116,  54,  12 }, {  0, 66,  72, 18 }, 38, 1, FX(8,  6, 10, 18), PAT(2)  },

    { "INDUSTRIAL SWARM", { 16, GD_DIST_CAUCHY,   112, 118,  12,  24, 118, 112 }, {  4, 92, 116, 62 }, 24, 0, FX(10,28, 34, 66), PAT(13) },
    { "LOGISTIC KEYS",    { 12, GD_DIST_LOGISTIC,   4,   6, 118, 127,  84,  38 }, {  0, 74,  36, 48 }, 22, 0, FX(0, 22, 24, 52), PAT(6)  },
    { "NOISE FLUTE",      { 14, GD_DIST_UNIFORM,   64,  48,  34,  96,  76,  66 }, { 18, 88, 110, 52 }, 18, 1, FX(0, 22, 32, 66), PAT(4)  },
    { "STOCHASTIC STRING",{ 14, GD_DIST_LOGISTIC,  18,  26,  86, 122,  82,  76 }, { 30, 94, 118, 72 }, 14, 0, FX(0, 34, 24, 72), PAT(5)  },
    { "STOCHASTIC VOX",   { 14, GD_DIST_LOGISTIC,  40,  42,  68, 110,  72,  86 }, { 26, 92, 114, 68 }, 20, 0, FX(0, 32, 30, 72), PAT(5)  },
    { "SUB RUMBLE",       { 10, GD_DIST_UNIFORM,   12,  16,  92, 126,  30,   0 }, {  0, 72, 108, 22 }, 26, 1, FX(6,  4,  4, 16), PAT(2)  },
    { "SWARM PAD",        { 16, GD_DIST_SINUS,     48,  42,  64,  80,  78, 120 }, { 52, 98, 124, 96 }, 12, 0, FX(0, 46, 40, 88), PAT(5)  },
    { "TREMOR BASS",      {  8, GD_DIST_EXPONEN,   42,  58,  46, 122,  48,  10 }, {  0, 68,  86, 20 }, 34, 1, FX(6,  6,  4, 14), PAT(8)  },

    { "WATER GENDYN",     { 14, GD_DIST_EXPONEN,   44,  54,  74,  92,  84,  88 }, {  0, 76,   0, 68 }, 26, 0, FX(0, 28, 42, 82), PAT(7)  },
    { "XENAKIS LEAD",     {  7, GD_DIST_CAUCHY,    72,  88,  32,  94, 116,  36 }, {  0, 82, 112, 34 }, 26, 1, FX(6, 20, 28, 48), PAT(4)  },
};

static const char *const GENDYN_CAT[N_GENDYN_PRESETS] = {
    "PAD",    "STRING", "WIND",   "FX",     "KEYS",   "ORGAN",  "PERC",   "PLUCK",
    "LEAD",   "BRASS",  "PLUCK",  "STRING", "KEYS",   "VOCAL",  "KEYS",   "BASS",
    "FX",     "KEYS",   "WIND",   "STRING", "VOCAL",  "BASS",   "PAD",    "BASS",
    "FX",     "LEAD"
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
