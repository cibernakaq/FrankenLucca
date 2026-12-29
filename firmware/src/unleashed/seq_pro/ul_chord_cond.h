/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.35 Chord Conductor — Global Harmonic Transpose Track (ED_CRV op 101).
 * Pure portable C11, zero heap, zero locks.
 */
#ifndef UL_CHORD_COND_H
#define UL_CHORD_COND_H

#include <stdint.h>
#include <string.h>

#define UL_CCOND_MAX_SLOTS 16u
#define UL_CCOND_QUAL_N    18u
#define UL_CCOND_PRESET_N  8u

enum {
    UL_CCOND_VL_STRICT  = 0, /* Snap strictly to chord tones */
    UL_CCOND_VL_NEAREST = 1, /* Nearest chord tone (minimal motion) */
    UL_CCOND_VL_BASS    = 2  /* Transpose by chord root offset */
};

typedef struct {
    uint8_t root;       /* 0..11 (C..B) */
    uint8_t quality;    /* 0..17 */
    uint8_t inversion;  /* 0..3 */
    uint8_t bars;       /* 1..8 bars duration */
} ul_ccond_slot_t;

typedef struct {
    uint8_t         enabled;
    uint8_t         follow_mask; /* bit ti: track ti follows Chord Conductor */
    uint8_t         voice_lead;  /* UL_CCOND_VL_* */
    uint8_t         count;       /* 1..UL_CCOND_MAX_SLOTS */
    uint8_t         cur_slot;    /* active slot index */
    uint8_t         preset_idx;  /* 0..7 */
    uint8_t         rsv[2];
    ul_ccond_slot_t slots[UL_CCOND_MAX_SLOTS];
} ul_chord_cond_t;

static ul_chord_cond_t ul_ccond;

/* 12-bit chord pitch-class masks (root at bit 0) for 18 qualities */
static const uint16_t UL_CCOND_MASKS[UL_CCOND_QUAL_N] = {
    0x091u, /* 0: Maj */
    0x089u, /* 1: Min */
    0x049u, /* 2: Dim */
    0x111u, /* 3: Aug */
    0x085u, /* 4: Sus2 */
    0x0A1u, /* 5: Sus4 */
    0x081u, /* 6: 5 (Power) */
    0x891u, /* 7: Maj7 */
    0x489u, /* 8: Min7 */
    0x491u, /* 9: Dom7 */
    0x449u, /* 10: m7b5 */
    0x249u, /* 11: Dim7 */
    0x889u, /* 12: mMaj7 */
    0x291u, /* 13: Maj6 */
    0x289u, /* 14: Min6 */
    0x895u, /* 15: Maj9 */
    0x48Du, /* 16: Min9 */
    0x495u  /* 17: Dom9 */
};

static const char *const N_UL_CCOND_QUAL[UL_CCOND_QUAL_N] = {
    "MAJ", "MIN", "DIM", "AUG", "SUS2", "SUS4", "5", "MAJ7", "MIN7",
    "DOM7", "M7B5", "DIM7", "MMAJ7", "MAJ6", "MIN6", "MAJ9", "MIN9", "DOM9"
};

static const char *const N_UL_CCOND_PRESET[UL_CCOND_PRESET_N] = {
    "NEO-SOUL", "CITY POP", "JAZZ 251", "PHRYG MTL",
    "LYDIAN AMB", "HUAYNO", "LO-FI", "BLUES 12"
};

