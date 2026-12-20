/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #88 MODULAR-X (ENG_MODULARX, ENGI_MODULARX = 88u) — v5.27 Polyphonic Semi-Modular Synth
 *   - 14 Modules: VCO1, VCO2, VCO3, NOISE, WAVEFOLD (ADAA1), RINGMOD, S&H,
 *     ZDF SVF, LPG (Buchla vactrol decay), ENV1, ENV2, LFO1, LFO2, VCA/OUT
 *   - 16 Arbitrary Patch Cords per track (topological signal flow + z^-1 cycle safety)
 *   - 100% Float32 native (ENG_RENDER_F32), zero heap, zero libm, ENG_MEM <= 34816 B
 *   - 24 ALL-CAPS English West-Coast / Buchla / Serge / Eurorack presets
 *   - Persisted via .f12 TLV chunk "MODX" (zero track_t / ul_ext layout change) */
#ifndef UNLEASHED_ENG_MODULAR_X_C
#define UNLEASHED_ENG_MODULAR_X_C

#include "dsp_float.h"
#include "ul_vapro_wdf.h"
#include "ul_modx_state.h"

#ifndef ENGI_MODULARX
#define ENGI_MODULARX 88u
#endif

#define MODX_POLY 16u

static const char *const N_MODX_WAVE[4] = { "SAW", "SQR", "TRI", "SIN" };
static const char *const N_MODX_SRC[MODX_SRC_N] = {
    "OFF", "VCO1", "VCO2", "VCO3", "NOIZ", "FOLD", "RING",
    "S&H", "SVF",  "LPG",  "ENV1", "ENV2", "LFO1", "LFO2"
};
static const char *const N_MODX_DST[MODX_DST_N] = {
    "OFF",   "V1FM",  "V2FM",  "V3FM",  "FDIN", "FDAM", "RNA",
    "RNB",   "SVIN",  "SVCT",  "LPIN",  "LPST", "VCIN", "VCCV"
};

typedef struct {
    float    vco1_ph, vco2_ph, vco3_ph;
    float    lfo1_ph, lfo2_ph;
    float    sh_ph, sh_val;
    float    env1, env2;
    float    svf_s1, svf_s2;
    float    lpg_env, lpg_lp;
    float    adaa_x1, adaa_F1;
    float    z1[MODX_SRC_N]; /* 1-sample z^-1 feedback history for cycle-safe patching */
    float    dc_x, dc_y;
    uint32_t rng;
    uint8_t  inited;
    uint8_t  rsv[3];
} modx_vst_t;

typedef struct {
    modx_vst_t v[MODX_POLY];
} modx_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("MODULAR-X", sizeof(modx_mem_t));
#else
_Static_assert(sizeof(modx_mem_t) <= 34816u, "MODULAR-X state over ENG_MEM_PART");
#endif

static inline float modx_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float modx_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) return 0.0f;
    return fm_flush(x);
}

static inline float modx_wrap01(float p)
{
    return p - fm_floorf(p);
}

