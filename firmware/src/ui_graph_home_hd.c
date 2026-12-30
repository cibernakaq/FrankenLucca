/* SPDX-License-Identifier: GPL-3.0-only */
/* Extracted from ui_graph.c (Ola R7): HOME, tracks & HD transport bar drawers. */
#ifndef FL_UI_GRAPH_HOME_HD_C
#define FL_UI_GRAPH_HOME_HD_C

static void draw_tracks(void)
{
    uint32_t c, sk = strip_kind() == SK_TRK;
#if FELUCCA_UNLEASHED
    int hd = !sk && ul_is_hd();
    uint32_t col_w = hd ? ul_card_w() : (uint32_t)CARD_W;
#else
    int hd = 0;
    uint32_t col_w = (uint32_t)CARD_W;
#endif
    if (ui.force) {                                  /* the BG beside the columns only, they cover the rest (#181: */
        draw_gaps(graph_y(), graph_h());             /* the whole panel cleared first flashed on every sound load and
                                                      * track change); LINE: divided as the cards above */
        for (c = 0; c < 4u; c++)
            ts.meter[c] = 0;
    }
    for (c = 0; c < 4u; c++) {
        uint32_t ti = ui_bank_trk(c);
        track_t *t = &trk[ti];
        uint32_t sel = ti == song.sel, lvl = trk_level(ti), mute = t->p[P_MUTE] != 0, lit = (uint32_t)midi_lit(ti);
#if FELUCCA_UNLEASHED
        uint32_t poff = (uint32_t)part_off(ti);
        uint32_t ti2 = ti ^ 4u;
        const track_t *t2 = &trk[ti2];
        uint32_t blit_x = UIG_GX + (hd ? (uint32_t)ul_card_x(c) : (uint32_t)CARD_X(c));
#else
        uint32_t poff = 0u;
        uint32_t blit_x = UIG_GX + (uint32_t)CARD_X(c);
#endif
        uint32_t arm = poff ? 0u : ((song.rec >> ti) & 1u), st = poff ? 4u : arm ? (song.playing ? 1u : 2u) : mute ? 3u : 0u, sig;
        uint32_t hot = sel && ui.hot_t && !poff ? ui.hot_col + 1u : 0u;
        int32_t pk = t->peak, m, pan = clamp(t->p[P_PAN], -64, 63), rv = clamp(t->p[P_REV], 0, 127);
        uint16_t vc = (mute || poff) ? T_DIM : T_THEME;
        char b[UL_PNAME_MAX];
        t->peak = 0;
        trk_short_name(ti, b);
        m = (mute || poff) ? 0 : meter_px(pk);
        if (m < ts.meter[c] - 1)
            m = ts.meter[c] - 1;                     /* falls ~2 dB a frame */
        ts.meter[c] = (uint8_t)(m < 0 ? 0 : m);
        sig = str_hash(1u + sel + st * 2u + (mute && arm) * 16u + hot * 32u + poff * 64u + (uint32_t)hd * 256u, b) + lvl * 7919u +
              ts.meter[c] * 131u + (uint32_t)(pan + 128) * 104729u + (uint32_t)rv * 1299709u + mute * 3u + sk * 0x9E37u +
              lit * 15485863u + ti * 2654435761u;
#if FELUCCA_UNLEASHED
        if (hd)
            sig ^= ((uint32_t)t2->p[P_LEVEL] << 8) ^ ((uint32_t)t2->p[P_MUTE] << 16) ^
                   ((uint32_t)(t2->eng_req % NENGINES) << 20) ^ ((uint32_t)(ti2 == song.sel) << 28);
#endif
        if (!ui.force && sig == ts.col[c])
            continue;
        ts.col[c] = sig;
        if (sk) {
            track_strip(c, sel, st, mute || poff, arm, hot, lvl, b, lit);
            continue;
        }
        cv_begin(col_w, graph_h(), T_BG);
        cv_oy = 0;
        cv_rrect(0, 0, (int32_t)col_w, (int32_t)graph_h(), hd ? 6 : 5, T_SURF, T_BG);
#if FELUCCA_UNLEASHED
        if (!mute && !poff) {
            vc = T_TRK(ti);
            cv_rect(4, 1, (int32_t)col_w - 8, hd ? 3 : 2, vc);
        }
        if (hd) {
            char b2[UL_PNAME_MAX], lb2[8], v[12];
            int32_t gh = (int32_t)graph_h();
            int32_t kb_x = 12, kb_y = 76;
            int32_t m_h = 80, m_fill = ts.meter[c] * (m_h - 2) / (TS_MH - 2);
            uint16_t pc = hot == 2u ? T_ACCENT : vc, rc = hot == 3u ? T_ACCENT : vc;
            cv_icon_on(6, 10, 16, trk_icon(ti, sel), poff ? T_DIM : lit ? (sel ? T_TEXT : T_ACCENT) : sel ? T_ACCENT : T_MID, T_SURF);
            if (st == 4u) {
                cv_rrect((int32_t)col_w - 38, 10, 32, 16, 3, T_RAISE, T_SURF);
                cv_text_in((int32_t)col_w - 38, 10 + CAP_IN(S, 16), 32, &AF_S, "OFF", T_DIM, T_RAISE);
            } else if (st == 1u || st == 2u) {
                cv_keycap((int32_t)col_w - 6 - kc_w(st == 1u ? KC_REC : KC_ARM), 10,
                          st == 1u ? KC_REC : KC_ARM, st == 1u ? T_REC : T_ACCENT, T_INK, T_SURF);
            } else if (st) {
                cv_keycap((int32_t)col_w - 6 - kc_w(KC_MUTE), 10, KC_MUTE, hot == 4u ? T_ACCENT : T_KEY, T_INK, T_SURF);
            }
            if (mute && arm && !poff)
                cv_keycap(6, 32, KC_MUTE, hot == 4u ? T_ACCENT : T_KEY, T_INK, T_SURF);
            else
                cv_free_text(6, 32, &AF_S, b, (mute || poff) ? T_DIM : sel ? T_TEXT : T_MID, T_SURF, (int32_t)col_w - 12);

            cv_text_in(6, 56, 46, &AF_S, "LVL", T_DIM, T_SURF);
            knob(kb_x, kb_y, KNOB_BIG_R, KNOB_BIG_COV, KNOB_BIG_ANG, (int32_t)lvl, 0, 127, hot == 1u ? T_ACCENT : vc);
            if (lvl) {
                int32_t d = ul_level_db10((int32_t)lvl);
                fmt_int(v, (d + (d < 0 ? -5 : 5)) / 10);
                cv_text_in(kb_x, kb_y + KNOB_BIG_R + 6, 2 * KNOB_BIG_R, &AF_S, "dB", T_DIM, T_SURF);
            } else {
                str_cpy(v, "OFF", sizeof v);
            }
            cv_text_in(kb_x, kb_y + CAP_IN(S, 2 * KNOB_BIG_R), 2 * KNOB_BIG_R, &AF_S, v,
                       hot == 1u ? T_ACCENT : lvl ? vc : T_DIM, T_SURF);
            cv_rrect(68, 70, 8, m_h, 3, T_RAISE, T_SURF);
            if (m_fill > 0)
                cv_rrect(68, 70 + m_h - 1 - m_fill, 8, m_fill + 1, m_fill >= 4 ? 2 : 0, vc, T_RAISE);

            /* PAN & REV in cleanly separated 42px columns (2..44 and 48..90) */
            cv_text_in(2, 168, 42, &AF_S, "PAN", T_DIM, T_SURF);
            cv_text_in(48, 168, 42, &AF_S, "REV", T_DIM, T_SURF);
            knob(23 - KNOB_SMALL_R, 190, KNOB_SMALL_R, KNOB_SMALL_COV, KNOB_SMALL_ANG, pan, -64, 63, pc);
            knob(69 - KNOB_SMALL_R, 190, KNOB_SMALL_R, KNOB_SMALL_COV, KNOB_SMALL_ANG, rv, 0, 127, rc);
            v[0] = '+';
            fmt_int(pan > 0 ? v + 1 : v, pan * 100 / (pan > 0 ? 63 : 64));
            cv_text_in(2, 214, 42, &AF_S, v, pc, T_SURF);
            fmt_int(v, (rv * 100 + 63) / 127);
            cv_text_in(48, 214, 42, &AF_S, v, rc, T_SURF);

            /* Companion bank track card (T5..T8 / T1..T4) so all 8 tracks render cleanly */
            if (gh >= 340) {
                int32_t cy2 = 248, ch2 = gh - cy2 - 8;
                int m2 = (t2->p[P_MUTE] != 0) || part_off(ti2);
                uint16_t c2 = m2 ? T_DIM : T_TRK(ti2);
                int32_t lv2 = clamp(t2->p[P_LEVEL], 0, 127), fw2 = lv2 * ((int32_t)col_w - 20) / 127;
                int32_t pan2 = clamp(t2->p[P_PAN], -64, 63), rv2 = clamp(t2->p[P_REV], 0, 127);
                cv_rrect(5, cy2, (int32_t)col_w - 10, ch2, 4, T_BG, T_SURF);
                lb2[0] = 'T'; lb2[1] = (char)('1' + ti2); lb2[2] = 0;
                cv_text_on(10, cy2 + 6, &AF_S, lb2, c2, T_BG);
                cv_text_r((int32_t)col_w - 10, cy2 + 6, &AF_S, part_off(ti2) ? "OFF" : m2 ? "MUTE" : "ON",
                          m2 ? T_DIM : T_ACCENT, T_BG);
                trk_short_name(ti2, b2);
                cv_free_text(10, cy2 + 30, &AF_S, b2, m2 ? T_DIM : T_TEXT, T_BG, (int32_t)col_w - 20);
                cv_rrect(10, cy2 + 58, (int32_t)col_w - 20, 8, 2, T_RAISE, T_BG);
                if (fw2 > 0)
                    cv_rrect(10, cy2 + 58, fw2 < 3 ? 3 : fw2, 8, 2, c2, T_RAISE);
                fmt_int(v, (lv2 * 100 + 63) / 127);
                str_cpy(v + str_len(v), "%", 2);
                cv_text_on(10, cy2 + 76, &AF_S, "LVL", T_DIM, T_BG);
                cv_text_r((int32_t)col_w - 10, cy2 + 76, &AF_S, v, T_TEXT, T_BG);
                if (ch2 >= 132) {
                    v[0] = pan2 == 0 ? 'C' : (pan2 < 0 ? 'L' : 'R');
                    if (pan2 == 0) v[1] = 0; else fmt_int(v + 1, pan2 < 0 ? -pan2 : pan2);
                    cv_text_on(10, cy2 + 102, &AF_S, v, T_MID, T_BG);
                    str_cpy(v, "R:", 3);
                    fmt_int(v + 2, (rv2 * 100 + 63) / 127);
                    cv_text_r((int32_t)col_w - 10, cy2 + 102, &AF_S, v, T_MID, T_BG);
                }
            }
            cv_oy = 0;
            cv_blit(blit_x, graph_y());
            continue;
        }
#endif
        cv_icon_on(4, 5, 16, trk_icon(ti, sel), poff ? T_DIM : lit ? (sel ? T_TEXT : T_ACCENT) : sel ? T_ACCENT : T_MID, T_SURF);
        if (st && st != 4u)
            GFX_HOOK_ALIGN(0, 5, 0, 21, AL_V, "mixer badge on the cushion's line");
        if (st == 4u) {                              /* PART OFF badge (Lote 18) */
            cv_rrect(28, 6, 25, 13, 2, T_RAISE, T_SURF);
            cv_text_in(28, 7, 25, &AF_S, "OFF", T_DIM, T_RAISE);
        } else if (st == 1u || st == 2u)             /* REC (recording) / ARM (armed, stopped) */
            cv_keycap(53 - kc_w(st == 1u ? KC_REC : KC_ARM), 6, st == 1u ? KC_REC : KC_ARM, st == 1u ? T_REC : T_ACCENT,
                      T_INK, T_SURF);
        else if (st)                                 /* muted (K4 just turned: lit) */
            cv_keycap(53 - kc_w(KC_MUTE), 6, KC_MUTE, hot == 4u ? T_ACCENT : T_KEY, T_INK, T_SURF);
        if (mute && arm && !poff)                    /* armed and muted: MUTE in place of the name */
            GFX_HOOK_ALIGN(0, 21 + AF_S_CAP_Y, 0, 21 + AF_S_CAP_Y + AF_S_CAP_H, AL_V,
                           "mixer MUTE badge on the name's line");
        if (mute && arm && !poff)                    /* (on the name's capitals) */
            cv_keycap(5, 21 + AF_S_CAP_Y + HALF_UP(AF_S_CAP_H - KC_H), KC_MUTE, hot == 4u ? T_ACCENT : T_KEY, T_INK, T_SURF);
        else
            cv_free_text(5, 21, &AF_S, b, (mute || poff) ? T_DIM : sel ? T_TEXT : T_MID, T_SURF, CARD_W - 10);
        if (graph_h() > H_GRAPH)
            cv_oy = (int32_t)((graph_h() - H_GRAPH) / 2u);
        {   /* LEVEL: the knob, its dB inside (OFF at 0), and the meter of the output */
            char v[8];
            knob(KB_X, KB_Y, KNOB_BIG_R, KNOB_BIG_COV, KNOB_BIG_ANG, (int32_t)lvl, 0, 127, hot == 1u ? T_ACCENT : vc);
            if (lvl) {
#if FELUCCA_UNLEASHED
                int32_t d = ul_level_db10((int32_t)lvl);
#else
                int32_t d = LEVEL_DB_X10[lvl];
#endif
                fmt_int(v, (d + (d < 0 ? -5 : 5)) / 10);
                GFX_HOOK_ALIGN(KB_X, 0, KB_X + 2 * KNOB_BIG_R, 0, AL_H, "mixer level text centred across");
                cv_text_in(KB_X, KB_Y + KNOB_BIG_R + 5, 2 * KNOB_BIG_R, &AF_S, "dB", T_DIM, T_SURF);
            } else {
                str_cpy(v, "OFF", sizeof v);
            }
            GFX_HOOK_ALIGN(KB_X, KB_Y, KB_X + 2 * KNOB_BIG_R, KB_Y + 2 * KNOB_BIG_R, AL_HV, "mixer level value in its knob");
            cv_text_in(KB_X, KB_Y + CAP_IN(S, 2 * KNOB_BIG_R), 2 * KNOB_BIG_R, &AF_S, v, hot == 1u ? T_ACCENT : lvl ? vc : T_DIM, T_SURF);
            cv_rrect(45, TS_MY, 4, TS_MH, 2, T_RAISE, T_SURF);
            if (ts.meter[c])
                cv_rrect(45, TS_MY + TS_MH - 1 - ts.meter[c], 4, ts.meter[c] + 1, ts.meter[c] >= 4 ? 2 : 0, T_MID, T_RAISE);
        }
        {   /* PAN (from the centre) and the REV send: captions, knobs, values */
            char v[8];
            uint16_t pc = hot == 2u ? T_ACCENT : vc, rc = hot == 3u ? T_ACCENT : vc;
            GFX_HOOK_ALIGN(15 - KNOB_SMALL_R, 0, 15 + KNOB_SMALL_R, 0, AL_H, "mixer caption over its knob");
            cv_text_in(15 - KNOB_SMALL_R, 72, 2 * KNOB_SMALL_R, &AF_S, "PAN", T_DIM, T_SURF);   /* (by their ink) */
            GFX_HOOK_ALIGN(42 - KNOB_SMALL_R, 0, 42 + KNOB_SMALL_R, 0, AL_H, "mixer caption over its knob");
            cv_text_in(42 - KNOB_SMALL_R, 72, 2 * KNOB_SMALL_R, &AF_S, "REV", T_DIM, T_SURF);
            knob(15 - KNOB_SMALL_R, KS_Y, KNOB_SMALL_R, KNOB_SMALL_COV, KNOB_SMALL_ANG, pan, -64, 63, pc);
            knob(42 - KNOB_SMALL_R, KS_Y, KNOB_SMALL_R, KNOB_SMALL_COV, KNOB_SMALL_ANG, rv, 0, 127, rc);
            v[0] = '+';                              /* the cards' numbers, without the % */
            fmt_int(pan > 0 ? v + 1 : v, pan * 100 / (pan > 0 ? 63 : 64));   /* (+100 at the top: param_format) */
            GFX_HOOK_ALIGN(15 - KNOB_SMALL_R, 0, 15 + KNOB_SMALL_R, 0, AL_H, "mixer value under its knob");
            cv_text_in(15 - KNOB_SMALL_R, KS_Y + 17, 2 * KNOB_SMALL_R, &AF_S, v, pc, T_SURF);
            fmt_int(v, (rv * 100 + 63) / 127);
            GFX_HOOK_ALIGN(42 - KNOB_SMALL_R, 0, 42 + KNOB_SMALL_R, 0, AL_H, "mixer value under its knob");
            cv_text_in(42 - KNOB_SMALL_R, KS_Y + 17, 2 * KNOB_SMALL_R, &AF_S, v, rc, T_SURF);
        }
        cv_oy = 0;
        cv_blit(blit_x, graph_y());
    }
}
/* HOME > TRACKS (1.3, Discussions #112 / #134: MENU > DISPLAY > HOME TRACKS): the four tracks as rows in the panel, one
 * under the other (29 px, 2 apart), in place of the scope; the cards above stay HOME's four (the selected track's). A row:
 * the track's cushion at the left; on its first line the engine's icon and the sound's name (MENU > LARGE: the name in M,
 * no icon), a MUTE badge at its right when muted; under it the 16 steps of the page of the track's pattern that plays
 * (stopped: the selected track's cursor page, the others' first): a note a bar (accented: taller, the accent), a TIE after
 * a note the bar carried on from the one before, DRUM hits a pad (two hits or more: two pads), an empty step or a REST a
 * stub (a TIE with nothing to carry: brighter); the step playing on a raised cell. LEN > 16: a pip per page right of the
 * steps (the page shown THEME). At the right the track's output meter. The selected track's row is the selection (THEME,
 * its ink INK, as a list's selected row); a muted track's steps DIM. Each row is its own canvas with its own signature
 * (ts.col, the MIXER's: the two never show together); a meter that moved alone redraws its slot only. LINE: the rows on
 * BG, 1 px rules between them */
