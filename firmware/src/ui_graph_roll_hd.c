/* SPDX-License-Identifier: GPL-3.0-only */
/* Wide 480/800 Piano Roll HD renderer — extracted from ui_graph.c (Ola R8 unity-build split). */

static void graph_roll_wide_content(const track_t *t, uint16_t c, int32_t gh)
{
    uint32_t len = (uint32_t)clamp((int32_t)seq_eff_len(t), 1, NSTEP);
    uint32_t show32 = (len > 16u);
    int show_ph = (song.playing || song.paused) ? 1 : 0;
    uint32_t ph_idx = (uint32_t)(t->seq_idx % len);
    uint16_t ph_col = song.paused ? T_WARN : T_ACCENT;
    uint32_t active_step = (show_ph && !follow.hold) ? ph_idx : (ui.cursor % len);
    uint32_t base = show32 ? ((active_step / 32u) * 32u) : ((active_step / 16u) * 16u);
    uint32_t ncol = base < len ? (len - base < (show32 ? 32u : 16u) ? len - base : (show32 ? 32u : 16u)) : 0u;
    uint32_t trk_i = trk_index(t), i;
    int32_t W = (int32_t)(cv_w ? cv_w : 480u);
    int32_t hd = (W >= 640 && gh >= 240);
    int32_t cw = hd ? (show32 ? 22 : 44) : (show32 ? 13 : 26);
    int32_t x0 = hd ? (detail_on() ? 66 : drum_track(t) ? 80 : 56) : (detail_on() ? 42 : drum_track(t) ? 48 : 36);
    int32_t hdr_y = hd ? 40 : 20;
    char hdr[48], nb[8];

    cv_rrect(3, 0, W - 6, gh, 5, T_SURF, T_BG);
    /* Header bar inside wide SEQ panel */
    {
        int32_t bw = hd ? 144 : 96, bh = hd ? 24 : 14, by = hd ? 8 : 4;
        cv_rrect(hd ? 12 : 8, by, bw, bh, 3, T_ACCENT, T_SURF);
        cv_text_in(hd ? 12 : 8, by + (bh - AF_S.h) / 2, bw, &AF_S, "STEP SEQUENCER", T_INK, T_ACCENT);
        str_cpy(hdr, detail_on() ? "DETAIL 1/64" : drum_track(t) ? "DRUM GRID" : "PIANO ROLL", sizeof hdr);
        str_cpy(hdr + str_len(hdr), "   STEPS ", sizeof hdr - str_len(hdr));
        fmt_int(hdr + str_len(hdr), (int32_t)base + 1);
        str_cpy(hdr + str_len(hdr), "-", sizeof hdr - str_len(hdr));
        fmt_int(hdr + str_len(hdr), (int32_t)(base + ncol));
        str_cpy(hdr + str_len(hdr), "/", sizeof hdr - str_len(hdr));
        fmt_int(hdr + str_len(hdr), (int32_t)len);
        cv_text_on((hd ? 12 : 8) + bw + (hd ? 12 : 8), by + (bh - AF_S.h) / 2, &AF_S, hdr, T_TEXT, T_SURF);
    }
    {
        char info[48];
        if (show_ph) {
            uint32_t bar = (ph_idx / 16u) + 1u;
            uint32_t beat = ((ph_idx % 16u) / 4u) + 1u;
            uint32_t sub = (ph_idx % 4u) + 1u;
            str_cpy(info, song.paused ? "PAUSE " : "PLAY ", sizeof info);
            fmt_int(info + str_len(info), (int32_t)ph_idx + 1);
            str_cpy(info + str_len(info), "/", sizeof info - str_len(info));
            fmt_int(info + str_len(info), (int32_t)len);
            if (hd) {
                str_cpy(info + str_len(info), "  B", sizeof info - str_len(info));
                fmt_int(info + str_len(info), (int32_t)bar);
                str_cpy(info + str_len(info), ":", sizeof info - str_len(info));
                fmt_int(info + str_len(info), (int32_t)beat);
                str_cpy(info + str_len(info), ".", sizeof info - str_len(info));
                fmt_int(info + str_len(info), (int32_t)sub);
                if ((ui.cursor % len) != ph_idx) {
                    str_cpy(info + str_len(info), "  ED ", sizeof info - str_len(info));
                    fmt_int(info + str_len(info), (int32_t)(ui.cursor % len) + 1);
                }
            }
            cv_text_r(W - (hd ? 14 : 10), hd ? 10 : 5, &AF_S, info, ph_col, T_SURF);
        } else {
            const step_t *cs = &seq_eff_steps(t)[ui.cursor % len];
            str_cpy(info, "ST ", sizeof info);
            fmt_int(info + 3, (int32_t)(ui.cursor % len) + 1);
            str_cpy(info + str_len(info), "/", sizeof info - str_len(info));
            fmt_int(info + str_len(info), (int32_t)len);
            if (cs->time == ST_NOTE && cs->n) {
                note_name(nb, cs->note[0]);
                str_cpy(info + str_len(info), " ", sizeof info - str_len(info));
                str_cpy(info + str_len(info), nb, sizeof info - str_len(info));
                str_cpy(info + str_len(info), " V:", sizeof info - str_len(info));
                fmt_int(info + str_len(info), (int32_t)step_vel(cs));
            } else if (cs->time == ST_TIE) {
                str_cpy(info + str_len(info), " TIE", sizeof info - str_len(info));
            } else {
                str_cpy(info + str_len(info), " --", sizeof info - str_len(info));
            }
            cv_text_r(W - (hd ? 14 : 10), hd ? 10 : 5, &AF_S, info, T_THEME, T_SURF);
        }
    }
    cv_rect(hd ? 12 : 8, hdr_y, W - (hd ? 24 : 16), 1, T_RAISE);

    if (detail_on()) {
        static const char *const NAME[4] = {"CHN", "RAT", "NDG", "VEL"};
        static const uint16_t LY_SD[4] = {26, 82, 126, 170}, LH_SD[4] = {46, 34, 34, 52};
        static const uint16_t LY_HD[4] = {52, 152, 232, 312}, LH_HD[4] = {88, 68, 68, 86};
        const uint16_t *LY = hd ? LY_HD : LY_SD;
        const uint16_t *LH = hd ? LH_HD : LH_SD;
        int32_t top_f = LY[0] - 4, bot_f = LY[3] + LH[3] + 4;
        uint32_t l;
        for (l = 0; l < 4u; l++) {
            int32_t yb = (int32_t)LY[l] + (int32_t)LH[l];
            cv_rect(x0, yb, (int32_t)ncol * cw + 1, 1, T_GRID);
            cv_text_on(hd ? 14 : 10, (int32_t)LY[l] + ((int32_t)LH[l] - AF_S.h) / 2, &AF_S,
                       NAME[l], ui.hot_t && ui.hot_col == l ? T_ACCENT : T_MID, T_SURF);
        }
        for (i = 0; i < ncol; i++) {
            uint32_t si = base + i;
            const step_t *st = &seq_eff_steps(t)[si];
            int32_t x = x0 + (int32_t)i * cw;
            uint16_t hi = si == ui.cursor ? T_ACCENT : c;
            if (si == ui.cursor) {
                if (show_ph) draw_cursor_brackets(x, top_f, cw + 1, bot_f - top_f, T_MID);
                else cv_frame(x, top_f, cw + 1, bot_f - top_f, T_TEXT);
            }
            if (show_ph && si == ph_idx) {
                int32_t px_bar = x + cw / 2 - (hd ? 1 : 0);
                cv_rect(px_bar, top_f, hd ? 3 : 2, bot_f - top_f, ph_col);
                cv_rect(px_bar - (hd ? 3 : 2), top_f - (hd ? 3 : 2), hd ? 9 : 6, hd ? 4 : 3, ph_col);
            }
            for (l = 0; l < 4u; l++) {
                uint32_t k = SD_KIND[l];
                int32_t v = ev_sval(st, k), y = (int32_t)LY[l], h = (int32_t)LH[l], set = v != ev_sdefv(k), bh;
                uint16_t col;
                if (!sd_takes(st, k) && !set) {
                    cv_rect(x + cw / 2 - 1, y + h - 3, 2, 2, T_DIM);
                    continue;
                }
                col = !sd_takes(st, k) ? T_DIM : set ? hi : T_RAISE;
                if (k == EVK_CHANCE && v > 100) {
                    int32_t cd = v - 100, j, nb_c = cd < 10 ? COND_B[cd - 1] : 0;
                    int32_t step_h = hd ? 14 : 8, bar_h = hd ? 10 : 6;
                    for (j = 0; j < nb_c; j++)
                        cv_rect(x + 2, y + h - (bar_h + 1) - step_h * j, cw - 3, bar_h, j == COND_A[cd - 1] - 1 ? col : T_GRID);
                    if (!nb_c) cv_frame(x + 2, y + 2, cw - 3, h - 2, col);
                } else if (k == EVK_CHANCE) {
                    bh = v * h / 100;
                    cv_rect(x + 2, y + h - (bh < 2 ? 2 : bh), cw - 3, bh < 2 ? 2 : bh, col);
                } else if (k == EVK_RATCH) {
                    pr_split(x + 2, y + h / 3, cw - 3, hd ? 20 : 12, col, (uint32_t)v);
                } else if (k == EVK_NUDGE) {
                    if (set && (t->p[P_SQNT] || !ev_nudge_plays(t, st))) col = T_DIM;
                    cv_rect(x + cw / 2, y + 2, 1, h - 4, T_GRID);
                    if (!set) cv_rect(x + cw / 2 - 1, y + h / 2 - 1, 3, 3, col);
                    else cv_rect(x + cw / 2 - 1 + v * (cw / 2 - 2) / 8, y + 4, 3, h - 8, col);
                } else if (st->flags & SF_ACCENT) {
                    cv_rect(x + 2, y, cw - 3, h, sd_takes(st, k) ? T_TEXT : T_DIM);
                } else {
                    bh = v * h / 127;
                    cv_rect(x + 2, y + h - (bh < 2 ? 2 : bh), cw - 3, bh < 2 ? 2 : bh, col);
                }
            }
        }
        return;
    }

    if (drum_track(t)) {
        uint32_t l, mute = drum_mute[trk_i % NPART];
        int32_t y0 = hd ? 52 : 26, rh = hd ? 32 : 17;
        int32_t strip_lbl_y = hd ? 314 : 168, base_y = hd ? (gh - 18) : 228;
        int32_t max_bh = hd ? 62 : 44;
        for (l = 0; l < NLANE; l++) {
            int32_t y = y0 + (int32_t)l * rh;
            int sel = (l == ui.lane), mu = (int)((mute >> l) & 1u);
            uint16_t row = sel ? T_RAISE : T_SURF, hc = mu ? T_DIM : c, ac = mu ? T_DIM : T_ACCENT;
            const char *lname = hd ? drum_lane_name(t, l) : drum_lane_abbr(t, l);
            if (sel) cv_rrect(hd ? 12 : 8, y, W - (hd ? 24 : 18), rh - 2, 3, T_RAISE, T_SURF);
            cv_text_on(hd ? 16 : 12, y + (rh - AF_S.h) / 2, &AF_S, lname, mu ? T_DIM : sel ? T_ACCENT : T_MID, row);
            if (mu) cv_icon_in(hd ? 64 : 31, y + (rh - 14) / 2, 0, rh - 2, 12, ICON_MUTE, T_DIM, row);
            for (i = 0; i < ncol; i++) {
                const step_t *st = &seq_eff_steps(t)[base + i];
                uint32_t b = 1u << l;
                int32_t x = x0 + (int32_t)i * cw;
                int32_t pw = cw - 3;
                if ((step_lanes(st) & b) && step_ratchet(st) > 1u)
                    pr_split(x + 1, y + 3, pw, rh - 7, (step_accents(st) & b) ? ac : hc, step_ratchet(st));
                else if (step_lanes(st) & b)
                    cv_rrect(x + 1, y + 3, pw, rh - 7, 2, (step_accents(st) & b) ? ac : hc, row);
                else
                    cv_rect(x + pw / 2, y + rh / 2 - 1, 2, 2, i % 4u == 0u || sel ? T_MID : T_DIM);
                if (sel && base + i == ui.cursor) {
                    if (show_ph) draw_cursor_brackets(x, y + 1, pw + 2, rh - 3, T_TEXT);
                    else cv_frame(x, y + 1, pw + 2, rh - 3, T_TEXT);
                }
            }
        }
        if (show_ph && ph_idx >= base && ph_idx < base + ncol) {
            int32_t px_bar = x0 + (int32_t)(ph_idx - base) * cw + cw / 2 - (hd ? 1 : 0);
            cv_rect(px_bar, y0 - 4, hd ? 3 : 2, (int32_t)NLANE * rh + 6, ph_col);
            cv_rect(x0 + (int32_t)(ph_idx - base) * cw + 1, y0 - 6, cw - 3, hd ? 3 : 2, ph_col);
        }
        /* Bottom Velocity / Lock strip */
        cv_text(hd ? 14 : 10, strip_lbl_y, &AF_S, "VEL / LOCK", T_DIM);
        cv_rect(x0, base_y, (int32_t)ncol * cw, 1, T_RAISE);
        for (i = 0; i < ncol; i++) {
            uint32_t si = base + i;
            const step_t *st = &seq_steps(t)[si];
            int32_t bx = x0 + (int32_t)i * cw + 1, bw = cw - 3;
            int32_t vel = step_on(st) ? (step_vel(st) ? step_vel(st) : 100) : 0;
            int32_t bh = vel ? clamp(vel * max_bh / 127, 3, max_bh) : 2;
            cv_rrect(bx, base_y - 1 - bh, bw, bh, 1, si == ui.cursor ? T_ACCENT : (vel ? c : T_DIM), T_SURF);
            if (motion_step_locked(trk_i, si))
                cv_rect(bx, base_y + 2, bw, 2, T_ACCENT);
        }
        return;
    }

    /* Melodic Wide Piano Roll + Full-Width Velocity & Ratchet Strip */
    {
        uint32_t mask = scale_mask(t), held = pr_held();
        int32_t r, y0 = hd ? 48 : 24, rh = hd ? 12 : 6, rows = PR_ROWS, ybot = y0 + rows * rh, gw = (int32_t)ncol * cw + 1;
        int32_t kx = hd ? 38 : 25, kw = hd ? 14 : 9, kb = hd ? 8 : 5;
        int32_t strip_lbl_y = hd ? (ybot + 6) : 158, base_y = hd ? (gh - 16) : 228;
        int32_t max_bh = hd ? (base_y - strip_lbl_y - 26) : 44;
        if (max_bh < 28) max_bh = 28;
        for (r = 0; r < rows; r++) {
            int32_t n = (int32_t)proll.lo + rows - 1 - r, y = y0 + r * rh;
            uint32_t pc = (uint32_t)n % 12u;
            int in = mask == 0xFFFu ? !KEY_BLACK[pc] : (int)((mask >> ((uint32_t)(n - t->p[P_ROOT] + 120) % 12u)) & 1u);
            if (in)
                cv_rect(x0, y, gw, rh, T_LANE);
            if ((held >> r) & 1u)
                cv_rect(kx, y, kw, rh - 1, T_ACCENT);
            else
                cv_rect(kx, y, KEY_BLACK[pc] ? kb : kw, rh - 1, KEY_BLACK[pc] ? T_DIM : T_RAISE);
            if (pc == 0u) {
                int32_t b[4];
                cv_rect(x0, y + rh - 1, gw, 1, T_RAISE);
                note_name(nb, (uint32_t)n);
                text_ink(&AF_S, nb, b);
                cv_text_on(kx - 2 - b[2], y - (hd ? 2 : 4), &AF_S, nb, T_DIM, T_SURF);
            }
        }
        for (i = 0; i <= ncol; i++)
            cv_rect(x0 + (int32_t)i * cw, y0, 1, ybot - y0, i % 4u ? T_GRID : T_RAISE);
        for (i = 0; i < ncol; i++) {
            uint32_t si = base + i, s = pr_src(t, si, len), nx = (si + 1u) % len;
            const step_t *st, *ns = &seq_eff_steps(t)[nx];
            int32_t x = x0 + (int32_t)i * cw;
            uint16_t tc = (T_TRK(trk_i) == T_ACCENT) ? c : T_TRK(trk_i);
            uint16_t col;
            if (si == ui.cursor) {
                if (show_ph) draw_cursor_brackets(x, y0 - 2, cw + 1, ybot - y0 + 4, T_MID);
                else cv_frame(x, y0 - 2, cw + 1, ybot - y0 + 4, T_TEXT);
            }
            if (show_ph && si == ph_idx) {
                int32_t px_bar = x + cw / 2 - (hd ? 1 : 0);
                cv_rect(px_bar, y0 - 1, hd ? 3 : 2, ybot - y0 + 2, ph_col);
                cv_rect(px_bar - (hd ? 3 : 2), y0 - (hd ? 5 : 3), hd ? 9 : 6, hd ? 4 : 3, ph_col);
            }
            if (s == NSTEP)
                continue;
            st = &seq_eff_steps(t)[s];
            col = (s == ui.cursor || si == ui.cursor) ? T_ACCENT : tc;
            {
                uint32_t j, hits = (s == si) ? step_ratchet(st) : 1u;
                int32_t bx = (s == si) ? x + 2 : x - 1, bw = (s == si) ? cw - 3 : cw;
                int32_t first_y = -10000;
                for (j = 0; j < 4u + NLANE; j++) {
                    int32_t n = pr_note(st, j), ny;
                    if (n < 0) continue;
                    ny = y0 + ((int32_t)proll.lo + rows - 1 - n) * rh;
                    if (first_y < -1000) first_y = ny;
                    if (ny < y0) pr_split(bx, y0, bw, 1, col, hits);
                    else if (ny >= ybot) pr_split(bx, ybot - 1, bw, 1, col, hits);
                    else if (st->flags & SF_ACCENT) pr_split(bx, ny, bw, rh, col == T_ACCENT ? col : T_TEXT, hits);
                    else pr_split(bx, ny + 1, bw, rh - 2, col, hits);
                }
                if ((st->flags & SF_SLIDE) && step_ratchet(st) == 1u &&
                    ns->time == ST_NOTE && ns->n && first_y >= y0 && first_y < ybot) {
                    int32_t ny2 = clamp(y0 + ((int32_t)proll.lo + rows - 1 - (int32_t)ns->note[0]) * rh, y0, ybot - rh);
                    cv_line(x + cw - 2, first_y + 2, x + cw + 2, ny2 + 2, T_TEXT);
                }
            }
        }
        /* Full-width Velocity / Ratchet / Lock / Chance strip */
        cv_text(hd ? 12 : 8, strip_lbl_y, &AF_S, "VEL / RATCHET / LOCK", T_DIM);
        cv_rect(x0, base_y, (int32_t)ncol * cw, 1, T_RAISE);
        for (i = 0; i < ncol; i++) {
            uint32_t si = base + i;
            const step_t *st = &seq_eff_steps(t)[si];
            int32_t bx = x0 + (int32_t)i * cw + 2, bw = cw - 4;
            int32_t vel = (st->time == ST_NOTE) ? step_vel(st) : 0;
            int32_t bh = vel ? clamp(vel * max_bh / 127, 3, max_bh) : 2;
            uint32_t rat = (st->time == ST_NOTE) ? step_ratchet(st) : 0u;
            uint16_t vcol = (show_ph && si == ph_idx) ? ph_col : (si == ui.cursor ? T_TEXT : (vel ? c : T_DIM));
            cv_rrect(bx, base_y - 1 - bh, bw, bh, 1, vcol, T_SURF);
            if (show_ph && si == ph_idx)
                cv_rect(bx, base_y + 4, bw, hd ? 3 : 2, ph_col);
            if (rat > 1u) {
                uint32_t r2;
                for (r2 = 0u; r2 < rat && r2 < 4u; r2++)
                    cv_rect(bx + (int32_t)r2 * (hd ? 3 : 2), strip_lbl_y + (hd ? 18 : 16), hd ? 2 : 1, 5, T_THEME);
            }
            if (motion_step_locked(trk_i, si))
                cv_rect(bx, base_y + 2, bw, 2, T_ACCENT);
        }
    }
}

