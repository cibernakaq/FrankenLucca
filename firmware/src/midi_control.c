/* SPDX-License-Identifier: GPL-3.0-only
 * Adapted from MIDI control contribution by ChanceTheMaker (2026).
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Shared USB/TRS channel controls. Included by seq.c after its input helpers.
 * USB and TRS intentionally share channel state, matching the existing routing.
 * A synth part has one live bend/wheel state; channels assigned to the same part
 * share it (last controller wins). Drum hits ignore bend and sustain. CC1 keeps the existing matrix routing. */
typedef struct {
    int16_t bend;                           /* signed 14-bit value, zero = centre */
    uint8_t wheel, pedal, targets;
    uint8_t owned[NTRK];                    /* held/pedal notes per track, at most 128 per channel */
    uint8_t ready, semis, cents;
    uint8_t rpn_msb, rpn_lsb;
    uint8_t nrpn_msb, nrpn_lsb;
    uint8_t nrpn_data_msb, nrpn_data_lsb;
    uint8_t param_mode;                     /* 0 = none, 1 = RPN active, 2 = NRPN active */
    uint8_t bank_msb, bank_lsb;             /* CC 0 Bank MSB, CC 32 Bank LSB */
} midi_channel_t;
static midi_channel_t midi_ch[16];
/* Low bits: track + 1. High bit: key released, held by its channel's pedal. */
/* Compact 2-byte midi_notes[ch][note] (1-byte when NTRK <= 4): bits 0..7 = active tracks T1..T8, bits 8..15 = pedal-held tracks. */
#if FELUCCA_UNLEASHED
static uint16_t midi_sel_on[16][128];
#else
static uint8_t midi_sel_on[16][128];
#endif
#define midi_notes midi_sel_on
static uint16_t midi_owners[NTRK];           /* avoids rescanning all 2048 entries for CC123 */
#define MIDI_PEDAL_NOTE 0x80u

static midi_channel_t *midi_channel(uint32_t ch)
{
    midi_channel_t *c = &midi_ch[ch];
    if (!c->ready) {
        c->semis = 2;
        c->rpn_msb = c->rpn_lsb = 127;
        c->nrpn_msb = c->nrpn_lsb = 127;
        c->nrpn_data_msb = c->nrpn_data_lsb = 0;
        c->param_mode = 0;
        c->bank_msb = c->bank_lsb = 0;
        c->ready = 1;
    }
    return c;
}

static uint32_t midi_targets(uint32_t ch)
{
#if FELUCCA_UNLEASHED
    return midi_channel(ch)->targets | midi_mask(ch, -1);
#else
    return midi_channel(ch)->targets | (1u << trk_index(midi_track(ch)));
#endif
}

static void midi_expression(track_t *t, const midi_channel_t *c)
{
#if FELUCCA_UNLEASHED
    if (song.g[G_ROUTE] == ROUTE_MPE) {
        midi_bend_target[trk_index(t)] = 0;
        return;
    }
#endif
    int32_t range = ((int32_t)c->semis * 100 + c->cents) * 256 / 100;
    if (drum_track(t))
        return;
    midi_bend_target[trk_index(t)] = (int32_t)c->bend * range / (c->bend < 0 ? 8192 : 8191);
}

static void midi_expression_channel(uint32_t ch)
{
    uint32_t i, mask = midi_targets(ch);
    for (i = 0; i < NPART; i++)
        if (mask & (1u << i))
            midi_expression(&trk[i], midi_channel(ch));
}

/* a MIDI note of track t sounds note: one played as itself, or a tone of one played as a chord (chord.c) */
static int midi_note_held(const track_t *t, uint32_t note)
{
#if FELUCCA_UNLEASHED
    uint32_t ch, ti = trk_index(t), bit = 1u << ti, id = ti + 1u;
    for (ch = 0; ch < 16u; ch++)
        if ((midi_notes[ch][note] & bit) && !mchord_of(ch, note, id))
            return 1;
    return mchord_held(id, note);
#else
    uint32_t ch, id = trk_index(t) + 1u;
    for (ch = 0; ch < 16u; ch++)
        if ((midi_notes[ch][note] & 0x7Fu) == id && !mchord_of(ch, note, id))
            return 1;
    return mchord_held(id, note);
#endif
}

/* a key held on track t sounds note (the key's own note, or a tone of its chord) */
static int midi_local_held(const track_t *t, uint32_t note)
{
    uint32_t k, i;
#if FELUCCA_UNLEASHED
    uint32_t ti = trk_index(t);
    for (k = 0; k < 27u; k++)
        if (kb_chn_m[k][ti])
            for (i = 0; i < kb_chn_m[k][ti]; i++)
                if (kb_chord_m[k][ti][i] == note)
                    return 1;
#else
    for (k = 0; k < 27u; k++)
        if (kb_chn[k] && kb_trk[k] == trk_index(t))
            for (i = 0; i < kb_chn[k]; i++)
                if (kb_chord[k][i] == note)
                    return 1;
#endif
    return 0;
}

#if FELUCCA_UNLEASHED
/* 16-bit midi_notes[ch][note]: bits 0..7 = active tracks T1..T8, bits 8..15 = pedal-held tracks T1..T8. */
static void midi_release_mask(uint32_t ch, uint32_t note, uint32_t rmask)
{
    uint32_t held = midi_notes[ch][note] & 0xFFu & rmask, ti;
    if (!held)
        return;
    midi_notes[ch][note] &= (uint16_t)~(held | (held << 8));
    for (ti = 0; ti < NTRK; ti++) {
        uint32_t id = ti + 1u, n = 1, i;
        mchord_t *m;
        uint8_t nn[CHORD_MAX];
        if (!((held >> ti) & 1u))
            continue;
        if (midi_owners[ti])
            midi_owners[ti]--;
        if (midi_ch[ch].owned[ti] && !--midi_ch[ch].owned[ti])
            midi_ch[ch].targets &= (uint8_t)~(1u << ti);
        m = mchord_of(ch, note, id);
        nn[0] = (uint8_t)note;
        if (m) {
            n = m->n;
            for (i = 0; i < n; i++)
                nn[i] = m->note[i];
            m->id = 0;
        }
        for (i = 0; i < n; i++)
            if (!midi_local_held(&trk[ti], nn[i])) {
                ul_mpe_rel_ch = (song.g[G_ROUTE] == ROUTE_MPE) ? (uint8_t)ch : (uint8_t)UL_MCH_NONE;
                input_off(&trk[ti], nn[i]);
                ul_mpe_rel_ch = UL_MCH_NONE;
            }
    }
}

