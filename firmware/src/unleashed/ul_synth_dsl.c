/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.30 SYNTH-DSL Compiler & Polyphonic Float32 VM (portable C11, zero heap).
 * Supports pipe chains (`>>`), arithmetic (+ - * /), unary minus, parentheses,
 * generators (`sin`, `saw`, `tri`, `sqr`, `pulse`, `noise`, `pm`),
 * processors (`lpf`, `hpf`, `bpf`, `fold`, `tanh`, `clip`, `comb`, `gain`),
 * and live variables (`f0`, `vel`, `env`, `lfo`, `modw`, `at`, `p1..p8`, `pi`).
 */
#ifndef UNLEASHED_UL_SYNTH_DSL_C
#define UNLEASHED_UL_SYNTH_DSL_C

#include "ul_synth_dsl.h"
#include "dsp_float.h"

#ifndef UL_SDSL_NTRK
#ifdef NTRK
#define UL_SDSL_NTRK NTRK
#else
#define UL_SDSL_NTRK 8u
#endif
#endif

#ifndef FS
#define FS 44100u
#endif

#define UL_SDSL_VPOLY 8u

static ul_sdsl_prog_t   ul_sdsl_prog[UL_SDSL_NTRK];
static ul_sdsl_vstate_t ul_sdsl_vs[UL_SDSL_NTRK][UL_SDSL_VPOLY];

static const char *const UL_SDSL_FACTORY_NAMES[UL_SDSL_N_FACTORY] = {
    "GLICOL SAW FOLD",
    "WESTCOAST PM BELL",
    "ACID PIPE 303",
    "COMB PLUCK STRING",
    "CHORD SUB DRIVE",
    "CYBER NOISE RES"
};

static const char *const UL_SDSL_FACTORY_SRC[UL_SDSL_N_FACTORY] = {
    "saw(f0) * 0.65 + tri(f0 * 0.5) * 0.35 >> fold(1.0 + p1 * 3.5) >> lpf(220 + env * 3600 * (0.2 + p2), 0.25 + p3 * 0.6) >> tanh(1.1 + p4 * 1.8) * env * vel",
    "pm(f0, sin(f0 * (1.0 + p1 * 3.0)) * (0.5 + p2 * 3.0) * env) >> lpf(380 + p3 * 4800, 0.2) >> tanh(1.05 + p4) * env * vel",
    "saw(f0) >> lpf(140 + env * 4200 * (0.15 + p2) + p1 * 900, 0.55 + p3 * 0.40) >> tanh(1.4 + p4 * 2.4) * env * vel",
    "(noise() * 0.7 + saw(f0) * 0.3) >> comb(1000.0 / (f0 + 1.0), 0.65 + p2 * 0.30) >> lpf(400 + p3 * 4400, 0.22) * env * vel",
    "saw(f0) * 0.45 + saw(f0 * 1.006) * 0.30 + sqr(f0 * 0.5) * (0.2 + p1 * 0.35) >> lpf(260 + p2 * 4000, 0.22 + p3 * 0.5) >> tanh(1.15 + p4 * 1.6) * env * vel",
    "noise() * (0.35 + p1 * 0.55) + sqr(f0) * 0.25 >> bpf(180 + p2 * 3600 * (0.2 + env), 0.48 + p3 * 0.45) >> fold(1.0 + p4 * 2.5) * env * vel"
};

typedef struct {
    const char *p;
    const char *start;
    uint32_t    line;
    ul_sdsl_prog_t *out;
    ul_sdsl_res_t  *res;
    int         has_pipe;
} sdsl_parser_t;

static void sdsl_err(sdsl_parser_t *ps, const char *msg)
{
    if (ps->res->ok == 0 && ps->res->error[0] != '\0') return;
    ps->res->ok = 0;
    ps->res->line = ps->line;
    uint32_t k = 0u;
    while (msg[k] && k + 1u < sizeof(ps->res->error)) { ps->res->error[k] = msg[k]; k++; }
    ps->res->error[k] = '\0';
}

