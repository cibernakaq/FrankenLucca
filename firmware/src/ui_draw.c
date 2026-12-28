/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca UI drawing: the header, the four knob cards, the footer (steps + engine / preset / page)
 * and the frame; the panel between the cards and the footer is ui_graph.c. The layout:
 * flat SURF cards and panels on BG,
 * rounded corners, no rules (MENU > STYLE LINE: no SURF, 1 px rules between the areas instead: draw_gaps), colours from the theme tokens only (gfx.c T_*).
 * Type, by role: M (15 px) what is read: values, titles, messages, every list's rows, the
 * selected item's detail; S (12 px) what describes it: labels, units, key hints (a keycap's word), the footer, map
 * and layer cells, graph annotations, document text; L (28 px) the one big readout of a screen. Where M cannot fit
 * (a card value with its unit wider than the card, a dialog question or a header message too long) it is set in S;
 * free text (names) is ellipsised at its size. */
static void draw_menu(void);
static int name_on(void);                              /* NAME (ui_name.c) */
static step_mask_t lock_held_mask(void);             /* parameter locks: the steps held on STEP (ui_input.c) */
static int lock_held(void);
static void name_draw(void);
#include "ui_help.c"                                   /* 1.5: HELP's hints (draw_foot, ui_layer.c draw_layer) */

/* --------------------------------------------------------- drawing --- */
#define COL_W CARD_W                                  /* a card: 57 x 44 at x 3 + 59 c, y 28 */
#define COL_H CARD_H
#if FELUCCA_UNLEASHED
#define UI_W      (ul_lay.scr_w ? ul_lay.scr_w : UL_NATIVE_W)
#define UI_H      (ul_lay.scr_h ? ul_lay.scr_h : UL_NATIVE_H)
#define UI_FOOT_Y (ul_lay.foot_y ? ul_lay.foot_y : (UL_NATIVE_H - 58u))
#define UI_HEAD_H (ul_lay.head_h ? (int32_t)ul_lay.head_h : (UI_W >= 640u ? 38 : H_HEAD))
#define UI_FOOT_H (ul_lay.foot_h ? (int32_t)ul_lay.foot_h : (UI_W >= 640u ? 58 : H_FOOT))
#define UI_HD     (UI_W >= 640u && UI_H >= 480u)
#else
#define UI_W      240u
#define UI_H      240u
#define UI_FOOT_Y Y_FOOT
#define UI_HEAD_H H_HEAD
#define UI_FOOT_H H_FOOT
#define UI_HD     0
#endif
#define HEAD_SY CAP_IN(S, UI_HEAD_H)
#define HEAD_MY CAP_IN(M, UI_HEAD_H)

static int32_t batt_level(void)                         /* thresholds 531 / 561 / 591 on ADC ch3 */
{
    return song.batt_raw >= 591 ? 3 : song.batt_raw >= 561 ? 2 : song.batt_raw >= 531 ? 1 : 0;
}
/* A USB host powers us; there is no separate charger status line.
 * 4 means external power (a steady bolt inside the battery), otherwise its level. */
static int32_t batt_shown(void)
{
    if (usb.config && !usb.suspended)
        return 4;
    return batt_level();
}

/* REC: filled, the selected track armed; outlined, another track armed */
static void draw_rec_mark(int32_t x, uint16_t bg)
{
    if (song.rec)
        cv_icon_mid(x, UI_HEAD_H / 2, 16, (song.rec >> song.sel) & 1u ? ICON_X_REC : ICON_X_REC_O, T_REC, bg);
}

/* the battery: a 16 px Fukiai icon. The stock thresholds give 0..3 bars of 3; the font has 0..4 bars of 4:
 * each level takes the nearest share, 0 -> battery_0 (empty), 1 (1/3) -> battery_1 (1/4), 2 (2/3) ->
 * battery_3 (3/4), 3 (full) -> battery_4 (battery_2 is not used); USB power: battery_charging.
 * Colours as the drawn battery had them: one bar left the accent, empty MID (its outline), else THEME; USB power
 * (1.8): green (T_OK) */
static uint32_t batt_icon(int32_t lvl)
{
    static const uint8_t I[5] = {ICON_X_BAT0, ICON_X_BAT1, ICON_X_BAT3, ICON_X_BAT4, ICON_X_BAT_CHG};
    return I[clamp(lvl, 0, 4)];
}
static void draw_battery(int32_t bx)
{
    int32_t lvl = batt_shown();
    cv_icon_mid(bx, UI_HEAD_H / 2, 24, batt_icon(lvl), lvl == 4 ? T_OK : lvl == 1 ? T_WARN : lvl == 0 ? T_MID : T_THEME, T_BG);   /* 24 px: the glyph is wide and short */
}

/* ---------------------------------------------------- rolling digits --- */
/* A number that changes rolls its changed digits like a slot machine; only the drawing: the value, the gauge,
 * the hot colour and the sound change at once. Up: the old digit leaves upward and the new one comes from below;
 * down: the reverse. ROLL_FRAMES UI frames (ui.frame, ~135 ms) on an integer ease-out (ROLL_EASE: cubic, over
 * half-way in a quarter of the time, no overshoot); the ones digit first, each place one frame later, all ending
 * together on a frame equal to the static render. Clipped to the value strip, which alone is redrawn while it
 * rolls (a card: rows ROLL_Y.., the header: the BPM's columns). Characters other than digits never roll.
 * A change during a roll retargets it: it restarts from the value it was going to. Shown at once (no roll):
 * a change within ROLL_SNAP frames of the last one (a fast turn reads better as plain numbers), another
 * shape (length, sign, a non-digit, a name or an enum, a value set in S), another label or unit, a track /
 * engine / palette change (ui.roll[].sig), ui.force (a page change), a card's first draw; MENU > ANIM OFF (#46). */
#define ROLL_FRAMES 9u
#define ROLL_SNAP 3u                                    /* frames (~45 ms) */
#define ROLL_BPM 8u                                     /* ui.roll[]: eight cards (0..7), then the header BPM */
#define ROLL_Y 18                                       /* a card's value strip: rows 18..34, its figures (21..31) in the middle, */
#define ROLL_H 17                                       /* the label (MONO's chip: to row 17) above it, the gauge (38) below */
static const uint8_t ROLL_EASE[17] = {0, 45, 84, 118, 147, 172, 193, 210, 223, 234, 242, 247, 251, 253, 254, 255, 255};

static int roll_digit(char c) { return c >= '0' && c <= '9'; }
/* +1 / -1: b rolls in from a (same length, digits where a has digits, the rest equal and one of + - .),
 * the sign of b - a; 0: b is shown at once */
static int roll_dir(const char *a, const char *b)
{
    uint32_t i;
    int d = 0, neg = 0;
    for (i = 0; a[i] || b[i]; i++) {
        if (i + 1u >= sizeof ui.roll[0].from || roll_digit(a[i]) != roll_digit(b[i]))
            return 0;
        if (!roll_digit(a[i]) && (a[i] != b[i] || (a[i] != '-' && a[i] != '+' && a[i] != '.')))
            return 0;
        neg |= a[i] == '-';
        if (!d && a[i] != b[i])
            d = b[i] > a[i] ? 1 : -1;
    }
    return neg ? -d : d;
}
/* field k now shows b instead of a: roll (a retarget mid-roll), or snap */
static void roll_note(uint32_t k, const char *a, const char *b, int snap)
{
    uint32_t el = (uint8_t)(ui.frame - ui.roll[k].t0);
    int d = roll_dir(a, b);
    ui.roll[k].t0 = (uint8_t)ui.frame;
    ui.roll[k].from[0] = 0;
    if (snap || !d || el < ROLL_SNAP || (ui_prefs & PREF_ANIM_OFF))
        return;
    str_cpy(ui.roll[k].from, a, sizeof ui.roll[k].from);
    ui.roll[k].dir = (int8_t)d;
}
/* s (M) at x, y with field k's roll: each character at its pen in s (the digits are tabular and never kerned,
 * so the old value has the same pens); a rolling digit has moved o of the strip's h rows (ROLL_EASE, one frame
 * later per place from the right), clipped to the strip. The roll's last frame clears it: the static text. */
static int32_t roll_text(uint32_t k, int32_t x, int32_t y, const char *s, uint16_t fg)
{
    const aafont_t *f = &AF_M;
    uint32_t e = (uint8_t)(ui.frame - ui.roll[k].t0) + 1u, i, p = 0;
    const char *a = ui.roll[k].from;
    int32_t cy = k < ROLL_BPM ? (UI_HD ? 28 : ROLL_Y) : 0, h = k < ROLL_BPM ? (UI_HD ? 27 : ROLL_H) : UI_HEAD_H;
    uint16_t bg = k < ROLL_BPM ? T_SURF : T_BG;
    char t[8], ch[2] = {0, 0};
    if (e >= ROLL_FRAMES)
        ui.roll[k].from[0] = 0;
    if (!a[0])
        return cv_text_on(x, y, f, s, fg, bg);
    str_cpy(t, s, sizeof t);
    for (i = 0; s[i]; i++)
        p += (uint32_t)roll_digit(s[i]);
    cv_cy0 = (int16_t)(cy + cv_oy);                     /* the strip (the static characters lie inside it) */
    cv_cy1 = (int16_t)(cy + cv_oy + h);
    cv_scroll = 1;                                      /* (the lint: rolling digits are cut on purpose) */
    for (i = 0; s[i]; i++) {
        int32_t px, ny = y;
        t[i] = 0;
        px = x + text_w(f, t);                          /* (its pen: no digit kerns) */
        t[i] = s[i];
        p -= (uint32_t)roll_digit(s[i]);
        if (s[i] != a[i]) {                             /* p: the places right of it */
            int32_t o = 0, dir = ui.roll[k].dir;
            if (e > p)                                  /* (e < ROLL_FRAMES: the LUT index stays in 1..16) */
                o = (int32_t)((ROLL_EASE[((e - p) * 32u / (ROLL_FRAMES - p) + 1u) >> 1] * (uint32_t)h + 128u) >> 8);
            ch[0] = a[i];
            cv_text_on(px, y - dir * o, f, ch, fg, bg);
            ny = y + dir * (h - o);
        }
        ch[0] = s[i];
        cv_text_on(px, ny, f, ch, fg, bg);
    }
    cv_cy0 = 0;
    cv_cy1 = (int16_t)cv_h;
    cv_scroll = 0;
    return x + text_w(f, s);
}

/* the header (y 0..24), three calm slots (1.2):
 *   left    the selected track's cushion (ink 4..20), the PROJECT slot letter of its pattern ("1 A", head_slot), the REC
 *           mark attached (filled: it is armed; outlined: another). A message centred hides the letter (its room)
 *   centre  the play state (stop, play, the song's disc), the metronome and the BPM (BPM LOCK ON: a lock right of
 *           it), the group's ink centred on x 120 (head_geo). The metronome swings on the click's beats (seq.c click_beat_now): mirrored
 *           on the bar's 2nd and 4th, the accent's on its 1st; stopped, still and MID
 *   right   the octave, or the song row while a song plays (ending at 208), and the battery (ink 216..236; its bolt
 *           says USB power: no separate USB icon)
 * A message or a layer's label replaces the centre and the octave, centred on x 120, up to
 * 166 px; while the BPM is being changed (a SELECT turn: bpm_t) or in the GLO layer the centre stays and the message
 * goes right of the BPM (over the right slot). Every element's ink centred on row 12 (H_HEAD / 2; ui_test.c
 * test_head_centres): icons by cv_icon_mid, text by its capitals' band (CAP_IN; the odd row left over above it, as
 * everywhere): M (BPM, the song row, the octave, a message: capitals rows 6..16) from y 2, S (OCT, a key hint: rows 7..15)
 * from y 4 */
#define HEAD_TRK_X 4                                   /* the track cushion's cell */
#define HEAD_REC_X 20                                  /* the REC mark's cell (ink 23..33), after the slot letter if any */
#define HEAD_SLOT_X 23                                 /* the slot letter's pen (ui_draw.c head_slot) */
#define HEAD_BAT_X 214                                 /* the battery's cell */
#define HEAD_GRP_R 208                                 /* the octave / song row ends here */
#define HEAD_MSG_W 166                                 /* a message centred on x 120: 37..203 (after the REC mark) */
#define HEAD_GAP 4                                     /* ink to ink: the metronome -> the BPM -> the lock */
#define HEAD_PLAY_GAP 6                                /* the play state -> the metronome */
/* the header's centre (1.5.6): the play state, the metronome and the BPM (BPM LOCK ON: its lock) as one group, its
 * ink (gx0 .. gx1, past it) centred on x 120 (before: the BPM's alone, the rest hanging off to the left). The play
 * state's slot (px0 .. px1) is as wide as the wider of stop and play, so the group stays put on PLAY / STOP (the
 * narrower ink right-aligned in it, its gap to the metronome kept; a song's disc reaches a few px further left). The
 * digits are placed by as many 0s as the BPM has digits (tabular figures: the same advance), so nothing moves while
 * the tempo changes, only with a digit more or less (or BPM LOCK turned). bx: the pen of the BPM, b: its ink; the
 * metronome's ink (mx0 .. mx1, past it); the BPM's rolling strip (sx0 .. sx1: between the metronome's cell, either
 * way round, and the lock's) */
