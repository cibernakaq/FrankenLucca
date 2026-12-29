/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca UI input: LEDs, knobs and buttons, SEQ step entry, panel setup. */
#include "ui_name.c"                                    /* NAME: naming user presets and projects */
/* ----------------------------------------------------------- LEDs --- */
/* The LED picture is built off-line and copied one byte per column: clearing
 * and relighting would let the 10 kHz scan catch the dark gap and flicker. */
static uint8_t led_pos[41];                        /* (col << 3) | row bit, 0xFF = none */

static void led_pos_init(void)
{
    uint32_t id, p, r;
    for (id = 0; id < 41u; id++) {
        led_pos[id] = 0xFF;
        for (p = 0; p < FM1_NCOL; p++)
            for (r = 1; r < 5u; r++)
                if (FM1_KEYMAP[r][p] == (int8_t)id)
                    led_pos[id] = (uint8_t)((p << 3) | r);
    }
}

static void led_put(uint8_t *nl, uint32_t id, int on)
{
    uint8_t q = led_pos[id];
    if (q != 0xFF && on)
        nl[q >> 3] |= (uint8_t)(1u << (q & 7u));
}

/* PLAY's second, green LED: not in the key matrix (no key there), found on the hardware at column 8, row PA9 (bit 1) */
#define LED_PLAY_GREEN ((8u << 3) | 1u)
static void led_clear(uint8_t *nl, uint32_t id)
{
    uint8_t q = led_pos[id];
    if (q != 0xFF)
        nl[q >> 3] &= (uint8_t)~(1u << (q & 7u));
}

static const uint8_t FAM_BTN[FAM_COUNT] = {B_HOME, B_ENV, B_LFO, B_FX, B_SCL, B_EDIT, B_GLO, B_SAVE,
                                           B_ARP, B_SEQ, B_HOME};   /* MIXER: HOME's (1.2); REC is transport */

static uint32_t cur_fam(void) { return ui.home ? FAM_HOME : cur_page()->fam; }

/* 1.8 AFTERTOUCH: SENS turned on (ui_input.c): with no DEST yet, the engine's (CUT; DRUM, whose hits have no
 * filter, DIST), AMT +32; and the note that only F3 .. C5 sense pressure (the top seven keys have no converter) */
static void at_turn_on(track_t *t)
{
    if (!t->p[P_ATDST]) {
#if FELUCCA_UNLEASHED
        t->p[P_ATDST] = (int16_t)((t->eng_req % NENGINES == ENGI_DRUM || t->eng_req % NENGINES == ENGI_DRUMX ||
                                   t->eng_req % NENGINES == ENGI_HEX) ? MD_DIST : MD_CUT);
#else
        t->p[P_ATDST] = (int16_t)(t->eng_req % NENGINES == ENGI_DRUM ? MD_DIST : MD_CUT);
#endif
        t->p[P_ATAMT] = 32;
    }
    ui_message("AT: F3-C5 KEYS ONLY");
}

static int layer_set_open(void);                       /* (ui_layer.c) */
/* the OCT LEDs, bit 0 OCT- lit, bit 1 OCT+ lit, OCT_BREATH OCT+ breathing (can be pressed: dark .. ~60 %,
 * bsp/boards/fm1/fm1_input.h fm1_led_breath, #119). In the dialogs and on action pages OCT- (back) is lit and OCT+ breathes
 * while it would do something; the menu: on a value row OCT- and OCT+ both breathe while that way has a value to go to,
 * on CALIBRATION / ABOUT OCT+ breathing alone (opens), in ABOUT OCT- lit (back); elsewhere the octave shift */
#define OCT_BREATH 4u
#define OCT_BREATH_DN 8u                                /* OCT- breathing (the menu: the previous value) */
/* MOMENTARY (1.2, Discussions #72 / #73): LFO held, the knobs' changes are temporary. KNOB 1..4 on HOME and on the
 * sound and FX pages (a value of the selected track or a global sound / FX one, as edit_param sets it; MIXER's LEVEL
 * PAN REV MUTE too, #195; not on the action pages, the lists, STEP, AUTOMATION or SONG, where the knobs pick) change
 * their value as ever, and each value turned is put back as it was when LFO is let go: hold LFO, sweep the filter,
 * let go, it snaps back. OCT+ while
 * LFO is still held KEEPS them (the changes stay, nothing is put back; OCT+ breathes while something would go back;
 * LFO has no LED). LFO's tap (its page) is dropped once any knob turned with it; LFO alone still opens LFO. Temporary
 * turns are not recorded as automation (motion_capture) and take no undo; a sound or project load meanwhile (the
 * PRESETS knob, the editor, a song's section) puts that track's values (and the global ones) back first (mom_back: the
 * undo copy holds the sound as it was, the load's sound stays after). The menu, a dialog, NAME or a layer opening put
 * them back too. Up to MOM_N values at a time ("MOMENTARY FULL" past them: the turn does nothing). LFO held did
 * nothing (it is no layer; OCT- is the octave and a layer's UNDO, so not it), so no gesture changes: LFO + a knob
 * turned opened LFO's page on release before, and edited the page under it for good. The values: ui.c mom */
static int mom_down(void)                              /* LFO held where its turns are momentary */
{
    return ((fm1_in.buttons >> panel.btn[B_LFO]) & 1u) && !ui.menu && !ui.confirm && !name_on() && !ui.layer && !ui.uboot;
}
/* KNOB k turned s with LFO held: 1 = taken (a momentary value, or refused full), 0 = not a momentary value (the turn
 * goes as ever: the column picks, steps, acts) */
static int mom_turn(uint32_t k, int32_t s)
{
    const page_t *pg = cur_page();
    const param_desc_t *d;
    int16_t *vp = 0;
    uint32_t i, g;
    const track_t *t = ui.home ? home_trk(k) : TSEL;     /* (HOME LEVELS: KNOB k is track k's) */
    if (ui.home) {
        d = home_param(k, &vp);
    } else if (pg->scope == SC_TRK && !lock_held()) {  /* MIXER (#195): the selected track's LEVEL PAN REV MUTE */
        static const uint8_t MIX_ID[4] = {P_LEVEL, P_PAN, P_REV, P_MUTE};   /* (tracks_edit's knobs) */
        vp = &TSEL->p[MIX_ID[k & 3u]];
        d = &TP[MIX_ID[k & 3u]];
    } else {
        if (act_cols() || lock_held() || !(pg->scope == SC_TRACK || pg->scope == SC_ENGINE || pg->scope == SC_GLOBAL) ||
            pg->graph == GR_EVENTS || pg->graph == GR_SONG || pg->graph == GR_BROWSE || pg->graph == GR_USER ||
            pg->graph == GR_PATS || (pg->graph == GR_SLICES && k < 2u) || (pg->graph == GR_MOD && k == 0u))
            return 0;
        d = page_desc(pg, k, &vp);
    }
    g = vp && vp >= song.g && vp < song.g + G_COUNT ? (uint32_t)(vp - song.g) : G_COUNT;
    if (!d || !vp || d->max == d->min ||
        !((vp >= t->p && vp < t->p + P_COUNT) || (g <= G_CDEPTH && g != G_CLOCK) || g == G_RTYPE
#if FELUCCA_UNLEASHED
          || g == G_DRLVL || g == G_DRREV || g == G_SYNC || g == G_INFO
#endif
          ))
        return 0;                                      /* (only the values a sound and the FX are: no CLK, no actions) */
    for (i = 0; i < mom.n && mom.vp[i] != vp; i++)
        ;
    if (i == mom.n) {                                  /* the first turn of this value: what it was */
        if (mom.n >= MOM_N) {
            ui_message("MOMENTARY FULL");
            return 1;
        }
        mom.vp[i] = vp;
        mom.v[i] = *vp;
        mom.n++;
        if (i == 0u)
            ui_message("MOMENTARY  [OCT+] KEEP");
    }
    *vp = (int16_t)param_turn(d, *vp, accel(EN_K1 + k, s, d->fmt == F_ENUM ? 0 : d->max - d->min));
    return 1;
}

/* 1.5.6 (#84): MENU > SELECT MODW / VEL: SELECT plays. MODW: the selected track's mod wheel 0..127, as MIDI CC1 sets it (the
 * matrix's MODW source; sent as CC1 on the track's channel, where the keys' notes go); VEL: the panel keys'
 * velocity 1..127 (100 from power-on, as before; MIDI OUT and live recording take it). Performance state, not saved, as
 * a keyboard's wheel. The value shows in the header. GLO + SELECT is the tempo, as with PAGE */
static void sel_play(uint32_t m, int32_t s)
{
    char b[8];
    if (m == SEL_MODW) {
        track_t *t = TSEL;
        t->mw = (uint8_t)clamp((int32_t)t->mw + accel(EN_SELECT, s, 127), 0, 127);   /* (a byte: the ISR sees one or the
                                                                                  * other) */
        fm1_irq_off();                                 /* (the out ring is the audio ISR's: it must not run now) */
        midi_out_event(0x0Bu | (0xB0u | trk_midi_ch(song.sel)) << 8 | 1u << 16 | (uint32_t)t->mw << 24);
        fm1_irq_on();
        fmt_int(b, t->mw);
        ui_say("MODW ", b);
    } else {
        kb_vel = (uint8_t)clamp((int32_t)kb_vel + accel(EN_SELECT, s, 126), 1, 127);
        fmt_int(b, kb_vel);
        ui_say("VEL ", b);
    }
}

static uint32_t oct_leds(void)
{
    if (name_on() && !ui.confirm && !ui.menu)           /* NAME: OCT- cancels, OCT+ (breathing) writes */
        return 1u | OCT_BREATH;
    if (layer_set_open())                               /* a SET layer: OCT- puts back (UNDO), OCT+ nothing */
        return 1u;
    if (ui.menu && !ui.confirm)
        return ui.menu >= 2u ? 1u :                    /* (INFO, ABOUT: OCT- back, lit) */
               ui.menu_sel == MI_LCLEAR ? (ml_count() ? OCT_BREATH : 0u) :   /* LEARN CLEAR: while CCs are learned */
               ui.menu_sel >= MI_VALUES ? OCT_BREATH :  /* CLEAR ALL / CALIBRATION / INFO / ABOUT: OCT+ opens */
               (menu_step(ui.menu_sel, -1) != menu_get(ui.menu_sel) ? OCT_BREATH_DN : 0u) |   /* a value: each */
               (menu_step(ui.menu_sel, 1) != menu_get(ui.menu_sel) ? OCT_BREATH : 0u);         /* way it can go */
    if (ui.confirm || act_cols())
        return 1u | (ui.confirm || act_ready() ? OCT_BREATH : 0u);
    if (mom.n && mom_down())                            /* MOMENTARY: OCT+ keeps the changes */
        return (song.octave < 0 ? 1u : 0u) | OCT_BREATH;
    return (song.octave < 0 ? 1u : 0u) | (song.octave > 0 ? 2u : 0u);
}

/* the key LEDs on the grid, bit k = key k: the white keys show where the selected lane hits on the page
 * shown (its accents while ACC is held), the step playing inverted (a light walks over them); the black keys
 * the lane selected, ACC while held, the page keys while there is more than one page */
static uint32_t grid_leds(void)
{
    const track_t *t = TSEL;
    uint32_t k, m = 0, len = (uint32_t)t->p[P_SLEN], b = detail_on() ? 0xFFu : 1u << ui.lane;   /* (DETAIL: any hit) */
    uint32_t acc = !detail_on() && black_held(GK_ACC);
    uint32_t ph = song.playing && t->seq_idx < len && t->seq_idx / 16u == ui.bank ? t->seq_idx % 16u : 0xFFu;
    for (k = 0; k < 27u; k++) {
        uint32_t p = key_place(k), on;
        if (!key_black(k)) {
            uint32_t i = ui.bank * 16u + p;
            on = i < len && ((acc ? step_accents(&seq_steps(t)[i]) : step_lanes(&seq_steps(t)[i])) & b) != 0u;
            on ^= (uint32_t)(p == ph);
        } else {
            on = p < NLANE ? p == ui.lane : p == GK_ACC ? acc : len > 16u;
        }
        m |= on << k;
    }
    return m;
}

/* the DRUM grid's beats, bit k = key k (ui_leds: a steady brighter glow than the other steps', bsp/boards/fm1/fm1_input.h
 * fm1_led_mid): the first step of each group of four on the page shown, steps 1 5 9 13 of 16 ("5111 5111 5111 5111"),
 * within LEN, where grid_leds shows no hit (the lane's, its accents while ACC is held) and not the playhead. Always
 * groups of four from the pattern's first step, whatever LEN or DIV (a 3/4 or a DIV 1/8 pattern too): the steps are
 * counted, not the time */
static uint32_t grid_beats(void)
{
    const track_t *t = TSEL;
    uint32_t k, m = 0, len = (uint32_t)t->p[P_SLEN], b = detail_on() ? 0xFFu : 1u << ui.lane;
    uint32_t acc = !detail_on() && black_held(GK_ACC);
    uint32_t ph = song.playing && t->seq_idx < len && t->seq_idx / 16u == ui.bank ? t->seq_idx % 16u : 0xFFu;
    for (k = 0; k < 27u; k++) {
        uint32_t p = key_place(k), i = ui.bank * 16u + p;
        if (key_black(k) || p % 4u || i >= len || p == ph)
            continue;
        m |= (uint32_t)(((acc ? step_accents(&seq_steps(t)[i]) : step_lanes(&seq_steps(t)[i])) & b) == 0u) << k;
    }
    return m;
}

/* the DRUM grid's keys that do something, bit k = key k (they glow with the idle LEDs, ui_leds): the page's steps
 * within LEN, the lane keys, ACC, the page keys while there is more than one page */
static uint32_t grid_glow(void)
{
    uint32_t k, m = 0, len = (uint32_t)TSEL->p[P_SLEN];
    for (k = 0; k < 27u; k++) {
        uint32_t p = key_place(k);
        m |= (uint32_t)(!key_black(k) ? ui.bank * 16u + p < len : p < NLANE || p == GK_ACC || len > 16u) << k;
    }
    return m;
}

/* an ARP playing on any part flashes the ARP button on the beat, the bar's first beat longer: 1 lit, 0 dark,
 * 2 no ARP playing */
static uint32_t arp_led(void)
{
    uint32_t k, on = 0, b = beat_samples();
    for (k = 0; k < NPART; k++)
        on |= trk[k].p[P_AMODE] && trk[k].nheld;
    return !on ? 2u : beat_pos < (beat_n ? b / 6u : b / 2u);
}

/* Discussion #81: the keys of the notes MIDI IN (USB and TRS, routed by ROUT) holds on track t, bit k = key k: as
 * play_leds, where the keys play that note at the octave now, the lowest key that gives it; a note no key plays is
 * not shown. Read from midi_control.c's own state (midi_note_held: the notes each channel holds for the track, the
 * pedal's too, and the tones of MIDI chords): no state here; nothing to do while MIDI holds none of the track's */
static uint32_t midi_leds(const track_t *t)
{
    uint32_t k, note, m = 0, seen[4] = {0, 0, 0, 0};
    if (!midi_owners[trk_index(t)])
        return 0;
    for (k = 0; k < 27u; k++) {
        note = kb_map(t, k);
        if (note > 127u || ((seen[note >> 5] >> (note & 31u)) & 1u))
            continue;                                   /* (silent, or a lower key gives it) */
        seen[note >> 5] |= 1u << (note & 31u);
        m |= (uint32_t)midi_note_held(t, note) << k;
    }
    return m;
}

/* the keys of the notes the selected track's sequencer and ARP sound now (#38), bit k = key k: where the keys
 * play that note (kb_map: the octave, TRN, QNT, an engine's own map), the lowest key that gives it (QNT SNAP
 * rounds the keys above down onto it); a note no key plays is not shown. A snapshot of the ISR's seq_notes /
 * arp_note (arp_ch): no state of its own, nothing to do while nothing sounds */
static uint32_t play_leds(void)
{
    const track_t *t = TSEL;
    uint8_t s[4 + NLANE + 4];
    uint32_t n = t->seq_n < 4u + NLANE ? t->seq_n : 4u + NLANE, i, k, note, used = 0, m = 0, hit;
    for (i = 0; i < n; i++)
        s[i] = t->seq_notes[i];
    if (t->arp_note)
        s[n++] = t->arp_note;
    for (i = 0; i < 3u; i++)                            /* (the ARP's CHORD) */
        if (t->arp_ch[i])
            s[n++] = t->arp_ch[i];
    for (k = 0; n && k < 27u; k++) {
        note = kb_map(t, k);
        for (i = 0, hit = 0; i < n; i++)
            if (s[i] == note && !((used >> i) & 1u)) {
                used |= 1u << i;
                hit = 1;
            }
        m |= hit << k;
    }
    return m | midi_leds(t);
}

/* Discussion #89: on SEQ > STEP (the piano roll; the DRUM grid has its own map) while stopped, the keys of the
 * notes stored in the cursor step, bit k = key k: as play_leds, where the keys play that note now (kb_map: the
 * octave, TRN, QNT), the lowest key that gives it; a note no key plays is not shown, nor a REST step's. Playing,
 * the keys show what plays (play_leds) instead. Read from the step: no state of its own */
static uint32_t step_leds(void)
{
    const track_t *t = TSEL;
    const step_t *st;
    uint32_t i, k, note, used = 0, m = 0;
    if (ui.home || ui.menu || ui.confirm || !song.seq_mode || cur_page()->graph != GR_ROLL || song.playing ||
        chain_busy() || ui.cursor >= NSTEP)
        return 0;
    st = &t->step[ui.cursor];
    if (!st->n || st->time == ST_REST)
        return 0;
    for (k = 0; k < 27u; k++) {
        note = kb_map(t, k);
        for (i = 0; i < st->n && i < 4u; i++)
            if (st->note[i] == note && !((used >> i) & 1u)) {
                used |= 1u << i;
                m |= 1u << k;
            }
    }
    return m;
}

/* 1: the keys show a map of their own (NAME, a layer's map: SCL's scale, FX; the DRUM grid, SLICES), lit or
 * dark; 0: the keys held and the notes playing, over the idle glow */
static int keys_own(void)
{
    return (name_on() && !ui.menu) || ui.layer || grid_on()
#if FELUCCA_SLICE
           || (!ui.menu && !name_on() && slice_page_on())
#endif
        ;
}

/* Discussion #127 (1.2): MENU > SCALE LEDS ON, the keys of the selected track's scale (ROOT, SCALE), bit k = key k, as
 * the keys play now: the note a key gives with TRN (QNT SNAP / SEQ: the key's own note; the others round down onto
 * the scale); QNT WHITE every white key (they walk the scale; the black ones are silent). *root: the keys of the
 * scale's root. None where the engine maps the keys itself (DRUM's GM map, the slices): 0 there, and OFF */
static uint32_t scale_leds(uint32_t *root)
{
    const track_t *t = TSEL;
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    uint32_t k, m = 0, r = 0, mask = scale_mask(t), note;
    int32_t pc;
    *root = 0;
    if (!(ui_rec_prefs & (PREF_SCALE_LEDS >> 8)))
        return 0;
    for (k = 0; k < 27u; k++) {
        if (e->keys && e->keys(t, k) >= 0)
            continue;
        if (t->p[P_QUANT] == QN_WHITE) {
            if ((note = kb_map(t, k)) > 127u)
                continue;                               /* (a black key: silent) */
            pc = (int32_t)note - t->p[P_TRANS];         /* (WHITE walks the scale before TRN) */
        } else {
            pc = 53 + (int32_t)k + t->p[P_TRANS];
        }
        pc = ((pc - t->p[P_ROOT]) % 12 + 12) % 12;
        m |= ((mask >> pc) & 1u) << k;
        r |= (uint32_t)(pc == 0) << k;
    }
    *root = r & m;
    return m;
}

