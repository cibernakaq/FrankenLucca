/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Engine #57 SEEDS (ENG_SEEDS, ENGI_SEEDS = 57u):
 *   100% clean-room 16-voice polyphonic Waypoint Sub-Oscillator Synthesizer.
 *   Each voice synthesizes 4 sub-oscillator "seeds" (S0..S3) scanned smoothly
 *   via MORPH (K1) across 4 waypoint states (A -> B -> C -> D) with:
 *     - 4 Modulation Topologies (TOPO):
 *         0 ADD   : Harmonic partial additive blend
 *         1 RM    : Ring-modulated seed pairs (S0*S1, S2*S3 + fundamental anchor)
 *         2 FM    : Exponential/phase FM cascade (S3 -> S2 -> S1 -> S0)
 *         3 HYBRD : Coupled RM + FM + phase-sync hybrid matrix
 *     - SCATTR : Spectral/pitch detune & partial spread across seeds S0..S3
 *     - DUST   : Deterministic micro-impulse/noise sparkle excitation
 *     - TONE   : Key-tracked ZDF state-variable filter cutoff
 *     - RES    : Nonlinear-damped filter resonance
 *     - FEEDB  : DC-blocked cross-seed feedback
 *     - WAVE   : 4-waveform seed bank (SINE, TRI, SSAW, HARM)
 *
 *   Per-track voice pool stored in shared ENG_MEM(p) with ENG_MEM_FITS check.
 *   Zero heap allocations, zero libm calls, NaN/denormal safe.
 */
#ifndef UNLEASHED_ENG_SEEDS_C
#define UNLEASHED_ENG_SEEDS_C

#include "../dsp_float.h"
#include "../ul_dsp_compat.h"

#ifndef ENGI_SEEDS
#define ENGI_SEEDS 57u
#endif

#define SEEDS_POLY 16u
#define SEEDS_OSC_N 4u

enum {
    SEEDS_TOPO_ADD = 0,
    SEEDS_TOPO_RM,
    SEEDS_TOPO_FM,
    SEEDS_TOPO_HYBRD,
    SEEDS_TOPO_N
};

enum {
    SEEDS_WAVE_SINE = 0,
    SEEDS_WAVE_TRI,
    SEEDS_WAVE_SSAW,
    SEEDS_WAVE_HARM,
    SEEDS_WAVE_N
};

static const char *const N_SEEDS_TOPO[SEEDS_TOPO_N] = {
    "ADD", "RM", "FM", "HYBRD"
};

static const char *const N_SEEDS_WAVE[SEEDS_WAVE_N] = {
    "SINE", "TRI", "SSAW", "HARM"
};

enum {
    SEEDS_ENV_CLOUD = 0,   /* Lush sustained pad / organic shimmer */
    SEEDS_ENV_PLUCK,       /* Staggered percussive per-seed decay */
    SEEDS_ENV_SWELL,       /* Cascading bloom across seeds 0..3 */
    SEEDS_ENV_SPARK,       /* Grain-retriggered particle sparkle */
    SEEDS_ENV_N
};

typedef struct {
    float ratio[SEEDS_OSC_N];
    float amp[SEEDS_OSC_N];
    float mod_depth;
    float color;
} seeds_wp_t;

typedef struct {
    uint8_t    custom_wp_en;   /* 0=built-in SEEDS_WP[topo], 1=custom editable wp[4] */
    uint8_t    wp_auto_traj;   /* 0=manual MORPH only, 1=auto waypoint trajectory + MORPH */
    uint8_t    wp_loop;        /* 0=ONCE, 1=LOOP, 2=PING-PONG */
    uint8_t    seed_env_mode;  /* SEEDS_ENV_* */
    uint8_t    seed_decay;     /* 0..127 per-seed envelope decay speed */
    uint8_t    stereo_spread;  /* 0..127 stereo grain spread override (0=auto from SCATTR/DUST) */
    uint16_t   wp_ms[4];       /* Stage durations 20..4000 ms for trajectory */
    seeds_wp_t wp[4];          /* Editable A/B/C/D trajectory waypoints */
    uint8_t    inited;
} seeds_trk_cfg_t;

static seeds_trk_cfg_t seeds_trk_cfg[NTRK] __attribute__((section(".pool")));

typedef struct {
    float    ph[SEEDS_OSC_N];
    float    seed_env[SEEDS_OSC_N];
    float    svf_s1, svf_s2;
    float    side_s1, side_s2;
    float    dust_s1, dust_s2;
    float    fb_z, fb_dc_x, fb_dc_y;
    float    dc_x, dc_y;
    float    morph_prev;
    float    traj_phase;
    uint32_t rng;
    uint8_t  inited;
    uint8_t  traj_dir;
    float    rms_sq;
    float    agc_g;
    float    agc_tgt;
    dsp_hiir_2x_t hiir;
    fm_adaa2_t    adaa_out;
    fm_adaa2_t    adaa_fold;
} seeds_vst_t;

typedef struct {
    seeds_vst_t v[SEEDS_POLY];
} seeds_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("SEEDS", sizeof(seeds_mem_t));
#else
_Static_assert(sizeof(seeds_mem_t) <= 34816u, "SEEDS state over ENG_MEM_PART");
#endif

