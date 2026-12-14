/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 cartesive (FuMi-1), Felucca Unleashed Contributors
 * Virtual 4-knob page cards, knob handlers, and canvas visualizers for FuMi-1 v0.15 features:
 *   SCL  : TUNING (GR_FUMI_TUN: TEMPER / DEPTH / A4 / FINE), MICRO (GR_FUMI_MIC: DEG / CENT / COPY / ACTV)
 *   EDIT : FUMI ART (GR_FUMI_ART: YOIN / HIKIRO / ATOOSH / OSHIDE), FUMI BND (GR_FUMI_BND: TGT / TIME / UP / DN)
 *   ARP  : ARP 3 (GR_FUMI_ARP: OROSHI / PAIR / TA LVL / JIT) */
#ifndef UNLEASHED_FUMI_UI_C
#define UNLEASHED_FUMI_UI_C

static uint8_t fumi_ui_deg;
static uint8_t fumi_ui_copy;

static int fumi_ui_page(uint32_t g)
{
    return g >= GR_FUMI_TUN && g <= GR_FUMI_ARP;
}

static int fumi_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    const ul_fumi_trk_t *ft = &ul_ext.fumi[ti];
    *lb = "";
    *unit = "";
    *ratio = -1;
    val[0] = 0;
    c &= 3u;

    switch (g) {
    case GR_FUMI_TUN: {
        static const char *const L[4] = {"TEMPER", "DEPTH", "A4 REF", "FINE"};
        *lb = L[c];
        if (c == 0u) {
            uint32_t tm = ul_ext.fumi_temper % FUMI_TN_N;
            str_cpy(val, FUMI_TN_NAMES[tm], 7);
            *ratio = (int32_t)tm * 1000 / (FUMI_TN_N - 1);
            return tm != FUMI_TN_EQUAL;
        } else if (c == 1u) {
            int32_t dp = fumi_depth_pct();
            fmt_int(val, dp);
            *unit = "%";
            *ratio = dp * 1000 / 150;
            return ul_ext.fumi_temper != FUMI_TN_EQUAL && dp != 100;
        } else if (c == 2u) {
            int32_t hz = fumi_a4_hz();
            fmt_int(val, hz);
            *unit = "Hz";
            *ratio = (hz - 430) * 1000 / 15;
            return hz != 440;
        } else {
            int32_t fn = song.g[G_TUNE];
            duell_fmt_signed(val, fn);
            *unit = "ct";
            *ratio = ((fn + 50) * 1000) / 100;
            return fn != 0;
        }
    }
    case GR_FUMI_MIC: {
        static const char *const DEG_N[12] = {"0 MI", "1 FA", "2 F#", "3 SO", "4 G#", "5 LA",
                                              "6 Bb", "7 TI", "8 DO", "9 C#", "10RE", "11Eb"};
        static const char *const COPY_N[3] = {"NONE", "SUIKO", "KOTO"};
        static const char *const L[4] = {"DEG", "CENT", "COPY", "ACTV"};
        uint32_t deg = fumi_ui_deg % 12u;
        *lb = L[c];
        if (c == 0u) {
            str_cpy(val, DEG_N[deg], 7);
            *ratio = (int32_t)deg * 1000 / 11;
            return 1;
        } else if (c == 1u) {
            int32_t uc = ul_ext.fumi_user_cents[deg];
            duell_fmt_signed(val, uc);
            *unit = "ct";
            *ratio = ((uc + 50) * 1000) / 100;
            return ul_ext.fumi_temper == FUMI_TN_USER && uc != 0;
        } else if (c == 2u) {
            str_cpy(val, COPY_N[fumi_ui_copy % 3u], 7);
            *ratio = (int32_t)(fumi_ui_copy % 3u) * 500;
            return fumi_ui_copy != 0u;
        } else {
            int32_t c10 = fumi_temper_c10(deg);
            int32_t ct = c10 >= 0 ? (c10 + 5) / 10 : -((-c10 + 5) / 10);
            duell_fmt_signed(val, ct);
            *unit = "ct";
            *ratio = clamp(((ct + 50) * 1000) / 100, 0, 1000);
            return c10 != 0;
        }
    }
    case GR_FUMI_ART: {
        static const char *const L[4] = {"YOIN", "HIKIRO", "ATOOSH", "OSHIDE"};
        *lb = L[c];
        if (c == 0u) {
            if (ft->yoin == 0u) str_cpy(val, "OFF", 7);
            else fmt_int(val, ft->yoin);
            *ratio = (int32_t)ft->yoin * 1000 / 100;
            return ft->yoin > 0u;
        } else if (c == 1u) {
            if (ft->hikiiro == 0u) str_cpy(val, "OFF", 7);
            else fmt_int(val, ft->hikiiro);
            *ratio = (int32_t)ft->hikiiro * 1000 / 100;
            return ft->hikiiro > 0u;
        } else if (c == 2u) {
            if (ft->atooshi == 0u) str_cpy(val, "OFF", 7);
            else fmt_int(val, ft->atooshi);
            *ratio = (int32_t)ft->atooshi * 1000 / 100;
            return ft->atooshi > 0u;
        } else {
            fmt_int(val, ft->oshide);
            *ratio = (int32_t)ft->oshide * 1000 / 127;
            return ft->oshide > 0u;
        }
    }
    case GR_FUMI_BND: {
        static const char *const L[4] = {"TGT", "TIME", "UP", "DN"};
        *lb = L[c];
        if (c == 0u) {
            uint32_t bt = ft->bend_tgt % FUMI_BT_N;
            str_cpy(val, FUMI_BT_NAMES[bt], 7);
            *ratio = (int32_t)bt * 500;
            return 1;
        } else if (c == 1u) {
            int32_t ms = fumi_bend_time_ms(ft);
            fmt_int(val, ms);
            *unit = "ms";
            *ratio = clamp((ms - 20) * 1000 / 254, 0, 1000);
            return ms != 90;
        } else if (c == 2u) {
            int on = fumi_bend[ti].hold_dir == 1u;
            str_cpy(val, on ? "HOLD" : "OFF", 7);
            *ratio = on ? 1000 : 0;
            return on;
        } else {
            int on = fumi_bend[ti].hold_dir == 2u;
            str_cpy(val, on ? "HOLD" : "OFF", 7);
            *ratio = on ? 1000 : 0;
            return on;
        }
    }
    case GR_FUMI_ARP: {
        static const char *const L[4] = {"OROSHI", "PAIR", "TA LVL", "JITTER"};
        *lb = L[c];
        if (c == 0u) {
            uint32_t om = ft->oro_len % FUMI_ORO_N;
            str_cpy(val, FUMI_ORO_NAMES[om], 7);
            *ratio = (int32_t)om * 1000 / (FUMI_ORO_N - 1);
            return om != FUMI_ORO_NONE;
        } else if (c == 1u) {
            int32_t pg = fumi_pair_gap(ft);
            fmt_int(val, pg);
            *unit = "%";
            *ratio = (pg - 30) * 1000 / 20;
            return pg != 42;
        } else if (c == 2u) {
            int32_t tl = fumi_ta_lvl(ft);
            fmt_int(val, tl);
            *ratio = (tl - 30) * 1000 / 70;
            return tl != 64;
        } else {
            int32_t jt = fumi_jitter_pct(ft);
            fmt_int(val, jt);
            *unit = "%";
            *ratio = jt * 1000 / 20;
            return jt > 0;
        }
    }
    default:
        return 0;
    }
}

