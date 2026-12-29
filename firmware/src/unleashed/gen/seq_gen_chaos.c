/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Chaotic & Evolutionary Generative Sequencers (Lote 4 — Part B):
 *   1. RUNGLER - Rob Hordijk Benjolin Rungler Chaotic Stepped Shift-Register Sequencer
 *                (2 cross-modulated relaxation oscillators, XOR feedback shift register,
 *                 3-bit weighted R-2R DAC readout, scale-quantized stepped melodies & slides)
 *   2. GENETIC - Interactive Evolutionary Melody & Rhythm Breeder
 *                (Population P=8 x 16 steps, 6 musical target fitness landscapes,
 *                 elitism, tournament selection, 1-pt/2-pt/uniform crossover, mutation,
 *                 step-lock bitmask, and interactive human rating)
 *
 * Self-contained module supporting NTRK=8, PREVIEW (dst_steps != NULL, non-destructive)
 * and PRINT TO STEP (dst_steps == NULL), plus drum track fallback. */
#ifndef UNLEASHED_SEQ_GEN_CHAOS_C
#define UNLEASHED_SEQ_GEN_CHAOS_C

#include <stdint.h>

/* ============================================================================
 * Configuration State & Visualizer Telemetry Buffers
 * ============================================================================ */
enum {
    SGEN_GN_CANTABILE = 0, /* Stepwise smooth melodic contour */
    SGEN_GN_SYNCOP,        /* Funky off-beat groove */
    SGEN_GN_ARPEGGIO,      /* Chord-tone focus */
    SGEN_GN_POLYRHYTHM,    /* Prime accents (3, 5, 7) */
    SGEN_GN_DENSE,         /* High energy */
    SGEN_GN_MINIMAL,       /* Sparse ambient */
    SGEN_GN_TARGET_N
};

static const char *const N_GN_TARGET[SGEN_GN_TARGET_N] = {
    "CANTAB", "SYNCOP", "ARPEG", "POLY", "DENSE", "MINIML"
};

#define SGEN_GN_POP 8u
#define SGEN_GN_LEN 16u

typedef struct {
    int8_t  note_deg; /* Scale degree offset (-7..+14) */
    uint8_t hit;      /* 0=rest, >0=active hit (or drum mask) */
    uint8_t vel;      /* Velocity 1..127 */
    uint8_t flags;    /* SF_ACCENT | SF_SLIDE */
} sgen_gn_gene_t;

typedef struct {
    uint8_t  inited;

    /* 1. RUNGLER: Rob Hordijk Benjolin Shift-Register Sequencer */
    uint8_t  rg_chaos;     /* 0..127 XOR loop lock (0=ostinato, 64=polymetric, 127=chaotic) */
    uint8_t  rg_ratio;     /* 1..16 Data/Sample clock ratio */
    uint8_t  rg_bits;      /* 4..16 shift register loop bit width */
    uint8_t  rg_dens;      /* 0..100 gate density % */
    uint8_t  rg_oct;       /* 1..5 base octave */
    uint8_t  rg_slide_pct; /* 0..100 Benjolin step-slide % */
    uint8_t  rg_seed;      /* 1..127 */

    /* 2. GENETIC: Interactive Evolutionary Breeder */
    uint8_t  gn_gen;       /* 1..32 generation index */
    uint8_t  gn_mut;       /* 0..100 mutation rate % */
    uint8_t  gn_xover;     /* 0..100 crossover rate % */
    uint8_t  gn_target;    /* 0..5 (SGEN_GN_CANTABILE .. SGEN_GN_MINIMAL) */
    uint16_t gn_lock_mask; /* 16-bit step-lock mask: bit s preserves step s untouched */
    uint8_t  gn_oct;       /* 1..5 base octave */
    uint8_t  gn_seed;      /* 1..127 */
} sgen_chaos_cfg_t;

static sgen_chaos_cfg_t sgen_ch;

/* Telemetry & Live Evolutionary State */
static uint16_t       sgen_rg_sr[16];
static uint8_t        sgen_rg_dac[16];

static sgen_gn_gene_t sgen_gn_pop[SGEN_GN_POP][SGEN_GN_LEN];
static uint8_t        sgen_gn_ratings[SGEN_GN_POP];
static uint16_t       sgen_gn_fitness[SGEN_GN_POP];
static sgen_gn_gene_t sgen_gn_best[SGEN_GN_LEN];

static uint32_t       sgen_gn_rng;
static uint8_t        sgen_gn_pop_valid;
static uint8_t        sgen_gn_cur_seed;
static uint8_t        sgen_gn_cur_target;
static uint8_t        sgen_gn_cur_gen;
static uint8_t        sgen_gn_gen_param;

/* ============================================================================
 * Self-Contained Helpers (sgen_ch_*)
 * ============================================================================ */
