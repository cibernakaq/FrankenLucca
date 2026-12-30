/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #89 PIANO-PM stiff-string physical modeling piano.
 *   - 3-string unison waveguide with cubic Lagrange interpolation
 *   - 1st-order dispersion allpass for pitch-scaled inharmonicity
 *   - Asymmetric Chaigne & Askenfelt (JASA 1994) felt hammer impulse
 *   - 4-band SIMD soundboard modal resonator bank
 * Zero globals, zero heap, zero dependency on core.h / dsp_float.h / ul_dsp_compat.h. */
#ifndef FL_ORIG_PIANO_PM_KERNEL_H
#define FL_ORIG_PIANO_PM_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_PPM_STRINGS 3u
#define FL_PPM_DL_LEN  2048u
#define FL_PPM_DL_MASK (FL_PPM_DL_LEN - 1u)

typedef struct {
    uint16_t wp[FL_PPM_STRINGS];
    float ap_x[FL_PPM_STRINGS];
    float ap_y[FL_PPM_STRINGS];
    float lp_y[FL_PPM_STRINGS];
    float sb_y1[4];
    float sb_y2[4];
    float sb_c1[4];
    float sb_c2[4];
    float sb_g[4];
    float h_phase;
    float h_inc;
    float h_amp;
    float h_pow;
    float symp_y;
    float symp_lp;
    float damper_env;
    float dc_x, dc_y;
    float f0;
    float vel_g;
    uint8_t prev_gate;
    uint8_t note;
    uint8_t active;
} fl_ppm_voice_t;

static inline void fl_ppm_init_soundboard(fl_ppm_voice_t *vs, uint32_t model, float fs)
{
    static const float SB_FREQ[6][4] = {
        { 108.0f, 232.0f, 488.0f, 1140.0f },
        { 138.0f, 286.0f, 590.0f, 1320.0f },
        {  96.0f, 204.0f, 412.0f,  860.0f },
        { 165.0f, 430.0f, 980.0f, 2240.0f },
        { 148.0f, 360.0f, 820.0f, 1980.0f },
        { 195.0f, 490.0f, 1080.0f, 2400.0f },
    };
    static const float SB_R[6][4] = {
        { 0.994f, 0.992f, 0.988f, 0.982f },
        { 0.992f, 0.990f, 0.985f, 0.978f },
        { 0.995f, 0.992f, 0.986f, 0.976f },
        { 0.996f, 0.994f, 0.991f, 0.988f },
        { 0.990f, 0.987f, 0.982f, 0.975f },
        { 0.996f, 0.994f, 0.990f, 0.984f },
    };
    static const float SB_G[6][4] = {
        { 0.042f, 0.036f, 0.028f, 0.022f },
        { 0.038f, 0.040f, 0.030f, 0.020f },
        { 0.046f, 0.032f, 0.020f, 0.012f },
        { 0.036f, 0.042f, 0.038f, 0.032f },
        { 0.034f, 0.038f, 0.036f, 0.034f },
        { 0.040f, 0.034f, 0.026f, 0.018f },
    };
    uint32_t m = model < 6u ? model : 0u;
    float inv_fs = 1.0f / fs;
    for (uint32_t b = 0u; b < 4u; b++) {
        float w = SB_FREQ[m][b] * inv_fs;
        float r = SB_R[m][b];
        vs->sb_c1[b] = 2.0f * r * flm_cosf(w * FLM_TAU);
        vs->sb_c2[b] = -(r * r);
        vs->sb_g[b]  = SB_G[m][b];
        vs->sb_y1[b] = 0.0f;
        vs->sb_y2[b] = 0.0f;
    }
}

