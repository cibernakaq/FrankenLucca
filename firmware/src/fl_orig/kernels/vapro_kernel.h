/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance oscillator & output-stage kernel: #56 VA PRO
 *   - 3 PolyBLEP / PolyBLAMP analog VCOs (TRI -> SAW -> PULSE + PWM, Hard-Sync,
 *     VCO3 linear FM & Ring Mod)
 *   - Sub-oscillator (-1 oct TRI->SQR) + Paul Kellet 3-pole Pink/White noise
 *   - Per-voice thermal pitch & filter drift random walk
 *   - 2x HIIR elliptic halfband oversampling, cubic ADAA2 soft-clipper,
 *     DC blocker, and RMS-tracking AGC helpers
 *   - Zero dependency on core.h, dsp_float.h, or any GPL shell; zero mutable globals. */
#ifndef FL_ORIG_VAPRO_KERNEL_H
#define FL_ORIG_VAPRO_KERNEL_H

#include "../fl_orig_dsp.h"
#include "../fl_orig_wdf.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_VAPRO_FLT_N 8u

typedef struct {
    uint32_t      ph1, ph2, ph3, sub_ph;
    uint32_t      rng;
    float         pink_b0, pink_b1, pink_b2;
    float         drift_pit1, drift_pit2, drift_pit3, drift_cut;
    float         sync_next_blep;
    float         rms_sq;
    float         agc_g;
    float         agc_tgt;
    float         dc_x, dc_y;
    flm_adaa2_t   adaa_out;
    flm_hiir_2x_t hiir_up;
    flm_hiir_2x_t hiir_dn;
} fl_vapro_osc_state_t;

typedef struct {
    uint32_t inc1, inc2, inc3, sub_inc;
    float    dt1, dt2, dt3, dts;
    float    shp01, pw;
    float    shp2_01, pw2;
    float    shp3_01, pw3;
    float    v1_w, v2_w, v3_w, tri_norm;
    float    fm_amt, rm_amt;
    float    sub_lvl, sub_sq, nz_lvl;
    uint8_t  sync_on;
    uint8_t  vco3_active;
    uint8_t  seed_res;
    uint8_t  pad_;
} fl_vapro_osc_params_t;

static inline uint32_t fl_vapro_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x6D2B79F5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float fl_vapro_polyblep(float p, float dt)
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
static inline float fl_vapro_tri_blamp(float p, float dt)
{
    return flm_tri_blamp(p, dt);
}

static inline float fl_vapro_saw_blep(float p, float dt)
{
    return (2.0f * p - 1.0f) - fl_vapro_polyblep(p, dt);
}

static inline float fl_vapro_pulse_blep(float p, float dt, float pw)
{
    float s = (p < pw) ? 1.0f : -1.0f;
    float p2 = p - pw;
    if (p2 < 0.0f) p2 += 1.0f;
    s += fl_vapro_polyblep(p, dt);
    s -= fl_vapro_polyblep(p2, dt);
    return s;
}

/* Continuous analog VCO morph: 0..0.5 TRI->SAW, 0.5..1.0 SAW->PULSE with PWM */
static inline float fl_vapro_eval_vco(float p, float dt, float shp01, float pw)
{
    if (shp01 <= 0.5f) {
        float t = shp01 * 2.0f;
        float tri = fl_vapro_tri_blamp(p, dt);
        if (t <= 0.002f) return tri;
        float saw = fl_vapro_saw_blep(p, dt);
        return tri + t * (saw - tri);
    } else {
        float u = (shp01 - 0.5f) * 2.0f;
        float mix_p = fl_vp_clampf(u * 2.5f, 0.0f, 1.0f);
        float pulse = fl_vapro_pulse_blep(p, dt, pw);
        if (mix_p >= 0.998f) return pulse;
        float saw = fl_vapro_saw_blep(p, dt);
        return saw + mix_p * (pulse - saw);
    }
}

static inline float fl_vapro_model_gain(uint8_t model)
{
    static const float FL_VP_MDL_GAIN[FL_VAPRO_FLT_N] = {
        1.15f, 1.60f, 1.00f, 1.35f, 1.32f, 1.45f, 1.68f, 1.45f
    };
    return FL_VP_MDL_GAIN[model % FL_VAPRO_FLT_N];
}

static inline void fl_vapro_osc_init(fl_vapro_osc_state_t *st, uint32_t ph0, uint32_t seed)
{
    memset(st, 0, sizeof *st);
    st->ph1    = ph0;
    st->ph2    = ph0 + 0x40000000u; /* 90 deg analog offset prevents comb dip at unison */
    st->ph3    = ph0 + 0x80000000u; /* 180 deg offset for Tri-VCO phase spread */
    st->sub_ph = ph0 >> 1;
    st->rng    = seed ? seed : 0x12345679u;
    st->rms_sq  = 0.045f;
    st->agc_g   = 1.65f;
    st->agc_tgt = 1.65f;
    flm_adaa2_init(&st->adaa_out);
    flm_hiir_2x_init(&st->hiir_up);
    flm_hiir_2x_init(&st->hiir_dn);
}

