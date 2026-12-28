/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #87 SWARM-3D (ENG_SWARM_3D, ENGI_SWARM_3D = 87u):
 *   Clean-Room Binaural 3D Spatial Particle Swarm Synthesizer (float32, zero heap)
 *
 *   DSP Architecture:
 *     1. O(1) 24-Particle 3D Spatial Pool (SWARM3D_PARTS = 24u, SWARM3D_POLY = 8u):
 *          - Dynamically & smoothly distributes 24 concurrent 3D sound particles across
 *            active voices (24 on 1 note, 6 each on 4-note chords, 3 each on 8 notes).
 *          - Smooth fade handoff prevents clicks on chord expansion or voice stealing.
 *     2. 6 Continuous 3D Motion Trajectories (P_E0 MOTION):
 *          0: ORBIT    (tilted Keplerian 3D elliptical orbits)
 *          1: VORTEX   (swirling 3D spiral funnel with high tangential/radial speed)
 *          2: FLOCK    (coupled boids-inspired 3D Lissajous murmuration around moving center)
 *          3: FLY-THRU (high-speed periodic pass-by trajectories sweeping past the head)
 *          4: ABYSSAL  (slow deep-water thermal convection drift & vertical swells)
 *          5: RAIN 3D  (vertical cylindrical canopy shower with helical wind drift)
 *     3. 6 Nyquist-Safe Particle Timbres (P_E1 TIMBRE):
 *          0: SUB MASS, 1: VOX FORM, 2: METAL FM, 3: FLUID DRP, 4: CHITIN, 5: CHOIR CLD
 *     4. Physical Binaural 3D Acoustic Renderer:
 *          - Moving Virtual Listener/Mic (P_E6 MIC MOVE) with 3D position + yaw rotation
 *          - 3D Doppler Shift (P_E4 DOPPLER): f_obs = f_emit * clamp(1/(1 + v_rad/c_eff), 0.72, 1.38)
 *          - Distance Roll-Off (1/(1 + 0.12*r)) + Atmospheric Air Absorption TPT LPF (P_E5 AIR ABS)
 *          - Interaural Level Difference (ILD) + Contralateral Head-Shadow TPT LPF
 *          - 4-Point Hermite Fractional ITD Delay Line (+-0.65 ms = +-28.7 samples @ 44.1 kHz)
 *            scaled by STEREO 3D (P_E7), collapsing cleanly to mono when STEREO 3D = 0 or V_MONO
 *     5. Calibrated headroom (~ -17 LUFS / 0.10-0.24 avg RMS), DC blocker, ADAA1 limiter.
 *
 *   Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 *   native ENG_RENDER_F32 float32 + legacy int32 .render wrapper, sizeof(swarm_3d_part_t) <= 28672 B.
 */
#ifndef UNLEASHED_ENG_SWARM_3D_C
#define UNLEASHED_ENG_SWARM_3D_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"

#ifndef ENGI_SWARM_3D
#define ENGI_SWARM_3D 87u
#endif

#define SWARM3D_POLY         8u
#define SWARM3D_PARTS        24u
#define SWARM3D_ITD_LEN      128u
#define SWARM3D_ITD_MASK     (SWARM3D_ITD_LEN - 1u)
#define SWARM3D_MOT_N        6u
#define SWARM3D_TMB_N        6u
#define N_SWARM_3D_PRESETS   40u

enum {
    SW3D_MOT_ORBIT = 0,
    SW3D_MOT_VORTEX,
    SW3D_MOT_FLOCK,
    SW3D_MOT_FLYTHRU,
    SW3D_MOT_ABYSSAL,
    SW3D_MOT_RAIN3D
};

enum {
    SW3D_TMB_SUBMASS = 0,
    SW3D_TMB_VOXFORM,
    SW3D_TMB_METALFM,
    SW3D_TMB_FLUIDDRP,
    SW3D_TMB_CHITIN,
    SW3D_TMB_CHOIRCLD
};

static const char *const N_SW3D_MOTION[SWARM3D_MOT_N] = {
    "ORBIT", "VORTEX", "FLOCK", "FLY-THRU", "ABYSSAL", "RAIN 3D"
};

static const char *const N_SW3D_TIMBRE[SWARM3D_TMB_N] = {
    "SUB MASS", "VOX FORM", "METAL FM", "FLUID DRP", "CHITIN", "CHOIR CLD"
};

typedef struct {
    float    dly[SWARM3D_ITD_LEN];
    float    x, y, z;
    float    vx, vy, vz;
    float    ph, mod_ph, sub_ph;
    float    air_lp, hs_lp_l, hs_lp_r;
    float    env, env_tgt;
    float    seed_u, seed_v, orbit_mul, pitch_off;
    float    itd_cur, itd_prev;
    float    g_l_cur, g_l_prev;
    float    g_r_cur, g_r_prev;
    float    dop_cur, dop_prev;
    float    att_cur, att_prev;
    float    g_air, g_hs_l, g_hs_r;
    uint32_t widx;
    uint8_t  owner_vi;
    uint8_t  pending_vi;
    uint8_t  kin_inited;
    uint8_t  rsv;
} swarm_3d_p_t;

typedef struct {
    float    dt;
    float    vel01;
    float    poly_sm;
    float    rms_env;
    float    dc_xl, dc_yl;
    float    dc_xr, dc_yr;
    float    adaa_l_x1, adaa_l_F1;
    float    adaa_r_x1, adaa_r_F1;
    uint32_t rng;
    uint8_t  inited;
    uint8_t  rsv[3];
} swarm_3d_vst_t;

typedef struct {
    swarm_3d_p_t    p[SWARM3D_PARTS];
    swarm_3d_vst_t  v[NVOICE];
    ul_tpt_smooth_t sm_dens;
    ul_tpt_smooth_t sm_scale;
    ul_tpt_smooth_t sm_doppler;
    ul_tpt_smooth_t sm_air;
    ul_tpt_smooth_t sm_mic;
    ul_tpt_smooth_t sm_stereo;
    float           swarm_t;
    float           mic_ph;
    uint32_t        rendered_mask;
    uint32_t        rng;
    uint8_t         last_vi;
    uint8_t         active_v_cnt;
    uint8_t         inited;
    uint8_t         prev_motion;
} swarm_3d_part_t;

_Static_assert(sizeof(swarm_3d_part_t) <= 28672u, "SWARM-3D state exceeds 28672 B");
#ifdef ENG_MEM_FITS
ENG_MEM_FITS("SWARM-3D", sizeof(swarm_3d_part_t));
#endif

