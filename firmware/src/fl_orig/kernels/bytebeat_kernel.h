/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #80 BYTEBEAT Pitch-Tracked Anti-Aliased Algorithmic Synthesizer.
 *   - RT-safe RPN bytecode compiler & dual int/float expression VM (zero globals)
 *   - 16 curated algorithmic bytebeat formulas + USER EXP slot
 *   - 2x oversampling + HIIR 4-coeff elliptic halfband decimator + ZDF SVF post-filter
 *   - Stereo bit-XOR circular delay width + DC blocker + RMS leveler + ADAA1 limiter
 * Zero mutable globals, zero heap, zero dependency on Felucca core headers. */
#ifndef FL_ORIG_BYTEBEAT_KERNEL_H
#define FL_ORIG_BYTEBEAT_KERNEL_H

#include "../fl_orig_dsp.h"
#include "../fl_orig_wdf.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_BB_FORMULA_N 17u
#define FL_BB_DLY_LEN   64u
#define FL_BB_MAX_OPS   64u
#define FL_BB_EXPR_CAP  96u

enum {
    FL_BB_OP_CONST = 0, FL_BB_OP_T, FL_BB_OP_PA, FL_BB_OP_PB, FL_BB_OP_PC, FL_BB_OP_PD,
    FL_BB_OP_ADD, FL_BB_OP_SUB, FL_BB_OP_MUL, FL_BB_OP_DIV, FL_BB_OP_MOD,
    FL_BB_OP_AND, FL_BB_OP_OR, FL_BB_OP_XOR, FL_BB_OP_SHL, FL_BB_OP_SHR,
    FL_BB_OP_LT, FL_BB_OP_GT, FL_BB_OP_EQ, FL_BB_OP_TERN,
    FL_BB_OP_NOT, FL_BB_OP_NEG,
    FL_BB_OP_SIN, FL_BB_OP_COS, FL_BB_OP_TRI, FL_BB_OP_ABS, FL_BB_OP_TANH
};

enum { FL_BB_OUT_BYTE = 0, FL_BB_OUT_SBYTE = 1, FL_BB_OUT_FLOAT = 2, FL_BB_OUT_N = 3 };
enum { FL_BB_CLK_KEY  = 0, FL_BB_CLK_LOCK  = 1, FL_BB_CLK_11K   = 2, FL_BB_CLK_SYNC = 3, FL_BB_CLK_N = 4 };

typedef struct { uint8_t op; uint32_t val; } fl_bb_ins_t;

typedef struct {
    fl_bb_ins_t code[FL_BB_MAX_OPS];
    uint8_t     len;
    uint8_t     valid;
    uint8_t     has_float_ops;
    char        src[FL_BB_EXPR_CAP];
} fl_bb_user_vm_t;

typedef struct {
    float           dly[FL_BB_DLY_LEN];
    uint32_t        t_cnt;
    float           ph_t;
    float           y_prev;
    float           y_curr;
    float           os_lp;
    float           svf_s1;
    float           svf_s2;
    float           dc_xl, dc_yl;
    float           dc_xr, dc_yr;
    float           rms_env;
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_r_x1, adaa_r_F1;
    flm_hiir_2x_t   hiir_down;
    fl_tpt_smooth_t sm_cut;
    fl_tpt_smooth_t sm_pa;
    fl_tpt_smooth_t sm_pb;
    fl_tpt_smooth_t sm_crush;
    uint8_t         wp;
    uint8_t         inited;
    uint8_t         rsv[2];
} fl_bytebeat_vst_t;

static inline float fl_bb_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) return 0.0f;
    return flm_flush(x);
}

static inline int fl_bb_op_prec(uint8_t op)
{
    switch (op) {
    case FL_BB_OP_SIN: case FL_BB_OP_COS: case FL_BB_OP_TRI: case FL_BB_OP_ABS: case FL_BB_OP_TANH: return 10;
    case FL_BB_OP_NOT: case FL_BB_OP_NEG: return 9;
    case FL_BB_OP_MUL: case FL_BB_OP_DIV: case FL_BB_OP_MOD: return 8;
    case FL_BB_OP_ADD: case FL_BB_OP_SUB: return 7;
    case FL_BB_OP_SHL: case FL_BB_OP_SHR: return 6;
    case FL_BB_OP_LT:  case FL_BB_OP_GT:  case FL_BB_OP_EQ:  return 5;
    case FL_BB_OP_AND: return 4;
    case FL_BB_OP_XOR: return 3;
    case FL_BB_OP_OR:  return 2;
    case FL_BB_OP_TERN: return 1;
    default: return 0;
    }
}

