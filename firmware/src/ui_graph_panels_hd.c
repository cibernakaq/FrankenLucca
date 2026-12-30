/* SPDX-License-Identifier: GPL-3.0-only */
/* Extracted from ui_graph.c (Ola R6): right-side HD panel drawers (480x360/800x600). */
#ifndef FL_UI_GRAPH_PANELS_HD_C
#define FL_UI_GRAPH_PANELS_HD_C

static void fx_flow_arrow_r(int32_t x0, int32_t x1, int32_t y, uint16_t col)
{
    if (x1 <= x0 + 2) return;
    cv_rect(x0, y, x1 - x0 - 2, 2, col);
    cv_rect(x1 - 3, y - 1, 2, 4, col);
    cv_rect(x1 - 1, y, 2, 2, col);
}

static void draw_graph_fx_chain_480(const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    uint16_t tc = T_TRK(ti);
    const ul_ins2_cfg_t *c2 = &ul_ext.ins2[ti];
    const ul_ins2_cfg_t *c3 = &ul_ins3[ti];
    int32_t ins1_ty = clamp(t->p[P_ITYPE], 0, IT_N - 1);
    int32_t ins1_mix = clamp(t->p[P_IMIX], 0, 127);
    int32_t ins2_ty = clamp((int32_t)c2->type, 0, IT_N - 1);
    int32_t ins2_mix = clamp((int32_t)c2->mix, 0, 127);
    int32_t ins3_ty = clamp((int32_t)c3->type, 0, IT_N - 1);
    int32_t ins3_mix = clamp((int32_t)c3->mix, 0, 127);
    int ins1_on = ins1_ty > 0 && ins1_mix > 0;
    int ins2_on = ins2_ty > 0 && ins2_mix > 0;
    int ins3_on = ins3_ty > 0 && ins3_mix > 0;
    int32_t sl_mode = clamp(t->p[P_SLCR], 0, 2);
    int32_t voc_mix = clamp((int32_t)ul_voc_cfg[ti].mix, 0, 100);
    int slvc_on = sl_mode > 0 || voc_mix > 0;
    int ethr = (perf_act & PF_BIT(PF_ETHR)) != 0u;
    int rthr = (perf_act & PF_BIT(PF_RTHR)) != 0u;
    int32_t dist_v = clamp(t->p[P_DIST], 0, 127);
    int32_t chor_v = clamp(t->p[P_CHOR], 0, 127);
    int32_t dly_v = ethr ? 127 : clamp(t->p[P_DLY], 0, 127);
    int32_t rev_v = rthr ? 127 : clamp(t->p[P_REV], 0, 127);
    int afb_on = afb_cfg.on && afb_cfg.amt > 0;
    int32_t comp_mode = clamp(song.g[G_DRLVL], 0, 5);
    int32_t duck_amt = clamp(song.g[G_DRREV], 0, 127);
    int32_t duck_pct = (duck_amt * 100 + 63) / 127;
    int32_t duck_gain_pct = clamp((ul_duck_gain * 100 + 16384) / 32768, 0, 100);
    int duck_dip = ul_duck_gain < 32000;
    int lim_act = ul_mlim.on && ul_mlim.s8 > 0;
    int comp_act = comp_mode > 0 && ul_mc.gr16 > 64;
    uint32_t act_stages = (uint32_t)ins1_on + (uint32_t)ins2_on + (uint32_t)ins3_on + (uint32_t)slvc_on +
                          (chor_v > 0) + (dly_v > 0) + (rev_v > 0) + (afb_on ? 1u : 0u);
    char b[36], num[12];
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t iw = pw - (hd ? 24 : 20), px0 = hd ? 12 : 10;
    int32_t cg = hd ? 12 : 9, cw = (iw - 3 * cg) / 4;
    int32_t r1_y = hd ? 42 : 26, r1_h = hd ? 80 : 44;
    int32_t r2_y = hd ? 138 : 82, r2_h = hd ? 84 : 48;
    int32_t r3_y = hd ? 238 : 144, r3_h = hd ? 88 : 52;
    int32_t k;

    /* Header */
    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "FX SIGNAL CHAIN", T_THEME, T_SURF);
    str_cpy(b, "T", sizeof b); b[1] = (char)('1' + ti); b[2] = ' '; b[3] = 0;
    str_cpy(b + 3, part_off(ti) ? "OFF" : "ACTIVE", sizeof b - 3);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, b, part_off(ti) ? T_DIM : T_ACCENT, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    /* Row 1: OSC -> INS1 -> INS2 -> INS3 */
    for (k = 0; k < 4; k++) {
        int32_t nx = px0 + k * (cw + cg);
        int on = (k == 0) ? !part_off(ti) : (k == 1) ? ins1_on : (k == 2) ? ins2_on : ins3_on;
        uint16_t nbg = on ? T_RAISE : T_BG;
        uint16_t nlbl = on ? ((k == 0) ? tc : c) : T_DIM;
        const char *top_t = (k == 0) ? "OSC" : (k == 1) ? "INS1" : (k == 2) ? "INS2" : "INS3";
        const char *mid_t;
        cv_rrect(nx, r1_y, cw, r1_h, 4, nbg, T_SURF);
        cv_text_in(nx + 2, r1_y + (hd ? 6 : 3), cw - 4, &AF_S, top_t, nlbl, nbg);
        if (k == 0) {
            mid_t = eng_abbr(ENGINES[t->eng_req % NENGINES]->name);
            fmt_int(num, (dist_v * 100 + 63) / 127);
            str_cpy(b, "D:", sizeof b);
            str_cpy(b + 2, num, sizeof b - 2);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        } else {
            int32_t ty = (k == 1) ? ins1_ty : (k == 2) ? ins2_ty : ins3_ty;
            int32_t mx = (k == 1) ? ins1_mix : (k == 2) ? ins2_mix : ins3_mix;
            mid_t = N_ITYPE[ty];
            if (on) {
                fmt_int(b, (mx * 100 + 63) / 127);
                str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
            } else {
                str_cpy(b, "BYP", sizeof b);
            }
        }
        cv_free_text(nx + 4, r1_y + (hd ? 29 : 17), &AF_S, mid_t, on ? T_TEXT : T_DIM, nbg, cw - 8);
        cv_text_in(nx + 2, r1_y + r1_h - (hd ? 24 : 14), cw - 4, &AF_S, b, on ? T_MID : T_DIM, nbg);
        if (k < 3)
            fx_flow_arrow_r(nx + cw + 1, nx + cw + cg - 1, r1_y + r1_h / 2, on ? T_THEME : T_DIM);
    }

    /* Serpentine connector: INS3 -> SL/VC */
    if (!part_off(ti) && act_stages > 0u && song.playing) {
        uint32_t ph = (ui.frame / 2u) % 3u;
        int32_t px = px0 + cw + 2 + (int32_t)ph * (cw + cg);
        cv_rect(px, r1_y + r1_h / 2 - 2, 4, 4, T_ACCENT);
    }
    {
        int32_t x_r = px0 + 3 * (cw + cg) + cw / 2;
        int32_t x_l = px0 + cw / 2;
        int32_t ym = (r1_y + r1_h + r2_y) / 2;
        cv_rect(x_r, r1_y + r1_h, 2, ym - (r1_y + r1_h) + 1, ins3_on ? T_THEME : T_DIM);
        cv_rect(x_l, ym, x_r - x_l + 2, 1, (ins1_on || ins2_on || ins3_on) ? T_THEME : T_DIM);
        cv_rect(x_l, ym + 1, 2, r2_y - ym - 1, slvc_on ? T_THEME : T_MID);
    }

    /* Row 2: SL/VC -> CHOR -> DLY -> REV */
    for (k = 0; k < 4; k++) {
        int32_t nx = px0 + k * (cw + cg);
        int32_t sv = (k == 0) ? (voc_mix ? voc_mix * 127 / 100 : (sl_mode ? clamp(t->p[P_SLDEPTH], 0, 127) : 0))
                   : (k == 1) ? chor_v : (k == 2) ? dly_v : rev_v;
        int on = (k == 0) ? slvc_on : (sv > 0);
        int hot = (k == 2 && ethr) || (k == 3 && rthr);
        uint16_t nbg = on ? T_RAISE : T_BG;
        uint16_t ncol = hot ? T_ACCENT : on ? c : T_DIM;
        const char *top_t = (k == 0) ? "SL/VC" : (k == 1) ? "CHOR" : (k == 2) ? "DLY" : "REV";
        int32_t bar_w_max = cw - 10;
        int32_t bw = sv ? clamp(sv * bar_w_max / 127, 2, bar_w_max) : 0;
        cv_rrect(nx, r2_y, cw, r2_h, 4, nbg, T_SURF);
        cv_text_in(nx + 2, r2_y + (hd ? 6 : 3), cw - 4, &AF_S, top_t, on ? ncol : T_DIM, nbg);
        if (k == 0) {
            str_cpy(b, (sl_mode && voc_mix) ? "SL+VC" : sl_mode ? N_SLCR[sl_mode] : voc_mix ? "VOC" : "OFF", sizeof b);
        } else if (hot) {
            str_cpy(b, "THRW", sizeof b);
        } else {
            fmt_int(b, (sv * 100 + 63) / 127);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        }
        cv_text_in(nx + 2, r2_y + (hd ? 32 : 18), cw - 4, &AF_S, b, hot ? T_ACCENT : on ? T_TEXT : T_DIM, nbg);
        cv_rect(nx + 5, r2_y + r2_h - (hd ? 16 : 13), bar_w_max, hd ? 8 : 6, T_SURF);
        if (bw > 0)
            cv_rect(nx + 5, r2_y + r2_h - (hd ? 16 : 13), bw, hd ? 8 : 6, ncol);
        if (k < 3)
            fx_flow_arrow_r(nx + cw + 1, nx + cw + cg - 1, r2_y + r2_h / 2, on ? ncol : T_DIM);
    }

    /* Serpentine connector: REV -> AFTER */
    {
        int32_t x_r = px0 + 3 * (cw + cg) + cw / 2;
        int32_t x_l = px0 + (hd ? 84 : 48);
        int32_t ym = (r2_y + r2_h + r3_y) / 2;
        cv_rect(x_r, r2_y + r2_h, 2, ym - (r2_y + r2_h) + 1, rev_v ? T_THEME : T_DIM);
        cv_rect(x_l, ym, x_r - x_l + 2, 1, (rev_v || dly_v || chor_v) ? T_THEME : T_DIM);
        cv_rect(x_l, ym + 1, 2, r3_y - ym - 1, afb_on ? T_THEME : T_MID);
    }

    /* Row 3: AFTER -> MST */
    {
        int32_t aw = hd ? 168 : 96;
        int32_t mw_box = iw - aw - (hd ? 24 : 16);
        int32_t mx0 = px0 + iw - mw_box;
        uint16_t abg = afb_on ? T_RAISE : T_BG;
        int32_t bar_w_a = aw - 14;
        int32_t abw = afb_on ? clamp((int32_t)afb_cfg.amt * bar_w_a / 127, 4, bar_w_a) : 0;
        cv_rrect(px0, r3_y, aw, r3_h, 4, abg, T_SURF);
        cv_text_on(px0 + 7, r3_y + (hd ? 6 : 4), &AF_S, "AFTER", afb_on ? c : T_MID, abg);
        cv_text_r(px0 + aw - 7, r3_y + (hd ? 6 : 4), &AF_S, afb_on ? "ON" : "OFF", afb_on ? T_ACCENT : T_DIM, abg);
        if (afb_on) {
            fmt_int(b, (int32_t)afb_cfg.time);
            str_cpy(b + str_len(b), "s  ", sizeof b - str_len(b));
            fmt_int(b + str_len(b), ((int32_t)afb_cfg.amt * 100 + 63) / 127);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        } else {
            str_cpy(b, "BYPASS", sizeof b);
        }
        cv_text_on(px0 + 7, r3_y + (hd ? 34 : 19), &AF_S, b, afb_on ? T_TEXT : T_DIM, abg);
        cv_rect(px0 + 7, r3_y + r3_h - (hd ? 18 : 15), bar_w_a, hd ? 9 : 7, T_SURF);
        if (abw > 0)
            cv_rect(px0 + 7, r3_y + r3_h - (hd ? 18 : 15), abw, hd ? 9 : 7, c);

        fx_flow_arrow_r(px0 + aw + 2, mx0 - 2, r3_y + r3_h / 2, afb_on ? T_THEME : T_MID);

        {
            int mst_hot = comp_mode > 0 || duck_amt > 0 || perf_act != 0u;
            uint16_t mbg = mst_hot ? T_RAISE : T_BG;
            int32_t gr_bar = clamp((100 - duck_gain_pct) + (ul_mlim.s8 * 3) + (ul_mc.gr16 >> 7), 0, 100);
            int32_t bar_w_m = mw_box - 14;
            int32_t mbw = gr_bar ? clamp(gr_bar * bar_w_m / 100, 3, bar_w_m) : 0;
            cv_rrect(mx0, r3_y, mw_box, r3_h, 4, mbg, T_SURF);
            cv_text_on(mx0 + 7, r3_y + (hd ? 6 : 4), &AF_S, "MST", mst_hot ? T_THEME : T_MID, mbg);
            cv_text_r(mx0 + mw_box - 7, r3_y + (hd ? 6 : 4), &AF_S, N_MCOMP[comp_mode],
                      comp_act ? T_ACCENT : comp_mode ? T_TEXT : T_DIM, mbg);
            str_cpy(b, "DK ", sizeof b);
            fmt_int(b + 3, duck_pct);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
            cv_text_on(mx0 + 7, r3_y + (hd ? 34 : 19), &AF_S, b, duck_amt ? T_TEXT : T_DIM, mbg);
            cv_text_r(mx0 + mw_box - 7, r3_y + (hd ? 34 : 19), &AF_S,
                      lim_act ? "LIM" : duck_dip ? "DUCK" : comp_act ? "GR" : "OK",
                      (lim_act || duck_dip) ? T_ACCENT : T_MID, mbg);
            cv_rect(mx0 + 7, r3_y + r3_h - (hd ? 18 : 15), bar_w_m, hd ? 9 : 7, T_SURF);
            if (mbw > 0)
                cv_rect(mx0 + 7, r3_y + r3_h - (hd ? 18 : 15), mbw, hd ? 9 : 7, (lim_act || duck_dip) ? T_ACCENT : T_THEME);
        }
    }

    /* Bottom Status Strip */
    if (h >= 232) {
        int32_t sy = hd ? (h - 68) : 202, sh = hd ? 56 : 32;
        int32_t row2_y = sy + (hd ? 30 : 17);
        cv_rrect(px0, sy, iw, sh, 4, T_BG, T_SURF);
        str_cpy(b, "STAGES: ", sizeof b);
        fmt_int(b + 8, (int32_t)act_stages);
        str_cpy(b + str_len(b), "/8", sizeof b - str_len(b));
        cv_text_on(px0 + 8, sy + (hd ? 6 : 3), &AF_S, b, act_stages ? T_TEXT : T_MID, T_BG);
        cv_text_r(px0 + iw - 8, sy + (hd ? 6 : 3), &AF_S, perf_act ? "PFX ON" : "PFX IDLE", perf_act ? T_ACCENT : T_DIM, T_BG);

        str_cpy(b, "DUCK GAIN ", sizeof b);
        fmt_int(b + 10, duck_gain_pct);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(px0 + 8, row2_y, &AF_S, b, duck_dip ? T_ACCENT : T_MID, T_BG);
        cv_text_r(px0 + iw - 8, row2_y, &AF_S, ul_mlim.on ? (lim_act ? "LIM ACT" : "LIM RDY") : "LIM OFF",
                  lim_act ? T_ACCENT : ul_mlim.on ? T_TEXT : T_DIM, T_BG);
    }
}

