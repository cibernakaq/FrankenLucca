/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.35 Step Modifiers & Stochastic Chains (ED_CRV op 100).
 * Pure portable C11, zero heap, zero locks.
 */
#ifndef UL_STEP_MOD_H
#define UL_STEP_MOD_H

#include <stdint.h>
#include <string.h>

enum {
    UL_SMOD_NONE       = 0,
    UL_SMOD_JUMP_TO    = 1, /* param = target step (0..127 -> mod len) */
    UL_SMOD_HOLD_PULSE = 2, /* param = repeat pulse count (1..8) */
    UL_SMOD_SKIP       = 3, /* skip this step deterministically */
    UL_SMOD_RESET_LOOP = 4, /* jump back to step 0 */
    UL_SMOD_RECUR_4B   = 5, /* param = 4-bit bar mask (0x1..0xF) */
    UL_SMOD_INTERVAL   = 6, /* param = signed offset +12 (0..24 -> -12..+12 st) */
    UL_SMOD_VEL_RAMP   = 7, /* param = velocity ramp delta +64 (0..127 -> -64..+63) */
    UL_SMOD_OCT_BOUNCE = 8, /* alternate 0 / +12 / -12 st across passes */
    UL_SMOD_COUNT      = 9
};

#define UL_SCHAIN_MAX 16u

typedef struct {
    uint16_t src_step;    /* 0..1023 */
    uint16_t dst_step;    /* 0..1023 */
    int8_t   delta_prob;  /* -100..+100 applied to dst_step chance when src fires */
    uint8_t  alt_note;    /* 0 = unchanged, 1..127 = alternate note override */
    uint8_t  active;      /* 0/1 */
    uint8_t  armed;       /* runtime: 1 if src fired on previous pass */
} ul_stoch_chain_t;

typedef struct {
    /* Packed modifier per step: low 4 bits = type, upper 12 bits = param */
    uint16_t mod[8][1024];
    uint8_t  pass_cnt[8];
    uint8_t  hold_rem[8];
    ul_stoch_chain_t chains[8][UL_SCHAIN_MAX];
} ul_step_mod_state_t;

static ul_step_mod_state_t ul_smod;

static inline void ul_smod_reset(void)
{
    memset(&ul_smod, 0, sizeof(ul_smod));
}

static inline void ul_smod_set(uint32_t ti, uint32_t step10, uint8_t type, uint16_t param)
{
    if (ti >= 8u || step10 >= 1024u) return;
    if (type >= UL_SMOD_COUNT) type = UL_SMOD_NONE;
    ul_smod.mod[ti][step10] = (uint16_t)((type & 0x0Fu) | ((param & 0x0FFFu) << 4));
}

static inline uint8_t ul_smod_get_type(uint32_t ti, uint32_t step10)
{
    if (ti >= 8u || step10 >= 1024u) return 0u;
    return (uint8_t)(ul_smod.mod[ti][step10] & 0x0Fu);
}

static inline uint16_t ul_smod_get_param(uint32_t ti, uint32_t step10)
{
    if (ti >= 8u || step10 >= 1024u) return 0u;
    return (uint16_t)(ul_smod.mod[ti][step10] >> 4);
}

static inline void ul_schain_set(uint32_t ti, uint32_t slot, uint16_t src, uint16_t dst,
                                 int8_t dprob, uint8_t alt_note, uint8_t active)
{
    if (ti >= 8u || slot >= UL_SCHAIN_MAX) return;
    ul_stoch_chain_t *c = &ul_smod.chains[ti][slot];
    c->src_step = (uint16_t)(src & 1023u);
    c->dst_step = (uint16_t)(dst & 1023u);
    c->delta_prob = dprob;
    c->alt_note = (uint8_t)(alt_note & 127u);
    c->active = active ? 1u : 0u;
    c->armed = 0u;
}

/* Evaluate step modifier for (ti, step). Returns:
 *   0 = play normally, 1 = skip step, 2 = redirect next step index via *jump_out */
