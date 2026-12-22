/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Engine #56 VA PRO (ENG_VAPRO, ENGI_VAPRO = 56u):
 *   16-voice nonlinear Virtual Analog Synthesizer powered by Wave Digital Filter (WDF)
 *   and Runge-Kutta / trapezoidal ZDF differential-equation circuit models:
 *     - 3 PolyBLEP / PolyBLAMP analog VCOs per voice (VCO1/VCO2/VCO3: TRI -> SAW -> PULSE + PWM,
 *       Hard-Sync, independent VCO2 shape or LINK, VCO3 -24..+24 st / SUB-1 / SUB-2 Lock, X-Mod FM & Ring)
 *     - Sub-oscillator (-1 oct TRI->SQR) + simultaneous 3-pole Pink/White analog noise + thermal drift
 *     - 8 Nonlinear WDF/ZDF, Odin 2 & TPT Filter Topologies:
 *         0 WDF-LAD  : 4-stage RK2 nonlinear transistor ladder (self-osc > ~85% res)
 *         1 DIODE    : WDF/ZDF 4-stage diode ladder (asymmetric clipping + bass comp)
 *         2 K35-SK   : WDF Sallen-Key Korg MS-20 K35 filter with diode clipper
 *         3 OB-OTA   : 2-pole / 4-pole OTA SVF (OB-Xd pole morph + OTA saturation)
 *         4 WDF-LP12 : Fettweis WDF 2-pole LC/RC ladder + transformer hysteresis
 *         5 COMB     : Odin 2 damped interpolated resonator comb filter
 *         6 FORMNT   : Odin 2 3-band parallel vocal formant filter (A -> E -> I -> O -> U)
 *         7 ST-MRPH  : Clean-room 2p/4p TPT SVF (continuous LP -> BP -> HP -> NOTCH morph)
 *     - Per-track extended state ul_vapro_cfg[NTRK] + GR_VAPRO_PRO UI (PG 1..4) + ED_CRV op 106 SysEx
 *     - 36 calibrated open-source presets (0..23 bit-exact + 24..35 Tri-VCO)
 *
 * Zero heap allocations, zero malloc, safe fp32 NaN/denormal flushing.
 */
#ifndef UNLEASHED_VAPRO_DSP_DONE
#define UNLEASHED_VAPRO_DSP_DONE

#include "ul_vapro_wdf.h"
#include "../ul_vapro_wdf.h"

#ifndef ENGI_VAPRO
#define ENGI_VAPRO 56u
#endif

static const char *const N_VAPRO_MODEL[VP_FLT_N] = {
    "WDF-LAD", "DIODE", "K35-SK", "OB-OTA", "WDF-12", "COMB", "FORMNT", "ST-MRPH"
};

static const char *const N_VAPRO_FULL[VP_FLT_N] = {
    "WDF-LAD", "DIODE", "K35-SK", "OB-OTA", "WDF-LP12", "COMB", "FORMNT", "ST-MRPH"
};

_Static_assert(VP_FLT_STATE_MRPH == 7 && VP_FLT_N == 8, "VP_FLT_STATE_MRPH must be #7 (VP_FLT_N=8)");

typedef struct {
    uint8_t flt_model;  /* 0..7: WDF-LAD, DIODE, K35-SK, OB-OTA, WDF-LP12, COMB, FORMNT, ST-MRPH */
    uint8_t wdf_drive;  /* 0..127: extra nonlinear WDF stage saturation */
    uint8_t wdf_bias;   /* 0..127: 64 = symmetric, <64 / >64 = asymmetric bias */
    uint8_t drift;      /* 0..127: analog VCO pitch + filter thermal drift */
    uint8_t bass_comp;  /* 0..127: resonance bass compensation */
    uint8_t slope;      /* 0..127: OB-OTA multi-pole morph / WDF slope */
    uint8_t sub_pg;     /* 0..3: GR_VAPRO_PRO sub-page */
    uint8_t inited;     /* 1 = defaults initialized */
    uint8_t vco2_shape; /* 0..127 independent TRI->SAW->PLS, 128 = LINK to P_E0 SHAPE */
    uint8_t vco3_shape; /* 0..127 TRI->SAW->PLS (default 64 = SAW) */
    int8_t  vco3_semi;  /* -24..+24 semitones (default -12) */
    uint8_t vco3_detune;/* 0..127: bias 64 = 0 ct */
    uint8_t vco3_level; /* 0..127: default 0 for 0..23 compat */
    uint8_t noise_level;/* 0..127: independent Pink/White noise level */
    uint8_t xmod;       /* 0..127: bias 64 (<64 = VCO3->VCO1 linear FM, >64 = VCO1*VCO3 Ring Mod) */
    uint8_t vco3_mode;  /* 0=FREE -24..+24st, 1=SUB-1 LOCK, 2=SUB-2 LOCK */
} ul_vapro_cfg_t;

typedef struct {
    uint32_t ph1, ph2, ph3, sub_ph;
    uint32_t rng;
    float    pink_b0, pink_b1, pink_b2;
    float    drift_pit1, drift_pit2, drift_pit3, drift_cut;
    float    sync_next_blep;
    float    rms_sq;
    float    agc_g;
    float    agc_tgt;
    float    dc_x, dc_y;
    fm_adaa2_t adaa_out;
    dsp_hiir_2x_t hiir_up;
    dsp_hiir_2x_t hiir_dn;
    ul_vapro_wdf_state_t wdf;
} vp_vstate_t;

#ifdef ENG_MEM_PART
_Static_assert(sizeof(vp_vstate_t) <= ENG_MEM_PART, "vp_vstate_t fits ENG_MEM_PART");
#endif

typedef struct {
    int16_t  last_pe7;
    uint8_t  synced;
} vp_trk_rt_t;

static ul_vapro_cfg_t ul_vapro_cfg[NTRK] __attribute__((section(".pool")));
#define vp_cfg ul_vapro_cfg
static vp_vstate_t vp_v[NTRK][NVOICE] __attribute__((section(".pool")));
static vp_trk_rt_t vp_rt[NTRK] __attribute__((section(".pool")));
static uint8_t ul_vapro_dirty;

static void ul_vapro_ensure_defaults(void)
{
    uint32_t ti;
    for (ti = 0; ti < NTRK; ti++) {
        ul_vapro_cfg_t *c = &ul_vapro_cfg[ti];
        if (!c->inited) {
            c->flt_model   = (uint8_t)clamp(trk[ti].p[P_E7], 0, VP_FLT_N - 1);
            c->wdf_drive   = 28u;
            c->wdf_bias    = 64u;
            c->drift       = 24u;
            c->bass_comp   = 48u;
            c->slope       = 96u; /* 18-24dB OB-OTA default */
            c->sub_pg      = 0u;
            c->inited      = 1u;
            c->vco2_shape  = 128u; /* LINK to P_E0 SHAPE */
            c->vco3_shape  = 64u;  /* SAW */
            c->vco3_semi   = -12;
            c->vco3_detune = 64u;  /* 0 ct */
            c->vco3_level  = 0u;
            c->noise_level = 0u;
            c->xmod        = 64u;  /* OFF */
            c->vco3_mode   = 0u;   /* FREE */
            vp_rt[ti].last_pe7 = (int16_t)c->flt_model;
            vp_rt[ti].synced = 1u;
        }
    }
}

/* Keep P_E7 and ul_vapro_cfg[ti].flt_model synchronized across preset loads and UI/SysEx */
static uint8_t vapro_sync_model(track_t *t, uint32_t ti)
{
    ul_vapro_ensure_defaults();
    ul_vapro_cfg_t *c = &ul_vapro_cfg[ti];
    int16_t pe7 = (int16_t)clamp(t->p[P_E7], 0, VP_FLT_N - 1);
    if (!vp_rt[ti].synced || pe7 != vp_rt[ti].last_pe7) {
        c->flt_model = (uint8_t)pe7;
        vp_rt[ti].last_pe7 = pe7;
        vp_rt[ti].synced = 1u;
    }
    return (uint8_t)(c->flt_model % VP_FLT_N);
}