static void graph_fx_chorus_480(uint16_t c)
{
    int32_t h = (int32_t)graph_h(), pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t rate = clamp(song.g[G_CRATE], 0, 127);
    int32_t depth = clamp(song.g[G_CDEPTH], 0, 127);
    int32_t bbd_on = ul_ext.bbd_on != 0u;
    int32_t plot_y = hd ? 42 : 24, plot_h = h - plot_y - (hd ? 38 : 24);
    int32_t cy = plot_y + plot_h / 2, amp = (plot_h - (hd ? 28 : 16)) / 2;
    uint32_t fr = ui.frame / 2u;
    uint32_t spd = 1u + (uint32_t)rate / 18u;
    int32_t x, pyl = cy, pyr = cy, trace_w = iw - 8;
    int32_t bw = hd ? 86 : 58, bh = hd ? 24 : 15;
    char b[24];

    cv_text_on(px0, hd ? 10 : 4, hd ? &AF_M : &AF_S, "BBD STEREO CHORUS", T_THEME, T_SURF);
    cv_rrect(pw - px0 - bw, hd ? 9 : 3, bw, bh, 3, bbd_on ? T_ACCENT : T_RAISE, T_SURF);
    cv_text_in(pw - px0 - bw, (hd ? 9 : 3) + (bh - AF_S.h) / 2, bw, &AF_S, bbd_on ? "BBD ON" : "CLEAN",
               bbd_on ? T_INK : T_TEXT, bbd_on ? T_ACCENT : T_RAISE);

    cv_rrect(px0, plot_y, iw, plot_h, 4, T_BG, T_SURF);
    cv_rect(px0 + 4, cy, trace_w, 1, T_RAISE);
    if (amp < 8) amp = 8;
    {
        int32_t cur_a = depth ? (amp * (10 + depth * 90 / 127)) / 100 : 0;
        uint32_t anim = (depth > 0 && rate > 0 && song.playing) ? (fr * spd * 9u) : 0u;
        for (x = 0; x < trace_w; x += 2) {
            uint32_t ph = ((uint32_t)x * 24u * 212u / (uint32_t)trace_w + anim) << 22;
            int32_t yl = clamp(cy - (sine_i(ph) * cur_a) / 32768, plot_y + 4, plot_y + plot_h - 4);
            int32_t yr = clamp(cy - (sine_i(ph + 0x40000000u) * cur_a) / 32768, plot_y + 4, plot_y + plot_h - 4);
            if (x > 0) {
                cv_line_t(px0 + 4 + x - 2, pyl, px0 + 4 + x, yl, c, 2);
                cv_line(px0 + 4 + x - 2, pyr, px0 + 4 + x, yr, T_ACCENT);
            }
            pyl = yl;
            pyr = yr;
        }
    }
    cv_text_on(px0 + 8, plot_y + 6, &AF_S, "L 0 DEG", c, T_BG);
    cv_text_r(px0 + iw - 8, plot_y + 6, &AF_S, "R 90 DEG", T_ACCENT, T_BG);

    str_cpy(b, "RATE ", sizeof b);
    fmt_int(b + 5, rate);
    cv_text_on(px0, h - (hd ? 28 : 18), &AF_S, b, T_MID, T_SURF);
    str_cpy(b, "DEPTH ", sizeof b);
    fmt_int(b + 6, (depth * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(pw - px0, h - (hd ? 28 : 18), &AF_S, b, T_TEXT, T_SURF);
}

static void graph_fx_mifx_480(uint16_t c)
{
    int32_t h = (int32_t)graph_h();
    int32_t pitch, dens, pos, frz, plot_y = 24, plot_h = h - 48;
    uint32_t fr = ui.frame / 2u, i;
    char b[24];

    mifx_ensure_defaults();
    pitch = (int32_t)mifx.pitch;
    dens = (int32_t)mifx.dens;
    pos = (int32_t)mifx.pos;
    frz = mifx.freeze != 0u;

    cv_text_on(10, 4, &AF_S, "MI CLOUDS / BEADS", T_THEME, T_SURF);
    cv_rrect(176, 3, 54, 15, 3, frz ? T_ACCENT : T_RAISE, T_SURF);
    cv_text_in(176, 4, 54, &AF_S, frz ? "FREEZE" : "LIVE", frz ? T_INK : T_TEXT, frz ? T_ACCENT : T_RAISE);

    cv_rrect(10, plot_y, 220, plot_h, 4, T_BG, T_SURF);
    {
        int32_t rx = 18 + (pos * 204) / 127;
        int32_t ngrains = 6 + (dens * 22) / 127;
        int32_t cy = plot_y + plot_h / 2 - (pitch * (plot_h / 3)) / 24;
        cv_rect(14, plot_y + plot_h / 2, 212, 1, T_RAISE);
        cv_rect(clamp(rx, 16, 222), plot_y + 5, 2, plot_h - 10, frz ? T_ACCENT : c);
        for (i = 0u; i < (uint32_t)ngrains; i++) {
            uint32_t seed = (frz ? 0x1357u : (fr * 7u)) + i * 2654435761u;
            int32_t jx = (int32_t)((seed >> 16) % 76u) - 38;
            int32_t jy = (int32_t)((seed >> 8) % (uint32_t)(plot_h - 24)) - (plot_h - 24) / 2;
            int32_t gx = clamp(rx + jx, 16, 222);
            int32_t gy = clamp(cy + jy / 2, plot_y + 8, plot_y + plot_h - 10);
            int32_t gw = 4 + (int32_t)((seed >> 4) % 8u);
            cv_rrect(gx, gy, gw, 4, 1, (i & 3u) == 0u ? T_ACCENT : c, T_BG);
            if (frz && (i & 3u) == 1u) {
                cv_rect(gx - 1, gy + 1, gw + 2, 1, T_TEXT);
                cv_rect(gx + gw / 2, gy - 2, 1, 7, T_TEXT);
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
    cv_text_on(10, h - 18, &AF_S, b, T_MID, T_SURF);

    str_cpy(b, "DENS ", sizeof b);
    fmt_int(b + 5, (dens * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%  POS ", sizeof b - str_len(b));
    fmt_int(b + str_len(b), (pos * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(230, h - 18, &AF_S, b, T_TEXT, T_SURF);
}

static void graph_fx_dly_480(uint16_t c)
{
    int32_t h = (int32_t)graph_h(), pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    uint32_t ti_idx = (uint32_t)clamp(song.g[G_DTIME], 0, (int32_t)NELEM(N_DTIME) - 1);
    int32_t fb = clamp(song.g[G_DFDBK], 0, 120);
    int32_t col = clamp(song.g[G_DCOLOR], 0, 127);
    int32_t mix = clamp(song.g[G_DMIX], 0, 127);
    int32_t plot_y = hd ? 42 : 24, plot_h = h - plot_y - (hd ? 38 : 24);
    int32_t bot = plot_y + plot_h - (hd ? 12 : 8);
    uint32_t fr = ui.frame / 2u;
    int32_t i, px = px0 + 8, py = bot;
    int32_t bw_b = hd ? 84 : 54, bh_b = hd ? 24 : 15;
    char b[28];

    cv_text_on(px0, hd ? 10 : 4, hd ? &AF_M : &AF_S, "PING-PONG DELAY", T_THEME, T_SURF);
    cv_rrect(pw - px0 - bw_b, hd ? 9 : 3, bw_b, bh_b, 3, mix ? T_THEME : T_RAISE, T_SURF);
    cv_text_in(pw - px0 - bw_b, (hd ? 9 : 3) + (bh_b - AF_S.h) / 2, bw_b, &AF_S, N_DTIME[ti_idx],
               mix ? T_INK : T_TEXT, mix ? T_THEME : T_RAISE);

    cv_rrect(px0, plot_y, iw, plot_h, 4, T_BG, T_SURF);
    cv_rect(px0 + 4, bot, iw - 8, 1, T_RAISE);
    {
        int32_t max_h = plot_h - (hd ? 32 : 24);
        int32_t amp = mix ? (max_h * (20 + mix * 80 / 127)) / 100 : 4;
        uint32_t active_tap = (mix > 0 && song.playing) ? ((fr / 3u) % 8u) : 99u;
        int32_t step_x = (iw - 20) / 8, tap_w = hd ? 26 : 14;
        for (i = 0; i < 8; i++) {
            int32_t tx = px0 + 10 + i * step_x + (step_x - tap_w) / 2;
            int32_t th = amp;
            int32_t k;
            for (k = 0; k < i; k++)
                th = (th * (15 + fb * 78 / 120)) / 100;
            th = clamp(th, 4, max_h);
            {
                uint16_t bar_c = ((uint32_t)i == active_tap) ? T_ACCENT : (mix == 0) ? T_DIM : (i & 1) ? c : T_THEME;
                cv_rrect(tx, bot - th, tap_w, th, 2, bar_c, T_BG);
            }
        }
        /* Color LP cutoff overlay curve */
        for (i = 0; i <= 24; i++) {
            int32_t cx = px0 + 8 + (i * (iw - 16)) / 24;
            int32_t cut_i = 4 + (col * 18) / 127;
            int32_t att = (i > cut_i) ? (i - cut_i) * (max_h - 10) / 14 : 0;
            int32_t cy = clamp(plot_y + 14 + att, plot_y + 10, bot - 4);
            if (i > 0)
                cv_line(px, py, cx, cy, T_MID);
            px = cx;
            py = cy;
        }
    }

    str_cpy(b, "FB ", sizeof b);
    fmt_int(b + 3, (fb * 100 + 60) / 120);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_on(px0, h - (hd ? 28 : 18), &AF_S, b, T_MID, T_SURF);

    str_cpy(b, "COL ", sizeof b);
    fmt_int(b + 4, (col * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%  MIX ", sizeof b - str_len(b));
    fmt_int(b + str_len(b), (mix * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(pw - px0, h - (hd ? 28 : 18), &AF_S, b, T_TEXT, T_SURF);
}

static void graph_fx_qgdly_480(uint16_t c)
{
    int32_t h = (int32_t)graph_h();
    int32_t mode = qgd_mode();
    int32_t pitch = qgd_pitch();
    int32_t spray = qgd_spray();
    int32_t wide = qgd_wide();
    int32_t plot_y = 24, plot_h = h - 48, cy = plot_y + plot_h / 2;
    uint32_t fr = ui.frame / 2u, i;
    char b[24];

    cv_text_on(10, 4, &AF_S, "GAMMAWAVE DLY 2", T_THEME, T_SURF);
    cv_rrect(170, 3, 60, 15, 3, T_ACCENT, T_SURF);
    cv_text_in(170, 4, 60, &AF_S, N_QGDMODE[mode & 3], T_INK, T_ACCENT);

    cv_rrect(10, plot_y, 220, plot_h, 4, T_BG, T_SURF);
    cv_rect(14, cy, 212, 1, T_RAISE);
    cv_rect(120, plot_y + 5, 1, plot_h - 10, T_RAISE);
    {
        int32_t spread_x = 18 + (wide * 82) / 127;
        int32_t py_shift = -(pitch * (plot_h / 3)) / 12;
        for (i = 0u; i < 10u; i++) {
            uint32_t ph = ((fr * 2u + i * 5u) & 31u);
            int32_t side = (i & 1u) ? 1 : -1;
            int32_t px = 120 + side * ((spread_x * (int32_t)(10u - i)) / 10);
            int32_t jx = (int32_t)(((fr * 5u + i * 19u) & 15u) - 8u) * spray / 127;
            int32_t py = cy + py_shift * (int32_t)(i + 1u) / 10 + ((sine_i((ph + i) << 27) * (plot_h / 5)) >> 15);
            int32_t rad = clamp(10 - (int32_t)i, 3, 10);
            cv_rrect(clamp(px + jx - rad / 2, 16, 218), clamp(py - rad / 2, plot_y + 6, plot_y + plot_h - 12),
                     rad, rad, 2, (i & 1u) ? T_ACCENT : c, T_BG);
        }
    }
    cv_text_on(16, plot_y + 4, &AF_S, "L", T_MID, T_BG);
    cv_text_r(224, plot_y + 4, &AF_S, "R", T_MID, T_BG);

    if (pitch > 0) {
        str_cpy(b, "PITCH +", sizeof b);
        fmt_int(b + 7, pitch);
    } else {
        str_cpy(b, "PITCH ", sizeof b);
        fmt_int(b + 6, pitch);
    }
    str_cpy(b + str_len(b), "st", sizeof b - str_len(b));
    cv_text_on(10, h - 18, &AF_S, b, T_MID, T_SURF);

    str_cpy(b, "SP ", sizeof b);
    fmt_int(b + 3, (spray * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%  WD ", sizeof b - str_len(b));
    fmt_int(b + str_len(b), (wide * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(230, h - 18, &AF_S, b, T_TEXT, T_SURF);
}

static void graph_fx_reverb_480(uint16_t c)
{
    int32_t h = (int32_t)graph_h(), pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    uint32_t rtype = (uint32_t)clamp(song.g[G_RTYPE], 0, (int32_t)NELEM(N_RTYPE) - 1);
    int32_t rsize = clamp(song.g[G_RSIZE], 0, 127);
    int32_t rdamp = clamp(song.g[G_RDAMP], 0, 127);
    int32_t plot_y = hd ? 42 : 24, plot_h = h - plot_y - (hd ? 38 : 24);
    int32_t bot = plot_y + plot_h - (hd ? 12 : 8);
    uint32_t fr = ui.frame / 2u;
    int32_t i, bw_b = hd ? 92 : 60, bh_b = hd ? 24 : 15;
    char b[28];

    cv_text_on(px0, hd ? 10 : 4, hd ? &AF_M : &AF_S, "REVERB SPECTROGRAPH", T_THEME, T_SURF);
    cv_rrect(pw - px0 - bw_b, hd ? 9 : 3, bw_b, bh_b, 3, T_ACCENT, T_SURF);
    cv_text_in(pw - px0 - bw_b, (hd ? 9 : 3) + (bh_b - AF_S.h) / 2, bw_b, &AF_S, N_RTYPE[rtype], T_INK, T_ACCENT);

    cv_rrect(px0, plot_y, iw, plot_h, 4, T_BG, T_SURF);
    cv_rect(px0 + 4, bot, iw - 8, 1, T_RAISE);
    {
        int32_t max_h = plot_h - (hd ? 28 : 22);
        int32_t bar_span = iw - 18;
        int32_t step_x = bar_span / 16, bar_w = hd ? 15 : 9;
        int32_t decay_w = (bar_span / 4) + (rsize * (bar_span * 3 / 4)) / 127;
        int32_t scan_i = (rsize > 0 && song.playing) ? (int32_t)((fr / 2u) % 16u) : -1;
        for (i = 0; i < 16; i++) {
            int32_t bx = px0 + 9 + i * step_x;
            int32_t dist = i * step_x;
            int32_t env = dist < decay_w ? ((decay_w - dist) * max_h) / decay_w : 2;
            int32_t hf_cut = (i * rdamp * max_h) / (127 * 22);
            int32_t bh = clamp(env - hf_cut, 4, max_h);
            uint16_t col = (i == scan_i) ? T_ACCENT : (rtype >= 6u && (i & 3) == 2) ? T_ACCENT : (i < 5) ? T_THEME : c;
            cv_rrect(bx, bot - bh, bar_w, bh, 2, col, T_BG);
        }
    }

    str_cpy(b, "SIZE ", sizeof b);
    fmt_int(b + 5, (rsize * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_on(px0, h - (hd ? 28 : 18), &AF_S, b, T_MID, T_SURF);

    str_cpy(b, "DAMP ", sizeof b);
    fmt_int(b + 5, (rdamp * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%  LO ", sizeof b - str_len(b));
    fmt_int(b + str_len(b), ul_ext.rev_locut);
    cv_text_r(pw - px0, h - (hd ? 28 : 18), &AF_S, b, T_TEXT, T_SURF);
}

static void graph_fx_after_480(uint16_t c)
{
    int32_t h = (int32_t)graph_h();
    int32_t on, tm, amt, damp;
    int32_t plot_y = 24, plot_h = h - 48, cy = plot_y + plot_h / 2;
    uint32_t fr = ui.frame / 2u;
    int32_t i, px = 16, py = cy;
    char b[24];

    afb_ensure_defaults();
    on = afb_cfg.on != 0u;
    tm = clamp((int32_t)afb_cfg.time, 10, 60);
    amt = clamp((int32_t)afb_cfg.amt, 0, 127);
    damp = clamp((int32_t)afb_cfg.damp, 0, 127);

    cv_text_on(10, 4, &AF_S, "AFTERBURNER FDN", T_THEME, T_SURF);
    cv_rrect(176, 3, 54, 15, 3, on ? T_ACCENT : T_RAISE, T_SURF);
    cv_text_in(176, 4, 54, &AF_S, on ? "ACTIVE" : "OFF", on ? T_INK : T_TEXT, on ? T_ACCENT : T_RAISE);

    cv_rrect(10, plot_y, 220, plot_h, 4, T_BG, T_SURF);
    cv_rect(14, cy, 212, 1, T_RAISE);
    {
        int32_t max_amp = (plot_h - 18) / 2;
        int active = on && (amt > 0);
        int32_t amp = active ? clamp((max_amp * (25 + amt * 75 / 127)) / 100, 6, max_amp) : 0;
        uint32_t ph_off = (active && song.playing) ? (fr * 6u) : 0u;
        for (i = 0; i <= 32; i++) {
            int32_t xx = 16 + (i * 208) / 32;
            int32_t env = amp ? (amp * (65 - i * (120 - tm) / 80)) / 65 : 0;
            int32_t wv = env ? ((sine_i(((uint32_t)i * 22u + ph_off) << 24) * env) / 32768) : 0;
            int32_t yy = clamp(cy - wv, plot_y + 6, plot_y + plot_h - 6);
            if (i > 0)
                cv_line_t(px, py, xx, yy, active ? c : T_DIM, 2);
            if ((i & 3) == 1 && active) {
                int32_t sy = clamp(cy + (wv / 2) - damp / 10, plot_y + 8, plot_y + plot_h - 8);
                cv_rrect(xx - 2, sy - 2, 4, 4, 1, T_ACCENT, T_BG);
            }
            px = xx;
            py = yy;
        }
    }

    str_cpy(b, "TAIL ", sizeof b);
    fmt_int(b + 5, tm);
    str_cpy(b + str_len(b), "s", sizeof b - str_len(b));
    cv_text_on(10, h - 18, &AF_S, b, T_MID, T_SURF);

    str_cpy(b, "AMT ", sizeof b);
    fmt_int(b + 4, (amt * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%  DMP ", sizeof b - str_len(b));
    fmt_int(b + str_len(b), (damp * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(230, h - 18, &AF_S, b, T_TEXT, T_SURF);
}

static void graph_cext_480(const track_t *t, uint16_t c)
{
    int32_t h = (int32_t)graph_h();
    uint32_t ti = trk_index(t) % NTRK;
    const cext_cfg_t *cfg = &cext_cfg[ti];
    const cext_st_t *st = &cext_st[ti];
    const cext_st_t *sst = (cfg->src > 0u && cfg->src <= NTRK) ? &cext_st[cfg->src - 1u] : st;
    static const char *const DEG[6] = {"R", "3", "5", "7", "9", "13"};
    int32_t nshow = 4 + (int32_t)(cfg->ext % 3u);
    int32_t plot_y = 24, box_h = h - 72, k;
    char b[24];

    cv_text_on(10, 4, &AF_S, "CHORD EXTENDER", T_THEME, T_SURF);
    cv_rrect(176, 3, 54, 15, 3, cfg->src ? T_ACCENT : T_RAISE, T_SURF);
    cv_text_in(176, 4, 54, &AF_S, N_CEXT[cfg->ext % 3u], cfg->src ? T_INK : T_TEXT, cfg->src ? T_ACCENT : T_RAISE);

    cv_rrect(10, plot_y, 220, box_h, 4, T_BG, T_SURF);
    for (k = 0; k < 6; k++) {
        int32_t bx = 18 + k * 34;
        int on = (k < nshow) && (cfg->src != 0u);
        int lit = on && ((k >= 3 && (uint32_t)(k - 3) < st->nactive) || (k < 3 && sst->det_valid));
        uint16_t bg = lit ? T_ACCENT : on ? c : T_RAISE;
        uint16_t fg = lit ? T_INK : on ? T_INK : T_TEXT;
        int32_t bh = 18 + k * ((box_h - 36) / 6);
        int32_t by = plot_y + box_h - 8 - bh;
        cv_rrect(bx, by, 26, bh, 3, bg, T_BG);
        cv_text_in(bx, by + 4, 26, &AF_S, DEG[k], fg, bg);
    }

    /* Mini status bar */
    {
        int32_t ky = plot_y + box_h + 6;
        cv_rrect(10, ky, 220, 20, 3, T_BG, T_SURF);
        str_cpy(b, "SRC:", sizeof b);
        str_cpy(b + 4, N_CSRC[cfg->src % 5u], sizeof b - 4);
        if (sst->det_valid) {
            str_cpy(b + str_len(b), " ", sizeof b - str_len(b));
            str_cpy(b + str_len(b), N_NOTE[sst->det_root % 12u], sizeof b - str_len(b));
            str_cpy(b + str_len(b), sst->det_minor ? "m" : "", sizeof b - str_len(b));
        }
        cv_text_on(16, ky + 3, &AF_S, b, cfg->src ? T_TEXT : T_DIM, T_BG);
        cv_text_r(224, ky + 3, &AF_S, N_CMODE[cfg->mode & 1u], T_ACCENT, T_BG);
    }

    if (cfg->oct > 0) {
        str_cpy(b, "OCT +", sizeof b);
        fmt_int(b + 5, cfg->oct);
    } else {
        str_cpy(b, "OCT ", sizeof b);
        fmt_int(b + 4, cfg->oct);
    }
    cv_text_on(10, h - 18, &AF_S, b, T_MID, T_SURF);
    str_cpy(b, "VOICES ", sizeof b);
    fmt_int(b + 7, (int32_t)st->nactive);
    cv_text_r(230, h - 18, &AF_S, b, T_TEXT, T_SURF);
}

static void draw_graph_ins_right_480(int slot_idx, int32_t ty, int32_t pa, int32_t pb, int32_t pc, int32_t mix,
                                     const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    int32_t dj = clamp((int32_t)crv_filt[ti], -64, 63);
    int on = (ty > 0 && mix > 0);
    uint32_t fr = ui.frame / 2u;
    int32_t k, vals[3] = {pa, pb, pc};
    char b[28];

    ty = clamp(ty, 0, IT_N - 1);
    cv_text_on(10, 6, &AF_S, "INSERT RACK FLOW", T_THEME, T_SURF);
    str_cpy(b, "SLOT ", sizeof b);
    fmt_int(b + 5, clamp(slot_idx, 0, 2) + 1);
    cv_text_r(228, 6, &AF_S, b, on ? c : T_MID, T_SURF);
    cv_rect(10, 21, 220, 1, T_RAISE);

    /* Animated flow diagram: PRE -> INS -> WET/DRY -> POST */
    for (k = 0; k < 4; k++) {
        static const char *const L[4] = {"PRE", "INS", "MIX", "POST"};
        int32_t nx = 10 + k * 57;
        int active = (k == 0 || k == 3) ? !part_off(ti) : on;
        uint16_t nbg = active ? T_RAISE : T_BG;
        cv_rrect(nx, 28, 48, 38, 3, nbg, T_SURF);
        cv_text_in(nx + 2, 31, 44, &AF_S, L[k], active ? T_TEXT : T_DIM, nbg);
        if (k == 1) str_cpy(b, N_ITYPE[ty], sizeof b);
        else if (k == 2) { fmt_int(b, (mix * 100 + 63) / 127); str_cpy(b + str_len(b), "%", 2); }
        else if (k == 3) str_cpy(b, dj ? (dj < 0 ? "LPF" : "HPF") : "OUT", sizeof b);
        else { b[0] = 'T'; b[1] = (char)('1' + ti); b[2] = 0; }
        cv_text_in(nx + 2, 47, 44, &AF_S, b, active ? c : T_DIM, nbg);
        if (k < 3) {
            fx_flow_arrow_r(nx + 49, nx + 56, 46, active ? T_THEME : T_DIM);
            if (active && ((fr % 3u) == (uint32_t)k))
                cv_rect(nx + 50, 44, 3, 5, T_ACCENT);
        }
    }

    /* 3 Parameter Bars (A / B / C) */
    for (k = 0; k < 3; k++) {
        int32_t ry = 76 + k * 28;
        int32_t bw = clamp(vals[k] * 102 / 127, 2, 102);
        const char *lbl = (slot_idx == 0 && ty > 0 && ty < (int32_t)NELEM(INS_DESC) + 1 && ty <= 27)
            ? INS_DESC[ty - 1][k].label : (k == 0 ? "PARAM A" : k == 1 ? "PARAM B" : "PARAM C");
        if (ry + 22 > h - 34) break;
        cv_rrect(10, ry, 220, 22, 3, T_BG, T_SURF);
        cv_text_on(16, ry + 4, &AF_S, lbl, T_MID, T_BG);
        cv_rect(76, ry + 8, 104, 6, T_RAISE);
        cv_rect(76, ry + 8, bw, 6, on ? c : T_MID);
        fmt_int(b, vals[k]);
        cv_text_r(224, ry + 4, &AF_S, b, T_TEXT, T_BG);
    }

    cv_rrect(10, h - 32, 220, 24, 3, T_BG, T_SURF);
    cv_text_on(16, h - 27, &AF_S, "DJ FILT", dj ? T_ACCENT : T_MID, T_BG);
    if (dj == 0) str_cpy(b, "FLAT", sizeof b);
    else if (dj < 0) { str_cpy(b, "LP ", sizeof b); fmt_int(b + 3, (-dj * 100 + 32) / 64); str_cpy(b + str_len(b), "%", 2); }
    else { str_cpy(b, "HP ", sizeof b); fmt_int(b + 3, (dj * 100 + 31) / 63); str_cpy(b + str_len(b), "%", 2); }
    cv_text_r(224, h - 27, &AF_S, b, dj ? T_TEXT : T_DIM, T_BG);
}

static void draw_graph_vocod_right_480(const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    const ul_voc_trk_t *vc = &ul_voc_cfg[ti];
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t src_i = clamp((int32_t)vc->src, 0, VOC_SRC_N - 1);
    int has_file_deck = (vc->src == VOC_FILE && h >= 170);
    int32_t foot_h = hd ? 56 : 34;
    int32_t deck_h = hd ? 44 : 28;
    int32_t plot_y = hd ? 42 : 26;
    int32_t plot_bot = has_file_deck ? (h - foot_h - deck_h - (hd ? 18 : 14)) : (h - foot_h - (hd ? 14 : 12));
    int32_t plot_h = plot_bot - plot_y;
    int32_t bot = plot_y + plot_h - 6;
    int active = (vc->src != VOC_OFF);
    int muted = ((vc->flags & VOC_F_MUTE_MOD) != 0u);
    uint16_t car_col = c ? c : T_THEME;
    int32_t i;
    char b[36];
    if (plot_h < 36) plot_h = 36;

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "20-BAND MOD vs CARRIER", T_THEME, T_SURF);
    {
        const char *src_lbl = (vc->src == VOC_EXT && !ul_voc_ext_active_frames) ? "EXT(DRY)" : ul_voc_src_names[src_i];
        cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, src_lbl, vc->src ? T_ACCENT : T_DIM, T_SURF);
    }
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    cv_rrect(px0, plot_y, iw, plot_h, 4, T_BG, T_SURF);
    {
        int32_t ph = plot_h - (hd ? 18 : 14);
        int32_t band_step = (iw - 14) / 20;
        int32_t bar_w = hd ? 7 : 4;
        int32_t bx0 = px0 + (iw - 20 * band_step) / 2;
        float f_ctr = 9.5f + ((float)vc->formant / 50.0f) * 7.5f;
        int32_t f_px = clamp(bx0 + (int32_t)(f_ctr * (float)band_step), px0 + 6, px0 + iw - 6);
        int32_t prev_fx = bx0 + bar_w, prev_fy = bot;
        int32_t pk = clamp((int32_t)ul_voc_telem[ti], 0, 32767);
        int has_bands = 0;
        int32_t scan_b = (active && (pk > 0 || song.playing) && song.playing) ? (int32_t)((ui.frame / 2u) % 20u) : -1;
        for (i = 0; i < 20; i++) {
            if (ul_voc_mod_bands[ti][i] || ul_voc_car_bands[ti][i]) { has_bands = 1; break; }
        }
        cv_rect(px0 + 4, plot_y + ph / 2 + 4, iw - 8, 1, T_RAISE);
        cv_rect(f_px, plot_y + 4, 1, ph, T_DIM);
        for (i = 0; i < 20; i++) {
            int32_t bx = bx0 + i * band_step;
            int32_t mod_l = 0, car_l = 0;
            int is_scan = (i == scan_b);
            if (active && has_bands) {
                mod_l = clamp((int32_t)ul_voc_mod_bands[ti][i], 0, 127);
                car_l = clamp((int32_t)ul_voc_car_bands[ti][i], 0, 127);
            } else if (active && pk > 0) {
                float d0 = ((float)i - f_ctr) * 0.25f;
                int32_t bell = clamp((int32_t)(fm_expf(-d0 * d0) * 100.0f) + 20, 20, 120);
                int32_t base_e = clamp((pk * 80 / 32767), 12, 114);
                mod_l = clamp((base_e * bell) / 120 + (int32_t)vc->mix / 6, 4, 120);
                car_l = clamp((mod_l * (55 + (int32_t)vc->release / 3)) / 100, 4, 120);
            }
            int32_t mh = mod_l ? clamp(mod_l * ph / 127, 2, ph) : 2;
            int32_t ch = car_l ? clamp(car_l * ph / 127, 2, ph) : 2;
            float d = ((float)i - f_ctr) * 0.25f;
            float bell = fm_expf(-d * d);
            int32_t fx = bx + bar_w;
            int32_t fy = clamp(bot - (int32_t)(bell * (float)(ph - 4)), plot_y + 4, bot);
            cv_rect(bx, bot - mh, bar_w, mh, (active && mod_l) ? (is_scan ? T_TEXT : (muted ? T_MID : T_ACCENT)) : T_DIM);
            cv_rect(bx + bar_w, bot - ch, bar_w, ch, (active && car_l) ? (is_scan ? T_ACCENT : car_col) : T_RAISE);
            if (i > 0)
                cv_line(prev_fx, prev_fy, fx, fy, T_THEME);
            prev_fx = fx;
            prev_fy = fy;
        }
    }

    if (has_file_deck) {
        int32_t dy = h - foot_h - deck_h - (hd ? 12 : 12);
        cv_rrect(px0, dy, iw, deck_h, 3, T_BG, T_SURF);
        if (ul_voc_file.loaded) {
            str_cpy(b, ul_voc_file.fmt_tag[0] ? ul_voc_file.fmt_tag : "AUD", 5);
            str_cpy(b + str_len(b), " ", 2);
            str_cpy(b + str_len(b), ul_voc_file.name, sizeof b - str_len(b));
            cv_text_fit(px0 + 8, dy + (hd ? 6 : 3), &AF_S, b, T_TEXT, T_BG, iw - (hd ? 96 : 74));
            str_cpy(b, ul_voc_file.playing ? "PLAY" : "STOP", sizeof b);
            if (ul_voc_file.loop) str_cpy(b + str_len(b), " LP", sizeof b - str_len(b));
            cv_text_r(pw - px0 - 6, dy + (hd ? 6 : 3), &AF_S, b, ul_voc_file.playing ? T_ACCENT : T_MID, T_BG);
        } else {
            cv_text_fit(px0 + 8, dy + (hd ? 6 : 3), &AF_S, "NO FILE LOADED", T_DIM, T_BG, iw - (hd ? 96 : 74));
            cv_text_r(pw - px0 - 6, dy + (hd ? 6 : 3), &AF_S, "EMPTY", T_DIM, T_BG);
        }
        cv_rrect(px0 + 8, dy + (hd ? 30 : 18), iw - 16, hd ? 7 : 5, 2, T_RAISE, T_BG);
        if (ul_voc_file.loaded && ul_voc_file.len > 0u) {
            int32_t bw_p = iw - 16;
            int32_t cpx = clamp((int32_t)(((uint64_t)ul_voc_file.pos * (uint64_t)bw_p) / ul_voc_file.len), 2, bw_p);
            cv_rrect(px0 + 8, dy + (hd ? 30 : 18), cpx, hd ? 7 : 5, 2, ul_voc_file.playing ? T_ACCENT : T_THEME, T_RAISE);
            cv_rect(px0 + 8 + cpx - 1, dy + (hd ? 27 : 16), 2, hd ? 13 : 9, T_TEXT);
        }
    }

    {
        int32_t fy = h - foot_h - (hd ? 8 : 8);
        int32_t r1 = fy + (hd ? 6 : 4), r2 = fy + (hd ? 30 : 19);
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        cv_text_on(px0 + 8, r1, &AF_S, "MOD:ACC", T_ACCENT, T_BG);
        cv_text_in(px0 + iw / 3, r1, iw / 3, &AF_S, "CAR:THM", car_col, T_BG);
        cv_text_r(pw - px0 - 6, r1, &AF_S, muted ? "MUTE:ON" : "MUTE:OFF", muted ? T_WARN : T_DIM, T_BG);

        str_cpy(b, "GAIN ", sizeof b);
        if (vc->mod_gain > 0) { str_cpy(b + 5, "+", sizeof b - 5); fmt_int(b + 6, vc->mod_gain); }
        else fmt_int(b + 5, vc->mod_gain);
        cv_text_on(px0 + 8, r2, &AF_S, b, vc->mod_gain ? T_TEXT : T_MID, T_BG);

        str_cpy(b, "FRM ", sizeof b);
        if (vc->formant > 0) { str_cpy(b + 4, "+", sizeof b - 4); fmt_int(b + 5, vc->formant); }
        else fmt_int(b + 4, vc->formant);
        cv_text_in(px0 + iw / 3, r2, iw / 3, &AF_S, b, vc->formant ? T_ACCENT : T_MID, T_BG);

        str_cpy(b, "MIX ", sizeof b);
        fmt_int(b + 4, vc->mix);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_r(pw - px0 - 6, r2, &AF_S, b, T_TEXT, T_BG);
    }
}

static void draw_graph_chorus_right_480(uint16_t c, int32_t h)
{
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t rate = clamp(song.g[G_CRATE], 0, 127);
    int32_t depth = clamp(song.g[G_CDEPTH], 0, 127);
    int32_t bbd_on = ul_ext.bbd_on != 0u;
    int32_t hiss = clamp((int32_t)ul_ext.bbd_hiss, 0, 127);
    int32_t foot_h = hd ? 56 : 34, by = hd ? 42 : 28;
    int32_t box_h = h - by - foot_h - (hd ? 18 : 16);
    int32_t cx = pw / 2, cy = by + box_h / 2, rad = clamp((box_h - 24) / 2, 20, hd ? 120 : 56);
    uint32_t fr = ui.frame / 2u, i;
    char b[24];

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "BBD VECTOR & HISS", T_THEME, T_SURF);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, bbd_on ? "ANALOG BBD" : "DIGITAL", bbd_on ? T_ACCENT : T_MID, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
    cv_rect(px0 + 4, cy, iw - 8, 1, T_RAISE);
    cv_rect(cx, by + 4, 1, box_h - 8, T_RAISE);
    {
        int32_t scale_r = depth ? clamp((rad * (25 + depth * 75 / 127)) / 100, 8, rad) : 4;
        uint32_t anim = (depth > 0 && rate > 0 && song.playing) ? (fr * (1u + (uint32_t)rate / 16u) * 0x04000000u) : 0u;
        int32_t px = cx + scale_r, py = cy;
        for (i = 1u; i <= 24u; i++) {
            uint32_t th = i * (0xFFFFFFFFu / 24u) + anim;
            int32_t nx = cx + ((sine_i(th + 0x40000000u) * scale_r) >> 15);
            int32_t ny = cy + ((sine_i(th + ((uint32_t)depth << 22)) * scale_r) >> 15);
            cv_line_t(px, py, nx, ny, (i & 1u) ? c : T_ACCENT, 2);
            px = nx;
            py = ny;
        }
    }

    {
        int32_t fy = h - foot_h - (hd ? 8 : 8);
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "BBD NOISE ", sizeof b);
        fmt_int(b + 10, (hiss * 100 + 63) / 127);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(px0 + 8, fy + (hd ? 6 : 5), &AF_S, b, bbd_on ? T_ACCENT : T_MID, T_BG);
        cv_rect(px0 + 8, fy + foot_h - (hd ? 18 : 12), iw - 16, hd ? 8 : 6, T_RAISE);
        if (hiss > 0)
            cv_rect(px0 + 8, fy + foot_h - (hd ? 18 : 12), clamp(hiss * (iw - 16) / 127, 4, iw - 16),
                    hd ? 8 : 6, bbd_on ? T_ACCENT : T_MID);
    }
}

static void draw_graph_mifx_right_480(uint16_t c, int32_t h)
{
    int32_t pitch, dens, pos, frz, i;
    int32_t buf_y = 32, buf_h = h - 92;
    uint32_t fr = ui.frame / 2u;
    char b[24];

    mifx_ensure_defaults();
    pitch = (int32_t)mifx.pitch;
    dens = (int32_t)mifx.dens;
    pos = (int32_t)mifx.pos;
    frz = mifx.freeze != 0u;

    cv_text_on(10, 6, &AF_S, "GRAIN BUFFER TIMELINE", T_THEME, T_SURF);
    cv_text_r(228, 6, &AF_S, frz ? "FROZEN" : "RECORDING", frz ? T_ACCENT : T_TEXT, T_SURF);
    cv_rect(10, 21, 220, 1, T_RAISE);

    cv_rrect(10, buf_y, 220, buf_h, 4, T_BG, T_SURF);
    {
        int32_t px = 16 + (pos * 204) / 127;
        for (i = 0; i < 40; i++) {
            int32_t x = 16 + i * 5;
            int32_t wv = ((sine_i(((uint32_t)i * 17u + (frz ? 0u : fr * 3u)) << 24) + 32768) * (buf_h - 24)) >> 16;
            cv_rect(x, buf_y + buf_h / 2 - wv / 2, 3, clamp(wv, 3, buf_h - 16), (abs(x - px) < 20) ? c : T_RAISE);
        }
        cv_rect(clamp(px, 16, 222), buf_y + 4, 3, buf_h - 8, T_ACCENT);
    }

    cv_rrect(10, h - 52, 220, 44, 3, T_BG, T_SURF);
    str_cpy(b, "PITCH SHIFT ", sizeof b);
    if (pitch > 0) { b[12] = '+'; fmt_int(b + 13, pitch); } else fmt_int(b + 12, pitch);
    str_cpy(b + str_len(b), " st", sizeof b - str_len(b));
    cv_text_on(16, h - 46, &AF_S, b, T_TEXT, T_BG);
    str_cpy(b, "DENSITY ", sizeof b);
    fmt_int(b + 8, (dens * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_on(16, h - 28, &AF_S, b, T_MID, T_BG);
    cv_text_r(224, h - 28, &AF_S, frz ? "BUFFER LOCK" : "STREAM", frz ? T_ACCENT : c, T_BG);
}

static void draw_graph_dly_right_480(uint16_t c, int32_t h)
{
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    uint32_t ti_idx = (uint32_t)clamp(song.g[G_DTIME], 0, (int32_t)NELEM(N_DTIME) - 1);
    int32_t fb = clamp(song.g[G_DFDBK], 0, 120);
    int32_t col = clamp(song.g[G_DCOLOR], 0, 127);
    int32_t mix = clamp(song.g[G_DMIX], 0, 127);
    int32_t foot_h = hd ? 66 : 48, by = hd ? 42 : 28;
    int32_t box_h = h - by - foot_h - (hd ? 18 : 16);
    int32_t bot = by + box_h - (hd ? 10 : 6);
    int32_t i, px = px0 + 8, py = bot;
    char b[28];

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "COLOR LP & FEEDBACK", T_THEME, T_SURF);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, N_DTIME[ti_idx], T_ACCENT, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
    cv_text_on(px0 + 8, by + 6, &AF_S, "LP COLOR RESPONSE", T_MID, T_BG);
    for (i = 0; i <= 26; i++) {
        int32_t x = px0 + 8 + (i * (iw - 16)) / 26;
        int32_t cut = 6 + (col * 18) / 127;
        int32_t att = (i > cut) ? (i - cut) * (box_h - (hd ? 48 : 32)) / 16 : 0;
        int32_t y = clamp(by + (hd ? 36 : 20) + att, by + (hd ? 36 : 20), bot);
        if (i > 0) cv_line_t(px, py, x, y, c, 2);
        px = x;
        py = y;
    }

    {
        int32_t fy = h - foot_h - 8;
        int32_t bx_f = px0 + (hd ? 98 : 72), bw_f = iw - (hd ? 110 : 82);
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "FDBK ", sizeof b);
        fmt_int(b + 5, (fb * 100 + 60) / 120);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(px0 + 8, fy + (hd ? 8 : 7), &AF_S, b, T_TEXT, T_BG);
        cv_rect(bx_f, fy + (hd ? 14 : 11), bw_f, hd ? 8 : 6, T_RAISE);
        cv_rect(bx_f, fy + (hd ? 14 : 11), clamp(fb * bw_f / 120, 3, bw_f), hd ? 8 : 6, fb > 105 ? T_ACCENT : c);

        str_cpy(b, "WET MIX ", sizeof b);
        fmt_int(b + 8, (mix * 100 + 63) / 127);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(px0 + 8, fy + (hd ? 36 : 27), &AF_S, b, T_MID, T_BG);
        cv_text_r(pw - px0 - 6, fy + (hd ? 36 : 27), &AF_S, song.g[G_SYNC] ? "SYNC" : "FREE", T_TEXT, T_BG);
    }
}

static void draw_graph_qgdly_right_480(uint16_t c, int32_t h)
{
    int32_t mode = qgd_mode();
    int32_t pitch = qgd_pitch();
    int32_t spray = qgd_spray();
    int32_t wide = qgd_wide();
    int32_t box_h = h - 76, cy = 28 + box_h / 2;
    uint32_t fr = ui.frame / 2u;
    int32_t i;
    char b[24];

    cv_text_on(10, 6, &AF_S, "PITCH GRAIN TAPS", T_THEME, T_SURF);
    cv_text_r(228, 6, &AF_S, N_QGDMODE[mode & 3], T_ACCENT, T_SURF);
    cv_rect(10, 21, 220, 1, T_RAISE);

    cv_rrect(10, 28, 220, box_h, 4, T_BG, T_SURF);
    cv_rect(120, 34, 1, box_h - 12, T_RAISE);
    for (i = 0; i < 8; i++) {
        int32_t ry = 36 + i * ((box_h - 16) / 8);
        int32_t span = 12 + ((wide * 88) / 127) * (8 - i) / 8;
        int32_t dir = (i & 1) ? 1 : -1;
        int32_t pulse = ((fr + (uint32_t)i) & 7u) == 0u;
        int32_t tx = 120 + dir * span;
        cv_rect(tx < 120 ? tx : 120, ry + 3, span, 2, T_RAISE);
        cv_rrect(clamp(tx - 4, 16, 216), ry, 8, 8, 2, pulse ? T_ACCENT : c, T_BG);
    }
    (void)cy;

    cv_rrect(10, h - 40, 220, 32, 3, T_BG, T_SURF);
    str_cpy(b, "PITCH ", sizeof b);
    if (pitch > 0) { b[6] = '+'; fmt_int(b + 7, pitch); } else fmt_int(b + 6, pitch);
    str_cpy(b + str_len(b), "st", sizeof b - str_len(b));
    cv_text_on(16, h - 32, &AF_S, b, T_TEXT, T_BG);
    str_cpy(b, "SPRAY ", sizeof b);
    fmt_int(b + 6, (spray * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(224, h - 32, &AF_S, b, T_ACCENT, T_BG);
}

static void draw_graph_dly3_right_480(uint16_t c, int32_t h)
{
    static const char *const HL[3] = {"HD1 1.00", "HD2 1.94", "HD3 2.91"};
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t mix = clamp(song.g[G_DMIX], 0, 127);
    int32_t fb = clamp(song.g[G_DFDBK], 0, 120);
#ifdef UNLEASHED_UL_GURU_B3_EXT_H
    uint32_t rm = ul_ext.duell_rsv[0] % (UL_RE201_NMODES + 1u);
    uint8_t mask = rm ? UL_RE201_MODE_MASK[rm - 1u] : 0u;
    const char *mn = rm ? N_UL_RE201_MODE[rm - 1u] : "OFF";
#else
    uint32_t rm = 0u;
    uint8_t mask = 0u;
    const char *mn = "OFF";
#endif
    int active = (rm != 0u && mix > 0);
    int32_t ry0 = hd ? 44 : 28, r_step = hd ? 38 : 24, r_h = hd ? 30 : 20;
    int32_t sat_y = ry0 + 3 * r_step + (hd ? 8 : 4);
    int32_t sat_h = h - sat_y - (hd ? 12 : 10);
    int32_t i, px = px0 + 8, py = sat_y + sat_h / 2;

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "TAPE HEADS & HYSTERESIS", T_THEME, T_SURF);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, active ? mn : "BYPASS", active ? T_ACCENT : T_DIM, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    for (i = 0; i < 3; i++) {
        int32_t ry = ry0 + i * r_step;
        int on = active && (((mask >> i) & 1u) != 0u);
        int32_t bar_x = px0 + (hd ? 116 : 78), bar_max = iw - (hd ? 126 : 90);
        int32_t amp = on ? clamp((mix * (bar_max - i * (bar_max / 6))) / 127 + (fb / 6), 16, bar_max) : 8;
        cv_rrect(px0, ry, iw, r_h, 3, T_BG, T_SURF);
        cv_text_on(px0 + 8, ry + (r_h - AF_S.h) / 2, &AF_S, HL[i], on ? T_TEXT : T_DIM, T_BG);
        cv_rect(bar_x, ry + (r_h - (hd ? 8 : 6)) / 2, bar_max, hd ? 8 : 6, T_RAISE);
        cv_rect(bar_x, ry + (r_h - (hd ? 8 : 6)) / 2, clamp(amp, 4, bar_max), hd ? 8 : 6, on ? c : T_MID);
    }

    if (sat_h >= 40) {
        cv_rrect(px0, sat_y, iw, sat_h, 4, T_BG, T_SURF);
        cv_text_on(px0 + 8, sat_y + 6, &AF_S, "MAGNETIC TAPE SAT", T_MID, T_BG);
        for (i = 0; i <= 24; i++) {
            int32_t x = px0 + 8 + (i * (iw - 16)) / 24;
            int32_t v = (i - 12) * 32768 / 12;
            int32_t s = (sine_i((uint32_t)(v / 2) << 16) * (sat_h / 2 - (hd ? 22 : 14))) >> 15;
            int32_t y = clamp(sat_y + sat_h / 2 + 8 - s, sat_y + (hd ? 28 : 18), sat_y + sat_h - 6);
            if (i > 0) cv_line_t(px, py, x, y, rm ? T_ACCENT : T_MID, 2);
            px = x;
            py = y;
        }
    }
}

static void draw_graph_reverb_right_480(uint16_t c, int32_t h)
{
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    uint32_t rtype = (uint32_t)clamp(song.g[G_RTYPE], 0, (int32_t)NELEM(N_RTYPE) - 1);
    int32_t rsize = clamp(song.g[G_RSIZE], 0, 127);
    int32_t rdamp = clamp(song.g[G_RDAMP], 0, 127);
    int32_t locut = clamp((int32_t)ul_ext.rev_locut, 0, 127);
    int32_t foot_h = hd ? 48 : 32, by = hd ? 42 : 28;
    int32_t box_h = h - by - foot_h - (hd ? 18 : 16);
    int32_t bot = by + box_h - (hd ? 12 : 8);
    int32_t i, px = px0 + 8, py = bot;
    char b[24];

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "REVERB EQ & EARLY TAPS", T_THEME, T_SURF);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, N_RTYPE[rtype], T_ACCENT, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
    for (i = 0; i <= 26; i++) {
        int32_t x = px0 + 8 + (i * (iw - 16)) / 26;
        int32_t lo_c = (locut * 8) / 127;
        int32_t hi_c = 12 + ((127 - rdamp) * 14) / 127;
        int32_t drop = (i < lo_c) ? (lo_c - i) * (hd ? 18 : 12) : (i > hi_c) ? (i - hi_c) * (hd ? 15 : 10) : 0;
        int32_t y = clamp(by + (hd ? 34 : 14) + drop, by + (hd ? 30 : 12), bot);
        if (i > 0) cv_line_t(px, py, x, y, c, 2);
        px = x;
        py = y;
    }
    cv_text_on(px0 + 8, by + 6, &AF_S, "HP LOCUT / HF DAMP", T_MID, T_BG);

    {
        int32_t fy = h - foot_h - 8;
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "DECAY ", sizeof b);
        fmt_int(b + 6, (rsize * 100 + 63) / 127);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
        str_cpy(b, "DAMP ", sizeof b);
        fmt_int(b + 5, (rdamp * 100 + 63) / 127);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_ACCENT, T_BG);
    }
}

static void ul_fmt_db10(char *dst, int32_t db10, int32_t floor10)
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

static void ul_draw_lufs_card_480(int32_t x, int32_t y, int32_t w, int32_t ch, uint16_t c)
{
    char bm[10], bs[10], bi[10], btp[10], bgr[10], row1[32], row2[32];
    int32_t m10 = -700, s10 = -700, i10 = -700, tp10 = -1200, gr10 = 0;
    int32_t hd_f = (AF_S.h >= 18);
    int32_t y1 = y + (ch >= 46 ? 5 : 2);
    int32_t y2 = y + (ch >= 46 ? 29 : (hd_f ? 20 : 18));
#ifdef UNLEASHED_UL_EBUR128_H
    if (ul_lufs_master.sample_rate) {
        m10  = (int32_t)(ul_lufs_master.momentary_lufs * 10.0f);
        s10  = (int32_t)(ul_lufs_master.short_term_lufs * 10.0f);
        i10  = (int32_t)(ul_lufs_master.integrated_lufs * 10.0f);
        tp10 = (int32_t)(ul_lufs_master.true_peak_db * 10.0f);
        gr10 = (int32_t)(ul_lufs_master.gr_db * 10.0f);
    }
#endif
    ul_fmt_db10(bm, m10, -695);
    ul_fmt_db10(bs, s10, -695);
    ul_fmt_db10(bi, i10, -695);
    ul_fmt_db10(btp, tp10, -1195);
    ul_fmt_db10(bgr, gr10, 0);

    cv_rrect(x, y, w, ch, 3, T_BG, T_SURF);
    str_cpy(row1, "M:", sizeof row1); str_cpy(row1 + str_len(row1), bm, sizeof row1 - str_len(row1));
    str_cpy(row1 + str_len(row1), " S:", sizeof row1 - str_len(row1)); str_cpy(row1 + str_len(row1), bs, sizeof row1 - str_len(row1));
    str_cpy(row1 + str_len(row1), " I:", sizeof row1 - str_len(row1)); str_cpy(row1 + str_len(row1), bi, sizeof row1 - str_len(row1));
    cv_text_on(x + 8, y1, &AF_S, row1, T_TEXT, T_BG);

    str_cpy(row2, "TP:", sizeof row2); str_cpy(row2 + str_len(row2), btp, sizeof row2 - str_len(row2));
    str_cpy(row2 + str_len(row2), " GR:", sizeof row2 - str_len(row2)); str_cpy(row2 + str_len(row2), bgr, sizeof row2 - str_len(row2));
    cv_text_r(x + w - 8, y1, &AF_S, row2, (tp10 > -10 || gr10 > 5) ? T_ACCENT : T_MID, T_BG);

    if (ch >= 34) {
        int32_t bw_l = (w - 24) / 2;
        int32_t lu_off = hd_f ? 52 : 36;
        int32_t gr_off = hd_f ? 34 : 24;
        int32_t bar_h = hd_f ? 7 : 5;
        int32_t bar_y = y2 + (AF_S.h - bar_h) / 2;
        int32_t bar_lw = bw_l - lu_off - 4;
        int32_t bar_rw = bw_l - gr_off - 4;
        int32_t m_fill = clamp((m10 + 600) * bar_lw / 600, 0, bar_lw);
        int32_t gr_fill = clamp(gr10 * bar_rw / 180, 0, bar_rw);
        if (bar_lw < 16) bar_lw = 16;
        if (bar_rw < 16) bar_rw = 16;
        cv_text_on(x + 8, y2, &AF_S, "LUFS", T_DIM, T_BG);
        cv_rect(x + 8 + lu_off, bar_y, bar_lw, bar_h, T_RAISE);
        if (m_fill > 0) cv_rect(x + 8 + lu_off, bar_y, clamp(m_fill, 2, bar_lw), bar_h, c);
        cv_text_on(x + 16 + bw_l, y2, &AF_S, "GR", T_DIM, T_BG);
        cv_rect(x + 16 + bw_l + gr_off, bar_y, bar_rw, bar_h, T_RAISE);
        if (gr_fill > 0) cv_rect(x + 16 + bw_l + gr_off, bar_y, clamp(gr_fill, 2, bar_rw), bar_h, T_ACCENT);
    }
}

static void draw_graph_after_right_480(uint16_t c, int32_t h)
{
    int32_t on, tm, amt, damp, i, box_h = h - 116, bot = 28 + box_h - 8;
    int32_t scan_i;
    uint32_t fr = ui.frame / 2u;
    char b[24];

    afb_ensure_defaults();
    on = afb_cfg.on != 0u;
    tm = clamp((int32_t)afb_cfg.time, 10, 60);
    amt = clamp((int32_t)afb_cfg.amt, 0, 127);
    damp = clamp((int32_t)afb_cfg.damp, 0, 127);
    scan_i = (on && amt > 0 && song.playing) ? (int32_t)(fr % 12u) : -1;

    cv_text_on(10, 6, &AF_S, "FDN TANK & LUFS", T_THEME, T_SURF);
    cv_text_r(228, 6, &AF_S, on ? "SHIMMER ON" : "BYPASS", on ? T_ACCENT : T_DIM, T_SURF);
    cv_rect(10, 21, 220, 1, T_RAISE);

    cv_rrect(10, 28, 220, box_h, 4, T_BG, T_SURF);
    for (i = 0; i < 12; i++) {
        int32_t bx = 18 + i * 17;
        int32_t bh = ((box_h - 22) * (64 - i * (65 - tm) / 14)) / 64;
        bh = clamp(bh - (i * damp / 36), 4, box_h - 18);
        cv_rrect(bx, bot - bh, 12, bh, 2, (i == scan_i || ((i & 3) == 3 && on)) ? T_ACCENT : on ? c : T_RAISE, T_BG);
    }

    ul_draw_lufs_card_480(10, h - 80, 220, 34, c);

    cv_rrect(10, h - 40, 220, 32, 3, T_BG, T_SURF);
    str_cpy(b, "TIME ", sizeof b);
    fmt_int(b + 5, tm);
    str_cpy(b + str_len(b), "s", sizeof b - str_len(b));
    cv_text_on(16, h - 32, &AF_S, b, T_TEXT, T_BG);
    str_cpy(b, "SEND ", sizeof b);
    fmt_int(b + 5, (amt * 100 + 63) / 127);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_r(224, h - 32, &AF_S, b, on ? T_ACCENT : T_DIM, T_BG);
}

static void draw_graph_master_right_480(const track_t *t, uint16_t c, int32_t h)
{
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t comp_mode = clamp(song.g[G_DRLVL], 0, 5);
    int32_t warm = clamp((int32_t)ul_ext.warm_amt, 0, 127);
    int32_t bmono = clamp((int32_t)ul_ext.bass_mono, 0, 127);
    int32_t duck = clamp(song.g[G_DRREV], 0, 127);
    int32_t lufs_h = hd ? 56 : 34, foot_h = hd ? 78 : 58, by = hd ? 42 : 28;
    int32_t curve_h = h - by - lufs_h - foot_h - (hd ? 28 : 22);
    int32_t cx = pw / 2, cy = by + curve_h / 2;
    int32_t i, px = px0 + 8, py = cy;
    char b[28];
    (void)t;

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "WARM / LUFS / LIMITER", T_THEME, T_SURF);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, N_MCOMP[comp_mode], comp_mode ? T_ACCENT : T_DIM, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    if (curve_h >= 40) {
        int32_t amp = (curve_h - (hd ? 28 : 18)) / 2;
        cv_rrect(px0, by, iw, curve_h, 4, T_BG, T_SURF);
        cv_rect(px0 + 6, cy, iw - 12, 1, T_RAISE);
        cv_rect(cx, by + 4, 1, curve_h - 8, T_RAISE);
        cv_text_on(px0 + 8, by + 6, &AF_S, "WARM SAT", warm ? T_ACCENT : T_MID, T_BG);
        for (i = 0; i <= 24; i++) {
            int32_t x = px0 + 8 + (i * (iw - 16)) / 24;
            int32_t v = (i - 12) * 32768 / 12;
            int32_t sat = (sine_i((uint32_t)(v / 2) << 16) * amp) >> 15;
            int32_t lin = (v * amp) >> 15;
            int32_t out = lin + ((sat - lin) * warm) / 127;
            int32_t y = clamp(cy - out, by + 6, by + curve_h - 6);
            if (i > 0) cv_line_t(px, py, x, y, warm ? T_ACCENT : c, 2);
            px = x;
            py = y;
        }
    }

    ul_draw_lufs_card_480(px0, h - foot_h - lufs_h - (hd ? 16 : 14), iw, lufs_h, c);

    {
        int32_t fy = h - foot_h - 8;
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "BMONO ", sizeof b);
        fmt_int(b + 6, bmono ? (bmono * 220 / 127 + 40) : 0);
        str_cpy(b + str_len(b), "Hz", sizeof b - str_len(b));
        cv_text_on(px0 + 8, fy + (hd ? 6 : 6), &AF_S, b, bmono ? T_TEXT : T_DIM, T_BG);
        cv_text_r(pw - px0 - 6, fy + (hd ? 6 : 6), &AF_S, ul_mlim.on ? "LIM ON" : "LIM OFF",
                  ul_mlim.on ? T_ACCENT : T_DIM, T_BG);

        /* Phase correlation bar (-1 .. +1) */
        {
            int32_t bar_y = fy + (hd ? 34 : 24), bar_w = iw - 16;
            int32_t corr_w = clamp((bmono ? 48 : 80) * bar_w / 208, 6, bar_w / 2 - 4);
            cv_rect(px0 + 8, bar_y, bar_w, hd ? 8 : 6, T_RAISE);
            cv_rect(cx, bar_y, corr_w, hd ? 8 : 6, c);
        }

        str_cpy(b, "COMP:", sizeof b);
        str_cpy(b + 5, N_MCOMP[comp_mode], sizeof b - 5);
        cv_text_on(px0 + 8, fy + foot_h - (hd ? 26 : 18), &AF_S, b, T_MID, T_BG);
        str_cpy(b, "DUCK ", sizeof b);
        fmt_int(b + 5, (duck * 100 + 63) / 127);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_r(pw - px0 - 6, fy + foot_h - (hd ? 26 : 18), &AF_S, b, duck ? T_ACCENT : T_DIM, T_BG);
    }
}

static void draw_graph_arp_right_480(const page_t *pg, const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    const ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
    const ul_arp_rt_t *ar = &ul_arp_rt[ti];
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t foot_h = hd ? 48 : 32, by = hd ? 42 : 28;
    int32_t box_h = h - by - foot_h - (hd ? 18 : 16);
    int32_t fy = h - foot_h - 8;
    uint32_t fr = ui.frame / 2u, i;
    char b[28];

    if (pg->graph == GR_ARP) {
        int32_t bot = by + box_h - 6;
        int32_t step_x = (iw - 16) / 8;
        cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "OCTAVE TRAIL & GATE", T_THEME, T_SURF);
        cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, N_AMODE[t->p[P_AMODE] % NELEM(N_AMODE)], T_ACCENT, T_SURF);
        cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);
        cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
        for (i = 0u; i < 8u; i++) {
            uint8_t hn = ar->hist_note[(ar->hist_w + 16u - 1u - i) & 15u];
            int32_t oct_r = clamp(t->p[P_AOCT], 1, 4);
            int arp_run = (song.playing || t->nheld > 0u || t->arp_note > 0u);
            int32_t nh = hn ? ((int32_t)(hn % 36u) * (box_h - 24)) / 36
                            : (int32_t)((i * 7u + (arp_run ? fr : 0u)) % (uint32_t)(box_h - 32));
            int32_t bx = px0 + 8 + (int32_t)i * step_x;
            int32_t bw = clamp(t->p[P_AGATE] * (step_x - 4) / 127, 4, step_x - 4);
            int32_t n_by = clamp(bot - 10 - nh, by + 8, bot - (hd ? 14 : 10));
            (void)oct_r;
            cv_rrect(bx, n_by, bw, hd ? 12 : 8, 2, i == 0u ? T_ACCENT : c, T_BG);
        }
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "OCT ", sizeof b);
        fmt_int(b + 4, t->p[P_AOCT]);
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
        str_cpy(b, "HELD ", sizeof b);
        fmt_int(b + 5, (int32_t)t->nheld);
        cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_ACCENT, T_BG);
    } else if (pg->graph == GR_ARP2) {
        int32_t gx_step = (iw - 12) / 4, gw = gx_step - (hd ? 10 : 8);
        int32_t gy_step = (box_h - 14) / 4, gh_c = clamp(gy_step - (hd ? 10 : 6), 14, hd ? 60 : 24);
        cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "PROBABILITY & SWING MATRIX", T_THEME, T_SURF);
        cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, t->p[P_AMODE] ? "ACTIVE" : "OFF", t->p[P_AMODE] ? T_ACCENT : T_DIM, T_SURF);
        cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);
        cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
        for (i = 0u; i < 16u; i++) {
            int32_t gx = px0 + 10 + (int32_t)(i & 3u) * gx_step;
            int32_t gy = by + 10 + (int32_t)(i >> 2) * gy_step;
            int32_t prob = clamp(t->p[P_APROB], 0, 100);
            int arp_run = (song.playing || t->nheld > 0u || t->arp_note > 0u);
            uint32_t step_p = arp_run ? fr : 0u;
            int hit = ((i * 37u + step_p / 2u) % 100u) < (uint32_t)prob;
            uint16_t bg = (arp_run && i == (step_p % 16u)) ? T_ACCENT : hit ? c : T_RAISE;
            cv_rrect(gx, gy, gw, gh_c, 3, bg, T_BG);
        }
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "SWG ", sizeof b);
        fmt_int(b + 4, t->p[P_ASWING]);
        str_cpy(b + str_len(b), "%  PRB ", sizeof b - str_len(b));
        fmt_int(b + str_len(b), t->p[P_APROB]);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
    } else if (pg->graph == GR_FUMI_ARP) {
        const ul_fumi_trk_t *f = &ul_ext.fumi[ti];
        int32_t ta = clamp(fumi_ta_lvl(f), 0, 100);
        int32_t jit = clamp(fumi_jitter_pct(f), 0, 100);
        int32_t gap = clamp(fumi_pair_gap(f), 30, 50);
        int32_t bot = by + box_h - 8, step_x = (iw - 16) / 8, bw_k = step_x - (hd ? 10 : 8);
        uint32_t cur_st = (song.playing || t->nheld > 0u || t->arp_note > 0u) ? ((ui.frame / 4u) % 8u) : 0u;
        cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "KA-TA & OROSHI PROFILE", T_THEME, T_SURF);
        cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, f->oro_len ? "OROSHI" : "KA-TA", f->oro_len ? T_ACCENT : T_MID, T_SURF);
        cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);
        cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
        for (i = 0u; i < 8u; i++) {
            int32_t bx = px0 + 10 + (int32_t)i * step_x;
            int32_t bh = ((i & 1u) ? (18 + ta * 70 / 100) : 72) * (box_h - 24) / 100;
            uint16_t col = (i == cur_st) ? T_ACCENT : (i & 1u) ? T_MID : c;
            cv_rrect(bx, bot - bh, bw_k, bh, 2, col, T_BG);
        }
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "GAP ", sizeof b); fmt_int(b + 4, gap);
        str_cpy(b + str_len(b), "%  JIT ", sizeof b - str_len(b)); fmt_int(b + str_len(b), jit);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
    } else if (pg->graph == GR_ARP_PRO) {
        int32_t cx = pw / 2, cy = by + box_h / 2, rad = clamp((box_h - 28) / 2, 18, hd ? 120 : 52);
        uint32_t k_pul = ac->euclid_k ? clamp((int32_t)ac->euclid_k, 1, 16) : 5u;
        int32_t s_step = (iw - 8) / 8, sw = s_step - (hd ? 6 : 4);
        int32_t r_sz = hd ? 12 : 8;
        cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "EUCLID & SNAPSHOTS", T_THEME, T_SURF);
        cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, "SV 1..8", T_ACCENT, T_SURF);
        cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);
        cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
        for (i = 0u; i < 16u; i++) {
            uint32_t th = i * (0xFFFFFFFFu / 16u);
            int32_t px = cx + ((sine_i(th + 0x40000000u) * rad) >> 15);
            int32_t py = cy + ((sine_i(th) * rad) >> 15);
            int hit = ul_arp_euclid_hit(i, k_pul, 16u);
            int arp_run = (song.playing || t->nheld > 0u || t->arp_note > 0u);
            uint16_t nc = (arp_run && i == ((t->arp_idx + fr) % 16u)) ? T_ACCENT : hit ? c : T_RAISE;
            cv_rrect(px - r_sz / 2, py - r_sz / 2, r_sz, r_sz, 3, nc, T_BG);
        }
        for (i = 0u; i < 8u; i++) {
            int32_t sx = px0 + 4 + (int32_t)i * s_step;
            int vld = ul_arp_snap[ti][i].valid != 0u;
            int32_t sh = hd ? 36 : 24, sy = h - sh - (hd ? 12 : 12);
            cv_rrect(sx, sy, sw, sh, 3, (i == (uint32_t)ar->snap_sel) ? T_ACCENT : vld ? c : T_BG, T_SURF);
            b[0] = 'S'; b[1] = (char)('1' + i); b[2] = 0;
            cv_text_in(sx, sy + (sh - AF_S.h) / 2, sw, &AF_S, b,
                       (i == (uint32_t)ar->snap_sel) ? T_INK : vld ? ((c == T_DIM) ? T_TEXT : T_INK) : T_DIM,
                       (i == (uint32_t)ar->snap_sel) ? T_ACCENT : vld ? c : T_BG);
        }
    } else if (pg->graph == GR_ARP_SEQ) {
        uint32_t plen = clamp((int32_t)ar->seq_pat_len, 4, 16);
        int32_t step_x = (iw - 16) / (int32_t)plen;
        int32_t nw = clamp(step_x - 4, 8, 22), nh = hd ? 14 : 8;
        cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "SEQUENCE ARP LANES", T_THEME, T_SURF);
        cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, ac->pat_src ? "USER/FAC" : "TRK SEQ", T_ACCENT, T_SURF);
        cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);
        cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
        for (i = 0u; i < plen; i++) {
            int32_t bx = px0 + 8 + (int32_t)i * step_x;
            int32_t ny = by + 16 + (int32_t)(((i * 5u + (uint32_t)ac->entropy) & 7u) * ((uint32_t)(box_h - 36) / 8u));
            int arp_run = (song.playing || t->nheld > 0u || t->arp_note > 0u);
            int cur = (i == ((uint32_t)ar->seq_step % plen)) || (arp_run && i == (fr % plen));
            cv_rrect(bx, clamp(ny, by + 8, by + box_h - nh - 6), nw, nh, 2, cur ? T_ACCENT : c, T_BG);
        }
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "ENTR ", sizeof b); fmt_int(b + 5, ac->entropy);
        str_cpy(b + str_len(b), "%  OFF ", sizeof b - str_len(b)); fmt_int(b + str_len(b), ac->step_off);
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
    } else {
        /* GR_ARP_TAP */
        int32_t piv_x = pw / 2, piv_y = by + (hd ? 24 : 12);
        uint32_t ph = (song.playing || ar->tap_cnt > 0u) ? (fr * 0x0A000000u) : 0u;
        int32_t swing_w = hd ? 112 : 64;
        int32_t bob_x = piv_x + ((sine_i(ph) * swing_w) >> 15);
        int32_t bob_y = piv_y + clamp(box_h - (hd ? 64 : 34), 24, hd ? 220 : 96);
        int32_t bob_r = hd ? 9 : 6;
        cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "TAP PENDULUM & DRIFT", T_THEME, T_SURF);
        str_cpy(b, "BPM ", sizeof b); fmt_int(b + 4, ar->tap_bpm ? (int32_t)ar->tap_bpm : song.g[G_BPM]);
        cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, b, T_ACCENT, T_SURF);
        cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);
        cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
        cv_line_t(piv_x, piv_y, bob_x, bob_y, c, hd ? 3 : 2);
        cv_rrect(bob_x - bob_r, bob_y - bob_r, bob_r * 2, bob_r * 2, bob_r, T_ACCENT, T_BG);
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "DRIFT ", sizeof b); fmt_int(b + 6, ac->step_drift);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
        str_cpy(b, "TAPS ", sizeof b); fmt_int(b + 5, ar->tap_cnt);
        cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_MID, T_BG);
    }
}

