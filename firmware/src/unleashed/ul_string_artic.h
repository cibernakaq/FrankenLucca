/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.31 Guitar & String Articulations (10 realistic physical techniques + pick position)
 * Triple-way live control:
 *   1. Direct tap/momentary/latch from DECK card & WS quick pill
 *   2. Expressive Aftertouch -> Palm Mute / Mod Wheel -> Pinch Harmonic
 *   3. Optional MIDI Keyswitches C1..A1 (MIDI notes 24..33) on string engines (#51, #37, #95)
 */
#ifndef UNLEASHED_UL_STRING_ARTIC_H
#define UNLEASHED_UL_STRING_ARTIC_H

#include <stdint.h>

enum {
    SART_PICK_ALT    = 0u,  /* Alternate down/up plectrum */
    SART_FINGERSTYLE = 1u,  /* Warm rounded flesh pluck */
    SART_PALM_MUTE   = 2u,  /* Muted bridge damping + punch */
    SART_STRUM_DU    = 3u,  /* Staggered down/up strum feel */
    SART_RASGUEO     = 4u,  /* Rapid 4-stroke flamenco fan roll */
    SART_LEGATO_HP   = 5u,  /* Hammer-on / pull-off soft re-excitation */
    SART_SLIDE_GLISS = 6u,  /* Pitch slide into target note */
    SART_PINCH_HARM  = 7u,  /* Squealing plectrum harmonic */
    SART_NAT_HARM    = 8u,  /* Bell-pure natural fret harmonic */
    SART_TREM_DEAD   = 9u,  /* Rapid tremolo / muted dead ghost note */
    SART_N_TECH      = 10u
};

#define SART_FLAG_LATCH      (1u << 0)
#define SART_FLAG_AT_PM      (1u << 1)
#define SART_FLAG_MW_PINCH   (1u << 2)
#define SART_FLAG_KEYSWITCH  (1u << 3)

#define SART_KS_BASE_NOTE    24u /* C1 */
#define SART_KS_LAST_NOTE    33u /* A1 */

typedef struct {
    uint8_t tech;          /* SART_* 0..9 */
    uint8_t pick_pos;      /* 0 = BRIDGE (bright twang) .. 127 = NECK (warm round) */
    uint8_t depth;         /* 0..127 articulation intensity */
    uint8_t flags;         /* SART_FLAG_* */
    uint8_t stroke_tog;    /* internal down/up alternator */
    uint8_t oneshot;       /* momentary armed trigger */
    uint8_t ks_note;       /* last keyswitch note */
    uint8_t pick_override; /* 1 only when user/DSL explicitly overrides pick_pos/tech */
    uint8_t inited;
} ul_sartic_cfg_t;

static ul_sartic_cfg_t ul_sartic_cfg[NTRK];

static inline int ul_sartic_is_string_eng(uint32_t eng)
{
    return (eng == 51u /* PHYS 2 */ || eng == 37u /* RINGS */ || eng == 95u /* PORT-HAM */);
}

static inline void ul_sartic_ensure_init(uint32_t ti)
{
    ti %= NTRK;
    if (!ul_sartic_cfg[ti].inited) {
        ul_sartic_cfg[ti].tech = SART_PICK_ALT;
        ul_sartic_cfg[ti].pick_pos = 48u;
        ul_sartic_cfg[ti].depth = 96u;
        /* Keyswitches C1..A1 are opt-in so low-octave bass/MIDI tests are never swallowed */
        ul_sartic_cfg[ti].flags = SART_FLAG_LATCH | SART_FLAG_AT_PM | SART_FLAG_MW_PINCH;
        ul_sartic_cfg[ti].stroke_tog = 0u;
        ul_sartic_cfg[ti].oneshot = 0u;
        ul_sartic_cfg[ti].ks_note = 0u;
        ul_sartic_cfg[ti].pick_override = 0u;
        ul_sartic_cfg[ti].inited = 1u;
    }
}

static inline void ul_sartic_set_cfg(uint32_t ti, uint8_t tech, uint8_t pick_pos, uint8_t depth, uint8_t flags)
{
    ti %= NTRK;
    ul_sartic_ensure_init(ti);
    ul_sartic_cfg[ti].tech = (uint8_t)(tech % SART_N_TECH);
    ul_sartic_cfg[ti].pick_pos = pick_pos > 127u ? 127u : pick_pos;
    ul_sartic_cfg[ti].depth = depth > 127u ? 127u : depth;
    ul_sartic_cfg[ti].flags = flags & 0x0Fu;
    ul_sartic_cfg[ti].pick_override = 1u;
}

static inline void ul_sartic_trigger(uint32_t ti, uint8_t tech)
{
    ti %= NTRK;
    ul_sartic_ensure_init(ti);
    ul_sartic_cfg[ti].tech = (uint8_t)(tech % SART_N_TECH);
    ul_sartic_cfg[ti].oneshot = 1u;
}

/* Intercept MIDI keyswitch notes C1..A1 (24..33) when enabled on string engines.
 * Returns 1 if consumed as a keyswitch (do not sound a note). */
static inline int ul_sartic_try_keyswitch(uint32_t ti, uint32_t eng, uint32_t note)
{
    ti %= NTRK;
    if (!ul_sartic_is_string_eng(eng)) return 0;
    ul_sartic_ensure_init(ti);
    if (!(ul_sartic_cfg[ti].flags & SART_FLAG_KEYSWITCH)) return 0;
    if (note >= SART_KS_BASE_NOTE && note <= SART_KS_LAST_NOTE) {
        ul_sartic_cfg[ti].tech = (uint8_t)(note - SART_KS_BASE_NOTE);
        ul_sartic_cfg[ti].ks_note = (uint8_t)note;
        ul_sartic_cfg[ti].oneshot = 1u;
        ul_sartic_cfg[ti].pick_override = 1u;
        return 1;
    }
    return 0;
}

/* Compute effective live articulation index factoring AT->PALM_MUTE and MW->PINCH_HARM */
static inline uint8_t ul_sartic_effective_tech(uint32_t ti, uint32_t mw_val, uint32_t at_val)
{
    ti %= NTRK;
    ul_sartic_ensure_init(ti);
    uint8_t tech = ul_sartic_cfg[ti].tech;
    if ((ul_sartic_cfg[ti].flags & SART_FLAG_AT_PM) && at_val >= 82u)
        return SART_PALM_MUTE;
    if ((ul_sartic_cfg[ti].flags & SART_FLAG_MW_PINCH) && mw_val >= 96u)
        return SART_PINCH_HARM;
    return tech;
}

#endif /* UNLEASHED_UL_STRING_ARTIC_H */
