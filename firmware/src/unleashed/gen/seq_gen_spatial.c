/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Spatial & Physical Generative Sequencer Algorithms (Clean-Room Implementation):
 *   1. LIFE 2D  - Toroidal 16x16 Cellular Automata (Conway B3/S23, HighLife, Day&Night, Seeds)
 *   2. PENDULUM - Coupled Multi-Pendulum Phase-Wave Polyrhythm & Alignment Chords
 *   3. BOIDS    - Craig Reynolds 3D Flocking Musical Agents with XYZ Attractor
 *
 * Self-contained module supporting NTRK=8, PREVIEW (dst_steps != NULL, non-destructive)
 * and PRINT TO STEP (dst_steps == NULL), plus drum track fallback. */
#ifndef UNLEASHED_SEQ_GEN_SPATIAL_C
#define UNLEASHED_SEQ_GEN_SPATIAL_C

#include <stdint.h>

/* ============================================================================
 * Enumerations, Configuration State & Visualizer Telemetry Buffers
 * ============================================================================ */
enum {
    SGEN_L2_PRESET_GLIDER = 0,
    SGEN_L2_PRESET_BLINKER,
    SGEN_L2_PRESET_PULSAR,
    SGEN_L2_PRESET_RPENTO,
    SGEN_L2_PRESET_LWSS,
    SGEN_L2_PRESET_RAND40,
    SGEN_L2_PRESET_N
};

enum {
    SGEN_L2_RULE_CONWAY = 0,  /* B3/S23 */
    SGEN_L2_RULE_HIGHLIFE,    /* B36/S23 */
    SGEN_L2_RULE_DAYNIGHT,    /* B3678/S34678 */
    SGEN_L2_RULE_SEEDS,       /* B2/S */
    SGEN_L2_RULE_N
};

static const char *const N_L2_PRESET[SGEN_L2_PRESET_N] = {
    "GLIDER", "BLINK", "PULSAR", "RPENTO", "LWSS", "RAND40"
};

static const char *const N_L2_RULE[SGEN_L2_RULE_N] = {
    "CONWAY", "HILIFE", "DAYNGT", "SEEDS"
};

typedef struct {
    uint8_t inited;

    /* 1. LIFE 2D: Toroidal 16x16 Cellular Automata */
    uint8_t l2_preset;   /* 0=GLIDER, 1=BLINKER, 2=PULSAR, 3=RPENTO, 4=LWSS, 5=RAND40 */
    uint8_t l2_rule;     /* 0=CONWAY, 1=HIGHLIFE, 2=DAYNIGHT, 3=SEEDS */
    uint8_t l2_gens;     /* 0..32 generations to advance on preset seed */
    uint8_t l2_dens;     /* 1..100 % */
    uint8_t l2_oct;      /* 1..5 base octave */
    uint8_t l2_seed;     /* 1..127 */

    /* 2. PENDULUM: Coupled Multi-Pendulum Phase-Wave */
    uint8_t pd_count;    /* 3..8 active pendulums */
    uint8_t pd_spread;   /* 1..127 detune delta */
    uint8_t pd_damping;  /* 0..100 damping factor */
    uint8_t pd_grav;     /* 1..127 step rate / gravity */
    uint8_t pd_oct;      /* 1..5 base octave */
    uint8_t pd_dens;     /* 1..100 % */
    uint8_t pd_seed;     /* 1..127 */

    /* 3. BOIDS: Craig Reynolds 3D Flocking Musical Agents */
    uint8_t bd_sep;      /* 0..127 separation weight */
    uint8_t bd_align;    /* 0..127 alignment weight */
    uint8_t bd_cohes;    /* 0..127 cohesion weight */
    uint8_t bd_speed;    /* 1..127 max agent speed */
    uint8_t bd_attr_x;   /* 0..127 XYZ pad X attractor */
    uint8_t bd_attr_y;   /* 0..127 XYZ pad Y attractor */
    uint8_t bd_attr_z;   /* 0..127 XYZ pad Z attractor */
    uint8_t bd_oct;      /* 1..5 base octave */
    uint8_t bd_seed;     /* 1..127 */
} sgen_spatial_cfg_t;

static sgen_spatial_cfg_t sgen_sp;

/* Interactive 16x16 Life 2D grid + telemetry arrays for OLED & Android visualizers */
static uint16_t sgen_l2d_grid[16];
static uint8_t  sgen_l2d_custom;
static int8_t   sgen_pd_pos[16][8];
static int8_t   sgen_pd_angles[8];
static uint8_t  sgen_bd_xy[8][2];

/* ============================================================================
 * Self-Contained Helpers (Zero <math.h> dependency, zero symbol collisions)
 * ============================================================================ */
