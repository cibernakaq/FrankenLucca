/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca quick layers: while a page button is held, the keys and KNOB 1..4
 * are its shortcuts and its map shows over the page. One table (LAYERS) drives the gesture, the keys, the knobs,
 * the LEDs and the overlay:
 *   FX   HOLD  the performance effects (perform.c) and the track mutes while held; KNOB 1..4 its macros. The white
 *              keys' effects are the user's (1.2): a white key held in the layer (FX held or locked) + PRESETS turned
 *              steps that key through NONE and the effects (it holds the new one at once), EDIT puts the key's default
 *              back; kept with the settings (fx_keys) when the layer closes
 *   GLO  SET   black keys 1..4 (F#3 G#3 A#3 C#4) T1..T4 MUTE (latched; lit = sounding), F3..B3 SOLO T1..T4 while
 *              held (HOLD cells, a corner triangle), C4 UNMUTE ALL, D4 MIDI LEARN on / off (1.5, midi_learn.c), E4 FILL
 *              while held (1.5.5, #209: the steps' FILL / !FILL conditions, seq.c seq_fill; HOLD), F4 TAP
 *              tempo; KNOB 1..4 T1..T4 LEVEL;
 *              GLO + PLAY: from the top without stopping
 *   SCL  SET   any key: its note name is ROOT; KNOB 1..4 ROOT SCL CHRD VOIC (LY_SCL: the SCL page's first two,
 *              the CHORD page's two; QNT TRN stay on SCL); the LEDs show the root lit and the scale's notes breathing
 *   EDIT SET   the white keys from F3: the engines in PRESETS order (one key each, the first LY_ENG_KEYS (13) one can
 *              pick: engines.c eng_vis; ADPCM, last, only with PRESETS' ENG knob), the next white key INIT (LY_INIT: E5),
 *              the next CLEAN INIT (LY_CLEAN: F5, 1.5.5)
 *              (the dialog); KNOB 1 ENG, 2 No. (the engine's sounds), 3 FAV. Sound loads as on PRESETS: the steps
 *              stay, SAVE held undoes, the editor gets RELOAD; they apply while playing too. 1.4.1: the black keys
 *              the selected track's engine's quick actions (EQA below: DRUM 1..8 its lanes' MUTE; other engines
 *              none yet, the keys dark)
 *   SEQ  SET   (1.2, on every page; up to 1.1.5 SEQ held opened SONG) TOOLS: the white keys from F3 the sequence tools
 *              (ui_tools.c: CLEAR, REVERSE, SHIFT < >, RANDOM, COOK, 1.5.5 EUCLID (F4) DOUBLE HALF (D5 E5); on a DRUM track BEAT and the
 *              lane's CLEAR REVERSE FILL RANDOM), black keys 1..8 the lane (DRUM); KNOB 1..4 LEN DIV SWING GATE (the
 *              PATTERN page's up to 1.1.5: the page is gone, they are here; EUCLID open: HITS STEPS ROT, OCT+ applies,
 *              OCT- cancels). Each action one undo (SAVE held), OCT- the track as the layer opened (tl_open)
 *   REC  SET   (1.1.5, on every page; REC's tap still arms / disarms) the white keys from F3: CLEAR (the selected
 *              track's steps and automation, no dialog: one undo, SAVE held), CLICK (OFF REC ON), COUNT-IN (OFF 1 BAR
 *              2 BARS), CLICK LEVEL (LOW MID HIGH), each press the next value; KNOB 1..3 the same three. The settings
 *              are MENU > AUDIO's (ui.c rp_get / rp_put: one store), saved when the layer closes; OCT- puts back the
 *              settings and the track as the layer opened (tl_open). Replaces the old REC held on SEQ (Discussion #91:
 *              the CLEAR Tn SEQUENCE? dialog and its "HOLD: CLEAR" hint)
 * The gesture: let go before HOLD (the menu: 0.3 .. 0.6 s) with nothing else touched: a tap, the button's page.
 * Held past HOLD alone: the map (a peek), letting go does nothing. A key, a knob or a button meanwhile: a combo,
 * the map at once, no tap. Keys pressed with the button down are the layer's (seq.c keyboard_block): silent, no
 * MIDI, never recorded; keys held before stay notes. Only one layer at a time: a second layer button is ignored.
 * PLAY and REC work in every layer (GLO held + PLAY: RESTART; GLO's lock: PLAY as always, #183); SAVE, HOME, SEQ and
 * the other page buttons are swallowed. In SET layers OCT± do not shift the octave: OCT- (on release, not with OCT+)
 * puts back what the layer changed since it opened. A HOLD key's effect lasts until the key is let go, the map with
 * it. No layer in the menu, a dialog, NAME or the UPDATE MODE countdown. After a tap, until the layer has been opened
 * once: "HOLD [GLO] QUICK" (the seen bits are kept with the settings, favorites.c spare byte).
 * The lock (Discussion #83): a double tap (the second press within LY_DTAP_MS of the first tap, both let go before
 * HOLD, nothing else touched) opens the map and keeps it open with no button held (ui.lock): ly_down() counts the lock
 * as the button held, so the keys (seq.c keyboard_block: kb_lock), KNOB 1..4, OCT- act exactly as held (PLAY starts
 * and stops: GLO's RESTART needs GLO held, layer_play). A tap of its button closes it (the press hands it back to the
 * button: held on, a peek; let go, closed; never a tap), so do another page button, HOME, SAVE, SEQ (each then acts as
 * always), the menu, a dialog, NAME. The first tap is not deferred (a single tap opens its page at once, no lag): it
 * opens the page and remembers the page it left (lys.nv); the second tap locks the layer over that page, put back, so
 * a double tap leaves the page as it was. A first tap that acted instead of opening a page (EDIT on STEP: clear the
 * step; on USER / PROJECT: rename) arms no double tap: two quick taps there still act twice. */
#include "ui_tools.c"                                   /* SEQ TOOLS' actions */
enum { LK_HOLD, LK_SET };
typedef struct {
    uint8_t btn, kind, fam;            /* the button, HOLD / SET, the family whose first page KNOB 1..4 edit */
    const char *head;                  /* (FAM_HOME: the layer's own knobs) the header over the map */
    khint_t foot[3];                   /* the footer's key hints (a third with no word: none) */
} layer_t;
static const layer_t LAYERS[LAYER_N] = {
    {0, 0, 0, "", {{0, 0}, {0, 0}, {0, 0}}},
    {B_FX, LK_HOLD, FAM_HOME, "[FX] HOLD", {{KC_KEYS, "EFFECTS"}, {KC_K14, "MACROS"}, {0, 0}}},   /* (LET GO: the header's HOLD) */
    {B_GLO, LK_SET, FAM_HOME, "[GLO] SET", {{KC_PLAY, "RESTART"}, {KC_OCTDN, "UNDO"}, {KC_GLO, "DONE"}}},
    {B_SCL, LK_SET, FAM_SCL, "[SCL] SET", {{KC_KEYS, "ROOT"}, {KC_OCTDN, "UNDO"}, {KC_SCL, "DONE"}}},
    {B_EDIT, LK_SET, FAM_HOME, "[EDIT] SET", {{KC_KEYS, "ENGINE"}, {KC_OCTDN, "UNDO"}, {KC_EDIT, "DONE"}}},
#if FELUCCA_UNLEASHED
    {B_SEQ, LK_SET, FAM_SEQ, "[SEQ] TOOLS", {{KC_K14, "KNOBS"}, {KC_OCTUP, "EXEC"}, {KC_OCTDN, "UNDO"}}},
    {B_REC, LK_SET, FAM_HOME, "[REC] SETUP", {{KC_K14, "METRONOME"}, {KC_OCTDN, "UNDO"}, {KC_REC, "DONE"}}},
#else
    {B_SEQ, LK_SET, FAM_SEQ, "[SEQ] TOOLS", {{KC_K14, "ACTION"}, {KC_OCTUP, "EXEC"}, {KC_OCTDN, "UNDO"}}},
    {B_REC, LK_SET, FAM_HOME, "[REC] SET", {{KC_K14, "ACTION"}, {KC_OCTUP, "EXEC"}, {KC_OCTDN, "UNDO"}}},
#endif
};
static const uint8_t LY_KC[LAYER_N] = {0, KC_FX, KC_GLO, KC_SCL, KC_EDIT, KC_SEQ, KC_REC};
/* SCL's knobs: the key and its chord (cur_page() while the layer edits or draws them: page_over) */
static const page_t LY_SCL = {"SCL", FAM_SCL, SC_TRACK, GR_SCALE, {P_ROOT, P_SCALE, P_CHRD, P_VOIC}};
/* SEQ TOOLS' knobs: LEN DIV SWING GATE (the length the tools work in; up to 1.1.5 the PATTERN page's) */
static const page_t LY_SEQ = {"PATTERN", FAM_SEQ, SC_TRACK, GR_STEPS, {P_SLEN, P_SDIV, P_SSWING, P_SGATE}};
static const page_t *ly_page(uint32_t l) { return l == LAYER_SCL ? &LY_SCL : l == LAYER_SEQ ? &LY_SEQ : 0; }
#define LY_OPEN 2u                     /* ui.ly_t0: the map opened (no tap any more) */
#define LY_COMBO 4u                    /* .. by a combo */
#define LY_DEAD 8u                     /* .. pressed where there is no layer: does nothing */
#if FELUCCA_UNLEASHED
#define LY_ENG_KEYS 14u                                 /* EDIT: active family engines on white keys (F3..), */
#else
#define LY_ENG_KEYS ((uint32_t)(NENG_SHOWN < 13u ? NENG_SHOWN : 13u))   /* EDIT: white keys keep the 13 classic engines
                                        * from F3, INIT on E5, CLEAN INIT on F5; extra engines picked with ENG knob */
#endif
#define LY_INIT LY_ENG_KEYS            /* .. INIT, the white key after them */
#define LY_CLEAN (LY_INIT + 1u)         /* .. and CLEAN INIT's, the next (1.5.5, #190: F5) */
typedef char ly_init_fits[LY_CLEAN < 16u ? 1 : -1];   /* (a white key: F3 .. G5) */

#if FELUCCA_UNLEASHED
static uint32_t ul_edit_fam_idx(void) { return ui.edit_fam % UL_EFAM_N; }
static uint32_t ul_edit_fam_start(uint32_t f) { return UL_ENG_FAM[f % UL_EFAM_N].start; }
static uint32_t ul_edit_fam_count(uint32_t f) { return UL_ENG_FAM[f % UL_EFAM_N].count; }
static uint32_t ul_edit_init_key(uint32_t f) { uint32_t c = ul_edit_fam_count(f); return c <= 14u ? 14u : c; }
static uint32_t ul_edit_clean_key(uint32_t f) { uint32_t c = ul_edit_fam_count(f); return c <= 14u ? 15u : 16u; }
#endif
#define layer_seen (favorites.factory[15][31])   /* bit l: layer l opened once (a byte no engine uses) */
static const khint_t FX_LATCH_FOOT[3] = {{KC_KEYS, "ON / OFF"}, {KC_K14, "MACROS"}, {KC_OCTDN, "ALL OFF"}};
static const khint_t FX_KEY_FOOT[3] = {{KC_PRESETS, "ASSIGN"}, {KC_EDIT, "DEFAULT"}, {KC_K14, "MACROS"}};   /* (a key held) */
static const khint_t GLO_LOCK_FOOT[3] = {{KC_OCTDN, "UNDO"}, {KC_GLO, "DONE"}, {0, 0}};   /* (locked: PLAY plays, #183) */
static const khint_t EU_FOOT[3] = {{KC_OCTUP, "APPLY"}, {KC_OCTDN, "CANCEL"}, {0, 0}};   /* (SEQ TOOLS' EUCLID open) */
/* the FX layer's key map (perform.c perf_map_of / perf_map_put: 16 x 5 bits; all 0, every older setting: the default
 * map) in 10 bytes no engine uses, kept with the settings */
#define fx_keys (&favorites.factory[15][14])

static struct {
    uint8_t l, trk, loaded, oct;       /* SET: the layer and the track of the snapshot; EDIT: a sound loaded since
                                        * it opened (SEQ: a tool used); OCT- / OCT+ pressed in a SET layer (bits) */
    uint8_t cook;                      /* SEQ: COOK pressed since it opened */
    uint8_t rp_dirty;                  /* REC: a setting changed (settings_save when the layer lets go); FX: the key map */
    uint8_t fxk;                       /* FX: the white key pressed last in the layer (+ 1; 0 none): PRESETS assigns it */
    uint8_t mute[NPART];               /* EDIT: the DRUM lanes' mutes when it opened (eng_drum.c drum_mute; OCT-) */
    uint32_t eqh;                      /* EDIT: the keys (bits 0..26) of the HOLD quick actions held */
    int16_t v[9];                      /* the values when it opened: GLO mutes, levels, BPM; SCL ROOT..TRN, CHRD VOIC;
                                        * SEQ LEN DIV SWING GATE; REC the settings (ui_rec_prefs) */
    uint32_t solo;                     /* GLO: the keys held that solo */
    uint32_t fill;                     /* GLO: the keys held that FILL (E4; 1.5.5) */
    uint32_t tap[4];                   /* GLO TAP: the last taps (fm1_ms) */
    uint8_t ntap;
    uint8_t quiet;                     /* #39: a layer closed after it opened: KNOB 1..4 do nothing until quiet_t + */
    uint32_t quiet_t;                  /* LY_QUIET_MS (fm1_ms) */
    uint8_t dt_l, dt_hint, dtap;       /* #83: the layer of the last tap that opened a page (0 none), its hint said; the
                                        * press now armed is that tap's second (a double tap) */
    uint32_t dt_ms;                    /* .. when that tap was let go (fm1_ms) */
    struct { uint8_t home, page, act, seq, fam[FAM_COUNT], rec, step_rec, go; } nv;   /* .. the page it left (put back by the
                                        * lock); REC: the arming before its tap, the transport that tap started */
} lys;
#define LY_QUIET_MS 250u
#define LY_DTAP_MS 300u                /* #83: the second press of a double tap at most this long after the first tap */

static int layer_allowed(void) { return !ui.menu && !ui.confirm && !ui.uboot && !name_on(); }
static uint32_t ly_bit(uint32_t l) { return 1u << panel.btn[LAYERS[l].btn]; }
static uint32_t ly_down(uint32_t l) { return l && ((fm1_in.buttons & ly_bit(l)) != 0u || ui.lock == l); }   /* (locked: held) */
static uint32_t layer_bits(void)
{
    uint32_t l, m = 0;
    for (l = LAYER_FX; l < LAYER_N; l++)
        m |= ly_bit(l);                                 /* (1.2: every layer on every page, SEQ's too) */
    return m;
}
static uint32_t layer_btn(void) { return LAYERS[ui.layer % LAYER_N].btn; }
static const char *layer_head(void) { return ui.layer == LAYER_FX && perf_latch_on ? "[FX] LATCH" : LAYERS[ui.layer % LAYER_N].head; }
static uint32_t layer_open(void) { return ui.ly && (ui.ly_t0 & LY_OPEN) && ly_down(ui.ly) && layer_allowed() ? ui.ly : 0u; }
static int layer_set_open(void)                 /* (FX LATCH: FX is one too, OCT- turns all off) */
{
    return layer_open() && (LAYERS[layer_open()].kind == LK_SET || (layer_open() == LAYER_FX && perf_latch_on));
}
static uint32_t layer_held(void) { return ui.ly && ly_down(ui.ly) && layer_allowed(); }

/* each pass, before the keys: what the ISR (seq.c keyboard_block) gives to a layer. Armed: its button; none
 * armed: any layer button not already down (one pressed meanwhile is armed below; one held over from before
 * is ignored, its keys stay notes); armed but dead (pressed under a dialog, a menu or NAME that has closed
 * since): nothing, its keys stay notes and FX starts no effect with no map shown; FX's effects only with FX */
static void layer_masks(void)
{
    uint32_t allow = layer_bits();
#if FELUCCA_UNLEASHED
    /* v5.41: Never hijack the musical keyboard when holding REC or SEQ (100% screen/knobs/touch) */
    allow &= ~(ly_bit(LAYER_REC) | ly_bit(LAYER_SEQ));
#endif
    uint32_t m = !layer_allowed() || (ui.ly && (ui.ly_t0 & LY_DEAD)) ? 0u
               : ui.ly ? (ly_bit(ui.ly) & allow) : (allow & ~fm1_in.buttons);
    kb_mask = m;
    perf_mask = m & ly_bit(LAYER_FX);
    kb_lock = (uint8_t)(m && ui.lock ? 1u | (ui.lock == LAYER_FX ? 2u : 0u) : 0u);   /* (no button held: the ISR's) */
}

/* a layer button pressed (its edge) while none is armed: it is now, a dead one where no layer opens */
static void layer_arm(uint32_t pressed, uint32_t now)
{
    uint32_t l;
    if (ui.ly)
        return;
    for (l = LAYER_FX; l < LAYER_N; l++)
        if (pressed & ly_bit(l)) {
            ui.ly = (uint8_t)l;
            ui.ly_t0 = (now & ~15u) | 1u | (layer_allowed() ? 0u : LY_DEAD);
            lys.dtap = lys.dt_l == l && fm1_ms - lys.dt_ms <= LY_DTAP_MS;   /* (#83: the second tap of a double tap?) */
            lys.dt_l = 0;
            return;
        }
}

/* the armed layer lets go (its button up, or its lock closed): FX's macros snap back (FX LATCH: they stay); one that
 * opened, or a combo: KNOB 1..4 quiet for a while (#39: the knob still turning is not the page's) */
static uint8_t ly_seq_sel; /* v5.38: keyboard-free active tool selection in LAYER_SEQ */
static void layer_let_go(uint32_t quiet)
{
    if (eu.on)                                          /* (SEQ TOOLS: an open EUCLID is applied) */
        eu_close(&trk[lys.trk % NTRK], 1);
    if (ui.ly == LAYER_FX && !perf_latch_on)
        perf_k[0] = perf_k[1] = perf_k[2] = perf_k[3] = 0;
    if (lys.rp_dirty) {                                 /* REC: its settings kept, as MENU does when it closes (FX: the map) */
        lys.rp_dirty = 0;
        settings_save();                                /* (deferred while playing) */
    }
    if (quiet) {
        lys.quiet = 1;
        lys.quiet_t = fm1_ms;
    }
    ui.ly_t0 = 0;
    ui.ly = 0;
    ui.lock = 0;
}

/* #83, each pass before the layer's buttons are read: a locked layer closes. Its own button pressed: the lock goes,
 * the button held keeps it open (a peek: let go, it closes, no tap). Another button but PLAY, REC and OCT- / OCT+
 * (another page button, another layer's, HOME, SAVE, SEQ): closed now, and that button acts as always. Any other
 * button pressed between the taps of a double tap: no double tap */
static uint32_t fx_key_held(void);
static void layer_lock_input(uint32_t pressed)
{
    uint32_t keep = 1u << panel.btn[B_PLAY] | 1u << panel.btn[B_REC] | 1u << panel.btn[B_OCTDN] | 1u << panel.btn[B_OCTUP];
    if (ui.lock == LAYER_FX && fx_key_held())           /* (FX's lock, a key held: EDIT puts its default back) */
        keep |= 1u << panel.btn[B_EDIT];
    if (lys.dt_l && (pressed & ~ly_bit(lys.dt_l)))
        lys.dt_l = 0;
    if (!ui.lock)
        return;
    if (pressed & ly_bit(ui.lock))
        ui.lock = 0;
    else if (pressed & ~keep)
        layer_let_go(1);
}
static int layer_locked(void) { return ui.lock && ui.layer == ui.lock; }   /* (the map's header: the lock's mark) */

static void layer_opened(uint32_t l);
/* #83: the second tap of a double tap: the page the first one left comes back, and the layer locks open over it */
static void layer_lock(uint32_t l, uint32_t now)
{
    ui.home = lys.nv.home;
    ui.page = lys.nv.page;
    memcpy(ui.fam_last, lys.nv.fam, sizeof ui.fam_last);
    ui.act = lys.nv.act;
    song.seq_mode = lys.nv.seq;
    ui.entry_open = 0;
    if (lys.dt_hint || l == LAYER_REC)
        ui.msg_t = 0;                                   /* (the first tap's "HOLD [..] QUICK", REC's) */
    if (l == LAYER_REC) {                               /* REC: the arming as before the first tap, and the */
        uint32_t f = motion_guard();
        song.rec = lys.nv.rec;                          /* transport it started stopped again */
        step_record_mask = lys.nv.step_rec;
        motion_unguard(f);
        if (lys.nv.go && transport_req == 1u)
            transport_req = 0;
        else if (lys.nv.go && (song.playing || seq_counting()))
            transport_req = 2;
        ui.force = 1;
    }
    ui.lock = (uint8_t)l;
    ui.ly_t0 = (now & ~15u) | 1u | LY_OPEN;
    ui.force = 1;
    layer_opened(l);
}

/* the layer opened: once seen, no more hint; SET: what OCT- will put back */
static void layer_opened(uint32_t l)
{
    uint32_t k;
    if (!((layer_seen >> l) & 1u)) {
        layer_seen |= (uint8_t)(1u << l);
        settings_save();                                /* (deferred while playing) */
    }
    lys.l = (uint8_t)l;
    lys.trk = song.sel;
    lys.loaded = 0;
    lys.cook = 0;
    if (l == LAYER_SEQ || l == LAYER_REC) {             /* the track as it is now (OCT-) */
        memcpy(tl_open.step, TSEL->step, sizeof tl_open.step);
        motion_snapshot_track(TSEL, &tl_open.mo);
    }
    for (k = 0; k < 4u; k++)
        if (l == LAYER_SEQ) {
            lys.v[k] = TSEL->p[P_SLEN + k];
        } else if (l == LAYER_GLO) {
            uint32_t ti = ui_bank_trk(k);
            lys.v[k] = trk[ti].p[P_MUTE];
            lys.v[4u + k] = trk[ti].p[P_LEVEL];
        } else {
            lys.v[k] = TSEL->p[P_ROOT + k];
            lys.v[4u + k] = k < 2u ? TSEL->p[P_CHRD + k] : 0;
        }
    lys.v[8] = song.g[G_BPM];
    memcpy(lys.mute, drum_mute, sizeof lys.mute);
    if (l == LAYER_REC)
        lys.v[0] = ui_rec_prefs;
#if FELUCCA_UNLEASHED
    if (l == LAYER_EDIT)
        ui.edit_fam = (uint8_t)ul_efam_of_eng(TSEL->eng_req % NENGINES);
#endif
}

/* the armed button: 0, or the layer whose button was tapped (let go) */
static uint32_t layer_gesture(uint32_t now, uint32_t combo)
{
    uint32_t *t0 = &ui.ly_t0, l = ui.ly;
    if (!l)
        return 0;
    if (!layer_allowed()) {
        *t0 |= LY_DEAD;
        ui.lock = 0;                                    /* (the menu, a dialog, NAME: the lock closes) */
    }
    if (ly_down(l)) {
        if (!(*t0 & (LY_OPEN | LY_DEAD)) &&
            (combo || now - (*t0 & ~15u) >= (uint32_t)HOLD_MS[settings_hold % 4u] * 1000u * FM1_TICKS_PER_US)) {
            *t0 |= LY_OPEN | (combo ? LY_COMBO : 0u);
            layer_opened(l);
        }
        return 0;
    }
    l = *t0 & (LY_OPEN | LY_DEAD) || combo ? 0u : l;   /* (a knob turned as it was let go: a combo, no tap) */
    if (l && lys.dtap) {                                /* #83: a double tap: locked open (no tap) */
        lys.dtap = 0;
        layer_lock(l, now);
        return 0;
    }
    layer_let_go(*t0 & LY_OPEN || combo);
    return l;
}

/* #39: KNOB 1..4 belong to no page while a layer lets go: the frame its button is let go (the turns read then
 * were made with it held), while its map still shows (its keys held after it), and LY_QUIET_MS after it closed.
 * Their turns are dropped there (ui_input); before, they edited the page under the layer (an ARP page: ARP on) */
static int layer_knobs_quiet(void)
{
    if (lys.quiet && fm1_ms - lys.quiet_t >= LY_QUIET_MS)
        lys.quiet = 0;
    return layer_allowed() && (ui.ly || ui.layer || lys.quiet);
}

/* the map shows while the button is held open, and after it while its keys are still held */
static void layer_show(void)
{
    uint32_t show = layer_allowed() ? (layer_open() ? layer_open() : kb_layer ? ui.layer : 0u) : 0u;
    if (show != ui.layer) {
        ui.layer = (uint8_t)show;
        ui.force = 1;
    }
}

/* a tap: the button's page; the hint until its layer has been opened once (unless the tap said something, or
 * opened NAME: EDIT on USER / PROJECT renames; never over a dialog or the menu) */
static void layer_tap(uint32_t l)
{
    uint8_t m = ui.msg_t;
    int acted;
    lys.nv.home = ui.home;                              /* (#83: the page this tap leaves, for a double tap) */
    lys.nv.page = ui.page;
    lys.nv.act = ui.act;
    lys.nv.seq = song.seq_mode;
    memcpy(lys.nv.fam, ui.fam_last, sizeof lys.nv.fam);
    lys.nv.rec = song.rec;
    lys.nv.step_rec = step_record_mask;
    if (l == LAYER_REC) {                               /* REC: arms / disarms (no page); said nothing: no double tap */
        uint32_t idle = !song.playing && !seq_counting() && transport_req != 1u;
        acted = !rec_tap();
        lys.nv.go = (uint8_t)(idle && transport_req == 1u);
    } else {
        acted = page_tap(LAYERS[l].btn);
    }
    lys.dt_hint = 0;
    if (!((layer_seen >> l) & 1u) && ui.msg_t == m && !name_on() && !ui.confirm && !ui.menu) {
        ui_say("HOLD [", KC[LY_KC[l]].label);
        str_cpy(ui.msg + str_len(ui.msg), "] QUICK", sizeof ui.msg - str_len(ui.msg));
        ui.msg_t = 90;                                  /* ~1.5 s */
        lys.dt_hint = 1;
    }
    if (!acted && !name_on() && !ui.confirm && !ui.menu) {   /* a page opened: a second tap soon locks the layer */
        lys.dt_l = (uint8_t)l;
        lys.dt_ms = fm1_ms;
    }
}

/* EDIT: a sound load in the layer. The first one takes the undo copy as the track is now (when the layer
 * opened, unless KNOB 2 / 3 had loaded already), so OCT- and SAVE held go back to it */
static uint32_t snd_id(void) { return TSEL->eng_req | (uint32_t)TSEL->preset << 8 | (uint32_t)TSEL->user << 16; }
static void edit_load(uint32_t e, int32_t step)
{
    uint32_t id = snd_id();
    if (!lys.loaded)
        undo.keep = 0;
    if (e < NENGINES) {
        if (e == TSEL->eng_req % NENGINES)
            return;                                     /* its engine already: the sound stays */
        select_engine(e);
        preset_hinted();
#if FELUCCA_UNLEASHED
        ui.edit_fam = (uint8_t)ul_efam_of_eng(TSEL->eng_req % NENGINES);
#endif
    } else {
        eng_list_step(step);
    }
    lys.loaded |= snd_id() != id;
}

/* GLO TAP: from the third tap the tempo of the taps (the last 4); 2 s without one starts over. INT clock only */
static void glo_tap(void)
{
    uint32_t n = lys.ntap, i;
    if (song.g[G_CLOCK]) {
        ui_message("TAP: CLK IS EXT");
        return;
    }
    if (n && fm1_ms - lys.tap[n - 1u] > 2000u)
        n = 0;
    if (n == 4u) {
        for (i = 0; i < 3u; i++)
            lys.tap[i] = lys.tap[i + 1u];
        n = 3;
    }
    lys.tap[n++] = fm1_ms;
    lys.ntap = (uint8_t)n;
    if (n >= 3u && lys.tap[n - 1u] != lys.tap[0]) {
        song.g[G_BPM] = (int16_t)clamp((int32_t)(60000u * (n - 1u) / (lys.tap[n - 1u] - lys.tap[0])),
                                       GP[G_BPM].min, GP[G_BPM].max);
        ui.bpm_t = 40;
    }
}

/* SEQ TOOLS: white key place p's action on the selected track (ui_tools.c), "STOP TO EDIT" while a song plays */
static void tools_key(uint32_t p)
{
    const char *m;
    char n[4];
    if (!tl_cell(TSEL, p))
        return;
    if (chain_busy()) {
        ui_message("STOP TO EDIT");
        return;
    }
    if (eu.on) {                                        /* (EUCLID open: applied; F4 again does only that) */
        eu_close(TSEL, 1);
        if (p == TL_EUCLID) {
            ui_message("EUCLID APPLIED");
            return;
        }
    }
    if (p == TL_EUCLID) {                               /* (its message: eu_say; one undo copy for all of it) */
        eu_open(TSEL);
        if (!lys.loaded)
            str_cpy(ui.msg2, "[SAVE] HOLD TO UNDO", sizeof ui.msg2);
        lys.loaded = 1;
        ui.force = 1;
        return;
    }
    if (!(m = tl_do(TSEL, p, ui.lane)))
        return;
    if (p == TL_COOK && lys.cook < 99u) {               /* "COOKED 3": the third since the layer opened */
        lys.cook++;
        fmt_int(n, lys.cook);
        ui_say("COOKED ", n);
    } else {
        ui_message(m);
    }
    if (!lys.loaded)                                    /* (the first one: how to take it back) */
        str_cpy(ui.msg2, "[SAVE] HOLD TO UNDO", sizeof ui.msg2);
    lys.loaded = 1;
    ui.force = 1;
}

/* REC: CLEAR, the selected track's steps and automation (and ARP's latched chord): one undo (SAVE held), no dialog,
 * as SEQ TOOLS' CLEAR (up to 1.1.4 REC held on SEQ asked first, CF_CLEAR_SEQ). Its own undo copy (not a sound load's) */
static void rec_clear(void)
{
    track_t *t = TSEL;
    if (chain_busy()) {
        ui_message("STOP TO EDIT");
        return;
    }
    if (seq_is_empty(t) && !motion_count(t)) {
        ui_message("NOTHING TO CLEAR");
        return;
    }
    undo.keep = 0;
    load_begin(t, UNDO_PAT);
    track_defaults_steps(t);
    load_end(t);
    t->nheld = 0;
    t->arp_phys = 0;
    ui_message("SEQUENCE CLEARED");
    if (!lys.loaded)                                    /* (the first one: how to take it back) */
        str_cpy(ui.msg2, "[SAVE] HOLD TO UNDO", sizeof ui.msg2);
    lys.loaded = 1;
    ui.force = 1;
}
/* REC's settings, row r (G3 A3 B3, KNOB 1..3): CLICK, COUNT-IN, CLICK LEVEL as MENU > AUDIO steps them (ui.c rp_*) */
static const uint8_t RL_F[3] = {RP_CLICK, RP_COUNTIN, RP_LEVEL};
static const char *const RL_LABEL[3] = {"CLICK", "COUNT", "LEVEL"};   /* (COUNT-IN: too wide for a card or a key cell) */
static const uint8_t RL_ICON[3] = {ICON_TEMPO, ICON_TIME, ICON_LEVEL};
static const char *rl_name(uint32_t r, uint32_t v)
{
    return (r == 0u ? CLICK_N : r == 1u ? COUNTIN_N : CLKLVL_N)[v % 3u];
}
static void rec_set(uint32_t r, uint32_t v)
{
    if (v == rp_get(RL_F[r]))
        return;
    rp_put(RL_F[r], v);
    lys.rp_dirty = 1;
}
static void rec_key(uint32_t p)
{
    uint32_t r = p - 1u, v;
    if (p == 0u) {
        rec_clear();
        return;
    }
    v = (rp_get(RL_F[r]) + 1u) % 3u;                    /* the next value, round */
    rec_set(r, v);
    ui_say(r == 2u ? "CLICK LEVEL " : r ? "COUNT-IN " : "CLICK ", rl_name(r, v));
}

/* FX: the effects' names (the message; NONE: PF_N) and the map's cells' */
#if FELUCCA_UNLEASHED
static const char *const PF_NAME[PF_NFX + 1] = {"REPEAT 1/8", "REPEAT 1/16", "REPEAT 1/32", "REVERSE", "LPF", "HPF",
    "TAPE STOP", "FREEZE", "OCT UP", "OCT DN", "FLANGER", "PHASER", "REV THROW", "ECHO THROW",
    "VIBRATO", "PITCH DIVE", "STUT 1/8", "STUT 1/16", "HALF TEMPO", "DECAY -", "DECAY +", "ATTACK +", "RANDOM",
    "GATE", "DUB", "DJFX LOOPER", "VINYL BRAKE", "NONE"};
static const char *const PF_CELL[PF_NFX] = {"1/8", "1/16", "1/32", "REV", "LPF", "HPF", "STOP", "FRZ", "OCT+", "OCT-",
    "FLNG", "PHSR", "VERB", "ECHO",
    "VIB", "DIVE", "ST8", "ST16", "HALF", "DEC-", "DEC+", "ATK+", "RND", "GATE", "DUB", "DJFX", "BRK"};
#else
static const char *const PF_NAME[PF_NFX + 1] = {"REPEAT 1/8", "REPEAT 1/16", "REPEAT 1/32", "REVERSE", "LPF", "HPF",
    "TAPE STOP", "FREEZE", "OCT UP", "OCT DN", "FLANGER", "PHASER", "REV THROW", "ECHO THROW", "NONE"};
static const char *const PF_CELL[PF_NFX] = {"1/8", "1/16", "1/32", "REV", "LPF", "HPF", "STOP", "FRZ", "OCT+", "OCT-",
    "FLNG", "PHSR", "VERB", "ECHO"};
#endif
static const char W_NOTE[16] = {'F', 'G', 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'A', 'B', 'C', 'D', 'E', 'F', 'G'};
/* each pass: the map from the settings to the ISR (a change: seq.c makes a key held take its new effect) */
static void fx_map_sync(void)
{
    uint32_t p, e;
    for (p = 0; p < PF_KEYS; p++)
        if (perf_map[p] != (e = perf_map_of(fx_keys, p))) {
            perf_map[p] = (uint8_t)e;
            perf_remap = 1;
        }
}
/* the white key PRESETS assigns: the last pressed in the FX layer, while still held (+ 1; 0 none) */
static uint32_t fx_key_held(void)
{
    return lys.fxk && ui.ly == LAYER_FX && ((kb_layer >> (lys.fxk - 1u)) & 1u) ? lys.fxk : 0u;
}
/* "B4 FLANGER": white key k's note (F3 .. G5) and effect e */
static void fx_say(uint32_t k, uint32_t e, const char *tail)
{
    uint32_t p = key_place(k);
    char n[4] = {W_NOTE[p % 16u], (char)('3' + (p >= 4u) + (p >= 11u)), ' ', 0};
    ui_say(n, PF_NAME[e < PF_NFX ? e : PF_NFX]);
    str_cpy(ui.msg + str_len(ui.msg), tail, sizeof ui.msg - str_len(ui.msg));
}
/* PRESETS turned (s) in the FX layer: the key held steps through NONE and the effects, round; none held: how */
static void fx_assign(int32_t s)
{
    uint32_t k = fx_key_held(), p, i, n = PF_NFX + 1u;
    if (!k) {
        ui_message("HOLD A KEY: ASSIGN");
        return;
    }
    p = key_place(--k);
    i = perf_map_of(fx_keys, p);                        /* (the list: NONE, then the effects in order) */
    i = i < PF_NFX ? i + 1u : 0u;
    i = (i + (s > 0 ? 1u : n - 1u)) % n;
    perf_map_put(fx_keys, p, i ? i - 1u : PF_N);
    lys.rp_dirty = 1;
    fx_map_sync();
    fx_say(k, i ? i - 1u : PF_N, "");
    ui.force = 1;
}
/* EDIT with a key held in the FX layer: its default effect back */
static void fx_default(void)
{
    uint32_t k = fx_key_held(), p;
    if (!k)
        return;
    p = key_place(--k);
    perf_map_put(fx_keys, p, PF_DEF[p]);
    lys.rp_dirty = 1;
    fx_map_sync();
    fx_say(k, PF_DEF[p], " (DEF)");
    ui.force = 1;
}

/* 1.4.1 ENGINE QUICK ACTIONS: the EDIT layer's black keys (1..11: F#3 .. F#5) do what the selected track's engine
 * offers there: EQA, per engine up to 11, black key n the n-th; past them (and on an engine with none) a key is dark
 * and does nothing. An action: its cell's name, HOLD (on while its key is held: act down, then up; a corner triangle,
 * breathes) or SET (act on each press), its handler and its LED (on: lit). They are performance state: no sound load,
 * no undo copy, not recorded; OCT- puts back what they changed since the layer opened (eqa_put_back). A new engine's
 * actions: a table and its row in EQA, and what OCT- puts back in eqa_put_back.
 *   DRUM  1..8 MUTE of the lanes KICK .. BELL (eng_drum.c drum_mute; the cells the kit's names), latched: lit =
 *         sounding, dark = muted (as GLO's track mutes); the cell of a muted lane as a muted track's (KEY) */
enum { EQ_SHOW_SEL, EQ_SHOW_MUTE };                /* the cell: on = the selection's fill; on = idle, off = KEY */
typedef struct {
    uint8_t kind, show, arg;                       /* LK_HOLD / LK_SET, EQ_SHOW_*, the handler's argument */
    const char *(*name)(const track_t *t, uint32_t arg);   /* the cell's (2 .. 3 characters) */
    void (*act)(track_t *t, uint32_t arg, uint32_t down);  /* SET: pressed (down 1); HOLD: pressed, let go (0) */
    uint32_t (*on)(const track_t *t, uint32_t arg);        /* the LED lit, the cell's state */
} eqa_t;
typedef struct { uint8_t eng, n; const eqa_t *a; } eqa_set_t;

static void eqa_drum_mute(track_t *t, uint32_t l, uint32_t down)
{
    uint32_t k = trk_index(t) % NPART;
    if (!down)
        return;
    drum_mute[k] ^= (uint8_t)(1u << l);
    ui_say(drum_lane_name(t, l), (drum_mute[k] >> l) & 1u ? " MUTED" : " ON");
}
static uint32_t eqa_drum_on(const track_t *t, uint32_t l) { return !((drum_mute[trk_index(t) % NPART] >> l) & 1u); }
#define EQA_LANE(l) {LK_SET, EQ_SHOW_MUTE, l, drum_lane_abbr, eqa_drum_mute, eqa_drum_on}
static const eqa_t EQA_DRUM[NLANE] = {EQA_LANE(0), EQA_LANE(1), EQA_LANE(2), EQA_LANE(3), EQA_LANE(4), EQA_LANE(5),
    EQA_LANE(6), EQA_LANE(7)};
static const eqa_set_t EQA[] = {
    {ENGI_DRUM, NLANE, EQA_DRUM},
#if FELUCCA_UNLEASHED
    {ENGI_DRUMX, NLANE, EQA_DRUM},
    {ENGI_HEX, NLANE, EQA_DRUM},
#endif
};
typedef char eqa_fits[NLANE <= 11 ? 1 : -1];       /* (11 black keys) */

static uint32_t eqa_count(const track_t *t)        /* the actions of t's engine (black keys 1..n) */
{
    uint32_t i, e = t->eng_req % NENGINES;
    for (i = 0; i < NELEM(EQA); i++)
        if (EQA[i].eng == e)
            return EQA[i].n;
    return 0;
}
static const eqa_t *eqa_of(const track_t *t, uint32_t p)   /* black key p's (0 = F#3), 0 none */
{
    uint32_t i, e = t->eng_req % NENGINES;
    for (i = 0; i < NELEM(EQA); i++)
        if (EQA[i].eng == e)
            return p < EQA[i].n ? &EQA[i].a[p] : 0;
    return 0;
}
/* black key k (its place p) pressed in the EDIT layer */
static void eqa_key(uint32_t k, uint32_t p)
{
    const eqa_t *a = eqa_of(TSEL, p);
    if (!a)
        return;
    if (a->kind == LK_HOLD)
        lys.eqh |= 1u << k;
    a->act(TSEL, a->arg, 1);
    ui.force = 1;
}
/* each pass: the HOLD actions whose keys were let go */
static void eqa_release(void)
{
    uint32_t r = lys.eqh & ~kb_layer, k;
    const eqa_t *a;
    lys.eqh &= ~r;
    for (k = 0; r && k < 27u; k++)
        if (((r >> k) & 1u) && (a = eqa_of(TSEL, key_place(k))) != 0 && a->kind == LK_HOLD) {
            a->act(TSEL, a->arg, 0);
            ui.force = 1;
        }
}
/* OCT- in the EDIT layer: the actions' state as the layer opened (1 = something changed) */
static int eqa_put_back(void)
{
    int d = memcmp(drum_mute, lys.mute, sizeof drum_mute) != 0;
    memcpy(drum_mute, lys.mute, sizeof drum_mute);
    return d;
}
/* the map's signature of the actions: their LEDs and names */
static uint32_t eqa_sig(void)
{
    uint32_t i, n = eqa_count(TSEL), h = n;
    for (i = 0; i < n; i++) {
        const eqa_t *a = eqa_of(TSEL, i);
        h = h * 33u + a->on(TSEL, a->arg) + (uint32_t)(uintptr_t)a->name(TSEL, a->arg) * 7u;
    }
    return h;
}

/* a key pressed in layer l (k: 0 = F3 .. 26 = G5) */
static void layer_key(uint32_t l, uint32_t k)
{
    uint32_t p = key_place(k), i;
    if (l == LAYER_FX) {
        if (!key_black(k) && p < PF_KEYS)
            lys.fxk = (uint8_t)(k + 1u);                /* (PRESETS assigns it while held) */
    } else if (l == LAYER_GLO) {
        if (key_black(k)) {
            if (p < 4u) {
                uint32_t ti = ui_bank_trk(p);
                trk[ti].p[P_MUTE] = (int16_t)!trk[ti].p[P_MUTE];
            }
        } else if (p < 4u) {
            lys.solo |= 1u << k;                        /* (layer_masks: perf_solo while held) */
        } else if (p == 4u) {
            for (i = 0; i < NTRK; i++)
                trk[i].p[P_MUTE] = 0;
        } else if (p == 7u) {
            glo_tap();
        } else if (p == 5u) {
            ml_toggle();                                /* D4: MIDI LEARN on / off (midi_learn.c) */
        } else if (p == 6u) {
            lys.fill |= 1u << k;                        /* E4: FILL while held (layer_keys) */
        }
    } else if (l == LAYER_SCL) {
        TSEL->p[P_ROOT] = (int16_t)((k + 5u) % 12u);    /* the key's note name (F3 = F) */
    } else if (l == LAYER_EDIT && !key_black(k)) {
#if FELUCCA_UNLEASHED
        uint32_t f = ul_edit_fam_idx(), fs = ul_edit_fam_start(f), fc = ul_edit_fam_count(f);
        uint32_t ik = ul_edit_init_key(f), ck = ul_edit_clean_key(f);
        if (p < fc && (fs + p) < NENG_SHOWN)
            edit_load(eng_vis(fs + p), 0);
        else if (p == ik && chain_busy())
            ui_message("STOP TO EDIT");
        else if (p == ik)
            confirm_open(CF_INIT_SOUND, song.sel);
        else if (p == ck && chain_busy())
            ui_message("STOP TO EDIT");
        else if (p == ck)
            confirm_open(CF_CLEAN_SOUND, song.sel);
#else
        if (p < NENG_SHOWN && p < LY_INIT)
            edit_load(eng_vis(p), 0);
        else if (p == LY_INIT && chain_busy())
            ui_message("STOP TO EDIT");
        else if (p == LY_INIT)
            confirm_open(CF_INIT_SOUND, song.sel);      /* (the dialog closes the layer) */
        else if (p == LY_CLEAN && chain_busy())
            ui_message("STOP TO EDIT");
        else if (p == LY_CLEAN)
            confirm_open(CF_CLEAN_SOUND, song.sel);
#endif
    } else if (l == LAYER_EDIT) {
        eqa_key(k, p);                                  /* (black keys: the engine's quick actions) */
    } else if (l == LAYER_REC) {
#if !FELUCCA_UNLEASHED
        if (!key_black(k) && p < 4u)
            rec_key(p);
#else
        (void)k; (void)p;
#endif
    } else if (l == LAYER_SEQ) {
#if !FELUCCA_UNLEASHED
        if (!key_black(k))
            tools_key(p);
        else if (p < NLANE && drum_track(TSEL)) {
            ui.lane = (uint8_t)p;                       /* (black keys 1..8: the lane, as on the grid) */
            eu_lane(TSEL);                              /* (EUCLID open: on that lane now) */
        }
#else
        (void)k; (void)p;
#endif
    }
}
/* each pass: the keys the layer got now; then GLO's solo: the tracks of its keys still held (perform.c) */
static void layer_keys(uint32_t keys)
{
    uint32_t k, l = layer_open() ? layer_open() : ui.layer, s = 0;
    for (k = 0; keys && k < 27u; k++)
        if ((keys >> k) & 1u)
            layer_key(l, k);
    if (lys.eqh)
        eqa_release();
    lys.solo &= kb_layer;
    lys.fill &= kb_layer;
    if (seq_fill != (lys.fill != 0u)) {                 /* (1.5.5: the steps' FILL / !FILL from the next step) */
        seq_fill = (uint8_t)(lys.fill != 0u);
        ui.force = 1;
    }
    for (k = 0; k < 27u; k++)
        if ((lys.solo >> k) & 1u)
            s |= 1u << key_place(k);
    perf_solo = (uint8_t)s;
}

/* KNOB 1..4 in the open layer: its own (FX macros, GLO levels, EDIT's sound), else the four of its page */
static void layer_knob(uint32_t k, int32_t s)
{
    uint32_t l = layer_open();
    if (l == LAYER_FX) {                                /* perform.c perf_k, not recorded */
        if (k == 3u && !perf_harm_on())
            s = -s;                                     /* DEPTH (100 - perf_k[3]) rises to the right (#40: it fell) */
        perf_k[k] = (int8_t)clamp(perf_k[k] + accel(EN_K1 + k, s, k ? 100 : 200), k ? 0 : -100, 100);   /* (#126) */
    } else if (l == LAYER_GLO) {                        /* T1..T4 LEVEL, recorded as on MIXER */
        int16_t *vp = &trk[k].p[P_LEVEL];
        *vp = (int16_t)clamp(*vp + accel(EN_K1 + k, s, TP[P_LEVEL].max - TP[P_LEVEL].min), TP[P_LEVEL].min,
                             TP[P_LEVEL].max);
        motion_capture(&trk[k], P_LEVEL, *vp);
        ml_knob(&trk[k], P_LEVEL);                      /* (MIDI LEARN: Tk LEVEL picked) */
    } else if (l == LAYER_EDIT) {                       /* ENG, No., FAV, FAM */
        if (k == 0u)
            edit_load(eng_step(TSEL->eng_req, s), 0);
        else if (k == 1u)
            edit_load(NENGINES, s);
        else if (k == 2u)
            preset_mark(s > 0);
#if FELUCCA_UNLEASHED
        else if (k == 3u) {
            ui.edit_fam = (uint8_t)((ui.edit_fam + (s > 0 ? 1u : UL_EFAM_N - 1u)) % UL_EFAM_N);
            ui_say("FAM ", UL_ENG_FAM[ui.edit_fam].short_name);
            ui.force = 1;
        }
#endif
    } else if (l == LAYER_REC) {                        /* CLICK, COUNT-IN, LEVEL, REC FEEL */
        if (k < 3u)
            rec_set(k, (uint32_t)clamp((int32_t)rp_get(RL_F[k]) + s, 0, 2));
#if FELUCCA_UNLEASHED
        else if (k == 3u) {
            ul_ext.sk_rec_feel = (s > 0) ? 1u : 0u;
            ui_message(ul_ext.sk_rec_feel ? "REC FEEL ON" : "REC FEEL OFF");
        }
#endif
    } else if (l == LAYER_SEQ && eu.on) {               /* EUCLID: HITS STEPS ROT (KNOB 4: none) */
        eu_knob(TSEL, k, s);
    } else if (l) {                                     /* the page's knobs, wherever the page is */
        uint8_t h = ui.home, pg = ui.page;
        ui.home = 0;
        ui.page = (uint8_t)page_first(LAYERS[l].fam);
        page_over = ly_page(l);
        edit_param(k, s);
        page_over = 0;
        ui.home = h;
        ui.page = pg;
    }
}

/* PLAY with GLO held open: RESTART (from the top, playing on); stopped: PLAY. 1 = done here. GLO's lock is not
 * held: PLAY starts and stops there as in every layer (#183: locked, PLAY restarted and never stopped) */
static int layer_play(void)
{
    if (layer_open() != LAYER_GLO || !(fm1_in.buttons & ly_bit(LAYER_GLO)) || chain_busy())
        return 0;
    if (song.g[G_CLOCK] && song.playing) {
        ui_message("RESTART: CLK IS EXT");
        return 1;
    }
    transport_req = song.playing ? 3u : 1u;
    return 1;
}

/* OCT- / OCT+ pressed with a SET layer's button down (FX LATCH: FX's) before it opened: a combo, so it opens now,
 * before oct_taps and layer_oct read it (else the press was nobody's: no put back / ALL OFF, no octave) */
static void layer_oct_open(uint32_t pressed)
{
    uint32_t l = ui.ly, oct = 1u << panel.btn[B_OCTDN] | 1u << panel.btn[B_OCTUP];
    if ((pressed & oct) && l && !(ui.ly_t0 & (LY_OPEN | LY_DEAD)) && layer_held() &&
        (LAYERS[l].kind == LK_SET || (l == LAYER_FX && perf_latch_on))) {
        ui.ly_t0 |= LY_OPEN | LY_COMBO;
        layer_opened(l);
    }
}

static int rec_clearable(void);
/* OCT- / OCT+ in a SET layer: no octave; OCT- let go puts back what the layer changed. Returns the taps left */
static uint32_t layer_oct(uint32_t pressed, uint32_t oct)
{
    uint32_t dn = panel.btn[B_OCTDN], up = panel.btn[B_OCTUP], k, mine;
    if (layer_set_open())
        lys.oct |= (uint8_t)(((pressed >> dn) & 1u) | ((pressed >> up) & 1u) << 1);
    mine = oct & lys.oct;
    if ((mine & 3u) && eu.on && lys.l == LAYER_SEQ) {   /* EUCLID open: OCT+ applies, OCT- cancels (only that) */
        eu_close(&trk[lys.trk % NTRK], mine & 2u);
        ui_message(mine & 2u ? "EUCLID APPLIED" : "EUCLID CANCELLED");
        ui.force = 1;
        mine = 0;
    }
    if ((mine & 2u) && lys.l == LAYER_REC) {            /* v5.38: OCT+ executes CLEAR keyboard-free */
        track_t *t = &trk[lys.trk % NTRK];
        if (chain_busy())
            ui_message("STOP TO EDIT");
        else if (!rec_clearable())
            ui_message("EMPTY");
        else {
            tl_do(t, TL_CLEAR, 0u);
            lys.loaded = 1;
            ui_message("SEQUENCE CLEARED");
            ui.force = 1;
        }
        mine &= ~2u;
    }
    if ((mine & 2u) && lys.l == LAYER_SEQ && !eu.on) {  /* v5.38: OCT+ executes selected tool keyboard-free */
        track_t *t = &trk[lys.trk % NTRK];
        if (chain_busy())
            ui_message("STOP TO EDIT");
        else if (tl_do(t, (uint32_t)(ly_seq_sel % TL_N), ui.lane)) {
            lys.loaded = 1;
            ui_message("TOOL APPLIED");
            ui.force = 1;
        }
        mine &= ~2u;
    }
    if (mine & 1u) {                                    /* OCT-: back to when it opened */
        if (lys.l == LAYER_FX) {                        /* (FX LATCH) every effect and macro off */
            perf_latched = 0;
            perf_k[0] = perf_k[1] = perf_k[2] = perf_k[3] = 0;
            ui_message("FX ALL OFF");
        } else if (lys.l == LAYER_EDIT) {
            uint32_t ld = lys.loaded;
            if (ld)
                undo_swap();                            /* (the copy from its first load) */
            lys.loaded = 0;
            if (eqa_put_back() && !ld)                  /* (the quick actions: the lanes' mutes) */
                ui_message("MUTES PUT BACK");
        } else if (lys.l == LAYER_SEQ || lys.l == LAYER_REC) {
            track_t *t = &trk[lys.trk % NTRK];
            if (lys.loaded && chain_busy()) {
                ui_message("STOP TO EDIT");
            } else {
                if (lys.loaded) {                       /* (SAVE held then: the tools / the clear again) */
                    tl_undo_take(t);
                    memcpy(t->step, tl_open.step, sizeof t->step);
                    if (motion_replace_track(t, &tl_open.mo))
                        motion_full = 1;
                }
                if (lys.l == LAYER_REC) {               /* REC: the settings as it opened */
                    lys.rp_dirty |= (uint8_t)(ui_rec_prefs != (uint8_t)lys.v[0]);
                    ui_rec_prefs = (uint8_t)lys.v[0];
                    rp_apply();
                } else {
                    for (k = 0; k < 4u; k++)
                        t->p[P_SLEN + k] = lys.v[k];
                }
                lys.loaded = 0;
                lys.cook = 0;
                ui_message(lys.l == LAYER_REC ? "REC PUT BACK" : "SEQUENCE PUT BACK");
            }
        } else if (lys.l == LAYER_GLO) {
            for (k = 0; k < NTRK; k++) {
                trk[k].p[P_MUTE] = lys.v[k];
                trk[k].p[P_LEVEL] = lys.v[4u + k];
            }
            song.g[G_BPM] = lys.v[8];
            ui_message("MIX PUT BACK");
        } else {
            for (k = 0; k < 4u; k++)
                trk[lys.trk % NTRK].p[P_ROOT + k] = lys.v[k];
            trk[lys.trk % NTRK].p[P_CHRD] = lys.v[4];
            trk[lys.trk % NTRK].p[P_VOIC] = lys.v[5];
            ui_message("SCALE PUT BACK");
        }
    }
    lys.oct &= (uint8_t)(((fm1_in.buttons >> dn) & 1u) | ((fm1_in.buttons >> up) & 1u) << 1);
    return oct & ~mine;
}

/* --------------------------------------------------------- the LEDs --- */
/* lit = in effect now (held, the value, a track sounding), breathing = can be pressed (*br: dark .. ~60 % and
 * back, ~1.1 s, bsp/boards/fm1/fm1_input.h fm1_led_breath; was a hard 250 ms blink, #119), dark = nothing there */
static int glo_sounding(uint32_t t) { return !trk[t].p[P_MUTE] && (!perf_solo || ((perf_solo >> t) & 1u)); }
static int rec_clearable(void) { return !seq_is_empty(TSEL) || motion_count(TSEL) != 0u; }
static uint32_t layer_leds(uint32_t *br)
{
    uint32_t k, m = 0, n = 0, l = ui.layer, held = perf_held | perf_latched, ok = perf_avail();
    uint32_t mask = scale_mask(TSEL), root = (uint32_t)TSEL->p[P_ROOT] % 12u;
    const eqa_t *a;
    for (k = 0; k < 27u; k++) {
        uint32_t p = key_place(k), b = (uint32_t)key_black(k), on = 0, can = 0, e;
        if (l == LAYER_FX) {                            /* effects breathe, held lit, a too-long REPEAT dark */
            e = perf_key(k);
            can = e < PF_N && ((ok >> e) & 1u);
            on = can && ((held >> e) & 1u);
        } else if (l == LAYER_GLO) {                    /* sounding lit; SOLO held lit, the others, C4, F4 breathe */
            on = b ? p < NTRK && glo_sounding(p) : (p < NTRK && ((lys.solo >> k) & 1u)) || (p == 5u && ui.ml.on) ||
                 (p == 6u && seq_fill);
            can = !b && (p < NTRK || p == 4u || p == 5u || p == 6u || (p == 7u && !song.g[G_CLOCK]));
        } else if (l == LAYER_SCL) {                    /* the root lit, the scale's notes breathe */
            e = (k + 5u + 12u - root) % 12u;
            on = e == 0u;
            can = (mask >> e) & 1u;
        } else if (l == LAYER_EDIT && !b) {             /* the engine lit, the others and INIT breathe */
#if FELUCCA_UNLEASHED
            uint32_t f = ul_edit_fam_idx(), fs = ul_edit_fam_start(f), fc = ul_edit_fam_count(f);
            uint32_t ik = ul_edit_init_key(f), ck = ul_edit_clean_key(f);
            on = p < fc && (fs + p) < NENG_SHOWN && eng_vis(fs + p) == TSEL->eng_req % NENGINES;
            can = (p < fc && (fs + p) < NENG_SHOWN) ? 1u : (p == ik || p == ck) && !chain_busy();
#else
            on = p < NENG_SHOWN && p < LY_INIT && eng_vis(p) == TSEL->eng_req % NENGINES;
            can = p < NENG_SHOWN && p < LY_INIT ? 1u : (p == LY_INIT || p == LY_CLEAN) && !chain_busy();
#endif
        } else if (l == LAYER_EDIT && (a = eqa_of(TSEL, p)) != 0) {   /* the quick actions: on lit (DRUM: sounding), */
            on = a->on(TSEL, a->arg) != 0u;             /* a HOLD one off breathes, none dark */
            can = a->kind == LK_HOLD;
        } else if (l == LAYER_SEQ) {                    /* v5.41: zero key LEDs on Unleashed/Studio */
#if !FELUCCA_UNLEASHED
            on = (b && p < NLANE && drum_track(TSEL) && p == ui.lane) || (!b && p == TL_EUCLID && eu.on);
            can = b ? p < NLANE && drum_track(TSEL) : tl_cell(TSEL, p) && !chain_busy();
#endif
        } else if (l == LAYER_REC && !b && p < 4u) {    /* v5.41: zero key LEDs on Unleashed/Studio */
#if !FELUCCA_UNLEASHED
            on = p == 1u ? rp_get(RP_CLICK) != 0u : p == 2u ? rp_get(RP_COUNTIN) != 0u :
                 p == 3u && rp_get(RP_CLICK) != 0u;
            can = p ? 1u : !chain_busy() && rec_clearable();
#endif
        }
        m |= on << k;
        n |= (can & !on) << k;
    }
    if (br)
        *br = n;
    return m;
}

/* ------------------------------------------------------ the overlay --- */
/* One template: the header names the button and the kind ("[GLO] SET"); the cards are KNOB 1..4; the panel the
 * map of the keys as cells (the key's note name, a Fukiai icon, a name; FX's 16 white keys: the note and the effect's
 * short name, 4 a row); the footer the keycaps. A cell: RAISE
 * (can be pressed), the selection's fill (the value now, SET), the accent (held, HOLD), DIM (cannot now: pressing
 * it says why), KEY (a muted track, as the MUTE badge); HOLD cells in a SET layer: a corner triangle */
static const char B_NOTE[NTRK] = {
#if FELUCCA_UNLEASHED
    'F', 'G', 'A', 'C', 'D', 'F', 'G', 'A'
#else
    'F', 'G', 'A', 'C'
#endif
};  /* black keys 1..8 (T1..T8 on Unleashed) */
#define LC_X(c) (6 + 58 * (int32_t)(c))                 /* cell column c: 54 px wide, 4 px apart */
#define LC_W 54
#define LC_H 42                                          /* the big cells: rows at y 4 and 50 */
#define LF_H 19                                          /* FX: the white keys' rows (F3 .. B3, C4 .. F4, G4 .. C5, D5 .. G5) */
#define LM_Y 96                                          /* the black keys' row (22 px) */
#define LM_H 22
enum { LS_OFF, LS_SEL, LS_HELD, LS_WAIT, LS_DIM, LS_MUTE };
/* 1.5 (#173): | LS_ALT, an idle (OFF, DIM) cell of the FX map's 2nd and 4th columns in a fill of its own, the columns
 * light / dark in turn as the piano roll's keys, so the effects are told apart at a glance: SURF -> TEXT 22 % (the
 * idle RAISE is 12 %); LINE (idle cells unfilled) 10 %; MONO (its one grey) none */
#define LS_ALT 0x10u
static uint16_t lc_alt(void)
{
    return ux.raise == UI_BW_GREY && ux.dim == UI_BW_GREY ? T_RAISE : ux_mix(T_SURF, T_TEXT, ux.style ? 10 : 22);
}

static uint16_t lc_fill(uint32_t st, uint16_t *ink)
{
    uint32_t alt = st & LS_ALT;
    st &= ~LS_ALT;
    *ink = st == LS_DIM ? T_DIM : T_THEME;
    if (st == LS_MUTE) {
        *ink = T_INK;
        return T_KEY;
    }
    if (st == LS_HELD) {
        *ink = T_BG;
        return T_ACCENT;
    }
    if (st == LS_SEL || st == LS_WAIT) {
        *ink = T_INK;
        return T_THEME;
    }
    return alt ? lc_alt() : T_RAISE;
}
/* a cell at x, y, h px high: big (h > 30) the icon over the name; a name: compact, the icon at the right (none: no
 * icon); else a black key's: two icons at the right. tri: a HOLD cell in a SET layer */
/* a cell's box: its fill on the panel. LINE: a RAISE (idle) cell is not filled, and 1 px rules divide the
 * cells: one in the gap left of a cell (not the first column) and one in the gap above it (not the first row), each
 * across the gap's corner, so they meet in a grid. Cells are 4 px apart from x 6, y 4. Returns the fill */
static uint16_t lc_box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t fill)
{
    if (ux.style) {
        if (fill == T_RAISE)
            fill = T_SURF;
        if (x > 7)                                       /* (not the first column: x 6) */
            cv_rule(x - 2, y > 4 ? y - 4 : y, 1, h + (y > 4 ? 4 : 0));
        if (y > 4)
            cv_rule(x > 7 ? x - 4 : x, y - 2, w + (x > 7 ? 4 : 0), 1);
    }
    cv_rrect(x, y, w, h, 4, fill, T_SURF);
    return fill;
}
static void lcell(int32_t x, int32_t y, int32_t h, const char *note, uint32_t icon, uint32_t icon2, const char *name,
                  uint32_t st, int tri)
{
    uint16_t ink, fill = lc_fill(st, &ink), idle = fill == T_RAISE || ((st & LS_ALT) && fill == lc_alt());
    fill = lc_box(x, y, LC_W, h, fill);
    if (note)
        cv_text_on(x + 5, y + 3, &AF_S, note, idle ? T_MID : ink, fill);
    if (h > 30) {                                   /* the icon's cell over the name, 6 px between, centred */
        int32_t t = y + HALF_UP(h - (16 + 6 + AF_S_CAP_H));
        GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V | AL_N(2), "layer cell icon + name centred up/down");
        GFX_HOOK_ALIGN(x, 0, x + LC_W, 0, AL_H | AL_PASS, "layer cell icon / name centred across");
        cv_icon_in(x, t, LC_W, 0, 16, icon, ink, fill);
        GFX_HOOK_ALIGN(x, 0, x + LC_W, 0, AL_H | AL_PASS, "layer cell icon / name centred across");
        cv_text_in(x, t + 22 - AF_S_CAP_Y, LC_W, &AF_S, name, ink, fill);
    } else if (name && h > 24) {                           /* the same, 12 px, 2 px between (the icon at a side) */
        int32_t t = y + HALF_UP(h - (12 + 2 + AF_S_CAP_H));
        GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V | AL_N(2), "layer cell icon + name centred up/down");
        cv_icon_on(note ? x + LC_W - 17 : x + 5, t, 12, icon, ink, fill);
        GFX_HOOK_ALIGN(x, 0, x + LC_W, 0, AL_H | AL_PASS, "layer cell icon / name centred across");
        cv_text_in(x, t + 14 - AF_S_CAP_Y, LC_W, &AF_S, name, ink, fill);
    } else if (name && *name) {                           /* a key's row: the icon and the name on its middle */
        if (!note && icon < ICON_COUNT) {                  /* (the EDIT layer: the engine's icon instead of the key) */
            GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "layer key cell icon / name centred up/down");
            cv_icon_in(x + 3, y, 0, h, 12, icon, ink, fill);
            GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "layer key cell icon / name centred up/down");
            cv_text_r(x + LC_W - 3, y + CAP_IN(S, h), &AF_S, name, ink, fill);
        } else {
            GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "layer key cell icon / name centred up/down");
            cv_text_r(x + LC_W - 5, y + CAP_IN(S, h), &AF_S, name, ink, fill);
        }
    } else if (!name) {                                    /* (an empty name: the note alone) */
        GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "layer key cell icon / name centred up/down");
        cv_icon_in(x + LC_W - 31, y, 0, h, 12, icon, ink, fill);
        GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "layer key cell icon / name centred up/down");
        cv_icon_in(x + LC_W - 17, y, 0, h, 12, icon2, ink, fill);
    }
    if (tri) {
        int32_t j;
        for (j = 0; j < 4; j++)
            cv_rect(x + LC_W - 7 + j, y + 2 + j, 4 - j, 1, ink);
    }
}
static void bnote(char *n, uint32_t t) { n[0] = B_NOTE[t]; n[1] = '#'; n[2] = 0; }