static const seeds_wp_t SEEDS_WP[SEEDS_TOPO_N][4] = {
    /* 0: ADD - Harmonic partial progression A -> B -> C -> D */
    {
        { { 1.00f, 0.50f, 2.00f, 3.00f }, { 0.85f, 0.48f, 0.22f, 0.10f }, 0.15f, 0.20f },
        { { 1.00f, 1.50f, 2.00f, 4.00f }, { 0.72f, 0.54f, 0.46f, 0.26f }, 0.35f, 0.45f },
        { { 1.00f, 3.00f, 5.00f, 7.00f }, { 0.62f, 0.52f, 0.40f, 0.28f }, 0.55f, 0.72f },
        { { 1.00f, 2.00f, 4.03f, 6.07f }, { 0.50f, 0.44f, 0.52f, 0.46f }, 0.80f, 0.95f }
    },
    /* 1: RM - Ring-modulated seed pairs A -> B -> C -> D */
    {
        { { 1.00f, 0.50f, 2.00f, 1.00f }, { 0.80f, 0.38f, 0.30f, 0.24f }, 0.25f, 0.22f },
        { { 1.00f, 1.50f, 2.00f, 3.00f }, { 0.64f, 0.58f, 0.44f, 0.42f }, 0.55f, 0.50f },
        { { 1.00f, 2.41f, 1.50f, 3.82f }, { 0.52f, 0.68f, 0.48f, 0.54f }, 0.78f, 0.76f },
        { { 1.00f, 0.71f, 2.00f, 5.13f }, { 0.42f, 0.76f, 0.46f, 0.68f }, 0.94f, 0.96f }
    },
    /* 2: FM - Phase/FM cascade S3 -> S2 -> S1 -> S0 across A -> B -> C -> D */
    {
        { { 1.00f, 2.00f, 1.00f, 4.00f }, { 0.90f, 0.28f, 0.16f, 0.10f }, 0.30f, 0.25f },
        { { 1.00f, 1.00f, 2.00f, 3.00f }, { 0.84f, 0.48f, 0.32f, 0.20f }, 0.68f, 0.52f },
        { { 1.00f, 3.00f, 5.00f, 7.00f }, { 0.78f, 0.64f, 0.46f, 0.34f }, 0.90f, 0.78f },
        { { 1.00f, 0.50f, 2.50f, 6.18f }, { 0.72f, 0.78f, 0.58f, 0.48f }, 1.10f, 0.98f }
    },
    /* 3: HYBRD - RM + FM + Phase-Sync hybrid matrix A -> B -> C -> D */
    {
        { { 1.00f, 1.35f, 2.00f, 0.50f }, { 0.78f, 0.55f, 0.28f, 0.25f }, 0.32f, 0.28f },
        { { 1.00f, 2.75f, 1.50f, 2.00f }, { 0.65f, 0.68f, 0.45f, 0.42f }, 0.62f, 0.55f },
        { { 1.00f, 3.80f, 2.00f, 3.00f }, { 0.54f, 0.74f, 0.58f, 0.54f }, 0.85f, 0.80f },
        { { 1.00f, 5.25f, 3.50f, 4.17f }, { 0.44f, 0.82f, 0.68f, 0.68f }, 0.90f, 0.98f }
    }
};