static void draw_graph_cext_right_480(const track_t *t, uint16_t c, int32_t h)
{
    static const uint8_t BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
    uint32_t ti = trk_index(t) % NTRK, i;
    const cext_cfg_t *cfg = &cext_cfg[ti];
    const cext_st_t *st = &cext_st[ti];
    int32_t kh = h - 98;
    char b[28];

    cv_text_on(10, 6, &AF_S, "VOICING KEYBOARD MATRIX", T_THEME, T_SURF);
    cv_text_r(228, 6, &AF_S, N_CSRC[cfg->src % 5u], cfg->src ? T_ACCENT : T_DIM, T_SURF);
    cv_rect(10, 21, 220, 1, T_RAISE);

    cv_rrect(10, 28, 220, kh, 4, T_BG, T_SURF);
    for (i = 0u; i < 12u; i++) {
        int32_t kx = 18 + (int32_t)i * 17;
        int is_ext = 0;
        uint32_t j;
        for (j = 0u; j < st->nactive; j++)
            if ((st->active[j] % 12u) == i) is_ext = 1;
        {
            uint16_t col = is_ext ? T_ACCENT : BLACK[i] ? T_RAISE : c;
            cv_rrect(kx, BLACK[i] ? 34 : 52, 13, clamp(kh - 32, 24, 68), 2, col, T_BG);
        }
    }

    cv_rrect(10, h - 62, 220, 54, 3, T_BG, T_SURF);
    str_cpy(b, "EXT ", sizeof b);
    str_cpy(b + 4, N_CEXT[cfg->ext % 3u], sizeof b - 4);
    cv_text_on(16, h - 55, &AF_S, b, T_TEXT, T_BG);
    cv_text_r(224, h - 55, &AF_S, N_CMODE[cfg->mode & 1u], T_ACCENT, T_BG);
    str_cpy(b, "ACTIVE NOTES ", sizeof b);
    fmt_int(b + 13, (int32_t)st->nactive);
    cv_text_on(16, h - 31, &AF_S, b, T_MID, T_BG);
}