static void sdsl_ws(sdsl_parser_t *ps)
{
    while (*ps->p) {
        char c = *ps->p;
        if (c == '\n') { ps->line++; ps->p++; }
        else if (c == ' ' || c == '\t' || c == '\r' || c == ';') ps->p++;
        else if (c == '/' && ps->p[1] == '/') {
            while (*ps->p && *ps->p != '\n') ps->p++;
        } else if (c == '#') {
            while (*ps->p && *ps->p != '\n') ps->p++;
        } else break;
    }
}

static int sdsl_emit(sdsl_parser_t *ps, uint8_t op, uint8_t arg, uint8_t aux)
{
    if (ps->out->n_ops >= UL_SDSL_MAX_OPS) { sdsl_err(ps, "Too many ops (max 64)"); return 0; }
    ul_sdsl_ins_t *ins = &ps->out->ops[ps->out->n_ops++];
    ins->op = op; ins->arg = arg; ins->aux = aux; ins->pad = 0u;
    return 1;
}

static int sdsl_add_const(sdsl_parser_t *ps, float v)
{
    uint16_t i;
    for (i = 0u; i < ps->out->n_consts; i++) {
        if (ps->out->consts[i] == v) return (int)i;
    }
    if (ps->out->n_consts >= UL_SDSL_MAX_CONST) { sdsl_err(ps, "Too many constants"); return -1; }
    ps->out->consts[ps->out->n_consts] = v;
    return (int)(ps->out->n_consts++);
}

static uint8_t sdsl_alloc_state(sdsl_parser_t *ps)
{
    if (ps->out->n_state >= UL_SDSL_MAX_STATE) { sdsl_err(ps, "Too many stateful nodes (max 8)"); return 0u; }
    return ps->out->n_state++;
}

static int sdsl_ieq(const char *a, uint32_t len, const char *lit)
{
    uint32_t i = 0u;
    for (; i < len && lit[i]; i++) {
        char ca = a[i], cb = lit[i];
        if (ca >= 'A' && ca <= 'Z') ca = (char)(ca + 32);
        if (cb >= 'A' && cb <= 'Z') cb = (char)(cb + 32);
        if (ca != cb) return 0;
    }
    return i == len && lit[i] == '\0';
}

static int sdsl_parse_expr(sdsl_parser_t *ps);