static inline float seeds_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float seeds_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float seeds_tanhf(float x)
{
    if (x >= 3.0f) return 1.0f;
    if (x <= -3.0f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

static inline uint32_t seeds_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x5EED5057u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float seeds_wrap01(float p)
{
    return p - fm_floorf(p);
}

static inline float seeds_blep(float p, float dt)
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

static inline float seeds_wave(float ph, float dt, uint32_t wave)
{
    float p = seeds_wrap01(ph);
    switch (wave) {
    default:
    case SEEDS_WAVE_SINE:
        return fm_sin_turns(p);
    case SEEDS_WAVE_TRI: {
        float raw = (p < 0.5f) ? (4.0f * p - 1.0f) : (3.0f - 4.0f * p);
        if (dt > 1e-6f && dt < 0.25f) {
            if (p < dt) {
                float u = 1.0f - p / dt;
                raw += 2.0f * dt * u * u;
            } else if (p > 1.0f - dt) {
                float u = 1.0f - (1.0f - p) / dt;
                raw += 2.0f * dt * u * u;
            }
            float d5 = p - 0.5f;
            if (d5 < 0.0f) d5 = -d5;
            if (d5 < dt) {
                float u = 1.0f - d5 / dt;
                raw -= 2.0f * dt * u * u;
            }
        }
        return raw;
    }
    case SEEDS_WAVE_SSAW: {
        float saw = (2.0f * p - 1.0f) - seeds_blep(p, dt);
        float s1 = fm_sin_turns(p);
        return 0.74f * saw + 0.26f * s1;
    }
    case SEEDS_WAVE_HARM: {
        float h1 = fm_sin_turns(p);
        float g2 = (dt * 2.0f < 0.42f) ? 1.0f : seeds_clampf((0.46f - dt * 2.0f) * 25.0f, 0.0f, 1.0f);
        float g3 = (dt * 3.0f < 0.42f) ? 1.0f : seeds_clampf((0.46f - dt * 3.0f) * 25.0f, 0.0f, 1.0f);
        float h2 = g2 * fm_sin_turns(p * 2.0f);
        float h3 = g3 * fm_sin_turns(p * 3.0f);
        return (0.58f * h1 + 0.28f * h2 + 0.16f * h3) * 1.04f;
    }
    }
}

static void seeds_ensure_cfg(uint32_t ti)
{
    seeds_trk_cfg_t *sc = &seeds_trk_cfg[ti % NTRK];
    uint32_t w;
    if (sc->inited) return;
    sc->inited = 1u;
    sc->wp_loop = 1u;
    sc->seed_decay = 64u;
    sc->stereo_spread = 72u;
    for (w = 0u; w < 4u; w++) {
        sc->wp[w] = SEEDS_WP[SEEDS_TOPO_ADD][w];
        sc->wp_ms[w] = 360u + (uint16_t)(w * 120u);
    }
}

static void ul_seeds_set_waypoint(uint32_t ti, uint32_t wp_idx, const float ratio4[4],
                                  const float amp4[4], float mod_depth, float color)
{
    uint32_t k;
    seeds_trk_cfg_t *sc = &seeds_trk_cfg[ti % NTRK];
    seeds_ensure_cfg(ti);
    if (wp_idx >= 4u) return;
    for (k = 0u; k < SEEDS_OSC_N; k++) {
        if (ratio4) sc->wp[wp_idx].ratio[k] = seeds_clampf(ratio4[k], 0.125f, 16.0f);
        if (amp4)   sc->wp[wp_idx].amp[k]   = seeds_clampf(amp4[k], 0.0f, 1.0f);
    }
    sc->wp[wp_idx].mod_depth = seeds_clampf(mod_depth, 0.0f, 1.5f);
    sc->wp[wp_idx].color     = seeds_clampf(color, 0.0f, 1.0f);
    sc->custom_wp_en = 1u;
}

static void ul_seeds_set_wp_traj(uint32_t ti, uint8_t enable, uint8_t loop_mode, const uint16_t ms4[4])
{
    uint32_t w;
    seeds_trk_cfg_t *sc = &seeds_trk_cfg[ti % NTRK];
    seeds_ensure_cfg(ti);
    sc->wp_auto_traj = enable ? 1u : 0u;
    sc->wp_loop      = (uint8_t)(loop_mode % 3u);
    if (ms4) {
        for (w = 0u; w < 4u; w++)
            sc->wp_ms[w] = (uint16_t)clamp((int32_t)ms4[w], 20, 4000);
    }
}

static void ul_seeds_set_seed_env(uint32_t ti, uint8_t mode, uint8_t decay, uint8_t stereo_spread)
{
    seeds_trk_cfg_t *sc = &seeds_trk_cfg[ti % NTRK];
    seeds_ensure_cfg(ti);
    sc->seed_env_mode = (uint8_t)(mode % SEEDS_ENV_N);
    sc->seed_decay    = decay > 127u ? 127u : decay;
    sc->stereo_spread = stereo_spread > 127u ? 127u : stereo_spread;
}

static void seeds_eval_wp_trk(uint32_t ti, uint32_t topo, float morph01, seeds_wp_t *out)
{
    const seeds_trk_cfg_t *sc = &seeds_trk_cfg[ti % NTRK];
    float pos = seeds_clampf(morph01, 0.0f, 1.0f) * 3.0f;
    uint32_t seg = (uint32_t)pos;
    float frac, t;
    const seeds_wp_t *a, *b;
    uint32_t k;

    if (seg > 2u) seg = 2u;
    frac = pos - (float)seg;
    t = frac * frac * (3.0f - 2.0f * frac);
    if (sc->custom_wp_en) {
        a = &sc->wp[seg];
        b = &sc->wp[seg + 1u];
    } else {
        a = &SEEDS_WP[topo % SEEDS_TOPO_N][seg];
        b = &SEEDS_WP[topo % SEEDS_TOPO_N][seg + 1u];
    }

    for (k = 0; k < SEEDS_OSC_N; k++) {
        out->ratio[k] = a->ratio[k] + t * (b->ratio[k] - a->ratio[k]);
        out->amp[k]   = a->amp[k]   + t * (b->amp[k]   - a->amp[k]);
    }
    out->mod_depth = a->mod_depth + t * (b->mod_depth - a->mod_depth);
    out->color     = a->color     + t * (b->color     - a->color);
}

static void seeds_eval_wp(uint32_t topo, float morph01, seeds_wp_t *out)
{
    float pos = seeds_clampf(morph01, 0.0f, 1.0f) * 3.0f;
    uint32_t seg = (uint32_t)pos;
    float frac, t;
    const seeds_wp_t *a, *b;
    uint32_t k;

    if (seg > 2u) seg = 2u;
    frac = pos - (float)seg;
    t = frac * frac * (3.0f - 2.0f * frac);
    a = &SEEDS_WP[topo % SEEDS_TOPO_N][seg];
    b = &SEEDS_WP[topo % SEEDS_TOPO_N][seg + 1u];

    for (k = 0; k < SEEDS_OSC_N; k++) {
        out->ratio[k] = a->ratio[k] + t * (b->ratio[k] - a->ratio[k]);
        out->amp[k]   = a->amp[k]   + t * (b->amp[k]   - a->amp[k]);
    }
    out->mod_depth = a->mod_depth + t * (b->mod_depth - a->mod_depth);
    out->color     = a->color     + t * (b->color     - a->color);
}

static void seeds_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v);
    seeds_mem_t *sm = (seeds_mem_t *)ENG_MEM(p);
    seeds_vst_t *vs;
    float sc01;
    uint32_t k;

    if (vi >= SEEDS_POLY)
        return;
    seeds_ensure_cfg(p);
    const seeds_trk_cfg_t *sc = &seeds_trk_cfg[p];
    vs = &sm->v[vi];
    memset(vs, 0, sizeof *vs);

    sc01 = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
    for (k = 0; k < SEEDS_OSC_N; k++) {
        vs->ph[k] = seeds_wrap01((float)v->ph[0] * (1.0f / 4294967296.0f) + (float)k * (0.13f + 0.19f * sc01));
        vs->seed_env[k] = (sc->seed_env_mode == SEEDS_ENV_SWELL) ? (k == 0u ? 1.0f : 0.05f) : 1.0f;
    }

    vs->rng = (v->age * 2654435761u) ^ ((p + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x5EED5701u;
    if (!vs->rng)
        vs->rng = 0x5EED5701u;
    vs->inited   = 0u;
    vs->traj_dir = 1u;
    vs->rms_sq   = 0.032f;
    vs->agc_g    = 1.85f;
    vs->agc_tgt  = 1.85f;
}

static void seeds_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    static const float SCAT_CENTS[SEEDS_OSC_N] = { -0.25f, 0.55f, -0.95f, 1.30f };
    static const float SCAT_RATIO[SEEDS_OSC_N] = {  0.000f, 0.007f, -0.010f, 0.015f };
    static const float SEED_PAN[SEEDS_OSC_N]   = { -0.68f, 0.36f, -0.36f, 0.68f };

    uint32_t p_idx = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v);
    seeds_mem_t *sm = (seeds_mem_t *)ENG_MEM(p_idx);
    seeds_vst_t *vs;
    const int16_t *p = t->p;

    if (vi >= SEEDS_POLY || n == 0u || n > CTL)
        return;
    seeds_ensure_cfg(p_idx);
    const seeds_trk_cfg_t *sc = &seeds_trk_cfg[p_idx];
    vs = &sm->v[vi];

    uint32_t topo = (uint32_t)clamp(p[P_E1], 0, SEEDS_TOPO_N - 1);
    uint32_t wave = (uint32_t)clamp(p[P_E7], 0, SEEDS_WAVE_N - 1);

    float morph_t = seeds_clampf(((float)p[P_E0] + (float)(m->shape - (64 << 8)) * (1.0f / 256.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);
    if (sc->wp_auto_traj) {
        uint32_t seg = (uint32_t)vs->traj_phase;
        if (seg > 3u) seg = 3u;
        float dur_s = (float)(sc->wp_ms[seg] ? sc->wp_ms[seg] : 300u) * 0.001f;
        float dph = ((float)n / (float)FS) / dur_s;
        if (sc->wp_loop == 2u) {
            vs->traj_phase += vs->traj_dir ? dph : -dph;
            if (vs->traj_phase >= 3.0f) { vs->traj_phase = 3.0f; vs->traj_dir = 0u; }
            else if (vs->traj_phase <= 0.0f) { vs->traj_phase = 0.0f; vs->traj_dir = 1u; }
        } else if (sc->wp_loop == 1u) {
            vs->traj_phase += dph;
            if (vs->traj_phase >= 4.0f) vs->traj_phase -= 4.0f;
        } else {
            vs->traj_phase += dph;
            if (vs->traj_phase > 3.0f) vs->traj_phase = 3.0f;
        }
        morph_t = seeds_clampf(0.25f * morph_t + vs->traj_phase * (1.0f / 3.0f), 0.0f, 1.0f);
    }

    float scat01  = (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f);
    float dust01  = (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f);
    float res01   = (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f);
    float feedb01 = (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f);

    if (!vs->inited) {
        vs->morph_prev = morph_t;
        vs->inited = 1u;
    }

    /* Per-seed envelope shaping update (block rate) */
    uint8_t senv_mode = sc->seed_env_mode;
    float sdec_01 = (float)sc->seed_decay * (1.0f / 127.0f);
    float dt_blk = (float)n / (float)FS;
    uint32_t k, i;
    for (k = 0u; k < SEEDS_OSC_N; k++) {
        if (senv_mode == SEEDS_ENV_PLUCK) {
            float tau = (0.045f + 0.70f * (1.0f - sdec_01)) / (1.0f + 0.75f * (float)k);
            vs->seed_env[k] *= fm_expf(-dt_blk / tau);
            if (vs->seed_env[k] < 0.08f && k == 0u) vs->seed_env[k] = 0.08f;
        } else if (senv_mode == SEEDS_ENV_SWELL) {
            float tgt = 1.0f;
            float tau = 0.06f + 0.28f * (float)k * (0.4f + sdec_01);
            vs->seed_env[k] += (tgt - vs->seed_env[k]) * (1.0f - fm_expf(-dt_blk / tau));
        } else if (senv_mode == SEEDS_ENV_SPARK) {
            float tau = 0.035f + 0.14f * (1.0f - sdec_01);
            vs->seed_env[k] *= fm_expf(-dt_blk / tau);
            if ((seeds_rng(&vs->rng) & 1023u) < (uint32_t)(18.0f + 120.0f * dust01))
                vs->seed_env[k] = 1.0f;
        } else {
            vs->seed_env[k] = 1.0f;
        }
    }

    seeds_wp_t wp0, wp1;
    seeds_eval_wp_trk(p_idx, topo, vs->morph_prev, &wp0);
    seeds_eval_wp_trk(p_idx, topo, morph_t, &wp1);
    vs->morph_prev = morph_t;

    float inv_n = 1.0f / (float)n;
    float d_ratio[SEEDS_OSC_N], d_amp[SEEDS_OSC_N];
    float ratio[SEEDS_OSC_N], amp[SEEDS_OSC_N];
    for (k = 0; k < SEEDS_OSC_N; k++) {
        ratio[k]   = wp0.ratio[k];
        amp[k]     = wp0.amp[k] * vs->seed_env[k];
        d_ratio[k] = (wp1.ratio[k] - wp0.ratio[k]) * inv_n;
        d_amp[k]   = (wp1.amp[k] * vs->seed_env[k] - amp[k]) * inv_n;
    }
    float mod_d = wp0.mod_depth;
    float d_mod = (wp1.mod_depth - wp0.mod_depth) * inv_n;
    float col   = wp0.color;
    float d_col = (wp1.color - wp0.color) * inv_n;

    uint32_t base_inc = m->inc ? m->inc : 1u;
    float dt_base = (float)base_inc * (0.5f / 4294967296.0f);
    if (dt_base > 0.22f) dt_base = 0.22f;

    /* Per-seed scatter frequency multiplier */
    float scat_mul[SEEDS_OSC_N];
    for (k = 0; k < SEEDS_OSC_N; k++) {
        float cents = SCAT_CENTS[k] * (28.0f * scat01);
        float det = fm_exp2f(cents * (1.0f / 1200.0f));
        scat_mul[k] = det * (1.0f + SCAT_RATIO[k] * scat01);
    }

    /* Key-tracked ZDF SVF coefficients (2x OS: 88.2 kHz) */
    int32_t cut_q8 = (p[P_E4] << 8) + m->cutoff + ((v->pitch16 - 60 * 16) << 2);
    float cut_c = seeds_clampf((float)cut_q8 * (1.0f / 256.0f), 0.0f, 127.0f);
    float fc_hz = 38.0f * fm_exp2f(cut_c * (9.00f / 127.0f));
    if (fc_hz > (float)FS * 0.42f) fc_hz = (float)FS * 0.42f;
    float g_svf = fm_tanf(FM_PI * fc_hz / (2.0f * (float)FS));
    float k_svf = 2.0f - res01 * 1.88f;
    float a1_svf = 1.0f / (1.0f + g_svf * (g_svf + k_svf));
    float a2_svf = g_svf * a1_svf;
    float a3_svf = g_svf * a2_svf;

    /* Dust sparkle resonator coefficients (2x OS) */
    float dust_fc = (dt_base * 2.0f) * (float)FS * (2.8f + 4.2f * morph_t);
    dust_fc = seeds_clampf(dust_fc, 380.0f, (float)FS * 0.36f);
    float dg = fm_tanf(FM_PI * dust_fc / (2.0f * (float)FS));
    float dk = 0.16f;
    float da1 = 1.0f / (1.0f + dg * (dg + dk));
    float da2 = dg * da1;
    float da3 = dg * da2;
    float dust_prob = 0.5f * (0.002f + 0.045f * dust01 * dust01);
    float dust_gain = 0.42f * dust01;

    float svf_s1 = vs->svf_s1, svf_s2 = vs->svf_s2;
    float side_s1 = vs->side_s1, side_s2 = vs->side_s2;
    float dust_s1 = vs->dust_s1, dust_s2 = vs->dust_s2;
    float fb_z = vs->fb_z, fb_dc_x = vs->fb_dc_x, fb_dc_y = vs->fb_dc_y;
    float dc_x = vs->dc_x, dc_y = vs->dc_y;
    float agc = vs->agc_g;
    float dagc = (vs->agc_tgt - agc) * inv_n;
    float blk_sq = 0.0f;
    float spread_w = (float)sc->stereo_spread * (1.0f / 127.0f) * (0.35f + 0.65f * scat01 + 0.35f * dust01);
    int stereo_on = (spread_w > 0.05f);
    int32_t *vside = stereo_on ? ul_voice_side_ptr() : 0;

    for (i = 0; i < n; i++) {
        float dt[SEEDS_OSC_N];
        for (k = 0; k < SEEDS_OSC_N; k++) {
            float dti = dt_base * ratio[k] * scat_mul[k];
            if (dti > 0.24f) dti = 0.24f;
            if (dti < 1e-6f) dti = 1e-6f;
            dt[k] = dti;
        }

        float os2x[2], side2x = 0.0f;
        uint32_t sub;
        for (sub = 0; sub < 2u; sub++) {
            float fb_sig = fb_z * feedb01;
            float sig = 0.0f, grain_side = 0.0f;

            if (topo == SEEDS_TOPO_ADD) {
                float s0 = seeds_wave(vs->ph[0], dt[0], wave);
                float s1 = seeds_wave(vs->ph[1] + fb_sig * 0.12f, dt[1], wave);
                float s2 = seeds_wave(vs->ph[2] - fb_sig * 0.08f, dt[2], wave);
                float s3 = seeds_wave(vs->ph[3] + fb_sig * 0.16f, dt[3], wave);
                float wsum = amp[0] + amp[1] + amp[2] + amp[3];
                float inv_w = (wsum > 0.1f) ? (1.0f / wsum) : 1.0f;
                sig = (amp[0] * s0 + amp[1] * s1 + amp[2] * s2 + amp[3] * s3) * inv_w;
                grain_side = (amp[0]*s0*SEED_PAN[0] + amp[1]*s1*SEED_PAN[1] + amp[2]*s2*SEED_PAN[2] + amp[3]*s3*SEED_PAN[3]) * inv_w;
                if (feedb01 > 0.01f)
                    sig = sig + feedb01 * 0.18f * fm_fold_adaa2(sig * 1.25f, &vs->adaa_fold);
                for (k = 0; k < SEEDS_OSC_N; k++)
                    vs->ph[k] = seeds_wrap01(vs->ph[k] + dt[k]);
            } else if (topo == SEEDS_TOPO_RM) {
                float s0 = seeds_wave(vs->ph[0], dt[0], wave);
                float s1 = seeds_wave(vs->ph[1] + fb_sig * 0.14f, dt[1], wave);
                float s2 = seeds_wave(vs->ph[2], dt[2], wave);
                float s3 = seeds_wave(vs->ph[3] - fb_sig * 0.14f, dt[3], wave);
                float rm1 = s0 * s1;
                float rm2 = s2 * s3;
                float dry = amp[0] * s0 + 0.38f * amp[2] * s2;
                float ring = (amp[1] * rm1 + amp[3] * rm2) * 1.45f;
                sig = ((1.0f - 0.55f * mod_d) * dry + mod_d * ring) * 0.88f;
                grain_side = (amp[0]*s0*SEED_PAN[0] + amp[1]*rm1*SEED_PAN[1] + amp[2]*s2*SEED_PAN[2] + amp[3]*rm2*SEED_PAN[3]) * 0.65f;
                for (k = 0; k < SEEDS_OSC_N; k++)
                    vs->ph[k] = seeds_wrap01(vs->ph[k] + dt[k]);
            } else if (topo == SEEDS_TOPO_FM) {
                float s3 = seeds_wave(vs->ph[3] + fb_sig * 0.28f, dt[3], wave);
                float s2 = seeds_wave(vs->ph[2] + mod_d * 0.15f * amp[3] * s3, dt[2], wave);
                float s1 = seeds_wave(vs->ph[1] + mod_d * 0.19f * amp[2] * s2, dt[1], wave);
                float s0 = seeds_wave(vs->ph[0] + mod_d * 0.23f * amp[1] * s1 + fb_sig * 0.14f, dt[0], wave);
                sig = (amp[0] * s0 + 0.24f * amp[1] * s1 + 0.14f * amp[2] * s2) * 0.85f;
                grain_side = (amp[1]*s1*SEED_PAN[1] + amp[2]*s2*SEED_PAN[2] + amp[3]*s3*SEED_PAN[3]) * 0.45f;
                for (k = 0; k < SEEDS_OSC_N; k++)
                    vs->ph[k] = seeds_wrap01(vs->ph[k] + dt[k]);
            } else {
                /* SEEDS_TOPO_HYBRD: S0 sync master -> S1, S2 FM -> S0/S1, S3 RM with S1 */
                float p0_next = vs->ph[0] + dt[0];
                float p1_next = vs->ph[1] + dt[1];
                float s3 = seeds_wave(vs->ph[3] + fb_sig * 0.20f, dt[3], wave);
                float s2 = seeds_wave(vs->ph[2] - fb_sig * 0.16f, dt[2], wave);
                float s1 = seeds_wave(vs->ph[1] + mod_d * 0.18f * s2, dt[1], wave);
                if (vs->ph[0] > 0.88f)
                    s1 *= (1.0f - vs->ph[0]) * (1.0f / 0.12f);
                float s0 = seeds_wave(vs->ph[0] + mod_d * 0.14f * s2 + fb_sig * 0.14f, dt[0], wave);
                if (p0_next >= 1.0f) {
                    float frac = (p0_next - 1.0f) / (dt[0] > 1e-6f ? dt[0] : 1e-6f);
                    p0_next -= 1.0f;
                    p1_next = seeds_wrap01(frac * dt[1]);
                } else {
                    p1_next = seeds_wrap01(p1_next);
                }
                vs->ph[0] = seeds_wrap01(p0_next);
                vs->ph[1] = p1_next;
                vs->ph[2] = seeds_wrap01(vs->ph[2] + dt[2]);
                vs->ph[3] = seeds_wrap01(vs->ph[3] + dt[3]);
                float rm_hyb = s1 * s3;
                sig = (amp[0] * s0 + 0.64f * amp[1] * s1 + 0.60f * amp[3] * rm_hyb) * 0.82f;
                grain_side = (amp[1]*s1*SEED_PAN[1] + amp[2]*s2*SEED_PAN[2] + amp[3]*rm_hyb*SEED_PAN[3]) * 0.62f;
            }

            /* Micro-impulse / noise sparkle DUST excitation with stereo pan */
            if (dust01 > 0.002f) {
                uint32_t r = seeds_rng(&vs->rng);
                float ur = (float)(r & 0xFFFFu) * (1.0f / 65536.0f);
                float wn = ((int32_t)(r >> 16) - 32768) * (1.0f / 32768.0f);
                float imp = (ur < dust_prob) ? (((r & 0x10000u) ? 1.0f : -1.0f) * (0.45f + 0.55f * dust01)) : 0.0f;
                float din = imp + wn * 0.05f;
                float dv3 = din - dust_s2;
                float dv1 = da1 * dust_s1 + da2 * dv3;
                float dv2 = dust_s2 + da2 * dust_s1 + da3 * dv3;
                dust_s1 = seeds_tanhf((2.0f * dv1 - dust_s1) * 0.85f) * 1.15f;
                dust_s2 = 2.0f * dv2 - dust_s2;
                float dust_out = (dv1 + din * 0.14f) * dust_gain;
                sig += dust_out;
                grain_side += dust_out * ((r & 0x20000u) ? 0.85f : -0.85f);
            }

            /* Cross-seed feedback memory (DC-blocked & softly saturated) */
            {
                float fb_hp = sig - fb_dc_x + 0.9925f * fb_dc_y;
                fb_dc_x = sig;
                fb_dc_y = fb_hp;
                fb_z = seeds_tanhf(fb_hp * 1.25f);
            }

            /* Nonlinear-damped ZDF SVF at 2x OS (lowpass + gentle color presence) */
            {
                float xin = sig * (1.0f + 0.35f * feedb01 + 0.25f * res01);
                float v3 = xin - svf_s2;
                float v1 = a1_svf * svf_s1 + a2_svf * v3;
                float v2 = svf_s2 + a2_svf * svf_s1 + a3_svf * v3;
                float v1_sat = seeds_tanhf(v1 * 0.90f) * 1.11f;
                svf_s1 = 2.0f * v1_sat - svf_s1;
                svf_s2 = 2.0f * v2 - svf_s2;
                float fout = v2 + (0.12f * col * res01) * v1_sat;
                if (sub == 0u) {
                    blk_sq += fout * fout;
                    side2x = grain_side * spread_w;
                } else {
                    side2x = 0.5f * (side2x + grain_side * spread_w);
                }
                os2x[sub] = fm_tanh_adaa2(fout * agc, &vs->adaa_out);
            }
        }

        /* HIIR 2x -> 1x halfband decimation + clean DC blocker (peak < 0.85) */
        {
            float y_lim = dsp_hiir_2x_down(&vs->hiir, os2x[0], os2x[1]);
            float dc = y_lim - dc_x + 0.9965f * dc_y;
            dc_x = y_lim;
            dc_y = dc;
            int32_t samp = (int32_t)(seeds_clampf(dc, -0.96f, 0.96f) * 26800.0f);
            out[i] += voice_amp(samp, m, i);
            if (stereo_on && vside) {
                float sxin = side2x * (1.0f + 0.20f * res01);
                float sv3 = sxin - side_s2;
                float sv1 = a1_svf * side_s1 + a2_svf * sv3;
                float sv2 = side_s2 + a2_svf * side_s1 + a3_svf * sv3;
                side_s1 = fm_clampf(2.0f * sv1 - side_s1, -2.5f, 2.5f);
                side_s2 = fm_clampf(2.0f * sv2 - side_s2, -2.5f, 2.5f);
                float ys = seeds_tanhf(sv2 * agc);
                int32_t ssamp = (int32_t)(seeds_clampf(ys, -0.96f, 0.96f) * 26800.0f);
                vside[i] = voice_amp(ssamp, m, i);
            }
            agc += dagc;
        }

        for (k = 0; k < SEEDS_OSC_N; k++) {
            ratio[k] += d_ratio[k];
            amp[k]   += d_amp[k];
        }
        mod_d += d_mod;
        col   += d_col;
    }
    if (stereo_on)
        ul_voice_side_commit();

    {
        float blk_ms = blk_sq * inv_n;
        if (!(blk_ms >= 0.0f && blk_ms <= 64.0f)) blk_ms = 0.048f;
        vs->rms_sq = seeds_flushf(vs->rms_sq + 0.12f * (blk_ms - vs->rms_sq));
        float rms_est = fm_sqrtf(vs->rms_sq + 1e-6f);
        float tgt = 0.54f / (rms_est > 0.025f ? rms_est : 0.025f);
        vs->agc_tgt = seeds_clampf(tgt, 0.55f, 5.20f);
        vs->agc_g = seeds_flushf(agc);
    }

    vs->svf_s1  = seeds_flushf(svf_s1);
    vs->svf_s2  = seeds_flushf(svf_s2);
    vs->side_s1 = seeds_flushf(side_s1);
    vs->side_s2 = seeds_flushf(side_s2);
    vs->dust_s1 = seeds_flushf(dust_s1);
    vs->dust_s2 = seeds_flushf(dust_s2);
    vs->fb_z    = seeds_flushf(fb_z);
    vs->fb_dc_x = seeds_flushf(fb_dc_x);
    vs->fb_dc_y = seeds_flushf(fb_dc_y);
    vs->dc_x    = seeds_flushf(dc_x);
    vs->dc_y    = seeds_flushf(dc_y);
}

/* ---------------------------------------------------------------------------
 * 24 Diverse Musical Presets (PAD, LEAD, PLUCK, KEYS, FX, BASS) + Universal INIT
 * {MORPH, TOPO, SCATTR, DUST, TONE, RES, FEEDB, WAVE}, {A,D,S,R}, fenv, mono, FX, PAT
 * --------------------------------------------------------------------------- */
static const preset_t SEEDS_PRESETS[24] = {
    { "MORPHING PAD", {  28, SEEDS_TOPO_ADD,   42, 18,  86, 22, 18, SEEDS_WAVE_SINE }, { 22,  92, 116,  84 }, 20, 0, FX( 6, 32, 24, 52), PAT(5) },
    { "SEED CHIMES", {  64, SEEDS_TOPO_FM,    22, 26, 114, 28, 22, SEEDS_WAVE_SINE }, {  0,  86,  62,  68 }, 18, 0, FX( 4, 22, 34, 48), PAT(7) },
    { "SUB ROOT", {  12, SEEDS_TOPO_ADD,   12,  0,  72, 34, 26, SEEDS_WAVE_SSAW }, {  0,  78, 108,  26 }, 42, 1, FX(12, 18,  0,  8), PAT(2) },
    { "HYBRID LEAD", {  76, SEEDS_TOPO_HYBRD, 28,  8,  98, 44, 34, SEEDS_WAVE_SSAW }, {  2,  76, 114,  36 }, 28, 1, FX(12, 20, 24, 26), PAT(4) },
    { "GLASS EP", {  34, SEEDS_TOPO_FM,    16, 12, 108, 18, 14, SEEDS_WAVE_TRI  }, {  0,  84,  76,  54 }, 22, 0, FX( 4, 24, 22, 40), PAT(6) },
    { "DUSTY ATMOSPHERE", {  92, SEEDS_TOPO_RM,    56, 84,  92, 48, 38, SEEDS_WAVE_HARM }, { 26,  94, 108,  82 }, 26, 0, FX( 4, 36, 44, 64), PAT(5) },

    { "VOID PAD", {  56, SEEDS_TOPO_RM,    48, 24,  78, 32, 28, SEEDS_WAVE_SINE }, { 28,  96, 118,  90 }, 22, 0, FX( 6, 38, 30, 58), PAT(5) },
    { "SYNC SOLO LEAD", {  84, SEEDS_TOPO_HYBRD, 24,  4,  94, 52, 40, SEEDS_WAVE_TRI  }, {  0,  74, 108,  34 }, 34, 1, FX(10, 16, 22, 24), PAT(4) },
    { "WOODEN PLUCK", {  22, SEEDS_TOPO_FM,    18, 20,  94, 30, 16, SEEDS_WAVE_TRI  }, {  0,  84,  74,  48 }, 38, 0, FX( 6, 22, 26, 36), PAT(3) },
    { "ACID SEEDS", {  48, SEEDS_TOPO_HYBRD, 14,  6,  76, 76, 54, SEEDS_WAVE_SSAW }, {  0,  78, 102,  24 }, 50, 1, FX(14, 16, 14, 10), PAT(1) },
    { "BELL KEY", {  70, SEEDS_TOPO_RM,    20, 14, 112, 24, 20, SEEDS_WAVE_SINE }, {  0,  88,  68,  66 }, 16, 0, FX( 4, 26, 30, 48), PAT(6) },
    { "SPARKLE FX",  { 112, SEEDS_TOPO_HYBRD, 74, 96, 102, 58, 46, SEEDS_WAVE_HARM }, {  6,  84,  92,  72 }, 30, 0, FX( 4, 32, 48, 60), PAT(13) },

    { "DRIFTING PAD", {  96, SEEDS_TOPO_ADD,   68, 22,  82, 26, 20, SEEDS_WAVE_TRI  }, { 26,  92, 116,  86 }, 24, 0, FX( 4, 40, 28, 56), PAT(5) },
    { "FM LEAD",  {  62, SEEDS_TOPO_FM,    18,  4, 104, 34, 36, SEEDS_WAVE_HARM }, {  0,  74, 110,  38 }, 24, 1, FX( 8, 18, 26, 28), PAT(4) },
    { "KALIMBA",  {  40, SEEDS_TOPO_ADD,   16, 32, 102, 28, 12, SEEDS_WAVE_SINE }, {  0,  84,  68,  50 }, 30, 0, FX( 6, 20, 28, 42), PAT(3) },
    { "FM GROWL",  { 108, SEEDS_TOPO_FM,    22,  8,  78, 48, 64, SEEDS_WAVE_SSAW }, {  0,  78, 106,  28 }, 46, 1, FX(14, 18,  0, 12), PAT(2) },
    { "REED ORGAN", {  50, SEEDS_TOPO_ADD,   26,  6,  90, 20, 24, SEEDS_WAVE_HARM }, {  6,  72, 118,  44 }, 14, 0, FX( 4, 24, 16, 38), PAT(6) },
    { "RING SWARM", { 120, SEEDS_TOPO_RM,    88, 64,  96, 62, 52, SEEDS_WAVE_TRI  }, { 16,  88,  96,  74 }, 28, 0, FX( 4, 34, 42, 58), PAT(13) },

    { "HALO PAD", {  44, SEEDS_TOPO_HYBRD, 54, 28,  84, 30, 22, SEEDS_WAVE_SINE }, { 26,  94, 118,  88 }, 20, 0, FX( 6, 38, 32, 60), PAT(5) },
    { "SAW SING", {  72, SEEDS_TOPO_ADD,   38,  4,  96, 32, 28, SEEDS_WAVE_SSAW }, {  4,  78, 112,  42 }, 26, 0, FX( 6, 26, 24, 34), PAT(4) },
    { "HARP STRINGS", {  36, SEEDS_TOPO_HYBRD, 24, 22, 102, 26, 18, SEEDS_WAVE_TRI  }, {  0,  86,  68,  56 }, 32, 0, FX( 6, 24, 30, 44), PAT(3) },
    { "RING MOD BASS",  {  44, SEEDS_TOPO_RM,    18,  4,  86, 46, 38, SEEDS_WAVE_SSAW }, {  0,  78, 108,  24 }, 48, 1, FX(14, 18,  0, 10), PAT(2) },
    { "TINE CLAVINET", {  42, SEEDS_TOPO_FM,    12, 10, 106, 22, 26, SEEDS_WAVE_HARM }, {  0,  78,  74,  48 }, 24, 0, FX( 4, 20, 24, 36), PAT(6) },
    { "COSMIC",   { 127, SEEDS_TOPO_FM,    82, 76,  94, 54, 48, SEEDS_WAVE_HARM }, { 24,  92, 102,  82 }, 30, 0, FX( 4, 36, 46, 62), PAT(13) },
};

static const engine_t ENG_SEEDS = {
    .name       = "SEEDS",
    .page_title = { "SEED OSC", "SEED FLT" },
    .edit = {
        { "MORPH",  F_PCT,    0, 127,              24, 0,            0 },
        { "TOPO",   F_ENUM,   0, SEEDS_TOPO_N - 1,  0, N_SEEDS_TOPO, 0 },
        { "SCATTR", F_PCT,    0, 127,              20, 0,            0 },
        { "DUST",   F_PCT,    0, 127,              10, 0,            0 },
        { "TONE",   F_CUTOFF, 0, 127,             100, 0,            0 },
        { "RES",    F_PCT,    0, 127,              20, 0,            0 },
        { "FEEDB",  F_PCT,    0, 127,              16, 0,            0 },
        { "WAVE",   F_ENUM,   0, SEEDS_WAVE_N - 1,  0, N_SEEDS_WAVE, 0 },
    },
    .presets  = SEEDS_PRESETS,
    .npresets = NELEM(SEEDS_PRESETS),
    .knob     = { P_E0, P_E2, P_E4, P_E6 },
    .poly     = SEEDS_POLY,
    .mem      = (uint16_t)sizeof(seeds_mem_t),
    .keep     = 0u,
    .note_on  = seeds_note_on,
    .render   = seeds_render,
};

#endif /* UNLEASHED_ENG_SEEDS_C */
