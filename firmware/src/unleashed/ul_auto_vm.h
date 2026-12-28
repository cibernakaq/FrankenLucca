/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * FL-AUTO: Pure portable C11 automation engine & strictly sandboxed bytecode VM.
 * - Zero OS / Android / filesystem / network / malloc / raw-pointer access.
 * - 8 no-code rules ("Every N bars / N secs -> Track -> Action").
 * - Sandboxed 64-instruction VM with hard 128-op/tick fuel limit.
 * - Lock-free SPSC action queue (audio thread enqueues, main thread executes).
 */
#ifndef UNLEASHED_UL_AUTO_VM_H
#define UNLEASHED_UL_AUTO_VM_H

#include <stdint.h>

#define UL_AUTO_MAX_RULES  8u
#define UL_AUTO_LIST_MAX   8u
#define UL_AUTO_MAX_INSNS  64u
#define UL_AUTO_FUEL_MAX   128u
#define UL_AUTO_QUEUE_CAP  16u
#define UL_AUTO_SCRIPT_MAX 512u
#define UL_AUTO_MAGIC      0x55414C46u /* "FLAU" */

enum {
    UL_AUTO_TRIG_BARS = 0u,
    UL_AUTO_TRIG_SECS = 1u
};

enum {
    UL_AUTO_ACT_NEXT_PRST = 0u,
    UL_AUTO_ACT_PREV_PRST = 1u,
    UL_AUTO_ACT_RAND_PRST = 2u,
    UL_AUTO_ACT_LIST_PRST = 3u,
    UL_AUTO_ACT_NEXT_ENG  = 4u,
    UL_AUTO_ACT_RAND_ENG  = 5u,
    UL_AUTO_ACT_SET_PARAM = 6u,
    UL_AUTO_ACT_SET_ENG_PRST = 7u,
    UL_AUTO_ACT_N
};

enum {
    AUTO_OP_NOP           = 0u,
    AUTO_OP_EVERY_BAR     = 1u,
    AUTO_OP_EVERY_SEC     = 2u,
    AUTO_OP_NEXT_PRST     = 3u,
    AUTO_OP_PREV_PRST     = 4u,
    AUTO_OP_RAND_PRST     = 5u,
    AUTO_OP_SET_ENG_PRST  = 6u,
    AUTO_OP_SET_PARAM     = 7u,
    AUTO_OP_RAND_ENG      = 8u,
    AUTO_OP_LIST_STEP     = 9u,
    AUTO_OP_NEXT_ENG      = 10u,
    AUTO_OP_JMP_IF_FALSE  = 11u,
    AUTO_OP_HALT          = 12u,
    AUTO_OP_N
};

typedef struct {
    uint8_t  enabled;
    uint8_t  trk;                      /* 0..7 */
    uint8_t  trig_mode;                /* UL_AUTO_TRIG_BARS or UL_AUTO_TRIG_SECS */
    uint8_t  action;                   /* UL_AUTO_ACT_* */
    uint16_t interval;                 /* 1..256 bars or seconds */
    uint8_t  list_len;                 /* 0..UL_AUTO_LIST_MAX */
    uint8_t  cursor;                   /* rolling index into list */
    uint8_t  list_eng[UL_AUTO_LIST_MAX];  /* 0xFF = keep current engine */
    uint8_t  list_prst[UL_AUTO_LIST_MAX];
    uint8_t  param_id;                 /* P_* index when SET_PARAM */
    int16_t  param_val;                /* 0..127 (or signed param value) */
} ul_auto_rule_t;

typedef struct {
    uint8_t  op;
    uint8_t  a;                        /* trk or rule/list idx */
    uint16_t b;                        /* interval / eng / param_id / jump target */
    int16_t  c;                        /* prst / param_val */
} ul_auto_insn_t;

typedef struct {
    uint8_t  action;                   /* UL_AUTO_ACT_* */
    uint8_t  trk;                      /* 0..7 */
    uint8_t  eng;                      /* 0xFF = keep current */
    uint8_t  prst;
    uint8_t  param_id;
    int16_t  param_val;
} ul_auto_action_t;

typedef struct {
    uint8_t          enabled;
    uint8_t          use_script;       /* 0 = 8 rules, 1 = compiled bytecode VM */
    uint16_t         insn_count;
    ul_auto_rule_t   rules[UL_AUTO_MAX_RULES];
    ul_auto_insn_t   code[UL_AUTO_MAX_INSNS];
    uint32_t         rng_state;
    uint32_t         last_bar;
    uint32_t         last_sec;
    uint8_t          has_last_bar;
    uint8_t          has_last_sec;
    uint32_t         fired_count;
    uint32_t         fuel_trips;
    uint32_t         bad_ops;
    int32_t          regs[8];
    uint8_t          last_err_line;
    uint16_t         script_len;
    char             script_text[UL_AUTO_SCRIPT_MAX];
    /* Lock-free SPSC queue (single producer: tick, single consumer: main drain) */
    volatile uint32_t q_head;
    volatile uint32_t q_tail;
    ul_auto_action_t  q_buf[UL_AUTO_QUEUE_CAP];
} ul_auto_vm_t;

extern ul_auto_vm_t ul_auto_vm;

void     ul_auto_init(void);
void     ul_auto_reset_clock(void);
int      ul_auto_enqueue(const ul_auto_action_t *act);
int      ul_auto_dequeue(ul_auto_action_t *out);
void     ul_auto_tick_audio(uint32_t bar_idx, uint32_t elapsed_ms);
int      ul_auto_compile_script(const char *text, uint32_t len);
uint32_t ul_auto_serialize(uint8_t *dst, uint32_t cap);
int      ul_auto_deserialize(const uint8_t *src, uint32_t len);

/* Main-thread drain callback API (implemented in Core host glue). */
typedef struct {
    void (*step_preset)(uint32_t trk, int delta);
    void (*set_rand_preset)(uint32_t trk, uint32_t seed);
    void (*step_engine)(uint32_t trk, int delta);
    void (*set_rand_engine)(uint32_t trk, uint32_t seed);
    void (*set_eng_preset)(uint32_t trk, uint32_t eng, uint32_t prst);
    void (*set_param)(uint32_t trk, uint32_t param_id, int16_t val);
} ul_auto_host_t;

uint32_t ul_auto_drain_actions(const ul_auto_host_t *host);

#endif /* UNLEASHED_UL_AUTO_VM_H */