static inline float sw3d_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float sw3d_flushf(float x)
{
    if (!(x >= -32.0f && x <= 32.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float sw3d_wrap01(float x)
{
    x -= fm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

static inline float sw3d_cos_turns(float ph)
{
    return fm_sin_turns(ph + 0.25f);
}

static inline uint32_t sw3d_rng_u32(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x53573344u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float sw3d_rng_uni(uint32_t *s)
{
    return (float)(sw3d_rng_u32(s) >> 8) * (1.0f / 16777216.0f);
}

static inline float sw3d_polyblep(float p, float dt)
{
    if (dt <= 1e-6f || dt >= 0.49f)
        return 0.0f;
    if (p < dt) {
        float t = p / dt;
        return t + t - t * t - 1.0f;
    }
    if (p > 1.0f - dt) {
        float t = (p - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

static inline float sw3d_saw_blep(float p, float dt)
{
    return (2.0f * p - 1.0f) - sw3d_polyblep(p, dt);
}

static inline float sw3d_pulse_blep(float p, float dt, float pw)
{
    float s = (p < pw) ? 1.0f : -1.0f;
    float p2 = sw3d_wrap01(p - pw);
    s += sw3d_polyblep(p, dt);
    s -= sw3d_polyblep(p2, dt);
    return s;
}

/* Initialize part-wide particle pool and smoothers */
static void sw3d_init_part(swarm_3d_part_t *pm, const int16_t *p)
{
    uint32_t j;
    memset(pm, 0, sizeof *pm);
    pm->inited = 1u;
    pm->rng = 0x53573344u;
    pm->prev_motion = (uint8_t)clamp(p[P_E0], 0, (int)SWARM3D_MOT_N - 1);

    ul_tpt_smooth_snap(&pm->sm_dens,    (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&pm->sm_scale,   (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&pm->sm_doppler, (float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&pm->sm_air,     (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&pm->sm_mic,     (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&pm->sm_stereo,  (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f));

    for (j = 0u; j < SWARM3D_PARTS; j++) {
        swarm_3d_p_t *pt = &pm->p[j];
        float u = ((float)j + 0.5f) / (float)SWARM3D_PARTS;
        /* Golden-ratio quasi-random sequence for even 3D spherical distribution */
        float v = sw3d_wrap01((float)j * 0.6180339887f + 0.137f);
        pt->seed_u = u;
        pt->seed_v = v;
        pt->orbit_mul = 0.58f + 0.88f * sw3d_wrap01((float)j * 0.38196601f);
        /* Gentle +-14 cents micro-detune spread across swarm particles */
        float cents = ((v * 2.0f - 1.0f) * 14.0f) + ((j & 1u) ? 2.5f : -2.5f);
        pt->pitch_off = fm_exp2f(cents * (1.0f / 1200.0f));
        pt->ph = sw3d_wrap01((float)j * 0.2931f);
        pt->mod_ph = sw3d_wrap01((float)j * 0.4717f);
        pt->sub_ph = sw3d_wrap01((float)j * 0.1729f);
        pt->owner_vi = 0xFFu;
        pt->pending_vi = 0xFFu;
        pt->dop_cur = pt->dop_prev = 1.0f;
        pt->g_l_cur = pt->g_l_prev = 0.707f;
        pt->g_r_cur = pt->g_r_prev = 0.707f;
        pt->att_cur = pt->att_prev = 1.0f;
        pt->g_air = 0.75f;
        pt->g_hs_l = 0.85f;
        pt->g_hs_r = 0.85f;
    }
}

/* Rebalance the 24-particle pool across currently active voices without clicks */
static void sw3d_assign_particles(track_t *t, swarm_3d_part_t *pm, uint32_t focus_vi, int allow_immediate)
{
    uint32_t k, j;
    uint32_t active_vis[NVOICE];
    uint32_t owned[NVOICE];
    uint32_t n_act = 0u;

    for (k = 0u; k < NVOICE; k++) {
        owned[k] = 0u;
        if (t->v[k].active)
            active_vis[n_act++] = k;
    }
    if (n_act == 0u)
        return;

    for (j = 0u; j < SWARM3D_PARTS; j++) {
        uint8_t o = pm->p[j].owner_vi;
        if (o < NVOICE && t->v[o].active) {
            owned[o]++;
        } else {
            /* Orphan or inactive owner: mark unowned immediately */
            pm->p[j].owner_vi = 0xFFu;
            pm->p[j].pending_vi = 0xFFu;
            pm->p[j].env = 0.0f;
            pm->p[j].env_tgt = 0.0f;
        }
    }

    uint32_t quota = SWARM3D_PARTS / n_act;
    if (quota < 1u)
        quota = 1u;

    /* 1) Assign any unowned particles first to active voices below quota */
    for (j = 0u; j < SWARM3D_PARTS; j++) {
        if (pm->p[j].owner_vi != 0xFFu)
            continue;
        uint32_t best_a = 0u;
        for (k = 1u; k < n_act; k++) {
            if (owned[active_vis[k]] < owned[active_vis[best_a]])
                best_a = k;
        }
        uint32_t dst = active_vis[best_a];
        pm->p[j].owner_vi = (uint8_t)dst;
        pm->p[j].pending_vi = 0xFFu;
        pm->p[j].env = 0.0f;
        pm->p[j].env_tgt = 1.0f;
        owned[dst]++;
    }

    /* 2) If a newly triggered voice (or starved voice) has fewer than quota, borrow smoothly */
    for (k = 0u; k < n_act; k++) {
        uint32_t dst = (k == 0u && focus_vi < NVOICE && t->v[focus_vi].active)
                     ? focus_vi
                     : active_vis[k];
        uint32_t pending_for_dst = 0u;
        for (j = 0u; j < SWARM3D_PARTS; j++) {
            if (pm->p[j].pending_vi == dst)
                pending_for_dst++;
        }
        uint32_t cur_plus_pend = owned[dst] + pending_for_dst;
        while (cur_plus_pend < quota) {
            /* Find voice with most owned particles (> quota, or > 1) */
            uint32_t donor_vi = 0xFFu;
            uint32_t donor_cnt = 1u;
            for (uint32_t a = 0u; a < n_act; a++) {
                uint32_t avi = active_vis[a];
                if (avi != dst && owned[avi] > donor_cnt) {
                    donor_cnt = owned[avi];
                    donor_vi = avi;
                }
            }
            if (donor_vi == 0xFFu)
                break;

            /* Pick a particle owned by donor_vi that does not already have a pending switch */
            uint32_t pick = SWARM3D_PARTS;
            for (j = 0u; j < SWARM3D_PARTS; j++) {
                if (pm->p[j].owner_vi == donor_vi && pm->p[j].pending_vi == 0xFFu) {
                    pick = j;
                    break;
                }
            }
            if (pick == SWARM3D_PARTS)
                break;

            if (allow_immediate && owned[dst] < 2u) {
                /* Instant attack on first 2 particles of a new voice */
                pm->p[pick].owner_vi = (uint8_t)dst;
                pm->p[pick].pending_vi = 0xFFu;
                pm->p[pick].env = 0.0f;
                pm->p[pick].env_tgt = 1.0f;
                owned[donor_vi]--;
                owned[dst]++;
            } else {
                /* Smooth zero-click fade handoff over ~3 ms */
                pm->p[pick].pending_vi = (uint8_t)dst;
                pm->p[pick].env_tgt = 0.0f;
            }
            cur_plus_pend++;
        }
    }
    pm->active_v_cnt = (uint8_t)n_act;
}

/* Evaluate 3D position (m) and velocity (m/s) for particle pt at time t */
static void sw3d_eval_trajectory(const swarm_3d_p_t *pt, uint32_t motion, float t_sec,
                                 float scale_m, float *ox, float *oy, float *oz,
                                 float *ovx, float *ovy, float *ovz)
{
    float u = pt->seed_u;
    float v = pt->seed_v;
    float om = pt->orbit_mul;

    if (motion == SW3D_MOT_VORTEX) {
        /* Swirling 3D funnel with rapid radial breathing & helical updraft */
        float w = (1.65f + 2.35f / (0.28f + u)) * (0.75f + 0.50f * om);
        float ph = t_sec * (w * (1.0f / FM_TWO_PI)) + v;
        float br_ph = t_sec * 0.36f + u;
        float br = 0.5f + 0.5f * fm_sin_turns(br_ph);
        float d_br = 0.5f * FM_TWO_PI * 0.36f * sw3d_cos_turns(br_ph);
        float r_rad = scale_m * (0.14f + 0.82f * br);
        float dr_dt = scale_m * 0.82f * d_br;
        float c = sw3d_cos_turns(ph);
        float s = fm_sin_turns(ph);
        float z_ph = t_sec * (0.48f * om) + v * 1.3f;
        *ox = r_rad * c;
        *oy = r_rad * s;
        *oz = scale_m * 0.42f * fm_sin_turns(z_ph);
        *ovx = dr_dt * c - r_rad * w * s;
        *ovy = dr_dt * s + r_rad * w * c;
        *ovz = scale_m * 0.42f * FM_TWO_PI * (0.48f * om) * sw3d_cos_turns(z_ph);
        return;
    }

    if (motion == SW3D_MOT_FLOCK) {
        /* Coupled 3D murmuration around meandering flock centroid */
        float fc_x = scale_m * 0.42f * fm_sin_turns(t_sec * 0.19f);
        float fc_y = scale_m * 0.42f * fm_sin_turns(t_sec * 0.14f + 0.25f);
        float fc_z = scale_m * 0.24f * fm_sin_turns(t_sec * 0.23f + 0.12f);
        float dfc_x = scale_m * 0.42f * FM_TWO_PI * 0.19f * sw3d_cos_turns(t_sec * 0.19f);
        float dfc_y = scale_m * 0.42f * FM_TWO_PI * 0.14f * sw3d_cos_turns(t_sec * 0.14f + 0.25f);
        float dfc_z = scale_m * 0.24f * FM_TWO_PI * 0.23f * sw3d_cos_turns(t_sec * 0.23f + 0.12f);

        float f1 = 0.55f * om;
        float f2 = 0.72f * (1.4f - 0.4f * u);
        float f3 = 0.41f + 0.35f * v;
        float amp = scale_m * (0.18f + 0.38f * u);
        *ox = fc_x + amp * fm_sin_turns(t_sec * f1 + v);
        *oy = fc_y + amp * fm_sin_turns(t_sec * f2 + u + 0.25f);
        *oz = fc_z + amp * 0.65f * fm_sin_turns(t_sec * f3 + u * 0.5f + v);
        *ovx = dfc_x + amp * FM_TWO_PI * f1 * sw3d_cos_turns(t_sec * f1 + v);
        *ovy = dfc_y + amp * FM_TWO_PI * f2 * sw3d_cos_turns(t_sec * f2 + u + 0.25f);
        *ovz = dfc_z + amp * 0.65f * FM_TWO_PI * f3 * sw3d_cos_turns(t_sec * f3 + u * 0.5f + v);
        return;
    }

    if (motion == SW3D_MOT_FLYTHRU) {
        /* High-speed smooth periodic pass-by trajectories sweeping right past listener */
        float f = 0.46f + 0.58f * om;
        float ph = t_sec * f + u * 1.13f + v * 0.71f;
        float s = fm_sin_turns(ph);
        float c = sw3d_cos_turns(ph);
        /* Skewed figure-8 pass-by so close approach has high tangential/radial velocity */
        float dir_ph = u * 1.0f;
        float ux = sw3d_cos_turns(dir_ph);
        float uy = fm_sin_turns(dir_ph);
        float px = -uy;
        float py = ux;
        float miss = (0.75f + 0.16f * scale_m) * (v * 2.0f - 1.0f);
        float along = scale_m * 1.05f * s;
        float d_along = scale_m * 1.05f * FM_TWO_PI * f * c;
        float lat = miss + scale_m * 0.18f * fm_sin_turns(ph * 2.0f);
        float d_lat = scale_m * 0.18f * FM_TWO_PI * (2.0f * f) * sw3d_cos_turns(ph * 2.0f);
        *ox = ux * along + px * lat;
        *oy = uy * along + py * lat;
        *oz = scale_m * 0.28f * fm_sin_turns(ph + 0.18f);
        *ovx = ux * d_along + px * d_lat;
        *ovy = uy * d_along + py * d_lat;
        *ovz = scale_m * 0.28f * FM_TWO_PI * f * sw3d_cos_turns(ph + 0.18f);
        return;
    }

    if (motion == SW3D_MOT_ABYSSAL) {
        /* Slow buoyant deep-ocean thermal currents & vertical pressure drift */
        float f = 0.11f + 0.16f * om;
        float ph = t_sec * f + v;
        float ph_z = t_sec * (0.09f + 0.11f * u) + u;
        float r_rad = scale_m * (0.34f + 0.62f * u);
        float s = fm_sin_turns(ph);
        float c = sw3d_cos_turns(ph);
        *ox = r_rad * c + scale_m * 0.18f * fm_sin_turns(ph * 2.0f + u);
        *oy = r_rad * s + scale_m * 0.18f * sw3d_cos_turns(ph * 1.5f + v);
        *oz = scale_m * 0.52f * fm_sin_turns(ph_z);
        *ovx = -r_rad * FM_TWO_PI * f * s + scale_m * 0.18f * FM_TWO_PI * (2.0f * f) * sw3d_cos_turns(ph * 2.0f + u);
        *ovy =  r_rad * FM_TWO_PI * f * c - scale_m * 0.18f * FM_TWO_PI * (1.5f * f) * fm_sin_turns(ph * 1.5f + v);
        *ovz = scale_m * 0.52f * FM_TWO_PI * (0.09f + 0.11f * u) * sw3d_cos_turns(ph_z);
        return;
    }

    if (motion == SW3D_MOT_RAIN3D) {
        /* Continuous 3D vertical shower in cylindrical canopy around listener */
        float fall_f = 0.35f + 0.45f * om;
        float frac = sw3d_wrap01(t_sec * fall_f + u * 1.37f + v * 0.53f);
        float ang = v + t_sec * (0.20f + 0.18f * om);
        float r_rad = scale_m * (0.18f + 0.78f * fm_sqrtf(u));
        float c = sw3d_cos_turns(ang);
        float s = fm_sin_turns(ang);
        float w_ang = FM_TWO_PI * (0.20f + 0.18f * om);
        *ox = r_rad * c;
        *oy = r_rad * s;
        *oz = scale_m * (0.85f - 1.70f * frac);
        *ovx = -r_rad * w_ang * s;
        *ovy =  r_rad * w_ang * c;
        *ovz = -scale_m * 1.70f * fall_f;
        return;
    }

    /* Default 0: SW3D_MOT_ORBIT - Keplerian tilted 3D planetary ellipses */
    {
        float f = (0.34f + 0.52f * om) / (0.65f + 0.55f * u);
        float ph = t_sec * f + v;
        float r_a = scale_m * (0.26f + 0.72f * u);
        float r_b = r_a * (0.62f + 0.34f * v);
        float tilt = (u - 0.5f) * 1.15f;
        float ct = sw3d_cos_turns(tilt * 0.25f);
        float st = fm_sin_turns(tilt * 0.25f);
        float c = sw3d_cos_turns(ph);
        float s = fm_sin_turns(ph);
        float lx = r_a * c;
        float ly = r_b * s;
        float dlx = -r_a * FM_TWO_PI * f * s;
        float dly =  r_b * FM_TWO_PI * f * c;
        float yaw = v * 1.0f;
        float cy = sw3d_cos_turns(yaw);
        float sy = fm_sin_turns(yaw);
        float ty = ly * ct;
        float tz = ly * st;
        float dty = dly * ct;
        float dtz = dly * st;
        *ox = lx * cy - ty * sy;
        *oy = lx * sy + ty * cy;
        *oz = tz;
        *ovx = dlx * cy - dty * sy;
        *ovy = dlx * sy + dty * cy;
        *ovz = dtz;
    }
}

/* Update all 24 particles' 3D kinematics, Doppler, Air Absorption, ILD & ITD once per block */
static void sw3d_update_kinematics(swarm_3d_part_t *pm, uint32_t motion, float scale_cur,
                                   float dop_cur, float air_cur, float mic_cur,
                                   float stereo_cur, float fs, float inv_fs, float dt_blk,
                                   int is_mono_voice)
{
    uint32_t j;
    float scale_m = 1.0f + 79.0f * scale_cur * scale_cur;
    float eff_stereo = is_mono_voice ? 0.0f : stereo_cur;

    /* Virtual moving binaural listener / microphone */
    float mic_f = 0.14f + 0.46f * mic_cur;
    pm->mic_ph = sw3d_wrap01(pm->mic_ph + mic_f * dt_blk);
    float mx = 0.0f, my = 0.0f, mz = 0.0f;
    float mvx = 0.0f, mvy = 0.0f, mvz = 0.0f;
    float yaw = 0.0f;
    if (mic_cur > 0.004f) {
        float amp_m = mic_cur * scale_m * 0.28f;
        mx = amp_m * fm_sin_turns(pm->mic_ph);
        my = amp_m * 0.80f * sw3d_cos_turns(pm->mic_ph * 0.75f);
        mz = amp_m * 0.45f * fm_sin_turns(pm->mic_ph * 0.50f);
        mvx = amp_m * FM_TWO_PI * mic_f * sw3d_cos_turns(pm->mic_ph);
        mvy = -amp_m * 0.80f * FM_TWO_PI * (mic_f * 0.75f) * fm_sin_turns(pm->mic_ph * 0.75f);
        mvz = amp_m * 0.45f * FM_TWO_PI * (mic_f * 0.50f) * sw3d_cos_turns(pm->mic_ph * 0.50f);
        yaw = mic_cur * 0.35f * fm_sin_turns(pm->mic_ph * 0.40f);
    }
    float cos_y = sw3d_cos_turns(yaw);
    float sin_y = fm_sin_turns(yaw);

    float c_eff = 105.0f + 1.55f * scale_m;
    float itd_max = fm_clampf(0.00033f * fs, 8.0f, 30.0f);

    const fl_f32x4_t v_mx = fl_vsplat4(mx);
    const fl_f32x4_t v_my = fl_vsplat4(my);
    const fl_f32x4_t v_mz = fl_vsplat4(mz);
    const fl_f32x4_t v_mvx = fl_vsplat4(mvx);
    const fl_f32x4_t v_mvy = fl_vsplat4(mvy);
    const fl_f32x4_t v_mvz = fl_vsplat4(mvz);
    const fl_f32x4_t v_cy = fl_vsplat4(cos_y);
    const fl_f32x4_t v_sy = fl_vsplat4(sin_y);
    const fl_f32x4_t v_eff_st = fl_vsplat4(eff_stereo);
    const fl_f32x4_t v_itd_max = fl_vsplat4(itd_max);
    const fl_f32x4_t v_scale_comp = fl_vsplat4(fm_sqrtf(1.0f + 0.055f * scale_m));
    const fl_f32x4_t v_air_k = fl_vsplat4(-air_cur * 0.068f);
    const fl_f32x4_t v_fs_max = fl_vsplat4(fs * 0.42f);
    const fl_f32x4_t v_zero = fl_vsplat4(0.0f);
    const fl_f32x4_t v_one  = fl_vsplat4(1.0f);
    const fl_f32x4_t v_neg1 = fl_vsplat4(-1.0f);
    const fl_f32x4_t v_inv_r2 = fl_vsplat4(0.70710678f);
    const fl_f32x4_t v_ild_k = fl_vsplat4(0.56f);
    const fl_f32x4_t v_dop_k = fl_vsplat4((1.35f * dop_cur) / c_eff);

    /* 4-particle batched SIMD kinematics (SWARM3D_PARTS == 24) */
    for (j = 0u; j < SWARM3D_PARTS; j += 4u) {
        FL_ALIGN16 float px[4], py[4], pz[4], pvx[4], pvy[4], pvz[4];
        FL_ALIGN16 float sin_az_a[4], r_a[4], att_a[4], gl_a[4], gr_a[4], dop_a[4], itd_a[4], fc_air_a[4], fc_hsl_a[4], fc_hsr_a[4];
        uint32_t lane;
        for (lane = 0u; lane < 4u; lane++) {
            swarm_3d_p_t *pt = &pm->p[j + lane];
            sw3d_eval_trajectory(pt, motion, pm->swarm_t, scale_m,
                                 &pt->x, &pt->y, &pt->z,
                                 &pt->vx, &pt->vy, &pt->vz);
            px[lane] = pt->x; py[lane] = pt->y; pz[lane] = pt->z;
            pvx[lane] = pt->vx; pvy[lane] = pt->vy; pvz[lane] = pt->vz;
        }
        fl_f32x4_t vrx = fl_vsub4(fl_vload4(px), v_mx);
        fl_f32x4_t vry = fl_vsub4(fl_vload4(py), v_my);
        fl_f32x4_t vrz = fl_vsub4(fl_vload4(pz), v_mz);
        fl_f32x4_t vhx = fl_vfma4(vrx, v_cy, fl_vmul4(vry, v_sy));
        fl_f32x4_t vhy = fl_vfma4(vry, v_cy, fl_vmul4(fl_vsub4(v_zero, vrx), v_sy));
        fl_f32x4_t vr2 = fl_vfma4(vhx, vhx, fl_vfma4(vhy, vhy, fl_vfma4(vrz, vrz, fl_vsplat4(0.25f))));
        fl_f32x4_t vinv_r = fl_vrsqrt4(vr2);
        fl_f32x4_t vr = fl_vmul4(vr2, vinv_r);
        fl_f32x4_t vsin_az = fl_vclamp4(fl_vmul4(vhx, vinv_r), v_neg1, v_one);

        fl_f32x4_t vrvx = fl_vsub4(fl_vload4(pvx), v_mvx);
        fl_f32x4_t vrvy = fl_vsub4(fl_vload4(pvy), v_mvy);
        fl_f32x4_t vrvz = fl_vsub4(fl_vload4(pvz), v_mvz);
        fl_f32x4_t vv_rad = fl_vmul4(fl_vfma4(vrx, vrvx, fl_vfma4(vry, vrvy, fl_vmul4(vrz, vrvz))), vinv_r);
        fl_f32x4_t vdop = v_one;
        if (dop_cur > 0.002f) {
            fl_f32x4_t vden = fl_vmax4(fl_vsplat4(0.25f), fl_vfma4(vv_rad, v_dop_k, v_one));
            vdop = fl_vclamp4(fl_vdiv4(v_one, vden), fl_vsplat4(0.72f), fl_vsplat4(1.38f));
        }

        fl_f32x4_t vatt = fl_vmul4(fl_vdiv4(v_one, fl_vfma4(vr, fl_vsplat4(0.12f), v_one)), v_scale_comp);
        fl_f32x4_t vfc_air = (air_cur <= 0.01f)
            ? fl_vsplat4(16000.0f)
            : fl_vmul4(fl_vsplat4(11500.0f), fl_vexp_4(fl_vmul4(v_air_k, vr)));
        vfc_air = fl_vclamp4(vfc_air, fl_vsplat4(650.0f), v_fs_max);

        fl_f32x4_t vaz = fl_vmul4(vsin_az, v_eff_st);
        fl_f32x4_t vback = fl_vclamp4(fl_vmul4(fl_vmul4(fl_vsub4(v_zero, vhy), vinv_r), fl_vmul4(fl_vsplat4(0.25f), v_eff_st)),
                                      v_zero, fl_vsplat4(0.25f));
        vback = fl_vselect_gt4(v_zero, vhy, vback, v_zero);

        fl_f32x4_t vild_l = fl_vmul4(v_inv_r2, fl_vsub4(v_one, fl_vmul4(v_ild_k, vaz)));
        fl_f32x4_t vild_r = fl_vmul4(v_inv_r2, fl_vfma4(v_ild_k, vaz, v_one));
        fl_f32x4_t vpnorm = fl_vrsqrt4(fl_vfma4(vild_l, vild_l, fl_vfma4(vild_r, vild_r, fl_vsplat4(1e-6f))));
        fl_f32x4_t vgl = fl_vmul4(vild_l, vpnorm);
        fl_f32x4_t vgr = fl_vmul4(vild_r, vpnorm);

        fl_f32x4_t vsh_l = fl_vclamp4(fl_vadd4(fl_vmax4(vaz, v_zero), vback), v_zero, v_one);
        fl_f32x4_t vsh_r = fl_vclamp4(fl_vadd4(fl_vmax4(fl_vsub4(v_zero, vaz), v_zero), vback), v_zero, v_one);
        fl_f32x4_t vfc_hsl = fl_vclamp4(fl_vfma4(fl_vsplat4(-14000.0f), vsh_l, fl_vsplat4(16000.0f)), fl_vsplat4(1600.0f), v_fs_max);
        fl_f32x4_t vfc_hsr = fl_vclamp4(fl_vfma4(fl_vsplat4(-14000.0f), vsh_r, fl_vsplat4(16000.0f)), fl_vsplat4(1600.0f), v_fs_max);
        fl_f32x4_t vitd = fl_vmul4(vaz, v_itd_max);

        fl_vstore4(r_a, vr); (void)r_a; (void)sin_az_a;
        fl_vstore4(att_a, vatt);
        fl_vstore4(gl_a, vgl);
        fl_vstore4(gr_a, vgr);
        fl_vstore4(dop_a, vdop);
        fl_vstore4(itd_a, vitd);
        fl_vstore4(fc_air_a, vfc_air);
        fl_vstore4(fc_hsl_a, vfc_hsl);
        fl_vstore4(fc_hsr_a, vfc_hsr);

        for (lane = 0u; lane < 4u; lane++) {
            swarm_3d_p_t *pt = &pm->p[j + lane];
            float atten = att_a[lane];
            if (motion == SW3D_MOT_RAIN3D) {
                float z_norm = fm_fabsf(pt->z) / (scale_m > 1.0f ? scale_m : 1.0f);
                atten *= sw3d_clampf((0.86f - z_norm) * 5.0f, 0.0f, 1.0f);
            }
            float g_a = fm_tanf(FM_PI * fc_air_a[lane] * inv_fs);
            float gl_hs = fm_tanf(FM_PI * fc_hsl_a[lane] * inv_fs);
            float gr_hs = fm_tanf(FM_PI * fc_hsr_a[lane] * inv_fs);
            pt->g_air = g_a / (1.0f + g_a);
            pt->g_hs_l = gl_hs / (1.0f + gl_hs);
            pt->g_hs_r = gr_hs / (1.0f + gr_hs);

            if (!pt->kin_inited) {
                pt->kin_inited = 1u;
                pt->itd_prev = pt->itd_cur = itd_a[lane];
                pt->g_l_prev = pt->g_l_cur = gl_a[lane];
                pt->g_r_prev = pt->g_r_cur = gr_a[lane];
                pt->dop_prev = pt->dop_cur = dop_a[lane];
                pt->att_prev = pt->att_cur = atten;
            } else {
                pt->itd_prev = pt->itd_cur;
                pt->g_l_prev = pt->g_l_cur;
                pt->g_r_prev = pt->g_r_cur;
                pt->dop_prev = pt->dop_cur;
                pt->att_prev = pt->att_cur;
                pt->itd_cur  = itd_a[lane];
                pt->g_l_cur  = gl_a[lane];
                pt->g_r_cur  = gr_a[lane];
                pt->dop_cur  = dop_a[lane];
                pt->att_cur  = atten;
            }
        }
    }
}

/* Nyquist-safe 6-timbre particle oscillator */
static inline float sw3d_particle_osc(swarm_3d_p_t *pt, float dt, uint32_t timbre)
{
    float dt_c = sw3d_clampf(dt, 0.00018f, 0.43f);
    pt->ph = sw3d_wrap01(pt->ph + dt_c);
    float ph = pt->ph;
    float s1 = fm_sin_turns(ph);

    if (timbre == SW3D_TMB_SUBMASS) {
        pt->sub_ph = sw3d_wrap01(pt->sub_ph + dt_c * 0.5f);
        float saw = sw3d_saw_blep(ph, dt_c);
        float g2 = (dt_c < 0.22f) ? sw3d_clampf((0.22f - dt_c) * 10.0f, 0.0f, 1.0f) : 0.0f;
        float sub = fm_sin_turns(pt->sub_ph);
        return 0.58f * s1 + 0.34f * sub + 0.36f * g2 * saw;
    }

    if (timbre == SW3D_TMB_VOXFORM) {
        /* FOF-inspired dual formant carrier packet synced to fundamental phase */
        float f_ratio1 = 2.6f + 1.4f * pt->seed_u;
        float f_ratio2 = 5.2f + 2.1f * pt->seed_v;
        float g1 = (dt_c * f_ratio1 < 0.42f) ? 1.0f : sw3d_clampf((0.46f - dt_c * f_ratio1) * 16.0f, 0.0f, 1.0f);
        float g2 = (dt_c * f_ratio2 < 0.42f) ? 1.0f : sw3d_clampf((0.46f - dt_c * f_ratio2) * 16.0f, 0.0f, 1.0f);
        /* Smooth raised-cosine glottal window peaking early in cycle */
        float win = 0.5f * (1.0f - sw3d_cos_turns(ph));
        win = win * win;
        float c1 = fm_sin_turns(sw3d_wrap01(ph * f_ratio1));
        float c2 = fm_sin_turns(sw3d_wrap01(ph * f_ratio2));
        return 0.52f * s1 + win * (0.62f * g1 * c1 + 0.36f * g2 * c2);
    }

    if (timbre == SW3D_TMB_METALFM) {
        float ratio = 1.41421356f + 0.35f * pt->seed_u;
        float dt_m = sw3d_clampf(dt_c * ratio, 0.0002f, 0.44f);
        pt->mod_ph = sw3d_wrap01(pt->mod_ph + dt_m);
        float nyq_k = sw3d_clampf((0.36f - dt_c) * 4.5f, 0.0f, 1.0f);
        float mod = fm_sin_turns(pt->mod_ph);
        float fm1 = fm_sin_turns(sw3d_wrap01(ph + 0.24f * nyq_k * mod));
        float p3 = (dt_c * 2.756f < 0.42f) ? (0.28f * fm_sin_turns(sw3d_wrap01(ph * 2.756f + 0.12f * mod))) : 0.0f;
        return 0.78f * fm1 + p3;
    }

    if (timbre == SW3D_TMB_FLUIDDRP) {
        /* Liquid resonant pitch-chirp droplet + shimmering harmonic */
        pt->mod_ph = sw3d_wrap01(pt->mod_ph + dt_c * (0.25f + 0.15f * pt->seed_v));
        float chirp = (1.0f - ph);
        float f_bump = 0.32f * chirp * chirp;
        float s_ch = fm_sin_turns(sw3d_wrap01(ph + f_bump));
        float g2 = (dt_c < 0.18f) ? sw3d_clampf((0.18f - dt_c) * 12.0f, 0.0f, 1.0f) : 0.0f;
        float s2 = fm_sin_turns(sw3d_wrap01(ph * 2.0f + 0.25f * fm_sin_turns(pt->mod_ph)));
        return 0.72f * s_ch + 0.34f * g2 * s2;
    }

    if (timbre == SW3D_TMB_CHITIN) {
        /* Insectoid pulse + high-ratio burst carrier */
        float pw = 0.16f + 0.14f * pt->seed_u;
        float pls = sw3d_pulse_blep(ph, dt_c, pw);
        float ratio = 3.5f + 1.5f * pt->seed_v;
        float dt_m = sw3d_clampf(dt_c * ratio, 0.0002f, 0.43f);
        pt->mod_ph = sw3d_wrap01(pt->mod_ph + dt_m);
        float g_hi = (dt_c < 0.14f) ? sw3d_clampf((0.14f - dt_c) * 14.0f, 0.0f, 1.0f) : 0.0f;
        float burst = fm_sin_turns(pt->mod_ph) * (ph < 0.35f ? 1.0f : 0.25f);
        return 0.54f * pls + 0.58f * g_hi * burst + 0.32f * s1;
    }

    /* SW3D_TMB_CHOIRCLD: lush octave/fifth harmonic choir cloud */
    {
        pt->sub_ph = sw3d_wrap01(pt->sub_ph + dt_c * 0.5f);
        pt->mod_ph = sw3d_wrap01(pt->mod_ph + dt_c * 1.5f);
        float s_sub = fm_sin_turns(pt->sub_ph);
        float g15 = (dt_c < 0.28f) ? sw3d_clampf((0.28f - dt_c) * 10.0f, 0.0f, 1.0f) : 0.0f;
        float g2  = (dt_c < 0.20f) ? sw3d_clampf((0.20f - dt_c) * 12.0f, 0.0f, 1.0f) : 0.0f;
        float s_15 = fm_sin_turns(pt->mod_ph);
        float s_2  = fm_sin_turns(sw3d_wrap01(ph * 2.0f));
        return 0.52f * s1 + 0.32f * s_sub + 0.26f * g15 * s_15 + 0.22f * g2 * s_2;
    }
}

/* 4-lane vectorized particle oscillator (evaluates 4 consecutive samples at once via fl_vsin_turns4) */
static inline fl_f32x4_t sw3d_particle_osc4(swarm_3d_p_t *pt,
                                            float dt0, float dt1, float dt2, float dt3,
                                            uint32_t timbre)
{
    const fl_f32x4_t v_lo  = fl_vsplat4(0.00018f);
    const fl_f32x4_t v_hi  = fl_vsplat4(0.43f);
    const fl_f32x4_t v_0   = fl_vsplat4(0.0f);
    const fl_f32x4_t v_1   = fl_vsplat4(1.0f);
    FL_ALIGN16 float dt_raw[4] = { dt0, dt1, dt2, dt3 };
    fl_f32x4_t v_dt = fl_vclamp4(fl_vload4(dt_raw), v_lo, v_hi);
    FL_ALIGN16 float dt_a[4], ph_a[4];
    fl_vstore4(dt_a, v_dt);

    float ph0 = sw3d_wrap01(pt->ph + dt_a[0]);
    float ph1 = sw3d_wrap01(ph0 + dt_a[1]);
    float ph2 = sw3d_wrap01(ph1 + dt_a[2]);
    float ph3 = sw3d_wrap01(ph2 + dt_a[3]);
    pt->ph = ph3;
    ph_a[0] = ph0; ph_a[1] = ph1; ph_a[2] = ph2; ph_a[3] = ph3;
    fl_f32x4_t v_ph = fl_vload4(ph_a);
    fl_f32x4_t v_s1 = fl_vsin_turns4(v_ph);

    if (timbre == SW3D_TMB_SUBMASS) {
        float sp0 = sw3d_wrap01(pt->sub_ph + dt_a[0] * 0.5f);
        float sp1 = sw3d_wrap01(sp0 + dt_a[1] * 0.5f);
        float sp2 = sw3d_wrap01(sp1 + dt_a[2] * 0.5f);
        float sp3 = sw3d_wrap01(sp2 + dt_a[3] * 0.5f);
        pt->sub_ph = sp3;
        FL_ALIGN16 float sp_a[4] = { sp0, sp1, sp2, sp3 };
        fl_f32x4_t v_sub = fl_vsin_turns4(fl_vload4(sp_a));
        FL_ALIGN16 float saw_a[4];
        for (uint32_t k = 0u; k < 4u; k++) saw_a[k] = sw3d_saw_blep(ph_a[k], dt_a[k]);
        fl_f32x4_t v_g2 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.22f), v_dt), fl_vsplat4(10.0f)), v_0, v_1);
        return fl_vfma4(fl_vsplat4(0.58f), v_s1,
               fl_vfma4(fl_vsplat4(0.34f), v_sub,
                        fl_vmul4(fl_vmul4(fl_vsplat4(0.36f), v_g2), fl_vload4(saw_a))));
    }

    if (timbre == SW3D_TMB_VOXFORM) {
        float fr1 = 2.6f + 1.4f * pt->seed_u;
        float fr2 = 5.2f + 2.1f * pt->seed_v;
        fl_f32x4_t v_g1 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.46f), fl_vmul4(v_dt, fl_vsplat4(fr1))), fl_vsplat4(16.0f)), v_0, v_1);
        fl_f32x4_t v_g2 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.46f), fl_vmul4(v_dt, fl_vsplat4(fr2))), fl_vsplat4(16.0f)), v_0, v_1);
        fl_f32x4_t v_win = fl_vmul4(fl_vsplat4(0.5f), fl_vsub4(v_1, fl_vsin_turns4(fl_vadd4(v_ph, fl_vsplat4(0.25f)))));
        v_win = fl_vmul4(v_win, v_win);
        fl_f32x4_t v_c1 = fl_vsin_turns4(fl_vmul4(v_ph, fl_vsplat4(fr1)));
        fl_f32x4_t v_c2 = fl_vsin_turns4(fl_vmul4(v_ph, fl_vsplat4(fr2)));
        return fl_vfma4(fl_vsplat4(0.52f), v_s1,
                        fl_vmul4(v_win, fl_vfma4(fl_vmul4(fl_vsplat4(0.62f), v_g1), v_c1,
                                                 fl_vmul4(fl_vmul4(fl_vsplat4(0.36f), v_g2), v_c2))));
    }

    if (timbre == SW3D_TMB_METALFM) {
        float ratio = 1.41421356f + 0.35f * pt->seed_u;
        FL_ALIGN16 float dtm_a[4];
        fl_vstore4(dtm_a, fl_vclamp4(fl_vmul4(v_dt, fl_vsplat4(ratio)), fl_vsplat4(0.0002f), fl_vsplat4(0.44f)));
        float mp0 = sw3d_wrap01(pt->mod_ph + dtm_a[0]);
        float mp1 = sw3d_wrap01(mp0 + dtm_a[1]);
        float mp2 = sw3d_wrap01(mp1 + dtm_a[2]);
        float mp3 = sw3d_wrap01(mp2 + dtm_a[3]);
        pt->mod_ph = mp3;
        FL_ALIGN16 float mp_a[4] = { mp0, mp1, mp2, mp3 };
        fl_f32x4_t v_mod = fl_vsin_turns4(fl_vload4(mp_a));
        fl_f32x4_t v_nyq = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.36f), v_dt), fl_vsplat4(4.5f)), v_0, v_1);
        fl_f32x4_t v_fm1 = fl_vsin_turns4(fl_vfma4(fl_vmul4(fl_vsplat4(0.24f), v_nyq), v_mod, v_ph));
        fl_f32x4_t v_p3m = fl_vselect_gt4(fl_vsplat4(0.42f), fl_vmul4(v_dt, fl_vsplat4(2.756f)), fl_vsplat4(0.28f), v_0);
        fl_f32x4_t v_p3  = fl_vmul4(v_p3m, fl_vsin_turns4(fl_vfma4(fl_vsplat4(2.756f), v_ph, fl_vmul4(fl_vsplat4(0.12f), v_mod))));
        return fl_vfma4(fl_vsplat4(0.78f), v_fm1, v_p3);
    }

    if (timbre == SW3D_TMB_FLUIDDRP) {
        float mr = 0.25f + 0.15f * pt->seed_v;
        float mp0 = sw3d_wrap01(pt->mod_ph + dt_a[0] * mr);
        float mp1 = sw3d_wrap01(mp0 + dt_a[1] * mr);
        float mp2 = sw3d_wrap01(mp1 + dt_a[2] * mr);
        float mp3 = sw3d_wrap01(mp2 + dt_a[3] * mr);
        pt->mod_ph = mp3;
        FL_ALIGN16 float mp_a[4] = { mp0, mp1, mp2, mp3 };
        /* Smooth periodic bubble-chirp envelope (zero wrap discontinuity) */
        fl_f32x4_t v_env = fl_vsin_turns4(fl_vmul4(v_ph, fl_vsplat4(0.5f)));
        fl_f32x4_t v_ch = fl_vsub4(v_1, v_ph);
        fl_f32x4_t v_sch = fl_vmul4(v_env, fl_vsin_turns4(fl_vfma4(fl_vmul4(fl_vsplat4(0.32f), v_ch), v_ch, v_ph)));
        fl_f32x4_t v_g2 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.18f), v_dt), fl_vsplat4(12.0f)), v_0, v_1);
        fl_f32x4_t v_s2 = fl_vsin_turns4(fl_vfma4(fl_vsplat4(2.0f), v_ph, fl_vmul4(fl_vsplat4(0.25f), fl_vsin_turns4(fl_vload4(mp_a)))));
        return fl_vfma4(fl_vsplat4(0.72f), v_sch, fl_vmul4(fl_vmul4(fl_vsplat4(0.34f), v_g2), v_s2));
    }

    if (timbre == SW3D_TMB_CHITIN) {
        float pw = 0.16f + 0.14f * pt->seed_u;
        float ratio = 3.5f + 1.5f * pt->seed_v;
        FL_ALIGN16 float dtm_a[4], pls_a[4];
        fl_vstore4(dtm_a, fl_vclamp4(fl_vmul4(v_dt, fl_vsplat4(ratio)), fl_vsplat4(0.0002f), v_hi));
        for (uint32_t k = 0u; k < 4u; k++) pls_a[k] = sw3d_pulse_blep(ph_a[k], dt_a[k], pw);
        float mp0 = sw3d_wrap01(pt->mod_ph + dtm_a[0]);
        float mp1 = sw3d_wrap01(mp0 + dtm_a[1]);
        float mp2 = sw3d_wrap01(mp1 + dtm_a[2]);
        float mp3 = sw3d_wrap01(mp2 + dtm_a[3]);
        pt->mod_ph = mp3;
        FL_ALIGN16 float mp_a[4] = { mp0, mp1, mp2, mp3 };
        fl_f32x4_t v_ghi = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.14f), v_dt), fl_vsplat4(14.0f)), v_0, v_1);
        /* Smooth raised-cosine chitin burst window (eliminates step buzz at ph=0.35) */
        fl_f32x4_t v_bw = fl_vclamp4(fl_vfma4(fl_vsplat4(0.375f), fl_vsin_turns4(fl_vadd4(v_ph, fl_vsplat4(0.25f))), fl_vsplat4(0.625f)), fl_vsplat4(0.25f), v_1);
        fl_f32x4_t v_bu = fl_vmul4(fl_vsin_turns4(fl_vload4(mp_a)), v_bw);
        return fl_vfma4(fl_vsplat4(0.54f), fl_vload4(pls_a),
               fl_vfma4(fl_vmul4(fl_vsplat4(0.58f), v_ghi), v_bu, fl_vmul4(fl_vsplat4(0.32f), v_s1)));
    }

    /* SW3D_TMB_CHOIRCLD */
    {
        float sp0 = sw3d_wrap01(pt->sub_ph + dt_a[0] * 0.5f);
        float sp1 = sw3d_wrap01(sp0 + dt_a[1] * 0.5f);
        float sp2 = sw3d_wrap01(sp1 + dt_a[2] * 0.5f);
        float sp3 = sw3d_wrap01(sp2 + dt_a[3] * 0.5f);
        pt->sub_ph = sp3;
        float mp0 = sw3d_wrap01(pt->mod_ph + dt_a[0] * 1.5f);
        float mp1 = sw3d_wrap01(mp0 + dt_a[1] * 1.5f);
        float mp2 = sw3d_wrap01(mp1 + dt_a[2] * 1.5f);
        float mp3 = sw3d_wrap01(mp2 + dt_a[3] * 1.5f);
        pt->mod_ph = mp3;
        FL_ALIGN16 float sp_a[4] = { sp0, sp1, sp2, sp3 };
        FL_ALIGN16 float mp_a[4] = { mp0, mp1, mp2, mp3 };
        fl_f32x4_t v_sub = fl_vsin_turns4(fl_vload4(sp_a));
        fl_f32x4_t v_15  = fl_vsin_turns4(fl_vload4(mp_a));
        fl_f32x4_t v_s2  = fl_vsin_turns4(fl_vadd4(v_ph, v_ph));
        fl_f32x4_t v_g15 = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.28f), v_dt), fl_vsplat4(10.0f)), v_0, v_1);
        fl_f32x4_t v_g2  = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.20f), v_dt), fl_vsplat4(12.0f)), v_0, v_1);
        return fl_vfma4(fl_vsplat4(0.52f), v_s1,
               fl_vfma4(fl_vsplat4(0.32f), v_sub,
               fl_vfma4(fl_vmul4(fl_vsplat4(0.26f), v_g15), v_15,
                        fl_vmul4(fl_vmul4(fl_vsplat4(0.22f), v_g2), v_s2))));
    }
}

