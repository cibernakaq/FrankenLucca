/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * UI handler for Quantum GammaWave FX > DLY 2 page (GR_QGDLY). */
#ifndef UNLEASHED_QG_UI_H
#define UNLEASHED_QG_UI_H

static int qgu_card(uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    static const char *const L[4] = {"MODE", "PITCH", "SPRAY", "WIDE"};
    *lb = L[c & 3u];
    *unit = "";
    switch (c & 3u) {
    case 0u: {
        int32_t m = qgd_mode();
        str_cpy(val, N_QGDMODE[m & 3], 7);
        *ratio = (m * 1000) / 3;
        return 1;
    }
    case 1u: {
        int32_t p = qgd_pitch();
        if (p > 0) {
            char t[8];
            fmt_int(t, p);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        } else {
            fmt_int(val, p);
        }
        *unit = "st";
        *ratio = ((p + 12) * 1000) / 24;
        return 1;
    }
    case 2u: {
        int32_t sp = qgd_spray();
        fmt_int(val, (sp * 100 + 63) / 127);
        *unit = "%";
        *ratio = (sp * 1000) / 127;
        return 1;
    }
    default: {
        int32_t wd = qgd_wide();
        fmt_int(val, (wd * 100 + 63) / 127);
        *unit = "%";
        *ratio = (wd * 1000) / 127;
        return 1;
    }
    }
}

static void qgu_knob(uint32_t c, int32_t s)
{
    int32_t mode = qgd_mode(), pitch = qgd_pitch(), spray = qgd_spray(), wide = qgd_wide();
    if (!s)
        return;
    switch (c & 3u) {
    case 0u:
        mode = clamp(mode + (s > 0 ? 1 : -1), 0, 3);
        break;
    case 1u:
        pitch = clamp(pitch + s, -12, 12);
        break;
    case 2u: {
        int32_t q = clamp(((spray * 15 + 63) / 127) + s, 0, 15);
        spray = (q * 127) / 15;
        break;
    }
    default: {
        int32_t q = clamp(((wide * 15 + 63) / 127) + s, 0, 15);
        wide = (q * 127) / 15;
        break;
    }
    }
    qgd_set(mode, pitch, spray, wide);
    ui.force = 1;
}