static inline int32_t sgen_ch_clamp(int32_t v, int32_t lo, int32_t hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline int32_t sgen_ch_abs(int32_t v)
{
    return v < 0 ? -v : v;
}

static inline uint32_t sgen_ch_xorshift(uint32_t *st)
{
    uint32_t x = *st ? *st : 0x6D2B79F5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return x;
}

static inline void sgen_ch_zero_step(step_t *s)
{
    step_t z = {0};
    *s = z;
}

static inline int sgen_ch_is_drum(const track_t *t)
{
    if (!t) return 0;
#ifdef UNLEASHED_SEQ_GEN_H
    return drum_track(t);
#else
    return t->eng_req == ENGI_DRUM || t->eng_req == ENGI_DRUMX || t->eng_req == ENGI_HEX;
#endif
}

static inline uint32_t sgen_ch_mode_of_scale(int32_t scl)
{
    static const uint8_t M[23] = {
        0, 1, 0, 2, 4, 0, 1, 0, 3, 1, 5, 2, 0, 0, 0, 0,
        3, 2, 1, 2, 3, 2, 0
    };
    uint32_t idx = (scl < 0) ? 0u : ((uint32_t)scl < 23u ? (uint32_t)scl : 0u);
    return M[idx];
}

static inline uint8_t sgen_ch_scale_note(uint32_t root, uint32_t mode, int32_t deg, int32_t base_oct)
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
    return (uint8_t)sgen_ch_clamp(semi, 24, 108);
}

static inline void sgen_ch_mark_active(track_t *t)
{
    uint32_t i, len;
    uint8_t any = 0u;
    if (!t) return;
    len = (uint32_t)sgen_ch_clamp(t->p[P_SLEN], 1, (int32_t)NSTEP);
    for (i = 0u; i < len; i++) {
        if (t->step[i].time == ST_NOTE && (t->step[i].n || t->step[i].hit)) {
            any = 1u;
            break;
        }
    }
    t->seq_active = any;
}

static inline uint32_t sgen_ch_prep_dst(track_t *t, step_t *dst_steps, uint32_t max_steps, step_t **out_steps)
{
    uint32_t len;
    if (!t) {
        *out_steps = (step_t *)0;
        return 0u;
    }
    len = (uint32_t)sgen_ch_clamp(t->p[P_SLEN], 1, (int32_t)NSTEP);
    if (dst_steps) {
        if (max_steps == 0u) {
            *out_steps = (step_t *)0;
            return 0u;
        }
        if (len > max_steps) len = max_steps;
        *out_steps = dst_steps;
    } else {
        *out_steps = t->step;
    }
    return len;
}

static inline void sgen_ch_ensure_defaults(void)
{
    if (!sgen_ch.inited) {
        sgen_ch.rg_chaos     = 48u;
        sgen_ch.rg_ratio     = 3u;
        sgen_ch.rg_bits      = 8u;
        sgen_ch.rg_dens      = 78u;
        sgen_ch.rg_oct       = 3u;
        sgen_ch.rg_slide_pct = 25u;
        sgen_ch.rg_seed      = 1u;

        sgen_ch.gn_gen       = 1u;
        sgen_ch.gn_mut       = 25u;
        sgen_ch.gn_xover     = 75u;
        sgen_ch.gn_target    = SGEN_GN_CANTABILE;
        sgen_ch.gn_lock_mask = 0u;
        sgen_ch.gn_oct       = 3u;
        sgen_ch.gn_seed      = 1u;

        sgen_ch.inited       = 1u;
    }
    sgen_ch.rg_chaos     = (uint8_t)sgen_ch_clamp((int32_t)sgen_ch.rg_chaos, 0, 127);
    sgen_ch.rg_ratio     = (uint8_t)sgen_ch_clamp((int32_t)sgen_ch.rg_ratio, 1, 16);
    sgen_ch.rg_bits      = (uint8_t)sgen_ch_clamp((int32_t)sgen_ch.rg_bits, 4, 16);
    sgen_ch.rg_dens      = (uint8_t)sgen_ch_clamp((int32_t)sgen_ch.rg_dens, 0, 100);
    sgen_ch.rg_oct       = (uint8_t)sgen_ch_clamp((int32_t)sgen_ch.rg_oct, 1, 5);
    sgen_ch.rg_slide_pct = (uint8_t)sgen_ch_clamp((int32_t)sgen_ch.rg_slide_pct, 0, 100);
    if (!sgen_ch.rg_seed) sgen_ch.rg_seed = 1u;
    if (sgen_ch.rg_seed > 127u) sgen_ch.rg_seed = 127u;

    sgen_ch.gn_gen    = (uint8_t)sgen_ch_clamp((int32_t)sgen_ch.gn_gen, 1, 32);
    sgen_ch.gn_mut    = (uint8_t)sgen_ch_clamp((int32_t)sgen_ch.gn_mut, 0, 100);
    sgen_ch.gn_xover  = (uint8_t)sgen_ch_clamp((int32_t)sgen_ch.gn_xover, 0, 100);
    sgen_ch.gn_target = (uint8_t)(sgen_ch.gn_target % SGEN_GN_TARGET_N);
    sgen_ch.gn_oct    = (uint8_t)sgen_ch_clamp((int32_t)sgen_ch.gn_oct, 1, 5);
    if (!sgen_ch.gn_seed) sgen_ch.gn_seed = 1u;
    if (sgen_ch.gn_seed > 127u) sgen_ch.gn_seed = 127u;
}

