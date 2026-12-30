/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #72 WIND-BOW
 * Coupled Waveguide Winds & Helmholtz Bowed Strings (Air Jet, Reed, Lip Brass, Bow).
 * Zero dependency on core.h, dsp_float.h, or any GPL shell; zero static globals. */
#ifndef FL_ORIG_WIND_BOW_KERNEL_H
#define FL_ORIG_WIND_BOW_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_WB_DL_A       288u
#define FL_WB_DL_B       144u
#define FL_WB_BODY_MODES 3u

enum {
    FL_WB_MOD_JET = 0,
    FL_WB_MOD_REED,
    FL_WB_MOD_BRASS,
    FL_WB_MOD_BOW,
    FL_WB_MOD_N
};

typedef struct {
    float            dl_a[FL_WB_DL_A];
    float            dl_b[FL_WB_DL_B];
    uint16_t         wp_a;
    uint16_t         wp_b;
    int16_t          d_int_a;
    int16_t          d_int_b;
    uint8_t          k_sub;
    uint8_t          sub_cnt;
    uint8_t          model;
    uint8_t          inited;
    uint32_t         rng;
    float            th_x1, th_x2, th_y1, th_y2;
    float            thb_x1, thb_x2, thb_y1, thb_y2;
    float            disp_x1, disp_y1;
    float            lp_z1, lp_z2;
    float            dc_x1, dc_y1;
    float            bell_lp;
    float            exc_s1, exc_s2;
    float            jet_lp, breath_nz;
    float            atk_env;
    float            press_env;
    float            rms_env;
    float            wg_y0, wg_y1, wg_y2, wg_y3;
    float            ai_s1, ai_s2;
    float            b_s1[FL_WB_BODY_MODES];
    float            b_s2[FL_WB_BODY_MODES];
    float            sym_coup;
    float            st_s1, st_s2;
    flm_tpt_smooth_t sm_press;
    flm_tpt_smooth_t sm_bore;
    flm_tpt_smooth_t sm_pos;
    flm_tpt_smooth_t sm_tone;
    float            out_dc_xl, out_dc_yl;
    float            out_dc_xr, out_dc_yr;
    float            adaa_l_x1, adaa_l_F1;
    float            adaa_r_x1, adaa_r_F1;
} fl_wb_voice_t;

static inline float fl_wb_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) return 0.0f;
    return flm_flush(x);
}

static inline uint32_t fl_wb_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x57424F57u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline float fl_wb_bipo(uint32_t *s)
{
    return (float)(fl_wb_rng(s) >> 8) * (1.0f / 8388608.0f) - 1.0f;
}

static inline float fl_wb_atan_pos(float num, float den)
{
    if (den < 1e-5f) den = 1e-5f;
    float u = num / den;
    if (u <= 0.0f) return 0.0f;
    if (u <= 1.0f) return u / (1.0f + 0.28f * u * u);
    return (FLM_PI * 0.5f) - (1.0f / u) / (1.0f + 0.28f / (u * u));
}

static inline float fl_wb_ring_read(const float *buf, uint32_t len, uint32_t wp, int32_t delay_i)
{
    int32_t idx = (int32_t)wp - delay_i;
    while (idx < 0) idx += (int32_t)len;
    while ((uint32_t)idx >= len) idx -= (int32_t)len;
    return buf[(uint32_t)idx];
}

static inline float fl_wb_ring_read_lin(const float *buf, uint32_t len, uint32_t wp, float delay_f)
{
    int32_t di = (int32_t)flm_floorf(delay_f);
    float frac = delay_f - (float)di;
    float y0 = fl_wb_ring_read(buf, len, wp, di);
    float y1 = fl_wb_ring_read(buf, len, wp, di + 1);
    return y0 + frac * (y1 - y0);
}

static inline float fl_wb_thiran2_step(float x, float delta, float *x1, float *x2, float *y1, float *y2)
{
    float dm2 = delta - 2.0f;
    float dp1 = delta + 1.0f;
    float a1 = -2.0f * dm2 / dp1;
    float a2 = ((delta - 1.0f) * dm2) / (dp1 * (delta + 2.0f));
    float y = a2 * x + a1 * (*x1) + (*x2) - a1 * (*y1) - a2 * (*y2);
    *x2 = *x1; *x1 = x;
    *y2 = *y1; *y1 = flm_clampf(y, -4.0f, 4.0f);
    return *y1;
}