static void midi_release(uint32_t ch, uint32_t note)
{
    midi_release_mask(ch, note, 0xFFu);
}
#else
static void midi_release(uint32_t ch, uint32_t note)
{
    uint32_t id = midi_notes[ch][note] & 0x7Fu;
    midi_notes[ch][note] = 0;
    if (id) {
        midi_owners[id - 1u]--;
        if (!--midi_ch[ch].owned[id - 1u])
            midi_ch[ch].targets &= (uint8_t)~(1u << (id - 1u));
    }
    if (id) {
        mchord_t *m = mchord_of(ch, note, id);
        uint8_t nn[CHORD_MAX];
        uint32_t n = 1, i;
        nn[0] = (uint8_t)note;
        if (m) {                                  /* a chord: exactly the notes it started */
            n = m->n;
            for (i = 0; i < n; i++)
                nn[i] = m->note[i];
            m->id = 0;
        }
        for (i = 0; i < n; i++)
            if (!midi_local_held(&trk[id - 1u], nn[i]))
                input_off(&trk[id - 1u], nn[i]);  /* input_off also checks other MIDI owners */
    }
}
#endif

/* a MIDI note-on (ch, note) of track t: its chord (chord.c) or the note alone. A note another key or MIDI
 * note holds already sounds: not started again */
static void midi_play(track_t *t, uint32_t ch, uint32_t note, uint32_t vel)
{
    uint8_t nn[CHORD_MAX];
    uint32_t n = chord_build(t, note, nn), i, f = 0;
    if (n > 1u || nn[0] != note)
        for (f = 0; f < MCHORD_N && mchord[f].id; f++)
            ;
    if (f == MCHORD_N) {                          /* no room to keep a chord: the note alone */
        n = 1;
        nn[0] = (uint8_t)note;
    }
    for (i = 0; i < n; i++)
        if (((song.g[G_ROUTE] == ROUTE_MPE) ? !(midi_notes[ch][nn[i]] & (1u << trk_index(t))) : !midi_note_held(t, nn[i])) && !midi_local_held(t, nn[i])) {
            ul_mpe_cur_ch = (uint8_t)ch;
            input_on(t, nn[i], vel);
            ul_mpe_cur_ch = UL_MCH_NONE;
        }
    if (n > 1u || nn[0] != note) {
        mchord_t *m = &mchord[f];
        m->ch = (uint8_t)ch;
        m->src = (uint8_t)note;
        m->n = (uint8_t)n;
        for (i = 0; i < n; i++)
            m->note[i] = nn[i];
        m->id = (uint8_t)(trk_index(t) + 1u);
    }
}

static void midi_note_event(uint32_t ch, uint32_t note, uint32_t vel)
{
    midi_channel_t *c = midi_channel(ch);
#if FELUCCA_UNLEASHED
    uint32_t owned = midi_notes[ch][note] & 0xFFu, ti;
    if (vel) {
        uint32_t mask = midi_mask(ch, (int32_t)note);
        duell_duck_midi(ch, note);
        if (owned)
            midi_release(ch, note);
        if (!mask)
            return;
        for (ti = 0; ti < NTRK; ti++) {
            track_t *t;
            uint32_t v;
            if (!((mask >> ti) & 1u))
                continue;
            t = &trk[ti];
            midi_expression(t, c);
            if (t != TSEL)
                midi_hint = (uint8_t)(ti + 1u);
            midi_seen |= (uint8_t)(1u << ti);
            c->targets |= (uint8_t)(1u << ti);
            v = duell_xfade_vel(mask, ti, vel);
            midi_play(t, ch, note, v);
            midi_notes[ch][note] |= (uint16_t)(1u << ti);
            midi_owners[ti]++;
            c->owned[ti]++;
        }
    } else if (owned) {
        uint32_t rel = 0;
        for (ti = 0; ti < NTRK; ti++) {
            if (!((owned >> ti) & 1u))
                continue;
            if (c->pedal && !drum_track(&trk[ti]))
                midi_notes[ch][note] |= (uint16_t)(1u << (8u + ti));
            else
                rel |= 1u << ti;
        }
        if (rel)
            midi_release_mask(ch, note, rel);
    }
#else
    uint32_t id = midi_notes[ch][note] & 0x7Fu;
    if (vel) {
        track_t *t = midi_track(ch);
        /* Repeated notes replace the previous press, including a pedal-held one. */
        if (id)
            midi_release(ch, note);
        midi_expression(t, c);
        if (t != TSEL)
            midi_hint = (uint8_t)(trk_index(t) + 1u);
        midi_seen |= (uint8_t)(1u << trk_index(t));   /* (1.5.5: only noted; the UI does the rest) */
        c->targets |= (uint8_t)(1u << trk_index(t));
        midi_play(t, ch, note, vel);
        midi_notes[ch][note] = (uint8_t)(trk_index(t) + 1u);
        midi_owners[trk_index(t)]++;
        c->owned[trk_index(t)]++;
    } else if (id) {
        if (c->pedal && !drum_track(&trk[id - 1u]))
            midi_notes[ch][note] |= MIDI_PEDAL_NOTE;
        else
            midi_release(ch, note);
    }
#endif
}

static void midi_pedal_up(uint32_t ch)
{
    uint32_t note;
    midi_channel(ch)->pedal = 0;
    for (note = 0; note < 128u; note++)
#if FELUCCA_UNLEASHED
        if (midi_notes[ch][note] & 0xFF00u)
            midi_release_mask(ch, note, midi_notes[ch][note] >> 8);
#else
        if (midi_notes[ch][note] & MIDI_PEDAL_NOTE)
            midi_release(ch, note);
#endif
}

static volatile uint8_t *const mpc_io;
#if FELUCCA_UNLEASHED
#define MIDI_PC_DEBOUNCE_MS 30u
typedef struct {
    uint8_t pending, prog, bank_msb, bank_lsb;
    uint32_t at_ms;
} midi_pc_deb_t;
static midi_pc_deb_t midi_pc_deb[NTRK];
static uint16_t midi_pc_bank[NTRK];
static uint16_t midi_last_nrpn_id, midi_last_nrpn_val;

