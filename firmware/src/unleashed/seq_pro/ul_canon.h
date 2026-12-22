/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.35 Canon 4-Playhead Counterpoint Engine (ED_CRV op 102 sub 0..1).
 * Up to 4 independent playheads reading each track's step[] buffer.
 * Pure portable C11, zero heap, zero locks.
 */
#ifndef UL_CANON_H
#define UL_CANON_H

#include <stdint.h>
#include <string.h>

#define UL_CANON_HEADS 4u

enum {
    UL_CANON_FWD  = 0,
    UL_CANON_REV  = 1,
    UL_CANON_PING = 2
};

typedef struct {
    uint8_t  enabled;    /* 0/1 */
    uint8_t  speed_idx;  /* 0:0.25x, 1:0.5x, 2:0.75x, 3:1x, 4:1.5x, 5:2x */
    uint8_t  dir;        /* UL_CANON_FWD/REV/PING */
    int8_t   transpose;  /* -24..+24 st */
    uint16_t offset;     /* 0..1023 start offset */
    uint8_t  vel_scale;  /* 10..127 (100 = 100%) */
    uint8_t  rsv;
    /* Runtime */
    uint32_t acc_q8;     /* fractional step accumulator (256 = 1 step) */
    uint16_t cur_step;   /* 0..1023 */
    uint8_t  rev_flag;   /* ping-pong direction state */
    uint8_t  last_note;  /* active sounding note for clean Note-Off */
} ul_canon_head_t;

typedef struct {
    uint8_t         master_on; /* 0/1 per track */
    ul_canon_head_t head[UL_CANON_HEADS];
} ul_canon_trk_t;

static ul_canon_trk_t ul_canon[8];

static const uint16_t UL_CANON_SPEED_Q8[6] = { 64u, 128u, 192u, 256u, 384u, 512u };

static inline void ul_canon_reset(void)
{
    uint32_t t, h;
    memset(ul_canon, 0, sizeof(ul_canon));
    for (t = 0u; t < 8u; t++) {
        for (h = 0u; h < UL_CANON_HEADS; h++) {
            ul_canon[t].head[h].speed_idx = 3u; /* 1x */
            ul_canon[t].head[h].vel_scale = 100u;
        }
        /* Pre-seed musical head 1 defaults (off until user enables master_on) */
        ul_canon[t].head[1].speed_idx = 1u; /* 0.5x */
        ul_canon[t].head[1].dir = UL_CANON_REV;
        ul_canon[t].head[1].transpose = 7;  /* +5th */
    }
}

/* Advance head (ti, hi) by one base step pulse. Returns 1 if head moved to a new step. */
static inline int ul_canon_advance_head(uint32_t ti, uint32_t hi, uint32_t slen, uint16_t *step_out)
{
    if (ti >= 8u || hi >= UL_CANON_HEADS || slen == 0u) return 0;
    ul_canon_trk_t *ct = &ul_canon[ti];
    ul_canon_head_t *hd = &ct->head[hi];
    if (!ct->master_on || !hd->enabled) return 0;
    uint16_t sp = UL_CANON_SPEED_Q8[hd->speed_idx < 6u ? hd->speed_idx : 3u];
    hd->acc_q8 += sp;
    if (hd->acc_q8 < 256u) return 0;
    hd->acc_q8 -= 256u;

    uint32_t idx = hd->cur_step % slen;
    if (hd->dir == UL_CANON_FWD) {
        idx = (idx + 1u) % slen;
    } else if (hd->dir == UL_CANON_REV) {
        idx = (idx == 0u) ? (slen - 1u) : (idx - 1u);
    } else { /* PING */
        if (slen <= 1u) idx = 0u;
        else if (!hd->rev_flag) {
            if (idx + 1u >= slen) { hd->rev_flag = 1u; idx = slen - 2u; }
            else idx++;
        } else {
            if (idx == 0u) { hd->rev_flag = 0u; idx = 1u; }
            else idx--;
        }
    }
    hd->cur_step = (uint16_t)idx;
    if (step_out) *step_out = (uint16_t)((idx + hd->offset) % slen);
    return 1;
}

#endif /* UL_CANON_H */
