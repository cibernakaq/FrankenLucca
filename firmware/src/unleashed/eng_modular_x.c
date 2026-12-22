/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #88 MODULAR-X (ENG_MODULARX, ENGI_MODULARX = 88u) — v5.30 Definitive Edition
 * Hybrid 1968 Moog 900 -> 2026 Frontier Eurorack Polyphonic Semi-Modular Synth:
 *   - 16 Voices, 16 Arbitrary Patch Cords (AB / A / B Scene Morph via Mod Wheel, z^-1 cycle-safe)
 *   - 921A/B VCO Bank: VCO1, VCO2 (independent wave + PolyBLEP Hard Sync),
 *     VCO3 (Keytrack / 921B Free-Audio / 921B Sub-LFO / Subharmonic Divider f/2..f/16)
 *   - True Thru-Zero Linear FM (TZFM)
 *   - Buchla/Fold6 Asymmetric ADAA1 Wavefolder
 *   - 5-Mode Analog Logic Block (RING, MIN, MAX, XOR/RECT, XFADE)
 *   - CP3 Discrete BJT Asymmetric Overdrive Mixer (pre-filter ADAA1 + DC-block)
 *   - Dual-School Filter + Ping + Stereo QPAS Skew:
 *     SVF LP/BP/HP (12dB), 904A NR2 Transistor Ladder (24dB), 904C BP & Notch
 *   - Buchla Vactrol LPG + Stereo Poly-Drift
 *   - Maths/DUSG SLOPE Generator (DEC / AR / CYCLE / SLEW)
 *   - Hordijk Rungler / Turing Machine 8-bit Shift Register CV
 *   - Moog 960 8-step CV Sequencer (SKIP mask, LEN 1..8, Keyboard Transpose, Clock Drift)
 *   - 8-Scale CV Quantizer (OFF/CHR/PENTA/MIN/MAJ/DOR/5TH/OCT)
 *   - 52 ALL-CAPS English Factory Presets (24 West Coast + 16 East Coast Moog + 12 Frontier 2026)
 *   - 100% Float32 native (ENG_RENDER_F32), zero heap, zero libm, sizeof(ul_modx_cfg_t) == 80 B */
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
    "S&H", "SVF",  "LPG",  "ENV1", "ENV2", "LFO1", "LFO2",
    "S960", "RUNG"
};
static const char *const N_MODX_DST[MODX_DST_N] = {
    "OFF",   "V1FM",  "V2FM",  "V3FM",  "FDIN", "FDAM", "RNA",
    "RNB",   "SVIN",  "SVCT",  "LPIN",  "LPST", "VCIN", "VCCV",
    "FBW",   "SLIN"
};

/* Moog 960 8-step built-in CV patterns (semitone offsets from root) */
static const int8_t MODX_S960_PAT[8][8] = {
    {  0,  7, 12,  7,  3, 10,  7,  5 }, /* 0: Berlin 8 */
    {  0,  4,  7, 12,  7,  4, 12, 16 }, /* 1: Carlos Arp */
    {  0,  0, 12,  0, 10,  0,  7,  5 }, /* 2: Emerson Bass */
    {  0,  5,  7, 12, 10,  0,  3,  7 }, /* 3: 5-Step Poly (use len=5) */
    {  0,  3,  7, 10, 12,  7,  5,  3 }, /* 4: 7-Step Hypno (use len=7) */
    {  0, 12,  0, 12,  7, 19,  7, 12 }, /* 5: Octave Bounce */
    {  0,  4,  7, 11, 14, 11,  7,  4 }, /* 6: Triad Drift */
    {  0,  7,  5, 10, 12,  3,  8,  0 }, /* 7: Custom/Berlin B */
};

/* 8-Scale CV Quantizer bitmasks (12 bits = C..B) */
static const uint16_t MODX_QUANT_MASK[8] = {
    0x000u, /* 0: OFF (continuous) */
    0xFFFu, /* 1: CHR */
    0x5A9u, /* 2: PENTA minor (C,Eb,F,G,Bb) */
    0x5ADu, /* 3: MIN (C,D,Eb,F,G,Ab,Bb) */
    0xAB5u, /* 4: MAJ (C,D,E,F,G,A,B) */
    0x6ADu, /* 5: DOR (C,D,Eb,F,G,A,Bb) */
    0x081u, /* 6: 5TH (C,G) */
    0x001u, /* 7: OCT (C) */
};

typedef struct {
    float    vco1_ph, vco2_ph, vco3_ph;
    float    lfo1_ph, lfo2_ph;
    float    sh_ph, sh_val;
    float    env1, env2;
    float    slope_v;
    float    svf_s1, svf_s2;
    float    svf_r_s1, svf_r_s2;
    float    lad_s1, lad_s2, lad_s3, lad_s4;
    float    hp_s1, hp_s2;
    float    lpg_env, lpg_lp;
    float    adaa_x1, adaa_F1;
    float    cp3_x1, cp3_F1;
    float    ping_imp;
    float    s960_ph, s960_val;
    float    rung_lp, rung_clk_prev;
    float    v_drift;
    float    z1[MODX_SRC_N]; /* 1-sample z^-1 feedback history for cycle-safe patching */
    float    dc_x, dc_y;
    uint32_t rng;
    uint8_t  s960_step;
    uint8_t  rung_sr;
    uint8_t  inited;
    uint8_t  slope_dir; /* 0=fall, 1=rise for CYCLE mode */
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
    float w = p - fm_floorf(p);
    return w < 0.0f ? (w + 1.0f) : w;
}

