/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.57 Unified GEN LAB PRO (40 engines = 31 block/academic/frontier + 9 live Tessera generators):
 *   - Keeps engine IDs 0..30 100% stable for backward compatibility
 *   - Adds IDs 31..39: TURNG, BOUNC, CNSTL, SERIS, ANSWR, MORPH, AWAKE, QUAD, POLY
 *   - Maps legacy aliases: ATLAS->GRIDS, EUCLID->EUCMKV, MARKOV->ORACL, CHORD->VOICELDR
 *   - Stores per-track engine, run_mode (PRINT / LIVE / AUTO-SEC), params & editor buffers in .pool
 */
#ifndef UNLEASHED_UL_GEN_UNIFIED_C
#define UNLEASHED_UL_GEN_UNIFIED_C

#define UL_GEN_LIVE_BASE 31u
#define UL_GEN_EXPR_MAX  128u

enum {
    UGCAT_RHYTHM = 0,
    UGCAT_MELODY,
    UGCAT_HARMONY,
    UGCAT_PHYSICS,
    UGCAT_ACADEMIC,
    UGCAT_FRONTIER,
    UGCAT_N
};

enum {
    UGRUN_PRINT = 0,    /* Classic Print-to-1024-Steps / Preview */
    UGRUN_LIVE,         /* Real-time step streaming (< 2 us/step) */
    UGRUN_AUTO_SEC,     /* Auto-regenerate into sgen_prev_steps on section edge */
    UGRUN_N
};

static const char *const N_UGCAT[UGCAT_N] = {
    "RHYTHM", "MELODY", "HARM", "PHYS", "ACAD", "FRONT"
};

static const char *const N_UGRUN[UGRUN_N] = {
    "PRINT", "LIVE", "AUTO-S"
};

/* Category assignment for all 40 GEN LAB PRO engines */
static const uint8_t UL_GEN_CAT[SGEN_N] = {
    /* 0..6: GRIDS, MARBL, TB3PO, HARM, CA1D, EUCMK, CNTPT */
    UGCAT_RHYTHM, UGCAT_MELODY, UGCAT_MELODY, UGCAT_HARMONY, UGCAT_PHYSICS, UGCAT_RHYTHM, UGCAT_HARMONY,
    /* 7..12: TONNTZ, L-SYS, TINTN, SIEVE, MESSN, V-LDR */
    UGCAT_HARMONY, UGCAT_ACADEMIC, UGCAT_HARMONY, UGCAT_ACADEMIC, UGCAT_ACADEMIC, UGCAT_HARMONY,
    /* 13..17: LIFE2, PENDL, BOIDS, RUNGL, GENET */
    UGCAT_PHYSICS, UGCAT_PHYSICS, UGCAT_PHYSICS, UGCAT_PHYSICS, UGCAT_FRONTIER,
    /* 18..26: ORACL, VITER, PCFG, WITEK, XRONO, SCHIL, HAWKS, XENAK, 1/F */
    UGCAT_ACADEMIC, UGCAT_HARMONY, UGCAT_HARMONY, UGCAT_RHYTHM, UGCAT_RHYTHM,
    UGCAT_ACADEMIC, UGCAT_ACADEMIC, UGCAT_ACADEMIC, UGCAT_ACADEMIC,
    /* 27..30: MAPEL, CHIMR, HILBR, PETRI */
    UGCAT_FRONTIER, UGCAT_FRONTIER, UGCAT_FRONTIER, UGCAT_FRONTIER,
    /* 31..39: TURNG, BOUNC, CNSTL, SERIS, ANSWR, MORPH, AWAKE, QUAD, POLY */
    UGCAT_MELODY, UGCAT_PHYSICS, UGCAT_PHYSICS, UGCAT_ACADEMIC, UGCAT_FRONTIER,
    UGCAT_RHYTHM, UGCAT_MELODY, UGCAT_RHYTHM, UGCAT_RHYTHM
};

/* Map unified engine 31..39 -> TS_ENG_* live generator ID */
static inline uint8_t ul_gen_to_ts_mode(uint32_t sgen_id)
{
    switch (sgen_id) {
    case SGEN_TS_TURNG: return 1u;  /* TS_ENG_TURING */
    case SGEN_TS_BOUNC: return 6u;  /* TS_ENG_BOUNCE */
    case SGEN_TS_CNSTL: return 10u; /* TS_ENG_CONSTEL */
    case SGEN_TS_SERIS: return 11u; /* TS_ENG_SERIES */
    case SGEN_TS_ANSWR: return 13u; /* TS_ENG_ANSWER */
    case SGEN_TS_MORPH: return 4u;  /* TS_ENG_MORPH */
    case SGEN_TS_AWAKE: return 7u;  /* TS_ENG_AWAKE */
    case SGEN_TS_QUAD:  return 9u;  /* TS_ENG_QUAD */
    case SGEN_TS_POLY:  return 8u;  /* TS_ENG_POLY */
    default:            return 0u;
    }
}