static int sdsl_parse_primary(sdsl_parser_t *ps, int piped_in)
{
    sdsl_ws(ps);
    char c = *ps->p;
    if (c == '\0') { sdsl_err(ps, "Unexpected end of script"); return 0; }

    /* Parenthesized expression */
    if (c == '(') {
        ps->p++;
        if (!sdsl_parse_expr(ps)) return 0;
        sdsl_ws(ps);
        if (*ps->p != ')') { sdsl_err(ps, "Missing ')'"); return 0; }
        ps->p++;
        return 1;
    }
    /* Unary minus */
    if (c == '-') {
        ps->p++;
        if (!sdsl_parse_primary(ps, 0)) return 0;
        return sdsl_emit(ps, SDSL_OP_NEG, 0u, 0u);
    }
    /* Numeric literal */
    if ((c >= '0' && c <= '9') || c == '.') {
        float val = 0.0f, frac = 0.0f, div = 1.0f;
        while (*ps->p >= '0' && *ps->p <= '9') { val = val * 10.0f + (float)(*ps->p - '0'); ps->p++; }
        if (*ps->p == '.') {
            ps->p++;
            while (*ps->p >= '0' && *ps->p <= '9') { frac = frac * 10.0f + (float)(*ps->p - '0'); div *= 10.0f; ps->p++; }
            val += frac / div;
        }
        int ci = sdsl_add_const(ps, val);
        if (ci < 0) return 0;
        return sdsl_emit(ps, SDSL_OP_CONST, (uint8_t)ci, 0u);
    }
    /* Identifier (variable or function call) */
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') {
        const char *id = ps->p;
        while ((*ps->p >= 'a' && *ps->p <= 'z') || (*ps->p >= 'A' && *ps->p <= 'Z') ||
               (*ps->p >= '0' && *ps->p <= '9') || *ps->p == '_') ps->p++;
        uint32_t len = (uint32_t)(ps->p - id);
        sdsl_ws(ps);

        if (*ps->p == '(') {
            ps->p++;
            uint8_t nargs = 0u;
            sdsl_ws(ps);
            if (*ps->p != ')') {
                for (;;) {
                    if (!sdsl_parse_expr(ps)) return 0;
                    nargs++;
                    sdsl_ws(ps);
                    if (*ps->p == ',') { ps->p++; continue; }
                    break;
                }
            }
            if (*ps->p != ')') { sdsl_err(ps, "Expected ')' after function args"); return 0; }
            ps->p++;

            uint8_t tot_args = (uint8_t)(nargs + (piped_in ? 1u : 0u));
            if (sdsl_ieq(id, len, "sin")) {
                if (tot_args < 1u) { sdsl_err(ps, "sin(freq) needs 1 arg"); return 0; }
                return sdsl_emit(ps, SDSL_OP_SIN, sdsl_alloc_state(ps), 0u);
            }
            if (sdsl_ieq(id, len, "saw")) {
                if (tot_args < 1u) { sdsl_err(ps, "saw(freq) needs 1 arg"); return 0; }
                return sdsl_emit(ps, SDSL_OP_SAW, sdsl_alloc_state(ps), 0u);
            }
            if (sdsl_ieq(id, len, "tri")) {
                if (tot_args < 1u) { sdsl_err(ps, "tri(freq) needs 1 arg"); return 0; }
                return sdsl_emit(ps, SDSL_OP_TRI, sdsl_alloc_state(ps), 0u);
            }
            if (sdsl_ieq(id, len, "sqr") || sdsl_ieq(id, len, "square")) {
                if (tot_args < 1u) { sdsl_err(ps, "sqr(freq) needs 1 arg"); return 0; }
                return sdsl_emit(ps, SDSL_OP_SQR, sdsl_alloc_state(ps), 0u);
            }
            if (sdsl_ieq(id, len, "pulse")) {
                if (tot_args < 2u) {
                    int ci = sdsl_add_const(ps, 0.5f); if (ci < 0) return 0;
                    sdsl_emit(ps, SDSL_OP_CONST, (uint8_t)ci, 0u);
                }
                return sdsl_emit(ps, SDSL_OP_PULSE, sdsl_alloc_state(ps), 0u);
            }
            if (sdsl_ieq(id, len, "noise") || sdsl_ieq(id, len, "noiz")) {
                return sdsl_emit(ps, SDSL_OP_NOISE, 0u, 0u);
            }
            if (sdsl_ieq(id, len, "pm")) {
                if (tot_args < 2u) { sdsl_err(ps, "pm(freq, mod) needs 2 args"); return 0; }
                return sdsl_emit(ps, SDSL_OP_PM, sdsl_alloc_state(ps), 0u);
            }
            if (sdsl_ieq(id, len, "lpf") || sdsl_ieq(id, len, "hpf") || sdsl_ieq(id, len, "bpf")) {
                if (tot_args < 2u) { sdsl_err(ps, "filter needs signal, cutoff"); return 0; }
                if (tot_args < 3u) {
                    int ci = sdsl_add_const(ps, 0.25f); if (ci < 0) return 0;
                    sdsl_emit(ps, SDSL_OP_CONST, (uint8_t)ci, 0u);
                }
                uint8_t fop = sdsl_ieq(id, len, "hpf") ? SDSL_OP_HPF : (sdsl_ieq(id, len, "bpf") ? SDSL_OP_BPF : SDSL_OP_LPF);
                return sdsl_emit(ps, fop, sdsl_alloc_state(ps), 0u);
            }
            if (sdsl_ieq(id, len, "fold")) {
                if (tot_args < 2u) { sdsl_err(ps, "fold needs signal, amt"); return 0; }
                return sdsl_emit(ps, SDSL_OP_FOLD, 0u, 0u);
            }
            if (sdsl_ieq(id, len, "tanh")) {
                if (tot_args < 2u) {
                    int ci = sdsl_add_const(ps, 1.5f); if (ci < 0) return 0;
                    sdsl_emit(ps, SDSL_OP_CONST, (uint8_t)ci, 0u);
                }
                return sdsl_emit(ps, SDSL_OP_TANH, 0u, 0u);
            }
            if (sdsl_ieq(id, len, "clip")) {
                if (tot_args < 2u) {
                    int ci = sdsl_add_const(ps, 0.85f); if (ci < 0) return 0;
                    sdsl_emit(ps, SDSL_OP_CONST, (uint8_t)ci, 0u);
                }
                return sdsl_emit(ps, SDSL_OP_CLIP, 0u, 0u);
            }
            if (sdsl_ieq(id, len, "comb")) {
                if (tot_args < 3u) { sdsl_err(ps, "comb needs signal, ms, fb"); return 0; }
                return sdsl_emit(ps, SDSL_OP_COMB, (uint8_t)(ps->out->n_state & 3u), 0u);
            }
            if (sdsl_ieq(id, len, "gain")) {
                if (tot_args < 2u) { sdsl_err(ps, "gain needs signal, g"); return 0; }
                return sdsl_emit(ps, SDSL_OP_GAIN, 0u, 0u);
            }
            sdsl_err(ps, "Unknown function in SYNTH-DSL");
            return 0;
        }

        /* Variables */
        static const struct { const char *n; uint8_t id; } VARS[] = {
            { "f0", SDSL_VAR_F0 }, { "freq", SDSL_VAR_F0 }, { "vel", SDSL_VAR_VEL },
            { "env", SDSL_VAR_ENV }, { "lfo", SDSL_VAR_LFO }, { "modw", SDSL_VAR_MODW },
            { "at", SDSL_VAR_AT }, { "pi", SDSL_VAR_PI },
            { "p1", SDSL_VAR_P1 }, { "p2", SDSL_VAR_P2 }, { "p3", SDSL_VAR_P3 }, { "p4", SDSL_VAR_P4 },
            { "p5", SDSL_VAR_P5 }, { "p6", SDSL_VAR_P6 }, { "p7", SDSL_VAR_P7 }, { "p8", SDSL_VAR_P8 },
        };
        for (uint32_t k = 0u; k < (uint32_t)(sizeof(VARS) / sizeof(VARS[0])); k++) {
            if (sdsl_ieq(id, len, VARS[k].n))
                return sdsl_emit(ps, SDSL_OP_VAR, VARS[k].id, 0u);
        }
        sdsl_err(ps, "Unknown identifier in SYNTH-DSL");
        return 0;
    }
    sdsl_err(ps, "Unexpected token in SYNTH-DSL");
    return 0;
}

