/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 bonszaimusic (Caravel), Felucca Unleashed Contributors
 * UI handlers for Caravel Lote 13 & Lote 14 pages/controls:
 *   - FX > AFTER (GR_AFTER):     ON | TIME (10..60 s) | AMT (%) | DAMP (%)
 *   - FX > INSERT 2 Knob 4:      FILT (bipolar DJ LP/HP per track, -64..+63)
 *   - LFO > LFO 2A (GR_LFO2A):   RATE | WAVE | PHS | FADE
 *   - LFO > LFO 2B (GR_LFO2B):   SYNC | TRIG | POL | --
 *   - SCL > EXT (GR_CEXT):       SRC (OFF/T1..T4) | EXT (7/7+9/7+9+13) | OCT (-2..+2) | MODE (AUTO/KEY)
 *   - SEQ > CAPTURE (GR_CAP):    LEN (1..32 BAR) | QUANT (OFF..1/1) | LOOP (REC/PLAY/PAUSE) | WIPE */
#ifndef UNLEASHED_CARAVEL_UI_H
#define UNLEASHED_CARAVEL_UI_H

static int afbu_card(uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    static const char *const L[4] = {"AFTER", "TIME", "AMT", "DAMP"};
    afb_ensure_defaults();
    *lb = L[c & 3u];
    *unit = "";
    switch (c & 3u) {
    case 0u:
        str_cpy(val, afb_cfg.on ? "ON" : "OFF", 7);
        *ratio = afb_cfg.on ? 1000 : 0;
        return 1;
    case 1u:
        fmt_int(val, afb_cfg.time);
        *unit = "s";
        *ratio = ((int32_t)(afb_cfg.time - 10) * 1000) / 50;
        return afb_cfg.on ? 1 : 0;
    case 2u:
        fmt_int(val, ((int32_t)afb_cfg.amt * 100 + 63) / 127);
        *unit = "%";
        *ratio = ((int32_t)afb_cfg.amt * 1000) / 127;
        return afb_cfg.on ? 1 : 0;
    default:
        fmt_int(val, ((int32_t)afb_cfg.damp * 100 + 63) / 127);
        *unit = "%";
        *ratio = ((int32_t)afb_cfg.damp * 1000) / 127;
        return afb_cfg.on ? 1 : 0;
    }
}

static void afbu_knob(uint32_t c, int32_t s)
{
    afb_ensure_defaults();
    if (!s)
        return;
    switch (c & 3u) {
    case 0u:
        afb_cfg.on = (uint8_t)(s > 0 ? 1u : 0u);
        break;
    case 1u:
        afb_cfg.time = (uint8_t)clamp((int32_t)afb_cfg.time + s, 10, 60);
        break;
    case 2u:
        afb_cfg.amt = (uint8_t)clamp((int32_t)afb_cfg.amt + s * 2, 0, 127);
        break;
    default:
        afb_cfg.damp = (uint8_t)clamp((int32_t)afb_cfg.damp + s * 2, 0, 127);
        break;
    }
    ui.force = 1;
}

static void crv_filt_card(const char **lb, char *val, const char **unit, int32_t *ratio)
{
    int32_t v = clamp((int32_t)crv_filt[song.sel % NTRK], -64, 63);
    *lb = "FILT";
    *ratio = ((v + 64) * 1000) / 127;
    if (v == 0) {
        str_cpy(val, "OFF", 7);
        *unit = "";
    } else if (v < 0) {
        fmt_int(val, (-v * 100 + 32) / 64);
        *unit = "LP";
    } else {
        fmt_int(val, (v * 100 + 31) / 63);
        *unit = "HP";
    }
}

static void crv_filt_knob(int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    if (!s)
        return;
    crv_filt[ti] = (int8_t)clamp((int32_t)crv_filt[ti] + s * 2, -64, 63);
    ui.force = 1;
}

/* ------------------------------------------- LFO > LFO 2A / LFO 2B --- */
static int lfo2u_card(int p2, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    const lfo2_cfg_t *cfg;
    lfo2_ensure_defaults();
    cfg = &lfo2_cfg[ti];
    *unit = "";
    if (!p2) {
        static const char *const L[4] = {"RATE", "WAVE", "PHS", "FADE"};
        *lb = L[c & 3u];
        switch (c & 3u) {
        case 0u:
            param_format(&TP[P_LRATE], cfg->p[L2_RATE], val, unit);
            *ratio = ((int32_t)cfg->p[L2_RATE] * 1000) / 127;
            return cfg->p[L2_SYNC] ? 0 : 1;
        case 1u:
            str_cpy(val, N_LWAVE[cfg->p[L2_WAVE] % NELEM(N_LWAVE)], 7);
            *ratio = ((int32_t)cfg->p[L2_WAVE] * 1000) / (int32_t)(NELEM(N_LWAVE) - 1u);
            return 1;
        case 2u:
            fmt_int(val, cfg->p[L2_PHASE]);
            *ratio = ((int32_t)cfg->p[L2_PHASE] * 1000) / 127;
            return 1;
        default:
            param_format(&TP[P_LFADE], cfg->p[L2_FADE], val, unit);
            *ratio = ((int32_t)cfg->p[L2_FADE] * 1000) / 127;
            return 1;
        }
    } else {
        static const char *const L[4] = {"SYNC", "TRIG", "POL", ""};
        *lb = L[c & 3u];
        switch (c & 3u) {
        case 0u:
            str_cpy(val, N_LSYNC[cfg->p[L2_SYNC] % NELEM(N_LSYNC)], 7);
            *ratio = ((int32_t)cfg->p[L2_SYNC] * 1000) / (int32_t)(NELEM(N_LSYNC) - 1u);
            return 1;
        case 1u:
            str_cpy(val, N_LTRIG[cfg->p[L2_TRIG] & 1u], 7);
            *ratio = cfg->p[L2_TRIG] ? 1000 : 0;
            return 1;
        case 2u:
            str_cpy(val, N_LPOL[cfg->p[L2_POL] & 1u], 7);
            *ratio = cfg->p[L2_POL] ? 1000 : 0;
            return 1;
        default:
            val[0] = 0;
            *ratio = -1;
            return 0;
        }
    }
}

