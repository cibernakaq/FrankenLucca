/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.33 Named MPC & J-Dilla Groove Templates (non-destructive swing + 64-substep nudge).
 * Pure portable C11, zero heap, zero locks.
 */
#ifndef UL_GROOVE_TPL_H
#define UL_GROOVE_TPL_H

#include <stdint.h>

enum {
    UL_GRV_STRAIGHT = 0,
    UL_GRV_MPC54 = 1,
    UL_GRV_MPC58 = 2,
    UL_GRV_MPC62 = 3,
    UL_GRV_MPC66 = 4,
    UL_GRV_DILLA_DRUNK = 5,
    UL_GRV_BOOMBAP_POCKET = 6,
    UL_GRV_TRAP_BOUNCE = 7,
    UL_GRV_COUNT = 8
};

static const char *const N_UL_GROOVE_TPL[UL_GRV_COUNT] = {
    "STRAIGHT", "MPC 54%", "MPC 58%", "MPC 62%", "MPC 66%", "DILLA", "BOOMBAP", "TRAP BNC"
};

typedef struct {
    int8_t  swing_pct;    /* track P_SSWING value (0..100) */
    int8_t  nudge16[16];  /* per-16th step micro-timing nudge (-32..+31 substeps) */
} ul_groove_def_t;

static const ul_groove_def_t UL_GROOVE_DEFS[UL_GRV_COUNT] = {
    {  0, {  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0 } }, /* STRAIGHT */
    { 20, {  0,  3,  0,  3,  0,  3,  0,  3,  0,  3,  0,  3,  0,  3,  0,  3 } }, /* MPC 54% */
    { 40, {  0,  5,  0,  5,  0,  5,  0,  5,  0,  5,  0,  5,  0,  5,  0,  5 } }, /* MPC 58% */
    { 60, {  0,  8,  0,  8,  0,  8,  0,  8,  0,  8,  0,  8,  0,  8,  0,  8 } }, /* MPC 62% */
    { 80, {  0, 10,  0, 10,  0, 10,  0, 10,  0, 10,  0, 10,  0, 10,  0, 10 } }, /* MPC 66% */
    { 35, {  6,  9,  2, 12, -4, 10,  5, 11,  7,  8,  1, 13, -5,  9,  4, 12 } }, /* DILLA DRUNK */
    { 50, {  4,  7,  0,  6, -3,  7,  2,  8,  5,  6,  0,  7, -3,  8,  2,  6 } }, /* BOOM-BAP POCKET */
    { 15, {  0,  2,  4,  0,  0,  3, -2,  4,  0,  2,  5,  0,  0,  3, -1,  2 } }, /* TRAP BOUNCE */
};

#endif /* UL_GROOVE_TPL_H */
