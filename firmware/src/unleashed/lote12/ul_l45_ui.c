/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lotes L4 & L5 UI Pages:
 *   - GR_VOICE5 (VOICE PRO): PANMAP (16), VMOD, VM.AMT, SNAP DCA
 *   - GR_LFO_STEP (LFO STEP): 64-Step LFO + Semi Lock + Step Adv + Phase Stagger + Env Loop/Quant */
#ifndef UNLEASHED_UL_L45_UI_C
#define UNLEASHED_UL_L45_UI_C

static const char *const N_PMAP[PMAP_N] = {
    "OFF", "ALT", "ALT50", "ROT4", "ROT8", "SIDES",
    "MIROR", "REV", "SPRD", "CNTR+", "PING3", "TRIO",
    "SWARM", "WIDE2", "STEP2", "OCTLR"
};
static const char *const N_VMOD[VMOD_N] = {"OFF", "ANLG", "SPRD", "HARM", "CUST"};
static const char *const N_SLFO_MD[3] = {"OFF", "STEP", "SEMI"};

static int ul_l45_ui_page(uint32_t g)
{
    return g == GR_VOICE5 || g == GR_LFO_STEP;
}

static int ul_l45_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    const ul_lv_cfg_t *lv = &ul_lv_cfg[ti];
    *lb = ""; *unit = ""; *ratio = -1; val[0] = 0;

    if (g == GR_VOICE5) {
        if (c == 0u) {
            *lb = "PANMAP";
            str_cpy(val, N_PMAP[lv->pan_map % PMAP_N], 7);
            *ratio = (int32_t)(lv->pan_map % PMAP_N) * 1000 / (PMAP_N - 1u);
            return lv->pan_map != 0u;
        }
        if (c == 1u) {
            *lb = "VMOD";
            str_cpy(val, N_VMOD[lv->vmod_mode % VMOD_N], 7);
            *ratio = (int32_t)(lv->vmod_mode % VMOD_N) * 1000 / (VMOD_N - 1u);
            return lv->vmod_mode != 0u;
        }
        if (c == 2u) {
            *lb = "VM.AMT";
            fmt_int(val, lv->vmod_amt);
            *unit = "%";
            *ratio = (int32_t)lv->vmod_amt * 10;
            return lv->vmod_mode != 0u && lv->vmod_amt > 0u;
        }
        *lb = "SNAP";
        str_cpy(val, lv->snap_mode ? "ON" : "OFF", 7);
        *ratio = lv->snap_mode ? 1000 : 0;
        return lv->snap_mode != 0u;
    }

    if (g == GR_LFO_STEP) {
        if (c == 0u) {
            *lb = "SLFO";
            str_cpy(val, N_SLFO_MD[lv->step_lfo_mode % 3u], 7);
            *ratio = (int32_t)(lv->step_lfo_mode % 3u) * 500;
            return lv->step_lfo_mode != 0u;
        }
        if (c == 1u) {
            uint32_t ln = lv->step_lfo_len ? lv->step_lfo_len : 16u;
            *lb = lv->step_lfo_adv ? "LEN/NT" : "LENGTH";
            fmt_int(val, (int32_t)ln);
            *ratio = (int32_t)ln * 1000 / UL_LFO_STEP_N;
            return lv->step_lfo_mode != 0u;
        }
        if (c == 2u) {
            *lb = "STAGGR";
            fmt_int(val, lv->lfo_stagger);
            *unit = "%";
            *ratio = (int32_t)lv->lfo_stagger * 10;
            return lv->lfo_stagger > 0u;
        }
        *lb = lv->env_loop ? "ELOOP+" : "ENVQNT";
        if (lv->env_quant) { fmt_int(val, lv->env_quant); }
        else str_cpy(val, lv->env_loop ? "LOOP" : "SMTH", 7);
        *ratio = (int32_t)lv->env_quant * 1000 / 64;
        return lv->env_quant > 0u || lv->env_loop > 0u;
    }
    return 0;
}