static inline uint32_t vp_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x6D2B79F5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float vp_polyblep(float p, float dt)
{
    if (dt <= 1e-6f)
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

/* Band-limited triangle via C1 PolyBLAMP at p = 0 and p = 0.5 */
static inline float vp_tri_blamp(float p, float dt)
{
    return fm_tri_blamp(p, dt);
}

static inline float vp_saw_blep(float p, float dt)
{
    return (2.0f * p - 1.0f) - vp_polyblep(p, dt);
}

static inline float vp_pulse_blep(float p, float dt, float pw)
{
    float s = (p < pw) ? 1.0f : -1.0f;
    float p2 = p - pw;
    if (p2 < 0.0f) p2 += 1.0f;
    s += vp_polyblep(p, dt);
    s -= vp_polyblep(p2, dt);
    return s;
}

/* Continuous analog VCO morph: 0..0.5 TRI->SAW, 0.5..1.0 SAW->PULSE with PWM */
static inline float vp_eval_vco(float p, float dt, float shp01, float pw)
{
    if (shp01 <= 0.5f) {
        float t = shp01 * 2.0f;
        float tri = vp_tri_blamp(p, dt);
        if (t <= 0.002f) return tri;
        float saw = vp_saw_blep(p, dt);
        return tri + t * (saw - tri);
    } else {
        float u = (shp01 - 0.5f) * 2.0f;
        float mix_p = vp_clampf(u * 2.5f, 0.0f, 1.0f);
        float pulse = vp_pulse_blep(p, dt, pw);
        if (mix_p >= 0.998f) return pulse;
        float saw = vp_saw_blep(p, dt);
        return saw + mix_p * (pulse - saw);
    }
}

static void vapro_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    vp_vstate_t *vs = &vp_v[ti][vi];

    (void)vapro_sync_model(t, ti);
    memset(vs, 0, sizeof *vs);
    vs->ph1 = v->ph[0];
    vs->ph2 = v->ph[0] + 0x40000000u; /* 90 deg analog offset prevents comb dip at unison */
    vs->ph3 = v->ph[0] + 0x80000000u; /* 180 deg offset for Tri-VCO phase spread */
    vs->sub_ph = v->ph[0] >> 1;
    vs->rng = (v->age * 2654435761u) ^ ((ti + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0xA5123457u;
    if (!vs->rng) vs->rng = 0x12345679u;
    vs->rms_sq  = 0.045f;
    vs->agc_g   = 1.65f;
    vs->agc_tgt = 1.65f;
    fm_adaa2_init(&vs->adaa_out);
    dsp_hiir_2x_init(&vs->hiir_up);
    dsp_hiir_2x_init(&vs->hiir_dn);
    ul_vapro_wdf_reset(&vs->wdf);
}

static void vapro_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    vp_vstate_t *vs = &vp_v[ti][vi];
    const int16_t *p = t->p;
    uint8_t model = vapro_sync_model(t, ti);
    const ul_vapro_cfg_t *cfg = &ul_vapro_cfg[ti];

    if (n == 0u || n > CTL)
        return;

    /* Core parameters (P_E0..P_E7) + Modulation */
    float shp_p = vp_clampf((float)p[P_E0] + (float)(m->shape - (64 << 8)) * (1.0f / 256.0f), 0.0f, 127.0f);
    float shp01 = shp_p * (1.0f / 127.0f);
    float pw = (shp01 > 0.5f) ? vp_clampf(0.50f - (shp01 - 0.5f) * 0.84f, 0.08f, 0.50f) : 0.50f;

    uint8_t v2_raw = cfg->vco2_shape;
    float shp2_01 = (v2_raw <= 127u)
        ? vp_clampf(((float)v2_raw + (float)(m->shape - (64 << 8)) * (1.0f / 256.0f)) * (1.0f / 127.0f), 0.0f, 1.0f)
        : shp01;
    float pw2 = (v2_raw <= 127u)
        ? ((shp2_01 > 0.5f) ? vp_clampf(0.50f - (shp2_01 - 0.5f) * 0.84f, 0.08f, 0.50f) : 0.50f)
        : pw;

    int32_t osc2_semi = clamp(p[P_E1], -24, 24);
    int32_t det_sy    = clamp(p[P_E2], -64, 63);
    int32_t sub_nz    = clamp(p[P_E3], -64, 63);
    int32_t res_i     = clamp(p[P_E5], 0, 127);
    int32_t drv_i     = clamp(p[P_E6], 0, 127);

    uint8_t v3_lvl_u  = (uint8_t)clamp((int32_t)cfg->vco3_level, 0, 127);
    uint8_t xmod_u    = (uint8_t)clamp((int32_t)cfg->xmod, 0, 127);
    int32_t xmod_bi   = (int32_t)xmod_u - 64;
    int vco3_active   = (v3_lvl_u > 0u) || (xmod_bi != 0);

    /* Per-voice thermal pitch & filter drift (0 when cfg->drift == 0) */
    int32_t d_fine1 = 0, d_fine2 = 0, d_fine3 = 0, d_cut = 0;
    if (cfg->drift > 0u) {
        float da = (float)cfg->drift * (1.0f / 127.0f);
        float r1 = ((int32_t)(vp_rng(&vs->rng) >> 16) - 32768) * (1.0f / 32768.0f);
        float r2 = ((int32_t)(vp_rng(&vs->rng) >> 16) - 32768) * (1.0f / 32768.0f);
        float r3 = ((int32_t)(vp_rng(&vs->rng) >> 16) - 32768) * (1.0f / 32768.0f);
        vs->drift_pit1 = vp_clampf(vs->drift_pit1 * 0.996f + r1 * 0.036f, -1.0f, 1.0f);
        vs->drift_pit2 = vp_clampf(vs->drift_pit2 * 0.996f + r2 * 0.036f, -1.0f, 1.0f);
        vs->drift_cut  = vp_clampf(vs->drift_cut  * 0.997f + r3 * 0.030f, -1.0f, 1.0f);
        /* Up to +-10 cents independent thermal drift per VCO, +-2.5 units filter drift */
        d_fine1 = (int32_t)(vs->drift_pit1 * da * 24.0f);
        d_fine2 = (int32_t)(vs->drift_pit2 * da * 24.0f);
        d_cut   = (int32_t)(vs->drift_cut  * da * 640.0f);
        if (vco3_active) {
            float r4 = ((int32_t)(vp_rng(&vs->rng) >> 16) - 32768) * (1.0f / 32768.0f);
            vs->drift_pit3 = vp_clampf(vs->drift_pit3 * 0.996f + r4 * 0.036f, -1.0f, 1.0f);
            d_fine3 = (int32_t)(vs->drift_pit3 * da * 24.0f);
        } else {
            vs->drift_pit3 = 0.0f;
        }
    } else {
        vs->drift_pit1 = vs->drift_pit2 = vs->drift_pit3 = vs->drift_cut = 0.0f;
    }

    /* VCO1, VCO2, VCO3, and Sub increments */
    uint32_t inc1 = fine_inc(m->inc ? m->inc : 1u, d_fine1);
    uint32_t sub_inc = inc1 >> 1;

    int sync_on = (det_sy < 0);
    int32_t o2_pitch16;
    int32_t o2_fine = m->fine + d_fine2;
    if (sync_on) {
        /* Hard-sync: VCO2 offset by OSC2 semitones + (-det_sy) sweep + shape mod */
        int32_t sy_st16 = (-det_sy) * 6 + (((m->shape - (64 << 8)) * 3) >> 8);
        o2_pitch16 = clamp(m->pitch16 + osc2_semi * 16 + sy_st16, 0, 2047);
    } else {
        /* Analog detune: 0..48 cents */
        int32_t det_ct = (det_sy * 48) / 63;
        int32_t d16 = det_ct * 16 / 100;
        int32_t rem = det_ct * 16 - d16 * 100;
        o2_pitch16 = clamp(m->pitch16 + osc2_semi * 16 + d16, 0, 2047);
        o2_fine += rem * 2367 / 16000;
    }
    uint32_t inc2 = fine_inc(pitch_inc((uint32_t)o2_pitch16), o2_fine);
    if (inc1 < 1u) inc1 = 1u;
    if (inc2 < 1u) inc2 = 1u;

    uint32_t inc3 = 1u;
    float dt3 = 0.0f, shp3_01 = 0.5f, pw3 = 0.5f;
    if (vco3_active) {
        uint8_t v3_mode = cfg->vco3_mode % 3u;
        if (v3_mode == 1u) {
            inc3 = inc1 >> 1;
        } else if (v3_mode == 2u) {
            inc3 = inc1 >> 2;
        } else {
            int32_t v3_semi = clamp((int32_t)cfg->vco3_semi, -24, 24);
            int32_t det3_bi = (int32_t)clamp((int32_t)cfg->vco3_detune, 0, 127) - 64;
            int32_t det3_ct = (det3_bi * 48) / 63;
            int32_t det3_num = det3_ct * 16;
            int32_t d3_16 = det3_num / 100;
            int32_t rem3  = det3_num - d3_16 * 100;
            int32_t o3_pitch16 = clamp(m->pitch16 + v3_semi * 16 + d3_16, 0, 2047);
            int32_t o3_fine = m->fine + d_fine3 + (rem3 * 2367) / 16000;
            inc3 = fine_inc(pitch_inc((uint32_t)o3_pitch16), o3_fine);
        }
        if (inc3 < 1u) inc3 = 1u;
        dt3 = (float)inc3 * (1.0f / 4294967296.0f);
        shp3_01 = (float)clamp((int32_t)cfg->vco3_shape, 0, 127) * (1.0f / 127.0f);
        pw3 = (shp3_01 > 0.5f) ? vp_clampf(0.50f - (shp3_01 - 0.5f) * 0.84f, 0.08f, 0.50f) : 0.50f;
    }

    /* Key-tracking + env/LFO filter cutoff + thermal drift */
    int32_t cut_q8 = (p[P_E4] << 8) + m->cutoff + ((v->pitch16 - 60 * 16) << 3) + d_cut;
    cut_q8 = clamp(cut_q8, 0, 127 << 8);

    float res01  = (float)res_i * (1.0f / 127.0f);
    float drv01  = vp_clampf(((float)drv_i + (float)cfg->wdf_drive * 0.65f) * (1.0f / 127.0f), 0.0f, 1.35f);
    float bias_b = ((float)cfg->wdf_bias - 64.0f) * (1.0f / 64.0f);
    float bass01 = (float)cfg->bass_comp * (1.0f / 127.0f);
    float slp01  = (float)cfg->slope * (1.0f / 127.0f);

    ul_vapro_wdf_coef_t wcoef;
    ul_vapro_wdf_setup(&wcoef, model, (uint8_t)p[P_FTYPE], cut_q8, res01, drv01, bias_b, bass01, slp01, 2.0f * (float)FS);

    float dt1 = (float)inc1 * (1.0f / 4294967296.0f);
    float dt2 = (float)inc2 * (1.0f / 4294967296.0f);
    float dts = (float)sub_inc * (1.0f / 4294967296.0f);

    /* Sub-oscillator & Analog Noise mix weights */
    float sub_lvl = 0.0f, sub_sq = 0.0f, nz_lvl = 0.0f;
    if (sub_nz > 0) {
        float s01 = (float)sub_nz * (1.0f / 63.0f);
        sub_lvl = s01 * 0.58f;
        sub_sq  = vp_clampf((s01 - 0.25f) * 1.35f, 0.0f, 1.0f);
        if (sub_nz > 48) nz_lvl = (float)(sub_nz - 48) * (0.08f / 15.0f);
    } else if (sub_nz < 0) {
        float n01 = (float)(-sub_nz) * (1.0f / 64.0f);
        nz_lvl = n01 * 0.45f;
        if (sub_nz < -48) sub_lvl = (float)(-sub_nz - 48) * (0.28f / 16.0f);
    }
    {
        float ind_nz = (float)clamp((int32_t)cfg->noise_level, 0, 127) * (0.45f / 127.0f);
        if (ind_nz > nz_lvl)
            nz_lvl = ind_nz;
    }

    static const float VP_MDL_GAIN[VP_FLT_N] = {
        1.15f, 1.60f, 1.00f, 1.35f, 1.32f, 1.45f, 1.68f, 1.45f
    };
    float mdl_gain = VP_MDL_GAIN[model % VP_FLT_N];
    float inv_n = 1.0f / (float)n;
    float agc = vs->agc_g;
    float dagc = (vs->agc_tgt - agc) * inv_n;
    float blk_sq = 0.0f;
    float dc_x = vs->dc_x, dc_y = vs->dc_y;

    float v1_w = sync_on ? 0.36f : 0.48f;
    float v2_w = sync_on ? 0.68f : 0.48f;
    float v3_w = ((float)v3_lvl_u * (1.0f / 127.0f)) * 0.48f;
    float tri_norm = (v3_w > 0.0f) ? (1.0f / (1.0f + v3_w * 0.65f)) : 1.0f;
    float fm_amt = (xmod_bi < 0) ? ((float)(-xmod_bi) * (1.0f / 64.0f)) : 0.0f;
    float rm_amt = (xmod_bi > 0) ? ((float)xmod_bi * (1.0f / 63.0f)) : 0.0f;
    float pre_drv = 0.85f + drv01 * 1.15f;
    int seed_res = (res_i >= 100);

    uint32_t i;
    for (i = 0; i < n; i++) {
        uint32_t ph1_cur = vs->ph1;
        uint32_t ph2_cur = vs->ph2;
        float p1 = (float)ph1_cur * (1.0f / 4294967296.0f);
        float p2 = (float)ph2_cur * (1.0f / 4294967296.0f);

        float vco3 = 0.0f;
        if (vco3_active) {
            float p3 = (float)vs->ph3 * (1.0f / 4294967296.0f);
            vco3 = vp_eval_vco(p3, dt3, shp3_01, pw3);
            vs->ph3 += inc3;
        }

        float p1_eff = p1;
        if (fm_amt > 0.0f) {
            p1_eff += vco3 * (fm_amt * 0.42f);
            if (p1_eff < 0.0f) p1_eff += 1.0f;
            if (p1_eff >= 1.0f) p1_eff -= 1.0f;
        }
        float vco1 = vp_eval_vco(p1_eff, dt1, shp01, pw);
        if (rm_amt > 0.0f)
            vco1 = vco1 + rm_amt * (vco1 * vco3 - vco1);

        float vco2;
        if (sync_on) {
            /* Hard-synced VCO2 with sub-sample PolyBLEP restart correction */
            vco2 = vp_eval_vco(p2, dt2, shp2_01, pw2) + vs->sync_next_blep;
            vs->sync_next_blep = 0.0f;
        } else {
            vco2 = vp_eval_vco(p2, dt2, shp2_01, pw2);
        }

        uint32_t ph1_next = ph1_cur + inc1;
        uint32_t ph2_next = ph2_cur + inc2;

        if (sync_on && ph1_next < ph1_cur) {
            /* Master VCO1 wrapped: reset slave VCO2 at exact fractional offset (2-pt PolyBLEP) */
            float frac = (float)ph1_next / (float)(inc1 ? inc1 : 1u);
            float remain = 1.0f - frac;
            uint32_t ph2_at = ph2_cur + (uint32_t)(remain * (float)inc2);
            float v_before = vp_eval_vco((float)ph2_at * (1.0f / 4294967296.0f), 0.0f, shp2_01, pw2);
            float v_after  = vp_eval_vco(0.0f, 0.0f, shp2_01, pw2);
            float jump = (v_after - v_before) * 0.5f;
            vco2 += jump * fm_blep_before(-remain);
            vs->sync_next_blep = jump * fm_blep_after(frac);
            ph2_next = (uint32_t)(frac * (float)inc2);
        }

        vs->ph1 = ph1_next;
        vs->ph2 = ph2_next;

        float sig = (v1_w * vco1 + v2_w * vco2 + v3_w * vco3) * tri_norm;

        if (sub_lvl > 0.001f) {
            float ps = (float)vs->sub_ph * (1.0f / 4294967296.0f);
            float st = vp_tri_blamp(ps, dts);
            float sq = (sub_sq > 0.001f) ? vp_pulse_blep(ps, dts, 0.5f) : st;
            sig += sub_lvl * (st + sub_sq * (sq - st));
            vs->sub_ph += sub_inc;
        }

        if (nz_lvl > 0.001f || seed_res) {
            float wn = ((int32_t)(vp_rng(&vs->rng) >> 16) - 32768) * (1.0f / 32768.0f);
            if (nz_lvl > 0.001f) {
                /* Paul Kellet 3-pole Pink + White analog noise */
                vs->pink_b0 = 0.99765f * vs->pink_b0 + wn * 0.0990460f;
                vs->pink_b1 = 0.96300f * vs->pink_b1 + wn * 0.2965164f;
                vs->pink_b2 = 0.57000f * vs->pink_b2 + wn * 1.0526913f;
                float pink = (vs->pink_b0 + vs->pink_b1 + vs->pink_b2 + wn * 0.1848f) * 0.22f;
                sig += nz_lvl * (pink * 0.72f + wn * 0.28f);
            }
            if (seed_res)
                sig += wn * 1.5e-4f;
        }

        float u0, u1, f0, f1;
        dsp_hiir_2x_up(&vs->hiir_up, sig * pre_drv, &u0, &u1);
        /* v5.28/v5.30: 2x HIIR oversampled NR2 nonlinear ZDF filters for LAD/DIODE/K35/OB-OTA + bipolar audio-rate VCO3->Cutoff */
        float g_xmod = wcoef.g;
        {
            float xmod_bi = (xmod_u - 64.0f) * (1.0f / 63.0f);
            if (xmod_bi < -1.0f) xmod_bi = -1.0f; else if (xmod_bi > 1.0f) xmod_bi = 1.0f;
            if (v3_w > 0.01f && (xmod_bi > 0.01f || xmod_bi < -0.01f)) {
                g_xmod = vp_clampf(g_xmod * (1.0f + 0.35f * vco3 * xmod_bi), 0.0005f, 1.85f);
            }
        }
        /* v5.38: ul_vapro_wdf_setup() already pre-warps g at 2*FS; do NOT half-angle a second time */
        float g_2x = vp_clampf(g_xmod, 0.0005f, 3.5f);
        if (model == VP_FLT_LAD) {
            float drv_nr = vp_clampf(pre_drv, 0.5f, 3.2f);
            f0 = ul_nr2_ladder_tick(&vs->wdf.s[0], &vs->wdf.s[1], &vs->wdf.s[2], &vs->wdf.s[3],
                                    u0 / pre_drv, g_2x, res01, drv_nr, bass01) * mdl_gain;
            f1 = ul_nr2_ladder_tick(&vs->wdf.s[0], &vs->wdf.s[1], &vs->wdf.s[2], &vs->wdf.s[3],
                                    u1 / pre_drv, g_2x, res01, drv_nr, bass01) * mdl_gain;
        } else if (model == VP_FLT_DIODE) {
            float g_nr = vp_clampf(g_2x, 0.0005f, 1.85f);
            float drv_nr = vp_clampf(pre_drv, 0.5f, 3.2f);
            f0 = ul_nr2_diode_tick(&vs->wdf.s[0], &vs->wdf.s[1], &vs->wdf.s[2], &vs->wdf.s[3],
                                   &vs->wdf.fb[0], &vs->wdf.fb[1], &vs->wdf.fb[2],
                                   u0 / pre_drv, g_nr, res01, drv_nr, bias_b) * mdl_gain;
            f1 = ul_nr2_diode_tick(&vs->wdf.s[0], &vs->wdf.s[1], &vs->wdf.s[2], &vs->wdf.s[3],
                                   &vs->wdf.fb[0], &vs->wdf.fb[1], &vs->wdf.fb[2],
                                   u1 / pre_drv, g_nr, res01, drv_nr, bias_b) * mdl_gain;
        } else if (model == VP_FLT_K35 && (uint8_t)p[P_FTYPE] == 0u) {
            float g_nr = vp_clampf(g_2x, 0.0005f, 1.85f);
            float drv_nr = vp_clampf(pre_drv, 0.5f, 3.2f);
            f0 = ul_nr2_k35_tick(&vs->wdf.s[0], &vs->wdf.s[1], &vs->wdf.s[2],
                                 u0 / pre_drv, g_nr, res01, drv_nr, bias_b, 0u) * mdl_gain;
            f1 = ul_nr2_k35_tick(&vs->wdf.s[0], &vs->wdf.s[1], &vs->wdf.s[2],
                                 u1 / pre_drv, g_nr, res01, drv_nr, bias_b, 0u) * mdl_gain;
        } else if (model == VP_FLT_OBOTA && slp01 < 0.85f) {
            float g_nr = vp_clampf(g_2x, 0.0005f, 1.85f);
            int mode_i = (p[P_FTYPE] == 1) ? 1 : (p[P_FTYPE] == 2 ? 2 : 0);
            float morph_m = (float)mode_i * 0.5f;
            f0 = ul_nr2_sem_tick(&vs->wdf.s[0], &vs->wdf.s[1], u0 / pre_drv, g_nr, res01, morph_m, mode_i) * mdl_gain;
            f1 = ul_nr2_sem_tick(&vs->wdf.s[0], &vs->wdf.s[1], u1 / pre_drv, g_nr, res01, morph_m, mode_i) * mdl_gain;
        } else {
            f0 = ul_vapro_wdf_tick(&vs->wdf, &wcoef, u0) * mdl_gain;
            f1 = ul_vapro_wdf_tick(&vs->wdf, &wcoef, u1) * mdl_gain;
        }
        float filt = 0.5f * (f0 + f1);
        blk_sq += filt * filt;
        u0 = fm_tanh_adaa2(f0 * agc, &vs->adaa_out);
        u1 = fm_tanh_adaa2(f1 * agc, &vs->adaa_out);
        float y_sat = dsp_hiir_2x_down(&vs->hiir_dn, u0, u1);
        float dc = y_sat - dc_x + 0.9965f * dc_y;
        dc_x = y_sat;
        dc_y = dc;
        int32_t samp = (int32_t)(vp_clampf(dc, -1.05f, 1.05f) * 32767.0f);
        out[i] += voice_amp(samp, m, i);
        agc += dagc;
    }

    {
        float blk_ms = blk_sq * inv_n;
        if (!(blk_ms >= 0.0f && blk_ms <= 64.0f)) blk_ms = 0.045f;
        vs->rms_sq = vp_flushf(vs->rms_sq + 0.10f * (blk_ms - vs->rms_sq));
        float rms_est = fm_sqrtf(vs->rms_sq + 1e-6f);
        float tgt = 0.365f / (rms_est > 0.04f ? rms_est : 0.04f);
        vs->agc_tgt = vp_clampf(tgt, 1.00f, 5.40f);
        vs->agc_g = vp_flushf(agc);
    }

    vs->dc_x = vp_flushf(dc_x);
    vs->dc_y = vp_flushf(dc_y);
    ul_vapro_wdf_flush(&vs->wdf);
    vs->pink_b0 = vp_flushf(vs->pink_b0);
    vs->pink_b1 = vp_flushf(vs->pink_b1);
    vs->pink_b2 = vp_flushf(vs->pink_b2);
    vs->sync_next_blep = vp_flushf(vs->sync_next_blep);
}

/* ---------------------------------------------------------------------------
 * GR_VAPRO_PRO UI Cards, Knobs, Graph & ED_CRV op 106 SysEx
 * --------------------------------------------------------------------------- */
static void vp_fmt_signed(char *val, int32_t v)
{
    if (v > 0) {
        char tmp[8];
        fmt_int(tmp, v);
        val[0] = '+';
        str_cpy(val + 1, tmp, 6);
    } else {
        fmt_int(val, v);
    }
}

static int ul_vapro_ui_card(uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    uint8_t mdl = vapro_sync_model(&trk[ti], ti);
    const ul_vapro_cfg_t *cfg = &ul_vapro_cfg[ti];
    uint8_t sub = cfg->sub_pg & 3u;

    *lb = "";
    *unit = "";
    *ratio = -1;
    val[0] = 0;
    c &= 3u;

    if (sub == 0u) {
        if (c == 0u) {
            *lb = "MODEL";
            str_cpy(val, N_VAPRO_MODEL[mdl], 8);
            *ratio = (int32_t)mdl * 1000 / (VP_FLT_N - 1);
            return 1;
        }
        if (c == 1u) {
            *lb = "WDFDRV";
            fmt_int(val, cfg->wdf_drive);
            *ratio = (int32_t)cfg->wdf_drive * 1000 / 127;
            return cfg->wdf_drive > 0u;
        }
        if (c == 2u) {
            int32_t b = (int32_t)cfg->wdf_bias - 64;
            *lb = (mdl == VP_FLT_STATE_MRPH) ? "MORPH" : "BIAS";
            vp_fmt_signed(val, b);
            *ratio = (int32_t)cfg->wdf_bias * 1000 / 127;
            return (mdl == VP_FLT_STATE_MRPH) ? 1 : (b != 0);
        }
        *lb = "DRIFT";
        fmt_int(val, cfg->drift);
        *ratio = (int32_t)cfg->drift * 1000 / 127;
        return cfg->drift > 0u;
    } else if (sub == 1u) {
        if (c == 0u) {
            *lb = "MODEL";
            str_cpy(val, N_VAPRO_MODEL[mdl], 8);
            *ratio = (int32_t)mdl * 1000 / (VP_FLT_N - 1);
            return 1;
        }
        if (c == 1u) {
            *lb = "BASS";
            fmt_int(val, cfg->bass_comp);
            *ratio = (int32_t)cfg->bass_comp * 1000 / 127;
            return cfg->bass_comp > 0u;
        }
        if (c == 2u) {
            *lb = "SLOPE";
            fmt_int(val, cfg->slope);
            *ratio = (int32_t)cfg->slope * 1000 / 127;
            return (mdl == VP_FLT_OBOTA) || (mdl == VP_FLT_STATE_MRPH);
        }
        *lb = "DRIFT";
        fmt_int(val, cfg->drift);
        *ratio = (int32_t)cfg->drift * 1000 / 127;
        return cfg->drift > 0u;
    } else if (sub == 2u) {
        if (c == 0u) {
            uint8_t vm = cfg->vco3_mode % 3u;
            int32_t st = (vm == 1u) ? -12 : (vm == 2u) ? -24 : clamp((int32_t)cfg->vco3_semi, -24, 24);
            *lb = "V3 ST";
            vp_fmt_signed(val, st);
            if (vm != 0u) *unit = "LK";
            *ratio = (st + 24) * 1000 / 48;
            return (cfg->vco3_level > 0u) || (cfg->xmod != 64u);
        }
        if (c == 1u) {
            *lb = "V3 SHP";
            fmt_int(val, cfg->vco3_shape);
            *ratio = (int32_t)cfg->vco3_shape * 1000 / 127;
            return (cfg->vco3_level > 0u) || (cfg->xmod != 64u);
        }
        if (c == 2u) {
            *lb = "V3 LVL";
            fmt_int(val, cfg->vco3_level);
            *ratio = (int32_t)cfg->vco3_level * 1000 / 127;
            return cfg->vco3_level > 0u;
        }
        int32_t d = (int32_t)cfg->vco3_detune - 64;
        *lb = "V3 DTN";
        vp_fmt_signed(val, d);
        *ratio = (int32_t)cfg->vco3_detune * 1000 / 127;
        return d != 0;
    } else {
        static const char *const V3M[3] = {"FREE", "SUB-1", "SUB-2"};
        if (c == 0u) {
            *lb = "V2 SHP";
            if (cfg->vco2_shape > 127u) {
                str_cpy(val, "LINK", 8);
                *ratio = -1;
                return 0;
            }
            fmt_int(val, cfg->vco2_shape);
            *ratio = (int32_t)cfg->vco2_shape * 1000 / 127;
            return 1;
        }
        if (c == 1u) {
            *lb = "NOISE";
            fmt_int(val, cfg->noise_level);
            *ratio = (int32_t)cfg->noise_level * 1000 / 127;
            return cfg->noise_level > 0u;
        }
        if (c == 2u) {
            int32_t xm = (int32_t)cfg->xmod - 64;
            *lb = "X-MOD";
            *ratio = (int32_t)cfg->xmod * 1000 / 127;
            if (xm == 0) {
                str_cpy(val, "OFF", 8);
                return 0;
            }
            if (xm < 0) {
                str_cpy(val, "FM", 8);
                fmt_int(val + 2, -xm);
            } else {
                str_cpy(val, "RM", 8);
                fmt_int(val + 2, xm);
            }
            return 1;
        }
        uint8_t vm = cfg->vco3_mode % 3u;
        *lb = "V3 MOD";
        str_cpy(val, V3M[vm], 8);
        *ratio = (int32_t)vm * 1000 / 2;
        return vm != 0u;
    }
}

static void ul_vapro_ui_knob(uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    ul_vapro_cfg_t *cfg = &ul_vapro_cfg[ti];
    int32_t dir = s > 0 ? 1 : -1;
    uint8_t sub;
    if (!s) return;
    ul_vapro_ensure_defaults();
    c &= 3u;
    sub = cfg->sub_pg & 3u;

    if (sub <= 1u && c == 0u) {
        cfg->flt_model = (uint8_t)((cfg->flt_model + VP_FLT_N + dir) % VP_FLT_N);
        trk[ti].p[P_E7] = (int16_t)cfg->flt_model;
        vp_rt[ti].last_pe7 = (int16_t)cfg->flt_model;
        vp_rt[ti].synced = 1u;
    } else if (sub == 0u) {
        if (c == 1u)      cfg->wdf_drive = (uint8_t)clamp((int32_t)cfg->wdf_drive + s * 4, 0, 127);
        else if (c == 2u) cfg->wdf_bias  = (uint8_t)clamp((int32_t)cfg->wdf_bias  + s * 4, 0, 127);
        else              cfg->drift     = (uint8_t)clamp((int32_t)cfg->drift     + s * 4, 0, 127);
    } else if (sub == 1u) {
        if (c == 1u)      cfg->bass_comp = (uint8_t)clamp((int32_t)cfg->bass_comp + s * 4, 0, 127);
        else if (c == 2u) cfg->slope     = (uint8_t)clamp((int32_t)cfg->slope     + s * 4, 0, 127);
        else              cfg->drift     = (uint8_t)clamp((int32_t)cfg->drift     + s * 4, 0, 127);
    } else if (sub == 2u) {
        if (c == 0u)      cfg->vco3_semi   = (int8_t)clamp((int32_t)cfg->vco3_semi + s, -24, 24);
        else if (c == 1u) cfg->vco3_shape  = (uint8_t)clamp((int32_t)cfg->vco3_shape  + s * 4, 0, 127);
        else if (c == 2u) cfg->vco3_level  = (uint8_t)clamp((int32_t)cfg->vco3_level  + s * 4, 0, 127);
        else              cfg->vco3_detune = (uint8_t)clamp((int32_t)cfg->vco3_detune + s * 4, 0, 127);
    } else {
        if (c == 0u)      cfg->vco2_shape  = (uint8_t)clamp((int32_t)cfg->vco2_shape  + s * 4, 0, 128);
        else if (c == 1u) cfg->noise_level = (uint8_t)clamp((int32_t)cfg->noise_level + s * 4, 0, 127);
        else if (c == 2u) cfg->xmod        = (uint8_t)clamp((int32_t)cfg->xmod        + s * 4, 0, 127);
        else              cfg->vco3_mode   = (uint8_t)((cfg->vco3_mode + 3u + dir) % 3u);
    }
    ul_vapro_dirty = 1u;
}

/* ED_CRV (cmd 99) op 106u handler for VA PRO extended state */
static void vp_syx_push(uint8_t *out, uint32_t max_out, uint32_t *pos, uint32_t v)
{
    if (out && *pos < max_out)
        out[(*pos)++] = (uint8_t)(v & 0x7Fu);
}

static int ul_vapro_sysex(uint32_t op, const uint8_t *d, uint32_t len,
                          uint8_t *out, uint32_t max_out, uint32_t *out_len)
{
    uint32_t sub, ti, pos = 0u;
    ul_vapro_cfg_t *cfg;

    if (op != 106u)
        return 0;
    ul_vapro_ensure_defaults();
    if (len > 0u && d && d[0] == op) {
        d++;
        len--;
    }
    sub = (len >= 1u && d) ? d[0] : 0u;
    ti  = (len >= 2u && d) ? (d[1] % NTRK) : (song.sel % NTRK);
    cfg = &ul_vapro_cfg[ti];

    if (sub == 3u) {
        uint32_t mask = 0u, k;
        for (k = 0; k < NTRK; k++)
            if (ul_vapro_cfg[k].inited) mask |= 1u << k;
        vp_syx_push(out, max_out, &pos, 106u);
        vp_syx_push(out, max_out, &pos, 3u);
        vp_syx_push(out, max_out, &pos, mask);
        for (k = 0; k < NTRK; k++)
            vp_syx_push(out, max_out, &pos, ul_vapro_cfg[k].flt_model % VP_FLT_N);
        if (out_len) *out_len = pos;
        return 1;
    }

    if (sub == 4u || sub == 5u) {
        if (sub == 4u && len >= 11u && d) {
            uint8_t v2_link = (d[3] & 127u) ? 1u : 0u;
            cfg->vco2_shape  = v2_link ? 128u : (uint8_t)clamp((int32_t)(d[2] & 127u), 0, 127);
            cfg->vco3_shape  = (uint8_t)clamp((int32_t)(d[4] & 127u), 0, 127);
            cfg->vco3_semi   = (int8_t)(clamp((int32_t)(d[5] & 127u), 0, 48) - 24);
            cfg->vco3_detune = (uint8_t)clamp((int32_t)(d[6] & 127u), 0, 127);
            cfg->vco3_level  = (uint8_t)clamp((int32_t)(d[7] & 127u), 0, 127);
            cfg->noise_level = (uint8_t)clamp((int32_t)(d[8] & 127u), 0, 127);
            cfg->xmod        = (uint8_t)clamp((int32_t)(d[9] & 127u), 0, 127);
            cfg->vco3_mode   = (uint8_t)clamp((int32_t)(d[10] & 127u), 0, 2);
            cfg->inited      = 1u;
            ul_vapro_dirty   = 1u;
        }
        (void)vapro_sync_model(&trk[ti], ti);
        vp_syx_push(out, max_out, &pos, 106u);
        vp_syx_push(out, max_out, &pos, 5u);
        vp_syx_push(out, max_out, &pos, ti);
        vp_syx_push(out, max_out, &pos, cfg->flt_model % VP_FLT_N);
        vp_syx_push(out, max_out, &pos, cfg->wdf_drive & 127u);
        vp_syx_push(out, max_out, &pos, cfg->wdf_bias  & 127u);
        vp_syx_push(out, max_out, &pos, cfg->drift     & 127u);
        vp_syx_push(out, max_out, &pos, cfg->bass_comp & 127u);
        vp_syx_push(out, max_out, &pos, cfg->slope     & 127u);
        vp_syx_push(out, max_out, &pos, cfg->sub_pg    & 3u);
        vp_syx_push(out, max_out, &pos, cfg->vco2_shape & 127u);
        vp_syx_push(out, max_out, &pos, (cfg->vco2_shape > 127u) ? 1u : 0u);
        vp_syx_push(out, max_out, &pos, cfg->vco3_shape & 127u);
        vp_syx_push(out, max_out, &pos, (uint32_t)clamp((int32_t)cfg->vco3_semi + 24, 0, 48));
        vp_syx_push(out, max_out, &pos, cfg->vco3_detune & 127u);
        vp_syx_push(out, max_out, &pos, cfg->vco3_level  & 127u);
        vp_syx_push(out, max_out, &pos, cfg->noise_level & 127u);
        vp_syx_push(out, max_out, &pos, cfg->xmod        & 127u);
        vp_syx_push(out, max_out, &pos, cfg->vco3_mode % 3u);
        if (out_len) *out_len = pos;
        return 1;
    }

    if (sub == 1u && len >= 7u && d) {
        cfg->flt_model = (uint8_t)((d[2] & 127u) % VP_FLT_N);
        cfg->wdf_drive = (uint8_t)clamp((int32_t)(d[3] & 127u), 0, 127);
        cfg->wdf_bias  = (uint8_t)clamp((int32_t)(d[4] & 127u), 0, 127);
        cfg->drift     = (uint8_t)clamp((int32_t)(d[5] & 127u), 0, 127);
        cfg->bass_comp = (uint8_t)clamp((int32_t)(d[6] & 127u), 0, 127);
        if (len >= 8u) cfg->slope  = (uint8_t)clamp((int32_t)(d[7] & 127u), 0, 127);
        if (len >= 9u) cfg->sub_pg = (uint8_t)clamp((int32_t)(d[8] & 127u), 0, 3);
        cfg->inited = 1u;
        trk[ti].p[P_E7] = (int16_t)cfg->flt_model;
        vp_rt[ti].last_pe7 = (int16_t)cfg->flt_model;
        vp_rt[ti].synced = 1u;
        ul_vapro_dirty = 1u;
    } else if (sub == 2u) {
        cfg->flt_model   = (uint8_t)clamp(trk[ti].p[P_E7], 0, VP_FLT_N - 1);
        cfg->wdf_drive   = 28u;
        cfg->wdf_bias    = 64u;
        cfg->drift       = 24u;
        cfg->bass_comp   = 48u;
        cfg->slope       = 96u;
        cfg->sub_pg      = 0u;
        cfg->inited      = 1u;
        cfg->vco2_shape  = 128u;
        cfg->vco3_shape  = 64u;
        cfg->vco3_semi   = -12;
        cfg->vco3_detune = 64u;
        cfg->vco3_level  = 0u;
        cfg->noise_level = 0u;
        cfg->xmod        = 64u;
        cfg->vco3_mode   = 0u;
        vp_rt[ti].last_pe7 = (int16_t)cfg->flt_model;
        vp_rt[ti].synced = 1u;
        ul_vapro_dirty = 1u;
    } else {
        (void)vapro_sync_model(&trk[ti], ti);
    }

    vp_syx_push(out, max_out, &pos, 106u);
    vp_syx_push(out, max_out, &pos, ti);
    vp_syx_push(out, max_out, &pos, cfg->flt_model % VP_FLT_N);
    vp_syx_push(out, max_out, &pos, cfg->wdf_drive & 127u);
    vp_syx_push(out, max_out, &pos, cfg->wdf_bias  & 127u);
    vp_syx_push(out, max_out, &pos, cfg->drift     & 127u);
    vp_syx_push(out, max_out, &pos, cfg->bass_comp & 127u);
    vp_syx_push(out, max_out, &pos, cfg->slope     & 127u);
    vp_syx_push(out, max_out, &pos, cfg->sub_pg    & 3u);
    vp_syx_push(out, max_out, &pos, (uint32_t)clamp(trk[ti].p[P_E4], 0, 127));
    vp_syx_push(out, max_out, &pos, (uint32_t)clamp(trk[ti].p[P_E5], 0, 127));
    vp_syx_push(out, max_out, &pos, (uint32_t)clamp(trk[ti].p[P_E6], 0, 127));
    if (out_len) *out_len = pos;
    return 1;
}

static int ul_vapro_sysex_emit(uint32_t op, const uint8_t *d, uint32_t len, void (*emit)(uint32_t))
{
    uint8_t buf[32];
    uint32_t n = 0u, i;
    if (!ul_vapro_sysex(op, d, len, buf, sizeof buf, &n))
        return 0;
    if (emit) {
        for (i = 0; i < n; i++)
            emit((uint32_t)buf[i]);
    }
    return 1;
}

#endif /* UNLEASHED_VAPRO_DSP_DONE */

#if defined(T_SURF) && !defined(UNLEASHED_VAPRO_UI_DONE)
#define UNLEASHED_VAPRO_UI_DONE
#ifndef UL_VAPRO_PAGES_IN_PARAMS
#ifndef GR_VAPRO_PRO
#define GR_VAPRO_PRO 250u
#endif
#endif
/* Draws frequency response + nonlinear saturation curve + active WDF topology diagram */
static void ul_vapro_ui_graph(uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    const track_t *t = &trk[ti];
    uint8_t mdl = vapro_sync_model((track_t *)t, ti);
    const ul_vapro_cfg_t *cfg = &ul_vapro_cfg[ti];
    int32_t h = (int32_t)(cv_h ? cv_h : 100u);
    int32_t wide = (h >= 150);
    uint16_t tc = T_TRK(ti);
    int32_t cut_p = clamp(t->p[P_E4], 0, 127);
    int32_t res_p = clamp(t->p[P_E5], 0, 127);
    int32_t drv_p = clamp(t->p[P_E6], 0, 127);
    uint8_t ftype = (uint8_t)clamp(t->p[P_FTYPE], 0, 2);
    (void)c;
    cv_oy = 0;

    cv_text_on(8, 3, &AF_S, "VA PRO WDF", tc, T_SURF);
    cv_text_r(232, 3, &AF_S, N_VAPRO_FULL[mdl], T_ACCENT, T_SURF);

    /* 1. Bode Frequency Response Plot (left pane) */
    {
        int32_t bx = 8, by = 20, bw = 128, bh = wide ? 80 : (h - 46);
        int32_t px = bx + 2, py = by + bh - 6;
        float fc_norm = 0.04f + 0.90f * ((float)cut_p * (1.0f / 127.0f));
        float res01 = (float)res_p * (1.0f / 127.0f);
        cv_rrect(bx, by, bw, bh, 3, T_BG, T_SURF);
        int32_t cut_x = bx + 4 + (cut_p * (bw - 8)) / 127;
        cv_rect(cut_x, by + 3, 1, bh - 6, T_DIM);
        for (i = 0; i <= 32u; i++) {
            float fn = 0.03f + 0.94f * ((float)i * (1.0f / 32.0f));
            float mag = ul_vapro_wdf_mag_eval_ex(mdl, fn, fc_norm, res01, ftype,
                                                 cfg->bass_comp, cfg->slope, cfg->wdf_bias);
            int32_t x = bx + 4 + (int32_t)((i * (uint32_t)(bw - 8)) / 32u);
            int32_t y = by + bh - 5 - (int32_t)(vp_clampf(mag * 0.54f, 0.0f, 1.0f) * (float)(bh - 10));
            if (i > 0u) cv_line(px, py, x, y, tc);
            px = x;
            py = y;
        }
    }

    /* 2. Nonlinear Saturation Transfer Curve (right pane) */
    {
        int32_t sx = 142, sy = 20, sw = 90, sh = wide ? 80 : (h - 46);
        int32_t midx = sx + sw / 2, midy = sy + sh / 2;
        int32_t px = sx + 4, py = midy;
        uint8_t eff_drv = (uint8_t)clamp(drv_p + (int32_t)cfg->wdf_drive / 2, 0, 127);
        cv_rrect(sx, sy, sw, sh, 3, T_BG, T_SURF);
        cv_line(sx + 4, midy, sx + sw - 4, midy, T_DIM);
        cv_line(midx, sy + 4, midx, sy + sh - 4, T_DIM);
        for (i = 0; i <= 24u; i++) {
            float xv = -1.0f + 2.0f * ((float)i * (1.0f / 24.0f));
            float yv = ul_vapro_wdf_transfer_eval(mdl, xv, eff_drv, cfg->wdf_bias);
            int32_t x = sx + 4 + (int32_t)((i * (uint32_t)(sw - 8)) / 24u);
            int32_t y = midy - (int32_t)(vp_clampf(yv, -1.0f, 1.0f) * (float)(sh / 2 - 6));
            if (i > 0u) cv_line(px, py, x, y, T_ACCENT);
            px = x;
            py = y;
        }
    }

    /* 3. Active WDF Topology Diagram + Tri-VCO Mix Status + PG 1..4 Tabs */
    {
        static const char *const B1[VP_FLT_N] = {"VCO", "VCO", "VCO", "VCO", "XFMR", "VCO", "VCO", "VCO"};
        static const char *const B2[VP_FLT_N] = {"4xTH", "DIOD", "LP1", "OTA4", "WDF-L", "DLY", "F1-3", "TPT-M"};
        static const char *const B3[VP_FLT_N] = {"RK2", "ZDF", "K35", "POLE", "WDF-C", "COMB", "VOWL", "MRPH"};
        int32_t dy = wide ? 106 : (h - 22);
        int32_t bh = wide ? 22 : 18;
        int32_t ty = dy + (bh - 12) / 2;
        cv_rrect(8, dy, 54, bh, 3, T_BG, T_SURF);
        cv_text_on(16, ty, &AF_S, B1[mdl], T_TEXT, T_BG);
        cv_line(64, dy + bh / 2, 82, dy + bh / 2, T_THEME);
        cv_rrect(84, dy, 64, bh, 3, T_RAISE, T_SURF);
        cv_text_on(94, ty, &AF_S, B2[mdl], T_ACCENT, T_RAISE);
        cv_line(150, dy + bh / 2, 168, dy + bh / 2, T_THEME);
        cv_rrect(170, dy, 62, bh, 3, T_BG, T_SURF);
        cv_text_on(182, ty, &AF_S, B3[mdl], tc, T_BG);
        if (wide && h >= 195) {
            static const char *const PG_L[4] = {"1:WDF", "2:FLT", "3:VCO3", "4:TRIO"};
            char v2s[10], v3s[10], xms[10];
            uint8_t sub = cfg->sub_pg & 3u;
            int32_t py = h - 38;
            int32_t xm = (int32_t)cfg->xmod - 64;
            int32_t v3w = clamp((int32_t)cfg->vco3_level * 42 / 127, 0, 42);
            int32_t nzw = clamp((int32_t)cfg->noise_level * 42 / 127, 0, 42);
            int32_t xmw = clamp((xm < 0 ? -xm : xm) * 56 / 64, 0, 56);

            cv_rrect(8, 134, 224, 46, 3, T_BG, T_SURF);
            cv_text_on(14, 139, &AF_S, "3VCO", T_THEME, T_BG);
            if (cfg->vco2_shape > 127u) str_cpy(v2s, "V2:LNK", sizeof v2s);
            else { str_cpy(v2s, "V2:", sizeof v2s); fmt_int(v2s + 3, cfg->vco2_shape); }
            cv_text_on(52, 139, &AF_S, v2s, cfg->vco2_shape > 127u ? T_MID : T_TEXT, T_BG);

            if ((cfg->vco3_mode % 3u) == 1u) str_cpy(v3s, "V3:S1", sizeof v3s);
            else if ((cfg->vco3_mode % 3u) == 2u) str_cpy(v3s, "V3:S2", sizeof v3s);
            else { str_cpy(v3s, "V3:", sizeof v3s); vp_fmt_signed(v3s + 3, cfg->vco3_semi); }
            cv_text_on(110, 139, &AF_S, v3s, cfg->vco3_level > 0u ? T_ACCENT : T_DIM, T_BG);

            if (xm == 0) str_cpy(xms, "XM:OFF", sizeof xms);
            else if (xm < 0) { str_cpy(xms, "FM:", sizeof xms); fmt_int(xms + 3, -xm); }
            else { str_cpy(xms, "RM:", sizeof xms); fmt_int(xms + 3, xm); }
            cv_text_r(226, 139, &AF_S, xms, xm != 0 ? T_ACCENT : T_DIM, T_BG);

            cv_text_on(14, 159, &AF_S, "V3", T_MID, T_BG);
            cv_rrect(32, 162, 42, 7, 2, T_RAISE, T_BG);
            if (v3w > 0) cv_rrect(32, 162, v3w, 7, 2, tc, T_RAISE);

            cv_text_on(82, 159, &AF_S, "NZ", T_MID, T_BG);
            cv_rrect(100, 162, 42, 7, 2, T_RAISE, T_BG);
            if (nzw > 0) cv_rrect(100, 162, nzw, 7, 2, T_TEXT, T_RAISE);

            cv_text_on(150, 159, &AF_S, "XM", T_MID, T_BG);
            cv_rrect(170, 162, 56, 7, 2, T_RAISE, T_BG);
            if (xmw > 0) cv_rrect(170, 162, xmw, 7, 2, T_ACCENT, T_RAISE);

            for (i = 0u; i < 4u; i++) {
                int32_t px = 8 + (int32_t)i * 57;
                int act = (i == (uint32_t)sub);
                uint16_t bgc = act ? T_THEME : T_RAISE;
                uint16_t fgc = act ? T_INK : T_MID;
                cv_rrect(px, py, 53, 17, 3, bgc, T_SURF);
                cv_text_in(px, py + 3, 53, &AF_S, PG_L[i], fgc, bgc);
            }
        }
        if (wide)
            cv_text_on(8, h - 15, &AF_S, res_p >= 108 ? "SELF-OSC ACTIVE (WDF LOOP)" : "TRI-VCO + ZDF/WDF CIRCUIT",
                       res_p >= 108 ? T_ACCENT : T_DIM, T_SURF);
    }
}
#endif

#ifndef UNLEASHED_ENG_VAPRO_PRESETS_DONE
#define UNLEASHED_ENG_VAPRO_PRESETS_DONE

/* ---------------------------------------------------------------------------
 * 36 Calibrated Open-Source Presets (0..23 bit-exact + 24..35 Tri-VCO)
 * {SHAPE, OSC2, DET/SY, SUB/NZ, CUT, RES, DRIVE, MODEL}, {A,D,S,R}, fenv, mono, FX, PAT
 * --------------------------------------------------------------------------- */
static const preset_t VAPRO_PRESETS[] = {
    { "VA INIT",   { 64,   0,   8,   0, 108,  16,  16, VP_FLT_LAD   }, {  0,  64, 127,  36 },  0, 0, FX( 6,  0,  0,  0), PAT(4) },
    { "MOOG SUB",  { 62, -12,  12,  48,  46,  38,  44, VP_FLT_LAD   }, {  0,  76, 104,  24 }, 48, 1, FX(12, 18,  0,  0), PAT(2) },
    { "DIODE ACID", { 78,   0,   6,  28,  62,  92,  86, VP_FLT_DIODE }, {  0,  86, 108,  24 }, 54, 1, FX(12, 12, 12,  0), PAT(1) },
    { "MS-20 GRIT",  { 86, -12,  14,  36,  48,  76,  78, VP_FLT_K35   }, {  0,  76, 102,  26 }, 50, 1, FX(12, 16,  0,  0), PAT(2) },
    { "SH-101 BASS",   { 94,   0,   4,  56,  48,  42,  38, VP_FLT_LAD   }, {  0,  70, 104,  20 }, 52, 1, FX(14, 22,  0,  0), PAT(2) },
    { "ARP MONO",  { 64,  12,  10,  28,  62,  54,  52, VP_FLT_K35   }, {  0,  74, 102,  24 }, 44, 1, FX(12, 16, 14, 18), PAT(3) },
    { "PROPHET SYNC",  { 64,   7, -34,   0,  96,  32,  40, VP_FLT_LAD   }, {  0,  76, 114,  38 }, 26, 1, FX(14, 22, 26, 28), PAT(4) },
    { "MINIMOOG LEAD",   { 66,   0,  16,  24,  84,  44,  52, VP_FLT_LAD   }, {  2,  74, 114,  36 }, 30, 1, FX(14, 22, 24, 26), PAT(4) },
    { "OBERHEIM SAW",    { 64,   0,  22,   0,  92,  34,  32, VP_FLT_OBOTA }, {  2,  78, 116,  44 }, 24, 0, FX( 6, 26, 22, 34), PAT(4) },
    { "KORG K35 SCREAM",  { 74,   7, -24,  16,  68,  98,  84, VP_FLT_K35   }, {  0,  74, 108,  34 }, 38, 1, FX(14, 14, 20, 22), PAT(4) },
    { "CS BRASS",  { 64,   0,  18,  10,  56,  26,  28, VP_FLT_LP12  }, { 18,  82, 108,  48 }, 40, 0, FX( 4, 24, 18, 38), PAT(5) },
    { "OBX PAD",   {102,   0,  26,  18,  64,  30,  22, VP_FLT_OBOTA }, { 24,  96, 118,  88 }, 24, 0, FX( 6, 34, 26, 52), PAT(5) },
    { "JUNO STRINGS",  { 98,   0,  14,  34,  78,  18,  18, VP_FLT_OBOTA }, { 26,  90, 118,  82 }, 14, 0, FX( 4, 44, 22, 48), PAT(5) },
    { "WARM POLY",  { 46,   0,  16,  16,  72,  22,  26, VP_FLT_LP12  }, { 14,  84, 106,  62 }, 22, 0, FX( 6, 28, 24, 42), PAT(6) },
    { "TAPE KEY",  { 36,  12,  12, -12,  84,  28,  54, VP_FLT_LP12  }, {  0,  82,  74,  52 }, 28, 0, FX( 8, 22, 28, 44), PAT(6) },
    { "LADDER 5-OCT",   { 64,   7,  14,  14,  68,  52,  36, VP_FLT_LAD   }, {  4,  80,  96,  56 }, 36, 0, FX( 8, 24, 26, 40), PAT(6) },
    { "WDF BELL",  { 12,  19, -20, -14, 102,  66,  42, VP_FLT_DIODE }, {  0,  94,  54,  72 }, 24, 0, FX( 8, 18, 32, 54), PAT(7) },
    { "DRIFT POLY",  { 72,   0,  24,  24,  86,  32,  56, VP_FLT_LP12  }, {  0,  90,  78,  54 }, 36, 0, FX( 6, 24, 28, 44), PAT(3) },
    { "SELF OSCILLATION",  {  0,   0,   4,   0,  54, 116,  24, VP_FLT_LAD   }, {  4,  84, 110,  64 }, 22, 1, FX(14, 24, 34, 52), PAT(7) },
    { "TAURUS BASS",  { 64, -12,  18,  58,  40,  32,  54, VP_FLT_LAD   }, {  0,  76,  84,  30 }, 46, 1, FX(12, 18,  0, 18), PAT(8) },
    { "SYNC SWEEP",  { 64,  12, -48,   0,  94,  42,  42, VP_FLT_OBOTA }, {  0,  86,  98,  46 }, 36, 0, FX( 8, 26, 28, 42), PAT(4) },
    { "ACID SQUARE",  { 92,   0,   4,  32,  56,  96,  78, VP_FLT_DIODE }, {  0,  74,  62,  20 }, 52, 1, FX(14,  0, 14,  0), PAT(1) },
    { "OB-X CHORD",  { 64,   7,  20,  12,  80,  28,  26, VP_FLT_OBOTA }, { 10,  84, 102,  58 }, 28, 0, FX( 6, 30, 24, 46), PAT(6) },
    { "SUB PULSE",  {106, -12,  10,  48,  66,  38,  48, VP_FLT_LP12  }, {  0,  78,  98,  32 }, 40, 1, FX( 8, 16,  0,  0), PAT(2) },
    /* 24..35: Curated Tri-VCO + Simultaneous Noise + X-Mod Presets */
    { "TRI-VCO BASS", { 64, -12,  10,  20,  50,  42,  46, VP_FLT_LAD        }, {  0,  74, 106,  26 }, 44, 1, FX(12, 14,  0,  0), PAT(2) },
    { "TRI CHORD", { 64,   7,  14,   0,  78,  30,  28, VP_FLT_OBOTA      }, {  2,  82, 102,  46 }, 28, 0, FX( 6, 26, 22, 40), PAT(6) },
    { "SYNC SUB",  { 68,   7, -36,   0,  88,  38,  44, VP_FLT_LAD        }, {  0,  76, 114,  36 }, 30, 1, FX(14, 20, 24, 26), PAT(4) },
    { "TRI-VCO DETUNE", { 48,   0,  24,  16,  68,  26,  24, VP_FLT_LP12       }, { 22,  92, 116,  80 }, 22, 0, FX( 6, 36, 24, 50), PAT(5) },
    { "RING MOD WDF",  { 16,   7,  12,   0,  86,  62,  50, VP_FLT_K35        }, {  0,  88,  64,  58 }, 32, 0, FX(10, 22, 30, 48), PAT(7) },
    { "K35 TRIO",  { 64,  12,  16,  28,  62,  74,  68, VP_FLT_K35        }, {  0,  76, 108,  30 }, 42, 1, FX(14, 16, 18, 22), PAT(3) },
    { "MINIMOOG 3-VCO",   { 64,   0,  14,  24,  48,  40,  46, VP_FLT_LAD        }, {  0,  74, 102,  24 }, 48, 1, FX(12, 16,  0,  0), PAT(2) },
    { "OB TRIAD",  { 64,   7,  18,   0,  76,  28,  22, VP_FLT_STATE_MRPH }, { 20,  90, 114,  76 }, 24, 0, FX( 6, 32, 26, 48), PAT(5) },
    { "DIODE 3-VCO",  { 96, -12,   8,   0,  52,  82,  64, VP_FLT_DIODE      }, {  0,  76,  68,  22 }, 50, 1, FX(14, 10, 14,  0), PAT(1) },
    { "SUB PLUS AIR",   { 24,  12,  16,  40,  64,  58,  26, VP_FLT_FORMNT     }, { 24,  92, 116,  78 }, 20, 0, FX( 4, 34, 28, 52), PAT(5) },
    { "FIFTHS BRASS",  { 64,   7,  16,  12,  60,  30,  32, VP_FLT_OBOTA      }, { 16,  82, 108,  44 }, 38, 0, FX( 6, 24, 20, 36), PAT(5) },
    { "WDF 3-OSC",  { 56,  12,  14,   0,  74,  56,  36, VP_FLT_COMB       }, {  0,  82,  58,  46 }, 28, 0, FX( 8, 20, 26, 42), PAT(7) },
    /* Folded standout SUPER & TRIO presets */
    { "SUPER LEAD",{ 72,   0,  32,   0,  96,  24,  34, VP_FLT_OBOTA      }, {  2,  80, 110,  50 }, 16, 1, FX( 0, 20, 40, 45), PAT(4) },
    { "SUPER PAD", { 68,   0,  42,   0,  66,  16,  22, VP_FLT_LP12       }, { 88,  90, 118, 100 }, 12, 0, FX( 0, 50, 25, 80), PAT(5) },
    { "HOOVER SAW",{ 76,  12,  58,  44,  88,  26,  42, VP_FLT_K35        }, {  6,  70, 110,  40 }, 18, 1, FX(24, 40, 20, 30), PAT(1) },
    { "TRIO BASS", { 64, -12,  14,  28,  60,  44,  48, VP_FLT_LAD        }, {  0,  62,  60,  25 }, 40, 1, FX(10,  0, 10, 10), PAT(2) },
    { "ARP LEAD",  { 84,  12,   8,   0,  88,  28,  28, VP_FLT_OBOTA      }, {  0,  60,  90,  30 }, 16, 0, FX( 0,  0, 35, 20), PAT(13)},
    { "RING BELL", { 32,  18,  10,   0,  96,  36,  30, VP_FLT_DIODE      }, {  0,  92,   0,  80 }, 18, 0, FX( 0, 20, 35, 55), PAT(7) },
    /* 42..55 (+14): Minimoog / Model-D & Memorymoog (3-VCO + WDF Ladder) */
    { "MODEL-D BASS",   { 64, -12,  10,  28,  42,  44,  48, VP_FLT_LAD   }, {  0,  70, 102,  22 }, 50, 1, FX(10, 10,  0,  6), PAT(2) },
    { "MODEL-D LEAD",   { 68,   0,  14,  16,  86,  38,  46, VP_FLT_LAD   }, {  2,  76, 116,  36 }, 32, 1, FX(10, 18, 26, 26), PAT(4) },
    { "MODEL-D SUB",    { 48, -12,   8,  52,  36,  34,  54, VP_FLT_LAD   }, {  0,  72, 108,  24 }, 44, 1, FX(12,  8,  0,  6), PAT(8) },
    { "MODEL-D FUNK",   { 92,   0,  12,  24,  44,  62,  52, VP_FLT_LAD   }, {  0,  62,  68,  20 }, 56, 1, FX(10, 14,  8, 12), PAT(2) },
    { "MODEL-D SYNC",   { 64,   7, -38,   0,  88,  42,  44, VP_FLT_LAD   }, {  0,  74, 114,  34 }, 34, 1, FX(12, 18, 24, 24), PAT(4) },
    { "MEMO BRASS",     { 64,   0,  20,  12,  54,  28,  34, VP_FLT_LAD   }, { 14,  82, 112,  44 }, 42, 0, FX( 4, 28, 18, 38), PAT(6) },
    { "MEMO STRINGS",   { 72,   0,  28,  14,  74,  20,  22, VP_FLT_LAD   }, { 30,  94, 118,  84 }, 18, 0, FX( 0, 42, 24, 52), PAT(5) },
    { "MEMO VELVET",    { 42,   0,  24,  18,  62,  26,  28, VP_FLT_LAD   }, { 26,  94, 116,  82 }, 22, 0, FX( 4, 36, 26, 54), PAT(5) },
    { "MEMO POLY",      { 64,   7,  22,  10,  78,  30,  30, VP_FLT_LAD   }, {  4,  84, 108,  54 }, 28, 0, FX( 4, 30, 24, 44), PAT(6) },
    { "MEMO UNISON",    { 66, -12,  26,  32,  60,  46,  56, VP_FLT_LAD   }, {  2,  78, 116,  34 }, 40, 1, FX(12, 24, 18, 24), PAT(4) },
    { "MEMO PLUCK",     { 58,  12,  14,   0,  46,  42,  36, VP_FLT_LAD   }, {  0,  64,  24,  36 }, 46, 0, FX( 6, 22, 26, 38), PAT(3) },
    { "MEMO BELL",      { 20,  19,  10,   0,  92,  58,  38, VP_FLT_LAD   }, {  0,  88,  36,  68 }, 24, 0, FX( 4, 24, 32, 56), PAT(7) },
    { "TAURUS PEDAL 3", { 64, -12,  16,  62,  34,  32,  58, VP_FLT_LAD   }, {  0,  80, 114,  32 }, 42, 1, FX(12, 16,  0, 18), PAT(8) },
    { "LADDER GLIDE 3X",{ 54,   0,  18,  16,  76,  52,  46, VP_FLT_LAD   }, {  4,  78, 114,  40 }, 34, 1, FX( 8, 22, 28, 32), PAT(4) },
    /* 56..63 (+8): Jupiter-8 Inspired (OB-OTA / WDF-LP12 + X-Mod + Sync + PWM) */
    { "JP-8 BRASS",     { 64,   0,  18,   8,  58,  26,  26, VP_FLT_OBOTA }, { 14,  80, 108,  44 }, 40, 0, FX( 4, 32, 18, 38), PAT(6) },
    { "JP-8 STRINGS",   { 96,   0,  22,  16,  80,  18,  18, VP_FLT_LP12  }, { 28,  92, 118,  84 }, 16, 0, FX( 0, 46, 24, 54), PAT(5) },
    { "JP-8 PWM PAD",   {104,   0,  24,  22,  68,  24,  20, VP_FLT_OBOTA }, { 32,  96, 118,  88 }, 20, 0, FX( 0, 44, 28, 58), PAT(5) },
    { "JP-8 XMOD BELL", { 24,  19,   8,   0,  98,  54,  34, VP_FLT_LP12  }, {  0,  90,  42,  70 }, 22, 0, FX( 4, 26, 34, 56), PAT(7) },
    { "JP-8 SYNC LEAD", { 68,  12, -44,   0,  92,  38,  40, VP_FLT_OBOTA }, {  0,  76, 114,  38 }, 32, 1, FX(10, 24, 26, 30), PAT(4) },
    { "JP-8 ARPEGGIO",  { 82,  12,  12,   0,  84,  32,  26, VP_FLT_LP12  }, {  0,  64,  64,  34 }, 34, 0, FX( 4, 24, 32, 36), PAT(13)},
    { "JP-8 DUAL POLY", { 64,   7,  20,  12,  82,  28,  24, VP_FLT_OBOTA }, {  8,  84, 110,  56 }, 28, 0, FX( 4, 34, 24, 46), PAT(6) },
    { "JP-8 BASS",      { 78, -12,  10,  44,  46,  42,  44, VP_FLT_LP12  }, {  0,  68,  88,  22 }, 48, 1, FX( 8, 18,  0,  8), PAT(2) },
    /* 64..66 (+3): v5.31 Rock Synth Pack */
    { "ARENA ROCK LEAD",  { 72,   0,  20,  12,  92,  46,  52, VP_FLT_LAD   }, {  0,  80, 114,  40 }, 38, 1, FX(12, 22, 30, 44), PAT(4) },
    { "PROG MOOG SOLO",   { 66,  -7,  16,  18,  86,  48,  48, VP_FLT_LAD   }, {  0,  82, 116,  38 }, 36, 1, FX(10, 18, 28, 38), PAT(4) },
    { "SYNTH ROCK BRASS", { 68,   7,  22,  14,  76,  34,  38, VP_FLT_OBOTA }, {  8,  82, 110,  42 }, 42, 0, FX( 8, 30, 22, 42), PAT(6) },
    /* 67..68 (+2): v5.34 City Pop Lead & Juno Pad */
    { "TOKYO FUSION LEAD",{ 74,   0,  18,  10,  94,  38,  42, VP_FLT_OBOTA }, {  0,  78, 114,  34 }, 36, 1, FX( 6, 24, 28, 36), PAT(4) },
    { "CITY POP JUNO PAD",{ 60,   0,  28,  16,  72,  16,  22, VP_FLT_LP12  }, { 16,  86, 118,  64 }, 24, 0, FX( 0, 48, 22, 54), PAT(6) },
};

typedef struct {
    uint8_t wdf_drive;
    uint8_t wdf_bias;
    uint8_t drift;
    uint8_t bass_comp;
    uint8_t slope;
    uint8_t vco2_shape;
    uint8_t vco3_shape;
    int8_t  vco3_semi;
    uint8_t vco3_detune;
    uint8_t vco3_level;
    uint8_t noise_level;
    uint8_t xmod;
    uint8_t vco3_mode;
} ul_vapro_ext_preset_t;

#define VP_EXT_DEF { 28, 64, 24, 48, 96, 128, 64, -12, 64, 0, 0, 64, 0 }
static const ul_vapro_ext_preset_t VAPRO_EXT_PRESETS[] = {
    VP_EXT_DEF, VP_EXT_DEF, VP_EXT_DEF, VP_EXT_DEF, VP_EXT_DEF, VP_EXT_DEF,
    VP_EXT_DEF, VP_EXT_DEF, VP_EXT_DEF, VP_EXT_DEF, VP_EXT_DEF, VP_EXT_DEF,
    VP_EXT_DEF, VP_EXT_DEF, VP_EXT_DEF, VP_EXT_DEF, VP_EXT_DEF, VP_EXT_DEF,
    VP_EXT_DEF, VP_EXT_DEF, VP_EXT_DEF, VP_EXT_DEF, VP_EXT_DEF, VP_EXT_DEF,
    { 36, 68, 20, 64,  96, 104,  96, -24, 64,  92,  0,  64, 2 }, /* 24 TRIVCO BS */
    { 24, 64, 24, 48,  96,  72,  84,   3, 68,  96,  0,  64, 0 }, /* 25 TRI CHORD */
    { 34, 64, 18, 56,  96,  84,  80, -12, 64,  98, 32,  64, 1 }, /* 26 SYNC SUB  */
    { 22, 60, 32, 48,  96, 108,  64,   0, 44, 100, 18,  64, 0 }, /* 27 TRI DETUN */
    { 44, 72, 16, 40,  96,  48,   0,  19, 66,  70, 16, 116, 0 }, /* 28 RING WDF  */
    { 48, 58, 26, 52,  96, 100,  24, -12, 60,  84, 36,  42, 0 }, /* 29 K35 TRIO  */
    { 32, 64, 22, 68,  96,  76,  64, -12, 56, 106,  0,  64, 0 }, /* 30 MINI 3X   */
    { 20, 16, 28, 48, 112,  88,  32,  12, 74,  88, 12,  64, 0 }, /* 31 OB TRIAD  */
    { 32, 70, 18, 56,  96,  64, 112, -12, 64,  94,  0,  52, 1 }, /* 32 DIODE 3X  */
    { 24, 64, 24, 48,  84,  16,   0, -24, 64, 104, 68,  64, 2 }, /* 33 SUB+AIR   */
    { 28, 64, 26, 48,  96,  72,  64, -12, 72,  92,  0,  64, 0 }, /* 34 5TH BRAS  */
    { 30, 64, 18, 48,  96, 110,  12,   7, 60,  82, 24,  38, 0 }, /* 35 WDF 3OSC  */
    /* 36..41: Folded SUPER & TRIO Tri-VCO extensions */
    { 34, 64, 28, 48,  96,  92,  76,   0, 88, 104,  0,  64, 0 }, /* 36 SUPER LEAD */
    { 24, 60, 36, 44, 108,  84,  68,  12, 92,  98, 10,  64, 0 }, /* 37 SUPER PAD  */
    { 40, 68, 30, 64,  96, 104,  96, -12,102, 108,  0,  64, 1 }, /* 38 HOOVER SAW */
    { 38, 66, 18, 68,  96,  80,  72, -12, 56, 104,  0,  64, 2 }, /* 39 TRIO BASS  */
    { 26, 64, 20, 48,  96,  40,  48,   0, 68,  90,  0,  64, 0 }, /* 40 ARP LEAD   */
    { 32, 70, 16, 42,  96,  48,  20,  18, 64,  80, 14, 112, 0 }, /* 41 RING BELL  */
    /* 42..55 (+14): Minimoog / Model-D & Memorymoog (3-VCO + WDF Ladder) */
    { 36, 64, 18, 68,  96,  72,  64, -12, 58, 108,  0,  64, 1 }, /* 42 MODEL-D BASS */
    { 34, 66, 22, 60,  96,  64,  80,   0, 74, 102,  0,  64, 0 }, /* 43 MODEL-D LEAD */
    { 40, 68, 16, 72,  96,  52,  96, -24, 64, 112,  0,  64, 2 }, /* 44 MODEL-D SUB */
    { 38, 62, 20, 64,  96,  88,  64, -12, 54, 104, 16,  64, 1 }, /* 45 MODEL-D FUNK */
    { 34, 64, 18, 56,  96,  76,  64, -12, 64,  96,  0,  64, 1 }, /* 46 MODEL-D SYNC */
    { 28, 64, 28, 52,  96,  68,  64,   0, 78,  98,  0,  64, 0 }, /* 47 MEMO BRASS */
    { 22, 60, 34, 48,  96,  92,  84,  12, 86,  96, 12,  64, 0 }, /* 48 MEMO STRINGS */
    { 24, 64, 32, 50,  96,  48,  32, -12, 52,  94, 14,  64, 0 }, /* 49 MEMO VELVET */
    { 26, 64, 26, 48,  96,  76,  64,   7, 72,  96,  0,  64, 0 }, /* 50 MEMO POLY */
    { 42, 68, 24, 64,  96,  78,  96, -12, 82, 108, 18,  64, 1 }, /* 51 MEMO UNISON */
    { 30, 64, 20, 52,  96,  64,  48,  12, 60,  92,  0,  64, 0 }, /* 52 MEMO PLUCK */
    { 32, 70, 18, 44,  96,  32,  16,  19, 64,  78,  8,  38, 0 }, /* 53 MEMO BELL */
    { 40, 66, 20, 70,  96,  64,  96, -24, 58, 110,  0,  64, 2 }, /* 54 TAURUS PEDAL 3 */
    { 34, 64, 24, 56,  96,  56,  64,   0, 48,  98, 10,  50, 0 }, /* 55 LADDER GLIDE 3X */
    /* 56..63 (+8): Jupiter-8 Inspired (OB-OTA / WDF-LP12 + X-Mod + Sync + PWM) */
    { 24, 64, 24, 48, 104,  72,  64,   0, 76,  94,  0,  64, 0 }, /* 56 JP-8 BRASS */
    { 20, 62, 30, 44,  96,  96, 104,  12, 84,  92, 10,  64, 0 }, /* 57 JP-8 STRINGS */
    { 22, 64, 32, 46, 108, 108,  96,   0, 80,  96,  8,  64, 0 }, /* 58 JP-8 PWM PAD */
    { 28, 68, 18, 42,  96,  32,   8,  17, 64,  76, 12, 108, 0 }, /* 59 JP-8 XMOD BELL */
    { 32, 64, 20, 52, 104,  80,  64, -12, 64,  96,  0,  46, 1 }, /* 60 JP-8 SYNC LEAD */
    { 24, 64, 22, 48,  96,  88,  40,  12, 68,  88,  0,  64, 0 }, /* 61 JP-8 ARPEGGIO */
    { 24, 64, 26, 48, 108,  76,  64,   7, 74,  94,  8,  64, 0 }, /* 62 JP-8 DUAL POLY */
    { 32, 66, 18, 60,  96,  92,  96, -12, 60, 102,  0,  64, 1 }, /* 63 JP-8 BASS */
    { 38, 66, 22, 58,  96,  72,  76,   0, 74, 104,  0,  64, 0 }, /* 64 ARENA ROCK LEAD */
    { 36, 64, 18, 64,  96,  64,  80, -12, 62, 106,  0,  64, 1 }, /* 65 PROG MOOG SOLO */
    { 30, 64, 24, 54, 104,  80,  72,   0, 78,  98,  0,  64, 0 }, /* 66 SYNTH ROCK BRASS */
    { 28, 64, 20, 48, 104,  84,  68,   0, 74,  98,  0,  64, 0 }, /* 67 TOKYO FUSION LEAD */
    { 20, 64, 28, 44,  96,  98, 106,   0, 82,  94,  8,  64, 0 }, /* 68 CITY POP JUNO PAD */
};
_Static_assert(NELEM(VAPRO_EXT_PRESETS) == NELEM(VAPRO_PRESETS), "VAPRO_EXT_PRESETS matches VAPRO_PRESETS");
#undef VP_EXT_DEF

static void vapro_apply_preset(uint32_t ti, uint32_t pi)
{
    uint32_t t_idx = ti % NTRK;
    uint32_t p_idx = pi % NELEM(VAPRO_PRESETS);
    ul_vapro_cfg_t *c = &ul_vapro_cfg[t_idx];
    const ul_vapro_ext_preset_t *ex = &VAPRO_EXT_PRESETS[p_idx];
    uint8_t prev_sub = c->sub_pg;

    c->flt_model   = (uint8_t)((uint8_t)VAPRO_PRESETS[p_idx].e[7] % VP_FLT_N);
    c->wdf_drive   = ex->wdf_drive;
    c->wdf_bias    = ex->wdf_bias;
    c->drift       = ex->drift;
    c->bass_comp   = ex->bass_comp;
    c->slope       = ex->slope;
    c->sub_pg      = prev_sub & 3u;
    c->inited      = 1u;
    c->vco2_shape  = ex->vco2_shape;
    c->vco3_shape  = ex->vco3_shape;
    c->vco3_semi   = ex->vco3_semi;
    c->vco3_detune = ex->vco3_detune;
    c->vco3_level  = ex->vco3_level;
    c->noise_level = ex->noise_level;
    c->xmod        = ex->xmod;
    c->vco3_mode   = ex->vco3_mode;
    vp_rt[t_idx].last_pe7 = (int16_t)c->flt_model;
    vp_rt[t_idx].synced = 1u;
    ul_vapro_dirty = 1u;
}

static const engine_t ENG_VAPRO = {
    .name       = "VA PRO",
    .page_title = { "VAPRO OSC", "WDF VCF" },
    .edit = {
        { "SHAPE",  F_PCT,    0, 127,          64, 0,             0 },
        { "OSC2",   F_SEMI, -24,  24,           0, 0,             0 },
        { "DET/SY", F_BIPCT,-64,  63,           8, 0,             0 },
        { "SUB/NZ", F_BIPCT,-64,  63,           0, 0,             0 },
        { "CUT",    F_CUTOFF, 0, 127,          96, 0,             0 },
        { "RES",    F_PCT,    0, 127,          20, 0,             0 },
        { "DRIVE",  F_PCT,    0, 127,          24, 0,             0 },
        { "MODEL",  F_ENUM,   0, VP_FLT_N - 1,  0, N_VAPRO_MODEL, 0 },
    },
    .presets  = VAPRO_PRESETS,
    .npresets = NELEM(VAPRO_PRESETS),
    .knob     = { P_E4, P_E5, P_E6, P_E0 },
    .poly     = 16u,
    .keep     = 0u,
    .note_on  = vapro_note_on,
    .render   = vapro_render,
};

#endif /* UNLEASHED_ENG_VAPRO_PRESETS_DONE */
