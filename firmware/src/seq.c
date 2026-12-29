/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Keyboard, scale, arpeggiator, sequencer and transport.
 * Everything here runs in the audio ISR, once per CTL-sample block, and
 * ends in trk_note_on / trk_note_off: engines never see where a note came from.
 * Four tracks, one transport: every track's pattern loops on its own LEN / DIV /
 * SWING / GATE (polymeter). The keys play the selected track; MIDI IN by MENU > MIDI > MIDI IN (G_ROUTE):
 * CH1-4 (0) channels 1..4 play parts 1..4, channels 5..16 are ignored (midi_control.c midi_event); SEL (1)
 * every channel the selected track; 1.2: CH5-8, CH9-12, CH13-16 as CH1-4 on those four channels (midi_base). Their CC1 (mod wheel), CC11 (expression) and channel aftertouch go to
 * the same track's modulation matrix (mod.c; the selected track: the one selected then).
 * A note into an armed track (song.rec) while
 * the transport runs is recorded into its pattern, quantised to its (swung) steps, with its
 * held length as TIE steps (rec_note, rec_hold, rec_release). With the ARP on, the notes the arp
 * plays are recorded, not the keys held (what plays back is what was heard). A key or MIDI note plays a
 * chord when the track's CHRD is on (chord.c): its notes go through the same input as so many keys. */
static const uint16_t SCALE_MASK[] = {
    0xFFF,                                   /* CHR */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),   /* MAJ */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),   /* MIN */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),   /* DOR */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),   /* MIX */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 7) | (1 << 9),                          /* PEN */
    (1 << 0) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 10),                         /* MPEN */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 11),   /* HARM */
    (1 << 0) | (1 << 1) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),   /* PHRY */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 6) | (1 << 7) | (1 << 9) | (1 << 11),   /* LYD */
    (1 << 0) | (1 << 1) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 8) | (1 << 10),   /* LOC */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),   /* MEL (ascending) */
    (1 << 0) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 7) | (1 << 10),              /* BLUES (minor) */
    (1 << 0) | (1 << 2) | (1 << 4) | (1 << 6) | (1 << 8) | (1 << 10),              /* WHOLE */
    (1 << 0) | (1 << 1) | (1 << 3) | (1 << 4) | (1 << 6) | (1 << 7) | (1 << 9) | (1 << 10), /* DIMHW */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 8) | (1 << 9) | (1 << 11), /* DIMWH */
#if FELUCCA_UNLEASHED
    (1 << 0) | (1 << 1) | (1 << 5) | (1 << 7) | (1 << 8),                          /* IN (陰: mi fa la ti do) */
    (1 << 0) | (1 << 2) | (1 << 5) | (1 << 7) | (1 << 9),                          /* YO (陽: mi fa# la ti do#) */
    (1 << 0) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 10),                         /* MINYO (民謡: mi sol la ti re) */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 7) | (1 << 8),                          /* HIRA (平調子: C D Eb G Ab) */
    (1 << 0) | (1 << 1) | (1 << 5) | (1 << 6) | (1 << 10),                         /* IWATO (岩戸: C Db F Gb Bb) */
    (1 << 0) | (1 << 2) | (1 << 3) | (1 << 7) | (1 << 9),                          /* KUMOI (雲井: C D Eb G A) */
    (1 << 0) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 11),                         /* RYUKYU (琉球: C E F G B) */
#endif
};

#define KB_SILENT 255u
static uint32_t kb_prev;
static volatile uint8_t kb_boot_hold;    /* #137: set from power-on to the end of the splash (main.c): the keys sound nothing,
                                          * and one held across its end stays silent until it is let go and pressed again */
static uint8_t kb_note[27], kb_trk[27];  /* per key: the note it started and on which track */
#if FELUCCA_UNLEASHED
static uint8_t kb_tmask[27], kb_note_m[27][NTRK];   /* 4-bit track mask and per-track mapped note for PARTS */
#endif
static uint8_t in_key;                   /* the key (+ 1) whose notes go into input_on now (key_on), 0: none (MIDI IN) */
static uint8_t kb_vel = 100;             /* 1.5.6 (#84): the keys' velocity (MENU > SELECT VEL, ui_input.c sel_play) */
/* #191: where each track's held[i] came from, so the arp maps it again as it plays (arp_list: TRN, ROOT, SCALE, QNT as
 * they are now). held_key: the key + 1 (bits 0..4) and the octave buttons then + 3 (bits 5..7); 0: not a key's own
 * mapping (MIDI IN, the DRUM grid, an engine's own key map), held[i] plays as it is. held_dt: held[i] above the key's
 * note (a CHRD chord's other notes). Out of track_t: its size stays as the audio ISR's trk[] indexing wants it */
static uint8_t held_key[NTRK][16];
static int8_t held_dt[NTRK][16];
static volatile uint8_t kb_asleep;       /* MENU > SCREEN OFF (ui.c): the screen dark or waking, a key pressed now only
                                          * wakes it (silent, no layer, its release nothing) */
static uint8_t last_note = 60;
static volatile uint8_t transport_req;   /* 1 start, 2 stop, 3 restart, 4 pause, 5 resume */
static volatile uint8_t step_record_mask; /* transient per-track STEP REC; never live-write at the playhead */
static volatile uint8_t panic_req;       /* bit per track: release every sounding note (preset / engine change) */
static volatile uint8_t clock_lost;      /* 1.8: an external clock (G_CLOCK 1 USB, 2 TRS) stopped coming: the play
                                          * stopped (the UI says so) */
static volatile uint8_t midi_hint;       /* MIDI IN played track n - 1, which is not the selected one (the UI says so) */
static volatile uint8_t midi_seen;       /* 1.5.5 (#208): bit per track, a MIDI IN note-on played it since the UI last
                                          * looked (ui_input.c midi_follow: the track's light, AUTO SELECT;
                                          * ui.c scr_input: MENU > MIDI > SCREEN WAKE +MIDI) */

static uint32_t trk_index(const track_t *t) { return (uint32_t)(t - trk); }

/* MENU > MIDI > MIDI IN (G_ROUTE, up to 1.1.5 GLO > SYSTEM ROUT): the first channel (0..15) of the block of four that
 * plays tracks 1..4, -1 with SEL, -2 with TRACK (each track its own: song.mch). Stored
 * 0 CH1-4, 1 SEL, then (1.2, Discussion #143) 2 CH5-8, 3 CH9-12, 4 CH13-16, (1.5.5, #202) 5 TRACK */
#if FELUCCA_UNLEASHED
#ifndef ROUTE_FOLW
#define ROUTE_FOLW 7
#endif
#endif

static int32_t midi_base(void)
{
    uint32_t r = (uint32_t)song.g[G_ROUTE];
#if FELUCCA_UNLEASHED
    return (r == ROUTE_SEL || r == ROUTE_MPE) ? -1 : r == ROUTE_TRACK ? -2 : r == ROUTE_FOLW ? 0 : r ? (int32_t)(r - 1u) * 4 : 0;
#else
    return r == ROUTE_SEL ? -1 : r == ROUTE_TRACK ? -2 : r ? (int32_t)(r - 1u) * 4 : 0;
#endif
}
/* MIDI channel 0..15 of track i (keys -> MIDI out): its channel in ROUT's block (SEL, CH1-4: 1..4); TRACK its own (OMNI,
 * OFF: as CH1-4) */
static uint32_t trk_midi_ch(uint32_t i)
{
#if FELUCCA_UNLEASHED
    if (ul_opq[i % NTRK].tx_ch)
        return (uint32_t)((ul_opq[i % NTRK].tx_ch - 1u) & 15u);
#endif
    int32_t b = midi_base();
    uint32_t r = (uint32_t)song.g[G_ROUTE];
    uint32_t span = (r == 0u
#if FELUCCA_UNLEASHED
                     || r == ROUTE_FOLW
#endif
                    ) ? NPART : 4u;
    if (b == -2)
        return mch_get(i) < 16u ? mch_get(i) : i % NTRK;
    return (b > 0 ? (uint32_t)b : 0u) + i % span;
}

#if FELUCCA_UNLEASHED
static int drum_track(const track_t *t) {
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    return e == &ENG_DRUM || e == &ENG_DRUMX || e == &ENG_HEX;
}
#else
static int drum_track(const track_t *t) { return ENGINES[eng_idx(t->eng_req)] == &ENG_DRUM; }
#endif

/* the 27 keys from F: black or white, and the key's place among the keys of its colour (white 0..15, black
 * 0..10). The DRUM grid: white keys are steps, black keys 1..8 lanes, 9 ACC, 10 / 11 the page */
static int key_black(uint32_t k) { return (int)((0x54Au >> ((k + 5u) % 12u)) & 1u); }
static uint32_t key_place(uint32_t k)
{
    uint32_t i, n = 0;
    for (i = 0; i < k; i++)
        n += (uint32_t)(key_black(i) == key_black(k));
    return n;
}
enum { GK_ACC = NLANE, GK_PGDN, GK_PGUP };       /* black keys 9..11 on the grid */
/* the DRUM grid: key k's lane note (black keys 1..8), KB_SILENT for the rest. Out of line (1.5): called from the audio
 * ISR's key loop only on a key change; inlined there, its % 12 and key_place's loop sat in the ISR's static cost
 * (tests/target_budget.py) for a path that runs once per key press */
static __attribute__((noinline)) uint8_t grid_key_note(uint32_t k)
{
    return key_black(k) && key_place(k) < NLANE ? DRUM_LANE_NOTE[key_place(k)] : KB_SILENT;
}
/* GLO > SONG (song.grid 3): key k's slot, the white keys A3 B3 C4 D4 (white places 2..5: keys 4 6 7 9 from F) A..D; -1 = a
 * key that plays. A table, not key_place (a loop); the audio ISR's key loop reads SONG_KEYS, the same keys */
#define SONG_KEYS (1u << 4 | 1u << 6 | 1u << 7 | 1u << 9)
static int32_t song_key(uint32_t k)
{
    static const int8_t S[10] = {-1, -1, -1, -1, 0, -1, 1, 2, -1, 3};
    return k < 10u ? S[k] : -1;
}

static uint32_t scale_mask(const track_t *t)
{
    return SCALE_MASK[clamp(t->p[P_SCALE], 0, sizeof SCALE_MASK / sizeof SCALE_MASK[0] - 1)];
}

/* note n moved down onto the track's scale (ROOT, SCALE): QNT SNAP's keys and QNT SEQ's sequenced notes */
static int32_t scale_snap(const track_t *t, int32_t n)
{
    uint32_t mask = scale_mask(t), guard = 12;
    while (guard-- && !((mask >> (uint32_t)((n - t->p[P_ROOT] + 120) % 12)) & 1u))
        n--;
    return n;
}

enum { QN_OFF, QN_SNAP, QN_WHITE, QN_SEQ, QN_SEQT };   /* P_QUANT (SEQ+T, 1.5.6 #218: appended; older firmware loads SEQ) */

/* the engine's own key map (DRUM's GM map, slices) for key k, -1 none */
static int32_t kb_engine(const track_t *t, uint32_t k)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];   /* (the engine it switches to) */
    return e->keys ? e->keys(t, k) : -1;
}

/* key k's note with the octave buttons at oct: QNT, ROOT, SCALE, TRN (KB_SILENT: a black key under WHITE). The keys
 * (kb_map) and the arp's latched keys (arp_list, #191: as the keys play now, the octave they were pressed in) */
static uint32_t kb_pitch(const track_t *t, uint32_t k, int32_t oct)
{
    static const int8_t DEGREE[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6};
    int32_t n = 53 + (int32_t)k;
    if (t->p[P_QUANT] == QN_SNAP || t->p[P_QUANT] >= QN_SEQ)   /* SNAP (and SEQ, SEQ+T): every key, rounded down */
        return (uint32_t)clamp(scale_snap(t, n + 12 * oct + t->p[P_TRANS]), 0, 127);
    if (t->p[P_QUANT] == QN_WHITE) {                    /* WHITE: white keys walk the scale, black keys are silent */
        uint32_t mask = scale_mask(t), i;
        int32_t count = 0, degree = DEGREE[n % 12], wo;
        if (degree < 0)
            return KB_SILENT;
        /* C4 is the root. Walk scale degrees on successive white keys, including
         * below C4; scales with 5, 6, 8 or 12 notes still have no duplicated degrees. */
        degree += (n / 12 - 5) * 7;
        for (i = 0; i < 12u; i++)
            count += (mask >> i) & 1u;
        wo = degree / count;
        degree %= count;
        if (degree < 0) {
            degree += count;
            wo--;
        }
        for (i = 0; i < 12u; i++)
            if ((mask >> i) & 1u) {
                if (!degree)
                    break;
                degree--;
            }
        n = 60 + t->p[P_ROOT] + 12 * wo + (int32_t)i;
    }
    return (uint32_t)clamp(n + 12 * oct + t->p[P_TRANS], 0, 127);
}

static uint32_t kb_map(const track_t *t, uint32_t k)
{
    int32_t n = kb_engine(t, k);
    return n >= 0 ? (uint32_t)n : kb_pitch(t, k, song.octave);
}

#include "chord.c"

/* ------------------------------------------------------------- arp --- */
static void arp_add(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t i, k = in_key - 1u;
    if ((t->p[P_AHOLD]
#if FELUCCA_UNLEASHED
         || t->p[P_LATCH]
#endif
        ) && t->arp_phys == 0u)
        t->nheld = 0;                               /* new chord replaces the latched one */
    t->arp_phys++;                                  /* every key-down: arp_remove counts every key-up */
    for (i = 0; i < t->nheld; i++)
        if (t->held[i] == note) {
#if FELUCCA_UNLEASHED
            ul_arp_held_vel[trk_index(t) % NTRK][i] = (uint8_t)clamp((int32_t)vel, 1, 127);
#endif
            return;                                 /* repeated note-on: not a new note */
        }
    if (t->nheld < 16u) {
        /* #191: a key the track's scale keyboard maps (not the DRUM grid, not an engine's own map) is kept as that
         * key, so TRN, ROOT, SCALE and QNT reach the notes the arp holds (arp_list); the octave stays the one it was
         * pressed in. Anything else (MIDI IN) plays as it came, as before */
        uint8_t *hk = held_key[trk_index(t)];
        hk[t->nheld] = in_key && song.grid != 1u && kb_engine(t, k) < 0
                           ? (uint8_t)(in_key | (uint32_t)(song.octave + 3) << 5) : 0u;
#if FELUCCA_UNLEASHED
        held_dt[trk_index(t)][t->nheld] = (int8_t)(hk[t->nheld] ? (int32_t)note - kb_note_m[k][trk_index(t)] : 0);
        ul_arp_held_vel[trk_index(t) % NTRK][t->nheld] = (uint8_t)clamp((int32_t)vel, 1, 127);
#else
        held_dt[trk_index(t)][t->nheld] = (int8_t)(hk[t->nheld] ? (int32_t)note - kb_note[k] : 0);
        (void)vel;
#endif
        t->held[t->nheld++] = (uint8_t)note;
    }
    if (t->nheld == 1u) {
#if FELUCCA_UNLEASHED
        uint8_t cs = ul_arp_v536[trk_index(t) % NTRK].clk_sync;
        if (song.playing && (cs == UL_ASYNC_BEAT || cs == UL_ASYNC_BAR)) {
            uint32_t step_b = (cs == UL_ASYNC_BAR) ? (beat_samples() * 4u) : beat_samples();
            uint32_t cur = t->seq_pos + ((cs == UL_ASYNC_BAR) ? ((uint32_t)(t->seq_idx & 3u) * beat_samples()) : 0u);
            uint32_t rem = step_b ? (cur % step_b) : 0u;
            t->arp_pos = rem;
        } else {
            t->arp_pos = 0xFFFFFFF;                 /* fire on this block */
        }
#else
        t->arp_pos = 0xFFFFFFF;                     /* fire on this block */
#endif
        t->arp_idx = 0xFFFFFFFFu;
#if FELUCCA_UNLEASHED
        fumi_oro_reset(trk_index(t));
#endif
    }
}

static void arp_remove(track_t *t, uint32_t note)
{
    uint32_t i, k = 0;
    uint8_t *hk = held_key[trk_index(t)];
    int8_t *dt = held_dt[trk_index(t)];
    if (t->arp_phys)
        t->arp_phys--;
    if (t->p[P_AHOLD]
#if FELUCCA_UNLEASHED
        || t->p[P_LATCH]
#endif
    )
        return;
    for (i = 0; i < t->nheld; i++)
        if (t->held[i] != note) {
            hk[k] = hk[i];
            dt[k] = dt[i];
#if FELUCCA_UNLEASHED
            ul_arp_held_vel[trk_index(t) % NTRK][k] = ul_arp_held_vel[trk_index(t) % NTRK][i];
#endif
            t->held[k++] = t->held[i];
        }
    t->nheld = (uint8_t)k;
}

static void rec_note(track_t *t, uint32_t note, uint32_t vel);
static void rec_release(track_t *t, uint32_t note);
static int rec_on(const track_t *t) { return (((song.rec & ~step_record_mask) >> trk_index(t)) & 1u) && song.playing && !chain.running; }

#include "motion.c"

/* the ARP's modes (P_AMODE). Append-only: a stored value keeps its meaning. ORD (1.2, it played as UP before) plays
 * the held notes in the order they were pressed, whatever ARP 2's ORD switch says (that switch orders the list of the
 * other modes). 1.2 (Discussion #95), over the note list (the held notes low to high, or as played,
 * across OCT octaves), C E G held: DNUP G E C E; UP+8 C E G C' (the first note again an octave above the top);
 * CONV C G E (outside in); DIVG E G C (inside out); PINKY C G E G (the top note between the others); THUMB
 * C E C G (the bottom one); WALK a random step up or down the list (bouncing off its ends); CHORD all the held
 * notes together (the first 4), an octave higher each step through OCT */
