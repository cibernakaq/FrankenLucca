/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Portions Copyright (C) 2011-2021 Emilie Gillet (Mutable Instruments Grids 5x5 drum map, GPL-3.0-or-later;
 *   Marbles Deja Vu stochastic concept, MIT)
 * Portions Copyright (C) 2026 Charles Vestal / djphazer / Ariel Muchnik (TB-3PO acid generator, GPL-3.0)
 * Portions Copyright (C) 2026 Juan Ignacio Antonucci (JIANT FM Harmony composer, GPL-3.0-only)
 *
 * Generative Sequencer Suite (SEQ > GEN, GEN 2 & GEN 3, plus ED_GEN cmd 98 / ED_CRV 87 ns=2):
 *   0: GRIDS  - Mutable Instruments Grids 5x5 topographic drum pattern generator
 *   1: MARBL  - Mutable Instruments Marbles Deja Vu stochastic melody & rhythm generator
 *   2: TB3PO  - TB-3PO Acid 303 line generator (notes, accents, slides, octaves)
 *   3: HARM   - Multi-Track Harmony Composer (BASS + voice-led poly CHRD + motif LEAD + CTR)
 *   4: CA1D   - Wolfram 1D Cellular Automata (Rules 30, 90, 110, 184)
 *   5: EUCMKV - Conditioned Polyrhythmic Euclidean + Markov interval chains
 *   6: CNTRPT - Generative 2-Voice / Multi-Track Counterpoint & Canon */
#ifndef UNLEASHED_SEQ_GEN_H
#define UNLEASHED_SEQ_GEN_H

#include "grids_maps.h"

enum {
    SGEN_GRIDS = 0, SGEN_MARBL, SGEN_TB3PO, SGEN_HARM, SGEN_CA1D, SGEN_EUCMKV, SGEN_CNTRPT,
    SGEN_TONNETZ, SGEN_LSYS, SGEN_TINTIN, SGEN_SIEVES, SGEN_MESSIAEN, SGEN_VOICELDR,
    SGEN_LIFE2D, SGEN_PENDULUM, SGEN_BOIDS, SGEN_RUNGLER, SGEN_GENETIC,
    /* v5.55 Wave 4A Academic Expansion (18..26) */
    SGEN_FACTOR_ORACLE, SGEN_HMM_VITERBI, SGEN_PCFG_HARM, SGEN_WITEK_SYNC,
    SGEN_XRONOMORPH, SGEN_SCHILLINGER, SGEN_HAWKES, SGEN_XENAKIS_CLOUD, SGEN_PINK_1F,
    /* v5.55 Wave 4B Frontier Expansion (27..30) */
    SGEN_MAP_ELITES, SGEN_CHIMERA_SPIKE, SGEN_HILBERT_TONNETZ, SGEN_PETRI_NET,
    /* v5.57 Unified GEN LAB PRO Live Engines (31..39, streamed via Tessera core) */
    SGEN_TS_TURNG, SGEN_TS_BOUNC, SGEN_TS_CNSTL, SGEN_TS_SERIS, SGEN_TS_ANSWR,
    SGEN_TS_MORPH, SGEN_TS_AWAKE, SGEN_TS_QUAD, SGEN_TS_POLY,
    SGEN_N
};

static const char *const N_SGEN[SGEN_N] = {
    "GRIDS", "MARBL", "TB3PO", "HARM", "CA 1D", "EUCMK", "CNTPT",
    "TONNTZ", "L-SYS", "TINTN", "SIEVE", "MESSN", "V-LDR",
    "LIFE2", "PENDL", "BOIDS", "RUNGL", "GENET",
    "ORACL", "VITER", "PCFG", "WITEK", "XRONO", "SCHIL", "HAWKS", "XENAK", "1/F",
    "MAPEL", "CHIMR", "HILBR", "PETRI",
    "TURNG", "BOUNC", "CNSTL", "SERIS", "ANSWR", "MORPH", "AWAKE", "QUAD", "POLY"
};
static const char *const N_HPROG[6] = {"DRONE", "SWAY", "DEEP", "EPIC", "POP", "MOOD"};
static const uint8_t SGEN_CA_RULES[4] = {30u, 90u, 110u, 184u};
static const char *const N_CA_RULE[4] = {"R 30", "R 90", "R 110", "R 184"};
static const char *const N_CP_MOT[4] = {"CONTR", "PARAL", "CANON", "SUSP5"};

/* Per-generator parameters (live state; generated patterns persist in track_t.step[]) */
static struct {
    uint8_t mode;      /* 0..6: SGEN_GRIDS .. SGEN_CNTRPT */
    /* GRIDS */
    uint8_t g_x, g_y, g_fill, g_chaos;
    /* MARBLES */
    uint8_t m_deja, m_bias, m_steps, m_seed;
    /* TB-3PO */
    uint8_t t_dens, t_acc, t_slide, t_oct, t_seed;
    /* HARMONY */
    uint8_t h_prog, h_dens, h_oct, h_seed, h_all;
    uint8_t inited;
    /* GEN 3 Frontier: CA 1D / EUCMKV / CNTRPT */
    uint8_t ca_rule, ca_dens, ca_oct, ca_seed;
    uint8_t em_steps, em_pulses, em_leap, em_seed;
    uint8_t cp_motion, cp_ref, cp_dens, cp_seed;
} sgen;

/* Visualizer telemetry buffers for GEN 3 frontier algorithms */
static uint16_t sgen_ca_hist[16];
static uint32_t sgen_em_pri, sgen_em_sec;
static uint8_t  sgen_em_deg[16];
static uint8_t  sgen_cp_v1[16], sgen_cp_v2[16];

#include "seq_gen_theory.c"
#include "seq_gen_math.c"
#include "seq_gen_spatial.c"
#include "seq_gen_chaos.c"