static void swarm_3d_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    swarm_3d_part_t *pm;
    swarm_3d_vst_t *vs;
    const int16_t *p = t->p;
    float vel01;

    if (ti >= NPART)
        ti %= NPART;
    if (vi >= NVOICE)
        return;

    pm = (swarm_3d_part_t *)ENG_MEM(ti);
    if (!pm->inited)
        sw3d_init_part(pm, p);

    vs = &pm->v[vi];
    vel01 = sw3d_clampf((float)v->vel * (1.0f / 127.0f), 0.10f, 1.0f);
    if (!vs->inited) {
        memset(vs, 0, sizeof *vs);
        vs->inited = 1u;
        vs->rms_env = 0.04f;
        vs->poly_sm = 0.0f; /* snapped on first render block to active_cnt poly_tgt */
    } else {
        vs->dc_xl = vs->dc_yl = vs->dc_xr = vs->dc_yr = 0.0f;
    }
    vs->vel01 = vel01;
    vs->rng = (v->age * 2654435761u) ^ (vi * 2246822519u) ^ 0x57334431u;
    if (vs->rng == 0u)
        vs->rng = 0x13572468u;
    uint32_t p_inc = pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    vs->dt = sw3d_clampf((float)p_inc * (1.0f / 4294967296.0f), 1e-5f, 0.42f);

    sw3d_assign_particles(t, pm, vi, 1);
}