/* Map legacy Tessera mode -> unified GEN LAB PRO ID (0..39) */
static inline uint8_t ul_ts_mode_to_gen(uint32_t ts_mode)
{
    switch (ts_mode) {
    case 1u:  return SGEN_TS_TURNG; /* TURING */
    case 2u:  return SGEN_EUCMKV;   /* EUCLID -> EUCMKV (128st) */
    case 3u:  return SGEN_FACTOR_ORACLE; /* MARKOV -> ORACL */
    case 4u:  return SGEN_TS_MORPH; /* MORPH */
    case 5u:  return SGEN_GRIDS;    /* ATLAS -> GRIDS */
    case 6u:  return SGEN_TS_BOUNC; /* BOUNCE */
    case 7u:  return SGEN_TS_AWAKE; /* AWAKE */
    case 8u:  return SGEN_TS_POLY;  /* POLY */
    case 9u:  return SGEN_TS_QUAD;  /* QUAD */
    case 10u: return SGEN_TS_CNSTL; /* CONSTEL */
    case 11u: return SGEN_TS_SERIS; /* SERIES */
    case 12u: return SGEN_VOICELDR; /* CHORD -> VOICELDR */
    case 13u: return SGEN_TS_ANSWR; /* ANSWER */
    default:  return SGEN_GRIDS;
    }
}

typedef struct {
    uint8_t engine;    /* 0..39 (SGEN_*) */
    uint8_t run_mode;  /* UGRUN_PRINT | UGRUN_LIVE | UGRUN_AUTO_SEC */
    uint8_t active;    /* 0=off, 1=enabled */
    uint8_t edit_tab;  /* 0=FL-CODE, 1=FL-GRID, 2=FL-TABLE */
    uint8_t p[4];      /* cached UI params 0..127 */
    uint8_t rsv[4];
} ul_gen_trk_t;

static ul_gen_trk_t ul_gen_trk[NTRK] __attribute__((section(".pool")));
static char         ul_gen_expr[NTRK][UL_GEN_EXPR_MAX] __attribute__((section(".pool")));
static uint8_t      ul_gen_quad[NTRK][4][4] __attribute__((section(".pool")));
static uint8_t      ul_gen_row12[NTRK][12] __attribute__((section(".pool")));
static uint8_t      ul_gen_life16[NTRK][16][2] __attribute__((section(".pool"))); /* 16x16 bitboard */
static uint8_t      ul_gen_unified_inited __attribute__((section(".pool")));

static void ul_gen_unified_ensure_defaults(void)
{
    uint32_t i, j, r, c;
    if (ul_gen_unified_inited) return;
    ul_gen_unified_inited = 1u;
    for (i = 0u; i < NTRK; i++) {
        ul_gen_trk[i].engine = (i == 0u) ? SGEN_GRIDS : (uint8_t)((i * 3u) % SGEN_N);
        ul_gen_trk[i].run_mode = UGRUN_PRINT;
        ul_gen_trk[i].active = 0u;
        ul_gen_trk[i].edit_tab = 0u;
        ul_gen_trk[i].p[0] = 64u;
        ul_gen_trk[i].p[1] = 64u;
        ul_gen_trk[i].p[2] = 64u;
        ul_gen_trk[i].p[3] = 16u;
        /* Default 4x4 harmonic QUAD matrix (scale degrees 0..6) */
        for (r = 0u; r < 4u; r++)
            for (c = 0u; c < 4u; c++)
                ul_gen_quad[i][r][c] = (uint8_t)((i + r * 2u + c * 3u) % 7u);
        /* Default 12-tone Schoenberg prime row (all-interval style) */
        static const uint8_t DEF_ROW[12] = {0, 11, 7, 4, 2, 9, 3, 8, 10, 1, 5, 6};
        for (j = 0u; j < 12u; j++)
            ul_gen_row12[i][j] = (uint8_t)((DEF_ROW[j] + i) % 12u);
        /* Default Sieve / L-Sys / Form expression */
        memcpy(ul_gen_expr[i], "3@0 | 4@1", 10u);
        /* Seed glider in 16x16 Life bitboard */
        ul_gen_life16[i][1][0] = 0x04u;
        ul_gen_life16[i][2][0] = 0x01u;
        ul_gen_life16[i][3][0] = 0x07u;
    }
}

/* Dispatch engine 0..39 for track t (for 31..39 configures live Tessera engine + optional print) */
static uint32_t ul_gen_apply_unified(track_t *t, uint32_t ti, uint32_t eng, uint32_t run_mode)
{
    ti %= NTRK;
    ul_gen_unified_ensure_defaults();
    if (eng >= SGEN_N) eng = SGEN_GRIDS;
    ul_gen_trk[ti].engine = (uint8_t)eng;
    ul_gen_trk[ti].run_mode = (uint8_t)(run_mode % UGRUN_N);
    ul_gen_trk[ti].active = 1u;
    if (eng >= UL_GEN_LIVE_BASE) {
        /* Engines 31..39 map to live Tessera stream generators */
        return (uint32_t)ul_gen_to_ts_mode(eng);
    }
    sgen.mode = (uint8_t)eng;
    sgen_apply(t);
    return 0u;
}

/* Called at block rate / section boundary when AUTO-SEC tracks have dirty flag set */
static void ul_gen_check_dirty(uint32_t ti, uint8_t *dirty_mask)
{
    ti %= NTRK;
    if (!dirty_mask || !((*dirty_mask >> ti) & 1u)) return;
    *dirty_mask &= (uint8_t)~(1u << ti);
    ul_gen_unified_ensure_defaults();
    if (!ul_gen_trk[ti].active || ul_gen_trk[ti].run_mode != UGRUN_AUTO_SEC) return;
    if (ul_gen_trk[ti].engine < UL_GEN_LIVE_BASE) {
        uint8_t prev_mode = sgen.mode;
        sgen.mode = ul_gen_trk[ti].engine;
        sgen_apply(&trk[ti]);
        sgen.mode = prev_mode;
    }
}

#endif /* UNLEASHED_UL_GEN_UNIFIED_C */