/* Per-voice thermal pitch & filter drift (0 when drift_u == 0) */
static inline void fl_vapro_update_drift(fl_vapro_osc_state_t *st, uint8_t drift_u, int vco3_active,
                                         int32_t *d_fine1, int32_t *d_fine2, int32_t *d_fine3,
                                         int32_t *d_cut)
{
    if (drift_u > 0u) {
        float da = (float)drift_u * (1.0f / 127.0f);
        float r1 = ((int32_t)(fl_vapro_rng(&st->rng) >> 16) - 32768) * (1.0f / 32768.0f);
        float r2 = ((int32_t)(fl_vapro_rng(&st->rng) >> 16) - 32768) * (1.0f / 32768.0f);
        float r3 = ((int32_t)(fl_vapro_rng(&st->rng) >> 16) - 32768) * (1.0f / 32768.0f);
        st->drift_pit1 = fl_vp_clampf(st->drift_pit1 * 0.996f + r1 * 0.036f, -1.0f, 1.0f);
        st->drift_pit2 = fl_vp_clampf(st->drift_pit2 * 0.996f + r2 * 0.036f, -1.0f, 1.0f);
        st->drift_cut  = fl_vp_clampf(st->drift_cut  * 0.997f + r3 * 0.030f, -1.0f, 1.0f);
        /* Up to +-10 cents independent thermal drift per VCO, +-2.5 units filter drift */
        *d_fine1 = (int32_t)(st->drift_pit1 * da * 24.0f);
        *d_fine2 = (int32_t)(st->drift_pit2 * da * 24.0f);
        *d_cut   = (int32_t)(st->drift_cut  * da * 640.0f);
        if (vco3_active) {
            float r4 = ((int32_t)(fl_vapro_rng(&st->rng) >> 16) - 32768) * (1.0f / 32768.0f);
            st->drift_pit3 = fl_vp_clampf(st->drift_pit3 * 0.996f + r4 * 0.036f, -1.0f, 1.0f);
            *d_fine3 = (int32_t)(st->drift_pit3 * da * 24.0f);
        } else {
            st->drift_pit3 = 0.0f;
            *d_fine3 = 0;
        }
    } else {
        st->drift_pit1 = st->drift_pit2 = st->drift_pit3 = st->drift_cut = 0.0f;
        *d_fine1 = *d_fine2 = *d_fine3 = *d_cut = 0;
    }
}

/* Single-sample Tri-VCO + Hard-Sync + X-Mod FM/RM + Sub + Pink/White Noise generator */
static inline float fl_vapro_osc_tick(fl_vapro_osc_state_t *st, const fl_vapro_osc_params_t *p,
                                      float *vco3_out)
{
    uint32_t ph1_cur = st->ph1;
    uint32_t ph2_cur = st->ph2;
    float p1 = (float)ph1_cur * (1.0f / 4294967296.0f);
    float p2 = (float)ph2_cur * (1.0f / 4294967296.0f);

    float vco3 = 0.0f;
    if (p->vco3_active) {
        float p3 = (float)st->ph3 * (1.0f / 4294967296.0f);
        vco3 = fl_vapro_eval_vco(p3, p->dt3, p->shp3_01, p->pw3);
        st->ph3 += p->inc3;
    }

    float p1_eff = p1;
    if (p->fm_amt > 0.0f) {
        p1_eff += vco3 * (p->fm_amt * 0.42f);
        if (p1_eff < 0.0f) p1_eff += 1.0f;
        if (p1_eff >= 1.0f) p1_eff -= 1.0f;
    }
    float vco1 = fl_vapro_eval_vco(p1_eff, p->dt1, p->shp01, p->pw);
    if (p->rm_amt > 0.0f)
        vco1 = vco1 + p->rm_amt * (vco1 * vco3 - vco1);

    float vco2;
    if (p->sync_on) {
        /* Hard-synced VCO2 with sub-sample PolyBLEP restart correction */
        vco2 = fl_vapro_eval_vco(p2, p->dt2, p->shp2_01, p->pw2) + st->sync_next_blep;
        st->sync_next_blep = 0.0f;
    } else {
        vco2 = fl_vapro_eval_vco(p2, p->dt2, p->shp2_01, p->pw2);
    }

    uint32_t ph1_next = ph1_cur + p->inc1;
    uint32_t ph2_next = ph2_cur + p->inc2;

    if (p->sync_on && ph1_next < ph1_cur) {
        /* Master VCO1 wrapped: reset slave VCO2 at exact fractional offset (2-pt PolyBLEP) */
        float frac = (float)ph1_next / (float)(p->inc1 ? p->inc1 : 1u);
        float remain = 1.0f - frac;
        uint32_t ph2_at = ph2_cur + (uint32_t)(remain * (float)p->inc2);
        float v_before = fl_vapro_eval_vco((float)ph2_at * (1.0f / 4294967296.0f), 0.0f, p->shp2_01, p->pw2);
        float v_after  = fl_vapro_eval_vco(0.0f, 0.0f, p->shp2_01, p->pw2);
        float jump = (v_after - v_before) * 0.5f;
        vco2 += jump * flm_blep_before(-remain);
        st->sync_next_blep = jump * flm_blep_after(frac);
        ph2_next = (uint32_t)(frac * (float)p->inc2);
    }

    st->ph1 = ph1_next;
    st->ph2 = ph2_next;

    float sig = (p->v1_w * vco1 + p->v2_w * vco2 + p->v3_w * vco3) * p->tri_norm;

    if (p->sub_lvl > 0.001f) {
        float ps = (float)st->sub_ph * (1.0f / 4294967296.0f);
        float st_tri = fl_vapro_tri_blamp(ps, p->dts);
        float sq = (p->sub_sq > 0.001f) ? fl_vapro_pulse_blep(ps, p->dts, 0.5f) : st_tri;
        sig += p->sub_lvl * (st_tri + p->sub_sq * (sq - st_tri));
        st->sub_ph += p->sub_inc;
    }

    if (p->nz_lvl > 0.001f || p->seed_res) {
        float wn = ((int32_t)(fl_vapro_rng(&st->rng) >> 16) - 32768) * (1.0f / 32768.0f);
        if (p->nz_lvl > 0.001f) {
            /* Paul Kellet 3-pole Pink + White analog noise */
            st->pink_b0 = 0.99765f * st->pink_b0 + wn * 0.0990460f;
            st->pink_b1 = 0.96300f * st->pink_b1 + wn * 0.2965164f;
            st->pink_b2 = 0.57000f * st->pink_b2 + wn * 1.0526913f;
            float pink = (st->pink_b0 + st->pink_b1 + st->pink_b2 + wn * 0.1848f) * 0.22f;
            sig += p->nz_lvl * (pink * 0.72f + wn * 0.28f);
        }
        if (p->seed_res)
            sig += wn * 1.5e-4f;
    }

    if (vco3_out)
        *vco3_out = vco3;
    return sig;
}