static void ul_l45_ui_knob(uint32_t g, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    ul_lv_cfg_t *lv = &ul_lv_cfg[ti];
    int32_t dir = s > 0 ? 1 : -1;
    if (!s) return;

    if (g == GR_VOICE5) {
        if (c == 0u) lv->pan_map = (uint8_t)((lv->pan_map + PMAP_N + dir) % PMAP_N);
        else if (c == 1u) lv->vmod_mode = (uint8_t)((lv->vmod_mode + VMOD_N + dir) % VMOD_N);
        else if (c == 2u) lv->vmod_amt = (uint8_t)clamp((int32_t)lv->vmod_amt + s * 5, 0, 100);
        else lv->snap_mode = (uint8_t)(s > 0 ? 1u : 0u);
    } else if (g == GR_LFO_STEP) {
        if (c == 0u) {
            lv->step_lfo_mode = (uint8_t)((lv->step_lfo_mode + 3u + dir) % 3u);
            ul_l5_ensure_pattern(ti);
        } else if (c == 1u) {
            int32_t cur = lv->step_lfo_len ? (int32_t)lv->step_lfo_len : 16;
            lv->step_lfo_len = (uint8_t)clamp(cur + s * 2, 2, (int32_t)UL_LFO_STEP_N);
        } else if (c == 2u) {
            lv->lfo_stagger = (uint8_t)clamp((int32_t)lv->lfo_stagger + s * 5, 0, 100);
        } else {
            if (s < 0 && lv->env_quant == 0u) lv->env_loop ^= 1u;
            else lv->env_quant = (uint8_t)clamp((int32_t)lv->env_quant + s * 2, 0, 64);
        }
    }
    ui.force = 1;
}