static void fumi_ui_knob(uint32_t g, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    ul_fumi_trk_t *ft = &ul_ext.fumi[ti];
    if (!s)
        return;
    c &= 3u;
    switch (g) {
    case GR_FUMI_TUN:
        if (c == 0u) ul_ext.fumi_temper = (uint8_t)clamp((int32_t)ul_ext.fumi_temper + (s > 0 ? 1 : -1), 0, FUMI_TN_N - 1);
        else if (c == 1u) fumi_depth_set(fumi_depth_pct() + s * 2);
        else if (c == 2u) fumi_a4_set(fumi_a4_hz() + (s > 0 ? 1 : -1));
        else song.g[G_TUNE] = (int16_t)clamp((int32_t)song.g[G_TUNE] + s, -50, 50);
        break;
    case GR_FUMI_MIC:
        if (c == 0u) {
            fumi_ui_deg = (uint8_t)((fumi_ui_deg + 12u + (s > 0 ? 1 : 11)) % 12u);
        } else if (c == 1u) {
            uint32_t d = fumi_ui_deg % 12u;
            ul_ext.fumi_user_cents[d] = (int8_t)clamp((int32_t)ul_ext.fumi_user_cents[d] + s, -50, 50);
        } else if (c == 2u) {
            uint32_t cp = (uint32_t)clamp((int32_t)fumi_ui_copy + (s > 0 ? 1 : -1), 0, 2);
            fumi_ui_copy = (uint8_t)cp;
            if (cp == 1u || cp == 2u) {
                uint32_t k, src = cp == 1u ? FUMI_TN_SUIKO : FUMI_TN_KOTO;
                for (k = 0; k < 12u; k++) {
                    int32_t c10 = FUMI_TN_C10[src][k];
                    ul_ext.fumi_user_cents[k] = (int8_t)(c10 >= 0 ? (c10 + 5) / 10 : -((-c10 + 5) / 10));
                }
                ul_ext.fumi_temper = FUMI_TN_USER;
            }
        }
        break;
    case GR_FUMI_ART:
        if (c == 0u) ft->yoin = (uint8_t)clamp((int32_t)ft->yoin + s * 2, 0, 100);
        else if (c == 1u) ft->hikiiro = (uint8_t)clamp((int32_t)ft->hikiiro + s * 2, 0, 100);
        else if (c == 2u) ft->atooshi = (uint8_t)clamp((int32_t)ft->atooshi + s * 2, 0, 100);
        else ft->oshide = (uint8_t)clamp((int32_t)ft->oshide + s * 2, 0, 127);
        break;
    case GR_FUMI_BND:
        if (c == 0u) ft->bend_tgt = (uint8_t)clamp((int32_t)ft->bend_tgt + (s > 0 ? 1 : -1), 0, FUMI_BT_N - 1);
        else if (c == 1u) {
            int32_t ms = clamp(fumi_bend_time_ms(ft) + s * 5, 20, 274);
            ft->bend_time = (ms == 90) ? 0u : (uint8_t)((ms - 20) / 2);
        } else if (c == 2u) {
            fumi_bend_trigger(ti, 1, s > 0 ? 1 : 0, 0);
        } else {
            fumi_bend_trigger(ti, 0, s > 0 ? 1 : 0, 0);
        }
        break;
    case GR_FUMI_ARP:
        if (c == 0u) ft->oro_len = (uint8_t)clamp((int32_t)ft->oro_len + (s > 0 ? 1 : -1), 0, FUMI_ORO_N - 1);
        else if (c == 1u) {
            int32_t pg = clamp(fumi_pair_gap(ft) + s, 30, 50);
            ft->pair_gap = (uint8_t)pg;
        } else if (c == 2u) {
            int32_t tl = clamp(fumi_ta_lvl(ft) + s * 2, 30, 100);
            ft->ta_lvl = (uint8_t)tl;
        } else {
            int32_t jt = clamp(fumi_jitter_pct(ft) + s, 0, 20);
            ft->jitter = (uint8_t)(jt + 1);
        }
        break;
    default:
        break;
    }
    ui.force = 1;
}

