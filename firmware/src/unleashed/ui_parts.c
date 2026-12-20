/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * UI cards, knob handlers, and panel graphics for HOME > PARTS (GR_PARTS)
 * and HOME > PARTS 2 (GR_PARTS2) — Lote 18 (v0.12). */
#ifndef UNLEASHED_UI_PARTS_H
#define UNLEASHED_UI_PARTS_H

static uint8_t parts_ui_part;    /* cursor track 0..3 for KNOB 3 PART in LAYER / SPLIT */

static const char *const N_SPLZ[4] = {"---", "LOW", "HI", "FULL"};

/* Returns 1 if card is active (VAL color), 0 if dimmed (T_DIM). */
static int partsu_card(int p2, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t i;
    int32_t mode;
    parts_normalize();
    *unit = "";
    *ratio = -1;
    if (p2) {
        static const char *const L2[8] = {"T1", "T2", "T3", "T4", "T5", "T6", "T7", "T8"};
        uint32_t ti = ui_bank_trk(c);
        int off = part_off(ti);
        *lb = L2[ti % 8u];
        str_cpy(val, off ? "OFF" : "ON", 7);
        *ratio = off ? 0 : 1000;
        return !off;
    }
    mode = parts_mode();
    if (c == 0u) {
        *lb = "MODE";
        str_cpy(val, N_PMODE[mode % PT_N], 7);
        *ratio = mode * 1000 / (PT_N - 1);
        return 1;
    }
    if (mode == PT_MONO) {
        if (c == 1u) {
            uint32_t sel = song.sel % NTRK;
            *lb = "TRACK";
            val[0] = 'T';
            val[1] = (char)('1' + sel);
            val[2] = 0;
            *ratio = (int32_t)sel * 333;
            return !part_off(sel);
        }
        if (c == 2u) {
            uint32_t on_cnt = parts_popN(parts_on_mask());
            *lb = "PARTS";
            val[0] = (char)('0' + on_cnt);
            val[1] = '/';
            val[2] = (char)('0' + NTRK);
            val[3] = 0;
            *ratio = (int32_t)(on_cnt * 1000u / NTRK);
            return 1;
        }
        *lb = "";
        val[0] = 0;
        return 0;
    }
    if (mode == PT_LAYER || mode == PT_RR || mode == PT_RND) {
        if (c == 1u) {
            uint8_t list[12];
            uint32_t n = parts_valid_stacks(list), cur = parts_lyr_mask(), idx = 0;
            *lb = "STACK";
            parts_stack_label(cur, val);
            if (!n) {
                *ratio = 0;
                return 0;
            }
            for (i = 0; i < n; i++)
                if (list[i] == cur) {
                    idx = i;
                    break;
                }
            *ratio = n > 1u ? (int32_t)(idx * 1000u / (n - 1u)) : 1000;
            return 1;
        }
        if (c == 2u) {
            uint32_t pi = parts_ui_part % NTRK;
            *lb = "PART";
            val[0] = 'T';
            val[1] = (char)('1' + pi);
            val[2] = 0;
            *ratio = (int32_t)(pi * 1000u / (NTRK > 1u ? NTRK - 1u : 1u));
            return !part_off(pi);
        }
        {
            uint32_t pi = parts_ui_part % NTRK;
            int off = part_off(pi);
            int inl = !off && (((parts_lyr_mask() >> pi) & 1u) != 0u);
            *lb = (mode == PT_LAYER) ? "IN LYR" : "IN RR";
            str_cpy(val, off ? "OFF" : inl ? "ON" : "---", 7);
            *ratio = inl ? 1000 : 0;
            return !off && inl;
        }
    }
    if (mode == PT_DIVIDE) {
        uint32_t pi = parts_ui_part % NTRK;
        parts_div_ensure_init();
        if (c == 1u) {
            *lb = "PART";
            val[0] = 'T'; val[1] = (char)('1' + pi); val[2] = 0;
            *ratio = (int32_t)(pi * 1000u / (NTRK > 1u ? NTRK - 1u : 1u));
            return !part_off(pi);
        }
        if (c == 2u) {
            *lb = "LO KEY";
            if (parts_ext.div_lo[pi] > 127u) str_cpy(val, "OFF", 7);
            else note_name(val, parts_ext.div_lo[pi]);
            *ratio = (parts_ext.div_lo[pi] > 127u) ? 0 : (int32_t)(parts_ext.div_lo[pi] * 1000u / 127u);
            return parts_ext.div_lo[pi] <= 127u;
        }
        *lb = "HI KEY";
        if (parts_ext.div_lo[pi] > 127u || parts_ext.div_hi[pi] > 127u) str_cpy(val, "OFF", 7);
        else note_name(val, parts_ext.div_hi[pi]);
        *ratio = (parts_ext.div_hi[pi] > 127u) ? 0 : (int32_t)(parts_ext.div_hi[pi] * 1000u / 127u);
        return parts_ext.div_lo[pi] <= parts_ext.div_hi[pi] && parts_ext.div_hi[pi] <= 127u;
    }
    /* PT_SPLIT */
    if (c == 1u) {
        int32_t off = clamp(song.g[G_INFO], -36, 36);
        *lb = "SPLIT";
        param_format(&GP[G_INFO], off, val, unit);
        *ratio = (off + 36) * 1000 / 72;
        return 1;
    }
    if (c == 2u) {
        uint32_t pi = parts_ui_part % NTRK;
        *lb = "PART";
        val[0] = 'T';
        val[1] = (char)('1' + pi);
        val[2] = 0;
        *ratio = (int32_t)(pi * 1000u / (NTRK > 1u ? NTRK - 1u : 1u));
        return !part_off(pi);
    }
    {
        uint32_t pi = parts_ui_part % NTRK;
        int off = part_off(pi);
        uint32_t z = parts_zone_get(pi);
        *lb = "ZONE";
        str_cpy(val, off ? "OFF" : N_SPLZ[z & 3u], 7);
        *ratio = off ? 0 : (int32_t)(z * 333u);
        return !off && z != SPLZ_NONE;
    }
}