static void layer_fx(void)
{
    uint32_t held = perf_kill ? 0u : perf_held | perf_latched, act = perf_act, ok = perf_avail(), p, e, st;
    uint32_t ed = fx_key_held() ? key_place(fx_key_held() - 1u) : PF_KEYS;
    char n[3] = {0, 0, 0};
    for (p = 0; p < PF_KEYS; p++) {                     /* the white keys F3 .. G5, 4 a row: the effect each holds */
        e = perf_map[p];
        st = p == ed ? LS_SEL : e >= PF_NFX || !((ok >> e) & 1u) ? LS_DIM : !((held >> e) & 1u) ? LS_OFF
           : (act >> e) & 1u ? LS_HELD : LS_WAIT;       /* (the key PRESETS assigns: the selection's fill) */
        n[0] = W_NOTE[p];
        lcell(LC_X(p % 4u), 4 + (LF_H + 4) * (int32_t)(p / 4u), LF_H, n, 0, 0, e < PF_NFX ? PF_CELL[e] : "",
              st | (p & 1u ? LS_ALT : 0u), 0);           /* (#173: the 2nd and 4th columns' idle cells their own fill) */
    }
    for (e = 0; e < 4u; e++) {                        /* the mutes of the black keys 1..4 */
        uint32_t ti = ui_bank_trk(e);
        bnote(n, e);
        lcell(LC_X(e), LM_Y, LM_H, n, ICON_MUTE, trk_icon(ti, 0), 0, (held >> (PF_M1 + ti)) & 1u ? LS_MUTE : LS_OFF, 0);
    }
}
#if FELUCCA_UNLEASHED
typedef struct {
    int32_t hd, pw, half, gh, rx0, rw;
    int32_t pad_x0, pad_step, pad_w, pad_y0, pad_h, pad_gap;
    int32_t latch_x, latch_y, latch_w, latch_h;
    int32_t panic_x, panic_y, panic_w, panic_h;
    int32_t row_x, row_w, row_y0, row_h, row_gap;
    int32_t mute_x, solo_x, btn_w, btn_h;
} lfw_lay_t;

