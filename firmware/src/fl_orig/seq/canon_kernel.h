/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 Canon 4-Playhead Counterpoint Engine (Nancarrow ratios & Reich phase drift).
 * Zero globals, zero heap, zero locks, zero Felucca dependencies. */
#ifndef FL_ORIG_SEQ_CANON_H
#define FL_ORIG_SEQ_CANON_H

#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_CANON_HEADS 4u

enum {
    FL_CANON_FWD  = 0,
    FL_CANON_REV  = 1,
    FL_CANON_PING = 2
};

typedef struct {
    uint8_t  enabled;
    uint8_t  speed_idx;
    uint8_t  dir;
    int8_t   transpose;
    uint16_t offset;
    uint8_t  vel_scale;
    int8_t   drift_pct;
    uint32_t acc_q8;
    uint16_t cur_step;
    uint8_t  rev_flag;
    uint8_t  last_note;
    uint8_t  last_notes[4];
} fl_canon_head_t;

typedef struct {
    uint8_t         master_on;
    fl_canon_head_t head[FL_CANON_HEADS];
} fl_canon_lane_t;

static const uint16_t FL_CANON_SPEED_Q8[10] = { 64u, 128u, 192u, 256u, 384u, 512u, 205u, 320u, 362u, 414u };

static inline void fl_canon_lane_reset(fl_canon_lane_t *ct)
{
    memset(ct, 0, sizeof(*ct));
    for (uint32_t h = 0u; h < FL_CANON_HEADS; h++) {
        ct->head[h].speed_idx = 3u;
        ct->head[h].vel_scale = 100u;
    }
    ct->head[1].speed_idx = 1u;
    ct->head[1].dir = FL_CANON_REV;
    ct->head[1].transpose = 7;
}

static inline void fl_canon_lane_reset_rt(fl_canon_lane_t *ct)
{
    for (uint32_t h = 0u; h < FL_CANON_HEADS; h++) {
        ct->head[h].acc_q8 = 0u;
        ct->head[h].rev_flag = 0u;
        ct->head[h].last_note = 0u;
        memset(ct->head[h].last_notes, 0, 4u);
    }
}

static inline uint32_t fl_canon_speed_q16(const fl_canon_head_t *hd)
{
    uint32_t sp_q8 = FL_CANON_SPEED_Q8[hd->speed_idx < 10u ? hd->speed_idx : 3u];
    int32_t mult = 10000 + (int32_t)hd->drift_pct * 50;
    if (mult < 5000) mult = 5000;
    return (uint32_t)(((uint64_t)sp_q8 * 256u * (uint32_t)mult) / 10000u);
}

static inline uint16_t fl_canon_step_next(fl_canon_head_t *hd, uint32_t slen)
{
    uint32_t idx = hd->cur_step % slen;
    if (hd->dir == FL_CANON_FWD) {
        idx = (idx + 1u) % slen;
    } else if (hd->dir == FL_CANON_REV) {
        idx = (idx == 0u) ? (slen - 1u) : (idx - 1u);
    } else {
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

static inline int fl_canon_lane_advance_samples(fl_canon_lane_t *ct, uint32_t hi, uint32_t n,
                                                uint32_t period_samp, uint32_t slen, uint16_t *step_out)
{
    if (!ct || hi >= FL_CANON_HEADS || slen == 0u || period_samp == 0u) return 0;
    fl_canon_head_t *hd = &ct->head[hi];
    if (!ct->master_on || !hd->enabled) return 0;
    uint32_t sp_q16 = fl_canon_speed_q16(hd);
    uint64_t inc = ((uint64_t)n * (uint64_t)sp_q16) >> 8;
    uint64_t thr = (uint64_t)period_samp << 8;
    hd->acc_q8 += (uint32_t)(inc > 0xFFFFFFFFu ? 0xFFFFFFFFu : inc);
    if ((uint64_t)hd->acc_q8 < thr) return 0;
    hd->acc_q8 -= (uint32_t)thr;
    if ((uint64_t)hd->acc_q8 >= thr) hd->acc_q8 %= (uint32_t)thr;
    if (step_out) *step_out = fl_canon_step_next(hd, slen);
    return 1;
}

static inline int fl_canon_lane_advance_head(fl_canon_lane_t *ct, uint32_t hi, uint32_t slen, uint16_t *step_out)
{
    if (!ct || hi >= FL_CANON_HEADS || slen == 0u) return 0;
    fl_canon_head_t *hd = &ct->head[hi];
    if (!ct->master_on || !hd->enabled) return 0;
    uint16_t sp = FL_CANON_SPEED_Q8[hd->speed_idx < 10u ? hd->speed_idx : 3u];
    hd->acc_q8 += sp;
    if (hd->acc_q8 < 256u) return 0;
    hd->acc_q8 -= 256u;
    if (step_out) *step_out = fl_canon_step_next(hd, slen);
    return 1;
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_SEQ_CANON_H */