static uint32_t song_leds(void);
/* MENU > ANIM IDLE (1.2, Discussion #135): after IDLE_LEDS_MS without panel input (ui.c scrn.idle: a button or key
 * pressed or held, a knob turned; what SCREEN OFF counts) the LEDs play the idle animation (bsp/boards/fm1/fm1_led_anim.h
 * fm1_idle_level: a soft light drifting over the keys and back, the buttons breathing with it; the scan draws it,
 * bsp/boards/fm1/fm1_input.h fm1_led_idle_start). Only with nothing going on: stopped (no count-in, no song, nothing armed or
 * waiting to start), no layer (held or locked), menu, dialog, NAME or UPDATE countdown, no key held or lit by the
 * selected track (MIDI IN notes), not with ANIM OFF. Any input ends it at once and is not swallowed (as SCREEN OFF's
 * wake would be): a key or a button down ends it in the scan before its next frame (the press acts as ever), a knob
 * here (the turn acts as ever); so does the transport starting (MIDI Start, the editor) or anything above. 1 = it has
 * the LEDs (ui_leds writes none). A dialog or the count-in count as input, as for SCREEN OFF (ui.c scr_frame) */
#define IDLE_LEDS_MS 60000u
static int idle_leds(void)
{
    int due = (ui_idle & 1u) && !(ui_prefs & PREF_ANIM_OFF) && !song.playing && !seq_counting() && !chain_busy() &&
              !song.rec && !transport_req && !ui.layer && !ui.lock && !ui.menu && !ui.confirm && !ui.uboot && !name_on() &&
              !(fm1_in.notes | fm1_in.buttons) && !panel_moved && !play_leds() && fm1_ms - scrn.idle >= IDLE_LEDS_MS;
    if (!due) {
        if (fm1_led_idle_on())
            fm1_led_anim_stop();
        return 0;
    }
    if (!fm1_led_anim_on())                            /* (not over the power-on sweep) */
        fm1_led_idle_start(settings_leds == LEDS_DIM || settings_leds == LEDS_DIM_LO);
    return fm1_led_idle_on();
}
/* the key LEDs, bit k = key k: NAME's keys, the layer's map, the DRUM grid, else the keys held and the notes
 * the selected track's sequencer, ARP and MIDI IN play, on STEP while stopped the cursor step's notes (#89; and
 * on SLICES the keys of the selected slice; on SONG the key of the cell's slot, 1.2) */
static uint32_t key_leds(uint32_t *br)                 /* (*br: a layer's keys that breathe, layer_leds) */
{
    uint32_t c;
    if (br)
        *br = 0;
    c = name_on() && !ui.menu ? name_leds() : ui.layer ? layer_leds(br) : grid_on() ? grid_leds() :
                 (fm1_in.notes & ~kb_layer) | play_leds() | step_leds() | (song_keys_on() ? song_leds() : 0u);
#if FELUCCA_SLICE
    if (!ui.layer && !ui.menu && !name_on() && slice_page_on())
        c |= slice_leds();                              /* SLICES: and the keys of the selected slice */
#endif
    return c;
}

/* The LEDs: lit = active (the page's family, PLAY / REC running, the keys held or playing, a map's keys), the ARP
 * beat flashes, the ones that can be pressed breathe (#119: the open layer's button, OCT+ when it would act, a
 * layer's keys; dark .. ~60 % of lit and back, bsp/boards/fm1/fm1_input.h fm1_led_breath, in every mode: never a hard blink in
 * a dark room; DIM LO up to ~30 %, DIM HI OFF INV ~60 %; with LEDS OFF it is the only glow; INV leaves it as it is,
 * between the dark active ones and the lit idle ones), every other button and key glows dim (#35: the
 * buttons of the black FM-1 can be found in the dark; bsp/boards/fm1/fm1_input.h fm1_led_dim, a short pulse each frame).
 * MENU > LEDS: DIM HI (default) that glow, DIM LO a darker one (fm1_led_dim_level), OFF no glow (as 1.0); INV
 * turns it around, as the stock firmware: the idle ones fully lit, the active ones dark, no glow (the ARP beat:
 * lit / dark). The keys' own maps (keys_own) stay lit or dark in every mode: their dark keys read as dark; only the
 * DRUM grid's keys that do something (grid_glow) glow under it, so STEP on a DRUM track is never a dark
 * keyboard (the steps of an empty pattern); on it the first step of each four (grid_beats: 1 5 9 13 of a page, where
 * no hit shows) glows steadier and brighter, so a bar's beats can be counted: DIM HI / DIM LO the mid level
 * (bsp/boards/fm1/fm1_input.h fm1_led_mid: lit 1 frame in 8, DIM LO in 12, over the glow), OFF and INV the glow alone (no
 * other key glows there). 1.2, MENU > SCALE LEDS ON (scale_leds; not over a map of the keys' own, nor on a DRUM or
 * SLICE track): the keys of the selected track's scale glow and the others are dark, the root's at the mid level, in
 * DIM HI, DIM LO and OFF alike (asked for: OFF only takes the other glow away); INV turns it around as it does the
 * rest: the root's keys lit, the scale's at the mid level, the others glowing; the keys held and playing as ever
 * (lit, INV dark). Each picture is built off-line and copied one byte per column, the
 * glow first: an LED going from lit to dim never has a dark frame */
static void ui_leds(void)
{
    uint8_t nl[FM1_NCOL] = {0}, nd[FM1_NCOL] = {0}, own[FM1_NCOL] = {0}, og[FM1_NCOL] = {0}, nb[FM1_NCOL] = {0};
    uint8_t nm[FM1_NCOL] = {0}, sg[FM1_NCOL] = {0}, sm[FM1_NCOL] = {0}, iv[FM1_NCOL] = {0};
    uint32_t k, c, g, br, beat, sc, sr = 0;
    uint32_t fam = cur_fam(), mode = settings_leds, inv = leds_inv();   /* (1.5.6: INV LO 1, INV HI 2) */
    int keys_map = keys_own();
    static uint8_t ready;
    if (idle_leds() || fm1_led_anim_on())              /* the idle animation, the power-on sweep have them (main.c */
        return;                                         /* boot_leds) */
    if (!ready) {
        led_pos_init();
        ready = 1;
    }
    if (!ui.layer || FAM_BTN[fam] != layer_btn())
        led_put(nl, panel.btn[FAM_BTN[fam]], 1);
    if ((k = arp_led()) != 2u && (!ui.layer || layer_btn() != B_ARP))
        led_put(nl, panel.btn[B_ARP], FAM_BTN[fam] == B_ARP ? !k : (int)k);   /* (on ARP's page: dark flashes) */
    if (!ui.layer && (perf_latched || perf_k[0] || perf_k[1] || perf_k[2] || perf_k[3]))
        led_put(nl, panel.btn[B_FX], 1);                /* FX LATCH: lit while an effect or a macro is on */
    if (ui.layer)                                       /* the layer's button breathes while its map is up */
        led_put(nb, panel.btn[layer_btn()], 1);
    led_put(nl, panel.btn[B_REC], song.rec != 0u && ui.layer != LAYER_REC);   /* (its layer: it breathes) */
    k = oct_leds();
    led_put(nl, panel.btn[B_OCTDN], (int)(k & 1u));
    led_put(nl, panel.btn[B_OCTUP], (int)((k >> 1) & 1u));
    led_put(nb, panel.btn[B_OCTUP], (int)(k & OCT_BREATH));
    led_put(nb, panel.btn[B_OCTDN], (k & OCT_BREATH_DN) != 0u);
    c = key_leds(&br);
    g = !keys_map ? 0u : grid_on() && !ui.layer && !name_on() ? grid_glow() : 0u;   /* (key_leds: the grid's map) */
    beat = g ? grid_beats() & ~c : 0u;                  /* (the grid's empty beat starts: brighter than the glow) */
    sc = keys_map ? 0u : scale_leds(&sr);               /* SCALE LEDS: the scale's keys glow, the root's brighter */
    for (k = 0; k < 27u; k++) {
        uint32_t in = (sc >> k) & 1u, rt = (sr >> k) & 1u, idle = !((c >> k) & 1u);
        led_put(nm, 14u + k, (int)((beat >> k) & 1u));
        led_put(keys_map ? own : nl, 14u + k, (int)((c >> k) & 1u));
        led_put(keys_map ? og : nd, 14u + k, keys_map ? (int)((g >> k) & 1u) : !sc || (mode == LEDS_INV && rt));
        led_put(nb, 14u + k, (int)((br >> k) & 1u));
        if (!sc)
            continue;
        led_put(sg, 14u + k, mode == LEDS_INV ? !in && idle : (int)in);   /* (INV: the active ones dark) */
        led_put(sm, 14u + k, mode == LEDS_INV ? in && !rt && idle : (int)rt);
    }
    for (k = 0; k < NB; k++)
        led_put(nd, panel.btn[k], 1);
    if (song.playing || seq_counting()
#if FELUCCA_UNLEASHED
        || ul_mlib_is_playing()
#endif
    )                                                   /* playing: PLAY's green, its own LED dark in every mode */
        led_clear(nd, panel.btn[B_PLAY]);
    for (c = 0; c < FM1_NCOL; c++) {
        if (mode == LEDS_INV) {                         /* INV: the active ones dark, the rest lit (1.5.6, #212: */
            iv[c] = (uint8_t)(nd[c] & ~nl[c]);          /* INV LO / HI: at the steady mid level, below) */
            nl[c] = inv ? 0u : iv[c];
        }
        nd[c] = mode == LEDS_DIM || mode == LEDS_DIM_LO ? (uint8_t)(nd[c] | og[c]) : nm[c];   /* OFF, INV: no glow but */
        if (mode != LEDS_DIM && mode != LEDS_DIM_LO)    /* the grid's beats (the one level above dark there); DIM HI */
            nm[c] = inv ? iv[c] : 0u;                   /* / LO: the beats at the mid level over the glow; INV LO / HI:
                                                         * INV's lit ones there */
        nd[c] |= sg[c];                                 /* SCALE LEDS: in every mode (INV: inverted above) */
        nm[c] |= sm[c];
        nm[c] &= (uint8_t)~(nb[c] | own[c]);
        nl[c] |= own[c];
        nl[c] &= (uint8_t)~nb[c];                       /* breathing: neither lit (INV's idle) nor the glow */
        nd[c] &= (uint8_t)~nb[c];
    }
    if (song.playing || (seq_counting() && cin_pos < click_beat_len() / 4u)
#if FELUCCA_UNLEASHED
        || ul_mlib_is_playing()
#endif
    )                                                   /* counting in: green on each beat */
        nl[LED_PLAY_GREEN >> 3] |= (uint8_t)(1u << (LED_PLAY_GREEN & 7u));
#if FELUCCA_UNLEASHED
    else if (song.paused || ul_mlib_is_paused())
        nb[LED_PLAY_GREEN >> 3] |= (uint8_t)(1u << (LED_PLAY_GREEN & 7u));       /* paused: breathing green LED */
#endif
    fm1_led_dim_level(mode == LEDS_DIM_LO || inv == 1u);   /* (INV LO: the darker mid level, ~8 %; HI ~12.5 %) */
    for (c = 0; c < FM1_NCOL; c++) {
        fm1_led_dim[c] = nd[c];
        fm1_led_breath[c] = nb[c];
        fm1_led_mid[c] = nm[c];
    }
    for (c = 0; c < FM1_NCOL; c++)
        fm1_led[c] = nl[c];
}

/* ---------------------------------------------------------- input --- */
/* Predictable hardware response (#23): each decoded detent is one value step; a fast turn keeps its full signed
 * detent count. MENU > KNOB ACCEL ON (#52, OFF by default) multiplies a fast turn of a wide value (range > 32, not a
 * list of names; the FX and GLO layers' knobs too, #126) by 2..4, by up to 8 over a range above 64. The main loop
 * reads the knobs many times a frame (main.c), so a read holds one detent as a rule: the speed is the time per
 * detent, ACC_RATE / ms -> 25 ms x2, 16 ms x3, 12 ms x4, 10 ms x5 .. 6 ms or less x8 (a flick: 12 detents in 120 ms
 * move a -100..100 FX macro ~50). Only the longer of this read's and the previous read's time counts, and only while
 * the turn goes on (both under ACC_GAP ms) in one direction: a slow turn, the first two detents of a turn, a single
 * quick detent (a bounce) and a reversal are one step per detent, and the sign is always the detents'.
 * ui.enc_t[role]: bits 0..23 the ms of its last read, bit 24 its direction (+1), 25..31 its ms per detent (127 slow) */
#define ACC_GAP 40u
#define ACC_RATE 50u
static int32_t accel(uint32_t role, int32_t s, int32_t range)
{
    uint32_t now = fm1_ms & 0xFFFFFFu, st = ui.enc_t[role], up = s > 0, pi = st >> 25, a, i, m = 1;
#if FELUCCA_UNLEASHED
    uint32_t gap = ul_curve_pro ? 55u : ACC_GAP;
    uint32_t rate = ul_curve_pro ? 60u : ACC_RATE;
#else
    uint32_t gap = ACC_GAP, rate = ACC_RATE;
#endif
    if (!(ui_prefs & PREF_ACCEL) || range <= 32 || !s)
        return s;
    a = (uint32_t)(s < 0 ? -s : s);
    i = ((now - st) & 0xFFFFFFu) / a;                   /* ms per detent of this read */
    if (!st || ((st >> 24) & 1u) != up || i >= gap)
        i = 127u;                                       /* a new turn, or reversed */
    else if (pi < gap) {
        m = rate / (i > pi ? i : pi ? pi : 1u);
        a = range > 64 ? 8u : 4u;                       /* (the cap) */
        m = m < 1u ? 1u : m > a ? a : m;
    }
    ui.enc_t[role] = now | up << 24 | (i ? i : 1u) << 25;
    return s * (int32_t)m;
}

/* MIXER page: KNOB 1 LEVEL, 2 PAN, 3 REV send, 4 MUTE of the selected track (right = ON, left = OFF: the
 * track itself is ALGORITHM's, on every page). Pattern length stays on SEQ. */
static void tracks_edit(uint32_t slot, int32_t steps)
{
    track_t *t = TSEL;
    int16_t *vp;
    const param_desc_t *d;
    switch (slot) {
    case 3:
        t->p[P_MUTE] = (int16_t)(steps > 0);
        ml_knob(t, P_MUTE);                             /* (MIDI LEARN: picked) */
        return;
    case 0:
        vp = &t->p[P_LEVEL];
        d = &TP[P_LEVEL];
        break;
    case 2:
        vp = &t->p[P_REV];
        d = &TP[P_REV];
        break;
    default:
        vp = &t->p[P_PAN];
        d = &TP[P_PAN];
        break;
    }
    int16_t prev = *vp;
    *vp = (int16_t)clamp(*vp + accel(EN_K1 + slot, steps, d->max - d->min), d->min, d->max);
    ul_tape_on_param_edit(t, (uint32_t)(vp - t->p), prev, *vp);
    motion_capture(t, (uint32_t)(vp - t->p), *vp);
    ml_knob(t, (uint32_t)(vp - t->p));
}

/* SEQ > STEP's piano roll (not the DRUM grid, whose white keys stay its steps): where step recording writes */
static int roll_on(void)
{
    return !ui.home && !ui.menu && !ui.confirm && song.seq_mode && cur_page()->graph == GR_ROLL && !drum_track(TSEL);
}

/* SONG: + ADD selected (song_row == count < CHAIN_ROWS): a section there, copying the one before it (the first: every
 * track on A, x1) */
static void song_add(void)
{
    uint32_t n = chain_config.count;
    if (n >= CHAIN_ROWS)
        return;
    chain_config.row[n] = n ? chain_config.row[n - 1u] : chain_row_of(0, 1);
    chain_config.count = (uint8_t)(n + 1u);
    ui.song_row = (uint8_t)n;
}
/* SONG's keys (song.grid 3): a press of A3 B3 C4 D4 (seq.c song_key) sets the selected cell's slot A..D (on + ADD it
 * adds the section first: a copy of the one before, the first with every track on that slot) */
static void song_keys(uint32_t notes)
{
    uint32_t k;
    for (k = 0; k < 27u; k++) {
        int32_t s = (notes >> k) & 1u ? song_key(k) : -1;
        if (s < 0)
            continue;
        if (chain_busy()) { ui_message("STOP TO EDIT"); return; }
        if (ui.song_row >= chain_config.count) {
            if (ui.song_row >= CHAIN_ROWS)
                return;
            song_add();
            if (chain_config.count == 1u)
                chain_config.row[0] = chain_row_of((uint32_t)s, 1);
        }
        chain_config.row[ui.song_row].slot[ui.song_trk % NTRK] = (uint8_t)s;
        ui.force = 1;
    }
}
/* the key LEDs of SONG: the key of the selected cell's slot (none for "-" and on + ADD) */
static uint32_t song_leds(void)
{
    uint32_t k, s;
    if (ui.song_row >= chain_config.count || (s = chain_config.row[ui.song_row].slot[ui.song_trk % NTRK]) >= PROJ_SLOTS)
        return 0;
    for (k = 0; k < 27u; k++)
        if (song_key(k) == (int32_t)s)
            return 1u << k;
    return 0;
}

/* REC tap on every page: arm / disarm recording on the selected track without navigating; arming while stopped
 * starts the transport too (live recording), except on STEP's piano roll (1.2, Discussion #133): there it arms step
 * recording and the transport stays stopped: the keys write the cursor step (seq_entry), PLAY then records live.
 * SEQ + REC explicitly selects cursor entry even while playing (step_rec_toggle). */
static int rec_tap(void)                                /* 1: the arming changed */
{
    uint8_t bit = (uint8_t)(1u << song.sel);
    uint32_t f;
    if (chain_busy()) {
        ui_message("STOP TO RECORD");
        return 0;
    }
#if FELUCCA_UNLEASHED
    if (part_off(song.sel)) {
        ui_message("PART OFF (PARTS 2)");
        return 0;
    }
#endif
    if (!ui.home && cur_page()->graph == GR_SONG && !(song.rec & bit)) {
        ui_message("[SEQ] TO RECORD");
        return 0;
    }
    f = motion_guard();
    step_record_mask &= (uint8_t)~bit;
    song.rec ^= bit;
    TSEL->rh_n = TSEL->rskip_n = 0;
    ui.entry_open = 0;
    motion_unguard(f);
    ui.force = 1;                                     /* also refresh the status on MENU / ABOUT */
    if ((song.rec & bit) && !song.playing && !seq_counting() && roll_on()) {
        ui_message(ui_prefs2 & (PREF_CHORD_ADD >> 16) ? "KEYS ADD TO STEP" : "KEYS WRITE STEPS");   /* step recording:
                                                         * stopped, at the cursor (CHORD ENTRY ADD: adding) */
        return 1;
    }
    if ((song.rec & bit) && !song.playing && !seq_counting())
        transport_req = 1;
    if ((song.rec & bit) && grid_on())
        ui_message("LANE KEYS RECORD");               /* (the white keys stay the steps) */
    else if ((song.rec & bit) && !ui.home && cur_page()->graph == GR_ROLL)
        ui_message("KEYS RECORD LIVE");               /* (seq_entry pauses while armed and playing) */
    return 1;
}

