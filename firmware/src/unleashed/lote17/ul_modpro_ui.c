/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote 17 (Carril 3A) ModPro UI Pages (480x360):
 *   - GR_KOMPLEX ("KOMPLEX"): 2 Komplex Morph LFOs (LFO 3/4) + Flavour Macro visualizer
 *   - GR_NLOCK   ("NOTE LOCK"): 2-Octave Interactive Piano Keyboard + Per-Note Offset Inspector */
#ifndef UNLEASHED_UL_MODPRO_UI_C
#define UNLEASHED_UL_MODPRO_UI_C

#ifndef UL_MODPRO_PAGES_IN_PARAMS
enum ul_modpro_graph_id {
    GR_KOMPLEX = GR_TS_PERF + 1,
    GR_NLOCK
};
#endif

static const char *const KMPX_SHP_NAMES[KMPX_SHP_N] = {
    "SIN", "TRI", "SAW", "SQR", "EXP", "STP", "CHA", "FLD"
};

static const uint8_t NLOCK_W_OFF[7] = {0, 2, 4, 5, 7, 9, 11};
static const int8_t  NLOCK_B_WPOS[5] = {0, 1, 3, 4, 5}; /* black keys after C, D, F, G, A */
static const uint8_t NLOCK_B_OFF[5]  = {1, 3, 6, 8, 10};

static void mp_fmt_signed(char *out, int32_t v)
{
    if (v > 0) {
        char t[8];
        fmt_int(t, v);
        out[0] = '+';
        str_cpy(out + 1, t, 6);
    } else {
        fmt_int(out, v);
    }
}

static int ul_modpro_ui_page(uint32_t g)
{
    return g == GR_KOMPLEX || g == GR_NLOCK;
}

static int ul_modpro_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    ul_modpro_ensure_defaults();
    *lb = "";
    *unit = "";
    *ratio = -1;
    val[0] = 0;
    c &= 3u;

    if (g == GR_KOMPLEX) {
        uint32_t li = ul_kmpx_ui_sel[ti] % UL_KMPX_N;
        const ul_kmpx_cfg_t *km = &ul_kmpx_cfg[ti][li];
        if (ul_kmpx_ui_mode[ti] == 0u) {
            if (c == 0u) {
                *lb = li ? "L4 MRP" : "L3 MRP";
                fmt_int(val, km->morph);
                *unit = "%";
                *ratio = (int32_t)km->morph * 10;
                return 1;
            }
            if (c == 1u) {
                *lb = "ENTRPY";
                fmt_int(val, km->entropy);
                *unit = "%";
                *ratio = (int32_t)km->entropy * 10;
                return km->entropy > 0u;
            }
            if (c == 2u) {
                if (km->sync) {
                    *lb = "SYNC";
                    str_cpy(val, N_LSYNC[km->sync % NELEM(N_LSYNC)], 7);
                    *ratio = (int32_t)km->sync * 100;
                } else {
                    *lb = "RATE";
                    fmt_int(val, km->rate);
                    *ratio = (int32_t)km->rate * 1000 / 127;
                }
                return 1;
            }
            *lb = "FLAVUR";
            fmt_int(val, ul_flav_cfg[ti]);
            *unit = "%";
            *ratio = (int32_t)ul_flav_cfg[ti] * 10;
            return ul_flav_cfg[ti] > 0u;
        } else {
            if (c == 0u) {
                *lb = "KMPX";
                str_cpy(val, li ? "LFO 4" : "LFO 3", 7);
                *ratio = li ? 1000 : 0;
                return 1;
            }
            if (c == 1u) {
                *lb = "SHP A";
                str_cpy(val, KMPX_SHP_NAMES[km->shape_a % KMPX_SHP_N], 7);
                *ratio = (int32_t)(km->shape_a % KMPX_SHP_N) * 1000 / (KMPX_SHP_N - 1u);
                return 1;
            }
            if (c == 2u) {
                *lb = "SHP B";
                str_cpy(val, KMPX_SHP_NAMES[km->shape_b % KMPX_SHP_N], 7);
                *ratio = (int32_t)(km->shape_b % KMPX_SHP_N) * 1000 / (KMPX_SHP_N - 1u);
                return 1;
            }
            *lb = "SYNC";
            str_cpy(val, N_LSYNC[km->sync % NELEM(N_LSYNC)], 7);
            *ratio = (int32_t)(km->sync % NELEM(N_LSYNC)) * 1000 / (NELEM(N_LSYNC) - 1u);
            return km->sync > 0u;
        }
    }

    if (g == GR_NLOCK) {
        uint8_t nt = ul_nlock_ui_note[ti] & 127u;
        int8_t lut = ul_nlock_lut[ti][nt];
        const ul_nlock_rule_t *r = (lut > 0) ? &ul_nlock[ti][(uint32_t)(lut - 1)] : 0;
        int on = (r && r->active);

        if (c == 0u) {
            *lb = "NOTE";
            note_name(val, nt);
            *ratio = (int32_t)nt * 1000 / 127;
            return on;
        }
        if (ul_nlock_ui_page[ti] == 0u) {
            if (c == 1u) {
                int32_t v = r ? r->cut_off : 0;
                *lb = "CUT";
                mp_fmt_signed(val, v);
                *ratio = (v + 64) * 1000 / 127;
                return on && v != 0;
            }
            if (c == 2u) {
                int32_t v = r ? r->env_off : 0;
                *lb = "ENV";
                mp_fmt_signed(val, v);
                *ratio = (v + 64) * 1000 / 127;
                return on && v != 0;
            }
            {
                int32_t v = r ? r->tune_st : 0;
                *lb = "TUNE";
                mp_fmt_signed(val, v);
                *unit = "st";
                *ratio = (v + 24) * 1000 / 48;
                return on && v != 0;
            }
        } else {
            if (c == 1u) {
                int32_t v = r ? r->res_off : 0;
                *lb = "RES";
                mp_fmt_signed(val, v);
                *ratio = (v + 64) * 1000 / 127;
                return on && v != 0;
            }
            if (c == 2u) {
                int32_t v = r ? r->pan_off : 0;
                *lb = "PAN";
                mp_fmt_signed(val, v);
                *ratio = (v + 64) * 1000 / 127;
                return on && v != 0;
            }
            *lb = "LOCK";
            str_cpy(val, on ? "ON" : "OFF", 7);
            *ratio = on ? 1000 : 0;
            return on;
        }
    }
    return 0;
}