static inline int32_t sgen_sp_clamp(int32_t v, int32_t lo, int32_t hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline float sgen_sp_clampf(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline float sgen_sp_fabsf(float x)
{
    return x < 0.0f ? -x : x;
}

static inline uint32_t sgen_sp_xorshift(uint32_t *st)
{
    uint32_t x = *st ? *st : 0x51F7A293u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return x;
}

static inline float sgen_sp_randf(uint32_t *st)
{
    return (float)(sgen_sp_xorshift(st) & 0xFFFFFFu) * (1.0f / 16777216.0f);
}

/* Fast quadrant-symmetric cosine over normalized turns in (-inf, +inf) */
static float sgen_sp_cosq(float u)
{
    float th = u * 6.28318530718f;
    float t2 = th * th;
    return 1.0f - t2 * (0.5f - t2 * (0.0416666667f - t2 * 0.0013888889f));
}

static float sgen_sp_cosf(float turns)
{
    int32_t k = (int32_t)turns;
    float u = turns - (float)k;
    if (u < 0.0f) u += 1.0f;
    if (u >= 1.0f) u -= 1.0f;
    if (u <= 0.25f) return sgen_sp_cosq(u);
    if (u <= 0.50f) return -sgen_sp_cosq(0.50f - u);
    if (u <= 0.75f) return -sgen_sp_cosq(u - 0.50f);
    return sgen_sp_cosq(1.00f - u);
}

static float sgen_sp_sinf(float turns)
{
    return sgen_sp_cosf(turns - 0.25f);
}

static float sgen_sp_sqrtf(float x)
{
    float g;
    int i;
    if (x <= 0.0f) return 0.0f;
    g = (x >= 1.0f) ? (0.5f * x) : 0.5f;
    for (i = 0; i < 7; i++) {
        g = 0.5f * (g + x / g);
    }
    return g;
}

static inline void sgen_sp_zero_step(step_t *s)
{
    step_t z = {0};
    *s = z;
}

static inline int sgen_sp_is_drum(const track_t *t)
{
    if (!t) return 0;
#ifdef UNLEASHED_SEQ_GEN_H
    return drum_track(t);
#else
    return t->eng_req == ENGI_DRUM || t->eng_req == ENGI_DRUMX || t->eng_req == ENGI_HEX;
#endif
}

static uint32_t sgen_sp_mode_of_scale(int32_t scl)
{
    static const uint8_t M[23] = {
        0, 1, 0, 2, 4, 0, 1, 0, 3, 1, 5, 2, 0, 0, 0, 0,
        3, 2, 1, 2, 3, 2, 0
    };
    uint32_t idx = (scl < 0) ? 0u : ((uint32_t)scl < 23u ? (uint32_t)scl : 0u);
    return M[idx];
}

static uint8_t sgen_sp_scale_note(uint32_t root, uint32_t mode, int32_t deg, int32_t base_oct)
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
    return (uint8_t)sgen_sp_clamp(semi, 24, 108);
}

static void sgen_sp_mark_active(track_t *t)
{
    uint32_t i, len;
    uint8_t any = 0u;
    if (!t) return;
    len = (uint32_t)sgen_sp_clamp(t->p[P_SLEN], 1, (int32_t)NSTEP);
    for (i = 0u; i < len; i++) {
        if (t->step[i].time == ST_NOTE && (t->step[i].n || t->step[i].hit)) {
            any = 1u;
            break;
        }
    }
    t->seq_active = any;
}

static uint32_t sgen_sp_resolve_target(track_t *t, step_t *dst_steps, uint32_t max_steps, step_t **out_steps)
{
    uint32_t len;
    if (dst_steps) {
        if (max_steps > 0u)
            len = (uint32_t)sgen_sp_clamp((int32_t)max_steps, 1, (int32_t)NSTEP);
        else if (t)
            len = (uint32_t)sgen_sp_clamp(t->p[P_SLEN], 1, (int32_t)NSTEP);
        else
            len = 16u;
        *out_steps = dst_steps;
    } else {
        if (!t) {
            *out_steps = (step_t *)0;
            return 0u;
        }
        if (max_steps > 0u)
            len = (uint32_t)sgen_sp_clamp((int32_t)max_steps, 1, (int32_t)NSTEP);
        else
            len = (uint32_t)sgen_sp_clamp(t->p[P_SLEN], 1, (int32_t)NSTEP);
        t->p[P_SLEN] = (int16_t)len;
        *out_steps = t->step;
    }
    return len;
}

static void sgen_sp_ensure_defaults(void)
{
    if (!sgen_sp.inited) {
        sgen_sp.l2_preset  = SGEN_L2_PRESET_GLIDER;
        sgen_sp.l2_rule    = SGEN_L2_RULE_CONWAY;
        sgen_sp.l2_gens    = 4u;
        sgen_sp.l2_dens    = 85u;
        sgen_sp.l2_oct     = 3u;
        sgen_sp.l2_seed    = 1u;

        sgen_sp.pd_count   = 6u;
        sgen_sp.pd_spread  = 32u;
        sgen_sp.pd_damping = 12u;
        sgen_sp.pd_grav    = 48u;
        sgen_sp.pd_oct     = 3u;
        sgen_sp.pd_dens    = 90u;
        sgen_sp.pd_seed    = 1u;

        sgen_sp.bd_sep     = 48u;
        sgen_sp.bd_align   = 64u;
        sgen_sp.bd_cohes   = 56u;
        sgen_sp.bd_speed   = 64u;
        sgen_sp.bd_attr_x  = 64u;
        sgen_sp.bd_attr_y  = 64u;
        sgen_sp.bd_attr_z  = 64u;
        sgen_sp.bd_oct     = 3u;
        sgen_sp.bd_seed    = 1u;

        sgen_l2d_custom    = 0u;
        sgen_sp.inited     = 1u;
    }

    sgen_sp.l2_preset  = (uint8_t)(sgen_sp.l2_preset % SGEN_L2_PRESET_N);
    sgen_sp.l2_rule    = (uint8_t)(sgen_sp.l2_rule % SGEN_L2_RULE_N);
    sgen_sp.l2_gens    = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.l2_gens, 0, 32);
    sgen_sp.l2_dens    = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.l2_dens, 1, 100);
    sgen_sp.l2_oct     = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.l2_oct, 1, 5);
    sgen_sp.l2_seed    = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.l2_seed, 1, 127);

    sgen_sp.pd_count   = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.pd_count, 3, 8);
    sgen_sp.pd_spread  = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.pd_spread, 1, 127);
    sgen_sp.pd_damping = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.pd_damping, 0, 100);
    sgen_sp.pd_grav    = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.pd_grav, 1, 127);
    sgen_sp.pd_oct     = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.pd_oct, 1, 5);
    sgen_sp.pd_dens    = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.pd_dens, 1, 100);
    sgen_sp.pd_seed    = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.pd_seed, 1, 127);

    sgen_sp.bd_sep     = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.bd_sep, 0, 127);
    sgen_sp.bd_align   = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.bd_align, 0, 127);
    sgen_sp.bd_cohes   = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.bd_cohes, 0, 127);
    sgen_sp.bd_speed   = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.bd_speed, 1, 127);
    sgen_sp.bd_attr_x  = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.bd_attr_x, 0, 127);
    sgen_sp.bd_attr_y  = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.bd_attr_y, 0, 127);
    sgen_sp.bd_attr_z  = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.bd_attr_z, 0, 127);
    sgen_sp.bd_oct     = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.bd_oct, 1, 5);
    sgen_sp.bd_seed    = (uint8_t)sgen_sp_clamp((int32_t)sgen_sp.bd_seed, 1, 127);
}