/* live recording into the selected track now: the STEP page's key entry pauses meanwhile */
static int live_rec_sel(void)
{
    return (((song.rec & ~step_record_mask) >> song.sel) & 1u) && (song.playing || transport_req == 1u || seq_counting());
}

/* SEQ held + REC tapped on the piano roll: choose cursor entry independently
 * of transport. Changing mode with held input notes would split their recording. */
static void step_rec_toggle(void)
{
    uint32_t bit = 1u << song.sel, f;
    track_t *t = TSEL;
    if (!roll_on()) { ui_message("OPEN SEQ STEP"); return; }
    if (chain_busy()) { ui_message("STOP SONG FIRST"); return; }
    if (fm1_in.notes || t->nheld) { ui_message("RELEASE KEYS"); return; }
    f = motion_guard();
    step_record_mask ^= (uint8_t)bit;
    song.rec |= (uint8_t)bit;
    t->rh_n = t->rskip_n = 0;
    ui.entry_open = 0;
    motion_unguard(f);
    ui.force = 1;
    ui_message(step_record_mask & bit ? "STEP REC" : "LIVE REC");
}

/* the OCT- / OCT+ dialog (ui_draw.c draws it); trk: the track or the slot it is about */
static void confirm_open(uint32_t kind, uint32_t trk)
{
    ui.confirm = (uint8_t)kind;
    ui.confirm_trk = (uint8_t)trk;
    ui.act = 0;
    ui.force = 1;
}

/* MENU > CONTROL > STEP PREVIEW ON (1.2, Discussion #169): on SEQ > STEP (the roll and the DRUM grid) with the transport
 * stopped, a move of the cursor by a knob (KNOB 1, PRESETS) or the grid's page keys sounds the step it lands on once,
 * on the selected track (seq.c seq_audition). Not while playing, counting in or in a song; step recording moving on
 * after its keys (seq_entry) does not; a grid key on a step neither (it edits the step, a lane key plays the lane).
 * OFF (the default): the cursor moves silently, as before */
static void cursor_move(int32_t c)
{
    cursor_set(c);
    follow_hold();                                      /* (1.6, #242: the roll stays where the cursor is) */
    if ((ui_prefs2 & (PREF_PREVIEW >> 16)) && !song.playing && !seq_counting() && transport_req != 1u && !chain_busy() &&
        !ui.home && song.seq_mode && cur_page()->graph == GR_ROLL)
        aud_req = (uint16_t)((uint32_t)ui.cursor << 8 | (song.sel + 1u));
}

/* the grid's page down (-1) / up (+1): the cursor to the same place on it (at most the last step) */
static void page_go(int32_t d)
{
    uint32_t len = (uint32_t)TSEL->p[P_SLEN], pages = (len + 15u) / 16u, b;
    if (pages < 2u)
        return;
    b = (ui.bank + pages + (uint32_t)d) % pages;
    cursor_move((int32_t)(b * 16u + ui.cursor % 16u < len ? b * 16u + ui.cursor % 16u : len - 1u));
}

/* the grid's knobs: 1 STEP (the cursor), 2 LANE, 3 HIT and 4 ACC of the lane at the cursor (right on, left off) */
static void grid_edit(uint32_t slot, int32_t steps)
{
    if (slot == 0u)
        cursor_move(ui.cursor + steps);
    else if (slot == 1u)
        ui.lane = (uint8_t)clamp((int32_t)ui.lane + (steps > 0 ? 1 : -1), 0, NLANE - 1);
    else {
        step_undo_take(TSEL, 0x1000u | ui.lane);          /* (1.8: hits on one lane in a row: one undo) */
        if (slot == 2u)
            grid_hit(TSEL, ui.cursor, ui.lane, steps > 0);
        else
            grid_acc(TSEL, ui.cursor, ui.lane, steps > 0);
        motion_undo_done(TSEL);
    }
}

/* the keys on the grid (presses): a white key toggles the selected lane at its step of the page (its accent
 * while ACC is held) and puts the cursor there; a lane key selects the lane (seq.c plays it); the page keys */
static void grid_keys(uint32_t pressed)
{
    uint32_t k, len = (uint32_t)TSEL->p[P_SLEN];
    for (k = 0; k < 27u; k++) {
        uint32_t p = key_place(k);
        if (!((pressed >> k) & 1u))
            continue;
        if (!key_black(k)) {
            uint32_t i = ui.bank * 16u + p;
            if (chain_busy()) { ui_message("STOP TO EDIT"); continue; }
            if (i >= len)
                continue;                               /* past LEN: no step there */
            if (detail_on()) {                          /* DETAIL (1.5.1): the key picks the step, no hit toggled */
                cursor_set((int32_t)i);
                continue;
            }
            {   /* a hit (an accent) there goes when the key is let go, unless it was held for a lock (lock_keys) */
                const step_t *st = &TSEL->step[i];
                uint32_t acc = (uint32_t)black_held(GK_ACC);
                if (((acc ? step_accents(st) : step_lanes(st)) >> ui.lane) & 1u) {
                    sm_set(&ui.plk_rm, i);
                    if (acc) sm_set(&ui.plk_acc, i); else sm_clr(&ui.plk_acc, i);
                    ui.plk_lane = ui.lane;
                    ui.plk_trk = song.sel;
                } else {
                    step_undo_take(TSEL, 0x1000u | ui.lane);
                    if (acc)
                        grid_acc(TSEL, i, ui.lane, 1);
                    else
                        grid_hit(TSEL, i, ui.lane, 1);
                    motion_undo_done(TSEL);
                }
            }
            cursor_set((int32_t)i);
        } else if (p < NLANE) {
            ui.lane = (uint8_t)p;
        } else if (p != GK_ACC) {
            page_go(p == GK_PGUP ? 1 : -1);
        }
    }
}

/* ------------------------------------------------- parameter locks --- */
/* 1.1 (Discussions #75, #53): on SEQ > STEP, hold a step and turn KNOB 1..4: the step gets a lock of the parameter
 * that knob edits on the sound page shown last (ui.plk_src: HOME's four, ENV, LFO, FX, EDIT 1 / 2, OP ENV, ..; the
 * cards show those four while a step is held, a locked value bright, the sound's own DIM). The step held: on the
 * DRUM grid its white keys (several at once: each gets the lock; a press on a hit takes it away only when let go,
 * and not at all when it was held for a lock), on the roll the step being entered (its note keys held). [EDIT]
 * tapped meanwhile clears the held steps' locks (EDIT alone still clears the step, its locks with it). Not while a
 * song plays (STOP TO EDIT). A lock is a motion record (motion.c): AUTOMATION's PLAY plays it, CLEAR clears it */
static step_mask_t lock_held_mask(void)
{
    const track_t *t = TSEL;
    uint32_t k, len = (uint32_t)t->p[P_SLEN], keys = fm1_in.notes & ~kb_layer;
    step_mask_t m;
    memset(&m, 0, sizeof m);
    if (ui.home || ui.menu || ui.confirm || ui.layer || name_on() || !song.seq_mode || cur_page()->graph != GR_ROLL ||
        !keys || detail_on())                           /* (DETAIL: its knobs are the step's own fields, sd_turn) */
        return m;
    if (!grid_on()) {                                   /* the roll: the step being entered */
        if (ui.entry_open && !live_rec_sel() && ui.cursor < len)
            sm_set(&m, ui.cursor);
        return m;
    }
    for (k = 0; k < 27u; k++)
        if (((keys >> k) & 1u) && !key_black(k) && ui.bank * 16u + key_place(k) < len)
            sm_set(&m, ui.bank * 16u + key_place(k));
    return m;
}
static int lock_held(void) { return sm_any(lock_held_mask()); }

/* each pass, before the grid's keys: a hit pressed on goes once its key is let go (plk_rm, grid_keys) */
static void lock_keys(void)
{
    step_mask_t held = lock_held_mask();
    uint32_t i;
    for (i = 0; sm_any(ui.plk_rm) && i < NSTEP; i++)
        if (sm_has(ui.plk_rm, i) && !sm_has(held, i)) {
            track_t *t = &trk[ui.plk_trk % NTRK];
            step_undo_take(t, 0x1000u | ui.plk_lane);
            if (sm_has(ui.plk_acc, i))
                grid_acc(t, i, ui.plk_lane, 0);
            else
                grid_hit(t, i, ui.plk_lane, 0);
            motion_undo_done(t);
            sm_clr(&ui.plk_rm, i);
        }
}

/* KNOB k turned s with the steps `held` held: each gets (or changes) its lock of lock_id(k), from its lock or the
 * sound's own value */
static void lock_turn(uint32_t k, int32_t s, step_mask_t held)
{
    track_t *t = TSEL;
    uint32_t id = lock_id(k), i;
    const param_desc_t *d;
    if (chain_busy()) {
        ui_message("STOP TO EDIT");
        return;
    }
    if (id == 0xFFu)
        return;                                         /* (an empty card: nothing to lock) */
    for (i = 0; i < (NSTEP + 63u) / 64u; i++)
        ui.plk_rm.w[i] &= ~held.w[i];                   /* (held for a lock: its hit stays) */
    d = track_desc(t, id);
    s = accel(EN_K1 + k, s, d->fmt == F_ENUM ? 0 : d->max - d->min);
    motion_undo_take(t, 0x100u | k);                    /* (1.1.5: SAVE held takes the locks back) */
    for (i = 0; i < NSTEP; i++) {
        int16_t v;
        if (!sm_has(held, i))
            continue;
        if (!motion_lock_get(t, i, id, &v))
            v = motion_base_value(t, id);
        if (motion_set_lock(t, i, id, (int16_t)param_turn(d, v, s)) == 2)
            break;                                      /* (full: ui_notices says so) */
    }
    motion_undo_done(t);
}

/* [EDIT] with the steps `held` held: their locks go */
static void lock_clear(step_mask_t held)
{
    uint32_t i, n = 0;
    int any = 0;
    for (i = 0; i < (NSTEP + 63u) / 64u; i++)
        ui.plk_rm.w[i] &= ~held.w[i];
    for (i = 0; i < NSTEP; i++)
        if (sm_has(held, i) && motion_step_locked(song.sel, i)) { any = 1; break; }
    if (!any) {
        ui_message("NO LOCKS");
        return;
    }
    motion_undo_take(TSEL, 0);                          /* (1.1.5: SAVE held brings them back) */
    for (i = 0; i < NSTEP; i++)
        if (sm_has(held, i))
            n += motion_clear_locks(TSEL, i);
    motion_undo_done(TSEL);
    ui_message(n ? "LOCKS CLEARED" : "NO LOCKS");
}

/* NUDGE (1.2, #162; core.h step_nudge): the steps `held` move by one sixteenth of a step (-8..+7) a detent: SEQ > STEP
 * with steps held (as for a lock: the grid's step keys, the roll's step being entered) and the PRESETS knob; let go,
 * PRESETS moves the cursor again (MENU > STEP PREVIEW: it sounds). SEQ > AUTOMATION's NUDGE rows (ui_events.c) are the
 * other way. They play with the track's QUANTIZE OFF (AUTOMATION's QUANTIZE row; ON, the default, plays every step on
 * its start: the message says so). One undo per turn (SAVE held), as AUTOMATION's */
static void nudge_turn(step_mask_t held, int32_t steps)
{
    uint32_t i;
    int32_t v = 0;
    char b[16] = "NUDGE ";
    if (chain_busy()) {
        ui_message("STOP TO EDIT");
        return;
    }
    for (i = 0; i < (NSTEP + 63u) / 64u; i++)
        ui.plk_rm.w[i] &= ~held.w[i];                   /* (a grid key held for it: its hit stays) */
    step_undo_take(TSEL, 0x800u);                       /* (a knob turned on: one) */
    for (i = 0; i < NSTEP; i++)
        if (sm_has(held, i)) {
            v = clamp(step_nudge(&TSEL->step[i]) + (steps > 0 ? 1 : -1), -8, 7);
            step_set_nudge(&TSEL->step[i], v);
        }
    motion_undo_done(TSEL);
    if (TSEL->p[P_SQNT]) {
        ui_message("QUANTIZE ON: SEQ>AUTO");
        return;
    }
    ev_nudge_fmt(b + 6, v);
    ui_message(b);
}

/* SEQ > DETAIL (1.5.1, Discussion #199; ui.c detail_on): KNOB 1 CHANCE (0..100 %, 1.5.5: then the conditions 1:2 ..
 * 4:4, FILL, !FILL, ui_events.c ev_chance_turn), 2 RATCH (x1..x4), 3 NUDGE (-8..+7
 * sixteenths), 4 VEL (1..127) of the cursor step, the fields SEQ > AUTOMATION lists as rows (ui_events.c ev_sval,
 * ev_sput: one storage, nothing new stored; back at its default a field is no row there). On the DRUM grid the white
 * keys held pick several steps: each moves by the turn. A step that plays nothing takes none (sd_takes: NO NOTE).
 * One undo per knob gesture on a step (SAVE held): walking to the next step starts another */
static step_mask_t sd_held(void)                        /* the grid's step keys held on DETAIL (bit = step), 0 none */
{
    uint32_t k, len = (uint32_t)TSEL->p[P_SLEN], keys = fm1_in.notes & ~kb_layer;
    step_mask_t m;
    memset(&m, 0, sizeof m);
    if (!keys || !detail_on() || !grid_on() || ui.layer || name_on())
        return m;
    for (k = 0; k < 27u; k++)
        if (((keys >> k) & 1u) && !key_black(k) && ui.bank * 16u + key_place(k) < len)
            sm_set(&m, ui.bank * 16u + key_place(k));
    return m;
}
static step_mask_t sd_steps(void)
{
    step_mask_t m = sd_held();
    if (!sm_any(m))
        sm_set(&m, ui.cursor);
    return m;
}
static void sd_turn(uint32_t slot, int32_t steps)
{
    track_t *t = TSEL;
    uint32_t k = SD_KIND[slot & 3u], i, n = 0;
    step_mask_t m = sd_steps();
    int32_t d = k == EVK_CHANCE ? accel(EN_K1 + slot, steps, 100) : k == EVK_VEL ? accel(EN_K1 + slot, steps, 126) : steps;
    for (i = 0; i < NSTEP; i++)
        n += sm_has(m, i) && sd_takes(&t->step[i], k);
    if (!n) {
        ui_message("NO NOTE");
        return;
    }
    step_undo_take(t, 0x4000u | (slot << 10) | ui.cursor); /* (this knob on this step: one undo) */
    for (i = 0; i < NSTEP; i++) {
        int32_t v;
        if (!sm_has(m, i) || !sd_takes(&t->step[i], k))
            continue;
        v = ev_sval(&t->step[i], k);
        v = k == EVK_CHANCE ? ev_chance_turn(v, steps, d) : k == EVK_RATCH ? clamp(v + d, 1, FELUCCA_UNLEASHED ? 8 : 4) :
            k == EVK_VEL ? clamp(v + d, 1, 127) : clamp(v + d, -8, 7);
        ev_sput(&t->step[i], k, v);
    }
    motion_undo_done(t);
    if (k == EVK_NUDGE && t->p[P_SQNT])
        ui_message("QUANTIZE ON: SEQ>AUTO");                   /* (kept: it plays once QUANTIZE is OFF) */
    else if (k == EVK_VEL && (t->step[ui.cursor].flags & SF_ACCENT))
        ui_message("ACC PLAYS 127");                    /* (kept: it plays once the ACC goes) */
}
/* DETAIL's EDIT: the steps' four back to 100 % / x1 / 0 / 96 (their notes stay); one undo */
static void sd_reset(void)
{
    track_t *t = TSEL;
    step_mask_t m = sd_steps();
    uint32_t i, k, n = 0;
    for (i = 0; i < NSTEP; i++)
        for (k = 0; k < 4u; k++)
            n += sm_has(m, i) && ev_sval(&t->step[i], SD_KIND[k]) != ev_sdefv(SD_KIND[k]);
    if (!n) {
        ui_message("NOTHING TO RESET");
        return;
    }
    step_undo_take(t, 0);
    for (i = 0; i < NSTEP; i++)
        for (k = 0; sm_has(m, i) && k < 4u; k++)
            ev_sput(&t->step[i], SD_KIND[k], ev_sdefv(SD_KIND[k]));
    motion_undo_done(t);
    ui_message("STEP RESET");
}

static void step_edit(uint32_t slot, int32_t steps)
{
    step_t *st = &TSEL->step[ui.cursor];
    uint32_t i;
    if (detail_on()) {                                    /* DETAIL (1.5.1): CHANCE RATCH NUDGE VEL */
        follow_hold();
        sd_turn(slot, steps);
        return;
    }
    if (drum_track(TSEL)) {
        grid_edit(slot, steps);
        return;
    }
    if (slot)
        follow_hold();                                    /* (1.6, #242: editing the cursor's step: it stays on the screen) */
    if (slot && !(slot == 2u && step_on(st)))             /* (1.8: a knob turned on one step: one undo; LEN: below) */
        step_undo_take(TSEL, 0x2400u | (slot << 10) | ui.cursor);
    switch (slot) {
    case 0:                                               /* STEP: the cursor */
        cursor_move(ui.cursor + steps);
        break;
    case 1:                                               /* NOTE: transpose the step */
        if (!st->n) {
            st->note[0] = last_note;
            st->n = 1;
            st->time = ST_NOTE;
            break;
        }
        for (i = 0; i < st->n; i++)
            st->note[i] = (uint8_t)clamp(st->note[i] + steps, 1, 127);
        st->time = ST_NOTE;
        last_note = st->note[0];
        break;
    case 2:                                               /* TIME; a note's LEN (1.5: ui.c note_set_len) */
        if (step_on(st)) {
            uint32_t was = note_len(TSEL, ui.cursor), n;
            step_undo_take(TSEL, 0x2000u);                /* (a knob turned on: one undo, SAVE held) */
            n = note_set_len(TSEL, ui.cursor, (uint32_t)clamp((int32_t)was + steps, 1, NSTEP));
            motion_undo_done(TSEL);
            if (steps > 0 && n == was)
                ui_message(ui.cursor + n < (uint32_t)clamp(TSEL->p[P_SLEN], 1, NSTEP) ? "NOTE AHEAD" : "END OF PATTERN");
            break;
        }
        st->time = (uint8_t)clamp((int32_t)st->time + (steps > 0 ? 1 : -1), ST_NOTE, ST_REST);
        break;
    default: {                                            /* FLAG: - / ACC / SLD / A+S */
        uint32_t f = (st->flags & SF_ACCENT ? 1u : 0u) | (st->flags & SF_SLIDE ? 2u : 0u);
        f = (uint32_t)clamp((int32_t)f + (steps > 0 ? 1 : -1), 0, 3);
        st->flags = (uint8_t)((st->flags & ~(SF_ACCENT | SF_SLIDE)) | (f & 1u ? SF_ACCENT : 0u) | (f & 2u ? SF_SLIDE : 0u));
        break;
    }
    }
    if (slot)
        motion_undo_done(TSEL);
}

