/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #66 SCANNED
 * Scanned Synthesis & 2D Mass-Spring Membrane:
 *   - 4 Topologies: RING (1D closed 64-node), TORUS (8x8 periodic 2D),
 *     MEMB-2D (8x8 clamped plate), PINNED (64-node endpoint-pinned + bridge)
 *   - Unconditionally stable passive symplectic Euler sub-rate (~441 Hz) solver
 *   - Smooth 100-sample crossfade between physics snapshots
 *   - Cubic Hermite (1D) / Lissajous bilinear (2D) stereo offset scanner
 *   - 2x-oversampled HIIR + ADAA2 cubic soft-clip body/output stages (ADAA1 on __PI32V2__)
 * Zero dependency on core.h, dsp_float.h, or any GPL shell; zero mutable static globals. */
#ifndef FL_ORIG_SCANNED_KERNEL_H
#define FL_ORIG_SCANNED_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_SCANNED_NODES 64u
#define FL_SCANNED_SUB_N 100u /* ~441 Hz physics update at 44.1 kHz */

enum {
    FL_SCN_RING = 0,
    FL_SCN_TORUS,
    FL_SCN_MEMB2D,
    FL_SCN_PINNED,
    FL_SCN_TOPO_N
};

typedef struct {
    float         pos[FL_SCANNED_NODES];
    float         pos_prev[FL_SCANNED_NODES];
    float         vel[FL_SCANNED_NODES];
    float         scan_ph;
    float         scan_rot;
    float         bow_ph;
    float         rms_env;
    float         body_lp_l;
    float         body_lp_s;
    float         dc_x, dc_y;
    float         dc_xs, dc_ys;
#if !defined(__PI32V2__)
    flm_hiir_2x_t hiir_l;
    flm_hiir_2x_t hiir_dn_l;
    flm_hiir_2x_t hiir_s;
    flm_hiir_2x_t hiir_dn_s;
    flm_adaa2_t   adaa_body_l;
    flm_adaa2_t   adaa_body_s;
    flm_adaa2_t   adaa_out_l;
    flm_adaa2_t   adaa_out_s;
#else
    float         adaa_l_x1, adaa_l_F1;
    float         adaa_s_x1, adaa_s_F1;
#endif
    uint32_t      sub_cnt;
    uint32_t      rng;
    uint8_t       topo;
    uint8_t       inited;
} fl_scanned_vst_t;

typedef struct {
    float   node_pos[FL_SCANNED_NODES];
    float   scan_phase01;
    float   scan_phase_r01;
    float   energy;
    uint8_t topo;
    uint8_t active;
} fl_scanned_vis_out_t;

static inline float fl_scanned_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return flm_flush(x);
}