#define TR_H 29                                      /* a row; rows TR_PITCH apart from Y_GRAPH, 3 .. 237 across */
#define TR_PITCH 31
#define TR_W 234
#define TR_NY(lg) ((lg) ? 2 : 4)                     /* the name line's capitals from row 4 (LARGE, M: 2) */
#define TR_SB 26                                     /* the steps: bars standing on row 25 */
#define TR_BW 9                                      /* a step's bar, 11 px apart, 4 more between groups of 4 */
#define TR_PX 216                                    /* the page pips */
#define TR_MX 226                                    /* the meter: 4 x 22 from row 4 */
#define TR_MY 4
#define TR_MH 22
static int32_t tr_bx(uint32_t i) { return 24 + (int32_t)i * 11 + (int32_t)(i / 4u) * 4; }
static void tr_meter_ex(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c, uint16_t slot, uint16_t fill, uint16_t under)
{
    int32_t m = ts.meter[c] * h / (TS_MH - 2);
    if (m > h) m = h;
    cv_rrect(x, y, w, h, w >= 6 ? 3 : 2, slot, under);
    if (m > 0)
        cv_rrect(x, y + h - m, w, m, m >= 4 ? 2 : 0, fill, slot);
}
static void home_track_row(uint32_t slot)
{
    uint32_t c = ui_bank_trk(slot);
    track_t *t = &trk[c];
    const step_t *s = seq_steps(t);
    uint32_t sel = c == song.sel, mute = t->p[P_MUTE] != 0, large = (ui_prefs & PREF_LARGE) != 0u, lit = (uint32_t)midi_lit(c);
#if FELUCCA_UNLEASHED
    uint32_t poff = (uint32_t)part_off(c);
    uint32_t gw = (ul_is_hd() && ul_lay.graph_w) ? ul_lay.graph_w : 240u;
    int32_t hd = (gw >= 360u);
    mute = mute || poff;
#else
    uint32_t poff = 0u, gw = 240u;
    int32_t hd = 0;
#endif
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), np = (len + 15u) / 16u, pg, p0, ph, i, sig, carry = 0;
    uint32_t gh = graph_h(), pitch = gh >= 160u ? gh / 4u : TR_PITCH;
    int32_t rw = hd ? (int32_t)(gw - 12u) : TR_W;
    int32_t rh = hd ? (int32_t)(pitch > 10u ? pitch - 6u : 94u) : TR_H;
    int32_t y = (int32_t)graph_y() + (int32_t)slot * (int32_t)pitch + (int32_t)(pitch > (uint32_t)rh ? (pitch - (uint32_t)rh) / 2u : 0u);
    int32_t m, x, xr = hd ? (rw - 24) : 222, ch = (hd || large) ? AF_M_CAP_H : AF_S_CAP_H;
    int32_t mx = hd ? (rw - 14) : TR_MX, my = hd ? 10 : TR_MY, mw = hd ? 6 : 4, mh = hd ? (rh - 20) : TR_MH;
    uint16_t bg = (sel && !poff) ? T_THEME : T_SURF, half = ux_mix(T_THEME, T_INK, 35);