static void sgen_ensure_defaults(void)
{
    if (!sgen.inited) {
        sgen.mode = SGEN_GRIDS;
        sgen.g_x = 48; sgen.g_y = 64; sgen.g_fill = 76; sgen.g_chaos = 16;
        sgen.m_deja = 80; sgen.m_bias = 64; sgen.m_steps = 88; sgen.m_seed = 1;
        sgen.t_dens = 68; sgen.t_acc = 32; sgen.t_slide = 24; sgen.t_oct = 2; sgen.t_seed = 1;
        sgen.h_prog = 4; /* POP i-bVI-III-bVII */
        sgen.h_dens = 72; sgen.h_oct = 3; sgen.h_seed = 1; sgen.h_all = 1;
        sgen.ca_rule = 0; sgen.ca_dens = 70; sgen.ca_oct = 2; sgen.ca_seed = 1;
        sgen.em_steps = 16; sgen.em_pulses = 7; sgen.em_leap = 45; sgen.em_seed = 1;
        sgen.cp_motion = 0; sgen.cp_ref = 0; sgen.cp_dens = 75; sgen.cp_seed = 1;
        sgen.inited = 1;
    }
    if (sgen.mode >= SGEN_N) sgen.mode = SGEN_GRIDS;
    if (!sgen.ca_oct) sgen.ca_oct = 2u;
    if (!sgen.ca_seed) sgen.ca_seed = 1u;
    if (!sgen.ca_dens) sgen.ca_dens = 70u;
    if (!sgen.em_steps) sgen.em_steps = 16u;
    if (!sgen.em_pulses) sgen.em_pulses = 7u;
    if (!sgen.em_seed) sgen.em_seed = 1u;
    if (!sgen.cp_dens) sgen.cp_dens = 75u;
    if (!sgen.cp_seed) sgen.cp_seed = 1u;
    sgen_th_ensure_defaults();
    sgen_ma_ensure_defaults();
    sgen_sp_ensure_defaults();
    sgen_ch_ensure_defaults();
}

static inline uint32_t sgen_xorshift(uint32_t *st)
{
    uint32_t x = *st ? *st : 0xA341316Cu;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return x;
}

static inline float sgen_randf(uint32_t *st)
{
    return (float)(sgen_xorshift(st) & 0xFFFFFFu) * (1.0f / 16777216.0f);
}

static inline float sgen_fabsf(float x) { return x < 0.0f ? -x : x; }

/* 7-note musical modes mapped from Felucca's P_SCALE (0..15) */
static const uint8_t SGEN_MODES[6][7] = {
    {0, 2, 3, 5, 7, 8, 10},  /* 0: Natural Minor */
    {0, 2, 4, 5, 7, 9, 11},  /* 1: Major */
    {0, 2, 3, 5, 7, 9, 10},  /* 2: Dorian */
    {0, 1, 3, 5, 7, 8, 10},  /* 3: Phrygian */
    {0, 2, 4, 5, 7, 9, 10},  /* 4: Mixolydian */
    {0, 2, 3, 5, 7, 8, 11},  /* 5: Harmonic Minor */
};

static uint32_t sgen_mode_of_scale(int32_t scl)
{
    /* Full 23-scale mapping (0..15 Western + 16..22 Japanese pentatonic/hexatonic) -> SGEN_MODES[0..5] */
    static const uint8_t M[23] = {
        0, 1, 0, 2, 4, 0, 1, 0, 3, 1, 5, 2, 0, 0, 0, 0,
        3, 2, 1, 2, 3, 2, 0  /* IN, YO, MINYO, HIRA, IWATO, KUMOI, RYUKYU */
    };
    uint32_t idx = (scl < 0) ? 0u : ((uint32_t)scl < 23u ? (uint32_t)scl : 0u);
    return M[idx];
}

static uint8_t sgen_scale_note(uint32_t root, uint32_t mode, int32_t deg, int32_t base_oct)
{
    int32_t o = deg >= 0 ? deg / 7 : -((6 - deg) / 7);
    int32_t idx = deg - 7 * o;
    int32_t semi = (int32_t)(root % 12u) + 12 * (base_oct + 1 + o) + (int32_t)SGEN_MODES[mode % 6u][idx];
    return (uint8_t)clamp(semi, 24, 108);
}

static void sgen_mark_active(track_t *t)
{
    uint32_t i, len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint8_t any = 0;
    for (i = 0; i < len; i++) {
        if (t->step[i].time == ST_NOTE && (t->step[i].n || t->step[i].hit)) {
            any = 1;
            break;
        }
    }
    t->seq_active = any;
}

/* ============================================================================
 * 1. GRIDS — Mutable Instruments Grids 5x5 topographic drum map
 * ============================================================================ */
static uint32_t grids_read_map(uint32_t part, uint32_t step32, uint32_t x, uint32_t y)
{
    /* x, y in 0..255 -> 4x4 cell grid over 5x5 nodes (bilinear interpolation as Grids) */
    uint32_t ix = x >> 6, iy = y >> 6;
    uint32_t fx = (x & 63u) << 2, fy = (y & 63u) << 2;
    uint32_t ix1 = ix < 4u ? ix + 1u : 4u;
    uint32_t iy1 = iy < 4u ? iy + 1u : 4u;
    uint32_t off = part * 32u + (step32 & 31u);
    uint32_t a = DG_NODE[DG_MAP[ix][iy]][off];
    uint32_t b = DG_NODE[DG_MAP[ix1][iy]][off];
    uint32_t c = DG_NODE[DG_MAP[ix][iy1]][off];
    uint32_t d = DG_NODE[DG_MAP[ix1][iy1]][off];
    uint32_t top = a + (((int32_t)(b - a) * (int32_t)fx) >> 8);
    uint32_t bot = c + (((int32_t)(d - c) * (int32_t)fx) >> 8);
    return top + (((int32_t)(bot - top) * (int32_t)fy) >> 8);
}

