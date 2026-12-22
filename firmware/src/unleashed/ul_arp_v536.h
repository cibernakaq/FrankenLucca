/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.36 Flagship ARP Pro Sidecar (ul_arp_v536.h):
 *   - Held-key velocity retention (held_vel[16]) + Velocity Contour (6 modes)
 *   - Clock/Beat/Bar Sync start (KEY/BEAT/BAR) + Legato Gate >100%
 *   - Extended Rate (dotted 1/4D, 1/8D, 1/16D, 1/64) + Octave Styles (UP/DN/BI/BOUNCE)
 *   - Variable Euclidean N=1..32 + Rotation 0..31
 *   - Dedicated 16-Step ARP Rhythm Lane (gate/accent/tie/oct/ratch)
 *   - 32-step polyphonic ARP -> STEP capture buffer preserving rests, ties, slides & 4-voice chords
 *   - 100% portable C11, zero heap, zero locks, zero track_t ABI change.
 */
#ifndef UNLEASHED_UL_ARP_V536_H
#define UNLEASHED_UL_ARP_V536_H

#include <stdint.h>

#ifndef UL_ARP536_NTRK
#define UL_ARP536_NTRK 8u
#endif

enum {
    UL_AVEL_PLAYED  = 0u,
    UL_AVEL_FLAT    = 1u,
    UL_AVEL_CRESC   = 2u,
    UL_AVEL_DECRESC = 3u,
    UL_AVEL_ACCENT4 = 4u,
    UL_AVEL_HUMAN   = 5u
};

enum {
    UL_ASYNC_KEY  = 0u,
    UL_ASYNC_BEAT = 1u,
    UL_ASYNC_BAR  = 2u
};

typedef struct {
    uint8_t gate_pct;   /* 0=REST, 1..127=gate, 128=TIE/LEGATO */
    uint8_t accent;     /* 0/1 */
    int8_t  oct_off;    /* -2..+2 */
    uint8_t ratch;      /* 1..4 */
} ul_arp_lane_step_t;

typedef struct {
    uint8_t vel_contour;  /* UL_AVEL_* */
    uint8_t clk_sync;     /* UL_ASYNC_* */
    uint8_t legato_gate;  /* 0/1 (>100% overlap when P_AGATE >= 127) */
    uint8_t oct_style;    /* 0=UP, 1=DN, 2=BI, 3=BOUNCE */
    uint8_t ext_rate;     /* 0=use P_ARATE, 1=1/4D, 2=1/8D, 3=1/16D, 4=1/64 */
    uint8_t euclid_n;     /* 1..32 (default 16) */
    uint8_t euclid_rot;   /* 0..31 */
    uint8_t lane_en;      /* 0/1 dedicated 16-step rhythm lane */
    uint8_t lane_len;     /* 1..16 */
    ul_arp_lane_step_t lane[16];
} ul_arp_v536_cfg_t;

static ul_arp_v536_cfg_t ul_arp_v536[UL_ARP536_NTRK];
static uint8_t ul_arp_held_vel[UL_ARP536_NTRK][16];
static uint8_t ul_arp_poly_notes[UL_ARP536_NTRK][32][4];
static uint8_t ul_arp_poly_meta[UL_ARP536_NTRK][32]; /* bit0=rest, bit1=tie, bit2=slide, bit3=accent */
static uint8_t ul_arp_poly_w[UL_ARP536_NTRK];
static uint8_t ul_arp_poly_cnt[UL_ARP536_NTRK];

static inline void ul_arp_v536_reset(void)
{
    for (uint32_t t = 0u; t < UL_ARP536_NTRK; t++) {
        ul_arp_v536[t].vel_contour = UL_AVEL_PLAYED;
        ul_arp_v536[t].clk_sync = UL_ASYNC_KEY;
        ul_arp_v536[t].legato_gate = 0u;
        ul_arp_v536[t].oct_style = 0u;
        ul_arp_v536[t].ext_rate = 0u;
        ul_arp_v536[t].euclid_n = 16u;
        ul_arp_v536[t].euclid_rot = 0u;
        ul_arp_v536[t].lane_en = 0u;
        ul_arp_v536[t].lane_len = 16u;
        for (uint32_t s = 0u; s < 16u; s++) {
            ul_arp_v536[t].lane[s].gate_pct = 96u;
            ul_arp_v536[t].lane[s].accent = (s % 4u == 0u) ? 1u : 0u;
            ul_arp_v536[t].lane[s].oct_off = 0;
            ul_arp_v536[t].lane[s].ratch = 1u;
        }
        ul_arp_poly_w[t] = 0u;
        ul_arp_poly_cnt[t] = 0u;
    }
}

static inline int ul_arp_euclid_hit_rot(uint32_t step, uint32_t k, uint32_t n, uint32_t rot)
{
    if (k == 0u || n == 0u) return 1;
    if (k >= n) return 1;
    uint32_t idx = (step + rot) % n;
    return (((idx * k) % n) < k) ? 1 : 0;
}

static inline uint8_t ul_arp_calc_vel(uint32_t ti, uint32_t step_idx, uint8_t played_vel, uint32_t rng_val)
{
    uint32_t t = ti % UL_ARP536_NTRK;
    uint8_t mode = ul_arp_v536[t].vel_contour;
    int32_t v = played_vel ? played_vel : 100;
    if (mode == UL_AVEL_FLAT) v = 100;
    else if (mode == UL_AVEL_CRESC) v = 52 + (int32_t)((step_idx & 7u) * 10u);
    else if (mode == UL_AVEL_DECRESC) v = 122 - (int32_t)((step_idx & 7u) * 10u);
    else if (mode == UL_AVEL_ACCENT4) v = ((step_idx & 3u) == 0u) ? 122 : 84;
    else if (mode == UL_AVEL_HUMAN) v = 100 + (int32_t)(rng_val % 33u) - 16;
    if (ul_arp_v536[t].lane_en && ul_arp_v536[t].lane_len) {
        if (ul_arp_v536[t].lane[step_idx % ul_arp_v536[t].lane_len].accent) v += 18;
    }
    if (v < 1) v = 1;
    if (v > 127) v = 127;
    return (uint8_t)v;
}

#endif /* UNLEASHED_UL_ARP_V536_H */
