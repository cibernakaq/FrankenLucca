/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Skiff Suite (v0.16) core state, .pool work buffers & bit-safe step extension helpers. */
#ifndef UNLEASHED_SKIFF_STATE_H
#define UNLEASHED_SKIFF_STATE_H

#define SK_NUDGE_MIN  (-32)
#define SK_NUDGE_MAX  31
#define SK_NUDGE_DIV  64
#define SK_FLAM_SAMP  (((uint32_t)FS * 15u) / 1000u) /* 15 ms FS-invariant (661 @ 44.1 kHz) */

/* Sidecar 16-bit per-step extension in .pool (preserves step_t size & FUN11 v0.15 step compatibility):
 *   bits 0..3   : per-note ties (bit i = note[i] tied from previous step when step != ST_TIE)
 *   bit  4      : FLAM flag (grace hit at 9/16 vel)
 *   bits 5..10  : 6-bit biased nudge64 (v + 32 -> -32..+31)
 *   bit  11     : 1 if fine nudge64 active; 0 => defer to legacy step_nudge(s) * 4 */
typedef uint16_t sk_step_ext_t;
#define SK_TIE_MASK    0x000Fu
#define SK_FLAM_BIT    0x0010u
#define SK_NUDGE_SH    5u
#define SK_NUDGE_MASK  (0x3Fu << SK_NUDGE_SH)
#define SK_NUDGE64_ON  0x0800u

static sk_step_ext_t sk_step[NTRK][NSTEP] __attribute__((section(".pool")));

/* Working buffers in .pool (NEVER stack-allocated for 1024 steps) */
static step_t        sk_ed_work[NSTEP] __attribute__((section(".pool")));
static sk_step_ext_t sk_ed_ext[NSTEP]  __attribute__((section(".pool")));
static step_mask_t   sk_ed_keep;

/* Sequencer runtime extensions outside track_t (keeps sizeof(track_t) % 16 == 0) */
static uint16_t sk_nd_fired[NTRK] __attribute__((section(".pool")));
static uint8_t  sk_seq_k[NTRK]    __attribute__((section(".pool")));
static uint8_t  sk_seq_tm[NTRK]   __attribute__((section(".pool")));
static uint32_t sk_seq_h2[NTRK]   __attribute__((section(".pool")));
static uint8_t  sk_seq_rev[NTRK]  __attribute__((section(".pool")));

/* Per-section SONG preset/engine override (0 = keep current) */
typedef struct {
    uint8_t on;
    uint8_t engine;
    uint8_t preset;
    uint8_t rsv;
} sk_song_snd_t;
static sk_song_snd_t sk_song_snd[CHAIN_ROWS][NTRK] __attribute__((section(".pool")));

/* ENV 2 per-voice state in .pool (preserves sizeof(voice_t)) */
static int32_t sk_v_env2[NTRK][NVOICE]   __attribute__((section(".pool")));
static uint8_t sk_v_stage2[NTRK][NVOICE] __attribute__((section(".pool")));
static int32_t sk_m_env2[NTRK]           __attribute__((section(".pool")));
static volatile uint8_t sk_v_lane[NTRK][NVOICE] __attribute__((section(".pool"))); /* lane 0..7 for DRUM PAN/TUNE/DECAY */
static int32_t sk_dpan_side[NPART][CTL] __attribute__((section(".pool")));
static uint8_t sk_dpan_on[NPART] __attribute__((section(".pool")));
static int32_t sk_dv_last[NPART][8] __attribute__((section(".pool")));
static int32_t sk_dv_dc[NPART][8] __attribute__((section(".pool")));
static uint8_t sk_dv_ramp[NPART][8] __attribute__((section(".pool")));

/* CHORD STRUM deferred note queue */
#define SK_STRUM_Q 32u
typedef struct {
    uint32_t samp_left;
    uint8_t trk, note, vel, active;
} sk_strum_ev_t;
static sk_strum_ev_t sk_strum_q[SK_STRUM_Q] __attribute__((section(".pool")));
static uint8_t sk_strum_alt[NTRK];

/* CHORD FOLLOW harmonic state */
typedef struct {
    uint8_t  notes[4];
    uint8_t  n;
    uint8_t  root;
    uint16_t pc_mask;
    uint32_t gen;
} sk_fol_t;
static sk_fol_t sk_fol[NTRK] __attribute__((section(".pool")));

/* THROW elastic temporary offset state */
static int16_t sk_thr_off[NTRK][4];
static int32_t sk_thr_cur[NTRK][4];   /* Q8 */
static uint8_t sk_thr_rel[NTRK];
static uint8_t sk_thr_held;
static volatile uint32_t sk_thr_rate_q8[NTRK];

