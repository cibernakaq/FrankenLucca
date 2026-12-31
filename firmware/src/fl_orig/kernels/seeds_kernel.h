/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #57 SEEDS Waypoint Sub-Oscillator Synthesizer Kernel:
 *   - 4 sub-oscillator seeds scanned across 4 waypoints (A -> B -> C -> D)
 *   - 4 modulation topologies: ADD, RM, FM, HYBRD
 *   - 4 waveforms: SINE, TRI (PolyBLAMP), SSAW (PolyBLEP), HARM
 *   - Per-seed envelopes (CLOUD, PLUCK, SWELL, SPARK) & optional auto waypoint trajectory
 *   - 2x OS nonlinear ZDF SVF + ADAA2 + HIIR halfband decimator + stereo grain side channel
 * Zero mutable globals, zero heap, zero dependency on Felucca core headers. */
#ifndef FL_ORIG_SEEDS_KERNEL_H
#define FL_ORIG_SEEDS_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_SEEDS_OSC_N 4u

enum {
    FL_SEEDS_TOPO_ADD = 0,
    FL_SEEDS_TOPO_RM,
    FL_SEEDS_TOPO_FM,
    FL_SEEDS_TOPO_HYBRD,
    FL_SEEDS_TOPO_N
};

enum {
    FL_SEEDS_WAVE_SINE = 0,
    FL_SEEDS_WAVE_TRI,
    FL_SEEDS_WAVE_SSAW,
    FL_SEEDS_WAVE_HARM,
    FL_SEEDS_WAVE_N
};

enum {
    FL_SEEDS_ENV_CLOUD = 0,
    FL_SEEDS_ENV_PLUCK,
    FL_SEEDS_ENV_SWELL,
    FL_SEEDS_ENV_SPARK,
    FL_SEEDS_ENV_N
};

typedef struct {
    float ratio[FL_SEEDS_OSC_N];
    float amp[FL_SEEDS_OSC_N];
    float mod_depth;
    float color;
} fl_seeds_wp_t;

typedef struct {
    uint8_t       custom_wp_en;   /* 0=built-in FL_SEEDS_WP[topo], 1=custom editable wp[4] */
    uint8_t       wp_auto_traj;   /* 0=manual MORPH only, 1=auto waypoint trajectory + MORPH */
    uint8_t       wp_loop;        /* 0=ONCE, 1=LOOP, 2=PING-PONG */
    uint8_t       seed_env_mode;  /* FL_SEEDS_ENV_* */
    uint8_t       seed_decay;     /* 0..127 per-seed envelope decay speed */
    uint8_t       stereo_spread;  /* 0..127 stereo grain spread override */
    uint16_t      wp_ms[4];       /* Stage durations 20..4000 ms for trajectory */
    fl_seeds_wp_t wp[4];          /* Editable A/B/C/D trajectory waypoints */
    uint8_t       inited;
} fl_seeds_cfg_t;

typedef struct {
    float         ph[FL_SEEDS_OSC_N];
    float         seed_env[FL_SEEDS_OSC_N];
    float         svf_s1, svf_s2;
    float         side_s1, side_s2;
    float         dust_s1, dust_s2;
    float         fb_z, fb_dc_x, fb_dc_y;
    float         dc_x, dc_y;
    float         morph_prev;
    float         traj_phase;
    uint32_t      rng;
    uint8_t       inited;
    uint8_t       traj_dir;
    float         rms_sq;
    float         agc_g;
    float         agc_tgt;
    flm_hiir_2x_t hiir;
    flm_adaa2_t   adaa_out;
    flm_adaa2_t   adaa_fold;
} fl_seeds_vst_t;

static const fl_seeds_wp_t FL_SEEDS_WP[FL_SEEDS_TOPO_N][4] = {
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

static inline float fl_seeds_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float fl_seeds_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return flm_flush(x);
}

static inline float fl_seeds_tanhf(float x)
{
    if (x >= 3.0f) return 1.0f;
    if (x <= -3.0f) return -1.0f;
    {
        float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }
}

static inline float fl_seeds_sin_turns(float ph)
{
    float x = (ph - flm_floorf(ph + 0.5f)) * FLM_TAU;
    float x2 = x * x;
    float p = 1.345176048e-10f;
    p = p * x2 - 2.467706523e-08f;
    p = p * x2 + 2.752946668e-06f;
    p = p * x2 - 1.984015614e-04f;
    p = p * x2 + 8.333310417e-03f;
    p = p * x2 - 1.666666459e-01f;
    p = p * x2 + 9.999999946e-01f;
    return p * x;
}

static inline float fl_seeds_fast_tanhf(float x)
{
    if (x >= 4.5f) return 1.0f;
    if (x <= -4.5f) return -1.0f;
    {
        float x2 = x * x;
        float num = x * (945.0f + x2 * (105.0f + x2));
        float den = 945.0f + x2 * (420.0f + 15.0f * x2);
        return fl_seeds_clampf(num / den, -1.0f, 1.0f);
    }
}