typedef struct { int32_t bx, b[4], mx0, mx1, sx0, sx1, px0, px1, gx0, gx1; } head_geo_t;
#if FELUCCA_UNLEASHED
static void head_hd_strings(char *clk_s, char *swg_s, char *key_s)
{
    static const char *const ROOT_NM[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    static const char *const CLK_NM[3] = {"INT", "USB", "TRS"};
    uint32_t clk = (uint32_t)song.g[G_CLOCK] % 3u;
    uint32_t sc_idx = (uint32_t)clamp(TSEL->p[P_SCALE], 0, TP[P_SCALE].max);
    const char *sc_nm = TP[P_SCALE].names ? TP[P_SCALE].names[sc_idx] : "";
    str_cpy(clk_s, CLK_NM[clk], 8);
    str_cpy(swg_s, "SW ", 4);
    fmt_int(swg_s + 3, song.g[G_SWING]);
    str_cpy(swg_s + str_len(swg_s), "%", 2);
    str_cpy(key_s, ROOT_NM[(uint32_t)clamp(TSEL->p[P_ROOT], 0, 11) % 12u], 16);
    if (sc_nm[0]) {
        str_cpy(key_s + str_len(key_s), " ", 2);
        str_cpy(key_s + str_len(key_s), sc_nm, 16 - str_len(key_s));
    }
}
#endif
static void head_geo(head_geo_t *g, const char *bpm)
{
    int32_t ib[4], lb[4], pb[4], c = 16, pw, lw = 0;
    uint32_t sz = 16;
    char z[8] = "0000000";
    z[str_len(bpm) < 7u ? str_len(bpm) : 7u] = 0;
    text_ink(&AF_M, z, g->b);
    icon_ink(16, ICON_TEMPO, ib);
    if (icon_cell(&sz, ICON_TEMPO) >= 0)
        c = (int32_t)sz;
    icon_ink(16, ICON_X_STOP, pb);                     /* the play state's slot: the wider of stop and play */
    pw = pb[2] - pb[0];
    icon_ink(16, ICON_X_PLAY, pb);
    if (pb[2] - pb[0] > pw)
        pw = pb[2] - pb[0];
    icon_ink(16, ICON_X_LOCK, lb);
    if (ui_prefs & PREF_BPM_LOCK)
        lw = HEAD_GAP + lb[2] - lb[0];
    {
        int32_t grp_w = pw + HEAD_PLAY_GAP + (ib[2] - ib[0]) + HEAD_GAP + (g->b[2] - g->b[0]) + lw;
#if FELUCCA_UNLEASHED
        if (UI_HD) {
            char clk_s[8], swg_s[12], key_s[16];
            int32_t clk_w, swg_w, key_w, bpm_pill_w = grp_w + 18, tot_w, x0;
            head_hd_strings(clk_s, swg_s, key_s);
            clk_w = text_w(&AF_S, clk_s) + 14;
            swg_w = text_w(&AF_S, swg_s) + 14;
            key_w = text_w(&AF_S, key_s) + 14;
            if (key_w > 96) key_w = 96;
            tot_w = clk_w + 6 + bpm_pill_w + 6 + swg_w + 6 + key_w;
            x0 = HALF_UP((int32_t)UI_W - tot_w);
            g->gx0 = x0 + clk_w + 6 + 9;
        } else
#endif
        {
            g->gx0 = HALF_UP((int32_t)UI_W - grp_w);
        }
    }
    g->px0 = g->gx0;
    g->px1 = g->px0 + pw;
    g->mx0 = g->px1 + HEAD_PLAY_GAP;
    g->mx1 = g->mx0 + (ib[2] - ib[0]);
    g->bx = g->mx1 + HEAD_GAP - g->b[0];
    g->gx1 = g->bx + g->b[2] + lw;
    g->sx0 = g->mx1 + (ib[0] > c - ib[2] ? ib[0] : c - ib[2]);
    g->sx1 = g->bx + g->b[2] + HEAD_GAP - lb[0];
}
/* the metronome with its ink at x0 (beat: click_beat_now; the 2nd and 4th mirrored, the same ink box; the 1st the
 * accent's). Mirrored by cv_flip: the cell's alpha drawn right to left, no second glyph */
static void head_metro(int32_t x0, int32_t beat, uint16_t bg)
{
    int32_t ib[4], c = 16;
    uint32_t sz = 16;
    icon_ink(16, ICON_TEMPO, ib);
    if (icon_cell(&sz, ICON_TEMPO) >= 0)
        c = (int32_t)sz;
    cv_flip = (uint8_t)(beat > 0 && (beat & 1));
    cv_icon_mid(x0 - (cv_flip ? c - ib[2] : ib[0]), UI_HEAD_H / 2, 16, ICON_TEMPO, beat == 0 ? T_ACCENT : T_MID, bg);
    cv_flip = 0;
}
/* the width cv_free_hint(x, .., s, .., maxw) draws (its word, keycap and the ellipsised rest) */
static int32_t head_hint_w(const char *s, int32_t maxw)
{
    uint32_t n, i;
    int32_t id = kc_tag(s, &n), w = 0;
    char b[48];
    for (i = 0; id < 0 && i < 7u && s[i] && s[i] != ' '; i++)
        ;
    if (id < 0 && i && s[i] == ' ' && (id = kc_tag(s + i + 1u, &n)) >= 0) {
        char wd[8] = {0};
        uint32_t j;
        for (j = 0; j < i; j++)
            wd[j] = s[j];
        w = text_w(&AF_S, wd) + KH_GAP;
        s += i + 1u;
    }
    if (id >= 0 && kc_w((uint32_t)id) + KH_GAP < maxw - w) {
        w += kc_w((uint32_t)id) + KH_GAP;
        s += n;
        while (*s == ' ')
            s++;
        if (!*s)
            return w - KH_GAP;
    }
    text_fit(b, sizeof b, s, &AF_S, maxw - w);
    return w + text_w(&AF_S, b);
}
/* a key hint: a keycap first, or after the first word ("[SAVE] HOLD TO UNDO", "HOLD [GLO] QUICK"; cv_free_hint) */
static int head_is_hint(const char *s)
{
    uint32_t n, i;
    if (kc_tag(s, &n) >= 0)
        return 1;
    for (i = 0; i < 7u && s[i] && s[i] != ' '; i++)
        ;
    return i && s[i] == ' ' && kc_tag(s + i + 1u, &n) >= 0;
}
/* a message / a layer's label at x, or centred on x 120 (x < 0), at most maxw px with its
 * icon (ui.c MSG_NOFILE: the accent's) and a locked layer's lock. A message in M (as the panel's titles), a key hint
 * (a layer's label, "[SAVE] HOLD TO UNDO") in S as every keycap's word; a message M cannot hold in maxw (right of the
 * BPM; a long name) in S, ellipsised there if it must be */
static void head_msg(int32_t x, int32_t maxw)
{
    const char *m = ui.msg_t ? ui.msg : layer_head();
    int lock = !ui.msg_t && layer_locked();   /* #83: locked open (a double tap): the lock after its name */
    int icon = m[0] == MSG_NOFILE[0];
    int32_t lw = lock ? 15 : 0, iw = icon ? 16 + KH_GAP : 0;   /* the lock: its cell 6 px on, its ink to 15 */
    int big = !head_is_hint(m + icon) && text_w(&AF_M, m + icon) <= maxw - lw - iw;
    if (x < 0)
        x = (int32_t)(UI_W / 2u) - HALF_UP(iw + (big ? text_w(&AF_M, m + icon) : head_hint_w(m + icon, maxw - lw - iw)) + lw);
    if (icon)
        x += cv_icon_mid(x, UI_HEAD_H / 2, 16, ICON_X_NOFILE, T_ACCENT, T_BG) + KH_GAP;
    if (big) {
        GFX_HOOK_ALIGN(0, 0, 0, UI_HEAD_H, AL_V, "header text on its middle");
        x = cv_text(x, HEAD_MY, &AF_M, m + icon, T_TEXT);
    } else {
        x = cv_free_hint(x, HEAD_SY, m + icon, T_TEXT, T_BG, maxw - lw - iw);   /* (may start with a keycap) */
    }
    if (lock)
        cv_icon_mid(x + 6, UI_HEAD_H / 2, 16, ICON_X_LOCK, T_THEME, T_BG);
}
/* the slot letter after the track's cushion (1.2): the PROJECT slot of the pattern the selected track plays or edits.
 * A song playing: its section's slot for the track ("-" silent there); else the slot the working pattern came from
 * (ui.c pat_from: the last PROJECT load or save), with a mark ("A*") once it was edited since (its steps, LEN DIV SWING
 * GATE, QUANTIZE or automation: ui.c pat_from_sig); none at power-on, after a PHRASES pattern or the editor's restore.
 * b: the letter (b[1] '*' or 0); 0 = none */
static int head_slot(char *b)
{
    uint32_t k = song.sel % NTRK, s;
    b[1] = b[2] = 0;
    if (chain.running) {
        s = chain.lane[k];
        b[0] = s < 4u ? (char)('A' + s) : '-';
        return 1;
    }
    if (!pat_from[k] || pat_from[k] > 4u)
        return 0;
    b[0] = (char)('A' + pat_from[k] - 1u);
    if (pat_from_sig(TSEL) != pat_from_h[k])
        b[1] = '*';
    return 1;
}
/* the octave, or the song row while a song plays, its right end at HEAD_GRP_R */
static void head_group(void)
{
    char b[8];
    int32_t x, grp_r = HEAD_GRP_R + (int32_t)(UI_W - 240u);
    if (chain.running) {
        fmt_int(b, (int32_t)chain.row + 1);
#if FELUCCA_UNLEASHED
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), (int32_t)(chain.config.count ? chain.config.count : 1u));
#endif
        x = grp_r - (16 + 4 + text_w(&AF_M, b));
        x += cv_icon_mid(x, UI_HEAD_H / 2, 16, ICON_X_SONG, T_MID, T_BG);   /* SONG: the disc */
    } else {
        str_cpy(b, song.octave > 0 ? "+" : "", sizeof b);
        fmt_int(b + str_len(b), song.octave);
        x = grp_r - (text_w(&AF_S, "OCT") + 4 + text_w(&AF_M, b));
        GFX_HOOK_ALIGN(0, 0, 0, UI_HEAD_H, AL_V, "header text on its middle");
        x = cv_text(x, HEAD_SY, &AF_S, "OCT", T_MID);
    }
    GFX_HOOK_ALIGN(0, 0, 0, UI_HEAD_H, AL_V, "header text on its middle");
    cv_text(x + 4, HEAD_MY, &AF_M, b, T_THEME);
}
static void draw_head(void)
{
    static int16_t metro_x = -1;                       /* the metronome's ink as drawn (-1: hidden), its beat */
    static int8_t metro_beat;
    char b[16];
    head_geo_t g;
    int32_t beat = -1;                                 /* the metronome stands still (its swing removed in 1.1.5) */
    uint32_t rec = (song.rec >> song.sel) & 1u ? 2u : song.rec != 0u;   /* 2 the selected track armed, 1 another */
    char sl[3];
    int slot = head_slot(sl);
#if FELUCCA_UNLEASHED
    uint32_t v_act = 0u, vi, ti_hd;
    if (UI_HD) {
        for (ti_hd = 0u; ti_hd < NTRK; ti_hd++) {
            int is_own = ENGINES[eng_idx(trk[ti_hd].engine)]->ownenv;
            for (vi = 0u; vi < NVOICE; vi++) {
                const voice_t *vv = &trk[ti_hd].v[vi];
                if (vv->active && vv->stage != 4u && (vv->env_out > 0 || is_own))
                    v_act++;
            }
        }
#ifdef UL_GM_BUS_DEFINED
        v_act += ul_gm_bus_active_voices();
#endif
    }
#endif
    uint32_t sig = (uint32_t)song.playing * 3u + (uint32_t)song.paused * 17u + rec * 5u + (uint32_t)(song.octave + 8) * 11u + song.sel * 13131u +
                   (ui.msg_t ? str_hash(7u, ui.msg) : ui.layer * 7919u + (uint32_t)layer_locked() * 3u) + (uint32_t)song.g[G_BPM] * 101u + (ui.bpm_t != 0) * 31u +
                   (uint32_t)seq_counting() * 7u + (ui_prefs & PREF_BPM_LOCK) * 4099u +
                   (uint32_t)batt_shown() * 7777u + (chain.running ? (chain.row + 1u) * 104729u : 0u) +
                   (slot ? str_hash(11u, sl) : 0u) + (uint32_t)midi_lit(song.sel) * 15485863u
#if FELUCCA_UNLEASHED
                   + (uint32_t)part_off(song.sel) * 99991u + (uint32_t)UI_W * 65537u + play_src_sig() * 19997u
                   + (UI_HD ? ((uint32_t)song.g[G_SWING] * 3571u + (uint32_t)song.g[G_CLOCK] * 6151u +
                               (uint32_t)TSEL->p[P_ROOT] * 929u + (uint32_t)TSEL->p[P_SCALE] * 1297u +
                               (uint32_t)ui.home * 4099u + (uint32_t)ui.page * 7919u + v_act * 1999u
                               + ul_rt_notes_buf[ul_rt_notes_idx & 1u].sel_mask[1] * 131u
                               + ul_rt_notes_buf[ul_rt_notes_idx & 1u].sel_mask[2] * 179u
                               + ul_rt_notes_buf[ul_rt_notes_idx & 1u].flags * 293u) : 0u)
#endif
                   ;   /* (1.5.5) */
    int msg = ui.msg_t || ui.layer;
    int centre = !msg || ui.bpm_t || ui.layer == LAYER_GLO;   /* the BPM being changed: it stays, the message right */
    int32_t rx = HEAD_REC_X;
    if (song.g[G_BPM] != ui.roll_bpm) {
        char a[8];
        fmt_int(a, ui.roll_bpm);
        fmt_int(b, song.g[G_BPM]);
        roll_note(ROLL_BPM, a, b, ui.force);
        ui.roll_bpm = song.g[G_BPM];
    } else if (ui.force) {
        ui.roll[ROLL_BPM].from[0] = 0;
    }
    if (!centre)                                       /* (a message over the BPM: no roll there to finish; CLOCK's */
        ui.roll[ROLL_BPM].from[0] = 0;                 /* BPM knob turned while one shows) */
    fmt_int(b, song.g[G_BPM]);
    head_geo(&g, b);
    if (!ui.force && sig == ui.head_sig) {
        if (ui.roll[ROLL_BPM].from[0] && centre) {     /* rolling: the BPM's strip only */
            cv_begin((uint32_t)(g.sx1 - g.sx0), (uint32_t)UI_HEAD_H, T_BG);
            roll_text(ROLL_BPM, g.bx - g.sx0, HEAD_MY, b, ui.bpm_t ? T_ACCENT : T_THEME);
            cv_blit((uint32_t)g.sx0, Y_HEAD);
        }
        if (metro_x >= 0 && beat != metro_beat) {      /* a beat: the metronome's cell only (either way round) */
            int32_t cx = g.mx0 - (g.sx0 - g.mx1);
            metro_beat = (int8_t)beat;
            cv_begin((uint32_t)(g.sx0 - cx), (uint32_t)UI_HEAD_H, T_BG);
            head_metro(g.mx0 - cx, beat, T_BG);
            cv_blit((uint32_t)cx, Y_HEAD);
        }
        return;
    }
    ui.head_sig = sig;
    metro_x = -1;
    cv_begin(UI_W, (uint32_t)UI_HEAD_H, T_BG);
#if FELUCCA_UNLEASHED
    if (UI_HD) {
        uint16_t trk_c = part_off(song.sel) ? T_DIM : (midi_lit(song.sel) ? T_TEXT : T_TRK(song.sel));
        int32_t lx = 8;
        cv_icon_mid(lx, UI_HEAD_H / 2, 24, trk_icon(song.sel, 1), trk_c, T_BG);
        lx += 28;
        if (slot && (centre || !msg)) {
            char l[2] = {sl[0], 0};
            lx = cv_text(lx, HEAD_MY, &AF_M, l, sl[0] == '-' ? T_MID : T_THEME);
            if (sl[1])
                lx = cv_text(lx, HEAD_MY, &AF_M, "*", T_MID);
            lx += 4;
        }
        if (song.rec) {
            draw_rec_mark(lx, T_BG);
            lx += 18;
        }
        if (!msg) {
            uint32_t ps = play_src_active();
            const char *pnm = play_src_name(ps);
            uint16_t pc = song.playing ? T_ACCENT : song.paused ? T_WARN : (ui.play_src ? T_THEME : T_MID);
            int32_t pw = text_w(&AF_S, pnm) + 14;
            const char *mode_t = ui.home ? (home_tracks() ? "TRACKS" : "HOME") : cur_page()->title;
            int32_t room_left;
            cv_rrect(lx, 7, pw, 24, 5, T_SURF, T_BG);
            cv_text_on(lx + 7, 7 + CAP_IN(S, 24), &AF_S, pnm, pc, T_SURF);
            lx += pw + 8;
            room_left = 232 - lx;
            if (room_left > 16)
                cv_free_text(lx, HEAD_SY, &AF_S, mode_t, T_TEXT, T_BG, room_left);
        }
        if (centre) {
            char clk_s[8], swg_s[12], key_s[16];
            int32_t ib[4], lx_bpm = g.bx + g.b[2];
            int32_t clk_w, swg_w, key_w, bpm_pill_x, bpm_pill_w, cx_cur;
            uint32_t id = song.playing ? (chain.running ? ICON_X_SONG : ICON_X_PLAY) : seq_counting() ? ICON_X_PLAY : ICON_X_STOP;
            head_hd_strings(clk_s, swg_s, key_s);
            clk_w = text_w(&AF_S, clk_s) + 14;
            swg_w = text_w(&AF_S, swg_s) + 14;
            key_w = text_w(&AF_S, key_s) + 14;
            if (key_w > 96) key_w = 96;
            bpm_pill_x = g.gx0 - 9;
            bpm_pill_w = (g.gx1 - g.gx0) + 18;
            /* Clock badge on left of BPM */
            cv_rrect(bpm_pill_x - 6 - clk_w, 7, clk_w, 24, 5, song.g[G_CLOCK] ? T_ACCENT : T_SURF, T_BG);
            cv_text_in(bpm_pill_x - 6 - clk_w, 7 + CAP_IN(S, 24), clk_w, &AF_S, clk_s,
                       song.g[G_CLOCK] ? T_INK : T_MID, song.g[G_CLOCK] ? T_ACCENT : T_SURF);
            /* Play + Metro + BPM (+ Lock) */
            cv_rrect(bpm_pill_x, 5, bpm_pill_w, 28, 6, T_SURF, T_BG);
            if (song.paused) {
                int32_t px_p = g.px1 - 12, py_p = UI_HEAD_H / 2 - 5;
                cv_rect(px_p, py_p, 3, 11, T_WARN);
                cv_rect(px_p + 6, py_p, 3, 11, T_WARN);
            } else {
                icon_ink(16, id, ib);
                cv_icon_mid(g.px1 - ib[2], UI_HEAD_H / 2, 16, id,
                            song.playing ? T_THEME : seq_counting() ? T_ACCENT : T_MID, T_SURF);
            }
            head_metro(g.mx0, beat, T_SURF);
            metro_x = (int16_t)g.mx0;
            metro_beat = (int8_t)beat;
            roll_text(ROLL_BPM, g.bx, HEAD_MY, b, ui.bpm_t ? T_ACCENT : T_THEME);
            if (ui_prefs & PREF_BPM_LOCK) {
                icon_ink(16, ICON_X_LOCK, ib);
                cv_icon_mid(lx_bpm + HEAD_GAP - ib[0], UI_HEAD_H / 2, 16, ICON_X_LOCK, T_MID, T_SURF);
            }
            if (msg) {
                int32_t mx = bpm_pill_x + bpm_pill_w + 12;
                if (mx < 490) mx = 490;
                head_msg(mx, (int32_t)UI_W - 8 - mx);
            } else {
                cx_cur = bpm_pill_x + bpm_pill_w + 6;
                cv_rrect(cx_cur, 7, swg_w, 24, 5, T_SURF, T_BG);
                cv_text_in(cx_cur, 7 + CAP_IN(S, 24), swg_w, &AF_S, swg_s,
                           song.g[G_SWING] != 50 ? T_THEME : T_MID, T_SURF);
                cx_cur += swg_w + 6;
                cv_rrect(cx_cur, 7, key_w, 24, 5, T_SURF, T_BG);
                cv_free_text(cx_cur + 7, 7 + CAP_IN(S, 24), &AF_S, key_s, T_TEXT, T_SURF, key_w - 14);
            }
        } else {
            head_msg(-1, (int32_t)UI_W - 220);
        }
        if (!(msg && centre)) {
            int32_t rx_p = (int32_t)UI_W - 32;
            char vp[12], tp[16], pp[12];
            int32_t vw, tw, pw;
            draw_battery((int32_t)UI_W - 30);
            if (!msg) {
                /* Page pill */
                if (ui.home) {
                    str_cpy(pp, home_tracks() ? "TRKS" : "HOME", sizeof pp);
                } else {
                    str_cpy(pp, "P", sizeof pp);
                    fmt_int(pp + 1, (int32_t)(ui.page + 1u));
                }
                pw = text_w(&AF_S, pp) + 14;
                rx_p -= pw + 6;
                cv_rrect(rx_p, 7, pw, 24, 5, T_SURF, T_BG);
                cv_text_in(rx_p, 7 + CAP_IN(S, 24), pw, &AF_S, pp, T_THEME, T_SURF);
                /* Track / Octave or Song pill */
                if (chain.running) {
                    str_cpy(tp, "S", sizeof tp);
                    fmt_int(tp + 1, (int32_t)chain.row + 1);
                    str_cpy(tp + str_len(tp), "/", sizeof tp - str_len(tp));
                    fmt_int(tp + str_len(tp), (int32_t)(chain.config.count ? chain.config.count : 1u));
                } else {
                    tp[0] = 'T';
                    tp[1] = (char)('1' + (song.sel % NTRK));
                    str_cpy(tp + 2, song.octave ? " O" : "  ", sizeof tp - 2);
                    if (song.octave) {
                        if (song.octave > 0) str_cpy(tp + str_len(tp), "+", 2);
                        fmt_int(tp + str_len(tp), song.octave);
                    } else {
                        str_cpy(tp + 2, "/8", 4);
                    }
                }
                tw = text_w(&AF_S, tp) + 14;
                rx_p -= tw + 6;
                cv_rrect(rx_p, 7, tw, 24, 5, T_SURF, T_BG);
                cv_text_in(rx_p, 7 + CAP_IN(S, 24), tw, &AF_S, tp, T_TRK(song.sel), T_SURF);
                /* Voices pill with active voice mode tag [M]/[P]/[U] */
                {
                    int32_t vm = TSEL->p[P_VOICE];
                    const char *vm_s = (vm == V_UNISON) ? " [U]" : (vm ? " [M]" : " [P]");
                    fmt_int(vp, (int32_t)v_act);
                    str_cpy(vp + str_len(vp), "/32v", sizeof vp - str_len(vp));
                    str_cpy(vp + str_len(vp), vm_s, sizeof vp - str_len(vp));
                    vw = text_w(&AF_S, vp) + 14;
                    rx_p -= vw + 6;
                    cv_rrect(rx_p, 7, vw, 24, 5, T_SURF, T_BG);
                    cv_text_in(rx_p, 7 + CAP_IN(S, 24), vw, &AF_S, vp, v_act ? T_ACCENT : T_MID, T_SURF);
                }
                /* v5.27: Compact active chord/note + HOLD indicator pill left of voices pill */
                {
                    uint32_t rn[UL_RT_NOTES_WORDS];
                    static const char *const NN[12] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
                    char np_b[28];
                    uint32_t n_found = 0u, mn;
                    ul_rt_notes_read_u32(rn);
                    np_b[0] = 0;
                    if (rn[8] & 0x3FFu) {
                        str_cpy(np_b, "HOLD", sizeof np_b);
                    }
                    for (mn = 0u; mn < 128u && n_found < 3u; mn++) {
                        if (rn[4u + (mn >> 5)] & (1u << (mn & 31u))) {
                            if (np_b[0]) str_cpy(np_b + str_len(np_b), " ", sizeof np_b - str_len(np_b));
                            str_cpy(np_b + str_len(np_b), NN[mn % 12u], sizeof np_b - str_len(np_b));
                            fmt_int(np_b + str_len(np_b), (int32_t)(mn / 12u) - 1);
                            n_found++;
                        }
                    }
                    if (np_b[0]) {
                        int32_t nw = text_w(&AF_S, np_b) + 12;
                        if (rx_p - nw - 6 > 120) {
                            rx_p -= nw + 6;
                            cv_rrect(rx_p, 7, nw, 24, 5, (rn[8] & 0x3FFu) ? T_ACCENT : T_SURF, T_BG);
                            cv_text_in(rx_p, 7 + CAP_IN(S, 24), nw, &AF_S, np_b, (rn[8] & 0x3FFu) ? T_BG : T_TEXT, (rn[8] & 0x3FFu) ? T_ACCENT : T_SURF);
                        }
                    }
                }
            }
        }
        cv_blit(0, Y_HEAD);
        return;
    }
#endif
    cv_icon_mid(HEAD_TRK_X, UI_HEAD_H / 2, 16, trk_icon(song.sel, 1),
#if FELUCCA_UNLEASHED
                part_off(song.sel) ? T_DIM :
#endif
                midi_lit(song.sel) ? T_TEXT : T_TRK(song.sel), T_BG);   /* (1.5.5:
                                                       * a MIDI IN note into it, #208: lit) */
    if (slot && (centre || !msg)) {                    /* the slot letter (not under a message centred: its room) */
        char l[2] = {sl[0], 0};
        GFX_HOOK_ALIGN(0, 0, 0, UI_HEAD_H, AL_V, "header text on its middle");
        rx = cv_text(HEAD_SLOT_X, HEAD_MY, &AF_M, l, sl[0] == '-' ? T_MID : T_THEME);
        if (sl[1])                                     /* edited since: the mark, up by the letter's top */
            rx = cv_text(rx, HEAD_MY, &AF_M, "*", T_MID);
        rx += 1;                                       /* (the REC mark's cell after it, its ink 3 px on) */
    }
    draw_rec_mark(rx, T_BG);
    if (centre) {
        int32_t ib[4], lx = g.bx + g.b[2];             /* lx: the right end of the BPM (and its lock) */
        uint32_t id = song.playing ? (chain.running ? ICON_X_SONG : ICON_X_PLAY) : seq_counting() ? ICON_X_PLAY : ICON_X_STOP;
        icon_ink(16, id, ib);                          /* the play state: the song's disc, play (counting in: the
                                                        * accent's, about to play), stop */
        cv_icon_mid(g.px1 - ib[2], UI_HEAD_H / 2, 16, id, /* (right-aligned in its slot) */
                    song.playing ? T_THEME : seq_counting() ? T_ACCENT : T_MID, T_BG);
        head_metro(g.mx0, beat, T_BG);
        metro_x = (int16_t)g.mx0;
        metro_beat = (int8_t)beat;
        if (!ui.roll[ROLL_BPM].from[0])
            GFX_HOOK_ALIGN(0, 0, 0, UI_HEAD_H, AL_V, "header text on its middle");
        roll_text(ROLL_BPM, g.bx, HEAD_MY, b, ui.bpm_t ? T_ACCENT : T_THEME);
        if (ui_prefs & PREF_BPM_LOCK) {                /* BPM LOCK ON (#58): the lock right of the BPM */
            icon_ink(16, ICON_X_LOCK, ib);
            cv_icon_mid(lx + HEAD_GAP - ib[0], UI_HEAD_H / 2, 16, ICON_X_LOCK, T_MID, T_BG);
            lx += HEAD_GAP + ib[2] - ib[0];
        }
        if (msg) {                                     /* right of the BPM, over the right slot */
            int32_t x = lx + 9 > (int32_t)UI_W - 98 ? lx + 9 : (int32_t)UI_W - 98;
            head_msg(x, (int32_t)UI_W - 4 - x);
        }
    } else {
        head_msg(-1, (int32_t)UI_W - 74);
    }
#if FELUCCA_UNLEASHED
    if (!msg) {
        uint32_t ps = play_src_active();
        const char *pnm = play_src_name(ps);
        uint16_t pc = song.playing ? T_ACCENT : (ui.play_src ? T_THEME : T_MID);
        int32_t pw = text_w(&AF_S, pnm) + 8;
        cv_rrect(58, 4, pw, 16, 3, T_SURF, T_BG);
        cv_text_on(62, HEAD_SY, &AF_S, pnm, pc, T_SURF);
    }
#endif
    if (!msg && (chain.running || song.octave))
        head_group();
    if (!(msg && centre))
        draw_battery(HEAD_BAT_X + (int32_t)(UI_W - 240u));
    cv_blit(0, Y_HEAD);
}
/* LINE: 1 px dividers in the BG gaps between the strips, not around them: under the header, above and
 * below the panel, and between the four columns over rows y .. y + h (the cards; the mixer's strips too) */
#define RULE_X0 CARD_X(0)
#define RULE_W (CARD_X(3) + CARD_W - CARD_X(0))
static void lcd_rule(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    lcd_fill(x, y, w, h, T_RULE);
    GFX_HOOK_RULE(x, y, w, h);
}
/* The gaps are filled around the rules, never over them (#181: a rule filled BG, then drawn again, flashed on every
 * redraw). Rows y0 .. y1 - 1 across the screen; LINE: the rule on its middle row */
static void gap_rows(uint32_t y0, uint32_t y1)
{
    uint32_t w = UI_W, r = (y0 + y1) / 2u;
    if (!ux.style) {
        lcd_fill(0, y0, w, y1 - y0, T_BG);
        return;
    }
    lcd_fill(0, y0, w, r - y0, T_BG);
    lcd_fill(0, r, RULE_X0, 1, T_BG);
    lcd_rule(RULE_X0, r, w > 240u ? w - RULE_X0 * 2u : RULE_W, 1);
    lcd_fill(RULE_X0 + (w > 240u ? w - RULE_X0 * 2u : RULE_W), r,
             w - RULE_X0 - (w > 240u ? w - RULE_X0 * 2u : RULE_W), 1, T_BG);
    lcd_fill(0, r + 1u, w, y1 - r - 1u, T_BG);
}
/* the BG beside the four columns (the cards; MIXER's strips) over rows y .. y + h - 1 starting at x0; LINE: the dividers */
static void draw_gaps_at(uint32_t x0, uint32_t y, uint32_t h)
{
    uint32_t i;
#if FELUCCA_UNLEASHED
    if (UI_HD) {
        uint32_t lpad = (x0 == 0u) ? 8u : 6u;
        uint32_t blk_w = (x0 == 0u) ? (UI_W / 2u - 1u) : (UI_W - x0);
        lcd_fill(x0, y, lpad, h, T_BG);
        for (i = 0; i < 4u; i++) {
            uint32_t x = x0 + lpad + i * 98u + 92u;
            uint32_t end = (i < 3u) ? (x0 + lpad + (i + 1u) * 98u) : (x0 + blk_w);
            uint32_t w = end > x ? end - x : 0u;
            if (ux.style && i < 3u && w > 0u) {
                lcd_rule(x, y, 1u, h);
                if (w > 1u) lcd_fill(x + 1u, y, w - 1u, h, T_BG);
            } else if (w > 0u) {
                lcd_fill(x, y, w, h, T_BG);
            }
        }
        return;
    }
#endif
    lcd_fill(x0, y, (uint32_t)CARD_X(0), h, T_BG);
    for (i = 0; i < 4u; i++) {                          /* right of each column */
        uint32_t x = x0 + (uint32_t)(CARD_X(i) + CARD_W);
        uint32_t w = i < 3u ? (uint32_t)CARD_X(i + 1u) - (uint32_t)(CARD_X(i) + CARD_W) : 240u - (uint32_t)(CARD_X(i) + CARD_W);
        if (ux.style && i < 3u) {
            lcd_rule(x, y, 1, h);
            lcd_fill(x + 1u, y, w - 1u, h, T_BG);
        } else {
            lcd_fill(x, y, w, h, T_BG);
        }
    }
}
static void draw_gaps(uint32_t y, uint32_t h)
{
    draw_gaps_at(0u, y, h);
}
/* full redraw: the strips (header, cards, panel, footer) cover the rest; only the BG between them is filled */
static void draw_frame(void)
{
    uint32_t cy = ul_lay.card_y ? ul_lay.card_y : Y_LABEL, ch = card_h();
    uint32_t c2h = ul_lay.card2_h, gy = graph_y(), gh = graph_h();
#if FELUCCA_UNLEASHED
    if (ul_view_wide()) {
        uint32_t fy = UI_FOOT_Y, hh = (uint32_t)UI_HEAD_H, rx0 = UI_HD ? 8u : (uint32_t)RULE_X0;
        lcd_fill(0, hh, UI_W, fy - hh, T_BG);
        if (ux.style) {
            lcd_rule(rx0, (hh + cy) / 2u, UI_W - rx0 * 2u, 1);
            if (gy > cy + ch + 2u)
                lcd_rule(rx0, (cy + ch + gy) / 2u, UI_W - rx0 * 2u, 1);
            if (fy > gy + gh + 1u)
                lcd_rule(rx0, (gy + gh + fy) / 2u, UI_W - rx0 * 2u, 1);
        }
        draw_gaps_at(ul_lay.card_x, cy, ch);
        if (c2h)
            draw_gaps_at(ul_lay.card2_x, ul_lay.card2_y, c2h);
        if (ui.layer != LAYER_EDIT) {
            uint32_t div_h = (ul_view_full_panel_graph() && gy > hh + 4u)
                             ? (gy - hh - 4u) : (fy - hh - 4u);
            lcd_fill(UI_W / 2u - 1u, hh + 2u, 1, div_h, ux.style ? T_RULE : T_LINE);
        }
        return;
    }
#endif
    gap_rows(H_HEAD, cy);
    if (c2h) {
        gap_rows(cy + ch, ul_lay.card2_y);
        gap_rows(ul_lay.card2_y + c2h, gy);
        draw_gaps(ul_lay.card2_y, c2h);
    } else {
        gap_rows(cy + ch, gy);
    }
    gap_rows(gy + gh, UI_FOOT_Y);
    draw_gaps(cy, ch);
}

#ifndef CARD_HOOK
#define CARD_HOOK(v, u) ((void)0)                       /* host: a card value set in S (M too wide with its unit) */
#endif
/* MOTION on the cards (#63: values that move on their own): the selected track's motion-driven parameters
 * (motion.c motion_mask: PLAY ON and an event for the id), once per draw_columns; card_mot_next is set just
 * before a draw_column of a track parameter (card_mot_of) and taken by it; card_mot: the cards drawn with it. */
static uint32_t card_mot_mask[(P_COUNT + 31u) / 32u];
static uint8_t card_mot_next;
static uint16_t card_mot;
static void card_mot_of(const int16_t *vp)
{
    uintptr_t id = ((uintptr_t)vp - (uintptr_t)TSEL->p) / sizeof *vp;   /* (not the track's: huge) */
    card_mot_next = (uint8_t)(id < P_COUNT && ((card_mot_mask[id / 32u] >> (id % 32u)) & 1u));
}

/* #251, MENU > LARGE: a tall card sets its value in one face over everything its knob can show (L where every value
 * fits L, else M, else S), so turning it never changes the value's size. card_span (what the knob shows: fn's text
 * of each value lo..hi) is set just before a draw_column (card_span_of / card_span_by) and taken by it; none: the
 * value's own face. The face is worked out when what the card is of changes (span_face's key), not every frame. */
typedef struct card_span {
    void (*fn)(const struct card_span *sp, int32_t v, char *val);   /* value v as the card shows it (val: 16) */
    const void *p;                                       /* fn's: a param_desc_t, a name list .. */
    int32_t lo, hi, ctx;
} card_span_t;
static card_span_t card_span;
static void span_param(const card_span_t *sp, int32_t v, char *val)
{
    const char *u;
    uint8_t named = fmt_named;                           /* (param_format sets it: the card's own, kept) */
    param_format((const param_desc_t *)sp->p, v, val, &u);
    fmt_named = named;
}
static void span_names(const card_span_t *sp, int32_t v, char *val)
{
    str_cpy(val, ((const char *const *)sp->p)[v], 16);
}
static void span_mod_dst(const card_span_t *sp, int32_t v, char *val)   /* MOD's DST: the track's (its engine's) names */
{
    str_cpy(val, mod_dst_name((const track_t *)sp->p, v), 16);
}
static void span_fop(const card_span_t *sp, int32_t v, char *val)       /* FM6's operator pages: card ctx's byte = v */
{
    const char *l, *u;
    int32_t r;
    uint32_t ic;
    (void)fop_card_at((uint32_t)sp->ctx, v, &l, val, &u, &r, &ic);
}
static void card_span_by(void (*fn)(const card_span_t *, int32_t, char *), const void *p, int32_t lo, int32_t hi, int32_t ctx)
{
    card_span.fn = fn;
    card_span.p = p;
    card_span.lo = lo;
    card_span.hi = hi;
    card_span.ctx = ctx;
}
static void card_span_of(const param_desc_t *d)          /* a parameter: its whole range */
{
    card_span_by(span_param, d, d->min, d->max, (int32_t)d->fmt);
}
/* the face of a tall card's value s (0 L, 1 M, 2 S): L where the sparse L face has its glyphs and it fits with 3 px
 * either side, M where it fits with 2 (52 px: "THUMB"), else S (cut by cv_text_fit when even S is too wide) */