static void lfw_calc(lfw_lay_t *L, int32_t sw, int32_t gh)
{
    L->hd = (sw >= 640 && gh >= 240);
    L->pw = sw;
    L->half = L->hd ? (int32_t)ul_half_w() : 240;
    L->gh = gh;
    L->rx0 = L->half + (L->hd ? 12 : 8);
    L->rw = (L->pw - L->half) - (L->hd ? 24 : 18);
    if (L->hd) {
        L->pad_x0 = 12; L->pad_step = 96; L->pad_w = 88; L->pad_y0 = 46; L->pad_gap = 8;
        {
            int32_t h = (gh - L->pad_y0 - 24) / 4 - L->pad_gap;
            L->pad_h = h < 36 ? 36 : h > 84 ? 84 : h;
        }
        L->latch_w = 88; L->latch_h = 24; L->latch_x = L->half - 12 - L->latch_w; L->latch_y = 8;
        L->panic_w = 116; L->panic_h = 24; L->panic_x = L->pw - 12 - L->panic_w; L->panic_y = 8;
        L->row_x = L->rx0; L->row_w = L->rw; L->row_y0 = 46; L->row_gap = 6;
        {
            int32_t h = (gh - L->row_y0 - 110) / 4 - L->row_gap;
            L->row_h = h < 48 ? 48 : h > 68 ? 68 : h;
        }
        L->btn_w = 56; L->btn_h = 22;
        L->mute_x = L->row_x + 54;
        L->solo_x = L->mute_x + L->btn_w + 8;
    } else {
        L->pad_x0 = 6; L->pad_step = 57; L->pad_w = 53; L->pad_y0 = 26; L->pad_gap = 4;
        {
            int32_t h = (gh - 26 - 18) / 4;
            L->pad_h = h < 22 ? 22 : h > 49 ? 49 : h;
        }
        L->latch_x = 176; L->latch_y = 5; L->latch_w = 54; L->latch_h = 15;
        L->panic_x = 392; L->panic_y = 5; L->panic_w = 78; L->panic_h = 16;
        L->row_x = 248; L->row_w = 222; L->row_y0 = 26; L->row_gap = 4;
        {
            int32_t h = (gh - 104) / 4;
            L->row_h = h < 22 ? 22 : h > 33 ? 33 : h;
        }
        L->mute_x = 274; L->solo_x = 311; L->btn_w = 34; L->btn_h = 13;
    }
}
static int layer_fx_touch_in(int32_t rx, int32_t ry, int32_t x0, int32_t y0, int32_t w, int32_t h)
{
    return rx >= x0 && rx < x0 + w && ry >= y0 && ry < y0 + h;
}
static void lfw_pad_name(int32_t px, int32_t py, int32_t pw, int32_t ph, uint32_t e, uint16_t ink, uint16_t fill)
{
    const char *nm;
    char l1[12], l2[12];
    uint32_t i = 0u, sp = 0xFFFFFFFFu;
    int32_t hd_p = (ph >= 60);
    if (e >= PF_NFX) {
        cv_text_in(px + 2, py + (hd_p ? (ph - AF_S.h) / 2 + 6 : (ph >= 38 ? 22 : 13)), pw - 4, &AF_S, "--", ink, fill);
        return;
    }
    if (ph < 38) {
        cv_text_in(px + 2, py + 15, pw - 4, &AF_S, PF_CELL[e], ink, fill);
        return;
    }
    nm = PF_NAME[e];
    while (nm[i] && i < 11u) {
        if (nm[i] == ' ') {
            sp = i;
            break;
        }
        l1[i] = nm[i];
        i++;
    }
    l1[i] = 0;
    if (sp != 0xFFFFFFFFu && nm[sp + 1u]) {
        str_cpy(l2, nm + sp + 1u, sizeof l2);
        cv_text_in(px + 2, py + (hd_p ? 30 : 18), pw - 4, &AF_S, l1, ink, fill);
        cv_text_in(px + 2, py + (hd_p ? 52 : 31), pw - 4, &AF_S, l2, ink, fill);
    } else {
        cv_text_in(px + 2, py + (hd_p ? 40 : 24), pw - 4, &AF_S, nm, ink, fill);
    }
}
static void layer_fx_wide(void)
{
    static const char *const SEND_TAG[4] = {"D", "C", "E", "R"};
    int32_t sw = (int32_t)(ul_lay.scr_w ? ul_lay.scr_w : UI_W);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
    lfw_lay_t L;
    uint32_t held = perf_kill ? 0u : (perf_held | perf_latched), act = perf_act, ok = perf_avail();
    uint32_t ed = fx_key_held() ? key_place(fx_key_held() - 1u) : PF_KEYS;
    uint32_t p, ti, s;
    int32_t desc_y, desc_h;
    uint32_t act_cnt = 0u, top_fx = PF_N;
    int any_macro = (perf_k[0] | perf_k[1] | perf_k[2] | perf_k[3]) != 0;
    lfw_calc(&L, sw, gh);

    /* Left Pane: Header + LATCH badge + 4x4 Punch-In FX pads */
    cv_text_on(L.hd ? 12 : 8, L.hd ? 10 : 7, L.hd ? &AF_M : &AF_S, "PUNCH-IN FX", T_THEME, T_SURF);
    {
        uint16_t lfill = perf_latch_on ? T_ACCENT : T_RAISE;
        uint16_t link = perf_latch_on ? T_INK : T_TEXT;
        cv_rrect(L.latch_x, L.latch_y, L.latch_w, L.latch_h, 3, lfill, T_SURF);
        cv_text_in(L.latch_x, L.latch_y + (L.latch_h - AF_S.h) / 2, L.latch_w, &AF_S,
                   perf_latch_on ? "LATCH" : "HOLD", link, lfill);
    }
    cv_rect(L.hd ? 12 : 8, L.hd ? 38 : 22, L.half - (L.hd ? 24 : 16), 1, T_RAISE);

    for (p = 0u; p < PF_KEYS; p++) {
        uint32_t e = perf_map[p];
        uint32_t st = p == ed ? LS_SEL : e >= PF_NFX || !((ok >> e) & 1u) ? LS_DIM
                    : !((held >> e) & 1u) ? LS_OFF : ((act >> e) & 1u) ? LS_HELD : LS_WAIT;
        uint32_t alt = ((st == LS_OFF || st == LS_DIM) && (p & 1u)) ? LS_ALT : 0u;
        int32_t px = L.pad_x0 + L.pad_step * (int32_t)(p % 4u);
        int32_t py = L.pad_y0 + (L.pad_h + L.pad_gap) * (int32_t)(p / 4u);
        uint16_t ink, fill;
        char n[4];
        n[0] = W_NOTE[p % 16u];
        n[1] = (char)('3' + (p >= 4u) + (p >= 11u));
        n[2] = 0;
        if (st == LS_HELD) {
            act_cnt++;
            if (top_fx == PF_N) top_fx = e;
            cv_frame(px - 1, py - 1, L.pad_w + 2, L.pad_h + 2, T_ACCENT);
        } else if (st == LS_WAIT || st == LS_SEL) {
            if (top_fx == PF_N && st == LS_WAIT) top_fx = e;
            cv_frame(px - 1, py - 1, L.pad_w + 2, L.pad_h + 2, T_THEME);
        }
        fill = lc_box(px, py, L.pad_w, L.pad_h, lc_fill(st | alt, &ink));
        if (st == LS_HELD)
            cv_frame(px + 1, py + 1, L.pad_w - 2, L.pad_h - 2, ink);
        cv_text_on(px + 5, py + (L.hd ? 5 : 3), &AF_S, n, (st == LS_OFF || st == LS_DIM) ? T_MID : ink, fill);
        if (st == LS_HELD || st == LS_WAIT || st == LS_SEL)
            cv_text_r(px + L.pad_w - 5, py + (L.hd ? 5 : 3), &AF_S, st == LS_HELD ? "ON" : st == LS_SEL ? "ED" : "..", ink, fill);
        lfw_pad_name(px, py, L.pad_w, L.pad_h, e, ink, fill);
    }

    /* Right Pane: Track Mute/Solo, Live Send Meters, ALL FX OFF Panic, Description/Intensity */
    cv_text_on(L.rx0, L.hd ? 10 : 7, L.hd ? &AF_M : &AF_S, "TRACKS & SENDS", T_THEME, T_SURF);
    {
        int panic_hot = !perf_kill && ((held & ~PF_MUTE) != 0u || any_macro);
        uint16_t pfill = panic_hot ? T_REC : T_RAISE;
        uint16_t pink = panic_hot ? T_INK : T_TEXT;
        cv_rrect(L.panic_x, L.panic_y, L.panic_w, L.panic_h, 3, pfill, T_SURF);
        cv_text_in(L.panic_x, L.panic_y + (L.panic_h - AF_S.h) / 2, L.panic_w, &AF_S, "ALL FX OFF", pink, pfill);
    }
    cv_rect(L.rx0, L.hd ? 38 : 22, L.rw, 1, T_RAISE);

    for (uint32_t k = 0u; k < 4u; k++) {
        ti = ui_bank_trk(k);
        int32_t ry = L.row_y0 + (int32_t)k * (L.row_h + L.row_gap);
        int muted = trk[ti].p[P_MUTE] != 0 || ((held >> (PF_M1 + ti)) & 1u) != 0u;
        int soloed = ((perf_solo >> ti) & 1u) != 0u;
        int sel = (ti == (song.sel % NTRK));
        uint16_t rbg = sel ? T_RAISE : T_BG;
        uint16_t tc = muted ? T_DIM : T_TRK(ti);
        char tlbl[4];
        tlbl[0] = 'T'; tlbl[1] = (char)('1' + ti); tlbl[2] = 0;
        cv_rrect(L.row_x, ry, L.row_w, L.row_h, 3, rbg, T_SURF);
        cv_rect(L.row_x, ry + 2, 3, L.row_h - 4, tc);
        cv_text_on(L.row_x + 8, ry + (L.hd ? 6 : 3), &AF_S, tlbl, tc, rbg);
        {
            uint16_t mfill = muted ? T_KEY : T_SURF;
            uint16_t mink = muted ? T_INK : T_MID;
            uint16_t sfill = soloed ? T_ACCENT : T_SURF;
            uint16_t sink = soloed ? T_BG : T_MID;
            int32_t by = ry + (L.hd ? 5 : 3);
            cv_rrect(L.mute_x, by, L.btn_w, L.btn_h, 2, mfill, rbg);
            cv_text_in(L.mute_x, by + (L.btn_h - AF_S.h) / 2, L.btn_w, &AF_S, "MUTE", mink, mfill);
            cv_rrect(L.solo_x, by, L.btn_w, L.btn_h, 2, sfill, rbg);
            cv_text_in(L.solo_x, by + (L.btn_h - AF_S.h) / 2, L.btn_w, &AF_S, "SOLO", sink, sfill);
        }
        cv_text_r(L.row_x + L.row_w - 6, ry + (L.hd ? 6 : 3), &AF_S,
                  eng_abbr(ENGINES[trk[ti].eng_req % NENGINES]->name), muted ? T_DIM : T_MID, rbg);
        if (L.row_h >= 28) {
            int32_t mstep = (L.row_w - 14) / 4;
            int32_t b_off = L.hd ? 18 : 12;
            int32_t b_max = L.hd ? (mstep - 24) : 35;
            int32_t my = ry + (L.hd ? 34 : 18);
            int32_t bh = L.hd ? 9 : 7;
            for (s = 0u; s < 4u; s++) {
                int32_t mx = L.row_x + 8 + (int32_t)s * mstep;
                int32_t raw = trk[ti].p[P_DIST + s];
                int throw_on = (s == 2u && ((act >> PF_ETHR) & 1u)) || (s == 3u && ((act >> PF_RTHR) & 1u));
                int32_t v = throw_on ? 127 : clamp(raw, 0, 127);
                int32_t fw = v ? clamp(v * b_max / 127, 2, b_max) : 0;
                uint16_t mc = throw_on ? T_ACCENT : (s == 0u ? T_THEME : T_TRK(ti));
                cv_text_on(mx, my, &AF_S, SEND_TAG[s], v ? T_TEXT : T_DIM, rbg);
                cv_rect(mx + b_off, my + (AF_S.h - bh) / 2, b_max, bh, T_SURF);
                if (fw > 0)
                    cv_rect(mx + b_off, my + (AF_S.h - bh) / 2, fw, bh, muted ? T_DIM : mc);
            }
        }
    }

    desc_y = L.row_y0 + 4 * (L.row_h + L.row_gap);
    desc_h = gh - desc_y - (L.hd ? 8 : 6);
    if (desc_h >= 34) {
        char dbuf[36], pct[16];
        int32_t m0 = perf_k[0] < 0 ? -perf_k[0] : perf_k[0];
        int32_t m1 = perf_k[1], m2 = perf_k[2], m3 = 100 - perf_k[3];
        int32_t inten = m0 > m1 ? m0 : m1;
        if (m2 > inten) inten = m2;
        if (top_fx < PF_NFX && m3 > inten) inten = m3;
        if (top_fx < PF_NFX && inten < 50) inten = 75;
        inten = clamp(inten, 0, 100);
        cv_rrect(L.row_x, desc_y, L.row_w, desc_h, 4, T_BG, T_SURF);
        if (fx_key_held()) {
            uint32_t kp = key_place(fx_key_held() - 1u);
            uint32_t ke = perf_map[kp];
            str_cpy(dbuf, "ASSIGN: ", sizeof dbuf);
            str_cpy(dbuf + 8, PF_NAME[ke < PF_NFX ? ke : PF_NFX], sizeof dbuf - 8);
        } else if (perf_kill) {
            str_cpy(dbuf, "FX KILLED (MENU/DLG)", sizeof dbuf);
        } else if (top_fx < PF_NFX) {
            str_cpy(dbuf, "FX: ", sizeof dbuf);
            str_cpy(dbuf + 4, PF_NAME[top_fx], sizeof dbuf - 4);
            if (act_cnt > 1u) {
                str_cpy(dbuf + str_len(dbuf), " +", sizeof dbuf - str_len(dbuf));
                fmt_int(dbuf + str_len(dbuf), (int32_t)(act_cnt - 1u));
            }
        } else {
            str_cpy(dbuf, "HOLD OR TAP PAD", sizeof dbuf);
        }
        cv_free_text(L.row_x + 8, desc_y + (L.hd ? 6 : 4), &AF_S, dbuf,
                     top_fx < PF_NFX ? T_ACCENT : T_TEXT, T_BG, L.row_w - 16);
        if (desc_h >= 48) {
            int32_t bar_w = L.row_w - 16;
            int32_t y_p = desc_y + (L.hd ? 30 : 20);
            int32_t y_b = desc_y + desc_h - (L.hd ? 16 : 12);
            str_cpy(pct, "FLT ", sizeof pct);
            fmt_int(pct + 4, perf_k[0]);
            str_cpy(pct + str_len(pct), "  THR ", sizeof pct - str_len(pct));
            fmt_int(pct + str_len(pct), perf_k[2]);
            cv_text_on(L.row_x + 8, y_p, &AF_S, pct, T_MID, T_BG);
            fmt_int(pct, inten);
            str_cpy(pct + str_len(pct), "%", sizeof pct - str_len(pct));
            cv_text_r(L.row_x + L.row_w - 8, y_p, &AF_S, pct, inten ? T_TEXT : T_DIM, T_BG);
            cv_rect(L.row_x + 8, y_b, bar_w, L.hd ? 10 : 8, T_SURF);
            if (inten > 0) {
                int32_t iw = clamp(inten * bar_w / 100, 4, bar_w);
                cv_rect(L.row_x + 8, y_b, iw, L.hd ? 10 : 8, top_fx < PF_NFX ? T_ACCENT : T_THEME);
            }
        }
    }
}