static inline int ul_smod_eval(uint32_t ti, uint32_t step10, uint32_t slen,
                               int32_t *note_io, int32_t *vel_io, int32_t *prob_io,
                               uint32_t *jump_out)
{
    if (ti >= 8u || step10 >= 1024u) return 0;
    if (slen == 0u) slen = 1u;

    /* Apply armed Stochastic Chains targeting this step */
    for (uint32_t i = 0u; i < UL_SCHAIN_MAX; i++) {
        ul_stoch_chain_t *c = &ul_smod.chains[ti][i];
        if (c->active && c->armed && c->dst_step == (uint16_t)step10) {
            if (prob_io) {
                int32_t p = *prob_io + (int32_t)c->delta_prob;
                *prob_io = p < 0 ? 0 : (p > 100 ? 100 : p);
            }
            if (note_io && c->alt_note > 0u)
                *note_io = (int32_t)c->alt_note;
            c->armed = 0u;
        }
    }

    uint16_t raw = ul_smod.mod[ti][step10];
    uint8_t type = (uint8_t)(raw & 0x0Fu);
    uint16_t param = (uint16_t)(raw >> 4);
    uint8_t pass = ul_smod.pass_cnt[ti];

    switch (type) {
    case UL_SMOD_SKIP:
        return 1;
    case UL_SMOD_RESET_LOOP:
        if (jump_out) *jump_out = 0u;
        return 2;
    case UL_SMOD_JUMP_TO:
        if (jump_out) *jump_out = (uint32_t)(param % slen);
        return 2;
    case UL_SMOD_HOLD_PULSE:
        if (ul_smod.hold_rem[ti] == 0u) {
            ul_smod.hold_rem[ti] = (uint8_t)((param & 7u) ? (param & 7u) : 1u);
        }
        if (ul_smod.hold_rem[ti] > 1u) {
            ul_smod.hold_rem[ti]--;
            if (jump_out) *jump_out = step10;
            return 2;
        }
        ul_smod.hold_rem[ti] = 0u;
        return 0;
    case UL_SMOD_RECUR_4B: {
        uint8_t mask = (uint8_t)(param & 0x0Fu);
        if (mask && !((mask >> (pass & 3u)) & 1u))
            return 1;
        return 0;
    }
    case UL_SMOD_INTERVAL:
        if (note_io) {
            int32_t off = (int32_t)(param & 31u) - 12;
            int32_t nn = *note_io + off;
            *note_io = nn < 0 ? 0 : (nn > 127 ? 127 : nn);
        }
        return 0;
    case UL_SMOD_VEL_RAMP:
        if (vel_io) {
            int32_t dv = (int32_t)(param & 127u) - 64;
            int32_t vv = *vel_io + dv * (int32_t)(pass & 3u);
            *vel_io = vv < 1 ? 1 : (vv > 127 ? 127 : vv);
        }
        return 0;
    case UL_SMOD_OCT_BOUNCE:
        if (note_io) {
            static const int8_t BO[4] = { 0, 12, 0, -12 };
            int32_t nn = *note_io + BO[pass & 3u];
            *note_io = nn < 0 ? 0 : (nn > 127 ? 127 : nn);
        }
        return 0;
    default:
        return 0;
    }
}

static inline void ul_smod_notify_fired(uint32_t ti, uint32_t step10)
{
    if (ti >= 8u || step10 >= 1024u) return;
    for (uint32_t i = 0u; i < UL_SCHAIN_MAX; i++) {
        ul_stoch_chain_t *c = &ul_smod.chains[ti][i];
        if (c->active && c->src_step == (uint16_t)step10)
            c->armed = 1u;
    }
}

static inline int ul_smod_has_armed_chain(uint32_t ti, uint32_t step10)
{
    if (ti >= 8u || step10 >= 1024u) return 0;
    for (uint32_t i = 0u; i < UL_SCHAIN_MAX; i++) {
        const ul_stoch_chain_t *c = &ul_smod.chains[ti][i];
        if (c->active && c->armed && c->dst_step == (uint16_t)step10)
            return 1;
    }
    return 0;
}

static inline void ul_smod_notify_wrap(uint32_t ti)
{
    if (ti < 8u) ul_smod.pass_cnt[ti]++;
}

#endif /* UL_STEP_MOD_H */