static void lfo2u_knob(int p2, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    lfo2_cfg_t *cfg;
    lfo2_ensure_defaults();
    if (!s)
        return;
    cfg = &lfo2_cfg[ti];
    if (!p2) {
        switch (c & 3u) {
        case 0u:
            cfg->p[L2_RATE] = (uint8_t)clamp((int32_t)cfg->p[L2_RATE] + s * 2, 0, 127);
            break;
        case 1u:
            cfg->p[L2_WAVE] = (uint8_t)clamp((int32_t)cfg->p[L2_WAVE] + s, 0, (int32_t)NELEM(N_LWAVE) - 1);
            break;
        case 2u:
            cfg->p[L2_PHASE] = (uint8_t)clamp((int32_t)cfg->p[L2_PHASE] + s * 2, 0, 127);
            break;
        default:
            cfg->p[L2_FADE] = (uint8_t)clamp((int32_t)cfg->p[L2_FADE] + s * 2, 0, 127);
            break;
        }
    } else {
        switch (c & 3u) {
        case 0u:
            cfg->p[L2_SYNC] = (uint8_t)clamp((int32_t)cfg->p[L2_SYNC] + s, 0, (int32_t)NELEM(N_LSYNC) - 1);
            break;
        case 1u:
            cfg->p[L2_TRIG] = (uint8_t)(s > 0 ? 1u : 0u);
            break;
        case 2u:
            cfg->p[L2_POL] = (uint8_t)(s > 0 ? 1u : 0u);
            break;
        default:
            return;
        }
    }
    ui.force = 1;
}

/* --------------------------------------------------- SCL > EXT --- */
static int cextu_card(uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    static const char *const L[4] = {"SRC", "EXT", "OCT", "MODE"};
    uint32_t ti = song.sel % NTRK;
    const cext_cfg_t *cfg = &cext_cfg[ti];
    *lb = L[c & 3u];
    *unit = "";
    switch (c & 3u) {
    case 0u:
        str_cpy(val, N_CSRC[cfg->src % (NTRK + 1u)], 7);
        *ratio = ((int32_t)cfg->src * 1000) / (int32_t)NTRK;
        return 1;
    case 1u:
        str_cpy(val, N_CEXT[cfg->ext % 3u], 7);
        *ratio = ((int32_t)cfg->ext * 1000) / 2;
        return cfg->src ? 1 : 0;
    case 2u:
        if (cfg->oct > 0) {
            val[0] = '+';
            fmt_int(val + 1, cfg->oct);
        } else {
            fmt_int(val, cfg->oct);
        }
        *ratio = ((int32_t)(cfg->oct + 2) * 1000) / 4;
        return cfg->src ? 1 : 0;
    default:
        str_cpy(val, N_CMODE[cfg->mode & 1u], 7);
        *ratio = cfg->mode ? 1000 : 0;
        return cfg->src ? 1 : 0;
    }
}

static void cextu_knob(uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    cext_cfg_t *cfg = &cext_cfg[ti];
    if (!s)
        return;
    switch (c & 3u) {
    case 0u:
        cfg->src = (uint8_t)clamp((int32_t)cfg->src + s, 0, (int32_t)NTRK);
        break;
    case 1u:
        cfg->ext = (uint8_t)clamp((int32_t)cfg->ext + s, 0, 2);
        break;
    case 2u:
        cfg->oct = (int8_t)clamp((int32_t)cfg->oct + s, -2, 2);
        break;
    default:
        cfg->mode = (uint8_t)(s > 0 ? 1u : 0u);
        break;
    }
    ui.force = 1;
}