static void partsu_knob(int p2, uint32_t c, int32_t s)
{
    int32_t mode;
    if (!s)
        return;
    parts_normalize();
    if (p2) {
        uint32_t ti = ui_bank_trk(c);
        if (s < 0) {
            if (!parts_set_off(ti, 1))
                ui_message("MIN 1 PART ON");
        } else {
            parts_set_off(ti, 0);
        }
        ui.force = 1;
        return;
    }
    mode = parts_mode();
    if (c == 0u) {
        int32_t nm = clamp(mode + (s > 0 ? 1 : -1), 0, PT_N - 1);
        song.g[G_SYNC] = (int16_t)nm;
        ui.force = 1;
        return;
    }
    if (mode == PT_MONO) {
        if (c == 1u)
            track_select((uint32_t)clamp((int32_t)song.sel + (s > 0 ? 1 : -1), 0, NTRK - 1));
        ui.force = 1;
        return;
    }
    if (mode == PT_LAYER || mode == PT_RR || mode == PT_RND) {
        if (c == 1u) {
            parts_step_stack(s);
        } else if (c == 2u) {
            parts_ui_part = (uint8_t)clamp((int32_t)parts_ui_part + (s > 0 ? 1 : -1), 0, NTRK - 1);
        } else {
            uint32_t pi = parts_ui_part % NTRK;
            if (part_off(pi))
                ui_message("PART OFF (PARTS 2)");
            else
                parts_set_lyr_bit(pi, s > 0);
        }
        ui.force = 1;
        return;
    }
    if (mode == PT_DIVIDE) {
        uint32_t pi = parts_ui_part % NTRK;
        parts_div_ensure_init();
        if (c == 1u) {
            parts_ui_part = (uint8_t)clamp((int32_t)parts_ui_part + (s > 0 ? 1 : -1), 0, NTRK - 1);
        } else if (c == 2u) {
            int32_t v = (int32_t)parts_ext.div_lo[pi] + s * 6;
            if (parts_ext.div_lo[pi] > 127u && s < 0) v = 128;
            else if (parts_ext.div_lo[pi] > 127u && s > 0) v = 36;
            if (v > 127) { parts_ext.div_lo[pi] = 128u; }
            else {
                parts_ext.div_lo[pi] = (uint8_t)clamp(v, 0, 127);
                if (parts_ext.div_hi[pi] < parts_ext.div_lo[pi])
                    parts_ext.div_hi[pi] = parts_ext.div_lo[pi];
            }
        } else {
            int32_t v = (int32_t)parts_ext.div_hi[pi] + s * 6;
            if (parts_ext.div_lo[pi] > 127u) {
                parts_ext.div_lo[pi] = 0u;
                parts_ext.div_hi[pi] = 127u;
            } else {
                parts_ext.div_hi[pi] = (uint8_t)clamp(v, (int32_t)parts_ext.div_lo[pi], 127);
            }
        }
        ui.force = 1;
        return;
    }
    /* PT_SPLIT */
    if (c == 1u) {
        song.g[G_INFO] = (int16_t)clamp((int32_t)song.g[G_INFO] + s, -36, 36);
    } else if (c == 2u) {
        parts_ui_part = (uint8_t)clamp((int32_t)parts_ui_part + (s > 0 ? 1 : -1), 0, NTRK - 1);
    } else {
        uint32_t pi = parts_ui_part % NTRK;
        if (part_off(pi)) {
            ui_message("PART OFF (PARTS 2)");
        } else {
            int32_t nz = clamp((int32_t)parts_zone_get(pi) + (s > 0 ? 1 : -1), 0, 3);
            parts_set_zone(pi, (uint32_t)nz);
        }
    }
    ui.force = 1;
}

static void parts_fmt_mask(uint32_t mask, char *b)
{
    uint32_t i, p = 0;
    for (i = 0; i < NTRK; i++)
        if ((mask >> i) & 1u) {
            if (p)
                b[p++] = '+';
            b[p++] = 'T';
            b[p++] = (char)('1' + i);
        }
    if (!p) {
        b[0] = '-'; b[1] = '-'; b[2] = '-'; b[3] = 0;
    } else {
        b[p] = 0;
    }
}