/* ============================================================================
 * 1. RUNGLER — Rob Hordijk Benjolin Chaotic Shift-Register Sequencer
 * ============================================================================ */
static void sgen_run_rungler(track_t *t, step_t *dst_steps, uint32_t max_steps)
{
    step_t *out = (step_t *)0;
    uint32_t len, i;
    sgen_ch_ensure_defaults();
    len = sgen_ch_prep_dst(t, dst_steps, max_steps, &out);
    if (!out || len == 0u) return;

    uint32_t chaos     = (uint32_t)sgen_ch.rg_chaos;      /* 0..127 */
    uint32_t ratio     = (uint32_t)sgen_ch.rg_ratio;      /* 1..16 */
    uint32_t nbits     = (uint32_t)sgen_ch.rg_bits;       /* 4..16 */
    uint32_t dens      = (uint32_t)sgen_ch.rg_dens;       /* 0..100 */
    int32_t  base_oct  = (int32_t)sgen_ch.rg_oct;         /* 1..5 */
    uint32_t slide_pct = (uint32_t)sgen_ch.rg_slide_pct;  /* 0..100 */
    uint32_t seed      = (uint32_t)sgen_ch.rg_seed;       /* 1..127 */

    uint32_t root    = (uint32_t)sgen_ch_clamp(t->p[P_ROOT], 0, 11);
    uint32_t mode    = sgen_ch_mode_of_scale(t->p[P_SCALE]);
    int      is_drum = sgen_ch_is_drum(t);

    uint32_t mask = (nbits >= 16u) ? 0xFFFFu : ((1u << nbits) - 1u);
    uint32_t rng  = 0x9E3779B9u ^ (seed * 2654435761u) ^ (ratio * 0x45D9F3Bu);

    /* Seed initial shift register state with rich mixed bits shaped by ratio & seed */
    uint32_t sr = ((sgen_ch_xorshift(&rng) ^ (ratio * 0x5A5Au)) & mask);
    if (sr == 0u || sr == mask) {
        sr = (0xA55Au ^ (seed * 0x13u)) & mask;
        if (sr == 0u || sr == mask) sr = 0x5u & mask;
    }

    for (i = 0u; i < 16u; i++) {
        sgen_rg_sr[i]  = 0u;
        sgen_rg_dac[i] = 0u;
    }

    /* Two cross-modulated relaxation oscillator phase accumulators (Q16.16 fixed-point) */
    uint32_t p1 = (seed * 0x1234u) & 0xFFFFu; /* Data oscillator */
    uint32_t p2 = 0u;                        /* Sample clock oscillator */
    uint32_t chaos_acc = 0u;
    uint8_t  prev_dac = (uint8_t)((sr & 1u) + 2u * ((sr >> 1u) & 1u) + 4u * ((sr >> 2u) & 1u));
    uint32_t note_cnt = 0u;

    /* Rungler scale degree mapping for 3-bit DAC (0..7) -> octave-spanning tonal degrees */
    static const int8_t RG_DEG_MAP[8] = {0, 2, 3, 4, 6, 7, 9, 11};

    for (i = 0u; i < len; i++) {
        step_t *s = &out[i];
        sgen_ch_zero_step(s);

        /* Current 3-bit R-2R DAC readout (b0*1 + b1*2 + b2*4) from newest 3 stages */
        uint32_t b0 = sr & 1u;
        uint32_t b1 = (sr >> 1u) & 1u;
        uint32_t b2 = (sr >> 2u) & 1u;
        uint8_t  dac = (uint8_t)(b0 * 1u + b1 * 2u + b2 * 4u);

        if (chaos == 0u) {
            /* XOR loop lock (chaos=0): pure circulating ostinato of length nbits */
            uint32_t loop_bit = (sr >> (nbits - 1u)) & 1u;
            sr = ((sr << 1u) | loop_bit) & mask;
        } else {
            /* Cross-modulated relaxation oscillators:
             * Osc 1 (Data) FM-modulated by DAC; Osc 2 (Sample) modulated by DAC & Osc 1 */
            uint32_t ticks = 1u + ((chaos * (uint32_t)dac) >> 9u); /* 1..2 sample cycles */
            uint32_t tk;
            for (tk = 0u; tk < ticks; tk++) {
                int32_t dac_bi = (int32_t)dac - 3; /* -3..+4 */
                int32_t f1 = (int32_t)(ratio * 8192u) + (int32_t)(chaos * 160u) * dac_bi;
                if (f1 < 2048) f1 = 2048;

                uint32_t osc1_bit_pre = (p1 >> 15u) & 1u;
                int32_t f2 = 65536 + (int32_t)(chaos * 320u) * dac_bi + (osc1_bit_pre ? (int32_t)(chaos * 180u) : 0);
                if (f2 < 16384) f2 = 16384;

                /* Step Osc 1 & Osc 2 */
                p1 = (p1 + (uint32_t)f1) & 0xFFFFu;
                p2 += (uint32_t)f2;

                /* On Sample Clock overflow (or guaranteed at least once on tk==0) */
                if (tk == 0u || p2 >= 65536u) {
                    p2 &= 0xFFFFu;
                    uint32_t osc1_bit = (p1 >> 15u) & 1u;
                    uint32_t msb_bit  = (sr >> (nbits - 1u)) & 1u;
                    uint32_t tap2_pos = (nbits >= 4u) ? (nbits - 3u) : 1u;
                    uint32_t tap2_bit = (sr >> tap2_pos) & 1u;
                    uint32_t new_bit;

                    chaos_acc += chaos;
                    if (chaos >= 64u) {
                        /* Full Benjolin XOR feedback: Data Osc XOR shift register taps */
                        uint32_t extra = (chaos >= 100u) ? ((sr >> 1u) & 1u) : 0u;
                        new_bit = (osc1_bit ^ msb_bit ^ tap2_bit ^ extra) & 1u;
                    } else if (chaos_acc >= 64u) {
                        /* Polymetric partial XOR perturbation */
                        chaos_acc -= 64u;
                        new_bit = (osc1_bit ^ msb_bit) & 1u;
                    } else {
                        /* Locked loop shift */
                        new_bit = msb_bit;
                    }
                    sr = ((sr << 1u) | new_bit) & mask;
                }
            }
        }

        /* Re-sample DAC after shift so step reflects fresh register state */
        b0 = sr & 1u;
        b1 = (sr >> 1u) & 1u;
        b2 = (sr >> 2u) & 1u;
        dac = (uint8_t)(b0 * 1u + b1 * 2u + b2 * 4u);

        if (i < 16u) {
            sgen_rg_sr[i]  = (uint16_t)(sr & mask);
            sgen_rg_dac[i] = dac;
        }

        /* Gate decision: when chaos==0, purely deterministic from (sr, dac) to keep ostinato locked */
        uint32_t gate_bit = (sr >> (nbits - 1u)) & 1u;
        uint32_t gate_score = (uint32_t)dac + gate_bit * 4u + ((b0 ^ b2) * 2u); /* 0..13 */
        uint32_t thr = (dens >= 100u) ? 0u : ((100u - dens) * 14u + 50u) / 100u;
        int is_gate = (dens > 0u) && (gate_score >= thr);

        if (!is_gate) {
            s->time = ST_REST;
            prev_dac = dac;
            continue;
        }

        note_cnt++;
        s->time = ST_NOTE;

        /* Slide logic: Benjolin stepped-slew on large DAC jumps or bit-coupled slide_pct */
        uint32_t dac_jump = (uint32_t)sgen_ch_abs((int32_t)dac - (int32_t)prev_dac);
        uint32_t slide_metric = ((b1 * 50u) + (dac_jump * 7u) + (chaos > 0u ? (sgen_ch_xorshift(&rng) % 30u) : ((sr >> 3u) & 1u) * 25u)) % 100u;
        int do_slide = (slide_pct > 0u) && (slide_metric < slide_pct);
        int do_accent = (dac >= 6u) || (gate_bit && (b0 && b2));

        if (is_drum) {
            uint8_t hit = 0u;
            if (dac <= 1u || (i & 3u) == 0u) hit |= (uint8_t)(1u << DV_KICK);
            if (dac == 2u || dac == 3u)      hit |= (uint8_t)(1u << (gate_bit ? DV_HATO : DV_HATC));
            if (dac == 4u || dac == 5u)      hit |= (uint8_t)(1u << (b0 ? DV_SNARE : DV_CLAP));
            if (dac == 6u)                   hit |= (uint8_t)(1u << DV_TOM);
            if (dac == 7u)                   hit |= (uint8_t)(1u << (b1 ? DV_BELL : DV_RIM));
            if (!hit) hit = (uint8_t)(1u << DV_HATC);
            s->hit = hit;
            s->vel = (uint8_t)sgen_ch_clamp(76 + (int32_t)dac * 6 + (do_accent ? 12 : 0), 1, 127);
            if (do_accent) {
                s->acc = hit;
                s->flags |= SF_ACCENT;
            }
        } else {
            int32_t oct_bump = (((sr >> 3u) & 1u) && dac >= 5u && base_oct < 5) ? 7 : 0;
            int32_t deg = (int32_t)RG_DEG_MAP[dac & 7u] + oct_bump;
            s->n = 1u;
            s->note[0] = sgen_ch_scale_note(root, mode, deg, base_oct);
            s->vel = (uint8_t)sgen_ch_clamp(74 + (int32_t)dac * 6 + (do_accent ? 14 : 0), 1, 127);
            if (do_accent) s->flags |= SF_ACCENT;
            if (do_slide)  s->flags |= SF_SLIDE;
        }

        prev_dac = dac;
    }

    /* Guarantee at least one active note if density > 0 */
    if (note_cnt == 0u && dens > 0u && len > 0u) {
        step_t *s0 = &out[0];
        s0->time = ST_NOTE;
        if (is_drum) {
            s0->hit = (uint8_t)(1u << DV_KICK);
            s0->vel = 100u;
        } else {
            s0->n = 1u;
            s0->note[0] = sgen_ch_scale_note(root, mode, 0, base_oct);
            s0->vel = 100u;
        }
    }

    if (!dst_steps) sgen_ch_mark_active(t);
}