static void sgen_run_grids(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), i;
    uint32_t x = (uint32_t)sgen.g_x * 2u;
    uint32_t y = (uint32_t)sgen.g_y * 2u;
    uint32_t fill = (uint32_t)sgen.g_fill;
    uint32_t chaos = (uint32_t)sgen.g_chaos;
    uint32_t rng = 0x517CC1B7u ^ (x << 16) ^ (y << 8) ^ (chaos * 2654435761u);
    int is_drum = drum_track(t);
    uint32_t root = (uint32_t)clamp(t->p[P_ROOT], 0, 11);
    uint32_t mode = sgen_mode_of_scale(t->p[P_SCALE]);
    /* Per-part thresholds: lower threshold = denser hits (Grids convention: 255 - density) */
    int32_t thr_bd = 255 - (int32_t)(fill * 2u);
    int32_t thr_sd = 255 - (int32_t)((fill * 195u) / 100u);
    int32_t thr_hh = 255 - (int32_t)(clamp((int32_t)fill * 2 + 24, 0, 250));
    int32_t acc_thr = 192;

    if (x > 255u) x = 255u;
    if (y > 255u) y = 255u;

    for (i = 0; i < len; i++) {
        step_t *s = &t->step[i];
        uint32_t st32 = i & 31u; /* Full 32-step Grids topographic map (no odd-step skip) */
        int32_t p0 = chaos ? (int32_t)((sgen_xorshift(&rng) & 127u) * chaos / 127u) : 0;
        int32_t p1 = chaos ? (int32_t)((sgen_xorshift(&rng) & 127u) * chaos / 127u) : 0;
        int32_t p2 = chaos ? (int32_t)((sgen_xorshift(&rng) & 127u) * chaos / 127u) : 0;
        int32_t l_bd = clamp((int32_t)grids_read_map(0u, st32, x, y) + p0 - (int32_t)(chaos >> 2), 0, 255);
        int32_t l_sd = clamp((int32_t)grids_read_map(1u, st32, x, y) + p1 - (int32_t)(chaos >> 2), 0, 255);
        int32_t l_hh = clamp((int32_t)grids_read_map(2u, st32, x, y) + p2 - (int32_t)(chaos >> 2), 0, 255);

        memset(s, 0, sizeof *s);
        if (is_drum) {
            uint8_t hit = 0, acc = 0;
            if (l_bd > thr_bd) {
                hit |= (1u << DV_KICK);
                if (l_bd >= acc_thr) acc |= (1u << DV_KICK);
            }
            if (l_sd > thr_sd) {
                hit |= (1u << DV_SNARE);
                if (l_sd >= acc_thr) {
                    acc |= (1u << DV_SNARE);
                    if ((i & 7u) == 4u && fill >= 64u)
                        hit |= (1u << DV_CLAP);
                }
            }
            if (l_hh > thr_hh) {
                if ((i & 3u) == 2u && l_hh >= 210 && fill >= 56u) {
                    hit |= (1u << DV_HATO);
                } else {
                    hit |= (1u << DV_HATC);
                    if (l_hh >= acc_thr) acc |= (1u << DV_HATC);
                }
            }
            if (hit) {
                s->time = ST_NOTE;
                s->hit = hit;
                s->acc = acc;
                s->vel = 104;
            } else {
                s->time = ST_REST;
            }
        } else {
            /* Melodic fallback: percussive bass/chord hits from Grids rhythm */
            if (l_bd > thr_bd || l_sd > thr_sd) {
                int32_t deg = (l_bd > thr_bd) ? 0 : ((l_hh > thr_hh) ? 4 : 2);
                s->time = ST_NOTE;
                s->n = 1;
                s->note[0] = sgen_scale_note(root, mode, deg, 3);
                s->vel = (uint8_t)(l_bd >= acc_thr || l_sd >= acc_thr ? 120 : 92);
                if (l_bd >= acc_thr)
                    s->flags = SF_ACCENT;
            } else {
                s->time = ST_REST;
            }
        }
    }
    /* Guarantee at least step 0 plays if density > 0 */
    if (fill > 0u) {
        if (is_drum && !t->step[0].hit) {
            t->step[0].time = ST_NOTE;
            t->step[0].hit = (1u << DV_KICK);
            t->step[0].acc = (1u << DV_KICK);
            t->step[0].vel = 112;
        } else if (!is_drum && !t->step[0].n) {
            t->step[0].time = ST_NOTE;
            t->step[0].n = 1;
            t->step[0].note[0] = sgen_scale_note(root, mode, 0, 3);
            t->step[0].vel = 104;
        }
    }
    sgen_mark_active(t);
}

/* ============================================================================
 * 2. MARBLES — Deja Vu stochastic melody & rhythm generator
 * ============================================================================ */
