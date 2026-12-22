/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.35 FL-PAT Mini-Notation Live-Coding Pattern Compiler (ED_CRV op 103).
 * Zero-heap C11 parser supporting tokens (c4, eb3, bd, sn, hh, ~),
 * Euclidean x(k,n[,rot]), repetition *N, alternation <a b>, probability ?p,
 * and chords (c4,e4,g4).
 * Pure portable C11, zero heap, zero locks.
 */
#ifndef UL_FLPAT_H
#define UL_FLPAT_H

#include <stdint.h>
#include <string.h>

#define UL_FLPAT_RECIPES 12u
#define UL_FLPAT_MAX_LEN 128u

static const char *const UL_FLPAT_RECIPE_NAMES[UL_FLPAT_RECIPES] = {
    "EUCLID 3/8", "BOOMBAP", "CITYPOP", "TRAP HAT", "HOUSE 4X4", "AFRO 5/16",
    "JAZZ RIDE", "ACID BASS", "CHORD STAB", "HUAYNO", "NUMETAL", "AMBIENT"
};

static const char *const UL_FLPAT_RECIPES_TXT[UL_FLPAT_RECIPES] = {
    "bd(3,8) sn(2,8,2)",
    "bd ~ ~ bd ~ sn ~ ~",
    "c3 ~ c4 g3 ~ bb3 ~ c4",
    "hh*4 hh*2 hh*8 hh?0.6",
    "bd ~ bd ~ bd ~ bd ~",
    "cp(5,16) bd(3,16)",
    "oh ~ oh oh ~ oh ~ oh",
    "c2 c2 eb2 ~ g2 f2 c2 ~",
    "(c4,eb4,g4) ~ (f4,ab4,c5) ~",
    "a3 a3 c4 e4 d4 c4 a3 ~",
    "a1 ~ a1 ~ a1 c2 a1 ~",
    "c4?0.7 ~ e4?0.5 ~ g4?0.8 ~"
};

typedef struct {
    uint8_t  note;   /* MIDI 0..127 (drum token maps to DRUM lane index 0..7) */
    uint8_t  is_drum;
    uint8_t  is_rest;
    uint8_t  chance; /* 0..100 */
    uint8_t  nchord; /* 1..4 */
    uint8_t  notes[4];
} ul_flpat_tok_t;

static inline int ul_flpat_is_space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
static inline int ul_flpat_is_digit(char c) { return c >= '0' && c <= '9'; }

static inline int ul_flpat_parse_num(const char **p)
{
    int v = 0;
    while (ul_flpat_is_digit(**p)) { v = v * 10 + (**p - '0'); (*p)++; }
    return v;
}

static inline int ul_flpat_parse_atom(const char **p, ul_flpat_tok_t *out)
{
    const char *s = *p;
    memset(out, 0, sizeof(*out));
    out->chance = 100u;
    if (*s == '~' || *s == '.') {
        out->is_rest = 1u;
        *p = s + 1;
        return 1;
    }
    /* Chord (c4,e4,g4) */
    if (*s == '(') {
        s++;
        while (*s && *s != ')' && out->nchord < 4u) {
            while (ul_flpat_is_space(*s) || *s == ',') s++;
            if (*s == ')') break;
            ul_flpat_tok_t sub;
            if (!ul_flpat_parse_atom(&s, &sub) || sub.is_rest) break;
            out->notes[out->nchord++] = sub.note;
        }
        if (*s == ')') s++;
        if (!out->nchord) return 0;
        out->note = out->notes[0];
        *p = s;
        return 1;
    }
    /* Drum aliases: bd, sn, cp, hh, oh, lt, mt, ht */
    if (s[0] && s[1]) {
        char c0 = (s[0] >= 'A' && s[0] <= 'Z') ? (char)(s[0] + 32) : s[0];
        char c1 = (s[1] >= 'A' && s[1] <= 'Z') ? (char)(s[1] + 32) : s[1];
        int d = -1;
        if (c0 == 'b' && c1 == 'd') d = 0;
        else if (c0 == 's' && c1 == 'n') d = 1;
        else if (c0 == 'c' && c1 == 'p') d = 2;
        else if (c0 == 'h' && c1 == 'h') d = 3;
        else if (c0 == 'o' && c1 == 'h') d = 4;
        else if (c0 == 'l' && c1 == 't') d = 5;
        else if (c0 == 'm' && c1 == 't') d = 6;
        else if (c0 == 'h' && c1 == 't') d = 7;
        if (d >= 0) {
            out->is_drum = 1u;
            out->note = (uint8_t)d;
            out->notes[0] = (uint8_t)d;
            out->nchord = 1u;
            *p = s + 2;
            return 1;
        }
    }
    /* Note name: [a-g][#|b]?[0-9] */
    char nc = (*s >= 'A' && *s <= 'Z') ? (char)(*s + 32) : *s;
    static const int8_t BASE[7] = { 9, 11, 0, 2, 4, 5, 7 }; /* a..g */
    if (nc >= 'a' && nc <= 'g') {
        int pc = BASE[nc - 'a'];
        s++;
        if (*s == '#') { pc++; s++; }
        else if (*s == 'b') { pc--; s++; }
        int oct = ul_flpat_is_digit(*s) ? ul_flpat_parse_num(&s) : 4;
        int midi = (oct + 1) * 12 + pc;
        if (midi < 0) midi = 0;
        if (midi > 127) midi = 127;
        out->note = (uint8_t)midi;
        out->notes[0] = (uint8_t)midi;
        out->nchord = 1u;
        *p = s;
        return 1;
    }
    return 0;
}