/* ============================================================================
 * 1. LIFE 2D — Toroidal 16x16 Cellular Automata Grid
 * ============================================================================ */
static inline void sgen_sp_l2d_set(uint32_t x, uint32_t y)
{
    sgen_l2d_grid[y & 15u] |= (uint16_t)(1u << (x & 15u));
}

static void sgen_sp_l2d_seed_grid(uint8_t preset, uint8_t seed)
{
    uint32_t y, x;
    for (y = 0u; y < 16u; y++) sgen_l2d_grid[y] = 0u;

    switch (preset % SGEN_L2_PRESET_N) {
    case SGEN_L2_PRESET_GLIDER:
        /* Classic 5-cell glider */
        sgen_sp_l2d_set(3u, 2u);
        sgen_sp_l2d_set(4u, 3u);
        sgen_sp_l2d_set(2u, 4u);
        sgen_sp_l2d_set(3u, 4u);
        sgen_sp_l2d_set(4u, 4u);
        break;
    case SGEN_L2_PRESET_BLINKER:
        /* Period-2 oscillator centered on row 7 */
        sgen_sp_l2d_set(7u, 7u);
        sgen_sp_l2d_set(8u, 7u);
        sgen_sp_l2d_set(9u, 7u);
        break;
    case SGEN_L2_PRESET_PULSAR: {
        /* Period-3 13x13 pulsar placed at (1,1)..(13,13), 3-cell wrap gap */
        static const uint8_t bars[4] = {1u, 6u, 8u, 13u};
        static const uint8_t segs[6] = {3u, 4u, 5u, 9u, 10u, 11u};
        uint32_t b, s;
        for (b = 0u; b < 4u; b++) {
            for (s = 0u; s < 6u; s++) {
                sgen_sp_l2d_set(segs[s], bars[b]);
                sgen_sp_l2d_set(bars[b], segs[s]);
            }
        }
        break;
    }
    case SGEN_L2_PRESET_RPENTO:
        /* R-pentomino methuselah */
        sgen_sp_l2d_set(7u, 7u);
        sgen_sp_l2d_set(8u, 7u);
        sgen_sp_l2d_set(6u, 8u);
        sgen_sp_l2d_set(7u, 8u);
        sgen_sp_l2d_set(7u, 9u);
        break;
    case SGEN_L2_PRESET_LWSS:
        /* Lightweight spaceship */
        sgen_sp_l2d_set(3u, 6u); sgen_sp_l2d_set(6u, 6u);
        sgen_sp_l2d_set(2u, 7u);
        sgen_sp_l2d_set(2u, 8u); sgen_sp_l2d_set(6u, 8u);
        sgen_sp_l2d_set(2u, 9u); sgen_sp_l2d_set(3u, 9u);
        sgen_sp_l2d_set(4u, 9u); sgen_sp_l2d_set(5u, 9u);
        break;
    default: {
        /* RAND40: deterministic ~40% toroidal fill */
        uint32_t rng = 0x4C494645u ^ ((uint32_t)seed * 2654435761u);
        for (y = 0u; y < 16u; y++) {
            for (x = 0u; x < 16u; x++) {
                if ((sgen_sp_xorshift(&rng) % 100u) < 40u) {
                    sgen_sp_l2d_set(x, y);
                }
            }
        }
        break;
    }
    }
}