static void sgen_run_marbles(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), i;
    uint32_t root = (uint32_t)clamp(t->p[P_ROOT], 0, 11);
    uint32_t mode = sgen_mode_of_scale(t->p[P_SCALE]);
    uint32_t rng = 0x9E3779B9u ^ ((uint32_t)sgen.m_seed * 2654435761u) ^ ((uint32_t)sgen.m_bias << 9);
    float deja = (float)sgen.m_deja * (1.0f / 127.0f);
    float bias = (float)sgen.m_bias * (1.0f / 127.0f);
    float steps_q = (float)sgen.m_steps * (1.0f / 127.0f);
    /* Deja Vu loop length: 8 steps (classic Marbles lock) when deja >= 0.5, else 16 */
    uint32_t loop_n = (sgen.m_deja >= 64u) ? 8u : 16u;
    uint8_t dv_note[16], dv_gate[16], dv_vel[16];
    int32_t last_deg = 0;
    int is_drum = drum_track(t);

    /* Fill initial Deja Vu circular register */
    for (i = 0; i < 16u; i++) {
        float u = sgen_randf(&rng);
        float v = sgen_randf(&rng);
        /* Skew distribution via BIAS (low -> low degrees, high -> high degrees) */
        float skewed = (u + v) * 0.5f * (1.0f - 0.5f * sgen_fabsf(bias - 0.5f)) + (bias - 0.5f) * 0.85f;
        int32_t deg;
        if (skewed < 0.0f) skewed = 0.0f;
        if (skewed > 1.0f) skewed = 1.0f;
        deg = (int32_t)(skewed * 14.0f); /* 2-octave span */
        /* STEPS quantizes toward triad/pentatonic gravity when high */
        if (steps_q > 0.55f) {
            int32_t rem = deg % 7;
            if (rem == 1 || rem == 5) deg -= 1;
            else if (rem == 6) deg += 1;
        }
        dv_note[i] = sgen_scale_note(root, mode, deg, 3);
        dv_gate[i] = (sgen_randf(&rng) < (0.30f + bias * 0.55f)) ? 1u : 0u;
        dv_vel[i] = (uint8_t)(72 + (sgen_xorshift(&rng) % 52u));
        last_deg = deg;
    }
    dv_gate[0] = 1u;

    for (i = 0; i < len; i++) {
        step_t *s = &t->step[i];
        uint32_t slot = i % loop_n;
        uint8_t note = dv_note[slot];
        uint8_t gate = dv_gate[slot];
        uint8_t vel = dv_vel[slot];

        /* Beyond loop_n: Deja Vu probability locks vs mutates fresh draws */
        if (i >= loop_n) {
            float lock_p = (deja <= 0.5f) ? (deja * 2.0f) : 1.0f;
            if (sgen_randf(&rng) > lock_p) {
                int32_t step_d = ((int32_t)(sgen_xorshift(&rng) % 5u)) - 2;
                last_deg = clamp(last_deg + step_d, 0, 14);
                note = sgen_scale_note(root, mode, last_deg, 3);
                gate = (sgen_randf(&rng) < (0.30f + bias * 0.55f)) ? 1u : 0u;
                vel = (uint8_t)(72 + (sgen_xorshift(&rng) % 52u));
            } else if (deja > 0.75f && sgen_randf(&rng) < (deja - 0.75f) * 2.0f) {
                /* High Deja Vu (>75%): Marbles shuffles order inside the locked loop! */
                uint32_t perm = sgen_xorshift(&rng) % loop_n;
                note = dv_note[perm];
                vel = dv_vel[perm];
            }
        }

        memset(s, 0, sizeof *s);
        if (is_drum) {
            if (gate) {
                uint32_t lane = (i % 4u == 0u) ? DV_KICK : ((i % 4u == 2u) ? DV_SNARE : (DV_HATC + (note & 3u)));
                if (lane >= DV_NLANE) lane = DV_TOM;
                s->time = ST_NOTE;
                s->hit = (uint8_t)(1u << lane);
                if (vel > 108u) s->acc = s->hit;
                s->vel = vel;
            } else {
                s->time = ST_REST;
            }
        } else {
            if (gate) {
                s->time = ST_NOTE;
                s->n = 1;
                s->note[0] = note;
                s->vel = vel;
                if (vel > 112u) s->flags |= SF_ACCENT;
                if (steps_q < 0.35f && sgen_randf(&rng) < 0.25f)
                    s->flags |= SF_SLIDE;
            } else {
                s->time = ST_REST;
                s->note[0] = note;
            }
        }
    }
    sgen_mark_active(t);
}

/* ============================================================================
 * 3. TB-3PO — Acid 303 pattern generator (KARMA acid_gen.c / X0X tb3po.c)
 * ============================================================================ */
static void sgen_run_tb3po(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), i;
    uint32_t root = (uint32_t)clamp(t->p[P_ROOT], 0, 11);
    uint32_t mode = sgen_mode_of_scale(t->p[P_SCALE]);
    uint32_t rng = sgen.t_seed ? (uint32_t)sgen.t_seed * 0x45D9F3Bu : 1u;
    int32_t oct_range = clamp((int32_t)sgen.t_oct, 1, 3);
    float dens = (float)clamp((int32_t)sgen.t_dens, 5, 100) * 0.01f;
    float acc_p = (float)clamp((int32_t)sgen.t_acc, 0, 100) * 0.01f;
    float sld_p = (float)clamp((int32_t)sgen.t_slide, 0, 100) * 0.01f;
    int any = 0;

    for (i = 0; i < len; i++) {
        step_t *s = &t->step[i];
        memset(s, 0, sizeof *s);
        if (sgen_randf(&rng) > dens) {
            s->time = ST_REST;
            s->note[0] = sgen_scale_note(root, mode, 0, 2);
            continue;
        }
        {
            int32_t deg = (i % 4u == 0u && sgen_randf(&rng) < 0.35f) ? 0 : (int32_t)(sgen_randf(&rng) * 7.0f);
            int32_t oct = (int32_t)(sgen_randf(&rng) * (float)oct_range);
            uint8_t flags = 0;
            if (deg >= 7) deg = 6;
            if (oct >= oct_range) oct = oct_range - 1;
            if (sgen_randf(&rng) < acc_p)
                flags = SF_ACCENT;
            if (sgen_randf(&rng) < sld_p)
                flags |= SF_SLIDE;
            s->time = ST_NOTE;
            s->n = 1;
            s->note[0] = sgen_scale_note(root, mode, deg, 2 + oct);
            s->flags = flags;
            s->vel = (flags & SF_ACCENT) ? 124u : 96u;
            any = 1;
        }
    }
    if (!any) {
        t->step[0].time = ST_NOTE;
        t->step[0].n = 1;
        t->step[0].note[0] = sgen_scale_note(root, mode, 0, 2);
        t->step[0].vel = 112;
    }
    /* Strip slides that lead into a rest */
    for (i = 0; i < len; i++) {
        if ((t->step[i].flags & SF_SLIDE) && t->step[(i + 1u) % len].time == ST_REST)
            t->step[i].flags &= (uint8_t)~SF_SLIDE;
    }
    sgen_mark_active(t);
}

/* ============================================================================
 * 4. HARMONY — Multi-Track Chord Progression Composer (KARMA / JIANT FM)
 * ============================================================================ */
static const uint8_t HARM_PROG[6][4] = {
    {0, 0, 0, 0}, /* 0: DRONE i */
    {0, 6, 0, 6}, /* 1: SWAY  i-bVII */
    {0, 3, 0, 3}, /* 2: DEEP  i-iv */
    {0, 5, 6, 6}, /* 3: EPIC  i-bVI-bVII */
    {0, 5, 2, 6}, /* 4: POP   i-bVI-III-bVII */
    {0, 3, 5, 4}, /* 5: MOOD  i-iv-bVI-v */
};
static const uint8_t HARM_PN[6] = {1, 2, 2, 3, 4, 4};