static inline float modx_blep(float t, float dt)
{
    float adt = dt < 0.0f ? -dt : dt;
    if (adt < 1e-6f) return 0.0f;
    if (t < adt) {
        float x = t / adt;
        return x + x - x * x - 1.0f;
    }
    if (t > 1.0f - adt) {
        float x = (t - 1.0f) / adt;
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

/* CP3 Discrete BJT Asymmetric Overdrive (+12V/-6V rail bias, ADAA1 + exact DC cancel) */
static inline float modx_cp3_sat(float x, float drv01, float *x1, float *F1)
{
    if (drv01 <= 0.01f) return x;
    float g = 1.0f + drv01 * 3.6f;
    float bias = 0.24f * drv01;
    float u = modx_clampf(x * g + bias, -6.0f, 6.0f);
    float y = fm_tanh_adaa1(u, x1, F1) - ul_vp_tanhf(bias);
    return y * (1.12f / (1.0f + 0.42f * drv01));
}

/* 8-Scale CV Quantizer on bipolar normalized value (-1..+1 -> +-24 st quantized) */
static inline float modx_quantize_semi(float semi, uint32_t qidx)
{
    if (qidx == 0u || qidx >= 8u) return semi;
    uint16_t mask = MODX_QUANT_MASK[qidx];
    if (qidx == 1u) return (float)((int32_t)(semi + (semi >= 0.0f ? 0.5f : -0.5f)));
    int32_t n = (int32_t)(semi + (semi >= 0.0f ? 0.5f : -0.5f));
    int32_t d;
    for (d = 0; d <= 6; d++) {
        int32_t up = ((n + d) % 12 + 12) % 12;
        if (mask & (1u << up)) return (float)(n + d);
        int32_t dn = ((n - d) % 12 + 12) % 12;
        if (mask & (1u << dn)) return (float)(n - d);
    }
    return (float)n;
}

static inline uint32_t modx_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x88F0D1A9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline uint8_t modx_s960_next_step(uint8_t cur, uint8_t len1_8, uint8_t skip_mask)
{
    uint32_t len = len1_8;
    uint32_t k, next;
    if (len < 1u) len = 1u;
    if (len > 8u) len = 8u;
    for (k = 1u; k <= len; k++) {
        next = ((uint32_t)cur + k) % len;
        if (!(skip_mask & (uint8_t)(1u << next)))
            return (uint8_t)next;
    }
    return 0u; /* safeguard if all bits skipped */
}

typedef struct {
    uint8_t src, dst;
    int8_t  amt;
    uint8_t scene; /* 0=AB, 1=A, 2=B */
} modx_pc_t;

/* Default patch cords per preset (up to 6 iconic cords each, user can add up to 16) */
static const modx_pc_t MODX_PRESET_CORDS[MODX_N_PRESETS][6] = {
    /* 0: INIT PATCH */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 85, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 95, 0}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 45, 0}, {0,0,0,0}, {0,0,0,0}, {0,0,0,0}},
    /* 1: BUCHLA PLUCK */
    {{MODX_SRC_VCO1, MODX_DST_FOLD_IN, 85, 0}, {MODX_SRC_VCO2, MODX_DST_VCO1_FM, 42, 0}, {MODX_SRC_FOLD, MODX_DST_LPG_IN, 95, 0}, {MODX_SRC_ENV1, MODX_DST_LPG_STRK, 90, 0}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}},
    /* 2: WEST COAST FOLD */
    {{MODX_SRC_VCO1, MODX_DST_FOLD_IN, 90, 0}, {MODX_SRC_ENV2, MODX_DST_FOLD_AMT, 72, 0}, {MODX_SRC_VCO2, MODX_DST_VCO1_FM, 28, 0}, {MODX_SRC_FOLD, MODX_DST_LPG_IN, 85, 0}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100, 0}, {MODX_SRC_LFO1, MODX_DST_FOLD_AMT, 26, 0}},
    /* 3: RING BELL */
    {{MODX_SRC_VCO1, MODX_DST_RING_A, 95, 0}, {MODX_SRC_VCO2, MODX_DST_RING_B, 95, 0}, {MODX_SRC_RING, MODX_DST_LPG_IN, 90, 0}, {MODX_SRC_ENV1, MODX_DST_LPG_STRK, 95, 0}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100, 0}, {MODX_SRC_VCO3, MODX_DST_VCA_IN, 24, 0}},
    /* 4: FM BRASS */
    {{MODX_SRC_VCO2, MODX_DST_VCO1_FM, 58, 0}, {MODX_SRC_ENV2, MODX_DST_VCO1_FM, 35, 0}, {MODX_SRC_VCO1, MODX_DST_SVF_IN, 90, 0}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 68, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}},
    /* 5: ACID MODULAR */
    {{MODX_SRC_VCO1, MODX_DST_FOLD_IN, 55, 0}, {MODX_SRC_FOLD, MODX_DST_SVF_IN, 95, 0}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 88, 0}, {MODX_SRC_ENV2, MODX_DST_FOLD_AMT, 44, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}},
    /* 6: DRONE MATRIX */
    {{MODX_SRC_VCO1, MODX_DST_FOLD_IN, 65, 0}, {MODX_SRC_VCO2, MODX_DST_SVF_IN, 55, 0}, {MODX_SRC_FOLD, MODX_DST_SVF_IN, 60, 0}, {MODX_SRC_LFO1, MODX_DST_SVF_CUT, 52, 0}, {MODX_SRC_LFO2, MODX_DST_FOLD_AMT, 60, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 95, 0}},
    /* 7: SHARP SYNC LEAD */
    {{MODX_SRC_VCO1, MODX_DST_VCO2_FM, 68, 0}, {MODX_SRC_VCO2, MODX_DST_FOLD_IN, 75, 0}, {MODX_SRC_FOLD, MODX_DST_SVF_IN, 90, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100, 0}, {MODX_SRC_LFO1, MODX_DST_VCO1_FM, 16, 0}, {0,0,0,0}},
    /* 8: S&H RANDOM ARP */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 85, 0}, {MODX_SRC_SH, MODX_DST_SVF_CUT, 76, 0}, {MODX_SRC_SH, MODX_DST_VCO2_FM, 32, 0}, {MODX_SRC_VCO2, MODX_DST_VCA_IN, 28, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 90, 0}, {0,0,0,0}},
    /* 9: VACTROL MARIMBA */
    {{MODX_SRC_VCO1, MODX_DST_LPG_IN, 82, 0}, {MODX_SRC_VCO2, MODX_DST_VCO1_FM, 34, 0}, {MODX_SRC_ENV1, MODX_DST_LPG_STRK, 100, 0}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100, 0}, {MODX_SRC_NOISE, MODX_DST_LPG_IN, 18, 0}, {0,0,0,0}},
    /* 10: SERGE WAVEFOLD */
    {{MODX_SRC_VCO1, MODX_DST_FOLD_IN, 100, 0}, {MODX_SRC_VCO3, MODX_DST_FOLD_IN, 48, 0}, {MODX_SRC_FOLD, MODX_DST_VCO1_FM, 22, 0}, {MODX_SRC_FOLD, MODX_DST_SVF_IN, 82, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}},
    /* 11: MODULAR SUB BASS */
    {{MODX_SRC_VCO3, MODX_DST_VCA_IN, 62, 0}, {MODX_SRC_VCO1, MODX_DST_SVF_IN, 85, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 82, 0}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 60, 0}, {0,0,0,0}, {0,0,0,0}},
    /* 12: CYBER PERCUSSION */
    {{MODX_SRC_NOISE, MODX_DST_RING_A, 80, 0}, {MODX_SRC_VCO2, MODX_DST_RING_B, 90, 0}, {MODX_SRC_RING, MODX_DST_LPG_IN, 85, 0}, {MODX_SRC_VCO1, MODX_DST_LPG_IN, 65, 0}, {MODX_SRC_ENV1, MODX_DST_LPG_STRK, 100, 0}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100, 0}},
    /* 13: GLASS HARMONICS */
    {{MODX_SRC_VCO1, MODX_DST_RING_A, 78, 0}, {MODX_SRC_VCO2, MODX_DST_RING_B, 82, 0}, {MODX_SRC_RING, MODX_DST_SVF_IN, 75, 0}, {MODX_SRC_VCO1, MODX_DST_SVF_IN, 45, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 95, 0}, {MODX_SRC_LFO1, MODX_DST_VCO2_FM, 12, 0}},
    /* 14: DUAL VCO PAD */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 68, 0}, {MODX_SRC_VCO2, MODX_DST_SVF_IN, 68, 0}, {MODX_SRC_VCO3, MODX_DST_SVF_IN, 42, 0}, {MODX_SRC_LFO1, MODX_DST_SVF_CUT, 36, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 96, 0}, {0,0,0,0}},
    /* 15: METAL CHIME */
    {{MODX_SRC_VCO2, MODX_DST_VCO1_FM, 72, 0}, {MODX_SRC_VCO1, MODX_DST_RING_A, 88, 0}, {MODX_SRC_VCO3, MODX_DST_RING_B, 68, 0}, {MODX_SRC_RING, MODX_DST_LPG_IN, 92, 0}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}},
    /* 16: BIO PULSE */
    {{MODX_SRC_VCO1, MODX_DST_FOLD_IN, 72, 0}, {MODX_SRC_LFO1, MODX_DST_VCO1_FM, 34, 0}, {MODX_SRC_LFO2, MODX_DST_FOLD_AMT, 64, 0}, {MODX_SRC_FOLD, MODX_DST_LPG_IN, 88, 0}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}},
    /* 17: LASER SWEEP */
    {{MODX_SRC_ENV2, MODX_DST_VCO1_FM, 88, 0}, {MODX_SRC_VCO1, MODX_DST_FOLD_IN, 76, 0}, {MODX_SRC_FOLD, MODX_DST_SVF_IN, 90, 0}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 82, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}},
    /* 18: SUBHARMONIC DRONE */
    {{MODX_SRC_VCO3, MODX_DST_VCO1_FM, 36, 0}, {MODX_SRC_VCO1, MODX_DST_SVF_IN, 72, 0}, {MODX_SRC_VCO3, MODX_DST_SVF_IN, 62, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 96, 0}, {MODX_SRC_LFO1, MODX_DST_SVF_CUT, 42, 0}, {0,0,0,0}},
    /* 19: FORMANT MOD */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 85, 0}, {MODX_SRC_VCO2, MODX_DST_SVF_CUT, 32, 0}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 54, 0}, {MODX_SRC_SVF, MODX_DST_FOLD_IN, 56, 0}, {MODX_SRC_FOLD, MODX_DST_VCA_IN, 95, 0}, {0,0,0,0}},
    /* 20: PLUCK ECHO */
    {{MODX_SRC_VCO1, MODX_DST_FOLD_IN, 78, 0}, {MODX_SRC_FOLD, MODX_DST_LPG_IN, 92, 0}, {MODX_SRC_ENV1, MODX_DST_LPG_STRK, 92, 0}, {MODX_SRC_LPG, MODX_DST_SVF_IN, 88, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}},
    /* 21: TAPE WOBBLE LEAD */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 82, 0}, {MODX_SRC_VCO2, MODX_DST_SVF_IN, 50, 0}, {MODX_SRC_LFO1, MODX_DST_VCO1_FM, 14, 0}, {MODX_SRC_LFO2, MODX_DST_VCO2_FM, 18, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 96, 0}, {0,0,0,0}},
    /* 22: CHAOS FM */
    {{MODX_SRC_VCO1, MODX_DST_VCO2_FM, 64, 0}, {MODX_SRC_VCO2, MODX_DST_VCO1_FM, 58, 0}, {MODX_SRC_SH, MODX_DST_FOLD_AMT, 60, 0}, {MODX_SRC_VCO1, MODX_DST_FOLD_IN, 80, 0}, {MODX_SRC_FOLD, MODX_DST_SVF_IN, 84, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 96, 0}},
    /* 23: COSMIC SWARM */
    {{MODX_SRC_VCO1, MODX_DST_RING_A, 74, 0}, {MODX_SRC_VCO2, MODX_DST_RING_B, 72, 0}, {MODX_SRC_VCO3, MODX_DST_FOLD_IN, 62, 0}, {MODX_SRC_RING, MODX_DST_SVF_IN, 68, 0}, {MODX_SRC_FOLD, MODX_DST_SVF_IN, 58, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 98, 0}},

    /* === v5.30 EAST COAST MOOG MODULAR (24..39) === */
    /* 24: MOOG 55 BASS (904A + CP3 + 3-VCO) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 80, 0}, {MODX_SRC_VCO2, MODX_DST_SVF_IN, 58, 0}, {MODX_SRC_VCO3, MODX_DST_SVF_IN, 68, 0}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 76, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}},
    /* 25: SYSTEM 55 LEAD (904A + CP3 + vib) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 85, 0}, {MODX_SRC_VCO2, MODX_DST_SVF_IN, 65, 0}, {MODX_SRC_LFO1, MODX_DST_VCO1_FM, 10, 0}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 64, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}},
    /* 26: CP3 OVERDRIVE SUB (heavy BJT rail clip) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 95, 0}, {MODX_SRC_VCO3, MODX_DST_SVF_IN, 95, 0}, {MODX_SRC_ENV2, MODX_DST_FBW, 65, 0}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 70, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}},
    /* 27: CARLOS OBOE 914 (904A + dual env + 914FB via showcase) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 86, 0}, {MODX_SRC_LFO1, MODX_DST_VCO1_FM, 8, 0}, {MODX_SRC_ENV2, MODX_DST_SVF_CUT, 54, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}, {0,0,0,0}},
    /* 28: CARLOS BRASS HORN (904A + slow swell + 914FB) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 74, 0}, {MODX_SRC_VCO2, MODX_DST_SVF_IN, 68, 0}, {MODX_SRC_ENV2, MODX_DST_SVF_CUT, 72, 0}, {MODX_SRC_LFO1, MODX_DST_VCO2_FM, 8, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}},
    /* 29: CARLOS HARPSICHORD (bright 904A pluck) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 78, 0}, {MODX_SRC_VCO2, MODX_DST_SVF_IN, 54, 0}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 82, 0}, {MODX_SRC_SVF, MODX_DST_LPG_IN, 92, 0}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}},
    /* 30: EMERSON LUCKY LEAD (3-VCO massive 904A) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 82, 0}, {MODX_SRC_VCO2, MODX_DST_SVF_IN, 80, 0}, {MODX_SRC_VCO3, MODX_DST_SVF_IN, 52, 0}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 58, 0}, {MODX_SRC_LFO1, MODX_DST_VCO1_FM, 12, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100, 0}},
    /* 31: EMERSON TARKUS SYNC (Hard Sync VCO1->VCO2 + 904A) */
    {{MODX_SRC_VCO2, MODX_DST_SVF_IN, 92, 0}, {MODX_SRC_ENV2, MODX_DST_VCO2_FM, 78, 0}, {MODX_SRC_VCO1, MODX_DST_SVF_IN, 42, 0}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 66, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}},
    /* 32: BERLIN 960 SEQ (S960 -> pitch & 904A cutoff!) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 82, 0}, {MODX_SRC_VCO2, MODX_DST_SVF_IN, 55, 0}, {MODX_SRC_S960, MODX_DST_VCO1_FM, 65, 0}, {MODX_SRC_S960, MODX_DST_VCO2_FM, 65, 0}, {MODX_SRC_S960, MODX_DST_SVF_CUT, 58, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 98, 0}},
    /* 33: SCHULZE DRONE 55 (904A + slow S960 + 921B Free + 914FB) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 72, 0}, {MODX_SRC_VCO2, MODX_DST_SVF_IN, 64, 0}, {MODX_SRC_VCO3, MODX_DST_SVF_CUT, 36, 0}, {MODX_SRC_S960, MODX_DST_SVF_CUT, 48, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 95, 0}, {0,0,0,0}},
    /* 34: PLANTASIA WARM PAD (904A lush Mort Garson pad) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 70, 0}, {MODX_SRC_VCO2, MODX_DST_SVF_IN, 66, 0}, {MODX_SRC_VCO3, MODX_DST_SVF_IN, 48, 0}, {MODX_SRC_LFO1, MODX_DST_SVF_CUT, 28, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 95, 0}, {0,0,0,0}},
    /* 35: MODEL 15 PLUCK (snappy 904A + 921B) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 86, 0}, {MODX_SRC_VCO2, MODX_DST_SVF_IN, 44, 0}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 84, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}, {0,0,0,0}},
    /* 36: 904C COUPLED STRINGS (904C BP resonant body) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 82, 0}, {MODX_SRC_VCO2, MODX_DST_SVF_IN, 76, 0}, {MODX_SRC_LFO1, MODX_DST_FBW, 42, 0}, {MODX_SRC_LFO2, MODX_DST_SVF_CUT, 24, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}},
    /* 37: 921B INHARMONIC BELL (audio-rate FM into 904C NT) */
    {{MODX_SRC_VCO2, MODX_DST_VCO1_FM, 74, 0}, {MODX_SRC_VCO1, MODX_DST_SVF_IN, 88, 0}, {MODX_SRC_VCO3, MODX_DST_SVF_CUT, 40, 0}, {MODX_SRC_ENV1, MODX_DST_LPG_STRK, 94, 0}, {MODX_SRC_SVF, MODX_DST_LPG_IN, 92, 0}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100, 0}},
    /* 38: 1630 BODE SCI-FI (NOISE + 921B + S960 + Bode IT_FREQS) */
    {{MODX_SRC_NOISE, MODX_DST_SVF_IN, 62, 0}, {MODX_SRC_VCO1, MODX_DST_RING_A, 80, 0}, {MODX_SRC_VCO2, MODX_DST_RING_B, 85, 0}, {MODX_SRC_RING, MODX_DST_SVF_IN, 76, 0}, {MODX_SRC_S960, MODX_DST_SVF_CUT, 70, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 96, 0}},
    /* 39: MODULAR 960 POLY (poly transposed 960 + 904A) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 76, 0}, {MODX_SRC_VCO3, MODX_DST_SVF_IN, 56, 0}, {MODX_SRC_S960, MODX_DST_VCO1_FM, 52, 0}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 60, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 96, 0}, {0,0,0,0}},

    /* === v5.30 MODERN & FRONTIER EURORACK 2026 (40..51) === */
    /* 40: TZFM CRYSTAL BELL (true thru-zero FM + LPG) */
    {{MODX_SRC_VCO2, MODX_DST_VCO1_FM, 86, 0}, {MODX_SRC_ENV2, MODX_DST_VCO1_FM, 45, 0}, {MODX_SRC_VCO1, MODX_DST_LPG_IN, 94, 0}, {MODX_SRC_ENV1, MODX_DST_LPG_STRK, 96, 0}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}},
    /* 41: RUBICON COMPLEX LEAD (TZFM + asym fold + 904A) */
    {{MODX_SRC_VCO2, MODX_DST_VCO1_FM, 64, 0}, {MODX_SRC_VCO1, MODX_DST_FOLD_IN, 88, 0}, {MODX_SRC_FOLD, MODX_DST_SVF_IN, 90, 0}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 72, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}},
    /* 42: RUNGLER BENJOLIN CHAOS (Hordijk XOR shift register) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 82, 0}, {MODX_SRC_RUNG, MODX_DST_VCO1_FM, 56, 0}, {MODX_SRC_RUNG, MODX_DST_VCO2_FM, -48, 0}, {MODX_SRC_RUNG, MODX_DST_SVF_CUT, 74, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 95, 0}, {0,0,0,0}},
    /* 43: TURING PENTA MELODY (quantized Turing Machine loop!) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 82, 0}, {MODX_SRC_RUNG, MODX_DST_VCO1_FM, 72, 0}, {MODX_SRC_RUNG, MODX_DST_VCO2_FM, 72, 0}, {MODX_SRC_VCO2, MODX_DST_SVF_IN, 48, 0}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 64, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 98, 0}},
    /* 44: MATHS CYCLING PLUCK (SLOPE cycle mode -> fold & LPG) */
    {{MODX_SRC_VCO1, MODX_DST_FOLD_IN, 84, 0}, {MODX_SRC_ENV2, MODX_DST_FOLD_AMT, 82, 0}, {MODX_SRC_ENV2, MODX_DST_LPG_STRK, 90, 0}, {MODX_SRC_FOLD, MODX_DST_LPG_IN, 92, 0}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100, 0}, {0,0,0,0}},
    /* 45: SLEW GLIDE DRONE (S960 -> Maths SLEW -> VCO1!) */
    {{MODX_SRC_S960, MODX_DST_SLIN, 90, 0}, {MODX_SRC_ENV2, MODX_DST_VCO1_FM, 62, 0}, {MODX_SRC_VCO1, MODX_DST_SVF_IN, 84, 0}, {MODX_SRC_VCO3, MODX_DST_SVF_IN, 48, 0}, {MODX_SRC_LFO1, MODX_DST_SVF_CUT, 42, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 96, 0}},
    /* 46: POLYMATHS CHORD PAD (16v poly drift + QPAS stereo + 904A) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 72, 0}, {MODX_SRC_VCO2, MODX_DST_SVF_IN, 62, 0}, {MODX_SRC_ENV2, MODX_DST_SVF_CUT, 48, 0}, {MODX_SRC_LFO1, MODX_DST_FOLD_AMT, 34, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 96, 0}, {0,0,0,0}},
    /* 47: SUBHARMONICON CHORD (SubH VCO3 + 904A + S960) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 74, 0}, {MODX_SRC_VCO3, MODX_DST_SVF_IN, 86, 0}, {MODX_SRC_S960, MODX_DST_SVF_CUT, 52, 0}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 58, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 98, 0}, {0,0,0,0}},
    /* 48: COLD MAC LOGIC GRIT (XOR audio-rate logic + CP3) */
    {{MODX_SRC_VCO1, MODX_DST_RING_A, 92, 0}, {MODX_SRC_VCO2, MODX_DST_RING_B, 92, 0}, {MODX_SRC_RING, MODX_DST_SVF_IN, 94, 0}, {MODX_SRC_ENV1, MODX_DST_SVF_CUT, 74, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 98, 0}, {0,0,0,0}},
    /* 49: QPAS STEREO PING (resonant filter ping + stereo skew!) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 16, 0}, {MODX_SRC_S960, MODX_DST_SVF_CUT, 68, 0}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100, 0}, {MODX_SRC_RUNG, MODX_DST_FBW, 55, 0}, {0,0,0,0}, {0,0,0,0}},
    /* 50: MORPH A-B MODULAR (MW=0: Moog Bass <-> MW=127: Fold Chaos!) */
    {{MODX_SRC_VCO1, MODX_DST_SVF_IN, 86, MODX_SCENE_A}, {MODX_SRC_VCO3, MODX_DST_SVF_IN, 64, MODX_SCENE_A}, {MODX_SRC_VCO1, MODX_DST_FOLD_IN, 96, MODX_SCENE_B}, {MODX_SRC_RUNG, MODX_DST_FOLD_AMT, 76, MODX_SCENE_B}, {MODX_SRC_FOLD, MODX_DST_SVF_IN, 92, MODX_SCENE_B}, {MODX_SRC_SVF, MODX_DST_VCA_IN, 100, MODX_SCENE_AB}},
    /* 51: HYBRID EAST WEST (Fold -> CP3 -> 904A -> LPG + S960) */
    {{MODX_SRC_VCO1, MODX_DST_FOLD_IN, 82, 0}, {MODX_SRC_VCO2, MODX_DST_VCO1_FM, 42, 0}, {MODX_SRC_FOLD, MODX_DST_SVF_IN, 88, 0}, {MODX_SRC_S960, MODX_DST_SVF_CUT, 62, 0}, {MODX_SRC_SVF, MODX_DST_LPG_IN, 95, 0}, {MODX_SRC_LPG, MODX_DST_VCA_IN, 100, 0}},
};