static void draw_graph_clock_right_480(uint16_t c, int32_t h)
{
    static const char *const DIVS[6] = {"1/1", "1/2", "1/4", "1/8", "1/16", "1/32"};
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t foot_h = hd ? 48 : 28, ry0 = hd ? 44 : 28;
    int32_t row_step = (h - ry0 - foot_h - (hd ? 18 : 14)) / 6;
    int32_t row_h = clamp(row_step - (hd ? 8 : 4), 16, hd ? 46 : 24);
    uint32_t fr = ui.frame / 2u, i;
    char b[24];

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "SYNC & DIVIDER MATRIX", T_THEME, T_SURF);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, N_CLOCK[song.g[G_CLOCK] % NELEM(N_CLOCK)], T_ACCENT, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    for (i = 0u; i < 6u; i++) {
        int32_t ry = ry0 + (int32_t)i * row_step;
        int32_t bx = px0 + (hd ? 84 : 66), bw = iw - (hd ? 98 : 82);
        int32_t bh = hd ? 10 : 6;
        int pulse = song.playing && ((((fr * (1u << (i > 3u ? 3u : i))) >> 2) & 1u) != 0u);
        cv_rrect(px0, ry, iw, row_h, 3, T_BG, T_SURF);
        cv_text_on(px0 + 8, ry + (row_h - AF_S.h) / 2, &AF_S, DIVS[i], T_TEXT, T_BG);
        cv_rect(bx, ry + (row_h - bh) / 2, bw, bh, T_RAISE);
        cv_rect(bx, ry + (row_h - bh) / 2, pulse ? bw : (bw / 5), bh, pulse ? T_ACCENT : c);
    }

    {
        int32_t fy = h - foot_h - 8;
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "BPM ", sizeof b); fmt_int(b + 4, song.g[G_BPM]);
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
        str_cpy(b, "SWING ", sizeof b); fmt_int(b + 6, song.g[G_SWING]);
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_MID, T_BG);
    }
}

