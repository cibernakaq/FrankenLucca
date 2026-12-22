/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.30 SYNTH-DSL — Live-Coding DSP Graph Language (Glicol / Faust-Mini style)
 * Compiles human-readable pipe expressions into compact zero-heap float32 bytecode
 * evaluated polyphonically across #63 USER DSP (mode UDSP_SCRIPT = 8):
 *
 *   saw(f0) * 0.6 + tri(f0 * 0.5) * 0.4
 *     >> fold(1.0 + p1 * 4.0)
 *     >> lpf(200 + env * 3800 * p2, 0.35 + p3 * 0.55)
 *     >> tanh(1.2 + p4 * 2.0) * env * vel
 *
 * Supported generators: sin(f), saw(f), tri(f), sqr(f), pulse(f, pw), noise(), pm(f, mod)
 * Supported processors: lpf(cut, res), hpf(cut, res), bpf(cut, res),
 *                       fold(amt), tanh(drv), clip(lvl), comb(ms, fb), gain(g)
 * Live variables: f0, vel, env, lfo, modw, at, p1..p8 (mapped to USER DSP P_E1..P_E7 & SHAPE/CUT)
 *
 * Zero heap allocations, zero Android/JNI/Windows headers.
 */
#ifndef UNLEASHED_UL_SYNTH_DSL_H
#define UNLEASHED_UL_SYNTH_DSL_H

#include <stdint.h>

#define UL_SDSL_MAX_OPS   64u
#define UL_SDSL_MAX_CONST 32u
#define UL_SDSL_MAX_STATE  8u
#define UL_SDSL_MAX_STACK 16u
#define UL_SDSL_MAX_SRC   512u
#define UL_SDSL_N_FACTORY  6u

enum {
    SDSL_OP_CONST = 0,
    SDSL_OP_VAR,
    SDSL_OP_ADD,
    SDSL_OP_SUB,
    SDSL_OP_MUL,
    SDSL_OP_DIV,
    SDSL_OP_NEG,
    SDSL_OP_SIN,
    SDSL_OP_SAW,
    SDSL_OP_TRI,
    SDSL_OP_SQR,
    SDSL_OP_PULSE,
    SDSL_OP_NOISE,
    SDSL_OP_PM,
    SDSL_OP_LPF,
    SDSL_OP_HPF,
    SDSL_OP_BPF,
    SDSL_OP_FOLD,
    SDSL_OP_TANH,
    SDSL_OP_CLIP,
    SDSL_OP_COMB,
    SDSL_OP_GAIN
};

enum {
    SDSL_VAR_F0 = 0,
    SDSL_VAR_VEL,
    SDSL_VAR_ENV,
    SDSL_VAR_LFO,
    SDSL_VAR_MODW,
    SDSL_VAR_AT,
    SDSL_VAR_P1,
    SDSL_VAR_P2,
    SDSL_VAR_P3,
    SDSL_VAR_P4,
    SDSL_VAR_P5,
    SDSL_VAR_P6,
    SDSL_VAR_P7,
    SDSL_VAR_P8,
    SDSL_VAR_PI
};

typedef struct {
    uint8_t op;
    uint8_t arg;   /* var id, const idx, or state slot */
    uint8_t aux;   /* secondary slot or arg count */
    uint8_t pad;
} ul_sdsl_ins_t;

typedef struct {
    ul_sdsl_ins_t ops[UL_SDSL_MAX_OPS];
    float         consts[UL_SDSL_MAX_CONST];
    uint16_t      n_ops;
    uint16_t      n_consts;
    uint8_t       n_state;
    uint8_t       valid;
    uint32_t      hash;
} ul_sdsl_prog_t;

typedef struct {
    float    ph[UL_SDSL_MAX_STATE];
    float    s1[UL_SDSL_MAX_STATE];
    float    s2[UL_SDSL_MAX_STATE];
    float    comb_buf[4][128];
    uint16_t comb_pos[4];
    uint32_t rng;
} ul_sdsl_vstate_t;

typedef struct {
    int      ok;
    uint32_t line;
    uint32_t n_ops;
    char     error[96];
} ul_sdsl_res_t;

#endif /* UNLEASHED_UL_SYNTH_DSL_H */
