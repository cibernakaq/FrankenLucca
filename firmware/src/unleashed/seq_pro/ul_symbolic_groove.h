/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * Thin Felucca adapter for the isolated pure C11 Symbolic Groove kernel in
 * firmware/src/fl_orig/seq/symbolic_groove_kernel.h.
 */
#ifndef UL_SYMBOLIC_GROOVE_H
#define UL_SYMBOLIC_GROOVE_H

#include "../../fl_orig/seq/symbolic_groove_kernel.h"

#define UL_SG_SWING_TICKS    FL_SG_SWING_TICKS
#define UL_SG_ACCENT         FL_SG_ACCENT
#define UL_SG_METRIC_SAL     FL_SG_METRIC_SAL
#define ul_sg_humanize_groove fl_sg_humanize_groove
#define ul_sg_inpaint        fl_sg_inpaint

#endif /* UL_SYMBOLIC_GROOVE_H */
