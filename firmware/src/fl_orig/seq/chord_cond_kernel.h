/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 Chord Conductor — Global Harmonic Transpose Engine.
 * Zero globals, zero heap, zero locks, zero Felucca dependencies. */
#ifndef FL_ORIG_SEQ_CHORD_COND_H
#define FL_ORIG_SEQ_CHORD_COND_H

#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_CCOND_MAX_SLOTS 16u
#define FL_CCOND_QUAL_N    18u
#define FL_CCOND_PRESET_N  8u

enum {
    FL_CCOND_VL_STRICT  = 0,
    FL_CCOND_VL_NEAREST = 1,
    FL_CCOND_VL_BASS    = 2
};

typedef struct {
    uint8_t root;
    uint8_t quality;
    uint8_t inversion;
    uint8_t bars;
} fl_ccond_slot_t;

typedef struct {
    uint8_t         enabled;
    uint8_t         follow_mask;
    uint8_t         voice_lead;
    uint8_t         count;
    uint8_t         cur_slot;
    uint8_t         preset_idx;
    uint8_t         rsv[2];
    fl_ccond_slot_t slots[FL_CCOND_MAX_SLOTS];
} fl_chord_cond_t;

static const uint16_t FL_CCOND_MASKS[FL_CCOND_QUAL_N] = {
    0x091u, 0x089u, 0x049u, 0x111u, 0x085u, 0x0A1u, 0x081u, 0x891u, 0x489u,
    0x491u, 0x449u, 0x249u, 0x889u, 0x291u, 0x289u, 0x895u, 0x48Du, 0x495u
};

static const char *const FL_CCOND_QUAL_NAMES[FL_CCOND_QUAL_N] = {
    "MAJ", "MIN", "DIM", "AUG", "SUS2", "SUS4", "5", "MAJ7", "MIN7",
    "DOM7", "M7B5", "DIM7", "MMAJ7", "MAJ6", "MIN6", "MAJ9", "MIN9", "DOM9"
};

static const char *const FL_CCOND_PRESET_NAMES[FL_CCOND_PRESET_N] = {
    "NEO-SOUL", "CITY POP", "JAZZ 251", "PHRYG MTL",
    "LYDIAN AMB", "HUAYNO", "LO-FI", "BLUES 12"
};

static inline void fl_ccond_inst_load_preset(fl_chord_cond_t *cc, uint32_t idx)
{
    static const fl_ccond_slot_t P[FL_CCOND_PRESET_N][4] = {
        { {5, 8, 0, 1}, {10, 17, 0, 1}, {3, 15, 0, 1}, {0, 8, 0, 1} },
        { {5, 7, 0, 1}, {7, 9, 0, 1}, {4, 8, 0, 1}, {9, 8, 0, 1} },
        { {2, 8, 0, 1}, {7, 9, 0, 1}, {0, 7, 0, 2}, {0, 15, 0, 0} },
        { {4, 6, 0, 2}, {5, 6, 0, 1}, {3, 6, 0, 1}, {4, 6, 0, 0} },
        { {5, 7, 0, 2}, {7, 0, 0, 2}, {9, 8, 0, 2}, {0, 15, 0, 2} },
        { {9, 1, 0, 2}, {0, 0, 0, 1}, {7, 0, 0, 1}, {9, 1, 0, 0} },
        { {2, 16, 0, 1}, {7, 17, 0, 1}, {0, 15, 0, 1}, {9, 8, 0, 1} },
        { {0, 9, 0, 2}, {5, 9, 0, 1}, {7, 9, 0, 1}, {0, 9, 0, 0} }
    };
    uint32_t pi = idx % FL_CCOND_PRESET_N, cnt = 0u;
    cc->preset_idx = (uint8_t)pi;
    for (uint32_t i = 0u; i < 4u; i++) {
        if (P[pi][i].bars > 0u) cc->slots[cnt++] = P[pi][i];
    }
    cc->count = (uint8_t)(cnt ? cnt : 1u);
    cc->cur_slot = 0u;
}

static inline void fl_ccond_inst_reset(fl_chord_cond_t *cc)
{
    memset(cc, 0, sizeof(*cc));
    cc->voice_lead = FL_CCOND_VL_NEAREST;
    fl_ccond_inst_load_preset(cc, 1u);
}

static inline void fl_ccond_inst_eval_bar(fl_chord_cond_t *cc, uint32_t bar_idx)
{
    if (!cc->enabled || cc->count == 0u) return;
    uint32_t total = 0u;
    for (uint32_t i = 0u; i < cc->count; i++)
        total += cc->slots[i].bars ? cc->slots[i].bars : 1u;
    if (!total) return;
    uint32_t pos = bar_idx % total, acc = 0u;
    for (uint32_t i = 0u; i < cc->count; i++) {
        uint32_t b = cc->slots[i].bars ? cc->slots[i].bars : 1u;
        if (pos < acc + b) {
            cc->cur_slot = (uint8_t)i;
            return;
        }
        acc += b;
    }
}

static inline int32_t fl_ccond_inst_apply(const fl_chord_cond_t *cc, uint32_t lane, int32_t note)
{
    if (!cc->enabled || lane >= 8u || !((cc->follow_mask >> lane) & 1u) || cc->count == 0u)
        return note;
    const fl_ccond_slot_t *s = &cc->slots[cc->cur_slot % cc->count];
    uint16_t mask = FL_CCOND_MASKS[s->quality % FL_CCOND_QUAL_N];
    if (cc->voice_lead == FL_CCOND_VL_BASS) {
        int32_t out = note + (int32_t)s->root;
        return out < 12 ? 12 : (out > 115 ? 115 : out);
    }
    int32_t bass_shift = (int32_t)(s->inversion % 4u) * 4;
    if (cc->voice_lead == FL_CCOND_VL_STRICT && s->inversion > 0u && note < 52) {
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
        if (cc->voice_lead == FL_CCOND_VL_STRICT) {
            if ((mask >> ((pc + 12 - d) % 12)) & 1u) return (note - d >= 0) ? note - d : note + d;
            if ((mask >> ((pc + d) % 12)) & 1u) return (note + d <= 127) ? note + d : note - d;
        } else {
            if ((mask >> ((pc + d) % 12)) & 1u) return (note + d <= 127) ? note + d : note - d;
            if ((mask >> ((pc + 12 - d) % 12)) & 1u) return (note - d >= 0) ? note - d : note + d;
        }
    }
    return note;
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_SEQ_CHORD_COND_H */
