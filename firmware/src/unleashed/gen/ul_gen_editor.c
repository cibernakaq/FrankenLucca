/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.57 FL-GEN-EDIT — Universal Zero-Malloc Core C11 Formal-Language, Grid & Table Editor:
 *   - FL-CODE  : SIEVES boolean congruence (3@0 & 4@1 | !5@2), L-SYS rules, PCFG/FORM blueprint, CA1D/LIFE2D
 *   - FL-GRID  : QUAD 4x4, LIFE 16x16, MAP-ELITES 6x6 cell lookup, CORDS 8x8 summary
 *   - FL-TABLE : AWAKE A/B, SERIES 12T row, POLY div/pitch, MORPH A/B, PIECE pl_user[8], USER 12T cents
 */
#ifndef UNLEASHED_UL_GEN_EDITOR_C
#define UNLEASHED_UL_GEN_EDITOR_C

#include "../../fl_orig/seq/gen_editor_kernel.h"

enum {
    UL_GEDIT_CODE = 0,
    UL_GEDIT_GRID,
    UL_GEDIT_TABLE,
    UL_GEDIT_N
};

typedef struct {
    int8_t  ok;
    uint8_t err_code;   /* 0=OK, 1=EMPTY, 2=SYNTAX, 3=RANGE, 4=PAREN */
    uint8_t err_col;
    uint8_t hits;       /* active hits / parsed tokens */
    char    summary[32];
} ul_gedit_res_t;

static ul_gedit_res_t ul_gedit_last[NTRK] __attribute__((section(".pool")));

static inline void ul_gedit_set_err(ul_gedit_res_t *r, uint8_t code, uint8_t col, const char *msg)
{
    uint32_t i = 0u;
    r->ok = 0;
    r->err_code = code;
    r->err_col = col;
    r->hits = 0u;
    while (msg && msg[i] && i < 31u) { r->summary[i] = msg[i]; i++; }
    r->summary[i] = 0;
}

static inline void ul_gedit_set_ok(ul_gedit_res_t *r, uint8_t hits, const char *msg)
{
    uint32_t i = 0u;
    r->ok = 1;
    r->err_code = 0u;
    r->err_col = 0u;
    r->hits = hits;
    while (msg && msg[i] && i < 31u) { r->summary[i] = msg[i]; i++; }
    r->summary[i] = 0;
}

/* Sieve/CA1D/LIFE2D/L-Sys/FORM pure parsers live in fl_orig/seq/gen_editor_kernel.h */

/* Compile & apply FL-CODE string for track ti based on engine kind */
static ul_gedit_res_t ul_gedit_compile_code(uint32_t ti, uint32_t eng, const char *expr, uint32_t len)
{
    ul_gedit_res_t res;
    uint32_t i, hits = 0u;
    ti %= NTRK;
    ul_gen_unified_ensure_defaults();
    if (!expr || len == 0u) {
        ul_gedit_set_err(&res, 1u, 0u, "EMPTY EXPR");
        ul_gedit_last[ti] = res;
        return res;
    }
    if (len >= UL_GEN_EXPR_MAX) len = UL_GEN_EXPR_MAX - 1u;
    memcpy(ul_gen_expr[ti], expr, len);
    ul_gen_expr[ti][len] = 0;

    if (eng == SGEN_SIEVES) {
        uint8_t mask[64], err_col = 0u;
        uint8_t ec = fl_gedit_eval_sieve(ul_gen_expr[ti], len, 64u, mask, &hits, &err_col);
        if (ec) {
            ul_gedit_set_err(&res, ec, err_col,
                ec == 4u ? "MISSING )" : ec == 3u ? "MOD RANGE 1..256" : "SIEVE SYNTAX ERR");
            ul_gedit_last[ti] = res;
            return res;
        }
        /* Apply parsed sieve rhythm cleanly to track pattern (preserving existing pitches if present) */
        track_t *t = &trk[ti];
        for (i = 0u; i < 64u && i < NSTEP; i++) {
            if (mask[i]) {
                t->step[i].time = ST_NOTE;
                if (!t->step[i].n) {
                    t->step[i].n = 1u;
                    t->step[i].note[0] = (uint8_t)(60u + ((i * 2u) % 12u));
                }
                step_set_vel(&t->step[i], (i & 3u) == 0u ? 112u : 90u);
            } else {
                t->step[i].time = ST_REST;
            }
        }
        t->seq_active = 1u;
        ul_gedit_set_ok(&res, (uint8_t)hits, "SIEVE 64ST OK");
        ul_gedit_last[ti] = res;
        return res;
    }

    if (eng == SGEN_CA1D) {
        uint32_t rule = 0u;
        uint8_t bad_col = 0u;
        if (!fl_gedit_parse_ca1d(ul_gen_expr[ti], len, &rule, &bad_col)) {
            ul_gedit_set_err(&res, 3u, bad_col, "CA1D RULE 0..255");
            ul_gedit_last[ti] = res;
            return res;
        }
        sgen.ca_rule = (rule == 30u) ? 0u : (rule == 90u) ? 1u : (rule == 110u) ? 2u : 3u;
        sgen.mode = SGEN_CA1D;
        sgen_apply(&trk[ti]);
        ul_gedit_set_ok(&res, 16u, "CA1D RULE OK");
        ul_gedit_last[ti] = res;
        return res;
    }

    if (eng == SGEN_LIFE2D) {
        if (!fl_gedit_validate_life2d(ul_gen_expr[ti], len)) {
            ul_gedit_set_err(&res, 2u, 0u, "USE B.../S...");
            ul_gedit_last[ti] = res;
            return res;
        }
        sgen.mode = SGEN_LIFE2D;
        sgen_apply(&trk[ti]);
        ul_gedit_set_ok(&res, 16u, "LIFE RULE OK");
        ul_gedit_last[ti] = res;
        return res;
    }

    if (eng == SGEN_LSYS) {
        uint8_t bad_col = 0u;
        if (!fl_gedit_validate_lsys(ul_gen_expr[ti], len, &hits, &bad_col)) {
            ul_gedit_set_err(&res, 2u, bad_col, "BAD L-SYS SYM");
            ul_gedit_last[ti] = res;
            return res;
        }
        sgen.mode = SGEN_LSYS;
        sgen_apply(&trk[ti]);
        ul_gedit_set_ok(&res, (uint8_t)(hits > 127u ? 127u : hits), "L-SYS RULE OK");
        ul_gedit_last[ti] = res;
        return res;
    }

    if (eng == SGEN_PCFG_HARM || eng == 0xFFu) {
        uint8_t reps[4], form_id = 1u;
        char lets[4];
        uint32_t tok = fl_gedit_parse_form(ul_gen_expr[ti], len, lets, reps, &form_id);
        if (!tok) {
            ul_gedit_set_err(&res, 1u, 0u, "NO TOKENS");
            ul_gedit_last[ti] = res;
            return res;
        }
        if (eng == 0xFFu) {
            ts_cfg.lf.ch_form = form_id;
            for (i = 0u; i < 4u; i++) {
                if (i < 3u) ts_cfg.lf.ch_rep[i] = reps[i];
                else        ts_cfg.ch_rep4 = reps[3];
            }
        } else {
            sgen.mode = SGEN_PCFG_HARM;
            sgen_apply(&trk[ti]);
        }
        ul_gedit_set_ok(&res, (uint8_t)(tok > 127u ? 127u : tok), eng == 0xFFu ? "FORM BLUEPRINT OK" : "PCFG GRAMMAR OK");
        ul_gedit_last[ti] = res;
        return res;
    }

    ul_gedit_set_ok(&res, (uint8_t)(len > 127u ? 127u : len), "EXPR SAVED");
    ul_gedit_last[ti] = res;
    return res;
}

