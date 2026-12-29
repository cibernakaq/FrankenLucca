/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Editor Command 99 (ED_CRV): Caravel features control & inspection
 *   op 0: GET AFTERBURNER   [0]                                           -> [0, on, time(10..60), amt, damp]
 *   op 1: SET AFTERBURNER   [1, on, time, amt, damp]                      -> [1, rc]
 *   op 2: GET TRACK FILTER  [2, trk]                                      -> [2, trk, filt+64]
 *   op 3: SET TRACK FILTER  [3, trk, filt+64]                             -> [3, rc]
 *   op 4: GET LFO2          [4, trk]                                      -> [4, trk, rate, wave, phs, fade, sync, trig, pol]
 *   op 5: SET LFO2          [5, trk, rate, wave, phs, fade, sync, trig, pol] -> [5, rc]
 *   op 6: GET CHORD EXT     [6, trk]                                      -> [6, trk, src, ext, oct+2, mode, nactive, n0, n1, n2]
 *   op 7: SET CHORD EXT     [7, trk, src, ext, oct+2, mode]               -> [7, rc]
 *   op 8: CAPTURE INSPECT   [8, trk]                                      -> [8, trk, state, len_idx, quant, rn, ln]
 *   op 9: CAPTURE CMD       [9, trk, subop, val]                          -> [9, rc, state, ln]
 *         subop: 0=REC, 1=TOGGLE, 2=WIPE, 3=SET_LEN(0..5), 4=SET_QUANT(0..5)
 *   op 10: LOAD INIT        [10, trk, eng]                                -> [10, rc, trk, eng]
 *   op 11: BROWSER AUDIT    [11, eng]                                     -> [11, eng, npresets, abbr_len, cat_ok, init_total]
 *   op 12: GET PARTS        [12]                                          -> [12, mode, split+36, off_m, lyr_m, slo_m, shi_m]
 *   op 13: SET PARTS        [13, mode, split+36, off_m, lyr_m, slo_m, shi_m] -> [13, rc]
 *   op 14: GET CURVE        [14]                                          -> [14, pro_flag]
 *   op 15: SET CURVE        [15, pro_flag]                                -> [15, rc] */
#define ED_CRV 99u

static uint8_t ed_crv_v090_mod_delta(uint32_t kti, uint32_t pid);

static uint32_t ed_crv_step_engine_order(uint32_t cur_eng, int32_t dir)
{
    uint32_t r = eng_rank(cur_eng % NENGINES);
    int32_t step = dir > 0 ? 1 : -1;
    uint32_t k;
    for (k = 1u; k <= NENG_SHOWN; k++) {
        uint32_t cand = eng_vis((uint32_t)(((int32_t)r + step * (int32_t)k + (int32_t)NENG_SHOWN * 2) % (int32_t)NENG_SHOWN));
        if (eng_ok(cand))
            return cand;
    }
    return cur_eng % NENGINES;
}

static int ed_crv_workstation_op112(const uint8_t *a, uint32_t n)
{
    uint32_t sub = n >= 2u ? a[1] : 127u;
    uint32_t rc = 0u;
    uint32_t ti = song.sel % NTRK;

    switch (sub) {
    case 0u: { /* Row-2 companion knob: [k (0..3), delta_plus_64 (0..127)] */
        if (n < 4u || a[2] > 3u || a[3] > 127u) {
            rc = 1u;
        } else {
            int32_t s = (int32_t)a[3] - 64;
            if (s != 0 && !ul_edit_row2_knob(a[2], s))
                rc = 1u;
        }
        break;
    }
    case 1u: { /* Step active track's engine along ENGINE_ORDER: supports [0|63=prev, 1|65=next] */
        int32_t dir = 0;
        if (n >= 3u) {
            if (a[2] == 0u || a[2] == 63u) dir = -1;
            else if (a[2] == 1u || a[2] == 65u) dir = 1;
        }
        if (dir == 0) {
            rc = 1u;
        } else {
            uint32_t e = ed_crv_step_engine_order(TSEL->eng_req, dir);
            set_engine(e);
            ul_browser_reset_filters();
            ui_say("ENG: ", ENGINES[TSEL->eng_req % NENGINES]->name);
        }
        break;
    }
    case 2u: { /* Set active track's engine directly: [eng_id (0..NENGINES-1)] */
        uint32_t ei = n >= 3u ? a[2] : 255u;
        if (ei < NENGINES)
            ei = ul_engine_resolve_alias((uint8_t)ei);
        if (ei >= NENGINES || !eng_ok(ei)) {
            rc = 1u;
        } else {
            set_engine(ei);
            ul_browser_reset_filters();
            ui_say("ENG: ", ENGINES[TSEL->eng_req % NENGINES]->name);
        }
        break;
    }
    case 3u: { /* Switch active track: [trk (0..NTRK-1)] */
        if (n < 3u || a[2] >= NTRK) {
            rc = 1u;
        } else {
            char pb[4] = {(char)('1' + a[2]), 0, 0, 0};
            if (part_off(a[2])) {
                parts_set_off(a[2], 0);
                track_select(a[2]);
                ui_say("PART ON ", pb);
            } else {
                track_select(a[2]);
                ui_say("PART ", pb);
            }
        }
        break;
    }
    case 4u: { /* Set/toggle P_AHOLD (Arp Latch / Hold): [0=off, 1=on, 2/absent=toggle] */
        track_t *t = TSEL;
        if (n >= 3u && a[2] <= 1u)
            t->p[P_AHOLD] = (int16_t)a[2];
        else
            t->p[P_AHOLD] = t->p[P_AHOLD] ? 0 : 1;
        ui_message(t->p[P_AHOLD] ? "ARP LATCH ON" : "ARP LATCH OFF");
        break;
    }
    case 5u: { /* Smart Mutate / Undo: [mode (0=smart mutate, 1=undo)] */
        if (n < 3u || a[2] > 1u) {
            rc = 1u;
        } else if (a[2] == 0u) {
            ui.mph_pos = 0u;
            ul_ext.mph_wild = 0u;
            mph_mutate();
        } else if (!ul_mut_undo()) {
            rc = 1u;
        }
        break;
    }
    case 6u: { /* Direct Tap Tempo hit */
        if (song.g[G_CLOCK])
            rc = 1u;
        glo_tap();
        break;
    }
    case 7u: { /* Step active track's preset strictly within current engine: [0|63=prev, 1|65=next] */
        int32_t dir = 0;
        if (n >= 3u) {
            if (a[2] == 0u || a[2] == 63u) dir = -1;
            else if (a[2] == 1u || a[2] == 65u) dir = 1;
        }
        if (dir == 0) {
            rc = 1u;
        } else {
            char sn[36];
            ul_preset_step_active_list(dir);
#ifdef UL_WS_TELEM_HASH_DEFINED
            sound_name(TSEL, sn);
#else
            str_cpy(sn, ENGINES[TSEL->eng_req]->name, sizeof sn);
#endif
            ui_say("PRST: ", sn);
            ul_ws_telem.dirty = 1u;
            sync_reload = 1u;
        }
        break;
    }
    case 8u: { /* v5.48 Set/cycle HOME 8-control mode: [0=8ENG, 1=4P4, 2=MIX, 127=cycle] */
        if (n < 3u || a[2] == 127u) {
            ul_home_knob_mode_cycle();
        } else if (a[2] <= 2u) {
            ul_home_knob_mode_set(a[2]);
        } else {
            rc = 1u;
        }
        ul_ws_telem.dirty = 1u;
        break;
    }
    case 9u: { /* v5.48 GET_ENG_PAGES: [112, 9, trk] -> [112, 9, ti, eng, cnt, (pi_lo7, pi_hi1, name6)*cnt] */
        uint32_t t_req = (n >= 3u && a[2] < NTRK) ? a[2] : (song.sel % NTRK);
        uint32_t p_ids[12];
        uint32_t cnt = 0u, i, j;
        for (i = 0u; i < NPAGES && cnt < 12u; i++) {
            if (PAGES[i].fam == FAM_EDIT && page_visible_for_trk(i, t_req))
                p_ids[cnt++] = i;
        }
        ed_b(112u); ed_b(9u); ed_b((uint8_t)(t_req & 127u));
        ed_b((uint8_t)(trk[t_req].eng_req & 127u));
        ed_b((uint8_t)cnt);
        for (i = 0u; i < cnt; i++) {
            const char *nm = PAGES[p_ids[i]].title ? PAGES[p_ids[i]].title : "";
            int ended = 0;
            ed_b((uint8_t)(p_ids[i] & 127u));
            ed_b((uint8_t)((p_ids[i] >> 7) & 1u));
            for (j = 0u; j < 6u; j++) {
                uint8_t ch = ' ';
                if (!ended) {
                    uint8_t c0 = (uint8_t)nm[j];
                    if (c0 == 0u) ended = 1;
                    else if (c0 >= 0x20u && c0 <= 0x7Eu) ch = c0;
                }
                ed_b(ch);
            }
        }
        return 1;
    }
    case 10u: /* v5.48 GET_PAGE_SLOTS: [112, 10, pi_lo7, pi_hi1] */
    case 11u: { /* v5.48 SET_PAGE_SLOT: [112, 11, pi_lo7, pi_hi1, slot(0..3), mode(0=delta,1=abs7), val7] */
        uint32_t pi = (n >= 4u) ? ((uint32_t)(a[2] & 127u) | ((uint32_t)(a[3] & 1u) << 7)) : (uint32_t)ui.page;
        uint32_t k, j, slot_cnt = 0u;
        if (pi >= NPAGES) { ed_b(112u); ed_b((uint8_t)sub); ed_b(0u); ed_b(0u); ed_b(0u); return 1; }
        const page_t *pg = &PAGES[pi];
        if (sub == 11u && n >= 7u && a[4] < 4u) {
            uint32_t sl = a[4];
            uint32_t mode = a[5] & 1u;
            int32_t v7 = (int32_t)(a[6] & 127u);
            if (pg->id[sl] != 0xFFu) {
                int16_t *vp = 0;
                const param_desc_t *d = page_desc(pg, sl, &vp);
                if (d && vp) {
                    int32_t nv = *vp;
                    if (mode == 0u) nv += (v7 - 64);
                    else nv = (int32_t)d->min + v7 * ((int32_t)d->max - (int32_t)d->min) / 127;
                    *vp = (int16_t)clamp(nv, d->min, d->max);
                    ui.force = 1;
                }
            } else if (duell_ui_page(pg->graph)) {
                int32_t ds = (mode == 0u) ? (v7 - 64) : ((v7 >= 64) ? 1 : -1);
                if (mode == 1u) {
                    const char *lb0 = ""; const char *u0 = ""; int32_t r0 = -1; char vb0[16];
                    if (duell_ui_card(pg->graph, sl, &lb0, vb0, &u0, &r0) && r0 >= 0) {
                        int32_t cur7 = r0 * 127 / 1000;
                        ds = (v7 - cur7) / 4;
                        if (ds == 0 && v7 != cur7) ds = (v7 > cur7) ? 1 : -1;
                    }
                }
                if (ds != 0) duell_ui_knob(pg->graph, sl, ds);
                ui.force = 1;
            }
            ul_ws_telem.dirty = 1u;
        }
        ed_b(112u); ed_b((uint8_t)sub);
        ed_b((uint8_t)(pi & 127u));
        ed_b((uint8_t)((pi >> 7) & 1u));
        for (k = 0u; k < 4u; k++) {
            if (pg->id[k] != 0xFFu) slot_cnt++;
            else if (duell_ui_page(pg->graph)) slot_cnt++;
        }
        ed_b((uint8_t)slot_cnt);
        for (k = 0u; k < 4u; k++) {
            const char *lb = ""; const char *un = ""; char vb[16]; int32_t rat = 0; int ok = 0;
            vb[0] = 0;
            if (pg->id[k] != 0xFFu) {
                int16_t *vp = 0;
                const param_desc_t *d = page_desc(pg, k, &vp);
                if (d && vp) {
                    int32_t span = (int32_t)d->max - (int32_t)d->min;
                    lb = d->label ? d->label : "";
                    param_format(d, *vp, vb, &un);
                    rat = span > 0 ? clamp(((int32_t)*vp - (int32_t)d->min) * 1000 / span, 0, 1000) : 0;
                    ok = 1;
                }
            } else if (duell_ui_page(pg->graph)) {
                duell_ui_card(pg->graph, k, &lb, vb, &un, &rat);
                if (rat < 0) rat = 0;
                ok = 1;
            }
            if (!ok) continue;
            ed_b((uint8_t)clamp(rat * 127 / 1000, 0, 127));
            int e1 = 0, e2 = 0;
            for (j = 0u; j < 6u; j++) {
                uint8_t c1 = ' ';
                if (!e1) { uint8_t ch = (uint8_t)lb[j]; if (!ch) e1 = 1; else if (ch >= 0x20u && ch <= 0x7Eu) c1 = ch; }
                ed_b(c1);
            }
            for (j = 0u; j < 6u; j++) {
                uint8_t c2 = ' ';
                if (!e2) { uint8_t ch = (uint8_t)vb[j]; if (!ch) e2 = 1; else if (ch >= 0x20u && ch <= 0x7Eu) c2 = ch; }
                ed_b(c2);
            }
        }
        return 1;
    }
    case 12u: { /* v5.49 GET_MOD_RINGS: [112, 12, trk] -> [112, 12, ti, d0..d15] (0..127, 64=neutral) */
        uint32_t t_req = (n >= 3u && a[2] < NTRK) ? a[2] : (song.sel % NTRK);
        static const uint8_t MR_PIDS[16] = {
            P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7,
            P_E0, P_E1, P_E2, P_DETUNE, P_ATK, P_DEC, P_LEVEL, P_PAN
        };
        uint32_t k;
        ed_b(112u); ed_b(12u); ed_b((uint8_t)(t_req & 127u));
        for (k = 0u; k < 16u; k++)
            ed_b(ed_crv_v090_mod_delta(t_req, MR_PIDS[k]));
        return 1;
    }
    case 13u: { /* v5.52 GET_FX_MASTER_TELEM: [112, 13, trk(0..7), slot(0..2)] */
        uint32_t t_req = (n >= 3u && a[2] < NTRK) ? a[2] : (song.sel % NTRK);
        uint32_t sl = (n >= 4u && a[3] < 3u) ? a[3] : 0u;
        uint32_t si = sl * NTRK + t_req;
        float gr_db[UL_DYNEQ_BANDS];
        uint8_t act_mask = 0u;
        uint32_t k;
        int32_t fx_ty = 0, fx_a = 0, fx_b = 0, fx_c = 0;
        if (sl == 0u) {
            fx_ty = trk[t_req].p[P_ITYPE];
            fx_a  = trk[t_req].p[P_IA];
            fx_b  = trk[t_req].p[P_IB];
            fx_c  = trk[t_req].p[P_IC];
        } else if (sl == 1u) {
            fx_ty = (int32_t)ul_ext.ins2[t_req].type;
            fx_a  = (int32_t)ul_ext.ins2[t_req].a;
            fx_b  = (int32_t)ul_ext.ins2[t_req].b;
            fx_c  = (int32_t)ul_ext.ins2[t_req].c;
        } else {
            fx_ty = (int32_t)ul_ins3[t_req].type;
            fx_a  = (int32_t)ul_ins3[t_req].a;
            fx_b  = (int32_t)ul_ins3[t_req].b;
            fx_c  = (int32_t)ul_ins3[t_req].c;
        }
        ul_dyneq_get_telemetry(si, gr_db, &act_mask);
        float tp_db = ul_lufs_master.true_peak_db;
        float lufs_m = ul_lufs_master.momentary_lufs;
        float lim_gr = ul_lufs_master.gr_db;
#if !defined(__PI32V2__)
        if (ul_mlim_f32.gr_db > lim_gr) lim_gr = ul_mlim_f32.gr_db;
#endif
        if (tp_db < -48.0f) tp_db = -48.0f;
        if (tp_db > 6.0f) tp_db = 6.0f;
        if (lufs_m < -60.0f) lufs_m = -60.0f;
        if (lufs_m > 0.0f) lufs_m = 0.0f;
        if (lim_gr < 0.0f) lim_gr = 0.0f;
        if (lim_gr > 18.0f) lim_gr = 18.0f;
        ed_b(112u); ed_b(13u);
        ed_b((uint8_t)(t_req & 7u));
        ed_b((uint8_t)(sl & 3u));
        for (k = 0u; k < UL_DYNEQ_BANDS; k++)
            ed_b((uint8_t)clamp((int32_t)(-gr_db[k] * (127.0f / 12.0f) + 0.5f), 0, 127));
        ed_b((uint8_t)(act_mask & 0x7Fu));
        ed_b((uint8_t)((act_mask >> 7) & 1u));
        ed_b((uint8_t)clamp((int32_t)((tp_db + 48.0f) * (127.0f / 54.0f) + 0.5f), 0, 127));
        ed_b((uint8_t)clamp((int32_t)((lufs_m + 60.0f) * (127.0f / 60.0f) + 0.5f), 0, 127));
        ed_b((uint8_t)clamp((int32_t)(lim_gr * (127.0f / 18.0f) + 0.5f), 0, 127));
        ed_b((uint8_t)clamp(fx_a, 0, 127));
        ed_b((uint8_t)clamp(fx_b, 0, 127));
        ed_b((uint8_t)clamp(fx_c, 0, 127));
        ed_b((uint8_t)clamp(fx_ty, 0, 127));
        return 1;
    }
    case 14u: { /* v5.52 QUICK_JUMP: act=0 JUMP_PAGE(pi_lo7, pi_hi1), act=1 LIST_VISIBLE_PAGES(trk, fam) */
        uint32_t act = (n >= 3u) ? (a[2] & 7u) : 0u;
        if (act == 0u) {
            uint32_t pi = (n >= 5u) ? ((uint32_t)(a[3] & 127u) | ((uint32_t)(a[4] & 1u) << 7)) : (uint32_t)NPAGES;
            uint8_t ok = 0u;
            if (pi < NPAGES) {
                ui.home = 0;
                ui.page = (uint8_t)pi;
                ui.force = 1;
                ul_ws_telem.dirty = 1u;
                ok = 1u;
            }
            ed_b(112u); ed_b(14u); ed_b(0u);
            ed_b((uint8_t)(pi & 127u));
            ed_b((uint8_t)((pi >> 7) & 1u));
            ed_b(ok);
            return 1;
        }
        if (act == 1u) {
            uint32_t t_req = (n >= 4u && a[3] < NTRK) ? a[3] : (song.sel % NTRK);
            uint32_t fam_req = (n >= 5u) ? (a[4] & 127u) : 127u;
            uint32_t p_ids[16];
            uint32_t cnt = 0u, i, j;
            for (i = 0u; i < NPAGES && cnt < 16u; i++) {
                if (fam_req != 127u && (uint32_t)PAGES[i].fam != fam_req) continue;
                if (page_visible_for_trk(i, t_req))
                    p_ids[cnt++] = i;
            }
            ed_b(112u); ed_b(14u); ed_b(1u);
            ed_b((uint8_t)(t_req & 7u));
            ed_b((uint8_t)(fam_req & 127u));
            ed_b((uint8_t)cnt);
            for (i = 0u; i < cnt; i++) {
                const char *nm = PAGES[p_ids[i]].title ? PAGES[p_ids[i]].title : "";
                int ended = 0;
                ed_b((uint8_t)(p_ids[i] & 127u));
                ed_b((uint8_t)((p_ids[i] >> 7) & 1u));
                ed_b((uint8_t)(PAGES[p_ids[i]].fam & 127u));
                for (j = 0u; j < 6u; j++) {
                    uint8_t ch = ' ';
                    if (!ended) {
                        uint8_t c0 = (uint8_t)nm[j];
                        if (c0 == 0u) ended = 1;
                        else if (c0 >= 0x20u && c0 <= 0x7Eu) ch = c0;
                    }
                    ed_b(ch);
                }
            }
            return 1;
        }
        rc = 1u;
        break;
    }
    case 15u: { /* v5.53 PERF_QUAD: act=0 QUERY, 1 BPM_DELTA, 2 CUT_DELTA, 3 RES_DELTA; a[3]=delta+64 */
        uint32_t act = (n >= 3u) ? (a[2] & 3u) : 0u;
        int32_t delta = (n >= 4u) ? ((int32_t)(a[3] & 127u) - 64) : 0;
        uint32_t t_i = song.sel % NTRK;
        track_t *t = &trk[t_i];
        const engine_t *en = ENGINES[t->eng_req % NENGINES];
        uint32_t cut_pid = 0xFFu, res_pid = 0xFFu, ek;
        uint8_t ok = 1u;
        uint32_t bpm_out;
        int32_t cut_out, res_out;
        uint8_t cut_mod = 64u, res_mod = 64u;
        if (en) {
            for (ek = 0u; ek < 8u; ek++) {
                const param_desc_t *pd = &en->edit[ek];
                const char *lb = pd->label;
                if (!lb || lb[0] == '\0' || lb[0] == '-') continue;
                if (cut_pid == 0xFFu && (pd->fmt == F_CUTOFF ||
                    strcmp(lb, "CUT") == 0 || strcmp(lb, "CUTOFF") == 0 ||
                    strcmp(lb, "LPF") == 0 || strcmp(lb, "FILT") == 0)) {
                    cut_pid = P_E0 + ek;
                }
                if (res_pid == 0xFFu && (
                    strcmp(lb, "RES") == 0 || strcmp(lb, "RESO") == 0 ||
                    strcmp(lb, "Q") == 0 || strcmp(lb, "EMPH") == 0)) {
                    res_pid = P_E0 + ek;
                }
            }
        }
        if (act == 1u && delta != 0) {
            if (ui_prefs & PREF_BPM_LOCK) {
                ok = 0u;
                ui_message("BPM LOCKED");
            } else {
                song.g[G_BPM] = (int16_t)clamp((int32_t)song.g[G_BPM] + delta, GP[G_BPM].min, GP[G_BPM].max);
                ui.bpm_t = 40;
                ui.force = 1;
            }
        } else if (act == 2u && delta != 0) {
            if (cut_pid != 0xFFu) {
                t->p[cut_pid] = (int16_t)clamp((int32_t)t->p[cut_pid] + delta, 0, 127);
            } else {
                crv_filt[t_i] = (int8_t)clamp((int32_t)crv_filt[t_i] + delta, -64, 63);
            }
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        } else if (act == 3u && delta != 0) {
            if (res_pid != 0xFFu) {
                t->p[res_pid] = (int16_t)clamp((int32_t)t->p[res_pid] + delta, 0, 127);
                ul_ws_telem.dirty = 1u;
                ui.force = 1;
            } else {
                ok = 0u;
            }
        }
        bpm_out = (uint32_t)clamp(song.g[G_BPM], 40, 240);
        if (cut_pid != 0xFFu) {
            cut_out = clamp((int32_t)t->p[cut_pid], 0, 127);
            cut_mod = ed_crv_v090_mod_delta(t_i, cut_pid);
        } else {
            cut_out = clamp((int32_t)crv_filt[t_i] + 64, 0, 127);
        }
        if (res_pid != 0xFFu) {
            res_out = clamp((int32_t)t->p[res_pid], 0, 127);
            res_mod = ed_crv_v090_mod_delta(t_i, res_pid);
        } else {
            res_out = 0;
        }
        ed_b(112u);
        ed_b(15u);
        ed_b((uint8_t)(t_i & 7u));
        ed_b((uint8_t)(bpm_out & 127u));
        ed_b((uint8_t)((bpm_out >> 7) & 127u));
        ed_b((uint8_t)cut_out);
        ed_b((uint8_t)res_out);
        ed_b(cut_mod);
        ed_b(res_mod);
        ed_b((uint8_t)((ui_prefs & PREF_BPM_LOCK) ? 1u : 0u));
        ed_b(ok);
        return 1;
    }
    default:
        rc = 1u;
        break;
    }

    ti = song.sel % NTRK;
    {
        uint32_t bpm = (uint32_t)clamp(song.g[G_BPM], 40, 240);
        ed_b(112u);
        ed_b(sub & 127u);
        ed_b(ti & 127u);
        ed_b(trk[ti].eng_req & 127u);
        ed_b(rc & 127u);
        ed_b(trk[ti].p[P_AHOLD] ? 1u : 0u);
        ed_b(bpm & 127u);
        ed_b((bpm >> 7) & 127u);
        ed_b(ul_mut_undo_avail(ti) ? 1u : 0u);
        ed_b(ul_mut_count & 127u);
    }
    ui.force = 1;
    return 1;
}

#ifndef UL_WS_TELEM_DEFINED
typedef struct {
    char lbl[7];
    uint8_t val7;
} ul_ws_telem_slot_t;

typedef struct {
    ul_ws_telem_slot_t slot[8];
    uint32_t hash;
    uint8_t dirty;
} ul_ws_telem_t;

static ul_ws_telem_t ul_ws_telem;
#endif

typedef struct {
    int16_t p[P_COUNT];
    uint8_t eng_req, preset, user, trk_init;
    uint8_t has_a, showing_a;
    ul_duell_trk_t duell;
    ul_ins2_cfg_t ins2;
    ul_p6_cfg_t p6;
    ul_fumi_trk_t fumi;
    ul_skiff_trk_t sk;
    int8_t crv_filt;
    lfo2_cfg_t lfo2;
    uint8_t fm6[FP_SIZE];
    uint8_t fm6_slot;
#ifdef UNLEASHED_UL_HYPER8_STATE_H
    ul_h8_trk_t h8;
#endif
#ifdef UNLEASHED_VAPRO_DSP_DONE
    ul_vapro_cfg_t vapro;
#endif
#ifdef UNLEASHED_UL_MODX_STATE_H
    ul_modx_cfg_t modx;
#endif
} ul_cmp_slot_t;

static ul_cmp_slot_t cmp_buf[NTRK] __attribute__((section(".pool")));
static uint8_t crv_telem_armed;
static uint32_t crv_telem_resets;

static uint32_t ed_crv_cmp_state(uint32_t ti)
{
    const ul_cmp_slot_t *c = &cmp_buf[ti % NTRK];
    return (c->has_a ? 1u : 0u) | (c->showing_a ? 2u : 0u);
}

static void ed_crv_cmp_save(uint32_t ti)
{
    track_t *t = &trk[ti];
    ul_cmp_slot_t *c = &cmp_buf[ti];
    memcpy(c->p, t->p, sizeof c->p);
    c->eng_req = t->eng_req;
    c->preset = t->preset;
    c->user = t->user;
    c->trk_init = trk_init_flag[ti];
    c->duell = ul_ext.duell[ti];
    c->ins2 = ul_ext.ins2[ti];
    c->p6 = ul_ext.p6[ti];
    c->fumi = ul_ext.fumi[ti];
    c->sk = ul_ext.sk[ti];
    c->crv_filt = crv_filt[ti];
    c->lfo2 = lfo2_cfg[ti];
    memcpy(c->fm6, fm6_patch[ti], FP_SIZE);
    c->fm6_slot = fm6_slot[ti];
#ifdef UNLEASHED_UL_HYPER8_STATE_H
    c->h8 = ul_h8_cfg[ti];
#endif
#ifdef UNLEASHED_VAPRO_DSP_DONE
    c->vapro = ul_vapro_cfg[ti];
#endif
    c->has_a = 1u;
    c->showing_a = 0u;
}

static void ed_crv_cmp_swap(uint32_t ti)
{
    track_t *t = &trk[ti];
    ul_cmp_slot_t *c = &cmp_buf[ti];
    uint8_t old_eng = t->eng_req;
    int16_t old_voice = t->p[P_VOICE];
    uint32_t i;

    fm1_irq_off();
    for (i = 0; i < P_COUNT; i++) {
        int16_t v = t->p[i];
        t->p[i] = c->p[i];
        c->p[i] = v;
    }
    {
        uint8_t e = t->eng_req, pr = t->preset, u = t->user, init = trk_init_flag[ti];
        t->eng_req = c->eng_req;
        t->preset = c->preset;
        t->user = c->user;
        trk_init_flag[ti] = c->trk_init;
        c->eng_req = e;
        c->preset = pr;
        c->user = u;
        c->trk_init = init;
    }
    {
        ul_duell_trk_t d = ul_ext.duell[ti];
        ul_ins2_cfg_t ins = ul_ext.ins2[ti];
        ul_p6_cfg_t p6 = ul_ext.p6[ti];
        ul_fumi_trk_t fm = ul_ext.fumi[ti];
        ul_skiff_trk_t sk = ul_ext.sk[ti];
        int8_t cf = crv_filt[ti];
        lfo2_cfg_t l2 = lfo2_cfg[ti];
        ul_ext.duell[ti] = c->duell;
        ul_ext.ins2[ti] = c->ins2;
        ul_ext.p6[ti] = c->p6;
        ul_ext.fumi[ti] = c->fumi;
        ul_ext.sk[ti] = c->sk;
        crv_filt[ti] = c->crv_filt;
        lfo2_cfg[ti] = c->lfo2;
        c->duell = d;
        c->ins2 = ins;
        c->p6 = p6;
        c->fumi = fm;
        c->sk = sk;
        c->crv_filt = cf;
        c->lfo2 = l2;
    }
#ifdef UNLEASHED_UL_HYPER8_STATE_H
    {
        ul_h8_trk_t h8 = ul_h8_cfg[ti];
        ul_h8_cfg[ti] = c->h8;
        c->h8 = h8;
        h8_eff[ti].ok = 0u;
    }
#endif
#ifdef UNLEASHED_VAPRO_DSP_DONE
    {
        ul_vapro_cfg_t vp = ul_vapro_cfg[ti];
        ul_vapro_cfg[ti] = c->vapro;
        c->vapro = vp;
        ul_vapro_dirty = 1u;
    }
#endif
    if (t->eng_req != old_eng || t->p[P_VOICE] != old_voice)
        panic_req |= (uint8_t)(1u << ti);
    fm1_irq_on();

    {
        uint8_t v[FP_SIZE];
        uint8_t sl = fm6_slot[ti];
        memcpy(v, fm6_patch[ti], FP_SIZE);
        fm6_set_patch(ti, c->fm6);
        fm6_slot[ti] = c->fm6_slot;
        fm6_own_ok &= (uint8_t)~(1u << ti);
        memcpy(c->fm6, v, FP_SIZE);
        c->fm6_slot = sl;
    }
    if (t == TSEL)
        sync_reload = 1;
}

static void ed_crv_emit_telem(void)
{
    uint32_t ti = song.sel % NTRK;
    uint32_t k, j;
    ed_b(113u);
    ed_b(ti & 0x7Fu);
    ed_b(trk[ti].eng_req & 0x7Fu);
    ed_b(trk[ti].p[P_AHOLD] ? 1u : 0u);
    ed_b(ed_crv_cmp_state(ti) & 0x03u);
    for (k = 0; k < 8u; k++) {
        const char *lbl = ul_ws_telem.slot[k].lbl;
        int ended = 0;
        ed_b(ul_ws_telem.slot[k].val7 & 0x7Fu);
        for (j = 0; j < 6u; j++) {
            uint8_t ch = ' ';
            if (!ended) {
                uint8_t c = (uint8_t)lbl[j];
                if (c == 0u)
                    ended = 1;
                else if (c >= 0x20u && c <= 0x7Eu)
                    ch = c;
            }
            ed_b(ch);
        }
    }
}

static void ed_crv_telem_poll(void)
{
    if (ul_voc_ext_sync_pend && usb.config && (so_w - so_r + 16u <= SXQ)) {
        ul_voc_ext_sync_pend = 0u;
        ed_begin(ED_CRV);
        ed_b(126u);
        ed_b(2u);
        ed_b(ul_voc_ext_sync_trk & 0x7Fu);
        ed_b(ul_voc_ext_sync_on & 1u);
        ed_b(2u);
        ed_send();
    }
    if (!crv_telem_armed)
        return;
    if (!usb.config || usb.resets != crv_telem_resets) {
        crv_telem_armed = 0u;
        return;
    }
#ifdef UL_WS_TELEM_HASH_DEFINED
    {
        uint32_t h = ul_ws_telem_state_hash();
        if (h != ul_ws_telem.hash) {
            ul_ws_telem.hash = h;
            ul_ws_telem.dirty = 1u;
        }
    }
#endif
    if (!ul_ws_telem.dirty)
        return;
    if (so_w - so_r + 24u > SXQ)
        return;
    ul_ws_telem.dirty = 0u;
    ed_begin(ED_CRV);
    ed_crv_emit_telem();
    ed_send();
}

static int ed_crv_workstation_op113(const uint8_t *a, uint32_t n)
{
    uint32_t mode = n >= 2u ? a[1] : 0u;
#ifdef UL_WS_TELEM_HASH_DEFINED
    if (!ul_ws_telem.hash) {
        ui.force = 1;
        ui_draw();
        ul_ws_telem.hash = ul_ws_telem_state_hash();
    }
#endif
    if (mode == 0u) {
        crv_telem_armed = 1u;
        crv_telem_resets = usb.resets;
#ifdef UL_WS_TELEM_HASH_DEFINED
        ul_ws_telem.hash = ul_ws_telem_state_hash();
#endif
        ul_ws_telem.dirty = 0u;
    } else if (mode == 2u) {
        crv_telem_armed = 0u;
    }
    ed_crv_emit_telem();
    return 1;
}

static int ed_crv_workstation_op114(const uint8_t *a, uint32_t n)
{
    uint32_t mode = n >= 2u ? a[1] : 0u;
    uint32_t ti = song.sel % NTRK;
    uint32_t rc = 0u;

    switch (mode) {
    case 0u:
        break;
    case 1u:
        ed_crv_cmp_save(ti);
        ul_ws_telem.dirty = 1u;
        ui.force = 1;
        break;
    case 2u:
        if (!cmp_buf[ti].has_a) {
            rc = 1u;
        } else {
            ed_crv_cmp_swap(ti);
            cmp_buf[ti].showing_a ^= 1u;
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        }
        break;
    case 3u:
        if (cmp_buf[ti].has_a && cmp_buf[ti].showing_a)
            ed_crv_cmp_swap(ti);
        cmp_buf[ti].has_a = 0u;
        cmp_buf[ti].showing_a = 0u;
        ul_ws_telem.dirty = 1u;
        ui.force = 1;
        break;
    default:
        rc = 1u;
        break;
    }

    ed_b(114u);
    ed_b(ti & 0x7Fu);
    ed_b(cmp_buf[ti].has_a ? 1u : 0u);
    ed_b(cmp_buf[ti].showing_a ? 1u : 0u);
    ed_b(rc & 0x7Fu);
    return 1;
}

_Static_assert(SM_SRC_N <= 127u && SM_DST_N <= 127u, "ED_CRV op 115 requires 7-bit SM_SRC_N and SM_DST_N");
_Static_assert(UL_SMAT_SLOTS <= 127u && SM_CRV_N <= 127u && SM_POL_N <= 127u, "ED_CRV op 115 meta counts must fit in 7-bit");

static int ed_crv_smat_bulk_op115(const uint8_t *a, uint32_t n)
{
    uint32_t sub = n >= 2u ? a[1] : 127u;

    switch (sub) {
    case 0u: { /* READ_RANGE: [115, 0, trk(0..3), start(0..39), count(1..40)] */
        uint32_t ti = (n >= 3u) ? a[2] : (song.sel % NTRK);
        uint32_t start = (n >= 4u) ? a[3] : 0u;
        uint32_t req_cnt = (n >= 5u) ? a[4] : UL_SMAT_SLOTS;
        uint32_t actual = 0u, i;

        if (ti < NTRK && start < UL_SMAT_SLOTS && req_cnt > 0u) {
            uint32_t avail = UL_SMAT_SLOTS - start;
            uint32_t room = (sizeof(ed_out) > ed_n + 6u) ? ((sizeof(ed_out) - 1u - (ed_n + 5u)) / 7u) : 0u;
            actual = req_cnt < avail ? req_cnt : avail;
            if (actual > room) actual = room;
            if (actual > 127u) actual = 127u;
        }
        ed_b(115u);
        ed_b(0u);
        ed_b(ti & 0x7Fu);
        ed_b(start & 0x7Fu);
        ed_b(actual & 0x7Fu);
        for (i = 0u; i < actual; i++) {
            const ul_smod_slot_t *sl = &ul_smat[ti][start + i];
            int32_t av = sl->amt;
            uint32_t mag = (uint32_t)(av < 0 ? -av : av);
            if (mag > 100u) mag = 100u;
            ed_b((sl->src < SM_SRC_N ? sl->src : 0u) & 0x7Fu);
            ed_b((sl->dst < SM_DST_N ? sl->dst : 0u) & 0x7Fu);
            ed_b((sl->curve < SM_CRV_N ? sl->curve : 0u) & 0x7Fu);
            ed_b((sl->pol < SM_POL_N ? sl->pol : 0u) & 0x7Fu);
            ed_b(mag & 0x7Fu);
            ed_b(av < 0 ? 1u : 0u);
            ed_b((sl->flags & SM_FLG_BYPASS) ? 1u : 0u);
        }
        return 1;
    }
    case 1u: { /* WRITE_SLOT: [115, 1, trk, slot(0..39), src, dst, curve, pol, amt_mag(0..100), amt_neg(0|1), bypass(0|1)] */
        uint32_t ti = n >= 3u ? a[2] : 0u;
        uint32_t si = n >= 4u ? a[3] : 0u;
        if (n >= 11u && ti < NTRK && si < UL_SMAT_SLOTS) {
            ul_smod_slot_t *sl = &ul_smat[ti][si];
            uint32_t src = a[4] < SM_SRC_N ? a[4] : 0u;
            uint32_t dst = a[5] < SM_DST_N ? a[5] : 0u;
            uint32_t crv = a[6] < SM_CRV_N ? a[6] : 0u;
            uint32_t pol = a[7] < SM_POL_N ? a[7] : 0u;
            int32_t  mag = a[8] > 100u ? 100 : (int32_t)a[8];
            uint32_t neg = a[9] ? 1u : 0u;
            uint32_t byp = a[10] ? 1u : 0u;

            sl->src   = (uint8_t)src;
            sl->dst   = (uint8_t)dst;
            sl->curve = (uint8_t)crv;
            sl->pol   = (uint8_t)pol;
            sl->amt   = (int8_t)(neg ? -mag : mag);
            if (byp) sl->flags |= SM_FLG_BYPASS;
            else     sl->flags &= (uint8_t)~SM_FLG_BYPASS;
            ul_smat_refresh_flags(ti);
            ui.force = 1;

            ed_b(115u);
            ed_b(1u);
            ed_b(ti & 0x7Fu);
            ed_b(si & 0x7Fu);
            ed_b(sl->src & 0x7Fu);
            ed_b(sl->dst & 0x7Fu);
            ed_b(sl->curve & 0x7Fu);
            ed_b(sl->pol & 0x7Fu);
            ed_b((uint32_t)mag & 0x7Fu);
            ed_b(sl->amt < 0 ? 1u : 0u);
            ed_b(byp);
            ed_b(0u);
        } else {
            ed_b(115u);
            ed_b(1u);
            ed_b(ti & 0x7Fu);
            ed_b(si & 0x7Fu);
            ed_b(0u); ed_b(0u); ed_b(0u); ed_b(0u);
            ed_b(0u); ed_b(0u); ed_b(0u); ed_b(1u);
        }
        return 1;
    }
    case 2u: { /* CLEAR_TRK: [115, 2, trk] */
        uint32_t ti = n >= 3u ? a[2] : (song.sel % NTRK);
        if (ti < NTRK) {
            memset(ul_smat[ti], 0, sizeof(ul_smat[ti]));
            ul_smat_refresh_flags(ti);
            ui.force = 1;
            ed_b(115u);
            ed_b(2u);
            ed_b(ti & 0x7Fu);
            ed_b(0u);
        } else {
            ed_b(115u);
            ed_b(2u);
            ed_b(ti & 0x7Fu);
            ed_b(1u);
        }
        return 1;
    }
    case 3u: { /* META_INFO: [115, 3] */
        ed_b(115u);
        ed_b(3u);
        ed_b(UL_SMAT_SLOTS & 0x7Fu);
        ed_b(SM_SRC_N & 0x7Fu);
        ed_b(SM_DST_N & 0x7Fu);
        ed_b(SM_CRV_N & 0x7Fu);
        ed_b(SM_POL_N & 0x7Fu);
        return 1;
    }
    default:
        ed_b(115u);
        ed_b(sub & 0x7Fu);
        ed_b(1u);
        return 1;
    }
}

static int16_t  vtl_syx_wave[VTL_USR_SLOTS][VTL_USR_FRAMES][VITALIS_WT_N] __attribute__((section(".pool")));
static uint8_t  vtl_syx_wave_inited[VTL_USR_SLOTS];
static int8_t   vtl_syx_harm_re[VTL_USR_SLOTS][VTL_USR_FRAMES][VITALIS_HARM] __attribute__((section(".pool")));
static int8_t   vtl_syx_harm_im[VTL_USR_SLOTS][VTL_USR_FRAMES][VITALIS_HARM] __attribute__((section(".pool")));
static uint8_t  vtl_syx_harm_inited[VTL_USR_SLOTS];
static int16_t  vtl_syx_pcm[2048] __attribute__((section(".pool")));
static uint32_t vtl_syx_pcm_len;

static void ed_crv_v090_knob_target(uint32_t k, uint32_t *out_ti, uint32_t *out_pid)
{
    uint32_t ti = song.sel % NTRK;
    if (ui.home) {
        int show_lv = home_levels();
        if (k < 4u) {
            if (show_lv) {
                *out_ti = k;
                *out_pid = P_LEVEL;
            } else {
                *out_ti = ti;
                *out_pid = ENGINES[trk[ti].eng_req % NENGINES]->knob[k];
            }
        } else {
            uint32_t k4 = k - 4u;
            if (!show_lv) {
                *out_ti = k4;
                *out_pid = P_LEVEL;
            } else {
                *out_ti = ti;
                *out_pid = ENGINES[trk[ti].eng_req % NENGINES]->knob[k4];
            }
        }
        return;
    }
    if (ui.page >= NPAGES) {
        *out_ti = ti;
        *out_pid = 0xFFu;
        return;
    }
    if (k < 4u) {
        const page_t *pg = &PAGES[ui.page];
        *out_ti = ti;
        *out_pid = (pg->scope == SC_GLOBAL) ? 0xFFu : pg->id[k];
    } else {
        uint32_t cp = ul_lay.comp_page;
        if (cp >= NPAGES)
            cp = ul_companion_page(ui.page);
        if (cp < NPAGES && cp != ui.page && PAGES[cp].scope != SC_GLOBAL) {
            *out_ti = ti;
            *out_pid = PAGES[cp].id[k - 4u];
        } else {
            *out_ti = ti;
            *out_pid = 0xFFu;
        }
    }
}

static uint8_t ed_crv_v090_mod_delta(uint32_t kti, uint32_t pid)
{
    if (kti >= NTRK || pid >= P_COUNT)
        return 64u;
    const track_t *kt = &trk[kti];
    const param_desc_t *pd = track_desc(kt, pid);
    int32_t lfo = mulq15(kt->lfo_val, kt->lfo_fade);
    int32_t env_q15 = kt->m_env;
    int32_t delta = 0;
    uint32_t m_slots = ms_n(kt->p);
    uint32_t s_i;

    for (s_i = 0u; s_i < m_slots; s_i++) {
        uint32_t src = ms_src(kt->p, s_i);
        int32_t dst = ms_dst(kt->p, s_i);
        int32_t amt = ms_amt(kt->p, s_i);
        int32_t sv;
        if (!src || !dst || !amt)
            continue;
        sv = mod_tsrc(kt, src, lfo);
        if (dst >= MD_E1 && dst < MD_E1 + 8 && pid == P_E0 + (uint32_t)(dst - MD_E1)) {
            delta += (sv * amt) >> 15;
        } else if ((dst == MD_PAN && pid == P_PAN) || (dst == MD_DIST && pid == P_DIST) ||
                   (dst == MD_CHO && pid == P_CHOR) || (dst == MD_DLY && pid == P_DLY) ||
                   (dst == MD_REV && pid == P_REV) || (dst == MD_RATE && pid == P_LRATE) ||
                   (dst == MD_VIB && pid == P_LD_PIT)) {
            delta += (sv * amt) >> 15;
        } else if (dst == MD_CUT && pd && pd->fmt == F_CUTOFF) {
            delta += (sv * amt) >> 15;
        } else if (dst == MD_PITCH && (pid == P_DETUNE || pid == P_TRANS)) {
            delta += (sv * amt) >> 15;
        } else if (dst == MD_AMP && pid == P_LEVEL) {
            delta += ((sv - 32767) * amt) >> 16;
        } else if (dst == MD_SHP && (pid == P_E1 || pid == P_E2)) {
            delta += (sv * amt) >> 15;
        }
    }
    for (s_i = 0u; s_i < UL_SMAT_SLOTS; s_i++) {
        const ul_smod_slot_t *sl = &ul_smat[kti][s_i];
        int32_t amt, raw, sx, o;
        uint32_t spid;
        if (!sl->src || !sl->dst || (sl->flags & SM_FLG_BYPASS))
            continue;
        amt = sl->amt;
        if (!amt)
            continue;
        raw = sm_read_block_src(kt, kti, sl->src);
        sx = sm_shape_val(raw, sl->curve, sl->pol, sm_src_is_bipolar(sl->src));
        o = (sx * amt) / 100;
        spid = sm_dst_to_pid(sl->dst);
        if (spid == pid || (sl->dst == SM_DST_CUT && pd && pd->fmt == F_CUTOFF) ||
            (sl->dst == SM_DST_PITCH && (pid == P_DETUNE || pid == P_TRANS)) ||
            (sl->dst == SM_DST_SHP && (pid == P_E1 || pid == P_E2))) {
            delta += (o * 63) >> 15;
        }
    }
    if (pd && pd->fmt == F_CUTOFF) {
        if (kt->p[P_ED_FLT])
            delta += (env_q15 * kt->p[P_ED_FLT]) >> 15;
        if (kt->p[P_LD_FLT])
            delta += (lfo * kt->p[P_LD_FLT]) >> 15;
    }
    if (pid == P_DETUNE || pid == P_TRANS) {
        if (kt->p[P_ED_PIT])
            delta += (env_q15 * kt->p[P_ED_PIT]) >> 15;
        if (kt->p[P_LD_PIT])
            delta += (lfo * kt->p[P_LD_PIT]) >> 15;
    }
    if (pid == P_LEVEL && kt->p[P_LD_AMP])
        delta += (lfo * kt->p[P_LD_AMP]) >> 15;

    return (uint8_t)clamp(64 + delta, 0, 127);
}

static uint8_t ed_crv_v090_join_dir(uint32_t kti, uint32_t pid)
{
    const param_takeover_t *s;
    if (!ul_takeover_join || kti >= NTRK || pid >= P_COUNT)
        return 0u;
    s = &param_to[kti][pid];
    if (s->caught || !s->have_deck)
        return 0u;
    if (s->deck_val < trk[kti].p[pid])
        return 1u;
    if (s->deck_val > trk[kti].p[pid])
        return 2u;
    return 0u;
}

static uint32_t ed_crv_v090_qr_mask(void)
{
    uint32_t m = 0u, k;
    for (k = 0u; k < 4u; k++) {
        if (qr_slots[k].valid || (qr_persist_tab && ((qr_persist_tab[28] >> k) & 1u)))
            m |= (1u << k);
    }
    return m;
}

static int ed_crv_v090_op118(const uint8_t *a, uint32_t n)
{
    uint32_t sub = n >= 2u ? a[1] : 127u;
    uint32_t ti = song.sel % NTRK;
    uint32_t k;

    switch (sub) {
    case 0u: { /* Get V090 State (28 payload bytes after [118, 0]) */
        const track_t *t = &trk[ti];
        const ul_juno_cfg_t *jc = &ul_juno_cfg[ti];
        const vtl_trk_cfg_t *vc = &vtl_trk_cfg[ti];
        uint32_t sprd_pct = (uint32_t)clamp(((int32_t)t->p[P_SPRD] * 100 + 63) / 127, 0, 100);
        uint32_t kti[8], kpid[8];
        for (k = 0u; k < 8u; k++)
            ed_crv_v090_knob_target(k, &kti[k], &kpid[k]);

        ed_b(118u);
        ed_b(0u);
        ed_b(ti & 0x7Fu);
        ed_b(t->eng_req & 0x7Fu);
        ed_b(ul_voice_alloc_active ? 1u : 0u);
        ed_b(ul_takeover_join ? 1u : 0u);
        ed_b(sprd_pct & 0x7Fu);
        ed_b(ux.tone % 3u);
        ed_b(jc->vca_mode ? 1u : 0u);
        ed_b(jc->vcf_inv ? 1u : 0u);
        ed_b(jc->cho_mode & 3u);
        ed_b(jc->lfo_delay & 0x7Fu);
        for (k = 0u; k < 8u; k++)
            ed_b(ed_crv_v090_mod_delta(kti[k], kpid[k]));
        for (k = 0u; k < 8u; k++)
            ed_b(ed_crv_v090_join_dir(kti[k], kpid[k]));
        ed_b(vc->usr_bank <= VTL_USR_SLOTS ? vc->usr_bank : 0u);
        ed_b(vc->mod_mode < VTL_MOD_N ? vc->mod_mode : 0u);
        return 1;
    }
    case 1u: { /* Trigger MANUAL snapshot */
        param_manual_snapshot(TSEL);
        ul_ws_telem.dirty = 1u;
        ui.force = 1;
        ed_b(118u);
        ed_b(1u);
        ed_b(ti & 0x7Fu);
        ed_b(0u);
        return 1;
    }
    case 2u: { /* Quick Recall: [118, 2, act(0=save,1=load,2=query), slot(0..3)] */
        uint32_t act = n >= 3u ? a[2] : 127u;
        uint32_t slot = n >= 4u ? a[3] : 127u;
        uint32_t rc = 0u;
        if (act > 2u || slot >= 4u) {
            rc = 1u;
        } else if (act == 0u) {
            quick_recall_save(slot);
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        } else if (act == 1u) {
            rc = quick_recall_load(slot) ? 0u : 1u;
            if (!rc) {
                ul_preset_base_capture(&trk[song.sel % NTRK]);
                ul_ws_telem.dirty = 1u;
                ui.force = 1;
            }
        }
        ed_b(118u);
        ed_b(2u);
        ed_b(act & 0x7Fu);
        ed_b(slot & 0x7Fu);
        ed_b(rc);
        ed_b(ed_crv_v090_qr_mask() & 0x0Fu);
        return 1;
    }
    case 3u: { /* Set Config: [118, 3, key(0..10), val] */
        uint32_t key = n >= 3u ? a[2] : 127u;
        uint32_t val = n >= 4u ? a[3] : 127u;
        uint32_t rc = 0u;
        if (n < 4u || key > 10u) {
            rc = 1u;
        } else {
            switch (key) {
            case 0u: /* voice_alloc */
                if (val > 1u) rc = 1u;
                else {
                    ui_ul_prefs = (uint8_t)(val ? (ui_ul_prefs | 0x40u) : (ui_ul_prefs & ~0x40u));
                    ul_voice_alloc_active = val != 0u;
                }
                break;
            case 1u: /* takeover */
                if (val > 1u) rc = 1u;
                else {
                    ui_ul_prefs = (uint8_t)(val ? (ui_ul_prefs | 0x20u) : (ui_ul_prefs & ~0x20u));
                    ul_takeover_join = val != 0u;
                }
                break;
            case 2u: /* voice_spread (0..100) */
                if (val > 100u) rc = 1u;
                else trk[ti].p[P_SPRD] = (int16_t)clamp(((int32_t)val * 127 + 50) / 100, 0, 127);
                break;
            case 3u: /* lcd_tone (0..2) */
                if (val > 2u) rc = 1u;
                else {
                    favorites.factory[ENGI_DIGITAL][29] = (uint8_t)(val + 1u);
                    gfx_set_tone((uint8_t)val);
                    palette_apply();
                }
                break;
            case 4u: /* juno_vca (0/1) */
                if (val > 1u) rc = 1u;
                else ul_juno_set_vca_mode(ti, (uint8_t)val);
                break;
            case 5u: /* juno_vcf_inv (0/1) */
                if (val > 1u) rc = 1u;
                else ul_juno_set_vcf_pol(ti, (uint8_t)val);
                break;
            case 6u: /* juno_chorus (0..3) */
                if (val > 3u) rc = 1u;
                else ul_juno_set_chorus(ti, (uint8_t)val, 127u);
                break;
            case 7u: /* juno_lfo_dly (0..127) */
                if (val > 127u) rc = 1u;
                else ul_juno_set_lfo_delay(ti, (uint8_t)val);
                break;
            case 8u: /* vitalis_usr_bank (0..4) */
                if (val > VTL_USR_SLOTS) rc = 1u;
                else ul_vitalis_set_usr_bank(ti, val, vtl_trk_cfg[ti].usr_morph);
                break;
            case 9u: /* vitalis_osc_mod (0..2) */
                if (val >= VTL_MOD_N) rc = 1u;
                else ul_vitalis_set_osc_mod(ti, val, vtl_trk_cfg[ti].mod_amt ? vtl_trk_cfg[ti].mod_amt : 64u, vtl_trk_cfg[ti].ratio_q4);
                break;
            case 10u: /* vitalis_osc_mod_amt (0..127) */
                if (val > 127u) rc = 1u;
                else ul_vitalis_set_osc_mod(ti, vtl_trk_cfg[ti].mod_mode, (uint8_t)val, vtl_trk_cfg[ti].ratio_q4);
                break;
            default:
                rc = 1u;
                break;
            }
        }
        if (!rc) {
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        }
        ed_b(118u);
        ed_b(3u);
        ed_b(key & 0x7Fu);
        ed_b(val & 0x7Fu);
        ed_b(rc);
        return 1;
    }
    case 4u: { /* Vitalis Wave Lines 16-sample chunk: [118, 4, slot, frame, chunk, 16x(lo7, hi7)] */
        uint32_t slot = n >= 3u ? a[2] : 127u;
        uint32_t frame = n >= 4u ? a[3] : 127u;
        uint32_t chunk = n >= 5u ? a[4] : 127u;
        uint32_t rc = 0u;
        if (n < 5u + 32u || slot >= VTL_USR_SLOTS || frame >= VTL_USR_FRAMES || chunk >= 16u) {
            rc = 1u;
        } else {
            if (!(vtl_syx_wave_inited[slot] & (1u << frame))) {
                if (vtl_usr_slots[slot].valid) {
                    for (k = 0u; k < VITALIS_WT_N; k++)
                        vtl_syx_wave[slot][frame][k] = (int16_t)(vtl_clampf(vtl_usr_slots[slot].wave[frame][k], -1.0f, 1.0f) * 32760.0f);
                } else {
                    memset(vtl_syx_wave[slot][frame], 0, sizeof(vtl_syx_wave[slot][frame]));
                }
                vtl_syx_wave_inited[slot] |= (uint8_t)(1u << frame);
            }
            for (k = 0u; k < 16u; k++) {
                uint32_t lo7 = a[5u + 2u * k] & 0x7Fu;
                uint32_t hi7 = a[6u + 2u * k] & 0x7Fu;
                uint32_t u14 = lo7 | (hi7 << 7);
                int32_t s14 = (int32_t)u14 - 8192;
                vtl_syx_wave[slot][frame][chunk * 16u + k] = (int16_t)(s14 << 2);
            }
            ul_vitalis_set_usr_wave(slot, frame, vtl_syx_wave[slot][frame]);
            ui.force = 1;
        }
        ed_b(118u);
        ed_b(4u);
        ed_b(slot & 0x7Fu);
        ed_b(frame & 0x7Fu);
        ed_b(chunk & 0x7Fu);
        ed_b(rc);
        return 1;
    }
    case 5u: { /* Vitalis Harmonic Bars 16-bar chunk: [118, 5, slot, frame, chunk, 16x(mag7)] */
        uint32_t slot = n >= 3u ? a[2] : 127u;
        uint32_t frame = n >= 4u ? a[3] : 127u;
        uint32_t chunk = n >= 5u ? a[4] : 127u;
        uint32_t rc = 0u;
        if (n < 5u + 16u || slot >= VTL_USR_SLOTS || frame >= VTL_USR_FRAMES || chunk >= 4u) {
            rc = 1u;
        } else {
            if (!(vtl_syx_harm_inited[slot] & (1u << frame))) {
                if (vtl_usr_slots[slot].valid) {
                    for (k = 0u; k < VITALIS_HARM; k++) {
                        vtl_syx_harm_re[slot][frame][k] = (int8_t)clamp((int32_t)(vtl_usr_slots[slot].harm_re[frame][k] * 127.0f), -127, 127);
                        vtl_syx_harm_im[slot][frame][k] = (int8_t)clamp((int32_t)(vtl_usr_slots[slot].harm_im[frame][k] * 127.0f), -127, 127);
                    }
                } else {
                    memset(vtl_syx_harm_re[slot][frame], 0, sizeof(vtl_syx_harm_re[slot][frame]));
                    memset(vtl_syx_harm_im[slot][frame], 0, sizeof(vtl_syx_harm_im[slot][frame]));
                }
                vtl_syx_harm_inited[slot] |= (uint8_t)(1u << frame);
            }
            for (k = 0u; k < 16u; k++) {
                uint32_t idx = chunk * 16u + k;
                vtl_syx_harm_re[slot][frame][idx] = (int8_t)(a[5u + k] & 0x7Fu);
                vtl_syx_harm_im[slot][frame][idx] = 0;
            }
            ul_vitalis_set_usr_harm(slot, frame, vtl_syx_harm_re[slot][frame], vtl_syx_harm_im[slot][frame]);
            ui.force = 1;
        }
        ed_b(118u);
        ed_b(5u);
        ed_b(slot & 0x7Fu);
        ed_b(frame & 0x7Fu);
        ed_b(chunk & 0x7Fu);
        ed_b(rc);
        return 1;
    }
    case 6u: { /* Vitalis Audio -> WT: [118, 6, slot, mode, act] */
        uint32_t slot = n >= 3u ? a[2] : 127u;
        uint32_t mode = n >= 4u ? a[3] : 127u;
        uint32_t act = n >= 5u ? a[4] : 127u;
        uint32_t rc = 0u;
        if (n < 5u || slot >= VTL_USR_SLOTS || mode >= VTL_PCM_N || act > 1u) {
            rc = 1u;
        } else if (act == 0u) {
            const int16_t *src = 0;
            uint32_t len = 0u, s;
            for (s = 0u; s < UL_USR_SMP_SLOTS; s++) {
                if (ul_usr_meta[s].loaded && ul_usr_meta[s].len >= 16u) {
                    src = ul_usr_pcm[s];
                    len = ul_usr_meta[s].len < 16384u ? ul_usr_meta[s].len : 16384u;
                    break;
                }
            }
            if (!src && vtl_syx_pcm_len >= 16u) {
                src = vtl_syx_pcm;
                len = vtl_syx_pcm_len;
            }
            if (!src) {
                for (k = 0u; k < 2048u; k++) {
                    float ph = (float)k * (1.0f / 128.0f);
                    float fr = (float)k * (1.0f / 2047.0f);
                    float y = (1.0f - fr) * fm_sin_turns(ph) + fr * (0.65f * fm_sin_turns(ph) + 0.35f * fm_sin_turns(ph * 3.0f));
                    vtl_syx_pcm[k] = (int16_t)(y * 28000.0f);
                }
                src = vtl_syx_pcm;
                len = 2048u;
            }
            ul_vitalis_import_pcm_wt(slot, src, len, mode);
            ui.force = 1;
        } else {
            uint32_t rem = n - 5u;
            uint32_t off = 5u;
            if (rem == 0u) {
                if (vtl_syx_pcm_len < 16u) {
                    rc = 1u;
                } else {
                    ul_vitalis_import_pcm_wt(slot, vtl_syx_pcm, vtl_syx_pcm_len, mode);
                    vtl_syx_pcm_len = 0u;
                    ui.force = 1;
                }
            } else {
                if ((rem & 1u) != 0u) {
                    uint32_t flags = a[5];
                    if (flags == 0u)
                        vtl_syx_pcm_len = 0u;
                    off = 6u;
                    rem--;
                }
                uint32_t nsmp = rem >> 1;
                if (!nsmp) {
                    rc = 1u;
                } else {
                    if (vtl_syx_pcm_len + nsmp > 2048u)
                        vtl_syx_pcm_len = 0u;
                    for (k = 0u; k < nsmp; k++) {
                        uint32_t lo7 = a[off + 2u * k] & 0x7Fu;
                        uint32_t hi7 = a[off + 2u * k + 1u] & 0x7Fu;
                        int32_t s14 = (int32_t)(lo7 | (hi7 << 7)) - 8192;
                        vtl_syx_pcm[vtl_syx_pcm_len++] = (int16_t)(s14 << 2);
                    }
                    if (vtl_syx_pcm_len >= 16u) {
                        ul_vitalis_import_pcm_wt(slot, vtl_syx_pcm, vtl_syx_pcm_len, mode);
                        ui.force = 1;
                    }
                }
            }
        }
        ed_b(118u);
        ed_b(6u);
        ed_b(slot & 0x7Fu);
        ed_b(mode & 0x7Fu);
        ed_b(rc);
        return 1;
    }
    default:
        ed_b(118u);
        ed_b(sub & 0x7Fu);
        ed_b(1u);
        return 1;
    }
}

/* -------------------------------------------------------------------------
 * Wave 3A / v1.00 ED_CRV Ops 119..124
 * ------------------------------------------------------------------------- */
static int ed_crv_v100_op119(const uint8_t *a, uint32_t n)
{
    uint32_t act = n >= 2u ? a[1] : 127u;
    uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
    uint32_t rc = 0u;
    if (act == 0u) {
        if (n >= 3u && a[2] >= NTRK) rc = 1u;
        const ul_vitalis_dual_t *vd = &ul_vitalis_dual[ti];
        ed_b(119u);
        ed_b(0u);
        ed_b(ti & 0x7Fu);
        ed_b(vd->warp_b_mode & 0x0Fu);
        ed_b(vd->warp_b_amt <= 100u ? vd->warp_b_amt : 100u);
        ed_b(vd->smooth_cubic ? 1u : 0u);
        ed_b(vd->chain_order ? 1u : 0u);
        ed_b(rc);
        return 1;
    }
    if (act == 1u) {
        if (n < 7u || a[2] >= NTRK || a[3] > 15u || a[4] > 100u || a[5] > 1u || a[6] > 1u) {
            rc = 1u;
        } else {
            ul_vitalis_dual_t *vd = &ul_vitalis_dual[a[2]];
            vd->warp_b_mode  = a[3];
            vd->warp_b_amt   = a[4];
            vd->smooth_cubic = a[5];
            vd->chain_order  = a[6];
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
            ti = a[2];
        }
        ed_b(119u);
        ed_b(1u);
        ed_b(ti & 0x7Fu);
        ed_b(ul_vitalis_dual[ti].warp_b_mode & 0x0Fu);
        ed_b(ul_vitalis_dual[ti].warp_b_amt & 0x7Fu);
        ed_b(ul_vitalis_dual[ti].smooth_cubic ? 1u : 0u);
        ed_b(ul_vitalis_dual[ti].chain_order ? 1u : 0u);
        ed_b(rc);
        return 1;
    }
    ed_b(119u);
    ed_b(act & 0x7Fu);
    ed_b(1u);
    return 1;
}

static int ed_crv_v100_op120(const uint8_t *a, uint32_t n)
{
    uint32_t act = n >= 2u ? a[1] : 127u;
    uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
    uint32_t li = (n >= 4u ? a[3] : 0u) & 1u;
    uint32_t rc = 0u, i;
    ul_lfo_v100_ensure(ti, li);

    if (act == 0u) {
        const ul_lfo_v100_t *st = &ul_lfo_v100[ti][li];
        uint32_t px = (uint32_t)clamp(((int32_t)st->path_x_q15 + 32768) * 100 / 65535, 0, 100);
        uint32_t py = (uint32_t)clamp(((int32_t)st->path_y_q15 + 32768) * 100 / 65535, 0, 100);
        uint32_t ch = (uint32_t)clamp(((int32_t)st->chaos_q15 + 32768) * 100 / 65535, 0, 100);
        ed_b(120u);
        ed_b(0u);
        ed_b(ti & 0x7Fu);
        ed_b(li & 1u);
        ed_b(st->preset & 0x07u);
        ed_b(st->rate & 0x7Fu);
        ed_b(px & 0x7Fu);
        ed_b(py & 0x7Fu);
        ed_b(ch & 0x7Fu);
        for (i = 0u; i < UL_PATH2D_NODES; i++)
            ed_b(st->x[i] <= 100u ? st->x[i] : 100u);
        for (i = 0u; i < UL_PATH2D_NODES; i++)
            ed_b(st->y[i] <= 100u ? st->y[i] : 100u);
        return 1;
    }
    if (act == 1u) { /* set_node: [120, 1, trk, lfo_idx, idx(0..15), x(0..100), y(0..100)] */
        uint32_t idx = n >= 5u ? a[4] : 127u;
        if (n < 7u || a[2] >= NTRK || a[3] > 1u || idx >= UL_PATH2D_NODES || a[5] > 100u || a[6] > 100u) {
            rc = 1u;
        } else {
            ul_lfo_v100_t *st = &ul_lfo_v100[a[2]][a[3]];
            st->x[idx] = a[5];
            st->y[idx] = a[6];
            ui.force = 1;
            ti = a[2]; li = a[3];
        }
        ed_b(120u);
        ed_b(1u);
        ed_b(ti & 0x7Fu);
        ed_b(li & 1u);
        ed_b((idx < UL_PATH2D_NODES ? idx : 0u) & 0x7Fu);
        ed_b(ul_lfo_v100[ti][li].x[idx < UL_PATH2D_NODES ? idx : 0u] & 0x7Fu);
        ed_b(ul_lfo_v100[ti][li].y[idx < UL_PATH2D_NODES ? idx : 0u] & 0x7Fu);
        ed_b(rc);
        return 1;
    }
    if (act == 2u) { /* set_preset: [120, 2, trk, lfo_idx, preset(0..7)] */
        uint32_t pre = n >= 5u ? a[4] : 127u;
        if (n < 5u || a[2] >= NTRK || a[3] > 1u || pre >= UL_PATH2D_PRESETS) {
            rc = 1u;
        } else {
            ul_lfo_v100_set_preset(a[2], a[3], pre);
            ui.force = 1;
            ti = a[2]; li = a[3];
        }
        ed_b(120u);
        ed_b(2u);
        ed_b(ti & 0x7Fu);
        ed_b(li & 1u);
        ed_b(ul_lfo_v100[ti][li].preset & 0x7Fu);
        ed_b(rc);
        return 1;
    }
    if (act == 3u) { /* set_rate: [120, 3, trk, lfo_idx, rate(0..127)] */
        uint32_t rt = n >= 5u ? a[4] : 128u;
        if (n < 5u || a[2] >= NTRK || a[3] > 1u || rt > 127u) {
            rc = 1u;
        } else {
            ul_lfo_v100[a[2]][a[3]].rate = (uint8_t)rt;
            ui.force = 1;
            ti = a[2]; li = a[3];
        }
        ed_b(120u);
        ed_b(3u);
        ed_b(ti & 0x7Fu);
        ed_b(li & 1u);
        ed_b(ul_lfo_v100[ti][li].rate & 0x7Fu);
        ed_b(rc);
        return 1;
    }
    ed_b(120u);
    ed_b(act & 0x7Fu);
    ed_b(1u);
    return 1;
}

static int ed_crv_v100_op121(const uint8_t *a, uint32_t n)
{
    uint32_t act = n >= 2u ? a[1] : 127u;
    uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
    uint32_t rc = 0u, b;
    ul_draw_flt_ensure(ti);

    if (act == 0u) {
        const ul_draw_flt_t *df = &ul_draw_flt[ti];
        ed_b(121u);
        ed_b(0u);
        ed_b(ti & 0x7Fu);
        ed_b(df->on ? 1u : 0u);
        for (b = 0u; b < UL_DRAW_FLT_BANDS; b++)
            ed_b(df->gain_p50[b] <= 100u ? df->gain_p50[b] : 100u);
        for (b = 0u; b < UL_DRAW_FLT_BANDS; b++)
            ed_b(df->q[b] <= 100u ? df->q[b] : 100u);
        return 1;
    }
    if (act == 1u) { /* set_band: [121, 1, trk, band(0..15), gain_p50(0..100), q(0..100)] */
        uint32_t band = n >= 4u ? a[3] : 127u;
        if (n < 6u || a[2] >= NTRK || band >= UL_DRAW_FLT_BANDS || a[4] > 100u || a[5] > 100u) {
            rc = 1u;
        } else {
            ul_draw_flt_set_band(a[2], band, a[4], a[5]);
            ui.force = 1;
            ti = a[2];
        }
        ed_b(121u);
        ed_b(1u);
        ed_b(ti & 0x7Fu);
        ed_b((band < UL_DRAW_FLT_BANDS ? band : 0u) & 0x7Fu);
        ed_b(ul_draw_flt[ti].gain_p50[band < UL_DRAW_FLT_BANDS ? band : 0u] & 0x7Fu);
        ed_b(ul_draw_flt[ti].q[band < UL_DRAW_FLT_BANDS ? band : 0u] & 0x7Fu);
        ed_b(rc);
        return 1;
    }
    if (act == 2u) { /* set_all16 */
        if (n < 3u || a[2] >= NTRK) {
            rc = 1u;
        } else if (n >= 3u + 32u) {
            ti = a[2];
            for (b = 0u; b < UL_DRAW_FLT_BANDS; b++) {
                if (a[3u + b] > 100u || a[19u + b] > 100u) { rc = 1u; break; }
            }
            if (!rc) {
                for (b = 0u; b < UL_DRAW_FLT_BANDS; b++)
                    ul_draw_flt_set_band(ti, b, a[3u + b], a[19u + b]);
                ui.force = 1;
            }
        } else if (n >= 3u + 16u) {
            ti = a[2];
            for (b = 0u; b < UL_DRAW_FLT_BANDS; b++) {
                if (a[3u + b] > 100u) { rc = 1u; break; }
            }
            if (!rc) {
                for (b = 0u; b < UL_DRAW_FLT_BANDS; b++)
                    ul_draw_flt_set_band(ti, b, a[3u + b], ul_draw_flt[ti].q[b]);
                ui.force = 1;
            }
        } else if (n >= 6u && a[4] <= 100u && a[5] <= 100u) {
            ti = a[2];
            for (b = 0u; b < UL_DRAW_FLT_BANDS; b++)
                ul_draw_flt_set_band(ti, b, a[4], a[5]);
            ui.force = 1;
        } else {
            rc = 1u;
        }
        ed_b(121u);
        ed_b(2u);
        ed_b(ti & 0x7Fu);
        ed_b(ul_draw_flt[ti].on ? 1u : 0u);
        ed_b(rc);
        return 1;
    }
    if (act == 3u) { /* toggle_on: [121, 3, trk, on(0/1 or omit/2=toggle)] */
        if (n < 3u || a[2] >= NTRK) {
            rc = 1u;
        } else {
            ti = a[2];
            ul_draw_flt_ensure(ti);
            if (n >= 4u && a[3] <= 1u)
                ul_draw_flt[ti].on = a[3];
            else
                ul_draw_flt[ti].on ^= 1u;
            ui.force = 1;
        }
        ed_b(121u);
        ed_b(3u);
        ed_b(ti & 0x7Fu);
        ed_b(ul_draw_flt[ti].on ? 1u : 0u);
        ed_b(rc);
        return 1;
    }
    ed_b(121u);
    ed_b(act & 0x7Fu);
    ed_b(1u);
    return 1;
}

static void ed_crv_sync_ins_v100(uint32_t ti)
{
    const ul_ins_v100_t *ic = &ul_ins_v100[ti];
    track_t *t = &trk[ti];
    int16_t mbs_a = (int16_t)(ic->splt_mode == 0u ? 0 : (ic->splt_mode == 1u ? 64 : 106));
    int16_t mbs_b = (int16_t)ic->splt_freq;
    int16_t mbs_c = (int16_t)(ic->lo_byp ? 127 : 0);
    int16_t cnv_a = (int16_t)(ic->convl_ir * 16u + 8u);
    int16_t cnv_b = (int16_t)((ic->convl_damp * 127u + 50u) / 100u);
    int16_t nn_a  = (int16_t)(ic->nn_model == 0u ? 0 : (ic->nn_model == 1u ? 64 : 106));
    int16_t nn_b  = (int16_t)((ic->nn_drive * 127u + 50u) / 100u);
    int16_t nn_c  = (int16_t)((ic->nn_bias * 127u + 50u) / 100u);

    if (t->p[P_ITYPE] == IT_MBSPLT) { t->p[P_IA] = mbs_a; t->p[P_IB] = mbs_b; t->p[P_IC] = mbs_c; }
    else if (t->p[P_ITYPE] == IT_CONVL) { t->p[P_IA] = cnv_a; t->p[P_IB] = cnv_b; }
    else if (t->p[P_ITYPE] == IT_NNTUBE) { t->p[P_IA] = nn_a; t->p[P_IB] = nn_b; t->p[P_IC] = nn_c; }

    for (uint32_t s = 0u; s < 2u; s++) {
        ul_ins2_cfg_t *cx = s ? &ul_ins3[ti] : &ul_ext.ins2[ti];
        if (cx->type == IT_MBSPLT) { cx->a = (uint8_t)mbs_a; cx->b = (uint8_t)mbs_b; cx->c = (uint8_t)mbs_c; }
        else if (cx->type == IT_CONVL) { cx->a = (uint8_t)cnv_a; cx->b = (uint8_t)cnv_b; }
        else if (cx->type == IT_NNTUBE) { cx->a = (uint8_t)nn_a; cx->b = (uint8_t)nn_b; cx->c = (uint8_t)nn_c; }
    }
}

static int ed_crv_v100_op122(const uint8_t *a, uint32_t n)
{
    uint32_t act = n >= 2u ? a[1] : 127u;
    uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
    uint32_t rc = 0u;
    ul_ins_v100_ensure(ti);

    if (act == 0u) {
        const ul_ins_v100_t *ic = &ul_ins_v100[ti];
        ed_b(122u);
        ed_b(0u);
        ed_b(ti & 0x7Fu);
        ed_b(ic->splt_mode & 0x7Fu);
        ed_b(ic->splt_freq & 0x7Fu);
        ed_b(ic->lo_byp ? 1u : 0u);
        ed_b(ic->convl_ir & 0x7Fu);
        ed_b(ic->convl_damp & 0x7Fu);
        ed_b(ic->nn_model & 0x7Fu);
        ed_b(ic->nn_drive & 0x7Fu);
        ed_b(ic->nn_bias & 0x7Fu);
        return 1;
    }
    if (act == 1u) {
        if (n < 11u || a[2] >= NTRK || a[3] > 2u || a[4] > 127u || a[5] > 1u ||
            a[6] > 7u || a[7] > 100u || a[8] >= UL_NN_MODEL_N || a[9] > 100u || a[10] > 100u) {
            rc = 1u;
        } else {
            ul_ins_v100_t *ic = &ul_ins_v100[a[2]];
            ic->splt_mode  = a[3];
            ic->splt_freq  = a[4];
            ic->lo_byp     = a[5];
            ic->convl_ir   = a[6];
            ic->convl_damp = a[7];
            ic->nn_model   = a[8];
            ic->nn_drive   = a[9];
            ic->nn_bias    = a[10];
            ti = a[2];
            ed_crv_sync_ins_v100(ti);
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        }
        {
            const ul_ins_v100_t *ic = &ul_ins_v100[ti];
            ed_b(122u);
            ed_b(1u);
            ed_b(ti & 0x7Fu);
            ed_b(ic->splt_mode & 0x7Fu);
            ed_b(ic->splt_freq & 0x7Fu);
            ed_b(ic->lo_byp ? 1u : 0u);
            ed_b(ic->convl_ir & 0x7Fu);
            ed_b(ic->convl_damp & 0x7Fu);
            ed_b(ic->nn_model & 0x7Fu);
            ed_b(ic->nn_drive & 0x7Fu);
            ed_b(ic->nn_bias & 0x7Fu);
            ed_b(rc);
        }
        return 1;
    }
    if (act == 2u) {
        uint32_t style_id = n >= 4u ? (a[3] & 0x7Fu) : 0u;
        if (n < 11u || a[2] >= NTRK || a[4] >= UL_NN_MODEL_N || a[5] > 100u || a[6] > 100u) {
            rc = 1u;
        } else {
            ul_ins_v100_t *ic = &ul_ins_v100[a[2]];
            float tilt    = ((float)(a[7]  & 0x7Fu) - 64.0f) * (1.0f / 63.0f);
            float formant = ((float)(a[8]  & 0x7Fu) - 64.0f) * (1.0f / 63.0f);
            float bright  = ((float)(a[9]  & 0x7Fu) - 64.0f) * (1.0f / 63.0f);
            float warm    = ((float)(a[10] & 0x7Fu) - 64.0f) * (1.0f / 63.0f);
            float l[8];
            float latent4[4];
            uint32_t k;
            for (k = 0u; k < 8u; k++) {
                uint32_t raw = (n > 11u + k) ? (a[11u + k] & 0x7Fu) : 64u;
                l[k] = ((float)raw - 64.0f) * (1.0f / 63.0f);
            }
            latent4[0] = 0.50f * tilt    + 0.30f * l[0] + 0.20f * l[4];
            latent4[1] = 0.50f * formant + 0.30f * l[1] + 0.20f * l[5];
            latent4[2] = 0.50f * bright  + 0.30f * l[2] + 0.20f * l[6];
            latent4[3] = 0.50f * warm    + 0.30f * l[3] + 0.20f * l[7];
            for (k = 0u; k < 4u; k++) {
                if (latent4[k] < -1.0f) latent4[k] = -1.0f;
                else if (latent4[k] > 1.0f) latent4[k] = 1.0f;
            }
            ti = a[2];
            ic->nn_model = a[4];
            ic->nn_drive = a[5];
            ic->nn_bias  = a[6];
            ed_crv_sync_ins_v100(ti);
            ul_v220_set_hexagon_latent(ti, latent4, 1u);
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        }
        {
            const ul_ins_v100_t *ic = &ul_ins_v100[ti];
            ed_b(122u);
            ed_b(2u);
            ed_b(ti & 0x7Fu);
            ed_b(style_id & 0x7Fu);
            ed_b(ic->nn_model & 0x7Fu);
            ed_b(ic->nn_drive & 0x7Fu);
            ed_b(ic->nn_bias & 0x7Fu);
            ed_b(rc);
        }
        return 1;
    }
    ed_b(122u);
    ed_b(act & 0x7Fu);
    ed_b(1u);
    return 1;
}

static void ed_crv_apply_clip_pat(uint32_t ti, uint32_t col)
{
    uint32_t pat = ul_scene_mat.clip_pat[ti][col];
    if (pat >= 1u && pat <= NPATTERNS)
        load_pat16(&trk[ti], PATTERNS[pat - 1u].note, PATTERNS[pat - 1u].flags);
}

static int ed_crv_v100_op123(const uint8_t *a, uint32_t n)
{
    uint32_t act = n >= 2u ? a[1] : 127u;
    uint32_t rc = 0u, t, c;
    ul_scene_mat_ensure();

    switch (act) {
    case 0u: /* get */
        ed_b(123u);
        ed_b(0u);
        ed_b(ul_scene_mat.active_scene & 0x7Fu);
        ed_b(ul_scene_mat.quant & 0x7Fu);
        for (t = 0u; t < NTRK; t++)
            ed_b(ul_scene_mat.playing_col[t] & 0x7Fu);
        for (t = 0u; t < NTRK; t++)
            ed_b(ul_scene_mat.queued_col[t] & 0x7Fu);
        for (t = 0u; t < NTRK; t++)
            for (c = 0u; c < UL_SMAT4_SCENES; c++)
                ed_b(ul_scene_mat.clip_pat[t][c] & 0x7Fu);
        return 1;
    case 1u: { /* launch_scene: [123, 1, scene(0..3)] */
        uint32_t sc = n >= 3u ? a[2] : 127u;
        rc = ul_scene_mat_launch_scene(sc);
        if (!rc && ul_scene_mat.quant == 0u) {
            for (t = 0u; t < NTRK; t++)
                ed_crv_apply_clip_pat(t, sc);
            ui.force = 1;
        }
        ed_b(123u);
        ed_b(1u);
        ed_b((sc < UL_SMAT4_SCENES ? sc : 0u) & 0x7Fu);
        ed_b(ul_scene_mat.quant & 0x7Fu);
        ed_b(rc);
        return 1;
    }
    case 2u: { /* launch_clip: [123, 2, trk(0..3), col(0..3)] */
        uint32_t ti = n >= 3u ? a[2] : 127u;
        uint32_t col = n >= 4u ? a[3] : 127u;
        rc = (n < 4u) ? 1u : ul_scene_mat_launch_clip(ti, col);
        if (!rc && ul_scene_mat.quant == 0u) {
            ed_crv_apply_clip_pat(ti, col);
            ui.force = 1;
        }
        ed_b(123u);
        ed_b(2u);
        ed_b((ti < NTRK ? ti : 0u) & 0x7Fu);
        ed_b((col < UL_SMAT4_SCENES ? col : 0u) & 0x7Fu);
        ed_b(rc);
        return 1;
    }
    case 3u: { /* set_quant: [123, 3, trk_or_scene, col_or_val] or [123, 3, val] */
        uint32_t qv = (n >= 4u) ? a[3] : (n >= 3u ? a[2] : 127u);
        if (qv > 4u) rc = 1u;
        else {
            ul_scene_mat.quant = (uint8_t)qv;
            ui.force = 1;
        }
        ed_b(123u);
        ed_b(3u);
        ed_b(ul_scene_mat.quant & 0x7Fu);
        ed_b(rc);
        return 1;
    }
    case 4u: { /* stop_trk: [123, 4, trk(0..3)] */
        uint32_t ti = n >= 3u ? a[2] : 127u;
        rc = ul_scene_mat_stop_trk(ti);
        if (!rc) ui.force = 1;
        ed_b(123u);
        ed_b(4u);
        ed_b((ti < NTRK ? ti : 0u) & 0x7Fu);
        ed_b(rc);
        return 1;
    }
    case 5u: { /* assign_pat: [123, 5, trk(0..3), col(0..3), pat_slot(0..127)] */
        uint32_t ti = n >= 3u ? a[2] : 127u;
        uint32_t col = n >= 4u ? a[3] : 127u;
        uint32_t pat = n >= 5u ? a[4] : 128u;
        if (n < 5u || ti >= NTRK || col >= UL_SMAT4_SCENES || pat > 127u) {
            rc = 1u;
        } else {
            ul_scene_mat.clip_pat[ti][col] = (uint8_t)pat;
            ui.force = 1;
        }
        ed_b(123u);
        ed_b(5u);
        ed_b((ti < NTRK ? ti : 0u) & 0x7Fu);
        ed_b((col < UL_SMAT4_SCENES ? col : 0u) & 0x7Fu);
        ed_b((pat <= 127u ? pat : 0u) & 0x7Fu);
        ed_b(rc);
        return 1;
    }
    case 6u: { /* v5.26 capture scene morph snapshot: [123, 6, slot(0..3)] */
        uint32_t slot = (n >= 3u ? a[2] : 0u) % UL_SM_SLOTS;
        ul_scene_morph_capture(slot);
        ed_b(123u); ed_b(6u); ed_b(slot & 0x7Fu); ed_b(ul_scene_morph_valid_mask() & 0x7Fu);
        return 1;
    }
    case 7u: { /* v5.26 set scene morph: [123, 7, slotA(0..3), slotB(0..3), pos_0_127, enabled(0/1)] */
        uint32_t sa = (n >= 3u ? a[2] : 0u) % UL_SM_SLOTS;
        uint32_t sb = (n >= 4u ? a[3] : 1u) % UL_SM_SLOTS;
        uint32_t p7 = n >= 5u ? (a[4] & 127u) : 0u;
        uint8_t en  = (n >= 6u && a[5] != 0u) ? 1u : 0u;
        ul_scene_morph_set(sa, sb, (float)p7 * (1.0f / 127.0f), en);
        ed_b(123u); ed_b(7u); ed_b(sa & 0x7Fu); ed_b(sb & 0x7Fu); ed_b(p7 & 0x7Fu); ed_b(en);
        return 1;
    }
    case 8u: { /* v5.26 query scene morph state */
        uint32_t p7 = (uint32_t)(ul_scene_morph.target_pos * 127.0f + 0.5f);
        if (p7 > 127u) p7 = 127u;
        ed_b(123u); ed_b(8u);
        ed_b(ul_scene_morph_valid_mask() & 0x7Fu);
        ed_b(ul_scene_morph.slot_a & 0x7Fu);
        ed_b(ul_scene_morph.slot_b & 0x7Fu);
        ed_b(p7 & 0x7Fu);
        ed_b(ul_scene_morph.active ? 1u : 0u);
        return 1;
    }
    case 9u: { /* v5.26 bake current A<->B morph into all tracks */
        ul_scene_morph_bake();
        ui.force = 1;
        ed_b(123u); ed_b(9u); ed_b(0u);
        return 1;
    }
    case 10u: { /* v5.26 bind XYZ X -> SM_DST_SCENE_MORPH: [123, 10, trk, amt_0_127] */
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        int32_t amt = (n >= 4u) ? (int32_t)(a[3] & 127u) : 100;
        if (amt > 100) amt = 100;
        ul_xyz_cfg[ti].x_dst = SM_DST_SCENE_MORPH;
        ul_xyz_cfg[ti].x_amt = (int8_t)amt;
        ul_smat_refresh_flags(ti);
        ed_b(123u); ed_b(10u); ed_b(ti & 0x7Fu); ed_b((uint8_t)amt);
        return 1;
    }
    default:
        ed_b(123u);
        ed_b(act & 0x7Fu);
        ed_b(1u);
        return 1;
    }
}

static int ed_crv_v100_op124(const uint8_t *a, uint32_t n)
{
    uint32_t act = n >= 2u ? a[1] : 127u;
    uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
    uint32_t rc = 0u, k;
    ul_user_dsp_ensure(ti);

    switch (act) {
    case 0u: { /* get */
        const ul_user_dsp_cfg_t *uc = &ul_user_dsp_cfg[ti];
        ed_b(124u);
        ed_b(0u);
        ed_b(ti & 0x7Fu);
        ed_b(uc->bypass ? 1u : 0u);
        ed_b(uc->prog_hash & 0x7Fu);
        ed_b((uc->prog_hash >> 7) & 0x7Fu);
        for (k = 0u; k < 8u; k++)
            ed_b(uc->synth_p[k] & 0x7Fu);
        for (k = 0u; k < 8u; k++)
            ed_b(uc->ins_p[k] & 0x7Fu);
        return 1;
    }
    case 1u: { /* set_param: [124, 1, trk, param_idx(0..7), val(0..127), mode(0=SYNTH,1=INSERT)] */
        uint32_t pidx = n >= 4u ? a[3] : 127u;
        uint32_t val  = n >= 5u ? a[4] : 128u;
        uint32_t mode = n >= 6u ? a[5] : 0u;
        if (n < 6u || a[2] >= NTRK || pidx >= 8u || val > 127u || mode > 1u) {
            rc = 1u;
        } else {
            ti = a[2];
            if (mode == 0u) {
                ul_user_dsp_cfg[ti].synth_p[pidx] = (uint8_t)val;
                if (trk[ti].eng_req % NENGINES == ENGI_USERDSP)
                    trk[ti].p[P_E0 + pidx] = (int16_t)val;
            } else {
                ul_user_dsp_cfg[ti].ins_p[pidx] = (uint8_t)val;
                if (pidx < 3u && trk[ti].p[P_ITYPE] == IT_USER)
                    trk[ti].p[P_IA + pidx] = (int16_t)val;
            }
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        }
        ed_b(124u);
        ed_b(1u);
        ed_b(ti & 0x7Fu);
        ed_b((pidx < 8u ? pidx : 0u) & 0x7Fu);
        ed_b((val <= 127u ? val : 0u) & 0x7Fu);
        ed_b(mode & 1u);
        ed_b(rc);
        return 1;
    }
    case 2u: { /* set_bypass: [124, 2, trk, bypass_or_idx, val] */
        uint32_t byp = (n >= 5u) ? (a[4] ? 1u : 0u) : ((n >= 4u && a[3]) ? 1u : 0u);
        if (n < 4u || a[2] >= NTRK) {
            rc = 1u;
        } else {
            ti = a[2];
            ul_user_dsp_cfg[ti].bypass = (uint8_t)byp;
            ui.force = 1;
        }
        ed_b(124u);
        ed_b(2u);
        ed_b(ti & 0x7Fu);
        ed_b(ul_user_dsp_cfg[ti].bypass ? 1u : 0u);
        ed_b(rc);
        return 1;
    }
    case 3u: { /* set_hash: [124, 3, trk, lo7, hi7] */
        uint32_t lo7 = n >= 4u ? (a[3] & 0x7Fu) : 0u;
        uint32_t hi7 = n >= 5u ? (a[4] & 0x7Fu) : 0u;
        if (n < 4u || a[2] >= NTRK) {
            rc = 1u;
        } else {
            ti = a[2];
            ul_user_dsp_cfg[ti].prog_hash = (uint16_t)(lo7 | (hi7 << 7));
            ui.force = 1;
        }
        ed_b(124u);
        ed_b(3u);
        ed_b(ti & 0x7Fu);
        ed_b(ul_user_dsp_cfg[ti].prog_hash & 0x7Fu);
        ed_b((ul_user_dsp_cfg[ti].prog_hash >> 7) & 0x7Fu);
        ed_b(rc);
        return 1;
    }
    case 4u: { /* set_param_cc: [124, 4, trk, param_idx(0..7), cc(0..127 or 127=off)] */
        uint32_t pidx = n >= 4u ? a[3] : 127u;
        uint32_t cc   = n >= 5u ? a[4] : 127u;
        if (n < 5u || a[2] >= NTRK || pidx >= 8u) {
            rc = 1u;
        } else {
            ti = a[2];
#if defined(FL_USERDSP_WASM) && FL_USERDSP_WASM
            fl_userdsp_wasm_set_param_cc(ti, (int)pidx, cc <= 126u ? (int)cc : -1);
#else
            (void)cc;
#endif
        }
        ed_b(124u); ed_b(4u); ed_b(ti & 0x7Fu); ed_b(pidx & 7u); ed_b(cc & 0x7Fu); ed_b(rc);
        return 1;
    }
    case 5u: { /* set_midi_cfg: [124, 5, trk, ch_mode(0..18), poly(1..32), mpe_bend(2..48)] */
        uint32_t ch = n >= 4u ? a[3] : 0u;
        uint32_t pv = n >= 5u ? a[4] : 8u;
        uint32_t br = n >= 6u ? a[5] : 48u;
        if (n < 4u || a[2] >= NTRK) {
            rc = 1u;
        } else {
            ti = a[2];
#if defined(FL_USERDSP_WASM) && FL_USERDSP_WASM
            fl_userdsp_wasm_set_channel_filter(ti, (int)(ch <= 18u ? ch : 0u));
            fl_userdsp_wasm_set_poly_voices(ti, (int)(pv >= 1u && pv <= 32u ? pv : 8u));
            fl_userdsp_wasm_set_mpe_bend_range(ti, (int)(br >= 2u && br <= 48u ? br : 48u));
#else
            (void)ch; (void)pv; (void)br;
#endif
        }
        ed_b(124u); ed_b(5u); ed_b(ti & 0x7Fu); ed_b(ch & 0x7Fu); ed_b(pv & 0x7Fu); ed_b(br & 0x7Fu); ed_b(rc);
        return 1;
    }
    default:
        ed_b(124u);
        ed_b(act & 0x7Fu);
        ed_b(1u);
        return 1;
    }
}

/* ED_CRV op 125: Bidirectional Standard MIDI File (.mid) Bridge (v1.14) + 16-Ch GM Backing Bus (Lote 1D)
 *   sub 0 (import): [125, 0, src(0=rx_buf,1=fs1,2=reset_rx), strat(0..3), assign_eng(0/1), qdiv(0..3), split_long(0/1), target_trk(0..3|127), clear_unused(0/1)]
 *     -> [125, 0, rc(0=ok,1=err,2=busy), eff_trks, bpm_lo7, bpm_hi7, max_steps_lo7, max_steps_hi7, chain_sec, trunc, n0..n3, role0..role3]
 *   sub 1 (export): [125, 1, scope(0=pat,1=song), format(0=type0,1=type1), write_fs1(0/1)]
 *     -> [125, 1, ok(1/0), totalBytesHi7, totalBytesMid7, totalBytesLo7, tracks, barsLo7, barsHi7, stepsLo7, stepsHi7, crc0..crc4]
 *   sub 2 (chunk):
 *     dir=0 (read tx):  [125, 2, 0, offHi7, offMid7, offLo7, reqLenLo7, reqLenHi7]
 *       -> [125, 2, 0, rc, offHi7, offMid7, offLo7, actualLo7, actualHi7, pack7...]
 *     dir=1 (write rx): [125, 2, 1, seqLo7, seqHi7, rawLenLo7, rawLenHi7, pack7...]
 *       -> [125, 2, 1, rc, seqLo7, seqHi7, rxLenHi7, rxLenMid7, rxLenLo7]
 *   sub 3 (gm_bus): [125, 3, act(0=query,1=set_bus,2=set_ch,3=set_mute_solo,4=all_notes_off), ...]
 *     -> [125, 3, rc, bus_en, master_vol, active_voices, mute(3x7b), solo(3x7b), mode[16], prog[16], vol[16], pan_p64[16]] */
static int ed_crv_v114_op125(const uint8_t *a, uint32_t n)
{
    uint32_t sub = n >= 2u ? a[1] : 127u;
    uint32_t k;

    if (sub == 0u) {
        uint32_t src_mode = n >= 3u ? a[2] : 0u;
        uint32_t rc = 0u, max_st = 0u;
        ul_smf_import_opts_t mopts;
        ul_smf_info_t minfo;
        memset(&minfo, 0, sizeof minfo);
        ul_smf_import_defaults(&mopts);
        if (n >= 4u && a[3] <= 3u) mopts.strat = a[3];
        if (n >= 5u) mopts.assign_engines = a[4] ? 1u : 0u;
        if (n >= 6u && a[5] <= 3u) mopts.quant_div = a[5];
        if (n >= 7u) mopts.split_long = a[6] ? 1u : 0u;
        if (n >= 8u) mopts.target_trk = a[7] < NTRK ? a[7] : 0xFFu;
        if (n >= 9u) mopts.clear_unused = a[8] ? 1u : 0u;

        autosave_hold();
        if (src_mode == 2u) {
            ul_smf_rx_len = 0u;
            ul_smf_rx_seq = 0u;
        } else {
            const uint8_t *src_ptr = (src_mode == 1u) ? fs1.buf : ul_smf_rx_buf;
            uint32_t src_len = (src_mode == 1u) ? fs1.job_off : ul_smf_rx_len;
            int ir = ul_smf_import(src_ptr, src_len, &mopts, &minfo);
            if (ir == -2) {
                rc = 2u;
            } else if (ir != 0) {
                rc = 1u;
            } else {
                char msg[24];
                snprintf(msg, sizeof msg, "MIDI %uT %uBPM", (unsigned)minfo.eff_tracks, (unsigned)minfo.bpm);
                ui_message(msg);
                ul_ws_telem.dirty = 1u;
                for (k = 0u; k < NTRK; k++)
                    if (minfo.imported_steps[k] > max_st) max_st = minfo.imported_steps[k];
            }
        }
        ed_b(125u);
        ed_b(0u);
        ed_b(rc & 0x7Fu);
        ed_b(minfo.eff_tracks & 0x7Fu);
        ed_b(minfo.bpm & 0x7Fu);
        ed_b((minfo.bpm >> 7) & 0x7Fu);
        ed_b(max_st & 0x7Fu);
        ed_b((max_st >> 7) & 0x7Fu);
        ed_b(minfo.chain_sections & 0x7Fu);
        ed_b(minfo.truncated & 1u);
        for (k = 0u; k < 4u; k++)
            ed_b(minfo.imported_notes[k] > 127u ? 127u : minfo.imported_notes[k]);
        for (k = 0u; k < 4u; k++)
            ed_b(minfo.trk_role[k] & 0x7Fu);
#if NTRK > 4u
        for (k = 4u; k < 8u; k++)
            ed_b((k < NTRK && minfo.imported_notes[k] <= 127u) ? minfo.imported_notes[k] : (k < NTRK ? 127u : 0u));
        for (k = 4u; k < 8u; k++)
            ed_b(k < NTRK ? (minfo.trk_role[k] & 0x7Fu) : 0u);
#endif
        return 1;
    }

    if (sub == 1u) {
        ul_smf_export_opts_t eopts;
        ul_smf_export_info_t einfo;
        uint32_t write_fs1 = (n >= 5u && a[4]) ? 1u : 0u;
        uint32_t bytes, ok;
        memset(&einfo, 0, sizeof einfo);
        ul_smf_export_defaults(&eopts);
        if (n >= 3u) eopts.scope = a[2] ? 1u : 0u;
        if (n >= 4u) eopts.format = a[3] ? 1u : 0u;

        autosave_hold();
        bytes = ul_smf_export(ul_smf_tx_buf, UL_SMF_SYX_CAP, &eopts, &einfo);
        ok = bytes > 0u ? 1u : 0u;
        if (ok) {
            ul_smf_tx_len    = bytes;
            ul_smf_tx_crc    = einfo.crc32;
            ul_smf_tx_tracks = einfo.mtrk_count;
            ul_smf_tx_steps  = einfo.total_steps;
            ul_smf_tx_bars   = einfo.bars;
            if (write_fs1 && fs1.available && !fs1_busy() && !transport_busy())
                (void)fs1_start_write(FS1_KIND_MIDI, "_export.mid", ul_smf_tx_buf, bytes, fs1_on_write_done);
        } else {
            ul_smf_tx_len = 0u;
            ul_smf_tx_crc = 0u;
        }
        ed_b(125u);
        ed_b(1u);
        ed_b(ok);
        ed_b((bytes >> 14) & 0x7Fu);
        ed_b((bytes >> 7) & 0x7Fu);
        ed_b(bytes & 0x7Fu);
        ed_b(einfo.mtrk_count & 0x7Fu);
        ed_b(einfo.bars & 0x7Fu);
        ed_b((einfo.bars >> 7) & 0x7Fu);
        ed_b(einfo.total_steps & 0x7Fu);
        ed_b((einfo.total_steps >> 7) & 0x7Fu);
        for (k = 0u; k < 5u; k++)
            ed_b((einfo.crc32 >> (k * 7u)) & 0x7Fu);
        return 1;
    }

    if (sub == 2u) {
        uint32_t dir = n >= 3u ? a[2] : 127u;
        autosave_hold();
        if (dir == 0u) {
            uint32_t off = n >= 6u ? (((uint32_t)(a[3] & 0x7Fu) << 14) | ((uint32_t)(a[4] & 0x7Fu) << 7) | (uint32_t)(a[5] & 0x7Fu)) : 0u;
            uint32_t req = n >= 8u ? ((uint32_t)(a[6] & 0x7Fu) | ((uint32_t)(a[7] & 0x7Fu) << 7)) : 128u;
            uint32_t actual = 0u, rc = 0u, pos = 0u;
            if (req == 0u || req > 256u || off > ul_smf_tx_len) {
                rc = 1u;
            } else {
                actual = ul_smf_tx_len - off;
                if (actual > req) actual = req;
            }
            ed_b(125u);
            ed_b(2u);
            ed_b(0u);
            ed_b(rc);
            ed_b((off >> 14) & 0x7Fu);
            ed_b((off >> 7) & 0x7Fu);
            ed_b(off & 0x7Fu);
            ed_b(actual & 0x7Fu);
            ed_b((actual >> 7) & 0x7Fu);
            while (pos < actual) {
                uint32_t grp = (actual - pos) > 7u ? 7u : (actual - pos);
                uint32_t mask = 0u, j;
                for (j = 0u; j < grp; j++)
                    mask |= (uint32_t)(ul_smf_tx_buf[off + pos + j] >> 7) << j;
                ed_b(mask);
                for (j = 0u; j < grp; j++)
                    ed_b(ul_smf_tx_buf[off + pos + j] & 0x7Fu);
                pos += grp;
            }
            return 1;
        }
        if (dir == 1u) {
            uint32_t seq = n >= 5u ? ((uint32_t)(a[3] & 0x7Fu) | ((uint32_t)(a[4] & 0x7Fu) << 7)) : 0u;
            uint32_t rlen = n >= 7u ? ((uint32_t)(a[5] & 0x7Fu) | ((uint32_t)(a[6] & 0x7Fu) << 7)) : 0u;
            uint8_t tmp[256];
            uint32_t rc = 0u;
            if (n < 7u || rlen == 0u || rlen > 256u) {
                rc = 1u;
            } else {
                if (seq == 0u) {
                    ul_smf_rx_len = 0u;
                    ul_smf_rx_seq = 0u;
                }
                if (seq != ul_smf_rx_seq || ul_smf_rx_len + rlen > UL_SMF_SYX_CAP) {
                    rc = 1u;
                } else if (ed_unpack7(a + 7u, n - 7u, tmp, rlen) != rlen) {
                    rc = 1u;
                } else {
                    memcpy(ul_smf_rx_buf + ul_smf_rx_len, tmp, rlen);
                    ul_smf_rx_len += rlen;
                    ul_smf_rx_seq++;
                }
            }
            ed_b(125u);
            ed_b(2u);
            ed_b(1u);
            ed_b(rc);
            ed_b(seq & 0x7Fu);
            ed_b((seq >> 7) & 0x7Fu);
            ed_b((ul_smf_rx_len >> 14) & 0x7Fu);
            ed_b((ul_smf_rx_len >> 7) & 0x7Fu);
            ed_b(ul_smf_rx_len & 0x7Fu);
            return 1;
        }
    }

    if (sub == 3u) {
        uint32_t act = n >= 3u ? a[2] : 0u;
        uint32_t rc = 0u;
        ul_gm_bus_ensure_init();
        autosave_hold();

        if (act == 0u) {
            /* Query only */
        } else if (act == 1u) {
            if (n < 4u) {
                rc = 1u;
            } else {
                ul_gm_bus.bus_enabled = a[3] ? 1u : 0u;
                if (n >= 5u)
                    ul_gm_bus.master_vol = (uint8_t)clamp(a[4], 0, 127);
                if (!ul_gm_bus.bus_enabled)
                    ul_gm_bus_all_notes_off();
            }
        } else if (act == 2u) {
            if (n < 5u || a[3] >= UL_GM_CH || a[4] > UL_GM_MODE_MAX) {
                rc = 1u;
            } else {
                uint8_t ch = a[3];
                uint8_t mode = a[4];
                ul_gm_bus.ch_mode[ch] = mode;
                if (n >= 6u) ul_gm_bus.ch_prog[ch] = (uint8_t)(a[5] & 0x7Fu);
                if (n >= 7u) ul_gm_bus.ch_vol[ch]  = (uint8_t)clamp(a[6], 0, 127);
                if (n >= 8u) ul_gm_bus.ch_pan[ch]  = (int8_t)clamp((int32_t)a[7] - 64, -64, 63);
                if (mode == UL_GM_MODE_BUS) {
                    (void)ul_gm_bank_ensure_fallback_prog(ul_gm_bus.ch_prog[ch], (uint8_t)(ch == 9u));
                } else {
                    for (k = 0u; k < UL_GM_VOICES; k++) {
                        if (ul_gm_bus.voices[k].stage != UL_GM_ST_OFF && ul_gm_bus.voices[k].ch == ch) {
                            ul_gm_bus.voices[k].gate  = 0u;
                            ul_gm_bus.voices[k].stage = UL_GM_ST_REL;
                        }
                    }
                }
            }
        } else if (act == 3u) {
            if (n < 9u) {
                rc = 1u;
            } else {
                ul_gm_bus.mute_mask = (uint16_t)((uint32_t)(a[3] & 0x7Fu) |
                                                 ((uint32_t)(a[4] & 0x7Fu) << 7) |
                                                 ((uint32_t)(a[5] & 0x03u) << 14));
                ul_gm_bus.solo_mask = (uint16_t)((uint32_t)(a[6] & 0x7Fu) |
                                                 ((uint32_t)(a[7] & 0x7Fu) << 7) |
                                                 ((uint32_t)(a[8] & 0x03u) << 14));
                for (k = 0u; k < UL_GM_VOICES; k++) {
                    if (ul_gm_bus.voices[k].stage != UL_GM_ST_OFF &&
                        !ul_gm_bus_ch_audible(ul_gm_bus.voices[k].ch)) {
                        ul_gm_bus.voices[k].gate  = 0u;
                        ul_gm_bus.voices[k].stage = UL_GM_ST_REL;
                    }
                }
            }
        } else if (act == 4u) {
            ul_gm_bus_all_notes_off();
        } else {
            rc = 1u;
        }

        ed_b(125u);
        ed_b(3u);
        ed_b(rc & 0x7Fu);
        ed_b(ul_gm_bus.bus_enabled ? 1u : 0u);
        ed_b(ul_gm_bus.master_vol & 0x7Fu);
        ed_b(ul_gm_bus_active_voices() & 0x7Fu);
        ed_b(ul_gm_bus.mute_mask & 0x7Fu);
        ed_b((ul_gm_bus.mute_mask >> 7) & 0x7Fu);
        ed_b((ul_gm_bus.mute_mask >> 14) & 0x03u);
        ed_b(ul_gm_bus.solo_mask & 0x7Fu);
        ed_b((ul_gm_bus.solo_mask >> 7) & 0x7Fu);
        ed_b((ul_gm_bus.solo_mask >> 14) & 0x03u);
        for (k = 0u; k < UL_GM_CH; k++) ed_b(ul_gm_bus.ch_mode[k] & 0x7Fu);
        for (k = 0u; k < UL_GM_CH; k++) ed_b(ul_gm_bus.ch_prog[k] & 0x7Fu);
        for (k = 0u; k < UL_GM_CH; k++) ed_b(ul_gm_bus.ch_vol[k] & 0x7Fu);
        for (k = 0u; k < UL_GM_CH; k++) ed_b((uint32_t)clamp((int32_t)ul_gm_bus.ch_pan[k] + 64, 0, 127));
        return 1;
    }

    ed_b(125u);
    ed_b(sub & 0x7Fu);
    ed_b(1u);
    return 1;
}

static int ed_crv_v126_op126(const uint8_t *a, uint32_t n)
{
    uint32_t sub = n >= 2u ? a[1] : 0u;
    uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
    ul_voc_trk_t *vc = &ul_voc_cfg[ti];

    if (sub == 1u) {
        uint32_t fmt = n >= 4u ? (a[3] & 3u) : 0u;
        char path[68];
        uint32_t j = 0u;
        for (j = 0u; j + 4u < n && j + 1u < sizeof(path); j++)
            path[j] = (char)(a[j + 4u] & 0x7Fu);
        path[j] = 0;
        {
            const char *rel = path;
            if (j >= 14u && memcmp(rel, "/data/vocoder/", 14u) == 0)
                rel += 14u;
            else if (j >= 13u && memcmp(rel, "data/vocoder/", 13u) == 0)
                rel += 13u;
            if (!rel[0]) {
                static const char *const DEF_VOC[4] = {
                    "voc_mod.wav", "voc_mod.mp3", "voc_mod.flac", "voc_mod.ogg"
                };
                rel = DEF_VOC[fmt];
            }
            {
                int rc = fs1_voc_start_read(rel);
                vc->src = VOC_FILE;
                if (!vc->mix)
                    vc->mix = 100u;
                ul_ws_telem.dirty = 1u;
                ui.force = 1;
                ed_b(126u);
                ed_b(1u);
                ed_b(ti & 0x7Fu);
                ed_b(fmt & 0x7Fu);
                ed_b(rc >= 0 ? 0u : 1u);
            }
        }
        return 1;
    }

    if (sub == 2u) {
        uint32_t on = (n >= 4u && a[3] != 0u) ? 1u : 0u;
        vc->src = on ? VOC_EXT : VOC_OFF;
        if (on && !vc->mix)
            vc->mix = 100u;
        ul_voc_ext_sync_pend = 0u;
        ul_ws_telem.dirty = 1u;
        ui.force = 1;
        ed_b(126u);
        ed_b(2u);
        ed_b(ti & 0x7Fu);
        ed_b(on & 1u);
        ed_b(0u);
        return 1;
    }

    ed_b(126u);
    ed_b(0u);
    ed_b(ti & 0x7Fu);
    ed_b(vc->src & 0x7Fu);
    ed_b(vc->mix & 0x7Fu);
    ed_b((uint32_t)(vc->formant + 50) & 0x7Fu);
    ed_b(vc->release & 0x7Fu);
    ed_b((uint32_t)(vc->mod_gain + 50) & 0x7Fu);
    ed_b(vc->flags & 0x7Fu);
    ed_b(ul_voc_file.loaded ? 1u : 0u);
    ed_b(ul_voc_file.playing ? 1u : 0u);
    ed_b(ul_voc_file.loop ? 1u : 0u);
    return 1;
}

static int ed_crv_v230_op82(const uint8_t *a, uint32_t n)
{
    uint32_t ti = n >= 2u ? a[1] : 127u;
    uint32_t mode = n >= 3u ? a[2] : 0u;
    uint32_t rc = (n < 3u || ti >= NTRK || mode >= UL_OSC_VIEW_N) ? 1u : 0u;
    if (!rc) {
        ul_osc_view_mode[ti] = (uint8_t)mode;
        ui.force = 1;
    } else if (ti >= NTRK) {
        ti = song.sel % NTRK;
    }
    ed_b(82u);
    ed_b(ti & 0x7Fu);
    ed_b(ul_osc_view_mode[ti] & 0x7Fu);
    ed_b(rc & 0x7Fu);
    return 1;
}

static int ed_crv_v230_op127(const uint8_t *a, uint32_t n)
{
    uint32_t ti = n >= 2u ? a[1] : 127u;
    uint32_t dds_gain = n >= 3u ? (a[2] & 0x7Fu) : 84u;
    uint32_t rc = (n < 35u || ti >= NTRK) ? 1u : 0u;
    if (!rc) {
        float wt32[UL_NEURAL_WT_CTRL_N];
        uint32_t k;
        for (k = 0u; k < UL_NEURAL_WT_CTRL_N; k++) {
            float v = ((float)(a[3u + k] & 0x7Fu) - 64.0f) * (1.0f / 63.0f);
            if (v < -1.0f) v = -1.0f;
            else if (v > 1.0f) v = 1.0f;
            wt32[k] = v;
        }
        ul_v220_set_wt32(ti, wt32, 1u);
        if (trk[ti].eng_req % NENGINES == ENGI_NEURAL)
            trk[ti].p[P_E6] = (int16_t)dds_gain;
        ul_ws_telem.dirty = 1u;
        ui.force = 1;
    } else if (ti >= NTRK) {
        ti = song.sel % NTRK;
    }
    ed_b(127u);
    ed_b(ti & 0x7Fu);
    ed_b(dds_gain & 0x7Fu);
    ed_b(rc & 0x7Fu);
    return 1;
}

/*
 * Batch 1C / v2.50 ED_CRV op 83: Universal Preset Catalog, Binary ULP2 Loader & .wt Streamer
 * (7-bit SysEx safe opcode 83 == 0x53; 128+ is invalid MIDI SysEx data).
 *
 * 7-for-8 SysEx Binary Packing (identical to MIDI SDS / ed_unpack7):
 *   Raw bytes src[0..L-1] are split into groups of grp = min(7, L - off) bytes:
 *     - Byte 0 of group: mask = sum_{j=0..grp-1} (((src[off + j] >> 7) & 1) << j)
 *       (unused upper bits j >= grp MUST be 0; mask is strictly 0x00..0x7F)
 *     - Bytes 1..grp of group: src[off + j] & 0x7F  (for j = 0..grp-1)
 *   Trailing partial group (1..6 raw bytes) emits (1 + grp) SysEx bytes.
 *   Example: 3 raw bytes [0x81, 0x02, 0xFF] -> mask = 0x05 -> [0x05, 0x01, 0x02, 0x7F].
 */
#define UL_CRV83_BUF_CAP 196608u
static uint8_t  ul_crv83_buf[UL_CRV83_BUF_CAP] __attribute__((section(".pool")));
static uint8_t  ul_crv83_active __attribute__((section(".pool")));
static uint8_t  ul_crv83_kind __attribute__((section(".pool")));
static uint8_t  ul_crv83_arg0 __attribute__((section(".pool")));
static uint32_t ul_crv83_total __attribute__((section(".pool")));
static uint32_t ul_crv83_pos __attribute__((section(".pool")));
static uint32_t ul_crv83_expect_chunk __attribute__((section(".pool")));

static uint32_t ed_crv83_unpack7(const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap)
{
    uint32_t out = 0u, pos = 0u;
    if (!src || !dst || src_len < 2u || dst_cap == 0u)
        return 0u;
    while (pos < src_len) {
        uint32_t m = src[pos++];
        uint32_t rem = src_len - pos;
        uint32_t k = rem > 7u ? 7u : rem;
        uint32_t j;
        if (m > 0x7Fu || k == 0u || out + k > dst_cap || (m >> k) != 0u)
            return 0u;
        for (j = 0u; j < k; j++) {
            uint8_t b = src[pos++];
            if (b > 0x7Fu)
                return 0u;
            dst[out++] = (uint8_t)(b | (((m >> j) & 1u) << 7));
        }
    }
    return out;
}

static int ed_crv_apply_raw_preset(track_t *t, const uint8_t *buf, uint32_t len)
{
    uint32_t ti;
    if (!t || !buf)
        return 0;
    ti = trk_index(t) % NTRK;
    if (len >= sizeof(ul_ulp2_hdr_t) + sizeof(ul_ulp1_rec_t) && memcmp(buf, "ULP2", 4u) == 0)
        return ul_ulp2_apply(t, buf, len);
    if (len >= sizeof(ul_ulp1_rec_t) && memcmp(buf, "ULP1", 4u) == 0) {
        ul_ulp1_rec_t rec;
        memcpy(&rec, buf, sizeof rec);
        if (!ul_ulp1_apply(t, &rec))
            return 0;
        memset(ul_smat[ti], 0, sizeof ul_smat[ti]);
        ul_smat_refresh_flags(ti);
        ul_duell_reset_macros(ti);
#ifdef UNLEASHED_UL_SURGE2_STATE_H
        ul_sx2_reset(ti);
#endif
        if (len >= sizeof(ul_ulp1_rec_t) + 68u &&
            memcmp(buf + sizeof(ul_ulp1_rec_t), "SGTX", 4u) == 0)
            ul_ulp2_apply_sgtx(ti, buf + sizeof(ul_ulp1_rec_t) + 4u, 64u);
        ul_preset_base_capture(t);
        return 1;
    }
    return 0;
}

static void ed_crv_bind_wt_slot(uint32_t ti, uint32_t scene, uint32_t osc, int slot)
{
    ul_sx2_bind_wt(ti, scene, osc, slot);
#ifdef UNLEASHED_ENG_DWAVE_C
    if (ti < NTRK && (trk[ti].eng_req % NENGINES) == ENGI_DWAVE)
        dwv_bind_cache(ti, slot);
#endif
}

static int ed_crv_v250_op83(const uint8_t *a, uint32_t n)
{
    uint32_t sub = n >= 2u ? (a[1] & 0x7Fu) : 127u;

    if (sub == 0u) { /* Library Summary Query -> [83, 0, lib_lo7, lib_hi7, wt_used, nengines, active_cat, sx2_mask] */
        uint32_t lib_cnt = fs1_lib_count();
        uint32_t wt_used = 0u, sx2_mask = 0u, i;
        uint32_t active_cat = list_mode() & 0x7Fu;
        for (i = 0u; i < UL_WT_CACHE_SLOTS; i++)
            if (ul_wt_cache[i].valid)
                wt_used++;
        for (i = 0u; i < NTRK; i++)
            if (ul_sx2_active[i])
                sx2_mask |= (1u << i);
        ed_b(83u);
        ed_b(0u);
        ed_b(lib_cnt & 0x7Fu);
        ed_b((lib_cnt >> 7) & 0x7Fu);
        ed_b(wt_used & 0x7Fu);
        ed_b(NENGINES & 0x7Fu);
        ed_b(active_cat & 0x7Fu);
        ed_b(sx2_mask & 0x7Fu);
        return 1;
    }

    if (sub == 1u) { /* Load Unified External Library Index: [83, 1, trk(0..3), idx_lo7, idx_hi7] */
        uint32_t ti = n >= 3u ? a[2] : 127u;
        uint32_t idx = (n >= 4u ? (uint32_t)(a[3] & 0x7Fu) : 0u) |
                       (n >= 5u ? ((uint32_t)(a[4] & 0x7Fu) << 7) : 0u);
        uint32_t ok = 0u;
        if (n >= 4u && ti < NTRK && idx < fs1_lib_count()) {
            if (fs1_lib_apply(&trk[ti], idx)) {
                trk_init_flag[ti] = 0u;
                ul_preset_base_capture(&trk[ti]);
                ul_ws_telem.dirty = 1u;
                ui.force = 1;
                if (&trk[ti] == TSEL)
                    sync_reload = 1;
                ok = 1u;
            }
        }
        ed_b(83u);
        ed_b(1u);
        ed_b(ok);
        ed_b(ti & 0x7Fu);
        ed_b(idx & 0x7Fu);
        ed_b((idx >> 7) & 0x7Fu);
        ed_b((ti < NTRK ? (uint32_t)(trk[ti].eng_req % NENGINES) : 0u) & 0x7Fu);
        return 1;
    }

    if (sub == 2u) { /* Stream-Begin Binary Upload: [83, 2, kind(0..3), arg0, total_lo7, total_mid7, total_hi7] */
        uint32_t kind = n >= 3u ? (a[2] & 0x7Fu) : 127u;
        uint32_t arg0 = n >= 4u ? (a[3] & 0x7Fu) : 0u;
        uint32_t total = (n >= 7u) ? ((uint32_t)(a[4] & 0x7Fu) |
                                      ((uint32_t)(a[5] & 0x7Fu) << 7) |
                                      ((uint32_t)(a[6] & 0x7Fu) << 14)) : 0u;
        uint32_t ok = 0u;
        int valid = (n >= 7u && kind <= 3u && total >= 1u && total <= UL_CRV83_BUF_CAP);
        if (valid && (kind == 0u || kind == 1u) && arg0 >= NTRK)
            valid = 0;
        if (valid && kind == 2u && ((arg0 & 3u) >= NTRK || ((arg0 >> 3) & 3u) >= 3u))
            valid = 0;
        if (valid) {
            ul_crv83_active = 1u;
            ul_crv83_kind = (uint8_t)kind;
            ul_crv83_arg0 = (uint8_t)arg0;
            ul_crv83_total = total;
            ul_crv83_pos = 0u;
            ul_crv83_expect_chunk = 0u;
            ok = 1u;
        } else {
            ul_crv83_active = 0u;
            ul_crv83_total = 0u;
            ul_crv83_pos = 0u;
            ul_crv83_expect_chunk = 0u;
        }
        ed_b(83u);
        ed_b(2u);
        ed_b(ok);
        ed_b(kind & 0x7Fu);
        ed_b(arg0 & 0x7Fu);
        ed_b(total & 0x7Fu);
        ed_b((total >> 7) & 0x7Fu);
        ed_b((total >> 14) & 0x7Fu);
        return 1;
    }

    if (sub == 3u) { /* Stream-Chunk Binary Upload: [83, 3, chunk_lo7, chunk_hi7, <packed 7-for-8...>] */
        uint32_t chunk_idx = n >= 4u ? ((uint32_t)(a[2] & 0x7Fu) | ((uint32_t)(a[3] & 0x7Fu) << 7)) : 0u;
        uint32_t ok = 0u;
        if (n >= 6u && ul_crv83_active && ul_crv83_pos < ul_crv83_total &&
            chunk_idx == ul_crv83_expect_chunk) {
            uint32_t rem = ul_crv83_total - ul_crv83_pos;
            uint32_t dec = ed_crv83_unpack7(a + 4u, n - 4u, ul_crv83_buf + ul_crv83_pos, rem);
            if (dec > 0u) {
                ul_crv83_pos += dec;
                ul_crv83_expect_chunk++;
                ok = 1u;
            }
        }
        ed_b(83u);
        ed_b(3u);
        ed_b(ok);
        ed_b(chunk_idx & 0x7Fu);
        ed_b((chunk_idx >> 7) & 0x7Fu);
        ed_b(ul_crv83_pos & 0x7Fu);
        ed_b((ul_crv83_pos >> 7) & 0x7Fu);
        ed_b((ul_crv83_pos >> 14) & 0x7Fu);
        return 1;
    }

    if (sub == 4u) { /* Stream-Commit Binary Upload: [83, 4, crc_or_flags, label_ascii...] */
        uint32_t kind = ul_crv83_kind;
        uint32_t arg0 = ul_crv83_arg0;
        uint32_t total = ul_crv83_total;
        uint32_t ok = 0u, result = 0u, j, lj = 0u;
        char label[33];
        if (n >= 3u)
            (void)a[2]; /* crc_or_flags reserved for future integrity/flags */
        for (j = 3u; j < n && lj < 32u; j++) {
            uint8_t ch = a[j] & 0x7Fu;
            if (ch == 0u)
                break;
            if (ch >= 0x20u && ch <= 0x7Eu)
                label[lj++] = (char)ch;
        }
        label[lj] = '\0';

        if (ul_crv83_active && total > 0u && ul_crv83_pos == total) {
            ul_crv83_active = 0u;
            if (kind == 0u) { /* ULP2_APPLY */
                uint32_t ti = arg0 % NTRK;
                if (ed_crv_apply_raw_preset(&trk[ti], ul_crv83_buf, total)) {
                    trk_init_flag[ti] = 0u;
                    ul_preset_base_capture(&trk[ti]);
                    ul_ws_telem.dirty = 1u;
                    ui.force = 1;
                    if (&trk[ti] == TSEL)
                        sync_reload = 1;
                    ok = 1u;
                    result = (uint32_t)(trk[ti].eng_req % NENGINES);
                }
            } else if (kind == 1u) { /* ULP2_IMPORT_DISK_MEM */
                uint32_t ti = arg0 % NTRK;
                uint32_t lib_idx = 0xFFFFFFFFu;
                int imp = fs1_lib_import_mem(ul_crv83_buf, total, label[0] ? label : 0, &lib_idx);
                if (imp >= 0) {
                    int applied = (lib_idx < fs1_lib_count())
                                ? fs1_lib_apply(&trk[ti], lib_idx)
                                : ed_crv_apply_raw_preset(&trk[ti], ul_crv83_buf, total);
                    if (applied) {
                        trk_init_flag[ti] = 0u;
                        ul_preset_base_capture(&trk[ti]);
                        ul_ws_telem.dirty = 1u;
                        ui.force = 1;
                        if (&trk[ti] == TSEL)
                            sync_reload = 1;
                        ok = 1u;
                        result = (lib_idx < fs1_lib_count()) ? lib_idx : 0u;
                    }
                }
            } else if (kind == 2u || kind == 3u) { /* WT_LOAD_BIND / WT_CACHE_PUT */
                const uint8_t *wt_ptr = ul_crv83_buf;
                uint32_t wt_len = total;
                uint32_t wt_hash = 0u;
                char wnm[25];
                int slot;
                wnm[0] = '\0';
                if (total >= 28u + 16u &&
                    !(memcmp(ul_crv83_buf, "vawt", 4u) == 0 ||
                      (total >= 44u && memcmp(ul_crv83_buf, "RIFF", 4u) == 0 &&
                       memcmp(ul_crv83_buf + 8u, "WAVE", 4u) == 0)) &&
                    (memcmp(ul_crv83_buf + 28u, "vawt", 4u) == 0 ||
                     (total >= 28u + 44u && memcmp(ul_crv83_buf + 28u, "RIFF", 4u) == 0 &&
                      memcmp(ul_crv83_buf + 28u + 8u, "WAVE", 4u) == 0))) {
                    wt_hash = ul_wt_rd32(ul_crv83_buf);
                    ul_ulp2_copy_zstr(wnm, sizeof wnm, (const char *)(ul_crv83_buf + 4u), 24u);
                    wt_ptr = ul_crv83_buf + 28u;
                    wt_len = total - 28u;
                }
                if (!wnm[0] && label[0])
                    ul_ulp2_copy_zstr(wnm, sizeof wnm, label, 24u);
                slot = ul_wt_cache_put(wt_ptr, wt_len, wnm[0] ? wnm : 0, wt_hash);
                if (slot >= 0) {
                    if (kind == 2u) {
                        uint32_t ti = arg0 & 3u;
                        uint32_t sc = (arg0 >> 2) & 1u;
                        uint32_t os = (arg0 >> 3) & 3u;
                        if (ti < NTRK && os < 3u) {
                            ed_crv_bind_wt_slot(ti, sc, os, slot);
                            ul_ws_telem.dirty = 1u;
                            ui.force = 1;
                            ok = 1u;
                            result = (uint32_t)slot;
                        }
                    } else {
                        ok = 1u;
                        result = (uint32_t)slot;
                    }
                }
            }
        } else {
            ul_crv83_active = 0u;
        }
        ed_b(83u);
        ed_b(4u);
        ed_b(ok);
        ed_b(kind & 0x7Fu);
        ed_b(result & 0x7Fu);
        ed_b((result >> 7) & 0x7Fu);
        return 1;
    }

    if (sub == 5u) { /* Bind Cached Wavetable by Hash: [83, 5, trk, scene(0..1), osc(0..2), h0..h4] */
        uint32_t ti = n >= 3u ? a[2] : 127u;
        uint32_t sc = n >= 4u ? a[3] : 127u;
        uint32_t os = n >= 5u ? a[4] : 127u;
        uint32_t ok = 0u, slot_out = 0u;
        if (n >= 10u && ti < NTRK && sc < 2u && os < 3u) {
            uint32_t hash = (uint32_t)(a[5] & 0x7Fu) |
                            ((uint32_t)(a[6] & 0x7Fu) << 7) |
                            ((uint32_t)(a[7] & 0x7Fu) << 14) |
                            ((uint32_t)(a[8] & 0x7Fu) << 21) |
                            ((uint32_t)(a[9] & 0x0Fu) << 28);
            int slot = ul_wt_cache_find(hash, 0);
            if (slot >= 0) {
                ed_crv_bind_wt_slot(ti, sc, os, slot);
                ul_ws_telem.dirty = 1u;
                ui.force = 1;
                ok = 1u;
                slot_out = (uint32_t)slot;
            }
        }
        ed_b(83u);
        ed_b(5u);
        ed_b(ok);
        ed_b(ti & 0x7Fu);
        ed_b(sc & 0x7Fu);
        ed_b(os & 0x7Fu);
        ed_b(slot_out & 0x7Fu);
        return 1;
    }

    ed_b(83u);
    ed_b(sub & 0x7Fu);
    ed_b(0u);
    return 1;
}

/*
 * Batch 1C / v2.50 ED_CRV op 84: #53 SURGE XT v2 Scene A/B Inspector & Live Editor
 * (7-bit SysEx safe opcode 84 == 0x54).
 *
 * sub == 0: Get SURGE v2 State Summary [84, 0, trk]
 *   -> [84, 0, trk, ul_sx2_active, scene_mode, split_key, scene_mix,
 *       A.osc0.type, A.osc1.type, A.osc2.type, A.flt1_type, A.flt1_cut, A.flt1_res,
 *       B.osc0.type, B.osc1.type, B.osc2.type, wt_slot_A0+1, wt_slot_B0+1]
 *
 * sub == 1: Set Scene/Mode Parameter [84, 1, trk, field_id, val_lo7, val_hi7]
 *   Global field_id:
 *     0 = scene_mode (0..3), 1 = split_key (0..127), 2 = scene_mix (0..127), 3 = sx2_active (0..1)
 *   Scene field_id: base = 16 + scene * 20 (Scene A: 16..33, Scene B: 36..53):
 *     +0 flt_cfg (0..7), +1 flt1_type (0..10), +2 flt1_cut (0..127), +3 flt1_res (0..127),
 *     +4 flt1_env (+64 -> -64..63), +5 flt2_type (0..10), +6 flt2_cut (0..127), +7 flt2_res (0..127),
 *     +8 flt2_env (+64 -> -64..63), +9 flt_bal (+64 -> -64..63), +10 ws_type (0..5),
 *     +11 ws_drive (0..127), +12 osc_fm_mode (0..3), +13 fm_depth (0..127),
 *     +14 noise_lvl (0..127), +15 noise_col (0..127), +16 pitch_semi (+48 -> -48..48), +17 drift (0..127)
 *   Osc field_id: base = 56 + (scene * 3 + osc) * 12 (A.0..2: 56..91, B.0..2: 92..127):
 *     +0 type (0..11), +1 active (0..1), +2 level (0..127), +3 pitch (+48 -> -48..48),
 *     +4 unison_v (1..8), +5 shape (+64 -> -64..63), +6 unison_det (0..127),
 *     +7 fine (+50 -> -50..50), +8 p1 (+64 -> -64..63), +9 p2 (+64 -> -64..63), +10 p3 (+64 -> -64..63)
 */
static int ed_crv_v250_op84(const uint8_t *a, uint32_t n)
{
    uint32_t sub = n >= 2u ? (a[1] & 0x7Fu) : 0u;

    if (sub == 0u) {
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        const ul_sx2_cfg_t *c;
        if (ul_sx2_cfg[ti].version != 2u)
            ul_sx2_reset(ti);
        c = &ul_sx2_cfg[ti];
        ed_b(84u);
        ed_b(0u);
        ed_b(ti & 0x7Fu);
        ed_b(ul_sx2_active[ti] ? 1u : 0u);
        ed_b(c->scene_mode & 0x7Fu);
        ed_b(c->split_key & 0x7Fu);
        ed_b(c->scene_mix & 0x7Fu);
        ed_b(c->scene[0].osc[0].type & 0x7Fu);
        ed_b(c->scene[0].osc[1].type & 0x7Fu);
        ed_b(c->scene[0].osc[2].type & 0x7Fu);
        ed_b(c->scene[0].flt1_type & 0x7Fu);
        ed_b(c->scene[0].flt1_cut & 0x7Fu);
        ed_b(c->scene[0].flt1_res & 0x7Fu);
        ed_b(c->scene[1].osc[0].type & 0x7Fu);
        ed_b(c->scene[1].osc[1].type & 0x7Fu);
        ed_b(c->scene[1].osc[2].type & 0x7Fu);
        ed_b((uint32_t)(ul_sx2_wt_bind[ti][0][0].cache_slot + 1) & 0x7Fu);
        ed_b((uint32_t)(ul_sx2_wt_bind[ti][1][0].cache_slot + 1) & 0x7Fu);
        return 1;
    }

    if (sub == 1u) {
        uint32_t ti = n >= 3u ? a[2] : 127u;
        uint32_t fid = n >= 4u ? (a[3] & 0x7Fu) : 127u;
        uint32_t val = (n >= 5u ? (uint32_t)(a[4] & 0x7Fu) : 0u) |
                       (n >= 6u ? ((uint32_t)(a[5] & 0x7Fu) << 7) : 0u);
        uint32_t rc = 0u;
        if (n < 5u || ti >= NTRK) {
            rc = 1u;
        } else {
            ul_sx2_cfg_t *c = &ul_sx2_cfg[ti];
            if (c->version != 2u)
                ul_sx2_reset(ti);
            if (fid == 0u) {
                c->scene_mode = (uint8_t)clamp((int32_t)val, 0, SG2_SC_CHSPLIT);
            } else if (fid == 1u) {
                c->split_key = (uint8_t)clamp((int32_t)val, 0, 127);
            } else if (fid == 2u) {
                c->scene_mix = (uint8_t)clamp((int32_t)val, 0, 127);
            } else if (fid == 3u) {
                ul_sx2_active[ti] = val ? 1u : 0u;
            } else if (fid >= 16u && fid < 56u) {
                uint32_t s = (fid - 16u) / 20u;
                uint32_t f = (fid - 16u) % 20u;
                ul_sx2_scene_t *sc = &c->scene[s];
                switch (f) {
                case 0u:  sc->flt_cfg     = (uint8_t)clamp((int32_t)val, 0, SG2_FCFG_PARW); break;
                case 1u:  sc->flt1_type   = (uint8_t)clamp((int32_t)val, 0, SG2_FLT_N - 1); break;
                case 2u:  sc->flt1_cut    = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 3u:  sc->flt1_res    = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 4u:  sc->flt1_env    = (int8_t)clamp((int32_t)val - 64, -64, 63); break;
                case 5u:  sc->flt2_type   = (uint8_t)clamp((int32_t)val, 0, SG2_FLT_N - 1); break;
                case 6u:  sc->flt2_cut    = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 7u:  sc->flt2_res    = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 8u:  sc->flt2_env    = (int8_t)clamp((int32_t)val - 64, -64, 63); break;
                case 9u:  sc->flt_bal     = (int8_t)clamp((int32_t)val - 64, -64, 63); break;
                case 10u: sc->ws_type     = (uint8_t)clamp((int32_t)val, 0, SG2_WS_N - 1); break;
                case 11u: sc->ws_drive    = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 12u: sc->osc_fm_mode = (uint8_t)clamp((int32_t)val, 0, SG2_FM_RING); break;
                case 13u: sc->fm_depth    = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 14u: sc->noise_lvl   = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 15u: sc->noise_col   = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 16u: sc->pitch_semi  = (int8_t)clamp((int32_t)val - 48, -48, 48); break;
                case 17u: sc->drift       = (uint8_t)clamp((int32_t)val, 0, 127); break;
                default:  rc = 1u; break;
                }
            } else if (fid >= 56u && fid <= 127u) {
                uint32_t so = (fid - 56u) / 12u;
                uint32_t p  = (fid - 56u) % 12u;
                ul_sx2_osc_t *os = &c->scene[so / 3u].osc[so % 3u];
                switch (p) {
                case 0u:  os->type       = (uint8_t)clamp((int32_t)val, 0, SG2_OSC_N - 1); break;
                case 1u:  os->active     = val ? 1u : 0u; break;
                case 2u:  os->level      = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 3u:  os->pitch      = (int8_t)clamp((int32_t)val - 48, -48, 48); break;
                case 4u:  os->unison_v   = (uint8_t)clamp((int32_t)val, 1, 8); break;
                case 5u:  os->shape      = (int8_t)clamp((int32_t)val - 64, -64, 63); break;
                case 6u:  os->unison_det = (uint8_t)clamp((int32_t)val, 0, 127); break;
                case 7u:  os->fine       = (int8_t)clamp((int32_t)val - 50, -50, 50); break;
                case 8u:  os->p1         = (int8_t)clamp((int32_t)val - 64, -64, 63); break;
                case 9u:  os->p2         = (int8_t)clamp((int32_t)val - 64, -64, 63); break;
                case 10u: os->p3         = (int8_t)clamp((int32_t)val - 64, -64, 63); break;
                default:  rc = 1u; break;
                }
            } else {
                rc = 1u;
            }
            if (!rc) {
                ul_sx2_sanitize_cfg(c);
                if (fid != 3u)
                    ul_sx2_active[ti] = 1u;
                ul_ws_telem.dirty = 1u;
                ui.force = 1;
            }
        }
        ed_b(84u);
        ed_b(1u);
        ed_b(rc);
        ed_b((ti < NTRK ? ti : (uint32_t)(song.sel % NTRK)) & 0x7Fu);
        ed_b(fid & 0x7Fu);
        ed_b(val & 0x7Fu);
        ed_b((val >> 7) & 0x7Fu);
        ed_b((ti < NTRK ? ul_sx2_active[ti] : 0u) & 1u);
        return 1;
    }

    ed_b(84u);
    ed_b(sub & 0x7Fu);
    ed_b(1u);
    return 1;
}

static uint32_t ed_crv_master7_of_q12(uint32_t q12)
{
    uint32_t lo = 0u, hi = 127u;
    if (q12 == 0u)
        return 0u;
    while (lo < hi) {
        uint32_t mid = (lo + hi + 1u) >> 1;
        uint32_t pot = (mid * 1023u) / 127u;
        if (master_of_pot(pot) <= q12)
            lo = mid;
        else
            hi = mid - 1u;
    }
    return lo;
}

/*
 * Batch 1A / v2.60 ED_CRV op 85: Launchkey / Workstation Direct Control (7-bit SysEx safe 0x55)
 *   sub 0: Master Volume (Slider 1)        [85, 0, val7]
 *   sub 1: Global Sends / Mix (Sliders6..9)[85, 1, which, val7]
 *            which: 0=G_RSIZE(0..127), 1=G_DMIX(0..127), 2=SURGE2 scene_mix(0..127)/voc_mix,
 *                   3=G_BPM(40..240), 4=voc_mix(0..100 scaled from val7)
 *   sub 2: Part Mute Toggle (PARTS 2)      [85, 2, trk(0..3), mode(0=on,1=off,2=toggle)]
 *   sub 3: Page Step (PAGE -/+)            [85, 3, dir(63=-1, 65=+1)]
 *   sub 4: Skiff 16-Step / Transport Helper & Live Query
 *            [85, 4, act(0=query, 1=toggle step16, 2=toggle click, 3=toggle song/loop, 4=cap rec), (step16)]
 *   -> [85, sub, rc, master7, bpm_lo7, bpm_hi7, playing, recording, click_on, song_loop,
 *       off_mask, song.sel, step_mask_lo7, step_mask_mid7, step_mask_hi2, play_step16]
 */
static int ed_crv_v260_op85(const uint8_t *a, uint32_t n)
{
    uint32_t sub = n >= 2u ? (a[1] & 0x7Fu) : 127u;
    uint32_t rc = 0u;
    uint32_t ti = song.sel % NTRK;
    track_t *t = &trk[ti];

    switch (sub) {
    case 0u: {
        if (n < 3u || a[2] > 127u) {
            rc = 1u;
        } else {
            uint32_t val7 = a[2] & 127u;
            uint32_t pot10 = (val7 * 1023u) / 127u;
            song.master_q12 = master_of_pot(pot10);
            ul_master_pot_sync = (pot10 > 0u) ? (int16_t)pot10 : -1;
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        }
        break;
    }
    case 1u: {
        uint32_t which = n >= 3u ? (a[2] & 0x7Fu) : 127u;
        uint32_t val7 = n >= 4u ? (a[3] & 0x7Fu) : 127u;
        if (n < 4u || a[3] > 127u) {
            rc = 1u;
        } else if (which == 0u) {
            song.g[G_RSIZE] = (int16_t)clamp((int32_t)val7, GP[G_RSIZE].min, GP[G_RSIZE].max);
        } else if (which == 1u) {
            song.g[G_DMIX] = (int16_t)clamp((int32_t)val7, GP[G_DMIX].min, GP[G_DMIX].max);
        } else if (which == 2u) {
            if ((t->eng_req % NENGINES) == ENGI_SURGE) {
                if (ul_sx2_cfg[ti].version != 2u)
                    ul_sx2_reset(ti);
                ul_sx2_cfg[ti].scene_mix = (uint8_t)clamp((int32_t)val7, 0, 127);
            } else {
                ul_voc_cfg[ti].mix = (uint8_t)((val7 * 100u) / 127u);
            }
        } else if (which == 3u) {
            song.g[G_BPM] = (int16_t)clamp(40 + ((int32_t)val7 * 200) / 127, GP[G_BPM].min, GP[G_BPM].max);
        } else if (which == 4u) {
            ul_voc_cfg[ti].mix = (uint8_t)((val7 * 100u) / 127u);
        } else {
            rc = 1u;
        }
        if (!rc) {
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        }
        break;
    }
    case 2u: {
        uint32_t pt = n >= 3u ? a[2] : 127u;
        uint32_t mode = n >= 4u ? a[3] : 2u;
        if (n < 4u || pt >= NTRK || mode > 2u) {
            rc = 1u;
        } else {
            int want_off = (mode == 0u) ? 0 : (mode == 1u) ? 1 : !part_off(pt);
            if (!parts_set_off(pt, want_off)) {
                ui_message("MIN 1 PART ON");
                rc = 1u;
            } else {
                ul_ws_telem.dirty = 1u;
                ui.force = 1;
            }
        }
        break;
    }
    case 3u: {
        int32_t dir = 0;
        if (n >= 3u) {
            if (a[2] == 63u || a[2] == 0u) dir = -1;
            else if (a[2] == 65u || a[2] == 1u) dir = 1;
        }
        if (dir == 0) {
            rc = 1u;
        } else {
            page_turn(dir);
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        }
        break;
    }
    case 4u: {
        uint32_t act = n >= 3u ? a[2] : 0u;
        if (act == 0u) {
            /* Query only */
        } else if (act == 1u) {
            uint32_t st16 = n >= 4u ? a[3] : 127u;
            uint32_t idx = (uint32_t)ui.bank * 16u + st16;
            uint32_t len = (uint32_t)t->p[P_SLEN];
            if (chain_busy()) {
                ui_message("STOP TO EDIT");
                rc = 1u;
            } else if (n < 4u || st16 >= 16u || idx >= len || idx >= NSTEP) {
                rc = 1u;
            } else {
                uint32_t f = motion_guard();
                if (drum_track(t)) {
                    step_undo_take(t, 0x1000u | ui.lane);
                    grid_hit(t, idx, ui.lane, 2u);
                    motion_undo_done(t);
                } else {
                    step_t *st = &t->step[idx];
                    step_undo_take(t, 0);
                    if (st->time == ST_NOTE && st->n > 0u) {
                        step_clear(st);
                    } else {
                        step_clear(st);
                        st->time = ST_NOTE;
                        st->note[0] = (last_note <= 127u) ? last_note : 60u;
                        st->n = 1u;
                        st->vel = (uint8_t)((kb_vel & 0x7Fu) ? (kb_vel & 0x7Fu) : 100u);
                    }
                    motion_undo_done(t);
                }
                motion_unguard(f);
                cursor_set((int32_t)idx);
                ul_ws_telem.dirty = 1u;
                ui.force = 1;
            }
        } else if (act == 2u) {
            uint32_t next_clk = (rp_get(RP_CLICK) != CLICK_OFF) ? CLICK_OFF : CLICK_ON;
            rp_put(RP_CLICK, next_clk);
            settings_save();
            ui_message(next_clk == CLICK_ON ? "CLICK ON" : "CLICK OFF");
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        } else if (act == 3u) {
            if (play_src_active() == PLAY_SRC_SONG) {
                fm1_irq_off();
                chain_stop();
                fm1_irq_on();
                ui.play_src = PLAY_SRC_STEP;
                ui_message("PLAY: STEP SEQ");
            } else {
                ui.play_src = PLAY_SRC_SONG;
                if (!song.playing && !chain_busy() && chain_config.count > 0u)
                    chain_play_ui();
                else
                    ui_message(chain_config.count ? "PLAY: SONG" : "PLAY: SONG (EMPTY)");
            }
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        } else if (act == 4u) {
            if (!cap_rec(ti))
                rc = 2u;
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        } else {
            rc = 1u;
        }
        break;
    }
    default:
        rc = 1u;
        break;
    }

    {
        uint32_t master7 = ed_crv_master7_of_q12(song.master_q12);
        uint32_t bpm = (uint32_t)clamp(song.g[G_BPM], 40, 240);
        uint32_t playing = song.playing ? 1u : 0u;
        uint32_t recording = song.rec ? 1u : 0u;
        uint32_t click_on = (click_mode != CLICK_OFF) ? 1u : 0u;
        uint32_t song_loop = (play_src_active() == PLAY_SRC_SONG) ? 1u : 0u;
        uint32_t full_off = parts_off_mask();
        uint32_t off_mask = full_off & 0x0Fu;
        uint32_t sel = song.sel % NTRK;
        uint32_t base = (uint32_t)ui.bank * 16u;
        uint32_t len = (uint32_t)trk[sel].p[P_SLEN];
        uint32_t drum = (uint32_t)drum_track(&trk[sel]);
        uint32_t lane_bit = 1u << (ui.lane % NLANE);
        const step_t *steps = seq_steps(&trk[sel]);
        uint32_t step_mask16 = 0u, k;
        uint32_t play_step16 = 127u;

        for (k = 0u; k < 16u; k++) {
            uint32_t idx = base + k;
            if (idx < len && idx < NSTEP) {
                const step_t *st = &steps[idx];
                int on = drum ? ((step_lanes(st) & lane_bit) != 0u)
                              : (st->time == ST_NOTE && st->n > 0u);
                if (on)
                    step_mask16 |= (1u << k);
            }
        }
        if (song.playing && trk[sel].seq_idx < len && trk[sel].seq_idx / 16u == ui.bank)
            play_step16 = trk[sel].seq_idx % 16u;

        ed_b(85u);
        ed_b(sub & 0x7Fu);
        ed_b(rc & 0x7Fu);
        ed_b(master7 & 0x7Fu);
        ed_b(bpm & 0x7Fu);
        ed_b((bpm >> 7) & 0x7Fu);
        ed_b(playing & 0x7Fu);
        ed_b(recording & 0x7Fu);
        ed_b(click_on & 0x7Fu);
        ed_b(song_loop & 0x7Fu);
        ed_b(off_mask & 0x7Fu);
        ed_b(sel & 0x07u);
        ed_b(step_mask16 & 0x7Fu);
        ed_b((step_mask16 >> 7) & 0x7Fu);
        ed_b((step_mask16 >> 14) & 0x03u);
        ed_b(play_step16 & 0x7Fu);
        ed_b((uint32_t)NTRK & 127u);
        ed_b(full_off & 127u);
        ed_b((full_off >> 7) & 1u);
    }
    return 1;
}

/* ED_CRV op 86: Persistent Favorites Query/Set/Toggle (All NENGINES + External FNV-1a Hashes)
 * sub=0: internal/user [86, 0, eng, preset, mode(0=q,1=on,2=off,3=tog)] -> [86, 0, rc, eng, preset, fav]
 * sub=1: ext FNV1a32  [86, 1, mode, h0, h1, h2, h3, h4]                  -> [86, 1, rc, fav, h0, h1, h2, h3, h4]
 * sub=2: track active [86, 2, ti, mode]                                -> [86, 2, rc, ti, fav]
 * sub=3: engine 128b  [86, 3, eng]                                     -> [86, 3, rc, eng, 19x7b bitmap]
 * sub=4: ext hash pg  [86, 4, start]                                   -> [86, 4, tot_lo, tot_hi, cnt, cnt*(h0..h4)] */
static int ed_crv_v260_op86(const uint8_t *a, uint32_t n)
{
    uint32_t sub = n >= 2u ? a[1] : 0u;
    uint32_t rc = 0u;
    fav_ext_hash_fn = ul_ext_fav_hash_of;
    if (sub == 0u) {
        uint32_t eng = n >= 3u ? a[2] : 0u;
        uint32_t pre = n >= 4u ? a[3] : 0u;
        uint32_t mode = n >= 5u ? a[4] : 0u;
        int cur;
        if (eng > NENGINES || mode > 3u || (eng == NENGINES && pre >= UP_SLOTS)) {
            ed_b(86u); ed_b(0u); ed_b(1u); ed_b(eng & 0x7Fu); ed_b(pre & 0x7Fu); ed_b(0u);
            return 1;
        }
        cur = favorite_has(eng, pre);
        if (mode != 0u) {
            int target = (mode == 1u) ? 1 : (mode == 2u) ? 0 : !cur;
            if (favorite_set(eng, pre, target)) {
                br_sig = 0u;
                settings_later();
                ui.force = 1;
            }
            cur = favorite_has(eng, pre);
        }
        ed_b(86u);
        ed_b(0u);
        ed_b(0u);
        ed_b(eng & 0x7Fu);
        ed_b(pre & 0x7Fu);
        ed_b(cur ? 1u : 0u);
        return 1;
    }
    if (sub == 1u) {
        uint32_t mode = n >= 3u ? a[2] : 0u;
        uint32_t h = 0u;
        int cur = 0;
        if (n < 8u || mode > 3u) {
            rc = 1u;
        } else {
            h = ((uint32_t)(a[3] & 0x7Fu)) |
                ((uint32_t)(a[4] & 0x7Fu) << 7) |
                ((uint32_t)(a[5] & 0x7Fu) << 14) |
                ((uint32_t)(a[6] & 0x7Fu) << 21) |
                ((uint32_t)(a[7] & 0x0Fu) << 28);
            if (!h) {
                rc = 1u;
            } else {
                cur = favorite_ext_hash_has(h);
                if (mode != 0u) {
                    int target = (mode == 1u) ? 1 : (mode == 2u) ? 0 : !cur;
                    if (favorite_ext_hash_set(h, target)) {
                        br_sig = 0u;
                        settings_later();
                        ui.force = 1;
                    }
                    cur = favorite_ext_hash_has(h);
                }
            }
        }
        ed_b(86u);
        ed_b(1u);
        ed_b(rc);
        ed_b(cur ? 1u : 0u);
        ed_b(h & 0x7Fu);
        ed_b((h >> 7) & 0x7Fu);
        ed_b((h >> 14) & 0x7Fu);
        ed_b((h >> 21) & 0x7Fu);
        ed_b((h >> 28) & 0x0Fu);
        return 1;
    }
    if (sub == 2u) {
        uint32_t ti = n >= 3u ? a[2] : (song.sel % NTRK);
        uint32_t mode = n >= 4u ? a[3] : 0u;
        int cur = 0;
        if (ti >= NTRK || mode > 3u) {
            rc = 1u;
        } else {
            const track_t *t = &trk[ti];
            uint32_t uk = user_of(t);
            uint32_t el = ext_lib_of(t);
            uint32_t fe = uk < UP_SLOTS ? NENGINES : (el < fs1_lib_count() ? NENGINES + 1u : t->eng_req);
            uint32_t fp = uk < UP_SLOTS ? uk : (el < fs1_lib_count() ? el : t->preset);
            if (uk >= UP_SLOTS && trk_init_flag[ti]) {
                rc = 1u;
            } else {
                cur = favorite_has(fe, fp);
                if (mode != 0u) {
                    int target = (mode == 1u) ? 1 : (mode == 2u) ? 0 : !cur;
                    if (favorite_set(fe, fp, target)) {
                        br_sig = 0u;
                        settings_later();
                        ui.force = 1;
                    }
                    cur = favorite_has(fe, fp);
                }
            }
        }
        ed_b(86u);
        ed_b(2u);
        ed_b(rc);
        ed_b(ti & 0x7Fu);
        ed_b(cur ? 1u : 0u);
        return 1;
    }
    if (sub == 3u) {
        uint32_t eng = n >= 3u ? a[2] : 0u;
        uint32_t byte_i;
        ed_b(86u);
        ed_b(3u);
        if (eng > NENGINES) {
            ed_b(1u);
            ed_b(eng & 0x7Fu);
            return 1;
        }
        ed_b(0u);
        ed_b(eng & 0x7Fu);
        for (byte_i = 0u; byte_i < 19u; byte_i++) {
            uint32_t v = 0u, bit;
            for (bit = 0u; bit < 7u; bit++) {
                uint32_t p = byte_i * 7u + bit;
                if (p < 128u && favorite_has(eng, p))
                    v |= (1u << bit);
            }
            ed_b(v);
        }
        return 1;
    }
    if (sub == 4u) {
        uint32_t start = n >= 3u ? (uint32_t)a[2] : 0u;
        uint32_t hashes[16];
        uint32_t tot = 0u, ret = 0u, i;
        for (i = 0u; i < FAV_EXT_HASH_N; i++) {
            uint32_t h = favorites.ext_hashes[i];
            if (!h) continue;
            if (tot >= start && ret < 16u)
                hashes[ret++] = h;
            tot++;
        }
        ed_b(86u);
        ed_b(4u);
        ed_b(tot & 0x7Fu);
        ed_b((tot >> 7) & 0x7Fu);
        ed_b(ret & 0x7Fu);
        for (i = 0u; i < ret; i++) {
            uint32_t h = hashes[i];
            ed_b(h & 0x7Fu);
            ed_b((h >> 7) & 0x7Fu);
            ed_b((h >> 14) & 0x7Fu);
            ed_b((h >> 21) & 0x7Fu);
            ed_b((h >> 28) & 0x0Fu);
        }
        return 1;
    }
    ed_b(86u);
    ed_b(sub & 0x7Fu);
    ed_b(1u);
    return 1;
}

#include "../ul_f12_ulp3.h"

#if !defined(__PI32V2__)
#define UL_X87_CAP 262144u
#else
#define UL_X87_CAP 8192u
#endif
static uint8_t  ul_x87_rx_buf[UL_X87_CAP] __attribute__((section(".pool")));
static uint8_t  ul_x87_tx_buf[UL_X87_CAP] __attribute__((section(".pool")));
static uint32_t ul_x87_rx_len;
static uint32_t ul_x87_rx_seq;
static uint32_t ul_x87_tx_len;
static uint8_t  ul_x87_tx_kind; /* 0 = none, 1 = .f12, 2 = ULP3 */

static void ed_crv_emit_u21(uint32_t v)
{
    ed_b(v & 0x7Fu);
    ed_b((v >> 7) & 0x7Fu);
    ed_b((v >> 14) & 0x7Fu);
}

static void ed_crv_emit_packed7(const uint8_t *src, uint32_t actual)
{
    uint32_t pos = 0u;
    while (pos < actual) {
        uint32_t grp = (actual - pos) > 7u ? 7u : (actual - pos);
        uint32_t mask = 0u, j;
        for (j = 0u; j < grp; j++)
            mask |= (uint32_t)(src[pos + j] >> 7) << j;
        ed_b(mask);
        for (j = 0u; j < grp; j++)
            ed_b(src[pos + j] & 0x7Fu);
        pos += grp;
    }
}

/* ED_CRV op 87 Multiplexer: [87, ns, sub, ...]
 *   ns = 0: .f12 & ULP3 chunked upload/export/apply (sub 0..5)
 *   ns = 1: NOTE LOCK v2 forwarder (ul_nlock_v2_sysex)
 *   ns = 2: reserved 3-Group SEQ / GEN LAB v2 probe
 *   ns = 3: reserved Wave 5 probe
 *   ns = 4: track count + PART ON/OFF probe (respecting MIN 1 PART ON) */
static void ed_b_u8(uint8_t b)
{
    ed_b((uint32_t)b);
}

static int ed_crv_op87(const uint8_t *a, uint32_t n)
{
    uint32_t ns  = n >= 2u ? a[1] : 0u;
    uint32_t sub = n >= 3u ? a[2] : 0u;

    if (ns == 0u) {
        autosave_hold();

        if (sub == 0u) {
            uint32_t ulp3_sz = ulp3_build_from_track_mask(parts_on_mask(), 0,
                                                          proj_name[0] ? proj_name : "META",
                                                          0, 0, 0, ul_x87_tx_buf, UL_X87_CAP);
            uint32_t f12_sz = proj_save_f12(ul_x87_tx_buf, UL_X87_CAP);
            if (f12_sz > 0u) {
                ul_x87_tx_len = f12_sz;
                ul_x87_tx_kind = 1u;
            } else {
                ul_x87_tx_len = 0u;
                ul_x87_tx_kind = 0u;
            }
            ed_b(87u);
            ed_b(0u);
            ed_b(0u);
            ed_b(0u); /* rc = 0 */
            ed_b(1u); /* proto version */
            ed_b((uint32_t)NTRK & 0x7Fu);
            ed_crv_emit_u21(UL_X87_CAP);
            ed_crv_emit_u21(f12_sz);
            ed_crv_emit_u21(ulp3_sz);
            ed_crv_emit_u21(ul_x87_rx_len);
            ed_b(ul_x87_rx_seq & 0x7Fu);
            ed_b((ul_x87_rx_seq >> 7) & 0x7Fu);
            return 1;
        }
        if (sub == 1u) {
            uint32_t seq  = n >= 5u ? ((uint32_t)(a[3] & 0x7Fu) | ((uint32_t)(a[4] & 0x7Fu) << 7)) : 0u;
            uint32_t rlen = n >= 7u ? ((uint32_t)(a[5] & 0x7Fu) | ((uint32_t)(a[6] & 0x7Fu) << 7)) : 0u;
            uint8_t tmp[512];
            uint32_t rc = 0u;
            if (n < 7u || rlen == 0u || rlen > sizeof tmp) {
                rc = 1u;
            } else {
                if (seq == 0u) {
                    ul_x87_rx_len = 0u;
                    ul_x87_rx_seq = 0u;
                }
                if (seq != ul_x87_rx_seq || ul_x87_rx_len + rlen > UL_X87_CAP) {
                    rc = 1u;
                } else if (ed_unpack7(a + 7u, n - 7u, tmp, rlen) != rlen) {
                    rc = 1u;
                } else {
                    memcpy(ul_x87_rx_buf + ul_x87_rx_len, tmp, rlen);
                    ul_x87_rx_len += rlen;
                    ul_x87_rx_seq++;
                }
            }
            ed_b(87u);
            ed_b(0u);
            ed_b(1u);
            ed_b(rc);
            ed_b(seq & 0x7Fu);
            ed_b((seq >> 7) & 0x7Fu);
            ed_crv_emit_u21(ul_x87_rx_len);
            return 1;
        }
        if (sub == 2u) {
            uint32_t rc = (ul_x87_rx_len >= F12_HDR_SZ && proj_load_f12(ul_x87_rx_buf, ul_x87_rx_len)) ? 0u : 1u;
            ed_b(87u);
            ed_b(0u);
            ed_b(2u);
            ed_b(rc);
            ed_crv_emit_u21(ul_x87_rx_len);
            return 1;
        }
        if (sub == 3u) {
            uint32_t off = n >= 6u ? ((uint32_t)(a[3] & 0x7Fu) |
                                      ((uint32_t)(a[4] & 0x7Fu) << 7) |
                                      ((uint32_t)(a[5] & 0x7Fu) << 14)) : 0u;
            uint32_t req = n >= 8u ? ((uint32_t)(a[6] & 0x7Fu) | ((uint32_t)(a[7] & 0x7Fu) << 7)) : 128u;
            uint32_t actual = 0u, rc = 0u;
            if (req == 0u || req > 128u) req = 128u;
            if (off == 0u || ul_x87_tx_kind != 1u) {
                ul_x87_tx_len = proj_save_f12(ul_x87_tx_buf, UL_X87_CAP);
                ul_x87_tx_kind = 1u;
            }
            if (ul_x87_tx_len == 0u || off > ul_x87_tx_len) {
                rc = 1u;
            } else {
                actual = ul_x87_tx_len - off;
                if (actual > req) actual = req;
            }
            ed_b(87u);
            ed_b(0u);
            ed_b(3u);
            ed_b(rc);
            ed_crv_emit_u21(ul_x87_tx_len);
            ed_crv_emit_u21(off);
            ed_b(actual & 0x7Fu);
            ed_b((actual >> 7) & 0x7Fu);
            if (!rc && actual > 0u)
                ed_crv_emit_packed7(ul_x87_tx_buf + off, actual);
            return 1;
        }
        if (sub == 4u) {
            uint32_t seq  = n >= 5u ? ((uint32_t)(a[3] & 0x7Fu) | ((uint32_t)(a[4] & 0x7Fu) << 7)) : 0u;
            uint32_t rlen = n >= 7u ? ((uint32_t)(a[5] & 0x7Fu) | ((uint32_t)(a[6] & 0x7Fu) << 7)) : 0u;
            uint32_t fin  = n >= 8u ? (a[7] & 1u) : 1u;
            uint8_t tmp[512];
            uint32_t rc = 0u, applied = 0u;
            if (n < 8u || rlen > sizeof tmp) {
                rc = 1u;
            } else {
                if (rlen > 0u) {
                    if (seq == 0u) {
                        ul_x87_rx_len = 0u;
                        ul_x87_rx_seq = 0u;
                    }
                    if (seq != ul_x87_rx_seq || ul_x87_rx_len + rlen > UL_X87_CAP) {
                        rc = 1u;
                    } else if (ed_unpack7(a + 8u, n - 8u, tmp, rlen) != rlen) {
                        rc = 1u;
                    } else {
                        memcpy(ul_x87_rx_buf + ul_x87_rx_len, tmp, rlen);
                        ul_x87_rx_len += rlen;
                        ul_x87_rx_seq++;
                    }
                }
                if (!rc && fin) {
                    if (ul_x87_rx_len >= ULP3_HDR_SZ && ulp3_apply(ul_x87_rx_buf, ul_x87_rx_len))
                        applied = 1u;
                    else
                        rc = 2u;
                }
            }
            ed_b(87u);
            ed_b(0u);
            ed_b(4u);
            ed_b(rc);
            ed_b(seq & 0x7Fu);
            ed_b((seq >> 7) & 0x7Fu);
            ed_crv_emit_u21(ul_x87_rx_len);
            ed_b(applied);
            return 1;
        }
        if (sub == 5u) {
            uint32_t off   = n >= 6u ? ((uint32_t)(a[3] & 0x7Fu) |
                                        ((uint32_t)(a[4] & 0x7Fu) << 7) |
                                        ((uint32_t)(a[5] & 0x7Fu) << 14)) : 0u;
            uint32_t req   = n >= 8u ? ((uint32_t)(a[6] & 0x7Fu) | ((uint32_t)(a[7] & 0x7Fu) << 7)) : 128u;
            uint32_t tmask = (n >= 9u && a[8] != 0u) ? ((uint32_t)a[8] & parts_all_mask()) : parts_on_mask();
            uint32_t actual = 0u, rc = 0u;
            if (req == 0u || req > 128u) req = 128u;
            if (off == 0u || ul_x87_tx_kind != 2u) {
                ul_x87_tx_len = ulp3_build_from_track_mask(tmask, 0,
                                                           proj_name[0] ? proj_name : "META",
                                                           0, 0, 0, ul_x87_tx_buf, UL_X87_CAP);
                ul_x87_tx_kind = 2u;
            }
            if (ul_x87_tx_len == 0u || off > ul_x87_tx_len) {
                rc = 1u;
            } else {
                actual = ul_x87_tx_len - off;
                if (actual > req) actual = req;
            }
            ed_b(87u);
            ed_b(0u);
            ed_b(5u);
            ed_b(rc);
            ed_crv_emit_u21(ul_x87_tx_len);
            ed_crv_emit_u21(off);
            ed_b(actual & 0x7Fu);
            ed_b((actual >> 7) & 0x7Fu);
            if (!rc && actual > 0u)
                ed_crv_emit_packed7(ul_x87_tx_buf + off, actual);
            return 1;
        }
        ed_b(87u);
        ed_b(0u);
        ed_b(sub & 0x7Fu);
        ed_b(1u); /* unknown sub */
        return 1;
    }

    if (ns == 1u) {
#ifdef UL_NLOCK_V2_DEFINED
        if (n <= 2u) {
            static const uint8_t def_q[1] = {0u};
            if (ul_nlock_v2_sysex_emit(def_q, 1u, ed_b))
                return 1;
        } else if (ul_nlock_v2_sysex_emit(a + 2u, n - 2u, ed_b)) {
            return 1;
        }
        ed_b(87u);
        ed_b(1u);
        ed_b(1u);
        return 1;
#else
        ed_b(87u);
        ed_b(1u);
        ed_b(2u);
        return 1;
#endif
    }

    if (ns == 2u) {
        /* 3-Group SEQ / Tessera Octave Range / GEN 3 Lab SysEx Bridge */
        uint32_t ti = (n >= 4u && a[3] < NTRK) ? a[3] : (song.sel % NTRK);
        if (sub == 0u) {
            uint32_t seq_grp = 0u, pm = 0u, k;
#ifdef UL_VIEW_C
            if (!ui.home && ui.page < NPAGES && PAGES[ui.page].fam == FAM_SEQ)
                seq_grp = (uint32_t)ul_seq_group(PAGES[ui.page].graph);
#endif
            ts_ensure_defaults();
            sgen_ensure_defaults();
            for (k = 0u; k < NTRK; k++)
                if (sgen_prev_valid[k]) pm |= (1u << k);
            ed_b(87u);
            ed_b(2u);
            ed_b(0u);
            ed_b(0u); /* rc = 0 */
            ed_b(seq_grp & 0x7Fu);
            ed_b((uint32_t)ts_cfg.trk[ti].base_oct & 0x7Fu);
            ed_b((uint32_t)ts_cfg.trk[ti].oct_span & 0x7Fu);
            ed_b((uint32_t)sgen.mode & 0x7Fu);
            ed_b(pm & 0x7Fu);
            ed_b((uint32_t)NTRK & 0x7Fu);
            return 1;
        }
        if (sub == 1u) {
            uint32_t rc = (n < 6u || a[3] >= NTRK || a[4] < 1u || a[4] > 6u || a[5] < 1u || a[5] > 4u) ? 1u : 0u;
            ts_ensure_defaults();
            if (!rc) {
                ts_trk_cfg_t *tc = &ts_cfg.trk[a[3]];
                tc->base_oct = a[4];
                tc->oct_span = tc->tur_span = tc->mkv_span = tc->mrp_span = tc->poly_span = a[5];
                ui.force = 1;
            }
            ed_b(87u);
            ed_b(2u);
            ed_b(1u);
            ed_b(rc);
            ed_b(ti & 0x7Fu);
            ed_b((uint32_t)ts_cfg.trk[ti].base_oct & 0x7Fu);
            ed_b((uint32_t)ts_cfg.trk[ti].oct_span & 0x7Fu);
            return 1;
        }
        if (sub == 2u) {
            uint32_t rc = (n < 5u || a[3] >= NTRK || a[4] >= SGEN_N) ? 1u : 0u;
            uint32_t pm = 0u, k;
            sgen_ensure_defaults();
            if (!rc) {
                sgen.mode = a[4];
                if (n >= 9u) {
                    switch (sgen.mode) {
                    case SGEN_GRIDS:
                        sgen.g_x = (uint8_t)clamp((int32_t)a[5], 0, 127);
                        sgen.g_y = (uint8_t)clamp((int32_t)a[6], 0, 127);
                        sgen.g_fill = (uint8_t)clamp((int32_t)a[7], 0, 127);
                        sgen.g_chaos = (uint8_t)clamp((int32_t)a[8], 0, 127);
                        break;
                    case SGEN_MARBL:
                        sgen.m_deja = (uint8_t)clamp((int32_t)a[5], 0, 127);
                        sgen.m_bias = (uint8_t)clamp((int32_t)a[6], 0, 127);
                        sgen.m_steps = (uint8_t)clamp((int32_t)a[7], 0, 127);
                        sgen.m_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_TB3PO:
                        sgen.t_dens = (uint8_t)clamp((int32_t)a[5], 0, 127);
                        sgen.t_acc = (uint8_t)clamp((int32_t)a[6], 0, 127);
                        sgen.t_slide = (uint8_t)clamp((int32_t)a[7], 0, 127);
                        sgen.t_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_HARM:
                        sgen.h_prog = (uint8_t)(a[5] % 6u);
                        sgen.h_dens = (uint8_t)clamp((int32_t)a[6], 0, 127);
                        sgen.h_all = a[7] ? 1u : 0u;
                        sgen.h_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_CA1D:
                        sgen.ca_rule = (uint8_t)(a[5] & 3u);
                        sgen.ca_dens = (uint8_t)clamp((int32_t)a[6], 10, 100);
                        sgen.ca_oct = (uint8_t)clamp((int32_t)a[7], 1, 3);
                        sgen.ca_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_EUCMKV:
                        sgen.em_steps = (uint8_t)clamp((int32_t)a[5], 4, 32);
                        sgen.em_pulses = (uint8_t)clamp((int32_t)a[6], 1, sgen.em_steps);
                        sgen.em_leap = (uint8_t)clamp((int32_t)a[7], 0, 100);
                        sgen.em_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_CNTRPT:
                        sgen.cp_motion = (uint8_t)(a[5] & 3u);
                        sgen.cp_ref = (uint8_t)clamp((int32_t)a[6], 0, (int32_t)NTRK);
                        sgen.cp_dens = (uint8_t)clamp((int32_t)a[7], 16, 100);
                        sgen.cp_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_TONNETZ:
                        sgen_th.tn_root = (uint8_t)(a[5] % 12u);
                        sgen_th.tn_rule = (uint8_t)(a[6] % 6u);
                        sgen_th.tn_voicing = (uint8_t)(a[7] & 3u);
                        sgen_th.tn_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_LSYS:
                        sgen_th.ls_axiom = (uint8_t)(a[5] % 6u);
                        sgen_th.ls_gen = (uint8_t)clamp((int32_t)a[6], 1, 4);
                        sgen_th.ls_angle = (uint8_t)clamp((int32_t)a[7], 1, 7);
                        sgen_th.ls_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_TINTIN:
                        sgen_th.tt_mode = (uint8_t)(a[5] % 6u);
                        sgen_th.tt_m_dir = (uint8_t)(a[6] % 5u);
                        sgen_th.tt_t_chord = (uint8_t)(a[7] & 3u);
                        sgen_th.tt_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_SIEVES:
                        sgen_ma.sv_expr = (uint8_t)(a[5] % SV_EXPR_N);
                        sgen_ma.sv_m1 = (uint8_t)clamp((int32_t)a[6], 2, 13);
                        sgen_ma.sv_m2 = (uint8_t)clamp((int32_t)a[7], 2, 13);
                        sgen_ma.sv_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_MESSIAEN:
                        sgen_ma.ms_mode = (uint8_t)(a[5] % 7u);
                        sgen_ma.ms_transp = (uint8_t)(a[6] % 12u);
                        sgen_ma.ms_palin = (uint8_t)(a[7] % 6u);
                        sgen_ma.ms_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_VOICELDR:
                        sgen_ma.vl_prog = (uint8_t)(a[5] % VL_PROG_N);
                        sgen_ma.vl_orn = (uint8_t)clamp((int32_t)a[6], 0, 100);
                        sgen_ma.vl_bass = a[7] ? 1u : 0u;
                        sgen_ma.vl_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_LIFE2D:
                        sgen_sp.l2_preset = (uint8_t)(a[5] % SGEN_L2_PRESET_N);
                        sgen_sp.l2_rule = (uint8_t)(a[6] % SGEN_L2_RULE_N);
                        sgen_sp.l2_gens = (uint8_t)clamp((int32_t)a[7], 0, 32);
                        sgen_sp.l2_seed = a[8] ? a[8] : 1u;
                        sgen_l2d_custom = 0u;
                        break;
                    case SGEN_PENDULUM:
                        sgen_sp.pd_count = (uint8_t)clamp((int32_t)a[5], 3, 8);
                        sgen_sp.pd_spread = (uint8_t)clamp((int32_t)a[6], 1, 127);
                        sgen_sp.pd_grav = (uint8_t)clamp((int32_t)a[7], 1, 127);
                        sgen_sp.pd_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_BOIDS:
                        sgen_sp.bd_sep = a[5];
                        sgen_sp.bd_align = a[6];
                        sgen_sp.bd_cohes = a[7];
                        sgen_sp.bd_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_RUNGLER:
                        sgen_ch.rg_chaos = a[5];
                        sgen_ch.rg_ratio = (uint8_t)clamp((int32_t)a[6], 1, 16);
                        sgen_ch.rg_bits = (uint8_t)clamp((int32_t)a[7], 4, 16);
                        sgen_ch.rg_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_GENETIC:
                        sgen_ch.gn_target = (uint8_t)(a[5] % SGEN_GN_TARGET_N);
                        sgen_ch.gn_mut = (uint8_t)clamp((int32_t)a[6], 0, 100);
                        sgen_ch.gn_xover = (uint8_t)clamp((int32_t)a[7], 0, 100);
                        sgen_ch.gn_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_FACTOR_ORACLE:
                        sgen_ac_ensure_defaults();
                        sgen_ac.fo_recomb = (uint8_t)clamp((int32_t)a[5], 0, 100);
                        sgen_ac.fo_min_lrs = (uint8_t)clamp((int32_t)a[6], 0, 8);
                        sgen_ac.fo_ref = (uint8_t)(a[7] % NTRK);
                        sgen_ac.fo_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_HMM_VITERBI:
                        sgen_ac_ensure_defaults();
                        sgen_ac.hv_ref = (uint8_t)(a[5] % NTRK);
                        sgen_ac.hv_style = (uint8_t)(a[6] & 1u);
                        sgen_ac.hv_apply_ccond = a[7] ? 1u : 0u;
                        sgen_ac.hv_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_PCFG_HARM:
                        sgen_ac_ensure_defaults();
                        sgen_ac.pc_depth = (uint8_t)clamp((int32_t)a[5], 1, 3);
                        sgen_ac.pc_sec_dom = (uint8_t)clamp((int32_t)a[6], 0, 100);
                        sgen_ac.pc_bars = (uint8_t)clamp((int32_t)a[7], 2, 16);
                        sgen_ac.pc_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_WITEK_SYNC:
                        sgen_ac_ensure_defaults();
                        sgen_ac.wk_target = (uint8_t)clamp((int32_t)a[5], 0, 100);
                        sgen_ac.wk_bars = (uint8_t)clamp((int32_t)a[6], 1, 4);
                        sgen_ac.wk_mode = (uint8_t)(a[7] & 1u);
                        sgen_ac.wk_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_XRONOMORPH:
                        sgen_ac_ensure_defaults();
                        sgen_ac.xm_mode = (uint8_t)(a[5] % 3u);
                        sgen_ac.xm_a = (uint8_t)clamp((int32_t)a[6], 1, 32);
                        sgen_ac.xm_b = (uint8_t)clamp((int32_t)a[7], 1, 16);
                        sgen_ac.xm_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_SCHILLINGER:
                        sgen_ac_ensure_defaults();
                        sgen_ac.sc_a = (uint8_t)clamp((int32_t)a[5], 2, 9);
                        sgen_ac.sc_b = (uint8_t)clamp((int32_t)a[6], 2, 9);
                        sgen_ac.sc_kind = (uint8_t)(a[7] & 1u);
                        sgen_ac.sc_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_HAWKES:
                        sgen_ac_ensure_defaults();
                        sgen_ac.hk_mu = (uint8_t)clamp((int32_t)a[5], 1, 100);
                        sgen_ac.hk_alpha = (uint8_t)clamp((int32_t)a[6], 0, 100);
                        sgen_ac.hk_beta = (uint8_t)clamp((int32_t)a[7], 5, 100);
                        sgen_ac.hk_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_XENAKIS_CLOUD:
                        sgen_ac_ensure_defaults();
                        sgen_ac.xc_dist = (uint8_t)(a[5] & 1u);
                        sgen_ac.xc_shape = (uint8_t)clamp((int32_t)a[6], 1, 100);
                        sgen_ac.xc_rate = (uint8_t)clamp((int32_t)a[7], 1, 100);
                        sgen_ac.xc_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_PINK_1F:
                        sgen_ac_ensure_defaults();
                        sgen_ac.pk_exp = (uint8_t)clamp((int32_t)a[5], 0, 100);
                        sgen_ac.pk_oct = (uint8_t)clamp((int32_t)a[6], 1, 3);
                        sgen_ac.pk_dens = (uint8_t)clamp((int32_t)a[7], 10, 100);
                        sgen_ac.pk_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_MAP_ELITES:
                        sgen_fr_ensure_defaults();
                        sgen_fr.me_dens_bin = (uint8_t)(a[5] % SGEN_ME_BINS);
                        sgen_fr.me_sync_bin = (uint8_t)(a[6] % SGEN_ME_BINS);
                        sgen_fr.me_iters = (uint8_t)clamp((int32_t)a[7], 16, 127);
                        sgen_fr.me_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_CHIMERA_SPIKE:
                        sgen_fr_ensure_defaults();
                        sgen_fr.cs_mode = (uint8_t)(a[5] & 1u);
                        sgen_fr.cs_preset = (uint8_t)(a[6] % 4u);
                        sgen_fr.cs_drive = (uint8_t)clamp((int32_t)a[7], 1, 127);
                        sgen_fr.cs_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_HILBERT_TONNETZ:
                        sgen_fr_ensure_defaults();
                        sgen_fr.hb_order = (uint8_t)clamp((int32_t)a[5], 2, 4);
                        sgen_fr.hb_vel_map = (uint8_t)clamp((int32_t)a[6], 0, 100);
                        sgen_fr.hb_cut_map = (uint8_t)clamp((int32_t)a[7], 0, 100);
                        sgen_fr.hb_seed = a[8] ? a[8] : 1u;
                        break;
                    case SGEN_PETRI_NET:
                        sgen_fr_ensure_defaults();
                        sgen_fr.pn_topo = (uint8_t)(a[5] % 3u);
                        sgen_fr.pn_tokens = (uint8_t)clamp((int32_t)a[6], 1, 8);
                        sgen_fr.pn_prob = (uint8_t)clamp((int32_t)a[7], 10, 100);
                        sgen_fr.pn_seed = a[8] ? a[8] : 1u;
                        break;
                    default: break;
                    }
                }
#ifdef UNLEASHED_UI_GEN_H
                sgenu_build_preview(&trk[ti]);
#else
                {
                    static step_t ed_snap[NTRK][NSTEP] __attribute__((section(".pool")));
                    int16_t sl[NTRK];
                    for (k = 0u; k < NTRK; k++) {
                        memcpy(ed_snap[k], trk[k].step, sizeof ed_snap[k]);
                        sl[k] = trk[k].p[P_SLEN];
                    }
                    sgen_apply(&trk[ti]);
                    for (k = 0u; k < NTRK; k++)
                        memcpy(sgen_prev_steps[k], trk[k].step, sizeof sgen_prev_steps[k]);
                    for (k = 0u; k < NTRK; k++) {
                        memcpy(trk[k].step, ed_snap[k], sizeof trk[k].step);
                        trk[k].p[P_SLEN] = sl[k];
                    }
                    if (sgen.mode == SGEN_HARM && sgen.h_all) {
                        for (k = 0u; k < NTRK; k++) sgen_prev_valid[k] = 1u;
                        sgen_prev_all = 1u;
                    } else {
                        sgen_prev_valid[ti] = 1u;
                        sgen_prev_all = 0u;
                    }
                    sgen_prev_audition = 1u;
                }
#endif
                ui.force = 1;
            }
            for (k = 0u; k < NTRK; k++)
                if (sgen_prev_valid[k]) pm |= (1u << k);
            ed_b(87u);
            ed_b(2u);
            ed_b(2u);
            ed_b(rc);
            ed_b(ti & 0x7Fu);
            ed_b((uint32_t)sgen.mode & 0x7Fu);
            ed_b(pm & 0x7Fu);
            return 1;
        }
        if (sub == 3u) {
            uint32_t rc = (n >= 4u && a[3] >= NTRK) ? 1u : 0u;
            uint32_t active = 0u, i, len;
            if (!rc) {
                track_t *t = &trk[ti];
#ifdef UNLEASHED_UI_GEN_H
                if (!sgenu_print_to_step(t)) rc = 1u;
#else
                if (sgen_prev_valid[ti]) {
                    memcpy(t->step, sgen_prev_steps[ti], sizeof t->step);
                    sgen_prev_valid[ti] = 0u;
                    sgen_prev_all = 0u;
                }
#endif
                len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
                for (i = 0u; i < len; i++)
                    if (t->step[i].time == ST_NOTE && (t->step[i].n || t->step[i].hit)) active++;
            }
            ed_b(87u);
            ed_b(2u);
            ed_b(3u);
            ed_b(rc);
            ed_b(ti & 0x7Fu);
            ed_b(active > 127u ? 127u : active);
            return 1;
        }
        if (sub == 4u) {
            /* sub=4: LIFE2D interactive cell/generation control [87, 2, 4, trk, act, x, y] */
            uint32_t rc = (n < 5u || a[3] >= NTRK) ? 1u : 0u;
            uint32_t alive = 0u, y, x;
            sgen_ensure_defaults();
            if (!rc) {
                uint32_t act = a[4];
                sgen.mode = SGEN_LIFE2D;
                if (act == 0u && n >= 7u) {
                    sgen_life2d_toggle_cell((uint32_t)a[5] & 15u, (uint32_t)a[6] & 15u);
                } else if (act == 1u) {
                    sgen_life2d_step_gen();
                } else if (act == 2u) {
                    sgen_l2d_custom = 0u;
                } else {
                    rc = 1u;
                }
                if (!rc) {
#ifdef UNLEASHED_UI_GEN_H
                    sgenu_build_preview(&trk[ti]);
#else
                    sgen_run_life2d(&trk[ti], sgen_prev_steps[ti], NSTEP);
                    sgen_prev_valid[ti] = 1u;
                    sgen_prev_audition = 1u;
#endif
                    ui.force = 1;
                }
            }
            for (y = 0u; y < 16u; y++)
                for (x = 0u; x < 16u; x++)
                    if ((sgen_l2d_grid[y] >> x) & 1u) alive++;
            ed_b(87u);
            ed_b(2u);
            ed_b(4u);
            ed_b(rc);
            ed_b(ti & 0x7Fu);
            ed_b(alive > 127u ? 127u : alive);
            return 1;
        }
        if (sub == 5u) {
            /* sub=5: GENETIC breeder control [87, 2, 5, trk, act, arg1, arg2] */
            uint32_t rc = (n < 5u || a[3] >= NTRK) ? 1u : 0u;
            sgen_ensure_defaults();
            if (!rc) {
                uint32_t act = a[4];
                sgen.mode = SGEN_GENETIC;
                if (act == 0u) {
                    sgen_genetic_evolve_step();
                } else if (act == 1u && n >= 6u) {
                    sgen_genetic_toggle_lock((uint32_t)a[5] & 15u);
                } else if (act == 2u && n >= 7u) {
                    sgen_genetic_set_rating((uint32_t)a[5] % SGEN_GN_POP, (uint8_t)clamp((int32_t)a[6], 0, 100));
                } else {
                    rc = 1u;
                }
                if (!rc) {
#ifdef UNLEASHED_UI_GEN_H
                    sgenu_build_preview(&trk[ti]);
#else
                    sgen_run_genetic(&trk[ti], sgen_prev_steps[ti], NSTEP);
                    sgen_prev_valid[ti] = 1u;
                    sgen_prev_audition = 1u;
#endif
                    ui.force = 1;
                }
            }
            ed_b(87u);
            ed_b(2u);
            ed_b(5u);
            ed_b(rc);
            ed_b(ti & 0x7Fu);
            ed_b((uint32_t)sgen_ch.gn_gen & 0x7Fu);
            ed_b((uint32_t)(sgen_gn_fitness[0] > 127u ? 127u : sgen_gn_fitness[0]));
            return 1;
        }
        if (sub == 6u) {
            /* sub=6: TONNETZ / BOIDS XYZ steering [87, 2, 6, trk, mode_sel, x7, y7, z7] */
            uint32_t rc = (n < 8u || a[3] >= NTRK) ? 1u : 0u;
            uint32_t msel = n >= 5u ? a[4] : 0u;
            sgen_ensure_defaults();
            if (!rc) {
                if (msel == 0u) {
                    sgen.mode = SGEN_BOIDS;
                    sgen_sp.bd_attr_x = a[5] & 0x7Fu;
                    sgen_sp.bd_attr_y = a[6] & 0x7Fu;
                    sgen_sp.bd_attr_z = a[7] & 0x7Fu;
                } else {
                    sgen.mode = SGEN_TONNETZ;
                    sgen_th.tn_root = (uint8_t)(a[5] % 12u);
                    sgen_th.tn_rule = (uint8_t)(a[6] % 6u);
                    sgen_th.tn_voicing = (uint8_t)(a[7] & 3u);
                }
#ifdef UNLEASHED_UI_GEN_H
                sgenu_build_preview(&trk[ti]);
#else
                if (sgen.mode == SGEN_BOIDS) sgen_run_boids(&trk[ti], sgen_prev_steps[ti], NSTEP);
                else sgen_run_tonnetz(&trk[ti], sgen_prev_steps[ti], NSTEP);
                sgen_prev_valid[ti] = 1u;
                sgen_prev_audition = 1u;
#endif
                ui.force = 1;
            }
            ed_b(87u);
            ed_b(2u);
            ed_b(6u);
            ed_b(rc);
            ed_b(ti & 0x7Fu);
            ed_b(msel & 0x7Fu);
            return 1;
        }
        ed_b(87u);
        ed_b(2u);
        ed_b(sub & 0x7Fu);
        ed_b(1u);
        return 1;
    }

    if (ns == 3u) {
        /* Reserved placeholder for Wave 5 */
        ed_b(87u);
        ed_b(3u);
        ed_b(sub & 0x7Fu);
        ed_b(0u); /* rc = 0 info probe */
        ed_b(0u);
        return 1;
    }

    if (ns == 4u) {
        if (sub == 0u) {
            uint32_t off, on;
            parts_normalize();
            off = parts_off_mask();
            on  = parts_on_mask();
            ed_b(87u);
            ed_b(4u);
            ed_b(0u);
            ed_b(0u); /* rc = 0 */
            ed_b((uint32_t)NTRK & 0x7Fu);
            ed_b(off & 0x7Fu);
            ed_b((off >> 7) & 0x01u);
            ed_b(on & 0x7Fu);
            ed_b((on >> 7) & 0x01u);
            return 1;
        }
        if (sub == 1u) {
            uint32_t ti   = n >= 4u ? a[3] : 127u;
            uint32_t mode = n >= 5u ? a[4] : 2u; /* 0=ON, 1=OFF, 2=TOGGLE */
            uint32_t rc = 0u, off, on;
            if (ti >= NTRK || mode > 2u) {
                rc = 1u;
            } else {
                int want_off = (mode == 2u) ? (part_off(ti) ? 0 : 1) : (mode == 1u ? 1 : 0);
                if (!parts_set_off(ti, want_off))
                    rc = 1u; /* MIN 1 PART ON invariant */
                else
                    ui.force = 1;
            }
            off = parts_off_mask();
            on  = parts_on_mask();
            ed_b(87u);
            ed_b(4u);
            ed_b(1u);
            ed_b(rc);
            ed_b((uint32_t)NTRK & 0x7Fu);
            ed_b(off & 0x7Fu);
            ed_b((off >> 7) & 0x01u);
            ed_b(on & 0x7Fu);
            ed_b((on >> 7) & 0x01u);
            return 1;
        }
        ed_b(87u);
        ed_b(4u);
        ed_b(sub & 0x7Fu);
        ed_b(1u);
        return 1;
    }

    ed_b(87u);
    ed_b(ns & 0x7Fu);
    ed_b(1u);
    return 1;
}

#include "../seq_pro/ul_seq_pro_sysex.c"
#include "../ul_v536_sysex.c"
#include "../ul_v548_parity_sysex.c"

static int ed_crv_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint32_t op;
    if (cmd != ED_CRV)
        return 0;
    afb_ensure_defaults();
    lfo2_ensure_defaults();
    cap_ensure_defaults();
    ul_v100_ensure_defaults();
    op = n ? a[0] : 127u;

    if (op >= 94u && op <= 95u && ul_modpro_sysex(op, n ? a + 1u : a, n ? n - 1u : 0u)) {
        uint32_t k;
        for (k = 0; k < ul_modpro_syx_len; k++)
            ed_b(ul_modpro_syx_rep[k]);
        ui.force = 1;
        return 1;
    }
    if (op >= 96u && op <= 101u && op != 97u && op != 98u && ul_wave3_fx_sysex(op, a, n))
        return 1;
    if (op == 97u && n >= 2u && a[1] >= 2u && a[1] <= 3u && ul_wave3_fx_sysex(op, a, n))
        return 1;
    if (op >= 102u && op <= 105u && mi_pro_sysex(op, n ? a + 1u : a, n ? n - 1u : 0u)) {
        ui.force = 1;
        return 1;
    }
    if (op == 106u && ul_vapro_sysex_emit(op, n ? a + 1u : a, n ? n - 1u : 0u, ed_b)) {
        ui.force = 1;
        return 1;
    }
    if (op == 107u && ul_wave_pro_sysex_emit(op, n ? a + 1u : a, n ? n - 1u : 0u, ed_b)) {
        ui.force = 1;
        return 1;
    }
    if (op >= 108u && op <= 110u && ul_wp_sysex(op, n ? a + 1u : a, n ? n - 1u : 0u)) {
        ui.force = 1;
        return 1;
    }
    if (op == 111u && ul_tape_sysex(op, n ? a + 1u : a, n ? n - 1u : 0u)) {
        ui.force = 1;
        return 1;
    }
    if (op == 112u)
        return ed_crv_workstation_op112(a, n);
    if (op == 113u)
        return ed_crv_workstation_op113(a, n);
    if (op == 114u)
        return ed_crv_workstation_op114(a, n);
    if (op == 115u)
        return ed_crv_smat_bulk_op115(a, n);
    if (op == 116u) {
        uint32_t mode = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u && a[2] < NTRK) ? (uint32_t)a[2] : (uint32_t)(song.sel % NTRK);
        uint32_t pageIdx = ui.home ? 127u : (ui.page & 127u);
        uint32_t rc = ul_reset_apply(ti, mode);
        if (rc == 0u && mode != 3u)
            ul_ws_telem.dirty = 1u;
        ed_b(116u);
        ed_b(mode & 127u);
        ed_b(ti & 127u);
        ed_b(rc & 127u);
        ed_b(pageIdx & 127u);
        return 1;
    }
    if (op == 117u) {
        typedef struct {
            uint8_t fx_id, pa, pb, mix;
        } ul_fx_pad_cfg_t;
        static ul_fx_pad_cfg_t pad_cfg[16] __attribute__((section(".pool")));
        static uint8_t pad_inited __attribute__((section(".pool")));
        static uint16_t ul_fx_pad_mask;
        static uint8_t ul_fx_pad_pressure;
        (void)ul_fx_pad_pressure;
        static int8_t ul_fx_pad_prev_k2;
        static uint8_t ul_fx_pad_throw_by_pat;
        static struct {
            uint8_t saved_sl, saved_ins, saved_filt;
            int16_t sl[4];
            int16_t ins[5];
            int8_t filt;
        } pad_bak[NTRK] __attribute__((section(".pool")));
        uint32_t action = n >= 2u ? a[1] : 127u;
        uint32_t pad = n >= 3u ? a[2] : 127u;
        uint32_t ti = song.sel % NTRK;
        track_t *t = &trk[ti];
        uint32_t rc = 0u, fx_id = 0u, i;

        if (!pad_inited) {
            for (i = 0u; i < 16u; i++) {
                pad_cfg[i].fx_id = PF_DEF[i];
                pad_cfg[i].pa = 64u;
                pad_cfg[i].pb = 64u;
                pad_cfg[i].mix = 96u;
            }
            pad_inited = 1u;
        }

        if (action > 4u || pad >= 16u || (action == 4u && n < 4u)) {
            rc = 1u;
            fx_id = pad < 16u ? pad_cfg[pad].fx_id : 0u;
        } else if (action == 4u) {
            ul_fx_pad_cfg_t *cfg = &pad_cfg[pad];
            uint32_t was_on = (ul_fx_pad_mask >> pad) & 1u;
            uint32_t pressure7 = a[3] & 127u;
            fx_id = cfg->fx_id;
            ul_fx_pad_pressure = (uint8_t)pressure7;
            if (was_on) {
                if (fx_id == PF_LPF) {
                    perf_k[0] = (int8_t)-(15 + ((int32_t)pressure7 * 85) / 127);
                } else if (fx_id == PF_HPF) {
                    perf_k[0] = (int8_t)(15 + ((int32_t)pressure7 * 85) / 127);
                } else if (fx_id == PF_FLG || fx_id == PF_PHS || fx_id == PF_OUP || fx_id == PF_ODN) {
                    perf_k[3] = (int8_t)(20 + ((int32_t)pressure7 * 80) / 127);
                } else if (fx_id == PF_RTHR || fx_id == PF_ETHR || fx_id == PF_REV ||
                           fx_id == PF_R8 || fx_id == PF_R16 || fx_id == PF_R32 ||
                           fx_id == PF_TAPE || fx_id == PF_FRZ || fx_id == 34u) {
                    if (!ul_fx_pad_throw_by_pat) {
                        ul_fx_pad_prev_k2 = perf_k[2];
                        ul_fx_pad_throw_by_pat = 1u;
                    }
                    perf_k[2] = (int8_t)(35 + ((int32_t)pressure7 * 65) / 127);
                } else if (fx_id >= 40u && fx_id < 40u + NELEM(N_ITYPE)) {
                    int32_t v = 32 + ((int32_t)pressure7 * 95) / 127;
                    t->p[P_IA] = (int16_t)v;
                    t->p[P_IMIX] = (int16_t)v;
                }
                ul_ws_telem.dirty = 1u;
                ui.force = 1;
            }
        } else {
            ul_fx_pad_cfg_t *cfg = &pad_cfg[pad];
            uint32_t was_on = (ul_fx_pad_mask >> pad) & 1u;
            uint32_t want_on = action == 0u ? 1u : action == 1u ? 0u : action == 2u ? (was_on ^ 1u) : was_on;
            if (action == 3u || (n >= 4u && (action == 0u || action == 2u))) {
                if (n >= 4u) cfg->fx_id = a[3];
                if (n >= 5u) cfg->pa = a[4];
                if (n >= 6u) cfg->pb = a[5];
                if (n >= 7u) cfg->mix = a[6];
            }
            fx_id = cfg->fx_id;
            if (was_on && !want_on) {
                ul_fx_pad_mask &= (uint16_t)~(1u << pad);
                if (fx_id < PF_NFX) {
                    int shared = 0;
                    for (i = 0u; i < 16u; i++)
                        if (((ul_fx_pad_mask >> i) & 1u) && pad_cfg[i].fx_id == fx_id)
                            shared = 1;
                    if (!shared)
                        perf_held &= ~PF_BIT(fx_id);
                    if (fx_id == PF_LPF || fx_id == PF_HPF) {
                        int f_shared = 0;
                        for (i = 0u; i < 16u; i++)
                            if (((ul_fx_pad_mask >> i) & 1u) && (pad_cfg[i].fx_id == PF_LPF || pad_cfg[i].fx_id == PF_HPF))
                                f_shared = 1;
                        if (!f_shared)
                            perf_k[0] = 0;
                    }
                    if (fx_id == PF_FLG || fx_id == PF_PHS || fx_id == PF_OUP || fx_id == PF_ODN) {
                        int d_shared = 0;
                        for (i = 0u; i < 16u; i++)
                            if (((ul_fx_pad_mask >> i) & 1u) &&
                                (pad_cfg[i].fx_id == PF_FLG || pad_cfg[i].fx_id == PF_PHS ||
                                 pad_cfg[i].fx_id == PF_OUP || pad_cfg[i].fx_id == PF_ODN))
                                d_shared = 1;
                        if (!d_shared)
                            perf_k[3] = 0;
                    }
                } else if (fx_id == 32u || fx_id == 33u) {
                    int sl_shared = 0;
                    for (i = 0u; i < 16u; i++)
                        if (((ul_fx_pad_mask >> i) & 1u) && (pad_cfg[i].fx_id == 32u || pad_cfg[i].fx_id == 33u))
                            sl_shared = 1;
                    if (!sl_shared && pad_bak[ti].saved_sl) {
                        t->p[P_SLCR] = pad_bak[ti].sl[0];
                        t->p[P_SLPAT] = pad_bak[ti].sl[1];
                        t->p[P_SLRATE] = pad_bak[ti].sl[2];
                        t->p[P_SLDEPTH] = pad_bak[ti].sl[3];
                        pad_bak[ti].saved_sl = 0u;
                    }
                } else if (fx_id == 34u) {
                    int frz_shared = 0;
                    for (i = 0u; i < 16u; i++)
                        if (((ul_fx_pad_mask >> i) & 1u) && (pad_cfg[i].fx_id == 34u || pad_cfg[i].fx_id == PF_FRZ))
                            frz_shared = 1;
                    if (!frz_shared)
                        perf_held &= ~PF_BIT(PF_FRZ);
                } else if (fx_id == 35u) {
                    int dj_shared = 0;
                    for (i = 0u; i < 16u; i++)
                        if (((ul_fx_pad_mask >> i) & 1u) && pad_cfg[i].fx_id == 35u)
                            dj_shared = 1;
                    if (!dj_shared && pad_bak[ti].saved_filt) {
                        crv_filt[ti] = pad_bak[ti].filt;
                        pad_bak[ti].saved_filt = 0u;
                    }
                } else if (fx_id >= 40u && fx_id < 40u + NELEM(N_ITYPE)) {
                    int ins_shared = 0;
                    for (i = 0u; i < 16u; i++)
                        if (((ul_fx_pad_mask >> i) & 1u) && pad_cfg[i].fx_id >= 40u)
                            ins_shared = 1;
                    if (!ins_shared && pad_bak[ti].saved_ins) {
                        t->p[P_ITYPE] = pad_bak[ti].ins[0];
                        t->p[P_IA] = pad_bak[ti].ins[1];
                        t->p[P_IB] = pad_bak[ti].ins[2];
                        t->p[P_IC] = pad_bak[ti].ins[3];
                        t->p[P_IMIX] = pad_bak[ti].ins[4];
                        pad_bak[ti].saved_ins = 0u;
                    }
                }
                if (ul_fx_pad_throw_by_pat &&
                    (fx_id == PF_RTHR || fx_id == PF_ETHR || fx_id == PF_REV ||
                     fx_id == PF_R8 || fx_id == PF_R16 || fx_id == PF_R32 ||
                     fx_id == PF_TAPE || fx_id == PF_FRZ || fx_id == 34u)) {
                    int thr_shared = 0;
                    for (i = 0u; i < 16u; i++) {
                        if ((ul_fx_pad_mask >> i) & 1u) {
                            uint8_t fid = pad_cfg[i].fx_id;
                            if (fid == PF_RTHR || fid == PF_ETHR || fid == PF_REV ||
                                fid == PF_R8 || fid == PF_R16 || fid == PF_R32 ||
                                fid == PF_TAPE || fid == PF_FRZ || fid == 34u)
                                thr_shared = 1;
                        }
                    }
                    if (!thr_shared) {
                        perf_k[2] = ul_fx_pad_prev_k2;
                        ul_fx_pad_throw_by_pat = 0u;
                    }
                }
            }
            if (want_on) {
                ul_fx_pad_mask |= (uint16_t)(1u << pad);
                if (fx_id < PF_NFX) {
                    perf_held |= PF_BIT(fx_id);
                    perf_ord[fx_id] = ++perf_seq;
                    if (fx_id == PF_LPF && cfg->mix)
                        perf_k[0] = (int8_t)-clamp((int32_t)cfg->mix * 100 / 127, 0, 100);
                    else if (fx_id == PF_HPF && cfg->mix)
                        perf_k[0] = (int8_t)clamp((int32_t)cfg->mix * 100 / 127, 0, 100);
                    if ((fx_id == PF_FLG || fx_id == PF_PHS || fx_id == PF_OUP || fx_id == PF_ODN) && cfg->mix)
                        perf_k[3] = (int8_t)clamp((int32_t)cfg->mix * 100 / 127, 0, 100);
                } else if (fx_id == 32u || fx_id == 33u) {
                    if (!pad_bak[ti].saved_sl) {
                        pad_bak[ti].sl[0] = t->p[P_SLCR];
                        pad_bak[ti].sl[1] = t->p[P_SLPAT];
                        pad_bak[ti].sl[2] = t->p[P_SLRATE];
                        pad_bak[ti].sl[3] = t->p[P_SLDEPTH];
                        pad_bak[ti].saved_sl = 1u;
                    }
                    t->p[P_SLCR] = (int16_t)(fx_id == 32u ? SL_GATE : SL_STUT);
                    t->p[P_SLPAT] = (int16_t)(cfg->pa % SL_NPAT);
                    t->p[P_SLRATE] = (int16_t)(cfg->pb % 6u);
                    t->p[P_SLDEPTH] = (int16_t)clamp((int32_t)cfg->mix, 0, 127);
                } else if (fx_id == 34u) {
                    perf_held |= PF_BIT(PF_FRZ);
                    perf_ord[PF_FRZ] = ++perf_seq;
                } else if (fx_id == 35u) {
                    if (!pad_bak[ti].saved_filt) {
                        pad_bak[ti].filt = crv_filt[ti];
                        pad_bak[ti].saved_filt = 1u;
                    }
                    crv_filt[ti] = (int8_t)clamp((int32_t)cfg->pa - 64, -64, 63);
                } else if (fx_id >= 40u && fx_id < 40u + NELEM(N_ITYPE)) {
                    if (!pad_bak[ti].saved_ins) {
                        pad_bak[ti].ins[0] = t->p[P_ITYPE];
                        pad_bak[ti].ins[1] = t->p[P_IA];
                        pad_bak[ti].ins[2] = t->p[P_IB];
                        pad_bak[ti].ins[3] = t->p[P_IC];
                        pad_bak[ti].ins[4] = t->p[P_IMIX];
                        pad_bak[ti].saved_ins = 1u;
                    }
                    t->p[P_ITYPE] = (int16_t)(fx_id - 40u);
                    t->p[P_IA] = (int16_t)clamp((int32_t)cfg->pa, 0, 127);
                    t->p[P_IB] = (int16_t)clamp((int32_t)cfg->pb, 0, 127);
                    t->p[P_IMIX] = (int16_t)clamp((int32_t)(cfg->mix ? cfg->mix : 127u), 0, 127);
                } else {
                    rc = 1u;
                    ul_fx_pad_mask &= (uint16_t)~(1u << pad);
                }
            }
            if (action == 1u && ul_fx_pad_mask == 0u) {
                ul_fx_pad_pressure = 0u;
                if (ul_fx_pad_throw_by_pat) {
                    perf_k[2] = ul_fx_pad_prev_k2;
                    ul_fx_pad_throw_by_pat = 0u;
                }
            }
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        }
        ed_b(117u);
        ed_b(action & 127u);
        ed_b((pad < 16u ? pad : 0u) & 127u);
        ed_b(fx_id & 127u);
        ed_b(rc & 127u);
        ed_b(ul_fx_pad_mask & 0x7Fu);
        ed_b((ul_fx_pad_mask >> 7) & 0x7Fu);
        return 1;
    }

    if (op == 118u)
        return ed_crv_v090_op118(a, n);
    if (op == 119u)
        return ed_crv_v100_op119(a, n);
    if (op == 120u)
        return ed_crv_v100_op120(a, n);
    if (op == 121u)
        return ed_crv_v100_op121(a, n);
    if (op == 122u)
        return ed_crv_v100_op122(a, n);
    if (op == 123u)
        return ed_crv_v100_op123(a, n);
    if (op == 124u)
        return ed_crv_v100_op124(a, n);
    if (op == 125u)
        return ed_crv_v114_op125(a, n);
    if (op == 126u)
        return ed_crv_v126_op126(a, n);
    if (op == 82u)
        return ed_crv_v230_op82(a, n);
    if (op == 83u)
        return ed_crv_v250_op83(a, n);
    if (op == 84u)
        return ed_crv_v250_op84(a, n);
    if (op == 85u)
        return ed_crv_v260_op85(a, n);
    if (op == 86u)
        return ed_crv_v260_op86(a, n);
    if (op == 87u)
        return ed_crv_op87(a, n);
    if (op == 88u) {
        /* Preset FX mode: [88, sub(0=get, 1=set), mode(0=AUTHENTIC, 1=FULL, 2=DRY)]
         * Empty [88] probe keeps reserved rc=1 parity for test_f12_ulp3_roundtrip. */
        if (n < 2u) {
            ed_b(88u);
            ed_b(1u);
            return 1;
        }
        if (a[1] == 0u) {
            ed_b(88u);
            ed_b(0u);
            ed_b(0u);
            ed_b(ul_preset_fx_mode <= 2u ? ul_preset_fx_mode : 0u);
            return 1;
        }
        if (a[1] == 1u) {
            uint32_t rc = (n < 3u || a[2] > 2u) ? 1u : 0u;
            if (!rc) {
                ul_preset_fx_mode = (uint8_t)a[2];
                favorites.factory[ENGI_DIGITAL][28] =
                    (uint8_t)((favorites.factory[ENGI_DIGITAL][28] & 0x3Fu) | ((ul_preset_fx_mode & 3u) << 6));
                settings_later();
                ui.force = 1;
            }
            ed_b(88u);
            ed_b(1u);
            ed_b(rc);
            ed_b(ul_preset_fx_mode <= 2u ? ul_preset_fx_mode : 0u);
            return 1;
        }
        ed_b(88u);
        ed_b(a[1] & 0x7Fu);
        ed_b(1u);
        return 1;
    }
    if (op == 89u)
        return voxpro_crv_handle(a, n, ed_b_u8);
    if (op == 90u)
        return hyper8_crv_handle(a, n, ed_b_u8);
    if (op == 91u)
        return ul_mut_crv_handle(a, n, ed_b_u8);
    if (op == 92u) {
        ul_lmid_host_ensure_bound();
        if (n >= 2u && a[1] >= 20u && a[1] <= 29u)
            return ul_mlib_crv_handle(a, n, ed_b_u8);
        return ul_lmid_crv_handle(a, n, ed_b_u8);
    }
#ifdef UNLEASHED_UL_FAUNA2_STATE_H
    if (op == 93u)
        return fauna_crv_handle(a, n, ed_b_u8);
#endif
    if (op == 94u) {
        /* v5.24 control hub:
         * sub 0: transport (1=PLAY,2=STOP,3=RESTART,4=PAUSE,5=RESUME) -> [94,0,playing,paused]
         * sub 1: MW RANGE (0=get,1=set val/2 in 0..100 => 0..200%) -> [94,1,pct/2]
         * sub 2: SMAT key-range (ti, slot, klo, khi) -> [94,2,1]
         * sub 3: PARTS DIVIDE zone (ti, lo, hi, oct_bias64) -> [94,3,1] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        if (sub >= 30u && sub <= 35u)
            return ed_crv_seq_pro(sub, n >= 2u ? a + 2u : a, n >= 2u ? n - 2u : 0u);
        if (sub >= 36u && sub <= 44u)
            return ul_v536_sysex_handle(a, n);
        if (sub == 45u)
            return ul_auto_sysex_handle(a, n);
        if (sub >= 46u && sub <= 49u)
            return ul_ola4_sysex_handle(a, n);
        if (sub >= 60u && sub <= 63u) {
            uint32_t mp_op = 90u + (sub - 60u);
            if (ul_modpro_sysex(mp_op, n >= 2u ? a + 2u : a, n >= 2u ? n - 2u : 0u)) {
                uint32_t k;
                for (k = 0; k < ul_modpro_syx_len; k++)
                    ed_b(ul_modpro_syx_rep[k]);
                ui.force = 1;
                return 1;
            }
            return 0;
        }
        if (sub >= 50u && sub <= 54u)
            return ul_ola5_sysex_handle(a, n);
        if (sub == 55u || sub == 56u || sub == 57u)
            return ed_crv_seq_pro(sub, n >= 2u ? a + 2u : a, n >= 2u ? n - 2u : 0u);
        if (sub >= 64u && sub <= 70u)
            return ul_v548_parity_sysex_handle(a, n);
        if (sub == 0u) {
            uint8_t ep = 0u, ez = 0u;
            int mlib_ctx = ul_mlib_is_playing() || ul_mlib_is_paused() ||
                           (!ui.home && (cur_page()->graph == GR_MIDI_LIB ||
                                         cur_page()->graph == GR_MIDI_MIX ||
                                         cur_page()->graph == GR_MIDI_SEQ));
            if (n >= 3u) {
                uint32_t cmd = a[2];
                if (mlib_ctx && cmd >= 1u && cmd <= 5u) {
                    if (cmd == 1u || cmd == 5u) {
                        ul_mlib_transport_btn(3u);
                    } else if (cmd == 4u) {
                        ul_lmid_pause();
                        ui.force = 1;
                    } else if (cmd == 2u) {
                        ul_lmid_stop();
                        transport_req = 2u;
                        ui.force = 1;
                    } else if (cmd == 3u) {
                        ul_lmid_stop();
                        ul_lmid_play();
                        ui.force = 1;
                    }
                } else if (cmd >= 1u && cmd <= 5u) {
                    if (cmd == 2u)
                        ul_lmid_stop();
                    transport_req = (uint8_t)cmd;
                }
            }
            ul_transport_eff_state(&ep, &ez);
            if (ul_mlib_is_playing()) { ep = 1u; ez = 0u; }
            else if (ul_mlib_is_paused() && !ep) { ez = 1u; }
            ed_b(94u); ed_b(0u); ed_b(ep); ed_b(ez);
            return 1;
        }
        if (sub == 1u) {
            if (n >= 4u && a[2] == 1u) {
                uint32_t p = a[3] * 2u;
                ul_mw_range_pct = (uint8_t)(p > 200u ? 200u : p);
            }
            ed_b(94u); ed_b(1u); ed_b((uint8_t)(ul_mw_range_pct / 2u));
            return 1;
        }
        if (sub == 2u && n >= 6u) {
            ul_smat_set_key_range(a[2] % NTRK, a[3] % UL_SMAT_SLOTS, a[4] & 127u, a[5] & 127u);
            ed_b(94u); ed_b(2u); ed_b(1u);
            return 1;
        }
        if (sub == 3u && n >= 6u) {
            uint32_t ti_d = a[2] % NTRK;
            parts_div_ensure_init();
            parts_ext.div_lo[ti_d] = a[3] > 127u ? 128u : a[3];
            parts_ext.div_hi[ti_d] = a[4] & 127u;
            parts_ext.div_oct[ti_d] = (int8_t)((int32_t)(a[5] & 127u) - 64);
            song.g[G_SYNC] = PT_DIVIDE;
            ed_b(94u); ed_b(3u); ed_b(1u);
            return 1;
        }
        if (sub == 4u && n >= 3u) {
            /* sub 4: Live Bytebeat formula compile [94, 4, len, ascii...] -> [94, 4, rc, n_ops] */
            char expr[96];
            uint32_t elen = a[2];
            uint32_t k;
            if (elen > 95u) elen = 95u;
            if (elen > n - 3u) elen = n - 3u;
            for (k = 0u; k < elen; k++)
                expr[k] = (char)(a[3u + k] & 0x7Fu);
            expr[elen] = '\0';
            int rc = ul_bytebeat_set_expr(expr);
            ed_b(94u); ed_b(4u); ed_b((uint8_t)rc); ed_b((uint8_t)(ul_bytebeat_get_op_count() & 0x7Fu));
            return 1;
        }
        if (sub == 5u) {
            /* sub 5: GET_BYTEBEAT_EXPR -> [94, 5, ops, len, ascii...] */
            const char *cur = ul_bytebeat_get_expr();
            uint32_t clen = 0u, k;
            while (cur && cur[clen] && clen < 95u) clen++;
            ed_b(94u); ed_b(5u);
            ed_b((uint8_t)(ul_bytebeat_get_op_count() & 0x7Fu));
            ed_b((uint8_t)(clen & 0x7Fu));
            for (k = 0u; k < clen; k++)
                ed_b((uint8_t)(cur[k] & 0x7Fu));
            return 1;
        }
        if (sub == 6u && n >= 4u) {
            /* sub 6: Built-in 32..128-step SEQ phrase [94, 6, trk, phrase_idx, (opt mode: 0=LOAD,1=PREVIEW,2=STOP,3=SAVE_USR,4=LIST_USR)] */
            uint32_t ti_p = a[2] % NTRK;
            uint32_t pi_p = a[3];
            uint32_t mode = (n >= 5u) ? (uint32_t)(a[4] & 7u) : 0u;
            uint32_t pat_idx = NPATTERNS + (pi_p < N_UL_SEQ_PHRASES ? pi_p : 0u);
            uint16_t plen;
            if (mode == 3u) {
                char pnm[24];
                uint32_t k = 0u;
                while (k + 1u < sizeof pnm && (5u + k) < n && a[5u + k] >= 32u) {
                    pnm[k] = (char)(a[5u + k] & 0x7Fu);
                    k++;
                }
                pnm[k] = 0;
                int rc = ul_usr_phr_save_track(&trk[ti_p], k ? pnm : 0);
                ed_b(94u); ed_b(6u); ed_b((uint8_t)ti_p); ed_b((uint8_t)(ul_usr_phr_count() & 0x7Fu));
                ed_b(rc == 0 ? 1u : 0u); ed_b(0u); ed_b(0u);
                return 1;
            } else if (mode == 4u) {
                uint32_t cnt = ul_usr_phr_count();
                const char *nm = pi_p < cnt ? ul_usr_phr_label(pi_p) : "";
                ed_b(94u); ed_b(6u); ed_b((uint8_t)(cnt & 0x7Fu)); ed_b((uint8_t)(pi_p & 0x7Fu));
                for (uint32_t k = 0u; nm[k] && k < 24u; k++) ed_b((uint8_t)(nm[k] & 0x7Fu));
                ed_b(0u);
                return 1;
            }
            if (mode == 1u) {
                ul_phr_preview_start(ti_p, pat_idx);
                plen = ul_phr_prev.active ? ul_phr_prev.len : (uint16_t)(trk[ti_p].p[P_SLEN] & 0x3FFFu);
            } else if (mode == 2u) {
                ul_phr_preview_stop();
                plen = (uint16_t)(trk[ti_p].p[P_SLEN] & 0x3FFFu);
            } else {
                ul_phr_preview_stop();
                pat_load(&trk[ti_p], pat_idx);
                plen = (uint16_t)(trk[ti_p].p[P_SLEN] & 0x3FFFu);
            }
            ed_b(94u); ed_b(6u); ed_b((uint8_t)ti_p); ed_b((uint8_t)(pi_p & 0x7Fu));
            ed_b((uint8_t)(plen & 0x7Fu)); ed_b((uint8_t)((plen >> 7) & 0x7Fu));
            ed_b(ul_phr_prev.active ? 1u : 0u);
            return 1;
        }
        if (sub == 7u && n >= 3u) {
            /* sub 7: GET/SET ATTRACTOR CHAOS MOD [94, 7, trk, (optional 8x 7-bit vals)] */
            uint32_t ti_a = a[2] % NTRK;
            ul_attr_mod_ensure_init();
            ul_attr_mod_cfg_t *amc = &ul_attr_mod_cfg[ti_a];
            if (n >= 11u) {
                amc->depth = a[3] & 127u;
                amc->rate  = a[4] & 127u;
                amc->d_pit = a[5] & 127u;
                amc->d_flt = a[6] & 127u;
                amc->d_fld = a[7] & 127u;
                amc->d_amp = a[8] & 127u;
                amc->d_pan = a[9] & 127u;
                amc->d_sub = a[10] & 127u;
            }
            ed_b(94u); ed_b(7u); ed_b((uint8_t)ti_a);
            ed_b(amc->depth & 127u); ed_b(amc->rate & 127u);
            ed_b(amc->d_pit & 127u); ed_b(amc->d_flt & 127u);
            ed_b(amc->d_fld & 127u); ed_b(amc->d_amp & 127u);
            ed_b(amc->d_pan & 127u); ed_b(amc->d_sub & 127u);
            return 1;
        }
        if (sub == 8u) {
            /* v5.27 sub 8: 8-channel Mixer bulk get/set
             * GET: [94, 8, 0] -> [94, 8, 0, (lvl, pan, mute, cho, dly, rev)*8]
             * SET: [94, 8, 1, trk, lvl, pan, mute, cho, dly, rev] */
            uint32_t act = (n >= 3u) ? a[2] : 0u;
            if (act == 1u && n >= 10u) {
                uint32_t tk = a[3] % NTRK;
                trk[tk].p[P_LEVEL] = (int16_t)(a[4] & 127u);
                trk[tk].p[P_PAN]   = (int16_t)(a[5] & 127u);
                parts_set_off(tk, (a[6] & 1u) != 0u);
                trk[tk].p[P_CHOR]  = (int16_t)(a[7] & 127u);
                trk[tk].p[P_DLY]   = (int16_t)(a[8] & 127u);
                trk[tk].p[P_REV]   = (int16_t)(a[9] & 127u);
                ui.force = 1;
            }
            ed_b(94u); ed_b(8u); ed_b(0u);
            for (uint32_t tk = 0u; tk < NTRK; tk++) {
                ed_b((uint8_t)clamp(trk[tk].p[P_LEVEL], 0, 127));
                ed_b((uint8_t)clamp(trk[tk].p[P_PAN], 0, 127));
                ed_b((uint8_t)(part_off(tk) ? 1u : 0u));
                ed_b((uint8_t)clamp(trk[tk].p[P_CHOR], 0, 127));
                ed_b((uint8_t)clamp(trk[tk].p[P_DLY], 0, 127));
                ed_b((uint8_t)clamp(trk[tk].p[P_REV], 0, 127));
            }
            return 1;
        }
        if (sub >= 9u && sub <= 13u && n >= 3u) {
            /* v5.27 #88 MODULAR-X Patchbay Remote Control (ED_CRV op 94 sub 9..13):
             * sub 9:  get all cords [94, 9, trk] -> [94, 9, trk, n_cords, (src, dst, amt+100)*16]
             * sub 10: set single cord [94, 10, trk, slot, src, dst, amt+100] -> [94, 10, trk, slot, n_cords]
             * sub 11: clear all cords [94, 11, trk] -> [94, 11, trk, 0]
             * sub 12: apply preset default cords [94, 12, trk, preset_idx] -> [94, 12, trk, n_cords]
             * sub 13: get/set module cfg [94, 13, trk, (opt: v1o,v2o,v3o,svf_m,sh_r,lfo2_r,env2_d)] */
#ifdef UNLEASHED_UL_MODX_STATE_H
            uint32_t ti_m = a[2] % NTRK;
            ul_modx_cfg_ensure_init(ti_m);
            ul_modx_cfg_t *mc = &ul_modx_cfg[ti_m];
            if (sub == 9u) {
                uint32_t k;
                ed_b(94u); ed_b(9u); ed_b((uint8_t)ti_m); ed_b(mc->n_cords & 127u);
                for (k = 0u; k < MODX_MAX_CORDS; k++) {
                    uint8_t sc = (mc->cords[k].flags >> 1) & 3u;
                    ed_b(mc->cords[k].src & 127u);
                    ed_b((uint8_t)((mc->cords[k].dst & 31u) | (sc << 5)));
                    int32_t av = (int32_t)mc->cords[k].amt + 100;
                    if (av < 0) av = 0; else if (av > 200) av = 200;
                    ed_b((uint8_t)(av >> 1)); /* 0..100 maps -100..+100 in 7-bit */
                }
                return 1;
            }
            if (sub == 10u && n >= 7u) {
                uint8_t dst_raw = a[5] & 127u;
                uint8_t dst_id = dst_raw & 31u;
                uint8_t scene = (n >= 8u) ? (a[7] & 3u) : ((dst_raw >> 5) & 3u);
                int32_t amt_s = ((int32_t)(a[6] & 127u) * 2) - 100;
                if (amt_s > 100) amt_s = 100;
                if (amt_s < -100) amt_s = -100;
                ul_modx_set_cord_ex(ti_m, a[3] % MODX_MAX_CORDS, a[4] & 127u, dst_id, (int8_t)amt_s, scene);
                ed_b(94u); ed_b(10u); ed_b((uint8_t)ti_m); ed_b(a[3] & 15u); ed_b(mc->n_cords & 127u);
                return 1;
            }
            if (sub == 11u) {
                ul_modx_clear_cords(ti_m);
                ed_b(94u); ed_b(11u); ed_b((uint8_t)ti_m); ed_b(0u);
                return 1;
            }
            if (sub == 12u) {
                uint32_t pi_m = (n >= 4u) ? (uint32_t)a[3] : (uint32_t)trk[ti_m].preset;
                ul_modx_apply_preset(ti_m, pi_m);
                ed_b(94u); ed_b(12u); ed_b((uint8_t)ti_m); ed_b(mc->n_cords & 127u);
                return 1;
            }
            if (sub == 13u) {
                /* Extended v5.30 cfg (backward compatible):
                 * legacy: [94,13,trk,v1o,v2o,v3o,svf_lo7,sh,lfo2,env2]
                 * ext:    + [cp3_lo7,vco_lo7,slope_lo7,rung_lo7,s960c_lo7,s960s_lo7,hi_bits]
                 *   hi_bits: b0=svf[7], b1=cp3[7], b2=vco[7], b3=slope[7], b4=rung[7], b5=s960c[7], b6=s960s[7] */
                if (n >= 10u) {
                    mc->vco1_oct  = a[3] % 5u;
                    mc->vco2_oct  = a[4] % 5u;
                    mc->vco3_oct  = a[5] % 5u;
                    mc->sh_rate   = a[7] & 127u;
                    mc->lfo2_rate = a[8] & 127u;
                    mc->env2_dec  = a[9] & 127u;
                    if (n >= 17u) {
                        uint8_t hi = a[16] & 127u;
                        mc->svf_mode    = (uint8_t)((a[6] & 127u)  | (((hi >> 0) & 1u) << 7));
                        mc->cp3_drive   = (uint8_t)((a[10] & 127u) | (((hi >> 1) & 1u) << 7));
                        mc->vco_cfg     = (uint8_t)((a[11] & 127u) | (((hi >> 2) & 1u) << 7));
                        mc->slope_cfg   = (uint8_t)((a[12] & 127u) | (((hi >> 3) & 1u) << 7));
                        mc->rung_cfg    = (uint8_t)((a[13] & 127u) | (((hi >> 4) & 1u) << 7));
                        mc->seq960_cfg  = (uint8_t)((a[14] & 127u) | (((hi >> 5) & 1u) << 7));
                        mc->seq960_skip = (uint8_t)((a[15] & 127u) | (((hi >> 6) & 1u) << 7));
                    } else {
                        mc->svf_mode = (uint8_t)((mc->svf_mode & 0xF8u) | (a[6] % 6u));
                    }
                }
                uint8_t hi_out = (uint8_t)(
                    (((mc->svf_mode >> 7) & 1u) << 0) |
                    (((mc->cp3_drive >> 7) & 1u) << 1) |
                    (((mc->vco_cfg >> 7) & 1u) << 2) |
                    (((mc->slope_cfg >> 7) & 1u) << 3) |
                    (((mc->rung_cfg >> 7) & 1u) << 4) |
                    (((mc->seq960_cfg >> 7) & 1u) << 5) |
                    (((mc->seq960_skip >> 7) & 1u) << 6)
                );
                ed_b(94u); ed_b(13u); ed_b((uint8_t)ti_m);
                ed_b(mc->vco1_oct & 7u); ed_b(mc->vco2_oct & 7u); ed_b(mc->vco3_oct & 7u);
                ed_b(mc->svf_mode & 127u); ed_b(mc->sh_rate & 127u);
                ed_b(mc->lfo2_rate & 127u); ed_b(mc->env2_dec & 127u);
                ed_b(mc->cp3_drive & 127u); ed_b(mc->vco_cfg & 127u);
                ed_b(mc->slope_cfg & 127u); ed_b(mc->rung_cfg & 127u);
                ed_b(mc->seq960_cfg & 127u); ed_b(mc->seq960_skip & 127u);
                ed_b(hi_out & 127u);
                return 1;
            }
#else
            ed_b(94u); ed_b((uint8_t)sub); ed_b(0u);
            return 1;
#endif
        }
        if (sub == 14u && n >= 3u) {
            /* v5.27 JIANT-BYTE Bytebeat VM control:
             * act 0: get -> [94,14,0,out_mode,clk_mode,chaos,seed_lo7,seed_hi7,ops]
             * act 1: set [94,14,1,out_mode,clk_mode,chaos]
             * act 2: generate [94,14,2,seed_lo7,seed_hi7] -> [94,14,2,rc,ops,len,ascii...]
             * act 3: mutate   [94,14,3,seed_lo7,seed_hi7] -> [94,14,3,rc,ops,len,ascii...] */
            uint32_t act = a[2];
            uint8_t om = 0u, cm = 0u, ch = 0u;
            uint32_t sd = 0u;
            if (act == 1u && n >= 6u) {
                ul_bytebeat_set_cfg(a[3] & 127u, a[4] & 127u, a[5] & 127u);
            }
            if (act == 2u || act == 3u) {
                uint32_t s_in = (n >= 5u) ? ((uint32_t)(a[3] & 127u) | ((uint32_t)(a[4] & 127u) << 7)) : 42u;
                int rc = (act == 2u) ? ul_bytebeat_generate(s_in) : ul_bytebeat_mutate(s_in);
                const char *cur = ul_bytebeat_get_expr();
                uint32_t clen = 0u, k;
                while (cur && cur[clen] && clen < 95u) clen++;
                ed_b(94u); ed_b(14u); ed_b((uint8_t)act); ed_b((uint8_t)rc);
                ed_b((uint8_t)(ul_bytebeat_get_op_count() & 0x7Fu));
                ed_b((uint8_t)(clen & 0x7Fu));
                for (k = 0u; k < clen; k++) ed_b((uint8_t)(cur[k] & 0x7Fu));
                return 1;
            }
            ul_bytebeat_get_cfg(&om, &cm, &ch, &sd);
            ed_b(94u); ed_b(14u); ed_b(0u);
            ed_b(om & 127u); ed_b(cm & 127u); ed_b(ch & 127u);
            ed_b((uint8_t)(sd & 127u)); ed_b((uint8_t)((sd >> 7) & 127u));
            ed_b((uint8_t)(ul_bytebeat_get_op_count() & 0x7Fu));
            return 1;
        }
        if (sub == 15u && n >= 4u) {
            /* v5.28 SMAT 40 VIA secondary depth modulator:
             * GET: [94, 15, trk, slot] -> [94, 15, trk, slot, via_src]
             * SET: [94, 15, trk, slot, via_src] -> [94, 15, trk, slot, via_src] */
            uint32_t ti_s = a[2] % NTRK;
            uint32_t sl_s = a[3] % UL_SMAT_SLOTS;
            if (n >= 5u)
                ul_smat_set_via(ti_s, sl_s, a[4] & 0x7Fu);
            ed_b(94u); ed_b(15u); ed_b((uint8_t)ti_s); ed_b((uint8_t)sl_s);
            ed_b((uint8_t)(ul_smat_via[ti_s][sl_s] & 0x7Fu));
            return 1;
        }
        if (sub == 16u && n >= 3u) {
            /* v5.28 CAPTURE ELASTIC SYNC & LOOP VARY:
             * GET: [94, 16, trk] -> [94, 16, trk, elastic_0_1, vary_0_100]
             * SET: [94, 16, trk, elastic_0_1, vary_0_100] -> [94, 16, trk, elastic_0_1, vary_0_100] */
            uint32_t ti_c = a[2] % NTRK;
            if (n >= 5u) {
                cap_set_elastic(ti_c, a[3] & 1u);
                cap_set_vary(ti_c, a[4] & 0x7Fu);
            }
            ed_b(94u); ed_b(16u); ed_b((uint8_t)ti_c);
            ed_b((uint8_t)(cap.elastic_sync[ti_c] ? 1u : 0u));
            ed_b((uint8_t)(cap.loop_vary[ti_c] & 0x7Fu));
            return 1;
        }
        if (sub == 17u && n >= 4u) {
            /* v5.30 Moog 914 Fixed Filter Bank (IT_FFB914) custom 14-band EQ:
             * act 0: get   [94,17,0,trk] -> [94,17,0,trk,custom,b0..b13]
             * act 1: band  [94,17,1,trk,band(0..13),val(0..127)]
             * act 2: all14 [94,17,2,trk,b0..b13]
             * act 3: reset [94,17,3,trk] */
#ifdef UNLEASHED_UL_FFB914_H
            uint32_t act = a[2] & 3u;
            uint32_t ti_f = a[3] % NTRK;
            uint32_t kb;
            ul_ffb914_cfg_t *fc = &ul_ffb914_cfg[ti_f];
            if (act == 1u && n >= 6u) {
                uint32_t bi = a[4] % UL_FFB914_N_BANDS;
                fc->bands[bi] = a[5] & 127u;
                fc->custom = 1u;
            } else if (act == 2u && n >= (4u + UL_FFB914_N_BANDS)) {
                for (kb = 0u; kb < UL_FFB914_N_BANDS; kb++)
                    fc->bands[kb] = a[4u + kb] & 127u;
                fc->custom = 1u;
            } else if (act == 3u) {
                ul_ffb914_reset_cfg_trk(ti_f);
            }
            ed_b(94u); ed_b(17u); ed_b((uint8_t)act); ed_b((uint8_t)ti_f);
            ed_b(fc->custom & 1u);
            for (kb = 0u; kb < UL_FFB914_N_BANDS; kb++)
                ed_b(fc->bands[kb] & 127u);
            return 1;
#else
            ed_b(94u); ed_b(17u); ed_b(0u);
            return 1;
#endif
        }
        if (sub == 18u && n >= 3u) {
            /* v5.30 #88 MODULAR-X DICE PATCH deterministic mutator:
             * [94, 18, trk, seed_lo7, seed_hi7] -> [94, 18, trk, n_cords] */
#ifdef UNLEASHED_UL_MODX_STATE_H
            uint32_t ti_d = a[2] % NTRK;
            uint32_t sd_d = (n >= 5u) ? ((uint32_t)(a[3] & 127u) | ((uint32_t)(a[4] & 127u) << 7)) : 1u;
            ul_modx_mutate(ti_d, sd_d);
            ed_b(94u); ed_b(18u); ed_b((uint8_t)ti_d); ed_b(ul_modx_cfg[ti_d].n_cords & 127u);
            return 1;
#else
            ed_b(94u); ed_b(18u); ed_b(0u); ed_b(0u);
            return 1;
#endif
        }
        ed_b(94u); ed_b((uint8_t)sub); ed_b(0u);
        return 1;
    }
    if (op == 95u) {
        /* v5.26 Internal Resampling / Audio Looper (2-8 bars -> SLICE #13 / GRNSM #50):
         * sub 0: query -> [95,0,state,bars,slot,dest,pct_0_100,peak_0_127]
         * sub 1: arm/start [95,1,bars(2..8),slot(0..3),dest(0=SLICE,1=GRNSM)]
         * sub 2: stop+commit [95,2]
         * sub 3: cancel [95,3]
         * sub 4: route slot to active track [95,4,slot,dest] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        if (sub == 1u) {
            uint32_t bars = n >= 3u ? a[2] : 4u;
            uint32_t slot = (n >= 4u ? a[3] : 0u) % UL_USR_SMP_SLOTS;
            uint32_t dest = (n >= 5u && a[4] != 0u) ? UL_RSMP_DEST_GRNSM : UL_RSMP_DEST_SLICE;
            ul_resamp_arm(bars, slot, dest, (uint32_t)clamp(song.g[G_BPM], 30, 300),
                          song.playing, (uint32_t)trk[song.sel % NTRK].seq_idx);
        } else if (sub == 2u) {
            if (ul_resamp.state == UL_RSMP_REC || ul_resamp.state == UL_RSMP_ARMED)
                ul_resamp_finish_meta();
            if (ul_resamp.commit_pending) {
                uint32_t s = ul_resamp.slot % UL_USR_SMP_SLOTS;
                ul_resamp.commit_pending = 0u;
                if (ul_resamp.dest == UL_RSMP_DEST_SLICE) {
                    slc_scan_pcm(s);
                    if ((TSEL->eng_req % NENGINES) != 13u /* SLICE */) set_engine(13u /* SLICE */);
                    TSEL->p[P_E0] = (int16_t)(SLC_SRC_RAM0 + s);
                } else {
                    if ((TSEL->eng_req % NENGINES) != ENGI_GRNSM) set_engine(ENGI_GRNSM);
                    TSEL->p[P_E1] = (int16_t)(8u + s);
                }
                ui.force = 1;
            }
        } else if (sub == 3u) {
            ul_resamp_cancel();
        } else if (sub == 4u) {
            uint32_t s = (n >= 3u ? a[2] : ul_resamp.slot) % UL_USR_SMP_SLOTS;
            uint32_t dest = (n >= 4u && a[3] != 0u) ? UL_RSMP_DEST_GRNSM : UL_RSMP_DEST_SLICE;
            if (ul_usr_meta[s].loaded) {
                if (dest == UL_RSMP_DEST_SLICE) {
                    slc_scan_pcm(s);
                    if ((TSEL->eng_req % NENGINES) != 13u /* SLICE */) set_engine(13u /* SLICE */);
                    TSEL->p[P_E0] = (int16_t)(SLC_SRC_RAM0 + s);
                } else {
                    if ((TSEL->eng_req % NENGINES) != ENGI_GRNSM) set_engine(ENGI_GRNSM);
                    TSEL->p[P_E1] = (int16_t)(8u + s);
                }
                ui.force = 1;
            }
        }
        if (ul_resamp.commit_pending && ul_resamp.state == UL_RSMP_DONE) {
            uint32_t s = ul_resamp.slot % UL_USR_SMP_SLOTS;
            ul_resamp.commit_pending = 0u;
            if (ul_resamp.dest == UL_RSMP_DEST_SLICE) {
                slc_scan_pcm(s);
                if ((TSEL->eng_req % NENGINES) != 13u /* SLICE */) set_engine(13u /* SLICE */);
                TSEL->p[P_E0] = (int16_t)(SLC_SRC_RAM0 + s);
            } else {
                if ((TSEL->eng_req % NENGINES) != ENGI_GRNSM) set_engine(ENGI_GRNSM);
                TSEL->p[P_E1] = (int16_t)(8u + s);
            }
            ui.force = 1;
        }
        uint32_t pk7 = (uint32_t)(ul_resamp.peak_f * 127.0f);
        if (pk7 > 127u) pk7 = 127u;
        ed_b(95u);
        ed_b(sub & 0x7Fu);
        ed_b(ul_resamp.state & 0x7Fu);
        ed_b(ul_resamp.bars & 0x7Fu);
        ed_b(ul_resamp.slot & 0x7Fu);
        ed_b(ul_resamp.dest & 0x7Fu);
        ed_b(ul_resamp_pct() & 0x7Fu);
        ed_b(pk7 & 0x7Fu);
        return 1;
    }
    if (op == 96u) {
        /* v5.31 #96 MORPHO-RD Impact & A<->B Trajectory:
         * [96, 0, ti] -> [96, 0, ti, impact, traj, manual_pos]
         * [96, 1, ti, impact, traj, manual_pos] -> [96, 1, ti, impact, traj, manual_pos] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_mrd_ensure_init(ti);
        if (sub == 1u && n >= 6u) {
            ul_mrd_cfg[ti].impact = (uint8_t)clamp((int32_t)a[3], 0, 127);
            ul_mrd_cfg[ti].traj = (uint8_t)(a[4] & 3u);
            ul_mrd_cfg[ti].manual_pos = (uint8_t)clamp((int32_t)a[5], 0, 127);
        }
        ed_b(96u);
        ed_b(sub & 0x7Fu);
        ed_b((uint8_t)ti);
        ed_b(ul_mrd_cfg[ti].impact & 0x7Fu);
        ed_b(ul_mrd_cfg[ti].traj & 3u);
        ed_b(ul_mrd_cfg[ti].manual_pos & 0x7Fu);
        return 1;
    }
    if (op == 97u) {
        /* v5.31 CROSS-MORPH (Same & Cross-Engine Track A <-> Track B):
         * [97, 0] -> [97, 0, en, ta, tb, mode, traj, mirror, cur_pos, rate, depth, pos_tgt]
         * [97, 1, en, ta, tb, mode, traj, mirror, pos, rate, depth] -> status */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        ul_xmorph_init_defaults();
        if (sub == 1u && n >= 11u) {
            uint8_t tb_c = (uint8_t)(a[4] % NTRK);
            ul_xmorph_configure(a[2], a[3], tb_c, a[5], a[6], a[7], a[8], a[9], a[10]);
            if (a[2] && part_off(tb_c))
                parts_set_off(tb_c, 0);
        }
        ed_b(97u);
        ed_b(sub & 0x7Fu);
        ed_b(ul_xmorph.enabled & 1u);
        ed_b(ul_xmorph.trk_a & 7u);
        ed_b(ul_xmorph.trk_b & 7u);
        ed_b(ul_xmorph.mode & 3u);
        ed_b(ul_xmorph.traj & 3u);
        ed_b(ul_xmorph.midi_mirror & 1u);
        ed_b((uint8_t)clamp((int32_t)(ul_xmorph.cur_pos * 127.0f + 0.5f), 0, 127));
        ed_b(ul_xmorph.rate_u8 & 0x7Fu);
        ed_b(ul_xmorph.depth_u8 & 0x7Fu);
        ed_b(ul_xmorph.pos_u8 & 0x7Fu);
        return 1;
    }
    if (op == 98u) {
        /* v5.31 Guitar & String Articulations:
         * [98, 0, ti] -> [98, 0, ti, tech, pick_pos, depth, flags]
         * [98, 1, ti, tech, pick_pos, depth, flags] -> status
         * [98, 2, ti, tech] -> momentary trigger */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_sartic_ensure_init(ti);
        if (sub == 1u && n >= 7u) {
            ul_sartic_set_cfg(ti, a[3], a[4], a[5], a[6]);
        } else if (sub == 2u && n >= 4u) {
            ul_sartic_trigger(ti, a[3]);
        }
        ed_b(98u);
        ed_b(sub & 0x7Fu);
        ed_b((uint8_t)ti);
        ed_b(ul_sartic_cfg[ti].tech & 0x0Fu);
        ed_b(ul_sartic_cfg[ti].pick_pos & 0x7Fu);
        ed_b(ul_sartic_cfg[ti].depth & 0x7Fu);
        ed_b(ul_sartic_cfg[ti].flags & 0x0Fu);
        return 1;
    }
    if (op == 127u)
        return ed_crv_v230_op127(a, n);
    if (op == 0u) {
        ed_b(0u);
        ed_b(afb_cfg.on);
        ed_b(afb_cfg.time);
        ed_b(afb_cfg.amt);
        ed_b(afb_cfg.damp);
        return 1;
    }
    if (op == 1u) {
        uint32_t rc = (n < 5u || a[1] > 1u || a[2] < 10u || a[2] > 60u || a[3] > 127u || a[4] > 127u) ? 1u : 0u;
        if (!rc) {
            afb_cfg.on = a[1];
            afb_cfg.time = a[2];
            afb_cfg.amt = a[3];
            afb_cfg.damp = a[4];
            ui.force = 1;
        }
        ed_b(1u);
        ed_b(rc);
        return 1;
    }
    if (op == 2u) {
        if (n < 2u || a[1] >= NTRK) {
            ed_b(2u);
            ed_b(127u);
            return 1;
        }
        ed_b(2u);
        ed_b(a[1]);
        ed_b((uint32_t)((int32_t)crv_filt[a[1]] + 64));
        return 1;
    }
    if (op == 3u) {
        uint32_t rc = (n < 3u || a[1] >= NTRK || a[2] > 127u) ? 1u : 0u;
        if (!rc) {
            crv_filt[a[1]] = (int8_t)((int32_t)a[2] - 64);
            ui.force = 1;
        }
        ed_b(3u);
        ed_b(rc);
        return 1;
    }
    if (op == 4u) {
        if (n < 2u || a[1] >= NTRK) {
            ed_b(4u);
            ed_b(127u);
            return 1;
        }
        {
            const lfo2_cfg_t *c = &lfo2_cfg[a[1]];
            uint32_t k;
            ed_b(4u);
            ed_b(a[1]);
            for (k = 0; k < L2_N; k++)
                ed_b(c->p[k]);
        }
        return 1;
    }
    if (op == 5u) {
        uint32_t rc = (n < 9u || a[1] >= NTRK || a[2] > 127u || a[3] >= NELEM(N_LWAVE) ||
                       a[4] > 127u || a[5] > 127u || a[6] >= NELEM(N_LSYNC) ||
                       a[7] > 1u || a[8] > 1u) ? 1u : 0u;
        if (!rc) {
            lfo2_cfg_t *c = &lfo2_cfg[a[1]];
            uint32_t k;
            for (k = 0; k < L2_N; k++)
                c->p[k] = a[2u + k];
            ui.force = 1;
        }
        ed_b(5u);
        ed_b(rc);
        return 1;
    }
    if (op == 6u) {
        if (n < 2u || a[1] >= NTRK) {
            ed_b(6u);
            ed_b(127u);
            return 1;
        }
        {
            const cext_cfg_t *c = &cext_cfg[a[1]];
            const cext_st_t *st = &cext_st[a[1]];
            ed_b(6u);
            ed_b(a[1]);
            ed_b(c->src);
            ed_b(c->ext);
            ed_b((uint32_t)((int32_t)c->oct + 2));
            ed_b(c->mode);
            ed_b(st->nactive);
            ed_b(st->nactive > 0u ? st->active[0] : 0u);
            ed_b(st->nactive > 1u ? st->active[1] : 0u);
            ed_b(st->nactive > 2u ? st->active[2] : 0u);
        }
        return 1;
    }
    if (op == 7u) {
        uint32_t rc = (n < 6u || a[1] >= NTRK || a[2] > NTRK || a[3] > 2u || a[4] > 4u || a[5] > 1u) ? 1u : 0u;
        if (!rc) {
            cext_cfg_t *c = &cext_cfg[a[1]];
            c->src = a[2];
            c->ext = a[3];
            c->oct = (int8_t)((int32_t)a[4] - 2);
            c->mode = a[5];
            cext_sync_follower(a[1]);
            ui.force = 1;
        }
        ed_b(7u);
        ed_b(rc);
        return 1;
    }
    if (op == 8u) {
        if (n < 2u || a[1] >= NTRK) {
            ed_b(8u);
            ed_b(127u);
            return 1;
        }
        {
            uint32_t ti = a[1];
            ed_b(8u);
            ed_b(ti);
            ed_b(cap.state[ti]);
            ed_b(cap.len_idx[ti]);
            ed_b(cap.quant[ti]);
            ed_b(cap.rn[ti] > 127u ? 127u : cap.rn[ti]);
            ed_b(cap.ln[ti] > 127u ? 127u : cap.ln[ti]);
        }
        return 1;
    }
    if (op == 9u) {
        uint32_t ti = n >= 2u ? a[1] : 255u;
        uint32_t sub = n >= 3u ? a[2] : 255u;
        uint32_t val = n >= 4u ? a[3] : 0u;
        uint32_t rc = (ti >= NTRK || sub > 4u) ? 1u : 0u;
        if (!rc) {
            switch (sub) {
            case 0u:
                if (!cap_rec(ti))
                    rc = 2u;
                break;
            case 1u:
                cap_toggle(ti);
                break;
            case 2u:
                cap_wipe(ti);
                break;
            case 3u:
                if (val > 5u) rc = 1u;
                else cap.len_idx[ti] = (uint8_t)val;
                break;
            default:
                if (val > 5u) rc = 1u;
                else cap_set_quant(ti, val);
                break;
            }
            ui.force = 1;
        }
        ed_b(9u);
        ed_b(rc);
        ed_b(ti < NTRK ? cap.state[ti] : 0u);
        ed_b(ti < NTRK ? (cap.ln[ti] > 127u ? 127u : cap.ln[ti]) : 0u);
        return 1;
    }
    if (op == 10u) {
        uint32_t ti = n >= 2u ? a[1] : 255u;
        uint32_t ei = n >= 3u ? a[2] : 255u;
        if (ei < NENGINES)
            ei = ul_engine_resolve_alias((uint8_t)ei);
        uint32_t rc = (ti >= NTRK || ei >= NENGINES || !eng_ok(ei)) ? 1u : 0u;
        if (!rc)
            preset_load_init_of(&trk[ti], ei);
        ed_b(10u);
        ed_b(rc);
        ed_b(ti < NTRK ? ti : 0u);
        ed_b(ei < NENGINES ? ei : 0u);
        return 1;
    }
    if (op == 11u) {
        uint32_t ei = n >= 2u ? a[1] : 255u;
        if (ei >= NENGINES || !eng_ok(ei)) {
            ed_b(11u);
            ed_b(127u);
            return 1;
        }
        {
            const engine_t *en = ENGINES[ei];
            const char *ab = eng_abbr(en->name);
            const char *cs = ei < NELEM(PRESET_CAT) && PRESET_CAT[ei] ? PRESET_CAT[ei] : "";
            uint32_t alen = str_len(ab), clen = str_len(cs);
            uint32_t cat_ok = (clen >= en->npresets) ? 1u : 0u;
            uint32_t init_cnt = 0u, r;
            for (r = 0; r < NENG_SHOWN; r++) {
                uint32_t e2 = eng_vis(r);
                init_cnt += eng_init_extra(e2) + (eng_has_native_init(e2) ? 1u : 0u);
            }
            ed_b(11u);
            ed_b(ei);
            ed_b(en->npresets > 127u ? 127u : en->npresets);
            ed_b(alen > 127u ? 127u : alen);
            ed_b(cat_ok);
            ed_b(init_cnt > 127u ? 127u : init_cnt);
        }
        return 1;
    }
    if (op == 12u) {
        parts_normalize();
        ed_b(12u);
        ed_b((uint32_t)parts_mode());
        ed_b((uint32_t)(clamp(song.g[G_INFO], -36, 36) + 36));
        ed_b(parts_off_mask() & 0x7Fu);
        ed_b(parts_lyr_mask() & 0x7Fu);
        ed_b(parts_spl_lo() & 0x7Fu);
        ed_b(parts_spl_hi() & 0x7Fu);
        return 1;
    }
    if (op == 13u) {
        uint32_t all7 = parts_all_mask() & 0x7Fu;
        uint32_t rc = (n < 7u || a[1] >= PT_N || a[2] > 72u || a[3] > all7 ||
                       parts_popN(a[3]) >= NTRK || a[4] > all7 || a[5] > all7 || a[6] > all7) ? 1u : 0u;
        if (!rc) {
            uint32_t prev_off = parts_off_mask(), ti;
            song.g[G_SYNC] = (int16_t)a[1];
            song.g[G_INFO] = (int16_t)((int32_t)a[2] - 36);
            parts_write(a[3], a[4], a[5], a[6]);
            for (ti = 0; ti < NTRK; ti++)
                if (((a[3] >> ti) & 1u) && !((prev_off >> ti) & 1u))
                    part_silence_track(ti);
            ui.force = 1;
        }
        ed_b(13u);
        ed_b(rc);
        return 1;
    }
    if (op == 14u) {
        ed_b(14u);
        ed_b(ul_curve_pro ? 1u : 0u);
        return 1;
    }
    if (op == 15u) {
        uint32_t rc = (n < 2u || a[1] > 1u) ? 1u : 0u;
        if (!rc) {
            ui_ul_prefs = (uint8_t)(a[1] ? (ui_ul_prefs & ~UL_PREF_STOCK) : (ui_ul_prefs | UL_PREF_STOCK));
            ul_curve_pro = a[1];
            ui.force = 1;
        }
        ed_b(15u);
        ed_b(rc);
        return 1;
    }
    if (op == 16u) {
        uint32_t k;
        ed_b(16u);
        ed_b(fs1.ready);
        ed_b(fs1.available);
        ed_b(fs1.job);
        ed_b(fs1.kind);
        for (k = 0; k < FS1_KIND_N; k++)
            ed_b(fs1.count[k] > 127u ? 127u : fs1.count[k]);
        return 1;
    }
    if (op == 17u) {
        char nm[FS1_NAME_LEN];
        uint32_t j = 0;
        if (n >= 2u && a[1] < FS1_KIND_N) {
            for (j = 0; j + 2u < n && j < FS1_NAME_LEN - 1u; j++)
                nm[j] = (char)a[j + 2u];
            nm[j] = 0;
            {
                int rc = fs1_save_named(a[1], j ? nm : 0);
                ed_b(17u);
                ed_b(rc > 0 ? 0u : 1u);
                return 1;
            }
        }
        ed_b(17u);
        ed_b(2u);
        return 1;
    }
    if (op == 18u) {
        char nm[FS1_NAME_LEN];
        uint32_t j = 0;
        if (n >= 3u && a[1] < FS1_KIND_N) {
            for (j = 0; j + 2u < n && j < FS1_NAME_LEN - 1u; j++)
                nm[j] = (char)a[j + 2u];
            nm[j] = 0;
            {
                int rc = fs1_start_read(a[1], nm, fs1_on_read_done);
                ed_b(18u);
                ed_b(rc > 0 ? 0u : 1u);
                return 1;
            }
        }
        ed_b(18u);
        ed_b(2u);
        return 1;
    }
    if (op == 19u) {
        uint32_t k = (n >= 2u && a[1] < FS1_KIND_N) ? a[1] : fs1.kind;
        int rc = fs1_start_list(k);
        ed_b(19u);
        ed_b(rc > 0 ? 0u : 1u);
        ed_b(fs1.count[k]);
        return 1;
    }
    if (op == 20u) {
        uint32_t ti = (n >= 2u ? a[1] : song.sel) % NTRK;
        ul_ins2_cfg_t *c2 = &ul_ext.ins2[ti];
        if (n >= 7u) {
            c2->type = a[2] < IT_N ? a[2] : 0u;
            c2->a = a[3] <= 127u ? a[3] : 127u;
            c2->b = a[4] <= 127u ? a[4] : 127u;
            c2->c = a[5] <= 127u ? a[5] : 127u;
            c2->mix = a[6] <= 127u ? a[6] : 127u;
            ui.force = 1;
        }
        ed_b(20u);
        ed_b(ti);
        ed_b(c2->type);
        ed_b(c2->a);
        ed_b(c2->b);
        ed_b(c2->c);
        ed_b(c2->mix);
        return 1;
    }
    if (op == 21u) {
        if (n >= 2u) {
            uint32_t off = a[1] != 0u;
            ui_ul_prefs = (uint8_t)(off ? (ui_ul_prefs | UL_PREF_FX_OFF) : (ui_ul_prefs & ~UL_PREF_FX_OFF));
            fx_all_off = (uint8_t)off;
            ui.force = 1;
        }
        ed_b(21u);
        ed_b(fx_all_off ? 1u : 0u);
        return 1;
    }
    if (op == 22u) {
        uint32_t sub = n >= 2u ? a[1] : 0u;
        if (sub == 1u && n >= 5u) {
            uint32_t b = (uint32_t)a[2] | ((uint32_t)a[3] << 7);
            uint32_t pos = a[4] <= 100u ? a[4] : 100u;
            mph_set(b, pos);
            ui.force = 1;
        } else if (sub == 2u && n >= 3u) {
            ui.mph_amt = (uint8_t)clamp((int32_t)a[2], 1, 127);
            mph_mutate();
            ui.force = 1;
        }
        ed_b(22u);
        ed_b(ui.mph_b & 0x7Fu);
        ed_b(ui.mph_b >> 7);
        ed_b(ui.mph_pos);
        ed_b(ui.mph_amt ? ui.mph_amt : 40u);
        return 1;
    }
    if (op == 23u) {
        uint32_t ti = (n >= 2u ? a[1] : song.sel) % NTRK;
        if (n >= 5u) {
            ul_ext.cmem[ti][0] = a[2] < 32u ? a[2] : 31u;
            ul_ext.cmem[ti][1] = a[3] < 32u ? a[3] : 31u;
            ul_ext.cmem[ti][2] = a[4] < 32u ? a[4] : 31u;
            if (n >= 6u && a[5])
                trk[ti].p[P_CHRD] = CH_MEM;
            ui.force = 1;
        }
        ed_b(23u);
        ed_b(ti);
        ed_b(ul_ext.cmem[ti][0]);
        ed_b(ul_ext.cmem[ti][1]);
        ed_b(ul_ext.cmem[ti][2]);
        ed_b((uint32_t)trk[ti].p[P_CHRD]);
        return 1;
    }
    if (op == 24u) {
        uint32_t i, h = 2166136261u, nz = 0;
        if (n >= 2u) {
            ui_ul_g3d = a[1] < 13u ? a[1] : 0u;
            ui.force = 1;
        }
        if (ui_ul_g3d) {
            uint32_t k = g3_kind();
            cv_begin(240, graph_h(), T_BG);
            cv_rrect(3, 0, 234, graph_h(), 5, T_SURF, T_BG);
            cv_bg = T_SURF;
            if (k && k != G3_TRACKS)
                g3_draw(k);
            for (i = 0; i < 240u * (uint32_t)graph_h(); i++) {
                uint16_t px = cv_px[i];
                if (px != swap16(T_SURF) && px != swap16(T_BG))
                    nz++;
                h = (h ^ px) * 16777619u;
            }
        }
        ed_b(24u);
        ed_b(ui_ul_g3d);
        ed_b(g3_kind());
        ed_b(g3_style());
        ed_b(nz ? 1u : 0u);
        ed_b(h & 0x7Fu);
        ed_b((h >> 7) & 0x7Fu);
        ed_b((h >> 14) & 0x7Fu);
        ed_b((h >> 21) & 0x7Fu);
        return 1;
    }
    if (op == 25u) { /* GET/SET DUELL Voice Chain: [25, subop(0=get,1=set), trk, sub_lvl, sub_w, sub_oct, sub_harm, f2_ty, f2_cut, f2_res, f2_drv, f2_rte, f2_bld+64, f2_lnk, f2_env+64, f2_ktr, drift, trim+64, cyc_m, cyc_r, cyc_f, cyc_c+64, cyc_s] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_duell_trk_t *d = &ul_ext.duell[ti];
        if (sub == 1u && n >= 23u) {
            d->sub_lvl = a[3] & 127u;
            d->sub_wave = a[4] & 3u;
            d->sub_oct = a[5] <= 2u ? a[5] : 2u;
            d->sub_harm = a[6] & 127u;
            d->f2_type = a[7] < F2_N ? a[7] : 0u;
            duell_f2_cut_set(d, (int32_t)(a[8] & 127u));
            d->f2_res = a[9] & 127u;
            d->f2_drv = a[10] & 127u;
            d->f2_route = a[11] & 1u;
            d->f2_blend = (int8_t)(clamp((int32_t)a[12] - 64, -64, 63) - 63);
            d->f2_link = (uint8_t)(a[13] % F2L_N);
            d->f2_env = (int8_t)clamp((int32_t)a[14] - 64, -64, 63);
            d->f2_ktrk = a[15] & 127u;
            d->drift = a[16] & 127u;
            duell_trim_set(d, (int32_t)(a[17] & 127u));
            d->cyc_mode = a[18] & 1u;
            duell_cyc_rise_set(d, (int32_t)(a[19] & 127u));
            duell_cyc_fall_set(d, (int32_t)(a[20] & 127u));
            d->cyc_curve = (int8_t)clamp((int32_t)a[21] - 64, -64, 63);
            d->cyc_sync = a[22] & 1u;
            ui.force = 1;
        }
        ed_b(25u);
        ed_b(ti);
        ed_b(d->sub_lvl); ed_b(d->sub_wave); ed_b(d->sub_oct); ed_b(d->sub_harm);
        ed_b(d->f2_type); ed_b((uint32_t)duell_f2_cut_get(d)); ed_b(d->f2_res); ed_b(d->f2_drv);
        ed_b(d->f2_route); ed_b((uint32_t)(63 + (int32_t)d->f2_blend + 64)); ed_b(d->f2_link); ed_b((uint32_t)((int32_t)d->f2_env + 64));
        ed_b(d->f2_ktrk); ed_b(d->drift); ed_b((uint32_t)duell_trim_get(d));
        ed_b(d->cyc_mode); ed_b((uint32_t)duell_cyc_rise_get(d)); ed_b((uint32_t)duell_cyc_fall_get(d));
        ed_b((uint32_t)((int32_t)d->cyc_curve + 64)); ed_b(d->cyc_sync);
        return 1;
    }
    if (op == 26u) { /* GET/SET DUELL FX/Perf: [26, sub(0=get,1=set), bbd_on, bbd_hiss, rev_lc, warm, bmono, dk_src, dk_ch, dk_not, dly_ev, xfade, duel, wild] */
        if (n >= 2u && a[1] == 1u && n >= 14u) {
            ul_ext.bbd_on = a[2] & 1u;
            ul_ext.bbd_hiss = a[3] & 1u;
            ul_ext.rev_locut = a[4] & 127u;
            ul_ext.warm_amt = a[5] <= 100u ? a[5] : 100u;
            ul_ext.bass_mono = a[6] <= 100u ? a[6] : 100u;
            ul_ext.duck_src = a[7] & 3u;
            ul_ext.duck_ch = a[8] <= 16u ? a[8] : 16u;
            ul_ext.duck_note = a[9] <= 128u ? a[9] : 128u;
            ul_ext.dly_ev = a[10] <= 2u ? a[10] : 2u;
            ul_ext.lyr_xfade = a[11] <= 100u ? a[11] : 100u;
            ul_ext.parts_duel = a[12] & 1u;
            ul_ext.mph_wild = a[13] & 1u;
            ui.force = 1;
        }
        ed_b(26u);
        ed_b(ul_ext.bbd_on); ed_b(ul_ext.bbd_hiss); ed_b(ul_ext.rev_locut); ed_b(ul_ext.warm_amt);
        ed_b(ul_ext.bass_mono); ed_b(ul_ext.duck_src); ed_b(ul_ext.duck_ch); ed_b(ul_ext.duck_note);
        ed_b(ul_ext.dly_ev); ed_b(ul_ext.lyr_xfade); ed_b(ul_ext.parts_duel); ed_b(ul_ext.mph_wild);
        return 1;
    }
    if (op == 27u) { /* GET/SET DUELL 8 Macros: [27, sub(0=get,1=set,2=reset), trk, lo0..4, hi0..4 (, lo5..7, hi5..7)] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        uint32_t k, hi = 0, hi2 = 0;
        if (sub == 1u && n >= 9u) {
            uint32_t hm = a[8];
            for (k = 0; k < 5u; k++) {
                int32_t u = (int32_t)(a[3u + k] & 0x7Fu) | (int32_t)(((hm >> k) & 1u) << 7);
                ul_mac_v[ti][k] = (int8_t)clamp(u - 100, -100, 100);
            }
            if (n >= 13u) {
                uint32_t hm2 = a[12];
                for (k = 0; k < 3u; k++) {
                    int32_t u = (int32_t)(a[9u + k] & 0x7Fu) | (int32_t)(((hm2 >> k) & 1u) << 7);
                    ul_mac_v[ti][5u + k] = (int8_t)clamp(u - 100, -100, 100);
                }
            }
            ui.force = 1;
        } else if (sub == 2u) {
            ul_duell_reset_macros(ti);
            ui.force = 1;
        }
        ed_b(27u);
        ed_b(ti);
        for (k = 0; k < 5u; k++) {
            uint32_t u = (uint32_t)((int32_t)ul_mac_v[ti][k] + 100);
            ed_b(u & 0x7Fu);
            if (u & 0x80u) hi |= 1u << k;
        }
        ed_b(hi);
        for (k = 0; k < 3u; k++) {
            uint32_t u = (uint32_t)((int32_t)ul_mac_v[ti][5u + k] + 100);
            ed_b(u & 0x7Fu);
            if (u & 0x80u) hi2 |= 1u << k;
        }
        ed_b(hi2);
        return 1;
    }
    if (op == 28u) { /* STOP ALL FX Tail Flush trigger [28] -> [28, 1] */
        fx_flush_req = 1u;
        ul_lmid_stop();
        transport_req = 2u;
        ed_b(28u);
        ed_b(1u);
        return 1;
    }
    if (op == 29u) { /* DWAVE user harmonic wavetable inspect/load: [29, sub(0=get,1=set_harm), slot(0..2), harm0..15] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t slot = (n >= 3u ? a[2] : 0u) % DWV_NU;
        if (sub == 1u && n >= 19u) {
            dwv_wt_obj_t obj;
            uint32_t f, i;
            memset(&obj, 0, sizeof obj);
            obj.ver = DWV_WT_VER;
            obj.nf = DWV_F;
            obj.nh = DWV_H;
            str_cpy(obj.name, "USRWT", sizeof obj.name);
            for (f = 0; f < DWV_F; f++)
                for (i = 0; i < 16u; i++)
                    obj.amp[f * DWV_H + i] = (uint8_t)clamp((int32_t)(a[3u + i] & 127u) * 2, 0, 255);
            dwv_set_user_wt(slot, (const uint8_t *)&obj, (uint32_t)sizeof obj);
        }
        ed_b(29u);
        ed_b(slot);
        ed_b((dwv_used >> slot) & 1u);
        ed_b(DWV_NTF + DWV_NU);
        return 1;
    }
    if (op == 30u) { /* GET/SET FuMi-1 Global Tuning: [30, sub(0=get,1=set), temper(0..3), depth_lo7, depth_hi1, a4_hz-430, u0+50..u11+50] */
        uint32_t sub = n >= 2u ? a[1] : 0u, k;
        if (sub == 1u && n >= 6u) {
            ul_ext.fumi_temper = (uint8_t)(a[2] % FUMI_TN_N);
            fumi_depth_set((int32_t)(a[3] & 127u) | ((int32_t)(a[4] & 1u) << 7));
            fumi_a4_set(430 + clamp((int32_t)(a[5] & 127u), 0, 15));
            for (k = 0; k < 12u && 6u + k < n; k++)
                ul_ext.fumi_user_cents[k] = (int8_t)clamp((int32_t)(a[6u + k] & 127u) - 50, -50, 50);
            ui.force = 1;
        }
        int32_t dp = fumi_depth_pct();
        ed_b(30u);
        ed_b(ul_ext.fumi_temper % FUMI_TN_N);
        ed_b((uint32_t)dp & 127u);
        ed_b(((uint32_t)dp >> 7) & 1u);
        ed_b((uint32_t)(fumi_a4_hz() - 430));
        for (k = 0; k < 12u; k++)
            ed_b((uint32_t)(clamp((int32_t)ul_ext.fumi_user_cents[k] + 50, 0, 100)));
        return 1;
    }
    if (op == 31u) { /* GET/SET FuMi-1 Per-Track Art/Trill: [31, sub(0=get,1=set), trk, yoin, hikiiro, atooshi, oshide, b_tgt, b_time_ms/2-10, pair, ta, jit, oro] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t trk_i = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_fumi_trk_t *ft = &ul_ext.fumi[trk_i];
        if (sub == 1u && n >= 13u) {
            ft->yoin = (uint8_t)clamp((int32_t)(a[3] & 127u), 0, 100);
            ft->hikiiro = (uint8_t)clamp((int32_t)(a[4] & 127u), 0, 100);
            ft->atooshi = (uint8_t)clamp((int32_t)(a[5] & 127u), 0, 100);
            ft->oshide = (uint8_t)clamp((int32_t)(a[6] & 127u), 0, 127);
            ft->bend_tgt = (uint8_t)(a[7] % FUMI_BT_N);
            int32_t bms = clamp((int32_t)(a[8] & 127u) * 2 + 20, 20, 274);
            ft->bend_time = (bms == 90) ? 0u : (uint8_t)((bms - 20) / 2);
            ft->pair_gap = (uint8_t)clamp((int32_t)(a[9] & 127u), 30, 50);
            ft->ta_lvl = (uint8_t)clamp((int32_t)(a[10] & 127u), 30, 100);
            ft->jitter = (uint8_t)(clamp((int32_t)(a[11] & 127u), 0, 20) + 1);
            ft->oro_len = (uint8_t)(a[12] % FUMI_ORO_N);
            ui.force = 1;
        }
        ed_b(31u);
        ed_b(trk_i);
        ed_b(ft->yoin);
        ed_b(ft->hikiiro);
        ed_b(ft->atooshi);
        ed_b(ft->oshide);
        ed_b(ft->bend_tgt % FUMI_BT_N);
        ed_b((uint32_t)((fumi_bend_time_ms(ft) - 20) / 2));
        ed_b((uint32_t)fumi_pair_gap(ft));
        ed_b((uint32_t)fumi_ta_lvl(ft));
        ed_b((uint32_t)fumi_jitter_pct(ft));
        ed_b(ft->oro_len % FUMI_ORO_N);
        return 1;
    }
    if (op == 32u) { /* Trigger FuMi-1 Sprung Hermite S-Curve Bend: [32, trk, dir_up(0/1), down(0/1), flick(0/1)] */
        uint32_t trk_i = (n >= 2u ? a[1] : song.sel) % NTRK;
        int dir_up = n >= 3u ? (a[2] != 0u) : 1;
        int down = n >= 4u ? (a[3] != 0u) : 1;
        int flick = n >= 5u ? (a[4] != 0u) : 0;
        fumi_bend_trigger(trk_i, dir_up, down, flick);
        ed_b(32u);
        ed_b(trk_i);
        ed_b((uint32_t)dir_up);
        ed_b((uint32_t)down);
        ed_b((uint32_t)flick);
        return 1;
    }
    if (op == 33u) { /* GET/SET Skiff Step Ext: [33, sub, trk, step_lo7, step_hi3, ties, flam, nudge64+32, dir, rec_feel] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t trk_i = (n >= 3u ? a[2] : song.sel) % NTRK;
        uint32_t st_i = (n >= 5u ? ((uint32_t)(a[3] & 127u) | ((uint32_t)(a[4] & 7u) << 7)) : ui.cursor) % NSTEP;
        step_t *s = &trk[trk_i].step[st_i];
        if (sub == 1u && n >= 8u) {
            sk_step_set_ties(trk_i, st_i, a[5] & 15u);
            sk_step_set_flam(trk_i, st_i, a[6] != 0u);
            sk_step_set_nudge64(trk_i, st_i, s, (int32_t)(a[7] & 63u) - 32);
            if (n >= 9u) ul_ext.sk[trk_i].dir = (uint8_t)(a[8] % DIR_N);
            if (n >= 10u) ul_ext.sk_rec_feel = a[9] != 0u;
            ui.force = 1;
        }
        int32_t n64 = sk_step_nudge64(trk_i, st_i, s);
        ed_b(33u);
        ed_b(trk_i);
        ed_b(st_i & 127u);
        ed_b((st_i >> 7) & 7u);
        ed_b((uint32_t)sk_step[trk_i][st_i] & SK_TIE_MASK);
        ed_b(sk_step_flam(trk_i, st_i));
        ed_b((uint32_t)(n64 + 32) & 63u);
        ed_b(ul_ext.sk[trk_i].dir % DIR_N);
        ed_b(ul_ext.sk_rec_feel != 0u);
        ed_b(trk[trk_i].seq_idx & 127u);
        ed_b((trk[trk_i].seq_idx >> 7) & 3u);
        return 1;
    }
    if (op == 34u) { /* GET/SET Skiff Track Cfg: [34, sub, trk, dir, strum, strum_dir, fol_src, fol_map, fol_root+12, eg2_a..r, thr_ret] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t trk_i = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_skiff_trk_t *sk = &ul_ext.sk[trk_i];
        if (sub == 1u && n >= 14u) {
            sk->dir = (uint8_t)(a[3] % DIR_N);
            sk->strum = (uint8_t)clamp((int32_t)(a[4] & 127u), 0, 100);
            sk->strum_dir = (uint8_t)(a[5] % STRUM_N);
            sk->fol_src = (uint8_t)(a[6] <= NTRK ? a[6] : 0u);
            sk->fol_map = (uint8_t)(a[7] % FOL_N);
            sk->fol_root = (int8_t)clamp((int32_t)(a[8] & 127u) - 12, -12, 12);
            sk->eg2_atk = (uint8_t)(a[9] & 127u);
            sk->eg2_dec = (uint8_t)(a[10] & 127u);
            sk->eg2_sus = (uint8_t)(a[11] & 127u);
            sk->eg2_rel = (uint8_t)(a[12] & 127u);
            sk->thr_ret = (uint8_t)(a[13] % THR_N);
            ui.force = 1;
        }
        ed_b(34u);
        ed_b(trk_i);
        ed_b(sk->dir % DIR_N);
        ed_b(sk->strum);
        ed_b(sk->strum_dir % STRUM_N);
        ed_b(sk->fol_src);
        ed_b(sk->fol_map % FOL_N);
        ed_b((uint32_t)((int32_t)sk->fol_root + 12));
        ed_b(sk->eg2_atk);
        ed_b(sk->eg2_dec);
        ed_b(sk->eg2_sus);
        ed_b(sk->eg2_rel);
        ed_b(sk->thr_ret % THR_N);
        return 1;
    }
    if (op == 35u) { /* GET/SET Drum Lane Mix: [35, sub, trk, lane, pan+63, tune+24, decay+64, usr_role (, choke_grp)] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t trk_i = (n >= 3u ? a[2] : song.sel) % NTRK;
        uint32_t ln = (n >= 4u ? a[3] : 0u) & 7u;
        ul_skiff_trk_t *sk = &ul_ext.sk[trk_i];
        if (sub == 1u && n >= 8u) {
            sk->dlane_pan[ln] = (int8_t)clamp((int32_t)(a[4] & 127u) - 63, -63, 63);
            sk->dlane_tune[ln] = (int8_t)clamp((int32_t)(a[5] & 127u) - 24, -24, 24);
            sk->dlane_decay[ln] = (int8_t)clamp((int32_t)(a[6] & 127u) - 64, -64, 63);
            ul_ext.sk_usr_kit[ln] = (uint8_t)(a[7] <= DVT_COUNT ? a[7] : 0u);
            if (n >= 9u)
                sk->dlane_choke[ln] = (uint8_t)(a[8] <= 4u ? a[8] : 0u);
            ui.force = 1;
        }
        ed_b(35u);
        ed_b(trk_i);
        ed_b(ln);
        ed_b((uint32_t)((int32_t)sk->dlane_pan[ln] + 63));
        ed_b((uint32_t)((int32_t)sk->dlane_tune[ln] + 24));
        ed_b((uint32_t)((int32_t)sk->dlane_decay[ln] + 64));
        ed_b(ul_ext.sk_usr_kit[ln]);
        ed_b(sk->dlane_choke[ln] & 7u);
        return 1;
    }
    if (op == 36u) { /* FREE TAKE: [36, act(0=inspect,1=push,2=analyze,3=commit,4=clear), ...] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        if (act == 4u) {
            sk_take_clear();
        } else if (act == 1u && n >= 8u) {
            uint32_t ti = a[2] % NTRK, nt = a[3] & 127u, vl = a[4] & 127u, on = a[5] != 0u;
            uint32_t dt_ms = ((uint32_t)(a[6] & 127u) << 7) | (a[7] & 127u);
            sk_take_samp_acc += dt_ms * 441u / 10u;
            sk_take_record_ev(ti, nt, vl, on);
        } else if (act == 2u) {
            uint32_t bpm = 120u, bars = 1u; int32_t off = 0;
            sk_take_analyze(&bpm, &off, &bars);
        } else if (act == 3u && n >= 4u) {
            uint32_t ti = a[2] % NTRK;
            int keep_feel = a[3] != 0u;
            uint32_t bpm = sk_free_bpm ? sk_free_bpm : 120u, bars = sk_free_bars ? sk_free_bars : 1u;
            int32_t off = sk_free_off_samp;
            if (n >= 6u) bpm = ((uint32_t)(a[4] & 127u) << 7) | (a[5] & 127u);
            uint32_t wr = sk_take_commit(ti, bpm, off, bars, keep_feel);
            ed_b(36u); ed_b(wr & 127u); ed_b(bpm & 127u); ed_b((bpm >> 7) & 3u);
            ed_b((uint32_t)trk[ti].p[P_SLEN] & 127u); ed_b(((uint32_t)trk[ti].p[P_SLEN] >> 7) & 15u);
            return 1;
        }
        ed_b(36u);
        ed_b(sk_take_cnt & 127u);
        ed_b(sk_free_bpm & 127u);
        ed_b((sk_free_bpm >> 7) & 3u);
        ed_b(sk_free_bars & 127u);
        return 1;
    }
    if (op == 37u) { /* THROW, PERFORM extra & v5.33 Beatmaking/MC (act 0..10) */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t trk_i = (n >= 3u ? a[2] : song.sel) % NTRK;
        if (act == 1u && n >= 5u) sk_throw_add(trk_i, a[3] & 3u, (int32_t)(a[4] & 127u) - 64);
        else if (act == 2u) sk_throw_release();
        else if (act == 3u && n >= 4u) {
            if (a[2]) perf_held |= PF_BIT(PF_GATE); else perf_held &= ~PF_BIT(PF_GATE);
            if (a[3]) perf_held |= PF_BIT(PF_DUB);  else perf_held &= ~PF_BIT(PF_DUB);
        }
#if FELUCCA_UNLEASHED
        else if (act == 4u) { /* Note Repeat: [37, 4, trk, rate(0..8), vel(0..127), note(0..127), gate(0/1)] */
            if (n >= 4u) ul_nr_set_rate((uint8_t)a[3]);
            if (n >= 7u) {
                if (a[6]) ul_nr_pad_event((uint8_t)trk_i, (uint8_t)(a[5] & 127u), (uint8_t)(a[4] & 127u), 1u);
                else      ul_nr_pad_event((uint8_t)trk_i, (uint8_t)(a[5] & 127u), 0u, 0u);
            } else if (n >= 5u) {
                ul_nr_set_live_vel((uint8_t)(a[4] & 127u));
            }
            ed_b(37u); ed_b(4u); ed_b(trk_i); ed_b(ul_nr_state.rate & 127u);
            ed_b(ul_nr_state.vel & 127u); ed_b(ul_nr_state.note & 127u); ed_b(ul_nr_state.held & 1u);
            return 1;
        }
        else if (act == 5u) { /* Groove Template: [37, 5, trk, tpl(0..7), amt(0..100)] */
            if (n >= 4u) {
                uint32_t tpl = a[3] < UL_GRV_COUNT ? a[3] : 0u;
                uint32_t amt = n >= 5u ? (a[4] > 100u ? 100u : a[4]) : 100u;
                const ul_groove_def_t *g = &UL_GROOVE_DEFS[tpl];
                load_begin(&trk[trk_i], UNDO_PAT);
                trk[trk_i].p[P_SSWING] = (int16_t)((g->swing_pct * (int32_t)amt) / 100);
                trk[trk_i].p[P_SQNT] = 0; /* v5.35: enable micro-timing so Groove Template nudges actually play */
                uint32_t sl = (uint32_t)clamp(trk[trk_i].p[P_SLEN], 1, NSTEP);
                for (uint32_t si = 0u; si < sl; si++) {
                    step_t *st_s = &trk[trk_i].step[si];
                    sk_step_set_nudge64(trk_i, si, st_s, (int32_t)((g->nudge16[si & 15u] * (int32_t)amt) / 100));
                }
                load_end(&trk[trk_i]);
                ui.force = 1;
            }
            ed_b(37u); ed_b(5u); ed_b(trk_i); ed_b((uint32_t)clamp(trk[trk_i].p[P_SSWING], 0, 127));
            return 1;
        }
        else if (act == 6u) { /* SLICE per-pad cfg: [37, 6, trk, slice(0..31), pitch_p24(0..48), gain(0..127), rev(0/1), choke(0..4), timelock(0/1)] */
            slc_scfg_ensure();
            uint32_t sl = n >= 4u ? (a[3] & 31u) : 0u;
            if (n >= 9u) {
                slc_scfg[trk_i][sl].pitch_st  = (int8_t)clamp((int32_t)a[4] - 24, -24, 24);
                slc_scfg[trk_i][sl].gain      = (uint8_t)(a[5] & 127u);
                slc_scfg[trk_i][sl].rev       = (uint8_t)(a[6] ? 1u : 0u);
                slc_scfg[trk_i][sl].choke_grp = (uint8_t)(a[7] <= 4u ? a[7] : 0u);
                slc_timelock[trk_i]           = (uint8_t)(a[8] ? 1u : 0u);
                ui.force = 1;
            }
            ed_b(37u); ed_b(6u); ed_b(trk_i); ed_b(sl);
            ed_b((uint32_t)clamp((int32_t)slc_scfg[trk_i][sl].pitch_st + 24, 0, 48));
            ed_b(slc_scfg[trk_i][sl].gain & 127u);
            ed_b(slc_scfg[trk_i][sl].rev & 1u);
            ed_b(slc_scfg[trk_i][sl].choke_grp & 7u);
            ed_b(slc_timelock[trk_i] & 1u);
            return 1;
        }
        else if (act == 7u) { /* SLICE Lazy Chop: [37, 7, trk, cmd(0=disarm, 1=arm, 2=tap)] */
            uint32_t cmd = n >= 4u ? a[3] : 0u;
            int res = 0;
            if (cmd == 0u)      slc_lazy_chop_arm(trk_i, 0u);
            else if (cmd == 1u) slc_lazy_chop_arm(trk_i, 1u);
            else if (cmd == 2u) res = slc_lazy_chop_tap(trk_i);
            ed_b(37u); ed_b(7u); ed_b(trk_i); ed_b(slc_lazy_armed[trk_i] & 1u);
            ed_b((uint32_t)(res > 0 ? (res & 127) : 0));
            return 1;
        }
        else if (act == 8u) { /* Live MC Bus: [37, 8, en, htune_on, htune_retune, throw_on, gate_thr, comp_amt, (opt) gain, (opt) deess] */
            if (n >= 8u) {
                ul_mic_bus.enabled      = (uint8_t)(a[2] ? 1u : 0u);
                ul_mic_bus.htune_mix    = (uint8_t)(a[3] ? 127u : 0u);
                ul_mic_bus.htune_retune = (uint8_t)(a[4] & 127u);
                ul_mic_bus.throw_amt    = (uint8_t)(a[5] ? 127u : 0u);
                ul_mic_bus.gate_thr     = (uint8_t)(a[6] & 127u);
                ul_mic_bus.comp         = (uint8_t)(a[7] & 127u);
                if (n >= 9u) ul_mic_bus.gain  = (uint8_t)(a[8] & 127u);
                else if (ul_mic_bus.gain == 0u) ul_mic_bus.gain = 72u;
                if (n >= 10u) ul_mic_bus.deess = (uint8_t)(a[9] & 127u);
                ui.force = 1;
            }
            ed_b(37u); ed_b(8u); ed_b(ul_mic_bus.enabled & 1u);
            ed_b(ul_mic_bus.htune_mix ? 1u : 0u);
            ed_b(ul_mic_bus.htune_retune & 127u);
            ed_b(ul_mic_bus.throw_amt ? 1u : 0u);
            ed_b(ul_mic_bus.gate_thr & 127u);
            ed_b(ul_mic_bus.comp & 127u);
            ed_b(ul_mic_bus.gain & 127u);
            ed_b(ul_mic_bus.deess & 127u);
            return 1;
        }
        else if (act == 9u) { /* Master Vinyl Sim + Ducking: [37, 9, vinyl_on, vinyl_amt, duck_rel, bypass_lo7, bypass_hi1] */
            if (n >= 7u) {
                ul_vinyl_on         = (uint8_t)(a[2] ? 1u : 0u);
                ul_vinyl_amt        = (uint8_t)(a[3] & 127u);
                ul_duck_rel         = (uint8_t)(a[4] & 127u);
                ul_duck_bypass_mask = (uint8_t)((a[5] & 0x7Fu) | ((a[6] & 1u) << 7));
                ui.force = 1;
            }
            ed_b(37u); ed_b(9u); ed_b(ul_vinyl_on & 1u); ed_b(ul_vinyl_amt & 127u);
            ed_b(ul_duck_rel & 127u); ed_b(ul_duck_bypass_mask & 0x7Fu); ed_b((ul_duck_bypass_mask >> 7) & 1u);
            return 1;
        }
        else if (act == 10u) { /* Perform PF_DJFX / PF_BRAKE: [37, 10, djfx_on, brake_on] */
            if (n >= 4u) {
                if (a[2]) perf_held |= PF_BIT(PF_DJFX);  else perf_held &= ~PF_BIT(PF_DJFX);
                if (a[3]) perf_held |= PF_BIT(PF_BRAKE); else perf_held &= ~PF_BIT(PF_BRAKE);
            }
            ed_b(37u); ed_b(10u);
            ed_b((perf_held & PF_BIT(PF_DJFX)) != 0u);
            ed_b((perf_held & PF_BIT(PF_BRAKE)) != 0u);
            return 1;
        }
#endif
        ed_b(37u);
        ed_b(trk_i);
        ed_b((uint32_t)clamp(sk_thr_off[trk_i][0] + 64, 0, 127));
        ed_b((uint32_t)clamp(sk_thr_off[trk_i][1] + 64, 0, 127));
        ed_b(sk_thr_rel[trk_i]);
        ed_b((perf_held & PF_BIT(PF_GATE)) != 0u);
        ed_b((perf_held & PF_BIT(PF_DUB)) != 0u);
        return 1;
    }
    if (op == 38u) { /* SONG SND override: [38, sub, row, trk, on, eng, preset, global_on] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t row = (n >= 3u ? a[2] : 0u) % CHAIN_ROWS;
        uint32_t trk_i = (n >= 4u ? a[3] : 0u) % NTRK;
        sk_song_snd_t *ss = &sk_song_snd[row][trk_i];
        if (sub == 1u && n >= 8u) {
            ss->on = a[4] != 0u;
            ss->engine = ul_engine_resolve_alias((uint8_t)(a[5] % NENGINES));
            ss->preset = a[6] & 127u;
            ul_ext.sk_song_snd_on = a[7] != 0u;
            ui.force = 1;
        }
        ed_b(38u);
        ed_b(row);
        ed_b(trk_i);
        ed_b(ss->on);
        ed_b(ss->engine);
        ed_b(ss->preset);
        ed_b(ul_ext.sk_song_snd_on != 0u);
        return 1;
    }
    if (op == 39u) { /* Palette / Theme / Notes span helper: [39, act(0=info,1=set_pal,2=resize_span), ...] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        if (act == 1u && n >= 3u) {
            palette_choose(a[2] % NPALETTES);
            ui.force = 1;
        } else if (act == 2u && n >= 8u) {
            uint32_t ti = a[2] % NTRK;
            uint32_t st = ((uint32_t)(a[3] & 127u) | ((uint32_t)(a[4] & 7u) << 7)) % NSTEP;
            uint32_t olen = a[5] & 127u, nlen = a[6] & 127u;
            uint8_t nt = a[7] & 127u;
            sk_notes_resize_span(ti, st, olen, nlen, nt);
            ui.force = 1;
        }
        ed_b(39u);
        ed_b(NPALETTES);
        ed_b(palette_cur() & 127u);
        ed_b(ux.skiff);
        ed_b(ux.crypt);
        ed_b(ux.neon);
        ed_b(ux.quark);
        ed_b((uint32_t)(T_TRK(0) & 127u));
        ed_b((uint32_t)(T_TRK(1) & 127u));
        ed_b((uint32_t)(T_TRK(2) & 127u));
        ed_b((uint32_t)(T_TRK(3) & 127u));
        return 1;
    }
    if (op == 40u) { /* Tessera Generator: [40, trk, act(0=info,1=set_mode,2=set_seed,3=set_p), v0, v1, v2] */
        uint32_t ti = (n >= 2u ? a[1] : 0u) % NTRK, act = n >= 3u ? a[2] : 0u;
        ts_trk_cfg_t *tc = &ts_cfg.trk[ti];
        ts_ensure_defaults();
        if (act == 1u && n >= 4u) { tc->mode = (uint8_t)(a[3] % TS_ENG_COUNT); ts_reset_track_seed(ti); ui.force = 1; }
        else if (act == 2u && n >= 5u) { uint32_t s = ((uint32_t)a[3] & 127u) | (((uint32_t)a[4] & 127u) << 7); tc->seed = (uint16_t)(s ? s : 1u); ts_reset_track_seed(ti); ui.force = 1; }
        else if (act == 3u && n >= 5u) {
            uint32_t f = a[3], v = a[4];
            if (f == 0u) tc->tur_len = (uint8_t)clamp(v, 1, 16);
            else if (f == 1u) tc->tur_prob = (uint8_t)clamp(v, 0, 100);
            else if (f == 2u) tc->euc_steps = (uint8_t)clamp(v, 1, 32);
            else if (f == 3u) tc->euc_pulses = (uint8_t)clamp(v, 0, 32);
            else if (f == 4u) tc->euc_rot = (uint8_t)clamp(v, 0, 31);
            else if (f == 5u) tc->mkv_leap = (uint8_t)clamp(v, 1, 7);
            else if (f == 6u) tc->mkv_dens = (uint8_t)clamp(v, 0, 100);
            else if (f == 7u) tc->mrp_pos = (uint8_t)clamp(v, 0, 100);
            else if (f == 8u) tc->grd_x = (uint8_t)clamp(v * 2u, 0, 255);
            else if (f == 9u) tc->grd_y = (uint8_t)clamp(v * 2u, 0, 255);
            else if (f == 10u) tc->grd_dens = (uint8_t)clamp(v, 0, 100);
            else if (f == 11u) tc->grd_toms = (uint8_t)clamp(v, 0, 100);
            else if (f == 12u) tc->bnc_balls = (uint8_t)clamp(v, 1, 5);
            else if (f == 13u) tc->ch_breath = (uint8_t)clamp(v, 0, 8);
            else if (f == 14u) tc->an_mode = (uint8_t)(v & 7u);
            else if (f == 15u) tc->an_vary = (uint8_t)clamp(v, 0, 100);
            ui.force = 1;
        }
        ed_b(40u); ed_b(ti); ed_b(tc->mode); ed_b(tc->seed & 127u); ed_b((tc->seed >> 7) & 127u);
        ed_b(tc->euc_steps & 127u); ed_b(tc->euc_pulses & 127u); ed_b(tc->tur_prob & 127u); ed_b(ts_run[ti].last_note & 127u);
        return 1;
    }
    if (op == 41u) { /* Tessera Print/Freeze to 1024 Steps: [41, trk, bars] */
        uint32_t ti = (n >= 2u ? a[1] : 0u) % NTRK, bars = n >= 3u ? clamp(a[2], 1, NSTEP / 16u) : 4u;
        uint32_t wr = ts_print_to_steps(ti, bars);
        ui.force = 1;
        ed_b(41u); ed_b(ti); ed_b(bars & 127u); ed_b(wr & 127u); ed_b((wr >> 7) & 127u);
        return 1;
    }
    if (op == 42u) { /* Tessera Step Evolve/Acc/Tweak/Dir: [42, trk, act(0=info,1=se,2=acc,3=tweak,4=dir_nl), v0, v1, v2] */
        uint32_t ti = (n >= 2u ? a[1] : 0u) % NTRK, act = n >= 3u ? a[2] : 0u;
        ts_trk_cfg_t *tc = &ts_cfg.trk[ti];
        if (act == 1u && n >= 6u) { tc->se_how = a[3] % TS_SEVO_N; tc->se_amount = (uint8_t)clamp(a[4], 0, 100); tc->se_lock = (uint8_t)clamp(a[5], 0, 100); }
        else if (act == 2u && n >= 7u) {
            uint32_t st = ((uint32_t)a[3] & 127u) | (((uint32_t)a[4] & 7u) << 7);
            if (st < NSTEP) ts_step_acc[ti][st] = (int8_t)((int32_t)clamp(a[5], 0, 24) - 12);
            tc->acc_lim = (uint8_t)clamp(a[6], 1, 14);
        } else if (act == 3u && n >= 7u) {
            tc->tw_shift = (int8_t)((int32_t)clamp(a[3], 0, 48) - 24);
            tc->tw_drop  = (uint8_t)clamp(a[4], 0, 100);
            tc->tw_logic = a[5] % TS_LOG_N;
            tc->tw_logic_src = (uint8_t)clamp(a[6], 0, NTRK);
        } else if (act == 4u && n >= 6u) {
            tc->seq_dir = a[3] % TS_DIR_N;
            tc->nl_mode = a[4] % TS_NL_N;
            tc->sd_gravity = (uint8_t)clamp(a[5], 0, 100);
        }
        ed_b(42u); ed_b(ti); ed_b(tc->seq_dir); ed_b(tc->se_how); ed_b(tc->se_amount & 127u);
        ed_b(tc->acc_lim & 127u); ed_b((uint32_t)(tc->tw_shift + 24) & 127u); ed_b(tc->tw_logic);
        return 1;
    }
    if (op == 43u) { /* Tessera Modular Cord: [43, idx, act(0=info,1=set), on, src, src_trk, dst, dst_trk, kind, amt+100(hi/lo), off+100] */
        uint32_t ci = (n >= 2u ? a[1] : 0u) % TS_CORD_LIVE, act = n >= 3u ? a[2] : 0u;
        ts_cord_t *cd = &ts_cfg.cords[ci];
        if (act == 1u && n >= 11u) {
            cd->on = a[3] != 0u;
            cd->src = a[4] % TS_CS_N;
            cd->src_trk = a[5] % NTRK;
            cd->dst = a[6] % TS_CD_N;
            cd->dst_trk = a[7] % NTRK;
            cd->kind = a[8] % TS_CK_N;
            cd->amt = (int8_t)((int32_t)a[9] - 64);
            cd->off = (int8_t)((int32_t)a[10] - 64);
            if (n >= 12u) cd->scale_mode = a[11] != 0u;
            ui.force = 1;
        }
        ed_b(43u); ed_b(ci); ed_b(cd->on); ed_b(cd->src); ed_b(cd->src_trk); ed_b(cd->dst); ed_b(cd->dst_trk);
        ed_b(cd->kind); ed_b((uint32_t)(cd->amt + 64) & 127u); ed_b((uint32_t)(ts_rt.cord_out[ci] / 258 + 128) & 127u);
        return 1;
    }
    if (op == 44u) { /* Tessera Organic + Bus: [44, trk, act(0=info,1=set), spd, rate, bus0_m, bus0_lag, bus1_m, bus1_lag] */
        uint32_t ti = (n >= 2u ? a[1] : 0u) % NTRK, act = n >= 3u ? a[2] : 0u;
        if (act == 1u && n >= 9u) {
            ts_cfg.trk[ti].org_speed = (uint8_t)clamp(a[3], 1, 100);
            ts_cfg.trk[ti].org_rate  = (uint8_t)clamp(a[4], 1, 100);
            ts_cfg.bus[0].mode = a[5] % TS_BUS_N; ts_cfg.bus[0].lag = (uint8_t)clamp(a[6], 0, 12);
            ts_cfg.bus[1].mode = a[7] % TS_BUS_N; ts_cfg.bus[1].lag = (uint8_t)clamp(a[8], 0, 12);
        }
        ed_b(44u); ed_b(ti);
        ed_b((uint32_t)(ts_organic_out(ti, 0u) / 516 + 64) & 127u);
        ed_b((uint32_t)(ts_organic_out(ti, 3u) / 516 + 64) & 127u);
        ed_b((uint32_t)(ts_rt.bus_val[0] / 516 + 64) & 127u);
        ed_b((uint32_t)(ts_rt.bus_val[1] / 516 + 64) & 127u);
        return 1;
    }
    if (op == 45u) { /* Tessera Long-Form (CHAIN/ENTRIES/ENERGY): [45, act, ch_form, phrase, wander, ent_amt, style, en_arc, en_rests] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        if (act == 1u && n >= 9u) {
            ts_cfg.lf.ch_form   = a[2] % TS_FORM_N;
            ts_cfg.lf.ch_phrase = a[3] % 3u;
            ts_cfg.lf.ch_wander = (uint8_t)clamp(a[4], 0, 100);
            ts_cfg.lf.ent_amt   = (uint8_t)clamp(a[5], 0, 100);
            ts_cfg.lf.ent_style = a[6] ? 1u : 0u;
            ts_cfg.lf.en_arc    = (uint8_t)clamp(a[7], 0, 100);
            ts_cfg.lf.en_rests  = (uint8_t)clamp(a[8], 0, 100);
        }
        ed_b(45u); ed_b(ts_cfg.lf.ch_form); ed_b(ts_cfg.lf.ent_amt); ed_b(ts_cfg.lf.en_arc);
        ed_b((uint32_t)(ts_rt.energy_q15 / 516 + 64) & 127u);
        return 1;
    }
    if (op == 46u) { /* Tessera PIECE Planner: [46, act, len_idx, shape, peak, cnt, end] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        if (act == 1u && n >= 7u) {
            ts_cfg.lf.pl_len_idx = (uint8_t)clamp(a[2], 0, 21);
            ts_cfg.lf.pl_shape   = a[3] % TS_PL_N;
            ts_cfg.lf.pl_peak    = (uint8_t)clamp(a[4], 10, 90);
            ts_cfg.lf.pl_cnt     = (uint8_t)clamp(a[5], 2, 8);
            ts_cfg.lf.pl_end     = a[6] % TS_END_N;
        }
        ed_b(46u); ed_b(ts_cfg.lf.pl_len_idx); ed_b(ts_cfg.lf.pl_shape); ed_b(ts_cfg.lf.pl_peak); ed_b(ts_cfg.lf.pl_end);
        return 1;
    }
    if (op == 47u) { /* Tessera GENERATE: [47, act(0=info,1=go,2=swap), style, seed_lo, seed_hi, var] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        if (act == 1u) {
            if (n >= 6u) {
                ts_cfg.lf.gen_style = a[2] % 15u;
                ts_cfg.lf.gen_seed  = (uint16_t)(((uint32_t)a[3] & 127u) | (((uint32_t)a[4] & 127u) << 7));
                ts_cfg.lf.gen_var   = (uint8_t)clamp(a[5], 5, 100);
            }
            ts_generate_piece();
            ui.force = 1;
        } else if (act == 2u) {
            ts_generate_swap();
            ui.force = 1;
        }
        ed_b(47u); ed_b(ts_cfg.lf.gen_style); ed_b(ts_gen_bak.valid); ed_b(ts_cfg.trk[0].mode); ed_b(ts_cfg.trk[1].mode);
        return 1;
    }
    if (op == 48u) { /* Tessera Microtonal Scales: [48, trk, act(0=info,1=set_scl,2=set_usr), scl, deg, c_lo, c_hi] */
        uint32_t ti = (n >= 2u ? a[1] : 0u) % NTRK, act = n >= 3u ? a[2] : 0u;
        if (act == 1u && n >= 4u) ts_cfg.trk[ti].micro_scl = (uint8_t)(a[3] % (TS_MICRO_COUNT + 2u));
        else if (act == 2u && n >= 6u) {
            uint32_t deg = a[4] % 12u;
            int32_t c10 = ((int32_t)a[5] - 64) * 20;
            ts_cfg.user_scale_c10[deg] = (int16_t)clamp(c10, -1000, 1000);
        }
        int32_t off0 = ts_micro_pitch_c10(ti, &trk[ti], 61u, 0);
        ed_b(48u); ed_b(ti); ed_b(ts_cfg.trk[ti].micro_scl & 127u); ed_b(TS_MICRO_COUNT & 127u);
        ed_b((uint32_t)(off0 / 10 + 64) & 127u);
        return 1;
    }
    if (op == 49u) { /* Tessera DX7 VMEM User Bank: [49, act(0=info,1=fill_slot_test/syx,2=select), trk, slot, alg] */
        uint32_t act = n >= 2u ? a[1] : 0u, ti = (n >= 3u ? a[2] : 0u) % NTRK, sl = (n >= 4u ? a[3] : 0u) & 31u;
        if (act == 1u && n >= 5u) {
            uint8_t vmem[128];
            uint32_t opi;
            memset(vmem, 0, sizeof vmem);
            for (opi = 0; opi < 6u; opi++) {
                uint8_t *o = &vmem[opi * 17u];
                o[0] = o[1] = o[2] = o[3] = 99u; /* R1..R4 */
                o[4] = o[5] = o[6] = 99u;        /* L1..L3 */
                o[8] = 39u; o[12] = 56u;
                o[14] = 95u;                     /* OL */
                o[15] = 2u;                      /* FC=1 ratio mode */
            }
            vmem[102] = vmem[103] = vmem[104] = vmem[105] = 99u;
            vmem[110u] = a[4] & 31u; /* ALG */
            vmem[117u] = 24u;        /* Transpose = 0 st */
            memcpy(ts_dx7_bank[sl], vmem, 128u);
            ts_dx7_used |= 1u << sl;
        } else if (act == 2u) {
            ts_dx7_sel[ti] = (uint8_t)(sl + 1u);
            fm6_load_dx7_user(ti, sl);
        }
        ed_b(49u); ed_b(ti); ed_b(ts_dx7_sel[ti]); ed_b(ts_dx7_used & 127u);
        return 1;
    }
    if (op == 50u) { /* Lote 01 24-Slot Super-Matrix: [50, act(0=get,1=set,2=clr_trk), trk, slot, src, dst, amt_abs, amt_neg, crv, pol, vca] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        uint32_t si = (n >= 4u ? a[3] : 0u) % UL_SMAT_SLOTS;
        ul_smod_slot_t *sl = &ul_smat[ti][si];
        if (act == 1u && n >= 11u) {
            int32_t ab = a[6] > 100u ? 100 : (int32_t)a[6];
            sl->src = a[4] < SM_SRC_N ? a[4] : 0u;
            sl->dst = a[5] < SM_DST_N ? a[5] : 0u;
            sl->amt = (int8_t)(a[7] ? -ab : ab);
            sl->curve = a[8] < SM_CRV_N ? a[8] : 0u;
            sl->pol = a[9] < SM_POL_N ? a[9] : 0u;
            sl->scale_vca = a[10] ? 1u : 0u;
            ul_smat_refresh_flags(ti);
            ui.force = 1;
        } else if (act == 2u) {
            memset(ul_smat[ti], 0, sizeof ul_smat[ti]);
            ul_smat_refresh_flags(ti);
            ui.force = 1;
        }
        int32_t av = sl->amt;
        uint32_t aneg = av < 0 ? 1u : 0u, aabs = (uint32_t)(av < 0 ? -av : av);
        uint32_t uo = (uint32_t)((int32_t)ul_smat_out[ti][si] + 32768);
        ed_b(50u); ed_b(ti); ed_b(si); ed_b(sl->src); ed_b(sl->dst);
        ed_b(aabs & 127u); ed_b(aneg); ed_b(sl->curve); ed_b(sl->pol); ed_b(sl->scale_vca);
        ed_b(ul_smat_has[ti] & 127u);
        ed_b(uo & 127u); ed_b((uo >> 7) & 127u); ed_b((uo >> 14) & 3u);
        return 1;
    }
    if (op == 51u) { /* Lote 01 MPE + Poly-AT + CC74: [51, act(0=get,1=set_cfg,2=get_voice), trk, arg1, arg2, arg3, arg4] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_mpe_ensure_defaults();
        if (act == 1u && n >= 7u) {
            uint32_t k;
            ul_mpe_cfg.base_ch = a[3] & 15u;
            ul_mpe_cfg.bend_semi = a[4] > 96u ? 96u : (a[4] ? a[4] : 48u);
            ul_mpe_cfg.mpe_trk = a[5] % NTRK;
            ul_mpe_cfg.cc74_filt = a[6] ? 1u : 0u;
            for (k = 0; k < 16u; k++) ul_mpe_ch_semi[k] = ul_mpe_cfg.bend_semi;
            ui.force = 1;
        }
        if (act == 2u) {
            uint32_t vi = (n >= 4u ? a[3] : 0u) % NVOICE;
            int32_t bq8 = ul_mpe_voice_bend_q8(ti, vi);
            uint32_t uq = (uint32_t)(bq8 + 32768);
            ed_b(51u); ed_b(ti); ed_b(vi);
            ed_b(trk[ti].v[vi].active ? 1u : 0u);
            ed_b(trk[ti].v[vi].note & 127u);
            ed_b(ul_v_mch[ti][vi] == UL_MCH_NONE ? 127u : (ul_v_mch[ti][vi] & 15u));
            ed_b(ul_v_poly_at[ti][vi] & 127u);
            ed_b(ul_v_cc74[ti][vi] & 127u);
            ed_b(uq & 127u); ed_b((uq >> 7) & 127u); ed_b((uq >> 14) & 3u);
            return 1;
        }
        ed_b(51u); ed_b(ti);
        ed_b(ul_mpe_cfg.base_ch & 15u);
        ed_b(ul_mpe_cfg.bend_semi & 127u);
        ed_b(ul_mpe_cfg.mpe_trk % NTRK);
        ed_b(ul_mpe_cfg.cc74_filt & 1u);
        ed_b((uint32_t)song.g[G_ROUTE] & 127u);
        return 1;
    }
    if (op == 52u) { /* Lote 01 OPQuencer Pitch Chance & TX Channel: [52, act(0=get,1=set), trk, tx_ch, cv_prob, cv_range] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        if (act == 1u && n >= 6u) {
            ul_opq[ti].tx_ch = a[3] <= 16u ? a[3] : 16u;
            ul_opq[ti].cv_prob = a[4] <= 100u ? a[4] : 100u;
            ul_opq[ti].cv_range = a[5] <= 12u ? a[5] : 12u;
            ui.force = 1;
        }
        ed_b(52u); ed_b(ti);
        ed_b(ul_opq[ti].tx_ch);
        ed_b(ul_opq[ti].cv_prob);
        ed_b(ul_opq[ti].cv_range);
        ed_b(trk_midi_ch(ti) & 127u);
        return 1;
    }
    if (op == 53u) { /* Lote 02 Audio-Rate Filter FM + ADAA Fold + Ring + TwinZDF: [53, act, trk, fm_src, fm_abs, fm_neg, fold, ring, f2_type, f2_cut, f2_res] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_ar_trk_t *ar = &ul_ar_cfg[ti];
        ul_duell_trk_t *d = &ul_ext.duell[ti];
        if (act == 1u && n >= 11u) {
            int32_t ab = a[4] > 100u ? 100 : (int32_t)a[4];
            ar->fm_src   = a[3] < AR_FMS_N ? a[3] : 0u;
            ar->fm_amt   = (int8_t)(a[5] ? -ab : ab);
            ar->fold_amt = a[6] <= 100u ? a[6] : 100u;
            ar->ring_amt = a[7] <= 100u ? a[7] : 100u;
            d->f2_type   = a[8] < F2_N ? a[8] : 0u;
            duell_f2_cut_set(d, (int32_t)(a[9] & 127u));
            d->f2_res    = a[10] & 127u;
            ui.force = 1;
        }
        int32_t fv = ar->fm_amt;
        ed_b(53u); ed_b(ti); ed_b(ar->fm_src);
        ed_b((uint32_t)(fv < 0 ? -fv : fv)); ed_b(fv < 0 ? 1u : 0u);
        ed_b(ar->fold_amt); ed_b(ar->ring_amt);
        ed_b(d->f2_type); ed_b((uint32_t)duell_f2_cut_get(d)); ed_b(d->f2_res);
        return 1;
    }
    if (op == 54u) { /* Lote 02 Tides2 Slope Generator: [54, act, trk, mode, shape, slope, smooth, ktrk, tune_p60] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_ar_trk_t *ar = &ul_ar_cfg[ti];
        if (act == 1u && n >= 9u) {
            ar->t2_mode   = a[3] < T2M_N ? a[3] : 0u;
            ar->t2_shape  = a[4] <= 100u ? a[4] : 100u;
            ar->t2_slope  = a[5] <= 100u ? a[5] : 100u;
            ar->t2_smooth = a[6] <= 100u ? a[6] : 100u;
            ar->t2_ktrk   = a[7] <= 100u ? a[7] : 100u;
            ar->t2_tune   = (int8_t)clamp((int32_t)a[8] - 60, -60, 60);
            ui.force = 1;
        }
        uint32_t cy0 = cy_y[ti][0];
        ed_b(54u); ed_b(ti);
        ed_b(ar->t2_mode); ed_b(ar->t2_shape); ed_b(ar->t2_slope);
        ed_b(ar->t2_smooth); ed_b(ar->t2_ktrk);
        ed_b((uint32_t)(ar->t2_tune + 60) & 127u);
        ed_b(cy0 & 127u); ed_b((cy0 >> 7) & 127u);
        return 1;
    }
    if (op == 55u) { /* Lote 02 Audio-Rate Voice Telemetry: [55, trk, vi] */
        uint32_t ti = (n >= 2u ? a[1] : song.sel) % NTRK;
        uint32_t vi = (n >= 3u ? a[2] : 0u) % NVOICE;
        uint32_t cyv = cy_y[ti][vi];
        ed_b(55u); ed_b(ti); ed_b(vi);
        ed_b(ul_ext.duell[ti].f2_type & 127u);
        ed_b(cyv & 127u); ed_b((cyv >> 7) & 127u);
        return 1;
    }
    if (op == 56u) { /* Lote 03 Custom 16-Node LFO Shaper: [56, act(0=get,1=set1,2=bulk16), trk, lfo_idx, mode, steps, node|pairs...] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        uint32_t li = (n >= 4u ? a[3] : 0u) & 1u;
        ul_shaper_t *sp = &ul_lfo_shp[ti][li];
        uint32_t nd = (act != 2u && n >= 7u) ? (a[6] % UL_SHP_NODES) : 0u;
        if (act == 1u && n >= 6u) {
            sp->mode  = a[4] < SHP_MODE_N ? (uint8_t)a[4] : 0u;
            sp->steps = (a[5] == 0u || (a[5] >= 2u && a[5] <= UL_SHP_NODES)) ? (uint8_t)a[5] : UL_SHP_NODES;
            if (n >= 9u) {
                int32_t mag = a[7] <= 100u ? (int32_t)a[7] : 100;
                sp->val[nd] = (int8_t)(a[8] ? -mag : mag);
            }
            ui.force = 1;
        } else if (act == 2u && n >= 38u) {
            uint32_t k;
            sp->mode  = a[4] < SHP_MODE_N ? (uint8_t)a[4] : 0u;
            sp->steps = (a[5] == 0u || (a[5] >= 2u && a[5] <= UL_SHP_NODES)) ? (uint8_t)a[5] : UL_SHP_NODES;
            for (k = 0u; k < UL_SHP_NODES; k++) {
                int32_t mag = a[6u + k * 2u] <= 100u ? (int32_t)a[6u + k * 2u] : 100;
                sp->val[k] = (int8_t)(a[7u + k * 2u] ? -mag : mag);
            }
            ui.force = 1;
        }
        int32_t sv = sp->val[nd];
        ed_b(56u); ed_b(ti); ed_b(li);
        ed_b(sp->mode); ed_b(sp->steps); ed_b(nd);
        ed_b((uint32_t)(sv < 0 ? -sv : sv)); ed_b(sv < 0 ? 1u : 0u);
        return 1;
    }
    if (op == 57u) { /* Lote 03 MSEG: [57, act, trk, mode, pts, ls, le, rate, pt, abs_lvl, neg_lvl, dur, abs_crv, neg_crv] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_mseg_t *cfg = &ul_mseg_cfg[ti];
        uint32_t pt = n >= 9u ? (a[8] % UL_MSEG_PTS) : 0u;
        if (act == 1u && n >= 8u) {
            cfg->mode   = a[3] < MSEG_MODE_N ? (uint8_t)a[3] : 0u;
            cfg->pts    = (a[4] == 0u || (a[4] >= 2u && a[4] <= UL_MSEG_PTS)) ? (uint8_t)a[4] : UL_MSEG_PTS;
            cfg->loop_s = (uint8_t)(a[5] % UL_MSEG_PTS);
            cfg->loop_e = (uint8_t)(a[6] % UL_MSEG_PTS);
            cfg->rate   = (uint8_t)(a[7] <= 127u ? a[7] : 127u);
            if (n >= 14u) {
                int32_t lm = a[9] <= 100u ? (int32_t)a[9] : 100;
                int32_t cm = a[12] <= 100u ? (int32_t)a[12] : 100;
                cfg->lvl[pt] = (int8_t)(a[10] ? -lm : lm);
                cfg->dur[pt] = (uint8_t)clamp((int32_t)a[11], 1, 127);
                cfg->crv[pt] = (int8_t)(a[13] ? -cm : cm);
            }
            ui.force = 1;
        }
        int32_t lv = cfg->lvl[pt], cv = cfg->crv[pt];
        uint32_t v0u = (uint32_t)(ul_mseg_rt[ti][0].val_q15 + 32768);
        ed_b(57u); ed_b(ti);
        ed_b(cfg->mode); ed_b(cfg->pts); ed_b(cfg->loop_s); ed_b(cfg->loop_e); ed_b(cfg->rate);
        ed_b(pt);
        ed_b((uint32_t)(lv < 0 ? -lv : lv)); ed_b(lv < 0 ? 1u : 0u);
        ed_b(cfg->dur[pt] & 127u);
        ed_b((uint32_t)(cv < 0 ? -cv : cv)); ed_b(cv < 0 ? 1u : 0u);
        ed_b(v0u & 127u); ed_b((v0u >> 7) & 127u); ed_b((v0u >> 14) & 3u);
        ed_b(ul_mseg_rt[ti][0].seg & 7u);
        return 1;
    }
    if (op == 58u) { /* Lote 03 Mod Lanes: [58, act, trk, lane, len_lo, len_hi, smooth, div, st_lo, st_hi, abs_val, neg_val] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        uint32_t ln = (n >= 4u ? a[3] : 0u) % UL_MLANES;
        ul_mlane_cfg_t *mc = &ul_mlane_cfg[ti];
        uint32_t st = n >= 10u ? ((a[8] + (a[9] << 7)) % NSTEP) : 0u;
        if (act == 2u) {
            uint32_t bstep = (n >= 6u) ? ((uint32_t)(a[4] + (a[5] << 7)) % NSTEP) : 0u;
            ed_b(58u); ed_b(2u); ed_b((uint8_t)ti); ed_b((uint8_t)ln);
            for (uint32_t s = 0u; s < 16u; s++) {
                int32_t v = (int32_t)ul_mlane_val[ti][ln][(bstep + s) % NSTEP] + 100;
                if (v < 0) v = 0; else if (v > 200) v = 200;
                ed_b((uint8_t)(v >> 1));
            }
            return 1;
        }
        if (act == 3u && n >= 20u) {
            uint32_t bstep = (n >= 22u) ? ((uint32_t)(a[20] + (a[21] << 7)) % NSTEP) : 0u;
            for (uint32_t s = 0u; s < 16u; s++) {
                int32_t v = ((int32_t)(a[4u + s] & 127u) * 2) - 100;
                if (v > 100) v = 100; else if (v < -100) v = -100;
                ul_mlane_val[ti][ln][(bstep + s) % NSTEP] = (int8_t)v;
            }
            if (mc->len[ln] < bstep + 16u)
                mc->len[ln] = (uint16_t)((bstep + 16u <= NSTEP) ? (bstep + 16u) : NSTEP);
            ui.force = 1;
            ed_b(58u); ed_b(3u); ed_b((uint8_t)ti); ed_b((uint8_t)ln); ed_b(1u);
            return 1;
        }
        if (act == 4u) {
            if (n >= 6u) {
                uint32_t bstep = ((uint32_t)(a[4] + (a[5] << 7)) % NSTEP);
                for (uint32_t s = 0u; s < 16u; s++) ul_mlane_val[ti][ln][(bstep + s) % NSTEP] = 0;
            } else {
                for (uint32_t s = 0u; s < NSTEP; s++) ul_mlane_val[ti][ln][s] = 0;
            }
            ui.force = 1;
            ed_b(58u); ed_b(4u); ed_b((uint8_t)ti); ed_b((uint8_t)ln); ed_b(1u);
            return 1;
        }
        if (act == 1u && n >= 8u) {
            uint32_t len = a[4] + (a[5] << 7);
            mc->len[ln]    = (uint16_t)(len <= NSTEP ? len : NSTEP);
            mc->smooth[ln] = (uint8_t)(a[6] <= 100u ? a[6] : 100u);
            mc->div[ln]    = (uint8_t)(a[7] <= 16u ? a[7] : 16u);
            if (n >= 12u) {
                int32_t vm = a[10] <= 100u ? (int32_t)a[10] : 100;
                ul_mlane_val[ti][ln][st] = (int8_t)(a[11] ? -vm : vm);
            }
            ui.force = 1;
        }
        int32_t mv = ul_mlane_val[ti][ln][st];
        uint32_t cu = (uint32_t)(ul_mlane_rt[ti].cur_q15[ln] + 32768);
        uint32_t pos = ul_mlane_rt[ti].pos[ln];
        ed_b(58u); ed_b(ti); ed_b(ln);
        ed_b(mc->len[ln] & 127u); ed_b((mc->len[ln] >> 7) & 127u);
        ed_b(mc->smooth[ln] & 127u); ed_b(mc->div[ln] & 31u);
        ed_b(st & 127u); ed_b((st >> 7) & 127u);
        ed_b((uint32_t)(mv < 0 ? -mv : mv)); ed_b(mv < 0 ? 1u : 0u);
        ed_b(pos & 127u); ed_b((pos >> 7) & 127u);
        ed_b(cu & 127u); ed_b((cu >> 7) & 127u); ed_b((cu >> 14) & 3u);
        return 1;
    }
    if (op == 59u) { /* Lote 03 Spice & Dice: [59, act, trk, spice, locked, seed_lo, seed_mid, seed_hi] (act: 0=get, 1=set, 2=dice, 3=revert) */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_spice_t *sp = &ul_spice_cfg[ti];
        if (act == 1u && n >= 5u) {
            sp->spice  = (uint8_t)(a[3] <= 100u ? a[3] : 100u);
            sp->locked = (uint8_t)(a[4] ? 1u : 0u);
            if (n >= 8u)
                sp->dice_seed = (uint16_t)((a[5] & 127u) | ((a[6] & 127u) << 7) | ((a[7] & 3u) << 14));
            ui.force = 1;
        } else if (act == 2u) {
            if (!sp->locked) {
                if (sp->spice == 0u)
                    sp->spice = 35u;
                sp->dice_seed = (uint16_t)(sp->dice_seed * 25173u + 13849u + (ti + 1u) * 97u);
            }
            ui.force = 1;
        } else if (act == 3u) {
            sp->spice = 0u;
            ui.force = 1;
        }
        ed_b(59u); ed_b(ti);
        ed_b(sp->spice & 127u); ed_b(sp->locked & 1u);
        ed_b(sp->dice_seed & 127u); ed_b((sp->dice_seed >> 7) & 127u);
        ed_b((sp->dice_seed >> 14) & 3u);
        return 1;
    }
    if (op == 60u) { /* Lote 04 Dual-Engine B: [60, act, trk, eng, topo, coarse_p24, fine_p50, shape, mix, xmod, abs_env, neg_env, flags, trim_p50] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_dual_trk_t *du = &ul_dual_cfg[ti];
        if (act == 1u && n >= 12u) {
            int32_t em = a[10] <= 100u ? (int32_t)a[10] : 100;
            du->eng     = a[3] < DU_ENG_N ? (uint8_t)a[3] : 0u;
            du->topo    = a[4] < DTOPO_N ? (uint8_t)a[4] : 0u;
            du->coarse  = (int8_t)clamp((int32_t)a[5] - 24, -24, 24);
            du->fine    = (int8_t)clamp((int32_t)a[6] - 50, -50, 50);
            du->shape   = (uint8_t)(a[7] <= 100u ? a[7] : 100u);
            du->mix     = (uint8_t)(a[8] <= 100u ? a[8] : 100u);
            du->xmod    = (uint8_t)(a[9] <= 100u ? a[9] : 100u);
            du->env_amt = (int8_t)(a[11] ? -em : em);
            du->flags   = n >= 13u ? (uint8_t)(a[12] & 127u) : 0u;
            du->trim    = n >= 14u ? (int8_t)clamp((int32_t)a[13] - 50, -50, 50) : 0;
            ui.force = 1;
        }
        int32_t ea = du->env_amt;
        ed_b(60u); ed_b(ti);
        ed_b(du->eng); ed_b(du->topo);
        ed_b((uint32_t)(du->coarse + 24) & 127u);
        ed_b((uint32_t)(du->fine + 50) & 127u);
        ed_b(du->shape & 127u); ed_b(du->mix & 127u); ed_b(du->xmod & 127u);
        ed_b((uint32_t)(ea < 0 ? -ea : ea)); ed_b(ea < 0 ? 1u : 0u);
        ed_b(du->flags & 127u);
        ed_b((uint32_t)(du->trim + 50) & 127u);
        return 1;
    }
    if (op == 61u) { /* Lote 04 Dual-Engine Telemetry: [61, trk] */
        uint32_t ti = (n >= 2u ? a[1] : song.sel) % NTRK;
        uint32_t tv = (uint32_t)(ul_dual_telem[ti] + 32768);
        ed_b(61u); ed_b(ti);
        ed_b(tv & 127u); ed_b((tv >> 7) & 127u); ed_b((tv >> 14) & 3u);
        return 1;
    }
    if (op == 62u) { /* Lote 05 XYZ Touch Matrix: [62, act, trk, x_p64, y_p64, z, hold, x_dst, |xa|, nxa, y_dst, |ya|, nya, z_dst, |za|, nza, slew] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_xyz_trk_t *xc = &ul_xyz_cfg[ti];
        if (act == 1u && n >= 7u) {
            xc->x_off = (int8_t)clamp((int32_t)a[3] - 64, -64, 63);
            xc->y_off = (int8_t)clamp((int32_t)a[4] - 64, -64, 63);
            xc->z     = (uint8_t)(a[5] <= 127u ? a[5] : 127u);
            xc->hold  = (uint8_t)(a[6] ? 1u : 0u);
            ul_xyz_latched[ti] = 0u;
            if (n >= 16u) {
                xc->x_dst = (uint8_t)(a[7] < SM_DST_N ? a[7] : 0u);
                xc->x_amt = (int8_t)((a[9] ? -1 : 1) * (int32_t)(a[8] <= 100u ? a[8] : 100u));
                xc->y_dst = (uint8_t)(a[10] < SM_DST_N ? a[10] : 0u);
                xc->y_amt = (int8_t)((a[12] ? -1 : 1) * (int32_t)(a[11] <= 100u ? a[11] : 100u));
                xc->z_dst = (uint8_t)(a[13] < SM_DST_N ? a[13] : 0u);
                xc->z_amt = (int8_t)((a[15] ? -1 : 1) * (int32_t)(a[14] <= 100u ? a[14] : 100u));
                xc->slew  = n >= 17u ? (uint8_t)(a[16] <= 100u ? a[16] : 100u) : 0u;
                ul_smat_refresh_flags(ti);
            }
            ui.force = 1;
        }
        if (act == 2u || act == 3u) {
            /* Engine-aware XYZ schema query (act=2) / auto-apply defaults (act=3):
             * Filters ENGINES[eng]->edit[0..7] to continuous params only (skips F_ENUM, F_ONOFF, span<=3, "-"). */
            uint32_t ei = eng_idx(trk[ti].eng_req);
            const engine_t *en = ENGINES[ei];
            uint8_t cand_id[16];
            char    cand_lbl[16][7];
            uint32_t ncand = 0u, ek;
            for (ek = 0u; ek < 8u && ncand < 10u; ek++) {
                const param_desc_t *pd = &en->edit[ek];
                if (!pd->label || pd->label[0] == '\0' || pd->label[0] == '-') continue;
                if (pd->fmt == F_ENUM || pd->fmt == F_ONOFF || (pd->max - pd->min) <= 3) continue;
                cand_id[ncand] = (uint8_t)(SM_DST_E1 + ek);
                memset(cand_lbl[ncand], 0, 7u);
                strncpy(cand_lbl[ncand], pd->label, 6u);
                ncand++;
            }
            /* Curated always-valid non-destructive universal destinations */
            static const struct { uint8_t id; const char *lbl; } UNIV_XYZ[] = {
                { SM_DST_CUT,   "CUTOFF" },
                { SM_DST_SHP,   "SHAPE"  },
                { SM_DST_PITCH, "PITCH"  },
                { SM_DST_AMP,   "AMP"    },
                { SM_DST_DIST,  "DRIVE"  },
                { SM_DST_REV,   "REVERB" },
                { SM_DST_DLY,   "DELAY"  },
                { SM_DST_CHO,   "CHORUS" },
                { SM_DST_PAN,   "PAN"    },
                { SM_DST_FOLD,  "FOLD"   },
                { SM_DST_ATK,   "ATTACK" },
                { SM_DST_REL,   "RELEAS" },
            };
            for (ek = 0u; ek < (uint32_t)(sizeof(UNIV_XYZ) / sizeof(UNIV_XYZ[0])) && ncand < 16u; ek++) {
                cand_id[ncand] = UNIV_XYZ[ek].id;
                memset(cand_lbl[ncand], 0, 7u);
                strncpy(cand_lbl[ncand], UNIV_XYZ[ek].lbl, 6u);
                ncand++;
            }
            if (act == 3u) {
                /* Pick best X/Y/Z automatically for this engine (first continuous E param, CUT/2nd E, REV/3rd E) */
                uint8_t def_x = (ncand > 0u) ? cand_id[0] : (uint8_t)SM_DST_SHP;
                uint8_t def_y = (trk[ti].eng_req == ENGI_DRUM || trk[ti].eng_req == ENGI_DRUMX) ? (uint8_t)SM_DST_DIST
                              : (ncand > 1u && cand_id[1] >= SM_DST_E1) ? cand_id[1] : (uint8_t)SM_DST_CUT;
                uint8_t def_z = (uint8_t)SM_DST_REV;
                xc->x_dst = def_x; xc->x_amt = 65;
                xc->y_dst = def_y; xc->y_amt = 65;
                xc->z_dst = def_z; xc->z_amt = 55;
                ul_smat_refresh_flags(ti);
                ui.force = 1;
            }
            ed_b(62u); ed_b(act & 127u); ed_b(ti); ed_b((uint8_t)(trk[ti].eng_req & 127u));
            ed_b(xc->x_dst & 127u); ed_b(xc->y_dst & 127u); ed_b(xc->z_dst & 127u);
            ed_b((uint8_t)(ncand & 31u));
            for (ek = 0u; ek < ncand; ek++) {
                uint32_t ci;
                ed_b(cand_id[ek] & 127u);
                for (ci = 0u; ci < 6u; ci++)
                    ed_b((uint8_t)(cand_lbl[ek][ci] & 0x7Fu));
            }
            return 1;
        }
        ed_b(62u); ed_b(ti);
        ed_b((uint32_t)(xc->x_off + 64) & 127u);
        ed_b((uint32_t)(xc->y_off + 64) & 127u);
        ed_b(xc->z & 127u); ed_b(xc->hold & 1u);
        ed_b(xc->x_dst & 127u); ed_b((uint32_t)(xc->x_amt < 0 ? -xc->x_amt : xc->x_amt)); ed_b(xc->x_amt < 0 ? 1u : 0u);
        ed_b(xc->y_dst & 127u); ed_b((uint32_t)(xc->y_amt < 0 ? -xc->y_amt : xc->y_amt)); ed_b(xc->y_amt < 0 ? 1u : 0u);
        ed_b(xc->z_dst & 127u); ed_b((uint32_t)(xc->z_amt < 0 ? -xc->z_amt : xc->z_amt)); ed_b(xc->z_amt < 0 ? 1u : 0u);
        ed_b(xc->slew & 127u);
        return 1;
    }
    if (op == 63u) { /* Lote 05 20-Band Vocoder: [63, act, trk, src, mix, frm_p50, rel, mg_p50, flags] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_voc_trk_t *vc = &ul_voc_cfg[ti];
        if (act == 1u && n >= 8u) {
            vc->src      = a[3] < VOC_SRC_N ? (uint8_t)a[3] : 0u;
            vc->mix      = (uint8_t)(a[4] <= 100u ? a[4] : 100u);
            vc->formant  = (int8_t)clamp((int32_t)a[5] - 50, -50, 50);
            vc->release  = (uint8_t)(a[6] <= 100u ? a[6] : 100u);
            vc->mod_gain = (int8_t)clamp((int32_t)a[7] - 50, -50, 50);
            vc->flags    = n >= 9u ? (uint8_t)(a[8] & 127u) : 0u;
            ui.force = 1;
        }
        uint32_t tv = (uint32_t)(ul_voc_telem[ti] + 32768);
        ed_b(63u); ed_b(ti);
        ed_b(vc->src); ed_b(vc->mix & 127u);
        ed_b((uint32_t)(vc->formant + 50) & 127u);
        ed_b(vc->release & 127u);
        ed_b((uint32_t)(vc->mod_gain + 50) & 127u);
        ed_b(vc->flags & 127u);
        ed_b(tv & 127u); ed_b((tv >> 7) & 127u); ed_b((tv >> 14) & 3u);
        return 1;
    }
    if (op == 64u) { /* Lote 06 INSERT 3: [64, act(0=get,1=set), trk, type, a, b, c, mix] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_ins2_cfg_t *c3 = &ul_ins3[ti];
        if (act == 1u && n >= 8u) {
            c3->type = (uint8_t)(a[3] < IT_N ? a[3] : 0u);
            c3->a    = (uint8_t)(a[4] & 127u);
            c3->b    = (uint8_t)(a[5] & 127u);
            c3->c    = (uint8_t)(a[6] & 127u);
            c3->mix  = (uint8_t)(a[7] & 127u);
            ui.force = 1;
        }
        ed_b(64u); ed_b(ti);
        ed_b(c3->type & 127u); ed_b(c3->a & 127u); ed_b(c3->b & 127u);
        ed_b(c3->c & 127u); ed_b(c3->mix & 127u);
        return 1;
    }
    if (op == 65u) { /* Lote 06 #50 GRNSM Telemetry: [65, trk] */
        uint32_t ti = (n >= 2u ? a[1] : song.sel) % NTRK;
        uint32_t pk = (uint32_t)ul_grn_peak[ti];
        ed_b(65u); ed_b(ti);
        ed_b(ul_grn_active_v[ti] & 127u);
        ed_b(ul_grn_cur_bank[ti] & 127u);
        ed_b(pk & 127u); ed_b((pk >> 7) & 127u); ed_b((pk >> 14) & 3u);
        return 1;
    }
    if (op == 66u) { /* Lote 07 User Sample Slots (USR1..4): [66, act(0=get,1=clear,2=bind_trk), slot(0..3), trk] */
        uint32_t act  = n >= 2u ? a[1] : 0u;
        uint32_t slot = (n >= 3u ? a[2] : 0u) % UL_USR_SMP_SLOTS;
        uint32_t ti   = (n >= 4u ? a[3] : song.sel) % NTRK;
        if (act == 1u) {
            ul_usr_clear(slot);
            ui.force = 1;
        } else if (act == 2u) {
            if (trk[ti].eng_req % NENGINES != ENGI_GRNSM)
                trk[ti].eng_req = ENGI_GRNSM;
            trk[ti].p[P_E1] = (int16_t)(8u + slot);
            ui.force = 1;
        } else if (act == 3u) {
            const ul_usr_meta_t *mp = &ul_usr_meta[slot];
            ed_b(66u); ed_b(3u); ed_b((uint8_t)slot);
            for (uint32_t b = 0u; b < 64u; b++) {
                uint32_t pk = 0u;
                if (mp->loaded && mp->len >= 64u) {
                    uint32_t i0 = (mp->len * b) / 64u;
                    uint32_t i1 = (mp->len * (b + 1u)) / 64u;
                    if (i1 <= i0) i1 = i0 + 1u;
                    if (i1 > mp->len) i1 = mp->len;
                    const int16_t *pcm = ul_usr_pcm[slot];
                    uint32_t step = (i1 - i0 > 64u) ? (i1 - i0) / 64u : 1u;
                    for (uint32_t i = i0; i < i1; i += step) {
                        int32_t av = pcm[i] < 0 ? -(int32_t)pcm[i] : (int32_t)pcm[i];
                        if ((uint32_t)av > pk) pk = (uint32_t)av;
                    }
                }
                ed_b((uint8_t)((pk >> 8) & 127u));
            }
            return 1;
        } else if (act == 4u || act == 5u) {
            uint32_t zi = slot;
            if (act == 5u && n >= 7u) {
                ul_sfz_bank.zones[zi % 16u].lokey = a[4] & 127u;
                ul_sfz_bank.zones[zi % 16u].hikey = a[5] & 127u;
                ul_sfz_bank.zones[zi % 16u].pitch_keycenter = a[6] & 127u;
                ui.force = 1;
            }
            ed_b(66u); ed_b((uint8_t)act); ed_b((uint8_t)(zi & 127u));
            ed_b(ul_sfz_bank.zones[zi % 16u].lokey & 127u);
            ed_b(ul_sfz_bank.zones[zi % 16u].hikey & 127u);
            ed_b(ul_sfz_bank.zones[zi % 16u].pitch_keycenter & 127u);
            return 1;
        }
        const ul_usr_meta_t *m = &ul_usr_meta[slot];
        uint32_t len = m->len;
        uint32_t sr = m->sr_hz;
        uint32_t ni = 0u;
        ed_b(66u); ed_b(slot);
        ed_b(m->loaded ? 1u : 0u);
        ed_b(len & 127u); ed_b((len >> 7) & 127u); ed_b((len >> 14) & 127u);
        ed_b((uint32_t)(m->root16 >> 4) & 127u);
        ed_b(m->loop_on ? 1u : 0u);
        ed_b(sr & 127u); ed_b((sr >> 7) & 127u); ed_b((sr >> 14) & 127u);
        while (m->name[ni] && ni < 12u) {
            ed_b((uint8_t)m->name[ni] & 127u);
            ni++;
        }
        return 1;
    }
    if (op == 67u) { /* Lote 07 LiveIn -> USR capture & Loop/Root config: [67, act(0=cap_livein,1=set_root_loop), slot, trk_or_root, loop_on, ls_pct, le_pct] */
        uint32_t act  = n >= 2u ? a[1] : 0u;
        uint32_t slot = (n >= 3u ? a[2] : 0u) % UL_USR_SMP_SLOTS;
        if (act == 0u) {
            uint32_t ti = (n >= 4u ? a[3] : song.sel) % NTRK;
            (void)ul_usr_capture_livein(slot, ti, 0);
            ui.force = 1;
        } else if (act == 1u && n >= 7u && ul_usr_meta[slot].loaded) {
            ul_usr_meta_t *m = &ul_usr_meta[slot];
            uint32_t rmidi = a[3] <= 127u ? a[3] : 60u;
            uint32_t lon   = a[4] ? 1u : 0u;
            uint32_t lsp   = a[5] <= 99u ? a[5] : 0u;
            uint32_t lep   = a[6] <= 100u ? a[6] : 100u;
            uint32_t ls    = (m->len * lsp) / 100u;
            uint32_t le    = (m->len * lep) / 100u;
            m->root16 = (int16_t)(rmidi * 16u);
            if (lon && le > ls + 16u && le <= m->len) {
                m->loop_s  = ls;
                m->loop_e  = le;
                m->loop_on = 1u;
            } else {
                m->loop_on = 0u;
            }
            ui.force = 1;
        } else if (act == 2u && n >= 7u && ul_usr_meta[slot].loaded) {
            ul_usr_meta_t *m = &ul_usr_meta[slot];
            uint32_t ls14 = (uint32_t)(a[3] & 127u) | ((uint32_t)(a[4] & 127u) << 7);
            uint32_t le14 = (uint32_t)(a[5] & 127u) | ((uint32_t)(a[6] & 127u) << 7);
            uint32_t ls = (uint32_t)(((uint64_t)m->len * ls14) >> 14);
            uint32_t le = (uint32_t)(((uint64_t)m->len * le14) >> 14);
            if (le > ls + 16u && le <= m->len) {
                m->loop_s = ls;
                m->loop_e = le;
                m->loop_on = 1u;
            }
            ui.force = 1;
        }
        const ul_usr_meta_t *m = &ul_usr_meta[slot];
        ed_b(67u); ed_b(slot);
        ed_b(m->loaded ? 1u : 0u);
        ed_b((uint32_t)(m->root16 >> 4) & 127u);
        ed_b(m->loop_on ? 1u : 0u);
        ed_b(m->len & 127u); ed_b((m->len >> 7) & 127u); ed_b((m->len >> 14) & 127u);
        return 1;
    }

    if (op == 68u) { /* Lote A Preset Browser Sort, 4-Char Find & v5.28 ENG-only: [68, act(0=get,1=set,2=clear), az, c0, c1, c2, c3, eng_only?] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        if (act == 1u && n >= 7u) {
            br_sort_az = a[2] ? 1u : 0u;
            br_find[0] = a[3] < BR_ALPHA_N ? a[3] : 0u;
            br_find[1] = a[4] < BR_ALPHA_N ? a[4] : 0u;
            br_find[2] = a[5] < BR_ALPHA_N ? a[5] : 0u;
            br_find[3] = a[6] < BR_ALPHA_N ? a[6] : 0u;
            if (n >= 8u) br_eng_only = a[7] ? 1u : 0u;
            br_sig = 0u;
            ui.force = 1;
        } else if (act == 2u) {
            br_sort_az = 0u;
            br_eng_only = 0u;
            br_find[0] = br_find[1] = br_find[2] = br_find[3] = 0u;
            br_sig = 0u;
            ui.force = 1;
        }
        uint32_t total = 0u, cur = preset_pos(&total), ni = 0u, fe = NENGINES, fk = 0u;
        char nm[16] = {0};
        if (total) {
            fe = preset_at(0u, &fk);
            br_entry_name(fe, fk, nm);
        }
        ed_b(68u);
        ed_b(br_sort_az ? 1u : 0u);
        ed_b(br_find[0]); ed_b(br_find[1]); ed_b(br_find[2]); ed_b(br_find[3]);
        ed_b(total & 127u); ed_b((total >> 7) & 127u);
        ed_b(cur & 127u); ed_b((cur >> 7) & 127u);
        ed_b(fe & 127u);
        while (nm[ni] && ni < 12u) {
            ed_b((uint8_t)nm[ni] & 127u);
            ni++;
        }
        return 1;
    }
    if (op == 69u) { /* Lote B Skiff+Tessera Hybrid Sequencer: [69, act(0=get,1=set,2=commit,3=undo), trk, lyr, live_src, prt, bars] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ts_trk_cfg_t *tc = &ts_cfg.trk[ti];
        const ts_trk_run_t *tr = &ts_run[ti];
        if (act == 1u) {
            if (n >= 4u) tc->lyr_mode = a[3] % TS_LYR_N;
            if (n >= 5u) tc->live_src = a[4] % 6u;
            if (n >= 6u) tc->prt_mode = a[5] % TS_PRT_N;
            ui.force = 1;
        } else if (act == 2u) {
            uint32_t bars = (n >= 7u && a[6] >= 1u) ? clamp(a[6], 1, NSTEP / 16u) : 1u;
            uint32_t pm = (n >= 6u) ? (a[5] % TS_PRT_N) : tc->prt_mode;
            ts_commit_to_steps(ti, bars, pm);
            ui.force = 1;
        } else if (act == 3u) {
            ts_undo_commit(ti);
            ui.force = 1;
        }
        uint32_t sl = (uint32_t)clamp(trk[ti].p[P_SLEN], 0, NSTEP);
        ed_b(69u);
        ed_b(ti & 127u);
        ed_b(tc->lyr_mode & 127u);
        ed_b(tc->live_src & 127u);
        ed_b(tc->prt_mode & 127u);
        ed_b(tc->mode & 127u);
        ed_b(sl & 127u); ed_b((sl >> 7) & 127u);
        ed_b(tr->live_root & 127u);
        ed_b(tr->live_cnt & 127u);
        ed_b(tr->last_commit & 127u); ed_b((tr->last_commit >> 7) & 127u);
        ed_b(tr->undo_valid ? 1u : 0u);
        return 1;
    }
    if (op == 70u) { /* Lote B + L1 Arp Pro/Seq: [70, act(0=get,1=set,2=cap,3=undo,4=set_seq,5=get_seq), trk, ...] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
        const ul_arp_rt_t *rt = &ul_arp_rt[ti];
        if (act == 4u || act == 5u) {
            if (act == 4u) {
                if (n >= 4u) ac->pat_src   = (uint8_t)clamp(a[3], 0, 45);
                if (n >= 5u) ac->root_mode = (uint8_t)(a[4] % ARPR_N);
                if (n >= 6u) ac->step_off  = (int8_t)clamp((int32_t)a[5] - 16, -16, 16);
                if (n >= 7u) ac->entropy   = (uint8_t)clamp(a[6], 0, 100);
                if (n >= 8u) ac->seq_flags = (uint8_t)(a[7] & 3u);
                ui.force = 1;
            }
            ed_b(70u);
            ed_b(4u);
            ed_b(ti & 127u);
            ed_b(ac->pat_src & 127u);
            ed_b(ac->root_mode % ARPR_N);
            ed_b((uint32_t)clamp((int32_t)ac->step_off + 16, 0, 32) & 127u);
            ed_b(ac->entropy & 127u);
            ed_b(ac->seq_flags & 3u);
            ed_b((uint32_t)clamp((int32_t)rt->seq_last_trans + 64, 0, 127) & 127u);
            ed_b(rt->seq_root_note & 127u);
            return 1;
        }
        if (act == 1u) {
            if (n >= 4u) ac->ratch_prob = (uint8_t)clamp(a[3], 0, 100);
            if (n >= 5u) ac->oct_prob = (uint8_t)clamp(a[4], 0, 100);
            if (n >= 6u) ac->mutate = (uint8_t)clamp(a[5], 0, 100);
            if (n >= 7u) ac->euclid_k = (uint8_t)clamp(a[6], 0, 16);
            ui.force = 1;
        } else if (act == 2u) {
            uint32_t reps = (n >= 4u) ? (uint32_t)a[3] : (ac->cap_reps == 8u ? 0u : (uint32_t)ac->cap_reps + 1u);
            uint32_t app  = (n >= 5u) ? (a[4] ? 1u : 0u) : (ac->cap_mode ? 1u : 0u);
            ul_arp_capture_to_seq_ex(ti, reps, app);
            ui.force = 1;
        } else if (act == 3u) {
            ul_arp_undo_capture(ti);
            ui.force = 1;
        }
        uint32_t sl = (uint32_t)clamp(trk[ti].p[P_SLEN], 0, NSTEP);
        ed_b(70u);
        ed_b(ti & 127u);
        ed_b(ac->ratch_prob & 127u);
        ed_b(ac->oct_prob & 127u);
        ed_b(ac->mutate & 127u);
        ed_b(ac->euclid_k & 127u);
        ed_b(rt->hist_cnt & 127u);
        ed_b(rt->last_cap > 127u ? 127u : (uint32_t)rt->last_cap);
        ed_b(sl & 127u); ed_b((sl >> 7) & 127u);
        ed_b(rt->undo_valid ? 1u : 0u);
        return 1;
    }
    if (op == 71u) { /* Lote 11 Surge DSP: [71, act(0=get,1=set), trk, fold_type] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_ar_trk_t *ar = &ul_ar_cfg[ti];
        const ul_duell_trk_t *d = &ul_ext.duell[ti];
        if (act == 1u && n >= 4u) {
            ar->fold_type = a[3] < AR_SHP_N ? a[3] : 0u;
            ui.force = 1;
        }
        uint32_t ef = (uint32_t)clamp(ul_envfol_q15[ti], 0, 16383);
        ed_b(71u);
        ed_b(ti & 127u);
        ed_b(ar->fold_type % AR_SHP_N);
        ed_b(d->f2_type % F2_N);
        ed_b(ef & 127u); ed_b((ef >> 7) & 127u);
        ed_b(ul_alt_trk[ti] & 1u);
        return 1;
    }
    if (op == 72u) { /* Lote 12 Surge .wt ("vawt") test/load: [72, slot, test_kind(0=get,1=i16_vawt,2=f32_vawt)] */
        uint32_t slot = (n >= 2u ? a[1] : 0u) % DWV_NU;
        uint32_t kind = n >= 3u ? a[2] : 0u;
        int ok = 1;
        if (kind == 1u || kind == 2u) {
            uint8_t buf[12 + 4 * 64 * 4];
            uint32_t ws = 64u, wc = 4u, f, i;
            buf[0] = 'v'; buf[1] = 'a'; buf[2] = 'w'; buf[3] = 't';
            buf[4] = (uint8_t)ws; buf[5] = 0; buf[6] = 0; buf[7] = 0;
            buf[8] = (uint8_t)wc; buf[9] = 0;
            uint16_t fl = (kind == 1u) ? 4u : 0u;
            buf[10] = (uint8_t)(fl & 255u); buf[11] = (uint8_t)(fl >> 8);
            for (f = 0; f < wc; f++) {
                for (i = 0; i < ws; i++) {
                    float val = fm_sinf(6.2831853f * (float)(i * (f + 1u)) / (float)ws) * 0.85f;
                    uint8_t *dst = buf + 12u + (f * ws + i) * (kind == 1u ? 2u : 4u);
                    if (kind == 1u) {
                        int16_t iv = (int16_t)clamp((int32_t)(val * 32767.0f), -32767, 32767);
                        dst[0] = (uint8_t)(iv & 255); dst[1] = (uint8_t)((iv >> 8) & 255);
                    } else {
                        uint32_t u;
                        memcpy(&u, &val, 4);
                        dst[0] = (uint8_t)(u & 255u); dst[1] = (uint8_t)((u >> 8) & 255u);
                        dst[2] = (uint8_t)((u >> 16) & 255u); dst[3] = (uint8_t)((u >> 24) & 255u);
                    }
                }
            }
            uint32_t blen = 12u + wc * ws * (kind == 1u ? 2u : 4u);
            ok = dwv_import_surge_wt(slot, buf, blen, kind == 1u ? "SXWTI" : "SXWTF");
        }
        ed_b(72u);
        ed_b(ok ? 1u : 0u);
        ed_b(slot);
        ed_b(dwv_used & 127u);
        ed_b(dwv_utab[slot].amp[0] & 127u);
        ed_b(dwv_utab[slot].amp[(DWV_F - 1u) * DWV_H + 2u] & 127u);
        return 1;
    }
    if (op == 73u) { /* Lote 15 /data/presets (.u1p ULP1 & ULB1 banks): [73, subop, ...] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        int rc = 1;
        if (sub == 1u) { /* save TSEL preset as /data/presets/<name>.u1p */
            char nm[FS1_NAME_LEN];
            uint32_t j = 0;
            for (j = 0; j + 2u < n && j < FS1_NAME_LEN - 1u; j++)
                nm[j] = (char)a[j + 2u];
            nm[j] = 0;
            rc = fs1_save_named(FS1_KIND_PRST, j ? nm : 0) > 0 ? 1 : 0;
        } else if (sub == 2u && n >= 3u) { /* read /data/presets/<name> (ULP1 or ULB1 bank) */
            char nm[FS1_NAME_LEN];
            uint32_t j = 0;
            for (j = 0; j + 2u < n && j < FS1_NAME_LEN - 1u; j++)
                nm[j] = (char)a[j + 2u];
            nm[j] = 0;
            rc = fs1_start_read(FS1_KIND_PRST, nm, fs1_on_read_done) > 0 ? 1 : 0;
        } else if (sub == 3u && n >= 3u) { /* load idx from open ULB1 bank (supports 0..199 via 1 or 2 args) */
            uint32_t idx = (uint32_t)a[2] + (n >= 4u ? ((uint32_t)a[3] << 7) : 0u);
            rc = fs1_bank_load_idx(idx);
        } else if (sub == 4u) { /* close open bank */
            fs1_bank_close();
            rc = 1;
        } else if (sub == 5u) { /* in-memory ULP1 pack + wipe ANALOG + ULP1 apply roundtrip */
            ul_ulp1_rec_t rec;
            ul_ulp1_pack(TSEL, "SELFTEST", &rec);
            set_engine_of(TSEL, 0u);
            rc = ul_ulp1_apply(TSEL, &rec);
        } else if (sub == 6u) { /* dedup selftest or trigger sync_start: [73, 6, 0=selftest/1=sync] */
            uint32_t act = n >= 3u ? a[2] : 0u;
            if (act == 1u) {
                fs1_sync_start(1);
                rc = 1;
            } else {
                ul_ulp1_rec_t rec;
                uint16_t p0 = fs1.lib_count, w0 = dwv_xcount;
                ul_ulp1_pack(TSEL, "DEDUPTST", &rec);
                int r_a1 = fs1_lib_add_dedup(&rec);
                int r_a2 = fs1_lib_add_dedup(&rec);
                /* Built-in duplicate check against SURGE preset #28 */
                ul_ulp1_rec_t bdup;
                memset(&bdup, 0, sizeof bdup);
                memcpy(bdup.magic, "ULP1", 4u);
                bdup.engine = ENGI_SURGE;
                bdup.e[0] = ENGINES[ENGI_SURGE]->presets[28].e[0];
                str_cpy(bdup.name, ENGINES[ENGI_SURGE]->presets[28].name, sizeof bdup.name);
                int r_bd = fs1_lib_add_dedup(&bdup);
                /* Tiny valid 'vawt' 64x2 i16 wavetable for DWAVE extended dedup check */
                uint8_t wt[12 + 2 * 64 * 2];
                uint32_t f, i;
                wt[0] = 'v'; wt[1] = 'a'; wt[2] = 'w'; wt[3] = 't';
                wt[4] = 64; wt[5] = 0; wt[6] = 0; wt[7] = 0;
                wt[8] = 2; wt[9] = 0; wt[10] = 4; wt[11] = 0;
                for (f = 0; f < 2u; f++)
                    for (i = 0; i < 64u; i++) {
                        int16_t v = (int16_t)((fm_sinf(6.2831853f * (float)(i * (f + 1u)) / 64.0f)) * 24000.0f);
                        wt[12u + (f * 64u + i) * 2u] = (uint8_t)(v & 255);
                        wt[13u + (f * 64u + i) * 2u] = (uint8_t)((v >> 8) & 255);
                    }
                int w1 = dwv_ext_import_dedup(wt, sizeof wt, "DEDUP.wt");
                int w2 = dwv_ext_import_dedup(wt, sizeof wt, "DEDUP.wt");
                int w3 = dwv_ext_import_dedup(wt, sizeof wt, "DEDUP_CLONE.wt");
                rc = (r_a1 == 1 && r_a2 == 0 && r_bd == 0 && w1 == 1 && w2 == 0 && w3 == 0 &&
                      fs1.lib_count == p0 + 1u && dwv_xcount == w0 + 1u) ? 1 : 0;
            }
        } else if (sub == 7u) { /* query synced library + extended DWAVE stats */
            ed_b(73u);
            ed_b(1u);
            ed_b(fs1.lib_count & 127u);
            ed_b((fs1.lib_count >> 7) & 127u);
            ed_b(dwv_xcount & 127u);
            ed_b((dwv_xcount >> 7) & 127u);
            ed_b(fs1.lib_dedup_skip & 127u);
            ed_b(fs1.wt_dedup_skip & 127u);
            return 1;
        } else if (sub == 8u && n >= 3u) { /* load idx from unified lib_recs */
            uint32_t idx = (uint32_t)a[2] + (n >= 4u ? ((uint32_t)a[3] << 7) : 0u);
            rc = (idx < fs1.lib_count) ? ul_ulp1_apply(TSEL, &fs1.lib_recs[idx]) : 0;
        }
        ed_b(73u);
        ed_b(rc ? 1u : 0u);
        ed_b(fs1.count[FS1_KIND_PRST] > 127u ? 127u : fs1.count[FS1_KIND_PRST]);
        ed_b(fs1.bank_open ? 1u : 0u);
        ed_b(fs1.bank_count > 127u ? 127u : fs1.bank_count);
        ed_b(fs1.bank_cur > 127u ? 127u : fs1.bank_cur);
        ed_b((uint32_t)(TSEL->eng_req % NENGINES) & 127u);
        return 1;
    }
    if (op == 74u) { /* Lote L2 VOX SING: [74, act(0=get,1=set_txt), trk, lang, adv_mode, speed, len, ASCII...] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_sing_ensure_default(ti);
        ul_sing_cfg_t *sg = &ul_sing_cfg[ti];
        const ul_sing_rt_t *rt = &ul_sing_rt[ti];
        if (act == 2u) { /* v5.26: load neural tts_slot.wav into #54 TTS-VOX PSOLA buffer */
            int rc = fs1_tts_start_read(ti);
            ed_b(74u);
            ed_b(ti & 127u);
            ed_b(2u);
            ed_b(rc >= 0 ? 0u : 1u);
            return 1;
        }
        if (act == 1u) {
            if (n >= 4u) { sg->lang = a[3] % SING_LANG_N; trk[ti].p[P_E2] = (int16_t)sg->lang; }
            if (n >= 5u) { sg->adv_mode = a[4] % SING_ADV_N; trk[ti].p[P_E1] = (int16_t)sg->adv_mode; }
            if (n >= 6u) { sg->speed = (uint8_t)clamp(a[5], 0, 127); trk[ti].p[P_E3] = (int16_t)sg->speed; }
            if (n >= 7u) {
                uint32_t tlen = a[6];
                if (tlen > UL_SING_TXT_MAX) tlen = UL_SING_TXT_MAX;
                if (7u + tlen <= n) {
                    char sb[UL_SING_TXT_MAX + 1u];
                    uint32_t k;
                    for (k = 0u; k < tlen; k++) sb[k] = (char)(a[7u + k] & 127u);
                    sb[tlen] = 0;
                    ul_sing_set_text(ti, sb, (int32_t)sg->lang);
                }
            } else {
                ul_sing_reparse(ti);
            }
            ui.force = 1;
        }
        ed_b(74u);
        ed_b(ti & 127u);
        ed_b(sg->lang % SING_LANG_N);
        ed_b(sg->adv_mode % SING_ADV_N);
        ed_b(sg->speed & 127u);
        ed_b(sg->txt_len & 127u);
        ed_b(sg->unit_cnt & 127u);
        ed_b(rt->cursor & 127u);
        ed_b(rt->last_unit & 127u);
        return 1;
    }
    if (op == 75u) { /* Lote L3 HYPER8: [75, act(0=get,1=set_cell,2=set_op,3=set_morph_slot,4=set_custom), trk, ...] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_h8_trk_t *hc = &ul_h8_cfg[ti];
        if (act == 1u && n >= 6u) {
            uint32_t d = a[3] % H8_NOP, s = a[4] % H8_NOP;
            hc->mat[d][s] = (uint8_t)clamp(a[5], 0, 127);
            if (n >= 7u) hc->direct_out[d] = (uint8_t)clamp(a[6], 0, 127);
            hc->active_custom = 1u;
            h8_preset_seen[ti] = 0;
            h8_eff[ti].ok = 0u;
            ui.force = 1;
        } else if (act == 2u && n >= 8u) {
            uint32_t k = a[3] % H8_NOP;
            hc->op[k].wave   = (uint8_t)(a[4] % H8W_N);
            hc->op[k].mode   = (uint8_t)(a[5] % H8M_N);
            hc->op[k].coarse = (uint8_t)clamp(a[6], 0, 31);
            hc->op[k].level  = (uint8_t)clamp(a[7], 0, 127);
            h8_eff[ti].ok = 0u;
            ui.force = 1;
        } else if (act == 3u && n >= 5u) {
            uint32_t sl = a[3] % H8_MORPH_SLOTS;
            hc->morph_algs[sl] = (uint8_t)(a[4] % H8_NALG);
            hc->active_custom = 0u;
            h8_eff[ti].ok = 0u;
            ui.force = 1;
        } else if (act == 4u && n >= 4u) {
            hc->active_custom = a[3] ? 1u : 0u;
            h8_eff[ti].ok = 0u;
            ui.force = 1;
        }
        ed_b(75u);
        ed_b(ti & 127u);
        ed_b(hc->active_custom & 1u);
        ed_b(hc->op[0].wave % H8W_N);
        ed_b(hc->op[0].mode % H8M_N);
        ed_b(hc->op[1].mode % H8M_N);
        ed_b(hc->morph_algs[0] % H8_NALG);
        ed_b(hc->morph_algs[7] % H8_NALG);
        ed_b(hc->direct_out[0] & 127u);
        return 1;
    }
    if (op == 76u) { /* Lotes L4 & L5 Voice Pro + Step LFO: [76, act, trk, ...] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_lv_cfg_t *lv = &ul_lv_cfg[ti];
        const ul_lv_rt_t *rt = &ul_lv_rt[ti];
        if (act == 1u) {
            if (n >= 4u) lv->pan_map = (uint8_t)(a[3] % PMAP_N);
            if (n >= 5u) lv->vmod_mode = (uint8_t)(a[4] % VMOD_N);
            if (n >= 6u) lv->vmod_amt = (uint8_t)clamp(a[5], 0, 100);
            if (n >= 7u) lv->snap_mode = a[6] ? 1u : 0u;
            ui.force = 1;
        } else if (act == 2u) {
            if (n >= 4u) { lv->step_lfo_mode = (uint8_t)(a[3] % 3u); ul_l5_ensure_pattern(ti); }
            if (n >= 5u) lv->step_lfo_len = (uint8_t)(a[4] == 0u ? 16u : clamp(a[4], 2, (int32_t)UL_LFO_STEP_N));
            if (n >= 6u) lv->step_lfo_adv = a[5] ? 1u : 0u;
            if (n >= 7u) lv->step_lfo_slew = (uint8_t)clamp(a[6], 0, 100);
            if (n >= 8u) lv->lfo_stagger = (uint8_t)clamp(a[7], 0, 100);
            if (n >= 9u) lv->env_quant = (uint8_t)clamp(a[8], 0, 64);
            if (n >= 10u) lv->env_loop = a[9] ? 1u : 0u;
            ui.force = 1;
        } else if (act == 3u && n >= 5u) {
            uint32_t st = a[3] % UL_LFO_STEP_N;
            lv->step_lfo_val[st] = (int8_t)clamp((int32_t)a[4] - 64, -64, 63);
            ui.force = 1;
        } else if (act == 4u && n >= 5u) {
            uint32_t vi = a[3] % NVOICE;
            lv->vmod_val[vi] = (int8_t)clamp((int32_t)a[4] - 64, -64, 63);
            ui.force = 1;
        }
        int32_t slq = ul_l5_step_lfo_q15(ti, trk[ti].lfo_ph);
        ed_b(76u);
        ed_b(ti & 127u);
        ed_b(lv->pan_map % PMAP_N);
        ed_b(lv->vmod_mode % VMOD_N);
        ed_b(lv->vmod_amt & 127u);
        ed_b(lv->snap_mode & 1u);
        ed_b(lv->step_lfo_mode % 3u);
        ed_b(lv->step_lfo_len & 127u);
        ed_b(lv->step_lfo_adv & 1u);
        ed_b(lv->lfo_stagger & 127u);
        ed_b(lv->env_quant & 127u);
        ed_b(lv->env_loop & 1u);
        ed_b(rt->sost_on & 1u);
        ed_b(rt->sost_mask & 127u);
        ed_b((uint32_t)clamp((int32_t)rt->v_pan[0] + 64, 0, 127));
        ed_b((uint32_t)clamp((int32_t)rt->v_pan[1] + 64, 0, 127));
        ed_b(rt->step_pos & 127u);
        ed_b((uint32_t)clamp(slq / 512 + 64, 0, 127));
        return 1;
    }
    if (op == 77u) { /* Lote UI-1 VIEW & layout geometry: [77, act(0=get,1=set), on(0/1)] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        if (act == 1u && n >= 3u)
            ul_view_set(a[2] ? 1u : 0u);
        ul_lay_sync();
        ed_b(77u);
        ed_b(ul_lay.view_mode & 127u);
        ed_b(ul_lay.rows_shown & 127u);
        ed_b(ul_lay.card_y & 127u);
        ed_b(ul_lay.card_h & 127u);
        ed_b(ul_lay.card2_y & 127u);
        ed_b(ul_lay.card2_h & 127u);
        ed_b(ul_lay.graph_y & 127u);
        ed_b((ul_lay.graph_y >> 7) & 127u);
        ed_b(ul_lay.graph_h & 127u);
        ed_b(ul_lay.comp_page == 0xFFu ? 127u : (ul_lay.comp_page & 127u));
        ed_b(ul_lay.scr_w & 127u);
        ed_b((ul_lay.scr_w >> 7) & 127u);
        ed_b(ul_lay.scr_h & 127u);
        ed_b((ul_lay.scr_h >> 7) & 127u);
        ed_b(ul_lay.graph_x & 127u);
        ed_b((ul_lay.graph_x >> 7) & 127u);
        ed_b(ul_lay.foot_y & 127u);
        ed_b((ul_lay.foot_y >> 7) & 127u);
        ed_b((ul_lay.graph_h >> 7) & 127u);
        return 1;
    }
    if (op == 78u) { /* Lote UI-2 fb1 control & pixel inspect: [78, act, ...] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        if (act == 1u && n >= 6u) {
            int32_t rw = (int32_t)((uint32_t)a[2] | ((uint32_t)a[3] << 7));
            int32_t rh = (int32_t)((uint32_t)a[4] | ((uint32_t)a[5] << 7));
            (void)ul_fb_resize(rw, rh);
        }
#ifdef RFM1_FB1_H
        if (act == 2u && n >= 6u) {
            uint32_t px = (uint32_t)a[2] | ((uint32_t)a[3] << 7);
            uint32_t py = (uint32_t)a[4] | ((uint32_t)a[5] << 7);
            uint16_t val = (px < web_fb_w && py < web_fb_h) ? web_fb[py * web_fb_w + px] : 0u;
            ed_b(78u);
            ed_b(val & 127u);
            ed_b((val >> 7) & 127u);
            ed_b((val >> 14) & 3u);
            return 1;
        }
        if (act == 3u && n >= 10u) {
            uint32_t rx = (uint32_t)a[2] | ((uint32_t)a[3] << 7);
            uint32_t ry = (uint32_t)a[4] | ((uint32_t)a[5] << 7);
            uint32_t rw = (uint32_t)a[6] | ((uint32_t)a[7] << 7);
            uint32_t rh = (uint32_t)a[8] | ((uint32_t)a[9] << 7);
            uint16_t bg_sw = (uint16_t)((T_BG >> 8) | (T_BG << 8));
            uint32_t non_bg = 0u, trans = 0u, h = 2166136261u, j, i;
            ui_draw();
            for (j = 0; j < rh && ry + j < web_fb_h; j++) {
                uint16_t prev = bg_sw;
                for (i = 0; i < rw && rx + i < web_fb_w; i++) {
                    uint16_t p = web_fb[(ry + j) * web_fb_w + rx + i];
                    if (p != bg_sw) non_bg++;
                    if (i && p != prev) trans++;
                    prev = p;
                    h = (h ^ p) * 16777619u;
                }
            }
            ed_b(78u);
            ed_b(non_bg & 127u);
            ed_b((non_bg >> 7) & 127u);
            ed_b((non_bg >> 14) & 127u);
            ed_b(trans & 127u);
            ed_b((trans >> 7) & 127u);
            ed_b(h & 127u);
            ed_b((h >> 7) & 127u);
            return 1;
        }
        ed_b(78u);
        ed_b(web_fb_w & 127u);
        ed_b((web_fb_w >> 7) & 127u);
        ed_b(web_fb_h & 127u);
        ed_b((web_fb_h >> 7) & 127u);
        ed_b(web_draws & 127u);
        ed_b((web_draws >> 7) & 127u);
        ed_b(ul_view_wide() ? 1u : 0u);
#else
        ed_b(78u);
        ed_b(ul_lay.scr_w & 127u);
        ed_b((ul_lay.scr_w >> 7) & 127u);
        ed_b(ul_lay.scr_h & 127u);
        ed_b((ul_lay.scr_h >> 7) & 127u);
        ed_b(0u);
        ed_b(0u);
        ed_b(ul_view_wide() ? 1u : 0u);
#endif
        return 1;
    }
    if (op == 79u) { /* Lote L6 + v0.39 Scala .scl & .kbm microtuning diagnostics & control */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        if (sub == 1u && n >= 4u) {
            uint32_t total = TS_MICRO_COUNT + 2u + ul_scala_count();
            ts_cfg.trk[ti].micro_scl = (uint8_t)(a[3] < total ? a[3] : 0u);
            ui.force = 1;
        } else if (sub == 2u && n >= 6u) {
            uint8_t slot = 0u;
            int rv = ul_scala_import_dedup(a + 2u, n - 2u, "syx.scl", &slot);
            ed_b(79u);
            ed_b(2u);
            ed_b(rv >= 0 ? 1u : 0u);
            ed_b(slot & 127u);
            ed_b(ul_scala_count() & 127u);
            ui.force = 1;
            return 1;
        } else if (sub == 3u && n >= 4u) {
            int32_t c10 = ts_micro_pitch_c10(ti, &trk[ti], a[3], 0);
            uint32_t u = (uint32_t)(c10 + 16384);
            ed_b(79u);
            ed_b(3u);
            ed_b((u >> 14) & 127u);
            ed_b((u >> 7) & 127u);
            ed_b(u & 127u);
            return 1;
        } else if (sub == 4u && n >= 6u) {
            uint8_t slot = 0u;
            int rv = ul_kbm_import_dedup(a + 2u, n - 2u, "syx.kbm", &slot);
            ed_b(79u);
            ed_b(4u);
            ed_b(rv >= 0 ? 1u : 0u);
            ed_b(slot & 127u);
            ed_b(ul_kbm_count() & 127u);
            ui.force = 1;
            return 1;
        } else if (sub == 5u && n >= 4u) {
            uint32_t ktot = 1u + ul_kbm_count();
            ul_kbm_sel[ti] = (uint8_t)(a[3] < ktot ? a[3] : 0u);
            ui.force = 1;
        } else if (sub == 6u) {
            uint32_t ks = ul_kbm_sel[ti];
            const ul_kbm_map_t *km = (ks && ks <= ul_kbm_count()) ? &ul_kbm_bank[ks - 1u] : 0;
            uint32_t qn = n >= 4u ? a[3] : 60u;
            int mapped = 1;
            int32_t s_slot = ts_cfg.trk[ti].micro_scl >= TS_MICRO_COUNT + 2u
                           ? (int32_t)(ts_cfg.trk[ti].micro_scl - (TS_MICRO_COUNT + 2u)) : -1;
            int32_t c10 = ul_scala_kbm_pitch_c10(ti, s_slot, trk[ti].p[P_ROOT], trk[ti].p[P_TRANS], (uint8_t)qn, &mapped);
            uint32_t u = (uint32_t)(c10 + 16384);
            ed_b(79u);
            ed_b(6u);
            ed_b(ul_kbm_count() & 127u);
            ed_b(ks & 127u);
            ed_b(km ? (km->ref_note & 127u) : 69u);
            ed_b(km ? (km->map_size & 127u) : 0u);
            ed_b(mapped ? 1u : 0u);
            ed_b((u >> 14) & 127u);
            ed_b((u >> 7) & 127u);
            ed_b(u & 127u);
            return 1;
        } else if (sub == 7u) {
            /* v5.32 Sethares Timbre-Scale Coupling for #90 ADDITIVE-64:
             * [79, 7, ti] -> get; [79, 7, ti, on(0/1)] -> set */
#ifdef UNLEASHED_ENG_ADDITIVE64_C
            if (n >= 4u) {
                ul_add64_set_sethares(ti, (uint8_t)(a[3] ? 1u : 0u));
                ui.force = 1;
            }
            ed_b(79u); ed_b(7u); ed_b(ti & 127u); ed_b(ul_add64_sethares[ti] & 1u);
#else
            ed_b(79u); ed_b(7u); ed_b(ti & 127u); ed_b(0u);
#endif
            return 1;
        } else if (sub == 8u) {
            /* v5.32 Active microtonal status query:
             * [79, 8, ti] -> [79, 8, ti, micro_scl, count, period_hi, period_mid, period_lo, sethares, scala_cnt, kbm_cnt, kbm_sel] */
            uint32_t ms = ts_cfg.trk[ti].micro_scl;
            uint32_t cnt = 12u;
            int32_t pc100 = 120000;
            if (ms >= 1u && ms <= TS_MICRO_COUNT) {
                cnt = TS_MICRO_SCALE[ms - 1u].count;
                pc100 = TS_MICRO_SCALE[ms - 1u].pitch[cnt];
            } else if (ms >= TS_MICRO_COUNT + 2u) {
                uint32_t sl = ms - (TS_MICRO_COUNT + 2u);
                if (sl < ul_scala_count() && ul_scala_bank[sl].valid) {
                    cnt = ul_scala_bank[sl].count;
                    pc100 = ul_scala_bank[sl].pitch[cnt];
                }
            }
            uint32_t pu = (uint32_t)clamp(pc100, 0, 400000);
            uint32_t seth = 0u;
#ifdef UNLEASHED_ENG_ADDITIVE64_C
            seth = ul_add64_sethares[ti] & 1u;
#endif
            ed_b(79u); ed_b(8u); ed_b(ti & 127u);
            ed_b(ms & 127u);
            ed_b(cnt & 127u);
            ed_b((pu >> 14) & 127u);
            ed_b((pu >> 7) & 127u);
            ed_b(pu & 127u);
            ed_b(seth);
            ed_b(ul_scala_count() & 127u);
            ed_b(ul_kbm_count() & 127u);
            ed_b(ul_kbm_sel[ti] & 127u);
            return 1;
        }
        {
            uint32_t p0 = ul_scala_count() ? (uint32_t)clamp(ul_scala_bank[0].pitch[ul_scala_bank[0].count], 0, 260000) : 0u;
            ed_b(79u);
            ed_b(ul_scala_count() & 127u);
            ed_b(ts_cfg.trk[ti].micro_scl & 127u);
            ed_b(ul_scala_count() ? (ul_scala_bank[0].count & 127u) : 0u);
            ed_b((p0 >> 14) & 127u);
            ed_b((p0 >> 7) & 127u);
            ed_b(p0 & 127u);
        }
        return 1;
    }
    if (op == 80u) { /* Lote L6 + UI-3 parity diagnostics: [80, sub, trk, ...] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        if (sub == 1u && n >= 4u) {
            ul_arp_cfg[ti].step_drift = (uint8_t)clamp((int32_t)a[3], 0, 100);
            ui.force = 1;
        } else if (sub == 2u && n >= 5u) {
            uint32_t gap = ((uint32_t)a[3] << 7) | (uint32_t)a[4];
            ul_arp_rt[ti].tap_last_ms = fm1_ms - gap;
            ul_arp_rhythm_tap(&trk[ti]);
            ed_b(80u);
            ed_b(2u);
            ed_b((uint32_t)trk[ti].p[P_ARATE] & 127u);
            ed_b((ul_arp_rt[ti].tap_bpm >> 7) & 127u);
            ed_b(ul_arp_rt[ti].tap_bpm & 127u);
            return 1;
        }
        ed_b(80u);
        ed_b(0u);
        ed_b(ul_arp_cfg[ti].step_drift & 127u);
        ed_b((ul_arp_rt[ti].tap_bpm >> 7) & 127u);
        ed_b(ul_arp_rt[ti].tap_bpm & 127u);
        ed_b((ul_lay.graph_w >> 7) & 127u);
        ed_b(ul_lay.graph_w & 127u);
        ed_b((ul_lay.graph_h >> 7) & 127u);
        ed_b(ul_lay.graph_h & 127u);
        ed_b(((uint32_t)clamp(ul_scmp_gain_q15[ti], 0, 32767) >> 8) & 127u);
        ed_b(FS1_KIND_N & 127u);
        ed_b(((uint32_t)((int32_t)ul_mac_v[ti][5] + 100) >> 1) & 127u);
        return 1;
    }
    if (op == 81u) { /* Punto 3 touch1 diagnostics: [81, kind, x_lo, x_hi, y_lo, y_hi] */
        int32_t kind = n >= 2u ? (int32_t)a[1] : 0;
        int32_t tx = n >= 4u ? (int32_t)(a[2] | (a[3] << 7)) : 0;
        int32_t ty = n >= 6u ? (int32_t)(a[4] | (a[5] << 7)) : 0;
        int32_t handled = ul_touch_event(kind, tx, ty, 0);
        uint32_t ti = song.sel % NTRK;
        if (handled)
            ui_draw();
        ed_b(81u);
        ed_b(handled ? 1u : 0u);
        ed_b(ui.hot_col & 127u);
        ed_b(ti & 127u);
        ed_b((uint32_t)(ul_xyz_cfg[ti].x_off + 64) & 127u);
        ed_b((uint32_t)(ul_xyz_cfg[ti].y_off + 64) & 127u);
        return 1;
    }

    ed_b(op);
    ed_b(1u);
    return 1;
}