static void midi_pc_debounce_poll(void)
{
    uint32_t i;
    if (!mpc_io)
        return;
    for (i = 0; i < NTRK; i++) {
        midi_pc_deb_t *d = &midi_pc_deb[i];
        if (d->pending && (uint32_t)(fm1_ms - d->at_ms) >= MIDI_PC_DEBOUNCE_MS) {
            d->pending = 0u;
            midi_pc_bank[i] = (uint16_t)(((uint32_t)d->bank_msb << 7) | d->bank_lsb);
            mpc_io[i] = (uint8_t)(0x80u | (d->prog & 127u));
        }
    }
}
#endif

/* Preset/project panic and CC120 must discard ownership so a later pedal-up
 * or note-off cannot release notes subsequently started on another patch. */
static void __attribute__((noinline)) midi_forget_track(uint32_t track)
{
    uint32_t ch, note;
    for (ch = 0; ch < 16u; ch++) {
        if (!(midi_ch[ch].targets & (1u << track)))
            continue;
        for (note = 0; note < 128u; note++)
#if FELUCCA_UNLEASHED
            midi_notes[ch][note] &= (uint16_t)~((1u << track) | (1u << (8u + track)));
#else
            if ((midi_notes[ch][note] & 0x7Fu) == track + 1u)
                midi_notes[ch][note] = 0;
#endif
        midi_ch[ch].targets &= (uint8_t)~(1u << track);
        midi_ch[ch].owned[track] = 0;
    }
    midi_owners[track] = 0;
    mchord_forget(track);
    midi_bend_q8[track] = midi_bend_target[track] = 0;
#if FELUCCA_UNLEASHED
    midi_pc_deb[track].pending = 0u;
#endif
}

static void midi_silence_track(uint32_t track)
{
    track_t *t = &trk[track];
    uint32_t i;
    trk_all_off(t);
    t->nheld = t->arp_phys = t->rh_n = 0;
    arp_forget(t);
    t->seq_n = t->seq_hold = t->slide_glide = 0;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active)
            voice_kill(&t->v[i]);             /* one-block fade, regardless of RELEASE */
    sl[track].rec = sl[track].loop = 0;       /* do not keep replaying captured sound */
    midi_forget_track(track);
}

static int midi_track_held(uint32_t track)
{
    uint32_t k;
    if (midi_owners[track])
        return 1;
    for (k = 0; k < 27u; k++)
#if FELUCCA_UNLEASHED
        if ((fm1_in.notes & (1u << k)) && ((kb_tmask[k] >> track) & 1u))
            return 1;
#else
        if ((fm1_in.notes & (1u << k)) && kb_trk[k] == track)
            return 1;
#endif
    return 0;
}

/* The standard CC map (#103): always on, these CCs only, on the track the channel plays (ROUT as notes). A CC
 * sets its parameter as a knob would, 0..127 over the parameter's range (64: the middle of a bipolar one), and
 * AUTOMATION records it as a knob move (motion_capture: the selected track, armed and playing). CC74 / CC71 are
 * the engine's own brightness / resonance (MIDI_CC_ENG); an engine without one ignores them. CC121 resets none
 * of them (RP-015: they are the sound's) */