static void sgen_harmony_track(track_t *t, uint32_t role, uint32_t root, uint32_t mode, uint32_t *rng)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), i;
    uint32_t prog = (uint32_t)(sgen.h_prog % 6u);
    uint32_t nch = HARM_PN[prog];
    uint32_t cst = (len / nch) & ~1u;
    int32_t base_oct = clamp((int32_t)sgen.h_oct, 1, 5);
    float dens = (float)clamp((int32_t)sgen.h_dens, 16, 127) * (1.0f / 127.0f);

    if (!cst) cst = 1u;
    if (drum_track(t))
        return;

    if (role == 0u) {
        /* BASS: consistent 16-step rhythmic cell following the bar's chord root/5th/oct */
        uint16_t mask = 1u;
        uint8_t pick[16];
        static const uint8_t BTONE[5] = {0, 0, 7, 4, 2};
        for (i = 0; i < 16u; i++) {
            if (i > 0u && sgen_randf(rng) < (0.20f + dens * 0.55f))
                mask |= (uint16_t)(1u << i);
            pick[i] = (uint8_t)(sgen_xorshift(rng) % 5u);
        }
        for (i = 0; i < len; i++) {
            step_t *s = &t->step[i];
            uint32_t ci = (i / cst) < nch ? (i / cst) : (nch - 1u);
            uint32_t cdeg = HARM_PROG[prog][ci];
            memset(s, 0, sizeof *s);
            if ((i % cst) == 0u || ((mask >> (i & 15u)) & 1u)) {
                int32_t deg = (int32_t)cdeg + ((i % cst) == 0u ? 0 : (int32_t)BTONE[pick[i & 15u]]);
                s->time = ST_NOTE;
                s->n = 1;
                s->note[0] = sgen_scale_note(root, mode, deg, base_oct - 1);
                s->vel = (i % cst) == 0u ? 118u : 96u;
                if ((i % cst) == 0u) s->flags = SF_ACCENT;
            } else {
                s->time = ST_REST;
            }
        }
    } else if (role == 1u) {
        /* CHRD: voice-led polyphonic 3-note triads (root, 3rd, 5th) on chord boundaries */
        for (i = 0; i < len; i++) {
            step_t *s = &t->step[i];
            uint32_t ci = (i / cst) < nch ? (i / cst) : (nch - 1u);
            uint32_t cdeg = HARM_PROG[prog][ci];
            memset(s, 0, sizeof *s);
            if ((i % cst) == 0u || (dens > 0.65f && cst >= 4u && (i % cst) == (cst >> 1))) {
                uint8_t n0 = sgen_scale_note(root, mode, (int32_t)cdeg, base_oct);
                uint8_t n1 = sgen_scale_note(root, mode, (int32_t)cdeg + 2, base_oct);
                uint8_t n2 = sgen_scale_note(root, mode, (int32_t)cdeg + 4, base_oct);
                /* Fold top voice down if above C5 for smooth voice leading */
                if (n2 > 76u) n2 = (uint8_t)(n2 - 12u);
                s->time = ST_NOTE;
                s->n = 3;
                s->note[0] = n0;
                s->note[1] = n1;
                s->note[2] = n2;
                s->vel = 96;
            } else {
                s->time = ST_TIE;
            }
        }
    } else if (role == 2u) {
        /* LEAD: 1-bar motif developed over the loop (A A B A'), landing on chord tones on beats */
        uint16_t cell = 1u;
        int8_t moff[16];
        for (i = 0; i < 16u; i++) {
            if (i > 0u && sgen_randf(rng) < (0.18f + dens * 0.48f))
                cell |= (uint16_t)(1u << i);
            moff[i] = (int8_t)((int32_t)(sgen_xorshift(rng) % 7u) - 2);
        }
        for (i = 0; i < len; i++) {
            step_t *s = &t->step[i];
            uint32_t ci = (i / cst) < nch ? (i / cst) : (nch - 1u);
            uint32_t cdeg = HARM_PROG[prog][ci];
            uint32_t sl = i & 15u;
            memset(s, 0, sizeof *s);
            if ((cell >> sl) & 1u) {
                int32_t deg;
                if (i + 1u == len)
                    deg = 0; /* Phrase resolves to tonic */
                else if ((sl & 3u) == 0u)
                    deg = (int32_t)cdeg + ((sl == 0u) ? 4 : 2); /* Chord tone on the beat */
                else
                    deg = (int32_t)cdeg + (int32_t)moff[sl] + ((i >= (len >> 1)) ? 1 : 0);
                s->time = ST_NOTE;
                s->n = 1;
                s->note[0] = sgen_scale_note(root, mode, deg, base_oct + 1);
                s->vel = (sl & 3u) == 0u ? 114u : 94u;
                if (sl == 0u) s->flags = SF_ACCENT;
            } else {
                s->time = ST_REST;
            }
        }
    } else {
        /* CTR (Track 4+): rhythmic arpeggio / counter-melody locking to chord tones */
        static const int8_t ARP_OFF[4] = {4, 2, 7, 0};
        for (i = 0; i < len; i++) {
            step_t *s = &t->step[i];
            uint32_t ci = (i / cst) < nch ? (i / cst) : (nch - 1u);
            uint32_t cdeg = HARM_PROG[prog][ci];
            memset(s, 0, sizeof *s);
            if (((i & 1u) == 0u && sgen_randf(rng) < (0.35f + dens * 0.55f)) || (i % cst) == 0u) {
                int32_t deg = (int32_t)cdeg + (int32_t)ARP_OFF[(i + (sgen_xorshift(rng) & 1u)) & 3u];
                s->time = ST_NOTE;
                s->n = 1;
                s->note[0] = sgen_scale_note(root, mode, deg, base_oct);
                s->vel = (i & 3u) == 2u ? 104u : 84u;
            } else {
                s->time = ST_REST;
            }
        }
    }
    sgen_mark_active(t);
}