enum { AM_OFF, AM_UP, AM_DN, AM_UPDN, AM_RND, AM_ORD, AM_REPEAT, AM_DNUP, AM_UP8, AM_CONV, AM_DIVG, AM_PINKY,
       AM_THUMB, AM_WALK, AM_CHORD
#if FELUCCA_UNLEASHED
       , AM_TURING, AM_INCL, AM_TRILL, AM_OROSHI
       , AM_POLY, AM_EUCLID, AM_MARKOV, AM_BROKEN, AM_HOLLOW, AM_SEQARP
       , AM_STRUM
       , AM_LSYS, AM_CA1D, AM_MARKOV2, AM_NEUCLID
#endif
};
#if FELUCCA_UNLEASHED
static uint16_t arp_turing[NTRK];
#endif

/* External clock advances exact quarter notes; sequencer/ARP periods are whole
 * samples. Carry the fractional difference instead of accumulating floor()
 * error each step. Separate carries retain polymeter and each ARP rate. */
#define MIDI_CLOCK_GRID 24000u                    /* fixed units per quarter, divisible by every DIV denominator */
typedef struct { uint32_t remainder; } midi_grid_t;
static midi_grid_t midi_seq_grid[NTRK], midi_arp_grid[NPART], midi_click_grid, midi_beat_grid;
static __attribute__((noinline)) void midi_grid_reset(void)
{
    memset(midi_seq_grid, 0, sizeof midi_seq_grid);
    memset(midi_arp_grid, 0, sizeof midi_arp_grid);
    memset(&midi_click_grid, 0, sizeof midi_click_grid);
    memset(&midi_beat_grid, 0, sizeof midi_beat_grid);
}
static __attribute__((noinline)) uint32_t midi_grid_advance(midi_grid_t *g, uint32_t n, uint32_t div)
{
    uint32_t quarter = beat_samples();
    if (div < 6u) quarter = (quarter / DIV_DEN[div]) * DIV_DEN[div];
    /* n <= GRID/2 and quarter <= 66150: numerator fits uint32_t. */
    uint32_t numerator = n * quarter + g->remainder;
    uint32_t samples = numerator / MIDI_CLOCK_GRID;
    g->remainder = numerator % MIDI_CLOCK_GRID;
    return samples;
}
static __attribute__((noinline)) uint32_t midi_seq_preview(const track_t *t, uint32_t n)
{
    midi_grid_t copy = midi_seq_grid[trk_index(t)];
    return midi_grid_advance(&copy, n, (uint32_t)t->p[P_SDIV]);
}

static void arp_forget(track_t *t)               /* (its notes ended otherwise: trk_all_off) */
{
    t->arp_note = t->arp_ch[0] = t->arp_ch[1] = t->arp_ch[2] = 0;
#if FELUCCA_UNLEASHED
    {
        uint32_t ti = trk_index(t) % NTRK;
        ul_arp_rt[ti].rat_left = 0u;
        t->slide_glide = 0u;
    }
#endif
}

/* CHORD's notes. Not inlined: they run once an arp step, and kept out of the audio ISR's loop over the tracks
 * (tests/target_budget.py) */
static __attribute__((noinline)) void arp_chord_off(track_t *t, int rec)   /* the other notes end */
{
    uint32_t i;
    for (i = 0; i < 3u; i++)
        if (t->arp_ch[i]) {
            if (rec)
                rec_release(t, t->arp_ch[i]);
            trk_note_off(t, t->arp_ch[i]);
            t->arp_ch[i] = 0;
        }
}

static __attribute__((noinline)) void arp_chord(track_t *t, const uint32_t *list, uint32_t n)
{
    uint32_t i, nt, top = 0, o = t->arp_idx % (uint32_t)(t->p[P_AOCT] > 0 ? t->p[P_AOCT] : 1);
#if FELUCCA_UNLEASHED
    uint32_t ti = trk_index(t) % NTRK;
#endif
    if (n > 4u)
        n = 4u;
    if (t->p[P_AMODE] == AM_CHORD) {
        uint8_t pw = ul_arp_poly_w[ti];
        ul_arp_poly_meta[ti][pw] = 0u;
        for (uint32_t ci = 0; ci < 4u; ci++) ul_arp_poly_notes[ti][pw][ci] = 0u;
        for (uint32_t ci = 0; ci < n; ci++) {
            uint32_t c_nt = (uint32_t)clamp((int32_t)list[ci] + 12 * (int32_t)o, 0, 127);
            ul_arp_poly_notes[ti][pw][ci] = (uint8_t)c_nt;
        }
        ul_arp_poly_w[ti] = (uint8_t)((pw + 1u) & 31u);
        if (ul_arp_poly_cnt[ti] < 32u) ul_arp_poly_cnt[ti]++;
    }
    for (i = 0; i < n; i++) {                       /* the held notes (sorted or as played), o octaves up */
        nt = (uint32_t)clamp((int32_t)list[i] + 12 * (int32_t)o, 0, 127);
        if (nt == 127u && top++)
            continue;                               /* (notes clamped onto the top one: once) */
        if (!t->arp_note)
            t->arp_note = (uint8_t)nt;
        else
            t->arp_ch[i - 1u] = (uint8_t)nt;
#if FELUCCA_UNLEASHED
        uint32_t cvel = ul_arp_calc_vel(ti, t->arp_idx, ul_arp_held_vel[ti][i & 15u], rng());
#else
        uint32_t cvel = 100u;
#endif
        if (rec_on(t))
            rec_note(t, nt, cvel);
        trk_note_on(t, nt, cvel);
    }
}

static void arp_silence(track_t *t)              /* the sounding arp note(s) end */
{
    if (t->arp_ch[0] | t->arp_ch[1] | t->arp_ch[2])
        arp_chord_off(t, 0);
    trk_note_off(t, t->arp_note);
    t->arp_note = 0;
}

static void arp_off(track_t *t)                  /* the sounding arp note(s) end (a recorded one too) */
{
    if (t->arp_ch[0] | t->arp_ch[1] | t->arp_ch[2])
        arp_chord_off(t, rec_on(t));
    trk_note_off(t, t->arp_note);
    if (rec_on(t))
        rec_release(t, t->arp_note);
    t->arp_note = 0;
}

/* the place in the note list (len notes) the step arp_idx plays (not inlined, as arp_chord); UP+8 adds its note */
static __attribute__((noinline)) uint32_t arp_pick(track_t *t, uint32_t *list, uint32_t len)
{
    uint32_t i = t->arp_idx, m = (uint32_t)t->p[P_AMODE], cyc, k, w;
#if FELUCCA_UNLEASHED
    if (m >= AM_POLY || ul_arp_cfg[trk_index(t)].euclid_k > 0u) {
        if (m >= AM_POLY) return ul_arp_pick(t, m, list, len);
        (void)ul_arp_pick(t, m, list, len); /* apply global Euclidean gate mask */
    }
#endif
    if (m == AM_UP8 && len < 64u)                   /* UP+8: the first note again over the top */
        list[len++] = (uint32_t)clamp((int32_t)list[0] + 12 * t->p[P_AOCT], 0, 127);
    cyc = len > 1u ? 2u * len - 2u : 1u;
    k = i % cyc;
    switch (m) {
    case AM_DN:
        return len - 1u - i % len;
    case AM_UPDN:
        return k < len ? k : cyc - k;
    case AM_DNUP:
        return k < len ? len - 1u - k : k - (len - 1u);
    case AM_RND:
        return rng() % len;
    case AM_CONV:
    case AM_DIVG:
        k = i % len;
        if (m == AM_DIVG)
            k = len - 1u - k;
        return (k & 1u) ? len - 1u - k / 2u : k / 2u;
    case AM_PINKY:
        return len < 2u ? 0u : (k & 1u) ? len - 1u : k / 2u;
    case AM_THUMB:
        return len < 2u ? 0u : (k & 1u) ? 1u + k / 2u : 0u;
#if FELUCCA_UNLEASHED
    case AM_TURING: {
        uint32_t tk = trk_index(t);
        uint16_t r = arp_turing[tk], fb;
        if (!r)
            r = (uint16_t)(0xACE1u ^ (tk * 0x9E37u));
        fb = (uint16_t)(((r >> 0) ^ (r >> 2) ^ (r >> 3) ^ (r >> 5)) & 1u);
        r = (uint16_t)((r >> 1) | (fb << 15));
        if ((rng() & 7u) == 0u)
            r ^= (uint16_t)(1u << (rng() & 15u));
        arp_turing[tk] = r;
        return r % len;
    }
    case AM_TRILL:
        return (len < 2u) ? 0u : ((i & 1u) ? 1u : 0u);
    case AM_OROSHI:
        return len - 1u - (i % len);
    case AM_INCL: {
        uint32_t m2 = i % (2u * len);
        return m2 < len ? m2 : 2u * len - 1u - m2;
    }
#endif
    case AM_WALK:
        w = t->arp_walk;
        if (!i)
            w = 0;                                  /* (from the bottom) */
        else if (w >= len)
            w = len - 1u;                           /* (notes let go) */
        else if (len > 1u)
            w = !w ? 1u : w == len - 1u ? w - 1u : (rng() >> 7) & 1u ? w + 1u : w - 1u;
        t->arp_walk = (uint8_t)w;
        return w;
    default:
        return i % len;
    }
}

/* n: samples the arp advances by (the external clock's while it runs, 0 stopped); gate_n: samples its
 * gate counts down by (real time when the external transport stops: a tapped or latched note still ends) */
static volatile uint32_t beat_pos, beat_n;      /* samples into the beat, the beat of the bar (0..3) */

/* the metronome (click.c) and the count-in (1.1, Discussion #131). The click follows the song tempo's quarter notes
 * (BPM, or the external clock's 24 pulses), 4 to the bar, the first accented, whatever a track's DIV or SWING: a beat is
 * four 1/16 steps as the sequencer counts them (click_beat_len: 4 x div_samples(1/16), which may be a few samples
 * shorter than beat_samples, so the click never drifts from the 1/16 tracks it is recorded against). clk_pos and
 * clk_step count the 1/16 steps as seq_tick counts a 1/16 track's (and midi_clock_pulse rescales clk_pos with them when
 * an external clock's tempo moves): CLK_START at seq_start clicks the first beat in the block step 0 starts in, and
 * beat k in the block a 1/16 track's step 4k starts in (every 4th step; step 0 of 16, the bar's first, accented).
 * The count-in: with MENU > COUNT-IN on, PLAY from stop with a track armed (REC while stopped starts PLAY too) on
 * the internal clock counts cin_total beats first (1 or 2 bars, clicked whatever CLICK is), then
 * starts the sequencer at step 1 exactly that many beats later (song.playing stays 0 until then: nothing plays or
 * records; the keys sound). A note into an armed track in the count-in's last eighth (the second half of its last
 * beat) is recorded onto step 1 when it starts (cin_keep, cin_flush), held on or let go as it was. An external clock
 * never counts in (its Start starts). STOP (seq_stop) cancels it. */
#define CLK_START 0xFFFFFFFFu
static uint32_t clk_pos = CLK_START, clk_step;  /* samples into the 1/16 step, the step of the bar (0..15) */
static volatile uint8_t cin_left, cin_total;    /* the count-in's beats still to come (0: none), of how many */
static volatile uint32_t cin_pos;               /* samples into its beat playing */
static uint8_t cin_flush;                       /* the count-in ended in this block: record what was kept */
static uint8_t cin_note[NTRK][4], cin_vel[NTRK][4], cin_n[NTRK], cin_up[NTRK];   /* kept notes; cin_up bit k: let go */
static int seq_counting(void) { return cin_left != 0u; }
static uint32_t click_beat_len(void) { return 4u * div_samples(2); }   /* DIV 2: 1/16 */
static int click_wanted(void)                  /* CLICK REC: while a track is armed (not in a song: no recording) */
{
    return click_mode == CLICK_ON || (click_mode == CLICK_REC && song.rec && !chain.running);
}
/* the arp's note list (list, its length returned; 0: nothing to play): the held notes (sorted or as played) over OCT
 * octaves, *cnt of them. #191: the notes as they play now, a key's mapped again through kb_pitch (TRN, ROOT, SCALE,
 * QNT now, the octave it was pressed in; a chord's note as far above it), the rest (MIDI IN) as they came; each once
 * (two keys may meet on one note now), a key silent now (a black key, QNT WHITE since) left out. With nothing changed
 * since the keys were pressed, exactly the list of held[] as before */
static uint32_t arp_list(const track_t *t, uint32_t *list, uint32_t *cnt)
{
    uint32_t i, j, n = 0, x, s, last = 0, len = 0, o;
    const uint8_t *hk = held_key[trk_index(t)];
    const int8_t *dt = held_dt[trk_index(t)];
    for (i = 0; i < t->nheld; i++) {
        x = t->held[i];
        if ((s = hk[i]) != 0u) {
            x = kb_pitch(t, (s & 31u) - 1u, (int32_t)(s >> 5) - 3);
            if (x == KB_SILENT)
                continue;
            x = (uint32_t)clamp((int32_t)x + dt[i], 0, 127);
        }
        last = x;
        for (j = 0; j < n && list[j] != x; j++)
            ;
        if (j == n)
            list[n++] = x;
    }
    *cnt = n;
    if (!t->p[P_AORDER] && t->p[P_AMODE] != AM_ORD)   /* (ORD: as pressed, held[] keeps that order) */
        for (i = 1; i < n; i++)
            for (j = i; j > 0 && list[j - 1] > list[j]; j--) {
                x = list[j];
                list[j] = list[j - 1];
                list[j - 1] = x;
            }
#if FELUCCA_UNLEASHED
    {
        uint32_t ao = (uint32_t)(t->p[P_AOCT] > 0 ? t->p[P_AOCT] : 1);
        uint8_t ost = ul_arp_v536[trk_index(t) % NTRK].oct_style;
        if (ost == 1u && ao > 1u) { /* DN: descending octaves */
            for (o = ao; o > 0u; o--)
                for (i = 0; i < n && len < 64u; i++)
                    list[len++] = clamp((int32_t)list[i] + 12 * (int32_t)(o - 1u), 0, 127);
        } else if ((ost == 2u || ost == 3u) && ao > 1u) { /* BI / BOUNCE: up then down */
            for (o = 0; o < ao; o++)
                for (i = 0; i < n && len < 64u; i++)
                    list[len++] = clamp((int32_t)list[i] + 12 * (int32_t)o, 0, 127);
            uint32_t top_o = (ost == 3u && ao > 2u) ? (ao - 1u) : ao;
            for (o = top_o; o > 1u; o--)
                for (i = 0; i < n && len < 64u; i++)
                    list[len++] = clamp((int32_t)list[i] + 12 * (int32_t)(o - 2u), 0, 127);
        } else {
            for (o = 0; o < ao; o++)
                for (i = 0; i < n && len < 64u; i++)
                    list[len++] = clamp((int32_t)list[i] + 12 * (int32_t)o, 0, 127);
        }
    }
#else
    for (o = 0; o < (uint32_t)t->p[P_AOCT]; o++)
        for (i = 0; i < n && len < 64u; i++)
            list[len++] = clamp((int32_t)list[i] + 12 * (int32_t)o, 0, 127);
#endif
    if (n && t->p[P_AMODE] == AM_REPEAT) { list[0] = last; len = 1; } /* REPEAT: last played note, no octave traversal */
    return len;
}

/* an arp step starts (period: its length): the next note of the list. Not inlined: once a step, kept out of the audio
 * ISR's loop over the tracks (tests/target_budget.py) */
