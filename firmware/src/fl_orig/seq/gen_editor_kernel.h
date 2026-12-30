/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 formal-language & grid validators for FL-GEN-EDIT (Xenakis Sieves, CA1D, LIFE2D,
 * L-System, FORM/PCFG tokens, packed nibble helpers). Zero globals, zero heap, zero core deps. */
#ifndef FL_ORIG_GEN_EDITOR_KERNEL_H
#define FL_ORIG_GEN_EDITOR_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char *s;
    uint32_t pos;
    uint32_t n;
    uint8_t  err;
    uint8_t  err_col;
} fl_sv_parser_t;

static inline void fl_sv_ws(fl_sv_parser_t *p)
{
    while (p->pos < p->n && (p->s[p->pos] == ' ' || p->s[p->pos] == '\t')) {
        p->pos++;
    }
}

static inline int fl_sv_uint(fl_sv_parser_t *p, uint32_t *out)
{
    uint32_t v = 0u, any = 0u;
    fl_sv_ws(p);
    while (p->pos < p->n && p->s[p->pos] >= '0' && p->s[p->pos] <= '9') {
        v = v * 10u + (uint32_t)(p->s[p->pos] - '0');
        if (v > 256u) {
            p->err = 3u;
            p->err_col = (uint8_t)p->pos;
            return 0;
        }
        p->pos++;
        any = 1u;
    }
    if (!any) {
        p->err = 2u;
        p->err_col = (uint8_t)p->pos;
        return 0;
    }
    *out = v;
    return 1;
}

static inline int fl_sv_expr(fl_sv_parser_t *p, uint32_t idx, int depth);

static inline int fl_sv_unary(fl_sv_parser_t *p, uint32_t idx, int depth)
{
    if (depth > 12 || p->err) return 0;
    fl_sv_ws(p);
    if (p->pos >= p->n) {
        p->err = 2u;
        p->err_col = (uint8_t)p->pos;
        return 0;
    }
    if (p->s[p->pos] == '!') {
        p->pos++;
        return !fl_sv_unary(p, idx, depth + 1);
    }
    if (p->s[p->pos] == '(') {
        int v;
        p->pos++;
        v = fl_sv_expr(p, idx, depth + 1);
        fl_sv_ws(p);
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
        if (!fl_sv_uint(p, &m)) return 0;
        if (m == 0u) {
            p->err = 3u;
            p->err_col = (uint8_t)p->pos;
            return 0;
        }
        fl_sv_ws(p);
        if (p->pos >= p->n || p->s[p->pos] != '@') {
            return (idx % m) == 0u;
        }
        p->pos++;
        if (!fl_sv_uint(p, &r)) return 0;
        return (idx % m) == (r % m);
    }
}

static inline int fl_sv_term(fl_sv_parser_t *p, uint32_t idx, int depth)
{
    int acc = fl_sv_unary(p, idx, depth + 1);
    while (!p->err) {
        fl_sv_ws(p);
        if (p->pos < p->n && p->s[p->pos] == '&') {
            p->pos++;
            int rhs = fl_sv_unary(p, idx, depth + 1);
            acc = acc && rhs;
        } else {
            break;
        }
    }
    return acc;
}

static inline int fl_sv_expr(fl_sv_parser_t *p, uint32_t idx, int depth)
{
    int acc = fl_sv_term(p, idx, depth + 1);
    while (!p->err) {
        fl_sv_ws(p);
        if (p->pos < p->n && p->s[p->pos] == '|') {
            p->pos++;
            int rhs = fl_sv_term(p, idx, depth + 1);
            acc = acc || rhs;
        } else {
            break;
        }
    }
    return acc;
}

/* Evaluate Xenakis Sieve boolean expression over [0..n_steps).
 * Returns 0 on success, or error code (2=syntax, 3=range, 4=paren). */
static inline uint8_t fl_gedit_eval_sieve(const char *expr, uint32_t len, uint32_t n_steps,
                                          uint8_t *out_mask, uint32_t *out_hits, uint8_t *out_err_col)
{
    uint32_t hits = 0u;
    if (!expr || len == 0u || !out_mask) {
        if (out_err_col) *out_err_col = 0u;
        return 1u;
    }
    for (uint32_t i = 0u; i < n_steps; i++) {
        fl_sv_parser_t p = { expr, 0u, len, 0u, 0u };
        int v = fl_sv_expr(&p, i, 0);
        if (!p.err) {
            fl_sv_ws(&p);
            if (p.pos < p.n) {
                p.err = 2u;
                p.err_col = (uint8_t)p.pos;
            }
        }
        if (p.err) {
            if (out_err_col) *out_err_col = p.err_col;
            if (out_hits) *out_hits = 0u;
            return p.err;
        }
        out_mask[i] = v ? 1u : 0u;
        hits += out_mask[i];
    }
    if (out_hits) *out_hits = hits;
    if (out_err_col) *out_err_col = 0u;
    return 0u;
}