static inline int fl_bb_is_ident_ch(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

static inline int fl_bb_match_fn(const char *s, const char *kw, uint32_t kwlen)
{
    for (uint32_t k = 0u; k < kwlen; k++) {
        char c = s[k];
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if (c != kw[k]) return 0;
    }
    return !fl_bb_is_ident_ch(s[kwlen]);
}

static inline int fl_bb_compile_to(const char *expr, fl_bb_ins_t *out, uint8_t *out_len, uint8_t *out_fops)
{
    uint8_t opstk[32];
    uint32_t nout = 0u, nstk = 0u;
    int expect_val = 1;
    const char *s = expr;
    uint8_t has_f = 0u;

    if (!expr || !expr[0]) return 1;
    while (*s) {
        while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
        if (!*s) break;
        if (expect_val) {
            if (*s == '(') {
                if (nstk >= 32u) return 2;
                opstk[nstk++] = 0xFEu; s++;
            } else if (*s == '~' || *s == '-') {
                if (nstk >= 32u) return 2;
                opstk[nstk++] = (*s == '~') ? FL_BB_OP_NOT : FL_BB_OP_NEG; s++;
            } else if (fl_bb_match_fn(s, "tanh", 4u)) {
                if (nstk >= 32u) return 2;
                opstk[nstk++] = FL_BB_OP_TANH; has_f = 1u; s += 4;
            } else if (fl_bb_match_fn(s, "sin", 3u)) {
                if (nstk >= 32u) return 2;
                opstk[nstk++] = FL_BB_OP_SIN;  has_f = 1u; s += 3;
            } else if (fl_bb_match_fn(s, "cos", 3u)) {
                if (nstk >= 32u) return 2;
                opstk[nstk++] = FL_BB_OP_COS;  has_f = 1u; s += 3;
            } else if (fl_bb_match_fn(s, "tri", 3u)) {
                if (nstk >= 32u) return 2;
                opstk[nstk++] = FL_BB_OP_TRI;  has_f = 1u; s += 3;
            } else if (fl_bb_match_fn(s, "abs", 3u)) {
                if (nstk >= 32u) return 2;
                opstk[nstk++] = FL_BB_OP_ABS;  has_f = 1u; s += 3;
            } else if ((*s == 't' || *s == 'T') && !fl_bb_is_ident_ch(s[1])) {
                if (nout >= FL_BB_MAX_OPS) return 3;
                out[nout].op = FL_BB_OP_T; out[nout].val = 0u; nout++; s++; expect_val = 0;
            } else if (((*s == 'a' || *s == 'A') && !fl_bb_is_ident_ch(s[1])) || ((*s == 'p' || *s == 'P') && s[1] == '1')) {
                if (nout >= FL_BB_MAX_OPS) return 3;
                out[nout].op = FL_BB_OP_PA; out[nout].val = 0u; nout++; s += (*s == 'p' || *s == 'P') ? 2 : 1; expect_val = 0;
            } else if (((*s == 'b' || *s == 'B') && !fl_bb_is_ident_ch(s[1])) || ((*s == 'p' || *s == 'P') && s[1] == '2')) {
                if (nout >= FL_BB_MAX_OPS) return 3;
                out[nout].op = FL_BB_OP_PB; out[nout].val = 0u; nout++; s += (*s == 'p' || *s == 'P') ? 2 : 1; expect_val = 0;
            } else if (((*s == 'c' || *s == 'C') && !fl_bb_is_ident_ch(s[1])) || ((*s == 'p' || *s == 'P') && s[1] == '3')) {
                if (nout >= FL_BB_MAX_OPS) return 3;
                out[nout].op = FL_BB_OP_PC; out[nout].val = 0u; nout++; s += (*s == 'p' || *s == 'P') ? 2 : 1; expect_val = 0;
            } else if (((*s == 'd' || *s == 'D') && !fl_bb_is_ident_ch(s[1])) || ((*s == 'p' || *s == 'P') && s[1] == '4')) {
                if (nout >= FL_BB_MAX_OPS) return 3;
                out[nout].op = FL_BB_OP_PD; out[nout].val = 0u; nout++; s += (*s == 'p' || *s == 'P') ? 2 : 1; expect_val = 0;
            } else if (*s >= '0' && *s <= '9') {
                uint32_t v = 0u;
                if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
                    s += 2;
                    while ((*s >= '0' && *s <= '9') || (*s >= 'a' && *s <= 'f') || (*s >= 'A' && *s <= 'F')) {
                        uint32_t d = (*s <= '9') ? (uint32_t)(*s - '0') :
                                     (*s <= 'F') ? (uint32_t)(*s - 'A' + 10) : (uint32_t)(*s - 'a' + 10);
                        v = (v << 4) | d; s++;
                    }
                } else {
                    while (*s >= '0' && *s <= '9') { v = v * 10u + (uint32_t)(*s - '0'); s++; }
                }
                if (nout >= FL_BB_MAX_OPS) return 3;
                out[nout].op = FL_BB_OP_CONST; out[nout].val = v; nout++; expect_val = 0;
            } else {
                return 4;
            }
        } else {
            uint8_t op = 0xFFu;
            if (*s == ')') {
                s++;
                while (nstk > 0u && opstk[nstk - 1u] != 0xFEu) {
                    if (nout >= FL_BB_MAX_OPS) return 3;
                    out[nout].op = opstk[--nstk]; out[nout].val = 0u; nout++;
                }
                if (nstk == 0u) return 5;
                nstk--;
                if (nstk > 0u && opstk[nstk - 1u] >= FL_BB_OP_SIN && opstk[nstk - 1u] <= FL_BB_OP_TANH) {
                    if (nout >= FL_BB_MAX_OPS) return 3;
                    out[nout].op = opstk[--nstk]; out[nout].val = 0u; nout++;
                }
                continue;
            }
            if (*s == '?') {
                while (nstk > 0u && opstk[nstk - 1u] != 0xFEu && opstk[nstk - 1u] != 0xFDu && fl_bb_op_prec(opstk[nstk - 1u]) > 1) {
                    if (nout >= FL_BB_MAX_OPS) return 3;
                    out[nout].op = opstk[--nstk]; out[nout].val = 0u; nout++;
                }
                if (nstk >= 32u) return 2;
                opstk[nstk++] = 0xFDu; s++; expect_val = 1; continue;
            }
            if (*s == ':') {
                while (nstk > 0u && opstk[nstk - 1u] != 0xFDu && opstk[nstk - 1u] != 0xFEu) {
                    if (nout >= FL_BB_MAX_OPS) return 3;
                    out[nout].op = opstk[--nstk]; out[nout].val = 0u; nout++;
                }
                if (nstk == 0u || opstk[nstk - 1u] != 0xFDu) return 9;
                opstk[nstk - 1u] = FL_BB_OP_TERN; s++; expect_val = 1; continue;
            }
            if (s[0] == '<' && s[1] == '<') { op = FL_BB_OP_SHL; s += 2; }
            else if (s[0] == '>' && s[1] == '>') { op = FL_BB_OP_SHR; s += 2; }
            else if (s[0] == '=' && s[1] == '=') { op = FL_BB_OP_EQ;  s += 2; }
            else if (*s == '<') { op = FL_BB_OP_LT;  s++; }
            else if (*s == '>') { op = FL_BB_OP_GT;  s++; }
            else if (*s == '+') { op = FL_BB_OP_ADD; s++; }
            else if (*s == '-') { op = FL_BB_OP_SUB; s++; }
            else if (*s == '*') { op = FL_BB_OP_MUL; s++; }
            else if (*s == '/') { op = FL_BB_OP_DIV; s++; }
            else if (*s == '%') { op = FL_BB_OP_MOD; s++; }
            else if (*s == '&') { op = FL_BB_OP_AND; s++; }
            else if (*s == '|') { op = FL_BB_OP_OR;  s++; }
            else if (*s == '^') { op = FL_BB_OP_XOR; s++; }
            else return 6;
            while (nstk > 0u && opstk[nstk - 1u] != 0xFEu && opstk[nstk - 1u] != 0xFDu &&
                   fl_bb_op_prec(opstk[nstk - 1u]) >= fl_bb_op_prec(op)) {
                if (nout >= FL_BB_MAX_OPS) return 3;
                out[nout].op = opstk[--nstk]; out[nout].val = 0u; nout++;
            }
            if (nstk >= 32u) return 2;
            opstk[nstk++] = op; expect_val = 1;
        }
    }
    if (expect_val || nout == 0u) return 7;
    while (nstk > 0u) {
        if (opstk[nstk - 1u] == 0xFEu || opstk[nstk - 1u] == 0xFDu) return 8;
        if (nout >= FL_BB_MAX_OPS) return 3;
        out[nout].op = opstk[--nstk]; out[nout].val = 0u; nout++;
    }
    *out_len = (uint8_t)nout;
    *out_fops = has_f;
    return 0;
}