#define ORIG_N 48u
static struct { int16_t *vp; int16_t v; uint32_t snd; } orig[ORIG_N];
static uint32_t orig_n;
static uint32_t orig_snd(const track_t *t)
{
    return t ? ((uint32_t)t->eng_req * 2654435761u ^ (uint32_t)t->preset * 40503u ^ user_of(t) * 97u) +
               (uint32_t)(t - trk) * 7u + 1u : 0u;
}
static void orig_note(int16_t *vp, const track_t *t)
{
    uint32_t i, id = orig_snd(t);
    for (i = 0; i < orig_n; i++)
        if (orig[i].vp == vp) {
            if (orig[i].snd != id) {
                orig[i].snd = id;
                orig[i].v = *vp;
            }
            return;
        }
    if (orig_n == ORIG_N) {
        for (i = 1; i < ORIG_N; i++)
            orig[i - 1u] = orig[i];
        orig_n--;
    }
    orig[orig_n].vp = vp;
    orig[orig_n].v = *vp;
    orig[orig_n].snd = id;
    orig_n++;
}
static int env_mod(void)
{
    if (!((fm1_in.buttons >> panel.btn[B_ENV]) & 1u) || ui.menu || ui.confirm || name_on() || ui.layer || ui.uboot)
        return 0;
    ui.pg_down &= (uint16_t)~(1u << panel.btn[B_ENV]);
    return 1;
}
#if FELUCCA_UNLEASHED
static int arp_mod_held(void)
{
    return ((fm1_in.buttons >> panel.btn[B_ARP]) & 1u) && !ui.menu && !ui.confirm && !name_on() && !ui.layer && !ui.uboot;
}
static int arp_mod(void)
{
    if (!arp_mod_held())
        return 0;
    ui.pg_down &= (uint16_t)~(1u << panel.btn[B_ARP]);
    return 1;
}
#endif
static void knob_back(uint32_t k)
{
    int16_t *vp = 0;
    const param_desc_t *d;
    track_t *t;
    uint32_t i;
    if (ui.home) {
        d = home_param(k, &vp);
        t = home_trk(k);
    } else {
        const page_t *pg = cur_page();
        if (pg->scope == SC_STEP || pg->scope == SC_TRK || (act_cols() >> k & 1u))
            return;
        d = page_desc(pg, k, &vp);
        t = pg->scope == SC_GLOBAL ? 0 : TSEL;
    }
    if (!d || !vp)
        return;
    for (i = 0; i < orig_n && !(orig[i].vp == vp && orig[i].snd == orig_snd(t)); i++)
        ;
    if (i < orig_n)
        *vp = orig[i].v;
    else if (!t)
        *vp = d->def;
    else
        return;
    if (t) {
        motion_capture(t, (uint32_t)(vp - t->p), *vp);
        ml_knob(t, (uint32_t)(vp - t->p));
    }
}

static void edit_param(uint32_t slot, int32_t steps)
{
    int16_t *vp;
    const page_t *pg = cur_page();
    const param_desc_t *d;
    int32_t v;
#if FELUCCA_UNLEASHED
    if (pg->graph == GR_PARTS || pg->graph == GR_PARTS2) {   /* HOME > PARTS / PARTS 2 (ui_parts.c) */
        partsu_knob(pg->graph == GR_PARTS2, slot, steps);
        return;
    }
    if (duell_ui_page(pg->graph)) {
        duell_ui_knob(pg->graph, slot, steps);
        return;
    }
    if (part_off(song.sel) &&
        (pg->scope != SC_GLOBAL || (pg->graph == GR_BROWSE && slot < 3u))) {
        ui_message("PART OFF (PARTS 2)");
        return;
    }
#endif
    if (pg->graph == GR_EVENTS) {                         /* AUTOMATION (ui_events.c) */
        ev_knob(slot, steps);
        return;
    }
    if (pg->graph == GR_SONG) {                       /* KNOB 1 SECTION, 2 TRACK, 3 PAT (A..D, -), 4 REPS */
        chain_row_t *r;
        if (slot == 0u) {
            ui.song_row = (uint8_t)clamp((int32_t)ui.song_row + steps, 0,
                chain_config.count < CHAIN_ROWS ? chain_config.count : CHAIN_ROWS - 1u);
            return;
        }
        if (slot == 1u) {
            ui.song_trk = (uint8_t)clamp((int32_t)ui.song_trk + steps, 0, NTRK - 1);
            return;
        }
        if (chain_busy()) { ui_message("STOP TO EDIT"); return; }
        if (ui.song_row >= chain_config.count) {     /* + ADD: a turn adds the section (KNOB 3: only that) */
            song_add();
            if (slot == 2u) return;
        }
        r = &chain_config.row[ui.song_row];
        if (slot == 2u)
            r->slot[ui.song_trk % NTRK] = (uint8_t)clamp((int32_t)r->slot[ui.song_trk % NTRK] + steps, 0, CHAIN_SILENT);
        else
            r->repeat = (uint8_t)clamp((int32_t)r->repeat + steps, 1, CHAIN_REP_MAX);
        return;
    }
    if (chain_busy() && (pg->scope == SC_STEP || pg->graph == GR_STEPS ||
        0)) {
        ui_message("STOP TO EDIT"); return;
    }
    if (pg->scope == SC_STEP) {
        step_edit(slot, steps);
        return;
    }
    if (pg->scope == SC_TRK) {
        tracks_edit(slot, steps);
        return;
    }
    if (pg->graph == GR_BROWSE) {                         /* KNOB 1: one preset, KNOB 2: the next / previous engine */
        if (slot == 0u) {
            preset_step(steps);
        } else if (slot == 1u) {
            select_engine(eng_step(TSEL->eng_req, steps));
        } else if (slot == 2u) {
            preset_mark(steps > 0);
        } else if (slot == 3u) {                          /* LIST: ALL FAV BASS .. OTHER (ui.c list_mode), no wrap */
            uint32_t m = (uint32_t)clamp((int32_t)list_mode() + steps, 0, (int32_t)LIST_N - 1);
            if (m != list_mode()) {
                list_set(m);
                ui.force = 1;
                settings_later();                         /* (#197: not on every detent; ui.c) */
            }
        }
        return;
    }
#if FELUCCA_UNLEASHED
    if (pg->graph == GR_BFIND) {
        int32_t nv = (int32_t)br_find[slot & 3u] + (steps > 0 ? 1 : -1);
        if (nv < 0) nv = (int32_t)BR_ALPHA_N - 1;
        else if (nv >= (int32_t)BR_ALPHA_N) nv = 0;
        br_find[slot & 3u] = (uint8_t)nv;
        ui.force = 1;
        return;
    }
#endif
#if FELUCCA_SLICE
    if (pg->graph == GR_SLICES && slot < 2u) {           /* SLICES: KNOB 1 the marker, 2 moves it (ui_slice.c) */
        if (slice_page_ok())                              /* (the engine changed before ui_draw left the page) */
            slice_knob(slot, steps);
        return;
    }
#endif
    if (pg->graph == GR_TOOLS && slot == 1u) {           /* TOOLS' KNOB 2 (1.5.5, #190): right INIT, on CLEAN INIT; */
        if (steps > 0) {                                  /* left back, then none */
            ui.tl_clean = ui.act == 2u;
            ui.act = 2;
        } else if (ui.act == 2u && ui.tl_clean) {
            ui.tl_clean = 0;
        } else if (ui.act == 2u) {
            ui.act = 0;
        }
        return;
    }
    if (pg->graph != GR_MORPH && ((act_cols() >> slot) & 1u)) { /* an action's knob picks it (right) or drops it (left); */
        if (pg->graph != GR_PATS)                         /* OCT+ does it (act_do) */
            ui.act = steps > 0 ? (uint8_t)(slot + 1u) : ui.act == slot + 1u ? 0u : ui.act;
        return;
    }
    if (pg->graph == GR_USER) {                           /* KNOB 1 the slot */
        if (slot == 0u)
            ui.uslot = (uint8_t)clamp((int32_t)ui.uslot + steps, 0, UP_SLOTS - 1);
        return;
    }
    if (pg->graph == GR_PATS) {                          /* K1: pat, K2: genre, K3: preview, K4: auto-preview (v5.41) */
#if FELUCCA_UNLEASHED
        if (slot == 0u) {
            uint32_t n = pat_filt_count();
            if (n > 0u) {
                ui.ppick = (uint8_t)clamp((int32_t)pat_pick() + steps, 0, (int32_t)n - 1);
                if (ul_phr_prev.active || ul_phr_auto_prev)
                    ul_phr_preview_start(song.sel, pat_pick_global());
            }
        } else if (slot == 1u) {
            int32_t ng = (int32_t)ul_phr_genre + (steps > 0 ? 1 : -1);
            if (ng < 0) ng = 9;
            if (ng > 9) ng = 0;
            ul_phr_genre = (uint8_t)ng;
            ui.ppick = 0u;
            if (ul_phr_prev.active && pat_filt_count() > 0u)
                ul_phr_preview_start(song.sel, pat_pick_global());
        } else if (slot == 2u) {
            if (steps > 0 && pat_filt_count() > 0u)
                ul_phr_preview_start(song.sel, pat_pick_global());
            else if (steps < 0)
                ul_phr_preview_stop();
        } else if (slot == 3u) {
            if (steps > 0) ul_phr_auto_prev = 1u;
            else if (steps < 0) ul_phr_auto_prev = 0u;
        }
#else
        if (slot == 0u)
            ui.ppick = (uint8_t)clamp((int32_t)pat_pick() + steps, 0, (int32_t)pat_count() - 1);
#endif
        return;
    }
    if (fop_page(pg->graph)) {                           /* FM6's operators: KNOB 1 OP, 2..4 its bytes (ui_fm6op.c) */
        fop_knob(slot, steps);
        return;
    }
#if FELUCCA_UNLEASHED
    if (pg->graph == GR_QGDLY) {                         /* FX > DLY 2: MODE PITCH SPRAY WIDE (ui_qg.c) */
        qgu_knob(slot, steps);
        return;
    }
    if (pg->graph == GR_MIFX) {                          /* FX > MI FX: PITCH DENS POS FREZ (ui_mi.c) */
        mifxu_knob(slot, steps);
        return;
    }
    if (mi_pro_ui_page(pg->graph)) {                     /* EDIT > PLAITS+ / BRAIDS+ (ui_mi_pro.c) */
        mi_pro_ui_knob(pg->graph, slot, steps);
        return;
    }
    if (pg->graph == GR_INS2 || pg->graph == GR_INS2M ||
        pg->graph == GR_INS3 || pg->graph == GR_INS3M) {   /* FX > INSERT 2/3 & 2M/3M */
        insxu_knob(pg->graph == GR_INS3 || pg->graph == GR_INS3M,
                   pg->graph == GR_INS2M || pg->graph == GR_INS3M, slot, steps);
        return;
    }
    if (pg->graph == GR_AFTER) {                         /* FX > AFTER: AFTERBURNER (ui_crv.c) */
        afbu_knob(slot, steps);
        return;
    }
    if (pg->graph == GR_LFO2A || pg->graph == GR_LFO2B) { /* LFO > LFO 2A / 2B (ui_crv.c) */
        lfo2u_knob(pg->graph == GR_LFO2B, slot, steps);
        return;
    }
    if (pg->graph == GR_CEXT) {                          /* SCL > EXT: CHORD EXT (ui_crv.c) */
        cextu_knob(slot, steps);
        return;
    }
    if (pg->graph == GR_CAP) {                           /* SEQ > CAPTURE: MIDI looper (ui_crv.c) */
        capu_knob(slot, steps);
        return;
    }
    if (pg->graph == GR_INS && pg->id[0] == P_IMIX && slot == 3u) {
        crv_filt_knob(steps);
        return;
    }
    if (pg->graph == GR_GEN || pg->graph == GR_GEN2 || pg->graph == GR_GEN3 || pg->graph == GR_GEN4) {   /* SEQ > GEN 1..4 (ui_gen.c) */
        sgenu_knob(pg->graph == GR_GEN4 ? 3 : (pg->graph == GR_GEN3 ? 2 : (pg->graph == GR_GEN2 ? 1 : 0)), slot, steps);
        return;
    }
    if (duell_inline_slot(pg, slot)) {
        duell_inline_knob(pg, slot, steps);
        return;
    }
    if (pg->graph == GR_FILES) {
        if (slot == 0u) fs1_ui_move(steps);
        else if (slot == 1u) fs1_ui_set_kind((fs1_ui_kind() + (steps > 0 ? 1u : (FS1_KIND_N - 1u))) % FS1_KIND_N);
        return;
    }
    if (pg->graph == GR_MIDI_LIB || pg->graph == GR_MIDI_MIX || pg->graph == GR_MIDI_SEQ) {
        ul_mlib_ui_knob(pg->graph == GR_MIDI_LIB ? 0u : (pg->graph == GR_MIDI_MIX ? 1u : 2u), slot, steps);
        return;
    }
    if (pg->graph == GR_MORPH) {
        if (slot == 0u) {
            mph_a_step(steps);
        } else if (slot == 1u) {
            mph_set(mph_b_step(steps), ui.mph_pos);
        } else if (slot == 2u) {
            mph_set(mph_b_norm(TSEL->eng_req % NENGINES, ui.mph_b),
                    (uint32_t)clamp((int32_t)ui.mph_pos + accel(EN_K3, steps, 100), 0, 100));
        } else {
            ui.mph_amt = (uint8_t)clamp((int32_t)(ui.mph_amt ? ui.mph_amt : 40u) + accel(EN_K4, steps, 126), 1, 127);
        }
        return;
    }
    if (p5u_page(pg->graph)) {                           /* P5 REV4 deep edit: KNOB 1 SEC, 2..4 native bytes (ui_p5.c) */
        p5u_knob(slot, steps);
        return;
    }
#endif
    if (pg->graph == GR_MOD && slot == 0u) {             /* MOD: KNOB 1 the slot, 2..4 its SRC DST AMT */
        mod_ui_slot = (uint8_t)clamp((int32_t)mod_ui_slot + (steps > 0 ? 1 : -1), 0, 3);
        return;
    }
    d = page_desc(pg, slot, &vp);
    if (!d || !vp || d->max == d->min)
        return;
    orig_note(vp, pg->scope == SC_GLOBAL ? 0 : TSEL);
    v = param_turn(d, *vp, accel(EN_K1 + slot, steps, d->fmt == F_ENUM ? 0 : d->max - d->min));
    if (vp == &TSEL->p[P_ATSNS] && !*vp && v)             /* AFTERTOUCH on (1.8): the engine's routing, if none */
        at_turn_on(TSEL);
    int16_t prev = *vp;
    *vp = (int16_t)v;
    if (pg->scope != SC_GLOBAL) {
        ul_tape_on_param_edit(TSEL, (uint32_t)(vp - TSEL->p), prev, *vp);
        motion_capture(TSEL, (uint32_t)(vp - TSEL->p), *vp);
        ml_knob(TSEL, (uint32_t)(vp - TSEL->p));        /* (MIDI LEARN: picked) */
    }
}

/* OCT+ on an action page: the picked action. A load stays picked (browse and load again); the others
 * are dropped once done. Flash writes only while stopped; over the user's data: the dialog */
static void act_do(void)
{
    uint32_t c = act_col(), id, k = (uint32_t)song.g[G_SLOT] - 1u;
    if (!c--)
        return;
    if (cur_page()->graph == GR_EVENTS) {
        ev_oct();
        return;
    }
    if (cur_page()->graph == GR_TOOLS) {
        if (chain_busy()) { ui_message("STOP TO EDIT"); return; }
        if (!act_ready()) {                               /* nothing there to clear or delete */
            ui_message(c == 2u ? "NOTHING TO DELETE" : "NOTHING TO CLEAR");
            return;
        }
        confirm_open(c == 0u ? CF_CLEAR_SEQ : c == 1u ? (ui.tl_clean ? CF_CLEAN_SOUND : CF_INIT_SOUND) :
                     c == 2u ? CF_DEL_ROW : CF_CLEAR_SONG, c == 2u ? ui.song_row : song.sel);
        return;
    }
    if (cur_page()->graph == GR_SONG) {
        if (song.playing || chain_busy() || seq_counting()) transport_req = 2;
        else chain_play_ui();
        return;
    }
    if (cur_page()->graph == GR_PATS) {
        if (chain_busy()) { ui_message("STOP TO EDIT"); return; }
#if FELUCCA_UNLEASHED
        if (!pat_filt_count()) { ui_message("NO PHRASE"); return; }
        if (pat_needs_confirm(TSEL))
            confirm_open(CF_LOAD_PAT, song.sel);
        else
            pat_load_ui(TSEL, pat_pick_global());
#else
        if (pat_needs_confirm(TSEL))                      /* the user's steps: the dialog */
            confirm_open(CF_LOAD_PAT, song.sel);
        else                                              /* empty, or a pattern loaded and untouched */
            pat_load_ui(TSEL, pat_pick());
#endif
        return;
    }
#if FELUCCA_SLICE
    if (cur_page()->graph == GR_SLICES) {                 /* SPLIT / JOIN: stays picked (split again, join again) */
        if (slice_page_ok())
            slice_act(c);
        return;
    }
#endif
    if (cur_page()->graph == GR_USER) {                   /* 1 LOAD, 2 ERASE, 3 SAVE (the NAME screen first) */
        if (c > 1u)
            ui.act = 0;
        if (c == 2u && up_used(ui.uslot) && !transport_busy())
            confirm_open(CF_ERASE_USER, ui.uslot);        /* ERASE: the dialog first */
        else if (c != 3u)
            up_ui(c - 1u, ui.uslot);
        else if (transport_busy())
            ui_message("STOP TO SAVE");
        else if (up_used(ui.uslot))
            confirm_open(CF_OVR_USER, ui.uslot);
        else
            name_open(NK_USER_SAVE, ui.uslot);
        return;
    }
#if FELUCCA_UNLEASHED
    if (cur_page()->graph == GR_FILES) {
        if (c == 2u) {
            uint32_t cur = fs1_ui_cur(), cnt = fs1_ui_count();
            uint32_t li = fs1_row_lib_idx(cur, cnt);
            if (fs1_ui_load_cur() == 0 && fs1_ui_bank_open() && li < fs1_lib_count()) {
                const ul_ulp1_rec_t *lr = fs1_lib_rec(li);
                if (lr && lr->engine == (TSEL->eng_req % NENGINES)) {
                    uint32_t ti = song.sel % NTRK;
                    trk_init_flag[ti] = 0u;
                    trk_ext_lib[ti] = (uint16_t)(li + 1u);
                    ul_preset_base[ti].ext_lib = trk_ext_lib[ti];
                }
            }
        } else if (c == 3u) {
            ui.act = 0;
            if (!fs1_ui_avail()) ui_message("NO /data FOLDER");
            else if (transport_busy()) ui_message("STOP TO SAVE");
            else name_open(NK_FS1_SAVE, fs1_ui_kind());
        }
        return;
    }
    if (cur_page()->graph == GR_MORPH) {
        if (act_ready())
            mph_mutate();
        return;
    }
    if (cur_page()->graph == GR_BFIND) {
        br_sort_az = (uint8_t)!br_sort_az;
        ui_message(br_sort_az ? "SORT: A-Z" : "SORT: ORIG");
        ui.force = 1;
        return;
    }
    if (cur_page()->graph == GR_CHORD) {
        uint32_t i, j;
        if (chord_kit(TSEL))
            return;
        if (!ui.cl_on) {
            ui.cl_on = 1;
            ui.cl_n = 0;
            ui_message("PLAY THE CHORD");
            return;
        }
        ui.cl_on = 0;
        if (!ui.cl_n) {
            ui_message("NO NOTE");
            return;
        }
        for (i = 1; i < ui.cl_n; i++)
            for (j = i; j > 0u && ui.cl_note[j] < ui.cl_note[j - 1u]; j--) {
                uint8_t x = ui.cl_note[j];
                ui.cl_note[j] = ui.cl_note[j - 1u];
                ui.cl_note[j - 1u] = x;
            }
        for (i = 1; i < 4u; i++) {
            uint8_t d = 0;
            if (i < ui.cl_n) {
                int32_t diff = (int32_t)ui.cl_note[i] - (int32_t)ui.cl_note[0];
                d = (uint8_t)(diff > 31 ? 31 : diff < 0 ? 0 : diff);
            }
            ul_ext.cmem[song.sel % NTRK][i - 1u] = d;
        }
        TSEL->p[P_CHRD] = CH_MEM;
        ui.force = 1;
        ui_message("CHORD KEPT: MEM");
        return;
    }
#endif
    if (cur_page()->graph == GR_SLOTS && c == 1u) {     /* PROJECT ERASE (1.5.5, #199): the dialog first */
        ui.act = 0;
        if (transport_busy())
            ui_message("STOP TO ERASE");
        else if (!project_used(k))
            ui_message("EMPTY SLOT");
        else
            confirm_open(CF_ERASE_PROJ, k);
        return;
    }
    id = cur_page()->id[c & 3u];
    if (id != G_LOAD)
        ui.act = 0;
    switch (id) {
    case G_LOAD:                                          /* 1.8: over changes not saved, the dialog first */
        if (project_used(k) && proj_changed())
            confirm_open(CF_LOAD_PROJ, k);
        else
            project_load(k);
        break;
    case G_SAVE:                                          /* the NAME screen writes it */
        if (transport_busy())
            ui_message("STOP TO SAVE");
        else if (project_used(k))
            confirm_open(CF_OVR_PROJ, k);
        else
            name_open(NK_PROJ_SAVE, k);
        break;
    case G_CLRSEQ:
        if (chain_busy()) { ui_message("STOP TO EDIT"); break; }
        confirm_open(CF_CLEAR_SEQ, song.sel);
        break;
    default:                                              /* G_INITSND */
        set_engine(TSEL->eng_req);                        /* engine defaults + its first preset (the steps stay) */
        ui_message("SOUND INIT");
        ui.force = 1;
        break;
    }
}