static __attribute__((noinline)) void arp_fire(track_t *t, uint32_t period)
{
    uint32_t cnt, list[64], len, j;
    if (!(len = arp_list(t, list, &cnt))) {        /* (every key silent now: QNT WHITE's black keys) */
        if (t->arp_note)
            arp_off(t);
        return;
    }
    t->arp_idx++;
#if FELUCCA_UNLEASHED
    {
        uint32_t ti = trk_index(t) % NTRK;
        uint32_t dr = ul_arp_cfg[ti].step_drift;
        ul_arp_rt[ti].drift_q8 = dr ? (int16_t)((((int32_t)(rng() & 511u) - 256) * (int32_t)dr) / 100) : 0;
        ul_arp_rt[ti].skip_step = 0u;
    }
    if (t->p[P_AMODE] == AM_SEQARP) {
        (void)ul_arp_seq_fire(t, list, len, cnt, period);
        return;
    }
#endif
    j = t->p[P_AMODE] == AM_CHORD ? 0u : arp_pick(t, list, len);
#if FELUCCA_UNLEASHED
    if (t->p[P_AMODE] != AM_CHORD && len > 1u) {
        int32_t ent_eff = clamp((int32_t)ul_arp_cfg[trk_index(t)].entropy + (int32_t)ul_sm_arp_ent_d[trk_index(t) % NTRK], 0, 100);
        if (ent_eff > 0 && (int32_t)(rng() % 100u) < ent_eff)
            j = (j + 1u + (rng() % (len > 3u ? 3u : len - 1u))) % len;
    }
#endif
    uint32_t ti_r = trk_index(t) % NTRK;
    uint8_t prev_arp_note = t->arp_note;
    int arp_legato_ovlp = 0;
    {
#if FELUCCA_UNLEASHED
        const ul_arp_v536_cfg_t *ap_chk = &ul_arp_v536[ti_r];
        uint32_t l_st_chk = ap_chk->lane_len ? (t->arp_idx % ap_chk->lane_len) : 0u;
        uint32_t eg_chk = ap_chk->lane_en ? ((ap_chk->lane[l_st_chk].gate_pct >= 128u) ? 140u : (uint32_t)ap_chk->lane[l_st_chk].gate_pct)
                                          : ((ap_chk->legato_gate && t->p[P_AGATE] >= 127) ? 140u : (uint32_t)t->p[P_AGATE]);
        arp_legato_ovlp = (eg_chk > 100u && prev_arp_note != 0u);
#endif
    }
    if (prev_arp_note && !arp_legato_ovlp)
        arp_off(t);
#if FELUCCA_UNLEASHED
    {
        const ul_arp_v536_cfg_t *ap = &ul_arp_v536[ti_r];
        uint32_t l_step = ap->lane_len ? (t->arp_idx % ap->lane_len) : 0u;
        if (ul_arp_rt[ti_r].skip_step || (ap->lane_en && ap->lane[l_step].gate_pct == 0u)) {
            if (prev_arp_note && arp_legato_ovlp) arp_off(t);
            uint8_t pw = ul_arp_poly_w[ti_r];
            ul_arp_poly_notes[ti_r][pw][0] = 0u;
            ul_arp_poly_notes[ti_r][pw][1] = 0u;
            ul_arp_poly_notes[ti_r][pw][2] = 0u;
            ul_arp_poly_notes[ti_r][pw][3] = 0u;
            ul_arp_poly_meta[ti_r][pw] = 1u; /* bit0 = REST */
            ul_arp_poly_w[ti_r] = (uint8_t)((pw + 1u) & 31u);
            if (ul_arp_poly_cnt[ti_r] < 32u) ul_arp_poly_cnt[ti_r]++;
            return;
        }
    }
#endif
    if (t->p[P_AMODE] == AM_CHORD) {
#if FELUCCA_UNLEASHED
        if (ul_arp_rt[trk_index(t)].skip_step) {
            if (t->arp_note) arp_off(t);
            return;
        }
#endif
    }
    if ((uint32_t)(t->p[P_APROB]) >= 127u || ((uint32_t)(t->p[P_APROB]) > 0u && (uint32_t)(rng() & 127u) < (uint32_t)t->p[P_APROB])) {
#if FELUCCA_UNLEASHED
        uint32_t ti_a = trk_index(t) % NTRK;
        const ul_arp_v536_cfg_t *ap = &ul_arp_v536[ti_a];
        uint32_t l_step = ap->lane_len ? (t->arp_idx % ap->lane_len) : 0u;
        uint32_t eff_gate = (uint32_t)t->p[P_AGATE];
        if (ap->lane_en) {
            uint8_t lg = ap->lane[l_step].gate_pct;
            eff_gate = (lg >= 128u) ? 140u : (uint32_t)lg;
        } else if (ap->legato_gate && eff_gate >= 127u) {
            eff_gate = 140u; /* >100% overlap for mono glide/legato */
        }
        t->arp_off = period * eff_gate / 128u;
#else
        t->arp_off = period * (uint32_t)t->p[P_AGATE] / 128u;
#endif
        if (t->p[P_AMODE] == AM_CHORD) {            /* CHORD: the first 4 notes, an octave up each step */
            arp_chord(t, list, cnt);
            return;
        }
        t->arp_note = (uint8_t)list[j];
        {
#if FELUCCA_UNLEASHED
            int32_t note_adj = (int32_t)t->arp_note + (int32_t)ul_sm_arp_off_d[ti_a];
            if (ap->lane_en) note_adj += (int32_t)ap->lane[l_step].oct_off * 12;
            t->arp_note = (uint8_t)clamp(note_adj, 0, 127);
            uint8_t pvel = ul_arp_held_vel[ti_a][j % (cnt ? cnt : 1u)];
            uint32_t vel = (t->p[P_AMODE] == AM_TRILL || t->p[P_AMODE] == AM_OROSHI) ? fumi_arp_vel(t)
                         : (t->p[P_AMODE] == AM_STRUM) ? ul_arp_strum_vel(t)
                         : (uint32_t)ul_arp_calc_vel(ti_a, t->arp_idx, pvel, rng());
            {
                uint32_t sp_note = t->arp_note;
                ul_spice_apply(ti_a, t->arp_idx, 0u, t, &sp_note, &vel);
                t->arp_note = (uint8_t)sp_note;
            }
            t->arp_note = ul_arp_process_note(t, t->arp_note, vel, period);
            if (ap->lane_en && ap->lane[l_step].ratch > 1u && period > 256u) {
                ul_arp_rt[ti_a].rat_left = (uint8_t)(ap->lane[l_step].ratch - 1u);
                ul_arp_rt[ti_a].rat_dur = period / ap->lane[l_step].ratch;
                if (ul_arp_rt[ti_a].rat_dur < 64u) ul_arp_rt[ti_a].rat_dur = 64u;
                ul_arp_rt[ti_a].rat_rem = ul_arp_rt[ti_a].rat_dur;
            }
            {
                uint8_t pw = ul_arp_poly_w[ti_a];
                ul_arp_poly_notes[ti_a][pw][0] = t->arp_note;
                ul_arp_poly_notes[ti_a][pw][1] = 0u;
                ul_arp_poly_notes[ti_a][pw][2] = 0u;
                ul_arp_poly_notes[ti_a][pw][3] = 0u;
                ul_arp_poly_meta[ti_a][pw] = (uint8_t)((ap->lane_en && ap->lane[l_step].gate_pct >= 128u ? 2u : 0u)
                                                      | (ap->lane_en && ap->lane[l_step].accent ? 8u : 0u));
                ul_arp_poly_w[ti_a] = (uint8_t)((pw + 1u) & 31u);
                if (ul_arp_poly_cnt[ti_a] < 32u) ul_arp_poly_cnt[ti_a]++;
            }
#else
            uint32_t vel = 100u;
#endif
            if (rec_on(t))
                rec_note(t, t->arp_note, vel);       /* recording: what the arp plays */
            trk_note_on(t, t->arp_note, vel);
#if FELUCCA_UNLEASHED
            if (arp_legato_ovlp && prev_arp_note && prev_arp_note != t->arp_note)
                trk_note_off(t, prev_arp_note);
#endif
        }
    }
}

static __attribute__((noinline)) void arp_external_due(track_t *t, uint32_t period, int32_t sw)
{
    /* v5.36: Fixed swing polarity (even +sw, odd -sw, matching core.h swing_step_len) */
    uint32_t is_ft = (t->p[P_AMODE] == AM_TRILL || t->p[P_AMODE] == AM_OROSHI);
    uint32_t duration = is_ft ? fumi_arp_dur(t, period, sw, 0) : period + (uint32_t)((t->arp_idx & 1u) ? -sw : sw);
    while (t->arp_pos >= duration) {
        t->arp_pos -= duration;
        arp_fire(t, duration);
        duration = is_ft ? fumi_arp_dur(t, period, sw, 1) : period + (uint32_t)((t->arp_idx & 1u) ? -sw : sw);
    }
    if (t->arp_note) {
        if (t->arp_off <= t->arp_pos) arp_off(t);
        else t->arp_off -= t->arp_pos;
    }
}

static void arp_step(track_t *t, uint32_t n, uint32_t gate_n)
{
    uint32_t period, dur;
    int32_t sw;
#if FELUCCA_UNLEASHED
    if (part_off(trk_index(t)))
        return;
#endif
#if FELUCCA_UNLEASHED
    /* v5.36: Run micro-ratchet BEFORE gate-off so ratchets fire even at P_AGATE < 50% */
    if (t->p[P_AMODE] && t->nheld)
        ul_arp_ratchet_tick(t, gate_n);
#endif
    if (t->arp_note) {
        if (t->arp_off <= gate_n)
            arp_off(t);
        else
            t->arp_off -= gate_n;
    }
    if (!t->p[P_AMODE] || !t->nheld) {
        if (!t->nheld && (t->arp_note || t->arp_ch[0] || t->arp_ch[1] || t->arp_ch[2]))
            arp_off(t);
        return;
    }
    period = div_samples((uint32_t)t->p[P_ARATE]);
#if FELUCCA_UNLEASHED
    {
        uint8_t er = ul_arp_v536[trk_index(t) % NTRK].ext_rate;
        /* DIV_DEN[6] = {1,2,4,8,3,6} => 0=1/4, 1=1/8, 2=1/16, 3=1/32 */
        if (er == 1u) period = div_samples(0u) * 3u / 2u;        /* 1/4D */
        else if (er == 2u) period = div_samples(1u) * 3u / 2u;   /* 1/8D */
        else if (er == 3u) period = div_samples(2u) * 3u / 2u;   /* 1/16D */
        else if (er == 4u) period = (div_samples(3u) >> 1) | 1u; /* 1/64 */
    }
#endif
    sw = clamp(t->p[P_ASWING] + song.g[G_SWING], 0, 100) * (int32_t)period / 250;
#if FELUCCA_UNLEASHED
    dur = (t->p[P_AMODE] == AM_TRILL || t->p[P_AMODE] == AM_OROSHI)
              ? fumi_arp_dur(t, period, sw, 0)
              : period + (uint32_t)((t->arp_idx & 1u) ? -sw : sw);
    if (ul_arp_rt[trk_index(t) % NTRK].drift_q8) {
        int32_t dj = ((int32_t)ul_arp_rt[trk_index(t) % NTRK].drift_q8 * (int32_t)period) >> 10;
        dur = (uint32_t)clamp((int32_t)dur + dj, (int32_t)(period >> 2) + 1, (int32_t)(period << 1));
    }
#else
    dur = period + (uint32_t)((t->arp_idx & 1u) ? -sw : sw);
#endif
    t->arp_pos += n;
    if (t->arp_pos < dur && t->arp_pos != 0xFFFFFFFu + n)
        return;
    if (song.g[G_CLOCK] && t->arp_pos != 0xFFFFFFFu + n) {
        arp_external_due(t, period, sw);
        return;
    }
    if (song.g[G_CLOCK]) midi_arp_grid[trk_index(t)].remainder = 0;
    /* v5.36: Zero cumulative clock drift (subtract dur instead of resetting to 0) */
    if (t->arp_pos == 0xFFFFFFFu + n)
        t->arp_pos = 0;
    else
        t->arp_pos = (t->arp_pos >= dur) ? (t->arp_pos - dur) : 0;
#if FELUCCA_UNLEASHED
    if (t->p[P_AMODE] == AM_TRILL || t->p[P_AMODE] == AM_OROSHI) {
        arp_fire(t, dur ? dur : period);
        (void)fumi_arp_dur(t, period, sw, 1);
    } else
#endif
    arp_fire(t, dur ? dur : period);
}

static void arp_tick(track_t *t, uint32_t n) { arp_step(t, n, n); }

/* -------------------------------------------------------- note input --- */
/* the length of step idx in samples: SWING (the track's + the global, at most 100) makes the even steps longer
 * and the odd ones shorter, so every odd step starts late */
#if FELUCCA_UNLEASHED
typedef struct {
    uint8_t  active;
    uint8_t  trk;
    uint8_t  auto_started;
    uint8_t  div;
    uint8_t  swing;
    uint8_t  gate;
    uint16_t pat_idx;
    uint16_t len;
} ul_phr_prev_t;
static ul_phr_prev_t ul_phr_prev;
static step_t ul_phr_prev_steps[128] __attribute__((section(".pool")));
#endif
static uint32_t step_samples(const track_t *t, uint32_t period, uint32_t idx)
{
    uint32_t base = period;
#if FELUCCA_UNLEASHED
    uint32_t ti = trk_index(t) % NTRK;
    if (!chain.running && ul_phr_prev.active && ti == ul_phr_prev.trk) {
        int32_t sw = (int32_t)ul_phr_prev.swing + (int32_t)song.g[G_SWING];
        if (sw < 0) sw = 0;
        if (sw > 100) sw = 100;
        base = (idx & 1u) ? (period - (uint32_t)sw * period / 250u)
                          : (period + (uint32_t)sw * period / 250u);
        return ul_aksak_step_len(ti, idx, base);
    }
    if (ul_swing_adaptive[ti]) {
        int32_t sw = track_swing(t);
        int32_t d = ul_fs2002_swing_delta(song.g[G_BPM], sw, period);
        base = (uint32_t)clamp((int32_t)period + ((idx & 1u) ? -d : d), (int32_t)(period >> 2) + 1, (int32_t)(period << 1));
    } else {
        base = swing_step_len(t, period, idx);
    }
    return ul_aksak_step_len(ti, idx, base);
#else
    return swing_step_len(t, period, idx);   /* core.h: own + global, at most 100 */
#endif
}

/* NUDGE (1.2, #162): a note `off` samples from the start of the step it goes into, in 1/NUDGE_DIV of the step (period),
 * rounded (step_set_nudge keeps -8..+7): the first note of a fresh step sets it; QUANTIZE (P_SQNT) decides whether it
 * plays (not inlined: its divide stays out of the audio ISR's loops) */
static __attribute__((noinline)) int32_t rec_nudge(int32_t off, uint32_t period)
{
    return (off * NUDGE_DIV + (off < 0 ? -(int32_t)period / 2 : (int32_t)period / 2)) / (int32_t)(period ? period : 1u);
}
#if FELUCCA_UNLEASHED
static __attribute__((noinline)) int32_t rec_nudge64(int32_t off, uint32_t period)
{
    int32_t d = (off * SK_NUDGE_DIV + (off < 0 ? -(int32_t)period / 2 : (int32_t)period / 2)) / (int32_t)(period ? period : 1u);
    return clamp(d, SK_NUDGE_MIN, SK_NUDGE_MAX);
}
#endif

/* live recording: the note goes into the nearest step, as swung (the one playing, or
 * the next one when it is past the middle of the playing one). Overdub: a step that
 * holds notes gets this one added (a chord of up to 4; when full, the last note is
 * replaced); MONO / LEGATO / UNISON parts keep one note per step, as step entry does.
 * Held on (synth parts): each further step the sequencer enters while the note is
 * held becomes a TIE (rec_hold), up to the pattern length; a release before the middle
 * of the last one puts that step back (rec_release), so a short note stays one step.
 * A note recorded into another step ends the hold before (the step model ties the
 * notes of one step only). */
static void rec_note(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u, idx = t->seq_idx % len, k;
    uint32_t period = div_samples((uint32_t)t->p[P_SDIV]), cur = step_samples(t, period, t->seq_idx);
    uint32_t next = t->seq_pos > cur / 2u, sounds;
    int32_t off_samp = t->seq_pos >= cur ? 0 : next ? -(int32_t)(cur - t->seq_pos) : (int32_t)t->seq_pos;
    int32_t off = rec_nudge(off_samp, period);
    step_t *s;
    if (next)
        idx = (idx + 1u) % len;
    s = &t->step[idx];
    /* the step's notes play later in this pass (it is the next one, not played early yet, or the one playing whose
     * nudge has not come yet): what sounds now must not play again there (rskip) */
#if FELUCCA_UNLEASHED
    sounds = next ? sk_nd_fired[trk_index(t)] != idx : t->nd_late != ND_NONE;
#else
    sounds = next ? t->nd_fired != idx + 1u : t->nd_late != ND_NONE;
#endif
    if (drum_track(t)) {                            /* DRUM: into the grid, no holds (hits) */
        uint32_t l = drum_lane(note);
        if (s->time != ST_NOTE || (!s->n && !s->hit)) {
            s->n = s->hit = s->acc = 0;
            s->flags = 0;
            s->vel = 0;
#if FELUCCA_UNLEASHED
            sk_step_clear_ext(trk_index(t), idx);
            if (ul_ext.sk_rec_feel)
                sk_step_set_nudge64(trk_index(t), idx, s, rec_nudge64(off_samp, period));
            else
#endif
                step_set_nudge(s, off);
        }
        s->time = ST_NOTE;
        if (note == DRUM_LANE_NOTE[l]) {            /* a lane's note: its hit */
            s->hit |= (uint8_t)(1u << l);
            if (vel > 110)
                s->acc |= (uint8_t)(1u << l);
        } else {                                    /* another GM drum (a low tom, a crash): a note */
            for (k = 0; k < s->n && s->note[k] != note; k++)
                ;
            if (k == s->n) {
                if (s->n < 4u)
                    s->n++;
                s->note[s->n - 1u] = (uint8_t)note;
            }
            if (vel > 110)
                s->flags |= SF_ACCENT;
        }
        if (vel > step_vel(s))
            step_set_vel(s, vel);
        t->seq_active = 1;
        if (sounds) {
            if (t->rskip_idx != idx)
                t->rskip_n = 0;
            t->rskip_idx = (uint16_t)idx;
            if (t->rskip_n < NLANE)
                t->rskip[t->rskip_n++] = (uint8_t)note;
        }
        return;
    }
    if (s->time != ST_NOTE || !s->n || trk_vmode(t) != V_POLY) {
        s->n = 0;                                   /* a fresh step */
        s->flags = 0;
        s->vel = 0;
#if FELUCCA_UNLEASHED
        sk_step_clear_ext(trk_index(t), idx);
        if (ul_ext.sk_rec_feel)
            sk_step_set_nudge64(trk_index(t), idx, s, rec_nudge64(off_samp, period));
        else
#endif
            step_set_nudge(s, off);
    }
    for (k = 0; k < s->n && s->note[k] != note; k++)
        ;
    if (k == s->n) {
        if (s->n < 4u)
            s->n++;
        s->note[s->n - 1u] = (uint8_t)note;
    }
    s->time = ST_NOTE;
    if (vel > 110)
        s->flags |= SF_ACCENT;
    if (vel > step_vel(s))
        step_set_vel(s, vel);
    t->seq_active = 1;
    if (sounds) {                                   /* it sounds now: the step must not trigger it again */
        if (t->rskip_idx != idx)
            t->rskip_n = 0;
        t->rskip_idx = (uint16_t)idx;
        if (t->rskip_n < 4u)
            t->rskip[t->rskip_n++] = (uint8_t)note;
    }
    if (!t->rh_n || t->rh_start != idx) {           /* a new hold (one in another step ends) */
        t->rh_n = 0;
        t->rh_start = (uint16_t)idx;
        t->rh_ties = 0;
    }
    for (k = 0; k < t->rh_n && t->rh_note[k] != note; k++)
        ;
    if (k == t->rh_n && t->rh_n < 4u)
        t->rh_note[t->rh_n++] = (uint8_t)note;      /* a chord: held until its last key is up */
}