static void ul_modx_clear_cords(uint32_t ti)
{
    ul_modx_cfg_t *c = &ul_modx_cfg[ti % NTRK];
    memset(c->cords, 0, sizeof c->cords);
    c->n_cords = 0u;
    c->active = 1u;
}

static void ul_modx_set_cord_ex(uint32_t ti, uint32_t slot, uint8_t src, uint8_t dst, int8_t amt, uint8_t scene)
{
    ul_modx_cfg_t *c = &ul_modx_cfg[ti % NTRK];
    if (slot >= MODX_MAX_CORDS) return;
    if (src >= MODX_SRC_N) src = MODX_SRC_OFF;
    if (dst >= MODX_DST_N) dst = MODX_DST_OFF;
    if (amt > 100) amt = 100;
    if (amt < -100) amt = -100;
    if (scene > 2u) scene = 0u;
    c->cords[slot].src = src;
    c->cords[slot].dst = dst;
    c->cords[slot].amt = amt;
    c->cords[slot].flags = (src && dst && amt) ? (uint8_t)(1u | (scene << 1)) : 0u;
    c->active = 1u;
    uint32_t k, cnt = 0u;
    for (k = 0u; k < MODX_MAX_CORDS; k++)
        if (c->cords[k].flags & 1u) cnt++;
    c->n_cords = (uint8_t)cnt;
}

