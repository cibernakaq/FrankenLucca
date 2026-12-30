/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #85 TAPE-TRON: Mechanical Tape-Replay Synthesizer.
 * Zero globals, zero mutable statics, zero heap, zero dependency on core.h / dsp_float.h / ul_dsp_compat.h. */
#ifndef FL_ORIG_TAPETRON_KERNEL_H
#define FL_ORIG_TAPETRON_KERNEL_H

#include "../fl_orig_dsp.h"
#include "../fl_orig_wdf.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_TT_POLY    16u
#define FL_TT_STRIP_N 10u
#define FL_TT_PLAY_N  3u

enum {
    FL_TT_STRIP_0 = 0, /* 3-VIOLINS */
    FL_TT_STRIP_1,     /* MKII FLUTE */
    FL_TT_STRIP_2,     /* M400 CELLO */
    FL_TT_STRIP_3,     /* 8-VOX CHOIR */
    FL_TT_STRIP_4,     /* BOYS CHOIR */
    FL_TT_STRIP_5,     /* MKII BRASS */
    FL_TT_STRIP_6,     /* COMB STRINGS */
    FL_TT_STRIP_7,     /* VIBES/CELEST */
    FL_TT_STRIP_8,     /* CHAMBER REED */
    FL_TT_STRIP_9      /* MANDOLIN/GTR */
};

enum {
    FL_TT_PLAY_LOOP = 0,
    FL_TT_PLAY_8S_STOP,
    FL_TT_PLAY_8S_FADE
};

typedef struct {
    float   det_st[3];   /* layer detune ratios relative to 1.0 */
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
} fl_tt_strip_spec_t;

static const fl_tt_strip_spec_t FL_TT_STRIPS[FL_TT_STRIP_N] = {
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

FL_ALIGN16 static const float FL_TT_MALLET_RAT[4]     = { 1.0f, 2.0f, 3.0f, 4.0f };
FL_ALIGN16 static const float FL_TT_MALLET_AMP[4]     = { 0.76f, 0.34f, 0.16f, 0.10f };
FL_ALIGN16 static const float FL_TT_MALLET_INV_DEC[4] = { 1.0f / 1.00f, 1.0f / 0.65f, 1.0f / 0.38f, 1.0f / 0.22f };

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
    fl_tpt_smooth_t sm_mix;
    fl_tpt_smooth_t sm_tone;
    fl_tpt_smooth_t sm_wow;
    fl_tpt_smooth_t sm_hiss;
    uint32_t        rng;
    uint32_t        last_splice_idx;
    float           vel01;
    uint8_t         inited;
    uint8_t         tape_stopped;
    uint8_t         prev_gate;
    uint8_t         rsv;
} fl_tapetron_vst_t;

typedef struct {
    float a1[3];
    float a2[3];
    float a3[3];
    float n_a1;
    float n_a2;
    float n_a3;
} fl_tt_strip_coef_t;

typedef struct {
    float swell_e, swell_r;
    float dec_e,   dec_r;
    float br_e,    br_r;
    float chf_e,   chf_r;
} fl_tt_strip_env_t;

static inline float fl_tt_flushf(float x)
{
    if (!(x >= -32.0f && x <= 32.0f)) {
        return 0.0f;
    }
    return flm_flush(x);
}

static inline float fl_tt_wrap01(float x)
{
    x -= flm_floorf(x);
    if (x < 0.0f) {
        x += 1.0f;
    }
    if (x >= 1.0f) {
        x -= 1.0f;
    }
    return x;
}

static inline float fl_tt_rand_bi(uint32_t *rng)
{
    uint32_t s = *rng;
    if (s == 0u) {
        s = 0x9E3779B9u;
    }
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    *rng = s;
    return ((float)(int32_t)(s >> 8) * (1.0f / 8388608.0f)) - 1.0f;
}