#define MCC_CUT 0xFEu
#define MCC_RES 0xFFu
static const uint8_t MIDI_CC_MAP[][2] = {
    {5, P_GLIDE}, {7, P_LEVEL}, {10, P_PAN}, {71, MCC_RES}, {72, P_REL}, {73, P_ATK}, {74, MCC_CUT}, {75, P_DEC},
    {91, P_REV}, {93, P_CHOR}, {94, P_DLY},
};
/* per engine (ENGINES[] order): CC74's E index + 1 in the high nibble, CC71's in the low one, 0 = none */
static const uint8_t MIDI_CC_ENG[NENGINES] = {
    0x56, 0x00, 0x30, 0x80, 0x50, 0x07, 0x67, 0x00,   /* ANALOG CUT RES, -, PHASE DCW, LOFI TONE, SAMPLE CUT, VOICE Q,
                                                       * TRIO CUT RES, WHEEL - */
    0x80, 0x30, 0x30, 0x34, 0x30,                     /* GRAIN TONE, PHYS BRIT, DRUM TONE, NOISE FREQ RES, FM6 MLVL */
#if FELUCCA_SLICE
    0x80,                                             /* SLICE TONE */
#endif
#if FELUCCA_ADPCM
    0x00,                                             /* ADPCM - (no filter) */
#endif
#if FELUCCA_UNLEASHED
    0x56, 0x58, 0x78, 0x67, 0x60, 0x67, 0x78, 0x80,   /* VPS, STRINGS, WSEQ, CS80, DRONE, SUPER, TERRAIN, VECTOR */
    0x67, 0x56, 0x60, 0x56, 0x20, 0x12, 0x56, 0x50,   /* SID, PROPHET, PLAITS, JUNO, CZ, ACID, WAVE, STRETCH */
    0x57, 0x12, 0x56, 0x31,                           /* TONE, P5 REV4, ADDTV (CUT/RES), DRUM-X (TONE/MRPH) */
    0x34, 0x34, 0x34, 0x23, 0x73, 0x45,               /* PRISM, ELEM, RINGS, MACRO, BEADS (CUT/GRN), HEX (CUT/RES) */
    0x56, 0x56, 0x32,                                 /* SEM (CUT/RES), HADES (CUT/RES), ENSEMB (TONE/MORPH) */
    0x67, 0x56, 0x34, 0x12,                           /* RODEO (CUT/RES), MARE (CUT/RES), FMX (MOD/FB), HYBRID (CUT/RES) */
    0x56, 0x78, 0x67, 0x56, 0x52,                     /* P600, DWAVE, GRNSM, PHYS 2 (DAMP/TIMB), VOX PRO (FSHFT/VOWEL) */
    0x56, 0x52, 0x23, 0x56,                           /* SURGE (CUT/RES), VOX SING, HYPER8 (MORPH/MOD), VA PRO (CUT/RES) */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x45,   /* SEEDS..USER DSP (0), NOISE PRO (CUT/RES -> E4/E5) */
    0x32, 0x23, 0x67,                                 /* PULSAR (FORM/DUTY), SCANNED (STIF/DAMP), NEURAL (BRGT/WARM) */
    0x25, 0x25, 0x24,                                 /* MOSAIC (CENT/LEN), ATTRACTOR (CHAOS/DAMP), SPECTRA (FORM/SMEAR) */
    0x80, 0x67, 0x56,                                 /* TZFM-LPG (VACTROL), WIND-BOW (TONE/BODY), TEXTURA (BODY/RESO) */
    0x45, 0x35, 0x76, 0x35,                           /* BRASS-LIP (BELL/MUTE), SUBHARM (FRM1/2), GENDYN (CUT/PIT), CHEBYSHEV */
    0x34, 0x43, 0x67, 0x45,                           /* GLISSON, LPC-BEND (FORM/BEND), BYTEBEAT (FLT/LP), PHASE-VOC */
    0x23, 0x25, 0x23,                                 /* PLATE-2D (STF/DMP), WAVELET (TILT/DET), RAVE-AI (LATX/Y) */
    0x45, 0x00, 0x00, 0x56,                           /* TAPE-TRON (TONE/WOW), COLLIDE-NL, SWARM-3D, MODULAR-X (CUT/RES) */
    0x76, 0x16,                                       /* PIANO-PM (TONE/DAMP), ADDITIVE-64 (TILT/DECAY) */
    0x57, 0x54, 0x62, 0x72, 0x60, 0x70,               /* 91..96: WASSERSTEIN, PHISEM, ITER-MOD, QUANTUM, PORT-HAM, MORPHO-RD */
#endif
};
static volatile uint16_t cc_hit;
static void cc_hit_set(const track_t *t, uint32_t id) { cc_hit = (uint16_t)(((uint32_t)(t - trk) + 1u) << 12 | (id & 0xFFFu)); }
/* a CC sets parameter id of track t as a knob would: 0..127 over its range */
static void midi_cc_set(track_t *t, uint32_t id, uint32_t value)
{
    const param_desc_t *d = param_desc_of(eng_idx(t->eng_req), id);
    int32_t v = d->min + ((int32_t)value * (d->max - d->min) + 63) / 127;
    if (d->max <= d->min)
        return;
#if FELUCCA_UNLEASHED
    {
        int32_t v_raw = v;
        v = param_takeover_abs(t, id, v);
#if !defined(__PI32V2__)
        if (v == v_raw) {
            float vf = (float)d->min + ((float)(value & 127u) * (1.0f / 127.0f)) * (float)(d->max - d->min);
            int16_t prev_p = t->p[id];
            ul_pf_set(t, id, vf, d->min, d->max);
            if (prev_p == t->p[id])
                return;
            (void)motion_capture(t, id, t->p[id]);
            cc_hit_set(t, id);
            return;
        }
#else
        (void)v_raw;
#endif
    }
#endif
    if (t->p[id] == v)
        return;
    t->p[id] = (int16_t)v;
    (void)motion_capture(t, id, (int16_t)v);
    cc_hit_set(t, id);
}
/* MIDI LEARN (1.5, Discussion #170): up to ML_N CCs, each set to one parameter of one track, whatever channel it
 * comes on (a channel ROUT ignores stays ignored) and whichever track that channel plays. Kept with the settings in
 * the 32 bytes of favorites.factory[14] (no engine 14: favorites.c; all 0 in every older setting = nothing learned),
 * an entry two bytes, as a 16-bit value LSB first: bits 0..6 the CC, 7..8 the track, 9..15 the parameter's code, 0 =
 * an empty entry: a common parameter its P_* id + 1 (1 .. ML_E0 - 1: their ids never move, new ones go before P_E0),
 * an engine parameter ML_E0 + k for P_E0 + k (P_E0 moves when common ones are added). A learned CC no longer reaches
 * the standard map (#103) on any channel: the controller is the user's now. The CCs with a meaning of their own
 * (midi_control's cases, CC0 / 32 bank select, CC11 EXPR, CC96 / 97 data increment, CC120..127) are never learned. The UI
 * (midi_learn.c) writes the entries with the interrupts off; ml_arm / ml_heard hand a CC heard while learning to it */
#define ML_N 16u
#define ML_E0 120u
typedef char ml_ids_fit[P_E0 < ML_E0 && P_COUNT - P_E0 == 8 ? 1 : -1];
static uint8_t *const ml_tab;               /* favorites.factory[14] (midi_learn.c: a build without the UI, none) */
static volatile uint8_t *const ml_io;       /* ui.ml.io (midi_learn.c; not globals here: the ISR's data keeps its layout) */
#define ml_arm (ml_io[0])                   /* the UI waits for a CC (MIDI LEARN with a parameter picked) */
#define ml_heard (ml_io[1])                 /* .. the CC that came meanwhile, + 1 (0 none) */
static uint32_t ml_id(uint32_t code)        /* an entry's code -> P_* id, P_COUNT: none this firmware knows */
{
    return code >= ML_E0 ? P_E0 + code - ML_E0 : code && code <= P_E0 ? code - 1u : P_COUNT;
}
static int ml_free_cc(uint32_t cc)          /* (CC1 6 38 64 89 90 98..101 120..127: midi_control's own) */
{
    return cc && cc < 120u && cc != 1u && cc != 6u && cc != 11u && cc != 32u && cc != 38u && cc != 64u &&
           cc != 89u && cc != 90u && (cc < 96u || cc > 101u);
}
/* 1: cc is learned (set here) or taken by MIDI LEARN waiting for one */
static int __attribute__((noinline)) midi_learned(uint32_t cc, uint32_t value)
{
    uint32_t i, e, id, hit = 0;
    if (!ml_tab || !ml_free_cc(cc))
        return 0;
    if (ml_arm) {
        if (!ml_heard)
            ml_heard = (uint8_t)(cc + 1u);
        return 1;
    }
    for (i = 0; i < ML_N; i++) {
        e = ml_tab[2u * i] | (uint32_t)ml_tab[2u * i + 1u] << 8;
        if ((e >> 9) && (e & 127u) == cc) {
            if ((id = ml_id(e >> 9)) < P_COUNT)
                midi_cc_set(&trk[(e >> 7) & 3u], id, value);
            hit = 1;
        }
    }
    return hit;
}

