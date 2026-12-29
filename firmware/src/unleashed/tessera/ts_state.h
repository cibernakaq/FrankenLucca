/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (Tessera), Felucca Unleashed Contributors
 * Tessera Suite (v0.17) State & Data Model:
 *   - 61 Microtonal Scales + USER 12-tone + DX7 32-voice User Bank
 *   - 13 Live Algorithmic Generators + STEP EVOLVE / ACC / SEED + KEYS + GRAVITY + TWEAK
 *   - Modular CORDS (16 live / 32 saved) + BUS A/B + Organic TIDE/SWARM
 *   - Long-Form Composition (FORM / CHAIN / ENTRIES / ENERGY / PIECE / GENERATE)
 * All heavy runtime arrays live cleanly in .pool (0 runtime overhead when inactive). */
#ifndef UNLEASHED_TS_STATE_H
#define UNLEASHED_TS_STATE_H

#include "ts_scales.h"

enum {
    TS_ENG_OFF = 0,
    TS_ENG_TURING,
    TS_ENG_EUCLID,
    TS_ENG_MARKOV,
    TS_ENG_MORPH,
    TS_ENG_ATLAS,
    TS_ENG_BOUNCE,
    TS_ENG_AWAKE,
    TS_ENG_POLY,
    TS_ENG_QUAD,
    TS_ENG_CONSTEL,
    TS_ENG_SERIES,
    TS_ENG_CHORD,
    TS_ENG_ANSWER,
    TS_ENG_COUNT
};

enum { TS_DIR_FWD, TS_DIR_BACK, TS_DIR_PEND, TS_DIR_FOLD, TS_DIR_RAND, TS_DIR_DRUNK, TS_DIR_N };
enum { TS_SUB_EVEN, TS_SUB_ACCEL, TS_SUB_DECEL, TS_SUB_N };
enum { TS_SPLIT_OFF, TS_SPLIT_DBL, TS_SPLIT_PUSH, TS_SPLIT_MIX, TS_SPLIT_N };
enum { TS_NL_STEP, TS_NL_FIXED, TS_NL_HIT, TS_NL_N };

enum { TS_SEVO_DRIFT, TS_SEVO_ORN, TS_SEVO_SER_RET, TS_SEVO_SER_INV, TS_SEVO_SER_ROT, TS_SEVO_SER_AUG, TS_SEVO_N };
enum { TS_ACC_WRAP, TS_ACC_PING, TS_ACC_CLAMP, TS_ACC_N };
enum { TS_KEEP_FREE, TS_KEEP_RHY, TS_KEEP_PITCH, TS_KEEP_N };
enum { TS_FOL_OFF, TS_FOL_SAME, TS_FOL_CHORD, TS_FOL_CONTRA, TS_FOL_BASS, TS_FOL_CANON2, TS_FOL_HARM, TS_FOL_N };
enum { TS_LOG_OFF, TS_LOG_AND, TS_LOG_OR, TS_LOG_XOR, TS_LOG_NOT, TS_LOG_N };
enum { TS_BR_OFF, TS_BR_COIN, TS_BR_TOG, TS_BR_LATCH, TS_BR_N };

enum { TS_FORM_OFF, TS_FORM_AB, TS_FORM_ABAC, TS_FORM_ABCB, TS_FORM_AABA, TS_FORM_ABCA, TS_FORM_AABC, TS_FORM_N };
enum { TS_ROLE_AUTO, TS_ROLE_BASS, TS_ROLE_RHY, TS_ROLE_HARM, TS_ROLE_MEL, TS_ROLE_ANCHOR, TS_ROLE_N };
enum { TS_STYLE_CUT, TS_STYLE_FADE };
enum { TS_PL_ARCH, TS_PL_RISE, TS_PL_FALL, TS_PL_PLAT, TS_PL_VALLEY, TS_PL_WAVES, TS_PL_BUILDS, TS_PL_STEPS, TS_PL_FLAT, TS_PL_USER, TS_PL_N };
enum { TS_END_STOP, TS_END_LOOP, TS_END_NEW, TS_END_FREE, TS_END_N };