static inline uint32_t fl_bb_eval_user_vm_ex(const fl_bb_user_vm_t *vm, uint32_t t,
                                            uint32_t pa, uint32_t pb, uint32_t pc, uint32_t pd)
{
    uint32_t stk[16];
    int sp = 0;
    if (!vm || !vm->valid)
        return t * ((t >> 12 | t >> 8) & 63u & (t >> 4));
    for (uint32_t k = 0u; k < vm->len; k++) {
        uint8_t op = vm->code[k].op;
        if (op == FL_BB_OP_CONST) { if (sp < 16) stk[sp++] = vm->code[k].val; }
        else if (op == FL_BB_OP_T)  { if (sp < 16) stk[sp++] = t; }
        else if (op == FL_BB_OP_PA) { if (sp < 16) stk[sp++] = pa; }
        else if (op == FL_BB_OP_PB) { if (sp < 16) stk[sp++] = pb; }
        else if (op == FL_BB_OP_PC) { if (sp < 16) stk[sp++] = pc; }
        else if (op == FL_BB_OP_PD) { if (sp < 16) stk[sp++] = pd; }
        else if (op == FL_BB_OP_NOT && sp >= 1) stk[sp - 1] = ~stk[sp - 1];
        else if (op == FL_BB_OP_NEG && sp >= 1) stk[sp - 1] = 0u - stk[sp - 1];
        else if (op == FL_BB_OP_SIN && sp >= 1) stk[sp - 1] = (uint32_t)(int32_t)(flm_sin_turns((float)stk[sp - 1] * (1.0f / 256.0f)) * 127.0f + 128.0f);
        else if (op == FL_BB_OP_COS && sp >= 1) stk[sp - 1] = (uint32_t)(int32_t)(flm_sin_turns((float)stk[sp - 1] * (1.0f / 256.0f) + 0.25f) * 127.0f + 128.0f);
        else if (op == FL_BB_OP_TRI && sp >= 1) {
            float p0 = (float)(stk[sp - 1] & 255u) * (1.0f / 256.0f);
            float tr = (p0 < 0.5f) ? (p0 * 4.0f - 1.0f) : (3.0f - p0 * 4.0f);
            stk[sp - 1] = (uint32_t)(int32_t)(tr * 127.0f + 128.0f);
        } else if (op == FL_BB_OP_ABS && sp >= 1) {
            uint32_t uv = stk[sp - 1];
            stk[sp - 1] = ((int32_t)uv < 0) ? (0u - uv) : uv;
        } else if (op == FL_BB_OP_TANH && sp >= 1) {
            float x = ((float)(stk[sp - 1] & 255u) - 127.5f) * (1.0f / 64.0f);
            stk[sp - 1] = (uint32_t)(int32_t)(flm_tanhf(x) * 127.0f + 128.0f);
        } else if (op == FL_BB_OP_TERN && sp >= 3) {
            uint32_t fval = stk[--sp], tval = stk[--sp], cond = stk[sp - 1];
            stk[sp - 1] = cond ? tval : fval;
        } else if (sp >= 2) {
            uint32_t rhs = stk[--sp], lhs = stk[sp - 1];
            switch (op) {
            case FL_BB_OP_ADD: stk[sp - 1] = lhs + rhs; break;
            case FL_BB_OP_SUB: stk[sp - 1] = lhs - rhs; break;
            case FL_BB_OP_MUL: stk[sp - 1] = lhs * rhs; break;
            case FL_BB_OP_DIV: stk[sp - 1] = rhs ? (lhs / rhs) : 0u; break;
            case FL_BB_OP_MOD: stk[sp - 1] = rhs ? (lhs % rhs) : 0u; break;
            case FL_BB_OP_AND: stk[sp - 1] = lhs & rhs; break;
            case FL_BB_OP_OR:  stk[sp - 1] = lhs | rhs; break;
            case FL_BB_OP_XOR: stk[sp - 1] = lhs ^ rhs; break;
            case FL_BB_OP_SHL: stk[sp - 1] = lhs << (rhs & 31u); break;
            case FL_BB_OP_SHR: stk[sp - 1] = lhs >> (rhs & 31u); break;
            case FL_BB_OP_LT:  stk[sp - 1] = (lhs < rhs) ? 1u : 0u; break;
            case FL_BB_OP_GT:  stk[sp - 1] = (lhs > rhs) ? 1u : 0u; break;
            case FL_BB_OP_EQ:  stk[sp - 1] = (lhs == rhs) ? 1u : 0u; break;
            default: break;
            }
        }
    }
    return sp > 0 ? stk[sp - 1] : 0u;
}

