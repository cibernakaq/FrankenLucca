/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #71 TZFM-LPG
 * West Coast Through-Zero FM + Multi-Stage Buchla Wavefolder + Vactrol LPG.
 * Zero dependency on core.h, dsp_float.h, or any GPL shell; zero static globals. */
#ifndef FL_ORIG_TZFM_LPG_KERNEL_H
#define FL_ORIG_TZFM_LPG_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_TZFM_LPG_RATIO_N 16u
#define FL_TZFM_LPG_MODE_N  3u

enum {
    FL_TZFM_LPG_BOTH = 0,
    FL_TZFM_LPG_LPF,
    FL_TZFM_LPG_PING
};

static const float FL_TZFM_RATIO_VAL[FL_TZFM_LPG_RATIO_N] = {
    0.5000000f, 0.6666667f, 0.7500000f, 1.0000000f,
    1.2500000f, 1.3333333f, 1.5000000f, 2.0000000f,
    2.5000000f, 3.0000000f, 4.0000000f, 5.0000000f,
    7.0000000f, 1.6180340f, 1.4142136f, 2.7560000f
};

typedef struct {
    float            ph_c;
    float            ph_m;
    float            vac_env;
    float            vac_slow;
    float            ping_trig;
    float            lpg_s1;
    float            lpg_s2;
    float            tilt_lp;
    float            ap_side;
    float            dc_x;
    float            dc_y;
    float            vel01;
    flm_tpt_smooth_t sm_fm;
    flm_tpt_smooth_t sm_fold;
    flm_tpt_smooth_t sm_asym;
    flm_tpt_smooth_t sm_cut;
    flm_hiir_2x_t    hiir_down;
    flm_adaa2_t      adaa2_fold;
    flm_adaa2_t      adaa2_out;
    float            fade_l;
    float            fade_r;
    float            last_l;
    float            last_r;
    float            onset_g;
    uint16_t         fade_rem;
    uint8_t          inited;
} fl_tzfm_voice_t;

static inline float fl_tzfm_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) return 0.0f;
    return flm_flush(x);
}