static inline void fl_wb_svf_coef(float fc_hz, float fs, float k_damp, float *a1, float *a2, float *a3)
{
    float f = flm_clampf(fc_hz, 20.0f, fs * 0.44f);
    float g = flm_tanf(FLM_PI * f / fs);
    float den = 1.0f + g * (g + k_damp);
    *a1 = 1.0f / (den > 1e-4f ? den : 1e-4f);
    *a2 = g * (*a1);
    *a3 = g * (*a2);
}

static inline void fl_wb_svf_step(float in, float a1, float a2, float a3, float *s1, float *s2, float *lp, float *bp)
{
    float v3 = in - *s2;
    float v1 = a1 * (*s1) + a2 * v3;
    float v2 = (*s2) + a2 * (*s1) + a3 * v3;
    *s1 = flm_clampf(2.0f * v1 - (*s1), -4.0f, 4.0f);
    *s2 = flm_clampf(2.0f * v2 - (*s2), -4.0f, 4.0f);
    *lp = v2;
    *bp = v1;
}

static inline void fl_wb_note_on(fl_wb_voice_t *vs, const int16_t p[8], float f_note, uint8_t vel, uint32_t seed)
{
    uint32_t i, model;
    float vel01, press01, bore01, pos01, tone01, turb01, seed_amp, nz_prev = 0.0f;
    memset(vs, 0, sizeof *vs);

    model   = (uint32_t)flm_clampi(p[0], 0, FL_WB_MOD_N - 1);
    press01 = (float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f);
    bore01  = (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f);
    pos01   = (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f);
    tone01  = (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f);
    turb01  = (float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f);
    vel01   = (float)flm_clampi((int32_t)vel, 1, 127) * (1.0f / 127.0f);

    vs->rng = seed ? seed : 0x57423137u;
    vs->model = (uint8_t)model;
    vs->k_sub = (f_note >= 185.0f) ? 1u : (f_note >= 92.0f ? 2u : (f_note >= 46.0f ? 4u : 8u));
    vs->sub_cnt = 0u;
    vs->d_int_a = -1;
    vs->d_int_b = -1;
    vs->atk_env = 0.0f;
    vs->press_env = (model == FL_WB_MOD_BOW) ? 0.45f : 0.62f;
    vs->rms_env = 0.02f;

    flm_tpt_smooth_snap(&vs->sm_press, press01);
    flm_tpt_smooth_snap(&vs->sm_bore,  bore01);
    flm_tpt_smooth_snap(&vs->sm_pos,   pos01);
    flm_tpt_smooth_snap(&vs->sm_tone,  tone01);

    seed_amp = (0.12f + 0.12f * vel01) * (0.70f + 0.30f * turb01);
    for (i = 0u; i < FL_WB_DL_A; i++) {
        float n = fl_wb_bipo(&vs->rng);
        nz_prev = nz_prev + 0.32f * (n - nz_prev);
        vs->dl_a[i] = nz_prev * seed_amp;
    }
    for (i = 0u; i < FL_WB_DL_B; i++) {
        float n = fl_wb_bipo(&vs->rng);
        nz_prev = nz_prev + 0.32f * (n - nz_prev);
        vs->dl_b[i] = nz_prev * seed_amp * 0.80f;
    }
    vs->inited = 1u;
}

