/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * #88 MODULAR-X (v5.27): Semi-modular patchbay state persisted via .f12 TLV "MODX"
 * (NEVER modifies sizeof(track_t) or sizeof(ul_proj_ext_t)). */
#ifndef UNLEASHED_UL_MODX_STATE_H
#define UNLEASHED_UL_MODX_STATE_H

#include <stdint.h>
#include <string.h>

#define MODX_MAX_CORDS 16u
#define MODX_N_PRESETS 24u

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
    MODX_DST_N
};

typedef struct {
    uint8_t src;     /* MODX_SRC_* (0 = unused) */
    uint8_t dst;     /* MODX_DST_* (0 = unused) */
    int8_t  amt;     /* -100..+100 patch attenuation/inversion */
    uint8_t flags;   /* bit 0: active */
} ul_modx_cord_t;

typedef struct {
    ul_modx_cord_t cords[MODX_MAX_CORDS];
    uint8_t        n_cords;
    uint8_t        last_preset;
    uint8_t        active;
    uint8_t        vco1_oct;   /* 0..4, 2 = 0 oct */
    uint8_t        vco2_oct;   /* 0..4, 2 = 0 oct */
    uint8_t        vco3_oct;   /* 0..4, 1 = -1 oct */
    uint8_t        svf_mode;   /* 0=LP, 1=BP, 2=HP */
    uint8_t        sh_rate;    /* 0..127 */
    uint8_t        lfo2_rate;  /* 0..127 */
    uint8_t        env2_dec;   /* 0..127 */
    uint8_t        rsv[6];
} ul_modx_cfg_t;

static ul_modx_cfg_t ul_modx_cfg[NTRK] __attribute__((section(".pool")));

static void ul_modx_apply_preset(uint32_t ti, uint32_t pi);
static void ul_modx_clear_cords(uint32_t ti);
static void ul_modx_set_cord(uint32_t ti, uint32_t slot, uint8_t src, uint8_t dst, int8_t amt);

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