/* Lote UI-3: 4/8-Track bottom mini-mixer telemetry inside 480x360 / 800x600 pane */
static void graph_parts_wide_mixer(uint16_t c)
{
    uint32_t i;
    int32_t gh = (int32_t)graph_h();
    int32_t hd = (cv_w >= 640u);
    if (gh < 150) return;
    if (hd) {
        cv_line(14, 224, (int32_t)cv_w - 14, 224, T_RAISE);
        cv_text_on(14, 228, &AF_S, "8-TRACK LIVE MIX & VOICE METERS", c, T_SURF);
        for (i = 0; i < NTRK; i++) {
            int32_t x = 14 + (int32_t)i * 97, y = 252, bh_max = gh - y - 28;
            const track_t *tr = &trk[i];
            int off = part_off(i);
            uint32_t vcnt = 0, vi;
            if (bh_max < 24) bh_max = 24;
            for (vi = 0; vi < NVOICE; vi++) if (tr->v[vi].active) vcnt++;
            int32_t pk = clamp((int32_t)ul_envfol_q15[i] * bh_max / 32768, 2, bh_max);
            int32_t lv = clamp((int32_t)tr->p[P_LEVEL] * bh_max / 127, 2, bh_max);
            char tg[8] = {'T', (char)('1' + i), ':', (char)('0' + vcnt), 0, 0};
            cv_rrect(x, y, 92, bh_max + 2, 4, T_BG, T_SURF);
            cv_frame(x, y, 92, bh_max + 2, (i == (song.sel % NTRK)) ? T_ACCENT : (off ? T_RULE : T_DIM));
            if (off) {
                cv_rrect(x + 16, y + 4, 24, bh_max - 6, 2, T_RAISE, T_BG);
                cv_frame(x + 16, y + 4, 24, bh_max - 6, T_RULE);
                cv_rrect(x + 52, y + 4, 24, bh_max - 6, 2, T_RAISE, T_BG);
                cv_frame(x + 52, y + 4, 24, bh_max - 6, T_RULE);
            } else {
                cv_rrect(x + 16, y + 1 + bh_max - lv, 24, lv, 2, tr->p[P_MUTE] ? T_RULE : T_RAISE, T_BG);
                cv_rrect(x + 52, y + 1 + bh_max - pk, 24, pk, 2, tr->p[P_MUTE] ? T_RULE : T_TRK(i), T_BG);
            }
            cv_text_in(x, gh - 23, 92, &AF_S, tg, off ? T_DIM : T_TEXT, T_SURF);
        }
        return;
    }
    cv_line(8, 120, 232, 120, T_RAISE);
    cv_text_on(8, 123, &AF_S, "4-TRACK LIVE MIX", c, T_SURF);
    for (i = 0; i < NTRK; i++) {
        int32_t x = 8 + (int32_t)i * 57, y = 138, bh_max = gh - y - 18;
        const track_t *tr = &trk[i];
        int off = part_off(i);
        uint32_t vcnt = 0, vi;
        for (vi = 0; vi < NVOICE; vi++) if (tr->v[vi].active) vcnt++;
        int32_t pk = clamp((int32_t)ul_envfol_q15[i] * bh_max / 32768, 2, bh_max);
        int32_t lv = clamp((int32_t)tr->p[P_LEVEL] * bh_max / 127, 2, bh_max);
        char tg[6] = {'T', (char)('1' + i), ':', (char)('0' + vcnt), 0, 0};
        cv_frame(x, y, 53, bh_max + 2, (i == (song.sel % NTRK)) ? T_ACCENT : (off ? T_RULE : T_DIM));
        if (off) {
            cv_rrect(x + 8, y + 3, 14, bh_max - 4, 1, T_BG, T_SURF);
            cv_frame(x + 8, y + 3, 14, bh_max - 4, T_RULE);
            cv_rrect(x + 28, y + 3, 14, bh_max - 4, 1, T_BG, T_SURF);
            cv_frame(x + 28, y + 3, 14, bh_max - 4, T_RULE);
        } else {
            cv_rrect(x + 8, y + 1 + bh_max - lv, 14, lv, 1, tr->p[P_MUTE] ? T_RULE : T_RAISE, T_SURF);
            cv_rrect(x + 28, y + 1 + bh_max - pk, 14, pk, 1, tr->p[P_MUTE] ? T_RULE : T_TRK(i), T_SURF);
        }
        cv_text_in(x, gh - 16, 53, &AF_S, tg, off ? T_DIM : T_TEXT, T_SURF);
    }
}

