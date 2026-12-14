/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #10 DRUM — Afro-Peruvian Physical-Acoustic Percussion Kit (AFRO-PERU / AFROPR)
 *   Clean-room float32 physical modeling for all 8 percussion lanes:
 *     0: Cajon Grave/Bass        (wooden faceplate + rear sound-hole Helmholtz resonator)
 *     1: Cajon Agudo/Slap+Bordon (upper tapa slap + nonlinear bordon snare-wire buzz)
 *     2: Quijada Golpe           (dry jawbone cavity + stochastic PhISEM loose-teeth rattle)
 *     3: Quijada Raspado         (jawbone modal body + serrated PhISEM tooth scrape train)
 *     4: Cajita Afroperuana      (hinged wooden box double-snap + hollow box modal body)
 *     5: Checo/Conga Grave       (large hollow calabash gourd bass resonance + shell modes)
 *     6: Campana/Cencerro        (hand-hammered iron cowbell inharmonic modal quartet)
 *     7: Palmas/Zapateo          (wooden floor heel/toe zapateo + multi-tap palmas burst)
 *
 *   Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded.
 */
#ifndef UNLEASHED_DRUM_AFROPERU_C
#define UNLEASHED_DRUM_AFROPERU_C

#include "dsp_float.h"

#define AFRO_NLANES 8u
#define AFRO_NMODES 4u

typedef struct {
    uint8_t  lane;
    uint8_t  scrape_left;
    uint16_t scrape_cd;
    uint32_t rng;
    float    vel01;
    float    tune_mul;
    float    tone01;
    float    dec01;
    float    snap01;
    float    env_body;
    float    env_noise;
    float    env_rattle;
    float    pitch_drop;
    float    ph0;
    float    m_s1[AFRO_NMODES];
    float    m_s2[AFRO_NMODES];
    float    bp_s1;
    float    bp_s2;
    float    adaa_x1;
    float    adaa_F1;
} drum_afro_lane_t;

static inline float afro_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float afro_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float afro_rng_uni(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x41465230u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return (float)(x & 0xFFFFu) * (1.0f / 32768.0f) - 1.0f;
}

/* Base modal frequencies (Hz) for the 8 Afro-Peruvian percussion lanes */
static const float AFRO_MODES_HZ[AFRO_NLANES][AFRO_NMODES] = {
    /* 0 Cajon Grave  */ {  84.0f,  172.0f,  295.0f,  510.0f },
    /* 1 Cajon Bordon */ { 195.0f,  355.0f,  615.0f, 1080.0f },
    /* 2 Quijada Glp  */ { 420.0f,  745.0f, 1240.0f, 2080.0f },
    /* 3 Quijada Rsp  */ { 460.0f,  830.0f, 1390.0f, 2320.0f },
    /* 4 Cajita       */ { 485.0f,  890.0f, 1460.0f, 2390.0f },
    /* 5 Checo Grave  */ {  96.0f,  188.0f,  318.0f,  540.0f },
    /* 6 Campana      */ { 545.0f,  842.0f, 1290.0f, 1965.0f },
    /* 7 Palmas/Zapat */ { 235.0f,  465.0f,  910.0f, 1680.0f }
};

static const float AFRO_DECAY_S[AFRO_NLANES] = {
    0.26f, /* 0 Cajon Grave */
    0.22f, /* 1 Cajon Bordon */
    0.24f, /* 2 Quijada Golpe */
    0.25f, /* 3 Quijada Raspado */
    0.18f, /* 4 Cajita */
    0.30f, /* 5 Checo Grave */
    0.34f, /* 6 Campana */
    0.16f  /* 7 Palmas/Zapateo */
};