#if FELUCCA_UNLEASHED
/* Every Prophet-600 control on a CC (GliGli map + LFO dests / VINTAGE); CC16..19 yield to MIDI KNOBS when ON. */
static const uint8_t P6_CC_KNOB[][2] = {
    {16, P_E0 + 1u}, {18, P6_APW}, {19, P_E0 + 3u}, {20, P_E0 + 6u}, {21, P6_BPW}, {22, P6_BFIN},
    {23, P_E0 + 4u}, {24, P_E0 + 5u}, {25, P_E0 + 7u}, {26, P6_FREL}, {27, P6_FSUS}, {28, P6_FDEC},
    {29, P6_FATK}, {30, P_REL}, {31, P_SUS}, {32, P_DEC}, {33, P_ATK}, {34, P6_PMENV}, {35, P6_PMB}, {36, P_LRATE},
    {44, P_DETUNE}, {116, P6_VINT},
};
static void p6_cc_put(track_t *t, uint32_t id, int32_t v)
{
    v = param_takeover_abs(t, id, v);
    if (t->p[id] == v)
        return;
    t->p[id] = (int16_t)v;
    (void)motion_capture(t, id, (int16_t)v);
    cc_hit_set(t, id);
}
static int p6_cc(track_t *t, uint32_t cc, uint32_t value)
{
    uint32_t i, on = value >= 64u;
    int16_t *p = t->p;
    if (eng_idx(t->eng_req) != ENGI_P600)
        return 0;
    for (i = 0; i < NELEM(P6_CC_KNOB); i++)
        if (P6_CC_KNOB[i][0] == cc) {
            const param_desc_t *d = track_desc(t, P6_CC_KNOB[i][1]);
            p6_cc_put(t, P6_CC_KNOB[i][1], d->min + ((int32_t)value * (d->max - d->min) + 63) / 127);
            return 1;
        }
    switch (cc) {
    case 17: p6_cc_put(t, P_E0 + 6u, 127 - (int32_t)value); return 1;
    case 37: case 77: p6_cc_put(t, P_M4AMT, 63 - (int32_t)value * 63 / 127); return 1;
    case 40: p6_cc_put(t, P_M3AMT, (int32_t)value / 2); return 1;
    case 48: case 49: case 50: case 51: case 52: case 53: {
        uint32_t w = cc < 51u ? P_E0 + 0u : P_E0 + 2u, bit = 1u << ((cc - 48u) % 3u);
        p6_cc_put(t, w, (int32_t)(on ? (uint32_t)p[w] | bit : (uint32_t)p[w] & ~bit));
        return 1;
    }
    case 54: p6_cc_put(t, P6_SYNC, (int32_t)on); return 1;
    case 55: case 56: {
        uint32_t bit = cc == 55u ? 1u : 2u;
        p6_cc_put(t, P6_PMDST, (int32_t)(on ? (uint32_t)p[P6_PMDST] | bit : (uint32_t)p[P6_PMDST] & ~bit));
        return 1;
    }
    case 57: p6_cc_put(t, P_LWAVE, on ? 3 : 1); return 1;
    case 60: p6_cc_put(t, P6_KBD, value < 43u ? 0 : value < 86u ? 1 : 2); return 1;
    case 66: p6_cc_put(t, P_VOICE, on ? V_UNISON : V_POLY); return 1;
    case 113: p6_cc_put(t, P_LD_PIT, on ? 63 : 0); return 1;
    case 114: p6_cc_put(t, P_LD_SHP, on ? 63 : 0); return 1;
    case 115: p6_cc_put(t, P_LD_FLT, on ? 63 : 0); return 1;
    default: return 0;
    }
}
static uint8_t mknob_last[7] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static int midi_knob_cc(uint32_t cc, uint32_t value)
{
    uint32_t r = cc - 13u;                          /* CC16..19 -> r 3..6 = EN_K1..EN_K4 */
    int32_t d;
    if (ul_mknobs_off)
        return 0;
    if (cc >= 80u) {
        midi_cc_set(&trk[cc - 80u], P_LEVEL, value);
        return 1;
    }
    if (mknob_last[r] <= 127u) {
        d = (int32_t)value - mknob_last[r];
        if (r >= 3u && value == 127u && d > 0)
            d += 256;
        else if (r >= 3u && value == 0u && d < 0)
            d -= 256;
        d += panel_mknob[r];
        panel_mknob[r] = (int16_t)(d > 1000 ? 1000 : d < -1000 ? -1000 : d);
    }
    mknob_last[r] = (uint8_t)value;
    return 1;
}
static void __attribute__((noinline)) midi_cc_map_mask(uint32_t mask, uint32_t cc, uint32_t value)
{
    uint32_t i, ti, id0 = 0xFFFFu;
    int p6hit = 0;
    if (midi_learned(cc, value))                /* (a learned CC is the user's: not the map's) */
        return;
    for (ti = 0; ti < NTRK; ti++)
        if ((mask >> ti) & 1u)
            p6hit |= p6_cc(&trk[ti], cc, value);
    if (p6hit)
        return;
    for (i = 0; i < NELEM(MIDI_CC_MAP); i++)
        if (MIDI_CC_MAP[i][0] == cc)
            id0 = MIDI_CC_MAP[i][1];
    if (id0 == 0xFFFFu)
        return;
    for (ti = 0; ti < NTRK; ti++) {
        uint32_t id = id0, e;
        if (!((mask >> ti) & 1u))
            continue;
        if (id >= MCC_CUT) {
            e = MIDI_CC_ENG[eng_idx(trk[ti].eng_req)] >> (id == MCC_CUT ? 4 : 0) & 15u;
            if (!e)
                continue;
            id = P_E0 + e - 1u;
        }
        midi_cc_set(&trk[ti], id, value);
    }
}
#else
static void __attribute__((noinline)) midi_cc_map(track_t *t, uint32_t cc, uint32_t value)
{
    uint32_t i, id = 0xFFFFu, e;
    if (midi_learned(cc, value))                /* (a learned CC is the user's: not the map's) */
        return;
    for (i = 0; i < NELEM(MIDI_CC_MAP); i++)
        if (MIDI_CC_MAP[i][0] == cc)
            id = MIDI_CC_MAP[i][1];
    if (id >= MCC_CUT) {
        if (id == 0xFFFFu)
            return;
        e = MIDI_CC_ENG[eng_idx(t->eng_req)] >> (id == MCC_CUT ? 4 : 0) & 15u;
        if (!e)
            return;
        id = P_E0 + e - 1u;
    }
    midi_cc_set(t, id, value);
}
#endif