/* ----------------------------------------------- SEQ > CAPTURE --- */
static int capu_card(uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    static const char *const L[4] = {"LEN", "QUANT", "LOOP", "WIPE"};
    uint32_t ti = song.sel % NTRK;
    cap_ensure_defaults();
    *lb = L[c & 3u];
    *unit = "";
    switch (c & 3u) {
    case 0u:
        fmt_int(val, CAP_BARS[cap.len_idx[ti] % 6u]);
        *unit = "BAR";
        *ratio = ((int32_t)cap.len_idx[ti] * 1000) / 5;
        return 1;
    case 1u:
        str_cpy(val, N_CAP_Q[cap.quant[ti] % 6u], 7);
        *ratio = ((int32_t)cap.quant[ti] * 1000) / 5;
        return 1;
    case 2u:
        str_cpy(val, N_CAP_ST[cap.state[ti] % 3u], 7);
        *ratio = cap.state[ti] == 1u ? 1000 : cap.state[ti] == 2u ? 500 : 0;
        return 1;
    default:
        str_cpy(val, cap.state[ti] ? "GO" : "--", 7);
        *ratio = -1;
        return cap.state[ti] ? 1 : 0;
    }
}

static void capu_knob(uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    cap_ensure_defaults();
    if (!s)
        return;
    switch (c & 3u) {
    case 0u:
        cap.len_idx[ti] = (uint8_t)clamp((int32_t)cap.len_idx[ti] + s, 0, 5);
        break;
    case 1u:
        cap_set_quant(ti, (uint32_t)clamp((int32_t)cap.quant[ti] + s, 0, 5));
        break;
    case 2u:
        if (s > 0) {
            if (!cap_rec(ti))
                ui_message("NO EVENTS");
        } else {
            cap_toggle(ti);
        }
        break;
    default:
        if (s > 0 && cap.state[ti]) {
            cap_wipe(ti);
            ui_message("WIPED");
        }
        break;
    }
    ui.force = 1;
}

/* ----------------------------------------- FX > INSERT 2/2M & INSERT 3/3M --- */
static int insxu_card(int slot3, int p2, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    const ul_ins2_cfg_t *cfg = slot3 ? &ul_ins3[ti] : &ul_ext.ins2[ti];
    int32_t ty = clamp((int32_t)cfg->type, 0, IT_N - 1);
    *unit = "";
    *ratio = -1;
    val[0] = 0;
    if (p2) {
        if (c == 0u) {
            *lb = "MIX";
            param_format(&TP[P_IMIX], cfg->mix, val, unit);
            *ratio = (int32_t)cfg->mix * 1000 / 127;
            return ty ? 1 : 0;
        }
        *lb = "";
        return 0;
    }
    if (c == 0u) {
        *lb = slot3 ? "INSRT 3" : "INSRT";
        param_format(&TP[P_ITYPE], ty, val, unit);
        *ratio = ty * 1000 / (IT_N - 1);
        return 1;
    }
    {
        const param_desc_t *d = ins_desc(ty, c - 1u);
        int32_t v = c == 1u ? cfg->a : c == 2u ? cfg->b : cfg->c;
        *lb = d->label;
        param_format(d, v, val, unit);
        *ratio = RATIO(d, enum_rank(d, v));
        return ty ? 1 : 0;
    }
}

static void insxu_knob(int slot3, int p2, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    ul_ins2_cfg_t *cfg = slot3 ? &ul_ins3[ti] : &ul_ext.ins2[ti];
    int32_t ty = clamp((int32_t)cfg->type, 0, IT_N - 1);
    if (!s)
        return;
    if (p2) {
        if (c == 0u)
            cfg->mix = (uint8_t)param_turn(&TP[P_IMIX], cfg->mix, accel(EN_K1, s, 127));
        ui.force = 1;
        return;
    }
    if (c == 0u) {
        cfg->type = (uint8_t)param_turn(&TP[P_ITYPE], ty, accel(EN_K1, s, 0));
    } else {
        const param_desc_t *d = ins_desc(ty, c - 1u);
        uint8_t *vp = c == 1u ? &cfg->a : c == 2u ? &cfg->b : &cfg->c;
        *vp = (uint8_t)param_turn(d, *vp, accel(EN_K1 + c, s, d->fmt == F_ENUM ? 0 : 127));
    }
    ui.force = 1;
}

static void crv_fmt_db10(char *dst, int32_t db10, int32_t floor10)
{
    if (db10 <= floor10) {
        str_cpy(dst, "--", 4);
        return;
    }
    int32_t neg = db10 < 0;
    int32_t a = neg ? -db10 : db10;
    uint32_t p = 0u;
    if (neg) dst[p++] = '-';
    fmt_int(dst + p, a / 10);
    p = (uint32_t)str_len(dst);
    dst[p++] = '.';
    dst[p++] = (char)('0' + (a % 10));
    dst[p] = 0;
}