static int layer_fx_touch(uint32_t kind, int32_t x, int32_t y)
{
    static int8_t lfw_touch_pad = -1;
    int32_t sw = (int32_t)(ul_lay.scr_w ? ul_lay.scr_w : 480u);
    int32_t gy = (int32_t)(ul_lay.graph_y ? ul_lay.graph_y : Y_GRAPH);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
    int32_t rx = x - (int32_t)ul_lay.graph_x;
    int32_t ry = y - gy;
    lfw_lay_t L;
    uint32_t p, ti;

    if (sw < 480)
        return 0;
    lfw_calc(&L, sw, gh);
    if (kind == 2u || kind == 3u) { /* UP or CANCEL */
        if (lfw_touch_pad >= 0) {
            uint32_t e = perf_map[(uint32_t)lfw_touch_pad];
            if (!perf_latch_on && e < PF_NFX)
                perf_press(e, 0);
            lfw_touch_pad = -1;
            ui.force = 1;
            return 1;
        }
        return 0;
    }
    if (kind != 0u) /* MOVE: keep pad held until UP */
        return lfw_touch_pad >= 0 ? 1 : 0;
    if (rx < 0 || rx >= sw || ry < 0 || ry >= gh)
        return 0;

    if (layer_fx_touch_in(rx, ry, L.latch_x, L.latch_y, L.latch_w, L.latch_h)) {
        perf_latch_on = (uint8_t)!perf_latch_on;
        ui_message(perf_latch_on ? "FX LATCH ON" : "FX HOLD MODE");
        ui.force = 1;
        return 1;
    }
    if (layer_fx_touch_in(rx, ry, L.panic_x, L.panic_y, L.panic_w, L.panic_h)) {
        perf_held = 0u;
        perf_latched = 0u;
        perf_solo = 0u;
        perf_k[0] = perf_k[1] = perf_k[2] = perf_k[3] = 0;
        lfw_touch_pad = -1;
        ui_message("FX ALL OFF");
        ui.force = 1;
        return 1;
    }
    for (p = 0u; p < PF_KEYS; p++) {
        int32_t px = L.pad_x0 + L.pad_step * (int32_t)(p % 4u);
        int32_t py = L.pad_y0 + (L.pad_h + L.pad_gap) * (int32_t)(p / 4u);
        if (layer_fx_touch_in(rx, ry, px, py, L.pad_w, L.pad_h)) {
            uint32_t e = perf_map[p];
            if (e < PF_NFX && ((perf_avail() >> e) & 1u)) {
                perf_press(e, 1);
                lfw_touch_pad = (int8_t)p;
                ui.force = 1;
            }
            return 1;
        }
    }
    for (uint32_t k = 0u; k < 4u; k++) {
        ti = ui_bank_trk(k);
        int32_t rry = L.row_y0 + (int32_t)k * (L.row_h + L.row_gap);
        if (layer_fx_touch_in(rx, ry, L.mute_x, rry + (L.hd ? 5 : 3), L.btn_w, L.btn_h)) {
            trk[ti].p[P_MUTE] = trk[ti].p[P_MUTE] ? 0 : 1;
            ui.force = 1;
            return 1;
        }
        if (layer_fx_touch_in(rx, ry, L.solo_x, rry + (L.hd ? 5 : 3), L.btn_w, L.btn_h)) {
            perf_solo ^= (uint8_t)(1u << ti);
            ui.force = 1;
            return 1;
        }
        if (layer_fx_touch_in(rx, ry, L.row_x, rry, L.row_w, L.row_h)) {
            if (!chain_busy())
                track_select(ti);
            ui.force = 1;
            return 1;
        }
    }
    return 1;
}

#if FELUCCA_UNLEASHED
static int layer_hold_edit_touch(uint32_t kind, int32_t x, int32_t y);
static int layer_glo_touch(uint32_t kind, int32_t x, int32_t y);
static int layer_scl_touch(uint32_t kind, int32_t x, int32_t y);
static int layer_seq_touch(uint32_t kind, int32_t x, int32_t y);
static int layer_rec_touch(uint32_t kind, int32_t x, int32_t y);
#endif
static int layer_touch(uint32_t kind, int32_t x, int32_t y)
{
    if (ui.layer == LAYER_FX)
        return layer_fx_touch(kind, x, y);
#if FELUCCA_UNLEASHED
    if (ui.layer == LAYER_EDIT)
        return layer_hold_edit_touch(kind, x, y);
    if (ui.layer == LAYER_GLO)
        return layer_glo_touch(kind, x, y);
    if (ui.layer == LAYER_SCL)
        return layer_scl_touch(kind, x, y);
    if (ui.layer == LAYER_SEQ)
        return layer_seq_touch(kind, x, y);
    if (ui.layer == LAYER_REC)
        return layer_rec_touch(kind, x, y);
#endif
    return 0;
}
#endif
static void layer_glo(void)
{
    uint32_t e;
    char n[3] = {0, 0, 0};
    for (e = 0; e < 4u; e++) {                        /* F3 .. B3: SOLO while held */
        uint32_t ti = ui_bank_trk(e);
        n[0] = W_NOTE[e];
        lcell(LC_X(e), 4, LC_H, n, trk_icon(ti, 0), 0, "SOLO", (perf_solo >> ti) & 1u ? LS_HELD : LS_OFF, 1);
    }
    n[0] = 'C';
    lcell(LC_X(0), 50, LC_H, n, ICON_MUTE, 0, "ALL", LS_OFF, 0);   /* (unmute all) */
    n[0] = 'D';
    lcell(LC_X(1), 50, LC_H, n, ICON_MIDI, 0, "LEARN", ui.ml.on ? LS_SEL : LS_OFF, 0);   /* (MIDI LEARN, 1.5) */
    n[0] = 'E';
    lcell(LC_X(2), 50, LC_H, n, ICON_STEPS, 0, "FILL", seq_fill ? LS_HELD : LS_OFF, 1);   /* (FILL while held, 1.5.5) */
    n[0] = 'F';
    lcell(LC_X(3), 50, LC_H, n, ICON_TEMPO, 0, "TAP", song.g[G_CLOCK] ? LS_DIM : LS_OFF, 0);
    for (e = 0; e < 4u; e++) {                        /* the black keys 1..4: MUTE, latched */
        uint32_t ti = ui_bank_trk(e);
        bnote(n, e);
        lcell(LC_X(e), LM_Y, LM_H, n, ICON_MUTE, trk_icon(ti, 0), 0, trk[ti].p[P_MUTE] ? LS_MUTE : LS_OFF, 0);
    }
}
static void layer_scl(void)                             /* KNOB 2's scales, 4 x 4, the one now selected */
{
    uint32_t i, sc = (uint32_t)TSEL->p[P_SCALE];
    for (i = 0; i < 16u && i <= (uint32_t)TP[P_SCALE].max; i++) {
        int32_t x = LC_X(i % 4u), y = 4 + 29 * (int32_t)(i / 4u);
        uint16_t ink, fill = lc_fill(i == sc ? LS_SEL : LS_OFF, &ink);
        fill = lc_box(x, y, LC_W, 25, fill);
        GFX_HOOK_ALIGN(x, y, x + LC_W, y + 25, AL_HV, "scale cell name centred");
        cv_text_in(x, y + CAP_IN(S, 25), LC_W, &AF_S, TP[P_SCALE].names[i], ink, fill);
    }
}
/* 1.4.1: the engine's quick actions (black keys 1..n) in a row of n cells under the engines, 18 px high, 4 px apart
 * (8: 25 px, as SEQ TOOLS' lanes; 11: 17 px): the name; SET EQ_SHOW_MUTE: off a muted track's KEY; a HOLD one's
 * corner triangle */
static void eqa_row(uint32_t n)
{
    uint32_t i, w = (228u - 4u * (n - 1u)) / n;
    for (i = 0; i < n; i++) {
        const eqa_t *a = eqa_of(TSEL, i);
        uint32_t on = a->on(TSEL, a->arg) != 0u, st = a->show == EQ_SHOW_MUTE ? (on ? LS_OFF : LS_MUTE)
                    : on ? (a->kind == LK_HOLD ? LS_HELD : LS_SEL) : LS_OFF;
        int32_t x = 6 + (int32_t)((w + 4u) * i), j;
        uint16_t ink, fill = lc_box(x, 100, (int32_t)w, 18, lc_fill(st, &ink));
        GFX_HOOK_ALIGN(x, 100, x + (int32_t)w, 118, AL_HV, "edit quick action cell name centred");
        cv_text_in(x, 100 + CAP_IN(S, 18), (int32_t)w, &AF_S, a->name(TSEL, a->arg), ink, fill);
        for (j = 0; a->kind == LK_HOLD && j < 4; j++)
            cv_rect(x + (int32_t)w - 7 + j, 102 + j, 4 - j, 1, ink);
    }
}
#if FELUCCA_UNLEASHED
typedef struct {
    int32_t hd, pw;
    int32_t tab_x0, tab_step, tab_w, tab_y, tab_h;
    int32_t cx0, cstep, cw, cy0, rstep, ch;
    int32_t ay, ah, init_w, clean_x, info_x, info_w;
    int32_t y_eq, eq_h, eq_w_all;
} lew_lay_t;

static void lew_calc(lew_lay_t *L, int32_t sw, int32_t gh)
{
    L->hd = (sw >= 640 && gh >= 240);
    L->pw = sw;
    if (L->hd) {
        L->tab_x0 = 10; L->tab_step = 98; L->tab_w = 94; L->tab_y = 8; L->tab_h = 30;
        L->cx0 = 12; L->cstep = 196; L->cw = 188; L->cy0 = 48; L->rstep = 56; L->ch = 48;
        L->ay = 278; L->ah = 38; L->init_w = 188; L->clean_x = 208; L->info_x = 404; L->info_w = L->pw - 12 - L->info_x;
        L->y_eq = 330; L->eq_h = 68; L->eq_w_all = L->pw - 24;
    } else {
        L->tab_x0 = 6; L->tab_step = 59; L->tab_w = 56; L->tab_y = 6; L->tab_h = 20;
        L->cx0 = 8; L->cstep = 117; L->cw = 113; L->cy0 = 30; L->rstep = 33; L->ch = 29;
        L->ay = 165; L->ah = 22; L->init_w = 113; L->clean_x = 125; L->info_x = 242; L->info_w = 230;
        L->y_eq = 192; L->eq_h = 28; L->eq_w_all = 464;
    }
}

static void layer_edit_wide(void)
{
    static const char *const FAM_TABS[UL_EFAM_N] = {"1:HYB", "2:VA", "3:FM", "4:PHY", "5:SMP", "6:BIO", "7:MOD", "8:EXP"};
    int32_t sw = (int32_t)(ul_lay.scr_w ? ul_lay.scr_w : UI_W);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
    lew_lay_t L;
    uint32_t f = ul_edit_fam_idx(), fs = ul_edit_fam_start(f), fc = ul_edit_fam_count(f);
    uint32_t cur_eng = TSEL->eng_req % NENGINES, cur_fam = ul_efam_of_eng(cur_eng);
    uint32_t i, na = eqa_count(TSEL);
    lew_calc(&L, sw, gh);
    for (i = 0; i < UL_EFAM_N; i++) {
        int32_t tx = L.tab_x0 + (int32_t)i * L.tab_step;
        uint32_t st = i == f ? LS_SEL : i == cur_fam ? LS_WAIT : LS_OFF;
        uint16_t ink, fill = lc_box(tx, L.tab_y, L.tab_w, L.tab_h, lc_fill(st, &ink));
        cv_text_in(tx, L.tab_y + CAP_IN(S, L.tab_h), L.tab_w, &AF_S, FAM_TABS[i], ink, fill);
    }
    for (i = 0; i < fc && (fs + i) < NENG_SHOWN; i++) {
        int32_t col = (int32_t)(i % 4u), row = (int32_t)(i / 4u);
        int32_t cx = L.cx0 + col * L.cstep, cy = L.cy0 + row * L.rstep;
        uint32_t ev = eng_vis(fs + i);
        const engine_t *en = ENGINES[ev % NENGINES];
        uint32_t st = ev == cur_eng ? LS_SEL : (i & 1u) ? (LS_OFF | LS_ALT) : LS_OFF;
        uint16_t ink, fill = lc_box(cx, cy, L.cw, L.ch, lc_fill(st, &ink));
        cv_icon_in(cx + 6, cy, 0, L.ch, L.hd ? 16 : 12, engine_icon(en->name), ink, fill);
        cv_free_text(cx + (L.hd ? 26 : 19), cy + CAP_IN(S, L.ch), &AF_S, en->name, ink, fill, L.cw - (L.hd ? 32 : 23));
    }
    {
        uint16_t ink, fill = lc_box(L.cx0, L.ay, L.init_w, L.ah, lc_fill(chain_busy() ? LS_DIM : LS_OFF, &ink));
        cv_icon_in(L.cx0 + 6, L.ay, 0, L.ah, 12, ICON_X_WARN, ink, fill);
        cv_text_in(L.cx0 + 20, L.ay + CAP_IN(S, L.ah), L.init_w - 24, &AF_S, "INIT", ink, fill);
        fill = lc_box(L.clean_x, L.ay, L.init_w, L.ah, lc_fill(chain_busy() ? LS_DIM : LS_OFF, &ink));
        cv_text_in(L.clean_x, L.ay + CAP_IN(S, L.ah), L.init_w, &AF_S, "CLEAN", ink, fill);
        fill = lc_box(L.info_x, L.ay, L.info_w, L.ah, lc_fill(LS_OFF, &ink));
        {
            char info[40];
            str_cpy(info, ENGINES[cur_eng]->name, sizeof info);
            str_cpy(info + str_len(info), " (", sizeof info - str_len(info));
            fmt_int(info + str_len(info), (int32_t)(eng_rank(cur_eng) + 1u));
            str_cpy(info + str_len(info), "/", sizeof info - str_len(info));
            fmt_int(info + str_len(info), (int32_t)NENG_SHOWN);
            str_cpy(info + str_len(info), ") [K4] FAM", sizeof info - str_len(info));
            cv_text_in(L.info_x + 4, L.ay + CAP_IN(S, L.ah), L.info_w - 8, &AF_S, info, T_MID, fill);
        }
    }
    if (na) {
        int32_t g = L.hd ? 8 : 4;
        uint32_t w = ((uint32_t)L.eq_w_all - (uint32_t)g * (na - 1u)) / na;
        for (i = 0; i < na; i++) {
            const eqa_t *a = eqa_of(TSEL, i);
            uint32_t on = a->on(TSEL, a->arg) != 0u, st = a->show == EQ_SHOW_MUTE ? (on ? LS_OFF : LS_MUTE)
                        : on ? (a->kind == LK_HOLD ? LS_HELD : LS_SEL) : LS_OFF;
            int32_t ax = L.cx0 + (int32_t)((w + (uint32_t)g) * i), j;
            uint16_t ink, fill = lc_box(ax, L.y_eq, (int32_t)w, L.hd ? 56 : 26, lc_fill(st, &ink));
            cv_text_in(ax, L.y_eq + CAP_IN(S, L.hd ? 56 : 26), (int32_t)w, &AF_S, a->name(TSEL, a->arg), ink, fill);
            for (j = 0; a->kind == LK_HOLD && j < 4; j++)
                cv_rect(ax + (int32_t)w - 7 + j, L.y_eq + 2 + j, 4 - j, 1, ink);
        }
    } else {
        const engine_t *en = ENGINES[cur_eng];
        uint32_t total = 0, cur = eng_list_pos(&total), u = user_of(TSEL);
        uint16_t ink, fill = lc_box(L.cx0, L.y_eq, L.eq_w_all, L.eq_h, lc_fill(LS_OFF, &ink));
        char s[56], tag[8], nm[UL_PNAME_MAX];
        if (u < UP_SLOTS) {
            up_slot_label(tag, u);
            up_name(u, nm);
        } else {
            fmt_int(tag, (int32_t)(cur + 1u));
            if (trk_init_flag[song.sel % NTRK])
                str_cpy(nm, "INIT", sizeof nm);
            else
                str_cpy(nm, en->npresets ? en->presets[TSEL->preset % en->npresets].name : "PRESET", sizeof nm);
        }
        str_cpy(s, tag, sizeof s);
        str_cpy(s + str_len(s), "  ", sizeof s - str_len(s));
        str_cpy(s + str_len(s), nm, sizeof s - str_len(s));
        cv_text_on(L.cx0 + 12, L.y_eq + (L.eq_h - AF_M.h) / 2, &AF_M, s, T_TEXT, fill);
        cv_icon_in(L.cx0 + L.eq_w_all - 28, L.y_eq, 0, L.eq_h, L.hd ? 16 : 12,
                   ICON_X_STAR, preset_favorite() ? T_ACCENT : T_DIM, fill);
        cv_text_r(L.cx0 + L.eq_w_all - 34, L.y_eq + (L.eq_h - AF_S.h) / 2, &AF_S, "HOLD [K1-K4]", T_DIM, fill);
        (void)total;
    }
}
#endif
static void layer_edit(void)                            /* the engines from F3, INIT next (LY_INIT), CLEAN INIT after */
{                                                        /* it (1.5.5), the sound under them (cells show the engine's
                                                         * icon, not the key's note) */
    uint32_t n = NENG_SHOWN < LY_INIT ? NENG_SHOWN : LY_INIT, cells = n + 2u, i, h = cells > 12u ? 20u : 28u;   /* 4 rows of 20: 8 px clear above the sound row */
    uint32_t na = eqa_count(TSEL);
    for (i = 0; i < cells; i++) {
        int32_t x = LC_X(i % 4u), y = 4 + (int32_t)(h + 4u) * (int32_t)(i / 4u);
        const engine_t *en = ENGINES[eng_vis(i) % NENGINES];
        if (i < n)
            lcell(x, y, (int32_t)h, 0, engine_icon(en->name), 0, h > 24u ? en->name : eng_abbr(en->name),
                  eng_vis(i) == TSEL->eng_req % NENGINES ? LS_SEL : LS_OFF, 0);
        else
            lcell(x, y, (int32_t)h, 0, i == n ? ICON_X_WARN : ICON_COUNT, 0, i == n ? "INIT" : "CLEAN",   /* (CLEAN: no
                                                                                    * icon, the word fills the cell) */
                  chain_busy() ? LS_DIM : LS_OFF, 0);
    }
    if (na)                                             /* the black keys' quick actions in the sound's place (KNOB 2 */
        eqa_row(na);                                    /* still shows its number) */
    else
        engine_sound_row(104);
}