/* Modular Cords (all 32 saved slots unlocked live) */
#define TS_CORD_MAX  32u
#define TS_CORD_LIVE 32u

enum {
    TS_CS_OFF = 0,
    TS_CS_LFO, TS_CS_ENV, TS_CS_VEL, TS_CS_KEY, TS_CS_RAND,
    TS_CS_SH, TS_CS_SLEW, TS_CS_GATE, TS_CS_NOTE, TS_CS_CV,
    TS_CS_DRIFT, TS_CS_TIDE1, TS_CS_TIDE2, TS_CS_TIDE3,
    TS_CS_SWARM1, TS_CS_SWARM2, TS_CS_SWARM3, TS_CS_SWARM4,
    TS_CS_SWARM5, TS_CS_SWARM6, TS_CS_SWARM7, TS_CS_SWARM8,
    TS_CS_EOC, TS_CS_ENERGY, TS_CS_BUSA, TS_CS_BUSB,
    TS_CS_MAC1, TS_CS_MAC2, TS_CS_MAC3, TS_CS_MAC4,
    TS_CS_N
};

enum { TS_CK_BI, TS_CK_UNI, TS_CK_GATE, TS_CK_HOLD, TS_CK_N };
enum { TS_BUS_SUM, TS_BUS_MAX, TS_BUS_MIN, TS_BUS_DIFF, TS_BUS_N };

enum {
    TS_CD_OFF = 0,
    TS_CD_PITCH, TS_CD_CUT, TS_CD_SHP, TS_CD_AMP,
    TS_CD_PAN, TS_CD_LEVEL, TS_CD_LFO_RTE, TS_CD_LFO_DEP,
    TS_CD_DLY, TS_CD_REV, TS_CD_ENV_FLT,
    TS_CD_TUR_PROB, TS_CD_TUR_LEN,
    TS_CD_EUC_PULSES, TS_CD_EUC_ROT,
    TS_CD_MKV_LEAP, TS_CD_MKV_DENS,
    TS_CD_MRP_POS,
    TS_CD_GRD_X, TS_CD_GRD_Y, TS_CD_GRD_DENS, TS_CD_GRD_TOMS,
    TS_CD_BNC_SPD, TS_CD_BNC_ANG,
    TS_CD_CS_Y, TS_CD_CS_SIZE, TS_CD_CS_DENS,
    TS_CD_AN_VARY, TS_CD_SHIFT, TS_CD_PLAY, TS_CD_CLOCK,
    TS_CD_BUSA, TS_CD_BUSB,
    TS_CD_M1_AMT,
    TS_CD_M16_AMT = TS_CD_M1_AMT + 15,
    TS_CD_FILL, TS_CD_TEMPO, TS_CD_VELO, TS_CD_MOD_DEPTH,
    TS_CD_SEQ_DIR, TS_CD_SUB_HUM,
    TS_CD_GEN_P0, TS_CD_GEN_P1, TS_CD_GEN_P2, TS_CD_GEN_P3,
    TS_CD_GEN_DENS, TS_CD_GEN_SEED,
    TS_CD_N
};