static inline float fl_scanned_wrap01(float x)
{
    x -= flm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

/* Inject a smooth raised-cosine pluck/strike across neighboring nodes */
static inline void fl_scanned_pluck_nodes(float *pos, float *vel, uint32_t center_node,
                                          float amp, float width_scale, uint32_t topo)
{
    int32_t k;
    int32_t hw = (width_scale > 0.65f) ? 3 : ((width_scale > 0.30f) ? 5 : 8);
    uint32_t is_2d = (topo == FL_SCN_TORUS || topo == FL_SCN_MEMB2D);

    if (!pos || !vel)
        return;

    for (k = -hw; k <= hw; k++) {
        float u = (float)k / (float)(hw + 1);
        float w = 0.5f + 0.5f * flm_cosf(FLM_PI * u);
        uint32_t idx;
        if (is_2d) {
            int32_t cr = (int32_t)(center_node >> 3);
            int32_t cc = (int32_t)(center_node & 7u);
            int32_t nr = cr + (k / 2);
            int32_t nc = cc + k;
            if (topo == FL_SCN_MEMB2D && (nr < 0 || nr >= 8 || nc < 0 || nc >= 8))
                continue;
            idx = (uint32_t)(((nr & 7) << 3) | (nc & 7));
        } else {
            int32_t ni = (int32_t)center_node + k;
            if (topo == FL_SCN_PINNED && (ni <= 0 || ni >= (int32_t)(FL_SCANNED_NODES - 1u)))
                continue;
            idx = (uint32_t)(ni & 63);
        }
        pos[idx] = flm_clampf(pos[idx] + amp * w * 0.48f, -1.2f, 1.2f);
        vel[idx] = flm_clampf(vel[idx] + amp * w * 0.22f, -1.2f, 1.2f);
    }
}

/* Unconditionally stable passive symplectic Euler physics step over 64 coupled nodes */
static inline void fl_scanned_physics_step(float *pos, float *vel, uint32_t topo,
                                           float stiff01, float damp01, float center01,
                                           float excite_bow, float bow_phase, float *out_energy)
{
    uint32_t i;
    float k_spr = (topo == FL_SCN_TORUS || topo == FL_SCN_MEMB2D)
                ? (0.010f + 0.056f * stiff01)
                : (0.018f + 0.118f * stiff01);
    float k_ctr = 0.006f + 0.088f * center01;
    float damp_mul = 1.0f - (0.0025f + 0.135f * damp01);
    float mean_p = 0.0f;
    float e_sum = 0.0f;

    /* Compute current RMS / energy for bounded virtual bow feedback */
    for (i = 0u; i < FL_SCANNED_NODES; i++) {
        float pv = pos[i], vv = vel[i];
        e_sum += pv * pv + vv * vv;
    }
    float energy = flm_sqrtf(e_sum * (1.0f / (float)FL_SCANNED_NODES));
    if (out_energy)
        *out_energy = flm_clampf(energy * 1.35f, 0.0f, 1.0f);

    float bow_vel = 0.24f * flm_sin_turns(bow_phase);
    float bow_gain = (excite_bow > 0.01f) ? (excite_bow * 0.085f / (1.0f + 2.4f * energy)) : 0.0f;

    for (i = 0u; i < FL_SCANNED_NODES; i++) {
        float p_c = pos[i];
        float f_spr = 0.0f;

        if (topo == FL_SCN_TORUS) {
            uint32_t r = i >> 3, c = i & 7u;
            float up = pos[((r + 7u) & 7u) * 8u + c];
            float dn = pos[((r + 1u) & 7u) * 8u + c];
            float lf = pos[r * 8u + ((c + 7u) & 7u)];
            float rt = pos[r * 8u + ((c + 1u) & 7u)];
            f_spr = k_spr * ((up + dn + lf + rt) - 4.0f * p_c);
        } else if (topo == FL_SCN_MEMB2D) {
            uint32_t r = i >> 3, c = i & 7u;
            float up = (r > 0u) ? pos[(r - 1u) * 8u + c] : 0.0f;
            float dn = (r < 7u) ? pos[(r + 1u) * 8u + c] : 0.0f;
            float lf = (c > 0u) ? pos[r * 8u + (c - 1u)] : 0.0f;
            float rt = (c < 7u) ? pos[r * 8u + (c + 1u)] : 0.0f;
            f_spr = k_spr * ((up + dn + lf + rt) - 4.0f * p_c);
        } else if (topo == FL_SCN_PINNED) {
            if (i == 0u || i == FL_SCANNED_NODES - 1u) {
                vel[i] = 0.0f;
                continue;
            }
            float lf = pos[i - 1u];
            float rt = pos[i + 1u];
            float br = pos[FL_SCANNED_NODES - 1u - i];
            f_spr = k_spr * ((lf + rt) - 2.0f * p_c) + 0.015f * stiff01 * (br - p_c);
        } else {
            /* FL_SCN_RING */
            float lf = pos[(i + FL_SCANNED_NODES - 1u) & 63u];
            float rt = pos[(i + 1u) & 63u];
            f_spr = k_spr * ((lf + rt) - 2.0f * p_c);
        }

        /* Weak cubic stiffening (soft Duffing restoring term, passive) */
        float f_ctr = -k_ctr * p_c * (1.0f + 0.25f * p_c * p_c);
        float f_bow = 0.0f;
        if (bow_gain > 0.0f && i >= 10u && i <= 26u) {
            float dv = bow_vel - vel[i];
            f_bow = bow_gain * flm_tanhf(dv * 3.0f);
        }

        float v_next = (vel[i] + f_spr + f_ctr + f_bow) * damp_mul;
        vel[i] = flm_clampf(fl_scanned_flushf(v_next), -1.5f, 1.5f);
    }

    for (i = 0u; i < FL_SCANNED_NODES; i++) {
        if (topo == FL_SCN_PINNED && (i == 0u || i == FL_SCANNED_NODES - 1u)) {
            pos[i] = 0.0f;
            continue;
        }
        float p_next = pos[i] + vel[i];
        pos[i] = flm_clampf(fl_scanned_flushf(p_next), -1.5f, 1.5f);
        mean_p += pos[i];
    }

    /* Keep zero DC spatial offset on unpinned periodic topologies */
    if (topo == FL_SCN_RING || topo == FL_SCN_TORUS) {
        mean_p *= (1.0f / (float)FL_SCANNED_NODES);
        for (i = 0u; i < FL_SCANNED_NODES; i++)
            pos[i] = flm_clampf(pos[i] - mean_p, -1.5f, 1.5f);
    }
}

/* Sample 64-node membrane at phase u in [0, 1) with Cubic Hermite + crossfaded physics snapshot.
 * For 2D 8x8 topologies (TORUS/MEMB2D), trace a smooth closed Lissajous orbit with bilinear
 * interpolation so the scanner never jumps across row boundaries 8x/cycle. */
static inline float fl_scanned_sample_hermite(const float *p0, const float *p1,
                                              float alpha, float u, uint32_t topo)
{
    if (topo == FL_SCN_TORUS || topo == FL_SCN_MEMB2D) {
        float uu = fl_scanned_wrap01(u);
        float rx = 3.5f + 2.8f * flm_sin_turns(uu + 0.25f);
        float ry = 3.5f + 2.8f * flm_sin_turns(uu);
        if (topo == FL_SCN_MEMB2D) {
            rx = flm_clampf(rx, 0.25f, 6.75f);
            ry = flm_clampf(ry, 0.25f, 6.75f);
        } else {
            if (rx < 0.0f) rx += 8.0f;
            if (ry < 0.0f) ry += 8.0f;
        }
        uint32_t x0 = (uint32_t)rx & 7u;
        uint32_t y0 = (uint32_t)ry & 7u;
        uint32_t x1 = (topo == FL_SCN_MEMB2D) ? (x0 < 7u ? x0 + 1u : 7u) : ((x0 + 1u) & 7u);
        uint32_t y1 = (topo == FL_SCN_MEMB2D) ? (y0 < 7u ? y0 + 1u : 7u) : ((y0 + 1u) & 7u);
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

    float pos_f = fl_scanned_wrap01(u) * (float)FL_SCANNED_NODES;
    uint32_t idx1 = (uint32_t)pos_f & 63u;
    float frac = pos_f - (float)(uint32_t)pos_f;
    uint32_t idx0, idx2, idx3;

    if (topo == FL_SCN_PINNED) {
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
    return flm_hermite4(frac, y0, y1, y2, y3);
}

static inline void fl_scanned_note_on(fl_scanned_vst_t *vs, const int16_t p[8],
                                      uint32_t voice_idx, uint32_t seed,
                                      fl_scanned_vis_out_t *vis)
{
    uint32_t topo, i;
    float exc01, stiff01, ctr01;

    if (!vs || !p)
        return;

    memset(vs, 0, sizeof *vs);
    topo = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_SCN_TOPO_N - 1);
    stiff01 = (float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f);
    exc01   = (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f);
    ctr01   = (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f);

    vs->rng = seed ? seed : 0x53434E31u;
    vs->topo = (uint8_t)topo;
    vs->scan_ph = 0.0f;
    vs->scan_rot = 0.0f;
    vs->bow_ph = 0.0f;
    vs->rms_env = 0.35f;
    vs->sub_cnt = 0u;

    /* Diversified initial mass profile based on topology + STIFF/EXCITE/CENTER */
    {
        float h1 = (topo == FL_SCN_MEMB2D) ? 0.35f : 0.48f;
        float h2 = (0.12f + 0.34f * exc01) * ((topo == FL_SCN_TORUS) ? -1.0f : 1.0f);
        float h3 = (0.04f + 0.28f * stiff01);
        float h4 = 0.20f * ctr01;
        for (i = 0u; i < FL_SCANNED_NODES; i++) {
            float u = (float)i * (1.0f / (float)FL_SCANNED_NODES);
            float base = flm_sin_turns(u) * h1
                       + flm_sin_turns(u * (2.0f + (float)(topo & 1u))) * h2
                       + flm_sin_turns(u * (3.0f + 2.0f * (float)(ctr01 > 0.5f))) * h3
                       + flm_sin_turns(u * 5.0f) * h4;
            if (topo == FL_SCN_PINNED && (i == 0u || i == FL_SCANNED_NODES - 1u))
                base = 0.0f;
            vs->pos[i] = flm_clampf(base, -1.2f, 1.2f);
            vs->pos_prev[i] = vs->pos[i];
            vs->vel[i] = 0.05f * flm_sin_turns(u * (1.0f + 3.0f * exc01));
        }
    }
    /* Localized pluck/mallet impulse */
    fl_scanned_pluck_nodes(vs->pos, vs->vel, (16u + (voice_idx * 7u)) & 63u,
                           0.55f + 0.45f * exc01, exc01, topo);
    for (i = 0u; i < FL_SCANNED_NODES; i++)
        vs->pos_prev[i] = vs->pos[i];

#if !defined(__PI32V2__)
    flm_hiir_2x_init(&vs->hiir_l);
    flm_hiir_2x_init(&vs->hiir_dn_l);
    flm_hiir_2x_init(&vs->hiir_s);
    flm_hiir_2x_init(&vs->hiir_dn_s);
    flm_adaa2_init(&vs->adaa_body_l);
    flm_adaa2_init(&vs->adaa_body_s);
    flm_adaa2_init(&vs->adaa_out_l);
    flm_adaa2_init(&vs->adaa_out_s);
#endif
    vs->inited = 1u;

    if (vis) {
        for (i = 0u; i < FL_SCANNED_NODES; i++)
            vis->node_pos[i] = vs->pos[i];
        vis->topo = (uint8_t)topo;
        vis->active = 1u;
    }
}

static inline void fl_scanned_idle_step(float *idle_pos, float *idle_vel,
                                        uint32_t *idle_sub_cnt, uint32_t frames,
                                        const int16_t p[8], fl_scanned_vis_out_t *vis)
{
    uint32_t topo, i;
    float stiff01, damp01, center01, energy = 0.0f;

    if (!idle_pos || !idle_vel || !idle_sub_cnt || !p)
        return;

    topo     = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_SCN_TOPO_N - 1);
    stiff01  = (float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f);
    damp01   = (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f);
    center01 = (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f);

    *idle_sub_cnt += frames;
    if (*idle_sub_cnt >= FL_SCANNED_SUB_N) {
        *idle_sub_cnt -= FL_SCANNED_SUB_N;
        fl_scanned_physics_step(idle_pos, idle_vel, topo, stiff01, damp01, center01,
                                0.0f, 0.0f, &energy);
        if (vis) {
            for (i = 0u; i < FL_SCANNED_NODES; i++)
                vis->node_pos[i] = idle_pos[i];
            vis->energy = energy;
            vis->topo = (uint8_t)topo;
        }
    }
}

static inline void fl_scanned_render_f32(
    fl_scanned_vst_t *vs,
    const fl_orig_voice_in_t *in,
    float dt,
    float shape_mod,
    uint32_t voice_idx,
    uint32_t seed,
    fl_scanned_vis_out_t *vis,
    float *out_mid,
    float *out_side,
    uint32_t n)
{
    if (!vs || !in || !out_mid || n == 0u)
        return;
    if (!vs->inited)
        fl_scanned_note_on(vs, in->p, voice_idx, seed, vis);

    const int16_t *p = in->p;
    uint32_t topo  = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_SCN_TOPO_N - 1);
    float stiff01  = flm_clampf(((float)p[1] + shape_mod) * (1.0f / 127.0f), 0.0f, 1.0f);
    float damp01   = (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f);
    float excite01 = (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f);
    float scan01   = (float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f);
    float center01 = (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f);
    float spread01 = (float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f);
    float body01   = (float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f);

    float fs = in->sample_rate > 1000.0f ? in->sample_rate : 44100.0f;
    float inv_fs = 1.0f / fs;
    if (dt <= 0.0f) {
        dt = (in->freq_hz * (in->pitch_mul > 0.0f ? in->pitch_mul : 1.0f)) * inv_fs;
    }
    dt = flm_clampf(dt, 1e-5f, 0.38f);

    /* Virtual continuous bow/sustain active when EXCITE > 0.35 and gate held */
    float bow_amt = (in->gate && excite01 > 0.35f) ? ((excite01 - 0.35f) * (1.0f / 0.65f)) : 0.0f;
    float rot_inc = (0.04f + 1.85f * scan01) * inv_fs;
    float bow_inc = (1.5f + 6.5f * scan01) * ((float)FL_SCANNED_SUB_N * inv_fs);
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
        if (vs->sub_cnt >= FL_SCANNED_SUB_N) {
            vs->sub_cnt = 0u;
            for (k = 0u; k < FL_SCANNED_NODES; k++)
                vs->pos_prev[k] = vs->pos[k];
            vs->bow_ph = fl_scanned_wrap01(vs->bow_ph + bow_inc);
            fl_scanned_physics_step(vs->pos, vs->vel, topo, stiff01, damp01, center01,
                                    bow_amt, vs->bow_ph, &vis_energy);
        }

        float alpha = (float)vs->sub_cnt * (1.0f / (float)FL_SCANNED_SUB_N);
        float warp = 0.16f * scan01 * flm_sin_turns(scan_ph + scan_rot);
        float u_l = fl_scanned_wrap01(scan_ph + warp + scan_rot * 0.25f);
        float u_r = fl_scanned_wrap01(u_l + st_off);

        float s_l = fl_scanned_sample_hermite(vs->pos_prev, vs->pos, alpha, u_l, topo);
        float s_r = has_stereo ? fl_scanned_sample_hermite(vs->pos_prev, vs->pos, alpha, u_r, topo) : s_l;

        scan_ph = fl_scanned_wrap01(scan_ph + dt);
        scan_rot = fl_scanned_wrap01(scan_rot + rot_inc);

        /* Smooth RMS normalization so quiet damped tails and bowed sustains stay balanced */
        float inst_e = s_l * s_l;
        rms_env += 0.0025f * (inst_e - rms_env);
        float norm_g = 0.36f / (0.18f + flm_sqrtf(rms_env > 1e-6f ? rms_env : 1e-6f));
        norm_g = flm_clampf(norm_g, 0.55f, 2.25f);

        float mid_in  = (has_stereo ? 0.5f * (s_l + s_r) : s_l) * norm_g;
        float side_in = (has_stereo ? 0.5f * (s_r - s_l) : 0.0f) * norm_g;

        /* Body resonance low-mid warmth + 2x ADAA2 saturation */
        body_lp_l += lp_c * (mid_in - body_lp_l);
        float mid_b = mid_in + 0.35f * body01 * body_lp_l;
#if !defined(__PI32V2__)
        float u0, u1, d0, d1;
        flm_hiir_2x_up(&vs->hiir_l, mid_b, &u0, &u1);
        d0 = flm_softclip_adaa2(u0 * drv_gain, &vs->adaa_body_l) * drv_comp;
        d1 = flm_softclip_adaa2(u1 * drv_gain, &vs->adaa_body_l) * drv_comp;
        float mid_drv = flm_hiir_2x_down(&vs->hiir_dn_l, d0, d1);
        float mid_dc = mid_drv - dc_x + 0.9965f * dc_y;
        dc_x = mid_drv; dc_y = mid_dc;
        float y_mid = flm_softclip_adaa2(mid_dc * 1.20f, &vs->adaa_out_l);
#else
        float mid_drv = flm_tanh_adaa1(mid_b * drv_gain, &vs->adaa_l_x1, &vs->adaa_l_F1) * drv_comp;
        float mid_dc = mid_drv - dc_x + 0.9965f * dc_y;
        dc_x = mid_drv; dc_y = mid_dc;
        float y_mid = flm_tanhf(mid_dc * 1.20f);
#endif
        out_mid[i] = y_mid;

        if (has_stereo && out_side) {
            body_lp_s += lp_c * (side_in - body_lp_s);
            float side_b = side_in + 0.35f * body01 * body_lp_s;
#if !defined(__PI32V2__)
            float su0, su1, sd0, sd1;
            flm_hiir_2x_up(&vs->hiir_s, side_b, &su0, &su1);
            sd0 = flm_softclip_adaa2(su0 * drv_gain, &vs->adaa_body_s) * drv_comp;
            sd1 = flm_softclip_adaa2(su1 * drv_gain, &vs->adaa_body_s) * drv_comp;
            float side_drv = flm_hiir_2x_down(&vs->hiir_dn_s, sd0, sd1);
            float side_dc = side_drv - dc_xs + 0.9965f * dc_ys;
            dc_xs = side_drv; dc_ys = side_dc;
            float y_side = flm_softclip_adaa2(side_dc * 1.20f, &vs->adaa_out_s);
#else
            float side_drv = flm_tanh_adaa1(side_b * drv_gain, &vs->adaa_s_x1, &vs->adaa_s_F1) * drv_comp;
            float side_dc = side_drv - dc_xs + 0.9965f * dc_ys;
            dc_xs = side_drv; dc_ys = side_dc;
            float y_side = flm_tanhf(side_dc * 1.20f);
#endif
            out_side[i] = y_side;
        } else if (out_side) {
            out_side[i] = 0.0f;
        }
    }

    vs->scan_ph   = scan_ph;
    vs->scan_rot  = scan_rot;
    vs->rms_env   = fl_scanned_flushf(rms_env);
    vs->body_lp_l = fl_scanned_flushf(body_lp_l);
    vs->body_lp_s = fl_scanned_flushf(body_lp_s);
    vs->dc_x      = fl_scanned_flushf(dc_x);
    vs->dc_y      = fl_scanned_flushf(dc_y);
    vs->dc_xs     = fl_scanned_flushf(dc_xs);
    vs->dc_ys     = fl_scanned_flushf(dc_ys);

    if (vis) {
        for (k = 0u; k < FL_SCANNED_NODES; k++)
            vis->node_pos[k] = vs->pos[k];
        vis->scan_phase01 = scan_ph;
        vis->scan_phase_r01 = fl_scanned_wrap01(scan_ph + st_off);
        vis->energy = vis_energy > 0.0f ? vis_energy : flm_clampf(flm_sqrtf(rms_env) * 1.8f, 0.0f, 1.0f);
        vis->topo = (uint8_t)topo;
        vis->active = 1u;
    }
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_SCANNED_KERNEL_H */