static void ul_modx_set_cord(uint32_t ti, uint32_t slot, uint8_t src, uint8_t dst, int8_t amt)
{
    ul_modx_set_cord_ex(ti, slot, src, dst, amt, MODX_SCENE_AB);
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
    c->svf_mode = MODX_SVF_PACK(MODX_FLT_SVF_LP, MODX_LOG_RING, 0u, 0u);
    c->sh_rate = 48u;
    c->lfo2_rate = 24u;
    c->env2_dec = 42u;
    c->cp3_drive = 0u;
    c->vco_cfg = MODX_VCO_CFG_PACK(4u /* LINK+1 legacy */, 2u /* TRI */, 0u /* KEY */, 0u);
    c->slope_cfg = MODX_SLOPE_CFG_PACK(0u /* DEC */, 2u, 0u /* OFF */);
    c->rung_cfg = MODX_RUNG_CFG_PACK(4u, 1u /* LFO2 */, 0u);
    c->seq960_cfg = MODX_S960_CFG_PACK(8u, 0u, 1u, 0u);
    c->seq960_skip = 0u;

    /* Per-preset East Coast Moog 900 (24..39) & Frontier Eurorack 2026 (40..51) configs */
    switch (p_idx) {
    case 24u: /* MOOG 55 BASS */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 46u;
        c->vco_cfg = MODX_VCO_CFG_PACK(0u, 0u, 0u, 0u);
        c->rung_cfg = MODX_RUNG_CFG_PACK(0u, 1u, 1u);
        break;
    case 25u: /* SYSTEM 55 LEAD */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 38u;
        c->vco_cfg = MODX_VCO_CFG_PACK(0u, 2u, 0u, 0u);
        c->rung_cfg = MODX_RUNG_CFG_PACK(0u, 1u, 1u);
        break;
    case 26u: /* CP3 OVERDRIVE SUB */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 104u;
        c->vco_cfg = MODX_VCO_CFG_PACK(1u, 1u, 0u, 0u);
        break;
    case 27u: /* CARLOS OBOE 914 */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 22u;
        c->vco_cfg = MODX_VCO_CFG_PACK(1u, 2u, 0u, 0u);
        c->slope_cfg = MODX_SLOPE_CFG_PACK(1u /* AR */, 3u, 0u);
        break;
    case 28u: /* CARLOS BRASS HORN */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 30u;
        c->vco_cfg = MODX_VCO_CFG_PACK(0u, 0u, 0u, 0u);
        c->slope_cfg = MODX_SLOPE_CFG_PACK(1u, 4u, 0u);
        c->rung_cfg = MODX_RUNG_CFG_PACK(0u, 1u, 1u);
        break;
    case 29u: /* CARLOS HARPSICHORD */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 24u;
        c->vco_cfg = MODX_VCO_CFG_PACK(1u, 2u, 0u, 0u);
        break;
    case 30u: /* EMERSON LUCKY LEAD */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 52u;
        c->vco_cfg = MODX_VCO_CFG_PACK(0u, 0u, 0u, 0u);
        c->rung_cfg = MODX_RUNG_CFG_PACK(0u, 1u, 1u);
        break;
    case 31u: /* EMERSON TARKUS SYNC */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 1u /* Hard Sync */);
        c->cp3_drive = 60u;
        c->vco_cfg = MODX_VCO_CFG_PACK(0u, 1u, 0u, 0u);
        break;
    case 32u: /* BERLIN 960 SEQ */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 34u;
        c->vco_cfg = MODX_VCO_CFG_PACK(0u, 2u, 0u, 0u);
        c->slope_cfg = MODX_SLOPE_CFG_PACK(0u, 1u, 3u /* MIN */);
        c->seq960_cfg = MODX_S960_CFG_PACK(8u, 0u, 1u, 0u);
        c->seq960_skip = 0x10u; /* skip step 5 for groove */
        c->lfo2_rate = 58u;
        c->rung_cfg = MODX_RUNG_CFG_PACK(0u, 1u, 2u);
        break;
    case 33u: /* SCHULZE DRONE 55 */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 28u;
        c->vco_cfg = MODX_VCO_CFG_PACK(0u, 3u, 2u /* 921B-LFO */, 0u);
        c->seq960_cfg = MODX_S960_CFG_PACK(7u, 4u, 1u, 1u /* clk drift */);
        c->lfo2_rate = 20u;
        c->rung_cfg = MODX_RUNG_CFG_PACK(0u, 1u, 3u);
        break;
    case 34u: /* PLANTASIA WARM PAD */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 18u;
        c->vco_cfg = MODX_VCO_CFG_PACK(2u, 3u, 0u, 0u);
        c->rung_cfg = MODX_RUNG_CFG_PACK(0u, 1u, 3u);
        break;
    case 35u: /* MODEL 15 PLUCK */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 36u;
        c->vco_cfg = MODX_VCO_CFG_PACK(1u, 2u, 0u, 0u);
        break;
    case 36u: /* 904C COUPLED STRINGS */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904C_BP, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 26u;
        c->vco_cfg = MODX_VCO_CFG_PACK(0u, 2u, 0u, 0u);
        c->rung_cfg = MODX_RUNG_CFG_PACK(0u, 1u, 2u);
        break;
    case 37u: /* 921B INHARMONIC BELL */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904C_NT, MODX_LOG_RING, 0u, 0u);
        c->vco_cfg = MODX_VCO_CFG_PACK(3u, 3u, 1u /* 921B-FREE */, 1u /* TZFM */);
        break;
    case 38u: /* 1630 BODE SCI-FI */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904C_BP, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 40u;
        c->vco_cfg = MODX_VCO_CFG_PACK(3u, 1u, 1u /* 921B-FREE */, 1u);
        c->seq960_cfg = MODX_S960_CFG_PACK(5u, 3u, 1u, 1u);
        c->lfo2_rate = 66u;
        c->rung_cfg = MODX_RUNG_CFG_PACK(8u, 1u, 2u);
        break;
    case 39u: /* MODULAR 960 POLY */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 22u;
        c->slope_cfg = MODX_SLOPE_CFG_PACK(0u, 2u, 4u /* MAJ */);
        c->seq960_cfg = MODX_S960_CFG_PACK(8u, 6u, 1u, 0u);
        c->lfo2_rate = 52u;
        c->rung_cfg = MODX_RUNG_CFG_PACK(0u, 1u, 2u);
        break;
    case 40u: /* TZFM CRYSTAL BELL */
        c->cp3_drive = 0x80u; /* Asym fold */
        c->vco_cfg = MODX_VCO_CFG_PACK(3u, 3u, 0u, 1u /* TZFM */);
        c->rung_cfg = MODX_RUNG_CFG_PACK(0u, 1u, 2u);
        break;
    case 41u: /* RUBICON COMPLEX LEAD */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 0x80u | 44u; /* Asym fold + CP3 */
        c->vco_cfg = MODX_VCO_CFG_PACK(2u, 0u, 0u, 1u);
        c->rung_cfg = MODX_RUNG_CFG_PACK(0u, 1u, 1u);
        break;
    case 42u: /* RUNGLER BENJOLIN CHAOS */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_SVF_BP, MODX_LOG_XOR, 0u, 0u);
        c->cp3_drive = 48u;
        c->rung_cfg = MODX_RUNG_CFG_PACK(15u /* XOR Rungler */, 0u /* VCO2 */, 2u);
        c->lfo2_rate = 54u;
        break;
    case 43u: /* TURING PENTA MELODY */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 20u;
        c->slope_cfg = MODX_SLOPE_CFG_PACK(0u, 2u, 2u /* PENTA */);
        c->rung_cfg = MODX_RUNG_CFG_PACK(3u /* Turing gentle drift */, 1u /* LFO2 */, 2u);
        c->lfo2_rate = 62u;
        break;
    case 44u: /* MATHS CYCLING PLUCK */
        c->cp3_drive = 0x80u | 20u;
        c->slope_cfg = MODX_SLOPE_CFG_PACK(2u /* CYCLE */, 1u, 0u);
        c->env2_dec = 30u;
        c->rung_cfg = MODX_RUNG_CFG_PACK(0u, 1u, 2u);
        break;
    case 45u: /* SLEW GLIDE DRONE */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 26u;
        c->slope_cfg = MODX_SLOPE_CFG_PACK(3u /* SLEW */, 4u, 2u /* PENTA */);
        c->seq960_cfg = MODX_S960_CFG_PACK(8u, 1u, 1u, 0u);
        c->lfo2_rate = 34u;
        c->env2_dec = 56u;
        c->rung_cfg = MODX_RUNG_CFG_PACK(0u, 1u, 3u);
        break;
    case 46u: /* POLYMATHS CHORD PAD */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 18u;
        c->slope_cfg = MODX_SLOPE_CFG_PACK(2u /* CYCLE */, 5u, 0u);
        c->rung_cfg = MODX_RUNG_CFG_PACK(0u, 1u, 3u /* WIDE + QPAS */);
        break;
    case 47u: /* SUBHARMONICON CHORD */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 32u;
        c->vco_cfg = MODX_VCO_CFG_PACK(0u, 0u, 3u /* SUBH-DIV */, 0u);
        c->seq960_cfg = MODX_S960_CFG_PACK(4u, 5u, 1u, 0u);
        c->lfo2_rate = 44u;
        c->rung_cfg = MODX_RUNG_CFG_PACK(0u, 1u, 2u);
        break;
    case 48u: /* COLD MAC LOGIC GRIT */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_XOR, 0u, 0u);
        c->cp3_drive = 64u;
        c->vco_cfg = MODX_VCO_CFG_PACK(1u, 0u, 0u, 0u);
        break;
    case 49u: /* QPAS STEREO PING */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_SVF_BP, MODX_LOG_RING, 1u /* Ping */, 0u);
        c->rung_cfg = MODX_RUNG_CFG_PACK(2u, 1u, 2u /* QPAS */);
        c->seq960_cfg = MODX_S960_CFG_PACK(6u, 3u, 1u, 0u);
        c->lfo2_rate = 68u;
        break;
    case 50u: /* MORPH A-B MODULAR */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_RING, 0u, 0u);
        c->cp3_drive = 0x80u | 36u;
        c->rung_cfg = MODX_RUNG_CFG_PACK(6u, 1u, 2u);
        c->lfo2_rate = 58u;
        break;
    case 51u: /* HYBRID EAST WEST */
        c->svf_mode = MODX_SVF_PACK(MODX_FLT_904A, MODX_LOG_XFADE, 0u, 0u);
        c->cp3_drive = 0x80u | 42u;
        c->vco_cfg = MODX_VCO_CFG_PACK(2u, 3u, 0u, 1u);
        c->seq960_cfg = MODX_S960_CFG_PACK(8u, 7u, 1u, 0u);
        c->lfo2_rate = 48u;
        c->rung_cfg = MODX_RUNG_CFG_PACK(0u, 1u, 2u);
        break;
    default:
        break;
    }

    for (k = 0u; k < 6u; k++) {
        const modx_pc_t *pc = &MODX_PRESET_CORDS[p_idx][k];
        if (pc->src && pc->dst)
            ul_modx_set_cord_ex(idx, k, pc->src, pc->dst, pc->amt, pc->scene);
    }
}