static inline float modx_blep(float t, float dt)
{
    if (t < dt) {
        float x = t / dt;
        return x + x - x * x - 1.0f;
    }
    if (t > 1.0f - dt) {
        float x = (t - 1.0f) / dt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

static inline float modx_osc(uint32_t wave, float ph, float dt)
{
    switch (wave & 3u) {
    case 0u: return (2.0f * ph - 1.0f) - modx_blep(ph, dt);
    case 1u: return ((ph < 0.5f) ? 1.0f : -1.0f) + modx_blep(ph, dt) - modx_blep(modx_wrap01(ph + 0.5f), dt);
    case 2u: return (ph < 0.5f) ? (4.0f * ph - 1.0f) : (3.0f - 4.0f * ph);
    default: return fm_sin_turns(ph);
    }
}

static inline uint32_t modx_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x88F0D1A9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

typedef struct {
    uint8_t src, dst;
    int8_t  amt;
} modx_pc_t;

/* Default patch cords per preset (up to 6 iconic cords each, user can add up to 16) */
static const modx_pc_t MODX_PRESET_CORDS[MODX_N_PRESETS][6] = {
    /* 0: INIT PATCH */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 85}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 95}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 45}, {0,0,0}, {0,0,0}, {0,0,0}},
    /* 1: BUCHLA PLUCK */
    {{MODX_SRC_VCO1, MODX_DST_FOLD_IN, 85}, {MODX_SRC_VCO2, MODX_DST_VCO1_FM, 42}, {MODX_SRC_FOLD, MODX_DST_LPG_IN, 95}, {MODX_SRC_ENV1, MODX_DST_LPG_STRK, 90}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100}, {0,0,0}},
    /* 2: WEST COAST FOLD */
    {{MODX_SRC_VCO1, MODX_DST_FOLD_IN, 90}, {MODX_SRC_ENV2, MODX_DST_FOLD_AMT, 72}, {MODX_SRC_VCO2, MODX_DST_VCO1_FM, 28}, {MODX_SRC_FOLD, MODX_DST_LPG_IN, 85}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100}, {MODX_SRC_LFO1, MODX_DST_FOLD_AMT, 26}},
    /* 3: RING BELL */
    {{MODX_SRC_VCO1, MODX_DST_RING_A, 95}, {MODX_SRC_VCO2, MODX_DST_RING_B, 95}, {MODX_SRC_RING, MODX_DST_LPG_IN, 90}, {MODX_SRC_ENV1, MODX_DST_LPG_STRK, 95}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100}, {MODX_SRC_VCO3, MODX_DST_VCA_IN, 24}},
    /* 4: FM BRASS */
    {{MODX_SRC_VCO2, MODX_DST_VCO1_FM, 58}, {MODX_SRC_ENV2, MODX_DST_VCO1_FM, 35}, {MODX_SRC_VCO1, MODX_DST_SVF_IN, 90}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 68}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100}, {0,0,0}},
    /* 5: ACID MODULAR */
    {{MODX_SRC_VCO1, MODX_DST_FOLD_IN, 55}, {MODX_SRC_FOLD, MODX_DST_SVF_IN, 95}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 88}, {MODX_SRC_ENV2, MODX_DST_FOLD_AMT, 44}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100}, {0,0,0}},
    /* 6: DRONE MATRIX */
    {{MODX_SRC_VCO1, MODX_DST_FOLD_IN, 65}, {MODX_SRC_VCO2, MODX_DST_SVF_IN, 55}, {MODX_SRC_FOLD, MODX_DST_SVF_IN, 60}, {MODX_SRC_LFO1, MODX_DST_SVF_CUT, 52}, {MODX_SRC_LFO2, MODX_DST_FOLD_AMT, 60}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 95}},
    /* 7: SHARP SYNC LEAD */
    {{MODX_SRC_VCO1, MODX_DST_VCO2_FM, 68}, {MODX_SRC_VCO2, MODX_DST_FOLD_IN, 75}, {MODX_SRC_FOLD, MODX_DST_SVF_IN, 90}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100}, {MODX_SRC_LFO1, MODX_DST_VCO1_FM, 16}, {0,0,0}},
    /* 8: S&H RANDOM ARP */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 85}, {MODX_SRC_SH, MODX_DST_SVF_CUT, 76}, {MODX_SRC_SH, MODX_DST_VCO2_FM, 32}, {MODX_SRC_VCO2, MODX_DST_VCA_IN, 28}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 90}, {0,0,0}},
    /* 9: VACTROL MARIMBA */
    {{MODX_SRC_VCO1, MODX_DST_LPG_IN, 82}, {MODX_SRC_VCO2, MODX_DST_VCO1_FM, 34}, {MODX_SRC_ENV1, MODX_DST_LPG_STRK, 100}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100}, {MODX_SRC_NOISE, MODX_DST_LPG_IN, 18}, {0,0,0}},
    /* 10: SERGE WAVEFOLD */
    {{MODX_SRC_VCO1, MODX_DST_FOLD_IN, 100}, {MODX_SRC_VCO3, MODX_DST_FOLD_IN, 48}, {MODX_SRC_FOLD, MODX_DST_VCO1_FM, 22}, {MODX_SRC_FOLD, MODX_DST_SVF_IN, 82}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100}, {0,0,0}},
    /* 11: MODULAR SUB BASS */
    {{MODX_SRC_VCO3, MODX_DST_VCA_IN, 62}, {MODX_SRC_VCO1, MODX_DST_SVF_IN, 85}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 82}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 60}, {0,0,0}, {0,0,0}},
    /* 12: CYBER PERCUSSION */
    {{MODX_SRC_NOISE, MODX_DST_RING_A, 80}, {MODX_SRC_VCO2, MODX_DST_RING_B, 90}, {MODX_SRC_RING, MODX_DST_LPG_IN, 85}, {MODX_SRC_VCO1, MODX_DST_LPG_IN, 65}, {MODX_SRC_ENV1, MODX_DST_LPG_STRK, 100}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100}},
    /* 13: GLASS HARMONICS */
    {{MODX_SRC_VCO1, MODX_DST_RING_A, 78}, {MODX_SRC_VCO2, MODX_DST_RING_B, 82}, {MODX_SRC_RING, MODX_DST_SVF_IN, 75}, {MODX_SRC_VCO1, MODX_DST_SVF_IN, 45}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 95}, {MODX_SRC_LFO1, MODX_DST_VCO2_FM, 12}},
    /* 14: DUAL VCO PAD */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 68}, {MODX_SRC_VCO2, MODX_DST_SVF_IN, 68}, {MODX_SRC_VCO3, MODX_DST_SVF_IN, 42}, {MODX_SRC_LFO1, MODX_DST_SVF_CUT, 36}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 96}, {0,0,0}},
    /* 15: METAL CHIME */
    {{MODX_SRC_VCO2, MODX_DST_VCO1_FM, 72}, {MODX_SRC_VCO1, MODX_DST_RING_A, 88}, {MODX_SRC_VCO3, MODX_DST_RING_B, 68}, {MODX_SRC_RING, MODX_DST_LPG_IN, 92}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100}, {0,0,0}},
    /* 16: BIO PULSE */
    {{MODX_SRC_VCO1, MODX_DST_FOLD_IN, 72}, {MODX_SRC_LFO1, MODX_DST_VCO1_FM, 34}, {MODX_SRC_LFO2, MODX_DST_FOLD_AMT, 64}, {MODX_SRC_FOLD, MODX_DST_LPG_IN, 88}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100}, {0,0,0}},
    /* 17: LASER SWEEP */
    {{MODX_SRC_ENV2, MODX_DST_VCO1_FM, 88}, {MODX_SRC_VCO1, MODX_DST_FOLD_IN, 76}, {MODX_SRC_FOLD, MODX_DST_SVF_IN, 90}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 82}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100}, {0,0,0}},
    /* 18: SUBHARMONIC DRONE */
    {{MODX_SRC_VCO3, MODX_DST_VCO1_FM, 36}, {MODX_SRC_VCO1, MODX_DST_SVF_IN, 72}, {MODX_SRC_VCO3, MODX_DST_SVF_IN, 62}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 96}, {MODX_SRC_LFO1, MODX_DST_SVF_CUT, 42}, {0,0,0}},
    /* 19: FORMANT MOD */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 85}, {MODX_SRC_VCO2, MODX_DST_SVF_CUT, 32}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 54}, {MODX_SRC_SVF, MODX_DST_FOLD_IN, 56}, {MODX_SRC_FOLD, MODX_DST_VCA_IN, 95}, {0,0,0}},
    /* 20: PLUCK ECHO */
    {{MODX_SRC_VCO1, MODX_DST_FOLD_IN, 78}, {MODX_SRC_FOLD, MODX_DST_LPG_IN, 92}, {MODX_SRC_ENV1, MODX_DST_LPG_STRK, 92}, {MODX_SRC_LPG, MODX_DST_SVF_IN, 88}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100}, {0,0,0}},
    /* 21: TAPE WOBBLE LEAD */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 82}, {MODX_SRC_VCO2, MODX_DST_SVF_IN, 50}, {MODX_SRC_LFO1, MODX_DST_VCO1_FM, 14}, {MODX_SRC_LFO2, MODX_DST_VCO2_FM, 18}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 96}, {0,0,0}},
    /* 22: CHAOS FM */
    {{MODX_SRC_VCO1, MODX_DST_VCO2_FM, 64}, {MODX_SRC_VCO2, MODX_DST_VCO1_FM, 58}, {MODX_SRC_SH, MODX_DST_FOLD_AMT, 60}, {MODX_SRC_VCO1, MODX_DST_FOLD_IN, 80}, {MODX_SRC_FOLD, MODX_DST_SVF_IN, 84}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 96}},
    /* 23: COSMIC SWARM */
    {{MODX_SRC_VCO1, MODX_DST_RING_A, 74}, {MODX_SRC_VCO2, MODX_DST_RING_B, 72}, {MODX_SRC_VCO3, MODX_DST_FOLD_IN, 62}, {MODX_SRC_RING, MODX_DST_SVF_IN, 68}, {MODX_SRC_FOLD, MODX_DST_SVF_IN, 58}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 98}},
};