/* OCT- / OCT+ where they answer (the dialogs, the menu, action pages): on release, and only a press
 * that began there; both down together (UPDATE MODE, main.c) is no tap. Bit 0 OCT-, bit 1 OCT+ */
static uint32_t oct_taps(uint32_t pressed, int here)
{
    static uint8_t down, chord;
    uint32_t dn = panel.btn[B_OCTDN], up = panel.btn[B_OCTUP];
    uint32_t now = ((fm1_in.buttons >> dn) & 1u) | ((fm1_in.buttons >> up) & 1u) << 1, tap;
    if (here)
        down |= (uint8_t)(((pressed >> dn) & 1u) | ((pressed >> up) & 1u) << 1);
    if (now == 3u)
        chord = 1;
    tap = down & ~now;
    down &= (uint8_t)now;
    if (chord) {
        tap = 0;
        chord = now != 0u;
    }
    return tap;
}

/* MENU > CONTROL > CHORD ENTRY ADD (1.2, #155: chords with one hand): a key's notes go into the cursor step beside what
 * is there (up to 4), or out of it when its note is there already (a key that adds a chord takes all of it out); MONO
 * keeps one note (another key replaces it). A TIE or REST step becomes a note step; one with no note left a REST, as
 * EDIT leaves it */
static void step_toggle(const track_t *t, step_t *st, const uint8_t *ch, uint32_t n)
{
    uint32_t i, j, k;
    if (st->time != ST_NOTE) {
        st->n = 0;
        st->time = ST_NOTE;
    }
    for (j = 0; j < st->n && st->note[j] != ch[0]; j++)
        ;
    if (j < st->n) {                                   /* there: its notes out */
        for (i = 0; i < n; i++)
            for (j = 0; j < st->n; j++)
                if (st->note[j] == ch[i]) {
                    for (k = j; k + 1u < st->n; k++)
                        st->note[k] = st->note[k + 1u];
                    st->n--;
                    break;
                }
        if (!st->n)
            st->time = ST_REST;
        return;
    }
    if (t->p[P_VOICE] && !ENGINES[t->engine]->oneshot) {   /* MONO / LEG / UNI: one note */
        st->note[0] = ch[0];
        st->n = 1;
        return;
    }
    for (i = 0; i < n && st->n < 4u; i++) {
        for (j = 0; j < st->n && st->note[j] != ch[i]; j++)
            ;
        if (j == st->n)
            st->note[st->n++] = ch[i];
    }
}

/* SEQ step entry = step recording (armed and stopped, or explicitly STEP REC while playing), acid
 * style: the keys pressed together (POLY: up to 4 notes, MONO: the last one) become the cursor step; releasing all
 * keys moves on one step (wrapping inside LEN). With CHRD on a key writes what it sounds, as live recording does:
 * POLY its chord, MONO the chord's root. MENU > CONTROL > CHORD ENTRY ADD (1.2, #155): each key adds its notes to
 * the cursor step or takes them out (step_toggle), one after another with one hand, and letting go moves nothing: the
 * cursor moves by KNOB 1 (STEP) or PRESETS only, as it always could (EDIT still clears the step and moves on) */
static void seq_entry(uint32_t pressed)
{
    track_t *t = TSEL;
    uint32_t cursor = ui.cursor, f;
    step_t next = t->step[cursor], *st = &next;     /* prepare off-line, publish one coherent step */
    uint32_t k, add = (ui_prefs2 & (PREF_CHORD_ADD >> 16)) != 0u, done = 0;
    for (k = 0; k < 27u; k++) {
        uint8_t ch[CHORD_MAX];
        int32_t r;
        uint16_t mask;
        uint32_t note, n, i, j;
        if (!((pressed >> k) & 1u))
            continue;
        note = kb_map(t, k);
        if (note == KB_SILENT)
            continue;
        if (!ui.entry_open) {
            ui.entry_open = 1;
            follow_hold();                                /* (1.6, #242) */
            step_undo_take(t, 0);                         /* (1.8: each step entered: one undo) */
            if (!add) {
                st->n = 0;
                st->time = ST_NOTE;
            }
        }
        n = chord_make(t, note, ch, &r, &mask);        /* (CHRD OFF, a kit: the note alone; MONO: the root) */
        if (add)
            step_toggle(t, st, ch, n);
        else if (t->p[P_VOICE] && !ENGINES[t->engine]->oneshot) {   /* (drums: hits stack as a chord) */
            st->note[0] = ch[0];
            st->n = 1;
        } else {
            for (i = 0; i < n && st->n < 4u; i++) {
                for (j = 0; j < st->n && st->note[j] != ch[i]; j++)
                    ;
                if (j == st->n)
                    st->note[st->n++] = ch[i];
            }
        }
        last_note = (uint8_t)note;
        done = 1;
    }
    f = motion_guard();
    if (!((song.rec >> trk_index(t)) & 1u) || chain_busy()) {
        ui.entry_open = 0;
        motion_unguard(f);
        return;
    }
    if (pressed)
        memcpy(&t->step[cursor], &next, sizeof next);
    motion_unguard(f);
    if (done)
        motion_undo_done(t);                            /* (after the step is in: the undo's after-signature) */
    if (ui.entry_open && !(fm1_in.notes & ~kb_layer)) {
        if (add)
            ui.entry_open = 0;                          /* (ADD: the cursor stays) */
        else
            cursor_set(ui.cursor + 1);
    }
}

/* Discussions #92 / #94: the PRESETS knob by page (the menu, a dialog, NAME and the layers: ui_input before this).
 *   the SEQ pages (STEP and the DRUM grid: the step cursor; AUTOMATION: the row) and the list / action pages USER,
 *     PHRASES, PROJECT, SONG: as their KNOB 1 (the SEQ pages: a sound load there would drop the track's motion: never).
 *     1.2: with PATTERN, CHANCE and the old AUTOMATION gone, KNOB 1 is the cursor or the row on every SEQ page, so
 *     the PRESETS knob is no longer a second cursor where KNOB 1 was something else; TOOLS and SLICES: nothing
 *   HOME, PRESETS and every other page (EDIT, ENV, LFO, FX, SCL, ARP, MIXER, CLOCK, ...): the selected track's
 *     sound, one list over every engine, then the used user presets (preset_step). A sound load keeps the steps
 *     (SAVE held undoes it). Up to 1.0.3 it did that on HOME and PRESETS only */
static void presets_turn(int32_t s)
{
    const page_t *pg = cur_page();
    uint32_t g = pg->graph;
    step_mask_t held = lock_held_mask();
    if (detail_on()) {                                    /* DETAIL (1.5.1): the cursor (its KNOB 1 is CHANCE) */
        if (chain_busy())
            ui_message("STOP TO EDIT");
        else
            cursor_move(ui.cursor + s);
        return;
    }
    if (sm_any(held)) {                                   /* STEP with steps held: their NUDGE (1.2) */
        nudge_turn(held, s);
        return;
    }
    if (ui.home || g == GR_BROWSE
#if FELUCCA_UNLEASHED
        || g == GR_BFIND
#endif
        ) {
#if FELUCCA_UNLEASHED
        if (part_off(song.sel)) {
            ui_message("PART OFF (PARTS 2)");
            return;
        }
#endif
        preset_jump(s, env_mod() ? 10u : 1u);
    } else if (g == GR_ROLL || g == GR_USER || g == GR_SLOTS || g == GR_PATS || g == GR_SONG || g == GR_EVENTS
#if FELUCCA_UNLEASHED
               || g == GR_FILES || g == GR_MIDI_LIB || g == GR_MIDI_MIX || g == GR_MIDI_SEQ
#endif
               ) {
        edit_param(0, s);                                 /* KNOB 1's (STEP: STOP TO EDIT while a song plays) */
        ui.hot_col = 0;
        ui.hot_t = 40;
    } else if (g != GR_TOOLS && g != GR_SLICES) {
        preset_jump(s, env_mod() ? 10u : 1u);
    }
}

/* HOME / REC / SAVE: tap on release, hold 0.7 s fires once. t0 = press time | 1,
 * bit 1 = fired (or swallowed: then the release is no tap either) */
enum { BT_NONE, BT_TAP, BT_HOLD };
static uint32_t btn_hold(uint32_t *t0, uint32_t label, uint32_t now, int hold_ok)
{
    uint32_t tap;
    if ((fm1_in.buttons >> panel.btn[label]) & 1u) {
        if (!*t0)
            *t0 = (now | 1u) & ~2u;
        else if (hold_ok && !(*t0 & 2u) && now - (*t0 & ~3u) > 700u * 1000u * FM1_TICKS_PER_US) {
            *t0 |= 2u;
            return BT_HOLD;
        }
        return BT_NONE;
    }
    tap = *t0 && !(*t0 & 2u);
    *t0 = 0;
    return tap ? BT_TAP : BT_NONE;
}

/* the quick layers: ui_layer.c (included after this file) */
static void layer_masks(void);
static void layer_arm(uint32_t pressed, uint32_t now);
static uint32_t layer_held(void);
static int layer_knobs_quiet(void);
static uint32_t layer_gesture(uint32_t now, uint32_t combo);
static void layer_show(void);
static void layer_tap(uint32_t l);
static void layer_keys(uint32_t keys);
static void layer_knob(uint32_t k, int32_t s);
static void fx_map_sync(void);
static void fx_assign(int32_t s);
static void fx_default(void);
static int layer_play(void);
static int layer_set_open(void);
static uint32_t layer_oct(uint32_t pressed, uint32_t oct);
static void layer_oct_open(uint32_t pressed);
static int layer_allowed(void);
static uint32_t ly_bit(uint32_t l);
static void layer_lock_input(uint32_t pressed);

/* a page button let go (they act on release; a layer's own button: layer_gesture). 1: it acted (EDIT on STEP, USER,
 * PROJECT, AUTOMATION) instead of opening a page */
static int page_tap(uint32_t b)
{
    uint32_t f;
    if (b == B_EDIT && detail_on()) {                    /* DETAIL (1.5.1): the step's CHANCE RATCH NUDGE VEL back */
        if (chain_busy())
            ui_message("STOP TO EDIT");
        else
            sd_reset();
        return 1;
    }
    if (b == B_EDIT && song.seq_mode && !ui.home && cur_page()->graph == GR_ROLL) {   /* STEP: EDIT clears the step */
        step_mask_t held = lock_held_mask();
        if (chain_busy()) { ui_message("STOP TO EDIT"); return 1; }
        if (sm_any(held)) {                               /* a step held: its locks (the step stays) */
            lock_clear(held);
            return 1;
        }
        step_undo_take(TSEL, 0);                         /* (1.8: SAVE held puts it back) */
        step_clear(&TSEL->step[ui.cursor]);
        (void)motion_clear_locks(TSEL, ui.cursor);
        motion_undo_done(TSEL);
        cursor_set(ui.cursor + 1);
        ui_message("STEP CLEARED");
        str_cpy(ui.msg2, "[SAVE] HOLD TO UNDO", sizeof ui.msg2);
        return 1;
    }
    if (b == B_EDIT && !ui.home && cur_page()->graph == GR_EVENTS) {   /* AUTOMATION: EDIT deletes the row's record */
        ev_delete();
        return 1;
    }
    if (b == B_EDIT && !ui.home && (cur_page()->graph == GR_USER || cur_page()->graph == GR_SLOTS)) {
        name_rename();                                  /* SAVE > USER / PROJECT: EDIT renames the slot */
        return 1;
    }
#if FELUCCA_UNLEASHED
    if (b == B_EDIT && !ui.home && cur_page()->graph == GR_FILES) {
        if (!fs1_ui_avail()) ui_message("NO /data FOLDER");
        else if (fs1_ui_bank_open()) ui_message("CLOSE BANK FIRST");
        else if (fs1_ui_is_virtual(fs1_ui_cur()) || fs1_ui_cur() >= fs1_ui_count()) ui_message("PICK A FILE");
        else if (transport_busy()) ui_message("STOP TO EDIT");
        else confirm_open(CF_ERASE_FILE, fs1_ui_cur());
        return 1;
    }
    if (b == B_EDIT && !ui.home && cur_page()->graph == GR_MORPH) {
        mph_a_snap();
        return 1;
    }
    if (b == B_EDIT && !ui.home && cur_page()->graph == GR_XYZ) {
        uint32_t ti = song.sel % NTRK;
        ul_xyz_cfg[ti].hold = (uint8_t)!ul_xyz_cfg[ti].hold;
        if (!ul_xyz_cfg[ti].hold) {
            ul_xyz_cfg[ti].z = 0u;
            if (ul_xyz_cfg[ti].x_off || ul_xyz_cfg[ti].y_off)
                ul_xyz_spring[ti] = 1u;
        }
        ui_message(ul_xyz_cfg[ti].hold ? "XYZ HOLD ON" : "XYZ HOLD OFF");
        ui.force = 1;
        return 1;
    }
    if (b == B_EDIT && !ui.home && cur_page()->graph == GR_TAPE_MOT) {
        uint32_t ti = song.sel % NTRK;
        ul_tape_ensure_defaults();
        ul_tape_clear_lane(ti, ul_tape_cfg[ti].sel_lane);
        ui_message("LANE CLEARED");
        ui.force = 1;
        return 1;
    }
#endif
    for (f = FAM_HOME + 1u; f < FAM_COUNT; f++)        /* (GLO SEQ SAVE ..: HOME is ui_input's, home_tap) */
        if (FAM_BTN[f] == b && b != B_HOME) {
            open_family(f);
            return 0;
        }
    return 0;
}

/* a track whose sound's sample is missing (engines.c snd_missing: an empty user slot, a built-in set this build lacks;
 * it plays a sine): the no-file icon and NO SAMPLE (ui.c MSG_NO_SAMPLE). Once per track and source: at power-on, a sound
 * or project load, SRC / SET turned, a slot erased; again after another source or a project load. One a frame; after
 * a message already showing (LOADED) as the second message. Not on notes: nothing in the audio path */
static void sample_notice(void)
{
    uint32_t k, code;
    for (k = 0; k < NTRK; k++) {
        code = 0;
        if (!snd_missing(&trk[k], &code)) {
            snd_said[k] = 0;
            continue;
        }
        if (snd_said[k] == code)
            continue;
        snd_said[k] = (uint8_t)code;
        if (ui.msg_t)
            str_cpy(ui.msg2, MSG_NO_SAMPLE, sizeof ui.msg2);
        else
            ui_message(MSG_NO_SAMPLE);
        return;
    }
}

/* 1.5.5 (#208): MIDI IN notes since the last frame (seq.c midi_seen): their tracks light (midi_lit), and with MENU > MIDI >
 * AUTO SELECT ON a track that is not selected becomes the selected one, but not while the selected track has had notes
 * within MF_HOLD_MS (two tracks played together, a chord across tracks: the selection stays) nor within MF_HOLD_MS of the
 * last such switch (no flicker), nor with MIDI IN SEL (every note is the selected track's), the menu or a layer up, nor
 * while the selected track is being edited (mf_busy). The lowest such track if several. 1: it switched */
#define MF_HOLD_MS 250u
/* every pass's start (the menu, NAME, SCREEN OFF too): the notes since the last pass light their tracks and are this
 * pass's (mf_seen: SCREEN WAKE +MIDI, AUTO SELECT); a pass that returns before midi_follow drops them (no AUTO SELECT
 * later from a note played in the menu, NAME or the dark) */
static void midi_take(void)
{
    uint32_t k, now = fm1_ms | 1u;
    fm1_irq_off();
    mf_seen = midi_seen;
    midi_seen = 0;
    fm1_irq_on();
    for (k = 0; k < NTRK; k++)
        if ((mf_seen >> k) & 1u)
            midi_lit_ms[k] = now;
}
/* an edit of the selected track in progress: a step held for a lock (STEP, the DRUM grid), a step being entered on the
 * roll, a grid hit waiting for its key's release, a dialog */
static int mf_busy(void)
{
    return lock_held() || (ui.entry_open && (fm1_in.notes & ~kb_layer)) || sm_any(ui.plk_rm) || ui.confirm;
}
static int midi_follow(void)
{
    static uint32_t sw_ms;                              /* the last switch, fm1_ms | 1 (0 none) */
    uint32_t seen = mf_seen, k, now = fm1_ms | 1u, cand, lit;
    mf_seen = 0;
    if (!seen)
        return 0;
    lit = midi_lit_ms[song.sel];                        /* (the selected track's last note: midi_take lit it now if */
                                                        /* this pass has one, and then nothing switches) */
    cand = seen & ~(1u << song.sel);
    k = 0;
    if (cand && !((seen >> song.sel) & 1u) && (ui_rec_prefs & (PREF_MIDI_FOLLOW >> 8)) && song.g[G_ROUTE] != ROUTE_SEL &&
        !ui.menu && !ui.layer && !mf_busy() && (!lit || now - lit >= MF_HOLD_MS) &&
        (!sw_ms || now - sw_ms >= MF_HOLD_MS)) {
        while (!((cand >> k) & 1u))
            k++;
        track_select(k);
        sw_ms = now;
        k = 1;
    } else
        k = 0;
    return (int)k;
}