/* ============================================================================
 * 2. GENETIC — Interactive Evolutionary Melody & Rhythm Breeder
 * ============================================================================ */
static uint16_t sgen_gn_score_ind(const sgen_gn_gene_t *g, uint32_t target, uint8_t rating)
{
    int32_t score = 200;
    uint32_t i;
    uint32_t hits = 0u, accents = 0u, slides = 0u;
    uint32_t offbeat_hits = 0u, chord_hits = 0u, poly_hits = 0u;
    int32_t prev_deg = 0;
    int have_prev = 0;
    int32_t smooth_steps = 0, big_leaps = 0, arp_steps = 0;

    for (i = 0u; i < SGEN_GN_LEN; i++) {
        if (g[i].hit) {
            int32_t d = (int32_t)g[i].note_deg;
            int32_t pc_deg = ((d % 7) + 7) % 7;
            hits++;
            if (g[i].flags & SF_ACCENT) accents++;
            if (g[i].flags & SF_SLIDE)  slides++;
            if (i & 1u) offbeat_hits++;
            if ((i % 4u) == 2u || (i % 4u) == 3u) offbeat_hits++;
            if (pc_deg == 0 || pc_deg == 2 || pc_deg == 4 || pc_deg == 6) chord_hits++;
            if ((i % 3u) == 0u || (i % 5u) == 0u || (i % 7u) == 0u) poly_hits++;

            if (d >= 0 && d <= 10) score += 8;
            else score -= 10;

            if (have_prev) {
                int32_t iv = sgen_ch_abs(d - prev_deg);
                if (iv == 1 || iv == 2) smooth_steps++;
                else if (iv >= 5) big_leaps++;
                if (iv == 2 || iv == 3 || iv == 4) arp_steps++;
            }
            prev_deg = d;
            have_prev = 1;
        }
    }

    if (hits == 0u) return 10u;

    switch (target % SGEN_GN_TARGET_N) {
    case SGEN_GN_CANTABILE:
        score += smooth_steps * 32 - big_leaps * 24;
        if (hits >= 7u && hits <= 12u) score += 120;
        else score -= sgen_ch_abs((int32_t)hits - 9) * 18;
        if (g[0].hit && (g[0].note_deg == 0 || g[0].note_deg == 4)) score += 60;
        if (g[15].hit && g[15].note_deg == 0) score += 40;
        break;
    case SGEN_GN_SYNCOP:
        score += (int32_t)offbeat_hits * 26 + (int32_t)accents * 18;
        if (hits >= 6u && hits <= 11u) score += 100;
        else score -= sgen_ch_abs((int32_t)hits - 8) * 16;
        if (g[0].hit) score += 35;
        break;
    case SGEN_GN_ARPEGGIO:
        score += (int32_t)chord_hits * 34 + arp_steps * 22;
        if (hits >= 10u && hits <= 16u) score += 90;
        else score -= (int32_t)(10u - hits) * 20;
        break;
    case SGEN_GN_POLYRHYTHM:
        score += (int32_t)poly_hits * 36 + (int32_t)accents * 22;
        if ((g[0].hit) && (g[3].hit) && (g[6].hit)) score += 60;
        if ((g[5].hit) && (g[10].hit)) score += 50;
        if (hits >= 6u && hits <= 12u) score += 70;
        break;
    case SGEN_GN_DENSE:
        score += (int32_t)hits * 32 + (int32_t)accents * 24 + (int32_t)slides * 14;
        break;
    default: /* SGEN_GN_MINIMAL */
        if (hits >= 3u && hits <= 6u) score += 260;
        else if (hits > 6u) score -= (int32_t)(hits - 6u) * 42;
        else score -= (int32_t)(3u - hits) * 50;
        score += smooth_steps * 18 - (int32_t)accents * 10;
        break;
    }

    /* Interactive human rating steering bonus */
    score += (int32_t)rating * 40;
    return (uint16_t)sgen_ch_clamp(score, 1, 65000);
}