#if FELUCCA_UNLEASHED
    uint16_t tcol = T_TRK(c);
    uint16_t cn = (sel && !poff) ? (mute ? ux_mix(T_THEME, T_INK, 55) : T_INK) : mute ? T_DIM : tcol;   /* a note (T_TRK) */
#else
    uint16_t cn = (sel && !poff) ? (mute ? ux_mix(T_THEME, T_INK, 55) : T_INK) : mute ? T_DIM : T_THEME;   /* a note */
#endif
    uint16_t ca = (sel && !poff) || mute ? cn : T_ACCENT, cs = (sel && !poff) ? half : T_RAISE;   /* accented; a stub */
    uint16_t cp = (sel && !poff) ? ux_mix(T_THEME, T_INK, 20) : T_RAISE, cpl = (sel && !poff) ? T_INK : mute ? T_MID : T_TEXT;   /* playing */
    char b[UL_PNAME_MAX];
    pg = song.playing ? t->seq_idx / 16u : sel ? ui.cursor / 16u : 0u;
    if (pg >= np)
        pg = np - 1u;
    p0 = pg * 16u;
    ph = song.playing && !poff && t->seq_idx / 16u == pg ? t->seq_idx % 16u : 0xFFu;
    trk_short_name(c, b);
    m = mute ? 0 : meter_px(t->peak);
    t->peak = 0;
    if (m < ts.meter[slot] - 1)
        m = ts.meter[slot] - 1;                         /* (falls as the MIXER's) */
    sig = str_hash(1u + sel + mute * 2u + large * 4u + t->eng_req * 8u + poff * 64u + (uint32_t)hd * 128u, b) + steps_hash(t) * 31u + pg * 7919u +
          ph * 104729u + len * 1299709u + lit * 15485863u + c * 2654435761u;   /* (1.5.5: MIDI IN lights the cushion) */
    if (!ui.force && sig == ts.col[slot]) {
        if (m != ts.meter[slot]) {                      /* the meter alone: its slot */
            ts.meter[slot] = (uint8_t)m;
            cv_begin((uint32_t)mw, (uint32_t)mh, bg);
            tr_meter_ex(0, 0, mw, mh, slot, cs, (sel && !poff) ? T_INK : T_MID, bg);
            cv_blit((hd ? 6u : 3u) + (uint32_t)mx, (uint32_t)(y + my));
        }
        return;
    }
    ts.col[slot] = sig;
    ts.meter[slot] = (uint8_t)m;
    cv_begin((uint32_t)rw, (uint32_t)rh, T_BG);
    cv_rrect(0, 0, rw, rh, hd ? 6 : 5, bg, T_BG);
#if FELUCCA_UNLEASHED
    if (!sel && !mute) cv_rect(1, hd ? 8 : 4, hd ? 3 : 2, rh - (hd ? 16 : 8), tcol);