/* Per-generator parameter structs */
typedef struct {
    uint8_t mode;        /* TS_ENG_OFF..TS_ENG_ANSWER */
    uint16_t seed;       /* deterministic seed (0 => default track seed) */
    uint8_t micro_scl;   /* 0=P_SCALE 12-TET, 1..61=TS_MICRO_SCALE[v-1], 62=USER 12-tone */
    /* Turing */
    uint8_t tur_len, tur_prob, tur_span;
    /* Euclid */
    uint8_t euc_steps, euc_pulses, euc_rot;
    /* Markov */
    uint8_t mkv_leap, mkv_dens, mkv_span;
    /* Morph */
    uint8_t mrp_pos, mrp_a, mrp_b, mrp_span;
    /* Atlas (Grids+Toms) */
    uint8_t grd_x, grd_y, grd_dens, grd_chaos, grd_toms, grd_part4;
    uint8_t grd_thin[3];
    /* Bounce / Fall */
    uint8_t bnc_speed, bnc_angle, bnc_balls;
    /* Awake */
    uint8_t awk_lena, awk_lenb, awk_prob;
    /* Poly */
    uint8_t poly_div[4], poly_pitch[4], poly_span;
    /* Quad */
    uint8_t qd_dir, qd_prob, qd_range, qd_link;
    /* Constellation */
    uint8_t cs_y, cs_size, cs_dens, cs_auto, cs_len, cs_lock, cs_arp;
    /* Series */
    uint8_t sr_start, sr_intv, sr_loop;
    /* Chord generative */
    uint8_t ch_prog, ch_bars, ch_hit, ch_rot, ch_breath, ch_when, ch_by, ch_strum, ch_sdir;
    int8_t  ch_oct;
    /* Answer */
    uint8_t an_mode, an_vary, an_echo, an_fade, an_order, an_shift, an_space, an_len, an_chord, an_time, an_brk;
    /* Step Evolve & Acc & Seed */
    uint8_t ev_every, ev_amount, ev_lock, ev_how;
    uint8_t se_every, se_amount, se_lock, se_how;
    uint8_t acc_lim, acc_mode;
    uint8_t sd_src, sd_keep, sd_gravity;
    /* Tweak 1 & 2, Timing, Note Length, Form, Organic */
    int8_t  tw_shift;
    uint8_t tw_drop, tw_human, tw_fol, tw_fol_src, tw_logic, tw_logic_src, tw_branch, tw_branch_dst;
    uint8_t seq_dir, sub_shape, sub_chance, sub_split, sub_ratch, nl_mode, nl_len;
    uint8_t form, contrast, develop, ev_skip, org_speed, org_rate;
    int8_t  flourish;
    /* Lote B: Skiff+Tessera Hybrid Layering (zero-default = OVERRIDE) */
    uint8_t lyr_mode, live_src, prt_mode;
    /* Tessera Pro: Unified Octave Range (0 => defaults base_oct=4, oct_span=2) */
    uint8_t base_oct, oct_span;
} ts_trk_cfg_t;

enum { TS_LYR_OVR = 0, TS_LYR_FILL, TS_LYR_HARM, TS_LYR_ACCOMP, TS_LYR_N };
enum { TS_PRT_OVR = 0, TS_PRT_ADD, TS_PRT_APPND, TS_PRT_N };

typedef struct {
    uint8_t on, src, src_trk, dst, dst_trk, kind, hold_clk, cc_num, scale_mode;
    int8_t  amt, off;
} ts_cord_t;

typedef struct {
    uint8_t mode;    /* TS_BUS_SUM..DIFF */
    uint8_t lag;     /* 0..12 (OFF, 10ms..20s) */
} ts_bus_cfg_t;

typedef struct {
    /* Project-wide Long Form */
    uint8_t ch_form, ch_phrase, ch_wander, ch_rep[3];
    uint8_t ent_amt, ent_dwell, ent_style, ent_fade, ent_role[NTRK], ent_ord[NTRK];
    uint8_t en_arc, en_rests, en_depth[NTRK];
    int8_t  en_level;
    uint8_t pl_len_idx, pl_shape, pl_peak, pl_end, pl_cnt, pl_user[8];
    uint8_t mod_depth;      /* 0..127 (0 => 100% default scale when untouched, stored via mod_depth_raw) */
    uint8_t gen_style, gen_var;
    uint16_t gen_seed;
} ts_long_cfg_t;

