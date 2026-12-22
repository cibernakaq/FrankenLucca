/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #73 TEXTURA (ENG_TEXTURA, ENGI_TEXTURA = 73u) — Clean-Room Procedural Biome,
 * Nature & Foley Soundscape Engine:
 *   - 8 Selectable Biomes (P_E0):
 *       0: RAIN   — Gentle mist, tropical downpour, roof drizzle, harmonic rainpad
 *       1: STORM  — Monsoon thunder, distant squalls, volcanic rumble, tempest choir
 *       2: WIND   — Pine canopy, desert sandstorm, icy aurora wind, alpine howl
 *       3: FIRE   — Cozy hearth, raging wildfire, ember drone, sparks & ash
 *       4: STREAM — Mountain brook, cave drops, crystal creek, glacial melt
 *       5: OCEAN  — Pacific surf, deep undertow, tidal shimmer, rocky cove
 *       6: FOREST — Night jungle, bamboo wind chime, leafy canopy, moss sanctuary
 *       7: URBAN  — Subway drizzle, ventilation hum, neon rainpad, frosted glass
 *   - 3-Layer Stereo Procedural DSP:
 *       Layer 1: Continuous Bed — Kellet pink noise + Brownian sub-rumble +
 *                2-octave Perlin/fBm turbulence + dual ZDF SVF air-shear sweeps +
 *                TONE_TRACK pitched sub-drone & 4-partial harmonic halo (0%->100%)
 *       Layer 2: Stochastic Poisson / Velvet Micro-Events — 6-slot polyphonic
 *                event pool (chirped water bubbles, fire crackles, twig/gravel snaps,
 *                leaf/tin impulses, thunder/wave thumps, bamboo/ice chimes) with
 *                exact exponential Poisson inter-arrival (DENS) & stereo pan (SPREAD)
 *       Layer 3: Resonant Canopy / Space Modal Filterbank — 6 tunable ZDF SVF
 *                bandpass resonators with biome-specific & pitch-tracked modes (RESO)
 *   - Direct float32 stereo render (textura_render_f32 for ENG_RENDER_F32) plus
 *     int32/int16 fallback wrapper (textura_render via ul_voice_side_ptr())
 *   - 44 curated factory presets calibrated in the 0.12-0.24 RMS pocket
 *
 * Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 * sizeof(textura_part_t) <= 34816u.
 */
#ifndef UNLEASHED_ENG_TEXTURA_C
#define UNLEASHED_ENG_TEXTURA_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"

#ifndef ENGI_TEXTURA
#define ENGI_TEXTURA 73u
#endif

#define TEXTURA_POLY       16u
#define TX_EV_SLOTS         6u
#define TX_MODES            6u
#define N_TEXTURA_PRESETS  44u

enum {
    TX_BIOME_RAIN = 0,
    TX_BIOME_STORM,
    TX_BIOME_WIND,
    TX_BIOME_FIRE,
    TX_BIOME_STREAM,
    TX_BIOME_OCEAN,
    TX_BIOME_FOREST,
    TX_BIOME_URBAN,
    TX_BIOME_N
};

static const char *const TEXTURA_BIOME_NAMES[TX_BIOME_N] = {
    "RAIN", "STORM", "WIND", "FIRE", "STREAM", "OCEAN", "FOREST", "URBAN"
};

enum {
    TX_EV_NONE = 0,
    TX_EV_BUBBLE,
    TX_EV_CRACKLE,
    TX_EV_SNAP,
    TX_EV_LEAF_TIN,
    TX_EV_THUMP,
    TX_EV_CHIME,
    TX_EV_GUST,
    TX_EV_FOAM,
    TX_EV_HUM,
    TX_EV_SHIMMER,
    TX_EV_DROPLET
};

typedef struct {
    float    ph;
    float    inc;
    float    dinc;
    float    env;
    float    att;
    float    dec;
    float    bp_s1;
    float    bp_s2;
    float    pan_l;
    float    pan_r;
    float    amp;
    uint8_t  type;
    uint8_t  rsv[3];
} textura_ev_t;

typedef struct {
    uint32_t        rng_l;
    uint32_t        rng_r;
    float           pk_l[3];
    float           pk_r[3];
    float           perlin_ph[3];
    float           perlin_g0[3];
    float           perlin_g1[3];
    float           perlin_r_ph[2];
    float           perlin_r_g0[2];
    float           perlin_r_g1[2];
    float           brown_l;
    float           brown_r;
    float           swell_ph;
    float           wind_ph;
    float           shear1_s1_l, shear1_s2_l, shear1_s1_r, shear1_s2_r;
    float           shear2_s1_l, shear2_s2_l, shear2_s1_r, shear2_s2_r;
    float           sub_lp_l, sub_lp_r;
    float           halo_ph[4];
    float           velvet_cnt;
    float           velvet_hold_l;
    float           velvet_hold_r;
    float           ev_timer;
    textura_ev_t    ev[TX_EV_SLOTS];
    float           mod_s1_l[TX_MODES];
    float           mod_s2_l[TX_MODES];
    float           mod_s1_r[TX_MODES];
    float           mod_s2_r[TX_MODES];
    ul_tpt_smooth_t sm_dens;
    ul_tpt_smooth_t sm_tone;
    ul_tpt_smooth_t sm_atmos;
    ul_tpt_smooth_t sm_bright;
    ul_tpt_smooth_t sm_reso;
    ul_tpt_smooth_t sm_motion;
    ul_tpt_smooth_t sm_spread;
    float           dc_x_l, dc_y_l;
    float           dc_x_r, dc_y_r;
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_r_x1, adaa_r_F1;
    uint8_t         biome;
    uint8_t         inited;
    uint8_t         rsv[2];
} textura_vst_t;

typedef struct {
    textura_vst_t v[TEXTURA_POLY];
    uint32_t      part_rng;
    uint32_t      ev_seq;
} textura_part_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("TEXTURA", sizeof(textura_part_t));
#else
_Static_assert(sizeof(textura_part_t) <= 34816u, "TEXTURA state over ENG_MEM_PART");
#endif

static inline float tx_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float tx_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline uint32_t tx_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x54455854u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float tx_uni(uint32_t *s)
{
    return (float)(tx_rng(s) >> 8) * (1.0f / 16777216.0f);
}

static inline float tx_bipo(uint32_t *s)
{
    return tx_uni(s) * 2.0f - 1.0f;
}