/* SEQ TOOLS: the white keys' tools, 4 a row from F3 (the whole sequence; RANDOM COOK BEAT; the lane's), on a DRUM
 * track the lanes of black keys 1..8 under them (the selected one: the selection's fill). A melodic track: the two
 * rows of the sequence's tools only */
static const uint8_t TL_ICON[TL_N] = {ICON_CLEAR, ICON_X_REVERSE, ICON_X_LEFT, ICON_X_RIGHT, ICON_PROB, ICON_W_SH,
    ICON_DRUM, ICON_PULSE, ICON_CLEAR, ICON_X_REVERSE, ICON_STEPS, ICON_PROB, ICON_LENGTH, ICON_DIVISION};
static const char *const TL_NAME[TL_N] = {"CLEAR", "REVERSE", "SHIFT", "SHIFT", "RANDOM", "COOK", "BEAT", "EUCLID",
    "CLR", "REV", "FILL", "RND", "DOUBLE", "HALF"};
/* EUCLID open (1.5.5): its cycle as cells, 16 a row (up to 4 rows), the hits filled; past it, inside LEN, the cells
 * of its repeats faint (DRUM: the lanes' row under them as always) */
static void layer_euclid(void)
{
    uint32_t len = tl_len(TSEL), base = (ui.cursor / 64u) * 64u, vis = len > base ? len - base : 0u;
    uint32_t i, rows, h;
    if (vis > 64u)
        vis = 64u;
    rows = (vis + 15u) / 16u;
    h = rows > 3u ? 16u : 22u;
    for (i = 0; i < vis; i++) {
        uint32_t st = base + i;
        int32_t x = 8 + 14 * (int32_t)(i % 16u), y = 6 + (int32_t)(h + 2u) * (int32_t)(i / 16u);
        uint16_t c = eu_hit(st) ? (st < eu.steps ? T_THEME : T_MID) : T_RAISE;
        cv_rrect(x, y, 12, (int32_t)h, 2, c, T_SURF);
    }
}
static void layer_seq(void)
{
    uint32_t p, st = chain_busy() ? LS_DIM : LS_OFF, drum = (uint32_t)drum_track(TSEL);
    char nm[12];
    if (eu.on)
        layer_euclid();
    for (p = 0; p < TL_DOUBLE && !eu.on; p++) {
        if (!tl_cell(TSEL, p))
            continue;
        str_cpy(nm, TL_NAME[p], sizeof nm);
        if (p >= TL_LCLR) {                             /* the lane's: "CLR BD" */
            str_cpy(nm + str_len(nm), " ", 2);
            str_cpy(nm + str_len(nm), drum_lane_abbr(TSEL, ui.lane), sizeof nm - str_len(nm));
        }
        lcell(LC_X(p % 4u), 4 + 32 * (int32_t)(p / 4u), 28, "", TL_ICON[p], 0, nm, (p == ly_seq_sel) ? LS_SEL : st, 0);
    }
    for (p = 0; drum && p < NLANE; p++) {               /* the lanes (black keys 1..8): 8 cells of 18 px, 2 px apart */
        int32_t x = 6 + 20 * (int32_t)p;
        uint16_t ink, fill = lc_box(x, 100, 18, 18, lc_fill(p == ui.lane % NLANE ? LS_SEL : LS_OFF, &ink));
        GFX_HOOK_ALIGN(x, 100, x + 18, 118, AL_HV, "tools lane cell name centred");
        cv_text_in(x, 100 + CAP_IN(S, 18), 18, &AF_S, drum_lane_abbr(TSEL, p), ink, fill);
    }
    for (p = TL_DOUBLE; !eu.on && p < TL_N; p++) {     /* 1.5.5: D5 DOUBLE (x2), E5 HALF (/2) at the row's end, */
        int32_t x = 168 + 35 * (int32_t)(p - TL_DOUBLE);   /* 31 px each (the lanes' row: no room for their names) */
        uint16_t ink, fill = lc_box(x, 100, 31, 18, lc_fill(st, &ink));
        GFX_HOOK_ALIGN(0, 100, 0, 118, AL_V, "tools resize cell on its middle");
        cv_text_in(x, 100 + CAP_IN(S, 18), 31, &AF_S, p == TL_DOUBLE ? "x2" : "/2", ink, fill);
    }
}

/* REC: a row a key (26 px, 4 apart): the key's cell (its note, icon and name), then CLEAR's track and what it holds,
 * or the setting's three values, the one now with the selection's fill (as MENU > AUDIO steps them) */
#define LR_KW 78                                         /* the key's cell; the values 46 px each: x 6 .. 234 */
#define LR_VW 46
#define LR_H 26
static void layer_rec(void)
{
    uint32_t r, v;
    char b[16];
    for (r = 0; r < 4u; r++) {
        int32_t y = 4 + (LR_H + 4) * (int32_t)r, x = 6, vx = 6 + LR_KW + 4;
        uint32_t dim = r == 0u && (chain_busy() || !rec_clearable());
        uint16_t ink, fill = lc_box(x, y, LR_KW, LR_H, lc_fill(dim ? LS_DIM : LS_OFF, &ink));
        GFX_HOOK_ALIGN(0, y, 0, y + LR_H, AL_V, "rec layer key cell on its middle");
        cv_icon_in(x + 8, y, 0, LR_H, 12, r ? RL_ICON[r - 1u] : ICON_CLEAR, ink, fill);
        GFX_HOOK_ALIGN(0, y, 0, y + LR_H, AL_V, "rec layer key cell on its middle");
        cv_text_r(x + LR_KW - 6, y + CAP_IN(S, LR_H), &AF_S, r ? RL_LABEL[r - 1u] : "CLEAR", ink, fill);
        if (r == 0u) {                                   /* "T2 SEQUENCE" / "T2 EMPTY" (a song playing: why not) */
            int32_t w = 234 - vx;
            b[0] = 'T';
            b[1] = (char)('1' + song.sel);
            str_cpy(b + 2, rec_clearable() ? " SEQUENCE" : " EMPTY", sizeof b - 2);
            if (chain_busy())
                str_cpy(b, "STOP TO EDIT", sizeof b);
            fill = lc_box(vx, y, w, LR_H, lc_fill(dim ? LS_DIM : LS_OFF, &ink));
            GFX_HOOK_ALIGN(vx, y, vx + w, y + LR_H, AL_HV, "rec layer clear cell centred");
            cv_text_in(vx, y + CAP_IN(S, LR_H), w, &AF_S, b, ink, fill);
            continue;
        }
        for (v = 0; v < 3u; v++, vx += LR_VW + 4) {
            fill = lc_box(vx, y, LR_VW, LR_H, lc_fill(v == rp_get(RL_F[r - 1u]) ? LS_SEL : LS_OFF, &ink));
            GFX_HOOK_ALIGN(vx, y, vx + LR_VW, y + LR_H, AL_HV, "rec layer value cell centred");
            cv_text_in(vx, y + CAP_IN(S, LR_H), LR_VW, &AF_S, rl_name(r - 1u, v), ink, fill);
        }
    }
}

#if FELUCCA_UNLEASHED
/* ---------------------------------------- 480x360 Dual-Pane Quick Layers --- */
static int layer_wide_in(int32_t rx, int32_t ry, int32_t x, int32_t y, int32_t w, int32_t h)
{
    return rx >= x && rx < x + w && ry >= y && ry < y + h;
}

static int layer_hold_edit_touch(uint32_t kind, int32_t x, int32_t y)
{
    static int8_t edit_touch_eqa = -1;
    int32_t sw = (int32_t)(ul_lay.scr_w ? ul_lay.scr_w : UI_W);
    int32_t gy = (int32_t)(ul_lay.graph_y ? ul_lay.graph_y : Y_GRAPH);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
    int32_t rx = x - (int32_t)ul_lay.graph_x, ry = y - gy;
    uint32_t i, na = eqa_count(TSEL);

    if (kind == 2u || kind == 3u) {
        if (edit_touch_eqa >= 0) {
            const eqa_t *a = eqa_of(TSEL, (uint32_t)edit_touch_eqa);
            if (a && a->kind == LK_HOLD)
                a->act(TSEL, a->arg, 0);
            edit_touch_eqa = -1;
            ui.force = 1;
            return 1;
        }
        return 0;
    }
    if (kind != 0u)
        return edit_touch_eqa >= 0 ? 1 : 0;
    if (rx < 0 || rx >= sw || ry < 0 || ry >= gh)
        return 0;

    if (sw >= 480) {
        lew_lay_t L;
        uint32_t f = ul_edit_fam_idx(), fs = ul_edit_fam_start(f), fc = ul_edit_fam_count(f);
        lew_calc(&L, sw, gh);
        for (i = 0; i < UL_EFAM_N; i++) {
            int32_t tx = L.tab_x0 + (int32_t)i * L.tab_step;
            if (layer_wide_in(rx, ry, tx, L.tab_y, L.tab_w, L.tab_h)) {
                ui.edit_fam = (uint8_t)i;
                ui_say("FAM ", UL_ENG_FAM[i].short_name);
                ui.force = 1;
                return 1;
            }
        }
        for (i = 0; i < fc && (fs + i) < NENG_SHOWN; i++) {
            int32_t col = (int32_t)(i % 4u), row = (int32_t)(i / 4u);
            int32_t cx = L.cx0 + col * L.cstep, cy = L.cy0 + row * L.rstep;
            if (layer_wide_in(rx, ry, cx, cy, L.cw, L.ch)) {
                edit_load(eng_vis(fs + i), 0);
                ui.force = 1;
                return 1;
            }
        }
        if (layer_wide_in(rx, ry, L.cx0, L.ay, L.init_w, L.ah)) {
            if (chain_busy())
                ui_message("STOP TO EDIT");
            else
                confirm_open(CF_INIT_SOUND, song.sel);
            ui.force = 1;
            return 1;
        }
        if (layer_wide_in(rx, ry, L.clean_x, L.ay, L.init_w, L.ah)) {
            if (chain_busy())
                ui_message("STOP TO EDIT");
            else
                confirm_open(CF_CLEAN_SOUND, song.sel);
            ui.force = 1;
            return 1;
        }
        if (layer_wide_in(rx, ry, L.info_x, L.ay, L.info_w, L.ah)) {
            ui.edit_fam = (uint8_t)((ui.edit_fam + 1u) % UL_EFAM_N);
            ui_say("FAM ", UL_ENG_FAM[ui.edit_fam].short_name);
            ui.force = 1;
            return 1;
        }
        if (na) {
            int32_t g = L.hd ? 8 : 4;
            uint32_t w = ((uint32_t)L.eq_w_all - (uint32_t)g * (na - 1u)) / na;
            for (i = 0; i < na; i++) {
                int32_t ax = L.cx0 + (int32_t)((w + (uint32_t)g) * i);
                if (layer_wide_in(rx, ry, ax, L.y_eq, (int32_t)w, L.hd ? 56 : 26)) {
                    const eqa_t *a = eqa_of(TSEL, i);
                    if (a) {
                        if (a->kind == LK_HOLD)
                            edit_touch_eqa = (int8_t)i;
                        a->act(TSEL, a->arg, 1);
                        ui.force = 1;
                    }
                    return 1;
                }
            }
        } else {
            if (layer_wide_in(rx, ry, L.cx0 + L.eq_w_all - 36, L.y_eq, 36, L.eq_h)) {
                preset_mark(!preset_favorite());
                ui.force = 1;
                return 1;
            }
            if (layer_wide_in(rx, ry, L.cx0, L.y_eq, L.eq_w_all - 36, L.eq_h)) {
                edit_load(NENGINES, rx < (L.pw / 2) ? -1 : 1);
                ui.force = 1;
                return 1;
            }
        }
        return 1;
    }

    {
        uint32_t n = NENG_SHOWN < LY_INIT ? NENG_SHOWN : LY_INIT, cells = n + 2u;
        uint32_t h = cells > 12u ? 20u : 28u;
        for (i = 0; i < cells; i++) {
            int32_t cx = LC_X(i % 4u), cy = 4 + (int32_t)(h + 4u) * (int32_t)(i / 4u);
            if (layer_wide_in(rx, ry, cx, cy, LC_W, (int32_t)h)) {
                if (i < n)
                    edit_load(eng_vis(i), 0);
                else if (chain_busy())
                    ui_message("STOP TO EDIT");
                else
                    confirm_open(i == n ? CF_INIT_SOUND : CF_CLEAN_SOUND, song.sel);
                ui.force = 1;
                return 1;
            }
        }
        if (na) {
            uint32_t w = (228u - 4u * (na - 1u)) / na;
            for (i = 0; i < na; i++) {
                int32_t ax = 6 + (int32_t)((w + 4u) * i);
                if (layer_wide_in(rx, ry, ax, 100, (int32_t)w, 18)) {
                    const eqa_t *a = eqa_of(TSEL, i);
                    if (a) {
                        if (a->kind == LK_HOLD)
                            edit_touch_eqa = (int8_t)i;
                        a->act(TSEL, a->arg, 1);
                        ui.force = 1;
                    }
                    return 1;
                }
            }
        } else {
            if (layer_wide_in(rx, ry, 210, 104, 24, 16)) {
                preset_mark(!preset_favorite());
                ui.force = 1;
                return 1;
            }
            if (layer_wide_in(rx, ry, 6, 104, 204, 16)) {
                edit_load(NENGINES, rx < 108 ? -1 : 1);
                ui.force = 1;
                return 1;
            }
        }
    }
    return 1;
}

/* GLO: Left = Global quick toggles (BPM, SYNC, METRONOME, COUNT-IN, TONE) + HW keys;
 *      Right = Live T1..T4 track overview + Clock/USB telemetry */
typedef struct {
    int32_t hd, pw, half, lx0, lw, rx0, rw;
    int32_t play_x, play_y, play_w, play_h;
    int32_t bpm_y, bpm_h, bm_x, bp_x, btap_x, bbtn_w, btap_w, bbtn_h;
    int32_t tog_y0, tog_step, tog_h;
    int32_t pad_y, pad_h, pad_step, pad_w;
    int32_t trk_y0, trk_step, trk_h, mute_x, solo_x, ms_w, ms_h;
} lgw_lay_t;

static void lgw_calc(lgw_lay_t *L, int32_t sw, int32_t gh)
{
    L->hd = (sw >= 640 && gh >= 240);
    L->pw = sw;
    L->half = L->hd ? (int32_t)ul_half_w() : 240;
    L->lx0 = L->hd ? 12 : 8;
    L->lw = L->half - 2 * L->lx0;
    L->rx0 = L->half + (L->hd ? 12 : 8);
    L->rw = (L->pw - L->half) - (L->hd ? 24 : 16);
    if (L->hd) {
        L->play_w = 82; L->play_h = 24; L->play_x = L->half - L->lx0 - L->play_w; L->play_y = 8;
        L->bpm_y = 46; L->bpm_h = 46;
        L->bbtn_w = 40; L->btap_w = 68; L->bbtn_h = 30;
        L->btap_x = L->lx0 + L->lw - L->btap_w - 6;
        L->bp_x = L->btap_x - L->bbtn_w - 6;
        L->bm_x = L->bp_x - L->bbtn_w - 6;
        L->tog_y0 = 102; L->tog_step = 44; L->tog_h = 38;
        L->pad_y = 286; L->pad_h = gh - L->pad_y - 10; if (L->pad_h < 60) L->pad_h = 60;
        L->pad_step = (L->lw + 8) / 4; L->pad_w = L->pad_step - 8;
        L->trk_y0 = 46; L->trk_step = 60; L->trk_h = 54;
        L->ms_w = 56; L->ms_h = 24;
        L->solo_x = L->rx0 + L->rw - L->ms_w - 6;
        L->mute_x = L->solo_x - L->ms_w - 6;
    } else {
        L->play_x = 178; L->play_y = 5; L->play_w = 52; L->play_h = 16;
        L->bpm_y = 26; L->bpm_h = 26;
        L->bm_x = 126; L->bp_x = 156; L->btap_x = 186; L->bbtn_w = 26; L->btap_w = 42; L->bbtn_h = 20;
        L->tog_y0 = 56; L->tog_step = 28; L->tog_h = 24;
        L->pad_y = 172; L->pad_h = 56; L->pad_step = 57; L->pad_w = 53;
        L->trk_y0 = 26; L->trk_step = 35; L->trk_h = 32;
        L->mute_x = 396; L->solo_x = 434; L->ms_w = 34; L->ms_h = 20;
    }
}

static void layer_glo_wide(void)
{
    static const char *const TONE_LBL[3] = {"FULL", "SOFT", "NIGHT"};
    static const char *const USB_N[5] = {"OFF", "WAIT", "BUS", "ENUM", "MIDI"};
    int32_t sw = (int32_t)(ul_lay.scr_w ? ul_lay.scr_w : UI_W);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
    lgw_lay_t L;
    uint32_t ti, usb_st = !usb.up ? 0u : usb.config ? 4u : usb.setups ? 3u : usb.sof_seen ? 2u : 1u;
    uint32_t cpu = (uint32_t)(song.cpu_q8 * 100u / 256u);
    char b[24];
    lgw_calc(&L, sw, gh);

    /* Left Pane */
    cv_text_on(L.lx0 + 2, L.hd ? 10 : 7, L.hd ? &AF_M : &AF_S, "GLOBAL QUICK", T_THEME, T_SURF);
    {
        uint16_t pbg = song.playing ? T_ACCENT : T_RAISE;
        uint16_t pfg = song.playing ? T_INK : T_TEXT;
        cv_rrect(L.play_x, L.play_y, L.play_w, L.play_h, 3, pbg, T_SURF);
        cv_text_in(L.play_x, L.play_y + CAP_IN(S, L.play_h), L.play_w, &AF_S, song.playing ? "PLAY" : "STOP", pfg, pbg);
    }
    cv_rect(L.lx0, L.hd ? 38 : 23, L.lw, 1, T_RAISE);

    /* BPM row */
    {
        int32_t by = L.bpm_y + (L.bpm_h - L.bbtn_h) / 2;
        cv_rrect(L.lx0, L.bpm_y, L.lw, L.bpm_h, 4, T_BG, T_SURF);
        cv_text_on(L.lx0 + 8, L.bpm_y + CAP_IN(S, L.bpm_h), &AF_S, "BPM", T_MID, T_BG);
        fmt_int(b, song.g[G_BPM]);
        cv_text_on(L.lx0 + (L.hd ? 68 : 44), L.bpm_y + CAP_IN(M, L.bpm_h), &AF_M, b, song.g[G_CLOCK] ? T_MID : T_THEME, T_BG);
        cv_rrect(L.bm_x, by, L.bbtn_w, L.bbtn_h, 3, song.g[G_CLOCK] ? T_DIM : T_KEY, T_BG);
        cv_text_in(L.bm_x, by + CAP_IN(S, L.bbtn_h), L.bbtn_w, &AF_S, "-", T_INK, song.g[G_CLOCK] ? T_DIM : T_KEY);
        cv_rrect(L.bp_x, by, L.bbtn_w, L.bbtn_h, 3, song.g[G_CLOCK] ? T_DIM : T_KEY, T_BG);
        cv_text_in(L.bp_x, by + CAP_IN(S, L.bbtn_h), L.bbtn_w, &AF_S, "+", T_INK, song.g[G_CLOCK] ? T_DIM : T_KEY);
        cv_rrect(L.btap_x, by, L.btap_w, L.bbtn_h, 3, song.g[G_CLOCK] ? T_DIM : T_THEME, T_BG);
        cv_text_in(L.btap_x, by + CAP_IN(S, L.bbtn_h), L.btap_w, &AF_S, "TAP", T_INK, song.g[G_CLOCK] ? T_DIM : T_THEME);
    }

    /* Toggle Rows: SYNC, METRONOME, COUNT-IN, TONE */
    {
        const char *lbl[4] = {"SYNC", "METRONOME", "COUNT-IN", "TONE"};
        const char *val[4] = {
            N_CLOCK[(uint32_t)song.g[G_CLOCK] % 3u],
            CLICK_N[rp_get(RP_CLICK) % 3u],
            COUNTIN_N[rp_get(RP_COUNTIN) % 3u],
            TONE_LBL[ux.tone % 3u]
        };
        uint32_t act[4] = {
            (uint32_t)(song.g[G_CLOCK] != 0),
            (uint32_t)(rp_get(RP_CLICK) != 0u),
            (uint32_t)(rp_get(RP_COUNTIN) != 0u),
            (uint32_t)(ux.tone != 0u)
        };
        uint32_t r;
        int32_t vw = L.hd ? 132 : 92, vh = L.hd ? 28 : 20, vx = L.lx0 + L.lw - vw - (L.hd ? 6 : 4);
        for (r = 0; r < 4u; r++) {
            int32_t ry = L.tog_y0 + (int32_t)r * L.tog_step;
            uint16_t pbg = act[r] ? T_THEME : T_RAISE;
            uint16_t pfg = act[r] ? T_INK : T_TEXT;
            cv_rrect(L.lx0, ry, L.lw, L.tog_h, 4, T_BG, T_SURF);
            cv_text_on(L.lx0 + 8, ry + CAP_IN(S, L.tog_h), &AF_S, lbl[r], T_TEXT, T_BG);
            cv_rrect(vx, ry + (L.tog_h - vh) / 2, vw, vh, 3, pbg, T_BG);
            cv_text_in(vx, ry + (L.tog_h - vh) / 2 + CAP_IN(S, vh), vw, &AF_S, val[r], pfg, pbg);
        }
    }

    /* Bottom HW Key Action Pads */
    {
        const char *kn[4] = {"C4", "D4", "E4", "F4"};
        const char *kl[4] = {"UNMUTE", "LEARN", "FILL", "TAP"};
        uint32_t st[4] = {LS_OFF, ui.ml.on ? LS_SEL : LS_OFF, seq_fill ? LS_HELD : LS_OFF, song.g[G_CLOCK] ? LS_DIM : LS_OFF};
        uint32_t k;
        for (k = 0; k < 4u; k++) {
            int32_t px = L.lx0 + (int32_t)k * L.pad_step;
            uint16_t ink, fill = lc_box(px, L.pad_y, L.pad_w, L.pad_h, lc_fill(st[k], &ink));
            cv_text_on(px + 6, L.pad_y + (L.hd ? 10 : 4), &AF_S, kn[k], st[k] == LS_OFF ? T_MID : ink, fill);
            cv_text_in(px, L.pad_y + (L.hd ? (L.pad_h - AF_S.h) / 2 + 12 : 28), L.pad_w, &AF_S, kl[k], ink, fill);
        }
    }

    /* Right Pane: Live Track Overview & Clock Telemetry */
    cv_text_on(L.rx0 + 2, L.hd ? 10 : 7, L.hd ? &AF_M : &AF_S, "TRACKS & CLOCK", T_THEME, T_SURF);
    str_cpy(b, "CPU ", sizeof b);
    fmt_int(b + 4, (int32_t)cpu);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(L.rx0 + L.rw - 2, L.hd ? 12 : 7, &AF_S, b, cpu > 80u ? T_WARN : T_MID, T_SURF);
    cv_rect(L.rx0, L.hd ? 38 : 23, L.rw, 1, T_RAISE);

    for (uint32_t k = 0; k < 4u; k++) {
        ti = ui_bank_trk(k);
        int32_t ry = L.trk_y0 + (int32_t)k * L.trk_step;
        int muted = trk[ti].p[P_MUTE] != 0;
        int soloed = ((perf_solo >> ti) & 1u) != 0u;
        int sel = (ti == song.sel % NTRK);
        uint16_t rbg = sel ? T_RAISE : T_BG;
        uint16_t tc = muted ? T_DIM : T_TRK(ti);
        int32_t lvl = clamp(trk[ti].p[P_LEVEL], 0, 127);
        int32_t bar_w = L.hd ? (L.mute_x - L.rx0 - 20) : 78;
        int32_t fw = lvl ? clamp(lvl * bar_w / 127, 2, bar_w) : 0;
        int32_t mtr = clamp((int32_t)ts.meter[ti] * bar_w / (TS_MH - 2), 0, bar_w);
        int32_t my = ry + (L.hd ? 32 : 19), ms_y = ry + (L.trk_h - L.ms_h) / 2;
        char tl[4] = {'T', (char)('1' + ti), 0, 0};

        cv_rrect(L.rx0, ry, L.rw, L.trk_h, 4, rbg, T_SURF);
        cv_rect(L.rx0, ry + 3, 3, L.trk_h - 6, tc);
        cv_text_on(L.rx0 + 8, ry + (L.hd ? 6 : 3), &AF_S, tl, tc, rbg);
        cv_text_on(L.rx0 + (L.hd ? 38 : 26), ry + (L.hd ? 6 : 3), &AF_S,
                   eng_abbr(ENGINES[trk[ti].eng_req % NENGINES]->name), muted ? T_DIM : T_TEXT, rbg);
        if ((song.rec >> ti) & 1u)
            cv_text_on(L.rx0 + (L.hd ? 116 : 66), ry + (L.hd ? 6 : 3), &AF_S, "REC", T_REC, rbg);

        /* Level + live meter bar */
        cv_rect(L.rx0 + 8, my, bar_w, L.hd ? 12 : 8, T_SURF);
        if (fw > 0)
            cv_rect(L.rx0 + 8, my, fw, L.hd ? 6 : 4, muted ? T_DIM : tc);
        if (mtr > 0)
            cv_rect(L.rx0 + 8, my + (L.hd ? 7 : 5), mtr, L.hd ? 5 : 3, muted ? T_DIM : T_ACCENT);

        cv_rrect(L.mute_x, ms_y, L.ms_w, L.ms_h, 3, muted ? T_KEY : T_SURF, rbg);
        cv_text_in(L.mute_x, ms_y + CAP_IN(S, L.ms_h), L.ms_w, &AF_S, "MUTE", muted ? T_INK : T_MID, muted ? T_KEY : T_SURF);
        cv_rrect(L.solo_x, ms_y, L.ms_w, L.ms_h, 3, soloed ? T_ACCENT : T_SURF, rbg);
        cv_text_in(L.solo_x, ms_y + CAP_IN(S, L.ms_h), L.ms_w, &AF_S, "SOLO", soloed ? T_BG : T_MID, soloed ? T_ACCENT : T_SURF);
    }

    /* Clock Telemetry Card */
    {
        int32_t cy = L.trk_y0 + 4 * L.trk_step + (L.hd ? 6 : 2);
        int32_t ch = gh - cy - (L.hd ? 10 : 6);
        int32_t r1 = cy + (L.hd ? 10 : 6);
        int32_t r2 = cy + (L.hd ? 42 : 24);
        int32_t r3 = cy + (L.hd ? 74 : 42);
        cv_rrect(L.rx0, cy, L.rw, ch, 4, T_BG, T_SURF);
        cv_text_on(L.rx0 + 8, r1, &AF_S, "CLOCK TELEMETRY", T_THEME, T_BG);
        str_cpy(b, "CLK ", sizeof b);
        str_cpy(b + 4, N_CLOCK[(uint32_t)song.g[G_CLOCK] % 3u], sizeof b - 4);
        cv_text_on(L.rx0 + 8, r2, &AF_S, b, T_TEXT, T_BG);
        str_cpy(b, "SWG ", sizeof b);
        fmt_int(b + 4, song.g[G_SWING]);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_r(L.rx0 + L.rw - 8, r2, &AF_S, b, T_TEXT, T_BG);
        str_cpy(b, "USB ", sizeof b);
        str_cpy(b + 4, USB_N[usb_st], sizeof b - 4);
        cv_text_on(L.rx0 + 8, r3, &AF_S, b, T_MID, T_BG);
        cv_text_r(L.rx0 + L.rw - 8, r3, &AF_S, song.playing ? "TRANSPORT RUN" : "TRANSPORT STOP",
                  song.playing ? T_ACCENT : T_DIM, T_BG);
    }
}

