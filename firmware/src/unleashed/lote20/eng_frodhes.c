/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Clean-room physical-modeling Electric Piano & Tuned Mallet engine for Felucca Unleashed:
 *   #58 FRODHES (ENG_FRODHES, ENGI_FRODHES = 58u)
 *   Credits: inspired by and crediting leonardoMirabal/frodhes (GPL-3.0-only)
 *
 * Zero samples, zero heap, zero libm calls (uses dsp_float.h), NaN/denormal guarded:
 *   - 8 Physical Models: MK1 TINE, DYNO, WURLI, VIBES, MARIMBA, CLAV D6, PIANET, CELESTA
 *   - Nonlinear Hertzian felt/brass hammer exciter (velocity-dependent contact width)
 *   - Register-scaled damped complex-phasor modal resonator (precomputed on note-on/change)
 *   - Velocity-sensitive pickup nonlinearity + normalized asymmetric bark + DC blocker
 *   - Key-tracked ZDF tone filter + motor tremolo / suitcase stereo autopan
 *
 * Stereo Integration Note:
 *   frodhes_post() outputs Mid (L+R)/2 into out[] and writes Side (L-R)/2 into
 *   frodhes_side[part][CTL] (guarded by frodhes_sd[part]) for fx.c stereo mixing.
 */
#ifndef UNLEASHED_ENG_FRODHES_C
#define UNLEASHED_ENG_FRODHES_C

#include "../dsp_float.h"
#include "../../fl_simd.h"

#ifndef ENGI_FRODHES
#define ENGI_FRODHES 58u
#endif

#define FRODHES_POLY  16u
#if !defined(__PI32V2__)
#define FRODHES_MODES 10u
#else
#define FRODHES_MODES 4u
#endif

enum {
    FRD_MDL_MK1 = 0,
    FRD_MDL_DYNO,
    FRD_MDL_WURLI,
    FRD_MDL_VIBES,
    FRD_MDL_MARIMBA,
    FRD_MDL_CLAV,
    FRD_MDL_PIANET,
    FRD_MDL_CELESTA,
    FRD_MDL_RMI368X,  /* v5.28: RMI 368X Electra-Piano (LC harmonic organ/piano hybrid) */
    FRD_MDL_TINEFM,   /* v5.28: Tine-to-FM hybrid electric piano */
    FRD_MDL_N
};

static const char *const N_FRODHES_MODEL[FRD_MDL_N] = {
    "MK1 TINE", "DYNO", "WURLI", "VIBES", "MARIMBA", "CLAV D6", "PIANET", "CELESTA", "RMI368X", "TINE-FM"
};

typedef struct {
    float ratio[FRODHES_MODES];
    float amp[FRODHES_MODES];
    float decay[FRODHES_MODES];
    float asym;
    float click_lvl;
    float mono_trem;
    float pan_trem;
    float out_gain;
} frodhes_spec_t;

