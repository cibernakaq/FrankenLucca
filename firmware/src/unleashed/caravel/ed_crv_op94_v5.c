/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 * Extracted ED_CRV op 94 (v5.24..v5.57 workstation control hub) from editor_crv.c. */
#ifndef UNLEASHED_ED_CRV_OP94_V5_C
#define UNLEASHED_ED_CRV_OP94_V5_C

static int ed_crv_op94_v5_handle(const uint8_t *a, uint32_t n)
{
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
                ed_b((uint8_t)(av >> 1));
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
        uint32_t ti_s = a[2] % NTRK;
        uint32_t sl_s = a[3] % UL_SMAT_SLOTS;
        if (n >= 5u)
            ul_smat_set_via(ti_s, sl_s, a[4] & 0x7Fu);
        ed_b(94u); ed_b(15u); ed_b((uint8_t)ti_s); ed_b((uint8_t)sl_s);
        ed_b((uint8_t)(ul_smat_via[ti_s][sl_s] & 0x7Fu));
        return 1;
    }
    if (sub == 16u && n >= 3u) {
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

#endif /* UNLEASHED_ED_CRV_OP94_V5_C */
