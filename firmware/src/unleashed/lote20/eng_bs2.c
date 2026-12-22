/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Clean-room Mono/Paraphonic Bass & Acid Synthesizer for Felucca Unleashed:
 *   #59 BS-MONO (ENG_BSMONO, ENGI_BSMONO = 59u)
 *   Credits: inspired by and crediting imijes/bass-something-2 (Bass Station 2, MPL-2.0)
 *            and Guizmoh/K-WASUB (GPL-3.0-only / MPL-2.0 compatible clean-room implementation)
 *
 * Zero heap, zero libm calls (uses dsp_float.h), NaN/denormal guarded:
 *   - Dual PolyBLEP/PolyBLAMP DCOs (Tri/Saw/Pulse/PWM morph, detune, interval & hard-sync)
 *   - Dedicated K-WASUB Sub-Oscillator (-1 / -2 oct, Sine / Tri / Pulse / Saw)
 *   - Audio-rate Oscillator-to-Filter FM (DCO2 -> Ladder cutoff)
 *   - Acid 12/24 dB OTA & Diode Ladder Filter with bass compensation & analog overdrive
 *   - Tempo-synced LFO GRID wobble modulator (OFF, 1/1 .. 1/32, triplet & dotted)
 */
#ifndef UNLEASHED_ENG_BSMONO_C
#define UNLEASHED_ENG_BSMONO_C

#include "../dsp_float.h"

#ifndef ENGI_BSMONO
#define ENGI_BSMONO 59u
#endif

#define BSMONO_POLY 8u

enum {
    BS2_SUB_OFF = 0,
    BS2_SUB_M1_SIN,
    BS2_SUB_M1_TRI,
    BS2_SUB_M1_PLS,
    BS2_SUB_M1_SAW,
    BS2_SUB_M2_SIN,
    BS2_SUB_M2_TRI,
    BS2_SUB_M2_PLS,
    BS2_SUB_M2_SAW,
    BS2_SUB_N
};

static const char *const N_BS2_SUB[BS2_SUB_N] = {
    "OFF", "-1 SIN", "-1 TRI", "-1 PLS", "-1 SAW", "-2 SIN", "-2 TRI", "-2 PLS", "-2 SAW"
};

enum {
    BS2_GRID_OFF = 0,
    BS2_GRID_1_1,
    BS2_GRID_1_2,
    BS2_GRID_1_2D,
    BS2_GRID_1_4,
    BS2_GRID_1_4T,
    BS2_GRID_1_4D,
    BS2_GRID_1_8,
    BS2_GRID_1_8T,
    BS2_GRID_1_16,
    BS2_GRID_1_16T,
    BS2_GRID_1_32,
    BS2_GRID_N
};

static const char *const N_BS2_GRID[BS2_GRID_N] = {
    "OFF", "1/1", "1/2", "1/2D", "1/4", "1/4T", "1/4D", "1/8", "1/8T", "1/16", "1/16T", "1/32"
};

/* Cycles per beat (quarter note = 1.0f) for LFO GRID */
static const float BS2_GRID_CPB[BS2_GRID_N] = {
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
    float    ph1;
    float    ph2;
    float    sub_ph;
    float    lad[4];
    float    dc_x, dc_y;
    float    lfo_ph;
    uint32_t rng;
    uint8_t  inited;
    float    rms_sq;
    float    agc_g;
    float    agc_tgt;
    float    sync_blep;
    float    adaa_pre_x1, adaa_pre_F1;
    float    adaa_out_x1, adaa_out_F1;
#if !defined(__PI32V2__)
    dsp_hiir_2x_t hiir;
#endif
} bs2_vst_t;

typedef struct {
    bs2_vst_t v[BSMONO_POLY];
    float     part_lfo_ph;
} bs2_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("BS-MONO", sizeof(bs2_mem_t));
#else
_Static_assert(sizeof(bs2_mem_t) <= 34816u, "BS-MONO state over ENG_MEM_PART");
#endif

static inline float bs2_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float bs2_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float bs2_wrap01(float p)
{
    return p - fm_floorf(p);
}