static inline float fl_bb_eval_user_vm_f32(const fl_bb_user_vm_t *vm, uint32_t t,
                                           uint32_t pa, uint32_t pb, uint32_t pc, uint32_t pd)
{
    float stk[16];
    int sp = 0;
    if (!vm || !vm->valid)
        return (((t * ((t >> 12 | t >> 8) & 63u & (t >> 4))) & 255u) - 127.5f) * (1.0f / 128.0f);
    for (uint32_t k = 0u; k < vm->len; k++) {
        uint8_t op = vm->code[k].op;
        if (op == FL_BB_OP_CONST) { if (sp < 16) stk[sp++] = (float)vm->code[k].val; }
        else if (op == FL_BB_OP_T)  { if (sp < 16) stk[sp++] = (float)(t & 0xFFFFu); }
        else if (op == FL_BB_OP_PA) { if (sp < 16) stk[sp++] = (float)pa; }
        else if (op == FL_BB_OP_PB) { if (sp < 16) stk[sp++] = (float)pb; }
        else if (op == FL_BB_OP_PC) { if (sp < 16) stk[sp++] = (float)pc; }
        else if (op == FL_BB_OP_PD) { if (sp < 16) stk[sp++] = (float)pd; }
        else if (op == FL_BB_OP_NOT && sp >= 1) stk[sp - 1] = (float)(~((uint32_t)(int32_t)stk[sp - 1]) & 255u);
        else if (op == FL_BB_OP_NEG && sp >= 1) stk[sp - 1] = -stk[sp - 1];
        else if (op == FL_BB_OP_SIN && sp >= 1) stk[sp - 1] = flm_sin_turns(stk[sp - 1] * (1.0f / 256.0f)) * 127.0f;
        else if (op == FL_BB_OP_COS && sp >= 1) stk[sp - 1] = flm_sin_turns(stk[sp - 1] * (1.0f / 256.0f) + 0.25f) * 127.0f;
        else if (op == FL_BB_OP_TRI && sp >= 1) {
            float p0 = stk[sp - 1] * (1.0f / 256.0f);
            p0 -= flm_floorf(p0);
            stk[sp - 1] = ((p0 < 0.5f) ? (p0 * 4.0f - 1.0f) : (3.0f - p0 * 4.0f)) * 127.0f;
        } else if (op == FL_BB_OP_ABS && sp >= 1) stk[sp - 1] = stk[sp - 1] < 0.0f ? -stk[sp - 1] : stk[sp - 1];
        else if (op == FL_BB_OP_TANH && sp >= 1) stk[sp - 1] = flm_tanhf(stk[sp - 1] * (1.0f / 64.0f)) * 127.0f;
        else if (op == FL_BB_OP_TERN && sp >= 3) {
            float fval = stk[--sp], tval = stk[--sp], cond = stk[sp - 1];
            stk[sp - 1] = (cond != 0.0f) ? tval : fval;
        } else if (sp >= 2) {
            float rhs = stk[--sp], lhs = stk[sp - 1];
            switch (op) {
            case FL_BB_OP_ADD: stk[sp - 1] = lhs + rhs; break;
            case FL_BB_OP_SUB: stk[sp - 1] = lhs - rhs; break;
            case FL_BB_OP_MUL: stk[sp - 1] = lhs * rhs; break;
            case FL_BB_OP_DIV: stk[sp - 1] = (rhs > 0.5f || rhs < -0.5f) ? (lhs / rhs) : 0.0f; break;
            case FL_BB_OP_MOD: {
                float lc = (lhs > 2147483520.0f) ? 2147483520.0f : ((lhs < -2147483520.0f) ? -2147483520.0f : lhs);
                float rc = (rhs > 2147483520.0f) ? 2147483520.0f : ((rhs < -2147483520.0f) ? -2147483520.0f : rhs);
                int32_t li = (int32_t)lc;
                int32_t ri = (int32_t)rc;
                stk[sp - 1] = (ri == 0 || ri == -1) ? 0.0f : (float)(li % ri);
                break;
            }
            case FL_BB_OP_AND: stk[sp - 1] = (float)(((uint32_t)(int32_t)lhs) & ((uint32_t)(int32_t)rhs)); break;
            case FL_BB_OP_OR:  stk[sp - 1] = (float)(((uint32_t)(int32_t)lhs) | ((uint32_t)(int32_t)rhs)); break;
            case FL_BB_OP_XOR: stk[sp - 1] = (float)(((uint32_t)(int32_t)lhs) ^ ((uint32_t)(int32_t)rhs)); break;
            case FL_BB_OP_SHL: stk[sp - 1] = (float)(((uint32_t)(int32_t)lhs) << (((uint32_t)(int32_t)rhs) & 15u)); break;
            case FL_BB_OP_SHR: stk[sp - 1] = (float)(((uint32_t)(int32_t)lhs) >> (((uint32_t)(int32_t)rhs) & 15u)); break;
            case FL_BB_OP_LT:  stk[sp - 1] = (lhs < rhs) ? 1.0f : 0.0f; break;
            case FL_BB_OP_GT:  stk[sp - 1] = (lhs > rhs) ? 1.0f : 0.0f; break;
            case FL_BB_OP_EQ:  stk[sp - 1] = (lhs == rhs) ? 1.0f : 0.0f; break;
            default: break;
            }
        }
    }
    if (sp <= 0) return 0.0f;
    float r = stk[sp - 1] * (1.0f / 128.0f);
    if (!(r >= -16.0f && r <= 16.0f)) return 0.0f;
    return flm_tanhf(r * 0.85f);
}