static const frodhes_spec_t FRODHES_SPEC[FRD_MDL_N] = {
#if !defined(__PI32V2__)
    /* 0: MK1 TINE — warm Rhodes fork/tonebar + realistic sustaining Euler-Bernoulli bell partials */
    { { 1.000f, 2.001f, 3.005f, 4.012f, 6.267f, 7.015f, 11.18f, 15.62f, 17.55f, 22.80f },
      { 0.86f,  0.34f,  0.16f,  0.12f,  0.22f,  0.34f,  0.22f,  0.12f,  0.09f,  0.06f  },
      { 1.05f,  0.62f,  0.42f,  0.32f,  0.26f,  0.22f,  0.16f,  0.12f,  0.09f,  0.065f },
      0.32f, 0.16f, 0.34f, 0.66f, 0.90f },
    /* 1: DYNO — Dyno-My-Piano bright scooped bell & crystal overtones */
    { { 1.000f, 2.002f, 3.010f, 4.085f, 6.280f, 8.320f, 10.65f, 13.85f, 17.58f, 21.90f },
      { 0.78f,  0.40f,  0.18f,  0.42f,  0.24f,  0.36f,  0.20f,  0.14f,  0.10f,  0.07f  },
      { 1.05f,  0.70f,  0.46f,  0.34f,  0.28f,  0.24f,  0.17f,  0.13f,  0.095f, 0.070f },
      0.26f, 0.22f, 0.32f, 0.68f, 0.88f },
    /* 2: WURLI REED — 200A struck steel reed + barky electrostatic pickup */
    { { 1.000f, 2.004f, 2.985f, 4.420f, 5.840f, 7.620f, 9.150f, 12.40f, 16.25f, 20.50f },
      { 0.88f,  0.20f,  0.44f,  0.18f,  0.30f,  0.16f,  0.18f,  0.11f,  0.08f,  0.05f  },
      { 0.90f,  0.58f,  0.46f,  0.28f,  0.20f,  0.14f,  0.10f,  0.075f, 0.055f, 0.040f },
      0.46f, 0.24f, 0.78f, 0.22f, 0.88f },
    /* 3: VIBES — arch-tuned aluminum bar (1:4:10) + mallet impact */
    { { 1.000f, 2.000f, 3.998f, 6.240f, 8.930f, 9.960f, 12.15f, 14.80f, 18.20f, 21.40f },
      { 0.92f,  0.12f,  0.34f,  0.22f,  0.14f,  0.18f,  0.10f,  0.08f,  0.06f,  0.04f  },
      { 1.25f,  0.60f,  0.44f,  0.18f,  0.14f,  0.16f,  0.09f,  0.065f, 0.045f, 0.032f },
      0.08f, 0.12f, 0.76f, 0.24f, 0.90f },
    /* 4: MARIMBA — rosewood bar + woody mallet strike + fast resonance */
    { { 1.000f, 2.758f, 3.988f, 5.420f, 7.120f, 9.450f, 11.80f, 14.20f, 17.50f, 20.80f },
      { 0.96f,  0.26f,  0.32f,  0.20f,  0.12f,  0.09f,  0.06f,  0.05f,  0.03f,  0.02f  },
      { 0.45f,  0.11f,  0.16f,  0.065f, 0.048f, 0.036f, 0.026f, 0.020f, 0.015f, 0.012f },
      0.08f, 0.26f, 0.68f, 0.32f, 1.00f },
    /* 5: CLAV D6 — Hohner Clavinet plucked/struck tangent string harmonics */
    { { 1.000f, 2.004f, 3.012f, 4.028f, 5.048f, 6.075f, 7.110f, 8.150f, 9.210f, 11.35f },
      { 0.62f,  0.48f,  0.42f,  0.34f,  0.28f,  0.24f,  0.20f,  0.16f,  0.13f,  0.09f  },
      { 0.56f,  0.44f,  0.36f,  0.30f,  0.24f,  0.20f,  0.16f,  0.13f,  0.10f,  0.075f },
      0.54f, 0.32f, 0.20f, 0.16f, 0.88f },
    /* 6: PIANET — Hohner Pianet N sticky-pad plucked steel reed (warm, almost zero thump) */
    { { 1.000f, 2.000f, 3.003f, 4.010f, 5.950f, 7.120f, 8.850f, 10.60f, 13.10f, 16.40f },
      { 0.90f,  0.28f,  0.34f,  0.18f,  0.14f,  0.10f,  0.07f,  0.05f,  0.035f, 0.025f },
      { 0.82f,  0.54f,  0.40f,  0.26f,  0.18f,  0.13f,  0.09f,  0.065f, 0.048f, 0.035f },
      0.20f, 0.04f, 0.52f, 0.34f, 0.92f },
    /* 7: CELESTA — Tuned steel plates over wood resonators (bell chime + toy piano sparkle) */
    { { 1.000f, 2.000f, 2.756f, 4.000f, 5.404f, 6.810f, 8.930f, 11.20f, 14.40f, 18.20f },
      { 0.78f,  0.36f,  0.44f,  0.28f,  0.32f,  0.18f,  0.16f,  0.12f,  0.09f,  0.06f  },
      { 0.96f,  0.58f,  0.48f,  0.34f,  0.28f,  0.20f,  0.15f,  0.11f,  0.08f,  0.06f  },
      0.10f, 0.18f, 0.24f, 0.44f, 0.88f },
    /* 8: RMI 368X — LC resonant Electra-Piano (hollow harpsichord/organ harmonic punch) */
    { { 1.000f, 2.000f, 3.000f, 4.002f, 5.004f, 6.008f, 8.010f, 9.015f, 12.02f, 16.03f },
      { 0.72f,  0.56f,  0.24f,  0.48f,  0.14f,  0.30f,  0.24f,  0.10f,  0.14f,  0.08f  },
      { 0.86f,  0.72f,  0.48f,  0.58f,  0.32f,  0.42f,  0.34f,  0.24f,  0.22f,  0.16f  },
      0.38f, 0.28f, 0.18f, 0.16f, 0.86f },
    /* 9: TINE-FM — DX-style crystalline tine coupled to warm Rhodes body */
    { { 1.000f, 2.000f, 3.000f, 7.000f, 11.00f, 13.00f, 14.01f, 15.02f, 19.04f, 23.08f },
      { 0.82f,  0.30f,  0.22f,  0.38f,  0.20f,  0.16f,  0.24f,  0.12f,  0.09f,  0.06f  },
      { 1.02f,  0.66f,  0.48f,  0.28f,  0.22f,  0.18f,  0.16f,  0.12f,  0.09f,  0.06f  },
      0.16f, 0.20f, 0.28f, 0.56f, 0.88f },
#else
    { { 1.000f, 2.001f, 7.015f, 11.18f }, { 0.86f, 0.34f, 0.42f, 0.24f }, { 1.05f, 0.62f, 0.22f, 0.16f }, 0.32f, 0.16f, 0.34f, 0.66f, 0.90f },
    { { 1.000f, 2.002f, 4.085f,  8.32f }, { 0.78f, 0.40f, 0.46f, 0.36f }, { 1.05f, 0.70f, 0.34f, 0.24f }, 0.26f, 0.22f, 0.32f, 0.68f, 0.88f },
    { { 1.000f, 2.985f, 5.840f,  9.15f }, { 0.88f, 0.46f, 0.32f, 0.20f }, { 0.90f, 0.46f, 0.20f, 0.10f }, 0.46f, 0.24f, 0.78f, 0.22f, 0.90f },
    { { 1.000f, 3.998f, 9.960f,  6.24f }, { 0.92f, 0.34f, 0.18f, 0.24f }, { 1.25f, 0.44f, 0.16f, 0.14f }, 0.08f, 0.12f, 0.76f, 0.24f, 0.92f },
    { { 1.000f, 3.988f, 2.758f,  5.42f }, { 0.96f, 0.32f, 0.28f, 0.22f }, { 0.45f, 0.16f, 0.11f, 0.065f}, 0.08f, 0.26f, 0.68f, 0.32f, 1.00f },
    { { 1.000f, 2.004f, 3.012f,  5.048f}, { 0.62f, 0.48f, 0.42f, 0.28f }, { 0.56f, 0.44f, 0.36f, 0.24f }, 0.54f, 0.32f, 0.20f, 0.16f, 0.90f },
    { { 1.000f, 2.000f, 3.003f,  5.950f}, { 0.90f, 0.28f, 0.34f, 0.14f }, { 0.82f, 0.54f, 0.40f, 0.18f }, 0.20f, 0.04f, 0.52f, 0.34f, 0.92f },
    { { 1.000f, 2.756f, 5.404f,  8.930f}, { 0.78f, 0.44f, 0.32f, 0.16f }, { 0.96f, 0.48f, 0.28f, 0.15f }, 0.10f, 0.18f, 0.24f, 0.44f, 0.90f },
    { { 1.000f, 2.000f, 4.002f,  6.008f}, { 0.72f, 0.56f, 0.48f, 0.30f }, { 0.86f, 0.72f, 0.58f, 0.42f }, 0.38f, 0.28f, 0.18f, 0.16f, 0.86f },
    { { 1.000f, 2.000f, 7.000f, 14.010f}, { 0.82f, 0.30f, 0.38f, 0.24f }, { 1.02f, 0.66f, 0.28f, 0.16f }, 0.16f, 0.20f, 0.28f, 0.56f, 0.88f },
#endif
};

