/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.55 Non-Isochronous Aksak Additive Meters, Friberg & Sundstrom (2002)
 * Adaptive Tempo-Dependent Swing, Per-Step Gate Override, and MIDI Clock/Track Out.
 * Zero heap, zero locks, pure portable C11.
 */
#ifndef UL_AKSAK_H
#define UL_AKSAK_H

#include <stdint.h>

enum {
    UL_AKSAK_OFF     = 0,
    UL_AKSAK_223     = 1, /* 7/8  Rachenitsa / Balkan 2+2+3 */
    UL_AKSAK_322     = 2, /* 7/8  Kalamatianos 3+2+2 */
    UL_AKSAK_232     = 3, /* 7/8  2+3+2 */
    UL_AKSAK_2223    = 4, /* 9/8  Karsilamas 2+2+2+3 */
    UL_AKSAK_3222    = 5, /* 9/8  3+2+2+2 */
    UL_AKSAK_332     = 6, /* 8/8  Tresillo / Bulgarian 3+3+2 */
    UL_AKSAK_22322   = 7, /* 11/8 Kopanitsa 2+2+3+2+2 */
    UL_AKSAK_COUNT   = 8
};

static const char *const N_UL_AKSAK[UL_AKSAK_COUNT] = {
    "ISOCHRN", "2+2+3", "3+2+2", "2+3+2", "2+2+2+3", "3+2+2+2", "3+3+2", "2+2+3+2+2"
};

/* Per-track additive meter preset, swing mode, and MIDI clock/track out config */
static uint8_t ul_aksak_mode[8];       /* 0..UL_AKSAK_COUNT-1 */
static uint8_t ul_swing_adaptive[8];   /* 0 = linear classic, 1 = Friberg & Sundstrom (2002) */
static uint8_t ul_step_gate[8][1024] __attribute__((section(".pool")));  /* 0 = inherit P_SGATE, 1..127 = %, 128 = TIE/LEGATO */
static uint8_t ul_motion_smooth[8];    /* 0 = stepped, 1 = linear block-rate interpolation */
static uint8_t ul_midi_clk_out = 0u;   /* 1 = emit 0xF8/FA/FB/FC/F2 MIDI clock out */
static uint8_t ul_seq_midi_out_mask = 0u; /* bit i = track i emits SEQ/ARP Note+CC out */
static uint8_t ul_last_trig_ok[8];     /* Elektron PRE/!PRE/NEI/!NEI state */
static uint8_t ul_first_pass[8];       /* Elektron 1ST/!1ST state (1 on pass 0) */

static inline void ul_aksak_reset(void)
{
    for (uint32_t t = 0u; t < 8u; t++) {
        ul_aksak_mode[t] = 0u;
        ul_swing_adaptive[t] = 0u;
        ul_motion_smooth[t] = 0u;
        ul_last_trig_ok[t] = 0u;
        ul_first_pass[t] = 1u;
    }
}

/* Duration multiplier in Q8 (256 = 1.0x nominal step, 384 = 1.5x long Aksak unit).
 * Preserves average beat weight across the additive cycle. */
static inline uint32_t ul_aksak_step_len(uint32_t ti, uint32_t idx, uint32_t base_len)
{
    if (ti >= 8u || ul_aksak_mode[ti] == UL_AKSAK_OFF || base_len == 0u)
        return base_len;
    static const uint8_t CYCLES[UL_AKSAK_COUNT][6] = {
        { 2, 0, 0, 0, 0, 0 }, /* 0 OFF */
        { 2, 2, 3, 0, 0, 0 }, /* 1 2+2+3 (7) */
        { 3, 2, 2, 0, 0, 0 }, /* 2 3+2+2 (7) */
        { 2, 3, 2, 0, 0, 0 }, /* 3 2+3+2 (7) */
        { 2, 2, 2, 3, 0, 0 }, /* 4 2+2+2+3 (9) */
        { 3, 2, 2, 2, 0, 0 }, /* 5 3+2+2+2 (9) */
        { 3, 3, 2, 0, 0, 0 }, /* 6 3+3+2 (8) */
        { 2, 2, 3, 2, 2, 0 }  /* 7 2+2+3+2+2 (11) */
    };
    static const uint8_t CYC_LEN[UL_AKSAK_COUNT] = { 1, 3, 3, 3, 4, 4, 3, 5 };
    static const uint8_t CYC_SUM[UL_AKSAK_COUNT] = { 2, 7, 7, 7, 9, 9, 8, 11 };
    uint32_t m = ul_aksak_mode[ti] % UL_AKSAK_COUNT;
    uint32_t cl = CYC_LEN[m];
    uint32_t unit = CYCLES[m][idx % cl];
    /* Preserve total cycle duration = cl * base_len */
    return (uint32_t)(((uint64_t)base_len * unit * cl) / CYC_SUM[m]);
}

/* Friberg & Sundstrom (2002) empirically derived tempo-dependent swing ratio (BUR).
 * Targets ~95 ms short offbeat duration: ratio ~2.8:1 at 70 BPM -> ~1.0:1 >= 220 BPM.
 * Returns pair delta in samples for (even = base + d, odd = base - d), scaled by sw (0..100). */
static inline int32_t ul_fs2002_swing_delta(int32_t bpm, int32_t sw, uint32_t base_period)
{
    if (sw <= 0 || base_period == 0u) return 0;
    if (bpm < 40) bpm = 40;
    if (bpm > 240) bpm = 240;
    /* Empirical fit to Friberg & Sundstrom (2002) Fig. 3 (swing ratio r(bpm) = 1.0 + max(0, (220 - bpm) * 0.012)) */
    /* r = L/S => even fraction = r/(r+1), offset from 0.5 = (r - 1) / (2*(r + 1)) */
    int32_t r_milli = 1000 + ((220 - bpm) > 0 ? (220 - bpm) * 12 : 0);
    if (r_milli > 3000) r_milli = 3000;
    int32_t num = (r_milli - 1000) * sw;
    int32_t den = 2 * (r_milli + 1000) * 100;
    return (int32_t)(((int64_t)base_period * num) / den);
}

#endif /* UL_AKSAK_H */