#endif
    cv_icon_mid(hd ? 10 : 4, hd ? 22 : (TR_H / 2), 16, trk_icon(c, 1), poff ? T_DIM : lit ? (sel ? half : T_ACCENT) : sel ? T_INK : mute ? T_DIM : T_MID, bg);
    if (poff) {
        int32_t ny = hd ? 12 : TR_NY(large);
        xr -= hd ? 36 : 25;
        cv_rrect(xr, ny + (ch - (hd ? 16 : 11)) / 2, hd ? 36 : 25, hd ? 16 : 11, 3, T_RAISE, bg);
        cv_text_in(xr, ny + (ch - (hd ? 16 : 11)) / 2, hd ? 36 : 25, &AF_S, "OFF", T_DIM, T_RAISE);
        xr -= 8;
    } else if (mute) {                               /* MUTE: its badge at the name line's end */
        int32_t ny = hd ? 12 : TR_NY(large);
        xr -= kc_w(KC_MUTE);
        GFX_HOOK_ALIGN(0, ny, 0, ny + ch, AL_V, "tracks row badge on the name's line");
        cv_keycap(xr, ny + (ch - KC_H) / 2, KC_MUTE, sel ? T_INK : T_KEY, sel ? T_THEME : T_INK, bg);
        xr -= 8;
    }
    x = hd ? 34 : 24;
    if (FELUCCA_ICONS && (hd || !large)) {           /* the engine's icon on the name's capitals */
        uint32_t ei = engine_icon(ENGINES[t->eng_req % NENGINES]->name);
        int32_t ny = hd ? 14 : TR_NY(large);
        if (ei != ICON_NONE)
            GFX_HOOK_ALIGN(0, ny, 0, ny + ch, AL_V, "tracks row icon on the name's line");
        x += cv_icon_in(x, ny, 0, ch, 12, ei, sel ? T_INK : T_MID, bg) + (hd ? 7 : 5);
    }
    {
        int32_t ny = hd ? 14 : TR_NY(large);
        const aafont_t *fn = (hd || large) ? &AF_M : &AF_S;
        int32_t cy_off = (hd || large) ? AF_M_CAP_Y : AF_S_CAP_Y;
        cv_free_text(x, ny - cy_off, fn, b, sel ? T_INK : mute ? T_DIM : T_TEXT, bg, xr - x);
    }
    for (i = p0; i-- > 0u;)                          /* a TIE at the page's start: carried from a note before it? */
        if (s[i].time != ST_TIE) {
            carry = s[i].time == ST_NOTE && s[i].n;
            break;
        }
    {
        int32_t sb = hd ? (rh - 14) : TR_SB;
        int32_t bw = hd ? 17 : TR_BW;
        for (i = 0; i < 16u && p0 + i < len; i++) {
            const step_t *st = &s[p0 + i];
            int32_t bx = hd ? (14 + (int32_t)i * 20 + (int32_t)(i / 4u) * 5) : tr_bx(i);
            uint16_t under = i == ph ? cp : bg;
            if (i == ph)                             /* the step playing: a raised cell */
                cv_rrect(bx - 2, hd ? (sb - 32) : 15, bw + 4, hd ? 36 : 13, 3, cp, bg);
            if (st->time == ST_TIE && carry) {       /* carried on: joined to the bar before */
                int32_t th = hd ? 16 : 7;
                int32_t x0 = i ? (hd ? (14 + (int32_t)(i - 1u) * 20 + (int32_t)((i - 1u) / 4u) * 5) + bw : tr_bx(i - 1u) + TR_BW) : bx - 2;
                cv_rect(x0, sb - th, bx + 2 - x0, th, i == ph ? cpl : cn);
                cv_rrect(bx, sb - th, bw, th, 2, i == ph ? cpl : cn, under);
            } else if (st->time == ST_NOTE && st->n) { /* notes: a bar, accented taller */
                int acc = (st->flags & SF_ACCENT) != 0u;
                int32_t nh = hd ? (acc ? 26 : 18) : (acc ? 10 : 7);
                cv_rrect(bx, sb - nh, bw, nh, 2, i == ph ? cpl : acc ? ca : cn, under);
                carry = 1;
                continue;
            } else if (st->time == ST_NOTE && st->hit) { /* DRUM hits: a pad, two for two hits or more */
                uint16_t pc = i == ph ? cpl : (st->acc & st->hit) ? ca : cn;
                int32_t dh = hd ? 9 : 4, gap = hd ? 12 : 5;
                cv_rrect(bx, sb - dh, bw, dh, 2, pc, under);
                if (st->hit & (st->hit - 1u))
                    cv_rrect(bx, sb - dh - gap, bw, dh, 2, pc, under);
            } else {                                 /* empty, a REST, a TIE carrying nothing */
                cv_rect(bx, sb - (hd ? 4 : 2), bw, hd ? 4 : 2, i == ph ? (sel ? T_INK : T_MID) : st->time == ST_TIE ? (sel ? T_INK : T_MID) : cs);
            }
            carry = st->time == ST_TIE && carry;
        }
        if (np > 1u) {                               /* LEN > 16: the pages, clamped to visible max (1024-step safe) */
            int32_t px = hd ? (mx - 9) : TR_PX;
            uint32_t vis_np = (np > 8u) ? 8u : np;
            uint32_t base_pg = (np > 8u) ? (pg / 8u) * 8u : 0u;
            for (i = 0; i < vis_np && (base_pg + i) < np; i++)
                cv_rect(px, sb - (hd ? 5 : 3) * (int32_t)(vis_np - i) + 1, hd ? 5 : 3, hd ? 3 : 2,
                        (base_pg + i) == pg ? (sel ? T_INK : T_THEME) : cs);
        }
    }
    tr_meter_ex(mx, my, mw, mh, slot, cs, sel ? T_INK : T_MID, bg);
    cv_blit(UIG_GX + (hd ? 6u : 3u), (uint32_t)y);
}
static void draw_home_tracks(void)
{
    uint32_t c, gy = graph_y(), gh = graph_h(), pitch = gh >= 160u ? gh / 4u : TR_PITCH;
#if FELUCCA_UNLEASHED
    uint32_t gw = (ul_is_hd() && ul_lay.graph_w) ? ul_lay.graph_w : 240u;
#else
    uint32_t gw = 240u;
#endif
    uint32_t rw = gw >= 360u ? (gw - 12u) : TR_W;
    if (ui.force) {                                  /* the BG round the rows only, they cover the rest (#181) */
        lcd_fill(UIG_GX, gy, gw, gh, T_BG);
        for (c = 0; c < 4u; c++)
            ts.meter[c] = 0;
        for (c = 1; c < 4u; c++) {                   /* the rows between two rows; LINE: a rule */
            uint32_t y = gy + c * pitch - 2u;
            if (ux.style) {
                lcd_fill(UIG_GX + (gw >= 360u ? 6u : 3u), y, rw, 1, T_RULE);
                GFX_HOOK_RULE(UIG_GX + (gw >= 360u ? 6u : 3u), y, rw, 1);
            }
        }
    }
    for (c = 0; c < 4u; c++)
        home_track_row(c);
}
#if FELUCCA_UNLEASHED
static void graph_clock(uint16_t col)
{
    int32_t h = (int32_t)graph_h(), pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t bpm = clamp(song.g[G_BPM], 40, 240), swg = song.g[G_SWING];
    uint32_t clk = (uint32_t)song.g[G_CLOCK] % 3u;
    uint32_t bs = beat_samples();
    uint32_t q10, bn, ph_turn;
    int32_t cx = pw / 2, py, arm_len, bx, by, ang_q15, pulse_r, i;
    char s[28];
    if (!bs) bs = (uint32_t)FS * 60u / (uint32_t)bpm;
    if (song.playing || seq_counting()) {
        q10 = bs ? (beat_pos * 1024u) / bs : 0u;
        if (q10 > 1023u) q10 = 1023u;
        bn = seq_counting() ? ((cin_total - cin_left) & 3u) : (beat_n & 3u);
    } else {
        uint32_t beat_ms = 60000u / (uint32_t)bpm;
        uint32_t tot = beat_ms ? (fm1_ms / beat_ms) : 0u;
        q10 = beat_ms ? ((fm1_ms % beat_ms) * 1024u) / beat_ms : 0u;
        bn = tot & 3u;
    }
    /* Smooth 2-beat pendulum: swings -1..+1 on even beat, +1..-1 on odd beat */
    ph_turn = ((bn & 1u) ? (1024u + q10) : q10) << 21;   /* 0..2047 -> 0..2^32 */
    ang_q15 = sine_i(ph_turn + 0x40000000u);              /* cos: +32767 at beat 0, -32767 at beat 1 */

    /* Header line inside panel */
    {
        int32_t cw = hd ? 96 : 58, ry = hd ? 12 : 6, rh = hd ? 26 : 16;
        int32_t st_w = hd ? 100 : 58, st_x = pw - (hd ? 12 : 10) - st_w;
        cv_rrect(hd ? 12 : 10, ry, cw, rh, 4, clk ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(hd ? 12 : 10, ry + (rh - AF_S.h) / 2, cw, &AF_S,
                   clk == 0u ? "INT CLK" : clk == 1u ? "USB CLK" : "TRS CLK",
                   clk ? T_INK : T_THEME, clk ? T_ACCENT : T_RAISE);
        if (swg != 50 || hd) {
            str_cpy(s, "SWG ", sizeof s);
            fmt_int(s + 4, swg);
            str_cpy(s + str_len(s), "%", 2);
            cv_text_in((hd ? 12 : 10) + cw + 8, ry + (rh - AF_S.h) / 2,
                       st_x - ((hd ? 12 : 10) + cw + 12), &AF_S, s, T_MID, T_SURF);
        }
        cv_rrect(st_x, ry, st_w, rh, 4, song.playing ? col : T_RAISE, T_SURF);
        cv_text_in(st_x, ry + (rh - AF_S.h) / 2, st_w, &AF_S,
                   song.playing ? "RUNNING" : "IDLE", song.playing ? T_INK : T_MID,
                   song.playing ? col : T_RAISE);
    }

    /* Pendulum pivot, arc ticks, expanding beat pulse, and swinging arm */
    py = hd ? (h - 118) : (h >= 200 ? 164 : (h - 46));
    arm_len = hd ? clamp(h - 196, 90, 210) : (h >= 200 ? 104 : (h - 72));
    if (arm_len < 36) arm_len = 36;
    {
        int32_t pcx = cx, pcy = py - (arm_len * 55) / 100;
        uint16_t pcol = (bn == 0u) ? T_ACCENT : col;
        /* Expanding beat pulse ring */
        pulse_r = (hd ? 22 : 14) + (int32_t)((q10 * (uint32_t)(arm_len * 42 / 100)) >> 10);
        {
            uint16_t rcol = ux_mix(pcol, T_SURF, (int32_t)(q10 * 90u / 1024u));
            int32_t prev_x = 0, prev_y = 0;
            for (i = 0; i <= 32; i++) {
                uint32_t th = (uint32_t)i << 27;
                int32_t rx = pcx + ((sine_i(th + 0x40000000u) * pulse_r) >> 15);
                int32_t ry = pcy + ((sine_i(th) * pulse_r) >> 15);
                if (i > 0)
                    cv_line(prev_x, prev_y, rx, ry, rcol);
                prev_x = rx;
                prev_y = ry;
            }
        }
        /* Pendulum swing arc & ticks */
        for (i = -4; i <= 4; i++) {
            int32_t s_a = (i * 15000) / 4;
            int32_t c_a = 32767 - ((s_a * s_a) >> 16);
            int32_t tx0 = cx + ((s_a * (arm_len - (hd ? 6 : 4))) >> 15);
            int32_t ty0 = py - ((c_a * (arm_len - (hd ? 6 : 4))) >> 15);
            int32_t tx1 = cx + ((s_a * (arm_len + (hd ? 6 : 4))) >> 15);
            int32_t ty1 = py - ((c_a * (arm_len + (hd ? 6 : 4))) >> 15);
            cv_line_t(tx0, ty0, tx1, ty1, (i == -4 || i == 0 || i == 4) ? T_MID : T_RAISE, hd ? 2 : 1);
        }
        /* Arm position (max ~35 deg = sin ~0.57 -> 18800 Q15) */
        {
            int32_t sin_a = (ang_q15 * 18800) >> 15;
            int32_t cos_a = 32767 - ((sin_a * sin_a) >> 16);
            int32_t flash = q10 < 180u ? 1 : 0;
            int32_t bob_r = flash ? (hd ? 13 : 9) : (hd ? 10 : 7);
            bx = cx + ((sin_a * arm_len) >> 15);
            by = py - ((cos_a * arm_len) >> 15);
            cv_line_t(cx, py, bx, by, flash ? pcol : T_TEXT, hd ? 3 : 2);
            cv_rrect(cx - (hd ? 6 : 4), py - (hd ? 6 : 4), hd ? 12 : 8, hd ? 12 : 8, hd ? 6 : 4, T_MID, T_SURF);
            cv_rrect(bx - bob_r, by - bob_r, bob_r * 2, bob_r * 2, bob_r, flash ? pcol : col, T_SURF);
            cv_rrect(bx - 3, by - 3, 6, 6, 3, T_INK, flash ? pcol : col);
        }
    }

    /* 4 Beat Pips */
    {
        int32_t by0 = py + (hd ? 18 : 12);
        int32_t pip_w = hd ? 52 : 28, pip_g = hd ? 12 : 8, pip_h = hd ? 28 : 16;
        int32_t tot_w = 4 * pip_w + 3 * pip_g;
        int32_t x_start = cx - tot_w / 2;
        for (i = 0; i < 4; i++) {
            int32_t px0 = x_start + i * (pip_w + pip_g);
            int on = (uint32_t)i == bn;
            uint16_t fill = on ? (i == 0 ? T_ACCENT : col) : T_RAISE;
            char bd[2] = {(char)('1' + i), 0};
            cv_rrect(px0, by0, pip_w, pip_h, 4, fill, T_SURF);
            cv_text_in(px0, by0 + (pip_h - (hd ? AF_M.h : AF_S.h)) / 2, pip_w, hd ? &AF_M : &AF_S,
                       bd, on ? T_INK : T_DIM, fill);
        }
    }

    /* BPM readout */
    if (h >= 200) {
        fmt_int(s, bpm);
        str_cpy(s + str_len(s), " BPM", sizeof s - str_len(s));
        cv_text_in(12, h - (hd ? 42 : 26), pw - 24, &AF_M, s, song.playing ? T_TEXT : T_THEME, T_SURF);
    }
}

static void graph_xyz(uint16_t col)
{
    uint32_t ti = song.sel % NTRK;
    const ul_xyz_trk_t *xc = &ul_xyz_cfg[ti];
    uint16_t tc = T_TRK(ti);
    int32_t h = (int32_t)graph_h(), pw_cv = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw_cv >= 340 && h >= 240);
    int32_t px0 = 16, py0 = hd ? 44 : 26, pw = pw_cv - 32, ph = h - py0 - (hd ? 36 : 26);
    int32_t cx, cy, r = (hd ? 7 : 5) + ((int32_t)xc->z * (hd ? 15 : 11) / 127);
    int32_t hx = pw_cv - (hd ? 84 : 66), hw = hd ? 72 : 54;
    char info[32];
    (void)col;
    if (ph < 64) ph = 64;
    cx = px0 + ((int32_t)(xc->x_off + 64) * pw) / 127;
    cy = py0 + ph - (((int32_t)(xc->y_off + 64) * ph) / 127);
    cv_text_on(14, hd ? 12 : 7, hd ? &AF_M : &AF_S, xc->hold ? "XYZ PAD [HOLD]" : "XYZ PAD [SPRING]",
               xc->hold ? T_ACCENT : tc, T_SURF);
    /* On-screen HOLD toggle button */
    cv_rrect(hx, hd ? 10 : 4, hw, hd ? 26 : 18, 4, xc->hold ? T_ACCENT : T_RAISE, T_SURF);
    cv_text_in(hx, hd ? 13 : 7, hw, &AF_S, "HOLD", xc->hold ? T_INK : T_TEXT, xc->hold ? T_ACCENT : T_RAISE);

    cv_frame(px0, py0, pw, ph, T_DIM);
    cv_line(px0 + pw / 2, py0, px0 + pw / 2, py0 + ph, T_RAISE);
    cv_line(px0, py0 + ph / 2, px0 + pw, py0 + ph / 2, T_RAISE);
    cv_rrect(px0 + pw / 2 - 2, py0 + ph / 2 - 2, 4, 4, 2, T_DIM, T_SURF);
    cv_line(cx, py0, cx, py0 + ph, tc);
    cv_line(px0, cy, px0 + pw, cy, tc);
    cv_rrect(cx - r, cy - r, r * 2, r * 2, r, xc->hold ? T_ACCENT : tc, T_SURF);
    cv_rrect(cx - 2, cy - 2, 4, 4, 2, T_INK, xc->hold ? T_ACCENT : tc);

    /* Bottom telemetry */
    str_cpy(info, "X:", sizeof info);
    duell_fmt_signed(info + str_len(info), xc->x_off);
    str_cpy(info + str_len(info), "  Y:", sizeof info - str_len(info));
    duell_fmt_signed(info + str_len(info), xc->y_off);
    str_cpy(info + str_len(info), "  Z:", sizeof info - str_len(info));
    fmt_int(info + str_len(info), xc->z);
    cv_text_on(16, h - (hd ? 28 : 19), &AF_S, info, T_MID, T_SURF);
    cv_text_r(pw_cv - 16, h - (hd ? 28 : 19), &AF_S, "[EDIT] HOLD", T_DIM, T_SURF);
}
#endif
/* oscilloscope of the output, triggered on a rising zero crossing: a RAISE centre line, the trace 2 px (in silence
 * a flat line on it; MENU > SCREEN OFF keeps it from staying on the panel for hours) */