static void sgen_sp_l2d_advance_one(uint8_t rule)
{
    uint16_t next[16];
    uint32_t y, x;
    uint8_t r = (uint8_t)(rule % SGEN_L2_RULE_N);

    for (y = 0u; y < 16u; y++) {
        uint32_t ym = (y + 15u) & 15u;
        uint32_t yp = (y + 1u) & 15u;
        uint16_t row_m = sgen_l2d_grid[ym];
        uint16_t row_c = sgen_l2d_grid[y];
        uint16_t row_p = sgen_l2d_grid[yp];
        uint16_t out_row = 0u;

        for (x = 0u; x < 16u; x++) {
            uint32_t xm = (x + 15u) & 15u;
            uint32_t xp = (x + 1u) & 15u;
            uint32_t alive = (row_c >> x) & 1u;
            uint32_t n = ((row_m >> xm) & 1u) + ((row_m >> x) & 1u) + ((row_m >> xp) & 1u)
                       + ((row_c >> xm) & 1u)                       + ((row_c >> xp) & 1u)
                       + ((row_p >> xm) & 1u) + ((row_p >> x) & 1u) + ((row_p >> xp) & 1u);
            uint32_t next_alive = 0u;

            if (r == SGEN_L2_RULE_CONWAY) {
                next_alive = alive ? (n == 2u || n == 3u) : (n == 3u);
            } else if (r == SGEN_L2_RULE_HIGHLIFE) {
                next_alive = alive ? (n == 2u || n == 3u) : (n == 3u || n == 6u);
            } else if (r == SGEN_L2_RULE_DAYNIGHT) {
                if (alive)
                    next_alive = (n == 3u || n == 4u || n == 6u || n == 7u || n == 8u);
                else
                    next_alive = (n == 3u || n == 6u || n == 7u || n == 8u);
            } else {
                /* SGEN_L2_RULE_SEEDS: B2/S */
                next_alive = alive ? 0u : (n == 2u);
            }
            if (next_alive) out_row |= (uint16_t)(1u << x);
        }
        next[y] = out_row;
    }

    for (y = 0u; y < 16u; y++) {
        sgen_l2d_grid[y] = next[y];
    }
}

static void sgen_life2d_toggle_cell(uint32_t x, uint32_t y)
{
    sgen_sp_ensure_defaults();
    sgen_l2d_grid[y & 15u] ^= (uint16_t)(1u << (x & 15u));
    sgen_l2d_custom = 1u;
}

static void sgen_life2d_step_gen(void)
{
    uint32_t y;
    uint16_t any_cell = 0u;
    sgen_sp_ensure_defaults();
    if (!sgen_l2d_custom) {
        for (y = 0u; y < 16u; y++) any_cell |= sgen_l2d_grid[y];
        if (!any_cell) {
            sgen_sp_l2d_seed_grid(sgen_sp.l2_preset, sgen_sp.l2_seed);
        }
    }
    sgen_sp_l2d_advance_one(sgen_sp.l2_rule);
    sgen_l2d_custom = 1u;
}

static void sgen_run_life2d(track_t *t, step_t *dst_steps, uint32_t max_steps)
{
    step_t *out = (step_t *)0;
    uint32_t len, i, g;
    uint32_t root, mode, rng;
    int32_t base_oct;
    int is_drum = sgen_sp_is_drum(t);
    int any = 0;

    sgen_sp_ensure_defaults();
    len = sgen_sp_resolve_target(t, dst_steps, max_steps, &out);
    if (!out || len == 0u) return;

    root     = t ? (uint32_t)sgen_sp_clamp(t->p[P_ROOT], 0, 11) : 0u;
    mode     = t ? sgen_sp_mode_of_scale(t->p[P_SCALE]) : 0u;
    base_oct = (int32_t)sgen_sp_clamp((int32_t)sgen_sp.l2_oct, 1, 5);
    rng      = 0x32444C46u ^ ((uint32_t)sgen_sp.l2_seed * 2654435761u) ^ ((uint32_t)sgen_sp.l2_rule << 8);

    if (!sgen_l2d_custom) {
        sgen_sp_l2d_seed_grid(sgen_sp.l2_preset, sgen_sp.l2_seed);
        for (g = 0u; g < (uint32_t)sgen_sp.l2_gens; g++) {
            sgen_sp_l2d_advance_one(sgen_sp.l2_rule);
        }
    }

    for (i = 0u; i < len; i++) {
        step_t *s = &out[i];
        uint32_t col = i & 15u;
        uint32_t y, pop = 0u, y_sum = 0u;
        uint16_t col_mask = 0u;
        uint32_t roll = sgen_sp_xorshift(&rng) % 100u;

        sgen_sp_zero_step(s);

        for (y = 0u; y < 16u; y++) {
            if ((sgen_l2d_grid[y] >> col) & 1u) {
                col_mask |= (uint16_t)(1u << y);
                pop++;
                y_sum += y;
            }
        }

        if (pop > 0u && (sgen_sp.l2_dens >= 100u || roll < (uint32_t)sgen_sp.l2_dens || pop >= 3u)) {
            uint32_t vel = (uint32_t)sgen_sp_clamp(70 + (int32_t)(pop * 7u) + ((col_mask & 0x0FF0u) ? 8 : 0), 50, 127);
            if (is_drum) {
                uint8_t hit = 0u;
                if (col_mask & 0xF000u) hit |= (uint8_t)(1u << 0); /* DV_KICK */
                if (col_mask & 0x0F00u) hit |= (uint8_t)(1u << 1); /* DV_SNARE */
                if (col_mask & 0x00F0u) hit |= (uint8_t)(1u << 5); /* DV_TOM */
                if (col_mask & 0x000Fu) hit |= (uint8_t)(1u << 3); /* DV_HATC */
                if (pop >= 4u)          hit |= (uint8_t)(1u << 2); /* DV_CLAP */
                if (!hit)               hit  = (uint8_t)(1u << 0);
                s->time = ST_NOTE;
                s->hit  = hit;
                s->vel  = (uint8_t)vel;
                if (pop >= 3u || (col_mask & 0x8001u)) s->acc = (uint8_t)(hit & 0x03u);
                any = 1;
            } else {
                int32_t com_y = (int32_t)((y_sum * 2u + pop) / (2u * pop));
                int32_t height = 15 - sgen_sp_clamp(com_y, 0, 15);
                int32_t deg = (height * 14) / 15;
                uint8_t n_notes = (pop == 1u) ? 1u : (pop <= 3u ? 2u : 3u);

                s->time    = ST_NOTE;
                s->n       = n_notes;
                s->note[0] = sgen_sp_scale_note(root, mode, deg, base_oct);
                if (n_notes >= 2u) {
                    int32_t iv1 = (col_mask & 0x00F0u) ? 4 : 2;
                    s->note[1] = sgen_sp_scale_note(root, mode, deg + iv1, base_oct);
                }
                if (n_notes >= 3u) {
                    s->note[2] = sgen_sp_scale_note(root, mode, deg + 4, base_oct);
                }
                s->vel = (uint8_t)vel;
                if (pop >= 4u || ((col_mask & 0x8001u) && pop >= 2u)) {
                    s->flags |= SF_ACCENT;
                }
                any = 1;
            }
        } else {
            s->time = ST_REST;
        }
    }

    if (!any) {
        out[0].time = ST_NOTE;
        if (is_drum) {
            out[0].hit = 1u; /* DV_KICK */
        } else {
            out[0].n = 1u;
            out[0].note[0] = sgen_sp_scale_note(root, mode, 0, base_oct);
        }
        out[0].vel = 100u;
    }

    if (!dst_steps && t) {
        sgen_sp_mark_active(t);
    }
}

