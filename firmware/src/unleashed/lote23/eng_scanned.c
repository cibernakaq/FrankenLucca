/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #66 SCANNED (ENG_SCANNED, ENGI_SCANNED = 66u) — Scanned Synthesis & 2D Mass-Spring Membrane:
 *   - 4 Topologies: RING (1D closed 64-node), TORUS (8x8 periodic 2D),
 *     MEMB-2D (8x8 clamped plate), PINNED (64-node endpoint-pinned + bridge)
 *   - Unconditionally stable passive symplectic Verlet/Euler sub-rate (~441 Hz) solver
 *   - Smooth 100-sample crossfade between physics snapshots (zero sub-rate zipper noise)
 *   - Cubic Hermite (fm_hermite4) audio-rate fundamental scanner + dual stereo offset scanner
 *   - ADAA2 2x-oversampled nonlinear spring / body warmth + touch-to-pluck hook
 *
 * Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 * ENG_MEM <= 34816 B.
 */
#ifndef UNLEASHED_ENG_SCANNED_C
#define UNLEASHED_ENG_SCANNED_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "ul_v220_engines.h"

#define SCANNED_POLY  16u
#define SCANNED_NODES 64u
#define SCANNED_SUB_N 100u /* ~441 Hz physics update at 44.1 kHz */

typedef struct {
    float           pos[SCANNED_NODES];
    float           pos_prev[SCANNED_NODES];
    float           vel[SCANNED_NODES];
    float           scan_ph;
    float           scan_rot;
    float           bow_ph;
    float           rms_env;
    float           body_lp_l;
    float           body_lp_s;
    float           dc_x, dc_y;
    float           dc_xs, dc_ys;
#if !defined(__PI32V2__)
    dsp_hiir_2x_t   hiir_l;
    dsp_hiir_2x_t   hiir_dn_l;
    dsp_hiir_2x_t   hiir_s;
    dsp_hiir_2x_t   hiir_dn_s;
    fm_adaa2_t      adaa_body_l;
    fm_adaa2_t      adaa_body_s;
    fm_adaa2_t      adaa_out_l;
    fm_adaa2_t      adaa_out_s;
#else
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_s_x1, adaa_s_F1;
#endif
    uint32_t        sub_cnt;
    uint32_t        rng;
    uint8_t         topo;
    uint8_t         inited;
} scanned_vst_t;

typedef struct {
    scanned_vst_t v[SCANNED_POLY];
    float         idle_pos[SCANNED_NODES];
    float         idle_vel[SCANNED_NODES];
    uint32_t      idle_sub_cnt;
} scanned_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("SCANNED", sizeof(scanned_mem_t));
#else
_Static_assert(sizeof(scanned_mem_t) <= 34816u, "SCANNED state over ENG_MEM_PART");
#endif