static void midi_nrpn_apply(uint32_t ch, uint32_t nrpn_id, uint32_t val14)
{
#if FELUCCA_UNLEASHED
    uint32_t mask = midi_targets(ch), ti, id = P_COUNT;
    midi_last_nrpn_id = (uint16_t)nrpn_id;
    midi_last_nrpn_val = (uint16_t)(val14 & 0x3FFFu);
    if (nrpn_id < P_COUNT)
        id = nrpn_id;
    else if ((nrpn_id >> 7) == 1u && (nrpn_id & 127u) < 8u)
        id = P_E0 + (nrpn_id & 7u);
    if (id >= P_COUNT)
        return;
    for (ti = 0; ti < NTRK; ti++) {
        track_t *t;
        const param_desc_t *d;
        int32_t v;
        if (!((mask >> ti) & 1u))
            continue;
        t = &trk[ti];
        d = track_desc(t, id);
        if (d->max <= d->min)
            continue;
        v = d->min + ((int32_t)(val14 & 0x3FFFu) * (d->max - d->min) + 8191) / 16383;
        {
            int32_t v_raw = v;
            v = param_takeover_abs(t, id, v);
#if !defined(__PI32V2__)
            if (v == v_raw) {
                float vf = (float)d->min + ((float)(val14 & 0x3FFFu) * (1.0f / 16383.0f)) * (float)(d->max - d->min);
                int16_t prev_p = t->p[id];
                ul_pf_set(t, id, vf, d->min, d->max);
                if (prev_p == t->p[id])
                    continue;
                (void)motion_capture(t, id, t->p[id]);
                cc_hit_set(t, id);
                continue;
            }
#else
            (void)v_raw;
#endif
        }
        if (t->p[id] == v)
            continue;
        t->p[id] = (int16_t)v;
        (void)motion_capture(t, id, (int16_t)v);
        cc_hit_set(t, id);
    }
#else
    (void)ch; (void)nrpn_id; (void)val14;
#endif
}