static void ul_modpro_nlock_edit_field(uint32_t ti, uint8_t nt, uint32_t field, int32_t delta)
{
    int8_t lut = ul_nlock_lut[ti][nt];
    const ul_nlock_rule_t *cur = (lut > 0) ? &ul_nlock[ti][(uint32_t)(lut - 1)] : 0;
    int8_t cut = cur ? cur->cut_off : 0;
    int8_t res = cur ? cur->res_off : 0;
    int8_t env = cur ? cur->env_off : 0;
    int8_t pan = cur ? cur->pan_off : 0;
    int8_t tun = cur ? cur->tune_st : 0;

    if (field == 0u)      cut = (int8_t)clamp((int32_t)cut + delta, -64, 63);
    else if (field == 1u) res = (int8_t)clamp((int32_t)res + delta, -64, 63);
    else if (field == 2u) env = (int8_t)clamp((int32_t)env + delta, -64, 63);
    else if (field == 3u) pan = (int8_t)clamp((int32_t)pan + delta, -64, 63);
    else if (field == 4u) tun = (int8_t)clamp((int32_t)tun + delta, -24, 24);

    if (ul_nlock_set(ti, nt, cut, res, env, pan, tun) < 0)
        ui_message("NOTE LOCK FULL (24)");
}

static void ul_modpro_ui_knob(uint32_t g, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    int32_t step = s > 0 ? 1 : -1;
    if (!s) return;
    ul_modpro_ensure_defaults();
    c &= 3u;

    if (g == GR_KOMPLEX) {
        uint32_t li = ul_kmpx_ui_sel[ti] % UL_KMPX_N;
        ul_kmpx_cfg_t *km = &ul_kmpx_cfg[ti][li];
        if (ul_kmpx_ui_mode[ti] == 0u) {
            if (c == 0u)      km->morph   = (uint8_t)clamp((int32_t)km->morph + s * 4, 0, 100);
            else if (c == 1u) km->entropy = (uint8_t)clamp((int32_t)km->entropy + s * 4, 0, 100);
            else if (c == 2u) {
                if (km->sync) km->sync = (uint8_t)clamp((int32_t)km->sync + step, 0, (int32_t)NELEM(N_LSYNC) - 1);
                else          km->rate = (uint8_t)clamp((int32_t)km->rate + s * 3, 0, 127);
            } else {
                ul_flav_cfg[ti] = (uint8_t)clamp((int32_t)ul_flav_cfg[ti] + s * 4, 0, 100);
            }
        } else {
            if (c == 0u)      ul_kmpx_ui_sel[ti] = (uint8_t)(s > 0 ? 1u : 0u);
            else if (c == 1u) km->shape_a = (uint8_t)((km->shape_a + KMPX_SHP_N + step) % KMPX_SHP_N);
            else if (c == 2u) km->shape_b = (uint8_t)((km->shape_b + KMPX_SHP_N + step) % KMPX_SHP_N);
            else              km->sync    = (uint8_t)clamp((int32_t)km->sync + step, 0, (int32_t)NELEM(N_LSYNC) - 1);
        }
        ui.force = 1;
        return;
    }

    if (g == GR_NLOCK) {
        uint8_t nt = ul_nlock_ui_note[ti] & 127u;
        if (c == 0u) {
            nt = (uint8_t)clamp((int32_t)nt + step, 0, 127);
            ul_nlock_ui_note[ti] = nt;
            if (nt < ul_nlock_ui_oct[ti])
                ul_nlock_ui_oct[ti] = (uint8_t)((nt / 12u) * 12u);
            else if (nt >= ul_nlock_ui_oct[ti] + 24u)
                ul_nlock_ui_oct[ti] = (uint8_t)clamp(((int32_t)(nt / 12u) - 1) * 12, 0, 96);
        } else if (ul_nlock_ui_page[ti] == 0u) {
            if (c == 1u)      ul_modpro_nlock_edit_field(ti, nt, 0u, s * 2);
            else if (c == 2u) ul_modpro_nlock_edit_field(ti, nt, 2u, s * 2);
            else              ul_modpro_nlock_edit_field(ti, nt, 4u, step);
        } else {
            if (c == 1u)      ul_modpro_nlock_edit_field(ti, nt, 1u, s * 2);
            else if (c == 2u) ul_modpro_nlock_edit_field(ti, nt, 3u, s * 2);
            else {
                if (s > 0) ul_modpro_nlock_edit_field(ti, nt, 0u, 0);
                else       ul_nlock_clear_note(ti, nt);
            }
        }
        ui.force = 1;
    }
}

static void ul_kmpx_draw_wave(int32_t x, int32_t y, int32_t w, int32_t h, const ul_kmpx_cfg_t *km,
                              int32_t mrp_off, int32_t ent_off, uint32_t seed, uint16_t col, int draw_ghosts)
{
    uint32_t i;
    int32_t px0 = x + 6, pw = w - 12, cy = y + h / 2, amp = h / 2 - 6;
    int32_t pxa = px0, pya = cy, pxb = px0, pyb = cy, pxm = px0, pym = cy;
    uint32_t steps = 44u;
    cv_line(px0, cy, px0 + pw, cy, T_RAISE);
    for (i = 0u; i <= steps; i++) {
        uint32_t ph = ((uint32_t)km->phase << 25) + (uint32_t)(((uint64_t)i << 32) / steps);
        int32_t sx = px0 + (int32_t)(i * (uint32_t)pw / steps);
        if (draw_ghosts) {
            int32_t ya = clamp(cy - (ul_kmpx_eval_shape(km->shape_a, ph, seed) * amp) / 32767, y + 3, y + h - 3);
            int32_t yb = clamp(cy - (ul_kmpx_eval_shape(km->shape_b, ph, seed ^ 0xA5A5u) * amp) / 32767, y + 3, y + h - 3);
            if (i > 0u) {
                cv_line(pxa, pya, sx, ya, T_DIM);
                cv_line(pxb, pyb, sx, yb, T_MID);
            }
            pxa = sx; pya = ya;
            pxb = sx; pyb = yb;
        }
        {
            int32_t vm = ul_kmpx_eval_preview(km, ph, mrp_off, ent_off, seed);
            int32_t ym = clamp(cy - (vm * amp) / 32767, y + 3, y + h - 3);
            if (i > 0u)
                cv_line_t(pxm, pym, sx, ym, col, 2);
            pxm = sx; pym = ym;
        }
    }
}

