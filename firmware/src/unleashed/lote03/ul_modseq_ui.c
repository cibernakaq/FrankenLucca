/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote 03 UI Pages (Wave 3 Full-Height 480x360 T_* Palette Overhaul):
 *   - GR_SHAPER (LFO > SHAPER): 16-node Custom LFO Shaper for LFO 1 & LFO 2
 *   - GR_MSEG   (ENV > MSEG):   8-point Loopable / Ping-Pong MSEG
 *   - GR_MLANES (SEQ > MOD LNS): 4 x 1024-step Continuous Mod Lanes + Spice Overlay + Playhead
 *   - GR_SPICE  (SEQ > SPICE):  Instant Spice / Dice / Lock / Lane-Len + Real Deviation Overlay */
#ifndef UNLEASHED_UL_MODSEQ_UI_C
#define UNLEASHED_UL_MODSEQ_UI_C

static uint8_t ul_ui_shp_tgt[NTRK];   /* 0=LFO1, 1=LFO2 */
static uint8_t ul_ui_shp_node[NTRK];  /* 0..15 */
static uint8_t ul_ui_mseg_pt[NTRK];   /* 0..7 */
static uint8_t ul_ui_ml_lane[NTRK];   /* 0..3 */
static uint16_t ul_ui_ml_step[NTRK];  /* 0..1023 */

static const char *const SHP_MODE_NAMES[SHP_MODE_N] = {"RAMP", "STEP", "SMTH"};
static const char *const MSEG_MODE_NAMES[MSEG_MODE_N] = {"OFF", "ONE", "LOOP", "PING"};

static int ul_modseq_ui_page(uint32_t g)
{
    return g >= GR_SHAPER && g <= GR_SPICE;
}

static int ul_modseq_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    *lb = "";
    *unit = "";
    *ratio = -1;
    val[0] = 0;

    switch (g) {
    case GR_SHAPER: {
        uint32_t tgt = ul_ui_shp_tgt[ti] & 1u;
        uint32_t nd = ul_ui_shp_node[ti] % UL_SHP_NODES;
        const ul_shaper_t *sp = &ul_lfo_shp[ti][tgt];
        if (c == 0u) {
            *lb = "TGT";
            str_cpy(val, tgt ? "LFO2" : "LFO1", 7);
            *ratio = tgt ? 1000 : 0;
            return 1;
        }
        if (c == 1u) {
            *lb = "NODE";
            fmt_int(val, (int32_t)nd + 1);
            *ratio = (int32_t)nd * 1000 / (UL_SHP_NODES - 1u);
            return 1;
        }
        if (c == 2u) {
            *lb = "VAL";
            fmt_int(val, sp->val[nd]);
            *ratio = ((int32_t)sp->val[nd] + 100) * 5;
            return 1;
        }
        *lb = "MODE";
        str_cpy(val, SHP_MODE_NAMES[sp->mode % SHP_MODE_N], 7);
        *ratio = (int32_t)sp->mode * 1000 / (SHP_MODE_N - 1u);
        return 1;
    }

    case GR_MSEG: {
        uint32_t pt = ul_ui_mseg_pt[ti] % UL_MSEG_PTS;
        const ul_mseg_t *cfg = &ul_mseg_cfg[ti];
        if (c == 0u) {
            *lb = "MODE";
            str_cpy(val, MSEG_MODE_NAMES[cfg->mode % MSEG_MODE_N], 7);
            *ratio = (int32_t)cfg->mode * 1000 / (MSEG_MODE_N - 1u);
            return cfg->mode != 0u;
        }
        if (c == 1u) {
            *lb = "PT";
            fmt_int(val, (int32_t)pt + 1);
            *ratio = (int32_t)pt * 1000 / (UL_MSEG_PTS - 1u);
            return cfg->mode != 0u;
        }
        if (c == 2u) {
            *lb = "LVL";
            fmt_int(val, cfg->lvl[pt]);
            *ratio = ((int32_t)cfg->lvl[pt] + 100) * 5;
            return cfg->mode != 0u;
        }
        *lb = "CRV";
        fmt_int(val, cfg->crv[pt]);
        *ratio = ((int32_t)cfg->crv[pt] + 100) * 5;
        return cfg->mode != 0u && cfg->crv[pt] != 0;
    }

    case GR_MLANES: {
        uint32_t ln = ul_ui_ml_lane[ti] % UL_MLANES;
        uint32_t st = ul_ui_ml_step[ti] % NSTEP;
        const ul_mlane_cfg_t *mc = &ul_mlane_cfg[ti];
        if (c == 0u) {
            *lb = "LANE";
            fmt_int(val, (int32_t)ln + 1);
            *ratio = (int32_t)ln * 1000 / (UL_MLANES - 1u);
            return 1;
        }
        if (c == 1u) {
            *lb = "STEP";
            fmt_int(val, (int32_t)st + 1);
            *ratio = (int32_t)st * 1000 / (NSTEP - 1u);
            return 1;
        }
        if (c == 2u) {
            *lb = "VAL";
            fmt_int(val, ul_mlane_val[ti][ln][st]);
            *ratio = ((int32_t)ul_mlane_val[ti][ln][st] + 100) * 5;
            return ul_mlane_val[ti][ln][st] != 0;
        }
        *lb = "SMTH";
        fmt_int(val, mc->smooth[ln]);
        *unit = "%";
        *ratio = (int32_t)mc->smooth[ln] * 10;
        return mc->smooth[ln] > 0u;
    }

    case GR_SPICE: {
        const ul_spice_t *sp = &ul_spice_cfg[ti];
        uint32_t ln = ul_ui_ml_lane[ti] % UL_MLANES;
        const ul_mlane_cfg_t *mc = &ul_mlane_cfg[ti];
        if (c == 0u) {
            *lb = "SPICE";
            fmt_int(val, sp->spice);
            *unit = "%";
            *ratio = (int32_t)sp->spice * 10;
            return sp->spice > 0u;
        }
        if (c == 1u) {
            *lb = "DICE";
            fmt_int(val, (int32_t)(sp->dice_seed % 1000u));
            *ratio = (int32_t)(sp->dice_seed % 1000u);
            return sp->spice > 0u;
        }
        if (c == 2u) {
            *lb = "LOCK";
            str_cpy(val, sp->locked ? "LOCK" : "LIVE", 7);
            *ratio = sp->locked ? 1000 : 0;
            return sp->locked != 0u;
        }
        *lb = "L-LEN";
        if (!mc->len[ln]) str_cpy(val, "SEQ", 7);
        else fmt_int(val, mc->len[ln]);
        *ratio = (int32_t)mc->len[ln] * 1000 / NSTEP;
        return mc->len[ln] > 0u;
    }
    }
    return 0;
}

