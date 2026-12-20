/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote 04 UI Pages:
 *   - GR_DUAL_A (EDIT > DUAL ENG): ENG B, TOPO, MIX, SHAPE
 *   - GR_DUAL_B (EDIT > DUAL MOD): COARSE, FINE, XMOD, ENV->B */
#ifndef UNLEASHED_UL_DUAL_UI_C
#define UNLEASHED_UL_DUAL_UI_C

static const char *const DUAL_ENG_NAMES[DU_ENG_N] = {
    "OFF", "VA", "WTBL", "FM2", "PLCK", "PRSM", "SAWS", "NOIS"
};
static const char *const DUAL_TOPO_NAMES[DTOPO_N] = {
    "LYR", "FLTFM", "XFM", "WRPS", "VLKY"
};

static int ul_dual_ui_page(uint32_t g)
{
    return g == GR_DUAL_A || g == GR_DUAL_B;
}

static int ul_dual_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    const ul_dual_trk_t *cfg = &ul_dual_cfg[ti];
    *lb = "";
    *unit = "";
    *ratio = -1;
    val[0] = 0;

    if (g == GR_DUAL_A) {
        if (c == 0u) {
            *lb = "ENG B";
            if (!ul_dual_eng_compat(trk[ti].eng_req)) {
                str_cpy(val, "N/A", 7);
                *ratio = 0;
                return 0;
            }
            str_cpy(val, DUAL_ENG_NAMES[cfg->eng % DU_ENG_N], 7);
            *ratio = (int32_t)cfg->eng * 1000 / (DU_ENG_N - 1u);
            return cfg->eng != DU_OFF;
        }
        if (c == 1u) {
            *lb = "TOPO";
            str_cpy(val, DUAL_TOPO_NAMES[cfg->topo % DTOPO_N], 7);
            *ratio = (int32_t)cfg->topo * 1000 / (DTOPO_N - 1u);
            return cfg->eng != DU_OFF;
        }
        if (c == 2u) {
            *lb = "MIX";
            fmt_int(val, cfg->mix);
            *ratio = (int32_t)cfg->mix * 10;
            return cfg->eng != DU_OFF && cfg->mix != 0u;
        }
        *lb = "SHP";
        fmt_int(val, cfg->shape);
        *ratio = (int32_t)cfg->shape * 10;
        return cfg->eng != DU_OFF;
    }

    if (g == GR_DUAL_B) {
        if (c == 0u) {
            *lb = "COAR";
            duell_fmt_signed(val, cfg->coarse);
            *ratio = ((int32_t)cfg->coarse + 24) * 1000 / 48;
            return cfg->coarse != 0;
        }
        if (c == 1u) {
            *lb = "FINE";
            duell_fmt_signed(val, cfg->fine);
            *ratio = ((int32_t)cfg->fine + 50) * 10;
            return cfg->fine != 0;
        }
        if (c == 2u) {
            *lb = "XMOD";
            fmt_int(val, cfg->xmod);
            *ratio = (int32_t)cfg->xmod * 10;
            return cfg->xmod != 0u;
        }
        *lb = "ENV B";
        duell_fmt_signed(val, cfg->env_amt);
        *ratio = ((int32_t)cfg->env_amt + 100) * 5;
        return cfg->env_amt != 0;
    }
    return 0;
}

static void ul_dual_ui_knob(uint32_t g, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    ul_dual_trk_t *cfg = &ul_dual_cfg[ti];
    if (!s) return;

    if (g == GR_DUAL_A) {
        if (c == 0u) {
            if (!ul_dual_eng_compat(trk[ti].eng_req)) {
                cfg->eng = DU_OFF;
                ui.force = 1;
                return;
            }
            uint8_t prev = cfg->eng;
            cfg->eng = (uint8_t)clamp((int32_t)cfg->eng + (s > 0 ? 1 : -1), 0, DU_ENG_N - 1u);
            if (prev == DU_OFF && cfg->eng != DU_OFF && cfg->mix == 0u)
                cfg->mix = 50u;
        } else if (c == 1u) {
            cfg->topo = (uint8_t)clamp((int32_t)cfg->topo + (s > 0 ? 1 : -1), 0, DTOPO_N - 1u);
        } else if (c == 2u) {
            cfg->mix = (uint8_t)clamp((int32_t)cfg->mix + s * 2, 0, 100);
        } else {
            cfg->shape = (uint8_t)clamp((int32_t)cfg->shape + s * 2, 0, 100);
        }
    } else if (g == GR_DUAL_B) {
        if (c == 0u)      cfg->coarse  = (int8_t)clamp((int32_t)cfg->coarse + (s > 0 ? 1 : -1), -24, 24);
        else if (c == 1u) cfg->fine    = (int8_t)clamp((int32_t)cfg->fine + s * 2, -50, 50);
        else if (c == 2u) cfg->xmod    = (uint8_t)clamp((int32_t)cfg->xmod + s * 2, 0, 100);
        else              cfg->env_amt = (int8_t)clamp((int32_t)cfg->env_amt + s * 3, -100, 100);
    }
    ui.force = 1;
}