static inline fl_f32x4_t fl_seeds_ln_cosh4(fl_f32x4_t x)
{
    const fl_f32x4_t ln2 = fl_vsplat4(0.6931471805599453f);
    const fl_f32x4_t two = fl_vsplat4(2.0f);
    const fl_f32x4_t one = fl_vsplat4(1.0f);
    fl_f32x4_t ax = fl_vabs4(x);
    fl_f32x4_t e  = fl_vexp_4(fl_vmul4(fl_vsplat4(-2.0f), ax));
    fl_f32x4_t u  = fl_vdiv4(e, fl_vadd4(e, two));
    fl_f32x4_t u2 = fl_vmul4(u, u);
    fl_f32x4_t p  = fl_vsplat4(1.0f / 9.0f);
    p = fl_vfma4(p, u2, fl_vsplat4(1.0f / 7.0f));
    p = fl_vfma4(p, u2, fl_vsplat4(1.0f / 5.0f));
    p = fl_vfma4(p, u2, fl_vsplat4(1.0f / 3.0f));
    p = fl_vfma4(p, u2, one);
    fl_f32x4_t lp = fl_vmul4(fl_vadd4(u, u), p);
    return fl_vsub4(fl_vadd4(ax, lp), ln2);
}

static inline void fl_seeds_tanh_adaa2_pair(float x0, float x1,
                                            float *s_x1, float *s_x2,
                                            float *s_F1_1, float *s_F1_2,
                                            float *y_prev,
                                            float *out0, float *out1)
{
    /* Compute F1(x0), F1(x1) AND both midpoint tanh fallbacks in ONE 4-lane SIMD pass */
    float px1 = *s_x1;
    FL_ALIGN16 float f1_in[4] = { x0, x1, 0.0f, 0.0f };
    FL_ALIGN16 float m_in[4]  = { 0.5f * (x0 + px1), 0.5f * (x1 + x0), 0.0f, 0.0f };
    FL_ALIGN16 float f1_out[4], m_out[4];
    fl_vstore4(f1_out, fl_seeds_ln_cosh4(fl_vload4(f1_in)));
    fl_vstore4(m_out, fl_vfast_tanh4(fl_vload4(m_in)));

    float d0 = x0 - px1;
    float y0 = (fabsf(d0) < 1e-2f) ? m_out[0] : ((f1_out[0] - *s_F1_1) / d0);
    float d1 = x1 - x0;
    float y1 = (fabsf(d1) < 1e-2f) ? m_out[1] : ((f1_out[1] - f1_out[0]) / d1);

    *out0 = 0.5f * (y0 + *y_prev);
    *out1 = 0.5f * (y1 + y0);
    *y_prev = y1;
    *s_x2 = x0;
    *s_x1 = x1;
    *s_F1_2 = f1_out[0];
    *s_F1_1 = f1_out[1];
}

static inline uint32_t fl_seeds_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x5EED5057u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float fl_seeds_wrap01(float p)
{
    return p - flm_floorf(p);
}

static inline float fl_seeds_blep(float p, float dt)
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

static inline fl_f32x4_t fl_seeds_blep4(fl_f32x4_t p, fl_f32x4_t dt)
{
    const fl_f32x4_t v0   = fl_vsplat4(0.0f);
    const fl_f32x4_t v1   = fl_vsplat4(1.0f);
    const fl_f32x4_t veps = fl_vsplat4(1e-6f);
    const fl_f32x4_t vhi  = fl_vsplat4(0.45f);
    fl_f32x4_t safe_dt = fl_vmax4(dt, veps);
    fl_f32x4_t inv_dt  = fl_vdiv4(v1, safe_dt);
    fl_f32x4_t t0      = fl_vmul4(p, inv_dt);
    fl_f32x4_t b0      = fl_vsub4(fl_vsub4(fl_vadd4(t0, t0), fl_vmul4(t0, t0)), v1);
    fl_f32x4_t t1      = fl_vmul4(fl_vsub4(p, v1), inv_dt);
    fl_f32x4_t b1      = fl_vadd4(fl_vfma4(t1, t1, fl_vadd4(t1, t1)), v1);
    fl_f32x4_t c       = fl_vselect_gt4(dt, p, b0,
                         fl_vselect_gt4(p, fl_vsub4(v1, dt), b1, v0));
    return fl_vselect_gt4(dt, veps, fl_vselect_gt4(vhi, dt, c, v0), v0);
}

static inline fl_f32x4_t fl_seeds_tri_blamp4(fl_f32x4_t p, fl_f32x4_t dt)
{
    const fl_f32x4_t v0   = fl_vsplat4(0.0f);
    const fl_f32x4_t v05  = fl_vsplat4(0.5f);
    const fl_f32x4_t v1   = fl_vsplat4(1.0f);
    const fl_f32x4_t v3   = fl_vsplat4(3.0f);
    const fl_f32x4_t v4   = fl_vsplat4(4.0f);
    const fl_f32x4_t v43  = fl_vsplat4(4.0f / 3.0f);
    const fl_f32x4_t veps = fl_vsplat4(1e-6f);
    fl_f32x4_t y_lo = fl_vsub4(fl_vmul4(v4, p), v1);
    fl_f32x4_t y_hi = fl_vsub4(v3, fl_vmul4(v4, p));
    fl_f32x4_t y    = fl_vselect_gt4(v05, p, y_lo, y_hi);

    fl_f32x4_t idt = fl_vdiv4(v1, fl_vmax4(dt, veps));
    fl_f32x4_t k   = fl_vmul4(v43, dt);
    fl_f32x4_t d0  = fl_vselect_gt4(v05, p, p, fl_vsub4(v1, p));
    fl_f32x4_t d1  = fl_vselect_gt4(p, v05, fl_vsub4(p, v05), fl_vsub4(v05, p));
    fl_f32x4_t c0  = fl_vsub4(v1, fl_vmul4(d0, idt));
    fl_f32x4_t c1  = fl_vsub4(v1, fl_vmul4(d1, idt));
    fl_f32x4_t p0  = fl_vmul4(k, fl_vmul4(c0, fl_vmul4(c0, c0)));
    fl_f32x4_t p1  = fl_vmul4(k, fl_vmul4(c1, fl_vmul4(c1, c1)));
    fl_f32x4_t corr = fl_vsub4(fl_vselect_gt4(dt, d0, p0, v0),
                               fl_vselect_gt4(dt, d1, p1, v0));
    return fl_vselect_gt4(dt, v0, fl_vselect_gt4(v05, dt, fl_vadd4(y, corr), y), y);
}

