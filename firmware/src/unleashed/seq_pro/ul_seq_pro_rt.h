/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.35 Sidecar Sequencer Runtime State, Play Source Arbiter & 7 Frontier Modules.
 * Keeps sizeof(track_t) untouched (strict % 16 == 0 MCU invariant).
 * Pure portable C11, zero heap, zero locks.
 */
#ifndef UL_SEQ_PRO_RT_H
#define UL_SEQ_PRO_RT_H

#include <stdint.h>

enum {
    UL_SEQ_ARB_STEP     = 1u << 0,
    UL_SEQ_ARB_CAPTURE  = 1u << 1,
    UL_SEQ_ARB_LMID     = 1u << 2,
    UL_SEQ_ARB_ARP      = 1u << 3,
    UL_SEQ_ARB_LAYERMIX = 1u << 4,
    UL_SEQ_ARB_DEFAULT  = (UL_SEQ_ARB_STEP | UL_SEQ_ARB_CAPTURE | UL_SEQ_ARB_LMID | UL_SEQ_ARB_ARP | UL_SEQ_ARB_LAYERMIX)
};

typedef struct {
    uint32_t rat_origin;   /* Actual nudged onset (q8 samples into step) for seq_ratchet() */
    uint8_t  seq_wrapped;  /* 1 on the block a track completes one full loop in ANY direction */
    uint8_t  half_acc;     /* Fractional LSB accumulator for qgp.half_on */
    uint8_t  trk_mute_req; /* Reserved for op 99 sub 6 atomic toggle */
    uint8_t  rsv;
    uint32_t seq_off_bak;  /* Preserved note-off remaining while paused */
} ul_seq_pro_rt_t;

static ul_seq_pro_rt_t ul_seq_rt[8];
static uint16_t ul_smod_next_ovr[8] = {
    0xFFFFu, 0xFFFFu, 0xFFFFu, 0xFFFFu, 0xFFFFu, 0xFFFFu, 0xFFFFu, 0xFFFFu
};
static uint8_t ul_seq_arb_mask = UL_SEQ_ARB_DEFAULT;
static uint8_t ul_seq_link_lmid = 1u; /* 1: global Pause/Stop also pauses/stops Linear MIDI */

#include "ul_step_mod.h"
#include "ul_chord_cond.h"
#include "ul_canon.h"
#include "ul_polyrhythm.h"
#include "ul_step_mpe.h"
#include "ul_flpat.h"
#include "ul_ai_seq.h"
#include "ul_symbolic_groove.h"
#include "ul_aksak.h"
#include "../ul_auto_vm.h"
#include "../ul_auto_vm.c"

static inline void ul_seq_rt_reset_all(void)
{
    uint32_t i;
    for (i = 0u; i < 8u; i++) {
        ul_seq_rt[i].rat_origin = 0u;
        ul_seq_rt[i].seq_wrapped = 0u;
        ul_seq_rt[i].half_acc = 0u;
        ul_seq_rt[i].trk_mute_req = 0u;
        ul_seq_rt[i].rsv = 0u;
        ul_seq_rt[i].seq_off_bak = 0u;
        ul_smod_next_ovr[i] = 0xFFFFu;
        ul_poly_clk[i].acc = 0u;
    }
}

static inline void ul_seq_pro_reset_all(void)
{
    ul_seq_rt_reset_all();
    ul_smod_reset();
    ul_ccond_reset();
    ul_canon_reset();
    ul_poly_reset();
    ul_smpe_reset();
    ul_groove_feel_reset();
    ul_aksak_reset();
}

#endif /* UL_SEQ_PRO_RT_H */