static int layer_glo_touch(uint32_t kind, int32_t x, int32_t y)
{
    int32_t sw = (int32_t)(ul_lay.scr_w ? ul_lay.scr_w : UI_W);
    int32_t gy = (int32_t)(ul_lay.graph_y ? ul_lay.graph_y : Y_GRAPH);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
    int32_t rx = x - (int32_t)ul_lay.graph_x, ry = y - gy;
    lgw_lay_t L;
    uint32_t ti, k;
    if (sw < 480)
        return 0;
    if (kind != 0u)
        return 1;
    if (rx < 0 || rx >= sw || ry < 0 || ry >= gh)
        return 0;
    lgw_calc(&L, sw, gh);

    if (layer_wide_in(rx, ry, L.play_x, L.play_y, L.play_w, L.play_h) && !chain_busy()) {
        transport_req = song.playing ? 2u : 1u;
        ui.force = 1;
        return 1;
    }
    {
        int32_t by = L.bpm_y + (L.bpm_h - L.bbtn_h) / 2;
        if (layer_wide_in(rx, ry, L.bm_x, by, L.bbtn_w, L.bbtn_h) && !song.g[G_CLOCK]) {
            song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] - 1, GP[G_BPM].min, GP[G_BPM].max);
            ui.bpm_t = 40;
            ui.force = 1;
            return 1;
        }
        if (layer_wide_in(rx, ry, L.bp_x, by, L.bbtn_w, L.bbtn_h) && !song.g[G_CLOCK]) {
            song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + 1, GP[G_BPM].min, GP[G_BPM].max);
            ui.bpm_t = 40;
            ui.force = 1;
            return 1;
        }
        if (layer_wide_in(rx, ry, L.btap_x, by, L.btap_w, L.bbtn_h)) {
            glo_tap();
            ui.force = 1;
            return 1;
        }
    }
    for (k = 0; k < 4u; k++) {
        int32_t rry = L.tog_y0 + (int32_t)k * L.tog_step;
        if (layer_wide_in(rx, ry, L.lx0, rry, L.lw, L.tog_h)) {
            if (k == 0u)
                song.g[G_CLOCK] = (int16_t)((song.g[G_CLOCK] + 1) % 3);
            else if (k == 1u) {
                rp_put(RP_CLICK, (rp_get(RP_CLICK) + 1u) % 3u);
                lys.rp_dirty = 1;
            } else if (k == 2u) {
                rp_put(RP_COUNTIN, (rp_get(RP_COUNTIN) + 1u) % 3u);
                lys.rp_dirty = 1;
            } else {
                menu_put(MI_TONE, (ux.tone + 1u) % 3u);
                lys.rp_dirty = 1;
            }
            ui.force = 1;
            return 1;
        }
    }
    for (k = 0; k < 4u; k++) {
        int32_t px = L.lx0 + (int32_t)k * L.pad_step;
        if (layer_wide_in(rx, ry, px, L.pad_y, L.pad_w, L.pad_h)) {
            if (k == 0u) {
                for (ti = 0; ti < NTRK; ti++) trk[ti].p[P_MUTE] = 0;
            } else if (k == 1u) {
                ml_toggle();
            } else if (k == 2u) {
                seq_fill = (uint8_t)!seq_fill;
            } else {
                glo_tap();
            }
            ui.force = 1;
            return 1;
        }
    }
    for (uint32_t k = 0; k < 4u; k++) {
        ti = ui_bank_trk(k);
        int32_t try_y = L.trk_y0 + (int32_t)k * L.trk_step;
        int32_t ms_y = try_y + (L.trk_h - L.ms_h) / 2;
        if (layer_wide_in(rx, ry, L.mute_x, ms_y, L.ms_w, L.ms_h)) {
            trk[ti].p[P_MUTE] = (int16_t)!trk[ti].p[P_MUTE];
            ui.force = 1;
            return 1;
        }
        if (layer_wide_in(rx, ry, L.solo_x, ms_y, L.ms_w, L.ms_h)) {
            perf_solo ^= (uint8_t)(1u << ti);
            ui.force = 1;
            return 1;
        }
        if (layer_wide_in(rx, ry, L.rx0, try_y, L.rw, L.trk_h)) {
            if (!chain_busy())
                track_select(ti);
            ui.force = 1;
            return 1;
        }
    }
    return 1;
}

/* SCL: Left = Scale / Root / Chord quick selector;
 *      Right = Interactive 2-octave piano scale keyboard visualization */
typedef struct {
    int32_t hd, pw, half, lx0, lw, rx0, rw;
    int32_t rx_step, rw_p, ry0, ry_step, rh_p;
    int32_t sx_step, sw_p, sy0, sy_step, sh_p;
    int32_t cv_y, cv_w, cv_h, cv_x2;
    int32_t kb_x0, kb_y0, wk_step, wk_w, wk_h, bk_w, bk_h, bk_off;
} lsw_lay_t;

static void lsw_calc(lsw_lay_t *L, int32_t sw, int32_t gh)
{
    L->hd = (sw >= 640 && gh >= 240);
    L->pw = sw;
    L->half = L->hd ? (int32_t)ul_half_w() : 240;
    L->lx0 = L->hd ? 12 : 8;
    L->lw = L->half - 2 * L->lx0;
    L->rx0 = L->half + (L->hd ? 12 : 8);
    L->rw = (L->pw - L->half) - (L->hd ? 24 : 16);
    if (L->hd) {
        L->rx_step = (L->lw + 6) / 6; L->rw_p = L->rx_step - 6; L->ry0 = 46; L->ry_step = 36; L->rh_p = 30;
        L->sx_step = (L->lw + 8) / 4; L->sw_p = L->sx_step - 8; L->sy0 = 126; L->sy_step = 52; L->sh_p = 44;
        L->cv_y = 340; L->cv_w = (L->lw - 10) / 2; L->cv_h = gh - L->cv_y - 10; if (L->cv_h < 48) L->cv_h = 48;
        L->cv_x2 = L->lx0 + L->cv_w + 10;
        L->wk_step = (L->rw - 4) / 14; L->wk_w = L->wk_step - 2; L->kb_x0 = L->rx0 + (L->rw - 14 * L->wk_step) / 2;
        L->kb_y0 = 46; L->wk_h = 192; L->bk_w = 18; L->bk_h = 108; L->bk_off = 17;
    } else {
        L->rx_step = 37; L->rw_p = 35; L->ry0 = 26; L->ry_step = 20; L->rh_p = 17;
        L->sx_step = 57; L->sw_p = 53; L->sy0 = 70; L->sy_step = 32; L->sh_p = 28;
        L->cv_y = 202; L->cv_w = 110; L->cv_h = 28; L->cv_x2 = 122;
        L->kb_x0 = 248; L->kb_y0 = 28; L->wk_step = 16; L->wk_w = 15; L->wk_h = 118; L->bk_w = 12; L->bk_h = 66; L->bk_off = 10;
    }
}

static void layer_scl_wide(void)
{
    static const uint8_t WK_PC[7] = {0u, 2u, 4u, 5u, 7u, 9u, 11u};
    static const uint8_t BK_PC[5] = {1u, 3u, 6u, 8u, 10u};
    static const uint8_t BK_SLOT[5] = {0u, 1u, 3u, 4u, 5u};
    int32_t sw = (int32_t)(ul_lay.scr_w ? ul_lay.scr_w : UI_W);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
    lsw_lay_t L;
    uint32_t root = (uint32_t)TSEL->p[P_ROOT] % 12u;
    uint32_t sc = (uint32_t)TSEL->p[P_SCALE];
    uint32_t mask = scale_mask(TSEL);
    uint32_t i, deg_cnt = 0u, oct;
    char hdr[24], deg_buf[36];
    lsw_calc(&L, sw, gh);

    /* Left Pane */
    str_cpy(hdr, N_NOTE[root], sizeof hdr);
    str_cpy(hdr + str_len(hdr), " ", sizeof hdr - str_len(hdr));
    str_cpy(hdr + str_len(hdr), TP[P_SCALE].names[sc % ((uint32_t)TP[P_SCALE].max + 1u)], sizeof hdr - str_len(hdr));
    cv_text_on(L.lx0 + 2, L.hd ? 10 : 7, L.hd ? &AF_M : &AF_S, "SCALE & ROOT", T_THEME, T_SURF);
    cv_text_r(L.lx0 + L.lw - 2, L.hd ? 12 : 7, &AF_S, hdr, T_ACCENT, T_SURF);
    cv_rect(L.lx0, L.hd ? 38 : 22, L.lw, 1, T_RAISE);

    /* 12 Root Pills (2 rows x 6) */
    for (i = 0; i < 12u; i++) {
        int32_t px = L.lx0 + (int32_t)(i % 6u) * L.rx_step;
        int32_t py = L.ry0 + (int32_t)(i / 6u) * L.ry_step;
        int on = (i == root);
        int in_sc = ((mask >> ((i + 12u - root) % 12u)) & 1u) != 0u;
        uint16_t fill = on ? T_ACCENT : in_sc ? T_RAISE : T_BG;
        uint16_t ink = on ? T_INK : in_sc ? T_TEXT : T_DIM;
        cv_rrect(px, py, L.rw_p, L.rh_p, 3, fill, T_SURF);
        cv_text_in(px, py + CAP_IN(S, L.rh_p), L.rw_p, &AF_S, N_NOTE[i], ink, fill);
    }

    /* 16 Scale Grid (4x4) */
    for (i = 0; i < 16u && i <= (uint32_t)TP[P_SCALE].max; i++) {
        int32_t sx = L.lx0 + (int32_t)(i % 4u) * L.sx_step;
        int32_t sy = L.sy0 + (int32_t)(i / 4u) * L.sy_step;
        uint16_t ink, fill = lc_box(sx, sy, L.sw_p, L.sh_p, lc_fill(i == sc ? LS_SEL : LS_OFF, &ink));
        cv_text_in(sx, sy + CAP_IN(S, L.sh_p), L.sw_p, &AF_S, TP[P_SCALE].names[i], ink, fill);
    }

    /* Chord & Voicing Quick Pills */
    {
        uint32_t ch = (uint32_t)TSEL->p[P_CHRD];
        uint32_t vo = (uint32_t)TSEL->p[P_VOIC];
        int32_t y1 = L.cv_y + (L.hd ? 8 : 3);
        int32_t y2 = L.cv_y + (L.hd ? 34 : 15);
        cv_rrect(L.lx0, L.cv_y, L.cv_w, L.cv_h, 4, T_BG, T_SURF);
        cv_text_on(L.lx0 + 8, y1, &AF_S, "CHORD", T_MID, T_BG);
        cv_text_on(L.lx0 + 8, y2, &AF_S, TP[P_CHRD].names[ch % ((uint32_t)TP[P_CHRD].max + 1u)], T_THEME, T_BG);
        cv_rrect(L.cv_x2, L.cv_y, L.cv_w, L.cv_h, 4, T_BG, T_SURF);
        cv_text_on(L.cv_x2 + 8, y1, &AF_S, "VOIC", T_MID, T_BG);
        cv_text_on(L.cv_x2 + 8, y2, &AF_S, TP[P_VOIC].names[vo % ((uint32_t)TP[P_VOIC].max + 1u)], T_THEME, T_BG);
    }

    /* Right Pane: 2-Octave Piano Scale Keyboard */
    for (i = 0; i < 12u; i++)
        if ((mask >> i) & 1u) deg_cnt++;
    cv_text_on(L.rx0 + 2, L.hd ? 10 : 7, L.hd ? &AF_M : &AF_S, "2-OCTAVE KEYBOARD", T_THEME, T_SURF);
    fmt_int(hdr, (int32_t)deg_cnt);
    str_cpy(hdr + str_len(hdr), " NOTES", sizeof hdr - str_len(hdr));
    cv_text_r(L.rx0 + L.rw - 2, L.hd ? 12 : 7, &AF_S, hdr, T_MID, T_SURF);
    cv_rect(L.rx0, L.hd ? 38 : 22, L.rw, 1, T_RAISE);

    /* White Keys */
    for (oct = 0; oct < 2u; oct++) {
        uint32_t wk;
        for (wk = 0; wk < 7u; wk++) {
            uint32_t k = oct * 7u + wk;
            uint32_t pc = WK_PC[wk];
            uint32_t semi = (pc + 12u - root) % 12u;
            int is_root = (semi == 0u);
            int in_sc = ((mask >> semi) & 1u) != 0u;
            int32_t kx = L.kb_x0 + (int32_t)k * L.wk_step;
            uint16_t fill = is_root ? T_ACCENT : in_sc ? T_THEME : T_RAISE;
            uint16_t ink = (is_root || in_sc) ? T_INK : T_DIM;
            char nch[2] = {N_NOTE[pc][0], 0};
            cv_rect(kx, L.kb_y0, L.wk_w, L.wk_h, fill);
            cv_text_in(kx, L.kb_y0 + L.wk_h - (L.hd ? 26 : 20), L.wk_w, &AF_S, is_root ? "R" : nch, ink, fill);
            if (in_sc && !is_root)
                cv_rect(kx + L.wk_w / 2 - 2, L.kb_y0 + L.wk_h - (L.hd ? 40 : 32), 5, 5, ink);
        }
    }

    /* Black Keys */
    for (oct = 0; oct < 2u; oct++) {
        uint32_t bk;
        for (bk = 0; bk < 5u; bk++) {
            uint32_t pc = BK_PC[bk];
            uint32_t semi = (pc + 12u - root) % 12u;
            int is_root = (semi == 0u);
            int in_sc = ((mask >> semi) & 1u) != 0u;
            int32_t kx = L.kb_x0 + (int32_t)(oct * 7u + BK_SLOT[bk]) * L.wk_step + L.bk_off;
            uint16_t fill = is_root ? T_ACCENT : in_sc ? T_THEME : T_BG;
            uint16_t ink = (is_root || in_sc) ? T_INK : T_DIM;
            cv_rect(kx, L.kb_y0, L.bk_w, L.bk_h, fill);
            cv_frame(kx, L.kb_y0, L.bk_w, L.bk_h, T_SURF);
            if (is_root || in_sc)
                cv_text_in(kx, L.kb_y0 + L.bk_h - (L.hd ? 26 : 22), L.bk_w, &AF_S, is_root ? "R" : "*", ink, fill);
        }
    }

    /* Scale Degrees & Notes Summary Card */
    {
        int32_t sy = L.kb_y0 + L.wk_h + (L.hd ? 12 : 6);
        int32_t sh = gh - sy - (L.hd ? 10 : 6);
        cv_rrect(L.rx0, sy, L.rw, sh, 4, T_BG, T_SURF);
        cv_text_on(L.rx0 + 8, sy + (L.hd ? 10 : 5), &AF_S, "SCALE NOTES", T_THEME, T_BG);
        deg_buf[0] = 0;
        for (i = 0; i < 12u; i++) {
            if ((mask >> i) & 1u) {
                uint32_t pc = (root + i) % 12u;
                if (deg_buf[0]) str_cpy(deg_buf + str_len(deg_buf), " ", sizeof deg_buf - str_len(deg_buf));
                str_cpy(deg_buf + str_len(deg_buf), N_NOTE[pc], sizeof deg_buf - str_len(deg_buf));
            }
        }
        cv_free_text(L.rx0 + 8, sy + (L.hd ? 36 : 22), &AF_M, deg_buf, T_TEXT, T_BG, L.rw - 16);
        {
            uint32_t q = (uint32_t)TSEL->p[P_QUANT];
            int32_t qy = sy + (L.hd ? 84 : 44);
            str_cpy(hdr, "QUANT: ", sizeof hdr);
            str_cpy(hdr + 7, TP[P_QUANT].names[q % ((uint32_t)TP[P_QUANT].max + 1u)], sizeof hdr - 7);
            cv_text_on(L.rx0 + 8, qy, &AF_S, hdr, T_MID, T_BG);
            str_cpy(hdr, "TRN ", sizeof hdr);
            fmt_int(hdr + 4, TSEL->p[P_TRANS]);
            cv_text_r(L.rx0 + L.rw - 8, qy, &AF_S, hdr, T_MID, T_BG);
        }
        cv_text_on(L.rx0 + 8, sy + sh - (L.hd ? 28 : 18), &AF_S, "TAP KEY OR ROOT PILL TO SET", T_DIM, T_BG);
    }
}

static int layer_scl_touch(uint32_t kind, int32_t x, int32_t y)
{
    static const uint8_t WK_PC[7] = {0u, 2u, 4u, 5u, 7u, 9u, 11u};
    static const uint8_t BK_PC[5] = {1u, 3u, 6u, 8u, 10u};
    static const uint8_t BK_SLOT[5] = {0u, 1u, 3u, 4u, 5u};
    int32_t sw = (int32_t)(ul_lay.scr_w ? ul_lay.scr_w : UI_W);
    int32_t gy = (int32_t)(ul_lay.graph_y ? ul_lay.graph_y : Y_GRAPH);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
    int32_t rx = x - (int32_t)ul_lay.graph_x, ry = y - gy;
    lsw_lay_t L;
    uint32_t i, oct;
    if (sw < 480)
        return 0;
    if (kind != 0u)
        return 1;
    if (rx < 0 || rx >= sw || ry < 0 || ry >= gh)
        return 0;
    lsw_calc(&L, sw, gh);

    for (i = 0; i < 12u; i++) {
        int32_t px = L.lx0 + (int32_t)(i % 6u) * L.rx_step;
        int32_t py = L.ry0 + (int32_t)(i / 6u) * L.ry_step;
        if (layer_wide_in(rx, ry, px, py, L.rw_p, L.rh_p)) {
            TSEL->p[P_ROOT] = (int16_t)i;
            ui.force = 1;
            return 1;
        }
    }
    for (i = 0; i < 16u && i <= (uint32_t)TP[P_SCALE].max; i++) {
        int32_t sx = L.lx0 + (int32_t)(i % 4u) * L.sx_step;
        int32_t sy = L.sy0 + (int32_t)(i / 4u) * L.sy_step;
        if (layer_wide_in(rx, ry, sx, sy, L.sw_p, L.sh_p)) {
            TSEL->p[P_SCALE] = (int16_t)i;
            ui.force = 1;
            return 1;
        }
    }
    if (layer_wide_in(rx, ry, L.lx0, L.cv_y, L.cv_w, L.cv_h)) {
        TSEL->p[P_CHRD] = (int16_t)((TSEL->p[P_CHRD] + 1) % (TP[P_CHRD].max + 1));
        ui.force = 1;
        return 1;
    }
    if (layer_wide_in(rx, ry, L.cv_x2, L.cv_y, L.cv_w, L.cv_h)) {
        TSEL->p[P_VOIC] = (int16_t)((TSEL->p[P_VOIC] + 1) % (TP[P_VOIC].max + 1));
        ui.force = 1;
        return 1;
    }
    for (oct = 0; oct < 2u; oct++) {
        uint32_t bk;
        for (bk = 0; bk < 5u; bk++) {
            int32_t kx = L.kb_x0 + (int32_t)(oct * 7u + BK_SLOT[bk]) * L.wk_step + L.bk_off;
            if (layer_wide_in(rx, ry, kx, L.kb_y0, L.bk_w, L.bk_h)) {
                TSEL->p[P_ROOT] = (int16_t)BK_PC[bk];
                ui.force = 1;
                return 1;
            }
        }
    }
    for (oct = 0; oct < 2u; oct++) {
        uint32_t wk;
        for (wk = 0; wk < 7u; wk++) {
            int32_t kx = L.kb_x0 + (int32_t)(oct * 7u + wk) * L.wk_step;
            if (layer_wide_in(rx, ry, kx, L.kb_y0, L.wk_w, L.wk_h)) {
                TSEL->p[P_ROOT] = (int16_t)WK_PC[wk];
                ui.force = 1;
                return 1;
            }
        }
    }
    return 1;
}

/* SEQ: Left = Pattern length / Euclid / Nudge / Tools pads;
 *      Right = Live 64-step pattern activity preview */
typedef struct {
    int32_t hd, pw, half, lx0, lw, rx0, rw;
    int32_t ery0, erstep, erh, ebm_x, ebp_x, eb_w, eb_h, eay, eaw1, eaw2, eah;
    int32_t ly, lh, lstep, lw_p, x2_x, d2_x, x2_w;
    int32_t py0, pstep_x, pstep_y, pw_p, ph_p;
    int32_t bot_y, bot_h, lane_step, lane_w;
    int32_t sx0, sx_step, sw_c, sy0, sy_step, sh_c;
} lqw_lay_t;

