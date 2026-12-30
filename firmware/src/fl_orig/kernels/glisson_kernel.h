/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #78 GLISSON Microsound Swarm Synthesizer (float32).
 *   - Up to 16 overlapping pitched microsound grains per voice
 *   - Hann, Gaussian, and Tukey microsound windows
 *   - Independent per-grain linear/exp/parabolic glissando trajectories
 *   - 5 timbres: SINE, FORMNT, BELL, BRASS, PULSAR + FREEZE shimmer mode
 *   - Stereo panning jitter, DC blocker, adaptive cloud RMS leveling & ADAA1 limiter
 * Zero globals, zero heap, zero dependency on Felucca core headers. */
#ifndef FL_ORIG_GLISSON_KERNEL_H
#define FL_ORIG_GLISSON_KERNEL_H

#include "../fl_orig_dsp.h"
#include "../fl_orig_wdf.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_GLISSON_GRAINS   16u
#define FL_GLISSON_TIMBRE_N 5u
#define FL_GLISSON_DIR_N    6u

enum {
    FL_GL_TMB_SINE = 0,
    FL_GL_TMB_FORMNT,
    FL_GL_TMB_BELL,
    FL_GL_TMB_BRASS,
    FL_GL_TMB_PULSAR
};

enum {
    FL_GL_DIR_UP = 0,
    FL_GL_DIR_DOWN,
    FL_GL_DIR_BIPOL,
    FL_GL_DIR_CHORD,
    FL_GL_DIR_RAND,
    FL_GL_DIR_FALL
};

enum {
    FL_GL_TRAJ_EXP = 0,
    FL_GL_TRAJ_LIN,
    FL_GL_TRAJ_PARA_UP,
    FL_GL_TRAJ_PARA_DN
};

static const float FL_GL_FORMANT_TAB[128] = {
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

static const float FL_GL_CHORD_SEMI[8] = {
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
} fl_glisson_grain_t;

typedef struct {
    fl_glisson_grain_t g[FL_GLISSON_GRAINS];
    uint32_t           rng;
    float              spawn_acc;
    float              shep_ph;
    float              freeze_drift;
    float              rms_env;
    float              dc_xl, dc_yl;
    float              dc_xr, dc_yr;
    float              adaa_l_x1, adaa_l_F1;
    float              adaa_r_x1, adaa_r_F1;
    fl_tpt_smooth_t    sm_dens;
    fl_tpt_smooth_t    sm_glide;
    fl_tpt_smooth_t    sm_spread;
    fl_tpt_smooth_t    sm_stereo;
    uint8_t            next_slot;
    uint8_t            inited;
    uint8_t            rsv[2];
} fl_glisson_vst_t;

static inline float fl_gl_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) return 0.0f;
    return flm_flush(x);
}