/* messages of things that happened elsewhere (a load, the editor, MIDI in): after this frame's own */
static void ui_notices(void)
{
    static uint32_t midi_t, midi_last;
    sample_notice();
    ml_poll();                                          /* (MIDI LEARN: a CC came for the picked parameter) */
    if (motion_full) { motion_full = 0; ui_message("AUTOMATION FULL"); }
    if (clock_lost) {                                   /* (1.8: PLAY with CLK USB / TRS and no clock coming) */
        ui_message(clock_lost == 1u ? "NO CLOCK (USB)" : "NO CLOCK (TRS)");
        clock_lost = 0;
    }
    if (midi_follow())                                  /* (AUTO SELECT took the track: no "MIDI IN -> Tn") */
        midi_hint = 0;
    if (midi_hint) {                                    /* MIDI notes into a track that is not selected */
        uint32_t h = midi_hint;
        midi_hint = 0;
        if (!ui.msg_t && (h != midi_last || fm1_ms - midi_t > 4000u)) {
            char b[4] = {'T', (char)('0' + h), 0, 0};
            ui_say("MIDI IN -> ", b);
            midi_last = h;
            midi_t = fm1_ms;
        }
    }
}

#if FELUCCA_UNLEASHED
static void seq_clear_all_tracks(void)
{
    uint32_t ti;
    for (ti = 0u; ti < NTRK; ti++) {
        track_t *t = &trk[ti];
        track_defaults_steps(t);
        motion_clear(t);
        t->nheld = 0;
        t->arp_phys = 0;
        pat_sig[ti] = ~steps_sig(t);
    }
    ui.force = 1;
}
#endif

static void ui_confirm_handle(uint32_t oct)
{
    if (oct & 2u) {
        uint32_t kind = ui.confirm;
        ui.confirm = 0;
        ui.force = 1;
        if (kind == CF_OVR_PROJ) {                  /* overwrite: the NAME screen writes it */
            name_open(NK_PROJ_SAVE, ui.confirm_trk % PROJ_SLOTS);
        } else if (kind == CF_OVR_USER) {
            name_open(NK_USER_SAVE, ui.confirm_trk);
        } else if (kind == CF_ERASE_USER) {
            up_ui(1u, ui.confirm_trk);
        } else if (kind == CF_ERASE_PROJ) {
            (void)project_erase(ui.confirm_trk % PROJ_SLOTS);
#if FELUCCA_UNLEASHED
        } else if (kind == CF_ERASE_FILE) {
            (void)fs1_ui_delete_cur();
#endif
        } else if (kind == CF_LOAD_PAT) {
#if FELUCCA_UNLEASHED
            pat_load_ui(&trk[ui.confirm_trk % NTRK], pat_pick_global());
#else
            pat_load_ui(&trk[ui.confirm_trk % NTRK], pat_pick());
#endif
            str_cpy(ui.msg2, "[SAVE] HOLD TO UNDO", sizeof ui.msg2);
        } else if (kind == CF_CLEAR_MOTION) {
            track_t *t = &trk[ui.confirm_trk % NTRK];
            if (!chain_busy()) { load_begin(t, UNDO_PAT); motion_clear(t); load_end(t); ui_message("AUTOMATION CLEARED"); }
        } else if (kind == CF_DEL_ROW) {
            uint32_t r = ui.confirm_trk;
            if (!chain_busy() && r < chain_config.count) {
                for (; r + 1u < chain_config.count; r++) chain_config.row[r] = chain_config.row[r + 1u];
                chain_config.count--;
                if (ui.song_row > chain_config.count) ui.song_row = chain_config.count;
                ui_message("SECTION DELETED");
            }
        } else if (kind == CF_CLEAR_SONG) {
            if (!chain_busy()) { chain_defaults(&chain_config); ui.song_row = 0; ui_message("SONG CLEARED"); }
        } else if (kind == CF_INIT_SOUND) {
            if (!chain_busy()) { set_engine(TSEL->eng_req); ui_message("SOUND INIT"); }
        } else if (kind == CF_LEARN_CLEAR) {
            ui_message(ml_clear_all() ? "LEARN CLEARED" : "NOTHING LEARNED");
        } else if (kind == CF_LOAD_PROJ) {
            project_load(ui.confirm_trk % PROJ_SLOTS);
        } else if (kind == CF_CLEAR_ALL) {
            (void)project_new();
#if FELUCCA_UNLEASHED
        } else if (kind == CF_CLEAR_ALL_SEQ) {
            seq_clear_all_tracks();
            ui_message("ALL SEQ CLEARED");
#endif
        } else if (kind == CF_CLEAN_SOUND) {
            if (!chain_busy()) { clean_engine(); ui_message("CLEAN INIT"); }
        } else {
            track_t *t = &trk[ui.confirm_trk % NTRK];
            load_begin(t, UNDO_PAT);
            track_defaults_steps(t);
            load_end(t);
            t->nheld = 0;                           /* and the latched arp chord */
            t->arp_phys = 0;
            if (kind == CF_CLEAR_TRK) {
                char b[12] = "1 CLEARED";
                b[0] = (char)('1' + ui.confirm_trk);
                ui_say("TRACK ", b);
            } else {
                ui_message("PATTERN CLEARED");
            }
        }
    } else if (oct & 1u) {
        ui.confirm = 0;
        ui.force = 1;
    }
}

#if FELUCCA_UNLEASHED
#include "unleashed/lote13/ul_touch.c"

/* Shared Row-2 companion / sub-row knob handler (physical [ARP]+K1..4 and ED_CRV op 112 subop 0).
 * Returns 1 if handled, 0 if the current page has no Row-2 companion target. */
static int ul_edit_row2_knob(uint32_t k, int32_t s)
{
    const page_t *pg = cur_page();
    k &= 3u;
    if (!s)
        return 0;
    if (!ui.home && pg->graph == GR_MORPH) {   /* MORPH + ARP+K1..4: Mutator Section / Mode / Explorer / Undo */
        if (k == 0u) {
            ul_mut_step_sect(s);
        } else if (k == 1u) {
            ul_ext.mph_wild = (s > 0) ? 1u : 0u;
            ui.force = 1;
            ui_message(ul_ext.mph_wild ? "MUTATE: WILD" : "MUTATE: SMART");
        } else if (k == 2u) {
            if (s > 0) {
                ul_mut_snapshot(song.sel % NTRK);
                load_begin(TSEL, UNDO_SOUND);
                ul_mut_apply(TSEL, TSEL->p, TSEL->p, UL_MUT_FX, 64u, 0);
                ul_mut_apply(TSEL, TSEL->p, TSEL->p, UL_MUT_ENV, 64u, 0);
                load_end(TSEL);
                ui.force = 1;
                ui_message("EXPLR FX+ENV");
            } else {
                ul_mut_undo();
            }
        } else {
            ul_mut_undo();
        }
        ui.hot_col = (uint8_t)(4u + k);
        ui.hot_t = 40;
        return 1;
    }
    if (!ui.home && mi_pro_ui_page(pg->graph)) {
        mi_pro_ui_sub_knob(pg->graph, k, s);
        ui.hot_col = (uint8_t)(4u + k);
        ui.hot_t = 40;
        return 1;
    }
    if (!ui.home && pg->graph == GR_WAVE_PRO) {
        ul_wave_pro_glo_knob(k, s);
        ui.hot_col = (uint8_t)(4u + k);
        ui.hot_t = 40;
        return 1;
    }
    if (!ui.home && pg->graph == GR_VAPRO_PRO) {
        uint32_t ti = song.sel % NTRK;
        ul_vapro_cfg_t *vc = &ul_vapro_cfg[ti];
        int32_t dir = s > 0 ? 1 : -1;
        ul_vapro_ensure_defaults();
        if (k == 0u) {
            vc->sub_pg = (uint8_t)((vc->sub_pg + 4u + (uint32_t)dir) & 3u);
        } else {
            uint8_t sub = vc->sub_pg & 3u;
            if (sub == 0u) {
                if (k == 1u) vc->bass_comp = (uint8_t)clamp((int32_t)vc->bass_comp + s * 4, 0, 127);
                else if (k == 2u) vc->slope = (uint8_t)clamp((int32_t)vc->slope + s * 4, 0, 127);
                else vc->wdf_bias = (uint8_t)clamp((int32_t)vc->wdf_bias + s * 4, 0, 127);
            } else if (sub == 1u) {
                if (k == 1u) vc->wdf_drive = (uint8_t)clamp((int32_t)vc->wdf_drive + s * 4, 0, 127);
                else if (k == 2u) vc->wdf_bias = (uint8_t)clamp((int32_t)vc->wdf_bias + s * 4, 0, 127);
                else vc->vco3_level = (uint8_t)clamp((int32_t)vc->vco3_level + s * 4, 0, 127);
            } else if (sub == 2u) {
                if (k == 1u) vc->vco2_shape = (uint8_t)clamp((int32_t)vc->vco2_shape + s * 4, 0, 128);
                else if (k == 2u) vc->noise_level = (uint8_t)clamp((int32_t)vc->noise_level + s * 4, 0, 127);
                else vc->xmod = (uint8_t)clamp((int32_t)vc->xmod + s * 4, 0, 127);
            } else {
                if (k == 1u) vc->vco3_semi = (int8_t)clamp((int32_t)vc->vco3_semi + s, -24, 24);
                else if (k == 2u) vc->vco3_shape = (uint8_t)clamp((int32_t)vc->vco3_shape + s * 4, 0, 127);
                else vc->vco3_level = (uint8_t)clamp((int32_t)vc->vco3_level + s * 4, 0, 127);
            }
        }
        ul_vapro_dirty = 1u;
        ui.force = 1;
        ui.hot_col = (uint8_t)(4u + k);
        ui.hot_t = 40;
        return 1;
    }
    if (!ui.home && pg->graph == GR_WAYPNTS) {
        uint32_t ti = song.sel % NTRK;
        if (k == 0u) {
            ul_wp_ui_sub[ti] = (uint8_t)(s > 0 ? 1u : 0u);
            ui.force = 1;
        } else {
            uint8_t saved = ul_wp_ui_sub[ti];
            ul_wp_ui_sub[ti] = 1u;
            ul_wp_ui_knob(GR_WAYPNTS, k == 1u ? 0u : (k == 2u ? 1u : 2u), s);
            ul_wp_ui_sub[ti] = saved;
        }
        ui.hot_col = (uint8_t)(4u + k);
        ui.hot_t = 40;
        return 1;
    }
    if (!ui.home && pg->graph == GR_BB_EXPR) {
        if (k == 0u && s != 0) {
            ul_bytebeat_mutate((uint32_t)ul_bytebeat_get_op_count() * 2654435761u + (uint32_t)(s > 0 ? 17u : 97u) + (uint32_t)TSEL->p[P_E3] * 131u);
        } else if (k == 1u && s != 0) {
            TSEL->p[P_E3] = (int16_t)clamp(TSEL->p[P_E3] + s * 4, 0, 127);
        } else if (k == 2u && s != 0) {
            TSEL->p[P_E4] = (int16_t)clamp(TSEL->p[P_E4] + s * 4, 0, 127);
        } else if (k == 3u && s != 0) {
            name_open(NK_BB_EXPR, song.sel % NTRK);
        }
        ui.hot_col = (uint8_t)(4u + k);
        ui.hot_t = 40;
        ui.force = 1;
        return 1;
    }
    if (!ui.home && pg->graph == GR_ATTR_MOD) {
        uint32_t ti = song.sel % NTRK;
        ul_attr_mod_ensure_init();
        ul_attr_mod_cfg_t *amc = &ul_attr_mod_cfg[ti];
        uint8_t *ptrs[8] = { &amc->depth, &amc->rate, &amc->d_pit, &amc->d_flt, &amc->d_fld, &amc->d_amp, &amc->d_pan, &amc->d_sub };
        uint32_t idx = (lock_held() ? 4u : 0u) + (k & 3u);
        *ptrs[idx] = (uint8_t)clamp((int32_t)*ptrs[idx] + s * 4, 0, 127);
        ui.hot_col = (uint8_t)(4u + k);
        ui.hot_t = 40;
        ui.force = 1;
        return 1;
    }
    if (!ui.home && pg->graph == GR_H8_TMPL) {
        uint32_t ti = song.sel % NTRK;
        if (k == 0u) {
            int32_t dir = s > 0 ? 1 : -1;
            ul_h8_tmpl_ui_bank[ti] = (uint8_t)((ul_h8_tmpl_ui_bank[ti] + 4 + dir) & 3u);
            ui.force = 1;
        } else if ((ul_h8_tmpl_ui_bank[ti] & 3u) >= 2u) {
            ul_h8_tmpl_ui_knob(GR_H8_TMPL, k, s);
        } else {
            uint8_t saved = ul_h8_tmpl_ui_bank[ti];
            ul_h8_tmpl_ui_bank[ti] = 1u;
            ul_h8_tmpl_ui_knob(GR_H8_TMPL, k, s);
            ul_h8_tmpl_ui_bank[ti] = saved;
        }
        ui.hot_col = (uint8_t)(4u + k);
        ui.hot_t = 40;
        return 1;
    }
#ifdef UNLEASHED_UL_FAUNA2_STATE_H
    if (!ui.home && pg->graph == GR_FAUNA_PRO) {
        uint32_t ti = song.sel % NTRK;
        ul_fna2_cfg_t *fc = &ul_fna2_cfg[ti];
        fc->active = 1u;
        if (k == 0u) {
            int32_t sp = (int32_t)fc->species_b + (s > 0 ? 1 : -1);
            if (sp < 0) sp += (int32_t)FNA_SP_N;
            fc->species_b = (uint8_t)((uint32_t)sp % FNA_SP_N);
        } else if (k == 1u) {
            fc->hybrid_morph = (uint8_t)clamp((int32_t)fc->hybrid_morph + s * 4, 0, 127);
        } else if (k == 2u) {
            fc->subharm = (uint8_t)clamp((int32_t)fc->subharm + s * 4, 0, 127);
        } else {
            fc->chaos = (uint8_t)clamp((int32_t)fc->chaos + s * 4, 0, 127);
        }
        ui.hot_col = (uint8_t)(4u + k);
        ui.hot_t = 40;
        ui.force = 1;
        return 1;
    }
#endif
    if (!ui.home && pg->graph == GR_TAPE_MOT) {
        uint32_t ti = song.sel % NTRK;
        ul_tape_ensure_defaults();
        if (k == 0u) {
            uint32_t nsteps = ul_tape_nsteps(&ul_tape_cfg[ti]);
            ul_tape_rt[ti].step = (uint8_t)((ul_tape_rt[ti].step + nsteps + (s > 0 ? 1 : -1)) % nsteps);
            ul_tape_rt[ti].phase_q15 = (uint16_t)(((uint32_t)ul_tape_rt[ti].step * 32768u) / nsteps);
        } else if (k == 1u) {
            uint32_t ln = ul_tape_cfg[ti].sel_lane % UL_TAPE_LANES;
            uint32_t st = ul_tape_rt[ti].step % ul_tape_nsteps(&ul_tape_cfg[ti]);
            int32_t cur = ((ul_tape_cfg[ti].written[ln] >> st) & 1u) ? (int32_t)ul_tape_cfg[ti].val[ln][st] : 0;
            ul_tape_record_step(ti, ln, st, (int8_t)clamp(cur + s * 4, -64, 63));
            if (ul_tape_cfg[ti].mode == UL_TAPE_OFF)
                ul_tape_cfg[ti].mode = UL_TAPE_PLAY;
        } else if (k == 2u) {
            if (s > 0) {
                ul_tape_capture_snapshot(ti);
                ui_message("TAPE SNAPSHOT");
            }
        } else {
            if (s < 0) {
                ul_tape_clear_track(ti);
                ui_message("TAPE CLEARED");
            } else {
                ul_tape_clear_lane(ti, ul_tape_cfg[ti].sel_lane);
                ui_message("LANE CLEARED");
            }
        }
        ui.force = 1;
        ui.hot_col = (uint8_t)(4u + k);
        ui.hot_t = 40;
        return 1;
    }
    if (!ui.home && (pg->graph == GR_ARP_PRO || pg->graph == GR_ARP_TAP)) {
        uint32_t ti = song.sel % NTRK;
        uint8_t saved = ul_arp_rt[ti].arp_sub_pg;
        ul_arp_rt[ti].arp_sub_pg = 1u;
        ul_lote08_ui_knob(GR_ARP_PRO, k, s);
        ul_arp_rt[ti].arp_sub_pg = saved;
        ui.hot_col = (uint8_t)(4u + k);
        ui.hot_t = 40;
        return 1;
    }
    ul_lay_sync();
        if (ul_view_dense_active() && ul_lay.card2_h) {   /* DETAIL: ARP + K1..K4 edits Row 2 */
        if (ui.home) {
            track_t *ht = TSEL;
            uint32_t pid = ul_home_slot_param(4u + (k & 3u), &ht, 0);
            int16_t *vp = &ht->p[pid];
            const param_desc_t *d = track_desc(ht, pid);
            if (part_off((uint32_t)(ht - trk))) {
                ui_message("PART OFF (PARTS 2)");
                return 1;
            }
            orig_note(vp, ht);
            {
                int16_t prev = *vp;
                *vp = (int16_t)param_turn(d, *vp, accel(EN_K1 + k, s, d->fmt == F_ENUM ? 0 : d->max - d->min));
                ul_tape_on_param_edit(ht, pid, prev, *vp);
            }
            motion_capture(ht, pid, *vp);
            ml_knob(ht, pid);
        } else if (ul_lay.comp_page < NPAGES) {
            const page_t *prev_over = page_over;
            page_over = &PAGES[ul_lay.comp_page];
            edit_param(k, s);
            page_over = prev_over;
        }
        ui.force = 1;
        ui.hot_col = (uint8_t)(4u + k);
        ui.hot_t = 40;
        return 1;
    }
    return 0;
}
#endif