static inline float fl_ppm_lagrange_read(const float *buf, uint16_t wp, float delay)
{
    int32_t d_int = (int32_t)delay;
    float frac = delay - (float)d_int;
    if (d_int < 2) { d_int = 2; frac = 0.0f; }
    if (d_int > (int32_t)(FL_PPM_DL_LEN - 4u)) { d_int = (int32_t)(FL_PPM_DL_LEN - 4u); frac = 0.0f; }
    float y0 = buf[(wp + FL_PPM_DL_LEN - (uint32_t)(d_int - 1)) & FL_PPM_DL_MASK];
    float y1 = buf[(wp + FL_PPM_DL_LEN - (uint32_t)d_int) & FL_PPM_DL_MASK];
    float y2 = buf[(wp + FL_PPM_DL_LEN - (uint32_t)(d_int + 1)) & FL_PPM_DL_MASK];
    float y3 = buf[(wp + FL_PPM_DL_LEN - (uint32_t)(d_int + 2)) & FL_PPM_DL_MASK];
    float fm1 = frac + 1.0f, fm2 = frac - 1.0f, fm3 = frac - 2.0f;
    return (-frac * fm2 * fm3 * (1.0f / 6.0f)) * y0 +
           (fm1 * fm2 * fm3 * 0.5f) * y1 +
           (-fm1 * frac * fm3 * 0.5f) * y2 +
           (fm1 * frac * fm2 * (1.0f / 6.0f)) * y3;
}

static inline void fl_ppm_note_on(fl_ppm_voice_t *vs, float dl[FL_PPM_STRINGS][FL_PPM_DL_LEN],
                                  const int16_t p[8], float fs, uint8_t note, uint8_t vel)
{
    uint32_t model = (uint32_t)flm_clampi(p[0], 0, 5);
    float hammer01 = (float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f);
    float vel01 = (float)(vel ? vel : 100u) * (1.0f / 127.0f);
    float f0 = 440.0f * flm_exp2f(((float)note - 69.0f) * (1.0f / 12.0f));

    for (uint32_t s = 0u; s < FL_PPM_STRINGS; s++) {
        memset(dl[s], 0, FL_PPM_DL_LEN * sizeof(float));
        vs->wp[s] = 0u;
        vs->ap_x[s] = 0.0f;
        vs->ap_y[s] = 0.0f;
        vs->lp_y[s] = 0.0f;
    }

    fl_ppm_init_soundboard(vs, model, fs);
    vs->f0 = f0;
    vs->note = note;
    vs->vel_g = 0.25f + 0.75f * vel01;

    float dur_ms = 4.2f - 2.6f * hammer01 - 0.9f * vel01;
    if (model == 2u) dur_ms += 1.6f;
    else if (model == 4u) dur_ms -= 1.2f;
    float p_scale = flm_powf(f0 / 130.81f, -0.65f);
    dur_ms = flm_clampf(dur_ms * p_scale, 0.28f, 5.5f);
    vs->h_phase = 0.0f;
    vs->h_inc = 1000.0f / (dur_ms * fs);
    vs->h_amp = (0.48f + 0.34f * vel01) * (model == 4u ? 1.15f : 1.0f);
    vs->h_pow = 2.4f - 1.3f * hammer01;
    vs->symp_y = 0.0f;
    vs->symp_lp = 0.0f;
    vs->damper_env = 0.0f;
    vs->dc_x = 0.0f;
    vs->dc_y = 0.0f;
    vs->prev_gate = 1u;
    vs->active = 1u;
}