/* the sequencer enters step idx (before playing it): a recorded note still held ties into it */
static void rec_hold(track_t *t, uint32_t idx, uint32_t len)
{
    step_t *s;
    uint32_t k;
    if (!t->rh_n)
        return;
    if (!(((song.rec & ~step_record_mask) >> trk_index(t)) & 1u) || t->rh_ties + 1u >= len) {
        t->rh_n = 0;                                /* disarmed, or the whole pattern is this note */
        return;
    }
    if (idx == t->rh_start)
        return;                                     /* (recorded ahead into the step now starting) */
    s = &t->step[idx];
    t->rh_bak = *s;
    t->rh_last = (uint16_t)idx;
    t->rh_ties++;
    for (k = 0; k < 4u; k++)
        s->note[k] = 0;
    s->n = 0;
    s->time = ST_TIE;
    s->flags = 0;
    s->vel = 0;
    s->hit = s->acc = 0;
}

/* a key of a recorded note is up: the hold ends with the last one */
static void rec_release(track_t *t, uint32_t note)
{
    uint32_t i, k = 0;
    for (i = 0; i < t->rh_n; i++)
        if (t->rh_note[i] != note)
            t->rh_note[k++] = t->rh_note[i];
    if (k == t->rh_n || (t->rh_n = (uint8_t)k))
        return;                                     /* not one of them, or others still held */
    if (t->rh_ties && t->seq_idx == t->rh_last &&
        t->seq_pos < step_samples(t, div_samples((uint32_t)t->p[P_SDIV]), t->seq_idx) / 2u)
        t->step[t->rh_last] = t->rh_bak;            /* released early in it: not held into this step */
}

/* a note into armed track t in the count-in's last eighth: kept for step 1 (cin_flush); once each, 4 per track */
static __attribute__((noinline)) void cin_keep(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t i = trk_index(t), k;
    if (cin_left != 1u || cin_pos < click_beat_len() / 2u || !(((song.rec & ~step_record_mask) >> i) & 1u) || t->p[P_AMODE])
        return;
    for (k = 0; k < cin_n[i] && cin_note[i][k] != note; k++)
        ;
    if (k == cin_n[i]) {
        if (k == 4u)
            return;
        cin_n[i]++;
    }
    cin_note[i][k] = (uint8_t)note;
    cin_vel[i][k] = (uint8_t)vel;
    cin_up[i] &= (uint8_t)~(1u << k);
}

#if FELUCCA_UNLEASHED
#include "unleashed/caravel/latch_crv.c"
#include "unleashed/caravel/chord_ext_crv.c"
#include "unleashed/caravel/capture_crv.c"
static void sk_take_record_ev(uint32_t ti, uint32_t note, uint32_t vel, uint32_t on);
#endif

static void input_on(track_t *t, uint32_t note, uint32_t vel)
{
#if FELUCCA_UNLEASHED
    if (part_off(trk_index(t)))
        return;
#endif
    last_note = (uint8_t)note;
#if FELUCCA_UNLEASHED
    cap_record_event(trk_index(t), note, vel);
    sk_take_record_ev(trk_index(t), note, vel, 1u);
    cext_note(trk_index(t), note, 1);
    ts_note_in(trk_index(t), (uint8_t)note, (uint8_t)vel);
#endif
    if (cin_left)
        cin_keep(t, note, vel);
    if (rec_on(t) && !t->p[P_AMODE])               /* (ARP on: arp_tick records its notes) */
        rec_note(t, note, vel);
    if (t->p[P_AMODE])
        arp_add(t, note, vel);
    else {
#if FELUCCA_UNLEASHED
        if (crv_latch_on(t, note))
            return;
#endif
        trk_note_on(t, note, vel);
    }
}

static int midi_note_held(const track_t *t, uint32_t note);
static int midi_local_held(const track_t *t, uint32_t note);
static void input_off(track_t *t, uint32_t note)
{
    if (midi_note_held(t, note))
        return;
#if FELUCCA_UNLEASHED
    cap_record_event(trk_index(t), note, 0u);
    sk_take_record_ev(trk_index(t), note, 0u, 0u);
    cext_note(trk_index(t), note, 0);
#endif
    if (cin_left) {                                 /* a kept note let go before step 1: recorded, then let go */
        uint32_t i = trk_index(t), k;
        for (k = 0; k < cin_n[i]; k++)
            if (cin_note[i][k] == note)
                cin_up[i] |= (uint8_t)(1u << k);
    }
    rec_release(t, note);
    arp_remove(t, note);                            /* both: the note may have started in the */
#if FELUCCA_UNLEASHED
    ts_note_off(trk_index(t), (uint8_t)note);
    if (crv_latch_off(t, note))
        return;
#endif
    trk_note_off(t, note);                          /* other mode (ARP switched while held) */
}

/* the effect of key k in the FX layer (PF_N none): the white keys F3 .. G5 the map's (perf_map: the settings,
 * ui_layer.c; by default 1.1.5's ten, FLANGER, PHASER, REV / ECHO THROW), black keys 1..4 the track mutes */
static uint32_t perf_key(uint32_t k)
{
    uint32_t p = key_place(k);
    return !key_black(k) ? (p < PF_KEYS ? perf_map[p] : PF_N) : p < NTRK ? PF_M1 + p : PF_N;
}

/* a key of the FX layer down (FX held) / up: the effect it holds. kb_fx: the one it took (+ 1, 0 none), so a key
 * remapped while held lets go of what it holds; an effect two keys hold ends with the last of them. noinline: out
 * of keyboard_block's loop (the audio ISR) */
static uint8_t kb_fx[27];
static __attribute__((noinline)) void perf_key_press(uint32_t k, int down)
{
    uint32_t e, j;
    if (down) {
        e = perf_key(k);
        kb_fx[k] = (uint8_t)(e + 1u);
        perf_press(e, 1);
        return;
    }
    if (!kb_fx[k])
        return;
    e = kb_fx[k] - 1u;
    kb_fx[k] = 0;
    for (j = 0; j < 27u; j++)
        if (kb_fx[j] == e + 1u)
            return;
    perf_press(e, 0);
}

/* the map changed (ui_layer.c: PRESETS with a key held, EDIT, a settings load): a white key held takes its new
 * effect at once (the old one let go); FX LATCH: a latched effect of the key's becomes the new one */
static __attribute__((noinline)) void perf_key_remap(void)
{
    uint32_t k, e, o;
    perf_remap = 0;
    for (k = 0; k < 27u; k++) {
        if (!kb_fx[k] || key_black(k) || (o = kb_fx[k] - 1u) == (e = perf_key(k)))
            continue;
        if (!perf_latch_on) {
            perf_key_press(k, 0);
            perf_key_press(k, 1);
            continue;
        }
        if (o < PF_N && ((perf_held >> o) & 1u))      /* (a hold begun before FX LATCH went on: let go of it) */
            perf_key_press(k, 0);
        kb_fx[k] = (uint8_t)(e + 1u);
        if (o < PF_N && ((perf_latched >> o) & 1u)) {
            perf_latched &= ~PF_BIT(o);
            if (e < PF_N) {
                perf_latched |= PF_BIT(e);
                perf_ord[e] = ++perf_seq;
            }
        }
    }
}

#if FELUCCA_UNLEASHED
/* 4-timbral PARTS performance routing mask (bits 0..3 = T1..T4). note < 0 returns union of split zones.
 * Always masks out PART OFF tracks so disabled layers never receive notes. */
static uint32_t parts_perf_mask(int32_t note)
{
    uint32_t on = parts_on_mask(), m;
    switch (parts_mode()) {
    case PT_LAYER:
        return parts_lyr_mask() & on;
    case PT_SPLIT:
        if (note < 0)
            m = (parts_spl_lo() | parts_spl_hi()) & on;
        else
            m = (note < parts_split() ? parts_spl_lo() : parts_spl_hi()) & on;
        return m;
    case PT_DIVIDE:
        if (note < 0)
            return parts_div_active_mask() & on;
        return parts_div_mask_for_note(note) & on;
    default: {
        uint32_t sel = song.sel % NTRK;
        return ((1u << sel) & on);
    }
    }
}

#if FELUCCA_UNLEASHED
#include "unleashed/skiff_runtime.c"
#endif

/* key k plays mn on track ti: its chord (chord.c; the note alone with CHRD OFF). */
static void key_on_trk(uint32_t k, uint32_t ti, uint32_t mn)
{
    track_t *t = &trk[ti];
    uint32_t n = chord_build(t, mn, kb_chord_m[k][ti]), i, mc = trk_midi_ch(ti), vel = kb_vel;
    kb_note_m[k][ti] = (uint8_t)mn;
    kb_chn_m[k][ti] = 0;
    in_key = (uint8_t)(k + 1u);                     /* (the arp keeps the key: arp_add) */
    if (ul_ext.sk[ti].strum || ul_ext.sk[ti].fol_src) {
        sk_strum_play_chord(t, kb_chord_m[k][ti], n, vel);
        for (i = 0; i < n; i++)
            midi_out_event(0x09u | (0x90u | mc) << 8 | kb_chord_m[k][ti][i] << 16 | vel << 24);
    } else {
        for (i = 0; i < n; i++) {
            uint32_t x = kb_chord_m[k][ti][i];
            if (midi_local_held(t, x))
                continue;
            input_on(t, x, vel);
            midi_out_event(0x09u | (0x90u | mc) << 8 | x << 16 | vel << 24);
        }
    }
    in_key = 0;
    kb_chn_m[k][ti] = (uint8_t)n;
    kb_tmask[k] |= (uint8_t)(1u << ti);
}

static void key_off_trk(uint32_t k, uint32_t ti)
{
    track_t *t = &trk[ti];
    uint32_t n = kb_chn_m[k][ti], i, mc = trk_midi_ch(ti);
    kb_chn_m[k][ti] = 0;
    for (i = 0; i < n; i++) {
        uint32_t x = kb_chord_m[k][ti][i];
        sk_strum_cancel_note(ti, x);
        if (midi_local_held(t, x))
            continue;
        input_off(t, x);
        midi_out_event(0x08u | (0x80u | mc) << 8 | x << 16);
    }
}
#else
/* key k plays kb_note[k] on track t: its chord (chord.c; the note alone with CHRD OFF). A note another key
 * holds already sounds: it is not started again (nor sent to MIDI OUT); the key keeps its notes */
static void key_on(uint32_t k, track_t *t)
{
    uint32_t n = chord_build(t, kb_note[k], kb_chord[k]), i, mc = trk_midi_ch(trk_index(t)), vel = kb_vel;
    kb_chn[k] = 0;
    in_key = (uint8_t)(k + 1u);                     /* (the arp keeps the key: arp_add) */
    for (i = 0; i < n; i++) {
        uint32_t x = kb_chord[k][i];
        if (midi_local_held(t, x))
            continue;
        input_on(t, x, vel);
        midi_out_event(0x09u | (0x90u | mc) << 8 | x << 16 | vel << 24);
    }
    in_key = 0;
    kb_chn[k] = (uint8_t)n;
    last_note = kb_note[k];                         /* (step entry, the SAMPLE zone: the key's note) */
}

/* key k is up: the notes it started end, but those another key still holds */
static void key_off(uint32_t k, track_t *t)
{
    uint32_t n = kb_chn[k], i, mc = trk_midi_ch(trk_index(t));
    kb_chn[k] = 0;
    for (i = 0; i < n; i++) {
        uint32_t x = kb_chord[k][i];
        if (midi_local_held(t, x))
            continue;
        input_off(t, x);
        midi_out_event(0x08u | (0x80u | mc) << 8 | x << 16);
    }
}
#endif

#ifdef FM1_INPUT_LAT
/* the press latency stats (bsp/boards/fm1/fm1_input.h fm1_in_stat, console `inp`): from the first scan that saw
 * key k closed to its note-on here, and to the note's first sample leaving the DMA (kb_out_tick:
 * audio.c, the TIMER4 tick at which the block being rendered starts to play) */
static uint32_t kb_out_tick;
static __attribute__((noinline)) void kb_lat(uint32_t k)
{
    uint32_t t0 = fm1_in.note_t0[k], d = fm1_ticks() - t0, o = kb_out_tick - t0;
    fm1_in_stat.kb_n++;
    fm1_in_stat.kb_sum += d;
    fm1_in_stat.dac_sum += o;
    if (d > fm1_in_stat.kb_max)
        fm1_in_stat.kb_max = d;
    if (o > fm1_in_stat.dac_max)
        fm1_in_stat.dac_max = o;
}
#endif

static void keyboard_block(void)
{
    uint32_t cur = fm1_in.notes, ch, k;
    uint32_t lay, fx, mute;
    ch = cur ^ kb_prev;                          /* keys also sound while entering steps */
    if (perf_remap)
        perf_key_remap();
    if (!ch)
        return;
    if (kb_boot_hold) {                           /* #137: under the splash; their release is silent too */
        for (k = 0; k < 27u; k++)
            if ((ch & cur) >> k & 1u)
                kb_note[k] = KB_SILENT;
        kb_prev = cur;
        return;
    }
    lay = (fm1_in.buttons & kb_mask) || kb_lock;  /* (#83: kb_lock, a layer locked open with no button held) */
    fx = (fm1_in.buttons & perf_mask) || (kb_lock & 2u);
    mute = song.grid == 2u ? ~0u : song.grid == 3u ? SONG_KEYS : 0u;   /* the keys that never sound here */
    for (k = 0; k < 27u; k++) {
        if (!((ch >> k) & 1u))
            continue;
        if ((cur >> k) & 1u) {                    /* the selected track; the key-up goes to the same one */
            kb_trk[k] = song.sel;
            if (kb_asleep) {                      /* (SCREEN OFF: the wake press is swallowed) */
                kb_note[k] = KB_SILENT;
#if FELUCCA_UNLEASHED
                kb_tmask[k] = 0;
                kb_chn[k] = 0;
#endif
                continue;
            }
            if (lay) {                            /* a layer's button held (or locked): the key is the layer's */
                kb_note[k] = KB_SILENT;           /* (ui_layer.c), with FX an effect (perform.c) */
#if FELUCCA_UNLEASHED
                kb_tmask[k] = 0;
                kb_chn[k] = 0;
#endif
                kb_layer |= 1u << k;
                if (fx)
                    perf_key_press(k, 1);
                continue;
            }
#if FELUCCA_UNLEASHED
            {
                uint32_t ti, mask, pt, i;
                kb_tmask[k] = 0;
                kb_chn[k] = 0;
                for (ti = 0; ti < NTRK; ti++)
                    kb_chn_m[k][ti] = 0;
                if ((mute >> k) & 1u) {           /* NAME: every key types, none sounds; SONG: A..D */
                    kb_note[k] = KB_SILENT;
                    continue;
                }
                if (song.grid == 1u) {            /* the DRUM grid: a lane key plays its lane on the selected track */
                    uint32_t mn = grid_key_note(k);
                    if (mn != KB_SILENT)
                        key_on_trk(k, song.sel % NTRK, mn);
                } else {
                    mask = parts_perf_mask(53 + (int32_t)k + 12 * song.octave);
                    {
                        uint32_t kmask = 0, saved_vel = kb_vel;
                        for (ti = 0; ti < NTRK; ti++) {
                            if (((mask >> ti) & 1u) && kb_map(&trk[ti], k) != KB_SILENT)
                                kmask |= 1u << ti;
                        }
                        if (kmask) {
                            for (ti = 0; ti < NTRK; ti++) {
                                uint32_t mn;
                                if (!((kmask >> ti) & 1u))
                                    continue;
                                mn = kb_map(&trk[ti], k);
                                kb_vel = (uint8_t)duell_xfade_vel(kmask, ti, saved_vel);
                                key_on_trk(k, ti, mn);
                            }
                            kb_vel = (uint8_t)saved_vel;
                        }
                    }
                }
                if (!kb_tmask[k]) {
                    kb_note[k] = KB_SILENT;
                    continue;
                }
                pt = ((kb_tmask[k] >> song.sel) & 1u) ? (uint32_t)song.sel : (uint32_t)__builtin_ctz(kb_tmask[k]);
                kb_trk[k] = (uint8_t)pt;
                kb_note[k] = kb_note_m[k][pt];
                kb_chn[k] = kb_chn_m[k][pt];
                for (i = 0; i < kb_chn[k]; i++)
                    kb_chord[k][i] = kb_chord_m[k][pt][i];
                last_note = kb_note[k];
            }
#else
            if ((mute >> k) & 1u)                 /* NAME (ui_name.c): every key types, none sounds; SONG: A..D */
                kb_note[k] = KB_SILENT;
            else if (song.grid == 1u)             /* the DRUM grid: a lane key plays its lane, the rest are the UI's */
                kb_note[k] = grid_key_note(k);
            else
                kb_note[k] = (uint8_t)kb_map(&trk[kb_trk[k]], k);
            if (kb_note[k] == KB_SILENT)
                continue;
            key_on(k, &trk[kb_trk[k]]);
#endif
#ifdef FM1_INPUT_LAT
            kb_lat(k);
#endif
        } else {
            if ((kb_layer >> k) & 1u) {
                kb_layer &= ~(1u << k);
                perf_key_press(k, 0);
                continue;
            }
#if FELUCCA_UNLEASHED
            {
                uint32_t mask = kb_tmask[k], ti;
                kb_tmask[k] = 0;
                kb_chn[k] = 0;
                if (!mask)
                    continue;
                for (ti = 0; ti < NTRK; ti++)
                    if ((mask >> ti) & 1u)
                        key_off_trk(k, ti);
            }
#else
            if (kb_note[k] == KB_SILENT)
                continue;
            key_off(k, &trk[kb_trk[k] % NTRK]);
#endif
        }
    }
    kb_prev = cur;
}