static int sdsl_parse_mul(sdsl_parser_t *ps, int piped_in)
{
    if (!sdsl_parse_primary(ps, piped_in)) return 0;
    for (;;) {
        sdsl_ws(ps);
        if (*ps->p == '*' || *ps->p == '/') {
            char op = *ps->p++;
            if (!sdsl_parse_primary(ps, 0)) return 0;
            if (!sdsl_emit(ps, (op == '*') ? SDSL_OP_MUL : SDSL_OP_DIV, 0u, 0u)) return 0;
        } else break;
    }
    return 1;
}

static int sdsl_parse_add(sdsl_parser_t *ps, int piped_in)
{
    if (!sdsl_parse_mul(ps, piped_in)) return 0;
    for (;;) {
        sdsl_ws(ps);
        if (*ps->p == '+' || *ps->p == '-') {
            char op = *ps->p++;
            if (!sdsl_parse_mul(ps, 0)) return 0;
            if (!sdsl_emit(ps, (op == '+') ? SDSL_OP_ADD : SDSL_OP_SUB, 0u, 0u)) return 0;
        } else break;
    }
    return 1;
}

static int sdsl_parse_expr(sdsl_parser_t *ps)
{
    if (!sdsl_parse_add(ps, 0)) return 0;
    for (;;) {
        sdsl_ws(ps);
        if (ps->p[0] == '>' && ps->p[1] == '>') {
            ps->p += 2;
            ps->has_pipe = 1;
            /* Right-hand side receives top-of-stack signal as implicit first argument */
            if (!sdsl_parse_add(ps, 1)) return 0;
        } else break;
    }
    return 1;
}