static inline float fl_bb_eval(const fl_bb_user_vm_t *vm, uint8_t out_mode,
                               uint32_t t, uint32_t formula, uint32_t pa, uint32_t pb, uint32_t mask_v)
{
    uint32_t v = 0u;
    uint32_t a1 = (pa >> 4) & 7u;
    uint32_t b1 = (pb >> 4) & 7u;
    uint32_t a4 = (pa >> 3) & 15u;
    uint32_t b4 = (pb >> 3) & 15u;

    if (formula == 16u) {
        if (out_mode == FL_BB_OUT_FLOAT || (vm && vm->has_float_ops))
            return fl_bb_eval_user_vm_f32(vm, t, pa, pb, mask_v, 64u);
        v = fl_bb_eval_user_vm_ex(vm, t, pa, pb, mask_v, 64u);
    } else switch (formula & 15u) {
    case 0:
        v = t * (((t >> 12) | (t >> (8u + (a1 & 3u)))) & ((47u + b4) & (t >> 4)));
        v = (v & 255u) ^ ((t << 1) & 128u);
        break;
    case 1:
        v = (t & (t >> (4u + (a1 & 3u)))) * (1u + (b1 & 3u));
        v += (t & 255u) >> 1;
        break;
    case 2:
        v = ((t ^ (t >> (2u + (a1 & 3u)))) + ((t >> 1) & (t >> (5u + (b1 & 3u))))) ^ ((t << 1) & 0x7Fu);
        break;
    case 3:
        v = ((t * (3u + a1)) & (t >> (5u + (b1 & 3u)))) | ((t & 255u) >> (1u + (a1 & 1u)));
        break;
    case 4:
        v = (t * (((t >> 9) | (t >> 13)) & (9u + a4))) ^ ((t * 2u) & (128u + (pb & 127u)));
        break;
    case 5:
        v = (((t >> 4) * (t >> (2u + (a1 & 3u)))) ^ (t * (3u + b1))) + (t & 127u);
        break;
    case 6:
        v = (((t >> (1u + (a1 & 1u))) ^ (t >> (3u + (b1 & 3u)))) * ((t & 64u) ? 3u : 1u)) + (t & 255u);
        break;
    case 7:
        v = t + (((t & 255u) >> (a1 & 3u)) * ((t >> (5u + (b1 & 3u))) & 15u));
        break;
    case 8:
        v = ((t * ((5u + (a4 & 7u)) & (t >> (4u + (b1 & 3u))))) | (t >> 2)) + ((t >> 1) & 127u);
        break;
    case 9:
        v = (t * (1u + ((t >> 8) & a1))) ^ ((t >> 3) + (pb << 1));
        v = (v & 255u) ^ ((t * 2u) & 255u);
        break;
    case 10:
        v = (((t * (3u + a1)) ^ (t * (5u + b1))) >> 2) + ((t & 255u) >> 2);
        break;
    case 11:
        v = (((t >> (a1 & 3u)) + (t >> (3u + (b1 & 3u)))) & ((t >> 2) ^ (t >> 6))) + ((t & 255u) >> 1);
        break;
    case 12:
        v = (((t * (t >> (7u + (a1 & 3u)))) ^ (t >> (2u + (b1 & 3u)))) & ((t >> 9) | 127u)) ^ (t & 255u);
        break;
    case 13:
        v = (t * ((36u + a4) & (t >> (8u + (b1 & 3u))))) ^ (t >> 4) ^ (t & 255u);
        break;
    case 14:
        v = ((t & 255u) ^ ((t >> 1) & (96u + pa))) + (((t * 2u) & 255u) ^ (pb << 1));
        break;
    case 15:
    default:
        v = (((t * (t >> 11)) ^ ((t + pa) * (t >> 6))) | (t >> (4u + (b1 & 3u)))) + (t & 191u);
        break;
    }

    uint32_t b = v & 0xFFu;
    if (mask_v > 0u) {
        uint32_t drop = (mask_v >> 2) & 0x3Cu;
        uint32_t xorm = (mask_v << 1) & 0x7Eu;
        b = ((b & (~drop | 0x81u)) ^ xorm) & 0xFFu;
    }
    if (out_mode == FL_BB_OUT_SBYTE) {
        int8_t sb = (int8_t)(b & 0xFFu);
        return (float)sb * (1.0f / 128.0f);
    }
    return ((float)b - 127.5f) * (1.0f / 128.0f);
}