static inline fl_f32x4_t fl_seeds_wave4(fl_f32x4_t ph, fl_f32x4_t dt, uint32_t wave)
{
    fl_f32x4_t p = fl_vwrap01_4(ph);
    switch (wave) {
    default:
    case FL_SEEDS_WAVE_SINE:
        return fl_vsin_turns4(p);
    case FL_SEEDS_WAVE_TRI:
        return fl_seeds_tri_blamp4(p, dt);
    case FL_SEEDS_WAVE_SSAW: {
        fl_f32x4_t saw = fl_vsub4(fl_vsub4(fl_vadd4(p, p), fl_vsplat4(1.0f)), fl_seeds_blep4(p, dt));
        fl_f32x4_t s1  = fl_vsin_turns4(p);
        return fl_vfma4(fl_vsplat4(0.74f), saw, fl_vmul4(fl_vsplat4(0.26f), s1));
    }
    case FL_SEEDS_WAVE_HARM: {
        const fl_f32x4_t v0   = fl_vsplat4(0.0f);
        const fl_f32x4_t v1   = fl_vsplat4(1.0f);
        const fl_f32x4_t v042 = fl_vsplat4(0.42f);
        const fl_f32x4_t v046 = fl_vsplat4(0.46f);
        const fl_f32x4_t v25  = fl_vsplat4(25.0f);
        fl_f32x4_t dt2 = fl_vadd4(dt, dt);
        fl_f32x4_t dt3 = fl_vadd4(dt2, dt);
        fl_f32x4_t g2  = fl_vselect_gt4(v042, dt2, v1, fl_vclamp4(fl_vmul4(fl_vsub4(v046, dt2), v25), v0, v1));
        fl_f32x4_t g3  = fl_vselect_gt4(v042, dt3, v1, fl_vclamp4(fl_vmul4(fl_vsub4(v046, dt3), v25), v0, v1));
        fl_f32x4_t h1  = fl_vsin_turns4(p);
        fl_f32x4_t h2  = fl_vmul4(g2, fl_vsin_turns4(fl_vadd4(p, p)));
        fl_f32x4_t h3  = fl_vmul4(g3, fl_vsin_turns4(fl_vmul4(p, fl_vsplat4(3.0f))));
        fl_f32x4_t sum = fl_vfma4(fl_vsplat4(0.58f), h1,
                         fl_vfma4(fl_vsplat4(0.28f), h2, fl_vmul4(fl_vsplat4(0.16f), h3)));
        return fl_vmul4(sum, fl_vsplat4(1.04f));
    }
    }
}

static inline float fl_seeds_wave_fast(float ph, float dt, uint32_t wave)
{
    float p = fl_seeds_wrap01(ph);
    switch (wave) {
    default:
    case FL_SEEDS_WAVE_SINE:
        return fl_seeds_sin_turns(p);
    case FL_SEEDS_WAVE_TRI:
        return flm_tri_blamp(p, dt);
    case FL_SEEDS_WAVE_SSAW: {
        float saw = (2.0f * p - 1.0f) - fl_seeds_blep(p, dt);
        float s1 = fl_seeds_sin_turns(p);
        return 0.74f * saw + 0.26f * s1;
    }
    case FL_SEEDS_WAVE_HARM: {
        float h1 = fl_seeds_sin_turns(p);
        float g2 = (dt * 2.0f < 0.42f) ? 1.0f : fl_seeds_clampf((0.46f - dt * 2.0f) * 25.0f, 0.0f, 1.0f);
        float g3 = (dt * 3.0f < 0.42f) ? 1.0f : fl_seeds_clampf((0.46f - dt * 3.0f) * 25.0f, 0.0f, 1.0f);
        float h2 = g2 * fl_seeds_sin_turns(p * 2.0f);
        float h3 = g3 * fl_seeds_sin_turns(p * 3.0f);
        return (0.58f * h1 + 0.28f * h2 + 0.16f * h3) * 1.04f;
    }
    }
}

static inline float fl_seeds_wave(float ph, float dt, uint32_t wave)
{
    return fl_seeds_wave_fast(ph, dt, wave);
}

static inline void fl_seeds_cfg_default(fl_seeds_cfg_t *sc)
{
    uint32_t w;
    if (!sc) return;
    memset(sc, 0, sizeof *sc);
    sc->inited = 1u;
    sc->wp_loop = 1u;
    sc->seed_decay = 64u;
    sc->stereo_spread = 72u;
    for (w = 0u; w < 4u; w++) {
        sc->wp[w] = FL_SEEDS_WP[FL_SEEDS_TOPO_ADD][w];
        sc->wp_ms[w] = (uint16_t)(360u + w * 120u);
    }
}

