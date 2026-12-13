/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Engine #52 VOX PRO v2 (T2-A) — Realistic Singing + Polyphonic SATB Choir State & ED_CRV Op 89 ABI:
 *   - 5 Vocal Registers (AUTO, CHEST, MIXED, HEAD, FALSETTO, FRY / GUTTURAL)
 *   - 7 Consonant Onset Articulations (NONE, M/N, L, S/SH, P/T/K, B/D/G, H)
 *   - 7 Diphthong Trajectories (OFF, AI, EI, OI, AU, OU, IA, UA)
 *   - Expressive Onset & Release Melismas (SCOOP, GRACE_UP, GRACE_DN, TURN / FALL_OFF, TRAILING_VIB, FLIP_UP)
 *   - AUTO-SATB & SATB+OCT Choral Stage Assignment + Physiological Humanize & Vibrato Envelope
 *   - Zero-init safe defaults in .pool */
#ifndef UNLEASHED_UL_VOXPRO_STATE_H
#define UNLEASHED_UL_VOXPRO_STATE_H

#include <stdint.h>

#define VXP2_ED_CRV_OP 89u

enum {
    VXP2_REG_AUTO     = 0,
    VXP2_REG_CHEST    = 1,
    VXP2_REG_MIXED    = 2,
    VXP2_REG_HEAD     = 3,
    VXP2_REG_FALSETTO = 4,
    VXP2_REG_FRY      = 5,
    VXP2_REG_N        = 6
};

enum {
    VXP2_ARTIC_NONE     = 0,
    VXP2_ARTIC_NASAL    = 1, /* M / N nasal murmur + F2/F3 locus glide */
    VXP2_ARTIC_LIQUID   = 2, /* L lateral approximant + F2/F3 locus glide */
    VXP2_ARTIC_SIB      = 3, /* S / SH sibilant frication + VOT */
    VXP2_ARTIC_UNV_PLOS = 4, /* P / T / K unvoiced plosive burst + VOT */
    VXP2_ARTIC_VOI_PLOS = 5, /* B / D / G voiced stop voice-bar + burst */
    VXP2_ARTIC_BREATHY  = 6, /* H glottal aspiration onset */
    VXP2_ARTIC_N        = 7
};

enum {
    VXP2_DIPH_OFF = 0,
    VXP2_DIPH_AI  = 1, /* AA -> IY */
    VXP2_DIPH_EI  = 2, /* EH -> IY */
    VXP2_DIPH_OI  = 3, /* OH -> IY */
    VXP2_DIPH_AU  = 4, /* AA -> OO */
    VXP2_DIPH_OU  = 5, /* OH -> OO */
    VXP2_DIPH_IA  = 6, /* IY -> AA */
    VXP2_DIPH_UA  = 7, /* OO -> AA */
    VXP2_DIPH_N   = 8
};

enum {
    VXP2_MEL_IN_OFF      = 0,
    VXP2_MEL_IN_SCOOP    = 1,
    VXP2_MEL_IN_GRACE_UP = 2,
    VXP2_MEL_IN_GRACE_DN = 3,
    VXP2_MEL_IN_TURN     = 4,
    VXP2_MEL_IN_N        = 5
};

enum {
    VXP2_MEL_OUT_OFF          = 0,
    VXP2_MEL_OUT_FALL_OFF     = 1,
    VXP2_MEL_OUT_TRAILING_VIB = 2,
    VXP2_MEL_OUT_FLIP_UP      = 3,
    VXP2_MEL_OUT_N            = 4
};

enum {
    VXP2_POLY_SOLO     = 0, /* UNISON / SOLO */
    VXP2_POLY_SATB     = 1, /* AUTO-SATB: Bass <52, Tenor 52..62, Alto 63..71, Soprano >71 */
    VXP2_POLY_SATB_OCT = 2, /* SATB+OCT choral doubling */
    VXP2_POLY_N        = 3
};

enum {
    VXP2_F_REG_MODE     = 0,
    VXP2_F_ARTIC_TYPE   = 1,
    VXP2_F_DIPHTHONG_ID = 2,
    VXP2_F_MELISMA_IN   = 3,
    VXP2_F_MELISMA_OUT  = 4,
    VXP2_F_MELISMA_AMT  = 5,
    VXP2_F_POLY_MODE    = 6,
    VXP2_F_STAGE_PAN    = 7,
    VXP2_F_VIB_DELAY    = 8,
    VXP2_F_VIB_RATE     = 9,
    VXP2_F_VIB_DEPTH    = 10,
    VXP2_F_HUMANIZE     = 11,
    VXP2_CFG_FIELDS     = 12
};

typedef struct {
    uint8_t reg_mode;     /* VXP2_REG_* */
    uint8_t artic_type;   /* VXP2_ARTIC_* */
    uint8_t diphthong_id; /* VXP2_DIPH_* */
    uint8_t melisma_in;   /* VXP2_MEL_IN_* */
    uint8_t melisma_out;  /* VXP2_MEL_OUT_* */
    uint8_t melisma_amt;  /* 0..127 */
    uint8_t poly_mode;    /* VXP2_POLY_* */
    uint8_t stage_pan;    /* 0..127 stereo stage width */
    uint8_t vib_delay;    /* 0..127 onset vibrato ramp delay */
    uint8_t vib_rate;     /* 0..127 */
    uint8_t vib_depth;    /* 0..127 */
    uint8_t humanize;     /* 0..127 physiological per-voice decorrelation */
} ul_vxp2_cfg_t;

static ul_vxp2_cfg_t ul_vxp2_cfg[NTRK] __attribute__((section(".pool")));
static uint8_t       ul_vxp2_preset_sync[NTRK] __attribute__((section(".pool"))); /* 0=unsynced, else pi+1 */

static void vxp2_apply_preset(uint32_t ti, uint32_t pi);
static int  voxpro_crv_handle(const uint8_t *a, uint32_t n, void (*emit_b)(uint8_t));

#endif /* UNLEASHED_UL_VOXPRO_STATE_H */