static void sgen_gn_enforce_locks(void)
{
    uint32_t p, s;
    uint16_t lock = sgen_ch.gn_lock_mask;
    if (!lock) return;
    for (s = 0u; s < SGEN_GN_LEN; s++) {
        if ((lock >> s) & 1u) {
            sgen_gn_gene_t locked = sgen_gn_best[s];
            for (p = 0u; p < SGEN_GN_POP; p++) {
                sgen_gn_pop[p][s] = locked;
            }
        }
    }
}

static void sgen_gn_eval_all(void)
{
    uint32_t p, best_idx = 0u;
    uint16_t best_fit = 0u;
    sgen_gn_enforce_locks();
    for (p = 0u; p < SGEN_GN_POP; p++) {
        uint16_t fit = sgen_gn_score_ind(sgen_gn_pop[p], sgen_ch.gn_target, sgen_gn_ratings[p]);
        sgen_gn_fitness[p] = fit;
        if (p == 0u || fit > best_fit) {
            best_fit = fit;
            best_idx = p;
        }
    }
    for (p = 0u; p < SGEN_GN_LEN; p++) {
        sgen_gn_best[p] = sgen_gn_pop[best_idx][p];
    }
    sgen_gn_cur_target = sgen_ch.gn_target;
}

static sgen_gn_gene_t sgen_gn_rand_gene(uint32_t target, uint32_t *rng)
{
    sgen_gn_gene_t g;
    uint32_t dens_thr = (target == SGEN_GN_DENSE) ? 84u :
                        (target == SGEN_GN_MINIMAL) ? 32u : 66u;
    uint32_t r_hit = sgen_ch_xorshift(rng) % 100u;
    g.hit      = (r_hit < dens_thr) ? 1u : 0u;
    g.note_deg = (int8_t)((int32_t)(sgen_ch_xorshift(rng) % 12u) - 2);
    g.vel      = (uint8_t)(72u + (sgen_ch_xorshift(rng) % 52u));
    g.flags    = 0u;
    if ((sgen_ch_xorshift(rng) % 100u) < 22u) g.flags |= SF_ACCENT;
    if ((sgen_ch_xorshift(rng) % 100u) < 16u) g.flags |= SF_SLIDE;
    return g;
}