static void midi_control(uint32_t ch, uint32_t cc, uint32_t value)
{
    midi_channel_t *c = midi_channel(ch);
    uint32_t i, mask;
#if FELUCCA_UNLEASHED
    if (cc == 74u) {
        uint32_t m74 = midi_targets(ch), ti74, vi74;
        ul_mpe_ensure_defaults();
        ul_mpe_ch_cc74[ch & 15u] = (uint8_t)(value & 127u);
        for (ti74 = 0; ti74 < NTRK; ti74++) {
            if (!((m74 >> ti74) & 1u)) continue;
            for (vi74 = 0; vi74 < NVOICE; vi74++)
                if (trk[ti74].v[vi74].active && (ul_v_mch[ti74][vi74] == UL_MCH_NONE || ul_v_mch[ti74][vi74] == ch))
                    ul_v_cc74[ti74][vi74] = (uint8_t)(value & 127u);
        }
    }
    if ((cc - 16u < 4u || cc - 80u < 4u) && midi_knob_cc(cc, value))
        return;
    if (cc >= 56u && cc <= 63u) {
        int32_t mv = clamp(((int32_t)value - 64) * 100 / 63, -100, 100);
        uint32_t mask2 = midi_targets(ch), k;
        for (k = 0; k < NTRK; k++)
            if ((mask2 >> k) & 1u)
                ul_mac_v[k][cc - 56u] = (int8_t)mv;
        return;
    }
    if (cc >= 85u && cc <= 88u) {
        uint32_t mask2 = midi_targets(ch), k;
        for (k = 0; k < NTRK; k++) {
            if (!((mask2 >> k) & 1u)) continue;
            /* v5.26: Auto-install expressive non-destructive XYZ defaults if unmapped on first touch */
            if (cc != 88u && !ul_xyz_cfg[k].x_dst && !ul_xyz_cfg[k].y_dst && !ul_xyz_cfg[k].z_dst) {
                if ((trk[k].eng_req % NENGINES) == ENGI_PLATE_2D) {
                    ul_xyz_cfg[k].x_dst = SM_DST_E6; ul_xyz_cfg[k].x_amt = 78; /* PICKUP */
                    ul_xyz_cfg[k].y_dst = SM_DST_E5; ul_xyz_cfg[k].y_amt = 82; /* INHARMON */
                    ul_xyz_cfg[k].z_dst = SM_DST_REV; ul_xyz_cfg[k].z_amt = 65; /* REVERB */
                } else {
                    ul_xyz_cfg[k].x_dst = SM_DST_SHP; ul_xyz_cfg[k].x_amt = 64; /* SHAPE */
                    ul_xyz_cfg[k].y_dst = SM_DST_CUT; ul_xyz_cfg[k].y_amt = 70; /* CUTOFF */
                    ul_xyz_cfg[k].z_dst = SM_DST_REV; ul_xyz_cfg[k].z_amt = 55; /* REVERB */
                }
                ul_smat_refresh_flags(k);
            }
            if (cc == 85u)      ul_xyz_cfg[k].x_off = (int8_t)clamp((int32_t)value - 64, -64, 63);
            else if (cc == 86u) ul_xyz_cfg[k].y_off = (int8_t)clamp((int32_t)value - 64, -64, 63);
            else if (cc == 87u) ul_xyz_cfg[k].z     = (uint8_t)(value & 127u);
            else                ul_xyz_cfg[k].hold  = (uint8_t)(value >= 64u ? 1u : 0u);
        }
        return;
    }
    if (cc == 89u || cc == 90u) {                  /* Launchkey MK4 v2.0 Arp parity: CC89 ROAM, CC90 8-Snapshot recall/save */
        uint32_t mask2 = midi_targets(ch), k;
        for (k = 0; k < NTRK; k++) {
            if (!((mask2 >> k) & 1u)) continue;
            if (cc == 89u)
                ul_arp_cfg[k].roam = (uint8_t)clamp(((int32_t)value * 100 + 63) / 127, 0, 100);
            else if (value >= 64u)
                ul_arp_snap_save(k, value & 7u);
            else
                (void)ul_arp_snap_recall(k, value & 7u);
        }
        return;
    }
#endif
    switch (cc) {
    case 0:                                        /* Bank Select MSB */
        c->bank_msb = (uint8_t)(value & 127u);
        break;
    case 32: {                                     /* Bank Select LSB (yields to P600 CC32 Decay when P600 is active) */
#if FELUCCA_UNLEASHED
        uint32_t m32 = midi_targets(ch), k32;
        int p6_used = 0;
        for (k32 = 0; k32 < NTRK; k32++)
            if (((m32 >> k32) & 1u) && eng_idx(trk[k32].eng_req) == ENGI_P600)
                p6_used |= p6_cc(&trk[k32], cc, value);
        if (!p6_used)
            c->bank_lsb = (uint8_t)(value & 127u);
#else
        c->bank_lsb = (uint8_t)(value & 127u);
#endif
        break;
    }
    case 1:
        c->wheel = (uint8_t)value;
        break;
    case 120:                                      /* All Sound Off: ignores the pedal */
        mask = midi_targets(ch);
        for (i = 0; i < NTRK; i++)
            if (mask & (1u << i))
                midi_silence_track(i);
        break;
    case 123:                                      /* All Notes Off: normal releases, honours pedal */
        mask = midi_targets(ch);
        for (i = 0; i < 128u; i++)
            if (midi_notes[ch][i])
                midi_note_event(ch, i, 0);
        for (i = 0; i < NTRK; i++)
            if ((mask & (1u << i)) && !midi_track_held(i)) {
                trk_all_off(&trk[i]);
                trk[i].nheld = trk[i].arp_phys = trk[i].rh_n = 0;
                arp_forget(&trk[i]);
            }
        break;
    case 121:                                      /* Reset All Controllers, keep bend sensitivity */
        c->bend = 0;
        c->wheel = 0;
        c->rpn_msb = c->rpn_lsb = 127;
        c->nrpn_msb = c->nrpn_lsb = 127;
        c->nrpn_data_msb = c->nrpn_data_lsb = 0;
        c->param_mode = 0;
#if FELUCCA_UNLEASHED
        ul_mpe_ensure_defaults();
        ul_mpe_ch_bend[ch & 15u] = 0;
        ul_mpe_ch_at[ch & 15u] = 0u;
        ul_mpe_ch_cc74[ch & 15u] = 64u;
#endif
        midi_expression_channel(ch);
        midi_pedal_up(ch);
        break;
    case 64:
        if (value >= 64u)
            c->pedal = 1;
        else
            midi_pedal_up(ch);
        break;
    case 101:
        c->rpn_msb = (uint8_t)value;
        c->param_mode = 1u;
        break;
    case 100:
        c->rpn_lsb = (uint8_t)value;
        c->param_mode = 1u;
        break;
    case 99:                                       /* NRPN MSB: cleanly decoupled from RPN (cancels active RPN) */
        c->nrpn_msb = (uint8_t)value;
        c->rpn_msb = c->rpn_lsb = 127;
        c->param_mode = 2u;
        break;
    case 98:                                       /* NRPN LSB: cleanly decoupled from RPN (cancels active RPN) */
        c->nrpn_lsb = (uint8_t)value;
        c->rpn_msb = c->rpn_lsb = 127;
        c->param_mode = 2u;
        break;
    case 6: case 38:
        if (c->param_mode == 2u) {
            if (c->nrpn_msb != 127u || c->nrpn_lsb != 127u) {
                uint32_t nrpn_id, val14;
                if (cc == 6u) {
                    c->nrpn_data_msb = (uint8_t)(value & 127u);
                    c->nrpn_data_lsb = 0u;
                } else {
                    c->nrpn_data_lsb = (uint8_t)(value & 127u);
                }
                nrpn_id = ((uint32_t)c->nrpn_msb << 7) | c->nrpn_lsb;
                val14 = ((uint32_t)c->nrpn_data_msb << 7) | c->nrpn_data_lsb;
                midi_nrpn_apply(ch, nrpn_id, val14);
            }
        } else if (!c->rpn_msb && !c->rpn_lsb) {   /* RPN 0: +/-0..24 semitones (or 0..96 MPE), 0..99 cents */
            if (cc == 6u) {
#if FELUCCA_UNLEASHED
                if (song.g[G_ROUTE] == ROUTE_MPE) {
                    uint8_t sm = (uint8_t)(value > 96u ? 96u : value);
                    ul_mpe_ensure_defaults();
                    ul_mpe_ch_semi[ch & 15u] = sm;
                    if (ch == 0u) {
                        uint32_t k;
                        ul_mpe_cfg.bend_semi = sm;
                        for (k = 1u; k < 16u; k++) ul_mpe_ch_semi[k] = sm;
                    }
                    c->semis = (uint8_t)(sm > 24u ? 24u : sm);
                } else
#endif
                c->semis = (uint8_t)(value > 24u ? 24u : value);
            } else
                c->cents = (uint8_t)(value > 99u ? 99u : value);
            midi_expression_channel(ch);
        }
        break;
    default:
#if FELUCCA_UNLEASHED
        midi_cc_map_mask(midi_mask(ch, -1), cc, value);
#else
        midi_cc_map(midi_track(ch), cc, value);
#endif
        break;
    }
}

/* ROUT CH1-4 listens to channels 1..4 only (1.2: CH5-8, CH9-12, CH13-16 to their four). A switch to a block from
 * SEL or another block (events_block, before the queue) lets go of what the other channels hold: their notes
 * released (also pedal-held ones), their pedal, bend, wheel and RPN selection reset, so no note can hang on a
 * channel that is no longer heard. Each part's bend then follows its own channel of the block. */
static void __attribute__((noinline)) midi_route_block(void)
{
    uint32_t ch, note;
    for (ch = 0; ch < 16u; ch++) {
        midi_channel_t *c = midi_channel(ch);
#if FELUCCA_UNLEASHED
        uint32_t m = midi_mask(ch, -1), ti;
        if (m) {
            for (ti = 0; ti < NPART; ti++)
                if (m & (1u << ti))
                    midi_expression(&trk[ti], c);
            continue;
        }
#else
        if (midi_in_block(ch)) {
            midi_expression(midi_track(ch), c);
            continue;
        }
#endif
        for (note = 0; note < 128u; note++)
            if (midi_notes[ch][note])
                midi_release(ch, note);
        c->pedal = c->wheel = 0;
        c->bend = 0;
        c->rpn_msb = c->rpn_lsb = 127;
        c->nrpn_msb = c->nrpn_lsb = 127;
        c->nrpn_data_msb = c->nrpn_data_lsb = 0;
        c->param_mode = 0;
        c->bank_msb = c->bank_lsb = 0;
    }
}

