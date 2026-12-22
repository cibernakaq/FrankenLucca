/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.33 Sample-Accurate Core Note Repeat Engine (MPC-style rolls synced to song BPM).
 * Pure portable C11, zero heap, zero locks.
 */
#ifndef UL_NOTE_REPEAT_H
#define UL_NOTE_REPEAT_H

#include <stdint.h>

enum {
    UL_NR_OFF = 0,
    UL_NR_1_4 = 1,
    UL_NR_1_8 = 2,
    UL_NR_1_8T = 3,
    UL_NR_1_16 = 4,
    UL_NR_1_16T = 5,
    UL_NR_1_32 = 6,
    UL_NR_1_32T = 7,
    UL_NR_1_64 = 8,
    UL_NR_COUNT = 9
};

static const char *const N_UL_NR_RATE[UL_NR_COUNT] = {
    "OFF", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T", "1/64"
};

/* Numerator / denominator of one repeat period relative to a quarter-note beat */
static inline uint32_t ul_nr_period_samples(uint8_t rate, uint32_t bpm, uint32_t sr)
{
    static const uint8_t DIV_Q[UL_NR_COUNT] = { 0u, 1u, 2u, 3u, 4u, 6u, 8u, 12u, 16u };
    if (rate == 0u || rate >= UL_NR_COUNT) return 0u;
    if (bpm < 30u) bpm = 30u;
    if (bpm > 300u) bpm = 300u;
    uint32_t beat = (sr * 60u) / bpm;
    uint32_t d = DIV_Q[rate];
    uint32_t per = d ? (beat / d) : 0u;
    return per < 64u ? 64u : per;
}

typedef struct {
    uint8_t  rate;       /* UL_NR_OFF .. UL_NR_1_64 */
    uint8_t  held;       /* 1 while pad/key is held */
    uint8_t  note;       /* MIDI note 0..127 */
    uint8_t  vel;        /* Live velocity 1..127 (updates continuously while held) */
    uint8_t  track;      /* Target track 0..7 */
    uint8_t  gate_on;    /* 1 while repeated note is currently gated on */
    uint8_t  pending_off;/* v5.35: 1 when prior note/track needs immediate Note-Off */
    uint8_t  off_track;  /* v5.35: track index for pending Note-Off */
    uint8_t  off_note;   /* v5.35: MIDI note for pending Note-Off */
    uint32_t phase;      /* Samples since last retrigger */
    uint32_t gate_len;   /* Active gate duration in samples */
} ul_note_repeat_t;

static ul_note_repeat_t ul_nr_state;

static inline void ul_nr_schedule_off(void)
{
    if (ul_nr_state.gate_on) {
        ul_nr_state.pending_off = 1u;
        ul_nr_state.off_track = ul_nr_state.track;
        ul_nr_state.off_note = ul_nr_state.note;
        ul_nr_state.gate_on = 0u;
    }
}

static inline void ul_nr_set_rate(uint8_t rate)
{
    ul_nr_state.rate = (rate < UL_NR_COUNT) ? rate : UL_NR_OFF;
    if (ul_nr_state.rate == UL_NR_OFF) {
        ul_nr_schedule_off();
        ul_nr_state.held = 0u;
        ul_nr_state.phase = 0u;
    }
}

static inline void ul_nr_pad_event(uint8_t track, uint8_t note, uint8_t vel, uint8_t down)
{
    uint8_t nt = (uint8_t)(track & 7u);
    uint8_t nn = (uint8_t)(note & 127u);
    if (down) {
        if (ul_nr_state.gate_on && (ul_nr_state.track != nt || ul_nr_state.note != nn))
            ul_nr_schedule_off();
        ul_nr_state.track = nt;
        ul_nr_state.note = nn;
        ul_nr_state.vel = (uint8_t)(vel ? (vel & 127u) : 100u);
        ul_nr_state.held = 1u;
        ul_nr_state.phase = 0u;
    } else if (ul_nr_state.note == nn && ul_nr_state.track == nt) {
        ul_nr_state.held = 0u;
    }
}

static inline void ul_nr_set_live_vel(uint8_t vel)
{
    if (ul_nr_state.held) ul_nr_state.vel = (uint8_t)(vel < 1u ? 1u : (vel > 127u ? 127u : vel));
}

/* Returns bitmask: bit 0 = fire note-on, bit 1 = fire note-off */
static inline uint8_t ul_nr_tick_block(uint32_t nsamples, uint32_t bpm, uint32_t sr)
{
    uint8_t ev = 0u;
    if (ul_nr_state.pending_off) {
        ev |= 4u; /* bit 2: caller MUST send Note-Off to (off_track, off_note) */
        ul_nr_state.pending_off = 0u;
    }
    if (ul_nr_state.rate == UL_NR_OFF) return ev;
    uint32_t per = ul_nr_period_samples(ul_nr_state.rate, bpm, sr);
    if (!per) return 0u;
    if (!ul_nr_state.held) {
        if (ul_nr_state.gate_on) {
            ul_nr_state.gate_on = 0u;
            ev |= 2u;
        }
        ul_nr_state.phase = 0u;
        return ev;
    }
    if (ul_nr_state.phase == 0u && !ul_nr_state.gate_on) {
        ev |= 1u;
        ul_nr_state.gate_on = 1u;
        ul_nr_state.gate_len = (per * 3u) >> 2;
        if (ul_nr_state.gate_len < 32u) ul_nr_state.gate_len = 32u;
    }
    ul_nr_state.phase += nsamples;
    if (ul_nr_state.gate_on && ul_nr_state.phase >= ul_nr_state.gate_len && ul_nr_state.phase < per) {
        ul_nr_state.gate_on = 0u;
        ev |= 2u;
    }
    if (ul_nr_state.phase >= per) {
        ul_nr_state.phase %= per;
        if (ul_nr_state.gate_on) ev |= 2u;
        ev |= 1u;
        ul_nr_state.gate_on = 1u;
        ul_nr_state.gate_len = (per * 3u) >> 2;
        if (ul_nr_state.gate_len < 32u) ul_nr_state.gate_len = 32u;
    }
    return ev;
}

#endif /* UL_NOTE_REPEAT_H */
