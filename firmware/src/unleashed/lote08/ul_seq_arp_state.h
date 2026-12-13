/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote B (v0.26): Modern Arpeggiator Extensions & Live Pattern Capture State */
#ifndef UNLEASHED_UL_SEQ_ARP_STATE_H
#define UNLEASHED_UL_SEQ_ARP_STATE_H

enum {
    ARPR_LOW = 0,     /* root = lowest active note in pattern */
    ARPR_FIRST = 1,   /* root = first active note in pattern */
    ARPR_C4 = 2,      /* root = C4 (60) fixed anchor */
    ARPR_N = 3
};

#define ARPSF_CONT   1u /* bit0: keep sequence step running continuously across key changes */
#define ARPSF_SCALE  2u /* bit1: conform transposed notes to track Tessera scale */

typedef struct {
    uint8_t ratch_prob; /* 0..100% probability of x2..x3 micro-ratchet per arp trigger */
    uint8_t oct_prob;   /* 0..100% probability of +/-1 octave jump per arp step */
    uint8_t mutate;     /* 0..100% scale-snapped harmonic mutation (dice / spice) */
    uint8_t euclid_k;   /* 0=auto (5/8 in AM_EUCLID), 1..16=explicit pulses over 16 steps */
    /* Lote L1: Transposable Sequence / Pattern Arpeggiator & Entropy */
    uint8_t pat_src;    /* 0 = TRK SEQ, 1..13 = FAC P01..P13, 14..45 = USR U01..U32 */
    uint8_t root_mode;  /* ARPR_LOW .. ARPR_C4 */
    int8_t  step_off;   /* -16..+16 pattern loop start offset */
    uint8_t entropy;    /* 0..100% Entropy Shuffle musical permutation */
    uint8_t seq_flags;  /* ARPSF_CONT | ARPSF_SCALE */
    uint8_t step_drift; /* 0..100% E.Deviation micro-timing jitter */
    uint8_t roam;       /* 0..100% Launchkey MK4 v2.0 controlled octave/inversion wandering */
    uint8_t cap_reps;   /* ARP -> SEQ copy count: 0..7 = x1..x8, 8 = FILL */
    uint8_t cap_mode;   /* ARP -> SEQ mode: 0 = OVR (overwrite from 0), 1 = APP (append from P_SLEN) */
} ul_arp_cfg_t;

#define UL_ARP_SNAP_N 8u

typedef struct {
    uint8_t valid;
    uint8_t mode;
    uint8_t rate;
    uint8_t oct;
    uint8_t gate;
    uint8_t swing;
    uint8_t prob;
    uint8_t ratch_prob;
    uint8_t oct_prob;
    uint8_t mutate;
    uint8_t roam;
    uint8_t euclid_k;
} ul_arp_snap_t;

typedef struct {
    uint8_t  hist_note[16];
    uint8_t  hist_vel[16];
    uint8_t  hist_rat[16];
    uint8_t  hist_w, hist_cnt;
    uint8_t  markov_st;
    uint8_t  skip_step;
    uint8_t  rat_left;
    uint32_t rat_dur, rat_rem;
    step_t        undo_step[NSTEP];
    sk_step_ext_t undo_sk[NSTEP];
    uint16_t      undo_slen;
    uint8_t       undo_valid;
    uint16_t      last_cap;
    /* Lote L1 runtime for SEQ ARP */
    uint16_t seq_step;
    uint8_t  seq_root_note;
    int8_t   seq_last_trans;
    uint8_t  seq_pat_len;
    uint8_t  seq_last_n;
    uint8_t  seq_last_notes[4];
    /* Lote L6: Arp Step Drift & Rhythm Tap Tempo */
    int16_t  drift_q8;
    uint32_t tap_last_ms;
    uint16_t tap_bpm;
    /* Lote 3 (3B): Launchkey MK4 v2.0 Parity (STRUM / ROAM / 8 Snapshots) */
    int8_t   roam_oct;
    uint8_t  snap_sel;
    uint8_t  strum_pos;
    uint8_t  tap_flash;
    uint8_t  tap_cnt;
    uint8_t  arp_sub_pg;
} ul_arp_rt_t;

static ul_arp_cfg_t  ul_arp_cfg[NTRK] __attribute__((section(".pool")));
static ul_arp_rt_t   ul_arp_rt[NTRK]  __attribute__((section(".pool")));
static ul_arp_snap_t ul_arp_snap[NTRK][UL_ARP_SNAP_N] __attribute__((section(".pool")));

static uint32_t ul_arp_pick(track_t *t, uint32_t m, const uint32_t *list, uint32_t len);
static uint8_t  ul_arp_process_note(track_t *t, uint8_t note, uint32_t vel, uint32_t period);
static uint32_t ul_arp_strum_vel(const track_t *t);
static void     ul_arp_ratchet_tick(track_t *t, uint32_t n);
static void     ul_arp_rhythm_tap(track_t *t);
static void     ul_arp_snap_save(uint32_t ti, uint32_t slot);
static int      ul_arp_snap_recall(uint32_t ti, uint32_t slot);
static int      ul_arp_seq_fire(track_t *t, const uint32_t *list, uint32_t len, uint32_t cnt, uint32_t period);
static uint32_t up_pat_count(void);
static int      ul_up_pat_read(uint32_t rank, uint32_t step, uint8_t *note, uint8_t *flags, char *name12);
static uint32_t ul_arp_capture_to_seq_ex(uint32_t ti, uint32_t reps, uint32_t append_mode);
static uint32_t ul_arp_capture_to_seq(uint32_t ti);
static int      ul_arp_undo_capture(uint32_t ti);
static uint32_t ts_commit_to_steps(uint32_t ti, uint32_t bars, uint32_t prt_mode);
static int      ts_undo_commit(uint32_t ti);

#endif /* UNLEASHED_UL_SEQ_ARP_STATE_H */
