/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #78 GLISSON (ENG_GLISSON, ENGI_GLISSON = 78u):
 *   Clean-Room Curtis Roads Glissando Microsound Swarm (float32)
 *
 *   DSP Architecture:
 *     - Up to 16 overlapping pitched microsound grains per voice (16-voice poly = 256 active grains)
 *     - Window Envelopes: Hann, Gaussian, and Tukey microsound windows (selected/blended per timbre & dir)
 *     - Independent Per-Grain Glissando Trajectories (f0 -> f1):
 *         Linear, Exponential, and Parabolic frequency arcs across UP, DOWN, BIPOL, CHORD, RAND, FALL modes
 *     - 5 Grain Timbres (F_ENUM): SINE, FORMNT (harmonic formant table), BELL, BRASS, PULSAR
 *     - FREEZE mode: locks grain pitch trajectories & sustains overlapping cloud buffer with slow drift
 *     - Stereo Panning Jitter (STEREO) + DC blocker + adaptive cloud RMS leveling + ADAA1 soft limiter
 *
 *   Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 *   native ENG_RENDER_F32 float32 + legacy int32 .render wrapper, sizeof(glisson_part_t) <= 16384 B.
 */
#ifndef UNLEASHED_ENG_GLISSON_C
#define UNLEASHED_ENG_GLISSON_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"

#ifndef ENGI_GLISSON
#define ENGI_GLISSON 78u
#endif

#define GLISSON_POLY     16u
#define GLISSON_GRAINS   16u
#define GLISSON_TIMBRE_N 5u
#define GLISSON_DIR_N    6u
#define N_GLISSON_PRESETS 26u

enum {
    GL_TMB_SINE = 0,
    GL_TMB_FORMNT,
    GL_TMB_BELL,
    GL_TMB_BRASS,
    GL_TMB_PULSAR
};

enum {
    GL_DIR_UP = 0,
    GL_DIR_DOWN,
    GL_DIR_BIPOL,
    GL_DIR_CHORD,
    GL_DIR_RAND,
    GL_DIR_FALL
};

enum {
    GL_TRAJ_EXP = 0,
    GL_TRAJ_LIN,
    GL_TRAJ_PARA_UP,
    GL_TRAJ_PARA_DN
};

static const char *const N_GLISSON_TIMBRE[GLISSON_TIMBRE_N] = {
    "SINE", "FORMNT", "BELL", "BRASS", "PULSAR"
};

static const char *const N_GLISSON_DIR[GLISSON_DIR_N] = {
    "UP", "DOWN", "BIPOL", "CHORD", "RAND", "FALL"
};

/* Harmonic formant grain wavetable (128 samples, zero DC, normalized) */
static const float GL_FORMANT_TAB[128] = {
     0.000000f,  0.228612f,  0.435714f,  0.602117f,  0.713004f,  0.760072f,  0.742913f,  0.668868f,
     0.551595f,  0.409018f,  0.260852f,  0.125909f,  0.019553f, -0.049302f, -0.078932f, -0.074415f,
    -0.045786f, -0.005619f,  0.033290f,  0.060405f,  0.069546f,  0.059534f,  0.034183f,  0.001053f,
    -0.031522f, -0.055825f, -0.066402f, -0.060902f, -0.040595f, -0.010252f,  0.023061f,  0.051822f,
     0.069713f,  0.073143f,  0.062003f,  0.039321f,  0.010315f, -0.018991f, -0.043183f, -0.058415f,
    -0.063195f, -0.058438f, -0.047010f, -0.032842f, -0.019801f, -0.010716f, -0.006743f, -0.007243f,
    -0.010143f, -0.012711f, -0.012465f, -0.008005f,  0.000433f,  0.011066f,  0.021167f,  0.028024f,
     0.029842f,  0.026288f,  0.018412f,  0.008161f, -0.002096f, -0.010075f, -0.014320f, -0.014517f,
    -0.011343f, -0.006055f,  0.000108f,  0.006262f,  0.012013f,  0.017254f,  0.021869f,  0.025525f,
     0.027603f,  0.027351f,  0.024189f,  0.018007f,  0.009386f, -0.000376f, -0.009565f, -0.016557f,
    -0.020162f, -0.019937f, -0.016310f, -0.010402f, -0.003681f,  0.002325f,  0.006423f,  0.008023f,
     0.007213f,  0.004628f,  0.001208f, -0.002165f, -0.005018f, -0.007228f, -0.008944f, -0.010427f,
    -0.011906f, -0.013493f, -0.015206f, -0.017045f, -0.018987f, -0.020994f, -0.023027f, -0.025064f,
    -0.027119f, -0.029252f, -0.031582f, -0.034292f, -0.037625f, -0.041862f, -0.047281f, -0.054112f,
    -0.062467f, -0.072271f, -0.083226f, -0.094769f, -0.106072f, -0.116060f, -0.123493f, -0.127084f,
    -0.125634f, -0.118193f, -0.104198f, -0.083585f, -0.056845f, -0.025033f,  0.010200f,  0.046750f
};