static inline int fl_gedit_parse_ca1d(const char *expr, uint32_t len, uint32_t *out_rule, uint8_t *out_col)
{
    uint32_t pos = 0u, rule = 0u, any = 0u;
    while (pos < len && (expr[pos] == ' ' || expr[pos] == 'R' || expr[pos] == 'r')) {
        pos++;
    }
    while (pos < len && expr[pos] >= '0' && expr[pos] <= '9') {
        rule = rule * 10u + (uint32_t)(expr[pos] - '0');
        pos++;
        any = 1u;
    }
    if (!any || rule > 255u) {
        if (out_col) *out_col = (uint8_t)pos;
        return 0;
    }
    if (out_rule) *out_rule = rule;
    return 1;
}

static inline int fl_gedit_validate_life2d(const char *expr, uint32_t len)
{
    uint32_t b_ok = 0u, s_ok = 0u;
    for (uint32_t i = 0u; i < len; i++) {
        if (expr[i] == 'B' || expr[i] == 'b') b_ok = 1u;
        if (expr[i] == 'S' || expr[i] == 's') s_ok = 1u;
    }
    return (b_ok && s_ok) ? 1 : 0;
}

static inline int fl_gedit_validate_lsys(const char *expr, uint32_t len, uint32_t *out_hits, uint8_t *out_bad_col)
{
    uint32_t hits = 0u;
    for (uint32_t i = 0u; i < len; i++) {
        char ch = expr[i];
        if (!(ch == 'F' || ch == 'f' || ch == '+' || ch == '-' || ch == '[' || ch == ']' ||
              ch == ':' || ch == 'A' || ch == 'B' || ch == ' ')) {
            if (out_bad_col) *out_bad_col = (uint8_t)i;
            return 0;
        }
        if (ch == 'F' || ch == 'A' || ch == 'B') hits++;
    }
    if (out_hits) *out_hits = hits;
    return 1;
}

static inline uint32_t fl_gedit_parse_form(const char *expr, uint32_t len, char lets[4], uint8_t reps[4], uint8_t *out_form_id)
{
    uint32_t tok = 0u, pos = 0u;
    lets[0] = 'A'; lets[1] = 'B'; lets[2] = 'A'; lets[3] = 'C';
    reps[0] = 1u;  reps[1] = 1u;  reps[2] = 1u;  reps[3] = 1u;
    while (pos < len) {
        while (pos < len && (expr[pos] == ' ' || expr[pos] == '\t')) pos++;
        if (pos >= len) break;
        if (tok < 4u) lets[tok] = expr[pos];
        while (pos < len && expr[pos] != ' ' && expr[pos] != '\t' && expr[pos] != ':') pos++;
        if (pos < len && expr[pos] == ':') {
            uint32_t rv = 0u;
            pos++;
            while (pos < len && expr[pos] >= '0' && expr[pos] <= '9') {
                rv = rv * 10u + (uint32_t)(expr[pos] - '0');
                pos++;
            }
            if (tok < 4u && rv > 0u) reps[tok] = (uint8_t)(rv > 8u ? 8u : rv);
        }
        while (pos < len && expr[pos] != ' ' && expr[pos] != '\t') pos++;
        tok++;
    }
    if (out_form_id) {
        *out_form_id = (tok <= 2u) ? 1u
                     : (lets[0] == lets[2] && lets[1] != lets[3]) ? 2u
                     : (lets[1] == lets[3] && lets[0] != lets[2]) ? 3u
                     : (lets[0] == lets[1] && lets[0] == lets[3]) ? 4u
                     : (lets[0] == lets[3]) ? 5u
                     : 6u;
    }
    return tok;
}

static inline void fl_gedit_set_nibble(uint8_t *packed, uint32_t idx, uint8_t val)
{
    uint8_t *b = &packed[idx >> 1];
    uint8_t nib = (uint8_t)(val & 15u);
    if (idx & 1u) {
        *b = (uint8_t)((*b & 0x0Fu) | (nib << 4));
    } else {
        *b = (uint8_t)((*b & 0xF0u) | nib);
    }
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_GEN_EDITOR_KERNEL_H */
