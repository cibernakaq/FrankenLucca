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

/* ---- Recursive-descent Xenakis (1971) Sieve Boolean Congruence Parser ----
 * Grammar:
 *   expr := term ('|' term)*
 *   term := unary ('&' unary)*
 *   unary:= '!' unary | '(' expr ')' | uint '@' uint
 */
typedef struct {
    const char *s;
    uint32_t pos;
    uint32_t n;
    uint8_t  err;
    uint8_t  err_col;
} ul_sv_p_t;

static inline void ul_sv_ws(ul_sv_p_t *p)
{
    while (p->pos < p->n && (p->s[p->pos] == ' ' || p->s[p->pos] == '\t'))
        p->pos++;
}

static int ul_sv_uint(ul_sv_p_t *p, uint32_t *out)
{
    uint32_t v = 0u, any = 0u;
    ul_sv_ws(p);
    while (p->pos < p->n && p->s[p->pos] >= '0' && p->s[p->pos] <= '9') {
        v = v * 10u + (uint32_t)(p->s[p->pos] - '0');
        if (v > 256u) { p->err = 3u; p->err_col = (uint8_t)p->pos; return 0; }
        p->pos++;
        any = 1u;
    }
    if (!any) { p->err = 2u; p->err_col = (uint8_t)p->pos; return 0; }
    *out = v;
    return 1;
}

static int ul_sv_expr(ul_sv_p_t *p, uint32_t idx, int depth);

static int ul_sv_unary(ul_sv_p_t *p, uint32_t idx, int depth)
{
    if (depth > 12 || p->err) return 0;
    ul_sv_ws(p);
    if (p->pos >= p->n) { p->err = 2u; p->err_col = (uint8_t)p->pos; return 0; }
    if (p->s[p->pos] == '!') {
        p->pos++;
        return !ul_sv_unary(p, idx, depth + 1);
    }
    if (p->s[p->pos] == '(') {
        int v;
        p->pos++;
        v = ul_sv_expr(p, idx, depth + 1);
        ul_sv_ws(p);
        if (p->pos >= p->n || p->s[p->pos] != ')') {
            p->err = 4u;
            p->err_col = (uint8_t)p->pos;
            return 0;
        }
        p->pos++;
        return v;
    }
    {
        uint32_t m = 0u, r = 0u;
        if (!ul_sv_uint(p, &m)) return 0;
        if (m == 0u) { p->err = 3u; p->err_col = (uint8_t)p->pos; return 0; }
        ul_sv_ws(p);
        if (p->pos >= p->n || p->s[p->pos] != '@') {
            /* Allow bare modulus shorthand "3" meaning "3@0" */
            return (idx % m) == 0u;
        }
        p->pos++;
        if (!ul_sv_uint(p, &r)) return 0;
        return (idx % m) == (r % m);
    }
}

static int ul_sv_term(ul_sv_p_t *p, uint32_t idx, int depth)
{
    int acc = ul_sv_unary(p, idx, depth + 1);
    while (!p->err) {
        ul_sv_ws(p);
        if (p->pos < p->n && p->s[p->pos] == '&') {
            p->pos++;
            int rhs = ul_sv_unary(p, idx, depth + 1);
            acc = acc && rhs;
        } else break;
    }
    return acc;
}