static const float GL_CHORD_SEMI[8] = {
    -12.0f, 0.0f, 3.0f, 7.0f, 12.0f, 15.0f, 19.0f, 24.0f
};

typedef struct {
    float   ph;
    float   frm_ph;
    float   f0;
    float   f1;
    float   t;
    float   dt;
    float   pan_l;
    float   pan_r;
    float   amp;
    uint8_t active;
    uint8_t traj;
    uint8_t win;
    uint8_t rsv;
} glisson_grain_t;

typedef struct {
    glisson_grain_t g[GLISSON_GRAINS];
    uint32_t        rng;
    float           spawn_acc;
    float           shep_ph;
    float           freeze_drift;
    float           rms_env;
    float           dc_xl, dc_yl;
    float           dc_xr, dc_yr;
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_r_x1, adaa_r_F1;
    ul_tpt_smooth_t sm_dens;
    ul_tpt_smooth_t sm_glide;
    ul_tpt_smooth_t sm_spread;
    ul_tpt_smooth_t sm_stereo;
    uint8_t         next_slot;
    uint8_t         inited;
    uint8_t         rsv[2];
} glisson_vst_t;

typedef struct {
    glisson_vst_t v[GLISSON_POLY];
    uint32_t      part_seq;
} glisson_part_t;

_Static_assert(sizeof(glisson_part_t) <= 16384u, "GLISSON state over 16384 B");
#ifdef ENG_MEM_FITS
ENG_MEM_FITS("GLISSON", sizeof(glisson_part_t));
#endif