static uint32_t tall_face(const char *s)
{
    return large_face_has(s) && ink_w(&AF_L, s) <= COL_W - 6 ? 0u : ink_w(&AF_M, s) <= COL_W - 4 ? 1u : 2u;
}
static uint32_t span_face(uint32_t c, const card_span_t *sp, const char *label)
{
    static uint32_t key[4], face[4] = {3u, 3u, 3u, 3u};   /* (3: none yet) */
    uint32_t k = str_hash((uint32_t)(uintptr_t)sp->fn * 31u + (uint32_t)(uintptr_t)sp->p * 7u + (uint32_t)sp->lo * 131u +
                          (uint32_t)sp->hi * 8191u + (uint32_t)sp->ctx * 524287u + song.sel + TSEL->eng_req * 4u, label);
    int32_t v;
    char t[16];
    c &= 3u;
    if (k == key[c] && face[c] <= 2u)
        return face[c];
    key[c] = k;
    face[c] = 0;
    for (v = sp->lo; v <= sp->hi && face[c] < 2u; v++) {   /* (a few hundred values at most, once) */
        uint32_t f;
        sp->fn(sp, v, t);
        if ((f = tall_face(t)) > face[c])
            face[c] = f;
    }
    return face[c];
}

/* MENU > LARGE, a tall card (ui.c LK_TALL; 57 x LG_CARD_H): which knob it is (a "K1" pill in M, the keycap's colours,
 * the accent while it turns, DIM when the knob does nothing here) and the icon at the right of it; the label in M
 * centred (S when M is too wide); the value centred in L, its figures twice the height of M (M, then S, when L is too
 * wide or the sparse L face lacks a glyph: gen_aa_font.py L_CHARS; #251: for any value the knob shows, sp: one face
 * for all of them, span_face); the unit (S) centred under it; the gauge. The value snaps (no rolling digits). MONO,
 * the knob just turned: the label inverted as on the small cards. */
#ifndef LARGE_HOOK
#define LARGE_HOOK(s, why) ((void)0)                    /* host: a tall card's value and its face (0 L, 1 M: a glyph not
                                                         * in L, 2 M: L too wide, 3 S) */
#endif
#define LG_MY 4                                         /* the K pill: rows 4..21 */
#define LG_MH 18
#define LG_LY 24                                        /* the label's line: M capitals rows 28..38 */
#define LG_VB 49                                        /* the value's band: L capitals rows 49..69 */
#define LG_UY 73                                        /* the unit's line (S capitals rows 76..84) */
#define LG_GY 92                                        /* the gauge, 3 px */
static void draw_column_tall(uint32_t c, const char *label, const char *val, const char *unit, uint16_t vc, int32_t ratio,
                             uint32_t icon, int hot, int mot, int32_t kid, const card_span_t *sp)
{
    uint16_t lc = hot ? T_ACCENT : mot ? T_THEME : T_MID;
    const aafont_t *lf = &AF_M, *vf = &AF_L;
    int32_t ly = LG_LY, vy, lw = 0, mw;
    char k[3] = {'K', (char)('1' + c), 0};
    uint32_t ic = mot ? ICON_X_MOTION : icon, isz = 16u;
    cv_begin(COL_W, LG_CARD_H, T_BG);
    cv_rrect(0, 0, COL_W, LG_CARD_H, 4, T_SURF, T_BG);
    {   /* the knob: "K1" .. "K4" on a pill */
        uint16_t fill = hot ? T_ACCENT : label[0] || val[0] ? T_KEY : T_DIM;
        mw = ink_w(&AF_M, k) + 10;
        cv_rrect(5, LG_MY, mw, LG_MH, 5, fill, T_SURF);
        GFX_HOOK_ALIGN(5, LG_MY, 5 + mw, LG_MY + LG_MH, AL_HV, "large card knob pill");
        cv_text_in(5, LG_MY + CAP_IN(M, LG_MH), mw, &AF_M, k, T_INK, fill);
    }
    if (!label[0] && !val[0]) {                         /* a knob that does nothing on this page */
        cv_blit((uint32_t)CARD_X(c), Y_LABEL);
        return;
    }
    if (FELUCCA_ICONS && ic != ICON_NONE && label[0] && (ic - ICON_TRK < NTRK || icon_cell(&isz, ic) >= 0)) {
        GFX_HOOK_ALIGN(0, LG_MY, 0, LG_MY + LG_MH, AL_V, "large card icon on its pill's line");
        cv_icon_in(COL_W - 5 - 16, LG_MY, 16, LG_MH, 16, ic, mot ? (hot ? T_ACCENT : T_THEME) : lc, T_SURF);
    }
    if (label[0]) {
        if ((lw = ink_w(lf, label)) > COL_W - 6) {      /* M too wide: S, on the same capitals' middle */
            lf = &AF_S;
            ly = LG_LY + AF_M_CAP_Y + HALF_UP(AF_M_CAP_H - AF_S_CAP_H) - AF_S_CAP_Y;
            lw = ink_w(lf, label);
        }
        if (hot && T_ACCENT == T_MID) {                 /* MONO: the label inverted, the chip 2 px round its ink */
            int32_t cy = ly + (lf == &AF_M ? AF_M_CAP_Y : AF_S_CAP_Y), chh = lf == &AF_M ? AF_M_CAP_H : AF_S_CAP_H;
            int32_t x0 = HALF_UP(COL_W - lw) - 2;
            cv_rrect(x0, cy - 3, lw + 4, chh + 6, 3, T_ACCENT, T_SURF);
            GFX_HOOK_ALIGN(x0, cy - 3, x0 + lw + 4, cy + chh + 3, AL_HV, "large card label chip (MONO hot)");
            cv_text_in(0, ly, COL_W, lf, label, T_INK, T_ACCENT);
        } else {
            GFX_HOOK_ALIGN(0, 0, COL_W, 0, AL_H, "large card label centred");
            cv_text_in(0, ly, COL_W, lf, label, lc, T_SURF);
        }
    }
    if (kid >= 0) {                                     /* "[OCT+]": the keycap, centred */
        GFX_HOOK_ALIGN(0, LG_VB, COL_W, LG_VB + AF_L_CAP_H, AL_HV, "large card keycap centred");
        cv_keycap(HALF_UP(COL_W - kc_w((uint32_t)kid)), LG_VB + HALF_UP(AF_L_CAP_H - KC_H), (uint32_t)kid,
                  vc == T_ACCENT || vc == T_DIM ? vc : T_KEY, T_INK, T_SURF);
    } else if (val[0]) {
        uint32_t f = tall_face(val), fs = sp->fn ? span_face(c, sp, label) : 0u;
        int why;
        if (fs > f)
            f = fs;                                     /* (the value's own where it needs a smaller one) */
        vf = f == 0u ? &AF_L : f == 1u ? &AF_M : &AF_S;
        why = f == 2u ? 3 : f == 1u ? (!large_face_has(val) ? 1 : 2) : 0;
        LARGE_HOOK(val, why);
        vy = vf == &AF_L ? LG_VB - AF_L_CAP_Y : vf == &AF_M ? LG_VB + HALF_UP(AF_L_CAP_H - AF_M_CAP_H) - AF_M_CAP_Y
                                                          : LG_VB + HALF_UP(AF_L_CAP_H - AF_S_CAP_H) - AF_S_CAP_Y;
        if (vf == &AF_S && ink_w(vf, val) > COL_W - 4) {   /* (a value always fits: the lint reports one cut) */
            cv_text_fit(2, vy, vf, val, vc, T_SURF, COL_W - 4);
        } else {
            GFX_HOOK_ALIGN(0, LG_VB, COL_W, LG_VB + AF_L_CAP_H, AL_HV, "large card value centred");
            cv_text_in(0, vy, COL_W, vf, val, vc, T_SURF);
        }
    }
    if (unit[0]) {
        GFX_HOOK_ALIGN(0, 0, COL_W, 0, AL_H, "large card unit centred");
        cv_text_in(0, LG_UY, COL_W, &AF_S, unit, T_MID, T_SURF);
    }
    if (ratio >= 0) {
        int32_t gw = COL_W - 10, fx = ratio * gw / 1000;
        cv_rrect(5, LG_GY, gw, 3, 1, ux.style ? T_LINE : T_BG, T_SURF);
        cv_rrect(5, LG_GY, fx < 3 ? 3 : fx, 3, 1, hot ? T_ACCENT : vc == T_DIM ? T_DIM : T_THEME, T_BG);
    }
    cv_blit((uint32_t)CARD_X(c), Y_LABEL);
}

/* one card = one knob: [icon] LABEL / value unit / gauge on a SURF card, redrawn only when it changed.
 * The value is M, or S when M is too wide (engine names, long ENUMs); the unit S after it. The gauge is
 * a 3 px rounded bar: BG track, THEME fill. The knob just turned (hot): icon, label, value and gauge in
 * the accent. ratio: 0..1000 for the gauge, -1 = no gauge. icon: ICON_* (icons.c), ICON_AUTO = by label;
 * a label too long to share the card with its icon goes without it. A parameter MOTION drives (card_mot_next):
 * the motion icon in place of its own, in the theme colour; a long label moves it left, up to the card's edge;
 * a label with no room for it at all (or FELUCCA_ICONS=0): the label in the theme colour.
 * vc: the value's colour (T_THEME, T_DIM inactive, T_ACCENT the knob just turned) */
#if FELUCCA_UNLEASHED
/* Workstation 8-slot telemetry mirror updated during ui_draw() (zero audio DSP overhead). */
#ifndef UL_WS_TELEM_DEFINED
#define UL_WS_TELEM_DEFINED 1
typedef struct {
    char lbl[7];
    uint8_t val7;
} ul_ws_telem_slot_t;

typedef struct {
    ul_ws_telem_slot_t slot[8];
    uint32_t hash;
    uint8_t dirty;
} ul_ws_telem_t;

static ul_ws_telem_t ul_ws_telem;
#endif
static uint8_t ul_ws_row2_drawn;

static void ul_ws_telem_record(uint32_t idx, const char *label, int32_t ratio)
{
    char buf[7];
    uint32_t i;
    uint8_t v7;
    if (idx >= 8u)
        return;
    if (idx >= 4u)
        ul_ws_row2_drawn = 1u;
    for (i = 0; i < 6u && label && label[i]; i++) {
        uint8_t ch = (uint8_t)label[i];
        buf[i] = (ch >= 0x20u && ch <= 0x7Eu) ? (char)ch : ' ';
    }
    buf[i] = 0;
    v7 = (ratio <= 0) ? 0u : (uint8_t)clamp((ratio * 127 + 500) / 1000, 0, 127);
    if (ul_ws_telem.slot[idx].val7 != v7 || !str_eq(ul_ws_telem.slot[idx].lbl, buf)) {
        str_cpy(ul_ws_telem.slot[idx].lbl, buf, 7);
        ul_ws_telem.slot[idx].val7 = v7;
        ul_ws_telem.dirty = 1u;
    }
}

static void ul_ws_telem_clear_row2(void)
{
    uint32_t idx;
    for (idx = 4u; idx < 8u; idx++) {
        if (ul_ws_telem.slot[idx].lbl[0] || ul_ws_telem.slot[idx].val7) {
            ul_ws_telem.slot[idx].lbl[0] = 0;
            ul_ws_telem.slot[idx].val7 = 0u;
            ul_ws_telem.dirty = 1u;
        }
    }
}

#define UL_WS_TELEM_HASH_DEFINED 1
static uint32_t ul_ws_telem_state_hash(void)
{
    uint32_t ti = song.sel % NTRK;
    uint32_t h = 2166136261u;
    h = (h ^ (uint32_t)ui.home) * 16777619u;
    h = (h ^ (uint32_t)ui.page) * 16777619u;
    h = (h ^ (uint32_t)ui.layer) * 16777619u;
    h = (h ^ (uint32_t)ul_lay.comp_page) * 16777619u;
    h = (h ^ ti) * 16777619u;
    h = (h ^ (uint32_t)trk[ti].eng_req) * 16777619u;
    h = (h ^ (trk[ti].p[P_AHOLD] ? 1u : 0u)) * 16777619u;
    return h;
}

/* True when the currently displayed page edits TSEL and TSEL is PART OFF (dim cards, keep visible). */
static int page_track_locked(void)
{
    if (!part_off(song.sel))
        return 0;
    if (ui.home) {
        int is_lv = 0;
        track_t *ht = TSEL;
        (void)ul_home_slot_param(col_dest_base, &ht, &is_lv);
        return !is_lv;
    }
    return cur_page()->scope != SC_GLOBAL;
}
#endif
static void draw_column_ex(uint32_t cache_idx, uint32_t c, uint32_t cy_box, uint32_t ch_box,
                           const char *label, const char *val, const char *unit, uint16_t vc,
                           int32_t ratio, uint32_t icon)
{
    char key[48];
    int hot = (int)(cache_idx == ui.hot_col && ui.hot_t), named = fmt_named, mot = card_mot_next && label[0], strip, snap;
    uint32_t kind = large_kind();                       /* MENU > LARGE: tall (draw_column_tall), or the label in M */
    uint8_t sig;
    uint16_t lc = hot ? T_ACCENT : T_MID;
    int32_t compact = (int32_t)(ch_box < (UI_HD ? 74u : (uint32_t)COL_H));
    int32_t cw = UI_HD ? 92 : COL_W, xpad = UI_HD ? 7 : 5;
    int32_t roll_y = UI_HD ? 28 : ROLL_Y, roll_h = UI_HD ? 27 : ROLL_H;
#if FELUCCA_UNLEASHED
    if (!ui.layer && page_track_locked()) {
        vc = T_DIM;
        hot = 0;
        lc = T_DIM;
    }
#endif
    int32_t x, lx = xpad, uw, room = cw - (UI_HD ? 14 : 8);
    const aafont_t *vf = &AF_M;
    uint32_t n, kn;
    int32_t kid = kc_tag(val, &kn);
    card_span_t sp = card_span;                         /* (#251: what the knob shows, this card only) */
    card_span.fn = 0;
    fmt_named = 0;                                      /* (params.c: a name, for this card only) */
    card_mot_next = 0;                                  /* (the same: MOTION, this card only) */
    card_mot = (uint16_t)((card_mot & ~(1u << cache_idx)) | ((uint32_t)mot << cache_idx));
    if (str_eq(unit, label))
        unit = "";                                      /* "BPM 124 BPM", "USB OFF USB": the label says it */
    if (icon == ICON_AUTO)
        icon = icon_for_label(label);
    str_cpy(key, label, 12);                            /* cache key: texts + colour + gauge */
    str_cpy(key + str_len(key), "|", 2);
    str_cpy(key + str_len(key), val, 14);
    str_cpy(key + str_len(key), "|", 2);
    str_cpy(key + str_len(key), unit, 8);
    n = str_len(key);
    /* every RGB565 bit: status colours can change with identical text */
    key[n] = (char)('A' + (vc & 15u));
    key[n + 1] = (char)('A' + ((vc >> 4) & 15u));
    key[n + 2] = (char)('A' + ((vc >> 8) & 15u));
    key[n + 3] = (char)('A' + (vc >> 12));
    key[n + 4] = (char)(' ' + (ratio < 0 ? 0 : 1 + ratio * (cw - (UI_HD ? 14 : 10)) / 1000));
    key[n + 5] = (char)(icon == ICON_NONE ? '~' : '!' + icon % 90u);
    key[n + 6] = (char)('0' + hot + 2 * mot + 4 * (int)kind + (compact ? 16 : 0));
    key[n + 7] = (char)('A' + (ch_box & 15u));
    key[n + 8] = 0;
    uw = unit[0] ? text_w(&AF_S, unit) + 3 : 0;
    if (text_w(vf, val) + uw > room) {
        vf = &AF_S;
        CARD_HOOK(val, unit);                           /* (host: the values set in S) */
    }
    sig = (uint8_t)str_hash(str_hash(song.sel + TSEL->eng_req * 4u + ux.gen * 64u, label), unit);
    snap = ui.force || sig != ui.roll[cache_idx].sig;   /* what the value is of: label, unit, track, engine, palette */
    if (kind == LK_TALL || compact)
        ui.roll[cache_idx].from[0] = 0;                 /* (a tall/compact card: no rolling digits) */
    strip = !snap && str_eq(key, ui.col[cache_idx]);
#if FELUCCA_UNLEASHED
    ul_ws_telem_record(cache_idx, label, ratio);
#endif
    if (strip && !ui.roll[cache_idx].from[0])
        return;
    if (strip) {                                        /* rolling: the value strip only */
        cv_begin((uint32_t)cw, (uint32_t)roll_h, T_SURF);
        cv_oy = -roll_y;
    } else {
        char ov[16];                                    /* the value drawn before (in the cache key) */
        const char *k = ui.col[cache_idx];
        uint32_t i = 0;
        while (*k && *k != '|')
            k++;
        while (*k && k[1] && k[1] != '|' && i + 1u < sizeof ov)
            ov[i++] = *++k;
        ov[i] = 0;
        ui.roll[cache_idx].sig = sig;
        if (!str_eq(ov, val))
            roll_note(cache_idx, ov, val, snap || named || vf != &AF_M || kid >= 0 || kind == LK_TALL || compact);
        else if (snap)
            ui.roll[cache_idx].from[0] = 0;
        str_cpy(ui.col[cache_idx], key, sizeof ui.col[cache_idx]);
        if (kind == LK_TALL) {
            draw_column_tall(c, label, val, unit, vc, ratio, icon, hot, mot, kid, &sp);
            return;
        }
        cv_begin((uint32_t)cw, ch_box, T_BG);
        cv_rrect(0, 0, cw, (int32_t)ch_box, UI_HD ? 6 : 4, T_SURF, T_BG);
    }
    if (label[0] || val[0]) {
        int32_t vy_m = UI_HD ? 28 : (compact ? 13 : 17);
        int32_t vy_s = UI_HD ? 32 : (compact ? 15 : 20);
        int32_t gy = UI_HD ? (int32_t)ch_box - 11 : (compact ? (int32_t)ch_box - 5 : 38);
        int32_t gh = UI_HD ? 5 : 3;
        if (!strip && label[0]) {
            /* MENU > LARGE on a list / graph page or a layer (LK_LABEL): the label in M where it fits the card */
            const aafont_t *lf = (!compact && kind == LK_LABEL && xpad + text_w(&AF_M, label) <= cw - 2) ? &AF_M : &AF_S;
            int32_t lw = text_w(lf, label), ix = xpad, ly = UI_HD ? 6 : (compact ? 2 : (lf == &AF_M ? 1 : 3));
            int32_t cy = ly + (lf == &AF_M ? AF_M_CAP_Y : AF_S_CAP_Y), chh = lf == &AF_M ? AF_M_CAP_H : AF_S_CAP_H;
            uint32_t ic = mot ? ICON_X_MOTION : icon;
            if (mot && ix + ICON_CELL + ICON_GAP + lw > cw - 2)
                ix = cw - 2 - lw - ICON_GAP - ICON_CELL;   /* a long label: MOTION's icon moves left */
            if (FELUCCA_ICONS && ic != ICON_NONE && ix >= 1 && ix + ICON_CELL + ICON_GAP + lw <= cw - 2) {
                GFX_HOOK_ALIGN(ix, cy, ix, cy + chh, AL_V, "card icon on its label's line");
                lx = ix + cv_icon_in(ix, cy, 0, chh, ICON_CELL, ic,   /* its ink on the label's line */
                                     mot ? (hot ? T_ACCENT : T_THEME) : lc, T_SURF) + ICON_GAP;
            }
            else if (mot)                               /* the label from x 19 (5 + 12 + 2) */
                lc = hot ? T_ACCENT : T_THEME;          /* no room for MOTION's icon: the label says it */
            if (hot && T_ACCENT == T_MID) {             /* MONO: no colour tells the hot knob: its label inverted, */
                int32_t b[4], w;                        /* the chip 2 px round its ink (M: 3 above, 2 below) */
                text_ink(lf, label, b);
                w = b[2] - b[0] + 4;
                if (w > cw + 1 - lx - b[0]) w = cw + 1 - lx - b[0];
                cv_rrect(lx + b[0] - 2, cy - 3, w, lf == &AF_M ? chh + 5 : (chh + 6), 3, T_ACCENT, T_SURF);
                GFX_HOOK_ALIGN(lx + b[0] - 2, cy - 3, lx + b[0] - 2 + w, lf == &AF_M ? cy + chh + 2 : cy + chh + 3, AL_HV,
                               "card label chip (MONO hot)");
                cv_text_fit(lx, ly, lf, label, T_INK, T_ACCENT, cw - 2 - lx);
            } else
                cv_text_fit(lx, ly, lf, label, lc, T_SURF, cw - 2 - lx);
        }
        if (kid >= 0)                                   /* "[OCT+]": the keycap (accent: it would act; DIM: it would not) */
            x = cv_keycap(xpad, vy_s + (UI_HD ? 2 : 0), (uint32_t)kid, vc == T_ACCENT || vc == T_DIM ? vc : T_KEY, T_INK, T_SURF);
        else if (vf == &AF_M) {
            if (!ui.roll[cache_idx].from[0] && val[0])
                GFX_HOOK_ALIGN(0, roll_y, cw, roll_y + roll_h, AL_V, "card value in its roll window");
            x = roll_text(cache_idx, xpad, vy_m, val, vc);
        } else
            x = cv_text_fit(xpad, vy_s, vf, val, vc, T_SURF, room - uw);
        if (unit[0]) {
            int32_t uy = vf == &AF_M ? (vy_m + AF_M.asc - AF_S.asc) : vy_s;
            GFX_HOOK_ALIGN(0, 0, 0, vf == &AF_M ? vy_m + AF_M.asc : vy_s + AF_S.asc, AL_B, "card unit on its value's baseline");
            cv_text_on(x + 3, uy, &AF_S, unit, T_MID, T_SURF);     /* on the value's baseline (S) */
        }
        if (!strip && ratio >= 0) {
            int32_t gw = cw - 2 * xpad, fx = ratio * gw / 1000;
#if FELUCCA_UNLEASHED
            if (!sk_theme_gauge(xpad, gy - 1, gw, ratio, hot)) {
                cv_rrect(xpad, gy, gw, gh, gh / 2, ux.style ? T_LINE : T_BG, T_SURF);
                cv_rrect(xpad, gy, fx < 3 ? 3 : fx, gh, gh / 2, hot ? T_ACCENT : vc == T_DIM ? T_DIM : T_THEME, T_BG);
            }
#else
            cv_rrect(xpad, gy, gw, gh, 1, ux.style ? T_LINE : T_BG, T_SURF);   /* (LINE: no card to cut it from) */
            cv_rrect(xpad, gy, fx < 3 ? 3 : fx, gh, 1, hot ? T_ACCENT : vc == T_DIM ? T_DIM : T_THEME, T_BG);
#endif
        }
#if FELUCCA_UNLEASHED
        if (!strip) sk_theme_decorate_card(0, 0, cw, (int32_t)ch_box, hot);
#endif
    }
    cv_oy = 0;
    {
        uint32_t dx = UI_HD ? (col_dest_x + (col_dest_x ? 6u : 8u) + c * 98u) : (col_dest_x + (uint32_t)CARD_X(c));
        cv_blit(dx, cy_box + (strip ? (uint32_t)roll_y : 0u));
    }
}
static void draw_column(uint32_t c, const char *label, const char *val, const char *unit, uint16_t vc,
                        int32_t ratio, uint32_t icon)
{
    uint32_t cy = col_dest_y ? col_dest_y : Y_LABEL;
    uint32_t ch = col_dest_h ? col_dest_h : card_h();
    draw_column_ex(col_dest_base + c, c, cy, ch, label, val, unit, vc, ratio, icon);
}

/* an action's column (act_cols): picked, the OCT+ keycap (accent while it would do something); else "--" */
static void draw_act_column(uint32_t c, const char *label, uint16_t vc, uint32_t icon)   /* icon: ICON_AUTO = by label */
{
    int picked = act_col() == c + 1u;
    draw_column(c, label, picked ? "[OCT+]" : "--", "", picked ? (act_ready() ? T_ACCENT : T_DIM) : vc, -1, icon);
}