static int ul_sv_expr(ul_sv_p_t *p, uint32_t idx, int depth)
{
    int acc = ul_sv_term(p, idx, depth + 1);
    while (!p->err) {
        ul_sv_ws(p);
        if (p->pos < p->n && p->s[p->pos] == '|') {
            p->pos++;
            int rhs = ul_sv_term(p, idx, depth + 1);
            acc = acc || rhs;
        } else break;
    }
    return acc;
}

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
        uint8_t mask[64];
        for (i = 0u; i < 64u; i++) {
            ul_sv_p_t p = { ul_gen_expr[ti], 0u, len, 0u, 0u };
            int v = ul_sv_expr(&p, i, 0);
            if (!p.err) {
                ul_sv_ws(&p);
                if (p.pos < p.n) { p.err = 2u; p.err_col = (uint8_t)p.pos; }
            }
            if (p.err) {
                ul_gedit_set_err(&res, p.err, p.err_col,
                    p.err == 4u ? "MISSING )" : p.err == 3u ? "MOD RANGE 1..256" : "SIEVE SYNTAX ERR");
                ul_gedit_last[ti] = res;
                return res;
            }
            mask[i] = v ? 1u : 0u;
            hits += mask[i];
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
        /* Accepts "R30", "R 110", "184" */
        uint32_t pos = 0u, rule = 0u, any = 0u;
        while (pos < len && (ul_gen_expr[ti][pos] == ' ' || ul_gen_expr[ti][pos] == 'R' || ul_gen_expr[ti][pos] == 'r'))
            pos++;
        while (pos < len && ul_gen_expr[ti][pos] >= '0' && ul_gen_expr[ti][pos] <= '9') {
            rule = rule * 10u + (uint32_t)(ul_gen_expr[ti][pos] - '0');
            pos++; any = 1u;
        }
        if (!any || rule > 255u) {
            ul_gedit_set_err(&res, 3u, (uint8_t)pos, "CA1D RULE 0..255");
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
        /* Accepts "B3/S23", "B36/S23", etc. */
        uint32_t b_ok = 0u, s_ok = 0u;
        for (i = 0u; i < len; i++) {
            if (ul_gen_expr[ti][i] == 'B' || ul_gen_expr[ti][i] == 'b') b_ok = 1u;
            if (ul_gen_expr[ti][i] == 'S' || ul_gen_expr[ti][i] == 's') s_ok = 1u;
        }
        if (!b_ok || !s_ok) {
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
        /* Validate L-System rule characters (F, f, +, -, [, ], :, A, B) */
        for (i = 0u; i < len; i++) {
            char ch = ul_gen_expr[ti][i];
            if (!(ch == 'F' || ch == 'f' || ch == '+' || ch == '-' || ch == '[' || ch == ']' ||
                  ch == ':' || ch == 'A' || ch == 'B' || ch == ' ')) {
                ul_gedit_set_err(&res, 2u, (uint8_t)i, "BAD L-SYS SYM");
                ul_gedit_last[ti] = res;
                return res;
            }
            if (ch == 'F' || ch == 'A' || ch == 'B') hits++;
        }
        sgen.mode = SGEN_LSYS;
        sgen_apply(&trk[ti]);
        ul_gedit_set_ok(&res, (uint8_t)(hits > 127u ? 127u : hits), "L-SYS RULE OK");
        ul_gedit_last[ti] = res;
        return res;
    }

    if (eng == SGEN_PCFG_HARM || eng == 0xFFu) {
        /* FORM blueprint / PCFG token parser (e.g. "A:8 B:4 A:4 C:4") */
        uint32_t tok = 0u, pos = 0u;
        uint8_t reps[4] = {1u, 1u, 1u, 1u};
        char lets[4] = {'A', 'B', 'A', 'C'};
        while (pos < len) {
            while (pos < len && (ul_gen_expr[ti][pos] == ' ' || ul_gen_expr[ti][pos] == '\t')) pos++;
            if (pos >= len) break;
            char ch = ul_gen_expr[ti][pos];
            if (tok < 4u) lets[tok] = ch;
            while (pos < len && ul_gen_expr[ti][pos] != ' ' && ul_gen_expr[ti][pos] != '\t' && ul_gen_expr[ti][pos] != ':') pos++;
            if (pos < len && ul_gen_expr[ti][pos] == ':') {
                uint32_t rv = 0u;
                pos++;
                while (pos < len && ul_gen_expr[ti][pos] >= '0' && ul_gen_expr[ti][pos] <= '9') {
                    rv = rv * 10u + (uint32_t)(ul_gen_expr[ti][pos] - '0');
                    pos++;
                }
                if (tok < 4u && rv > 0u) reps[tok] = (uint8_t)(rv > 8u ? 8u : rv);
            }
            while (pos < len && ul_gen_expr[ti][pos] != ' ' && ul_gen_expr[ti][pos] != '\t') pos++;
            tok++;
        }
        if (!tok) {
            ul_gedit_set_err(&res, 1u, 0u, "NO TOKENS");
            ul_gedit_last[ti] = res;
            return res;
        }
        if (eng == 0xFFu) {
            /* Map blueprint shape onto ts_cfg.lf.ch_form & ch_rep[0..3] */
            uint8_t form_id = (tok <= 2u) ? 1u /* AB */
                            : (lets[0] == lets[2] && lets[1] != lets[3]) ? 2u /* ABAC */
                            : (lets[1] == lets[3] && lets[0] != lets[2]) ? 3u /* ABCB */
                            : (lets[0] == lets[1] && lets[0] == lets[3]) ? 4u /* AABA */
                            : (lets[0] == lets[3]) ? 5u /* ABCA */
                            : 6u; /* AABC */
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
    case 1u: /* AWAKE_A (16 packed nibbles in ts_cfg.awake_a[ti][8]) */
        if (idx < 16u) {
            uint8_t *b = &ts_cfg.awake_a[ti][idx >> 1];
            uint8_t nib = (uint8_t)(val & 15u);
            if (idx & 1u) *b = (uint8_t)((*b & 0x0Fu) | (nib << 4));
            else          *b = (uint8_t)((*b & 0xF0u) | nib);
        }
        break;
    case 2u: /* AWAKE_B (16 packed nibbles in ts_cfg.awake_b[ti][8]) */
        if (idx < 16u) {
            uint8_t *b = &ts_cfg.awake_b[ti][idx >> 1];
            uint8_t nib = (uint8_t)(val & 15u);
            if (idx & 1u) *b = (uint8_t)((*b & 0x0Fu) | (nib << 4));
            else          *b = (uint8_t)((*b & 0xF0u) | nib);
        }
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