static int32_t ul_modpro_pane_w(void)
{
#ifdef UL_VIEW_H
    return (cv_w > 0u) ? (int32_t)cv_w : (ul_is_hd() ? (int32_t)ul_half_w() : 240);
#else
    return 240;
#endif
}

static void ul_modpro_ui_graph(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    uint16_t tc = T_TRK(ti);
    int32_t W = ul_modpro_pane_w();
    int32_t h = (int32_t)(cv_h ? cv_h : graph_h());
    int32_t hd = (W >= 340);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10;
    int32_t inner_w = W - 2 * pad;
    char b[36], num[8];
    (void)c;
    ul_modpro_ensure_defaults();
    cv_oy = 0;

    if (g == GR_KOMPLEX) {
        uint32_t li = ul_kmpx_ui_sel[ti] % UL_KMPX_N;
        const ul_kmpx_cfg_t *km = &ul_kmpx_cfg[ti][li];
        int32_t pill_h = hd_f ? 24 : 18;
        int32_t pw_lfo = hd ? 96 : 62;
        int32_t pstep_lfo = pw_lfo + (hd ? 8 : 4);
        int32_t pw_mode = inner_w - 2 * pstep_lfo;
        int32_t pill_ty = 6 + (pill_h - (hd_f ? 16 : 10)) / 2;
        int32_t box_y = 6 + pill_h + 6;
        int32_t bot_res = hd_f ? 104 : 75;
        int32_t curve_h = (h >= 210) ? (h - box_y - bot_res) : clamp(h - box_y - 10, 56, 124);
        int32_t top_txt_h = hd_f ? 24 : 18;

        /* Top selector pills: LFO 3 | LFO 4 | Mode */
        for (i = 0u; i < UL_KMPX_N; i++) {
            int act = (i == li);
            int32_t px = pad + (int32_t)i * pstep_lfo;
            cv_rrect(px, 6, pw_lfo, pill_h, 3, act ? T_ACCENT : T_BG, T_SURF);
            cv_text_in(px, pill_ty, pw_lfo, &AF_S, i == 0u ? "LFO 3" : "LFO 4", act ? T_INK : T_MID, act ? T_ACCENT : T_BG);
        }
        cv_rrect(pad + 2 * pstep_lfo, 6, pw_mode, pill_h, 3, T_RAISE, T_SURF);
        cv_text_in(pad + 2 * pstep_lfo, pill_ty, pw_mode, &AF_S, ul_kmpx_ui_mode[ti] ? "MODE:SHP" : "MODE:MAIN", T_TEXT, T_RAISE);

        /* Morph Curve Visualizer Box */
        cv_rrect(pad, box_y, inner_w, curve_h, 4, T_BG, T_SURF);
        str_cpy(b, "A:", sizeof b);
        str_cpy(b + 2, KMPX_SHP_NAMES[km->shape_a % KMPX_SHP_N], sizeof b - 2);
        cv_text_on(pad + 6, box_y + 4, &AF_S, b, T_MID, T_BG);

        str_cpy(b, "M:", sizeof b);
        fmt_int(num, km->morph);
        str_cpy(b + 2, num, sizeof b - 2);
        str_cpy(b + str_len(b), "% E:", sizeof b - str_len(b));
        fmt_int(num, km->entropy);
        str_cpy(b + str_len(b), num, sizeof b - str_len(b));
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_in(pad + (hd ? 84 : 54), box_y + 4, inner_w - (hd ? 168 : 108), &AF_S, b, T_TEXT, T_BG);

        str_cpy(b, "B:", sizeof b);
        str_cpy(b + 2, KMPX_SHP_NAMES[km->shape_b % KMPX_SHP_N], sizeof b - 2);
        cv_text_r(pad + inner_w - 6, box_y + 4, &AF_S, b, T_THEME, T_BG);

        ul_kmpx_draw_wave(pad, box_y + top_txt_h, inner_w, curve_h - top_txt_h - 2,
                          km, ul_kmpx_mrp_off[ti], ul_kmpx_ent_off[ti],
                          ul_kmpx_rt[ti][li].rng, tc, 1);

        if (h >= 210) {
            int32_t py = box_y + curve_h + 6;
            int32_t bw = (inner_w - 10) / 3;
            int32_t bstep = bw + 5;
            int32_t bh = hd_f ? 26 : 22;
            int32_t bty = py + (bh - (hd_f ? 16 : 10)) / 2;
            /* Clickable Shape A / Shape B / Sync buttons */
            cv_rrect(pad, py, bw, bh, 3, T_BG, T_SURF);
            str_cpy(b, "A:", sizeof b);
            str_cpy(b + 2, KMPX_SHP_NAMES[km->shape_a % KMPX_SHP_N], sizeof b - 2);
            cv_text_in(pad, bty, bw, &AF_S, b, T_TEXT, T_BG);

            cv_rrect(pad + bstep, py, bw, bh, 3, T_BG, T_SURF);
            str_cpy(b, "B:", sizeof b);
            str_cpy(b + 2, KMPX_SHP_NAMES[km->shape_b % KMPX_SHP_N], sizeof b - 2);
            cv_text_in(pad + bstep, bty, bw, &AF_S, b, T_THEME, T_BG);

            cv_rrect(pad + 2 * bstep, py, inner_w - 2 * bstep, bh, 3, T_BG, T_SURF);
            str_cpy(b, "S:", sizeof b);
            str_cpy(b + 2, N_LSYNC[km->sync % NELEM(N_LSYNC)], sizeof b - 2);
            cv_text_in(pad + 2 * bstep, bty, inner_w - 2 * bstep, &AF_S, b, km->sync ? T_ACCENT : T_MID, T_BG);

            /* Dual live LFO3 / LFO4 output meters */
            py += bh + 6;
            {
                int32_t mh = hd_f ? 24 : 18;
                int32_t half_m = (inner_w - 12) / 2;
                cv_rrect(pad, py, inner_w, mh, 3, T_BG, T_SURF);
                for (i = 0u; i < UL_KMPX_N; i++) {
                    int32_t mx = pad + 6 + (int32_t)i * (half_m + 6);
                    int32_t ov = ul_kmpx_out[ti][i];
                    int32_t cx = mx + half_m / 2 + 4;
                    int32_t span = half_m / 2 - 12;
                    int32_t px = cx + (ov * span) / 32767;
                    int32_t lx = px < cx ? px : cx;
                    int32_t lw = px < cx ? (cx - px) : (px - cx);
                    if (lw < 2) lw = 2;
                    cv_text_on(mx, py + (mh - (hd_f ? 16 : 10)) / 2, &AF_S, i == 0u ? "3" : "4", i == li ? T_ACCENT : T_MID, T_BG);
                    cv_rect(cx, py + 3, 1, mh - 6, T_RAISE);
                    cv_rrect(lx, py + (mh - 8) / 2, lw, 8, 1, i == 0u ? tc : T_THEME, T_BG);
                }

                /* Flavour Macro Warmth Bar */
                py += mh + 6;
                if (py + (hd_f ? 24 : 18) <= h - 2) {
                    int32_t fh = hd_f ? 26 : 20;
                    int32_t bar_x = pad + (hd_f ? 62 : 46);
                    int32_t bar_w = inner_w - (hd_f ? 116 : 80);
                    int32_t fw = (int32_t)ul_flav_eff(ti) * bar_w / 100;
                    cv_rrect(pad, py, inner_w, fh, 3, T_BG, T_SURF);
                    cv_text_on(pad + 6, py + (fh - (hd_f ? 16 : 10)) / 2, &AF_S, "FLAV", ul_flav_cfg[ti] ? T_ACCENT : T_MID, T_BG);
                    cv_rrect(bar_x, py + (fh - 8) / 2, bar_w, 8, 2, T_RAISE, T_BG);
                    if (fw > 0)
                        cv_rrect(bar_x, py + (fh - 8) / 2, clamp(fw, 3, bar_w), 8, 2, T_ACCENT, T_RAISE);
                    fmt_int(b, ul_flav_cfg[ti]);
                    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
                    cv_text_r(pad + inner_w - 6, py + (fh - (hd_f ? 16 : 10)) / 2, &AF_S, b, ul_flav_cfg[ti] ? T_TEXT : T_DIM, T_BG);
                }
            }
        }
        return;
    }

    if (g == GR_NLOCK) {
        uint8_t sel_nt = ul_nlock_ui_note[ti] & 127u;
        uint8_t base   = (uint8_t)clamp((int32_t)ul_nlock_ui_oct[ti], 0, 96);
        int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 20);
        int32_t ky0    = hdr_div + 4;
        int32_t kh     = (h >= 210) ? (hd ? 172 : 104) : clamp(h - ky0 - 18, 56, 104);
        int32_t bh     = (kh * 58) / 100;
        int32_t wstep  = inner_w / 14;
        int32_t ww     = wstep - 2;
        int32_t kx0    = pad + (inner_w - (14 * wstep - 2)) / 2;
        int32_t bkw    = (ww * 68) / 100;
        int32_t oct_x0 = pad + (hd ? 130 : 84);
        int32_t oct_w  = hd ? 34 : 28;
        int32_t oct_h  = hd_f ? 22 : 17;
        char n_lo[8], n_hi[8];

        if (bkw < 8) bkw = 8;
        cv_text_on(pad, hd ? 6 : 5, &AF_S, "NOTE LOCK", tc, T_SURF);
        cv_rrect(oct_x0, 4, oct_w, oct_h, 3, T_RAISE, T_SURF);
        cv_text_in(oct_x0, 4 + (oct_h - (hd_f ? 16 : 10)) / 2, oct_w, &AF_S, "<", T_TEXT, T_RAISE);
        cv_rrect(oct_x0 + oct_w + 4, 4, oct_w, oct_h, 3, T_RAISE, T_SURF);
        cv_text_in(oct_x0 + oct_w + 4, 4 + (oct_h - (hd_f ? 16 : 10)) / 2, oct_w, &AF_S, ">", T_TEXT, T_RAISE);
        fmt_int(b, ul_nlock_has[ti]);
        str_cpy(b + str_len(b), "/24", sizeof b - str_len(b));
        cv_text_r(W - pad, hd ? 6 : 5, &AF_S, b, ul_nlock_has[ti] ? T_ACCENT : T_MID, T_SURF);
        if (hd) cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

        /* 2-Octave Keyboard Map (14 white keys + 10 black keys) */
        for (i = 0u; i < 14u; i++) {
            uint8_t nt = (uint8_t)(base + (i / 7u) * 12u + NLOCK_W_OFF[i % 7u]);
            int locked = (nt < 128u && ul_nlock_lut[ti][nt] > 0);
            int sel    = (nt == sel_nt);
            int32_t kx = kx0 + (int32_t)i * wstep;
            uint16_t fill = sel ? T_ACCENT : (locked ? T_THEME : T_RAISE);
            cv_rrect(kx, ky0, ww, kh, 2, fill, T_SURF);
            if (locked)
                cv_rect(kx + ww / 2 - 2, ky0 + kh - 8, 4, 4, sel ? T_INK : T_ACCENT);
        }
        for (i = 0u; i < 10u; i++) {
            uint32_t oct = i / 5u, idx5 = i % 5u;
            uint8_t nt = (uint8_t)(base + oct * 12u + NLOCK_B_OFF[idx5]);
            int locked = (nt < 128u && ul_nlock_lut[ti][nt] > 0);
            int sel    = (nt == sel_nt);
            int32_t wpos = (int32_t)oct * 7 + NLOCK_B_WPOS[idx5];
            int32_t bx = kx0 + wpos * wstep + wstep - bkw / 2 - 1;
            uint16_t fill = sel ? T_ACCENT : (locked ? tc : T_BG);
            cv_rrect(bx, ky0, bkw, bh, 2, fill, T_SURF);
            if (!sel && !locked)
                cv_frame(bx, ky0, bkw, bh, T_DIM);
            if (locked)
                cv_rect(bx + bkw / 2 - 2, ky0 + bh - 7, 4, 4, sel ? T_INK : T_ACCENT);
        }

        if (h >= 210) {
            int8_t lut = ul_nlock_lut[ti][sel_nt];
            int on = (lut > 0);
            int32_t sy = ky0 + kh + 6;
            int32_t r1_h = hd_f ? 28 : 24;
            int32_t r2_h = hd_f ? 26 : 22;
            int32_t clr_w = hd ? 104 : 72;
            int32_t pg_w = inner_w - clr_w - 6;
            note_name(n_lo, base);
            note_name(n_hi, (uint32_t)clamp((int32_t)base + 23, 0, 127));
            note_name(num, sel_nt);

            cv_rrect(pad, sy, inner_w, r1_h, 3, T_BG, T_SURF);
            str_cpy(b, num, sizeof b);
            str_cpy(b + str_len(b), "  [", sizeof b - str_len(b));
            str_cpy(b + str_len(b), n_lo, sizeof b - str_len(b));
            str_cpy(b + str_len(b), "-", sizeof b - str_len(b));
            str_cpy(b + str_len(b), n_hi, sizeof b - str_len(b));
            str_cpy(b + str_len(b), "]", sizeof b - str_len(b));
            cv_text_on(pad + 6, sy + (r1_h - (hd_f ? 16 : 10)) / 2, &AF_S, b, T_TEXT, T_BG);
            cv_text_r(pad + inner_w - 6, sy + (r1_h - (hd_f ? 16 : 10)) / 2, &AF_S,
                      on ? "LOCKED" : "FREE", on ? T_ACCENT : T_DIM, T_BG);

            sy += r1_h + 5;
            cv_rrect(pad, sy, pg_w, r2_h, 3, T_RAISE, T_SURF);
            cv_text_in(pad, sy + (r2_h - (hd_f ? 16 : 10)) / 2, pg_w, &AF_S,
                       ul_nlock_ui_page[ti] ? "K2-4: RES/PAN/LCK" : "K2-4: CUT/ENV/TUN", T_TEXT, T_RAISE);
            cv_rrect(pad + pg_w + 6, sy, clr_w, r2_h, 3, T_BG, T_SURF);
            cv_text_in(pad + pg_w + 6, sy + (r2_h - (hd_f ? 16 : 10)) / 2, clr_w, &AF_S,
                       "CLR KEY", on ? T_WARN : T_DIM, T_BG);

            sy += r2_h + 5;
            if (sy + 20 <= h - 2) {
                static const char *const FL[5] = {"CUT", "RES", "ENV", "PAN", "TUN"};
                const ul_nlock_rule_t *r = on ? &ul_nlock[ti][(uint32_t)(lut - 1)] : 0;
                int32_t vals[5] = {
                    r ? r->cut_off : 0, r ? r->res_off : 0, r ? r->env_off : 0,
                    r ? r->pan_off : 0, r ? r->tune_st : 0
                };
                int32_t mxv[5] = {64, 64, 64, 64, 24};
                int32_t fstep = (inner_w - 12) / 5;
                int32_t max_bar = fstep / 2 - 4;
                cv_rrect(pad, sy, inner_w, h - 4 - sy, 3, T_BG, T_SURF);
                for (i = 0u; i < 5u; i++) {
                    int32_t bx = pad + 6 + (int32_t)i * fstep;
                    int32_t cx_b = bx + fstep / 2;
                    int32_t fillw = (vals[i] * max_bar) / mxv[i];
                    cv_text_in(bx, sy + 3, fstep - 2, &AF_S, FL[i], vals[i] ? T_TEXT : T_DIM, T_BG);
                    cv_rect(cx_b, sy + (hd_f ? 24 : 16), 1, hd_f ? 12 : 8, T_RAISE);
                    if (fillw > 0)      cv_rect(cx_b, sy + (hd_f ? 26 : 18), fillw, hd_f ? 8 : 4, tc);
                    else if (fillw < 0) cv_rect(cx_b + fillw, sy + (hd_f ? 26 : 18), -fillw, hd_f ? 8 : 4, T_ACCENT);
                }
            }
        }
    }
}