static ul_sdsl_res_t ul_sdsl_compile(uint32_t ti, const char *src)
{
    ul_sdsl_res_t res;
    memset(&res, 0, sizeof(res));
    ti %= UL_SDSL_NTRK;
    if (!src || !src[0]) {
        res.line = 1u;
        memcpy(res.error, "Empty SYNTH-DSL script", 23u);
        return res;
    }
    ul_sdsl_prog_t tmp;
    memset(&tmp, 0, sizeof(tmp));
    sdsl_parser_t ps;
    memset(&ps, 0, sizeof(ps));
    ps.p = src;
    ps.start = src;
    ps.line = 1u;
    ps.out = &tmp;
    ps.res = &res;
    res.ok = 1;

    if (!sdsl_parse_expr(&ps) || !res.ok) {
        res.ok = 0;
        return res;
    }
    sdsl_ws(&ps);
    if (*ps.p != '\0') {
        sdsl_err(&ps, "Trailing tokens after expression");
        return res;
    }
    uint32_t h = 2166136261u;
    for (const char *q = src; *q; q++) h = (h ^ (uint8_t)*q) * 16777619u;
    tmp.hash = h;
    tmp.valid = 1u;
    ul_sdsl_prog[ti] = tmp;
    res.n_ops = tmp.n_ops;
    return res;
}

static void ul_sdsl_load_factory(uint32_t ti, uint32_t idx)
{
    ti %= UL_SDSL_NTRK;
    idx %= UL_SDSL_N_FACTORY;
    (void)ul_sdsl_compile(ti, UL_SDSL_FACTORY_SRC[idx]);
}

static void ul_sdsl_voice_reset(uint32_t ti, uint32_t vi, uint32_t seed)
{
    ti %= UL_SDSL_NTRK;
    vi %= UL_SDSL_VPOLY;
    memset(&ul_sdsl_vs[ti][vi], 0, sizeof(ul_sdsl_vs[ti][vi]));
    ul_sdsl_vs[ti][vi].rng = seed ? seed : 0x51A7C0DEu;
}

