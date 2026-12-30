/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #59 BS-MONO Bass & Acid Synthesizer Kernel:
 *   - Dual PolyBLEP/PolyBLAMP DCOs (Tri/Saw/Pulse/PWM morph, detune, interval & hard-sync)
 *   - Dedicated Sub-Oscillator (-1 / -2 oct, Sine / Tri / Pulse / Saw)
 *   - Audio-rate Oscillator-to-Filter FM (DCO2 -> Ladder cutoff)
 *   - Acid 12/24 dB OTA & TB-303 Diode Ladder Filter (reusing fl_nr2_diode_tick)
 *   - Tempo-synced LFO GRID wobble modulator (OFF, 1/1 .. 1/32, triplet & dotted)
 *   - Steady 2x oversampling + ADAA1 + HIIR halfband decimator + causal RMS AGC
 * Zero mutable globals, zero heap, zero dependency on Felucca core headers. */
#ifndef FL_ORIG_BS2_KERNEL_H
#define FL_ORIG_BS2_KERNEL_H

#include "../fl_orig_dsp.h"
#include "../fl_orig_wdf.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    FL_BS2_SUB_OFF = 0,
    FL_BS2_SUB_M1_SIN,
    FL_BS2_SUB_M1_TRI,
    FL_BS2_SUB_M1_PLS,
    FL_BS2_SUB_M1_SAW,
    FL_BS2_SUB_M2_SIN,
    FL_BS2_SUB_M2_TRI,
    FL_BS2_SUB_M2_PLS,
    FL_BS2_SUB_M2_SAW,
    FL_BS2_SUB_N
};

enum {
    FL_BS2_GRID_OFF = 0,
    FL_BS2_GRID_1_1,
    FL_BS2_GRID_1_2,
    FL_BS2_GRID_1_2D,
    FL_BS2_GRID_1_4,
    FL_BS2_GRID_1_4T,
    FL_BS2_GRID_1_4D,
    FL_BS2_GRID_1_8,
    FL_BS2_GRID_1_8T,
    FL_BS2_GRID_1_16,
    FL_BS2_GRID_1_16T,
    FL_BS2_GRID_1_32,
    FL_BS2_GRID_N
};

/* Cycles per beat (quarter note = 1.0f) for LFO GRID */
static const float FL_BS2_GRID_CPB[FL_BS2_GRID_N] = {
    0.0f,
    0.25f,          /* 1/1 */
    0.50f,          /* 1/2 */
    1.0f / 3.0f,    /* 1/2D (3 beats) */
    1.00f,          /* 1/4 */
    1.50f,          /* 1/4T */
    2.0f / 3.0f,    /* 1/4D (1.5 beats) */
    2.00f,          /* 1/8 */
    3.00f,          /* 1/8T */
    4.00f,          /* 1/16 */
    6.00f,          /* 1/16T */
    8.00f           /* 1/32 */
};

typedef struct {
    float         ph1;
    float         ph2;
    float         sub_ph;
    float         lad[4];
    float         diode_fb[3];
    float         dc_x, dc_y;
    float         lfo_ph;
    uint32_t      rng;
    uint8_t       inited;
    float         rms_sq;
    float         agc_g;
    float         agc_tgt;
    float         sync_blep;
    float         adaa_pre_x1, adaa_pre_F1;
    float         adaa_out_x1, adaa_out_F1;
#if !defined(__PI32V2__)
    flm_hiir_2x_t hiir;
#endif
} fl_bs2_vst_t;

static inline float fl_bs2_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float fl_bs2_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return flm_flush(x);
}

static inline float fl_bs2_wrap01(float p)
{
    return p - flm_floorf(p);
}

static inline float fl_bs2_tanhf(float x)
{
    if (x >= 3.0f) return 1.0f;
    if (x <= -3.0f) return -1.0f;
    {
        float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }
}