static void drum_afro_note_on(drum_afro_lane_t *st, uint32_t lane, uint32_t note, uint32_t vel,
                              const int16_t *p, int32_t lane_tune_st, int32_t lane_dec)
{
    uint32_t k;
    float semi = (float)((int32_t)p[P_E1] - 64) * (12.0f / 64.0f) + (float)lane_tune_st;
    /* Subtle GM pitch spread for multi-note tom/conga/bell keys */
    if (lane == 5u && note >= 41u && note <= 66u)
        semi += (float)((int32_t)note - 45) * 0.45f;
    else if (lane == 6u && note >= 37u && note <= 77u)
        semi += (float)((int32_t)note - 56) * 0.25f;

    st->lane = (uint8_t)(lane & 7u);
    if (st->rng == 0u)
        st->rng = 0x41465230u ^ (lane * 2654435761u) ^ (note * 2246822519u);

    st->vel01    = afro_clampf((float)vel * (1.0f / 127.0f), 0.12f, 1.0f);
    st->tune_mul = fm_exp2f(afro_clampf(semi, -18.0f, 18.0f) * (1.0f / 12.0f));
    st->tone01   = afro_clampf((float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    st->dec01    = afro_clampf(((float)clamp(p[P_E3], 0, 127) + (float)lane_dec) * (1.0f / 127.0f), 0.05f, 1.45f);
    st->snap01   = afro_clampf((float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);

    st->env_body   = 1.0f;
    st->env_noise  = 1.0f;
    st->env_rattle = (st->lane == 1u || st->lane == 2u || st->lane == 3u) ? 1.0f : 0.0f;
    st->pitch_drop = (st->lane == 0u || st->lane == 5u || st->lane == 7u) ? 1.0f : 0.0f;
    st->ph0        = 0.0f;

    if (st->lane == 3u) {
        /* Quijada Raspado: 10..15 discrete tooth scrape micro-impulses */
        st->scrape_left = (uint16_t)(9u + (uint32_t)(st->dec01 * 4.0f));
        st->scrape_cd = 1u;
    } else if (st->lane == 4u) {
        /* Cajita: double wooden lid snap (initial + 10ms bounce) */
        st->scrape_left = 1u;
        st->scrape_cd = (uint16_t)((float)FS * 0.011f);
    } else if (st->lane == 7u) {
        /* Palmas / Zapateo: 3 staggered heel/palm micro-claps within ~26ms */
        st->scrape_left = 3u;
        st->scrape_cd = (uint16_t)((float)FS * 0.008f);
    } else {
        st->scrape_left = 0u;
        st->scrape_cd = 0u;
    }

    /* Reset only extreme residual energy so rapid retriggers stay click-free */
    for (k = 0u; k < AFRO_NMODES; k++) {
        st->m_s1[k] *= 0.25f;
        st->m_s2[k] *= 0.25f;
    }
    st->bp_s1 *= 0.25f;
    st->bp_s2 *= 0.25f;
}

static int drum_afro_render(drum_afro_lane_t *st, int32_t *y, uint32_t n)
{
    uint32_t ln = st->lane & 7u;
    float fs = (float)FS;
    float inv_fs = 1.0f / fs;
    float dec_scale = 0.50f + 1.15f * st->dec01;
    float base_tau = AFRO_DECAY_S[ln] * dec_scale;

    float exc_dec  = fm_expf(-inv_fs / 0.0065f);
    float drop_dec = fm_expf(-inv_fs / 0.028f);
    float nz_dec   = fm_expf(-inv_fs / (ln == 1u ? (0.045f + 0.085f * st->dec01) : 0.022f));
    float rat_dec  = fm_expf(-inv_fs / (0.085f + 0.130f * st->dec01));

    float mg[AFRO_NMODES], ma1[AFRO_NMODES], mw[AFRO_NMODES];
    uint32_t k, i;

    for (k = 0u; k < AFRO_NMODES; k++) {
        float f_hz = AFRO_MODES_HZ[ln][k] * st->tune_mul;
        float dt = afro_clampf(f_hz * inv_fs, 0.0005f, 0.43f);
        float tau_k = base_tau / (1.0f + 0.55f * (float)k);
        float r_q = afro_clampf(1.0f / (FM_PI * dt * fs * tau_k), 0.0012f, 0.22f);
        mg[k]  = fm_tanf(FM_PI * dt);
        ma1[k] = 1.0f / (1.0f + mg[k] * (mg[k] + r_q));

        /* TONE tilts upper/lower modal balance */
        float tilt = (k == 0u) ? (1.15f - 0.30f * st->tone01)
                               : (0.45f + 0.85f * st->tone01) / (1.0f + 0.42f * (float)k);
        if (ln == 0u && k == 0u) tilt *= 1.35f; /* Strong Cajon Helmholtz grave */
        if (ln == 5u && k == 0u) tilt *= 1.30f; /* Strong Checo gourd fundamental */
        mw[k] = tilt;
    }

    /* Auxiliary HF bandpass for bordon wires (lane 1), teeth rattle (lanes 2/3), or palmas/cajita snap */
    float bp_hz = (ln == 1u) ? (2700.0f + 1500.0f * st->tone01)
                : (ln == 2u || ln == 3u) ? (1850.0f + 1200.0f * st->tone01)
                : (ln == 7u) ? (1450.0f + 950.0f * st->tone01)
                : (2200.0f + 1000.0f * st->tone01);
    float gb = fm_tanf(FM_PI * afro_clampf(bp_hz * inv_fs, 0.005f, 0.35f));
    float rb = (ln == 6u) ? 0.30f : 0.42f;
    float a1b = 1.0f / (1.0f + gb * (gb + rb));

    /* Output gain calibrated to match drum_render Q15-ish scale (peak ~16000-21000) */
    float gain_out = 21500.0f * st->vel01;
    if (ln == 0u || ln == 5u)
        gain_out = 23500.0f * st->vel01;

    float max_abs = 0.0f;

    for (i = 0u; i < n; i++) {
        float n_rnd = afro_rng_uni(&st->rng);
        float click_imp = st->env_body * (0.60f + 0.70f * st->snap01) * (0.65f + 0.35f * n_rnd);
        st->env_body *= exc_dec;

        /* Multi-impulse bursts for Raspado (lane 3), Cajita lid bounce (lane 4), and Palmas (lane 7) */
        float burst_imp = 0.0f;
        if (st->scrape_left > 0u) {
            if (st->scrape_cd > 0u) {
                st->scrape_cd--;
            } else {
                burst_imp = (0.55f + 0.55f * st->snap01) * (n_rnd >= 0.0f ? 1.0f : -0.85f);
                st->scrape_left--;
                if (ln == 3u) {
                    int32_t j = (int32_t)(n_rnd * 90.0f);
                    st->scrape_cd = (uint16_t)afro_clampf(480.0f + (float)j, 240.0f, 820.0f);
                } else if (ln == 7u) {
                    int32_t j = (int32_t)(n_rnd * 60.0f);
                    st->scrape_cd = (uint16_t)afro_clampf(340.0f + (float)j, 180.0f, 520.0f);
                }
            }
        }

        /* Stochastic PhISEM teeth clatter for Quijada Golpe (lane 2) & Raspado (lane 3) */
        if ((ln == 2u || ln == 3u) && st->env_rattle > 0.005f) {
            float u = 0.5f * (afro_rng_uni(&st->rng) + 1.0f);
            float prob = (0.015f + 0.035f * st->snap01) * st->env_rattle;
            if (u < prob)
                burst_imp += (0.45f + 0.50f * st->snap01) * st->env_rattle * (n_rnd >= 0.0f ? 1.0f : -0.9f);
            st->env_rattle *= rat_dec;
        }

        /* Low-end pitched palm/gourd body oscillator for Cajon Grave (0), Checo (5), Zapateo thump (7) */
        float body_osc = 0.0f;
        if (ln == 0u || ln == 5u || ln == 7u) {
            float f_body = AFRO_MODES_HZ[ln][0] * st->tune_mul * (1.0f + 0.65f * st->pitch_drop);
            st->ph0 += afro_clampf(f_body * inv_fs, 0.0005f, 0.15f);
            if (st->ph0 >= 1.0f) st->ph0 -= 1.0f;
            float env_b = st->env_noise;
            body_osc = fm_sin_turns(st->ph0) * (0.55f * env_b + 0.45f * st->pitch_drop);
        }
        st->pitch_drop *= drop_dec;
        st->env_noise  *= nz_dec;

        float exc_tot = click_imp * 0.90f + burst_imp * 0.75f;
        float mod_sum = 0.0f;
        for (k = 0u; k < AFRO_NMODES; k++) {
            float v3 = exc_tot * mw[k] - st->m_s2[k];
            float v1 = ma1[k] * st->m_s1[k] + mg[k] * ma1[k] * v3;
            float v2 = st->m_s2[k] + mg[k] * v1;
            st->m_s1[k] = afro_clampf(2.0f * v1 - st->m_s1[k], -4.0f, 4.0f);
            st->m_s2[k] = afro_clampf(2.0f * v2 - st->m_s2[k], -4.0f, 4.0f);
            mod_sum += v1;
        }

        /* Auxiliary bandpass for Bordon wire rattle, Quijada teeth clatter, or Palmas air snap */
        float bp_drv = 0.0f;
        if (ln == 1u) {
            float p_vel = fm_fabsf(mod_sum) + 0.40f * st->env_rattle;
            if (p_vel > 0.02f)
                bp_drv = (p_vel - 0.02f) * n_rnd * (0.45f + 0.95f * st->snap01);
            st->env_rattle *= rat_dec;
        } else if (ln == 2u || ln == 3u) {
            bp_drv = burst_imp * 1.45f + click_imp * 0.45f;
        } else if (ln == 7u) {
            bp_drv = (st->env_noise * 0.45f + burst_imp) * n_rnd;
        } else {
            bp_drv = click_imp * (0.35f * st->snap01);
        }

        float bv3 = bp_drv - st->bp_s2;
        float bv1 = a1b * st->bp_s1 + gb * a1b * bv3;
        float bv2 = st->bp_s2 + gb * bv1;
        st->bp_s1 = afro_clampf(2.0f * bv1 - st->bp_s1, -4.0f, 4.0f);
        st->bp_s2 = afro_clampf(2.0f * bv2 - st->bp_s2, -4.0f, 4.0f);

        float raw = mod_sum * 0.72f + body_osc * (ln == 7u ? 0.25f : 0.48f) + bv1 * 0.65f;
        float sat = fm_tanh_adaa1(raw * 1.15f, &st->adaa_x1, &st->adaa_F1);
        float ab = fm_fabsf(sat);
        if (ab > max_abs) max_abs = ab;
        y[i] = (int32_t)(sat * gain_out);
    }

    for (k = 0u; k < AFRO_NMODES; k++) {
        st->m_s1[k] = afro_flushf(st->m_s1[k]);
        st->m_s2[k] = afro_flushf(st->m_s2[k]);
    }
    st->bp_s1 = afro_flushf(st->bp_s1);
    st->bp_s2 = afro_flushf(st->bp_s2);

    float energy = max_abs + st->env_body + st->env_rattle + st->pitch_drop + (float)st->scrape_left;
    for (k = 0u; k < AFRO_NMODES; k++)
        energy += fm_fabsf(st->m_s1[k]) + fm_fabsf(st->m_s2[k]);
    return energy > 1e-4f ? 1 : 0;
}

#endif /* UNLEASHED_DRUM_AFROPERU_C */