static void ul_modx_clear_cords(uint32_t ti)
{
    ul_modx_cfg_t *c = &ul_modx_cfg[ti % NTRK];
    memset(c->cords, 0, sizeof c->cords);
    c->n_cords = 0u;
    c->active = 1u;
}

static void ul_modx_set_cord(uint32_t ti, uint32_t slot, uint8_t src, uint8_t dst, int8_t amt)
{
    ul_modx_cfg_t *c = &ul_modx_cfg[ti % NTRK];
    if (slot >= MODX_MAX_CORDS) return;
    if (src >= MODX_SRC_N) src = MODX_SRC_OFF;
    if (dst >= MODX_DST_N) dst = MODX_DST_OFF;
    if (amt > 100) amt = 100;
    if (amt < -100) amt = -100;
    c->cords[slot].src = src;
    c->cords[slot].dst = dst;
    c->cords[slot].amt = amt;
    c->cords[slot].flags = (src && dst && amt) ? 1u : 0u;
    c->active = 1u;
    uint32_t k, cnt = 0u;
    for (k = 0u; k < MODX_MAX_CORDS; k++)
        if (c->cords[k].flags & 1u) cnt++;
    c->n_cords = (uint8_t)cnt;
}

static void ul_modx_apply_preset(uint32_t ti, uint32_t pi)
{
    uint32_t idx = ti % NTRK;
    uint32_t p_idx = pi % MODX_N_PRESETS;
    ul_modx_cfg_t *c = &ul_modx_cfg[idx];
    uint32_t k;
    memset(c, 0, sizeof(*c));
    c->active = 1u;
    c->last_preset = (uint8_t)p_idx;
    c->vco1_oct = 2u;
    c->vco2_oct = 2u;
    c->vco3_oct = 1u;
    c->svf_mode = 0u;
    c->sh_rate = 48u;
    c->lfo2_rate = 24u;
    c->env2_dec = 42u;
    for (k = 0u; k < 6u; k++) {
        const modx_pc_t *pc = &MODX_PRESET_CORDS[p_idx][k];
        if (pc->src && pc->dst)
            ul_modx_set_cord(idx, k, pc->src, pc->dst, pc->amt);
    }
}

