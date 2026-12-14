/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Long-name preset bank wrapper for #3 LOFI without modifying the upstream
 * Felucca-Engines submodule (`firmware/engines/`). Reuses lofi_note_on,
 * lofi_render, lofi_amp, lofi_desc, and N_CHIP/N_RWAVE/N_RARP from
 * `../engines/src/eng_lofi.c`.
 */
#ifndef UNLEASHED_UL_LOFI_BANK_H
#define UNLEASHED_UL_LOFI_BANK_H

static const preset_t UL_LOFI_PRESETS[] = {
    {"PULSE LEAD", {0, 0, 32,  0, 0, 20, 0, 127}, {0, 60,  90, 30}, 0, 1, FX(0, 0, 40, 20), PAT(4)},
    {"WAVE BASS",  {1, 1,  0,  0, 0,  0, 0,  90}, {0, 50,  70, 20}, 0, 1, FX(0, 0, 10,  0), PAT(2)},
    {"ARP 8BIT",   {2, 0, 96,  0, 0,  0, 2, 110}, {0, 60,  80, 40}, 0, 0, FX(0, 0, 30, 20), PAT(13)},
    {"WAVE LEAD",  {0, 4, 92,  0, 0, 18, 0, 110}, {0, 70,  90, 30}, 0, 1, FX(0, 0, 40, 25), PAT(3)},
    {"STEP LEAD",  {4, 0, 40, 34, 0, 16, 0, 127}, {0, 64, 127, 55}, 0, 1, FX(0, 0, 40, 20), PAT(4)},
};

static const engine_t ENG_LOFI_UL = {
    .name = "LOFI",
    .page_title = {"CHIP", "MOTN"},
    .edit = {
        {"CHIP", F_ENUM, 0, 4, 0, N_CHIP, 0},
        {"WAVE", F_ENUM, 0, 4, 0, N_RWAVE, 0},
        {"DUTY", F_INT, 0, 127, 64, 0, 0},
        {"CRSH", F_PCT, 0, 127, 0, 0, 0},
        {"SWP", F_PCT, 0, 127, 0, 0, 0},
        {"VIB", F_PCT, 0, 127, 0, 0, 0},
        {"ARP", F_ENUM, 0, 3, 0, N_RARP, 0},
        {"TONE", F_PCT, 0, 127, 127, 0, 0},
    },
    .presets = UL_LOFI_PRESETS,
    .npresets = NELEM(UL_LOFI_PRESETS),
    .note_on = lofi_note_on,
    .render = lofi_render,
    .knob = {P_E1, P_E2, P_E3, P_REL},
    .keep = 0x11,
    .amp = lofi_amp,
    .desc = lofi_desc,
};

#endif