#if FELUCCA_UNLEASHED
static void draw_home_transport_bar_hd(int32_t x, int32_t y, int32_t w)
{
    const track_t *t = TSEL;
    uint32_t len = seq_eff_len(t);
    uint32_t ph = (uint32_t)(t->seq_idx % len);
    uint32_t bar = (ph / 16u) + 1u;
    uint32_t beat = ((ph % 16u) / 4u) + 1u;
    uint32_t sub = (ph % 4u) + 1u;
    uint32_t pg = (ph / 16u) + 1u;
    uint32_t npg = (len + 15u) / 16u;
    int32_t bh = 42, fill_w;
    uint16_t st_col = (((song.rec >> song.sel) & 1u) && song.playing) ? T_REC : (song.paused ? T_WARN : T_ACCENT);
    const char *st_lbl = (((song.rec >> song.sel) & 1u) && song.playing) ? "REC" : (song.paused ? "PAUSE" : "PLAY");
    char mid[40], rt[24];
    cv_rrect(x, y, w, bh, 6, T_BG, T_SURF);
    cv_frame(x, y, w, bh, T_RAISE);
    cv_rrect(x + 8, y + 7, 56, 20, 4, st_col, T_BG);
    cv_text_in(x + 8, y + 7 + CAP_IN(S, 20), 56, &AF_S, st_lbl, T_INK, st_col);
    str_cpy(mid, "ST ", sizeof mid);
    fmt_int(mid + str_len(mid), (int32_t)ph + 1);
    str_cpy(mid + str_len(mid), "/", sizeof mid - str_len(mid));
    fmt_int(mid + str_len(mid), (int32_t)len);
    str_cpy(mid + str_len(mid), "   B", sizeof mid - str_len(mid));
    fmt_int(mid + str_len(mid), (int32_t)bar);
    str_cpy(mid + str_len(mid), ":", sizeof mid - str_len(mid));
    fmt_int(mid + str_len(mid), (int32_t)beat);
    str_cpy(mid + str_len(mid), ".", sizeof mid - str_len(mid));
    fmt_int(mid + str_len(mid), (int32_t)sub);
    cv_text_on(x + 74, y + 9, &AF_S, mid, T_TEXT, T_BG);
    if (ul_phr_prev.active) {
        str_cpy(rt, "PREVIEW", sizeof rt);
        cv_text_r(x + w - 10, y + 9, &AF_S, rt, T_ACCENT, T_BG);
    } else {
        str_cpy(rt, "PG ", sizeof rt);
        fmt_int(rt + str_len(rt), (int32_t)pg);
        str_cpy(rt + str_len(rt), "/", sizeof rt - str_len(rt));
        fmt_int(rt + str_len(rt), (int32_t)npg);
        cv_text_r(x + w - 10, y + 9, &AF_S, rt, T_MID, T_BG);
    }
    /* Beat-ticked progress bar along the bottom edge */
    {
        int32_t bx = x + 8, bw = w - 16, by = y + 32;
        cv_rrect(bx, by, bw, 5, 2, T_SURF, T_BG);
        fill_w = (int32_t)(((ph + 1u) * (uint32_t)bw) / len);
        if (fill_w > 0)
            cv_rrect(bx, by, fill_w < 4 ? 4 : fill_w, 5, 2, st_col, T_SURF);
        {
            uint32_t tk;
            for (tk = 4u; tk < len; tk += 4u) {
                if (len > 64u && (tk % 16u)) continue;
                int32_t tx = bx + (int32_t)((tk * (uint32_t)bw) / len);
                cv_rect(tx, by, 1, 5, T_BG);
            }
        }
    }
}
#endif

