/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * #88 MODULAR-X (v5.30 Definitive): Hybrid 1968 Moog 900 -> 2026 Frontier Eurorack
 * Semi-modular patchbay state persisted via .f12 TLV "MODX"
 * (NEVER modifies sizeof(ul_modx_cfg_t) = 80 B, sizeof(track_t), or sizeof(ul_proj_ext_t)). */
#ifndef UNLEASHED_UL_MODX_STATE_H
#define UNLEASHED_UL_MODX_STATE_H

#include <stdint.h>
#include <string.h>

#define MODX_MAX_CORDS 16u
#define MODX_N_PRESETS 52u

enum {
    MODX_SRC_OFF = 0,
    MODX_SRC_VCO1,
    MODX_SRC_VCO2,
    MODX_SRC_VCO3,
    MODX_SRC_NOISE,
    MODX_SRC_FOLD,
    MODX_SRC_RING,
    MODX_SRC_SH,
    MODX_SRC_SVF,
    MODX_SRC_LPG,
    MODX_SRC_ENV1,
    MODX_SRC_ENV2,
    MODX_SRC_LFO1,
    MODX_SRC_LFO2,
    /* v5.30 additions (append-only, 0..13 preserved) */
    MODX_SRC_S960,     /* 14: Moog 960 8-step CV sequencer (keyboard transposed + SKIP) */
    MODX_SRC_RUNG,     /* 15: Hordijk Rungler / Turing Machine 8-bit shift register CV */
    MODX_SRC_N
};

enum {
    MODX_DST_OFF = 0,
    MODX_DST_VCO1_FM,
    MODX_DST_VCO2_FM,
    MODX_DST_VCO3_FM,
    MODX_DST_FOLD_IN,
    MODX_DST_FOLD_AMT,
    MODX_DST_RING_A,
    MODX_DST_RING_B,
    MODX_DST_SVF_IN,
    MODX_DST_SVF_CUT,
    MODX_DST_LPG_IN,
    MODX_DST_LPG_STRK,
    MODX_DST_VCA_IN,
    MODX_DST_VCA_CV,
    /* v5.30 additions (append-only, 0..13 preserved) */
    MODX_DST_FBW,      /* 14: 904C Coupled Bandwidth / CP3 Drive CV */
    MODX_DST_SLIN,     /* 15: Maths/DUSG SLOPE / Slew Limiter input */
    MODX_DST_N
};

/* svf_mode packed bitfields (legacy 0..2 unchanged):
 *   bits 0..2: filter mode (0=SVF-LP, 1=SVF-BP, 2=SVF-HP, 3=904A-LAD, 4=904C-BP, 5=904C-NT)
 *   bits 3..5: analog logic mode on RING block (0=RING, 1=MIN, 2=MAX, 3=XOR, 4=XFADE)
 *   bit  6:    filter ping (Serge/QPAS trigger impulse)
 *   bit  7:    VCO1 -> VCO2 PolyBLEP hard sync */
enum {
    MODX_FLT_SVF_LP  = 0u,
    MODX_FLT_SVF_BP  = 1u,
    MODX_FLT_SVF_HP  = 2u,
    MODX_FLT_904A    = 3u,
    MODX_FLT_904C_BP = 4u,
    MODX_FLT_904C_NT = 5u,
    MODX_FLT_N       = 6u
};

enum {
    MODX_LOG_RING  = 0u,
    MODX_LOG_MIN   = 1u,
    MODX_LOG_MAX   = 2u,
    MODX_LOG_XOR   = 3u,
    MODX_LOG_XFADE = 4u,
    MODX_LOG_N     = 5u
};

/* cord flags: bit 0 = active, bits 1..2 = scene morph (0=AB always, 1=A MW=0, 2=B MW=127) */
enum {
    MODX_SCENE_AB = 0u,
    MODX_SCENE_A  = 1u,
    MODX_SCENE_B  = 2u
};

/* vco_cfg bitfields:
 *   bits 0..2: vco2_wave (0=SAW, 1=SQR, 2=TRI, 3=SIN, 4=LINK+1 legacy)
 *   bits 3..4: vco3_wave (0=SAW, 1=SQR, 2=TRI, 3=SIN)
 *   bits 5..6: vco3_mode (0=KEY, 1=921B-FREE, 2=921B-LFO, 3=SUBH-DIV)
 *   bit  7:    tzfm_en (true thru-zero linear FM) */
#define MODX_VCO_CFG_PACK(v2w, v3w, v3m, tzfm) \
    ((uint8_t)(((v2w) & 7u) | (((v3w) & 3u) << 3) | (((v3m) & 3u) << 5) | (((tzfm) & 1u) << 7)))

/* slope_cfg bitfields (Maths/DUSG upgrade for ENV2 + 8-scale CV quantizer):
 *   bits 0..1: env2_mode (0=DEC, 1=AR, 2=CYCLE, 3=SLEW)
 *   bits 2..4: env2_rise (0..7)
 *   bits 5..7: quant_scale (0=OFF, 1=CHR, 2=PENTA, 3=MIN, 4=MAJ, 5=DOR, 6=5TH, 7=OCT) */