static void graph_roll_wide_480(const track_t *t, uint16_t c)
{
    uint32_t w = ul_is_hd() ? uig_host_w() : 480u;
    uint32_t gh = graph_h(), y0, bh = ul_is_hd() ? gh : 120u;
    for (y0 = 0u; y0 < gh; y0 += bh) {
        uint32_t sh = (y0 + bh <= gh) ? bh : (gh - y0);
        cv_begin(w, sh, T_BG);
        cv_oy = -(int32_t)y0;
        graph_roll_wide_content(t, c, (int32_t)gh);
        cv_oy = 0;
        cv_blit(0u, graph_y() + y0);
    }
}

static void graph_morph_wide_content(uint16_t col, int32_t gh)
{
    static const char *const SECT_DESC[UL_MUT_SECT_N] = {
        "ALL: Osc + Flt + Env + Mod + FX",
        "OSC: E0..3, E6..7, Sub, Detune, Drift",
        "FLT: Cutoff, Reso, Twin ZDF, EnvAmt",
        "ENV: ADSR, Env2, Cycle, MSEG (Safe)",
        "MOD: LFO1/2, 4-Mod, 24-Slot Matrix",
        "FX: Sends, Ins 1..3 (Smart Explorer)"
    };
    uint32_t ti = song.sel % NTRK, i;
    uint32_t amt = ui.mph_amt ? ui.mph_amt : 40u;
    int wild = ul_ext.mph_wild != 0u;
    int undo_ok = ul_mut_undo_avail(ti);
    int32_t W = (int32_t)(cv_w ? cv_w : 480u);
    int32_t hd = (W >= 640 && gh >= 240);
    int32_t hw = hd ? (int32_t)ul_half_w() : 240;
    int32_t rw = W - hw;
    int32_t rx = hw + 3;
    char b[36];

    /* Left Panel: Classic Morph A <-> B + 6 Animated Bars */
    cv_rrect(3, 0, hw - 6, gh, 5, T_SURF, T_BG);
    graph_morph_pane(3, hw - 6, hd ? 12 : 8, hd ? (gh - 24) : gh, T_SURF, col);

    /* Right Panel: Section-Wise Mutator Studio */
    cv_rrect(rx, 0, rw - 6, gh, 5, T_SURF, T_BG);
    {
        int32_t px0 = rx + (hd ? 14 : 10);
        int32_t iw = rw - 6 - (hd ? 28 : 20);
        int32_t bw = hd ? 84 : 56, bh = hd ? 24 : 16;
        cv_text_on(px0, hd ? 12 : 8, hd ? &AF_M : &AF_S, "SECTION-WISE MUTATOR", T_THEME, T_SURF);
        cv_rrect(px0 + iw - bw, hd ? 10 : 5, bw, bh, 4, wild ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(px0 + iw - bw, (hd ? 10 : 5) + (bh - AF_S.h) / 2, bw, &AF_S,
                   wild ? "WILD" : "SMART", wild ? T_INK : T_TEXT, wild ? T_ACCENT : T_RAISE);
        cv_rect(px0, hd ? 42 : 25, iw, 1, T_RAISE);

        /* 6 Section Pills (2 rows x 3 cols) */
        {
            int32_t pg = hd ? 10 : 4;
            int32_t pw_p = (iw - 2 * pg) / 3;
            int32_t ph_p = hd ? 42 : 22;
            int32_t py0 = hd ? 56 : 32;
            for (i = 0; i < UL_MUT_SECT_N; i++) {
                int32_t px = px0 + (int32_t)(i % 3u) * (pw_p + pg);
                int32_t py = py0 + (int32_t)(i / 3u) * (ph_p + (hd ? 10 : 6));
                int act = (i == (ul_mut_sect % UL_MUT_SECT_N));
                cv_rrect(px, py, pw_p, ph_p, 4, act ? T_ACCENT : T_RAISE, T_SURF);
                cv_text_in(px, py + (ph_p - AF_S.h) / 2, pw_p, &AF_S, UL_MUT_NAMES[i],
                           act ? T_INK : T_TEXT, act ? T_ACCENT : T_RAISE);
            }
        }

        /* Intensity Bar + Undo Status */
        {
            int32_t iy = hd ? 168 : 94;
            int32_t uw = hd ? 116 : 76, uh = hd ? 22 : 15;
            int32_t bar_y = iy + (hd ? 28 : 18);
            int32_t bar_h = hd ? 16 : 10;
            int32_t mw = clamp((int32_t)amt * (iw - 4) / 127, 4, iw - 4);
            str_cpy(b, "INTENSITY ", sizeof b);
            fmt_int(b + 10, (int32_t)amt * 100 / 127);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
            cv_text_on(px0, iy, hd ? &AF_M : &AF_S, b, T_MID, T_SURF);
            cv_rrect(px0 + iw - uw, iy, uw, uh, 4, undo_ok ? T_THEME : T_BG, T_SURF);
            cv_text_in(px0 + iw - uw, iy + (uh - AF_S.h) / 2, uw, &AF_S,
                       undo_ok ? "UNDO READY" : "NO SNAP", undo_ok ? T_INK : T_DIM, undo_ok ? T_THEME : T_BG);

            cv_rrect(px0, bar_y, iw, bar_h, 4, T_BG, T_SURF);
            cv_rrect(px0 + 2, bar_y + 2, mw, bar_h - 4, 3, wild ? T_ACCENT : T_THEME, T_BG);
        }

        /* Section Scope Summary Box */
        {
            int32_t sy = hd ? 228 : 130, sh = hd ? 78 : 48;
            cv_rrect(px0, sy, iw, sh, 5, T_BG, T_SURF);
            cv_free_text(px0 + 10, sy + (hd ? 12 : 6), &AF_S, SECT_DESC[ul_mut_sect % UL_MUT_SECT_N],
                         T_TEXT, T_BG, iw - 20);
            str_cpy(b, "MUTATIONS: ", sizeof b);
            fmt_int(b + 11, (int32_t)ul_mut_count);
            str_cpy(b + str_len(b), "   LAST: ", sizeof b - str_len(b));
            str_cpy(b + str_len(b), UL_MUT_NAMES[ul_mut_last_sect % UL_MUT_SECT_N], sizeof b - str_len(b));
            cv_text_on(px0 + 10, sy + (hd ? 44 : 26), &AF_S, b, T_MID, T_BG);
        }

        /* Footer Shortcuts inside Panel */
        if (hd) {
            cv_text_on(px0, gh - 84, &AF_S, "[OCT+] MUTATE SECTION NOW", T_ACCENT, T_SURF);
            cv_text_on(px0, gh - 58, &AF_S, "[ARP+K1] SECT  [ARP+K2] SMART/WILD", T_MID, T_SURF);
            cv_text_on(px0, gh - 32, &AF_S, "[ARP+K3] FX+ENV  [ARP+K4] UNDO LAST", T_DIM, T_SURF);
        } else {
            cv_text_on(px0, gh - 46, &AF_S, "[OCT+] MUTATE SECTION NOW", T_ACCENT, T_SURF);
            cv_text_on(px0, gh - 31, &AF_S, "[ARP+K1] SECT  [ARP+K2] SMART/WILD", T_MID, T_SURF);
            cv_text_on(px0, gh - 17, &AF_S, "[ARP+K3] FX+ENV  [ARP+K4] UNDO LAST", T_DIM, T_SURF);
        }
    }
}

static void graph_morph_wide_480(uint16_t col)
{
    uint32_t w = ul_is_hd() ? uig_host_w() : 480u;
    uint32_t gh = graph_h(), y0, bh = ul_is_hd() ? gh : 120u;
    for (y0 = 0u; y0 < gh; y0 += bh) {
        uint32_t sh = (y0 + bh <= gh) ? bh : (gh - y0);
        cv_begin(w, sh, T_BG);
        cv_oy = -(int32_t)y0;
        graph_morph_wide_content(col, (int32_t)gh);
        cv_oy = 0;
        cv_blit(0u, graph_y() + y0);
    }
}

static void sound_name(const track_t *t, char *b);

#include "ui_graph_panels_hd.c"

static void draw_graph_edit_right_480(const page_t *pg, const track_t *t, uint32_t ti, int32_t h);
#include "unleashed/ul_ui_w3_480.h"

static void draw_graph_edit_right_480(const page_t *pg, const track_t *t, uint32_t ti, int32_t h)
{
    ul_w3_draw_edit_right_480(pg, t, ti, T_TRK(ti), h);
}

static void ul_nlock_v2_ui_graph_left(uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    uint16_t tc = T_TRK(ti);
    int32_t h = (int32_t)graph_h(), pw_cv = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw_cv >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw_cv - 2 * px0;
    uint8_t sel_nt, base;
    int32_t ky0, kh, bh, kx0, kstep, kw, bw;
    char b[40], num[10], n_lo[8], n_hi[8];

    ul_modpro_ensure_defaults();
    ul_nlock_v2_ensure_defaults();
    if (h < 210) {
        ul_modpro_ui_graph(GR_NLOCK, c);
        return;
    }

    cv_oy = 0;
    sel_nt = ul_nlock_ui_note[ti] & 127u;
    base   = (uint8_t)clamp((int32_t)ul_nlock_ui_oct[ti], 0, 96);
    ky0    = hd ? 42 : 26;
    kh     = hd ? 156 : 104;
    bh     = (kh * 58) / 100;
    kstep  = (iw - (hd ? 4 : 0)) / 14;
    kw     = kstep - (hd ? 3 : 2);
    bw     = hd ? 16 : 10;
    kx0    = (pw_cv - 14 * kstep) / 2;

    cv_text_on(px0, hd ? 10 : 5, hd ? &AF_M : &AF_S, "NOTE LOCK", tc, T_SURF);
    {
        int32_t ax = hd ? 164 : 94, aw = hd ? 42 : 28, ah = hd ? 24 : 17, ay = hd ? 8 : 4;
        cv_rrect(ax, ay, aw, ah, 3, T_RAISE, T_SURF);
        cv_text_in(ax, ay + (ah - AF_S.h) / 2, aw, &AF_S, "<", T_TEXT, T_RAISE);
        cv_rrect(ax + aw + 6, ay, aw, ah, 3, T_RAISE, T_SURF);
        cv_text_in(ax + aw + 6, ay + (ah - AF_S.h) / 2, aw, &AF_S, ">", T_TEXT, T_RAISE);
    }
    fmt_int(b, ul_nlock_has[ti]);
    str_cpy(b + str_len(b), "/24", sizeof b - str_len(b));
    cv_text_r(pw_cv - px0, hd ? 12 : 5, &AF_S, b, ul_nlock_has[ti] ? T_ACCENT : T_MID, T_SURF);

    /* 2-Octave Keyboard Map (14 white keys + 10 black keys) */
    for (i = 0u; i < 14u; i++) {
        uint8_t nt = (uint8_t)(base + (i / 7u) * 12u + NLOCK_W_OFF[i % 7u]);
        int8_t klut = (nt < 128u) ? ul_nlock_lut[ti][nt] : 0;
        const ul_nlock_rule_t *kr = (klut > 0) ? &ul_nlock[ti][(uint32_t)(klut - 1)] : 0;
        int locked = (kr && kr->active);
        int has_v2 = (locked && kr->var_id > 0u);
        int sel    = (nt == sel_nt);
        int32_t kx = kx0 + (int32_t)i * kstep;
        uint16_t fill = sel ? T_ACCENT : (locked ? T_THEME : T_RAISE);
        cv_rrect(kx, ky0, kw, kh, 2, fill, T_SURF);
        if (locked)
            cv_rect(kx + kw / 2 - 2, ky0 + kh - 10, 5, 5, sel ? T_INK : (has_v2 ? T_TEXT : T_ACCENT));
    }
    for (i = 0u; i < 10u; i++) {
        uint32_t oct = i / 5u, idx5 = i % 5u;
        uint8_t nt = (uint8_t)(base + oct * 12u + NLOCK_B_OFF[idx5]);
        int8_t klut = (nt < 128u) ? ul_nlock_lut[ti][nt] : 0;
        const ul_nlock_rule_t *kr = (klut > 0) ? &ul_nlock[ti][(uint32_t)(klut - 1)] : 0;
        int locked = (kr && kr->active);
        int has_v2 = (locked && kr->var_id > 0u);
        int sel    = (nt == sel_nt);
        int32_t wpos = (int32_t)oct * 7 + NLOCK_B_WPOS[idx5];
        int32_t bx = kx0 + wpos * kstep + kstep - bw / 2 - 1;
        uint16_t fill = sel ? T_ACCENT : (locked ? tc : T_BG);
        cv_rrect(bx, ky0, bw, bh, 2, fill, T_SURF);
        if (!sel && !locked)
            cv_frame(bx, ky0, bw, bh, T_DIM);
        if (locked)
            cv_rect(bx + bw / 2 - 2, ky0 + bh - 8, 4, 4, sel ? T_INK : (has_v2 ? T_TEXT : T_ACCENT));
    }

    {
        int8_t lut = ul_nlock_lut[ti][sel_nt];
        const ul_nlock_rule_t *r = (lut > 0) ? &ul_nlock[ti][(uint32_t)(lut - 1)] : 0;
        int on = (r && r->active);
        uint8_t vid = (on && r->var_id <= UL_NLOCK_VAR_MAX) ? r->var_id : 0u;
        const ul_nlock_var_t *vr = (vid > 0u && ul_nlock_vars[ti][vid - 1u].active)
                                   ? &ul_nlock_vars[ti][vid - 1u] : 0;
        uint8_t ui_vi = vid ? (uint8_t)(vid - 1u) : (ul_nlock_ui_var[ti] % UL_NLOCK_VAR_MAX);
        int32_t sy = ky0 + kh + (hd ? 12 : 6);
        int32_t row_h = hd ? 34 : 22;
        uint32_t shown = 0u;
        int32_t sx = px0 + (hd ? 8 : 4);

        note_name(n_lo, base);
        note_name(n_hi, (uint32_t)clamp((int32_t)base + 23, 0, 127));
        note_name(num, sel_nt);

        cv_rrect(px0, sy, iw, row_h, 3, T_BG, T_SURF);
        str_cpy(b, num, sizeof b);
        str_cpy(b + str_len(b), " [", sizeof b - str_len(b));
        str_cpy(b + str_len(b), n_lo, sizeof b - str_len(b));
        str_cpy(b + str_len(b), "-", sizeof b - str_len(b));
        str_cpy(b + str_len(b), n_hi, sizeof b - str_len(b));
        str_cpy(b + str_len(b), "]", sizeof b - str_len(b));
        cv_text_on(px0 + 8, sy + (row_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);

        if (vid > 0u) {
            str_cpy(b, "V", sizeof b);
            if (vid < 10u) str_cpy(b + str_len(b), "0", sizeof b - str_len(b));
            fmt_int(num, vid);
            str_cpy(b + str_len(b), num, sizeof b - str_len(b));
            if (vr && vr->route_trk < NTRK) {
                str_cpy(b + str_len(b), "->T", sizeof b - str_len(b));
                fmt_int(num, (int32_t)vr->route_trk + 1);
                str_cpy(b + str_len(b), num, sizeof b - str_len(b));
            }
            cv_text_r(pw_cv - px0 - 6, sy + (row_h - AF_S.h) / 2, &AF_S, b, T_ACCENT, T_BG);
        } else {
            cv_text_r(pw_cv - px0 - 6, sy + (row_h - AF_S.h) / 2, &AF_S, on ? "LOCKED" : "FREE",
                      on ? T_ACCENT : T_DIM, T_BG);
        }

        /* Exact proportions kept for NOTE LOCK touch buttons */
        sy += row_h + (hd ? 10 : 7);
        {
            int32_t cw_b = hd ? 120 : 72, bw_b = iw - cw_b - 8;
            cv_rrect(px0, sy, bw_b, row_h, 3, T_RAISE, T_SURF);
            cv_text_in(px0, sy + (row_h - AF_S.h) / 2, bw_b, &AF_S,
                       ul_nlock_ui_page[ti] ? "K2-4: RES/PAN/LCK" : "K2-4: CUT/ENV/TUN", T_TEXT, T_RAISE);
            cv_rrect(px0 + bw_b + 8, sy, cw_b, row_h, 3, T_BG, T_SURF);
            cv_text_in(px0 + bw_b + 8, sy + (row_h - AF_S.h) / 2, cw_b, &AF_S, "CLR KEY",
                       on ? T_WARN : T_DIM, T_BG);
        }

        /* Per-note lock slot list (top) + VAR 1..16 selector strip (bottom) */
        sy += row_h + (hd ? 10 : 4);
        if (sy + (hd ? 74 : 42) <= h - 2) {
            int32_t slot_h = hd ? 32 : 19;
            int32_t pill_w = hd ? 86 : 51;
            int32_t pill_h = hd ? 24 : 15;
            cv_rrect(px0, sy, iw, slot_h, 3, T_BG, T_SURF);
            for (i = 0u; i < UL_NLOCK_MAX && shown < 4u; i++) {
                const ul_nlock_rule_t *sr = &ul_nlock[ti][i];
                if (!sr->active)
                    continue;
                note_name(num, sr->note);
                str_cpy(b, num, sizeof b);
                if (sr->var_id > 0u && sr->var_id <= UL_NLOCK_VAR_MAX) {
                    const ul_nlock_var_t *svr = &ul_nlock_vars[ti][sr->var_id - 1u];
                    if (svr->active && svr->route_trk < NTRK) {
                        str_cpy(b + str_len(b), ":T", sizeof b - str_len(b));
                        fmt_int(num, (int32_t)svr->route_trk + 1);
                        str_cpy(b + str_len(b), num, sizeof b - str_len(b));
                    } else {
                        str_cpy(b + str_len(b), ":V", sizeof b - str_len(b));
                        fmt_int(num, sr->var_id);
                        str_cpy(b + str_len(b), num, sizeof b - str_len(b));
                    }
                }
                {
                    int is_cur = (sr->note == sel_nt);
                    if (sx + pill_w <= px0 + iw - 4) {
                        cv_rrect(sx, sy + (slot_h - pill_h) / 2, pill_w, pill_h, 2, is_cur ? T_ACCENT : T_RAISE, T_BG);
                        cv_text_in(sx, sy + (slot_h - AF_S.h) / 2, pill_w, &AF_S, b,
                                   is_cur ? T_INK : T_TEXT, is_cur ? T_ACCENT : T_RAISE);
                        sx += pill_w + (hd ? 6 : 3);
                        shown++;
                    }
                }
            }
            if (!shown)
                cv_text_in(px0, sy + (slot_h - AF_S.h) / 2, iw, &AF_S, "SLOTS: TAP KEY + DRAG", T_DIM, T_BG);

            sy += slot_h + (hd ? 8 : 3);
            {
                int32_t vh = h - (hd ? 8 : 4) - sy;
                int32_t vx0 = px0 + (hd ? 68 : 38), vstep = (iw - (hd ? 74 : 44)) / (int32_t)UL_NLOCK_VAR_MAX;
                int32_t vw = vstep - 2, box_vh = clamp(vh - (hd ? 12 : 8), 12, hd ? 26 : 16);
                int32_t box_vy = sy + (vh - box_vh) / 2;
                cv_rrect(px0, sy, iw, vh, 3, T_BG, T_SURF);
                cv_text_on(px0 + 6, sy + (vh - AF_S.h) / 2, &AF_S, "V1-16", vid ? T_ACCENT : T_MID, T_BG);
                for (i = 0u; i < UL_NLOCK_VAR_MAX; i++) {
                    int v_act = ul_nlock_vars[ti][i].active != 0u;
                    int v_sel = (i == ui_vi);
                    int32_t vx = vx0 + (int32_t)i * vstep;
                    uint16_t vcol = v_sel ? T_ACCENT : (v_act ? T_THEME : T_RAISE);
                    cv_rrect(vx, box_vy, vw, box_vh, 2, vcol, T_BG);
                    if (v_act)
                        cv_rect(vx + vw / 2 - 2, box_vy + box_vh / 2 - 2, 4, 4, v_sel ? T_INK : T_ACCENT);
                }
            }
        }
    }
}

static void ul_nlock_v2_ui_graph_right(uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    uint16_t tc = T_TRK(ti);
    int32_t h = (int32_t)graph_h(), pw_cv = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw_cv >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw_cv - 2 * px0;
    char b[40], num[10];
    uint8_t nt, vid;
    int8_t lut;
    const ul_nlock_rule_t *r;
    const ul_nlock_var_t *vr;
    int on;

    ul_modpro_ensure_defaults();
    ul_nlock_v2_ensure_defaults();
    if (h < 210) {
        ul_modpro_ui_graph_right(GR_NLOCK, c);
        return;
    }

    nt  = ul_nlock_ui_note[ti] & 127u;
    lut = ul_nlock_lut[ti][nt];
    r   = (lut > 0) ? &ul_nlock[ti][(uint32_t)(lut - 1)] : 0;
    on  = (r && r->active);
    vid = (on && r->var_id <= UL_NLOCK_VAR_MAX) ? r->var_id : 0u;
    vr  = (vid > 0u && ul_nlock_vars[ti][vid - 1u].active) ? &ul_nlock_vars[ti][vid - 1u] : 0;

    {
        static const char *const LBL[5] = {"CUTOFF", "RESO", "ENV", "PAN", "TUNE"};
        int32_t eff_cut = clamp((r ? r->cut_off : 0) + (vr ? vr->cut_off : 0), -64, 63);
        int32_t eff_res = clamp((r ? r->res_off : 0) + (vr ? vr->res_off : 0), -64, 63);
        int32_t eff_env = r ? r->env_off : 0;
        int32_t eff_pan = clamp((r ? r->pan_off : 0) + (vr ? vr->pan_off : 0), -64, 63);
        int32_t eff_tun = clamp((r ? r->tune_st : 0) + (vr ? vr->tune_st : 0), -24, 24);
        int32_t vals[5] = {eff_cut, eff_res, eff_env, eff_pan, eff_tun};
        int32_t maxv[5] = {64, 64, 64, 64, 24};
        int32_t ry0 = hd ? 46 : 32, rstep = hd ? 46 : 34, rh = hd ? 38 : 28;
        int32_t st_w = hd ? 92 : 62, st_h = hd ? 24 : 18;

        note_name(num, nt);
        str_cpy(b, "NOTE: ", sizeof b);
        str_cpy(b + 6, num, sizeof b - 6);
        str_cpy(b + str_len(b), " (#", sizeof b - str_len(b));
        fmt_int(num, nt);
        str_cpy(b + str_len(b), num, sizeof b - str_len(b));
        str_cpy(b + str_len(b), ")", sizeof b - str_len(b));
        cv_text_on(px0, hd ? 10 : 6, &AF_M, b, T_THEME, T_SURF);

        if (vid > 0u) {
            str_cpy(b, "V", sizeof b);
            if (vid < 10u) str_cpy(b + str_len(b), "0", sizeof b - str_len(b));
            fmt_int(num, vid);
            str_cpy(b + str_len(b), num, sizeof b - str_len(b));
            str_cpy(b + str_len(b), " LCK", sizeof b - str_len(b));
        } else {
            str_cpy(b, on ? "LOCKED" : "DEFAULT", sizeof b);
        }
        cv_rrect(pw_cv - px0 - st_w, hd ? 9 : 5, st_w, st_h, 3, on ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(pw_cv - px0 - st_w, (hd ? 9 : 5) + (st_h - AF_S.h) / 2, st_w, &AF_S, b,
                   on ? T_INK : T_DIM, on ? T_ACCENT : T_RAISE);
        cv_rect(px0, hd ? 38 : 27, iw, 1, T_RAISE);

        for (i = 0u; i < 5u; i++) {
            int32_t ry = ry0 + (int32_t)i * rstep;
            int32_t bx = px0 + (hd ? 88 : 62), bar_w = iw - (hd ? 138 : 112);
            int32_t mid_x = bx + bar_w / 2;
            int32_t v  = vals[i];
            int32_t bw = (v * (bar_w / 2 - 2)) / maxv[i];
            int32_t bh = hd ? 10 : 8;
            if (ry + rh > h - (hd ? 84 : 38)) break;
            cv_rrect(px0, ry, iw, rh, 3, T_BG, T_SURF);
            cv_text_on(px0 + 8, ry + (rh - AF_S.h) / 2, &AF_S, LBL[i], v ? T_TEXT : T_MID, T_BG);
            cv_rrect(bx, ry + (rh - bh) / 2, bar_w, bh, 2, T_RAISE, T_BG);
            cv_rect(mid_x, ry + (rh - bh) / 2 - 2, 1, bh + 4, T_DIM);
            if (bw > 0)      cv_rrect(mid_x, ry + (rh - bh) / 2 + 1, bw, bh - 2, 1, tc, T_RAISE);
            else if (bw < 0) cv_rrect(mid_x + bw, ry + (rh - bh) / 2 + 1, -bw, bh - 2, 1, T_ACCENT, T_RAISE);
            mp_fmt_signed(num, v);
            cv_text_r(pw_cv - px0 - 6, ry + (rh - AF_S.h) / 2, &AF_S, num, v ? T_ACCENT : T_DIM, T_BG);
        }

        /* NOTE LOCK v2 Variation / E1..E4 / Route Track Readout */
        if (h >= 236) {
            int32_t vy = hd ? 284 : 202;
            int32_t r2_off = hd ? 42 : 18;
            cv_rrect(px0, vy, iw, h - (hd ? 8 : 4) - vy, 4, T_BG, T_SURF);

            if (vr) {
                str_cpy(b, vr->label[0] ? vr->label : "VAR", sizeof b);
                str_cpy(b + str_len(b), " RT:", sizeof b - str_len(b));
                if (vr->route_trk < NTRK) {
                    str_cpy(b + str_len(b), "T", sizeof b - str_len(b));
                    fmt_int(num, (int32_t)vr->route_trk + 1);
                    str_cpy(b + str_len(b), num, sizeof b - str_len(b));
                } else {
                    str_cpy(b + str_len(b), "SELF", sizeof b - str_len(b));
                }
                if (vr->dual_sub_eng < DU_ENG_N) {
                    str_cpy(b + str_len(b), " B", sizeof b - str_len(b));
                    fmt_int(num, (int32_t)vr->dual_sub_eng);
                    str_cpy(b + str_len(b), num, sizeof b - str_len(b));
                }
            } else {
                str_cpy(b, "VAR --  RT:SELF", sizeof b);
            }
            cv_text_on(px0 + 8, vy + (hd ? 12 : 4), &AF_S, b, vr ? T_ACCENT : T_MID, T_BG);

            str_cpy(b, "C", sizeof b);
            mp_fmt_signed(num, eff_cut);
            str_cpy(b + str_len(b), num, sizeof b - str_len(b));
            str_cpy(b + str_len(b), " T", sizeof b - str_len(b));
            mp_fmt_signed(num, eff_tun);
            str_cpy(b + str_len(b), num, sizeof b - str_len(b));
            cv_text_r(pw_cv - px0 - 6, vy + (hd ? 12 : 4), &AF_S, b, (eff_cut || eff_tun) ? T_TEXT : T_DIM, T_BG);

            b[0] = 0;
            for (i = 0u; i < 4u; i++) {
                if (i) str_cpy(b + str_len(b), " ", sizeof b - str_len(b));
                str_cpy(b + str_len(b), "E", sizeof b - str_len(b));
                fmt_int(num, (int32_t)i + 1);
                str_cpy(b + str_len(b), num, sizeof b - str_len(b));
                str_cpy(b + str_len(b), ":", sizeof b - str_len(b));
                if (vr && (vr->e_mask & (1u << i))) {
                    fmt_int(num, vr->e[i]);
                    str_cpy(b + str_len(b), num, sizeof b - str_len(b));
                } else {
                    str_cpy(b + str_len(b), "--", sizeof b - str_len(b));
                }
            }
            cv_text_on(px0 + 8, vy + r2_off, &AF_S, b, (vr && (vr->e_mask & 0x0Fu)) ? T_THEME : T_DIM, T_BG);
            if (vr && (vr->e_mask & 0xF0u))
                cv_text_r(pw_cv - px0 - 6, vy + r2_off, &AF_S, "+5..8", T_ACCENT, T_BG);
            else if (vr && vr->vel_scale && vr->vel_scale != 100u) {
                fmt_int(num, vr->vel_scale);
                str_cpy(b, num, sizeof b);
                str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
                cv_text_r(pw_cv - px0 - 6, vy + r2_off, &AF_S, b, T_TEXT, T_BG);
            }
        }
    }
}

#if FELUCCA_UNLEASHED
/* Dedicated right-pane Phrase Previewer & touch buttons for GR_PATS (v5.41) */
static void draw_graph_pats_right_hd(const track_t *t, int32_t h)
{
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t px0 = 12, iw = pw - 24;
    uint32_t n = pat_filt_count();
    int32_t by = h - 56, bh = 42;
    int32_t gx = px0, gy = 78, gw = iw, gh = by - gy - 12;
    if (gh < 60) gh = 60;
    if (n == 0u) {
        cv_text_on(px0, 12, &AF_M, "NO PHRASE", T_DIM, T_SURF);
        return;
    }
    uint32_t gk = pat_pick_global();
    uint32_t gi = pat_genre_of(gk);
    int is_prev = ul_phr_prev.active && ul_phr_prev.pat_idx == (uint16_t)gk;
    char tag[4], nm[UL_PNAME_MAX], meta[48];
    uint16_t plen = 16u;
    uint8_t pdiv = (uint8_t)t->p[P_SDIV], pswg = (uint8_t)t->p[P_SSWING], pgate = (uint8_t)t->p[P_SGATE];
    step_t tmp[128];
    uint32_t i;
    for (i = 0u; i < 128u; i++) step_clear(&tmp[i]);
    if (gk < NPATTERNS) {
        for (i = 0u; i < 16u; i++) {
            uint8_t nn = PATTERNS[gk].note[i], fl = PATTERNS[gk].flags[i];
            tmp[i].note[0] = nn; tmp[i].n = nn ? 1u : 0u;
            tmp[i].time = (fl & 4u) ? ST_TIE : (nn ? ST_NOTE : ST_REST);
            tmp[i].vel = nn ? 96u : 0u;
        }
        plen = 16u;
    } else if (gk < NPATTERNS + N_UL_SEQ_PHRASES) {
        const ul_seq_phrase_t *ph = &UL_SEQ_PHRASES[gk - NPATTERNS];
        uint32_t e, s;
        plen = (uint16_t)clamp((int32_t)ph->len, 1, 128);
        pdiv = ph->div; pswg = ph->swing; pgate = ph->gate;
        for (e = 0u; e < ph->nev; e++) {
            const ul_seq_ev_t *ev = &ph->ev[e];
            if ((uint32_t)ev->step >= plen) continue;
            uint32_t cnt = 0u, k;
            for (k = 0u; k < 4u; k++) if (ev->n[k] > 0u && ev->n[k] <= 127u) tmp[ev->step].note[cnt++] = ev->n[k];
            if (!cnt) continue;
            tmp[ev->step].n = (uint8_t)cnt;
            tmp[ev->step].time = ST_NOTE;
            tmp[ev->step].vel = ev->vel ? ev->vel : 100u;
            tmp[ev->step].flags = ev->flags;
            for (s = 1u; s < ev->dur && (ev->step + s) < plen; s++)
                if (tmp[ev->step + s].time == ST_REST) tmp[ev->step + s].time = ST_TIE;
        }
    } else if (gk < NPATTERNS + N_UL_SEQ_PHRASES + up_pat_count()) {
        up_pat_fill(t, up_pat_nth(gk - NPATTERNS - N_UL_SEQ_PHRASES), tmp, &plen, &pdiv, &pswg, &pgate);
    } else {
        (void)ul_usr_phr_fill_preview(gk - NPATTERNS - N_UL_SEQ_PHRASES - up_pat_count(), tmp, &plen, &pdiv, &pswg, &pgate);
    }

    pat_label(gk, tag, nm);
    cv_text_on(px0, 10, &AF_M, nm, is_prev ? T_ACCENT : T_THEME, T_SURF);
    /* v5.45: Dedicated ▲ / ▼ phrase step buttons + genre label (PRST± stays sound-only!) */
    cv_rrect(px0 + iw - 122, 6, 32, 24, 3, T_RAISE, T_SURF);
    cv_text_in(px0 + iw - 122, 6 + CAP_IN(S, 24), 32, &AF_S, "^", T_TEXT, T_RAISE);
    cv_rrect(px0 + iw - 86, 6, 32, 24, 3, T_RAISE, T_SURF);
    cv_text_in(px0 + iw - 86, 6 + CAP_IN(S, 24), 32, &AF_S, "v", T_TEXT, T_RAISE);
    cv_text_r(px0 + iw, 12, &AF_S, UL_PG_SHORT[gi % 10u], is_prev ? T_WARN : T_MID, T_SURF);
    cv_rect(px0, 36, iw, 1, T_RAISE);

    str_cpy(meta, "LEN ", sizeof meta);
    fmt_int(meta + str_len(meta), (int32_t)plen);
    str_cpy(meta + str_len(meta), "  DIV ", sizeof meta - str_len(meta));
    str_cpy(meta + str_len(meta), TP[P_SDIV].names[pdiv % ((uint32_t)TP[P_SDIV].max + 1u)], sizeof meta - str_len(meta));
    str_cpy(meta + str_len(meta), "  SWG ", sizeof meta - str_len(meta));
    fmt_int(meta + str_len(meta), (int32_t)pswg);
    str_cpy(meta + str_len(meta), "%  GAT ", sizeof meta - str_len(meta));
    fmt_int(meta + str_len(meta), (int32_t)pgate);
    str_cpy(meta + str_len(meta), "%", sizeof meta - str_len(meta));
    cv_text_on(px0, 46, &AF_S, meta, T_TEXT, T_SURF);
    if (is_prev)
        cv_text_r(px0 + iw, 46, &AF_S, "AUDITION", T_WARN, T_SURF);

    /* Mini step/note preview grid */
    cv_rrect(gx, gy, gw, gh, 4, T_BG, T_SURF);
    {
        uint32_t cols = (plen <= 16u) ? 16u : 32u;
        uint32_t rows = (plen + cols - 1u) / cols;
        if (rows < 1u) rows = 1u;
        if (rows > 4u) rows = 4u;
        int32_t inner_w = gw - 12, inner_h = gh - 12;
        int32_t cw = inner_w / (int32_t)cols;
        int32_t rh = inner_h / (int32_t)rows;
        uint32_t ph_s = is_prev ? (uint32_t)(trk[ul_phr_prev.trk % NTRK].seq_idx % (plen ? plen : 1u)) : 0xFFFFu;
        uint32_t r, col;
        for (r = 0u; r < rows; r++) {
            int32_t ry = gy + 6 + (int32_t)r * rh;
            for (col = 0u; col < cols; col++) {
                uint32_t si = r * cols + col;
                int32_t cx = gx + 6 + (int32_t)col * cw;
                int32_t bw_c = cw > 3 ? cw - 2 : cw;
                if (si >= plen) continue;
                const step_t *st = &tmp[si];
                if (st->time == ST_NOTE && st->n > 0u) {
                    int32_t ny = clamp((int32_t)(96 - (int32_t)st->note[0]) * (rh - 10) / 60, 0, rh - 10);
                    uint16_t nc = (si == ph_s) ? T_WARN : ((st->flags & SF_ACCENT) ? T_ACCENT : T_THEME);
                    cv_rect(cx, ry + 2 + ny, bw_c, rh > 16 ? 6 : 4, nc);
                } else if (st->time == ST_TIE) {
                    cv_rect(cx, ry + rh / 2 - 1, bw_c, 2, (si == ph_s) ? T_WARN : T_MID);
                } else {
                    cv_rect(cx, ry + rh - 5, bw_c, 2, (col & 3u) == 0u ? T_MID : T_RAISE);
                }
                if (si == ph_s)
                    cv_rect(cx, ry, 2, rh - 2, T_ACCENT);
            }
        }
    }

    /* 4 native touch buttons: PREVIEW/STOP, AUTO, LOAD -> T<n>, SAVE->USR */
    {
        char ld[16];
        int32_t bg4 = 6, bw4 = (iw - 3 * bg4) / 4;
        uint16_t b0_bg = is_prev ? T_WARN : T_ACCENT;
        uint16_t b1_bg = ul_phr_auto_prev ? T_THEME : T_RAISE;
        uint16_t b1_fg = ul_phr_auto_prev ? T_INK : T_TEXT;
        cv_rrect(px0, by, bw4, bh, 5, b0_bg, T_SURF);
        cv_text_in(px0, by + CAP_IN(S, bh), bw4, &AF_S, is_prev ? "STOP" : "PREV", T_INK, b0_bg);

        cv_rrect(px0 + bw4 + bg4, by, bw4, bh, 5, b1_bg, T_SURF);
        cv_text_in(px0 + bw4 + bg4, by + CAP_IN(S, bh), bw4, &AF_S,
                   ul_phr_auto_prev ? "AUTO:ON" : "AUTO:OF", b1_fg, b1_bg);

        str_cpy(ld, "LD->T", sizeof ld);
        fmt_int(ld + str_len(ld), (int32_t)((song.sel % NTRK) + 1u));
        cv_rrect(px0 + 2 * (bw4 + bg4), by, bw4, bh, 5, T_THEME, T_SURF);
        cv_text_in(px0 + 2 * (bw4 + bg4), by + CAP_IN(S, bh), bw4, &AF_S, ld, T_INK, T_THEME);

        cv_rrect(px0 + 3 * (bw4 + bg4), by, bw4, bh, 5, T_OK, T_SURF);
        cv_text_in(px0 + 3 * (bw4 + bg4), by + CAP_IN(S, bh), bw4, &AF_S, "SV->USR", T_INK, T_OK);
    }
}
#endif