static void qgd_draw_left_hd(uint16_t c, int32_t w, int32_t h)
{
    int32_t mode = qgd_mode();
    int32_t pitch = qgd_pitch();
    int32_t spray = qgd_spray();
    int32_t wide = qgd_wide();
    int32_t box_x = 14, box_w = w - 28;
    int32_t plot_y = 52, plot_h = h - 98, cy = plot_y + plot_h / 2;
    uint32_t fr = ui.frame / 2u, i;
    char b[32];

    cv_text_on(14, 10, &AF_M, "GAMMAWAVE DLY 2", T_THEME, T_SURF);
    cv_rrect(w - 118, 9, 104, 26, 4, T_ACCENT, T_SURF);
    cv_text_in(w - 118, 9 + CAP_IN(S, 26), 104, &AF_S, N_QGDMODE[mode & 3], T_INK, T_ACCENT);
    cv_rect(14, 44, box_w, 1, T_RAISE);

    if (plot_h < 60) plot_h = 60;
    cv_rrect(box_x, plot_y, box_w, plot_h, 6, T_BG, T_SURF);
    cv_rect(box_x + 8, cy, box_w - 16, 1, T_RAISE);
    cv_rect(w / 2, plot_y + 8, 1, plot_h - 16, T_RAISE);
    {
        int32_t spread_x = 28 + (wide * (box_w / 2 - 42)) / 127;
        int32_t py_shift = -(pitch * (plot_h / 3)) / 12;
        for (i = 0u; i < 14u; i++) {
            uint32_t ph = ((fr * 2u + i * 5u) & 31u);
            int32_t side = (i & 1u) ? 1 : -1;
            int32_t px = w / 2 + side * ((spread_x * (int32_t)(14u - i)) / 14);
            int32_t jx = (int32_t)(((fr * 5u + i * 19u) & 15u) - 8u) * spray * 2 / 127;
            int32_t py = cy + py_shift * (int32_t)(i + 1u) / 14 + ((sine_i((ph + i) << 27) * (plot_h / 5)) >> 15);
            int32_t rad = clamp(16 - (int32_t)i, 5, 16);
            cv_rrect(clamp(px + jx - rad / 2, box_x + 12, box_x + box_w - 20),
                     clamp(py - rad / 2, plot_y + 10, plot_y + plot_h - 20),
                     rad, rad, 3, (i & 1u) ? T_ACCENT : c, T_BG);
        }
    }
    cv_text_on(box_x + 10, plot_y + 8, &AF_S, "L", T_MID, T_BG);
    cv_text_r(box_x + box_w - 10, plot_y + 8, &AF_S, "R", T_MID, T_BG);

    if (pitch > 0) {
        str_cpy(b, "PITCH +", sizeof b);
        fmt_int(b + 7, pitch);
    } else {
        str_cpy(b, "PITCH ", sizeof b);
        fmt_int(b + 6, pitch);
    }
    str_cpy(b + str_len(b), "st", sizeof b - str_len(b));
    cv_text_on(14, h - 30, &AF_S, b, T_MID, T_SURF);

    str_cpy(b, "SP ", sizeof b);
    fmt_int(b + 3, (spray * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%   WD ", sizeof b - str_len(b));
    fmt_int(b + str_len(b), (wide * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(w - 14, h - 30, &AF_S, b, T_TEXT, T_SURF);
}

static void qgd_draw_right_hd(uint16_t c, int32_t w, int32_t h)
{
    int32_t mode = qgd_mode();
    int32_t pitch = qgd_pitch();
    int32_t spray = qgd_spray();
    int32_t wide = qgd_wide();
    int32_t box_x = 14, box_w = w - 28;
    int32_t box_h = h - 134, mid_x = w / 2;
    uint32_t fr = ui.frame / 2u;
    int32_t i;
    char b[32];

    cv_text_on(14, 10, &AF_M, "PITCH GRAIN TAPS", T_THEME, T_SURF);
    cv_text_r(w - 14, 12, &AF_S, N_QGDMODE[mode & 3], T_ACCENT, T_SURF);
    cv_rect(14, 44, box_w, 1, T_RAISE);

    if (box_h < 80) box_h = 80;
    cv_rrect(box_x, 52, box_w, box_h, 6, T_BG, T_SURF);
    cv_rect(mid_x, 60, 1, box_h - 16, T_RAISE);
    for (i = 0; i < 8; i++) {
        int32_t ry = 66 + i * ((box_h - 24) / 8);
        int32_t span = 18 + ((wide * (box_w / 2 - 34)) / 127) * (8 - i) / 8;
        int32_t dir = (i & 1) ? 1 : -1;
        int32_t pulse = ((fr + (uint32_t)i) & 7u) == 0u;
        int32_t tx = mid_x + dir * span;
        cv_rect(tx < mid_x ? tx : mid_x, ry + 5, span, 3, T_RAISE);
        cv_rrect(clamp(tx - 6, box_x + 8, box_x + box_w - 20), ry, 13, 13, 3, pulse ? T_ACCENT : c, T_BG);
    }

    {
        int32_t cy = h - 72;
        cv_rrect(box_x, cy, box_w, 60, 5, T_BG, T_SURF);
        str_cpy(b, "PITCH ", sizeof b);
        if (pitch > 0) { b[6] = '+'; fmt_int(b + 7, pitch); } else fmt_int(b + 6, pitch);
        str_cpy(b + str_len(b), "st", sizeof b - str_len(b));
        cv_text_on(box_x + 10, cy + 8, &AF_S, b, T_TEXT, T_BG);

        str_cpy(b, "SPRAY ", sizeof b);
        fmt_int(b + 6, (spray * 100 + 63) / 127);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_r(box_x + box_w - 10, cy + 8, &AF_S, b, T_ACCENT, T_BG);

        str_cpy(b, "WIDE ", sizeof b);
        fmt_int(b + 5, (wide * 100 + 63) / 127);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(box_x + 10, cy + 34, &AF_S, b, T_MID, T_BG);
        cv_rrect(box_x + 104, cy + 38, box_w - 116, 10, 3, T_RAISE, T_BG);
        cv_rrect(box_x + 104, cy + 38, clamp((wide * (box_w - 116)) / 127, 4, box_w - 116), 10, 3, c, T_RAISE);
    }
}

#endif /* UNLEASHED_QG_UI_H */
