/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Theoretical & Mathematical Generative Sequencers (Lote 3 — Part B):
 *   1. SIEVES   - Xenakis Residual Sieves (modular congruence Boolean masks for pitch & rhythm)
 *   2. MESSIAEN - Messiaen's 7 Modes of Limited Transposition + Non-Retrogradable Palindromic Rhythms
 *   3. VOICELDR - Parsimonious SATB / 4-Voice Leading Polyphonic Progression Engine
 *
 * Self-contained module supporting NTRK=8, PREVIEW (dst_steps != NULL, non-destructive)
 * and PRINT TO STEP (dst_steps == NULL), plus drum track fallback. */
#ifndef UNLEASHED_SEQ_GEN_MATH_C
#define UNLEASHED_SEQ_GEN_MATH_C

enum {
    SV_EXPR_XENAK1 = 0, /* (3 & 4) | 5 */
    SV_EXPR_MAJ_EQ,     /* 3 & 5 */
    SV_EXPR_SYMM,       /* 4 ^ 6 */
    SV_EXPR_TRIPLE,     /* (2 & 3) | (5 & 7) */
    SV_EXPR_SPARSE,     /* 5 & 7 */
    SV_EXPR_DENSE,      /* (2 | 3) & !4 */
    SV_EXPR_N
};

enum { SV_OP_OR = 0, SV_OP_AND, SV_OP_XOR, SV_OP_DIFF, SV_OP_N };
enum { SV_ORD_RAND = 0, SV_ORD_Z_ASC, SV_ORD_Z_DESC, SV_ORD_Z_PEND, SV_ORD_N };
enum { MS_CONTOUR_UPDN = 0, MS_CONTOUR_BIRD, MS_CONTOUR_CHORD, MS_CONTOUR_SYMM, MS_CONTOUR_N };
enum { VL_PROG_IVI = 0, VL_PROG_IIVI, VL_PROG_IBVI, VL_PROG_COLTRANE, VL_PROG_DORIAN, VL_PROG_SUS4, VL_PROG_N };

static const char *const N_SV_EXPR[SV_EXPR_N] = {"XENAK1", "MAJ_EQ", "SYMM", "TRIPLE", "SPARSE", "DENSE"};
static const char *const N_SV_OP[SV_OP_N] = {"OR", "AND", "XOR", "DIFF"};
static const char *const N_MS_MODE[7] = {"MODE 1", "MODE 2", "MODE 3", "MODE 4", "MODE 5", "MODE 6", "MODE 7"};
static const char *const N_MS_CONT[MS_CONTOUR_N] = {"UP-DN", "BIRD", "CHORD", "SYMM"};
static const char *const N_VL_PROG[VL_PROG_N] = {"I-vi-45", "ii-5-16", "i-6-3-7", "COLTRN", "DORIAN", "SUS4"};

/* Authentic Messiaen 7 Modes of Limited Transposition (12-TET pitch-class bitmasks) */
static const uint16_t SGEN_MESSIAEN_MASK[7] = {
    0x555u, /* Mode 1: Whole Tone [2,2,2,2,2,2] -> {0,2,4,6,8,10} */
    0xB6Du, /* Mode 2: Octatonic [2,1] -> {0,2,3,5,6,8,9,11} */
    0xDDDu, /* Mode 3: [2,1,1] -> {0,2,3,4,6,7,8,10,11} */
    0x9E7u, /* Mode 4: [1,1,3,1] -> {0,1,2,5,6,7,8,11} */
    0x8E3u, /* Mode 5: [1,4,1] -> {0,1,5,6,7,11} */
    0xD75u, /* Mode 6: [2,2,1,1] -> {0,2,4,5,6,8,10,11} */
    0xBEFu, /* Mode 7: [1,1,1,2,1] -> {0,1,2,3,5,6,7,8,9,11} */
};

typedef struct {
    /* SIEVES */
    uint8_t sv_expr;    /* 0..5 */
    uint8_t sv_m1;      /* 2..13 */
    uint8_t sv_s1;      /* 0..12 */
    uint8_t sv_m2;      /* 2..13 */
    uint8_t sv_s2;      /* 0..12 */
    uint8_t sv_op;      /* 0=OR, 1=AND, 2=XOR, 3=DIFF */
    uint8_t sv_oct;     /* 1..3 octave span */
    uint8_t sv_seed;    /* 1..127 */
    uint8_t sv_order;   /* 0=RAND (legacy), 1=Z_ASC, 2=Z_DESC, 3=Z_PEND */
    /* MESSIAEN */
    uint8_t ms_mode;    /* 0..6 */
    uint8_t ms_transp;  /* 0..11 */
    uint8_t ms_palin;   /* 0..5 */
    uint8_t ms_contour; /* 0=UP-DN, 1=BIRD, 2=CHORD, 3=SYMM */
    uint8_t ms_oct;     /* 1..3 octave span */
    uint8_t ms_dens;    /* 10..100 */
    uint8_t ms_seed;    /* 1..127 */
    /* VOICELDR */
    uint8_t vl_prog;    /* 0..5 */
    uint8_t vl_orn;     /* 0..100 passing/ornament % */
    uint8_t vl_bass;    /* 0..1 bass root doubling */
    uint8_t vl_oct;     /* 2..4 base octave */
    uint8_t vl_dens;    /* 20..100 */
    uint8_t vl_seed;    /* 1..127 */
    uint8_t inited;
} sgen_math_cfg_t;