static void draw_graph_env_right_480(const page_t *pg, const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    const ul_skiff_trk_t *sk = &ul_ext.sk[ti];
    int32_t e1[4] = {t->p[P_ATK], t->p[P_DEC], t->p[P_SUS], t->p[P_REL]};
    int32_t e2[4] = {sk->eg2_atk, sk->eg2_dec, sk->eg2_sus, sk->eg2_rel};
    static const char *const E_LBL[4] = {"ATK", "DEC", "SUS", "REL"};
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t foot_h = hd ? 48 : 30, ry0 = hd ? 44 : 28;
    int32_t row_step = (h - ry0 - foot_h - (hd ? 18 : 16)) / 4;
    int32_t row_h = clamp(row_step - (hd ? 10 : 6), 22, hd ? 68 : 32);
    int32_t i;
    char b[24];
    (void)pg;

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "ENV 1 vs ENV 2 MATRIX", T_THEME, T_SURF);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, t->p[P_ESYNC] ? "SYNC" : "MS", T_ACCENT, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    for (i = 0; i < 4; i++) {
        int32_t ry = ry0 + i * row_step;
        int32_t bx = px0 + (hd ? 68 : 44), bw_m = iw - (hd ? 122 : 84);
        int32_t w1 = clamp(e1[i] * bw_m / 127, 4, bw_m);
        int32_t w2 = clamp(e2[i] * bw_m / 127, 4, bw_m);
        int32_t bh = hd ? 10 : 5;
        int32_t b1_y = ry + (hd ? 14 : 5), b2_y = ry + (hd ? 34 : 13);
        cv_rrect(px0, ry, iw, row_h, 3, T_BG, T_SURF);
        cv_text_on(px0 + 8, ry + (row_h - AF_S.h) / 2, &AF_S, E_LBL[i], T_TEXT, T_BG);
        cv_rect(bx, b1_y, bw_m, bh, T_RAISE);
        cv_rect(bx, b1_y, w1, bh, c);
        cv_rect(bx, b2_y, bw_m, bh, T_RAISE);
        cv_rect(bx, b2_y, w2, bh, T_ACCENT);
        fmt_int(b, e1[i]);
        cv_text_r(pw - px0 - 6, ry + (row_h - AF_S.h) / 2, &AF_S, b, T_MID, T_BG);
    }

    {
        int32_t fy = h - foot_h - 8;
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, "E1:THM  E2:ACC", T_MID, T_BG);
        str_cpy(b, "T", sizeof b); b[1] = (char)('1' + ti); b[2] = 0;
        cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
    }
}