static void sgen_run_harmony(track_t *sel_t)
{
    const track_t *ref_t = (sgen.h_all || !sel_t) ? &trk[0] : sel_t;
    uint32_t root = (uint32_t)clamp(ref_t->p[P_ROOT], 0, 11);
    uint32_t mode = sgen_mode_of_scale(ref_t->p[P_SCALE]);
    uint32_t rng = 0xD1B54A32u ^ ((uint32_t)sgen.h_seed * 2654435761u) ^ ((uint32_t)sgen.h_prog << 11);
    if (sgen.h_all) {
        uint32_t ti;
        for (ti = 0; ti < NTRK; ti++) {
            if (!drum_track(&trk[ti]))
                sgen_harmony_track(&trk[ti], ti, root, mode, &rng);
        }
    } else {
        uint32_t ti = (uint32_t)(sel_t - trk) % NTRK;
        sgen_harmony_track(sel_t, ti, root, mode, &rng);
    }
}

/* ============================================================================
 * 5. CA1D — Wolfram 1D Cellular Automata (Rules 30, 90, 110, 184)
 * ============================================================================ */
static void sgen_run_ca1d(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), i;
    uint32_t root = (uint32_t)clamp(t->p[P_ROOT], 0, 11);
    uint32_t mode = sgen_mode_of_scale(t->p[P_SCALE]);
    uint8_t rule = SGEN_CA_RULES[sgen.ca_rule & 3u];
    int32_t oct_span = clamp((int32_t)sgen.ca_oct, 1, 3);
    uint32_t dens = (uint32_t)clamp((int32_t)sgen.ca_dens, 10, 100);
    uint32_t rng = 0x6C8E9CF5u ^ ((uint32_t)sgen.ca_seed * 2654435761u) ^ ((uint32_t)rule << 8);
    uint16_t row = (uint16_t)((1u << 7) | ((uint16_t)(sgen.ca_seed * 37u) & 0x0FFFu));
    int is_drum = drum_track(t);
    int any = 0;

    if (!row) row = 0x0180u;
    for (i = 0; i < 16u; i++) sgen_ca_hist[i] = 0u;

    for (i = 0; i < len; i++) {
        step_t *s = &t->step[i];
        uint16_t next_row = 0u;
        uint32_t c, pop = 0u;
        for (c = 0; c < 16u; c++) {
            uint32_t l = (row >> ((c + 15u) & 15u)) & 1u;
            uint32_t m = (row >> c) & 1u;
            uint32_t r = (row >> ((c + 1u) & 15u)) & 1u;
            uint32_t nb = (rule >> ((l << 2) | (m << 1) | r)) & 1u;
            if (nb) { next_row |= (uint16_t)(1u << c); pop++; }
        }
        row = next_row ? next_row : (uint16_t)(1u << (i & 15u));
        if (i < 16u) sgen_ca_hist[i] = row;

        memset(s, 0, sizeof *s);
        uint32_t active_bit = (row >> (i & 15u)) & 1u;
        uint32_t gate_score = (pop * 100u) / 16u;
        int fire = (active_bit && ((sgen_xorshift(&rng) % 100u) < dens)) ||
                   (!active_bit && gate_score > (110u - dens) && (i & 3u) == 0u);
        if (fire) {
            if (is_drum) {
                uint8_t hit = (uint8_t)(row & 0x3Fu);
                if (!hit) hit = (1u << DV_KICK);
                s->time = ST_NOTE;
                s->hit = hit;
                if ((row >> 8) & 1u) s->acc = (uint8_t)(hit & 0x0Fu);
                s->vel = (uint8_t)clamp(78 + (int32_t)pop * 3, 72, 127);
            } else {
                uint32_t nib = (row >> ((i * 3u) & 11u)) & 15u;
                int32_t deg = (int32_t)(nib % (uint32_t)(7 * oct_span));
                s->time = ST_NOTE;
                s->n = 1u;
                s->note[0] = sgen_scale_note(root, mode, deg, 3);
                s->vel = (uint8_t)clamp(76 + (int32_t)pop * 3, 72, 127);
                if (((row >> 4) & 3u) == 3u) s->flags |= SF_ACCENT;
            }
            any = 1;
        } else {
            s->time = ST_REST;
        }
    }
    if (!any) {
        t->step[0].time = ST_NOTE;
        if (is_drum) t->step[0].hit = (1u << DV_KICK);
        else { t->step[0].n = 1u; t->step[0].note[0] = sgen_scale_note(root, mode, 0, 3); }
        t->step[0].vel = 104u;
    }
    sgen_mark_active(t);
}

/* ============================================================================
 * 6. EUCMKV — Conditioned Polyrhythmic Euclidean + Markov Interval Chains
 * ============================================================================ */