static void graph_fumi(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK;
    const ul_fumi_trk_t *ft = &ul_ext.fumi[ti];
    int32_t w = (int32_t)(cv_w ? cv_w : (ul_is_hd() ? (int32_t)ul_half_w() : 240));
    int32_t h = (int32_t)graph_h(), mid = h / 2, x;
    int32_t hd = (ul_is_hd() && w >= 360 && h >= 240);
    int32_t wide = (h >= 150);
    int32_t box_x = hd ? 14 : 10, box_w = w - (hd ? 28 : 20);
    char b[24];
    (void)c;

    if (g == GR_FUMI_TUN || g == GR_FUMI_MIC) {
        uint32_t k;
        int32_t top_y = hd ? 52 : (wide ? 22 : 4);
        int32_t box_h = hd ? (h - 98) : (wide ? (h - 46) : (h - 8));
        int32_t wmid = top_y + box_h / 2;
        int32_t max_bar = box_h / 2 - (hd ? 14 : 6);
        if (hd) {
            uint32_t tm = ul_ext.fumi_temper % FUMI_TN_N;
            cv_text_on(14, 10, &AF_M, g == GR_FUMI_TUN ? "MICROTONAL TEMPER" : "MICROTONAL DEGREE", T_THEME, T_SURF);
            cv_rrect(w - 114, 9, 100, 26, 4, tm != FUMI_TN_EQUAL ? T_ACCENT : T_RAISE, T_SURF);
            cv_text_in(w - 114, 9 + CAP_IN(S, 26), 100, &AF_S, FUMI_TN_NAMES[tm],
                       tm != FUMI_TN_EQUAL ? T_INK : T_TEXT, tm != FUMI_TN_EQUAL ? T_ACCENT : T_RAISE);
            cv_rect(14, 44, box_w, 1, T_RAISE);
            cv_rrect(box_x, top_y, box_w, box_h, 6, T_BG, T_SURF);
        } else if (wide) {
            uint32_t tm = ul_ext.fumi_temper % FUMI_TN_N;
            cv_text_on(10, 4, &AF_S, g == GR_FUMI_TUN ? "MICROTONAL TEMPER" : "MICROTONAL DEGREE", T_THEME, T_SURF);
            cv_rrect(176, 3, 54, 15, 3, tm != FUMI_TN_EQUAL ? T_ACCENT : T_RAISE, T_SURF);
            cv_text_in(176, 4, 54, &AF_S, FUMI_TN_NAMES[tm], tm != FUMI_TN_EQUAL ? T_INK : T_TEXT,
                       tm != FUMI_TN_EQUAL ? T_ACCENT : T_RAISE);
            cv_rrect(10, top_y, 220, box_h, 4, T_BG, T_SURF);
        }
        cv_line(box_x + 4, wmid, box_x + box_w - 4, wmid, T_DIM);
        for (k = 0; k < 12u; k++) {
            int32_t slot_w = (box_w - (hd ? 24 : 16)) / 12;
            int32_t bx = box_x + (hd ? 14 : 10) + (int32_t)k * slot_w;
            int32_t bw = hd ? (slot_w - 8) : 11;
            int32_t c10 = fumi_temper_c10(k);
            int32_t bar = clamp((c10 * max_bar) / 500, -max_bar, max_bar);
            int sel = (g == GR_FUMI_MIC && k == (fumi_ui_deg % 12u));
            uint16_t col = sel ? T_ACCENT : c10 ? T_THEME : T_DIM;
            int32_t top = bar >= 0 ? wmid - bar : wmid;
            int32_t bh = bar >= 0 ? (bar ? bar : 2) : -bar;
            cv_rrect(bx, top, bw, bh < 2 ? 2 : bh, hd ? 2 : 1, col, wide ? T_BG : T_SURF);
        }
        if (wide) {
            int32_t fy = h - (hd ? 30 : 18);
            if (g == GR_FUMI_TUN) {
                str_cpy(b, "A4 ", sizeof b);
                fmt_int(b + 3, fumi_a4_hz());
                str_cpy(b + str_len(b), "Hz", sizeof b - str_len(b));
                cv_text_on(box_x, fy, &AF_S, b, T_MID, T_SURF);
                str_cpy(b, "DEPTH ", sizeof b);
                fmt_int(b + 6, fumi_depth_pct());
                str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
                cv_text_r(w - box_x, fy, &AF_S, b, T_TEXT, T_SURF);
            } else {
                static const char *const DEG_N[12] = {"MI", "FA", "F#", "SO", "G#", "LA", "Bb", "TI", "DO", "C#", "RE", "Eb"};
                uint32_t deg = fumi_ui_deg % 12u;
                int32_t c10 = fumi_temper_c10(deg);
                int32_t ct = c10 >= 0 ? (c10 + 5) / 10 : -((-c10 + 5) / 10);
                str_cpy(b, "DEG ", sizeof b);
                str_cpy(b + 4, DEG_N[deg], sizeof b - 4);
                cv_text_on(box_x, fy, &AF_S, b, T_ACCENT, T_SURF);
                duell_fmt_signed(b, ct);
                str_cpy(b + str_len(b), " ct", sizeof b - str_len(b));
                cv_text_r(w - box_x, fy, &AF_S, b, ct ? T_TEXT : T_MID, T_SURF);
            }
        }
        return;
    }
    if (g == GR_FUMI_BND) {
        int32_t top_y = hd ? 52 : (wide ? 22 : 4);
        int32_t box_h = hd ? (h - 98) : (wide ? (h - 46) : (h - 8));
        int32_t pbot = top_y + box_h - (hd ? 14 : 6), ptop = top_y + (hd ? 14 : 6), ph = pbot - ptop;
        int32_t prev_y = pbot, x0 = box_x + 8, x1 = box_x + box_w - 8;
        uint32_t bt = ft->bend_tgt % FUMI_BT_N;
        if (hd) {
            cv_text_on(14, 10, &AF_M, "PITCH BEND PROFILE", T_THEME, T_SURF);
            cv_rrect(w - 114, 9, 100, 26, 4, fumi_bend[ti].active ? T_ACCENT : T_RAISE, T_SURF);
            cv_text_in(w - 114, 9 + CAP_IN(S, 26), 100, &AF_S, FUMI_BT_NAMES[bt],
                       fumi_bend[ti].active ? T_INK : T_TEXT, fumi_bend[ti].active ? T_ACCENT : T_RAISE);
            cv_rect(14, 44, box_w, 1, T_RAISE);
            cv_rrect(box_x, top_y, box_w, box_h, 6, T_BG, T_SURF);
        } else if (wide) {
            cv_text_on(10, 4, &AF_S, "PITCH BEND PROFILE", T_THEME, T_SURF);
            cv_rrect(176, 3, 54, 15, 3, fumi_bend[ti].active ? T_ACCENT : T_RAISE, T_SURF);
            cv_text_in(176, 4, 54, &AF_S, FUMI_BT_NAMES[bt], fumi_bend[ti].active ? T_INK : T_TEXT,
                       fumi_bend[ti].active ? T_ACCENT : T_RAISE);
            cv_rrect(10, top_y, 220, box_h, 4, T_BG, T_SURF);
        }
        cv_line(x0, pbot, x1, pbot, T_DIM);
        for (x = x0; x <= x1 - 2; x += 2) {
            float u = (float)(x - x0) / (float)(x1 - x0 - 2);
            float s = u * u * (3.0f - 2.0f * u);   /* Hermite S-curve preview */
            int32_t py = pbot - (int32_t)(s * (float)ph);
            if (x > x0)
                cv_line_t(x - 2, prev_y, x, py, fumi_bend[ti].active ? T_ACCENT : T_THEME, hd ? 3 : 2);
            prev_y = py;
        }
        if (wide) {
            int32_t fy = h - (hd ? 30 : 18);
            int32_t ms = fumi_bend_time_ms(ft);
            str_cpy(b, "TIME ", sizeof b);
            fmt_int(b + 5, ms);
            str_cpy(b + str_len(b), "ms", sizeof b - str_len(b));
            cv_text_on(box_x, fy, &AF_S, b, T_MID, T_SURF);
            cv_text_r(w - box_x, fy, &AF_S,
                      fumi_bend[ti].hold_dir == 1u ? "UP HOLD" : fumi_bend[ti].hold_dir == 2u ? "DN HOLD" : "FREE",
                      fumi_bend[ti].hold_dir ? T_ACCENT : T_MID, T_SURF);
        }
        return;
    }
    if (g == GR_FUMI_ART) {
        int32_t top_y = hd ? 52 : (wide ? 22 : 4);
        int32_t box_h = hd ? (h - 98) : (wide ? (h - 46) : (h - 8));
        int32_t wmid = top_y + box_h / 2;
        int32_t max_a = box_h / 2 - (hd ? 14 : 6);
        int32_t prev_y = wmid, x0 = box_x + 8, x1 = box_x + box_w - 8;
        if (hd) {
            cv_text_on(14, 10, &AF_M, "SHAMISEN / KOTO ART", T_THEME, T_SURF);
            str_cpy(b, "YOIN ", sizeof b);
            fmt_int(b + 5, ft->yoin);
            cv_rrect(w - 114, 9, 100, 26, 4, ft->yoin ? T_ACCENT : T_RAISE, T_SURF);
            cv_text_in(w - 114, 9 + CAP_IN(S, 26), 100, &AF_S, b,
                       ft->yoin ? T_INK : T_TEXT, ft->yoin ? T_ACCENT : T_RAISE);
            cv_rect(14, 44, box_w, 1, T_RAISE);
            cv_rrect(box_x, top_y, box_w, box_h, 6, T_BG, T_SURF);
        } else if (wide) {
            cv_text_on(10, 4, &AF_S, "SHAMISEN / KOTO ART", T_THEME, T_SURF);
            str_cpy(b, "YOIN ", sizeof b);
            fmt_int(b + 5, ft->yoin);
            cv_rrect(172, 3, 58, 15, 3, ft->yoin ? T_ACCENT : T_RAISE, T_SURF);
            cv_text_in(172, 4, 58, &AF_S, b, ft->yoin ? T_INK : T_TEXT, ft->yoin ? T_ACCENT : T_RAISE);
            cv_rrect(10, top_y, 220, box_h, 4, T_BG, T_SURF);
        }
        cv_line(x0, wmid, x1, wmid, T_DIM);
        for (x = x0; x <= x1 - 2; x += 2) {
            float ms = (float)(x - x0) * (320.0f / (float)(x1 - x0 - 2));
            float dc = (float)ft->oshide * (100.0f / 127.0f);
            if (ft->hikiiro > 0u && ms < 150.0f)
                dc -= (0.4f * (float)ft->hikiiro) * (1.0f - ms / 150.0f);
            if (ft->atooshi > 0u && ms > 200.0f)
                dc += (float)ft->atooshi * (ms >= 260.0f ? 1.0f : (ms - 200.0f) / 60.0f);
            int32_t py = clamp(wmid - (int32_t)(dc * (float)max_a / 140.0f), top_y + 6, top_y + box_h - 6);
            if (x > x0)
                cv_line_t(x - 2, prev_y, x, py, T_THEME, hd ? 3 : 2);
            prev_y = py;
        }
        if (wide) {
            int32_t fy = h - (hd ? 30 : 18);
            str_cpy(b, "HIK ", sizeof b); fmt_int(b + 4, ft->hikiiro);
            cv_text_on(box_x, fy, &AF_S, b, ft->hikiiro ? T_TEXT : T_MID, T_SURF);
            str_cpy(b, "OSH ", sizeof b); fmt_int(b + 4, ft->oshide);
            cv_text_on(hd ? (w / 2 - 28) : 92, fy, &AF_S, b, ft->oshide ? T_THEME : T_MID, T_SURF);
            str_cpy(b, "ATO ", sizeof b); fmt_int(b + 4, ft->atooshi);
            cv_text_r(w - box_x, fy, &AF_S, b, ft->atooshi ? T_ACCENT : T_MID, T_SURF);
        }
        return;
    }
    if (g == GR_FUMI_ARP) {
        /* KA-ta active step + exponential Oroshi accelerando curve + Shamisen strings */
        uint32_t om = ft->oro_len % FUMI_ORO_N;
        int32_t pg_pct = fumi_pair_gap(ft);
        int32_t tl_pct = fumi_ta_lvl(ft);
        int32_t jt_pct = fumi_jitter_pct(ft);
        int32_t top = hd ? 52 : 24, bot = h - (hd ? 46 : 24), area_h = bot - top;
        int arp_run = (song.playing || trk[ti].nheld > 0u || trk[ti].arp_note > 0u);
        uint32_t act_k = arp_run ? ((trk[ti].arp_idx + (ui.frame / 4u)) % 10u) : 0u;
        int32_t step = hd ? 62 : 36, px = box_x + (hd ? 14 : 8), k, prev_cx = 0, prev_cy = 0;
        int32_t bar_w = hd ? 14 : 8;
        int32_t oro_decay = (om == FUMI_ORO_NONE) ? 100 : (om == FUMI_ORO_SHORT) ? 74 : (om == FUMI_ORO_LONG) ? 88 : 82;
        if (area_h < 32) area_h = 32;

        if (hd) {
            cv_text_on(14, 10, &AF_M, "OROSHI & KA-TA", T_THEME, T_SURF);
            cv_rrect(w - 114, 9, 100, 26, 4, om != FUMI_ORO_NONE ? T_ACCENT : T_RAISE, T_SURF);
            cv_text_in(w - 114, 9 + CAP_IN(S, 26), 100, &AF_S, FUMI_ORO_NAMES[om],
                       om != FUMI_ORO_NONE ? T_INK : T_TEXT, om != FUMI_ORO_NONE ? T_ACCENT : T_RAISE);
            cv_rect(14, 44, box_w, 1, T_RAISE);
        } else {
            cv_text_on(10, 4, &AF_S, "OROSHI & KA-TA", T_THEME, T_SURF);
            cv_rrect(176, 3, 54, 15, 3, om != FUMI_ORO_NONE ? T_ACCENT : T_RAISE, T_SURF);
            cv_text_in(176, 4, 54, &AF_S, FUMI_ORO_NAMES[om], om != FUMI_ORO_NONE ? T_INK : T_TEXT,
                       om != FUMI_ORO_NONE ? T_ACCENT : T_RAISE);
        }

        cv_rrect(box_x, top, box_w, area_h, hd ? 6 : 4, T_BG, T_SURF);
        /* 3 Shamisen / Koto horizontal silk strings */
        for (k = 0; k < 3; k++) {
            int32_t sy = top + (hd ? 24 : 12) + (k * (area_h - (hd ? 48 : 24))) / 2;
            cv_rect(box_x + 6, sy, box_w - 12, 1, T_RAISE);
        }

        for (k = 0; k < 10 && px < box_x + box_w - bar_w; k++) {
            int ka = (k & 1) == 0;
            int is_act = arp_run && ((uint32_t)k == act_k);
            int32_t bar_max = area_h - (hd ? 28 : 14);
            int32_t bh = ka ? bar_max : clamp((tl_pct * bar_max) / 100, 6, bar_max);
            int32_t step_base = hd ? 16 : 10, step_rng = hd ? 48 : 28;
            int32_t curve_y = top + 8 + ((step - step_base) * (area_h - 24)) / step_rng;
            uint16_t bcol = is_act ? T_ACCENT : (ka ? T_THEME : (uint16_t)c);
            curve_y = clamp(curve_y, top + 6, bot - 8);
            cv_rrect(px, bot - (hd ? 8 : 4) - bh, bar_w, bh, 2, bcol, T_BG);
            if (is_act)
                cv_rect(px + 2, top + 4, bar_w - 4, 4, T_ACCENT);
            if (k > 0)
                cv_line(prev_cx, prev_cy, px + bar_w / 2, curve_y, om != FUMI_ORO_NONE ? T_TEXT : T_MID);
            prev_cx = px + bar_w / 2;
            prev_cy = curve_y;
            px += ka ? (step * pg_pct) / 50 : (step * (100 - pg_pct)) / 50;
            if (om != FUMI_ORO_NONE && step > step_base)
                step = (step * oro_decay) / 100;
        }

        {
            int32_t fy = h - (hd ? 30 : 18);
            str_cpy(b, "GAP ", sizeof b);
            fmt_int(b + 4, pg_pct);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
            cv_text_on(box_x, fy, &AF_S, b, T_MID, T_SURF);

            str_cpy(b, "TA ", sizeof b);
            fmt_int(b + 3, tl_pct);
            cv_text_on(hd ? (w / 2 - 24) : 92, fy, &AF_S, b, T_TEXT, T_SURF);

            str_cpy(b, "JIT ", sizeof b);
            fmt_int(b + 4, jt_pct);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
            cv_text_r(w - box_x, fy, &AF_S, b, jt_pct ? T_ACCENT : T_MID, T_SURF);
        }
    }
    (void)mid;
}

#endif /* UNLEASHED_FUMI_UI_C */