/* action pages: the footer's first row says what OCT+ and OCT- do ("OCT+ LOAD   OCT- BACK") */
static void foot_hint(char *a, char *b)
{
    uint32_t c = act_col();
#if FELUCCA_UNLEASHED
    if (cur_page()->graph == GR_BFIND) {
        str_cpy(a, br_sort_az ? "OCT+ ORIG" : "OCT+ A-Z", 16);
        str_cpy(b, br_has_find() ? "OCT- CLR" : "OCT- BACK", 16);
        return;
    }
#endif
    str_cpy(a, "OCT+ ", 8);
    str_cpy(a + 5, c ? act_name(c - 1u) : "--", 8);
    str_cpy(b, ui.act && cur_page()->graph != GR_PATS ? "OCT- CANCEL" : "OCT- BACK", 16);
}

/* SAVE > USER / PROJECT: EDIT renames the selected slot (ui_name.c); SEQ > AUTOMATION: EDIT deletes the row's
 * record (ui_events.c); 0 = not such a page, 1 an empty slot (PLAY, QUANTIZE, + ADD), 2 used */
static uint32_t foot_rename(void)
{
    uint32_t g = ui.home ? GR_NONE : cur_page()->graph;
    if (g == GR_EVENTS) {
        uint16_t *rw = ev_rw_buf;
        uint32_t k = EVC_K(ev_cur(rw, 0));
        return k == EVK_TOP || k == EVK_QNT || k == EVK_ADD ? 1u : 2u;
    }
    if (g == GR_USER)
        return 1u + (uint32_t)up_used(ui.uslot);
    if (g == GR_SLOTS)
        return 1u + (uint32_t)graph_project_used((uint32_t)song.g[G_SLOT] - 1u);
#if FELUCCA_UNLEASHED
    if (g == GR_FILES)
        return fs1_ui_avail() && fs1_ui_cur() < fs1_ui_count() ? 2u : 1u;
#endif
    return 0;
}

/* the sound's name on the track: a user preset or the engine's preset (b holds UL_PNAME_MAX). FM6 (#309): on a bank slot
 * (B1..B32) the name of the bank voice it plays; on OWN the patch's own name when it is not the name of the factory
 * patch of the track's preset (an edited factory patch keeps the preset's name) */
static void sound_name(const track_t *t, char *b)
{
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    b[0] = 0;
    if (user_of(t) < UP_SLOTS) {
        up_name(user_of(t), b);
        return;
    }
#if FELUCCA_UNLEASHED
    if (trk_init_flag[trk_index(t)]) {
        str_cpy(b, "INIT", UL_PNAME_MAX);
        return;
    }
    {
        uint32_t el = ext_lib_of(t);
        if (el < fs1_lib_count()) {
            const ul_lib_meta_t *m = fs1_lib_meta(el);
            const ul_ulp1_rec_t *r = fs1_lib_rec(el);
            if (m && m->full_name[0]) {
                str_cpy(b, m->full_name, UL_PNAME_MAX);
            } else if (r && r->name[0]) {
                uint32_t i, lim = UL_PNAME_MAX - 1u;
                if (lim > 12u) lim = 12u;
                for (i = 0u; i < lim && r->name[i]; i++)
                    b[i] = r->name[i];
                b[i] = 0;
            } else {
                str_cpy(b, "PRESET", UL_PNAME_MAX);
            }
            return;
        }
    }
#endif
    if (t->eng_req == ENGI_FM6) {
        uint32_t tr = (uint32_t)(t - trk) % NTRK, k;
        int32_t s = fm6_slot[tr];
        const uint8_t *nm = fm6_patch[tr] + FP_NAME;
        if (fm6_bank_slot(s) >= 0 ||
#if FELUCCA_UNLEASHED
            fm6_pack_slot(s) >= 0 ||
#endif
            (s == (int32_t)FM6_OWN && memcmp(nm, FM6_FACTORY[t->preset % FM6_NFACTORY] + 118, 10))) {
            for (k = 0; k < 10u; k++)                    /* upper case, as a user preset's (up_name) */
                b[k] = (char)(nm[k] >= 'a' && nm[k] <= 'z' ? nm[k] - 32u : nm[k]);
            for (b[10] = 0; k && b[k - 1] == ' '; k--)
                b[k - 1] = 0;
            if (b[0])
                return;
        }
    }
    if (e->npresets)
        str_cpy(b, e->presets[t->preset % e->npresets].name, UL_PNAME_MAX);
}