/* 1.8 AFTERTOUCH: each key's pressure (kt_p, 0..127 by its track's SENS; keytouch.c writes it from the main loop and
 * bumps kt_seq; the host builds: always 0) to its track's AT, the most of the keys playing it, and to MIDI OUT as
 * channel pressure, on a change. A track no key presses stays as MIDI IN left it. noinline: out of the audio ISR's
 * loop, and nothing to do until kt_seq moves */
#define KT_KEYS 20u              /* the keys on the analog rows, F3 .. C5 (the top seven: none) */
static volatile uint8_t kt_p[KT_KEYS], kt_seq;
static uint8_t kt_done, kt_at[NTRK];
static __attribute__((noinline)) void kt_block(void)
{
    uint8_t m[NTRK] = {0};
    uint32_t k, i;
    kt_done = kt_seq;
    for (k = 0; k < KT_KEYS; k++)
#if FELUCCA_UNLEASHED
        if (kb_tmask[k] && kt_p[k]) {
            uint32_t tm = kb_tmask[k];
            for (i = 0; i < NTRK; i++)
                if (((tm >> i) & 1u) && trk[i].p[P_ATSNS] > 0 && kt_p[k] > m[i])
                    m[i] = kt_p[k];
        }
#else
        if (kb_chn[k] && kb_trk[k] < NTRK && kt_p[k] > m[kb_trk[k]])
            m[kb_trk[k]] = kt_p[k];
#endif
    for (i = 0; i < NTRK; i++)
        if (m[i] != kt_at[i]) {
            kt_at[i] = m[i];
            trk[i].at = m[i];
            midi_out_event(0x0Du | (0xD0u | trk_midi_ch(i)) << 8 | (uint32_t)m[i] << 16);
        }
}

/* -------------------------------------------------------- sequencer --- */
static uint32_t ts_bar_cnt;
#if FELUCCA_UNLEASHED
static inline uint32_t seq_eff_len(const track_t *t)
{
    if (!chain.running && ul_phr_prev.active && trk_index(t) == ul_phr_prev.trk && ul_phr_prev.len)
        return (uint32_t)ul_phr_prev.len;
    return t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
}

static inline uint32_t seq_eff_div(const track_t *t)
{
    if (!chain.running && ul_phr_prev.active && trk_index(t) == ul_phr_prev.trk)
        return (uint32_t)ul_phr_prev.div;
    return (uint32_t)t->p[P_SDIV];
}

static inline uint32_t seq_eff_gate(const track_t *t)
{
    if (!chain.running && ul_phr_prev.active && trk_index(t) == ul_phr_prev.trk)
        return (uint32_t)ul_phr_prev.gate;
    return (uint32_t)t->p[P_SGATE];
}

static inline void ul_transport_eff_state(uint8_t *out_playing, uint8_t *out_paused)
{
    uint8_t p = song.playing ? 1u : 0u;
    uint8_t z = song.paused ? 1u : 0u;
    uint8_t req = transport_req;
    if (req == 1u) {
        p = 1u; z = 0u;
    } else if (req == 2u) {
        p = 0u; z = 0u;
    } else if (req == 3u) {
        p = 1u; z = 0u;
    } else if (req == 4u) {
        if (p) { p = 0u; z = 1u; }
    } else if (req == 5u) {
        p = 1u; z = 0u;
    }
    if (out_playing) *out_playing = p;
    if (out_paused) *out_paused = z;
}
#endif
static void seq_start(void)
{
    uint32_t i;
    midi_grid_reset();
    motion_begin();
    chain_start();
    for (i = 0; i < NTRK; i++) {                   /* every track from its step 0, together */
        track_t *t = &trk[i];
#if FELUCCA_UNLEASHED
        uint32_t sl = seq_eff_len(t);
        t->seq_idx = (uint16_t)(sl - 1u);
#else
        t->seq_idx = (uint16_t)(t->p[P_SLEN] - 1);
#endif
        t->seq_pos = 0x7FFFFFFF;                   /* step 0 fires on the first block */
        t->rskip_n = 0;
        t->rh_n = 0;
        t->rat_left = 0;
        t->nd_late = t->nd_early = ND_NONE;
        t->nd_fired = 0;
#if FELUCCA_UNLEASHED
        sk_nd_fired[i] = 0xFFFFu;
        sk_seq_k[i] = sk_seq_tm[i] = sk_seq_rev[i] = 0u;
        sk_seq_h2[i] = 0u;
        if (ul_ext.sk[i].dir == DIR_REV && !chain.running)
            t->seq_idx = 0u;
        lfo2_ensure_defaults();
        if (lfo2_cfg[i].p[L2_TRIG] && lfo2_cfg[i].p[L2_SYNC])
            lfo2_st[i].ph = (uint32_t)lfo2_cfg[i].p[L2_PHASE] << 25;
#endif
    }
    song.tick = 0;
    beat_pos = 0; beat_n = 0;                      /* the ARP LED's beat from the top too */
    clk_pos = CLK_START;                           /* the metronome's first beat with step 0 */
    song.paused = 0u;
    song.playing = 1;
    ts_bar_cnt = 0u;
    ul_seq_rt_reset_all();
    slicer_start();                                /* slicer.c: its step 0 with the sequencer's */
    perf_start();                                  /* perform.c: its 1/16 grid too */
#if FELUCCA_UNLEASHED
    cap_on_start();
    for (i = 0; i < NTRK; i++) {
        ts_reset_track_seed(i);
        ul_first_pass[i] = 1u;
        ul_last_trig_ok[i] = 0u;
    }
    if (ul_midi_clk_out) {
        midi_out_event(0x03u | (0xF2u << 8));      /* SPP = 0 */
        midi_out_event(0x0Fu | (0xFAu << 8));      /* MIDI Start */
    }
    ts_longform_play();
#endif
}

static void seq_release(track_t *t)
{
    uint32_t i;
    for (i = 0; i < t->seq_n; i++)
        trk_note_off(t, t->seq_notes[i]);
    t->seq_n = 0;
    t->seq_hold = 0;
    t->slide_glide = 0;                             /* live MONO / LEG keys must not glide after it */
#if FELUCCA_UNLEASHED
    {
        uint32_t ti = trk_index(t);
        sk_strum_clear_seq_track(ti);
        sk_seq_k[ti] = sk_seq_tm[ti] = 0u;
        sk_seq_h2[ti] = 0u;
    }
#endif
}

#if FELUCCA_UNLEASHED
/* Immediately silence and detach a track when switched to PART OFF (0 voices, 0 CPU). */
static void part_silence_track(uint32_t ti)
{
    track_t *t = &trk[ti % NTRK];
    uint32_t i;
    seq_release(t);
    if (t->arp_note || t->arp_ch[0] || t->arp_ch[1] || t->arp_ch[2])
        arp_off(t);
    crv_latch_release_all(t);
    t->nheld = 0;
    t->nmono = 0;
    t->mono_note = 0;
    t->xp_n = 0;
    t->rat_left = 0;
    t->rh_n = 0;
    t->tail = 0;
    t->peak = 0;
    for (i = 0; i < NVOICE; i++) {
        t->v[i].active = 0;
        t->v[i].gate = 0;
        t->v[i].stage = 0;
        t->v[i].env = 0;
        t->v[i].env_out = 0;
    }
    song.rec &= (uint8_t)~(1u << (ti % NTRK));
}
#endif

static void seq_stop(void)
{
    uint32_t i;
    song.playing = 0;
    song.paused = 0u;
#if FELUCCA_UNLEASHED
    ul_phr_prev.active = 0u;
    ul_phr_prev.auto_started = 0u;
#endif
    ul_seq_rt_reset_all();
    cin_left = 0;                                  /* (a count-in: cancelled, nothing recorded) */
    cin_flush = 0;
    memset(cin_n, 0, sizeof cin_n);
    if (song.g[G_CLOCK])                           /* external clock: the arp stops with the transport, */
        for (i = 0; i < NPART; i++)                /* its sounding note too (HOLD keeps the latched chord) */
            if (trk[i].arp_note || trk[i].arp_ch[0] || trk[i].arp_ch[1] || trk[i].arp_ch[2])
                arp_off(&trk[i]);
    for (i = 0; i < NTRK; i++) {
        seq_release(&trk[i]);
#if FELUCCA_UNLEASHED
        crv_latch_release_all(&trk[i]);
#endif
        trk[i].rh_n = 0;                           /* a recorded note held over the stop: as far as it got */
        trk[i].rat_left = 0;
        trk[i].nd_late = trk[i].nd_early = ND_NONE;   /* (a nudged step not played yet: not after the stop) */
        trk[i].nd_fired = 0;
    }
#if FELUCCA_UNLEASHED
    cext_stop_all();
    cap_stop_all();
    sk_throw_stop();
    for (i = 0; i < NTRK; i++) {
        sk_nd_fired[i] = 0xFFFFu;
        sk_strum_clear_track(i);
        for (uint32_t ch = 0u; ch < UL_CANON_HEADS; ch++) {
            for (uint32_t vi = 0u; vi < 4u; vi++) {
                if (ul_canon[i].head[ch].last_notes[vi]) {
                    trk_note_off(&trk[i], ul_canon[i].head[ch].last_notes[vi]);
                    ul_canon[i].head[ch].last_notes[vi] = 0u;
                }
            }
            if (ul_canon[i].head[ch].last_note) {
                trk_note_off(&trk[i], ul_canon[i].head[ch].last_note);
                ul_canon[i].head[ch].last_note = 0u;
            }
        }
    }
    ul_canon_reset_rt();
    if (ul_midi_clk_out)
        midi_out_event(0x0Fu | (0xFCu << 8));      /* MIDI Stop */
#endif
    chain_stop();
    motion_end();
}

/* play one step: TIE extends, REST releases, NOTE (re)triggers its notes, then its lane hits (their GM
 * notes, DRUM_LANE_NOTE; an accented hit at 127); a SLIDE on the previous step makes this one legato with a
 * glide (acid style). skip: bit k = note k, bit 8 + l = the hit of lane l already sounds from live
 * recording (not triggered, not released here); SEQ_REP: a RATCH repeat (seq_ratchet).
 * RATCH x2..x4 (core.h step_ratchet): a NOTE step plays all of it again in equal parts of its swung length, each
 * part retriggered with GATE of the part; the chance is rolled once for the whole step (a failed roll: no part),
 * a slide into it glides into the first part only, and it never slides or ties out (its last part ends at its
 * gate). x1, what every older pattern holds, is the step exactly as before. */
/* 1.5.5 (#209): a step's CONDITION (core.h step_cond). a:b plays on loop a of every b of its track: cond_loop counts the
 * passes through the track's LEN, 0 the first (seq_tick: each wrap to step 1 adds one, modulo COND_LOOPS, a multiple
 * of 2, 3 and 4). It starts at 0 on PLAY (and RESTART) and on every SONG section (each section's pattern from its
 * first loop: 4:4 plays on a section's 4th repeat); a pattern loaded or LEN changed while playing keeps counting. Each
 * track counts its own LEN. A step played early by its NUDGE (step 1 at the end of the loop before) is the next
 * loop's. FILL / !FILL: seq_fill, set by the UI while GLO + E4 is held (ui_layer.c). Read where the chance is rolled
 * (seq_play): a step whose condition fails plays as a failed roll (nothing, none of its locks). Every step with no
 * condition (every older pattern) plays as before, its roll untouched */
#define COND_LOOPS 12u
static volatile uint8_t seq_fill;
static const uint8_t COND_A[9] = {1, 2, 1, 2, 3, 1, 2, 3, 4}, COND_B[9] = {2, 2, 3, 3, 3, 4, 4, 4, 4};
static __attribute__((noinline)) int seq_cond_miss(const track_t *t, const step_t *s, uint32_t idx)
{
    uint32_t c = step_cond(s), loop;
#if FELUCCA_UNLEASHED
    uint32_t ti = trk_index(t) % NTRK;
    if (c == COND_PRE)   return !ul_last_trig_ok[ti];
    if (c == COND_NPRE)  return ul_last_trig_ok[ti] != 0u;
    if (c == COND_1ST)   return !ul_first_pass[ti];
    if (c == COND_N1ST)  return ul_first_pass[ti] != 0u;
    if (c == COND_NEI)   return !ul_last_trig_ok[(ti + NTRK - 1u) % NTRK];
    if (c == COND_NNEI)  return ul_last_trig_ok[(ti + NTRK - 1u) % NTRK] != 0u;
#endif
    if (c >= COND_FILL)
        return (c == COND_FILL) != ((seq_fill | ts_rt.cord_fill) != 0u);
    if (!c)
        return 0;
    loop = t->cond_loop + (idx < t->seq_idx);       /* (an early play of step 1: the next loop's) */
    return loop % COND_B[c - 1u] != COND_A[c - 1u] - 1u;
}
/* the step does not play: its condition fails, or its chance's roll */
static int seq_miss(const track_t *t, const step_t *s, uint32_t idx)
{
    if (s->probability >= COND_FIRST)
        return seq_cond_miss(t, s, idx);
    return step_chance(s) < 100u && rng() % 100u >= step_chance(s);
}
#define SEQ_REP (1u << 16)
#define SEQ_ROLLED (1u << 17)   /* seq_tick rolled the chance already (before the step's parameter locks): it passed */
#define SEQ_MISS (1u << 18)     /* .. it failed: nothing plays */
#if FELUCCA_UNLEASHED
static step_t sgen_prev_steps[NTRK][NSTEP] __attribute__((section(".pool")));
static uint8_t sgen_prev_valid[NTRK] __attribute__((section(".pool")));
static uint8_t sgen_prev_audition;
static uint8_t sgen_prev_all;

static inline const step_t *seq_eff_steps(const track_t *t)
{
    uint32_t ti = trk_index(t);
    if (!chain.running && ul_phr_prev.active && ti == ul_phr_prev.trk)
        return ul_phr_prev_steps;
    if (!chain.running && sgen_prev_audition && sgen_prev_valid[ti] &&
        (ti == (song.sel % NTRK) || (sgen_prev_all && ti < NTRK)))
        return sgen_prev_steps[ti];
    return seq_steps(t);
}
#else
#define seq_eff_steps seq_steps
#define seq_eff_len(t) ((t)->p[P_SLEN] > 0 ? (uint32_t)(t)->p[P_SLEN] : 1u)
#define seq_eff_div(t) ((uint32_t)(t)->p[P_SDIV])
#define seq_eff_gate(t) ((uint32_t)(t)->p[P_SGATE])
#endif
#if FELUCCA_UNLEASHED
#include "unleashed/lote03/ul_spice.c"
#endif