static void lqw_calc(lqw_lay_t *L, int32_t sw, int32_t gh)
{
    L->hd = (sw >= 640 && gh >= 240);
    L->pw = sw;
    L->half = L->hd ? (int32_t)ul_half_w() : 240;
    L->lx0 = L->hd ? 12 : 8;
    L->lw = L->half - 2 * L->lx0;
    L->rx0 = L->half + (L->hd ? 12 : 8);
    L->rw = (L->pw - L->half) - (L->hd ? 24 : 16);
    if (L->hd) {
        L->ery0 = 48; L->erstep = 60; L->erh = 50; L->eb_w = 50; L->eb_h = 34;
        L->ebp_x = L->lx0 + L->lw - L->eb_w - 8; L->ebm_x = L->ebp_x - L->eb_w - 8;
        L->eay = 236; L->eaw1 = (L->lw - 10) / 2; L->eaw2 = L->lw - L->eaw1 - 10; L->eah = 48;
        L->ly = 46; L->lh = 34; L->lstep = 68; L->lw_p = 62; L->x2_w = 74;
        L->d2_x = L->lx0 + L->lw - L->x2_w; L->x2_x = L->d2_x - L->x2_w - 8;
        L->py0 = 90; L->pstep_x = (L->lw + 8) / 4; L->pw_p = L->pstep_x - 8;
        L->pstep_y = 82; L->ph_p = 74;
        L->bot_y = 342; L->bot_h = gh - L->bot_y - 10; if (L->bot_h < 40) L->bot_h = 40;
        L->lane_step = (L->lw + 4) / 8; L->lane_w = L->lane_step - 4;
        L->sx_step = (L->rw + 2) / 16; L->sw_c = L->sx_step - 3;
        L->sx0 = L->rx0 + (L->rw - 16 * L->sx_step) / 2;
        L->sy0 = 46; L->sy_step = 68; L->sh_c = 60;
    } else {
        L->ery0 = 28; L->erstep = 34; L->erh = 30; L->ebm_x = 156; L->ebp_x = 194; L->eb_w = 32; L->eb_h = 22;
        L->eay = 134; L->eaw1 = 108; L->eaw2 = 110; L->eah = 30;
        L->ly = 26; L->lh = 20; L->lstep = 42; L->lw_p = 38; L->x2_x = 136; L->d2_x = 186; L->x2_w = 46;
        L->py0 = 50; L->pstep_x = 57; L->pw_p = 53; L->pstep_y = 48; L->ph_p = 44;
        L->bot_y = 198; L->bot_h = 30; L->lane_step = 28; L->lane_w = 26;
        L->sx0 = 248; L->sx_step = 14; L->sw_c = 12; L->sy0 = 28; L->sy_step = 38; L->sh_c = 34;
    }
}

static void layer_seq_wide(void)
{
    static const char *const SHORT_TL[12] = {
        "CLEAR", "REV", "NUDG<", "NUDG>",
        "RND",   "COOK", "BEAT",  "EUCLD",
        "L.CLR", "L.REV","L.FIL", "L.RND"
    };
    int32_t sw = (int32_t)(ul_lay.scr_w ? ul_lay.scr_w : UI_W);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
    lqw_lay_t L;
    uint32_t len = tl_len(TSEL), base = (ui.cursor / 64u) * 64u, vis = len > base ? len - base : 0u;
    uint32_t drum = (uint32_t)drum_track(TSEL), st_dim = chain_busy() ? LS_DIM : LS_OFF;
    uint32_t i, hits = 0u;
    char b[24];
    if (vis > 64u) vis = 64u;
    lqw_calc(&L, sw, gh);

    /* Left Pane */
    cv_text_on(L.lx0 + 2, L.hd ? 10 : 7, L.hd ? &AF_M : &AF_S, eu.on ? "EUCLID GEN" : "SEQ TOOLS", T_THEME, T_SURF);
    str_cpy(b, "LEN ", sizeof b);
    fmt_int(b + 4, (int32_t)len);
    cv_text_r(L.lx0 + L.lw - 2, L.hd ? 12 : 7, &AF_S, b, T_ACCENT, T_SURF);
    cv_rect(L.lx0, L.hd ? 38 : 22, L.lw, 1, T_RAISE);

    if (eu.on) {
        const char *elbl[3] = {"HITS", "STEPS", "ROT"};
        int32_t eval[3] = {eu.hits, eu.steps, eu.rot};
        int32_t by_off = (L.erh - L.eb_h) / 2;
        for (i = 0; i < 3u; i++) {
            int32_t ry = L.ery0 + (int32_t)i * L.erstep;
            cv_rrect(L.lx0, ry, L.lw, L.erh, 4, T_BG, T_SURF);
            cv_text_on(L.lx0 + 8, ry + CAP_IN(S, L.erh), &AF_S, elbl[i], T_MID, T_BG);
            fmt_int(b, eval[i]);
            cv_text_on(L.lx0 + (L.hd ? 116 : 74), ry + CAP_IN(M, L.erh), &AF_M, b, T_THEME, T_BG);
            cv_rrect(L.ebm_x, ry + by_off, L.eb_w, L.eb_h, 3, T_KEY, T_BG);
            cv_text_in(L.ebm_x, ry + by_off + CAP_IN(S, L.eb_h), L.eb_w, &AF_S, "-", T_INK, T_KEY);
            cv_rrect(L.ebp_x, ry + by_off, L.eb_w, L.eb_h, 3, T_KEY, T_BG);
            cv_text_in(L.ebp_x, ry + by_off + CAP_IN(S, L.eb_h), L.eb_w, &AF_S, "+", T_INK, T_KEY);
        }
        cv_rrect(L.lx0, L.eay, L.eaw1, L.eah, 4, T_ACCENT, T_SURF);
        cv_text_in(L.lx0, L.eay + CAP_IN(S, L.eah), L.eaw1, &AF_S, "APPLY", T_INK, T_ACCENT);
        cv_rrect(L.lx0 + L.eaw1 + (L.hd ? 10 : 6), L.eay, L.eaw2, L.eah, 4, T_RAISE, T_SURF);
        cv_text_in(L.lx0 + L.eaw1 + (L.hd ? 10 : 6), L.eay + CAP_IN(S, L.eah), L.eaw2, &AF_S, "CANCEL", T_TEXT, T_RAISE);
    } else {
        static const uint16_t LPRES[3] = {16u, 32u, 64u};
        for (i = 0; i < 3u; i++) {
            int32_t lx = L.lx0 + (int32_t)i * L.lstep;
            int on = (len == LPRES[i]);
            uint16_t f = on ? T_THEME : T_RAISE;
            fmt_int(b, LPRES[i]);
            cv_rrect(lx, L.ly, L.lw_p, L.lh, 3, f, T_SURF);
            cv_text_in(lx, L.ly + CAP_IN(S, L.lh), L.lw_p, &AF_S, b, on ? T_INK : T_TEXT, f);
        }
        cv_rrect(L.x2_x, L.ly, L.x2_w, L.lh, 3, chain_busy() ? T_DIM : T_KEY, T_SURF);
        cv_text_in(L.x2_x, L.ly + CAP_IN(S, L.lh), L.x2_w, &AF_S, "x2", T_INK, chain_busy() ? T_DIM : T_KEY);
        cv_rrect(L.d2_x, L.ly, L.x2_w, L.lh, 3, chain_busy() ? T_DIM : T_KEY, T_SURF);
        cv_text_in(L.d2_x, L.ly + CAP_IN(S, L.lh), L.x2_w, &AF_S, "/2", T_INK, chain_busy() ? T_DIM : T_KEY);

        /* 4x3 Tools Pad Grid */
        for (i = 0; i < 12u; i++) {
            int32_t px = L.lx0 + (int32_t)(i % 4u) * L.pstep_x;
            int32_t py = L.py0 + (int32_t)(i / 4u) * L.pstep_y;
            int ok = tl_cell(TSEL, i);
            uint32_t cst = (!ok || chain_busy()) ? LS_DIM : (i == ly_seq_sel ? LS_SEL : st_dim);
            uint16_t ink, fill = lc_box(px, py, L.pw_p, L.ph_p, lc_fill(cst, &ink));
            cv_icon_in(px, py + (L.hd ? 22 : 10), L.pw_p, L.hd ? 18 : 14, L.hd ? 16 : 12, TL_ICON[i], ink, fill);
            cv_text_in(px, py + (L.hd ? 46 : 27), L.pw_p, &AF_S, SHORT_TL[i], ink, fill);
        }
    }

    /* Bottom Lane / Pattern Params Bar */
    if (drum) {
        for (i = 0; i < NLANE; i++) {
            int32_t lx = L.lx0 + (int32_t)i * L.lane_step;
            uint16_t ink, fill = lc_box(lx, L.bot_y, L.lane_w, L.bot_h, lc_fill(i == ui.lane % NLANE ? LS_SEL : LS_OFF, &ink));
            cv_text_in(lx, L.bot_y + CAP_IN(S, L.bot_h), L.lane_w, &AF_S, drum_lane_abbr(TSEL, i), ink, fill);
        }
    } else {
        int32_t ty = L.bot_y + CAP_IN(S, L.bot_h);
        cv_rrect(L.lx0, L.bot_y, L.lw, L.bot_h, 4, T_BG, T_SURF);
        str_cpy(b, "DIV ", sizeof b);
        str_cpy(b + 4, TP[P_SDIV].names[(uint32_t)TSEL->p[P_SDIV] % ((uint32_t)TP[P_SDIV].max + 1u)], sizeof b - 4);
        cv_text_on(L.lx0 + 8, ty, &AF_S, b, T_TEXT, T_BG);
        str_cpy(b, "SWG ", sizeof b);
        fmt_int(b + 4, TSEL->p[P_SSWING]);
        cv_text_in(L.lx0 + L.lw / 3, ty, L.lw / 3, &AF_S, b, T_MID, T_BG);
        str_cpy(b, "GAT ", sizeof b);
        fmt_int(b + 4, TSEL->p[P_SGATE]);
        cv_text_r(L.lx0 + L.lw - 8, ty, &AF_S, b, T_MID, T_BG);
    }

    /* Right Pane: Live 64-Step Activity Preview */
    cv_text_on(L.rx0 + 2, L.hd ? 10 : 7, L.hd ? &AF_M : &AF_S, "64-STEP ACTIVITY", T_THEME, T_SURF);
    str_cpy(b, "PG ", sizeof b);
    fmt_int(b + 3, (int32_t)(base / 64u + 1u));
    str_cpy(b + str_len(b), "  CUR ", sizeof b - str_len(b));
    fmt_int(b + str_len(b), (int32_t)(ui.cursor + 1u));
    cv_text_r(L.rx0 + L.rw - 2, L.hd ? 12 : 7, &AF_S, b, T_MID, T_SURF);
    cv_rect(L.rx0, L.hd ? 38 : 22, L.rw, 1, T_RAISE);

    for (i = 0; i < 64u; i++) {
        uint32_t st = base + i;
        int32_t sx = L.sx0 + (int32_t)(i % 16u) * L.sx_step;
        int32_t sy = L.sy0 + (int32_t)(i / 16u) * L.sy_step;
        int in_len = (i < vis);
        int is_cur = (st == ui.cursor);
        uint16_t cell_bg = !in_len ? T_BG : T_RAISE;
        if (eu.on && in_len) {
            int hit = eu_hit(st);
            cell_bg = hit ? (st < eu.steps ? T_THEME : T_MID) : T_RAISE;
            cv_rect(sx, sy, L.sw_c, L.sh_c, cell_bg);
        } else if (in_len) {
            const step_t *sp = &TSEL->step[st];
            int active = drum ? (step_lanes(sp) != 0u) : (sp->time == ST_NOTE && sp->n > 0u);
            int lane_hit = drum ? (tl_lane(sp, ui.lane % NLANE) != 0u) : 0;
            int is_tie = !drum && (sp->time == ST_TIE);
            if (active) hits++;
            cv_rect(sx, sy, L.sw_c, L.sh_c, T_BG);
            if (active) {
                int32_t max_vh = L.sh_c - 6;
                int32_t vh = clamp((int32_t)sp->vel * max_vh / 127, 6, max_vh);
                uint16_t hc = (drum && lane_hit) ? T_ACCENT : (sp->flags & SF_ACCENT) ? T_ACCENT : T_THEME;
                cv_rect(sx + 2, sy + L.sh_c - 2 - vh, L.sw_c - 4, vh, hc);
            } else if (is_tie) {
                cv_rect(sx + 2, sy + L.sh_c / 2 - 4, L.sw_c - 4, 8, T_MID);
            } else {
                cv_rect(sx + 2, sy + L.sh_c - 6, L.sw_c - 4, 3, T_RAISE);
            }
        } else {
            cv_rect(sx, sy, L.sw_c, L.sh_c, cell_bg);
        }
        if (is_cur)
            cv_frame(sx, sy, L.sw_c, L.sh_c, T_ACCENT);
    }

    /* Pattern Telemetry Footer */
    {
        int32_t fy = L.sy0 + 4 * L.sy_step + (L.hd ? 8 : 6);
        int32_t fh = gh - fy - (L.hd ? 10 : 6);
        cv_rrect(L.rx0, fy, L.rw, fh, 4, T_BG, T_SURF);
        fmt_int(b, (int32_t)hits);
        str_cpy(b + str_len(b), " ACTIVE STEPS", sizeof b - str_len(b));
        cv_text_on(L.rx0 + 8, fy + (L.hd ? 10 : 6), &AF_S, b, T_THEME, T_BG);
        cv_text_r(L.rx0 + L.rw - 8, fy + (L.hd ? 10 : 6), &AF_S,
                  drum ? drum_lane_name(TSEL, ui.lane) : "MELODIC", T_ACCENT, T_BG);
        cv_text_on(L.rx0 + 8, fy + fh - (L.hd ? 28 : 20), &AF_S, "[SAVE] UNDO  |  [OCT-] RESTORE", T_MID, T_BG);
    }
}

static int layer_seq_touch(uint32_t kind, int32_t x, int32_t y)
{
    static const uint16_t LPRES[3] = {16u, 32u, 64u};
    int32_t sw = (int32_t)(ul_lay.scr_w ? ul_lay.scr_w : UI_W);
    int32_t gy = (int32_t)(ul_lay.graph_y ? ul_lay.graph_y : Y_GRAPH);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
    int32_t rx = x - (int32_t)ul_lay.graph_x, ry = y - gy;
    lqw_lay_t L;
    uint32_t i;
    if (sw < 480)
        return 0;
    if (kind != 0u)
        return 1;
    if (rx < 0 || rx >= sw || ry < 0 || ry >= gh)
        return 0;
    lqw_calc(&L, sw, gh);

    if (eu.on) {
        int32_t by_off = (L.erh - L.eb_h) / 2;
        for (i = 0; i < 3u; i++) {
            int32_t ery = L.ery0 + (int32_t)i * L.erstep;
            if (layer_wide_in(rx, ry, L.ebm_x, ery + by_off, L.eb_w, L.eb_h)) {
                eu_knob(TSEL, i, -1);
                ui.force = 1;
                return 1;
            }
            if (layer_wide_in(rx, ry, L.ebp_x, ery + by_off, L.eb_w, L.eb_h)) {
                eu_knob(TSEL, i, 1);
                ui.force = 1;
                return 1;
            }
        }
        if (layer_wide_in(rx, ry, L.lx0, L.eay, L.eaw1, L.eah)) {
            eu_close(TSEL, 1);
            ui_message("EUCLID APPLIED");
            ui.force = 1;
            return 1;
        }
        if (layer_wide_in(rx, ry, L.lx0 + L.eaw1 + (L.hd ? 10 : 6), L.eay, L.eaw2, L.eah)) {
            eu_close(TSEL, 0);
            ui_message("EUCLID CANCELLED");
            ui.force = 1;
            return 1;
        }
    } else {
        for (i = 0; i < 3u; i++) {
            int32_t lx = L.lx0 + (int32_t)i * L.lstep;
            if (layer_wide_in(rx, ry, lx, L.ly, L.lw_p, L.lh) && !chain_busy()) {
                TSEL->p[P_SLEN] = (int16_t)LPRES[i];
                ui.force = 1;
                return 1;
            }
        }
        if (layer_wide_in(rx, ry, L.x2_x, L.ly, L.x2_w, L.lh)) {
            tools_key(TL_DOUBLE);
            return 1;
        }
        if (layer_wide_in(rx, ry, L.d2_x, L.ly, L.x2_w, L.lh)) {
            tools_key(TL_HALF);
            return 1;
        }
        for (i = 0; i < 12u; i++) {
            int32_t px = L.lx0 + (int32_t)(i % 4u) * L.pstep_x;
            int32_t py = L.py0 + (int32_t)(i / 4u) * L.pstep_y;
            if (layer_wide_in(rx, ry, px, py, L.pw_p, L.ph_p)) {
                tools_key(i);
                return 1;
            }
        }
    }
    if (drum_track(TSEL)) {
        for (i = 0; i < NLANE; i++) {
            int32_t lx = L.lx0 + (int32_t)i * L.lane_step;
            if (layer_wide_in(rx, ry, lx, L.bot_y, L.lane_w, L.bot_h)) {
                ui.lane = (uint8_t)i;
                eu_lane(TSEL);
                ui.force = 1;
                return 1;
            }
        }
    }
    {
        uint32_t len = tl_len(TSEL), base = (ui.cursor / 64u) * 64u;
        for (i = 0; i < 64u; i++) {
            int32_t sx = L.sx0 + (int32_t)(i % 16u) * L.sx_step;
            int32_t sy = L.sy0 + (int32_t)(i / 16u) * L.sy_step;
            if (layer_wide_in(rx, ry, sx, sy, L.sw_c, L.sh_c) && base + i < len) {
                ui.cursor = (uint16_t)(base + i);
                ui.force = 1;
                return 1;
            }
        }
    }
    return 1;
}

/* REC: Left = Multi-track record arm (T1..T4), Quantize, Overdub/Take mode, Click/Count/Clear;
 *      Right = Live 16-step velocity monitor & selected step / take telemetry */
typedef struct {
    int32_t hd, pw, half, lx0, lw, rx0, rw;
    int32_t ax_step, aw, ay0, ay_step, ah, n_arm;
    int32_t qy1, qy2, qw, qx2, qh;
    int32_t ky0, kstep, kh, kw_k, vx0, vx_step, vw, cw_clr;
    int32_t bx0, bstep, bw_s, by_s, bh_s;
} lrw_lay_t;

static void lrw_calc(lrw_lay_t *L, int32_t sw, int32_t gh)
{
    L->hd = (sw >= 640 && gh >= 240);
    L->pw = sw;
    L->half = L->hd ? (int32_t)ul_half_w() : 240;
    L->lx0 = L->hd ? 12 : 8;
    L->lw = L->half - 2 * L->lx0;
    L->rx0 = L->half + (L->hd ? 12 : 8);
    L->rw = (L->pw - L->half) - (L->hd ? 24 : 16);
    if (L->hd) {
        L->n_arm = (int32_t)NTRK;
        L->ax_step = (L->lw + 8) / 4; L->aw = L->ax_step - 8;
        L->ay0 = 46; L->ay_step = 34; L->ah = 30;
        L->qy1 = 122; L->qy2 = 158; L->qh = 30;
        L->qw = (L->lw - 8) / 2; L->qx2 = L->lx0 + L->qw + 8;
        L->ky0 = 200; L->kstep = 52; L->kh = 42;
        L->kw_k = 108; L->vx0 = L->lx0 + L->kw_k + 8;
        L->cw_clr = L->lw - L->kw_k - 8;
        L->vx_step = (L->cw_clr + 6) / 3; L->vw = L->vx_step - 6;
        L->bstep = (L->rw + 2) / 16; L->bw_s = L->bstep - 3;
        L->bx0 = L->rx0 + (L->rw - 16 * L->bstep) / 2;
        L->by_s = 46; L->bh_s = 148;
    } else {
        L->n_arm = 4;
        L->ax_step = 57; L->aw = 53; L->ay0 = 26; L->ay_step = 0; L->ah = 38;
        L->qy1 = 68; L->qy2 = 94; L->qh = 22; L->qw = 110; L->qx2 = 122;
        L->ky0 = 122; L->kstep = 27; L->kh = 24;
        L->kw_k = 76; L->vx0 = 88; L->cw_clr = 144;
        L->vx_step = 49; L->vw = 46;
        L->bx0 = 248; L->bstep = 14; L->bw_s = 12; L->by_s = 28; L->bh_s = 92;
    }
}