static void draw_foot(void)
{
    char s[80], pn[UL_PNAME_MAX], ti[20], ln[24];
    const track_t *t = TSEL;
    uint32_t sig;
    const page_t *pg = cur_page();
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    const char *ename = e->name, *help;
    int32_t x;
    sound_name(t, pn);
    if (ui.home)
        str_cpy(ti, "HOME", sizeof ti);
    else                                               /* page title + number in its family: "ENV DEST 2/2" */
        page_title(ti);
    if (!ui.home && pg->graph == GR_ROLL && !drum_track(t) && ((song.rec >> song.sel) & 1u)) {
        if ((step_record_mask >> song.sel) & 1u) str_cpy(ti, "STEP REC", sizeof ti);
        else if (song.playing) str_cpy(ti, "LIVE REC", sizeof ti);
    }
    str_cpy(s, ename, sizeof s);
    s[str_len(s) + 1u] = 0;
    s[str_len(s)] = (char)('1' + song.sel);
    str_cpy(s + str_len(s), pn, sizeof s - str_len(s));
    str_cpy(s + str_len(s), ti, sizeof s - str_len(s));
    {   /* step markers: follow live playhead bank on both HOME and SEQ pages */
        uint32_t slen = (uint32_t)seq_eff_len(t);
        uint32_t show_ph = (song.playing || song.paused) ? 1u : 0u;
        uint32_t disp_bank = (show_ph && slen > 16u && !follow.hold) ? ((t->seq_idx % slen) / 16u) : ui.bank;
        uint32_t ph = show_ph ? (t->seq_idx % slen) : 0xFFFFu;
        sig = str_hash(0x9E3779B9u, s) + ph * 97u + (song.seq_mode ? ui.cursor : 0xFFFFu) * 3001u + steps_hash(t) +
              (ui.home ? 0u : page_icon(pg)) * 7121u +
              disp_bank * 7u + slen * 13u + (uint32_t)UI_W * 131u
#if FELUCCA_UNLEASHED
              + play_src_sig() * 19997u + (uint32_t)song.playing * 4099u + (uint32_t)song.paused * 16381u
              + (uint32_t)(ul_phr_prev.active ? (ul_phr_prev.pat_idx + 1u) : 0u) * 32749u
#endif
              ;
    }
    if (act_cols()) {                                  /* the hint, and whether OCT+ would act */
        char ha[16], hb[16];
        foot_hint(ha, hb);
        sig += str_hash(str_hash(act_ready() ? 7u : 3u, ha), hb) + foot_rename() * 7717u;
    }
    if (grid_on())
        sig += 0x51EDu + (uint32_t)black_held(GK_ACC) * 977u;
    help = ui.help_t && !ui.ml.on ? help_page() : 0;   /* 1.5, HELP ON: the page's hint for ~2 s after it was entered
                                                       * (not while MIDI LEARN shows its line) */
    if (help)
        sig = str_hash(sig + 0x4E1Bu, help);
    if (ui.ml.on && !act_cols()) {                        /* MIDI LEARN (midi_learn.c): what is picked, its CC */
        ml_line(ln);
        sig += str_hash(0x1EA2u, ln);
    }
    if (!ui.force && sig == ui.foot_sig)
        return;
    ui.foot_sig = sig;
    {
        uint32_t sw = UI_W;
        int32_t ox = (int32_t)(sw - 240u) / 2, rx_r = (int32_t)sw - (UI_HD ? 12 : 8);
#if FELUCCA_UNLEASHED
        if (UI_HD) {
            cv_begin(sw, (uint32_t)UI_FOOT_H, T_BG);
            if (help) {
                khint_t kh[3];
                char hb[48];
                uint32_t n = help_parse(help, kh, hb, sizeof hb);
                if (n)
                    cv_key_row(12, rx_r, 4, kh, n, 7u, T_BG);
            } else if (act_cols()) {
                char ha[16], hb[16];
                khint_t kh[3];
                uint32_t rn = foot_rename();
                foot_hint(ha, hb);
                kh[0] = (khint_t){KC_OCTUP, ha + 5};
                kh[1] = (khint_t){KC_OCTDN, hb + 5};
                if (rn) {
                    kh[2] = kh[1];
                    kh[1] = (khint_t){KC_EDIT, (cur_page()->graph == GR_EVENTS || cur_page()->graph == GR_FILES) ? "DELETE" : "NAME"};
                    cv_key_row(12, rx_r, 4, kh, 3, (act_ready() ? 1u : 0u) | (rn == 2u ? 2u : 0u) | 4u, T_BG);
                } else {
                    cv_key_row(12, rx_r, 4, kh, 2, act_ready() ? 3u : 2u, T_BG);
                }
            } else if (ui.ml.on) {
                khint_t kh = {KC_OCTUP, "DONE"};
                int32_t kw = kh_w(KC_OCTUP, "DONE");
                cv_free_text(12, 2, &AF_S, ln, T_ACCENT, T_BG, rx_r - kw - 24);
                cv_key_row(rx_r - kw, rx_r, 4, &kh, 1, 1u, T_BG);
            } else if (grid_on() && !detail_on()) {
                char b[16];
                uint32_t len = (uint32_t)t->p[P_SLEN];
                str_cpy(b, "PAGE ", sizeof b);
                fmt_int(b + 5, (int32_t)ui.bank + 1);
                str_cpy(b + str_len(b), "/", 4);
                fmt_int(b + str_len(b), (int32_t)((len + 15u) / 16u));
                cv_text(12, 2, &AF_S, b, T_THEME);
                if (black_held(GK_ACC))
                    cv_text_r(rx_r, 2, &AF_S, "ACCENT", T_ACCENT, T_BG);
                else
                    cv_key_hint(rx_r - kh_w(KC_KEYS, "STEPS"), 4, KC_KEYS, "STEPS", 1, T_BG);
            } else {
                uint32_t i;
                uint32_t slen_f = (uint32_t)seq_eff_len(t);
                uint32_t ph_f = (uint32_t)(t->seq_idx % slen_f);
                uint32_t disp_bank = ((song.playing || song.paused) && slen_f > 16u && !follow.hold) ? (ph_f / 16u) : ui.bank;
                char pb[28] = {0};
                uint16_t pcol = T_MID;
                int32_t lbl_w, avail, gap, cell, bw;
                if (slen_f > 16u && disp_bank >= (slen_f + 15u) / 16u)
                    disp_bank = ((slen_f + 15u) / 16u) - 1u;
                if (song.paused) {
                    str_cpy(pb, "PAUSED ST ", sizeof pb);
                    fmt_int(pb + str_len(pb), (int32_t)ph_f + 1);
                    str_cpy(pb + str_len(pb), "/", sizeof pb - str_len(pb));
                    fmt_int(pb + str_len(pb), (int32_t)slen_f);
                    pcol = T_WARN;
                } else if (ul_phr_prev.active && trk_index(t) == ul_phr_prev.trk) {
                    str_cpy(pb, "PREV ST ", sizeof pb);
                    fmt_int(pb + str_len(pb), (int32_t)ph_f + 1);
                    str_cpy(pb + str_len(pb), "/", sizeof pb - str_len(pb));
                    fmt_int(pb + str_len(pb), (int32_t)slen_f);
                    pcol = T_ACCENT;
                } else if (song.playing) {
                    str_cpy(pb, "ST ", sizeof pb);
                    fmt_int(pb + str_len(pb), (int32_t)ph_f + 1);
                    str_cpy(pb + str_len(pb), "/", sizeof pb - str_len(pb));
                    fmt_int(pb + str_len(pb), (int32_t)slen_f);
                    if (slen_f > 16u) {
                        str_cpy(pb + str_len(pb), " PG ", sizeof pb - str_len(pb));
                        fmt_int(pb + str_len(pb), (int32_t)disp_bank + 1);
                        str_cpy(pb + str_len(pb), "/", sizeof pb - str_len(pb));
                        fmt_int(pb + str_len(pb), (int32_t)((slen_f + 15u) / 16u));
                    }
                    pcol = T_ACCENT;
                } else if (slen_f > 16u) {
                    str_cpy(pb, "PG ", sizeof pb);
                    fmt_int(pb + 3, (int32_t)disp_bank + 1);
                    str_cpy(pb + str_len(pb), "/", 4);
                    fmt_int(pb + str_len(pb), (int32_t)((slen_f + 15u) / 16u));
                    pcol = T_MID;
                }
                lbl_w = pb[0] ? (text_w(&AF_S, pb) + 12) : 0;
                avail = 776 - lbl_w;
                gap = lbl_w ? 6 : 10;
                cell = (avail - 3 * gap) / 16;
                bw = cell > 8 ? cell - 5 : 4;
                for (i = 0; i < 16u; i++) {
                    uint32_t si = disp_bank * 16u + i;
                    int32_t sx = 12 + (int32_t)i * cell + (int32_t)(i / 4u) * gap;
                    const step_t *st = &seq_eff_steps(t)[si];
                    if (si >= slen_f)
                        continue;
                    if (step_on(st))
                        cv_rrect(sx, 2, bw, 14, 3, (st->flags & SF_ACCENT) ? T_ACCENT : T_THEME, T_BG);
                    else
                        cv_rrect(sx, 12, bw, 4, 1, st->time == ST_TIE ? T_MID : T_RAISE, T_BG);
                    if ((song.playing || song.paused) && si == ph_f)
                        cv_rect(sx, 18, bw, 3, song.paused ? T_WARN : T_ACCENT);
                    else if (song.seq_mode && si == ui.cursor)
                        cv_rect(sx, 18, bw, 2, T_TEXT);
                }
                if (pb[0])
                    cv_text_r(788, 2, &AF_S, pb, pcol, T_BG);
            }
            {
                uint32_t pi = ui.home ? ICON_NONE : page_icon(pg), ei = FELUCCA_ICONS ? engine_icon(ename) : ICON_NONE;
                char trk_tag[4] = {'T', (char)('1' + (song.sel % NTRK)), 0, 0};
                int32_t row2_y = 26;
                int32_t tw_r = text_w(&AF_M, ti);
                int32_t px_icon = 788 - tw_r - (pi != ICON_NONE ? 22 : 0);
                int32_t pn_max;
                const char *pn_disp = pn[0] ? pn : "INIT";
                x = 12;
                if (FELUCCA_ICONS && ei != ICON_NONE)
                    x += cv_icon_in(x, row2_y + AF_M_CAP_Y, 0, AF_M_CAP_H, 16, ei, T_MID, T_BG) + 8;
                cv_rrect(x, row2_y + 3, 28, 20, 4, T_TRK(song.sel), T_BG);
                cv_text_in(x, row2_y + 3 + CAP_IN(S, 20), 28, &AF_S, trk_tag, T_INK, T_TRK(song.sel));
                x += 36;
                x = cv_text_fit(x, row2_y, &AF_M, ename, T_THEME, T_BG, 144);
                x += 12;
                pn_max = 548 - x;
                if (pn_max > 24) {
                    if (text_w(&AF_M, pn_disp) <= pn_max)
                        cv_free_text(x, row2_y, &AF_M, pn_disp, T_TEXT, T_BG, pn_max);
                    else
                        cv_free_text(x, row2_y + (AF_M.asc - AF_S.asc), &AF_S, pn_disp, T_TEXT, T_BG, pn_max);
                }
                if (pi != ICON_NONE && px_icon >= 560)
                    cv_icon_in(px_icon, row2_y + AF_M_CAP_Y, 0, AF_M_CAP_H, 16, pi, T_MID, T_BG);
                cv_text_r(788, row2_y, &AF_M, ti, T_MID, T_BG);
                {
                    const uint16_t fam_pal[FAM_COUNT] = {
                        T_THEME, T_TRK(0), T_TRK(3), T_ACCENT, T_TRK(1),
                        T_THEME, T_OK, ux_mix(T_THEME, T_ACCENT, 50), T_TRK(2),
                        T_REC, T_TEXT
                    };
                    uint16_t base = fam_pal[pg->fam % FAM_COUNT];
                    uint16_t fc = ui.home ? T_THEME
                        : (ux.mono || (ux.surf == ux.bg && ux.mid == ux.text))
                            ? T_THEME
                            : ux_mix(T_THEME, base, 65);
                    if (fc == T_BG) fc = T_TEXT;
                    cv_rect(788 - tw_r, 54, tw_r, 2, fc);
                }
            }
            cv_blit(0, UI_FOOT_Y);
            return;
        }
#endif
        cv_begin(sw, H_FOOT, T_BG);
        if (help) {                                       /* row 1: the hint in place of the steps or the OCT+ / OCT- hint */
            help_row(help, 2);
        } else if (act_cols()) {                          /* row 1: the OCT+ / OCT- hint in place of the steps */
            char ha[16], hb[16];
            khint_t kh[3];
            uint32_t rn = foot_rename();
            foot_hint(ha, hb);                            /* "OCT+ LOAD", "OCT- BACK": keycaps and their words */
            kh[0] = (khint_t){KC_OCTUP, ha + 5};
            kh[1] = (khint_t){KC_OCTDN, hb + 5};
            if (rn) {                                     /* USER / PROJECT: "EDIT NAME" between them */
                kh[2] = kh[1];
                kh[1] = (khint_t){KC_EDIT, (cur_page()->graph == GR_EVENTS || cur_page()->graph == GR_FILES) ? "DELETE" : "NAME"};
                cv_key_row(8 + ox, rx_r - ox, 2, kh, 3, (act_ready() ? 1u : 0u) | (rn == 2u ? 2u : 0u) | 4u, T_BG);
            } else {
                cv_key_row(8 + ox, rx_r - ox, 2, kh, 2, act_ready() ? 3u : 2u, T_BG);
            }
        } else if (ui.ml.on) {                               /* row 1: MIDI LEARN's line, OCT+ DONE at the right */
            khint_t kh = {KC_OCTUP, "DONE"};
            int32_t kw = kh_w(KC_OCTUP, "DONE");
            cv_free_text(8, 2, &AF_S, ln, T_ACCENT, T_BG, rx_r - kw - 8 - 8);
            cv_key_row(rx_r - kw, rx_r, 2, &kh, 1, 1u, T_BG);
        } else if (grid_on() && !detail_on()) {          /* row 1: the page, and what the keys do (DETAIL: the steps) */
            char b[16];
            uint32_t len = (uint32_t)t->p[P_SLEN];
            str_cpy(b, "PAGE ", sizeof b);
            fmt_int(b + 5, (int32_t)ui.bank + 1);
            str_cpy(b + str_len(b), "/", 4);
            fmt_int(b + str_len(b), (int32_t)((len + 15u) / 16u));
            cv_text(8, 2, &AF_S, b, T_THEME);
            if (black_held(GK_ACC))
                cv_text_r(rx_r, 2, &AF_S, "ACCENT", T_ACCENT, T_BG);
            else
                cv_key_hint(rx_r - kh_w(KC_KEYS, "STEPS"), 2, KC_KEYS, "STEPS", 1, T_BG);   /* the keys are the steps */
        } else {
            uint32_t i;
            uint32_t slen_f = (uint32_t)t->p[P_SLEN];
            uint32_t disp_bank = (song.playing && slen_f > 16u && !follow.hold) ? (t->seq_idx / 16u) : ui.bank;
            if ((disp_bank + 1u) * 16u <= slen_f)
                GFX_HOOK_ALIGN(0, 0, (int32_t)sw, 0, AL_H | AL_CELLS | AL_N(16), "footer step bars centred");
            for (i = 0; i < 16u; i++) {                   /* row 1: active bank, 16 bars in 4 groups */
                uint32_t si = disp_bank * 16u + i;
                int32_t bw = sw >= 480u ? 22 : 9;
                int32_t sx = sw >= 480u ? 12 + (int32_t)i * 28 + (int32_t)(i / 4u) * 6 : ox + bar_x(i);
                const step_t *st = &seq_steps(t)[si];
                if (si >= slen_f)
                    continue;
                if (step_on(st))                          /* a note: a bar (accented: the accent) */
                    cv_rrect(sx, 1, bw, 11, 2, (st->flags & SF_ACCENT) ? T_ACCENT : T_THEME, T_BG);
                else                                      /* empty: a stub (a tie: brighter) */
                    cv_rrect(sx, 9, bw, 3, 1, st->time == ST_TIE ? T_MID : T_RAISE, T_BG);
                if (song.seq_mode && si == ui.cursor)
                    cv_rect(sx, 14, bw, 2, T_ACCENT);      /* the step edited */
                else if (song.playing && si == t->seq_idx)
                    cv_rect(sx, 14, bw, 2, T_TEXT);        /* the step sounding */
            }
        }
        {   /* row 2: engine icon + name, sound, page title at the right with its icon before it */
            uint32_t pi = ui.home ? ICON_NONE : page_icon(pg), ei = FELUCCA_ICONS ? engine_icon(ename) : ICON_NONE;
            int32_t r = rx_r, tx, ex, need = text_w(&AF_S, pn), ew = text_w(&AF_S, ename);
            ex = 8 + (FELUCCA_ICONS ? 12 + 5 : 0) + (ew < 80 ? ew : 80);
            tx = r - text_w(&AF_S, ti) - (pi != ICON_NONE ? 16 : 0);
            if (!ui.home && pg->graph == GR_EVENTS && tx - 12 - (ex + 10) < need) {
                str_cpy(ti + 4, ti + 10, sizeof ti - 4);
                tx = r - text_w(&AF_S, ti) - (pi != ICON_NONE ? 16 : 0);
            }
            x = 8;
            if (FELUCCA_ICONS) {
                if (ei != ICON_NONE)
                    GFX_HOOK_ALIGN(0, 19 + AF_S_CAP_Y, 0, 19 + AF_S_CAP_Y + AF_S_CAP_H, AL_V,
                                   "footer icons on the names' line");
                x += cv_icon_in(x, 19 + AF_S_CAP_Y, 0, AF_S_CAP_H, 12, ei, T_MID, T_BG) + 5;
            }
            x = cv_text_fit(x, 19, &AF_S, ename, T_THEME, T_BG, 80);
            {
                int32_t pn_lim = sw >= 480u ? (int32_t)(sw / 2u - 74u) - (x + 10) : tx - 12 - (x + 10);
                if (pn_lim > 0)
                    cv_free_text(x + 10, 19, &AF_S, pn, T_TEXT, T_BG, pn_lim);
            }
            if (sw >= 480u) {
                char mid_s[32];
#if FELUCCA_UNLEASHED
                if (!ui.home && pg->fam == FAM_SEQ) {
                    str_cpy(mid_s, ul_seq_group_tag(pg->graph), sizeof mid_s);
                } else {
                    str_cpy(mid_s, "T", sizeof mid_s);
                    mid_s[1] = (char)('1' + (song.sel % NTRK));
                    mid_s[2] = ' ';
                    mid_s[3] = (char)('A' + ((uint32_t)song.g[G_SLOT] % PROJ_SLOTS));
                    str_cpy(mid_s + 4, " / ", sizeof mid_s - 4);
                    str_cpy(mid_s + 7, play_src_name(play_src_active()), sizeof mid_s - 7);
                }
#else
                str_cpy(mid_s, "T", sizeof mid_s);
                mid_s[1] = (char)('1' + (song.sel % NTRK));
                mid_s[2] = ' ';
                mid_s[3] = (char)('A' + ((uint32_t)song.g[G_SLOT] % PROJ_SLOTS));
                str_cpy(mid_s + 4, " / ", sizeof mid_s - 4);
                str_cpy(mid_s + 7, song.playing ? "PLAY" : "SEQ", sizeof mid_s - 7);
#endif
                cv_text_in((int32_t)(sw / 2u - 70u), 19, 140, &AF_S, mid_s,
                           (!ui.home && pg->fam == FAM_SEQ) ? T_THEME : (song.playing ? T_ACCENT : T_MID), T_BG);
            }
            if (pi != ICON_NONE) {
                GFX_HOOK_ALIGN(0, 19 + AF_S_CAP_Y, 0, 19 + AF_S_CAP_Y + AF_S_CAP_H, AL_V,
                               "footer icons on the names' line");
                cv_icon_in(tx, 19 + AF_S_CAP_Y, 0, AF_S_CAP_H, 12, pi, T_MID, T_BG);
            }
            cv_text_r(r, 19, &AF_S, ti, T_MID, T_BG);
#if FELUCCA_UNLEASHED
            {
                const uint16_t fam_pal[FAM_COUNT] = {
                    T_THEME, T_TRK(0), T_TRK(3), T_ACCENT, T_TRK(1),
                    T_THEME, T_OK, ux_mix(T_THEME, T_ACCENT, 50), T_TRK(2),
                    T_REC, T_TEXT
                };
                uint16_t base = fam_pal[pg->fam % FAM_COUNT];
                uint16_t fc = ui.home ? T_THEME
                    : (ux.mono || (ux.surf == ux.bg && ux.mid == ux.text))
                        ? T_THEME
                        : ux_mix(T_THEME, base, 65);
                int32_t tw = text_w(&AF_S, ti);
                if (fc == T_BG) fc = T_TEXT;
                cv_rect(r - tw, 35, tw, 2, fc);
            }
#endif
        }
        cv_blit(0, UI_FOOT_Y);
    }
}
/* the EDIT layer's cards (ui_layer.c): ENG (the engine), No. (its sounds: KNOB 2's list), FAV, an empty card */
static void engine_columns(void)
{
    uint32_t total, cur = eng_list_pos(&total), e = TSEL->eng_req % NENGINES;
    char val[8], u[8];
    fmt_int(val, (int32_t)cur + 1);
    str_cpy(u, "/", 8);
    fmt_int(u + 1, (int32_t)total);
    draw_column(0, "ENG", ENGINES[e]->name, "", VAL(0u), (int32_t)eng_rank(e) * 1000 / (NENG_SHOWN > 1 ? NENG_SHOWN - 1 : 1),
                engine_icon(ENGINES[e]->name));
    draw_column(1, "No.", val, u, VAL(1u), total > 1u ? (int32_t)(cur * 1000u / (total - 1u)) : 0, ICON_NONE);
    draw_column(2, "FAV", preset_favorite() ? "ON" : "OFF", "", VAL(2u), -1, ICON_X_STAR);
#if FELUCCA_UNLEASHED
    {
        uint32_t fam = ui.edit_fam % UL_EFAM_N;
        char fu[8];
        fu[0] = (char)('1' + fam);
        fu[1] = '/';
        fu[2] = (char)('0' + UL_EFAM_N);
        fu[3] = 0;
        draw_column(3, "FAM", UL_ENG_FAM[fam].short_name, fu, VAL(3u), (int32_t)(fam * 1000u / (UL_EFAM_N - 1u)), ICON_X_FOLDER);
    }
#else
    draw_column(3, "", "", "", T_THEME, -1, ICON_NONE);
#endif
}
static void draw_columns_row(void)
{
    uint32_t c;
    char val[12];
    const char *unit;
    (void)motion_mask(song.sel, card_mot_mask);       /* (PLAY OFF: no scan) */
    if (ui.home) {
#if FELUCCA_UNLEASHED
        for (c = 0; c < 4u; c++) {
            track_t *ht = TSEL;
            int show_lv = 0;
            uint32_t id = ul_home_slot_param(col_dest_base + c, &ht, &show_lv);
            uint32_t ti = (uint32_t)(ht - trk) % NTRK;
            int16_t *vp = &ht->p[id];
            const param_desc_t *d = track_desc(ht, id);
            param_format(d, *vp, val, &unit);
            card_mot_of(vp);
            card_span_of(d);
            if (show_lv)
                draw_column(c, "LEVEL", val, unit,
                            (trk[ti].p[P_MUTE] || part_off(ti)) ? T_DIM : VAL(c),
                            RATIO(d, *vp), trk_icon(ti, 1));
            else
                draw_column(c, d->label, val, unit, VAL(c), RATIO(d, enum_rank(d, *vp)), param_icon(d, *vp));
        }
#else
        int show_lv = col_dest_base ? !home_levels() : home_levels();
        for (c = 0; c < 4u; c++) {
            int16_t *vp;
            const param_desc_t *d;
            uint32_t ti = ui_bank_trk(c);
            if (show_lv) {
                vp = &trk[ti].p[P_LEVEL];
                d = track_desc(&trk[ti], P_LEVEL);
            } else {
                uint32_t id = ENGINES[TSEL->eng_req % NENGINES]->knob[c];
                vp = &TSEL->p[id];
                d = track_desc(TSEL, id);
            }
            param_format(d, *vp, val, &unit);
            card_mot_of(vp);
            card_span_of(d);
            if (show_lv)                               /* T1..T8 LEVEL (4-track bank), muted / PART OFF: DIM */
                draw_column(c, "LEVEL", val, unit,
                            (trk[ti].p[P_MUTE]) ? T_DIM : VAL(c), RATIO(d, *vp), trk_icon(ti, 1));
            else
                draw_column(c, d->label, val, unit, VAL(c), RATIO(d, enum_rank(d, *vp)), param_icon(d, *vp));
        }
#endif
        return;
    }
    if (cur_page()->graph == GR_SONG) {             /* SECTION, TRACK, its PAT (A..D, -), REPS (the section's) */
        uint32_t row = ui.song_row < CHAIN_ROWS ? ui.song_row : CHAIN_ROWS - 1u, k = ui.song_trk % NTRK, sl;
        int used = row < chain_config.count;
        fmt_int(val, (int32_t)row + 1);
        draw_column(0, "SEC", val, "", VAL(0u), -1, ICON_X_SONG);
        val[0] = 'T';
        val[1] = (char)('1' + k);
        val[2] = 0;
        draw_column(1, "TRACK", val, "", VAL(1u), -1, trk_icon(k, 1));
        sl = used ? chain_config.row[row].slot[k] : CHAIN_SILENT;
        if (used) { val[0] = sl < PROJ_SLOTS ? (char)('A' + sl) : '-'; val[1] = 0; }
        else str_cpy(val, "--", sizeof val);
        draw_column(2, "PAT", val, "", used ? VAL(2u) : T_DIM, -1, ICON_X_PATTERN);
        if (used) fmt_int(val, chain_config.row[row].repeat);
        else str_cpy(val, "--", sizeof val);
        draw_column(3, "REPS", val, "", used ? VAL(3u) : T_DIM, -1, ICON_AUTO);
        return;
    }
    if (cur_page()->graph == GR_EVENTS) {              /* AUTOMATION (ui_events.c): ROW STEP PARAM VALUE */
        const track_t *t = TSEL;
        uint16_t *rw = ev_rw_buf;
        uint32_t n, c = ev_cur(rw, &n), r = ev_row(n), k = EVC_K(c), step, id;
        int16_t v;
        char nm[12];
        const param_desc_t *d;
        if (k == EVK_TOP) {                            /* PLAY: the counts, PLAY ON / OFF (OCT+: CLEAR) */
            draw_column(0, "ROW", "ALL", "", VAL(0u), -1, ICON_AUTO);
            fmt_int(val, (int32_t)(motion_count(t) - motion_lock_count(t)));
            draw_column(1, "EVENT", val, "", T_MID, -1, ICON_NONE);
            fmt_int(val, (int32_t)motion_lock_count(t));   /* parameter locks (SEQ > STEP: a step held, a knob) */
            draw_column(2, "LOCK", val, "", T_MID, -1, ICON_NONE);
            draw_column(3, "PLAY", motion_enabled(t) ? "ON" : "OFF", "", VAL(3u), -1, motion_icon());
            return;
        }
        if (k == EVK_QNT) {                            /* QUANTIZE (1.2): the steps with a NUDGE, QNTZ ON / OFF */
            draw_column(0, "ROW", "ALL", "", VAL(0u), -1, ICON_AUTO);
            fmt_int(val, (int32_t)ev_nudged(t));
            draw_column(1, "NUDGED", val, "", T_MID, -1, ICON_NONE);
            draw_column(2, "", "", "", T_THEME, -1, ICON_NONE);
            draw_column(3, "QNTZ", t->p[P_SQNT] ? "ON" : "OFF", "", VAL(3u), -1, ICON_QUANTIZE);
            return;
        }
        if (k == EVK_ADD) {
            ev_fix();
            str_cpy(val, "ADD", sizeof val);
        } else {                                       /* "3/7": the rows between QUANTIZE and + ADD */
            fmt_int(val, (int32_t)r - 1);
            str_cpy(val + str_len(val), "/", 4);
            fmt_int(val + str_len(val), (int32_t)n - 3);
        }
        step = ev_step_of(c);
        id = k == EVK_REC ? MOTION_ID(&motion.event[EVC_A(c)]) : k == EVK_ADD ? ui.ev_id :
             k == EVK_CHANCE ? EV_CHANCE : k == EVK_RATCH ? EV_RATCH : k == EVK_VEL ? EV_VEL : EV_NUDGE;
        draw_column(0, "ROW", val, "", VAL(0u), -1, ICON_AUTO);
        fmt_int(val, (int32_t)step + 1);
        draw_column(1, "STEP", val, "", k != EVK_ADD || step < (uint32_t)t->p[P_SLEN] ? VAL(1u) : T_DIM, -1, ICON_AUTO);
        if (!ev_id_ok(t, id)) {
            draw_column(2, "PARAM", "--", "", T_DIM, -1, ICON_AUTO);
            draw_column(3, "VALUE", "--", "", T_DIM, -1, ICON_AUTO);
            return;
        }
        ev_name(t, id, nm);
        draw_column(2, "PARAM", nm, "", k == EVK_REC || k == EVK_ADD ? VAL(2u) : T_MID, -1, ICON_AUTO);
        if (id == EV_NUDGE) {                          /* a step's NUDGE (1.2): "+3 /16", DIM where it does not play */
            const step_t *cs = &t->step[step % NSTEP];
            int32_t sv = k == EVK_ADD ? ev_sadd(EVK_NUDGE) : step_nudge(cs);
            ev_nudge_fmt(val, sv);
            draw_column(3, "VALUE", val, "/16", k != EVK_ADD && ev_nudge_plays(t, cs) ? VAL(3u) : T_DIM, (sv + 8) * 66,
                        ICON_AUTO);
            return;
        }
        if (id == EV_VEL) {                            /* a step's VEL (1.5): 1..127, DIM where it does not play; */
            const step_t *cs = &t->step[step % NSTEP];  /* + ADD: the rows shown or not */
            int32_t sv = ev_sval(cs, EVK_VEL);
            if (k == EVK_ADD) {
                draw_column(3, "ROWS", ui.ev_vel ? "SHOWN" : "HIDDEN", "", T_DIM, -1, ICON_AUTO);
                return;
            }
            fmt_int(val, sv);
            draw_column(3, "VALUE", val, "", ev_vel_plays(cs) ? VAL(3u) : T_DIM, sv * 1000 / 127, ICON_LEVEL);
            return;
        }
        if (id == EV_CHANCE || id == EV_RATCH) {       /* a step's CHANCE (the die) / RATCH; + ADD: what it adds */
            const step_t *cs = &t->step[step % NSTEP];
            uint32_t sk = ev_skind(id), sv = (uint32_t)(k == EVK_ADD ? ev_sadd(sk) : ev_sval(cs, sk));
            int plays = sk == EVK_CHANCE || (cs->time == ST_NOTE && (cs->n || cs->hit));   /* (RATCH does nothing on a
                                                                                            * REST, a TIE, empty: DIM) */
            const char *u = "";
            if (sk == EVK_CHANCE) {                    /* (1.5.5: a condition, "1:4") */
                u = ev_chance_fmt(val, (int32_t)sv);
            } else {
                val[0] = 'x';                          /* x1 .. x4 */
                val[1] = (char)('0' + sv);
                val[2] = 0;
            }
            draw_column(3, sk == EVK_CHANCE && sv > 100u ? "COND" : "VALUE", val, u, k != EVK_ADD && plays ? VAL(3u) : T_DIM,
                        sk == EVK_CHANCE ? (sv > 100u ? (int32_t)(sv - 100u) * 1000 / (int32_t)NCOND : (int32_t)sv * 10) :
                        ((int32_t)sv - 1) * 333, sk == EVK_CHANCE ? ICON_PROB : ICON_X_REPEAT);
            return;
        }
        v = k == EVK_REC ? motion.event[EVC_A(c)].value : motion_base_value(t, id);
        d = track_desc(t, id);
        param_format(d, v, val, &unit);
        draw_column(3, k == EVK_ADD ? "VALUE" : (motion.event[EVC_A(c)].param & MOTION_LOCK) ? "LOCK" : "AUTO", val, unit,
                    k != EVK_ADD ? VAL(3u) : T_DIM, RATIO(d, enum_rank(d, v)), param_icon(d, v));
        return;
    }
    if (cur_page()->graph == GR_TOOLS) {
        static const char *const labels[] = {"PAT", "SOUND", "SEC", "SONG"};
        static const uint8_t icons[] = {ICON_AUTO, ICON_AUTO, ICON_X_SONG, ICON_X_SONG};   /* ROW, SONG: the song's */
        for (c = 0; c < 4u; c++)                       /* (1.5.5: KNOB 2 on past INIT, CLEAN) */
            draw_act_column(c, c == 1u && ui.tl_clean && act_col() == 2u ? "CLEAN" : labels[c], VAL(c), icons[c]);
        return;
    }
    if (cur_page()->scope == SC_TRK) {                 /* LEVEL PAN REV MUTE of the selected track */
        const track_t *t = TSEL;
        uint32_t lvl = trk_level(song.sel);
        param_format(&TP[P_LEVEL], (int32_t)lvl, val, &unit);   /* (0: OFF) */
        card_mot_of(&TSEL->p[P_LEVEL]);
        card_span_of(&TP[P_LEVEL]);
        draw_column(0, "LEVEL", val, unit, lvl && !t->p[P_MUTE] ? VAL(0u) : T_DIM, (int32_t)lvl * 1000 / 127, ICON_AUTO);
        param_format(&TP[P_PAN], t->p[P_PAN], val, &unit);
        card_mot_of(&TSEL->p[P_PAN]);
        card_span_of(&TP[P_PAN]);
        draw_column(1, "PAN", val, unit, VAL(1u), RATIO(&TP[P_PAN], t->p[P_PAN]), param_icon(&TP[P_PAN], t->p[P_PAN]));
        param_format(&TP[P_REV], t->p[P_REV], val, &unit);
        card_mot_of(&TSEL->p[P_REV]);
        card_span_of(&TP[P_REV]);
        draw_column(2, "REV", val, unit, VAL(2u), RATIO(&TP[P_REV], t->p[P_REV]), ICON_AUTO);
        draw_column(3, "MUTE", t->p[P_MUTE] ? "ON" : "OFF", "", t->p[P_MUTE] ? T_ACCENT : VAL(3u), -1, ICON_AUTO);
        return;
    }
    if (cur_page()->graph == GR_BROWSE) {
        uint32_t total, cur = preset_pos(&total);
        char u[8];
        if (cur < total) fmt_int(val, (int32_t)cur + 1);
        else str_cpy(val, "--", 8);
#if FELUCCA_UNLEASHED
        if (br_sort_az) {
            str_cpy(u, "A-Z", 8);
        } else
#endif
        {
            str_cpy(u, "/", 8);
            fmt_int(u + 1, (int32_t)total);
        }
        draw_column(0, "No.", val, u, VAL(0u), -1, ICON_NONE);
#if FELUCCA_UNLEASHED
        draw_column(1, br_eng_only ? "ENG ONLY" : "ENG ALL", ENGINES[TSEL->eng_req]->name, br_eng_only ? "ENG" : "ALL",
                    br_eng_only ? T_ACCENT : VAL(1u), -1, engine_icon(ENGINES[TSEL->eng_req]->name));
#else
        draw_column(1, "ENG", ENGINES[TSEL->eng_req]->name, "", VAL(1u), -1, engine_icon(ENGINES[TSEL->eng_req]->name));
#endif
        draw_column(2, "FAV", preset_favorite() ? "ON" : "OFF", "", VAL(2u), -1, ICON_X_STAR);
        draw_column(3, "LIST", list_name(list_mode()), "", VAL(3u), -1, ICON_X_FOLDER);
        return;
    }
#if FELUCCA_UNLEASHED
    if (cur_page()->graph == GR_BFIND) {
        static const char *const CL[4] = {"CH 1", "CH 2", "CH 3", "CH 4"};
        for (c = 0; c < 4u; c++) {
            uint8_t idx = br_find[c] % (uint8_t)BR_ALPHA_N;
            val[0] = idx ? (BR_ALPHA[idx] == ' ' ? 'S' : BR_ALPHA[idx]) : '_';
            val[1] = (idx && BR_ALPHA[idx] == ' ') ? 'P' : 0;
            val[2] = 0;
            draw_column(c, CL[c], val, "", idx ? T_ACCENT : VAL(c),
                        (int32_t)idx * 1000 / (int32_t)(BR_ALPHA_N - 1u), ICON_NONE);
        }
        return;
    }
#endif
    if (cur_page()->graph == GR_PATS) {                  /* PAT, GENRE, PREVIEW, AUTO (v5.41 native Core UI) */
#if FELUCCA_UNLEASHED
        static const char *const G_SHORT[10] = { "ALL", "ELC", "HIP", "FNK", "RCK", "JAZ", "LAT", "WRL", "CLS", "USR" };
        uint32_t n = pat_filt_count(), fp = pat_pick(), gk = pat_pick_global();
        char tag[4], nm[UL_PNAME_MAX];
        int is_prev = ul_phr_prev.active && ul_phr_prev.pat_idx == (uint16_t)gk;
        if (n > 0u) pat_label(gk, tag, nm);
        else { str_cpy(tag, "--", sizeof tag); str_cpy(nm, "EMPTY", sizeof nm); }
        draw_column(0, "PAT", tag, "", VAL(0u), (int32_t)fp * 1000 / (int32_t)(n > 1u ? n - 1u : 1u), ICON_X_PATTERN);
        draw_column(1, "GENRE", G_SHORT[ul_phr_genre % 10u], "", VAL(1u), (int32_t)(ul_phr_genre % 10u) * 1000 / 9, ICON_AUTO);
        draw_column(2, "PREV", is_prev ? "STOP" : "PLAY", "", is_prev ? T_WARN : T_ACCENT,
                    is_prev ? 1000 : 0, ICON_X_PLAY);
        draw_column(3, "AUTO", ul_phr_auto_prev ? "ON" : "OFF", "", ul_phr_auto_prev ? T_ACCENT : T_MID,
                    ul_phr_auto_prev ? 1000 : 0, ICON_AUTO);
#else
        uint32_t n = pat_count(), k = pat_pick();
        char tag[4], nm[13];
        pat_label(k, tag, nm);
        draw_column(0, "PAT", tag, "", VAL(0u), (int32_t)k * 1000 / (int32_t)(n > 1u ? n - 1u : 1u), ICON_X_PATTERN);
        draw_act_column(1, "LOAD", T_THEME, ICON_AUTO);
        draw_column(2, "", "", "", T_THEME, -1, ICON_AUTO);
        draw_column(3, "", "", "", T_THEME, -1, ICON_AUTO);
#endif
        return;
    }
    if (cur_page()->graph == GR_USER) {                  /* SLOT, then three GO buttons */
        int used = up_used(ui.uslot);
        up_slot_label(val, ui.uslot);
        draw_column(0, "SLOT", val, "", VAL(0u), (int32_t)ui.uslot * 1000 / (int32_t)(UP_SLOTS - 1u), ICON_AUTO);
        draw_act_column(1, "LOAD", used ? T_THEME : T_DIM, ICON_AUTO);
        draw_act_column(2, "ERASE", used ? T_THEME : T_DIM, ICON_AUTO);
        draw_act_column(3, "SAVE", T_THEME, ICON_AUTO);
        return;
    }
#if FELUCCA_UNLEASHED
    if (cur_page()->graph == GR_FILES) {
        static const char *const KT[FS1_KIND_N] = {"PROJ", "PAT", "SONG", "P600", "WTAB", "SAMP", "PRST", "TXT", "TUNE", "MIDI", "PHR"};
        uint32_t cnt = fs1_ui_count(), cur = fs1_ui_cur(), kind = fs1_ui_kind() % FS1_KIND_N;
        uint32_t bopen = (uint32_t)fs1_ui_bank_open();
        char u[8];
        if (bopen && cur == 0u) {
            str_cpy(val, "BACK", sizeof val);
            u[0] = 0;
        } else if (cur < cnt) {
            fmt_int(val, (int32_t)(bopen ? cur : cur + 1u));
            str_cpy(u, "/", 8);
            fmt_int(u + 1, (int32_t)(bopen ? cnt - 1u : cnt));
        } else {
            str_cpy(val, "NEW", sizeof val);
            u[0] = 0;
        }
        draw_column(0, bopen ? "BANK" : "FILE", val, u, VAL(0u), -1, ICON_X_FOLDER);
        {
            uint32_t li = bopen ? fs1_row_lib_idx(cur, cnt) : 0xFFFFFFFFu;
            const char *lbl = "TYPE", *vtxt = KT[kind];
            if (li < fs1_lib_count()) {
                const ul_ulp1_rec_t *lr = fs1_lib_rec(li);
                const ul_lib_meta_t *lm = fs1_lib_meta(li);
                if (lm && lm->cat2 > 0u && lm->cat2 < CAT2_N)
                    lbl = CAT2_NAME[lm->cat2];
                if (lr && lr->engine < NENGINES)
                    vtxt = ENGINES[lr->engine]->name;
            }
            draw_column(1, lbl, vtxt, "", VAL(1u), (int32_t)kind * 111, ICON_AUTO);
        }
        draw_act_column(2, (bopen && cur == 0u) ? "BACK" : "LOAD", fs1_ui_avail() && cur < cnt ? T_THEME : T_DIM, ICON_AUTO);
        draw_act_column(3, "SAVE", fs1_ui_avail() ? T_THEME : T_DIM, ICON_AUTO);
        return;
    }
#endif
#if FELUCCA_SLICE
    if (cur_page()->graph == GR_SLICES) {                /* SLICE POS, then SPLIT JOIN (ui_slice.c) */
        uint32_t n = slice_count(), j = slice_sel(), src, div, ok = slice_src(&src, &div) && src;
        char u[8];
        if (j < n) {
            fmt_int(val, (int32_t)j + 1);
            str_cpy(u, "/", 8);
            fmt_int(u + 1, (int32_t)n);
        } else {
            str_cpy(val, n ? "END" : "--", sizeof val);
            u[0] = 0;
        }
        draw_column(0, "SLICE", val, u, VAL(0u), -1, ICON_SLICE);
        slice_time(val, slice_mark(j));
        draw_column(1, "POS", val, "S", ok ? VAL(1u) : T_DIM, -1, ICON_AUTO);
        draw_act_column(2, "SPLIT", ok ? T_THEME : T_DIM, ICON_AUTO);
        draw_act_column(3, "JOIN", ok ? T_THEME : T_DIM, ICON_AUTO);
        return;
    }
#endif
    if (fop_page(cur_page()->graph)) {                   /* FM6: OP, then three of its bytes (ui_fm6op.c) */
        for (c = 0; c < 4u; c++) {
            const char *lb, *u;
            int32_t r;
            uint32_t ic;
            int on;
            if (!fop_ok()) {                             /* (the engine changed before ui_draw left the page) */
                draw_column(c, "", "", "", T_THEME, -1, ICON_NONE);
                continue;
            }
            on = fop_card(c, &lb, val, &u, &r, &ic);
            if (fop_field(c) != FO_OP && fop_field(c) != FO_STG)   /* (OP, STAGE: 1..6, 1..4) */
                card_span_by(span_fop, 0, 0, (int32_t)fm6_max(fop_byte(fop_field(c))), (int32_t)c);
            draw_column(c, lb, val, u, on ? VAL(c) : T_DIM, r, ic);
        }
        return;
    }
#if FELUCCA_UNLEASHED
    if (cur_page()->graph == GR_QGDLY) {                 /* FX > DLY 2: MODE PITCH SPRAY WIDE (ui_qg.c) */
        for (c = 0; c < 4u; c++) {
            const char *lb, *u;
            int32_t r;
            char val[8];
            qgu_card(c, &lb, val, &u, &r);
            draw_column(c, lb, val, u, VAL(c), r, ICON_NONE);
        }
        return;
    }
    if (cur_page()->graph == GR_MIFX) {                  /* FX > MI FX: PITCH DENS POS FREZ (ui_mi.c) */
        for (c = 0; c < 4u; c++) {
            const char *lb, *u;
            int32_t r;
            char val[8];
            mifxu_card(c, &lb, val, &u, &r);
            draw_column(c, lb, val, u, VAL(c), r, ICON_NONE);
        }
        return;
    }
    if (mi_pro_ui_page(cur_page()->graph)) {             /* EDIT > PLAITS+ / BRAIDS+ (ui_mi_pro.c) */
        for (c = 0; c < 4u; c++) {
            const char *lb, *u;
            int32_t r;
            char val[8];
            int on = mi_pro_ui_card(cur_page()->graph, c, &lb, val, &u, &r);
            draw_column(c, lb, val, u, on ? VAL(c) : T_DIM, r, ICON_NONE);
        }
        return;
    }
    if (cur_page()->graph == GR_INS2 || cur_page()->graph == GR_INS2M ||
        cur_page()->graph == GR_INS3 || cur_page()->graph == GR_INS3M) {   /* FX > INSERT 2/3 & 2M/3M */
        uint32_t g = cur_page()->graph;
        int slot3 = (g == GR_INS3 || g == GR_INS3M);
        int p2 = (g == GR_INS2M || g == GR_INS3M);
        for (c = 0; c < 4u; c++) {
            const char *lb, *u;
            int32_t r;
            char val[8];
            int on = insxu_card(slot3, p2, c, &lb, val, &u, &r);
            draw_column(c, lb, val, u, on ? VAL(c) : T_DIM, r, ICON_NONE);
        }
        return;
    }
    if (cur_page()->graph == GR_AFTER) {                 /* FX > AFTER: AFTER TIME AMT DAMP (ui_crv.c) */
        for (c = 0; c < 4u; c++) {
            const char *lb, *u;
            int32_t r;
            char val[8];
            int on = afbu_card(c, &lb, val, &u, &r);
            draw_column(c, lb, val, u, on ? VAL(c) : T_DIM, r, ICON_NONE);
        }
        return;
    }
    if (cur_page()->graph == GR_LFO2A || cur_page()->graph == GR_LFO2B) {   /* LFO > LFO 2A / 2B (ui_crv.c) */
        int p2 = cur_page()->graph == GR_LFO2B;
        for (c = 0; c < 4u; c++) {
            const char *lb, *u;
            int32_t r;
            char val[8];
            int on = lfo2u_card(p2, c, &lb, val, &u, &r);
            draw_column(c, lb, val, u, on ? VAL(c) : T_DIM, r, ICON_NONE);
        }
        return;
    }
    if (cur_page()->graph == GR_CEXT) {                  /* SCL > EXT: SRC EXT OCT MODE (ui_crv.c) */
        for (c = 0; c < 4u; c++) {
            const char *lb, *u;
            int32_t r;
            char val[8];
            int on = cextu_card(c, &lb, val, &u, &r);
            draw_column(c, lb, val, u, on ? VAL(c) : T_DIM, r, ICON_NONE);
        }
        return;
    }
    if (cur_page()->graph == GR_CAP) {                   /* SEQ > CAPTURE: LEN QUANT LOOP WIPE (ui_crv.c) */
        for (c = 0; c < 4u; c++) {
            const char *lb, *u;
            int32_t r;
            char val[8];
            int on = capu_card(c, &lb, val, &u, &r);
            draw_column(c, lb, val, u, on ? VAL(c) : T_DIM, r, ICON_NONE);
        }
        return;
    }
    if (cur_page()->graph == GR_PARTS || cur_page()->graph == GR_PARTS2) {   /* HOME > PARTS / PARTS 2 (ui_parts.c) */
        int p2 = cur_page()->graph == GR_PARTS2;
        for (c = 0; c < 4u; c++) {
            const char *lb, *u;
            int32_t r;
            char val[8];
            int on = partsu_card(p2, c, &lb, val, &u, &r);
            draw_column(c, lb, val, u, on ? VAL(c) : T_DIM, r, ICON_NONE);
        }
        return;
    }
    if (duell_ui_page(cur_page()->graph)) {
        for (c = 0; c < 4u; c++) {
            const char *lb, *u;
            int32_t r;
            char val[8];
            int on = duell_ui_card(cur_page()->graph, c, &lb, val, &u, &r);
            draw_column(c, lb, val, u, on ? VAL(c) : T_DIM, r, ICON_NONE);
        }
        return;
    }
    if (cur_page()->graph == GR_GEN || cur_page()->graph == GR_GEN2 || cur_page()->graph == GR_GEN3 || cur_page()->graph == GR_GEN4) {   /* SEQ > GEN 1..4 (ui_gen.c) */
        int p2 = cur_page()->graph == GR_GEN4 ? 3 : (cur_page()->graph == GR_GEN3 ? 2 : (cur_page()->graph == GR_GEN2 ? 1 : 0));
        for (c = 0; c < 4u; c++) {
            const char *lb, *u;
            int32_t r;
            char val[8];
            int on = sgenu_card(p2, c, &lb, val, &u, &r);
            draw_column(c, lb, val, u, on ? VAL(c) : T_DIM, r, ICON_NONE);
        }
        return;
    }
    if (cur_page()->graph == GR_MORPH) {
        uint32_t eng = TSEL->eng_req % NENGINES, lim = mph_b_limit(eng), amt = ui.mph_amt ? ui.mph_amt : 40u;
        uint32_t b = mph_b_norm(eng, ui.mph_b);
        uint32_t acode = (ui.mph_trk == song.sel + 1u && TSEL->eng_req == ui.mph_aeng) ? (uint32_t)mph_a_sel : mph_a_code();
        mph_a_label(val);
        draw_column(0, "A", val, "", mph_a_locked ? T_ACCENT : VAL(0u),
                    lim > 1u ? (int32_t)(acode * 1000u / (lim - 1u)) : 0, ICON_AUTO);
        mph_label(val, b);
        draw_column(1, "B", val, "", VAL(1u), lim > 1u ? (int32_t)(b * 1000u / (lim - 1u)) : 0, ICON_AUTO);
        fmt_int(val, (int32_t)ui.mph_pos);
        draw_column(2, "MORPH", val, "%", VAL(2u), (int32_t)ui.mph_pos * 10, ICON_AUTO);
        fmt_int(val, (int32_t)amt * 100 / 127);
        draw_column(3, "MUTATE", val, "%", VAL(3u), (int32_t)amt * 1000 / 127, ICON_AUTO);
        return;
    }
    if (p5u_page(cur_page()->graph)) {                   /* P5 REV4: SEC, then three native patch fields (ui_p5.c) */
        for (c = 0; c < 4u; c++) {
            const char *lb, *u;
            int32_t r;
            uint32_t ic;
            int on;
            if (!p5u_ok()) {
                draw_column(c, "", "", "", T_THEME, -1, ICON_NONE);
                continue;
            }
            on = p5u_card(c, &lb, val, &u, &r, &ic);
            draw_column(c, lb, val, u, on ? VAL(c) : T_DIM, r, ic);
        }
        return;
    }
#endif
    if (cur_page()->graph == GR_MOD) {                   /* SLOT, then that slot's SRC DST AMT */
        const track_t *t = TSEL;
        uint32_t id = P_M1SRC + 3u * mod_ui_slot;
        int32_t s = t->p[id], d = t->p[id + 1u], a = t->p[id + 2u];
        fmt_int(val, (int32_t)mod_ui_slot + 1);
        draw_column(0, "SLOT", val, "/4", VAL(0u), (int32_t)mod_ui_slot * 1000 / 3, mod_src_icon(MS_OFF));   /* (the mod icon) */
        card_span_by(span_names, N_MSRC, 0, MS_N - 1, 0);
        draw_column(1, "SRC", N_MSRC[clamp(s, 0, MS_N - 1)], "", s ? VAL(1u) : T_DIM, -1, mod_src_icon(s));
        card_span_by(span_mod_dst, t, 0, MD_N - 1, 0);
        draw_column(2, "DST", mod_dst_name(t, d), "", d ? VAL(2u) : T_DIM, -1, mod_dst_icon(t, d));
        param_format(&TP[id + 2u], a, val, &unit);
        card_span_of(&TP[id + 2u]);
        draw_column(3, "AMT", val, unit, a ? VAL(3u) : T_DIM, RATIO(&TP[id + 2u], a), mod_src_icon(MS_OFF));
        return;
    }
    if (detail_on()) {                                  /* DETAIL (1.5.1, #199): the cursor step's CHANCE RATCH NUDGE VEL;
                                                         * DIM where they do not play (ui_input.c sd_turn) */
        static const char *const SD_LABEL[4] = {"CHANCE", "RATCH", "NUDGE", "VEL"};
        const step_t *st = &seq_steps(TSEL)[ui.cursor];
        for (c = 0; c < 4u; c++) {
            uint32_t k = SD_KIND[c];
            int32_t v = ev_sval(st, k), r;
            int on = sd_takes(st, k);
            const char *u = "";
            if (k == EVK_CHANCE) {                     /* (1.5.5: a condition, "1:4" "FILL", its card COND) */
                u = ev_chance_fmt(val, v);
                r = v > 100 ? (v - 100) * 1000 / (int32_t)NCOND : v * 10;
            } else if (k == EVK_RATCH) {
                val[0] = 'x';
                fmt_int(val + 1, v);
                r = (v - 1) * 1000 / 3;
            } else if (k == EVK_NUDGE) {
                ev_nudge_fmt(val, v);
                u = v ? "/16" : "";
                r = (v + 8) * 1000 / 15;
                on &= ev_nudge_plays(TSEL, st);
            } else {
                fmt_int(val, v);
                u = st->flags & SF_ACCENT ? "ACC" : "";
                r = v * 1000 / 127;
                on &= !(st->flags & SF_ACCENT);
            }
            draw_column(c, k == EVK_CHANCE && v > 100 ? "COND" : SD_LABEL[c], val, u, on ? VAL(c) : T_DIM, r, ICON_AUTO);
        }
        return;
    }
    if (cur_page()->graph == GR_ROLL && lock_held()) {   /* a step held: what KNOB 1..4 lock (ui_input.c lock_turn) */
        step_mask_t held = lock_held_mask();
        uint32_t st = 0;
        while (st < NSTEP && !sm_has(held, st))
            st++;                                       /* (the first step held: its values) */
        for (c = 0; c < 4u; c++) {
            uint32_t id = lock_id(c);
            const param_desc_t *d;
            int16_t v;
            int on;
            if (id == 0xFFu) {
                draw_column(c, "", "", "", T_THEME, -1, ICON_AUTO);
                continue;
            }
            d = track_desc(TSEL, id);
            on = motion_lock_get(TSEL, st, id, &v);
            if (!on)
                v = motion_base_value(TSEL, id);      /* not locked: the sound's own, DIM */
            param_format(d, v, val, &unit);
            draw_column(c, d->label, val, unit, on ? VAL(c) : T_DIM, RATIO(d, enum_rank(d, v)), param_icon(d, v));
        }
        return;
    }
    if (cur_page()->scope == SC_STEP && drum_track(TSEL)) {   /* the grid: STEP LANE HIT ACC */
        const step_t *st = &seq_steps(TSEL)[ui.cursor];
        uint32_t b = 1u << ui.lane, on = (step_lanes(st) & b) != 0u, ac = (step_accents(st) & b) != 0u;
        char sn[8], sl[8];
        fmt_int(sn, (int32_t)ui.cursor + 1);
        str_cpy(sl, "/", 8);
        fmt_int(sl + 1, TSEL->p[P_SLEN]);
        draw_column(0, (song.playing || song.paused) ? "ED ST" : "STEP", sn, sl, VAL(0u), -1, ICON_AUTO);
        draw_column(1, "LANE", drum_lane_name(TSEL, ui.lane), "", VAL(1u), -1, ICON_AUTO);
        draw_column(2, "HIT", on ? "ON" : "--", "", on ? VAL(2u) : T_DIM, -1, ICON_AUTO);
        draw_column(3, "ACC", ac ? "ON" : "--", "", ac ? VAL(3u) : T_DIM, -1, ICON_AUTO);
        return;
    }
    if (cur_page()->scope == SC_STEP) {
        static const char *const TIME_N[3] = {"NOTE", "TIE", "REST"};
        const step_t *st = &seq_steps(TSEL)[ui.cursor];
        char u[8];
        uint32_t cnt = st->n, first = st->note[0], l;
        for (l = NLANE; l-- > 0;)                         /* (lane hits count as their notes) */
            if ((st->hit >> l) & 1u) {
                cnt++;
                if (!st->n)
                    first = DRUM_LANE_NOTE[l];
            }
        if (cnt) {
            note_name(val, first);
            u[0] = 0;
            if (cnt > 1) {
                str_cpy(u, "+", 8);
                fmt_int(u + 1, (int32_t)cnt - 1);
            }
        } else {
            str_cpy(val, "--", 12);
            u[0] = 0;
        }
        {
            static const char *const FLAG_N[4] = {"-", "ACC", "SLD", "A+S"};
            char sn[8], sl[8];
            fmt_int(sn, (int32_t)ui.cursor + 1);
            str_cpy(sl, "/", 8);
            fmt_int(sl + 1, TSEL->p[P_SLEN]);
            draw_column(0, (song.playing || song.paused) ? "ED ST" : "STEP", sn, sl, VAL(0u), -1, ICON_AUTO);
            draw_column(1, "NOTE", val, u, step_on(st) ? VAL(1u) : T_DIM, -1, ICON_AUTO);
            if (step_on(st)) {                            /* a note: its LEN (1.5, KNOB 3: the TIEs after it) */
                fmt_int(sn, (int32_t)note_len(TSEL, ui.cursor));
                draw_column(2, "LEN", sn, "", VAL(2u), -1, ICON_AUTO);
            } else {
                draw_column(2, "TIME", TIME_N[st->time % 3u], "", VAL(2u), -1, ICON_AUTO);
            }
            draw_column(3, "FLAG", FLAG_N[(st->flags & SF_ACCENT ? 1u : 0u) | (st->flags & SF_SLIDE ? 2u : 0u)], "",
                        VAL(3u), -1, ICON_AUTO);
        }
        return;
    }
    for (c = 0; c < 4u; c++) {
        int16_t *vp;
        const param_desc_t *d = page_desc(cur_page(), c, &vp);
        if (cur_page()->graph == GR_SLOTS && c == 1u) {   /* PROJECT: ERASE (1.5.5, #199) */
            draw_act_column(1, "ERASE", graph_project_used((uint32_t)song.g[G_SLOT] - 1u) ? T_THEME : T_DIM, ICON_AUTO);
            continue;
        }
#if FELUCCA_UNLEASHED
        if (cur_page()->graph == GR_INS && cur_page()->id[0] == P_IMIX && c == 3u) {
            const char *lb, *u;
            int32_t r;
            crv_filt_card(&lb, val, &u, &r);
            draw_column(3, lb, val, u, crv_filt[song.sel % NTRK] ? VAL(3u) : T_DIM, r, ICON_NONE);
            continue;
        }
        if (duell_inline_slot(cur_page(), c)) {
            const char *lb, *u;
            int32_t r;
            int on = duell_inline_card(cur_page(), c, &lb, val, &u, &r);
            draw_column(c, lb, val, u, on ? VAL(c) : T_DIM, r, ICON_NONE);
            continue;
        }
#endif
        if (cur_page()->graph == GR_CHORD && c == 3u && !chord_kit(TSEL)) {
            draw_act_column(3, ui.cl_on ? "KEEP" : "LEARN", T_THEME, ICON_AUTO);
            continue;
        }
        if (!d || !d->label || d->label[0] == '-') {
            draw_column(c, "", "", "", T_THEME, -1, ICON_AUTO);
            continue;
        }
        if ((act_cols() >> c) & 1u) {
            draw_act_column(c, d->label, T_THEME, ICON_AUTO);
            continue;
        }
        param_format(d, *vp, val, &unit);
        if (cur_page()->graph == GR_CHORD && c == 1u && !chord_kit(TSEL)) {
            const char *osh = chord_oct_stack_short(song.sel % NTRK);
            if (osh[0])
                unit = osh;
        }
        card_mot_of(vp);                                /* (a global: never) */
        card_span_of(d);
        if (vp == &TSEL->p[P_ATDST]) {                  /* AFTERTOUCH's DEST: as MOD's (the engine's names) */
            card_span_by(span_mod_dst, TSEL, 0, MD_N - 1, 0);
            draw_column(c, d->label, mod_dst_name(TSEL, *vp), "", *vp ? VAL(c) : T_DIM, -1, mod_dst_icon(TSEL, *vp));
            continue;
        }
        if (vp == &TSEL->p[P_LRATE] && TSEL->p[P_LSYNC]) {   /* LFO 2 SYNC on: RATE does nothing, DIM (1.2) */
            draw_column(c, d->label, val, unit, T_DIM, RATIO(d, *vp), param_icon(d, *vp));
            continue;
        }
        draw_column(c, d->label, val, unit, VAL(c), d->fmt == F_ENUM && d->max < 2 ? -1 : RATIO(d, enum_rank(d, *vp)),
                    param_icon(d, *vp));
    }
}
static void draw_columns(void)
{
#if FELUCCA_UNLEASHED
    ul_ws_row2_drawn = 0u;
    col_dest_base = 0u;
    col_dest_x = ul_lay.card_x;
    col_dest_y = ul_lay.card_y ? ul_lay.card_y : Y_LABEL;
    col_dest_h = ul_lay.card_h ? ul_lay.card_h : 0u;
    draw_columns_row();
    if (ul_view_dense_active() && ul_lay.card2_h) {
        const page_t *prev_over = page_over;
        if (!ui.home && ul_lay.comp_page < NPAGES)
            page_over = &PAGES[ul_lay.comp_page];
        col_dest_base = 4u;
        col_dest_x = ul_lay.card2_x;
        col_dest_y = ul_lay.card2_y;
        col_dest_h = ul_lay.card2_h;
        draw_columns_row();
        page_over = prev_over;
        col_dest_base = 0u;
        col_dest_x = 0u;
        col_dest_y = ul_lay.card_y;
        col_dest_h = 0u;
    } else if (ul_view_wide() && !ui.home && cur_page()->graph == GR_MORPH) {
        uint32_t ti = song.sel % NTRK;
        uint32_t c2x = ul_lay.card2_x ? ul_lay.card2_x : (UI_W / 2u);
        int undo_ok = ul_mut_undo_avail(ti);
        draw_gaps_at(c2x, ul_lay.card_y ? ul_lay.card_y : Y_LABEL, card_h());
        col_dest_base = 4u;
        col_dest_x = c2x;
        col_dest_y = ul_lay.card_y ? ul_lay.card_y : Y_LABEL;
        col_dest_h = ul_lay.card_h ? ul_lay.card_h : 0u;
        draw_column(0u, "SECT", UL_MUT_NAMES[ul_mut_sect % UL_MUT_SECT_N], "",
                    T_ACCENT, (int32_t)(ul_mut_sect % UL_MUT_SECT_N) * 1000 / (UL_MUT_SECT_N - 1), ICON_AUTO);
        draw_column(1u, "MODE", ul_ext.mph_wild ? "WILD" : "SMART", "",
                    ul_ext.mph_wild ? T_ACCENT : VAL(1u), ul_ext.mph_wild ? 1000 : 250, ICON_AUTO);
        draw_column(2u, "EXPLR", "FX+EV", "", VAL(2u), -1, ICON_AUTO);
        draw_column(3u, "UNDO", undo_ok ? "READY" : "--", "",
                    undo_ok ? T_ACCENT : T_DIM, undo_ok ? 1000 : 0, ICON_AUTO);
        col_dest_base = 0u;
        col_dest_x = 0u;
        col_dest_h = 0u;
    } else if (ul_view_full_panel_graph()) {
        static uint32_t prev_top_sig;
        uint32_t cy = ul_lay.card_y ? ul_lay.card_y : Y_LABEL, ch = card_h(), ti = song.sel % NTRK;
        uint32_t rx_half = UI_W / 2u;
        uint32_t rc_x = UI_HD ? (rx_half + 6u) : 243u;
        uint32_t rc_w = UI_HD ? (UI_W - rc_x - 8u) : 234u;
        const page_t *pg = cur_page();
        const track_t *t = &trk[ti];
        const char *en = ENGINES[t->eng_req % NENGINES]->name;
        uint32_t top_sig = cy * 17u + ch * 31u + ti * 997u + (uint32_t)ui.page * 509u +
                           (uint32_t)t->eng_req * 131u + (uint32_t)t->preset * 73u +
                           (uint32_t)t->user * 257u + (uint32_t)trk_init_flag[ti] * 503u +
                           (uint32_t)trk_ext_lib[ti] * 31337u +
                           (uint32_t)t->p[P_SLEN] * 19u + (uint32_t)ui.cursor * 61u +
                           (uint32_t)ui.bank * 43u + (uint32_t)UI_W * 65537u;
        char l1[36], l2[36];
        if (!ui.force && top_sig == prev_top_sig) {
            col_dest_x = 0u;
            if (!ul_ws_row2_drawn)
                ul_ws_telem_clear_row2();
            return;
        }
        prev_top_sig = top_sig;
        draw_gaps_at(rx_half, cy, ch);
        cv_begin(rc_w, ch, T_BG);
        cv_rrect(0, 0, (int32_t)rc_w, (int32_t)ch, UI_HD ? 6 : 4, T_SURF, T_BG);
        if (pg->fam == FAM_SEQ) {
            int grp = ul_seq_group(pg->graph);
            uint16_t gc = grp == 3 ? T_OK : (grp == 2 ? T_THEME : T_ACCENT);
            int32_t bw = UI_HD ? 140 : 114, bh = UI_HD ? 22 : 15;
            cv_rrect(8, UI_HD ? 8 : 5, bw, bh, 3, gc, T_SURF);
            cv_text_in(8, (UI_HD ? 8 : 5) + CAP_IN(S, bh), bw, &AF_S, ul_seq_group_tag(pg->graph), T_INK, gc);
            str_cpy(l1, "T", sizeof l1);
            l1[1] = (char)('1' + ti);
            l1[2] = ' ';
            str_cpy(l1 + 3, en, sizeof l1 - 3);
            cv_text_r((int32_t)rc_w - 8, UI_HD ? 9 : 7, UI_HD ? &AF_M : &AF_S, l1, T_TEXT, T_SURF);
            str_cpy(l2, "LEN ", sizeof l2);
            fmt_int(l2 + 4, t->p[P_SLEN]);
            str_cpy(l2 + str_len(l2), "  STEP ", sizeof l2 - str_len(l2));
            fmt_int(l2 + str_len(l2), (int32_t)ui.cursor + 1);
            cv_text_on(8, UI_HD ? 42 : 25, &AF_S, l2, T_MID, T_SURF);
            cv_text_r((int32_t)rc_w - 8, UI_HD ? 42 : 25, &AF_S, "[ARP]+K1..4", T_DIM, T_SURF);
        } else {
            str_cpy(l1, "T", sizeof l1);
            l1[1] = (char)('1' + ti);
            l1[2] = ' ';
            str_cpy(l1 + 3, en, sizeof l1 - 3);
            cv_text_on(10, UI_HD ? 8 : 6, UI_HD ? &AF_M : &AF_S, l1, T_THEME, T_SURF);
            cv_text_r((int32_t)rc_w - 10, UI_HD ? 8 : 6, UI_HD ? &AF_M : &AF_S, pg->title, T_ACCENT, T_SURF);
            sound_name(t, l2);
            cv_free_text(10, UI_HD ? 40 : 24, UI_HD ? &AF_M : &AF_S, l2[0] ? l2 : "INIT", T_TEXT, T_SURF, (int32_t)rc_w - 140);
            cv_text_r((int32_t)rc_w - 10, UI_HD ? 44 : 24, &AF_S, "[GLO+EDIT] HELP", T_DIM, T_SURF);
        }
        cv_blit(rc_x, cy);
        col_dest_x = 0u;
    } else {
        col_dest_x = 0u;
    }
    if (!ul_ws_row2_drawn)
        ul_ws_telem_clear_row2();
#else
    col_dest_base = 0u;
    col_dest_y = Y_LABEL;
    col_dest_h = 0u;
    draw_columns_row();
#endif
}