typedef struct {
    ts_trk_cfg_t trk[NTRK];
    ts_cord_t cords[TS_CORD_MAX];
    ts_bus_cfg_t bus[2];
    ts_long_cfg_t lf;
    int16_t user_scale_c10[12];
    uint8_t awake_a[NTRK][8], awake_b[NTRK][8];
    uint8_t chord_user[8], chord_user_n;
    uint8_t mod_depth_set; /* 0 = neutral 100%, 1..128 = val-1 */
    uint8_t rec_lock;
    /* Extended Tessera page state (appended after existing layout for save-compat) */
    uint8_t nl_keys[NTRK];       /* LENGTH: 0=OWN, 1=FOLLOW KEYS */
    uint8_t sub_human[NTRK];     /* TIMING: 0..100% micro-timing humanize */
    uint8_t sub_split_how[NTRK]; /* TIMING: 0=OCT, 1=SCALE, 2=CYCLE */
    uint8_t key_link;            /* KEY: 0=OWN, 1=TRK1, 2=5THS, 3=REL */
    uint8_t qnt_own[NTRK];       /* KEY: 0=GLOBAL, 1=OWN */
    int8_t  fc_key[2];           /* CHAIN: phrase key transpose offsets */
    int8_t  perf_macro[4];       /* PERF: global Tessera cord macros 1..4 (-100..+100) */
    uint8_t ch_rep4;             /* CHAIN: 4th position repeats (1..8, 0=default 1) */
    uint8_t fm_follow[NTRK];     /* FORM: 0=OWN, 1=CHAIN, 2=SKIP, 3=ROLE */
    uint8_t tw_cond[NTRK];       /* LOGIC: 0=ALWAYS, 1=1/2, 2=1/4, 3=FILL, 4=!FILL */
    uint8_t qcol[NTRK];          /* QUAD: column rotation 0..3 */
    uint8_t en_depth_set;        /* ENERGY: bitmask where bit i=1 allows explicit 0% depth */
    uint8_t ui_layer_mask;       /* reserved */
    uint8_t sub_div[NTRK];       /* TIMING: 0..7 -> 1..8 subdivisions */
    uint8_t nl_shape[NTRK];      /* LENGTH: 0=STEP, 1=FIXED, 2=GROW, 3=RAND, 4=STACC, 5=LEGATO */
    /* v5.57 TESSERA ARCHITECT extensions (appended for legacy unversioned TESS load compat) */
    uint8_t meter_mode;          /* 0=4/4, 1=POLY_3457, 2=AKSAK, 3=AMBIENT_ENO */
    uint8_t dur_mode;            /* 0=LOOP_8, 1=LOOP_16, 2=LOOP_32, 3=PIECE_MINS */
    uint8_t speac_en;            /* 0=off, 1=HSMM+SPEAC+ITPRA auto-fill enabled */
    uint8_t rsv_v557;
} ts_cfg_t;

/* Runtime state (all large arrays cleanly in .pool) */
static ts_cfg_t ts_cfg __attribute__((section(".pool")));
static int8_t   ts_step_acc[NTRK][NSTEP] __attribute__((section(".pool")));
static uint8_t  ts_acc_cur[NTRK][NSTEP] __attribute__((section(".pool"))); /* current pass climb state */
static step_t   ts_undo_buf[NTRK][NSTEP] __attribute__((section(".pool")));
static uint16_t ts_undo_ext[NTRK][NSTEP] __attribute__((section(".pool")));
static uint32_t ts_dx7_bank[32][32] __attribute__((section(".pool"))); /* 32x128B user DX7 bank (VMEM) */
static uint32_t ts_dx7_used __attribute__((section(".pool")));
static uint8_t  ts_dx7_sel[NTRK]; /* 0 = standard FM6 slot, 1..32 = user DX7 bank slot */