static inline void fl_seeds_eval_wp_cfg(const fl_seeds_cfg_t *sc, uint32_t topo,
                                        float morph01, fl_seeds_wp_t *out)
{
    float pos = fl_seeds_clampf(morph01, 0.0f, 1.0f) * 3.0f;
    uint32_t seg = (uint32_t)pos;
    float frac, t;
    const fl_seeds_wp_t *a, *b;
    uint32_t k;

    if (seg > 2u) seg = 2u;
    frac = pos - (float)seg;
    t = frac * frac * (3.0f - 2.0f * frac);
    if (sc && sc->custom_wp_en) {
        a = &sc->wp[seg];
        b = &sc->wp[seg + 1u];
    } else {
        a = &FL_SEEDS_WP[topo % FL_SEEDS_TOPO_N][seg];
        b = &FL_SEEDS_WP[topo % FL_SEEDS_TOPO_N][seg + 1u];
    }

    for (k = 0u; k < FL_SEEDS_OSC_N; k++) {
        out->ratio[k] = a->ratio[k] + t * (b->ratio[k] - a->ratio[k]);
        out->amp[k]   = a->amp[k]   + t * (b->amp[k]   - a->amp[k]);
    }
    out->mod_depth = a->mod_depth + t * (b->mod_depth - a->mod_depth);
    out->color     = a->color     + t * (b->color     - a->color);
}

static inline void fl_seeds_eval_wp(uint32_t topo, float morph01, fl_seeds_wp_t *out)
{
    fl_seeds_eval_wp_cfg(0, topo, morph01, out);
}

static inline void fl_seeds_note_on(fl_seeds_vst_t *vs, const fl_seeds_cfg_t *sc,
                                    uint32_t init_ph_u32, float sc01, uint32_t rng_seed)
{
    uint32_t k;
    uint8_t env_mode = sc ? sc->seed_env_mode : (uint8_t)FL_SEEDS_ENV_CLOUD;
    if (!vs)
        return;
    memset(vs, 0, sizeof *vs);
    for (k = 0u; k < FL_SEEDS_OSC_N; k++) {
        vs->ph[k] = fl_seeds_wrap01((float)init_ph_u32 * (1.0f / 4294967296.0f) +
                                    (float)k * (0.13f + 0.19f * sc01));
        vs->seed_env[k] = (env_mode == FL_SEEDS_ENV_SWELL) ? (k == 0u ? 1.0f : 0.05f) : 1.0f;
    }
    vs->rng      = rng_seed ? rng_seed : 0x5EED5701u;
    vs->inited   = 0u;
    vs->traj_dir = 1u;
    vs->rms_sq   = 0.032f;
    vs->agc_g    = 1.85f;
    vs->agc_tgt  = 1.85f;
}

/* Returns 1 if stereo side_out was generated, 0 if mono only.
 * dt_base_os is half the per-sample phase increment at 1x FS (i.e. 0.5 * f0 / fs). */