/* Deterministic musical DICE PATCH mutator — always guarantees audible path to VCA_IN */
static void ul_modx_mutate(uint32_t ti, uint32_t seed)
{
    uint32_t idx = ti % NTRK;
    ul_modx_cfg_t *c = &ul_modx_cfg[idx];
    uint32_t r = seed ? (seed * 2654435761u ^ 0x51A7F3C9u) : 0x5A3B7C9Du;
    uint32_t flt = modx_rng(&r) % MODX_FLT_N;
    uint32_t log = modx_rng(&r) % MODX_LOG_N;
    uint32_t ping = (modx_rng(&r) & 7u) == 0u ? 1u : 0u;
    uint32_t sync = (modx_rng(&r) & 3u) == 0u ? 1u : 0u;
    uint32_t v2w = modx_rng(&r) & 3u;
    uint32_t v3w = modx_rng(&r) & 3u;
    uint32_t v3m = modx_rng(&r) & 3u;
    uint32_t tzfm = modx_rng(&r) & 1u;
    uint32_t asym = modx_rng(&r) & 1u;
    uint32_t slope_m = modx_rng(&r) & 3u;
    uint32_t quant = 1u + (modx_rng(&r) % 6u);
    uint32_t chaos = modx_rng(&r) & 15u;
    uint32_t pat = modx_rng(&r) & 7u;
    uint32_t len = 4u + (modx_rng(&r) % 5u);

    c->active = 1u;
    c->svf_mode = MODX_SVF_PACK(flt, log, ping, sync);
    c->cp3_drive = (uint8_t)((asym << 7) | (12u + (modx_rng(&r) % 64u)));
    c->vco_cfg = MODX_VCO_CFG_PACK(v2w, v3w, v3m, tzfm);
    c->slope_cfg = MODX_SLOPE_CFG_PACK(slope_m, 1u + (modx_rng(&r) & 5u), quant);
    c->rung_cfg = MODX_RUNG_CFG_PACK(chaos, 1u, 1u + (modx_rng(&r) % 3u));
    c->seq960_cfg = MODX_S960_CFG_PACK(len, pat, 1u, modx_rng(&r) & 1u);
    c->seq960_skip = (uint8_t)(modx_rng(&r) & 0x55u);

    memset(c->cords, 0, sizeof c->cords);
    c->n_cords = 0u;
    /* Guaranteed audible backbone: VCO1 -> FOLD/SVF -> VCA_IN */
    if (modx_rng(&r) & 1u) {
        ul_modx_set_cord_ex(idx, 0u, MODX_SRC_VCO1, MODX_DST_FOLD_IN, (int8_t)(65 + (modx_rng(&r) % 35)), 0u);
        ul_modx_set_cord_ex(idx, 1u, MODX_SRC_FOLD, MODX_DST_SVF_IN, (int8_t)(75 + (modx_rng(&r) % 25)), 0u);
    } else {
        ul_modx_set_cord_ex(idx, 0u, MODX_SRC_VCO1, MODX_DST_SVF_IN, (int8_t)(75 + (modx_rng(&r) % 25)), 0u);
        ul_modx_set_cord_ex(idx, 1u, MODX_SRC_VCO2, MODX_DST_VCO1_FM, (int8_t)(22 + (modx_rng(&r) % 52)), 0u);
    }
    ul_modx_set_cord_ex(idx, 2u, MODX_SRC_SVF, MODX_DST_VCA_IN, 98, 0u);
    ul_modx_set_cord_ex(idx, 3u, MODX_SRC_ENV1, MODX_DST_SVF_CUT, (int8_t)(40 + (modx_rng(&r) % 45)), 0u);
    ul_modx_set_cord_ex(idx, 4u, (modx_rng(&r) & 1u) ? MODX_SRC_S960 : MODX_SRC_RUNG, MODX_DST_SVF_CUT, (int8_t)(30 + (modx_rng(&r) % 45)), 0u);
    ul_modx_set_cord_ex(idx, 5u, MODX_SRC_ENV2, (modx_rng(&r) & 1u) ? MODX_DST_FOLD_AMT : MODX_DST_FBW, (int8_t)(28 + (modx_rng(&r) % 52)), 0u);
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
        vs->rung_sr = (uint8_t)(0xA5u ^ (vi * 29u));
    }
    float vel01 = (float)clamp((int32_t)v->vel, 1, 127) * (1.0f / 127.0f);
    vs->env1 = 1.0f;
    vs->env2 = 1.0f;
    vs->slope_dir = 1u;
    vs->lpg_env = 0.25f + 0.75f * vel01;
    vs->ping_imp = 0.90f * vel01;
    vs->s960_step = 0u;
    vs->s960_ph = 0.0f;
    vs->rng = (v->age * 2654435761u) ^ ((uint32_t)v->note * 40503u) ^ 0xA8801C3Du;
    vs->v_drift = ((float)((int32_t)(modx_rng(&vs->rng) & 0xFFFFu) - 32768) * (1.0f / 32768.0f));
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

    /* Unpack v5.30 bitfields cleanly */
    uint32_t flt_mode   = cfg->svf_mode & 7u;
    uint32_t log_mode   = (cfg->svf_mode >> 3) & 7u;
    uint32_t ping_en    = (cfg->svf_mode >> 6) & 1u;
    uint32_t sync_en    = (cfg->svf_mode >> 7) & 1u;

    uint32_t asym_fold  = (cfg->cp3_drive >> 7) & 1u;
    float    cp3_01     = (float)(cfg->cp3_drive & 0x7Fu) * (1.0f / 127.0f);

    uint32_t wave1      = (uint32_t)clamp(p[P_E0], 0, 3);
    uint32_t v2w_raw    = cfg->vco_cfg & 7u;
    uint32_t wave2      = (v2w_raw <= 3u) ? v2w_raw : ((wave1 + 1u) & 3u);
    uint32_t wave3      = (cfg->vco_cfg >> 3) & 3u;
    uint32_t vco3_mode  = (cfg->vco_cfg >> 5) & 3u;
    uint32_t tzfm_en    = (cfg->vco_cfg >> 7) & 1u;

    uint32_t env2_mode  = cfg->slope_cfg & 3u;
    uint32_t env2_rise  = (cfg->slope_cfg >> 2) & 7u;
    uint32_t quant_idx  = (cfg->slope_cfg >> 5) & 7u;

    uint32_t rung_chaos = cfg->rung_cfg & 15u;
    uint32_t rung_clk   = (cfg->rung_cfg >> 4) & 3u;
    uint32_t st_drift   = (cfg->rung_cfg >> 6) & 3u;

    uint8_t  s960_len   = (uint8_t)((cfg->seq960_cfg & 7u) + 1u);
    uint32_t s960_pat   = (cfg->seq960_cfg >> 3) & 7u;
    uint32_t s960_trp   = (cfg->seq960_cfg >> 6) & 1u;
    uint32_t s960_drf   = (cfg->seq960_cfg >> 7) & 1u;
    uint8_t  s960_skip  = cfg->seq960_skip;

    float v2_semi  = ((float)clamp(p[P_E1], 0, 127) - 64.0f) * 0.5f;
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
    float drift_mul = (st_drift > 0u) ? (1.0f + vs->v_drift * (st_drift == 3u ? 0.0045f : 0.0022f)) : 1.0f;
    float o1_mul = fm_exp2f((float)((int32_t)cfg->vco1_oct - 2));
    float o2_mul = fm_exp2f((float)((int32_t)cfg->vco2_oct - 2));
    float o3_mul = fm_exp2f((float)((int32_t)cfg->vco3_oct - 2));
    float dt1 = modx_clampf((float)base_inc * (1.0f / 4294967296.0f) * o1_mul * drift_mul, 1e-5f, 0.38f);
    float dt2 = modx_clampf((float)base_inc * (1.0f / 4294967296.0f) * o2_mul * v2_ratio * (1.0f - (drift_mul - 1.0f) * 0.5f), 1e-5f, 0.42f);
    float dt3;
    if (vco3_mode == 1u) { /* 921B Free-Audio (unkeytracked) */
        float f3 = 55.0f * fm_exp2f((float)cfg->vco3_oct * 0.85f + (float)clamp(p[P_E1], 0, 127) * (1.0f / 64.0f));
        dt3 = modx_clampf(f3 * inv_fs, 1e-5f, 0.38f);
    } else if (vco3_mode == 2u) { /* 921B Sub-Audio LFO (0.05..24 Hz) */
        float f3 = 0.05f * fm_exp2f((float)cfg->vco3_oct * 1.4f + (float)clamp(p[P_E1], 0, 127) * (2.5f / 127.0f));
        dt3 = modx_clampf(f3 * inv_fs, 1e-6f, 0.002f);
    } else if (vco3_mode == 3u) { /* Subharmonic integer divider f/2..f/16 */
        uint32_t div = 2u + (cfg->vco3_oct % 5u) * 2u + ((uint32_t)clamp(p[P_E1], 0, 127) >> 5);
        if (div > 16u) div = 16u;
        dt3 = modx_clampf(dt1 / (float)div, 1e-5f, 0.30f);
    } else {
        dt3 = modx_clampf((float)base_inc * (1.0f / 4294967296.0f) * o3_mul, 1e-5f, 0.30f);
    }

    float e1_coef = fm_expf(-inv_fs / (0.04f + 1.40f * lpg_dec));
    float e2_dec_s = 0.02f + 0.90f * ((float)cfg->env2_dec * (1.0f / 127.0f));
    float e2_rise_s = 0.004f + 0.08f * (float)env2_rise;
    float e2_coef = fm_expf(-inv_fs / e2_dec_s);
    float e2_r_inc = inv_fs / e2_rise_s;
    float e2_f_inc = inv_fs / e2_dec_s;
    float lpg_coef = fm_expf(-inv_fs / (0.03f + 1.80f * lpg_dec * lpg_dec));
    float ping_coef = fm_expf(-inv_fs / 0.0035f);
    float k_svf = 1.95f - 1.72f * res01;
    if (k_svf < 0.22f) k_svf = 0.22f;

    /* BPM-based clock for S960 / Turing */
    float bpm = (song.g[G_BPM] >= 40 && song.g[G_BPM] <= 240) ? (float)song.g[G_BPM] : 120.0f;
    float s960_hz = (s960_drf ? lfo2_hz * 1.4f : (bpm * (1.0f / 60.0f) * (1.0f + (float)cfg->lfo2_rate * (2.5f / 127.0f))));
    float mw01 = (float)clamp((int32_t)t->mw, 0, 127) * (1.0f / 127.0f);

    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float da = (a1 - a0) / (float)n;
    uint32_t act_v = 0u, i, c;
    for (i = 0u; i < MODX_POLY; i++) if (t->v[i].active) act_v++;
    if (act_v < 1u) act_v = 1u;
    float voice_sc = (float)VOICE_FS * (1.0f / 32768.0f) * 1.15f / fm_sqrtf(1.0f + 0.42f * (float)(act_v - 1u));
    float pan_s = (st_drift >= 1u) ? ((vi & 1u) ? 0.22f : -0.22f) : ((vi & 1u) ? 0.08f : -0.08f);
    float qpas_skew = (st_drift >= 2u) ? (((vi & 1u) ? 0.06f : -0.06f) + 0.04f) : 0.0f;

    /* Pre-filter active cords with Scene A/B morph weights */
    uint8_t n_c = 0u;
    ul_modx_cord_t active_cords[MODX_MAX_CORDS];
    float cord_w[MODX_MAX_CORDS];
    for (c = 0u; c < MODX_MAX_CORDS; c++) {
        if ((cfg->cords[c].flags & 1u) && cfg->cords[c].src && cfg->cords[c].dst && cfg->cords[c].amt) {
            uint32_t sc = (cfg->cords[c].flags >> 1) & 3u;
            float sw = (sc == MODX_SCENE_A) ? (1.0f - mw01) : (sc == MODX_SCENE_B) ? mw01 : 1.0f;
            if (sw > 0.002f) {
                active_cords[n_c] = cfg->cords[c];
                cord_w[n_c] = ((float)cfg->cords[c].amt * 0.01f) * sw;
                n_c++;
            }
        }
    }

    float a1_s = 0.0f, a2_s = 0.0f, a3_s = 0.0f;
    float a1_sr = 0.0f, a2_sr = 0.0f, a3_sr = 0.0f;
    float a1_hp = 0.0f, a2_hp = 0.0f, a3_hp = 0.0f;
    float g_lad = 0.08f;

    for (i = 0u; i < n; i++) {
        float cur[MODX_SRC_N];
        float dst_sum[MODX_DST_N];
        uint32_t k;
        for (k = 0u; k < MODX_SRC_N; k++) cur[k] = vs->z1[k];
        for (k = 0u; k < MODX_DST_N; k++) dst_sum[k] = 0.0f;

        /* 1. Control modules (LFO1/2, ENV1, Maths/DUSG SLOPE, S&H, S960, NOISE) */
        vs->lfo1_ph = modx_wrap01(vs->lfo1_ph + lfo1_hz * inv_fs);
        vs->lfo2_ph = modx_wrap01(vs->lfo2_ph + lfo2_hz * inv_fs);
        cur[MODX_SRC_LFO1] = fm_sin_turns(vs->lfo1_ph);
        cur[MODX_SRC_LFO2] = (vs->lfo2_ph < 0.5f) ? (4.0f * vs->lfo2_ph - 1.0f) : (3.0f - 4.0f * vs->lfo2_ph);

        vs->env1 *= e1_coef;
        cur[MODX_SRC_ENV1] = vs->env1;

        /* Moog 960 8-step CV sequencer (with SKIP mask + keyboard transpose + clock drift) */
        float s960_rate = s960_drf ? (s960_hz * (1.0f + 0.35f * cur[MODX_SRC_LFO1])) : s960_hz;
        vs->s960_ph += modx_clampf(s960_rate, 0.25f, 32.0f) * inv_fs;
        if (vs->s960_ph >= 1.0f) {
            vs->s960_ph -= 1.0f;
            vs->s960_step = modx_s960_next_step(vs->s960_step, s960_len, s960_skip);
            if (ping_en) vs->ping_imp = 0.85f;
        }
        {
            float st_semi = (float)MODX_S960_PAT[s960_pat][vs->s960_step & 7u];
            if (!s960_trp) st_semi += (float)(60 - (int32_t)v->note);
            if (quant_idx > 0u) st_semi = modx_quantize_semi(st_semi, quant_idx);
            vs->s960_val = modx_clampf(st_semi * (1.0f / 12.0f), -2.0f, 2.0f);
        }
        cur[MODX_SRC_S960] = vs->s960_val;

        vs->sh_ph += sh_hz * inv_fs;
        if (vs->sh_ph >= 1.0f) {
            vs->sh_ph -= 1.0f;
            vs->sh_val = (float)((int32_t)(modx_rng(&vs->rng) & 0xFFFFu) - 32768) * (1.0f / 32768.0f);
        }
        cur[MODX_SRC_SH] = vs->sh_val;
        cur[MODX_SRC_NOISE] = (float)((int32_t)(modx_rng(&vs->rng) & 0xFFFFu) - 32768) * (1.0f / 32768.0f);

        /* Gather all cords once (feedback reads z1, forward reads cur as stages commit) */
        for (k = 0u; k < n_c; k++)
            dst_sum[active_cords[k].dst] += cur[active_cords[k].src] * cord_w[k];

        /* Maths/DUSG SLOPE generator (ENV2 upgraded) */
        if (env2_mode == 0u) {
            vs->env2 *= e2_coef;
            vs->slope_v = vs->env2;
        } else if (env2_mode == 1u) { /* AR */
            if (vs->slope_dir) {
                vs->slope_v += e2_r_inc;
                if (vs->slope_v >= 1.0f) { vs->slope_v = 1.0f; vs->slope_dir = 0u; }
            } else {
                vs->slope_v -= e2_f_inc;
                if (vs->slope_v < 0.0f) vs->slope_v = 0.0f;
            }
        } else if (env2_mode == 2u) { /* CYCLE */
            if (vs->slope_dir) {
                vs->slope_v += e2_r_inc;
                if (vs->slope_v >= 1.0f) { vs->slope_v = 1.0f; vs->slope_dir = 0u; }
            } else {
                vs->slope_v -= e2_f_inc;
                if (vs->slope_v <= 0.0f) { vs->slope_v = 0.0f; vs->slope_dir = 1u; }
            }
        } else { /* SLEW limiter on MODX_DST_SLIN */
            float tgt = dst_sum[MODX_DST_SLIN];
            float diff = tgt - vs->slope_v;
            if (diff > e2_r_inc) vs->slope_v += e2_r_inc;
            else if (diff < -e2_f_inc) vs->slope_v -= e2_f_inc;
            else vs->slope_v = tgt;
        }
        cur[MODX_SRC_ENV2] = modx_clampf(vs->slope_v, -2.0f, 2.0f);

        /* Hordijk Rungler / Turing Machine 8-bit shift register */
        {
            float clk_sig = (rung_clk == 0u) ? cur[MODX_SRC_VCO2]
                          : (rung_clk == 1u) ? cur[MODX_SRC_LFO2]
                          : (rung_clk == 3u) ? cur[MODX_SRC_VCO3]
                          : (vs->s960_ph < 0.5f ? 1.0f : -1.0f);
            if (vs->rung_clk_prev <= 0.0f && clk_sig > 0.0f) {
                uint8_t fb = (vs->rung_sr >> 7) & 1u;
                uint8_t bit = 0u;
                if (rung_chaos == 15u) {
                    /* Classic Hordijk XOR Rungler */
                    bit = (uint8_t)((cur[MODX_SRC_VCO1] > 0.0f ? 1u : 0u) ^ fb);
                } else if (rung_chaos == 0u) {
                    /* Locked Turing Machine loop */
                    bit = fb;
                } else {
                    /* Probabilistic Turing flip */
                    uint32_t flip = (modx_rng(&vs->rng) & 15u) < rung_chaos ? 1u : 0u;
                    bit = (uint8_t)(fb ^ flip);
                }
                vs->rung_sr = (uint8_t)(((vs->rung_sr << 1) | bit) & 0xFFu);
            }
            vs->rung_clk_prev = clk_sig;
            uint32_t dac3 = (vs->rung_sr >> 5) & 7u;
            float r_raw = (float)dac3 * (2.0f / 7.0f) - 1.0f;
            vs->rung_lp += 0.25f * (r_raw - vs->rung_lp);
            cur[MODX_SRC_RUNG] = vs->rung_lp;
        }

        /* 2. Audio Oscillators (VCO1, VCO2, VCO3) with Quantized CV + TZFM + Hard Sync */
        float q_fm1 = 0.0f, q_fm2 = 0.0f, fm1_raw = 0.0f, fm2_raw = 0.0f, fm3_raw = 0.0f;
        for (k = 0u; k < n_c; k++) {
            uint8_t src = active_cords[k].src;
            uint8_t dst = active_cords[k].dst;
            float v_c = cur[src] * cord_w[k];
            if (dst == MODX_DST_VCO1_FM) {
                if (quant_idx > 0u && (src == MODX_SRC_S960 || src == MODX_SRC_SH || src == MODX_SRC_RUNG))
                    q_fm1 += modx_quantize_semi(v_c * 12.0f, quant_idx);
                else
                    fm1_raw += v_c;
            } else if (dst == MODX_DST_VCO2_FM) {
                if (quant_idx > 0u && (src == MODX_SRC_S960 || src == MODX_SRC_SH || src == MODX_SRC_RUNG))
                    q_fm2 += modx_quantize_semi(v_c * 12.0f, quant_idx);
                else
                    fm2_raw += v_c;
            } else if (dst == MODX_DST_VCO3_FM) {
                fm3_raw += v_c;
            }
        }
        float dt1_q = (q_fm1 != 0.0f) ? (dt1 * fm_exp2f(modx_clampf(q_fm1, -24.0f, 24.0f) * (1.0f / 12.0f))) : dt1;
        float dt2_q = (q_fm2 != 0.0f) ? (dt2 * fm_exp2f(modx_clampf(q_fm2, -24.0f, 24.0f) * (1.0f / 12.0f))) : dt2;
        float fm1_idx = 0.25f + 2.40f * ring01;
        float fm2_idx = 0.25f + 2.40f * ring01;
        float dt1_eff = tzfm_en ? modx_clampf(dt1_q * (1.0f + fm1_raw * fm1_idx), -0.42f, 0.42f)
                                : modx_clampf(dt1_q * (1.0f + fm1_raw * (0.20f + 1.80f * ring01)), 1e-5f, 0.42f);
        float dt2_eff = tzfm_en ? modx_clampf(dt2_q * (1.0f + fm2_raw * fm2_idx), -0.42f, 0.42f)
                                : modx_clampf(dt2_q * (1.0f + fm2_raw * (0.20f + 1.80f * ring01)), 1e-5f, 0.42f);
        float dt3_eff = modx_clampf(dt3 * (1.0f + fm3_raw * 0.80f), 1e-6f, 0.42f);

        float next_p1 = vs->vco1_ph + dt1_eff;
        int wrapped1 = (next_p1 >= 1.0f);
        vs->vco1_ph = modx_wrap01(next_p1);
        if (sync_en && wrapped1) {
            float ratio = (dt1_q > 1e-5f) ? (dt2_q / dt1_q) : 1.0f;
            vs->vco2_ph = modx_wrap01(vs->vco1_ph * ratio);
        } else {
            vs->vco2_ph = modx_wrap01(vs->vco2_ph + dt2_eff);
        }
        vs->vco3_ph = modx_wrap01(vs->vco3_ph + dt3_eff);
        cur[MODX_SRC_VCO1] = modx_osc(wave1, vs->vco1_ph, dt1_eff);
        cur[MODX_SRC_VCO2] = modx_osc(wave2, vs->vco2_ph, dt2_eff);
        cur[MODX_SRC_VCO3] = modx_osc(wave3, vs->vco3_ph, dt3_eff);

        /* Re-accumulate audio destinations using fresh VCO outputs */
        dst_sum[MODX_DST_FOLD_IN] = 0.0f;
        dst_sum[MODX_DST_RING_A]  = 0.0f;
        dst_sum[MODX_DST_RING_B]  = 0.0f;
        dst_sum[MODX_DST_FBW]     = 0.0f;
        for (k = 0u; k < n_c; k++) {
            uint8_t d = active_cords[k].dst;
            if (d == MODX_DST_FOLD_IN || d == MODX_DST_RING_A || d == MODX_DST_RING_B || d == MODX_DST_FBW)
                dst_sum[d] += cur[active_cords[k].src] * cord_w[k];
        }

        /* 3. 5-Mode Analog Logic Block (RING / MIN / MAX / XOR / XFADE) + Asymmetric ADAA1 Wavefolder */
        float ra = dst_sum[MODX_DST_RING_A];
        float rb = dst_sum[MODX_DST_RING_B];
        float lg;
        switch (log_mode) {
        case MODX_LOG_MIN:   lg = ra < rb ? ra : rb; break;
        case MODX_LOG_MAX:   lg = ra > rb ? ra : rb; break;
        case MODX_LOG_XOR: {
            float d = ra - rb, s = ra + rb;
            lg = (d < 0.0f ? -d : d) - 0.5f * (s < 0.0f ? -s : s);
            break;
        }
        case MODX_LOG_XFADE: lg = ra * (1.0f - ring01) + rb * ring01; break;
        default:             lg = ra * rb * (1.0f + 1.5f * ring01); break;
        }
        cur[MODX_SRC_RING] = modx_clampf(lg, -2.0f, 2.0f);

        float fd_amt = modx_clampf(1.0f + 3.2f * fold01 + 2.2f * dst_sum[MODX_DST_FOLD_AMT], 0.5f, 5.5f);
        float f_bias = asym_fold ? 0.18f : 0.0f;
        float fd_in  = dst_sum[MODX_DST_FOLD_IN] * fd_amt + f_bias;
        float folded = (fm_sin_turns(fd_in * 0.25f) - (asym_fold ? fm_sin_turns(f_bias * 0.25f) : 0.0f)) * 0.90f;
        cur[MODX_SRC_FOLD] = fm_tanh_adaa1(folded * 1.15f, &vs->adaa_x1, &vs->adaa_F1);

        /* Re-accumulate SVF/LPG inputs with fresh FOLD/RING */
        dst_sum[MODX_DST_SVF_IN] = 0.0f;
        dst_sum[MODX_DST_LPG_IN] = 0.0f;
        for (k = 0u; k < n_c; k++) {
            uint8_t d = active_cords[k].dst;
            if (d == MODX_DST_SVF_IN || d == MODX_DST_LPG_IN)
                dst_sum[d] += cur[active_cords[k].src] * cord_w[k];
        }

        /* 4. CP3 Discrete BJT Overdrive + Filter Ping */
        float cp3_eff = modx_clampf(cp3_01 + 0.45f * dst_sum[MODX_DST_FBW], 0.0f, 1.0f);
        float flt_in = modx_cp3_sat(dst_sum[MODX_DST_SVF_IN], cp3_eff, &vs->cp3_x1, &vs->cp3_F1);
        if (ping_en && vs->ping_imp > 1e-4f) {
            flt_in += vs->ping_imp;
            vs->ping_imp *= ping_coef;
        }

        /* 5. Dual-School Filter (SVF 12dB | 904A NR2 Ladder 24dB | 904C BP & Notch) */
        if ((i & 7u) == 0u) {
            float fc_norm = modx_clampf(cut01 + dst_sum[MODX_DST_SVF_CUT] * 0.55f, 0.04f, 0.96f);
            float fc_hz = 75.0f * fm_exp2f(fc_norm * 7.6f);
            if (fc_hz > fs * 0.42f) fc_hz = fs * 0.42f;
            float g = fm_tanf(FM_PI * fc_hz * inv_fs);
            g_lad = g;
            a1_s = 1.0f / (1.0f + g * (g + k_svf));
            a2_s = g * a1_s;
            a3_s = g * a2_s;
            if (qpas_skew != 0.0f) {
                float fc_r = modx_clampf(fc_hz * (1.0f + qpas_skew), 45.0f, fs * 0.42f);
                float gr = fm_tanf(FM_PI * fc_r * inv_fs);
                a1_sr = 1.0f / (1.0f + gr * (gr + k_svf));
                a2_sr = gr * a1_sr;
                a3_sr = gr * a2_sr;
            }
            if (flt_mode >= MODX_FLT_904C_BP) {
                float bw = modx_clampf(0.28f + 0.55f * (ring01 + dst_sum[MODX_DST_FBW] * 0.5f), 0.12f, 0.90f);
                float fc_hp = modx_clampf(fc_hz * (1.0f - bw * 0.72f), 28.0f, fs * 0.36f);
                float gh = fm_tanf(FM_PI * fc_hp * inv_fs);
                a1_hp = 1.0f / (1.0f + gh * (gh + 1.35f));
                a2_hp = gh * a1_hp;
                a3_hp = gh * a2_hp;
            }
        }

        float flt_l, flt_r;
        if (flt_mode >= MODX_FLT_904A) {
            float lp4 = ul_nr2_ladder_tick(&vs->lad_s1, &vs->lad_s2, &vs->lad_s3, &vs->lad_s4,
                                           flt_in, g_lad, res01, 1.0f + 1.35f * cp3_eff, 0.55f) * 1.65f;
            if (flt_mode == MODX_FLT_904A) {
                flt_l = lp4;
            } else {
                float hp_src = (flt_mode == MODX_FLT_904C_BP) ? lp4 : flt_in;
                float v3h = hp_src - vs->hp_s2;
                float v1h = a1_hp * vs->hp_s1 + a2_hp * v3h;
                float v2h = vs->hp_s2 + a2_hp * vs->hp_s1 + a3_hp * v3h;
                vs->hp_s1 = modx_clampf(2.0f * v1h - vs->hp_s1, -6.0f, 6.0f);
                vs->hp_s2 = modx_clampf(2.0f * v2h - vs->hp_s2, -6.0f, 6.0f);
                float hp2 = hp_src - 1.35f * v1h - v2h;
                flt_l = (flt_mode == MODX_FLT_904C_BP) ? (hp2 * 1.85f) : (0.85f * (lp4 + hp2));
            }
            flt_r = flt_l;
        } else {
            float v3 = flt_in - vs->svf_s2;
            float v1 = a1_s * vs->svf_s1 + a2_s * v3;
            float v2 = vs->svf_s2 + a2_s * vs->svf_s1 + a3_s * v3;
            vs->svf_s1 = modx_clampf(2.0f * v1 - vs->svf_s1, -6.0f, 6.0f);
            vs->svf_s2 = modx_clampf(2.0f * v2 - vs->svf_s2, -6.0f, 6.0f);
            flt_l = (flt_mode == MODX_FLT_SVF_BP) ? (v1 * k_svf)
                  : (flt_mode == MODX_FLT_SVF_HP) ? (flt_in - k_svf * v1 - v2)
                  : v2;
            if (qpas_skew != 0.0f) {
                float v3r = flt_in - vs->svf_r_s2;
                float v1r = a1_sr * vs->svf_r_s1 + a2_sr * v3r;
                float v2r = vs->svf_r_s2 + a2_sr * vs->svf_r_s1 + a3_sr * v3r;
                vs->svf_r_s1 = modx_clampf(2.0f * v1r - vs->svf_r_s1, -6.0f, 6.0f);
                vs->svf_r_s2 = modx_clampf(2.0f * v2r - vs->svf_r_s2, -6.0f, 6.0f);
                flt_r = (flt_mode == MODX_FLT_SVF_BP) ? (v1r * k_svf)
                      : (flt_mode == MODX_FLT_SVF_HP) ? (flt_in - k_svf * v1r - v2r)
                      : v2r;
            } else {
                flt_r = flt_l;
            }
        }
        cur[MODX_SRC_SVF] = flt_l;

        /* 6. Buchla-style Vactrol Low-Pass Gate (LPG) */
        vs->lpg_env = vs->lpg_env * lpg_coef;
        float lpg_cv = modx_clampf(vs->lpg_env + dst_sum[MODX_DST_LPG_STRK] * 0.70f, 0.0f, 1.0f);
        float lpg_fc = 0.04f + 0.62f * lpg_cv * lpg_cv;
        vs->lpg_lp += lpg_fc * (dst_sum[MODX_DST_LPG_IN] - vs->lpg_lp);
        cur[MODX_SRC_LPG] = vs->lpg_lp * (0.15f + 0.85f * lpg_cv);

        /* 7. Final VCA / OUT bus */
        dst_sum[MODX_DST_VCA_IN] = 0.0f;
        for (k = 0u; k < n_c; k++) {
            if (active_cords[k].dst == MODX_DST_VCA_IN)
                dst_sum[MODX_DST_VCA_IN] += cur[active_cords[k].src] * cord_w[k];
        }
        float vca_cv = modx_clampf(1.0f + dst_sum[MODX_DST_VCA_CV] * 0.5f, 0.0f, 1.4f);
        float out_m = (n_c == 0u ? cur[MODX_SRC_VCO1] * 0.7f : dst_sum[MODX_DST_VCA_IN]) * vca_cv;
        float st_diff = (flt_r - flt_l) * 0.5f * vca_cv;

        /* DC blocker + gentle safety ceiling */
        float dc_y = out_m - vs->dc_x + 0.9965f * vs->dc_y;
        vs->dc_x = out_m; vs->dc_y = dc_y;
        float y = fm_tanhf(dc_y * 1.15f) * 0.78f;

        float amp = (a0 + da * (float)i) * voice_sc;
        out_l[i] += modx_clampf((y - st_diff) * (1.0f - pan_s) * amp, -0.92f, 0.92f);
        out_r[i] += modx_clampf((y + st_diff) * (1.0f + pan_s) * amp, -0.92f, 0.92f);

        /* Commit z^-1 feedback history for next sample */
        for (k = 0u; k < MODX_SRC_N; k++) vs->z1[k] = modx_flushf(cur[k]);
    }

    vs->svf_s1   = modx_flushf(vs->svf_s1);
    vs->svf_s2   = modx_flushf(vs->svf_s2);
    vs->svf_r_s1 = modx_flushf(vs->svf_r_s1);
    vs->svf_r_s2 = modx_flushf(vs->svf_r_s2);
    vs->lad_s1   = modx_flushf(vs->lad_s1);
    vs->lad_s2   = modx_flushf(vs->lad_s2);
    vs->lad_s3   = modx_flushf(vs->lad_s3);
    vs->lad_s4   = modx_flushf(vs->lad_s4);
    vs->hp_s1    = modx_flushf(vs->hp_s1);
    vs->hp_s2    = modx_flushf(vs->hp_s2);
    vs->lpg_lp   = modx_flushf(vs->lpg_lp);
    vs->dc_x     = modx_flushf(vs->dc_x);
    vs->dc_y     = modx_flushf(vs->dc_y);
    vs->rung_lp  = modx_flushf(vs->rung_lp);
}