static void graph_scope(uint16_t c)
{
    static int16_t snap[SCOPE_N] __attribute__((section(".pool")));
    uint32_t w = scope_w, i, trig = 0;
    int32_t hd = (cv_w >= 360u && strip_kind() == SK_NONE);
    int32_t gh_s = (int32_t)(strip_kind() != SK_NONE ? cv_h : graph_h());
    int32_t px0 = hd ? 18 : PANEL_X0, pw = hd ? ((int32_t)cv_w - 36) : PANEL_W;
    int32_t top = hd ? 44 : 4, bot = hd ? (gh_s - 40) : (gh_s - 4);
    int32_t cy = hd ? ((top + bot) / 2) : (gh_s / 2), py = cy, x, peak = 1500;
    int32_t a = hd ? ((bot - top) * 42 / 100) : (gh_s == H_GRAPH ? 46 : cy - 6);   /* (LARGE: the strip) */
    uint32_t span = (SCOPE_N >= 512u ? 256u : (SCOPE_N / 2u));
    int32_t peak_raw = 0;
    for (i = 0; i < SCOPE_N; i++) {
        int32_t av;
        snap[i] = scope_buf[(w + i) & (SCOPE_N - 1u)];
        av = snap[i] < 0 ? -snap[i] : snap[i];
        if (av > peak_raw) peak_raw = av;
        if (av > peak) peak = av;
    }
    for (i = 1; i < SCOPE_N - span; i++)
        if (snap[i - 1] < 0 && snap[i] >= 0) {
            trig = i;
            break;
        }
    if (hd) {
        char tb[UL_PNAME_MAX], fb[40];
        const track_t *t = TSEL;
        int32_t act_v = 0;
        uint32_t vi;
        for (vi = 0u; vi < NVOICE; vi++) if (t->v[vi].active) act_v++;
        trk_short_name(song.sel % NTRK, tb);
        cv_text_on(18, 12, &AF_M, (ul_home_scope_mode == 1u) ? "FFT SPECTRUM" : "OUTPUT SCOPE", T_THEME, T_SURF);
        cv_text_r((int32_t)cv_w - 18, 14, &AF_S,
                  ui.home ? "TAP: SCOPE|FFT|3D" : ENGINES[t->eng_req % NENGINES]->name,
                  T_MID, T_SURF);
        cv_rrect(14, top, (int32_t)cv_w - 28, bot - top, 6, T_BG, T_SURF);
        cv_rect(px0, top + (bot - top) / 4, pw, 1, ux_mix(T_BG, T_RAISE, 38));
        cv_rect(px0, top + 3 * (bot - top) / 4, pw, 1, ux_mix(T_BG, T_RAISE, 38));
        cv_rect(px0 + pw / 2, top + 6, 1, bot - top - 12, ux_mix(T_BG, T_RAISE, 42));
        if (ui.home && ul_home_scope_mode == 1u) {
            uint32_t bars = 24u, bi;
            int32_t bw = (pw - (int32_t)bars) / (int32_t)bars;
            if (bw < 2) bw = 2;
            for (bi = 0u; bi < bars; bi++) {
                uint32_t src_b = (bi * (uint32_t)UL_FFT_BARS) / bars;
                int32_t lv = (int32_t)ul_fft_get_bar(src_b);
                int32_t bh = clamp(lv * (bot - top - 14) / 127, 2, bot - top - 14);
                int32_t bx = px0 + (int32_t)bi * (bw + 1);
                cv_rect(bx, bot - 4 - bh, bw, bh, c);
            }
        } else {
            cv_rect(px0, cy, pw, 1, T_RAISE);
            for (x = 0; x < pw; x++) {
                uint32_t idx = trig + ((uint32_t)x * span) / (uint32_t)pw;
                int32_t y;
                if (idx >= SCOPE_N) idx = SCOPE_N - 1u;
                y = clamp(cy - snap[idx] * a / peak, top + 3, bot - 3);
                if (x)
                    cv_line_t(px0 - 1 + x, py, px0 + x, y, c, 2);
                py = y;
            }
        }
        str_cpy(fb, "PEAK ", sizeof fb);
        fmt_int(fb + str_len(fb), peak_raw * 100 / 32767);
        str_cpy(fb + str_len(fb), "%   |   VOICES ", sizeof fb - str_len(fb));
        fmt_int(fb + str_len(fb), act_v);
        cv_text_on(18, gh_s - 28, &AF_S, fb, T_MID, T_SURF);
        cv_free_text((int32_t)cv_w / 2, gh_s - 28, &AF_S, tb, T_TEXT, T_SURF, (int32_t)cv_w / 2 - 18);
#if FELUCCA_UNLEASHED
        if (ui.home && (song.playing || song.paused) && gh_s >= 180)
            draw_home_transport_bar_hd(14, gh_s - 76, (int32_t)cv_w - 28);
#endif
        return;
    }
    cv_rect(PANEL_X0, cy, PANEL_W, 1, T_RAISE);
    for (x = 0; x < PANEL_W; x++) {
        int32_t y = cy - snap[trig + (uint32_t)x] * a / peak;    /* auto-scaled */
        if (x)
            cv_line_t(PANEL_X0 - 1 + x, py, PANEL_X0 + x, y, c, 2);
        py = y;
    }
}

/* SONG is a playing order of the four stored project patterns. Letters match
 * PROJECT A..D; loading a project still restores its sound, SONG borrows steps. */
/* SONG as a timeline (song_layout), four tall lanes (T1 at the top, each led by its track's cushion, the selected
 * lane's the accent's) over a thin bar ruler: in a lane, the sections that play the same slot one after the other
 * make one block (RAISE, the slot's letter top-left; a slot not saved only outlined, DIM). In a block the picture of
 * the track's pattern in that slot (project.c proj_density, read with the slot: graph_pden): a bar a cell, as tall as
 * the cell is busy (a mean over its steps: rests 0, ties 1, notes / hits 2, accents 3; an empty cell a faint
 * baseline), the pattern looped over the section as it plays and a notch between the section's passes (its REPS). A
 * silent section ("-") is an empty lane with a faint line. The sections' boundaries are faint lines across the lanes
 * (seen between the blocks). The cell selected (KNOB 1 the section, KNOB 2 the lane) is THEME, its bars and letter
 * INK (a slot not saved: outlined THEME 2 px; "-": a THEME outline in the gap); + ADD's slot dashed after the last
 * section. Playing: the playhead across the lanes down to the ruler (ACCENT; INK on THEME), the playing section's
 * blocks filled up to it (RAISE -> ACCENT). The ruler: a tick a bar, longer every 4 with the bar's number. Under it
 * one line (M: the selected cell's detail): the selected cell's project name (NOT SAVED, SILENT; on + ADD the hint, S as
 * every key hint) and, right, the song's length in bars where it fits. MENU > LARGE: the letters in M too (the ruler's
 * numbers stay S) */
#define SG_PAD (sg_is_hd() ? 4 : 3)                     /* a block's inner margin: the letter's, the picture's */
#define SG_PH (SG_LH - 2 * SG_PAD)                     /* the picture's height */
#define SG_TX (sg_is_hd() ? 10 : 5)                    /* the lanes' cushions */
#define SG_IY (sg_is_hd() ? ((int32_t)graph_h() - 10) : (NTRK > 4 ? (SG_RY + 30) : 119)) /* bottom caption line */
static void sg_dash(int32_t bx, int32_t bw, int32_t lo, int32_t hi, uint16_t c)   /* + ADD: dashed, clipped lo .. hi */
{
    int32_t k;
    for (k = 0; k < bw; k++)
        if (!((k >> 1) & 1) && bx + k >= lo && bx + k < hi) {
            cv_rect(bx + k, SG_Y, 1, 1, c);
            cv_rect(bx + k, SG_Y + SG_H - 1, 1, 1, c);
        }
    for (k = 0; k < SG_H; k++)
        if (!((k >> 1) & 1)) {
            if (bx >= lo) cv_rect(bx, SG_Y + k, 1, 1, c);
            if (bx + bw <= hi) cv_rect(bx + bw - 1, SG_Y + k, 1, 1, c);
        }
}
/* an outline of w x h at x, y, n px thick, clipped to lo .. hi (its ends only where not clipped) */
#if FELUCCA_UNLEASHED
static void graph_morph_pane(int32_t px, int32_t pw, int32_t oy, int32_t gh_cur, uint16_t bg, uint16_t col)
{
    static int16_t shown[6];
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    uint32_t eng = TSEL->eng_req % NENGINES, k;
    int32_t x, on = ui.mph_trk && ui.mph_pos;
    int32_t hd = (pw >= 340 && gh_cur >= 240);
    int32_t bar_h = hd ? 200 : (gh_cur >= 200 ? 72 : 30);
    int32_t bar_y = oy + (hd ? 72 : (gh_cur >= 200 ? 48 : 34));
    int32_t pad = hd ? 16 : 8;
    int32_t sl_w = pw - pad * 2 - 8;
    int32_t cw = (pw - (hd ? 32 : 16) - 5 * (hd ? 12 : 8)) / 6;
    int32_t cg = hd ? 12 : 8;
    int32_t x_start = px + (pw - (6 * cw + 5 * cg)) / 2;
    char nm[14];
    cv_text_on(px + (hd ? 14 : 6), oy, hd ? &AF_M : &AF_S, "A", mph_a_locked ? T_ACCENT : T_MID, bg);
    mph_a_label(nm);
    cv_text_on(px + (hd ? 36 : 18), oy, hd ? &AF_M : &AF_S, nm, mph_a_locked ? T_ACCENT : T_TEXT, bg);
    cv_text_in(px + (hd ? 92 : 60), oy + (hd ? 4 : 0), pw - (hd ? 184 : 120), &AF_S, e->name, T_DIM, bg);
    mph_label(nm, mph_b_norm(eng, ui.mph_b));
    cv_text_r(px + pw - (hd ? 36 : 32), oy, hd ? &AF_M : &AF_S, nm, col, bg);
    cv_text_on(px + pw - (hd ? 28 : 28), oy, hd ? &AF_M : &AF_S, "B", T_MID, bg);
    cv_rrect(px + pad, oy + (hd ? 34 : 21), pw - pad * 2, hd ? 5 : 3, 2, T_RAISE, bg);
    x = px + pad + sl_w * (int32_t)ui.mph_pos / 100;
    cv_rrect(x, oy + (hd ? 27 : 16), hd ? 12 : 8, hd ? 19 : 13, 3, col, bg);
    for (k = 0; k < 6u; k++) {
        static const uint8_t P6ID[6] = {P_E0 + 4, P_E0 + 5, P_E0 + 7, P_E0 + 6, P_FM2_ATK, P_FM3_ATK};
        uint32_t pid = eng == ENGI_P600 ? P6ID[k] : (k < 4u ? e->knob[k] : (k == 4u ? P_ATK : P_REL));
        const param_desc_t *d = track_desc(TSEL, pid);
        int32_t span = d->max - d->min ? d->max - d->min : 1;
        int32_t x0 = x_start + (int32_t)k * (cw + cg), h;
        int32_t want = (TSEL->p[pid] - d->min) * bar_h / span;
        shown[k] = (int16_t)(shown[k] + (want - shown[k] + (want > shown[k] ? 2 : -2)) / 3);
        if ((want - shown[k]) * (want - shown[k]) < 4)
            shown[k] = (int16_t)want;
        cv_rrect(x0, bar_y, cw, bar_h, 4, T_RAISE, bg);
        h = clamp(shown[k], 0, bar_h);
        if (h > 0)
            cv_rrect(x0, bar_y + bar_h - h, cw, h, 4, col, T_RAISE);
        if (on) {
            int32_t ya = clamp((mph_a[pid] - d->min) * bar_h / span, 0, bar_h);
            int32_t yb = clamp((mph_bp[pid] - d->min) * bar_h / span, 0, bar_h);
            cv_rect(x0 - 2, bar_y + bar_h - ya, cw + 4, 2, T_TEXT);
            cv_rect(x0 - 2, bar_y + bar_h - yb, cw + 4, 2, T_ACCENT);
        }
        cv_text_in(x0 - 2, bar_y + bar_h + (hd ? 10 : 4), cw + 4, &AF_S, d->label ? d->label : "", T_MID, bg);
    }
    if (hd) {
        cv_text_on(px + 14, oy + gh_cur - 64, &AF_S, "[EDIT] LOCK SNAP A", T_MID, bg);
        cv_text_on(px + 14, oy + gh_cur - 38, &AF_S, "[OCT+] MUTATE NOW", T_ACCENT, bg);
    } else if (gh_cur >= 200) {
        cv_text_on(px + 8, gh_cur - 32, &AF_S, "[EDIT] LOCK SNAP A", T_MID, bg);
        cv_text_on(px + 8, gh_cur - 18, &AF_S, "[OCT+] MUTATE NOW", T_ACCENT, bg);
    }
}
static void graph_morph(int32_t oy, uint16_t bg, uint16_t col)
{
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    graph_morph_pane(0, pw, oy, (int32_t)graph_h(), bg, col);
}
#endif

