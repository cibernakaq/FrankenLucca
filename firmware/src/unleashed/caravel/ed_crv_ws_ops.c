/* SPDX-License-Identifier: GPL-3.0-only */
/* Extracted from editor_crv.c (Ola R7): workstation ops (112..126) & telemetry. */
#ifndef FL_ED_CRV_WS_OPS_C
#define FL_ED_CRV_WS_OPS_C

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


#endif /* FL_ED_CRV_WS_OPS_C */