typedef struct {
    float    re[FRODHES_MODES];
    float    im[FRODHES_MODES];
    float    cs[FRODHES_MODES];
    float    sn[FRODHES_MODES];
    float    rad[FRODHES_MODES];
    float    mgain[FRODHES_MODES];
    float    ham_pos;
    float    ham_step;
    float    ham_amp;
    float    ham_click;
    float    svf_s1, svf_s2;
    float    dc_x, dc_y;
    float    adaa_pk_x1, adaa_pk_F1;
    float    adaa_out_x1, adaa_out_F1;
    float    sum_prev;
#if !defined(__PI32V2__)
    dsp_hiir_2x_t hiir;
    fm_adaa2_t adaa2_pk;
    fm_adaa2_t adaa2_out;
#endif
    uint32_t cached_inc;
    float    cached_hard, cached_bell, cached_dec;
    float    vel01;
    float    ham_click_lp;
#if !defined(__PI32V2__)
    dsp_hiir_2x_t hiir_up;
#endif
    uint32_t rng;
    uint8_t  model;
    uint8_t  cached_model;
    uint8_t  inited;
    uint8_t  damper_fired;
} frodhes_vst_t;

typedef struct {
    frodhes_vst_t v[FRODHES_POLY];
    uint32_t trem_ph;
    float    trem_lfo_prev;
    float    trem_lfo_cur;
    float    mono_d_cur;    /* v5.41: smoothed mono AM tremolo depth (eliminates preset-switch click) */
    float    pan_d_cur;     /* v5.41: smoothed stereo autopan depth (eliminates frodhes_side step click) */
    uint8_t  last_preset;   /* v5.41: full voice-state flush on preset change even within same model */
    uint8_t  preset_valid;
    uint8_t  inited;
} frodhes_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("FRODHES", sizeof(frodhes_mem_t));
#else
_Static_assert(sizeof(frodhes_mem_t) <= 34816u, "FRODHES state over ENG_MEM_PART");
#endif

static int32_t frodhes_side[NPART][CTL];
static uint8_t frodhes_sd[NPART];