static void ul_modseq_ui_knob(uint32_t g, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    int32_t step = s > 0 ? 1 : -1;
    if (!s) return;
    c &= 3u;

    switch (g) {
    case GR_SHAPER: {
        uint32_t tgt = ul_ui_shp_tgt[ti] & 1u;
        uint32_t nd = ul_ui_shp_node[ti] % UL_SHP_NODES;
        ul_shaper_t *sp = &ul_lfo_shp[ti][tgt];
        if (c == 0u)      ul_ui_shp_tgt[ti] = (uint8_t)(s > 0 ? 1u : 0u);
        else if (c == 1u) ul_ui_shp_node[ti] = (uint8_t)clamp((int32_t)nd + step, 0, UL_SHP_NODES - 1);
        else if (c == 2u) sp->val[nd] = (int8_t)clamp((int32_t)sp->val[nd] + s * 4, -100, 100);
        else              sp->mode = (uint8_t)clamp((int32_t)sp->mode + step, 0, SHP_MODE_N - 1);
        break;
    }
    case GR_MSEG: {
        uint32_t pt = ul_ui_mseg_pt[ti] % UL_MSEG_PTS;
        ul_mseg_t *cfg = &ul_mseg_cfg[ti];
        if (c == 0u) {
            uint8_t prev = cfg->mode;
            cfg->mode = (uint8_t)clamp((int32_t)cfg->mode + step, 0, MSEG_MODE_N - 1);
            if (!prev && cfg->mode && !cfg->rate) {
                uint32_t k;
                cfg->rate = 64u; cfg->pts = 8u; cfg->loop_s = 1u; cfg->loop_e = 6u;
                for (k = 0; k < UL_MSEG_PTS; k++) cfg->dur[k] = 32u;
                cfg->lvl[0] = 0; cfg->lvl[1] = 100; cfg->lvl[2] = 60; cfg->lvl[3] = 80;
                cfg->lvl[4] = 40; cfg->lvl[5] = 70; cfg->lvl[6] = 20; cfg->lvl[7] = 0;
            }
        } else if (c == 1u) ul_ui_mseg_pt[ti] = (uint8_t)clamp((int32_t)pt + step, 0, UL_MSEG_PTS - 1);
        else if (c == 2u)   cfg->lvl[pt] = (int8_t)clamp((int32_t)cfg->lvl[pt] + s * 4, -100, 100);
        else                cfg->crv[pt] = (int8_t)clamp((int32_t)cfg->crv[pt] + s * 4, -100, 100);
        break;
    }
    case GR_MLANES: {
        uint32_t ln = ul_ui_ml_lane[ti] % UL_MLANES;
        uint32_t st = ul_ui_ml_step[ti] % NSTEP;
        ul_mlane_cfg_t *mc = &ul_mlane_cfg[ti];
        if (c == 0u)      ul_ui_ml_lane[ti] = (uint8_t)clamp((int32_t)ln + step, 0, UL_MLANES - 1);
        else if (c == 1u) ul_ui_ml_step[ti] = (uint16_t)clamp((int32_t)st + step, 0, NSTEP - 1);
        else if (c == 2u) ul_mlane_val[ti][ln][st] = (int8_t)clamp((int32_t)ul_mlane_val[ti][ln][st] + s * 4, -100, 100);
        else              mc->smooth[ln] = (uint8_t)clamp((int32_t)mc->smooth[ln] + s * 4, 0, 100);
        break;
    }
    case GR_SPICE: {
        ul_spice_t *sp = &ul_spice_cfg[ti];
        uint32_t ln = ul_ui_ml_lane[ti] % UL_MLANES;
        ul_mlane_cfg_t *mc = &ul_mlane_cfg[ti];
        if (c == 0u)      sp->spice = (uint8_t)clamp((int32_t)sp->spice + s * 4, 0, 100);
        else if (c == 1u) sp->dice_seed = (uint16_t)(ul_hash32(sp->dice_seed + 1u, ti, (uint32_t)(s > 0 ? 1 : 2)) & 16383u);
        else if (c == 2u) sp->locked = (uint8_t)(s > 0 ? 1u : 0u);
        else              mc->len[ln] = (uint16_t)clamp((int32_t)mc->len[ln] + step, 0, NSTEP);
        break;
    }
    }
    ui.force = 1;
}