static inline float fl_tt_polyblep(float p, float dt)
{
    if (dt <= 1e-6f || dt >= 0.49f) {
        return 0.0f;
    }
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

static inline float fl_tt_saw_blep(float p, float dt)
{
    return (2.0f * p - 1.0f) - fl_tt_polyblep(p, dt);
}

static inline float fl_tt_pulse_blep(float p, float dt, float pw)
{
    float s = (p < pw) ? 1.0f : -1.0f;
    float p2 = fl_tt_wrap01(p - pw);
    s += fl_tt_polyblep(p, dt);
    s -= fl_tt_polyblep(p2, dt);
    return s;
}

static inline void fl_tt_build_strip_coef(const fl_tt_strip_spec_t *sp, float fs, float inv_fs,
                                          fl_tt_strip_coef_t *c)
{
    uint32_t k;
    for (k = 0u; k < 3u; k++) {
        float fc = flm_clampf(sp->f_hz[k], 60.0f, fs * 0.42f);
        float g  = flm_tanf(FLM_PI * fc * inv_fs);
        float qk = sp->f_q[k];
        float a1 = 1.0f / (1.0f + g * (g + qk));
        c->a1[k] = a1;
        c->a2[k] = g * a1;
        c->a3[k] = g * c->a2[k];
    }
    {
        float fc = flm_clampf(sp->chiff_hz, 120.0f, fs * 0.42f);
        float g  = flm_tanf(FLM_PI * fc * inv_fs);
        float qk = 0.48f;
        float a1 = 1.0f / (1.0f + g * (g + qk));
        c->n_a1 = a1;
        c->n_a2 = g * a1;
        c->n_a3 = g * c->n_a2;
    }
}

static inline void fl_tt_strip_env_init(fl_tt_strip_env_t *e, const fl_tt_strip_spec_t *sp,
                                        float note_t, float inv_fs)
{
    if (sp->swell_tau > 1e-4f) {
        e->swell_e = flm_expf(-note_t / sp->swell_tau);
        e->swell_r = flm_expf(-inv_fs / sp->swell_tau);
    } else {
        e->swell_e = 0.0f;
        e->swell_r = 0.0f;
    }
    if (sp->decay_tau > 1e-4f) {
        e->dec_e = flm_expf(-note_t / sp->decay_tau);
        e->dec_r = flm_expf(-inv_fs / sp->decay_tau);
        e->br_e  = flm_expf(-note_t / 0.14f);
        e->br_r  = flm_expf(-inv_fs / 0.14f);
    } else {
        e->dec_e = 1.0f;
        e->dec_r = 1.0f;
        e->br_e  = 0.0f;
        e->br_r  = 0.0f;
    }
    if (sp->chiff_tau > 1e-4f) {
        e->chf_e = flm_expf(-note_t / sp->chiff_tau);
        e->chf_r = flm_expf(-inv_fs / sp->chiff_tau);
    } else {
        e->chf_e = 0.0f;
        e->chf_r = 0.0f;
    }
}

static inline float fl_tt_eval_strip_sample(
    const fl_tt_strip_spec_t *sp,
    const fl_tt_strip_coef_t *sc,
    fl_tt_strip_env_t *ev,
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
        float p0 = ph[0];
        float p1 = ph[1];
        p0 = fl_tt_wrap01(p0 + dt_base);
        p1 = fl_tt_wrap01(p1 + dt_base * (1.0f + sp->det_st[1]));
        ph[0] = p0;
        ph[1] = p1;

        fl_f32x4_t v_rat = fl_vload4(FL_TT_MALLET_RAT);
        fl_f32x4_t v_amp = fl_vload4(FL_TT_MALLET_AMP);
        fl_f32x4_t v_rdt = fl_vmul4(v_rat, fl_vsplat4(dt_base));
        fl_f32x4_t v_aa  = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.46f), v_rdt), fl_vsplat4(1.0f / 0.12f)),
                                      fl_vsplat4(0.0f), fl_vsplat4(1.0f));
        float inv_tau = (sp->decay_tau > 1e-5f) ? (-note_t / sp->decay_tau) : -20.0f;
        fl_f32x4_t v_dp = fl_vexp_4(fl_vmul4(fl_vsplat4(inv_tau), fl_vload4(FL_TT_MALLET_INV_DEC)));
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
            if (k == 2u && sp->is_oct_up) {
                mul *= 2.0f;
            }
            float dtk = flm_clampf(dt_base * mul, 1e-6f, 0.45f);
            float p = fl_tt_wrap01(ph[k] + dtk);
            ph[k] = p;

            float tri = flm_tri_blamp(p, dtk);
            float saw = (sp->saw_amt > 0.001f) ? fl_tt_saw_blep(p, dtk) : 0.0f;
            float pls = (sp->pls_amt > 0.001f) ? fl_tt_pulse_blep(p, dtk, sp->pls_pw) : 0.0f;
            float oct = (sp->oct_amt > 0.001f && dtk < 0.22f) ? flm_sin_turns(fl_tt_wrap01(p * 2.0f)) : 0.0f;

            float w = sp->tri_amt * tri + (sp->saw_amt * bright_env) * saw + sp->pls_amt * pls + sp->oct_amt * oct;
            w *= norm;
            osc += w;
            if (k == 1u) {
                side_osc += w * 0.45f;
            } else if (k == 2u) {
                side_osc -= w * 0.45f;
            }
        }
        osc *= env_dec;
        side_osc *= env_dec;
    }

    float chf_lvl = (sp->chiff_amt * (0.35f + 0.65f * mech_chf) * chf_env + sp->air_amt) * env_dec;
    float n_v3 = wn - noise_svf[1];
    float n_v1 = sc->n_a1 * noise_svf[0] + sc->n_a2 * n_v3;
    float n_v2 = noise_svf[1] + sc->n_a2 * noise_svf[0] + sc->n_a3 * n_v3;
    noise_svf[0] = flm_clampf(2.0f * n_v1 - noise_svf[0], -4.0f, 4.0f);
    noise_svf[1] = flm_clampf(2.0f * n_v2 - noise_svf[1], -4.0f, 4.0f);
    float chiff_sig = n_v1 * chf_lvl * 0.55f;

    float exc = osc + chiff_sig * 0.65f;
    float fmt_sum = 0.0f;
    for (k = 0u; k < 3u; k++) {
        float v3 = exc - svf[k][1];
        float v1 = sc->a1[k] * svf[k][0] + sc->a2[k] * v3;
        float v2 = svf[k][1] + sc->a2[k] * svf[k][0] + sc->a3[k] * v3;
        svf[k][0] = flm_clampf(2.0f * v1 - svf[k][0], -6.0f, 6.0f);
        svf[k][1] = flm_clampf(2.0f * v2 - svf[k][1], -6.0f, 6.0f);
        fmt_sum += v1 * sp->f_gain[k];
    }

    float body = (osc * sp->dry_body + fmt_sum * 0.72f + chiff_sig * 0.45f) * sp->gain_trim;
    *out_side = (side_osc * 0.55f + (n_v1 * chf_lvl * 0.14f)) * sp->gain_trim;
    return body;
}