static void ul_l45_ui_graph(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    const ul_lv_cfg_t *lv = &ul_lv_cfg[ti];
    const ul_lv_rt_t *rt = &ul_lv_rt[ti];
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t h = (int32_t)graph_h(), mid = h / 2;
    int32_t wide = (h >= 150), hd_y = (h >= 280), hd_w = (gw >= 340);
    int32_t cw_full = gw - 16, lbl_h = hd_y ? 24 : 16, foot_y = h - (hd_y ? 24 : 17);
    int32_t p_top = hd_y ? 28 : 20;
    uint16_t tc = T_TRK(ti);
    char buf[24];

    if (g == GR_VOICE5) {
        int32_t p_h = hd_y ? 168 : (wide ? 84 : (h - 38));
        int32_t top_mid = p_top + lbl_h + (p_h - lbl_h - 6) / 2;
        int32_t amp = (p_h - lbl_h - 14) / 2;
        int32_t sw_16 = (cw_full - 12) / 16, x0_16 = 8 + (cw_full - sw_16 * 16) / 2;
        cv_text_on(8, 3, &AF_S, rt->sost_on ? "VOICE PRO [SOST]" : "VOICE PRO (L4)", tc, T_SURF);
        cv_text_r(gw - 8, 3, &AF_S, lv->snap_mode ? "SNAP DCA" : "VCA ENV",
                  lv->snap_mode ? T_ACCENT : T_DIM, T_SURF);

        /* 16-voice stereo panner field */
        cv_rrect(8, p_top, cw_full, p_h, 4, T_BG, T_SURF);
        cv_frame(8, p_top, cw_full, p_h, T_LINE);
        str_cpy(buf, "PAN:", sizeof buf);
        str_cpy(buf + 4, N_PMAP[lv->pan_map % PMAP_N], sizeof buf - 4);
        cv_text_on(13, p_top + 4, &AF_S, buf, T_MID, T_BG);
        cv_text_r(gw - 13, p_top + 4, &AF_S, "L/C/R", T_DIM, T_BG);
        cv_line(14, top_mid, gw - 14, top_mid, T_LINE);
        if (amp < 6) amp = 6;
        for (i = 0u; i < NVOICE; i++) {
            int32_t x = x0_16 + (int32_t)i * sw_16 + (sw_16 - 7) / 2;
            int32_t py = top_mid - ((int32_t)rt->v_pan[i] * amp) / 64;
            int live = trk[ti].v[i].active != 0u;
            int sost = ((rt->sost_mask >> i) & 1u) != 0u;
            uint16_t pcol = sost ? T_ACCENT : (live ? T_THEME : T_RAISE);
            cv_line(x + 3, top_mid, x + 3, py, live ? T_THEME : T_DIM);
            cv_rrect(x, py - 3, hd_w ? 9 : 7, 6, 2, pcol, T_BG);
        }

        if (wide) {
            int32_t vy = p_top + p_h + 6, vh = foot_y - vy - 4;
            int32_t ymid = vy + lbl_h + (vh - lbl_h - (hd_y ? 26 : 18)) / 2;
            int32_t vamp = (vh - lbl_h - (hd_y ? 34 : 24)) / 2;
            uint32_t act_cnt = 0u;
            for (i = 0u; i < NVOICE; i++)
                if (trk[ti].v[i].active) act_cnt++;

            cv_rrect(8, vy, cw_full, vh, 4, T_BG, T_SURF);
            cv_frame(8, vy, cw_full, vh, T_LINE);
            cv_text_on(13, vy + 4, &AF_S, "VOICEMOD 1..16", T_MID, T_BG);
            cv_text_r(gw - 13, vy + 4, &AF_S, N_VMOD[lv->vmod_mode % VMOD_N], T_THEME, T_BG);
            cv_line(14, ymid, gw - 14, ymid, T_LINE);
            if (vamp < 8) vamp = 8;
            for (i = 0u; i < NVOICE; i++) {
                int32_t x = x0_16 + (int32_t)i * sw_16 + 1;
                int32_t vv = ((int32_t)lv->vmod_val[i] * (int32_t)lv->vmod_amt) / 100;
                int32_t bh = clamp(vv * vamp / 64, -vamp, vamp);
                int32_t bw = sw_16 - 4 > 4 ? sw_16 - 4 : 6;
                if (bh >= 0) cv_rrect(x, ymid - bh, bw, bh + 2, 1, T_THEME, T_BG);
                else         cv_rrect(x, ymid, bw, (-bh) + 2, 1, T_ACCENT, T_BG);
            }
            str_cpy(buf, "AMT:", sizeof buf); fmt_int(buf + 4, lv->vmod_amt);
            str_cpy(buf + str_len(buf), "%", sizeof buf - str_len(buf));
            cv_text_on(13, vy + vh - (hd_y ? 22 : 15), &AF_S, buf, lv->vmod_mode ? T_TEXT : T_DIM, T_BG);
            str_cpy(buf, "ACT:", sizeof buf); fmt_int(buf + 4, (int32_t)act_cnt);
            str_cpy(buf + str_len(buf), "/16", sizeof buf - str_len(buf));
            cv_text_r(gw - 13, vy + vh - (hd_y ? 22 : 15), &AF_S, buf, act_cnt ? T_ACCENT : T_DIM, T_BG);
        }
        cv_text_on(8, foot_y, &AF_S, "16 PAN MAPS / VOICEMOD / SOST", T_DIM, T_SURF);
    } else if (g == GR_LFO_STEP) {
        uint32_t ln = lv->step_lfo_len ? lv->step_lfo_len : 16u;
        uint32_t show = ln > 32u ? 32u : ln;
        int32_t s_top = p_top, s_h = hd_y ? 172 : (wide ? 88 : (h - 38));
        int32_t top_mid = s_top + lbl_h + (s_h - lbl_h - 6) / 2;
        int32_t samp = (s_h - lbl_h - 12) / 2;
        cv_text_on(8, 3, &AF_S, lv->step_lfo_mode == 2u ? "STEP LFO [SEMI]" : "STEP LFO (64P)", tc, T_SURF);
        fmt_int(buf, (int32_t)((rt->step_pos % ln) + 1u));
        str_cpy(buf + str_len(buf), "/", sizeof buf - str_len(buf));
        fmt_int(buf + str_len(buf), (int32_t)ln);
        cv_text_r(gw - 8, 3, &AF_S, buf, lv->step_lfo_mode ? T_ACCENT : T_DIM, T_SURF);

        cv_rrect(8, s_top, cw_full, s_h, 4, T_BG, T_SURF);
        cv_frame(8, s_top, cw_full, s_h, T_LINE);
        cv_text_on(13, s_top + 4, &AF_S, lv->step_lfo_adv ? "NOTE ADV" : "CLK SYNC", T_MID, T_BG);
        cv_text_r(gw - 13, s_top + 4, &AF_S, N_SLFO_MD[lv->step_lfo_mode % 3u],
                  lv->step_lfo_mode ? T_THEME : T_DIM, T_BG);
        cv_line(14, top_mid, gw - 14, top_mid, T_LINE);
        if (samp < 6) samp = 6;
        {
            int32_t span_w = cw_full - 12;
            int32_t st_w = span_w / (int32_t)show;
            int32_t x0 = 8 + (cw_full - st_w * (int32_t)show) / 2;
            int32_t bw = st_w > 4 ? st_w - 2 : (st_w > 2 ? st_w - 1 : 2);
            for (i = 0u; i < show; i++) {
                int32_t bx = x0 + (int32_t)i * st_w;
                int32_t val = lv->step_lfo_val[i];
                int32_t yv = clamp((val * samp) / 64, -samp, samp);
                int cur = (i == (rt->step_pos % show));
                if (yv >= 0) cv_rrect(bx, top_mid - yv, bw, yv + 2, 1, cur ? T_ACCENT : T_THEME, T_BG);
                else         cv_rrect(bx, top_mid, bw, (-yv) + 2, 1, cur ? T_ACCENT : T_THEME, T_BG);
            }
        }

        if (wide) {
            int32_t ly = s_top + s_h + 6, lh = foot_y - ly - 4;
            int32_t lw = (cw_full - 6) * 58 / 100, rw = cw_full - 6 - lw, rx = 8 + lw + 6;
            /* Left card: 8-Voice Phase Stagger */
            cv_rrect(8, ly, lw, lh, 4, T_BG, T_SURF);
            cv_frame(8, ly, lw, lh, T_LINE);
            cv_text_on(13, ly + 4, &AF_S, "STAGGER V1-8", T_MID, T_BG);
            {
                int32_t col_s = (lw - 12) / 8, x0 = 14 + ((lw - 12) - col_s * 8) / 2;
                int32_t rail_h = lh - lbl_h - (hd_y ? 30 : 22);
                for (i = 0u; i < 8u; i++) {
                    int32_t x = x0 + (int32_t)i * col_s;
                    int32_t ph = ((int32_t)i * (int32_t)lv->lfo_stagger * (rail_h - 6)) / 700;
                    cv_rrect(x, ly + lbl_h + 2, col_s - 4 > 4 ? col_s - 4 : 8, rail_h, 2, T_RAISE, T_BG);
                    cv_rrect(x + 1, ly + lbl_h + 2 + rail_h - 5 - clamp(ph, 0, rail_h - 6),
                             col_s - 6 > 3 ? col_s - 6 : 6, 5, 1,
                             lv->lfo_stagger ? T_ACCENT : tc, T_RAISE);
                }
            }
            str_cpy(buf, "PH:", sizeof buf); fmt_int(buf + 3, lv->lfo_stagger);
            str_cpy(buf + str_len(buf), "%", sizeof buf - str_len(buf));
            cv_text_on(13, ly + lh - (hd_y ? 22 : 15), &AF_S, buf, lv->lfo_stagger ? T_ACCENT : T_DIM, T_BG);

            /* Right card: Quantized Envelope & Loop Preview */
            cv_rrect(rx, ly, rw, lh, 4, T_BG, T_SURF);
            cv_frame(rx, ly, rw, lh, T_LINE);
            cv_text_on(rx + 6, ly + 4, &AF_S, lv->env_loop ? "ELOOP" : "ENV Q",
                       (lv->env_loop || lv->env_quant) ? T_ACCENT : T_MID, T_BG);
            {
                int32_t ex0 = rx + 6, ew = rw - 12, ebot = ly + lh - (hd_y ? 26 : 18), etop = ly + lbl_h + 4;
                int32_t eh = ebot - etop, px = ex0, py = ebot;
                int32_t qsteps = lv->env_quant ? clamp((int32_t)lv->env_quant, 2, 16) : 32;
                cv_line(ex0, ebot, ex0 + ew, ebot, T_LINE);
                for (i = 1u; i <= 24u; i++) {
                    int32_t qi = (int32_t)i;
                    if (lv->env_quant) {
                        int32_t blk = 24 / qsteps;
                        if (blk < 1) blk = 1;
                        qi = ((int32_t)i / blk) * blk;
                    }
                    int32_t lvl = qi < 8 ? (qi * eh / 8) : (eh - ((qi - 8) * eh / 16));
                    int32_t xx = ex0 + (int32_t)i * ew / 24;
                    int32_t yy = clamp(ebot - lvl, etop, ebot);
                    cv_line(px, py, xx, yy, (lv->env_quant || lv->env_loop) ? T_ACCENT : tc);
                    px = xx; py = yy;
                }
            }
            if (lv->env_quant) {
                str_cpy(buf, "Q:", sizeof buf); fmt_int(buf + 2, lv->env_quant);
            } else {
                str_cpy(buf, lv->env_loop ? "LOOP" : "SMTH", sizeof buf);
            }
            cv_text_on(rx + 6, ly + lh - (hd_y ? 22 : 15), &AF_S, buf, T_TEXT, T_BG);
        }
        cv_text_on(8, foot_y, &AF_S, lv->env_loop ? "ENV LOOP ON / STAGGER" : "K3:STAGGR  K4:ENVQ/LP", T_DIM, T_SURF);
    }
    (void)c;
    (void)mid;
}

#endif /* UNLEASHED_UL_L45_UI_C */