static void ul_modseq_draw_mlanes_480(uint32_t ti, int32_t h)
{
    uint16_t tc = T_TRK(ti);
    uint32_t ln = ul_ui_ml_lane[ti] % UL_MLANES;
    uint32_t cur = ul_ui_ml_step[ti] % NSTEP;
    uint32_t base_s = (cur / 16u) * 16u;
    uint32_t slen = (uint32_t)clamp(trk[ti].p[P_SLEN], 1, NSTEP);
    uint32_t l_len = (ul_mlane_cfg[ti].len[ln] >= 1u && ul_mlane_cfg[ti].len[ln] <= NSTEP)
                   ? ul_mlane_cfg[ti].len[ln] : slen;
    uint32_t play_pos = ul_mlane_rt[ti].pos[ln] % l_len;
    const ul_spice_t *sp = &ul_spice_cfg[ti];
    int32_t eff_sp = clamp((int32_t)sp->spice + (int32_t)ul_spice_mod_off[ti], 0, 100);
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd_y = (h >= 280), cw_full = gw - 20;
    int32_t hdr_h = hd_y ? 24 : 16, top_y = hdr_h + 8;
    int32_t r_pitch = hd_y ? 24 : 13, r_h = hd_y ? 20 : 11;
    int32_t mh = (h >= 180) ? (h - top_y - (int32_t)UL_MLANES * r_pitch - 12) : (h - top_y - 6);
    int32_t mid_y;
    int32_t sw_16 = (cw_full - 12) / 16, x0_16 = 10 + (cw_full - sw_16 * 16) / 2;
    uint32_t i;
    char b[32];

    if (mh < 40) mh = 40;
    mid_y = top_y + mh / 2;
    /* Header */
    cv_rrect(8, 4, gw - 16, hdr_h, 3, T_BG, T_SURF);
    cv_text_on(14, 4 + CAP_IN(S, hdr_h), &AF_S, "MOD LANES 1024", tc, T_BG);
    str_cpy(b, "L", sizeof b);
    b[1] = (char)('1' + ln); b[2] = ' '; b[3] = 'S';
    fmt_int(b + 4, (int32_t)cur + 1);
    cv_text_r(gw - 14, 4 + CAP_IN(S, hdr_h), &AF_S, b, eff_sp ? T_ACCENT : T_TEXT, T_BG);

    /* Main 16-step bipolar canvas + real spice deviation overlay */
    cv_rrect(10, top_y, cw_full, mh, 4, T_BG, T_SURF);
    cv_line(14, mid_y, gw - 14, mid_y, T_RAISE);
    for (i = 0u; i < 16u; i++) {
        uint32_t s_i = (base_s + i) % NSTEP;
        int32_t v = (int32_t)ul_mlane_val[ti][ln][s_i];
        int32_t bx = x0_16 + (int32_t)i * sw_16 + 1;
        int32_t bw = sw_16 - 3 > 3 ? sw_16 - 3 : 3;
        int32_t amp_h = mh / 2 - 10;
        int32_t py = mid_y - (v * amp_h) / 100;
        int32_t top = py < mid_y ? py : mid_y;
        int32_t bh = py < mid_y ? (mid_y - py) : (py - mid_y);
        int is_play = (s_i == play_pos);
        int is_cur = (s_i == cur);
        if (bh < 2) bh = 2;
        if (is_play)
            cv_line(bx + bw / 2, top_y + 3, bx + bw / 2, top_y + mh - 4, T_TEXT);
        cv_rrect(bx, top, bw, bh, 1, is_cur ? T_THEME : (is_play ? T_TEXT : tc), T_BG);
        if (eff_sp > 0) {
            uint32_t hv = ul_hash32(sp->dice_seed, (ti << 12) | (ln << 9) | s_i, 0x51A7u);
            int32_t j = (int32_t)(hv % 201u) - 100;
            int32_t v_sp = clamp(v + (j * eff_sp) / 100, -100, 100);
            int32_t py_sp = mid_y - (v_sp * amp_h) / 100;
            int32_t lo = py < py_sp ? py : py_sp;
            int32_t hi = py > py_sp ? py : py_sp;
            if (hi > lo)
                cv_line(bx + bw / 2, lo, bx + bw / 2, hi, T_ACCENT);
            cv_rect(bx, py_sp - 1, bw, 2, T_ACCENT);
        }
        if (is_cur)
            cv_rect(bx, top_y + mh - 5, bw, 2, T_THEME);
    }

    /* Bottom 4-lane live output & playhead summary */
    if (h >= 180) {
        int32_t ly0 = top_y + mh + 6;
        int32_t cx_m = 10 + cw_full / 2, span_hw = cw_full / 2 - 48;
        for (i = 0u; i < UL_MLANES; i++) {
            int32_t ry = ly0 + (int32_t)i * r_pitch;
            int32_t qv = ul_mlane_rt[ti].cur_q15[i];
            int32_t px = cx_m + (qv * span_hw) / 32767;
            int32_t lx = px < cx_m ? px : cx_m;
            int32_t lw = px < cx_m ? (cx_m - px) : (px - cx_m);
            uint16_t bg = (i == ln) ? T_RAISE : T_BG;
            if (ry + r_h > h - 4) break;
            if (lw < 2) lw = 2;
            cv_rrect(10, ry, cw_full, r_h, 2, bg, T_SURF);
            b[0] = 'L'; b[1] = (char)('1' + i); b[2] = 0;
            cv_text_on(14, ry + (hd_y ? CAP_IN(S, r_h) : 0), &AF_S, b, (i == ln) ? T_ACCENT : tc, bg);
            cv_rect(cx_m, ry + 2, 1, r_h - 4, T_MID);
            cv_rect(lx, ry + (r_h - 6) / 2, lw, 6, (i == ln) ? T_ACCENT : tc);
            fmt_int(b, (int32_t)(ul_mlane_cfg[ti].len[i] ? ul_mlane_cfg[ti].len[i] : slen));
            cv_text_r(gw - 14, ry + (hd_y ? CAP_IN(S, r_h) : 0), &AF_S, b, T_TEXT, bg);
        }
    }
}