static inline void fl_bytebeat_note_on(fl_bytebeat_vst_t *vs, const int16_t p[8],
                                       const fl_bb_user_vm_t *vm, uint8_t out_mode,
                                       uint32_t voice_idx, uint32_t age)
{
    memset(vs, 0, sizeof(*vs));
    flm_hiir_2x_init(&vs->hiir_down);
    vs->t_cnt = 0x1240u + (voice_idx & 7u) * 0x140u + ((age & 15u) << 4);
    vs->ph_t = (float)(voice_idx & 7u) * 0.125f;
    vs->rms_env = 0.25f;
    vs->inited = 1u;

    uint32_t formula = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_BB_FORMULA_N - 1);
    uint32_t mask_v  = (uint32_t)flm_clampi(p[2], 0, 127);
    uint32_t pa      = (uint32_t)flm_clampi(p[3], 0, 127);
    uint32_t pb      = (uint32_t)flm_clampi(p[4], 0, 127);
    vs->y_prev = fl_bb_eval(vm, out_mode, vs->t_cnt - 1u, formula, pa, pb, mask_v);
    vs->y_curr = fl_bb_eval(vm, out_mode, vs->t_cnt,      formula, pa, pb, mask_v);

    fl_tpt_smooth_snap(&vs->sm_pa,    (float)pa);
    fl_tpt_smooth_snap(&vs->sm_pb,    (float)pb);
    fl_tpt_smooth_snap(&vs->sm_cut,   (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&vs->sm_crush, (float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f));
}

