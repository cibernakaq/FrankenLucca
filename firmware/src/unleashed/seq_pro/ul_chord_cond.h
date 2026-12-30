/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * Thin Felucca adapter for the isolated pure C11 Chord Conductor kernel in
 * firmware/src/fl_orig/seq/chord_cond_kernel.h.
 */
#ifndef UL_CHORD_COND_H
#define UL_CHORD_COND_H

#include "../../fl_orig/seq/chord_cond_kernel.h"

#define UL_CCOND_MAX_SLOTS FL_CCOND_MAX_SLOTS
#define UL_CCOND_QUAL_N    FL_CCOND_QUAL_N
#define UL_CCOND_PRESET_N  FL_CCOND_PRESET_N

#define UL_CCOND_VL_STRICT  FL_CCOND_VL_STRICT
#define UL_CCOND_VL_NEAREST FL_CCOND_VL_NEAREST
#define UL_CCOND_VL_BASS    FL_CCOND_VL_BASS

typedef fl_ccond_slot_t ul_ccond_slot_t;
typedef fl_chord_cond_t ul_chord_cond_t;

#define UL_CCOND_MASKS    FL_CCOND_MASKS
#define N_UL_CCOND_QUAL   FL_CCOND_QUAL_NAMES
#define N_UL_CCOND_PRESET FL_CCOND_PRESET_NAMES

static ul_chord_cond_t ul_ccond;

static inline void ul_ccond_load_preset(uint32_t idx) { fl_ccond_inst_load_preset(&ul_ccond, idx); }
static inline void ul_ccond_reset(void)               { fl_ccond_inst_reset(&ul_ccond); }
static inline void ul_ccond_eval_bar(uint32_t bar_idx){ fl_ccond_inst_eval_bar(&ul_ccond, bar_idx); }
static inline int32_t ul_ccond_apply(uint32_t ti, int32_t note) { return fl_ccond_inst_apply(&ul_ccond, ti, note); }

#endif /* UL_CHORD_COND_H */
