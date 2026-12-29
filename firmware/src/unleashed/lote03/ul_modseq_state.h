/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote 03 (v0.20) State & Data Model:
 *   - Custom 16-node LFO Shaper (RAMP / STEP / SMOOTH) for both LFO 1 & LFO 2
 *   - Loopable 8-point MSEG with per-segment log/lin/exp curvature + PING-PONG
 *   - 4 continuous 1024-step Mod Lanes (SM_SRC_ML1..4) with slew smoothing
 *   - Non-destructive Spice & Dice macro mutation over sequence & mod lanes */
#ifndef UNLEASHED_UL_MODSEQ_STATE_H
#define UNLEASHED_UL_MODSEQ_STATE_H

#define UL_SHP_NODES 16u
#define UL_MSEG_PTS   8u
#define UL_MLANES     4u

enum { SHP_RAMP = 0, SHP_STEP = 1, SHP_SMOOTH = 2, SHP_MODE_N = 3 };
enum { MSEG_OFF = 0, MSEG_ONE = 1, MSEG_LOOP = 2, MSEG_PING = 3, MSEG_MODE_N = 4 };

typedef struct {
    int8_t  val[UL_SHP_NODES]; /* -100..+100 node levels */
    uint8_t mode;              /* SHP_RAMP, SHP_STEP, SHP_SMOOTH */
    uint8_t steps;             /* 0 or 16 => 16, else 2..16 */
} ul_shaper_t;

typedef struct {
    uint8_t mode;              /* MSEG_* (0=OFF) */
    uint8_t pts;               /* 0 => 8, else 2..8 */
    uint8_t loop_s;            /* loop start point 0..7 */
    uint8_t loop_e;            /* loop end point 0..7 */
    uint8_t rate;              /* 0..127 time scale (64 = normal) */
    int8_t  lvl[UL_MSEG_PTS];  /* -100..+100 levels */
    uint8_t dur[UL_MSEG_PTS];  /* 1..127 relative segment durations */
    int8_t  crv[UL_MSEG_PTS];  /* -100..+100 segment concavity */
} ul_mseg_t;

typedef struct {
    uint16_t len[UL_MLANES];   /* 0 = follow track P_SLEN, else 1..NSTEP */
    uint8_t  smooth[UL_MLANES];/* 0 = STEP, 1..100 = block slew amount */
    uint8_t  div[UL_MLANES];   /* 0 or 1 = every step, 2..16 = step divider */
} ul_mlane_cfg_t;

typedef struct {
    uint8_t  spice;            /* 0..100% live non-destructive mutation (0=OFF/REVERT) */
    uint8_t  locked;           /* 0=normal, 1=preserve frozen dice pattern */
    uint16_t dice_seed;        /* deterministic variation seed */
} ul_spice_t;

typedef struct {
    uint32_t seg_pos;          /* Q16 phase 0..65536 inside current segment */
    uint8_t  seg;              /* current segment start node index */
    int8_t   dir;              /* +1 or -1 for PING loop */
    uint8_t  active;           /* 1 while running */
    uint8_t  last_gate;
    int16_t  val_q15;          /* current output -32767..+32767 */
} ul_mseg_rt_t;

typedef struct {
    uint16_t pos[UL_MLANES];
    uint8_t  sub[UL_MLANES];
    int32_t  cur_q15[UL_MLANES];
    int32_t  tgt_q15[UL_MLANES];
} ul_mlane_rt_t;

/* .pool storage (all zero-init = 100% pass-through default) */
static ul_shaper_t    ul_lfo_shp[NTRK][2] __attribute__((section(".pool")));
static ul_mseg_t      ul_mseg_cfg[NTRK] __attribute__((section(".pool")));
static ul_mseg_rt_t   ul_mseg_rt[NTRK][NVOICE] __attribute__((section(".pool")));
static ul_mlane_cfg_t ul_mlane_cfg[NTRK] __attribute__((section(".pool")));
static ul_mlane_rt_t  ul_mlane_rt[NTRK] __attribute__((section(".pool")));
static int8_t         ul_mlane_val[NTRK][UL_MLANES][NSTEP] __attribute__((section(".pool")));
static ul_spice_t     ul_spice_cfg[NTRK] __attribute__((section(".pool")));
static int8_t         ul_spice_mod_off[NTRK];

/* Forward declarations */
static int32_t ul_shaper_eval(uint32_t ti, uint32_t lfo_idx, uint32_t ph);
static void ul_mseg_voice_start(uint32_t ti, uint32_t vi, int gate);
static void ul_mseg_tick_voice(uint32_t ti, uint32_t vi, int gate, uint32_t n);
static int32_t ul_mseg_val_of(uint32_t ti, uint32_t vi);
static void ul_mlane_seq_step(uint32_t ti, uint32_t slen, int reset_pos);
static void ul_mlane_block_tick(uint32_t ti);
static int32_t ul_mlane_val_of(uint32_t ti, uint32_t lane);
static void ul_spice_apply(uint32_t ti, uint32_t step_idx, uint32_t note_idx,
                           track_t *t, uint32_t *note_io, uint32_t *vel_io);

/* Live expressive voice micro-variation (called from voice.c note-on; strictly zero when spice == 0). */
static inline void ul_spice_voice_mod(uint32_t ti, uint32_t note, uint32_t hit_cnt,
                                      int8_t *vel_off, int8_t *cut_off, int8_t *det_cents)
{
    if (vel_off) *vel_off = 0;
    if (cut_off) *cut_off = 0;
    if (det_cents) *det_cents = 0;
    ti %= NTRK;
    const ul_spice_t *sp = &ul_spice_cfg[ti];
    int32_t eff = (int32_t)sp->spice + (int32_t)ul_spice_mod_off[ti];
    if (eff < 0) eff = 0;
    else if (eff > 100) eff = 100;
    if (eff <= 0) return;
    uint32_t h = (uint32_t)sp->dice_seed * 0x9E3779B9u
               ^ (hit_cnt + 1u) * 0x85EBCA6Bu
               ^ (((note << 3) | (ti & 7u)) + 1u) * 0xC2B2AE35u;
    h ^= h >> 16; h *= 0x7FEB352Du;
    h ^= h >> 15; h *= 0x846CA68Bu;
    h ^= h >> 16;
    if (vel_off)   *vel_off   = (int8_t)(((int32_t)(h & 31u) - 16) * eff / 100);
    if (cut_off)   *cut_off   = (int8_t)(((int32_t)((h >> 5) & 63u) - 32) * eff / 100);
    if (det_cents) *det_cents = (int8_t)(((int32_t)((h >> 11) & 31u) - 16) * eff / 100);
}

#endif /* UNLEASHED_UL_MODSEQ_STATE_H */