static inline void fl_wb_render_f32(
    fl_wb_voice_t *vs,
    const fl_orig_voice_in_t *in,
    uint32_t vi,
    float f0_hz,
    float mw01,
    float cut_mod,
    float shp_mod,
    float a0,
    float a1,
    float vfs_scale,
    float *out_l,
    float *out_r,
    uint32_t n)
{
    if (!vs || !in || !out_l || !out_r || n == 0u) return;
    float fs = in->sample_rate > 1000.0f ? in->sample_rate : 44100.0f;
    if (!vs->inited) fl_wb_note_on(vs, in->p, f0_hz, (uint8_t)in->vel_raw, 0x57423137u ^ vi);

    const int16_t *pr = in->p;
    uint32_t model = (uint32_t)flm_clampi(pr[0], 0, FL_WB_MOD_N - 1);
    float vel01 = (float)flm_clampi((int32_t)in->vel_raw, 1, 127) * (1.0f / 127.0f);
    float at01  = flm_clampf(in->aftertouch, 0.0f, 1.0f);

    float press_tgt = flm_clampf((float)flm_clampi(pr[1], 0, 127) * (1.0f / 127.0f)
                                 + 0.22f * at01 + 0.14f * (vel01 - 0.5f) + 0.18f * cut_mod, 0.05f, 1.0f);
    float bore_tgt  = flm_clampf((float)flm_clampi(pr[2], 0, 127) * (1.0f / 127.0f) + 0.15f * shp_mod, 0.0f, 1.0f);
    float pos_tgt   = flm_clampf((float)flm_clampi(pr[3], 0, 127) * (1.0f / 127.0f) - 0.15f * at01, 0.0f, 1.0f);
    float disp01    = (float)flm_clampi(pr[4], 0, 127) * (1.0f / 127.0f);
    float tone_tgt  = flm_clampf((float)flm_clampi(pr[5], 0, 127) * (1.0f / 127.0f)
                                 + 0.72f * cut_mod + 0.24f * at01 + 0.16f * (vel01 - 0.5f), 0.04f, 1.0f);
    float body01    = (float)flm_clampi(pr[6], 0, 127) * (1.0f / 127.0f);
    float turb01    = flm_clampf((float)flm_clampi(pr[7], 0, 127) * (1.0f / 127.0f) + 0.18f * mw01, 0.0f, 1.0f);

    f0_hz = flm_clampf(f0_hz, 20.0f, 7500.0f);
    float fs_wg = fs / (float)vs->k_sub;
    float w0_wg = flm_clampf(FLM_TAU * f0_hz / fs_wg, 0.002f, 2.2f);
    float sin_w0 = flm_sinf(w0_wg);
    float cos_w0 = flm_cosf(w0_wg);
    float g_sm = flm_tpt_smooth_G(120.0f, fs);
    float gate_on = in->gate ? 1.0f : 0.0f;

    float b_a1[FL_WB_BODY_MODES], b_a2[FL_WB_BODY_MODES], b_a3[FL_WB_BODY_MODES];
    float bf0, bf1, bf2, bq0, bq1, bq2, bw0, bw1, bw2;
    if (model == FL_WB_MOD_JET) {
        bf0 = flm_clampf(f0_hz, 120.0f, 1600.0f);
        bf1 = 680.0f + 420.0f * (1.0f - bore_tgt);
        bf2 = 2400.0f - 700.0f * bore_tgt;
        bq0 = (bore_tgt > 0.65f) ? 0.22f : 0.36f; bq1 = 0.38f; bq2 = 0.44f;
        bw0 = (0.25f + 0.45f * bore_tgt) * flm_sqrtf(bq0 / 0.30f); bw1 = 0.38f; bw2 = 0.22f;
    } else if (model == FL_WB_MOD_REED) {
        float nasal = flm_clampf((bore_tgt - 0.45f) * 1.82f, 0.0f, 1.0f);
        bf0 = 320.0f + 140.0f * (1.0f - bore_tgt);
        bf1 = 980.0f + 560.0f * pos_tgt + 220.0f * nasal;
        bf2 = 2250.0f + 750.0f * nasal;
        bq0 = 0.34f; bq1 = 0.34f - 0.14f * nasal; bq2 = 0.38f;
        bw0 = 0.42f; bw1 = 0.35f + 0.42f * nasal; bw2 = 0.30f + 0.20f * nasal;
    } else if (model == FL_WB_MOD_BRASS) {
        float mute = flm_clampf((bore_tgt - 0.55f) * 2.22f, 0.0f, 1.0f);
        bf0 = 240.0f + 180.0f * bore_tgt;
        bf1 = 820.0f + 720.0f * mute;
        bf2 = 1950.0f + 950.0f * mute;
        bq0 = 0.38f; bq1 = 0.30f - 0.12f * mute; bq2 = 0.28f - 0.10f * mute;
        bw0 = 0.46f * (1.0f - 0.45f * mute); bw1 = 0.34f + 0.38f * mute; bw2 = 0.32f + 0.45f * mute;
    } else {
        float reg_sc = flm_clampf(f0_hz * (1.0f / 261.6f), 0.28f, 1.35f);
        float erhu = flm_clampf(1.0f - flm_fabsf(bore_tgt - 0.55f) * 3.2f, 0.0f, 1.0f);
        float symp = flm_clampf((bore_tgt - 0.65f) * 2.86f, 0.0f, 1.0f);
        bf0 = flm_clampf(275.0f * (0.55f + 0.45f * reg_sc), 65.0f, 420.0f);
        bf1 = flm_clampf(520.0f * (0.62f + 0.38f * reg_sc) + 430.0f * erhu, 140.0f, 1250.0f);
        bf2 = 2180.0f + 620.0f * symp - 300.0f * (1.0f - reg_sc);
        bq0 = 0.24f; bq1 = 0.22f - 0.06f * erhu; bq2 = 0.30f - 0.10f * symp;
        bw0 = 0.58f; bw1 = 0.55f + 0.28f * erhu; bw2 = 0.36f + 0.38f * symp;
    }
    fl_wb_svf_coef(bf0, fs, bq0, &b_a1[0], &b_a2[0], &b_a3[0]);
    fl_wb_svf_coef(bf1, fs, bq1, &b_a1[1], &b_a2[1], &b_a3[1]);
    fl_wb_svf_coef(bf2, fs, bq2, &b_a1[2], &b_a2[2], &b_a3[2]);

    float pan_off = (((float)(vi & 3u) - 1.5f) * 0.085f) * (0.25f + 0.75f * turb01);
    float pan_l = flm_clampf(1.0f - pan_off, 0.75f, 1.25f);
    float pan_r = flm_clampf(1.0f + pan_off, 0.75f, 1.25f);

    float da = (a1 - a0) / (float)n;
    float vel_pre  = 0.72f + 0.28f * vel01;
    float vel_post = 0.42f + 0.58f * vel01;
    float voice_sc = vfs_scale * vel_post;

    float st_a1, st_a2, st_a3, ai_a1 = 0.0f, ai_a2 = 0.0f, ai_a3 = 0.0f;
    if (vs->k_sub > 1u) {
        float ai_fc = flm_clampf(0.42f * fs / (float)vs->k_sub, 1200.0f, fs * 0.42f);
        fl_wb_svf_coef(ai_fc, fs, 1.4142f, &ai_a1, &ai_a2, &ai_a3);
    }
    fl_wb_svf_coef(1150.0f + 900.0f * tone_tgt, fs, 0.75f, &st_a1, &st_a2, &st_a3);

    uint32_t i, k;
    for (i = 0u; i < n; i++) {
        float press = flm_tpt_smooth_step(&vs->sm_press, press_tgt, g_sm);
        float bore  = flm_tpt_smooth_step(&vs->sm_bore,  bore_tgt,  g_sm);
        float pos   = flm_tpt_smooth_step(&vs->sm_pos,   pos_tgt,   g_sm);
        float tone  = flm_tpt_smooth_step(&vs->sm_tone,  tone_tgt,  g_sm);

        float atk_rate = (model == FL_WB_MOD_BOW) ? (0.0028f + 0.0040f * vel01) : (0.0055f + 0.0080f * vel01);
        if (vs->atk_env < 1.0f) vs->atk_env = flm_clampf(vs->atk_env + atk_rate, 0.0f, 1.0f);

        float tgt_p = gate_on * (0.34f + 0.66f * press) * vs->atk_env;
        float p_rate = gate_on > 0.5f ? 0.0110f : 0.0022f;
        vs->press_env += p_rate * (tgt_p - vs->press_env);

        float nz_raw = fl_wb_bipo(&vs->rng);
        vs->breath_nz += (0.14f + 0.36f * tone) * (nz_raw - vs->breath_nz);

        if (vs->sub_cnt == 0u) {
            float y_wg_step = 0.0f;
            float c_disp = -0.42f * disp01;
            float tau_disp = fl_wb_atan_pos((1.0f - c_disp * c_disp) * sin_w0,
                                            2.0f * c_disp + (1.0f + c_disp * c_disp) * cos_w0) / w0_wg;
            float g_lp = flm_clampf(0.42f + 0.52f * tone, 0.38f, 0.96f);
            float a_lp = 1.0f - g_lp;
            float tau_lp = fl_wb_atan_pos(a_lp * sin_w0, 1.0f - a_lp * cos_w0) / w0_wg;
            float d_total = fs_wg / f0_hz;
            float d_rem = d_total - tau_lp - tau_disp;

            if (model == FL_WB_MOD_BOW) {
                float beta = 0.06f + 0.34f * pos;
                float d_brg = flm_clampf(beta * d_total - 0.5f * tau_lp, 2.0f, (float)(FL_WB_DL_B - 4u));
                float d_nut = flm_clampf(d_rem - d_brg, 2.5f, (float)(FL_WB_DL_A - 4u));
                int32_t da_i = vs->d_int_a;
                if (da_i < 1) { da_i = (int32_t)flm_floorf(d_nut - 1.5f); if (da_i < 1) da_i = 1; }
                float delta_a = d_nut - (float)da_i;
                if (delta_a < 1.35f && da_i > 1) {
                    da_i--; delta_a += 1.0f;
                    vs->th_x1 = fl_wb_ring_read(vs->dl_a, FL_WB_DL_A, vs->wp_a, da_i + 1);
                    vs->th_x2 = fl_wb_ring_read(vs->dl_a, FL_WB_DL_A, vs->wp_a, da_i + 2);
                } else if (delta_a > 2.65f && da_i < (int32_t)(FL_WB_DL_A - 4u)) {
                    da_i++; delta_a -= 1.0f;
                    vs->th_x1 = fl_wb_ring_read(vs->dl_a, FL_WB_DL_A, vs->wp_a, da_i + 1);
                    vs->th_x2 = fl_wb_ring_read(vs->dl_a, FL_WB_DL_A, vs->wp_a, da_i + 2);
                }
                delta_a = flm_clampf(delta_a, 1.35f, 2.65f);
                vs->d_int_a = (int16_t)da_i;

                int32_t db_i = vs->d_int_b;
                if (db_i < 1) { db_i = (int32_t)flm_floorf(d_brg - 1.5f); if (db_i < 1) db_i = 1; }
                float delta_b = d_brg - (float)db_i;
                if (delta_b < 1.35f && db_i > 1) {
                    db_i--; delta_b += 1.0f;
                    vs->thb_x1 = fl_wb_ring_read(vs->dl_b, FL_WB_DL_B, vs->wp_b, db_i + 1);
                    vs->thb_x2 = fl_wb_ring_read(vs->dl_b, FL_WB_DL_B, vs->wp_b, db_i + 2);
                } else if (delta_b > 2.65f && db_i < (int32_t)(FL_WB_DL_B - 4u)) {
                    db_i++; delta_b -= 1.0f;
                    vs->thb_x1 = fl_wb_ring_read(vs->dl_b, FL_WB_DL_B, vs->wp_b, db_i + 1);
                    vs->thb_x2 = fl_wb_ring_read(vs->dl_b, FL_WB_DL_B, vs->wp_b, db_i + 2);
                }
                delta_b = flm_clampf(delta_b, 1.35f, 2.65f);
                vs->d_int_b = (int16_t)db_i;

                float v_nut_in = fl_wb_thiran2_step(fl_wb_ring_read(vs->dl_a, FL_WB_DL_A, vs->wp_a, da_i),
                                                    delta_a, &vs->th_x1, &vs->th_x2, &vs->th_y1, &vs->th_y2);
                float v_brg_in = fl_wb_thiran2_step(fl_wb_ring_read(vs->dl_b, FL_WB_DL_B, vs->wp_b, db_i),
                                                    delta_b, &vs->thb_x1, &vs->thb_x2, &vs->thb_y1, &vs->thb_y2);
                float disp_out = c_disp * v_nut_in + vs->disp_x1 - c_disp * vs->disp_y1;
                vs->disp_x1 = v_nut_in; vs->disp_y1 = flm_clampf(disp_out, -4.0f, 4.0f);
                v_nut_in = vs->disp_y1;

                float loss = 0.992f - (1.0f - tone) * 0.010f;
                vs->lp_z1 += g_lp * (v_brg_in - vs->lp_z1);
                float v_brg_refl = -vs->lp_z1 * loss + body01 * 0.030f * (0.35f + 0.65f * bore) * vs->sym_coup;
                vs->lp_z2 += (0.72f + 0.24f * tone) * (v_nut_in - vs->lp_z2);
                float v_nut_refl = -vs->lp_z2 * 0.996f;

                float v_bow = vs->press_env * (0.28f + 0.36f * press + 0.06f * turb01 * vs->breath_nz);
                float dv = v_bow - (v_nut_refl + v_brg_refl);
                float bx = flm_fabsf(dv) * (2.6f + 2.4f * (1.0f - press)) + 0.12f;
                float mu = 0.95f / (1.0f + bx * bx * bx);
                float f_bow = flm_tanhf(((0.45f + 0.95f * vs->press_env) * dv * mu) * 1.15f) * 0.72f;
                if (!in->gate && vs->press_env < 0.02f) f_bow *= vs->press_env * 50.0f;

                vs->dl_a[vs->wp_a] = flm_clampf(v_brg_refl + f_bow, -2.5f, 2.5f);
                vs->wp_a = (uint16_t)((vs->wp_a + 1u) % FL_WB_DL_A);
                vs->dl_b[vs->wp_b] = flm_clampf(v_nut_refl + f_bow, -2.5f, 2.5f);
                vs->wp_b = (uint16_t)((vs->wp_b + 1u) % FL_WB_DL_B);

                float brg_sig = v_brg_in - vs->dc_x1 + 0.994f * vs->dc_y1;
                vs->dc_x1 = v_brg_in; vs->dc_y1 = brg_sig;
                y_wg_step = brg_sig * 1.85f;
            } else {
                float d_bore = flm_clampf(d_rem, 3.0f, (float)(FL_WB_DL_A - 4u));
                int32_t da_i = vs->d_int_a;
                if (da_i < 1) { da_i = (int32_t)flm_floorf(d_bore - 1.5f); if (da_i < 1) da_i = 1; }
                float delta_a = d_bore - (float)da_i;
                if (delta_a < 1.35f && da_i > 1) {
                    da_i--; delta_a += 1.0f;
                    vs->th_x1 = fl_wb_ring_read(vs->dl_a, FL_WB_DL_A, vs->wp_a, da_i + 1);
                    vs->th_x2 = fl_wb_ring_read(vs->dl_a, FL_WB_DL_A, vs->wp_a, da_i + 2);
                } else if (delta_a > 2.65f && da_i < (int32_t)(FL_WB_DL_A - 4u)) {
                    da_i++; delta_a -= 1.0f;
                    vs->th_x1 = fl_wb_ring_read(vs->dl_a, FL_WB_DL_A, vs->wp_a, da_i + 1);
                    vs->th_x2 = fl_wb_ring_read(vs->dl_a, FL_WB_DL_A, vs->wp_a, da_i + 2);
                }
                delta_a = flm_clampf(delta_a, 1.35f, 2.65f);
                vs->d_int_a = (int16_t)da_i;

                float y_bore = fl_wb_thiran2_step(fl_wb_ring_read(vs->dl_a, FL_WB_DL_A, vs->wp_a, da_i),
                                                  delta_a, &vs->th_x1, &vs->th_x2, &vs->th_y1, &vs->th_y2);
                float disp_out = c_disp * y_bore + vs->disp_x1 - c_disp * vs->disp_y1;
                vs->disp_x1 = y_bore; vs->disp_y1 = flm_clampf(disp_out, -4.0f, 4.0f);
                y_bore = vs->disp_y1;
                vs->lp_z1 += g_lp * (y_bore - vs->lp_z1);
                float bore_lp = vs->lp_z1;

                if (model == FL_WB_MOD_JET) {
                    float d_jet = flm_clampf(d_total * (0.34f + 0.28f * pos), 2.0f, (float)(FL_WB_DL_B - 3u));
                    float jet_drive = vs->press_env * (0.65f + 0.45f * press);
                    float chiff = turb01 * (0.14f + 0.28f * (1.0f - vs->atk_env)) * vs->breath_nz;
                    vs->dl_b[vs->wp_b] = flm_clampf(-0.85f * bore_lp + chiff, -2.5f, 2.5f);
                    float y_jet = fl_wb_ring_read_lin(vs->dl_b, FL_WB_DL_B, vs->wp_b, d_jet);
                    vs->wp_b = (uint16_t)((vs->wp_b + 1u) % FL_WB_DL_B);

                    float asym = 0.24f * (1.0f - flm_clampf(bore * 1.45f, 0.0f, 1.0f));
                    float jx = flm_clampf(y_jet * (1.65f + 0.95f * jet_drive) + asym, -2.5f, 2.5f);
                    float jet_nl = flm_tanhf((jx - (jx * jx * jx) * 0.16f) * 1.18f) * (0.42f + 0.38f * jet_drive);
                    float j_dc = jet_nl - vs->dc_x1 + 0.992f * vs->dc_y1;
                    vs->dc_x1 = jet_nl; vs->dc_y1 = j_dc;

                    float new_bore = flm_clampf(0.960f * bore_lp + 0.50f * j_dc, -2.5f, 2.5f);
                    vs->dl_a[vs->wp_a] = new_bore;
                    vs->wp_a = (uint16_t)((vs->wp_a + 1u) % FL_WB_DL_A);
                    float oca = flm_clampf((bore - 0.60f) * 2.5f, 0.0f, 1.0f);
                    float bell_rad = (new_bore - bore_lp) * 0.45f + new_bore * 0.78f;
                    y_wg_step = bell_rad * (1.0f - 0.40f * oca) + bore_lp * (0.55f * oca);
                } else if (model == FL_WB_MOD_REED) {
                    float y_half = fl_wb_ring_read_lin(vs->dl_a, FL_WB_DL_A, vs->wp_a, flm_clampf(d_bore * 0.5f, 1.5f, (float)(FL_WB_DL_A - 3u)));
                    float cyl_mix = flm_clampf(1.0f - bore * 2.0f, 0.0f, 1.0f);
                    float a_cone = flm_expf(-FLM_TAU * flm_clampf(f0_hz * 0.65f, 80.0f, 4000.0f) / fs);
                    vs->jet_lp = (1.0f - a_cone) * bore_lp + a_cone * vs->jet_lp;
                    float bore_refl = cyl_mix * (-y_half * 0.964f) + (1.0f - cyl_mix) * (-0.82f * (bore_lp - 0.45f * vs->jet_lp));
                    float p_mouth = vs->press_env * (0.56f + 0.44f * press) + 0.045f * turb01 * vs->breath_nz;
                    float dp = p_mouth - bore_refl;
                    float reed_open = flm_clampf(1.0f - dp * (0.95f + 0.42f * pos), -0.45f, 1.12f);
                    float y_in = flm_tanhf((bore_refl + 0.68f * (1.50f + 0.80f * press) * dp * reed_open) * 0.95f) * 0.92f;
                    vs->dl_a[vs->wp_a] = flm_clampf(y_in, -2.5f, 2.5f);
                    vs->wp_a = (uint16_t)((vs->wp_a + 1u) % FL_WB_DL_A);

                    float reed_ac = bore_refl - vs->dc_x1 + 0.994f * vs->dc_y1;
                    vs->dc_x1 = bore_refl; vs->dc_y1 = reed_ac;
                    float flare = reed_ac - vs->bell_lp;
                    vs->bell_lp += (0.14f + 0.22f * tone) * (reed_ac - vs->bell_lp);
                    float y_raw = (reed_ac * (0.85f - 0.16f * (1.0f - cyl_mix)) + flare * (0.55f + 0.60f * (1.0f - cyl_mix))) * 1.40f;
                    float a_vt = 1.0f - flm_expf(-FLM_TAU * (5200.0f + 4200.0f * tone) / fs_wg);
                    vs->exc_s1 += a_vt * (y_raw - vs->exc_s1);
                    y_wg_step = vs->exc_s1;
                } else {
                    float la1, la2, la3, lip_lp, lip_bp;
                    fl_wb_svf_coef(f0_hz * (0.98f + 0.04f * pos), fs_wg, 0.24f + 0.14f * (1.0f - press), &la1, &la2, &la3);
                    vs->jet_lp += 0.0035f * (bore_lp - vs->jet_lp);
                    float bore_ac = bore_lp - vs->jet_lp;
                    float p_mouth = vs->press_env * (0.56f + 0.44f * press) + 0.035f * turb01 * vs->breath_nz;
                    fl_wb_svf_step(0.25f * p_mouth + 0.88f * bore_ac, la1, la2, la3, &vs->exc_s1, &vs->exc_s2, &lip_lp, &lip_bp);
                    float bore_new = flm_tanhf((lip_bp * (0.85f + 0.55f * press) + bore_ac * (0.68f + 0.16f * press)) * 1.25f) * (0.65f + 0.30f * vs->press_env);
                    vs->dl_a[vs->wp_a] = flm_clampf(bore_new, -2.5f, 2.5f);
                    vs->wp_a = (uint16_t)((vs->wp_a + 1u) % FL_WB_DL_A);
                    vs->bell_lp += (0.07f + 0.18f * bore + 0.14f * tone) * (bore_new - vs->bell_lp);
                    float br_in = bore_new * 0.65f + (bore_new - vs->bell_lp) * 0.95f;
                    float br_ac = br_in - vs->dc_x1 + 0.994f * vs->dc_y1;
                    vs->dc_x1 = br_in; vs->dc_y1 = br_ac;
                    y_wg_step = br_ac * 1.38f;
                }
            }
            vs->wg_y3 = vs->wg_y2; vs->wg_y2 = vs->wg_y1; vs->wg_y1 = vs->wg_y0;
            vs->wg_y0 = flm_clampf(y_wg_step, -2.5f, 2.5f);
        }

        float y_wg;
        if (vs->k_sub == 1u) {
            y_wg = vs->wg_y0;
        } else {
            float frac = (float)vs->sub_cnt / (float)vs->k_sub;
            float ai_lp, ai_bp;
            fl_wb_svf_step(flm_hermite4(frac, vs->wg_y3, vs->wg_y2, vs->wg_y1, vs->wg_y0),
                           ai_a1, ai_a2, ai_a3, &vs->ai_s1, &vs->ai_s2, &ai_lp, &ai_bp);
            y_wg = ai_lp;
        }
        vs->sub_cnt++;
        if (vs->sub_cnt >= vs->k_sub) vs->sub_cnt = 0u;

        float body_sum = 0.0f;
        for (k = 0u; k < FL_WB_BODY_MODES; k++) {
            float blp, bbp;
            float bw = (k == 0u) ? bw0 : ((k == 1u) ? bw1 : bw2);
            fl_wb_svf_step(y_wg, b_a1[k], b_a2[k], b_a3[k], &vs->b_s1[k], &vs->b_s2[k], &blp, &bbp);
            body_sum += (bbp * 0.72f + blp * 0.28f) * bw;
        }
        vs->sym_coup = flm_clampf(body_sum, -1.5f, 1.5f);
        float y_post = y_wg * (1.0f - 0.22f * body01) + body_sum * (0.14f + 0.86f * body01) * 0.75f;

        vs->rms_env += 0.00075f * (y_post * y_post - vs->rms_env);
        float norm_g = flm_clampf(0.58f / (0.045f + flm_sqrtf(vs->rms_env > 1e-6f ? vs->rms_env : 1e-6f)), 0.90f, 3.80f);
        float y_norm = y_post * norm_g * vel_pre;

        float st_lp, st_bp;
        fl_wb_svf_step(y_norm, st_a1, st_a2, st_a3, &vs->st_s1, &vs->st_s2, &st_lp, &st_bp);
        float st_side = (st_bp * 0.25f + 0.040f * turb01 * vs->breath_nz) * (0.20f + 0.80f * turb01);
        float in_l = y_norm * pan_l + st_side;
        float in_r = y_norm * pan_r - st_side;

        float dcl = in_l - vs->out_dc_xl + 0.9965f * vs->out_dc_yl;
        vs->out_dc_xl = in_l; vs->out_dc_yl = dcl;
        float dcr = in_r - vs->out_dc_xr + 0.9965f * vs->out_dc_yr;
        vs->out_dc_xr = in_r; vs->out_dc_yr = dcr;

        float sat_l = flm_tanh_adaa1(dcl * 1.28f, &vs->adaa_l_x1, &vs->adaa_l_F1) * 0.80f;
        float sat_r = flm_tanh_adaa1(dcr * 1.28f, &vs->adaa_r_x1, &vs->adaa_r_F1) * 0.80f;
        float amp = (a0 + da * (float)i) * voice_sc;
        out_l[i] += flm_clampf(sat_l * amp, -0.92f, 0.92f);
        out_r[i] += flm_clampf(sat_r * amp, -0.92f, 0.92f);
    }

    vs->th_x1 = fl_wb_flushf(vs->th_x1); vs->th_x2 = fl_wb_flushf(vs->th_x2);
    vs->th_y1 = fl_wb_flushf(vs->th_y1); vs->th_y2 = fl_wb_flushf(vs->th_y2);
    vs->thb_x1 = fl_wb_flushf(vs->thb_x1); vs->thb_x2 = fl_wb_flushf(vs->thb_x2);
    vs->thb_y1 = fl_wb_flushf(vs->thb_y1); vs->thb_y2 = fl_wb_flushf(vs->thb_y2);
    vs->disp_x1 = fl_wb_flushf(vs->disp_x1); vs->disp_y1 = fl_wb_flushf(vs->disp_y1);
    vs->lp_z1 = fl_wb_flushf(vs->lp_z1); vs->lp_z2 = fl_wb_flushf(vs->lp_z2);
    vs->dc_x1 = fl_wb_flushf(vs->dc_x1); vs->dc_y1 = fl_wb_flushf(vs->dc_y1);
    vs->bell_lp = fl_wb_flushf(vs->bell_lp);
    vs->exc_s1 = fl_wb_flushf(vs->exc_s1); vs->exc_s2 = fl_wb_flushf(vs->exc_s2);
    vs->breath_nz = fl_wb_flushf(vs->breath_nz);
    vs->sym_coup = fl_wb_flushf(vs->sym_coup);
    vs->st_s1 = fl_wb_flushf(vs->st_s1); vs->st_s2 = fl_wb_flushf(vs->st_s2);
    vs->ai_s1 = fl_wb_flushf(vs->ai_s1); vs->ai_s2 = fl_wb_flushf(vs->ai_s2);
    vs->out_dc_xl = fl_wb_flushf(vs->out_dc_xl); vs->out_dc_yl = fl_wb_flushf(vs->out_dc_yl);
    vs->out_dc_xr = fl_wb_flushf(vs->out_dc_xr); vs->out_dc_yr = fl_wb_flushf(vs->out_dc_yr);
    for (k = 0u; k < FL_WB_BODY_MODES; k++) {
        vs->b_s1[k] = fl_wb_flushf(vs->b_s1[k]);
        vs->b_s2[k] = fl_wb_flushf(vs->b_s2[k]);
    }
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_WIND_BOW_KERNEL_H */