static inline float fl_gl_wrap01(float x)
{
    x -= flm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

static inline uint32_t fl_gl_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x474C4953u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float fl_gl_uni(uint32_t *s)
{
    return (float)(fl_gl_rng(s) >> 8) * (1.0f / 16777216.0f);
}

static inline float fl_gl_bipo(uint32_t *s)
{
    return fl_gl_uni(s) * 2.0f - 1.0f;
}

static inline float fl_gl_window(float t, uint8_t win_type)
{
    if (t <= 0.0f || t >= 1.0f) return 0.0f;
    if (win_type == 1u) {
        float u = 2.0f * t - 1.0f;
        float u2 = u * u;
        float edge = 1.0f - u2 * u2;
        return flm_expf(-4.2f * u2) * (edge > 0.0f ? edge : 0.0f);
    }
    if (win_type == 2u) {
        if (t < 0.25f) {
            float s = flm_sin_turns(t);
            return s * s;
        }
        if (t > 0.75f) {
            float s = flm_sin_turns(1.0f - t);
            return s * s;
        }
        return 1.0f;
    }
    {
        float s = flm_sin_turns(t * 0.5f);
        return s * s;
    }
}

static inline float fl_gl_grain_osc(float ph, float frm_ph, float dt, uint8_t timbre)
{
    float s1 = flm_sin_turns(ph);
    if (timbre == FL_GL_TMB_SINE)
        return s1;
    if (timbre == FL_GL_TMB_FORMNT) {
        if (dt > 0.14f) {
            float k = flm_clampf((0.40f - dt) / 0.26f, 0.0f, 1.0f);
            float pos = ph * 128.0f;
            uint32_t idx = (uint32_t)pos & 127u;
            uint32_t nxt = (idx + 1u) & 127u;
            float frac = pos - flm_floorf(pos);
            float tbl = FL_GL_FORMANT_TAB[idx] + frac * (FL_GL_FORMANT_TAB[nxt] - FL_GL_FORMANT_TAB[idx]);
            return s1 + k * (tbl * 2.15f - s1);
        }
        {
            float pos = ph * 128.0f;
            uint32_t idx = (uint32_t)pos & 127u;
            uint32_t nxt = (idx + 1u) & 127u;
            float frac = pos - flm_floorf(pos);
            return (FL_GL_FORMANT_TAB[idx] + frac * (FL_GL_FORMANT_TAB[nxt] - FL_GL_FORMANT_TAB[idx])) * 2.15f;
        }
    }
    if (timbre == FL_GL_TMB_BELL) {
        float g2 = (dt < 0.16f) ? flm_clampf((0.16f - dt) * 14.0f, 0.0f, 1.0f) : 0.0f;
        float g3 = (dt < 0.09f) ? flm_clampf((0.09f - dt) * 20.0f, 0.0f, 1.0f) : 0.0f;
        return 0.78f * s1
             + 0.34f * g2 * flm_sin_turns(fl_gl_wrap01(frm_ph * 2.756f))
             + 0.20f * g3 * flm_sin_turns(fl_gl_wrap01(frm_ph * 5.404f));
    }
    if (timbre == FL_GL_TMB_BRASS) {
        float g2 = (dt < 0.22f) ? flm_clampf((0.22f - dt) * 10.0f, 0.0f, 1.0f) : 0.0f;
        float g3 = (dt < 0.14f) ? flm_clampf((0.14f - dt) * 14.0f, 0.0f, 1.0f) : 0.0f;
        float g4 = (dt < 0.10f) ? flm_clampf((0.10f - dt) * 18.0f, 0.0f, 1.0f) : 0.0f;
        return 0.72f * s1
             + 0.36f * g2 * flm_sin_turns(fl_gl_wrap01(ph * 2.0f))
             + 0.24f * g3 * flm_sin_turns(fl_gl_wrap01(ph * 3.0f))
             + 0.16f * g4 * flm_sin_turns(fl_gl_wrap01(ph * 4.0f));
    }
    {
        float duty = (dt < 0.08f) ? 0.54f : flm_clampf(0.54f + (dt - 0.08f) * 2.0f, 0.54f, 0.96f);
        if (ph >= duty) return 0.0f;
        float u = ph / duty;
        float env = flm_sin_turns(u * 0.5f);
        float p_env = env * env;
        float g_frm = (dt < 0.12f) ? flm_clampf((0.12f - dt) * 16.0f, 0.0f, 1.0f) : 0.0f;
        float car = flm_sin_turns(fl_gl_wrap01(u * (1.0f + 2.0f * g_frm)));
        return p_env * car * (1.42f / flm_sqrtf(duty));
    }
}

static inline void fl_glisson_spawn_grain(fl_glisson_vst_t *vs, float fs, float base_dt,
                                          float grain_ms, float glide_semi, float spread01,
                                          uint32_t dir_mode, uint32_t timbre, float stereo01,
                                          float init_t)
{
    uint32_t idx = vs->next_slot % FL_GLISSON_GRAINS;
    for (uint32_t k = 0u; k < FL_GLISSON_GRAINS; k++) {
        uint32_t cand = (vs->next_slot + k) % FL_GLISSON_GRAINS;
        if (!vs->g[cand].active) { idx = cand; break; }
    }
    vs->next_slot = (uint8_t)((idx + 1u) % FL_GLISSON_GRAINS);
    fl_glisson_grain_t *gr = &vs->g[idx];

    float scatter_semi;
    if (dir_mode == FL_GL_DIR_CHORD) {
        uint32_t ci = (fl_gl_rng(&vs->rng) >> 24) & 7u;
        float max_span = (spread01 < 0.25f) ? 2.0f : (spread01 < 0.60f ? 5.0f : 8.0f);
        uint32_t c_idx = (uint32_t)((float)ci * max_span * (1.0f / 8.0f));
        float det = fl_gl_bipo(&vs->rng) * (0.08f * spread01);
        scatter_semi = FL_GL_CHORD_SEMI[c_idx & 7u] + det;
    } else if (dir_mode == FL_GL_DIR_UP || dir_mode == FL_GL_DIR_DOWN) {
        float oct_k = (spread01 > 0.20f) ? flm_floorf(fl_gl_uni(&vs->rng) * 3.0f - 1.0f) : 0.0f;
        scatter_semi = oct_k * 12.0f + fl_gl_bipo(&vs->rng) * (0.06f * spread01);
    } else {
        scatter_semi = fl_gl_bipo(&vs->rng) * (spread01 * 18.0f);
    }

    float g_semi;
    uint8_t traj = FL_GL_TRAJ_EXP;
    uint8_t win = 0u;
    if (dir_mode == FL_GL_DIR_UP) {
        g_semi = flm_fabsf(glide_semi);
        traj = FL_GL_TRAJ_EXP;
        win = 0u;
    } else if (dir_mode == FL_GL_DIR_DOWN) {
        g_semi = -flm_fabsf(glide_semi);
        traj = FL_GL_TRAJ_EXP;
        win = 0u;
    } else if (dir_mode == FL_GL_DIR_BIPOL) {
        float sgn = (idx & 1u) ? 1.0f : -1.0f;
        g_semi = glide_semi * sgn * (0.55f + 0.55f * fl_gl_uni(&vs->rng));
        traj = (idx & 2u) ? FL_GL_TRAJ_EXP : FL_GL_TRAJ_LIN;
        win = 1u;
    } else if (dir_mode == FL_GL_DIR_CHORD) {
        float sgn = ((fl_gl_rng(&vs->rng) >> 16) & 1u) ? 1.0f : -1.0f;
        g_semi = glide_semi * 0.45f * sgn;
        traj = FL_GL_TRAJ_PARA_DN;
        win = 2u;
    } else if (dir_mode == FL_GL_DIR_FALL) {
        g_semi = -flm_fabsf(glide_semi) * (0.65f + 0.65f * fl_gl_uni(&vs->rng));
        traj = FL_GL_TRAJ_PARA_UP;
        win = 1u;
    } else {
        g_semi = glide_semi * fl_gl_bipo(&vs->rng) * 1.25f;
        traj = (uint8_t)(fl_gl_rng(&vs->rng) & 3u);
        win = (uint8_t)((fl_gl_rng(&vs->rng) >> 8) % 3u);
    }
    if (timbre == FL_GL_TMB_PULSAR) win = 2u;

    float f0 = flm_clampf(base_dt * flm_exp2f(scatter_semi * (1.0f / 12.0f)), 0.00018f, 0.43f);
    float f1 = flm_clampf(f0 * flm_exp2f(g_semi * (1.0f / 12.0f)), 0.00018f, 0.43f);
    float dur_smp = flm_clampf(grain_ms * (0.82f + 0.36f * fl_gl_uni(&vs->rng)) * 0.001f * fs, 128.0f, 16000.0f);
    float pan = flm_clampf(0.5f + 0.46f * stereo01 * fl_gl_bipo(&vs->rng), 0.03f, 0.97f);

    gr->ph     = fl_gl_uni(&vs->rng);
    gr->frm_ph = fl_gl_uni(&vs->rng);
    gr->f0     = f0;
    gr->f1     = f1;
    gr->t      = flm_clampf(init_t, 0.0f, 0.92f);
    gr->dt     = 1.0f / dur_smp;
    gr->pan_l  = flm_cosf(pan * (FLM_PI * 0.5f));
    gr->pan_r  = flm_sinf(pan * (FLM_PI * 0.5f));
    gr->amp    = 0.72f + 0.40f * fl_gl_uni(&vs->rng);
    gr->active = 1u;
    gr->traj   = traj;
    gr->win    = win;
}

static inline void fl_glisson_note_on(fl_glisson_vst_t *vs, const int16_t p[8], float fs,
                                      uint32_t seed, float base_dt, uint8_t is_mono)
{
    memset(vs, 0, sizeof(*vs));
    vs->rng = seed ? seed : 0x474C4953u;
    vs->rms_env = 0.08f;
    vs->inited = 1u;

    float dens01   = (float)flm_clampi(p[0], 0, 127) * (1.0f / 127.0f);
    float grain_ms = 14.0f + 220.0f * flm_powf((float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f), 1.45f);
    float glide_s  = (float)flm_clampi(p[2], -64, 63) * (24.0f / 63.0f);
    float spread01 = (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f);
    uint32_t tmb   = (uint32_t)flm_clampi(p[4], 0, (int32_t)FL_GLISSON_TIMBRE_N - 1);
    uint32_t dir   = (uint32_t)flm_clampi(p[5], 0, (int32_t)FL_GLISSON_DIR_N - 1);
    float ster01   = is_mono ? 0.0f : ((float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f));

    fl_tpt_smooth_snap(&vs->sm_dens,   dens01);
    fl_tpt_smooth_snap(&vs->sm_glide,  glide_s);
    fl_tpt_smooth_snap(&vs->sm_spread, spread01);
    fl_tpt_smooth_snap(&vs->sm_stereo, ster01);

    float dt_cl = flm_clampf(base_dt, 0.00025f, 0.40f);
    for (uint32_t k = 0u; k < 4u; k++)
        fl_glisson_spawn_grain(vs, fs, dt_cl, grain_ms, glide_s, spread01, dir, tmb, ster01, (float)k * 0.18f);
    vs->spawn_acc = 0.5f;
}

static inline void fl_glisson_render_f32(fl_glisson_vst_t *vs, const int16_t p[8], float fs,
                                         float base_dt, float shape_mod, float cut_mod,
                                         uint8_t is_mono, float amp0, float amp1, float vfs_norm,
                                         float *out_l, float *out_r, uint32_t n)
{
    if (!out_l || !out_r || n == 0u) return;
    float inv_fs = 1.0f / fs;

    float dens_tgt   = flm_clampf((float)flm_clampi(p[0], 0, 127) * (1.0f / 127.0f) + shape_mod * 0.35f, 0.0f, 1.0f);
    float gm_norm    = (float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f);
    float grain_ms   = 14.0f + 220.0f * gm_norm * flm_sqrtf(gm_norm + 0.001f);
    float glide_tgt  = flm_clampf((float)flm_clampi(p[2], -64, 63) * (24.0f / 63.0f), -24.0f, 24.0f);
    float brt_mod    = flm_clampf(0.85f + cut_mod * 0.45f, 0.50f, 1.35f);
    float spread_tgt = flm_clampf((float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    uint32_t timbre  = (uint32_t)flm_clampi(p[4], 0, (int32_t)FL_GLISSON_TIMBRE_N - 1);
    uint32_t dir_mode = (uint32_t)flm_clampi(p[5], 0, (int32_t)FL_GLISSON_DIR_N - 1);
    float freeze01   = (float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f);
    float stereo_tgt = is_mono ? 0.0f : ((float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f));
    int frozen       = (freeze01 >= 0.50f);

    float dt_cl = flm_clampf(base_dt, 0.00025f, 0.40f);
    float g_sm = fl_tpt_smooth_G(65.0f, fs);
    float d_amp = (amp1 - amp0) / (float)n;
    float vfs_scale = vfs_norm * 0.235f;

    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl;
    float dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    float rms_env = vs->rms_env;

    for (uint32_t i = 0u; i < n; i++) {
        float dens_cur   = fl_tpt_smooth_step(&vs->sm_dens,   dens_tgt,   g_sm);
        float glide_cur  = fl_tpt_smooth_step(&vs->sm_glide,  glide_tgt,  g_sm);
        float spread_cur = fl_tpt_smooth_step(&vs->sm_spread, spread_tgt, g_sm);
        float stereo_cur = fl_tpt_smooth_step(&vs->sm_stereo, stereo_tgt, g_sm);

        if (!frozen) {
            float spawn_hz = 8.0f + 107.0f * dens_cur * dens_cur;
            vs->spawn_acc += spawn_hz * inv_fs;
            if (vs->spawn_acc >= 1.0f) {
                vs->spawn_acc -= 1.0f;
                if (vs->spawn_acc > 1.0f) vs->spawn_acc = 0.0f;
                fl_glisson_spawn_grain(vs, fs, dt_cl, grain_ms, glide_cur, spread_cur,
                                       dir_mode, timbre, stereo_cur, 0.0f);
            }
        } else {
            vs->freeze_drift += 0.35f * inv_fs;
            if (vs->freeze_drift >= 1.0f) vs->freeze_drift -= 1.0f;
        }

        float sum_l = 0.0f, sum_r = 0.0f, active_w = 0.0f;
        for (uint32_t k = 0u; k < FL_GLISSON_GRAINS; k++) {
            fl_glisson_grain_t *gr = &vs->g[k];
            if (!gr->active) continue;
            float t_cur = gr->t;
            float env, dt_inst;
            if (frozen) {
                float t_hold = 0.32f + 0.36f * (0.5f + 0.5f * flm_sin_turns(fl_gl_wrap01(vs->freeze_drift + (float)k * 0.0625f)));
                env = flm_maxf(fl_gl_window(t_hold, gr->win), 0.72f);
                dt_inst = gr->f0 + (gr->f1 - gr->f0) * t_cur;
            } else {
                env = fl_gl_window(t_cur, gr->win);
                if (gr->traj == FL_GL_TRAJ_LIN) {
                    dt_inst = gr->f0 + (gr->f1 - gr->f0) * t_cur;
                } else if (gr->traj == FL_GL_TRAJ_PARA_UP) {
                    dt_inst = gr->f0 + (gr->f1 - gr->f0) * (t_cur * t_cur);
                } else if (gr->traj == FL_GL_TRAJ_PARA_DN) {
                    float r = 1.0f - t_cur;
                    dt_inst = gr->f0 + (gr->f1 - gr->f0) * (1.0f - r * r);
                } else {
                    float ratio = gr->f1 / (gr->f0 > 1e-5f ? gr->f0 : 1e-5f);
                    dt_inst = gr->f0 * flm_exp2f(t_cur * flm_log2f(ratio > 1e-3f ? ratio : 1e-3f));
                }
                gr->t += gr->dt;
                if (gr->t >= 1.0f) gr->active = 0u;
            }
            dt_inst = flm_clampf(dt_inst, 0.00018f, 0.43f);
            gr->ph = fl_gl_wrap01(gr->ph + dt_inst);
            gr->frm_ph = fl_gl_wrap01(gr->frm_ph + dt_inst);

            float sig = fl_gl_grain_osc(gr->ph, gr->frm_ph, dt_inst, (uint8_t)timbre) * env * gr->amp;
            sum_l += sig * gr->pan_l;
            sum_r += sig * gr->pan_r;
            active_w += env * env;
        }

        float norm_ov = 1.0f / flm_sqrtf(active_w > 0.35f ? (active_w + 0.40f) : 0.75f);
        float raw_l = sum_l * norm_ov;
        float raw_r = sum_r * norm_ov;

        float sq_cur = 0.5f * (raw_l * raw_l + raw_r * raw_r);
        rms_env += 0.00085f * (sq_cur - rms_env);
        float rms_cur = flm_sqrtf(rms_env > 1e-6f ? rms_env : 1e-6f);
        float agc_g = flm_clampf(0.58f / (0.08f + rms_cur), 0.75f, 2.25f) * brt_mod;

        float in_l = raw_l * agc_g;
        float in_r = raw_r * agc_g;
        float dcl = in_l - dc_xl + 0.9965f * dc_yl; dc_xl = in_l; dc_yl = dcl;
        float dcr = in_r - dc_xr + 0.9965f * dc_yr; dc_xr = in_r; dc_yr = dcr;

        float sat_l = flm_tanh_adaa1(dcl * 1.45f, &vs->adaa_l_x1, &vs->adaa_l_F1);
        float sat_r = flm_tanh_adaa1(dcr * 1.45f, &vs->adaa_r_x1, &vs->adaa_r_F1);

        float amp_cur = amp0 + d_amp * (float)i;
        float g_voice = amp_cur * vfs_scale;
        out_l[i] += flm_clampf(sat_l * g_voice, -0.50f, 0.50f);
        out_r[i] += flm_clampf(sat_r * g_voice, -0.50f, 0.50f);
    }

    vs->rms_env = fl_gl_flushf(rms_env);
    vs->dc_xl = fl_gl_flushf(dc_xl); vs->dc_yl = fl_gl_flushf(dc_yl);
    vs->dc_xr = fl_gl_flushf(dc_xr); vs->dc_yr = fl_gl_flushf(dc_yr);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_GLISSON_KERNEL_H */