static inline float fl_bs2_blep(float p, float dt)
{
    if (dt <= 1e-6f || dt >= 0.45f)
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

static inline float fl_bs2_tri(float p, float dt)
{
    return flm_tri_blamp(p, dt);
}

static inline float fl_bs2_saw(float p, float dt)
{
    return (2.0f * p - 1.0f) - fl_bs2_blep(p, dt);
}

static inline float fl_bs2_pulse(float p, float dt, float pw)
{
    float s = (p < pw) ? 1.0f : -1.0f;
    float p2 = p - pw;
    if (p2 < 0.0f) p2 += 1.0f;
    s += fl_bs2_blep(p, dt);
    s -= fl_bs2_blep(p2, dt);
    return s;
}

static inline float fl_bs2_dco_wave(float p, float dt, float shp01, float pw)
{
    if (shp01 < 0.3333f) {
        float t = shp01 * 3.0f;
        float tri = fl_bs2_tri(p, dt);
        float saw = fl_bs2_saw(p, dt);
        return tri + t * (saw - tri);
    } else if (shp01 < 0.6667f) {
        float t = (shp01 - 0.3333f) * 3.0f;
        float saw = fl_bs2_saw(p, dt);
        float sqr = fl_bs2_pulse(p, dt, 0.50f);
        return saw + t * (sqr - saw);
    } else {
        return fl_bs2_pulse(p, dt, pw);
    }
}

static inline float fl_bs2_sub_wave(float p, float dt, uint32_t sub_mode)
{
    uint32_t w = (sub_mode - 1u) & 3u;
    switch (w) {
    default:
    case 0u: return flm_sin_turns(p);
    case 1u: return fl_bs2_tri(p, dt);
    case 2u: return fl_bs2_pulse(p, dt, 0.50f);
    case 3u: return fl_bs2_saw(p, dt);
    }
}

static inline void fl_bs2_note_on(fl_bs2_vst_t *vs, uint32_t init_ph_u32,
                                  uint32_t rng_seed, int preserve_filter)
{
    if (!vs)
        return;
    if (!preserve_filter) {
        memset(vs, 0, sizeof *vs);
        vs->ph1 = (float)init_ph_u32 * (1.0f / 4294967296.0f);
        vs->ph2 = fl_bs2_wrap01(vs->ph1 + 0.27f);
        vs->sub_ph = fl_bs2_wrap01(vs->ph1 * 0.5f);
        vs->lfo_ph = 0.0f;
#if !defined(__PI32V2__)
        flm_hiir_2x_init(&vs->hiir);
#endif
    } else {
        vs->lfo_ph = 0.0f;
    }
    vs->rng = rng_seed ? rng_seed : 0xB5200059u;
    vs->rms_sq  = 0.045f;
    vs->agc_g   = 1.60f;
    vs->agc_tgt = 1.60f;
    vs->inited  = 1u;
}

static inline void fl_bs2_render(fl_bs2_vst_t *vs,
                                 float sample_rate,
                                 float dt1_in,
                                 float shp01_in,
                                 int32_t det_p,
                                 uint32_t sub_md,
                                 float flt_fm01,
                                 float cut_base,
                                 float res01,
                                 int32_t acid_p,
                                 uint32_t grid_i,
                                 float bpm_in,
                                 int32_t ftype,
                                 float *out_buf,
                                 uint32_t n)
{
    float fs = sample_rate > 1.0f ? sample_rate : 44100.0f;
    float shp01 = fl_bs2_clampf(shp01_in, 0.0f, 1.0f);
    float pw = (shp01 > 0.6667f) ? fl_bs2_clampf(0.50f - (shp01 - 0.6667f) * 1.18f, 0.10f, 0.50f) : 0.50f;
    int is_12db  = ((acid_p >= 32 && acid_p < 64) || acid_p >= 96);
    int is_diode = (acid_p >= 64);
    float drv01  = (float)acid_p * (1.0f / 127.0f);
    float pre_drv = 1.0f + 2.65f * drv01 * drv01;
    float dt1 = fl_bs2_clampf(dt1_in, 1e-6f, 0.43f);
    float semi2 = 0.0f, cents2 = 0.0f;
    int sync_on = 0;
    float dt2, dt_sub, sub_lvl, lfo_dt = 0.0f;
    float k_max, k_fb, bass_comp;
    float s0, s1, s2, s3, dc_x, dc_y;
    float inv_n, agc, dagc, blk_sq = 0.0f;
    uint32_t os_n = 1u;
    float os_inv, dt1_s, dt2_s, dt_sub_s, lfo_dt_s, fs_eff, G_blk = 0.0f;
    uint32_t i;

    if (!vs || !out_buf || n == 0u)
        return;

    if (sub_md >= FL_BS2_SUB_N)
        sub_md = FL_BS2_SUB_OFF;
    if (grid_i >= FL_BS2_GRID_N)
        grid_i = FL_BS2_GRID_OFF;

    if (det_p < -31) {
        semi2 = -12.0f;
        cents2 = (float)(det_p + 48) * 1.15f;
    } else if (det_p < 0) {
        cents2 = (float)det_p * 1.8f;
        if (det_p <= -16) sync_on = 1;
    } else if (det_p <= 31) {
        cents2 = (float)det_p * 1.45f;
    } else {
        semi2 = (det_p >= 48) ? 12.0f : 7.0f;
        cents2 = (float)(det_p - 40) * 1.1f;
    }
    dt2 = dt1 * flm_exp2f((semi2 + cents2 * 0.01f) * (1.0f / 12.0f));
    if (dt2 > 0.44f) dt2 = 0.44f;

    dt_sub = (sub_md >= FL_BS2_SUB_M2_SIN) ? (dt1 * 0.25f) : (dt1 * 0.50f);
    sub_lvl = (sub_md > FL_BS2_SUB_OFF) ? 0.56f : 0.0f;

    if (grid_i > FL_BS2_GRID_OFF) {
        float bpm = (bpm_in >= 40.0f && bpm_in <= 300.0f) ? bpm_in : 120.0f;
        float hz = (bpm * (1.0f / 60.0f)) * FL_BS2_GRID_CPB[grid_i];
        lfo_dt = hz / fs;
        if (lfo_dt > 0.10f) lfo_dt = 0.10f;
    }

    k_max = is_12db ? (is_diode ? 2.15f : 1.95f) : (is_diode ? 4.25f : 3.95f);
    k_fb = res01 * res01 * k_max;
    if (res01 > 0.2f)
        k_fb = (0.35f * res01 + 0.65f * res01 * res01) * k_max;
    bass_comp = 1.0f + 0.36f * res01;

    s0 = vs->lad[0]; s1 = vs->lad[1]; s2 = vs->lad[2]; s3 = vs->lad[3];
    dc_x = vs->dc_x; dc_y = vs->dc_y;
    inv_n = 1.0f / (float)n;
    agc = vs->agc_g;
    dagc = (vs->agc_tgt - agc) * inv_n;

#if !defined(__PI32V2__)
    os_n = 2u;
#endif
    os_inv = (os_n == 2u) ? 0.5f : 1.0f;
    dt1_s = dt1 * os_inv;
    dt2_s = dt2 * os_inv;
    dt_sub_s = dt_sub * os_inv;
    lfo_dt_s = lfo_dt * os_inv;
    fs_eff = (os_n == 2u) ? (2.0f * fs) : fs;

    for (i = 0u; i < n; i++) {
        float sat_arr[2] = { 0.0f, 0.0f };
        float sat, dc;
        uint32_t os;

        for (os = 0u; os < os_n; os++) {
            float osc1, osc2, sub_s = 0.0f;
            float mix, xin, wob_cut = 0.0f, fm_cut, cut_c, G, fout;

            if (sync_on) {
                float p1_next = vs->ph1 + dt1_s;
                osc1 = fl_bs2_dco_wave(vs->ph1, dt1_s, shp01, pw);
                osc2 = fl_bs2_dco_wave(vs->ph2, dt2_s, shp01, pw) + vs->sync_blep;
                vs->sync_blep = 0.0f;
                if (p1_next >= 1.0f) {
                    float frac = (p1_next - 1.0f) / (dt1_s > 1e-6f ? dt1_s : 1e-6f);
                    float p2_at, step;
                    if (frac < 0.0f) frac = 0.0f;
                    if (frac > 1.0f) frac = 1.0f;
                    p2_at = fl_bs2_wrap01(vs->ph2 + (1.0f - frac) * dt2_s);
                    step = fl_bs2_dco_wave(0.0f, 0.0f, shp01, pw) - fl_bs2_dco_wave(p2_at, 0.0f, shp01, pw);
                    osc2 += (step * 0.5f) * flm_blep_before(-(1.0f - frac));
                    vs->sync_blep = (step * 0.5f) * flm_blep_after(frac);
                    vs->ph1 = fl_bs2_wrap01(p1_next);
                    vs->ph2 = fl_bs2_wrap01(frac * dt2_s);
                } else {
                    vs->ph1 = p1_next;
                    vs->ph2 = fl_bs2_wrap01(vs->ph2 + dt2_s);
                }
            } else {
                vs->sync_blep = 0.0f;
                osc1 = fl_bs2_dco_wave(vs->ph1, dt1_s, shp01, pw);
                osc2 = fl_bs2_dco_wave(vs->ph2, dt2_s, shp01, pw);
                vs->ph1 = fl_bs2_wrap01(vs->ph1 + dt1_s);
                vs->ph2 = fl_bs2_wrap01(vs->ph2 + dt2_s);
            }

            if (sub_md > FL_BS2_SUB_OFF) {
                sub_s = fl_bs2_sub_wave(vs->sub_ph, dt_sub_s, sub_md);
                vs->sub_ph = fl_bs2_wrap01(vs->sub_ph + dt_sub_s);
            }

            mix = (0.52f * osc1 + 0.48f * osc2 + sub_lvl * sub_s) * 0.72f;
            xin = flm_tanh_adaa1(mix * pre_drv, &vs->adaa_pre_x1, &vs->adaa_pre_F1) * bass_comp;

            if (lfo_dt_s > 0.0f) {
                float lfo = flm_sin_turns(vs->lfo_ph);
                vs->lfo_ph = fl_bs2_wrap01(vs->lfo_ph + lfo_dt_s);
                wob_cut = lfo * 38.0f;
            }
            fm_cut = (osc2 + 0.35f * sub_s) * (flt_fm01 * 70.0f);
            cut_c = fl_bs2_clampf(cut_base + wob_cut + fm_cut, 0.0f, 127.0f);

            if (flt_fm01 > 0.001f || (os == 0u && (i & 7u) == 0u) || G_blk <= 0.0f) {
                float fc_hz = 28.0f * flm_exp2f(cut_c * (9.20f / 127.0f));
                float g;
                if (fc_hz > fs * 0.40f) fc_hz = fs * 0.40f;
                g = flm_tanf(FLM_PI * fc_hz / fs_eff);
                G_blk = g / (1.0f + g);
            }
            G = G_blk;

            if (is_12db) {
                float G2 = G * G;
                float sig = (1.0f - G) * (s1 + G * s0);
                float y2 = (G2 * xin + sig) / (1.0f + k_fb * G2);
                float fb = xin - k_fb * y2;
                float u = is_diode ? (fl_bs2_tanhf(fb * 1.15f + 0.14f) - 0.139f) : fl_bs2_tanhf(fb);
                float y0 = G * u + (1.0f - G) * s0;
                float u1, y1;
                s0 = fl_bs2_clampf(2.0f * y0 - s0, -4.0f, 4.0f);
                u1 = is_diode ? (fl_bs2_tanhf(y0 * 1.05f - 0.06f) + 0.059f) : y0;
                y1 = G * u1 + (1.0f - G) * s1;
                s1 = fl_bs2_clampf(2.0f * y1 - s1, -4.0f, 4.0f);
                fout = y1;
            } else if (is_diode) {
                fout = fl_nr2_diode_tick(&s0, &s1, &s2, &s3,
                                         &vs->diode_fb[0], &vs->diode_fb[1], &vs->diode_fb[2],
                                         xin, G * (1.0f / (1.0f - G + 1e-4f)), res01,
                                         1.0f + drv01 * 1.4f, 0.14f);
            } else {
                float G2 = G * G;
                float G4 = G2 * G2;
                float sig = (1.0f - G) * (s3 + G * (s2 + G * (s1 + G * s0)));
                float y4 = (G4 * xin + sig) / (1.0f + k_fb * G4);
                float fb = xin - k_fb * y4;
                float u = fl_bs2_tanhf(fb);
                float y0 = G * u + (1.0f - G) * s0;
                float y1, y2, y3;
                s0 = fl_bs2_clampf(2.0f * y0 - s0, -4.0f, 4.0f);
                y1 = G * y0 + (1.0f - G) * s1;
                s1 = fl_bs2_clampf(2.0f * y1 - s1, -4.0f, 4.0f);
                y2 = G * y1 + (1.0f - G) * s2;
                s2 = fl_bs2_clampf(2.0f * y2 - s2, -4.0f, 4.0f);
                y3 = G * y2 + (1.0f - G) * s3;
                s3 = fl_bs2_clampf(2.0f * y3 - s3, -4.0f, 4.0f);
                fout = y3;
            }

            if (ftype == 1)
                fout = (fout - s1) * 1.35f;
            else if (ftype == 2)
                fout = xin - fout;

            blk_sq += (fout * fout) * os_inv;
            sat_arr[os] = flm_tanh_adaa1(fout * (0.95f + 0.75f * drv01) * agc,
                                         &vs->adaa_out_x1, &vs->adaa_out_F1);
        }

#if !defined(__PI32V2__)
        sat = (os_n == 2u) ? flm_hiir_2x_down(&vs->hiir, sat_arr[0], sat_arr[1]) : sat_arr[0];
#else
        sat = sat_arr[0];
#endif
        dc = sat - dc_x + 0.9920f * dc_y;
        dc_x = sat;
        dc_y = dc;

        out_buf[i] = fl_bs2_clampf(dc, -1.0f, 1.0f);
        agc += dagc;
    }

    {
        float blk_ms = blk_sq * inv_n;
        float rms_est, tgt;
        if (!(blk_ms >= 0.0f && blk_ms <= 64.0f)) blk_ms = 0.045f;
        vs->rms_sq = fl_bs2_flushf(vs->rms_sq + 0.12f * (blk_ms - vs->rms_sq));
        rms_est = flm_sqrtf(vs->rms_sq + 1e-6f);
        tgt = 0.42f / (rms_est > 0.045f ? rms_est : 0.045f);
        vs->agc_tgt = fl_bs2_clampf(tgt, 0.75f, 2.80f);
        vs->agc_g = fl_bs2_flushf(agc);
    }

    vs->lad[0] = fl_bs2_flushf(s0);
    vs->lad[1] = fl_bs2_flushf(s1);
    vs->lad[2] = fl_bs2_flushf(s2);
    vs->lad[3] = fl_bs2_flushf(s3);
    vs->dc_x   = fl_bs2_flushf(dc_x);
    vs->dc_y   = fl_bs2_flushf(dc_y);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_BS2_KERNEL_H */