static inline void fl_ppm_render_f32(fl_ppm_voice_t *vs, float dl[FL_PPM_STRINGS][FL_PPM_DL_LEN],
                                     const fl_orig_voice_in_t *in, float a0, float a1, float f0_hz,
                                     float *out_l, float *out_r, uint32_t n)
{
    if (!vs || !vs->active || !dl || !out_l || !out_r || n == 0u) return;
    if (a0 <= 1e-6f && a1 <= 1e-6f && !in->gate) return;

    float fs = in->sample_rate;
    uint32_t model = (uint32_t)flm_clampi(in->p[0], 0, 5);
    float stiff01  = (float)flm_clampi(in->p[2], 0, 127) * (1.0f / 127.0f);
    float uni01    = (float)flm_clampi(in->p[3], 0, 127) * (1.0f / 127.0f);
    float body01   = (float)flm_clampi(in->p[4], 0, 127) * (1.0f / 127.0f);
    float symp01   = (float)flm_clampi(in->p[5], 0, 127) * (1.0f / 127.0f);
    float damp01   = (float)flm_clampi(in->p[6], 0, 127) * (1.0f / 127.0f);
    float tone01   = (float)flm_clampi(in->p[7], 0, 127) * (1.0f / 127.0f);

    float f0 = (f0_hz > 20.0f && f0_hz < 6000.0f) ? f0_hz : vs->f0;
    float det = uni01 * (0.00045f + 0.0018f * (model == 3u ? 2.8f : 1.0f));
    float ap_a = flm_clampf(-0.08f - stiff01 * 0.58f * (0.35f + 0.65f * flm_clampf(f0 / 1200.0f, 0.0f, 1.0f)), -0.78f, -0.02f);
    float ap_pd = (1.0f - ap_a) / (1.0f + ap_a);
    if (vs->prev_gate && !in->gate && model <= 2u) {
        vs->damper_env = 0.055f * (0.4f + 0.6f * vs->vel_g);
    }
    vs->prev_gate = (uint8_t)(in->gate ? 1u : 0u);
    float base_lp = flm_clampf(0.58f + (1.0f - damp01) * 0.30f - (model == 2u ? 0.08f : 0.0f), 0.32f, 0.92f);
    float hi_comp = flm_clampf((f0 - 440.0f) / 3200.0f, 0.0f, 1.0f);
    float lp_g = flm_clampf(base_lp + hi_comp * (0.94f - base_lp) * 0.85f, 0.32f, 0.95f);
    float lp_pd = (1.0f - lp_g) / lp_g;
    float base_dl = flm_clampf(fs / f0 - ap_pd - lp_pd, 4.0f, (float)(FL_PPM_DL_LEN - 8u));
    float dls[FL_PPM_STRINGS] = {
        base_dl * (1.0f - det),
        base_dl,
        base_dl * (1.0f + det * 1.13f),
    };
    float fb_hi = flm_clampf((f0 - 520.0f) / 3000.0f, 0.0f, 1.0f) * 0.00045f;
    float fb_g = flm_clampf(0.9995f - damp01 * 0.0017f + (f0 < 180.0f ? 0.0002f : 0.0f) + fb_hi, 0.9945f, 0.99985f);
    if (!in->gate) fb_g *= 0.9965f;

    float da = (a1 - a0) / (float)n;
    float gain_cur = a0 * vs->vel_g;
    float gain_step = da * vs->vel_g;

    fl_f32x4_t vc1 = fl_vloadu4(vs->sb_c1);
    fl_f32x4_t vc2 = fl_vloadu4(vs->sb_c2);
    fl_f32x4_t vg  = fl_vloadu4(vs->sb_g);
    fl_f32x4_t vy1 = fl_vloadu4(vs->sb_y1);
    fl_f32x4_t vy2 = fl_vloadu4(vs->sb_y2);

    float dcx = vs->dc_x, dcy = vs->dc_y;
    float lid_lp = vs->symp_lp;
    float lid_c = 0.14f + 0.72f * tone01;

    for (uint32_t i = 0u; i < n; i++) {
        float exc = 0.0f;
        if (vs->h_phase < 1.0f) {
            float s_h = flm_sin_turns(vs->h_phase * 0.5f);
            float h_env = flm_powf(flm_clampf(s_h, 0.0f, 1.0f), vs->h_pow);
            float h_bi = h_env * (1.0f - 2.0f * vs->h_phase);
            exc = vs->h_amp * 1.35f * h_bi;
            if (model == 4u && vs->h_phase < 0.28f)
                exc += 0.35f * vs->h_amp * flm_sin_turns(vs->h_phase * 3.5f);
            vs->h_phase += vs->h_inc;
        }
        if (vs->damper_env > 1e-4f) {
            exc += vs->damper_env * flm_sin_turns(vs->damper_env * 6.0f);
            vs->damper_env *= 0.968f;
        }

        float str_l = 0.0f, str_r = 0.0f, str_sum = 0.0f;
        for (uint32_t s = 0u; s < FL_PPM_STRINGS; s++) {
            float y = fl_ppm_lagrange_read(dl[s], vs->wp[s], dls[s]);
            float ap = ap_a * y + vs->ap_x[s] - ap_a * vs->ap_y[s];
            vs->ap_x[s] = y;
            vs->ap_y[s] = ap;
            vs->lp_y[s] += lp_g * (ap - vs->lp_y[s]);
            float w = flm_clampf(exc * (s == 1u ? 0.42f : 0.34f) + vs->lp_y[s] * fb_g, -2.5f, 2.5f);
            dl[s][vs->wp[s]] = w;
            vs->wp[s] = (uint16_t)((vs->wp[s] + 1u) & FL_PPM_DL_MASK);
            str_sum += y;
            if (s == 0u) str_l += y * 0.85f;
            else if (s == 1u) { str_l += y * 0.5f; str_r += y * 0.5f; }
            else str_r += y * 0.85f;
        }
        str_sum *= (1.0f / 3.0f);

        float sb_att = (vs->h_phase < 1.0f) ? 0.30f : 1.0f;
        float strike_tap = fl_ppm_lagrange_read(dl[1], vs->wp[1], dls[1] * (1.0f / 7.0f));
        float str_comb = (str_sum - 0.22f * strike_tap) * sb_att;
        fl_f32x4_t vexc = fl_vsplat4(str_comb);
        fl_f32x4_t vnew = fl_vfma4(vc1, vy1, fl_vfma4(vc2, vy2, vexc));
        fl_f32x4_t vout = fl_vmul4(vnew, vg);
        vy2 = vy1;
        vy1 = vnew;
        float sb = fl_vhsum4(vout) * (0.45f + 1.15f * body01);

        float symp = 0.0f;
        if (symp01 > 0.01f) {
            vs->symp_y = vs->symp_y * 0.9965f + (str_sum + sb * 0.4f) * 0.018f * symp01;
            symp = vs->symp_y;
        }

        float ml = (str_l * 0.90f + sb * 0.80f + symp) * 2.05f;
        float mr = (str_r * 0.90f + sb * 0.80f + symp * 0.85f) * 2.05f;
        lid_lp += lid_c * (0.5f * (ml + mr) - lid_lp);
        float diff = 0.5f * (ml - mr);
        float yl = flm_tanhf((lid_lp + diff) * 0.88f) * 1.05f;
        float yr = flm_tanhf((lid_lp - diff) * 0.88f) * 1.05f;
        float dc_in = 0.5f * (yl + yr);
        float dc_o = dc_in - dcx + 0.996f * dcy; dcx = dc_in; dcy = dc_o;
        float corr = dc_o - dc_in;
        out_l[i] += (yl + corr) * gain_cur;
        out_r[i] += (yr + corr) * gain_cur;
        gain_cur += gain_step;
    }

    fl_vstoreu4(vs->sb_y1, vy1);
    fl_vstoreu4(vs->sb_y2, vy2);
    vs->symp_lp = flm_flush(lid_lp);
    vs->dc_x = flm_flush(dcx);
    vs->dc_y = flm_flush(dcy);
}

static inline void fl_ppm_symp_post_q15(float bus[128], uint8_t *wp_io, int32_t *out, uint32_t n, int32_t symp_p)
{
    float symp01 = (float)flm_clampi(symp_p, 0, 127) * (1.0f / 127.0f);
    if (symp01 <= 0.02f || n == 0u) return;
    float g = 0.09f * symp01;
    uint8_t wp = *wp_io;
    for (uint32_t i = 0u; i < n; i++) {
        float x = (float)out[i] * (1.0f / 32768.0f);
        float d1 = bus[(wp - 47u) & 127u];
        float d2 = bus[(wp - 97u) & 127u];
        float res = 0.5f * (d1 + d2);
        bus[wp] = flm_clampf(x * 0.45f + res * 0.72f, -2.0f, 2.0f);
        wp = (uint8_t)((wp + 1u) & 127u);
        out[i] = flm_clampi(out[i] + (int32_t)(res * g * 32768.0f), -262144, 262144);
    }
    *wp_io = wp;
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_PIANO_PM_KERNEL_H */
