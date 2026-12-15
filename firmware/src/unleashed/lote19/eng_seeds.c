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
    seeds_wp_t wp[4];
    uint16_t   wp_ms[4];
    uint8_t    custom_wp_en;
    uint8_t    wp_auto_traj;
    uint8_t    wp_loop;
    uint8_t    seed_env_mode;
    uint8_t    seed_decay;
    uint8_t    stereo_spread;
} seeds_wp_profile_t;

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

static const seeds_wp_profile_t SEEDS_WP_PROFILES[83];

static void seeds_apply_preset(uint32_t ti, uint32_t pi)
{
    seeds_trk_cfg_t *sc = &seeds_trk_cfg[ti % NTRK];
    uint32_t w;
    seeds_ensure_cfg(ti);
    if (pi >= 83u) {
        sc->custom_wp_en  = 0u;
        sc->wp_auto_traj  = 0u;
        sc->wp_loop       = 1u;
        sc->seed_env_mode = SEEDS_ENV_CLOUD;
        sc->seed_decay    = 64u;
        sc->stereo_spread = 72u;
        for (w = 0u; w < 4u; w++) {
            sc->wp[w]    = SEEDS_WP[SEEDS_TOPO_ADD][w];
            sc->wp_ms[w] = 360u + (uint16_t)(w * 120u);
        }
        return;
    }
    const seeds_wp_profile_t *pr = &SEEDS_WP_PROFILES[pi];
    sc->custom_wp_en  = pr->custom_wp_en ? 1u : 0u;
    sc->wp_auto_traj  = pr->wp_auto_traj ? 1u : 0u;
    sc->wp_loop       = (uint8_t)(pr->wp_loop % 3u);
    sc->seed_env_mode = (uint8_t)(pr->seed_env_mode % SEEDS_ENV_N);
    sc->seed_decay    = pr->seed_decay > 127u ? 127u : pr->seed_decay;
    sc->stereo_spread = pr->stereo_spread > 127u ? 127u : pr->stereo_spread;
    for (w = 0u; w < 4u; w++) {
        sc->wp[w]    = pr->wp[w];
        sc->wp_ms[w] = (uint16_t)clamp((int32_t)pr->wp_ms[w], 20, 4000);
    }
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
 * 80 Diverse Musical Presets
 *   0..23 : Core SEEDS Archetypes
 *   24..35: Particle / Kernel / Resonator Archetypes
 *   36..47: Hybrid Digital & Expressive Archetypes
 *   48..71: Deep Particle / Resonator / Kernels / Binaural / Organic Ambient
 *   72..79: Non-Western / Traditional World Instruments (25% of expansion)
 * {MORPH, TOPO, SCATTR, DUST, TONE, RES, FEEDB, WAVE}, {A,D,S,R}, fenv, mono, FX, PAT
 * --------------------------------------------------------------------------- */
static const preset_t SEEDS_PRESETS[83] = {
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

    /* 24..35: Iridium-Inspired Kernel / Particle / Resonator Archetypes */
    { "QUANTUM KERNEL", {  58, SEEDS_TOPO_FM,    62, 42,  88, 36, 32, SEEDS_WAVE_HARM }, { 24,  96, 114,  88 }, 22, 0, FX( 4, 34, 36, 60), PAT(5) },
    { "PARTICLE MIST",  { 118, SEEDS_TOPO_ADD,   94,112, 104, 52, 44, SEEDS_WAVE_SINE }, { 18,  92,  96,  82 }, 26, 0, FX( 2, 36, 48, 66), PAT(13) },
    { "RESONATOR BOW",  {  44, SEEDS_TOPO_HYBRD, 36, 16,  92, 68, 56, SEEDS_WAVE_TRI  }, { 20,  88, 118,  76 }, 28, 0, FX( 6, 30, 28, 52), PAT(5) },
    { "SOLARIS DRONE",  {  82, SEEDS_TOPO_RM,    30, 10,  96, 42, 48, SEEDS_WAVE_SSAW }, {  4,  78, 114,  38 }, 30, 1, FX(10, 24, 26, 36), PAT(4) },
    { "CRYSTAL MATRIX", {  68, SEEDS_TOPO_FM,    48, 22, 118, 38, 28, SEEDS_WAVE_SINE }, {  0,  86,  54,  64 }, 20, 0, FX( 2, 24, 38, 54), PAT(7) },
    { "SPECTRAL CHOIR", {  38, SEEDS_TOPO_ADD,   52, 28,  86, 46, 22, SEEDS_WAVE_HARM }, { 12,  84, 112,  60 }, 18, 0, FX( 4, 32, 30, 56), PAT(6) },
    { "GLACIAL BELLS",  {  98, SEEDS_TOPO_RM,    34, 18, 116, 30, 26, SEEDS_WAVE_TRI  }, {  0,  92,  48,  74 }, 16, 0, FX( 2, 28, 40, 58), PAT(7) },
    { "QUASAR BASS",    {  32, SEEDS_TOPO_HYBRD, 16,  6,  70, 56, 48, SEEDS_WAVE_SSAW }, {  0,  76, 110,  22 }, 48, 1, FX(14, 14,  0, 10), PAT(2) },
    { "IRON MARIMBA",   {  26, SEEDS_TOPO_FM,    14, 20, 100, 32, 30, SEEDS_WAVE_SINE }, {  0,  82,  64,  46 }, 32, 0, FX( 6, 18, 22, 38), PAT(3) },
    { "NEBULA DRIFT",   { 102, SEEDS_TOPO_HYBRD, 58, 34,  98, 40, 36, SEEDS_WAVE_HARM }, {  6,  80, 110,  44 }, 28, 1, FX( 8, 26, 34, 44), PAT(4) },
    { "KINETIC CLAV",   {  54, SEEDS_TOPO_FM,    12, 14,  92, 44, 42, SEEDS_WAVE_TRI  }, {  0,  78,  98,  24 }, 44, 1, FX(12, 18,  8, 14), PAT(1) },
    { "DARK MATTER FX", { 124, SEEDS_TOPO_RM,   106, 98,  74, 72, 66, SEEDS_WAVE_SSAW }, { 14,  96, 102,  86 }, 36, 0, FX(10, 42, 50, 68), PAT(13) },

    /* 36..47: MiniFreak-Inspired Hybrid Digital & Expressive Freak Archetypes */
    { "SUPERWAVE LEAD", {  88, SEEDS_TOPO_ADD,   40,  6, 108, 38, 30, SEEDS_WAVE_SSAW }, {  0,  74, 118,  32 }, 26, 0, FX( 8, 28, 24, 34), PAT(4) },
    { "KARPLUS FREAK",  {  24, SEEDS_TOPO_HYBRD, 18, 46, 106, 64, 58, SEEDS_WAVE_TRI  }, {  0,  82,  58,  52 }, 34, 0, FX( 4, 20, 28, 42), PAT(3) },
    { "TWO-OP ACID",    {  66, SEEDS_TOPO_FM,    10,  4,  74, 82, 52, SEEDS_WAVE_SSAW }, {  0,  76,  96,  20 }, 54, 1, FX(16, 14, 12,  8), PAT(1) },
    { "MODAL MALLET",   {  52, SEEDS_TOPO_RM,    28, 24, 110, 36, 22, SEEDS_WAVE_SINE }, {  0,  84,  62,  50 }, 28, 0, FX( 4, 22, 26, 44), PAT(6) },
    { "DESTROYER BASS", { 114, SEEDS_TOPO_HYBRD, 24, 18,  72, 60, 70, SEEDS_WAVE_SSAW }, {  0,  78, 108,  22 }, 48, 1, FX(18, 16,  0, 10), PAT(2) },
    { "CHORD STAB",     {  42, SEEDS_TOPO_ADD,   32,  8,  96, 34, 24, SEEDS_WAVE_SSAW }, {  0,  74,  92,  34 }, 38, 0, FX( 8, 22, 24, 32), PAT(6) },
    { "FORMANT TALK",   {  78, SEEDS_TOPO_HYBRD, 44, 14,  90, 70, 38, SEEDS_WAVE_HARM }, {  2,  76, 112,  36 }, 40, 1, FX(10, 20, 22, 26), PAT(4) },
    { "NOISE SWARM",    { 116, SEEDS_TOPO_ADD,   96,120,  84, 54, 48, SEEDS_WAVE_HARM }, { 10,  90,  98,  78 }, 32, 0, FX( 8, 34, 46, 62), PAT(13) },
    { "VIRTUAL BRASS",  {  30, SEEDS_TOPO_ADD,   22,  6,  82, 32, 26, SEEDS_WAVE_SSAW }, { 14,  86, 116,  56 }, 42, 0, FX( 6, 26, 20, 44), PAT(5) },
    { "GLITCH PLUCK",   { 104, SEEDS_TOPO_RM,    64, 72, 114, 48, 44, SEEDS_WAVE_TRI  }, {  0,  78,  42,  46 }, 36, 0, FX( 8, 18, 34, 40), PAT(3) },
    { "CHIP ARPEGGIO",  {  74, SEEDS_TOPO_FM,    16, 40, 118, 24, 34, SEEDS_WAVE_HARM }, {  0,  72,  78,  28 }, 22, 0, FX( 4, 16, 28, 24), PAT(13) },
    { "ANALOG VELVET",  {  20, SEEDS_TOPO_ADD,   30,  8,  78, 28, 18, SEEDS_WAVE_TRI  }, { 24,  94, 120,  86 }, 24, 0, FX( 4, 34, 26, 58), PAT(5) },

    /* 48..71: Particle / Resonator / Kernels / Binaural / Organic Ambient */
    { "PARTICLE CLOUD", {  46, SEEDS_TOPO_ADD,   72, 64,  96, 28, 20, SEEDS_WAVE_SINE }, { 24,  96, 118,  88 }, 18, 0, FX( 4, 38, 42, 64), PAT(5) },
    { "DUST SHIMMER",   {  84, SEEDS_TOPO_ADD,   88, 98, 112, 46, 32, SEEDS_WAVE_HARM }, { 14,  92, 102,  80 }, 24, 0, FX( 2, 36, 48, 66), PAT(13) },
    { "GRANULAR HAZE",  {  62, SEEDS_TOPO_RM,    68, 48,  84, 34, 26, SEEDS_WAVE_TRI  }, { 28,  98, 116,  90 }, 20, 0, FX( 4, 40, 38, 62), PAT(5) },
    { "MICRO SPARKS",   {  72, SEEDS_TOPO_FM,    54, 82, 116, 36, 28, SEEDS_WAVE_SINE }, {  0,  84,  68,  62 }, 26, 0, FX( 4, 26, 40, 56), PAT(7) },
    { "AMBIENT DRIFT",  {  36, SEEDS_TOPO_HYBRD, 58, 34,  88, 32, 24, SEEDS_WAVE_SINE }, { 32,  98, 120,  92 }, 18, 0, FX( 4, 38, 36, 66), PAT(5) },
    { "CELLULAR RAIN",  { 108, SEEDS_TOPO_RM,    78, 88, 106, 52, 40, SEEDS_WAVE_HARM }, {  8,  90,  96,  78 }, 28, 0, FX( 4, 34, 46, 64), PAT(13) },

    { "MODAL RESONATOR",{  52, SEEDS_TOPO_HYBRD, 24, 26, 102, 68, 46, SEEDS_WAVE_TRI  }, {  0,  86,  76,  54 }, 32, 0, FX( 6, 22, 28, 48), PAT(6) },
    { "GLASS RESONANCE",{  40, SEEDS_TOPO_FM,    36, 18, 110, 62, 34, SEEDS_WAVE_SINE }, { 20,  94, 114,  84 }, 22, 0, FX( 2, 34, 38, 60), PAT(5) },
    { "STRING BODY",    {  34, SEEDS_TOPO_ADD,   20, 22,  98, 44, 30, SEEDS_WAVE_SSAW }, {  0,  84,  68,  52 }, 36, 0, FX( 6, 20, 24, 44), PAT(3) },
    { "SUB RESONATOR",  {  28, SEEDS_TOPO_HYBRD, 14,  4,  74, 58, 44, SEEDS_WAVE_SSAW }, {  0,  78, 110,  24 }, 46, 1, FX(12, 16,  0, 10), PAT(2) },
    { "STEEL PLATE",    {  90, SEEDS_TOPO_RM,    42, 32, 108, 66, 52, SEEDS_WAVE_TRI  }, {  2,  88,  82,  70 }, 30, 0, FX( 6, 28, 42, 62), PAT(13) },
    { "PIPE ORGANISM",  {  48, SEEDS_TOPO_ADD,   34, 28,  92, 30, 22, SEEDS_WAVE_HARM }, { 10,  80, 116,  54 }, 20, 0, FX( 4, 28, 24, 48), PAT(6) },

    { "KERNEL CASCADE", {  66, SEEDS_TOPO_FM,    22,  6, 104, 38, 42, SEEDS_WAVE_SINE }, {  2,  76, 112,  40 }, 28, 1, FX( 8, 22, 28, 34), PAT(4) },
    { "KERNEL BELLS",   {  58, SEEDS_TOPO_FM,    28, 16, 118, 34, 26, SEEDS_WAVE_SINE }, {  0,  88,  66,  66 }, 18, 0, FX( 2, 26, 36, 56), PAT(7) },
    { "KERNEL SUB BASS",{  24, SEEDS_TOPO_FM,    10,  2,  70, 42, 48, SEEDS_WAVE_SSAW }, {  0,  76, 108,  22 }, 44, 1, FX(14, 14,  0,  8), PAT(2) },
    { "PHASE KERNEL",   {  78, SEEDS_TOPO_HYBRD, 26,  8,  98, 50, 38, SEEDS_WAVE_HARM }, {  0,  74, 110,  36 }, 34, 1, FX(10, 18, 24, 28), PAT(4) },
    { "DARK KERNEL",    {  96, SEEDS_TOPO_RM,    20, 10,  76, 54, 58, SEEDS_WAVE_SSAW }, {  0,  80, 106,  28 }, 48, 1, FX(14, 16,  8, 14), PAT(2) },
    { "FRACTAL KERNELS",{ 110, SEEDS_TOPO_FM,    76, 68, 102, 58, 54, SEEDS_WAVE_HARM }, { 12,  92,  98,  78 }, 32, 0, FX( 6, 36, 46, 64), PAT(13) },

    { "BINAURAL BREATH",{  42, SEEDS_TOPO_ADD,   66, 22,  86, 24, 16, SEEDS_WAVE_SINE }, { 30,  96, 120,  92 }, 16, 0, FX( 2, 42, 34, 64), PAT(5) },
    { "BINAURAL HORIZON",{ 60, SEEDS_TOPO_RM,    62, 18,  88, 28, 20, SEEDS_WAVE_TRI  }, { 26,  94, 118,  88 }, 20, 0, FX( 4, 42, 36, 62), PAT(5) },
    { "ORGANIC MOSS",   {  32, SEEDS_TOPO_ADD,   46, 26,  78, 32, 18, SEEDS_WAVE_TRI  }, { 24,  92, 116,  84 }, 22, 0, FX( 4, 34, 28, 58), PAT(5) },
    { "FOREST CANOPY",  {  54, SEEDS_TOPO_HYBRD, 44, 30,  96, 34, 24, SEEDS_WAVE_SINE }, { 10,  88, 102,  62 }, 24, 0, FX( 4, 32, 32, 56), PAT(6) },
    { "TIDAL PULSE",    {  48, SEEDS_TOPO_ADD,   24,  6,  80, 44, 34, SEEDS_WAVE_SSAW }, {  6,  82, 112,  34 }, 42, 1, FX(10, 22, 14, 18), PAT(2) },
    { "SOLAR WIND",     {  86, SEEDS_TOPO_RM,    48, 24, 100, 40, 32, SEEDS_WAVE_HARM }, {  8,  80, 114,  48 }, 28, 0, FX( 6, 30, 32, 52), PAT(4) },

    /* 72..79: Non-Western / Traditional World Instruments (8 of 32 = 25%) */
    { "ANDEAN ZAMPONA", {  38, SEEDS_TOPO_ADD,   22, 38,  94, 26, 14, SEEDS_WAVE_TRI  }, {  8,  78, 112,  46 }, 24, 0, FX( 4, 20, 28, 50), PAT(4) },
    { "CHARANGO PLUCK", {  30, SEEDS_TOPO_HYBRD, 18, 24, 108, 32, 22, SEEDS_WAVE_TRI  }, {  0,  82,  64,  48 }, 34, 0, FX( 4, 18, 24, 42), PAT(3) },
    { "KORA HARP",      {  26, SEEDS_TOPO_ADD,   16, 18, 104, 28, 16, SEEDS_WAVE_SINE }, {  0,  86,  66,  54 }, 30, 0, FX( 4, 22, 28, 46), PAT(3) },
    { "BALAFON KEYS",   {  44, SEEDS_TOPO_FM,    14, 20, 102, 34, 24, SEEDS_WAVE_SINE }, {  0,  84,  62,  48 }, 32, 0, FX( 6, 18, 24, 42), PAT(6) },
    { "SHAKUHACHI WIND",{  52, SEEDS_TOPO_ADD,   20, 44,  92, 36, 18, SEEDS_WAVE_TRI  }, { 10,  80, 110,  48 }, 26, 0, FX( 4, 18, 30, 52), PAT(4) },
    { "KOTO SILK",      {  36, SEEDS_TOPO_HYBRD, 16, 22, 106, 38, 28, SEEDS_WAVE_HARM }, {  0,  84,  64,  52 }, 36, 0, FX( 4, 16, 26, 44), PAT(3) },
    { "TANPURA DRONE",  {  50, SEEDS_TOPO_HYBRD, 38, 14,  94, 46, 38, SEEDS_WAVE_SSAW }, { 22,  94, 118,  82 }, 24, 0, FX( 6, 28, 32, 58), PAT(5) },
    { "GAMELAN BRONZE", {  64, SEEDS_TOPO_RM,    32, 16, 114, 40, 30, SEEDS_WAVE_SINE }, {  0,  88,  70,  64 }, 22, 0, FX( 4, 24, 34, 56), PAT(6) },
    /* 80..82 (+3): Cosmic Horror / Eldritch Monster Presets */
    { "COSMIC:R'LYEH WAKE",  {  46, SEEDS_TOPO_HYBRD, 58, 28,  76, 48, 52, SEEDS_WAVE_SSAW }, { 42,  98, 122,  94 }, 18, 0, FX( 6, 36, 44, 76), PAT(5)  },
    { "COSMIC:NYARLATHOTEP", {  72, SEEDS_TOPO_RM,    76, 54,  88, 56, 58, SEEDS_WAVE_HARM }, { 34,  96, 120,  90 }, 24, 0, FX( 8, 38, 46, 74), PAT(13) },
    { "COSMIC:HASTUR VOID",  {  54, SEEDS_TOPO_FM,    64, 38,  82, 42, 46, SEEDS_WAVE_TRI  }, { 48,  98, 124,  96 }, 16, 0, FX( 4, 40, 48, 80), PAT(5)  },
};

/* Per-preset 4-waypoint (A->B->C->D) profiles, trajectories, seed envelopes & stereo spread */
#define SWP_W(r0,r1,r2,r3, a0,a1,a2,a3, md, col) { { r0, r1, r2, r3 }, { a0, a1, a2, a3 }, md, col }
static const seeds_wp_profile_t SEEDS_WP_PROFILES[83] = {
    /* 00 MORPHING PAD */
    { { SWP_W(1.00f,0.50f,2.00f,3.00f, 0.85f,0.48f,0.22f,0.10f, 0.15f,0.20f),
        SWP_W(1.00f,1.50f,2.00f,4.00f, 0.72f,0.54f,0.46f,0.26f, 0.35f,0.45f),
        SWP_W(1.00f,3.00f,5.00f,7.00f, 0.62f,0.52f,0.40f,0.28f, 0.55f,0.72f),
        SWP_W(1.00f,2.00f,4.03f,6.07f, 0.50f,0.44f,0.52f,0.46f, 0.80f,0.95f) },
      { 360u, 480u, 600u, 720u }, 0u, 0u, 1u, SEEDS_ENV_CLOUD, 64u, 96u },
    /* 01 SEED CHIMES */
    { { SWP_W(1.00f,2.00f,3.01f,5.42f, 0.84f,0.56f,0.42f,0.34f, 0.36f,0.38f),
        SWP_W(1.00f,2.76f,4.18f,7.12f, 0.72f,0.62f,0.48f,0.42f, 0.62f,0.62f),
        SWP_W(1.00f,3.14f,5.08f,8.25f, 0.64f,0.54f,0.52f,0.48f, 0.82f,0.82f),
        SWP_W(1.00f,2.00f,4.02f,6.04f, 0.76f,0.48f,0.38f,0.28f, 0.48f,0.70f) },
      { 240u, 380u, 520u, 680u }, 1u, 1u, 0u, SEEDS_ENV_PLUCK, 52u, 92u },
    /* 02 SUB ROOT */
    { { SWP_W(0.50f,1.00f,1.50f,2.00f, 0.90f,0.64f,0.28f,0.16f, 0.14f,0.18f),
        SWP_W(0.50f,1.00f,2.00f,3.00f, 0.86f,0.60f,0.38f,0.24f, 0.24f,0.34f),
        SWP_W(0.50f,1.00f,3.00f,4.00f, 0.82f,0.58f,0.44f,0.32f, 0.36f,0.52f),
        SWP_W(0.50f,1.00f,2.01f,4.02f, 0.78f,0.62f,0.48f,0.36f, 0.48f,0.68f) },
      { 300u, 300u, 300u, 300u }, 1u, 0u, 0u, SEEDS_ENV_CLOUD, 64u, 24u },
    /* 03 HYBRID LEAD */
    { { SWP_W(1.00f,1.50f,2.00f,0.50f, 0.82f,0.54f,0.36f,0.28f, 0.34f,0.32f),
        SWP_W(1.00f,2.00f,2.50f,3.00f, 0.74f,0.64f,0.46f,0.38f, 0.62f,0.58f),
        SWP_W(1.00f,3.00f,2.00f,4.00f, 0.66f,0.70f,0.56f,0.48f, 0.84f,0.78f),
        SWP_W(1.00f,4.50f,3.00f,5.02f, 0.58f,0.76f,0.64f,0.56f, 0.92f,0.94f) },
      { 260u, 340u, 420u, 500u }, 1u, 0u, 0u, SEEDS_ENV_CLOUD, 64u, 58u },
    /* 04 GLASS EP */
    { { SWP_W(1.00f,2.00f,4.00f,7.00f, 0.88f,0.44f,0.26f,0.18f, 0.32f,0.30f),
        SWP_W(1.00f,1.00f,3.00f,9.00f, 0.82f,0.52f,0.34f,0.26f, 0.54f,0.52f),
        SWP_W(1.00f,2.00f,5.00f,11.0f, 0.76f,0.58f,0.40f,0.32f, 0.74f,0.74f),
        SWP_W(1.00f,0.50f,2.00f,6.00f, 0.72f,0.62f,0.46f,0.38f, 0.86f,0.88f) },
      { 280u, 360u, 440u, 520u }, 1u, 0u, 0u, SEEDS_ENV_PLUCK, 44u, 78u },
    /* 05 DUSTY ATMOSPHERE */
    { { SWP_W(1.00f,0.50f,1.50f,2.42f, 0.76f,0.48f,0.42f,0.34f, 0.36f,0.32f),
        SWP_W(1.00f,1.62f,2.50f,3.84f, 0.64f,0.62f,0.52f,0.48f, 0.64f,0.58f),
        SWP_W(1.00f,2.38f,3.50f,5.16f, 0.56f,0.68f,0.56f,0.58f, 0.86f,0.82f),
        SWP_W(1.00f,1.98f,2.99f,4.12f, 0.62f,0.58f,0.50f,0.46f, 0.72f,0.74f) },
      { 640u, 820u, 960u, 780u }, 1u, 1u, 2u, SEEDS_ENV_SPARK, 56u, 114u },
    /* 06 VOID PAD */
    { { SWP_W(0.50f,1.00f,1.49f,2.01f, 0.82f,0.54f,0.40f,0.28f, 0.28f,0.26f),
        SWP_W(0.50f,1.01f,2.00f,3.02f, 0.72f,0.62f,0.48f,0.42f, 0.54f,0.52f),
        SWP_W(1.00f,1.50f,2.41f,3.82f, 0.64f,0.68f,0.56f,0.52f, 0.78f,0.76f),
        SWP_W(0.50f,0.71f,2.00f,4.18f, 0.58f,0.72f,0.52f,0.60f, 0.88f,0.90f) },
      { 820u, 940u, 1100u, 900u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 48u, 116u },
    /* 07 SYNC SOLO LEAD */
    { { SWP_W(1.00f,1.40f,2.00f,0.50f, 0.80f,0.58f,0.34f,0.26f, 0.42f,0.36f),
        SWP_W(1.00f,2.60f,1.50f,2.00f, 0.70f,0.68f,0.48f,0.38f, 0.68f,0.60f),
        SWP_W(1.00f,3.60f,2.00f,3.00f, 0.62f,0.76f,0.58f,0.48f, 0.88f,0.82f),
        SWP_W(1.00f,4.90f,3.00f,4.15f, 0.54f,0.82f,0.64f,0.58f, 0.95f,0.96f) },
      { 260u, 340u, 420u, 500u }, 1u, 0u, 0u, SEEDS_ENV_CLOUD, 64u, 54u },
    /* 08 WOODEN PLUCK */
    { { SWP_W(1.00f,2.00f,3.00f,4.00f, 0.90f,0.42f,0.28f,0.16f, 0.34f,0.32f),
        SWP_W(1.00f,2.56f,3.92f,5.18f, 0.84f,0.52f,0.36f,0.24f, 0.56f,0.54f),
        SWP_W(1.00f,3.00f,5.00f,7.00f, 0.78f,0.60f,0.44f,0.32f, 0.74f,0.74f),
        SWP_W(1.00f,1.50f,2.50f,4.50f, 0.72f,0.64f,0.48f,0.38f, 0.84f,0.86f) },
      { 200u, 280u, 360u, 440u }, 1u, 0u, 0u, SEEDS_ENV_PLUCK, 74u, 72u },
    /* 09 ACID SEEDS */
    { { SWP_W(1.00f,1.00f,2.00f,0.50f, 0.84f,0.56f,0.32f,0.28f, 0.38f,0.40f),
        SWP_W(1.00f,2.00f,1.50f,2.50f, 0.74f,0.66f,0.44f,0.38f, 0.66f,0.64f),
        SWP_W(1.00f,3.00f,2.00f,3.50f, 0.64f,0.74f,0.54f,0.48f, 0.88f,0.84f),
        SWP_W(1.00f,4.50f,3.00f,5.00f, 0.56f,0.80f,0.62f,0.58f, 0.96f,0.96f) },
      { 220u, 280u, 340u, 400u }, 1u, 0u, 0u, SEEDS_ENV_CLOUD, 72u, 28u },
    /* 10 BELL KEY */
    { { SWP_W(1.00f,2.00f,3.50f,5.12f, 0.86f,0.46f,0.34f,0.24f, 0.34f,0.30f),
        SWP_W(1.00f,2.41f,4.02f,6.18f, 0.76f,0.58f,0.42f,0.34f, 0.58f,0.54f),
        SWP_W(1.00f,3.00f,4.88f,7.24f, 0.66f,0.64f,0.48f,0.44f, 0.78f,0.78f),
        SWP_W(1.00f,2.00f,3.00f,6.00f, 0.72f,0.56f,0.44f,0.38f, 0.68f,0.84f) },
      { 240u, 320u, 420u, 520u }, 1u, 0u, 0u, SEEDS_ENV_PLUCK, 48u, 88u },
    /* 11 SPARKLE FX */
    { { SWP_W(1.00f,2.00f,4.00f,6.00f, 0.72f,0.54f,0.46f,0.38f, 0.42f,0.44f),
        SWP_W(1.00f,2.75f,4.50f,7.20f, 0.64f,0.62f,0.54f,0.48f, 0.68f,0.68f),
        SWP_W(1.00f,3.50f,5.25f,8.40f, 0.56f,0.68f,0.60f,0.56f, 0.86f,0.88f),
        SWP_W(1.00f,2.50f,4.00f,6.50f, 0.64f,0.60f,0.52f,0.46f, 0.74f,0.78f) },
      { 360u, 460u, 560u, 480u }, 1u, 1u, 2u, SEEDS_ENV_SPARK, 62u, 118u },
    /* 12 DRIFTING PAD */
    { { SWP_W(1.00f,0.50f,1.50f,2.00f, 0.84f,0.52f,0.32f,0.20f, 0.20f,0.24f),
        SWP_W(1.00f,1.50f,2.00f,3.00f, 0.74f,0.58f,0.44f,0.34f, 0.42f,0.48f),
        SWP_W(1.00f,2.00f,3.00f,4.02f, 0.64f,0.60f,0.50f,0.42f, 0.64f,0.72f),
        SWP_W(1.00f,1.01f,2.50f,5.02f, 0.58f,0.54f,0.52f,0.46f, 0.78f,0.88f) },
      { 780u, 960u, 1120u, 920u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 44u, 112u },
    /* 13 FM LEAD */
    { { SWP_W(1.00f,2.00f,1.00f,3.00f, 0.88f,0.38f,0.22f,0.14f, 0.36f,0.32f),
        SWP_W(1.00f,1.00f,2.00f,4.00f, 0.82f,0.52f,0.36f,0.24f, 0.66f,0.56f),
        SWP_W(1.00f,3.00f,5.00f,7.00f, 0.76f,0.66f,0.48f,0.36f, 0.90f,0.80f),
        SWP_W(1.00f,0.50f,2.00f,5.00f, 0.70f,0.76f,0.58f,0.46f, 1.04f,0.94f) },
      { 260u, 320u, 400u, 480u }, 1u, 0u, 0u, SEEDS_ENV_CLOUD, 64u, 52u },
    /* 14 KALIMBA */
    { { SWP_W(1.00f,2.00f,3.00f,4.00f, 0.90f,0.44f,0.22f,0.14f, 0.22f,0.28f),
        SWP_W(1.00f,2.54f,3.96f,5.48f, 0.84f,0.52f,0.30f,0.20f, 0.38f,0.46f),
        SWP_W(1.00f,3.00f,4.50f,6.20f, 0.78f,0.56f,0.36f,0.26f, 0.52f,0.64f),
        SWP_W(1.00f,2.00f,3.00f,5.00f, 0.74f,0.50f,0.32f,0.24f, 0.44f,0.72f) },
      { 180u, 260u, 340u, 420u }, 1u, 0u, 0u, SEEDS_ENV_PLUCK, 68u, 78u },
    /* 15 FM GROWL */
    { { SWP_W(0.50f,1.00f,1.50f,2.00f, 0.88f,0.42f,0.26f,0.18f, 0.44f,0.34f),
        SWP_W(0.50f,1.00f,2.00f,3.00f, 0.82f,0.58f,0.38f,0.28f, 0.78f,0.60f),
        SWP_W(0.50f,1.50f,3.00f,4.50f, 0.76f,0.70f,0.50f,0.40f, 1.02f,0.84f),
        SWP_W(0.50f,2.00f,4.00f,6.00f, 0.70f,0.78f,0.58f,0.48f, 1.14f,0.98f) },
      { 260u, 320u, 380u, 440u }, 1u, 0u, 0u, SEEDS_ENV_CLOUD, 64u, 26u },
    /* 16 REED ORGAN */
    { { SWP_W(0.50f,1.00f,2.00f,3.00f, 0.82f,0.62f,0.38f,0.22f, 0.24f,0.28f),
        SWP_W(0.50f,1.00f,3.00f,5.00f, 0.76f,0.64f,0.46f,0.32f, 0.42f,0.48f),
        SWP_W(1.00f,2.00f,4.00f,6.00f, 0.70f,0.60f,0.50f,0.38f, 0.58f,0.68f),
        SWP_W(1.00f,1.50f,3.00f,5.00f, 0.66f,0.58f,0.48f,0.42f, 0.72f,0.84f) },
      { 360u, 440u, 520u, 600u }, 1u, 0u, 0u, SEEDS_ENV_CLOUD, 64u, 74u },
    /* 17 RING SWARM */
    { { SWP_W(1.00f,1.35f,2.00f,3.10f, 0.70f,0.56f,0.42f,0.36f, 0.46f,0.38f),
        SWP_W(1.00f,1.82f,2.60f,4.12f, 0.60f,0.64f,0.50f,0.46f, 0.72f,0.64f),
        SWP_W(1.00f,2.41f,3.20f,5.28f, 0.52f,0.72f,0.56f,0.58f, 0.92f,0.88f),
        SWP_W(1.00f,1.62f,2.24f,3.72f, 0.60f,0.62f,0.48f,0.44f, 0.70f,0.76f) },
      { 480u, 620u, 760u, 580u }, 1u, 1u, 2u, SEEDS_ENV_SPARK, 58u, 120u },
    /* 18 HALO PAD */
    { { SWP_W(1.00f,1.50f,2.00f,0.50f, 0.80f,0.54f,0.36f,0.28f, 0.30f,0.28f),
        SWP_W(1.00f,2.00f,2.50f,3.00f, 0.70f,0.62f,0.48f,0.42f, 0.56f,0.54f),
        SWP_W(1.00f,2.50f,3.00f,4.02f, 0.62f,0.68f,0.56f,0.50f, 0.78f,0.78f),
        SWP_W(1.00f,1.99f,3.01f,5.02f, 0.56f,0.64f,0.58f,0.54f, 0.86f,0.92f) },
      { 760u, 940u, 1080u, 880u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 42u, 118u },
    /* 19 SAW SING */
    { { SWP_W(1.00f,0.996f,2.00f,3.00f, 0.84f,0.62f,0.34f,0.22f, 0.24f,0.30f),
        SWP_W(1.00f,1.004f,2.01f,4.00f, 0.76f,0.66f,0.44f,0.32f, 0.46f,0.52f),
        SWP_W(1.00f,1.500f,3.00f,5.00f, 0.68f,0.62f,0.50f,0.38f, 0.68f,0.74f),
        SWP_W(1.00f,2.004f,4.00f,6.00f, 0.62f,0.58f,0.52f,0.46f, 0.82f,0.90f) },
      { 360u, 480u, 600u, 720u }, 1u, 0u, 0u, SEEDS_ENV_CLOUD, 64u, 76u },
    /* 20 HARP STRINGS */
    { { SWP_W(1.00f,2.00f,3.00f,4.00f, 0.86f,0.52f,0.32f,0.20f, 0.28f,0.28f),
        SWP_W(1.00f,1.50f,2.00f,3.00f, 0.78f,0.60f,0.42f,0.30f, 0.48f,0.50f),
        SWP_W(1.00f,2.00f,3.00f,5.00f, 0.70f,0.64f,0.48f,0.38f, 0.68f,0.72f),
        SWP_W(1.00f,2.50f,4.00f,6.00f, 0.64f,0.68f,0.54f,0.44f, 0.82f,0.88f) },
      { 220u, 320u, 420u, 520u }, 1u, 0u, 0u, SEEDS_ENV_PLUCK, 52u, 84u },
    /* 21 RING MOD BASS */
    { { SWP_W(0.50f,1.00f,1.50f,2.00f, 0.86f,0.48f,0.30f,0.22f, 0.32f,0.28f),
        SWP_W(0.50f,1.50f,2.00f,3.00f, 0.76f,0.58f,0.42f,0.36f, 0.58f,0.54f),
        SWP_W(0.50f,2.00f,2.50f,3.80f, 0.68f,0.66f,0.48f,0.46f, 0.78f,0.76f),
        SWP_W(0.50f,0.75f,1.50f,4.50f, 0.62f,0.72f,0.52f,0.56f, 0.90f,0.92f) },
      { 240u, 320u, 400u, 480u }, 1u, 0u, 0u, SEEDS_ENV_CLOUD, 64u, 24u },
    /* 22 TINE CLAVINET */
    { { SWP_W(1.00f,2.00f,3.00f,5.00f, 0.88f,0.42f,0.26f,0.16f, 0.34f,0.32f),
        SWP_W(1.00f,1.00f,2.00f,4.00f, 0.82f,0.54f,0.36f,0.26f, 0.62f,0.56f),
        SWP_W(1.00f,3.00f,5.00f,7.00f, 0.76f,0.64f,0.46f,0.36f, 0.84f,0.78f),
        SWP_W(1.00f,2.00f,4.00f,6.00f, 0.72f,0.70f,0.52f,0.44f, 0.94f,0.90f) },
      { 180u, 240u, 320u, 400u }, 1u, 0u, 0u, SEEDS_ENV_PLUCK, 70u, 64u },
    /* 23 COSMIC */
    { { SWP_W(1.00f,1.618f,2.718f,4.236f, 0.78f,0.54f,0.42f,0.34f, 0.44f,0.42f),
        SWP_W(1.00f,2.236f,3.618f,5.854f, 0.70f,0.64f,0.50f,0.44f, 0.76f,0.68f),
        SWP_W(1.00f,2.828f,4.472f,7.071f, 0.64f,0.72f,0.58f,0.52f, 1.02f,0.90f),
        SWP_W(1.00f,1.732f,3.141f,5.196f, 0.68f,0.66f,0.52f,0.46f, 0.86f,0.82f) },
      { 560u, 720u, 880u, 680u }, 1u, 1u, 2u, SEEDS_ENV_SPARK, 50u, 122u },

    /* 24..35: Kernel / Particle / Resonator Archetypes */
    /* 24 QUANTUM KERNEL */
    { { SWP_W(1.00f,2.00f,3.00f,4.00f, 0.84f,0.44f,0.28f,0.18f, 0.38f,0.34f),
        SWP_W(1.00f,1.50f,2.50f,5.00f, 0.76f,0.56f,0.40f,0.30f, 0.68f,0.58f),
        SWP_W(1.00f,3.00f,5.00f,7.00f, 0.68f,0.66f,0.50f,0.40f, 0.92f,0.80f),
        SWP_W(1.00f,2.00f,4.00f,6.04f, 0.72f,0.62f,0.46f,0.38f, 0.84f,0.88f) },
      { 720u, 880u, 1020u, 840u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 48u, 108u },
    /* 25 PARTICLE MIST */
    { { SWP_W(1.00f,1.50f,2.00f,4.00f, 0.74f,0.52f,0.44f,0.38f, 0.28f,0.36f),
        SWP_W(1.00f,2.00f,3.01f,5.03f, 0.66f,0.60f,0.52f,0.46f, 0.48f,0.62f),
        SWP_W(1.00f,2.50f,4.02f,6.05f, 0.58f,0.64f,0.56f,0.52f, 0.68f,0.84f),
        SWP_W(1.00f,1.99f,3.00f,4.98f, 0.64f,0.58f,0.50f,0.44f, 0.52f,0.74f) },
      { 540u, 680u, 820u, 660u }, 1u, 1u, 2u, SEEDS_ENV_SPARK, 56u, 122u },
    /* 26 RESONATOR BOW */
    { { SWP_W(1.00f,2.00f,3.00f,4.00f, 0.80f,0.58f,0.38f,0.26f, 0.34f,0.30f),
        SWP_W(1.00f,2.01f,3.02f,5.03f, 0.72f,0.66f,0.48f,0.38f, 0.58f,0.56f),
        SWP_W(1.00f,1.50f,3.00f,6.00f, 0.64f,0.72f,0.56f,0.48f, 0.80f,0.78f),
        SWP_W(1.00f,2.00f,4.00f,7.00f, 0.58f,0.76f,0.60f,0.54f, 0.88f,0.92f) },
      { 680u, 840u, 960u, 800u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 44u, 98u },
    /* 27 SOLARIS DRONE */
    { { SWP_W(0.50f,1.00f,1.50f,2.00f, 0.82f,0.52f,0.38f,0.28f, 0.38f,0.32f),
        SWP_W(0.50f,1.01f,2.00f,3.01f, 0.72f,0.62f,0.48f,0.40f, 0.64f,0.58f),
        SWP_W(1.00f,1.50f,2.50f,3.50f, 0.64f,0.68f,0.56f,0.48f, 0.84f,0.82f),
        SWP_W(0.50f,1.50f,2.01f,3.99f, 0.68f,0.64f,0.52f,0.44f, 0.76f,0.74f) },
      { 760u, 920u, 1040u, 860u }, 1u, 1u, 2u, SEEDS_ENV_CLOUD, 64u, 86u },
    /* 28 CRYSTAL MATRIX */
    { { SWP_W(1.00f,2.00f,4.00f,6.00f, 0.86f,0.48f,0.34f,0.24f, 0.36f,0.36f),
        SWP_W(1.00f,2.76f,5.12f,7.48f, 0.78f,0.58f,0.44f,0.34f, 0.64f,0.62f),
        SWP_W(1.00f,3.41f,6.18f,9.02f, 0.70f,0.64f,0.50f,0.42f, 0.84f,0.84f),
        SWP_W(1.00f,2.00f,4.02f,8.04f, 0.74f,0.56f,0.42f,0.36f, 0.70f,0.78f) },
      { 260u, 360u, 480u, 600u }, 1u, 1u, 0u, SEEDS_ENV_PLUCK, 46u, 102u },
    /* 29 SPECTRAL CHOIR */
    { { SWP_W(1.00f,1.003f,2.00f,3.00f, 0.82f,0.62f,0.38f,0.22f, 0.24f,0.28f),
        SWP_W(1.00f,0.997f,2.01f,4.00f, 0.74f,0.66f,0.48f,0.34f, 0.44f,0.52f),
        SWP_W(1.00f,1.500f,3.00f,5.00f, 0.66f,0.62f,0.52f,0.42f, 0.64f,0.74f),
        SWP_W(1.00f,2.002f,3.99f,6.01f, 0.62f,0.58f,0.50f,0.46f, 0.74f,0.86f) },
      { 680u, 840u, 960u, 820u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 40u, 110u },
    /* 30 GLACIAL BELLS */
    { { SWP_W(1.00f,2.00f,3.14f,5.40f, 0.82f,0.50f,0.38f,0.28f, 0.36f,0.34f),
        SWP_W(1.00f,2.41f,4.12f,6.84f, 0.72f,0.60f,0.46f,0.38f, 0.62f,0.60f),
        SWP_W(1.00f,2.92f,5.04f,8.16f, 0.62f,0.66f,0.52f,0.46f, 0.82f,0.82f),
        SWP_W(1.00f,2.00f,4.02f,6.04f, 0.68f,0.56f,0.44f,0.36f, 0.68f,0.74f) },
      { 320u, 440u, 560u, 680u }, 1u, 1u, 0u, SEEDS_ENV_PLUCK, 40u, 104u },
    /* 31 QUASAR BASS */
    { { SWP_W(0.50f,1.00f,1.50f,2.00f, 0.86f,0.54f,0.30f,0.20f, 0.34f,0.30f),
        SWP_W(0.50f,1.00f,2.00f,3.00f, 0.78f,0.64f,0.42f,0.30f, 0.62f,0.56f),
        SWP_W(0.50f,2.00f,3.00f,4.00f, 0.70f,0.72f,0.52f,0.40f, 0.84f,0.78f),
        SWP_W(0.50f,2.50f,4.00f,5.50f, 0.62f,0.78f,0.60f,0.48f, 0.94f,0.92f) },
      { 220u, 280u, 340u, 400u }, 1u, 0u, 0u, SEEDS_ENV_CLOUD, 64u, 22u },
    /* 32 IRON MARIMBA */
    { { SWP_W(1.00f,2.76f,5.40f,8.93f, 0.90f,0.40f,0.22f,0.12f, 0.32f,0.30f),
        SWP_W(1.00f,2.00f,4.00f,6.00f, 0.84f,0.52f,0.32f,0.20f, 0.56f,0.54f),
        SWP_W(1.00f,3.00f,5.00f,7.00f, 0.78f,0.60f,0.40f,0.28f, 0.76f,0.74f),
        SWP_W(1.00f,2.54f,4.12f,6.28f, 0.72f,0.64f,0.46f,0.34f, 0.86f,0.86f) },
      { 180u, 240u, 300u, 360u }, 1u, 0u, 0u, SEEDS_ENV_PLUCK, 72u, 76u },
    /* 33 NEBULA DRIFT */
    { { SWP_W(1.00f,1.50f,2.00f,3.00f, 0.78f,0.54f,0.38f,0.28f, 0.36f,0.32f),
        SWP_W(1.00f,2.01f,2.99f,4.50f, 0.70f,0.62f,0.48f,0.40f, 0.64f,0.58f),
        SWP_W(1.00f,2.50f,3.50f,5.50f, 0.62f,0.68f,0.56f,0.50f, 0.86f,0.82f),
        SWP_W(1.00f,1.51f,2.50f,4.02f, 0.68f,0.62f,0.48f,0.42f, 0.72f,0.74f) },
      { 640u, 820u, 960u, 780u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 48u, 108u },
    /* 34 KINETIC CLAV */
    { { SWP_W(1.00f,1.00f,2.00f,3.00f, 0.88f,0.46f,0.28f,0.18f, 0.38f,0.34f),
        SWP_W(1.00f,2.00f,3.00f,5.00f, 0.80f,0.58f,0.40f,0.30f, 0.66f,0.58f),
        SWP_W(1.00f,3.00f,5.00f,7.00f, 0.72f,0.68f,0.50f,0.40f, 0.88f,0.80f),
        SWP_W(1.00f,4.00f,6.00f,8.00f, 0.66f,0.74f,0.56f,0.48f, 0.98f,0.92f) },
      { 200u, 260u, 320u, 380u }, 1u, 0u, 0u, SEEDS_ENV_PLUCK, 76u, 52u },
    /* 35 DARK MATTER FX */
    { { SWP_W(0.50f,1.00f,1.414f,2.236f, 0.72f,0.56f,0.44f,0.36f, 0.48f,0.40f),
        SWP_W(0.50f,1.25f,2.10f,3.41f,  0.62f,0.66f,0.54f,0.48f, 0.76f,0.68f),
        SWP_W(0.50f,1.73f,2.83f,4.62f,  0.54f,0.74f,0.62f,0.58f, 0.96f,0.90f),
        SWP_W(0.50f,1.18f,1.86f,3.04f,  0.62f,0.64f,0.52f,0.46f, 0.74f,0.76f) },
      { 520u, 680u, 840u, 640u }, 1u, 1u, 2u, SEEDS_ENV_SPARK, 62u, 124u },

    /* 36..47: Hybrid Digital & Expressive Archetypes */
    /* 36 SUPERWAVE LEAD */
    { { SWP_W(1.00f,0.995f,1.005f,2.00f, 0.84f,0.78f,0.74f,0.36f, 0.24f,0.32f),
        SWP_W(1.00f,0.992f,1.008f,2.01f, 0.80f,0.76f,0.72f,0.46f, 0.44f,0.54f),
        SWP_W(1.00f,0.500f,2.000f,3.00f, 0.74f,0.64f,0.58f,0.44f, 0.64f,0.76f),
        SWP_W(1.00f,1.500f,2.004f,4.00f, 0.68f,0.60f,0.56f,0.50f, 0.78f,0.90f) },
      { 320u, 420u, 520u, 620u }, 1u, 0u, 0u, SEEDS_ENV_CLOUD, 64u, 92u },
    /* 37 KARPLUS FREAK */
    { { SWP_W(1.00f,2.00f,3.00f,4.00f, 0.84f,0.56f,0.36f,0.24f, 0.36f,0.34f),
        SWP_W(1.00f,2.01f,3.02f,5.02f, 0.76f,0.64f,0.46f,0.36f, 0.62f,0.58f),
        SWP_W(1.00f,3.00f,4.00f,6.00f, 0.68f,0.70f,0.54f,0.46f, 0.84f,0.80f),
        SWP_W(1.00f,2.50f,3.50f,7.00f, 0.62f,0.74f,0.58f,0.52f, 0.92f,0.92f) },
      { 180u, 240u, 320u, 400u }, 1u, 0u, 0u, SEEDS_ENV_PLUCK, 78u, 74u },
    /* 38 TWO-OP ACID */
    { { SWP_W(0.50f,1.00f,2.00f,3.00f, 0.88f,0.48f,0.26f,0.16f, 0.42f,0.36f),
        SWP_W(0.50f,1.00f,3.00f,5.00f, 0.80f,0.60f,0.38f,0.26f, 0.72f,0.62f),
        SWP_W(0.50f,2.00f,4.00f,6.00f, 0.72f,0.70f,0.48f,0.36f, 0.96f,0.84f),
        SWP_W(0.50f,3.00f,5.00f,7.00f, 0.66f,0.78f,0.56f,0.44f, 1.10f,0.96f) },
      { 200u, 260u, 320u, 380u }, 1u, 0u, 0u, SEEDS_ENV_CLOUD, 70u, 22u },
    /* 39 MODAL MALLET */
    { { SWP_W(1.00f,2.00f,3.82f,6.12f, 0.84f,0.52f,0.34f,0.22f, 0.34f,0.32f),
        SWP_W(1.00f,2.41f,4.18f,7.04f, 0.74f,0.60f,0.44f,0.32f, 0.58f,0.56f),
        SWP_W(1.00f,2.76f,4.88f,7.96f, 0.66f,0.66f,0.50f,0.40f, 0.78f,0.78f),
        SWP_W(1.00f,2.00f,3.50f,5.50f, 0.70f,0.58f,0.44f,0.36f, 0.68f,0.84f) },
      { 200u, 280u, 360u, 440u }, 1u, 0u, 0u, SEEDS_ENV_PLUCK, 66u, 82u },
    /* 40 DESTROYER BASS */
    { { SWP_W(0.50f,1.00f,1.50f,2.00f, 0.86f,0.56f,0.34f,0.24f, 0.44f,0.36f),
        SWP_W(0.50f,1.50f,2.00f,3.00f, 0.76f,0.68f,0.46f,0.36f, 0.76f,0.64f),
        SWP_W(0.50f,2.00f,3.00f,4.50f, 0.66f,0.76f,0.56f,0.48f, 0.96f,0.86f),
        SWP_W(0.50f,2.50f,3.50f,5.25f, 0.58f,0.82f,0.64f,0.56f, 1.08f,0.98f) },
      { 220u, 280u, 340u, 400u }, 1u, 0u, 0u, SEEDS_ENV_CLOUD, 64u, 28u },
    /* 41 CHORD STAB */
    { { SWP_W(1.00f,1.189f,1.498f,1.782f, 0.80f,0.68f,0.66f,0.54f, 0.22f,0.30f),
        SWP_W(1.00f,1.260f,1.498f,1.888f, 0.76f,0.66f,0.64f,0.56f, 0.38f,0.50f),
        SWP_W(1.00f,1.500f,2.000f,2.520f, 0.72f,0.64f,0.60f,0.52f, 0.54f,0.70f),
        SWP_W(1.00f,1.189f,1.498f,2.000f, 0.74f,0.66f,0.62f,0.54f, 0.66f,0.84f) },
      { 220u, 300u, 380u, 460u }, 1u, 0u, 0u, SEEDS_ENV_PLUCK, 54u, 94u },
    /* 42 FORMANT TALK */
    { { SWP_W(1.00f,2.00f,3.00f,5.00f, 0.82f,0.58f,0.42f,0.28f, 0.38f,0.34f),
        SWP_W(1.00f,2.50f,4.00f,6.00f, 0.72f,0.66f,0.52f,0.38f, 0.64f,0.58f),
        SWP_W(1.00f,3.00f,5.00f,8.00f, 0.64f,0.72f,0.58f,0.48f, 0.86f,0.80f),
        SWP_W(1.00f,2.00f,3.50f,7.00f, 0.68f,0.66f,0.54f,0.44f, 0.78f,0.88f) },
      { 260u, 340u, 420u, 500u }, 1u, 0u, 0u, SEEDS_ENV_CLOUD, 64u, 62u },
    /* 43 NOISE SWARM */
    { { SWP_W(1.00f,1.41f,2.17f,3.31f, 0.72f,0.56f,0.48f,0.40f, 0.36f,0.40f),
        SWP_W(1.00f,1.73f,2.65f,4.12f, 0.64f,0.62f,0.54f,0.48f, 0.62f,0.66f),
        SWP_W(1.00f,2.12f,3.32f,5.19f, 0.56f,0.66f,0.58f,0.54f, 0.82f,0.88f),
        SWP_W(1.00f,1.58f,2.45f,3.74f, 0.64f,0.60f,0.52f,0.46f, 0.68f,0.76f) },
      { 440u, 560u, 680u, 540u }, 1u, 1u, 2u, SEEDS_ENV_SPARK, 68u, 124u },
    /* 44 VIRTUAL BRASS */
    { { SWP_W(1.00f,1.002f,2.00f,3.00f, 0.84f,0.62f,0.34f,0.18f, 0.22f,0.26f),
        SWP_W(1.00f,1.004f,2.00f,4.00f, 0.78f,0.66f,0.46f,0.28f, 0.42f,0.48f),
        SWP_W(1.00f,2.000f,3.00f,5.00f, 0.70f,0.62f,0.52f,0.38f, 0.62f,0.70f),
        SWP_W(1.00f,1.500f,2.00f,4.00f, 0.66f,0.60f,0.50f,0.42f, 0.74f,0.84f) },
      { 360u, 480u, 600u, 720u }, 1u, 0u, 0u, SEEDS_ENV_SWELL, 48u, 68u },
    /* 45 GLITCH PLUCK */
    { { SWP_W(1.00f,2.00f,3.25f,5.50f, 0.82f,0.54f,0.40f,0.28f, 0.38f,0.36f),
        SWP_W(1.00f,2.62f,4.18f,6.72f, 0.72f,0.62f,0.48f,0.38f, 0.64f,0.62f),
        SWP_W(1.00f,3.18f,5.04f,7.84f, 0.64f,0.68f,0.54f,0.46f, 0.86f,0.84f),
        SWP_W(1.00f,2.24f,3.62f,5.92f, 0.72f,0.60f,0.46f,0.36f, 0.70f,0.74f) },
      { 180u, 240u, 300u, 240u }, 1u, 1u, 2u, SEEDS_ENV_PLUCK, 62u, 108u },
    /* 46 CHIP ARPEGGIO */
    { { SWP_W(1.00f,1.25f,1.50f,2.00f, 0.84f,0.56f,0.42f,0.28f, 0.32f,0.32f),
        SWP_W(1.00f,1.50f,2.00f,3.00f, 0.78f,0.62f,0.48f,0.36f, 0.56f,0.56f),
        SWP_W(1.00f,2.00f,2.50f,4.00f, 0.72f,0.68f,0.54f,0.44f, 0.78f,0.78f),
        SWP_W(1.00f,1.50f,2.00f,2.50f, 0.76f,0.60f,0.46f,0.34f, 0.60f,0.64f) },
      { 160u, 160u, 160u, 160u }, 1u, 1u, 1u, SEEDS_ENV_PLUCK, 58u, 74u },
    /* 47 ANALOG VELVET */
    { { SWP_W(0.50f,1.00f,1.004f,2.00f, 0.84f,0.68f,0.54f,0.24f, 0.16f,0.22f),
        SWP_W(0.50f,1.00f,1.498f,2.00f, 0.78f,0.66f,0.56f,0.34f, 0.30f,0.40f),
        SWP_W(1.00f,1.50f,2.004f,3.00f, 0.72f,0.62f,0.54f,0.40f, 0.44f,0.58f),
        SWP_W(0.50f,1.00f,2.000f,4.00f, 0.76f,0.64f,0.50f,0.34f, 0.36f,0.48f) },
      { 820u, 960u, 1120u, 900u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 36u, 102u },

    /* 48..71: Deep Particle / Resonator / Kernels / Binaural / Organic Ambient */
    /* 48 PARTICLE CLOUD */
    { { SWP_W(1.00f,1.50f,2.00f,3.00f, 0.82f,0.56f,0.42f,0.26f, 0.24f,0.28f),
        SWP_W(1.00f,2.00f,3.01f,4.50f, 0.72f,0.62f,0.50f,0.38f, 0.46f,0.54f),
        SWP_W(1.00f,2.50f,4.02f,6.04f, 0.64f,0.64f,0.56f,0.46f, 0.68f,0.78f),
        SWP_W(1.00f,1.99f,3.00f,5.01f, 0.70f,0.60f,0.48f,0.38f, 0.52f,0.66f) },
      { 760u, 940u, 1140u, 900u }, 1u, 1u, 2u, SEEDS_ENV_CLOUD, 52u, 116u },
    /* 49 DUST SHIMMER */
    { { SWP_W(1.00f,2.00f,4.00f,6.00f, 0.76f,0.54f,0.46f,0.36f, 0.30f,0.36f),
        SWP_W(1.00f,2.50f,4.50f,7.50f, 0.68f,0.60f,0.54f,0.46f, 0.54f,0.64f),
        SWP_W(1.00f,3.01f,5.03f,8.06f, 0.60f,0.64f,0.58f,0.52f, 0.74f,0.88f),
        SWP_W(1.00f,2.01f,3.99f,6.02f, 0.68f,0.58f,0.50f,0.42f, 0.56f,0.72f) },
      { 520u, 660u, 800u, 620u }, 1u, 1u, 2u, SEEDS_ENV_SPARK, 58u, 122u },
    /* 50 GRANULAR HAZE */
    { { SWP_W(1.00f,1.006f,1.994f,3.01f, 0.80f,0.60f,0.44f,0.28f, 0.30f,0.28f),
        SWP_W(1.00f,1.504f,2.496f,3.52f, 0.72f,0.66f,0.52f,0.38f, 0.56f,0.54f),
        SWP_W(1.00f,2.008f,3.012f,4.54f, 0.64f,0.70f,0.58f,0.48f, 0.78f,0.78f),
        SWP_W(1.00f,1.496f,2.004f,3.98f, 0.70f,0.64f,0.50f,0.40f, 0.62f,0.66f) },
      { 840u, 1020u, 1180u, 960u }, 1u, 1u, 2u, SEEDS_ENV_CLOUD, 48u, 118u },
    /* 51 MICRO SPARKS */
    { { SWP_W(1.00f,2.00f,3.50f,5.00f, 0.84f,0.52f,0.38f,0.28f, 0.34f,0.34f),
        SWP_W(1.00f,2.50f,4.00f,6.50f, 0.76f,0.60f,0.46f,0.36f, 0.58f,0.60f),
        SWP_W(1.00f,3.00f,4.50f,7.00f, 0.70f,0.64f,0.50f,0.42f, 0.78f,0.82f),
        SWP_W(1.00f,2.00f,3.50f,5.20f, 0.80f,0.54f,0.40f,0.30f, 0.42f,0.46f) },
      { 220u, 260u, 300u, 240u }, 1u, 1u, 1u, SEEDS_ENV_SPARK, 64u, 108u },
    /* 52 AMBIENT DRIFT */
    { { SWP_W(0.50f,1.00f,1.50f,2.00f, 0.84f,0.56f,0.38f,0.24f, 0.24f,0.26f),
        SWP_W(0.50f,1.00f,2.00f,3.01f, 0.76f,0.62f,0.46f,0.34f, 0.46f,0.50f),
        SWP_W(1.00f,1.50f,2.50f,4.02f, 0.68f,0.66f,0.52f,0.44f, 0.68f,0.74f),
        SWP_W(0.50f,1.00f,1.99f,3.00f, 0.74f,0.60f,0.48f,0.36f, 0.54f,0.62f) },
      { 960u, 1180u, 1360u, 1100u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 36u, 112u },
    /* 53 CELLULAR RAIN */
    { { SWP_W(1.00f,1.618f,2.414f,3.618f, 0.76f,0.56f,0.46f,0.36f, 0.36f,0.38f),
        SWP_W(1.00f,2.118f,3.236f,4.854f, 0.68f,0.64f,0.54f,0.46f, 0.62f,0.64f),
        SWP_W(1.00f,2.732f,4.142f,6.236f, 0.60f,0.68f,0.58f,0.52f, 0.84f,0.88f),
        SWP_W(1.00f,1.902f,2.854f,4.236f, 0.68f,0.60f,0.50f,0.42f, 0.64f,0.70f) },
      { 380u, 480u, 580u, 460u }, 1u, 1u, 2u, SEEDS_ENV_SPARK, 66u, 124u },

    /* 54 MODAL RESONATOR */
    { { SWP_W(1.00f,1.50f,2.41f,3.82f, 0.86f,0.54f,0.38f,0.26f, 0.34f,0.32f),
        SWP_W(1.00f,2.00f,3.12f,4.96f, 0.76f,0.64f,0.48f,0.38f, 0.62f,0.58f),
        SWP_W(1.00f,2.50f,3.96f,6.18f, 0.68f,0.70f,0.56f,0.46f, 0.84f,0.82f),
        SWP_W(1.00f,2.00f,3.00f,5.00f, 0.72f,0.62f,0.48f,0.40f, 0.70f,0.74f) },
      { 200u, 280u, 380u, 480u }, 1u, 1u, 0u, SEEDS_ENV_PLUCK, 56u, 84u },
    /* 55 GLASS RESONANCE */
    { { SWP_W(1.00f,2.00f,3.00f,5.03f, 0.84f,0.48f,0.32f,0.20f, 0.30f,0.30f),
        SWP_W(1.00f,2.00f,4.02f,6.05f, 0.76f,0.58f,0.42f,0.30f, 0.56f,0.54f),
        SWP_W(1.00f,3.00f,5.04f,8.08f, 0.68f,0.66f,0.50f,0.38f, 0.78f,0.78f),
        SWP_W(1.00f,2.00f,3.50f,6.50f, 0.74f,0.56f,0.44f,0.32f, 0.62f,0.68f) },
      { 640u, 820u, 980u, 780u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 44u, 104u },
    /* 56 STRING BODY */
    { { SWP_W(1.00f,2.00f,3.00f,4.00f, 0.88f,0.54f,0.34f,0.22f, 0.24f,0.28f),
        SWP_W(1.00f,1.99f,3.01f,5.00f, 0.82f,0.60f,0.42f,0.30f, 0.44f,0.50f),
        SWP_W(1.00f,2.00f,4.00f,6.00f, 0.74f,0.62f,0.48f,0.36f, 0.64f,0.72f),
        SWP_W(1.00f,1.50f,3.00f,4.50f, 0.78f,0.58f,0.42f,0.32f, 0.52f,0.64f) },
      { 180u, 260u, 360u, 460u }, 1u, 1u, 0u, SEEDS_ENV_PLUCK, 50u, 68u },
    /* 57 SUB RESONATOR */
    { { SWP_W(0.50f,1.00f,1.50f,2.00f, 0.88f,0.58f,0.32f,0.20f, 0.30f,0.26f),
        SWP_W(0.50f,1.00f,2.00f,3.00f, 0.82f,0.66f,0.42f,0.30f, 0.54f,0.48f),
        SWP_W(0.50f,1.50f,2.50f,4.00f, 0.74f,0.72f,0.50f,0.40f, 0.76f,0.70f),
        SWP_W(0.50f,1.00f,2.00f,3.50f, 0.78f,0.64f,0.44f,0.32f, 0.62f,0.58f) },
      { 180u, 240u, 320u, 400u }, 1u, 1u, 0u, SEEDS_ENV_CLOUD, 64u, 28u },
    /* 58 STEEL PLATE */
    { { SWP_W(1.00f,1.59f,2.14f,3.65f, 0.80f,0.56f,0.42f,0.30f, 0.42f,0.38f),
        SWP_W(1.00f,1.92f,2.76f,4.48f, 0.70f,0.64f,0.50f,0.42f, 0.68f,0.64f),
        SWP_W(1.00f,2.31f,3.44f,5.62f, 0.62f,0.70f,0.56f,0.50f, 0.88f,0.86f),
        SWP_W(1.00f,1.76f,2.48f,4.06f, 0.68f,0.62f,0.48f,0.40f, 0.66f,0.72f) },
      { 320u, 440u, 560u, 440u }, 1u, 1u, 2u, SEEDS_ENV_PLUCK, 38u, 110u },
    /* 59 PIPE ORGANISM */
    { { SWP_W(0.50f,1.00f,2.00f,4.00f, 0.84f,0.64f,0.36f,0.20f, 0.20f,0.26f),
        SWP_W(0.50f,1.00f,3.00f,5.00f, 0.78f,0.66f,0.46f,0.30f, 0.40f,0.48f),
        SWP_W(1.00f,2.00f,3.00f,6.00f, 0.70f,0.62f,0.52f,0.38f, 0.58f,0.70f),
        SWP_W(1.00f,1.50f,2.50f,4.50f, 0.74f,0.60f,0.46f,0.32f, 0.46f,0.60f) },
      { 560u, 720u, 880u, 700u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 42u, 92u },

    /* 60 KERNEL CASCADE */
    { { SWP_W(1.00f,2.00f,3.00f,7.00f, 0.88f,0.40f,0.24f,0.14f, 0.38f,0.34f),
        SWP_W(1.00f,1.00f,3.00f,5.00f, 0.82f,0.54f,0.36f,0.24f, 0.68f,0.58f),
        SWP_W(1.00f,3.00f,5.00f,9.00f, 0.76f,0.66f,0.48f,0.36f, 0.94f,0.82f),
        SWP_W(1.00f,2.00f,4.00f,6.00f, 0.80f,0.58f,0.40f,0.28f, 0.80f,0.76f) },
      { 220u, 300u, 380u, 480u }, 1u, 1u, 0u, SEEDS_ENV_CLOUD, 64u, 62u },
    /* 61 KERNEL BELLS */
    { { SWP_W(1.00f,2.00f,3.50f,7.08f, 0.88f,0.44f,0.28f,0.18f, 0.36f,0.32f),
        SWP_W(1.00f,2.50f,4.50f,8.12f, 0.80f,0.56f,0.38f,0.28f, 0.64f,0.58f),
        SWP_W(1.00f,3.00f,5.50f,9.24f, 0.72f,0.64f,0.46f,0.36f, 0.88f,0.82f),
        SWP_W(1.00f,2.00f,4.00f,6.04f, 0.78f,0.52f,0.36f,0.26f, 0.66f,0.74f) },
      { 240u, 340u, 460u, 580u }, 1u, 1u, 0u, SEEDS_ENV_PLUCK, 44u, 96u },
    /* 62 KERNEL SUB BASS */
    { { SWP_W(0.50f,1.00f,2.00f,3.00f, 0.92f,0.46f,0.24f,0.12f, 0.36f,0.30f),
        SWP_W(0.50f,1.00f,1.50f,4.00f, 0.86f,0.58f,0.34f,0.22f, 0.66f,0.54f),
        SWP_W(0.50f,1.50f,3.00f,5.00f, 0.80f,0.68f,0.44f,0.32f, 0.90f,0.76f),
        SWP_W(0.50f,1.00f,2.00f,3.00f, 0.84f,0.54f,0.32f,0.20f, 0.68f,0.60f) },
      { 160u, 220u, 280u, 360u }, 1u, 1u, 0u, SEEDS_ENV_PLUCK, 74u, 22u },
    /* 63 PHASE KERNEL */
    { { SWP_W(1.00f,1.50f,2.00f,4.00f, 0.84f,0.54f,0.34f,0.22f, 0.36f,0.34f),
        SWP_W(1.00f,2.25f,3.00f,5.00f, 0.74f,0.66f,0.46f,0.34f, 0.66f,0.60f),
        SWP_W(1.00f,3.25f,4.00f,6.50f, 0.64f,0.74f,0.56f,0.46f, 0.90f,0.84f),
        SWP_W(1.00f,2.00f,2.50f,4.50f, 0.72f,0.62f,0.46f,0.34f, 0.68f,0.68f) },
      { 360u, 460u, 560u, 440u }, 1u, 1u, 2u, SEEDS_ENV_CLOUD, 64u, 56u },
    /* 64 DARK KERNEL */
    { { SWP_W(0.50f,1.00f,1.49f,2.98f, 0.84f,0.52f,0.34f,0.24f, 0.42f,0.34f),
        SWP_W(0.50f,1.33f,2.00f,3.66f, 0.74f,0.64f,0.44f,0.36f, 0.70f,0.60f),
        SWP_W(0.50f,1.75f,2.50f,4.50f, 0.64f,0.74f,0.54f,0.48f, 0.92f,0.84f),
        SWP_W(0.50f,1.25f,1.75f,3.25f, 0.72f,0.62f,0.44f,0.36f, 0.68f,0.64f) },
      { 420u, 540u, 660u, 520u }, 1u, 1u, 2u, SEEDS_ENV_CLOUD, 64u, 34u },
    /* 65 FRACTAL KERNELS */
    { { SWP_W(1.00f,1.618f,2.718f,4.236f, 0.80f,0.48f,0.32f,0.22f, 0.44f,0.40f),
        SWP_W(1.00f,2.414f,3.820f,6.180f, 0.72f,0.60f,0.44f,0.34f, 0.76f,0.66f),
        SWP_W(1.00f,3.141f,5.236f,8.472f, 0.64f,0.70f,0.54f,0.44f, 1.04f,0.90f),
        SWP_W(1.00f,2.000f,3.333f,5.500f, 0.72f,0.58f,0.42f,0.32f, 0.72f,0.74f) },
      { 480u, 620u, 760u, 600u }, 1u, 1u, 2u, SEEDS_ENV_SPARK, 56u, 120u },

    /* 66 BINAURAL BREATH */
    { { SWP_W(1.00f,1.003f,1.997f,2.004f, 0.84f,0.78f,0.44f,0.42f, 0.16f,0.24f),
        SWP_W(1.00f,1.005f,1.500f,2.996f, 0.78f,0.74f,0.52f,0.44f, 0.30f,0.44f),
        SWP_W(1.00f,0.996f,2.006f,4.004f, 0.72f,0.68f,0.56f,0.48f, 0.46f,0.64f),
        SWP_W(1.00f,1.002f,1.998f,3.002f, 0.78f,0.72f,0.50f,0.44f, 0.32f,0.52f) },
      { 880u, 1080u, 1260u, 1020u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 34u, 127u },
    /* 67 BINAURAL HORIZON */
    { { SWP_W(1.00f,1.004f,1.502f,2.996f, 0.80f,0.66f,0.46f,0.30f, 0.24f,0.26f),
        SWP_W(1.00f,1.498f,2.004f,3.504f, 0.72f,0.68f,0.52f,0.38f, 0.44f,0.50f),
        SWP_W(1.00f,1.995f,2.505f,4.006f, 0.64f,0.70f,0.56f,0.46f, 0.64f,0.74f),
        SWP_W(1.00f,1.006f,1.504f,3.002f, 0.74f,0.66f,0.48f,0.34f, 0.40f,0.56f) },
      { 820u, 980u, 1140u, 940u }, 1u, 1u, 2u, SEEDS_ENV_CLOUD, 44u, 126u },
    /* 68 ORGANIC MOSS */
    { { SWP_W(0.50f,1.00f,1.50f,2.01f, 0.86f,0.66f,0.36f,0.20f, 0.18f,0.22f),
        SWP_W(0.50f,1.00f,2.00f,3.02f, 0.80f,0.64f,0.44f,0.28f, 0.34f,0.40f),
        SWP_W(1.00f,1.50f,2.50f,3.99f, 0.72f,0.60f,0.48f,0.36f, 0.50f,0.60f),
        SWP_W(0.50f,1.00f,1.51f,2.50f, 0.78f,0.64f,0.42f,0.28f, 0.38f,0.48f) },
      { 780u, 960u, 1120u, 900u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 40u, 106u },
    /* 69 FOREST CANOPY */
    { { SWP_W(1.00f,2.00f,2.50f,4.00f, 0.84f,0.56f,0.36f,0.22f, 0.26f,0.30f),
        SWP_W(1.00f,1.50f,3.00f,5.00f, 0.76f,0.62f,0.44f,0.32f, 0.48f,0.52f),
        SWP_W(1.00f,2.00f,3.50f,6.00f, 0.68f,0.66f,0.50f,0.40f, 0.68f,0.74f),
        SWP_W(1.00f,2.00f,2.50f,4.02f, 0.76f,0.58f,0.40f,0.28f, 0.44f,0.58f) },
      { 520u, 660u, 800u, 640u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 46u, 102u },
    /* 70 TIDAL PULSE */
    { { SWP_W(0.50f,1.00f,2.00f,3.00f, 0.88f,0.60f,0.32f,0.16f, 0.22f,0.26f),
        SWP_W(0.50f,1.00f,1.50f,4.00f, 0.82f,0.64f,0.44f,0.26f, 0.44f,0.48f),
        SWP_W(0.50f,1.50f,3.00f,5.00f, 0.74f,0.62f,0.50f,0.36f, 0.64f,0.70f),
        SWP_W(0.50f,1.00f,2.00f,3.50f, 0.80f,0.60f,0.40f,0.26f, 0.46f,0.54f) },
      { 460u, 580u, 700u, 560u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 50u, 44u },
    /* 71 SOLAR WIND */
    { { SWP_W(1.00f,1.50f,2.00f,3.00f, 0.82f,0.56f,0.38f,0.24f, 0.34f,0.32f),
        SWP_W(1.00f,2.00f,2.50f,4.00f, 0.72f,0.64f,0.48f,0.36f, 0.58f,0.58f),
        SWP_W(1.00f,2.50f,3.50f,5.00f, 0.62f,0.70f,0.56f,0.46f, 0.80f,0.82f),
        SWP_W(1.00f,1.50f,2.50f,3.50f, 0.72f,0.62f,0.48f,0.36f, 0.56f,0.64f) },
      { 480u, 620u, 740u, 580u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 48u, 94u },

    /* 72..79: Non-Western / Traditional World Instruments (8 of 32 = 25%) */
    /* 72 ANDEAN ZAMPONA (Panpipe Ensemble: breathy odd harmonics & gentle 5th chiff) */
    { { SWP_W(1.00f,1.005f,2.00f,3.00f, 0.88f,0.68f,0.26f,0.18f, 0.16f,0.24f),
        SWP_W(1.00f,1.003f,3.00f,5.00f, 0.82f,0.64f,0.36f,0.22f, 0.28f,0.42f),
        SWP_W(1.00f,1.500f,3.00f,4.00f, 0.76f,0.56f,0.40f,0.24f, 0.36f,0.56f),
        SWP_W(1.00f,1.002f,2.00f,3.01f, 0.80f,0.62f,0.32f,0.20f, 0.26f,0.46f) },
      { 220u, 360u, 520u, 680u }, 1u, 1u, 0u, SEEDS_ENV_SWELL, 48u, 76u },
    /* 73 CHARANGO PLUCK (Andean double-course plucked lute) */
    { { SWP_W(1.00f,1.003f,2.00f,2.005f, 0.88f,0.74f,0.44f,0.34f, 0.28f,0.32f),
        SWP_W(1.00f,2.000f,3.00f,4.010f, 0.80f,0.64f,0.48f,0.36f, 0.48f,0.54f),
        SWP_W(1.00f,1.500f,3.00f,5.000f, 0.74f,0.58f,0.44f,0.32f, 0.62f,0.70f),
        SWP_W(1.00f,1.002f,2.00f,3.000f, 0.78f,0.66f,0.40f,0.28f, 0.42f,0.58f) },
      { 140u, 220u, 320u, 420u }, 1u, 1u, 0u, SEEDS_ENV_PLUCK, 74u, 72u },
    /* 74 KORA HARP (West African 21-string calabash bridge-harp) */
    { { SWP_W(1.00f,2.00f,3.00f,4.01f, 0.90f,0.54f,0.30f,0.18f, 0.20f,0.26f),
        SWP_W(1.00f,1.50f,2.00f,3.00f, 0.84f,0.58f,0.38f,0.24f, 0.34f,0.44f),
        SWP_W(1.00f,2.00f,4.00f,5.00f, 0.78f,0.54f,0.36f,0.26f, 0.46f,0.60f),
        SWP_W(1.00f,2.00f,3.00f,4.00f, 0.82f,0.52f,0.32f,0.20f, 0.32f,0.48f) },
      { 160u, 260u, 380u, 500u }, 1u, 1u, 0u, SEEDS_ENV_PLUCK, 62u, 82u },
    /* 75 BALAFON KEYS (West African gourd-resonated wooden xylophone) */
    { { SWP_W(1.00f,2.76f,3.98f,5.42f, 0.90f,0.44f,0.26f,0.16f, 0.34f,0.30f),
        SWP_W(1.00f,2.00f,3.50f,5.00f, 0.84f,0.52f,0.34f,0.22f, 0.52f,0.50f),
        SWP_W(1.00f,2.84f,4.24f,6.12f, 0.78f,0.58f,0.38f,0.26f, 0.68f,0.68f),
        SWP_W(1.00f,2.00f,3.00f,4.00f, 0.82f,0.50f,0.30f,0.20f, 0.44f,0.54f) },
      { 140u, 220u, 300u, 380u }, 1u, 1u, 0u, SEEDS_ENV_PLUCK, 76u, 78u },
    /* 76 SHAKUHACHI WIND (Japanese end-blown bamboo flute) */
    { { SWP_W(1.00f,1.004f,2.00f,3.02f, 0.86f,0.62f,0.24f,0.16f, 0.18f,0.24f),
        SWP_W(1.00f,1.996f,3.00f,4.01f, 0.80f,0.58f,0.34f,0.22f, 0.32f,0.44f),
        SWP_W(1.00f,2.000f,3.01f,5.02f, 0.74f,0.56f,0.40f,0.28f, 0.46f,0.62f),
        SWP_W(1.00f,1.002f,2.00f,3.00f, 0.80f,0.58f,0.30f,0.20f, 0.30f,0.48f) },
      { 260u, 420u, 600u, 780u }, 1u, 1u, 0u, SEEDS_ENV_SWELL, 44u, 64u },
    /* 77 KOTO SILK (Japanese 13-string silk zither) */
    { { SWP_W(1.00f,1.50f,2.00f,4.02f, 0.88f,0.56f,0.36f,0.22f, 0.32f,0.30f),
        SWP_W(1.00f,2.00f,3.00f,5.04f, 0.80f,0.62f,0.44f,0.30f, 0.54f,0.52f),
        SWP_W(1.00f,2.50f,4.00f,6.06f, 0.72f,0.66f,0.48f,0.36f, 0.72f,0.72f),
        SWP_W(1.00f,1.50f,2.00f,3.00f, 0.78f,0.58f,0.38f,0.24f, 0.48f,0.56f) },
      { 150u, 240u, 340u, 460u }, 1u, 1u, 0u, SEEDS_ENV_PLUCK, 66u, 74u },
    /* 78 TANPURA DRONE (Indian jawari buzzing overtone drone: Pa-Sa-Sa-Sa_low) */
    { { SWP_W(0.50f,1.00f,1.003f,1.498f, 0.84f,0.76f,0.66f,0.48f, 0.28f,0.30f),
        SWP_W(0.50f,1.00f,2.000f,3.002f, 0.78f,0.70f,0.56f,0.46f, 0.48f,0.52f),
        SWP_W(0.50f,1.498f,3.000f,5.004f, 0.70f,0.64f,0.54f,0.44f, 0.68f,0.74f),
        SWP_W(0.50f,1.002f,1.500f,2.004f, 0.76f,0.70f,0.58f,0.44f, 0.44f,0.54f) },
      { 760u, 960u, 1180u, 940u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 40u, 98u },
    /* 79 GAMELAN BRONZE (Indonesian paired bronze metallophone shimmer) */
    { { SWP_W(1.00f,1.012f,2.41f,3.84f, 0.84f,0.76f,0.42f,0.28f, 0.32f,0.34f),
        SWP_W(1.00f,1.014f,2.76f,4.52f, 0.76f,0.72f,0.48f,0.36f, 0.54f,0.56f),
        SWP_W(1.00f,1.016f,3.18f,5.34f, 0.68f,0.68f,0.52f,0.42f, 0.72f,0.76f),
        SWP_W(1.00f,1.010f,2.40f,3.80f, 0.74f,0.70f,0.44f,0.30f, 0.46f,0.58f) },
      { 240u, 360u, 480u, 600u }, 1u, 1u, 0u, SEEDS_ENV_PLUCK, 44u, 96u },
    /* 80 COSMIC:R'LYEH WAKE (Abyssal 0.5x sub mass + irrational 1.414/2.732 FM + glacial swell) */
    { { SWP_W(0.50f,1.00f,1.414f,2.730f, 0.88f,0.64f,0.38f,0.26f, 0.38f,0.32f),
        SWP_W(0.50f,1.414f,2.730f,4.142f, 0.80f,0.68f,0.50f,0.38f, 0.66f,0.58f),
        SWP_W(0.50f,1.732f,2.730f,5.120f, 0.72f,0.74f,0.58f,0.48f, 0.92f,0.82f),
        SWP_W(0.50f,1.002f,2.000f,3.414f, 0.82f,0.66f,0.48f,0.36f, 0.76f,0.72f) },
      { 920u, 1180u, 1440u, 1100u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 48u, 122u },
    /* 81 COSMIC:NYARLATHOTEP (Shifting RM/FM irrational 1.618/2.414 partials + micro-chaos) */
    { { SWP_W(0.50f,1.618f,2.414f,3.732f, 0.80f,0.62f,0.44f,0.34f, 0.48f,0.42f),
        SWP_W(1.00f,1.414f,2.732f,4.828f, 0.70f,0.70f,0.54f,0.46f, 0.78f,0.68f),
        SWP_W(0.50f,2.236f,3.414f,5.730f, 0.64f,0.76f,0.62f,0.54f, 1.02f,0.90f),
        SWP_W(1.00f,1.732f,2.618f,4.236f, 0.72f,0.68f,0.52f,0.44f, 0.84f,0.78f) },
      { 760u, 980u, 1220u, 960u }, 1u, 1u, 2u, SEEDS_ENV_SPARK, 56u, 124u },
    /* 82 COSMIC:HASTUR VOID (Impossible hollow FM abyss + glacial swell) */
    { { SWP_W(0.50f,1.000f,1.414f,2.730f, 0.86f,0.60f,0.40f,0.28f, 0.34f,0.28f),
        SWP_W(0.50f,1.260f,2.118f,3.618f, 0.78f,0.68f,0.52f,0.40f, 0.62f,0.54f),
        SWP_W(0.50f,1.414f,2.730f,4.618f, 0.70f,0.74f,0.60f,0.50f, 0.88f,0.80f),
        SWP_W(0.50f,1.004f,1.996f,3.141f, 0.76f,0.66f,0.48f,0.38f, 0.70f,0.70f) },
      { 1020u, 1280u, 1520u, 1180u }, 1u, 1u, 2u, SEEDS_ENV_SWELL, 44u, 124u },
};
#undef SWP_W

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