static void modx_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!out || n == 0u || n > CTL) return;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    modularx_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]) * 32768.0f;
        out[i] += clamp((int32_t)mf, -32767, 32767);
    }
}

/* 52 ALL-CAPS English Factory Presets (0..23 West Coast, 24..39 East Coast Moog 900, 40..51 Frontier 2026) */
static const preset_t MODX_PRESETS[MODX_N_PRESETS] = {
    /* VCO1, VCO2, FOLD, RING, CUTOFF, RESO, LPG_DEC, LFO_RT | {A,D,S,R}, fenv, mono, FX, PAT */
    { "INIT PATCH",          { 0, 64, 16,  0,  92, 16, 48, 32 }, {  2, 82, 112, 42 }, 20, 0, FX(0,  0,  0,  0), PAT(3) },
    { "BUCHLA PLUCK",        { 3, 76, 68, 52,  96, 20, 38, 28 }, {  0, 74,  48, 34 }, 24, 0, FX(0, 18, 26, 48), PAT(3) },
    { "WEST COAST FOLD",     { 2, 71, 92, 44,  88, 28, 62, 38 }, {  4, 86,  96, 52 }, 22, 0, FX(2, 24, 30, 54), PAT(4) },
    { "RING BELL",           { 3, 83, 24, 86, 108, 12, 72, 20 }, {  0, 90,  28, 72 }, 18, 0, FX(0, 26, 36, 74), PAT(7) },
    { "FM BRASS",            { 0, 64, 32, 62,  76, 30, 64, 24 }, { 14, 88, 114, 48 }, 28, 0, FX(2, 22, 20, 48), PAT(6) },
    { "ACID MODULAR",        { 0, 64, 58, 28,  52, 88, 32, 44 }, {  0, 72,  82, 22 }, 38, 1, FX(8, 10, 18, 26), PAT(1) },
    { "DRONE MATRIX",        { 2, 71, 74, 48,  68, 42, 98, 14 }, { 36, 98, 122, 84 }, 14, 0, FX(0, 36, 40, 86), PAT(5) },
    { "SHARP SYNC LEAD",     { 1, 78, 66, 74,  94, 46, 58, 40 }, {  0, 82, 112, 36 }, 26, 1, FX(6, 20, 28, 46), PAT(4) },
    { "S&H RANDOM ARP",      { 1, 76, 48, 36,  72, 62, 44, 68 }, {  0, 76,  92, 34 }, 30, 0, FX(0, 22, 34, 58), PAT(13) },
    { "VACTROL MARIMBA",     { 3, 79, 36, 44,  98, 18, 26, 22 }, {  0, 64,  18, 28 }, 20, 0, FX(0, 16, 24, 42), PAT(6) },
    { "SERGE WAVEFOLD",      { 2, 64,108, 32,  82, 38, 56, 36 }, {  2, 84, 104, 46 }, 24, 0, FX(4, 24, 30, 56), PAT(4) },
    { "MODULAR SUB BASS",    { 0, 40, 28, 18,  48, 54, 42, 18 }, {  0, 78, 108, 24 }, 32, 1, FX(6,  8,  0, 18), PAT(2) },
    { "CYBER PERCUSSION",    { 1, 88, 64, 92,  84, 66, 20, 52 }, {  0, 66,  12, 22 }, 32, 0, FX(8, 12, 26, 40), PAT(12) },
    { "GLASS HARMONICS",     { 3, 88, 20, 78, 112, 22, 76, 30 }, {  6, 92,  84, 70 }, 18, 0, FX(0, 32, 38, 76), PAT(7) },
    { "DUAL VCO PAD",        { 0, 65, 22, 14,  66, 32, 88, 22 }, { 32, 94, 118, 78 }, 16, 0, FX(0, 38, 34, 78), PAT(5) },
    { "METAL CHIME",         { 3, 81, 44, 96, 106, 24, 64, 24 }, {  0, 90,  22, 74 }, 20, 0, FX(0, 28, 38, 80), PAT(7) },
    { "BIO PULSE",           { 2, 74, 82, 48,  86, 44, 48, 62 }, {  0, 80,  96, 40 }, 24, 0, FX(2, 26, 32, 62), PAT(13) },
    { "LASER SWEEP",         { 0, 76, 72, 82,  92, 68, 34, 48 }, {  0, 76,  42, 32 }, 34, 1, FX(6, 18, 32, 52), PAT(13) },
    { "SUBHARMONIC DRONE",   { 2, 52, 42, 38,  58, 48, 96, 12 }, { 38, 96, 120, 82 }, 16, 0, FX(0, 34, 38, 84), PAT(5) },
    { "FORMANT MOD",         { 0, 71, 68, 30,  74, 82, 60, 34 }, {  4, 86, 108, 48 }, 24, 0, FX(2, 24, 30, 60), PAT(4) },
    { "PLUCK ECHO",          { 2, 76, 74, 28,  92, 28, 30, 32 }, {  0, 72,  24, 44 }, 26, 0, FX(0, 18, 44, 66), PAT(3) },
    { "TAPE WOBBLE LEAD",    { 0, 64, 26, 22,  82, 34, 70, 26 }, {  6, 86, 114, 52 }, 22, 1, FX(2, 30, 34, 62), PAT(4) },
    { "CHAOS FM",            { 3, 73, 88, 94,  84, 56, 52, 72 }, {  2, 84,  98, 48 }, 28, 0, FX(6, 22, 34, 62), PAT(13) },
    { "COSMIC SWARM",        { 1, 79, 76, 80,  78, 46, 92, 28 }, { 28, 94, 118, 78 }, 18, 0, FX(0, 38, 42, 84), PAT(5) },

    /* 24..39: East Coast Moog Modular (System 55 / IIIc / Model 15) */
    { "MOOG 55 BASS",        { 0, 40, 12,  0,  46, 48, 42, 20 }, {  0, 74, 106, 24 }, 44, 1, FX(8,  6,  0, 12), PAT(2) },
    { "SYSTEM 55 LEAD",      { 0, 64, 16,  0,  78, 42, 64, 32 }, {  4, 84, 112, 40 }, 30, 1, FX(6, 16, 28, 44), PAT(4) },
    { "CP3 OVERDRIVE SUB",   { 0, 40, 20,  0,  42, 58, 44, 18 }, {  0, 76, 110, 26 }, 42, 1, FX(10, 0,  0, 16), PAT(2) },
    { "CARLOS OBOE 914",     { 1, 64,  8,  0,  86, 28, 60, 34 }, { 14, 82, 110, 36 }, 22, 1, FX(0, 12, 18, 48), PAT(4) },
    { "CARLOS BRASS HORN",   { 0, 65, 10,  0,  72, 32, 74, 28 }, { 18, 86, 116, 46 }, 28, 0, FX(0, 18, 22, 56), PAT(6) },
    { "CARLOS HARPSICHORD",  { 0, 88, 12,  0,  96, 26, 34, 24 }, {  0, 68,  26, 32 }, 24, 0, FX(0, 10, 16, 40), PAT(3) },
    { "EMERSON LUCKY LEAD",  { 0, 64, 16,  0,  82, 46, 68, 36 }, {  2, 82, 114, 42 }, 32, 1, FX(8, 20, 30, 48), PAT(4) },
    { "EMERSON TARKUS SYNC", { 0, 78, 18,  0,  88, 52, 58, 34 }, {  0, 80, 110, 34 }, 36, 1, FX(10, 16, 28, 42), PAT(4) },
    { "BERLIN 960 SEQ",      { 0, 64, 12,  0,  62, 56, 46, 40 }, {  0, 76,  92, 32 }, 34, 1, FX(4, 18, 48, 62), PAT(13) },
    { "SCHULZE DRONE 55",    { 0, 65, 14,  0,  58, 44, 96, 16 }, { 36, 98, 122, 86 }, 18, 0, FX(2, 30, 52, 86), PAT(5) },
    { "PLANTASIA WARM PAD",  { 0, 64,  8,  0,  64, 30, 86, 20 }, { 26, 92, 118, 72 }, 18, 0, FX(0, 34, 28, 68), PAT(5) },
    { "MODEL 15 PLUCK",      { 0, 64, 14,  0,  76, 44, 32, 26 }, {  0, 68,  34, 28 }, 38, 0, FX(4, 14, 26, 44), PAT(3) },
    { "904C COUPLED STRINGS",{ 0, 65, 10, 88,  92, 46, 84, 24 }, { 28, 92, 116, 68 }, 20, 0, FX(0, 36, 30, 74), PAT(5) },
    { "921B INHARMONIC BELL",{ 3, 83, 18, 56,  92, 38, 74, 22 }, {  0, 90,  28, 76 }, 22, 0, FX(0, 26, 40, 78), PAT(7) },
    { "1630 BODE SCI-FI",    { 1, 74, 22, 74,  76, 64, 52, 56 }, {  2, 84,  96, 52 }, 28, 0, FX(2, 22, 46, 70), PAT(13) },
    { "MODULAR 960 POLY",    { 0, 76, 12,  0,  72, 42, 62, 36 }, {  4, 82, 102, 44 }, 26, 0, FX(0, 24, 36, 58), PAT(13) },

    /* 40..51: Modern & Frontier Eurorack 2026 */
    { "TZFM CRYSTAL BELL",   { 3, 88, 54, 82, 108, 16, 76, 24 }, {  0, 92,  32, 78 }, 18, 0, FX(0, 28, 42, 80), PAT(7) },
    { "RUBICON COMPLEX LEAD",{ 2, 76, 86, 68,  88, 44, 62, 34 }, {  2, 84, 112, 42 }, 28, 1, FX(6, 20, 32, 50), PAT(4) },
    { "RUNGLER BENJOLIN",    { 1, 72, 48, 66,  74, 68, 56, 52 }, {  4, 86, 102, 48 }, 28, 0, FX(6, 18, 38, 64), PAT(13) },
    { "TURING PENTA MELODY", { 0, 71, 20,  0,  76, 48, 46, 38 }, {  0, 76,  92, 38 }, 28, 0, FX(0, 24, 42, 64), PAT(13) },
    { "MATHS CYCLING PLUCK", { 2, 71, 78, 36,  94, 24, 38, 42 }, {  0, 72,  46, 38 }, 24, 0, FX(2, 22, 36, 58), PAT(3) },
    { "SLEW GLIDE DRONE",    { 0, 64, 18,  0,  62, 46, 94, 18 }, { 32, 96, 120, 80 }, 18, 0, FX(0, 36, 46, 82), PAT(5) },
    { "POLYMATHS CHORD PAD", { 0, 71, 24, 16,  68, 36, 88, 22 }, { 28, 94, 118, 76 }, 20, 0, FX(0, 38, 38, 78), PAT(5) },
    { "SUBHARMONICON CHORD", { 0, 48, 16,  0,  66, 48, 62, 28 }, {  4, 86, 108, 48 }, 26, 0, FX(4, 24, 34, 60), PAT(6) },
    { "COLD MAC LOGIC GRIT", { 0, 71, 34, 62,  78, 54, 48, 36 }, {  0, 80,  96, 34 }, 34, 1, FX(8, 14, 26, 42), PAT(4) },
    { "QPAS STEREO PING",    { 3, 76, 16, 48,  68, 96, 44, 46 }, {  0, 80,  86, 52 }, 22, 0, FX(0, 22, 46, 74), PAT(13) },
    { "MORPH A-B MODULAR",   { 0, 71, 76, 44,  68, 52, 62, 32 }, {  4, 86, 108, 48 }, 28, 0, FX(4, 22, 36, 62), PAT(4) },
    { "HYBRID EAST WEST",    { 2, 76, 78, 48,  78, 46, 56, 36 }, {  2, 82, 102, 46 }, 26, 0, FX(2, 24, 38, 64), PAT(4) },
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