static void draw_graph_lfo_right_480(const page_t *pg, const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK, i;
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t foot_h = hd ? 48 : 32, by = hd ? 42 : 28;
    int32_t box_h = h - by - foot_h - (hd ? 18 : 16);
    int32_t fy = h - foot_h - 8;
    int32_t cx = pw / 2, cy = by + box_h / 2, rad = clamp((box_h - 24) / 2, 18, hd ? 124 : 52);
    uint32_t fr = ui.frame / 2u;
    int32_t px = cx, py = cy;
    char b[24];
    (void)pg;

    lfo2_ensure_defaults();
#ifdef UNLEASHED_UL_V100_SERUM2_H
    if (pg->graph == GR_LFO && t->p[P_LWAVE] >= 8) {
        int32_t wave = t->p[P_LWAVE];
        ul_lfo_v100_ensure(ti, 0u);
        const ul_lfo_v100_t *st = &ul_lfo_v100[ti][0];
        if (wave == 10) {
            int32_t x0 = px0 + 8, pw_b = iw - 16, y0 = by + 6, ph_b = box_h - 12;
            cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "PATH 2D XY SPLINE", T_THEME, T_SURF);
            cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, "PATH2D", T_ACCENT, T_SURF);
            cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);
            cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
            cv_rect(px0 + 6, cy, iw - 12, 1, T_RAISE);
            cv_rect(cx, by + 4, 1, box_h - 8, T_RAISE);
            for (i = 0u; i <= 64u; i++) {
                int32_t qx = 0, qy = 0;
                uint32_t ph_s = (i & 63u) << 26;
                ul_lfo_path2d_eval(st, ph_s, &qx, &qy);
                int32_t nx = clamp(x0 + ((qx + 32768) * pw_b) / 65535, px0 + 4, px0 + iw - 4);
                int32_t ny = clamp(y0 + ph_b - ((qy + 32768) * ph_b) / 65535, by + 4, by + box_h - 4);
                if (i > 0u) cv_line_t(px, py, nx, ny, c, 2);
                px = nx; py = ny;
            }
            for (i = 0u; i < UL_PATH2D_NODES; i++) {
                int32_t nx = clamp(x0 + (st->x[i] * pw_b) / 100, px0 + 4, px0 + iw - 4);
                int32_t ny = clamp(y0 + ph_b - (st->y[i] * ph_b) / 100, by + 4, by + box_h - 4);
                cv_rect(nx - 2, ny - 2, 5, 5, (i == 0u) ? T_ACCENT : T_TEXT);
            }
            {
                int32_t lx = clamp(x0 + ((st->path_x_q15 + 32768) * pw_b) / 65535, px0 + 4, px0 + iw - 4);
                int32_t ly = clamp(y0 + ph_b - ((st->path_y_q15 + 32768) * ph_b) / 65535, by + 4, by + box_h - 4);
                cv_rrect(lx - 3, ly - 3, 7, 7, 2, T_ACCENT, T_BG);
            }
            cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
            cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, "DRAG NODE", T_TEXT, T_BG);
            str_cpy(b, "PRE ", sizeof b);
            fmt_int(b + 4, (int32_t)st->preset + 1);
            cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_ACCENT, T_BG);
            return;
        } else {
            float lx = st->lx, ly = st->ly, lz = st->lz;
            float rx = st->rx, ry = st->ry, rz = st->rz;
            float dt_l = 0.015f, dt_r = 0.055f;
            cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "CHAOS ATTRACTOR", T_THEME, T_SURF);
            cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, N_LWAVE[wave % NELEM(N_LWAVE)], T_ACCENT, T_SURF);
            cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);
            cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
            cv_rect(px0 + 6, cy, iw - 12, 1, T_RAISE);
            cv_rect(cx, by + 4, 1, box_h - 8, T_RAISE);
            for (i = 0u; i <= 72u; i++) {
                int32_t nx, ny;
                if (wave == 8) {
                    float k1x = 10.0f * (ly - lx), k1y = lx * (28.0f - lz) - ly, k1z = lx * ly - 2.6666667f * lz;
                    float mx = lx + dt_l * k1x, my = ly + dt_l * k1y, mz = lz + dt_l * k1z;
                    float k2x = 10.0f * (my - mx), k2y = mx * (28.0f - mz) - my, k2z = mx * my - 2.6666667f * mz;
                    lx = fm_clampf(lx + 0.5f * dt_l * (k1x + k2x), -50.0f, 50.0f);
                    ly = fm_clampf(ly + 0.5f * dt_l * (k1y + k2y), -50.0f, 50.0f);
                    lz = fm_clampf(lz + 0.5f * dt_l * (k1z + k2z), -5.0f, 75.0f);
                    nx = clamp(cx + (int32_t)(lx * (float)rad * (1.0f / 22.0f)), px0 + 4, px0 + iw - 4);
                    ny = clamp(cy - (int32_t)((lz - 24.0f) * (float)rad * (1.0f / 22.0f)), by + 4, by + box_h - 4);
                } else {
                    float k1x = -ry - rz, k1y = rx + 0.2f * ry, k1z = 0.2f + rz * (rx - 5.7f);
                    float mx = rx + dt_r * k1x, my = ry + dt_r * k1y, mz = rz + dt_r * k1z;
                    float k2x = -my - mz, k2y = mx + 0.2f * my, k2z = 0.2f + mz * (mx - 5.7f);
                    rx = fm_clampf(rx + 0.5f * dt_r * (k1x + k2x), -30.0f, 30.0f);
                    ry = fm_clampf(ry + 0.5f * dt_r * (k1y + k2y), -30.0f, 30.0f);
                    rz = fm_clampf(rz + 0.5f * dt_r * (k1z + k2z), -2.0f, 45.0f);
                    nx = clamp(cx + (int32_t)(rx * (float)rad * (1.0f / 12.0f)), px0 + 4, px0 + iw - 4);
                    ny = clamp(cy - (int32_t)(ry * (float)rad * (1.0f / 12.0f)), by + 4, by + box_h - 4);
                }
                if (i > 0u) cv_line_t(px, py, nx, ny, (i & 1u) ? c : T_ACCENT, 2);
                px = nx; py = ny;
            }
            {
                int32_t dx_cur = (wave == 8)
                    ? clamp(cx + (int32_t)(st->lx * (float)rad * (1.0f / 22.0f)), px0 + 4, px0 + iw - 4)
                    : clamp(cx + (int32_t)(st->rx * (float)rad * (1.0f / 12.0f)), px0 + 4, px0 + iw - 4);
                int32_t dy_cur = (wave == 8)
                    ? clamp(cy - (int32_t)((st->lz - 24.0f) * (float)rad * (1.0f / 22.0f)), by + 4, by + box_h - 4)
                    : clamp(cy - (int32_t)(st->ry * (float)rad * (1.0f / 12.0f)), by + 4, by + box_h - 4);
                cv_rrect(dx_cur - 3, dy_cur - 3, 7, 7, 2, T_ACCENT, T_BG);
            }
            cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
            str_cpy(b, "L1:", sizeof b); fmt_int(b + 3, t->p[P_LRATE]);
            cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
            str_cpy(b, "RK2:", sizeof b); fmt_int(b + 4, (int32_t)st->rate);
            cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_ACCENT, T_BG);
            return;
        }
    }