static void sg_frame(int32_t bx, int32_t bw, int32_t y, int32_t h, uint32_t n, int32_t lo, int32_t hi, uint16_t c)
{
    int32_t x0 = bx > lo ? bx : lo, x1 = bx + bw < hi ? bx + bw : hi;
    uint32_t k;
    if (x1 <= x0)
        return;
    for (k = 0; k < n; k++) {
        cv_rect(x0, y + (int32_t)k, x1 - x0, 1, c);
        cv_rect(x0, y + h - 1 - (int32_t)k, x1 - x0, 1, c);
        if (x0 == bx) cv_rect(bx + (int32_t)k, y, 1, h, c);
        if (x1 == bx + bw) cv_rect(bx + bw - 1 - (int32_t)k, y, 1, h, c);
    }
}
/* one lane's drawing state: the screen spans of the cell selected and of the playing section's part played */
typedef struct { int32_t c0, c1, p0, p1; uint16_t pf; } sg_fill_t;
static uint16_t sg_fill_at(const sg_fill_t *F, int32_t x)   /* the block's fill under column x */
{
    return x >= F->c0 && x < F->c1 ? T_THEME : x >= F->p0 && x < F->p1 ? F->pf : T_RAISE;
}
/* the slot's letter at x (MENU > LARGE: M), its capitals SG_PAD under the lane's top; 0: no room before x1 */
static int32_t sg_letter(int32_t x, int32_t x1, int32_t y, uint32_t s, uint16_t ink, uint16_t bg)
{
    const aafont_t *f = (ui_prefs & PREF_LARGE) ? &AF_M : &AF_S;
    char a[2] = {(char)('A' + s), 0};
    int32_t w = text_w(f, a);
    if (x + w + SG_PAD > x1)
        return 0;
    cv_text_on(x, y + SG_PAD - (f == &AF_M ? AF_M_CAP_Y : AF_S_CAP_Y), f, a, ink, bg);
    return w;
}
/* the picture of slot s's track k over sections i .. j - 1 (columns x0 .. x1 on screen), but for the letters'
 * columns (skip0 .. skip1, skip2 .. skip3) */
static void sg_picture(const song_lay_t *L, int32_t off, uint32_t k, uint32_t i, uint32_t j, uint32_t s, int32_t x0,
                       int32_t x1, const sg_fill_t *F, const int32_t *skip)
{
    int32_t y = SG_LY(k), yb = y + SG_PAD + SG_PH, x;
    uint32_t q, plen = graph_plen[s % PROJ_SLOTS][k], n = graph_pcell[s % PROJ_SLOTS][k], den = graph_pden[s % PROJ_SLOTS][k];
    if (!plen || !n)
        return;
    for (q = i; q < j; q++) {
        int32_t sx = SG_X0 + L->x[q] - off, wt = L->x[q + 1u] - L->x[q] - SG_GAP, a, b;
        uint32_t reps = chain_config.row[q].repeat ? chain_config.row[q].repeat : 1u, unit = song_unit(&chain_config.row[q]);
        uint32_t tot = reps * unit, pc = 0xFFFFFFFFu, pl = 0xFFFFFFFFu, pp = 0xFFFFFFFFu, gaps, notch;
        if (wt < 1)
            continue;
        a = sx > x0 ? sx : x0;
        b = q + 1u == j ? sx + wt : sx + wt + SG_GAP;  /* (inside a run: on to the next section) */
        b = b < x1 ? b : x1;
        gaps = sg_muldiv((uint32_t)wt, plen, tot * n) >= 3u;   /* a cell 3 px or more: a gap between two */
        notch = reps > 1u && (uint32_t)wt / reps >= 4u;        /* the passes far enough apart: a notch between */
        for (x = sx; x < b; x++) {
            uint32_t r = (uint32_t)(x - sx), u = sg_muldiv(r < (uint32_t)wt ? r : (uint32_t)wt - 1u, tot, (uint32_t)wt);
            uint32_t pos = u % plen, cell = pos * n / plen, pass = u / unit, h;
            int edge = cell != pc || u / plen != pl, cut = notch && pass != pp && x > sx;
            uint16_t fill, bar;
            pc = cell;
            pl = u / plen;
            pp = pass;
            if (x < a || (x >= skip[0] && x < skip[1]) || (x >= skip[2] && x < skip[3]))
                continue;
            fill = sg_fill_at(F, x);
            bar = fill == T_THEME ? T_INK : T_THEME;
            if (cut) {                                 /* a pass begins: the notch */
                cv_rect(x, y + SG_PAD, 1, SG_PH, T_SURF);
                continue;
            }
            if (gaps && edge && x > sx)
                continue;
            h = (den >> (2u * cell)) & 3u;
            if (h)
                cv_rect(x, yb - (int32_t)(h * SG_PH / 3u), 1, (int32_t)(h * SG_PH / 3u), bar);
            else
                cv_rect(x, yb - 1, 1, 1, ux_mix(fill, bar, 30));
        }
    }
}
/* lane k's block of sections i .. j - 1 on slot s; c: the cursor's section when it is in this lane, else past it;
 * sp: the playhead on screen (-100: none) */