static inline int fl_seeds_render(fl_seeds_vst_t *vs,
                                  const fl_seeds_cfg_t *sc_in,
                                  float sample_rate,
                                  float dt_base_os,
                                  float morph_in,
                                  uint32_t topo,
                                  uint32_t wave,
                                  float scat01,
                                  float dust01,
                                  float cut_c_in,
                                  float res01,
                                  float feedb01,
                                  float *mid_out,
                                  float *side_out,
                                  uint32_t n)
{
    static const float SCAT_CENTS[FL_SEEDS_OSC_N] = { -0.25f, 0.55f, -0.95f, 1.30f };
    static const float SCAT_RATIO[FL_SEEDS_OSC_N] = {  0.000f, 0.007f, -0.010f, 0.015f };
    static const float SEED_PAN[FL_SEEDS_OSC_N]   = { -0.68f, 0.36f, -0.36f, 0.68f };

#ifdef __cplusplus
    fl_seeds_cfg_t def_cfg = {};
#else
    fl_seeds_cfg_t def_cfg = {0};
#endif
    const fl_seeds_cfg_t *sc = sc_in;
    float fs = sample_rate > 1.0f ? sample_rate : 44100.0f;
    float morph_t = fl_seeds_clampf(morph_in, 0.0f, 1.0f);
    float dt_base = fl_seeds_clampf(dt_base_os, 1e-6f, 0.22f);
    float cut_c = fl_seeds_clampf(cut_c_in, 0.0f, 127.0f);
    uint8_t senv_mode;
    float sdec_01, dt_blk, inv_n;
    fl_seeds_wp_t wp0, wp1;
    float d_ratio[FL_SEEDS_OSC_N], d_amp[FL_SEEDS_OSC_N];
    float ratio[FL_SEEDS_OSC_N], amp[FL_SEEDS_OSC_N];
    float scat_mul[FL_SEEDS_OSC_N];
    float mod_d, d_mod, col, d_col;
    float fc_hz, g_svf, k_svf, a1_svf, a2_svf, a3_svf;
    float g_svf_1x, a1_svf_1x, a2_svf_1x, a3_svf_1x;
    float dust_fc, dg, dk, da1, da2, da3, dust_prob, dust_gain;
    float svf_s1, svf_s2, side_s1, side_s2, dust_s1, dust_s2;
    float fb_z, fb_dc_x, fb_dc_y, dc_x, dc_y;
    float agc, dagc, blk_sq = 0.0f;
    float spread_w;
    int stereo_on;
    uint32_t k, i;

    if (!vs || !mid_out || n == 0u)
        return 0;

    if (!sc) {
        fl_seeds_cfg_default(&def_cfg);
        sc = &def_cfg;
    }

    if (topo >= FL_SEEDS_TOPO_N)
        topo = FL_SEEDS_TOPO_ADD;
    if (wave >= FL_SEEDS_WAVE_N)
        wave = FL_SEEDS_WAVE_SINE;

    if (sc->wp_auto_traj) {
        uint32_t seg = (uint32_t)vs->traj_phase;
        float dur_s, dph;
        if (seg > 3u) seg = 3u;
        dur_s = (float)(sc->wp_ms[seg] ? sc->wp_ms[seg] : 300u) * 0.001f;
        dph = ((float)n / fs) / dur_s;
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
        morph_t = fl_seeds_clampf(0.25f * morph_t + vs->traj_phase * (1.0f / 3.0f), 0.0f, 1.0f);
    }

    if (!vs->inited) {
        vs->morph_prev = morph_t;
        vs->inited = 1u;
    }

    senv_mode = sc->seed_env_mode;
    sdec_01 = (float)sc->seed_decay * (1.0f / 127.0f);
    dt_blk = (float)n / fs;
    for (k = 0u; k < FL_SEEDS_OSC_N; k++) {
        if (senv_mode == FL_SEEDS_ENV_PLUCK) {
            float tau = (0.045f + 0.70f * (1.0f - sdec_01)) / (1.0f + 0.75f * (float)k);
            vs->seed_env[k] *= flm_expf(-dt_blk / tau);
            if (vs->seed_env[k] < 0.08f && k == 0u) vs->seed_env[k] = 0.08f;
        } else if (senv_mode == FL_SEEDS_ENV_SWELL) {
            float tau = 0.06f + 0.28f * (float)k * (0.4f + sdec_01);
            vs->seed_env[k] += (1.0f - vs->seed_env[k]) * (1.0f - flm_expf(-dt_blk / tau));
        } else if (senv_mode == FL_SEEDS_ENV_SPARK) {
            float tau = 0.035f + 0.14f * (1.0f - sdec_01);
            vs->seed_env[k] *= flm_expf(-dt_blk / tau);
            if ((fl_seeds_rng(&vs->rng) & 1023u) < (uint32_t)(18.0f + 120.0f * dust01))
                vs->seed_env[k] = 1.0f;
        } else {
            vs->seed_env[k] = 1.0f;
        }
    }

    fl_seeds_eval_wp_cfg(sc, topo, vs->morph_prev, &wp0);
    fl_seeds_eval_wp_cfg(sc, topo, morph_t, &wp1);
    vs->morph_prev = morph_t;

    inv_n = 1.0f / (float)n;
    for (k = 0u; k < FL_SEEDS_OSC_N; k++) {
        ratio[k]   = wp0.ratio[k];
        amp[k]     = wp0.amp[k] * vs->seed_env[k];
        d_ratio[k] = (wp1.ratio[k] - wp0.ratio[k]) * inv_n;
        d_amp[k]   = (wp1.amp[k] * vs->seed_env[k] - amp[k]) * inv_n;
    }
    mod_d = wp0.mod_depth;
    d_mod = (wp1.mod_depth - wp0.mod_depth) * inv_n;
    col   = wp0.color;
    d_col = (wp1.color - wp0.color) * inv_n;

    for (k = 0u; k < FL_SEEDS_OSC_N; k++) {
        float cents = SCAT_CENTS[k] * (28.0f * scat01);
        float det = flm_exp2f(cents * (1.0f / 1200.0f));
        scat_mul[k] = det * (1.0f + SCAT_RATIO[k] * scat01);
    }

    fc_hz = 38.0f * flm_exp2f(cut_c * (9.00f / 127.0f));
    if (fc_hz > fs * 0.42f) fc_hz = fs * 0.42f;
    g_svf = flm_tanf(FLM_PI * fc_hz / (2.0f * fs));
    k_svf = 2.0f - res01 * 1.88f;
    a1_svf = 1.0f / (1.0f + g_svf * (g_svf + k_svf));
    a2_svf = g_svf * a1_svf;
    a3_svf = g_svf * a2_svf;

    g_svf_1x = flm_tanf(FLM_PI * fc_hz / fs);
    a1_svf_1x = 1.0f / (1.0f + g_svf_1x * (g_svf_1x + k_svf));
    a2_svf_1x = g_svf_1x * a1_svf_1x;
    a3_svf_1x = g_svf_1x * a2_svf_1x;

    dust_fc = (dt_base * 2.0f) * fs * (2.8f + 4.2f * morph_t);
    dust_fc = fl_seeds_clampf(dust_fc, 380.0f, fs * 0.36f);
    dg = flm_tanf(FLM_PI * dust_fc / (2.0f * fs));
    dk = 0.16f;
    da1 = 1.0f / (1.0f + dg * (dg + dk));
    da2 = dg * da1;
    da3 = dg * da2;
    dust_prob = 0.5f * (0.002f + 0.045f * dust01 * dust01);
    dust_gain = 0.42f * dust01;

    svf_s1 = vs->svf_s1; svf_s2 = vs->svf_s2;
    side_s1 = vs->side_s1; side_s2 = vs->side_s2;
    dust_s1 = vs->dust_s1; dust_s2 = vs->dust_s2;
    fb_z = vs->fb_z; fb_dc_x = vs->fb_dc_x; fb_dc_y = vs->fb_dc_y;
    dc_x = vs->dc_x; dc_y = vs->dc_y;
    agc = vs->agc_g;
    dagc = (vs->agc_tgt - agc) * inv_n;
    spread_w = (float)sc->stereo_spread * (1.0f / 127.0f) * (0.35f + 0.65f * scat01 + 0.35f * dust01);
    stereo_on = (spread_w > 0.05f);

    /* Hoisted loop-invariant constants & 4-lane SIMD oscillator state */
    FL_ALIGN16 static const float FB_ADD_C[4] = { 0.0f, 0.12f, -0.08f,  0.16f };
    FL_ALIGN16 static const float FB_RM_C[4]  = { 0.0f, 0.14f,  0.00f, -0.14f };
    const fl_f32x4_t v_fb_add_c = fl_vload4(FB_ADD_C);
    const fl_f32x4_t v_fb_rm_c  = fl_vload4(FB_RM_C);
    const fl_f32x4_t v_pan      = fl_vloadu4(SEED_PAN);
    const fl_f32x4_t v_dt_lo    = fl_vsplat4(1e-6f);
    const fl_f32x4_t v_dt_hi    = fl_vsplat4(0.24f);
    const fl_f32x4_t v_dt_mul   = fl_vmul4(fl_vsplat4(dt_base), fl_vloadu4(scat_mul));
    const fl_f32x4_t v_dratio   = fl_vloadu4(d_ratio);
    const fl_f32x4_t v_damp     = fl_vloadu4(d_amp);
    fl_f32x4_t v_ph    = fl_vloadu4(vs->ph);
    fl_f32x4_t v_ratio = fl_vloadu4(ratio);
    fl_f32x4_t v_amp   = fl_vloadu4(amp);

    const float xin_gain     = 1.0f + 0.35f * feedb01 + 0.25f * res01;
    const float side_gain    = 1.0f + 0.20f * res01;
    const float fold_mix     = feedb01 * 0.18f;
    const float dust_imp_amp = 0.45f + 0.55f * dust01;
    const int   use_dust     = (dust01 > 0.002f);
    const int   use_fold     = (feedb01 > 0.01f);
    const int   do_stereo    = (stereo_on && side_out != NULL);
    float col_res_k   = 0.12f * col * res01;
    const float d_col_res_k = 0.12f * d_col * res01;

    /* Precompute prior ADAA2 difference once so y1 is reused across sub-samples */
    float adaa_x1   = vs->adaa_out.x1;
    float adaa_x2   = vs->adaa_out.x2;
    float adaa_F1_1 = vs->adaa_out.F1_1;
    float adaa_F1_2 = vs->adaa_out.F1_2;
    float adaa_d1 = adaa_x1 - adaa_x2;
    float adaa_y_prev = (fabsf(adaa_d1) < 1e-2f)
                      ? fl_seeds_fast_tanhf(0.5f * (adaa_x1 + adaa_x2))
                      : ((adaa_F1_1 - adaa_F1_2) / adaa_d1);
    uint32_t rng = vs->rng;

    fl_audio_ftz_state_t ftz = fl_audio_ftz_enter();

    for (i = 0u; i < n; i++) {
        fl_f32x4_t v_dt = fl_vclamp4(fl_vmul4(v_ratio, v_dt_mul), v_dt_lo, v_dt_hi);
        FL_ALIGN16 float dt_a[4], amp_a[4], ph_a[4];
        float os2x[2], fout_pair[2] = { 0.0f, 0.0f };
        float side2x = 0.0f;
        uint32_t sub;

        if (topo == FL_SEEDS_TOPO_FM || topo == FL_SEEDS_TOPO_HYBRD) {
            fl_vstore4(dt_a, v_dt);
            fl_vstore4(amp_a, v_amp);
        }

        for (sub = 0u; sub < 2u; sub++) {
            float fb_sig = fb_z * feedb01;
            float sig = 0.0f, grain_side = 0.0f;

            if (topo == FL_SEEDS_TOPO_ADD) {
                fl_f32x4_t v_s = fl_seeds_wave4(fl_vfma4(v_fb_add_c, fl_vsplat4(fb_sig), v_ph), v_dt, wave);
                float wsum = fl_vhsum4(v_amp);
                float inv_w = (wsum > 0.1f) ? (1.0f / wsum) : 1.0f;
                fl_f32x4_t v_ws = fl_vmul4(v_amp, v_s);
                sig = fl_vhsum4(v_ws) * inv_w;
                grain_side = fl_vhsum4(fl_vmul4(v_ws, v_pan)) * inv_w;
                if (use_fold)
                    sig = sig + fold_mix * flm_fold_adaa2(sig * 1.25f, &vs->adaa_fold);
                v_ph = fl_vwrap01_4(fl_vadd4(v_ph, v_dt));
            } else if (topo == FL_SEEDS_TOPO_RM) {
                fl_f32x4_t v_s = fl_seeds_wave4(fl_vfma4(v_fb_rm_c, fl_vsplat4(fb_sig), v_ph), v_dt, wave);
                FL_ALIGN16 float sa[4], aa[4];
                fl_vstore4(sa, v_s);
                fl_vstore4(aa, v_amp);
                float rm1 = sa[0] * sa[1];
                float rm2 = sa[2] * sa[3];
                float dry = aa[0] * sa[0] + 0.38f * aa[2] * sa[2];
                float ring = (aa[1] * rm1 + aa[3] * rm2) * 1.45f;
                sig = ((1.0f - 0.55f * mod_d) * dry + mod_d * ring) * 0.88f;
                grain_side = (aa[0] * sa[0] * SEED_PAN[0] + aa[1] * rm1 * SEED_PAN[1] +
                              aa[2] * sa[2] * SEED_PAN[2] + aa[3] * rm2 * SEED_PAN[3]) * 0.65f;
                v_ph = fl_vwrap01_4(fl_vadd4(v_ph, v_dt));
            } else if (topo == FL_SEEDS_TOPO_FM) {
                fl_vstore4(ph_a, v_ph);
                float s3 = fl_seeds_wave_fast(ph_a[3] + fb_sig * 0.28f, dt_a[3], wave);
                float s2 = fl_seeds_wave_fast(ph_a[2] + mod_d * 0.15f * amp_a[3] * s3, dt_a[2], wave);
                float s1 = fl_seeds_wave_fast(ph_a[1] + mod_d * 0.19f * amp_a[2] * s2, dt_a[1], wave);
                float s0 = fl_seeds_wave_fast(ph_a[0] + mod_d * 0.23f * amp_a[1] * s1 + fb_sig * 0.14f, dt_a[0], wave);
                sig = (amp_a[0] * s0 + 0.24f * amp_a[1] * s1 + 0.14f * amp_a[2] * s2) * 0.85f;
                grain_side = (amp_a[1] * s1 * SEED_PAN[1] + amp_a[2] * s2 * SEED_PAN[2] +
                              amp_a[3] * s3 * SEED_PAN[3]) * 0.45f;
                v_ph = fl_vwrap01_4(fl_vadd4(v_ph, v_dt));
            } else {
                fl_vstore4(ph_a, v_ph);
                float p0_next = ph_a[0] + dt_a[0];
                float p1_next = ph_a[1] + dt_a[1];
                /* Evaluate (s2, s3) in 1 SIMD call, then (s0, s1) in 1 SIMD call */
                FL_ALIGN16 float p23_a[4] = { 0.0f, 0.0f, ph_a[2] - fb_sig * 0.16f, ph_a[3] + fb_sig * 0.20f };
                FL_ALIGN16 float s23_a[4];
                fl_vstore4(s23_a, fl_seeds_wave4(fl_vload4(p23_a), v_dt, wave));
                float s2 = s23_a[2];
                float s3 = s23_a[3];

                FL_ALIGN16 float p01_a[4] = {
                    ph_a[0] + mod_d * 0.14f * s2 + fb_sig * 0.14f,
                    ph_a[1] + mod_d * 0.18f * s2,
                    0.0f, 0.0f
                };
                FL_ALIGN16 float s01_a[4];
                fl_vstore4(s01_a, fl_seeds_wave4(fl_vload4(p01_a), v_dt, wave));
                float s0 = s01_a[0];
                float s1 = s01_a[1];
                float rm_hyb;
                if (ph_a[0] > 0.88f)
                    s1 *= (1.0f - ph_a[0]) * (1.0f / 0.12f);
                if (p0_next >= 1.0f) {
                    float frac = (p0_next - 1.0f) / (dt_a[0] > 1e-6f ? dt_a[0] : 1e-6f);
                    p0_next -= 1.0f;
                    p1_next = fl_seeds_wrap01(frac * dt_a[1]);
                } else {
                    p1_next = fl_seeds_wrap01(p1_next);
                }
                ph_a[0] = fl_seeds_wrap01(p0_next);
                ph_a[1] = p1_next;
                ph_a[2] = fl_seeds_wrap01(ph_a[2] + dt_a[2]);
                ph_a[3] = fl_seeds_wrap01(ph_a[3] + dt_a[3]);
                v_ph = fl_vload4(ph_a);
                rm_hyb = s1 * s3;
                sig = (amp_a[0] * s0 + 0.64f * amp_a[1] * s1 + 0.60f * amp_a[3] * rm_hyb) * 0.82f;
                grain_side = (amp_a[1] * s1 * SEED_PAN[1] + amp_a[2] * s2 * SEED_PAN[2] +
                              amp_a[3] * rm_hyb * SEED_PAN[3]) * 0.62f;
            }

            if (use_dust) {
                uint32_t r = fl_seeds_rng(&rng);
                float ur = (float)(r & 0xFFFFu) * (1.0f / 65536.0f);
                float wn = (float)((int32_t)(r >> 16) - 32768) * (1.0f / 32768.0f);
                float imp = (ur < dust_prob) ? (((r & 0x10000u) ? 1.0f : -1.0f) * dust_imp_amp) : 0.0f;
                float din = imp + wn * 0.05f;
                float dv3 = din - dust_s2;
                float dv1 = da1 * dust_s1 + da2 * dv3;
                float dv2 = dust_s2 + da2 * dust_s1 + da3 * dv3;
                float dust_out;
                dust_s1 = fl_seeds_fast_tanhf((2.0f * dv1 - dust_s1) * 0.85f) * 1.15f;
                dust_s2 = 2.0f * dv2 - dust_s2;
                dust_out = (dv1 + din * 0.14f) * dust_gain;
                sig += dust_out;
                grain_side += dust_out * ((r & 0x20000u) ? 0.85f : -0.85f);
            }

            {
                /* Feedback DC blocker + nonlinear SVF, batching both independent tanh calls via fl_vfast_tanh4 */
                float fb_hp = sig - fb_dc_x + 0.9925f * fb_dc_y;
                float xin = sig * xin_gain;
                float v3 = xin - svf_s2;
                float v1 = a1_svf * svf_s1 + a2_svf * v3;
                float v2 = svf_s2 + a2_svf * svf_s1 + a3_svf * v3;
                FL_ALIGN16 float th_in[4] = { fb_hp * 1.25f, v1 * 0.90f, 0.0f, 0.0f };
                FL_ALIGN16 float th_out[4];
                float v1_sat, fout;
                fl_vstore4(th_out, fl_vfast_tanh4(fl_vload4(th_in)));

                fb_dc_x = sig;
                fb_dc_y = fb_hp;
                fb_z = th_out[0];

                v1_sat = th_out[1] * 1.11f;
                svf_s1 = 2.0f * v1_sat - svf_s1;
                svf_s2 = 2.0f * v2 - svf_s2;
                fout = v2 + col_res_k * v1_sat;
                if (sub == 0u) {
                    blk_sq += fout * fout;
                    side2x = grain_side * spread_w;
                } else {
                    side2x = 0.5f * (side2x + grain_side * spread_w);
                }
                fout_pair[sub] = fout * agc;
            }
        }

        fl_seeds_tanh_adaa2_pair(fout_pair[0], fout_pair[1],
                                 &adaa_x1, &adaa_x2, &adaa_F1_1, &adaa_F1_2,
                                 &adaa_y_prev, &os2x[0], &os2x[1]);

        {
            float y_lim = flm_hiir_2x_down(&vs->hiir, os2x[0], os2x[1]);
            float dc = y_lim - dc_x + 0.9965f * dc_y;
            dc_x = y_lim;
            dc_y = dc;
            mid_out[i] = fl_seeds_clampf(dc, -0.96f, 0.96f);
            if (do_stereo) {
                float sxin = side2x * side_gain;
                float sv3 = sxin - side_s2;
                float sv1 = a1_svf_1x * side_s1 + a2_svf_1x * sv3;
                float sv2 = side_s2 + a2_svf_1x * side_s1 + a3_svf_1x * sv3;
                float ys;
                side_s1 = flm_clampf(2.0f * sv1 - side_s1, -2.5f, 2.5f);
                side_s2 = flm_clampf(2.0f * sv2 - side_s2, -2.5f, 2.5f);
                ys = fl_seeds_fast_tanhf(sv2 * agc);
                side_out[i] = fl_seeds_clampf(ys, -0.96f, 0.96f);
            } else if (side_out) {
                side_out[i] = 0.0f;
            }
            agc += dagc;
        }

        v_ratio = fl_vadd4(v_ratio, v_dratio);
        v_amp   = fl_vadd4(v_amp, v_damp);
        mod_d += d_mod;
        col   += d_col;
        col_res_k += d_col_res_k;
    }

    fl_audio_ftz_leave(ftz);

    fl_vstoreu4(vs->ph, v_ph);
    vs->adaa_out.x1   = adaa_x1;
    vs->adaa_out.x2   = adaa_x2;
    vs->adaa_out.F1_1 = adaa_F1_1;
    vs->adaa_out.F1_2 = adaa_F1_2;
    vs->rng = rng;

    {
        float blk_ms = blk_sq * inv_n;
        float rms_est, tgt;
        if (!(blk_ms >= 0.0f && blk_ms <= 64.0f)) blk_ms = 0.048f;
        vs->rms_sq = fl_seeds_flushf(vs->rms_sq + 0.12f * (blk_ms - vs->rms_sq));
        rms_est = flm_sqrtf(vs->rms_sq + 1e-6f);
        tgt = 0.54f / (rms_est > 0.025f ? rms_est : 0.025f);
        vs->agc_tgt = fl_seeds_clampf(tgt, 0.55f, 5.20f);
        vs->agc_g = fl_seeds_flushf(agc);
    }

    vs->svf_s1  = fl_seeds_flushf(svf_s1);
    vs->svf_s2  = fl_seeds_flushf(svf_s2);
    vs->side_s1 = fl_seeds_flushf(side_s1);
    vs->side_s2 = fl_seeds_flushf(side_s2);
    vs->dust_s1 = fl_seeds_flushf(dust_s1);
    vs->dust_s2 = fl_seeds_flushf(dust_s2);
    vs->fb_z    = fl_seeds_flushf(fb_z);
    vs->fb_dc_x = fl_seeds_flushf(fb_dc_x);
    vs->fb_dc_y = fl_seeds_flushf(fb_dc_y);
    vs->dc_x    = fl_seeds_flushf(dc_x);
    vs->dc_y    = fl_seeds_flushf(dc_y);
    return stereo_on;
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_SEEDS_KERNEL_H */
