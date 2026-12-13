/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 bonszaimusic (Caravel), Felucca Unleashed Contributors
 *
 * Live CHORD EXT detector across T1..T4 (SCL > EXT + ED_CRV ops 6..7):
 *   - Observes physically held notes on every track (T1..T4).
 *   - Analyzes pitch classes (root + major/minor/sus/dim quality) in real time.
 *   - On any follower track with SRC = T1..T4, automatically plays chord extensions:
 *       EXT 0: 7th       (maj7 or min7 matching the source triad quality)
 *       EXT 1: 7 + 9     (adds major 9th)
 *       EXT 2: 7 + 9 + 13 (adds 13th)
 *     at OCT (-2..+2), releasing cleanly on chord change, source release, STOP, or SRC = OFF. */
#ifndef UNLEASHED_CARAVEL_CHORD_EXT_H
#define UNLEASHED_CARAVEL_CHORD_EXT_H

static const char *const N_CSRC[] = {"OFF", "T1", "T2", "T3", "T4", "T5", "T6", "T7", "T8"};
static const char *const N_CEXT[] = {"7", "7+9", "7+9+13"};
static const char *const N_CMODE[] = {"AUTO", "KEY"};

typedef struct {
    uint8_t src;   /* 0=OFF, 1..4 = T1..T4 */
    uint8_t ext;   /* 0=7, 1=7+9, 2=7+9+13 */
    int8_t oct;    /* -2..+2 */
    uint8_t mode;  /* 0=AUTO (auto-play when source chord held), 1=KEY (hold only, triggered on key) */
} cext_cfg_t;

typedef struct {
    uint32_t held[4];   /* 128-bit bitmask of physically held notes on this source track */
    uint8_t active[3];  /* extension notes currently sounding on this follower track */
    uint8_t nactive;
    uint8_t det_root;   /* detected root PC 0..11 */
    uint8_t det_minor;  /* 1 if minor/dim quality detected */
    uint8_t det_valid;  /* 1 if >= 2 distinct pitch classes held */
    uint8_t prev_src;
    uint8_t prev_ext;
    int8_t prev_oct;
    uint8_t prev_mode;
} cext_st_t;

static cext_cfg_t cext_cfg[NTRK];
static cext_st_t cext_st[NTRK];
static uint8_t cext_replaying;

static void cext_release_follower(uint32_t ti)
{
    uint32_t i;
    cext_st_t *st;
    if (ti >= NTRK)
        return;
    st = &cext_st[ti];
    if (!st->nactive)
        return;
    cext_replaying = 1u;
    for (i = 0; i < st->nactive; i++)
        trk_note_off(&trk[ti], st->active[i]);
    cext_replaying = 0u;
    st->nactive = 0;
}

static void cext_analyze_source(uint32_t si)
{
    cext_st_t *s = &cext_st[si];
    uint16_t pcs = 0;
    uint32_t w, b, bass = 128u, npcs = 0;

    for (w = 0; w < 4u; w++) {
        uint32_t m = s->held[w];
        if (!m)
            continue;
        for (b = 0; b < 32u; b++) {
            if ((m >> b) & 1u) {
                uint32_t note = (w << 5) | b;
                if (note < bass)
                    bass = note;
                pcs |= (uint16_t)(1u << (note % 12u));
            }
        }
    }
    for (b = 0; b < 12u; b++)
        npcs += (pcs >> b) & 1u;

    if (npcs < 2u || bass >= 128u) {
        s->det_valid = 0;
        return;
    }
    /* Match root by testing bass PC first, then inversions (major/minor triads) */
    {
        uint32_t root = bass % 12u, r;
        int is_min = 0, matched = 0;
        for (r = 0; r < 12u; r++) {
            uint32_t cand = (root + r) % 12u;
            uint16_t rot = (uint16_t)(((pcs >> cand) | (pcs << (12u - cand))) & 0x0FFFu);
            if ((rot & 0x0091u) == 0x0091u) {        /* root + maj3 (4) + 5th (7) */
                root = cand; is_min = 0; matched = 1; break;
            }
            if ((rot & 0x0089u) == 0x0089u) {        /* root + min3 (3) + 5th (7) */
                root = cand; is_min = 1; matched = 1; break;
            }
        }
        if (!matched) {
            uint16_t rot = (uint16_t)(((pcs >> root) | (pcs << (12u - root))) & 0x0FFFu);
            is_min = ((rot >> 3) & 1u) && !((rot >> 4) & 1u);
        }
        s->det_root = (uint8_t)root;
        s->det_minor = (uint8_t)is_min;
        s->det_valid = 1u;
    }
}