static void ul_modseq_draw_spice_480(uint32_t ti, const track_t *t, int32_t h)
{
    uint16_t tc = T_TRK(ti);
    const ul_spice_t *sp = &ul_spice_cfg[ti];
    int32_t eff_sp = clamp((int32_t)sp->spice + (int32_t)ul_spice_mod_off[ti], 0, 100);
    uint32_t slen = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint32_t ph = song.playing ? (t->seq_idx % slen) : 0xFFFFu;
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd_y = (h >= 280), cw_full = gw - 20;
    int32_t hdr_h = hd_y ? 24 : 16, ban_h = hd_y ? 28 : 22, y_ban = hdr_h + 8;
    int32_t ch_y = y_ban + ban_h + 6, bot_h = hd_y ? 72 : 48;
    int32_t ch_h = (h >= 180) ? (h - ch_y - bot_h - 8) : (h - ch_y - 6);
    int32_t sw_16 = (cw_full - 12) / 16, x0_16 = 10 + (cw_full - sw_16 * 16) / 2;
    uint32_t i;
    char b[32];

    if (ch_h < 40) ch_h = 40;
    /* Header */
    cv_rrect(8, 4, gw - 16, hdr_h, 3, T_BG, T_SURF);
    cv_text_on(14, 4 + CAP_IN(S, hdr_h), &AF_S, "SPICE & DICE", tc, T_BG);
    cv_text_r(gw - 14, 4 + CAP_IN(S, hdr_h), &AF_S, sp->locked ? "LOCKED" : "LIVE",
              sp->locked ? T_ACCENT : T_THEME, T_BG);

    /* Top Spice Meter & Seed Card */
    cv_rrect(10, y_ban, cw_full, ban_h, 3, T_BG, T_SURF);
    str_cpy(b, "SPICE ", sizeof b);
    fmt_int(b + 6, eff_sp);
    str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
    cv_text_on(16, y_ban + CAP_IN(S, ban_h), &AF_S, b, T_TEXT, T_BG);
    {
        int32_t bx = gw >= 340 ? 112 : 82, bw = gw - bx - (gw >= 340 ? 96 : 64);
        cv_rrect(bx, y_ban + (ban_h - 8) / 2, bw, 8, 2, T_RAISE, T_BG);
        cv_rrect(bx, y_ban + (ban_h - 8) / 2, clamp(eff_sp * bw / 100, 2, bw), 8, 2, sp->locked ? T_ACCENT : tc, T_RAISE);
    }
    str_cpy(b, "D:", sizeof b);
    fmt_int(b + 2, (int32_t)(sp->dice_seed % 10000u));
    cv_text_r(gw - 16, y_ban + CAP_IN(S, ban_h), &AF_S, b, T_MID, T_BG);

    /* Middle 16-Step Pitch & Velocity Spice Deviation Overlay */
    cv_rrect(10, ch_y, cw_full, ch_h, 4, T_BG, T_SURF);
    cv_line(14, ch_y + ch_h / 2, gw - 14, ch_y + ch_h / 2, T_RAISE);
    for (i = 0u; i < 16u; i++) {
        uint32_t si = (ui.bank * 16u + i) % NSTEP;
        const step_t *st = &t->step[si];
        int32_t base_n = (st->time == ST_NOTE && st->n) ? (int32_t)st->note[0] : 60;
        int32_t bx = x0_16 + (int32_t)i * sw_16 + 1;
        int32_t bw = sw_16 - 3 > 3 ? sw_16 - 3 : 3;
        int32_t py0 = ch_y + ch_h - 8 - clamp((base_n - 24) * (ch_h - 16) / 72, 0, ch_h - 16);
        int is_play = (si == ph);
        if (is_play)
            cv_line(bx + bw / 2, ch_y + 3, bx + bw / 2, ch_y + ch_h - 4, T_TEXT);
        cv_rrect(bx + 1, py0 - 2, bw - 2 > 2 ? bw - 2 : 3, 4, 1, (st->time == ST_NOTE) ? tc : T_DIM, T_BG);
        if (eff_sp > 0) {
            uint32_t h_sp = ul_hash32(sp->dice_seed, si, ti & 3u);
            int32_t n_sp = base_n;
            if ((h_sp & 127u) < ((uint32_t)eff_sp * 96u) / 100u) {
                int32_t rg = 1 + (eff_sp * 6 / 100);
                int32_t off = (int32_t)((h_sp >> 7) % (uint32_t)(2 * rg + 1)) - rg;
                n_sp = clamp(n_sp + off, 24, 96);
            }
            if (((h_sp >> 13) & 127u) < ((uint32_t)eff_sp * 50u) / 100u)
                n_sp = clamp(n_sp + (((h_sp >> 20) & 1u) ? 12 : -12), 24, 96);
            int32_t py1 = ch_y + ch_h - 8 - clamp((n_sp - 24) * (ch_h - 16) / 72, 0, ch_h - 16);
            if (py1 != py0)
                cv_line(bx + bw / 2, py0, bx + bw / 2, py1, T_ACCENT);
            cv_rrect(bx, py1 - 2, bw, 4, 1, is_play ? T_TEXT : T_ACCENT, T_BG);
        }
    }

    /* Bottom Mod-Lane Spice Jitter Preview */
    if (h >= 180) {
        int32_t jy0 = ch_y + ch_h + 6, jh = h - jy0 - 6;
        int32_t j_bw = (cw_full - 24) / 4;
        cv_rrect(10, jy0, cw_full, jh, 4, T_BG, T_SURF);
        cv_text_on(16, jy0 + 4, &AF_S, "MOD LANE JITTER", T_MID, T_BG);
        for (i = 0u; i < UL_MLANES; i++) {
            int32_t bx = 16 + (int32_t)i * (j_bw + 4);
            int32_t by = jy0 + (hd_y ? 28 : 18), bh_j = jh - (hd_y ? 34 : 22);
            int32_t v = (int32_t)ul_mlane_val[ti][i][ul_mlane_rt[ti].pos[i] % NSTEP];
            uint32_t hv = ul_hash32(sp->dice_seed, (ti << 12) | (i << 9) | ul_mlane_rt[ti].pos[i], 0x51A7u);
            int32_t j = (int32_t)(hv % 201u) - 100;
            int32_t v_sp = eff_sp ? clamp(v + (j * eff_sp) / 100, -100, 100) : v;
            int32_t mid_x = bx + j_bw / 2;
            cv_rrect(bx, by, j_bw - 2, bh_j > 12 ? bh_j : 12, 2, T_RAISE, T_BG);
            cv_rect(mid_x, by + 2, 1, (bh_j > 12 ? bh_j : 12) - 4, T_MID);
            cv_rect(mid_x + (v_sp * (j_bw / 2 - 4)) / 100 - 2, by + 4, 4, (bh_j > 12 ? bh_j : 12) - 8,
                    eff_sp ? T_ACCENT : tc);
        }
    }
}