static sgen_math_cfg_t sgen_ma;

/* UI / test telemetry buffers */
static uint8_t sgen_sv_mask[32];
static uint8_t sgen_ms_palin_mask[32];
static uint8_t sgen_vl_chords[16][4];
static uint8_t sgen_vl_chord_count;

static void sgen_ma_ensure_defaults(void)
{
    if (!sgen_ma.inited) {
        sgen_ma.sv_expr = SV_EXPR_XENAK1;
        sgen_ma.sv_m1 = 3u;
        sgen_ma.sv_s1 = 0u;
        sgen_ma.sv_m2 = 4u;
        sgen_ma.sv_s2 = 0u;
        sgen_ma.sv_op = SV_OP_OR;
        sgen_ma.sv_oct = 2u;
        sgen_ma.sv_seed = 1u;
        sgen_ma.sv_order = SV_ORD_RAND;

        sgen_ma.ms_mode = 1u;
        sgen_ma.ms_transp = 0u;
        sgen_ma.ms_palin = 1u;
        sgen_ma.ms_contour = MS_CONTOUR_UPDN;
        sgen_ma.ms_oct = 2u;
        sgen_ma.ms_dens = 75u;
        sgen_ma.ms_seed = 1u;

        sgen_ma.vl_prog = VL_PROG_IVI;
        sgen_ma.vl_orn = 0u;
        sgen_ma.vl_bass = 0u;
        sgen_ma.vl_oct = 3u;
        sgen_ma.vl_dens = 80u;
        sgen_ma.vl_seed = 1u;

        sgen_ma.inited = 1u;
    }
    if (sgen_ma.sv_m1 < 2u) sgen_ma.sv_m1 = 3u;
    if (sgen_ma.sv_m2 < 2u) sgen_ma.sv_m2 = 4u;
    if (!sgen_ma.sv_oct) sgen_ma.sv_oct = 2u;
    if (!sgen_ma.sv_seed) sgen_ma.sv_seed = 1u;
    if (!sgen_ma.ms_oct) sgen_ma.ms_oct = 2u;
    if (!sgen_ma.ms_dens) sgen_ma.ms_dens = 75u;
    if (!sgen_ma.ms_seed) sgen_ma.ms_seed = 1u;
    if (!sgen_ma.vl_oct) sgen_ma.vl_oct = 3u;
    if (!sgen_ma.vl_dens) sgen_ma.vl_dens = 80u;
    if (!sgen_ma.vl_seed) sgen_ma.vl_seed = 1u;
}

static inline uint32_t sgen_ma_xorshift(uint32_t *st)
{
    uint32_t x = *st ? *st : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return x;
}

