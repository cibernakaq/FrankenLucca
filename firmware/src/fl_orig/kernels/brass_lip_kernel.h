/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #74 BRASS-LIP Physical-Modeling Brass Lip-Reed Waveguide Kernel.
 *   1. Elastic sprung-mass lip-valve differential resonator + Bernoulli flow nonlinearity
 *   2. Bidirectional air-column waveguide delay line with 4-point Lagrange interpolation
 *   3. 8 acoustic horn & mute modes (dual ZDF SVF shaping)
 *   4. Stereo Haas & early brass hall room reflection
 * Zero globals, zero heap, zero dependency on Felucca core headers. */
#ifndef FL_ORIG_BRASS_LIP_KERNEL_H
#define FL_ORIG_BRASS_LIP_KERNEL_H

#include "../fl_orig_dsp.h"
#include "../fl_orig_wdf.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_BL_DL   346u
#define FL_BL_HAAS 28u

enum {
    FL_BL_MUTE_OPEN = 0,
    FL_BL_MUTE_STRAIGHT,
    FL_BL_MUTE_HARMON,
    FL_BL_MUTE_CUP,
    FL_BL_MUTE_BUCKET,
    FL_BL_MUTE_PLUNGER,
    FL_BL_MUTE_ALPHORN,
    FL_BL_MUTE_DIDG,
    FL_BL_MUTE_N
};

typedef struct {
    float           dl_fwd[FL_BL_DL];
    float           dl_bwd[FL_BL_DL];
    float           haas_dl[FL_BL_HAAS];
    uint16_t        wp;
    uint16_t        haas_wp;
    uint32_t        lfsr;
    uint8_t         k_sub;
    uint8_t         sub_cnt;
    uint8_t         inited;
    uint8_t         rsv;

    float           lip_s1, lip_s2;
    float           bell_lp, bore_lp;
    float           bore_dc_x, bore_dc_y;
    float           rad_lp, nz_lp;

    float           m1_s1, m1_s2;
    float           m2_s1, m2_s2;

    float           wg_y0, wg_y1, wg_y2, wg_y3;
    float           ai_s1, ai_s2;

    float           press_env, rms_env, vel01, hall_lp;
    float           dc_xl, dc_yl, dc_xr, dc_yr;
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_r_x1, adaa_r_F1;

    fl_tpt_smooth_t sm_press;
    fl_tpt_smooth_t sm_bell;
    fl_tpt_smooth_t sm_over;
    fl_tpt_smooth_t sm_hall;
} fl_brass_lip_vst_t;

static inline float fl_bl_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) return 0.0f;
    return flm_flush(x);
}

static inline float fl_bl_lfsr_noise(uint32_t *st)
{
    uint32_t l = *st ? (*st & 0x7FFFu) : 0x4A31u;
    if (l == 0u) l = 0x4A31u;
    l = (l >> 1) | (((l ^ (l >> 1)) & 1u) << 14);
    *st = l;
    return (float)l * (2.0f / 32767.0f) - 1.0f;
}

static inline float fl_bl_atan_pos(float num, float den)
{
    if (den < 1e-5f) den = 1e-5f;
    float u = num / den;
    if (u <= 0.0f) return 0.0f;
    if (u <= 1.0f) return u / (1.0f + 0.28f * u * u);
    return (FLM_PI * 0.5f) - (1.0f / u) / (1.0f + 0.28f / (u * u));
}

static inline float fl_bl_ring_at(const float *buf, uint32_t len, uint32_t wp, int32_t delay_i)
{
    int32_t idx = (int32_t)wp - delay_i;
    while (idx < 0) idx += (int32_t)len;
    while ((uint32_t)idx >= len) idx -= (int32_t)len;
    return buf[(uint32_t)idx];
}

