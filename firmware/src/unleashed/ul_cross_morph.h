/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.31 CROSS-MORPH — Real-time Same-Engine & Cross-Engine Morphing (Track A <-> Track B)
 * Zero heap, zero locks, pure portable C11 float32.
 * Modes:
 *   0 EQ-POWER  : Constant-power sin/cos crossfade (zero dip, universal fallback)
 *   1 SPEC-BAND : 4-band Linkwitz-Riley staggered spectral handoff (lows/mids/presence/air)
 *   2 WASSER-OT : 16-band Bark-spaced energy-CDF optimal-transport spectral morph
 *   3 CROSS-VOC : 12-band dual envelope cross-vocoder (body A <-> timbre B)
 * Trajectories:
 *   0 MANUAL    : Direct position (0..127) slewed smoothly
 *   1 PING-PONG : Continuous triangle LFO A -> B -> A
 *   2 SINE      : Continuous raised-cosine LFO A <-> B
 *   3 NOTE_ABA  : One-shot per-note envelope A -> B -> A
 */
#ifndef UNLEASHED_UL_CROSS_MORPH_H
#define UNLEASHED_UL_CROSS_MORPH_H

#include <stdint.h>

#define UL_XM_MODE_EQPOWER   0u
#define UL_XM_MODE_SPECBAND  1u
#define UL_XM_MODE_WASSEROT  2u
#define UL_XM_MODE_CROSSVOC  3u
#define UL_XM_N_MODES        4u

#define UL_XM_TRAJ_MANUAL    0u
#define UL_XM_TRAJ_PINGPONG  1u
#define UL_XM_TRAJ_SINE      2u
#define UL_XM_TRAJ_NOTE_ABA  3u
#define UL_XM_N_TRAJ         4u

#define UL_XM_N_BARK         16u
#define UL_XM_N_VOC          12u

typedef struct {
    uint8_t enabled;
    uint8_t trk_a;        /* 0..NTRK-1 */
    uint8_t trk_b;        /* 0..NTRK-1 */
    uint8_t mode;         /* UL_XM_MODE_* */
    uint8_t traj;         /* UL_XM_TRAJ_* */
    uint8_t midi_mirror;  /* 1 = mirror Track A notes onto Track B */
    uint8_t pos_u8;       /* 0..127 manual target */
    uint8_t rate_u8;      /* 0..127 LFO / note-ABA speed */
    uint8_t depth_u8;     /* 0..127 morph depth (0=stay A, 127=full A<->B) */
    uint8_t rsv[3];

    /* Runtime RT state (single-threaded post-mix_part coordinator) */
    float   cur_pos;      /* 0..1 smoothed active morph coordinate */
    float   osc_ph;       /* 0..1 LFO phase */
    float   note_ph;      /* 0..1 NOTE A->B->A phase */
    uint8_t note_active;
    uint8_t in_mirror;    /* recursion guard for MIDI mirroring */
    uint8_t rsv2[2];

    /* SPEC-BAND: 3 staggered 1-pole+2-pole crossover states per channel (A & B, L & R) */
    float   sb_lp1[2][2][3]; /* [src A/B][ch L/R][xover 0..2] */
    float   sb_lp2[2][2][3];

    /* WASSER-OT: 16-band SVF states + envelope followers for A & B (mono analysis, stereo gain) */
    float   ot_bp1[2][UL_XM_N_BARK];
    float   ot_lp1[2][UL_XM_N_BARK];
    float   ot_env[2][UL_XM_N_BARK];
    float   ot_g_l[2][UL_XM_N_BARK];
    float   ot_g_r[2][UL_XM_N_BARK];
    float   ot_bp_s[2][2][UL_XM_N_BARK]; /* [src][ch][band] */
    float   ot_lp_s[2][2][UL_XM_N_BARK];

    /* CROSS-VOC: 12-band envelope follower + carrier/modulator filters */
    float   vc_bp[2][2][UL_XM_N_VOC];
    float   vc_lp[2][2][UL_XM_N_VOC];
    float   vc_env[2][UL_XM_N_VOC];
    float   vc_gain[UL_XM_N_VOC];
} ul_xmorph_t;

static ul_xmorph_t ul_xmorph __attribute__((section(".pool")));

static inline void ul_xmorph_init_defaults(void)
{
    if (ul_xmorph.depth_u8 == 0u && ul_xmorph.rate_u8 == 0u && ul_xmorph.trk_a == 0u && ul_xmorph.trk_b == 0u) {
        ul_xmorph.trk_a = 0u;
        ul_xmorph.trk_b = 1u;
        ul_xmorph.mode = UL_XM_MODE_EQPOWER;
        ul_xmorph.traj = UL_XM_TRAJ_MANUAL;
        ul_xmorph.midi_mirror = 1u;
        ul_xmorph.pos_u8 = 0u;
        ul_xmorph.rate_u8 = 44u;
        ul_xmorph.depth_u8 = 127u;
    }
}

static inline void ul_xmorph_note_on_trigger(uint32_t ti)
{
    if (!ul_xmorph.enabled || ti != ul_xmorph.trk_a) return;
    ul_xmorph.note_ph = 0.0f;
    ul_xmorph.note_active = 1u;
}

#endif /* UNLEASHED_UL_CROSS_MORPH_H */
