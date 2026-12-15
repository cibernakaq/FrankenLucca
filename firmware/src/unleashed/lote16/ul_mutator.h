/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Lote 16 / Lote 3 (T3-B): Configurable Smart Mutator Engine:
 *   - Legacy 6-section API preserved (ALL, OSC, FLT, ENV, MOD, FX)
 *   - 8-Group combinable bitmask (UL_MG_OSC..UL_MG_SPACE)
 *   - Per-track intensity (5..100%) & musical guardrails (KEEP_PLAYABLE, LOCK_PITCH, LOCK_FX)
 *   - 4-step LIFO Undo ring + A/B Compare + Revert to origin
 *   - ED_CRV op 91 7-bit SysEx handler (GET, SET, MUTATE_NOW, UNDO, AB_TOGGLE, REVERT_ORIG)
 */
#ifndef UL_MUTATOR_H
#define UL_MUTATOR_H

#include <stdint.h>

enum {
    UL_MUT_ALL = 0,
    UL_MUT_OSC = 1,
    UL_MUT_FLT = 2,
    UL_MUT_ENV = 3,
    UL_MUT_MOD = 4,
    UL_MUT_FX  = 5,
    UL_MUT_SECT_N = 6
};

static const char *const UL_MUT_NAMES[UL_MUT_SECT_N] = {
    "ALL", "OSC", "FLT", "ENV", "MOD", "FX"
};

/* 8-Group combinable bitmask */
enum {
    UL_MG_OSC   = (1u << 0), /* OSC / TIMBRE: P_E0..P_E3, P_DETUNE, P_SPRD, sub osc */
    UL_MG_FLT   = (1u << 1), /* FILTER: cutoff, res, P_FTYPE, P_ED_FLT, f2_* */
    UL_MG_ENV   = (1u << 2), /* ENVELOPES: P_ATK/DEC/SUS/REL, P_ED_*, sk->eg2_*, ul_mseg_cfg */
    UL_MG_MOD   = (1u << 3), /* LFO / MOD: P_LRATE, P_LD_*, M1..M4, lfo2_cfg, ul_smat */
    UL_MG_FX    = (1u << 4), /* FX: P_DIST, P_CHOR, P_DLY, P_REV, P_ITYPE..P_IMIX, ins2, ins3 */
    UL_MG_ARP   = (1u << 5), /* ARP / SEQ: safe oct/gate/euclid/swing, ul_arp_cfg */
    UL_MG_DEEP  = (1u << 6), /* ENGINE_DEEP: ul_h8_cfg ops, ul_ext.duell, ul_ar_cfg fold */
    UL_MG_SPACE = (1u << 7)  /* SPACE / STEREO: P_PAN, P_SPRD, P_REV, P_CHOR, ul_xyz_cfg */
};

#define UL_MG_DEFAULT 0x1Fu  /* OSC | FLT | ENV | MOD | FX */
#define UL_MG_ALL     0xFFu

/* Musical guardrails */
enum {
    UL_MGUARD_PLAYABLE = (1u << 0), /* KEEP_PLAYABLE: atk<=88, body, cut>=28, level>=80, safe res/FX */
    UL_MGUARD_PITCH    = (1u << 1), /* LOCK_PITCH: never mutate pitch/transpose/coarse/fine/detune/op ratios/arp oct */
    UL_MGUARD_FX       = (1u << 2)  /* LOCK_FX: never mutate FX sends, insert FX, or stereo reverb/delay */
};

#define UL_MUT_INTENSITY_MIN 5u
#define UL_MUT_INTENSITY_MAX 100u
#define UL_MUT_INTENSITY_DEF 35u
#define UL_MUT_UNDO_CAP      4u

/* Genopatch Evolver target modes (ED_CRV op 91 sub 6) */
enum {
    UL_GENO_LIVE     = 0, /* Live / Sidechain Audio-In (ul_ain_ring) */
    UL_GENO_ABYSSAL  = 1, /* Dark sub-weight, slow attack, rich inharmonicity */
    UL_GENO_VISCOUS  = 2, /* High FM/shape index, wet resonant formant, chaotic ratios */
    UL_GENO_GLASS    = 3, /* Bright crystalline harmonics, sharp percussive/bell env */
    UL_GENO_BIOGROWL = 4, /* Mid-low formant growl, resonant filter, subharmonic roughness */
    UL_GENO_MODE_N   = 5
};

typedef struct {
    uint8_t group_mask;     /* UL_MG_* bitmask (default 0x1Fu) */
    uint8_t intensity_pct;  /* 5..100% (default 35) */
    uint8_t guard_flags;    /* UL_MGUARD_* bitmask (default UL_MGUARD_PLAYABLE) */
    uint8_t inited;         /* 0 => lazy init to defaults */
} ul_mut_cfg_t;

static ul_mut_cfg_t ul_mut_cfg[NTRK] __attribute__((section(".pool")));

static uint8_t ul_mut_sect;      /* active Mutator section (0..5) */
static uint8_t ul_mut_last_sect; /* last mutated section for UI badge */
static uint32_t ul_mut_count;    /* total mutations applied this session */

static int      ul_mut_undo_avail(uint32_t ti);
static uint32_t ul_mut_undo_count(uint32_t ti);
static void     ul_mut_snapshot(uint32_t ti);
static int      ul_mut_undo(void);
static int      ul_mut_undo_trk(uint32_t ti);
static int      ul_mut_ab_toggle(uint32_t ti);
static int      ul_mut_ab_active(uint32_t ti);
static int      ul_mut_orig_avail(uint32_t ti);
static int      ul_mut_revert_orig(uint32_t ti);
static void     ul_mut_step_sect(int32_t dir);
static void     ul_mut_set_cfg(uint32_t ti, uint8_t mask, uint8_t intensity_pct, uint8_t guard_flags);
static void     ul_mut_apply(track_t *t, int16_t *dst, const int16_t *ref, uint32_t sect, uint32_t amt_127, int wild);
static void     ul_mut_apply_masked(uint32_t ti);
static void     ul_mut_genopatch(uint32_t ti, uint8_t target_mode, uint8_t atonality_pct, uint8_t branch);
static int      ul_mut_crv_handle(const uint8_t *a, uint32_t n, void (*emit_b)(uint8_t));

#endif /* UL_MUTATOR_H */