static void ul_modseq_draw_events_480(uint32_t ti, const track_t *t, uint16_t c, int32_t h)
{
    uint16_t tc = T_TRK(ti);
    uint32_t slen = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint32_t ph = song.playing ? (t->seq_idx % slen) : 0xFFFFu;
    const ul_spice_t *sp = &ul_spice_cfg[ti];
    int32_t eff_sp = clamp((int32_t)sp->spice + (int32_t)ul_spice_mod_off[ti], 0, 100);
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd_y = (h >= 280), cw_full = gw - 20;
    int32_t hdr_h = hd_y ? 24 : 16, y0 = hdr_h + 8, bot_h = hd_y ? 44 : 32;
    int32_t mh = h >= 180 ? (h - y0 - bot_h - 10) : (h - y0 - 6);
    int32_t sw_16 = (cw_full - 12) / 16, x0_16 = 10 + (cw_full - sw_16 * 16) / 2;
    uint32_t i;
    char b[32];
    (void)c;

    if (mh < 40) mh = 40;
    cv_rrect(8, 4, gw - 16, hdr_h, 3, T_BG, T_SURF);
    cv_text_on(14, 4 + CAP_IN(S, hdr_h), &AF_S, "EVENTS + SPICE", tc, T_BG);
    str_cpy(b, "EV:", sizeof b);
    fmt_int(b + 3, (int32_t)motion_count(t));
    cv_text_r(gw - 14, 4 + CAP_IN(S, hdr_h), &AF_S, b, T_ACCENT, T_BG);

    cv_rrect(10, y0, cw_full, mh, 4, T_BG, T_SURF);
    for (i = 0u; i < 16u; i++) {
        uint32_t si = (ui.bank * 16u + i) % NSTEP;
        int32_t bx = x0_16 + (int32_t)i * sw_16 + 1;
        int32_t bw = sw_16 - 3 > 3 ? sw_16 - 3 : 3;
        int locked = motion_step_locked(ti, si);
        int is_play = (si == ph);
        int32_t v = (int32_t)ul_mlane_val[ti][0][si];
        int32_t bh = clamp(((v + 100) * (mh - 16)) / 200, 4, mh - 16);
        if (is_play)
            cv_line(bx + bw / 2, y0 + 2, bx + bw / 2, y0 + mh - 4, T_TEXT);
        cv_rrect(bx, y0 + mh - 6 - bh, bw, bh, 1,
                 locked ? T_ACCENT : (is_play ? T_TEXT : tc), T_BG);
        if (eff_sp > 0) {
            uint32_t hv = ul_hash32(sp->dice_seed, si, ti & 3u);
            int32_t dv = ((int32_t)((hv >> 21) & 63u) - 32) * eff_sp / 100;
            int32_t py_sp = clamp(y0 + mh - 6 - bh - dv / 2, y0 + 4, y0 + mh - 8);
            cv_rect(bx, py_sp, bw, 2, T_THEME);
        }
    }
    if (h >= 180) {
        int32_t by = y0 + mh + 4, bh = h - by - 6;
        cv_rrect(10, by, cw_full, bh, 4, T_BG, T_SURF);
        cv_text_on(16, by + CAP_IN(S, bh), &AF_S, motion_enabled(t) ? "AUTO PLAY: ON" : "AUTO PLAY: OFF",
                   motion_enabled(t) ? T_THEME : T_DIM, T_BG);
    }
}