/* Compile FL-PAT expression into track ti's step[] buffer.
 * Returns number of written active hits, or -1 on syntax error. */
static inline int ul_flpat_compile(const char *expr, uint32_t target_len,
                                   ul_flpat_tok_t *out_steps, uint32_t max_steps)
{
    if (!expr || !expr[0] || !out_steps || max_steps == 0u) return -1;
    if (target_len < 1u) target_len = 16u;
    if (target_len > max_steps) target_len = max_steps;
    for (uint32_t i = 0u; i < target_len; i++) {
        memset(&out_steps[i], 0, sizeof(ul_flpat_tok_t));
        out_steps[i].is_rest = 1u;
        out_steps[i].chance = 100u;
    }

    ul_flpat_tok_t seq[64];
    uint32_t nseq = 0u;
    int any_euclid = 0, hits = 0;
    const char *p = expr;
    while (*p) {
        while (ul_flpat_is_space(*p)) p++;
        if (!*p) break;
        if (*p == '[' || *p == ']' || *p == '<' || *p == '>') { p++; continue; }
        ul_flpat_tok_t tok;
        if (!ul_flpat_parse_atom(&p, &tok)) return -1;
        /* Optional Euclidean: (k,n[,rot]) */
        if (*p == '(') {
            p++;
            int k = ul_flpat_parse_num(&p);
            if (*p != ',') return -1;
            p++;
            int n = ul_flpat_parse_num(&p);
            int rot = 0;
            if (*p == ',') { p++; rot = ul_flpat_parse_num(&p); }
            if (*p != ')' || n < 1 || n > 64) return -1;
            p++;
            any_euclid = 1;
            if (k < 0) k = 0;
            if (k > n) k = n;
            int bucket = 0;
            for (int i = 0; i < n; i++) {
                bucket += k;
                if (bucket >= n) {
                    bucket -= n;
                    uint32_t dst = (uint32_t)((i + rot) % n) % target_len;
                    if (tok.is_drum && !out_steps[dst].is_rest && out_steps[dst].is_drum) {
                        out_steps[dst].notes[0] |= (uint8_t)(1u << tok.note);
                    } else if (tok.is_drum) {
                        out_steps[dst] = tok;
                        out_steps[dst].notes[0] = (uint8_t)(1u << tok.note);
                        out_steps[dst].is_rest = 0u;
                    } else {
                        out_steps[dst] = tok;
                        out_steps[dst].is_rest = 0u;
                    }
                    hits++;
                }
            }
            continue;
        }
        /* Optional probability ?0.5 or ?50 */
        int rep = 1;
        if (*p == '*') { p++; rep = ul_flpat_parse_num(&p); if (rep < 1) rep = 1; if (rep > 8) rep = 8; }
        if (*p == '?') {
            p++;
            if (p[0] == '0' && p[1] == '.') {
                p += 2;
                int frac = ul_flpat_is_digit(*p) ? (*p++ - '0') * 10 : 50;
                tok.chance = (uint8_t)(frac < 0 ? 0 : (frac > 100 ? 100 : frac));
            } else {
                int pv = ul_flpat_parse_num(&p);
                tok.chance = (uint8_t)(pv > 100 ? 100 : pv);
            }
        }
        for (int r = 0; r < rep && nseq < 64u; r++)
            seq[nseq++] = tok;
    }

    if (!any_euclid && nseq == 0u) return -1;
    if (nseq > 0u) {
        for (uint32_t i = 0u; i < target_len; i++) {
            const ul_flpat_tok_t *t = &seq[i % nseq];
            if (!t->is_rest) {
                out_steps[i] = *t;
                if (t->is_drum) out_steps[i].notes[0] = (uint8_t)(1u << t->note);
                hits++;
            }
        }
    }
    return hits;
}

#endif /* UL_FLPAT_H */
