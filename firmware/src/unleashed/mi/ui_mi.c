/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * UI handler for Mutable Instruments FX > MI FX page (GR_MIFX):
 *   KNOB 1: PITCH (-24..+24 st)
 *   KNOB 2: DENS  (0..100%)
 *   KNOB 3: POS   (0..100%)
 *   KNOB 4: FREZ  (OFF / ON) */
#ifndef UNLEASHED_MI_UI_H
#define UNLEASHED_MI_UI_H

static int mifxu_card(uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    static const char *const L[4] = {"PITCH", "DENS", "POS", "FREZ"};
    mifx_ensure_defaults();
    *lb = L[c & 3u];
    *unit = "";
    switch (c & 3u) {
    case 0u: {
        int32_t p = mifx.pitch;
        if (p > 0) {
            char t[8];
            fmt_int(t, p);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        } else {
            fmt_int(val, p);
        }
        *unit = "st";
        *ratio = ((p + 24) * 1000) / 48;
        return 1;
    }
    case 1u: {
        int32_t d = mifx.dens;
        fmt_int(val, (d * 100 + 63) / 127);
        *unit = "%";
        *ratio = (d * 1000) / 127;
        return 1;
    }
    case 2u: {
        int32_t pos = mifx.pos;
        fmt_int(val, (pos * 100 + 63) / 127);
        *unit = "%";
        *ratio = (pos * 1000) / 127;
        return 1;
    }
    default: {
        str_cpy(val, mifx.freeze ? "ON" : "OFF", 7);
        *ratio = mifx.freeze ? 1000 : 0;
        return 1;
    }
    }
}

static void mifxu_knob(uint32_t c, int32_t s)
{
    mifx_ensure_defaults();
    if (!s)
        return;
    switch (c & 3u) {
    case 0u:
        mifx.pitch = (int8_t)clamp((int32_t)mifx.pitch + s, -24, 24);
        break;
    case 1u:
        mifx.dens = (uint8_t)clamp((int32_t)mifx.dens + s * 2, 0, 127);
        break;
    case 2u:
        mifx.pos = (uint8_t)clamp((int32_t)mifx.pos + s * 2, 0, 127);
        break;
    default:
        mifx.freeze = (uint8_t)(s > 0 ? 1u : 0u);
        break;
    }
    ui.force = 1;
}