static void sg_block(const song_lay_t *L, int32_t off, uint32_t k, uint32_t i, uint32_t j, uint32_t s, uint32_t c,
                     int32_t sp)
{
    int32_t hi = SG_X0 + SG_W, y = SG_LY(k), bx = SG_X0 + L->x[i] - off, bw = L->x[j] - L->x[i] - SG_GAP, lx, w;
    int32_t x0 = bx > SG_X0 ? bx : SG_X0, x1 = bx + bw < hi ? bx + bw : hi, skip[4] = {0, 0, 0, 0};
    int saved = graph_project_used(s), cur = c >= i && c < j;
    sg_fill_t F = {0, 0, 0, 0, 0};
    uint32_t p = chain.running && chain.row >= i && chain.row < j ? chain.row : 0xFFu;
    if (x1 <= x0)
        return;
    if (!saved) {                                      /* not saved: an outline, the letter DIM */
        if (cur) {
            int32_t cx = SG_X0 + L->x[c] - off, cw = L->x[c + 1u] - L->x[c] - SG_GAP;
            sg_frame(bx, bw, y, SG_LH, 1, SG_X0, hi, T_DIM);
            sg_frame(cx, cw, y, SG_LH, 2, SG_X0, hi, T_THEME);
            sg_letter((cx > SG_X0 ? cx : SG_X0) + SG_PAD, x1, y, s, T_THEME, T_SURF);
            return;
        }
        sg_frame(bx, bw, y, SG_LH, 1, SG_X0, hi, T_DIM);
        sg_letter(x0 + SG_PAD, x1, y, s, T_DIM, T_SURF);
        return;
    }
    cv_rrect(x0, y, x1 - x0, SG_LH, x0 != bx || x1 != bx + bw ? 0 : 2, T_RAISE, T_SURF);
    if (p != 0xFFu && sp >= SG_X0) {                   /* playing here: the part played */
        int32_t a = SG_X0 + L->x[p] - off;
        F.pf = ux_mix(T_RAISE, T_ACCENT, 35);
        F.p0 = a > x0 ? a : x0;
        F.p1 = sp + 2 < x1 ? sp + 2 : x1;              /* (its right corners under the playhead) */
        if (F.p1 > F.p0) {                             /* (no cell of its own: the letter may cross its end) */
            int32_t e = F.p0 == bx && ux.style != ST_LINE && F.p1 - F.p0 > 2 ? 2 : 0;   /* the block's rounded end */
            cv_rect(F.p0 + e, y, F.p1 - F.p0 - e, SG_LH, F.pf);
            if (e) {
                cv_rect(F.p0, y + 2, 1, SG_LH - 4, F.pf);
                cv_rect(F.p0 + 1, y + 1, 1, SG_LH - 2, F.pf);
            }
        }
    }
    if (cur) {                                         /* the cell selected */
        int32_t cx = SG_X0 + L->x[c] - off, cw = L->x[c + 1u] - L->x[c] - SG_GAP;
        F.c0 = cx > SG_X0 ? cx : SG_X0;
        F.c1 = cx + cw < hi ? cx + cw : hi;
        if (F.c1 > F.c0)
            cv_rrect(F.c0, y, F.c1 - F.c0, SG_LH, j - i == 1u && F.c0 == cx && F.c1 == cx + cw ? 2 : 0, T_THEME, T_SURF);
    }
    lx = x0 + SG_PAD;                                  /* the letters: the block's, the cell's (when it starts later) */
    if (!(F.c1 > F.c0 && lx >= F.c0 && lx < F.c1) && (w = sg_letter(lx, F.c1 > F.c0 && F.c0 > lx ? F.c0 : x1, y, s, T_TEXT, sg_fill_at(&F, lx)))) {
        skip[0] = lx - 1;
        skip[1] = lx + w + 2;
    }
    if (F.c1 > F.c0 && (w = sg_letter(F.c0 + SG_PAD, F.c1, y, s, T_INK, T_THEME))) {
        skip[2] = F.c0 + SG_PAD - 1;
        skip[3] = F.c0 + SG_PAD + w + 2;
    }
    sg_picture(L, off, k, i, j, s, x0, x1, &F, skip);
}
static void graph_song(void)
{
    song_lay_t L;
    const aafont_t *fl = &AF_M;                       /* the line: the selected cell's detail and the length, M */
    int32_t off, px, sp, hi = SG_X0 + SG_W, bx, x0, ly = SG_IY - (AF_M_CAP_Y + AF_M_CAP_H);
    int32_t hd = sg_is_hd(), csz = hd ? 22 : 16;
    uint32_t i, j, k, c = song_cur(), lane = ui.song_trk % NTRK, total, bars;
    char b[24], a[12];
    if (hd) {
        cv_text_on(12, 10, &AF_M, "SONG CHAIN", T_THEME, T_SURF);
        cv_text_r(hi, 14, &AF_S, chain.running ? "PLAYING" : "PATTERN CHAIN",
                  chain.running ? T_ACCENT : T_MID, T_SURF);
    }
    song_layout(&L);
    off = song_follow(&L);
    px = song_playx(&L);
    sp = px >= 0 ? SG_X0 + px - off : -100;
    total = L.u0[L.n];
    bars = (total + SG_BARU - 1u) / SG_BARU;
    for (k = 0; k < NTRK; k++)                        /* the lanes' cushions */
        cv_trk(SG_TX, SG_LY(k) + (SG_LH - csz) / 2, csz, k, k == lane ? T_ACCENT : T_MID, T_SURF);
    for (i = 1; i < L.n; i++) {                       /* the sections' boundaries, faint, behind the blocks */
        int32_t x = SG_X0 + L.x[i] - off - 1;
        if (x >= SG_X0 && x < hi)
            cv_rect(x, SG_Y, 1, SG_H, T_LINE);
    }
    for (k = 0; k < NTRK; k++)                        /* the lanes: a block per run of one slot, "-" a faint line */
        for (i = 0; i < L.n; i = j) {
            uint32_t s = chain_config.row[i].slot[k];
            for (j = i + 1u; j < L.n && chain_config.row[j].slot[k] == s; j++)
                ;
            if (s < 4u) {
                sg_block(&L, off, k, i, j, s, k == lane ? c : CHAIN_ROWS, sp);
            } else {
                int32_t sx = SG_X0 + L.x[i] - off, ex = SG_X0 + L.x[j] - off - SG_GAP;
                sx = sx > SG_X0 ? sx : SG_X0;
                ex = ex < hi ? ex : hi;
                if (ex > sx)
                    cv_rect(sx, SG_LY(k) + SG_LH / 2, ex - sx, 1, T_LINE);
                if (k == lane && c >= i && c < j)      /* the cursor on a silent cell: its outline */
                    sg_frame(SG_X0 + L.x[c] - off, L.x[c + 1u] - L.x[c] - SG_GAP, SG_LY(k), SG_LH, 1, SG_X0, hi, T_THEME);
            }
        }
    if (L.add) {                                       /* + ADD */
        bx = SG_X0 + L.x[L.n] - off;
        x0 = bx > SG_X0 ? bx : SG_X0;
        if ((bx + SG_ADDW < hi ? bx + SG_ADDW : hi) > x0) {
            int32_t x1 = bx + SG_ADDW < hi ? bx + SG_ADDW : hi;
            sg_dash(bx, SG_ADDW, SG_X0, hi, c == L.n ? T_THEME : T_DIM);
            if (text_w(fl, "+") <= x1 - x0 - 4) {
                GFX_HOOK_ALIGN(x0, SG_Y, x1, SG_Y + SG_H, AL_HV, "song + ADD centred");
                if (fl == &AF_M) cv_text_in(x0, SG_Y + CAP_IN(M, SG_H), x1 - x0, &AF_M, "+", c == L.n ? T_THEME : T_DIM, T_SURF);
                else cv_text_in(x0, SG_Y + CAP_IN(S, SG_H), x1 - x0, &AF_S, "+", c == L.n ? T_THEME : T_DIM, T_SURF);
            }
        }
    }
    if (L.n) {                                         /* the ruler: a tick a bar, every 4th longer with its number */
        int32_t r0 = SG_X0 + L.x[0] - off, r1 = SG_X0 + L.x[L.n] - off - SG_GAP, last = -100;
        int32_t lx[24];                                /* the numbers, drawn after the ticks */
        uint32_t bar, lb[24], nl = 0;
        r0 = r0 > SG_X0 ? r0 : SG_X0;
        r1 = r1 < hi ? r1 : hi;
        if (r1 > r0) cv_rect(r0, SG_RY, r1 - r0, 1, T_LINE);
        if (sp >= SG_X0 && sp < hi - 1) {              /* the playhead, across the lanes (INK on the cell selected) */
            for (k = 0; k < NTRK; k++) {
                uint32_t s = c < L.n ? chain_config.row[c].slot[k] : CHAIN_SILENT;
                int on = k == lane && s < 4u && graph_project_used(s) && sp >= SG_X0 + L.x[c] - off &&
                         sp + 2 <= SG_X0 + L.x[c + 1u] - off - SG_GAP;
                cv_rect(sp, SG_LY(k), 2, SG_LH + (k + 1u < NTRK ? SG_LG : 0), on ? T_INK : T_ACCENT);
            }
            cv_rect(sp, SG_Y + SG_H, 2, SG_RY - SG_Y - SG_H + 6, T_ACCENT);
        }
        for (i = 0; i < L.n; i++) {
            uint32_t u1 = L.u0[i + 1u], w = (uint32_t)(L.x[i + 1u] - L.x[i]);
            bx = SG_X0 + L.x[i] - off;
            if (bx >= hi || bx + (int32_t)w < SG_X0)
                continue;
            bar = (L.u0[i] + SG_BARU - 1u) / SG_BARU;  /* (from the view's left edge) */
            if (bx < SG_X0) {
                uint32_t uv = L.u0[i] + sg_muldiv((uint32_t)(SG_X0 - bx), u1 - L.u0[i], w);
                bar = uv / SG_BARU > bar ? uv / SG_BARU : bar;
            }
            for (; bar * SG_BARU < u1 || (i + 1u == L.n && bar * SG_BARU == u1); bar++) {
                int32_t x = SG_X0 + song_ux(&L, bar * SG_BARU) - off, lg = !(bar % 4u);
                if (i + 1u == L.n && bar * SG_BARU == u1) x = r1 - 1;   /* (the song's end: its last section's edge) */
                if (x > hi - 1)
                    break;
                if (x < SG_X0)
                    continue;
                cv_rect(x, SG_RY + 1, 1, lg ? 5 : 2, lg ? T_MID : T_DIM);
                if (lg && bar * SG_BARU < total && nl < 24u) {
                    lx[nl] = x;
                    lb[nl++] = bar + 1u;
                }
            }
        }
        for (k = 0; k < nl; k++) {                     /* each number right of its tick, where it has room */
            int32_t w;
            fmt_int(a, (int32_t)lb[k]);
            w = text_w(&AF_S, a);
            if (lx[k] + 3 > last + 4 && lx[k] + 3 + w <= hi && (sp + 2 <= lx[k] + 2 || sp > lx[k] + 4 + w))
                last = cv_text_on(lx[k] + 3, SG_RY + 4 - AF_S_CAP_Y, &AF_S, a, T_DIM, T_SURF);
        }
    }
    /* one line: the song's length right (where it fits), the selected cell's project left */
    x0 = hi;
    if (L.n) {
        fmt_int(b, (int32_t)bars);
        str_cpy(b + str_len(b), bars == 1u ? " BAR" : " BARS", 6);
        x0 = hi - text_w(fl, b);
        cv_text_on(x0, ly, fl, b, T_MID, T_SURF);
    }
    if (c < L.n) {
        uint32_t s = chain_config.row[c].slot[lane];
        if (s >= 4u)
            cv_free_text(SG_X0, ly, fl, "SILENT", T_DIM, T_SURF, x0 - 10 - SG_X0);
        else if (!graph_project_used(s))
            cv_free_text(SG_X0, ly, fl, "NOT SAVED", T_DIM, T_SURF, x0 - 10 - SG_X0);
        else if (graph_project_name(s)[0])
            cv_free_text(SG_X0, ly, fl, graph_project_name(s), T_MID, T_SURF, x0 - 10 - SG_X0);
    } else {                                           /* + ADD: how */
        for (i = 0; i < 4u && !graph_project_used(i); i++)
            ;
        cv_free_hint(SG_X0, ly + AF_M_CAP_Y + AF_M_CAP_H - AF_S_CAP_Y - AF_S_CAP_H,   /* (a key hint: S) */
                     i < 4u ? "[K3] ADD SECTION" : "[SAVE] PROJECT A-D", T_MID, T_SURF, x0 - 10 - SG_X0);
    }
}

#endif /* FL_UI_GRAPH_HOME_HD_C */