/* Live generator runtime states */
typedef struct {
    uint32_t rng;
    uint32_t reg; /* 32-bit Turing Machine shift register (Whitwell 2012) */
    uint8_t  step_idx, scale_deg, last_hit, cur_state, oct_cur;
    uint8_t  bx[4], by[4], bdir, lx[8], ly[8], lv[8], lt[8], gust;
    float    bfx[4], bfy[4], bvx[4], bvy[4]; /* continuous float32 Tabachnikov billiard */
    float    orb_ph[8];                      /* Whitney differential polar orbits */
    int8_t   boff[4];
    uint8_t  pos_a, pos_b;
    uint8_t  poly_idx;
    uint32_t poly_step;
    uint8_t  cs_pos, cs_cap[64], cs_cap_n, cs_auto_y;
    uint32_t sr_n;
    uint8_t  ch_idx, ch_bar, ch_cur_notes[4], ch_cur_n, ch_next_notes[4];
    uint32_t br_cnt[4];
    uint8_t  grd_perturb[3];
    /* Seeded phrase loop + keys capture + Markov learned matrix */
    uint8_t  src_notes[64], src_len, src_pos;
    uint8_t  mk_hist[8][4]; /* top-4 learned targets from source per state */
    /* Answer state (64-note Eno / Continuator buffer) */
    uint8_t  an_n, an_note[64], an_vel[64], an_at[64], an_hold[64];
    uint8_t  an_playing, an_gap, an_pass, an_step, an_wait_silence;
    uint16_t an_rep_left;
    /* Sequence Dir / Canon / Branch / Evolve */
    uint16_t dir_pos;
    uint8_t  dir_rev;
    uint8_t  canon_ring[8], canon_w;
    uint8_t  branch_tog;
    uint8_t  hit_last_blk;
    uint8_t  ev_bar_cnt, se_bar_cnt, se_active;
    uint16_t step_cnt;
    uint8_t  last_note, last_vel, cv_q7, gate_on;
    /* Gravity home */
    uint16_t gv_reg;
    uint8_t  gv_pulses, gv_mk_dens, gv_pos, gv_valid;
    /* Form section state */
    uint8_t  fm_sec, fm_rep;
    /* Lote B: Live keyboard/MIDI guide + Commit undo state */
    uint8_t  live_notes[8], live_vel[8], live_cnt, live_root, live_held, live_w;
    uint32_t live_seq;
    uint16_t undo_plen, last_commit;
    uint8_t  undo_valid;
    /* Visual & generative telemetry */
    uint8_t  bnc_hit;
    uint8_t  cs_trail_y[16];
    uint8_t  cs_trail_n;
    uint8_t  grd_last_mask;
    uint8_t  grd_last_acc;
    uint8_t  an_status;
    int8_t   sub_last_off;
    uint8_t  nl_last_dur;
} ts_trk_run_t;

static ts_trk_run_t ts_run[NTRK] __attribute__((section(".pool")));

/* Shared QUAD 4x4 grid (4 rows x 4 cols: scale degree + active mask) */
static struct {
    uint8_t grid[NTRK][4];
    uint8_t pos[NTRK], dir_rev[NTRK];
    uint32_t col_cnt[4];
} ts_quad __attribute__((section(".pool")));

/* Answer BEND 16-tap scheduled delay buffer per track */
typedef struct { uint8_t active, note, vel, hold; uint16_t delay_steps; } ts_bend_tap_t;
static ts_bend_tap_t ts_bend[NTRK][16] __attribute__((section(".pool")));