#if FELUCCA_UNLEASHED
static void ul_auto_cb_step_preset(uint32_t ti, int delta)
{
    track_t *t = &trk[ti % NTRK];
    uint32_t e = t->eng_req % NENGINES;
    uint32_t np = ENGINES[e]->npresets ? ENGINES[e]->npresets : 1u;
    int32_t cur = (int32_t)(t->preset % np) + delta;
    while (cur < 0) cur += (int32_t)np;
    apply_preset_to(t, (uint32_t)cur % np);
    ui.force = 1;
}
static void ul_auto_cb_rand_preset(uint32_t ti, uint32_t seed)
{
    track_t *t = &trk[ti % NTRK];
    uint32_t e = t->eng_req % NENGINES;
    uint32_t np = ENGINES[e]->npresets ? ENGINES[e]->npresets : 1u;
    apply_preset_to(t, seed % np);
    ui.force = 1;
}
static void ul_auto_cb_step_engine(uint32_t ti, int delta)
{
    track_t *t = &trk[ti % NTRK];
    int32_t ne = (int32_t)(t->eng_req % NENGINES);
    uint32_t tries;
    for (tries = 0u; tries < NENGINES; tries++) {
        ne += delta;
        while (ne < 0) ne += (int32_t)NENGINES;
        ne %= (int32_t)NENGINES;
        if (!ul_engine_is_retired((uint32_t)ne)) break;
    }
    set_engine_of(t, (uint32_t)ne);
    apply_preset_to(t, 0u);
    ui.force = 1;
}
static void ul_auto_cb_rand_engine(uint32_t ti, uint32_t seed)
{
    track_t *t = &trk[ti % NTRK];
    uint32_t e = seed % NENGINES, tries;
    for (tries = 0u; tries < NENGINES; tries++) {
        if (!ul_engine_is_retired(e)) break;
        e = (e + 1u) % NENGINES;
    }
    uint32_t np = ENGINES[e]->npresets ? ENGINES[e]->npresets : 1u;
    set_engine_of(t, e);
    apply_preset_to(t, (seed >> 8) % np);
    ui.force = 1;
}
static void ul_auto_cb_set_eng_prst(uint32_t ti, uint32_t eng, uint32_t prst)
{
    track_t *t = &trk[ti % NTRK];
    if (eng != 0xFFu && eng < NENGINES)
        set_engine_of(t, eng);
    uint32_t e = t->eng_req % NENGINES;
    uint32_t np = ENGINES[e]->npresets ? ENGINES[e]->npresets : 1u;
    apply_preset_to(t, prst % np);
    ui.force = 1;
}
static void ul_auto_cb_set_param(uint32_t ti, uint32_t pid, int16_t val)
{
    track_t *t = &trk[ti % NTRK];
    if (pid == 250u) {
        uint32_t cs = ul_cut_slot_of(t->engine);
        if (cs < 8u) t->p[P_E0 + cs] = val;
        else t->p[P_ED_FLT] = (int16_t)clamp((int32_t)val - 64, -64, 63);
        ui.force = 1;
        return;
    }
    if (pid == 251u) {
        uint32_t rs = ul_res_slot_of(t->engine);
        if (rs < 8u) t->p[P_E0 + rs] = val;
        ui.force = 1;
        return;
    }
    if (pid == 252u) {
        t->p[P_DIST] = val;
        ui.force = 1;
        return;
    }
    if (pid < P_COUNT) {
        t->p[pid] = val;
        ui.force = 1;
    }
}
static const ul_auto_host_t ul_auto_host_cb = {
    ul_auto_cb_step_preset,
    ul_auto_cb_rand_preset,
    ul_auto_cb_step_engine,
    ul_auto_cb_rand_engine,
    ul_auto_cb_set_eng_prst,
    ul_auto_cb_set_param,
};
#endif

static void ui_input(void)
{
#if FELUCCA_UNLEASHED
    /* Single-producer SPSC: audio/block tick in seq.c owns ul_auto_tick_audio() while playing.
     * UI thread is strictly consumer (drains actions). */
    (void)ul_auto_drain_actions(&ul_auto_host_cb);
#endif
    uint32_t pressed = fm1_input_edges(0), notes = fm1_input_note_edges(), now = fm1_ticks(), id, b, k;
    uint32_t home, rec, save;
    uint32_t oct;
    uint32_t lay, combo = 0, lytap, lkeys, glo, kq = 0;
#if FELUCCA_UNLEASHED
    uint32_t play = BT_NONE;
#endif
    int32_t s, sel = 0, ks[4] = {0, 0, 0, 0};
    static uint32_t lock_ms;                            /* BPM LOCK: the last locked SELECT turn (fm1_ms | 1; 0 none) */
    midi_take();                                        /* (MIDI IN notes: lights, SCREEN WAKE, AUTO SELECT's) */
    midi_pc_poll();                                     /* MIDI Program Change (before fm6_poll: a bank voice) */
    fm6_poll();                                         /* FM6: PTCH turned -> its patch */
#if !FELUCCA_FM4
    for (k = 0; k < NTRK; k++)                          /* a DIGITAL sound any other way (the paths convert it */
        if (trk[k].eng_req == ENGI_DIGITAL)             /* already): FM6 (fm4_convert.c) */
            fm4_track(&trk[k]);
#endif
    perf_latch_on = fx_latch & 1u;                      /* (MENU > FX LATCH; a settings load sets it too) */
    fx_map_sync();                                      /* (the FX layer's key map: ui_layer.c, a settings load too) */
    fx_usb_fixed = (ui_prefs & PREF_USB_FIXED) != 0u;   /* (MENU > USB LEVEL: fx.c, audio.c) */
    scope_mix = (ui_prefs2 & (PREF_SCOPE_MIX >> 16)) != 0u;   /* (MENU > SCOPE: fx.c, audio.c) */
#if FELUCCA_UNLEASHED
    ul_curve_pro = (ui_ul_prefs & UL_PREF_STOCK) == 0u;       /* (MENU > AUDIO > CURVE: curves_ul.h) */
    fx_all_off = (ui_ul_prefs & UL_PREF_FX_OFF) != 0u;        /* (MENU > AUDIO > EFFECTS) */
    ul_mknobs_off = (ui_ul_prefs & UL_PREF_MKNOBS_OFF) != 0u; /* (MENU > MIDI > MIDI KNOBS) */
#endif
    rp_apply();                                         /* (MENU > CLICK, CLICK LEVEL, COUNT-IN: click.c, seq.c) */
    if (!ui.menu)
        usb_serial_apply();                             /* (MENU > USB SERIAL: when the menu has closed) */
    settings_later_poll();                              /* (#197: LIST / FAV written once the view is left or idle) */
    follow_poll();                                      /* (1.6, #242: SEQ's roll follows the play position) */
    if (scr_input(pressed, notes))                      /* MENU > SCREEN OFF: dark, or the wake gesture: swallowed */
        return;                                         /* (before the buttons' timers: no tap or hold after it) */
#if FELUCCA_UNLEASHED
    if (ul_help_on()) {
        int32_t hs;
        if (pressed & ((1u << panel.btn[B_EDIT]) | (1u << panel.btn[B_HOME]) | (1u << panel.btn[B_OCTDN]))) {
            if (pressed & (1u << panel.btn[B_HOME]))
                ui.home_t0 |= 2u;
            ul_help_close();
            enc_drop();
            return;
        }
        if (pressed & (1u << panel.btn[B_OCTUP])) {
            ul_help_tab = (uint8_t)((ul_help_tab + 1u) % UL_HELP_TAB_N);
            ui.force = 1;
        }
        if ((hs = panel_enc(EN_SELECT)) != 0 || (hs = panel_enc(EN_K1)) != 0) {
            int32_t nt = (int32_t)ul_help_tab + (hs > 0 ? 1 : -1);
            if (nt < 0) nt = UL_HELP_TAB_N - 1;
            if (nt >= UL_HELP_TAB_N) nt = 0;
            ul_help_tab = (uint8_t)nt;
            ui.force = 1;
        }
        if ((hs = panel_enc(EN_ALGO)) != 0 || (hs = panel_enc(EN_K2)) != 0)
            track_select((uint32_t)clamp((int32_t)song.sel + (hs > 0 ? 1 : -1), 0, NTRK - 1));
        enc_drop();
        return;
    }
#endif
    if (mom.n && !mom_down()) {                         /* MOMENTARY: LFO let go (or the menu, a layer ..): back */
        mom_restore();
        ui_message("BACK");
    }
    if (mom.n && ((pressed >> panel.btn[B_OCTUP]) & 1u)) {   /* .. OCT+ with LFO held: kept (no octave) */
        mom.n = 0;
        pressed &= ~(1u << panel.btn[B_OCTUP]);
        ui_message("KEPT");
    }
    home = btn_hold(&ui.home_t0, B_HOME, now, 1);
    rec = btn_hold(&ui.rec_t0, B_REC, now, 0);          /* (a tap; held, the REC layer: ui_layer.c) */
    save = btn_hold(&ui.save_t0, B_SAVE, now, !ui.menu && !ui.confirm);   /* held: UNDO (ui.c undo_swap) */
#if FELUCCA_UNLEASHED
    play = btn_hold(&ui.play_t0, B_PLAY, now, !ui.menu && !ui.confirm && !name_on() && !layer_held());
    if (!play && !layer_held() && !ui.menu && !ui.confirm && !name_on() &&
        ((pressed >> panel.btn[B_PLAY]) & 1u) && !((fm1_in.buttons >> panel.btn[B_PLAY]) & 1u) && !ui.play_t0)
        play = BT_TAP;
    {
        uint32_t ti;
        for (ti = 0; ti < NTRK; ti++) {
            if (ul_xyz_spring[ti]) {
                ul_xyz_trk_t *xc = &ul_xyz_cfg[ti];
                if (xc->hold) {
                    ul_xyz_spring[ti] = 0;
                } else {
                    int32_t dx = xc->x_off, dy = xc->y_off;
                    int32_t sx = dx > 0 ? (dx + 3) / 4 : dx < 0 ? (dx - 3) / 4 : 0;
                    int32_t sy = dy > 0 ? (dy + 3) / 4 : dy < 0 ? (dy - 3) / 4 : 0;
                    xc->x_off = (int8_t)(dx - sx);
                    xc->y_off = (int8_t)(dy - sy);
                    if (!xc->x_off && !xc->y_off)
                        ul_xyz_spring[ti] = 0;
                    ui.force = 1;
                }
            }
        }
    }
#endif
    layer_lock_input(pressed);                          /* (#83: a button closes a locked layer) */
    layer_arm(pressed, now);
    if (((pressed >> panel.btn[B_REC]) & 1u) && ui.ly == LAYER_REC)
        ui.rec_t0 |= 2u;                                /* (REC is its layer's button now: its tap is layer_tap's) */
    layer_oct_open(pressed);                            /* (OCT± with a SET layer's button down: it opens now) */
    oct = oct_taps(pressed, ui.menu || ui.confirm || act_cols() || name_on() || layer_set_open() || ui.ml.on);
    oct = layer_oct(pressed, oct);                      /* (a SET layer's OCT-: put back) */
    layer_masks();                                      /* seq.c: keys pressed with a layer's button are its own */
    lay = layer_held();
    glo = lay && ui.ly == LAYER_GLO;                    /* GLO held: SELECT is the tempo, BPM LOCK or not (#58) */
    if (!layer_allowed()) {
        perf_kill = 1;                                  /* (effects off until their keys are let go) */
        perf_latched = 0;                               /* (FX LATCH: the latched ones and the macros off) */
        perf_k[0] = perf_k[1] = perf_k[2] = perf_k[3] = 0;
    }
    else if (!kb_layer)
        perf_kill = 0;
    {   /* a key pressed with the button: a combo (its edge, or the ISR already took it); then not the grid's or a step's */
        static uint32_t kb_seen;
        lkeys = kb_layer & ~kb_seen;
        combo = lay && (notes || lkeys);
        kb_seen = kb_layer;
    }
    if (lay)
        lkeys |= notes & ~fm1_in.notes;                 /* (tapped and let go already) */
    notes &= ~kb_layer;
    if (ui.cl_on && !ui.home && cur_page()->graph == GR_CHORD) {
        uint32_t i;
        for (k = 0; k < 32u; k++)
            if ((notes >> k) & 1u) {
                uint8_t n = (uint8_t)kb_pitch(TSEL, k, song.octave);
                for (i = 0; i < ui.cl_n && ui.cl_note[i] != n; i++)
                    ;
                if (i == ui.cl_n && ui.cl_n < 4u)
                    ui.cl_note[ui.cl_n++] = n;
                ui.force = 1;
            }
    }
    if (!lay && ((pressed >> panel.btn[B_HOME]) & 1u) && env_mod()) {
        ui.home_t0 |= 2u;
        home = BT_NONE;
#if FELUCCA_UNLEASHED
        ul_reset_apply(song.sel % NTRK, 0u);
        ui_message("PAGE RESET");
#endif
    }
    if (lay) {                                          /* a layer's button held: keys, knobs and buttons are combos */
        combo |= (pressed & ~ly_bit(ui.ly) &            /* (REC + PLAY: PLAY plays and REC let go soon is still */
                  ~(ui.ly == LAYER_REC ? 1u << panel.btn[B_PLAY] : 0u)) != 0u;   /* a tap, it arms: as before) */
        notes = 0;                                      /* (the keys are the layer's, not the grid's or a step's) */
        if (pressed & (1u << panel.btn[B_SAVE]))       /* no UNDO, no page */
            ui.save_t0 |= 2u;
        if (pressed & (1u << panel.btn[B_HOME])) {     /* no menu, no HOME; GLO + HOME toggles STD/DETAIL or WIDE */
            ui.home_t0 |= 2u;
#if FELUCCA_UNLEASHED
            if (glo && !ui.menu && !ui.confirm && !name_on()) {
                uint16_t pw = ul_lay.scr_w, ph = ul_lay.scr_h;
                ul_view_toggle();
                if (ul_lay.scr_w != pw || ul_lay.scr_h != ph)
                    ui_draw();
            }
#endif
        }
        for (k = 0; k < 4u; k++)                        /* KNOB 1..4: the layer's (ui_layer.c layer_knob) */
            if ((ks[k] = panel_enc(EN_K1 + k)) != 0)
                combo = 1;
        if ((s = panel_enc(EN_PRESET)) != 0 && ui.ly == LAYER_FX) {   /* (a stray turn would load another sound) */
            fx_assign(s);                               /* FX: the white key held takes the next effect */
            combo = 1;
        }
        if (ui.ly == LAYER_FX && ((pressed >> panel.btn[B_EDIT]) & 1u))
            fx_default();                               /* .. EDIT: its default back */
#if FELUCCA_UNLEASHED
        if (glo && !ui.menu && !ui.confirm && !name_on() && ((pressed >> panel.btn[B_EDIT]) & 1u)) {
            ui.ly = 0u;
            ui.ly_t0 = 0u;
            ui.layer = 0u;
            ul_help_open(UL_HELP_TAB_ENG);
            enc_drop();
            return;
        }
#endif
        panel_enc(EN_ALGO);                             /* (another track: OCT- puts back the layer's track only) */
        if (glo && (sel = panel_enc(EN_SELECT)) != 0)   /* GLO + SELECT: the tempo, a combo (OCT- puts it back) */
            combo = 1;
    } else if ((kq = (uint32_t)layer_knobs_quiet()) != 0) {   /* a layer letting go: KNOB 1..4 are nobody's (#39) */
        for (k = 0; k < 4u; k++)
            if (panel_enc(EN_K1 + k) != 0)
                combo = 1;                              /* (with the button let go this frame: no tap) */
    }
    lytap = layer_gesture(now, combo);
    layer_show();
    layer_keys(lkeys);
    for (k = 0; k < 4u; k++)
        if (ks[k]) {
            layer_knob(k, ks[k]);
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
        }
    song.grid = (uint8_t)keys_mode();                 /* (the menu, a dialog: the keys play again; NAME: silent) */
    if (home == BT_TAP && ui.menu) {                    /* HOME (pressed, or held) closes the menu, from ABOUT too; */
        menu_close();                                   /* the release of the hold that opened it is no tap */
        home = BT_NONE;                                 /* (menu_close went HOME already) */
    } else if (home == BT_HOLD) {                       /* HOME held: open the menu, or leave it */
        if (ui.menu) {
            menu_close();
        } else {
            ui.menu = 1;                                /* (at the tab and row it was left at) */
            ui.confirm = 0;                             /* (a clear dialog is cancelled, NAME too) */
            name_close();
            ui.force = 1;
            song.seq_mode = 0;
        }
    }
    if (rec == BT_TAP && !ui.menu && !ui.confirm && !name_on()) {   /* REC pressed in another layer (REC alone: */
        if (fm1_in.buttons & (1u << panel.btn[B_SEQ]))  /* its layer's tap); nothing in the menu, a dialog or NAME; */
            step_rec_toggle();                          /* SEQ held: STEP REC / LIVE REC (#256) */
        else
            rec_tap();
    }
    if ((ui.menu || ui.confirm || name_on()) && ((pressed >> panel.btn[B_PLAY]) & 1u) &&
        (song.playing || chain_busy() || seq_counting())) {
        transport_req = 2;                              /* PLAY stops a transport from the menu, a dialog, NAME (1.8;
                                                         * NAME: one started meanwhile, MIDI Start, the editor, so the
                                                         * name can be saved); here it never starts one */
#if FELUCCA_UNLEASHED
        ui.play_t0 |= 2u;
#endif
    }
    if (ui.menu) {                                      /* SAVE / REC taps do nothing here (HOME: above) */
        if (ui.save_t0)
            ui.save_t0 |= 2u;
        ui.pg_down = 0;
        if (!ui.home_t0)
            menu_input(oct);
        return;
    }
    if (name_on() && !ui.confirm) {                     /* NAME: the keys type, KNOB 1 / 2, OCT+ / OCT- (ui_name.c); */
        if (ui.save_t0)                                 /* SAVE does nothing */
            ui.save_t0 |= 2u;
        ui.pg_down = 0;
        name_input(notes, oct);
        return;
    }
    if (save == BT_HOLD && chain_busy())
        ui_message("STOP TO UNDO");
    else if (save == BT_HOLD)                                /* SAVE held: undo the last sound load */
        undo_swap();
    else if (save == BT_TAP && !ui.confirm)             /* SAVE acts on release (a hold is the undo) */
        open_family(FAM_SAVE);
    if (ui.confirm) {                                   /* OCT- cancels, OCT+ does it; nothing else reacts */
        ui_confirm_handle(oct);
        ui.pg_down = 0;
        enc_drop();
        return;
    }
    if (lytap)                                          /* a layer's button acts on release (held: the layer; SEQ's */
        layer_tap(lytap);                               /* on every page since 1.2, its tap the SEQ pages) */
    if (home == BT_TAP)                                 /* HOME acts on release: a hold opens the menu */
        home_tap();
    cursor_fix();                                       /* LEN may have changed (knob, editor, load) */
#if FELUCCA_UNLEASHED
    if (play == BT_HOLD) {
        if (!ui.home && (cur_page()->graph == GR_MIDI_LIB || cur_page()->graph == GR_MIDI_MIX || cur_page()->graph == GR_MIDI_SEQ))
            ul_mlib_transport_btn(0u);
        else
            play_src_cycle();
    } else if (play == BT_TAP) {
        static uint32_t play_last_ms;
        if (play_last_ms && fm1_ms - play_last_ms <= 300u) {
            fx_flush_req = 1;
            ul_mlib_transport_btn(0u);
            transport_req = 2;
            play_last_ms = 0;
            ui_message("STOP ALL");
        } else {
            play_last_ms = fm1_ms ? fm1_ms : 1u;
            if (!ui.home && cur_page()->graph == GR_PATS) {
                if (pat_filt_count() > 0u)
                    ul_phr_preview_toggle(song.sel, pat_pick_global());
            } else if (!ui.home && (cur_page()->graph == GR_MIDI_LIB || cur_page()->graph == GR_MIDI_MIX || cur_page()->graph == GR_MIDI_SEQ)) {
                ul_mlib_transport_btn(1u);
            } else if (song.playing || chain_busy() || seq_counting()) {
                transport_req = 2;
            } else if (song.paused) {
                transport_req = 5;
            } else {
                uint32_t src = play_src_active();
                if (src == PLAY_SRC_SONG || (!ui.home && cur_page()->graph == GR_SONG))
                    chain_play_ui();
                else if (src == PLAY_SRC_CAP) {
                    uint32_t ti = song.sel % NTRK;
                    cap_ensure_defaults();
                    if (cap.ln[ti] > 0u && cap.state[ti] != 1u)
                        cap_toggle(ti);
                    transport_req = 1;
                } else {
                    transport_req = 1;
                }
            }
        }
    }
#endif
    for (id = 0; id < 14u; id++) {
        if (!((pressed >> id) & 1u))
            continue;
        b = panel_btn_of(id);
        switch (b) {
        case B_PLAY:
#if FELUCCA_UNLEASHED
            if (layer_play()) {                         /* (GLO held: RESTART) */
                ui.play_t0 |= 2u;
                break;
            }
            if (lay == LAYER_REC) {
                ui.play_t0 |= 2u;
                if (song.playing || chain_busy() || seq_counting())
                    transport_req = 2;
                else
                    transport_req = 1;
            }
            break;
#else
            if (layer_play())                           /* (GLO held: RESTART) */
                break;
            if (song.playing || chain_busy() || seq_counting())   /* (a count-in: PLAY stops it) */
                transport_req = 2;
            else if (!ui.home && cur_page()->graph == GR_SONG)
                chain_play_ui();
            else
                transport_req = 1;
            break;
#endif
        case B_SEQ:
        case B_REC:                                     /* tap: above; held, its layer (ui_layer.c) */
        case B_SAVE:
        case B_FX:                                      /* the layers' buttons: ui_layer.c */
        case B_GLO:
        case B_SCL:
        case B_EDIT:
        case B_HOME:
            break;
        case B_OCTDN:
        case B_OCTUP: {
            uint32_t both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
            if (act_cols() || layer_set_open() || ui.ml.on)   /* action pages: enter / back (below); SET layers: OCT-; */
                break;                                  /* MIDI LEARN: clear / done (below) */
#if FELUCCA_UNLEASHED
            if (NTRK > 4u && !ui.menu && (fm1_in.buttons & both) != both &&
                (!ui.home && (cur_page()->graph == GR_PARTS || cur_page()->graph == GR_PARTS2 || cur_page()->scope == SC_TRK))) {
                ui.trk_bank = (b == B_OCTUP) ? 1u : 0u;
                ui.force = 1;
                break;
            }
            if (!ui.home && !ui.menu && (fm1_in.buttons & both) != both &&
                ((ts_ui_page(cur_page()->graph) && ts_ui_key_any(cur_page()->graph, b)) ||
                 ul_smat_ui_key(cur_page()->graph, b) || ul_modpro_ui_key(cur_page()->graph, b) ||
                 ul_arp_ui_key(cur_page()->graph, b)))
                break;
#endif
            if ((fm1_in.buttons & both) == both)
                song.octave = 0;
            else
                song.octave += b == B_OCTDN ? (song.octave > -3 ? -1 : 0) : (song.octave < 3 ? 1 : 0);
            break;
        }
        default:                                        /* page buttons (GLO SCL ENV LFO EDIT ARP): when let go */
            if (!lay)                                   /* (with FX held: swallowed) */
                ui.pg_down |= (uint16_t)(1u << id);
            break;
        }
    }
    b = ui.pg_down & ~fm1_in.buttons;
    ui.pg_down &= (uint16_t)~b;
    for (id = 0; b; id++, b >>= 1)
        if (b & 1u)
            page_tap(panel_btn_of(id));
    if (act_cols() && (oct & 2u)) {                     /* action pages: OCT+ does the picked action, */
        act_do();
    } else if (act_cols() && (oct & 1u)) {              /* OCT- drops it, or (none picked) goes HOME */
#if FELUCCA_UNLEASHED
        if (cur_page()->graph == GR_BFIND && br_has_find()) {
            br_find[0] = br_find[1] = br_find[2] = br_find[3] = 0u;
            ui_message("FIND CLEARED");
            ui.force = 1;
        } else
#endif
        {
            ui.cl_on = 0;
            if (cur_page()->graph != GR_PATS && ui.act)
                ui.act = 0;
            else
                go_home();
        }
    } else if (ui.ml.on && oct) {                          /* MIDI LEARN: OCT- clears the picked CC, OCT+ done */
        ml_oct(oct);
    }
    song.grid = (uint8_t)keys_mode();                 /* (seq.c: the keys are the grid's) */
#if FELUCCA_SLICE
    if (notes && slice_page_on())                       /* SLICES: a key picks the slice it plays */
        slice_keys_pick(notes);
#endif
    lock_keys();                                        /* (a grid key on a hit let go: the hit goes) */
    if (song.grid == 3u) {
        song_keys(notes);
    } else if (song.grid) {
        grid_keys(notes);
    } else if (song.seq_mode && cur_page()->graph == GR_ROLL) {   /* STEP */
        if (seq_counting() || live_rec_sel() || !((song.rec >> song.sel) & 1u)) /* LIVE REC uses the playhead;
                                                         * unarmed keys only play */
            ui.entry_open = 0;
        else if (!chain_busy())
            seq_entry(notes);                           /* STEP REC uses the cursor even during playback */
        else if (notes)
            ui_message("STOP TO EDIT");
    }

    /* #102: the knobs a layer took above are not read again here. The TIMER5 scan (10 kHz) counts detents while this
     * pass runs, so one landing after the layer's read went to the page as well: KNOB 1..4 edited the layer's control
     * and the page under it (HOME's sound, motion recorded), PRESETS could load a sound. They stay for the next pass */
    kq |= lay;
    if (!lay && (s = panel_enc(EN_PRESET)) != 0)
        presets_turn(s);
    if (!lay && (s = panel_enc(EN_ALGO)) != 0)     /* ALGORITHM: the selected track, on every page */
        track_select((uint32_t)clamp((int32_t)song.sel + (s > 0 ? 1 : -1), 0, NTRK - 1));
    if ((s = glo ? sel : panel_enc(EN_SELECT)) != 0) {   /* SELECT knob = global tempo; */
        if (!glo && sel_mode() >= SEL_MODW) {         /* MENU > SELECT MODW / VEL (1.5.6, #84): it plays */
            sel_play(sel_mode(), s);
        } else if (!glo && sel_mode() == SEL_PAGE) {   /* MENU > SELECT PAGE (1.5.5, #188): the pages, a detent
                                                         * each (ui.c page_turn); the tempo is GLO + SELECT, CLOCK's
                                                         * KNOB 1 and TAP. Not while a layer's button is down or
                                                         * letting go, LFO is held (MOMENTARY) or steps are held */
            int32_t dir = s > 0 ? 1 : -1;
            k = (uint32_t)(s > 0 ? s : -s);
            if (k > 4u) k = 4u;
            for (; k && !lay && !kq && !mom_down() && !lock_held(); k--)
                page_turn(dir);
        } else if (glo || !(ui_prefs & PREF_BPM_LOCK)) {
            song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + accel(EN_SELECT, s, 200), GP[G_BPM].min, GP[G_BPM].max);
            ui.bpm_t = 40;                              /* the header's BPM lights up; no message over the header */
        } else {                                        /* MENU > BPM LOCK ON (#58): only with GLO held (and on HOME >
                                                         * CLOCK, GLO's F4 TAP); a turn burst says so once */
            if (!lock_ms || fm1_ms - lock_ms > 1000u)
                ui_message("BPM LOCKED");
            lock_ms = fm1_ms | 1u;
        }
    }
    if (cc_hit) {
        uint32_t h = cc_hit, c, tn = (h >> 12) - 1u, cid = h & 0xFFFu;
        int shown = 0;
        cc_hit = 0;
        for (c = 0; c < 4u && !lay && tn < NTRK; c++) {
            int hit;
            if (ui.home) {
                int16_t *vp;
                (void)home_param(c, &vp);
                hit = home_trk(c) == &trk[tn] && vp == &trk[tn].p[cid];
            } else {
                hit = tn == song.sel && (uint32_t)cur_page()->id[c] == cid;
            }
            if (hit) {
                ui.hot_col = (uint8_t)c;
                ui.hot_t = 40;
                shown = 1;
            }
        }
        if (!shown && !lay && tn < NTRK) {
            const param_desc_t *d = param_desc_of(eng_idx(trk[tn].eng_req), cid);
            if (d && d->label && d->label[0] != '-') {
                char val[16], msg[24];
                const char *u = 0;
                uint32_t i = 0, j = 0;
                param_format(d, trk[tn].p[cid], val, &u);
                while (val[i] && i + 1u < sizeof msg) { msg[i] = val[i]; i++; }
                if (u) while (u[j] && i + 1u < sizeof msg) { msg[i++] = u[j++]; }
                msg[i] = 0;
                ui_say(d->label, msg);
            }
        }
    }
    for (k = 0; k < 4u && !kq; k++) {
        const page_t *pg = cur_page();
        int16_t *hv;
        step_mask_t held;
        if ((s = panel_enc(EN_K1 + k)) == 0)
            continue;
        if (env_mod()) {
            knob_back(k);
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
            continue;
        }
        if (mom_down())                                 /* (LFO + a knob, MOMENTARY or not: LFO's release opens no page) */
            ui.pg_down &= (uint16_t)~(1u << panel.btn[B_LFO]);
        held = lock_held_mask();
        if (sm_any(held)) {                             /* a step held on STEP: KNOB k locks (parameter locks) */
            lock_turn(k, s, held);
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
            continue;
        }
        if (mom_down() && mom_turn(k, s)) {             /* MOMENTARY: LFO held (no automation, no undo) */
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
            continue;
        }
#if FELUCCA_UNLEASHED
        if (arp_mod_held() && ul_edit_row2_knob(k, s)) {
            (void)arp_mod();
            continue;
        }
#endif
        if (ui.home || pg->scope == SC_STEP || pg->scope == SC_TRK || page_desc(pg, k, &hv) ||
            ((pg->graph == GR_USER || pg->graph == GR_MOD || pg->graph == GR_PATS) && k == 0u)
            || pg->graph == GR_SONG || (pg->graph == GR_SLICES && k < 2u) || fop_page(pg->graph)
#if FELUCCA_UNLEASHED
            || p5u_page(pg->graph) || pg->graph == GR_QGDLY || pg->graph == GR_MIFX
            || pg->graph == GR_GEN || pg->graph == GR_GEN2 || pg->graph == GR_GEN3 || pg->graph == GR_GEN4 || pg->graph == GR_AFTER
            || pg->graph == GR_LFO2A || (pg->graph == GR_LFO2B && k < 3u)
            || pg->graph == GR_CEXT || pg->graph == GR_CAP
            || pg->graph == GR_PARTS || pg->graph == GR_PARTS2
            || (pg->graph == GR_INS && pg->id[0] == P_IMIX && k == 3u)
            || pg->graph == GR_INS2 || (pg->graph == GR_INS2M && k == 0u)
            || pg->graph == GR_INS3 || (pg->graph == GR_INS3M && k == 0u)
            || pg->graph == GR_MORPH
            || pg->graph == GR_MIDI_LIB || pg->graph == GR_MIDI_MIX || pg->graph == GR_MIDI_SEQ
            || pg->graph == GR_FILES || pg->graph == GR_BFIND
            || pg->graph == GR_FAUNA_PRO || pg->graph == GR_BB_EXPR || pg->graph == GR_ATTR_MOD
            || duell_ui_page(pg->graph)
            || duell_inline_slot(pg, k)
            || mi_pro_ui_page(pg->graph)
            /* Carril 2A extension point: GR_TS_FORM..GR_TS_PERF input handling */
#endif
            ) {   /* (not an empty
                                                                                                          * column) */
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
        }
        if (ui.home) {
            int16_t *vp;
            const param_desc_t *d = home_param(k, &vp);
#if FELUCCA_UNLEASHED
            if (part_off(home_levels() ? ui_bank_trk(k) : song.sel)) {
                ui_message("PART OFF (PARTS 2)");
                continue;
            }
#endif
            orig_note(vp, home_trk(k));
            {
                int16_t prev = *vp;
                *vp = (int16_t)param_turn(d, *vp, accel(EN_K1 + k, s, d->fmt == F_ENUM ? 0 : d->max - d->min));
                ul_tape_on_param_edit(home_trk(k), (uint32_t)(vp - home_trk(k)->p), prev, *vp);
            }
            motion_capture(home_trk(k), (uint32_t)(vp - home_trk(k)->p), *vp);   /* (LEVELS: that track's, as MIXER) */
            ml_knob(home_trk(k), (uint32_t)(vp - home_trk(k)->p));
        } else {
            edit_param(k, s);
        }
    }
    ui_notices();
}

