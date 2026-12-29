/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Theoretical Generative Sequencer Algorithms (Clean-Room Implementation):
 *   1. TONNETZ  - Neo-Riemannian P/L/R/N/S/H Triad Transform Graph on 12-TET lattice
 *   2. L-SYSTEM - Aristid Lindenmayer Parallel Rewriting Turtle Grammar (1D/2D)
 *   3. TINTIN   - Arvo Part Tintinnabuli 2-Voice (M-voice contour + T-voice triad) */
#ifndef UNLEASHED_SEQ_GEN_THEORY_C
#define UNLEASHED_SEQ_GEN_THEORY_C

#include <stdint.h>

/* ============================================================================
 * Configuration State & Visualizer Telemetry Buffers
 * ============================================================================ */
typedef struct {
    uint8_t inited;

    /* 1. TONNETZ: Neo-Riemannian Triad Graph */
    uint8_t tn_root;     /* 0..11 starting pitch class */
    uint8_t tn_quality;  /* 0=MAJ, 1=MIN */
    uint8_t tn_rule;     /* 0=P/L/R, 1=PL/RP/LR, 2=HEXATON, 3=RANDOM WALK, 4=CYCLE-3, 5=ORB */
    uint8_t tn_dens;     /* 1..100 % */
    uint8_t tn_oct;      /* 1..5 base octave */
    uint8_t tn_voicing;  /* 0=CLOSE, 1=OPEN, 2=DROP2, 3=ARP */
    uint8_t tn_steps;    /* 4..32 path length */
    uint8_t tn_seed;     /* 1..127 */

    /* 2. L-SYSTEM: Lindenmayer Turtle Grammar */
    uint8_t ls_axiom;    /* 0=F+F-F, 1=MF+S, 2=KOCH, 3=CANTOR, 4=ALGAE, 5=PENT */
    uint8_t ls_gen;      /* 1..4 rewriting generations */
    uint8_t ls_angle;    /* 1..7 scale degree turn angle */
    uint8_t ls_dens;     /* 1..100 % */
    uint8_t ls_oct;      /* 1..5 base octave */
    uint8_t ls_tie_pct;  /* 0..100 % */
    uint8_t ls_seed;     /* 1..127 */

    /* 3. TINTIN: Arvo Part Tintinnabuli */
    uint8_t tt_mode;     /* 0=SUPER1, 1=INF1, 2=ALT1, 3=INF2, 4=MIRROR, 5=ORGANUM */
    uint8_t tt_m_dir;    /* 0=UP, 1=DOWN, 2=ARCH, 3=PENDULUM, 4=CANTUS */
    uint8_t tt_t_chord;  /* 0=TONIC, 1=SUBDOM, 2=DOMINANT, 3=MINOR */
    uint8_t tt_oct;      /* 1..5 base octave */
    uint8_t tt_dens;     /* 1..100 % */
    uint8_t tt_seed;     /* 1..127 */
} sgen_theory_cfg_t;

static sgen_theory_cfg_t sgen_th;

/* Op codes recorded in sgen_tn_ops[] */
enum {
    SGEN_TN_OP_INIT = 0,
    SGEN_TN_OP_P    = 'P',
    SGEN_TN_OP_L    = 'L',
    SGEN_TN_OP_R    = 'R',
    SGEN_TN_OP_N    = 'N',
    SGEN_TN_OP_S    = 'S',
    SGEN_TN_OP_H    = 'H'
};

enum {
    SGEN_TN_RULE_PLR = 0,
    SGEN_TN_RULE_COMPOUND,
    SGEN_TN_RULE_HEXATON,
    SGEN_TN_RULE_RANDWALK,
    SGEN_TN_RULE_CYCLE3,
    SGEN_TN_RULE_ORB
};

enum {
    SGEN_TN_VOIC_CLOSE = 0,
    SGEN_TN_VOIC_OPEN,
    SGEN_TN_VOIC_DROP2,
    SGEN_TN_VOIC_ARP
};

enum {
    SGEN_LS_F_PLUS_F = 0,
    SGEN_LS_MF_S,
    SGEN_LS_KOCH,
    SGEN_LS_CANTOR,
    SGEN_LS_ALGAE,
    SGEN_LS_PENT
};

enum {
    SGEN_TT_SUPER1 = 0,
    SGEN_TT_INF1,
    SGEN_TT_ALT1,
    SGEN_TT_INF2,
    SGEN_TT_MIRROR,
    SGEN_TT_ORGANUM
};

enum {
    SGEN_TT_DIR_UP = 0,
    SGEN_TT_DIR_DOWN,
    SGEN_TT_DIR_ARCH,
    SGEN_TT_DIR_PENDULUM,
    SGEN_TT_DIR_CANTUS
};

enum {
    SGEN_TT_CH_TONIC = 0,
    SGEN_TT_CH_SUBDOM,
    SGEN_TT_CH_DOMINANT,
    SGEN_TT_CH_MINOR
};

/* Live telemetry arrays for OLED/Android visualizers */
static uint8_t sgen_tn_triads[32][3]; /* Pitch classes 0..11 of each Tonnetz triad */
static uint8_t sgen_tn_ops[32];       /* Transform op ('P','L','R','N','S','H' or 0 at start) */
static uint8_t sgen_tn_qual[32];      /* 0=MAJ, 1=MIN for each Tonnetz triad */
static uint8_t sgen_tn_count;         /* Active triad path length (4..32) */