static inline void fl_bytebeat_render_f32(fl_bytebeat_vst_t *vs, const int16_t p[8], float fs,
                                          const fl_bb_user_vm_t *vm, uint8_t out_mode,
                                          uint8_t clk_mode, uint32_t chaos_m, float bpm,
                                          uint32_t voice_idx, float dt_fs_in,
                                          float shape_mod, float cut_mod, uint8_t is_mono,
                                          float amp0, float amp1, float vfs_norm,
                                          float *out_l, float *out_r, uint32_t n)
{
    if (!out_l || !out_r || n == 0u) return;
    float inv_fs = 1.0f / fs;
    float inv_2fs = 0.5f * inv_fs;

    uint32_t formula  = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_BB_FORMULA_N - 1);
    int32_t  rate_raw = flm_clampi(p[1], -64, 63);
    uint32_t mask_v   = (uint32_t)flm_clampi(p[2], 0, 127);

    float pa_tgt    = flm_clampf((float)flm_clampi(p[3], 0, 127) + shape_mod, 0.0f, 127.0f);
    float pb_tgt    = flm_clampf((float)flm_clampi(p[4], 0, 127), 0.0f, 127.0f);
    float cut_tgt   = flm_clampf((float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f) + cut_mod, 0.0f, 1.25f);
    float crush_tgt = flm_clampf((float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float stereo01  = is_mono ? 0.0f : ((float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f));

    float dt_fs = flm_clampf(dt_fs_in, 1e-5f, 0.42f);
    float f0_hz = dt_fs * fs;

    int32_t ar = rate_raw < 0 ? -rate_raw : rate_raw;
    float rate_oct = (ar <= 2) ? 0.0f : ((float)rate_raw * (2.0f / 63.0f));
    float rate_mul = flm_exp2f(rate_oct);
    float eff_hz = f0_hz * 256.0f * rate_mul;
    if (clk_mode == FL_BB_CLK_LOCK) eff_hz = 8000.0f * rate_mul;
    else if (clk_mode == FL_BB_CLK_11K) eff_hz = 11025.0f * rate_mul;
    else if (clk_mode == FL_BB_CLK_SYNC) eff_hz = 8000.0f * (flm_clampf(bpm, 40.0f, 240.0f) / 120.0f) * rate_mul;
    float dt_t_os = flm_clampf(eff_hz * inv_2fs, 0.01f, 32.0f);

    float g_sm = fl_tpt_smooth_G(80.0f, fs);
    float d_amp = (amp1 - amp0) / (float)n;
    float vfs_scale = vfs_norm * 0.230f;
    float pan_sgn = (voice_idx & 1u) ? 1.0f : -1.0f;

    for (uint32_t i = 0u; i < n; i++) {
        float pa_cur    = fl_tpt_smooth_step(&vs->sm_pa,    pa_tgt,    g_sm);
        float pb_cur    = fl_tpt_smooth_step(&vs->sm_pb,    pb_tgt,    g_sm);
        float cut_cur   = flm_clampf(fl_tpt_smooth_step(&vs->sm_cut, cut_tgt, g_sm), 0.0f, 1.25f);
        float crush_cur = fl_tpt_smooth_step(&vs->sm_crush, crush_tgt, g_sm);

        uint32_t pa_i = (uint32_t)flm_clampf(pa_cur + 0.5f, 0.0f, 127.0f);
        uint32_t pb_i = (uint32_t)flm_clampf(pb_cur + 0.5f, 0.0f, 127.0f);

        float os_out[2];
        float lp_a = 0.22f + 0.68f * (1.0f - crush_cur);
        for (uint32_t s = 0u; s < 2u; s++) {
            vs->ph_t += dt_t_os;
            if (vs->ph_t >= 1.0f) {
                uint32_t steps = (uint32_t)flm_floorf(vs->ph_t);
                vs->ph_t -= (float)steps;
                if (steps > 1u) {
                    vs->t_cnt += steps - 1u;
                    vs->y_prev = fl_bb_eval(vm, out_mode, vs->t_cnt, formula, pa_i, pb_i, mask_v);
                    vs->t_cnt++;
                    uint32_t teval = vs->t_cnt;
                    if (chaos_m > 0u) {
                        uint32_t h = (teval * 2654435761u) >> 24;
                        if (h < chaos_m) teval ^= (1u << (h & 7u));
                    }
                    vs->y_curr = fl_bb_eval(vm, out_mode, teval, formula, pa_i, pb_i, mask_v);
                } else {
                    vs->t_cnt++;
                    vs->y_prev = vs->y_curr;
                    uint32_t teval = vs->t_cnt;
                    if (chaos_m > 0u) {
                        uint32_t h = (teval * 2654435761u) >> 24;
                        if (h < chaos_m) teval ^= (1u << (h & 7u));
                    }
                    vs->y_curr = fl_bb_eval(vm, out_mode, teval, formula, pa_i, pb_i, mask_v);
                }
            }
            float raw_os = vs->y_curr + crush_cur * ((vs->y_prev + vs->ph_t * (vs->y_curr - vs->y_prev)) - vs->y_curr);
            vs->os_lp += lp_a * (raw_os - vs->os_lp);
            os_out[s] = (1.0f - 0.55f * crush_cur) * raw_os + (0.55f * crush_cur) * vs->os_lp;
        }

        float wave_1x = flm_hiir_2x_down(&vs->hiir_down, os_out[0], os_out[1]);

        float dc_pre = wave_1x - vs->dc_xl + 0.9950f * vs->dc_yl;
        vs->dc_xl = wave_1x; vs->dc_yl = dc_pre;

        float fc_min = flm_clampf(f0_hz * 1.85f, 120.0f, 4800.0f);
        float fc_svf = flm_clampf(fc_min * flm_exp2f(cut_cur * 5.2f), 110.0f, fs * 0.42f);
        float g_svf  = flm_tanf(FLM_PI * fc_svf * inv_fs);
        float a1 = 1.0f / (1.0f + g_svf * (g_svf + 0.85f));
        float a2 = g_svf * a1;
        float a3 = g_svf * a2;
        float v3 = dc_pre - vs->svf_s2;
        float v1 = a1 * vs->svf_s1 + a2 * v3;
        float v2 = vs->svf_s2 + a2 * vs->svf_s1 + a3 * v3;
        vs->svf_s1 = flm_clampf(2.0f * v1 - vs->svf_s1, -6.0f, 6.0f);
        vs->svf_s2 = flm_clampf(2.0f * v2 - vs->svf_s2, -6.0f, 6.0f);
        float flt_sig = v2;

        vs->rms_env += 0.00085f * (flt_sig * flt_sig - vs->rms_env);
        float rms_cur = flm_sqrtf(vs->rms_env > 1e-5f ? vs->rms_env : 1e-5f);
        float agc_g = flm_clampf(0.68f / (0.075f + rms_cur), 0.70f, 3.20f);
        float y_mid = flt_sig * agc_g;

        vs->dly[vs->wp] = y_mid;
        uint8_t tap_off = (uint8_t)(17u + ((voice_idx * 5u + (pa_i & 7u)) & 31u));
        uint8_t rp = (uint8_t)((vs->wp + FL_BB_DLY_LEN - tap_off) & (FL_BB_DLY_LEN - 1u));
        float dly_tap = vs->dly[rp];
        vs->wp = (uint8_t)((vs->wp + 1u) & (FL_BB_DLY_LEN - 1u));

        float y_side = (dly_tap - y_mid) * stereo01 * 0.44f * pan_sgn;
        float in_l = y_mid + y_side;
        float in_r = y_mid - y_side;

        float dcr = in_r - vs->dc_xr + 0.9960f * vs->dc_yr;
        vs->dc_xr = in_r; vs->dc_yr = dcr;

        float sat_l = flm_tanh_adaa1(in_l * 2.50f, &vs->adaa_l_x1, &vs->adaa_l_F1);
        float sat_r = flm_tanh_adaa1(dcr  * 2.50f, &vs->adaa_r_x1, &vs->adaa_r_F1);

        float amp_cur = amp0 + d_amp * (float)i;
        float g_voice = amp_cur * vfs_scale;
        out_l[i] += flm_clampf(sat_l * g_voice, -0.50f, 0.50f);
        out_r[i] += flm_clampf(sat_r * g_voice, -0.50f, 0.50f);
    }

    vs->os_lp   = fl_bb_flushf(vs->os_lp);
    vs->svf_s1  = fl_bb_flushf(vs->svf_s1);
    vs->svf_s2  = fl_bb_flushf(vs->svf_s2);
    vs->dc_xl   = fl_bb_flushf(vs->dc_xl); vs->dc_yl = fl_bb_flushf(vs->dc_yl);
    vs->dc_xr   = fl_bb_flushf(vs->dc_xr); vs->dc_yr = fl_bb_flushf(vs->dc_yr);
    vs->rms_env = fl_bb_flushf(vs->rms_env);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_BYTEBEAT_KERNEL_H */