/* ---------------------------------------------------- panel setup --- */
/* 30 s without input: give up and keep the old table (a stuck key cannot hang the boot). A piano key cancels at
 * any time: the keys are not part of what is taught, so one works whatever the buttons' table says */
#define SETUP_IDLE_MS 30000u
#define SETUP_GIVE_UP(t0) (fm1_ms - (t0) > SETUP_IDLE_MS || fm1_in.notes != 0u)
static void setup_title(void)
{
    uint32_t sw = UI_W, sh = UI_H;
    int32_t ox = (int32_t)(sw - 240u) / 2, oy = (int32_t)(sh - 240u) / 2;
    lcd_fill(0, 0, sw, sh, T_BG);
    if (sw >= 480u) {
        uint32_t cw = 400u, ch = 240u, dx = (sw - cw) / 2u, dy = (sh - ch) / 2u;
        uint32_t step = CV_MAX / cw, y0;
        const char *t = "HARDWARE CALIBRATION";
        int32_t x = ((int32_t)cw - (16 + 6 + text_w(&AF_M, t))) / 2;
        if (!step) step = 1u;
        for (y0 = 0u; y0 < ch; y0 += step) {
            uint32_t bh = (ch - y0) > step ? step : (ch - y0);
            cv_begin(cw, bh, T_BG);
            cv_oy = -(int32_t)y0;
            if (ux.style)
                cv_rrect(0, 0, (int32_t)cw, (int32_t)ch, 10, T_RULE, T_BG);
            cv_rrect(!!ux.style, !!ux.style, (int32_t)cw - 2 * !!ux.style, (int32_t)ch - 2 * !!ux.style,
                     10 - !!ux.style, T_SURF, ux.style ? T_RULE : T_BG);
            cv_icon_mid(x, 26, 16, ICON_X_DOCTOR, T_THEME, T_SURF);
            cv_text_on(x + 22, 18, &AF_M, t, T_TEXT, T_SURF);
            cv_text_in(0, 46, (int32_t)cw, &AF_S, "TEACH EACH BUTTON AND KNOB", T_MID, T_SURF);
            cv_rect(24, 70, (int32_t)cw - 48, 1, T_LINE);
            cv_text_in(0, 204, (int32_t)cw, &AF_S, "ANY KEY: CANCEL", T_DIM, T_SURF);
            cv_oy = 0;
            cv_blit(dx, dy + y0);
        }
        lcd_sync();
        return;
    }
    {   /* the title with its icon (the menu row's), centred together; M from y 8 as before */
        const char *t = "HARDWARE CALIBRATION";
        int32_t x = (240 - (16 + 6 + text_w(&AF_M, t))) / 2;
        cv_begin(240, 24, T_BG);
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(2), "calibration title centred");
        GFX_HOOK_ALIGN(0, HEAD_MY + AF_M_CAP_Y, 0, HEAD_MY + AF_M_CAP_Y + AF_M_CAP_H, AL_V | AL_PASS,
                       "header icon on its title's line");
        cv_icon_mid(x, 12, 16, ICON_X_DOCTOR, T_THEME, T_BG);
        cv_text(x + 22, HEAD_MY, &AF_M, t, T_TEXT);
        cv_blit((uint32_t)ox, (uint32_t)(oy + 5));
    }
    draw_text_box((uint32_t)ox, (uint32_t)(oy + 32), 240, &AF_S, "TEACH EACH BUTTON AND KNOB", T_MID, 1);
    lcd_fill((uint32_t)(ox + 16), (uint32_t)(oy + 56), 208, 1, T_LINE);
    draw_text_box((uint32_t)ox, (uint32_t)(oy + 206), 240, &AF_S, "ANY KEY: CANCEL", T_DIM, 1);
}
static void setup_show(const char *what, const char *name)     /* "PRESS" / "TURN RIGHT", the control */
{
    uint32_t sw = UI_W, sh = UI_H;
    int32_t ox = (int32_t)(sw - 240u) / 2, oy = (int32_t)(sh - 240u) / 2;
    if (sw >= 480u) {
        uint32_t cw = 400u, ch = 240u, dx = (sw - cw) / 2u, dy = (sh - ch) / 2u;
        draw_text_line(dx + 20u, dy + 94u, cw - 40u, &AF_M, what, T_MID, T_SURF, 1);
        draw_text_line(dx + 20u, dy + 124u, cw - 40u, &AF_L, name, T_THEME, T_SURF, 1);
        return;
    }
    draw_text_box((uint32_t)ox, (uint32_t)(oy + 80), 240, &AF_S, what, T_MID, 1);
    draw_text_box((uint32_t)ox, (uint32_t)(oy + 100), 240, &AF_L, name, T_THEME, 1);
}
static void panel_setup(void)
{
    uint32_t i, used = 0, t0 = fm1_ms;
    const panel_t old = panel;
    setup_title();
    while (fm1_in.buttons) {                             /* wait for OCT-/OCT+ release */
        fm1_wdt_feed();
        if (SETUP_GIVE_UP(t0))
            goto timeout;
    }
    fm1_input_edges(0);
    for (i = 0; i < NB; i++) {
        uint32_t p = 0, id;
        setup_show("PRESS", B_NAME[i]);
        t0 = fm1_ms;
        while (!(p & ~used)) {
            fm1_wdt_feed();
            p |= fm1_input_edges(0);
            if (SETUP_GIVE_UP(t0))
                goto timeout;
        }
        for (id = 0; id < 14u; id++)
            if (((p & ~used) >> id) & 1u)
                break;
        panel.btn[i] = (uint8_t)id;
        used |= 1u << id;
    }
    used = 0;
    for (i = 0; i < NE; i++) {
        uint32_t e;
        int32_t st = 0;
        setup_show("TURN RIGHT", E_NAME[i]);
        for (e = 0; e < 7u; e++)
            fm1_enc_take(e);
        t0 = fm1_ms;
        for (;;) {
            fm1_wdt_feed();
            if (SETUP_GIVE_UP(t0))
                goto timeout;
            for (e = 0; e < 7u; e++)
                if (!((used >> e) & 1u) && (st = fm1_enc_take(e)) != 0)
                    break;
            if (e < 7u)
                break;
        }
        panel.enc[i] = (uint8_t)e;
        panel.dir[i] = (int8_t)(st > 0 ? 1 : -1);
        used |= 1u << e;
        fm1_delay_ms(300);
        fm1_enc_take(e);
    }
    panel.magic = PANEL_MAGIC;
    lcd_fill(0, 0, UI_W, UI_H, T_BG);
    ui.force = 1;
    return;
timeout:
    panel = old;
    lcd_fill(0, 0, UI_W, UI_H, T_BG);
    ui.force = 1;
    ui_message("SETUP CANCELLED");
}
