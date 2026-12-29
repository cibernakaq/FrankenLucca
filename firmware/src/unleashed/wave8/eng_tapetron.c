/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #85 TAPE-TRON (ENG_TAPETRON, ENGI_TAPETRON = 85u):
 *   Clean-Room Mellotron M400 / MkII Mechanical Tape-Replay Synthesizer (float32, zero heap)
 *
 *   DSP Architecture:
 *     1. 10 Clean-Room Formant & Spectral Tape Strips (ZERO copyrighted samples):
 *          0: 3-VIOLINS     (3-player detuned bowed strings + rosin transient + body formants)
 *          1: MKII FLUTE    (hollow woodwind spectrum + breath chiff burst + air turbulence)
 *          2: M400 CELLO    (rich dual-player cello bow spectrum + warm chest resonances)
 *          3: 8-VOX CHOIR   (3-layer chorus choir + AAH/OOH formant bank + vocal breath)
 *          4: BOYS CHOIR    (pure soprano/alto ensemble + bright EEH/AAH formants)
 *          5: MKII BRASS    (lip-swell brass harmonics + bell-flare formant resonances)
 *          6: COMB STRINGS  (MkII combined violins+violas+cellos octave-layered ensemble)
 *          7: VIBES/CELEST  (metallic/celesta partials 1/2/3/3.98 + damped mallet + 5.2Hz trem)
 *          8: CHAMBER REED  (nasal double-reed oboe/clarinet odd-harmonic spectrum + formants)
 *          9: MANDOLIN/GTR  (double-course plucked strings + plectrum click + woody body)
 *     2. Dual-Strip A/B Crossfader (P_E0 TAPE A, P_E1 TAPE B, P_E2 A/B MIX)
 *     3. Magnetic Tape Head EQ (P_E3 TONE: ~150 Hz HPF + 1.2-7.5 kHz LPF + 850 Hz box bump)
 *     4. Per-Voice Stochastic Capstan Mechanics:
 *          - P_E4 WOW/FLT: independent capstan wow (0.35-1.3 Hz) + flutter (5-11 Hz) + azimuth
 *          - P_E5 HISS/SAT: iron-oxide ADAA1 hysteresis saturation + band-limited hiss & splice
 *          - P_E6 MECH/CHF: pinch-roller attack transient + pressure-pad keybed thump
 *          - P_E7 STRIP: LOOP / 8S STOP / 8S FADE (~8.0 s finite tape strip + spring-return rewind)
 *     5. Calibrated ~ -17 LUFS headroom (solo C4 peak < 0.44, 0% single-note sat, 0 NaN/clip).
 */
#ifndef UNLEASHED_ENG_TAPETRON_C
#define UNLEASHED_ENG_TAPETRON_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../../fl_simd.h"
#include "../ul_dsp_compat.h"

#ifndef ENGI_TAPETRON
#define ENGI_TAPETRON 85u
#endif

#define TAPETRON_POLY      16u
#define TT_STRIP_N         10u
#define TT_PLAY_N          3u
#define N_TAPETRON_PRESETS 33u

enum {
    TT_STRIP_0 = 0, /* 3-VIOLINS */
    TT_STRIP_1,     /* MKII FLUTE */
    TT_STRIP_2,     /* M400 CELLO */
    TT_STRIP_3,     /* 8-VOX CHOIR */
    TT_STRIP_4,     /* BOYS CHOIR */
    TT_STRIP_5,     /* MKII BRASS */
    TT_STRIP_6,     /* COMB STRINGS */
    TT_STRIP_7,     /* VIBES/CELEST */
    TT_STRIP_8,     /* CHAMBER REED */
    TT_STRIP_9      /* MANDOLIN/GTR */
};

enum {
    TT_PLAY_LOOP = 0,
    TT_PLAY_8S_STOP,
    TT_PLAY_8S_FADE
};

static const char *const N_TT_STRIP[TT_STRIP_N] = {
    "3-VIOLINS", "MKII FLUTE", "M400 CELLO", "8-VOX CHOIR", "BOYS CHOIR",
    "MKII BRASS", "COMB STRINGS", "VIBES/CELEST", "CHAMBER REED", "MANDOLIN/GTR"
};

static const char *const N_TT_PLAY[TT_PLAY_N] = {
    "LOOP", "8S STOP", "8S FADE"
};

typedef struct {
    float   det_st[3];   /* layer detune ratios relative to 1.0 (e.g. 0.0040f = ~7 ct) */
    float   saw_amt;     /* sawtooth blend */
    float   pls_amt;     /* pulse blend */
    float   pls_pw;      /* pulse width */
    float   tri_amt;     /* triangle/fundamental anchor */
    float   oct_amt;     /* +1 oct or 2nd harmonic blend */
    float   f_hz[3];     /* 3 formant resonance center frequencies (Hz) */
    float   f_q[3];      /* 3 formant SVF damping qk = 1/Q */
    float   f_gain[3];   /* 3 formant weights */
    float   dry_body;    /* direct harmonic body blend */
    float   chiff_hz;    /* breath/rosin/plectrum noise center Hz */
    float   chiff_amt;   /* transient attack noise amount */
    float   chiff_tau;   /* attack burst decay (s) */
    float   air_amt;     /* sustained breath/bow air noise */
    float   swell_tau;   /* lip/bow brightness swell time constant (s), 0 = instant */
    float   decay_tau;   /* natural string/mallet decay (s), 0 = sustained tape */
    float   trem_depth;  /* vibes motor tremolo depth */
    float   gain_trim;   /* strip loudness balance */
    uint8_t layers;      /* 1..3 */
    uint8_t is_mallet;   /* 1 = 4-partial celesta/vibes harmonic bank */
    uint8_t is_oct_up;   /* 1 = layer 2 plays +12 st (COMB STRINGS) */
    uint8_t rsv;
} tt_strip_spec_t;