static void modx_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= MODX_POLY) return;
    modx_mem_t *mm = (modx_mem_t *)ENG_MEM(ti);
    modx_vst_t *vs = &mm->v[vi];
    ul_modx_cfg_ensure_init(ti);

    if (!v->env && !v->env_out) {
        memset(vs, 0, sizeof(*vs));
    }
    vs->env1 = 1.0f;
    vs->env2 = 1.0f;
    vs->lpg_env = 0.25f + 0.75f * ((float)clamp((int32_t)v->vel, 1, 127) * (1.0f / 127.0f));
    vs->rng = (v->age * 2654435761u) ^ ((uint32_t)v->note * 40503u) ^ 0xA8801C3Du;
    vs->inited = 1u;
}

static void modularx_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    if (!t || !v || !out_l || !out_r || n == 0u || n > CTL) return;
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= MODX_POLY) return;
    modx_mem_t *mm = (modx_mem_t *)ENG_MEM(ti);
    modx_vst_t *vs = &mm->v[vi];
    if (!vs->inited) modx_note_on(t, v);
    ul_modx_cfg_ensure_init(ti);
    if (ul_modx_cfg[ti].last_preset != (t->preset % MODX_N_PRESETS) && !ul_modx_cfg[ti].active)
        ul_modx_apply_preset(ti, t->preset);

    const ul_modx_cfg_t *cfg = &ul_modx_cfg[ti];
    const int16_t *p = t->p;
    const float fs = (float)FS;
    const float inv_fs = 1.0f / fs;

    uint32_t wave1 = (uint32_t)clamp(p[P_E0], 0, 3);
    float v2_semi  = ((float)clamp(p[P_E1], 0, 127) - 64.0f) * 0.5f; /* -32..+31.5 semitones */
    float v2_ratio = fm_exp2f(v2_semi * (1.0f / 12.0f));
    float fold01   = modx_clampf((float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f) + (m ? ((float)(m->shape - (64 << 8)) * (1.0f / 32768.0f)) : 0.0f), 0.0f, 1.2f);
    float ring01   = (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f);
    float cut01    = modx_clampf((float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f) + (m ? ((float)(m->cutoff - (64 << 8)) * (1.0f / 24576.0f)) : 0.0f), 0.0f, 1.0f);
    float res01    = (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f);
    float lpg_dec  = (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f);
    float lfo1_hz  = 0.15f * fm_exp2f((float)clamp(p[P_E7], 0, 127) * (6.5f / 127.0f));
    float lfo2_hz  = 0.12f * fm_exp2f((float)cfg->lfo2_rate * (6.0f / 127.0f));
    float sh_hz    = 0.8f  * fm_exp2f((float)cfg->sh_rate * (5.5f / 127.0f));

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    float dt1 = modx_clampf((float)base_inc * (1.0f / 4294967296.0f), 1e-5f, 0.38f);
    float dt2 = modx_clampf(dt1 * v2_ratio, 1e-5f, 0.42f);
    float dt3 = modx_clampf(dt1 * 0.5f, 1e-5f, 0.30f);

    float e1_coef = fm_expf(-inv_fs / (0.04f + 1.40f * lpg_dec));
    float e2_coef = fm_expf(-inv_fs / (0.02f + 0.90f * ((float)cfg->env2_dec * (1.0f / 127.0f))));
    float lpg_coef = fm_expf(-inv_fs / (0.03f + 1.80f * lpg_dec * lpg_dec));
    float k_svf = 1.95f - 1.72f * res01;
    if (k_svf < 0.22f) k_svf = 0.22f;

    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float da = (a1 - a0) / (float)n;
    uint32_t act_v = 0u, i, c;
    for (i = 0u; i < MODX_POLY; i++) if (t->v[i].active) act_v++;
    if (act_v < 1u) act_v = 1u;
    float voice_sc = (float)VOICE_FS * (1.0f / 32768.0f) * 1.15f / fm_sqrtf(1.0f + 0.42f * (float)(act_v - 1u));
    float pan_s = (vi & 1u) ? 0.08f : -0.08f;

    /* Helper macro reading current node if already computed, else z^-1 feedback history */
    uint8_t n_c = 0u;
    ul_modx_cord_t active_cords[MODX_MAX_CORDS];
    for (c = 0u; c < MODX_MAX_CORDS; c++) {
        if ((cfg->cords[c].flags & 1u) && cfg->cords[c].src && cfg->cords[c].dst && cfg->cords[c].amt)
            active_cords[n_c++] = cfg->cords[c];
    }

    float a1_s = 0.0f, a2_s = 0.0f, a3_s = 0.0f;
    for (i = 0u; i < n; i++) {
        float cur[MODX_SRC_N];
        float dst_sum[MODX_DST_N];
        uint32_t k;
        for (k = 0u; k < MODX_SRC_N; k++) cur[k] = vs->z1[k];
        for (k = 0u; k < MODX_DST_N; k++) dst_sum[k] = 0.0f;

        /* 1. Control modules (LFO1/LFO2, ENV1/ENV2, S&H, NOISE) */
        vs->lfo1_ph = modx_wrap01(vs->lfo1_ph + lfo1_hz * inv_fs);
        vs->lfo2_ph = modx_wrap01(vs->lfo2_ph + lfo2_hz * inv_fs);
        cur[MODX_SRC_LFO1] = fm_sin_turns(vs->lfo1_ph);
        cur[MODX_SRC_LFO2] = (vs->lfo2_ph < 0.5f) ? (4.0f * vs->lfo2_ph - 1.0f) : (3.0f - 4.0f * vs->lfo2_ph);

        vs->env1 *= e1_coef;
        vs->env2 *= e2_coef;
        cur[MODX_SRC_ENV1] = vs->env1;
        cur[MODX_SRC_ENV2] = vs->env2;

        vs->sh_ph += sh_hz * inv_fs;
        if (vs->sh_ph >= 1.0f) {
            vs->sh_ph -= 1.0f;
            vs->sh_val = (float)((int32_t)(modx_rng(&vs->rng) & 0xFFFFu) - 32768) * (1.0f / 32768.0f);
        }
        cur[MODX_SRC_SH] = vs->sh_val;
        cur[MODX_SRC_NOISE] = (float)((int32_t)(modx_rng(&vs->rng) & 0xFFFFu) - 32768) * (1.0f / 32768.0f);

        /* Gather all cords once (feedback reads z1, forward reads cur as each stage commits) */
        for (k = 0u; k < n_c; k++) {
            const ul_modx_cord_t *pc = &active_cords[k];
            dst_sum[pc->dst] += cur[pc->src] * ((float)pc->amt * 0.01f);
        }

        /* 2. Audio Oscillators (VCO1, VCO2, VCO3) with thru-zero-safe FM */
        float fm1 = dst_sum[MODX_DST_VCO1_FM] * (0.20f + 1.80f * ring01);
        float fm2 = dst_sum[MODX_DST_VCO2_FM] * (0.20f + 1.80f * ring01);
        float fm3 = dst_sum[MODX_DST_VCO3_FM] * 0.80f;
        vs->vco1_ph = modx_wrap01(vs->vco1_ph + modx_clampf(dt1 * (1.0f + fm1), 1e-5f, 0.42f));
        vs->vco2_ph = modx_wrap01(vs->vco2_ph + modx_clampf(dt2 * (1.0f + fm2), 1e-5f, 0.42f));
        vs->vco3_ph = modx_wrap01(vs->vco3_ph + modx_clampf(dt3 * (1.0f + fm3), 1e-5f, 0.42f));
        cur[MODX_SRC_VCO1] = modx_osc(wave1, vs->vco1_ph, dt1);
        cur[MODX_SRC_VCO2] = modx_osc((wave1 + 1u) & 3u, vs->vco2_ph, dt2);
        cur[MODX_SRC_VCO3] = modx_osc(2u, vs->vco3_ph, dt3); /* warm triangle sub */

        /* Re-accumulate audio destinations using fresh VCO outputs */
        dst_sum[MODX_DST_FOLD_IN] = 0.0f;
        dst_sum[MODX_DST_RING_A]  = 0.0f;
        dst_sum[MODX_DST_RING_B]  = 0.0f;
        for (k = 0u; k < n_c; k++) {
            const ul_modx_cord_t *pc = &active_cords[k];
            if (pc->dst == MODX_DST_FOLD_IN || pc->dst == MODX_DST_RING_A || pc->dst == MODX_DST_RING_B)
                dst_sum[pc->dst] += cur[pc->src] * ((float)pc->amt * 0.01f);
        }

        /* 3. Ring Modulator + ADAA1 Wavefolder */
        float ra = dst_sum[MODX_DST_RING_A];
        float rb = dst_sum[MODX_DST_RING_B];
        cur[MODX_SRC_RING] = modx_clampf(ra * rb * (1.0f + 1.5f * ring01), -2.0f, 2.0f);

        float fd_amt = modx_clampf(1.0f + 3.2f * fold01 + 2.2f * dst_sum[MODX_DST_FOLD_AMT], 0.5f, 5.5f);
        float fd_in  = dst_sum[MODX_DST_FOLD_IN] * fd_amt;
        /* Smooth West-Coast sine wavefolder with ADAA1 ceiling */
        float folded = fm_sin_turns(fd_in * 0.25f) * 0.90f;
        cur[MODX_SRC_FOLD] = fm_tanh_adaa1(folded * 1.15f, &vs->adaa_x1, &vs->adaa_F1);

        /* Re-accumulate SVF/LPG inputs with fresh FOLD/RING */
        dst_sum[MODX_DST_SVF_IN] = 0.0f;
        dst_sum[MODX_DST_LPG_IN] = 0.0f;
        for (k = 0u; k < n_c; k++) {
            const ul_modx_cord_t *pc = &active_cords[k];
            if (pc->dst == MODX_DST_SVF_IN || pc->dst == MODX_DST_LPG_IN)
                dst_sum[pc->dst] += cur[pc->src] * ((float)pc->amt * 0.01f);
        }

        /* 4. ZDF State Variable Filter (v5.28: sub-block trig every 8 samples) */
        if ((i & 7u) == 0u) {
            float fc_norm = modx_clampf(cut01 + dst_sum[MODX_DST_SVF_CUT] * 0.55f, 0.04f, 0.96f);
            float fc_hz = 75.0f * fm_exp2f(fc_norm * 7.6f);
            if (fc_hz > fs * 0.42f) fc_hz = fs * 0.42f;
            float g = fm_tanf(FM_PI * fc_hz * inv_fs);
            a1_s = 1.0f / (1.0f + g * (g + k_svf));
            a2_s = g * a1_s;
            a3_s = g * a2_s;
        }
        float v3 = dst_sum[MODX_DST_SVF_IN] - vs->svf_s2;
        float v1 = a1_s * vs->svf_s1 + a2_s * v3;
        float v2 = vs->svf_s2 + a2_s * vs->svf_s1 + a3_s * v3;
        vs->svf_s1 = modx_clampf(2.0f * v1 - vs->svf_s1, -6.0f, 6.0f);
        vs->svf_s2 = modx_clampf(2.0f * v2 - vs->svf_s2, -6.0f, 6.0f);
        cur[MODX_SRC_SVF] = (cfg->svf_mode == 1u) ? (v1 * k_svf)
                          : (cfg->svf_mode == 2u) ? (dst_sum[MODX_DST_SVF_IN] - k_svf * v1 - v2)
                          : v2;

        /* 5. Buchla-style Vactrol Low-Pass Gate (LPG) */
        vs->lpg_env = vs->lpg_env * lpg_coef;
        float lpg_cv = modx_clampf(vs->lpg_env + dst_sum[MODX_DST_LPG_STRK] * 0.70f, 0.0f, 1.0f);
        float lpg_fc = 0.04f + 0.62f * lpg_cv * lpg_cv;
        vs->lpg_lp += lpg_fc * (dst_sum[MODX_DST_LPG_IN] - vs->lpg_lp);
        cur[MODX_SRC_LPG] = vs->lpg_lp * (0.15f + 0.85f * lpg_cv);

        /* 6. Final VCA / OUT bus */
        dst_sum[MODX_DST_VCA_IN] = 0.0f;
        for (k = 0u; k < n_c; k++) {
            const ul_modx_cord_t *pc = &active_cords[k];
            if (pc->dst == MODX_DST_VCA_IN)
                dst_sum[pc->dst] += cur[pc->src] * ((float)pc->amt * 0.01f);
        }
        float vca_cv = modx_clampf(1.0f + dst_sum[MODX_DST_VCA_CV] * 0.5f, 0.0f, 1.4f);
        float out_m = (n_c == 0u ? cur[MODX_SRC_VCO1] * 0.7f : dst_sum[MODX_DST_VCA_IN]) * vca_cv;

        /* DC blocker + gentle safety ceiling */
        float dc_y = out_m - vs->dc_x + 0.9965f * vs->dc_y;
        vs->dc_x = out_m; vs->dc_y = dc_y;
        float y = fm_tanhf(dc_y * 1.15f) * 0.78f;

        float amp = (a0 + da * (float)i) * voice_sc;
        out_l[i] += modx_clampf(y * (1.0f - pan_s) * amp, -0.92f, 0.92f);
        out_r[i] += modx_clampf(y * (1.0f + pan_s) * amp, -0.92f, 0.92f);

        /* Commit z^-1 feedback history for next sample */
        for (k = 0u; k < MODX_SRC_N; k++) vs->z1[k] = modx_flushf(cur[k]);
    }

    vs->svf_s1 = modx_flushf(vs->svf_s1);
    vs->svf_s2 = modx_flushf(vs->svf_s2);
    vs->lpg_lp = modx_flushf(vs->lpg_lp);
    vs->dc_x   = modx_flushf(vs->dc_x);
    vs->dc_y   = modx_flushf(vs->dc_y);
}