static inline float fl_bl_lagrange4_read(const float *buf, uint32_t len, uint32_t wp, float delay_f)
{
    float d = flm_clampf(delay_f, 2.0f, (float)(len - 4u));
    int32_t di = (int32_t)flm_floorf(d);
    float mu = d - (float)di;
    float y0 = fl_bl_ring_at(buf, len, wp, di - 1);
    float y1 = fl_bl_ring_at(buf, len, wp, di);
    float y2 = fl_bl_ring_at(buf, len, wp, di + 1);
    float y3 = fl_bl_ring_at(buf, len, wp, di + 2);
    float m_m1 = mu - 1.0f, m_m2 = mu - 2.0f, m_p1 = mu + 1.0f;
    float c0 = (-1.0f / 6.0f) * mu * m_m1 * m_m2;
    float c1 = 0.5f * m_p1 * m_m1 * m_m2;
    float c2 = -0.5f * m_p1 * mu * m_m2;
    float c3 = (1.0f / 6.0f) * m_p1 * mu * m_m1;
    return c0 * y0 + c1 * y1 + c2 * y2 + c3 * y3;
}

static inline void fl_bl_svf_coef(float fc_hz, float fs, float k_damp, float *a1, float *a2, float *a3)
{
    float fc = flm_clampf(fc_hz, 24.0f, fs * 0.43f);
    float g = flm_tanf(FLM_PI * fc / fs);
    float k = flm_clampf(k_damp, 0.08f, 2.4f);
    float d = 1.0f / (1.0f + g * (g + k));
    *a1 = d;
    *a2 = g * d;
    *a3 = g * (*a2);
}

static inline void fl_bl_svf_step(float in, float a1, float a2, float a3,
                                  float *s1, float *s2, float *lp, float *bp)
{
    float v3 = in - *s2;
    float v1 = a1 * (*s1) + a2 * v3;
    float v2 = (*s2) + a2 * (*s1) + a3 * v3;
    *s1 = flm_clampf(2.0f * v1 - *s1, -6.0f, 6.0f);
    *s2 = flm_clampf(2.0f * v2 - *s2, -6.0f, 6.0f);
    *bp = v1;
    *lp = v2;
}