static void sgen_run_eucmkv(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), i;
    uint32_t root = (uint32_t)clamp(t->p[P_ROOT], 0, 11);
    uint32_t mode = sgen_mode_of_scale(t->p[P_SCALE]);
    uint32_t steps1 = (uint32_t)clamp((int32_t)sgen.em_steps, 4, 32);
    uint32_t pulses1 = (uint32_t)clamp((int32_t)sgen.em_pulses, 1, (int32_t)steps1);
    uint32_t steps2 = (steps1 > 5u) ? (steps1 - 3u) : 5u;
    uint32_t pulses2 = (pulses1 > 2u) ? (pulses1 / 2u) : 1u;
    uint32_t rot1 = (uint32_t)sgen.em_seed % steps1;
    uint32_t rot2 = ((uint32_t)sgen.em_seed * 3u) % steps2;
    uint32_t leap = (uint32_t)clamp((int32_t)sgen.em_leap, 0, 100);
    uint32_t rng = 0x93D765A1u ^ ((uint32_t)sgen.em_seed * 2654435761u) ^ (steps1 << 8) ^ (pulses1 << 16);
    int is_drum = drum_track(t);
    int32_t cur_deg = 0;

    sgen_em_pri = 0u;
    sgen_em_sec = 0u;
    for (i = 0; i < 16u; i++) sgen_em_deg[i] = 0u;

    for (i = 0; i < len; i++) {
        step_t *s = &t->step[i];
        int h1 = (((((i + rot1) % steps1) * pulses1) % steps1) < pulses1);
        int h2 = (((((i + rot2) % steps2) * pulses2) % steps2) < pulses2);
        if (i < 32u) {
            if (h1) sgen_em_pri |= (1u << i);
            if (h2) sgen_em_sec |= (1u << i);
        }
        memset(s, 0, sizeof *s);
        if (h1 || (h2 && (sgen_xorshift(&rng) % 100u) < (leap / 2u))) {
            /* Markov transition conditioned on leap amount + polyrhythmic bounce */
            uint32_t roll = sgen_xorshift(&rng) % 100u;
            int32_t delta;
            if (roll >= leap) {
                static const int8_t STEPWISE[4] = {-1, 1, 2, -2};
                delta = STEPWISE[sgen_xorshift(&rng) & 3u];
            } else if (h1 && h2) {
                delta = (cur_deg < 7) ? 7 : -7; /* Octave bounce on dual Euclidean coincidence */
            } else {
                static const int8_t LEAPS[4] = {3, -3, 4, -4};
                delta = LEAPS[sgen_xorshift(&rng) & 3u];
            }
            cur_deg = clamp(cur_deg + delta, 0, 13);
            if (i < 16u) sgen_em_deg[i] = (uint8_t)cur_deg;

            s->time = ST_NOTE;
            if (is_drum) {
                uint8_t hit = 0u;
                if (h1) hit |= (1u << ((i & 3u) == 0u ? DV_KICK : DV_HATC));
                if (h2) hit |= (1u << DV_SNARE);
                s->hit = hit;
                if (h1 && h2) s->acc = hit;
                s->vel = (h1 && h2) ? 120u : 94u;
            } else {
                s->n = 1u;
                s->note[0] = sgen_scale_note(root, mode, cur_deg, 3);
                s->vel = (h1 && h2) ? 120u : 92u;
                if (h1 && h2) s->flags |= SF_ACCENT;
                else if (delta >= -1 && delta <= 1 && (sgen_xorshift(&rng) & 3u) == 0u) s->flags |= SF_SLIDE;
            }
        } else {
            s->time = ST_REST;
        }
    }
    sgen_mark_active(t);
}

/* ============================================================================
 * 7. CNTRPT — Generative 2-Voice / Multi-Track Counterpoint & Canon
 * ============================================================================ */
static void sgen_run_cntrpt(track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), i;
    uint32_t root = (uint32_t)clamp(t->p[P_ROOT], 0, 11);
    uint32_t mode = sgen_mode_of_scale(t->p[P_SCALE]);
    uint32_t mot = sgen.cp_motion & 3u;
    uint32_t dens = (uint32_t)clamp((int32_t)sgen.cp_dens, 16, 100);
    uint32_t rng = 0x5A827999u ^ ((uint32_t)sgen.cp_seed * 2654435761u) ^ (mot << 12);
    uint32_t ti = trk_index(t) % NTRK;
    int is_drum = drum_track(t);

    /* Build or extract 16-step subject cantus firmus */
    int32_t subj_deg[16];
    uint8_t subj_hit[16];
    int use_ref = (sgen.cp_ref >= 1u && sgen.cp_ref <= NTRK && (sgen.cp_ref - 1u) != ti);
    if (use_ref) {
        const track_t *rt = &trk[sgen.cp_ref - 1u];
        int any_ref = 0;
        for (i = 0; i < 16u; i++) {
            if (rt->step[i].time == ST_NOTE && rt->step[i].n) { any_ref = 1; break; }
        }
        if (!any_ref) use_ref = 0;
        else {
            for (i = 0; i < 16u; i++) {
                const step_t *rs = &rt->step[i];
                subj_hit[i] = (rs->time == ST_NOTE && rs->n) ? 1u : 0u;
                if (subj_hit[i]) {
                    /* Exact pitch-to-scale-degree projection via active scale mask */
                    uint16_t sm = (uint16_t)scale_mask(t);
                    int32_t rel = (int32_t)rs->note[0] - 48 - (int32_t)root;
                    int32_t oct_r = rel >= 0 ? rel / 12 : -((-rel + 11) / 12);
                    int32_t pc_r = rel - oct_r * 12;
                    int32_t deg_r = 0, npc_r = 0;
                    for (int32_t p = 0; p < 12; p++) {
                        if ((sm >> p) & 1u) {
                            if (p <= pc_r) deg_r = npc_r;
                            npc_r++;
                        }
                    }
                    if (!npc_r) npc_r = 7;
                    subj_deg[i] = clamp(oct_r * npc_r + deg_r, 0, 13);
                } else {
                    subj_deg[i] = 0;
                }
            }
        }
    }
    if (!use_ref) {
        static const int8_t MOTIF[8] = {0, 2, 4, 3, 5, 4, 2, 0};
        int32_t sh = (int32_t)(sgen.cp_seed % 5u);
        for (i = 0; i < 16u; i++) {
            subj_hit[i] = ((i & 1u) == 0u || (sgen_xorshift(&rng) % 100u) < (dens / 2u)) ? 1u : 0u;
            subj_deg[i] = (MOTIF[i & 7u] + ((i >= 8u) ? sh : 0)) % 7;
        }
        subj_hit[0] = 1u;
    }

    int32_t cp_deg = 4;
    for (i = 0; i < 16u; i++) { sgen_cp_v1[i] = 0u; sgen_cp_v2[i] = 0u; }

    for (i = 0; i < len; i++) {
        step_t *s = &t->step[i];
        uint32_t si = i & 15u, prev_si = (si + 15u) & 15u;
        int32_t sd = subj_deg[si];
        int32_t delta = sd - subj_deg[prev_si];
        int hit_sub = subj_hit[si] != 0u;
        int hit_cp = hit_sub || ((sgen_xorshift(&rng) % 100u) < (dens / 3u));

        memset(s, 0, sizeof *s);
        if (mot == 0u) {
            /* CONTRARY: invert melodic motion around upper fifth */
            cp_deg = clamp(cp_deg - delta, 2, 13);
            if (cp_deg == sd) cp_deg += 2;
        } else if (mot == 1u) {
            /* PARALLEL: diatonic 3rds & 6ths */
            cp_deg = sd + ((si & 2u) ? 5 : 2);
        } else if (mot == 2u) {
            /* CANON: 4-step delayed imitation up a 5th/octave */
            uint32_t csi = (si + 12u) & 15u;
            hit_cp = subj_hit[csi] != 0u;
            cp_deg = subj_deg[csi] + 4;
        } else {
            /* SUSP5TH: hold previous voice across beat, resolve downward by step */
            if ((si & 3u) == 0u && i > 0u && t->step[i - 1u].time == ST_NOTE) {
                s->time = ST_TIE;
                if (i < 16u) { sgen_cp_v1[i] = sgen_cp_v1[i - 1u]; sgen_cp_v2[i] = sgen_cp_v2[i - 1u]; }
                continue;
            }
            cp_deg = sd + ((si & 3u) == 1u ? 3 : 4);
        }

        if (hit_cp || hit_sub) {
            if (is_drum) {
                s->time = ST_NOTE;
                s->hit = (uint8_t)((hit_sub ? (1u << DV_KICK) : 0u) | (hit_cp ? (1u << (DV_TOM + (mot & 1u))) : 0u));
                if (!s->hit) s->hit = (1u << DV_RIM);
                s->vel = 96u;
            } else {
                uint8_t n1 = sgen_scale_note(root, mode, sd, 3);
                uint8_t n2 = sgen_scale_note(root, mode, cp_deg, 4);
                s->time = ST_NOTE;
                if (use_ref) {
                    s->n = 1u;
                    s->note[0] = n2;
                } else {
                    s->n = 2u;
                    s->note[0] = n1;
                    s->note[1] = n2;
                }
                s->vel = (si & 3u) == 0u ? 112u : 90u;
                if (si == 0u) s->flags |= SF_ACCENT;
                if (i < 16u) { sgen_cp_v1[i] = n1; sgen_cp_v2[i] = n2; }
            }
        } else {
            s->time = ST_REST;
        }
    }
    sgen_mark_active(t);
}