static void swarm_3d_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    swarm_3d_part_t *pm;
    swarm_3d_vst_t *vs;
    const int16_t *p = t->p;
    float fs = (float)FS;
    float inv_fs = 1.0f / fs;
    uint32_t i, j, k;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= NVOICE)
        return;
    if (ti >= NPART)
        ti %= NPART;

    fl_audio_ftz_state_t ftz = fl_audio_ftz_enter();

    pm = (swarm_3d_part_t *)ENG_MEM(ti);
    if (!pm->inited)
        sw3d_init_part(pm, p);
    vs = &pm->v[vi];
    if (!vs->inited)
        swarm_3d_note_on(t, v);

    uint32_t motion = (uint32_t)clamp(p[P_E0], 0, (int)SWARM3D_MOT_N - 1);
    uint32_t timbre = (uint32_t)clamp(p[P_E1], 0, (int)SWARM3D_TMB_N - 1);
    float cut_mod = m ? ((float)m->cutoff * (0.45f / (127.0f * 256.0f))) : 0.0f;
    float shp_mod = m ? ((float)(m->shape - (64 << 8)) * (0.40f / 16384.0f)) : 0.0f;

    float dens_tgt    = sw3d_clampf((float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float scale_tgt   = sw3d_clampf((float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float doppler_tgt = sw3d_clampf((float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f) + shp_mod, 0.0f, 1.0f);
    float air_tgt     = sw3d_clampf((float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f) - cut_mod * 0.45f, 0.0f, 1.0f);
    float mic_tgt     = sw3d_clampf((float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float stereo_tgt  = (p[P_VOICE] == V_MONO)
                      ? 0.0f
                      : sw3d_clampf((float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u)
        base_inc = 1u;
    float dt_v = sw3d_clampf((float)base_inc * (1.0f / 4294967296.0f), 1e-5f, 0.42f);
    vs->dt = dt_v;

    /* Compute currently active voice mask so new_block works cleanly across any voice order/steal */
    uint32_t active_mask = 0u;
    uint32_t active_cnt = 0u;
    for (k = 0u; k < NVOICE; k++) {
        if (t->v[k].active) {
            active_mask |= (1u << k);
            active_cnt++;
        }
    }
    if (active_cnt == 0u) {
        active_mask = (1u << vi);
        active_cnt = 1u;
    }

    int new_block = (pm->rendered_mask == 0u) ||
                    ((pm->rendered_mask & (1u << vi)) != 0u) ||
                    (vi <= pm->last_vi) ||
                    ((pm->rendered_mask & active_mask) == 0u);

    if (new_block) {
        pm->rendered_mask = 0u;
        float dt_blk = (float)n * inv_fs;
        pm->swarm_t += dt_blk;
        if (pm->swarm_t > 8192.0f)
            pm->swarm_t -= 8192.0f;

        if ((uint8_t)motion != pm->prev_motion) {
            pm->prev_motion = (uint8_t)motion;
            for (j = 0u; j < SWARM3D_PARTS; j++)
                pm->p[j].kin_inited = 0u;
        }

        /* Reclaim any particles whose former owner voice finished releasing */
        int need_rebalance = (active_cnt != pm->active_v_cnt);
        if (!need_rebalance) {
            for (j = 0u; j < SWARM3D_PARTS; j++) {
                uint8_t ov = pm->p[j].owner_vi;
                if (ov >= NVOICE || !t->v[ov].active) {
                    need_rebalance = 1;
                    break;
                }
            }
        }
        if (need_rebalance)
            sw3d_assign_particles(t, pm, vi, 0);

        float g_sm = ul_tpt_smooth_G(55.0f, fs / (float)n);
        float dens_c    = ul_tpt_smooth_step(&pm->sm_dens,    dens_tgt,    g_sm);
        float scale_c   = ul_tpt_smooth_step(&pm->sm_scale,   scale_tgt,   g_sm);
        float doppler_c = ul_tpt_smooth_step(&pm->sm_doppler, doppler_tgt, g_sm);
        float air_c     = ul_tpt_smooth_step(&pm->sm_air,     air_tgt,     g_sm);
        float mic_c     = ul_tpt_smooth_step(&pm->sm_mic,     mic_tgt,     g_sm);
        float stereo_c  = ul_tpt_smooth_step(&pm->sm_stereo,  stereo_tgt,  g_sm);

        uint32_t target_parts = 3u + (uint32_t)(dens_c * (float)(SWARM3D_PARTS - 3u) + 0.5f);
        if (target_parts < active_cnt)
            target_parts = active_cnt;
        if (target_parts > SWARM3D_PARTS)
            target_parts = SWARM3D_PARTS;

        for (j = 0u; j < SWARM3D_PARTS; j++) {
            if (pm->p[j].pending_vi == 0xFFu)
                pm->p[j].env_tgt = (j < target_parts) ? 1.0f : 0.0f;
        }

        sw3d_update_kinematics(pm, motion, scale_c, doppler_c, air_c, mic_c, stereo_c,
                               fs, inv_fs, dt_blk, (p[P_VOICE] == V_MONO));
    }

    pm->rendered_mask |= (1u << vi);
    pm->last_vi = (uint8_t)vi;

    /* Ensure this voice always owns at least 1 particle if active */
    uint32_t my_parts = 0u;
    for (j = 0u; j < SWARM3D_PARTS; j++) {
        if (pm->p[j].owner_vi == vi)
            my_parts++;
    }
    if (my_parts == 0u) {
        sw3d_assign_particles(t, pm, vi, 1);
    }

    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float d_amp = (amp1 - amp0) / (float)n;
    float inv_n = 1.0f / (float)n;

    /* Smooth ~2.5 ms fade rate for click-free particle spawn & voice handoff */
    float env_rate = 1.0f - fm_expf(-inv_fs / 0.0028f);
    float vel_g = 0.35f + 0.65f * vs->vel01;
    float poly_tgt = 1.0f / fm_sqrtf(0.10f + 0.90f * (float)active_cnt * (1.0f + 0.05f * (float)(active_cnt - 1u)));
    float poly_rate = 1.0f - fm_expf(-inv_fs / 0.008f);
    float vfs_scale = (float)VOICE_FS * (1.0f / 32768.0f) * 0.54f;

    if (vs->poly_sm <= 0.0f)
        vs->poly_sm = poly_tgt;
    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl;
    float dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    float rms_env = vs->rms_env;
    float poly_sm = vs->poly_sm;

    /* Loop-inverted particle-outer rendering: L1-hot per-particle buffers + 4-lane Hermite ITD & accumulation */
    FL_ALIGN16 float sum_l_blk[CTL];
    FL_ALIGN16 float sum_r_blk[CTL];
    FL_ALIGN16 float act_w_blk[CTL];
    uint8_t my_idx[SWARM3D_PARTS];
    uint32_t my_cnt = 0u;
    for (i = 0u; i < n; i++) {
        sum_l_blk[i] = 0.0f;
        sum_r_blk[i] = 0.0f;
        act_w_blk[i] = 0.0f;
    }
    for (j = 0u; j < SWARM3D_PARTS; j++) {
        if (pm->p[j].owner_vi == vi)
            my_idx[my_cnt++] = (uint8_t)j;
    }

    const fl_f32x4_t v_half = fl_vsplat4(0.5f);
    const fl_f32x4_t v_c15  = fl_vsplat4(1.5f);
    const fl_f32x4_t v_c20  = fl_vsplat4(2.0f);
    const fl_f32x4_t v_c25  = fl_vsplat4(2.5f);
    const fl_f32x4_t v_dlo  = fl_vsplat4(2.0f);
    const fl_f32x4_t v_dhi  = fl_vsplat4(124.0f);
    const fl_f32x4_t v_d64  = fl_vsplat4(64.0f);

    for (uint32_t mi = 0u; mi < my_cnt; mi++) {
        swarm_3d_p_t *pt = &pm->p[my_idx[mi]];
        float d_dop = (pt->dop_cur - pt->dop_prev) * inv_n;
        float d_att = (pt->att_cur - pt->att_prev) * inv_n;
        float d_gl  = (pt->g_l_cur - pt->g_l_prev) * inv_n;
        float d_gr  = (pt->g_r_cur - pt->g_r_prev) * inv_n;
        float d_itd = (pt->itd_cur - pt->itd_prev) * inv_n;
        float base_dt_pt = dt_v * pt->pitch_off;
        float g_air = pt->g_air, g_hsl = pt->g_hs_l, g_hsr = pt->g_hs_r;
        float air_lp = pt->air_lp, hs_lp_l = pt->hs_lp_l, hs_lp_r = pt->hs_lp_r;
        float env_pt = pt->env, env_tgt = pt->env_tgt;
        uint32_t widx = pt->widx;

        if (pt->pending_vi == 0xFFu && env_pt > 1e-4f && env_tgt > 0.5f && (n & 3u) == 0u) {
            float dop_i = pt->dop_prev;
            float att_i = pt->att_prev;
            float gl_i  = pt->g_l_prev;
            float gr_i  = pt->g_r_prev;
            float itd_i = pt->itd_prev;

            for (i = 0u; i < n; i += 4u) {
                FL_ALIGN16 float osc_a[4], env_a[4], att_a[4], gl_a[4], gr_a[4], itd_a[4];
                FL_ALIGN16 float raw_l_a[4], raw_r_a[4], hsl_a[4], hsr_a[4];
                FL_ALIGN16 float dl_y0[4], dl_y1[4], dl_y2[4], dl_y3[4], dl_mu[4];
                FL_ALIGN16 float dr_y0[4], dr_y1[4], dr_y2[4], dr_y3[4], dr_mu[4];
                uint32_t lane;

                for (lane = 0u; lane < 4u; lane++) {
                    env_pt += env_rate * (env_tgt - env_pt);
                    dop_i += d_dop;
                    att_i += d_att;
                    gl_i  += d_gl;
                    gr_i  += d_gr;
                    itd_i += d_itd;
                    env_a[lane] = env_pt;
                    att_a[lane] = att_i;
                    gl_a[lane]  = gl_i;
                    gr_a[lane]  = gr_i;
                    itd_a[lane] = itd_i;
                }
                fl_vstore4(osc_a, sw3d_particle_osc4(pt,
                    base_dt_pt * (dop_i - 3.0f * d_dop),
                    base_dt_pt * (dop_i - 2.0f * d_dop),
                    base_dt_pt * (dop_i - d_dop),
                    base_dt_pt * dop_i,
                    timbre));

                /* Air absorption + ring buffer write (4 serial samples) */
                for (lane = 0u; lane < 4u; lane++) {
                    float sig_att = osc_a[lane] * att_a[lane] * env_a[lane];
                    float v_air = (sig_att - air_lp) * g_air;
                    float y_air = v_air + air_lp;
                    air_lp = y_air + v_air;
                    pt->dly[(widx + lane) & SWARM3D_ITD_MASK] = y_air;
                }

                /* Gather 4x4 Catmull-Rom ITD delay taps for L & R */
                fl_f32x4_t v_itd = fl_vload4(itd_a);
                FL_ALIGN16 float dl_a[4], dr_a[4];
                fl_vstore4(dl_a, fl_vclamp4(fl_vadd4(v_d64, v_itd), v_dlo, v_dhi));
                fl_vstore4(dr_a, fl_vclamp4(fl_vsub4(v_d64, v_itd), v_dlo, v_dhi));
                for (lane = 0u; lane < 4u; lane++) {
                    uint32_t wl = (widx + lane) & SWARM3D_ITD_MASK;
                    float pos_l = (float)wl - dl_a[lane];
                    if (pos_l < 0.0f) pos_l += (float)SWARM3D_ITD_LEN;
                    uint32_t il1 = (uint32_t)pos_l & SWARM3D_ITD_MASK;
                    dl_mu[lane] = pos_l - fm_floorf(pos_l);
                    dl_y0[lane] = pt->dly[(il1 - 1u) & SWARM3D_ITD_MASK];
                    dl_y1[lane] = pt->dly[il1];
                    dl_y2[lane] = pt->dly[(il1 + 1u) & SWARM3D_ITD_MASK];
                    dl_y3[lane] = pt->dly[(il1 + 2u) & SWARM3D_ITD_MASK];

                    float pos_r = (float)wl - dr_a[lane];
                    if (pos_r < 0.0f) pos_r += (float)SWARM3D_ITD_LEN;
                    uint32_t ir1 = (uint32_t)pos_r & SWARM3D_ITD_MASK;
                    dr_mu[lane] = pos_r - fm_floorf(pos_r);
                    dr_y0[lane] = pt->dly[(ir1 - 1u) & SWARM3D_ITD_MASK];
                    dr_y1[lane] = pt->dly[ir1];
                    dr_y2[lane] = pt->dly[(ir1 + 1u) & SWARM3D_ITD_MASK];
                    dr_y3[lane] = pt->dly[(ir1 + 2u) & SWARM3D_ITD_MASK];
                }
                widx = (widx + 4u) & SWARM3D_ITD_MASK;

                /* 4-lane vectorized Catmull-Rom Hermite interpolation (L & R) */
                {
                    fl_f32x4_t y0 = fl_vload4(dl_y0), y1 = fl_vload4(dl_y1), y2 = fl_vload4(dl_y2), y3 = fl_vload4(dl_y3);
                    fl_f32x4_t mu = fl_vload4(dl_mu);
                    fl_f32x4_t c1 = fl_vmul4(v_half, fl_vsub4(y2, y0));
                    fl_f32x4_t c2 = fl_vsub4(fl_vfma4(v_c20, y2, fl_vsub4(y0, fl_vmul4(v_c25, y1))), fl_vmul4(v_half, y3));
                    fl_f32x4_t c3 = fl_vfma4(v_half, fl_vsub4(y3, y0), fl_vmul4(v_c15, fl_vsub4(y1, y2)));
                    fl_vstore4(raw_l_a, fl_vfma4(fl_vfma4(fl_vfma4(c3, mu, c2), mu, c1), mu, y1));
                }
                {
                    fl_f32x4_t y0 = fl_vload4(dr_y0), y1 = fl_vload4(dr_y1), y2 = fl_vload4(dr_y2), y3 = fl_vload4(dr_y3);
                    fl_f32x4_t mu = fl_vload4(dr_mu);
                    fl_f32x4_t c1 = fl_vmul4(v_half, fl_vsub4(y2, y0));
                    fl_f32x4_t c2 = fl_vsub4(fl_vfma4(v_c20, y2, fl_vsub4(y0, fl_vmul4(v_c25, y1))), fl_vmul4(v_half, y3));
                    fl_f32x4_t c3 = fl_vfma4(v_half, fl_vsub4(y3, y0), fl_vmul4(v_c15, fl_vsub4(y1, y2)));
                    fl_vstore4(raw_r_a, fl_vfma4(fl_vfma4(fl_vfma4(c3, mu, c2), mu, c1), mu, y1));
                }

                /* Contralateral head-shadow 1-pole TPT LPF (L & R) */
                for (lane = 0u; lane < 4u; lane++) {
                    float v_hsl = (raw_l_a[lane] - hs_lp_l) * g_hsl;
                    float y_hsl = v_hsl + hs_lp_l;
                    hs_lp_l = y_hsl + v_hsl;
                    hsl_a[lane] = y_hsl;

                    float v_hsr = (raw_r_a[lane] - hs_lp_r) * g_hsr;
                    float y_hsr = v_hsr + hs_lp_r;
                    hs_lp_r = y_hsr + v_hsr;
                    hsr_a[lane] = y_hsr;
                }

                /* 4-lane accumulate into block sum buffers */
                fl_f32x4_t v_env = fl_vload4(env_a);
                fl_vstoreu4(&sum_l_blk[i], fl_vfma4(fl_vload4(hsl_a), fl_vload4(gl_a), fl_vloadu4(&sum_l_blk[i])));
                fl_vstoreu4(&sum_r_blk[i], fl_vfma4(fl_vload4(hsr_a), fl_vload4(gr_a), fl_vloadu4(&sum_r_blk[i])));
                fl_vstoreu4(&act_w_blk[i], fl_vfma4(v_env, v_env, fl_vloadu4(&act_w_blk[i])));
            }
            pt->env = env_pt;
            pt->air_lp = sw3d_flushf(air_lp);
            pt->hs_lp_l = sw3d_flushf(hs_lp_l);
            pt->hs_lp_r = sw3d_flushf(hs_lp_r);
            pt->widx = widx;
        } else {
            /* Exact scalar fallback for fading/handoff particles or non-multiple-of-4 tail */
            for (i = 0u; i < n; i++) {
                float t_blk = ((float)i + 1.0f) * inv_n;
                pt->env += env_rate * (pt->env_tgt - pt->env);
                if (pt->pending_vi != 0xFFu && pt->env <= 0.004f) {
                    pt->owner_vi = pt->pending_vi;
                    pt->pending_vi = 0xFFu;
                    pt->env = 0.0f;
                    pt->env_tgt = 1.0f;
                    break;
                }
                if (pt->env < 1e-4f && pt->env_tgt < 1e-4f) {
                    pt->env = 0.0f;
                    continue;
                }

                float dop_i = pt->dop_prev + (pt->dop_cur - pt->dop_prev) * t_blk;
                float att_i = pt->att_prev + (pt->att_cur - pt->att_prev) * t_blk;
                float gl_i  = pt->g_l_prev + (pt->g_l_cur - pt->g_l_prev) * t_blk;
                float gr_i  = pt->g_r_prev + (pt->g_r_cur - pt->g_r_prev) * t_blk;
                float itd_i = pt->itd_prev + (pt->itd_cur - pt->itd_prev) * t_blk;

                float dt_inst = base_dt_pt * dop_i;
                float osc = sw3d_particle_osc(pt, dt_inst, timbre);
                float sig_att = osc * att_i * pt->env;

                float v_air = (sig_att - pt->air_lp) * pt->g_air;
                float y_air = v_air + pt->air_lp;
                pt->air_lp = sw3d_flushf(y_air + v_air);

                uint32_t wl = pt->widx;
                pt->dly[wl] = y_air;

                float d_l = sw3d_clampf(64.0f + itd_i, 2.0f, 124.0f);
                float d_r = sw3d_clampf(64.0f - itd_i, 2.0f, 124.0f);

                float pos_l = (float)wl - d_l;
                if (pos_l < 0.0f) pos_l += (float)SWARM3D_ITD_LEN;
                uint32_t il1 = (uint32_t)pos_l & SWARM3D_ITD_MASK;
                float mul = pos_l - fm_floorf(pos_l);
                float raw_l = fm_hermite4(mul,
                                          pt->dly[(il1 - 1u) & SWARM3D_ITD_MASK],
                                          pt->dly[il1],
                                          pt->dly[(il1 + 1u) & SWARM3D_ITD_MASK],
                                          pt->dly[(il1 + 2u) & SWARM3D_ITD_MASK]);

                float pos_r = (float)wl - d_r;
                if (pos_r < 0.0f) pos_r += (float)SWARM3D_ITD_LEN;
                uint32_t ir1 = (uint32_t)pos_r & SWARM3D_ITD_MASK;
                float mur = pos_r - fm_floorf(pos_r);
                float raw_r = fm_hermite4(mur,
                                          pt->dly[(ir1 - 1u) & SWARM3D_ITD_MASK],
                                          pt->dly[ir1],
                                          pt->dly[(ir1 + 1u) & SWARM3D_ITD_MASK],
                                          pt->dly[(ir1 + 2u) & SWARM3D_ITD_MASK]);

                pt->widx = (wl + 1u) & SWARM3D_ITD_MASK;

                float v_hsl = (raw_l - pt->hs_lp_l) * pt->g_hs_l;
                float y_hsl = v_hsl + pt->hs_lp_l;
                pt->hs_lp_l = sw3d_flushf(y_hsl + v_hsl);

                float v_hsr = (raw_r - pt->hs_lp_r) * pt->g_hs_r;
                float y_hsr = v_hsr + pt->hs_lp_r;
                pt->hs_lp_r = sw3d_flushf(y_hsr + v_hsr);

                sum_l_blk[i] += y_hsl * gl_i;
                sum_r_blk[i] += y_hsr * gr_i;
                act_w_blk[i] += pt->env * pt->env;
            }
        }
    }

    for (i = 0u; i < n; i++) {
        float sum_l = sum_l_blk[i];
        float sum_r = sum_r_blk[i];
        float active_w = act_w_blk[i];

        /* Overlap-density sqrt compensation keeps 3-particle & 24-particle swarms balanced */
        float norm_d = 1.0f / fm_sqrtf(active_w > 0.35f ? (active_w + 0.45f) : 0.80f);
        float raw_l = sum_l * norm_d;
        float raw_r = sum_r * norm_d;

        /* Gentle adaptive cloud RMS leveler (updates softly, preserves distance/air dynamics) */
        float sq_cur = 0.5f * (raw_l * raw_l + raw_r * raw_r);
        rms_env += 0.00055f * (sq_cur - rms_env);
        float rms_cur = fm_sqrtf(rms_env > 1e-6f ? rms_env : 1e-6f);
        float agc_g = sw3d_clampf(0.64f / (0.08f + rms_cur), 0.75f, 2.75f);

        poly_sm += poly_rate * (poly_tgt - poly_sm);
        float in_l = raw_l * agc_g;
        float in_r = raw_r * agc_g;

        /* 18 Hz DC blocker */
        float dcl = in_l - dc_xl + 0.9965f * dc_yl;
        dc_xl = in_l;
        dc_yl = dcl;
        float dcr = in_r - dc_xr + 0.9965f * dc_yr;
        dc_xr = in_r;
        dc_yr = dcr;

        float sat_l = fm_tanh_adaa1(dcl * 1.45f, &vs->adaa_l_x1, &vs->adaa_l_F1);
        float sat_r = fm_tanh_adaa1(dcr * 1.45f, &vs->adaa_r_x1, &vs->adaa_r_F1);

        float amp_cur = amp0 + d_amp * (float)i;
        float g_voice = amp_cur * vel_g * poly_sm * vfs_scale;
        float vl = sw3d_clampf(sat_l * g_voice, -0.45f, 0.45f);
        float vr = sw3d_clampf(sat_r * g_voice, -0.45f, 0.45f);
#ifdef UNLEASHED_UL_AMBI_VBAP_H
        {
            uint32_t sp_ti = ti & 7u;
            uint8_t sp_m = ul_spatial_cfg[sp_ti].mode;
            if (sp_m == 1u) { /* FOA ACN/SN3D -> MagLS binaural + 4-ch bus */
                float mono = 0.5f * (vl + vr);
                float az = (((float)ul_spatial_cfg[sp_ti].az_q7 - 64.0f) / 64.0f) * 3.14159265f;
                float el = (((float)ul_spatial_cfg[sp_ti].el_q7 - 64.0f) / 64.0f) * 1.5707963f;
                ul_foa_t foa = ul_foa_encode(mono, az, el);
                if (i < UL_FOA_BUS_MAX) {
                    ul_foa_bus[0][i] += foa.w;
                    ul_foa_bus[1][i] += foa.y;
                    ul_foa_bus[2][i] += foa.z;
                    ul_foa_bus[3][i] += foa.x;
                }
                ul_foa_decode_magls_stereo(&foa, &ul_spatial_cfg[sp_ti].magls, &vl, &vr);
            } else if (sp_m == 2u) { /* 2D VBAP equal-power pair (+-30 deg stereo) */
                float mono = 0.5f * (vl + vr);
                float az = (((float)ul_spatial_cfg[sp_ti].az_q7 - 64.0f) / 64.0f) * 1.0471975f;
                float g1 = 0.7071068f, g2 = 0.7071068f;
                (void)ul_vbap_2d(cosf(az), sinf(az), 0.8660254f, 0.5f, 0.8660254f, -0.5f, &g1, &g2);
                vl = mono * g1;
                vr = mono * g2;
            }
        }
#endif
        out_l[i] += vl;
        out_r[i] += vr;
    }

    vs->poly_sm = poly_sm;
    vs->rms_env = sw3d_flushf(rms_env);
    vs->dc_xl = sw3d_flushf(dc_xl);
    vs->dc_yl = sw3d_flushf(dc_yl);
    vs->dc_xr = sw3d_flushf(dc_xr);
    vs->dc_yr = sw3d_flushf(dc_yr);
    fl_audio_ftz_leave(ftz);
}

static void swarm_3d_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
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
    swarm_3d_render_f32(t, v, fl, fr, n, m);

    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]);
        float sf = 0.5f * (fr[i] - fl[i]);
        out[i] += (int32_t)(mf >= 0.0f ? (mf * 32768.0f + 0.5f) : (mf * 32768.0f - 0.5f));
        if (vside) {
            int32_t ss = (int32_t)(sf >= 0.0f ? (sf * 32768.0f + 0.5f) : (sf * 32768.0f - 0.5f));
            vside[i] = ss;
            if (ss != 0)
                has_side = 1;
        }
    }
    if (has_side)
        ul_voice_side_commit();
}

/* 40 Curated Binaural 3D Spatial Particle Swarm Presets (ZERO "INIT"):
 * {MOTION, TIMBRE, DENSITY, SCALE 3D, DOPPLER, AIR ABS, MIC MOVE, STEREO 3D}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t SWARM_3D_PRESETS[N_SWARM_3D_PRESETS] = {
    { "COSMIC:DEITY SCALE", { SW3D_MOT_ORBIT,   SW3D_TMB_CHOIRCLD, 120, 108,  48,  36,  52, 118 }, { 34, 96, 122, 88 }, 14, 0, FX(0, 32, 38, 86), PAT(5)  },
    { "COSMIC:LEVIATHAN 3D",{ SW3D_MOT_ABYSSAL, SW3D_TMB_SUBMASS,  112, 116,  38,  72,  64, 114 }, { 38, 98, 124, 90 }, 16, 0, FX(2, 26, 32, 82), PAT(2)  },
    { "COSMIC:VOID VORTEX", { SW3D_MOT_VORTEX,  SW3D_TMB_METALFM,  124,  92, 106,  48,  78, 122 }, { 22, 94, 118, 82 }, 18, 0, FX(2, 34, 42, 84), PAT(13) },
    { "ORBITING CHOIR 3D",  { SW3D_MOT_ORBIT,   SW3D_TMB_VOXFORM,  108,  64,  44,  28,  46, 116 }, { 28, 96, 120, 78 }, 12, 0, FX(0, 36, 34, 80), PAT(5)  },
    { "ABYSSAL FLUID 3D",   { SW3D_MOT_ABYSSAL, SW3D_TMB_FLUIDDRP, 102,  84,  54,  68,  58, 112 }, { 18, 92, 114, 76 }, 14, 0, FX(0, 28, 44, 82), PAT(7)  },
    { "DOPPLER METEORS",    { SW3D_MOT_FLYTHRU, SW3D_TMB_METALFM,   96,  96, 122,  56,  42, 124 }, {  4, 90, 108, 68 }, 20, 0, FX(2, 24, 48, 74), PAT(13) },
    { "BINAURAL RAIN",      { SW3D_MOT_RAIN3D,  SW3D_TMB_FLUIDDRP, 118,  74,  34,  44,  28, 120 }, {  2, 92, 112, 72 }, 12, 0, FX(0, 26, 42, 84), PAT(7)  },
    { "CHITIN SWARM 3D",    { SW3D_MOT_FLOCK,   SW3D_TMB_CHITIN,   122,  58,  84,  32,  66, 118 }, {  4, 88, 110, 58 }, 22, 0, FX(4, 22, 36, 66), PAT(13) },

    { "SUB ORBITAL MASS",   { SW3D_MOT_ORBIT,   SW3D_TMB_SUBMASS,   84,  42,  24,  34,  18,  92 }, {  2, 84, 112, 38 }, 18, 1, FX(4, 14, 18, 42), PAT(2)  },
    { "KRAKEN TRENCH BASS", { SW3D_MOT_ABYSSAL, SW3D_TMB_SUBMASS,   72,  78,  32,  82,  24,  86 }, {  4, 86, 116, 44 }, 20, 1, FX(6, 16, 20, 48), PAT(2)  },
    { "DARK VORTEX SUB",    { SW3D_MOT_VORTEX,  SW3D_TMB_SUBMASS,   92,  48,  64,  46,  32,  96 }, {  2, 84, 110, 36 }, 22, 1, FX(6, 18, 22, 46), PAT(1)  },
    { "BASS MURMURATION",   { SW3D_MOT_FLOCK,   SW3D_TMB_SUBMASS,   68,  34,  28,  26,  16,  82 }, {  0, 82, 108, 34 }, 16, 1, FX(2, 14, 16, 38), PAT(1)  },

    { "ANGELIC HEADSPACE",  { SW3D_MOT_ORBIT,   SW3D_TMB_CHOIRCLD, 114,  52,  26,  22,  38, 114 }, { 32, 96, 120, 84 }, 10, 0, FX(0, 38, 36, 86), PAT(5)  },
    { "SIREN FLOCK VOX",    { SW3D_MOT_FLOCK,   SW3D_TMB_VOXFORM,  104,  68,  52,  30,  54, 110 }, { 20, 92, 118, 72 }, 14, 0, FX(0, 34, 38, 78), PAT(5)  },
    { "MONK VORTEX 3D",     { SW3D_MOT_VORTEX,  SW3D_TMB_VOXFORM,   96,  88,  42,  62,  36, 106 }, { 26, 94, 120, 76 }, 12, 0, FX(0, 30, 32, 82), PAT(5)  },
    { "HALO FLY-BY CHOIR",  { SW3D_MOT_FLYTHRU, SW3D_TMB_CHOIRCLD, 110,  82,  94,  38,  48, 120 }, { 24, 94, 118, 80 }, 14, 0, FX(0, 36, 44, 84), PAT(6)  },

    { "GLASS ORBIT KEYS",   { SW3D_MOT_ORBIT,   SW3D_TMB_METALFM,   76,  36,  18,  18,  22, 102 }, {  0, 88,  84, 58 }, 16, 0, FX(0, 26, 34, 64), PAT(7)  },
    { "CELESTIAL CHIME 3D", { SW3D_MOT_RAIN3D,  SW3D_TMB_METALFM,   88,  54,  28,  24,  30, 112 }, {  0, 90,  76, 66 }, 14, 0, FX(0, 28, 42, 72), PAT(7)  },
    { "AQUA MARIMBA KEYS",  { SW3D_MOT_FLOCK,   SW3D_TMB_FLUIDDRP,  74,  32,  22,  20,  24,  98 }, {  0, 86,  72, 54 }, 16, 0, FX(0, 24, 36, 62), PAT(7)  },
    { "SPATIAL EP CLOUD",   { SW3D_MOT_ORBIT,   SW3D_TMB_CHOIRCLD,  82,  28,  14,  24,  20,  94 }, {  0, 88,  90, 56 }, 14, 0, FX(0, 28, 30, 60), PAT(5)  },

    { "BINAURAL PLUCK 3D",  { SW3D_MOT_ORBIT,   SW3D_TMB_CHITIN,    64,  38,  34,  22,  26, 108 }, {  0, 82,  58, 52 }, 20, 0, FX(0, 20, 38, 56), PAT(3)  },
    { "DROPLET PLUCK SWM",  { SW3D_MOT_RAIN3D,  SW3D_TMB_FLUIDDRP,  78,  46,  42,  28,  18, 114 }, {  0, 82,  56, 54 }, 18, 0, FX(0, 22, 44, 64), PAT(3)  },
    { "METALLIC HARP 3D",   { SW3D_MOT_FLOCK,   SW3D_TMB_METALFM,   68,  44,  26,  16,  22, 104 }, {  0, 82,  54, 56 }, 18, 0, FX(0, 24, 40, 66), PAT(3)  },
    { "LOCUST PLUCK 3D",    { SW3D_MOT_FLYTHRU, SW3D_TMB_CHITIN,    86,  62,  76,  26,  34, 116 }, {  0, 80,  54, 50 }, 22, 0, FX(2, 18, 36, 54), PAT(3)  },

    { "SWARM LEAD 3D",      { SW3D_MOT_VORTEX,  SW3D_TMB_CHITIN,    88,  40,  58,  20,  44, 104 }, {  4, 88, 114, 46 }, 20, 1, FX(4, 24, 34, 58), PAT(4)  },
    { "HYPERION FLY LEAD",  { SW3D_MOT_FLYTHRU, SW3D_TMB_SUBMASS,   94,  58,  88,  26,  52, 110 }, {  4, 90, 116, 48 }, 22, 1, FX(4, 26, 38, 60), PAT(4)  },
    { "VOX SOLO ORBIT",     { SW3D_MOT_ORBIT,   SW3D_TMB_VOXFORM,   76,  34,  36,  18,  38, 102 }, {  8, 90, 116, 52 }, 16, 1, FX(2, 28, 36, 62), PAT(4)  },
    { "NEURAL BELL LEAD",   { SW3D_MOT_FLOCK,   SW3D_TMB_METALFM,   70,  48,  48,  22,  34,  98 }, {  2, 86, 110, 48 }, 18, 1, FX(2, 24, 38, 58), PAT(4)  },

    { "3D CLOUD CHORDS",    { SW3D_MOT_ORBIT,   SW3D_TMB_CHOIRCLD, 108,  56,  30,  26,  42, 116 }, { 12, 92, 118, 70 }, 14, 0, FX(0, 34, 38, 78), PAT(6)  },
    { "FLOCK BRASS CHORD",  { SW3D_MOT_FLOCK,   SW3D_TMB_SUBMASS,   98,  46,  40,  24,  36, 108 }, { 10, 90, 116, 62 }, 16, 0, FX(2, 28, 30, 68), PAT(6)  },
    { "RAIN CATHEDRAL CHD", { SW3D_MOT_RAIN3D,  SW3D_TMB_VOXFORM,  112,  70,  26,  38,  32, 118 }, { 16, 94, 120, 74 }, 12, 0, FX(0, 32, 40, 84), PAT(6)  },
    { "STARFIELD CHORD 3D", { SW3D_MOT_FLYTHRU, SW3D_TMB_FLUIDDRP, 104,  86,  82,  42,  58, 122 }, { 14, 92, 118, 72 }, 14, 0, FX(0, 34, 44, 80), PAT(6)  },

    { "3D THUNDERCELL",       { SW3D_MOT_VORTEX,  SW3D_TMB_SUBMASS,  120, 112,  84,  74,  68, 120 }, { 18, 98, 114, 92 }, 20, 0, FX(2, 34, 44, 86), PAT(13) },
    { "3D BLIZZARD SWIRL",    { SW3D_MOT_FLYTHRU, SW3D_TMB_CHITIN,   118,  88, 112,  54,  76, 122 }, { 14, 94, 116, 80 }, 18, 0, FX(4, 28, 40, 78), PAT(13) },
    { "3D WATERFALL CAVE",    { SW3D_MOT_RAIN3D,  SW3D_TMB_FLUIDDRP, 126,  94,  24,  62,  22, 116 }, { 10, 96, 120, 86 }, 12, 0, FX(0, 34, 48, 88), PAT(7)  },
    { "3D AURORA CURTAIN",    { SW3D_MOT_ORBIT,   SW3D_TMB_CHOIRCLD, 112,  98,  32,  18,  44, 122 }, { 42, 98, 124, 96 }, 12, 0, FX(0, 38, 44, 90), PAT(5)  },
    { "3D DUST STORM",        { SW3D_MOT_FLOCK,   SW3D_TMB_CHITIN,   116, 102,  72,  68,  58, 114 }, { 28, 94, 114, 84 }, 16, 0, FX(2, 26, 38, 76), PAT(13) },
    { "3D OCEAN DEPTHS",      { SW3D_MOT_ABYSSAL, SW3D_TMB_SUBMASS,  104, 118,  22,  88,  34, 108 }, { 46, 100,126, 98 }, 10, 0, FX(0, 30, 36, 86), PAT(5)  },
    { "3D METEOR SHOWER",     { SW3D_MOT_FLYTHRU, SW3D_TMB_METALFM,  116, 114, 126,  36,  64, 126 }, {  6, 92, 104, 78 }, 22, 0, FX(2, 32, 52, 82), PAT(13) },
    { "3D RAINFOREST CANOPY", { SW3D_MOT_RAIN3D,  SW3D_TMB_FLUIDDRP, 108,  82,  28,  48,  38, 118 }, { 30, 96, 118, 88 }, 14, 0, FX(0, 32, 42, 86), PAT(5)  },
};

static const char *const SWARM_3D_CAT[N_SWARM_3D_PRESETS] = {
    "PAD",   "FX",    "FX",    "VOCAL", "PAD",   "FX",    "FX",    "FX",
    "BASS",  "BASS",  "BASS",  "BASS",  "VOCAL", "VOCAL", "VOCAL", "VOCAL",
    "KEYS",  "KEYS",  "KEYS",  "KEYS",  "PLUCK", "PLUCK", "PLUCK", "PLUCK",
    "LEAD",  "LEAD",  "LEAD",  "LEAD",  "CHORD", "CHORD", "CHORD", "CHORD",
    "FX",    "FX",    "FX",    "PAD",   "FX",    "PAD",   "FX",    "PAD"
};
_Static_assert(NELEM(SWARM_3D_CAT) == NELEM(SWARM_3D_PRESETS), "SWARM_3D_CAT matches presets");

static const engine_t ENG_SWARM_3D = {
    .name       = "SWARM-3D",
    .page_title = { "SWARM-3D", "BINAURAL" },
    .edit = {
        { "MOTION",    F_ENUM, 0, SWARM3D_MOT_N - 1,   0, N_SW3D_MOTION, 0 },
        { "TIMBRE",    F_ENUM, 0, SWARM3D_TMB_N - 1,   0, N_SW3D_TIMBRE, 0 },
        { "DENSITY",   F_PCT,  0, 127,                96, 0,             0 },
        { "SCALE 3D",  F_PCT,  0, 127,                56, 0,             0 },
        { "DOPPLER",   F_PCT,  0, 127,                48, 0,             0 },
        { "AIR ABS",   F_PCT,  0, 127,                42, 0,             0 },
        { "MIC MOVE",  F_PCT,  0, 127,                36, 0,             0 },
        { "STEREO 3D", F_PCT,  0, 127,               108, 0,             0 },
    },
    .presets  = SWARM_3D_PRESETS,
    .npresets = NELEM(SWARM_3D_PRESETS),
    .knob     = { P_E2, P_E3, P_E4, P_E7 },
    .poly     = SWARM3D_POLY,
    .mem      = (uint16_t)sizeof(swarm_3d_part_t),
    .keep     = 0u,
    .note_on  = swarm_3d_note_on,
    .render   = swarm_3d_render,
};

#endif /* UNLEASHED_ENG_SWARM_3D_C */
