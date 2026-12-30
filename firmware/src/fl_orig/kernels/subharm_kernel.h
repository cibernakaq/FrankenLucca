/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #75 SUBHARM: Mixtur-Trautonium & Subharmonicon Undertone Synth.
 * Zero globals, zero heap, zero dependency on core.h / dsp_float.h / ul_dsp_compat.h. */
#ifndef FL_ORIG_SUBHARM_KERNEL_H
#define FL_ORIG_SUBHARM_KERNEL_H

#include "../fl_orig_dsp.h"
#include "../fl_orig_wdf.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_SH_MIX_N 16u
#define FL_SH_SUB_N  4u

static const uint8_t FL_SH_DIV_RATIOS[FL_SH_MIX_N][FL_SH_SUB_N] = {
    { 2u,  3u,  4u,  6u }, { 4u,  5u,  6u,  8u }, { 3u,  4u,  5u,  6u }, { 2u,  4u,  8u, 16u },
    { 3u,  5u,  7u, 11u }, { 2u,  5u,  7u,  9u }, { 3u,  5u,  8u, 12u }, { 2u,  3u,  4u,  5u },
    { 3u,  4u,  5u,  7u }, { 5u,  6u,  7u,  9u }, { 4u,  7u,  9u, 11u }, { 2u,  4u,  5u, 10u },
    { 1u,  2u,  3u,  4u }, { 2u,  3u,  6u,  9u }, { 2u,  3u,  4u,  9u }, { 6u,  8u, 12u, 16u },
};

typedef struct {
    uint8_t custom_en;
    uint8_t div[FL_SH_SUB_N];
    uint8_t lvl[FL_SH_SUB_N];
} fl_subharm_cfg_t;

typedef struct {
    float           ph_main;
    float           ph_sub[FL_SH_SUB_N];
    float           vel01;
    uint8_t         inited;
    uint8_t         rsv[3];
    float           f1_s1_l, f1_s2_l, f1_s1_r, f1_s2_r;
    float           f2_s1_l, f2_s2_l, f2_s1_r, f2_s2_r;
    float           f3_s1_l, f3_s2_l, f3_s1_r, f3_s2_r;
    float           dc_xl, dc_yl, dc_xr, dc_yr;
    float           adaa_l_x1, adaa_l_F1, adaa_r_x1, adaa_r_F1;
    fl_tpt_smooth_t sm_sub, sm_f1, sm_f2, sm_wave;
} fl_subharm_vst_t;

static inline float fl_sh_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) return 0.0f;
    return flm_flush(x);
}