static uint32_t cext_build_notes(uint32_t ti, uint8_t out[3])
{
    const cext_cfg_t *c = &cext_cfg[ti];
    uint32_t si, n = 0;
    int32_t base;

    if (!c->src || c->src > NTRK)
        return 0u;
    si = (uint32_t)(c->src - 1u);
    if (si == ti || !cext_st[si].det_valid)
        return 0u;

    /* Base octave around C4 (60) shifted by user OCT (-2..+2) */
    base = 60 + (int32_t)cext_st[si].det_root + (int32_t)c->oct * 12;
    /* 7th: minor 7th (+10) on minor chords, major 7th (+11) on major chords */
    out[n++] = (uint8_t)clamp(base + (cext_st[si].det_minor ? 10 : 11), 24, 108);
    if (c->ext >= 1u)
        out[n++] = (uint8_t)clamp(base + 14, 24, 108); /* 9th */
    if (c->ext >= 2u)
        out[n++] = (uint8_t)clamp(base + 21, 24, 108); /* 13th */
    return n;
}

static void cext_sync_follower(uint32_t ti)
{
    cext_cfg_t *c = &cext_cfg[ti];
    cext_st_t *st = &cext_st[ti];
    uint8_t want[3];
    uint32_t nw = 0, i, same;

    if (!c->src || c->src > NTRK || (uint32_t)(c->src - 1u) == ti || drum_track(&trk[ti])) {
        cext_release_follower(ti);
        return;
    }
    if (c->mode == 1u && !(st->held[0] | st->held[1] | st->held[2] | st->held[3])) {
        cext_release_follower(ti);
        return;
    }
    nw = cext_build_notes(ti, want);
    same = (nw == st->nactive);
    for (i = 0; same && i < nw; i++) {
        if (want[i] != st->active[i])
            same = 0;
    }
    if (same)
        return;

    cext_release_follower(ti);
    if (!nw)
        return;
    cext_replaying = 1u;
    for (i = 0; i < nw; i++) {
        st->active[i] = want[i];
        trk_note_on(&trk[ti], want[i], 96u);
    }
    cext_replaying = 0u;
    st->nactive = (uint8_t)nw;
}

static void cext_note(uint32_t ti, uint32_t note, int on)
{
    uint32_t w, bit, fi;
    if (cext_replaying || ti >= NTRK)
        return;
    w = (note & 127u) >> 5;
    bit = 1u << (note & 31u);
    if (on)
        cext_st[ti].held[w] |= bit;
    else
        cext_st[ti].held[w] &= ~bit;
    cext_analyze_source(ti);
    for (fi = 0; fi < NTRK; fi++) {
        if (cext_cfg[fi].src == ti + 1u || (fi == ti && cext_cfg[fi].mode == 1u && cext_cfg[fi].src))
            cext_sync_follower(fi);
    }
}

static void cext_block(void)
{
    uint32_t fi;
    for (fi = 0; fi < NTRK; fi++) {
        const cext_cfg_t *c = &cext_cfg[fi];
        cext_st_t *st = &cext_st[fi];
        if (c->src != st->prev_src || c->ext != st->prev_ext ||
            c->oct != st->prev_oct || c->mode != st->prev_mode) {
            st->prev_src = c->src;
            st->prev_ext = c->ext;
            st->prev_oct = c->oct;
            st->prev_mode = c->mode;
            cext_sync_follower(fi);
        }
    }
}

static void cext_stop_all(void)
{
    uint32_t ti;
    for (ti = 0; ti < NTRK; ti++) {
        cext_release_follower(ti);
        memset(cext_st[ti].held, 0, sizeof(cext_st[ti].held));
        cext_st[ti].det_valid = 0;
    }
}

static uint8_t cext_oct_stack_get(uint32_t ti) { return chord_oct_stack_get(ti); }
static void cext_oct_stack_set(uint32_t ti, uint32_t v) { chord_oct_stack_set(ti, v); }
static void cext_oct_stack_step(uint32_t ti, int32_t d) { chord_oct_stack_step(ti, d); }
static const char *cext_oct_stack_name(uint32_t ti) { return chord_oct_stack_name(ti); }
static const char *cext_oct_stack_short(uint32_t ti) { return chord_oct_stack_short(ti); }

#endif /* UNLEASHED_CARAVEL_CHORD_EXT_H */