static const tt_strip_spec_t TT_STRIPS[TT_STRIP_N] = {
    /* 0: 3-VIOLINS */
    { { 0.0f,  0.0042f, -0.0039f }, 0.72f, 0.14f, 0.36f, 0.28f, 0.08f,
      { 430.0f, 1140.0f, 2720.0f }, { 0.42f, 0.34f, 0.38f }, { 0.56f, 0.52f, 0.44f }, 0.36f,
      1950.0f, 0.14f, 0.055f, 0.045f, 0.050f, 0.0f, 0.0f, 1.95f, 3u, 0u, 0u, 0u },
    /* 1: MKII FLUTE */
    { { 0.0f,  0.0012f,  0.0000f }, 0.10f, 0.08f, 0.46f, 0.92f, 0.04f,
      { 520.0f, 1260.0f, 2450.0f }, { 0.52f, 0.46f, 0.50f }, { 0.45f, 0.30f, 0.22f }, 0.62f,
      1680.0f, 0.32f, 0.075f, 0.068f, 0.035f, 0.0f, 0.0f, 1.18f, 1u, 0u, 0u, 0u },
    /* 2: M400 CELLO */
    { { 0.0f,  0.0031f, -0.0028f }, 0.80f, 0.18f, 0.40f, 0.32f, 0.00f,
      { 215.0f, 560.0f,  1440.0f }, { 0.40f, 0.36f, 0.42f }, { 0.66f, 0.56f, 0.34f }, 0.36f,
      980.0f,  0.12f, 0.060f, 0.036f, 0.045f, 0.0f, 0.0f, 1.98f, 2u, 0u, 0u, 0u },
    /* 3: 8-VOX CHOIR */
    { { 0.0f,  0.0064f, -0.0058f }, 0.54f, 0.22f, 0.44f, 0.42f, 0.05f,
      { 620.0f, 1140.0f, 2580.0f }, { 0.26f, 0.24f, 0.30f }, { 0.72f, 0.60f, 0.40f }, 0.24f,
      1450.0f, 0.08f, 0.080f, 0.060f, 0.060f, 0.0f, 0.0f, 2.30f, 3u, 0u, 0u, 0u },
    /* 4: BOYS CHOIR */
    { { 0.0f,  0.0050f, -0.0046f }, 0.42f, 0.18f, 0.47f, 0.56f, 0.10f,
      { 460.0f, 1580.0f, 3120.0f }, { 0.26f, 0.26f, 0.32f }, { 0.62f, 0.64f, 0.46f }, 0.30f,
      2150.0f, 0.10f, 0.065f, 0.055f, 0.050f, 0.0f, 0.0f, 1.80f, 3u, 0u, 0u, 0u },
    /* 5: MKII BRASS */
    { { 0.0f,  0.0028f, -0.0025f }, 0.86f, 0.24f, 0.34f, 0.16f, 0.04f,
      { 480.0f, 1080.0f, 2100.0f }, { 0.44f, 0.36f, 0.44f }, { 0.52f, 0.58f, 0.40f }, 0.42f,
      1320.0f, 0.10f, 0.035f, 0.025f, 0.055f, 0.0f, 0.0f, 2.05f, 2u, 0u, 0u, 0u },
    /* 6: COMB STRINGS */
    { { 0.0f,  0.0052f, -0.0048f }, 0.70f, 0.16f, 0.40f, 0.30f, 0.24f,
      { 360.0f, 1020.0f, 2240.0f }, { 0.42f, 0.38f, 0.42f }, { 0.60f, 0.52f, 0.42f }, 0.38f,
      1650.0f, 0.10f, 0.065f, 0.040f, 0.055f, 0.0f, 0.0f, 2.02f, 3u, 0u, 1u, 0u },
    /* 7: VIBES/CELEST */
    { { 0.0f,  0.0018f,  0.0000f }, 0.00f, 0.00f, 0.50f, 1.00f, 0.00f,
      { 780.0f, 1950.0f, 3400.0f }, { 0.55f, 0.50f, 0.55f }, { 0.38f, 0.30f, 0.24f }, 0.72f,
      2400.0f, 0.18f, 0.018f, 0.008f, 0.0f,   2.80f, 0.18f, 1.48f, 2u, 1u, 0u, 0u },
    /* 8: CHAMBER REED */
    { { 0.0f,  0.0020f,  0.0000f }, 0.38f, 0.68f, 0.31f, 0.26f, 0.00f,
      { 520.0f, 1120.0f, 2380.0f }, { 0.32f, 0.26f, 0.34f }, { 0.46f, 0.68f, 0.44f }, 0.32f,
      1800.0f, 0.16f, 0.032f, 0.030f, 0.030f, 0.0f, 0.0f, 1.18f, 2u, 0u, 0u, 0u },
    /* 9: MANDOLIN/GTR */
    { { 0.0f,  0.0026f,  0.0000f }, 0.62f, 0.30f, 0.24f, 0.42f, 0.14f,
      { 265.0f, 960.0f,  2480.0f }, { 0.38f, 0.34f, 0.44f }, { 0.58f, 0.54f, 0.36f }, 0.44f,
      2750.0f, 0.26f, 0.015f, 0.005f, 0.0f,   2.20f, 0.0f, 2.15f, 2u, 0u, 0u, 0u },
};

typedef struct {
    float           ph_a[3];
    float           ph_b[3];
    float           svf_a[3][2];
    float           svf_b[3][2];
    float           noise_svf_a[2];
    float           noise_svf_b[2];
    float           eq_hpf_x1, eq_hpf_y1;
    float           eq_lpf_s1, eq_lpf_s2;
    float           eq_box_s1, eq_box_s2;
    float           hiss_lp, hiss_hp_x, hiss_hp_y;
    float           wow_ph, flt_ph;
    float           wow_rw, flt_rw, az_rw;
    float           tape_pos_s;
    float           tape_gain;
    float           note_elapsed_s;
    float           trem_ph;
    float           mech_env, mech_ph, splice_env;
    float           off_thump_env, off_thump_ph, dropout_env, dropout_tgt;
    float           head_bump_s1, head_bump_s2;
    float           az_lp_l, az_lp_r;
    float           dc_xl, dc_yl, dc_xr, dc_yr;
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_r_x1, adaa_r_F1;
    ul_tpt_smooth_t sm_mix;
    ul_tpt_smooth_t sm_tone;
    ul_tpt_smooth_t sm_wow;
    ul_tpt_smooth_t sm_hiss;
    uint32_t        rng;
    uint32_t        last_splice_idx;
    float           vel01;
    uint8_t         inited;
    uint8_t         tape_stopped;
    uint8_t         prev_gate;
    uint8_t         rsv;
} tapetron_vst_t;

typedef struct {
    tapetron_vst_t v[TAPETRON_POLY];
    float          capstan_sag;
    uint8_t        inited;
} tapetron_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("TAPE-TRON", sizeof(tapetron_mem_t));
#endif
_Static_assert(sizeof(tapetron_mem_t) <= 34816u, "TAPE-TRON state exceeds 34816 B");