static inline float fl_sh_wrap01(float x)
{
    x -= flm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

static inline float fl_sh_osc_blep(float ph, float dt, float wave01)
{
    float dtc = flm_clampf(dt, 1e-6f, 0.45f);
    float saw = 2.0f * ph - 1.0f;
    if (ph < dtc) saw -= flm_blep_after(ph / dtc);
    else if (ph > 1.0f - dtc) saw -= flm_blep_before((ph - 1.0f) / dtc);
    if (wave01 <= 0.02f) return saw;

    float pw = (wave01 <= 0.5f) ? 0.50f : (0.50f - 0.34f * ((wave01 - 0.5f) * 2.0f));
    float pulse = ((ph < pw) ? 1.0f : 0.0f) - pw;
    if (ph < dtc) pulse += flm_blep_after(ph / dtc);
    else if (ph > 1.0f - dtc) pulse += flm_blep_before((ph - 1.0f) / dtc);
    {
        float dp = ph - pw;
        if (dp < -0.5f) dp += 1.0f;
        else if (dp > 0.5f) dp -= 1.0f;
        if (dp >= 0.0f && dp < dtc) pulse -= flm_blep_after(dp / dtc);
        else if (dp < 0.0f && dp > -dtc) pulse -= flm_blep_before(dp / dtc);
    }
    float sq_norm = pulse * 1.16f;
    if (wave01 <= 0.5f) {
        float w = wave01 * 2.0f;
        return saw + w * ((0.45f * saw + 0.55f * sq_norm) - saw);
    }
    {
        float w = (wave01 - 0.5f) * 2.0f;
        float hyb = 0.45f * saw + 0.55f * sq_norm;
        return hyb + w * (pulse * 1.48f - hyb);
    }
}

static inline void fl_sh_svf_coef(float fc_hz, float fs, float k_damp, float *a1, float *a2, float *a3)
{
    float fc = flm_clampf(fc_hz, 24.0f, fs * 0.43f);
    float g = flm_tanf(FLM_PI * fc / fs);
    float k = flm_clampf(k_damp, 0.12f, 2.2f);
    float d = 1.0f / (1.0f + g * (g + k));
    *a1 = d; *a2 = g * d; *a3 = g * (*a2);
}

static inline void fl_sh_svf_step(float in, float a1, float a2, float a3,
                                  float *s1, float *s2, float *lp, float *bp)
{
    float v3 = in - *s2;
    float v1 = a1 * (*s1) + a2 * v3;
    float v2 = (*s2) + a2 * (*s1) + a3 * v3;
    *s1 = flm_clampf(2.0f * v1 - *s1, -8.0f, 8.0f);
    *s2 = flm_clampf(2.0f * v2 - *s2, -8.0f, 8.0f);
    *bp = v1; *lp = v2;
}

static inline void fl_subharm_note_on(fl_subharm_vst_t *vs, const int16_t p[8], uint32_t voice_idx, uint8_t vel)
{
    if (!vs->inited) {
        memset(vs, 0, sizeof(*vs));
        vs->inited = 1u;
        fl_tpt_smooth_snap(&vs->sm_sub,  (float)flm_clampi(p[0], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&vs->sm_f1,   (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&vs->sm_f2,   (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&vs->sm_wave, (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f));
    }
    float ph0 = fl_sh_wrap01((float)(voice_idx & 7u) * 0.137f);
    vs->ph_main = ph0;
    for (uint32_t k = 0u; k < FL_SH_SUB_N; k++)
        vs->ph_sub[k] = fl_sh_wrap01(ph0 + (float)k * 0.09f);
    vs->vel01 = flm_clampf((float)vel * (1.0f / 127.0f), 0.14f, 1.0f);
}

static inline void fl_subharm_render_f32(
    fl_subharm_vst_t *vs, const fl_subharm_cfg_t *shc, const int16_t p[8],
    float fs, float dt_in, float at01, float mw01, float cut_mod, float shp_mod,
    float pan01, uint8_t is_mono, float amp0, float amp1, float voice_fs_scale,
    float *out_l, float *out_r, uint32_t n)
{
    if (!vs || !out_l || !out_r || n == 0u) return;

    float sub_tgt  = flm_clampf((float)flm_clampi(p[0], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    uint32_t div_set = (uint32_t)flm_clampi(p[1], 0, (int32_t)FL_SH_MIX_N - 1);
    float f1_tgt   = flm_clampf((float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f) + 0.55f * cut_mod + 0.22f * at01, 0.0f, 1.25f);
    float f2_tgt   = flm_clampf((float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f) + 0.42f * cut_mod + 0.18f * mw01, 0.0f, 1.25f);
    float reso01   = flm_clampf((float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float wave_tgt = flm_clampf((float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f) + shp_mod, 0.0f, 1.0f);
    float drive01  = flm_clampf((float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f) + 0.20f * at01, 0.0f, 1.0f);
    float spread01 = is_mono ? 0.0f : flm_clampf((float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);

    float dt = flm_clampf(dt_in, 1e-5f, 0.44f);
    float f0_hz = dt * fs;

    float dt_sub[FL_SH_SUB_N], sub_w[FL_SH_SUB_N], sub_pan_l[FL_SH_SUB_N], sub_pan_r[FL_SH_SUB_N];
    static const float PAN_OFS[FL_SH_SUB_N] = { -0.78f, 0.78f, -0.38f, 0.38f };
    static const float SUB_WEIGHT[FL_SH_SUB_N] = { 0.38f, 0.28f, 0.20f, 0.14f };
    for (uint32_t k = 0u; k < FL_SH_SUB_N; k++) {
        float nk = (shc && shc->custom_en)
            ? (float)(shc->div[k] < 1u ? 1u : (shc->div[k] > 16u ? 16u : shc->div[k]))
            : (float)FL_SH_DIV_RATIOS[div_set][k];
        float lw = (shc && shc->custom_en) ? ((float)shc->lvl[k] * 0.01f) : 1.0f;
        dt_sub[k] = dt / nk;
        sub_w[k]  = SUB_WEIGHT[k] * lw;
        float p_val = 0.5f + 0.44f * spread01 * PAN_OFS[k];
        sub_pan_l[k] = flm_cosf(p_val * (0.5f * FLM_PI));
        sub_pan_r[k] = flm_sinf(p_val * (0.5f * FLM_PI));
    }

    float g_sm = fl_tpt_smooth_G(85.0f, fs);
    float da = (amp1 - amp0) / (float)n;
    float voice_sc = voice_fs_scale * 0.47f;
    float vel_drv = 0.68f + 0.36f * vs->vel01;
    float vel_out = 0.56f + 0.48f * vs->vel01;
    float main_pl = flm_cosf(pan01 * (0.5f * FLM_PI));
    float main_pr = flm_sinf(pan01 * (0.5f * FLM_PI));

    float k_fmt1 = flm_clampf(0.95f - 0.72f * reso01, 0.20f, 1.05f);
    float k_fmt2 = flm_clampf(0.90f - 0.66f * reso01, 0.22f, 1.00f);
    float fc_body = flm_clampf(150.0f + 0.45f * f0_hz, 160.0f, 760.0f);
    float ba1, ba2, ba3;
    fl_sh_svf_coef(fc_body, fs, 0.78f, &ba1, &ba2, &ba3);
    float drv_gain = 0.68f + 1.95f * drive01 * drive01;
    float drv_comp = 1.0f / (1.0f + 0.42f * drive01);
    float q_gain_comp = 1.0f / (1.0f + 0.22f * reso01);

    float ph_main = vs->ph_main;
    float ph_s0 = vs->ph_sub[0], ph_s1 = vs->ph_sub[1], ph_s2 = vs->ph_sub[2], ph_s3 = vs->ph_sub[3];
    float fa1 = 0.0f, fa2 = 0.0f, fa3 = 0.0f, fb1 = 0.0f, fb2 = 0.0f, fb3 = 0.0f;

    for (uint32_t i = 0u; i < n; i++) {
        float sub_cur  = fl_tpt_smooth_step(&vs->sm_sub,  sub_tgt,  g_sm);
        float f1_cur   = flm_clampf(fl_tpt_smooth_step(&vs->sm_f1, f1_tgt, g_sm), 0.0f, 1.25f);
        float f2_cur   = flm_clampf(fl_tpt_smooth_step(&vs->sm_f2, f2_tgt, g_sm), 0.0f, 1.25f);
        float wave_cur = fl_tpt_smooth_step(&vs->sm_wave, wave_tgt, g_sm);

        ph_main += dt;
        if (ph_main >= 1.0f) ph_main -= flm_floorf(ph_main);
        float osc_main = fl_sh_osc_blep(ph_main, dt, wave_cur);

        FL_ALIGN16 float sp_arr[4] = { ph_s0, ph_s1, ph_s2, ph_s3 };
        fl_f32x4_t v_sp = fl_vwrap01_4(fl_vadd4(fl_vload4(sp_arr), fl_vloadu4(dt_sub)));
        fl_vstore4(sp_arr, v_sp);
        ph_s0 = sp_arr[0]; ph_s1 = sp_arr[1]; ph_s2 = sp_arr[2]; ph_s3 = sp_arr[3];

        float s0 = fl_sh_osc_blep(ph_s0, dt_sub[0], wave_cur) * sub_w[0];
        float s1 = fl_sh_osc_blep(ph_s1, dt_sub[1], wave_cur) * sub_w[1];
        float s2 = fl_sh_osc_blep(ph_s2, dt_sub[2], wave_cur) * sub_w[2];
        float s3 = fl_sh_osc_blep(ph_s3, dt_sub[3], wave_cur) * sub_w[3];

        float main_w = 0.85f - 0.52f * sub_cur;
        float sub_g  = sub_cur * 1.45f;
        float mix_l = osc_main * main_w * main_pl
                    + sub_g * (s0 * sub_pan_l[0] + s1 * sub_pan_l[1] + s2 * sub_pan_l[2] + s3 * sub_pan_l[3]);
        float mix_r = osc_main * main_w * main_pr
                    + sub_g * (s0 * sub_pan_r[0] + s1 * sub_pan_r[1] + s2 * sub_pan_r[2] + s3 * sub_pan_r[3]);

        if ((i & 7u) == 0u) {
            fl_sh_svf_coef(175.0f * flm_exp2f(f1_cur * 3.85f), fs, k_fmt1, &fa1, &fa2, &fa3);
            fl_sh_svf_coef(490.0f * flm_exp2f(f2_cur * 3.35f), fs, k_fmt2, &fb1, &fb2, &fb3);
        }

        float l_lp1, l_bp1, l_lp2, l_bp2, l_lp3, l_bp3;
        float r_lp1, r_bp1, r_lp2, r_bp2, r_lp3, r_bp3;
        fl_sh_svf_step(mix_l, fa1, fa2, fa3, &vs->f1_s1_l, &vs->f1_s2_l, &l_lp1, &l_bp1);
        fl_sh_svf_step(mix_l, fb1, fb2, fb3, &vs->f2_s1_l, &vs->f2_s2_l, &l_lp2, &l_bp2);
        fl_sh_svf_step(mix_l, ba1, ba2, ba3, &vs->f3_s1_l, &vs->f3_s2_l, &l_lp3, &l_bp3);
        fl_sh_svf_step(mix_r, fa1, fa2, fa3, &vs->f1_s1_r, &vs->f1_s2_r, &r_lp1, &r_bp1);
        fl_sh_svf_step(mix_r, fb1, fb2, fb3, &vs->f2_s1_r, &vs->f2_s2_r, &r_lp2, &r_bp2);
        fl_sh_svf_step(mix_r, ba1, ba2, ba3, &vs->f3_s1_r, &vs->f3_s2_r, &r_lp3, &r_bp3);

        float dry_w  = 0.34f * (1.0f - 0.58f * reso01);
        float body_w = 0.58f * (1.0f - 0.45f * reso01);
        float fmt_w1 = 1.42f + 0.85f * reso01;
        float fmt_w2 = 1.18f + 0.78f * reso01;
        float fmt_l = (mix_l * dry_w + (l_bp1 * 0.78f + l_lp1 * 0.22f) * fmt_w1 + l_bp2 * fmt_w2 + (l_lp3 * 0.70f + l_bp3 * 0.30f) * body_w) * q_gain_comp;
        float fmt_r = (mix_r * dry_w + (r_bp1 * 0.78f + r_lp1 * 0.22f) * fmt_w1 + r_bp2 * fmt_w2 + (r_lp3 * 0.70f + r_bp3 * 0.30f) * body_w) * q_gain_comp;

        float bias = 0.05f * drive01;
        float sat_l = flm_asym_tanh_adaa1(fmt_l * 1.45f * drv_gain * vel_drv, bias, &vs->adaa_l_x1, &vs->adaa_l_F1) * drv_comp * 1.18f;
        float sat_r = flm_asym_tanh_adaa1(fmt_r * 1.45f * drv_gain * vel_drv, bias, &vs->adaa_r_x1, &vs->adaa_r_F1) * drv_comp * 1.18f;

        float dcl = sat_l - vs->dc_xl + 0.9965f * vs->dc_yl; vs->dc_xl = sat_l; vs->dc_yl = dcl;
        float dcr = sat_r - vs->dc_xr + 0.9965f * vs->dc_yr; vs->dc_xr = sat_r; vs->dc_yr = dcr;

        float gain = (amp0 + da * (float)i) * voice_sc * vel_out;
        out_l[i] += flm_clampf(dcl * gain, -0.138f, 0.138f);
        out_r[i] += flm_clampf(dcr * gain, -0.138f, 0.138f);
    }

    vs->ph_main = ph_main;
    vs->ph_sub[0] = ph_s0; vs->ph_sub[1] = ph_s1; vs->ph_sub[2] = ph_s2; vs->ph_sub[3] = ph_s3;
    vs->f1_s1_l = fl_sh_flushf(vs->f1_s1_l); vs->f1_s2_l = fl_sh_flushf(vs->f1_s2_l);
    vs->f1_s1_r = fl_sh_flushf(vs->f1_s1_r); vs->f1_s2_r = fl_sh_flushf(vs->f1_s2_r);
    vs->f2_s1_l = fl_sh_flushf(vs->f2_s1_l); vs->f2_s2_l = fl_sh_flushf(vs->f2_s2_l);
    vs->f2_s1_r = fl_sh_flushf(vs->f2_s1_r); vs->f2_s2_r = fl_sh_flushf(vs->f2_s2_r);
    vs->f3_s1_l = fl_sh_flushf(vs->f3_s1_l); vs->f3_s2_l = fl_sh_flushf(vs->f3_s2_l);
    vs->f3_s1_r = fl_sh_flushf(vs->f3_s1_r); vs->f3_s2_r = fl_sh_flushf(vs->f3_s2_r);
    vs->dc_xl = fl_sh_flushf(vs->dc_xl); vs->dc_yl = fl_sh_flushf(vs->dc_yl);
    vs->dc_xr = fl_sh_flushf(vs->dc_xr); vs->dc_yr = fl_sh_flushf(vs->dc_yr);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_SUBHARM_KERNEL_H */