/* ============================================================================
 * 2. PENDULUM — Coupled Multi-Pendulum Phase-Wave Polyrhythm
 * ============================================================================ */
static void sgen_run_pendulum(track_t *t, step_t *dst_steps, uint32_t max_steps)
{
    step_t *out = (step_t *)0;
    uint32_t len, i, k, count;
    uint32_t root, mode, rng;
    int32_t base_oct;
    int is_drum = sgen_sp_is_drum(t);
    int any = 0;

    float phi[8];
    float freq[8];
    float amp[8];
    float prev_pos[8];
    float base_f, df, damp_mul;

    sgen_sp_ensure_defaults();
    len = sgen_sp_resolve_target(t, dst_steps, max_steps, &out);
    if (!out || len == 0u) return;

    count    = (uint32_t)sgen_sp_clamp((int32_t)sgen_sp.pd_count, 3, 8);
    root     = t ? (uint32_t)sgen_sp_clamp(t->p[P_ROOT], 0, 11) : 0u;
    mode     = t ? sgen_sp_mode_of_scale(t->p[P_SCALE]) : 0u;
    base_oct = (int32_t)sgen_sp_clamp((int32_t)sgen_sp.pd_oct, 1, 5);
    rng      = 0x50454E44u ^ ((uint32_t)sgen_sp.pd_seed * 2654435761u) ^ ((uint32_t)sgen_sp.pd_spread << 8);

    base_f   = 0.045f + 0.0014f * (float)sgen_sp.pd_grav;
    df       = ((float)sgen_sp.pd_spread / 127.0f) * 0.028f;
    damp_mul = 1.0f - (float)sgen_sp.pd_damping * 0.0005f;

    for (k = 0u; k < 8u; k++) {
        float seed_off = (sgen_sp.pd_seed > 1u)
            ? ((float)((sgen_sp.pd_seed * 29u + k * 17u) % 100u) * 0.0020f)
            : 0.0f;
        phi[k]      = seed_off;
        freq[k]     = base_f + (float)k * df;
        amp[k]      = 1.0f;
        prev_pos[k] = sgen_sp_cosf(phi[k]);
        sgen_pd_angles[k] = 0;
    }
    for (i = 0u; i < 16u; i++) {
        for (k = 0u; k < 8u; k++) sgen_pd_pos[i][k] = 0;
    }

    uint32_t sim_steps = len > 16u ? len : 16u;
    for (i = 0u; i < sim_steps; i++) {
        float next_phi[8];
        float cur_pos[8];
        uint32_t cross_idx[8];
        uint32_t n_cross = 0u;
        uint32_t n_align = 0u;

        /* Nearest-neighbor phase coupling + damped harmonic advance */
        for (k = 0u; k < count; k++) {
            float couple = 0.0f;
            if (k > 0u)         couple += sgen_sp_sinf(phi[k - 1u] - phi[k]);
            if (k + 1u < count) couple += sgen_sp_sinf(phi[k + 1u] - phi[k]);
            next_phi[k] = phi[k] + freq[k] + 0.012f * couple;
            amp[k] *= damp_mul;
            if (amp[k] < 0.08f) amp[k] = 0.08f;
        }
        for (k = 0u; k < count; k++) {
            phi[k] = next_phi[k];
            cur_pos[k] = amp[k] * sgen_sp_cosf(phi[k]);

            if ((prev_pos[k] >= 0.0f && cur_pos[k] < 0.0f) ||
                (prev_pos[k] < 0.0f && cur_pos[k] >= 0.0f)) {
                cross_idx[n_cross++] = k;
            }
            if (sgen_sp_fabsf(cur_pos[k] - cur_pos[0]) < 0.12f) {
                n_align++;
            }
            if (i < 16u) {
                int8_t qpos = (int8_t)sgen_sp_clamp((int32_t)(cur_pos[k] * 100.0f), -100, 100);
                sgen_pd_pos[i][k] = qpos;
            }
            prev_pos[k] = cur_pos[k];
        }
        if (i < 16u) {
            for (k = 0u; k < 8u; k++) {
                sgen_pd_angles[k] = sgen_pd_pos[i][k];
            }
        }

        if (i < len) {
            step_t *s = &out[i];
            uint32_t roll = sgen_sp_xorshift(&rng) % 100u;
            int fire = (n_cross > 0u) && (sgen_sp.pd_dens >= 100u || roll < (uint32_t)sgen_sp.pd_dens || n_cross >= 2u);

            sgen_sp_zero_step(s);

            if (fire) {
                if (is_drum) {
                    uint8_t hit = 0u;
                    float amp_sum = 0.0f;
                    uint32_t c;
                    for (c = 0u; c < n_cross; c++) {
                        uint32_t pk = cross_idx[c] & 7u;
                        hit |= (uint8_t)(1u << pk);
                        amp_sum += amp[cross_idx[c]];
                    }
                    s->time = ST_NOTE;
                    s->hit  = hit;
                    s->vel  = (uint8_t)sgen_sp_clamp(44 + (int32_t)((amp_sum / (float)n_cross) * 82.0f), 40, 127);
                    if (n_cross >= 2u) s->acc = hit;
                    any = 1;
                } else {
                    /* Map crossing pendulums + phase-alignment swells up to 4 voices */
                    uint8_t n_notes = 0u;
                    float amp_sum = 0.0f;
                    uint32_t c;

                    for (c = 0u; c < n_cross && n_notes < 4u; c++) {
                        uint32_t pk = cross_idx[c];
                        int32_t deg = (int32_t)pk * 2;
                        uint8_t mn = sgen_sp_scale_note(root, mode, deg, base_oct);
                        int dup = 0;
                        uint8_t m;
                        for (m = 0u; m < n_notes; m++) {
                            if (s->note[m] == mn) { dup = 1; break; }
                        }
                        if (!dup) {
                            s->note[n_notes++] = mn;
                            amp_sum += amp[pk];
                        }
                    }

                    /* Phase-alignment chord swell when pendulums converge in phase */
                    if (n_align >= (count >= 4u ? 3u : 2u) && n_notes < 3u) {
                        for (k = 0u; k < count && n_notes < 3u; k++) {
                            if (sgen_sp_fabsf(cur_pos[k] - cur_pos[cross_idx[0]]) < 0.14f) {
                                uint8_t mn = sgen_sp_scale_note(root, mode, (int32_t)k * 2, base_oct);
                                int dup = 0;
                                uint8_t m;
                                for (m = 0u; m < n_notes; m++) {
                                    if (s->note[m] == mn) { dup = 1; break; }
                                }
                                if (!dup) s->note[n_notes++] = mn;
                            }
                        }
                    }

                    if (n_notes > 0u) {
                        float mean_amp = amp_sum / (float)n_cross;
                        s->time = ST_NOTE;
                        s->n    = n_notes;
                        s->vel  = (uint8_t)sgen_sp_clamp(44 + (int32_t)(mean_amp * 82.0f), 40, 127);
                        if (n_cross >= 2u || n_align >= 3u) s->flags |= SF_ACCENT;
                        any = 1;
                    } else {
                        s->time = ST_REST;
                    }
                }
            } else {
                s->time = ST_REST;
            }
        }
    }

    if (!any) {
        out[0].time = ST_NOTE;
        if (is_drum) {
            out[0].hit = 1u; /* DV_KICK */
        } else {
            out[0].n = 1u;
            out[0].note[0] = sgen_sp_scale_note(root, mode, 0, base_oct);
        }
        out[0].vel = 104u;
    }

    if (!dst_steps && t) {
        sgen_sp_mark_active(t);
    }
}