static __attribute__((noinline)) void seq_step(track_t *t, const step_t *s, uint32_t idx, uint32_t period, uint32_t skip)
{
    uint32_t i, j, gate = period * seq_eff_gate(t) / 128u;
    uint32_t vel = (s->flags & SF_ACCENT) ? 127u : (step_vel(s) ? step_vel(s) : 96u);
#if FELUCCA_UNLEASHED
    uint32_t ti = trk_index(t);
    uint32_t slide_in = t->seq_hold == 1u && t->seq_n && !(skip & SEQ_REP);
    uint32_t len = seq_eff_len(t);
    uint32_t nx = sk_seq_peek(t, len);
    const step_t *ns = &seq_eff_steps(t)[nx];
    uint32_t next_tie = ns->time == ST_TIE;
    uint32_t hits = step_ratchet(s), flam = sk_step_flam(ti, idx), grace = flam && hits == 1u && !(skip & SEQ_REP);
    uint8_t nn[4 + NLANE], vv[4 + NLANE];
    uint32_t m = 0, sk = 0, ties = (chain.running || s->time == ST_TIE) ? 0u : sk_step_ties(ti, idx, s), tn = 0u, miss = 0u;
    uint32_t held = (t->seq_hold || sk_seq_k[ti]) && t->seq_n;
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    uint32_t qseq = t->p[P_QUANT] >= QN_SEQ && !(e->keys && e->keys(t, 0) >= 0);
    int32_t qtrn = qseq && t->p[P_QUANT] == QN_SEQT ? t->p[P_TRANS] : 0;
    if (!(skip & SEQ_REP)) {
        t->rat_left = 0;
        if ((skip & SEQ_MISS) || (!(skip & SEQ_ROLLED) && seq_miss(t, s, idx))) {
            if (!ties || !held) { seq_release(t); return; }
            miss = 1u;
        }
    }
    if (s->time == ST_TIE) {
        if (t->seq_n) {
            t->seq_off = gate + period / 2u;
            t->seq_hold = (s->flags & SF_SLIDE) != 0 || next_tie;
            sk_seq_tm[ti] = 0u;
            sk_seq_h2[ti] = 0u;
            sk_seq_k[ti] = (uint8_t)(t->seq_hold || ul_ext.sk[ti].dir == DIR_RAND ? 0u : sk_seq_ties_of(t, nx, ns, qseq, qtrn));
        }
        return;
    }
    if (s->time == ST_REST || (!s->n && !s->hit)) {
        if (!ties || !held) { seq_release(t); return; }
        miss = 1u;
    }
    if (miss) { hits = 1u; grace = 0u; }
    if (hits > 1u) {
        gate = step_samples(t, period, idx) / hits * seq_eff_gate(t) / 128u;
        if (!(skip & SEQ_REP))
            t->rat_left = (uint8_t)(hits - 1u);
    } else if (grace) {
        gate = SK_FLAM_SAMP < period / 2u ? SK_FLAM_SAMP : (period / 3u ? period / 3u : 1u);
        t->rat_left = 1u;
    }
    for (i = 0; i < s->n && i < 4u; i++) {
        uint32_t x = s->note[i], nv = vel;
        if (qseq) {
            x = (uint32_t)clamp(scale_snap(t, (int32_t)x + qtrn), 0, 127);
            if (!miss && !(skip & SEQ_REP) && ul_opq[ti].cv_prob && ul_opq[ti].cv_range && (rng() % 100u) < ul_opq[ti].cv_prob) {
                int32_t rg = (int32_t)ul_opq[ti].cv_range;
                int32_t off = (int32_t)(rng() % (uint32_t)(2 * rg + 1)) - rg;
                if (off)
                    x = (uint32_t)clamp(scale_snap(t, (int32_t)x + off), 0, 127);
            }
            if (!miss && !(skip & SEQ_REP))
                ul_spice_apply(ti, idx, i, t, &x, &nv);
            x = sk_fol_apply(t, x);
            for (j = 0; j < m && nn[j] != x; j++) ;
            if (j < m) { tn |= ((ties >> i) & 1u) << j; continue; }
        } else {
            if (!miss && !(skip & SEQ_REP) && ul_opq[ti].cv_prob && ul_opq[ti].cv_range && (rng() % 100u) < ul_opq[ti].cv_prob) {
                int32_t rg = (int32_t)ul_opq[ti].cv_range;
                int32_t off = (int32_t)(rng() % (uint32_t)(2 * rg + 1)) - rg;
                if (off)
                    x = (uint32_t)clamp(scale_snap(t, (int32_t)x + off), 0, 127);
            }
            if (!miss && !(skip & SEQ_REP))
                ul_spice_apply(ti, idx, i, t, &x, &nv);
            x = sk_fol_apply(t, x);
        }
        nn[m] = (uint8_t)x;
        vv[m] = (uint8_t)nv;
        sk |= ((skip >> i) & 1u) << m;
        tn |= ((ties >> i) & 1u) << m;
        m++;
    }
    if (m && !miss && !(skip & SEQ_REP))
        sk_fol_step(t, nn, m);
    for (i = 0; i < NLANE; i++)
        if ((s->hit >> i) & 1u) {
            nn[m] = DRUM_LANE_NOTE[i];
            vv[m] = (uint8_t)((s->acc >> i) & 1u ? 127u : vel);
            sk |= ((skip >> (8u + i)) & 1u) << m;
            m++;
        }
    if (grace)
        for (i = 0; i < m; i++)
            vv[i] = (uint8_t)(vv[i] * 9u / 16u + 1u);
    if (skip & SEQ_REP)
        sk_seq_keep_only(t, sk_seq_tm[ti]);
    held = (t->seq_hold || sk_seq_k[ti] || (skip & SEQ_REP)) && t->seq_n;
    {
        uint32_t on = 0u, xs = 0u, tm = 0u, keep;
        for (i = 0; i < m; i++) {
            if (!((tn >> i) & 1u)) { xs |= miss << i; continue; }
            for (j = 0; held && j < t->seq_n && t->seq_notes[j] != nn[i]; j++) ;
            if (held && j < t->seq_n) on |= 1u << i;
            else xs |= 1u << i;
        }
        t->slide_glide = (uint8_t)slide_in;
        if (!held) seq_release(t);
        {
            uint8_t strum_notes[4 + NLANE], strum_vels[4 + NLANE];
            uint32_t fn = 0u;
            for (i = 0; i < m; i++)
                if (!(((sk | on | xs) >> i) & 1u)) {
                    strum_notes[fn] = nn[i];
                    strum_vels[fn] = vv[i];
                    fn++;
                }
            if (fn > 1u && ts_cfg.trk[ti].mode == TS_ENG_CHORD && ts_cfg.trk[ti].ch_strum > 0u) {
                uint32_t strum_ms = ts_cfg.trk[ti].ch_strum;
                uint32_t strum_samp = (strum_ms * (uint32_t)FS) / 1000u;
                sk_strum_clear_seq_track(ti);
                sk_strum_play_chord_ex(t, strum_notes, fn, strum_vels[0],
                                       strum_ms, ts_cfg.trk[ti].ch_sdir, 1, 0);
                if (gate < strum_samp + ((uint32_t)FS / 100u))
                    gate = strum_samp + ((uint32_t)FS / 100u);
            } else {
                for (i = 0; i < fn; i++) {
                    trk_note_on(t, strum_notes[i], strum_vels[i]);
                    if ((ul_seq_midi_out_mask >> ti) & 1u) {
                        uint32_t mc = trk_midi_ch(ti);
                        midi_out_event(0x09u | ((0x90u | mc) << 8) | ((uint32_t)strum_notes[i] << 16) | ((uint32_t)strum_vels[i] << 24));
                    }
                }
            }
            if (fn > 0u && !miss) ul_last_trig_ok[ti] = 1u;
            else if (!(skip & SEQ_REP)) ul_last_trig_ok[ti] = 0u;
        }
        for (i = 0; i < t->seq_n; i++) {
            for (j = 0; j < m && (nn[j] != t->seq_notes[i] || ((xs >> j) & 1u)); j++) ;
            if (j == m) {
                trk_note_off(t, t->seq_notes[i]);
                if ((ul_seq_midi_out_mask >> ti) & 1u) {
                    uint32_t mc = trk_midi_ch(ti);
                    midi_out_event(0x08u | ((0x80u | mc) << 8) | ((uint32_t)t->seq_notes[i] << 16));
                }
            }
        }
        t->seq_n = 0;
        for (i = 0; i < m; i++)
            if (!(((sk | xs) >> i) & 1u)) {
                tm |= ((on >> i) & 1u) << t->seq_n;
                t->seq_notes[t->seq_n++] = nn[i];
            }
        {
            uint8_t sgate_ovr = ul_step_gate[ti][idx % NSTEP];
            if (sgate_ovr > 0u) {
                if (sgate_ovr >= 128u) {
                    gate = step_samples(t, period, idx) + 1u;
                    next_tie = 1u;
                } else {
                    gate = (step_samples(t, period, idx) / (hits ? hits : 1u)) * (uint32_t)sgate_ovr / 128u;
                }
            }
        }
        t->seq_off = gate;
        if (ts_cfg.trk[ti].nl_mode && ts_run[ti].nl_last_dur > 0u) {
            uint32_t nl_gate = (period * (uint32_t)ts_run[ti].nl_last_dur) >> 1; /* 32nds -> 16th period * 0.5 */
            if (nl_gate < 64u) nl_gate = 64u;
            t->seq_off = nl_gate;
        }
        t->seq_hold = hits == 1u && !flam && ((s->flags & SF_SLIDE) != 0 || next_tie);
        keep = (t->seq_hold || ul_ext.sk[ti].dir == DIR_RAND) ? 0u : sk_seq_ties_of(t, nx, ns, qseq, qtrn);
        if (hits != 1u || flam) keep &= tm;
        if (t->rat_left) keep |= tm;
        sk_seq_k[ti] = (uint8_t)keep;
        sk_seq_tm[ti] = (uint8_t)tm;
        sk_seq_h2[ti] = tm ? period / 2u : 0u;
    }
#else
    uint32_t slide_in = t->seq_hold && t->seq_n && !(skip & SEQ_REP);
    uint32_t len = t->p[P_SLEN] ? (uint32_t)t->p[P_SLEN] : 1u;
    uint32_t next_tie = seq_eff_steps(t)[(idx + 1u) % len].time == ST_TIE;
    uint32_t hits = step_ratchet(s);
    uint8_t nn[4 + NLANE], vv[4 + NLANE];           /* the notes it plays: its notes, then its hits */
    uint32_t m = 0, sk = 0;
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    uint32_t qseq = t->p[P_QUANT] >= QN_SEQ && !(e->keys && e->keys(t, 0) >= 0);
    int32_t qtrn = qseq && t->p[P_QUANT] == QN_SEQT ? t->p[P_TRANS] : 0;
    if (!(skip & SEQ_REP)) {
        t->rat_left = 0;
        if ((skip & SEQ_MISS) || (!(skip & SEQ_ROLLED) && seq_miss(t, s, idx))) {
            seq_release(t);
            return;
        }
    }
    if (s->time == ST_TIE) {
        if (t->seq_n) {
            t->seq_off = gate + period / 2u;
            t->seq_hold = (s->flags & SF_SLIDE) != 0 || next_tie;   /* chains hold at any GATE / swing */
        }
        return;
    }
    if (s->time == ST_REST || (!s->n && !s->hit)) {
        seq_release(t);
        return;
    }
    if (hits > 1u) {                                /* RATCH: the gate of a part, no slide or tie out */
        gate = step_samples(t, period, idx) / hits * (uint32_t)t->p[P_SGATE] / 128u;
        if (!(skip & SEQ_REP))
            t->rat_left = (uint8_t)(hits - 1u);
    }
    for (i = 0; i < s->n && i < 4u; i++) {
        uint32_t x = s->note[i];
        if (qseq) {                                 /* QNT SEQ: onto the scale now; two notes snapping */
            x = (uint32_t)clamp(scale_snap(t, (int32_t)x + qtrn), 0, 127);   /* together play once */
            for (j = 0; j < m && nn[j] != x; j++)
                ;
            if (j < m)
                continue;
        }
        nn[m] = (uint8_t)x;
        vv[m] = (uint8_t)vel;
        sk |= ((skip >> i) & 1u) << m;
        m++;
    }
    for (i = 0; i < NLANE; i++)
        if ((s->hit >> i) & 1u) {
            nn[m] = DRUM_LANE_NOTE[i];
            vv[m] = (uint8_t)((s->acc >> i) & 1u ? 127u : vel);
            sk |= ((skip >> (8u + i)) & 1u) << m;
            m++;
        }
    t->slide_glide = (uint8_t)slide_in;
    if (!slide_in)
        seq_release(t);
    for (i = 0; i < m; i++)
        if (!((sk >> i) & 1u))
            trk_note_on(t, nn[i], vv[i]);
    if (slide_in)                                   /* release what is not held over */
        for (i = 0; i < t->seq_n; i++) {
            for (j = 0; j < m && nn[j] != t->seq_notes[i]; j++)
                ;
            if (j == m)
                trk_note_off(t, t->seq_notes[i]);
        }
    t->seq_n = 0;
    for (i = 0; i < m; i++)
        if (!((sk >> i) & 1u))
            t->seq_notes[t->seq_n++] = nn[i];
    t->seq_off = gate;
    t->seq_hold = hits == 1u && ((s->flags & SF_SLIDE) != 0 || next_tie);   /* next step a TIE: keep the notes to it */
#endif
}

/* MENU > CONTROL > STEP PREVIEW (1.2, Discussion #169): the UI asks for a step of a track to sound once (aud_req: step
 * << 8 | track + 1; ui_input.c cursor_move); with the transport stopped it plays here as the sequencer would play it,
 * through the track's sound: its notes or hits, accent, QNT SEQ (not its chance, ratchet repeats or locks), for a 1/16
 * at the track's GATE (seq_tick lets it go, stopped too). A SLIDE or TIE after it does not hold it. Nothing is recorded:
 * the step is only read */
static volatile uint32_t aud_req;
static __attribute__((noinline)) void seq_audition(void)
{
    uint32_t r = aud_req, i = (r & 0xFFu) - 1u, idx = r >> 8;
    track_t *t;
    uint16_t at;
    aud_req = 0;
    if (song.playing || cin_left || i >= NTRK || idx >= NSTEP
#if FELUCCA_UNLEASHED
        || part_off(i)
#endif
        )
        return;
    t = &trk[i];
    at = t->seq_idx;
    t->seq_idx = (uint16_t)idx;
    seq_step(t, &seq_eff_steps(t)[idx], idx, div_samples(2), SEQ_ROLLED);
    t->seq_idx = at;
    t->seq_hold = 0;
    t->rat_left = 0;
#if FELUCCA_UNLEASHED
    sk_seq_k[i] = sk_seq_tm[i] = 0u;
    sk_seq_h2[i] = 0u;
#endif
}

static __attribute__((noinline)) void seq_ratchet(track_t *t, uint32_t period)
{
    const step_t *s = &seq_eff_steps(t)[t->seq_idx];
    uint32_t hits = step_ratchet(s);
#if FELUCCA_UNLEASHED
    uint32_t ti = trk_index(t);
    if (hits == 1u && sk_step_flam(ti, t->seq_idx)) {
        uint32_t fl_s = SK_FLAM_SAMP < period / 2u ? SK_FLAM_SAMP : (period / 3u ? period / 3u : 1u);
        uint32_t org = ul_seq_rt[ti].rat_origin;
        uint32_t rel = (t->seq_pos >= org) ? (t->seq_pos - org) : 0u;
        if (rel < fl_s)
            return;
        t->rat_left = 0u;
        seq_step(t, s, t->seq_idx, period, SEQ_REP);
        return;
    }
#endif
    if (t->rat_left >= hits) {
        t->rat_left = 0;
        return;
    }
#if FELUCCA_UNLEASHED
    {
        uint32_t step_len = step_samples(t, period, t->seq_idx);
        uint32_t org = ul_seq_rt[trk_index(t)].rat_origin;
        uint32_t rel = (t->seq_pos >= org) ? (t->seq_pos - org) : 0u;
        if (rel < (hits - t->rat_left) * (step_len / hits))
            return;
    }
#else
    if (t->seq_pos < (hits - t->rat_left) * (step_samples(t, period, t->seq_idx) / hits))
        return;
#endif
    t->rat_left--;
    seq_step(t, s, t->seq_idx, period, SEQ_REP);
}

#if FELUCCA_UNLEASHED
static int32_t seq_nudge(const track_t *t, uint32_t idx, const step_t *s)
{
    /* v5.33: allow Dilla micro-timing nudge on ratcheted Trap hi-hat rolls too */
    if (t->p[P_SQNT] || s->time != ST_NOTE || (!s->n && !s->hit))
        return 0;
    {
        int32_t base_nd = sk_step_nudge64(trk_index(t), idx, s);
        int32_t g_nd = 0;
        if (ul_groove_tensor.intensity > 0u)
            ul_groove_feel_read_step(idx, &g_nd, 0);
        return clamp(base_nd + g_nd, -28, 28);
    }
}
#else
static int32_t seq_nudge(const track_t *t, const step_t *s)
{
    if (t->p[P_SQNT] || s->time != ST_NOTE || (!s->n && !s->hit) || step_ratchet(s) != 1u)
        return 0;
    return step_nudge(s);
}
#endif

/* 1.5.6 (#213): the matrix's TIME on step idx: how late it plays (samples, 0: on time). A NOTE step that plays
 * something, x1 (a ratcheted step's parts divide the step, as NUDGE); its VEL and first note are the sources' VEL
 * and KEY (mod.c mod_time). Not inlined: once a step, off the audio ISR's loop */
static __attribute__((noinline)) uint32_t seq_time(track_t *t, uint32_t idx, uint32_t period)
{
    const step_t *s = &seq_eff_steps(t)[idx];
    uint32_t vel = (s->flags & SF_ACCENT) ? 127u : (step_vel(s) ? step_vel(s) : 96u);
    if (s->time != ST_NOTE || (!s->n && !s->hit) || step_ratchet(s) != 1u)
        return 0;
    return mod_time(t, s->n ? s->note[0] : DRUM_LANE_NOTE[__builtin_ctz(s->hit) & (NLANE - 1u)], vel, period);
}

/* the automation a track plays: its slot's while a song plays (song_chain.c lanes; 0: a silent lane, none) */
static const motion_store_t *chain_motion(const track_t *t)
{
    uint32_t s = chain.lane[trk_index(t)];
    return !chain.running ? &motion : s < PROJ_SLOTS ? &chain.source[s].motion : 0;
}

/* step idx plays: its chance (the one roll, as seq_step made it: a step that does not play applies no lock), the
 * automation and the locks before the notes (so a note-on reads them: eng_drum's KIT, ..), the notes live recording
 * already sounds left out (rskip), then its notes. On its start, or (NUDGE) at its start + its nudge */