static inline float gl_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float gl_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float gl_wrap01(float x)
{
    x -= fm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

static inline uint32_t gl_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x474C4953u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float gl_uni(uint32_t *s)
{
    return (float)(gl_rng(s) >> 8) * (1.0f / 16777216.0f);
}

static inline float gl_bipo(uint32_t *s)
{
    return gl_uni(s) * 2.0f - 1.0f;
}

static inline float gl_window(float t, uint8_t win_type)
{
    if (t <= 0.0f || t >= 1.0f)
        return 0.0f;
    if (win_type == 1u) {
        /* Smooth Gaussian bell with smooth edge zeroing */
        float u = 2.0f * t - 1.0f;
        float u2 = u * u;
        float edge = 1.0f - u2 * u2;
        return fm_expf(-4.2f * u2) * (edge > 0.0f ? edge : 0.0f);
    }
    if (win_type == 2u) {
        /* Tukey (tapered cosine, alpha = 0.5) */
        if (t < 0.25f) {
            float s = fm_sin_turns(t); /* sin(2*pi*t), t in [0, 0.25) -> 0..1 */
            return s * s;
        }
        if (t > 0.75f) {
            float s = fm_sin_turns(1.0f - t);
            return s * s;
        }
        return 1.0f;
    }
    /* Hann: sin^2(pi*t) = 0.5 * (1 - cos(2*pi*t)) */
    {
        float s = fm_sin_turns(t * 0.5f);
        return s * s;
    }
}

static inline float gl_grain_osc(float ph, float frm_ph, float dt, uint8_t timbre)
{
    float s1 = fm_sin_turns(ph);
    if (timbre == GL_TMB_SINE)
        return s1;
    if (timbre == GL_TMB_FORMNT) {
        if (dt > 0.14f) {
            /* High-register Nyquist-safe blend toward pure sine */
            float k = gl_clampf((0.40f - dt) / 0.26f, 0.0f, 1.0f);
            float pos = ph * 128.0f;
            uint32_t idx = (uint32_t)pos & 127u;
            uint32_t nxt = (idx + 1u) & 127u;
            float frac = pos - fm_floorf(pos);
            float tbl = GL_FORMANT_TAB[idx] + frac * (GL_FORMANT_TAB[nxt] - GL_FORMANT_TAB[idx]);
            return s1 + k * (tbl * 2.15f - s1);
        }
        {
            float pos = ph * 128.0f;
            uint32_t idx = (uint32_t)pos & 127u;
            uint32_t nxt = (idx + 1u) & 127u;
            float frac = pos - fm_floorf(pos);
            return (GL_FORMANT_TAB[idx] + frac * (GL_FORMANT_TAB[nxt] - GL_FORMANT_TAB[idx])) * 2.15f;
        }
    }
    if (timbre == GL_TMB_BELL) {
        float g2 = (dt < 0.16f) ? gl_clampf((0.16f - dt) * 14.0f, 0.0f, 1.0f) : 0.0f;
        float g3 = (dt < 0.09f) ? gl_clampf((0.09f - dt) * 20.0f, 0.0f, 1.0f) : 0.0f;
        return 0.78f * s1
             + 0.34f * g2 * fm_sin_turns(gl_wrap01(frm_ph * 2.756f))
             + 0.20f * g3 * fm_sin_turns(gl_wrap01(frm_ph * 5.404f));
    }
    if (timbre == GL_TMB_BRASS) {
        float g2 = (dt < 0.22f) ? gl_clampf((0.22f - dt) * 10.0f, 0.0f, 1.0f) : 0.0f;
        float g3 = (dt < 0.14f) ? gl_clampf((0.14f - dt) * 14.0f, 0.0f, 1.0f) : 0.0f;
        float g4 = (dt < 0.10f) ? gl_clampf((0.10f - dt) * 18.0f, 0.0f, 1.0f) : 0.0f;
        return 0.72f * s1
             + 0.36f * g2 * fm_sin_turns(gl_wrap01(ph * 2.0f))
             + 0.24f * g3 * fm_sin_turns(gl_wrap01(ph * 3.0f))
             + 0.16f * g4 * fm_sin_turns(gl_wrap01(ph * 4.0f));
    }
    /* GL_TMB_PULSAR: Roads Pulsar synthesis (cosine-windowed formant burst in first duty slice) */
    {
        float duty = (dt < 0.08f) ? 0.54f : gl_clampf(0.54f + (dt - 0.08f) * 2.0f, 0.54f, 0.96f);
        if (ph >= duty)
            return 0.0f;
        float u = ph / duty;
        float env = fm_sin_turns(u * 0.5f);
        float p_env = env * env;
        float g_frm = (dt < 0.12f) ? gl_clampf((0.12f - dt) * 16.0f, 0.0f, 1.0f) : 0.0f;
        float car = fm_sin_turns(gl_wrap01(u * (1.0f + 2.0f * g_frm)));
        return p_env * car * (1.42f / fm_sqrtf(duty));
    }
}

static void glisson_spawn_grain(glisson_vst_t *vs, float base_dt, float grain_ms,
                                float glide_semi, float spread01, uint32_t dir_mode,
                                uint32_t timbre, float stereo01, float init_t)
{
    uint32_t idx = vs->next_slot % GLISSON_GRAINS;
    uint32_t k;
    glisson_grain_t *gr;
    float fs = (float)FS;
    float dur_smp;
    float scatter_semi;
    float g_semi;
    float pan;
    uint8_t traj = GL_TRAJ_EXP;
    uint8_t win = 0u;

    /* Prefer free slot before stealing oldest */
    for (k = 0u; k < GLISSON_GRAINS; k++) {
        uint32_t cand = (vs->next_slot + k) % GLISSON_GRAINS;
        if (!vs->g[cand].active) {
            idx = cand;
            break;
        }
    }
    vs->next_slot = (uint8_t)((idx + 1u) % GLISSON_GRAINS);
    gr = &vs->g[idx];

    /* Pitch scatter around played note */
    if (dir_mode == GL_DIR_CHORD) {
        /* v5.38: preserve exact harmonic chord intervals (do not crush into microtonal clusters by spread01) */
        uint32_t ci = (gl_rng(&vs->rng) >> 24) & 7u;
        float max_span = (spread01 < 0.25f) ? 2.0f : (spread01 < 0.60f ? 5.0f : 8.0f);
        uint32_t c_idx = (uint32_t)((float)ci * max_span * (1.0f / 8.0f));
        float det = gl_bipo(&vs->rng) * (0.08f * spread01);
        scatter_semi = GL_CHORD_SEMI[c_idx & 7u] + det;
    } else if (dir_mode == GL_DIR_UP || dir_mode == GL_DIR_DOWN) {
        /* v5.38: exact Shepard octave intervals (-1, 0, +1 oct) without non-octave microtonal skew */
        float oct_k = (spread01 > 0.20f) ? fm_floorf(gl_uni(&vs->rng) * 3.0f - 1.0f) : 0.0f;
        scatter_semi = oct_k * 12.0f + gl_bipo(&vs->rng) * (0.06f * spread01);
    } else {
        scatter_semi = gl_bipo(&vs->rng) * (spread01 * 18.0f);
    }

    /* Per-grain glissando direction & trajectory (v5.38: fix double-negative bug in GL_DIR_DOWN) */
    if (dir_mode == GL_DIR_UP) {
        g_semi = fm_fabsf(glide_semi);
        traj = GL_TRAJ_EXP;
        win = 0u;
    } else if (dir_mode == GL_DIR_DOWN) {
        g_semi = -fm_fabsf(glide_semi);
        traj = GL_TRAJ_EXP;
        win = 0u;
    } else if (dir_mode == GL_DIR_BIPOL) {
        float sgn = (idx & 1u) ? 1.0f : -1.0f;
        g_semi = glide_semi * sgn * (0.55f + 0.55f * gl_uni(&vs->rng));
        traj = (idx & 2u) ? GL_TRAJ_EXP : GL_TRAJ_LIN;
        win = 1u;
    } else if (dir_mode == GL_DIR_CHORD) {
        float sgn = ((gl_rng(&vs->rng) >> 16) & 1u) ? 1.0f : -1.0f;
        g_semi = glide_semi * 0.45f * sgn;
        traj = GL_TRAJ_PARA_DN;
        win = 2u;
    } else if (dir_mode == GL_DIR_FALL) {
        g_semi = -fm_fabsf(glide_semi) * (0.65f + 0.65f * gl_uni(&vs->rng));
        traj = GL_TRAJ_PARA_UP;
        win = 1u;
    } else {
        /* GL_DIR_RAND */
        g_semi = glide_semi * gl_bipo(&vs->rng) * 1.25f;
        traj = (uint8_t)(gl_rng(&vs->rng) & 3u);
        win = (uint8_t)((gl_rng(&vs->rng) >> 8) % 3u);
    }
    if (timbre == GL_TMB_PULSAR)
        win = 2u;

    float f0 = base_dt * fm_exp2f(scatter_semi * (1.0f / 12.0f));
    float f1 = f0 * fm_exp2f(g_semi * (1.0f / 12.0f));
    f0 = gl_clampf(f0, 0.00018f, 0.43f);
    f1 = gl_clampf(f1, 0.00018f, 0.43f);

    /* Slight randomized grain duration (+-20%) avoids mechanical comb-filtering */
    dur_smp = gl_clampf(grain_ms * (0.82f + 0.36f * gl_uni(&vs->rng)) * 0.001f * fs, 128.0f, 16000.0f);

    /* Constant-power stereo pan jitter */
    pan = 0.5f + 0.46f * stereo01 * gl_bipo(&vs->rng);
    pan = gl_clampf(pan, 0.03f, 0.97f);

    gr->ph     = gl_uni(&vs->rng);
    gr->frm_ph = gl_uni(&vs->rng);
    gr->f0     = f0;
    gr->f1     = f1;
    gr->t      = gl_clampf(init_t, 0.0f, 0.92f);
    gr->dt     = 1.0f / dur_smp;
    gr->pan_l  = fm_cosf(pan * (FM_PI * 0.5f));
    gr->pan_r  = fm_sinf(pan * (FM_PI * 0.5f));
    gr->amp    = 0.72f + 0.40f * gl_uni(&vs->rng);
    gr->active = 1u;
    gr->traj   = traj;
    gr->win    = win;
}

static void glisson_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    glisson_part_t *gp;
    glisson_vst_t *vs;
    const int16_t *p = t->p;
    uint32_t k;

    if (vi >= GLISSON_POLY)
        return;
    gp = (glisson_part_t *)ENG_MEM(ti);
    vs = &gp->v[vi];

    memset(vs, 0, sizeof *vs);
    gp->part_seq++;
    vs->rng = (v->age * 2654435761u) ^ ((ti + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ (gp->part_seq * 0x517CC1B7u) ^ 0x474C4953u;
    vs->rms_env = 0.08f;
    vs->inited = 1u;

    float dens01   = (float)clamp(p[P_E0], 0, 127) * (1.0f / 127.0f);
    float grain_ms = 14.0f + 220.0f * fm_powf((float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f), 1.45f);
    float glide_s  = (float)clamp(p[P_E2], -64, 63) * (24.0f / 63.0f);
    float spread01 = (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f);
    uint32_t tmb   = (uint32_t)clamp(p[P_E4], 0, (int)GLISSON_TIMBRE_N - 1);
    uint32_t dir   = (uint32_t)clamp(p[P_E5], 0, (int)GLISSON_DIR_N - 1);
    float ster01   = (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f);
    if (p[P_VOICE] == V_MONO)
        ster01 = 0.0f;

    ul_tpt_smooth_snap(&vs->sm_dens,   dens01);
    ul_tpt_smooth_snap(&vs->sm_glide,  glide_s);
    ul_tpt_smooth_snap(&vs->sm_spread, spread01);
    ul_tpt_smooth_snap(&vs->sm_stereo, ster01);

    uint32_t inc = pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    float base_dt = gl_clampf((float)inc * (1.0f / 4294967296.0f), 0.00025f, 0.40f);

    /* Seed 4 staggered initial grains so attack is immediate & phase-rich across chords */
    for (k = 0u; k < 4u; k++) {
        glisson_spawn_grain(vs, base_dt, grain_ms, glide_s, spread01, dir, tmb, ster01, (float)k * 0.18f);
    }
    vs->spawn_acc = 0.5f;
}

static void glisson_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    glisson_part_t *gp;
    glisson_vst_t *vs;
    const int16_t *p = t->p;
    float fs = (float)FS;
    float inv_fs = 1.0f / fs;
    uint32_t i, k;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= GLISSON_POLY)
        return;

    gp = (glisson_part_t *)ENG_MEM(ti);
    vs = &gp->v[vi];
    if (!vs->inited)
        glisson_note_on(t, v);

    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;
    float cut_mod   = m ? ((float)m->cutoff * (0.40f / (127.0f * 256.0f))) : 0.0f;

    float dens_tgt   = gl_clampf((float)clamp(p[P_E0], 0, 127) * (1.0f / 127.0f) + shape_mod * 0.35f, 0.0f, 1.0f);
    float gm_norm    = (float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f);
    float grain_ms   = 14.0f + 220.0f * gm_norm * fm_sqrtf(gm_norm + 0.001f);
    float glide_tgt  = gl_clampf((float)clamp(p[P_E2], -64, 63) * (24.0f / 63.0f), -24.0f, 24.0f);
    /* v5.38: decouple fenv (cut_mod) from pitch glide direction; use it for grain spectral brightness/level */
    float brt_mod    = gl_clampf(0.85f + cut_mod * 0.45f, 0.50f, 1.35f);
    float spread_tgt = gl_clampf((float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    uint32_t timbre  = (uint32_t)clamp(p[P_E4], 0, (int)GLISSON_TIMBRE_N - 1);
    uint32_t dir_mode = (uint32_t)clamp(p[P_E5], 0, (int)GLISSON_DIR_N - 1);
    float freeze01   = (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f);
    float stereo_tgt = (p[P_VOICE] == V_MONO) ? 0.0f : ((float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f));
    int frozen       = (freeze01 >= 0.50f);

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u)
        base_inc = 1u;
    float base_dt = gl_clampf((float)base_inc * (1.0f / 4294967296.0f), 0.00025f, 0.40f);

    float g_sm = ul_tpt_smooth_G(65.0f, fs);
    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float d_amp = (amp1 - amp0) / (float)n;
    /* Calibrated for C2/C4/C6 + 4-note chord RMS ~ 0.08..0.22 and peak <= 0.55 */
    float vfs_scale = (float)VOICE_FS * (1.0f / 32768.0f) * 0.235f;

    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl;
    float dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    float rms_env = vs->rms_env;

    for (i = 0u; i < n; i++) {
        float dens_cur   = ul_tpt_smooth_step(&vs->sm_dens,   dens_tgt,   g_sm);
        float glide_cur  = ul_tpt_smooth_step(&vs->sm_glide,  glide_tgt,  g_sm);
        float spread_cur = ul_tpt_smooth_step(&vs->sm_spread, spread_tgt, g_sm);
        float stereo_cur = ul_tpt_smooth_step(&vs->sm_stereo, stereo_tgt, g_sm);

        /* Grain spawn scheduler (8 Hz sparse droplets up to 115 Hz dense microsound swarm) */
        if (!frozen) {
            float spawn_hz = 8.0f + 107.0f * dens_cur * dens_cur;
            vs->spawn_acc += spawn_hz * inv_fs;
            if (vs->spawn_acc >= 1.0f) {
                vs->spawn_acc -= 1.0f;
                if (vs->spawn_acc > 1.0f)
                    vs->spawn_acc = 0.0f;
                glisson_spawn_grain(vs, base_dt, grain_ms, glide_cur, spread_cur,
                                    dir_mode, timbre, stereo_cur, 0.0f);
            }
        } else {
            /* Gentle spectral freeze shimmer drift */
            vs->freeze_drift += 0.35f * inv_fs;
            if (vs->freeze_drift >= 1.0f) vs->freeze_drift -= 1.0f;
        }

        float sum_l = 0.0f;
        float sum_r = 0.0f;
        float active_w = 0.0f;

        for (k = 0u; k < GLISSON_GRAINS; k++) {
            glisson_grain_t *gr = &vs->g[k];
            if (!gr->active)
                continue;

            float t_cur = gr->t;
            float env;
            float dt_inst;

            if (frozen) {
                /* Hold frozen grains open near peak window with micro-drift */
                float t_hold = 0.32f + 0.36f * (0.5f + 0.5f * fm_sin_turns(gl_wrap01(vs->freeze_drift + (float)k * 0.0625f)));
                env = fm_maxf(gl_window(t_hold, gr->win), 0.72f);
                dt_inst = gr->f0 + (gr->f1 - gr->f0) * t_cur;
            } else {
                env = gl_window(t_cur, gr->win);
                float u_traj;
                if (gr->traj == GL_TRAJ_LIN) {
                    u_traj = t_cur;
                    dt_inst = gr->f0 + (gr->f1 - gr->f0) * u_traj;
                } else if (gr->traj == GL_TRAJ_PARA_UP) {
                    u_traj = t_cur * t_cur;
                    dt_inst = gr->f0 + (gr->f1 - gr->f0) * u_traj;
                } else if (gr->traj == GL_TRAJ_PARA_DN) {
                    float r = 1.0f - t_cur;
                    u_traj = 1.0f - r * r;
                    dt_inst = gr->f0 + (gr->f1 - gr->f0) * u_traj;
                } else {
                    /* v5.28: Fast exponential glissando trajectory: f0 * exp2(t * log2(f1/f0)) */
                    float ratio = gr->f1 / (gr->f0 > 1e-5f ? gr->f0 : 1e-5f);
                    dt_inst = gr->f0 * fm_exp2f(t_cur * fm_log2f(ratio > 1e-3f ? ratio : 1e-3f));
                }
                gr->t += gr->dt;
                if (gr->t >= 1.0f)
                    gr->active = 0u;
            }

            dt_inst = gl_clampf(dt_inst, 0.00018f, 0.43f);
            gr->ph = gl_wrap01(gr->ph + dt_inst);
            gr->frm_ph = gl_wrap01(gr->frm_ph + dt_inst);

            float sig = gl_grain_osc(gr->ph, gr->frm_ph, dt_inst, (uint8_t)timbre) * env * gr->amp;
            sum_l += sig * gr->pan_l;
            sum_r += sig * gr->pan_r;
            active_w += env * env;
        }

        /* Overlap-density sqrt compensation keeps 1-grain drops & 16-grain clouds equally punchy */
        float norm_ov = 1.0f / fm_sqrtf(active_w > 0.35f ? (active_w + 0.40f) : 0.75f);
        float raw_l = sum_l * norm_ov;
        float raw_r = sum_r * norm_ov;

        /* Gentle adaptive cloud RMS leveler (~35 ms) */
        float sq_cur = 0.5f * (raw_l * raw_l + raw_r * raw_r);
        rms_env += 0.00085f * (sq_cur - rms_env);
        float rms_cur = fm_sqrtf(rms_env > 1e-6f ? rms_env : 1e-6f);
        float agc_g = gl_clampf(0.58f / (0.08f + rms_cur), 0.75f, 2.25f) * brt_mod;

        float in_l = raw_l * agc_g;
        float in_r = raw_r * agc_g;

        float dcl = in_l - dc_xl + 0.9965f * dc_yl;
        dc_xl = in_l;
        dc_yl = dcl;
        float dcr = in_r - dc_xr + 0.9965f * dc_yr;
        dc_xr = in_r;
        dc_yr = dcr;

        float sat_l = fm_tanh_adaa1(dcl * 1.45f, &vs->adaa_l_x1, &vs->adaa_l_F1);
        float sat_r = fm_tanh_adaa1(dcr * 1.45f, &vs->adaa_r_x1, &vs->adaa_r_F1);

        float amp_cur = amp0 + d_amp * (float)i;
        float g_voice = amp_cur * vfs_scale;
        out_l[i] += gl_clampf(sat_l * g_voice, -0.50f, 0.50f);
        out_r[i] += gl_clampf(sat_r * g_voice, -0.50f, 0.50f);
    }

    vs->rms_env = gl_flushf(rms_env);
    vs->dc_xl = gl_flushf(dc_xl);
    vs->dc_yl = gl_flushf(dc_yl);
    vs->dc_xr = gl_flushf(dc_xr);
    vs->dc_yr = gl_flushf(dc_yr);
}

static void glisson_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    uint32_t i;

    if (!out || n == 0u || n > CTL)
        return;
    for (i = 0u; i < n; i++)
        fl[i] = fr[i] = 0.0f;
    glisson_render_f32(t, v, fl, fr, n, m);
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

/* 26 Curated Curtis Roads Glissando Microsound Presets (ZERO "INIT"):
 * {DENSITY, GRAIN_MS, GLIDEAMT, SPREAD, TIMBRE, DIR, FREEZE, STEREO}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t GLISSON_PRESETS[N_GLISSON_PRESETS] = {
    { "CURTIS CLOUDS", {  84,  68,  26,  42, GL_TMB_FORMNT, GL_DIR_BIPOL,  0,  96 }, { 28, 94, 118, 82 }, 18, 0, FX(0, 34, 38, 80), PAT(5)  },
    { "SWARM SHIMMER", { 112,  52,  34,  58, GL_TMB_SINE,   GL_DIR_UP,     0, 108 }, { 32, 96, 120, 86 }, 14, 0, FX(0, 42, 40, 86), PAT(5)  },
    { "RISER SHEPARD", {  96, 118,  20,  84, GL_TMB_SINE,   GL_DIR_UP,     0,  96 }, { 24, 94, 118, 74 }, 22, 0, FX(2, 30, 34, 76), PAT(6)  },
    { "RAINDROPS",   {  48,  28, -22,  64, GL_TMB_SINE,   GL_DIR_FALL,   0, 112 }, {  0, 68,   0, 44 }, 16, 0, FX(0, 24, 44, 78), PAT(7)  },
    { "LASER INSECTS", {  92,  22, -52,  52, GL_TMB_PULSAR, GL_DIR_RAND,   0, 104 }, {  2, 88, 112, 48 }, 28, 0, FX(4, 22, 36, 60), PAT(13) },
    { "CRYSTAL CHIME", {  62,  64,  10,  58, GL_TMB_BELL,   GL_DIR_CHORD,  0, 100 }, {  0, 82,   0, 72 }, 20, 0, FX(0, 28, 38, 84), PAT(7)  },
    { "HARP GLISS",  {  78,  46,  14,  68, GL_TMB_BELL,   GL_DIR_CHORD,  0,  92 }, {  0, 78,   0, 56 }, 24, 0, FX(0, 24, 34, 72), PAT(3)  },
    { "VIOLIN ARC",  {  88,  92,  12,  22, GL_TMB_FORMNT, GL_DIR_BIPOL,  0,  74 }, { 24, 92, 118, 64 }, 16, 0, FX(0, 28, 24, 68), PAT(5)  },
    { "WATERFALL",   { 118,  42, -38,  84, GL_TMB_FORMNT, GL_DIR_FALL,   0, 116 }, { 14, 94, 118, 76 }, 18, 0, FX(0, 32, 36, 82), PAT(5)  },
    { "PULSAR GLISS", {  76,  38,  40,  28, GL_TMB_PULSAR, GL_DIR_UP,     0,  84 }, {  4, 88, 114, 46 }, 26, 1, FX(4, 22, 30, 54), PAT(4)  },
    { "MARTIAN CHOIR", {  86,  84,  16,  34, GL_TMB_FORMNT, GL_DIR_CHORD,  0,  96 }, { 26, 94, 118, 76 }, 18, 0, FX(0, 36, 36, 80), PAT(5)  },
    { "ICE SHARDS",  {  68,  32,  44,  76, GL_TMB_BELL,   GL_DIR_RAND,   0, 118 }, {  0, 90, 102, 72 }, 22, 0, FX(0, 26, 42, 82), PAT(7)  },
    { "MONSOON BREEZE", { 104, 102, -16,  62, GL_TMB_SINE,   GL_DIR_BIPOL,  0, 112 }, { 34, 96, 120, 86 }, 12, 0, FX(0, 38, 34, 84), PAT(5)  },
    { "GLASS PLUCK", {  56,  30, -24,  32, GL_TMB_BELL,   GL_DIR_DOWN,   0,  88 }, {  0, 62,   0, 42 }, 24, 0, FX(0, 20, 34, 68), PAT(3)  },

    { "COSMIC DRIFT", {  74, 114,  20,  68, GL_TMB_SINE,   GL_DIR_BIPOL,  0, 108 }, { 40, 98, 122, 92 }, 14, 0, FX(0, 44, 42, 88), PAT(5)  },
    { "BUBBLE SWARM", {  98,  26,  38,  54, GL_TMB_SINE,   GL_DIR_UP,     0, 102 }, {  4, 90, 114, 54 }, 20, 0, FX(0, 26, 36, 70), PAT(4)  },
    { "CHORD CLOUD", {  90,  76,  10,  78, GL_TMB_BRASS,  GL_DIR_CHORD,  0, 104 }, { 22, 94, 118, 74 }, 18, 0, FX(0, 34, 32, 76), PAT(6)  },
    { "SUB GLIDE",   {  64,  66, -28,  16, GL_TMB_BRASS,  GL_DIR_DOWN,   0,  36 }, {  4, 84, 114, 38 }, 26, 1, FX(6, 12, 14, 30), PAT(2)  },
    { "NEON PULSAR", {  82,  34, -36,  42, GL_TMB_PULSAR, GL_DIR_BIPOL,  0,  94 }, {  2, 88, 114, 48 }, 28, 0, FX(4, 28, 36, 62), PAT(1)  },
    { "FROST BELL",  {  54,  72,  14,  38, GL_TMB_BELL,   GL_DIR_UP,     0,  96 }, {  2, 94, 110, 80 }, 18, 0, FX(0, 30, 38, 84), PAT(7)  },
    { "SILK BOWS",   {  94, 108,   8,  28, GL_TMB_FORMNT, GL_DIR_UP,     0,  82 }, { 32, 96, 120, 78 }, 14, 0, FX(0, 34, 28, 74), PAT(5)  },
    { "CYBER BIRDS", {  66,  24,  54,  88, GL_TMB_PULSAR, GL_DIR_RAND,   0, 120 }, {  2, 90, 110, 56 }, 24, 0, FX(2, 24, 42, 74), PAT(13) },
    { "STARDUST",    { 108,  48,  24,  92, GL_TMB_BELL,   GL_DIR_CHORD,  0, 118 }, { 24, 96, 118, 84 }, 16, 0, FX(0, 40, 44, 88), PAT(5)  },
    { "WIND HARP",   {  72,  80,  16,  60, GL_TMB_FORMNT, GL_DIR_CHORD,  0,  98 }, { 20, 94, 116, 76 }, 18, 0, FX(0, 32, 36, 78), PAT(6)  },
    { "FREEZE MIST", {  90,  88,  18,  52, GL_TMB_FORMNT, GL_DIR_BIPOL, 96, 108 }, { 26, 96, 120, 86 }, 14, 0, FX(0, 40, 38, 86), PAT(5)  },
    { "TEARDROP",    {  52,  40, -32,  26, GL_TMB_SINE,   GL_DIR_FALL,   0,  90 }, {  0, 66,   0, 46 }, 20, 0, FX(0, 24, 38, 76), PAT(3)  }
};

static const char *const GLISSON_CAT[N_GLISSON_PRESETS] = {
    "PAD",   "PAD",  "FX",    "PLUCK", "FX",    "KEYS",  "PLUCK", "STRING",
    "FX",    "LEAD", "VOCAL", "KEYS",  "PAD",   "PLUCK",
    "PAD",   "FX",   "CHORD", "BASS",  "LEAD",  "KEYS",  "STRING","FX",
    "PAD",   "KEYS", "PAD",   "PLUCK"
};
_Static_assert(NELEM(GLISSON_CAT) == NELEM(GLISSON_PRESETS), "GLISSON_CAT matches presets");

static const engine_t ENG_GLISSON = {
    .name       = "GLISSON",
    .page_title = { "SWARM", "TRAJECTORY" },
    .edit = {
        { "DENSITY",  F_PCT,   0,                127, 68, 0,               0 },
        { "GRAIN MS", F_PCT,   0,                127, 54, 0,               0 },
        { "GLIDEAMT", F_BIPCT,-64,                63, 32, 0,               0 },
        { "SPREAD",   F_PCT,   0,                127, 36, 0,               0 },
        { "TIMBRE",   F_ENUM,  0, GLISSON_TIMBRE_N - 1, 1, N_GLISSON_TIMBRE, 0 },
        { "DIR",      F_ENUM,  0, GLISSON_DIR_N - 1,    0, N_GLISSON_DIR,    0 },
        { "FREEZE",   F_PCT,   0,                127,  0, 0,               0 },
        { "STEREO",   F_PCT,   0,                127, 84, 0,               0 },
    },
    .presets  = GLISSON_PRESETS,
    .npresets = NELEM(GLISSON_PRESETS),
    .knob     = { P_E0, P_E2, P_E3, P_E1 },
    .poly     = GLISSON_POLY,
    .mem      = (uint16_t)sizeof(glisson_part_t),
    .keep     = 0u,
    .note_on  = glisson_note_on,
    .render   = glisson_render,
};

#endif /* UNLEASHED_ENG_GLISSON_C */
