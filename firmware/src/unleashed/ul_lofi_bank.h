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
    /* 5..19: Chiptune, 8-Bit Arps, Crushed Keys, Game-Console Basses & SFX */
    {"NES PULSE 12",   {4, 0,  16,  0, 0, 12, 0, 120}, {0, 68, 112, 32}, 0, 1, FX(0,  0, 24, 18), PAT(4)},
    {"GB WAVE BASS",   {0, 4,  56,  0, 0,  0, 0,  92}, {0, 54,  76, 24}, 0, 1, FX(4,  0,  0,  6), PAT(2)},
    {"SID ARP MINOR",  {2, 0,  48, 16, 0, 10, 3, 118}, {0, 66,  94, 42}, 0, 0, FX(0, 14, 28, 22), PAT(13)},
    {"OCTAVE CHIP",    {0, 0,  64,  8, 0, 14, 1, 116}, {0, 62,  86, 36}, 0, 0, FX(0,  0, 24, 20), PAT(4)},
    {"CRUSHED KEYS",   {1, 4,  72, 32, 0,  8, 0,  88}, {0, 72,  68, 44}, 0, 0, FX(0, 22, 20, 28), PAT(6)},
    {"TRIANGLE SUB",   {4, 1,   0,  0, 0,  0, 0,  76}, {0, 58,  88, 26}, 0, 1, FX(0,  0,  0,  6), PAT(8)},
    {"SAW 8BIT LEAD",  {2, 2,   0, 12, 0, 22, 0, 112}, {0, 70, 104, 34}, 0, 1, FX(4, 16, 26, 22), PAT(4)},
    {"VOCAL CHIP AH",  {0, 4,  88, 10, 0, 16, 0, 104}, {4, 76,  98, 40}, 0, 0, FX(0, 20, 24, 28), PAT(5)},
    {"ORGAN RAM 4B",   {0, 4,  76, 12, 0, 10, 0, 108}, {0, 64, 120, 28}, 0, 0, FX(0, 24, 14, 22), PAT(6)},
    {"HOLLOW CHIP",    {1, 4,  80, 18, 0, 14, 0,  98}, {2, 72,  92, 38}, 0, 0, FX(0, 18, 26, 26), PAT(5)},
    {"LOOP STEP ARP",  {4, 0,  32, 76, 0,  8, 2, 122}, {0, 70, 116, 48}, 0, 0, FX(0,  0, 28, 24), PAT(13)},
    {"1BIT NOISE FX",  {3, 3,   0, 24,48,  0, 0, 114}, {0, 48,  20, 32}, 0, 1, FX(0,  0, 30, 26), PAT(7)},
    {"LASER COIN SFX", {4, 0,  64, 28,72,  0, 1, 124}, {0, 44,  16, 30}, 0, 1, FX(0,  0, 26, 22), PAT(7)},
    {"BUZZER BASS",    {0, 4, 112, 14, 0,  0, 0,  96}, {0, 56,  82, 24}, 0, 1, FX(8,  0,  6, 10), PAT(2)},
    {"STAIRCASE PAD",  {2, 4, 120, 28, 0, 20, 0,  84}, {28,88, 112, 72}, 0, 0, FX(0, 34, 28, 42), PAT(5)},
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