/* ============================================================================
 * 3. BOIDS — Craig Reynolds 3D Flocking Musical Agents with XYZ Attractor
 * ============================================================================ */
static void sgen_sp_boids_tick(float px[8], float py[8], float pz[8],
                               float vx[8], float vy[8], float vz[8],
                               float w_sep, float w_align, float w_cohes,
                               float max_spd, float ax, float ay, float az)
{
    float ox[8], oy[8], oz[8], ovx[8], ovy[8], ovz[8];
    uint32_t i, j;

    for (i = 0u; i < 8u; i++) {
        ox[i]  = px[i];  oy[i]  = py[i];  oz[i]  = pz[i];
        ovx[i] = vx[i];  ovy[i] = vy[i];  ovz[i] = vz[i];
    }

    for (i = 0u; i < 8u; i++) {
        float sx = 0.0f, sy = 0.0f, sz = 0.0f;
        float alx = 0.0f, aly = 0.0f, alz = 0.0f;
        float cx = 0.0f, cy = 0.0f, cz = 0.0f;
        uint32_t nbrs = 0u;

        for (j = 0u; j < 8u; j++) {
            float dx, dy, dz, d2;
            if (i == j) continue;
            dx = ox[j] - ox[i];
            dy = oy[j] - oy[i];
            dz = oz[j] - oz[i];
            d2 = dx * dx + dy * dy + dz * dz;

            if (d2 < 0.0256f) { /* Separation radius 0.16 */
                float inv = 1.0f / (d2 + 0.0025f);
                sx -= dx * inv * 0.010f;
                sy -= dy * inv * 0.010f;
                sz -= dz * inv * 0.010f;
            }
            if (d2 < 0.1800f) { /* Neighbor radius ~0.42 */
                alx += ovx[j]; aly += ovy[j]; alz += ovz[j];
                cx  += ox[j];  cy  += oy[j];  cz  += oz[j];
                nbrs++;
            }
        }

        if (nbrs > 0u) {
            float inv_n = 1.0f / (float)nbrs;
            alx = alx * inv_n - ovx[i];
            aly = aly * inv_n - ovy[i];
            alz = alz * inv_n - ovz[i];
            cx  = cx * inv_n - ox[i];
            cy  = cy * inv_n - oy[i];
            cz  = cz * inv_n - oz[i];
        }

        /* Steering blend: separation + alignment + cohesion + XYZ attractor */
        {
            float fx = w_sep * sx + w_align * alx * 0.65f + w_cohes * cx * 0.55f + (ax - ox[i]) * 0.30f;
            float fy = w_sep * sy + w_align * aly * 0.65f + w_cohes * cy * 0.55f + (ay - oy[i]) * 0.30f;
            float fz = w_sep * sz + w_align * alz * 0.65f + w_cohes * cz * 0.55f + (az - oz[i]) * 0.30f;

            vx[i] = ovx[i] + fx * 0.18f;
            vy[i] = ovy[i] + fy * 0.18f;
            vz[i] = ovz[i] + fz * 0.18f;
        }

        /* Clamp speed to [0.006, max_spd] */
        {
            float spd = sgen_sp_sqrtf(vx[i] * vx[i] + vy[i] * vy[i] + vz[i] * vz[i]);
            if (spd > max_spd) {
                float sc = max_spd / spd;
                vx[i] *= sc; vy[i] *= sc; vz[i] *= sc;
            } else if (spd < 0.006f && spd > 1e-6f) {
                float sc = 0.006f / spd;
                vx[i] *= sc; vy[i] *= sc; vz[i] *= sc;
            }
        }

        px[i] = ox[i] + vx[i];
        py[i] = oy[i] + vy[i];
        pz[i] = oz[i] + vz[i];

        /* Soft boundary reflection inside [0.04, 0.96]^3 */
        if (px[i] < 0.04f) { px[i] = 0.04f; vx[i] =  sgen_sp_fabsf(vx[i]) * 0.85f; }
        if (px[i] > 0.96f) { px[i] = 0.96f; vx[i] = -sgen_sp_fabsf(vx[i]) * 0.85f; }
        if (py[i] < 0.04f) { py[i] = 0.04f; vy[i] =  sgen_sp_fabsf(vy[i]) * 0.85f; }
        if (py[i] > 0.96f) { py[i] = 0.96f; vy[i] = -sgen_sp_fabsf(vy[i]) * 0.85f; }
        if (pz[i] < 0.04f) { pz[i] = 0.04f; vz[i] =  sgen_sp_fabsf(vz[i]) * 0.85f; }
        if (pz[i] > 0.96f) { pz[i] = 0.96f; vz[i] = -sgen_sp_fabsf(vz[i]) * 0.85f; }
    }
}