/* Program Change (1.5.1, #179 by renebohne): the track the channel plays (ROUT as for notes) takes program d1. Only
 * noted here, 0x80 | d1 per track (a later one before the main loop wins): a sound load is the main loop's work
 * (undo, motion, FM6's patch), never the audio ISR's. ui.mpc (ui.c; a build without the UI: none) */

/* Keep the occasional controller/panic dispatch outside the hot rendering loop. Channel voice messages only
 * (realtime and clock are handled in events_block, SysEx never reaches here). With ROUT CH1-4 channels
 * 5..16 are ignored entirely (with CH5-8 .. CH13-16 every channel outside the block): notes, bend, CCs (CC1/11/64, RPN, and the CC120/121/123 panic and reset),
 * channel aftertouch, Program Change, so they stay free for other instruments. */
static void __attribute__((noinline)) midi_event(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2)
{
#if FELUCCA_UNLEASHED
    midi_pc_debounce_poll();
    if (st == 0x90u && d2)
        duell_duck_midi(ch, d1);
#endif
#if FELUCCA_UNLEASHED
    if (song.g[G_ROUTE] != 1 && song.g[G_ROUTE] != ROUTE_MPE && !midi_in_block(ch))
        return;
#else
    if (song.g[G_ROUTE] != 1 && !midi_in_block(ch))
        return;
#endif
#if FELUCCA_UNLEASHED && defined(FL_USERDSP_WASM) && FL_USERDSP_WASM
    udsp_in_midi_event = 1u;
    {
        uint32_t m_ud = (song.g[G_ROUTE] == ROUTE_MPE) ? (1u << (song.sel % NPART)) : midi_targets(ch);
        uint32_t ti_ud;
        uint8_t raw_st = (uint8_t)((st & 0xF0u) | (ch & 0x0Fu));
        for (ti_ud = 0u; ti_ud < NPART; ti_ud++) {
            if (((m_ud >> ti_ud) & 1u) &&
                eng_idx(trk[ti_ud].eng_req) == ENGI_USERDSP &&
                fl_userdsp_wasm_is_loaded(ti_ud)) {
                fl_userdsp_wasm_push_midi(ti_ud, raw_st, (uint8_t)d1, (uint8_t)d2);
            }
        }
    }
#endif
    if (st == 0x90u || st == 0x80u)
        midi_note_event(ch, d1, st == 0x90u ? d2 : 0);
    else if (st == 0xE0u) {
        midi_channel(ch)->bend = (int16_t)((int32_t)(d1 | (d2 << 7)) - 8192);
#if FELUCCA_UNLEASHED
        ul_mpe_ensure_defaults();
        ul_mpe_ch_bend[ch & 15u] = midi_channel(ch)->bend;
#endif
        midi_expression_channel(ch);
    } else if (st == 0xB0u) {
#if FELUCCA_UNLEASHED
        uint32_t i, m = midi_targets(ch);
        for (i = 0; i < NPART; i++)
            if (m & (1u << i))
                mod_midi(&trk[i], st, d1, d2);
#else
        mod_midi(midi_track(ch), st, d1, d2);
#endif
        midi_control(ch, d1, d2);
#if FELUCCA_UNLEASHED
    } else if (st == 0xA0u) {                       /* Polyphonic Aftertouch -> per-voice ul_v_poly_at */
        uint32_t ti, vi, m = midi_targets(ch);
        for (ti = 0; ti < NTRK; ti++) {
            if (!((m >> ti) & 1u)) continue;
            for (vi = 0; vi < NVOICE; vi++)
                if (trk[ti].v[vi].active && trk[ti].v[vi].note == d1 &&
                    (ul_v_mch[ti][vi] == UL_MCH_NONE || ul_v_mch[ti][vi] == ch))
                    ul_v_poly_at[ti][vi] = (uint8_t)(d2 & 127u);
        }
#endif
    } else if (st == 0xD0u) {
#if FELUCCA_UNLEASHED
        uint32_t i, m = midi_targets(ch);
        ul_mpe_ensure_defaults();
        ul_mpe_ch_at[ch & 15u] = (uint8_t)(d1 & 127u);
        if (song.g[G_ROUTE] == ROUTE_MPE) {
            uint32_t vi;
            for (i = 0; i < NTRK; i++) {
                if (!((m >> i) & 1u)) continue;
                for (vi = 0; vi < NVOICE; vi++)
                    if (trk[i].v[vi].active && ul_v_mch[i][vi] == ch)
                        ul_v_poly_at[i][vi] = (uint8_t)(d1 & 127u);
            }
        }
        for (i = 0; i < NPART; i++)
            if (m & (1u << i))
                mod_midi(&trk[i], st, d1, d2);
#else
        mod_midi(midi_track(ch), st, d1, d2);
#endif
    } else if (st == 0xC0u && mpc_io) {              /* Program Change: debounced 30 ms before committing mpc_io */
#if FELUCCA_UNLEASHED
        uint32_t i, m = midi_mask(ch, -1);
        midi_channel_t *mc = midi_channel(ch);
        for (i = 0; i < NPART; i++)
            if (m & (1u << i)) {
                midi_pc_deb[i].prog = (uint8_t)(d1 & 127u);
                midi_pc_deb[i].bank_msb = mc->bank_msb;
                midi_pc_deb[i].bank_lsb = mc->bank_lsb;
                midi_pc_deb[i].at_ms = fm1_ms;
                midi_pc_deb[i].pending = 1u;
                ul_midi_pc_tick_fn = midi_pc_debounce_poll;
            }
#else
        mpc_io[trk_index(midi_track(ch))] = (uint8_t)(0x80u | d1);
#endif
    }
#if FELUCCA_UNLEASHED && defined(FL_USERDSP_WASM) && FL_USERDSP_WASM
    udsp_in_midi_event = 0u;
#endif
}