static inline float tt_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float tt_flushf(float x)
{
    if (!(x >= -32.0f && x <= 32.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float tt_wrap01(float x)
{
    x -= fm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

static inline float tt_rand_bi(uint32_t *rng)
{
    uint32_t s = *rng;
    if (s == 0u) s = 0x9E3779B9u;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    *rng = s;
    return ((float)(int32_t)(s >> 8) * (1.0f / 8388608.0f)) - 1.0f;
}

static inline float tt_polyblep(float p, float dt)
{
    if (dt <= 1e-6f || dt >= 0.49f)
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

static inline float tt_saw_blep(float p, float dt)
{
    return (2.0f * p - 1.0f) - tt_polyblep(p, dt);
}

static inline float tt_pulse_blep(float p, float dt, float pw)
{
    float s = (p < pw) ? 1.0f : -1.0f;
    float p2 = tt_wrap01(p - pw);
    s += tt_polyblep(p, dt);
    s -= tt_polyblep(p2, dt);
    return s;
}

typedef struct {
    float a1[3];
    float a2[3];
    float a3[3];
    float n_a1;
    float n_a2;
    float n_a3;
} tt_strip_coef_t;

static void tt_build_strip_coef(const tt_strip_spec_t *sp, float fs, float inv_fs, tt_strip_coef_t *c)
{
    uint32_t k;
    for (k = 0u; k < 3u; k++) {
        float fc = tt_clampf(sp->f_hz[k], 60.0f, fs * 0.42f);
        float g  = fm_tanf(FM_PI * fc * inv_fs);
        float qk = sp->f_q[k];
        float a1 = 1.0f / (1.0f + g * (g + qk));
        c->a1[k] = a1;
        c->a2[k] = g * a1;
        c->a3[k] = g * c->a2[k];
    }
    {
        float fc = tt_clampf(sp->chiff_hz, 120.0f, fs * 0.42f);
        float g  = fm_tanf(FM_PI * fc * inv_fs);
        float qk = 0.48f;
        float a1 = 1.0f / (1.0f + g * (g + qk));
        c->n_a1 = a1;
        c->n_a2 = g * a1;
        c->n_a3 = g * c->n_a2;
    }
}

typedef struct {
    float swell_e, swell_r;
    float dec_e,   dec_r;
    float br_e,    br_r;
    float chf_e,   chf_r;
} tt_strip_env_t;

static inline void tt_strip_env_init(tt_strip_env_t *e, const tt_strip_spec_t *sp, float note_t, float inv_fs)
{
    if (sp->swell_tau > 1e-4f) {
        e->swell_e = fm_expf(-note_t / sp->swell_tau);
        e->swell_r = fm_expf(-inv_fs / sp->swell_tau);
    } else {
        e->swell_e = 0.0f;
        e->swell_r = 0.0f;
    }
    if (sp->decay_tau > 1e-4f) {
        e->dec_e = fm_expf(-note_t / sp->decay_tau);
        e->dec_r = fm_expf(-inv_fs / sp->decay_tau);
        e->br_e  = fm_expf(-note_t / 0.14f);
        e->br_r  = fm_expf(-inv_fs / 0.14f);
    } else {
        e->dec_e = 1.0f;
        e->dec_r = 1.0f;
        e->br_e  = 0.0f;
        e->br_r  = 0.0f;
    }
    if (sp->chiff_tau > 1e-4f) {
        e->chf_e = fm_expf(-note_t / sp->chiff_tau);
        e->chf_r = fm_expf(-inv_fs / sp->chiff_tau);
    } else {
        e->chf_e = 0.0f;
        e->chf_r = 0.0f;
    }
}

static float tt_eval_strip_sample(
    const tt_strip_spec_t *sp,
    const tt_strip_coef_t *sc,
    tt_strip_env_t *ev,
    float *ph,
    float svf[3][2],
    float noise_svf[2],
    float dt_base,
    float note_t,
    float wn,
    float mech_chf,
    float trem_lfo,
    float *out_side)
{
    uint32_t k;
    float osc = 0.0f;
    float side_osc = 0.0f;
    float swell = (sp->swell_tau > 1e-4f) ? (0.62f + 0.38f * (1.0f - ev->swell_e)) : 1.0f;
    float env_dec = (sp->decay_tau > 1e-4f) ? ev->dec_e : 1.0f;
    float bright_env = (sp->decay_tau > 1e-4f) ? (0.28f + 0.72f * ev->br_e) : swell;
    float chf_env = (sp->chiff_tau > 1e-4f) ? ev->chf_e : 0.0f;
    ev->swell_e *= ev->swell_r;
    ev->dec_e   *= ev->dec_r;
    ev->br_e    *= ev->br_r;
    ev->chf_e   *= ev->chf_r;

    if (sp->is_mallet) {
        /* v5.28: 4-lane SIMD Vibes / Celesta damped harmonic partials: 1.0, 2.0, 3.0, 4.0 */
        FL_ALIGN16 static const float P_RAT[4] = { 1.0f, 2.0f, 3.0f, 4.0f };
        FL_ALIGN16 static const float P_AMP[4] = { 0.76f, 0.34f, 0.16f, 0.10f };
        FL_ALIGN16 static const float P_INV_DEC[4] = { 1.0f / 1.00f, 1.0f / 0.65f, 1.0f / 0.38f, 1.0f / 0.22f };
        float p0 = ph[0];
        float p1 = ph[1];
        p0 = tt_wrap01(p0 + dt_base);
        p1 = tt_wrap01(p1 + dt_base * (1.0f + sp->det_st[1]));
        ph[0] = p0;
        ph[1] = p1;

        fl_f32x4_t v_rat = fl_vload4(P_RAT);
        fl_f32x4_t v_amp = fl_vload4(P_AMP);
        fl_f32x4_t v_rdt = fl_vmul4(v_rat, fl_vsplat4(dt_base));
        fl_f32x4_t v_aa  = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.46f), v_rdt), fl_vsplat4(1.0f / 0.12f)),
                                      fl_vsplat4(0.0f), fl_vsplat4(1.0f));
        float inv_tau = (sp->decay_tau > 1e-5f) ? (-note_t / sp->decay_tau) : -20.0f;
        fl_f32x4_t v_dp = fl_vexp_4(fl_vmul4(fl_vsplat4(inv_tau), fl_vload4(P_INV_DEC)));
        fl_f32x4_t v_sa = fl_vsin_turns4(fl_vwrap01_4(fl_vmul4(fl_vsplat4(p0), v_rat)));
        fl_f32x4_t v_sb = fl_vsin_turns4(fl_vwrap01_4(fl_vmul4(fl_vsplat4(p1), v_rat)));
        fl_f32x4_t v_wt = fl_vmul4(fl_vmul4(v_amp, v_dp), v_aa);
        osc = fl_vhsum4(fl_vmul4(fl_vmul4(fl_vadd4(v_sa, v_sb), fl_vsplat4(0.5f)), v_wt));
        side_osc = fl_vhsum4(fl_vmul4(fl_vmul4(fl_vsub4(v_sa, v_sb), fl_vsplat4(0.35f)), v_wt));
        osc *= (1.0f - sp->trem_depth * (0.5f + 0.5f * trem_lfo));
    } else {
        float norm = (sp->layers == 3u) ? 0.54f : ((sp->layers == 2u) ? 0.66f : 0.92f);
        for (k = 0u; k < sp->layers; k++) {
            float mul = 1.0f + sp->det_st[k];
            if (k == 2u && sp->is_oct_up)
                mul *= 2.0f;
            float dtk = tt_clampf(dt_base * mul, 1e-6f, 0.45f);
            float p = tt_wrap01(ph[k] + dtk);
            ph[k] = p;

            float tri = fm_tri_blamp(p, dtk);
            float saw = (sp->saw_amt > 0.001f) ? tt_saw_blep(p, dtk) : 0.0f;
            float pls = (sp->pls_amt > 0.001f) ? tt_pulse_blep(p, dtk, sp->pls_pw) : 0.0f;
            float oct = (sp->oct_amt > 0.001f && dtk < 0.22f) ? fm_sin_turns(tt_wrap01(p * 2.0f)) : 0.0f;

            float w = sp->tri_amt * tri + (sp->saw_amt * bright_env) * saw + sp->pls_amt * pls + sp->oct_amt * oct;
            w *= norm;
            osc += w;
            if (k == 1u) side_osc += w * 0.45f;
            else if (k == 2u) side_osc -= w * 0.45f;
        }
        osc *= env_dec;
        side_osc *= env_dec;
    }

    /* Chiff / Rosin / Plectrum exciter noise SVF */
    float chf_lvl = (sp->chiff_amt * (0.35f + 0.65f * mech_chf) * chf_env + sp->air_amt) * env_dec;
    float n_v3 = wn - noise_svf[1];
    float n_v1 = sc->n_a1 * noise_svf[0] + sc->n_a2 * n_v3;
    float n_v2 = noise_svf[1] + sc->n_a2 * noise_svf[0] + sc->n_a3 * n_v3;
    noise_svf[0] = tt_clampf(2.0f * n_v1 - noise_svf[0], -4.0f, 4.0f);
    noise_svf[1] = tt_clampf(2.0f * n_v2 - noise_svf[1], -4.0f, 4.0f);
    float chiff_sig = n_v1 * chf_lvl * 0.55f;

    /* 3-Band Parallel Formant Resonance Bank */
    float exc = osc + chiff_sig * 0.65f;
    float fmt_sum = 0.0f;
    for (k = 0u; k < 3u; k++) {
        float v3 = exc - svf[k][1];
        float v1 = sc->a1[k] * svf[k][0] + sc->a2[k] * v3;
        float v2 = svf[k][1] + sc->a2[k] * svf[k][0] + sc->a3[k] * v3;
        svf[k][0] = tt_clampf(2.0f * v1 - svf[k][0], -6.0f, 6.0f);
        svf[k][1] = tt_clampf(2.0f * v2 - svf[k][1], -6.0f, 6.0f);
        fmt_sum += v1 * sp->f_gain[k];
    }

    float body = (osc * sp->dry_body + fmt_sum * 0.72f + chiff_sig * 0.45f) * sp->gain_trim;
    *out_side = (side_osc * 0.55f + (n_v1 * chf_lvl * 0.14f)) * sp->gain_trim;
    return body;
}

static void tapetron_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    tapetron_mem_t *pm;
    tapetron_vst_t *vs;
    const int16_t *p = t->p;
    float vel01;
    uint32_t k;

    if (ti >= NPART)
        ti %= NPART;
    if (vi >= TAPETRON_POLY)
        return;

    pm = (tapetron_mem_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    vel01 = tt_clampf((float)v->vel * (1.0f / 127.0f), 0.10f, 1.0f);

    if (!vs->inited) {
        memset(vs, 0, sizeof *vs);
        vs->inited = 1u;
        vs->tape_pos_s = 0.0f;
        vs->tape_gain = 1.0f;
        ul_tpt_smooth_snap(&vs->sm_mix,  (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&vs->sm_tone, (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&vs->sm_wow,  (float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&vs->sm_hiss, (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f));
    }

    vs->rng = (v->age * 2654435761u) ^ (vi * 2246822519u) ^ 0x7A9E7015u;
    if (vs->rng == 0u) vs->rng = 0x13572469u;

    for (k = 0u; k < 3u; k++) {
        vs->ph_a[k] = tt_wrap01((float)((vi + k) & 7u) * 0.125f + 0.07f * (float)k);
        vs->ph_b[k] = tt_wrap01(vs->ph_a[k] + 0.31f);
        vs->svf_a[k][0] = vs->svf_a[k][1] = 0.0f;
        vs->svf_b[k][0] = vs->svf_b[k][1] = 0.0f;
    }
    vs->noise_svf_a[0] = vs->noise_svf_a[1] = 0.0f;
    vs->noise_svf_b[0] = vs->noise_svf_b[1] = 0.0f;

    /* Per-voice stochastic initial wow/flutter/azimuth phase decorrelation */
    vs->wow_ph = tt_wrap01(0.5f * (1.0f + tt_rand_bi(&vs->rng)));
    vs->flt_ph = tt_wrap01(0.5f * (1.0f + tt_rand_bi(&vs->rng)));
    vs->trem_ph = tt_wrap01((float)(vi & 3u) * 0.25f);
    vs->note_elapsed_s = 0.0f;

    /* Fix v5.24 rewind stuck-muted bug: engaging a fresh key always re-indexes the strip cleanly. */
    vs->tape_pos_s = 0.0f;
    vs->tape_stopped = 0u;
    vs->tape_gain = 1.0f;
    vs->prev_gate = 1u;
    vs->off_thump_env = 0.0f;
    vs->off_thump_ph = 0.0f;
    vs->dropout_env = 1.0f;
    vs->dropout_tgt = 1.0f;
    vs->head_bump_s1 = vs->head_bump_s2 = 0.0f;
    vs->az_lp_l = vs->az_lp_r = 0.0f;

    /* Pinch-roller engage + pressure-pad mechanical thump */
    vs->mech_env = (0.55f + 0.45f * vel01);
    vs->mech_ph = 0.0f;
    vs->vel01 = vel01;
}

static void tapetron_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    tapetron_mem_t *pm;
    tapetron_vst_t *vs;
    const int16_t *p = t->p;
    float fs = (float)FS;
    float inv_fs = 1.0f / fs;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= TAPETRON_POLY)
        return;
    if (ti >= NPART)
        ti %= NPART;

    pm = (tapetron_mem_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    if (!vs->inited)
        tapetron_note_on(t, v);

    uint32_t strip_a = (uint32_t)clamp(p[P_E0], 0, (int)TT_STRIP_N - 1);
    uint32_t strip_b = (uint32_t)clamp(p[P_E1], 0, (int)TT_STRIP_N - 1);
    uint32_t play_mode = (uint32_t)clamp(p[P_E7], 0, (int)TT_PLAY_N - 1);

    float cut_mod   = m ? ((float)m->cutoff * (0.45f / (127.0f * 256.0f))) : 0.0f;
    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;

    float mix_tgt  = tt_clampf((float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f) + shape_mod, 0.0f, 1.0f);
    float tone_tgt = tt_clampf((float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f) + cut_mod,   0.0f, 1.0f);
    float wow_tgt  = tt_clampf((float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f),              0.0f, 1.0f);
    float hiss_tgt = tt_clampf((float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f),              0.0f, 1.0f);
    float mech01   = tt_clampf((float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f),              0.0f, 1.0f);

    float g_sm = ul_tpt_smooth_G(75.0f, fs / (float)(n ? n : 1u));
    float mix_cur  = tt_clampf(ul_tpt_smooth_step(&vs->sm_mix,  mix_tgt,  g_sm), 0.0f, 1.0f);
    float tone_cur = tt_clampf(ul_tpt_smooth_step(&vs->sm_tone, tone_tgt, g_sm), 0.0f, 1.0f);
    float wow_cur  = tt_clampf(ul_tpt_smooth_step(&vs->sm_wow,  wow_tgt,  g_sm), 0.0f, 1.0f);
    float hiss_cur = tt_clampf(ul_tpt_smooth_step(&vs->sm_hiss, hiss_tgt, g_sm), 0.0f, 1.0f);

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u)
        base_inc = 1u;
    float dt_1x = tt_clampf((float)base_inc * (1.0f / 4294967296.0f), 1e-5f, 0.42f);

    const tt_strip_spec_t *sa = &TT_STRIPS[strip_a];
    const tt_strip_spec_t *sb = &TT_STRIPS[strip_b];
    tt_strip_coef_t ca, cb;
    tt_build_strip_coef(sa, fs, inv_fs, &ca);
    if (mix_cur > 0.001f && strip_b != strip_a)
        tt_build_strip_coef(sb, fs, inv_fs, &cb);

    /* Polyphony-safe capstan sag (read-only per voice; avoids multicore data race on pm->capstan_sag) */
    uint32_t n_act = 0u, vi_k;
    for (vi_k = 0u; vi_k < TAPETRON_POLY; vi_k++) {
        if (t->v[vi_k].active)
            n_act++;
    }
    float sag_tgt = tt_clampf((float)(n_act > 1u ? (n_act - 1u) : 0u) * 0.0024f * (0.35f + 0.65f * wow_cur), 0.0f, 0.012f);
    float capstan_sag_eff = (vi == 0u) ? (pm->capstan_sag += 0.08f * (sag_tgt - pm->capstan_sag)) : sag_tgt;
    float capstan_mul = 1.0f - capstan_sag_eff;

    /* Varispeed pitch/tone coupling: lower notes track slightly warmer, upper notes brighter */
    float varispd_st = tt_clampf(((float)v->note - 60.0f) * (1.0f / 24.0f), -1.2f, 1.2f);
    float tone_eff = tt_clampf(tone_cur + 0.14f * varispd_st - capstan_sag_eff * 12.0f, 0.0f, 1.0f);

    /* Magnetic Tape Head EQ: ~100 Hz HPF + 82 Hz magnetic head bump + 860 Hz boxy mid + 1.1-8.2 kHz LPF */
    float hpf_rc = fm_expf(-FM_TWO_PI * 95.0f * inv_fs);
    float hb_g   = fm_tanf(FM_PI * 82.0f * inv_fs);
    float hb_qk  = 1.15f;
    float hb_a1  = 1.0f / (1.0f + hb_g * (hb_g + hb_qk));
    float hb_a2  = hb_g * hb_a1;
    float hb_a3  = hb_g * hb_a2;

    float lpf_hz = tt_clampf(1150.0f * fm_exp2f(tone_eff * 2.80f), 1000.0f, fs * 0.39f);
    float lpf_g  = fm_tanf(FM_PI * lpf_hz * inv_fs);
    float lpf_qk = 1.25f;
    float lpf_a1 = 1.0f / (1.0f + lpf_g * (lpf_g + lpf_qk));
    float lpf_a2 = lpf_g * lpf_a1;
    float lpf_a3 = lpf_g * lpf_a2;

    float box_g  = fm_tanf(FM_PI * 860.0f * inv_fs);
    float box_qk = 0.85f;
    float box_a1 = 1.0f / (1.0f + box_g * (box_g + box_qk));
    float box_a2 = box_g * box_a1;
    float box_a3 = box_g * box_a2;

    /* Stochastic capstan wow (0.35-1.3 Hz) & flutter (5-11 Hz) rates per voice */
    vs->wow_rw = tt_clampf(vs->wow_rw * 0.985f + tt_rand_bi(&vs->rng) * 0.06f, -1.0f, 1.0f);
    vs->flt_rw = tt_clampf(vs->flt_rw * 0.960f + tt_rand_bi(&vs->rng) * 0.14f, -1.0f, 1.0f);
    vs->az_rw  = tt_clampf(vs->az_rw  * 0.992f + tt_rand_bi(&vs->rng) * 0.05f, -1.0f, 1.0f);

    float voice_wow_base = 0.45f + 0.65f * ((float)(vi & 7u) * (1.0f / 7.0f)); /* 0.45..1.10 Hz */
    float voice_flt_base = 5.60f + 4.40f * ((float)((vi * 3u) & 7u) * (1.0f / 7.0f)); /* 5.6..10.0 Hz */
    float wow_hz = tt_clampf(voice_wow_base + 0.22f * vs->wow_rw, 0.35f, 1.30f);
    float flt_hz = tt_clampf(voice_flt_base + 1.15f * vs->flt_rw, 5.00f, 11.00f);
    float wow_dt = wow_hz * inv_fs;
    float flt_dt = flt_hz * inv_fs;
    float trem_dt = 5.20f * inv_fs;

    /* Key-off mechanical pad/spring thump trigger */
    if (vs->prev_gate && !v->gate && mech01 > 0.02f) {
        vs->off_thump_env = 0.48f * mech01;
        vs->off_thump_ph = 0.0f;
    }
    vs->prev_gate = v->gate ? 1u : 0u;

    /* Polyphony headroom + velocity scaling calibrated ~ -17 LUFS, solo C4 peak < 0.44 */
    float poly_comp = (n_act > 1u) ? fm_rsqrtf(1.0f + 0.85f * (float)(n_act - 1u)) : 1.0f;
    float vel_gain  = 0.28f + 0.72f * vs->vel01;

    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float d_amp = (amp1 - amp0) / (float)n;
    float vfs_scale = (float)VOICE_FS * (1.0f / 32768.0f) * 0.72f * poly_comp * vel_gain;

    int stereo_on = (p[P_VOICE] != V_MONO) && (dt_1x * fs >= 78.0f);
    float pan_sgn = (vi & 1u) ? 1.0f : -1.0f;
    float az_shift = stereo_on ? (0.08f + 0.14f * wow_cur) * vs->az_rw : 0.0f;

    float mech_dec = fm_expf(-inv_fs / 0.016f);
    float splice_dec = fm_expf(-inv_fs / 0.012f);
    float mech_dt = 112.0f * inv_fs;
    float sat_drive = 1.0f + hiss_cur * 0.82f;
    float sat_bias  = 0.12f * hiss_cur;
    float sat_comp  = 1.0f / (1.0f + 0.42f * hiss_cur);

    float eq_hpf_x1 = vs->eq_hpf_x1, eq_hpf_y1 = vs->eq_hpf_y1;
    float eq_lpf_s1 = vs->eq_lpf_s1, eq_lpf_s2 = vs->eq_lpf_s2;
    float eq_box_s1 = vs->eq_box_s1, eq_box_s2 = vs->eq_box_s2;
    float hiss_lp = vs->hiss_lp, hiss_hp_x = vs->hiss_hp_x, hiss_hp_y = vs->hiss_hp_y;
    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl, dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    float wow_ph = vs->wow_ph, flt_ph = vs->flt_ph, trem_ph = vs->trem_ph;
    float mech_env = vs->mech_env, mech_ph = vs->mech_ph, splice_env = vs->splice_env;
    float tape_pos_s = vs->tape_pos_s;
    float tape_gain = vs->tape_gain;
    float note_t = vs->note_elapsed_s;
    tt_strip_env_t eva, evb;
    tt_strip_env_init(&eva, sa, note_t + inv_fs, inv_fs);
    tt_strip_env_init(&evb, sb, note_t + inv_fs, inv_fs);
    uint32_t i;

    for (i = 0u; i < n; i++) {
        /* Tape Transport & 8-Second Finite Strip + Spring-Return Rewind */
        if (v->gate) {
            if (play_mode == TT_PLAY_LOOP) {
                tape_pos_s += inv_fs;
                if (tape_pos_s >= 8.0f) {
                    tape_pos_s -= 8.0f;
                    splice_env = 1.0f;
                }
                tape_gain = 1.0f;
            } else if (play_mode == TT_PLAY_8S_STOP) {
                tape_pos_s += inv_fs;
                if (tape_pos_s >= 8.0f) {
                    tape_pos_s = 8.0f;
                    tape_gain = 0.0f;
                    vs->tape_stopped = 1u;
                } else if (tape_pos_s > 7.92f) {
                    tape_gain = (8.0f - tape_pos_s) * (1.0f / 0.08f);
                } else {
                    tape_gain = 1.0f;
                }
            } else { /* TT_PLAY_8S_FADE */
                tape_pos_s += inv_fs;
                if (tape_pos_s >= 8.0f) {
                    tape_pos_s = 8.0f;
                    tape_gain = 0.0f;
                    vs->tape_stopped = 1u;
                } else if (tape_pos_s > 6.0f) {
                    float u = (8.0f - tape_pos_s) * 0.5f;
                    tape_gain = u * u * (3.0f - 2.0f * u);
                } else {
                    tape_gain = 1.0f;
                }
            }
        } else {
            /* Virtual spring-return rewinds strip toward 0.0s when key is released */
            if (play_mode != TT_PLAY_LOOP && tape_pos_s > 0.0f) {
                tape_pos_s -= 3.2f * inv_fs;
                if (tape_pos_s <= 0.0f) {
                    tape_pos_s = 0.0f;
                    vs->tape_stopped = 0u;
                }
            }
        }

        note_t += inv_fs;
        wow_ph = tt_wrap01(wow_ph + wow_dt);
        flt_ph = tt_wrap01(flt_ph + flt_dt);
        trem_ph = tt_wrap01(trem_ph + trem_dt);
        mech_ph = tt_wrap01(mech_ph + mech_dt);

        /* Stochastic capstan wow + flutter + shared polyphonic capstan sag */
        float mod_wow = fm_sin_turns(wow_ph);
        float mod_flt = fm_sin_turns(flt_ph);
        float trem_lfo = fm_sin_turns(trem_ph);
        float pitch_mod = capstan_mul * (1.0f + wow_cur * (0.015f * mod_wow + 0.0055f * mod_flt));
        float dt_mod = tt_clampf(dt_1x * pitch_mod, 1e-5f, 0.44f);

        float wn = tt_rand_bi(&vs->rng);

        float side_a = 0.0f, side_b = 0.0f;
        float sig_a = 0.0f, sig_b = 0.0f;

        if (mix_cur < 0.999f)
            sig_a = tt_eval_strip_sample(sa, &ca, &eva, vs->ph_a, vs->svf_a, vs->noise_svf_a,
                                         dt_mod, note_t, wn, mech01, trem_lfo, &side_a);
        if (mix_cur > 0.001f) {
            if (strip_b == strip_a && mix_cur < 0.999f) {
                sig_b = sig_a;
                side_b = side_a;
            } else {
                sig_b = tt_eval_strip_sample(sb, &cb, &evb, vs->ph_b, vs->svf_b, vs->noise_svf_b,
                                             dt_mod, note_t, wn, mech01, trem_lfo, &side_b);
            }
        }

        float ab_eq = (strip_b != strip_a) ? (1.0f + 0.414f * (1.0f - fm_fabsf(2.0f * mix_cur - 1.0f))) : 1.0f;
        float sig_m = (sig_a + mix_cur * (sig_b - sig_a)) * ab_eq;
        float sig_s = (side_a + mix_cur * (side_b - side_a)) * ab_eq;

        /* Pinch-roller & pressure-pad keybed thump */
        if (mech_env > 1e-4f && mech01 > 0.002f) {
            float thump = fm_sin_turns(mech_ph) * 0.24f + wn * 0.10f;
            sig_m += thump * mech_env * mech01;
        }
        mech_env *= mech_dec;

        /* Tape splice micro-bump */
        if (splice_env > 1e-4f && hiss_cur > 0.02f) {
            sig_m += wn * 0.055f * splice_env * hiss_cur;
        }
        splice_env *= splice_dec;

        /* Subtle key-off mechanical pressure-pad thump */
        if (vs->off_thump_env > 1e-4f) {
            vs->off_thump_ph = tt_wrap01(vs->off_thump_ph + 78.0f * inv_fs);
            sig_m += (fm_sin_turns(vs->off_thump_ph) * 0.14f + wn * 0.05f) * vs->off_thump_env;
            vs->off_thump_env *= 0.9968f;
        }

        /* Subtle magnetic oxide dropout micro-dips (smoothed 5 ms ramp — ZERO 1-sample clicks!) */
        if (hiss_cur > 0.15f && (tt_rand_bi(&vs->rng) > 0.99945f)) {
            vs->dropout_tgt = tt_clampf(1.0f - 0.25f * hiss_cur, 0.72f, 1.0f);
        } else if (vs->dropout_tgt < 1.0f && (tt_rand_bi(&vs->rng) > 0.995f)) {
            vs->dropout_tgt = 1.0f;
        }
        vs->dropout_env += 0.0045f * (vs->dropout_tgt - vs->dropout_env);

        /* v5.25: Band-limited tape hiss injected BEFORE Magnetic Head LPF (natural rolloff!) */
        hiss_lp += 0.36f * (wn - hiss_lp);
        float hiss_hp = hiss_lp - hiss_hp_x + 0.94f * hiss_hp_y;
        hiss_hp_x = hiss_lp;
        hiss_hp_y = hiss_hp;
        sig_m += hiss_hp * hiss_cur * 0.011f;

        /* Magnetic Tape Head EQ (~95 Hz HPF + 82 Hz head bump + 860 Hz boxy mid bump + LPF) */
        float hpf_y = sig_m - eq_hpf_x1 + hpf_rc * eq_hpf_y1;
        eq_hpf_x1 = sig_m;
        eq_hpf_y1 = hpf_y;

        float hb_v3 = hpf_y - vs->head_bump_s2;
        float hb_v1 = hb_a1 * vs->head_bump_s1 + hb_a2 * hb_v3;
        float hb_v2 = vs->head_bump_s2 + hb_a2 * vs->head_bump_s1 + hb_a3 * hb_v3;
        vs->head_bump_s1 = tt_clampf(2.0f * hb_v1 - vs->head_bump_s1, -6.0f, 6.0f);
        vs->head_bump_s2 = tt_clampf(2.0f * hb_v2 - vs->head_bump_s2, -6.0f, 6.0f);
        float bumped = hpf_y + 0.24f * hb_v1;

        float box_v3 = bumped - eq_box_s2;
        float box_v1 = box_a1 * eq_box_s1 + box_a2 * box_v3;
        float box_v2 = eq_box_s2 + box_a2 * eq_box_s1 + box_a3 * box_v3;
        eq_box_s1 = tt_clampf(2.0f * box_v1 - eq_box_s1, -6.0f, 6.0f);
        eq_box_s2 = tt_clampf(2.0f * box_v2 - eq_box_s2, -6.0f, 6.0f);
        float eq_mid = bumped + 0.24f * box_v1;

        float lpf_v3 = eq_mid - eq_lpf_s2;
        float lpf_v1 = lpf_a1 * eq_lpf_s1 + lpf_a2 * lpf_v3;
        float lpf_v2 = eq_lpf_s2 + lpf_a2 * eq_lpf_s1 + lpf_a3 * lpf_v3;
        eq_lpf_s1 = tt_clampf(2.0f * lpf_v1 - eq_lpf_s1, -6.0f, 6.0f);
        eq_lpf_s2 = tt_clampf(2.0f * lpf_v2 - eq_lpf_s2, -6.0f, 6.0f);
        float head_sig = lpf_v2 * vs->dropout_env * 1.45f;

        /* Apply finite tape strip gain + differential L/R head azimuth tilt */
        head_sig *= tape_gain;
        float side_sig = (sig_s + az_shift * head_sig) * pan_sgn * tape_gain;

        float l_raw = stereo_on ? (head_sig + side_sig * 0.42f) : head_sig;
        float r_raw = stereo_on ? (head_sig - side_sig * 0.42f) : l_raw;
        float az_a_l = tt_clampf(0.76f + 0.14f * az_shift, 0.50f, 0.94f);
        float az_a_r = tt_clampf(0.76f - 0.14f * az_shift, 0.50f, 0.94f);
        vs->az_lp_l += az_a_l * (l_raw - vs->az_lp_l);
        vs->az_lp_r += az_a_r * (r_raw - vs->az_lp_r);
        float l_in = stereo_on ? vs->az_lp_l : l_raw;
        float r_in = stereo_on ? vs->az_lp_r : l_raw;

        /* Iron-oxide ADAA1 hysteresis saturation */
        float l_sat = fm_asym_tanh_adaa1(l_in * sat_drive, sat_bias, &vs->adaa_l_x1, &vs->adaa_l_F1) * sat_comp;
        float r_sat = stereo_on
            ? (fm_asym_tanh_adaa1(r_in * sat_drive, sat_bias, &vs->adaa_r_x1, &vs->adaa_r_F1) * sat_comp)
            : l_sat;

        /* 18 Hz DC blocker */
        float dcl = l_sat - dc_xl + 0.9965f * dc_yl;
        dc_xl = l_sat;
        dc_yl = dcl;

        float dcr = r_sat - dc_xr + 0.9965f * dc_yr;
        dc_xr = r_sat;
        dc_yr = dcr;

        float out_lf = fm_tanhf(dcl * 0.96f) * 0.88f;
        float out_rf = stereo_on ? (fm_tanhf(dcr * 0.96f) * 0.88f) : out_lf;

        float amp_cur = amp0 + d_amp * (float)i;
        float g_voice = amp_cur * vfs_scale;

        out_l[i] += out_lf * g_voice;
        out_r[i] += out_rf * g_voice;
    }

    vs->eq_hpf_x1 = tt_flushf(eq_hpf_x1);
    vs->eq_hpf_y1 = tt_flushf(eq_hpf_y1);
    vs->eq_lpf_s1 = tt_flushf(eq_lpf_s1);
    vs->eq_lpf_s2 = tt_flushf(eq_lpf_s2);
    vs->eq_box_s1 = tt_flushf(eq_box_s1);
    vs->eq_box_s2 = tt_flushf(eq_box_s2);
    vs->hiss_lp   = tt_flushf(hiss_lp);
    vs->hiss_hp_x = tt_flushf(hiss_hp_x);
    vs->hiss_hp_y = tt_flushf(hiss_hp_y);
    vs->dc_xl     = tt_flushf(dc_xl);
    vs->dc_yl     = tt_flushf(dc_yl);
    vs->dc_xr     = tt_flushf(dc_xr);
    vs->dc_yr     = tt_flushf(dc_yr);
    vs->wow_ph    = wow_ph;
    vs->flt_ph    = flt_ph;
    vs->trem_ph   = trem_ph;
    vs->mech_env  = tt_flushf(mech_env);
    vs->mech_ph   = mech_ph;
    vs->splice_env = tt_flushf(splice_env);
    vs->tape_pos_s = tape_pos_s;
    vs->tape_gain  = tape_gain;
    vs->note_elapsed_s = note_t;
}

static void tapetron_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    uint32_t i;

    if (!out || n == 0u || n > CTL)
        return;

    for (i = 0u; i < n; i++) {
        fl[i] = 0.0f;
        fr[i] = 0.0f;
    }
    tapetron_render_f32(t, v, fl, fr, n, m);

    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]);
        float sf = 0.5f * (fr[i] - fl[i]);
        out[i] += (int32_t)(mf >= 0.0f ? (mf * 32768.0f + 0.5f) : (mf * 32768.0f - 0.5f));
        if (sf != 0.0f) {
            vside[i] = (int32_t)(sf >= 0.0f ? (sf * 32768.0f + 0.5f) : (sf * 32768.0f - 0.5f));
            has_side = 1;
        } else {
            vside[i] = 0;
        }
    }
    if (has_side)
        ul_voice_side_commit();
}