#endif
    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "LFO 1 x LFO 2 LISSAJOUS", T_THEME, T_SURF);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, N_LWAVE[t->p[P_LWAVE] % NELEM(N_LWAVE)], T_ACCENT, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    cv_rrect(px0, by, iw, box_h, 4, T_BG, T_SURF);
    cv_rect(px0 + 6, cy, iw - 12, 1, T_RAISE);
    cv_rect(cx, by + 4, 1, box_h - 8, T_RAISE);
    {
        uint32_t r1 = 1u + (uint32_t)t->p[P_LRATE] / 24u;
        uint32_t r2 = 1u + (uint32_t)lfo2_cfg[ti].p[L2_RATE] / 24u;
        uint32_t ph_live = t->lfo_ph ? t->lfo_ph : (song.playing ? (fr * 0x05000000u) : 0u);
        for (i = 0u; i <= 32u; i++) {
            uint32_t ph1 = i * r1 * 0x08000000u + ph_live;
            uint32_t ph2 = i * r2 * 0x08000000u + ((uint32_t)lfo2_cfg[ti].p[L2_PHASE] << 25) + lfo2_st[ti].ph;
            int32_t nx = cx + ((sine_i(ph1) * rad) >> 15);
            int32_t ny = cy + ((sine_i(ph2) * rad) >> 15);
            if (i > 0u) cv_line_t(px, py, nx, ny, (i & 1u) ? c : T_ACCENT, 2);
            px = nx;
            py = ny;
        }
        {
            int32_t lx = clamp(cx + ((t->lfo_val * rad) >> 15), px0 + 4, px0 + iw - 4);
            int32_t ly = clamp(cy + ((lfo2_st[ti].val * rad) >> 15), by + 4, by + box_h - 4);
            cv_rrect(lx - 3, ly - 3, 7, 7, 3, T_ACCENT, T_BG);
        }
    }

    cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
    str_cpy(b, "L1:", sizeof b); fmt_int(b + 3, t->p[P_LRATE]);
    str_cpy(b + str_len(b), "  L2:", sizeof b - str_len(b)); fmt_int(b + str_len(b), lfo2_cfg[ti].p[L2_RATE]);
    cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
    cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, N_LWAVE[lfo2_cfg[ti].p[L2_WAVE] % NELEM(N_LWAVE)], T_MID, T_BG);
}

