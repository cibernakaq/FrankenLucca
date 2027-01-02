/* SPDX-License-Identifier: GPL-3.0-only */
/* Right-hand HD graph panel renderer — extracted from ui_graph.c (Ola R8 unity-build split). */

static void draw_graph_right_480(const page_t *pg, const track_t *t, uint16_t c)
{
    uint32_t gh = graph_h(), ti = trk_index(t), i;
    int32_t h = (int32_t)gh;
    uint32_t rw = ul_is_hd() ? (uig_host_w() - ul_half_w()) : 240u;
    uint32_t rx_blit = ul_is_hd() ? ul_half_w() : 240u;
    int32_t hd = (rw >= 340u && h >= 240);
    int32_t px0 = hd ? 12 : 10, iw = (int32_t)rw - 2 * px0;
    uint16_t tc = T_TRK(ti);
    char b[40];
    uint32_t step = CV_MAX / rw;
    uint32_t y0;
    if (!step) step = 1u;

    if (mi_pro_ui_page(pg->graph)) {
        cv_begin(rw, gh, T_BG);
        cv_rrect(3, 0, (int32_t)rw - 6, h, 5, T_SURF, T_BG);
        cv_oy = 0;
        mi_pro_ui_graph_right(pg->graph, c);
        cv_blit(rx_blit, graph_y());
        return;
    }

    for (y0 = 0u; y0 < gh; y0 += step) {
        uint32_t sh = (gh - y0) > step ? step : (gh - y0);
        cv_begin(rw, sh, T_BG);
        cv_oy = -(int32_t)y0;
        cv_rrect(3, 0, (int32_t)rw - 6, h, 5, T_SURF, T_BG);
        cv_bg = T_SURF;

    if (pg->fam == FAM_SEQ && pg->graph != GR_PATS && pg->graph != GR_NONE) {
        int grp = ul_seq_group(pg->graph);
        uint16_t gc = grp == 3 ? T_OK : (grp == 2 ? T_THEME : T_ACCENT);
        int32_t tag_w = hd ? 136 : 98, tag_h = hd ? 24 : 15;
        cv_rrect(px0, hd ? 8 : 6, tag_w, tag_h, 3, gc, T_SURF);
        cv_text_in(px0, (hd ? 8 : 6) + (tag_h - AF_S.h) / 2, tag_w, &AF_S, ul_seq_group_tag(pg->graph), T_INK, gc);
        cv_text_r((int32_t)rw - px0 - 2, hd ? 10 : 8, &AF_S, pg->title, T_MID, T_SURF);
        cv_rect(px0, hd ? 36 : 24, iw, 1, T_RAISE);
    }

    switch (pg->graph) {
    case GR_FILT: {
        int32_t df_h = hd ? 148 : clamp(h / 2 - 10, 64, 112);
        int32_t mb_y = 8 + df_h + 6;
        int32_t mb_h = h - mb_y - 6;
        ul_v230_draw_dual_filter_diagram(t, px0, 8, iw, df_h, T_SURF);
        if (mb_h >= 92)
            ul_v230_draw_mixer_bus_card(px0, mb_y, iw, mb_h, T_SURF);
        break;
    }
    case GR_FX:
        draw_graph_fx_chain_480(t, c, h);
        break;
    case GR_INS:
        if (ul_is_hd())
            crv_ins_draw_right_hd(0, t->p[P_ITYPE], t->p[P_IA], t->p[P_IB], t->p[P_IC], t->p[P_IMIX], t, c, (int32_t)rw, h);
        else
            draw_graph_ins_right_480(0, t->p[P_ITYPE], t->p[P_IA], t->p[P_IB], t->p[P_IC], t->p[P_IMIX], t, c, h);
        break;
    case GR_INS2:
    case GR_INS2M: {
        const ul_ins2_cfg_t *c2 = &ul_ext.ins2[ti % NTRK];
        if (ul_is_hd())
            crv_ins_draw_right_hd(1, c2->type, c2->a, c2->b, c2->c, c2->mix, t, c, (int32_t)rw, h);
        else
            draw_graph_ins_right_480(1, c2->type, c2->a, c2->b, c2->c, c2->mix, t, c, h);
        break;
    }
    case GR_INS3:
    case GR_INS3M: {
        const ul_ins2_cfg_t *c3 = &ul_ins3[ti % NTRK];
        if (ul_is_hd())
            crv_ins_draw_right_hd(2, c3->type, c3->a, c3->b, c3->c, c3->mix, t, c, (int32_t)rw, h);
        else
            draw_graph_ins_right_480(2, c3->type, c3->a, c3->b, c3->c, c3->mix, t, c, h);
        break;
    }
    case GR_VOCOD:
        draw_graph_vocod_right_480(t, c, h);
        break;
    case GR_MIFX:
        if (ul_is_hd()) mifx_draw_right_hd(c, (int32_t)rw, h);
        else draw_graph_mifx_right_480(c, h);
        break;
    case GR_QGDLY:
        if (ul_is_hd()) qgd_draw_right_hd(c, (int32_t)rw, h);
        else draw_graph_qgdly_right_480(c, h);
        break;
    case GR_DLY3:
        draw_graph_dly3_right_480(c, h);
        break;
    case GR_AFTER:
        if (ul_is_hd()) after_draw_right_hd(c, (int32_t)rw, h);
        else draw_graph_after_right_480(c, h);
        break;
    case GR_MAS2:
        draw_graph_master_right_480(t, c, h);
        break;
    case GR_ARP:
    case GR_ARP2:
    case GR_FUMI_ARP:
    case GR_ARP_PRO:
    case GR_ARP_SEQ:
    case GR_ARP_TAP:
        draw_graph_arp_right_480(pg, t, c, h);
        break;
    case GR_CEXT:
        if (ul_is_hd()) cext_draw_right_hd(t, c, (int32_t)rw, h);
        else draw_graph_cext_right_480(t, c, h);
        break;
    case GR_CLOCK:
        draw_graph_clock_right_480(c, h);
        break;
    case GR_ADSR:
    case GR_SK_ENV2:
    case GR_CYC1:
    case GR_CYC2:
    case GR_MSEG:
    case GR_TIDES:
        draw_graph_env_right_480(pg, t, c, h);
        break;
    case GR_LFO:
    case GR_LFO2A:
    case GR_LFO2B:
    case GR_SHAPER:
    case GR_LFO_STEP:
        draw_graph_lfo_right_480(pg, t, c, h);
        break;
    case GR_SCALE:
    case GR_CHORD:
    case GR_FUMI_TUN:
    case GR_FUMI_MIC:
    case GR_SK_STRUM:
    case GR_SK_FOL:
        draw_graph_scl_right_480(pg, t, c, h);
        break;
    case GR_MAC1:
    case GR_MAC2:
    case GR_MAC3:
    case GR_TOOLS:
    case GR_XYZ:
    case GR_XYZ_MAP:
        draw_graph_save_right_480(pg, t, c, h);
        break;
    case GR_NONE:
        if (pg->fam == FAM_FX) {
            if (pg->id[0] == G_CRATE) draw_graph_chorus_right_480(c, h);
            else if (pg->id[0] == G_DTIME) draw_graph_dly_right_480(c, h);
            else if (pg->id[0] == G_RTYPE) draw_graph_reverb_right_480(c, h);
            else draw_graph_master_right_480(t, c, h);
        } else if (pg->fam == FAM_ENV) {
            draw_graph_env_right_480(pg, t, c, h);
        } else if (pg->fam == FAM_LFO) {
            draw_graph_lfo_right_480(pg, t, c, h);
        } else if (pg->scope == SC_ENGINE && ul_v220_eng_graph_right(t->eng_req % NENGINES, t, c, h)) {
            /* #65 PULSAR, #66 SCANNED, #67 NEURAL right-pane vector visualizer */
        } else {
            draw_graph_edit_right_480(pg, t, ti, h);
        }
        break;
    case GR_SK_NOTES: {
        uint32_t st_i = ui.cursor % NSTEP;
        const step_t *cs = &t->step[st_i];
        uint32_t ties = sk_step_ties(ti, st_i, cs);
        int32_t vy0 = hd ? 72 : 50, vstep = hd ? 36 : 22, vh = hd ? 30 : 18;
        int32_t map_lbl_y = hd ? 228 : 146, map_y0 = hd ? 256 : 164;
        int32_t g_step = (iw - 8) / 16, gw_c = g_step - 3, gh_c = hd ? 24 : 12;
        int32_t gy_step = hd ? 32 : 18;
        str_cpy(b, "STEP ", sizeof b); fmt_int(b + 5, (int32_t)st_i + 1);
        str_cpy(b + str_len(b), " POLY VOICES", sizeof b - str_len(b));
        cv_text_on(px0, hd ? 44 : 32, &AF_S, b, T_TEXT, T_SURF);
        for (i = 0; i < 4u; i++) {
            uint32_t s_start = 0, s_len = 0;
            uint8_t pitch = 0;
            int32_t ry = vy0 + (int32_t)i * vstep;
            sk_notes_get_span(ti, st_i, i, &s_start, &s_len, &pitch);
            cv_rrect(px0, ry, iw, vh, 3, (i == sk_ui_note_slot) ? T_RAISE : T_BG, T_SURF);
            str_cpy(b, "V", sizeof b); b[1] = (char)('1' + i); b[2] = ' '; b[3] = 0;
            if (pitch) {
                char nb[8]; note_name(nb, pitch);
                str_cpy(b + 3, nb, sizeof b - 3);
                str_cpy(b + str_len(b), "  LEN:", sizeof b - str_len(b));
                fmt_int(b + str_len(b), (int32_t)s_len);
            } else {
                str_cpy(b + 3, "--", sizeof b - 3);
            }
            cv_text_on(px0 + 8, ry + (vh - AF_S.h) / 2, &AF_S, b, pitch ? T_TEXT : T_DIM,
                       (i == sk_ui_note_slot) ? T_RAISE : T_BG);
            cv_text_r((int32_t)rw - px0 - 6, ry + (vh - AF_S.h) / 2, &AF_S,
                      ((ties >> i) & 1u) ? "TIE" : "", T_ACCENT, (i == sk_ui_note_slot) ? T_RAISE : T_BG);
        }
        {
            uint32_t gbase = ((song.playing && !follow.hold ? t->seq_idx : st_i) / 32u) * 32u;
            cv_text_on(px0, map_lbl_y, &AF_S, "32-STEP GATE MAP", T_DIM, T_SURF);
            for (i = 0; i < 32u && (gbase + i) < (uint32_t)t->p[P_SLEN]; i++) {
                uint32_t gi = gbase + i;
                int32_t gx = px0 + 4 + (int32_t)(i % 16u) * g_step, gy = map_y0 + (int32_t)(i / 16u) * gy_step;
                const step_t *st = &t->step[gi];
                cv_rrect(gx, gy, gw_c, gh_c, 2, st->time == ST_NOTE ? tc : st->time == ST_TIE ? T_MID : T_BG, T_SURF);
                if (gi == (song.playing ? t->seq_idx : st_i)) cv_frame(gx - 1, gy - 1, gw_c + 2, gh_c + 2, T_ACCENT);
            }
        }
        break;
    }
    case GR_SK_FEEL: {
        uint32_t st_i = ui.cursor % NSTEP;
        const step_t *cs = &t->step[st_i];
        int32_t n64 = sk_step_nudge64(ti, st_i, cs);
        int32_t bar_x = px0 + 6, bar_w = iw - 12, mid_x = bar_x + bar_w / 2;
        int32_t rx = mid_x + n64 * (bar_w / 2 - 8) / 32;
        int32_t by_s = hd ? 72 : 52, bh_s = hd ? 38 : 28;
        int32_t vel_lbl_y = hd ? 154 : 108, vel_bot = hd ? (h - 52) : 198;
        int32_t max_vh = hd ? 160 : 70;
        int32_t v_step = (iw - 8) / 16, v_bw = v_step - 3;
        str_cpy(b, "STEP ", sizeof b); fmt_int(b + 5, (int32_t)st_i + 1);
        str_cpy(b + str_len(b), " MICRO-TIMING", sizeof b - str_len(b));
        cv_text_on(px0, hd ? 44 : 32, &AF_S, b, T_TEXT, T_SURF);
        cv_rrect(bar_x, by_s, bar_w, bh_s, 4, T_BG, T_SURF);
        cv_rect(mid_x, by_s + 2, 1, bh_s - 4, T_MID);
        cv_rrect(clamp(rx - 5, bar_x + 2, bar_x + bar_w - 12), by_s + 4, 10, bh_s - 8, 2, T_ACCENT, T_BG);
        cv_text_on(bar_x, by_s + bh_s + 6, &AF_S, "-32", T_DIM, T_SURF);
        cv_text_r(bar_x + bar_w, by_s + bh_s + 6, &AF_S, "+32", T_DIM, T_SURF);
        {
            uint32_t vbase = ((song.playing && !follow.hold ? t->seq_idx : ui.cursor) / 16u) * 16u;
            cv_text_on(px0, vel_lbl_y, &AF_S, "16-STEP VELOCITY PROFILE", T_DIM, T_SURF);
            for (i = 0; i < 16u; i++) {
                uint32_t si = vbase + i;
                const step_t *st = &t->step[si % NSTEP];
                int32_t vel = st->time == ST_NOTE ? (step_vel(st) ? step_vel(st) : 96) : 0;
                int32_t bh = vel ? clamp(vel * max_vh / 127, 4, max_vh) : 2;
                cv_rrect(px0 + 4 + (int32_t)i * v_step, vel_bot - bh, v_bw, bh, 1,
                         si == (song.playing ? t->seq_idx : st_i) ? T_ACCENT : (vel ? tc : T_DIM), T_SURF);
            }
        }
        cv_text_on(px0, hd ? (h - 30) : 212, &AF_S, sk_step_flam(ti, st_i) ? "FLAM: ON" : "FLAM: OFF",
                   sk_step_flam(ti, st_i) ? T_ACCENT : T_MID, T_SURF);
        break;
    }
    case GR_EVENTS: {
        uint16_t *rw_e = ev_rw_buf;
        uint32_t n = ev_list(rw_e), cur_r = ev_row(n), evc = rw_e[cur_r];
        uint32_t id = EVC_K(evc) == EVK_REC ? MOTION_ID(&motion.event[EVC_A(evc)]) : EV_VEL;
        int32_t box_y = hd ? 72 : 50, box_h = hd ? 200 : 96, bot = box_y + box_h - 8;
        int32_t b_step = (iw - 12) / 16, b_w = b_step - 4;
        cv_text_on(px0, hd ? 44 : 32, &AF_S, "STEP AUTOMATION / LOCKS", T_TEXT, T_SURF);
        cv_rrect(px0, box_y, iw, box_h, 4, T_BG, T_SURF);
        for (i = 0; i < 16u; i++) {
            uint32_t si = ui.bank * 16u + i;
            int32_t val = 0, bh, max_bh = box_h - 20;
            if (EVC_K(evc) == EVK_CHANCE) val = ev_sval(&t->step[si], EVK_CHANCE);
            else if (EVC_K(evc) == EVK_RATCH) val = ev_sval(&t->step[si], EVK_RATCH) * 25;
            else if (EVC_K(evc) == EVK_NUDGE) val = (ev_sval(&t->step[si], EVK_NUDGE) + 8) * 6;
            else if (EVC_K(evc) == EVK_VEL) val = ev_sval(&t->step[si], EVK_VEL) * 100 / 127;
            else {
                uint32_t m, place = MOTION_PLACE(ti, si);
                for (m = 0; m < motion.count; m++) {
                    if (motion.event[m].place == place && MOTION_ID(&motion.event[m]) == id) {
                        val = clamp((motion.event[m].value + 64) * 100 / 128, 8, 100);
                        break;
                    }
                }
            }
            bh = val ? clamp(val * max_bh / 100, 3, max_bh) : 2;
            cv_rrect(px0 + 8 + (int32_t)i * b_step, bot - bh, b_w, bh, 1,
                     motion_step_locked(ti, si) ? T_ACCENT : (val ? tc : T_DIM), T_BG);
        }
        str_cpy(b, "EVENTS: ", sizeof b); fmt_int(b + 8, (int32_t)(motion_count(t) - motion_lock_count(t)));
        str_cpy(b + str_len(b), "   LOCKS: ", sizeof b - str_len(b)); fmt_int(b + str_len(b), (int32_t)motion_lock_count(t));
        cv_text_on(px0, hd ? 290 : 160, &AF_S, b, T_TEXT, T_SURF);
        cv_text_on(px0, hd ? 320 : 180, &AF_S, motion_enabled(t) ? "AUTO PLAY: ON" : "AUTO PLAY: OFF",
                   motion_enabled(t) ? T_THEME : T_DIM, T_SURF);
        cv_text_on(px0, hd ? 350 : 198, &AF_S, "[EDIT] DELETE ROW   [OCT+] ADD/TOGGLE", T_DIM, T_SURF);
        break;
    }
    case GR_PATS:
#if FELUCCA_UNLEASHED
        draw_graph_pats_right_hd(t, h);
        break;
#endif
    case GR_SONG:
#ifdef UNLEASHED_UL_V100_SERUM2_H
        draw_graph_scene_mat_right_480(pg, t, c, h);
        break;
#endif
    case GR_TS_MIX:
#ifdef UNLEASHED_UL_V100_SERUM2_H
        if (ul_scene_mat_has_activity()) {
            draw_graph_scene_mat_right_480(pg, t, c, h);
            break;
        }
#endif
    case GR_TS_GEN:
    case GR_TS_GEN2:
    case GR_TS_SEVO:
    case GR_TS_TWK1:
    case GR_TS_TWK2:
    case GR_TS_CORDS:
    case GR_TS_ORG:
    case GR_TS_PIECE:
    case GR_TS_LONG:
    case GR_TS_MAKE:
    case GR_TS_LAND:
    case GR_TS_SCL:
    case GR_FM6_DX7:
    case GR_GEN_EDIT:
    case GR_TS_FORM:
    case GR_TS_LEN:
    case GR_TS_TIMING:
    case GR_TS_ENERGY:
    case GR_TS_MATRIX:
    case GR_TS_KEY:
    case GR_TS_CHAIN:
    case GR_TS_PERF:
    case GR_GEN:
    case GR_GEN2:
    case GR_GEN3:
    case GR_GEN4:
    case GR_CAP:
    case GR_OPQ:
    case GR_SPICE:
    case GR_MLANES:
        ul_w3_draw_tessera_right_480(pg->graph, ti, tc, h);
        break;
    case GR_MOD: {
        int32_t bx = px0 + (hd ? 68 : 40), bw_m = iw - (hd ? 72 : 40);
        int32_t l1 = (t->lfo_val + 32768) * bw_m / 65536;
        int32_t l2 = (lfo2_st[ti].val + 32768) * bw_m / 65536;
        int32_t ry0 = hd ? 168 : 98, rstep = hd ? 48 : 26, rh = hd ? 38 : 22;
        cv_text_on(px0, hd ? 10 : 8, hd ? &AF_M : &AF_S, "LIVE MODULATION SOURCES", T_THEME, T_SURF);
        cv_rect(px0, hd ? 38 : 24, iw, 1, T_RAISE);
        cv_text_on(px0, hd ? 50 : 34, &AF_S, "LFO 1", T_MID, T_SURF);
        cv_rrect(bx, hd ? 54 : 36, bw_m, hd ? 12 : 8, 3, T_BG, T_SURF);
        cv_rrect(bx, hd ? 54 : 36, clamp(l1, 4, bw_m), hd ? 12 : 8, 3, tc, T_BG);
        cv_text_on(px0, hd ? 82 : 54, &AF_S, "LFO 2", T_MID, T_SURF);
        cv_rrect(bx, hd ? 86 : 56, bw_m, hd ? 12 : 8, 3, T_BG, T_SURF);
        cv_rrect(bx, hd ? 86 : 56, clamp(l2, 4, bw_m), hd ? 12 : 8, 3, T_ACCENT, T_BG);
        cv_text_on(px0, hd ? 132 : 80, hd ? &AF_M : &AF_S, "4-SLOT MATRIX ROUTES", T_TEXT, T_SURF);
        for (i = 0; i < 4u; i++) {
            int32_t ry = ry0 + (int32_t)i * rstep;
            int32_t amt = t->p[P_M1AMT + 3u * i];
            const char *sn = TP[P_M1SRC].names ? TP[P_M1SRC].names[(uint32_t)t->p[P_M1SRC + 3u * i] % (uint32_t)(TP[P_M1SRC].max + 1)] : "?";
            const char *dn = TP[P_M1DST].names ? TP[P_M1DST].names[(uint32_t)t->p[P_M1DST + 3u * i] % (uint32_t)(TP[P_M1DST].max + 1)] : "?";
            uint16_t rbg = (i == mod_ui_slot && pg->graph == GR_MOD) ? T_RAISE : T_BG;
            cv_rrect(px0, ry, iw, rh, 3, rbg, T_SURF);
            str_cpy(b, sn, sizeof b);
            str_cpy(b + str_len(b), " -> ", sizeof b - str_len(b));
            str_cpy(b + str_len(b), dn, sizeof b - str_len(b));
            cv_text_on(px0 + 8, ry + (rh - AF_S.h) / 2, &AF_S, b, amt ? T_TEXT : T_DIM, rbg);
            fmt_int(b, amt);
            cv_text_r((int32_t)rw - px0 - 6, ry + (rh - AF_S.h) / 2, &AF_S, b, amt ? T_ACCENT : T_DIM, rbg);
        }
        break;
    }
    case GR_SMAT:
    case GR_SMGRID:
        ul_smat_ui_graph_right(pg->graph, c);
        break;
    case GR_KOMPLEX:
        ul_modpro_ui_graph_right(pg->graph, c);
        break;
    case GR_NLOCK:
        ul_nlock_v2_ui_graph_right(c);
        break;
    case GR_TWIN1:
    case GR_TWIN2:
    case GR_AR_FM:
    case GR_DIGI_FRM:
        duell_ui_graph_right(pg->graph, c);
        break;
    case GR_WAVE_PRO:
        ul_wave_pro_ui_graph_right(pg->graph, c);
        break;
    case GR_WAYPNTS:
        ul_wp_ui_graph_right(pg->graph, c);
        break;
    case GR_H8_TMPL:
        ul_h8_tmpl_ui_graph_right(pg->graph, c);
        break;
    case GR_TAPE_MOT:
        ul_tape_ui_graph_right(pg->graph, c);
        break;
    case GR_WAVESCAN:
    case GR_DUELL_VA:
    case GR_FEM3D:
    case GR_TUBE_RACK:
    case GR_SPATIAL:
    case GR_XMORPH:
    case GR_FL_AUTO:
    case GR_ADD_PRO:
        ul_v547_ui_graph_right(pg->graph, c);
        break;
    case GR_WSEQ_USR: case GR_SLICE_PRO: case GR_SEEDS_PRO: case GR_VEC_ENV:
    case GR_B3_BARS: case GR_SUBH_DIV: case GR_SURGE_SCN: case GR_VOX_SATB:
    case GR_MODX_PB: case GR_FAUNA_EXT: case GR_VTL_WARPB: case GR_MRD_TRAJ:
    case GR_J106_PRO: case GR_GTR_ARTIC: case GR_FLAV_LOCK:
        ul_v548_ui_graph_right(pg->graph, c);
        break;
#ifdef UNLEASHED_UL_FAUNA2_STATE_H
    case GR_FAUNA_PRO: {
        const ul_fna2_cfg_t *fc = &ul_fna2_cfg[ti];
        const char *const L[8] = {"SUBHRM", "CHAOS", "BRTH/FR", "RATTLE", "PHRASE", "TRACT", "FORM Q", "WIDE"};
        const uint8_t V[8] = {fc->subharm, fc->chaos, fc->breath_fire, fc->click_rattle, fc->phrase_shape, fc->tract_size, fc->formant_q, fc->stereo_w};
        int32_t ry0 = hd ? 44 : 26, rstep = hd ? 34 : 18, rh = hd ? 26 : 14;
        int32_t bx = px0 + (hd ? 94 : 62), bw_v = iw - (hd ? 148 : 108);
        cv_text_on(px0, hd ? 10 : 5, hd ? &AF_M : &AF_S, "FAUNA BIO-LAB", T_THEME, T_SURF);
        cv_text_r((int32_t)rw - px0 - 2, hd ? 12 : 5, &AF_S, N_FAUNA_SPECIES[fc->species_b % FNA_SP_N], T_ACCENT, T_SURF);
        cv_rect(px0, hd ? 36 : 20, iw, 1, T_RAISE);
        for (i = 0u; i < 8u; i++) {
            int32_t ry = ry0 + (int32_t)i * rstep;
            int32_t bw = clamp((int32_t)V[i] * bw_v / 127, 2, bw_v);
            char nb[6];
            if (ry + rh > h - (hd ? 24 : 14)) break;
            cv_rrect(px0, ry, iw, rh, 3, T_BG, T_SURF);
            cv_text_on(px0 + 6, ry + (hd ? 6 : 2), &AF_S, L[i], T_MID, T_BG);
            cv_rrect(bx, ry + (hd ? 8 : 4), bw_v, hd ? 9 : 6, 2, T_RAISE, T_BG);
            cv_rrect(bx, ry + (hd ? 8 : 4), bw, hd ? 9 : 6, 2, (i < 4u) ? c : T_ACCENT, T_RAISE);
            fmt_int(nb, (int32_t)V[i]);
            cv_text_r((int32_t)rw - px0 - 6, ry + (hd ? 6 : 2), &AF_S, nb, T_TEXT, T_BG);
        }
        break;
    }
#endif
    case GR_VAPRO_PRO: {
        uint8_t mdl = vapro_sync_model((track_t *)t, ti);
        const ul_vapro_cfg_t *cfg = &ul_vapro_cfg[ti];
        uint8_t sub = cfg->sub_pg & 3u;
        int32_t ry0 = hd ? 46 : 28, rstep = hd ? 52 : 28, rh = hd ? 42 : 22;
        int32_t bx = px0 + (hd ? 96 : 64), bw_v = iw - (hd ? 150 : 112);
        static const char *const FOOT[4] = {
            "PG 1/4: WDF DRV/BIAS", "PG 2/4: BASS/SLOPE",
            "PG 3/4: VCO3 TUN/LVL", "PG 4/4: TRIO/X-MOD"
        };
        if (sub <= 1u) {
            const char *const L[5] = {"WDF DRV", "ASYM BS", "DRIFT", "BASS CP", "OB SLOP"};
            const int32_t V[5] = {cfg->wdf_drive, cfg->wdf_bias, cfg->drift, cfg->bass_comp, cfg->slope};
            cv_text_on(px0, hd ? 10 : 5, hd ? &AF_M : &AF_S, "WDF CIRCUIT SPEC", T_THEME, T_SURF);
            cv_text_r((int32_t)rw - px0 - 2, hd ? 12 : 5, &AF_S, N_VAPRO_FULL[mdl], T_ACCENT, T_SURF);
            cv_rect(px0, hd ? 38 : 20, iw, 1, T_RAISE);
            for (i = 0u; i < 5u; i++) {
                int32_t ry = ry0 + (int32_t)i * rstep;
                int32_t bw = clamp(V[i] * bw_v / 127, 2, bw_v);
                if (ry + rh > h - (hd ? 34 : 22)) break;
                cv_rrect(px0, ry, iw, rh, 3, T_BG, T_SURF);
                cv_text_on(px0 + 8, ry + (rh - AF_S.h) / 2, &AF_S, L[i], T_MID, T_BG);
                cv_rrect(bx, ry + (rh - (hd ? 10 : 7)) / 2, bw_v, hd ? 10 : 7, 2, T_RAISE, T_BG);
                cv_rrect(bx, ry + (rh - (hd ? 10 : 7)) / 2, bw, hd ? 10 : 7, 2,
                         (i == 0u || i == 3u) ? T_ACCENT : tc, T_RAISE);
                fmt_int(b, V[i]);
                cv_text_r((int32_t)rw - px0 - 6, ry + (rh - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
            }
        } else {
            static const char *const L3[5] = {"V2 SHP", "V3 LVL", "V3 SHP", "NOISE", "X-MOD"};
            const int32_t v2v = (cfg->vco2_shape > 127u) ? t->p[P_E0] : cfg->vco2_shape;
            const int32_t V3[5] = {v2v, cfg->vco3_level, cfg->vco3_shape, cfg->noise_level, cfg->xmod};
            cv_text_on(px0, hd ? 10 : 5, hd ? &AF_M : &AF_S, "TRI-VCO & X-MOD", T_THEME, T_SURF);
            cv_text_r((int32_t)rw - px0 - 2, hd ? 12 : 5, &AF_S, N_VAPRO_FULL[mdl], T_ACCENT, T_SURF);
            cv_rect(px0, hd ? 38 : 20, iw, 1, T_RAISE);
            for (i = 0u; i < 5u; i++) {
                int32_t ry = ry0 + (int32_t)i * rstep;
                int32_t bw = clamp(V3[i] * bw_v / 127, 2, bw_v);
                if (ry + rh > h - (hd ? 34 : 22)) break;
                cv_rrect(px0, ry, iw, rh, 3, T_BG, T_SURF);
                cv_text_on(px0 + 8, ry + (rh - AF_S.h) / 2, &AF_S, L3[i], T_MID, T_BG);
                cv_rrect(bx, ry + (rh - (hd ? 10 : 7)) / 2, bw_v, hd ? 10 : 7, 2, T_RAISE, T_BG);
                cv_rrect(bx, ry + (rh - (hd ? 10 : 7)) / 2, bw, hd ? 10 : 7, 2,
                         (i == 1u || i == 4u) ? T_ACCENT : tc, T_RAISE);
                if (i == 0u && cfg->vco2_shape > 127u) str_cpy(b, "LINK", sizeof b);
                else fmt_int(b, V3[i]);
                cv_text_r((int32_t)rw - px0 - 6, ry + (rh - AF_S.h) / 2, &AF_S, b, T_TEXT, T_BG);
            }
        }
        cv_text_on(px0, h - (hd ? 28 : 16), &AF_S, FOOT[sub], T_DIM, T_SURF);
        break;
    }
    case GR_PARTS:
    case GR_PARTS2: {
        int32_t mode = parts_mode();
        uint32_t busy = 0u, vi;
        int32_t card_y0 = hd ? 86 : 60;
        for (i = 0; i < NTRK; i++)
            for (vi = 0; vi < NVOICE; vi++)
                if (trk[i].v[vi].active) busy++;
        cv_text_on(px0, hd ? 10 : 8, hd ? &AF_M : &AF_S, "MULTITIMBRAL VOICE ROUTER", T_THEME, T_SURF);
        cv_rect(px0, hd ? 38 : 24, iw, 1, T_RAISE);
        str_cpy(b, "MODE: ", sizeof b);
        str_cpy(b + 6, N_PMODE[mode % PT_N], sizeof b - 6);
        cv_text_on(px0, hd ? 46 : 32, &AF_M, b, T_ACCENT, T_SURF);
        str_cpy(b, "VOICES: ", sizeof b);
        fmt_int(b + 8, (int32_t)busy);
        str_cpy(b + str_len(b), "/32", sizeof b - str_len(b));
        cv_text_r((int32_t)rw - px0 - 2, hd ? 50 : 34, &AF_S, b, T_TEXT, T_SURF);
        for (i = 0; i < NTRK; i++) {
            int off = part_off(i);
            uint32_t vc = 0u;
            for (vi = 0; vi < NVOICE; vi++) if (trk[i].v[vi].active) vc++;
            if (NTRK > 4u) {
                int32_t col_gap = hd ? 10 : 4, cw_p = (iw - col_gap) / 2;
                int32_t ch_p = hd ? 70 : 36, cstep = hd ? 78 : 42;
                int32_t rx = px0 + (int32_t)(i / 4u) * (cw_p + col_gap), ry = card_y0 + (int32_t)(i % 4u) * cstep;
                cv_rrect(rx, ry, cw_p, ch_p, 4, T_BG, T_SURF);
                str_cpy(b, "T", sizeof b); b[1] = (char)('1' + i); b[2] = ' '; b[3] = 0;
                str_cpy(b + 3, eng_abbr(ENGINES[trk[i].eng_req % NENGINES]->name), sizeof b - 3);
                cv_text_on(rx + 6, ry + (hd ? 10 : 4), &AF_S, b, off ? T_DIM : T_TRK(i), T_BG);
                str_cpy(b, off ? "OFF" : "V:", sizeof b);
                if (!off) fmt_int(b + 2, (int32_t)vc);
                cv_text_r(rx + cw_p - 6, ry + (hd ? 10 : 4), &AF_S, b, off ? T_DIM : T_TEXT, T_BG);
                cv_rrect(rx + 6, ry + ch_p - (hd ? 18 : 14), cw_p - 12, hd ? 8 : 6, 2, T_RAISE, T_BG);
                if (!off) {
                    int32_t lw = clamp((int32_t)trk[i].p[P_LEVEL] * (cw_p - 12) / 127, 4, cw_p - 12);
                    cv_rrect(rx + 6, ry + ch_p - (hd ? 18 : 14), lw, hd ? 8 : 6, 2, T_TRK(i), T_RAISE);
                }
            } else {
                int32_t ry = card_y0 + (int32_t)i * 38;
                cv_rrect(px0, ry, iw, 32, 4, T_BG, T_SURF);
                str_cpy(b, "T", sizeof b); b[1] = (char)('1' + i); b[2] = ' '; b[3] = 0;
                str_cpy(b + 3, ENGINES[trk[i].eng_req % NENGINES]->name, sizeof b - 3);
                cv_text_on(px0 + 6, ry + 4, &AF_S, b, off ? T_DIM : T_TRK(i), T_BG);
                str_cpy(b, off ? "OFF" : "ON  V:", sizeof b);
                if (!off) fmt_int(b + 6, (int32_t)vc);
                cv_text_r((int32_t)rw - px0 - 6, ry + 4, &AF_S, b, off ? T_DIM : T_TEXT, T_BG);
                cv_rrect(px0 + 6, ry + 20, iw - 12, 6, 2, T_RAISE, T_BG);
                if (!off) {
                    int32_t lw = clamp((int32_t)trk[i].p[P_LEVEL] * (iw - 12) / 127, 4, iw - 12);
                    cv_rrect(px0 + 6, ry + 20, lw, 6, 2, T_TRK(i), T_RAISE);
                }
            }
        }
        break;
    }
    case GR_P5OSC:
    case GR_P5FLT:
    case GR_P5ENV:
    case GR_P5MOD:
        p5u_graph_right(pg->graph, c);
        break;
    default:
        draw_graph_edit_right_480(pg, t, ti, h);
        break;
    }
    /* Carril 2A extension point: GR_TS_FORM..GR_TS_PERF right-side wide layouts */
    (void)c;
    cv_oy = 0;
    cv_blit(rx_blit, graph_y() + y0);
    }
}
static void draw_graph_fx_left(const track_t *t, uint16_t c)
{
    uint32_t gw = ul_is_hd() ? ul_half_w() : 240u;
    uint32_t gh = graph_h(), slice_h = CV_MAX / gw, y0 = 0u;
    if (!slice_h) slice_h = 1u;
    while (y0 < gh) {
        uint32_t sh = (gh - y0) > slice_h ? slice_h : (gh - y0);
        cv_begin(gw, sh, T_BG);
        cv_oy = -(int32_t)y0;
        cv_rrect(3, 0, (int32_t)gw - 6, (int32_t)gh, 5, T_SURF, T_BG);
        cv_bg = T_SURF;
        if (!ul_is_hd() && gh <= 140u)
            cv_oy += GOY;
        graph_fx(t, c);
        cv_oy = 0;
        cv_blit(UIG_GX, graph_y() + y0);
        y0 += sh;
    }
}
static int ul_graph_left_sliceable(const page_t *pg)
{
    if (ui.home)
        return 1;
    switch (pg->graph) {
    case GR_SK_NOTES:
    case GR_SK_FEEL:
    case GR_SK_TAKE:
    case GR_SK_LANE:
    case GR_SK_ENV2:
    case GR_SK_STRUM:
    case GR_SK_FOL:
    case GR_SK_SONG:
    case GR_SK_OPS:
    case GR_PLAITS_PRO:
    case GR_BRAIDS_PRO:
    case GR_TAPE_MOT:
    case GR_BROWSE:
    case GR_BFIND:
    case GR_SLOTS:
    case GR_USER:
    case GR_SONG:
    case GR_PATS:
    case GR_EVENTS:
    case GR_PARTS:
    case GR_PARTS2:
    case GR_FILES:
    case GR_SLICES:
    case GR_P5OSC:
    case GR_P5FLT:
    case GR_P5ENV:
    case GR_P5MOD:
        return 0;
    default:
        return 1;
    }
}

static int ul_graph_uses_100px_oy(const page_t *pg, const track_t *t)
{
    if (ui.home)
        return 0;
    switch (pg->graph) {
    case GR_ADSR:
    case GR_LFO:
    case GR_LFO2A:
    case GR_LFO2B:
    case GR_SCALE:
    case GR_FX:
    case GR_SLCR:
    case GR_FILT:
    case GR_FMOP:
    case GR_FMOP2:
    case GR_FMENV:
        return 1;
    case GR_INS:
    case GR_INS2:
    case GR_INS2M:
    case GR_INS3:
    case GR_INS3M:
        return graph_h() < 150u;
    case GR_NONE:
        if (pg->fam == FAM_FX)
            return 0;
        if (pg->scope == SC_ENGINE && (t->eng_req % NENGINES == 7u ||
            (ENGINES[t->eng_req % NENGINES] == &ENG_SAMPLE && sample_wave.ready) ||
            t->eng_req % NENGINES == ENGI_FM6))
            return 1;
#if FELUCCA_FM4
        if ((pg->scope == SC_ENGINE || pg->id[0] == P_FM1_LEVEL) && t->eng_req % NENGINES == ENGI_DIGITAL)
            return 1;
#endif
        return 0;
    default:
        return 0;
    }
}