#if FELUCCA_UNLEASHED
static void ul_gen_check_dirty(uint32_t ti, uint8_t *dirty_mask);
#endif
static __attribute__((noinline)) void seq_play(track_t *t, uint32_t idx, uint32_t period)
{
    const step_t *s = &seq_eff_steps(t)[idx];
    const motion_store_t *m = chain_motion(t);
    uint32_t skip = SEQ_ROLLED, i, k;
#if FELUCCA_UNLEASHED
    uint32_t ti = trk_index(t);
    ul_seq_rt[ti].rat_origin = (t->seq_pos < 0x7FFFFFFFu) ? t->seq_pos : 0u;
    step_t ts_tmp;
    int32_t sm_note = 0, sm_vel = 0, sm_prob = 100;
    uint32_t sm_jump = 0u;
    if (!chain.running && (ul_smod.mod[ti][idx % NSTEP] != 0u || ul_smod_has_armed_chain(ti, idx % NSTEP))) {
        if (s != &ts_tmp) ts_tmp = *s;
        if (ts_tmp.n) sm_note = ts_tmp.note[0];
        sm_vel = step_vel(&ts_tmp) ? (int32_t)step_vel(&ts_tmp) : 96;
        sm_prob = (int32_t)step_chance_v(&ts_tmp);
        if (sm_prob > 100) sm_prob = 100;
        int sm_rc = ul_smod_eval(ti, idx % NSTEP, (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP),
                                 &sm_note, &sm_vel, &sm_prob, &sm_jump);
        if (sm_rc == 1) skip = SEQ_MISS;
        else if (sm_rc == 2) {
            ul_smod_next_ovr[ti] = (uint16_t)(sm_jump % (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP));
            if (sm_prob < 100) step_set_chance_v(&ts_tmp, (uint32_t)clamp(sm_prob, 0, 100));
            s = &ts_tmp;
        } else {
            if (ts_tmp.n) ts_tmp.note[0] = (uint8_t)clamp(sm_note, 0, 127);
            step_set_vel(&ts_tmp, (uint8_t)clamp(sm_vel, 1, 127));
            if (sm_prob != (int32_t)step_chance_v(&ts_tmp))
                step_set_chance_v(&ts_tmp, (uint32_t)clamp(sm_prob, 0, 100));
            s = &ts_tmp;
        }
    }
    if (skip != SEQ_MISS && ul_ccond.enabled && ((ul_ccond.follow_mask >> ti) & 1u) && s->time == ST_NOTE && s->n) {
        if (s != &ts_tmp) ts_tmp = *s;
        for (i = 0; i < ts_tmp.n && i < 4u; i++)
            ts_tmp.note[i] = (uint8_t)clamp(ul_ccond_apply(ti, ts_tmp.note[i]), 0, 127);
        s = &ts_tmp;
    }
    if (skip != SEQ_MISS && ul_groove_tensor.intensity > 0u && s->time == ST_NOTE) {
        int32_t g_nd = 0, g_vo = 0;
        ul_groove_feel_read_step(idx, &g_nd, &g_vo);
        if (g_vo != 0) {
            if (s != &ts_tmp) ts_tmp = *s;
            int32_t gv = (int32_t)(step_vel(&ts_tmp) ? step_vel(&ts_tmp) : 96u) + g_vo;
            step_set_vel(&ts_tmp, (uint8_t)clamp(gv, 1, 127));
            s = &ts_tmp;
        }
    }
    if (skip != SEQ_MISS && ((ul_smpe.enabled_mask >> ti) & 1u)) {
        const ul_smpe_rec_t *mpe = ul_smpe_get(ti, idx);
        if (mpe) {
            if (mpe->pitch_semi != 0 && s->time == ST_NOTE && s->n) {
                if (s != &ts_tmp) ts_tmp = *s;
                for (i = 0u; i < ts_tmp.n && i < 4u; i++)
                    ts_tmp.note[i] = (uint8_t)clamp((int32_t)ts_tmp.note[i] + (int32_t)mpe->pitch_semi, 0, 127);
                s = &ts_tmp;
            }
            mod_midi(t, 0xB0u, 74u, mpe->timbre_cc74);
            t->at = mpe->pressure;
            mod_midi(t, 0xD0u, mpe->pressure, 0u);
        }
    }
    /* v5.57: Refresh AUTO-SEC GEN LAB PRO preview buffers cleanly on section boundaries */
    ul_gen_check_dirty(ti, &ts_rt.gen_dirty_mask);
    if ((ts_cfg.trk[ti].mode != TS_ENG_OFF || ts_cfg.trk[ti].lyr_mode != TS_LYR_OVR) && !chain.running) {
        int ts_skip = 0;
        ts_hybrid_step(t, ti, idx, s, &ts_tmp, &ts_skip);
        s = &ts_tmp;
        if (ts_skip) skip = SEQ_MISS;
    } else if (ts_step_acc[ti][idx % NSTEP] || ts_cfg.trk[ti].se_amount || ts_cfg.trk[ti].ev_amount ||
               ts_cfg.trk[ti].tw_drop || ts_cfg.trk[ti].tw_human || ts_cfg.trk[ti].tw_branch ||
               ts_cfg.trk[ti].tw_shift || ts_cfg.trk[ti].tw_fol || ts_cfg.trk[ti].tw_logic ||
               ts_cfg.tw_cond[ti] || ts_cfg.trk[ti].flourish || ts_cfg.trk[ti].nl_mode ||
               ts_cfg.sub_div[ti] || ts_cfg.sub_human[ti]) {
        ts_tmp = *s;
        ts_step_post_process(t, ti, idx, &ts_tmp);
        s = &ts_tmp;
    }
    /* v5.57: Universal ENERGY arc & rests apply across ALL 8 tracks (STEP + LIVE + GEN LAB) */
    if (skip != SEQ_MISS && ts_cfg.trk[ti].mode == TS_ENG_OFF && (ts_cfg.lf.en_arc || ts_cfg.lf.en_rests) && s->time == ST_NOTE) {
        if (s != &ts_tmp) ts_tmp = *s;
        uint8_t ev_vel = step_vel(&ts_tmp) ? step_vel(&ts_tmp) : 96u;
        if (!ts_energy_allow_hit(ti, 0, &ev_vel))
            skip = SEQ_MISS;
        else
            step_set_vel(&ts_tmp, ev_vel);
        s = &ts_tmp;
    }
    if (ts_rt.play_shut[ti] || (ts_rt.ent_mute[ti] && ts_cfg.lf.ent_style == TS_STYLE_CUT))
        skip = SEQ_MISS;
    if (skip != SEQ_MISS && (ts_rt.cord_shift[ti] || ts_rt.cord_velo[ti]) && s->time == ST_NOTE) {
        if (s != &ts_tmp) ts_tmp = *s;
        for (i = 0; i < ts_tmp.n && i < 4u; i++)
            ts_tmp.note[i] = (uint8_t)clamp((int32_t)ts_tmp.note[i] + ts_rt.cord_shift[ti], 1, 127);
        int32_t cv = (int32_t)(step_vel(&ts_tmp) ? step_vel(&ts_tmp) : 96u) + ts_rt.cord_velo[ti];
        step_set_vel(&ts_tmp, (uint8_t)clamp(cv, 1, 127));
        s = &ts_tmp;
    }
#endif
    if (skip != SEQ_MISS && seq_miss(t, s, idx))
        skip = SEQ_MISS;
    if (m)
        motion_step(t, idx, m, skip == SEQ_ROLLED);
    if (t->rskip_n && t->rskip_idx == idx) {
        for (k = 0; k < t->rskip_n; k++) {
            for (i = 0; i < s->n; i++)
                if (s->note[i] == t->rskip[k])
                    skip |= 1u << i;
            for (i = 0; i < NLANE; i++)
                if (((s->hit >> i) & 1u) && DRUM_LANE_NOTE[i] == t->rskip[k])
                    skip |= 1u << (8u + i);
        }
        t->rskip_n = 0;
    }
    seq_step(t, s, idx, period, skip);
#if FELUCCA_UNLEASHED
    if (skip != SEQ_MISS)
        ul_smod_notify_fired(trk_index(t), idx);
#endif
}

/* QUANTIZE ON: step seq_idx plays on its start, or (1.5.6, #213) late by the matrix's TIME (not inlined, as seq_play) */
static __attribute__((noinline)) void seq_play_on(track_t *t, uint32_t period)
{
    uint32_t h = seq_time(t, t->seq_idx, period);
    if (h)
        t->nd_late = h + 1u;
    else
        seq_play(t, t->seq_idx, period);
}

/* NUDGE (1.2, #162; QUANTIZE OFF): a step plays at its start + nudge x DIV / 16. When a step starts its own late play
 * (nd_late) and the next step's early one (nd_early: that much before the end of this one) are latched; an early
 * play marks the step (nd_fired), whose start then plays nothing. A late play falls before the next start (at most
 * 7/16 of the step, the shortest swung step is 0.6 of it); an early one never before the late one of the step before.
 * Not across the end of a song row's pattern (the next row's pattern is not there yet): such a step plays on its
 * start. QUANTIZE ON (the default), or every nudge 0 (every older pattern): each step plays on its start, as before.
 * seq_nd_due: before step seq_idx's end is checked, the latched plays due by now (seq_pos): this step's late one, then
 * the next step's early one (not inlined: off the audio ISR's loop, and only called with one latched) */
static __attribute__((noinline)) void seq_nd_due(track_t *t, uint32_t period, uint32_t len, uint32_t cur_len, uint32_t n)
{
    if (t->nd_late != ND_NONE && (t->seq_pos >= t->nd_late - 1u || t->seq_pos >= cur_len)) {
        t->nd_late = ND_NONE;                       /* (also when a shorter DIV / LEN left it past the end) */
        seq_play(t, t->seq_idx, period);
    }
    if (t->nd_early != ND_NONE && t->seq_pos >= t->nd_early - 1u && t->seq_pos != 0x7FFFFFFFu + n) {
#if FELUCCA_UNLEASHED
        uint32_t ti = trk_index(t), nx = sk_seq_peek(t, len);
        t->nd_early = ND_NONE;
        t->nd_fired = (uint8_t)((nx & 0x7Fu) + 1u);
        sk_nd_fired[ti] = (uint16_t)nx;
#else
        uint32_t nx = (t->seq_idx + 1u) % len;
        t->nd_early = ND_NONE;
        t->nd_fired = (uint8_t)(nx + 1u);
#endif
        seq_play(t, nx, period);
    }
}

/* NUDGE: step seq_idx has started: it plays now (or played early: nd_fired), or its late play is latched; and the
 * next step's early play (not inlined, as seq_nd_due) */
static __attribute__((noinline)) void seq_nd_start(track_t *t, uint32_t period, uint32_t len)
{
#if FELUCCA_UNLEASHED
    uint32_t ti = trk_index(t), nx = sk_seq_peek(t, len);
    int32_t d;
    t->nd_early = ND_NONE;
    if (sk_nd_fired[ti] == t->seq_idx) {
        ;
    } else {
        uint32_t h = seq_time(t, t->seq_idx, period);
        d = seq_nudge(t, t->seq_idx, &seq_eff_steps(t)[t->seq_idx]);
        if (d > 0 || h)
            t->nd_late = (uint32_t)(d > 0 ? d : 0) * period / SK_NUDGE_DIV + h + 1u;
        else
            seq_play(t, t->seq_idx, period);
    }
    t->nd_fired = 0;
    sk_nd_fired[ti] = 0xFFFFu;
    if ((!chain.running || nx) && ul_ext.sk[ti].dir != DIR_RAND &&
        (d = seq_nudge(t, nx, &seq_eff_steps(t)[nx])) < 0) {
        uint32_t at = step_samples(t, period, t->seq_idx), back = (uint32_t)-d * period / SK_NUDGE_DIV;
        at = (at > back ? at - back : 0u) + 1u;
        t->nd_early = at < t->nd_late ? t->nd_late : at;
    }
#else
    uint32_t nx = (t->seq_idx + 1u) % len;
    int32_t d;
    t->nd_early = ND_NONE;
    if (t->nd_fired == t->seq_idx + 1u) {
        ;                                           /* (it played early) */
    } else {                                        /* late by its NUDGE and (1.5.6) the matrix's TIME */
        uint32_t h = seq_time(t, t->seq_idx, period);
        d = seq_nudge(t, &seq_steps(t)[t->seq_idx]);
        if (d > 0 || h)
            t->nd_late = (uint32_t)(d > 0 ? d : 0) * period / NUDGE_DIV + h + 1u;
        else
            seq_play(t, t->seq_idx, period);
    }
    t->nd_fired = 0;
    if ((!chain.running || nx) && (d = seq_nudge(t, &seq_steps(t)[nx])) < 0) {
        uint32_t at = step_samples(t, period, t->seq_idx), back = (uint32_t)-d * period / NUDGE_DIV;
        at = (at > back ? at - back : 0u) + 1u;
        t->nd_early = at < t->nd_late ? t->nd_late : at;   /* (never before this step's own late play) */
    }
#endif
}

/* step seq_idx starts (seq_tick; top: PLAY's or a SONG section's first): a loop's first counts it (seq_cond_miss), a
 * recorded note held ties into it (not inlined: once a step, off the audio ISR's loop) */
static __attribute__((noinline)) void seq_enter(track_t *t, uint32_t top, uint32_t len)
{
    if (!t->seq_idx)
        t->cond_loop = (uint8_t)(top || t->cond_loop + 1u >= COND_LOOPS ? 0u : t->cond_loop + 1u);
    rec_hold(t, t->seq_idx, len);
}

static void seq_tick(track_t *t, uint32_t n)
{
    uint32_t period, len, top;
#if FELUCCA_UNLEASHED
    uint32_t ti = trk_index(t);
    if (part_off(ti))
        return;
#endif
    if (song.g[G_CLOCK])
        n = midi_grid_advance(&midi_seq_grid[trk_index(t)], n, (uint32_t)t->p[P_SDIV]);
#if FELUCCA_UNLEASHED
    n = ul_poly_scale_samples(ti, n);
    if (!song.g[G_CLOCK] && ts_rt.cord_tempo_q12 != 4096)
        n = (n * (uint32_t)ts_rt.cord_tempo_q12) >> 12;
    if (qgp.half_on) {
        uint32_t tot = n + ul_seq_rt[ti].half_acc;
        ul_seq_rt[ti].half_acc = (uint8_t)(tot & 1u);
        n = tot >> 1;
    }
    if (!song.paused && t->seq_n && !t->seq_hold) {
        if (t->seq_off <= n) {
            if (sk_seq_k[ti] || sk_seq_h2[ti])
                sk_seq_gate_end(t);
            else
                seq_release(t);
        } else {
            t->seq_off -= n;
        }
    }
#else
    if (t->seq_n && !t->seq_hold) {
        if (t->seq_off <= n)
            seq_release(t);
        else
            t->seq_off -= n;
    }
#endif
    if (!song.playing)
        return;
    period = div_samples(seq_eff_div(t));
    len = seq_eff_len(t);
#if FELUCCA_UNLEASHED
    if (ts_rt.clk_pending[ti]) {
        ts_rt.clk_pending[ti]--;
        t->seq_idx = (uint16_t)(ts_cfg.trk[ti].seq_dir ? ts_seq_next_idx(ti, t->seq_idx % len, len)
                                                        : sk_seq_after(ul_ext.sk[ti].dir, t->seq_idx % len, &sk_seq_rev[ti], len));
        seq_enter(t, 0u, len);
        ul_mlane_seq_step(ti, len, 0);
        seq_play(t, t->seq_idx, period);
        if (t->nd_late | t->nd_early)
            seq_nd_due(t, period, len, step_samples(t, period, t->seq_idx), n);
        return;
    }
#endif
    if (ul_canon[ti].master_on) {
        uint32_t ch;
        for (ch = 0u; ch < UL_CANON_HEADS; ch++) {
            uint16_t cst = 0u;
            if (ul_canon_advance_samples(ti, ch, n, period, len, &cst)) {
                const step_t *cs = &seq_eff_steps(t)[cst];
                for (uint32_t vi = 0u; vi < 4u; vi++) {
                    if (ul_canon[ti].head[ch].last_notes[vi]) {
                        trk_note_off(t, ul_canon[ti].head[ch].last_notes[vi]);
                        ul_canon[ti].head[ch].last_notes[vi] = 0u;
                    }
                }
                if (ul_canon[ti].head[ch].last_note) {
                    trk_note_off(t, ul_canon[ti].head[ch].last_note);
                    ul_canon[ti].head[ch].last_note = 0u;
                }
                if (cs->time == ST_NOTE && cs->n) {
                    uint32_t cv = (uint32_t)clamp(((int32_t)(step_vel(cs) ? step_vel(cs) : 96u) * ul_canon[ti].head[ch].vel_scale) / 100, 12, 127);
                    for (uint32_t vi = 0u; vi < cs->n && vi < 4u; vi++) {
                        int32_t cn = (int32_t)cs->note[vi] + (int32_t)ul_canon[ti].head[ch].transpose;
                        cn = ul_ccond_apply(ti, clamp(cn, 12, 115));
                        trk_note_on(t, (uint32_t)cn, cv);
                        ul_canon[ti].head[ch].last_notes[vi] = (uint8_t)cn;
                    }
                    ul_canon[ti].head[ch].last_note = ul_canon[ti].head[ch].last_notes[0];
                }
            }
        }
    }
    t->seq_pos += n;
    for (;;) {
        uint32_t cur_len = step_samples(t, period, t->seq_idx);
        if (t->nd_late | t->nd_early)
            seq_nd_due(t, period, len, cur_len, n);
        if (t->seq_pos < cur_len && t->seq_pos != 0x7FFFFFFFu + n)
            break;
        top = t->seq_pos >= 0x7FFFFFFFu;            /* (PLAY, a SONG section: its first step) */
        t->seq_pos = top ? (chain.running ? chain.carry : 0u) : t->seq_pos - cur_len;
#if FELUCCA_UNLEASHED
        if (!top && ul_smod_next_ovr[ti] != 0xFFFFu) {
            t->seq_idx = (uint16_t)(ul_smod_next_ovr[ti] % len);
            ul_smod_next_ovr[ti] = 0xFFFFu;
        } else {
            t->seq_idx = (uint16_t)(ts_cfg.trk[ti].seq_dir ? ts_seq_next_idx(ti, t->seq_idx % len, len)
                                                            : sk_seq_after(ul_ext.sk[ti].dir, t->seq_idx % len, &sk_seq_rev[ti], len));
        }
        if (!top && (t->seq_idx == 0u || (ul_ext.sk[ti].dir == DIR_REV && t->seq_idx + 1u == len))) {
            ul_seq_rt[ti].seq_wrapped = 1u;
            ul_smod_notify_wrap(ti);
            ul_first_pass[ti] = 0u;
        }
        if (top) ul_first_pass[ti] = 1u;
        seq_enter(t, top, len);
        ul_mlane_seq_step(ti, len, (int)top);
        if (t->p[P_SQNT] && sk_nd_fired[ti] == 0xFFFFu)
            seq_play_on(t, period);
        else
            seq_nd_start(t, period, len);
#else
        t->seq_idx = (uint16_t)((t->seq_idx + 1u) % len);
        seq_enter(t, top, len);
        if (t->p[P_SQNT] && !t->nd_fired)
            seq_play_on(t, period);                 /* QUANTIZE ON: every step on its start, as before 1.2 */
        else
            seq_nd_start(t, period, len);
#endif
    }
    if (t->rat_left)
        seq_ratchet(t, period);
}

