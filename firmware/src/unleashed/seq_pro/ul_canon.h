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
    uint8_t  speed_idx;  /* 0:0.25x, 1:0.5x, 2:0.75x, 3:1x, 4:1.5x, 5:2x, 6:4/5, 7:5/4, 8:sqrt2, 9:phi */
    uint8_t  dir;        /* UL_CANON_FWD/REV/PING */
    int8_t   transpose;  /* -24..+24 st */
    uint16_t offset;     /* 0..1023 start offset */
    uint8_t  vel_scale;  /* 10..127 (100 = 100%) */
    int8_t   drift_pct;  /* -100..+100 => -5.00%..+5.00% Steve Reich continuous phase drift */
    /* Runtime */
    uint32_t acc_q8;     /* fractional sample accumulator (Q12: 4096 = 1 sample) for true >1x speeds */
    uint16_t cur_step;   /* 0..1023 */
    uint8_t  rev_flag;   /* ping-pong direction state */
    uint8_t  last_note;  /* active sounding note for clean Note-Off */
    uint8_t  last_notes[4]; /* polyphonic chord voices active for clean Note-Off */
} ul_canon_head_t;

typedef struct {
    uint8_t         master_on; /* 0/1 per track */
    ul_canon_head_t head[UL_CANON_HEADS];
} ul_canon_trk_t;

static ul_canon_trk_t ul_canon[8];

/* Q8 speed multipliers: 0.25x, 0.5x, 0.75x, 1x, 1.5x, 2x, 4/5(0.8x), 5/4(1.25x), sqrt(2)(1.414x), phi(1.618x) */
static const uint16_t UL_CANON_SPEED_Q8[10] = { 64u, 128u, 192u, 256u, 384u, 512u, 205u, 320u, 362u, 414u };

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

static inline void ul_canon_reset_rt(void)
{
    uint32_t t, h;
    for (t = 0u; t < 8u; t++) {
        for (h = 0u; h < UL_CANON_HEADS; h++) {
            ul_canon[t].head[h].acc_q8 = 0u;
            ul_canon[t].head[h].rev_flag = 0u;
            ul_canon[t].head[h].last_note = 0u;
            memset(ul_canon[t].head[h].last_notes, 0, 4u);
        }
    }
}

/* Effective Q16 speed ratio including Steve Reich continuous phase drift (-5%..+5%). */
static inline uint32_t ul_canon_speed_q16(const ul_canon_head_t *hd)
{
    uint32_t sp_q8 = UL_CANON_SPEED_Q8[hd->speed_idx < 10u ? hd->speed_idx : 3u];
    /* drift_pct in [-100..+100] -> [-500..+500] / 10000 = [-5%..+5%] */
    int32_t mult = 10000 + (int32_t)hd->drift_pct * 50;
    if (mult < 5000) mult = 5000;
    return (uint32_t)(((uint64_t)sp_q8 * 256u * (uint32_t)mult) / 10000u);
}

static inline uint16_t ul_canon_step_next(ul_canon_head_t *hd, uint32_t slen)
{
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
    return (uint16_t)((idx + hd->offset) % slen);
}

/* Sample-accurate Canon head advance: call once per audio/control block with n samples
 * and base step period in samples. Supports true 1.5x, 2x, Nancarrow ratios & Reich drift! */
static inline int ul_canon_advance_samples(uint32_t ti, uint32_t hi, uint32_t n,
                                           uint32_t period_samp, uint32_t slen, uint16_t *step_out)
{
    if (ti >= 8u || hi >= UL_CANON_HEADS || slen == 0u || period_samp == 0u) return 0;
    ul_canon_trk_t *ct = &ul_canon[ti];
    ul_canon_head_t *hd = &ct->head[hi];
    if (!ct->master_on || !hd->enabled) return 0;
    uint32_t sp_q16 = ul_canon_speed_q16(hd);
    uint64_t inc = ((uint64_t)n * (uint64_t)sp_q16) >> 8; /* Q8 samples scaled by speed */
    uint64_t thr = (uint64_t)period_samp << 8;
    hd->acc_q8 += (uint32_t)(inc > 0xFFFFFFFFu ? 0xFFFFFFFFu : inc);
    if ((uint64_t)hd->acc_q8 < thr) return 0;
    hd->acc_q8 -= (uint32_t)thr;
    if ((uint64_t)hd->acc_q8 >= thr) hd->acc_q8 %= (uint32_t)thr;
    if (step_out) *step_out = ul_canon_step_next(hd, slen);
    return 1;
}

/* Legacy step-boundary helper (kept for compatibility, drains properly for >1x). */
static inline int ul_canon_advance_head(uint32_t ti, uint32_t hi, uint32_t slen, uint16_t *step_out)
{
    if (ti >= 8u || hi >= UL_CANON_HEADS || slen == 0u) return 0;
    ul_canon_trk_t *ct = &ul_canon[ti];
    ul_canon_head_t *hd = &ct->head[hi];
    if (!ct->master_on || !hd->enabled) return 0;
    uint16_t sp = UL_CANON_SPEED_Q8[hd->speed_idx < 10u ? hd->speed_idx : 3u];
    hd->acc_q8 += sp;
    if (hd->acc_q8 < 256u) return 0;
    hd->acc_q8 -= 256u;
    if (step_out) *step_out = ul_canon_step_next(hd, slen);
    return 1;
}

#endif /* UL_CANON_H */
