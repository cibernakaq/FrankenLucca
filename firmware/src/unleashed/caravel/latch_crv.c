/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 bonszaimusic (Caravel), Felucca Unleashed Contributors
 *
 * Per-track LATCH (OFF / NEW / STACK), reusing the dormant P_ED_FX slot as P_LATCH
 * (exposed on SCL > CHORD Knob 3):
 *   LT_OFF   (0): standard release behavior (zero change)
 *   LT_NEW   (1): released notes keep sounding until the next fresh gesture starts
 *   LT_STACK (2): notes/chords accumulate; pressing an already-latched note toggles it off
 * STOP, switching LATCH -> OFF, or switching to a drum engine releases all latched notes cleanly. */
#ifndef UNLEASHED_CARAVEL_LATCH_H
#define UNLEASHED_CARAVEL_LATCH_H

enum { LT_OFF, LT_NEW, LT_STACK };

static uint32_t crv_latch_mask[NTRK][4];  /* 128-bit bitmask of latched notes per track */
static uint8_t crv_latch_phys[NTRK];      /* physically held keys/MIDI notes in current gesture */
static uint8_t crv_latch_prev[NTRK];      /* last block's LATCH mode per track */

static inline uint32_t crv_latch_mode(const track_t *t)
{
    int32_t v = t->p[P_LATCH];
    return v == LT_NEW ? LT_NEW : v == LT_STACK ? LT_STACK : LT_OFF;
}

static void crv_latch_release_all(track_t *t)
{
    uint32_t ti = trk_index(t), w, b;
    for (w = 0; w < 4u; w++) {
        uint32_t m = crv_latch_mask[ti][w];
        if (!m)
            continue;
        crv_latch_mask[ti][w] = 0;
        for (b = 0; b < 32u; b++) {
            if ((m >> b) & 1u)
                trk_note_off(t, (w << 5) | b);
        }
    }
    crv_latch_phys[ti] = 0;
}

static void crv_latch_block(void)
{
    uint32_t i;
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        uint8_t cur = (uint8_t)((drum_track(t) || t->p[P_AMODE]) ? LT_OFF : crv_latch_mode(t));
        if (crv_latch_prev[i] != LT_OFF && cur == LT_OFF)
            crv_latch_release_all(t);
        crv_latch_prev[i] = cur;
    }
}

/* Returns 1 if LATCH handled/consumed this note_on (e.g., STACK toggle-off); 0 to proceed with trk_note_on */
static int crv_latch_on(track_t *t, uint32_t note)
{
    uint32_t ti = trk_index(t), m = crv_latch_mode(t);
    uint32_t w = (note & 127u) >> 5, bit = 1u << (note & 31u);
    if (m == LT_OFF || t->p[P_AMODE] || drum_track(t))
        return 0;
    if (m == LT_NEW) {
        if (crv_latch_phys[ti] == 0u)
            crv_latch_release_all(t);
        crv_latch_mask[ti][w] |= bit;
        if (crv_latch_phys[ti] < 127u)
            crv_latch_phys[ti]++;
        return 0;
    }
    /* LT_STACK: pressing an already-latched note toggles it OFF */
    if (crv_latch_mask[ti][w] & bit) {
        crv_latch_mask[ti][w] &= ~bit;
        trk_note_off(t, note & 127u);
        return 1;
    }
    crv_latch_mask[ti][w] |= bit;
    if (crv_latch_phys[ti] < 127u)
        crv_latch_phys[ti]++;
    return 0;
}

/* Returns 1 if LATCH suppresses trk_note_off (note stays latched); 0 to release normally */
static int crv_latch_off(track_t *t, uint32_t note)
{
    uint32_t ti = trk_index(t), m = crv_latch_mode(t);
    uint32_t w = (note & 127u) >> 5, bit = 1u << (note & 31u);
    if (crv_latch_phys[ti] > 0u)
        crv_latch_phys[ti]--;
    if (m != LT_OFF && !t->p[P_AMODE] && !drum_track(t) && (crv_latch_mask[ti][w] & bit))
        return 1;
    return 0;
}

#endif /* UNLEASHED_CARAVEL_LATCH_H */