static void mifx_draw_left_hd(uint16_t c, int32_t w, int32_t h)
{
    int32_t pitch, dens, pos, frz;
    int32_t box_x = 14, box_w = w - 28;
    int32_t plot_y = 52, plot_h = h - 98;
    uint32_t fr = ui.frame / 2u, i;
    char b[32];

    mifx_ensure_defaults();
    pitch = (int32_t)mifx.pitch;
    dens = (int32_t)mifx.dens;
    pos = (int32_t)mifx.pos;
    frz = mifx.freeze != 0u;

    cv_text_on(14, 10, &AF_M, "MI CLOUDS / BEADS", T_THEME, T_SURF);
    cv_rrect(w - 114, 9, 100, 26, 4, frz ? T_ACCENT : T_RAISE, T_SURF);
    cv_text_in(w - 114, 9 + CAP_IN(S, 26), 100, &AF_S, frz ? "FREEZE" : "LIVE",
               frz ? T_INK : T_TEXT, frz ? T_ACCENT : T_RAISE);
    cv_rect(14, 44, box_w, 1, T_RAISE);

    if (plot_h < 60) plot_h = 60;
    cv_rrect(box_x, plot_y, box_w, plot_h, 6, T_BG, T_SURF);
    {
        int32_t span_x = box_w - 24;
        int32_t rx = box_x + 12 + (pos * span_x) / 127;
        int32_t ngrains = 8 + (dens * 36) / 127;
        int32_t cy = plot_y + plot_h / 2 - (pitch * (plot_h / 3)) / 24;
        cv_rect(box_x + 8, plot_y + plot_h / 2, box_w - 16, 1, T_RAISE);
        cv_rect(clamp(rx, box_x + 10, box_x + box_w - 12), plot_y + 8, 3, plot_h - 16, frz ? T_ACCENT : c);
        for (i = 0u; i < (uint32_t)ngrains; i++) {
            uint32_t seed = (frz ? 0x1357u : (fr * 7u)) + i * 2654435761u;
            int32_t jx = (int32_t)((seed >> 16) % 140u) - 70;
            int32_t jy = (int32_t)((seed >> 8) % (uint32_t)(plot_h - 32)) - (plot_h - 32) / 2;
            int32_t gx = clamp(rx + jx, box_x + 12, box_x + box_w - 22);
            int32_t gy = clamp(cy + jy / 2, plot_y + 12, plot_y + plot_h - 16);
            int32_t gw = 6 + (int32_t)((seed >> 4) % 12u);
            cv_rrect(gx, gy, gw, 6, 2, (i & 3u) == 0u ? T_ACCENT : c, T_BG);
            if (frz && (i & 3u) == 1u) {
                cv_rect(gx - 2, gy + 2, gw + 4, 2, T_TEXT);
                cv_rect(gx + gw / 2, gy - 3, 2, 12, T_TEXT);
            }
        }
    }

    if (pitch > 0) {
        str_cpy(b, "PT +", sizeof b);
        fmt_int(b + 4, pitch);
    } else {
        str_cpy(b, "PT ", sizeof b);
        fmt_int(b + 3, pitch);
    }
    str_cpy(b + str_len(b), "st", sizeof b - str_len(b));
    cv_text_on(14, h - 30, &AF_S, b, T_MID, T_SURF);

    str_cpy(b, "DENS ", sizeof b);
    fmt_int(b + 5, (dens * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%   POS ", sizeof b - str_len(b));
    fmt_int(b + str_len(b), (pos * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(w - 14, h - 30, &AF_S, b, T_TEXT, T_SURF);
}

static void mifx_draw_right_hd(uint16_t c, int32_t w, int32_t h)
{
    int32_t pitch, dens, pos, frz, i;
    int32_t box_x = 14, box_w = w - 28;
    int32_t buf_y = 52, buf_h = h - 160;
    uint32_t fr = ui.frame / 2u;
    char b[32];

    mifx_ensure_defaults();
    pitch = (int32_t)mifx.pitch;
    dens = (int32_t)mifx.dens;
    pos = (int32_t)mifx.pos;
    frz = mifx.freeze != 0u;

    cv_text_on(14, 10, &AF_M, "GRAIN BUFFER TIMELINE", T_THEME, T_SURF);
    cv_text_r(w - 14, 12, &AF_S, frz ? "FROZEN" : "RECORDING", frz ? T_ACCENT : T_TEXT, T_SURF);
    cv_rect(14, 44, box_w, 1, T_RAISE);

    if (buf_h < 60) buf_h = 60;
    cv_rrect(box_x, buf_y, box_w, buf_h, 6, T_BG, T_SURF);
    {
        int32_t span = box_w - 24;
        int32_t px = box_x + 12 + (pos * span) / 127;
        for (i = 0; i < 60; i++) {
            int32_t x = box_x + 10 + (i * span) / 60;
            int32_t wv = ((sine_i(((uint32_t)i * 13u + (frz ? 0u : fr * 3u)) << 24) + 32768) * (buf_h - 32)) >> 16;
            int32_t dist = x - px;
            if (dist < 0) dist = -dist;
            cv_rect(x, buf_y + buf_h / 2 - wv / 2, 4, clamp(wv, 4, buf_h - 20), dist < 36 ? c : T_RAISE);
        }
        cv_rect(clamp(px, box_x + 10, box_x + box_w - 12), buf_y + 8, 4, buf_h - 16, T_ACCENT);
    }

    {
        int32_t cy = h - 98;
        cv_rrect(box_x, cy, box_w, 86, 5, T_BG, T_SURF);
        str_cpy(b, "PITCH SHIFT ", sizeof b);
        if (pitch > 0) { b[12] = '+'; fmt_int(b + 13, pitch); } else fmt_int(b + 12, pitch);
        str_cpy(b + str_len(b), " st", sizeof b - str_len(b));
        cv_text_on(box_x + 10, cy + 12, &AF_S, b, T_TEXT, T_BG);
        cv_text_r(box_x + box_w - 10, cy + 12, &AF_S, frz ? "BUFFER LOCK" : "STREAM", frz ? T_ACCENT : c, T_BG);

        str_cpy(b, "DENSITY ", sizeof b);
        fmt_int(b + 8, (dens * 100 + 63) / 127);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(box_x + 10, cy + 48, &AF_S, b, T_MID, T_BG);
        cv_rrect(box_x + 128, cy + 52, box_w - 140, 12, 3, T_RAISE, T_BG);
        cv_rrect(box_x + 128, cy + 52, clamp((dens * (box_w - 140)) / 127, 4, box_w - 140), 12, 3, c, T_RAISE);
    }
}

#endif /* UNLEASHED_MI_UI_H */