static char    sgen_ls_syms[32];      /* First 32 symbols of expanded L-system string */
static uint16_t sgen_ls_exp_len;      /* Expanded symbol buffer length (1..128) */

static uint8_t sgen_tt_m[32];         /* M-voice MIDI notes (0 on rest) */
static uint8_t sgen_tt_t[32];         /* T-voice MIDI notes (0 on rest) */

/* ============================================================================
 * Self-Contained Helpers (compatible with seq.c or standalone tests)
 * ============================================================================ */
static inline int32_t sgen_th_clamp(int32_t v, int32_t lo, int32_t hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline uint32_t sgen_th_xorshift(uint32_t *st)
{
    uint32_t x = *st ? *st : 0xA341316Cu;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return x;
}

static inline void sgen_th_zero_step(step_t *s)
{
    step_t z = {0};
    *s = z;
}

static inline int sgen_th_is_drum(const track_t *t)
{
    if (!t) return 0;
#ifdef UNLEASHED_SEQ_GEN_H
    return drum_track(t);
#else
    return t->eng_req == ENGI_DRUM || t->eng_req == ENGI_DRUMX || t->eng_req == ENGI_HEX;
#endif
}

static uint32_t sgen_th_mode_of_scale(int32_t scl)
{
    static const uint8_t M[23] = {
        0, 1, 0, 2, 4, 0, 1, 0, 3, 1, 5, 2, 0, 0, 0, 0,
        3, 2, 1, 2, 3, 2, 0
    };
    uint32_t idx = (scl < 0) ? 0u : ((uint32_t)scl < 23u ? (uint32_t)scl : 0u);
    return M[idx];
}

static uint8_t sgen_th_scale_note(uint32_t root, uint32_t mode, int32_t deg, int32_t base_oct)
{
    static const uint8_t MODES[6][7] = {
        {0, 2, 3, 5, 7, 8, 10},  /* 0: Natural Minor */
        {0, 2, 4, 5, 7, 9, 11},  /* 1: Major */
        {0, 2, 3, 5, 7, 9, 10},  /* 2: Dorian */
        {0, 1, 3, 5, 7, 8, 10},  /* 3: Phrygian */
        {0, 2, 4, 5, 7, 9, 10},  /* 4: Mixolydian */
        {0, 2, 3, 5, 7, 8, 11},  /* 5: Harmonic Minor */
    };
    int32_t o = deg >= 0 ? deg / 7 : -((6 - deg) / 7);
    int32_t idx = deg - 7 * o;
    int32_t semi = (int32_t)(root % 12u) + 12 * (base_oct + 1 + o) + (int32_t)MODES[mode % 6u][idx];
    return (uint8_t)sgen_th_clamp(semi, 24, 108);
}

static void sgen_th_mark_active(track_t *t)
{
    uint32_t i, len;
    uint8_t any = 0u;
    if (!t) return;
    len = (uint32_t)sgen_th_clamp(t->p[P_SLEN], 1, (int32_t)NSTEP);
    for (i = 0u; i < len; i++) {
        if (t->step[i].time == ST_NOTE && (t->step[i].n || t->step[i].hit)) {
            any = 1u;
            break;
        }
    }
    t->seq_active = any;
}

static uint32_t sgen_th_resolve_target(track_t *t, step_t *dst_steps, uint32_t max_steps, step_t **out_steps)
{
    uint32_t len;
    if (dst_steps) {
        if (max_steps > 0u)
            len = (uint32_t)sgen_th_clamp((int32_t)max_steps, 1, (int32_t)NSTEP);
        else if (t)
            len = (uint32_t)sgen_th_clamp(t->p[P_SLEN], 1, (int32_t)NSTEP);
        else
            len = 16u;
        *out_steps = dst_steps;
    } else {
        if (!t) {
            *out_steps = (step_t *)0;
            return 0u;
        }
        if (max_steps > 0u)
            len = (uint32_t)sgen_th_clamp((int32_t)max_steps, 1, (int32_t)NSTEP);
        else
            len = (uint32_t)sgen_th_clamp(t->p[P_SLEN], 1, (int32_t)NSTEP);
        t->p[P_SLEN] = (int16_t)len;
        *out_steps = t->step;
    }
    return len;
}

static void sgen_th_ensure_defaults(void)
{
    if (!sgen_th.inited) {
        sgen_th.tn_root    = 0u;
        sgen_th.tn_quality = 0u;
        sgen_th.tn_rule    = SGEN_TN_RULE_PLR;
        sgen_th.tn_dens    = 85u;
        sgen_th.tn_oct     = 3u;
        sgen_th.tn_voicing = SGEN_TN_VOIC_CLOSE;
        sgen_th.tn_steps   = 16u;
        sgen_th.tn_seed    = 1u;

        sgen_th.ls_axiom   = SGEN_LS_F_PLUS_F;
        sgen_th.ls_gen     = 3u;
        sgen_th.ls_angle   = 1u;
        sgen_th.ls_dens    = 80u;
        sgen_th.ls_oct     = 3u;
        sgen_th.ls_tie_pct = 20u;
        sgen_th.ls_seed    = 1u;

        sgen_th.tt_mode    = SGEN_TT_SUPER1;
        sgen_th.tt_m_dir   = SGEN_TT_DIR_ARCH;
        sgen_th.tt_t_chord = SGEN_TT_CH_TONIC;
        sgen_th.tt_oct     = 3u;
        sgen_th.tt_dens    = 80u;
        sgen_th.tt_seed    = 1u;

        sgen_th.inited     = 1u;
    }
    sgen_th.tn_root    = (uint8_t)(sgen_th.tn_root % 12u);
    sgen_th.tn_quality = (uint8_t)(sgen_th.tn_quality & 1u);
    sgen_th.tn_rule    = (uint8_t)(sgen_th.tn_rule % 6u);
    sgen_th.tn_dens    = (uint8_t)sgen_th_clamp((int32_t)sgen_th.tn_dens, 1, 100);
    sgen_th.tn_oct     = (uint8_t)sgen_th_clamp((int32_t)sgen_th.tn_oct, 1, 5);
    sgen_th.tn_voicing = (uint8_t)(sgen_th.tn_voicing & 3u);
    sgen_th.tn_steps   = (uint8_t)sgen_th_clamp((int32_t)sgen_th.tn_steps, 4, 32);
    sgen_th.tn_seed    = (uint8_t)sgen_th_clamp((int32_t)sgen_th.tn_seed, 1, 127);

    sgen_th.ls_axiom   = (uint8_t)(sgen_th.ls_axiom % 6u);
    sgen_th.ls_gen     = (uint8_t)sgen_th_clamp((int32_t)sgen_th.ls_gen, 1, 4);
    sgen_th.ls_angle   = (uint8_t)sgen_th_clamp((int32_t)sgen_th.ls_angle, 1, 7);
    sgen_th.ls_dens    = (uint8_t)sgen_th_clamp((int32_t)sgen_th.ls_dens, 1, 100);
    sgen_th.ls_oct     = (uint8_t)sgen_th_clamp((int32_t)sgen_th.ls_oct, 1, 5);
    sgen_th.ls_tie_pct = (uint8_t)sgen_th_clamp((int32_t)sgen_th.ls_tie_pct, 0, 100);
    sgen_th.ls_seed    = (uint8_t)sgen_th_clamp((int32_t)sgen_th.ls_seed, 1, 127);

    sgen_th.tt_mode    = (uint8_t)(sgen_th.tt_mode % 6u);
    sgen_th.tt_m_dir   = (uint8_t)(sgen_th.tt_m_dir % 5u);
    sgen_th.tt_t_chord = (uint8_t)(sgen_th.tt_t_chord & 3u);
    sgen_th.tt_oct     = (uint8_t)sgen_th_clamp((int32_t)sgen_th.tt_oct, 1, 5);
    sgen_th.tt_dens    = (uint8_t)sgen_th_clamp((int32_t)sgen_th.tt_dens, 1, 100);
    sgen_th.tt_seed    = (uint8_t)sgen_th_clamp((int32_t)sgen_th.tt_seed, 1, 127);
}

/* ============================================================================
 * 1. TONNETZ — Neo-Riemannian P/L/R/N/S/H Triad Transform Graph
 * ============================================================================ */
static void sgen_tn_apply_op(uint8_t *root_pc, uint8_t *is_min, uint8_t op)
{
    uint8_t r = (uint8_t)(*root_pc % 12u);
    uint8_t m = (uint8_t)(*is_min & 1u);
    switch (op) {
    case SGEN_TN_OP_P: /* Parallel: {r, r+4, r+7} <-> {r, r+3, r+7} */
        *is_min = (uint8_t)(m ^ 1u);
        break;
    case SGEN_TN_OP_L: /* Leittonwechsel: (r,M)->(r+4,m), (r,m)->(r+8,M) */
        *root_pc = (uint8_t)((r + (m ? 8u : 4u)) % 12u);
        *is_min  = (uint8_t)(m ^ 1u);
        break;
    case SGEN_TN_OP_R: /* Relative: (r,M)->(r+9,m), (r,m)->(r+3,M) */
        *root_pc = (uint8_t)((r + (m ? 3u : 9u)) % 12u);
        *is_min  = (uint8_t)(m ^ 1u);
        break;
    case SGEN_TN_OP_N: /* Nebenverwandt (RLP): (r,M)->(r+5,m), (r,m)->(r+7,M) */
        *root_pc = (uint8_t)((r + (m ? 7u : 5u)) % 12u);
        *is_min  = (uint8_t)(m ^ 1u);
        break;
    case SGEN_TN_OP_S: /* Slide (LPR): (r,M)->(r+1,m), (r,m)->(r+11,M) */
        *root_pc = (uint8_t)((r + (m ? 11u : 1u)) % 12u);
        *is_min  = (uint8_t)(m ^ 1u);
        break;
    case SGEN_TN_OP_H: /* Hexatonic Pole (LPL): (r,M)->(r+8,m), (r,m)->(r+4,M) */
        *root_pc = (uint8_t)((r + (m ? 4u : 8u)) % 12u);
        *is_min  = (uint8_t)(m ^ 1u);
        break;
    default:
        break;
    }
}

static uint8_t sgen_tn_pick_op(uint8_t rule, uint32_t step_idx, uint8_t prev_op, uint32_t *rng)
{
    static const uint8_t OPS_PLR[3]  = {SGEN_TN_OP_P, SGEN_TN_OP_L, SGEN_TN_OP_R};
    static const uint8_t OPS_COMP[6] = {SGEN_TN_OP_P, SGEN_TN_OP_L, SGEN_TN_OP_R,
                                        SGEN_TN_OP_P, SGEN_TN_OP_L, SGEN_TN_OP_R};
    static const uint8_t OPS_ALL[6]  = {SGEN_TN_OP_P, SGEN_TN_OP_L, SGEN_TN_OP_R,
                                        SGEN_TN_OP_N, SGEN_TN_OP_S, SGEN_TN_OP_H};
    static const uint8_t OPS_ORB[6]  = {SGEN_TN_OP_N, SGEN_TN_OP_S, SGEN_TN_OP_L,
                                        SGEN_TN_OP_H, SGEN_TN_OP_P, SGEN_TN_OP_R};
    uint8_t op;
    switch (rule) {
    case SGEN_TN_RULE_PLR: {
        uint32_t idx = (step_idx + (sgen_th_xorshift(rng) & 1u)) % 3u;
        op = OPS_PLR[idx];
        if (op == prev_op) op = OPS_PLR[(idx + 1u) % 3u];
        return op;
    }
    case SGEN_TN_RULE_COMPOUND:
        /* PL / RP / LR pair chains */
        return OPS_COMP[(step_idx - 1u) % 6u];
    case SGEN_TN_RULE_HEXATON:
        /* Cohn Hexatonic 6-cycle: alternating L and P */
        return (step_idx & 1u) ? SGEN_TN_OP_L : SGEN_TN_OP_P;
    case SGEN_TN_RULE_RANDWALK: {
        uint32_t k = sgen_th_xorshift(rng) % 6u;
        op = OPS_ALL[k];
        if (op == prev_op) op = OPS_ALL[(k + 1u) % 6u];
        return op;
    }
    case SGEN_TN_RULE_CYCLE3:
        /* Minor-3rd octatonic cycle: alternating P and R */
        return (step_idx & 1u) ? SGEN_TN_OP_P : SGEN_TN_OP_R;
    case SGEN_TN_RULE_ORB:
    default: {
        uint32_t k = (step_idx + (sgen_th_xorshift(rng) % 3u)) % 6u;
        op = OPS_ORB[k];
        if (op == prev_op) op = OPS_ORB[(k + 1u) % 6u];
        return op;
    }
    }
}

static void sgen_run_tonnetz(track_t *t, step_t *dst_steps, uint32_t max_steps)
{
    step_t *out = (step_t *)0;
    uint32_t len, i, n_triads, prev_ti = 0xFFFFFFFFu;
    uint8_t cur_root, cur_min, prev_op = 0u;
    uint32_t rng;
    int is_drum = sgen_th_is_drum(t);
    int any = 0;

    sgen_th_ensure_defaults();
    len = sgen_th_resolve_target(t, dst_steps, max_steps, &out);
    if (!out || len == 0u) return;

    cur_root = (uint8_t)(sgen_th.tn_root % 12u);
    cur_min  = (uint8_t)(sgen_th.tn_quality & 1u);
    n_triads = (uint32_t)sgen_th_clamp((int32_t)sgen_th.tn_steps, 4, 32);
    rng = 0x704E545Au ^ ((uint32_t)sgen_th.tn_seed * 2654435761u) ^
          ((uint32_t)sgen_th.tn_rule << 12) ^ ((uint32_t)cur_root << 4);

    for (i = 0u; i < 32u; i++) {
        sgen_tn_triads[i][0] = 0u;
        sgen_tn_triads[i][1] = 0u;
        sgen_tn_triads[i][2] = 0u;
        sgen_tn_ops[i]       = 0u;
        sgen_tn_qual[i]      = 0u;
    }
    sgen_tn_count = (uint8_t)n_triads;

    /* Build the Neo-Riemannian Tonnetz path of n_triads triads */
    for (i = 0u; i < n_triads; i++) {
        if (i == 0u) {
            sgen_tn_ops[0] = SGEN_TN_OP_INIT;
        } else {
            uint8_t op = sgen_tn_pick_op(sgen_th.tn_rule, i, prev_op, &rng);
            sgen_tn_apply_op(&cur_root, &cur_min, op);
            sgen_tn_ops[i] = op;
            prev_op = op;
        }
        sgen_tn_qual[i]      = cur_min;
        sgen_tn_triads[i][0] = cur_root;
        sgen_tn_triads[i][1] = (uint8_t)((cur_root + (cur_min ? 3u : 4u)) % 12u);
        sgen_tn_triads[i][2] = (uint8_t)((cur_root + 7u) % 12u);
    }

    /* Render Tonnetz triads onto steps */
    for (i = 0u; i < len; i++) {
        step_t *s = &out[i];
        uint32_t ti = (n_triads <= len) ? ((i * n_triads) / len) : (i % n_triads);
        uint32_t dens_roll = sgen_th_xorshift(&rng) % 100u;
        int is_onset = (i == 0u) || (ti != prev_ti);
        int fire = (i == 0u) || (dens_roll < (uint32_t)sgen_th.tn_dens);

        sgen_th_zero_step(s);

        if (is_drum) {
            if (fire) {
                uint8_t op = sgen_tn_ops[ti];
                uint8_t hit = 0u;
                if (is_onset) hit |= (uint8_t)(1u << DV_KICK);
                if (op == SGEN_TN_OP_L || op == SGEN_TN_OP_R)
                    hit |= (uint8_t)(1u << DV_SNARE);
                else if (op == SGEN_TN_OP_N || op == SGEN_TN_OP_S || op == SGEN_TN_OP_H)
                    hit |= (uint8_t)(1u << DV_CLAP);
                else
                    hit |= (uint8_t)(1u << DV_HATC);
                if (sgen_tn_qual[ti]) hit |= (uint8_t)(1u << (DV_TOM + (sgen_tn_triads[ti][0] & 1u)));
                s->time = ST_NOTE;
                s->hit  = hit;
                if (is_onset) s->acc = (uint8_t)(1u << DV_KICK);
                s->vel  = is_onset ? 114u : 88u;
                any = 1;
            } else {
                s->time = ST_REST;
            }
        } else {
            uint8_t pc0 = sgen_tn_triads[ti][0];
            uint8_t pc1 = sgen_tn_triads[ti][1];
            uint8_t pc2 = sgen_tn_triads[ti][2];
            int32_t base_midi = 12 * ((int32_t)sgen_th.tn_oct + 1) + (int32_t)pc0;
            int32_t n0 = base_midi;
            int32_t n1 = base_midi + (int32_t)((pc1 - pc0 + 12u) % 12u);
            int32_t n2 = base_midi + (int32_t)((pc2 - pc0 + 12u) % 12u);

            if (sgen_th.tn_voicing == SGEN_TN_VOIC_ARP) {
                if (fire) {
                    int32_t arp_notes[3];
                    arp_notes[0] = n0;
                    arp_notes[1] = n1;
                    arp_notes[2] = n2;
                    s->time    = ST_NOTE;
                    s->n       = 1u;
                    s->note[0] = (uint8_t)sgen_th_clamp(arp_notes[i % 3u], 24, 108);
                    s->vel     = is_onset ? 112u : 90u;
                    if (is_onset) s->flags |= SF_ACCENT;
                    any = 1;
                } else {
                    s->time = ST_REST;
                }
            } else if (!is_onset && fire && dens_roll >= (uint32_t)(sgen_th.tn_dens >> 1)) {
                /* Hold sustained triad across multi-step chord spans */
                s->time = ST_TIE;
            } else if (fire) {
                int32_t v0 = n0, v1 = n1, v2 = n2;
                if (sgen_th.tn_voicing == SGEN_TN_VOIC_OPEN) {
                    v0 = n0;
                    v1 = n2;
                    v2 = n1 + 12;
                } else if (sgen_th.tn_voicing == SGEN_TN_VOIC_DROP2) {
                    v0 = n1 - 12;
                    v1 = n0;
                    v2 = n2;
                }
                s->time    = ST_NOTE;
                s->n       = 3u;
                s->note[0] = (uint8_t)sgen_th_clamp(v0, 24, 108);
                s->note[1] = (uint8_t)sgen_th_clamp(v1, 24, 108);
                s->note[2] = (uint8_t)sgen_th_clamp(v2, 24, 108);
                s->vel     = is_onset ? 110u : 88u;
                if (i == 0u) s->flags |= SF_ACCENT;
                any = 1;
            } else {
                s->time = ST_REST;
            }
        }
        prev_ti = ti;
    }

    if (!any) {
        out[0].time = ST_NOTE;
        if (is_drum) {
            out[0].hit = (uint8_t)(1u << DV_KICK);
        } else {
            out[0].n       = 1u;
            out[0].note[0] = (uint8_t)sgen_th_clamp(12 * ((int32_t)sgen_th.tn_oct + 1) + (int32_t)sgen_tn_triads[0][0], 24, 108);
        }
        out[0].vel = 104u;
    }

    if (!dst_steps && t)
        sgen_th_mark_active(t);
}

/* ============================================================================
 * 2. L-SYSTEM — Lindenmayer Parallel Rewriting Turtle Grammar (max 128 tokens)
 * ============================================================================ */
static uint32_t sgen_ls_append(char *dst, uint32_t pos, uint32_t cap, const char *src)
{
    while (*src && pos < cap)
        dst[pos++] = *src++;
    return pos;
}

static uint32_t sgen_ls_expand(uint8_t axiom_id, uint8_t gens, char *out_buf, uint32_t cap)
{
    char buf_a[128], buf_b[128];
    const char *init_str;
    uint32_t cur_len = 0u, g, i;

    switch (axiom_id % 6u) {
    case SGEN_LS_F_PLUS_F: init_str = "F+F-F"; break;
    case SGEN_LS_MF_S:     init_str = "F+X-F"; break;
    case SGEN_LS_KOCH:     init_str = "F-F-F"; break;
    case SGEN_LS_CANTOR:   init_str = "F"; break;
    case SGEN_LS_ALGAE:    init_str = "F"; break;
    case SGEN_LS_PENT:
    default:               init_str = "F+F+F+F+F"; break;
    }

    cur_len = sgen_ls_append(buf_a, 0u, cap, init_str);

    for (g = 0u; g < gens; g++) {
        uint32_t nxt_len = 0u;
        for (i = 0u; i < cur_len && nxt_len < cap; i++) {
            char ch = buf_a[i];
            if (ch == 'F') {
                switch (axiom_id % 6u) {
                case SGEN_LS_F_PLUS_F: nxt_len = sgen_ls_append(buf_b, nxt_len, cap, "F[+F]-F"); break;
                case SGEN_LS_MF_S:     nxt_len = sgen_ls_append(buf_b, nxt_len, cap, "F+F"); break;
                case SGEN_LS_KOCH:     nxt_len = sgen_ls_append(buf_b, nxt_len, cap, "F+F--F+F"); break;
                case SGEN_LS_CANTOR:   nxt_len = sgen_ls_append(buf_b, nxt_len, cap, "FXF"); break;
                case SGEN_LS_ALGAE:    nxt_len = sgen_ls_append(buf_b, nxt_len, cap, "F+X"); break;
                case SGEN_LS_PENT:
                default:               nxt_len = sgen_ls_append(buf_b, nxt_len, cap, "F[+F]F[-F]F"); break;
                }
            } else if (ch == 'X') {
                switch (axiom_id % 6u) {
                case SGEN_LS_F_PLUS_F: nxt_len = sgen_ls_append(buf_b, nxt_len, cap, "F+X"); break;
                case SGEN_LS_MF_S:     nxt_len = sgen_ls_append(buf_b, nxt_len, cap, "F[+X]-F[X]"); break;
                case SGEN_LS_CANTOR:   nxt_len = sgen_ls_append(buf_b, nxt_len, cap, "XXX"); break;
                case SGEN_LS_ALGAE:    nxt_len = sgen_ls_append(buf_b, nxt_len, cap, "F-"); break;
                default:               nxt_len = sgen_ls_append(buf_b, nxt_len, cap, "X"); break;
                }
            } else {
                buf_b[nxt_len++] = ch;
            }
        }
        for (i = 0u; i < nxt_len; i++)
            buf_a[i] = buf_b[i];
        cur_len = nxt_len;
        if (cur_len >= cap) break;
    }

    for (i = 0u; i < cur_len && i < cap; i++)
        out_buf[i] = buf_a[i];
    return cur_len;
}

static void sgen_run_lsys(track_t *t, step_t *dst_steps, uint32_t max_steps)
{
    step_t *out = (step_t *)0;
    uint32_t len, i, exp_len, sym_idx = 0u;
    char exp_buf[512];
    uint32_t root = t ? (uint32_t)sgen_th_clamp(t->p[P_ROOT], 0, 11) : 0u;
    uint32_t mode = t ? sgen_th_mode_of_scale(t->p[P_SCALE]) : 0u;
    int is_drum = sgen_th_is_drum(t);
    int32_t base_oct, angle;
    int32_t deg, oct_off = 0;
    int32_t stk_deg[16];
    int32_t stk_oct[16];
    uint32_t sp = 0u;
    uint32_t rng;
    int any = 0;

    sgen_th_ensure_defaults();
    len = sgen_th_resolve_target(t, dst_steps, max_steps, &out);
    if (!out || len == 0u) return;

    base_oct = sgen_th_clamp((int32_t)sgen_th.ls_oct, 1, 5);
    angle    = sgen_th_clamp((int32_t)sgen_th.ls_angle, 1, 7);
    rng      = 0x4C535953u ^ ((uint32_t)sgen_th.ls_seed * 2654435761u) ^
               ((uint32_t)sgen_th.ls_axiom << 8) ^ ((uint32_t)sgen_th.ls_gen << 16);
    deg      = (int32_t)(sgen_th.ls_seed % 7u);

    exp_len = sgen_ls_expand(sgen_th.ls_axiom, sgen_th.ls_gen, exp_buf, 512u);
    if (exp_len == 0u) {
        exp_buf[0] = 'F';
        exp_len = 1u;
    }
    sgen_ls_exp_len = (uint16_t)exp_len;
    for (i = 0u; i < 32u; i++)
        sgen_ls_syms[i] = (i < exp_len) ? exp_buf[i] : 0;

    for (i = 0u; i < len; i++) {
        step_t *s = &out[i];
        char emitted = 'F';
        uint32_t guard = exp_len + 16u;

        sgen_th_zero_step(s);

        /* Advance turtle through state-mutating symbols until an emit symbol ('F' or 'X') */
        while (guard--) {
            char c = exp_buf[sym_idx % exp_len];
            sym_idx = (sym_idx + 1u) % exp_len;
            if (c == '+') {
                deg += angle;
                while (deg >= 7) { deg -= 7; if (oct_off < 2) oct_off++; }
            } else if (c == '-') {
                deg -= angle;
                while (deg < 0) { deg += 7; if (oct_off > -1) oct_off--; }
            } else if (c == '[') {
                if (sp < 16u) {
                    stk_deg[sp] = deg;
                    stk_oct[sp] = oct_off;
                    sp++;
                }
            } else if (c == ']') {
                if (sp > 0u) {
                    sp--;
                    deg     = stk_deg[sp];
                    oct_off = stk_oct[sp];
                }
            } else if (c == 'F' || c == 'X') {
                emitted = c;
                break;
            }
        }

        if (emitted == 'X') {
            /* Cantor/Fibonacci gap: TIE or REST */
            if (i > 0u && out[i - 1u].time == ST_NOTE &&
                (sgen_th_xorshift(&rng) % 100u) < (uint32_t)sgen_th.ls_tie_pct) {
                s->time = ST_TIE;
            } else {
                s->time = ST_REST;
            }
            continue;
        }

        /* 'F' step: apply density & Cantor/tie gating */
        if (i > 0u && (sgen_th_xorshift(&rng) % 100u) >= (uint32_t)sgen_th.ls_dens) {
            if (out[i - 1u].time == ST_NOTE &&
                (sgen_th_xorshift(&rng) % 100u) < (uint32_t)sgen_th.ls_tie_pct) {
                s->time = ST_TIE;
            } else {
                s->time = ST_REST;
            }
            continue;
        }

        if (is_drum) {
            static const uint8_t LS_LANES[5] = {DV_KICK, DV_SNARE, DV_HATC, DV_TOM, DV_RIM};
            uint8_t lane = LS_LANES[(uint32_t)sgen_th_clamp(deg, 0, 12) % 5u];
            uint8_t hit = (uint8_t)(1u << lane);
            if (i == 0u) hit |= (uint8_t)(1u << DV_KICK);
            if (sp > 0u) hit |= (uint8_t)(1u << DV_HATO);
            s->time = ST_NOTE;
            s->hit  = hit;
            if (sp > 0u || i == 0u) s->acc = (uint8_t)(1u << lane);
            s->vel  = (uint8_t)(sp > 0u ? 116u : 94u);
            any = 1;
        } else {
            uint8_t note = sgen_th_scale_note(root, mode, deg, base_oct + oct_off);
            s->time    = ST_NOTE;
            s->n       = 1u;
            s->note[0] = note;
            s->vel     = (uint8_t)(sp > 0u ? 114u : ((i & 3u) == 0u ? 106u : 88u));
            if (sp > 0u && (i & 1u) == 0u) s->flags |= SF_ACCENT;
            any = 1;
        }
    }

    if (!any) {
        out[0].time = ST_NOTE;
        if (is_drum) out[0].hit = (uint8_t)(1u << DV_KICK);
        else { out[0].n = 1u; out[0].note[0] = sgen_th_scale_note(root, mode, 0, base_oct); }
        out[0].vel = 104u;
    }

    if (!dst_steps && t)
        sgen_th_mark_active(t);
}

/* ============================================================================
 * 3. TINTIN — Arvo Part Tintinnabuli (M-voice contour + T-voice triad)
 * ============================================================================ */
static void sgen_tt_build_triad_pcs(uint32_t root, uint32_t mode, uint8_t t_chord, uint8_t out_pcs[3])
{
    static const int8_t CHORD_DEG[3][3] = {
        {0, 2, 4}, /* TONIC */
        {3, 5, 0}, /* SUBDOM */
        {4, 6, 1}  /* DOMINANT */
    };
    if ((t_chord & 3u) == SGEN_TT_CH_MINOR) {
        out_pcs[0] = (uint8_t)(root % 12u);
        out_pcs[1] = (uint8_t)((root + 3u) % 12u);
        out_pcs[2] = (uint8_t)((root + 7u) % 12u);
    } else {
        uint32_t c = (uint32_t)(t_chord & 3u);
        out_pcs[0] = (uint8_t)(sgen_th_scale_note(root, mode, CHORD_DEG[c][0], 3) % 12u);
        out_pcs[1] = (uint8_t)(sgen_th_scale_note(root, mode, CHORD_DEG[c][1], 3) % 12u);
        out_pcs[2] = (uint8_t)(sgen_th_scale_note(root, mode, CHORD_DEG[c][2], 3) % 12u);
    }
}

static uint32_t sgen_tt_collect_candidates(const uint8_t pcs[3], int only_fifth_root, uint8_t cands[36])
{
    uint32_t n = 0u;
    int32_t m;
    for (m = 24; m <= 108 && n < 36u; m++) {
        uint8_t pc = (uint8_t)(m % 12);
        if (only_fifth_root) {
            if (pc == pcs[0] || pc == pcs[2])
                cands[n++] = (uint8_t)m;
        } else {
            if (pc == pcs[0] || pc == pcs[1] || pc == pcs[2])
                cands[n++] = (uint8_t)m;
        }
    }
    return n;
}

static uint8_t sgen_tt_find_t_note(uint8_t m_note, int32_t m_delta, uint8_t tt_mode,
                                   uint32_t note_idx, const uint8_t pcs[3], int32_t *mirror_idx)
{
    uint8_t cands[36];
    uint32_t nc, k;
    int only_5 = (tt_mode == SGEN_TT_ORGANUM);

    nc = sgen_tt_collect_candidates(pcs, only_5, cands);
    if (nc == 0u) return m_note;

    /* Find partition: last index strictly < m_note, first index strictly > m_note */
    int32_t below = -1, above = -1;
    for (k = 0u; k < nc; k++) {
        if (cands[k] < m_note) below = (int32_t)k;
        else if (cands[k] > m_note && above < 0) { above = (int32_t)k; break; }
    }

    switch (tt_mode) {
    case SGEN_TT_SUPER1:
        return (above >= 0) ? cands[above] : cands[nc - 1u];
    case SGEN_TT_INF1:
        return (below >= 0) ? cands[below] : cands[0];
    case SGEN_TT_ALT1:
        if ((note_idx & 1u) == 0u)
            return (above >= 0) ? cands[above] : cands[nc - 1u];
        else
            return (below >= 0) ? cands[below] : cands[0];
    case SGEN_TT_INF2:
        if (below >= 1) return cands[below - 1];
        return (below >= 0) ? cands[below] : cands[0];
    case SGEN_TT_MIRROR: {
        if (*mirror_idx < 0) {
            *mirror_idx = (above >= 0) ? above : ((below >= 0) ? below : 0);
        } else {
            if (m_delta > 0 && *mirror_idx > 0) (*mirror_idx)--;
            else if (m_delta < 0 && *mirror_idx + 1 < (int32_t)nc) (*mirror_idx)++;
        }
        if (cands[*mirror_idx] == m_note) {
            if (*mirror_idx > 0) return cands[*mirror_idx - 1];
            if (*mirror_idx + 1 < (int32_t)nc) return cands[*mirror_idx + 1];
        }
        return cands[*mirror_idx];
    }
    case SGEN_TT_ORGANUM:
    default:
        if (below >= 0) return cands[below];
        return (above >= 0) ? cands[above] : cands[0];
    }
}

static void sgen_run_tintin(track_t *t, step_t *dst_steps, uint32_t max_steps)
{
    step_t *out = (step_t *)0;
    uint32_t len, i, note_cnt = 0u;
    uint32_t root = t ? (uint32_t)sgen_th_clamp(t->p[P_ROOT], 0, 11) : 0u;
    uint32_t mode = t ? sgen_th_mode_of_scale(t->p[P_SCALE]) : 0u;
    int is_drum = sgen_th_is_drum(t);
    int32_t base_oct, m_deg = 0, prev_deg = 0, mirror_idx = -1;
    uint8_t t_pcs[3];
    uint32_t rng;
    int any = 0;

    sgen_th_ensure_defaults();
    len = sgen_th_resolve_target(t, dst_steps, max_steps, &out);
    if (!out || len == 0u) return;

    base_oct = sgen_th_clamp((int32_t)sgen_th.tt_oct, 1, 5);
    rng = 0x54494E54u ^ ((uint32_t)sgen_th.tt_seed * 2654435761u) ^
          ((uint32_t)sgen_th.tt_mode << 8) ^ ((uint32_t)sgen_th.tt_m_dir << 16);

    sgen_tt_build_triad_pcs(root, mode, sgen_th.tt_t_chord, t_pcs);

    for (i = 0u; i < 32u; i++) {
        sgen_tt_m[i] = 0u;
        sgen_tt_t[i] = 0u;
    }

    for (i = 0u; i < len; i++) {
        step_t *s = &out[i];
        int fire = (i == 0u) || ((sgen_th_xorshift(&rng) % 100u) < (uint32_t)sgen_th.tt_dens);

        sgen_th_zero_step(s);

        /* Stepwise diatonic M-voice contour (zero random dissonant leaps) */
        switch (sgen_th.tt_m_dir % 5u) {
        case SGEN_TT_DIR_UP:
            m_deg = (int32_t)((i + (sgen_th.tt_seed % 3u)) % 8u);
            break;
        case SGEN_TT_DIR_DOWN:
            m_deg = 7 - (int32_t)((i + (sgen_th.tt_seed % 3u)) % 8u);
            break;
        case SGEN_TT_DIR_ARCH: {
            uint32_t half = (len > 1u) ? (len / 2u) : 1u;
            uint32_t pos  = (i <= half) ? i : (len - i);
            m_deg = (int32_t)((pos * 7u) / (half ? half : 1u));
            break;
        }
        case SGEN_TT_DIR_PENDULUM: {
            if (i == 0u) {
                m_deg = 0;
            } else if ((i & 1u) == 0u) {
                m_deg = 0;
            } else {
                int32_t mag = (int32_t)(((i >> 1) % 4u) + 1u);
                m_deg = ((i & 2u) == 0u) ? mag : -mag;
            }
            break;
        }
        case SGEN_TT_DIR_CANTUS:
        default:
            if (i == 0u || i + 1u == len) {
                m_deg = 0;
            } else {
                int32_t step_dir = (sgen_th_xorshift(&rng) & 1u) ? 1 : -1;
                if (m_deg >= 6) step_dir = -1;
                if (m_deg <= -3) step_dir = 1;
                m_deg += step_dir;
            }
            break;
        }

        if (fire) {
            uint8_t m_note = sgen_th_scale_note(root, mode, m_deg, base_oct);
            uint8_t t_note = sgen_tt_find_t_note(m_note, m_deg - prev_deg,
                                                 sgen_th.tt_mode, note_cnt, t_pcs, &mirror_idx);
            if (i < 32u) {
                sgen_tt_m[i] = m_note;
                sgen_tt_t[i] = t_note;
            }
            if (is_drum) {
                uint8_t hit = (uint8_t)((1u << DV_TOM) | (1u << DV_BELL));
                if ((i & 3u) == 0u) hit |= (uint8_t)(1u << DV_KICK);
                s->time = ST_NOTE;
                s->hit  = hit;
                if (i == 0u) s->acc = (uint8_t)(1u << DV_KICK);
                s->vel  = (i & 3u) == 0u ? 108u : 84u;
            } else {
                s->time    = ST_NOTE;
                s->n       = (m_note != t_note) ? 2u : 1u;
                s->note[0] = m_note;
                if (s->n == 2u) s->note[1] = t_note;
                s->vel     = (i & 3u) == 0u ? 106u : 84u;
                if (i == 0u) s->flags |= SF_ACCENT;
            }
            prev_deg = m_deg;
            note_cnt++;
            any = 1;
        } else {
            s->time = ST_REST;
        }
    }

    if (!any) {
        uint8_t m_note = sgen_th_scale_note(root, mode, 0, base_oct);
        uint8_t t_note = sgen_tt_find_t_note(m_note, 0, sgen_th.tt_mode, 0u, t_pcs, &mirror_idx);
        out[0].time = ST_NOTE;
        if (is_drum) {
            out[0].hit = (uint8_t)(1u << DV_KICK);
        } else {
            out[0].n       = (m_note != t_note) ? 2u : 1u;
            out[0].note[0] = m_note;
            if (out[0].n == 2u) out[0].note[1] = t_note;
        }
        out[0].vel = 104u;
    }

    if (!dst_steps && t)
        sgen_th_mark_active(t);
}

#endif /* UNLEASHED_SEQ_GEN_THEORY_C */