static inline int32_t sgen_ma_clamp(int32_t v, int32_t lo, int32_t hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline int32_t sgen_ma_abs(int32_t v)
{
    return v < 0 ? -v : v;
}

static void sgen_ma_mark_active(track_t *t)
{
    uint32_t i, len = (uint32_t)sgen_ma_clamp(t->p[P_SLEN], 1, NSTEP);
    uint8_t any = 0u;
    for (i = 0u; i < len; i++) {
        if (t->step[i].time == ST_NOTE && (t->step[i].n || t->step[i].hit)) {
            any = 1u;
            break;
        }
    }
    t->seq_active = any;
}

static uint32_t sgen_ma_prep_dst(track_t *t, step_t *dst_steps, uint32_t max_steps, step_t **out_steps)
{
    uint32_t len;
    if (!t) {
        *out_steps = NULL;
        return 0u;
    }
    len = (uint32_t)sgen_ma_clamp(t->p[P_SLEN], 1, NSTEP);
    if (dst_steps) {
        if (max_steps == 0u) {
            *out_steps = NULL;
            return 0u;
        }
        if (len > max_steps) len = max_steps;
        *out_steps = dst_steps;
    } else {
        *out_steps = t->step;
    }
    return len;
}

/* ============================================================================
 * 1. SIEVES — Xenakis Residual Sieves (Modular Congruence Boolean Expressions)
 * ============================================================================ */
static inline int sgen_sv_cong(uint32_t n, uint32_t mod, uint32_t shift)
{
    return mod ? ((n % mod) == (shift % mod)) : 0;
}

static inline int sgen_sv_op_eval(int a, int b, uint32_t op)
{
    switch (op & 3u) {
    case SV_OP_OR:   return (a || b) ? 1 : 0;
    case SV_OP_AND:  return (a && b) ? 1 : 0;
    case SV_OP_XOR:  return ((a ? 1 : 0) ^ (b ? 1 : 0));
    default:         return (a && !b) ? 1 : 0; /* DIFF: A \ B */
    }
}

static int sgen_sv_expr_eval(uint32_t expr, uint32_t n, uint32_t s1, uint32_t s2)
{
    switch (expr % SV_EXPR_N) {
    case SV_EXPR_XENAK1: /* (3 & 4) | 5 */
        return (sgen_sv_cong(n, 3u, s1) && sgen_sv_cong(n, 4u, s2)) || sgen_sv_cong(n, 5u, s1);
    case SV_EXPR_MAJ_EQ: /* 3 & 5 */
        return sgen_sv_cong(n, 3u, s1) && sgen_sv_cong(n, 5u, s2);
    case SV_EXPR_SYMM:   /* 4 ^ 6 */
        return (sgen_sv_cong(n, 4u, s1) ^ sgen_sv_cong(n, 6u, s2)) != 0;
    case SV_EXPR_TRIPLE: /* (2 & 3) | (5 & 7) */
        return (sgen_sv_cong(n, 2u, s1) && sgen_sv_cong(n, 3u, s2)) ||
               (sgen_sv_cong(n, 5u, s1) && sgen_sv_cong(n, 7u, s2));
    case SV_EXPR_SPARSE: /* 5 & 7 */
        return sgen_sv_cong(n, 5u, s1) && sgen_sv_cong(n, 7u, s2);
    default:             /* DENSE: (2 | 3) & !4 */
        return (sgen_sv_cong(n, 2u, s1) || sgen_sv_cong(n, 3u, s2)) && !sgen_sv_cong(n, 4u, s1);
    }
}

static void sgen_run_sieves(track_t *t, step_t *dst_steps, uint32_t max_steps)
{
    step_t *out = NULL;
    uint32_t len, i;
    sgen_ma_ensure_defaults();
    len = sgen_ma_prep_dst(t, dst_steps, max_steps, &out);
    if (!out || len == 0u) return;

    uint32_t expr = (uint32_t)(sgen_ma.sv_expr % SV_EXPR_N);
    uint32_t m1 = (uint32_t)sgen_ma_clamp((int32_t)sgen_ma.sv_m1, 2, 13);
    uint32_t s1 = (uint32_t)sgen_ma_clamp((int32_t)sgen_ma.sv_s1, 0, 12);
    uint32_t m2 = (uint32_t)sgen_ma_clamp((int32_t)sgen_ma.sv_m2, 2, 13);
    uint32_t s2 = (uint32_t)sgen_ma_clamp((int32_t)sgen_ma.sv_s2, 0, 12);
    uint32_t op = (uint32_t)(sgen_ma.sv_op & 3u);
    int32_t oct_span = sgen_ma_clamp((int32_t)sgen_ma.sv_oct, 1, 3);
    uint32_t seed = sgen_ma.sv_seed ? sgen_ma.sv_seed : 1u;
    uint32_t root = (uint32_t)sgen_ma_clamp(t->p[P_ROOT], 0, 11);
    int is_drum = drum_track(t);
    uint32_t rng = 0x7F4A7C15u ^ (seed * 2654435761u) ^ (expr << 10) ^ (m1 << 16) ^ (m2 << 22) ^ (op << 6);

    /* Construct pitch-class sieve over 0..11 via (M1_s1 <op> M2_s2) */
    uint8_t pcs[12];
    uint32_t npc = 0u;
    uint32_t pc;
    for (pc = 0u; pc < 12u; pc++) {
        int h1 = sgen_sv_cong(pc, m1, s1);
        int h2 = sgen_sv_cong(pc, m2, s2);
        if (sgen_sv_op_eval(h1, h2, op)) {
            pcs[npc++] = (uint8_t)pc;
        }
    }
    if (npc == 0u) {
        /* Scan extended integer sieve space 0..35 mod 12 before root fallback */
        uint8_t seen[12];
        memset(seen, 0, sizeof seen);
        for (i = 0u; i < 36u; i++) {
            int h1 = sgen_sv_cong(i, m1, s1);
            int h2 = sgen_sv_cong(i, m2, s2);
            if (sgen_sv_op_eval(h1, h2, op)) {
                uint32_t mpc = i % 12u;
                if (!seen[mpc]) {
                    seen[mpc] = 1u;
                    pcs[npc++] = (uint8_t)mpc;
                }
            }
        }
    }
    if (npc == 0u) {
        pcs[npc++] = (uint8_t)(s1 % 12u);
    }

    uint32_t sv_ord = (uint32_t)(sgen_ma.sv_order % SV_ORD_N);
    uint8_t zset[36];
    uint32_t nz = 0u;
    if (sv_ord != SV_ORD_RAND) {
        /* True Xenakis ordered integer sieve S in [0, 12 * oct_span) preserving lcm(m1, m2) periodicity */
        uint32_t zmax = (uint32_t)oct_span * 12u;
        if (zmax > 36u) zmax = 36u;
        for (uint32_t z = 0u; z < zmax; z++) {
            int h1 = sgen_sv_cong(z, m1, s1);
            int h2 = sgen_sv_cong(z, m2, s2);
            if (sgen_sv_op_eval(h1, h2, op)) {
                zset[nz++] = (uint8_t)z;
            }
        }
        if (nz == 0u) {
            zset[nz++] = (uint8_t)(s1 % 12u);
        }
    }

    for (i = 0u; i < 32u; i++) sgen_sv_mask[i] = 0u;

    uint32_t note_idx = 0u;
    int any = 0;
    for (i = 0u; i < len; i++) {
        step_t *s = &out[i];
        int r_hit = sgen_sv_expr_eval(expr, i, s1, s2);
        int u_hit = sgen_sv_op_eval(sgen_sv_cong(i, m1, s1), sgen_sv_cong(i, m2, s2), op);
        if (i < 32u) sgen_sv_mask[i] = (uint8_t)(r_hit ? 1u : 0u);

        memset(s, 0, sizeof *s);
        if (r_hit) {
            s->time = ST_NOTE;
            if (is_drum) {
                uint8_t hit = 0u;
                if (sgen_sv_cong(i, m1, s1)) hit |= (1u << DV_KICK);
                if (sgen_sv_cong(i, m2, s2)) hit |= (1u << DV_SNARE);
                if (u_hit) hit |= (1u << DV_HATC);
                if (!hit) hit = (uint8_t)(1u << ((i & 3u) == 0u ? DV_KICK : DV_RIM));
                s->hit = hit;
                if (u_hit && (i & 3u) == 0u) s->acc = (uint8_t)(hit & 0x0Fu);
                s->vel = (uint8_t)(u_hit ? 116u : 92u);
            } else if (sv_ord != SV_ORD_RAND) {
                uint32_t pos = 0u;
                if (sv_ord == SV_ORD_Z_ASC) {
                    pos = note_idx % nz;
                } else if (sv_ord == SV_ORD_Z_DESC) {
                    pos = (nz - 1u) - (note_idx % nz);
                } else { /* SV_ORD_Z_PEND: triangle wave over 0..nz-1 */
                    if (nz <= 1u) {
                        pos = 0u;
                    } else {
                        uint32_t period = (nz - 1u) * 2u;
                        uint32_t ph = note_idx % period;
                        pos = (ph < nz) ? ph : (period - ph);
                    }
                }
                int32_t semi = (int32_t)root + 36 + (int32_t)zset[pos];
                s->n = 1u;
                s->note[0] = (uint8_t)sgen_ma_clamp(semi, 24, 108);
                s->vel = (uint8_t)sgen_ma_clamp(88 + (u_hit ? 26 : 0), 70, 127);
                if (u_hit) s->flags |= SF_ACCENT;
                note_idx++;
            } else {
                uint32_t pick = (note_idx + (sgen_ma_xorshift(&rng) % npc)) % npc;
                int32_t oct_off = (int32_t)((sgen_ma_xorshift(&rng) + (uint32_t)(u_hit ? 1u : 0u)) % (uint32_t)oct_span);
                int32_t semi = (int32_t)root + 12 * (3 + oct_off) + (int32_t)pcs[pick];
                s->n = 1u;
                s->note[0] = (uint8_t)sgen_ma_clamp(semi, 24, 108);
                s->vel = (uint8_t)sgen_ma_clamp(86 + (u_hit ? 28 : 0) + (int32_t)(sgen_ma_xorshift(&rng) & 7u), 70, 127);
                if (u_hit) s->flags |= SF_ACCENT;
                note_idx++;
            }
            any = 1;
        } else {
            s->time = ST_REST;
        }
    }

    if (!any) {
        step_t *s0 = &out[0];
        memset(s0, 0, sizeof *s0);
        s0->time = ST_NOTE;
        s0->vel = 104u;
        if (is_drum) {
            s0->hit = (1u << DV_KICK);
        } else {
            s0->n = 1u;
            s0->note[0] = (uint8_t)sgen_ma_clamp((int32_t)root + 48 + (int32_t)pcs[0], 24, 108);
        }
        sgen_sv_mask[0] = 1u;
    }

    if (!dst_steps) sgen_ma_mark_active(t);
}

/* ============================================================================
 * 2. MESSIAEN — 7 Modes of Limited Transposition + Palindromic Rhythms
 * ============================================================================ */
static void sgen_run_messiaen(track_t *t, step_t *dst_steps, uint32_t max_steps)
{
    step_t *out = NULL;
    uint32_t len, i;
    sgen_ma_ensure_defaults();
    len = sgen_ma_prep_dst(t, dst_steps, max_steps, &out);
    if (!out || len == 0u) return;

    uint32_t mode = (uint32_t)(sgen_ma.ms_mode % 7u);
    uint32_t transp = (uint32_t)(sgen_ma.ms_transp % 12u);
    uint32_t palin = (uint32_t)(sgen_ma.ms_palin % 6u);
    uint32_t contour = (uint32_t)(sgen_ma.ms_contour % MS_CONTOUR_N);
    int32_t oct_span = sgen_ma_clamp((int32_t)sgen_ma.ms_oct, 1, 3);
    uint32_t dens = (uint32_t)sgen_ma_clamp((int32_t)sgen_ma.ms_dens, 10, 100);
    uint32_t seed = sgen_ma.ms_seed ? sgen_ma.ms_seed : 1u;
    uint32_t root = (uint32_t)sgen_ma_clamp(t->p[P_ROOT], 0, 11);
    uint32_t eff_root = (root + transp) % 12u;
    int is_drum = drum_track(t);
    uint32_t rng = 0x5A17D293u ^ (seed * 2654435761u) ^ (mode << 12) ^ (transp << 8) ^ (palin << 4);

    /* Extract mode pitch classes from authentic Messiaen bitmask */
    uint16_t mask = SGEN_MESSIAEN_MASK[mode];
    uint8_t pcs[12];
    uint32_t npc = 0u;
    for (i = 0u; i < 12u; i++) {
        if ((mask >> i) & 1u) pcs[npc++] = (uint8_t)i;
    }

    /* Construct strictly symmetric non-retrogradable palindromic onset pattern */
    static const uint8_t PALIN_CELL[6][16] = {
        {1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1}, /* 0: symmetric cell */
        {1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0}, /* 1: [3,2,3] Quatuor */
        {1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0}, /* 2: [2,3,2] Added value */
        {1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0}, /* 3: [1,2,3,2,1] */
        {1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1}, /* 4: [1,1,2,1,1] Birdsong */
        {1, 0, 0, 0, 1, 1, 0, 0, 1, 0, 0, 0, 1, 1, 0, 0}, /* 5: [4,1,3,1,4] Liturgical */
    };
    uint8_t hits[NSTEP];
    uint32_t half = (len + 1u) / 2u;
    for (i = 0u; i < half; i++) {
        uint8_t base_h = PALIN_CELL[palin][i & 15u];
        uint32_t r = sgen_ma_xorshift(&rng) % 100u;
        if (palin == 0u) {
            hits[i] = (i == 0u || r < dens) ? 1u : 0u;
        } else {
            hits[i] = (i == 0u || (base_h && r < (dens + 20u)) || (!base_h && dens > 85u && r < (dens - 75u))) ? 1u : 0u;
        }
    }
    hits[0] = 1u;
    for (i = 0u; i < half; i++) {
        hits[len - 1u - i] = hits[i];
    }
    for (i = 0u; i < 32u; i++) {
        sgen_ms_palin_mask[i] = (i < len) ? hits[i] : 0u;
    }

    /* Precompute melodic degree sequence within mode (supporting SYMM arch) */
    uint32_t total_tones = npc * (uint32_t)oct_span;
    int32_t degs[NSTEP];
    uint32_t cur = 0u;
    for (i = 0u; i < len; i++) {
        if (contour == MS_CONTOUR_UPDN) {
            uint32_t period = total_tones > 1u ? (total_tones * 2u - 2u) : 1u;
            uint32_t ph = i % period;
            degs[i] = (int32_t)(ph < total_tones ? ph : (period - ph));
        } else if (contour == MS_CONTOUR_BIRD) {
            uint32_t jump = 1u + (sgen_ma_xorshift(&rng) % (npc > 2u ? 3u : 1u));
            if (i & 1u) cur = (cur + jump) % total_tones;
            else cur = (cur + total_tones - (jump % total_tones)) % total_tones;
            degs[i] = (int32_t)cur;
        } else if (contour == MS_CONTOUR_CHORD) {
            degs[i] = (int32_t)((i / 2u + (sgen_ma_xorshift(&rng) % npc)) % total_tones);
        } else {
            /* SYMM: palindromic arch in both pitch and rhythm */
            if (i < half) {
                uint32_t step_up = (i * 2u + (sgen_ma_xorshift(&rng) & 1u)) % total_tones;
                degs[i] = (int32_t)step_up;
                degs[len - 1u - i] = (int32_t)step_up;
            }
        }
    }

    for (i = 0u; i < len; i++) {
        step_t *s = &out[i];
        memset(s, 0, sizeof *s);
        if (hits[i]) {
            s->time = ST_NOTE;
            int is_palin_center = (i == 0u || i == len - 1u || (len >= 3u && i == len / 2u));
            if (is_drum) {
                uint8_t hit = 0u;
                if (i == 0u || i == len - 1u) hit |= (1u << DV_KICK);
                else if (is_palin_center) hit |= (1u << DV_SNARE);
                else hit |= (1u << ((i & 1u) ? DV_HATC : DV_TOM));
                s->hit = hit;
                if (is_palin_center) s->acc = hit;
                s->vel = (uint8_t)(is_palin_center ? 118u : 94u);
            } else if (contour == MS_CONTOUR_CHORD) {
                uint32_t d0 = (uint32_t)degs[i];
                uint32_t k, n_voices = (npc >= 4u) ? 4u : 3u;
                s->n = (uint8_t)n_voices;
                for (k = 0u; k < n_voices; k++) {
                    uint32_t dk = (d0 + k * 2u) % total_tones;
                    uint32_t oct_k = dk / npc;
                    uint32_t pc_k = pcs[dk % npc];
                    int32_t midi = (int32_t)eff_root + 12 * (3 + (int32_t)oct_k) + (int32_t)pc_k;
                    s->note[k] = (uint8_t)sgen_ma_clamp(midi, 24, 108);
                }
                s->vel = (uint8_t)(is_palin_center ? 116u : 92u);
                if (is_palin_center) s->flags |= SF_ACCENT;
            } else {
                uint32_t d0 = (uint32_t)degs[i];
                uint32_t oct_k = d0 / npc;
                uint32_t pc_k = pcs[d0 % npc];
                int32_t midi = (int32_t)eff_root + 12 * (3 + (int32_t)oct_k) + (int32_t)pc_k;
                s->n = 1u;
                s->note[0] = (uint8_t)sgen_ma_clamp(midi, 24, 108);
                s->vel = (uint8_t)(is_palin_center ? 116u : 90u);
                if (is_palin_center) s->flags |= SF_ACCENT;
            }
        } else {
            s->time = ST_REST;
        }
    }

    if (!dst_steps) sgen_ma_mark_active(t);
}

/* ============================================================================
 * 3. VOICELDR — Parsimonious SATB / 4-Voice Leading Polyphonic Engine
 * ============================================================================ */
typedef struct {
    uint8_t nchords;
    uint8_t pc[6][4]; /* 4 pitch classes per chord relative to root */
} sgen_vl_prog_t;

static const sgen_vl_prog_t SGEN_VL_PROGS[VL_PROG_N] = {
    /* 0: I - vi - IV - V (Cmaj7 - Am7 - Fmaj7 - G7) */
    {4u, {{0, 4, 7, 11}, {9, 0, 4, 7}, {5, 9, 0, 4}, {7, 11, 2, 5}}},
    /* 1: ii - V - I - vi (Dm7 - G7 - Cmaj7 - Am7) */
    {4u, {{2, 5, 9, 0}, {7, 11, 2, 5}, {0, 4, 7, 11}, {9, 0, 4, 7}}},
    /* 2: i - bVI - bIII - bVII (Cm7 - Abmaj7 - Ebmaj7 - Bb7) */
    {4u, {{0, 3, 7, 10}, {8, 0, 3, 7}, {3, 7, 10, 2}, {10, 2, 5, 8}}},
    /* 3: Coltrane Changes (Cmaj7 - Eb7 - Abmaj7 - B7 - Emaj7 - G7) */
    {6u, {{0, 4, 7, 11}, {3, 7, 10, 1}, {8, 0, 3, 7}, {11, 3, 6, 9}, {4, 8, 11, 3}, {7, 11, 2, 5}}},
    /* 4: Modal Dorian (Cm7 - Dm7 - F7 - Gm7) */
    {4u, {{0, 3, 7, 10}, {2, 5, 9, 0}, {5, 9, 0, 3}, {7, 10, 2, 5}}},
    /* 5: Film Sus4 (C7sus4 - Abmaj7 - F7sus4 - G7sus4) */
    {4u, {{0, 5, 7, 10}, {8, 0, 3, 7}, {5, 10, 0, 3}, {7, 0, 2, 5}}},
};

static const uint8_t SGEN_VL_PERM4[24][4] = {
    {0, 1, 2, 3}, {0, 1, 3, 2}, {0, 2, 1, 3}, {0, 2, 3, 1}, {0, 3, 1, 2}, {0, 3, 2, 1},
    {1, 0, 2, 3}, {1, 0, 3, 2}, {1, 2, 0, 3}, {1, 2, 3, 0}, {1, 3, 0, 2}, {1, 3, 2, 0},
    {2, 0, 1, 3}, {2, 0, 3, 1}, {2, 1, 0, 3}, {2, 1, 3, 0}, {2, 3, 0, 1}, {2, 3, 1, 0},
    {3, 0, 1, 2}, {3, 0, 2, 1}, {3, 1, 0, 2}, {3, 1, 2, 0}, {3, 2, 0, 1}, {3, 2, 1, 0},
};

static int32_t sgen_vl_nearest_pc(int32_t ref_midi, uint32_t abs_pc, int32_t lo, int32_t hi)
{
    int32_t base = ((ref_midi - (int32_t)abs_pc) / 12) * 12 + (int32_t)abs_pc;
    int32_t best = sgen_ma_clamp(base, lo, hi);
    int32_t best_d = 1000;
    int32_t off;
    for (off = -24; off <= 24; off += 12) {
        int32_t cand = base + off;
        if (cand >= lo && cand <= hi && (uint32_t)(cand % 12) == abs_pc) {
            int32_t d = sgen_ma_abs(cand - ref_midi);
            if (d < best_d) {
                best_d = d;
                best = cand;
            }
        }
    }
    return best;
}

static void sgen_vl_solve_next(const uint8_t prev[4], const uint8_t next_pcs[4],
                               uint32_t root, int32_t lo, int32_t hi,
                               uint8_t bass_double, uint8_t out_notes[4])
{
    int32_t best_l1 = 100000;
    int32_t best_tie = 100000;
    uint8_t best[4] = {prev[0], prev[1], prev[2], prev[3]};
    int32_t center = (lo + hi) / 2;
    uint32_t p, v;

    if (bass_double) {
        static const uint8_t PERM3[6][3] = {
            {1, 2, 3}, {1, 3, 2}, {2, 1, 3}, {2, 3, 1}, {3, 1, 2}, {3, 2, 1}
        };
        uint32_t b_pc = (root + next_pcs[0]) % 12u;
        int32_t b_lo = sgen_ma_clamp(lo - 12, 24, 48);
        int32_t b_hi = sgen_ma_clamp(lo + 6, 36, 60);
        int32_t b_note = sgen_vl_nearest_pc((int32_t)prev[0], b_pc, b_lo, b_hi);
        for (p = 0u; p < 6u; p++) {
            uint8_t cand[4];
            int32_t cost = 0, tie = 0;
            cand[0] = (uint8_t)b_note;
            for (v = 1u; v < 4u; v++) {
                uint32_t pc = (root + next_pcs[PERM3[p][v - 1u]]) % 12u;
                int32_t n = sgen_vl_nearest_pc((int32_t)prev[v], pc, lo, hi);
                cand[v] = (uint8_t)n;
                cost += sgen_ma_abs(n - (int32_t)prev[v]);
                tie += sgen_ma_abs(n - center);
            }
            /* Tymoczko / Fux voice-leading penalties: discourage crossings & parallel 5ths/octaves */
            for (uint32_t a = 0u; a < 4u; a++) {
                if (a + 1u < 4u && cand[a] > cand[a + 1u]) cost += 24;
                for (uint32_t b = a + 1u; b < 4u; b++) {
                    int32_t d_prev = sgen_ma_abs((int32_t)prev[b] - (int32_t)prev[a]) % 12;
                    int32_t d_cur  = sgen_ma_abs((int32_t)cand[b] - (int32_t)cand[a]) % 12;
                    int32_t ma = (int32_t)cand[a] - (int32_t)prev[a];
                    int32_t mb = (int32_t)cand[b] - (int32_t)prev[b];
                    if ((ma > 0 && mb > 0) || (ma < 0 && mb < 0)) {
                        if (d_prev == 0 && d_cur == 0) cost += 36;
                        else if (d_prev == 7 && d_cur == 7) cost += 28;
                    }
                }
            }
            if (cost < best_l1 || (cost == best_l1 && tie < best_tie)) {
                best_l1 = cost;
                best_tie = tie;
                for (v = 0u; v < 4u; v++) best[v] = cand[v];
            }
        }
    } else {
        for (p = 0u; p < 24u; p++) {
            uint8_t cand[4];
            int32_t cost = 0, tie = 0;
            for (v = 0u; v < 4u; v++) {
                uint32_t pc = (root + next_pcs[SGEN_VL_PERM4[p][v]]) % 12u;
                int32_t n = sgen_vl_nearest_pc((int32_t)prev[v], pc, lo, hi);
                cand[v] = (uint8_t)n;
                cost += sgen_ma_abs(n - (int32_t)prev[v]);
                tie += sgen_ma_abs(n - center);
            }
            for (uint32_t a = 0u; a < 4u; a++) {
                if (a + 1u < 4u && cand[a] > cand[a + 1u]) cost += 24;
                for (uint32_t b = a + 1u; b < 4u; b++) {
                    int32_t d_prev = sgen_ma_abs((int32_t)prev[b] - (int32_t)prev[a]) % 12;
                    int32_t d_cur  = sgen_ma_abs((int32_t)cand[b] - (int32_t)cand[a]) % 12;
                    int32_t ma = (int32_t)cand[a] - (int32_t)prev[a];
                    int32_t mb = (int32_t)cand[b] - (int32_t)prev[b];
                    if ((ma > 0 && mb > 0) || (ma < 0 && mb < 0)) {
                        if (d_prev == 0 && d_cur == 0) cost += 36;
                        else if (d_prev == 7 && d_cur == 7) cost += 28;
                    }
                }
            }
            if (cost < best_l1 || (cost == best_l1 && tie < best_tie)) {
                best_l1 = cost;
                best_tie = tie;
                for (v = 0u; v < 4u; v++) best[v] = cand[v];
            }
        }
    }

    for (v = 0u; v < 4u; v++) out_notes[v] = best[v];
}

static void sgen_run_voiceldr(track_t *t, step_t *dst_steps, uint32_t max_steps)
{
    step_t *out = NULL;
    uint32_t len, i;
    sgen_ma_ensure_defaults();
    len = sgen_ma_prep_dst(t, dst_steps, max_steps, &out);
    if (!out || len == 0u) return;

    uint32_t prog_idx = (uint32_t)(sgen_ma.vl_prog % VL_PROG_N);
    const sgen_vl_prog_t *prog = &SGEN_VL_PROGS[prog_idx];
    uint32_t nch = prog->nchords;
    uint32_t orn = (uint32_t)sgen_ma_clamp((int32_t)sgen_ma.vl_orn, 0, 100);
    uint8_t bass_dbl = sgen_ma.vl_bass ? 1u : 0u;
    int32_t base_oct = sgen_ma_clamp((int32_t)sgen_ma.vl_oct, 2, 4);
    uint32_t dens = (uint32_t)sgen_ma_clamp((int32_t)sgen_ma.vl_dens, 20, 100);
    uint32_t seed = sgen_ma.vl_seed ? sgen_ma.vl_seed : 1u;
    uint32_t root = (uint32_t)sgen_ma_clamp(t->p[P_ROOT], 0, 11);
    int is_drum = drum_track(t);
    uint32_t rng = 0x3C6EF372u ^ (seed * 2654435761u) ^ (prog_idx << 9) ^ ((uint32_t)bass_dbl << 4);

    int32_t base_midi = 12 * (base_oct + 1) + (int32_t)root;
    int32_t lo_midi = sgen_ma_clamp(base_midi - 5, 36, 72);
    int32_t hi_midi = sgen_ma_clamp(base_midi + 16, lo_midi + 12, 96);

    /* Initial close-position voicing for chord 0 */
    uint8_t cur_v[4];
    for (i = 0u; i < 4u; i++) {
        int32_t m = base_midi + (int32_t)prog->pc[0][i];
        if (i > 0u && m <= (int32_t)cur_v[i - 1u]) m += 12;
        cur_v[i] = (uint8_t)sgen_ma_clamp(m, lo_midi, hi_midi);
    }
    if (bass_dbl) {
        cur_v[0] = (uint8_t)sgen_ma_clamp(base_midi - 12 + (int32_t)prog->pc[0][0], 24, 60);
    }

    for (i = 0u; i < 16u; i++) {
        sgen_vl_chords[i][0] = 0u;
        sgen_vl_chords[i][1] = 0u;
        sgen_vl_chords[i][2] = 0u;
        sgen_vl_chords[i][3] = 0u;
    }
    sgen_vl_chord_count = 0u;

    /* Solve optimal voice-led chord chain across all chord slots in the pattern */
    uint32_t cst = len / nch;
    if (cst < 1u) cst = 1u;
    uint32_t total_slots = (len + cst - 1u) / cst;
    if (total_slots > 16u) total_slots = 16u;

    uint8_t solved[16][4];
    for (i = 0u; i < total_slots; i++) {
        uint32_t ci = i % nch;
        if (i == 0u) {
            uint32_t v;
            for (v = 0u; v < 4u; v++) solved[0][v] = cur_v[v];
        } else {
            uint8_t next_v[4];
            sgen_vl_solve_next(cur_v, prog->pc[ci], root, lo_midi, hi_midi, bass_dbl, next_v);
            uint32_t v;
            for (v = 0u; v < 4u; v++) {
                cur_v[v] = next_v[v];
                solved[i][v] = next_v[v];
            }
        }
        uint32_t v;
        for (v = 0u; v < 4u; v++) sgen_vl_chords[i][v] = solved[i][v];
        sgen_vl_chord_count++;
    }

    for (i = 0u; i < len; i++) {
        step_t *s = &out[i];
        uint32_t slot = i / cst;
        if (slot >= total_slots) slot = total_slots - 1u;
        uint32_t in_slot = i % cst;

        memset(s, 0, sizeof *s);
        if (in_slot == 0u) {
            s->time = ST_NOTE;
            if (is_drum) {
                s->hit = (1u << DV_KICK) | ((slot & 1u) ? (1u << DV_SNARE) : (1u << DV_HATC));
                if (slot == 0u) s->acc = (1u << DV_KICK);
                s->vel = (uint8_t)(slot == 0u ? 116u : 102u);
            } else {
                uint32_t v;
                s->n = 4u;
                for (v = 0u; v < 4u; v++) s->note[v] = solved[slot][v];
                s->vel = (uint8_t)(slot == 0u ? 112u : 96u);
                if (slot == 0u) s->flags |= SF_ACCENT;
            }
        } else if (orn > 0u && (sgen_ma_xorshift(&rng) % 100u) < orn &&
                   (sgen_ma_xorshift(&rng) % 100u) < dens) {
            /* Optional single-voice passing/ornament step between chord attacks */
            s->time = ST_NOTE;
            if (is_drum) {
                s->hit = (1u << DV_HATC);
                s->vel = 78u;
            } else {
                uint32_t next_slot = (slot + 1u < total_slots) ? (slot + 1u) : 0u;
                uint32_t v = 1u + (sgen_ma_xorshift(&rng) % 3u);
                int32_t mid = ((int32_t)solved[slot][v] + (int32_t)solved[next_slot][v]) / 2;
                s->n = 1u;
                s->note[0] = (uint8_t)sgen_ma_clamp(mid, 24, 108);
                s->vel = 76u;
                s->flags |= SF_SLIDE;
            }
        } else if (cst > 1u && in_slot < (cst * dens) / 100u) {
            s->time = ST_TIE;
        } else {
            s->time = ST_REST;
        }
    }

    if (!dst_steps) sgen_ma_mark_active(t);
}

#endif /* UNLEASHED_SEQ_GEN_MATH_C */