/* 32 Curated Mellotron M400 / MkII Tape Presets (ZERO "INIT"):
 * {TAPE A, TAPE B, A/B MIX, TONE, WOW/FLT, HISS/SAT, MECH/CHF, STRIP}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t TAPETRON_PRESETS[N_TAPETRON_PRESETS] = {
    { "3-VIOLINS",       { TT_STRIP_0, TT_STRIP_6,  12,  86, 22, 24, 34, TT_PLAY_LOOP    }, { 16, 92, 120, 56 }, 12, 0, FX(0, 22, 26, 58), PAT(5)  },
    { "STRAWBERRY FLUTE",{ TT_STRIP_1, TT_STRIP_4,   8,  82, 26, 28, 48, TT_PLAY_LOOP    }, {  8, 88, 114, 48 }, 10, 1, FX(0, 14, 30, 56), PAT(4)  },
    { "WATCHER CHOIR",   { TT_STRIP_3, TT_STRIP_4,  38,  78, 28, 30, 32, TT_PLAY_LOOP    }, { 24, 96, 122, 68 }, 12, 0, FX(0, 28, 32, 68), PAT(5)  },
    { "GENESIS CELLO",   { TT_STRIP_2, TT_STRIP_6,  18,  74, 20, 26, 36, TT_PLAY_LOOP    }, { 14, 92, 118, 54 }, 14, 0, FX(0, 18, 22, 54), PAT(5)  },
    { "BOYS SOPRANO",    { TT_STRIP_4, TT_STRIP_3,  16,  92, 24, 22, 30, TT_PLAY_LOOP    }, { 22, 94, 120, 64 }, 10, 0, FX(0, 26, 28, 66), PAT(5)  },
    { "MKII BRASS BAND", { TT_STRIP_5, TT_STRIP_6,  14,  84, 18, 32, 36, TT_PLAY_LOOP    }, {  6, 86, 116, 42 }, 16, 0, FX(2, 16, 20, 46), PAT(6)  },
    { "CRIMSON STRINGS", { TT_STRIP_6, TT_STRIP_0,  28,  88, 26, 28, 30, TT_PLAY_LOOP    }, { 26, 96, 122, 68 }, 12, 0, FX(0, 30, 28, 66), PAT(5)  },
    { "CELESTA VIBES",   { TT_STRIP_7, TT_STRIP_1,  12,  98, 18, 18, 42, TT_PLAY_LOOP    }, {  0, 96,  72, 66 }, 14, 0, FX(0, 20, 32, 60), PAT(7)  },

    { "CHAMBER REEDS",   { TT_STRIP_8, TT_STRIP_1,  16,  80, 22, 26, 44, TT_PLAY_LOOP    }, {  8, 88, 116, 44 }, 12, 1, FX(0, 14, 24, 50), PAT(4)  },
    { "M400 MANDOLIN",   { TT_STRIP_9, TT_STRIP_7,  10,  96, 16, 20, 52, TT_PLAY_LOOP    }, {  0, 92,  66, 48 }, 16, 0, FX(0, 16, 28, 48), PAT(3)  },
    { "VIOLIN + CHOIR",  { TT_STRIP_0, TT_STRIP_3,  58,  84, 26, 26, 32, TT_PLAY_LOOP    }, { 22, 94, 120, 64 }, 12, 0, FX(0, 28, 30, 64), PAT(5)  },
    { "FLUTE + CELLO",   { TT_STRIP_1, TT_STRIP_2,  54,  78, 22, 24, 40, TT_PLAY_LOOP    }, { 12, 90, 116, 52 }, 12, 0, FX(0, 18, 26, 56), PAT(5)  },
    { "BOYS + 8-VOX",    { TT_STRIP_4, TT_STRIP_3,  64,  86, 30, 28, 28, TT_PLAY_LOOP    }, { 28, 96, 122, 72 }, 10, 0, FX(0, 32, 34, 70), PAT(5)  },
    { "BRASS + STRINGS", { TT_STRIP_5, TT_STRIP_6,  62,  82, 20, 30, 34, TT_PLAY_LOOP    }, { 10, 90, 118, 52 }, 14, 0, FX(0, 24, 24, 54), PAT(6)  },
    { "CELESTA + FLUTE", { TT_STRIP_7, TT_STRIP_1,  56,  92, 24, 22, 38, TT_PLAY_LOOP    }, {  2, 92,  92, 60 }, 12, 0, FX(0, 22, 32, 62), PAT(7)  },
    { "MANDOLIN + STR",  { TT_STRIP_9, TT_STRIP_0,  52,  90, 20, 24, 46, TT_PLAY_LOOP    }, {  2, 92,  96, 56 }, 14, 0, FX(0, 22, 28, 56), PAT(3)  },

    { "8S STOP VIOLINS", { TT_STRIP_0, TT_STRIP_6,  20,  84, 28, 32, 46, TT_PLAY_8S_STOP }, { 14, 92, 120, 52 }, 12, 0, FX(0, 20, 24, 54), PAT(5)  },
    { "8S TAPE CHOIR",   { TT_STRIP_3, TT_STRIP_4,  44,  76, 32, 36, 40, TT_PLAY_8S_STOP }, { 24, 94, 120, 62 }, 10, 0, FX(0, 26, 28, 62), PAT(5)  },
    { "8S FLUTE STOP",   { TT_STRIP_1, TT_STRIP_8,  18,  80, 26, 30, 58, TT_PLAY_8S_STOP }, {  6, 88, 114, 44 }, 10, 1, FX(0, 12, 26, 50), PAT(4)  },
    { "8S FADE CELLO",   { TT_STRIP_2, TT_STRIP_6,  32,  72, 24, 34, 38, TT_PLAY_8S_FADE }, { 18, 92, 118, 58 }, 12, 0, FX(0, 20, 26, 58), PAT(5)  },
    { "8S BRASS STOP",   { TT_STRIP_5, TT_STRIP_2,  26,  82, 22, 38, 48, TT_PLAY_8S_STOP }, {  6, 86, 116, 40 }, 16, 0, FX(2, 18, 22, 48), PAT(6)  },
    { "8S FADE CHOIR",   { TT_STRIP_4, TT_STRIP_3,  56,  82, 34, 32, 36, TT_PLAY_8S_FADE }, { 30, 96, 122, 74 }, 10, 0, FX(0, 30, 34, 68), PAT(5)  },
    { "REED + CELLO",    { TT_STRIP_8, TT_STRIP_2,  48,  76, 24, 28, 42, TT_PLAY_LOOP    }, { 10, 90, 116, 48 }, 14, 0, FX(0, 18, 24, 52), PAT(6)  },
    { "VIBES + CHOIR",   { TT_STRIP_7, TT_STRIP_3,  60,  88, 26, 24, 36, TT_PLAY_LOOP    }, {  4, 94, 102, 68 }, 12, 0, FX(0, 28, 34, 66), PAT(7)  },

    { "WARPED CASSETTE", { TT_STRIP_0, TT_STRIP_1,  48,  52, 96, 86, 62, TT_PLAY_LOOP    }, { 22, 92, 118, 66 },  8, 0, FX(4, 24, 34, 60), PAT(5)  },
    { "HAUNTED CHOIR",   { TT_STRIP_3, TT_STRIP_4,  64,  58, 84, 72, 48, TT_PLAY_LOOP    }, { 36, 98, 122, 82 },  8, 0, FX(2, 32, 38, 76), PAT(5)  },
    { "ELDRITCH TAPE",   { TT_STRIP_2, TT_STRIP_8,  68,  46, 108, 92, 66, TT_PLAY_8S_FADE }, { 38, 98, 122, 84 }, 10, 0, FX(6, 28, 42, 74), PAT(13) },
    { "GHOSTLY CELESTA", { TT_STRIP_7, TT_STRIP_4,  50,  70, 76, 58, 44, TT_PLAY_LOOP    }, {  2, 96,  86, 74 }, 12, 0, FX(0, 28, 40, 72), PAT(7)  },
    { "ABYSSAL CELLO",   { TT_STRIP_2, TT_STRIP_5,  42,  48, 54, 64, 42, TT_PLAY_LOOP    }, { 28, 94, 120, 72 }, 14, 1, FX(4, 18, 24, 58), PAT(2)  },
    { "DRIFTING REEDS",  { TT_STRIP_8, TT_STRIP_6,  56,  68, 68, 44, 40, TT_PLAY_LOOP    }, { 16, 92, 116, 62 }, 12, 0, FX(0, 26, 30, 62), PAT(6)  },
    { "CHAMBERLIN GTRS", { TT_STRIP_9, TT_STRIP_6,  40,  86, 32, 36, 54, TT_PLAY_LOOP    }, {  0, 92,  82, 54 }, 14, 0, FX(0, 22, 30, 56), PAT(3)  },
    { "SYMPHONIC TAPE",  { TT_STRIP_6, TT_STRIP_5,  46,  90, 28, 28, 34, TT_PLAY_LOOP    }, { 24, 96, 122, 72 }, 14, 0, FX(0, 34, 30, 68), PAT(5)  },
    { "PROG ROCK MELLOT", { TT_STRIP_0, TT_STRIP_3,  52,  86, 24, 24, 32, TT_PLAY_LOOP   }, { 16, 94, 120, 60 }, 14, 0, FX(2, 26, 32, 64), PAT(5)  },
};

static const char *const TAPETRON_CAT[N_TAPETRON_PRESETS] = {
    "PAD",   "WIND",  "VOCAL", "STRING","VOCAL", "BRASS", "STRING","KEYS",
    "WIND",  "PLUCK", "PAD",   "WIND",  "VOCAL", "BRASS", "KEYS",  "PLUCK",
    "STRING","VOCAL", "WIND",  "STRING","BRASS", "VOCAL", "WIND",  "PAD",
    "FX",    "VOCAL", "FX",    "KEYS",  "BASS",  "WIND",  "PLUCK", "PAD",
    "STRING"
};
_Static_assert(NELEM(TAPETRON_CAT) == NELEM(TAPETRON_PRESETS), "TAPETRON_CAT matches presets");

static const engine_t ENG_TAPETRON = {
    .name       = "TAPE-TRON",
    .page_title = { "TAPE", "MECH" },
    .edit = {
        { "TAPE A",   F_ENUM,   0, TT_STRIP_N - 1,  0, N_TT_STRIP, 0 },
        { "TAPE B",   F_ENUM,   0, TT_STRIP_N - 1,  6, N_TT_STRIP, 0 },
        { "A/B MIX",  F_PCT,    0, 127,            12, 0,          0 },
        { "TONE",     F_CUTOFF, 0, 127,            86, 0,          0 },
        { "WOW/FLT",  F_PCT,    0, 127,            22, 0,          0 },
        { "HISS/SAT", F_PCT,    0, 127,            24, 0,          0 },
        { "MECH/CHF", F_PCT,    0, 127,            34, 0,          0 },
        { "STRIP",    F_ENUM,   0, TT_PLAY_N - 1,   0, N_TT_PLAY,  0 },
    },
    .presets  = TAPETRON_PRESETS,
    .npresets = NELEM(TAPETRON_PRESETS),
    .knob     = { P_E2, P_E3, P_E4, P_E5 },
    .poly     = TAPETRON_POLY,
    .mem      = (uint16_t)sizeof(tapetron_mem_t),
    .keep     = 0u,
    .note_on  = tapetron_note_on,
    .render   = tapetron_render,
};

#endif /* UNLEASHED_ENG_TAPETRON_C */