static void draw_graph_scl_right_480(const page_t *pg, const track_t *t, uint16_t c, int32_t h)
{
    static const uint8_t BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
    uint32_t ti = trk_index(t) % NTRK, mask = scale_mask(t), i;
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t foot_h = hd ? 48 : 34, by = hd ? 42 : 28;
    int32_t kh = h - by - foot_h - (hd ? 18 : 16);
    int32_t step_x = (iw - 16) / 12, kw = step_x - (hd ? 5 : 4);
    int32_t kx0 = px0 + (iw - 12 * step_x) / 2;
    char b[24];
    (void)pg;

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "SCALE KEYBOARD MAP", T_THEME, T_SURF);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, N_NOTE[t->p[P_ROOT] % 12u], T_ACCENT, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    cv_rrect(px0, by, iw, kh, 4, T_BG, T_SURF);
    for (i = 0u; i < 12u; i++) {
        uint32_t deg = (i + 12u - (uint32_t)t->p[P_ROOT]) % 12u;
        int in_scl = ((mask >> deg) & 1u) != 0u;
        uint16_t col = (deg == 0u) ? T_ACCENT : in_scl ? c : T_RAISE;
        int32_t kx = kx0 + (int32_t)i * step_x;
        int32_t key_h = clamp(kh - (hd ? 64 : 32), 24, hd ? 180 : 68);
        int32_t ky = by + (BLACK[i] ? (hd ? 14 : 6) : (hd ? 46 : 24));
        cv_rrect(kx, ky, kw, key_h, 3, col, T_BG);
    }

    {
        int32_t fy = h - foot_h - 8;
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, N_CHRD[t->p[P_CHRD] % NELEM(N_CHRD)], T_TEXT, T_BG);
        str_cpy(b, "QNT:", sizeof b);
        str_cpy(b + 4, N_QUANT[t->p[P_QUANT] % NELEM(N_QUANT)], sizeof b - 4);
        cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_MID, T_BG);
    }
    (void)ti;
}

static void draw_graph_save_right_480(const page_t *pg, const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK, i;
    static const char *const ML[8] = {"TIMB", "ENV", "FILT", "CHAR", "MOTN", "SPAC", "DRIV", "PTCH"};
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t foot_h = hd ? 48 : 30, by0 = hd ? 44 : 28;
    int32_t row_step = (h - by0 - foot_h - (hd ? 18 : 16)) / 4;
    int32_t cell_h = clamp(row_step - (hd ? 10 : 6), 22, hd ? 68 : 30);
    int32_t col_gap = hd ? 10 : 4, cell_w = (iw - col_gap) / 2;
    char b[24];
    (void)pg;

    cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "TRACK MACRO MATRIX", T_THEME, T_SURF);
    str_cpy(b, "TRK ", sizeof b);
    fmt_int(b + 4, (int32_t)ti + 1);
    cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, b, T_ACCENT, T_SURF);
    cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);

    for (i = 0u; i < 8u; i++) {
        int32_t col_i = (int32_t)(i & 1u), row_i = (int32_t)(i >> 1);
        int32_t bx = px0 + col_i * (cell_w + col_gap), by = by0 + row_i * row_step;
        int32_t mv = clamp((int32_t)ul_mac_v[ti][i], -100, 100);
        int32_t bar_w = cell_w - 14;
        int32_t fill = clamp((mv + 100) * bar_w / 200, 3, bar_w);
        cv_rrect(bx, by, cell_w, cell_h, 3, T_BG, T_SURF);
        cv_text_on(bx + 7, by + (hd ? 8 : 3), &AF_S, ML[i], mv ? T_TEXT : T_MID, T_BG);
        fmt_int(b, mv);
        cv_text_r(bx + cell_w - 7, by + (hd ? 8 : 3), &AF_S, b, mv ? T_ACCENT : T_DIM, T_BG);
        cv_rect(bx + 7, by + cell_h - (hd ? 16 : 9), bar_w, hd ? 7 : 4, T_RAISE);
        cv_rect(bx + 7, by + cell_h - (hd ? 16 : 9), fill, hd ? 7 : 4, mv ? c : T_MID);
    }

    {
        int32_t fy = h - foot_h - 8;
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, song.playing ? "TRANSPORT RUN" : "IDLE",
                   song.playing ? T_ACCENT : T_MID, T_BG);
        cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, pg->title, T_TEXT, T_BG);
    }
}

#ifdef UNLEASHED_UL_V100_SERUM2_H
static int ul_scene_mat_has_activity(void)
{
    uint32_t r, col;
    if (!ul_scene_mat.inited)
        return 0;
    if (ul_scene_mat.active_scene < UL_SMAT4_SCENES)
        return 1;
    for (r = 0u; r < NTRK; r++) {
        if (ul_scene_mat.playing_col[r] < UL_SMAT4_SCENES ||
            ul_scene_mat.queued_col[r] < UL_SMAT4_SCENES)
            return 1;
        for (col = 0u; col < UL_SMAT4_SCENES; col++)
            if (ul_scene_mat.clip_pat[r][col] != 0u)
                return 1;
    }
    return 0;
}

static void draw_graph_scene_mat_right_480(const page_t *pg, const track_t *t, uint16_t c, int32_t h)
{
    static const char *const Q_NM[5] = {"OFF", "1/4", "1B", "2B", "4B"};
    uint32_t ti = trk_index(t) % NTRK, r, col;
    int32_t pw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd = (pw >= 340 && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = pw - 2 * px0;
    int32_t hdr_y = hd ? 42 : 28;
    int32_t hdr_h = hd ? 24 : 16;
    int32_t foot_h = hd ? 42 : 26;
    int32_t rows_top = hdr_y + hdr_h + (hd ? 8 : 4);
    uint32_t t0 = hd ? 0u : ((ti / 4u) * 4u);
    uint32_t nshow = hd ? NTRK : 4u;
    int32_t avail_h = h - foot_h - (hd ? 16 : 12) - rows_top;
    int32_t pitch_y = clamp(avail_h / (int32_t)nshow, 18, hd ? 35 : 30);
    int32_t cell_h = pitch_y - (hd ? 6 : 4);
    int32_t trk_w = hd ? 48 : 26, col_x0 = px0 + trk_w + (hd ? 8 : 4);
    int32_t col_step = (iw - trk_w - (hd ? 8 : 4)) / (int32_t)UL_SMAT4_SCENES;
    int32_t col_w = col_step - (hd ? 6 : 4);
    char b[24];
    (void)c;

    ul_scene_mat_ensure();
    if (pg->fam != FAM_SEQ) {
        cv_text_on(px0, hd ? 10 : 6, hd ? &AF_M : &AF_S, "SCENE MATRIX 4x4", T_THEME, T_SURF);
        if (ul_scene_mat.active_scene < UL_SMAT4_SCENES) {
            str_cpy(b, "SCN ", sizeof b);
            b[4] = (char)('1' + ul_scene_mat.active_scene);
            b[5] = 0;
        } else {
            str_cpy(b, "IDLE", sizeof b);
        }
        cv_text_r(pw - px0 - 2, hd ? 12 : 6, &AF_S, b, ul_scene_mat.active_scene < UL_SMAT4_SCENES ? T_ACCENT : T_MID, T_SURF);
        cv_rect(px0, hd ? 36 : 21, iw, 1, T_RAISE);
    }

    cv_text_on(px0 + 4, hdr_y + (hdr_h - AF_S.h) / 2, &AF_S, "TRK", T_MID, T_SURF);
    for (col = 0u; col < UL_SMAT4_SCENES; col++) {
        int32_t sx = col_x0 + (int32_t)col * col_step;
        int act = (ul_scene_mat.active_scene == col);
        uint16_t sbg = act ? T_THEME : T_BG;
        uint16_t sfg = act ? T_INK : T_TEXT;
        str_cpy(b, "S", sizeof b);
        b[1] = (char)('1' + col);
        b[2] = 0;
        cv_rrect(sx, hdr_y, col_w, hdr_h, 3, sbg, T_SURF);
        cv_text_in(sx, hdr_y + (hdr_h - AF_S.h) / 2, col_w, &AF_S, b, sfg, sbg);
    }

    for (r = 0u; r < nshow; r++) {
        uint32_t trk_i = t0 + r;
        int32_t ry = rows_top + (int32_t)r * pitch_y;
        str_cpy(b, "T", sizeof b);
        b[1] = (char)('1' + trk_i);
        b[2] = 0;
        cv_rrect(px0, ry, trk_w, cell_h, 3, T_BG, T_SURF);
        cv_text_in(px0, ry + (cell_h - AF_S.h) / 2, trk_w, &AF_S, b, (trk_i == ti) ? T_TRK(trk_i) : T_MID, T_BG);

        for (col = 0u; col < UL_SMAT4_SCENES; col++) {
            int32_t cx = col_x0 + (int32_t)col * col_step;
            int is_play = (ul_scene_mat.playing_col[trk_i] == col);
            int is_queue = (ul_scene_mat.queued_col[trk_i] == col);
            uint8_t pat = ul_scene_mat.clip_pat[trk_i][col];
            uint16_t bgc = is_play ? T_TRK(trk_i) : (is_queue ? T_ACCENT : T_BG);
            uint16_t fgc = (is_play || is_queue) ? T_INK : (pat ? T_TEXT : T_MID);
            if (pat > 0u) {
                b[0] = 'P';
                fmt_int(b + 1, (int32_t)pat);
            } else if (is_play) {
                str_cpy(b, ">>", sizeof b);
            } else if (is_queue) {
                str_cpy(b, "Q", sizeof b);
            } else {
                str_cpy(b, "--", sizeof b);
            }
            cv_rrect(cx, ry, col_w, cell_h, 3, bgc, T_SURF);
            if (!is_play && !is_queue && pat > 0u)
                cv_frame(cx, ry, col_w, cell_h, T_RAISE);
            cv_text_in(cx, ry + (cell_h - AF_S.h) / 2, col_w, &AF_S, b, fgc, bgc);
        }
    }

    {
        int32_t fy = h - foot_h - 8;
        cv_rrect(px0, fy, iw, foot_h, 4, T_BG, T_SURF);
        str_cpy(b, "Q:", sizeof b);
        str_cpy(b + 2, Q_NM[ul_scene_mat.quant % 5u], sizeof b - 2);
        cv_text_on(px0 + 8, fy + (foot_h - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
        cv_text_r(pw - px0 - 6, fy + (foot_h - AF_S.h) / 2, &AF_S, "[STOP]", T_ACCENT, T_BG);
    }
}
#endif

#endif /* FL_UI_GRAPH_PANELS_HD_C */