static void layer_rec_wide(void)
{
    int32_t sw = (int32_t)(ul_lay.scr_w ? ul_lay.scr_w : UI_W);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
    lrw_lay_t L;
    uint32_t k, r, v, i;
    char b[24];
    lrw_calc(&L, sw, gh);

    /* Left Pane */
    cv_text_on(L.lx0 + 2, L.hd ? 10 : 7, L.hd ? &AF_M : &AF_S, "RECORDING", T_THEME, T_SURF);
    cv_text_r(L.lx0 + L.lw - 2, L.hd ? 12 : 7, &AF_S, song.rec ? "ARMED" : "SAFE", song.rec ? T_REC : T_MID, T_SURF);
    cv_rect(L.lx0, L.hd ? 38 : 22, L.lw, 1, T_RAISE);

    /* Multi-Track Arm */
    for (k = 0; k < (uint32_t)L.n_arm; k++) {
        uint32_t ti = L.hd ? k : ui_bank_trk(k);
        int32_t ax = L.lx0 + (int32_t)(k % 4u) * L.ax_step;
        int32_t ay = L.ay0 + (int32_t)(k / 4u) * L.ay_step;
        int armed = ((song.rec >> ti) & 1u) != 0u;
        int step_r = armed && (((step_record_mask >> ti) & 1u) != 0u);
        uint16_t fill = step_r ? T_ACCENT : armed ? T_REC : T_RAISE;
        uint16_t ink = (armed || step_r) ? T_INK : T_TEXT;
        char tl[4] = {'T', (char)('1' + ti), 0, 0};
        cv_rrect(ax, ay, L.aw, L.ah, 4, fill, T_SURF);
        cv_text_on(ax + 5, ay + (L.hd ? 5 : 3), &AF_S, tl, armed ? T_INK : T_TRK(ti), fill);
        cv_text_r(ax + L.aw - 5, ay + (L.hd ? 5 : 3), &AF_S, step_r ? "STP" : armed ? "ARM" : "OFF", ink, fill);
        if (!L.hd)
            cv_text_in(ax, ay + 20, L.aw, &AF_S, eng_abbr(ENGINES[trk[ti].eng_req % NENGINES]->name), ink, fill);
    }

    /* Quantize / Overdub / Chord Entry / Take Mode */
    {
        uint32_t sel_bit = 1u << (song.sel % NTRK);
        int is_step = (step_record_mask & sel_bit) != 0u;
        int is_add = (ui_prefs2 & (PREF_CHORD_ADD >> 16)) != 0u;
        uint16_t qfill = ul_ext.sk_rec_feel ? T_ACCENT : T_THEME;
        cv_rrect(L.lx0, L.qy1, L.qw, L.qh, 4, qfill, T_SURF);
        cv_text_in(L.lx0, L.qy1 + CAP_IN(S, L.qh), L.qw, &AF_S,
                   ul_ext.sk_rec_feel ? "QNT: FEEL 1/64" : "QNT: GRID 16", T_INK, qfill);

        cv_rrect(L.qx2, L.qy1, L.qw, L.qh, 4, is_step ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(L.qx2, L.qy1 + CAP_IN(S, L.qh), L.qw, &AF_S,
                   is_step ? "MODE: STEP" : "MODE: OVERDUB", is_step ? T_INK : T_TEXT, is_step ? T_ACCENT : T_RAISE);

        cv_rrect(L.lx0, L.qy2, L.qw, L.qh, 4, is_add ? T_THEME : T_BG, T_SURF);
        cv_text_in(L.lx0, L.qy2 + CAP_IN(S, L.qh), L.qw, &AF_S,
                   is_add ? "CHORD: ADD" : "CHORD: HOLD", is_add ? T_INK : T_TEXT, is_add ? T_THEME : T_BG);

        str_cpy(b, "TAKE: ", sizeof b);
        fmt_int(b + 6, sk_take_cnt);
        cv_rrect(L.qx2, L.qy2, L.qw, L.qh, 4, sk_take_cnt ? T_THEME : T_BG, T_SURF);
        cv_text_in(L.qx2, L.qy2 + CAP_IN(S, L.qh), L.qw, &AF_S, b, sk_take_cnt ? T_INK : T_MID, sk_take_cnt ? T_THEME : T_BG);
    }

    /* Touch / Encoder Controls: pure Metronome (CLICK, COUNT-IN, LEVEL) — v5.41: redundant CLEAR removed */
    for (r = 0; r < 3u; r++) {
        int32_t ry = L.ky0 + (int32_t)r * L.kstep;
        uint16_t ink, fill = lc_box(L.lx0, ry, L.kw_k, L.kh, lc_fill(LS_OFF, &ink));
        cv_text_in(L.lx0, ry + CAP_IN(S, L.kh), L.kw_k, &AF_S, RL_LABEL[r], ink, fill);
        for (v = 0; v < 3u; v++) {
            int32_t vx = L.vx0 + (int32_t)v * L.vx_step;
            fill = lc_box(vx, ry, L.vw, L.kh, lc_fill(v == rp_get(RL_F[r]) ? LS_SEL : LS_OFF, &ink));
            cv_text_in(vx, ry + CAP_IN(S, L.kh), L.vw, &AF_S, rl_name(r, v), ink, fill);
        }
    }

    /* Right Pane: Pure RECORDING SESSION (v5.41 — replaces redundant STEP & VEL MONITOR) */
    {
        uint32_t n_armed = 0u, ti_a;
        int32_t bt_y = L.hd ? 56 : 30, bt_h = L.hd ? 42 : 24, bt_gap = L.hd ? 8 : 4;
        int32_t bt_w = (L.rw - 3 * bt_gap) / 4;
        uint32_t cur_beat = (song.playing || seq_counting()) ? ((uint32_t)(TSEL->seq_idx / 4u) & 3u) : 99u;
        int32_t card_y = bt_y + bt_h + (L.hd ? 20 : 12);
        int32_t card_h = L.hd ? 132 : 76;
        int32_t arp_y = card_y + card_h + (L.hd ? 14 : 8);
        int32_t arp_h = L.hd ? 48 : 30;
        for (ti_a = 0u; ti_a < NTRK; ti_a++)
            if ((song.rec >> ti_a) & 1u) n_armed++;

        cv_text_on(L.rx0 + 2, L.hd ? 10 : 7, L.hd ? &AF_M : &AF_S, "RECORDING SESSION", T_THEME, T_SURF);
        fmt_int(b, (int32_t)n_armed);
        str_cpy(b + str_len(b), " ARMED", sizeof b - str_len(b));
        cv_text_r(L.rx0 + L.rw - 2, L.hd ? 12 : 7, &AF_S, b, n_armed ? T_REC : T_MID, T_SURF);
        cv_rect(L.rx0, L.hd ? 38 : 22, L.rw, 1, T_RAISE);

        /* 4-beat live pulse / count-in indicator */
        for (i = 0u; i < 4u; i++) {
            int32_t bx = L.rx0 + (int32_t)i * (bt_w + bt_gap);
            int hit = (i == cur_beat);
            uint16_t bf = hit ? (i == 0u ? T_ACCENT : T_REC) : T_BG;
            char bn[4] = { (char)('1' + i), 0, 0, 0 };
            cv_rrect(bx, bt_y, bt_w, bt_h, 4, bf, T_SURF);
            cv_text_in(bx, bt_y + CAP_IN(S, bt_h), bt_w, &AF_S, bn, hit ? T_INK : T_MID, bf);
        }

        /* FREE TAKE BUFFER card + KEEP / DISCARD touch buttons */
        cv_rrect(L.rx0, card_y, L.rw, card_h, 4, T_BG, T_SURF);
        cv_text_on(L.rx0 + 10, card_y + (L.hd ? 12 : 6), &AF_S, "FREE TAKE BUFFER", T_THEME, T_BG);
        fmt_int(b, sk_take_cnt);
        str_cpy(b + str_len(b), "/128", sizeof b - str_len(b));
        cv_text_r(L.rx0 + L.rw - 10, card_y + (L.hd ? 12 : 6), &AF_S, b, sk_take_cnt ? T_ACCENT : T_DIM, T_BG);
        cv_rect(L.rx0 + 10, card_y + (L.hd ? 42 : 24), L.rw - 20, L.hd ? 12 : 8, T_SURF);
        if (sk_take_cnt)
            cv_rect(L.rx0 + 10, card_y + (L.hd ? 42 : 24),
                    clamp((int32_t)sk_take_cnt * (L.rw - 20) / (int32_t)SK_TAKE_EV, 4, L.rw - 20),
                    L.hd ? 12 : 8, T_ACCENT);
        {
            int32_t tby = card_y + card_h - (L.hd ? 54 : 32);
            int32_t tbh = L.hd ? 40 : 24;
            int32_t tbw = (L.rw - 28) / 2;
            uint16_t kbg = sk_take_cnt ? T_ACCENT : T_RAISE;
            uint16_t dbg = sk_take_cnt ? T_REC : T_RAISE;
            cv_rrect(L.rx0 + 10, tby, tbw, tbh, 4, kbg, T_BG);
            cv_text_in(L.rx0 + 10, tby + CAP_IN(S, tbh), tbw, &AF_S, "KEEP TAKE", sk_take_cnt ? T_INK : T_DIM, kbg);
            cv_rrect(L.rx0 + 18 + tbw, tby, tbw, tbh, 4, dbg, T_BG);
            cv_text_in(L.rx0 + 18 + tbw, tby + CAP_IN(S, tbh), tbw, &AF_S, "DISCARD", sk_take_cnt ? T_INK : T_DIM, dbg);
        }

        /* 1-tap ARP -> STEP quick capture (MiniFreak-style) */
        {
            char ab[24];
            str_cpy(ab, "ARP -> STEP (T", sizeof ab);
            fmt_int(ab + str_len(ab), (int32_t)((song.sel % NTRK) + 1u));
            str_cpy(ab + str_len(ab), ")", sizeof ab - str_len(ab));
            cv_rrect(L.rx0, arp_y, L.rw, arp_h, 4, chain_busy() ? T_DIM : T_THEME, T_SURF);
            cv_text_in(L.rx0, arp_y + CAP_IN(S, arp_h), L.rw, &AF_S, ab, T_INK, chain_busy() ? T_DIM : T_THEME);
        }

        cv_text_on(L.rx0 + 2, gh - (L.hd ? 24 : 14), &AF_S, "CLEAR/EDIT MOVED TO [SEQ] HOLD", T_DIM, T_SURF);
    }
}

static int layer_rec_touch(uint32_t kind, int32_t x, int32_t y)
{
    int32_t sw = (int32_t)(ul_lay.scr_w ? ul_lay.scr_w : UI_W);
    int32_t gy = (int32_t)(ul_lay.graph_y ? ul_lay.graph_y : Y_GRAPH);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
    int32_t rx = x - (int32_t)ul_lay.graph_x, ry = y - gy;
    lrw_lay_t L;
    uint32_t k, r, v;
    if (sw < 480)
        return 0;
    if (kind != 0u)
        return 1;
    if (rx < 0 || rx >= sw || ry < 0 || ry >= gh)
        return 0;
    lrw_calc(&L, sw, gh);

    for (k = 0; k < (uint32_t)L.n_arm; k++) {
        uint32_t ti = L.hd ? k : ui_bank_trk(k);
        int32_t ax = L.lx0 + (int32_t)(k % 4u) * L.ax_step;
        int32_t ay = L.ay0 + (int32_t)(k / 4u) * L.ay_step;
        if (layer_wide_in(rx, ry, ax, ay, L.aw, L.ah)) {
            if (chain_busy()) {
                ui_message("STOP TO RECORD");
            } else if (part_off(ti)) {
                ui_message("PART OFF (PARTS 2)");
            } else {
                uint32_t f = motion_guard();
                uint8_t bit = (uint8_t)(1u << ti);
                step_record_mask &= (uint8_t)~bit;
                song.rec ^= bit;
                motion_unguard(f);
            }
            ui.force = 1;
            return 1;
        }
    }
    if (layer_wide_in(rx, ry, L.lx0, L.qy1, L.qw, L.qh)) {
        ul_ext.sk_rec_feel = (uint8_t)!ul_ext.sk_rec_feel;
        ui_message(ul_ext.sk_rec_feel ? "REC FEEL ON" : "REC QUANT ON");
        ui.force = 1;
        return 1;
    }
    if (layer_wide_in(rx, ry, L.qx2, L.qy1, L.qw, L.qh)) {
        uint8_t bit = (uint8_t)(1u << (song.sel % NTRK));
        uint32_t f = motion_guard();
        step_record_mask ^= bit;
        song.rec |= bit;
        motion_unguard(f);
        ui.force = 1;
        return 1;
    }
    if (layer_wide_in(rx, ry, L.lx0, L.qy2, L.qw, L.qh)) {
        ui_prefs2 ^= (uint8_t)(PREF_CHORD_ADD >> 16);
        lys.rp_dirty = 1;
        ui.force = 1;
        return 1;
    }
    if (layer_wide_in(rx, ry, L.qx2, L.qy2, L.qw, L.qh)) {
        if (sk_take_cnt) {
            sk_take_clear();
            ui_message("TAKE CLEARED");
        }
        ui.force = 1;
        return 1;
    }
    for (r = 0; r < 3u; r++) {
        int32_t try_y = L.ky0 + (int32_t)r * L.kstep;
        if (layer_wide_in(rx, ry, L.lx0, try_y, L.kw_k, L.kh)) {
            rec_key(r + 1u);
            ui.force = 1;
            return 1;
        }
        for (v = 0; v < 3u; v++) {
            int32_t vx = L.vx0 + (int32_t)v * L.vx_step;
            if (layer_wide_in(rx, ry, vx, try_y, L.vw, L.kh)) {
                rec_set(r, v);
                ui.force = 1;
                return 1;
            }
        }
    }
    /* Right pane: KEEP TAKE / DISCARD / ARP -> STEP (v5.41) */
    {
        int32_t bt_y = L.hd ? 56 : 30, bt_h = L.hd ? 42 : 24;
        int32_t card_y = bt_y + bt_h + (L.hd ? 20 : 12);
        int32_t card_h = L.hd ? 132 : 76;
        int32_t tby = card_y + card_h - (L.hd ? 54 : 32);
        int32_t tbh = L.hd ? 40 : 24;
        int32_t tbw = (L.rw - 28) / 2;
        int32_t arp_y = card_y + card_h + (L.hd ? 14 : 8);
        int32_t arp_h = L.hd ? 48 : 30;
        if (sk_take_cnt && layer_wide_in(rx, ry, L.rx0 + 10, tby, tbw, tbh)) {
            uint32_t bpm = 120u, bars = 1u; int32_t off = 0;
            sk_take_analyze(&bpm, &off, &bars);
            uint32_t wr = sk_take_commit(song.sel % NTRK, bpm, off, bars, ul_ext.sk_rec_feel);
            char msg[24];
            fmt_int(msg, (int32_t)wr);
            str_cpy(msg + str_len(msg), " STEPS KEPT", sizeof msg - str_len(msg));
            ui_message(msg);
            ui.force = 1;
            return 1;
        }
        if (sk_take_cnt && layer_wide_in(rx, ry, L.rx0 + 18 + tbw, tby, tbw, tbh)) {
            sk_take_clear();
            ui_message("TAKE DISCARDED");
            ui.force = 1;
            return 1;
        }
        if (!chain_busy() && layer_wide_in(rx, ry, L.rx0, arp_y, L.rw, arp_h)) {
            uint32_t wr = ul_arp_capture_to_seq_ex(song.sel % NTRK, 1u, 0u);
            char msg[24];
            fmt_int(msg, (int32_t)wr);
            str_cpy(msg + str_len(msg), " ARP STEPS", sizeof msg - str_len(msg));
            ui_message(msg);
            ui.force = 1;
            return 1;
        }
    }
    return 1;
}
#endif

static void layer_cards(uint32_t l)
{
    char val[12];
    const char *unit;
    uint32_t c;
    if (l == LAYER_FX) {                                /* FILTER CRUSH THROW DEPTH */
        int32_t m = perf_k[0];
        fmt_int(val, m < 0 ? -m : m);
        draw_column(0, "FILTER", m ? val : "OFF", m < 0 ? "LP" : m > 0 ? "HP" : "", m ? VAL(0u) : T_DIM, (m + 100) * 5,
                    ICON_CUTOFF);
        fmt_int(val, perf_k[1]);
        draw_column(1, "CRUSH", perf_k[1] ? val : "OFF", perf_k[1] ? "%" : "", perf_k[1] ? VAL(1u) : T_DIM,
                    perf_k[1] * 10, ICON_BITS);
        fmt_int(val, perf_k[2]);
        draw_column(2, "THROW", perf_k[2] ? val : "OFF", perf_k[2] ? "%" : "", perf_k[2] ? VAL(2u) : T_DIM,
                    perf_k[2] * 10, ICON_DELAY);
        if (perf_harm_on()) {                           /* OCT UP / DN playing: KNOB 4 is its shimmer (SHIMR) */
            fmt_int(val, perf_k[3]);
            draw_column(3, "SHIMR", perf_k[3] ? val : "OFF", perf_k[3] ? "%" : "", perf_k[3] ? VAL(3u) : T_DIM,
                        perf_k[3] * 10, ICON_FEEDBACK);
        } else {
            fmt_int(val, 100 - perf_k[3]);
            draw_column(3, "DEPTH", val, "%", VAL(3u), (100 - perf_k[3]) * 10, ICON_MIX);
        }
    } else if (l == LAYER_GLO) {                        /* T1..T4 / T5..T8 LEVEL (the track's icon; muted: dim) */
        for (c = 0; c < 4u; c++) {
            uint32_t ti = ui_bank_trk(c);
            param_format(&TP[P_LEVEL], trk[ti].p[P_LEVEL], val, &unit);
            draw_column(c, "LEVEL", val, unit, glo_sounding(ti) ? VAL(c) : T_DIM, RATIO(&TP[P_LEVEL], trk[ti].p[P_LEVEL]),
                        trk_icon(ti, 1));
        }
    } else if (l == LAYER_EDIT) {
        engine_columns();
    } else if (l == LAYER_SEQ && eu.on) {               /* EUCLID: HITS STEPS ROT, the lane (DRUM) */
        fmt_int(val, eu.hits);
        draw_column(0, "HITS", val, "", VAL(0u), eu.steps ? eu.hits * 1000 / eu.steps : 0, ICON_PULSE);
        fmt_int(val, eu.steps);
        draw_column(1, "STEPS", val, "", VAL(1u), eu.steps * 1000 / NSTEP, ICON_STEPS);
        fmt_int(val, eu.rot);
        draw_column(2, "ROT", val, "", eu.rot ? VAL(2u) : T_DIM, eu.steps > 1u ? eu.rot * 1000 / (eu.steps - 1u) : 0,
                    ICON_PHASE);
        if (drum_track(TSEL))
            draw_column(3, "LANE", drum_lane_name(TSEL, ui.lane), "", VAL(3u), -1, ICON_DRUM);
        else
            draw_column(3, "", "", "", T_THEME, -1, ICON_NONE);
    } else if (l == LAYER_REC) {                        /* CLICK COUNT-IN LEVEL, an empty card */
        for (c = 0; c < 3u; c++) {
            uint32_t v = rp_get(RL_F[c]);
            draw_column(c, RL_LABEL[c], rl_name(c, v), "", c < 2u && !v ? T_DIM : VAL(c), (int32_t)v * 500, RL_ICON[c]);
        }
        draw_column(3, "", "", "", T_THEME, -1, ICON_NONE);
    } else {                                            /* the page's four (SCL: LY_SCL) */
        uint8_t h = ui.home, pg = ui.page;
        ui.home = 0;
        ui.page = (uint8_t)page_first(LAYERS[l].fam);
        page_over = ly_page(l);
        draw_columns();
        page_over = 0;
        ui.home = h;
        ui.page = pg;
    }
#if FELUCCA_UNLEASHED
    {
        uint32_t sw = ul_lay.scr_w ? ul_lay.scr_w : UI_W;
        if (sw >= 480u) {
            uint32_t hw = ul_is_hd() ? ul_half_w() : 240u;
            uint32_t rw = sw - hw;
            int32_t hd = (sw >= 640u);
            uint32_t cy = ul_lay.card_y ? ul_lay.card_y : Y_LABEL, ch = card_h();
            uint32_t ti = song.sel % NTRK;
            const char *en = ENGINES[trk[ti].eng_req % NENGINES]->name;
            int32_t bh = hd ? 22 : 15, bw = hd ? 116 : 86;
            char hdr[32];
            cv_begin(rw - 2u, ch, T_BG);
            cv_rrect(1, 0, (int32_t)rw - 7, (int32_t)ch, 4, T_SURF, T_BG);
            cv_rrect(7, hd ? 6 : 5, bw, bh, 3, T_ACCENT, T_SURF);
            cv_text_in(7, (hd ? 6 : 5) + CAP_IN(S, bh), bw, &AF_S, layer_head(), T_INK, T_ACCENT);
            hdr[0] = 'T'; hdr[1] = (char)('1' + ti); hdr[2] = ' ';
            str_cpy(hdr + 3, en, sizeof hdr - 3);
            cv_text_r((int32_t)rw - 10, hd ? 7 : 6, &AF_S, hdr, T_TEXT, T_SURF);
            cv_text_on(9, hd ? 32 : 25, &AF_S,
                       LAYERS[l].kind == LK_HOLD ? "HOLD PADS  |  [K1-4] MACROS" : "TAP CONTROLS  |  [OCT-] UNDO",
                       T_MID, T_SURF);
            cv_blit(hw + 2u, cy);
        }
    }
#endif
}

static void draw_layer(void)
{
    uint32_t l = ui.layer % LAYER_N, sig = l * 7919u + ux.gen * 977u;
    static uint8_t fx_foot;                             /* FX: the footer for a key held (PRESETS ASSIGN, EDIT DEFAULT) */
    if (fx_foot != (l == LAYER_FX && fx_key_held())) {
        fx_foot = (uint8_t)(l == LAYER_FX && fx_key_held());
        ui.force = 1;
    }
    layer_cards(l);
    if (l == LAYER_FX)
    {
        uint32_t p;
        sig += (perf_kill ? 0u : perf_held | perf_latched) * 31u + perf_latch_on * 11u + perf_act * 131u + perf_avail() * 7u + (uint32_t)perf_harm_on() * 3u +
               fx_key_held() * 4099u + (uint32_t)perf_solo * 977u + (uint32_t)song.sel * 509u;
        for (p = 0; p < PF_KEYS; p++)
            sig = sig * 33u + perf_map[p];
        for (p = 0; p < NTRK; p++)
            sig = sig * 131u + (uint32_t)trk[p].p[P_MUTE] * 17u + (uint32_t)trk[p].p[P_DIST] +
                  (uint32_t)trk[p].p[P_CHOR] * 7u + (uint32_t)trk[p].p[P_DLY] * 13u + (uint32_t)trk[p].p[P_REV] * 29u;
        for (p = 0; p < 4u; p++)
            sig = sig * 33u + (uint32_t)(uint8_t)perf_k[p];
    }
    else if (l == LAYER_GLO) {
        sig += perf_solo * 31u + (uint32_t)song.g[G_CLOCK] * 5u + ui.ml.on * 7u + seq_fill * 1009u +
               (uint32_t)song.g[G_BPM] * 17u + (uint32_t)song.g[G_SWING] * 41u + (uint32_t)song.playing * 19u +
               (uint32_t)song.rec * 37u + (uint32_t)song.sel * 59u + (uint32_t)ui_rec_prefs * 73u + (uint32_t)ui.trk_bank * 139u +
#if FELUCCA_UNLEASHED
               (uint32_t)ux.tone * 193u + (uint32_t)(ts.meter[0] | ts.meter[1] << 8 | ts.meter[2] << 16 | ts.meter[3] << 24) * 3u +
#endif
               0u;
        for (uint32_t p = 0; p < NTRK; p++)
            sig = sig * 33u + (uint32_t)trk[p].p[P_LEVEL] + ((uint32_t)trk[p].p[P_MUTE] << 8);
    }
    else if (l == LAYER_SCL)
        sig += (uint32_t)TSEL->p[P_SCALE] * 31u + (uint32_t)TSEL->p[P_ROOT] * 131u + (uint32_t)TSEL->p[P_CHRD] * 7u +
               (uint32_t)TSEL->p[P_VOIC] * 17u + (uint32_t)TSEL->p[P_QUANT] * 41u + (uint32_t)TSEL->p[P_TRANS] * 59u +
               (uint32_t)song.sel * 977u;
    else if (l == LAYER_REC)
        sig += (uint32_t)ui_rec_prefs * 31u + (uint32_t)chain_busy() * 3u + (uint32_t)rec_clearable() * 5u + song.sel * 977u +
               (uint32_t)song.rec * 131u + (uint32_t)step_record_mask * 257u + (uint32_t)ui.cursor * 19u +
               (uint32_t)ui.bank * 43u + (uint32_t)ui_prefs2 * 61u +
#if FELUCCA_UNLEASHED
               (uint32_t)ul_ext.sk_rec_feel * 193u + (uint32_t)sk_take_cnt * 73u + steps_sig(TSEL) * 17u +
#endif
               0u;
    else if (l == LAYER_SEQ)
        sig += (uint32_t)drum_track(TSEL) * 31u + ui.lane * 5u + (uint32_t)chain_busy() * 3u + (uint32_t)TSEL->p[P_E0] * 131u + song.sel * 977u +
               (uint32_t)ui.cursor * 19u + (uint32_t)TSEL->p[P_SLEN] * 257u + (uint32_t)TSEL->p[P_SDIV] * 41u +
               (uint32_t)TSEL->p[P_SSWING] * 59u + (uint32_t)TSEL->p[P_SGATE] * 73u + steps_sig(TSEL) * 17u +
               (eu.on ? 7u + eu.hits * 13u + eu.steps * 1031u + eu.rot * 65537u : 0u);
    else
        sig += snd_id() * 31u + (uint32_t)preset_favorite() * 5u + (uint32_t)chain_busy() * 3u + up_gen * 101u +
#if FELUCCA_UNLEASHED
               (uint32_t)ui.edit_fam * 131u +
#endif
               eqa_sig() * 2654435761u;
    if (ui.force || sig != ui.layer_sig) {
        uint32_t sw = ul_lay.scr_w ? ul_lay.scr_w : UI_W;
        uint32_t gx = ul_lay.graph_x, gy = ul_lay.graph_y ? ul_lay.graph_y : Y_GRAPH;
        uint32_t gh = ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH;
        ui.layer_sig = sig;
#if FELUCCA_UNLEASHED
        if (sw >= 480u) {
            uint32_t pw = sw, half = ul_is_hd() ? ul_half_w() : 240u;
            uint32_t slice_h = CV_MAX / pw, y0 = 0;
            if (!slice_h) slice_h = 1u;
            if (slice_h > 124u) slice_h = 124u;
            while (y0 < gh) {
                uint32_t sh = (gh - y0) > slice_h ? slice_h : (gh - y0);
                cv_begin(pw, sh, T_BG);
                cv_oy = -(int32_t)y0;
                if (l == LAYER_EDIT) {
                    cv_rrect(3, 0, (int32_t)pw - 6, (int32_t)gh, 5, T_SURF, T_BG);
                    cv_bg = T_SURF;
                    layer_edit_wide();
                } else {
                    cv_rrect(3, 0, (int32_t)half - 6, (int32_t)gh, 5, T_SURF, T_BG);
                    cv_rrect((int32_t)half + 3, 0, (int32_t)(pw - half) - 6, (int32_t)gh, 5, T_SURF, T_BG);
                    cv_bg = T_SURF;
                    if (l == LAYER_FX)
                        layer_fx_wide();
                    else if (l == LAYER_GLO)
                        layer_glo_wide();
                    else if (l == LAYER_SCL)
                        layer_scl_wide();
                    else if (l == LAYER_SEQ)
                        layer_seq_wide();
                    else
                        layer_rec_wide();
                }
                cv_oy = 0;
                cv_blit(0, gy + y0);
                y0 += sh;
            }
        } else {
            cv_begin(240, gh, T_BG);
            cv_rrect(3, 0, 234, (int32_t)gh, 5, T_SURF, T_BG);
            cv_bg = T_SURF;
            if (l == LAYER_FX)
                layer_fx();
            else if (l == LAYER_GLO)
                layer_glo();
            else if (l == LAYER_SCL)
                layer_scl();
            else if (l == LAYER_SEQ)
                layer_seq();
            else if (l == LAYER_REC)
                layer_rec();
            else
                layer_edit();
            cv_blit(gx, gy);
        }
#else
        cv_begin(240, gh, T_BG);
        cv_rrect(3, 0, 234, (int32_t)gh, 5, T_SURF, T_BG);
        cv_bg = T_SURF;
        if (l == LAYER_FX)
            layer_fx();
        else if (l == LAYER_GLO)
            layer_glo();
        else if (l == LAYER_SCL)
            layer_scl();
        else if (l == LAYER_SEQ)
            layer_seq();
        else if (l == LAYER_REC)
            layer_rec();
        else
            layer_edit();
        cv_blit(gx, gy);
#endif
    }
    if (ui.force) {                                     /* the footer: what the keys, knobs and buttons do */
        uint32_t sw = ul_lay.scr_w ? ul_lay.scr_w : UI_W, fy = ul_lay.foot_y ? ul_lay.foot_y : UI_FOOT_Y;
        uint32_t fh = ul_is_hd() ? ul_foot_h() : H_FOOT;
        cv_begin(sw, fh, T_BG);
        const khint_t *ft = l == LAYER_FX && fx_key_held() ? FX_KEY_FOOT : l == LAYER_FX && perf_latch_on ? FX_LATCH_FOOT :
                            l == LAYER_GLO && ui.lock == LAYER_GLO ? GLO_LOCK_FOOT : l == LAYER_SEQ && eu.on ? EU_FOOT :
                            LAYERS[l].foot;
        int h = help_on() && help_row(l == LAYER_SEQ && eu.on ? H_EUCLID : HELP_LAYER[l], 21);
        cv_key_row(10, (int32_t)sw - 10, h ? 2 : (ul_is_hd() ? 11 : 9), ft, ft[2].act ? 3u : 2u, 7u, T_BG);
        cv_blit(0, fy);
        ui.foot_sig = 0;
    }
}