/* The power-on splash (main.c fm1_main, web/emu felucca_web.c; 1.1.5): a RAISE square centred on the screen, square
 * corners (in every style; LINE too: RAISE from the palette's SURF), in it in AF_M, the ink SPL_PAD in from the left:
 * at the top the name and the version, the first line's capitals' top SPL_PAD down; at the bottom the maker and
 * "with community", the last line's capitals' bottom (its baseline) SPL_PAD up from the square's bottom. Both
 * margins are measured to the capitals (the descender of "community" hangs into the bottom one, as off a baseline).
 * The square (176 x 176) is more than the canvas (CV_MAX, 240 x 124): it is filled straight on the screen and its
 * two text bands drawn on it as canvases, the top one from the square's top edge, the bottom one to its bottom edge.
 * In the saved palette (settings_init before it) */
#define SPL_SQ 176                                  /* the square (even: centred exactly) */
#define SPL_X0 ((UI_W - SPL_SQ) / 2u)               /* its top-left on the screen (x and y) */
#define SPL_PAD 16                                  /* the text's inset: left (its ink), top and bottom (the capitals) */
#define SPL_PITCH 20                                /* line to line */
static const char *const SPLASH_LINES[] = {"FrankenLucca", FELUCCA_VERSION, "H\xFCgelton Instruments", "with community"};
/* a band of two lines, h tall, at y on the screen: the first line's top at ly; the two lines' capitals declared
 * against al0..al1 (mode: AL_V the band centred there, AL_B the last baseline on al1) */
static void splash_band(uint32_t x, uint32_t y, uint32_t h, int32_t ly, const char *const *l, uint32_t mode, int32_t al0,
                        int32_t al1, const char *tag)
{
    cv_begin(SPL_SQ, h, T_RAISE);
    GFX_HOOK_ALIGN(0, al0, 0, al1, mode | AL_N(2), tag);
    cv_text_on(SPL_PAD, ly, &AF_M, l[0], T_TEXT, T_RAISE);
    cv_text_on(SPL_PAD, ly + SPL_PITCH, &AF_M, l[1], T_TEXT, T_RAISE);
    cv_blit(x, y);
}
static void draw_splash(void)
{
    uint32_t sw = UI_W, sh = UI_H, sx = (sw - SPL_SQ) / 2u, sy = (sh - SPL_SQ) / 2u;
    int32_t h = SPL_PAD - AF_M_CAP_Y + SPL_PITCH + AF_M.h;
    int32_t lb = h - SPL_PAD - AF_M_CAP_H - AF_M_CAP_Y;
    lcd_fill(0, 0, sw, sh, T_BG);
    lcd_fill(sx, sy, SPL_SQ, SPL_SQ, T_RAISE);
    splash_band(sx, sy, (uint32_t)h, SPL_PAD - AF_M_CAP_Y, SPLASH_LINES, AL_V, SPL_PAD,
                SPL_PAD + SPL_PITCH + AF_M_CAP_H, "splash name + version SPL_PAD from the top");
    splash_band(sx, sy + SPL_SQ - (uint32_t)h, (uint32_t)h, lb - SPL_PITCH, SPLASH_LINES + 2, AL_B, 0, h - SPL_PAD,
                "splash maker's baseline SPL_PAD from the bottom");
    lcd_sync();
}