static void ul_modseq_ui_graph(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    uint16_t tc = T_TRK(ti);
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t h = (int32_t)graph_h(), mid = h / 2;
    int32_t pw = gw - 32, y_top = (h >= 280) ? 28 : 18;
    (void)c;

    if (g == GR_SHAPER) {
        uint32_t tgt = ul_ui_shp_tgt[ti] & 1u;
        uint32_t nd = ul_ui_shp_node[ti] % UL_SHP_NODES;
        cv_text_on(8, 4, &AF_S, tgt ? "SHAPER LFO2" : "SHAPER LFO1", tc, T_SURF);
        cv_line(16, mid, 16 + pw, mid, T_DIM);
        int32_t px = 16, py = mid;
        for (i = 0; i <= 52u; i++) {
            uint32_t ph = (uint32_t)(((uint64_t)i * 0xFFFFFFFFu) / 52u);
            int32_t yv = ul_shaper_eval(ti, tgt, ph);
            int32_t x = 16 + (int32_t)(i * (uint32_t)pw / 52u);
            int32_t y = clamp(mid - (yv * (h / 2 - y_top)) / 32767, y_top, h - 8);
            if (i > 0u) cv_line(px, py, x, y, tc);
            px = x; py = y;
        }
        int32_t nx = 16 + (int32_t)(nd * (uint32_t)pw / UL_SHP_NODES);
        cv_frame(nx - 2, y_top, 5, h - y_top - 8, T_ACCENT);
        return;
    }

    if (g == GR_MSEG) {
        const ul_mseg_t *cfg = &ul_mseg_cfg[ti];
        uint32_t pt = ul_ui_mseg_pt[ti] % UL_MSEG_PTS;
        cv_text_on(8, 4, &AF_S, "MSEG 8-PT", tc, T_SURF);
        cv_line(16, mid, 16 + pw, mid, T_DIM);
        int32_t px = 16, py = mid;
        for (i = 0; i < UL_MSEG_PTS; i++) {
            int32_t x = 16 + (int32_t)(i * (uint32_t)pw / (UL_MSEG_PTS - 1u));
            int32_t y = clamp(mid - ((int32_t)cfg->lvl[i] * (h / 2 - y_top)) / 100, y_top, h - 8);
            if (i > 0u) cv_line(px, py, x, y, tc);
            cv_rrect(x - 3, y - 3, 6, 6, 1, i == pt ? T_ACCENT : tc, T_SURF);
            px = x; py = y;
        }
        return;
    }

    if (g == GR_MLANES) {
        ul_modseq_draw_mlanes_480(ti, h);
        return;
    }

    if (g == GR_SPICE) {
        ul_modseq_draw_spice_480(ti, &trk[ti], h);
        return;
    }

    if (g == GR_EVENTS) {
        ul_modseq_draw_events_480(ti, &trk[ti], tc, h);
    }
}

#endif /* UNLEASHED_UL_MODSEQ_UI_C */