static inline float scanned_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float scanned_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float scanned_wrap01(float x)
{
    x -= fm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

static inline uint32_t scanned_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x53434E44u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

/* Inject a smooth raised-cosine pluck/strike across 9 neighboring nodes */
static void scanned_pluck_nodes(float *pos, float *vel, uint32_t center_node, float amp, float width_scale, uint32_t topo)
{
    int32_t k;
    int32_t hw = (width_scale > 0.65f) ? 3 : ((width_scale > 0.30f) ? 5 : 8);
    uint32_t is_2d = (topo == SCN_TORUS || topo == SCN_MEMB2D);

    for (k = -hw; k <= hw; k++) {
        float u = (float)k / (float)(hw + 1);
        float w = 0.5f + 0.5f * fm_cosf(FM_PI * u);
        uint32_t idx;
        if (is_2d) {
            int32_t cr = (int32_t)(center_node >> 3);
            int32_t cc = (int32_t)(center_node & 7u);
            int32_t nr = cr + (k / 2);
            int32_t nc = cc + k;
            if (topo == SCN_MEMB2D && (nr < 0 || nr >= 8 || nc < 0 || nc >= 8))
                continue;
            idx = (uint32_t)(((nr & 7) << 3) | (nc & 7));
        } else {
            int32_t ni = (int32_t)center_node + k;
            if (topo == SCN_PINNED && (ni <= 0 || ni >= (int32_t)(SCANNED_NODES - 1u)))
                continue;
            idx = (uint32_t)(ni & 63);
        }
        pos[idx] = scanned_clampf(pos[idx] + amp * w * 0.48f, -1.2f, 1.2f);
        vel[idx] = scanned_clampf(vel[idx] + amp * w * 0.22f, -1.2f, 1.2f);
    }
}

/* Unconditionally stable passive symplectic Euler physics step over 64 coupled nodes */
static void scanned_physics_step(float *pos, float *vel, uint32_t topo,
                                 float stiff01, float damp01, float center01,
                                 float excite_bow, float bow_phase, float *out_energy)
{
    uint32_t i;
    float k_spr = (topo == SCN_TORUS || topo == SCN_MEMB2D)
                ? (0.010f + 0.056f * stiff01)
                : (0.018f + 0.118f * stiff01);
    float k_ctr = 0.006f + 0.088f * center01;
    float damp_mul = 1.0f - (0.0025f + 0.135f * damp01);
    float mean_p = 0.0f;
    float e_sum = 0.0f;

    /* Compute current RMS / energy for bounded virtual bow feedback */
    for (i = 0u; i < SCANNED_NODES; i++) {
        float p = pos[i], v = vel[i];
        e_sum += p * p + v * v;
    }
    float energy = fm_sqrtf(e_sum * (1.0f / (float)SCANNED_NODES));
    if (out_energy)
        *out_energy = scanned_clampf(energy * 1.35f, 0.0f, 1.0f);

    float bow_vel = 0.24f * fm_sin_turns(bow_phase);
    float bow_gain = (excite_bow > 0.01f) ? (excite_bow * 0.085f / (1.0f + 2.4f * energy)) : 0.0f;

    for (i = 0u; i < SCANNED_NODES; i++) {
        float p_c = pos[i];
        float f_spr = 0.0f;

        if (topo == SCN_TORUS) {
            uint32_t r = i >> 3, c = i & 7u;
            float up = pos[((r + 7u) & 7u) * 8u + c];
            float dn = pos[((r + 1u) & 7u) * 8u + c];
            float lf = pos[r * 8u + ((c + 7u) & 7u)];
            float rt = pos[r * 8u + ((c + 1u) & 7u)];
            f_spr = k_spr * ((up + dn + lf + rt) - 4.0f * p_c);
        } else if (topo == SCN_MEMB2D) {
            uint32_t r = i >> 3, c = i & 7u;
            float up = (r > 0u) ? pos[(r - 1u) * 8u + c] : 0.0f;
            float dn = (r < 7u) ? pos[(r + 1u) * 8u + c] : 0.0f;
            float lf = (c > 0u) ? pos[r * 8u + (c - 1u)] : 0.0f;
            float rt = (c < 7u) ? pos[r * 8u + (c + 1u)] : 0.0f;
            f_spr = k_spr * ((up + dn + lf + rt) - 4.0f * p_c);
        } else if (topo == SCN_PINNED) {
            if (i == 0u || i == SCANNED_NODES - 1u) {
                vel[i] = 0.0f;
                continue;
            }
            float lf = pos[i - 1u];
            float rt = pos[i + 1u];
            float br = pos[SCANNED_NODES - 1u - i];
            f_spr = k_spr * ((lf + rt) - 2.0f * p_c) + 0.015f * stiff01 * (br - p_c);
        } else {
            /* SCN_RING */
            float lf = pos[(i + SCANNED_NODES - 1u) & 63u];
            float rt = pos[(i + 1u) & 63u];
            f_spr = k_spr * ((lf + rt) - 2.0f * p_c);
        }

        /* Weak cubic stiffening (soft Duffing restoring term, passive) */
        float f_ctr = -k_ctr * p_c * (1.0f + 0.25f * p_c * p_c);
        float f_bow = 0.0f;
        if (bow_gain > 0.0f && i >= 10u && i <= 26u) {
            float dv = bow_vel - vel[i];
            f_bow = bow_gain * fm_tanhf(dv * 3.0f);
        }

        float v_next = (vel[i] + f_spr + f_ctr + f_bow) * damp_mul;
        vel[i] = scanned_clampf(scanned_flushf(v_next), -1.5f, 1.5f);
    }

    for (i = 0u; i < SCANNED_NODES; i++) {
        if (topo == SCN_PINNED && (i == 0u || i == SCANNED_NODES - 1u)) {
            pos[i] = 0.0f;
            continue;
        }
        float p_next = pos[i] + vel[i];
        pos[i] = scanned_clampf(scanned_flushf(p_next), -1.5f, 1.5f);
        mean_p += pos[i];
    }

    /* Keep zero DC spatial offset on unpinned periodic topologies */
    if (topo == SCN_RING || topo == SCN_TORUS) {
        mean_p *= (1.0f / (float)SCANNED_NODES);
        for (i = 0u; i < SCANNED_NODES; i++)
            pos[i] = scanned_clampf(pos[i] - mean_p, -1.5f, 1.5f);
    }
}

/* Sample 64-node membrane at phase u in [0, 1) with Cubic Hermite + crossfaded physics snapshot.
 * For 2D 8x8 topologies (TORUS/MEMB2D), trace a smooth closed Lissajous orbit with bilinear
 * interpolation so the scanner never jumps across row boundaries 8x/cycle. */
static inline float scanned_sample_hermite(const float *p0, const float *p1, float alpha, float u, uint32_t topo)
{
    if (topo == SCN_TORUS || topo == SCN_MEMB2D) {
        float uu = scanned_wrap01(u);
        float rx = 3.5f + 2.8f * fm_sin_turns(uu + 0.25f);
        float ry = 3.5f + 2.8f * fm_sin_turns(uu);
        if (topo == SCN_MEMB2D) {
            rx = scanned_clampf(rx, 0.25f, 6.75f);
            ry = scanned_clampf(ry, 0.25f, 6.75f);
        } else {
            if (rx < 0.0f) rx += 8.0f;
            if (ry < 0.0f) ry += 8.0f;
        }
        uint32_t x0 = (uint32_t)rx & 7u;
        uint32_t y0 = (uint32_t)ry & 7u;
        uint32_t x1 = (topo == SCN_MEMB2D) ? (x0 < 7u ? x0 + 1u : 7u) : ((x0 + 1u) & 7u);
        uint32_t y1 = (topo == SCN_MEMB2D) ? (y0 < 7u ? y0 + 1u : 7u) : ((y0 + 1u) & 7u);
        float fx = rx - (float)(uint32_t)rx;
        float fy = ry - (float)(uint32_t)ry;
        uint32_t i00 = (y0 << 3) | x0;
        uint32_t i10 = (y0 << 3) | x1;
        uint32_t i01 = (y1 << 3) | x0;
        uint32_t i11 = (y1 << 3) | x1;
        float v00 = p0[i00] + (p1[i00] - p0[i00]) * alpha;
        float v10 = p0[i10] + (p1[i10] - p0[i10]) * alpha;
        float v01 = p0[i01] + (p1[i01] - p0[i01]) * alpha;
        float v11 = p0[i11] + (p1[i11] - p0[i11]) * alpha;
        float vx0 = v00 + (v10 - v00) * fx;
        float vx1 = v01 + (v11 - v01) * fx;
        return vx0 + (vx1 - vx0) * fy;
    }

    float pos_f = scanned_wrap01(u) * (float)SCANNED_NODES;
    uint32_t idx1 = (uint32_t)pos_f & 63u;
    float frac = pos_f - (float)(uint32_t)pos_f;
    uint32_t idx0, idx2, idx3;

    if (topo == SCN_PINNED) {
        idx0 = idx1 > 0u ? (idx1 - 1u) : 0u;
        idx2 = idx1 < 63u ? (idx1 + 1u) : 63u;
        idx3 = idx2 < 63u ? (idx2 + 1u) : 63u;
    } else {
        idx0 = (idx1 + 63u) & 63u;
        idx2 = (idx1 + 1u) & 63u;
        idx3 = (idx1 + 2u) & 63u;
    }

    float y0 = p0[idx0] + (p1[idx0] - p0[idx0]) * alpha;
    float y1 = p0[idx1] + (p1[idx1] - p0[idx1]) * alpha;
    float y2 = p0[idx2] + (p1[idx2] - p0[idx2]) * alpha;
    float y3 = p0[idx3] + (p1[idx3] - p0[idx3]) * alpha;
    return fm_hermite4(frac, y0, y1, y2, y3);
}

static void scanned_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    scanned_mem_t *sm = (scanned_mem_t *)ENG_MEM(p);
    scanned_vst_t *vs;
    uint32_t topo, i;
    float exc01;

    if (vi >= SCANNED_POLY)
        return;
    vs = &sm->v[vi];
    memset(vs, 0, sizeof *vs);

    topo = (uint32_t)clamp(t->p[P_E0], 0, SCN_TOPO_N - 1);
    exc01 = (float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f);

    vs->rng = (v->age * 2654435761u) ^ ((p + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x53434E31u;
    vs->topo = (uint8_t)topo;
    vs->scan_ph = 0.0f;
    vs->scan_rot = 0.0f;
    vs->bow_ph = 0.0f;
    vs->rms_env = 0.35f;
    vs->sub_cnt = 0u;

    /* Diversified initial mass profile based on topology + STIFF/EXCITE/CENTER */
    {
        float stiff01 = (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f);
        float ctr01   = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
        float h1 = (topo == SCN_MEMB2D) ? 0.35f : 0.48f;
        float h2 = (0.12f + 0.34f * exc01) * ((topo == SCN_TORUS) ? -1.0f : 1.0f);
        float h3 = (0.04f + 0.28f * stiff01);
        float h4 = 0.20f * ctr01;
        for (i = 0u; i < SCANNED_NODES; i++) {
            float u = (float)i * (1.0f / (float)SCANNED_NODES);
            float base = fm_sin_turns(u) * h1
                       + fm_sin_turns(u * (2.0f + (float)(topo & 1u))) * h2
                       + fm_sin_turns(u * (3.0f + 2.0f * (float)(ctr01 > 0.5f))) * h3
                       + fm_sin_turns(u * 5.0f) * h4;
            if (topo == SCN_PINNED && (i == 0u || i == SCANNED_NODES - 1u))
                base = 0.0f;
            vs->pos[i] = scanned_clampf(base, -1.2f, 1.2f);
            vs->pos_prev[i] = vs->pos[i];
            vs->vel[i] = 0.05f * fm_sin_turns(u * (1.0f + 3.0f * exc01));
        }
    }
    /* Localized pluck/mallet impulse */
    scanned_pluck_nodes(vs->pos, vs->vel, (16u + (vi * 7u)) & 63u, 0.55f + 0.45f * exc01, exc01, topo);
    for (i = 0u; i < SCANNED_NODES; i++)
        vs->pos_prev[i] = vs->pos[i];

#if !defined(__PI32V2__)
    dsp_hiir_2x_init(&vs->hiir_l);
    dsp_hiir_2x_init(&vs->hiir_dn_l);
    dsp_hiir_2x_init(&vs->hiir_s);
    dsp_hiir_2x_init(&vs->hiir_dn_s);
    fm_adaa2_init(&vs->adaa_body_l);
    fm_adaa2_init(&vs->adaa_body_s);
    fm_adaa2_init(&vs->adaa_out_l);
    fm_adaa2_init(&vs->adaa_out_s);
#endif
    vs->inited = 1u;

    if (vi == 0u) {
        for (i = 0u; i < SCANNED_NODES; i++)
            ul_scanned_vis[p].node_pos[i] = vs->pos[i];
        ul_scanned_vis[p].topo = (uint8_t)topo;
        ul_scanned_vis[p].active = 1u;
    }
}

static void scanned_block(track_t *t)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    scanned_mem_t *sm = (scanned_mem_t *)ENG_MEM(ti);
    ul_scanned_vis_t *sv = &ul_scanned_vis[ti];
    uint32_t topo = (uint32_t)clamp(t->p[P_E0], 0, SCN_TOPO_N - 1);
    float stiff01  = (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f);
    float damp01   = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
    float center01 = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    uint32_t i, any_active = 0u;

    for (i = 0u; i < SCANNED_POLY && i < NVOICE; i++) {
        if (t->v[i].active) {
            any_active = 1u;
            break;
        }
    }

    if (sv->touch_req) {
        float amp = (float)sv->touch_amp * (1.0f / 127.0f);
        if (any_active) {
            for (i = 0u; i < SCANNED_POLY && i < NVOICE; i++) {
                if (t->v[i].active && sm->v[i].inited) {
                    scanned_pluck_nodes(sm->v[i].pos, sm->v[i].vel, sv->touch_node, amp, 0.7f, topo);
                }
            }
        } else {
            scanned_pluck_nodes(sm->idle_pos, sm->idle_vel, sv->touch_node, amp, 0.7f, topo);
        }
        sv->touch_req = 0u;
    }

    /* Keep visual membrane responsive even when no voices are currently active */
    if (!any_active) {
        float energy = 0.0f;
        sm->idle_sub_cnt += CTL;
        if (sm->idle_sub_cnt >= SCANNED_SUB_N) {
            sm->idle_sub_cnt -= SCANNED_SUB_N;
            scanned_physics_step(sm->idle_pos, sm->idle_vel, topo, stiff01, damp01, center01, 0.0f, 0.0f, &energy);
            for (i = 0u; i < SCANNED_NODES; i++)
                sv->node_pos[i] = sm->idle_pos[i];
            sv->energy = energy;
            sv->topo = (uint8_t)topo;
        }
    }
}

static void scanned_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    scanned_mem_t *sm = (scanned_mem_t *)ENG_MEM(ti);
    scanned_vst_t *vs;
    const int16_t *p = t->p;
    int32_t *vside = ul_voice_side_ptr();

    if (vi >= SCANNED_POLY || n == 0u || n > CTL)
        return;
    vs = &sm->v[vi];
    if (!vs->inited)
        scanned_note_on(t, v);

    uint32_t topo   = (uint32_t)clamp(p[P_E0], 0, SCN_TOPO_N - 1);
    float stiff01   = scanned_clampf(((float)p[P_E1] + (m ? (float)(m->shape - (64 << 8)) * (0.4f / 256.0f) : 0.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);
    float damp01    = (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f);
    float excite01  = (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f);
    float scan01    = (float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f);
    float center01  = (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f);
    float spread01  = (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f);
    float body01    = (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f);

    uint32_t base_inc = (m && m->inc) ? m->inc : 1u;
    float fine_mul = m ? (1.0f + (float)m->fine * (1.0f / 4096.0f)) : 1.0f;
    float dt = scanned_clampf((float)base_inc * (1.0f / 4294967296.0f) * fine_mul, 1e-5f, 0.38f);

    /* Virtual continuous bow/sustain active when EXCITE > 0.35 and gate held */
    float bow_amt = (v->gate && excite01 > 0.35f) ? ((excite01 - 0.35f) * (1.0f / 0.65f)) : 0.0f;
    float rot_inc = (0.04f + 1.85f * scan01) * (1.0f / (float)FS);
    float bow_inc = (1.5f + 6.5f * scan01) * ((float)SCANNED_SUB_N / (float)FS);
    float drv_gain = 1.0f + 2.8f * body01;
    float drv_comp = 1.0f / (1.0f + 0.45f * body01);
    float lp_c = 0.06f + 0.14f * body01;
    int has_stereo = (spread01 > 0.01f);
    float st_off = 0.36f * spread01;

    float scan_ph = vs->scan_ph;
    float scan_rot = vs->scan_rot;
    float rms_env = vs->rms_env;
    float body_lp_l = vs->body_lp_l;
    float body_lp_s = vs->body_lp_s;
    float dc_x = vs->dc_x, dc_y = vs->dc_y;
    float dc_xs = vs->dc_xs, dc_ys = vs->dc_ys;
    float vis_energy = 0.0f;
    uint32_t i, k;

    for (i = 0u; i < n; i++) {
        vs->sub_cnt++;
        if (vs->sub_cnt >= SCANNED_SUB_N) {
            vs->sub_cnt = 0u;
            for (k = 0u; k < SCANNED_NODES; k++)
                vs->pos_prev[k] = vs->pos[k];
            vs->bow_ph = scanned_wrap01(vs->bow_ph + bow_inc);
            scanned_physics_step(vs->pos, vs->vel, topo, stiff01, damp01, center01,
                                 bow_amt, vs->bow_ph, &vis_energy);
        }

        float alpha = (float)vs->sub_cnt * (1.0f / (float)SCANNED_SUB_N);
        float warp = 0.16f * scan01 * fm_sin_turns(scan_ph + scan_rot);
        float u_l = scanned_wrap01(scan_ph + warp + scan_rot * 0.25f);
        float u_r = scanned_wrap01(u_l + st_off);

        float s_l = scanned_sample_hermite(vs->pos_prev, vs->pos, alpha, u_l, topo);
        float s_r = has_stereo ? scanned_sample_hermite(vs->pos_prev, vs->pos, alpha, u_r, topo) : s_l;

        scan_ph = scanned_wrap01(scan_ph + dt);
        scan_rot = scanned_wrap01(scan_rot + rot_inc);

        /* Smooth RMS normalization so quiet damped tails and bowed sustains stay balanced */
        float inst_e = s_l * s_l;
        rms_env += 0.0025f * (inst_e - rms_env);
        float norm_g = 0.36f / (0.18f + fm_sqrtf(rms_env > 1e-6f ? rms_env : 1e-6f));
        norm_g = scanned_clampf(norm_g, 0.55f, 2.25f);

        float mid_in  = (has_stereo ? 0.5f * (s_l + s_r) : s_l) * norm_g;
        float side_in = (has_stereo ? 0.5f * (s_r - s_l) : 0.0f) * norm_g;

        /* Body resonance low-mid warmth + 2x ADAA2 saturation */
        body_lp_l += lp_c * (mid_in - body_lp_l);
        float mid_b = mid_in + 0.35f * body01 * body_lp_l;
#if !defined(__PI32V2__)
        float u0, u1, d0, d1;
        dsp_hiir_2x_up(&vs->hiir_l, mid_b, &u0, &u1);
        d0 = fm_tanh_adaa2(u0 * drv_gain, &vs->adaa_body_l) * drv_comp;
        d1 = fm_tanh_adaa2(u1 * drv_gain, &vs->adaa_body_l) * drv_comp;
        float mid_drv = dsp_hiir_2x_down(&vs->hiir_dn_l, d0, d1);
        float mid_dc = mid_drv - dc_x + 0.9965f * dc_y;
        dc_x = mid_drv; dc_y = mid_dc;
        float y_mid = fm_tanh_adaa2(mid_dc * 1.20f, &vs->adaa_out_l);
#else
        float mid_drv = fm_tanh_adaa1(mid_b * drv_gain, &vs->adaa_l_x1, &vs->adaa_l_F1) * drv_comp;
        float mid_dc = mid_drv - dc_x + 0.9965f * dc_y;
        dc_x = mid_drv; dc_y = mid_dc;
        float y_mid = fm_tanhf(mid_dc * 1.20f);
#endif
        out[i] += voice_amp((int32_t)(y_mid * 43500.0f), m, i);

        if (has_stereo) {
            body_lp_s += lp_c * (side_in - body_lp_s);
            float side_b = side_in + 0.35f * body01 * body_lp_s;
#if !defined(__PI32V2__)
            float su0, su1, sd0, sd1;
            dsp_hiir_2x_up(&vs->hiir_s, side_b, &su0, &su1);
            sd0 = fm_tanh_adaa2(su0 * drv_gain, &vs->adaa_body_s) * drv_comp;
            sd1 = fm_tanh_adaa2(su1 * drv_gain, &vs->adaa_body_s) * drv_comp;
            float side_drv = dsp_hiir_2x_down(&vs->hiir_dn_s, sd0, sd1);
            float side_dc = side_drv - dc_xs + 0.9965f * dc_ys;
            dc_xs = side_drv; dc_ys = side_dc;
            float y_side = fm_tanh_adaa2(side_dc * 1.20f, &vs->adaa_out_s);
#else
            float side_drv = fm_tanh_adaa1(side_b * drv_gain, &vs->adaa_s_x1, &vs->adaa_s_F1) * drv_comp;
            float side_dc = side_drv - dc_xs + 0.9965f * dc_ys;
            dc_xs = side_drv; dc_ys = side_dc;
            float y_side = fm_tanhf(side_dc * 1.20f);
#endif
            vside[i] = voice_amp((int32_t)(y_side * 43500.0f), m, i);
        }
    }

    if (has_stereo)
        ul_voice_side_commit();

    vs->scan_ph   = scan_ph;
    vs->scan_rot  = scan_rot;
    vs->rms_env   = scanned_flushf(rms_env);
    vs->body_lp_l = scanned_flushf(body_lp_l);
    vs->body_lp_s = scanned_flushf(body_lp_s);
    vs->dc_x      = scanned_flushf(dc_x);
    vs->dc_y      = scanned_flushf(dc_y);
    vs->dc_xs     = scanned_flushf(dc_xs);
    vs->dc_ys     = scanned_flushf(dc_ys);

    if (vi == 0u) {
        ul_scanned_vis_t *sv = &ul_scanned_vis[ti];
        for (k = 0u; k < SCANNED_NODES; k++)
            sv->node_pos[k] = vs->pos[k];
        sv->scan_phase01 = scan_ph;
        sv->scan_phase_r01 = scanned_wrap01(scan_ph + st_off);
        sv->energy = vis_energy > 0.0f ? vis_energy : scanned_clampf(fm_sqrtf(rms_env) * 1.8f, 0.0f, 1.0f);
        sv->topo = (uint8_t)topo;
        sv->active = 1u;
    }
}

/* 24 Curated, Level-Matched Factory Presets (ZERO "INIT"):
 * {TOPO, STIFF, DAMP, EXCITE, SCAN-SPD, CENTER, SPREAD, BODY}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t SCANNED_PRESETS[N_SCANNED_PRESETS] = {
    { "ELASTIC BASS", { SCN_RING,   48, 42, 46, 36, 38, 22, 68 }, {  0, 74,  96, 30 }, 28, 1, FX(6, 12,  0, 18), PAT(2)  },
    { "SCANNED MEMBRANE",  { SCN_MEMB2D, 66, 34, 72, 58, 52, 64, 48 }, {  4, 86, 108, 58 }, 18, 0, FX(0, 32, 28, 66), PAT(5)  },
    { "BOWED TORUS",  { SCN_TORUS,  56, 26, 94, 48, 44, 76, 42 }, { 28, 94, 120, 78 }, 14, 0, FX(0, 42, 34, 76), PAT(5)  },
    { "LIVING BELL",  { SCN_MEMB2D, 96, 16, 36, 62, 78, 58, 24 }, {  0, 96,  42, 74 }, 16, 0, FX(0, 26, 38, 72), PAT(7)  },
    { "LIQUID STRING",  { SCN_PINNED, 72, 24, 88, 64, 42, 62, 36 }, { 22, 92, 118, 72 }, 14, 0, FX(0, 38, 30, 68), PAT(5)  },
    { "PLUCKED SKIN", { SCN_MEMB2D, 54, 58, 32, 28, 48, 38, 54 }, {  0, 72,  36, 44 }, 24, 0, FX(0, 18, 24, 46), PAT(3)  },
    { "CYMATICS PAD", { SCN_TORUS,  44, 20, 98, 76, 34, 88, 38 }, { 44, 96, 122, 86 }, 12, 0, FX(0, 46, 40, 82), PAT(5)  },
    { "SPRING PLATE", { SCN_MEMB2D, 86, 22, 68, 84, 62, 72, 52 }, {  2, 88,  98, 64 }, 20, 0, FX(4, 28, 36, 70), PAT(6)  },

    { "GLASS RIBBON", { SCN_PINNED, 88, 18, 82, 74, 68, 66, 18 }, { 14, 92, 114, 68 }, 16, 0, FX(0, 34, 34, 72), PAT(7)  },
    { "RUBBER SUB",   { SCN_RING,   32, 64, 38, 22, 28, 16, 78 }, {  0, 70, 108, 26 }, 30, 1, FX(8,  8,  0, 14), PAT(2)  },
    { "KOTO MESH",    { SCN_PINNED, 78, 46, 28, 42, 56, 44, 46 }, {  0, 76,  38, 48 }, 22, 0, FX(0, 22, 32, 56), PAT(3)  },
    { "SOLAR WIND",   { SCN_RING,   38, 22, 92, 96, 26, 94, 34 }, { 42, 96, 120, 88 }, 10, 0, FX(0, 44, 44, 84), PAT(5)  },
    { "RESO DRUM",    { SCN_MEMB2D, 62, 72, 24, 18, 64, 28, 62 }, {  0, 66,   0, 36 }, 28, 1, FX(4, 10, 18, 36), PAT(12) },
    { "TENSION LEAD", { SCN_RING,   82, 30, 84, 68, 58, 42, 64 }, {  2, 82, 110, 42 }, 24, 1, FX(6, 20, 26, 44), PAT(4)  },
    { "ORBIT ORGAN",  { SCN_TORUS,  64, 28, 86, 52, 54, 68, 44 }, {  4, 86, 116, 48 }, 16, 0, FX(0, 36, 24, 54), PAT(6)  },
    { "AQUA HARP",    { SCN_RING,   74, 38, 34, 54, 46, 56, 28 }, {  0, 84,  44, 62 }, 18, 0, FX(0, 28, 38, 68), PAT(7)  },

    { "SYNTH CELLO",  { SCN_PINNED, 58, 28, 90, 38, 40, 48, 56 }, { 24, 92, 116, 62 }, 14, 0, FX(0, 30, 22, 58), PAT(5)  },
    { "DARK GONG",    { SCN_TORUS,  92, 14, 42, 78, 72, 74, 62 }, {  2, 98,  52, 84 }, 20, 0, FX(4, 24, 40, 78), PAT(8)  },
    { "CELLULAR",     { SCN_TORUS,  76, 36, 76, 92, 66, 82, 48 }, { 12, 88, 106, 60 }, 18, 0, FX(0, 36, 34, 68), PAT(13) },
    { "PLUCK CLAV",   { SCN_PINNED, 84, 54, 26, 34, 62, 32, 58 }, {  0, 74,  46, 38 }, 26, 0, FX(4, 18, 20, 38), PAT(6)  },
    { "AIRY CHOIR",   { SCN_RING,   46, 24, 96, 44, 32, 86, 26 }, { 36, 94, 120, 82 }, 12, 0, FX(0, 44, 36, 78), PAT(5)  },
    { "METAL BOW",    { SCN_MEMB2D, 94, 20, 92, 62, 74, 64, 54 }, { 18, 92, 114, 72 }, 18, 0, FX(2, 32, 34, 70), PAT(4)  },
    { "PINNED ZITHER", { SCN_PINNED, 68, 44, 30, 48, 50, 52, 38 }, {  0, 80,  40, 52 }, 20, 0, FX(0, 24, 30, 58), PAT(3)  },
    { "VORTEX BASS",  { SCN_TORUS,  52, 48, 72, 86, 44, 38, 76 }, {  0, 74, 108, 28 }, 32, 1, FX(8, 16, 18, 24), PAT(1)  },
};

static const engine_t ENG_SCANNED = {
    .name       = "SCANNED",
    .page_title = { "SCANNED", "MEMBRANE" },
    .edit = {
        { "TOPO",     F_ENUM, 0, SCN_TOPO_N - 1,  0, N_SCANNED_TOPO, 0 },
        { "STIFF",    F_PCT,  0, 127,            58, 0,              0 },
        { "DAMP",     F_PCT,  0, 127,            36, 0,              0 },
        { "EXCITE",   F_PCT,  0, 127,            64, 0,              0 },
        { "SCAN-SPD", F_PCT,  0, 127,            48, 0,              0 },
        { "CENTER",   F_PCT,  0, 127,            44, 0,              0 },
        { "SPREAD",   F_PCT,  0, 127,            48, 0,              0 },
        { "BODY",     F_PCT,  0, 127,            40, 0,              0 },
    },
    .presets  = SCANNED_PRESETS,
    .npresets = NELEM(SCANNED_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E4 },
    .poly     = SCANNED_POLY,
    .mem      = (uint16_t)sizeof(scanned_mem_t),
    .keep     = 0u,
    .note_on  = scanned_note_on,
    .render   = scanned_render,
    .block    = scanned_block,
};

#endif /* UNLEASHED_ENG_SCANNED_C */