static void after_draw_left_hd(uint16_t c, int32_t w, int32_t h)
{
    int32_t on, tm, amt, damp;
    int32_t box_x = 14, box_w = w - 28;
    int32_t plot_y = 52, plot_h = h - 98, cy = plot_y + plot_h / 2;
    uint32_t fr = ui.frame / 2u;
    int32_t i, px = box_x + 10, py = cy;
    char b[32];

    afb_ensure_defaults();
    on = afb_cfg.on != 0u;
    tm = clamp((int32_t)afb_cfg.time, 10, 60);
    amt = clamp((int32_t)afb_cfg.amt, 0, 127);
    damp = clamp((int32_t)afb_cfg.damp, 0, 127);

    cv_text_on(14, 10, &AF_M, "AFTERBURNER FDN", T_THEME, T_SURF);
    cv_rrect(w - 114, 9, 100, 26, 4, on ? T_ACCENT : T_RAISE, T_SURF);
    cv_text_in(w - 114, 9 + CAP_IN(S, 26), 100, &AF_S, on ? "ACTIVE" : "OFF",
               on ? T_INK : T_TEXT, on ? T_ACCENT : T_RAISE);
    cv_rect(14, 44, box_w, 1, T_RAISE);

    if (plot_h < 60) plot_h = 60;
    cv_rrect(box_x, plot_y, box_w, plot_h, 6, T_BG, T_SURF);
    cv_rect(box_x + 8, cy, box_w - 16, 1, T_RAISE);
    {
        int32_t x_span = box_w - 20;
        int32_t max_amp = (plot_h - 24) / 2;
        int active = on && (amt > 0);
        int32_t amp = active ? clamp((max_amp * (25 + amt * 75 / 127)) / 100, 8, max_amp) : 0;
        uint32_t ph_off = (active && song.playing) ? (fr * 6u) : 0u;
        for (i = 0; i <= 48; i++) {
            int32_t xx = box_x + 10 + (i * x_span) / 48;
            int32_t env = amp ? (amp * (96 - i * (120 - tm) / 80)) / 96 : 0;
            int32_t wv = env ? ((sine_i(((uint32_t)i * 15u + ph_off) << 24) * env) / 32768) : 0;
            int32_t yy = clamp(cy - wv, plot_y + 10, plot_y + plot_h - 10);
            if (i > 0)
                cv_line_t(px, py, xx, yy, active ? c : T_DIM, 3);
            if ((i & 3) == 1 && active) {
                int32_t sy = clamp(cy + (wv / 2) - damp / 8, plot_y + 12, plot_y + plot_h - 12);
                cv_rrect(xx - 3, sy - 3, 6, 6, 2, T_ACCENT, T_BG);
            }
            px = xx;
            py = yy;
        }
    }

    str_cpy(b, "TAIL ", sizeof b);
    fmt_int(b + 5, tm);
    str_cpy(b + str_len(b), "s", sizeof b - str_len(b));
    cv_text_on(14, h - 30, &AF_S, b, T_MID, T_SURF);

    str_cpy(b, "AMT ", sizeof b);
    fmt_int(b + 4, (amt * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%   DMP ", sizeof b - str_len(b));
    fmt_int(b + str_len(b), (damp * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(w - 14, h - 30, &AF_S, b, T_TEXT, T_SURF);
}

static void after_draw_right_hd(uint16_t c, int32_t w, int32_t h)
{
    int32_t on, tm, amt, damp, i;
    int32_t box_x = 14, box_w = w - 28;
    int32_t box_h = h - 186, bot = 52 + box_h - 10;
    int32_t scan_i;
    uint32_t fr = ui.frame / 2u;
    char b[32];

    afb_ensure_defaults();
    on = afb_cfg.on != 0u;
    tm = clamp((int32_t)afb_cfg.time, 10, 60);
    amt = clamp((int32_t)afb_cfg.amt, 0, 127);
    damp = clamp((int32_t)afb_cfg.damp, 0, 127);
    scan_i = (on && amt > 0 && song.playing) ? (int32_t)(fr % 12u) : -1;

    cv_text_on(14, 10, &AF_M, "FDN TANK & LUFS", T_THEME, T_SURF);
    cv_text_r(w - 14, 12, &AF_S, on ? "SHIMMER ON" : "BYPASS", on ? T_ACCENT : T_DIM, T_SURF);
    cv_rect(14, 44, box_w, 1, T_RAISE);

    if (box_h < 60) box_h = 60;
    cv_rrect(box_x, 52, box_w, box_h, 6, T_BG, T_SURF);
    for (i = 0; i < 12; i++) {
        int32_t slot_w = (box_w - 20) / 12;
        int32_t bx = box_x + 12 + i * slot_w;
        int32_t bh = ((box_h - 28) * (64 - i * (65 - tm) / 14)) / 64;
        bh = clamp(bh - (i * damp / 28), 6, box_h - 24);
        cv_rrect(bx, bot - bh, slot_w - 6, bh, 2,
                 (i == scan_i || ((i & 3) == 3 && on)) ? T_ACCENT : on ? c : T_RAISE, T_BG);
    }

    /* Inline EBU R128 LUFS telemetry card */
    {
        int32_t ly = h - 124, lh = 56;
        char bm[10], bs[10], bi[10], btp[10], bgr[10], row1[32], row2[32];
        int32_t m10 = -700, s10 = -700, i10 = -700, tp10 = -1200, gr10 = 0;
#ifdef UNLEASHED_UL_EBUR128_H
        if (ul_lufs_master.sample_rate) {
            m10  = (int32_t)(ul_lufs_master.momentary_lufs * 10.0f);
            s10  = (int32_t)(ul_lufs_master.short_term_lufs * 10.0f);
            i10  = (int32_t)(ul_lufs_master.integrated_lufs * 10.0f);
            tp10 = (int32_t)(ul_lufs_master.true_peak_db * 10.0f);
            gr10 = (int32_t)(ul_lufs_master.gr_db * 10.0f);
        }
#endif
        crv_fmt_db10(bm, m10, -695);
        crv_fmt_db10(bs, s10, -695);
        crv_fmt_db10(bi, i10, -695);
        crv_fmt_db10(btp, tp10, -1195);
        crv_fmt_db10(bgr, gr10, 0);

        cv_rrect(box_x, ly, box_w, lh, 5, T_BG, T_SURF);
        str_cpy(row1, "M:", sizeof row1); str_cpy(row1 + str_len(row1), bm, sizeof row1 - str_len(row1));
        str_cpy(row1 + str_len(row1), " S:", sizeof row1 - str_len(row1)); str_cpy(row1 + str_len(row1), bs, sizeof row1 - str_len(row1));
        str_cpy(row1 + str_len(row1), " I:", sizeof row1 - str_len(row1)); str_cpy(row1 + str_len(row1), bi, sizeof row1 - str_len(row1));
        cv_text_on(box_x + 10, ly + 7, &AF_S, row1, T_TEXT, T_BG);

        str_cpy(row2, "TP:", sizeof row2); str_cpy(row2 + str_len(row2), btp, sizeof row2 - str_len(row2));
        str_cpy(row2 + str_len(row2), " GR:", sizeof row2 - str_len(row2)); str_cpy(row2 + str_len(row2), bgr, sizeof row2 - str_len(row2));
        cv_text_r(box_x + box_w - 10, ly + 7, &AF_S, row2, (tp10 > -10 || gr10 > 5) ? T_ACCENT : T_MID, T_BG);

        {
            int32_t bw_l = (box_w - 30) / 2;
            int32_t m_fill = clamp((m10 + 600) * (bw_l - 48) / 600, 0, bw_l - 48);
            int32_t gr_fill = clamp(gr10 * (bw_l - 38) / 180, 0, bw_l - 38);
            cv_text_on(box_x + 10, ly + 31, &AF_S, "LUFS", T_DIM, T_BG);
            cv_rect(box_x + 56, ly + 37, bw_l - 48, 8, T_RAISE);
            if (m_fill > 0) cv_rect(box_x + 56, ly + 37, clamp(m_fill, 3, bw_l - 48), 8, c);
            cv_text_on(box_x + 18 + bw_l, ly + 31, &AF_S, "GR", T_DIM, T_BG);
            cv_rect(box_x + 48 + bw_l, ly + 37, bw_l - 38, 8, T_RAISE);
            if (gr_fill > 0) cv_rect(box_x + 48 + bw_l, ly + 37, clamp(gr_fill, 3, bw_l - 38), 8, T_ACCENT);
        }
    }

    cv_rrect(box_x, h - 60, box_w, 48, 5, T_BG, T_SURF);
    str_cpy(b, "TIME ", sizeof b);
    fmt_int(b + 5, tm);
    str_cpy(b + str_len(b), "s", sizeof b - str_len(b));
    cv_text_on(box_x + 10, h - 60 + CAP_IN(S, 48), &AF_S, b, T_TEXT, T_BG);
    str_cpy(b, "SEND ", sizeof b);
    fmt_int(b + 5, (amt * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(box_x + box_w - 10, h - 60 + CAP_IN(S, 48), &AF_S, b, on ? T_ACCENT : T_DIM, T_BG);
}

static void crv_ins_draw_right_hd(int slot_idx, int32_t ty, int32_t pa, int32_t pb, int32_t pc, int32_t mix,
                                  const track_t *t, uint16_t c, int32_t w, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    int32_t dj = clamp((int32_t)crv_filt[ti], -64, 63);
    int on = (ty > 0 && mix > 0);
    uint32_t fr = ui.frame / 2u;
    int32_t k, vals[3] = {pa, pb, pc};
    int32_t box_x = 14, box_w = w - 28;
    char b[28];

    ty = clamp(ty, 0, IT_N - 1);
    cv_text_on(14, 10, &AF_M, "INSERT RACK & DJ FILTER", T_THEME, T_SURF);
    str_cpy(b, "SLOT ", sizeof b);
    fmt_int(b + 5, clamp(slot_idx, 0, 2) + 1);
    cv_text_r(w - 14, 12, &AF_S, b, on ? c : T_MID, T_SURF);
    cv_rect(14, 44, box_w, 1, T_RAISE);

    /* Animated flow diagram: PRE -> INS -> MIX -> POST */
    for (k = 0; k < 4; k++) {
        static const char *const L[4] = {"PRE", "INS", "MIX", "POST"};
        int32_t nw = (box_w - 36) / 4;
        int32_t nx = box_x + k * (nw + 12);
        int active = (k == 0 || k == 3) ? !part_off(ti) : on;
        uint16_t nbg = active ? T_RAISE : T_BG;
        cv_rrect(nx, 52, nw, 56, 4, nbg, T_SURF);
        cv_text_in(nx + 4, 58, nw - 8, &AF_S, L[k], active ? T_TEXT : T_DIM, nbg);
        if (k == 1) str_cpy(b, N_ITYPE[ty], sizeof b);
        else if (k == 2) { fmt_int(b, (mix * 100 + 63) / 127); str_cpy(b + str_len(b), "%", 2); }
        else if (k == 3) str_cpy(b, dj ? (dj < 0 ? "LPF" : "HPF") : "OUT", sizeof b);
        else { b[0] = 'T'; b[1] = (char)('1' + ti); b[2] = 0; }
        cv_text_in(nx + 4, 82, nw - 8, &AF_S, b, active ? c : T_DIM, nbg);
        if (k < 3) {
            int32_t ax0 = nx + nw + 2, ax1 = nx + nw + 10, ay = 80;
            cv_line(ax0, ay, ax1, ay, active ? T_THEME : T_DIM);
            cv_pset(ax1 - 1, ay - 1, active ? T_THEME : T_DIM);
            cv_pset(ax1 - 1, ay + 1, active ? T_THEME : T_DIM);
            if (active && ((fr % 3u) == (uint32_t)k))
                cv_rect(ax0 + 2, ay - 2, 4, 5, T_ACCENT);
        }
    }

    /* 3 Parameter Bars (A / B / C) */
    for (k = 0; k < 3; k++) {
        int32_t ry = 118 + k * 42;
        int32_t bw_p = box_w - 168;
        int32_t bw = clamp(vals[k] * bw_p / 127, 3, bw_p);
        const char *lbl = (ty > 0 && ty < IT_N)
            ? ins_desc(ty, (uint32_t)k)->label : (k == 0 ? "PARAM A" : k == 1 ? "PARAM B" : "PARAM C");
        cv_rrect(box_x, ry, box_w, 34, 4, T_BG, T_SURF);
        cv_text_on(box_x + 10, ry + CAP_IN(S, 34), &AF_S, lbl, T_MID, T_BG);
        cv_rect(box_x + 104, ry + 13, bw_p, 8, T_RAISE);
        cv_rect(box_x + 104, ry + 13, bw, 8, on ? c : T_MID);
        fmt_int(b, vals[k]);
        cv_text_r(box_x + box_w - 10, ry + CAP_IN(S, 34), &AF_S, b, T_TEXT, T_BG);
    }

    /* v5.52 Preview Card: #60 IT_DISPR group delay | #61 IT_DYNEQ 8-band GR | Caravel DJ Filter */
    {
        int32_t fy = 248, fh = h - fy - 12;
        int32_t c_top = fy + 34, c_bot = fy + fh - 12, c_h = c_bot - c_top;
        cv_rrect(box_x, fy, box_w, fh, 5, T_BG, T_SURF);
        if (ty == IT_DISPR) {
            float fc = 0.0f, r = 0.0f;
            uint32_t stages = 4u;
            float taus[48], pk_ms = 0.0f;
            int32_t i, px0 = box_x + 14, py0 = c_bot - 2;
            ul_dispr_params_from_abc(pa, pb, pc, (float)FS, &fc, &r, &stages);
            for (i = 0; i < 48; i++) {
                float u = (float)i / 47.0f;
                float fq = 60.0f * fm_exp2f(u * 8.0588937f); /* 60 Hz .. 16 kHz */
                float gd = ul_dispr_group_delay_ms(fc, r, stages, fq, (float)FS);
                taus[i] = gd;
                if (gd > pk_ms) pk_ms = gd;
            }
            cv_text_on(box_x + 10, fy + 8, &AF_S, "DISPR GROUP DELAY", c, T_BG);
            str_cpy(b, "PK ", sizeof b);
            fmt_int(b + 3, (int32_t)(pk_ms + 0.5f));
            str_cpy(b + str_len(b), "ms ", sizeof b - str_len(b));
            fmt_int(b + str_len(b), (int32_t)stages);
            str_cpy(b + str_len(b), "ST", sizeof b - str_len(b));
            cv_text_r(box_x + box_w - 10, fy + 8, &AF_S, b, T_TEXT, T_BG);
            if (c_h >= 24 && pk_ms > 0.01f) {
                float inv_pk = 1.0f / pk_ms;
                cv_line(box_x + 10, c_bot, box_x + box_w - 10, c_bot, T_RAISE);
                for (i = 0; i < 48; i++) {
                    int32_t x = box_x + 14 + (i * (box_w - 28)) / 47;
                    int32_t y = c_bot - 2 - (int32_t)(taus[i] * inv_pk * (float)(c_h - 8));
                    y = clamp(y, c_top + 4, c_bot - 2);
                    if (i > 0) cv_line_t(px0, py0, x, y, on ? c : T_MID, 2);
                    px0 = x;
                    py0 = y;
                }
            }
        } else if (ty == IT_DYNEQ) {
            float gr_db[UL_DYNEQ_BANDS];
            uint8_t act_mask = 0u;
            uint32_t si = (uint32_t)(clamp(slot_idx, 0, 2)) * NTRK + ti;
            int32_t bw_all = box_w - 28;
            int32_t slot_w = bw_all / (int32_t)UL_DYNEQ_BANDS;
            float fc = 250.0f * fm_exp2f((float)clamp(pb, 0, 127) * (4.5849625f / 127.0f));
            ul_dyneq_get_telemetry(si, gr_db, &act_mask);
            cv_text_on(box_x + 10, fy + 8, &AF_S, "DYNEQ 8-BAND GR", c, T_BG);
            fmt_int(b, (int32_t)(fc + 0.5f));
            str_cpy(b + str_len(b), "Hz", sizeof b - str_len(b));
            cv_text_r(box_x + box_w - 10, fy + 8, &AF_S, b, act_mask ? T_ACCENT : T_DIM, T_BG);
            if (c_h >= 24) {
                cv_line(box_x + 10, c_top + 4, box_x + box_w - 10, c_top + 4, T_RAISE);
                for (k = 0; k < (int32_t)UL_DYNEQ_BANDS; k++) {
                    int32_t bx = box_x + 14 + k * slot_w + 3;
                    int32_t bar_w = slot_w > 8 ? slot_w - 6 : 4;
                    int32_t bar_h = clamp((int32_t)((-gr_db[k] / 12.0f) * (float)(c_h - 8)), 0, c_h - 8);
                    cv_rect(bx, c_top + 4, bar_w, c_h - 8, T_RAISE);
                    if (bar_h > 0)
                        cv_rect(bx, c_top + 4, bar_w, bar_h, (act_mask & (1u << k)) ? T_ACCENT : c);
                }
            }
        } else {
            int32_t c_top_f = c_top, c_bot_f = c_bot;
            int32_t cut_px = (dj < 0) ? (box_x + 14 + ((64 + dj) * (box_w - 28)) / 64)
                           : (dj > 0) ? (box_x + 14 + (dj * (box_w - 28)) / 63)
                           : (box_x + box_w / 2);
            int32_t prev_x = box_x + 14, prev_y = c_top_f + 6, i;
            cv_text_on(box_x + 10, fy + 8, &AF_S, "CARAVEL DJ FILT", dj ? T_ACCENT : T_MID, T_BG);
            if (dj == 0) str_cpy(b, "FLAT", sizeof b);
            else if (dj < 0) { str_cpy(b, "LP ", sizeof b); fmt_int(b + 3, (-dj * 100 + 32) / 64); str_cpy(b + str_len(b), "%", 2); }
            else { str_cpy(b, "HP ", sizeof b); fmt_int(b + 3, (dj * 100 + 31) / 63); str_cpy(b + str_len(b), "%", 2); }
            cv_text_r(box_x + box_w - 10, fy + 8, &AF_S, b, dj ? T_TEXT : T_DIM, T_BG);
            if (c_h >= 24) {
                cv_line(box_x + 10, c_bot_f, box_x + box_w - 10, c_bot_f, T_RAISE);
                for (i = 0; i <= 32; i++) {
                    int32_t x = box_x + 14 + (i * (box_w - 28)) / 32;
                    int32_t drop = 0;
                    if (dj < 0 && x > cut_px) drop = ((x - cut_px) * (c_h - 8)) / 96;
                    else if (dj > 0 && x < cut_px) drop = ((cut_px - x) * (c_h - 8)) / 96;
                    int32_t y = clamp(c_top_f + 6 + drop, c_top_f + 4, c_bot_f - 2);
                    if (i > 0) cv_line_t(prev_x, prev_y, x, y, dj ? T_ACCENT : c, 2);
                    prev_x = x;
                    prev_y = y;
                }
            }
        }
    }
}

static void cext_draw_left_hd(const track_t *t, uint16_t c, int32_t w, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    const cext_cfg_t *cfg = &cext_cfg[ti];
    const cext_st_t *st = &cext_st[ti];
    const cext_st_t *sst = (cfg->src > 0u && cfg->src <= NTRK) ? &cext_st[cfg->src - 1u] : st;
    static const char *const DEG[6] = {"R", "3", "5", "7", "9", "13"};
    int32_t nshow = 4 + (int32_t)(cfg->ext % 3u);
    int32_t box_x = 14, box_w = w - 28;
    int32_t plot_y = 52, box_h = h - 134, k;
    char b[32];

    cv_text_on(14, 10, &AF_M, "CHORD EXTENDER", T_THEME, T_SURF);
    cv_rrect(w - 114, 9, 100, 26, 4, cfg->src ? T_ACCENT : T_RAISE, T_SURF);
    cv_text_in(w - 114, 9 + CAP_IN(S, 26), 100, &AF_S, N_CEXT[cfg->ext % 3u],
               cfg->src ? T_INK : T_TEXT, cfg->src ? T_ACCENT : T_RAISE);
    cv_rect(14, 44, box_w, 1, T_RAISE);

    if (box_h < 60) box_h = 60;
    cv_rrect(box_x, plot_y, box_w, box_h, 6, T_BG, T_SURF);
    for (k = 0; k < 6; k++) {
        int32_t col_w = (box_w - 20) / 6;
        int32_t bx = box_x + 12 + k * col_w;
        int on = (k < nshow) && (cfg->src != 0u);
        int lit = on && ((k >= 3 && (uint32_t)(k - 3) < st->nactive) || (k < 3 && sst->det_valid));
        uint16_t bg = lit ? T_ACCENT : on ? c : T_RAISE;
        uint16_t fg = lit ? T_INK : on ? T_INK : T_TEXT;
        int32_t bh = 36 + k * ((box_h - 60) / 6);
        int32_t by = plot_y + box_h - 12 - bh;
        cv_rrect(bx, by, col_w - 8, bh, 4, bg, T_BG);
        cv_text_in(bx, by + 8, col_w - 8, &AF_S, DEG[k], fg, bg);
    }

    {
        int32_t ky = plot_y + box_h + 10;
        cv_rrect(box_x, ky, box_w, 34, 4, T_BG, T_SURF);
        str_cpy(b, "SRC:", sizeof b);
        str_cpy(b + 4, N_CSRC[cfg->src % 5u], sizeof b - 4);
        if (sst->det_valid) {
            str_cpy(b + str_len(b), " ", sizeof b - str_len(b));
            str_cpy(b + str_len(b), N_NOTE[sst->det_root % 12u], sizeof b - str_len(b));
            str_cpy(b + str_len(b), sst->det_minor ? "m" : "", sizeof b - str_len(b));
        }
        cv_text_on(box_x + 10, ky + CAP_IN(S, 34), &AF_S, b, cfg->src ? T_TEXT : T_DIM, T_BG);
        cv_text_r(box_x + box_w - 10, ky + CAP_IN(S, 34), &AF_S, N_CMODE[cfg->mode & 1u], T_ACCENT, T_BG);
    }

    if (cfg->oct > 0) {
        str_cpy(b, "OCT +", sizeof b);
        fmt_int(b + 5, cfg->oct);
    } else {
        str_cpy(b, "OCT ", sizeof b);
        fmt_int(b + 4, cfg->oct);
    }
    cv_text_on(14, h - 30, &AF_S, b, T_MID, T_SURF);
    str_cpy(b, "VOICES ", sizeof b);
    fmt_int(b + 7, (int32_t)st->nactive);
    cv_text_r(w - 14, h - 30, &AF_S, b, T_TEXT, T_SURF);
}

static void cext_draw_right_hd(const track_t *t, uint16_t c, int32_t w, int32_t h)
{
    static const uint8_t BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
    uint32_t ti = trk_index(t) % NTRK, i;
    const cext_cfg_t *cfg = &cext_cfg[ti];
    const cext_st_t *st = &cext_st[ti];
    int32_t box_x = 14, box_w = w - 28;
    int32_t kh = h - 156;
    char b[28];

    cv_text_on(14, 10, &AF_M, "VOICING KEYBOARD MATRIX", T_THEME, T_SURF);
    cv_text_r(w - 14, 12, &AF_S, N_CSRC[cfg->src % 5u], cfg->src ? T_ACCENT : T_DIM, T_SURF);
    cv_rect(14, 44, box_w, 1, T_RAISE);

    if (kh < 60) kh = 60;
    cv_rrect(box_x, 52, box_w, kh, 6, T_BG, T_SURF);
    for (i = 0u; i < 12u; i++) {
        int32_t kw = (box_w - 20) / 12;
        int32_t kx = box_x + 12 + (int32_t)i * kw;
        int is_ext = 0;
        uint32_t j;
        for (j = 0u; j < st->nactive; j++)
            if ((st->active[j] % 12u) == i) is_ext = 1;
        {
            uint16_t col = is_ext ? T_ACCENT : BLACK[i] ? T_RAISE : c;
            cv_rrect(kx, BLACK[i] ? 64 : 96, kw - 6, clamp(kh - 56, 40, 140), 3, col, T_BG);
        }
    }

    {
        int32_t cy = h - 94;
        cv_rrect(box_x, cy, box_w, 82, 5, T_BG, T_SURF);
        str_cpy(b, "EXT ", sizeof b);
        str_cpy(b + 4, N_CEXT[cfg->ext % 3u], sizeof b - 4);
        cv_text_on(box_x + 10, cy + 12, &AF_S, b, T_TEXT, T_BG);
        cv_text_r(box_x + box_w - 10, cy + 12, &AF_S, N_CMODE[cfg->mode & 1u], T_ACCENT, T_BG);
        str_cpy(b, "ACTIVE NOTES ", sizeof b);
        fmt_int(b + 13, (int32_t)st->nactive);
        cv_text_on(box_x + 10, cy + 48, &AF_S, b, T_MID, T_BG);
    }
}

#endif /* UNLEASHED_CARAVEL_UI_H */