static void dual_draw_wave(int32_t x, int32_t y, int32_t w, int32_t hh, uint32_t eng_mode, uint32_t shp, uint16_t col, uint16_t bg)
{
    int32_t cy = y + hh / 2, amp = (hh - 8) / 2, i, px = x, py = cy;
    cv_rrect(x, y, w, hh, 3, bg, T_SURF);
    cv_line(x + 2, cy, x + w - 3, cy, T_LINE);
    if (amp < 3) amp = 3;
    for (i = 0; i < w - 4; i++) {
        uint32_t ph = (uint32_t)((i * 256) / (w > 5 ? w - 5 : 1));
        int32_t s = 0;
        if (eng_mode == 0u) {
            s = (i & 4) ? 0 : 0;
        } else if (eng_mode == DU_VA) {
            int32_t pw = 128 + ((int32_t)shp - 50) * 90 / 50;
            int32_t sq = (int32_t)(ph & 255u) < pw ? 120 : -120;
            int32_t sw = (int32_t)(ph & 255u) - 128;
            s = (sq * (int32_t)shp + sw * (100 - (int32_t)shp)) / 100;
        } else if (eng_mode == DU_WTBL) {
            uint32_t a1 = (ph * 2u) & 1023u, a2 = (ph * (3u + (shp >> 4))) & 1023u;
            s = (sine_i(a1 << 22) * 80 + sine_i(a2 << 22) * 48) >> 15;
        } else if (eng_mode == DU_FM2) {
            int32_t mod = (sine_i(((ph * 3u) & 255u) << 24) * (int32_t)(20 + shp * 2)) >> 15;
            s = sine_i((uint32_t)(((int32_t)(ph * 2u) + mod) << 24)) >> 8;
        } else if (eng_mode == DU_PLUCK) {
            int32_t env = 128 - (i * 105) / (w > 4 ? w - 4 : 1);
            s = (sine_i((ph * (3u + (shp >> 5))) << 24) * env) >> 15;
        } else if (eng_mode == DU_PRISM) {
            int32_t a = sine_i((ph * 2u) << 24) >> 9;
            int32_t b = sine_i((ph * 5u + shp) << 24) >> 10;
            s = a + b;
        } else if (eng_mode == DU_SAWS) {
            int32_t s1 = (int32_t)((ph * 2u) & 255u) - 128;
            int32_t s2 = (int32_t)(((ph * 2u) + (shp >> 1)) & 255u) - 128;
            s = (s1 + s2) * 58 / 128;
        } else {
            uint32_t r = (uint32_t)(i * 1103515245u + 12345u + shp * 31u);
            s = ((int32_t)((r >> 16) & 255u) - 128) * 90 / 128;
        }
        int32_t ny = cy - clamp(s * amp / 128, -amp, amp);
        int32_t nx = x + 2 + i;
        if (i > 0) cv_line_t(px, py, nx, ny, col, 2);
        px = nx; py = ny;
    }
}

static int32_t ul_dual_pane_w(void)
{
#ifdef UL_VIEW_H
    return (cv_w > 0u) ? (int32_t)cv_w : (ul_is_hd() ? (int32_t)ul_half_w() : 240);
#else
    return 240;
#endif
}