/* Draw HOME > PARTS panel: top track pills + contextual MONO / LAYER / SPLIT diagram. */
static void graph_parts(uint16_t c)
{
    uint32_t i, on_mask, lyr, slo, shi, active_m = 0;
    int32_t mode;
    int32_t hd = (cv_w >= 640u);
    parts_normalize();
    if ((int32_t)graph_h() >= 150)
        graph_parts_wide_mixer(c);
    mode = parts_mode();
    on_mask = parts_on_mask();
    lyr = parts_lyr_mask();
    slo = parts_spl_lo();
    shi = parts_spl_hi();
    if (mode == PT_MONO)
        active_m = (1u << (song.sel % NTRK)) & on_mask;
    else if (mode == PT_LAYER || mode == PT_RR || mode == PT_RND)
        active_m = lyr & on_mask;
    else
        active_m = (slo | shi) & on_mask;

    if (hd) {
        for (i = 0; i < NTRK; i++) {
            int32_t x = 14 + (int32_t)i * 97;
            int off = part_off(i);
            int act = ((active_m >> i) & 1u) != 0u;
            int cur = (mode != PT_MONO && i == (parts_ui_part % NTRK));
            uint16_t bg = off ? T_BG : act ? c : T_RAISE;
            uint16_t fg = off ? T_DIM : act ? T_INK : T_TEXT;
            char lbl[12];
            lbl[0] = 'T'; lbl[1] = (char)('1' + i); lbl[2] = ' ';
            str_cpy(lbl + 3, off ? "OFF" : eng_abbr(ENGINES[trk[i].eng_req % NENGINES]->name), 8);
            cv_rrect(x, 8, 92, 30, 5, bg, T_SURF);
            if (cur) cv_rect(x + 4, 35, 84, 3, T_ACCENT);
            cv_text_in(x, 8 + CAP_IN(S, 30), 92, &AF_S, lbl, fg, bg);
        }
        if (mode == PT_MONO) {
            uint32_t sel = song.sel % NTRK;
            int sel_off = part_off(sel);
            char b[40];
            cv_rrect(14, 48, 772, 166, 6, T_BG, T_SURF);
            cv_text_in(14, 62, 772, &AF_M, sel_off ? "TRACK DISABLED" : "MONOTIMBRAL", sel_off ? T_ACCENT : c, T_BG);
            if (sel_off) {
                cv_text_in(14, 102, 772, &AF_S, "ENABLE TRACK IN HOME > PARTS 2", T_DIM, T_BG);
            } else {
                char sn[UL_PNAME_MAX];
                trk_short_name(sel, sn);
                b[0] = 'T'; b[1] = (char)('1' + sel); b[2] = ' ';
                str_cpy(b + 3, ENGINES[trk[sel].eng_req % NENGINES]->name, sizeof b - 3);
                cv_text_in(14, 100, 772, &AF_M, b, T_TEXT, T_BG);
                cv_text_in(14, 134, 772, &AF_S, sn, T_MID, T_BG);
            }
            str_cpy(b, "32v POOL   ", sizeof b);
            fmt_int(b + 11, (int32_t)parts_popN(on_mask));
            str_cpy(b + str_len(b), "/8 PARTS ON", sizeof b - str_len(b));
            cv_text_in(14, 174, 772, &AF_S, b, T_DIM, T_BG);
            return;
        }
        if (mode == PT_LAYER || mode == PT_RR || mode == PT_RND) {
            const char *in_box = mode == PT_RR ? "RR" : mode == PT_RND ? "RND" : "KBD";
            const char *tag_on = mode == PT_RR ? "RR" : mode == PT_RND ? "RND" : "LAYER";
            cv_rrect(14, 48, 72, 166, 5, (mode != PT_LAYER) ? T_THEME : T_RAISE, T_SURF);
            cv_text_in(14, 48 + CAP_IN(M, 166), 72, &AF_M, in_box,
                       (mode != PT_LAYER) ? T_INK : T_TEXT, (mode != PT_LAYER) ? T_THEME : T_RAISE);
            for (i = 0; i < NTRK; i++) {
                int32_t col_i = (int32_t)(i / 4u), row_i = (int32_t)(i % 4u);
                int32_t rx = 104 + col_i * 348, rw = 334, ry = 48 + row_i * 42;
                int off = part_off(i);
                int inl = !off && (((lyr >> i) & 1u) != 0u);
                int hit = (mode != PT_LAYER) && inl && (i == parts_rr_last_trk);
                int cur = (i == (parts_ui_part % NTRK));
                uint16_t tc = T_TRK(i);
                uint16_t bar = off ? T_BG : inl ? ((hit || cur) ? T_ACCENT : tc) : T_RAISE;
                uint16_t txt = off ? T_DIM : inl ? T_INK : T_MID;
                char nm[24];
                if (col_i == 0)
                    cv_rect(86, ry + 17, 18, inl ? 3 : 1, inl ? ((hit || cur) ? T_ACCENT : tc) : T_DIM);
                cv_rrect(rx, ry, rw, 36, 4, bar, T_SURF);
                nm[0] = 'T'; nm[1] = (char)('1' + i); nm[2] = ' ';
                str_cpy(nm + 3, off ? "PART OFF" : ENGINES[trk[i].eng_req % NENGINES]->name, sizeof nm - 3);
                cv_text_on(rx + 10, ry + CAP_IN(S, 36), &AF_S, nm, txt, bar);
                cv_text_r(rx + rw - 10, ry + CAP_IN(S, 36), &AF_S, off ? "OFF" : hit ? "HIT" : inl ? tag_on : "SEQ", txt, bar);
            }
            return;
        }
        /* PT_SPLIT HD */
        {
            static const uint8_t HAS_BLK[7] = {1, 1, 0, 1, 1, 1, 0};
            static const uint8_t W_OFF[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};
            int32_t sp = parts_split(), sx, kx0 = 38, kw = 25, nw = 29;
            int32_t sp_rel = clamp(sp - 36, 0, 48);
            int32_t widx = (sp_rel / 12) * 7 + W_OFF[sp_rel % 12];
            char snote[8], zlo[24], zhi[24];
            const char *u;
            uint16_t lo_bg = slo ? T_BG : T_SURF;
            uint16_t hi_bg = shi ? T_BG : T_SURF;
            sx = kx0 + clamp(widx, 0, nw) * kw;
            if (sp_rel % 12 == 1 || sp_rel % 12 == 3 || sp_rel % 12 == 6 || sp_rel % 12 == 8 || sp_rel % 12 == 10)
                sx += kw / 2;
            for (i = 0; i < (uint32_t)nw; i++) {
                int32_t x = kx0 + (int32_t)i * kw;
                int is_lo = (x + kw / 2) < sx;
                uint16_t kf = is_lo ? (slo ? T_MID : T_RAISE) : (shi ? T_TEXT : T_RAISE);
                cv_rect(x, 48, kw - 2, 68, kf);
            }
            for (i = 0; i < (uint32_t)(nw - 1); i++) {
                if (!HAS_BLK[i % 7u]) continue;
                cv_rect(kx0 + (int32_t)i * kw + kw - 7, 48, 13, 40, T_BG);
            }
            cv_rect(sx - 1, 44, 3, 76, T_ACCENT);
            param_format(&GP[G_INFO], clamp(song.g[G_INFO], -36, 36), snote, &u);
            cv_rrect(clamp(sx - 28, 14, 730), 122, 56, 20, 3, T_ACCENT, T_SURF);
            cv_text_in(clamp(sx - 28, 14, 730), 122 + CAP_IN(S, 20), 56, &AF_S, snote, T_INK, T_ACCENT);

            parts_fmt_mask(slo, zlo);
            parts_fmt_mask(shi, zhi);
            cv_rrect(14, 150, 378, 60, 5, lo_bg, T_SURF);
            cv_text_on(26, 156, &AF_M, "LOW ZONE", slo ? c : T_DIM, lo_bg);
            cv_text_r(380, 156, &AF_M, zlo, slo ? T_TEXT : T_DIM, lo_bg);
            cv_text_on(26, 184, &AF_S, "< ", T_DIM, lo_bg);
            cv_text_on(42, 184, &AF_S, snote, T_DIM, lo_bg);

            cv_rrect(408, 150, 378, 60, 5, hi_bg, T_SURF);
            cv_text_on(420, 156, &AF_M, "HI ZONE", shi ? c : T_DIM, hi_bg);
            cv_text_r(774, 156, &AF_M, zhi, shi ? T_TEXT : T_DIM, hi_bg);
            cv_text_on(420, 184, &AF_S, ">= ", T_DIM, hi_bg);
            cv_text_on(448, 184, &AF_S, snote, T_DIM, hi_bg);
        }
        return;
    }

    /* Top strip: 4 track status pills (T1..T4 + engine abbr or OFF) */
    for (i = 0; i < NTRK; i++) {
        int32_t x = 8 + (int32_t)i * 57;
        int off = part_off(i);
        int act = ((active_m >> i) & 1u) != 0u;
        int cur = (mode != PT_MONO && i == (parts_ui_part & 3u));
        uint16_t bg = off ? T_BG : act ? c : T_RAISE;
        uint16_t fg = off ? T_DIM : act ? T_INK : T_TEXT;
        char lbl[10];
        lbl[0] = 'T';
        lbl[1] = (char)('1' + i);
        lbl[2] = ' ';
        if (off) {
            str_cpy(lbl + 3, "OFF", 6);
        } else {
            str_cpy(lbl + 3, eng_abbr(ENGINES[trk[i].eng_req % NENGINES]->name), 6);
        }
        cv_rrect(x, 6, 53, 20, 3, bg, T_SURF);
        if (cur)
            cv_rect(x + 2, 24, 49, 2, T_ACCENT);
        cv_text_in(x, 10, 53, &AF_S, lbl, fg, bg);
    }

    if (mode == PT_MONO) {
        uint32_t sel = song.sel % NTRK;
        int sel_off = part_off(sel);
        char b[24];
        cv_rrect(8, 34, 224, 78, 5, T_BG, T_SURF);
        cv_text_in(8, 42, 224, &AF_M, sel_off ? "TRACK DISABLED" : "MONOTIMBRAL", sel_off ? T_ACCENT : c, T_BG);
        if (sel_off) {
            cv_text_in(8, 65, 224, &AF_S, "ENABLE IN PARTS 2", T_DIM, T_BG);
        } else {
            char sn[14];
            trk_short_name(sel, sn);
            b[0] = 'T';
            b[1] = (char)('1' + sel);
            b[2] = ' ';
            str_cpy(b + 3, ENGINES[trk[sel].eng_req % NENGINES]->name, 10);
            cv_text_in(8, 63, 224, &AF_S, b, T_TEXT, T_BG);
            cv_text_in(8, 79, 224, &AF_S, sn, T_MID, T_BG);
        }
        str_cpy(b, "32v POOL   ", sizeof b);
        b[11] = (char)('0' + parts_pop4(on_mask));
        str_cpy(b + 12, "/4 PARTS ON", 12);
        cv_text_in(8, 95, 224, &AF_S, b, T_DIM, T_BG);
        return;
    }

    if (mode == PT_LAYER || mode == PT_RR || mode == PT_RND) {
        const char *in_box = mode == PT_RR ? "RR" : mode == PT_RND ? "RND" : "KBD";
        const char *tag_on = mode == PT_RR ? "RR" : mode == PT_RND ? "RND" : "LAYER";
        cv_rrect(8, 34, 34, 78, 4, (mode != PT_LAYER) ? T_THEME : T_RAISE, T_SURF);
        cv_text_in(8, 66, 34, &AF_S, in_box, (mode != PT_LAYER) ? T_INK : T_TEXT, (mode != PT_LAYER) ? T_THEME : T_RAISE);
        for (i = 0; i < (graph_h() < 200u ? 4u : NTRK); i++) {
            uint32_t ti = (graph_h() < 200u) ? ui_bank_trk(i) : i;
            int32_t y = 34 + (int32_t)i * 20;
            int off = part_off(ti);
            int inl = !off && (((lyr >> ti) & 1u) != 0u);
            int hit = (mode != PT_LAYER) && inl && (ti == parts_rr_last_trk);
            int cur = (ti == (parts_ui_part % NTRK));
            uint16_t tc = T_TRK(ti);
            uint16_t bar = off ? T_BG : inl ? ((hit || cur) ? T_ACCENT : tc) : T_RAISE;
            uint16_t txt = off ? T_DIM : inl ? T_INK : T_MID;
            char nm[16];
            if (inl)
                cv_rect(42, y + 8, 12, 2, (hit || cur) ? T_ACCENT : tc);
            else
                cv_rect(42, y + 8, 12, 1, T_DIM);
            cv_rrect(54, y, 178, 17, 3, bar, T_SURF);
            nm[0] = 'T';
            nm[1] = (char)('1' + ti);
            nm[2] = ' ';
            if (off) {
                str_cpy(nm + 3, "PART OFF", 12);
            } else {
                str_cpy(nm + 3, ENGINES[trk[ti].eng_req % NENGINES]->name, 12);
            }
            cv_text_on(60, y + 3, &AF_S, nm, txt, bar);
            cv_text_r(226, y + 3, &AF_S, off ? "OFF" : hit ? "HIT" : inl ? tag_on : "SEQ", txt, bar);
        }
        return;
    }

    /* PT_SPLIT: mini piano keyboard C2 (36) .. C6 (84) + split divider + LOW / HI zone boxes */
    {
        static const uint8_t HAS_BLK[7] = {1, 1, 0, 1, 1, 1, 0};
        static const uint8_t W_OFF[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};
        int32_t sp = parts_split(), sx, kx0 = 12, kw = 7, nw = 29;
        int32_t sp_rel = clamp(sp - 36, 0, 48);
        int32_t widx = (sp_rel / 12) * 7 + W_OFF[sp_rel % 12];
        char snote[8], zlo[14], zhi[14];
        const char *u;
        uint16_t lo_bg = slo ? T_BG : T_SURF;
        uint16_t hi_bg = shi ? T_BG : T_SURF;
        sx = kx0 + clamp(widx, 0, nw) * kw;
        if (sp_rel % 12 == 1 || sp_rel % 12 == 3 || sp_rel % 12 == 6 || sp_rel % 12 == 8 || sp_rel % 12 == 10)
            sx += kw / 2;

        for (i = 0; i < (uint32_t)nw; i++) {
            int32_t x = kx0 + (int32_t)i * kw;
            int is_lo = (x + kw / 2) < sx;
            uint16_t kf = is_lo ? (slo ? T_MID : T_RAISE) : (shi ? T_TEXT : T_RAISE);
            cv_rect(x, 36, kw - 1, 34, kf);
        }
        for (i = 0; i < (uint32_t)(nw - 1); i++) {
            if (!HAS_BLK[i % 7u])
                continue;
            cv_rect(kx0 + (int32_t)i * kw + kw - 2, 36, 4, 20, T_BG);
        }
        cv_rect(sx - 1, 32, 2, 42, T_ACCENT);
        param_format(&GP[G_INFO], clamp(song.g[G_INFO], -36, 36), snote, &u);
        cv_rrect(clamp(sx - 14, 8, 204), 73, 28, 12, 2, T_ACCENT, T_SURF);
        cv_text_in(clamp(sx - 14, 8, 204), 74, 28, &AF_S, snote, T_INK, T_ACCENT);

        parts_fmt_mask(slo, zlo);
        parts_fmt_mask(shi, zhi);
        cv_rrect(8, 88, 108, 28, 4, lo_bg, T_SURF);
        cv_text_on(14, 90, &AF_S, "LOW", slo ? c : T_DIM, lo_bg);
        cv_text_r(110, 90, &AF_S, zlo, slo ? T_TEXT : T_DIM, lo_bg);
        cv_text_on(14, 103, &AF_S, "<", T_DIM, lo_bg);
        cv_text_on(22, 103, &AF_S, snote, T_DIM, lo_bg);

        cv_rrect(124, 88, 108, 28, 4, hi_bg, T_SURF);
        cv_text_on(130, 90, &AF_S, "HI", shi ? c : T_DIM, hi_bg);
        cv_text_r(226, 90, &AF_S, zhi, shi ? T_TEXT : T_DIM, hi_bg);
        cv_text_on(130, 103, &AF_S, ">=", T_DIM, hi_bg);
        cv_text_on(146, 103, &AF_S, snote, T_DIM, hi_bg);
    }
}