/* FREE TAKE stopped-transport performance capture ring buffer */
#define SK_TAKE_EV 128u
typedef struct {
    uint32_t samp;
    uint8_t  trk, note, vel, on;
} sk_take_ev_t;
static sk_take_ev_t sk_take_buf[SK_TAKE_EV] __attribute__((section(".pool")));
static uint16_t sk_take_head, sk_take_cnt;
static uint32_t sk_take_samp_acc;
static uint32_t sk_take_last_samp;
static uint16_t sk_free_bpm = 120u;
static int32_t  sk_free_off_samp;
static uint8_t  sk_free_bars = 2u;

/* Step extension helpers */
static inline uint32_t sk_step_ties(uint32_t t, uint32_t idx, const step_t *s)
{
    if (!s || s->time == ST_TIE || t >= NTRK || idx >= NSTEP) return 0u;
    return (uint32_t)sk_step[t][idx] & SK_TIE_MASK & ((1u << (s->n & 7u)) - 1u);
}

static inline void sk_step_set_ties(uint32_t t, uint32_t idx, uint32_t ties)
{
    if (t >= NTRK || idx >= NSTEP) return;
    sk_step[t][idx] = (uint16_t)((sk_step[t][idx] & ~SK_TIE_MASK) | (ties & SK_TIE_MASK));
}

static inline uint32_t sk_step_flam(uint32_t t, uint32_t idx)
{
    if (t >= NTRK || idx >= NSTEP) return 0u;
    return (sk_step[t][idx] & SK_FLAM_BIT) != 0u;
}

static inline void sk_step_set_flam(uint32_t t, uint32_t idx, uint32_t on)
{
    if (t >= NTRK || idx >= NSTEP) return;
    if (on) sk_step[t][idx] |= SK_FLAM_BIT;
    else sk_step[t][idx] &= (uint16_t)~SK_FLAM_BIT;
}

static inline int32_t sk_step_nudge64(uint32_t t, uint32_t idx, const step_t *s)
{
    if (t < NTRK && idx < NSTEP && (sk_step[t][idx] & SK_NUDGE64_ON))
        return (int32_t)((sk_step[t][idx] >> SK_NUDGE_SH) & 0x3Fu) - 32;
    return s ? step_nudge(s) * 4 : 0;
}

static inline void sk_step_set_nudge64(uint32_t t, uint32_t idx, step_t *s, int32_t v)
{
    int32_t cv = v < SK_NUDGE_MIN ? SK_NUDGE_MIN : v > SK_NUDGE_MAX ? SK_NUDGE_MAX : v;
    if (t < NTRK && idx < NSTEP) {
        uint32_t u = (uint32_t)(cv + 32) & 0x3Fu;
        sk_step[t][idx] = (uint16_t)((sk_step[t][idx] & ~SK_NUDGE_MASK) | (u << SK_NUDGE_SH) | SK_NUDGE64_ON);
    }
    if (s) {
        int32_t c16 = (cv >= 0) ? ((cv + 2) / 4) : ((cv - 2) / 4);
        if (c16 > 7) c16 = 7;
        if (c16 < -8) c16 = -8;
        step_set_nudge(s, c16);
    }
}

static inline void sk_step_clear_ext(uint32_t t, uint32_t idx)
{
    if (t < NTRK && idx < NSTEP) sk_step[t][idx] = 0u;
}

static inline void sk_reset_all_ext(void)
{
    uint32_t t, i;
    for (t = 0; t < NTRK; t++) {
        for (i = 0; i < NSTEP; i++) sk_step[t][i] = 0u;
        sk_nd_fired[t] = 0xFFFFu;
        sk_seq_k[t] = 0u;
        sk_seq_tm[t] = 0u;
        sk_seq_h2[t] = 0u;
        sk_seq_rev[t] = 0u;
        sk_strum_alt[t] = 0u;
        sk_fol[t].n = 0u;
        sk_fol[t].pc_mask = 0u;
        for (i = 0; i < 4u; i++) {
            sk_thr_off[t][i] = 0;
            sk_thr_cur[t][i] = 0;
        }
        sk_thr_rel[t] = 0u;
    }
    for (i = 0; i < CHAIN_ROWS; i++)
        for (t = 0; t < NTRK; t++)
            sk_song_snd[i][t].on = sk_song_snd[i][t].engine = sk_song_snd[i][t].preset = sk_song_snd[i][t].rsv = 0u;
    for (i = 0; i < SK_STRUM_Q; i++)
        sk_strum_q[i].active = 0u;
    sk_thr_held = 0u;
}

#endif