/* Organic Sources + Cords Runtime + Buffers */
static struct {
    float x[NTRK][3], y[NTRK][3], z[NTRK][3]; /* Sprott jerk circuits (TIDE 1..3) */
    float sloth_due[NTRK][3];                 /* Deterministic RK4 accumulator (reset on play) */
    uint32_t ochd_ph[NTRK][8];
    uint32_t drift_ph[NTRK];
    int16_t  drift_a[NTRK], drift_b[NTRK];
    int16_t  lfo_prev[NTRK];
    uint8_t  eoc_cnt[NTRK];
    int16_t  src_val[NTRK][TS_CS_N]; /* current Q15 (-32768..+32767) */
    int16_t  cord_out[TS_CORD_LIVE];
    int16_t  cord_hold[TS_CORD_LIVE];
    uint8_t  cord_gate[TS_CORD_LIVE];
    int32_t  bus_acc[2];
    int16_t  bus_val[2];
    uint32_t clk_cnt[NTRK];
    uint8_t  clk_prev[NTRK];
    uint8_t  clk_pending[NTRK];
    uint8_t  play_shut[NTRK];
    int8_t   cord_shift[NTRK];
    int16_t  cord_velo[NTRK];
    int16_t  cord_tempo_q12;
    uint8_t  cord_fill;
    uint8_t  auto_fill;     /* Huron (2006) ITPRA cadential turnaround fill on bar N-1 */
    uint8_t  speac_state;   /* 0=STMT(A), 1=EXT(A'), 2=ANT(B), 3=CLMX(C), 4=CONS(A_end) */
    uint8_t  gen_dirty_mask;/* tracks whose section auto-regen buffer needs refresh */
    /* Long-form live tracking */
    uint32_t lf_blk;
    uint32_t pl_blk;
    uint8_t  ch_sec, ch_rep_cnt, ch_phrase_bar;
    uint8_t  ent_mute[NTRK];
    int16_t  ent_fade_q12[NTRK];
    int16_t  energy_q15;
    uint8_t  energy_rest;
    uint32_t energy_ph;
    /* Scope 112-col buffer */
    int8_t   sc_src[112], sc_dst[112];
    uint8_t  sc_w, sc_cord, sc_pin;
    uint32_t sc_div, sc_acc;
    /* Landscape ring */
    uint8_t  land_n[16], land_t[16], land_v[16], land_w, land_r, land_open;
    uint8_t  inited;
} ts_rt __attribute__((section(".pool")));

static void ts_ensure_defaults(void)
{
    uint32_t i, j;
    if (ts_rt.inited) return;
    ts_rt.inited = 1u;
    for (i = 0; i < NTRK; i++) {
        ts_trk_cfg_t *c = &ts_cfg.trk[i];
        if (!c->seed) c->seed = (uint16_t)(101u + i * 37u);
        if (!c->tur_len) c->tur_len = 8u;
        if (!c->tur_span) c->tur_span = 2u;
        if (!c->euc_steps) c->euc_steps = 16u;
        if (!c->euc_pulses) c->euc_pulses = 5u;
        if (!c->mkv_span) c->mkv_span = 2u;
        if (!c->mkv_dens) c->mkv_dens = 75u;
        if (!c->mrp_b) c->mrp_b = 3u;
        if (!c->mrp_span) c->mrp_span = 2u;
        if (!c->grd_dens) c->grd_dens = 65u;
        if (!c->bnc_speed) c->bnc_speed = 14u;
        if (!c->bnc_angle) c->bnc_angle = 35u;
        if (!c->bnc_balls) c->bnc_balls = 1u;
        if (!c->awk_lena) c->awk_lena = 5u;
        if (!c->awk_lenb) c->awk_lenb = 7u;
        if (!c->awk_prob) c->awk_prob = 85u;
        if (!c->poly_div[0]) {
            c->poly_div[0] = 3u; c->poly_div[1] = 4u; c->poly_div[2] = 5u; c->poly_div[3] = 7u;
            c->poly_pitch[0] = 0u; c->poly_pitch[1] = 2u; c->poly_pitch[2] = 4u; c->poly_pitch[3] = 7u;
            c->poly_span = 2u;
        }
        if (!c->qd_prob) c->qd_prob = 85u;
        if (!c->cs_size) c->cs_size = 2u;
        if (!c->cs_dens) c->cs_dens = 55u;
        if (!c->cs_len) c->cs_len = 8u;
        if (!c->sr_intv) c->sr_intv = 1u;
        if (!c->ch_bars) c->ch_bars = 1u;
        if (!c->an_time) c->an_time = 4u;
        if (!c->an_fade) c->an_fade = 4u;
        if (!c->acc_lim) c->acc_lim = 7u;
        if (!c->base_oct) c->base_oct = 4u;
        if (!c->oct_span) c->oct_span = 2u;
        ts_run[i].rng = (uint32_t)c->seed * 2654435761u + 1u;
        ts_run[i].reg = 0xACE13579u ^ (i * 0x13572468u);
        ts_rt.ent_fade_q12[i] = 4096;
        for (j = 0; j < 4u; j++)
            ts_quad.grid[i][j] = (uint8_t)((i * 2u + j * 3u) % 8u);
        /* Seed tiny nonzero state for Sprott jerk attractors */
        ts_rt.x[i][0] = 0.1f + (float)i * 0.07f;
        ts_rt.x[i][1] = -0.12f - (float)i * 0.05f;
        ts_rt.x[i][2] = 0.08f + (float)i * 0.03f;
    }
    ts_rt.cord_tempo_q12 = 4096;
    if (!ts_cfg.lf.ch_phrase) ts_cfg.lf.ch_phrase = 4u;
    if (!ts_cfg.lf.ent_dwell) ts_cfg.lf.ent_dwell = 2u;
    if (!ts_cfg.lf.ent_fade) ts_cfg.lf.ent_fade = 1u;
    if (!ts_cfg.lf.pl_peak) ts_cfg.lf.pl_peak = 60u;
    if (!ts_cfg.lf.en_depth[0] && !(ts_cfg.en_depth_set & 1u)) {
        for (i = 0; i < NTRK; i++) ts_cfg.lf.en_depth[i] = 100u;
        ts_cfg.en_depth_set = (uint8_t)((1u << NTRK) - 1u);
    }
}

