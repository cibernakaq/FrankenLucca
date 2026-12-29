/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Contributors
 * Wave 3 Full-Height (480x360) Bespoke Left/Right UI Panel Visualizers:
 *   1. ul_w3_draw_seq_left_480     : GR_GEN, GR_GEN2, GR_CAP, GR_OPQ, GR_SPICE, GR_MLANES, GR_MOD, GR_XYZ (3D cube)
 *   2. ul_w3_draw_tessera_right_480: Bespoke full-height right-pane views for all GR_TS_* + GR_GEN/GEN2/CAP/OPQ
 *   3. ul_w3_draw_edit_right_480   : Engine Edit functional telemetry + voice LEDs + adaptive DSP visual + 2x4 P_E0..E7 */
#ifndef UNLEASHED_UL_UI_W3_480_H
#define UNLEASHED_UL_UI_W3_480_H

static void sound_name(const track_t *t, char *b);

static void ul_w3_disc(int32_t cx, int32_t cy, int32_t r, uint16_t fill, uint16_t under)
{
    if (r <= 0) {
        cv_pset(cx, cy, fill);
        return;
    }
    if (r <= 8) {
        cv_rrect(cx - r, cy - r, 2 * r + 1, 2 * r + 1, -r, fill, under);
        return;
    }
    int32_t dy;
    for (dy = -r; dy <= r; dy++) {
        int32_t dx = (int32_t)fm_sqrtf((float)(r * r - dy * dy) + 0.25f);
        cv_rect(cx - dx, cy + dy, 2 * dx + 1, 1, fill);
    }
}

static void ul_w3_ring(int32_t cx, int32_t cy, int32_t r, uint16_t col)
{
    int32_t x = r, y = 0, err = 1 - r;
    if (r <= 0) {
        cv_pset(cx, cy, col);
        return;
    }
    while (x >= y) {
        cv_pset(cx + x, cy + y, col); cv_pset(cx + y, cy + x, col);
        cv_pset(cx - y, cy + x, col); cv_pset(cx - x, cy + y, col);
        cv_pset(cx - x, cy - y, col); cv_pset(cx - y, cy - x, col);
        cv_pset(cx + y, cy - x, col); cv_pset(cx + x, cy - y, col);
        y++;
        if (err < 0) err += 2 * y + 1;
        else { x--; err += 2 * (y - x + 1); }
    }
}

static void ul_w3_fmt_signed(char *out, int32_t v)
{
    if (v > 0) {
        char t[10];
        fmt_int(t, v);
        out[0] = '+';
        str_cpy(out + 1, t, 8);
    } else {
        fmt_int(out, v);
    }
}

static int32_t ul_w3_mod_src_q15(const track_t *t, uint32_t ti, int32_t src)
{
    switch (src) {
    case MS_LFO:  return t->lfo_val;
    case MS_ENV:  return t->m_env;
    case MS_VEL:  return (int32_t)t->m_vel * 258;
    case MS_KEY:  return clamp(((int32_t)t->m_key - 60) * 512, -32767, 32767);
    case MS_RAND: return (int32_t)t->m_rnd;
    case MS_MODW: return (int32_t)t->mw * 258;
    case MS_AT:   return (int32_t)t->at * 258;
    case MS_EXPR: return (int32_t)(127u - t->ex_off) * 258;
    case MS_SH:   return (int32_t)(t->lfo_rnd & 0xFFFFu) - 32768;
    case MS_SLEW: return (int32_t)t->lfo_prev;
    default:
        if (src > 0 && src < MS_N)
            return lfo2_st[ti % NTRK].val;
        return 0;
    }
}

/* ============================================================================
 * 1. LEFT-PANE FULL-HEIGHT VISUALIZERS (ul_w3_draw_seq_left_480)
 * ============================================================================ */
static void ul_w3_draw_mod_left_480(const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK, k, act = 0u;
    uint16_t tc = T_TRK(ti);
    int32_t lw = (int32_t)(cv_w ? cv_w : (ul_is_hd() ? (int32_t)ul_half_w() : 240));
    int32_t hd = (ul_is_hd() && lw >= 360 && h >= 240);
    int32_t slot_h = hd ? 50 : ((h >= 200) ? 32 : 22);
    int32_t gap = hd ? 6 : ((h >= 200) ? 4 : 2);
    char b[24];
    (void)c;

    for (k = 0u; k < NMSLOT; k++) {
        const int16_t *p = &t->p[P_M1SRC + 3u * k];
        if (p[0] && p[1] && p[2]) act++;
    }

    if (hd) {
        int32_t iw = lw - 24, xr = lw - 12, midx = 12 + iw / 2;
        cv_rrect(12, 8, iw, 32, 4, T_BG, T_SURF);
        cv_text_on(20, 8 + CAP_IN(M, 32), &AF_M, "MOD MATRIX", tc, T_BG);
        str_cpy(b, "ACT:", sizeof b);
        fmt_int(b + 4, (int32_t)act);
        str_cpy(b + str_len(b), "/4", 3);
        cv_text_r(xr - 10, 8 + CAP_IN(S, 32), &AF_S, b, act ? T_ACCENT : T_MID, T_BG);

        for (k = 0u; k < NMSLOT; k++) {
            const int16_t *p = &t->p[P_M1SRC + 3u * k];
            int32_t y = 48 + (int32_t)k * (slot_h + gap);
            int on = (p[0] && p[1] && p[2]);
            int sel = (k == mod_ui_slot);
            uint16_t bg = sel ? T_RAISE : T_BG;
            uint16_t fg = on ? (sel ? T_TEXT : tc) : T_MID;
            const char *unit = "";
            int32_t sig_q15 = on ? ((ul_w3_mod_src_q15(t, ti, p[0]) * p[2]) / 100) : 0;

            if (y + slot_h > h - 8) break;
            cv_rrect(12, y, iw, slot_h, 4, bg, T_SURF);
            if (sel) cv_frame(12, y, iw, slot_h, T_THEME);

            b[0] = (char)('1' + k); b[1] = ' '; b[2] = 0;
            str_cpy(b + 2, N_MSRC[clamp(p[0], 0, MS_N - 1)], 8);
            str_cpy(b + str_len(b), " > ", 4);
            str_cpy(b + str_len(b), mod_dst_name(t, p[1]), 10);
            cv_text_fit(20, y + 6, &AF_S, b, fg, bg, iw - 104);

            param_format(&TP[P_M1AMT], p[2], b, &unit);
            if (unit && unit[0]) str_cpy(b + str_len(b), unit, 4);
            cv_text_r(xr - 10, y + 6, &AF_S, b, on ? T_ACCENT : T_MID, bg);

            {
                int32_t bar_w = iw - 16, half_b = bar_w / 2 - 4;
                int32_t px = midx + clamp((sig_q15 * half_b) / 32767, -half_b, half_b);
                int32_t lx = px < midx ? px : midx;
                int32_t bbw = px < midx ? (midx - px) : (px - midx);
                if (bbw < 3) bbw = 3;
                cv_rrect(20, y + 31, bar_w, 11, 3, T_SURF, bg);
                cv_rect(midx, y + 32, 1, 9, T_MID);
                cv_rrect(lx, y + 32, bbw, 9, 2, on ? (sig_q15 < 0 ? T_ACCENT : T_THEME) : T_DIM, T_SURF);
            }
        }

        {
            int32_t ty = 48 + 4 * (slot_h + gap) + 6;
            int32_t th = h - ty - 8;
            if (th >= 64) {
                int32_t bar_x = 84, bar_w = iw - 86, mid_l = bar_x + bar_w / 2, half_l = bar_w / 2 - 4;
                int32_t l1 = clamp((t->lfo_val * half_l) / 32768, -half_l, half_l);
                int32_t l2 = clamp((lfo2_st[ti].val * half_l) / 32768, -half_l, half_l);
                cv_rrect(12, ty, iw, th, 5, T_BG, T_SURF);
                cv_text_on(20, ty + 10, &AF_S, "LFO1", tc, T_BG);
                cv_rrect(bar_x, ty + 13, bar_w, 12, 3, T_RAISE, T_BG);
                cv_rect(mid_l, ty + 13, 1, 12, T_MID);
                cv_rrect(l1 >= 0 ? mid_l : mid_l + l1, ty + 14,
                         l1 >= 0 ? (l1 > 3 ? l1 : 3) : (-l1 > 3 ? -l1 : 3), 10, 2, tc, T_RAISE);
                if (th >= 88) {
                    cv_text_on(20, ty + 42, &AF_S, "LFO2", T_ACCENT, T_BG);
                    cv_rrect(bar_x, ty + 45, bar_w, 12, 3, T_RAISE, T_BG);
                    cv_rect(mid_l, ty + 45, 1, 12, T_MID);
                    cv_rrect(l2 >= 0 ? mid_l : mid_l + l2, ty + 46,
                             l2 >= 0 ? (l2 > 3 ? l2 : 3) : (-l2 > 3 ? -l2 : 3), 10, 2, T_ACCENT, T_RAISE);
                }
                if (th >= 112) {
                    cv_text_on(20, ty + th - 24, &AF_S, "K1:SLOT  K2:SRC  K3:DST  K4:AMT", T_MID, T_BG);
                }
            }
        }
        return;
    }

    cv_rrect(8, 4, 224, 16, 3, T_BG, T_SURF);
    cv_text_on(14, 6, &AF_S, "MOD MATRIX", tc, T_BG);
    str_cpy(b, "ACT:", sizeof b);
    fmt_int(b + 4, (int32_t)act);
    str_cpy(b + str_len(b), "/4", 3);
    cv_text_r(226, 6, &AF_S, b, act ? T_ACCENT : T_MID, T_BG);

    for (k = 0u; k < NMSLOT; k++) {
        const int16_t *p = &t->p[P_M1SRC + 3u * k];
        int32_t y = 24 + (int32_t)k * (slot_h + gap);
        int on = (p[0] && p[1] && p[2]);
        int sel = (k == mod_ui_slot);
        uint16_t bg = sel ? T_RAISE : T_BG;
        uint16_t fg = on ? (sel ? T_TEXT : tc) : T_MID;
        const char *unit = "";
        int32_t sig_q15 = on ? ((ul_w3_mod_src_q15(t, ti, p[0]) * p[2]) / 100) : 0;

        if (y + slot_h > h - 4) break;
        cv_rrect(10, y, 220, slot_h, 3, bg, T_SURF);
        if (sel) cv_frame(10, y, 220, slot_h, T_THEME);

        b[0] = (char)('1' + k); b[1] = ' '; b[2] = 0;
        str_cpy(b + 2, N_MSRC[clamp(p[0], 0, MS_N - 1)], 8);
        str_cpy(b + str_len(b), " > ", 4);
        str_cpy(b + str_len(b), mod_dst_name(t, p[1]), 8);
        cv_text_fit(15, y + 4, &AF_S, b, fg, bg, 146);

        param_format(&TP[P_M1AMT], p[2], b, &unit);
        if (unit && unit[0]) str_cpy(b + str_len(b), unit, 4);
        cv_text_r(225, y + 4, &AF_S, b, on ? T_ACCENT : T_MID, bg);

        if (slot_h >= 28) {
            int32_t px = 120 + clamp((sig_q15 * 96) / 32767, -96, 96);
            int32_t lx = px < 120 ? px : 120;
            int32_t bbw = px < 120 ? (120 - px) : (px - 120);
            if (bbw < 2) bbw = 2;
            cv_rrect(16, y + 20, 208, 7, 2, T_SURF, bg);
            cv_rect(120, y + 21, 1, 5, T_MID);
            cv_rrect(lx, y + 21, bbw, 5, 1, on ? (sig_q15 < 0 ? T_ACCENT : T_THEME) : T_DIM, T_SURF);
        }
    }

    if (h >= 190) {
        int32_t ty = 24 + 4 * (slot_h + gap) + 4;
        int32_t th = h - ty - 4;
        if (th >= 32) {
            int32_t l1 = clamp((t->lfo_val * 66) / 32768, -66, 66);
            int32_t l2 = clamp((lfo2_st[ti].val * 66) / 32768, -66, 66);
            cv_rrect(10, ty, 220, th, 4, T_BG, T_SURF);
            cv_text_on(16, ty + 4, &AF_S, "LFO1", tc, T_BG);
            cv_rrect(58, ty + 6, 134, 8, 2, T_RAISE, T_BG);
            cv_rect(125, ty + 6, 1, 8, T_MID);
            cv_rrect(l1 >= 0 ? 125 : 125 + l1, ty + 7, l1 >= 0 ? (l1 > 2 ? l1 : 2) : (-l1 > 2 ? -l1 : 2),
                     6, 1, tc, T_RAISE);
            if (th >= 44) {
                cv_text_on(16, ty + 20, &AF_S, "LFO2", T_ACCENT, T_BG);
                cv_rrect(58, ty + 22, 134, 8, 2, T_RAISE, T_BG);
                cv_rect(125, ty + 22, 1, 8, T_MID);
                cv_rrect(l2 >= 0 ? 125 : 125 + l2, ty + 23, l2 >= 0 ? (l2 > 2 ? l2 : 2) : (-l2 > 2 ? -l2 : 2),
                         6, 1, T_ACCENT, T_RAISE);
            }
            if (th >= 54) {
                cv_text_on(16, ty + th - 15, &AF_S, "K1:SLOT K2:SRC K3:DST K4:AMT", T_MID, T_BG);
            }
        }
    }
}

