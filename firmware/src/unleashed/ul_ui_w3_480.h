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
    int32_t slot_h = (h >= 200) ? 32 : 22;
    int32_t gap = (h >= 200) ? 4 : 2;
    char b[24];
    (void)c;

    for (k = 0u; k < NMSLOT; k++) {
        const int16_t *p = &t->p[P_M1SRC + 3u * k];
        if (p[0] && p[1] && p[2]) act++;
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
            int32_t lw = px < 120 ? (120 - px) : (px - 120);
            if (lw < 2) lw = 2;
            cv_rrect(16, y + 20, 208, 7, 2, T_SURF, bg);
            cv_rect(120, y + 21, 1, 5, T_MID);
            cv_rrect(lx, y + 21, lw, 5, 1, on ? (sig_q15 < 0 ? T_ACCENT : T_THEME) : T_DIM, T_SURF);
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
    int32_t px0 = 10, py0 = 24, pw = 220, ph = h > 68 ? (h - 48) : 60;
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

    /* Top header + touch HOLD badge at exact (174, 4, 54, 18) hit coordinates */
    cv_text_on(12, 6, &AF_S, xc->hold ? "XYZ 3D [HOLD]" : "XYZ 3D [LIVE]",
               xc->hold ? T_ACCENT : tc, T_SURF);
    cv_rrect(174, 4, 54, 16, 3, xc->hold ? T_ACCENT : T_RAISE, T_SURF);
    cv_text_in(174, 6, 54, &AF_S, "HOLD", xc->hold ? T_INK : T_TEXT, xc->hold ? T_ACCENT : T_RAISE);

    cv_rrect(px0, py0, pw, ph, 4, T_BG, T_SURF);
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
        if (front) cv_line_t(vx[a], vy[a], vx[b], vy[b], ecol, 2);
        else       cv_line(vx[a], vy[a], vx[b], vy[b], ecol);
    }
    for (i = 0u; i < 8u; i++)
        ul_w3_disc(vx[i], vy[i], vz[i] > 0 ? 2 : 1, vz[i] > 0 ? T_TEXT : T_MID, T_BG);

    /* Live XYZ tip vector inside the cube */
    {
        int32_t tx = clamp(cx + ((int32_t)xc->x_off * (pw / 2 - 14)) / 64, px0 + 6, px0 + pw - 7);
        int32_t ty = clamp(cy - ((int32_t)xc->y_off * (ph / 2 - 14)) / 64, py0 + 6, py0 + ph - 7);
        int32_t tr = 4 + ((int32_t)xc->z * 7) / 127;
        cv_line_t(cx, cy, tx, ty, T_THEME, 2);
        ul_w3_ring(tx, ty, tr + 2, T_ACCENT);
        ul_w3_disc(tx, ty, tr, xc->hold ? T_ACCENT : tc, T_BG);
    }

    /* Bottom telemetry */
    str_cpy(info, "X:", sizeof info);
    ul_w3_fmt_signed(info + str_len(info), xc->x_off);
    str_cpy(info + str_len(info), " Y:", sizeof info - str_len(info));
    ul_w3_fmt_signed(info + str_len(info), xc->y_off);
    str_cpy(info + str_len(info), " Z:", sizeof info - str_len(info));
    fmt_int(info + str_len(info), xc->z);
    cv_text_on(12, h - 18, &AF_S, info, T_MID, T_SURF);
    cv_text_r(228, h - 18, &AF_S, "[EDIT] HOLD", T_DIM, T_SURF);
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
    if (ul_w3_is_seq_fam_graph(g))
        return; /* draw_graph_right_480 already rendered FAM_SEQ header in y=6..24 */
    cv_rrect(10, 6, 128, 15, 3, tc, T_SURF);
    cv_text_in(10, 8, 128, &AF_S, title, T_INK, tc);
    cv_text_r(228, 8, &AF_S, badge, T_MID, T_SURF);
    cv_rect(10, 24, 220, 1, T_RAISE);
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
    int32_t wh_y = 28, wh_h = (h >= 195) ? 104 : (h - 56);
    int32_t cx = 72, cy = wh_y + wh_h / 2, rad = clamp(wh_h / 2 - 10, 22, 42);
    cv_rrect(10, wh_y, 220, wh_h, 4, T_BG, T_SURF);
    ul_w3_ring(cx, cy, rad, T_RAISE);
    ul_w3_ring(cx, cy, rad - 8, T_DIM);

    /* 12-TET outer ticks */
    for (i = 0u; i < 12u; i++) {
        float ang = 6.2831853f * (float)i / 12.0f - 1.5707963f;
        int32_t tx = cx + (int32_t)(fm_cosf(ang) * (float)(rad + 3));
        int32_t ty = cy + (int32_t)(fm_sinf(ang) * (float)(rad + 3));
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
        ul_w3_disc(nx, ny, (is_act || is_usr) ? 3 : 2, is_act ? T_ACCENT : (is_root ? T_THEME : tc), T_BG);
    }

    /* Right side of wheel: live note & cent deviation telemetry */
    {
        uint8_t probe_n = run->last_note ? run->last_note : (uint8_t)(60 + trk[ti].p[P_ROOT]);
        int32_t c10 = ts_micro_pitch_c10(ti, &trk[ti], probe_n, 0);
        note_name(b, probe_n);
        cv_text_on(130, wh_y + 8, &AF_M, b, run->last_note ? T_ACCENT : T_TEXT, T_BG);
        ul_w3_fmt_signed(b, c10 / 10);
        str_cpy(b + str_len(b), ".", 2);
        fmt_int(b + str_len(b), (c10 < 0 ? -c10 : c10) % 10);
        str_cpy(b + str_len(b), "c", 2);
        cv_text_on(130, wh_y + 28, &AF_S, b, T_THEME, T_BG);

        str_cpy(b, "RT:", sizeof b);
        str_cpy(b + 3, N_NOTE[clamp(trk[ti].p[P_ROOT], 0, 11)], 4);
        cv_text_on(130, wh_y + 48, &AF_S, b, T_MID, T_BG);

        uint32_t ksel = ul_kbm_sel[ti % NTRK];
        cv_text_fit(130, wh_y + 66, &AF_S, ksel ? ul_kbm_name(ksel - 1u) : "KBM:LIN",
                    ksel ? T_ACCENT : T_DIM, T_BG, 92);
    }

    /* Lower Cents Deviation Strip (-50c..+50c) */
    if (h >= 190) {
        int32_t dy = wh_y + wh_h + 6, dh = h - dy - 24;
        int32_t mid_d = dy + dh / 2;
        uint32_t show_n = cnt > 16u ? 16u : cnt;
        int32_t cw = 204 / (int32_t)show_n;
        cv_rrect(10, dy, 220, dh, 4, T_BG, T_SURF);
        cv_line(14, mid_d, 224, mid_d, T_RAISE);
        cv_text_on(14, dy + 3, &AF_S, "+50c", T_DIM, T_BG);
        cv_text_on(14, dy + dh - 14, &AF_S, "-50c", T_DIM, T_BG);
        for (i = 0u; i < show_n; i++) {
            uint32_t deg = (cnt > 16u) ? ((ts_ui_usr_deg + i) % cnt) : i;
            int32_t c100 = ptbl ? ptbl[deg] : ((int32_t)deg * 10000 + (ms == TS_MICRO_COUNT + 1u ? (int32_t)ts_cfg.user_scale_c10[deg] * 10 : 0));
            int32_t near12 = ((c100 + 5000) / 10000) * 10000;
            int32_t dev_c = (ms == TS_MICRO_COUNT + 1u) ? (ts_cfg.user_scale_c10[deg] / 10) : ((c100 - near12) / 100);
            int32_t bh = clamp(dev_c * (dh / 2 - 6) / 50, -(dh / 2 - 6), dh / 2 - 6);
            int32_t bx = 42 + (int32_t)i * ((182) / (int32_t)show_n);
            int sel = (ms == TS_MICRO_COUNT + 1u && deg == (ts_ui_usr_deg % 12u));
            (void)cw;
            cv_rrect(bx, bh >= 0 ? mid_d - bh : mid_d, 8, bh ? (bh > 0 ? bh : -bh) : 2, 1,
                     sel ? T_TEXT : (deg == active_deg && run->last_note ? T_ACCENT : tc), T_BG);
        }
        cv_text_on(12, h - 18, &AF_S, ms == TS_MICRO_COUNT + 1u ? "K3:DEG K4:CENTS" : "K1:SCALE K2:DX7 K4:KBM", T_MID, T_SURF);
    }
}