static float ul_sdsl_eval_sample(
    uint32_t ti, uint32_t vi, float f0, float vel, float env, float lfo, float modw, float at, const float p8[8])
{
    ti %= UL_SDSL_NTRK;
    vi %= UL_SDSL_VPOLY;
    const ul_sdsl_prog_t *pr = &ul_sdsl_prog[ti];
    if (!pr->valid || pr->n_ops == 0u) return 0.0f;
    ul_sdsl_vstate_t *vs = &ul_sdsl_vs[ti][vi];
    float st[UL_SDSL_MAX_STACK];
    uint32_t sp = 0u, k;
    const float inv_fs = 1.0f / (float)FS;

    for (k = 0u; k < pr->n_ops; k++) {
        const ul_sdsl_ins_t *ins = &pr->ops[k];
        switch (ins->op) {
        case SDSL_OP_CONST:
            if (sp < UL_SDSL_MAX_STACK) st[sp++] = pr->consts[ins->arg];
            break;
        case SDSL_OP_VAR: {
            float v = 0.0f;
            switch (ins->arg) {
            case SDSL_VAR_F0:   v = f0; break;
            case SDSL_VAR_VEL:  v = vel; break;
            case SDSL_VAR_ENV:  v = env; break;
            case SDSL_VAR_LFO:  v = lfo; break;
            case SDSL_VAR_MODW: v = modw; break;
            case SDSL_VAR_AT:   v = at; break;
            case SDSL_VAR_PI:   v = 3.14159265f; break;
            default:
                if (ins->arg >= SDSL_VAR_P1 && ins->arg <= SDSL_VAR_P8)
                    v = p8[ins->arg - SDSL_VAR_P1];
                break;
            }
            if (sp < UL_SDSL_MAX_STACK) st[sp++] = v;
            break;
        }
        case SDSL_OP_ADD: if (sp >= 2u) { st[sp - 2u] += st[sp - 1u]; sp--; } break;
        case SDSL_OP_SUB: if (sp >= 2u) { st[sp - 2u] -= st[sp - 1u]; sp--; } break;
        case SDSL_OP_MUL:
        case SDSL_OP_GAIN:
            if (sp >= 2u) { st[sp - 2u] *= st[sp - 1u]; sp--; } break;
        case SDSL_OP_DIV:
            if (sp >= 2u) { float d = st[sp - 1u]; st[sp - 2u] = (d > 1e-5f || d < -1e-5f) ? (st[sp - 2u] / d) : 0.0f; sp--; } break;
        case SDSL_OP_NEG: if (sp >= 1u) st[sp - 1u] = -st[sp - 1u]; break;
        case SDSL_OP_SIN:
        case SDSL_OP_SAW:
        case SDSL_OP_TRI:
        case SDSL_OP_SQR: {
            if (sp >= 1u) {
                uint32_t si = ins->arg & (UL_SDSL_MAX_STATE - 1u);
                float freq = fm_clampf(st[sp - 1u], 10.0f, (float)FS * 0.44f);
                float ph = vs->ph[si];
                float dt = freq * inv_fs;
                float y = 0.0f;
                if (ins->op == SDSL_OP_SIN) y = fm_sin_turns(ph);
                else if (ins->op == SDSL_OP_SAW) y = 2.0f * ph - 1.0f;
                else if (ins->op == SDSL_OP_TRI) y = (ph < 0.5f) ? (4.0f * ph - 1.0f) : (3.0f - 4.0f * ph);
                else y = (ph < 0.5f) ? 0.9f : -0.9f;
                ph += dt; if (ph >= 1.0f) ph -= (float)(int32_t)ph;
                vs->ph[si] = ph;
                st[sp - 1u] = y;
            }
            break;
        }
        case SDSL_OP_PULSE:
            if (sp >= 2u) {
                uint32_t si = ins->arg & (UL_SDSL_MAX_STATE - 1u);
                float freq = fm_clampf(st[sp - 2u], 10.0f, (float)FS * 0.44f);
                float pw = fm_clampf(st[sp - 1u], 0.05f, 0.95f);
                float ph = vs->ph[si];
                st[sp - 2u] = (ph < pw) ? 0.9f : -0.9f;
                ph += freq * inv_fs; if (ph >= 1.0f) ph -= (float)(int32_t)ph;
                vs->ph[si] = ph;
                sp--;
            }
            break;
        case SDSL_OP_NOISE: {
            vs->rng = vs->rng * 1664525u + 1013904223u;
            float nz = ((float)(int32_t)(vs->rng >> 16) - 32768.0f) * (1.0f / 32768.0f);
            if (sp < UL_SDSL_MAX_STACK) st[sp++] = nz;
            break;
        }
        case SDSL_OP_PM:
            if (sp >= 2u) {
                uint32_t si = ins->arg & (UL_SDSL_MAX_STATE - 1u);
                float freq = fm_clampf(st[sp - 2u], 10.0f, (float)FS * 0.44f);
                float mod = fm_clampf(st[sp - 1u], -8.0f, 8.0f);
                float ph = vs->ph[si];
                st[sp - 2u] = fm_sin_turns(ph + mod * (1.0f / 6.2831853f));
                ph += freq * inv_fs; if (ph >= 1.0f) ph -= (float)(int32_t)ph;
                vs->ph[si] = ph;
                sp--;
            }
            break;
        case SDSL_OP_LPF:
        case SDSL_OP_HPF:
        case SDSL_OP_BPF:
            if (sp >= 3u) {
                uint32_t si = ins->arg & (UL_SDSL_MAX_STATE - 1u);
                float x = fm_clampf(st[sp - 3u], -4.0f, 4.0f);
                float fc = fm_clampf(st[sp - 2u], 40.0f, (float)FS * 0.36f);
                float res = fm_clampf(st[sp - 1u], 0.0f, 0.92f);
                float g = fm_tanf(FM_PI * fc * inv_fs);
                float k_q = 1.65f - 1.50f * res;
                float a1 = 1.0f / (1.0f + g * (g + k_q));
                float a2 = g * a1;
                float a3 = g * a2;
                float v3 = x - vs->s2[si];
                float v1 = a1 * vs->s1[si] + a2 * v3;
                float v2 = vs->s2[si] + a2 * vs->s1[si] + a3 * v3;
                vs->s1[si] = fm_flush(2.0f * v1 - vs->s1[si]);
                vs->s2[si] = fm_flush(2.0f * v2 - vs->s2[si]);
                st[sp - 3u] = (ins->op == SDSL_OP_LPF) ? v2 : ((ins->op == SDSL_OP_BPF) ? v1 : (x - k_q * v1 - v2));
                sp -= 2u;
            }
            break;
        case SDSL_OP_FOLD:
            if (sp >= 2u) {
                float x = st[sp - 2u] * fm_clampf(st[sp - 1u], 0.25f, 8.0f);
                st[sp - 2u] = fm_sin_turns(x * 0.25f);
                sp--;
            }
            break;
        case SDSL_OP_TANH:
            if (sp >= 2u) {
                st[sp - 2u] = fm_tanhf(st[sp - 2u] * fm_clampf(st[sp - 1u], 0.1f, 8.0f));
                sp--;
            }
            break;
        case SDSL_OP_CLIP:
            if (sp >= 2u) {
                float lim = fm_clampf(st[sp - 1u], 0.05f, 1.5f);
                st[sp - 2u] = fm_clampf(st[sp - 2u], -lim, lim);
                sp--;
            }
            break;
        case SDSL_OP_COMB:
            if (sp >= 3u) {
                uint32_t ci = ins->arg & 3u;
                float x = st[sp - 3u];
                float ms = fm_clampf(st[sp - 2u], 0.3f, 2.8f);
                float fb = fm_clampf(st[sp - 1u], -0.92f, 0.92f);
                uint32_t dlen = (uint32_t)(ms * (float)FS * 0.001f);
                if (dlen < 4u) dlen = 4u;
                if (dlen > 127u) dlen = 127u;
                uint32_t wp = vs->comb_pos[ci] & 127u;
                uint32_t rp = (wp + 128u - dlen) & 127u;
                float dl = vs->comb_buf[ci][rp];
                float y = x + dl * fb;
                vs->comb_buf[ci][wp] = fm_flush(fm_clampf(y, -2.0f, 2.0f));
                vs->comb_pos[ci] = (uint16_t)((wp + 1u) & 127u);
                st[sp - 3u] = y * 0.65f;
                sp -= 2u;
            }
            break;
        default: break;
        }
    }
    float out = (sp > 0u) ? st[sp - 1u] : 0.0f;
    if (!(out >= -4.0f && out <= 4.0f)) out = 0.0f;
    return fm_clampf(out, -1.2f, 1.2f);
}

#endif /* UNLEASHED_UL_SYNTH_DSL_C */