static void sgen_gn_init_pop(void)
{
    uint32_t p, s;
    uint32_t seed = sgen_ch.gn_seed ? sgen_ch.gn_seed : 1u;
    sgen_gn_rng = 0x517CC1B7u ^ (seed * 2654435761u) ^ ((uint32_t)sgen_ch.gn_target * 0x85EBCA6Bu);

    for (p = 0u; p < SGEN_GN_POP; p++) {
        for (s = 0u; s < SGEN_GN_LEN; s++) {
            if (sgen_gn_pop_valid && ((sgen_ch.gn_lock_mask >> s) & 1u)) {
                sgen_gn_pop[p][s] = sgen_gn_best[s];
            } else {
                sgen_gn_pop[p][s] = sgen_gn_rand_gene(sgen_ch.gn_target, &sgen_gn_rng);
            }
        }
        /* Ensure at least step 0 can seed active groove */
        if (!((sgen_ch.gn_lock_mask >> 0u) & 1u) && (p & 1u) == 0u) {
            sgen_gn_pop[p][0].hit = 1u;
            sgen_gn_pop[p][0].note_deg = 0;
        }
    }

    sgen_gn_pop_valid = 1u;
    sgen_gn_cur_seed  = sgen_ch.gn_seed;
    sgen_gn_cur_gen   = 1u;
    sgen_gn_eval_all();
}

static uint32_t sgen_gn_tournament(void)
{
    uint32_t a = sgen_ch_xorshift(&sgen_gn_rng) % SGEN_GN_POP;
    uint32_t b = sgen_ch_xorshift(&sgen_gn_rng) % SGEN_GN_POP;
    uint32_t c = sgen_ch_xorshift(&sgen_gn_rng) % SGEN_GN_POP;
    uint32_t best = (sgen_gn_fitness[a] >= sgen_gn_fitness[b]) ? a : b;
    return (sgen_gn_fitness[best] >= sgen_gn_fitness[c]) ? best : c;
}