static inline float tx_fade5(float t)
{
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

static inline float tx_perlin_step(float *ph, float *g0, float *g1, float inc, uint32_t *rng)
{
    float p = *ph + inc;
    while (p >= 1.0f) {
        p -= 1.0f;
        *g0 = *g1;
        *g1 = tx_bipo(rng);
    }
    *ph = p;
    {
        float u = tx_fade5(p);
        float a = (*g0) * p;
        float b = (*g1) * (p - 1.0f);
        return (a + u * (b - a)) * 1.85f;
    }
}

static inline void tx_svf_coef(float fc_hz, float k, float inv_fs, float *a1, float *a2, float *a3)
{
    float fc = tx_clampf(fc_hz, 24.0f, 0.42f / inv_fs);
    float g = fm_tanf(FM_PI * fc * inv_fs);
    float aa1 = 1.0f / (1.0f + g * (g + k));
    *a1 = aa1;
    *a2 = g * aa1;
    *a3 = g * (*a2);
}

static inline void tx_svf_step(float x, float a1, float a2, float a3, float *s1, float *s2, float *lp, float *bp)
{
    float v3 = x - *s2;
    float v1 = a1 * (*s1) + a2 * v3;
    float v2 = (*s2) + a2 * (*s1) + a3 * v3;
    *s1 = tx_clampf(2.0f * v1 - (*s1), -12.0f, 12.0f);
    *s2 = tx_clampf(2.0f * v2 - (*s2), -12.0f, 12.0f);
    *bp = v1;
    *lp = v2;
}

typedef struct {
    float bed_pink_w;
    float bed_brown_w;
    float bed_velvet_w;
    float shear1_hz;
    float shear1_span;
    float shear1_k;
    float shear2_hz;
    float shear2_span;
    float shear2_k;
    float gust_hz;
    float swell_hz;
    float swell_depth;
    float ev_base_hz;
    float ev_gain;
    float res_gain;
    float norm_gain;
    float mode_hz[TX_MODES];
} tx_biome_cfg_t;

static const tx_biome_cfg_t TX_BIOMES[TX_BIOME_N] = {
    /* 0: RAIN — steady liquid curtain + leaf/puddle drops + gutter canopy modes */
    {
        .bed_pink_w   = 0.74f, .bed_brown_w = 0.30f, .bed_velvet_w = 0.08f,
        .shear1_hz    = 360.0f, .shear1_span = 460.0f, .shear1_k = 1.15f,
        .shear2_hz    = 1850.0f, .shear2_span = 2200.0f, .shear2_k = 1.25f,
        .gust_hz      = 0.28f, .swell_hz = 0.14f, .swell_depth = 0.24f,
        .ev_base_hz   = 28.0f, .ev_gain = 1.15f, .res_gain = 0.85f, .norm_gain = 1.48f,
        .mode_hz      = { 220.0f, 440.0f, 780.0f, 1320.0f, 2400.0f, 4100.0f }
    },
    /* 1: STORM — heavy squalls, deep thunder rumble, dark cavity modes */
    {
        .bed_pink_w   = 0.62f, .bed_brown_w = 0.56f, .bed_velvet_w = 0.06f,
        .shear1_hz    = 190.0f, .shear1_span = 340.0f, .shear1_k = 0.90f,
        .shear2_hz    = 1250.0f, .shear2_span = 1900.0f, .shear2_k = 0.85f,
        .gust_hz      = 0.44f, .swell_hz = 0.19f, .swell_depth = 0.44f,
        .ev_base_hz   = 22.0f, .ev_gain = 1.15f, .res_gain = 0.82f, .norm_gain = 0.98f,
        .mode_hz      = { 72.0f, 135.0f, 290.0f, 620.0f, 1480.0f, 3100.0f }
    },
    /* 2: WIND — aerodynamic sweeping gusts + resonant pine/canyon formants */
    {
        .bed_pink_w   = 0.80f, .bed_brown_w = 0.38f, .bed_velvet_w = 0.0f,
        .shear1_hz    = 280.0f, .shear1_span = 620.0f, .shear1_k = 0.64f,
        .shear2_hz    = 1100.0f, .shear2_span = 2400.0f, .shear2_k = 0.55f,
        .gust_hz      = 0.36f, .swell_hz = 0.16f, .swell_depth = 0.48f,
        .ev_base_hz   = 11.0f, .ev_gain = 0.95f, .res_gain = 0.96f, .norm_gain = 1.68f,
        .mode_hz      = { 165.0f, 310.0f, 560.0f, 980.0f, 1850.0f, 3400.0f }
    },
    /* 3: FIRE — warm hearth roar + intense ember crackles + chimney resonance */
    {
        .bed_pink_w   = 0.58f, .bed_brown_w = 0.52f, .bed_velvet_w = 0.26f,
        .shear1_hz    = 210.0f, .shear1_span = 260.0f, .shear1_k = 1.10f,
        .shear2_hz    = 1600.0f, .shear2_span = 2100.0f, .shear2_k = 0.95f,
        .gust_hz      = 0.65f, .swell_hz = 0.32f, .swell_depth = 0.34f,
        .ev_base_hz   = 30.0f, .ev_gain = 1.25f, .res_gain = 0.76f, .norm_gain = 1.18f,
        .mode_hz      = { 95.0f, 210.0f, 470.0f, 1150.0f, 2600.0f, 5200.0f }
    },
    /* 4: STREAM — babbling brook, brisk chirped water bubbles & stone cavity */
    {
        .bed_pink_w   = 0.62f, .bed_brown_w = 0.28f, .bed_velvet_w = 0.32f,
        .shear1_hz    = 460.0f, .shear1_span = 540.0f, .shear1_k = 0.92f,
        .shear2_hz    = 2150.0f, .shear2_span = 1800.0f, .shear2_k = 0.90f,
        .gust_hz      = 0.52f, .swell_hz = 0.26f, .swell_depth = 0.24f,
        .ev_base_hz   = 34.0f, .ev_gain = 1.25f, .res_gain = 0.92f, .norm_gain = 1.50f,
        .mode_hz      = { 280.0f, 510.0f, 890.0f, 1450.0f, 2300.0f, 3800.0f }
    },
    /* 5: OCEAN — rhythmic deep surf swells + foam hiss + undertow resonance */
    {
        .bed_pink_w   = 0.64f, .bed_brown_w = 0.62f, .bed_velvet_w = 0.0f,
        .shear1_hz    = 145.0f, .shear1_span = 420.0f, .shear1_k = 0.95f,
        .shear2_hz    = 1380.0f, .shear2_span = 2600.0f, .shear2_k = 1.05f,
        .gust_hz      = 0.22f, .swell_hz = 0.13f, .swell_depth = 0.52f,
        .ev_base_hz   = 15.0f, .ev_gain = 0.95f, .res_gain = 0.80f, .norm_gain = 1.02f,
        .mode_hz      = { 58.0f, 118.0f, 240.0f, 540.0f, 1280.0f, 2900.0f }
    },
    /* 6: FOREST — dappled air + leaves, twigs & pentatonic bamboo wind chimes */
    {
        .bed_pink_w   = 0.66f, .bed_brown_w = 0.34f, .bed_velvet_w = 0.03f,
        .shear1_hz    = 320.0f, .shear1_span = 380.0f, .shear1_k = 1.00f,
        .shear2_hz    = 1700.0f, .shear2_span = 1600.0f, .shear2_k = 0.82f,
        .gust_hz      = 0.30f, .swell_hz = 0.15f, .swell_depth = 0.30f,
        .ev_base_hz   = 24.0f, .ev_gain = 1.20f, .res_gain = 0.96f, .norm_gain = 1.44f,
        .mode_hz      = { 261.6f, 392.0f, 523.3f, 659.3f, 784.0f, 1174.7f }
    },
    /* 7: URBAN — subway tunnel hum, tin drizzle, industrial fan & glass shimmer */
    {
        .bed_pink_w   = 0.60f, .bed_brown_w = 0.52f, .bed_velvet_w = 0.015f,
        .shear1_hz    = 160.0f, .shear1_span = 300.0f, .shear1_k = 0.78f,
        .shear2_hz    = 1950.0f, .shear2_span = 2400.0f, .shear2_k = 0.72f,
        .gust_hz      = 0.25f, .swell_hz = 0.18f, .swell_depth = 0.28f,
        .ev_base_hz   = 20.0f, .ev_gain = 1.10f, .res_gain = 0.92f, .norm_gain = 1.14f,
        .mode_hz      = { 64.0f, 128.0f, 320.0f, 960.0f, 2150.0f, 4800.0f }
    }
};

static const float TX_PENTATONIC[8] = {
    1.0f, 1.125f, 1.25f, 1.5f, 1.666667f, 2.0f, 2.5f, 3.0f
};

static const float TX_HARMONIC_RATIOS[TX_MODES] = {
    1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 4.0f
};

static void textura_spawn_event(textura_vst_t *vs, uint32_t biome, float f0_hz, float tone_trk,
                                float bright01, float spread01, float inv_fs)
{
    uint32_t i, slot = 0u;
    float min_env = 1e9f;
    int found_free = 0;
    for (i = 0u; i < TX_EV_SLOTS; i++) {
        if (vs->ev[i].type == TX_EV_NONE || vs->ev[i].env < 1e-4f) {
            slot = i;
            found_free = 1;
            break;
        }
        if (vs->ev[i].env < min_env) {
            min_env = vs->ev[i].env;
            slot = i;
        }
    }
    if (!found_free && min_env > 0.05f) {
        return;
    }

    textura_ev_t *e = &vs->ev[slot];
    float r_type = tx_uni(&vs->rng_l);
    float r_pitch = tx_uni(&vs->rng_r);
    float r_pan = tx_bipo(&vs->rng_l);
    float r_amp = 0.65f + 0.55f * tx_uni(&vs->rng_r);

    uint8_t etype = TX_EV_LEAF_TIN;
    switch (biome) {
    case TX_BIOME_RAIN:
        etype = (r_type < 0.58f) ? TX_EV_DROPLET : (r_type < 0.90f ? TX_EV_LEAF_TIN : (r_type < 0.97f ? TX_EV_SNAP : TX_EV_BUBBLE));
        break;
    case TX_BIOME_STORM:
        etype = (r_type < 0.42f) ? TX_EV_DROPLET : (r_type < 0.66f ? TX_EV_GUST : (r_type < 0.84f ? TX_EV_THUMP : TX_EV_SNAP));
        break;
    case TX_BIOME_WIND:
        etype = (r_type < 0.72f) ? TX_EV_GUST : (r_type < 0.90f ? TX_EV_SHIMMER : TX_EV_CHIME);
        break;
    case TX_BIOME_FIRE:
        etype = (r_type < 0.62f) ? TX_EV_CRACKLE : (r_type < 0.90f ? TX_EV_SNAP : TX_EV_THUMP);
        break;
    case TX_BIOME_STREAM:
        etype = (r_type < 0.52f) ? TX_EV_DROPLET : (r_type < 0.74f ? TX_EV_FOAM : (r_type < 0.88f ? TX_EV_LEAF_TIN : TX_EV_BUBBLE));
        break;
    case TX_BIOME_OCEAN:
        etype = (r_type < 0.58f) ? TX_EV_FOAM : (r_type < 0.84f ? TX_EV_THUMP : TX_EV_DROPLET);
        break;
    case TX_BIOME_FOREST:
        etype = (r_type < 0.46f) ? TX_EV_SHIMMER : (r_type < 0.74f ? TX_EV_CHIME : (r_type < 0.90f ? TX_EV_GUST : TX_EV_SNAP));
        break;
    default: /* TX_BIOME_URBAN */
        etype = (r_type < 0.52f) ? TX_EV_HUM : (r_type < 0.76f ? TX_EV_CHIME : (r_type < 0.90f ? TX_EV_THUMP : TX_EV_GUST));
        break;
    }

    float pan = r_pan * spread01;
    float pan_turn = (pan + 1.0f) * 0.125f; /* [0, 0.25] turns => [0, pi/2] */
    e->pan_l = fm_sin_turns(0.25f - pan_turn);
    e->pan_r = fm_sin_turns(pan_turn);

    e->type = etype;
    e->ph = 0.0f;
    e->bp_s1 = 0.0f;
    e->bp_s2 = 0.0f;
    e->env = 1.0f;

    float bright_scale = 0.55f + 1.15f * bright01;
    uint32_t deg = (uint32_t)(r_pitch * 7.99f) & 7u;
    float f_mus = f0_hz * TX_PENTATONIC[deg];

    if (etype == TX_EV_BUBBLE) {
        float f_nat = (420.0f + 1280.0f * r_pitch * r_pitch) * bright_scale;
        float f_use = f_nat + tone_trk * (tx_clampf(f_mus * 2.0f, 180.0f, 6400.0f) - f_nat);
        float dur_s = 0.010f + 0.018f * tx_uni(&vs->rng_l);
        e->inc = tx_clampf(f_use * inv_fs, 0.002f, 0.30f);
        /* v5.39: gentle physical drop micro-chirp (no cartoon bloops) */
        float chirp_tot = 0.14f + 0.16f * (1.0f - tone_trk * 0.6f);
        e->dinc = 1.0f + chirp_tot * inv_fs / (dur_s * 1.6f);
        e->att = 0.12f;
        e->dec = fm_expf(-1.0f / (dur_s / inv_fs));
        e->amp = 0.20f * r_amp;
    } else if (etype == TX_EV_DROPLET) {
        float f_nat = (1200.0f + 3400.0f * r_pitch) * bright_scale;
        float dur_s = 0.005f + 0.013f * tx_uni(&vs->rng_l);
        e->inc = tx_clampf(f_nat * inv_fs, 0.01f, 0.36f);
        e->dinc = 1.0f;
        e->att = 0.22f;
        e->dec = fm_expf(-1.0f / (dur_s / inv_fs));
        e->amp = 0.48f * r_amp;
    } else if (etype == TX_EV_CRACKLE) {
        float f_nat = (1400.0f + 4200.0f * r_pitch) * bright_scale;
        float dur_s = 0.004f + 0.014f * tx_uni(&vs->rng_l);
        e->inc = tx_clampf(f_nat * inv_fs, 0.01f, 0.38f);
        e->dinc = 1.0f;
        e->att = 0.35f;
        e->dec = fm_expf(-1.0f / (dur_s / inv_fs));
        e->amp = 0.72f * r_amp;
    } else if (etype == TX_EV_SNAP) {
        float f_nat = (850.0f + 2600.0f * r_pitch) * bright_scale;
        float dur_s = 0.006f + 0.018f * tx_uni(&vs->rng_l);
        e->inc = tx_clampf(f_nat * inv_fs, 0.008f, 0.35f);
        e->dinc = 0.9995f;
        e->att = 0.30f;
        e->dec = fm_expf(-1.0f / (dur_s / inv_fs));
        e->amp = 0.62f * r_amp;
    } else if (etype == TX_EV_LEAF_TIN) {
        float f_nat = (650.0f + 3200.0f * r_pitch) * bright_scale;
        float f_use = f_nat + tone_trk * (tx_clampf(f_mus * 2.0f, 220.0f, 6500.0f) - f_nat);
        float dur_s = 0.008f + 0.026f * tx_uni(&vs->rng_l);
        e->inc = tx_clampf(f_use * inv_fs, 0.005f, 0.36f);
        e->dinc = 1.0f;
        e->att = 0.18f;
        e->dec = fm_expf(-1.0f / (dur_s / inv_fs));
        e->amp = 0.56f * r_amp;
    } else if (etype == TX_EV_THUMP) {
        float f_nat = 44.0f + 56.0f * r_pitch;
        float f_use = f_nat + tone_trk * (tx_clampf(f0_hz * 0.5f, 34.0f, 180.0f) - f_nat);
        float dur_s = 0.14f + 0.26f * tx_uni(&vs->rng_l);
        e->inc = tx_clampf(f_use * inv_fs, 0.0006f, 0.04f);
        e->dinc = 1.0f - 0.35f * inv_fs / dur_s;
        e->att = 0.015f;
        e->dec = fm_expf(-1.0f / (dur_s / inv_fs));
        e->amp = 0.78f * r_amp;
    } else if (etype == TX_EV_GUST) {
        float f_nat = (180.0f + 620.0f * r_pitch) * bright_scale;
        float f_use = f_nat + tone_trk * (tx_clampf(f_mus, 110.0f, 2400.0f) - f_nat);
        float dur_s = 0.14f + 0.24f * tx_uni(&vs->rng_l);
        e->inc = tx_clampf(f_use * inv_fs, 0.002f, 0.18f);
        e->dinc = 1.0f + (0.14f * tx_bipo(&vs->rng_r)) * inv_fs / dur_s;
        e->att = 0.01f;
        e->dec = fm_expf(-1.0f / (dur_s / inv_fs));
        e->amp = 0.36f * r_amp;
    } else if (etype == TX_EV_FOAM) {
        float f_nat = (280.0f + 920.0f * r_pitch) * bright_scale;
        float f_use = f_nat + tone_trk * (tx_clampf(f_mus * 1.5f, 140.0f, 3200.0f) - f_nat);
        float dur_s = 0.16f + 0.28f * tx_uni(&vs->rng_l);
        e->inc = tx_clampf(f_use * inv_fs, 0.003f, 0.22f);
        e->dinc = 1.0f - 0.16f * inv_fs / dur_s;
        e->att = 0.01f;
        e->dec = fm_expf(-1.0f / (dur_s / inv_fs));
        e->amp = 0.32f * r_amp;
    } else if (etype == TX_EV_HUM) {
        float f_nat = (90.0f + 240.0f * r_pitch) * (0.75f + 0.50f * bright01);
        float f_use = f_nat + tone_trk * (tx_clampf(f_mus, 65.0f, 1600.0f) - f_nat);
        float dur_s = 0.14f + 0.24f * tx_uni(&vs->rng_l);
        e->inc = tx_clampf(f_use * inv_fs, 0.0012f, 0.12f);
        e->dinc = 1.0f;
        e->att = 0.008f;
        e->dec = fm_expf(-1.0f / (dur_s / inv_fs));
        e->amp = 0.36f * r_amp;
    } else if (etype == TX_EV_SHIMMER) {
        float f_nat = (480.0f + 1250.0f * r_pitch) * bright_scale;
        float f_use = f_nat + tone_trk * (tx_clampf(f_mus * 2.0f, 220.0f, 4200.0f) - f_nat);
        float dur_s = 0.11f + 0.20f * tx_uni(&vs->rng_l);
        e->inc = tx_clampf(f_use * inv_fs, 0.004f, 0.24f);
        e->dinc = 1.0f + (0.08f * tx_bipo(&vs->rng_r)) * inv_fs / dur_s;
        e->att = 0.01f;
        e->dec = fm_expf(-1.0f / (dur_s / inv_fs));
        e->amp = 0.34f * r_amp;
    } else { /* TX_EV_CHIME */
        float f_nat = (380.0f + 980.0f * r_pitch) * bright_scale;
        float f_use = f_nat + tone_trk * (tx_clampf(f_mus * 2.0f, 160.0f, 5200.0f) - f_nat);
        float dur_s = 0.085f + 0.22f * tx_uni(&vs->rng_l);
        e->inc = tx_clampf(f_use * inv_fs, 0.002f, 0.30f);
        e->dinc = 1.0f;
        e->att = 0.04f;
        e->dec = fm_expf(-1.0f / (dur_s / inv_fs));
        e->amp = 0.52f * r_amp;
    }
}

static void textura_note_on(track_t *t, voice_t *v)
{
    if (!t || !v)
        return;
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    textura_part_t *pm = (textura_part_t *)ENG_MEM(ti);
    textura_vst_t *vs;
    const float fs = (float)FS;

    if (vi >= TEXTURA_POLY)
        return;
    vs = &pm->v[vi];
    memset(vs, 0, sizeof *vs);

    uint32_t seed = (v->age * 2654435761u) ^ ((ti + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x54585452u;
    vs->rng_l = seed ? seed : 0x54585452u;
    vs->rng_r = (seed ^ 0xA5A55A5Au) ? (seed ^ 0xA5A55A5Au) : 0x2468ACE1u;

    uint32_t k;
    for (k = 0u; k < 3u; k++) {
        vs->perlin_g0[k] = tx_bipo(&vs->rng_l);
        vs->perlin_g1[k] = tx_bipo(&vs->rng_l);
        vs->perlin_ph[k] = tx_uni(&vs->rng_l);
    }
    for (k = 0u; k < 2u; k++) {
        vs->perlin_r_g0[k] = tx_bipo(&vs->rng_r);
        vs->perlin_r_g1[k] = tx_bipo(&vs->rng_r);
        vs->perlin_r_ph[k] = tx_uni(&vs->rng_r);
    }

    vs->swell_ph = tx_uni(&vs->rng_l);
    vs->wind_ph = tx_uni(&vs->rng_r);
    vs->ev_timer = 16.0f + 180.0f * tx_uni(&vs->rng_l);
    vs->biome = (uint8_t)clamp((int32_t)t->p[P_E0], 0, TX_BIOME_N - 1);

    ul_tpt_smooth_snap(&vs->sm_dens,   (float)clamp((int32_t)t->p[P_E1], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&vs->sm_tone,   (float)clamp((int32_t)t->p[P_E2], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&vs->sm_atmos,  (float)clamp((int32_t)t->p[P_E3], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&vs->sm_bright, (float)clamp((int32_t)t->p[P_E4], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&vs->sm_reso,   (float)clamp((int32_t)t->p[P_E5], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&vs->sm_motion, (float)clamp((int32_t)t->p[P_E6], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&vs->sm_spread, (float)clamp((int32_t)t->p[P_E7], 0, 127) * (1.0f / 127.0f));

    for (k = 0u; k < 4u; k++)
        vs->halo_ph[k] = tx_uni(&vs->rng_l) * 0.25f;

    /* Pre-seed one subtle initial event on note-on for responsive attack */
    if (vs->sm_dens.y > 0.005f) {
        float f0_hz = 440.0f * fm_exp2f(((float)v->note - 69.0f) * (1.0f / 12.0f));
        textura_spawn_event(vs, vs->biome, f0_hz, vs->sm_tone.y, vs->sm_bright.y, vs->sm_spread.y, 1.0f / fs);
    }
    vs->inited = 1u;
}

static void textura_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    if (!t || !v || !out_l || !out_r || n == 0u || n > CTL)
        return;

    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= TEXTURA_POLY)
        return;

    textura_part_t *pm = (textura_part_t *)ENG_MEM(ti);
    textura_vst_t *vs = &pm->v[vi];
    if (!vs->inited)
        textura_note_on(t, v);

    const int16_t *p = t->p;
    uint32_t biome = (uint32_t)clamp((int32_t)p[P_E0], 0, TX_BIOME_N - 1);
    vs->biome = (uint8_t)biome;
    const tx_biome_cfg_t *bc = &TX_BIOMES[biome];

    float cut_mod = m ? ((float)(m->cutoff - (64 << 8)) * (0.35f / 256.0f) * (1.0f / 127.0f)) : 0.0f;
    float shp_mod = m ? ((float)(m->shape - (64 << 8)) * (0.35f / 256.0f) * (1.0f / 127.0f)) : 0.0f;

    float tgt_dens   = tx_clampf((float)clamp((int32_t)p[P_E1], 0, 127) * (1.0f / 127.0f) + shp_mod, 0.0f, 1.0f);
    float tgt_tone   = (float)clamp((int32_t)p[P_E2], 0, 127) * (1.0f / 127.0f);
    float tgt_atmos  = (float)clamp((int32_t)p[P_E3], 0, 127) * (1.0f / 127.0f);
    float tgt_bright = tx_clampf((float)clamp((int32_t)p[P_E4], 0, 127) * (1.0f / 127.0f) + cut_mod, 0.02f, 1.0f);
    float tgt_reso   = (float)clamp((int32_t)p[P_E5], 0, 127) * (1.0f / 127.0f);
    float tgt_motion = (float)clamp((int32_t)p[P_E6], 0, 127) * (1.0f / 127.0f);
    float tgt_spread = (float)clamp((int32_t)p[P_E7], 0, 127) * (1.0f / 127.0f);

    const float fs = (float)FS;
    const float inv_fs = 1.0f / fs;
    const float sm_g = ul_tpt_smooth_G(28.0f, fs);

    uint32_t base_inc = (m && m->inc) ? m->inc : 1u;
    float f0_hz = tx_clampf((float)base_inc * (fs * (1.0f / 4294967296.0f)), 24.0f, 4800.0f);
    if (m && m->fine)
        f0_hz *= 1.0f + (float)m->fine * (1.0f / 4096.0f);
    float dt_halo = f0_hz * inv_fs;

    /* Block-rate envelope ramp in normalized float [0, 1] */
    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float da = (a1 - a0) / (float)n;
    const float voice_sc = (float)VOICE_FS * (1.0f / 32768.0f);

    /* Smooth parameters once for block-rate modal coefficients */
    float cur_bright = vs->sm_bright.y;
    float cur_tone   = vs->sm_tone.y;
    float cur_reso   = vs->sm_reso.y;
    float cur_spread = vs->sm_spread.y;

    float mod_a1_l[TX_MODES], mod_a2_l[TX_MODES], mod_a3_l[TX_MODES];
    float mod_a1_r[TX_MODES], mod_a2_r[TX_MODES], mod_a3_r[TX_MODES];
    float mod_k = 0.24f - 0.185f * cur_reso; /* Q from ~4.1 to ~18.2 */
    float mod_tilt = 0.55f + 0.95f * cur_bright;
    uint32_t k;
    for (k = 0u; k < TX_MODES; k++) {
        float fc_nat = bc->mode_hz[k] * (0.65f + 0.70f * cur_bright);
        float fc_mus = f0_hz * TX_HARMONIC_RATIOS[k];
        if (fc_mus < 36.0f) fc_mus *= 2.0f;
        float fc_m = fc_nat + cur_tone * (tx_clampf(fc_mus, 36.0f, fs * 0.38f) - fc_nat);
        float det = 1.0f + ((k & 1u) ? -1.0f : 1.0f) * (0.016f * cur_spread);
        tx_svf_coef(fc_m, mod_k, inv_fs, &mod_a1_l[k], &mod_a2_l[k], &mod_a3_l[k]);
        tx_svf_coef(fc_m * det, mod_k, inv_fs, &mod_a1_r[k], &mod_a2_r[k], &mod_a3_r[k]);
    }

    float pk_l0 = vs->pk_l[0], pk_l1 = vs->pk_l[1], pk_l2 = vs->pk_l[2];
    float pk_r0 = vs->pk_r[0], pk_r1 = vs->pk_r[1], pk_r2 = vs->pk_r[2];
    float brown_l = vs->brown_l, brown_r = vs->brown_r;
    float sh1_s1_l = vs->shear1_s1_l, sh1_s2_l = vs->shear1_s2_l;
    float sh1_s1_r = vs->shear1_s1_r, sh1_s2_r = vs->shear1_s2_r;
    float sh2_s1_l = vs->shear2_s1_l, sh2_s2_l = vs->shear2_s2_l;
    float sh2_s1_r = vs->shear2_s1_r, sh2_s2_r = vs->shear2_s2_r;
    float sub_lp_l = vs->sub_lp_l, sub_lp_r = vs->sub_lp_r;
    float dc_xl = vs->dc_x_l, dc_yl = vs->dc_y_l;
    float dc_xr = vs->dc_x_r, dc_yr = vs->dc_y_r;

    float cur_motion = vs->sm_motion.y;
    float gust_inc = (bc->gust_hz * (0.45f + 1.55f * cur_motion)) * inv_fs;
    float turb_inc = (7.5f + 16.0f * cur_motion) * inv_fs;
    float flut_inc = (38.0f + 44.0f * cur_bright) * inv_fs;
    float swell_inc = (bc->swell_hz * (0.50f + 1.25f * cur_motion)) * inv_fs;

    uint32_t i;
    float s1_a1l = 0.0f, s1_a2l = 0.0f, s1_a3l = 0.0f, s1_a1r = 0.0f, s1_a2r = 0.0f, s1_a3r = 0.0f;
    float s2_a1l = 0.0f, s2_a2l = 0.0f, s2_a3l = 0.0f, s2_a1r = 0.0f, s2_a2r = 0.0f, s2_a3r = 0.0f;
    for (i = 0u; i < n; i++) {
        float dens   = ul_tpt_smooth_step(&vs->sm_dens,   tgt_dens,   sm_g);
        float tone   = ul_tpt_smooth_step(&vs->sm_tone,   tgt_tone,   sm_g);
        float atmos  = ul_tpt_smooth_step(&vs->sm_atmos,  tgt_atmos,  sm_g);
        float bright = ul_tpt_smooth_step(&vs->sm_bright, tgt_bright, sm_g);
        float reso   = ul_tpt_smooth_step(&vs->sm_reso,   tgt_reso,   sm_g);
        float motion = ul_tpt_smooth_step(&vs->sm_motion, tgt_motion, sm_g);
        float spread = ul_tpt_smooth_step(&vs->sm_spread, tgt_spread, sm_g);

        /* Aerodynamic Perlin fBm & surf/wind swell */
        float g_l = tx_perlin_step(&vs->perlin_ph[0], &vs->perlin_g0[0], &vs->perlin_g1[0], gust_inc, &vs->rng_l);
        float t_l = tx_perlin_step(&vs->perlin_ph[1], &vs->perlin_g0[1], &vs->perlin_g1[1], turb_inc, &vs->rng_l);
        float f_l = tx_perlin_step(&vs->perlin_ph[2], &vs->perlin_g0[2], &vs->perlin_g1[2], flut_inc, &vs->rng_l);

        float g_r = tx_perlin_step(&vs->perlin_r_ph[0], &vs->perlin_r_g0[0], &vs->perlin_r_g1[0], gust_inc * 1.07f, &vs->rng_r);
        float t_r = tx_perlin_step(&vs->perlin_r_ph[1], &vs->perlin_r_g0[1], &vs->perlin_r_g1[1], turb_inc * 0.94f, &vs->rng_r);

        vs->swell_ph += swell_inc;
        if (vs->swell_ph >= 1.0f) vs->swell_ph -= 1.0f;
        float swell_s = 0.5f + 0.5f * fm_sin_turns(vs->swell_ph);
        float swell_mod = (1.0f - bc->swell_depth * (0.4f + 0.6f * motion)) + bc->swell_depth * (0.4f + 0.6f * motion) * (swell_s * swell_s);

        float gust_l = tx_clampf(0.58f + 0.42f * g_l * (0.35f + 0.65f * motion), 0.18f, 1.35f);
        float gust_r = tx_clampf(0.58f + 0.42f * g_r * (0.35f + 0.65f * motion), 0.18f, 1.35f);

        /* White, Kellet Pink, Brownian & Velvet noise */
        float wl = tx_bipo(&vs->rng_l);
        float wr_raw = tx_bipo(&vs->rng_r);
        float wr = wl + spread * (wr_raw - wl);

        pk_l0 = 0.99765f * pk_l0 + wl * 0.0990460f;
        pk_l1 = 0.96300f * pk_l1 + wl * 0.2965164f;
        pk_l2 = 0.57000f * pk_l2 + wl * 1.0526913f;
        float pink_l = (pk_l0 + pk_l1 + pk_l2 + wl * 0.1848f) * 0.22f;

        pk_r0 = 0.99765f * pk_r0 + wr * 0.0990460f;
        pk_r1 = 0.96300f * pk_r1 + wr * 0.2965164f;
        pk_r2 = 0.57000f * pk_r2 + wr * 1.0526913f;
        float pink_r = (pk_r0 + pk_r1 + pk_r2 + wr * 0.1848f) * 0.22f;

        brown_l = brown_l * 0.992f + wl * 0.055f;
        brown_r = brown_r * 0.992f + wr * 0.055f;

        /* Velvet rain/sand/foam micro-grid */
        float velv_rate = (220.0f + 2800.0f * dens) * inv_fs;
        vs->velvet_cnt += velv_rate;
        float vel_l = 0.0f, vel_r = 0.0f;
        if (vs->velvet_cnt >= 1.0f) {
            vs->velvet_cnt -= 1.0f;
            float sgn = (tx_rng(&vs->rng_l) & 1u) ? 1.0f : -1.0f;
            float side = tx_bipo(&vs->rng_r) * spread;
            vel_l = sgn * (0.75f - 0.35f * side);
            vel_r = sgn * (0.75f + 0.35f * side);
        }
        vs->velvet_hold_l = vs->velvet_hold_l * 0.72f + vel_l * 0.42f;
        vs->velvet_hold_r = vs->velvet_hold_r * 0.72f + vel_r * 0.42f;

        /* Layer 1: Dual SVF Air-Shear Filters */
        float src_l = pink_l * bc->bed_pink_w + brown_l * bc->bed_brown_w + vs->velvet_hold_l * bc->bed_velvet_w + f_l * 0.14f;
        float src_r = pink_r * bc->bed_pink_w + brown_r * bc->bed_brown_w + vs->velvet_hold_r * bc->bed_velvet_w + t_r * 0.14f;

        float fc1_l = (bc->shear1_hz + bc->shear1_span * (0.25f + 0.65f * bright) * (0.5f + 0.45f * g_l)) * (0.55f + 0.85f * bright);
        float fc1_r = (bc->shear1_hz + bc->shear1_span * (0.25f + 0.65f * bright) * (0.5f + 0.45f * g_r * spread + 0.45f * g_l * (1.0f - spread))) * (0.55f + 0.85f * bright);
        float fc2_l = (bc->shear2_hz + bc->shear2_span * (0.25f + 0.65f * bright) * (0.5f + 0.45f * t_l)) * (0.45f + 0.90f * bright);
        float fc2_r = (bc->shear2_hz + bc->shear2_span * (0.25f + 0.65f * bright) * (0.5f + 0.45f * t_r * spread + 0.45f * t_l * (1.0f - spread))) * (0.45f + 0.90f * bright);

        /* v5.28: Sub-block SVF coef update every 8 samples (~5.5 kHz control rate) — cuts 4x fm_tanf by 8x */
        if ((i & 7u) == 0u) {
            tx_svf_coef(fc1_l, bc->shear1_k, inv_fs, &s1_a1l, &s1_a2l, &s1_a3l);
            tx_svf_coef(fc1_r, bc->shear1_k, inv_fs, &s1_a1r, &s1_a2r, &s1_a3r);
            tx_svf_coef(fc2_l, bc->shear2_k, inv_fs, &s2_a1l, &s2_a2l, &s2_a3l);
            tx_svf_coef(fc2_r, bc->shear2_k, inv_fs, &s2_a1r, &s2_a2r, &s2_a3r);
        }

        float lp1_l, bp1_l, lp1_r, bp1_r;
        float lp2_l, bp2_l, lp2_r, bp2_r;
        tx_svf_step(src_l, s1_a1l, s1_a2l, s1_a3l, &sh1_s1_l, &sh1_s2_l, &lp1_l, &bp1_l);
        tx_svf_step(src_r, s1_a1r, s1_a2r, s1_a3r, &sh1_s1_r, &sh1_s2_r, &lp1_r, &bp1_r);
        tx_svf_step(src_l, s2_a1l, s2_a2l, s2_a3l, &sh2_s1_l, &sh2_s2_l, &lp2_l, &bp2_l);
        tx_svf_step(src_r, s2_a1r, s2_a2r, s2_a3r, &sh2_s1_r, &sh2_s2_r, &lp2_r, &bp2_r);

        sub_lp_l = sub_lp_l * 0.985f + brown_l * 0.045f;
        sub_lp_r = sub_lp_r * 0.985f + brown_r * 0.045f;

        float bed_l = (lp1_l * 0.72f + bp1_l * 0.45f + bp2_l * (0.35f + 0.55f * bright) + sub_lp_l * bc->bed_brown_w) * gust_l * swell_mod;
        float bed_r = (lp1_r * 0.72f + bp1_r * 0.45f + bp2_r * (0.35f + 0.55f * bright) + sub_lp_r * bc->bed_brown_w) * gust_r * swell_mod;

        /* Layer 1b: Pitched Sub-Drone + v5.28 4-lane SIMD 4-Partial Harmonic Halo (TONE_TRACK) */
        float halo_l = 0.0f, halo_r = 0.0f;
        if (tone > 0.002f) {
            float det_off = 0.0028f * spread + 0.0012f * g_l * motion;
            float r1 = (biome == TX_BIOME_FOREST || biome == TX_BIOME_OCEAN) ? 1.5f : 2.0f;
            float r2 = 3.0f;
            float r3 = (biome == TX_BIOME_URBAN || biome == TX_BIOME_WIND) ? 4.0f : 5.0f;
            FL_ALIGN16 float inc4[4] = {
                dt_halo,
                dt_halo * r1 * (1.0f + det_off),
                dt_halo * r2 * (1.0f - det_off),
                dt_halo * r3 * (1.0f + 1.4f * det_off)
            };
            fl_f32x4_t v_ph = fl_vwrap01_4(fl_vadd4(fl_vloadu4(vs->halo_ph), fl_vload4(inc4)));
            fl_vstoreu4(vs->halo_ph, v_ph);
            fl_f32x4_t v_s = fl_vsin_turns4(v_ph);
            float w1 = 0.42f * (0.4f + 0.6f * bright);
            float w2 = 0.24f * bright;
            float w3 = 0.14f * bright * (0.35f + 0.65f * reso);
            FL_ALIGN16 float wm[4] = { 0.56f, w1, w2, w3 };
            FL_ALIGN16 float ws[4] = { 0.0f, w1 * spread, -w2 * spread, w3 * 0.7f * spread };
            float h_m = fl_vhsum4(fl_vmul4(v_s, fl_vload4(wm)));
            float h_s = fl_vhsum4(fl_vmul4(v_s, fl_vload4(ws)));
            float h_sw = 0.75f + 0.25f * swell_mod;
            halo_l = (h_m - h_s) * h_sw * 0.56f;
            halo_r = (h_m + h_s) * h_sw * 0.56f;
        }

        /* Layer 2: Stochastic Poisson Micro-Events */
        if (dens > 0.005f) {
            float rate_hz = bc->ev_base_hz * (0.10f + 1.90f * dens) * (0.65f + 0.70f * swell_s);
            vs->ev_timer -= 1.0f;
            if (vs->ev_timer <= 0.0f) {
                textura_spawn_event(vs, biome, f0_hz, tone, bright, spread, inv_fs);
                float u = tx_clampf(tx_uni(&vs->rng_l), 1e-4f, 0.9999f);
                vs->ev_timer = tx_clampf(-fm_logf(u) * (fs / rate_hz), 12.0f, fs * 2.0f);
            }
        }

        float ev_l = 0.0f, ev_r = 0.0f;
        uint32_t s;
        for (s = 0u; s < TX_EV_SLOTS; s++) {
            textura_ev_t *e = &vs->ev[s];
            if (e->type == TX_EV_NONE)
                continue;
            e->env *= e->dec;
            if (e->env < 1e-4f) {
                e->type = TX_EV_NONE;
                continue;
            }
            e->ph += e->inc;
            if (e->ph >= 1.0f) e->ph -= 1.0f;
            e->inc = tx_clampf(e->inc * e->dinc, 0.0005f, 0.42f);

            float sig = 0.0f;
            if (e->type == TX_EV_BUBBLE || e->type == TX_EV_THUMP || e->type == TX_EV_CHIME) {
                float osc = fm_sin_turns(e->ph);
                float over = (e->type == TX_EV_CHIME) ? 0.25f * fm_sin_turns(e->ph * 2.756f) : 0.0f;
                /* Smooth zero-click onset shaping */
                float shape_env = e->env * (1.0f - e->env * e->env * (1.0f - e->att));
                if (e->type == TX_EV_BUBBLE) {
                    /* Blend 25% soft bandpass splash noise on onset so stream drops sound organic */
                    float nz = tx_bipo(&vs->rng_l) * e->env;
                    float ea1, ea2, ea3, elp, ebp;
                    tx_svf_coef(e->inc * fs, 0.78f, inv_fs, &ea1, &ea2, &ea3);
                    tx_svf_step(nz, ea1, ea2, ea3, &e->bp_s1, &e->bp_s2, &elp, &ebp);
                    sig = (osc * 0.75f * shape_env + (ebp * 0.7f + elp * 0.3f) * 0.25f) * e->amp;
                } else {
                    sig = (osc + over) * shape_env * e->amp;
                }
            } else if (e->type == TX_EV_DROPLET) {
                /* Short non-chirped bandpass droplet splash (zero sinusoidal bloop) */
                float nz = tx_bipo(&vs->rng_l);
                float onset = (e->env > 0.86f) ? ((1.0f - e->env) * (1.0f / 0.14f)) : 1.0f;
                float imp = nz * e->env * onset;
                float ea1, ea2, ea3, elp, ebp;
                tx_svf_coef(e->inc * fs, 0.78f, inv_fs, &ea1, &ea2, &ea3);
                tx_svf_step(imp, ea1, ea2, ea3, &e->bp_s1, &e->bp_s2, &elp, &ebp);
                sig = (ebp * 0.62f + elp * 0.25f) * e->amp;
            } else if (e->type == TX_EV_HUM) {
                float bell = 2.598f * e->env * (1.0f - e->env * e->env);
                float osc = fm_sin_turns(e->ph) + 0.32f * fm_sin_turns(e->ph * 2.0f);
                sig = osc * bell * e->amp;
            } else if (e->type == TX_EV_GUST || e->type == TX_EV_FOAM || e->type == TX_EV_SHIMMER) {
                /* Smooth, non-clicky aerodynamic / surf / leaf-shimmer swell */
                float bell = 2.598f * e->env * (1.0f - e->env * e->env);
                float nz = tx_bipo(&vs->rng_l) * bell;
                float f_ev = e->inc * fs;
                float ea1, ea2, ea3, elp, ebp;
                float k_svf = (e->type == TX_EV_GUST) ? 0.28f : ((e->type == TX_EV_FOAM) ? 0.72f : 0.55f);
                tx_svf_coef(f_ev, k_svf, inv_fs, &ea1, &ea2, &ea3);
                tx_svf_step(nz, ea1, ea2, ea3, &e->bp_s1, &e->bp_s2, &elp, &ebp);
                if (e->type == TX_EV_FOAM) {
                    sig = (elp * 0.55f + ebp * 0.45f) * e->amp;
                } else if (e->type == TX_EV_SHIMMER) {
                    float shim = 0.22f * fm_sin_turns(e->ph) * bell;
                    sig = (ebp * 0.75f + elp * 0.20f + shim) * e->amp;
                } else { /* TX_EV_GUST */
                    sig = (ebp * 0.85f + elp * 0.20f) * e->amp;
                }
            } else {
                /* Crackle, snap, leaf/tin impulse: smooth C1 onset + exponential decay (zero cliff) */
                float nz = tx_bipo(&vs->rng_l);
                float onset = (e->env > 0.88f) ? ((1.0f - e->env) * (1.0f / 0.12f)) : 1.0f;
                float imp = nz * e->env * onset;
                float f_ev = e->inc * fs;
                float ea1, ea2, ea3, elp, ebp;
                tx_svf_coef(f_ev, (e->type == TX_EV_CRACKLE) ? 0.32f : 0.52f, inv_fs, &ea1, &ea2, &ea3);
                tx_svf_step(imp, ea1, ea2, ea3, &e->bp_s1, &e->bp_s2, &elp, &ebp);
                sig = (ebp * 0.72f + elp * 0.18f) * e->amp;
            }
            ev_l += sig * e->pan_l;
            ev_r += sig * e->pan_r;
        }
        ev_l *= bc->ev_gain;
        ev_r *= bc->ev_gain;

        /* Layer 3: 6-Mode Resonant Canopy / Space Filterbank */
        float ev_exc = tx_clampf(dens * 1.6f, 0.0f, 1.0f);
        float exc_l = bed_l * 0.50f + ev_l * (0.90f * ev_exc) + pink_l * 0.14f;
        float exc_r = bed_r * 0.50f + ev_r * (0.90f * ev_exc) + pink_r * 0.14f;
        float can_l = 0.0f, can_r = 0.0f;
        for (k = 0u; k < TX_MODES; k++) {
            float mlp_l, mbp_l, mlp_r, mbp_r;
            tx_svf_step(exc_l, mod_a1_l[k], mod_a2_l[k], mod_a3_l[k], &vs->mod_s1_l[k], &vs->mod_s2_l[k], &mlp_l, &mbp_l);
            tx_svf_step(exc_r, mod_a1_r[k], mod_a2_r[k], mod_a3_r[k], &vs->mod_s1_r[k], &vs->mod_s2_r[k], &mlp_r, &mbp_r);
            float mw = (0.35f + 0.12f * (float)(5u - k)) * (k < 3u ? 1.0f : mod_tilt);
            can_l += mbp_l * mod_k * mw;
            can_r += mbp_r * mod_k * mw;
        }
        can_l *= bc->res_gain * (0.45f + 0.62f * fm_sqrtf(0.28f / mod_k));
        can_r *= bc->res_gain * (0.45f + 0.62f * fm_sqrtf(0.28f / mod_k));

        /* Balanced 3-layer mix + TONE_TRACK blend */
        float bed_mix  = (0.42f + 0.58f * atmos) * (1.0f - 0.32f * tone);
        float ev_mix   = dens * (0.45f + 0.55f * dens) * (1.0f - 0.22f * tone);
        float res_mix  = 0.26f + 0.96f * reso;
        float halo_mix = tone * (0.76f + 0.24f * atmos);

        float mix_l = (bed_l * bed_mix + ev_l * ev_mix + can_l * res_mix) * bc->norm_gain + halo_l * halo_mix;
        float mix_r = (bed_r * bed_mix + ev_r * ev_mix + can_r * res_mix) * bc->norm_gain + halo_r * halo_mix;

        /* ADAA1 soft-knee saturation + DC block + envelope ramp */
        float sat_l = fm_tanh_adaa1(mix_l * 1.65f, &vs->adaa_l_x1, &vs->adaa_l_F1) * 0.84f;
        float sat_r = fm_tanh_adaa1(mix_r * 1.65f, &vs->adaa_r_x1, &vs->adaa_r_F1) * 0.84f;

        float dcl = sat_l - dc_xl + 0.9965f * dc_yl;
        dc_xl = sat_l; dc_yl = dcl;
        float dcr = sat_r - dc_xr + 0.9965f * dc_yr;
        dc_xr = sat_r; dc_yr = dcr;

        float amp = (a0 + da * (float)i) * voice_sc;
        float yl = tx_clampf(dcl * amp, -0.92f, 0.92f);
        float yr = tx_clampf(dcr * amp, -0.92f, 0.92f);

        out_l[i] += yl;
        out_r[i] += yr;
    }

    vs->pk_l[0] = tx_flushf(pk_l0); vs->pk_l[1] = tx_flushf(pk_l1); vs->pk_l[2] = tx_flushf(pk_l2);
    vs->pk_r[0] = tx_flushf(pk_r0); vs->pk_r[1] = tx_flushf(pk_r1); vs->pk_r[2] = tx_flushf(pk_r2);
    vs->brown_l = tx_flushf(brown_l);
    vs->brown_r = tx_flushf(brown_r);
    vs->shear1_s1_l = tx_flushf(sh1_s1_l); vs->shear1_s2_l = tx_flushf(sh1_s2_l);
    vs->shear1_s1_r = tx_flushf(sh1_s1_r); vs->shear1_s2_r = tx_flushf(sh1_s2_r);
    vs->shear2_s1_l = tx_flushf(sh2_s1_l); vs->shear2_s2_l = tx_flushf(sh2_s2_l);
    vs->shear2_s1_r = tx_flushf(sh2_s1_r); vs->shear2_s2_r = tx_flushf(sh2_s2_r);
    vs->sub_lp_l = tx_flushf(sub_lp_l);
    vs->sub_lp_r = tx_flushf(sub_lp_r);
    vs->dc_x_l = tx_flushf(dc_xl); vs->dc_y_l = tx_flushf(dc_yl);
    vs->dc_x_r = tx_flushf(dc_xr); vs->dc_y_r = tx_flushf(dc_yr);
    for (k = 0u; k < TX_MODES; k++) {
        vs->mod_s1_l[k] = tx_flushf(vs->mod_s1_l[k]);
        vs->mod_s2_l[k] = tx_flushf(vs->mod_s2_l[k]);
        vs->mod_s1_r[k] = tx_flushf(vs->mod_s1_r[k]);
        vs->mod_s2_r[k] = tx_flushf(vs->mod_s2_r[k]);
    }
}

/* int16/int32 bus fallback wrapper using ul_voice_side_ptr() / ul_voice_side_commit() */
static void textura_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;

    if (!out || n == 0u || n > CTL)
        return;
    for (i = 0u; i < n; i++)
        fl[i] = fr[i] = 0.0f;
    textura_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++) {
        float mid  = 0.5f * (fl[i] + fr[i]);
        float side = 0.5f * (fr[i] - fl[i]);
        int32_t ms = (int32_t)(mid * 32768.0f + (mid >= 0.0f ? 0.5f : -0.5f));
        out[i] += ms;
        if (vside) {
            int32_t ss = (int32_t)(side * 32768.0f + (side >= 0.0f ? 0.5f : -0.5f));
            vside[i] = ss;
            if (ss != 0)
                has_side = 1;
        }
    }
    if (has_side)
        ul_voice_side_commit();
}

/* 44 Expressive Biome, Nature, Foley & Harmonic Soundscape Presets (ZERO "INIT"):
 * {BIOME, DENS, TONETRK, ATMOS, BODY, RESO, MOTION, SPREAD}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t TEXTURA_PRESETS[N_TEXTURA_PRESETS] = {
    /* RAIN (0..3) */
    { "GENTLE MIST",   { TX_BIOME_RAIN,   34,   0,  76,  62,  30,  44,  78 }, { 18, 92, 114, 72 },  0, 0, FX(0, 18, 22, 64), PAT(5) },
    { "TROPIC DOWNPOUR", { TX_BIOME_RAIN,  114,   0,  90,  84,  38,  58,  92 }, {  6, 94, 118, 56 },  0, 0, FX(0, 12, 14, 52), PAT(5) },
    { "HARMONIC RAIN", { TX_BIOME_RAIN,   78, 108,  72,  74,  68,  46,  88 }, { 24, 96, 118, 78 }, 10, 0, FX(0, 32, 34, 76), PAT(5) },
    { "TIN ROOF DRIZZLE", { TX_BIOME_RAIN,   72,  14,  62,  92,  74,  38,  74 }, {  2, 88, 110, 48 },  0, 0, FX(0, 16, 26, 62), PAT(4) },

    /* STORM (4..7) */
    { "MONSOON THUNDER", { TX_BIOME_STORM,  92,   0,  96,  56,  48,  86,  96 }, {  8, 94, 118, 68 },  0, 0, FX(2, 16, 24, 68), PAT(5) },
    { "DISTANT SQUALL", { TX_BIOME_STORM,  54,  22,  86,  48,  52,  74,  84 }, { 22, 96, 116, 76 },  6, 0, FX(0, 24, 30, 74), PAT(5) },
    { "VOLCANIC RUMBLE", { TX_BIOME_STORM,  36,  18, 108,  34,  62,  68,  64 }, { 14, 94, 118, 66 },  0, 1, FX(6, 12, 18, 58), PAT(2) },
    { "TEMPEST CHOIR", { TX_BIOME_STORM,  64, 116,  88,  68,  78,  76,  98 }, { 28, 96, 120, 84 }, 12, 0, FX(0, 38, 36, 82), PAT(5) },

    /* WIND (8..11) */
    { "PINE CANOPY",   { TX_BIOME_WIND,   28,   0,  86,  66,  54,  72,  82 }, { 24, 96, 116, 74 },  0, 0, FX(0, 22, 24, 66), PAT(5) },
    { "SANDSTORM",     { TX_BIOME_WIND,   86,   0,  94,  86,  44,  88,  76 }, { 10, 92, 116, 58 },  0, 0, FX(2, 18, 22, 56), PAT(4) },
    { "AURORA WIND",   { TX_BIOME_WIND,   32,  98,  86,  78,  82,  64,  96 }, { 32, 98, 120, 86 }, 14, 0, FX(0, 40, 38, 84), PAT(5) },
    { "ALPINE HOWL",   { TX_BIOME_WIND,   22,  56,  90,  58,  88,  84,  80 }, { 18, 94, 114, 72 }, 12, 1, FX(0, 28, 34, 72), PAT(4) },

    /* FIRE (12..15) */
    { "COZY HEARTH",   { TX_BIOME_FIRE,   66,   0,  72,  54,  34,  44,  68 }, {  8, 90, 114, 54 },  0, 0, FX(0, 10, 14, 46), PAT(4) },
    { "RAGING WILDFIRE", { TX_BIOME_FIRE,  118,   0,  96,  82,  44,  92,  88 }, {  4, 92, 118, 52 },  0, 0, FX(4, 14, 18, 54), PAT(1) },
    { "EMBER DRONE",   { TX_BIOME_FIRE,   58,  94,  74,  52,  64,  52,  78 }, { 20, 96, 118, 76 },  8, 0, FX(0, 30, 32, 72), PAT(5) },
    { "SPARKS & ASH",  { TX_BIOME_FIRE,   98,  36,  58,  96,  58,  66,  92 }, {  0, 86,  98, 44 }, 14, 0, FX(0, 22, 30, 60), PAT(7) },

    /* STREAM (16..19) */
    { "MOUNTAIN BROOK", { TX_BIOME_STREAM, 96,   0,  74,  76,  46,  62,  84 }, {  6, 92, 114, 56 },  0, 0, FX(0, 18, 20, 58), PAT(4) },
    { "CAVE DROPS",    { TX_BIOME_STREAM, 58,  22,  66,  64,  96,  34,  94 }, {  0, 92, 106, 68 },  0, 0, FX(0, 24, 42, 86), PAT(7) },
    { "CRYSTAL CREEK", { TX_BIOME_STREAM, 82,  88,  66,  84,  76,  54,  88 }, {  4, 92, 108, 66 }, 12, 0, FX(0, 30, 36, 74), PAT(6) },
    { "GLACIAL MELT",  { TX_BIOME_STREAM, 56,  64,  70,  88,  84,  48,  90 }, { 16, 94, 114, 74 }, 10, 0, FX(0, 34, 34, 78), PAT(5) },

    /* OCEAN (20..23) */
    { "PACIFIC SURF",  { TX_BIOME_OCEAN,  48,   0,  94,  62,  38,  78,  92 }, { 22, 96, 118, 78 },  0, 0, FX(0, 20, 22, 68), PAT(5) },
    { "DEEP UNDERTOW", { TX_BIOME_OCEAN,  26,  44, 102,  36,  68,  62,  86 }, { 20, 96, 118, 72 },  8, 1, FX(4, 24, 26, 70), PAT(2) },
    { "TIDAL SHIMMER", { TX_BIOME_OCEAN,  52, 112,  84,  74,  78,  66,  96 }, { 28, 98, 120, 84 }, 12, 0, FX(0, 38, 36, 82), PAT(5) },
    { "ROCKY COVE",    { TX_BIOME_OCEAN,  74,   0,  86,  70,  56,  82,  90 }, { 12, 94, 116, 68 },  0, 0, FX(0, 20, 26, 66), PAT(5) },

    /* FOREST (24..27) */
    { "NIGHT JUNGLE",  { TX_BIOME_FOREST, 88,   0,  76,  72,  52,  56,  94 }, { 12, 94, 114, 66 },  0, 0, FX(0, 22, 28, 72), PAT(5) },
    { "BAMBOO CHIME",  { TX_BIOME_FOREST, 66, 102,  56,  78,  92,  48,  90 }, {  2, 90, 100, 68 }, 12, 0, FX(0, 28, 38, 78), PAT(7) },
    { "LEAFY CANOPY",  { TX_BIOME_FOREST, 76,  28,  78,  68,  62,  64,  86 }, { 18, 94, 114, 70 },  6, 0, FX(0, 24, 28, 68), PAT(5) },
    { "MOSS SANCTUARY", { TX_BIOME_FOREST, 44, 118,  82,  58,  80,  40,  94 }, { 30, 98, 120, 84 }, 10, 0, FX(0, 36, 34, 80), PAT(5) },

    /* URBAN (28..31) */
    { "SUBWAY DRIZZLE", { TX_BIOME_URBAN,  68,   0,  84,  56,  72,  46,  80 }, { 10, 92, 114, 62 },  0, 0, FX(0, 16, 28, 74), PAT(4) },
    { "VENTILATION HUM", { TX_BIOME_URBAN,  24,  76,  90,  44,  86,  32,  68 }, { 14, 96, 118, 60 },  6, 1, FX(4, 20, 18, 62), PAT(2) },
    { "NEON RAINPAD",  { TX_BIOME_URBAN,  62, 120,  78,  78,  74,  54,  94 }, { 24, 96, 118, 80 }, 14, 0, FX(0, 36, 36, 82), PAT(5) },
    { "FROSTED GLASS", { TX_BIOME_URBAN,  54,  92,  68,  92,  88,  58,  96 }, {  6, 92, 108, 72 }, 16, 0, FX(0, 30, 38, 80), PAT(6) },

    /* NATURAL PHENOMENA & ATMOSPHERIC (32..43) */
    { "ANDEAN PUNA WIND",   { TX_BIOME_WIND,   44,  36,  84,  74,  76,  86,  92 }, { 20, 96, 116, 78 },  8, 0, FX(0, 24, 32, 74), PAT(5) },
    { "ARCTIC BLIZZARD",    { TX_BIOME_STORM,  82,  18,  98,  94,  78,  96,  94 }, { 16, 96, 118, 80 }, 10, 0, FX(0, 28, 30, 76), PAT(5) },
    { "HAILSTORM TENT",     { TX_BIOME_RAIN,  122,   0,  68, 104,  64,  76,  86 }, {  1, 86, 108, 42 },  0, 0, FX(0, 14, 18, 52), PAT(4) },
    { "TROPICAL WATERFALL", { TX_BIOME_STREAM,118,   0, 108,  86,  36,  78,  96 }, { 12, 96, 120, 72 },  0, 0, FX(0, 20, 22, 70), PAT(5) },
    { "CALDERA FUMAROLE",   { TX_BIOME_FIRE,   46,  48, 104,  32,  84,  60,  66 }, { 14, 94, 118, 64 },  6, 1, FX(5, 14, 20, 64), PAT(2) },
    { "COASTAL FOG & SURF", { TX_BIOME_OCEAN,  38,  86,  92,  54,  68,  48,  94 }, { 34, 98, 120, 88 },  8, 0, FX(0, 38, 36, 86), PAT(5) },
    { "CICADA TWILIGHT",    { TX_BIOME_FOREST,110,  74,  78,  80,  74,  68,  96 }, { 22, 96, 118, 80 }, 10, 0, FX(0, 32, 34, 78), PAT(5) },
    { "SUBTERRANEAN RIVER", { TX_BIOME_STREAM, 78,  12,  96,  44,  90,  52,  92 }, { 14, 94, 116, 74 },  0, 0, FX(0, 22, 42, 88), PAT(5) },
    { "DESERT NIGHT WIND",  { TX_BIOME_WIND,   26, 112,  76,  72,  70,  42,  98 }, { 28, 98, 120, 88 }, 12, 0, FX(0, 36, 40, 86), PAT(5) },
    { "SPRING THAW BROOK",  { TX_BIOME_STREAM, 90, 104,  60,  98,  86,  64,  90 }, {  2, 90, 104, 64 }, 14, 0, FX(0, 28, 34, 76), PAT(6) },
    { "MOUNTAIN LIGHTNING", { TX_BIOME_STORM, 104,   0,  88,  78,  68,  94,  98 }, {  0, 90, 112, 74 }, 10, 0, FX(3, 18, 44, 86), PAT(4) },
    { "BAMBOO MONSOON",     { TX_BIOME_FOREST,116,  30,  92,  70,  94,  74,  94 }, {  4, 92, 114, 64 },  6, 0, FX(0, 22, 30, 74), PAT(5) }
};

static const char *const TEXTURA_CAT[N_TEXTURA_PRESETS] = {
    "FX", "FX", "PAD", "FX",
    "FX", "PAD", "BASS", "PAD",
    "FX", "FX", "PAD", "LEAD",
    "FX", "FX", "PAD", "PLUCK",
    "FX", "PLUCK", "KEYS", "PAD",
    "FX", "BASS", "PAD", "FX",
    "FX", "PLUCK", "PAD", "PAD",
    "FX", "BASS", "PAD", "KEYS",
    "FX", "FX", "FX", "FX",
    "BASS", "PAD", "PAD", "FX",
    "PAD", "KEYS", "FX", "FX"
};

static const engine_t ENG_TEXTURA = {
    .name       = "TEXTURA",
    .page_title = { "BIOME", "SPACE" },
    .edit = {
        { "BIOME",   F_ENUM,   0, TX_BIOME_N - 1, 0, TEXTURA_BIOME_NAMES, 0 },
        { "DENS",    F_PCT,    0, 127,            64, 0, 0 },
        { "TONETRK", F_PCT,    0, 127,            24, 0, 0 },
        { "ATMOS",   F_PCT,    0, 127,            76, 0, 0 },
        { "BODY",    F_CUTOFF, 0, 127,            72, 0, 0 },
        { "RESO",    F_PCT,    0, 127,            48, 0, 0 },
        { "MOTION",  F_PCT,    0, 127,            54, 0, 0 },
        { "SPREAD",  F_PCT,    0, 127,            82, 0, 0 },
    },
    .presets  = TEXTURA_PRESETS,
    .npresets = NELEM(TEXTURA_PRESETS),
    .knob     = { P_E0, P_E1, P_E2, P_E5 },
    .poly     = TEXTURA_POLY,
    .mem      = (uint16_t)sizeof(textura_part_t),
    .keep     = 0u,
    .note_on  = textura_note_on,
    .render   = textura_render,
};

#endif /* UNLEASHED_ENG_TEXTURA_C */