static void ul_w3_draw_ts_land_right(uint32_t g, uint32_t ti, uint16_t tc, int32_t h)
{
    uint32_t i, pc_bins[12] = {0}, total_n = 0u;
    int32_t map_y = 28, map_h = (h >= 195) ? 108 : (h - 48);
    int32_t ax_x = 120, ax_y = map_y + map_h / 2;
    int32_t prev_x = -1, prev_y = -1;
    char b[28];

    ul_w3_ts_right_header(g, "LANDSCAPE TOPOLOGY", "ATTRACTOR", tc);

    /* 2D Harmonic/Density Attractor Map + Trajectory Trail */
    cv_rrect(10, map_y, 220, map_h, 4, T_BG, T_SURF);
    cv_line(ax_x, map_y + 4, ax_x, map_y + map_h - 5, T_RAISE);
    cv_line(14, ax_y, 226, ax_y, T_RAISE);
    cv_text_on(15, map_y + 3, &AF_S, "PITCH CLASS x VEL", T_MID, T_BG);

    for (i = 0u; i < 16u; i++) {
        uint32_t idx = (ts_rt.land_w + i) & 15u;
        uint8_t n = ts_rt.land_n[idx];
        uint8_t tr = ts_rt.land_t[idx] % NTRK;
        uint8_t vel = ts_rt.land_v[idx];
        if (!n) continue;
        total_n++;
        pc_bins[n % 12u]++;
        int32_t px = 18 + (int32_t)(n % 12u) * 184 / 11;
        int32_t py = map_y + map_h - 8 - clamp((int32_t)vel * (map_h - 24) / 127, 0, map_h - 24);
        if (prev_x >= 0)
            cv_line(prev_x, prev_y, px, py, ux_mix(T_BG, T_TRK(tr), 55));
        ul_w3_disc(px, py, (i == 15u) ? 4 : 2, T_TRK(tr), T_BG);
        prev_x = px; prev_y = py;
    }
    /* Real X/Y attractor cursor from active track generator / energy */
    {
        const ts_trk_cfg_t *cfg = &ts_cfg.trk[ti];
        int32_t cx_cur = 18 + ((int32_t)(ts_run[ti].last_note ? (ts_run[ti].last_note % 12u) * 23u : cfg->grd_x) * 184) / 255;
        int32_t cy_cur = map_y + map_h - 8 - ((int32_t)clamp(((int32_t)ts_rt.energy_q15 + 32768) * 100 / 65535, 0, 100) * (map_h - 24)) / 100;
        ul_w3_ring(cx_cur, cy_cur, 6, T_ACCENT);
        ul_w3_disc(cx_cur, cy_cur, 3, T_THEME, T_BG);
    }

    /* Live Pitch-Class Density Histogram */
    if (h >= 190) {
        int32_t hy = map_y + map_h + 6, hh = h - hy - 22;
        uint32_t max_b = 1u;
        if (!total_n) {
            for (i = 0u; i < 16u; i++)
                if (trk[ti].step[i].time == ST_NOTE && trk[ti].step[i].n)
                    pc_bins[trk[ti].step[i].note[0] % 12u]++;
        }
        for (i = 0u; i < 12u; i++) if (pc_bins[i] > max_b) max_b = pc_bins[i];
        cv_rrect(10, hy, 220, hh, 4, T_BG, T_SURF);
        cv_text_on(15, hy + 3, &AF_S, "HARMONIC DENSITY", T_MID, T_BG);
        for (i = 0u; i < 12u; i++) {
            int32_t bx = 18 + (int32_t)i * 17;
            int32_t bh = pc_bins[i] ? clamp((int32_t)pc_bins[i] * (hh - 20) / (int32_t)max_b, 4, hh - 20) : 2;
            cv_rrect(bx, hy + hh - 4 - bh, 12, bh, 1, pc_bins[i] ? tc : T_DIM, T_BG);
        }
        str_cpy(b, "EV:", sizeof b);
        fmt_int(b + 3, (int32_t)total_n);
        str_cpy(b + str_len(b), "  ENRG:", sizeof b - str_len(b));
        fmt_int(b + str_len(b), clamp(((int32_t)ts_rt.energy_q15 + 32768) * 100 / 65535, 0, 100));
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(12, h - 18, &AF_S, b, T_MID, T_SURF);
    }
}