static inline void fl_tapetron_note_on(fl_tapetron_vst_t *vs, const int16_t p[8],
                                       uint32_t voice_idx, uint32_t voice_age, uint8_t vel)
{
    float vel01 = flm_clampf((float)vel * (1.0f / 127.0f), 0.10f, 1.0f);
    uint32_t k;

    if (!vs->inited) {
        memset(vs, 0, sizeof(*vs));
        vs->inited = 1u;
        vs->tape_pos_s = 0.0f;
        vs->tape_gain = 1.0f;
        fl_tpt_smooth_snap(&vs->sm_mix,  (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&vs->sm_tone, (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&vs->sm_wow,  (float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&vs->sm_hiss, (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f));
    }

    vs->rng = (voice_age * 2654435761u) ^ (voice_idx * 2246822519u) ^ 0x7A9E7015u;
    if (vs->rng == 0u) {
        vs->rng = 0x13572469u;
    }

    for (k = 0u; k < 3u; k++) {
        vs->ph_a[k] = fl_tt_wrap01((float)((voice_idx + k) & 7u) * 0.125f + 0.07f * (float)k);
        vs->ph_b[k] = fl_tt_wrap01(vs->ph_a[k] + 0.31f);
        vs->svf_a[k][0] = 0.0f;
        vs->svf_a[k][1] = 0.0f;
        vs->svf_b[k][0] = 0.0f;
        vs->svf_b[k][1] = 0.0f;
    }
    vs->noise_svf_a[0] = 0.0f;
    vs->noise_svf_a[1] = 0.0f;
    vs->noise_svf_b[0] = 0.0f;
    vs->noise_svf_b[1] = 0.0f;

    vs->wow_ph = fl_tt_wrap01(0.5f * (1.0f + fl_tt_rand_bi(&vs->rng)));
    vs->flt_ph = fl_tt_wrap01(0.5f * (1.0f + fl_tt_rand_bi(&vs->rng)));
    vs->trem_ph = fl_tt_wrap01((float)(voice_idx & 3u) * 0.25f);
    vs->note_elapsed_s = 0.0f;

    vs->tape_pos_s = 0.0f;
    vs->tape_stopped = 0u;
    vs->tape_gain = 1.0f;
    vs->prev_gate = 1u;
    vs->off_thump_env = 0.0f;
    vs->off_thump_ph = 0.0f;
    vs->dropout_env = 1.0f;
    vs->dropout_tgt = 1.0f;
    vs->head_bump_s1 = 0.0f;
    vs->head_bump_s2 = 0.0f;
    vs->az_lp_l = 0.0f;
    vs->az_lp_r = 0.0f;

    vs->mech_env = 0.55f + 0.45f * vel01;
    vs->mech_ph = 0.0f;
    vs->vel01 = vel01;
}

/* Fast deterministic float helpers matching fl_simd.h (zero libm drift, zero double-precision overhead). */
static inline float fl_tt_sin_turns_f(float ph)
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

/* Clamped [7/6] Pade rational tanh: strictly monotonic, max err 9.6e-5 (-80.4 dB) on (-inf, +inf). */
static inline float fl_tt_tanh_f(float x)
{
    if (x >= 5.0f) return 1.0f;
    if (x <= -5.0f) return -1.0f;
    float x2 = x * x;
    float num = x * (((x2 + 378.0f) * x2 + 17325.0f) * x2 + 135135.0f);
    float den = ((28.0f * x2 + 3150.0f) * x2 + 62370.0f) * x2 + 135135.0f;
    return flm_clampf(num / den, -1.0f, 1.0f);
}

static inline float fl_tt_wrap01_inc(float x)
{
    return (x >= 1.0f) ? (x - 1.0f) : x;
}

static inline float fl_tt_polyblep_idt(float p, float dt, float idt)
{
    if (dt <= 1e-6f || dt >= 0.49f) {
        return 0.0f;
    }
    if (p < dt) {
        float t = p * idt;
        return t + t - t * t - 1.0f;
    }
    if (p > 1.0f - dt) {
        float t = (p - 1.0f) * idt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

static inline float fl_tt_tri_blamp_idt(float p, float dt, float idt)
{
    float y = (p < 0.5f) ? (4.0f * p - 1.0f) : (3.0f - 4.0f * p);
    if (dt > 0.0f && dt < 0.5f) {
        float k = (4.0f / 3.0f) * dt;
        float d0 = p < 0.5f ? p : (1.0f - p);
        float d1 = p > 0.5f ? (p - 0.5f) : (0.5f - p);
        if (d0 < dt) { float c = 1.0f - d0 * idt; y += k * c * c * c; }
        if (d1 < dt) { float c = 1.0f - d1 * idt; y -= k * c * c * c; }
    }
    return y;
}

/* Double-precision cached ADAA1 state matching flm_asym_tanh_adaa1 / flm_tanh_adaa1.
 * Hoists bias constants per block and caches F1_prev in double precision (1 F1 eval/sample vs 3). */
typedef struct {
    double b;
    double tb;
    double inv_d0;
    double lb;
    int    is_sym;
} fl_tt_adaa1_cfg_t;

typedef struct {
    double x1;
    double F1;
} fl_tt_adaa1_reg_t;

static inline double fl_tt_tanh_d(double x)
{
    double a = x < 0.0 ? -x : x;
    if (a < 1e-4) return x;
    if (a > 9.5) return x > 0.0 ? 1.0 : -1.0;
    double e = flm_exp_d(-2.0 * a);
    double r = (1.0 - e) / (1.0 + e);
    return x > 0.0 ? r : -r;
}

static inline double fl_tt_tanh_F1_d(double u)
{
    double au = u < 0.0 ? -u : u;
    if (au < 0.05) {
        double u2 = u * u;
        return u2 * (0.5 + u2 * (-1.0 / 12.0 + u2 * (1.0 / 45.0)));
    }
    if (au > 18.0) {
        return au - 0.6931471805599453;
    }
    /* Deterministic log1p(exp(-2*au)) via flm_exp_d + atanh series (max err 3.7e-9, zero libm). */
    double t = flm_exp_d(-2.0 * au);
    double v = t / (2.0 + t);
    double v2 = v * v;
    double p = (((((1.0 / 13.0) * v2 + (1.0 / 11.0)) * v2 + (1.0 / 9.0)) * v2
               + (1.0 / 7.0)) * v2 + (1.0 / 5.0)) * v2 + (1.0 / 3.0);
    return au + (2.0 * v * (1.0 + v2 * p)) - 0.6931471805599453;
}

static inline void fl_tt_adaa1_cfg_init(fl_tt_adaa1_cfg_t *cfg, float bias)
{
    if (bias > -1e-4f && bias < 1e-4f) {
        cfg->is_sym = 1;
        cfg->b = 0.0;
        cfg->tb = 0.0;
        cfg->inv_d0 = 1.0;
        cfg->lb = 0.0;
    } else {
        double b = (double)flm_clampf(bias, -0.55f, 0.55f);
        double tb = fl_tt_tanh_d(b);
        double d0 = 1.0 - tb * tb;
        if (d0 < 0.25) d0 = 0.25;
        cfg->is_sym = 0;
        cfg->b = b;
        cfg->tb = tb;
        cfg->inv_d0 = 1.0 / d0;
        cfg->lb = fl_tt_tanh_F1_d(b);
    }
}

static inline void fl_tt_adaa1_load(fl_tt_adaa1_reg_t *r, const fl_tt_adaa1_cfg_t *cfg, float x1_f)
{
    double x1d = (double)x1_f;
    r->x1 = x1d;
    if (cfg->is_sym) {
        r->F1 = fl_tt_tanh_F1_d(x1d);
    } else {
        r->F1 = (fl_tt_tanh_F1_d(x1d + cfg->b) - cfg->lb - cfg->tb * x1d) * cfg->inv_d0;
    }
}

static inline float fl_tt_adaa1_step(fl_tt_adaa1_reg_t *r, const fl_tt_adaa1_cfg_t *cfg, float x)
{
    double xd = (double)x;
    double x1d = r->x1;
    double dx = xd - x1d;
    double Fx;
    double y;
    if (cfg->is_sym) {
        Fx = fl_tt_tanh_F1_d(xd);
        y = ((dx < 0.0 ? -dx : dx) < 5e-3) ? fl_tt_tanh_d(0.5 * (xd + x1d)) : (Fx - r->F1) / dx;
    } else {
        Fx = (fl_tt_tanh_F1_d(xd + cfg->b) - cfg->lb - cfg->tb * xd) * cfg->inv_d0;
        y = ((dx < 0.0 ? -dx : dx) < 5e-3)
            ? (fl_tt_tanh_d(0.5 * (xd + x1d) + cfg->b) - cfg->tb) * cfg->inv_d0
            : (Fx - r->F1) / dx;
    }
    r->x1 = xd;
    r->F1 = Fx;
    return (float)y;
}

/* Internal SIMD + register-cached strip state (lives on stack per block; preserves fl_tapetron_vst_t layout). */
typedef struct {
    fl_f32x4_t v_a1, v_a2, v_a3, v_fg;
    fl_f32x4_t svf_s1, svf_s2;
    fl_f32x4_t v_rat, v_amp;
    fl_f32x4_t v_dp, v_dp_r;
    float      ph[3];
    float      nsvf0, nsvf1;
    float      mul[3];
    float      inv_mul[3];
    float      norm;
    int        has_saw, has_pls, has_oct;
    int        has_swell, has_decay, has_chiff;
} fl_tt_strip_reg_t;

static inline void fl_tt_strip_reg_load(
    fl_tt_strip_reg_t *sr,
    const fl_tt_strip_spec_t *sp,
    const fl_tt_strip_coef_t *sc,
    const fl_tt_strip_env_t *ev,
    const float ph[3],
    const float svf[3][2],
    const float nsvf[2],
    float note_t,
    float inv_fs)
{
    FL_ALIGN16 float a1[4] = { sc->a1[0], sc->a1[1], sc->a1[2], 0.0f };
    FL_ALIGN16 float a2[4] = { sc->a2[0], sc->a2[1], sc->a2[2], 0.0f };
    FL_ALIGN16 float a3[4] = { sc->a3[0], sc->a3[1], sc->a3[2], 0.0f };
    FL_ALIGN16 float fg[4] = { sp->f_gain[0], sp->f_gain[1], sp->f_gain[2], 0.0f };
    FL_ALIGN16 float s1[4] = { svf[0][0], svf[1][0], svf[2][0], 0.0f };
    FL_ALIGN16 float s2[4] = { svf[0][1], svf[1][1], svf[2][1], 0.0f };
    uint32_t k;

    (void)ev;
    sr->v_a1   = fl_vload4(a1);
    sr->v_a2   = fl_vload4(a2);
    sr->v_a3   = fl_vload4(a3);
    sr->v_fg   = fl_vload4(fg);
    sr->svf_s1 = fl_vload4(s1);
    sr->svf_s2 = fl_vload4(s2);
    sr->nsvf0  = nsvf[0];
    sr->nsvf1  = nsvf[1];
    sr->v_rat  = fl_vload4(FL_TT_MALLET_RAT);
    sr->v_amp  = fl_vload4(FL_TT_MALLET_AMP);

    if (sp->is_mallet) {
        fl_f32x4_t v_inv_d = fl_vload4(FL_TT_MALLET_INV_DEC);
        if (sp->decay_tau > 1e-5f) {
            float inv_tau = -1.0f / sp->decay_tau;
            sr->v_dp   = fl_vexp_4(fl_vmul4(fl_vsplat4(note_t * inv_tau), v_inv_d));
            sr->v_dp_r = fl_vexp_4(fl_vmul4(fl_vsplat4(inv_fs * inv_tau), v_inv_d));
        } else {
            sr->v_dp   = fl_vexp_4(fl_vmul4(fl_vsplat4(-20.0f), v_inv_d));
            sr->v_dp_r = fl_vsplat4(1.0f);
        }
    } else {
        sr->v_dp   = fl_vsplat4(0.0f);
        sr->v_dp_r = fl_vsplat4(1.0f);
    }

    for (k = 0u; k < 3u; k++) {
        float m = 1.0f + sp->det_st[k];
        if (k == 2u && sp->is_oct_up) m *= 2.0f;
        sr->ph[k]      = ph[k];
        sr->mul[k]     = m;
        sr->inv_mul[k] = 1.0f / m;
    }
    sr->norm      = (sp->layers == 3u) ? 0.54f : ((sp->layers == 2u) ? 0.66f : 0.92f);
    sr->has_saw   = (sp->saw_amt > 0.001f);
    sr->has_pls   = (sp->pls_amt > 0.001f);
    sr->has_oct   = (sp->oct_amt > 0.001f);
    sr->has_swell = (sp->swell_tau > 1e-4f);
    sr->has_decay = (sp->decay_tau > 1e-4f);
    sr->has_chiff = (sp->chiff_tau > 1e-4f);
}

static inline void fl_tt_strip_reg_store(const fl_tt_strip_reg_t *sr, float ph[3],
                                         float svf[3][2], float nsvf[2])
{
    FL_ALIGN16 float s1[4], s2[4];
    uint32_t k;
    fl_vstore4(s1, sr->svf_s1);
    fl_vstore4(s2, sr->svf_s2);
    for (k = 0u; k < 3u; k++) {
        ph[k]     = sr->ph[k];
        svf[k][0] = s1[k];
        svf[k][1] = s2[k];
    }
    nsvf[0] = sr->nsvf0;
    nsvf[1] = sr->nsvf1;
}

static inline float fl_tt_eval_strip_fast(
    const fl_tt_strip_spec_t *sp,
    const fl_tt_strip_coef_t *sc,
    fl_tt_strip_env_t *ev,
    fl_tt_strip_reg_t *sr,
    float dt_base,
    float inv_dt_base,
    float wn,
    float chf_mech_scale,
    float trem_lfo,
    float *out_side)
{
    uint32_t k;
    float osc = 0.0f;
    float side_osc = 0.0f;
    float swell      = sr->has_swell ? (0.62f + 0.38f * (1.0f - ev->swell_e)) : 1.0f;
    float env_dec    = sr->has_decay ? ev->dec_e : 1.0f;
    float bright_env = sr->has_decay ? (0.28f + 0.72f * ev->br_e) : swell;
    float chf_env    = sr->has_chiff ? ev->chf_e : 0.0f;
    ev->swell_e *= ev->swell_r;
    ev->dec_e   *= ev->dec_r;
    ev->br_e    *= ev->br_r;
    ev->chf_e   *= ev->chf_r;

    if (sp->is_mallet) {
        const fl_f32x4_t v_zero = fl_vsplat4(0.0f);
        const fl_f32x4_t v_one  = fl_vsplat4(1.0f);
        float p0 = fl_tt_wrap01_inc(sr->ph[0] + dt_base);
        float p1 = fl_tt_wrap01_inc(sr->ph[1] + dt_base * sr->mul[1]);
        sr->ph[0] = p0;
        sr->ph[1] = p1;

        fl_f32x4_t v_rdt = fl_vmul4(sr->v_rat, fl_vsplat4(dt_base));
        fl_f32x4_t v_aa  = fl_vclamp4(fl_vmul4(fl_vsub4(fl_vsplat4(0.46f), v_rdt), fl_vsplat4(1.0f / 0.12f)),
                                      v_zero, v_one);
        fl_f32x4_t v_sa  = fl_vsin_turns4(fl_vmul4(fl_vsplat4(p0), sr->v_rat));
        fl_f32x4_t v_sb  = fl_vsin_turns4(fl_vmul4(fl_vsplat4(p1), sr->v_rat));
        fl_f32x4_t v_wt  = fl_vmul4(fl_vmul4(sr->v_amp, sr->v_dp), v_aa);
        sr->v_dp = fl_vmul4(sr->v_dp, sr->v_dp_r);
        osc = fl_vhsum4(fl_vmul4(fl_vmul4(fl_vadd4(v_sa, v_sb), fl_vsplat4(0.5f)), v_wt));
        side_osc = fl_vhsum4(fl_vmul4(fl_vmul4(fl_vsub4(v_sa, v_sb), fl_vsplat4(0.35f)), v_wt));
        osc *= (1.0f - sp->trem_depth * (0.5f + 0.5f * trem_lfo));
    } else {
        float norm = sr->norm;
        float saw_w = sp->saw_amt * bright_env;
        for (k = 0u; k < sp->layers; k++) {
            float raw_dt = dt_base * sr->mul[k];
            float dtk, idt;
            if (raw_dt <= 0.45f) {
                dtk = raw_dt;
                idt = inv_dt_base * sr->inv_mul[k];
            } else {
                dtk = 0.45f;
                idt = 1.0f / 0.45f;
            }
            float p = fl_tt_wrap01_inc(sr->ph[k] + dtk);
            sr->ph[k] = p;

            float w = sp->tri_amt * fl_tt_tri_blamp_idt(p, dtk, idt);
            if (sr->has_saw) {
                w += saw_w * ((2.0f * p - 1.0f) - fl_tt_polyblep_idt(p, dtk, idt));
            }
            if (sr->has_pls) {
                float p2 = p - sp->pls_pw;
                if (p2 < 0.0f) p2 += 1.0f;
                float s = (p < sp->pls_pw) ? 1.0f : -1.0f;
                s += fl_tt_polyblep_idt(p, dtk, idt);
                s -= fl_tt_polyblep_idt(p2, dtk, idt);
                w += sp->pls_amt * s;
            }
            if (sr->has_oct && dtk < 0.22f) {
                w += sp->oct_amt * fl_tt_sin_turns_f(p + p);
            }

            w *= norm;
            osc += w;
            if (k == 1u) {
                side_osc += w * 0.45f;
            } else if (k == 2u) {
                side_osc -= w * 0.45f;
            }
        }
        osc *= env_dec;
        side_osc *= env_dec;
    }

    float chf_lvl = (sp->chiff_amt * chf_mech_scale * chf_env + sp->air_amt) * env_dec;
    float n_v3 = wn - sr->nsvf1;
    float n_v1 = sc->n_a1 * sr->nsvf0 + sc->n_a2 * n_v3;
    float n_v2 = sr->nsvf1 + sc->n_a2 * sr->nsvf0 + sc->n_a3 * n_v3;
    sr->nsvf0 = flm_clampf(2.0f * n_v1 - sr->nsvf0, -4.0f, 4.0f);
    sr->nsvf1 = flm_clampf(2.0f * n_v2 - sr->nsvf1, -4.0f, 4.0f);
    float chiff_sig = n_v1 * chf_lvl * 0.55f;

    /* 4-lane SIMD formant SVF bank (lanes 0..2 = 3 formants, lane 3 = 0) */
    const fl_f32x4_t v_zero = fl_vsplat4(0.0f);
    const fl_f32x4_t v_two  = fl_vsplat4(2.0f);
    const fl_f32x4_t v_n6   = fl_vsplat4(-6.0f);
    const fl_f32x4_t v_p6   = fl_vsplat4(6.0f);
    float exc = osc + chiff_sig * 0.65f;
    fl_f32x4_t v_v3 = fl_vsub4(fl_vsplat4(exc), sr->svf_s2);
    fl_f32x4_t v_v1 = fl_vfma4(sr->v_a1, sr->svf_s1, fl_vmul4(sr->v_a2, v_v3));
    fl_f32x4_t v_v2 = fl_vfma4(sr->v_a2, sr->svf_s1, fl_vfma4(sr->v_a3, v_v3, sr->svf_s2));
    sr->svf_s1 = fl_vclamp4(fl_vfma4(v_two, v_v1, fl_vsub4(v_zero, sr->svf_s1)), v_n6, v_p6);
    sr->svf_s2 = fl_vclamp4(fl_vfma4(v_two, v_v2, fl_vsub4(v_zero, sr->svf_s2)), v_n6, v_p6);
    float fmt_sum = fl_vhsum4(fl_vmul4(v_v1, sr->v_fg));

    float body = (osc * sp->dry_body + fmt_sum * 0.72f + chiff_sig * 0.45f) * sp->gain_trim;
    *out_side = (side_osc * 0.55f + (n_v1 * chf_lvl * 0.14f)) * sp->gain_trim;
    return body;
}

static inline void fl_tapetron_render_f32(
    fl_tapetron_vst_t *vs, float *capstan_sag, const int16_t p[8], float fs,
    uint32_t voice_idx, float dt_1x_in, uint8_t note, uint8_t gate, uint8_t is_mono,
    float cut_mod, float shape_mod, uint32_t n_act,
    float amp0, float amp1, float voice_fs_scale,
    float *out_l, float *out_r, uint32_t n)
{
    if (!vs || !out_l || !out_r || n == 0u) {
        return;
    }

    float inv_fs = 1.0f / fs;
    uint32_t strip_a = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_TT_STRIP_N - 1);
    uint32_t strip_b = (uint32_t)flm_clampi(p[1], 0, (int32_t)FL_TT_STRIP_N - 1);
    uint32_t play_mode = (uint32_t)flm_clampi(p[7], 0, (int32_t)FL_TT_PLAY_N - 1);

    float mix_tgt  = flm_clampf((float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f) + shape_mod, 0.0f, 1.0f);
    float tone_tgt = flm_clampf((float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f) + cut_mod,   0.0f, 1.0f);
    float wow_tgt  = flm_clampf((float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f),              0.0f, 1.0f);
    float hiss_tgt = flm_clampf((float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f),              0.0f, 1.0f);
    float mech01   = flm_clampf((float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f),              0.0f, 1.0f);

    float g_sm = fl_tpt_smooth_G(75.0f, fs / (float)n);
    float mix_cur  = flm_clampf(fl_tpt_smooth_step(&vs->sm_mix,  mix_tgt,  g_sm), 0.0f, 1.0f);
    float tone_cur = flm_clampf(fl_tpt_smooth_step(&vs->sm_tone, tone_tgt, g_sm), 0.0f, 1.0f);
    float wow_cur  = flm_clampf(fl_tpt_smooth_step(&vs->sm_wow,  wow_tgt,  g_sm), 0.0f, 1.0f);
    float hiss_cur = flm_clampf(fl_tpt_smooth_step(&vs->sm_hiss, hiss_tgt, g_sm), 0.0f, 1.0f);

    float dt_1x = flm_clampf(dt_1x_in, 1e-5f, 0.42f);

    const fl_tt_strip_spec_t *sa = &FL_TT_STRIPS[strip_a];
    const fl_tt_strip_spec_t *sb = &FL_TT_STRIPS[strip_b];
    fl_tt_strip_coef_t ca = { {0}, {0}, {0}, 0.0f, 0.0f, 0.0f };
    fl_tt_strip_coef_t cb = { {0}, {0}, {0}, 0.0f, 0.0f, 0.0f };
    int do_a  = (mix_cur < 0.999f);
    int do_b  = (mix_cur > 0.001f) && (strip_b != strip_a || !do_a);
    int dup_b = (mix_cur > 0.001f) && (strip_b == strip_a && do_a);
    fl_tt_build_strip_coef(sa, fs, inv_fs, &ca);
    if (do_b) {
        fl_tt_build_strip_coef(sb, fs, inv_fs, &cb);
    }

    float sag_tgt = flm_clampf((float)(n_act > 1u ? (n_act - 1u) : 0u) * 0.0024f * (0.35f + 0.65f * wow_cur), 0.0f, 0.012f);
    float capstan_sag_eff = sag_tgt;
    if (voice_idx == 0u && capstan_sag) {
        *capstan_sag += 0.08f * (sag_tgt - *capstan_sag);
        capstan_sag_eff = *capstan_sag;
    }
    float capstan_mul = 1.0f - capstan_sag_eff;

    float varispd_st = flm_clampf(((float)note - 60.0f) * (1.0f / 24.0f), -1.2f, 1.2f);
    float tone_eff = flm_clampf(tone_cur + 0.14f * varispd_st - capstan_sag_eff * 12.0f, 0.0f, 1.0f);

    float hpf_rc = flm_expf(-FLM_TAU * 95.0f * inv_fs);
    float hb_g   = flm_tanf(FLM_PI * 82.0f * inv_fs);
    float hb_qk  = 1.15f;
    float hb_a1  = 1.0f / (1.0f + hb_g * (hb_g + hb_qk));
    float hb_a2  = hb_g * hb_a1;
    float hb_a3  = hb_g * hb_a2;

    float lpf_hz = flm_clampf(1150.0f * flm_exp2f(tone_eff * 2.80f), 1000.0f, fs * 0.39f);
    float lpf_g  = flm_tanf(FLM_PI * lpf_hz * inv_fs);
    float lpf_qk = 1.25f;
    float lpf_a1 = 1.0f / (1.0f + lpf_g * (lpf_g + lpf_qk));
    float lpf_a2 = lpf_g * lpf_a1;
    float lpf_a3 = lpf_g * lpf_a2;

    float box_g  = flm_tanf(FLM_PI * 860.0f * inv_fs);
    float box_qk = 0.85f;
    float box_a1 = 1.0f / (1.0f + box_g * (box_g + box_qk));
    float box_a2 = box_g * box_a1;
    float box_a3 = box_g * box_a2;

    uint32_t rng = vs->rng;
    vs->wow_rw = flm_clampf(vs->wow_rw * 0.985f + fl_tt_rand_bi(&rng) * 0.06f, -1.0f, 1.0f);
    vs->flt_rw = flm_clampf(vs->flt_rw * 0.960f + fl_tt_rand_bi(&rng) * 0.14f, -1.0f, 1.0f);
    vs->az_rw  = flm_clampf(vs->az_rw  * 0.992f + fl_tt_rand_bi(&rng) * 0.05f, -1.0f, 1.0f);

    float voice_wow_base = 0.45f + 0.65f * ((float)(voice_idx & 7u) * (1.0f / 7.0f));
    float voice_flt_base = 5.60f + 4.40f * ((float)((voice_idx * 3u) & 7u) * (1.0f / 7.0f));
    float wow_hz = flm_clampf(voice_wow_base + 0.22f * vs->wow_rw, 0.35f, 1.30f);
    float flt_hz = flm_clampf(voice_flt_base + 1.15f * vs->flt_rw, 5.00f, 11.00f);
    float wow_dt = wow_hz * inv_fs;
    float flt_dt = flt_hz * inv_fs;
    float trem_dt = 5.20f * inv_fs;
    float off_thump_dt = 78.0f * inv_fs;

    if (vs->prev_gate && !gate && mech01 > 0.02f) {
        vs->off_thump_env = 0.48f * mech01;
        vs->off_thump_ph = 0.0f;
    }
    vs->prev_gate = gate ? 1u : 0u;

    float poly_comp = (n_act > 1u) ? flm_rsqrtf(1.0f + 0.85f * (float)(n_act - 1u)) : 1.0f;
    float vel_gain  = 0.28f + 0.72f * vs->vel01;
    float d_amp = (amp1 - amp0) / (float)n;
    float vfs_scale = voice_fs_scale * 0.72f * poly_comp * vel_gain * 0.88f;
    float amp_cur = amp0;

    int stereo_on = (!is_mono) && (dt_1x * fs >= 78.0f);
    float pan_sgn = (voice_idx & 1u) ? 1.0f : -1.0f;
    float az_shift = stereo_on ? (0.08f + 0.14f * wow_cur) * vs->az_rw : 0.0f;
    float az_a_l = flm_clampf(0.76f + 0.14f * az_shift, 0.50f, 0.94f);
    float az_a_r = flm_clampf(0.76f - 0.14f * az_shift, 0.50f, 0.94f);

    float mech_dec = flm_expf(-inv_fs / 0.016f);
    float splice_dec = flm_expf(-inv_fs / 0.012f);
    float mech_dt = 112.0f * inv_fs;
    float sat_drive = 1.0f + hiss_cur * 0.82f;
    float sat_bias  = 0.12f * hiss_cur;
    float sat_comp  = 1.0f / (1.0f + 0.42f * hiss_cur);

    /* Hoisted block invariants */
    float ab_eq = (strip_b != strip_a) ? (1.0f + 0.414f * (1.0f - flm_fabsf(2.0f * mix_cur - 1.0f))) : 1.0f;
    float chf_mech_scale = 0.35f + 0.65f * mech01;
    float hiss_scale = hiss_cur * 0.011f;
    float splice_scale = 0.055f * hiss_cur;
    float dropout_min = flm_clampf(1.0f - 0.25f * hiss_cur, 0.72f, 1.0f);
    float dt_base_cap = dt_1x * capstan_mul;
    float wow_mod_0 = wow_cur * 0.015f;
    float wow_mod_1 = wow_cur * 0.0055f;

    fl_tt_adaa1_cfg_t adaa_cfg;
    fl_tt_adaa1_reg_t adaa_l = {0}, adaa_r = {0};
    fl_tt_adaa1_cfg_init(&adaa_cfg, sat_bias);
    fl_tt_adaa1_load(&adaa_l, &adaa_cfg, vs->adaa_l_x1);
    if (stereo_on) {
        fl_tt_adaa1_load(&adaa_r, &adaa_cfg, vs->adaa_r_x1);
    }

    float eq_hpf_x1 = vs->eq_hpf_x1, eq_hpf_y1 = vs->eq_hpf_y1;
    float eq_lpf_s1 = vs->eq_lpf_s1, eq_lpf_s2 = vs->eq_lpf_s2;
    float eq_box_s1 = vs->eq_box_s1, eq_box_s2 = vs->eq_box_s2;
    float hb_s1 = vs->head_bump_s1, hb_s2 = vs->head_bump_s2;
    float az_lp_l = vs->az_lp_l, az_lp_r = vs->az_lp_r;
    float hiss_lp = vs->hiss_lp, hiss_hp_x = vs->hiss_hp_x, hiss_hp_y = vs->hiss_hp_y;
    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl, dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    float wow_ph = vs->wow_ph, flt_ph = vs->flt_ph, trem_ph = vs->trem_ph;
    float mech_env = vs->mech_env, mech_ph = vs->mech_ph, splice_env = vs->splice_env;
    float off_thump_env = vs->off_thump_env, off_thump_ph = vs->off_thump_ph;
    float dropout_env = vs->dropout_env, dropout_tgt = vs->dropout_tgt;
    float tape_pos_s = vs->tape_pos_s;
    float tape_gain = vs->tape_gain;
    uint8_t tape_stopped = vs->tape_stopped;
    float note_t = vs->note_elapsed_s;

    fl_tt_strip_env_t eva, evb;
    fl_tt_strip_env_init(&eva, sa, note_t + inv_fs, inv_fs);
    fl_tt_strip_env_init(&evb, sb, note_t + inv_fs, inv_fs);

    fl_tt_strip_reg_t sra, srb;
    if (do_a) {
        fl_tt_strip_reg_load(&sra, sa, &ca, &eva, vs->ph_a, vs->svf_a, vs->noise_svf_a, note_t + inv_fs, inv_fs);
    }
    if (do_b) {
        fl_tt_strip_reg_load(&srb, sb, &cb, &evb, vs->ph_b, vs->svf_b, vs->noise_svf_b, note_t + inv_fs, inv_fs);
    }

    FL_ALIGN16 float lfo_ph[4], lfo_s[4];
    uint32_t i;

    for (i = 0u; i < n; i++) {
        if (gate) {
            if (play_mode == FL_TT_PLAY_LOOP) {
                tape_pos_s += inv_fs;
                if (tape_pos_s >= 8.0f) {
                    tape_pos_s -= 8.0f;
                    splice_env = 1.0f;
                }
                tape_gain = 1.0f;
            } else if (play_mode == FL_TT_PLAY_8S_STOP) {
                tape_pos_s += inv_fs;
                if (tape_pos_s >= 8.0f) {
                    tape_pos_s = 8.0f;
                    tape_gain = 0.0f;
                    tape_stopped = 1u;
                } else if (tape_pos_s > 7.92f) {
                    tape_gain = (8.0f - tape_pos_s) * (1.0f / 0.08f);
                } else {
                    tape_gain = 1.0f;
                }
            } else { /* FL_TT_PLAY_8S_FADE */
                tape_pos_s += inv_fs;
                if (tape_pos_s >= 8.0f) {
                    tape_pos_s = 8.0f;
                    tape_gain = 0.0f;
                    tape_stopped = 1u;
                } else if (tape_pos_s > 6.0f) {
                    float u = (8.0f - tape_pos_s) * 0.5f;
                    tape_gain = u * u * (3.0f - 2.0f * u);
                } else {
                    tape_gain = 1.0f;
                }
            }
        } else if (play_mode != FL_TT_PLAY_LOOP && tape_pos_s > 0.0f) {
            tape_pos_s -= 3.2f * inv_fs;
            if (tape_pos_s <= 0.0f) {
                tape_pos_s = 0.0f;
                tape_stopped = 0u;
            }
        }

        note_t += inv_fs;
        wow_ph  = fl_tt_wrap01_inc(wow_ph + wow_dt);
        flt_ph  = fl_tt_wrap01_inc(flt_ph + flt_dt);
        trem_ph = fl_tt_wrap01_inc(trem_ph + trem_dt);
        mech_ph = fl_tt_wrap01_inc(mech_ph + mech_dt);

        /* Compute all 4 LFO/mech sines in one 4-lane SIMD call */
        lfo_ph[0] = wow_ph;
        lfo_ph[1] = flt_ph;
        lfo_ph[2] = trem_ph;
        lfo_ph[3] = mech_ph;
        fl_vstore4(lfo_s, fl_vsin_turns4(fl_vload4(lfo_ph)));

        float pitch_mod = 1.0f + wow_mod_0 * lfo_s[0] + wow_mod_1 * lfo_s[1];
        float dt_mod = flm_clampf(dt_base_cap * pitch_mod, 1e-5f, 0.44f);
        float inv_dt_mod = 1.0f / dt_mod;

        float wn = fl_tt_rand_bi(&rng);

        float side_a = 0.0f, side_b = 0.0f;
        float sig_a = 0.0f, sig_b = 0.0f;

        if (do_a) {
            sig_a = fl_tt_eval_strip_fast(sa, &ca, &eva, &sra, dt_mod, inv_dt_mod,
                                          wn, chf_mech_scale, lfo_s[2], &side_a);
        }
        if (do_b) {
            sig_b = fl_tt_eval_strip_fast(sb, &cb, &evb, &srb, dt_mod, inv_dt_mod,
                                          wn, chf_mech_scale, lfo_s[2], &side_b);
        } else if (dup_b) {
            sig_b = sig_a;
            side_b = side_a;
        }

        float sig_m = (sig_a + mix_cur * (sig_b - sig_a)) * ab_eq;
        float sig_s = (side_a + mix_cur * (side_b - side_a)) * ab_eq;

        if (mech_env > 1e-4f && mech01 > 0.002f) {
            float thump = lfo_s[3] * 0.24f + wn * 0.10f;
            sig_m += thump * mech_env * mech01;
        }
        mech_env *= mech_dec;

        if (splice_env > 1e-4f && hiss_cur > 0.02f) {
            sig_m += wn * splice_scale * splice_env;
        }
        splice_env *= splice_dec;

        if (off_thump_env > 1e-4f) {
            off_thump_ph = fl_tt_wrap01_inc(off_thump_ph + off_thump_dt);
            sig_m += (fl_tt_sin_turns_f(off_thump_ph) * 0.14f + wn * 0.05f) * off_thump_env;
            off_thump_env *= 0.9968f;
        }

        if (hiss_cur > 0.15f && (fl_tt_rand_bi(&rng) > 0.99945f)) {
            dropout_tgt = dropout_min;
        } else if (dropout_tgt < 1.0f && (fl_tt_rand_bi(&rng) > 0.995f)) {
            dropout_tgt = 1.0f;
        }
        dropout_env += 0.0045f * (dropout_tgt - dropout_env);

        hiss_lp += 0.36f * (wn - hiss_lp);
        float hiss_hp = hiss_lp - hiss_hp_x + 0.94f * hiss_hp_y;
        hiss_hp_x = hiss_lp;
        hiss_hp_y = hiss_hp;
        sig_m += hiss_hp * hiss_scale;

        float hpf_y = sig_m - eq_hpf_x1 + hpf_rc * eq_hpf_y1;
        eq_hpf_x1 = sig_m;
        eq_hpf_y1 = hpf_y;

        float hb_v3 = hpf_y - hb_s2;
        float hb_v1 = hb_a1 * hb_s1 + hb_a2 * hb_v3;
        float hb_v2 = hb_s2 + hb_a2 * hb_s1 + hb_a3 * hb_v3;
        hb_s1 = flm_clampf(2.0f * hb_v1 - hb_s1, -6.0f, 6.0f);
        hb_s2 = flm_clampf(2.0f * hb_v2 - hb_s2, -6.0f, 6.0f);
        float bumped = hpf_y + 0.24f * hb_v1;

        float box_v3 = bumped - eq_box_s2;
        float box_v1 = box_a1 * eq_box_s1 + box_a2 * box_v3;
        float box_v2 = eq_box_s2 + box_a2 * eq_box_s1 + box_a3 * box_v3;
        eq_box_s1 = flm_clampf(2.0f * box_v1 - eq_box_s1, -6.0f, 6.0f);
        eq_box_s2 = flm_clampf(2.0f * box_v2 - eq_box_s2, -6.0f, 6.0f);
        float eq_mid = bumped + 0.24f * box_v1;

        float lpf_v3 = eq_mid - eq_lpf_s2;
        float lpf_v1 = lpf_a1 * eq_lpf_s1 + lpf_a2 * lpf_v3;
        float lpf_v2 = eq_lpf_s2 + lpf_a2 * eq_lpf_s1 + lpf_a3 * lpf_v3;
        eq_lpf_s1 = flm_clampf(2.0f * lpf_v1 - eq_lpf_s1, -6.0f, 6.0f);
        eq_lpf_s2 = flm_clampf(2.0f * lpf_v2 - eq_lpf_s2, -6.0f, 6.0f);
        float head_sig = lpf_v2 * dropout_env * 1.45f * tape_gain;

        float l_raw, r_raw;
        float l_in, r_in;
        if (stereo_on) {
            float side_sig = (sig_s + az_shift * head_sig) * pan_sgn * tape_gain;
            l_raw = head_sig + side_sig * 0.42f;
            r_raw = head_sig - side_sig * 0.42f;
            az_lp_l += az_a_l * (l_raw - az_lp_l);
            az_lp_r += az_a_r * (r_raw - az_lp_r);
            l_in = az_lp_l;
            r_in = az_lp_r;
        } else {
            l_raw = head_sig;
            r_raw = head_sig;
            az_lp_l += az_a_l * (l_raw - az_lp_l);
            az_lp_r += az_a_r * (r_raw - az_lp_r);
            l_in = l_raw;
            r_in = l_raw;
        }

        float l_sat = fl_tt_adaa1_step(&adaa_l, &adaa_cfg, l_in * sat_drive) * sat_comp;
        float r_sat = stereo_on
            ? (fl_tt_adaa1_step(&adaa_r, &adaa_cfg, r_in * sat_drive) * sat_comp)
            : l_sat;

        float dcl = l_sat - dc_xl + 0.9965f * dc_yl;
        dc_xl = l_sat;
        dc_yl = dcl;

        float dcr = r_sat - dc_xr + 0.9965f * dc_yr;
        dc_xr = r_sat;
        dc_yr = dcr;

        float out_lf = fl_tt_tanh_f(dcl * 0.96f);
        float out_rf = stereo_on ? fl_tt_tanh_f(dcr * 0.96f) : out_lf;

        float g_voice = amp_cur * vfs_scale;
        out_l[i] += out_lf * g_voice;
        out_r[i] += out_rf * g_voice;
        amp_cur += d_amp;
    }

    if (do_a) {
        fl_tt_strip_reg_store(&sra, vs->ph_a, vs->svf_a, vs->noise_svf_a);
    }
    if (do_b) {
        fl_tt_strip_reg_store(&srb, vs->ph_b, vs->svf_b, vs->noise_svf_b);
    }
    vs->adaa_l_x1     = (float)adaa_l.x1;
    vs->adaa_l_F1     = (float)adaa_l.F1;
    if (stereo_on) {
        vs->adaa_r_x1 = (float)adaa_r.x1;
        vs->adaa_r_F1 = (float)adaa_r.F1;
    }
    vs->rng           = rng;
    vs->eq_hpf_x1     = fl_tt_flushf(eq_hpf_x1);
    vs->eq_hpf_y1     = fl_tt_flushf(eq_hpf_y1);
    vs->eq_lpf_s1     = fl_tt_flushf(eq_lpf_s1);
    vs->eq_lpf_s2     = fl_tt_flushf(eq_lpf_s2);
    vs->eq_box_s1     = fl_tt_flushf(eq_box_s1);
    vs->eq_box_s2     = fl_tt_flushf(eq_box_s2);
    vs->head_bump_s1  = fl_tt_flushf(hb_s1);
    vs->head_bump_s2  = fl_tt_flushf(hb_s2);
    vs->az_lp_l       = fl_tt_flushf(az_lp_l);
    vs->az_lp_r       = fl_tt_flushf(az_lp_r);
    vs->hiss_lp       = fl_tt_flushf(hiss_lp);
    vs->hiss_hp_x     = fl_tt_flushf(hiss_hp_x);
    vs->hiss_hp_y     = fl_tt_flushf(hiss_hp_y);
    vs->dc_xl         = fl_tt_flushf(dc_xl);
    vs->dc_yl         = fl_tt_flushf(dc_yl);
    vs->dc_xr         = fl_tt_flushf(dc_xr);
    vs->dc_yr         = fl_tt_flushf(dc_yr);
    vs->wow_ph        = wow_ph;
    vs->flt_ph        = flt_ph;
    vs->trem_ph       = trem_ph;
    vs->mech_env      = fl_tt_flushf(mech_env);
    vs->mech_ph       = mech_ph;
    vs->splice_env    = fl_tt_flushf(splice_env);
    vs->off_thump_env = fl_tt_flushf(off_thump_env);
    vs->off_thump_ph  = off_thump_ph;
    vs->dropout_env   = dropout_env;
    vs->dropout_tgt   = dropout_tgt;
    vs->tape_pos_s    = tape_pos_s;
    vs->tape_gain     = tape_gain;
    vs->tape_stopped  = tape_stopped;
    vs->note_elapsed_s = note_t;
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_TAPETRON_KERNEL_H */
