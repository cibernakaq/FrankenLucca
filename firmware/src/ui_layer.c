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
    {B_SEQ, LK_SET, FAM_SEQ, "[SEQ] TOOLS", {{KC_KEYS, "TOOLS"}, {KC_OCTDN, "UNDO"}, {KC_SEQ, "DONE"}}},
    {B_REC, LK_SET, FAM_HOME, "[REC] SET", {{KC_KEYS, "RECORDING"}, {KC_OCTDN, "UNDO"}, {KC_REC, "DONE"}}},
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
    uint32_t m = !layer_allowed() || (ui.ly && (ui.ly_t0 & LY_DEAD)) ? 0u
               : ui.ly ? ly_bit(ui.ly) : layer_bits() & ~fm1_in.buttons;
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
    "GATE", "DUB", "NONE"};
static const char *const PF_CELL[PF_NFX] = {"1/8", "1/16", "1/32", "REV", "LPF", "HPF", "STOP", "FRZ", "OCT+", "OCT-",
    "FLNG", "PHSR", "VERB", "ECHO",
    "VIB", "DIVE", "ST8", "ST16", "HALF", "DEC-", "DEC+", "ATK+", "RND", "GATE", "DUB"};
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
        if (!key_black(k) && p < 4u)
            rec_key(p);
    } else if (l == LAYER_SEQ) {
        if (!key_black(k))
            tools_key(p);
        else if (p < NLANE && drum_track(TSEL)) {
            ui.lane = (uint8_t)p;                       /* (black keys 1..8: the lane, as on the grid) */
            eu_lane(TSEL);                              /* (EUCLID open: on that lane now) */
        }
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
        } else if (l == LAYER_SEQ) {                    /* the tools breathe (not while a song plays); DRUM: the lane */
            on = (b && p < NLANE && drum_track(TSEL) && p == ui.lane) || (!b && p == TL_EUCLID && eu.on);   /* lit, the */
            can = b ? p < NLANE && drum_track(TSEL) : tl_cell(TSEL, p) && !chain_busy();
        } else if (l == LAYER_REC && !b && p < 4u) {    /* a setting on (LEVEL: the click on) lit, the rest breathe; */
            on = p == 1u ? rp_get(RP_CLICK) != 0u : p == 2u ? rp_get(RP_COUNTIN) != 0u :   /* CLEAR: something to */
                 p == 3u && rp_get(RP_CLICK) != 0u;    /* clear, not while a song plays */
            can = p ? 1u : !chain_busy() && rec_clearable();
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
static const char B_NOTE[NTRK] = {'F', 'G', 'A', 'C'};  /* black keys 1..4: F# G# A# C# */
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
#define LFW_PAD_X(c) (6 + 57 * (int32_t)(c))
#define LFW_PAD_W 53
#define LFW_PAD_Y0 26
#define LFW_LATCH_X 176
#define LFW_LATCH_Y 5
#define LFW_LATCH_W 54
#define LFW_LATCH_H 15
#define LFW_PANIC_X 392
#define LFW_PANIC_Y 5
#define LFW_PANIC_W 78
#define LFW_PANIC_H 16
#define LFW_ROW_X 248
#define LFW_ROW_W 222
#define LFW_ROW_Y0 26
#define LFW_MUTE_X 274
#define LFW_SOLO_X 311
#define LFW_BTN_W 34
#define LFW_BTN_H 13

static int32_t lfw_pad_h(int32_t gh)
{
    int32_t h = (gh - LFW_PAD_Y0 - 18) / 4;
    return h < 22 ? 22 : h > 49 ? 49 : h;
}
static int32_t lfw_row_h(int32_t gh)
{
    int32_t h = (gh - 104) / 4;
    return h < 22 ? 22 : h > 33 ? 33 : h;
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
    if (e >= PF_NFX) {
        cv_text_in(px + 2, py + (ph >= 38 ? 22 : 13), pw - 4, &AF_S, "--", ink, fill);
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
        cv_text_in(px + 2, py + 18, pw - 4, &AF_S, l1, ink, fill);
        cv_text_in(px + 2, py + 31, pw - 4, &AF_S, l2, ink, fill);
    } else {
        cv_text_in(px + 2, py + 24, pw - 4, &AF_S, nm, ink, fill);
    }
}
static void layer_fx_wide(void)
{
    static const char *const SEND_TAG[4] = {"D", "C", "E", "R"};
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
    uint32_t held = perf_kill ? 0u : (perf_held | perf_latched), act = perf_act, ok = perf_avail();
    uint32_t ed = fx_key_held() ? key_place(fx_key_held() - 1u) : PF_KEYS;
    int32_t pad_h = lfw_pad_h(gh), row_h = lfw_row_h(gh);
    uint32_t p, ti, s;
    int32_t desc_y, desc_h;
    uint32_t act_cnt = 0u, top_fx = PF_N;
    int any_macro = (perf_k[0] | perf_k[1] | perf_k[2] | perf_k[3]) != 0;

    /* Left Pane (x = 4..234): Header + LATCH badge + 4x4 Punch-In FX pads */
    cv_text_on(8, 7, &AF_S, "PUNCH-IN FX", T_THEME, T_SURF);
    {
        uint16_t lfill = perf_latch_on ? T_ACCENT : T_RAISE;
        uint16_t link = perf_latch_on ? T_INK : T_TEXT;
        cv_rrect(LFW_LATCH_X, LFW_LATCH_Y, LFW_LATCH_W, LFW_LATCH_H, 3, lfill, T_SURF);
        cv_text_in(LFW_LATCH_X, LFW_LATCH_Y + 2, LFW_LATCH_W, &AF_S, perf_latch_on ? "LATCH" : "HOLD", link, lfill);
    }
    cv_rect(8, 22, 224, 1, T_RAISE);

    for (p = 0u; p < PF_KEYS; p++) {
        uint32_t e = perf_map[p];
        uint32_t st = p == ed ? LS_SEL : e >= PF_NFX || !((ok >> e) & 1u) ? LS_DIM
                    : !((held >> e) & 1u) ? LS_OFF : ((act >> e) & 1u) ? LS_HELD : LS_WAIT;
        uint32_t alt = ((st == LS_OFF || st == LS_DIM) && (p & 1u)) ? LS_ALT : 0u;
        int32_t px = LFW_PAD_X(p % 4u), py = LFW_PAD_Y0 + (pad_h + 4) * (int32_t)(p / 4u);
        uint16_t ink, fill;
        char n[4];
        n[0] = W_NOTE[p % 16u];
        n[1] = (char)('3' + (p >= 4u) + (p >= 11u));
        n[2] = 0;
        if (st == LS_HELD) {
            act_cnt++;
            if (top_fx == PF_N) top_fx = e;
            cv_frame(px - 1, py - 1, LFW_PAD_W + 2, pad_h + 2, T_ACCENT);
        } else if (st == LS_WAIT || st == LS_SEL) {
            if (top_fx == PF_N && st == LS_WAIT) top_fx = e;
            cv_frame(px - 1, py - 1, LFW_PAD_W + 2, pad_h + 2, T_THEME);
        }
        fill = lc_box(px, py, LFW_PAD_W, pad_h, lc_fill(st | alt, &ink));
        if (st == LS_HELD)
            cv_frame(px + 1, py + 1, LFW_PAD_W - 2, pad_h - 2, ink);
        cv_text_on(px + 4, py + 3, &AF_S, n, (st == LS_OFF || st == LS_DIM) ? T_MID : ink, fill);
        if (st == LS_HELD || st == LS_WAIT || st == LS_SEL)
            cv_text_r(px + LFW_PAD_W - 4, py + 3, &AF_S, st == LS_HELD ? "ON" : st == LS_SEL ? "ED" : "..", ink, fill);
        lfw_pad_name(px, py, LFW_PAD_W, pad_h, e, ink, fill);
    }

    /* Right Pane (x = 244..474): Track Mute/Solo T1..T4, Live Send Meters, ALL FX OFF Panic, Description/Intensity */
    cv_text_on(248, 7, &AF_S, "TRACKS & SENDS", T_THEME, T_SURF);
    {
        int panic_hot = !perf_kill && ((held & ~PF_MUTE) != 0u || any_macro);
        uint16_t pfill = panic_hot ? T_REC : T_RAISE;
        uint16_t pink = panic_hot ? T_INK : T_TEXT;
        cv_rrect(LFW_PANIC_X, LFW_PANIC_Y, LFW_PANIC_W, LFW_PANIC_H, 3, pfill, T_SURF);
        cv_text_in(LFW_PANIC_X, LFW_PANIC_Y + 2, LFW_PANIC_W, &AF_S, "ALL FX OFF", pink, pfill);
    }
    cv_rect(248, 22, 222, 1, T_RAISE);

    for (uint32_t k = 0u; k < 4u; k++) {
        ti = ui_bank_trk(k);
        int32_t ry = LFW_ROW_Y0 + (int32_t)k * (row_h + 4);
        int muted = trk[ti].p[P_MUTE] != 0 || ((held >> (PF_M1 + ti)) & 1u) != 0u;
        int soloed = ((perf_solo >> ti) & 1u) != 0u;
        int sel = (ti == (song.sel % NTRK));
        uint16_t rbg = sel ? T_RAISE : T_BG;
        uint16_t tc = muted ? T_DIM : T_TRK(ti);
        char tlbl[4];
        tlbl[0] = 'T'; tlbl[1] = (char)('1' + ti); tlbl[2] = 0;
        cv_rrect(LFW_ROW_X, ry, LFW_ROW_W, row_h, 3, rbg, T_SURF);
        cv_rect(LFW_ROW_X, ry + 2, 3, row_h - 4, tc);
        cv_text_on(255, ry + 3, &AF_S, tlbl, tc, rbg);
        {
            uint16_t mfill = muted ? T_KEY : T_SURF;
            uint16_t mink = muted ? T_INK : T_MID;
            uint16_t sfill = soloed ? T_ACCENT : T_SURF;
            uint16_t sink = soloed ? T_BG : T_MID;
            cv_rrect(LFW_MUTE_X, ry + 3, LFW_BTN_W, LFW_BTN_H, 2, mfill, rbg);
            cv_text_in(LFW_MUTE_X, ry + 4, LFW_BTN_W, &AF_S, "MUTE", mink, mfill);
            cv_rrect(LFW_SOLO_X, ry + 3, LFW_BTN_W, LFW_BTN_H, 2, sfill, rbg);
            cv_text_in(LFW_SOLO_X, ry + 4, LFW_BTN_W, &AF_S, "SOLO", sink, sfill);
        }
        cv_text_r(466, ry + 3, &AF_S, eng_abbr(ENGINES[trk[ti].eng_req % NENGINES]->name), muted ? T_DIM : T_MID, rbg);
        if (row_h >= 28) {
            for (s = 0u; s < 4u; s++) {
                int32_t mx = 255 + (int32_t)s * 53;
                int32_t raw = trk[ti].p[P_DIST + s];
                int throw_on = (s == 2u && ((act >> PF_ETHR) & 1u)) || (s == 3u && ((act >> PF_RTHR) & 1u));
                int32_t v = throw_on ? 127 : clamp(raw, 0, 127);
                int32_t fw = v ? clamp(v * 35 / 127, 2, 35) : 0;
                uint16_t mc = throw_on ? T_ACCENT : (s == 0u ? T_THEME : T_TRK(ti));
                cv_text_on(mx, ry + 18, &AF_S, SEND_TAG[s], v ? T_TEXT : T_DIM, rbg);
                cv_rect(mx + 12, ry + 20, 35, 7, T_SURF);
                if (fw > 0)
                    cv_rect(mx + 12, ry + 20, fw, 7, muted ? T_DIM : mc);
            }
        }
    }

    desc_y = LFW_ROW_Y0 + 4 * (row_h + 4);
    desc_h = gh - desc_y - 6;
    if (desc_h >= 34) {
        char dbuf[36], pct[16];
        int32_t m0 = perf_k[0] < 0 ? -perf_k[0] : perf_k[0];
        int32_t m1 = perf_k[1], m2 = perf_k[2], m3 = 100 - perf_k[3];
        int32_t inten = m0 > m1 ? m0 : m1;
        if (m2 > inten) inten = m2;
        if (top_fx < PF_NFX && m3 > inten) inten = m3;
        if (top_fx < PF_NFX && inten < 50) inten = 75;
        inten = clamp(inten, 0, 100);
        cv_rrect(LFW_ROW_X, desc_y, LFW_ROW_W, desc_h, 4, T_BG, T_SURF);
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
        cv_free_text(254, desc_y + 4, &AF_S, dbuf, top_fx < PF_NFX ? T_ACCENT : T_TEXT, T_BG, 210);
        if (desc_h >= 48) {
            str_cpy(pct, "FLT ", sizeof pct);
            fmt_int(pct + 4, perf_k[0]);
            str_cpy(pct + str_len(pct), "  THR ", sizeof pct - str_len(pct));
            fmt_int(pct + str_len(pct), perf_k[2]);
            cv_text_on(254, desc_y + 20, &AF_S, pct, T_MID, T_BG);
            fmt_int(pct, inten);
            str_cpy(pct + str_len(pct), "%", sizeof pct - str_len(pct));
            cv_text_r(464, desc_y + 20, &AF_S, pct, inten ? T_TEXT : T_DIM, T_BG);
            cv_rect(254, desc_y + 36, 210, 10, T_SURF);
            if (inten > 0) {
                int32_t iw = clamp(inten * 210 / 100, 4, 210);
                cv_rect(254, desc_y + 36, iw, 10, top_fx < PF_NFX ? T_ACCENT : T_THEME);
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
    int32_t pad_h = lfw_pad_h(gh), row_h = lfw_row_h(gh);
    uint32_t p, ti;

    if (sw < 480)
        return 0;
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

    if (layer_fx_touch_in(rx, ry, LFW_LATCH_X, LFW_LATCH_Y, LFW_LATCH_W, LFW_LATCH_H)) {
        perf_latch_on = (uint8_t)!perf_latch_on;
        ui_message(perf_latch_on ? "FX LATCH ON" : "FX HOLD MODE");
        ui.force = 1;
        return 1;
    }
    if (layer_fx_touch_in(rx, ry, LFW_PANIC_X, LFW_PANIC_Y, LFW_PANIC_W, LFW_PANIC_H)) {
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
        int32_t px = LFW_PAD_X(p % 4u), py = LFW_PAD_Y0 + (pad_h + 4) * (int32_t)(p / 4u);
        if (layer_fx_touch_in(rx, ry, px, py, LFW_PAD_W, pad_h)) {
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
        int32_t rry = LFW_ROW_Y0 + (int32_t)k * (row_h + 4);
        if (layer_fx_touch_in(rx, ry, LFW_MUTE_X, rry + 3, LFW_BTN_W, LFW_BTN_H)) {
            trk[ti].p[P_MUTE] = trk[ti].p[P_MUTE] ? 0 : 1;
            ui.force = 1;
            return 1;
        }
        if (layer_fx_touch_in(rx, ry, LFW_SOLO_X, rry + 3, LFW_BTN_W, LFW_BTN_H)) {
            perf_solo ^= (uint8_t)(1u << ti);
            ui.force = 1;
            return 1;
        }
        if (layer_fx_touch_in(rx, ry, LFW_ROW_X, rry, LFW_ROW_W, row_h)) {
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
static void layer_edit_wide(void)
{
    static const char *const FAM_TABS[UL_EFAM_N] = {"1:HYB", "2:VA", "3:FM", "4:PHY", "5:SMP", "6:BIO", "7:MOD", "8:EXP"};
    uint32_t f = ul_edit_fam_idx(), fs = ul_edit_fam_start(f), fc = ul_edit_fam_count(f);
    uint32_t cur_eng = TSEL->eng_req % NENGINES, cur_fam = ul_efam_of_eng(cur_eng);
    uint32_t i, na = eqa_count(TSEL);
    int32_t y_eq = 192;
    for (i = 0; i < UL_EFAM_N; i++) {
        int32_t tx = 6 + (int32_t)i * 59;
        uint32_t st = i == f ? LS_SEL : i == cur_fam ? LS_WAIT : LS_OFF;
        uint16_t ink, fill = lc_box(tx, 6, 56, 20, lc_fill(st, &ink));
        cv_text_in(tx, 6 + CAP_IN(S, 20), 56, &AF_S, FAM_TABS[i], ink, fill);
    }
    for (i = 0; i < fc && (fs + i) < NENG_SHOWN; i++) {
        int32_t col = (int32_t)(i % 4u), row = (int32_t)(i / 4u);
        int32_t cx = 8 + col * 117, cy = 30 + row * 33;
        uint32_t ev = eng_vis(fs + i);
        const engine_t *en = ENGINES[ev % NENGINES];
        uint32_t st = ev == cur_eng ? LS_SEL : (i & 1u) ? (LS_OFF | LS_ALT) : LS_OFF;
        uint16_t ink, fill = lc_box(cx, cy, 113, 29, lc_fill(st, &ink));
        cv_icon_in(cx + 4, cy, 0, 29, 12, engine_icon(en->name), ink, fill);
        cv_free_text(cx + 19, cy + CAP_IN(S, 29), &AF_S, en->name, ink, fill, 90);
    }
    {
        uint16_t ink, fill = lc_box(8, 165, 113, 22, lc_fill(chain_busy() ? LS_DIM : LS_OFF, &ink));
        cv_icon_in(14, 165, 0, 22, 12, ICON_X_WARN, ink, fill);
        cv_text_in(26, 165 + CAP_IN(S, 22), 90, &AF_S, "INIT", ink, fill);
        fill = lc_box(125, 165, 113, 22, lc_fill(chain_busy() ? LS_DIM : LS_OFF, &ink));
        cv_text_in(125, 165 + CAP_IN(S, 22), 113, &AF_S, "CLEAN", ink, fill);
        fill = lc_box(242, 165, 230, 22, lc_fill(LS_OFF, &ink));
        {
            char info[40];
            str_cpy(info, ENGINES[cur_eng]->name, sizeof info);
            str_cpy(info + str_len(info), " (", sizeof info - str_len(info));
            fmt_int(info + str_len(info), (int32_t)(eng_rank(cur_eng) + 1u));
            str_cpy(info + str_len(info), "/", sizeof info - str_len(info));
            fmt_int(info + str_len(info), (int32_t)NENG_SHOWN);
            str_cpy(info + str_len(info), ") [K4] FAM", sizeof info - str_len(info));
            cv_text_in(244, 165 + CAP_IN(S, 22), 226, &AF_S, info, T_MID, fill);
        }
    }
    if (na) {
        uint32_t w = (464u - 4u * (na - 1u)) / na;
        for (i = 0; i < na; i++) {
            const eqa_t *a = eqa_of(TSEL, i);
            uint32_t on = a->on(TSEL, a->arg) != 0u, st = a->show == EQ_SHOW_MUTE ? (on ? LS_OFF : LS_MUTE)
                        : on ? (a->kind == LK_HOLD ? LS_HELD : LS_SEL) : LS_OFF;
            int32_t ax = 8 + (int32_t)((w + 4u) * i), j;
            uint16_t ink, fill = lc_box(ax, y_eq, (int32_t)w, 26, lc_fill(st, &ink));
            cv_text_in(ax, y_eq + CAP_IN(S, 26), (int32_t)w, &AF_S, a->name(TSEL, a->arg), ink, fill);
            for (j = 0; a->kind == LK_HOLD && j < 4; j++)
                cv_rect(ax + (int32_t)w - 7 + j, y_eq + 2 + j, 4 - j, 1, ink);
        }
    } else {
        const engine_t *en = ENGINES[cur_eng];
        uint32_t total = 0, cur = eng_list_pos(&total), u = user_of(TSEL);
        uint16_t ink, fill = lc_box(8, y_eq, 464, 28, lc_fill(LS_OFF, &ink));
        char s[40], tag[8], nm[16];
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
        cv_text_on(16, y_eq + 9, &AF_M, s, T_TEXT, fill);
        cv_icon_in(446, y_eq, 0, 28, 12, ICON_X_STAR, preset_favorite() ? T_ACCENT : T_DIM, fill);
        cv_text_r(442, y_eq + 10, &AF_S, "HOLD [K1-K4]", T_DIM, fill);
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
    char n[3] = {0, 0, 0}, nm[8];
    if (eu.on)
        layer_euclid();
    for (p = 0; p < TL_DOUBLE && !eu.on; p++) {
        if (!tl_cell(TSEL, p))
            continue;
        n[0] = W_NOTE[p];
        str_cpy(nm, TL_NAME[p], sizeof nm);
        if (p >= TL_LCLR) {                             /* the lane's: "CLR BD" */
            str_cpy(nm + str_len(nm), " ", 2);
            str_cpy(nm + str_len(nm), drum_lane_abbr(TSEL, ui.lane), sizeof nm - str_len(nm));
        }
        lcell(LC_X(p % 4u), 4 + 32 * (int32_t)(p / 4u), 28, n, TL_ICON[p], 0, nm, st, 0);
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
        n[0] = W_NOTE[p];
        GFX_HOOK_ALIGN(0, 100, 0, 118, AL_V, "tools resize cell on its middle");
        cv_text_on(x + 5, 100 + CAP_IN(S, 18), &AF_S, n, fill == T_RAISE || fill == T_SURF ? T_MID : ink, fill);
        GFX_HOOK_ALIGN(0, 100, 0, 118, AL_V, "tools resize cell on its middle");
        cv_text_r(x + 26, 100 + CAP_IN(S, 18), &AF_S, p == TL_DOUBLE ? "x2" : "/2", ink, fill);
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
    char n[3] = {0, 0, 0}, b[16];
    for (r = 0; r < 4u; r++) {
        int32_t y = 4 + (LR_H + 4) * (int32_t)r, x = 6, vx = 6 + LR_KW + 4;
        uint32_t dim = r == 0u && (chain_busy() || !rec_clearable());
        uint16_t ink, fill = lc_box(x, y, LR_KW, LR_H, lc_fill(dim ? LS_DIM : LS_OFF, &ink));
        n[0] = W_NOTE[r];
        GFX_HOOK_ALIGN(0, y, 0, y + LR_H, AL_V, "rec layer key cell on its middle");
        cv_text_on(x + 5, y + CAP_IN(S, LR_H), &AF_S, n, fill == T_RAISE || fill == T_SURF ? T_MID : ink, fill);
        GFX_HOOK_ALIGN(0, y, 0, y + LR_H, AL_V, "rec layer key cell on its middle");
        cv_icon_in(x + 15, y, 0, LR_H, 12, r ? RL_ICON[r - 1u] : ICON_CLEAR, ink, fill);
        GFX_HOOK_ALIGN(0, y, 0, y + LR_H, AL_V, "rec layer key cell on its middle");
        cv_text_r(x + LR_KW - 5, y + CAP_IN(S, LR_H), &AF_S, r ? RL_LABEL[r - 1u] : "CLEAR", ink, fill);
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
        uint32_t f = ul_edit_fam_idx(), fs = ul_edit_fam_start(f), fc = ul_edit_fam_count(f);
        int32_t y_eq = 192;
        for (i = 0; i < UL_EFAM_N; i++) {
            int32_t tx = 6 + (int32_t)i * 59;
            if (layer_wide_in(rx, ry, tx, 6, 56, 20)) {
                ui.edit_fam = (uint8_t)i;
                ui_say("FAM ", UL_ENG_FAM[i].short_name);
                ui.force = 1;
                return 1;
            }
        }
        for (i = 0; i < fc && (fs + i) < NENG_SHOWN; i++) {
            int32_t col = (int32_t)(i % 4u), row = (int32_t)(i / 4u);
            int32_t cx = 8 + col * 117, cy = 30 + row * 33;
            if (layer_wide_in(rx, ry, cx, cy, 113, 29)) {
                edit_load(eng_vis(fs + i), 0);
                ui.force = 1;
                return 1;
            }
        }
        if (layer_wide_in(rx, ry, 8, 165, 113, 22)) {
            if (chain_busy())
                ui_message("STOP TO EDIT");
            else
                confirm_open(CF_INIT_SOUND, song.sel);
            ui.force = 1;
            return 1;
        }
        if (layer_wide_in(rx, ry, 125, 165, 113, 22)) {
            if (chain_busy())
                ui_message("STOP TO EDIT");
            else
                confirm_open(CF_CLEAN_SOUND, song.sel);
            ui.force = 1;
            return 1;
        }
        if (layer_wide_in(rx, ry, 242, 165, 230, 22)) {
            ui.edit_fam = (uint8_t)((ui.edit_fam + 1u) % UL_EFAM_N);
            ui_say("FAM ", UL_ENG_FAM[ui.edit_fam].short_name);
            ui.force = 1;
            return 1;
        }
        if (na) {
            uint32_t w = (464u - 4u * (na - 1u)) / na;
            for (i = 0; i < na; i++) {
                int32_t ax = 8 + (int32_t)((w + 4u) * i);
                if (layer_wide_in(rx, ry, ax, y_eq, (int32_t)w, 26)) {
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
            if (layer_wide_in(rx, ry, 436, y_eq, 36, 28)) {
                preset_mark(!preset_favorite());
                ui.force = 1;
                return 1;
            }
            if (layer_wide_in(rx, ry, 8, y_eq, 428, 28)) {
                edit_load(NENGINES, rx < 222 ? -1 : 1);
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
static void layer_glo_wide(void)
{
    static const char *const TONE_LBL[3] = {"FULL", "SOFT", "NIGHT"};
    static const char *const USB_N[5] = {"OFF", "WAIT", "BUS", "ENUM", "MIDI"};
    uint32_t ti, usb_st = !usb.up ? 0u : usb.config ? 4u : usb.setups ? 3u : usb.sof_seen ? 2u : 1u;
    uint32_t cpu = (uint32_t)(song.cpu_q8 * 100u / 256u);
    char b[24];

    /* Left Pane */
    cv_text_on(10, 7, &AF_S, "GLOBAL QUICK", T_THEME, T_SURF);
    {
        uint16_t pbg = song.playing ? T_ACCENT : T_RAISE;
        uint16_t pfg = song.playing ? T_INK : T_TEXT;
        cv_rrect(178, 5, 52, 16, 3, pbg, T_SURF);
        cv_text_in(178, 5 + CAP_IN(S, 16), 52, &AF_S, song.playing ? "PLAY" : "STOP", pfg, pbg);
    }
    cv_rect(10, 23, 220, 1, T_RAISE);

    /* BPM row (y = 26..52) */
    cv_rrect(8, 26, 224, 26, 4, T_BG, T_SURF);
    cv_text_on(14, 26 + CAP_IN(S, 26), &AF_S, "BPM", T_MID, T_BG);
    fmt_int(b, song.g[G_BPM]);
    cv_text_on(52, 26 + CAP_IN(M, 26), &AF_M, b, song.g[G_CLOCK] ? T_MID : T_THEME, T_BG);
    cv_rrect(126, 29, 26, 20, 3, song.g[G_CLOCK] ? T_DIM : T_KEY, T_BG);
    cv_text_in(126, 29 + CAP_IN(S, 20), 26, &AF_S, "-", T_INK, song.g[G_CLOCK] ? T_DIM : T_KEY);
    cv_rrect(156, 29, 26, 20, 3, song.g[G_CLOCK] ? T_DIM : T_KEY, T_BG);
    cv_text_in(156, 29 + CAP_IN(S, 20), 26, &AF_S, "+", T_INK, song.g[G_CLOCK] ? T_DIM : T_KEY);
    cv_rrect(186, 29, 42, 20, 3, song.g[G_CLOCK] ? T_DIM : T_THEME, T_BG);
    cv_text_in(186, 29 + CAP_IN(S, 20), 42, &AF_S, "TAP", T_INK, song.g[G_CLOCK] ? T_DIM : T_THEME);

    /* Toggle Rows: SYNC, METRONOME, COUNT-IN, TONE (y = 56..168, 4 rows * 28px) */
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
        for (r = 0; r < 4u; r++) {
            int32_t ry = 56 + (int32_t)r * 28;
            uint16_t pbg = act[r] ? T_THEME : T_RAISE;
            uint16_t pfg = act[r] ? T_INK : T_TEXT;
            cv_rrect(8, ry, 224, 24, 4, T_BG, T_SURF);
            cv_text_on(14, ry + CAP_IN(S, 24), &AF_S, lbl[r], T_TEXT, T_BG);
            cv_rrect(136, ry + 2, 92, 20, 3, pbg, T_BG);
            cv_text_in(136, ry + 2 + CAP_IN(S, 20), 92, &AF_S, val[r], pfg, pbg);
        }
    }

    /* Bottom HW Key Action Pads (y = 172..228) */
    {
        const char *kn[4] = {"C4", "D4", "E4", "F4"};
        const char *kl[4] = {"UNMUTE", "LEARN", "FILL", "TAP"};
        uint32_t st[4] = {LS_OFF, ui.ml.on ? LS_SEL : LS_OFF, seq_fill ? LS_HELD : LS_OFF, song.g[G_CLOCK] ? LS_DIM : LS_OFF};
        uint32_t k;
        for (k = 0; k < 4u; k++) {
            int32_t px = 8 + (int32_t)k * 57;
            uint16_t ink, fill = lc_box(px, 172, 53, 56, lc_fill(st[k], &ink));
            cv_text_on(px + 5, 176, &AF_S, kn[k], st[k] == LS_OFF ? T_MID : ink, fill);
            cv_text_in(px, 200, 53, &AF_S, kl[k], ink, fill);
        }
    }

    /* Right Pane: Live Track Overview & Clock Telemetry */
    cv_text_on(250, 7, &AF_S, "TRACKS & CLOCK", T_THEME, T_SURF);
    str_cpy(b, "CPU ", sizeof b);
    fmt_int(b + 4, (int32_t)cpu);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(470, 7, &AF_S, b, cpu > 80u ? T_WARN : T_MID, T_SURF);
    cv_rect(250, 23, 220, 1, T_RAISE);

    for (uint32_t k = 0; k < 4u; k++) {
        ti = ui_bank_trk(k);
        int32_t ry = 26 + (int32_t)k * 35;
        int muted = trk[ti].p[P_MUTE] != 0;
        int soloed = ((perf_solo >> ti) & 1u) != 0u;
        int sel = (ti == song.sel % NTRK);
        uint16_t rbg = sel ? T_RAISE : T_BG;
        uint16_t tc = muted ? T_DIM : T_TRK(ti);
        int32_t lvl = clamp(trk[ti].p[P_LEVEL], 0, 127);
        int32_t fw = lvl ? clamp(lvl * 78 / 127, 2, 78) : 0;
        int32_t mtr = clamp((int32_t)ts.meter[ti] * 78 / (TS_MH - 2), 0, 78);
        char tl[4] = {'T', (char)('1' + ti), 0, 0};

        cv_rrect(248, ry, 224, 32, 4, rbg, T_SURF);
        cv_rect(248, ry + 3, 3, 26, tc);
        cv_text_on(255, ry + 3, &AF_S, tl, tc, rbg);
        cv_text_on(274, ry + 3, &AF_S, eng_abbr(ENGINES[trk[ti].eng_req % NENGINES]->name), muted ? T_DIM : T_TEXT, rbg);
        if ((song.rec >> ti) & 1u)
            cv_text_on(314, ry + 3, &AF_S, "REC", T_REC, rbg);

        /* Level + live meter bar */
        cv_rect(255, ry + 19, 78, 8, T_SURF);
        if (fw > 0)
            cv_rect(255, ry + 19, fw, 4, muted ? T_DIM : tc);
        if (mtr > 0)
            cv_rect(255, ry + 24, mtr, 3, muted ? T_DIM : T_ACCENT);

        cv_rrect(396, ry + 6, 34, 20, 3, muted ? T_KEY : T_SURF, rbg);
        cv_text_in(396, ry + 6 + CAP_IN(S, 20), 34, &AF_S, "MUTE", muted ? T_INK : T_MID, muted ? T_KEY : T_SURF);
        cv_rrect(434, ry + 6, 34, 20, 3, soloed ? T_ACCENT : T_SURF, rbg);
        cv_text_in(434, ry + 6 + CAP_IN(S, 20), 34, &AF_S, "SOLO", soloed ? T_BG : T_MID, soloed ? T_ACCENT : T_SURF);
    }

    /* Clock Telemetry Card (y = 168..232) */
    cv_rrect(248, 168, 224, 62, 4, T_BG, T_SURF);
    cv_text_on(255, 174, &AF_S, "CLOCK TELEMETRY", T_THEME, T_BG);
    str_cpy(b, "CLK ", sizeof b);
    str_cpy(b + 4, N_CLOCK[(uint32_t)song.g[G_CLOCK] % 3u], sizeof b - 4);
    cv_text_on(255, 192, &AF_S, b, T_TEXT, T_BG);
    str_cpy(b, "SWG ", sizeof b);
    fmt_int(b + 4, song.g[G_SWING]);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(464, 192, &AF_S, b, T_TEXT, T_BG);
    str_cpy(b, "USB ", sizeof b);
    str_cpy(b + 4, USB_N[usb_st], sizeof b - 4);
    cv_text_on(255, 210, &AF_S, b, T_MID, T_BG);
    cv_text_r(464, 210, &AF_S, song.playing ? "TRANSPORT RUN" : "TRANSPORT STOP", song.playing ? T_ACCENT : T_DIM, T_BG);
}

static int layer_glo_touch(uint32_t kind, int32_t x, int32_t y)
{
    int32_t sw = (int32_t)(ul_lay.scr_w ? ul_lay.scr_w : UI_W);
    int32_t gy = (int32_t)(ul_lay.graph_y ? ul_lay.graph_y : Y_GRAPH);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
    int32_t rx = x - (int32_t)ul_lay.graph_x, ry = y - gy;
    uint32_t ti, k;
    if (sw < 480)
        return 0;
    if (kind != 0u)
        return 1;
    if (rx < 0 || rx >= sw || ry < 0 || ry >= gh)
        return 0;

    if (layer_wide_in(rx, ry, 178, 5, 52, 16) && !chain_busy()) {
        transport_req = song.playing ? 2u : 1u;
        ui.force = 1;
        return 1;
    }
    if (layer_wide_in(rx, ry, 126, 29, 26, 20) && !song.g[G_CLOCK]) {
        song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] - 1, GP[G_BPM].min, GP[G_BPM].max);
        ui.bpm_t = 40;
        ui.force = 1;
        return 1;
    }
    if (layer_wide_in(rx, ry, 156, 29, 26, 20) && !song.g[G_CLOCK]) {
        song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + 1, GP[G_BPM].min, GP[G_BPM].max);
        ui.bpm_t = 40;
        ui.force = 1;
        return 1;
    }
    if (layer_wide_in(rx, ry, 186, 29, 42, 20)) {
        glo_tap();
        ui.force = 1;
        return 1;
    }
    for (k = 0; k < 4u; k++) {
        int32_t rry = 56 + (int32_t)k * 28;
        if (layer_wide_in(rx, ry, 8, rry, 224, 24)) {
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
        int32_t px = 8 + (int32_t)k * 57;
        if (layer_wide_in(rx, ry, px, 172, 53, 56)) {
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
        int32_t try_y = 26 + (int32_t)k * 35;
        if (layer_wide_in(rx, ry, 396, try_y + 6, 34, 20)) {
            trk[ti].p[P_MUTE] = (int16_t)!trk[ti].p[P_MUTE];
            ui.force = 1;
            return 1;
        }
        if (layer_wide_in(rx, ry, 434, try_y + 6, 34, 20)) {
            perf_solo ^= (uint8_t)(1u << ti);
            ui.force = 1;
            return 1;
        }
        if (layer_wide_in(rx, ry, 248, try_y, 224, 32)) {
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
static void layer_scl_wide(void)
{
    static const uint8_t WK_PC[7] = {0u, 2u, 4u, 5u, 7u, 9u, 11u};
    static const uint8_t BK_PC[5] = {1u, 3u, 6u, 8u, 10u};
    static const uint8_t BK_SLOT[5] = {0u, 1u, 3u, 4u, 5u};
    uint32_t root = (uint32_t)TSEL->p[P_ROOT] % 12u;
    uint32_t sc = (uint32_t)TSEL->p[P_SCALE];
    uint32_t mask = scale_mask(TSEL);
    uint32_t i, deg_cnt = 0u, oct;
    char hdr[24], deg_buf[36];

    /* Left Pane */
    str_cpy(hdr, N_NOTE[root], sizeof hdr);
    str_cpy(hdr + str_len(hdr), " ", sizeof hdr - str_len(hdr));
    str_cpy(hdr + str_len(hdr), TP[P_SCALE].names[sc % ((uint32_t)TP[P_SCALE].max + 1u)], sizeof hdr - str_len(hdr));
    cv_text_on(10, 7, &AF_S, "SCALE & ROOT", T_THEME, T_SURF);
    cv_text_r(230, 7, &AF_S, hdr, T_ACCENT, T_SURF);
    cv_rect(10, 22, 220, 1, T_RAISE);

    /* 12 Root Pills (2 rows x 6) */
    for (i = 0; i < 12u; i++) {
        int32_t px = 8 + (int32_t)(i % 6u) * 37;
        int32_t py = 26 + (int32_t)(i / 6u) * 20;
        int on = (i == root);
        int in_sc = ((mask >> ((i + 12u - root) % 12u)) & 1u) != 0u;
        uint16_t fill = on ? T_ACCENT : in_sc ? T_RAISE : T_BG;
        uint16_t ink = on ? T_INK : in_sc ? T_TEXT : T_DIM;
        cv_rrect(px, py, 35, 17, 3, fill, T_SURF);
        cv_text_in(px, py + CAP_IN(S, 17), 35, &AF_S, N_NOTE[i], ink, fill);
    }

    /* 16 Scale Grid (4x4) */
    for (i = 0; i < 16u && i <= (uint32_t)TP[P_SCALE].max; i++) {
        int32_t sx = 8 + (int32_t)(i % 4u) * 57;
        int32_t sy = 70 + (int32_t)(i / 4u) * 32;
        uint16_t ink, fill = lc_box(sx, sy, 53, 28, lc_fill(i == sc ? LS_SEL : LS_OFF, &ink));
        cv_text_in(sx, sy + CAP_IN(S, 28), 53, &AF_S, TP[P_SCALE].names[i], ink, fill);
    }

    /* Chord & Voicing Quick Pills */
    {
        uint32_t ch = (uint32_t)TSEL->p[P_CHRD];
        uint32_t vo = (uint32_t)TSEL->p[P_VOIC];
        cv_rrect(8, 202, 110, 28, 4, T_BG, T_SURF);
        cv_text_on(13, 205, &AF_S, "CHORD", T_MID, T_BG);
        cv_text_on(13, 217, &AF_S, TP[P_CHRD].names[ch % ((uint32_t)TP[P_CHRD].max + 1u)], T_THEME, T_BG);
        cv_rrect(122, 202, 110, 28, 4, T_BG, T_SURF);
        cv_text_on(127, 205, &AF_S, "VOIC", T_MID, T_BG);
        cv_text_on(127, 217, &AF_S, TP[P_VOIC].names[vo % ((uint32_t)TP[P_VOIC].max + 1u)], T_THEME, T_BG);
    }

    /* Right Pane: 2-Octave Piano Scale Keyboard */
    for (i = 0; i < 12u; i++)
        if ((mask >> i) & 1u) deg_cnt++;
    cv_text_on(250, 7, &AF_S, "2-OCTAVE KEYBOARD", T_THEME, T_SURF);
    fmt_int(hdr, (int32_t)deg_cnt);
    str_cpy(hdr + str_len(hdr), " NOTES", sizeof hdr - str_len(hdr));
    cv_text_r(470, 7, &AF_S, hdr, T_MID, T_SURF);
    cv_rect(250, 22, 220, 1, T_RAISE);

    /* White Keys (14 keys across x = 248..472, y = 28..146) */
    for (oct = 0; oct < 2u; oct++) {
        uint32_t wk;
        for (wk = 0; wk < 7u; wk++) {
            uint32_t k = oct * 7u + wk;
            uint32_t pc = WK_PC[wk];
            uint32_t semi = (pc + 12u - root) % 12u;
            int is_root = (semi == 0u);
            int in_sc = ((mask >> semi) & 1u) != 0u;
            int32_t kx = 248 + (int32_t)k * 16;
            uint16_t fill = is_root ? T_ACCENT : in_sc ? T_THEME : T_RAISE;
            uint16_t ink = (is_root || in_sc) ? T_INK : T_DIM;
            char nch[2] = {N_NOTE[pc][0], 0};
            cv_rect(kx, 28, 15, 118, fill);
            cv_text_in(kx, 126, 15, &AF_S, is_root ? "R" : nch, ink, fill);
            if (in_sc && !is_root)
                cv_rect(kx + 5, 114, 5, 5, ink);
        }
    }

    /* Black Keys (10 keys, y = 28..92) */
    for (oct = 0; oct < 2u; oct++) {
        uint32_t bk;
        for (bk = 0; bk < 5u; bk++) {
            uint32_t pc = BK_PC[bk];
            uint32_t semi = (pc + 12u - root) % 12u;
            int is_root = (semi == 0u);
            int in_sc = ((mask >> semi) & 1u) != 0u;
            int32_t kx = 248 + (int32_t)(oct * 7u + BK_SLOT[bk]) * 16 + 10;
            uint16_t fill = is_root ? T_ACCENT : in_sc ? T_THEME : T_BG;
            uint16_t ink = (is_root || in_sc) ? T_INK : T_DIM;
            cv_rect(kx, 28, 12, 66, fill);
            cv_frame(kx, 28, 12, 66, T_SURF);
            if (is_root || in_sc)
                cv_text_in(kx, 72, 12, &AF_S, is_root ? "R" : "*", ink, fill);
        }
    }

    /* Scale Degrees & Notes Summary Card (y = 152..230) */
    cv_rrect(248, 152, 224, 78, 4, T_BG, T_SURF);
    cv_text_on(255, 157, &AF_S, "SCALE NOTES", T_THEME, T_BG);
    deg_buf[0] = 0;
    for (i = 0; i < 12u; i++) {
        if ((mask >> i) & 1u) {
            uint32_t pc = (root + i) % 12u;
            if (deg_buf[0]) str_cpy(deg_buf + str_len(deg_buf), " ", sizeof deg_buf - str_len(deg_buf));
            str_cpy(deg_buf + str_len(deg_buf), N_NOTE[pc], sizeof deg_buf - str_len(deg_buf));
        }
    }
    cv_free_text(255, 174, &AF_M, deg_buf, T_TEXT, T_BG, 210);
    {
        uint32_t q = (uint32_t)TSEL->p[P_QUANT];
        str_cpy(hdr, "QUANT: ", sizeof hdr);
        str_cpy(hdr + 7, TP[P_QUANT].names[q % ((uint32_t)TP[P_QUANT].max + 1u)], sizeof hdr - 7);
        cv_text_on(255, 196, &AF_S, hdr, T_MID, T_BG);
        str_cpy(hdr, "TRN ", sizeof hdr);
        fmt_int(hdr + 4, TSEL->p[P_TRANS]);
        cv_text_r(464, 196, &AF_S, hdr, T_MID, T_BG);
    }
    cv_text_on(255, 212, &AF_S, "TAP KEY OR ROOT PILL TO SET", T_DIM, T_BG);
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
    uint32_t i, oct;
    if (sw < 480)
        return 0;
    if (kind != 0u)
        return 1;
    if (rx < 0 || rx >= sw || ry < 0 || ry >= gh)
        return 0;

    for (i = 0; i < 12u; i++) {
        int32_t px = 8 + (int32_t)(i % 6u) * 37;
        int32_t py = 26 + (int32_t)(i / 6u) * 20;
        if (layer_wide_in(rx, ry, px, py, 35, 17)) {
            TSEL->p[P_ROOT] = (int16_t)i;
            ui.force = 1;
            return 1;
        }
    }
    for (i = 0; i < 16u && i <= (uint32_t)TP[P_SCALE].max; i++) {
        int32_t sx = 8 + (int32_t)(i % 4u) * 57;
        int32_t sy = 70 + (int32_t)(i / 4u) * 32;
        if (layer_wide_in(rx, ry, sx, sy, 53, 28)) {
            TSEL->p[P_SCALE] = (int16_t)i;
            ui.force = 1;
            return 1;
        }
    }
    if (layer_wide_in(rx, ry, 8, 202, 110, 28)) {
        TSEL->p[P_CHRD] = (int16_t)((TSEL->p[P_CHRD] + 1) % (TP[P_CHRD].max + 1));
        ui.force = 1;
        return 1;
    }
    if (layer_wide_in(rx, ry, 122, 202, 110, 28)) {
        TSEL->p[P_VOIC] = (int16_t)((TSEL->p[P_VOIC] + 1) % (TP[P_VOIC].max + 1));
        ui.force = 1;
        return 1;
    }
    for (oct = 0; oct < 2u; oct++) {
        uint32_t bk;
        for (bk = 0; bk < 5u; bk++) {
            int32_t kx = 248 + (int32_t)(oct * 7u + BK_SLOT[bk]) * 16 + 10;
            if (layer_wide_in(rx, ry, kx, 28, 12, 66)) {
                TSEL->p[P_ROOT] = (int16_t)BK_PC[bk];
                ui.force = 1;
                return 1;
            }
        }
    }
    for (oct = 0; oct < 2u; oct++) {
        uint32_t wk;
        for (wk = 0; wk < 7u; wk++) {
            int32_t kx = 248 + (int32_t)(oct * 7u + wk) * 16;
            if (layer_wide_in(rx, ry, kx, 28, 15, 118)) {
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
static void layer_seq_wide(void)
{
    static const char *const SHORT_TL[12] = {
        "CLEAR", "REV", "NUDG<", "NUDG>",
        "RND",   "COOK", "BEAT",  "EUCLD",
        "L.CLR", "L.REV","L.FIL", "L.RND"
    };
    uint32_t len = tl_len(TSEL), base = (ui.cursor / 64u) * 64u, vis = len > base ? len - base : 0u;
    uint32_t drum = (uint32_t)drum_track(TSEL), st_dim = chain_busy() ? LS_DIM : LS_OFF;
    uint32_t i, hits = 0u;
    char b[24];
    if (vis > 64u) vis = 64u;

    /* Left Pane */
    cv_text_on(10, 7, &AF_S, eu.on ? "EUCLID GEN" : "SEQ TOOLS", T_THEME, T_SURF);
    str_cpy(b, "LEN ", sizeof b);
    fmt_int(b + 4, (int32_t)len);
    cv_text_r(230, 7, &AF_S, b, T_ACCENT, T_SURF);
    cv_rect(10, 22, 220, 1, T_RAISE);

    if (eu.on) {
        const char *elbl[3] = {"HITS", "STEPS", "ROT"};
        int32_t eval[3] = {eu.hits, eu.steps, eu.rot};
        for (i = 0; i < 3u; i++) {
            int32_t ry = 28 + (int32_t)i * 34;
            cv_rrect(8, ry, 224, 30, 4, T_BG, T_SURF);
            cv_text_on(14, ry + CAP_IN(S, 30), &AF_S, elbl[i], T_MID, T_BG);
            fmt_int(b, eval[i]);
            cv_text_on(82, ry + CAP_IN(M, 30), &AF_M, b, T_THEME, T_BG);
            cv_rrect(156, ry + 4, 32, 22, 3, T_KEY, T_BG);
            cv_text_in(156, ry + 4 + CAP_IN(S, 22), 32, &AF_S, "-", T_INK, T_KEY);
            cv_rrect(194, ry + 4, 32, 22, 3, T_KEY, T_BG);
            cv_text_in(194, ry + 4 + CAP_IN(S, 22), 32, &AF_S, "+", T_INK, T_KEY);
        }
        cv_rrect(8, 134, 108, 30, 4, T_ACCENT, T_SURF);
        cv_text_in(8, 134 + CAP_IN(S, 30), 108, &AF_S, "APPLY", T_INK, T_ACCENT);
        cv_rrect(122, 134, 110, 30, 4, T_RAISE, T_SURF);
        cv_text_in(122, 134 + CAP_IN(S, 30), 110, &AF_S, "CANCEL", T_TEXT, T_RAISE);
    } else {
        static const uint16_t LPRES[3] = {16u, 32u, 64u};
        for (i = 0; i < 3u; i++) {
            int32_t lx = 8 + (int32_t)i * 42;
            int on = (len == LPRES[i]);
            uint16_t f = on ? T_THEME : T_RAISE;
            fmt_int(b, LPRES[i]);
            cv_rrect(lx, 26, 38, 20, 3, f, T_SURF);
            cv_text_in(lx, 26 + CAP_IN(S, 20), 38, &AF_S, b, on ? T_INK : T_TEXT, f);
        }
        cv_rrect(136, 26, 46, 20, 3, chain_busy() ? T_DIM : T_KEY, T_SURF);
        cv_text_in(136, 26 + CAP_IN(S, 20), 46, &AF_S, "x2", T_INK, chain_busy() ? T_DIM : T_KEY);
        cv_rrect(186, 26, 46, 20, 3, chain_busy() ? T_DIM : T_KEY, T_SURF);
        cv_text_in(186, 26 + CAP_IN(S, 20), 46, &AF_S, "/2", T_INK, chain_busy() ? T_DIM : T_KEY);

        /* 4x3 Tools Pad Grid (y = 50..190) */
        for (i = 0; i < 12u; i++) {
            int32_t px = 8 + (int32_t)(i % 4u) * 57;
            int32_t py = 50 + (int32_t)(i / 4u) * 48;
            int ok = tl_cell(TSEL, i);
            uint32_t cst = (!ok || chain_busy()) ? LS_DIM : st_dim;
            uint16_t ink, fill = lc_box(px, py, 53, 44, lc_fill(cst, &ink));
            char n[2] = {W_NOTE[i], 0};
            cv_text_on(px + 4, py + 3, &AF_S, n, ok ? T_MID : T_DIM, fill);
            cv_icon_in(px, py + 11, 53, 14, 12, TL_ICON[i], ink, fill);
            cv_text_in(px, py + 27, 53, &AF_S, SHORT_TL[i], ink, fill);
        }
    }

    /* Bottom Lane / Pattern Params Bar (y = 198..230) */
    if (drum) {
        for (i = 0; i < NLANE; i++) {
            int32_t lx = 8 + (int32_t)i * 28;
            uint16_t ink, fill = lc_box(lx, 198, 26, 30, lc_fill(i == ui.lane % NLANE ? LS_SEL : LS_OFF, &ink));
            cv_text_in(lx, 198 + CAP_IN(S, 30), 26, &AF_S, drum_lane_abbr(TSEL, i), ink, fill);
        }
    } else {
        cv_rrect(8, 198, 224, 30, 4, T_BG, T_SURF);
        str_cpy(b, "DIV ", sizeof b);
        str_cpy(b + 4, TP[P_SDIV].names[(uint32_t)TSEL->p[P_SDIV] % ((uint32_t)TP[P_SDIV].max + 1u)], sizeof b - 4);
        cv_text_on(14, 206, &AF_S, b, T_TEXT, T_BG);
        str_cpy(b, "SWG ", sizeof b);
        fmt_int(b + 4, TSEL->p[P_SSWING]);
        cv_text_in(82, 206, 70, &AF_S, b, T_MID, T_BG);
        str_cpy(b, "GAT ", sizeof b);
        fmt_int(b + 4, TSEL->p[P_SGATE]);
        cv_text_r(224, 206, &AF_S, b, T_MID, T_BG);
    }

    /* Right Pane: Live 64-Step Activity Preview */
    cv_text_on(250, 7, &AF_S, "64-STEP ACTIVITY", T_THEME, T_SURF);
    str_cpy(b, "PG ", sizeof b);
    fmt_int(b + 3, (int32_t)(base / 64u + 1u));
    str_cpy(b + str_len(b), "  CUR ", sizeof b - str_len(b));
    fmt_int(b + str_len(b), (int32_t)(ui.cursor + 1u));
    cv_text_r(470, 7, &AF_S, b, T_MID, T_SURF);
    cv_rect(250, 22, 220, 1, T_RAISE);

    for (i = 0; i < 64u; i++) {
        uint32_t st = base + i;
        int32_t sx = 248 + (int32_t)(i % 16u) * 14;
        int32_t sy = 28 + (int32_t)(i / 16u) * 38;
        int in_len = (i < vis);
        int is_cur = (st == ui.cursor);
        uint16_t cell_bg = !in_len ? T_BG : T_RAISE;
        if (eu.on && in_len) {
            int hit = eu_hit(st);
            cell_bg = hit ? (st < eu.steps ? T_THEME : T_MID) : T_RAISE;
            cv_rect(sx, sy, 12, 34, cell_bg);
        } else if (in_len) {
            const step_t *sp = &TSEL->step[st];
            int active = drum ? (step_lanes(sp) != 0u) : (sp->time == ST_NOTE && sp->n > 0u);
            int lane_hit = drum ? (tl_lane(sp, ui.lane % NLANE) != 0u) : 0;
            int is_tie = !drum && (sp->time == ST_TIE);
            if (active) hits++;
            cv_rect(sx, sy, 12, 34, T_BG);
            if (active) {
                int32_t vh = clamp((int32_t)sp->vel * 28 / 127, 6, 30);
                uint16_t hc = (drum && lane_hit) ? T_ACCENT : (sp->flags & SF_ACCENT) ? T_ACCENT : T_THEME;
                cv_rect(sx + 1, sy + 32 - vh, 10, vh, hc);
            } else if (is_tie) {
                cv_rect(sx + 1, sy + 14, 10, 6, T_MID);
            } else {
                cv_rect(sx + 2, sy + 28, 8, 2, T_RAISE);
            }
        } else {
            cv_rect(sx, sy, 12, 34, cell_bg);
        }
        if (is_cur)
            cv_frame(sx, sy, 12, 34, T_ACCENT);
    }

    /* Pattern Telemetry Footer (y = 186..230) */
    cv_rrect(248, 186, 224, 44, 4, T_BG, T_SURF);
    fmt_int(b, (int32_t)hits);
    str_cpy(b + str_len(b), " ACTIVE STEPS", sizeof b - str_len(b));
    cv_text_on(255, 192, &AF_S, b, T_THEME, T_BG);
    cv_text_r(464, 192, &AF_S, drum ? drum_lane_name(TSEL, ui.lane) : "MELODIC", T_ACCENT, T_BG);
    cv_text_on(255, 210, &AF_S, "[SAVE] UNDO  |  [OCT-] RESTORE", T_MID, T_BG);
}

static int layer_seq_touch(uint32_t kind, int32_t x, int32_t y)
{
    static const uint16_t LPRES[3] = {16u, 32u, 64u};
    int32_t sw = (int32_t)(ul_lay.scr_w ? ul_lay.scr_w : UI_W);
    int32_t gy = (int32_t)(ul_lay.graph_y ? ul_lay.graph_y : Y_GRAPH);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
    int32_t rx = x - (int32_t)ul_lay.graph_x, ry = y - gy;
    uint32_t i;
    if (sw < 480)
        return 0;
    if (kind != 0u)
        return 1;
    if (rx < 0 || rx >= sw || ry < 0 || ry >= gh)
        return 0;

    if (eu.on) {
        for (i = 0; i < 3u; i++) {
            int32_t ery = 28 + (int32_t)i * 34;
            if (layer_wide_in(rx, ry, 156, ery + 4, 32, 22)) {
                eu_knob(TSEL, i, -1);
                ui.force = 1;
                return 1;
            }
            if (layer_wide_in(rx, ry, 194, ery + 4, 32, 22)) {
                eu_knob(TSEL, i, 1);
                ui.force = 1;
                return 1;
            }
        }
        if (layer_wide_in(rx, ry, 8, 134, 108, 30)) {
            eu_close(TSEL, 1);
            ui_message("EUCLID APPLIED");
            ui.force = 1;
            return 1;
        }
        if (layer_wide_in(rx, ry, 122, 134, 110, 30)) {
            eu_close(TSEL, 0);
            ui_message("EUCLID CANCELLED");
            ui.force = 1;
            return 1;
        }
    } else {
        for (i = 0; i < 3u; i++) {
            int32_t lx = 8 + (int32_t)i * 42;
            if (layer_wide_in(rx, ry, lx, 26, 38, 20) && !chain_busy()) {
                TSEL->p[P_SLEN] = (int16_t)LPRES[i];
                ui.force = 1;
                return 1;
            }
        }
        if (layer_wide_in(rx, ry, 136, 26, 46, 20)) {
            tools_key(TL_DOUBLE);
            return 1;
        }
        if (layer_wide_in(rx, ry, 186, 26, 46, 20)) {
            tools_key(TL_HALF);
            return 1;
        }
        for (i = 0; i < 12u; i++) {
            int32_t px = 8 + (int32_t)(i % 4u) * 57;
            int32_t py = 50 + (int32_t)(i / 4u) * 48;
            if (layer_wide_in(rx, ry, px, py, 53, 44)) {
                tools_key(i);
                return 1;
            }
        }
    }
    if (drum_track(TSEL)) {
        for (i = 0; i < NLANE; i++) {
            int32_t lx = 8 + (int32_t)i * 28;
            if (layer_wide_in(rx, ry, lx, 198, 26, 30)) {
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
            int32_t sx = 248 + (int32_t)(i % 16u) * 14;
            int32_t sy = 28 + (int32_t)(i / 16u) * 38;
            if (layer_wide_in(rx, ry, sx, sy, 12, 34) && base + i < len) {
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
static void layer_rec_wide(void)
{
    uint32_t ti, r, v, i;
    uint32_t base = (uint32_t)ui.bank * 16u, len = tl_len(TSEL);
    uint32_t drum = (uint32_t)drum_track(TSEL);
    char b[24];

    /* Left Pane */
    cv_text_on(10, 7, &AF_S, "RECORDING", T_THEME, T_SURF);
    cv_text_r(230, 7, &AF_S, song.rec ? "ARMED" : "SAFE", song.rec ? T_REC : T_MID, T_SURF);
    cv_rect(10, 22, 220, 1, T_RAISE);

    /* Multi-Track Arm T1..T4 (y = 26..64) */
    for (ti = 0; ti < NTRK; ti++) {
        int32_t ax = 8 + (int32_t)ti * 57;
        int armed = ((song.rec >> ti) & 1u) != 0u;
        int step_r = armed && (((step_record_mask >> ti) & 1u) != 0u);
        uint16_t fill = step_r ? T_ACCENT : armed ? T_REC : T_RAISE;
        uint16_t ink = (armed || step_r) ? T_INK : T_TEXT;
        char tl[4] = {'T', (char)('1' + ti), 0, 0};
        cv_rrect(ax, 26, 53, 38, 4, fill, T_SURF);
        cv_text_on(ax + 5, 29, &AF_S, tl, armed ? T_INK : T_TRK(ti), fill);
        cv_text_r(ax + 48, 29, &AF_S, step_r ? "STP" : armed ? "ARM" : "OFF", ink, fill);
        cv_text_in(ax, 46, 53, &AF_S, eng_abbr(ENGINES[trk[ti].eng_req % NENGINES]->name), ink, fill);
    }

    /* Quantize / Overdub / Chord Entry / Take Mode (y = 68..120) */
    {
        uint32_t sel_bit = 1u << (song.sel % NTRK);
        int is_step = (step_record_mask & sel_bit) != 0u;
        int is_add = (ui_prefs2 & (PREF_CHORD_ADD >> 16)) != 0u;
        uint16_t qfill = ul_ext.sk_rec_feel ? T_ACCENT : T_THEME;
        cv_rrect(8, 68, 110, 22, 4, qfill, T_SURF);
        cv_text_in(8, 68 + CAP_IN(S, 22), 110, &AF_S, ul_ext.sk_rec_feel ? "QNT: FEEL 1/64" : "QNT: GRID 16", T_INK, qfill);

        cv_rrect(122, 68, 110, 22, 4, is_step ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(122, 68 + CAP_IN(S, 22), 110, &AF_S, is_step ? "MODE: STEP" : "MODE: OVERDUB", is_step ? T_INK : T_TEXT, is_step ? T_ACCENT : T_RAISE);

        cv_rrect(8, 94, 110, 22, 4, is_add ? T_THEME : T_BG, T_SURF);
        cv_text_in(8, 94 + CAP_IN(S, 22), 110, &AF_S, is_add ? "CHORD: ADD" : "CHORD: HOLD", is_add ? T_INK : T_TEXT, is_add ? T_THEME : T_BG);

        str_cpy(b, "TAKE: ", sizeof b);
        fmt_int(b + 6, sk_take_cnt);
        cv_rrect(122, 94, 110, 22, 4, sk_take_cnt ? T_THEME : T_BG, T_SURF);
        cv_text_in(122, 94 + CAP_IN(S, 22), 110, &AF_S, b, sk_take_cnt ? T_INK : T_MID, sk_take_cnt ? T_THEME : T_BG);
    }

    /* Hardware Key Controls: CLEAR, CLICK, COUNT-IN, LEVEL (y = 122..230) */
    for (r = 0; r < 4u; r++) {
        int32_t ry = 122 + (int32_t)r * 27;
        uint32_t dim = (r == 0u) && (chain_busy() || !rec_clearable());
        uint16_t ink, fill = lc_box(8, ry, 76, 24, lc_fill(dim ? LS_DIM : LS_OFF, &ink));
        char n[2] = {W_NOTE[r], 0};
        cv_text_on(12, ry + CAP_IN(S, 24), &AF_S, n, dim ? T_DIM : T_MID, fill);
        cv_text_r(80, ry + CAP_IN(S, 24), &AF_S, r ? RL_LABEL[r - 1u] : "CLEAR", ink, fill);
        if (r == 0u) {
            b[0] = 'T'; b[1] = (char)('1' + song.sel % NTRK);
            str_cpy(b + 2, rec_clearable() ? " SEQUENCE" : " EMPTY", sizeof b - 2);
            if (chain_busy()) str_cpy(b, "STOP TO EDIT", sizeof b);
            fill = lc_box(88, ry, 144, 24, lc_fill(dim ? LS_DIM : LS_OFF, &ink));
            cv_text_in(88, ry + CAP_IN(S, 24), 144, &AF_S, b, ink, fill);
            continue;
        }
        for (v = 0; v < 3u; v++) {
            int32_t vx = 88 + (int32_t)v * 49;
            fill = lc_box(vx, ry, 46, 24, lc_fill(v == rp_get(RL_F[r - 1u]) ? LS_SEL : LS_OFF, &ink));
            cv_text_in(vx, ry + CAP_IN(S, 24), 46, &AF_S, rl_name(r - 1u, v), ink, fill);
        }
    }

    /* Right Pane: Live 16-Step Velocity Monitor */
    cv_text_on(250, 7, &AF_S, "STEP & VEL MONITOR", T_THEME, T_SURF);
    b[0] = 'T'; b[1] = (char)('1' + song.sel % NTRK); b[2] = ' '; b[3] = 'S';
    fmt_int(b + 4, (int32_t)(ui.cursor + 1u));
    cv_text_r(470, 7, &AF_S, b, T_ACCENT, T_SURF);
    cv_rect(250, 22, 220, 1, T_RAISE);

    for (i = 0; i < 16u; i++) {
        uint32_t st = base + i;
        int32_t bx = 248 + (int32_t)i * 14;
        int in_len = (st < len);
        int is_cur = (st == ui.cursor);
        cv_rect(bx, 28, 12, 92, T_BG);
        if (in_len) {
            const step_t *sp = &TSEL->step[st];
            int active = drum ? (step_lanes(sp) != 0u) : (sp->time == ST_NOTE && sp->n > 0u);
            if (active) {
                int32_t vh = clamp((int32_t)sp->vel * 84 / 127, 4, 84);
                uint16_t bc = is_cur ? T_ACCENT : (sp->flags & SF_ACCENT) ? T_ACCENT : T_THEME;
                cv_rect(bx + 1, 118 - vh, 10, vh, bc);
            } else if (!drum && sp->time == ST_TIE) {
                cv_rect(bx + 1, 96, 10, 22, T_MID);
            } else {
                cv_rect(bx + 2, 114, 8, 4, T_RAISE);
            }
        }
        if (is_cur)
            cv_frame(bx, 28, 12, 92, T_ACCENT);
        if ((i & 3u) == 0u) {
            fmt_int(b, (int32_t)(st + 1u));
            cv_text_on(bx, 123, &AF_S, b, is_cur ? T_ACCENT : T_MID, T_SURF);
        }
    }

    /* Selected Step & Take Telemetry Card (y = 140..230) */
    cv_rrect(248, 140, 224, 90, 4, T_BG, T_SURF);
    {
        const step_t *cs = &TSEL->step[ui.cursor % NSTEP];
        int active = drum ? (step_lanes(cs) != 0u) : (cs->time == ST_NOTE && cs->n > 0u);
        str_cpy(b, "STEP ", sizeof b);
        fmt_int(b + 5, (int32_t)(ui.cursor + 1u));
        str_cpy(b + str_len(b), "/", sizeof b - str_len(b));
        fmt_int(b + str_len(b), (int32_t)len);
        cv_text_on(255, 146, &AF_S, b, T_THEME, T_BG);

        str_cpy(b, "VEL ", sizeof b);
        fmt_int(b + 4, active ? cs->vel : 0);
        cv_text_r(464, 146, &AF_S, b, active ? T_ACCENT : T_DIM, T_BG);

        if (drum) {
            uint32_t lm = step_lanes(cs), l, cnt = 0u;
            for (l = 0; l < NLANE; l++) cnt += (lm >> l) & 1u;
            fmt_int(b, (int32_t)cnt);
            str_cpy(b + str_len(b), " DRUM HITS", sizeof b - str_len(b));
        } else if (active) {
            str_cpy(b, "NOTE ", sizeof b);
            str_cpy(b + 5, N_NOTE[cs->note[0] % 12u], sizeof b - 5);
            fmt_int(b + str_len(b), (int32_t)(cs->note[0] / 12u) - 1);
            if (cs->n > 1u) {
                str_cpy(b + str_len(b), " +", sizeof b - str_len(b));
                fmt_int(b + str_len(b), (int32_t)(cs->n - 1u));
            }
        } else {
            str_cpy(b, cs->time == ST_TIE ? "TIE STEP" : "REST STEP", sizeof b);
        }
        cv_text_on(255, 166, &AF_S, b, T_TEXT, T_BG);

        {
            uint32_t ch = step_chance(cs);
            str_cpy(b, "PROB ", sizeof b);
            fmt_int(b + 5, (int32_t)ch);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
            cv_text_r(464, 166, &AF_S, b, T_MID, T_BG);
        }

        cv_text_on(255, 188, &AF_S, "FREE TAKE BUFFER", T_MID, T_BG);
        fmt_int(b, sk_take_cnt);
        str_cpy(b + str_len(b), "/128", sizeof b - str_len(b));
        cv_text_r(464, 188, &AF_S, b, sk_take_cnt ? T_THEME : T_DIM, T_BG);
        cv_rect(255, 206, 209, 8, T_SURF);
        if (sk_take_cnt)
            cv_rect(255, 206, clamp((int32_t)sk_take_cnt * 209 / (int32_t)SK_TAKE_EV, 3, 209), 8, T_ACCENT);
        cv_text_on(255, 217, &AF_S, "REC: LIVE / STEP / OVERDUB", T_DIM, T_BG);
    }
}

static int layer_rec_touch(uint32_t kind, int32_t x, int32_t y)
{
    int32_t sw = (int32_t)(ul_lay.scr_w ? ul_lay.scr_w : UI_W);
    int32_t gy = (int32_t)(ul_lay.graph_y ? ul_lay.graph_y : Y_GRAPH);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : H_GRAPH);
    int32_t rx = x - (int32_t)ul_lay.graph_x, ry = y - gy;
    uint32_t ti, r, v, i;
    if (sw < 480)
        return 0;
    if (kind != 0u)
        return 1;
    if (rx < 0 || rx >= sw || ry < 0 || ry >= gh)
        return 0;

    for (ti = 0; ti < NTRK; ti++) {
        int32_t ax = 8 + (int32_t)ti * 57;
        if (layer_wide_in(rx, ry, ax, 26, 53, 38)) {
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
    if (layer_wide_in(rx, ry, 8, 68, 110, 22)) {
        ul_ext.sk_rec_feel = (uint8_t)!ul_ext.sk_rec_feel;
        ui_message(ul_ext.sk_rec_feel ? "REC FEEL ON" : "REC QUANT ON");
        ui.force = 1;
        return 1;
    }
    if (layer_wide_in(rx, ry, 122, 68, 110, 22)) {
        uint8_t bit = (uint8_t)(1u << (song.sel % NTRK));
        uint32_t f = motion_guard();
        step_record_mask ^= bit;
        song.rec |= bit;
        motion_unguard(f);
        ui.force = 1;
        return 1;
    }
    if (layer_wide_in(rx, ry, 8, 94, 110, 22)) {
        ui_prefs2 ^= (uint8_t)(PREF_CHORD_ADD >> 16);
        lys.rp_dirty = 1;
        ui.force = 1;
        return 1;
    }
    if (layer_wide_in(rx, ry, 122, 94, 110, 22)) {
        if (sk_take_cnt) {
            sk_take_clear();
            ui_message("TAKE CLEARED");
        }
        ui.force = 1;
        return 1;
    }
    if (layer_wide_in(rx, ry, 8, 122, 224, 24)) {
        rec_clear();
        return 1;
    }
    for (r = 1; r < 4u; r++) {
        int32_t try_y = 122 + (int32_t)r * 27;
        if (layer_wide_in(rx, ry, 8, try_y, 76, 24)) {
            rec_key(r);
            ui.force = 1;
            return 1;
        }
        for (v = 0; v < 3u; v++) {
            int32_t vx = 88 + (int32_t)v * 49;
            if (layer_wide_in(rx, ry, vx, try_y, 46, 24)) {
                rec_set(r - 1u, v);
                ui.force = 1;
                return 1;
            }
        }
    }
    {
        uint32_t base = (uint32_t)ui.bank * 16u, len = tl_len(TSEL);
        for (i = 0; i < 16u; i++) {
            int32_t bx = 248 + (int32_t)i * 14;
            if (layer_wide_in(rx, ry, bx, 28, 12, 92) && base + i < len) {
                ui.cursor = (uint16_t)(base + i);
                ui.force = 1;
                return 1;
            }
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
            uint32_t cy = ul_lay.card_y ? ul_lay.card_y : Y_LABEL, ch = card_h();
            uint32_t ti = song.sel % NTRK;
            const char *en = ENGINES[trk[ti].eng_req % NENGINES]->name;
            char hdr[32];
            cv_begin(238u, ch, T_BG);
            cv_rrect(1, 0, 233, (int32_t)ch, 4, T_SURF, T_BG);
            cv_rrect(7, 5, 86, 15, 3, T_ACCENT, T_SURF);
            cv_text_in(7, 5 + CAP_IN(S, 15), 86, &AF_S, layer_head(), T_INK, T_ACCENT);
            hdr[0] = 'T'; hdr[1] = (char)('1' + ti); hdr[2] = ' ';
            str_cpy(hdr + 3, en, sizeof hdr - 3);
            cv_text_r(228, 7, &AF_S, hdr, T_TEXT, T_SURF);
            cv_text_on(9, 25, &AF_S, LAYERS[l].kind == LK_HOLD ? "HOLD PADS  |  [K1-4] MACROS" : "TAP CONTROLS  |  [OCT-] UNDO", T_MID, T_SURF);
            cv_blit(242u, cy);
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
            uint32_t pw = sw, slice_h = CV_MAX / pw, y0 = 0;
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
                    cv_rrect(3, 0, 234, (int32_t)gh, 5, T_SURF, T_BG);
                    cv_rrect(243, 0, 234, (int32_t)gh, 5, T_SURF, T_BG);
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
        cv_begin(sw, H_FOOT, T_BG);
        const khint_t *ft = l == LAYER_FX && fx_key_held() ? FX_KEY_FOOT : l == LAYER_FX && perf_latch_on ? FX_LATCH_FOOT :
                            l == LAYER_GLO && ui.lock == LAYER_GLO ? GLO_LOCK_FOOT : l == LAYER_SEQ && eu.on ? EU_FOOT :
                            LAYERS[l].foot;
        int h = help_on() && help_row(l == LAYER_SEQ && eu.on ? H_EUCLID : HELP_LAYER[l], 21);
        cv_key_row(10, (int32_t)sw - 10, h ? 2 : 9, ft, ft[2].act ? 3u : 2u, 7u, T_BG);
        cv_blit(0, fy);
        ui.foot_sig = 0;
    }
}