static void ul_w3_draw_ts_cords_right(uint32_t g, uint32_t ti, uint16_t tc, int32_t h)
{
    uint32_t sel_ci = ts_ui_cord_sel % TS_CORD_LIVE;
    uint32_t i;
    int32_t web_y = 28, web_h = (h >= 195) ? 94 : (h - 48);
    char b[32];

    if (g == GR_TS_MATRIX) {
        uint32_t midx = TS_CORD_LIVE;
        if (ts_mx_cell(ts_ui_mx_from, ts_ui_mx_to, ts_ui_mx_k, &midx) && midx < TS_CORD_LIVE)
            sel_ci = midx;
    }

    ul_w3_ts_right_header(g, g == GR_TS_MATRIX ? "MATRIX PATCH WEB" : "CORD ROUTING WEB", "16 CORDS", tc);

    /* Visual Node-to-Node Routing Web (T1..T4 Left -> T1..T4 Right) */
    cv_rrect(10, web_y, 220, web_h, 4, T_BG, T_SURF);
    for (i = 0u; i < TS_CORD_LIVE; i++) {
        const ts_cord_t *cd = &ts_cfg.cords[i];
        if (!cd->on || !cd->src || !cd->dst) continue;
        int32_t sy = web_y + 12 + (int32_t)(cd->src_trk % NTRK) * ((web_h - 24) / 3);
        int32_t dy = web_y + 12 + (int32_t)(cd->dst_trk % NTRK) * ((web_h - 24) / 3);
        int sel = (i == sel_ci);
        uint16_t lc = sel ? T_ACCENT : ux_mix(T_BG, T_TRK(cd->src_trk % NTRK), 65);
        if (sel) cv_line_t(46, sy, 194, dy, lc, 2);
        else     cv_line(46, sy, 194, dy, lc);
    }
    for (i = 0u; i < NTRK; i++) {
        int32_t ny = web_y + 12 + (int32_t)i * ((web_h - 24) / 3);
        char tn[3] = {'T', (char)('1' + i), 0};
        cv_rrect(16, ny - 8, 28, 16, 3, T_SURF, T_BG);
        cv_text_in(16, ny - 6, 28, &AF_S, tn, T_TRK(i), T_SURF);
        cv_rrect(196, ny - 8, 28, 16, 3, T_SURF, T_BG);
        cv_text_in(196, ny - 6, 28, &AF_S, tn, T_TRK(i), T_SURF);
    }

    /* Live Modulation Depth Meters for Active Cords */
    if (h >= 190) {
        int32_t my = web_y + web_h + 6;
        uint32_t shown = 0u;
        for (i = 0u; i < TS_CORD_LIVE && shown < 4u; i++) {
            uint32_t ci = (sel_ci + i) % TS_CORD_LIVE;
            const ts_cord_t *cd = &ts_cfg.cords[ci];
            if (i > 0u && (!cd->on || !cd->src || !cd->dst)) continue;
            int32_t ry = my + (int32_t)shown * 26;
            int32_t q15 = ts_rt.cord_out[ci];
            int32_t px = 162 + clamp((q15 * 44) / 32767, -44, 44);
            int32_t lx = px < 162 ? px : 162, lw = px < 162 ? (162 - px) : (px - 162);
            uint16_t bg = (ci == sel_ci) ? T_RAISE : T_BG;
            if (ry + 22 > h - 4) break;
            if (lw < 2) lw = 2;
            cv_rrect(10, ry, 220, 22, 3, bg, T_SURF);
            b[0] = 'M'; fmt_int(b + 1, (int32_t)ci + 1);
            str_cpy(b + str_len(b), " ", 2);
            str_cpy(b + str_len(b), TS_SRC_NAMES[cd->src % TS_CS_N], 7);
            str_cpy(b + str_len(b), ">", 2);
            ts_dst_label(cd->dst, b + str_len(b));
            cv_text_fit(14, ry + 5, &AF_S, b, cd->on ? T_TEXT : T_DIM, bg, 100);
            cv_rrect(118, ry + 7, 88, 8, 2, T_SURF, bg);
            cv_rect(162, ry + 7, 1, 8, T_MID);
            cv_rrect(lx, ry + 8, lw, 6, 1, cd->on ? (ci == sel_ci ? T_ACCENT : T_THEME) : T_DIM, T_SURF);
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
        int32_t roll_y = 50, roll_h = (h >= 195) ? 84 : (h - 76);
        str_cpy(b, TS_ENG_NAMES[cfg->mode % TS_ENG_COUNT], sizeof b);
        str_cpy(b + str_len(b), "  SD:", sizeof b - str_len(b));
        fmt_int(b + str_len(b), cfg->seed);
        cv_text_on(12, 28, &AF_S, b, tc, T_SURF);
        cv_text_r(228, 28, &AF_S, LYR[cfg->lyr_mode % 4u], T_ACCENT, T_SURF);

        /* Live 16-Step Pitch Roll */
        cv_rrect(10, roll_y, 220, roll_h, 4, T_BG, T_SURF);
        for (i = 0u; i < 16u; i++) {
            const step_t *st = &trk[ti].step[i];
            int cur = ((run->step_idx & 15u) == i);
            int32_t bx = 16 + (int32_t)i * 13;
            if (st->time == ST_NOTE && (st->n || st->hit)) {
                int32_t nt = st->n ? (int32_t)st->note[0] : 60;
                int32_t py = roll_y + roll_h - 8 - clamp((nt - 24) * (roll_h - 16) / 72, 0, roll_h - 16);
                cv_rrect(bx, py - 3, 9, 6, 1, cur ? T_TEXT : T_ACCENT, T_BG);
            } else {
                cv_rect(bx + 2, roll_y + roll_h / 2, 5, 2, cur ? T_TEXT : T_DIM);
            }
        }
        if (h >= 190) {
            int32_t my = roll_y + roll_h + 6;
            for (i = 0u; i < NTRK; i++) {
                int32_t bx = 10 + (int32_t)i * 56;
                uint16_t bg = (i == ti) ? T_RAISE : T_BG;
                cv_rrect(bx, my, 52, 34, 3, bg, T_SURF);
                b[0] = 'T'; b[1] = (char)('1' + i); b[2] = 0;
                cv_text_in(bx, my + 3, 52, &AF_S, b, T_TRK(i), bg);
                cv_text_in(bx, my + 18, 52, &AF_S, ts_cfg.trk[i].mode ? TS_ENG_NAMES[ts_cfg.trk[i].mode % TS_ENG_COUNT] : "OFF",
                           ts_cfg.trk[i].mode ? T_TEXT : T_DIM, bg);
            }
            str_cpy(b, "CMMT:", sizeof b);
            fmt_int(b + 5, ts_ui_print_bars);
            str_cpy(b + str_len(b), "b  LAST:", sizeof b - str_len(b));
            fmt_int(b + str_len(b), (int32_t)run->last_commit);
            cv_text_on(12, h - 18, &AF_S, b, T_MID, T_SURF);
            cv_text_r(228, h - 18, &AF_S, run->undo_valid ? "UNDO RDY" : "LIVE",
                      run->undo_valid ? T_THEME : T_DIM, T_SURF);
        }
        return;
    }

    case GR_TS_SEVO: {
        int32_t my = 32, mh = h - 64;
        int32_t mid = my + mh / 2;
        static const char *const HOW[TS_SEVO_N] = {"DRIFT", "ORNMT", "RETRO", "INVRT", "ROTAT", "AUGMT"};
        cv_rrect(10, my, 220, mh, 4, T_BG, T_SURF);
        cv_line(14, mid, 226, mid, T_RAISE);
        cv_text_on(16, my + 4, &AF_S, "ACC CLIMB & EVOLVE", T_MID, T_BG);
        cv_text_r(224, my + 4, &AF_S, HOW[cfg->se_how % TS_SEVO_N], T_ACCENT, T_BG);
        for (i = 0u; i < 16u; i++) {
            int32_t base = ts_step_acc[ti][i];
            int32_t cur_c = ts_acc_cur[ti][i];
            int32_t bh = clamp(base * (mh / 2 - 14) / 7, -(mh / 2 - 14), mh / 2 - 14);
            int32_t bx = 16 + (int32_t)i * 13;
            cv_rrect(bx, bh >= 0 ? mid - bh : mid, 8, bh ? (bh > 0 ? bh : -bh) : 2, 1,
                     cur_c ? T_ACCENT : tc, T_BG);
        }
        str_cpy(b, "AMT:", sizeof b);
        fmt_int(b + 4, cfg->mode ? cfg->ev_amount : cfg->se_amount);
        str_cpy(b + str_len(b), "%  LIM:", sizeof b - str_len(b));
        fmt_int(b + str_len(b), cfg->acc_lim);
        cv_text_on(12, h - 22, &AF_S, b, T_TEXT, T_SURF);
        return;
    }

    case GR_TS_TWK1:
    case GR_TS_TWK2: {
        static const char *const LOG[TS_LOG_N] = {"THRU", "AND", "OR", "XOR", "NOT"};
        uint32_t src = (cfg->tw_logic_src ? cfg->tw_logic_src - 1u : (ti + 1u)) % NTRK;
        cv_rrect(10, 30, 220, h - 56, 4, T_BG, T_SURF);
        if (g == GR_TS_TWK1) {
            cv_text_on(16, 36, &AF_S, "TWEAK TELEMETRY", tc, T_BG);
            str_cpy(b, "SHIFT:", sizeof b); ul_w3_fmt_signed(b + 6, cfg->tw_shift); str_cpy(b + str_len(b), "st", 3);
            cv_text_on(16, 58, &AF_S, b, T_TEXT, T_BG);
            str_cpy(b, "DROP:", sizeof b); fmt_int(b + 5, cfg->tw_drop); str_cpy(b + str_len(b), "%", 2);
            cv_text_on(16, 78, &AF_S, b, T_MID, T_BG);
            cv_rrect(16, 98, 208, 10, 2, T_RAISE, T_BG);
            cv_rrect(16, 98, clamp((100 - (int32_t)cfg->tw_drop) * 208 / 100, 4, 208), 10, 2, T_ACCENT, T_RAISE);
            str_cpy(b, "HUMAN:", sizeof b); fmt_int(b + 6, cfg->tw_human); str_cpy(b + str_len(b), "%", 2);
            cv_text_on(16, 118, &AF_S, b, T_MID, T_BG);
        } else {
            int a_on = run->gate_on != 0u, b_on = ts_run[src].gate_on != 0u;
            cv_text_on(16, 36, &AF_S, "GATE LOGIC MONITOR", tc, T_BG);
            cv_rrect(20, 62, 52, 34, 3, a_on ? tc : T_RAISE, T_BG);
            cv_text_in(20, 72, 52, &AF_S, "GATE A", a_on ? T_INK : T_TEXT, a_on ? tc : T_RAISE);
            cv_rrect(94, 62, 52, 34, 3, T_THEME, T_BG);
            cv_text_in(94, 72, 52, &AF_S, LOG[cfg->tw_logic % TS_LOG_N], T_INK, T_THEME);
            cv_rrect(168, 62, 52, 34, 3, b_on ? T_ACCENT : T_RAISE, T_BG);
            cv_text_in(168, 72, 52, &AF_S, "GATE B", b_on ? T_INK : T_TEXT, b_on ? T_ACCENT : T_RAISE);
            str_cpy(b, "BRANCH:", sizeof b); fmt_int(b + 7, (int32_t)(run->br_cnt[0] % 999u));
            cv_text_on(16, 114, &AF_S, b, T_MID, T_BG);
        }
        return;
    }

    case GR_TS_ORG: {
        ul_w3_ts_right_header(g, "TIDE / SWARM / BUS", "ORGANIC", tc);
        int32_t y0 = 28, rh = (h - 34) / 10;
        if (rh < 14) rh = 14;
        for (i = 0u; i < 10u && y0 + (int32_t)i * rh + 12 <= h - 4; i++) {
            int32_t ry = y0 + (int32_t)i * rh;
            int32_t v = (i < 3u) ? ts_organic_out(ti, i) :
                        (i < 8u) ? ts_organic_out(ti, 3u + (i - 3u)) : ts_rt.bus_val[i - 8u];
            int32_t px = 148 + clamp((v * 70) / 32768, -70, 70);
            int32_t lx = px < 148 ? px : 148, lw = px < 148 ? (148 - px) : (px - 148);
            if (lw < 2) lw = 2;
            cv_rrect(10, ry, 220, rh - 2, 2, T_BG, T_SURF);
            if (i < 3u) { str_cpy(b, "TIDE ", 6); fmt_int(b + 5, (int32_t)i + 1); }
            else if (i < 8u) { str_cpy(b, "SWM ", 5); fmt_int(b + 4, (int32_t)i - 2); }
            else { str_cpy(b, i == 8u ? "BUS A" : "BUS B", 6); }
            cv_text_on(15, ry + 1, &AF_S, b, i < 3u ? T_THEME : (i >= 8u ? T_ACCENT : tc), T_BG);
            cv_rrect(76, ry + 3, 144, rh - 8, 1, T_RAISE, T_BG);
            cv_rect(148, ry + 3, 1, rh - 8, T_MID);
            cv_rrect(lx, ry + 4, lw, rh - 10 > 2 ? rh - 10 : 2, 1, i >= 8u ? T_ACCENT : tc, T_RAISE);
        }
        return;
    }

    case GR_TS_ENERGY: {
        ul_w3_ts_right_header(g, "ENERGY TIDE", "LONG-FORM", tc);
        int32_t en_pct = clamp(((int32_t)ts_rt.energy_q15 + 32768) * 100 / 65535, 0, 100);
        cv_rrect(10, 28, 220, 48, 4, T_BG, T_SURF);
        str_cpy(b, "LIVE ENERGY: ", sizeof b); fmt_int(b + 13, en_pct); str_cpy(b + str_len(b), "%", 2);
        cv_text_on(16, 33, &AF_S, b, T_TEXT, T_BG);
        cv_rrect(16, 52, 208, 12, 2, T_RAISE, T_BG);
        cv_rrect(16, 52, clamp(en_pct * 208 / 100, 4, 208), 12, 2, ts_rt.energy_rest ? T_DIM : T_ACCENT, T_RAISE);

        for (i = 0u; i < NTRK; i++) {
            int32_t ry = 82 + (int32_t)i * 34;
            uint8_t dep = (ts_cfg.en_depth_set & (1u << i)) ? ts_cfg.lf.en_depth[i] : 100u;
            if (ry + 28 > h - 4) break;
            cv_rrect(10, ry, 220, 28, 3, T_BG, T_SURF);
            b[0] = 'T'; b[1] = (char)('1' + i); b[2] = 0;
            cv_text_on(16, ry + 8, &AF_S, b, T_TRK(i), T_BG);
            cv_rrect(46, ry + 9, 134, 10, 2, T_RAISE, T_BG);
            cv_rrect(46, ry + 9, clamp((int32_t)dep * 134 / 100, 2, 134), 10, 2, T_TRK(i), T_RAISE);
            fmt_int(b, dep); str_cpy(b + str_len(b), "%", 2);
            cv_text_r(224, ry + 8, &AF_S, b, T_TEXT, T_BG);
        }
        return;
    }

    case GR_TS_TIMING: {
        cv_rrect(10, 30, 220, h - 54, 4, T_BG, T_SURF);
        cv_text_on(16, 36, &AF_S, "SUBDIVISION & MICRO-OFF", tc, T_BG);
        for (i = 0u; i < 16u; i++) {
            uint32_t sub = ts_sub_at(ti, i);
            int32_t bx = 16 + (int32_t)i * 13;
            int32_t bh = clamp((int32_t)sub * 14, 6, 80);
            cv_rrect(bx, 138 - bh, 9, bh, 1, ((run->step_idx & 15u) == i) ? T_TEXT : tc, T_BG);
        }
        str_cpy(b, "LAST OFF:", sizeof b);
        ul_w3_fmt_signed(b + 9, run->sub_last_off);
        cv_text_on(16, 150, &AF_S, b, T_ACCENT, T_BG);
        str_cpy(b, "RATCH:", sizeof b); fmt_int(b + 6, cfg->sub_ratch);
        str_cpy(b + str_len(b), "  CHN:", sizeof b - str_len(b)); fmt_int(b + str_len(b), cfg->sub_chance);
        str_cpy(b + str_len(b), "%", 2);
        cv_text_on(16, 170, &AF_S, b, T_MID, T_BG);
        return;
    }

    case GR_TS_FORM:
    case GR_TS_CHAIN: {
        uint32_t f = (g == GR_TS_FORM ? cfg->form : ts_cfg.lf.ch_form) % TS_FORM_N;
        uint32_t flen = f ? TS_FORM_LEN[f] : 1u;
        int32_t bw = (212 - (int32_t)(flen - 1u) * 4) / (int32_t)flen;
        ul_w3_ts_right_header(g, g == GR_TS_FORM ? "FORM TIMELINE" : "CHAIN TIMELINE",
                              TS_FORM_NAMES[f], tc);
        cv_rrect(10, 30, 220, h - 54, 4, T_BG, T_SURF);
        for (i = 0u; i < flen; i++) {
            uint32_t let = f ? TS_FORMS[f][i] : 0u;
            int cur = (g == GR_TS_FORM) ? (f && run->fm_sec == let) : (f && (ts_rt.ch_sec % flen) == i);
            int32_t bx = 14 + (int32_t)i * (bw + 4);
            uint16_t bg = cur ? T_ACCENT : T_RAISE;
            char lb[4] = {(char)('A' + (let % 4u)), 0};
            cv_rrect(bx, 42, bw, 44, 3, bg, T_BG);
            cv_text_in(bx, 58, bw, &AF_S, f ? lb : "OFF", cur ? T_INK : T_TEXT, bg);
        }
        if (g == GR_TS_FORM) {
            str_cpy(b, "CONTRAST:", sizeof b); fmt_int(b + 9, cfg->contrast); str_cpy(b + str_len(b), "%", 2);
            cv_text_on(16, 102, &AF_S, b, T_TEXT, T_BG);
            str_cpy(b, "DEVELOP:", sizeof b); fmt_int(b + 8, cfg->develop); str_cpy(b + str_len(b), "%", 2);
            cv_text_on(16, 122, &AF_S, b, T_MID, T_BG);
        } else {
            str_cpy(b, "PHRASE REP:", sizeof b); fmt_int(b + 11, (int32_t)ts_rt.ch_rep_cnt + 1);
            cv_text_on(16, 102, &AF_S, b, T_TEXT, T_BG);
            str_cpy(b, "WANDER:", sizeof b); fmt_int(b + 7, ts_cfg.lf.ch_wander); str_cpy(b + str_len(b), "%", 2);
            cv_text_on(16, 122, &AF_S, b, T_MID, T_BG);
        }
        return;
    }

    case GR_TS_PIECE:
    case GR_TS_LONG:
    case GR_TS_MAKE: {
        ul_w3_ts_right_header(g, g == GR_TS_PIECE ? "PIECE ARC" : (g == GR_TS_LONG ? "ENTRIES MIX" : "STYLE RECIPE"),
                              "LONG-FORM", tc);
        cv_rrect(10, 28, 220, h - 36, 4, T_BG, T_SURF);
        if (g == GR_TS_PIECE) {
            int32_t prev_y = 140;
            cv_text_on(16, 34, &AF_S, TS_SHAPE_NAMES[ts_cfg.lf.pl_shape % TS_PL_N], T_THEME, T_BG);
            for (i = 0u; i <= 24u; i++) {
                int32_t e = ts_pl_shape_eval(i * 65535u / 24u);
                int32_t x = 16 + (int32_t)i * 208 / 24;
                int32_t y = 148 - ((e * 92) >> 15);
                if (i > 0u) cv_line_t(16 + (int32_t)(i - 1u) * 208 / 24, prev_y, x, y, tc, 2);
                prev_y = y;
            }
            uint32_t xq = ts_pl_x_q16();
            int32_t cx = 16 + (int32_t)((xq * 208u) >> 16);
            cv_line(cx, 50, cx, 152, T_ACCENT);
        } else if (g == GR_TS_LONG) {
            static const char *const RNM[4] = {"MEL", "HRM", "BAS", "RHY"};
            for (i = 0u; i < NTRK; i++) {
                int32_t ry = 38 + (int32_t)i * 38;
                int32_t fw = clamp((int32_t)ts_rt.ent_fade_q12[i] * 140 / 4096, 2, 140);
                cv_text_on(16, ry, &AF_S, RNM[ts_guess_role(i) & 3u], T_TRK(i), T_BG);
                cv_rrect(54, ry + 2, 140, 10, 2, T_RAISE, T_BG);
                cv_rrect(54, ry + 2, fw, 10, 2, ts_rt.ent_mute[i] ? T_DIM : T_TRK(i), T_RAISE);
                cv_text_r(224, ry, &AF_S, ts_rt.ent_mute[i] ? "MUTE" : "ON", ts_rt.ent_mute[i] ? T_DIM : T_TEXT, T_BG);
            }
        } else {
            cv_text_on(16, 36, &AF_M, TS_GEN_STYLE_NAMES[ts_cfg.lf.gen_style % 15u], T_ACCENT, T_BG);
            str_cpy(b, "SEED:", sizeof b); fmt_int(b + 5, ts_cfg.lf.gen_seed ? ts_cfg.lf.gen_seed : 1337);
            cv_text_on(16, 60, &AF_S, b, T_TEXT, T_BG);
            cv_text_on(16, 80, &AF_S, ts_gen_bak.valid ? "BACKUP: READY FOR SWAP" : "TURN K4 TO CREATE",
                       ts_gen_bak.valid ? T_THEME : T_MID, T_BG);
        }
        return;
    }

    case GR_TS_LEN:
    case GR_TS_KEY:
    case GR_TS_PERF: {
        ul_w3_ts_right_header(g, g == GR_TS_LEN ? "NOTE LENGTHS" : (g == GR_TS_KEY ? "KEY COUPLING" : "PERF MACROS"),
                              "TESSERA", tc);
        cv_rrect(10, 28, 220, h - 36, 4, T_BG, T_SURF);
        if (g == GR_TS_LEN) {
            static const char *const NLM[6] = {"STEP", "FIXED", "GROW", "RAND", "STACC", "LEGAT"};
            cv_text_on(16, 36, &AF_S, NLM[ts_cfg.nl_shape[ti] % 6u], T_ACCENT, T_BG);
            for (i = 0u; i < 16u; i++) {
                uint32_t d = ts_nl_dur_32nds(ti, i, (uint8_t)(60u + i), run->live_held);
                int32_t bh = clamp((int32_t)d * 90 / 32, 4, 90);
                cv_rrect(16 + (int32_t)i * 13, 156 - bh, 9, bh, 1, ((run->step_idx & 15u) == i) ? T_TEXT : tc, T_BG);
            }
        } else if (g == GR_TS_KEY) {
            for (i = 0u; i < NTRK; i++) {
                int32_t ry = 38 + (int32_t)i * 38;
                uint32_t rt = (uint32_t)clamp(trk[i].p[P_ROOT], 0, 11);
                cv_text_on(16, ry, &AF_S, N_NOTE[rt], T_TRK(i), T_BG);
                cv_text_r(224, ry, &AF_S, N_SCALE[clamp(trk[i].p[P_SCALE], 0, (int32_t)TP[P_SCALE].max)], T_TEXT, T_BG);
            }
        } else {
            for (i = 0u; i < 4u; i++) {
                int32_t ry = 38 + (int32_t)i * 38;
                int32_t v = ts_cfg.perf_macro[i];
                int32_t px = 140 + (v * 70) / 100;
                int32_t lx = px < 140 ? px : 140, lw = px < 140 ? (140 - px) : (px - 140);
                if (lw < 2) lw = 2;
                b[0] = 'M'; b[1] = (char)('1' + i); b[2] = 0;
                cv_text_on(16, ry, &AF_S, b, T_TRK(i), T_BG);
                cv_rrect(68, ry + 3, 144, 10, 2, T_RAISE, T_BG);
                cv_rect(140, ry + 3, 1, 10, T_MID);
                cv_rrect(lx, ry + 4, lw, 8, 1, T_TRK(i), T_RAISE);
            }
        }
        return;
    }

    case GR_GEN:
    case GR_GEN2:
    case GR_GEN3:
    case GR_GEN4: {
        cv_text_on(12, 28, &AF_S, "4-TRACK GEN TELEMETRY", T_TEXT, T_SURF);
        for (i = 0u; i < NTRK; i++) {
            int32_t ry = 46 + (int32_t)i * 28;
            uint32_t j, cnt = 0u, slen = (uint32_t)clamp(trk[i].p[P_SLEN], 1, NSTEP);
            for (j = 0u; j < slen; j++)
                if (trk[i].step[j].time == ST_NOTE && (trk[i].step[j].n || trk[i].step[j].hit)) cnt++;
            cv_rrect(12, ry, 216, 22, 3, (i == ti) ? T_RAISE : T_BG, T_SURF);
            b[0] = 'T'; b[1] = (char)('1' + i); b[2] = 0;
            cv_text_on(18, ry + 5, &AF_S, b, T_TRK(i), (i == ti) ? T_RAISE : T_BG);
            cv_rrect(48, ry + 7, 118, 8, 2, T_SURF, (i == ti) ? T_RAISE : T_BG);
            cv_rrect(48, ry + 7, clamp((int32_t)cnt * 118 / (int32_t)slen, 2, 118), 8, 2, T_TRK(i), T_SURF);
            fmt_int(b, (int32_t)cnt);
            cv_text_r(222, ry + 5, &AF_S, b, T_TEXT, (i == ti) ? T_RAISE : T_BG);
        }
        if (h >= 190) {
            cv_text_on(12, 166, &AF_S, "VELOCITY / STEP PROFILE", T_MID, T_SURF);
            for (i = 0u; i < 16u; i++) {
                const step_t *st = &trk[ti].step[i];
                int32_t bh = (st->time == ST_NOTE) ? clamp((int32_t)step_vel(st) * 44 / 127, 4, 44) : 2;
                cv_rrect(14 + (int32_t)i * 13, h - 18 - bh, 9, bh, 1,
                         (st->flags & SF_ACCENT) ? T_ACCENT : (st->time == ST_NOTE ? tc : T_DIM), T_SURF);
            }
        }
        return;
    }

    case GR_CAP: {
        cap_ensure_defaults();
        cv_text_on(12, 28, &AF_S, "CAPTURE BUFFER & TX MAP", T_TEXT, T_SURF);
        for (i = 0u; i < NTRK; i++) {
            int32_t ry = 46 + (int32_t)i * 36;
            uint16_t bg = (i == ti) ? T_RAISE : T_BG;
            uint8_t tx = ul_opq[i].tx_ch ? ul_opq[i].tx_ch : (uint8_t)(mch_get(i) + 1u);
            if (ry + 30 > h - 22) break;
            cv_rrect(12, ry, 216, 30, 3, bg, T_SURF);
            b[0] = 'T'; b[1] = (char)('1' + i); b[2] = ' ';
            str_cpy(b + 3, N_CAP_ST[cap.state[i] % 3u], 6);
            cv_text_on(18, ry + 3, &AF_S, b, T_TRK(i), bg);
            str_cpy(b, "TX", 3); fmt_int(b + 2, tx);
            cv_text_r(222, ry + 3, &AF_S, b, T_TEXT, bg);
            cv_rrect(18, ry + 18, 198, 6, 2, T_SURF, bg);
            cv_rrect(18, ry + 18, clamp((int32_t)cap.rn[i] * 198 / (int32_t)CAP_N, 2, 198), 6, 2,
                     cap.state[i] == 1u ? T_ACCENT : T_TRK(i), T_SURF);
        }
        cv_text_on(12, h - 18, &AF_S, "K1:LEN K2:QNT K3:REC/PLY K4:WIPE", T_MID, T_SURF);
        return;
    }

    case GR_OPQ: {
        ul_mpe_ensure_defaults();
        cv_text_on(12, 28, &AF_S, "TX TRIGGER & CHANCE MAP", T_TEXT, T_SURF);
        for (i = 0u; i < NTRK; i++) {
            int32_t ry = 46 + (int32_t)i * 28;
            uint16_t bg = (i == ti) ? T_RAISE : T_BG;
            cv_rrect(12, ry, 216, 22, 3, bg, T_SURF);
            b[0] = 'T'; b[1] = (char)('1' + i); b[2] = ' ';
            if (!ul_opq[i].tx_ch) str_cpy(b + 3, "AUTO", 5);
            else { str_cpy(b + 3, "CH", 3); fmt_int(b + 5, ul_opq[i].tx_ch); }
            cv_text_on(18, ry + 5, &AF_S, b, T_TRK(i), bg);
            str_cpy(b, "P:", 3); fmt_int(b + 2, ul_opq[i].cv_prob);
            str_cpy(b + str_len(b), "%  +/-", 7); fmt_int(b + str_len(b), ul_opq[i].cv_range);
            cv_text_r(222, ry + 5, &AF_S, b, T_TEXT, bg);
        }
        if (h >= 190) {
            str_cpy(b, "MPE BEND: +/-", sizeof b);
            fmt_int(b + 13, ul_mpe_cfg.bend_semi);
            str_cpy(b + str_len(b), "st", 3);
            cv_text_on(12, h - 36, &AF_S, b, song.g[G_ROUTE] == ROUTE_MPE ? T_ACCENT : T_MID, T_SURF);
            cv_text_on(12, h - 18, &AF_S, "K1:TX K2:PROB K3:RNG K4:MPE", T_DIM, T_SURF);
        }
        return;
    }

    default: {
        /* GR_TS_MIX fallback */
        cv_text_on(12, 28, &AF_S, "TESSERA TRACK MIX", T_TEXT, T_SURF);
        for (i = 0u; i < NTRK; i++) {
            int32_t ry = 48 + (int32_t)i * 38;
            uint16_t bg = (i == ti) ? T_RAISE : T_BG;
            if (ry + 32 > h - 6) break;
            cv_rrect(12, ry, 216, 32, 3, bg, T_SURF);
            b[0] = 'T'; b[1] = (char)('1' + i); b[2] = ' ';
            str_cpy(b + 3, ts_cfg.trk[i].mode ? TS_ENG_NAMES[ts_cfg.trk[i].mode % TS_ENG_COUNT] : "STEP", 8);
            cv_text_on(18, ry + 4, &AF_S, b, T_TRK(i), bg);
            cv_rrect(18, ry + 19, 198, 6, 2, T_SURF, bg);
            cv_rrect(18, ry + 19, clamp((int32_t)trk[i].p[P_LEVEL] * 198 / 127, 2, 198), 6, 2, T_TRK(i), T_SURF);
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
    char pn[20], b[40];
    uint32_t i, vc = 0u;
    static const char *const VMODE[4] = {"POLY", "MONO", "LEGT", "UNIS"};

    for (i = 0u; i < NVOICE; i++)
        if (t->v[i].active) vc++;
    sound_name(t, pn);

    /* Top Header: Page Title + Engine Name */
    cv_text_on(12, 5, &AF_S, pg->title, T_THEME, T_SURF);
    cv_text_r(226, 5, &AF_S, e->name, T_ACCENT, T_SURF);
    cv_rect(12, 19, 216, 1, T_RAISE);

    /* Top Telemetry + Active Voice LEDs (16 slots w/ gate & env height) */
    cv_rrect(10, 22, 220, 40, 4, T_BG, T_SURF);
    cv_free_text(16, 25, &AF_S, pn[0] ? pn : "INIT SOUND", T_TEXT, T_BG, 146);
    str_cpy(b, "T", sizeof b); b[1] = (char)('1' + ti); b[2] = ' '; b[3] = 0;
    str_cpy(b + 3, VMODE[t->p[P_VOICE] & 3u], sizeof b - 3);
    cv_text_r(224, 25, &AF_S, b, tc, T_BG);

    for (i = 0u; i < 16u; i++) {
        int32_t vx = 16 + (int32_t)i * 10;
        const voice_t *v = &t->v[i % NVOICE];
        cv_rect(vx, 56, 7, 2, T_RAISE);
        if (v->active) {
            int32_t eh = clamp((v->env_out * 14) / 32768, 3, 14);
            cv_rrect(vx, 58 - eh, 7, eh, 1, v->gate ? T_ACCENT : tc, T_BG);
        }
    }
    str_cpy(b, "V:", sizeof b);
    fmt_int(b + 2, (int32_t)vc);
    cv_text_r(224, 44, &AF_S, b, vc ? T_ACCENT : T_MID, T_BG);

    /* Middle: Engine-Category Adaptive Visual (y=66..146) */
    if (h >= 190) {
        int32_t my = 66, mh = 80;
        cv_rrect(10, my, 220, mh, 4, T_BG, T_SURF);
        if (e->oneshot || eng == ENGI_DRUM || eng == ENGI_DRUMX || eng == ENGI_HEX) {
            static const char *const DL[8] = {"BD", "SD", "CP", "HH", "OH", "TM", "RD", "BL"};
            cv_text_on(16, my + 4, &AF_S, "DRUM KIT LANE ENERGY", T_MID, T_BG);
            for (i = 0u; i < 8u; i++) {
                int32_t bx = 18 + (int32_t)i * 26;
                int32_t lvl = clamp((int32_t)t->p[P_LN0 + i], 0, 127);
                int32_t bh = clamp(lvl * 42 / 127, 4, 42);
                cv_rrect(bx, my + 62 - bh, 18, bh, 2, tc, T_BG);
                cv_text_in(bx, my + 65, 18, &AF_S, DL[i], T_MID, T_BG);
            }
        } else if (e->sampled || e == &ENG_GRAIN || eng == ENGI_BEADS || eng == ENGI_STRETCH || eng == ENGI_GRNSM) {
            cv_text_on(16, my + 4, &AF_S, "GRAIN / SAMPLE CLOUD", T_MID, T_BG);
            int32_t pos_x = 18 + (clamp((int32_t)t->p[P_E1], 0, 127) * 196) / 127;
            int32_t win_w = clamp((clamp((int32_t)t->p[P_E2], 0, 127) * 80) / 127 + 16, 16, 96);
            cv_line(16, my + 46, 224, my + 46, T_RAISE);
            cv_frame(clamp(pos_x - win_w / 2, 16, 224 - win_w), my + 24, win_w, 44, T_THEME);
            for (i = 0u; i < 12u; i++) {
                uint32_t sd = (uint32_t)(t->p[P_E0] * 31 + t->p[P_E3] * 17 + (int32_t)i * 73);
                int32_t gx = clamp(pos_x - win_w / 2 + (int32_t)(sd % (uint32_t)win_w), 18, 220);
                int32_t gy = my + 28 + (int32_t)((sd >> 4) % 36u);
                ul_w3_disc(gx, gy, (i & 1u) ? 2 : 3, (i & 1u) ? tc : T_ACCENT, T_BG);
            }
        } else if (efam == UL_EFAM_FM || efam == UL_EFAM_EXP || eng == ENGI_ADDTV || eng == ENGI_SURGE || eng == ENGI_VITALIS ||
                   eng == ENGI_WAVE || eng == ENGI_DWAVE || eng == ENGI_CZ || eng == ENGI_SID) {
            cv_text_on(16, my + 4, &AF_S, "HARMONIC SPECTRUM", T_MID, T_BG);
            int32_t bright = clamp((int32_t)t->p[P_E1] + (int32_t)t->p[P_E4], 16, 254);
            int32_t fold = clamp((int32_t)t->p[P_E2], 0, 127);
            for (i = 0u; i < 16u; i++) {
                int32_t rolloff = (int32_t)(i + 1u) * (270 - bright) / 22;
                int32_t harm = clamp(52 - rolloff + (((i & 1u) ? fold : fold / 2) / 5), 4, 52);
                cv_rrect(18 + (int32_t)i * 13, my + 74 - harm, 9, harm, 1, i == 0u ? T_ACCENT : tc, T_BG);
            }
        } else if (efam == UL_EFAM_MI || eng == ENGI_PHYS || eng == ENGI_PHYS2 || eng == ENGI_FRODHES ||
                   eng == ENGI_VOXPRO || eng == ENGI_VOXSING) {
            cv_text_on(16, my + 4, &AF_S, "MODAL / FORMANT MODES", T_MID, T_BG);
            int32_t damp = clamp((int32_t)t->p[P_E4], 0, 127);
            int32_t inharm = clamp((int32_t)t->p[P_E2], 0, 127);
            for (i = 0u; i < 12u; i++) {
                int32_t bx = 22 + (int32_t)i * 16 + ((inharm * (int32_t)(i & 3u)) / 48);
                int32_t bh = clamp(50 - (int32_t)i * (140 - damp) / 40, 6, 50);
                cv_rrect(clamp(bx, 16, 218), my + 74 - bh, 8, bh, 1, (i % 3u == 0u) ? T_ACCENT : tc, T_BG);
            }
        } else {
            /* VA / Polysynth Multi-Osc + Filter Response */
            int32_t cut = clamp((int32_t)t->p[P_E4], 0, 127);
            int32_t res = clamp((int32_t)t->p[P_E5], 0, 127);
            int32_t ft = t->p[P_FTYPE] % 3;
            int32_t cut_x = 20 + (cut * 192) / 127;
            int32_t prev_y = my + 48;
            cv_text_on(16, my + 4, &AF_S, "OSC + FILTER RESPONSE", T_MID, T_BG);
            cv_text_r(224, my + 4, &AF_S, ft == 0 ? "LP" : (ft == 1 ? "BP" : "HP"), T_ACCENT, T_BG);
            cv_line(16, my + 66, 224, my + 66, T_RAISE);
            for (i = 0u; i < 32u; i++) {
                int32_t x = 16 + (int32_t)i * 208 / 31;
                int32_t d = x - cut_x;
                int32_t resp = 38;
                if (ft == 0 && d > 0) resp = clamp(38 - d * 36 / 70, 2, 38);
                else if (ft == 2 && d < 0) resp = clamp(38 + d * 36 / 70, 2, 38);
                else if (ft == 1) resp = clamp(38 - (d < 0 ? -d : d) * 36 / 52, 2, 38);
                if (d > -16 && d < 16) resp = clamp(resp + (res * (16 - (d < 0 ? -d : d))) / 96, 2, 48);
                int32_t y = my + 66 - resp;
                if (i > 0u) cv_line_t(16 + (int32_t)(i - 1u) * 208 / 31, prev_y, x, y, tc, 2);
                prev_y = y;
            }
        }
    }

    /* Bottom Compact 2x4 Readout Strip for P_E0..P_E7 */
    {
        int32_t y_base = (h >= 190) ? 150 : 68;
        int32_t row_step = (h >= 190) ? 21 : 22;
        for (i = 0u; i < 8u; i++) {
            uint32_t pid = P_E0 + i;
            const param_desc_t *d = track_desc(t, pid);
            char val[14], fit_val[14];
            const char *u = "";
            int32_t col_i = (int32_t)(i & 1u), row_i = (int32_t)(i >> 1);
            int32_t bx = 10 + col_i * 112, by = y_base + row_i * row_step;
            if (by + 19 > h - 4) continue;
            cv_rrect(bx, by, 108, 18, 2, T_BG, T_SURF);
            if (d && d->label && d->label[0] && d->label[0] != '-') {
                param_format(d, t->p[pid], val, &u);
                cv_free_text(bx + 4, by + 3, &AF_S, d->label, T_MID, T_BG, 46);
                text_fit(fit_val, sizeof fit_val, val, &AF_S, 48);
                cv_text_r(bx + 104, by + 3, &AF_S, fit_val, T_TEXT, T_BG);
            } else {
                cv_text_on(bx + 4, by + 3, &AF_S, "--", T_DIM, T_BG);
            }
        }
    }
}

#endif /* UNLEASHED_UL_UI_W3_480_H */