/* Bipolar audio-rate VCO3 -> filter cutoff coefficient modulation */
static inline float fl_vapro_g_xmod(float g, float vco3, float xmod_u, float v3_w)
{
    float g_xmod = g;
    float xm_f = (xmod_u - 64.0f) * (1.0f / 63.0f);
    if (xm_f < -1.0f) xm_f = -1.0f; else if (xm_f > 1.0f) xm_f = 1.0f;
    if (v3_w > 0.01f && (xm_f > 0.01f || xm_f < -0.01f))
        g_xmod = fl_vp_clampf(g_xmod * (1.0f + 0.35f * vco3 * xm_f), 0.0005f, 1.85f);
    return fl_vp_clampf(g_xmod, 0.0005f, 3.5f);
}

/* 2x elliptic polyphase HIIR upsampler wrapper */
static inline void fl_vapro_hiir_up(fl_vapro_osc_state_t *st, float x, float *u0, float *u1)
{
    flm_hiir_2x_up(&st->hiir_up, x, u0, u1);
}

/* 2x cubic ADAA2 soft-clipper + HIIR halfband decimator + DC blocker */
static inline float fl_vapro_out_tick(fl_vapro_osc_state_t *st, float f0, float f1,
                                      float agc, float *dc_x, float *dc_y)
{
    float u0 = flm_softclip_adaa2(f0 * agc, &st->adaa_out);
    float u1 = flm_softclip_adaa2(f1 * agc, &st->adaa_out);
    float y_sat = flm_hiir_2x_down(&st->hiir_dn, u0, u1);
    float dc = y_sat - *dc_x + 0.9965f * *dc_y;
    *dc_x = y_sat;
    *dc_y = dc;
    return fl_vp_clampf(dc, -1.05f, 1.05f);
}

/* Per-block RMS-tracking AGC target update */
static inline void fl_vapro_agc_update(fl_vapro_osc_state_t *st, float blk_sq, float inv_n, float agc)
{
    float blk_ms = blk_sq * inv_n;
    if (!(blk_ms >= 0.0f && blk_ms <= 64.0f)) blk_ms = 0.045f;
    st->rms_sq = fl_vp_flushf(st->rms_sq + 0.10f * (blk_ms - st->rms_sq));
    float rms_est = flm_sqrtf(st->rms_sq + 1e-6f);
    float tgt = 0.365f / (rms_est > 0.04f ? rms_est : 0.04f);
    st->agc_tgt = fl_vp_clampf(tgt, 1.00f, 5.40f);
    st->agc_g = fl_vp_flushf(agc);
}

/* End-of-block denormal flushing for oscillator, pink noise, sync BLEP & DC state */
static inline void fl_vapro_osc_flush(fl_vapro_osc_state_t *st, float dc_x, float dc_y)
{
    st->dc_x = fl_vp_flushf(dc_x);
    st->dc_y = fl_vp_flushf(dc_y);
    st->pink_b0 = fl_vp_flushf(st->pink_b0);
    st->pink_b1 = fl_vp_flushf(st->pink_b1);
    st->pink_b2 = fl_vp_flushf(st->pink_b2);
    st->sync_next_blep = fl_vp_flushf(st->sync_next_blep);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_VAPRO_KERNEL_H */