/* UPDATE MODE countdown (main.c: OCT- + OCT+ held): over everything, the menu and the dialogs too */
static void draw_uboot(void)
{
    static uint8_t shown;
    uint32_t sw = UI_W, sh = UI_H, ox = (sw - 240u) / 2u, oy = (sh - 240u) / 2u;
    char d[4] = {(char)('0' + ui.uboot % 10u), 0, 0, 0};
    if (!ui.force && shown == ui.uboot)
        return;
    shown = ui.uboot;
    uint32_t hh = (uint32_t)UI_HEAD_H;
    lcd_fill(0, hh, sw, sh - hh, T_BG);
    ui.head_sig = ~0u;
    if (sw >= 480u) {
        uint32_t cw = UI_HD ? 460u : 380u, ch = UI_HD ? 210u : 180u, dx = (sw - cw) / 2u, dy = hh + (sh - hh - ch) / 2u;
        uint32_t step = CV_MAX / cw, y0;
        int32_t w = kc_w(KC_OCTDN) + 3 + kh_ink(KC_OCTUP, "LET GO TO CANCEL"), kx = HALF_UP((int32_t)cw - w);
        if (!step) step = 1u;
        for (y0 = 0u; y0 < ch; y0 += step) {
            uint32_t bh = (ch - y0) > step ? step : (ch - y0);
            cv_begin(cw, bh, T_BG);
            cv_oy = -(int32_t)y0;
            if (ux.style)
                cv_rrect(0, 0, (int32_t)cw, (int32_t)ch, 10, T_RULE, T_BG);
            cv_rrect(!!ux.style, !!ux.style, (int32_t)cw - 2 * !!ux.style, (int32_t)ch - 2 * !!ux.style,
                     10 - !!ux.style, T_SURF, ux.style ? T_RULE : T_BG);
            cv_text_in(0, 24, (int32_t)cw, &AF_M, "UPDATE MODE IN", T_TEXT, T_SURF);
            cv_text_in(0, 56, (int32_t)cw, &AF_L, d, T_THEME, T_SURF);
            {
                int32_t x = cv_keycap(kx, 124, KC_OCTDN, T_KEY, T_INK, T_SURF) + 3;
                cv_key_hint(x, 124, KC_OCTUP, "LET GO TO CANCEL", 1, T_SURF);
            }
            cv_oy = 0;
            cv_blit(dx, dy + y0);
        }
        lcd_sync();
        ui.force = 0;
        return;
    }
    draw_text_box(ox, 76u + oy, 240, &AF_M, "UPDATE MODE IN", T_TEXT, 1);
    draw_text_box(ox, 102u + oy, 240, &AF_L, d, T_THEME, 1);
    {   /* the two keycaps held, and what letting go does */
        int32_t w = kc_w(KC_OCTDN) + 3 + kh_ink(KC_OCTUP, "LET GO TO CANCEL"), x = HALF_UP(240 - w);
        cv_begin(240, KC_H + 2, T_BG);
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(3), "update-mode keys centred");
        x = cv_keycap(x, 1, KC_OCTDN, T_KEY, T_INK, T_BG) + 3;
        cv_key_hint(x, 1, KC_OCTUP, "LET GO TO CANCEL", 1, T_BG);
        cv_blit(ox, 149u + oy);
        lcd_sync();
    }
    ui.force = 0;
}

#define CI_Y 88
#define CI_H 72
static void draw_countin(void)
{
    static uint32_t shown;
    uint32_t sw = UI_W, sh = UI_H, ox = (sw - 240u) / 2u, oy = (sh - 240u) / 2u;
    uint32_t total = cin_total, e = total - cin_left, j, sig = total * 64u + e + 1u;
    char sub[16];
    if (!ui.force && shown == sig)
        return;
    shown = sig;
    uint32_t hh = (uint32_t)UI_HEAD_H;
    lcd_fill(0, hh, sw, sh - hh, T_BG);
    ui.head_sig = ~0u;
    if (total > 4u) {
        str_cpy(sub, "BAR 1 OF 2", sizeof sub);
        sub[4] = (char)('1' + e / 4u % 9u);
        sub[9] = (char)('0' + total / 4u % 10u);
    } else
        str_cpy(sub, "1 BAR", sizeof sub);
    if (sw >= 480u) {
        uint32_t cw = UI_HD ? 480u : 400u, ch = UI_HD ? 256u : 224u, dx = (sw - cw) / 2u, dy = hh + (sh - hh - ch) / 2u;
        uint32_t step = CV_MAX / cw, y0;
        if (!step) step = 1u;
        for (y0 = 0u; y0 < ch; y0 += step) {
            uint32_t bh = (ch - y0) > step ? step : (ch - y0);
            cv_begin(cw, bh, T_BG);
            cv_oy = -(int32_t)y0;
            if (ux.style)
                cv_rrect(0, 0, (int32_t)cw, (int32_t)ch, 10, T_RULE, T_BG);
            cv_rrect(!!ux.style, !!ux.style, (int32_t)cw - 2 * !!ux.style, (int32_t)ch - 2 * !!ux.style,
                     10 - !!ux.style, T_SURF, ux.style ? T_RULE : T_BG);
            cv_text_in(0, 14, (int32_t)cw, &AF_M, "COUNT-IN", T_TEXT, T_SURF);
            cv_text_in(0, UI_HD ? 44 : 36, (int32_t)cw, &AF_S, sub, T_MID, T_SURF);
            for (j = 0; j < 4u; j++) {
                int32_t cell_w = UI_HD ? 100 : 82, cell_p = UI_HD ? 112 : 92, x0_c = UI_HD ? 22 : 21;
                int32_t cy_c = UI_HD ? 70 : 60, ch_c = UI_HD ? 100 : 86;
                int32_t x = x0_c + (int32_t)j * cell_p;
                char d[2] = {(char)('4' - j), 0};
                int now = j == e % 4u, gone = j < e % 4u;
                uint16_t fill = now ? T_THEME : T_BG;
                if (ux.style && !now) {
                    cv_rrect(x, cy_c, cell_w, ch_c, 8, T_RULE, T_SURF);
                    cv_rrect(x + 1, cy_c + 1, cell_w - 2, ch_c - 2, 7, T_BG, T_RULE);
                } else {
                    cv_rrect(x, cy_c, cell_w, ch_c, 8, fill, T_SURF);
                }
                cv_text_in(x, cy_c + CAP_IN(L, ch_c), cell_w, &AF_L, d, now ? T_INK : gone ? T_DIM : T_TEXT, fill);
            }
            cv_text_in(0, UI_HD ? 184 : 160, (int32_t)cw, &AF_S, "RECORDING STARTS AFTER 1", T_MID, T_SURF);
            cv_key_hint(HALF_UP((int32_t)cw - kh_ink(KC_PLAY, "STOP")), UI_HD ? 216 : 186, KC_PLAY, "STOP", 1, T_SURF);
            cv_oy = 0;
            cv_blit(dx, dy + y0);
        }
        lcd_sync();
        ui.force = 0;
        return;
    }
    draw_text_box(ox, 44u + oy, 240, &AF_M, "COUNT-IN", T_TEXT, 1);
    draw_text_box(ox, 66u + oy, 240, &AF_S, sub, T_MID, 1);
    cv_begin(216, CI_H, T_BG);
    for (j = 0; j < 4u; j++) {
        int32_t x = (int32_t)j * 56;
        char d[2] = {(char)('4' - j), 0};
        int now = j == e % 4u, gone = j < e % 4u;
        uint16_t fill = now ? T_THEME : T_SURF;
        if (ux.style && !now) {
            cv_rrect(x, 0, 48, CI_H, 8, T_RULE, T_BG);
            cv_rrect(x + 1, 1, 46, CI_H - 2, 7, T_BG, T_RULE);
        } else
            cv_rrect(x, 0, 48, CI_H, 8, fill, T_BG);
        GFX_HOOK_ALIGN(x, 0, x + 48, CI_H, AL_HV, "count-in beat centred in its cell");
        cv_text_in(x, CAP_IN(L, CI_H), 48, &AF_L, d, now ? T_INK : gone ? T_DIM : T_TEXT, fill);
    }
    cv_blit(12u + ox, CI_Y + oy);
    draw_text_box(ox, CI_Y + CI_H + 14u + oy, 240, &AF_S, "RECORDING STARTS AFTER 1", T_MID, 1);
    {
        int32_t x = HALF_UP(240 - kh_ink(KC_PLAY, "STOP"));
        cv_begin(240, KC_H + 2, T_BG);
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(2), "count-in key centred");
        cv_key_hint(x, 1, KC_PLAY, "STOP", 1, T_BG);
        cv_blit(ox, 206u + oy);
        lcd_sync();
    }
    ui.force = 0;
}

/* the OCT- / OCT+ dialog: what it does (ui.confirm, ui.confirm_trk) on two lines, on a surface */
#define DLG_X 16
#define DLG_Y 62
#define DLG_W 208
#define DLG_H 116
static void confirm_text(char *a, char *b)
{
    uint32_t k = ui.confirm_trk;
    b[0] = 0;
    switch (ui.confirm) {
    case CF_CLEAR_TRK:
        str_cpy(a, "CLEAR TRACK 1?", 24);
        a[12] = (char)('1' + k % NTRK);
        str_cpy(b, "STEPS AND AUTOMATION", 24);      /* (1.8: the automation goes too) */
        break;
    case CF_OVR_PROJ:
        str_cpy(a, "OVERWRITE PROJECT A?", 24);
        a[18] = (char)('A' + (k % PROJ_SLOTS));
        if (!project_name(k % PROJ_SLOTS, b) || !b[0])   /* the project's name, else what SONG plays from it */
            str_cpy(b, "SONG PATTERN CHANGES", 24);
        break;
    case CF_DEL_ROW:                                 /* 1.8: its number, the slots it plays, its repeats */
        str_cpy(a, "DELETE SECTION ", 24);
        fmt_int(a + str_len(a), (int32_t)k + 1);
        str_cpy(a + str_len(a), "?", 2);
        if (k < chain_config.count) {
            const chain_row_t *r = &chain_config.row[k];
            uint32_t j;
            for (j = 0; j < NTRK; j++) {
                b[2 * j] = r->slot[j] < CHAIN_SILENT ? (char)('A' + r->slot[j]) : '-';
                b[2 * j + 1] = ' ';
            }
            b[2 * NTRK] = 'X';
            fmt_int(b + 2 * NTRK + 1, r->repeat);
        }
        break;
    case CF_CLEAR_SONG:
        str_cpy(a, "CLEAR SONG ORDER?", 24);
        break;
    case CF_INIT_SOUND:
        str_cpy(a, "INITIALIZE T1 SOUND?", 24);       /* (1.8: the track) */
        a[12] = (char)('1' + k % NTRK);
        break;
    case CF_CLEAN_SOUND:                             /* 1.5.5 (#190): the basic sound, nothing added */
        str_cpy(a, "CLEAN INIT T1 SOUND?", 24);
        a[12] = (char)('1' + k % NTRK);
        str_cpy(b, "NO FX, NO MOD", 24);
        break;
    case CF_LEARN_CLEAR:                             /* 1.8: MENU > MIDI > LEARN CLEAR */
        str_cpy(a, "CLEAR MIDI LEARN?", 24);
        fmt_int(b, (int32_t)ml_count());
        str_cpy(b + str_len(b), " CC GO", 8);
        break;
    case CF_LOAD_PROJ:                               /* 1.8: over changes not saved */
        str_cpy(a, "LOAD PROJECT A?", 24);
        a[13] = (char)('A' + (k % PROJ_SLOTS));
        str_cpy(b, "CHANGES NOT SAVED GO", 24);
        break;
    case CF_CLEAR_ALL:                               /* 1.8 (#266): MENU > SYSTEM */
        str_cpy(a, "CLEAR ALL?", 24);
        str_cpy(b, "SAVED PROJECTS STAY", 24);
        break;
#if FELUCCA_UNLEASHED
    case CF_CLEAR_ALL_SEQ:
        str_cpy(a, "CLEAR ALL SEQ STEPS?", 24);
        str_cpy(b, "SOUNDS & FX STAY", 24);
        break;
#endif
    case CF_CLEAR_MOTION:
        str_cpy(a, "CLEAR T1 AUTOMATION?", 24); a[7] = (char)('1' + k % NTRK);
        break;
    case CF_OVR_USER:
        str_cpy(a, "OVERWRITE ", 24);
        up_slot_label(a + str_len(a), k);
        str_cpy(a + str_len(a), "?", 2);
        up_name(k, b);                               /* the sound stored there */
        break;
    case CF_ERASE_PROJ:                              /* 1.5.5 (#199): the project's name under it */
        str_cpy(a, "ERASE PROJECT A?", 24);
        a[14] = (char)('A' + (k % PROJ_SLOTS));
        (void)project_name(k % PROJ_SLOTS, b);
        break;
    case CF_ERASE_FILE:
        str_cpy(a, "DELETE FILE?", 24);
        str_cpy(b, fs1_ui_name(k), 24);
        break;
    case CF_ERASE_USER:
        str_cpy(a, "ERASE ", 24);
        up_slot_label(a + str_len(a), k);
        str_cpy(a + str_len(a), "?", 2);
        up_name(k, b);
        break;
    case CF_LOAD_PAT: {
        char tag[4];
        str_cpy(a, "REPLACE T1 SEQUENCE?", 24);
        a[9] = (char)('1' + k % NTRK);
#if FELUCCA_UNLEASHED
        pat_label(pat_pick_global(), tag, b);
#else
        pat_label(pat_pick(), tag, b);               /* with the pattern picked */
#endif
        break;
    }
    default:
        str_cpy(a, "CLEAR T1 SEQUENCE?", 24);     /* the header (T1..T4) is hidden */
        a[7] = (char)('1' + k % NTRK);
        str_cpy(b, "STEPS AND AUTOMATION", 24);      /* (1.8: the automation goes too) */
        break;
    }
}
static void draw_confirm(void)
{
    char a[24], b[36];
    const aafont_t *tf = &AF_M;
    uint32_t sw = UI_W, sh = UI_H, ox = (sw - 240u) / 2u, oy = (sh - 240u) / 2u;
    uint32_t hh = (uint32_t)UI_HEAD_H;
    confirm_text(a, b);
    lcd_fill(0, hh, sw, sh - hh, T_BG);
    ui.head_sig = ~0u;
    if (sw >= 480u) {
        uint32_t cw = UI_HD ? 480u : 396u, ch = UI_HD ? 216u : 184u, dx = (sw - cw) / 2u, dy = hh + (sh - hh - ch) / 2u;
        int32_t bw = UI_HD ? 210 : 172, bh_b = UI_HD ? 50 : 44, bx2 = (int32_t)cw - 20 - bw, by = UI_HD ? 140 : 116;
        uint32_t step = CV_MAX / cw, y0;
        if (!step) step = 1u;
        for (y0 = 0u; y0 < ch; y0 += step) {
            uint32_t bh = (ch - y0) > step ? step : (ch - y0);
            cv_begin(cw, bh, T_BG);
            cv_oy = -(int32_t)y0;
            if (ux.style)
                cv_rrect(0, 0, (int32_t)cw, (int32_t)ch, 10, T_RULE, T_BG);
            cv_rrect(!!ux.style, !!ux.style, (int32_t)cw - 2 * !!ux.style, (int32_t)ch - 2 * !!ux.style,
                     10 - !!ux.style, T_SURF, ux.style ? T_RULE : T_BG);
            cv_icon_in(0, 16, (int32_t)cw, 0, 16,
                       ui.confirm == CF_CLEAR_MOTION ? ICON_X_MOTION_DEL : ICON_X_WARN, T_ACCENT, T_SURF);
            if (text_w(tf, a) > (int32_t)cw - 32)
                tf = &AF_S;
            cv_text_in(0, 44, (int32_t)cw, tf, a, T_TEXT, T_SURF);
            if (b[0]) {
                char f[32];
                text_fit(f, sizeof f, b, &AF_M, (int32_t)cw - 32);
                cv_text_in(0, UI_HD ? 78 : 70, (int32_t)cw, &AF_M, f, T_MID, T_SURF);
            }
            cv_rect(20, UI_HD ? 120 : 102, (int32_t)cw - 40, 1, T_RAISE);
            cv_rrect(20, by, bw, bh_b, 7, T_RAISE, T_SURF);
            cv_key_hint(20 + HALF_UP(bw - kh_ink(KC_OCTDN, "NO")), by + HALF_UP(bh_b - KC_H), KC_OCTDN, "NO", 1, T_RAISE);
            cv_rrect(bx2, by, bw, bh_b, 7, T_THEME, T_SURF);
            {
                int32_t kx = bx2 + HALF_UP(bw - kh_ink(KC_OCTUP, "YES"));
                kx = cv_keycap(kx, by + HALF_UP(bh_b - KC_H), KC_OCTUP, T_INK, T_THEME, T_THEME);
                cv_text_on(kx + KH_GAP, by + HALF_UP(bh_b - KC_H) - 1, &AF_S, "YES", T_INK, T_THEME);
            }
            cv_oy = 0;
            cv_blit(dx, dy + y0);
        }
        lcd_sync();
        return;
    }
    cv_begin(DLG_W, DLG_H, T_BG);                     /* a SURF card: warning, the question, the detail, two buttons */
    if (ux.style)                                     /* LINE: no card, a 1 px rule round it */
        cv_rrect(0, 0, DLG_W, DLG_H, 8, T_RULE, T_BG);
    cv_rrect(!!ux.style, !!ux.style, DLG_W - 2 * !!ux.style, DLG_H - 2 * !!ux.style, 8 - !!ux.style, T_SURF,
             ux.style ? T_RULE : T_BG);
    GFX_HOOK_ALIGN(0, 0, DLG_W, 0, AL_H, "dialog icon centred");
    cv_icon_in(0, 12, DLG_W, 0, 16, ui.confirm == CF_CLEAR_MOTION ? ICON_X_MOTION_DEL : ICON_X_WARN, T_ACCENT, T_SURF);
    if (text_w(tf, a) > DLG_W - 16)
        tf = &AF_S;
    GFX_HOOK_ALIGN(0, 0, DLG_W, 0, AL_H, "dialog question centred");
    cv_text_in(0, 34, DLG_W, tf, a, T_TEXT, T_SURF);
    if (b[0]) {
        char f[32];
        text_fit(f, sizeof f, b, &AF_M, DLG_W - 16);    /* a name: free text (M: what is selected, as the question) */
        GFX_HOOK_ALIGN(0, 0, DLG_W, 0, AL_H, "dialog detail centred");
        cv_text_flags(ink_in(&AF_M, f, DLG_W), 55, &AF_M, f, T_MID, T_SURF, 8u | (f[str_len(f) - 1u] == ELLIPSIS));
    }
    cv_rrect(10, 80, 90, 26, 6, T_RAISE, T_SURF);     /* OCT-: NO */
    GFX_HOOK_ALIGN(10, 80, 100, 106, AL_HV | AL_N(2), "dialog button NO");
    cv_key_hint(10 + HALF_UP(90 - kh_ink(KC_OCTDN, "NO")), 80 + HALF_UP(26 - KC_H), KC_OCTDN, "NO", 1, T_RAISE);   /* (ink centred) */
    cv_rrect(108, 80, 90, 26, 6, T_THEME, T_SURF);    /* OCT+: YES (on the THEME fill: an INK keycap, THEME label) */
    {
        int32_t x = 108 + HALF_UP(90 - kh_ink(KC_OCTUP, "YES"));
        GFX_HOOK_ALIGN(108, 80, 198, 106, AL_HV | AL_N(2), "dialog button YES");
        x = cv_keycap(x, 80 + HALF_UP(26 - KC_H), KC_OCTUP, T_INK, T_THEME, T_THEME);
        cv_text_on(x + KH_GAP, 80 + HALF_UP(26 - KC_H) - 1, &AF_S, "YES", T_INK, T_THEME);
    }
    cv_blit(DLG_X + ox, DLG_Y + oy);
}

#if FELUCCA_UNLEASHED
/* Right-hand Balanced Telemetry in WIDE mode: top-right T1..T4 cards when full-panel (x=240..479, y=28..72)
 * + spacious lower-right 4-track mixer & status deck (x=243..477, y=78..foot_y-4). */