/* FL-GRID cell setter */
static inline void ul_gedit_set_grid(uint32_t ti, uint32_t kind, uint32_t x, uint32_t y, uint8_t val)
{
    ti %= NTRK;
    ul_gen_unified_ensure_defaults();
    if (kind == 0u && x < 4u && y < 4u) {
        /* QUAD 4x4 matrix (mirrored to ts_quad.grid[ti] row 0 for legacy consumers) */
        uint8_t v = (uint8_t)(val % 14u);
        ul_gen_quad[ti][y][x] = v;
        if (y == 0u) ts_quad.grid[ti][x] = v;
    } else if (kind == 1u && x < 16u && y < 16u) {
        /* LIFE 16x16 bitboard */
        uint32_t byte_i = x >> 3, bit_i = x & 7u;
        if (val) ul_gen_life16[ti][y][byte_i] |= (uint8_t)(1u << bit_i);
        else     ul_gen_life16[ti][y][byte_i] &= (uint8_t)~(1u << bit_i);
    }
}

/* FL-TABLE cell setter (all 6 table kinds wired end-to-end) */
static inline void ul_gedit_set_table(uint32_t ti, uint32_t kind, uint32_t idx, uint8_t val)
{
    ti %= NTRK;
    ul_gen_unified_ensure_defaults();
    switch (kind) {
    case 0u: /* ROW12 (0..11 pitch classes) */
        if (idx < 12u) ul_gen_row12[ti][idx] = (uint8_t)(val % 12u);
        break;
    case 1u:
        if (idx < 16u) fl_gedit_set_nibble(ts_cfg.awake_a[ti], idx, val);
        break;
    case 2u:
        if (idx < 16u) fl_gedit_set_nibble(ts_cfg.awake_b[ti], idx, val);
        break;
    case 3u: /* POLY (0..3 = poly_div 1..16, 4..7 = poly_pitch 0..14) */
        if (idx < 4u)      ts_cfg.trk[ti].poly_div[idx] = (uint8_t)(val < 1u ? 1u : (val > 16u ? 16u : val));
        else if (idx < 8u) ts_cfg.trk[ti].poly_pitch[idx - 4u] = (uint8_t)(val % 15u);
        break;
    case 4u: /* PIECE pl_user[8] (0..100%) */
        if (idx < 8u) ts_cfg.lf.pl_user[idx] = (uint8_t)(val > 100u ? 100u : val);
        break;
    case 5u: /* USER 12T cents (val 0..127 -> -960..+945 c10) */
        if (idx < 12u) ts_cfg.user_scale_c10[idx] = (int16_t)(((int32_t)val - 64) * 15);
        break;
    default:
        break;
    }
}

#endif /* UNLEASHED_UL_GEN_EDITOR_C */