static void ul_dual_ui_graph(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK;
    const ul_dual_trk_t *cfg = &ul_dual_cfg[ti];
    const track_t *t = &trk[ti];
    uint16_t tc = T_TRK(ti), bc = cfg->eng ? T_ACCENT : T_DIM;
    int32_t W = ul_dual_pane_w();
    int32_t h = (int32_t)(cv_h ? cv_h : graph_h());
    int32_t hd = (W >= 340);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 8;
    int32_t inner_w = W - 2 * pad;
    int32_t tall = (h >= 150);
    char buf[24];
    (void)c;

    if (g == GR_DUAL_A) {
        const char *enm = ENGINES[t->eng_req % NENGINES]->name;
        int32_t hdr_h = hd_f ? 22 : 15;
        int32_t side_w = hd ? 132 : 78;
        int32_t rx_b = pad + inner_w - side_w;
        int32_t mid_w = inner_w - 2 * side_w;
        int32_t wy = hdr_h + 6;
        int32_t box_h = tall ? (hd ? 94 : 52) : (h - wy - 30);
        int32_t ty_hdr = 3 + (hdr_h - (hd_f ? 16 : 10)) / 2;
        if (box_h < 34) box_h = 34;

        /* Top bar: engine badges + status label */
        cv_rrect(pad, 3, side_w, hdr_h, 3, T_BG, T_SURF);
        cv_frame(pad, 3, side_w, hdr_h, T_THEME);
        cv_text_in(pad, ty_hdr, side_w, &AF_S, enm, T_THEME, T_BG);

        cv_text_in(pad + side_w, ty_hdr, mid_w, &AF_S, cfg->eng ? "DUAL" : "SOLO A",
                   cfg->eng ? T_ACCENT : T_DIM, T_SURF);

        {
            uint16_t bbg = cfg->eng ? T_THEME : T_RAISE;
            uint16_t bfg = cfg->eng ? T_INK : T_TEXT;
            cv_rrect(rx_b, 3, side_w, hdr_h, 3, bbg, T_SURF);
            cv_text_in(rx_b, ty_hdr, side_w, &AF_S, DUAL_ENG_NAMES[cfg->eng % DU_ENG_N],
                       bfg, bbg);
        }

        /* Dual live waveform scopes */
        dual_draw_wave(pad, wy, side_w, box_h, DU_SAWS, 36u, T_THEME, T_BG);
        cv_frame(pad, wy, side_w, box_h, T_THEME);
        dual_draw_wave(rx_b, wy, side_w, box_h, cfg->eng, cfg->shape, bc, T_BG);
        cv_frame(rx_b, wy, side_w, box_h, bc);

        /* Center topology router between ENG A and ENG B */
        {
            int32_t my = wy + box_h / 2;
            int32_t r_w = hd ? 86 : 46;
            int32_t r_h = hd_f ? 44 : 32;
            int32_t r_x = pad + side_w + (mid_w - r_w) / 2;
            const char *sym = cfg->topo == DTOPO_LAYER ? "A + B" : cfg->topo == DTOPO_FLTFM ? "B->FLT"
                            : cfg->topo == DTOPO_XFM ? "B<>PM" : cfg->topo == DTOPO_WARPS ? "WARP X" : "VEL/KY";
            cv_line_t(pad + side_w + 1, my, r_x, my, T_THEME, 2);
            cv_line_t(r_x + r_w, my, rx_b - 1, my, bc, 2);
            cv_rrect(r_x, my - r_h / 2, r_w, r_h, 4, T_BG, T_SURF);
            cv_frame(r_x, my - r_h / 2, r_w, r_h, bc);
            cv_text_in(r_x, my - r_h / 2 + 3, r_w, &AF_S, DUAL_TOPO_NAMES[cfg->topo % DTOPO_N],
                       cfg->eng ? T_ACCENT : T_MID, T_BG);
            cv_text_in(r_x, my + (hd_f ? 2 : 1), r_w, &AF_S, sym, T_MID, T_BG);
        }

        if (tall) {
            /* Filter A & Filter/Shape B status strips under each oscillator box */
            int32_t fy = wy + box_h + 5;
            int32_t fh = hd_f ? 24 : 16;
            int32_t fy_t = fy + (fh - (hd_f ? 16 : 10)) / 2;
            int32_t cut_a = clamp(duell_f1_cut_get(t), 0, 127);
            int32_t f_lbl_w = hd_f ? 52 : 38;
            int32_t f_bar_w = side_w - f_lbl_w - 6;
            int32_t my = fy + fh + 6;
            int32_t foot_h = hd_f ? 26 : 19;
            int32_t bot_blk_h = hd_f ? 54 : 38;
            int32_t mh = hd ? (h - my - bot_blk_h - foot_h - 8) : 82;
            int32_t ly, gy;

            if (mh < 64) mh = 64;
            cv_rrect(pad, fy, side_w, fh, 3, T_BG, T_SURF);
            cv_text_on(pad + 4, fy_t, &AF_S, "FLT A", T_MID, T_BG);
            cv_rrect(pad + f_lbl_w, fy + (fh - 6) / 2, f_bar_w, 6, 2, T_RAISE, T_BG);
            cv_rrect(pad + f_lbl_w, fy + (fh - 6) / 2, clamp(cut_a * f_bar_w / 127, 2, f_bar_w), 6, 2, T_THEME, T_RAISE);

            cv_rrect(rx_b, fy, side_w, fh, 3, T_BG, T_SURF);
            cv_text_on(rx_b + 4, fy_t, &AF_S, "FLT B", T_MID, T_BG);
            cv_rrect(rx_b + f_lbl_w, fy + (fh - 6) / 2, f_bar_w, 6, 2, T_RAISE, T_BG);
            cv_rrect(rx_b + f_lbl_w, fy + (fh - 6) / 2, clamp((int32_t)cfg->shape * f_bar_w / 100, 2, f_bar_w), 6, 2, bc, T_RAISE);

            /* Middle Harmonic Mix & Routing Schematic */
            cv_rrect(pad, my, inner_w, mh, 4, T_BG, T_SURF);
            cv_frame(pad, my, inner_w, mh, T_LINE);
            cv_text_on(pad + 6, my + (hd_f ? 4 : 2), &AF_S, "HARMONIC MIX", T_MID, T_BG);
            str_cpy(buf, "ST:", sizeof buf);
            duell_fmt_signed(buf + 3, cfg->coarse);
            cv_text_r(pad + inner_w - 6, my + (hd_f ? 4 : 2), &AF_S, buf, cfg->coarse ? T_ACCENT : T_TEXT, T_BG);

            {
                int32_t k, sb = my + mh - (hd_f ? 24 : 18);
                int32_t sh_max = mh - (hd_f ? 50 : 36);
                int32_t w_b = cfg->eng ? (int32_t)cfg->mix : 0;
                int32_t w_a = 100 - w_b / 2;
                int32_t bstep = (inner_w - 16) / 8;
                int32_t bw = bstep > 8 ? (bstep - (hd ? 10 : 8)) : 14;
                int32_t bx0 = pad + (inner_w - (8 * bstep - (hd ? 10 : 8))) / 2;
                if (sh_max < 14) sh_max = 14;
                for (k = 0; k < 8; k++) {
                    int32_t bx = bx0 + k * bstep;
                    int32_t ha = (100 / (k + 1)) * w_a / 100;
                    int32_t hb = 0;
                    if (cfg->eng) {
                        int32_t mod_boost = (int32_t)cfg->xmod * (k + 1) / 14;
                        if (cfg->eng == DU_VA) hb = (90 - (int32_t)cfg->shape / 2) / (k + 1);
                        else if (cfg->eng == DU_FM2 || cfg->topo == DTOPO_XFM) hb = 24 + ((k * 17 + (int32_t)cfg->shape + mod_boost) % 68);
                        else if (cfg->eng == DU_PRISM || cfg->topo == DTOPO_WARPS) hb = 30 + ((k * 29 + (int32_t)cfg->xmod) % 65);
                        else hb = 80 / (k + 1) + (int32_t)cfg->shape / 4;
                        hb = hb * w_b / 100;
                    }
                    int32_t tot = clamp((ha + hb) * sh_max / 115, 2, sh_max);
                    int32_t b_part = clamp(hb * sh_max / 115, 0, tot);
                    cv_rrect(bx, sb - tot, bw, tot, 2, T_THEME, T_BG);
                    if (b_part > 1) cv_rrect(bx, sb - b_part, bw, b_part, 2, T_ACCENT, T_THEME);
                }
                cv_line(pad + 6, sb, pad + inner_w - 6, sb, T_LINE);
            }

            str_cpy(buf, "XMOD:", sizeof buf);
            fmt_int(buf + 5, cfg->xmod);
            str_cpy(buf + str_len(buf), "%", sizeof buf - str_len(buf));
            cv_text_on(pad + 6, my + mh - (hd_f ? 21 : 15), &AF_S, buf, cfg->xmod ? T_ACCENT : T_MID, T_BG);
            str_cpy(buf, "ENV:", sizeof buf);
            duell_fmt_signed(buf + 4, cfg->env_amt);
            cv_text_r(pad + inner_w - 6, my + mh - (hd_f ? 21 : 15), &AF_S, buf, cfg->env_amt ? T_TEXT : T_DIM, T_BG);

            /* Bottom Live Layer Gain Bars + Crossfade Balance Gauge */
            ly = my + mh + (hd ? 8 : 4);
            {
                int32_t ga = cfg->eng ? clamp((100 - (int32_t)cfg->mix / 2) * 84 / 100, 2, 84) : 84;
                int32_t gb = cfg->eng ? clamp((int32_t)ul_dual_telem[ti] * 84 / 32767, (int32_t)cfg->mix * 84 / 100, 84) : 0;
                int32_t half_w = (inner_w - 10) / 2;
                int32_t g_lbl = hd_f ? 62 : 44;
                int32_t g_bw = half_w - g_lbl - 4;
                int32_t rx_g = pad + half_w + 10;
                cv_text_on(pad, ly, &AF_S, "GAIN A", T_THEME, T_SURF);
                cv_rrect(pad + g_lbl, ly + (hd_f ? 6 : 4), g_bw, hd_f ? 8 : 6, 2, T_RAISE, T_SURF);
                cv_rrect(pad + g_lbl, ly + (hd_f ? 6 : 4), clamp(ga * g_bw / 84, 2, g_bw), hd_f ? 8 : 6, 2, T_THEME, T_RAISE);

                cv_text_on(rx_g, ly, &AF_S, "GAIN B", bc, T_SURF);
                cv_rrect(rx_g + g_lbl, ly + (hd_f ? 6 : 4), g_bw, hd_f ? 8 : 6, 2, T_RAISE, T_SURF);
                if (gb > 0) cv_rrect(rx_g + g_lbl, ly + (hd_f ? 6 : 4), clamp(gb * g_bw / 84, 2, g_bw), hd_f ? 8 : 6, 2, bc, T_RAISE);
            }

            gy = ly + (hd_f ? 25 : 19);
            {
                int32_t cx_x = pad + (hd_f ? 18 : 14);
                int32_t cx_w = inner_w - 2 * (hd_f ? 18 : 14);
                cv_text_on(pad, gy, &AF_S, "A", T_THEME, T_SURF);
                cv_text_r(W - pad, gy, &AF_S, "B", bc, T_SURF);
                cv_rrect(cx_x, gy + 2, cx_w, hd_f ? 12 : 10, 3, T_BG, T_SURF);
                cv_frame(cx_x, gy + 2, cx_w, hd_f ? 12 : 10, T_LINE);
                if (cfg->eng) {
                    int32_t split_x = cx_x + 2 + (int32_t)cfg->mix * (cx_w - 6) / 100;
                    if (split_x > cx_x + 4) cv_rrect(cx_x + 2, gy + 4, split_x - (cx_x + 2), hd_f ? 8 : 6, 2, ux_mix(T_BG, T_THEME, 65), T_BG);
                    if (cx_x + cx_w - 2 - split_x > 2) cv_rrect(split_x, gy + 4, cx_x + cx_w - 2 - split_x, hd_f ? 8 : 6, 2, ux_mix(T_BG, bc, 75), T_BG);
                    cv_rect(split_x - 1, gy + 1, 3, hd_f ? 14 : 12, T_TEXT);
                }
            }
            str_cpy(buf, "MIX:", sizeof buf);
            fmt_int(buf + 4, cfg->mix);
            str_cpy(buf + str_len(buf), "%", sizeof buf - str_len(buf));
            cv_text_in(pad, h - (hd_f ? 22 : 17), inner_w, &AF_S, buf, T_MID, T_SURF);
        } else {
            int32_t gy = h - (hd_f ? 24 : 22);
            int32_t cx_x = pad + (hd_f ? 18 : 14);
            int32_t cx_w = inner_w - 2 * (hd_f ? 18 : 14);
            cv_text_on(pad, gy, &AF_S, "A", T_THEME, T_SURF);
            cv_text_r(W - pad, gy, &AF_S, "B", bc, T_SURF);
            cv_rrect(cx_x, gy + 1, cx_w, 10, 3, T_BG, T_SURF);
            cv_frame(cx_x, gy + 1, cx_w, 10, T_LINE);
            if (cfg->eng) {
                int32_t split_x = cx_x + 2 + (int32_t)cfg->mix * (cx_w - 6) / 100;
                if (split_x > cx_x + 4) cv_rrect(cx_x + 2, gy + 3, split_x - (cx_x + 2), 6, 2, ux_mix(T_BG, T_THEME, 65), T_BG);
                if (cx_x + cx_w - 2 - split_x > 2) cv_rrect(split_x, gy + 3, cx_x + cx_w - 2 - split_x, 6, 2, ux_mix(T_BG, bc, 75), T_BG);
                cv_rect(split_x - 1, gy, 3, 12, T_TEXT);
            }
        }
        return;
    }

    if (g == GR_DUAL_B) {
        int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
        int32_t top_y = hdr_div + 4;
        int32_t bh = tall ? (hd ? 172 : 104) : (h - top_y - 16);
        int32_t gap = hd ? 10 : 8;
        int32_t cw0 = (inner_w - 2 * gap) * 30 / 100;
        int32_t cw1 = (inner_w - 2 * gap) * 36 / 100;
        int32_t cw2 = inner_w - 2 * gap - cw0 - cw1;
        int32_t x0 = pad, x1 = x0 + cw0 + gap, x2 = x1 + cw1 + gap;
        if (bh < 32) bh = 32;
#ifdef UL_VIEW_H
        cv_text_on(pad, hd ? 6 : 3, hd ? &AF_M : &AF_S, "ENG B TELEM & MOD", tc, T_SURF);
        cv_text_r(W - pad, hd ? 6 : 3, hd ? &AF_M : &AF_S, DUAL_ENG_NAMES[cfg->eng % DU_ENG_N], bc, T_SURF);
#else
        cv_text_on(pad, 3, &AF_S, "ENG B TELEM & MOD", tc, T_SURF);
        cv_text_r(W - pad, 3, &AF_S, DUAL_ENG_NAMES[cfg->eng % DU_ENG_N], bc, T_SURF);
#endif
        if (hd) cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

        /* 3 framed columns: Level | Pitch Offset | XMOD + ENV */
        cv_rrect(x0, top_y, cw0, bh, 3, T_BG, T_SURF);
        cv_frame(x0, top_y, cw0, bh, T_LINE);
        {
            int32_t top_pad = hd_f ? 24 : 16;
            int32_t bot_pad = hd_f ? 22 : 16;
            int32_t max_h = bh - top_pad - bot_pad;
            int32_t lvl = clamp((int32_t)ul_dual_telem[ti] * max_h / 32767, 0, max_h);
            if (max_h < 8) max_h = 8;
            cv_text_in(x0, top_y + 3, cw0, &AF_S, "OUT B", T_MID, T_BG);
            cv_rrect(x0 + 8, top_y + top_pad, cw0 - 16, max_h, 2, T_RAISE, T_BG);
            if (lvl > 1) cv_rrect(x0 + 8, top_y + top_pad + max_h - lvl, cw0 - 16, lvl, 2, bc, T_RAISE);
            fmt_int(buf, (int32_t)ul_dual_telem[ti] * 100 / 32767);
            str_cpy(buf + str_len(buf), "%", sizeof buf - str_len(buf));
            if (tall) cv_text_in(x0, top_y + bh - (hd_f ? 20 : 15), cw0, &AF_S, buf, T_TEXT, T_BG);
        }

        cv_rrect(x1, top_y, cw1, bh, 3, T_BG, T_SURF);
        cv_frame(x1, top_y, cw1, bh, T_LINE);
        cv_text_in(x1, top_y + 3, cw1, &AF_S, "PITCH", T_MID, T_BG);
        {
            int32_t mid_x = x1 + cw1 / 2, bar_y = top_y + bh / 2;
            int32_t half_s = cw1 / 2 - 8;
            int32_t px = ((int32_t)cfg->coarse * (half_s - 4)) / 24 + ((int32_t)cfg->fine * 6) / 50;
            px = clamp(px, -half_s, half_s);
            cv_line(x1 + 6, bar_y, x1 + cw1 - 6, bar_y, T_LINE);
            cv_rect(mid_x, bar_y - 8, 1, 16, T_DIM);
            if (px >= 0) cv_rrect(mid_x, bar_y - 4, px < 2 ? 2 : px, 8, 1, T_THEME, T_BG);
            else         cv_rrect(mid_x + px, bar_y - 4, (-px) < 2 ? 2 : -px, 8, 1, T_THEME, T_BG);
            if (tall) {
                duell_fmt_signed(buf, cfg->coarse);
                str_cpy(buf + str_len(buf), "st", sizeof buf - str_len(buf));
                cv_text_in(x1, top_y + bh - (hd_f ? 20 : 15), cw1, &AF_S, buf, T_TEXT, T_BG);
            }
        }

        cv_rrect(x2, top_y, cw2, bh, 3, T_BG, T_SURF);
        cv_frame(x2, top_y, cw2, bh, T_LINE);
        cv_text_in(x2, top_y + 3, cw2, &AF_S, "XMOD/EV", T_MID, T_BG);
        {
            int32_t top_pad = hd_f ? 24 : 16;
            int32_t bot_pad = hd_f ? 22 : 16;
            int32_t max_h = bh - top_pad - bot_pad;
            int32_t xm = clamp((int32_t)cfg->xmod * max_h / 100, 0, max_h);
            int32_t ev = clamp((abs((int32_t)cfg->env_amt)) * max_h / 100, 0, max_h);
            int32_t bw = (cw2 - 22) / 2;
            int32_t bx1 = x2 + 8, bx2 = x2 + cw2 - 8 - bw;
            if (max_h < 8) max_h = 8;
            cv_rrect(bx1, top_y + top_pad, bw, max_h, 2, T_RAISE, T_BG);
            cv_rrect(bx2, top_y + top_pad, bw, max_h, 2, T_RAISE, T_BG);
            if (xm > 1) cv_rrect(bx1, top_y + top_pad + max_h - xm, bw, xm, 2, tc, T_RAISE);
            if (ev > 1) cv_rrect(bx2, top_y + top_pad + max_h - ev, bw, ev, 2, T_THEME, T_RAISE);
            if (tall) {
                duell_fmt_signed(buf, cfg->env_amt);
                cv_text_in(x2, top_y + bh - (hd_f ? 20 : 15), cw2, &AF_S, buf, cfg->env_amt ? T_ACCENT : T_DIM, T_BG);
            }
        }

        if (tall) {
            /* Lower Panel: Env -> Engine B Modulation Contour & Topology Card */
            int32_t ey = top_y + bh + (hd ? 8 : 4);
            int32_t foot_h = hd_f ? 26 : 20;
            int32_t eh = h - ey - foot_h;
            int32_t mid_y = ey + eh / 2 + (hd_f ? 8 : 4), i, px = pad + 6, py = mid_y;
            float e_amt = (float)cfg->env_amt * 0.01f;
            cv_rrect(pad, ey, inner_w, eh, 4, T_BG, T_SURF);
            cv_frame(pad, ey, inner_w, eh, T_LINE);
            cv_text_on(pad + 6, ey + (hd_f ? 4 : 2), &AF_S, "ENV -> ENG B CONTOUR", T_MID, T_BG);
            cv_text_r(pad + inner_w - 6, ey + (hd_f ? 4 : 2), &AF_S, DUAL_TOPO_NAMES[cfg->topo % DTOPO_N], bc, T_BG);
            cv_line(pad + 6, mid_y, pad + inner_w - 6, mid_y, T_LINE);
            for (i = 0; i <= 52; i++) {
                float u = (float)i / 52.0f;
                float env = u < 0.15f ? (u / 0.15f) : fm_exp2f(-3.4f * (u - 0.15f));
                int32_t xx = pad + 6 + i * (inner_w - 12) / 52;
                int32_t yy = clamp(mid_y - (int32_t)(env * e_amt * (float)(eh / 2 - (hd_f ? 20 : 14))),
                                   ey + (hd_f ? 24 : 17), ey + eh - 4);
                if (i > 0) cv_line_t(px, py, xx, yy, cfg->env_amt ? T_ACCENT : T_DIM, 2);
                px = xx; py = yy;
            }
            cv_text_on(pad, h - (hd_f ? 22 : 17), &AF_S, (cfg->flags & DU_F_NOKEY) ? "KEY:FIXED" : "KEY:TRACK", T_MID, T_SURF);
            str_cpy(buf, "MIX:", sizeof buf); fmt_int(buf + 4, cfg->mix);
            str_cpy(buf + str_len(buf), "%", sizeof buf - str_len(buf));
            cv_text_r(W - pad, h - (hd_f ? 22 : 17), &AF_S, buf, T_TEXT, T_SURF);
        }
    }
}

#endif /* UNLEASHED_UL_DUAL_UI_C */