static void sgen_run_boids(track_t *t, step_t *dst_steps, uint32_t max_steps)
{
    step_t *out = (step_t *)0;
    uint32_t len, i, b;
    uint32_t root, mode, rng;
    int32_t base_oct;
    int is_drum = sgen_sp_is_drum(t);
    int any = 0;

    float px[8], py[8], pz[8], vx[8], vy[8], vz[8];
    float w_sep, w_align, w_cohes, max_spd, ax, ay, az;

    sgen_sp_ensure_defaults();
    len = sgen_sp_resolve_target(t, dst_steps, max_steps, &out);
    if (!out || len == 0u) return;

    root     = t ? (uint32_t)sgen_sp_clamp(t->p[P_ROOT], 0, 11) : 0u;
    mode     = t ? sgen_sp_mode_of_scale(t->p[P_SCALE]) : 0u;
    base_oct = (int32_t)sgen_sp_clamp((int32_t)sgen_sp.bd_oct, 1, 5);
    rng      = 0x424F4944u ^ ((uint32_t)sgen_sp.bd_seed * 2654435761u);

    w_sep    = (float)sgen_sp.bd_sep / 127.0f;
    w_align  = (float)sgen_sp.bd_align / 127.0f;
    w_cohes  = (float)sgen_sp.bd_cohes / 127.0f;
    max_spd  = 0.025f + 0.075f * ((float)sgen_sp.bd_speed / 127.0f);
    ax       = (float)sgen_sp.bd_attr_x / 127.0f;
    ay       = (float)sgen_sp.bd_attr_y / 127.0f;
    az       = (float)sgen_sp.bd_attr_z / 127.0f;

    for (b = 0u; b < 8u; b++) {
        px[b] = 0.15f + 0.70f * sgen_sp_randf(&rng);
        py[b] = 0.15f + 0.70f * sgen_sp_randf(&rng);
        pz[b] = 0.15f + 0.70f * sgen_sp_randf(&rng);
        vx[b] = (sgen_sp_randf(&rng) - 0.5f) * 2.0f * max_spd;
        vy[b] = (sgen_sp_randf(&rng) - 0.5f) * 2.0f * max_spd;
        vz[b] = (sgen_sp_randf(&rng) - 0.5f) * 2.0f * max_spd;
    }

    /* Integrate 16 warmup ticks so flock reflects forces & XYZ attractor from step 0 */
    for (i = 0u; i < 16u; i++) {
        sgen_sp_boids_tick(px, py, pz, vx, vy, vz,
                           w_sep, w_align, w_cohes, max_spd, ax, ay, az);
    }

    for (i = 0u; i < len; i++) {
        step_t *s = &out[i];
        uint32_t j;
        float spd, vel_norm, dx_a, dy_a, dz_a, dist_a;

        sgen_sp_boids_tick(px, py, pz, vx, vy, vz,
                           w_sep, w_align, w_cohes, max_spd, ax, ay, az);

        b = i & 7u;
        spd = sgen_sp_sqrtf(vx[b] * vx[b] + vy[b] * vy[b] + vz[b] * vz[b]);
        vel_norm = sgen_sp_clampf(spd / max_spd, 0.0f, 1.0f);
        dx_a = px[b] - ax;
        dy_a = py[b] - ay;
        dz_a = pz[b] - az;
        dist_a = sgen_sp_sqrtf(dx_a * dx_a + dy_a * dy_a + dz_a * dz_a);

        sgen_sp_zero_step(s);

        /* Z-axis near bottom with high separation occasionally breathes with a rest */
        if (pz[b] < 0.10f && sgen_sp.bd_sep > 85u && i > 0u && (i & 1u)) {
            s->time = ST_REST;
            continue;
        }

        if (is_drum) {
            uint8_t hit = 0u;
            uint32_t primary_lane = (uint32_t)sgen_sp_clamp((int32_t)(py[b] * 7.5f), 0, 7);
            hit |= (uint8_t)(1u << primary_lane);
            for (j = 0u; j < 8u; j++) {
                if (j == b) continue;
                if (sgen_sp_fabsf(px[j] - px[b]) < 0.12f) {
                    uint32_t sec_lane = (uint32_t)sgen_sp_clamp((int32_t)(py[j] * 7.5f), 0, 7);
                    hit |= (uint8_t)(1u << sec_lane);
                }
            }
            s->time = ST_NOTE;
            s->hit  = hit;
            s->vel  = (uint8_t)sgen_sp_clamp(64 + (int32_t)(vel_norm * 63.0f), 50, 127);
            if (vel_norm > 0.72f || dist_a < 0.20f) s->acc = hit;
            any = 1;
        } else {
            int32_t deg0 = sgen_sp_clamp((int32_t)(py[b] * 14.5f), 0, 14);
            uint8_t n0   = sgen_sp_scale_note(root, mode, deg0, base_oct);
            uint8_t n_notes = 1u;

            s->time    = ST_NOTE;
            s->note[0] = n0;

            /* Spatial X clustering maps nearby boids into polyphonic chord voices */
            for (j = 0u; j < 8u && n_notes < 3u; j++) {
                if (j == b) continue;
                if (sgen_sp_fabsf(px[j] - px[b]) < 0.14f) {
                    int32_t deg_j = sgen_sp_clamp((int32_t)(py[j] * 14.5f), 0, 14);
                    uint8_t nj = sgen_sp_scale_note(root, mode, deg_j, base_oct);
                    int dup = 0;
                    uint8_t m;
                    for (m = 0u; m < n_notes; m++) {
                        if (s->note[m] == nj) { dup = 1; break; }
                    }
                    if (!dup) s->note[n_notes++] = nj;
                }
            }

            s->n   = n_notes;
            s->vel = (uint8_t)sgen_sp_clamp(64 + (int32_t)(vel_norm * 63.0f), 50, 127);
            if (vel_norm > 0.72f || dist_a < 0.20f) {
                s->flags |= SF_ACCENT;
            }
            any = 1;
        }
    }

    /* Record final 2D XY boid positions for visualizers */
    for (b = 0u; b < 8u; b++) {
        sgen_bd_xy[b][0] = (uint8_t)sgen_sp_clamp((int32_t)(px[b] * 127.0f + 0.5f), 0, 127);
        sgen_bd_xy[b][1] = (uint8_t)sgen_sp_clamp((int32_t)(py[b] * 127.0f + 0.5f), 0, 127);
    }

    if (!any) {
        out[0].time = ST_NOTE;
        if (is_drum) {
            out[0].hit = 1u; /* DV_KICK */
        } else {
            out[0].n = 1u;
            out[0].note[0] = sgen_sp_scale_note(root, mode, 0, base_oct);
        }
        out[0].vel = 104u;
    }

    if (!dst_steps && t) {
        sgen_sp_mark_active(t);
    }
}

#endif /* UNLEASHED_SEQ_GEN_SPATIAL_C */