static inline void ul_ccond_load_preset(uint32_t idx)
{
    static const ul_ccond_slot_t P[UL_CCOND_PRESET_N][4] = {
        { {5, 8, 0, 1}, {10, 17, 0, 1}, {3, 15, 0, 1}, {0, 8, 0, 1} },   /* NEO-SOUL */
        { {5, 7, 0, 1}, {7, 9, 0, 1}, {4, 8, 0, 1}, {9, 8, 0, 1} },     /* CITY POP (IVmaj7-V7-iiim7-vim7) */
        { {2, 8, 0, 1}, {7, 9, 0, 1}, {0, 7, 0, 2}, {0, 15, 0, 0} },    /* JAZZ ii-V-I */
        { {4, 6, 0, 2}, {5, 6, 0, 1}, {3, 6, 0, 1}, {4, 6, 0, 0} },     /* PHRYGIAN METAL */
        { {5, 7, 0, 2}, {7, 0, 0, 2}, {9, 8, 0, 2}, {0, 15, 0, 2} },    /* LYDIAN AMBIENT */
        { {9, 1, 0, 2}, {0, 0, 0, 1}, {7, 0, 0, 1}, {9, 1, 0, 0} },     /* ANDEAN HUAYNO */
        { {2, 16, 0, 1}, {7, 17, 0, 1}, {0, 15, 0, 1}, {9, 8, 0, 1} },  /* LO-FI */
        { {0, 9, 0, 2}, {5, 9, 0, 1}, {7, 9, 0, 1}, {0, 9, 0, 0} }      /* BLUES */
    };
    uint32_t pi = idx % UL_CCOND_PRESET_N, i, cnt = 0u;
    ul_ccond.preset_idx = (uint8_t)pi;
    for (i = 0u; i < 4u; i++) {
        if (P[pi][i].bars > 0u)
            ul_ccond.slots[cnt++] = P[pi][i];
    }
    ul_ccond.count = (uint8_t)(cnt ? cnt : 1u);
    ul_ccond.cur_slot = 0u;
}

static inline void ul_ccond_reset(void)
{
    memset(&ul_ccond, 0, sizeof(ul_ccond));
    ul_ccond.voice_lead = UL_CCOND_VL_NEAREST;
    ul_ccond_load_preset(1u); /* Default: CITY POP */
}

static inline void ul_ccond_eval_bar(uint32_t bar_idx)
{
    if (!ul_ccond.enabled || ul_ccond.count == 0u) return;
    uint32_t total = 0u, i;
    for (i = 0u; i < ul_ccond.count; i++)
        total += ul_ccond.slots[i].bars ? ul_ccond.slots[i].bars : 1u;
    if (!total) return;
    uint32_t pos = bar_idx % total, acc = 0u;
    for (i = 0u; i < ul_ccond.count; i++) {
        uint32_t b = ul_ccond.slots[i].bars ? ul_ccond.slots[i].bars : 1u;
        if (pos < acc + b) {
            ul_ccond.cur_slot = (uint8_t)i;
            return;
        }
        acc += b;
    }
}

/* Harmonize note for track ti against active Chord Conductor slot */
static inline int32_t ul_ccond_apply(uint32_t ti, int32_t note)
{
    if (!ul_ccond.enabled || ti >= 8u || !((ul_ccond.follow_mask >> ti) & 1u) || ul_ccond.count == 0u)
        return note;
    const ul_ccond_slot_t *s = &ul_ccond.slots[ul_ccond.cur_slot % ul_ccond.count];
    uint16_t mask = UL_CCOND_MASKS[s->quality % UL_CCOND_QUAL_N];
    if (ul_ccond.voice_lead == UL_CCOND_VL_BASS) {
        int32_t out = note + (int32_t)s->root;
        return out < 12 ? 12 : (out > 115 ? 115 : out);
    }
    /* Apply chord inversion bias for low/strict voice leading */
    int32_t bass_shift = (int32_t)(s->inversion % 4u) * 4;
    if (ul_ccond.voice_lead == UL_CCOND_VL_STRICT && s->inversion > 0u && note < 52) {
        int32_t inv_pc = ((int32_t)s->root + bass_shift) % 12;
        int32_t base_oct = (note / 12) * 12;
        int32_t cand = base_oct + inv_pc;
        if (cand - note > 6) cand -= 12;
        else if (note - cand > 6) cand += 12;
        return cand < 12 ? 12 : (cand > 115 ? 115 : cand);
    }
    int32_t pc = ((note - (int32_t)s->root) % 12 + 12) % 12;
    if ((mask >> pc) & 1u) return note;
    for (int32_t d = 1; d <= 6; d++) {
        if (ul_ccond.voice_lead == UL_CCOND_VL_STRICT) {
            if ((mask >> ((pc + 12 - d) % 12)) & 1u) return (note - d >= 0) ? note - d : note + d;
            if ((mask >> ((pc + d) % 12)) & 1u) return (note + d <= 127) ? note + d : note - d;
        } else {
            if ((mask >> ((pc + d) % 12)) & 1u) return (note + d <= 127) ? note + d : note - d;
            if ((mask >> ((pc + 12 - d) % 12)) & 1u) return (note - d >= 0) ? note - d : note + d;
        }
    }
    return note;
}

#endif /* UL_CHORD_COND_H */