/* Microtonal scale pitch offset in tenths of a cent (supports built-in, .scl, and .kbm mapping) */
static inline int32_t ts_micro_pitch_c10(uint32_t ti, const track_t *t, uint8_t note, int oneshot)
{
    uint32_t ms = ts_cfg.trk[ti % NTRK].micro_scl;
    if (oneshot) return 0;
    if (ul_mts_esp_active)
        return ul_mts_esp_retune_c10[note & 127u];
    if (ul_kbm_sel[ti % NTRK] && (ms == 0u || ms >= TS_MICRO_COUNT + 2u)) {
        int32_t s_slot = ms >= TS_MICRO_COUNT + 2u ? (int32_t)(ms - (TS_MICRO_COUNT + 2u)) : -1;
        return ul_scala_kbm_pitch_c10(ti % NTRK, s_slot, t->p[P_ROOT], t->p[P_TRANS], note, 0);
    }
    if (!ms) return 0;
    if (ms == TS_MICRO_COUNT + 1u) {
        /* 12-tone editable USER scale */
        int32_t pc = ((int32_t)note - t->p[P_ROOT] - t->p[P_TRANS]) % 12;
        if (pc < 0) pc += 12;
        return (int32_t)ts_cfg.user_scale_c10[pc];
    }
    if (ms >= 1u && ms <= TS_MICRO_COUNT) {
        const ts_micro_scale_t *s = &TS_MICRO_SCALE[ms - 1u];
        int32_t d = (int32_t)note - 60 - t->p[P_ROOT] - t->p[P_TRANS];
        int32_t cnt = (int32_t)s->count;
        int32_t cyc = d >= 0 ? (d / cnt) : -((-d + cnt - 1) / cnt);
        int32_t idx = d - cyc * cnt;
        int32_t target_c100 = (60 + t->p[P_ROOT] + t->p[P_TRANS]) * 10000 + cyc * s->pitch[cnt] + s->pitch[idx];
        int32_t eq_c100 = (int32_t)note * 10000;
        return (target_c100 - eq_c100) / 10; /* tenths of a cent */
    }
    if (ms >= TS_MICRO_COUNT + 2u) {
        return ul_scala_pitch_c10(ms - (TS_MICRO_COUNT + 2u), t->p[P_ROOT], t->p[P_TRANS], note);
    }
    return 0;
}