static inline float frodhes_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float frodhes_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline uint32_t frodhes_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x46524F44u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float frodhes_tanhf(float x)
{
    if (x >= 3.0f) return 1.0f;
    if (x <= -3.0f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

static void frodhes_setup_modes(frodhes_vst_t *vs, uint32_t model, float f0_hz, float hard01, float bell01, float dec01)
{
    const frodhes_spec_t *sp = &FRODHES_SPEC[model % FRD_MDL_N];
    /* Register-scaled harmonic decay: bass notes sustain warm bell overtones; treble notes ping & decay naturally */
    float f_clamped = (f0_hz > 25.0f ? f0_hz : 25.0f);
    float key_ratio = frodhes_clampf(261.63f / f_clamped, 0.16f, 3.6f);
    float base_tau  = (0.34f + 4.80f * dec01 * dec01) * fm_powf(key_ratio, 0.68f);
    float hi_reg_atten = frodhes_clampf(fm_powf(key_ratio, 0.42f), 0.38f, 1.85f);
    float inv_fs    = 1.0f / (float)FS;
    uint32_t k;

    for (k = 0; k < FRODHES_MODES; k++) {
        float fk = f0_hz * sp->ratio[k];
        float nyq = (float)FS * 0.44f;
        float nyq_atten = 1.0f;
        if (fk > (float)FS * 0.36f)
            nyq_atten = frodhes_clampf((nyq - fk) / ((float)FS * 0.08f), 0.0f, 1.0f);
        if (fk > nyq)
            fk = nyq;
        float w = FM_TWO_PI * fk * inv_fs;
        vs->cs[k] = fm_cosf(w);
        vs->sn[k] = fm_sinf(w);

        float tau = base_tau * sp->decay[k];
        if (k >= 2u)
            tau *= (0.85f + 0.65f * bell01) * hi_reg_atten;
        if (tau < 0.014f) tau = 0.014f;
        vs->rad[k] = fm_expf(-inv_fs / tau);

        float g = sp->amp[k];
        if (k == 1u)
            g *= (0.72f + 0.65f * bell01);
        else if (k >= 2u)
            g *= (0.25f + 1.50f * bell01) * (0.58f + 0.85f * hard01);
        vs->mgain[k] = g * nyq_atten;
    }
}

static void frodhes_note_on(track_t *t, voice_t *v)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    frodhes_mem_t *fm = (frodhes_mem_t *)ENG_MEM(p_idx);
    frodhes_vst_t *vs;
    uint32_t model = (uint32_t)clamp(t->p[P_E0], 0, FRD_MDL_N - 1);
    float hard01   = (float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f);
    float bell01   = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
    float dec01    = (float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f);
    float vel01    = frodhes_clampf((float)v->vel * (1.0f / 127.0f), 0.08f, 1.0f);
    float f0_hz;
    uint32_t k;

    if (vi >= FRODHES_POLY)
        return;
    /* v5.41: Clear stale modal/filter/ADAA state across ALL voices on preset change (even same model) */
    if (!fm->preset_valid || fm->last_preset != t->preset) {
        uint32_t j;
        for (j = 0u; j < FRODHES_POLY; j++) {
            memset(&fm->v[j], 0, sizeof fm->v[j]);
#if !defined(__PI32V2__)
            dsp_hiir_2x_init(&fm->v[j].hiir);
            dsp_hiir_2x_init(&fm->v[j].hiir_up);
            fm_adaa2_init(&fm->v[j].adaa2_pk);
            fm_adaa2_init(&fm->v[j].adaa2_out);
#endif
        }
        fm->last_preset = t->preset;
        fm->preset_valid = 1u;
    }
    vs = &fm->v[vi];

    /* Preserve residual modal ring on retrigger for natural piano repeat, clear filter/hammer */
    if (!vs->inited || vs->model != (uint8_t)model) {
        memset(vs, 0, sizeof *vs);
        vs->inited = 1u;
#if !defined(__PI32V2__)
        dsp_hiir_2x_init(&vs->hiir);
        dsp_hiir_2x_init(&vs->hiir_up);
        fm_adaa2_init(&vs->adaa2_pk);
        fm_adaa2_init(&vs->adaa2_out);
#endif
    } else {
        for (k = 0; k < FRODHES_MODES; k++) {
            vs->re[k] *= 0.35f;
            vs->im[k] *= 0.35f;
        }
        vs->svf_s1 = 0.0f;
        vs->svf_s2 = 0.0f;
        vs->dc_x = 0.0f;
        vs->dc_y = 0.0f;
#if !defined(__PI32V2__)
        dsp_hiir_2x_init(&vs->hiir);
        dsp_hiir_2x_init(&vs->hiir_up);
        fm_adaa2_init(&vs->adaa2_pk);
        fm_adaa2_init(&vs->adaa2_out);
#endif
    }
    vs->model = (uint8_t)model;
    /* v5.28: FULL/LIGHT velocity dynamics (P_E1 < 24 uses gentle light keyboard action) */
    vel01 = (t->p[P_E1] < 24) ? (0.65f + 0.35f * vel01) : vel01;
    vs->vel01 = vel01;
    vs->rng = (v->age * 2654435761u) ^ ((p_idx + 1u) * 0x9E3779B9u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x46524401u;
    if (!vs->rng) vs->rng = 0x46524401u;

    /* Precompute the 10 trig/exp mode rotation values on note-on (only recomputed if params/pitch change) */
    f0_hz = 440.0f * fm_exp2f(((float)v->pitch16 * (1.0f / 16.0f) - 69.0f) * (1.0f / 12.0f));
    frodhes_setup_modes(vs, model, f0_hz, hard01, bell01, dec01);
    vs->cached_model = (uint8_t)model;
    vs->cached_inc   = pitch_inc((uint32_t)v->pitch16);
    vs->cached_hard  = hard01;
    vs->cached_bell  = bell01;
    vs->cached_dec   = dec01;

    /* Nonlinear Hertzian hammer contact duration: harder/louder strike = shorter, brighter pulse */
    {
        float contact_ms = (3.8f - 2.4f * hard01) * (1.0f - 0.35f * vel01);
        if (model == FRD_MDL_MARIMBA || model == FRD_MDL_CLAV)
            contact_ms *= 0.70f;
        else if (model == FRD_MDL_CELESTA)
            contact_ms *= 0.62f;
        else if (model == FRD_MDL_DYNO)
            contact_ms *= 0.82f;
        if (contact_ms < 0.45f) contact_ms = 0.45f;
        float contact_smp = contact_ms * 0.001f * (float)FS;
        vs->ham_pos   = 0.0f;
        vs->ham_step  = 1.0f / contact_smp;
        /* Normalize hammer impulse energy by 1/contact_smp so bass strikes don't slam pickup ADAA2 */
        float norm_c = 18.0f / (contact_smp > 18.0f ? contact_smp : 18.0f);
        vs->ham_amp   = fm_powf(vel01, 1.15f) * (0.72f + 0.42f * hard01) * norm_c;
        vs->ham_click = FRODHES_SPEC[model].click_lvl * (0.35f + 0.85f * hard01) * vel01;
    }
}

static void frodhes_block(track_t *t)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    frodhes_mem_t *fm = (frodhes_mem_t *)ENG_MEM(p_idx);
    float rate01 = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
    float hz = 0.40f + 11.10f * rate01 * rate01;
    uint32_t inc = (uint32_t)(hz * ((float)CTL / (float)FS) * 4294967296.0f);

    if (!fm->inited) {
        fm->trem_ph = 0u;
        fm->trem_lfo_prev = 0.0f;
        fm->trem_lfo_cur = 0.0f;
        fm->inited = 1u;
    }
    fm->trem_lfo_prev = fm->trem_lfo_cur;
    fm->trem_ph += inc;
    fm->trem_lfo_cur = fm_sin_turns((float)fm->trem_ph * (1.0f / 4294967296.0f));
}

static void frodhes_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    frodhes_mem_t *fm = (frodhes_mem_t *)ENG_MEM(p_idx);
    frodhes_vst_t *vs;
    const int16_t *p = t->p;

    if (vi >= FRODHES_POLY || n == 0u || n > CTL)
        return;
    vs = &fm->v[vi];

    uint32_t model = (uint32_t)clamp(p[P_E0], 0, FRD_MDL_N - 1);
    const frodhes_spec_t *sp = &FRODHES_SPEC[model];
    float hard01 = (float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f);
    float bell01 = (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f);
    float dec01  = (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f);
    float tone_p = frodhes_clampf((float)p[P_E6] + (float)m->cutoff * (1.0f / 256.0f), 0.0f, 127.0f);
    float drv01  = frodhes_clampf(((float)p[P_E7] + (float)(m->shape - (64 << 8)) * (1.0f / 256.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);

    /* Recompute 10 trig/exp modes ONLY if model, pitch (bend/LFO), or tone/decay params actually changed */
    {
        uint32_t base_inc = m->inc ? m->inc : 1u;
        if (vs->cached_model != (uint8_t)model || vs->cached_inc != base_inc ||
            fm_fabsf(vs->cached_hard - hard01) > 1e-4f ||
            fm_fabsf(vs->cached_bell - bell01) > 1e-4f ||
            fm_fabsf(vs->cached_dec  - dec01)  > 1e-4f) {
            float f0_hz = ((float)base_inc * (1.0f / 4294967296.0f)) * (float)FS;
            frodhes_setup_modes(vs, model, f0_hz, hard01, bell01, dec01);
            vs->cached_model = (uint8_t)model;
            vs->cached_inc   = base_inc;
            vs->cached_hard  = hard01;
            vs->cached_bell  = bell01;
            vs->cached_dec   = dec01;
        }
    }

    /* Model-specific ZDF 2-pole tone filter voicings */
    float tone01 = tone_p * (1.0f / 127.0f);
    float mdl_fc_mul = (model == FRD_MDL_DYNO)    ? 1.45f
                     : (model == FRD_MDL_CELESTA) ? 1.60f
                     : (model == FRD_MDL_CLAV)    ? 1.35f
                     : (model == FRD_MDL_VIBES)   ? 1.10f
                     : (model == FRD_MDL_WURLI)   ? 0.92f
                     : (model == FRD_MDL_MARIMBA) ? 0.62f
                     : 1.00f;
    float fc_hz = 190.0f * mdl_fc_mul * fm_exp2f(tone01 * 6.4f);
    if (fc_hz > (float)FS * 0.42f) fc_hz = (float)FS * 0.42f;
    float g_svf = fm_tanf(FM_PI * fc_hz / (float)FS);
    float k_svf = (model == FRD_MDL_CLAV)    ? 0.95f
                : (model == FRD_MDL_DYNO)    ? 1.05f
                : (model == FRD_MDL_WURLI)   ? 1.18f
                : (model == FRD_MDL_CELESTA) ? 1.20f
                : (model == FRD_MDL_MARIMBA) ? 1.45f
                : (model == FRD_MDL_VIBES)   ? 1.50f
                : 1.38f;
    float a1_svf = 1.0f / (1.0f + g_svf * (g_svf + k_svf));
    float a2_svf = g_svf * a1_svf;
    float a3_svf = g_svf * a2_svf;

    /* v5.41: Physics-aligned linear-to-bark magnetic pickup curve (Faraday V = -dPsi_B/dt):
     * clean crystalline bell at low/medium DRIVE & soft touch; progressive asymmetric bark only
     * at higher velocity & DRIVE, removing stacked constant saturation. */
    float vel_bark   = 0.55f + 0.55f * vs->vel01;
    float pickup_drv = (0.48f + 1.85f * drv01 * drv01) * vel_bark;
    float asym_bias  = sp->asym * (drv01 * (0.15f + 0.85f * drv01)) * (vs->vel01 * vs->vel01);
    float drv_comp   = 1.0f / (1.0f + 0.35f * drv01);

    float svf_s1 = vs->svf_s1, svf_s2 = vs->svf_s2;
    float dc_x = vs->dc_x, dc_y = vs->dc_y;
    uint32_t i, k;

    for (i = 0; i < n; i++) {
        /* 1. Hybrid felt/brass hammer exciter: smooth main pulse + crisp upper-mode transient */
        float ex = 0.0f;
        float ex_hi = 0.0f;
        if (vs->ham_pos < 1.0f) {
            float u = vs->ham_pos;
            float s = fm_sin_pi(u * FM_PI);
            float pulse = s * s;
            float wn = ((int32_t)(frodhes_rng(&vs->rng) >> 16) - 32768) * (1.0f / 32768.0f);
            /* v5.25: LP-filter white-noise hammer click to eliminate harsh 10-20 kHz excitation fizz */
            vs->ham_click_lp += (0.20f + 0.36f * hard01) * (wn - vs->ham_click_lp);
            float mallet = vs->ham_click_lp * vs->ham_click * (1.0f - u);
            ex = pulse * vs->ham_amp * 0.28f + mallet * 0.055f;
            /* v5.26: Short crisp attack impulse feeds modes k>=3 directly so sin^2 null doesn't starve them */
            if (u < 0.35f) {
                float u3 = u * (1.0f / 0.35f);
                float sh = fm_sin_pi(u3 * FM_PI);
                ex_hi = (sh * sh * vs->ham_amp * 0.24f + mallet * 0.08f) * (0.45f + 0.90f * hard01);
            }
            vs->ham_pos += vs->ham_step;
        }

        /* 2. v5.28 4-lane SIMD Asymmetric struck tine/beam damped complex-phasor resonator */
        float sum = 0.0f;
        float ex_lo = ex, ex_md = ex * (0.65f + 0.75f * hard01);
        float ex_hi_m = ex * (0.65f + 0.85f * hard01) + ex_hi * (0.55f + 0.95f * bell01);
        FL_ALIGN16 float ex_buf[4] = { ex_lo, ex_lo, ex_md, ex_hi_m };
        fl_f32x4_t v_ex_hi = fl_vsplat4(ex_hi_m);
        fl_f32x4_t v_sum = fl_vsplat4(0.0f);
        for (k = 0u; k + 4u <= FRODHES_MODES; k += 4u) {
            fl_f32x4_t v_re  = fl_vloadu4(&vs->re[k]);
            fl_f32x4_t v_im  = fl_vloadu4(&vs->im[k]);
            fl_f32x4_t v_cs  = fl_vloadu4(&vs->cs[k]);
            fl_f32x4_t v_sn  = fl_vloadu4(&vs->sn[k]);
            fl_f32x4_t v_rad = fl_vloadu4(&vs->rad[k]);
            fl_f32x4_t v_mg  = fl_vloadu4(&vs->mgain[k]);
            fl_f32x4_t v_ek  = (k == 0u) ? fl_vload4(ex_buf) : v_ex_hi;
            fl_f32x4_t v_rn  = fl_vfma4(v_rad, fl_vsub4(fl_vmul4(v_cs, v_re), fl_vmul4(v_sn, v_im)), v_ek);
            fl_f32x4_t v_in  = fl_vmul4(v_rad, fl_vfma4(v_sn, v_re, fl_vmul4(v_cs, v_im)));
            fl_vstoreu4(&vs->re[k], v_rn);
            fl_vstoreu4(&vs->im[k], v_in);
            v_sum = fl_vfma4(v_rn, v_mg, v_sum);
        }
        sum = fl_vhsum4(v_sum);
        for (; k < FRODHES_MODES; k++) {
            float ex_k = ex_hi_m;
            float re_n = vs->rad[k] * (vs->cs[k] * vs->re[k] - vs->sn[k] * vs->im[k]) + ex_k;
            float im_n = vs->rad[k] * (vs->sn[k] * vs->re[k] + vs->cs[k] * vs->im[k]);
            vs->re[k] = re_n;
            vs->im[k] = im_n;
            sum += re_n * vs->mgain[k];
        }
        sum *= 0.62f;

        /* 3. Normalized velocity-sensitive asymmetric magnetic/electrostatic pickup nonlinearity */
#if !defined(__PI32V2__)
        /* v5.37: Track live pitch (incl. bend/glide) & hoist exp2f out of inner loop */
        float f0_hz_blk = (m && m->inc > 0u) ? ((float)m->inc * ((float)FS / 4294967296.0f)) : (440.0f * fm_exp2f(((float)v->note - 69.0f) * (1.0f / 12.0f)));
        float trb_taper = (f0_hz_blk > 523.0f) ? fm_clampf(1.0f - (f0_hz_blk - 523.0f) / 1500.0f, 0.15f, 1.0f) : 1.0f;
        float asym_eff = asym_bias * trb_taper;
        float sum_up[2];
        dsp_hiir_2x_up(&vs->hiir_up, sum, &sum_up[0], &sum_up[1]);
        float s0 = sum_up[0] * pickup_drv;
        float s1 = sum_up[1] * pickup_drv;
        float a0 = asym_eff * (s0 * s0) / (1.0f + 0.65f * s0 * s0);
        float a1 = asym_eff * (s1 * s1) / (1.0f + 0.65f * s1 * s1);
        float p0 = fm_tanh_adaa2(s0 + a0, &vs->adaa2_pk) * drv_comp;
        float p1 = fm_tanh_adaa2(s1 + a1, &vs->adaa2_pk) * drv_comp;
        float picked = dsp_hiir_2x_down(&vs->hiir, p0, p1);
#else
        float sd = sum * pickup_drv;
        float asym_sig = sd + asym_bias * (sd * sd) / (1.0f + 0.65f * sd * sd);
        float picked = fm_tanh_adaa1(asym_sig, &vs->adaa_pk_x1, &vs->adaa_pk_F1) * drv_comp;
#endif

        /* 4. Tone SVF (lowpass + model-specific midrange presence / sparkle) */
        float v3 = picked - svf_s2;
        float v1 = a1_svf * svf_s1 + a2_svf * v3;
        float v2 = svf_s2 + a2_svf * svf_s1 + a3_svf * v3;
        svf_s1 = 2.0f * v1 - svf_s1;
        svf_s2 = 2.0f * v2 - svf_s2;
        float pres_g = (model == FRD_MDL_WURLI)   ? 0.28f
                     : (model == FRD_MDL_CLAV)    ? 0.26f
                     : (model == FRD_MDL_DYNO)    ? 0.22f
                     : (model == FRD_MDL_CELESTA) ? 0.18f
                     : (model == FRD_MDL_MK1 || model == FRD_MDL_PIANET) ? 0.12f
                     : 0.0f;
        float filtered = v2 + pres_g * v1;
        if (model == FRD_MDL_CLAV) {
            /* Clavinet D6 4-way pickup comb selector (A/B/C/D driven by HARD/P_E1 quartiles) */
            uint32_t pk_sel = (uint32_t)(clamp(t->p[P_E1], 0, 127) >> 5) & 3u;
            float comb_w = (pk_sel == 0u) ? 0.16f : (pk_sel == 1u ? 0.28f : (pk_sel == 2u ? -0.22f : 0.36f));
            filtered += 0.22f * (picked - v2) + comb_w * (v1 - v2);
        }
        /* One-shot key-off felt damper thump (v5.37: fixed continuous FS/32 release buzz!) */
        if (v->gate) {
            vs->damper_fired = 0u;
        } else if (!vs->damper_fired && v->stage == 4u && model <= FRD_MDL_CLAV) {
            float dm = 0.015f * (float)(16u - (i & 15u)) * (1.0f / 16.0f);
            filtered += dm * fm_sin_turns((float)i * 0.08f);
            if (i >= 15u || i + 1u >= n) vs->damper_fired = 1u;
        }

        /* 5. Clean DC blocker + linear-headroom soft limiter (avoids double tanh crunch) */
        float dc = filtered - dc_x + 0.9965f * dc_y;
        dc_x = filtered;
        dc_y = dc;
#if !defined(__PI32V2__)
        float y = fm_tanh_adaa2(dc * sp->out_gain * 0.72f, &vs->adaa2_out);
#else
        float y = fm_tanh_adaa1(dc * sp->out_gain * 0.72f, &vs->adaa_out_x1, &vs->adaa_out_F1);
#endif
        int32_t samp = (int32_t)(fm_clampf(y, -1.0f, 1.0f) * 34000.0f);
        out[i] += voice_amp(samp, m, i);
    }

    for (k = 0; k < FRODHES_MODES; k++) {
        vs->re[k] = frodhes_flushf(vs->re[k]);
        vs->im[k] = frodhes_flushf(vs->im[k]);
    }
    vs->svf_s1 = frodhes_flushf(svf_s1);
    vs->svf_s2 = frodhes_flushf(svf_s2);
    vs->dc_x   = frodhes_flushf(dc_x);
    vs->dc_y   = frodhes_flushf(dc_y);
}

static uint32_t frodhes_post(track_t *t, int32_t *out, uint32_t n)
{
    uint32_t p_idx = (uint32_t)(t - trk) % NPART;
    frodhes_mem_t *fm = (frodhes_mem_t *)ENG_MEM(p_idx);
    uint32_t model = (uint32_t)clamp(t->p[P_E0], 0, FRD_MDL_N - 1);
    const frodhes_spec_t *sp = &FRODHES_SPEC[model];
    float dep01 = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    float mono_d_tgt = (dep01 > 0.004f) ? (dep01 * sp->mono_trem * 0.55f) : 0.0f;
    float pan_d_tgt  = (dep01 > 0.004f) ? (dep01 * sp->pan_trem  * 0.85f) : 0.0f;
    uint32_t i;
    int any = 0;

    frodhes_sd[p_idx] = 0u;
    if (n == 0u || n > CTL)
        return 0u;
    if (dep01 <= 0.004f && fm->mono_d_cur <= 1e-4f && fm->pan_d_cur <= 1e-4f) {
        fm->mono_d_cur = 0.0f;
        fm->pan_d_cur = 0.0f;
        return 0u;
    }

    for (i = 0; i < n; i++) {
        if (out[i] != 0) {
            any = 1;
            break;
        }
    }
    if (!any) {
        fm->mono_d_cur += (mono_d_tgt - fm->mono_d_cur) * 0.5f;
        fm->pan_d_cur  += (pan_d_tgt  - fm->pan_d_cur)  * 0.5f;
        if (fm->mono_d_cur <= 1e-4f) fm->mono_d_cur = 0.0f;
        if (fm->pan_d_cur  <= 1e-4f) fm->pan_d_cur  = 0.0f;
        return 0u;
    }

    float lfo0 = fm->trem_lfo_prev;
    float d_lfo = (fm->trem_lfo_cur - lfo0) / (float)n;
    float mono_d = fm->mono_d_cur;
    float pan_d  = fm->pan_d_cur;

    for (i = 0; i < n; i++) {
        float lfo = lfo0 + d_lfo * (float)i;
        float x = (float)out[i];
        /* v5.41: Per-sample depth smoothing prevents L/R step clicks on preset switches */
        mono_d += 0.04f * (mono_d_tgt - mono_d);
        pan_d  += 0.04f * (pan_d_tgt  - pan_d);
        float am = 1.0f - mono_d * (0.5f * (1.0f - lfo));
        float mid = x * am;
        float side = x * (pan_d * lfo * 0.65f);
        out[i] = (int32_t)mid;
        frodhes_side[p_idx][i] = (int32_t)side;
    }
    if (mono_d <= 1e-4f) mono_d = 0.0f;
    if (pan_d  <= 1e-4f) pan_d  = 0.0f;
    fm->mono_d_cur = mono_d;
    fm->pan_d_cur  = pan_d;
    frodhes_sd[p_idx] = (pan_d > 1e-4f || pan_d_tgt > 1e-4f) ? 1u : 0u;
    return 0u;
}

/* ---------------------------------------------------------------------------
 * 24 Contrasting Electro-Mechanical Presets (Mk I, Mk II, Suitcase 73, Dyno,
 * Wurlitzer 200A, Clavinet D6, Pianet N, Celesta, Toy Piano, Vibes, Marimba, Lo-Fi)
 * {MODEL, HARD, BELL, DECAY, TRM RT, TRM DP, TONE, DRIVE}, {A,D,S,R}, fenv, mono, FX, PAT
 * --------------------------------------------------------------------------- */
static const preset_t FRODHES_PRESETS[32] = {
    { "SUITCASE",        { FRD_MDL_MK1,     54,  52,  86, 44, 62,  76,  14 }, { 0,  94,  90, 52 }, 16, 0, FX(0, 22, 18, 38), PAT(6) },
    { "MARK I BARK",     { FRD_MDL_MK1,    104,  78,  72, 34, 18,  98,  88 }, { 0,  84,  76, 40 }, 22, 0, FX(4, 12, 14, 28), PAT(6) },
    { "MARK II BRIGHT",  { FRD_MDL_MK1,     96, 108,  76, 38, 30, 120,  18 }, { 0,  90,  82, 48 }, 18, 0, FX(0, 26, 20, 40), PAT(6) },
    { "LO-FI EP",        { FRD_MDL_MK1,     26,  22,  84, 26, 48,  42,  36 }, { 0,  96,  92, 58 }, 10, 0, FX(2, 30, 24, 48), PAT(5) },
    { "BELL TINE EP",    { FRD_MDL_MK1,     92, 118,  82, 52, 26, 116,   8 }, { 0,  90,  72, 50 }, 18, 0, FX(0, 24, 28, 44), PAT(7) },

    { "DYNO 80S",        { FRD_MDL_DYNO,    94, 106,  80, 48, 46, 122,  14 }, { 0,  92,  86, 52 }, 18, 0, FX(0, 44, 24, 48), PAT(6) },
    { "CHORUS E-PIANO",  { FRD_MDL_DYNO,    62,  76,  88, 36, 62,  94,  10 }, { 0,  96,  94, 58 }, 14, 0, FX(0, 52, 26, 52), PAT(5) },
    { "GLASS DYNO EP",   { FRD_MDL_DYNO,   114, 124,  74, 60, 32, 126,  16 }, { 0,  86,  64, 46 }, 20, 0, FX(0, 36, 32, 50), PAT(7) },
    { "NEOSOUL",         { FRD_MDL_DYNO,    44,  58,  90, 42, 68,  66,  18 }, { 0,  94,  92, 56 }, 14, 0, FX(0, 34, 24, 46), PAT(6) },

    { "WURLITZER 200A",  { FRD_MDL_WURLI,   78,  64,  66, 60, 58,  88,  38 }, { 0,  80,  76, 38 }, 20, 0, FX(0, 16, 14, 30), PAT(6) },
    { "SUPERTRAMP REED", { FRD_MDL_WURLI,  106,  86,  64, 68, 66, 108,  82 }, { 0,  78,  72, 34 }, 24, 0, FX(4,  8, 12, 24), PAT(6) },
    { "REED GRIT EP",    { FRD_MDL_WURLI,   96,  72,  58, 52, 36,  84,  96 }, { 0,  74,  68, 32 }, 26, 0, FX(6,  0, 10, 22), PAT(4) },
    { "SOUL RED",        { FRD_MDL_WURLI,   64,  48,  70, 74, 76,  78,  44 }, { 0,  82,  80, 40 }, 20, 0, FX(0, 18, 16, 32), PAT(6) },

    { "CLAV D6",         { FRD_MDL_CLAV,   108,  98,  46,  0,  0, 120,  42 }, { 0,  58,  28, 20 }, 24, 0, FX(0,  6, 12, 20), PAT(4) },
    { "FUNKY CLAVINET",  { FRD_MDL_CLAV,   122, 114,  38, 36, 18, 126,  68 }, { 0,  50,  18, 16 }, 28, 0, FX(4,  0, 10, 18), PAT(2) },

    { "PIANET N",        { FRD_MDL_PIANET,  56,  44,  72, 30, 22,  80,  12 }, { 0,  84,  72, 42 }, 14, 0, FX(0, 18, 18, 34), PAT(6) },
    { "ZOMBIE PIANO",    { FRD_MDL_PIANET,  86,  70,  68, 46, 42,  98,  44 }, { 0,  80,  66, 38 }, 18, 0, FX(2, 14, 16, 30), PAT(6) },

    { "CELESTA",         { FRD_MDL_CELESTA, 82, 112,  84, 22, 16, 120,   4 }, { 0,  88,  48, 60 }, 10, 0, FX(0, 16, 30, 56), PAT(7) },
    { "TOY PIANO",       { FRD_MDL_CELESTA,122, 124,  52,  0,  0, 126,  18 }, { 0,  56,  14, 30 }, 16, 0, FX(0,  8, 24, 42), PAT(7) },

    { "JAZZ VIBES",      { FRD_MDL_VIBES,   52,  66,  96, 42, 72,  94,   4 }, { 0,  98,  80, 68 }, 10, 0, FX(0, 14, 24, 52), PAT(7) },
    { "SLOW VIBRAPHONE", { FRD_MDL_VIBES,   38,  48, 110, 22, 82,  76,   2 }, { 0, 108,  92, 78 },  8, 0, FX(0, 18, 30, 60), PAT(5) },

    { "ROSEWOOD MARIMBA",{ FRD_MDL_MARIMBA, 58,  42,  42,  0,  0,  64,   4 }, { 0,  52,  16, 26 }, 16, 0, FX(0,  8, 18, 36), PAT(3) },
    { "BALAFON",         { FRD_MDL_MARIMBA, 98,  96,  48, 34, 22, 108,  16 }, { 0,  56,  18, 28 }, 20, 0, FX(0, 12, 22, 38), PAT(3) },
    { "DREAM E-PIANO",   { FRD_MDL_MK1,     62,  92, 102, 32, 86,  86,  14 }, { 2, 102,  94, 74 }, 16, 0, FX(0, 46, 36, 62), PAT(5) },
    /* 24..29: v5.28 RMI 368X Electra-Piano & Tine-FM Hybrid Presets */
    { "RMI 368X PIANO",  { FRD_MDL_RMI368X, 88,  76,  78, 28, 18, 108,  18 }, { 0,  86,  68, 44 }, 16, 0, FX(0, 18, 16, 34), PAT(6) },
    { "RMI HARPSICHORD", { FRD_MDL_RMI368X,118, 104,  58,  0,  0, 124,  26 }, { 0,  68,  34, 28 }, 20, 0, FX(0, 12, 14, 26), PAT(6) },
    { "RMI PROG ORGAN",  { FRD_MDL_RMI368X, 74,  88,  98, 46, 48, 102,  42 }, { 0,  94,  92, 48 }, 14, 0, FX(4, 32, 20, 42), PAT(4) },
    { "TINE FM CRYSTAL", { FRD_MDL_TINEFM,  96, 118,  88, 38, 34, 122,  10 }, { 0,  92,  76, 56 }, 18, 0, FX(0, 38, 28, 54), PAT(7) },
    { "TINE FM BALLAD",  { FRD_MDL_TINEFM,  58,  84,  96, 32, 56,  92,   8 }, { 2,  98,  88, 62 }, 14, 0, FX(0, 44, 30, 58), PAT(5) },
    { "TINE FM GROOVE",  { FRD_MDL_TINEFM, 108,  96,  70, 52, 28, 114,  28 }, { 0,  80,  62, 36 }, 22, 0, FX(0, 20, 18, 32), PAT(6) },
    /* 30..31: v5.31 Rock Keys Pack (+2) */
    { "ROCK WURLI BARK", { FRD_MDL_WURLI,  112,  94,  68, 48, 32, 116,  72 }, { 0,  78,  60, 32 }, 24, 0, FX(4, 14, 16, 28), PAT(6) },
    { "PROG CLAV DRIVE", { FRD_MDL_CLAV,   118, 110,  44, 34, 16, 124,  78 }, { 0,  54,  24, 18 }, 28, 0, FX(4, 12, 14, 24), PAT(4) },
};

static const engine_t ENG_FRODHES = {
    .name       = "FRODHES",
    .page_title = { "TINE MDL", "PICKUP" },
    .edit = {
        { "MODEL",  F_ENUM,   0, FRD_MDL_N - 1,  0, N_FRODHES_MODEL, 0 },
        { "HARD",   F_PCT,    0, 127,           64, 0,               0 },
        { "BELL",   F_PCT,    0, 127,           56, 0,               0 },
        { "DECAY",  F_PCT,    0, 127,           74, 0,               0 },
        { "TRM RT", F_LFOHZ,  0, 127,           44, 0,               0 },
        { "TRM DP", F_PCT,    0, 127,           42, 0,               0 },
        { "TONE",   F_CUTOFF, 0, 127,           92, 0,               0 },
        { "DRIVE",  F_PCT,    0, 127,           26, 0,               0 },
    },
    .presets  = FRODHES_PRESETS,
    .npresets = NELEM(FRODHES_PRESETS),
    .knob     = { P_E0, P_E1, P_E5, P_E6 },
    .poly     = FRODHES_POLY,
    .mem      = (uint16_t)sizeof(frodhes_mem_t),
    .keep     = 0u,
    .note_on  = frodhes_note_on,
    .render   = frodhes_render,
    .block    = frodhes_block,
    .post     = frodhes_post,
};

#endif /* UNLEASHED_ENG_FRODHES_C */