/* Draw HOME > PARTS 2 panel: 4 track power, level, pan, voice-reserve & CPU cards (scales to full 240px height). */
static void graph_parts2(uint16_t c)
{
    uint32_t i;
    int32_t h = (int32_t)graph_h();
    int32_t tall = (h >= 150);
    int32_t hd = (cv_w >= 640u);
    parts_normalize();

    if (hd) {
        uint32_t on_cnt = parts_popN(parts_on_mask());
        uint32_t tot_v = 0u, vi;
        char hdr[28];
        for (i = 0u; i < NTRK; i++)
            for (vi = 0u; vi < NVOICE; vi++)
                if (trk[i].v[vi].active) tot_v++;
        cv_text_on(14, 10, &AF_M, "PARTS 2: TRACK POWER, VOICES & MIX", c, T_SURF);
        fmt_int(hdr, (int32_t)on_cnt);
        str_cpy(hdr + str_len(hdr), "/8 ON   VOICES: ", sizeof hdr - str_len(hdr));
        fmt_int(hdr + str_len(hdr), (int32_t)tot_v);
        cv_text_r((int32_t)cv_w - 14, 10, &AF_M, hdr, tot_v ? T_ACCENT : T_MID, T_SURF);

        for (i = 0u; i < NTRK; i++) {
            int32_t x = 14 + (int32_t)i * 97, y0 = 44, ch = h - 56;
            int off = part_off(i);
            int sel = (i == (song.sel % NTRK));
            const track_t *tr = &trk[i];
            uint16_t tc = T_TRK(i);
            uint16_t bg = off ? T_BG : T_RAISE;
            uint16_t pill = off ? T_SURF : tc;
            char ttag[4] = {'T', (char)('1' + i), 0, 0};
            char sn[UL_PNAME_MAX], buf[16];
            trk_short_name(i, sn);

            cv_rrect(x, y0, 92, ch, 6, bg, T_SURF);
            if (sel) cv_frame(x, y0, 92, ch, T_ACCENT);

            cv_text_in(x, y0 + 10, 92, &AF_M, ttag, off ? T_MID : (sel ? T_ACCENT : T_TEXT), bg);
            cv_rect(x + 10, y0 + 40, 72, 3, off ? T_LINE : tc);
            cv_text_in(x, y0 + 50, 92, &AF_S, eng_abbr(ENGINES[tr->eng_req % NENGINES]->name),
                       off ? T_MID : tc, bg);
            cv_free_text(x + 6, y0 + 74, &AF_S, sn, off ? T_MID : T_TEXT, bg, 80);

            {
                int32_t lv_w = clamp((int32_t)tr->p[P_LEVEL] * 76 / 127, 2, 76);
                int32_t pan = tr->p[P_PAN];
                cv_rrect(x + 8, y0 + 108, 76, 9, 3, T_BG, bg);
                if (off) cv_frame(x + 8, y0 + 108, 76, 9, T_RULE);
                else cv_rrect(x + 8, y0 + 108, lv_w, 9, 3, tc, T_BG);
                if (!pan) str_cpy(buf, "PAN:C", sizeof buf);
                else { buf[0] = pan < 0 ? 'L' : 'R'; fmt_int(buf + 1, pan < 0 ? -pan : pan); }
                cv_text_in(x, y0 + 124, 92, &AF_S, buf, T_MID, bg);
            }
            {
                uint32_t vc = 0u;
                for (vi = 0u; vi < NVOICE; vi++)
                    if (tr->v[vi].active) vc++;
                str_cpy(buf, "V:", sizeof buf);
                fmt_int(buf + 2, (int32_t)vc);
                str_cpy(buf + str_len(buf), "/8", sizeof buf - str_len(buf));
                cv_text_in(x, y0 + 152, 92, &AF_S, buf, vc ? T_ACCENT : T_MID, bg);
            }
            cv_rrect(x + 10, y0 + 190, 72, 38, 5, pill, bg);
            cv_text_in(x + 10, y0 + 190 + CAP_IN(M, 38), 72, &AF_M, off ? "OFF" : "ON",
                       off ? T_MID : T_INK, pill);
            {
                int32_t pk = off ? 0 : clamp((int32_t)ul_envfol_q15[i] * 76 / 32768, 2, 76);
                cv_rrect(x + 8, y0 + ch - 48, 76, 9, 3, T_BG, bg);
                if (off) cv_frame(x + 8, y0 + ch - 48, 76, 9, T_RULE);
                else if (pk > 0) cv_rrect(x + 8, y0 + ch - 48, pk, 9, 3, T_ACCENT, T_BG);
            }
            cv_text_in(x, y0 + ch - 30, 92, &AF_S,
                       off ? "0% CPU" : (tr->p[P_MUTE] ? "MUTE" : "ACTIVE"),
                       off ? T_MID : (tr->p[P_MUTE] ? T_ACCENT : T_TEXT), bg);
        }
        return;
    }

    if (tall) {
        uint32_t on_cnt = parts_popN(parts_on_mask());
        uint32_t tot_v = 0u, vi;
        char hdr[24];
        for (i = 0u; i < NTRK; i++)
            for (vi = 0u; vi < NVOICE; vi++)
                if (trk[i].v[vi].active) tot_v++;
        cv_text_on(8, 3, &AF_S, (NTRK > 4u) ? (ui.trk_bank ? "PARTS 2 [T5-8]" : "PARTS 2 [T1-4]") : "PARTS 2: POWER & CPU", c, T_SURF);
        fmt_int(hdr, (int32_t)on_cnt);
        str_cpy(hdr + str_len(hdr), NTRK >= 8u ? "/8  V:" : "/4  V:", sizeof hdr - str_len(hdr));
        fmt_int(hdr + str_len(hdr), (int32_t)tot_v);
        cv_text_r(232, 3, &AF_S, hdr, tot_v ? T_ACCENT : T_MID, T_SURF);
    }

    for (uint32_t k = 0u; k < 4u; k++) {
        i = ui_bank_trk(k);
        int32_t x = 6 + (int32_t)k * 58;
        int32_t y0 = tall ? 22 : 6;
        int32_t ch = tall ? (h - 28) : 108;
        int off = part_off(i);
        int sel = (i == (song.sel % NTRK));
        const track_t *tr = &trk[i];
        uint16_t tc = T_TRK(i);
        uint16_t bg = off ? T_BG : T_RAISE;
        uint16_t pill = off ? T_SURF : tc;
        char ttag[4] = {'T', (char)('1' + i), 0, 0};
        char sn[14], buf[12];
        trk_short_name(i, sn);

        cv_rrect(x, y0, 54, ch, 5, bg, T_SURF);
        if (sel) cv_frame(x, y0, 54, ch, T_ACCENT);

        if (!tall) {
            cv_text_in(x, 12, 54, &AF_M, ttag, off ? T_DIM : sel ? T_ACCENT : T_TEXT, bg);
            cv_text_in(x, 30, 54, &AF_S, eng_abbr(ENGINES[tr->eng_req % NENGINES]->name), off ? T_DIM : T_MID, bg);
            cv_free_text(x + 4, 44, &AF_S, sn, off ? T_DIM : T_TEXT, bg, 46);
            cv_rrect(x + 7, 62, 40, 24, 4, pill, bg);
            cv_text_in(x + 7, 67, 40, &AF_M, off ? "OFF" : "ON", off ? T_DIM : T_INK, pill);
            cv_text_in(x, 96, 54, &AF_S, off ? "0% CPU" : "ACTIVE", off ? T_DIM : T_MID, bg);
            continue;
        }

        /* Tall 240px rich per-track card */
        cv_text_in(x, y0 + 5, 54, &AF_M, ttag, off ? T_MID : (sel ? T_ACCENT : T_TEXT), bg);
        cv_rect(x + 6, y0 + 25, 42, 2, off ? T_LINE : tc);
        cv_text_in(x, y0 + 30, 54, &AF_S, eng_abbr(ENGINES[tr->eng_req % NENGINES]->name),
                   off ? T_MID : tc, bg);
        cv_free_text(x + 4, y0 + 46, &AF_S, sn, off ? T_MID : T_TEXT, bg, 46);

        /* Level + Pan telemetry */
        {
            int32_t lv_w = clamp((int32_t)tr->p[P_LEVEL] * 42 / 127, 2, 42);
            int32_t pan = tr->p[P_PAN];
            cv_rrect(x + 6, y0 + 66, 42, 6, 2, T_BG, bg);
            if (off) cv_frame(x + 6, y0 + 66, 42, 6, T_RULE);
            else cv_rrect(x + 6, y0 + 66, lv_w, 6, 2, tc, T_BG);
            if (!pan) str_cpy(buf, "PAN:C", sizeof buf);
            else { buf[0] = pan < 0 ? 'L' : 'R'; fmt_int(buf + 1, pan < 0 ? -pan : pan); }
            cv_text_in(x, y0 + 75, 54, &AF_S, buf, T_MID, bg);
        }

        /* Active Voices / Voice Reserve */
        {
            uint32_t vc = 0u, vi;
            for (vi = 0u; vi < NVOICE; vi++)
                if (tr->v[vi].active) vc++;
            str_cpy(buf, "V:", sizeof buf);
            fmt_int(buf + 2, (int32_t)vc);
            str_cpy(buf + str_len(buf), "/8", sizeof buf - str_len(buf));
            cv_text_in(x, y0 + 93, 54, &AF_S, buf, vc ? T_ACCENT : T_MID, bg);
        }

        /* Power ON/OFF Pill */
        cv_rrect(x + 6, y0 + 114, 42, 28, 4, pill, bg);
        cv_text_in(x + 6, y0 + 114 + CAP_IN(M, 28), 42, &AF_M, off ? "OFF" : "ON",
                   off ? T_MID : T_INK, pill);

        /* Live Output / CPU Activity Bar */
        {
            int32_t pk = off ? 0 : clamp((int32_t)ul_envfol_q15[i] * 42 / 32768, 2, 42);
            cv_rrect(x + 6, y0 + ch - 36, 42, 6, 2, T_BG, bg);
            if (off) cv_frame(x + 6, y0 + ch - 36, 42, 6, T_RULE);
            else if (pk > 0) cv_rrect(x + 6, y0 + ch - 36, pk, 6, 2, T_ACCENT, T_BG);
        }
        cv_text_in(x, y0 + ch - 22, 54, &AF_S,
                   off ? "0% CPU" : (tr->p[P_MUTE] ? "MUTE" : "ACTIVE"),
                   off ? T_MID : (tr->p[P_MUTE] ? T_ACCENT : T_TEXT), bg);
    }
}

#endif /* UNLEASHED_UI_PARTS_H */