/* Active track scale period in cents (e.g. 1200.0 for octave scales, ~1901.96 for Bohlen-Pierce 3:1,
 * 1170.0 for Wendy Carlos Alpha, or loaded Scala .scl period) for Sethares timbre-scale coupling. */
static inline int32_t ul_micro_period_c100(uint32_t ti)
{
    uint32_t ms = ts_cfg.trk[ti % NTRK].micro_scl;
    if (ms >= 1u && ms <= TS_MICRO_COUNT) {
        const ts_micro_scale_t *s = &TS_MICRO_SCALE[ms - 1u];
        if (s->count > 0u && s->pitch[s->count] > 0)
            return s->pitch[s->count];
    } else if (ms >= TS_MICRO_COUNT + 2u) {
        uint32_t slot = ms - (TS_MICRO_COUNT + 2u);
        if (slot < ul_scala_cnt && ul_scala_bank[slot].valid && ul_scala_bank[slot].count > 0u) {
            int32_t p = ul_scala_bank[slot].pitch[ul_scala_bank[slot].count];
            if (p > 0) return p;
        }
    }
    return 120000;
}

static inline float ul_micro_period_cents(uint32_t ti)
{
    return (float)ul_micro_period_c100(ti) * 0.01f;
}

/* Forward declarations across unity translation unit */
static void ts_organic_play(void);
static void ts_organic_tick(uint32_t n);
static void ts_cord_tick(uint32_t n);
static void ts_cord_hold_bar(uint32_t ti);
static void ts_cord_hold_note(uint32_t ti);
static void ts_cord_voice(const track_t *t, const voice_t *v, int32_t *pit, int32_t *cut, int32_t *shp, int32_t *gain);
static void ts_cord_block_begin(track_t *t, uint32_t ti);
static void ts_cord_block_end(track_t *t, uint32_t ti);
static int32_t ts_cord_gen_val(uint32_t ti, uint32_t dst, int32_t base, int32_t lo, int32_t hi);
static void ts_longform_play(void);
static void ts_longform_tick(uint32_t n);
static void ts_longform_bar(uint32_t bar_idx);
static int  ts_energy_allow_hit(uint32_t ti, int is_chord, uint8_t *vel);
static void ts_land_push(uint32_t ti, uint8_t note, uint8_t vel);
static void ts_gen_step(track_t *t, uint32_t ti, uint32_t step_idx, step_t *out);
static void ts_step_post_process(track_t *t, uint32_t ti, uint32_t idx, step_t *s);
static void ts_note_in(uint32_t ti, uint8_t note, uint8_t vel);
static uint32_t ts_seq_next_idx(uint32_t ti, uint32_t idx, uint32_t len);
static uint32_t ts_print_to_steps(uint32_t ti, uint32_t bars);
static void ts_generate_piece(void);
static void ts_generate_swap(void);
static int  ts_has_active_gen(uint32_t ti);
static void ts_reset_track_seed(uint32_t ti);
static void ts_note_off(uint32_t ti, uint8_t note);
static int  ts_live_guide(uint32_t ti, uint8_t *out_note, uint8_t *out_vel, uint8_t *out_cnt);
static uint8_t ts_snap_to_scale(const track_t *t, int32_t note);
static void ts_hybrid_step(track_t *t, uint32_t ti, uint32_t idx, const step_t *sk_s, step_t *out, int *skip_hit);
static uint32_t ts_commit_to_steps(uint32_t ti, uint32_t bars, uint32_t prt_mode);
static void ts_form_clear(uint32_t ti);
static void ts_key_link_sync(uint32_t src_ti);
static uint32_t ts_sub_at(uint32_t ti, uint32_t step_idx);
static uint32_t ts_nl_dur_32nds(uint32_t ti, uint32_t step_idx, uint8_t note, uint8_t held);
static uint8_t ts_ch_rep_get(uint32_t pos);
static void ts_ch_rep_set(uint32_t pos, uint8_t val);

#endif /* UNLEASHED_TS_STATE_H */