static void ul_w3_draw_xyz_cube_480(const track_t *t, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    const ul_xyz_trk_t *xc = &ul_xyz_cfg[ti];
    uint16_t tc = T_TRK(ti);
    int32_t lw = (int32_t)(cv_w ? cv_w : (ul_is_hd() ? (int32_t)ul_half_w() : 240));
    int32_t hd = (ul_is_hd() && lw >= 360 && h >= 240);
    int32_t px0 = hd ? 14 : 10, py0 = hd ? 42 : 24;
    int32_t pw = lw - (hd ? 28 : 20), ph = hd ? (h - 78) : (h > 68 ? (h - 48) : 60);
    int32_t cx = px0 + pw / 2, cy = py0 + ph / 2;
    float yaw = (float)xc->x_off * (1.25f / 64.0f);
    float pit = (float)xc->y_off * (1.05f / 64.0f);
    float cyaw = fm_cosf(yaw), syaw = fm_sinf(yaw);
    float cpit = fm_cosf(pit), spit = fm_sinf(pit);
    float scale = (float)(ph < pw ? ph : pw) * (0.28f + 0.14f * ((float)xc->z / 127.0f));
    int32_t vx[8], vy[8], vz[8];
    uint32_t i;
    char info[32];

    static const int8_t CUBE_V[8][3] = {
        {-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1},
        {-1, -1,  1}, {1, -1,  1}, {1, 1,  1}, {-1, 1,  1}
    };
    static const uint8_t CUBE_E[12][2] = {
        {0, 1}, {1, 2}, {2, 3}, {3, 0},
        {4, 5}, {5, 6}, {6, 7}, {7, 4},
        {0, 4}, {1, 5}, {2, 6}, {3, 7}
    };

    if (hd) {
        cv_text_on(14, 10, &AF_M, xc->hold ? "XYZ 3D [HOLD]" : "XYZ 3D [LIVE]",
                   xc->hold ? T_ACCENT : tc, T_SURF);
        cv_rrect(lw - 94, 8, 80, 26, 4, xc->hold ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(lw - 94, 8 + CAP_IN(S, 26), 80, &AF_S, "HOLD",
                   xc->hold ? T_INK : T_TEXT, xc->hold ? T_ACCENT : T_RAISE);
    } else {
        /* Top header + touch HOLD badge at exact (174, 4, 54, 18) hit coordinates */
        cv_text_on(12, 6, &AF_S, xc->hold ? "XYZ 3D [HOLD]" : "XYZ 3D [LIVE]",
                   xc->hold ? T_ACCENT : tc, T_SURF);
        cv_rrect(174, 4, 54, 16, 3, xc->hold ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(174, 6, 54, &AF_S, "HOLD", xc->hold ? T_INK : T_TEXT, xc->hold ? T_ACCENT : T_RAISE);
    }

    cv_rrect(px0, py0, pw, ph, hd ? 6 : 4, T_BG, T_SURF);
    cv_line(cx, py0 + 4, cx, py0 + ph - 5, T_RAISE);
    cv_line(px0 + 4, cy, px0 + pw - 5, cy, T_RAISE);

    for (i = 0u; i < 8u; i++) {
        float x0 = (float)CUBE_V[i][0];
        float y0 = (float)CUBE_V[i][1];
        float z0 = (float)CUBE_V[i][2];
        float x1 = x0 * cyaw + z0 * syaw;
        float z1 = -x0 * syaw + z0 * cyaw;
        float y2 = y0 * cpit - z1 * spit;
        float z2 = y0 * spit + z1 * cpit;
        float persp = 3.2f / (3.4f - z2 * 0.65f);
        vx[i] = clamp(cx + (int32_t)(x1 * scale * persp), px0 + 4, px0 + pw - 5);
        vy[i] = clamp(cy - (int32_t)(y2 * scale * persp), py0 + 4, py0 + ph - 5);
        vz[i] = (int32_t)(z2 * 100.0f);
    }

    for (i = 0u; i < 12u; i++) {
        uint8_t a = CUBE_E[i][0], b = CUBE_E[i][1];
        int front = (vz[a] + vz[b]) > 0;
        uint16_t ecol = front ? (xc->hold ? T_ACCENT : tc) : ux_mix(T_BG, T_THEME, 48);
        if (front) cv_line_t(vx[a], vy[a], vx[b], vy[b], ecol, hd ? 3 : 2);
        else       cv_line(vx[a], vy[a], vx[b], vy[b], ecol);
    }
    for (i = 0u; i < 8u; i++)
        ul_w3_disc(vx[i], vy[i], vz[i] > 0 ? (hd ? 4 : 2) : (hd ? 2 : 1), vz[i] > 0 ? T_TEXT : T_MID, T_BG);

    /* Live XYZ tip vector inside the cube */
    {
        int32_t tx = clamp(cx + ((int32_t)xc->x_off * (pw / 2 - 16)) / 64, px0 + 6, px0 + pw - 7);
        int32_t ty = clamp(cy - ((int32_t)xc->y_off * (ph / 2 - 16)) / 64, py0 + 6, py0 + ph - 7);
        int32_t tr = (hd ? 6 : 4) + ((int32_t)xc->z * (hd ? 11 : 7)) / 127;
        cv_line_t(cx, cy, tx, ty, T_THEME, hd ? 3 : 2);
        ul_w3_ring(tx, ty, tr + (hd ? 3 : 2), T_ACCENT);
        ul_w3_disc(tx, ty, tr, xc->hold ? T_ACCENT : tc, T_BG);
    }

    /* Bottom telemetry */
    str_cpy(info, "X:", sizeof info);
    ul_w3_fmt_signed(info + str_len(info), xc->x_off);
    str_cpy(info + str_len(info), " Y:", sizeof info - str_len(info));
    ul_w3_fmt_signed(info + str_len(info), xc->y_off);
    str_cpy(info + str_len(info), " Z:", sizeof info - str_len(info));
    fmt_int(info + str_len(info), xc->z);
    cv_text_on(hd ? 14 : 12, h - (hd ? 26 : 18), &AF_S, info, T_MID, T_SURF);
    cv_text_r(lw - (hd ? 14 : 12), h - (hd ? 26 : 18), &AF_S, "[EDIT] HOLD", T_DIM, T_SURF);
}

static int ul_w3_draw_seq_left_480(uint32_t g, const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    switch (g) {
    case GR_GEN:
    case GR_GEN2:
    case GR_GEN3:
    case GR_GEN4:
    case GR_CAP:
    case GR_OPQ:
        return sgenu_draw_left_480(g, t, c, h);
    case GR_SPICE:
        ul_modseq_draw_spice_480(ti, t, h);
        return 1;
    case GR_MLANES:
        ul_modseq_draw_mlanes_480(ti, h);
        return 1;
    case GR_MOD:
        ul_w3_draw_mod_left_480(t, c, h);
        return 1;
    case GR_XYZ:
        ul_w3_draw_xyz_cube_480(t, h);
        return 1;
    default:
        return 0;
    }
}

/* ============================================================================
 * 2. RIGHT-PANE TESSERA & GENERATIVE VISUALIZERS (ul_w3_draw_tessera_right_480)
 * ============================================================================ */
static int ul_w3_is_seq_fam_graph(uint32_t g)
{
    return g == GR_TS_MIX || (g >= GR_TS_GEN && g <= GR_TS_TWK2) ||
           g == GR_GEN || g == GR_GEN2 || g == GR_GEN3 || g == GR_GEN4 || g == GR_CAP || g == GR_OPQ ||
           g == GR_TS_FORM || g == GR_TS_LEN || g == GR_TS_TIMING;
}

static void ul_w3_ts_right_header(uint32_t g, const char *title, const char *badge, uint16_t tc)
{
    int32_t rw = (int32_t)(cv_w ? cv_w : (ul_is_hd() ? (int32_t)(ul_lay.host_w ? ul_lay.host_w - ul_half_w() : 400u) : 240));
    int32_t hd = (ul_is_hd() && rw >= 360);
    if (ul_w3_is_seq_fam_graph(g))
        return; /* draw_graph_right_480 already rendered FAM_SEQ header */
    if (hd) {
        cv_rrect(14, 8, 210, 26, 4, tc, T_SURF);
        cv_text_in(14, 8 + CAP_IN(S, 26), 210, &AF_S, title, T_INK, tc);
        cv_text_r(rw - 14, 8 + CAP_IN(S, 26), &AF_S, badge, T_MID, T_SURF);
        cv_rect(14, 40, rw - 28, 1, T_RAISE);
    } else {
        cv_rrect(10, 6, 128, 15, 3, tc, T_SURF);
        cv_text_in(10, 8, 128, &AF_S, title, T_INK, tc);
        cv_text_r(228, 8, &AF_S, badge, T_MID, T_SURF);
        cv_rect(10, 24, 220, 1, T_RAISE);
    }
}

static void ul_w3_draw_ts_scl_right(uint32_t g, uint32_t ti, uint16_t tc, int32_t h)
{
    const ts_trk_cfg_t *cfg = &ts_cfg.trk[ti];
    const ts_trk_run_t *run = &ts_run[ti];
    uint32_t ms = cfg->micro_scl;
    uint32_t cnt = 12u, i;
    int32_t period_c100 = 120000;
    const int32_t *ptbl = 0;
    const char *scl_nm = "12-TET";
    int32_t rw = (int32_t)(cv_w ? cv_w : (ul_is_hd() ? (int32_t)(ul_lay.host_w ? ul_lay.host_w - ul_half_w() : 400u) : 240));
    int32_t hd = (ul_is_hd() && rw >= 360 && h >= 240);
    char b[32];

    if (ms >= 1u && ms <= TS_MICRO_COUNT) {
        const ts_micro_scale_t *s = &TS_MICRO_SCALE[ms - 1u];
        cnt = s->count ? s->count : 12u;
        ptbl = s->pitch;
        period_c100 = s->pitch[cnt];
        scl_nm = TS_MICRO_NAMES[ms - 1u];
    } else if (ms == TS_MICRO_COUNT + 1u) {
        cnt = 12u;
        scl_nm = "USER 12T";
    } else if (ms >= TS_MICRO_COUNT + 2u) {
        uint32_t slot = ms - (TS_MICRO_COUNT + 2u);
        if (slot < ul_scala_count() && ul_scala_bank[slot].valid && ul_scala_bank[slot].count) {
            cnt = ul_scala_bank[slot].count;
            ptbl = ul_scala_bank[slot].pitch;
            period_c100 = ul_scala_bank[slot].pitch[cnt];
            scl_nm = ul_scala_bank[slot].name;
        }
    }
    if (period_c100 <= 0) period_c100 = 120000;

    ul_w3_ts_right_header(g, "SCALA CENTS WHEEL", scl_nm, tc);

    /* Circular 0..1200c (period) Pitch Wheel */
    int32_t box_x = hd ? 14 : 10, box_w = rw - (hd ? 28 : 20);
    int32_t wh_y = hd ? 46 : 28;
    int32_t wh_h = hd ? 186 : ((h >= 195) ? 104 : (h - 56));
    int32_t cx = hd ? 112 : 72, cy = wh_y + wh_h / 2;
    int32_t rad = hd ? 72 : clamp(wh_h / 2 - 10, 22, 42);
    cv_rrect(box_x, wh_y, box_w, wh_h, hd ? 6 : 4, T_BG, T_SURF);
    ul_w3_ring(cx, cy, rad, T_RAISE);
    ul_w3_ring(cx, cy, rad - (hd ? 14 : 8), T_DIM);

    /* 12-TET outer ticks */
    for (i = 0u; i < 12u; i++) {
        float ang = 6.2831853f * (float)i / 12.0f - 1.5707963f;
        int32_t tx = cx + (int32_t)(fm_cosf(ang) * (float)(rad + (hd ? 5 : 3)));
        int32_t ty = cy + (int32_t)(fm_sinf(ang) * (float)(rad + (hd ? 5 : 3)));
        cv_pset(tx, ty, T_MID);
    }

    /* Scale degree spokes & nodes */
    uint32_t active_deg = run->last_note ? ((uint32_t)run->last_note % cnt) : 0u;
    for (i = 0u; i < cnt && i < 48u; i++) {
        int32_t c100 = ptbl ? ptbl[i] : ((int32_t)i * 10000 + (ms == TS_MICRO_COUNT + 1u ? (int32_t)ts_cfg.user_scale_c10[i] * 10 : 0));
        float frac = (float)(c100 % period_c100) / (float)period_c100;
        float ang = 6.2831853f * frac - 1.5707963f;
        int32_t nx = cx + (int32_t)(fm_cosf(ang) * (float)rad);
        int32_t ny = cy + (int32_t)(fm_sinf(ang) * (float)rad);
        int is_root = (i == 0u);
        int is_act = (run->last_note && i == active_deg);
        int is_usr = (ms == TS_MICRO_COUNT + 1u && i == (ts_ui_usr_deg % 12u));
        if (is_root || is_act || is_usr)
            cv_line(cx, cy, nx, ny, is_act ? T_ACCENT : (is_usr ? T_TEXT : T_THEME));
        ul_w3_disc(nx, ny, (is_act || is_usr) ? (hd ? 5 : 3) : (hd ? 3 : 2),
                   is_act ? T_ACCENT : (is_root ? T_THEME : tc), T_BG);
    }

    /* Right side of wheel: live note & cent deviation telemetry */
    {
        uint8_t probe_n = run->last_note ? run->last_note : (uint8_t)(60 + trk[ti].p[P_ROOT]);
        int32_t c10 = ts_micro_pitch_c10(ti, &trk[ti], probe_n, 0);
        int32_t tx_r = hd ? 214 : 130;
        note_name(b, probe_n);
        cv_text_on(tx_r, wh_y + (hd ? 16 : 8), &AF_M, b, run->last_note ? T_ACCENT : T_TEXT, T_BG);
        ul_w3_fmt_signed(b, c10 / 10);
        str_cpy(b + str_len(b), ".", 2);
        fmt_int(b + str_len(b), (c10 < 0 ? -c10 : c10) % 10);
        str_cpy(b + str_len(b), "c", 2);
        cv_text_on(tx_r, wh_y + (hd ? 52 : 28), &AF_S, b, T_THEME, T_BG);

        str_cpy(b, "RT:", sizeof b);
        str_cpy(b + 3, N_NOTE[clamp(trk[ti].p[P_ROOT], 0, 11)], 4);
        cv_text_on(tx_r, wh_y + (hd ? 80 : 48), &AF_S, b, T_MID, T_BG);

        uint32_t ksel = ul_kbm_sel[ti % NTRK];
        cv_text_fit(tx_r, wh_y + (hd ? 108 : 66), &AF_S, ksel ? ul_kbm_name(ksel - 1u) : "KBM:LIN",
                    ksel ? T_ACCENT : T_DIM, T_BG, hd ? (rw - 24 - tx_r) : 92);
    }

    /* Lower Cents Deviation Strip (-50c..+50c) */
    if (h >= 190) {
        int32_t dy = wh_y + wh_h + (hd ? 10 : 6);
        int32_t dh = h - dy - (hd ? 34 : 24);
        int32_t mid_d = dy + dh / 2;
        uint32_t show_n = cnt > 16u ? 16u : cnt;
        int32_t bx0 = hd ? 68 : 42, bw_span = hd ? (rw - 88) : 182;
        int32_t bar_w = hd ? clamp(bw_span / (int32_t)show_n - 4, 8, 18) : 8;
        cv_rrect(box_x, dy, box_w, dh, hd ? 6 : 4, T_BG, T_SURF);
        cv_line(box_x + 4, mid_d, box_x + box_w - 6, mid_d, T_RAISE);
        cv_text_on(box_x + 6, dy + 6, &AF_S, "+50c", T_DIM, T_BG);
        cv_text_on(box_x + 6, dy + dh - (hd ? 24 : 14), &AF_S, "-50c", T_DIM, T_BG);
        for (i = 0u; i < show_n; i++) {
            uint32_t deg = (cnt > 16u) ? ((ts_ui_usr_deg + i) % cnt) : i;
            int32_t c100 = ptbl ? ptbl[deg] : ((int32_t)deg * 10000 + (ms == TS_MICRO_COUNT + 1u ? (int32_t)ts_cfg.user_scale_c10[deg] * 10 : 0));
            int32_t near12 = ((c100 + 5000) / 10000) * 10000;
            int32_t dev_c = (ms == TS_MICRO_COUNT + 1u) ? (ts_cfg.user_scale_c10[deg] / 10) : ((c100 - near12) / 100);
            int32_t bh = clamp(dev_c * (dh / 2 - 8) / 50, -(dh / 2 - 8), dh / 2 - 8);
            int32_t bx = bx0 + (int32_t)i * (bw_span / (int32_t)show_n);
            int sel = (ms == TS_MICRO_COUNT + 1u && deg == (ts_ui_usr_deg % 12u));
            cv_rrect(bx, bh >= 0 ? mid_d - bh : mid_d, bar_w, bh ? (bh > 0 ? bh : -bh) : 2, 1,
                     sel ? T_TEXT : (deg == active_deg && run->last_note ? T_ACCENT : tc), T_BG);
        }
        cv_text_on(box_x + 2, h - (hd ? 26 : 18), &AF_S,
                   ms == TS_MICRO_COUNT + 1u ? "K3:DEG  K4:CENTS" : "K1:SCALE  K2:DX7  K4:KBM", T_MID, T_SURF);
    }
}

static void ul_w3_draw_ts_land_right(uint32_t g, uint32_t ti, uint16_t tc, int32_t h)
{
    uint32_t i, pc_bins[12] = {0}, total_n = 0u;
    int32_t rw = (int32_t)(cv_w ? cv_w : (ul_is_hd() ? (int32_t)(ul_lay.host_w ? ul_lay.host_w - ul_half_w() : 400u) : 240));
    int32_t hd = (ul_is_hd() && rw >= 360 && h >= 240);
    int32_t box_x = hd ? 14 : 10, box_w = rw - (hd ? 28 : 20);
    int32_t map_y = hd ? 46 : 28, map_h = hd ? 190 : ((h >= 195) ? 108 : (h - 48));
    int32_t ax_x = rw / 2, ax_y = map_y + map_h / 2;
    int32_t prev_x = -1, prev_y = -1;
    char b[28];

    ul_w3_ts_right_header(g, "LANDSCAPE TOPOLOGY", "ATTRACTOR", tc);

    /* 2D Harmonic/Density Attractor Map + Trajectory Trail */
    cv_rrect(box_x, map_y, box_w, map_h, hd ? 6 : 4, T_BG, T_SURF);
    cv_line(ax_x, map_y + 4, ax_x, map_y + map_h - 5, T_RAISE);
    cv_line(box_x + 4, ax_y, box_x + box_w - 4, ax_y, T_RAISE);
    cv_text_on(box_x + 6, map_y + (hd ? 6 : 3), &AF_S, "PITCH CLASS x VEL", T_MID, T_BG);

    for (i = 0u; i < 16u; i++) {
        uint32_t idx = (ts_rt.land_w + i) & 15u;
        uint8_t n = ts_rt.land_n[idx];
        uint8_t tr = ts_rt.land_t[idx] % NTRK;
        uint8_t vel = ts_rt.land_v[idx];
        if (!n) continue;
        total_n++;
        pc_bins[n % 12u]++;
        int32_t px = box_x + 12 + (int32_t)(n % 12u) * (box_w - 24) / 11;
        int32_t py = map_y + map_h - 10 - clamp((int32_t)vel * (map_h - (hd ? 34 : 24)) / 127, 0, map_h - (hd ? 34 : 24));
        if (prev_x >= 0)
            cv_line(prev_x, prev_y, px, py, ux_mix(T_BG, T_TRK(tr), 55));
        ul_w3_disc(px, py, (i == 15u) ? (hd ? 6 : 4) : (hd ? 3 : 2), T_TRK(tr), T_BG);
        prev_x = px; prev_y = py;
    }
    /* Real X/Y attractor cursor from active track generator / energy */
    {
        const ts_trk_cfg_t *cfg = &ts_cfg.trk[ti];
        int32_t cx_cur = box_x + 12 + ((int32_t)(ts_run[ti].last_note ? (ts_run[ti].last_note % 12u) * 23u : cfg->grd_x) * (box_w - 24)) / 255;
        int32_t cy_cur = map_y + map_h - 10 - ((int32_t)clamp(((int32_t)ts_rt.energy_q15 + 32768) * 100 / 65535, 0, 100) * (map_h - (hd ? 34 : 24))) / 100;
        ul_w3_ring(cx_cur, cy_cur, hd ? 9 : 6, T_ACCENT);
        ul_w3_disc(cx_cur, cy_cur, hd ? 4 : 3, T_THEME, T_BG);
    }

    /* Live Pitch-Class Density Histogram */
    if (h >= 190) {
        int32_t hy = map_y + map_h + (hd ? 10 : 6);
        int32_t hh = h - hy - (hd ? 34 : 22);
        uint32_t max_b = 1u;
        int32_t b_pad = hd ? 32 : 20;
        if (!total_n) {
            for (i = 0u; i < 16u; i++)
                if (trk[ti].step[i].time == ST_NOTE && trk[ti].step[i].n)
                    pc_bins[trk[ti].step[i].note[0] % 12u]++;
        }
        for (i = 0u; i < 12u; i++) if (pc_bins[i] > max_b) max_b = pc_bins[i];
        cv_rrect(box_x, hy, box_w, hh, hd ? 6 : 4, T_BG, T_SURF);
        cv_text_on(box_x + 6, hy + (hd ? 6 : 3), &AF_S, "HARMONIC DENSITY", T_MID, T_BG);
        for (i = 0u; i < 12u; i++) {
            int32_t bw_slot = (box_w - 16) / 12;
            int32_t bx = box_x + 10 + (int32_t)i * bw_slot;
            int32_t bw = bw_slot - (hd ? 6 : 5);
            int32_t bh = pc_bins[i] ? clamp((int32_t)pc_bins[i] * (hh - b_pad) / (int32_t)max_b, 4, hh - b_pad) : 3;
            cv_rrect(bx, hy + hh - 6 - bh, bw, bh, 2, pc_bins[i] ? tc : T_DIM, T_BG);
        }
        str_cpy(b, "EV:", sizeof b);
        fmt_int(b + 3, (int32_t)total_n);
        str_cpy(b + str_len(b), "   ENRG:", sizeof b - str_len(b));
        fmt_int(b + str_len(b), clamp(((int32_t)ts_rt.energy_q15 + 32768) * 100 / 65535, 0, 100));
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(box_x + 2, h - (hd ? 26 : 18), &AF_S, b, T_MID, T_SURF);
    }
}

static void ul_w3_draw_ts_cords_right(uint32_t g, uint32_t ti, uint16_t tc, int32_t h)
{
    uint32_t sel_ci = ts_ui_cord_sel % TS_CORD_LIVE;
    uint32_t i;
    int32_t rw = (int32_t)(cv_w ? cv_w : (ul_is_hd() ? (int32_t)(ul_lay.host_w ? ul_lay.host_w - ul_half_w() : 400u) : 240));
    int32_t hd = (ul_is_hd() && rw >= 360 && h >= 240);
    int32_t box_x = hd ? 14 : 10, box_w = rw - (hd ? 28 : 20);
    int32_t web_y = hd ? 46 : 28, web_h = hd ? 162 : ((h >= 195) ? 94 : (h - 48));
    int32_t lx_node = hd ? 24 : 16, rx_node = hd ? (rw - 72) : 196, nw = hd ? 48 : 28, nh = hd ? 26 : 16;
    char b[32];

    if (g == GR_TS_MATRIX) {
        uint32_t midx = TS_CORD_LIVE;
        if (ts_mx_cell(ts_ui_mx_from, ts_ui_mx_to, ts_ui_mx_k, &midx) && midx < TS_CORD_LIVE)
            sel_ci = midx;
    }

    ul_w3_ts_right_header(g, g == GR_TS_MATRIX ? "MATRIX PATCH WEB" : "CORD ROUTING WEB", "32 CORDS", tc);

    /* Visual Node-to-Node Routing Web (T1..T8 Left -> T1..T8 Right) */
    int32_t web_span_y = web_h - (hd ? 32 : 20);
    int32_t web_pad_y = web_y + (hd ? 16 : 10);
    int32_t ndiv = (int32_t)(NTRK > 1u ? NTRK - 1u : 1u);
    int32_t nh8 = (NTRK > 4u && nh > 18) ? (hd ? 18 : 13) : nh;
    cv_rrect(box_x, web_y, box_w, web_h, hd ? 6 : 4, T_BG, T_SURF);
    for (i = 0u; i < TS_CORD_LIVE; i++) {
        const ts_cord_t *cd = &ts_cfg.cords[i];
        if (!cd->on || !cd->src || !cd->dst) continue;
        int32_t sy = web_pad_y + (int32_t)(cd->src_trk % NTRK) * web_span_y / ndiv;
        int32_t dy = web_pad_y + (int32_t)(cd->dst_trk % NTRK) * web_span_y / ndiv;
        int sel = (i == sel_ci);
        uint16_t lc = sel ? T_ACCENT : ux_mix(T_BG, T_TRK(cd->src_trk % NTRK), 65);
        if (sel) cv_line_t(lx_node + nw + 2, sy, rx_node - 2, dy, lc, hd ? 3 : 2);
        else     cv_line(lx_node + nw + 2, sy, rx_node - 2, dy, lc);
    }
    for (i = 0u; i < NTRK; i++) {
        int32_t ny = web_pad_y + (int32_t)i * web_span_y / ndiv;
        char tn[3] = {'T', (char)('1' + i), 0};
        cv_rrect(lx_node, ny - nh8 / 2, nw, nh8, 4, T_SURF, T_BG);
        cv_text_in(lx_node, ny - nh8 / 2 + (hd ? CAP_IN(S, nh8) : 1), nw, &AF_S, tn, T_TRK(i), T_SURF);
        cv_rrect(rx_node, ny - nh8 / 2, nw, nh8, 4, T_SURF, T_BG);
        cv_text_in(rx_node, ny - nh8 / 2 + (hd ? CAP_IN(S, nh8) : 1), nw, &AF_S, tn, T_TRK(i), T_SURF);
    }

    /* Live Modulation Depth Meters for Active Cords */
    if (h >= 190) {
        int32_t my = web_y + web_h + (hd ? 10 : 6);
        int32_t r_step = hd ? 46 : 26, r_h = hd ? 40 : 22;
        int32_t meter_x = hd ? 186 : 118, meter_w = hd ? (rw - 210) : 88, mid_m = meter_x + meter_w / 2;
        uint32_t shown = 0u;
        for (i = 0u; i < TS_CORD_LIVE && shown < 4u; i++) {
            uint32_t ci = (sel_ci + i) % TS_CORD_LIVE;
            const ts_cord_t *cd = &ts_cfg.cords[ci];
            if (i > 0u && (!cd->on || !cd->src || !cd->dst)) continue;
            int32_t ry = my + (int32_t)shown * r_step;
            int32_t q15 = ts_rt.cord_out[ci];
            int32_t half_m = meter_w / 2 - 2;
            int32_t px = mid_m + clamp((q15 * half_m) / 32767, -half_m, half_m);
            int32_t lx = px < mid_m ? px : mid_m, bbw = px < mid_m ? (mid_m - px) : (px - mid_m);
            uint16_t bg = (ci == sel_ci) ? T_RAISE : T_BG;
            if (ry + r_h > h - 6) break;
            if (bbw < 2) bbw = 2;
            cv_rrect(box_x, ry, box_w, r_h, 4, bg, T_SURF);
            b[0] = 'M'; fmt_int(b + 1, (int32_t)ci + 1);
            str_cpy(b + str_len(b), " ", 2);
            str_cpy(b + str_len(b), TS_SRC_NAMES[cd->src % TS_CS_N], 7);
            str_cpy(b + str_len(b), ">", 2);
            ts_dst_label(cd->dst, b + str_len(b));
            cv_text_fit(box_x + 6, ry + (hd ? CAP_IN(S, r_h) : 5), &AF_S, b, cd->on ? T_TEXT : T_DIM, bg,
                        hd ? 156 : 100);
            cv_rrect(meter_x, ry + (hd ? 14 : 7), meter_w, hd ? 12 : 8, 2, T_SURF, bg);
            cv_rect(mid_m, ry + (hd ? 14 : 7), 1, hd ? 12 : 8, T_MID);
            cv_rrect(lx, ry + (hd ? 15 : 8), bbw, hd ? 10 : 6, 1,
                     cd->on ? (ci == sel_ci ? T_ACCENT : T_THEME) : T_DIM, T_SURF);
            shown++;
        }
    }
    (void)ti;
}

static void ul_w3_draw_tessera_right_480(uint32_t g, uint32_t ti, uint16_t tc, int32_t h)
{
    uint32_t i;
    char b[36];
    const ts_trk_cfg_t *cfg = &ts_cfg.trk[ti % NTRK];
    const ts_trk_run_t *run = &ts_run[ti % NTRK];
    int32_t rw = (int32_t)(cv_w ? cv_w : (ul_is_hd() ? (int32_t)(ul_lay.host_w ? ul_lay.host_w - ul_half_w() : 400u) : 240));
    int32_t hd = (ul_is_hd() && rw >= 360 && h >= 240);
    int32_t box_x = hd ? 14 : 10, box_w = rw - (hd ? 28 : 20);
    int32_t xr = rw - (hd ? 14 : 12);

    switch (g) {
    case GR_TS_SCL:
        ul_w3_draw_ts_scl_right(g, ti, tc, h);
        return;

    case GR_TS_LAND:
        ul_w3_draw_ts_land_right(g, ti, tc, h);
        return;

    case GR_TS_CORDS:
    case GR_TS_MATRIX:
        ul_w3_draw_ts_cords_right(g, ti, tc, h);
        return;

    case GR_TS_GEN:
    case GR_TS_GEN2: {
        static const char *const LYR[4] = {"OVR", "FILL", "HARM", "ACCMP"};
        int32_t top_y = hd ? 46 : 28;
        int32_t roll_y = hd ? 74 : 50;
        int32_t roll_h = hd ? 148 : ((h >= 195) ? 84 : (h - 76));
        str_cpy(b, TS_ENG_NAMES[cfg->mode % TS_ENG_COUNT], sizeof b);
        str_cpy(b + str_len(b), "  SD:", sizeof b - str_len(b));
        fmt_int(b + str_len(b), cfg->seed);
        cv_text_on(box_x + 2, top_y, &AF_S, b, tc, T_SURF);
        cv_text_r(xr, top_y, &AF_S, LYR[cfg->lyr_mode % 4u], T_ACCENT, T_SURF);

        /* Live 16-Step Pitch Roll */
        cv_rrect(box_x, roll_y, box_w, roll_h, hd ? 6 : 4, T_BG, T_SURF);
        for (i = 0u; i < 16u; i++) {
            const step_t *st = &trk[ti].step[i];
            int cur = ((run->step_idx & 15u) == i);
            int32_t bx = box_x + (hd ? 10 : 6) + (int32_t)i * (hd ? 22 : 13);
            int32_t bw = hd ? 16 : 9;
            if (st->time == ST_NOTE && (st->n || st->hit)) {
                int32_t nt = st->n ? (int32_t)st->note[0] : 60;
                int32_t py = roll_y + roll_h - 10 - clamp((nt - 24) * (roll_h - 20) / 72, 0, roll_h - 20);
                cv_rrect(bx, py - (hd ? 5 : 3), bw, hd ? 10 : 6, 2, cur ? T_TEXT : T_ACCENT, T_BG);
            } else {
                cv_rect(bx + 2, roll_y + roll_h / 2, bw - 4, 2, cur ? T_TEXT : T_DIM);
            }
        }
        if (h >= 190) {
            int32_t my = roll_y + roll_h + (hd ? 12 : 6);
            int32_t cw = hd ? ((box_w - 18) / 4) : 52, cgap = hd ? 6 : 4, ch = hd ? 68 : 34;
            for (i = 0u; i < (NTRK > 4u && !hd ? 4u : (NTRK > 4u ? 4u : NTRK)); i++) {
                int32_t bx = box_x + (int32_t)i * (cw + cgap);
                uint16_t bg = (i == ti) ? T_RAISE : T_BG;
                cv_rrect(bx, my, cw, ch, 4, bg, T_SURF);
                b[0] = 'T'; b[1] = (char)('1' + i); b[2] = 0;
                cv_text_in(bx, my + (hd ? 8 : 3), cw, &AF_S, b, T_TRK(i), bg);
                cv_text_in(bx, my + (hd ? 36 : 18), cw, &AF_S,
                           ts_cfg.trk[i].mode ? TS_ENG_NAMES[ts_cfg.trk[i].mode % TS_ENG_COUNT] : "OFF",
                           ts_cfg.trk[i].mode ? T_TEXT : T_DIM, bg);
            }
            str_cpy(b, "CMMT:", sizeof b);
            fmt_int(b + 5, ts_ui_print_bars);
            str_cpy(b + str_len(b), "b  LAST:", sizeof b - str_len(b));
            fmt_int(b + str_len(b), (int32_t)run->last_commit);
            cv_text_on(box_x + 2, h - (hd ? 28 : 18), &AF_S, b, T_MID, T_SURF);
            cv_text_r(xr, h - (hd ? 28 : 18), &AF_S, run->undo_valid ? "UNDO RDY" : "LIVE",
                      run->undo_valid ? T_THEME : T_DIM, T_SURF);
        }
        return;
    }

    case GR_TS_SEVO: {
        int32_t my = hd ? 46 : 32, mh = h - (hd ? 86 : 64);
        int32_t mid = my + mh / 2;
        static const char *const HOW[TS_SEVO_N] = {"DRIFT", "ORNMT", "RETRO", "INVRT", "ROTAT", "AUGMT"};
        cv_rrect(box_x, my, box_w, mh, hd ? 6 : 4, T_BG, T_SURF);
        cv_line(box_x + 4, mid, box_x + box_w - 4, mid, T_RAISE);
        cv_text_on(box_x + 8, my + (hd ? 8 : 4), &AF_S, "ACC CLIMB & EVOLVE", T_MID, T_BG);
        cv_text_r(box_x + box_w - 8, my + (hd ? 8 : 4), &AF_S, HOW[cfg->se_how % TS_SEVO_N], T_ACCENT, T_BG);
        for (i = 0u; i < 16u; i++) {
            int32_t base = ts_step_acc[ti][i];
            int32_t cur_c = ts_acc_cur[ti][i];
            int32_t bh = clamp(base * (mh / 2 - (hd ? 26 : 14)) / 7, -(mh / 2 - (hd ? 26 : 14)), mh / 2 - (hd ? 26 : 14));
            int32_t bx = box_x + (hd ? 10 : 6) + (int32_t)i * (hd ? 22 : 13);
            cv_rrect(bx, bh >= 0 ? mid - bh : mid, hd ? 14 : 8, bh ? (bh > 0 ? bh : -bh) : 2, 1,
                     cur_c ? T_ACCENT : tc, T_BG);
        }
        str_cpy(b, "AMT:", sizeof b);
        fmt_int(b + 4, cfg->mode ? cfg->ev_amount : cfg->se_amount);
        str_cpy(b + str_len(b), "%   LIM:", sizeof b - str_len(b));
        fmt_int(b + str_len(b), cfg->acc_lim);
        cv_text_on(box_x + 2, h - (hd ? 28 : 22), &AF_S, b, T_TEXT, T_SURF);
        return;
    }

    case GR_TS_TWK1:
    case GR_TS_TWK2: {
        static const char *const LOG[TS_LOG_N] = {"THRU", "AND", "OR", "XOR", "NOT"};
        uint32_t src = (cfg->tw_logic_src ? cfg->tw_logic_src - 1u : (ti + 1u)) % NTRK;
        int32_t py = hd ? 46 : 30;
        cv_rrect(box_x, py, box_w, h - py - (hd ? 14 : 26), hd ? 6 : 4, T_BG, T_SURF);
        if (g == GR_TS_TWK1) {
            int32_t bw = box_w - 20;
            cv_text_on(box_x + 10, py + (hd ? 12 : 6), &AF_S, "TWEAK TELEMETRY", tc, T_BG);
            str_cpy(b, "SHIFT:", sizeof b); ul_w3_fmt_signed(b + 6, cfg->tw_shift); str_cpy(b + str_len(b), "st", 3);
            cv_text_on(box_x + 10, py + (hd ? 46 : 28), &AF_S, b, T_TEXT, T_BG);
            str_cpy(b, "DROP:", sizeof b); fmt_int(b + 5, cfg->tw_drop); str_cpy(b + str_len(b), "%", 2);
            cv_text_on(box_x + 10, py + (hd ? 80 : 48), &AF_S, b, T_MID, T_BG);
            cv_rrect(box_x + 10, py + (hd ? 108 : 68), bw, hd ? 16 : 10, 3, T_RAISE, T_BG);
            cv_rrect(box_x + 10, py + (hd ? 108 : 68), clamp((100 - (int32_t)cfg->tw_drop) * bw / 100, 4, bw),
                     hd ? 16 : 10, 3, T_ACCENT, T_RAISE);
            str_cpy(b, "HUMAN:", sizeof b); fmt_int(b + 6, cfg->tw_human); str_cpy(b + str_len(b), "%", 2);
            cv_text_on(box_x + 10, py + (hd ? 142 : 88), &AF_S, b, T_MID, T_BG);
        } else {
            int a_on = run->gate_on != 0u, b_on = ts_run[src].gate_on != 0u;
            int32_t gw = hd ? 98 : 52, gh_b = hd ? 62 : 34;
            int32_t gx0 = box_x + (hd ? 16 : 10);
            int32_t gx1 = box_x + box_w / 2 - gw / 2;
            int32_t gx2 = box_x + box_w - (hd ? 16 : 10) - gw;
            int32_t gy_b = py + (hd ? 56 : 32);
            cv_text_on(box_x + 10, py + (hd ? 12 : 6), &AF_S, "GATE LOGIC MONITOR", tc, T_BG);
            cv_rrect(gx0, gy_b, gw, gh_b, 4, a_on ? tc : T_RAISE, T_BG);
            cv_text_in(gx0, gy_b + (hd ? CAP_IN(S, gh_b) : 10), gw, &AF_S, "GATE A",
                       a_on ? T_INK : T_TEXT, a_on ? tc : T_RAISE);
            cv_rrect(gx1, gy_b, gw, gh_b, 4, T_THEME, T_BG);
            cv_text_in(gx1, gy_b + (hd ? CAP_IN(S, gh_b) : 10), gw, &AF_S, LOG[cfg->tw_logic % TS_LOG_N], T_INK, T_THEME);
            cv_rrect(gx2, gy_b, gw, gh_b, 4, b_on ? T_ACCENT : T_RAISE, T_BG);
            cv_text_in(gx2, gy_b + (hd ? CAP_IN(S, gh_b) : 10), gw, &AF_S, "GATE B",
                       b_on ? T_INK : T_TEXT, b_on ? T_ACCENT : T_RAISE);
            str_cpy(b, "BRANCH:", sizeof b); fmt_int(b + 7, (int32_t)(run->br_cnt[0] % 999u));
            cv_text_on(box_x + 10, gy_b + gh_b + (hd ? 24 : 18), &AF_S, b, T_MID, T_BG);
        }
        return;
    }

    case GR_TS_ORG: {
        ul_w3_ts_right_header(g, "TIDE / SWARM / BUS", "ORGANIC", tc);
        int32_t y0 = hd ? 46 : 28, rh = (h - y0 - 8) / 10;
        int32_t meter_x = hd ? 114 : 76, meter_w = hd ? (box_w - 110) : 144;
        int32_t mid_m = meter_x + meter_w / 2, half_m = meter_w / 2 - 2;
        if (rh < (hd ? 26 : 14)) rh = hd ? 26 : 14;
        for (i = 0u; i < 10u && y0 + (int32_t)i * rh + (hd ? 24 : 12) <= h - 4; i++) {
            int32_t ry = y0 + (int32_t)i * rh;
            int32_t row_h = rh - (hd ? 4 : 2);
            int32_t v = (i < 3u) ? ts_organic_out(ti, i) :
                        (i < 8u) ? ts_organic_out(ti, 3u + (i - 3u)) : ts_rt.bus_val[i - 8u];
            int32_t px = mid_m + clamp((v * half_m) / 32768, -half_m, half_m);
            int32_t lx = px < mid_m ? px : mid_m, bbw = px < mid_m ? (mid_m - px) : (px - mid_m);
            if (bbw < 2) bbw = 2;
            cv_rrect(box_x, ry, box_w, row_h, 3, T_BG, T_SURF);
            if (i < 3u) { str_cpy(b, "TIDE ", 6); fmt_int(b + 5, (int32_t)i + 1); }
            else if (i < 8u) { str_cpy(b, "SWM ", 5); fmt_int(b + 4, (int32_t)i - 2); }
            else { str_cpy(b, i == 8u ? "BUS A" : "BUS B", 6); }
            cv_text_on(box_x + 6, ry + (hd ? CAP_IN(S, row_h) : 1), &AF_S, b,
                       i < 3u ? T_THEME : (i >= 8u ? T_ACCENT : tc), T_BG);
            cv_rrect(meter_x, ry + (hd ? 8 : 3), meter_w, hd ? (row_h - 16) : (row_h - 6), 2, T_RAISE, T_BG);
            cv_rect(mid_m, ry + (hd ? 8 : 3), 1, hd ? (row_h - 16) : (row_h - 6), T_MID);
            cv_rrect(lx, ry + (hd ? 9 : 4), bbw, hd ? (row_h - 18 > 4 ? row_h - 18 : 4) : (row_h - 8 > 2 ? row_h - 8 : 2),
                     1, i >= 8u ? T_ACCENT : tc, T_RAISE);
        }
        return;
    }

    case GR_TS_ENERGY: {
        ul_w3_ts_right_header(g, "ENERGY TIDE", "LONG-FORM", tc);
        int32_t en_pct = clamp(((int32_t)ts_rt.energy_q15 + 32768) * 100 / 65535, 0, 100);
        int32_t ey = hd ? 46 : 28, eh = hd ? 74 : 48, eb_w = box_w - 16;
        cv_rrect(box_x, ey, box_w, eh, 5, T_BG, T_SURF);
        str_cpy(b, "LIVE ENERGY: ", sizeof b); fmt_int(b + 13, en_pct); str_cpy(b + str_len(b), "%", 2);
        cv_text_on(box_x + 8, ey + (hd ? 10 : 5), &AF_S, b, T_TEXT, T_BG);
        cv_rrect(box_x + 8, ey + (hd ? 42 : 24), eb_w, hd ? 16 : 12, 3, T_RAISE, T_BG);
        cv_rrect(box_x + 8, ey + (hd ? 42 : 24), clamp(en_pct * eb_w / 100, 4, eb_w), hd ? 16 : 12, 3,
                 ts_rt.energy_rest ? T_DIM : T_ACCENT, T_RAISE);

        for (i = 0u; i < NTRK; i++) {
            int32_t row_pitch = (NTRK > 4u) ? (hd ? 30 : 18) : (hd ? 64 : 34);
            int32_t ry = (hd ? 132 : 82) + (int32_t)i * row_pitch;
            int32_t rh = (NTRK > 4u) ? (hd ? 26 : 15) : (hd ? 54 : 28);
            int32_t bw_t = hd ? (box_w - 116) : 134;
            uint8_t dep = (ts_cfg.en_depth_set & (1u << i)) ? ts_cfg.lf.en_depth[i] : 100u;
            if (ry + rh > h - 4) break;
            cv_rrect(box_x, ry, box_w, rh, 4, T_BG, T_SURF);
            b[0] = 'T'; b[1] = (char)('1' + i); b[2] = 0;
            cv_text_on(box_x + 8, ry + (hd ? CAP_IN(S, rh) : 2), &AF_S, b, T_TRK(i), T_BG);
            cv_rrect(box_x + (hd ? 48 : 36), ry + (rh - (hd ? 12 : 8)) / 2, bw_t, hd ? 12 : 8, 3, T_RAISE, T_BG);
            cv_rrect(box_x + (hd ? 48 : 36), ry + (rh - (hd ? 12 : 8)) / 2, clamp((int32_t)dep * bw_t / 100, 2, bw_t),
                     hd ? 12 : 8, 3, T_TRK(i), T_RAISE);
            fmt_int(b, dep); str_cpy(b + str_len(b), "%", 2);
            cv_text_r(box_x + box_w - 8, ry + (hd ? CAP_IN(S, rh) : 2), &AF_S, b, T_TEXT, T_BG);
        }
        return;
    }

    case GR_TS_TIMING: {
        int32_t py = hd ? 46 : 30, ph = h - py - (hd ? 14 : 24);
        int32_t bar_bot = py + (hd ? 210 : 108);
        cv_rrect(box_x, py, box_w, ph, hd ? 6 : 4, T_BG, T_SURF);
        cv_text_on(box_x + 8, py + (hd ? 10 : 6), &AF_S, "SUBDIVISION & MICRO-OFF", tc, T_BG);
        for (i = 0u; i < 16u; i++) {
            uint32_t sub = ts_sub_at(ti, i);
            int32_t bx = box_x + (hd ? 10 : 6) + (int32_t)i * (hd ? 22 : 13);
            int32_t bh = hd ? clamp((int32_t)sub * 26, 8, 150) : clamp((int32_t)sub * 14, 6, 80);
            cv_rrect(bx, bar_bot - bh, hd ? 15 : 9, bh, 2, ((run->step_idx & 15u) == i) ? T_TEXT : tc, T_BG);
        }
        str_cpy(b, "LAST OFF:", sizeof b);
        ul_w3_fmt_signed(b + 9, run->sub_last_off);
        cv_text_on(box_x + 8, bar_bot + (hd ? 20 : 12), &AF_S, b, T_ACCENT, T_BG);
        str_cpy(b, "RATCH:", sizeof b); fmt_int(b + 6, cfg->sub_ratch);
        str_cpy(b + str_len(b), "  CHN:", sizeof b - str_len(b)); fmt_int(b + str_len(b), cfg->sub_chance);
        str_cpy(b + str_len(b), "%", 2);
        cv_text_on(box_x + 8, bar_bot + (hd ? 48 : 32), &AF_S, b, T_MID, T_BG);
        return;
    }

    case GR_TS_FORM:
    case GR_TS_CHAIN: {
        uint32_t f = (g == GR_TS_FORM ? cfg->form : ts_cfg.lf.ch_form) % TS_FORM_N;
        uint32_t flen = f ? TS_FORM_LEN[f] : 1u;
        int32_t py = hd ? 46 : 30, ph = h - py - (hd ? 14 : 24);
        int32_t bw = (box_w - 12 - (int32_t)(flen - 1u) * 6) / (int32_t)flen;
        int32_t bh = hd ? 76 : 44, by = py + (hd ? 18 : 12);
        ul_w3_ts_right_header(g, g == GR_TS_FORM ? "FORM TIMELINE" : "CHAIN TIMELINE",
                              TS_FORM_NAMES[f], tc);
        cv_rrect(box_x, py, box_w, ph, hd ? 6 : 4, T_BG, T_SURF);
        for (i = 0u; i < flen; i++) {
            uint32_t let = f ? TS_FORMS[f][i] : 0u;
            int cur = (g == GR_TS_FORM) ? (f && run->fm_sec == let) : (f && (ts_rt.ch_sec % flen) == i);
            int32_t bx = box_x + 6 + (int32_t)i * (bw + 6);
            uint16_t bg = cur ? T_ACCENT : T_RAISE;
            char lb[4] = {(char)('A' + (let % 4u)), 0};
            cv_rrect(bx, by, bw, bh, 4, bg, T_BG);
            cv_text_in(bx, by + (hd ? CAP_IN(M, bh) : 16), bw, hd ? &AF_M : &AF_S,
                       f ? lb : "OFF", cur ? T_INK : T_TEXT, bg);
        }
        if (g == GR_TS_FORM) {
            str_cpy(b, "CONTRAST:", sizeof b); fmt_int(b + 9, cfg->contrast); str_cpy(b + str_len(b), "%", 2);
            cv_text_on(box_x + 10, by + bh + (hd ? 24 : 16), &AF_S, b, T_TEXT, T_BG);
            str_cpy(b, "DEVELOP:", sizeof b); fmt_int(b + 8, cfg->develop); str_cpy(b + str_len(b), "%", 2);
            cv_text_on(box_x + 10, by + bh + (hd ? 52 : 36), &AF_S, b, T_MID, T_BG);
        } else {
            str_cpy(b, "PHRASE REP:", sizeof b); fmt_int(b + 11, (int32_t)ts_rt.ch_rep_cnt + 1);
            cv_text_on(box_x + 10, by + bh + (hd ? 24 : 16), &AF_S, b, T_TEXT, T_BG);
            str_cpy(b, "WANDER:", sizeof b); fmt_int(b + 7, ts_cfg.lf.ch_wander); str_cpy(b + str_len(b), "%", 2);
            cv_text_on(box_x + 10, by + bh + (hd ? 52 : 36), &AF_S, b, T_MID, T_BG);
        }
        return;
    }

    case GR_TS_PIECE:
    case GR_TS_LONG:
    case GR_TS_MAKE: {
        int32_t py = hd ? 46 : 28, ph = h - py - (hd ? 12 : 8);
        ul_w3_ts_right_header(g, g == GR_TS_PIECE ? "PIECE ARC" : (g == GR_TS_LONG ? "ENTRIES MIX" : "STYLE RECIPE"),
                              "LONG-FORM", tc);
        cv_rrect(box_x, py, box_w, ph, hd ? 6 : 4, T_BG, T_SURF);
        if (g == GR_TS_PIECE) {
            int32_t x_pad = box_x + 10, x_span = box_w - 20;
            int32_t bot_y = py + ph - (hd ? 24 : 18), amp_y = ph - (hd ? 72 : 48);
            int32_t prev_y = bot_y;
            cv_text_on(box_x + 10, py + (hd ? 10 : 6), &AF_S, TS_SHAPE_NAMES[ts_cfg.lf.pl_shape % TS_PL_N], T_THEME, T_BG);
            for (i = 0u; i <= 24u; i++) {
                int32_t e = ts_pl_shape_eval(i * 65535u / 24u);
                int32_t x = x_pad + (int32_t)i * x_span / 24;
                int32_t y = bot_y - ((e * amp_y) >> 15);
                if (i > 0u) cv_line_t(x_pad + (int32_t)(i - 1u) * x_span / 24, prev_y, x, y, tc, hd ? 3 : 2);
                prev_y = y;
            }
            uint32_t xq = ts_pl_x_q16();
            int32_t cx = x_pad + (int32_t)((xq * (uint32_t)x_span) >> 16);
            cv_line(cx, py + (hd ? 38 : 22), cx, bot_y + 4, T_ACCENT);
        } else if (g == GR_TS_LONG) {
            static const char *const RNM[TS_ROLE_N] = {"AUT", "BAS", "RHY", "HRM", "MEL", "ANC"};
            int32_t row_pitch = (NTRK > 4u) ? (hd ? 36 : 19) : (hd ? 76 : 38);
            for (i = 0u; i < NTRK; i++) {
                int32_t ry = py + (hd ? 14 : 6) + (int32_t)i * row_pitch;
                int32_t bw_l = hd ? (box_w - 130) : 140;
                int32_t fw = clamp((int32_t)ts_rt.ent_fade_q12[i] * bw_l / 4096, 2, bw_l);
                if (ry + (hd ? 18 : 12) > h - 4) break;
                cv_text_on(box_x + 10, ry, &AF_S, RNM[ts_guess_role(i) % TS_ROLE_N], T_TRK(i), T_BG);
                cv_rrect(box_x + (hd ? 58 : 44), ry + (hd ? 3 : 2), bw_l, hd ? 14 : 10, 3, T_RAISE, T_BG);
                cv_rrect(box_x + (hd ? 58 : 44), ry + (hd ? 3 : 2), fw, hd ? 14 : 10, 3,
                         ts_rt.ent_mute[i] ? T_DIM : T_TRK(i), T_RAISE);
                cv_text_r(box_x + box_w - 10, ry, &AF_S, ts_rt.ent_mute[i] ? "MUTE" : "ON",
                          ts_rt.ent_mute[i] ? T_DIM : T_TEXT, T_BG);
            }
        } else {
            cv_text_on(box_x + 10, py + (hd ? 16 : 8), &AF_M, TS_GEN_STYLE_NAMES[ts_cfg.lf.gen_style % 15u], T_ACCENT, T_BG);
            str_cpy(b, "SEED:", sizeof b); fmt_int(b + 5, ts_cfg.lf.gen_seed ? ts_cfg.lf.gen_seed : 1337);
            cv_text_on(box_x + 10, py + (hd ? 54 : 32), &AF_S, b, T_TEXT, T_BG);
            cv_text_on(box_x + 10, py + (hd ? 82 : 52), &AF_S,
                       ts_gen_bak.valid ? "BACKUP: READY FOR SWAP" : "TURN K4 TO CREATE",
                       ts_gen_bak.valid ? T_THEME : T_MID, T_BG);
        }
        return;
    }

    case GR_TS_LEN:
    case GR_TS_KEY:
    case GR_TS_PERF: {
        int32_t py = hd ? 46 : 28, ph = h - py - (hd ? 12 : 8);
        ul_w3_ts_right_header(g, g == GR_TS_LEN ? "NOTE LENGTHS" : (g == GR_TS_KEY ? "KEY COUPLING" : "PERF MACROS"),
                              "TESSERA", tc);
        cv_rrect(box_x, py, box_w, ph, hd ? 6 : 4, T_BG, T_SURF);
        if (g == GR_TS_LEN) {
            static const char *const NLM[6] = {"STEP", "FIXED", "GROW", "RAND", "STACC", "LEGAT"};
            int32_t bot_l = py + ph - (hd ? 20 : 12), max_bh = hd ? (ph - 62) : 90;
            cv_text_on(box_x + 10, py + (hd ? 12 : 8), &AF_S, NLM[ts_cfg.nl_shape[ti] % 6u], T_ACCENT, T_BG);
            for (i = 0u; i < 16u; i++) {
                uint32_t d = ts_nl_dur_32nds(ti, i, (uint8_t)(60u + i), run->live_held);
                int32_t bh = clamp((int32_t)d * max_bh / 32, 4, max_bh);
                cv_rrect(box_x + (hd ? 10 : 6) + (int32_t)i * (hd ? 22 : 13), bot_l - bh, hd ? 15 : 9, bh, 2,
                         ((run->step_idx & 15u) == i) ? T_TEXT : tc, T_BG);
            }
        } else if (g == GR_TS_KEY) {
            for (i = 0u; i < 4u; i++) {
                int32_t ry = py + (hd ? 24 : 10) + (int32_t)i * (hd ? 76 : 38);
                uint32_t rt = (uint32_t)clamp(trk[i].p[P_ROOT], 0, 11);
                cv_text_on(box_x + 12, ry, &AF_S, N_NOTE[rt], T_TRK(i), T_BG);
                cv_text_r(box_x + box_w - 12, ry, &AF_S, N_SCALE[clamp(trk[i].p[P_SCALE], 0, (int32_t)TP[P_SCALE].max)],
                          T_TEXT, T_BG);
            }
        } else {
            for (i = 0u; i < 4u; i++) {
                int32_t ry = py + (hd ? 24 : 10) + (int32_t)i * (hd ? 76 : 38);
                int32_t v = ts_cfg.perf_macro[i];
                int32_t mx = box_x + (hd ? 76 : 58), mw = box_w - (hd ? 94 : 76), mid_m = mx + mw / 2;
                int32_t px = mid_m + (v * (mw / 2 - 2)) / 100;
                int32_t lx = px < mid_m ? px : mid_m, bbw = px < mid_m ? (mid_m - px) : (px - mid_m);
                if (bbw < 2) bbw = 2;
                b[0] = 'M'; b[1] = (char)('1' + i); b[2] = 0;
                cv_text_on(box_x + 12, ry, &AF_S, b, T_TRK(i), T_BG);
                cv_rrect(mx, ry + (hd ? 4 : 3), mw, hd ? 14 : 10, 3, T_RAISE, T_BG);
                cv_rect(mid_m, ry + (hd ? 4 : 3), 1, hd ? 14 : 10, T_MID);
                cv_rrect(lx, ry + (hd ? 5 : 4), bbw, hd ? 12 : 8, 2, T_TRK(i), T_RAISE);
            }
        }
        return;
    }

    case GR_GEN:
    case GR_GEN2:
    case GR_GEN3:
    case GR_GEN4: {
        int32_t top_y = hd ? 46 : 28, r_step = hd ? 48 : 28, r_h = hd ? 40 : 22;
        cv_text_on(box_x + 2, top_y, &AF_S, "4-TRACK GEN TELEMETRY", T_TEXT, T_SURF);
        for (i = 0u; i < 4u; i++) {
            int32_t ry = top_y + (hd ? 26 : 18) + (int32_t)i * r_step;
            uint32_t j, cnt = 0u, slen = (uint32_t)clamp(trk[i].p[P_SLEN], 1, NSTEP);
            int32_t bw_t = hd ? (box_w - 110) : 118;
            for (j = 0u; j < slen; j++)
                if (trk[i].step[j].time == ST_NOTE && (trk[i].step[j].n || trk[i].step[j].hit)) cnt++;
            cv_rrect(box_x + 2, ry, box_w - 4, r_h, 4, (i == ti) ? T_RAISE : T_BG, T_SURF);
            b[0] = 'T'; b[1] = (char)('1' + i); b[2] = 0;
            cv_text_on(box_x + 8, ry + (hd ? CAP_IN(S, r_h) : 5), &AF_S, b, T_TRK(i), (i == ti) ? T_RAISE : T_BG);
            cv_rrect(box_x + (hd ? 48 : 38), ry + (hd ? 14 : 7), bw_t, hd ? 12 : 8, 2, T_SURF, (i == ti) ? T_RAISE : T_BG);
            cv_rrect(box_x + (hd ? 48 : 38), ry + (hd ? 14 : 7), clamp((int32_t)cnt * bw_t / (int32_t)slen, 2, bw_t),
                     hd ? 12 : 8, 2, T_TRK(i), T_SURF);
            fmt_int(b, (int32_t)cnt);
            cv_text_r(box_x + box_w - 8, ry + (hd ? CAP_IN(S, r_h) : 5), &AF_S, b, T_TEXT, (i == ti) ? T_RAISE : T_BG);
        }
        if (h >= 190) {
            int32_t vy = hd ? 274 : 166;
            int32_t max_bh = hd ? (h - vy - 36) : 44;
            cv_text_on(box_x + 2, vy, &AF_S, "VELOCITY / STEP PROFILE", T_MID, T_SURF);
            for (i = 0u; i < 16u; i++) {
                const step_t *st = &trk[ti].step[i];
                int32_t bh = (st->time == ST_NOTE) ? clamp((int32_t)step_vel(st) * max_bh / 127, 4, max_bh) : 3;
                cv_rrect(box_x + (hd ? 8 : 4) + (int32_t)i * (hd ? 22 : 13), h - (hd ? 16 : 18) - bh, hd ? 15 : 9, bh, 2,
                         (st->flags & SF_ACCENT) ? T_ACCENT : (st->time == ST_NOTE ? tc : T_DIM), T_SURF);
            }
        }
        return;
    }

    case GR_CAP: {
        int32_t top_y = hd ? 46 : 28, r_step = hd ? 74 : 36, r_h = hd ? 62 : 30;
        cap_ensure_defaults();
        cv_text_on(box_x + 2, top_y, &AF_S, "CAPTURE BUFFER & TX MAP", T_TEXT, T_SURF);
        for (i = 0u; i < 4u; i++) {
            int32_t ry = top_y + (hd ? 26 : 18) + (int32_t)i * r_step;
            uint16_t bg = (i == ti) ? T_RAISE : T_BG;
            uint8_t tx = ul_opq[i].tx_ch ? ul_opq[i].tx_ch : (uint8_t)(mch_get(i) + 1u);
            int32_t bw_c = box_w - 22;
            if (ry + r_h > h - (hd ? 34 : 22)) break;
            cv_rrect(box_x + 2, ry, box_w - 4, r_h, 4, bg, T_SURF);
            b[0] = 'T'; b[1] = (char)('1' + i); b[2] = ' ';
            str_cpy(b + 3, N_CAP_ST[cap.state[i] % 3u], 6);
            cv_text_on(box_x + 10, ry + (hd ? 8 : 3), &AF_S, b, T_TRK(i), bg);
            str_cpy(b, "TX", 3); fmt_int(b + 2, tx);
            cv_text_r(box_x + box_w - 10, ry + (hd ? 8 : 3), &AF_S, b, T_TEXT, bg);
            cv_rrect(box_x + 10, ry + (hd ? 38 : 18), bw_c, hd ? 12 : 6, 3, T_SURF, bg);
            cv_rrect(box_x + 10, ry + (hd ? 38 : 18), clamp((int32_t)cap.rn[i] * bw_c / (int32_t)CAP_N, 2, bw_c),
                     hd ? 12 : 6, 3, cap.state[i] == 1u ? T_ACCENT : T_TRK(i), T_SURF);
        }
        cv_text_on(box_x + 2, h - (hd ? 28 : 18), &AF_S, "K1:LEN  K2:QNT  K3:REC/PLY  K4:WIPE", T_MID, T_SURF);
        return;
    }

    case GR_OPQ: {
        int32_t top_y = hd ? 46 : 28, r_step = hd ? 56 : 28, r_h = hd ? 48 : 22;
        ul_mpe_ensure_defaults();
        cv_text_on(box_x + 2, top_y, &AF_S, "TX TRIGGER & CHANCE MAP", T_TEXT, T_SURF);
        for (i = 0u; i < 4u; i++) {
            int32_t ry = top_y + (hd ? 26 : 18) + (int32_t)i * r_step;
            uint16_t bg = (i == ti) ? T_RAISE : T_BG;
            cv_rrect(box_x + 2, ry, box_w - 4, r_h, 4, bg, T_SURF);
            b[0] = 'T'; b[1] = (char)('1' + i); b[2] = ' ';
            if (!ul_opq[i].tx_ch) str_cpy(b + 3, "AUTO", 5);
            else { str_cpy(b + 3, "CH", 3); fmt_int(b + 5, ul_opq[i].tx_ch); }
            cv_text_on(box_x + 10, ry + (hd ? CAP_IN(S, r_h) : 5), &AF_S, b, T_TRK(i), bg);
            str_cpy(b, "P:", 3); fmt_int(b + 2, ul_opq[i].cv_prob);
            str_cpy(b + str_len(b), "%  +/-", 7); fmt_int(b + str_len(b), ul_opq[i].cv_range);
            cv_text_r(box_x + box_w - 10, ry + (hd ? CAP_IN(S, r_h) : 5), &AF_S, b, T_TEXT, bg);
        }
        if (h >= 190) {
            str_cpy(b, "MPE BEND: +/-", sizeof b);
            fmt_int(b + 13, ul_mpe_cfg.bend_semi);
            str_cpy(b + str_len(b), "st", 3);
            cv_text_on(box_x + 2, h - (hd ? 56 : 36), &AF_S, b, song.g[G_ROUTE] == ROUTE_MPE ? T_ACCENT : T_MID, T_SURF);
            cv_text_on(box_x + 2, h - (hd ? 28 : 18), &AF_S, "K1:TX  K2:PROB  K3:RNG  K4:MPE", T_DIM, T_SURF);
        }
        return;
    }

    default: {
        /* GR_TS_MIX fallback */
        int32_t top_y = hd ? 46 : 28, r_step = hd ? 76 : 38, r_h = hd ? 66 : 32;
        cv_text_on(box_x + 2, top_y, &AF_S, "TESSERA TRACK MIX", T_TEXT, T_SURF);
        for (i = 0u; i < 4u; i++) {
            int32_t ry = top_y + (hd ? 28 : 20) + (int32_t)i * r_step;
            uint16_t bg = (i == ti) ? T_RAISE : T_BG;
            int32_t bw_m = box_w - 22;
            if (ry + r_h > h - 6) break;
            cv_rrect(box_x + 2, ry, box_w - 4, r_h, 4, bg, T_SURF);
            b[0] = 'T'; b[1] = (char)('1' + i); b[2] = ' ';
            str_cpy(b + 3, ts_cfg.trk[i].mode ? TS_ENG_NAMES[ts_cfg.trk[i].mode % TS_ENG_COUNT] : "STEP", 8);
            cv_text_on(box_x + 10, ry + (hd ? 10 : 4), &AF_S, b, T_TRK(i), bg);
            cv_rrect(box_x + 10, ry + (hd ? 40 : 19), bw_m, hd ? 14 : 6, 3, T_SURF, bg);
            cv_rrect(box_x + 10, ry + (hd ? 40 : 19), clamp((int32_t)trk[i].p[P_LEVEL] * bw_m / 127, 2, bw_m),
                     hd ? 14 : 6, 3, T_TRK(i), T_SURF);
        }
        return;
    }
    }
}

/* ============================================================================
 * 3. RIGHT-PANE ENGINE EDIT VISUALIZER (ul_w3_draw_edit_right_480)
 * ============================================================================ */
static void ul_w3_draw_edit_right_480(const page_t *pg, const track_t *t, uint32_t ti, uint16_t tc, int32_t h)
{
    uint32_t eng = t->eng_req % NENGINES;
    const engine_t *e = ENGINES[eng];
    uint32_t efam = ul_efam_of_eng(eng);
    char pn[UL_PNAME_MAX], b[40];
    uint32_t i, vc = 0u;
    int32_t rw = (int32_t)(cv_w ? cv_w : (ul_is_hd() ? (int32_t)(ul_lay.host_w ? ul_lay.host_w - ul_half_w() : 400u) : 240));
    int32_t hd = (ul_is_hd() && rw >= 360 && h >= 240);
    int32_t box_x = hd ? 14 : 10, box_w = rw - (hd ? 28 : 20);
    static const char *const VMODE[4] = {"POLY", "MONO", "LEGT", "UNIS"};

    for (i = 0u; i < NVOICE; i++)
        if (t->v[i].active) vc++;
    sound_name(t, pn);

    /* Top Header: Page Title + Engine Name */
    if (hd) {
        cv_text_on(14, 10, &AF_M, pg->title, T_THEME, T_SURF);
        cv_text_r(rw - 14, 12, &AF_S, e->name, T_ACCENT, T_SURF);
        cv_rect(14, 40, rw - 28, 1, T_RAISE);
    } else {
        cv_text_on(12, 5, &AF_S, pg->title, T_THEME, T_SURF);
        cv_text_r(226, 5, &AF_S, e->name, T_ACCENT, T_SURF);
        cv_rect(12, 19, 216, 1, T_RAISE);
    }

    /* Top Telemetry + Active Voice LEDs (16 slots w/ gate & env height) */
    {
        int32_t ty = hd ? 46 : 22, th = hd ? 66 : 40;
        int32_t vx_step = hd ? 18 : 10, vw = hd ? 13 : 7, led_y = hd ? 102 : 58, led_max = hd ? 22 : 14;
        cv_rrect(box_x, ty, box_w, th, hd ? 5 : 4, T_BG, T_SURF);
        cv_free_text(box_x + 8, ty + (hd ? 6 : 3), &AF_S, pn[0] ? pn : "INIT SOUND", T_TEXT, T_BG, hd ? 220 : 146);
        str_cpy(b, "T", sizeof b); b[1] = (char)('1' + ti); b[2] = ' '; b[3] = 0;
        str_cpy(b + 3, VMODE[t->p[P_VOICE] & 3u], sizeof b - 3);
        cv_text_r(box_x + box_w - 8, ty + (hd ? 6 : 3), &AF_S, b, tc, T_BG);

        for (i = 0u; i < 16u; i++) {
            int32_t vx = box_x + 8 + (int32_t)i * vx_step;
            const voice_t *v = &t->v[i % NVOICE];
            cv_rect(vx, led_y - 2, vw, 2, T_RAISE);
            if (v->active) {
                int32_t eh = clamp((v->env_out * led_max) / 32768, 3, led_max);
                cv_rrect(vx, led_y - eh, vw, eh, 1, v->gate ? T_ACCENT : tc, T_BG);
            }
        }
        str_cpy(b, "V:", sizeof b);
        fmt_int(b + 2, (int32_t)vc);
        cv_text_r(box_x + box_w - 8, ty + (hd ? 34 : 22), &AF_S, b, vc ? T_ACCENT : T_MID, T_BG);
    }

    /* Middle: Engine-Category Adaptive Visual */
    if (h >= 190) {
        int32_t my = hd ? 120 : 66, mh = hd ? 126 : 80;
        int32_t inner_w = box_w - 16;
        cv_rrect(box_x, my, box_w, mh, hd ? 5 : 4, T_BG, T_SURF);
        if (e->oneshot || eng == ENGI_DRUM || eng == ENGI_DRUMX || eng == ENGI_HEX) {
            static const char *const DL[8] = {"BD", "SD", "CP", "HH", "OH", "TM", "RD", "BL"};
            int32_t d_step = hd ? 44 : 26, d_w = hd ? 32 : 18, d_bot = my + (hd ? 94 : 62), d_max = hd ? 62 : 42;
            cv_text_on(box_x + 8, my + (hd ? 6 : 4), &AF_S, "DRUM KIT LANE ENERGY", T_MID, T_BG);
            for (i = 0u; i < 8u; i++) {
                int32_t bx = box_x + 10 + (int32_t)i * d_step;
                int32_t lvl = clamp((int32_t)t->p[P_LN0 + i], 0, 127);
                int32_t bh = clamp(lvl * d_max / 127, 4, d_max);
                cv_rrect(bx, d_bot - bh, d_w, bh, 2, tc, T_BG);
                cv_text_in(bx, d_bot + (hd ? 6 : 3), d_w, &AF_S, DL[i], T_MID, T_BG);
            }
        } else if (e->sampled || e == &ENG_GRAIN || eng == ENGI_BEADS || eng == ENGI_STRETCH || eng == ENGI_GRNSM) {
            cv_text_on(box_x + 8, my + (hd ? 6 : 4), &AF_S, "GRAIN / SAMPLE CLOUD", T_MID, T_BG);
            int32_t span = inner_w - 12;
            int32_t pos_x = box_x + 10 + (clamp((int32_t)t->p[P_E1], 0, 127) * span) / 127;
            int32_t win_w = clamp((clamp((int32_t)t->p[P_E2], 0, 127) * (hd ? 130 : 80)) / 127 + 20, 20, hd ? 150 : 96);
            int32_t fy = my + (hd ? 34 : 24), fh = mh - (hd ? 46 : 36);
            cv_line(box_x + 8, my + mh / 2 + 6, box_x + box_w - 8, my + mh / 2 + 6, T_RAISE);
            cv_frame(clamp(pos_x - win_w / 2, box_x + 8, box_x + box_w - 8 - win_w), fy, win_w, fh, T_THEME);
            for (i = 0u; i < 12u; i++) {
                uint32_t sd = (uint32_t)(t->p[P_E0] * 31 + t->p[P_E3] * 17 + (int32_t)i * 73);
                int32_t gx = clamp(pos_x - win_w / 2 + (int32_t)(sd % (uint32_t)win_w), box_x + 10, box_x + box_w - 12);
                int32_t gy = fy + 6 + (int32_t)((sd >> 4) % (uint32_t)(fh - 12));
                ul_w3_disc(gx, gy, (i & 1u) ? (hd ? 3 : 2) : (hd ? 5 : 3), (i & 1u) ? tc : T_ACCENT, T_BG);
            }
        } else if (efam == UL_EFAM_FM || efam == UL_EFAM_EXP || eng == ENGI_ADDTV || eng == ENGI_SURGE || eng == ENGI_VITALIS ||
                   eng == ENGI_WAVE || eng == ENGI_DWAVE || eng == ENGI_CZ || eng == ENGI_SID) {
            cv_text_on(box_x + 8, my + (hd ? 6 : 4), &AF_S, "HARMONIC SPECTRUM", T_MID, T_BG);
            int32_t bright = clamp((int32_t)t->p[P_E1] + (int32_t)t->p[P_E4], 16, 254);
            int32_t fold = clamp((int32_t)t->p[P_E2], 0, 127);
            int32_t h_max = hd ? 82 : 52;
            for (i = 0u; i < 16u; i++) {
                int32_t rolloff = (int32_t)(i + 1u) * (270 - bright) / (hd ? 16 : 22);
                int32_t harm = clamp(h_max - rolloff + (((i & 1u) ? fold : fold / 2) / 5), 4, h_max);
                cv_rrect(box_x + 10 + (int32_t)i * (hd ? 22 : 13), my + mh - 8 - harm, hd ? 15 : 9, harm, 2,
                         i == 0u ? T_ACCENT : tc, T_BG);
            }
        } else if (efam == UL_EFAM_MI || eng == ENGI_PHYS || eng == ENGI_PHYS2 || eng == ENGI_FRODHES ||
                   eng == ENGI_VOXPRO || eng == ENGI_VOXSING) {
            cv_text_on(box_x + 8, my + (hd ? 6 : 4), &AF_S, "MODAL / FORMANT MODES", T_MID, T_BG);
            int32_t damp = clamp((int32_t)t->p[P_E4], 0, 127);
            int32_t inharm = clamp((int32_t)t->p[P_E2], 0, 127);
            int32_t m_max = hd ? 80 : 50;
            for (i = 0u; i < 12u; i++) {
                int32_t bx = box_x + 12 + (int32_t)i * (hd ? 28 : 16) + ((inharm * (int32_t)(i & 3u)) / 48);
                int32_t bh = clamp(m_max - (int32_t)i * (140 - damp) / (hd ? 30 : 40), 6, m_max);
                cv_rrect(clamp(bx, box_x + 8, box_x + box_w - 20), my + mh - 8 - bh, hd ? 14 : 8, bh, 2,
                         (i % 3u == 0u) ? T_ACCENT : tc, T_BG);
            }
        } else {
            /* VA / Polysynth Multi-Osc + Filter Response */
            int32_t cut = clamp((int32_t)t->p[P_E4], 0, 127);
            int32_t res = clamp((int32_t)t->p[P_E5], 0, 127);
            int32_t ft = t->p[P_FTYPE] % 3;
            int32_t x_pad = box_x + 10, x_span = box_w - 20;
            int32_t cut_x = x_pad + (cut * x_span) / 127;
            int32_t base_y = my + mh - (hd ? 16 : 14), amp_r = hd ? 62 : 38;
            int32_t prev_y = base_y - amp_r / 2;
            cv_text_on(box_x + 8, my + (hd ? 6 : 4), &AF_S, "OSC + FILTER RESPONSE", T_MID, T_BG);
            cv_text_r(box_x + box_w - 8, my + (hd ? 6 : 4), &AF_S, ft == 0 ? "LP" : (ft == 1 ? "BP" : "HP"), T_ACCENT, T_BG);
            cv_line(x_pad, base_y, x_pad + x_span, base_y, T_RAISE);
            for (i = 0u; i < 32u; i++) {
                int32_t x = x_pad + (int32_t)i * x_span / 31;
                int32_t d = x - cut_x;
                int32_t resp = amp_r;
                if (ft == 0 && d > 0) resp = clamp(amp_r - d * (amp_r - 2) / (hd ? 110 : 70), 2, amp_r);
                else if (ft == 2 && d < 0) resp = clamp(amp_r + d * (amp_r - 2) / (hd ? 110 : 70), 2, amp_r);
                else if (ft == 1) resp = clamp(amp_r - (d < 0 ? -d : d) * (amp_r - 2) / (hd ? 84 : 52), 2, amp_r);
                if (d > -24 && d < 24) resp = clamp(resp + (res * (24 - (d < 0 ? -d : d))) / (hd ? 80 : 96), 2, amp_r + 18);
                int32_t y = base_y - resp;
                if (i > 0u) cv_line_t(x_pad + (int32_t)(i - 1u) * x_span / 31, prev_y, x, y, tc, hd ? 3 : 2);
                prev_y = y;
            }
        }
    }

    /* Bottom Compact 2x4 Readout Strip for P_E0..P_E7 */
    {
        int32_t y_base = hd ? 254 : ((h >= 190) ? 150 : 68);
        int32_t row_step = hd ? 38 : ((h >= 190) ? 21 : 22);
        int32_t cell_h = hd ? 32 : 18;
        int32_t cell_w = hd ? ((box_w - 8) / 2) : 108;
        int32_t col_step = cell_w + (hd ? 8 : 4);
        for (i = 0u; i < 8u; i++) {
            uint32_t pid = P_E0 + i;
            const param_desc_t *d = track_desc(t, pid);
            char val[14], fit_val[14];
            const char *u = "";
            int32_t col_i = (int32_t)(i & 1u), row_i = (int32_t)(i >> 1);
            int32_t bx = box_x + col_i * col_step, by = y_base + row_i * row_step;
            int32_t ty_txt = by + (hd ? CAP_IN(S, cell_h) : 3);
            if (by + cell_h > h - 4) continue;
            cv_rrect(bx, by, cell_w, cell_h, hd ? 4 : 2, T_BG, T_SURF);
            if (d && d->label && d->label[0] && d->label[0] != '-') {
                param_format(d, t->p[pid], val, &u);
                cv_free_text(bx + (hd ? 8 : 4), ty_txt, &AF_S, d->label, T_MID, T_BG, hd ? 78 : 46);
                text_fit(fit_val, sizeof fit_val, val, &AF_S, hd ? 82 : 48);
                cv_text_r(bx + cell_w - (hd ? 8 : 4), ty_txt, &AF_S, fit_val, T_TEXT, T_BG);
            } else {
                cv_text_on(bx + (hd ? 8 : 4), ty_txt, &AF_S, "--", T_DIM, T_BG);
            }
        }
    }
}

#endif /* UNLEASHED_UL_UI_W3_480_H */