static void draw_wide_aux(void)
{
    static uint32_t prev_sig;
    static uint8_t meters[NTRK];
    uint32_t y0, h, c, sig;
    char hdr[32];
    if (!ul_view_wide() || ui.menu || ui.confirm || ui.layer || ui.uboot)
        return;
    y0 = (UI_HD && ui.home && ul_lay.card2_x == 0u && ul_lay.card2_h)
         ? (uint32_t)(ul_lay.card_y + ul_lay.card_h + 6u)
         : (ul_lay.graph_y ? (uint32_t)ul_lay.graph_y : (uint32_t)(Y_LABEL + CARD_H + 6u));
    if (UI_FOOT_Y <= y0 + 28u)
        return;
    h = UI_FOOT_Y - y0 - 4u;
    sig = y0 * 131u + h * 17u + (uint32_t)song.sel * 997u + (uint32_t)ul_lay.comp_page * 7919u +
          ((uint32_t)ul_home_knob_mode << 3) ^ (uint32_t)TSEL->p[P_LEVEL] ^
          ((uint32_t)TSEL->p[P_REL] << 7) ^ ((uint32_t)TSEL->p[P_REV] << 14) +
          (uint32_t)ui.home * 313u + (uint32_t)ui.page * 509u + (uint32_t)(ul_lay.card2_h > 0u) * 173u +
          (uint32_t)ui.trk_bank * 27449u + (uint32_t)perf_solo * 4099u + (uint32_t)song.rec * 92821u +
          (uint32_t)song.g[G_BPM] * 61u + ((uint32_t)(song.octave + 8) << 20) + ((uint32_t)song.playing << 24) +
          ((uint32_t)song.paused << 25) +
          ((song.playing || song.paused) ? ((uint32_t)(TSEL->seq_idx & 1023u) * 16381u) : 0u) +
          play_src_sig() * 131u + (uint32_t)TSEL->p[P_ROOT] * 19u + (uint32_t)TSEL->p[P_SCALE] * 37u +
          (uint32_t)song.g[G_CLOCK] * 83u + (uint32_t)song.g[G_SWING] * 193u + (uint32_t)UI_W * 65537u;
    for (c = 0; c < NTRK; c++) {
        int32_t max_m = UI_HD ? 60 : 52;
        int32_t m = (trk[c].p[P_MUTE] || part_off(c)) ? 0 : trk[c].peak * max_m / 32768;
        if (m > max_m) m = max_m;
        if (m < (int32_t)meters[c] - 2) m = (int32_t)meters[c] - 2;
        meters[c] = (uint8_t)(m < 0 ? 0 : m);
        sig = (sig * 33u) ^ (uint32_t)(trk[c].p[P_LEVEL] + (trk[c].eng_req << 8) + (trk[c].p[P_MUTE] << 16) +
              (part_off(c) << 17) + (meters[c] << 18) + (trk[c].preset << 24) + ((uint32_t)trk[c].p[P_PAN] & 0x7Fu));
    }
    if (!ui.force && sig == prev_sig)
        return;
    prev_sig = sig;
    if (UI_HD) {
        uint32_t ax = ul_aux_x(), aw = ul_aux_w();
        if (ui.home && ul_lay.card2_h && ul_lay.card2_x == 0u) {
            /* v5.48 Top-Right Universal Quick-Sculpt + HOME Mode Toggle Strip */
            static const uint32_t QPID[3] = { P_LEVEL, P_REL, P_REV };
            static const char *const QLBL[3] = { "LVL", "REL", "REV" };
            static const char *const MLBL[3] = { "8 ENG", "4+4", "MIX" };
            static const char *const MSUB[3] = { "E1..E8", "PERF", "T1..4" };
            uint32_t cy = ul_lay.card_y ? ul_lay.card_y : 42u, ch = card_h();
            uint32_t rx_half = UI_W / 2u;
            draw_gaps_at(rx_half, cy, ch);
            for (c = 0; c < 3u; c++) {
                const param_desc_t *qd = track_desc(TSEL, QPID[c]);
                int16_t qv = TSEL->p[QPID[c]];
                char qb[12];
                const char *qu = "";
                int32_t gw = 78, fx;
                param_format(qd, qv, qb, &qu);
                fx = clamp((int32_t)RATIO(qd, qv), 0, 1000) * gw / 1000;
                cv_begin(92u, ch, T_BG);
                cv_rrect(0, 0, 92, (int32_t)ch, 6, T_SURF, T_BG);
                cv_rect(6, 2, 80, 3, T_THEME);
                cv_text_on(7, 8, &AF_S, QLBL[c], T_MID, T_SURF);
                cv_free_text(7, 30, &AF_M, qb, T_TEXT, T_SURF, 78);
                cv_rrect(7, (int32_t)ch - 11, gw, 5, 2, ux.style ? T_LINE : T_BG, T_SURF);
                cv_rrect(7, (int32_t)ch - 11, fx < 3 ? 3 : fx, 5, 2, T_THEME, T_BG);
                cv_blit(rx_half + 6u + c * 98u, cy);
            }
            /* Card 3: Mode Switch Pill (8 ENG / 4+4 / MIX) */
            cv_begin(92u, ch, T_BG);
            cv_rrect(0, 0, 92, (int32_t)ch, 6, ux_mix(T_SURF, T_ACCENT, 22), T_BG);
            cv_rect(6, 2, 80, 3, T_ACCENT);
            cv_text_on(7, 8, &AF_S, "HOME", T_ACCENT, ux_mix(T_SURF, T_ACCENT, 22));
            cv_free_text(7, 30, &AF_M, MLBL[ul_home_knob_mode % 3u], T_TEXT, ux_mix(T_SURF, T_ACCENT, 22), 78);
            cv_text_on(7, 54, &AF_S, MSUB[ul_home_knob_mode % 3u], T_MID, ux_mix(T_SURF, T_ACCENT, 22));
            cv_blit(rx_half + 6u + 3u * 98u, cy);
        } else if (!ul_lay.card2_h) {
            uint32_t cy = ul_lay.card_y ? ul_lay.card_y : 42u, ch = card_h();
            uint32_t rx_half = UI_W / 2u;
            draw_gaps_at(rx_half, cy, ch);
            for (c = 0; c < 4u; c++) {
                uint32_t ti = ui_bank_trk(c);
                int sel = ti == song.sel, muted = trk[ti].p[P_MUTE] || part_off(ti);
                uint16_t tc = muted ? T_DIM : T_TRK(ti);
                const char *en = ENGINES[trk[ti].eng_req % NENGINES]->name;
                char lb[6];
                int32_t lv = clamp(trk[ti].p[P_LEVEL], 0, 127), gw = 78, fx = lv * gw / 127;
                lb[0] = 'T'; lb[1] = (char)('1' + ti); lb[2] = 0;
                cv_begin(92u, ch, T_BG);
                cv_rrect(0, 0, 92, (int32_t)ch, 6, T_SURF, T_BG);
                if (!muted)
                    cv_rect(6, 2, 80, 3, tc);
                cv_text_on(7, 8, &AF_S, lb, sel ? T_ACCENT : tc, T_SURF);
                if (muted)
                    cv_text_r(85, 8, &AF_S, part_off(ti) ? "OFF" : "M", T_DIM, T_SURF);
                cv_free_text(7, 32, &AF_S, en, muted ? T_DIM : T_TEXT, T_SURF, 78);
                cv_rrect(7, (int32_t)ch - 11, gw, 5, 2, ux.style ? T_LINE : T_BG, T_SURF);
                cv_rrect(7, (int32_t)ch - 11, fx < 3 ? 3 : fx, 5, 2, tc, T_BG);
                cv_blit(rx_half + 6u + c * 98u, cy);
            }
        }
        cv_begin(aw, h, T_BG);
        cv_rrect(0, 0, (int32_t)aw, (int32_t)h, 6, T_SURF, T_BG);
        if (ul_lay.card2_h) {
            const char *ct = ui.home ? (ul_home_knob_mode == UL_HOME_8ENG ? "E5..E8" :
                                        (ul_home_knob_mode == UL_HOME_4P4 ? "4+4 PERF" : "MIXER LEVELS"))
                                     : (ul_lay.comp_page < NPAGES ? PAGES[ul_lay.comp_page].title : "COMPANION");
            str_cpy(hdr, ui.home ? "CONSOLE · K5-8: " : "[ARP]+K1..4: ", sizeof hdr);
            str_cpy(hdr + str_len(hdr), ct, sizeof hdr - str_len(hdr));
        } else {
            str_cpy(hdr, "8-TRACK LIVE CONSOLE", sizeof hdr);
        }
        cv_free_text(10, 6, &AF_S, hdr, T_THEME, T_SURF, (int32_t)aw - 106);
        {
            char rt[16];
            rt[0] = 'T'; rt[1] = (char)('1' + (song.sel % NTRK)); rt[2] = ' ';
            str_cpy(rt + 3, TSEL->p[P_VOICE] == V_UNISON ? "UNI" : (TSEL->p[P_VOICE] ? "MONO" : "POLY"), sizeof rt - 3);
            cv_text_r((int32_t)aw - 10, 6, &AF_S, rt, T_ACCENT, T_SURF);
        }
        cv_rect(8, 29, (int32_t)aw - 16, 1, T_RAISE);
        {
            uint32_t footer_sp = h >= 390u ? 48u : 28u;
            uint32_t row_pitch = (h - 34u - footer_sp) / NTRK;
            if (row_pitch > 42u) row_pitch = 42u;
            if (row_pitch < 28u) row_pitch = 28u;
            for (c = 0; c < NTRK; c++) {
                int32_t ry = 33 + (int32_t)(c * row_pitch);
                int32_t rh = (int32_t)row_pitch - 2;
                int sel = (c == song.sel);
                int off = part_off(c);
                int muted = (trk[c].p[P_MUTE] != 0) || off;
                int solo = !off && (((perf_solo >> c) & 1u) != 0u);
                int armed = !off && (((song.rec >> c) & 1u) != 0u);
                uint16_t tc = muted ? T_DIM : T_TRK(c);
                uint16_t rbg = sel ? T_RAISE : T_BG;
                uint16_t st_bg, st_fg;
                const char *st_s;
                char tag[4] = {'T', (char)('1' + c), 0, 0};
                const char *en = ENGINES[trk[c].eng_req % NENGINES]->name;
                int32_t rw_in = (int32_t)aw - 16;
                cv_rrect(8, ry, rw_in, rh, 5, rbg, T_SURF);
                cv_rect(9, ry + 4, 3, rh - 8, sel ? T_ACCENT : tc);
                /* Row 1: Track badge, Engine name, Status pill, Level bar, Peak meter */
                cv_rrect(16, ry + 3, 28, 16, 3, sel ? tc : T_SURF, rbg);
                cv_text_in(16, ry + 3 + CAP_IN(S, 16), 28, &AF_S, tag, sel ? T_INK : tc, sel ? tc : T_SURF);
                cv_free_text(49, ry + 1, &AF_S, en, muted ? T_DIM : T_TEXT, rbg, 108);
                if (off) {
                    st_s = "OFF"; st_bg = T_SURF; st_fg = T_DIM;
                } else if (trk[c].p[P_MUTE]) {
                    st_s = "MUTE"; st_bg = T_WARN; st_fg = T_INK;
                } else if (solo) {
                    st_s = "SOLO"; st_bg = T_ACCENT; st_fg = T_INK;
                } else if (armed) {
                    st_s = song.playing ? "REC" : "ARM"; st_bg = T_REC; st_fg = T_INK;
                } else {
                    st_s = "ON"; st_bg = tc; st_fg = T_INK;
                }
                cv_rrect(161, ry + 3, 42, 16, 3, st_bg, rbg);
                cv_text_in(161, ry + 3 + CAP_IN(S, 16), 42, &AF_S, st_s, st_fg, st_bg);
                /* Level bar */
                cv_rrect(209, ry + 7, 94, 7, 2, T_SURF, rbg);
                {
                    int32_t lv_w = clamp(trk[c].p[P_LEVEL], 0, 127) * 94 / 127;
                    if (lv_w > 0)
                        cv_rrect(209, ry + 7, lv_w < 3 ? 3 : lv_w, 7, 2, tc, T_SURF);
                }
                /* Peak meter */
                cv_rrect(309, ry + 7, 60, 7, 2, T_SURF, rbg);
                if (meters[c] > 0)
                    cv_rrect(309, ry + 7, meters[c] < 3 ? 3 : (int32_t)meters[c], 7, 2, T_ACCENT, T_SURF);
                /* Row 2: FULL Preset Name + Pan bar + Pan text */
                if (rh >= 34) {
                    char sname[UL_PNAME_MAX], info[16];
                    int32_t pan = clamp(trk[c].p[P_PAN], -64, 63);
                    int32_t p_cx = 309, p_hw = 19, p_dx = pan * p_hw / 64;
                    sound_name(&trk[c], sname);
                    cv_free_text(49, ry + 19, &AF_S, sname[0] ? sname : "INIT", muted ? T_DIM : T_MID, rbg, 232);
                    /* Pan center-zero bar */
                    cv_rrect(p_cx - p_hw, ry + 25, p_hw * 2 + 1, 5, 2, T_SURF, rbg);
                    cv_rect(p_cx, ry + 24, 1, 7, T_DIM);
                    if (p_dx < 0)
                        cv_rect(p_cx + p_dx, ry + 25, -p_dx, 5, muted ? T_DIM : tc);
                    else if (p_dx > 0)
                        cv_rect(p_cx + 1, ry + 25, p_dx, 5, muted ? T_DIM : tc);
                    if (muted)
                        str_cpy(info, part_off(c) ? "OFF" : "MUTE", sizeof info);
                    else if (pan == 0)
                        str_cpy(info, "C", sizeof info);
                    else {
                        info[0] = pan < 0 ? 'L' : 'R';
                        fmt_int(info + 1, pan < 0 ? -pan : pan);
                    }
                    cv_text_r(370, ry + 19, &AF_S, info, muted ? T_DIM : T_MID, rbg);
                }
            }
            if (h >= 390u) {
                static const char *const ROOT_NM[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
                char ps_s[24], sc_s[28], st_s[24];
                uint32_t ps = play_src_active();
                uint32_t sc_idx = (uint32_t)clamp(TSEL->p[P_SCALE], 0, TP[P_SCALE].max);
                const char *sc_nm = TP[P_SCALE].names ? TP[P_SCALE].names[sc_idx] : "";
                const char *clk_nm = GP[G_CLOCK].names ? GP[G_CLOCK].names[song.g[G_CLOCK] % 3] : "";
                int32_t sy_b = (int32_t)h - 46;
                cv_rect(8, sy_b, (int32_t)aw - 16, 1, T_RAISE);
                str_cpy(ps_s, "PLAY: ", sizeof ps_s);
                str_cpy(ps_s + 6, play_src_name(ps), sizeof ps_s - 6);
                cv_text_on(10, sy_b + 3, &AF_S, ps_s, song.playing ? T_ACCENT : T_THEME, T_SURF);
                str_cpy(sc_s, ROOT_NM[(uint32_t)clamp(TSEL->p[P_ROOT], 0, 11) % 12u], sizeof sc_s);
                str_cpy(sc_s + str_len(sc_s), " ", sizeof sc_s - str_len(sc_s));
                str_cpy(sc_s + str_len(sc_s), sc_nm, sizeof sc_s - str_len(sc_s));
                cv_free_text(146, sy_b + 3, &AF_S, sc_s, T_TEXT, T_SURF, 130);
                cv_text_r((int32_t)aw - 10, sy_b + 3, &AF_S, clk_nm, T_MID, T_SURF);
                str_cpy(st_s, "OCT ", sizeof st_s);
                fmt_int(st_s + 4, song.octave);
                str_cpy(st_s + str_len(st_s), "  SWG ", sizeof st_s - str_len(st_s));
                fmt_int(st_s + str_len(st_s), song.g[G_SWING]);
                str_cpy(st_s + str_len(st_s), "%", sizeof st_s - str_len(st_s));
                cv_text_on(10, sy_b + 23, &AF_S, st_s, T_MID, T_SURF);
                if (song.playing || song.paused) {
                    char sb[24];
                    uint32_t sl_a = seq_eff_len(TSEL);
                    uint32_t si_a = (uint32_t)(TSEL->seq_idx % sl_a);
                    str_cpy(sb, song.paused ? "PAUSE ST " : "PLAY ST ", sizeof sb);
                    fmt_int(sb + str_len(sb), (int32_t)si_a + 1);
                    str_cpy(sb + str_len(sb), "/", sizeof sb - str_len(sb));
                    fmt_int(sb + str_len(sb), (int32_t)sl_a);
                    cv_text_r((int32_t)aw - 10, sy_b + 23, &AF_S, sb, song.paused ? T_WARN : T_ACCENT, T_SURF);
                } else {
                    cv_text_r((int32_t)aw - 10, sy_b + 23, &AF_S, "800x600 HD", T_DIM, T_SURF);
                }
            }
        }
        cv_blit(ax, (uint32_t)y0);
        return;
    }
    if (!ul_lay.card2_h) {
        uint32_t cy = ul_lay.card_y ? ul_lay.card_y : Y_LABEL, ch = card_h();
        draw_gaps_at(240u, cy, ch);
        for (c = 0; c < 4u; c++) {
            uint32_t ti = ui_bank_trk(c);
            int sel = ti == song.sel, muted = trk[ti].p[P_MUTE] || part_off(ti);
            uint16_t tc = muted ? T_DIM : T_TRK(ti);
            const char *en = ENGINES[trk[ti].eng_req % NENGINES]->name;
            char lb[6], val[8];
            int32_t lv = clamp(trk[ti].p[P_LEVEL], 0, 127), gw = COL_W - 10, fx = lv * gw / 127;
            lb[0] = 'T'; lb[1] = (char)('1' + ti); lb[2] = 0;
            cv_begin(COL_W, ch, T_BG);
            cv_rrect(0, 0, COL_W, (int32_t)ch, 4, T_SURF, T_BG);
            if (!muted)
                cv_rect(4, 1, COL_W - 8, 2, tc);
            cv_text_on(5, 4, &AF_S, lb, sel ? T_ACCENT : tc, T_SURF);
            if (muted)
                cv_text_r(COL_W - 4, 4, &AF_S, part_off(ti) ? "OFF" : "M", T_DIM, T_SURF);
            cv_free_text(5, 17, &AF_S, en, muted ? T_DIM : T_TEXT, T_SURF, COL_W - 10);
            cv_rrect(5, (int32_t)ch - 7, gw, 3, 1, ux.style ? T_LINE : T_BG, T_SURF);
            cv_rrect(5, (int32_t)ch - 7, fx < 3 ? 3 : fx, 3, 1, tc, T_BG);
            (void)val;
            cv_blit(240u + (uint32_t)CARD_X(c), cy);
        }
    }
    cv_begin(234, h, T_BG);
    cv_rrect(0, 0, 234, (int32_t)h, 5, T_SURF, T_BG);
    if (ul_lay.card2_h) {
        const char *ct = ui.home ? (home_levels() ? "HOME KNOBS" : "MIXER LEVELS")
                                 : (ul_lay.comp_page < NPAGES ? PAGES[ul_lay.comp_page].title : "COMPANION");
        str_cpy(hdr, "[ARP]+K1..4: ", sizeof hdr);
        str_cpy(hdr + str_len(hdr), ct, sizeof hdr - str_len(hdr));
    } else {
        str_cpy(hdr, "LIVE TRACKS & MIX", sizeof hdr);
    }
    cv_free_text(8, 5, &AF_S, hdr, T_THEME, T_SURF, 168);
    {
        char rt[16];
        rt[0] = 'T'; rt[1] = (char)('1' + (song.sel % NTRK)); rt[2] = ' ';
        str_cpy(rt + 3, TSEL->p[P_VOICE] == V_UNISON ? "UNI" : (TSEL->p[P_VOICE] ? "MONO" : "POLY"), sizeof rt - 3);
        cv_text_r(226, 5, &AF_S, rt, T_ACCENT, T_SURF);
    }
    cv_rect(6, 20, 222, 1, T_RAISE);
    {
        uint32_t footer_sp = h >= 180u ? 64u : (h >= 140u ? 28u : 4u);
        uint32_t row_h = (h - 24u - footer_sp) / NTRK;
        if (row_h > 34u) row_h = 34u;
        for (c = 0; c < NTRK; c++) {
            int32_t ry = 24 + (int32_t)(c * row_h);
            int sel = c == song.sel, muted = trk[c].p[P_MUTE] || part_off(c);
            uint16_t tc = muted ? T_DIM : T_TRK(c);
            char tag[8];
            const char *en = ENGINES[trk[c].eng_req % NENGINES]->name;
            tag[0] = 'T';
            tag[1] = (char)('1' + c);
            tag[2] = 0;
            cv_rrect(8, ry + 2, 18, 13, 3, sel ? tc : T_RAISE, T_SURF);
            cv_text_in(8, ry + 3, 18, &AF_S, tag, sel ? T_INK : tc, sel ? tc : T_RAISE);
            cv_free_text(30, ry + 3, &AF_S, en, muted ? T_DIM : T_TEXT, T_SURF, 62);
            cv_rrect(96, ry + 5, 76, 6, 2, T_BG, T_SURF);
            {
                int32_t lv_w = clamp(trk[c].p[P_LEVEL], 0, 127) * 76 / 127;
                if (lv_w > 0)
                    cv_rrect(96, ry + 5, lv_w < 3 ? 3 : lv_w, 6, 2, tc, T_BG);
            }
            cv_rrect(176, ry + 5, 50, 6, 2, T_BG, T_SURF);
            if (meters[c] > 0)
                cv_rrect(176, ry + 5, meters[c] < 3 ? 3 : (int32_t)meters[c], 6, 2, T_ACCENT, T_BG);
            if (row_h >= 30u) {
                char sname[UL_PNAME_MAX], info[16];
                int32_t pan = clamp(trk[c].p[P_PAN], -64, 63);
                sound_name(&trk[c], sname);
                cv_free_text(30, ry + 17, &AF_S, sname[0] ? sname : "--", muted ? T_DIM : T_MID, T_SURF, 155);
                if (muted)
                    str_cpy(info, part_off(c) ? "OFF" : "MUTE", sizeof info);
                else if (pan == 0)
                    str_cpy(info, "C", sizeof info);
                else {
                    info[0] = pan < 0 ? 'L' : 'R';
                    fmt_int(info + 1, pan < 0 ? -pan : pan);
                }
                cv_text_r(226, ry + 17, &AF_S, info, muted ? T_DIM : T_MID, T_SURF);
            }
        }
        if (h >= 180u) {
            static const char *const ROOT_NM[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
            char ps_s[24], sc_s[24];
            uint32_t ps = play_src_active();
            uint32_t sc_idx = (uint32_t)clamp(TSEL->p[P_SCALE], 0, TP[P_SCALE].max);
            const char *sc_nm = TP[P_SCALE].names ? TP[P_SCALE].names[sc_idx] : "";
            const char *clk_nm = GP[G_CLOCK].names ? GP[G_CLOCK].names[song.g[G_CLOCK] % 3] : "";
            cv_rect(6, (int32_t)h - 62, 222, 1, T_RAISE);
            str_cpy(ps_s, "PLAY: ", sizeof ps_s);
            str_cpy(ps_s + 6, play_src_name(ps), sizeof ps_s - 6);
            cv_text_on(8, (int32_t)h - 56, &AF_S, ps_s, song.playing ? T_ACCENT : T_THEME, T_SURF);
            cv_text_r(226, (int32_t)h - 56, &AF_S, "HOLD [PLAY] SRC", T_DIM, T_SURF);
            str_cpy(sc_s, ROOT_NM[(uint32_t)clamp(TSEL->p[P_ROOT], 0, 11) % 12u], sizeof sc_s);
            str_cpy(sc_s + str_len(sc_s), " ", sizeof sc_s - str_len(sc_s));
            str_cpy(sc_s + str_len(sc_s), sc_nm, sizeof sc_s - str_len(sc_s));
            cv_free_text(8, (int32_t)h - 42, &AF_S, sc_s, T_MID, T_SURF, 130);
            cv_text_r(226, (int32_t)h - 42, &AF_S, clk_nm, T_MID, T_SURF);
        }
        if (h >= 140u) {
            char st[24];
            cv_rect(6, (int32_t)h - 26, 222, 1, T_RAISE);
            str_cpy(st, "OCT ", sizeof st);
            fmt_int(st + 4, song.octave);
            cv_text_on(8, (int32_t)h - 19, &AF_S, st, T_MID, T_SURF);
            cv_text_r(226, (int32_t)h - 19, &AF_S, "480x360", T_MID, T_SURF);
        }
    }
    cv_blit(243, (uint32_t)y0);
}
#include "unleashed/lote16/ul_help.c"
#endif

/* the stored STYLE (ui_style: the menu, a settings import, a restore) into gfx.c's copy: the tokens again, all redrawn */
static void style_apply(void)
{
    if (ui_style > ST_LINE)                             /* 2, the retired PIXEL: LINE; unknown: FLAT */
        ui_style = ui_style == 2u ? ST_LINE : ST_FLAT;
    if (ux.style != ui_style) {
        ux.style = ui_style;
        palette_apply();
        ui.force = 1;
    }
}

static void ui_draw_page(uint32_t counting);
static void ui_draw(void)
{
    static uint8_t counting;
    style_apply();
    ui.frame++;
    if (counting != (uint8_t)seq_counting()) {          /* a count-in began or ended: the page drawn again after it */
        counting = (uint8_t)seq_counting();
        ui.force = 1;
    }
    if (!scr_frame())                                   /* MENU > SCREEN OFF: dark (or waking), nothing drawn */
        return;
    ui_draw_page(counting);
#if FELUCCA_UNLEASHED
    {
        uint32_t h = ul_ws_telem_state_hash();
        if (h != ul_ws_telem.hash) {
            ul_ws_telem.hash = h;
            ul_ws_telem.dirty = 1u;
        }
    }
#endif
    scr_shown();
}
static void ui_draw_page(uint32_t counting)
{
#if FELUCCA_UNLEASHED
    ul_lay_sync();
#endif
    if (ui.uboot) {
        draw_uboot();
        draw_head();
        return;
    }
    if (ui.menu) {
        draw_menu();
        ui.force = 0;
        return;
    }
    if (counting && !ui.confirm && !name_on()) {        /* the count-in: over the page (and a layer) */
        draw_countin();
        draw_head();
        return;
    }
    if (ui.confirm) {                                   /* the OCT- / OCT+ dialog */
        if (ui.force) {
            draw_confirm();
            ui.force = 0;
        }
        draw_head();                                    /* recording remains visible over confirmations */
        return;
    }
    if (name_on()) {                                    /* NAME: a user preset's or a project's (ui_name.c) */
        name_draw();
        return;
    }
#if FELUCCA_UNLEASHED
    if (ul_help_on()) {
        static uint32_t prev_hsig;
        uint32_t hsig = (uint32_t)ul_help_tab * 131u + (uint32_t)song.sel * 997u +
                        (uint32_t)TSEL->eng_req * 7919u + (uint32_t)ui.page * 313u +
                        (uint32_t)ui.home * 17u + (uint32_t)UI_W * 65537u + (uint32_t)UI_H * 257u;
        if (ui.force || hsig != prev_hsig) {
            prev_hsig = hsig;
            ul_help_draw();
        }
        ui.force = 0;
        return;
    }
#endif
    if (ui.layer) {                                     /* a layer's map over the page (ui_layer.c) */
        if (ui.force)
            draw_frame();
        draw_head();
#if FELUCCA_UNLEASHED
        ul_ws_row2_drawn = 0u;
#endif
        draw_layer();
#if FELUCCA_UNLEASHED
        if (!ul_ws_row2_drawn)
            ul_ws_telem_clear_row2();
#endif
        if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {
            str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
            ui.msg2[0] = 0;
            ui.msg_t = 60;
        }
        if (ui.hot_t)
            ui.hot_t--;
        if (ui.bpm_t)
            ui.bpm_t--;
        ui.force = 0;
        return;
    }
    if (!ui.home && !page_visible(ui.page)) {          /* an OP page of a track that is not DIGITAL (without
                                                         * FELUCCA_FM4: any track): EDIT 1 */
        ui.page = (uint8_t)page_first(FAM_EDIT);
        page_entered();
    }
    cursor_fix();
    if (ui.force)
        draw_frame();
    felucca_dbg.stage = 3;
    draw_head();
    felucca_dbg.stage = 4;
    draw_columns();
    felucca_dbg.stage = 5;
    draw_graph();
#if FELUCCA_UNLEASHED
    if (!ul_view_full_panel_graph())
        draw_wide_aux();
    if (ul_view_wide()) {
        uint32_t hh = (uint32_t)UI_HEAD_H;
        uint32_t div_h = (ul_view_full_panel_graph() && graph_y() > hh + 4u)
                         ? (graph_y() - hh - 4u) : (UI_FOOT_Y - hh - 4u);
        lcd_fill(UI_W / 2u - 1u, hh + 2u, 1, div_h, ux.style ? T_RULE : T_LINE);
    }
#endif
    if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {     /* the second message (ui_notices) */
        str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
        ui.msg2[0] = 0;
        ui.msg_t = 60;
    }
    if (ui.bpm_t)
        ui.bpm_t--;
    if (ui.hot_t)
        ui.hot_t--;
    if (ui.help_t)
        ui.help_t--;
    felucca_dbg.stage = 6;
    draw_foot();
    ui.force = 0;
}