static inline float bs2_tanhf(float x)
{
    if (x >= 3.0f) return 1.0f;
    if (x <= -3.0f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

static inline float bs2_blep(float p, float dt)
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

static inline float bs2_tri(float p, float dt)
{
    return fm_tri_blamp(p, dt);
}

static inline float bs2_saw(float p, float dt)
{
    return (2.0f * p - 1.0f) - bs2_blep(p, dt);
}

static inline float bs2_pulse(float p, float dt, float pw)
{
    float s = (p < pw) ? 1.0f : -1.0f;
    float p2 = p - pw;
    if (p2 < 0.0f) p2 += 1.0f;
    s += bs2_blep(p, dt);
    s -= bs2_blep(p2, dt);
    return s;
}

static inline float bs2_dco_wave(float p, float dt, float shp01, float pw)
{
    if (shp01 < 0.3333f) {
        float t = shp01 * 3.0f;
        float tri = bs2_tri(p, dt);
        float saw = bs2_saw(p, dt);
        return tri + t * (saw - tri);
    } else if (shp01 < 0.6667f) {
        float t = (shp01 - 0.3333f) * 3.0f;
        float saw = bs2_saw(p, dt);
        float sqr = bs2_pulse(p, dt, 0.50f);
        return saw + t * (sqr - saw);
    } else {
        return bs2_pulse(p, dt, pw);
    }
}

static inline float bs2_sub_wave(float p, float dt, uint32_t sub_mode)
{
    uint32_t w = (sub_mode - 1u) & 3u;
    switch (w) {
    default:
    case 0u: return fm_sin_turns(p);
    case 1u: return bs2_tri(p, dt);
    case 2u: return bs2_pulse(p, dt, 0.50f);
    case 3u: return bs2_saw(p, dt);
    }
}

static float bs2_diode_fb[NPART][NVOICE][3] __attribute__((section(".pool")));

static void bs2_note_on(track_t *t, voice_t *v)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    bs2_mem_t *bm = (bs2_mem_t *)ENG_MEM(p_idx);
    bs2_vst_t *vs;

    if (vi >= BSMONO_POLY)
        return;
    vs = &bm->v[vi];

    /* Preserve filter states on legato retrigger when voice is already sounding */
    if (!v->env && !v->env_out) {
        uint32_t pi_fb = (uint32_t)(t - trk) % NPART;
        uint32_t vi_fb = (uint32_t)(v - t->v) % NVOICE;
        bs2_diode_fb[pi_fb][vi_fb][0] = 0.0f;
        bs2_diode_fb[pi_fb][vi_fb][1] = 0.0f;
        bs2_diode_fb[pi_fb][vi_fb][2] = 0.0f;
        memset(vs, 0, sizeof *vs);
        vs->ph1 = (float)v->ph[0] * (1.0f / 4294967296.0f);
        vs->ph2 = bs2_wrap01(vs->ph1 + 0.27f);
        vs->sub_ph = bs2_wrap01(vs->ph1 * 0.5f);
        vs->lfo_ph = 0.0f;
#if !defined(__PI32V2__)
        dsp_hiir_2x_init(&vs->hiir);
#endif
    } else {
        vs->lfo_ph = 0.0f;
    }
    vs->rng = (v->age * 2654435761u) ^ ((p_idx + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0xB5200059u;
    if (!vs->rng) vs->rng = 0xB5200059u;
    vs->rms_sq  = 0.045f;
    vs->agc_g   = 1.60f;
    vs->agc_tgt = 1.60f;
    vs->inited  = 1u;
}

static void bs2_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    bs2_mem_t *bm = (bs2_mem_t *)ENG_MEM(p_idx);
    bs2_vst_t *vs;
    const int16_t *p = t->p;

    if (vi >= BSMONO_POLY || n == 0u || n > CTL)
        return;
    vs = &bm->v[vi];

    float shp_p = bs2_clampf((float)p[P_E0] + (float)(m->shape - (64 << 8)) * (1.0f / 256.0f), 0.0f, 127.0f);
    float shp01 = shp_p * (1.0f / 127.0f);
    float pw = (shp01 > 0.6667f) ? bs2_clampf(0.50f - (shp01 - 0.6667f) * 1.18f, 0.10f, 0.50f) : 0.50f;

    int32_t det_p    = clamp(p[P_E1], -64, 63);
    uint32_t sub_md  = (uint32_t)clamp(p[P_E2], 0, BS2_SUB_N - 1);
    float flt_fm01   = (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f);
    float res01      = (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f);
    int32_t acid_p   = clamp(p[P_E6], 0, 127);
    uint32_t grid_i  = (uint32_t)clamp(p[P_E7], 0, BS2_GRID_N - 1);

    /* Acid 12/24 dB Diode/OTA selector + continuous analog overdrive */
    int is_12db  = ((acid_p >= 32 && acid_p < 64) || acid_p >= 96);
    int is_diode = (acid_p >= 64);
    float drv01  = (float)acid_p * (1.0f / 127.0f);
    float pre_drv = 1.0f + 2.65f * drv01 * drv01;

    /* DCO 1 & DCO 2 frequencies */
    uint32_t base_inc = m->inc ? m->inc : 1u;
    float dt1 = (float)base_inc * (1.0f / 4294967296.0f);
    if (dt1 > 0.43f) dt1 = 0.43f;

    float semi2 = 0.0f;
    float cents2 = 0.0f;
    int sync_on = 0;
    if (det_p < -31) {
        semi2 = -12.0f;
        cents2 = (float)(det_p + 48) * 1.15f;
    } else if (det_p < 0) {
        cents2 = (float)det_p * 1.8f;
        if (det_p <= -16) sync_on = 1;
    } else if (det_p <= 31) {
        cents2 = (float)det_p * 1.45f; /* classic Reese/BS2 detune up to +45 cents */
    } else {
        semi2 = (det_p >= 48) ? 12.0f : 7.0f;
        cents2 = (float)(det_p - 40) * 1.1f;
    }
    float dt2 = dt1 * fm_exp2f((semi2 + cents2 * 0.01f) * (1.0f / 12.0f));
    if (dt2 > 0.44f) dt2 = 0.44f;

    /* Sub oscillator frequency (-1 oct or -2 oct) */
    float dt_sub = (sub_md >= BS2_SUB_M2_SIN) ? (dt1 * 0.25f) : (dt1 * 0.50f);
    float sub_lvl = (sub_md > BS2_SUB_OFF) ? 0.56f : 0.0f;

    /* Tempo-synced LFO GRID wobble rate */
    float lfo_dt = 0.0f;
    if (grid_i > BS2_GRID_OFF) {
        int32_t bpm_i = song.g[G_BPM];
        float bpm = (bpm_i >= 40 && bpm_i <= 300) ? (float)bpm_i : 120.0f;
        float hz = (bpm * (1.0f / 60.0f)) * BS2_GRID_CPB[grid_i];
        lfo_dt = hz / (float)FS;
        if (lfo_dt > 0.10f) lfo_dt = 0.10f;
    }

    /* Base filter cutoff with key-tracking & host envelope/LFO modulation */
    int32_t cut_q8 = (p[P_E4] << 8) + m->cutoff + ((v->pitch16 - 48 * 16) << 1);
    float cut_base = (float)cut_q8 * (1.0f / 256.0f);

    /* Resonance k (0..4.15 for 24dB, 0..3.45 for 12dB diode/OTA) */
    float k_max = is_12db ? (is_diode ? 2.15f : 1.95f) : (is_diode ? 4.25f : 3.95f);
    float k_fb = res01 * res01 * k_max;
    if (res01 > 0.2f)
        k_fb = (0.35f * res01 + 0.65f * res01 * res01) * k_max;
    float bass_comp = 1.0f + 0.36f * res01;

    float s0 = vs->lad[0], s1 = vs->lad[1], s2 = vs->lad[2], s3 = vs->lad[3];
    float dc_x = vs->dc_x, dc_y = vs->dc_y;
    float inv_n = 1.0f / (float)n;
    float agc = vs->agc_g;
    float dagc = (vs->agc_tgt - agc) * inv_n;
    float blk_sq = 0.0f;
    uint32_t i;
    uint32_t os_n = 1u;
#if !defined(__PI32V2__)
    /* v5.37: Always run steady 2x OS on desktop/ARM64 to eliminate 1x<->2x mid-note switch clicks */
    os_n = 2u;
#endif
    float os_inv = (os_n == 2u) ? 0.5f : 1.0f;
    float dt1_s = dt1 * os_inv, dt2_s = dt2 * os_inv, dt_sub_s = dt_sub * os_inv, lfo_dt_s = lfo_dt * os_inv;
    float fs_eff = (os_n == 2u) ? (2.0f * (float)FS) : (float)FS;
    float G_blk = 0.0f;

    for (i = 0; i < n; i++) {
        float sat_arr[2] = {0.0f, 0.0f};
        uint32_t os;
        for (os = 0u; os < os_n; os++) {
            float osc1, osc2, sub_s = 0.0f;

            if (sync_on) {
                float p1_next = vs->ph1 + dt1_s;
                osc1 = bs2_dco_wave(vs->ph1, dt1_s, shp01, pw);
                osc2 = bs2_dco_wave(vs->ph2, dt2_s, shp01, pw) + vs->sync_blep;
                vs->sync_blep = 0.0f;
                if (p1_next >= 1.0f) {
                    float frac = (p1_next - 1.0f) / (dt1_s > 1e-6f ? dt1_s : 1e-6f);
                    if (frac < 0.0f) frac = 0.0f;
                    if (frac > 1.0f) frac = 1.0f;
                    float p2_at = bs2_wrap01(vs->ph2 + (1.0f - frac) * dt2_s);
                    float step = bs2_dco_wave(0.0f, 0.0f, shp01, pw) - bs2_dco_wave(p2_at, 0.0f, shp01, pw);
                    osc2 += (step * 0.5f) * fm_blep_before(-(1.0f - frac));
                    vs->sync_blep = (step * 0.5f) * fm_blep_after(frac);
                    vs->ph1 = bs2_wrap01(p1_next);
                    vs->ph2 = bs2_wrap01(frac * dt2_s);
                } else {
                    vs->ph1 = p1_next;
                    vs->ph2 = bs2_wrap01(vs->ph2 + dt2_s);
                }
            } else {
                vs->sync_blep = 0.0f;
                osc1 = bs2_dco_wave(vs->ph1, dt1_s, shp01, pw);
                osc2 = bs2_dco_wave(vs->ph2, dt2_s, shp01, pw);
                vs->ph1 = bs2_wrap01(vs->ph1 + dt1_s);
                vs->ph2 = bs2_wrap01(vs->ph2 + dt2_s);
            }

            if (sub_md > BS2_SUB_OFF) {
                sub_s = bs2_sub_wave(vs->sub_ph, dt_sub_s, sub_md);
                vs->sub_ph = bs2_wrap01(vs->sub_ph + dt_sub_s);
            }

            /* Mix Dual DCO + Sub + analog overdrive pre-stage */
            float mix = (0.52f * osc1 + 0.48f * osc2 + sub_lvl * sub_s) * 0.72f;
            float xin = fm_tanh_adaa1(mix * pre_drv, &vs->adaa_pre_x1, &vs->adaa_pre_F1) * bass_comp;

            /* LFO GRID tempo-synced wobble + Osc-to-Filter FM */
            float wob_cut = 0.0f;
            if (lfo_dt_s > 0.0f) {
                float lfo = fm_sin_turns(vs->lfo_ph);
                vs->lfo_ph = bs2_wrap01(vs->lfo_ph + lfo_dt_s);
                wob_cut = lfo * 38.0f;
            }
            float fm_cut = (osc2 + 0.35f * sub_s) * (flt_fm01 * 70.0f);
            float cut_c = bs2_clampf(cut_base + wob_cut + fm_cut, 0.0f, 127.0f);

            float G;
            if (flt_fm01 > 0.001f || (os == 0u && (i & 7u) == 0u) || G_blk <= 0.0f) {
                float fc_hz = 28.0f * fm_exp2f(cut_c * (9.20f / 127.0f));
                if (fc_hz > (float)FS * 0.40f) fc_hz = (float)FS * 0.40f;
                float g = fm_tanf(FM_PI * fc_hz / fs_eff);
                G_blk = g / (1.0f + g);
            }
            G = G_blk;

            float fout;
            if (is_12db) {
                /* 2-pole (12 dB/oct) Zero-Delay Ladder (OTA symmetric or Diode asymmetric) */
                float G2 = G * G;
                float sig = (1.0f - G) * (s1 + G * s0);
                float y2 = (G2 * xin + sig) / (1.0f + k_fb * G2);
                float fb = xin - k_fb * y2;
                float u = is_diode ? (bs2_tanhf(fb * 1.15f + 0.14f) - 0.139f) : bs2_tanhf(fb);

                float y0 = G * u + (1.0f - G) * s0;
                s0 = bs2_clampf(2.0f * y0 - s0, -4.0f, 4.0f);
                float u1 = is_diode ? bs2_tanhf(y0 * 1.05f - 0.06f) + 0.059f : y0;
                float y1 = G * u1 + (1.0f - G) * s1;
                s1 = bs2_clampf(2.0f * y1 - s1, -4.0f, 4.0f);
                fout = y1;
            } else if (is_diode) {
                /* v5.28: Exact 1D ZDF NR2 TB-303 diode ladder with persistent per-voice feedback state */
                float *dfb = bs2_diode_fb[(uint32_t)(t - trk) % NPART][(uint32_t)(v - t->v) % NVOICE];
                fout = ul_nr2_diode_tick(&s0, &s1, &s2, &s3, &dfb[0], &dfb[1], &dfb[2],
                                         xin, G * (1.0f / (1.0f - G + 1e-4f)), res01,
                                         1.0f + drv01 * 1.4f, 0.14f);
            } else {
                /* 4-pole (24 dB/oct) Zero-Delay Ladder (OTA) */
                float G2 = G * G;
                float G4 = G2 * G2;
                float sig = (1.0f - G) * (s3 + G * (s2 + G * (s1 + G * s0)));
                float y4 = (G4 * xin + sig) / (1.0f + k_fb * G4);
                float fb = xin - k_fb * y4;
                float u = is_diode ? (bs2_tanhf(fb * 1.20f + 0.16f) - 0.158f) : bs2_tanhf(fb);

                float y0 = G * u + (1.0f - G) * s0;
                s0 = bs2_clampf(2.0f * y0 - s0, -4.0f, 4.0f);
                float u1 = is_diode ? (bs2_tanhf(y0 * 1.06f - 0.08f) + 0.079f) : y0;
                float y1 = G * u1 + (1.0f - G) * s1;
                s1 = bs2_clampf(2.0f * y1 - s1, -4.0f, 4.0f);
                float y2 = G * y1 + (1.0f - G) * s2;
                s2 = bs2_clampf(2.0f * y2 - s2, -4.0f, 4.0f);
                float y3 = G * y2 + (1.0f - G) * s3;
                s3 = bs2_clampf(2.0f * y3 - s3, -4.0f, 4.0f);
                fout = y3;
            }

            /* Optional P_FTYPE HP/BP blend support if user flips filter type */
            if (p[P_FTYPE] == 1)
                fout = (fout - s1) * 1.35f;
            else if (p[P_FTYPE] == 2)
                fout = xin - fout;

            /* Post analog overdrive + causal RMS leveler + clean DC blocker */
            blk_sq += (fout * fout) * os_inv;
            sat_arr[os] = fm_tanh_adaa1(fout * (0.95f + 0.75f * drv01) * agc, &vs->adaa_out_x1, &vs->adaa_out_F1);
        }

        float sat;
#if !defined(__PI32V2__)
        if (os_n == 2u) {
            sat = dsp_hiir_2x_down(&vs->hiir, sat_arr[0], sat_arr[1]);
        } else {
            sat = sat_arr[0];
        }
#else
        sat = sat_arr[0];
#endif
        float dc = sat - dc_x + 0.9920f * dc_y;
        dc_x = sat;
        dc_y = dc;

        float out_f = bs2_clampf(dc, -1.0f, 1.0f);
        int32_t samp = (int32_t)(out_f * 30000.0f);
        out[i] += voice_amp(samp, m, i);
        agc += dagc;
    }

    {
        float blk_ms = blk_sq * inv_n;
        if (!(blk_ms >= 0.0f && blk_ms <= 64.0f)) blk_ms = 0.045f;
        vs->rms_sq = bs2_flushf(vs->rms_sq + 0.12f * (blk_ms - vs->rms_sq));
        float rms_est = fm_sqrtf(vs->rms_sq + 1e-6f);
        /* v5.25: Tamed AGC range [0.75, 2.80] eliminates resonant whistle saturation & REESE over-boost */
        float tgt = 0.42f / (rms_est > 0.045f ? rms_est : 0.045f);
        vs->agc_tgt = bs2_clampf(tgt, 0.75f, 2.80f);
        vs->agc_g = bs2_flushf(agc);
    }

    vs->lad[0] = bs2_flushf(s0);
    vs->lad[1] = bs2_flushf(s1);
    vs->lad[2] = bs2_flushf(s2);
    vs->lad[3] = bs2_flushf(s3);
    vs->dc_x   = bs2_flushf(dc_x);
    vs->dc_y   = bs2_flushf(dc_y);
}

/* ---------------------------------------------------------------------------
 * 24 Modern Bass & Acid Presets (Reese, Neuro, Wobble, 808 Sub, Acid 303, BS2 Classic)
 * {WAVE, DET/O2, SUB, FLT FM, CUT, RES, ACID/OD, LFO GRD}, {A,D,S,R}, fenv, mono, FX, PAT
 * --------------------------------------------------------------------------- */
static const preset_t BSMONO_PRESETS[] = {
    /* Reese */
    { "REESE 98", { 56,  18, BS2_SUB_M1_SIN,  8, 56, 36,  42, BS2_GRID_OFF  }, { 0,  78, 108, 28 }, 38, 1, FX( 4, 24, 12, 16), PAT(2) },
    { "DARK REESE", { 46,  24, BS2_SUB_M2_SIN, 12, 46, 44,  58, BS2_GRID_OFF  }, { 0,  82, 112, 30 }, 42, 1, FX( 8, 28, 14, 22), PAT(2) },
    { "NEURO REESE", { 68,  28, BS2_SUB_M1_TRI, 42, 62, 68,  84, BS2_GRID_1_8  }, { 0,  84, 114, 26 }, 44, 1, FX(10, 18, 12, 14), PAT(2) },
    { "SUB REESE", { 38,  14, BS2_SUB_M1_SAW,  6, 52, 32,  36, BS2_GRID_OFF  }, { 0,  76, 106, 26 }, 40, 1, FX( 2, 16,  0, 10), PAT(2) },

    /* Neuro */
    { "NEURO BASS", { 78,  20, BS2_SUB_M1_PLS, 76, 66, 74,  98, BS2_GRID_OFF  }, { 0,  76, 104, 24 }, 46, 1, FX(12, 14, 10, 14), PAT(1) },
    { "FM GROWL",  { 92,  36, BS2_SUB_M1_TRI, 94, 58, 82, 108, BS2_GRID_1_4  }, { 0,  80, 110, 26 }, 48, 1, FX(14, 10, 14, 16), PAT(2) },
    { "TECH BASS", { 64, -22, BS2_SUB_M1_SIN, 58, 60, 62,  86, BS2_GRID_OFF  }, { 0,  70,  92, 22 }, 50, 1, FX( 8,  0, 12, 12), PAT(1) },
    { "CYBER FM", {102,  44, BS2_SUB_M2_PLS, 88, 70, 72, 112, BS2_GRID_1_16 }, { 0,  78, 100, 24 }, 42, 1, FX(12, 12, 18, 18), PAT(1) },

    /* Wobble (tempo-synced LFO GRID) */
    { "WOBBLE 1/8",  { 84,  16, BS2_SUB_M1_SIN, 18, 56, 76,  74, BS2_GRID_1_8  }, { 0,  84, 116, 26 }, 30, 1, FX( 8, 14,  8, 14), PAT(2) },
    { "WOBBLE 1/4 TRIPLET", { 96,  22, BS2_SUB_M1_TRI, 24, 54, 82,  88, BS2_GRID_1_4T }, { 0,  86, 118, 28 }, 28, 1, FX(10, 12, 12, 14), PAT(2) },
    { "KWA SUB 8", { 34,   8, BS2_SUB_M2_SIN, 14, 50, 56,  62, BS2_GRID_1_8T }, { 0,  82, 112, 26 }, 34, 1, FX( 6,  8, 10, 12), PAT(2) },
    { "DUBSTEP",  { 88, -36, BS2_SUB_M1_PLS, 64, 52, 86, 104, BS2_GRID_1_16 }, { 0,  80, 114, 24 }, 36, 1, FX(14, 16, 14, 18), PAT(1) },

    /* 808 Sub & K-WASUB */
    { "808 SUB",  {  4,   0, BS2_SUB_M1_SIN,  0, 48, 18,  28, BS2_GRID_OFF  }, { 0,  74,  96, 32 }, 32, 1, FX( 2,  0,  0,  6), PAT(2) },
    { "808 DISTORTED", { 16,   4, BS2_SUB_M1_TRI,  8, 54, 28,  92, BS2_GRID_OFF  }, { 0,  76,  98, 30 }, 36, 1, FX(12,  0,  0,  8), PAT(2) },
    { "KWA DEEP SUB", { 12,   6, BS2_SUB_M2_SIN,  4, 46, 24,  44, BS2_GRID_OFF  }, { 0,  78, 104, 34 }, 38, 1, FX( 4,  8,  0, 10), PAT(2) },
    { "SUB SINK", { 24, -44, BS2_SUB_M2_TRI, 10, 50, 34,  52, BS2_GRID_OFF  }, { 0,  74,  94, 28 }, 42, 1, FX( 6,  0,  0,  8), PAT(2) },

    /* Acid 303 */
    { "ACID 303", { 42,   0, BS2_SUB_OFF,     6, 48,104,  84, BS2_GRID_OFF  }, { 0,  68,  72, 18 }, 58, 1, FX( 8,  0, 16, 10), PAT(1) },
    { "DIODE SQUARE", { 84,   2, BS2_SUB_OFF,    12, 44,110, 116, BS2_GRID_OFF  }, { 0,  66,  68, 16 }, 60, 1, FX(12,  0, 18, 12), PAT(1) },
    { "ACID 12",  { 52,   4, BS2_SUB_M1_SAW, 14, 52, 96, 108, BS2_GRID_OFF  }, { 0,  70,  76, 20 }, 54, 1, FX(10,  0, 14, 10), PAT(1) },
    { "RAVE 303", { 62, -18, BS2_SUB_M1_PLS, 26, 56,114, 120, BS2_GRID_1_16 }, { 0,  72,  82, 20 }, 56, 1, FX(16,  0, 22, 14), PAT(1) },

    /* BS2 Classic */
    { "BS2 SYNC", { 54, -24, BS2_SUB_M1_SIN, 16, 84, 46,  48, BS2_GRID_OFF  }, { 0,  78, 108, 30 }, 36, 1, FX( 4, 16, 20, 22), PAT(4) },
    { "BS2 FUNK", { 94,  10, BS2_SUB_M1_PLS, 10, 52, 58,  38, BS2_GRID_OFF  }, { 0,  74,  96, 20 }, 52, 1, FX( 8, 16,  8, 14), PAT(3) },
    { "BS2 LEAD", { 58,  12, BS2_SUB_M1_SAW, 22, 88, 42,  54, BS2_GRID_OFF  }, { 0,  76, 110, 32 }, 32, 1, FX( 6, 20, 24, 26), PAT(4) },
    { "BS2 SUB",  { 40, -48, BS2_SUB_M1_SIN,  8, 60, 40,  46, BS2_GRID_OFF  }, { 0,  74,  96, 26 }, 44, 1, FX( 4,  8,  0, 12), PAT(2) },

    /* Folded ACID + Optional Polyphonic Modes */
    { "ACID LINE",{ 44,   0, BS2_SUB_OFF,     8, 42,104,  72, BS2_GRID_OFF  }, { 0,  68,  84, 16 }, 58, 1, FX( 8,  0, 20, 10), PAT(1) },
    { "ACID SQUARE", { 96,   0, BS2_SUB_OFF,     6, 36, 94,  68, BS2_GRID_OFF  }, { 0,  64,  76, 14 }, 54, 1, FX( 8,  0, 20, 10), PAT(1) },
    { "ACID RAGE",{ 52,   0, BS2_SUB_M1_SAW, 18, 56,116, 116, BS2_GRID_OFF  }, { 0,  68,  88, 18 }, 60, 1, FX(14,  0, 12,  4), PAT(1) },
    { "ACID DUB", { 38,   0, BS2_SUB_M1_SIN, 10, 32, 74,  52, BS2_GRID_OFF  }, { 0,  82,  92, 24 }, 46, 1, FX( 4,  0, 48, 28), PAT(1) },
    { "BASS STATION POLY", { 56,   7, BS2_SUB_M1_SAW, 14, 78, 36,  32, BS2_GRID_OFF  }, { 6,  82, 110, 44 }, 32, 0, FX( 4, 28, 22, 40), PAT(6) },
    { "ACID POLY",{ 84,  12, BS2_SUB_OFF,    18, 58, 92,  78, BS2_GRID_OFF  }, { 0,  74,  88, 28 }, 48, 0, FX( 8, 22, 26, 32), PAT(3) },
    /* v5.24 Modern BASS Repertoire & Clean-Room Prophet 12 Character Presets */
    { "REESE NEURO",    { 64,  28, BS2_SUB_M1_SAW, 34, 62, 68,  92, BS2_GRID_1_16 }, { 0,  80, 118, 26 }, 42, 1, FX(14, 24, 18, 22), PAT(2) },
    { "FM GROWL BS",    { 78, -12, BS2_SUB_M1_PLS, 84, 58, 86, 108, BS2_GRID_1_8  }, { 0,  74, 102, 20 }, 56, 1, FX(18, 14, 16, 18), PAT(1) },
    { "SUB ACID 303",   { 46,   0, BS2_SUB_M1_SIN, 12, 40,108,  88, BS2_GRID_OFF  }, { 0,  66,  72, 16 }, 62, 1, FX(10,  0, 22, 12), PAT(1) },
    { "PLUCK SUB BS",   { 52,   5, BS2_SUB_M1_SIN, 16, 48, 52,  64, BS2_GRID_OFF  }, { 0,  58,  28, 22 }, 52, 1, FX( 6, 10, 14, 18), PAT(3) },
    { "P12 BRASS POLY", { 60,   9, BS2_SUB_M1_SAW, 24, 74, 48,  46, BS2_GRID_OFF  }, { 8,  84, 114, 48 }, 38, 0, FX( 8, 28, 24, 46), PAT(6) },
    { "P12 HACK LEAD",  { 88,  14, BS2_SUB_OFF,    46, 86, 62,  84, BS2_GRID_OFF  }, { 0,  76, 108, 28 }, 46, 1, FX(16, 18, 28, 36), PAT(4) },
    { "P12 TFB PAD",    { 54,  18, BS2_SUB_M1_PLS, 20, 68, 54,  42, BS2_GRID_OFF  }, {28,  94, 120, 74 }, 24, 0, FX( 4, 34, 36, 68), PAT(5) },
    { "P12 GIRTH BASS", { 48,  -8, BS2_SUB_M1_SAW, 28, 50, 64,  96, BS2_GRID_OFF  }, { 0,  72, 104, 22 }, 54, 1, FX(14, 12, 14, 20), PAT(2) },
    /* v5.31 Rock Bass Pack (+4) */
    { "ROCK P-BASS PICK", { 68,   0, BS2_SUB_M1_PLS, 18, 46, 52,  68, BS2_GRID_OFF  }, { 0,  64,  78, 18 }, 54, 1, FX( 8,  6,  8, 16), PAT(2) },
    { "ROCK FUZZ BASS",   { 74,  -6, BS2_SUB_M1_SAW, 36, 54, 96, 116, BS2_GRID_OFF  }, { 0,  72,  96, 22 }, 58, 1, FX(16, 10, 12, 20), PAT(1) },
    { "ROCK SUB FINGER",  { 44, -12, BS2_SUB_M1_SIN, 10, 38, 36,  42, BS2_GRID_OFF  }, { 0,  76, 104, 24 }, 46, 1, FX( 4,  8,  6, 14), PAT(2) },
    { "PROG RICK BASS",   { 82,   4, BS2_SUB_M1_SAW, 26, 56, 78,  92, BS2_GRID_OFF  }, { 0,  68,  86, 20 }, 56, 1, FX(12, 18, 14, 24), PAT(1) },
    /* v5.33 Hip-Hop / Trap / Drill / Phonk / West Coast 808 Pack (+6) */
    { "DRILL 808 SLIDE",  {  6,   0, BS2_SUB_M1_SIN,  6, 44, 22,  68, BS2_GRID_OFF  }, { 0,  86, 108, 38 }, 36, 1, FX( 8,  0,  0,  8), PAT(2) },
    { "TRAP ZAY 808",     { 10,   0, BS2_SUB_M1_SIN,  4, 48, 20,  54, BS2_GRID_OFF  }, { 0,  82,  98, 34 }, 34, 1, FX( 6,  0,  0,  6), PAT(2) },
    { "SPINZ 808 PUNCH",  {  8,   2, BS2_SUB_M1_TRI,  8, 52, 26,  62, BS2_GRID_OFF  }, { 0,  80,  94, 30 }, 40, 1, FX( 8,  0,  0,  6), PAT(2) },
    { "METRO REESE 808",  { 28,  18, BS2_SUB_M1_SAW, 14, 46, 36,  74, BS2_GRID_OFF  }, { 0,  86, 112, 36 }, 38, 1, FX(10, 10,  4, 12), PAT(2) },
    { "PHONK DIST 808",   { 20,   4, BS2_SUB_M1_TRI, 18, 56, 44, 112, BS2_GRID_OFF  }, { 0,  82, 104, 32 }, 44, 1, FX(16,  0,  0, 10), PAT(2) },
    { "WEST COAST G-WHINE",{ 2,   0, BS2_SUB_OFF,     0,104, 18,  16, BS2_GRID_OFF  }, { 4,  90, 120, 38 }, 12, 1, FX( 2, 14, 24, 28), PAT(4) },
    /* v5.34 City Pop & Nu Metal Basses (+2 -> 50) */
    { "TOKYO FUNK SLAP",   {18,   6, BS2_SUB_M1_TRI,  8, 76, 46,  42, BS2_GRID_OFF  }, { 0,  58,  28, 22 }, 52, 1, FX( 4, 14,  6, 14), PAT(2) },
    { "FIELDY CLANK 5STR", {22,   4, BS2_SUB_M1_SIN, 16, 98, 56, 108, BS2_GRID_OFF  }, { 0,  52,  24, 18 }, 56, 1, FX(14,  0,  0, 10), PAT(2) },
};

/* v5.33: auto-arm V_LEGATO + glide time for Drill/Trap/West-Coast slide presets (indices 38..43) */
static void bs2_apply_preset(uint32_t ti, uint32_t pi)
{
    static const uint8_t GLIDE_TBL[6] = { 54u, 36u, 22u, 46u, 32u, 52u };
    if (ti >= NTRK) return;
    if (pi >= 38u && pi < 44u) {
        trk[ti].p[P_VOICE] = V_LEGATO;
        trk[ti].p[P_GLIDE] = GLIDE_TBL[pi - 38u];
        trk[ti].p[P_GLMODE] = 1; /* TIME mode for consistent octave slides */
    }
}

static const engine_t ENG_BSMONO = {
    .name       = "BS-MONO",
    .page_title = { "BS2 OSC", "ACID VCF" },
    .edit = {
        { "WAVE",   F_PCT,    0, 127,            52, 0,        0 },
        { "DET/O2", F_BIPCT,-64,  63,            14, 0,        0 },
        { "SUB",    F_ENUM,   0, BS2_SUB_N - 1,   1, N_BS2_SUB, 0 },
        { "FLT FM", F_PCT,    0, 127,            16, 0,        0 },
        { "CUT",    F_CUTOFF, 0, 127,            68, 0,        0 },
        { "RES",    F_PCT,    0, 127,            48, 0,        0 },
        { "ACID/OD",F_PCT,    0, 127,            24, 0,        0 },
        { "LFO GRD",F_ENUM,   0, BS2_GRID_N - 1,  0, N_BS2_GRID,0 },
    },
    .presets  = BSMONO_PRESETS,
    .npresets = NELEM(BSMONO_PRESETS),
    .knob     = { P_E4, P_E5, P_E6, P_E3 },
    .poly     = BSMONO_POLY,
    .mem      = (uint16_t)sizeof(bs2_mem_t),
    .keep     = 1u,
    .note_on  = bs2_note_on,
    .render   = bs2_render,
};

#endif /* UNLEASHED_ENG_BSMONO_C */