static void modx_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!out || n == 0u || n > CTL) return;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    modularx_render_f32(t, v, fl, fr, n, m);
    float a1_s = 0.0f, a2_s = 0.0f, a3_s = 0.0f;
    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]) * 32768.0f;
        out[i] += clamp((int32_t)mf, -32767, 32767);
    }
}

/* 24 ALL-CAPS English Factory Presets */
static const preset_t MODX_PRESETS[MODX_N_PRESETS] = {
    /* VCO1, VCO2, FOLD, RING, CUTOFF, RESO, LPG_DEC, LFO_RT | {A,D,S,R}, fenv, mono, FX, PAT */
    { "INIT PATCH",       { 0, 64, 16,  0,  92, 16, 48, 32 }, {  2, 82, 112, 42 }, 20, 0, FX(0,  0,  0,  0), PAT(3) },
    { "BUCHLA PLUCK",     { 3, 76, 68, 52,  96, 20, 38, 28 }, {  0, 74,  48, 34 }, 24, 0, FX(0, 18, 26, 48), PAT(3) },
    { "WEST COAST FOLD",  { 2, 71, 92, 44,  88, 28, 62, 38 }, {  4, 86,  96, 52 }, 22, 0, FX(2, 24, 30, 54), PAT(4) },
    { "RING BELL",        { 3, 83, 24, 86, 108, 12, 72, 20 }, {  0, 90,  28, 72 }, 18, 0, FX(0, 26, 36, 74), PAT(7) },
    { "FM BRASS",         { 0, 64, 32, 62,  76, 30, 64, 24 }, { 14, 88, 114, 48 }, 28, 0, FX(2, 22, 20, 48), PAT(6) },
    { "ACID MODULAR",     { 0, 64, 58, 28,  52, 88, 32, 44 }, {  0, 72,  82, 22 }, 38, 1, FX(8, 10, 18, 26), PAT(1) },
    { "DRONE MATRIX",     { 2, 71, 74, 48,  68, 42, 98, 14 }, { 36, 98, 122, 84 }, 14, 0, FX(0, 36, 40, 86), PAT(5) },
    { "SHARP SYNC LEAD",  { 1, 78, 66, 74,  94, 46, 58, 40 }, {  0, 82, 112, 36 }, 26, 1, FX(6, 20, 28, 46), PAT(4) },
    { "S&H RANDOM ARP",   { 1, 76, 48, 36,  72, 62, 44, 68 }, {  0, 76,  92, 34 }, 30, 0, FX(0, 22, 34, 58), PAT(13) },
    { "VACTROL MARIMBA",  { 3, 79, 36, 44,  98, 18, 26, 22 }, {  0, 64,  18, 28 }, 20, 0, FX(0, 16, 24, 42), PAT(6) },
    { "SERGE WAVEFOLD",   { 2, 64,108, 32,  82, 38, 56, 36 }, {  2, 84, 104, 46 }, 24, 0, FX(4, 24, 30, 56), PAT(4) },
    { "MODULAR SUB BASS", { 0, 40, 28, 18,  48, 54, 42, 18 }, {  0, 78, 108, 24 }, 32, 1, FX(6,  8,  0, 18), PAT(2) },
    { "CYBER PERCUSSION", { 1, 88, 64, 92,  84, 66, 20, 52 }, {  0, 66,  12, 22 }, 32, 0, FX(8, 12, 26, 40), PAT(12) },
    { "GLASS HARMONICS",  { 3, 88, 20, 78, 112, 22, 76, 30 }, {  6, 92,  84, 70 }, 18, 0, FX(0, 32, 38, 76), PAT(7) },
    { "DUAL VCO PAD",     { 0, 65, 22, 14,  66, 32, 88, 22 }, { 32, 94, 118, 78 }, 16, 0, FX(0, 38, 34, 78), PAT(5) },
    { "METAL CHIME",      { 3, 81, 44, 96, 106, 24, 64, 24 }, {  0, 90,  22, 74 }, 20, 0, FX(0, 28, 38, 80), PAT(7) },
    { "BIO PULSE",        { 2, 74, 82, 48,  86, 44, 48, 62 }, {  0, 80,  96, 40 }, 24, 0, FX(2, 26, 32, 62), PAT(13) },
    { "LASER SWEEP",      { 0, 76, 72, 82,  92, 68, 34, 48 }, {  0, 76,  42, 32 }, 34, 1, FX(6, 18, 32, 52), PAT(13) },
    { "SUBHARMONIC DRONE",{ 2, 52, 42, 38,  58, 48, 96, 12 }, { 38, 96, 120, 82 }, 16, 0, FX(0, 34, 38, 84), PAT(5) },
    { "FORMANT MOD",      { 0, 71, 68, 30,  74, 82, 60, 34 }, {  4, 86, 108, 48 }, 24, 0, FX(2, 24, 30, 60), PAT(4) },
    { "PLUCK ECHO",       { 2, 76, 74, 28,  92, 28, 30, 32 }, {  0, 72,  24, 44 }, 26, 0, FX(0, 18, 44, 66), PAT(3) },
    { "TAPE WOBBLE LEAD", { 0, 64, 26, 22,  82, 34, 70, 26 }, {  6, 86, 114, 52 }, 22, 1, FX(2, 30, 34, 62), PAT(4) },
    { "CHAOS FM",         { 3, 73, 88, 94,  84, 56, 52, 72 }, {  2, 84,  98, 48 }, 28, 0, FX(6, 22, 34, 62), PAT(13) },
    { "COSMIC SWARM",     { 1, 79, 76, 80,  78, 46, 92, 28 }, { 28, 94, 118, 78 }, 18, 0, FX(0, 38, 42, 84), PAT(5) },
};

