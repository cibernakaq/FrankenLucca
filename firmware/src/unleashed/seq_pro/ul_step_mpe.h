/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.35 Per-Note MPE Step Expression Lanes (ED_CRV op 102 sub 3).
 * Sparse 1024-record zero-heap pool.
 * Pure portable C11, zero heap, zero locks.
 */
#ifndef UL_STEP_MPE_H
#define UL_STEP_MPE_H

#include <stdint.h>
#include <string.h>

#define UL_SMPE_MAX 1024u

typedef struct {
    uint16_t place;       /* (trk << 10) | (step & 1023) */
    int8_t   pitch_semi;  /* -24..+24 semitones slide */
    uint8_t  timbre_cc74; /* 0..127 MPE slide/timbre */
    uint8_t  pressure;    /* 0..127 MPE channel/poly pressure */
    uint8_t  active;      /* 0/1 */
} ul_smpe_rec_t;

typedef struct {
    uint16_t      count;
    uint8_t       enabled_mask; /* bit ti: enabled on track ti */
    uint8_t       rsv;
    ul_smpe_rec_t rec[UL_SMPE_MAX];
} ul_smpe_store_t;

static ul_smpe_store_t ul_smpe;

static inline void ul_smpe_reset(void)
{
    memset(&ul_smpe, 0, sizeof(ul_smpe));
}

static inline int ul_smpe_set(uint32_t ti, uint32_t step10, int8_t pitch_semi,
                              uint8_t cc74, uint8_t pressure)
{
    if (ti >= 8u || step10 >= 1024u) return 1;
    uint16_t place = (uint16_t)((ti << 10) | (step10 & 1023u));
    for (uint32_t i = 0u; i < ul_smpe.count; i++) {
        if (ul_smpe.rec[i].place == place) {
            ul_smpe.rec[i].pitch_semi = pitch_semi;
            ul_smpe.rec[i].timbre_cc74 = (uint8_t)(cc74 & 127u);
            ul_smpe.rec[i].pressure = (uint8_t)(pressure & 127u);
            ul_smpe.rec[i].active = 1u;
            ul_smpe.enabled_mask |= (uint8_t)(1u << ti);
            return 0;
        }
    }
    if (ul_smpe.count >= UL_SMPE_MAX) return 2;
    ul_smpe_rec_t *r = &ul_smpe.rec[ul_smpe.count++];
    r->place = place;
    r->pitch_semi = pitch_semi;
    r->timbre_cc74 = (uint8_t)(cc74 & 127u);
    r->pressure = (uint8_t)(pressure & 127u);
    r->active = 1u;
    ul_smpe.enabled_mask |= (uint8_t)(1u << ti);
    return 0;
}

static inline const ul_smpe_rec_t *ul_smpe_get(uint32_t ti, uint32_t step10)
{
    if (ti >= 8u || step10 >= 1024u || !((ul_smpe.enabled_mask >> ti) & 1u))
        return 0;
    uint16_t place = (uint16_t)((ti << 10) | (step10 & 1023u));
    for (uint32_t i = 0u; i < ul_smpe.count; i++) {
        if (ul_smpe.rec[i].active && ul_smpe.rec[i].place == place)
            return &ul_smpe.rec[i];
    }
    return 0;
}

#endif /* UL_STEP_MPE_H */
