/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Thin Felucca adapter for the isolated pure C11 FL-PAT v2 compiler in
 * firmware/src/fl_orig/seq/flpat_kernel.h.
 */
#ifndef UL_FLPAT_H
#define UL_FLPAT_H

#include "../../fl_orig/seq/flpat_kernel.h"

#define UL_FLPAT_RECIPES      FL_FLPAT_RECIPES
#define UL_FLPAT_MAX_LEN      FL_FLPAT_MAX_LEN
#define UL_FLPAT_RECIPE_NAMES FL_FLPAT_RECIPE_NAMES
#define UL_FLPAT_RECIPES_TXT  FL_FLPAT_RECIPES_TXT

typedef fl_flpat_tok_t ul_flpat_tok_t;

#define ul_euclid_hit       fl_euclid_hit
#define ul_flpat_compile_ex fl_flpat_compile_ex
#define ul_flpat_compile    fl_flpat_compile

#endif /* UL_FLPAT_H */