static inline void sgen_genetic_evolve_step(void)
{
    uint32_t p, s;
    sgen_ch_ensure_defaults();
    if (!sgen_gn_pop_valid) {
        sgen_gn_init_pop();
        return;
    }

    sgen_gn_eval_all();

    /* Select top-2 elites */
    uint32_t e0 = 0u, e1 = 1u;
    if (sgen_gn_fitness[1] > sgen_gn_fitness[0]) {
        e0 = 1u;
        e1 = 0u;
    }
    for (p = 2u; p < SGEN_GN_POP; p++) {
        if (sgen_gn_fitness[p] > sgen_gn_fitness[e0]) {
            e1 = e0;
            e0 = p;
        } else if (sgen_gn_fitness[p] > sgen_gn_fitness[e1]) {
            e1 = p;
        }
    }

    sgen_gn_gene_t next_pop[SGEN_GN_POP][SGEN_GN_LEN];
    uint8_t next_ratings[SGEN_GN_POP];
    memset(next_ratings, 0, sizeof(next_ratings));
    next_ratings[0] = sgen_gn_ratings[e0];
    next_ratings[1] = sgen_gn_ratings[e1];
    for (s = 0u; s < SGEN_GN_LEN; s++) {
        next_pop[0][s] = sgen_gn_pop[e0][s];
        next_pop[1][s] = sgen_gn_pop[e1][s];
    }

    uint32_t xover_pct = (uint32_t)sgen_ch.gn_xover;
    uint32_t mut_pct   = (uint32_t)sgen_ch.gn_mut;
    uint16_t lock      = sgen_ch.gn_lock_mask;

    /* Breed remaining 6 individuals via tournament + 1-pt/2-pt/uniform crossover + mutation */
    for (p = 2u; p < SGEN_GN_POP; p++) {
        uint32_t pa = sgen_gn_tournament();
        uint32_t pb = sgen_gn_tournament();
        int do_xover = (xover_pct > 0u) && ((sgen_ch_xorshift(&sgen_gn_rng) % 100u) < xover_pct);
        uint32_t xmode = (sgen_gn_cur_gen + p) % 3u; /* 0=1-pt, 1=2-pt, 2=uniform */
        uint32_t pt1 = 1u + (sgen_ch_xorshift(&sgen_gn_rng) % (SGEN_GN_LEN - 2u));
        uint32_t pt2 = pt1 + 1u + (sgen_ch_xorshift(&sgen_gn_rng) % (SGEN_GN_LEN - pt1));

        for (s = 0u; s < SGEN_GN_LEN; s++) {
            /* Locked steps survive evolution strictly untouched */
            if ((lock >> s) & 1u) {
                next_pop[p][s] = sgen_gn_best[s];
                continue;
            }

            sgen_gn_gene_t g;
            if (!do_xover) {
                g = sgen_gn_pop[pa][s];
            } else if (xmode == 0u) {
                g = (s < pt1) ? sgen_gn_pop[pa][s] : sgen_gn_pop[pb][s];
            } else if (xmode == 1u) {
                g = (s >= pt1 && s < pt2) ? sgen_gn_pop[pb][s] : sgen_gn_pop[pa][s];
            } else {
                g = (sgen_ch_xorshift(&sgen_gn_rng) & 1u) ? sgen_gn_pop[pa][s] : sgen_gn_pop[pb][s];
            }

            /* Per-gene mutation scaled cleanly so gn_mut=0% never mutates, gn_mut=100% mutates ~45% genes */
            uint32_t gene_mut_thr = (mut_pct * 45u + 50u) / 100u;
            if (mut_pct > 0u && gene_mut_thr == 0u) gene_mut_thr = 1u;
            if ((sgen_ch_xorshift(&sgen_gn_rng) % 100u) < gene_mut_thr) {
                uint32_t mkind = sgen_ch_xorshift(&sgen_gn_rng) % 4u;
                if (mkind == 0u) {
                    int32_t delta = (int32_t)(sgen_ch_xorshift(&sgen_gn_rng) % 5u) - 2;
                    if (delta == 0) delta = 1;
                    g.note_deg = (int8_t)sgen_ch_clamp((int32_t)g.note_deg + delta, -7, 14);
                } else if (mkind == 1u) {
                    g.hit = g.hit ? 0u : 1u;
                } else if (mkind == 2u) {
                    int32_t dv = (int32_t)(sgen_ch_xorshift(&sgen_gn_rng) % 33u) - 16;
                    g.vel = (uint8_t)sgen_ch_clamp((int32_t)g.vel + dv, 48, 127);
                } else {
                    g.flags ^= (sgen_ch_xorshift(&sgen_gn_rng) & 1u) ? SF_ACCENT : SF_SLIDE;
                }
            }
            next_pop[p][s] = g;
        }
    }

    for (p = 0u; p < SGEN_GN_POP; p++) {
        for (s = 0u; s < SGEN_GN_LEN; s++) {
            sgen_gn_pop[p][s] = next_pop[p][s];
        }
        sgen_gn_ratings[p] = next_ratings[p];
    }

    if (sgen_gn_cur_gen < 255u) sgen_gn_cur_gen++;
    if (sgen_ch.gn_gen < 32u) sgen_ch.gn_gen++;
    sgen_gn_gen_param = sgen_ch.gn_gen;

    sgen_gn_eval_all();
}

static inline void sgen_genetic_toggle_lock(uint32_t step)
{
    uint32_t st = step & 15u;
    sgen_ch_ensure_defaults();
    sgen_ch.gn_lock_mask ^= (uint16_t)(1u << st);
    if (sgen_gn_pop_valid && ((sgen_ch.gn_lock_mask >> st) & 1u)) {
        uint32_t p;
        for (p = 0u; p < SGEN_GN_POP; p++) {
            sgen_gn_pop[p][st] = sgen_gn_best[st];
        }
    }
}