#include "seq_gen_acad.c"
#include "seq_gen_frontier.c"

static void sgen_apply(track_t *t)
{
    sgen_ensure_defaults();
    switch (sgen.mode) {
    case SGEN_GRIDS:    sgen_run_grids(t); break;
    case SGEN_MARBL:    sgen_run_marbles(t); break;
    case SGEN_TB3PO:    sgen_run_tb3po(t); break;
    case SGEN_HARM:     sgen_run_harmony(t); break;
    case SGEN_CA1D:     sgen_run_ca1d(t); break;
    case SGEN_EUCMKV:   sgen_run_eucmkv(t); break;
    case SGEN_CNTRPT:   sgen_run_cntrpt(t); break;
    case SGEN_TONNETZ:  sgen_run_tonnetz(t, (step_t *)0, 0u); break;
    case SGEN_LSYS:     sgen_run_lsys(t, (step_t *)0, 0u); break;
    case SGEN_TINTIN:   sgen_run_tintin(t, (step_t *)0, 0u); break;
    case SGEN_SIEVES:   sgen_run_sieves(t, (step_t *)0, 0u); break;
    case SGEN_MESSIAEN: sgen_run_messiaen(t, (step_t *)0, 0u); break;
    case SGEN_VOICELDR: sgen_run_voiceldr(t, (step_t *)0, 0u); break;
    case SGEN_LIFE2D:   sgen_run_life2d(t, (step_t *)0, 0u); break;
    case SGEN_PENDULUM: sgen_run_pendulum(t, (step_t *)0, 0u); break;
    case SGEN_BOIDS:    sgen_run_boids(t, (step_t *)0, 0u); break;
    case SGEN_RUNGLER:  sgen_run_rungler(t, (step_t *)0, 0u); break;
    case SGEN_GENETIC:  sgen_run_genetic(t, (step_t *)0, 0u); break;
    case SGEN_FACTOR_ORACLE:   sgen_ac_ensure_defaults(); sgen_run_factor_oracle(t); break;
    case SGEN_HMM_VITERBI:     sgen_ac_ensure_defaults(); sgen_run_hmm_viterbi(t); break;
    case SGEN_PCFG_HARM:       sgen_ac_ensure_defaults(); sgen_run_pcfg_harm(t); break;
    case SGEN_WITEK_SYNC:      sgen_ac_ensure_defaults(); sgen_run_witek_sync(t); break;
    case SGEN_XRONOMORPH:      sgen_ac_ensure_defaults(); sgen_run_xronomorph(t); break;
    case SGEN_SCHILLINGER:     sgen_ac_ensure_defaults(); sgen_run_schillinger(t); break;
    case SGEN_HAWKES:          sgen_ac_ensure_defaults(); sgen_run_hawkes(t); break;
    case SGEN_XENAKIS_CLOUD:   sgen_ac_ensure_defaults(); sgen_run_xenakis_cloud(t); break;
    case SGEN_PINK_1F:         sgen_ac_ensure_defaults(); sgen_run_pink_1f(t); break;
    case SGEN_MAP_ELITES:      sgen_ac_ensure_defaults(); sgen_fr_ensure_defaults(); sgen_run_map_elites(t); break;
    case SGEN_CHIMERA_SPIKE:   sgen_ac_ensure_defaults(); sgen_fr_ensure_defaults(); sgen_run_chimera_spike(t); break;
    case SGEN_HILBERT_TONNETZ: sgen_ac_ensure_defaults(); sgen_fr_ensure_defaults(); sgen_run_hilbert_tonnetz(t); break;
    case SGEN_PETRI_NET:       sgen_ac_ensure_defaults(); sgen_fr_ensure_defaults(); sgen_run_petri_net(t); break;
    default: break;
    }
}

#include "ul_gen_unified.c"
#include "ul_gen_editor.c"

#endif /* UNLEASHED_SEQ_GEN_H */