static inline void fl_brass_lip_note_on(fl_brass_lip_vst_t *vs, const int16_t p[8],
                                        uint32_t voice_idx, uint32_t age, uint8_t vel,
                                        float base_dt)
{
    float vel01 = flm_clampf((float)vel * (1.0f / 127.0f), 0.14f, 1.0f);
    if (!vs->inited) {
        memset(vs, 0, sizeof(*vs));
        vs->inited = 1u;
        fl_tpt_smooth_snap(&vs->sm_press, (float)flm_clampi(p[0], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&vs->sm_bell,  (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&vs->sm_over,  (float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&vs->sm_hall,  (float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f));
    } else {
        memset(vs->dl_fwd, 0, sizeof(vs->dl_fwd));
        memset(vs->dl_bwd, 0, sizeof(vs->dl_bwd));
        vs->lip_s1 = 0.0f; vs->lip_s2 = 0.0f;
        vs->bell_lp = 0.0f; vs->bore_lp = 0.0f;
        vs->bore_dc_x = 0.0f; vs->bore_dc_y = 0.0f;
        vs->rad_lp = 0.0f;
        vs->wg_y0 = vs->wg_y1 = vs->wg_y2 = vs->wg_y3 = 0.0f;
    }

    vs->lfsr = (0x3A5Bu ^ (voice_idx * 0x1F2Du) ^ (age * 0x05B3u)) & 0x7FFFu;
    if (vs->lfsr == 0u) vs->lfsr = 0x4A31u;
    vs->vel01 = vel01;
    vs->press_env = 0.38f + 0.42f * vel01;
    vs->rms_env = 0.105f;
    vs->wp = 0u;
    vs->sub_cnt = 0u;

    float dt = flm_clampf(base_dt, 1e-5f, 0.45f);
    float period = 1.0f / dt;
    vs->k_sub = (period <= 680.0f) ? 1u : ((period <= 1360.0f) ? 2u : 4u);

    float puff = 0.22f * (0.45f + 0.55f * vel01);
    float ph_ofs = (float)(voice_idx & 3u) * 0.25f;
    uint32_t seed_len = (period > 48.0f) ? 18u : 6u;
    for (uint32_t i = 0u; i < seed_len; i++) {
        float env = 1.0f - (float)i / (float)seed_len;
        float seed = puff * env * flm_sin_turns(ph_ofs + (float)i / (float)seed_len);
        vs->dl_fwd[(FL_BL_DL - 1u - i) % FL_BL_DL] = seed;
    }
    vs->lip_s1 = 0.16f * vel01;
}

static inline void fl_brass_lip_render_f32(fl_brass_lip_vst_t *vs, const int16_t p[8], float fs,
                                           uint32_t voice_idx, float dt_1x_in,
                                           float at01, float mw01, float cut_mod, float shp_mod,
                                           float env_q15, uint8_t gate, float pan_val, uint8_t is_mono,
                                           float amp0, float amp1, float vfs_norm,
                                           float *out_l, float *out_r, uint32_t n)
{
    if (!out_l || !out_r || n == 0u) return;
    float inv_fs = 1.0f / fs;

    float press_tgt = flm_clampf((float)flm_clampi(p[0], 0, 127) * (1.0f / 127.0f) + 0.22f * at01 + 0.16f * mw01, 0.05f, 1.15f);
    float tens_bi   = flm_clampf((float)flm_clampi(p[1], -64, 63) * (1.0f / 63.0f), -1.0f, 1.0f);
    float bore01    = flm_clampf((float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f) + shp_mod, 0.0f, 1.0f);
    float bell_tgt  = flm_clampf((float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f) + 0.45f * cut_mod + 0.20f * at01, 0.05f, 1.15f);
    uint32_t mute_mode = (uint32_t)flm_clampi(p[4], 0, (int32_t)FL_BL_MUTE_N - 1);
    float breath01  = flm_clampf((float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float over_tgt  = flm_clampf((float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f) + 0.24f * at01 + 0.16f * cut_mod, 0.0f, 1.15f);
    float hall_tgt  = flm_clampf((float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);

    float dt_1x = flm_clampf(dt_1x_in, 1e-5f, 0.44f);
    float f0_hz = dt_1x * fs;
    uint32_t k_sub = vs->k_sub ? vs->k_sub : 1u;
    float fs_wg = fs / (float)k_sub;
    float period_wg = flm_clampf(fs_wg / f0_hz, 6.0f, (float)(FL_BL_DL * 2u - 10u));

    float g_sm = fl_tpt_smooth_G(90.0f, fs);
    float atk_ms = 0.0020f + 0.0060f * (1.0f - vs->vel01);
    float atk_g = 1.0f - flm_expf(-inv_fs / atk_ms);
    float rel_g = 1.0f - flm_expf(-inv_fs / 0.024f);

    float da = (amp1 - amp0) / (float)n;
    float voice_sc = vfs_norm * 0.495f;
    float vel_pre = 0.44f + 0.60f * vs->vel01;

    float pan01 = 0.5f + pan_val * (0.45f / 64.0f);
    float pan_l = flm_cosf(pan01 * (0.5f * FLM_PI));
    float pan_r = flm_sinf(pan01 * (0.5f * FLM_PI));
    float hall_lp_g = 1.0f - flm_expf(-inv_fs * FLM_TAU * 2600.0f);

    float ai_a1 = 0.0f, ai_a2 = 0.0f, ai_a3 = 0.0f;
    if (k_sub > 1u) {
        float ai_fc = flm_clampf(0.42f * fs / (float)k_sub, 1200.0f, fs * 0.42f);
        fl_bl_svf_coef(ai_fc, fs, 1.4142f, &ai_a1, &ai_a2, &ai_a3);
    }

    float ma1 = 0.0f, ma2 = 0.0f, ma3 = 0.0f, mb1 = 0.0f, mb2 = 0.0f, mb3 = 0.0f;
    for (uint32_t i = 0u; i < n; i++) {
        float press_cur = fl_tpt_smooth_step(&vs->sm_press, press_tgt, g_sm);
        float bell_cur  = fl_tpt_smooth_step(&vs->sm_bell, bell_tgt, g_sm);
        float over_cur  = fl_tpt_smooth_step(&vs->sm_over, over_tgt, g_sm);
        float hall_cur  = fl_tpt_smooth_step(&vs->sm_hall, hall_tgt, g_sm);

        float target_p = gate
            ? flm_clampf((0.46f + 0.54f * press_cur) * (0.45f + 0.55f * vs->vel01) * (0.40f + 0.60f * env_q15), 0.12f, 1.15f)
            : flm_clampf(0.32f * env_q15, 0.0f, 1.0f);
        if (target_p > vs->press_env) vs->press_env += atk_g * (target_p - vs->press_env);
        else vs->press_env += rel_g * (target_p - vs->press_env);

        float raw_nz = fl_bl_lfsr_noise(&vs->lfsr);
        vs->nz_lp += 0.24f * (raw_nz - vs->nz_lp);
        float breath_nz = 0.55f * raw_nz + 0.45f * vs->nz_lp;

        if (vs->sub_cnt == 0u) {
            float f_bell_refl = flm_clampf(f0_hz * (2.6f + 4.4f * bell_cur) * (1.15f - 0.35f * bore01),
                                           950.0f, fs_wg * 0.43f);
            float g_bell = flm_clampf(1.0f - flm_expf(-(1.0f / fs_wg) * FLM_TAU * f_bell_refl), 0.12f, 0.86f);
            float g_bore = flm_clampf(0.76f - 0.38f * bore01 + 0.14f * bell_cur, 0.22f, 0.88f);

            float w0 = flm_clampf(FLM_TAU * f0_hz / fs_wg, 1e-4f, FLM_PI * 0.85f);
            float sw0 = flm_sinf(w0), cw0 = flm_cosf(w0);
            float a_bell = 1.0f - g_bell, a_bore = 1.0f - g_bore;
            float tau_bell = fl_bl_atan_pos(a_bell * sw0, 1.0f - a_bell * cw0) / w0;
            float tau_bore = fl_bl_atan_pos(a_bore * sw0, 1.0f - a_bore * cw0) / w0;
            float tau_lip = 0.014f * period_wg;
            float d_total = flm_clampf(period_wg - tau_bell - tau_bore - tau_lip, 4.5f, (float)(FL_BL_DL * 2u - 8u));
            float d_fwd = d_total * 0.50f, d_bwd = d_total - d_fwd;

            float p_fwd_end = fl_bl_lagrange4_read(vs->dl_fwd, FL_BL_DL, vs->wp, d_fwd);
            float p_bwd_end = fl_bl_lagrange4_read(vs->dl_bwd, FL_BL_DL, vs->wp, d_bwd);

            vs->bell_lp += g_bell * (p_fwd_end - vs->bell_lp);
            float refl_gain = 0.84f + 0.07f * (1.0f - bore01) + 0.03f * press_cur;
            float p_bell_refl = vs->bell_lp * refl_gain;

            vs->bore_lp += g_bore * (p_bell_refl - vs->bore_lp);
            float p_bwd_in = vs->bore_lp * (0.97f - 0.03f * bore01);

            float bore_ac = p_bwd_end - vs->bore_dc_x + 0.9992f * vs->bore_dc_y;
            vs->bore_dc_x = p_bwd_end;
            vs->bore_dc_y = bore_ac;

            float lip_mul = flm_exp2f(tens_bi * (1.5f / 12.0f));
            float f_lip = flm_clampf(f0_hz * lip_mul, 28.0f, fs_wg * 0.41f);
            float lip_k = flm_clampf(0.26f + 0.12f * (1.0f - press_cur) - 0.06f * over_cur, 0.12f, 0.44f);
            float la1, la2, la3;
            fl_bl_svf_coef(f_lip, fs_wg, lip_k, &la1, &la2, &la3);

            float p_mouth = vs->press_env + (0.015f + 0.090f * breath01) * breath_nz * (0.35f + 0.65f * vs->press_env);
            float dp_lip = 0.34f * p_mouth - 0.88f * bore_ac;
            float lip_x, lip_v;
            fl_bl_svf_step(0.24f * p_mouth + 0.88f * bore_ac, la1, la2, la3, &vs->lip_s1, &vs->lip_s2, &lip_x, &lip_v);

            float x_slit = lip_x * (0.14f + 0.20f * over_cur) + lip_v * (0.88f + 0.44f * press_cur);
            float x_open = x_slit > -0.18f ? (x_slit + 0.18f) : 0.0f;
            float adp = flm_fabsf(dp_lip);
            float bern_sqrt = flm_sqrtf(adp + 0.04f) - 0.20f;
            if (bern_sqrt < 0.0f) bern_sqrt = 0.0f;
            float bern_sgn = (dp_lip >= 0.0f) ? 1.0f : -1.0f;
            float bern_flow = x_open * bern_sqrt * bern_sgn * 0.55f;
            float tanh_flow = flm_tanhf((0.95f + 0.65f * over_cur) * (x_open - 0.16f));
            float flow_drive = (0.64f + 0.46f * press_cur + 0.34f * over_cur) * (0.65f * tanh_flow + 0.35f * bern_flow);
            float p_fwd_in = flm_tanhf((0.72f * bore_ac + 0.68f * flow_drive + 0.035f * breath01 * breath_nz) * (0.95f + 0.25f * over_cur))
                           * (0.64f + 0.32f * vs->press_env);

            vs->dl_fwd[vs->wp] = flm_clampf(p_fwd_in, -2.5f, 2.5f);
            vs->dl_bwd[vs->wp] = flm_clampf(p_bwd_in, -2.5f, 2.5f);
            vs->wp++;
            if (vs->wp >= FL_BL_DL) vs->wp = 0u;

            float f_rad = flm_clampf(f0_hz * (0.85f + 1.80f * bell_cur) + 140.0f * (1.0f - bore01), 90.0f, fs_wg * 0.42f);
            float g_rad = 1.0f - flm_expf(-(1.0f / fs_wg) * FLM_TAU * f_rad);
            vs->rad_lp += g_rad * (p_fwd_end - vs->rad_lp);
            float p_rad_hp = p_fwd_end - vs->rad_lp;
            float body_w = 0.42f + 0.36f * bore01;
            float rad_w  = 0.72f + 0.58f * bell_cur + 0.25f * over_cur;
            float y_wg_step = (p_fwd_end * body_w + p_rad_hp * rad_w)
                            + 0.024f * breath01 * breath_nz * vs->press_env;

            vs->wg_y3 = vs->wg_y2; vs->wg_y2 = vs->wg_y1; vs->wg_y1 = vs->wg_y0;
            vs->wg_y0 = flm_clampf(y_wg_step, -2.5f, 2.5f);
        }

        float y_wg;
        if (k_sub == 1u) {
            y_wg = vs->wg_y0;
        } else {
            float frac = (float)vs->sub_cnt / (float)k_sub;
            float y_raw = flm_hermite4(frac, vs->wg_y3, vs->wg_y2, vs->wg_y1, vs->wg_y0);
            float ai_lp, ai_bp;
            fl_bl_svf_step(y_raw, ai_a1, ai_a2, ai_a3, &vs->ai_s1, &vs->ai_s2, &ai_lp, &ai_bp);
            y_wg = ai_lp;
        }
        y_wg = flm_tanh_adaa1(y_wg * 1.30f, &vs->adaa_l_x1, &vs->adaa_l_F1) * 0.78f;
        vs->sub_cnt++;
        if (vs->sub_cnt >= k_sub) vs->sub_cnt = 0u;

        float y_mute = y_wg;
        {
            float lp1, bp1, lp2, bp2;
            float mod_sweep = flm_clampf(0.35f * vs->press_env + 0.45f * bell_cur + 0.35f * cut_mod + 0.25f * at01, 0.0f, 1.2f);
            int upd_m = ((i & 7u) == 0u);
            switch (mute_mode) {
            case FL_BL_MUTE_STRAIGHT:
                if (upd_m) {
                    fl_bl_svf_coef(2150.0f + 700.0f * bell_cur, fs, 0.45f, &ma1, &ma2, &ma3);
                    fl_bl_svf_coef(340.0f, fs, 1.10f, &mb1, &mb2, &mb3);
                }
                fl_bl_svf_step(y_wg, ma1, ma2, ma3, &vs->m1_s1, &vs->m1_s2, &lp1, &bp1);
                fl_bl_svf_step(y_wg, mb1, mb2, mb3, &vs->m2_s1, &vs->m2_s2, &lp2, &bp2);
                y_mute = (y_wg - 0.48f * lp2) * 0.98f + bp1 * 1.06f;
                break;
            case FL_BL_MUTE_HARMON:
                if (upd_m) {
                    fl_bl_svf_coef(1150.0f + 1150.0f * mod_sweep, fs, 0.28f, &ma1, &ma2, &ma3);
                    fl_bl_svf_coef(580.0f, fs, 0.90f, &mb1, &mb2, &mb3);
                }
                fl_bl_svf_step(y_wg, ma1, ma2, ma3, &vs->m1_s1, &vs->m1_s2, &lp1, &bp1);
                fl_bl_svf_step(y_wg - lp1 * 0.25f, mb1, mb2, mb3, &vs->m2_s1, &vs->m2_s2, &lp2, &bp2);
                y_mute = (y_wg - lp2 * 0.65f) * 0.45f + bp1 * 0.92f;
                break;
            case FL_BL_MUTE_CUP:
                if (upd_m) {
                    fl_bl_svf_coef(1350.0f + 650.0f * bell_cur, fs, 0.75f, &ma1, &ma2, &ma3);
                    fl_bl_svf_coef(520.0f, fs, 0.85f, &mb1, &mb2, &mb3);
                }
                fl_bl_svf_step(y_wg, ma1, ma2, ma3, &vs->m1_s1, &vs->m1_s2, &lp1, &bp1);
                fl_bl_svf_step(lp1, mb1, mb2, mb3, &vs->m2_s1, &vs->m2_s2, &lp2, &bp2);
                y_mute = lp1 * 0.78f + bp2 * 0.34f;
                break;
            case FL_BL_MUTE_BUCKET:
                if (upd_m) {
                    fl_bl_svf_coef(880.0f + 420.0f * bell_cur, fs, 0.82f, &ma1, &ma2, &ma3);
                    fl_bl_svf_coef(270.0f, fs, 0.72f, &mb1, &mb2, &mb3);
                }
                fl_bl_svf_step(y_wg, ma1, ma2, ma3, &vs->m1_s1, &vs->m1_s2, &lp1, &bp1);
                fl_bl_svf_step(lp1, mb1, mb2, mb3, &vs->m2_s1, &vs->m2_s2, &lp2, &bp2);
                y_mute = lp1 * 0.76f + bp2 * 0.44f;
                break;
            case FL_BL_MUTE_PLUNGER:
                if (upd_m) {
                    fl_bl_svf_coef(520.0f + 1650.0f * mod_sweep, fs, 0.34f, &ma1, &ma2, &ma3);
                    fl_bl_svf_coef(2800.0f, fs, 0.95f, &mb1, &mb2, &mb3);
                }
                fl_bl_svf_step(y_wg, ma1, ma2, ma3, &vs->m1_s1, &vs->m1_s2, &lp1, &bp1);
                fl_bl_svf_step(lp1 * 0.70f + bp1 * 0.75f, mb1, mb2, mb3, &vs->m2_s1, &vs->m2_s2, &lp2, &bp2);
                y_mute = lp2 * 0.92f;
                break;
            case FL_BL_MUTE_ALPHORN:
                if (upd_m) {
                    fl_bl_svf_coef(240.0f + 120.0f * (1.0f - bore01), fs, 0.65f, &ma1, &ma2, &ma3);
                    fl_bl_svf_coef(720.0f + 500.0f * bell_cur, fs, 0.70f, &mb1, &mb2, &mb3);
                }
                fl_bl_svf_step(y_wg, ma1, ma2, ma3, &vs->m1_s1, &vs->m1_s2, &lp1, &bp1);
                fl_bl_svf_step(y_wg, mb1, mb2, mb3, &vs->m2_s1, &vs->m2_s2, &lp2, &bp2);
                y_mute = y_wg * 0.44f + bp1 * 0.30f + lp2 * 0.28f;
                break;
            case FL_BL_MUTE_DIDG:
                if (upd_m) {
                    fl_bl_svf_coef(420.0f + 260.0f * mod_sweep, fs, 0.32f, &ma1, &ma2, &ma3);
                    fl_bl_svf_coef(1180.0f + 540.0f * mod_sweep, fs, 0.38f, &mb1, &mb2, &mb3);
                }
                fl_bl_svf_step(y_wg, ma1, ma2, ma3, &vs->m1_s1, &vs->m1_s2, &lp1, &bp1);
                fl_bl_svf_step(y_wg, mb1, mb2, mb3, &vs->m2_s1, &vs->m2_s2, &lp2, &bp2);
                y_mute = y_wg * 0.46f + bp1 * 0.72f + bp2 * 0.52f;
                break;
            case FL_BL_MUTE_OPEN:
            default:
                if (upd_m) {
                    fl_bl_svf_coef(flm_clampf(1600.0f + 3600.0f * bell_cur, 800.0f, fs * 0.41f), fs, 0.78f, &ma1, &ma2, &ma3);
                    fl_bl_svf_coef(flm_clampf(f0_hz * 2.2f + 220.0f, 180.0f, 2400.0f), fs, 0.85f, &mb1, &mb2, &mb3);
                }
                fl_bl_svf_step(y_wg, ma1, ma2, ma3, &vs->m1_s1, &vs->m1_s2, &lp1, &bp1);
                fl_bl_svf_step(lp1, mb1, mb2, mb3, &vs->m2_s1, &vs->m2_s2, &lp2, &bp2);
                y_mute = lp1 * 0.80f + bp2 * 0.20f;
                break;
            }
        }

        vs->rms_env += 0.0014f * (y_mute * y_mute - vs->rms_env);
        float rms_cur = flm_sqrtf(vs->rms_env > 1e-6f ? vs->rms_env : 1e-6f);
        float norm_g = flm_clampf(0.55f / (0.032f + rms_cur), 0.62f, 2.95f);
        float y_norm = y_mute * norm_g * vel_pre;

        vs->haas_dl[vs->haas_wp] = flm_clampf(y_norm, -2.5f, 2.5f);
        uint32_t tap1 = (vs->haas_wp + FL_BL_HAAS - 17u) % FL_BL_HAAS;
        uint32_t tap2 = (vs->haas_wp + FL_BL_HAAS - 27u) % FL_BL_HAAS;
        vs->haas_wp++;
        if (vs->haas_wp >= FL_BL_HAAS) vs->haas_wp = 0u;

        float hall_raw = 0.65f * vs->haas_dl[tap1] - 0.55f * vs->haas_dl[tap2];
        vs->hall_lp += hall_lp_g * (hall_raw - vs->hall_lp);
        float hall_w = is_mono ? 0.0f : (0.10f + 0.30f * hall_cur);
        float pan_sgn = (voice_idx & 1u) ? 1.0f : -1.0f;
        float side_sig = vs->hall_lp * hall_w * pan_sgn;

        float in_l = y_norm * pan_l + side_sig;
        float in_r = y_norm * pan_r - side_sig;

        float dcl = in_l - vs->dc_xl + 0.9965f * vs->dc_yl; vs->dc_xl = in_l; vs->dc_yl = dcl;
        float dcr = in_r - vs->dc_xr + 0.9965f * vs->dc_yr; vs->dc_xr = in_r; vs->dc_yr = dcr;

        float sat_l = flm_tanhf(dcl * 1.15f) * 0.78f;
        float sat_r = flm_tanhf(dcr * 1.15f) * 0.78f;
        float amp = (amp0 + da * (float)i) * voice_sc;
        out_l[i] += flm_clampf(sat_l * amp, -0.92f, 0.92f);
        out_r[i] += flm_clampf(sat_r * amp, -0.92f, 0.92f);
    }

    vs->lip_s1    = fl_bl_flushf(vs->lip_s1);    vs->lip_s2    = fl_bl_flushf(vs->lip_s2);
    vs->bell_lp   = fl_bl_flushf(vs->bell_lp);   vs->bore_lp   = fl_bl_flushf(vs->bore_lp);
    vs->bore_dc_x = fl_bl_flushf(vs->bore_dc_x); vs->bore_dc_y = fl_bl_flushf(vs->bore_dc_y);
    vs->rad_lp    = fl_bl_flushf(vs->rad_lp);    vs->nz_lp     = fl_bl_flushf(vs->nz_lp);
    vs->m1_s1     = fl_bl_flushf(vs->m1_s1);     vs->m1_s2     = fl_bl_flushf(vs->m1_s2);
    vs->m2_s1     = fl_bl_flushf(vs->m2_s1);     vs->m2_s2     = fl_bl_flushf(vs->m2_s2);
    vs->ai_s1     = fl_bl_flushf(vs->ai_s1);     vs->ai_s2     = fl_bl_flushf(vs->ai_s2);
    vs->hall_lp   = fl_bl_flushf(vs->hall_lp);
    vs->dc_xl     = fl_bl_flushf(vs->dc_xl);     vs->dc_yl     = fl_bl_flushf(vs->dc_yl);
    vs->dc_xr     = fl_bl_flushf(vs->dc_xr);     vs->dc_yr     = fl_bl_flushf(vs->dc_yr);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_BRASS_LIP_KERNEL_H */