static const engine_t ENG_MODULARX = {
    .name       = "MODULAR-X",
    .page_title = { "MODULAR-X", "PATCHBAY" },
    .edit = {
        { "VCO1",    F_ENUM,   0,   3,  0, N_MODX_WAVE, 0 },
        { "VCO2",    F_PCT,    0, 127, 64, 0,           0 },
        { "FOLD",    F_PCT,    0, 127, 16, 0,           0 },
        { "RING",    F_PCT,    0, 127,  0, 0,           0 },
        { "CUTOFF",  F_CUTOFF, 0, 127, 92, 0,           0 },
        { "RESO",    F_PCT,    0, 127, 16, 0,           0 },
        { "LPG DEC", F_TIME,   0, 127, 48, 0,           0 },
        { "LFO RT",  F_PCT,    0, 127, 32, 0,           0 },
    },
    .presets  = MODX_PRESETS,
    .npresets = NELEM(MODX_PRESETS),
    .knob     = { P_E2, P_E4, P_E5, P_E6 },
    .poly     = MODX_POLY,
    .mem      = (uint16_t)sizeof(modx_mem_t),
    .keep     = 0u,
    .note_on  = modx_note_on,
    .render   = modx_render,
};

#endif /* UNLEASHED_ENG_MODULAR_X_C */