static inline void sgen_genetic_set_rating(uint32_t idx, uint8_t rating)
{
    sgen_ch_ensure_defaults();
    if (idx >= SGEN_GN_POP) return;
    sgen_gn_ratings[idx] = (uint8_t)sgen_ch_clamp((int32_t)rating, 0, 100);
    if (sgen_gn_pop_valid) {
        sgen_gn_eval_all();
    }
}

static void sgen_run_genetic(track_t *t, step_t *dst_steps, uint32_t max_steps)
{
    step_t *out = (step_t *)0;
    uint32_t len, i;
    sgen_ch_ensure_defaults();
    len = sgen_ch_prep_dst(t, dst_steps, max_steps, &out);
    if (!out || len == 0u) return;

    uint32_t target   = (uint32_t)sgen_ch.gn_target;
    int32_t  base_oct = (int32_t)sgen_ch.gn_oct;
    uint32_t root     = (uint32_t)sgen_ch_clamp(t->p[P_ROOT], 0, 11);
    uint32_t mode     = sgen_ch_mode_of_scale(t->p[P_SCALE]);
    int      is_drum  = sgen_ch_is_drum(t);

    /* Initialize or synchronize evolutionary state with config parameters */
    if (!sgen_gn_pop_valid || sgen_ch.gn_seed != sgen_gn_cur_seed ||
        sgen_ch.gn_gen < sgen_gn_gen_param) {
        uint8_t wanted_gen = sgen_ch.gn_gen;
        sgen_gn_init_pop();
        sgen_ch.gn_gen = 1u;
        sgen_gn_gen_param = 1u;
        while (sgen_ch.gn_gen < wanted_gen) {
            sgen_genetic_evolve_step();
        }
    } else {
        if (target != (uint32_t)sgen_gn_cur_target) {
            sgen_gn_eval_all();
        }
        while (sgen_ch.gn_gen > sgen_gn_gen_param) {
            uint8_t target_gen = sgen_ch.gn_gen;
            sgen_ch.gn_gen = sgen_gn_gen_param;
            sgen_genetic_evolve_step();
            if (sgen_ch.gn_gen < target_gen) {
                sgen_ch.gn_gen = target_gen;
            }
        }
    }
    sgen_gn_gen_param = sgen_ch.gn_gen;

    uint32_t note_cnt = 0u;
    for (i = 0u; i < len; i++) {
        step_t *s = &out[i];
        uint32_t si = i & 15u;
        const sgen_gn_gene_t *g = &sgen_gn_best[si];
        sgen_ch_zero_step(s);

        if (g->hit) {
            note_cnt++;
            s->time = ST_NOTE;
            if (is_drum) {
                uint8_t hit = 0u;
                int32_t d = ((int32_t)g->note_deg % 7 + 7) % 7;
                if (si == 0u || (si % 4u) == 0u || d == 0) hit |= (uint8_t)(1u << DV_KICK);
                if ((si % 4u) == 2u || d == 4)              hit |= (uint8_t)(1u << DV_SNARE);
                if ((si & 1u) || d == 2 || d == 6)          hit |= (uint8_t)(1u << ((g->flags & SF_SLIDE) ? DV_HATO : DV_HATC));
                if (d == 3)                                 hit |= (uint8_t)(1u << DV_TOM);
                if (d == 5)                                 hit |= (uint8_t)(1u << DV_RIM);
                if (!hit) hit = (uint8_t)(1u << DV_HATC);
                s->hit = hit;
                s->vel = (uint8_t)sgen_ch_clamp((int32_t)g->vel, 1, 127);
                if (g->flags & SF_ACCENT) {
                    s->acc = hit;
                    s->flags |= SF_ACCENT;
                }
            } else {
                s->n = 1u;
                s->note[0] = sgen_ch_scale_note(root, mode, (int32_t)g->note_deg, base_oct);
                s->vel = (uint8_t)sgen_ch_clamp((int32_t)g->vel, 1, 127);
                s->flags = (uint8_t)(g->flags & (SF_ACCENT | SF_SLIDE));
            }
        } else if (target == SGEN_GN_MINIMAL && i > 0u && out[i - 1u].time == ST_NOTE && (si & 1u) == 1u && !is_drum) {
            s->time = ST_TIE;
        } else {
            s->time = ST_REST;
        }
    }

    if (note_cnt == 0u && len > 0u) {
        step_t *s0 = &out[0];
        s0->time = ST_NOTE;
        if (is_drum) {
            s0->hit = (uint8_t)(1u << DV_KICK);
            s0->vel = 100u;
        } else {
            s0->n = 1u;
            s0->note[0] = sgen_ch_scale_note(root, mode, 0, base_oct);
            s0->vel = 100u;
        }
    }

    if (!dst_steps) sgen_ch_mark_active(t);
}

#endif /* UNLEASHED_SEQ_GEN_CHAOS_C */