#define MODX_SLOPE_CFG_PACK(mode, rise, quant) \
    ((uint8_t)(((mode) & 3u) | (((rise) & 7u) << 2) | (((quant) & 7u) << 5)))

/* rung_cfg bitfields (Hordijk Rungler / Turing Machine + stereo QPAS/poly-drift):
 *   bits 0..3: chaos/prob (0=locked Turing, 1..14=prob flip, 15=XOR Rungler)
 *   bits 4..5: clk_src (0=VCO2, 1=LFO2, 2=BPM, 3=VCO3)
 *   bits 6..7: stereo_drift (0=OFF, 1=DRIFT, 2=QPAS, 3=WIDE) */
#define MODX_RUNG_CFG_PACK(chaos, clk, st) \
    ((uint8_t)(((chaos) & 15u) | (((clk) & 3u) << 4) | (((st) & 3u) << 6)))

/* seq960_cfg bitfields (Moog 960 8-step CV sequencer):
 *   bits 0..2: len - 1 (0..7 -> 1..8 steps)
 *   bits 3..5: pattern (0..7)
 *   bit  6:    key_transp (1=keyboard transpose ON)
 *   bit  7:    clk_drift (1=organic LFO clock drift) */
#define MODX_S960_CFG_PACK(len1_8, pat, transp, drift) \
    ((uint8_t)((((len1_8) ? ((len1_8) - 1u) : 0u) & 7u) | (((pat) & 7u) << 3) | (((transp) & 1u) << 6) | (((drift) & 1u) << 7)))

#define MODX_SVF_PACK(flt, log, ping, sync) \
    ((uint8_t)(((flt) & 7u) | (((log) & 7u) << 3) | (((ping) & 1u) << 6) | (((sync) & 1u) << 7)))

typedef struct {
    uint8_t src;     /* MODX_SRC_* (0 = unused) */
    uint8_t dst;     /* MODX_DST_* (0 = unused) */
    int8_t  amt;     /* -100..+100 patch attenuation/inversion */
    uint8_t flags;   /* bit 0: active, bits 1..2: scene (0=AB, 1=A, 2=B) */
} ul_modx_cord_t;

typedef struct {
    ul_modx_cord_t cords[MODX_MAX_CORDS];
    uint8_t        n_cords;
    uint8_t        last_preset;
    uint8_t        active;
    uint8_t        vco1_oct;     /* 0..4, 2 = 0 oct */
    uint8_t        vco2_oct;     /* 0..4, 2 = 0 oct */
    uint8_t        vco3_oct;     /* 0..4, 1 = -1 oct (or divider/freq index in FREE/SUBH modes) */
    uint8_t        svf_mode;     /* packed: flt(0..2) | logic(3..5) | ping(6) | sync(7) */
    uint8_t        sh_rate;      /* 0..127 */
    uint8_t        lfo2_rate;    /* 0..127 */
    uint8_t        env2_dec;     /* 0..127 */
    /* v5.30: replaces rsv[6], preserving exact sizeof(ul_modx_cfg_t) = 80 B */
    uint8_t        cp3_drive;    /* bits 0..6: CP3 BJT overdrive 0..127, bit 7: asym wavefold */
    uint8_t        vco_cfg;      /* MODX_VCO_CFG_PACK(v2w, v3w, v3m, tzfm) */
    uint8_t        slope_cfg;    /* MODX_SLOPE_CFG_PACK(mode, rise, quant) */
    uint8_t        rung_cfg;     /* MODX_RUNG_CFG_PACK(chaos, clk, st) */
    uint8_t        seq960_cfg;   /* MODX_S960_CFG_PACK(len, pat, transp, drift) */
    uint8_t        seq960_skip;  /* 8-bit step SKIP mask (bit k=1 skips step k) */
} ul_modx_cfg_t;

_Static_assert(sizeof(ul_modx_cfg_t) == 80u, "ul_modx_cfg_t must remain 80 bytes for .f12 compat");

static ul_modx_cfg_t ul_modx_cfg[NTRK] __attribute__((section(".pool")));

static void ul_modx_apply_preset(uint32_t ti, uint32_t pi);
static void ul_modx_clear_cords(uint32_t ti);
static void ul_modx_set_cord_ex(uint32_t ti, uint32_t slot, uint8_t src, uint8_t dst, int8_t amt, uint8_t scene);
static void ul_modx_set_cord(uint32_t ti, uint32_t slot, uint8_t src, uint8_t dst, int8_t amt);
static void ul_modx_mutate(uint32_t ti, uint32_t seed);

static inline void ul_modx_cfg_ensure_init(uint32_t ti)
{
    uint32_t idx = ti % NTRK;
    if (!ul_modx_cfg[idx].active)
        ul_modx_apply_preset(idx, 0u);
}

static inline void ul_modx_reset_all(void)
{
    memset(ul_modx_cfg, 0, sizeof ul_modx_cfg);
}

#endif /* UNLEASHED_UL_MODX_STATE_H */