static void ul_modpro_ui_graph_right(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    uint16_t tc = T_TRK(ti);
    int32_t W = ul_modpro_pane_w();
    int32_t h = (int32_t)(cv_h ? cv_h : graph_h());
    int32_t hd = (W >= 340);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10;
    int32_t inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : 25;
    char b[40], num[8];
    (void)c;
    ul_modpro_ensure_defaults();

    if (g == GR_KOMPLEX) {
        int32_t cy0 = hdr_div + 6;
        int32_t ch = hd ? 108 : 62;
        int32_t cstep = ch + (hd ? 8 : 5);
        int32_t wave_off = hd_f ? 26 : 18;
#ifdef UL_VIEW_H
        cv_text_on(pad + 2, hd ? 6 : 6, hd ? &AF_M : &AF_S, "KOMPLEX + FLAVOUR", T_THEME, T_SURF);
#else
        cv_text_on(pad + 2, 6, &AF_S, "KOMPLEX + FLAVOUR", T_THEME, T_SURF);
#endif
        b[0] = 'T'; b[1] = (char)('1' + ti); b[2] = 0;
#ifdef UL_VIEW_H
        cv_text_r(W - pad - 2, hd ? 6 : 6, hd ? &AF_M : &AF_S, b, tc, T_SURF);
#else
        cv_text_r(W - pad - 2, 6, &AF_S, b, tc, T_SURF);
#endif
        cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

        for (i = 0u; i < UL_KMPX_N; i++) {
            const ul_kmpx_cfg_t *km = &ul_kmpx_cfg[ti][i];
            int32_t cy = cy0 + (int32_t)i * cstep;
            int sel = (i == (ul_kmpx_ui_sel[ti] % UL_KMPX_N));
            cv_rrect(pad, cy, inner_w, ch, 4, T_BG, T_SURF);
            if (sel)
                cv_frame(pad, cy, inner_w, ch, T_ACCENT);
            str_cpy(b, i == 0u ? "LFO3 " : "LFO4 ", sizeof b);
            str_cpy(b + 5, KMPX_SHP_NAMES[km->shape_a % KMPX_SHP_N], sizeof b - 5);
            str_cpy(b + str_len(b), ">", sizeof b - str_len(b));
            str_cpy(b + str_len(b), KMPX_SHP_NAMES[km->shape_b % KMPX_SHP_N], sizeof b - str_len(b));
            cv_text_on(pad + 6, cy + 4, &AF_S, b, sel ? T_ACCENT : T_TEXT, T_BG);

            str_cpy(b, "M", sizeof b);
            fmt_int(num, km->morph);
            str_cpy(b + 1, num, sizeof b - 1);
            str_cpy(b + str_len(b), " E", sizeof b - str_len(b));
            fmt_int(num, km->entropy);
            str_cpy(b + str_len(b), num, sizeof b - str_len(b));
            cv_text_r(pad + inner_w - 6, cy + 4, &AF_S, b, T_MID, T_BG);

            ul_kmpx_draw_wave(pad + 2, cy + wave_off, inner_w - 4, ch - wave_off - 4,
                              km, ul_kmpx_mrp_off[ti], ul_kmpx_ent_off[ti],
                              ul_kmpx_rt[ti][i].rng, i == 0u ? tc : T_THEME, 0);
        }

        if (h >= 210) {
            int32_t eff = ul_flav_eff(ti);
            int32_t fy = cy0 + 2 * cstep;
            int32_t fh = h - 6 - fy;
            int32_t px0 = pad + 8, pw = inner_w - 16, cy = fy + fh / 2 + 8, px = px0, py = cy;
            int32_t amp_y = (fh - (hd_f ? 32 : 24)) / 2;
            if (amp_y < 8) amp_y = 8;
            cv_rrect(pad, fy, inner_w, fh, 4, T_BG, T_SURF);
            str_cpy(b, "FLAVOUR WARMTH: ", sizeof b);
            fmt_int(num, eff);
            str_cpy(b + str_len(b), num, sizeof b - str_len(b));
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
            cv_text_on(pad + 6, fy + 5, &AF_S, b, eff ? T_ACCENT : T_MID, T_BG);
            cv_line(px0, cy, px0 + pw, cy, T_RAISE);
            for (i = 0u; i <= 32u; i++) {
                int32_t x = -32767 + (int32_t)(i * 65534u / 32u);
                int32_t drv = 4096 + eff * 24;
                int32_t xd = ((x * drv) >> 12) + eff * 14;
                int32_t ax = xd < 0 ? -xd : xd;
                int32_t yv = (int32_t)(((int64_t)xd * 32768) / (32768 + (ax >> 1)));
                int32_t sat = x + (((yv - x) * eff) / 100);
                int32_t sx = px0 + (int32_t)(i * (uint32_t)pw / 32u);
                int32_t sy = clamp(cy - (sat * amp_y) / 32767, fy + (hd_f ? 26 : 20), fy + fh - 6);
                if (i > 0u)
                    cv_line_t(px, py, sx, sy, eff ? T_ACCENT : T_DIM, 2);
                px = sx; py = sy;
            }
        }
        return;
    }

    if (g == GR_NLOCK) {
        uint8_t nt = ul_nlock_ui_note[ti] & 127u;
        int8_t lut = ul_nlock_lut[ti][nt];
        const ul_nlock_rule_t *r = (lut > 0) ? &ul_nlock[ti][(uint32_t)(lut - 1)] : 0;
        int on = (r && r->active);
        static const char *const LBL[5] = {"CUTOFF", "RESO", "ENV", "PAN", "TUNE"};
        int32_t vals[5] = {
            r ? r->cut_off : 0, r ? r->res_off : 0, r ? r->env_off : 0,
            r ? r->pan_off : 0, r ? r->tune_st : 0
        };
        int32_t maxv[5] = {64, 64, 64, 64, 24};
        int32_t pill_w = hd ? 96 : 62;
        int32_t pill_h = hd_f ? 22 : 18;
        int32_t row_step = hd_f ? 48 : 34;
        int32_t row_h = hd_f ? 38 : 28;
        int32_t trk_x = pad + (hd_f ? 84 : 62);
        int32_t trk_w = inner_w - (hd_f ? 142 : 112);
        int32_t trk_mid = trk_x + trk_w / 2;

        note_name(num, nt);
        str_cpy(b, "NOTE: ", sizeof b);
        str_cpy(b + 6, num, sizeof b - 6);
        str_cpy(b + str_len(b), " (#", sizeof b - str_len(b));
        fmt_int(num, nt);
        str_cpy(b + str_len(b), num, sizeof b - str_len(b));
        str_cpy(b + str_len(b), ")", sizeof b - str_len(b));
        cv_text_on(pad + 2, 6, &AF_M, b, T_THEME, T_SURF);

        cv_rrect(W - pad - pill_w, 5, pill_w, pill_h, 3, on ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(W - pad - pill_w, 5 + (pill_h - (hd_f ? 16 : 10)) / 2, pill_w, &AF_S,
                   on ? "LOCKED" : "DEFAULT", on ? T_INK : T_DIM, on ? T_ACCENT : T_RAISE);
        cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

        for (i = 0u; i < 5u; i++) {
            int32_t ry = hdr_div + 8 + (int32_t)i * row_step;
            int32_t v  = vals[i];
            int32_t bw = (v * (trk_w / 2 - 2)) / maxv[i];
            int32_t ty = ry + (row_h - (hd_f ? 16 : 10)) / 2;
            if (ry + row_h > h - (hd_f ? 26 : 22)) break;
            cv_rrect(pad, ry, inner_w, row_h, 3, T_BG, T_SURF);
            cv_text_on(pad + 6, ty, &AF_S, LBL[i], v ? T_TEXT : T_MID, T_BG);
            cv_rrect(trk_x, ry + (row_h - 8) / 2, trk_w, 8, 2, T_RAISE, T_BG);
            cv_rect(trk_mid, ry + (row_h - 12) / 2, 1, 12, T_DIM);
            if (bw > 0)      cv_rrect(trk_mid, ry + (row_h - 6) / 2, bw, 6, 1, tc, T_RAISE);
            else if (bw < 0) cv_rrect(trk_mid + bw, ry + (row_h - 6) / 2, -bw, 6, 1, T_ACCENT, T_RAISE);
            mp_fmt_signed(num, v);
            cv_text_r(pad + inner_w - 6, ty, &AF_S, num, v ? T_ACCENT : T_DIM, T_BG);
        }
        cv_text_on(pad + 2, h - (hd_f ? 22 : 18), &AF_S, "TAP KEY TO SELECT / EDIT", T_DIM, T_SURF);
    }
}

static int ul_modpro_touch(uint32_t g, uint32_t kind, int32_t rx, int32_t ry, int32_t gw, int32_t gh)
{
    uint32_t ti = song.sel % NTRK, i;
    int32_t half_w = (gw >= 480) ? (gw / 2) : 240;
    int32_t hd = (half_w >= 340);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10;
    int32_t inner_w = half_w - 2 * pad;
    ul_modpro_ensure_defaults();
    if (!ul_modpro_ui_page(g))
        return 0;

    if (g == GR_KOMPLEX) {
        uint32_t li = ul_kmpx_ui_sel[ti] % UL_KMPX_N;
        ul_kmpx_cfg_t *km = &ul_kmpx_cfg[ti][li];
        int32_t pill_h = hd_f ? 24 : 18;
        int32_t pw_lfo = hd ? 96 : 62;
        int32_t pstep_lfo = pw_lfo + (hd ? 8 : 4);
        int32_t box_y = 6 + pill_h + 6;
        int32_t bot_res = hd_f ? 104 : 75;
        int32_t curve_h = (gh >= 210) ? (gh - box_y - bot_res) : clamp(gh - box_y - 10, 56, 124);

        if (rx >= half_w && rx < half_w * 2) {
            int32_t hdr_div = hd ? 32 : 25;
            int32_t cy0 = hdr_div + 6, ch = hd ? 108 : 62, cstep = ch + (hd ? 8 : 5);
            if (kind == 0u && ry >= cy0 && ry < cy0 + 2 * cstep) {
                ul_kmpx_ui_sel[ti] = (ry < cy0 + cstep) ? 0u : 1u;
                ui.force = 1;
            }
            return 1;
        }
        if (rx < 0 || rx >= half_w || ry < 0 || ry >= gh)
            return 0;

        if (kind == 0u && ry >= 4 && ry <= 6 + pill_h + 4) {
            if (rx >= pad && rx < pad + pstep_lfo)                ul_kmpx_ui_sel[ti] = 0u;
            else if (rx >= pad + pstep_lfo && rx < pad + 2 * pstep_lfo) ul_kmpx_ui_sel[ti] = 1u;
            else if (rx >= pad + 2 * pstep_lfo && rx < pad + inner_w)   ul_kmpx_ui_mode[ti] ^= 1u;
            ui.force = 1;
            return 1;
        }
        if (ry >= box_y && ry < box_y + curve_h) {
            int32_t span = (inner_w > 16) ? (inner_w - 12) : 208;
            km->morph   = (uint8_t)clamp(((rx - (pad + 6)) * 100) / span, 0, 100);
            km->entropy = (uint8_t)clamp(((box_y + curve_h - ry) * 100) / curve_h, 0, 100);
            ui.force = 1;
            return 1;
        }
        if (gh >= 210) {
            int32_t py = box_y + curve_h + 6;
            int32_t bh = hd_f ? 26 : 22;
            int32_t mh = hd_f ? 24 : 18;
            int32_t bw = (inner_w - 10) / 3;
            int32_t bstep = bw + 5;
            if (kind == 0u && ry >= py && ry <= py + bh + 2) {
                if (rx < pad + bstep)       km->shape_a = (uint8_t)((km->shape_a + 1u) % KMPX_SHP_N);
                else if (rx < pad + 2 * bstep) km->shape_b = (uint8_t)((km->shape_b + 1u) % KMPX_SHP_N);
                else               km->sync    = (uint8_t)((km->sync + 1u) % NELEM(N_LSYNC));
                ui.force = 1;
                return 1;
            }
            {
                int32_t fy = py + bh + 6 + mh + 6;
                int32_t bar_x = pad + (hd_f ? 62 : 46);
                int32_t bar_w = inner_w - (hd_f ? 116 : 80);
                if (ry >= fy && ry <= fy + (hd_f ? 28 : 22)) {
                    ul_flav_cfg[ti] = (uint8_t)clamp(((rx - bar_x) * 100) / bar_w, 0, 100);
                    ui.force = 1;
                    return 1;
                }
            }
        }
        return 1;
    }

    if (g == GR_NLOCK) {
        uint8_t base = (uint8_t)clamp((int32_t)ul_nlock_ui_oct[ti], 0, 96);
        int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 20);
        int32_t ky0  = hdr_div + 4;
        int32_t kh   = (gh >= 210) ? (hd ? 172 : 104) : clamp(gh - ky0 - 18, 56, 104);
        int32_t bh   = (kh * 58) / 100;
        int32_t wstep = inner_w / 14;
        int32_t kx0   = pad + (inner_w - (14 * wstep - 2)) / 2;
        int32_t ww    = wstep - 2;
        int32_t bkw   = (ww * 68) / 100;
        if (bkw < 8) bkw = 8;

        /* Right inspector: drag parameter bars directly */
        if (rx >= half_w && rx < half_w * 2) {
            int32_t lx = rx - half_w;
            int32_t row_step = hd_f ? 48 : 34;
            int32_t trk_x = pad + (hd_f ? 84 : 62);
            int32_t trk_w = inner_w - (hd_f ? 142 : 112);
            int32_t trk_mid = trk_x + trk_w / 2;
            int32_t half_s = trk_w / 2 - 2;
            int32_t ry0 = (hd ? 32 : 25) + 8;
            if (ry >= ry0 && ry < ry0 + 5 * row_step && lx >= trk_x - 4 && lx <= trk_x + trk_w + 4) {
                uint32_t fld = (uint32_t)((ry - ry0) / row_step);
                if (fld < 5u) {
                    int32_t maxv = (fld == 4u) ? 24 : 64;
                    int32_t val  = ((lx - trk_mid) * maxv) / (half_s > 0 ? half_s : 52);
                    uint8_t nt   = ul_nlock_ui_note[ti] & 127u;
                    int8_t lut   = ul_nlock_lut[ti][nt];
                    const ul_nlock_rule_t *cur = (lut > 0) ? &ul_nlock[ti][(uint32_t)(lut - 1)] : 0;
                    int8_t cut = cur ? cur->cut_off : 0;
                    int8_t res = cur ? cur->res_off : 0;
                    int8_t env = cur ? cur->env_off : 0;
                    int8_t pan = cur ? cur->pan_off : 0;
                    int8_t tun = cur ? cur->tune_st : 0;
                    if (fld == 0u) cut = (int8_t)clamp(val, -64, 63);
                    if (fld == 1u) res = (int8_t)clamp(val, -64, 63);
                    if (fld == 2u) env = (int8_t)clamp(val, -64, 63);
                    if (fld == 3u) pan = (int8_t)clamp(val, -64, 63);
                    if (fld == 4u) tun = (int8_t)clamp(val, -24, 24);
                    ul_nlock_set(ti, nt, cut, res, env, pan, tun);
                    ui.force = 1;
                }
            }
            return 1;
        }

        if (rx < 0 || rx >= half_w || ry < 0 || ry >= gh)
            return 0;

        if (kind != 0u)
            return 1;

        /* Header octave shift buttons */
        {
            int32_t oct_x0 = pad + (hd ? 130 : 84);
            int32_t oct_w = hd ? 34 : 28;
            if (ry >= 2 && ry <= hdr_div) {
                if (rx >= oct_x0 && rx <= oct_x0 + oct_w) {
                    ul_nlock_ui_oct[ti] = (uint8_t)clamp((int32_t)base - 12, 0, 96);
                    ui.force = 1;
                    return 1;
                }
                if (rx >= oct_x0 + oct_w + 4 && rx <= oct_x0 + 2 * oct_w + 4) {
                    ul_nlock_ui_oct[ti] = (uint8_t)clamp((int32_t)base + 12, 0, 96);
                    ui.force = 1;
                    return 1;
                }
            }
        }

        /* 2-Octave Keyboard Map hit-test (black keys first, then white keys) */
        if (ry >= ky0 && ry <= ky0 + kh && rx >= kx0 && rx < kx0 + 14 * wstep) {
            if (ry <= ky0 + bh) {
                for (i = 0u; i < 10u; i++) {
                    uint32_t oct = i / 5u, idx5 = i % 5u;
                    int32_t wpos = (int32_t)oct * 7 + NLOCK_B_WPOS[idx5];
                    int32_t bx = kx0 + wpos * wstep + wstep - bkw / 2 - 1;
                    if (rx >= bx && rx < bx + bkw) {
                        uint8_t nt = (uint8_t)(base + oct * 12u + NLOCK_B_OFF[idx5]);
                        if (nt < 128u)
                            ul_nlock_ui_note[ti] = nt;
                        ui.force = 1;
                        return 1;
                    }
                }
            }
            {
                uint32_t wk = (uint32_t)clamp((rx - kx0) / wstep, 0, 13);
                uint8_t nt = (uint8_t)(base + (wk / 7u) * 12u + NLOCK_W_OFF[wk % 7u]);
                if (nt < 128u)
                    ul_nlock_ui_note[ti] = nt;
                ui.force = 1;
                return 1;
            }
        }

        /* Bottom action pills */
        if (gh >= 210) {
            int32_t r1_h = hd_f ? 28 : 24;
            int32_t r2_h = hd_f ? 26 : 22;
            int32_t clr_w = hd ? 104 : 72;
            int32_t pg_w = inner_w - clr_w - 6;
            int32_t by = ky0 + kh + 6 + r1_h + 5;
            if (ry >= by && ry <= by + r2_h + 2) {
                if (rx >= pad && rx <= pad + pg_w)
                    ul_nlock_ui_page[ti] ^= 1u;
                else if (rx >= pad + pg_w + 6 && rx <= pad + inner_w)
                    ul_nlock_clear_note(ti, ul_nlock_ui_note[ti]);
                ui.force = 1;
                return 1;
            }
        }
        return 1;
    }
    return 0;
}

static int ul_modpro_ui_key(uint32_t g, uint32_t btn)
{
    uint32_t ti = song.sel % NTRK;
    ul_modpro_ensure_defaults();
    if (!ul_modpro_ui_page(g))
        return 0;
    if (g == GR_KOMPLEX) {
        if (btn == B_OCTUP) {
            ul_kmpx_ui_mode[ti] ^= 1u;
            ui.force = 1;
            return 1;
        }
        if (btn == B_OCTDN) {
            ul_kmpx_ui_sel[ti] = (uint8_t)((ul_kmpx_ui_sel[ti] + 1u) % UL_KMPX_N);
            ui.force = 1;
            return 1;
        }
    }
    if (g == GR_NLOCK) {
        if (btn == B_OCTUP) {
            ul_nlock_ui_page[ti] ^= 1u;
            ui.force = 1;
            return 1;
        }
        if (btn == B_OCTDN) {
            ul_nlock_clear_note(ti, ul_nlock_ui_note[ti]);
            ui_message("NOTE LOCK CLR");
            ui.force = 1;
            return 1;
        }
    }
    return 0;
}

#endif /* UNLEASHED_UL_MODPRO_UI_C */