/* MIDI in: the track a channel plays (0..15): G_ROUTE CH1-4 (0) channels 1..4 their parts (5..16 never get
 * here: midi_event drops them), SEL (1) every channel the selected track; CH5-8 .. CH13-16 (2..4) as CH1-4 on
 * their four channels (midi_base); TRACK (5, 1.5.5) the first track set to the channel, else the first set to OMNI, else
 * none (dropped as a channel outside a block) */
static uint8_t midi_route;                 /* the G_ROUTE events_block last saw (a change to a block: midi_route_block;
                                            * MIDI_ROUTE_AGAIN: TRACK's channels changed, the same again) */
#define MIDI_ROUTE_AGAIN 0xFFu
#if !FELUCCA_UNLEASHED
static int32_t midi_slot(uint32_t ch)      /* the track channel ch plays, -1 none (and with SEL) */
{
    int32_t b = midi_base(), omni = -1;
    uint32_t i;
    if (b != -2)
        return b >= 0 && ch - (uint32_t)b < NPART ? (int32_t)(ch - (uint32_t)b) : -1;
    for (i = 0; i < NPART; i++) {
        uint32_t c = mch_get(i);
        if (c == ch)
            return (int32_t)i;
        if (c == MCH_OMNI && omni < 0)
            omni = (int32_t)i;
    }
    return omni;
}
#endif
#if FELUCCA_UNLEASHED
/* 4-bit track mask for MIDI channel ch and note (note < 0: union of split zones for CC/bend/AT/PC). */
static uint32_t midi_mask(uint32_t ch, int32_t note)
{
    int32_t b = midi_base();
    uint32_t i, m = 0, omni = 0, on = parts_on_mask();
    if (b == -1)                                        /* ROUTE_SEL: every channel plays PARTS */
        return parts_perf_mask(note);
    if (b == -2) {                                      /* ROUTE_TRACK: all tracks on ch, else all OMNI */
        for (i = 0; i < NPART; i++) {
            uint32_t c = mch_get(i);
            if (!((on >> i) & 1u))
                continue;
            if (c == ch)
                m |= 1u << i;
            else if (c == MCH_OMNI)
                omni |= 1u << i;
        }
        return m ? m : omni;
    }
    uint32_t r = (uint32_t)song.g[G_ROUTE];
    uint32_t span = (r == 0u || r == ROUTE_FOLW) ? NPART : 4u;
    if (ch - (uint32_t)b >= span)
        return 0u;
    if (ch == (uint32_t)b && (r == ROUTE_FOLW || parts_mode() != PT_MONO))
        return parts_perf_mask(note);
    return (1u << (ch - (uint32_t)b)) & on;
}
static int midi_in_block(uint32_t ch) { return midi_mask(ch, -1) != 0u; }
static track_t *midi_track(uint32_t ch)
{
    uint32_t m = midi_mask(ch, -1);
    return m ? &trk[__builtin_ctz(m)] : TSEL;
}
#else
static int midi_in_block(uint32_t ch) { return midi_slot(ch) >= 0; }   /* ch is heard by a track (never with SEL) */
static track_t *midi_track(uint32_t ch)
{
    int32_t k = midi_slot(ch);
    return k >= 0 ? &trk[k] : TSEL;
}
#endif

#include "midi_control.c"
#include "midi_clock.c"

/* the count-in: its first beat now (accented) */
static __attribute__((noinline)) void cin_begin(void)
{
    cin_total = cin_left = (uint8_t)(4u * cin_bars);
    cin_pos = 0;
    memset(cin_n, 0, sizeof cin_n);
    click_req = 2;
}
/* n samples on: a beat ends; the last one starts the sequencer (in this block, before seq_tick: step 0 with it) */
static __attribute__((noinline)) void cin_block(uint32_t n)
{
    uint32_t b = click_beat_len();
    cin_pos += n;
    if (cin_pos < b)
        return;
    cin_pos -= b;
    cin_pos = cin_pos < b ? cin_pos : 0u;
    if (--cin_left) {
        click_req = (uint8_t)((cin_total - cin_left) % 4u ? 1u : 2u);
        return;
    }
    seq_start();
    cin_flush = 1;
}
/* the count-in's kept notes onto step 1, which has just started (events_block, after seq_tick): as if played now */
static __attribute__((noinline)) void cin_record(void)
{
    uint32_t i, k;
    cin_flush = 0;
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        for (k = 0; k < cin_n[i]; k++)
            if (rec_on(t)) {
                rec_note(t, cin_note[i][k], cin_vel[i][k]);
                if ((cin_up[i] >> k) & 1u)
                    rec_release(t, cin_note[i][k]);
            }
        cin_n[i] = 0;
    }
}
/* the metronome's beat: adv samples on while the transport runs (click.c sounds it in this block) */
static void click_tick(uint32_t adv)
{
    if (song.g[G_CLOCK]) adv = midi_grid_advance(&midi_click_grid, adv, 2u);
    uint32_t p = div_samples(2), beat = 0;
    if (clk_pos == CLK_START) {
        clk_pos = 0;
        clk_step = 0;
        beat = 2;
    } else {
        clk_pos += adv;
        while (clk_pos >= p) {                      /* (as seq_tick: the remainder kept) */
            clk_pos -= p;
            clk_step = (clk_step + 1u) & 15u;
            if (!(clk_step & 3u))
                beat = clk_step ? 1u : 2u;
        }
    }
    if (beat && click_wanted())
        click_req = (uint8_t)beat;
}
/* the beat of the bar the click is on (0..3: 0 the accented first), -1 stopped: the count-in's, else the playing
 * transport's (clk_step, internal or external clock). It moves in the block a beat clicks in (the header's metronome,
 * ui_draw.c, swings on it; CLICK OFF it moves all the same) */
static int32_t click_beat_now(void)
{
    if (cin_left)
        return (int32_t)((uint32_t)(cin_total - cin_left) % 4u);
    if (!song.playing)
        return -1;
    return clk_pos == CLK_START ? 0 : (int32_t)(clk_step >> 2);
}

/* Guizmoh/K-WASUB anti-stuck-note safeguard: release poly/unison voices when P_VOICE switches POLY/UNISON -> MONO/LEGATO mid-note. */
static uint8_t kwasub_vmode[NTRK], kwasub_vinit;
static void kwasub_voice_guard(track_t *t, uint32_t ti)
{
    uint8_t cur_vm = (uint8_t)t->p[P_VOICE];
    if ((kwasub_vinit >> ti) & 1u) {
        if ((kwasub_vmode[ti] == V_POLY && cur_vm != V_POLY) ||
            (kwasub_vmode[ti] == V_UNISON && cur_vm != V_UNISON)) {
            if ((cur_vm == V_MONO || cur_vm == V_LEGATO) && t->nmono > 0u) {
                /* Release stale polyphonic voices while preserving the current mono/legato note */
                uint32_t vi;
                for (vi = 0u; vi < NVOICE; vi++) {
                    if (t->v[vi].active && !(vi == t->m_vi && t->v[vi].note == t->mono_note)) {
                        t->v[vi].gate = 0u;
                        t->v[vi].stage = 3u;
                    }
                }
            } else {
                trk_all_off(t);
            }
            if (t->arp_note || t->arp_ch[0] || t->arp_ch[1] || t->arp_ch[2])
                arp_forget(t);
        }
    }
    kwasub_vmode[ti] = cur_vm;
    kwasub_vinit |= (uint8_t)(1u << ti);
}

/* everything that happens between two rendered blocks */
static void events_block(uint32_t n)
{
    uint32_t i, pr, seq_n = n;
    uint32_t clock_mode = (uint32_t)song.g[G_CLOCK];
    if (midi_clock.mode != clock_mode) {
        seq_stop();
        memset(&midi_clock, 0, sizeof midi_clock);
        midi_clock.mode = (uint8_t)clock_mode;
        midi_beat_samples = 0;
    }
    if (cin_left && !clock_mode)
        cin_block(n);
    if (transport_req == 1u) {
        if (clock_mode)
            midi_clock_transport(0xFAu, fm1_ms);
        else if (cin_left)
            ;                                       /* counting in already (the UI's PLAY stops it: seq_counting) */
        else if (song.paused && !chain.armed) {
            /* v5.40: PLAY while paused resumes from the preserved playhead instead of resetting to step 0 */
            song.paused = 0u;
            song.playing = 1u;
        } else if (cin_bars && (song.rec & ~step_record_mask) && !song.playing && !chain.armed)
            cin_begin();                            /* recording from stop: the count-in first */
        else
            seq_start();
        transport_req = 0;
    } else if (transport_req == 2u) {
        song.paused = 0u;
        seq_stop();
        transport_req = 0;
    } else if (transport_req == 3u) {                 /* GLO + PLAY: from the top without stopping (INT clock) */
        if (!clock_mode) {
            song.paused = 0u;
            seq_stop();
            seq_start();
        }
        transport_req = 0;
    } else if (transport_req == 4u) {                 /* v5.24/v5.35: PAUSE preserving exact playhead & ARP latch */
        if (song.playing) {
            song.playing = 0u;
            song.paused = 1u;
            for (i = 0; i < NTRK; i++) {
                track_t *pt = &trk[i];
                seq_release(pt);
                if (pt->arp_note || pt->arp_ch[0] || pt->arp_ch[1] || pt->arp_ch[2])
                    arp_off(pt);
                trk_all_off(pt);
                cap_release_held(i);
                crv_latch_release_all(pt);
            }
        }
        transport_req = 0;
    } else if (transport_req == 5u) {                 /* v5.24/v5.35: RESUME from exact paused playhead */
        if (song.paused) {
            song.paused = 0u;
            song.playing = 1u;
        } else if (!song.playing && !clock_mode) {
            seq_start();
        }
        transport_req = 0;
    }
    if (midi_route != (uint8_t)song.g[G_ROUTE]) {     /* ROUT changed: a block lets go of the other channels */
        midi_route = (uint8_t)song.g[G_ROUTE];
        if (midi_route != ROUTE_SEL)
            midi_route_block();
    }
    pr = panic_req;
    panic_req = 0;
    if (midi_in_overflow) {                            /* a lost note-off must never leave a held note */
        mi_r = mi_w;
        memset(midi_sel_on, 0, sizeof midi_sel_on);
        memset(midi_ch, 0, sizeof midi_ch);
        memset(midi_owners, 0, sizeof midi_owners);
        memset(mchord, 0, sizeof mchord);
        midi_hint = 0;
        for (i = 0; i < NTRK; i++) {
            trk[i].rh_n = trk[i].rskip_n = 0;
            trk[i].seq_n = trk[i].seq_hold = trk[i].slide_glide = trk[i].rat_left = 0;
        }
        pr |= (1u << NTRK) - 1u;
        RING_PUBLISH();
        midi_in_overflow = 0;
    }
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        if ((pr >> i) & 1u) {
            track_preset_flush(t, n);
            midi_forget_track(i);
            trk_all_off(t);
#if FELUCCA_UNLEASHED
            crv_latch_release_all(t);
            cext_release_follower(i);
            cap_release_held(i);
#endif
            t->nheld = 0;
            t->arp_phys = 0;
            arp_forget(t);
        }
        engine_block(t);                              /* engine switch: fade, then switch (voice.c) */
        kwasub_voice_guard(t, i);
        /* ARP turned off, or HOLD released with no key down: drop the latched chord */
        if ((t->armp && !t->p[P_AMODE]) || (t->aholdp && !(t->p[P_AHOLD]
#if FELUCCA_UNLEASHED
            || t->p[P_LATCH]
#endif
        ) && !t->arp_phys)) {
            t->nheld = 0;
            if (!t->p[P_AMODE])
                t->arp_phys = 0;
            if (t->arp_note || t->arp_ch[0] || t->arp_ch[1] || t->arp_ch[2])
                arp_silence(t);
        }
        t->armp = t->p[P_AMODE];
        t->aholdp = (int16_t)(t->p[P_AHOLD]
#if FELUCCA_UNLEASHED
            || t->p[P_LATCH]
#endif
        );
    }
#if FELUCCA_UNLEASHED
    crv_latch_block();
    cext_block();
#endif
    keyboard_block();
    if (kt_seq != kt_done)
        kt_block();
    while (mi_r != mi_w) {                            /* USB-MIDI (and TRS) in */
        uint32_t at = mi_r % MQ, pkt = midi_in_q[at], status = (pkt >> 8) & 0xFFu;
        uint32_t st = status & 0xF0u, ch = status & 0x0Fu;
        uint32_t d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu;
        uint32_t source = midi_in_source[at] ? midi_in_source[at] : 1u, ms = midi_in_ms[at];
        mi_r++;
        if (status >= 0xF8u) {
#if FELUCCA_UNLEASHED && defined(FL_USERDSP_WASM) && FL_USERDSP_WASM
            uint32_t ti_ud;
            for (ti_ud = 0u; ti_ud < NPART; ti_ud++) {
                if (eng_idx(trk[ti_ud].eng_req) == ENGI_USERDSP && fl_userdsp_wasm_is_loaded(ti_ud))
                    fl_userdsp_wasm_push_midi(ti_ud, (uint8_t)status, (uint8_t)d1, (uint8_t)d2);
            }
#endif
            if (clock_mode == source) {
                if (status == 0xF8u)
                    midi_clock_pulse(ms);
                else
                    midi_clock_transport(status, ms);
            }
        } else
            midi_event(st, ch, d1, d2);
    }
    if (clock_mode) {
        seq_n = 0;
        if (song.playing) {
            uint32_t last = midi_clock.have_pulse ? midi_clock.last_ms : midi_clock.start_ms;
            if (fm1_ms - last > 500u) {
                seq_stop();                         /* cable loss must not leave a running held note */
                midi_clock.tempo_valid = 0;
                clock_lost = (uint8_t)clock_mode;
            } else
                seq_n = midi_clock_advance(fm1_ms);
        }
    }
    if (aud_req)
        seq_audition();                               /* (STEP PREVIEW: a step sounds, stopped) */
    chain_tick(clock_mode && chain.running ? midi_seq_preview(&trk[chain.clk], seq_n) : seq_n);
    for (i = 0; i < NTRK; i++)
        seq_tick(&trk[i], seq_n);
#if FELUCCA_UNLEASHED
    if (!song.paused) {
        cap_tick(n); /* Raw audio samples (never MIDI clock grid units) */
        sk_strum_tick(n);
    }
    if (!song.playing && !song.paused)
        sk_take_samp_acc += n;
#endif
    if (cin_flush)
        cin_record();
    if (song.playing) {
        click_tick(seq_n);
#if FELUCCA_UNLEASHED
        if (ul_midi_clk_out) {
            static uint32_t ul_mclk_out_acc = 0u;
            uint32_t pulse_s = beat_samples() / 24u;
            if (pulse_s < 1u) pulse_s = 1u;
            ul_mclk_out_acc += n;
            while (ul_mclk_out_acc >= pulse_s) {
                ul_mclk_out_acc -= pulse_s;
                midi_out_event(0x0Fu | (0xF8u << 8)); /* USB-MIDI CIN 0xF single-byte real-time Clock */
            }
        }
#endif
    }
    if (!song.paused) {
        for (i = 0; i < NPART; i++) {
            uint32_t arp_n = clock_mode ? midi_grid_advance(&midi_arp_grid[i], seq_n, (uint32_t)trk[i].p[P_ARATE]) : n;
            arp_step(&trk[i], arp_n, clock_mode && song.playing ? arp_n : n);
        }
    }
    for (i = 0; i < NTRK; i++)
        kwasub_voice_guard(&trk[i], i);
    if (!song.paused) {
        beat_pos += clock_mode ? midi_grid_advance(&midi_beat_grid, seq_n, 0u) : n; /* ARP LED beat */
        if (beat_pos >= beat_samples()) {
            beat_pos -= beat_samples();
            beat_pos = beat_pos < beat_samples() ? beat_pos : 0u;
            beat_n = (beat_n + 1u) & 3u;
#if FELUCCA_UNLEASHED
            if (beat_n == 0u && song.playing) {
                ts_bar_cnt++;
                ul_ccond_eval_bar(ts_bar_cnt);
                ts_longform_bar(ts_bar_cnt);
                ul_auto_tick_audio(ts_bar_cnt, fm1_ms);
            }
#endif
        }
    }
    if (song.playing)
        song.tick++;
}

#if FELUCCA_UNLEASHED
#include "unleashed/gen/seq_gen.c"
#include "unleashed/tessera/ts_gen.c"
#include "unleashed/tessera/ts_longform.c"
#include "unleashed/lote08/ul_seq_arp.c"
#endif