static inline float fl_tzfm_wrap01(float x)
{
    x -= flm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

static inline float fl_tzfm_osc_morph(float ph, float dt_abs, float morph01)
{
    float s1 = flm_sin_turns(ph);
    float tri = flm_tri_blamp(ph, dt_abs < 0.48f ? dt_abs : 0.48f);
    if (morph01 <= 0.5f) {
        float w = morph01 * 2.0f;
        return s1 + w * (tri - s1);
    }
    float w = (morph01 - 0.5f) * 2.0f;
    float g2 = (dt_abs < 0.24f) ? flm_clampf((0.24f - dt_abs) * 12.0f, 0.0f, 1.0f) : 0.0f;
    float g3 = (dt_abs < 0.16f) ? flm_clampf((0.16f - dt_abs) * 16.0f, 0.0f, 1.0f) : 0.0f;
    float cpx = 0.64f * s1
              + 0.26f * g2 * flm_sin_turns(fl_tzfm_wrap01(ph * 2.0f + 0.11f))
              + 0.18f * g3 * flm_sin_turns(fl_tzfm_wrap01(ph * 3.0f));
    return tri + w * (cpx - tri);
}

static inline float fl_tzfm_detune_mul(int16_t det_raw)
{
    float d = (float)flm_clampi(det_raw, -64, 63);
    if (d == 0.0f) return 1.0f;
    float ad = flm_fabsf(d);
    float semis = (ad <= 24.0f)
        ? ((d / 24.0f) * 0.35f)
        : (((d > 0.0f) ? 1.0f : -1.0f) * (0.35f + ((ad - 24.0f) / 40.0f) * 6.65f));
    return flm_exp2f(semis * (1.0f / 12.0f));
}

static inline void fl_tzfm_note_on(fl_tzfm_voice_t *vs, const int16_t p[8], uint32_t vi, uint8_t vel, int do_fade)
{
    (void)vi;
    float vel01 = flm_clampf((float)vel * (1.0f / 127.0f), 0.12f, 1.0f);
    float prev_l = vs->inited ? vs->last_l : 0.0f;
    float prev_r = vs->inited ? vs->last_r : 0.0f;
    if (!vs->inited) {
        memset(vs, 0, sizeof *vs);
        vs->inited = 1u;
        flm_tpt_smooth_snap(&vs->sm_fm,   (float)flm_clampi(p[2], -64, 63) * (1.0f / 63.0f));
        flm_tpt_smooth_snap(&vs->sm_fold, (float)flm_clampi(p[4], 0, 127)  * (1.0f / 127.0f));
        flm_tpt_smooth_snap(&vs->sm_asym, (float)flm_clampi(p[5], -64, 63) * (1.0f / 63.0f));
        flm_tpt_smooth_snap(&vs->sm_cut,  (float)flm_clampi(p[7], 0, 127)  * (1.0f / 127.0f));
    }
    vs->ph_c = 0.0f;
    vs->ph_m = 0.0f;
    vs->lpg_s1 = 0.0f;
    vs->lpg_s2 = 0.0f;
    vs->tilt_lp = 0.0f;
    vs->ap_side = 0.0f;
    vs->dc_x = 0.0f;
    vs->dc_y = 0.0f;
    flm_hiir_2x_init(&vs->hiir_down);
    flm_adaa2_init(&vs->adaa2_fold);
    flm_adaa2_init(&vs->adaa2_out);
    vs->vel01 = vel01;
    vs->ping_trig = 0.85f + 0.30f * vel01;
    vs->vac_env = 0.12f;
    vs->vac_slow = 0.0f;
    vs->onset_g = 0.0f;
    if (do_fade && (flm_fabsf(prev_l) > 1e-5f || flm_fabsf(prev_r) > 1e-5f)) {
        vs->fade_l = prev_l;
        vs->fade_r = prev_r;
        vs->fade_rem = 96u;
    } else {
        vs->fade_l = 0.0f;
        vs->fade_r = 0.0f;
        vs->fade_rem = 0u;
    }
    vs->last_l = 0.0f;
    vs->last_r = 0.0f;
}

static inline void fl_tzfm_render_f32(
    fl_tzfm_voice_t *vs,
    const fl_orig_voice_in_t *in,
    uint32_t vi,
    float dt_c_1x,
    float dec01,
    float amp0,
    float amp1,
    float env_q15_01,
    float vfs_scale,
    float cut_mod,
    float shape_mod,
    int is_mono,
    float *out_l,
    float *out_r,
    uint32_t n)
{
    if (!vs || !in || !out_l || !out_r || n == 0u) return;
    if (!vs->inited) fl_tzfm_note_on(vs, in->p, vi, (uint8_t)in->vel_raw, 0);

    float fs = in->sample_rate > 1000.0f ? in->sample_rate : 44100.0f;
    float inv_fs = 1.0f / fs;
    float inv_2fs = 0.5f * inv_fs;

    uint32_t ratio_idx = (uint32_t)flm_clampi(in->p[0], 0, (int32_t)FL_TZFM_LPG_RATIO_N - 1);
    float ratio = FL_TZFM_RATIO_VAL[ratio_idx] * fl_tzfm_detune_mul(in->p[1]);

    float fm_tgt   = flm_clampf((float)flm_clampi(in->p[2], -64, 63) * (1.0f / 63.0f) + shape_mod * 0.65f, -1.0f, 1.0f);
    float morph01  = flm_clampf((float)flm_clampi(in->p[3], 0, 127)  * (1.0f / 127.0f), 0.0f, 1.0f);
    float fold_tgt = flm_clampf((float)flm_clampi(in->p[4], 0, 127)  * (1.0f / 127.0f) + shape_mod * 0.55f, 0.0f, 1.0f);
    float asym_tgt = flm_clampf((float)flm_clampi(in->p[5], -64, 63) * (1.0f / 63.0f), -1.0f, 1.0f);
    uint32_t lpg_mode = (uint32_t)flm_clampi(in->p[6], 0, (int32_t)FL_TZFM_LPG_MODE_N - 1);
    float cut_tgt  = flm_clampf((float)flm_clampi(in->p[7], 0, 127)  * (1.0f / 127.0f) + cut_mod, 0.0f, 1.25f);

    dt_c_1x = flm_clampf(dt_c_1x, 1e-5f, 0.42f);
    float dt_c_os = 0.5f * dt_c_1x;
    float dt_m_os = flm_clampf(dt_c_os * ratio, 1e-6f, 0.44f);
    float f0_hz   = dt_c_1x * fs;

    float aa_fm = (dt_c_1x > 0.025f) ? flm_clampf((0.36f - dt_c_1x) / 0.335f, 0.14f, 1.0f) : 1.0f;
    float g_sm  = flm_tpt_smooth_G(85.0f, fs);
    float onset_step = inv_fs * (1.0f / 0.0020f);
    float onset_g = vs->onset_g;
    float fade_l = vs->fade_l, fade_r = vs->fade_r;
    uint16_t fade_rem = vs->fade_rem;
    float last_l = vs->last_l, last_r = vs->last_r;

    float atk_g = 1.0f - flm_expf(-inv_fs / (0.0012f + 0.0012f * (1.0f - vs->vel01)));
    float tau_fast = (lpg_mode == FL_TZFM_LPG_PING)
        ? (0.048f + 0.240f * dec01 * dec01 + 0.070f * flm_clampf(cut_tgt, 0.0f, 1.0f))
        : (0.080f + 0.600f * dec01 * dec01 + 0.200f * flm_clampf(cut_tgt, 0.0f, 1.0f));
    float tau_slow = tau_fast * ((lpg_mode == FL_TZFM_LPG_PING) ? 1.95f : 2.35f);
    float dec_slow = flm_expf(-inv_fs / (tau_slow > 0.020f ? tau_slow : 0.020f));
    float dec_fast_blk = flm_expf(-inv_fs / (tau_fast > 0.008f ? tau_fast : 0.008f));
    float a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
    float ping_dec = flm_expf(-inv_fs / (0.012f + 0.022f * dec01));

    float d_amp = (amp1 - amp0) / (float)n;
    float kt_hz = flm_clampf(f0_hz * 1.4f, 90.0f, 2400.0f);
    float fc_lo = flm_clampf(42.0f + 0.35f * kt_hz, 42.0f, 900.0f);
    float cut_clamped = flm_clampf(cut_tgt, 0.0f, 1.25f);
    float fc_hi = flm_clampf((260.0f + 0.85f * kt_hz) * flm_exp2f(cut_clamped * 5.2f), fc_lo + 80.0f, fs * 0.42f);

    float stereo_w = (is_mono || f0_hz < 95.0f) ? 0.0f : (0.14f + 0.14f * morph01 + 0.10f * fold_tgt);
    float pan_sgn  = (vi & 1u) ? 1.0f : -1.0f;
    float tilt_g = 1.0f - flm_expf(-inv_2fs * FLM_TAU * 1900.0f);

    float ph_c = vs->ph_c, ph_m = vs->ph_m;
    float vac_env = vs->vac_env, vac_slow = vs->vac_slow, ping_trig = vs->ping_trig;
    float s1 = vs->lpg_s1, s2 = vs->lpg_s2;
    float tilt_lp = vs->tilt_lp, ap_side = vs->ap_side;
    float dc_x = vs->dc_x, dc_y = vs->dc_y;
    uint32_t i;

    for (i = 0u; i < n; i++) {
        float fm_cur   = flm_tpt_smooth_step(&vs->sm_fm, fm_tgt, g_sm);
        float fold_cur = flm_tpt_smooth_step(&vs->sm_fold, fold_tgt, g_sm);
        float asym_cur = flm_tpt_smooth_step(&vs->sm_asym, asym_tgt, g_sm);
        float cut_cur  = flm_clampf(flm_tpt_smooth_step(&vs->sm_cut, cut_tgt, g_sm), 0.0f, 1.25f);

        float fm_abs  = flm_fabsf(fm_cur);
        float is_exp  = (fm_cur < 0.0f) ? 1.0f : 0.0f;
        float lin_idx = (0.35f + 5.85f * fm_abs * fm_abs) * (fm_abs > 0.002f ? 1.0f : 0.0f) * aa_fm;
        float exp_idx = is_exp * (1.85f * fm_abs) * aa_fm;
        float exp_comp = is_exp ? (1.0f / (1.0f + 0.14f * exp_idx * exp_idx)) : 1.0f;

        float fold_drv  = 0.92f + 5.10f * fold_cur * fold_cur;
        float fold_comp = 1.0f / (1.0f + 0.42f * fold_cur);
        float asym_bias = asym_cur * 0.90f;
        float tilt_amt  = 0.18f + 0.36f * fold_cur + 0.18f * flm_fabsf(asym_cur);

        float os_out[2];
        uint32_t s;
        for (s = 0u; s < 2u; s++) {
            ph_m += dt_m_os;
            if (ph_m >= 1.0f) ph_m -= flm_floorf(ph_m);
            float mod_sig = fl_tzfm_osc_morph(ph_m, dt_m_os, morph01);

            float exp_mul = is_exp ? (flm_exp2f(exp_idx * mod_sig) * exp_comp) : 1.0f;
            float dt_inst = flm_clampf(dt_c_os * exp_mul * (1.0f + lin_idx * mod_sig), -0.42f, 0.42f);
            ph_c = fl_tzfm_wrap01(ph_c + dt_inst);

            float car_sig = fl_tzfm_osc_morph(ph_c, flm_fabsf(dt_inst), morph01);
            float x_pre = car_sig * fold_drv + asym_bias;
            float f_raw = flm_fold_adaa2(x_pre, &vs->adaa2_fold);
            float f_warm = (0.76f * f_raw + 0.24f * flm_tanhf(f_raw * 1.35f)) * fold_comp;

            tilt_lp += tilt_g * (f_warm - tilt_lp);
            os_out[s] = f_warm + tilt_amt * (f_warm - tilt_lp);
        }

        float wave_1x = flm_hiir_2x_down(&vs->hiir_down, os_out[0], os_out[1]);

        float exc;
        if (lpg_mode == FL_TZFM_LPG_PING) {
            exc = ping_trig;
            ping_trig *= ping_dec;
        } else {
            float gate_v = in->gate ? (0.45f + 0.55f * env_q15_01) : 0.0f;
            exc = flm_clampf(flm_maxf(gate_v, env_q15_01 * (0.65f + 0.35f * vs->vel01)), 0.0f, 1.0f);
        }

        if (exc > vac_env) {
            vac_env += atk_g * (exc - vac_env);
        } else {
            if ((i & 7u) == 0u) {
                float nl_mul = (lpg_mode == FL_TZFM_LPG_PING) ? 1.35f : 1.85f;
                float tau_nl = tau_fast * (0.46f + nl_mul * (1.0f - vac_env));
                dec_fast_blk = flm_expf(-inv_fs / (tau_nl > 0.008f ? tau_nl : 0.008f));
            }
            vac_env *= dec_fast_blk;
        }
        if (vac_env > vac_slow) {
            vac_slow += (atk_g * 0.35f) * (vac_env - vac_slow);
        } else {
            vac_slow *= dec_slow;
        }
        vac_env  = flm_clampf(vac_env, 0.0f, 1.15f);
        vac_slow = flm_clampf(vac_slow, 0.0f, 1.15f);

        float vac_amp    = flm_clampf(0.72f * vac_env + 0.28f * vac_slow, 0.0f, 1.05f);
        float vac_bright = vac_amp * vac_amp * (0.35f + 0.65f * vac_amp);
        if (lpg_mode == FL_TZFM_LPG_LPF && in->gate)
            vac_bright = flm_maxf(vac_bright, 0.16f + 0.24f * cut_cur);

        if ((i & 7u) == 0u) {
            float fc_lpg = flm_clampf(fc_lo + (fc_hi - fc_lo) * vac_bright, 32.0f, fs * 0.42f);
            float g_lpg  = flm_tanf(FLM_PI * fc_lpg * inv_fs);
            float res_amt = (lpg_mode == FL_TZFM_LPG_PING)
                ? (0.28f + 0.52f * cut_cur)
                : (0.14f + 0.46f * flm_maxf(0.0f, cut_cur - 0.35f) * 1.35f);
            res_amt = flm_clampf(res_amt, 0.05f, 0.82f);
            float k_lpg = 1.55f - 1.05f * res_amt;
            a1 = 1.0f / (1.0f + g_lpg * (g_lpg + k_lpg));
            a2 = g_lpg * a1;
            a3 = g_lpg * a2;
        }
        float v3 = wave_1x - s2;
        float v1 = a1 * s1 + a2 * v3;
        float v2 = s2 + a2 * s1 + a3 * v3;
        float v1_nl = flm_tanhf(v1 * 0.85f) * (1.0f / 0.85f);
        s1 = flm_clampf(2.0f * v1_nl - s1, -6.0f, 6.0f);
        s2 = flm_clampf(2.0f * v2 - s2, -6.0f, 6.0f);
        float lpg_sig = v2;

        float vca_gate, sat_drv;
        if (lpg_mode == FL_TZFM_LPG_LPF) {
            vca_gate = 0.96f; sat_drv = 1.95f;
        } else if (lpg_mode == FL_TZFM_LPG_PING) {
            vca_gate = vac_amp * 1.24f; sat_drv = 3.00f;
        } else {
            vca_gate = (0.20f + 0.80f * vac_amp) * 0.98f; sat_drv = 2.35f;
        }

        float dc_in = lpg_sig * vca_gate;
        float dc = dc_in - dc_x + 0.9965f * dc_y;
        dc_x = dc_in; dc_y = dc;

        float y_mid = flm_softclip_adaa2(dc * sat_drv, &vs->adaa2_out);
        float g_voice = (amp0 + d_amp * (float)i) * vfs_scale;

        float ap_in = ((wave_1x - lpg_sig) * 0.35f) * vca_gate * 0.45f;
        float ap_out = -0.45f * ap_in + ap_side;
        ap_side = ap_in + 0.45f * ap_out;
        float y_side = ap_out * stereo_w * pan_sgn;

        if (onset_g < 1.0f) {
            onset_g += onset_step;
            if (onset_g > 1.0f) onset_g = 1.0f;
        }
        float yl = (y_mid + y_side) * g_voice * onset_g;
        float yr = (y_mid - y_side) * g_voice * onset_g;
        if (fade_rem > 0u) {
            float fw = (float)fade_rem * (1.0f / 96.0f);
            float w = 0.5f * (1.0f - flm_cosf(FLM_PI * fw));
            yl = yl * (1.0f - w) + fade_l * w;
            yr = yr * (1.0f - w) + fade_r * w;
            fade_rem--;
        }
        last_l = yl;
        last_r = yr;
        out_l[i] += yl;
        out_r[i] += yr;
    }

    vs->ph_c      = ph_c;
    vs->ph_m      = ph_m;
    vs->vac_env   = fl_tzfm_flushf(vac_env);
    vs->vac_slow  = fl_tzfm_flushf(vac_slow);
    vs->ping_trig = fl_tzfm_flushf(ping_trig);
    vs->lpg_s1    = fl_tzfm_flushf(s1);
    vs->lpg_s2    = fl_tzfm_flushf(s2);
    vs->tilt_lp   = fl_tzfm_flushf(tilt_lp);
    vs->ap_side   = fl_tzfm_flushf(ap_side);
    vs->dc_x      = fl_tzfm_flushf(dc_x);
    vs->dc_y      = fl_tzfm_flushf(dc_y);
    vs->onset_g   = onset_g;
    vs->fade_l    = fade_l;
    vs->fade_r    = fade_r;
    vs->fade_rem  = fade_rem;
    vs->last_l    = fl_tzfm_flushf(last_l);
    vs->last_r    = fl_tzfm_flushf(last_r);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_TZFM_LPG_KERNEL_H */
