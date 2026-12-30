/* SPDX-License-Identifier: GPL-3.0-only */
/* Extracted from project.c (Ola R6): extended .f12 project serialization & loader. */
#ifndef FL_PROJECT_F12_C
#define FL_PROJECT_F12_C

/* Helper: reset unloaded/missing optional .f12 extension blocks to clean defaults */
static void proj_f12_reset_ext_defaults(void)
{
    uint32_t k;
    parts_reset_defaults();
    memset(&ul_ext, 0, sizeof ul_ext);
    ul_ext_ins2_normalize();
    memset(sk_step, 0, sizeof sk_step);
    memset(sk_song_snd, 0, sizeof sk_song_snd);
    for (k = 0u; k < NTRK; k++) {
        sk_nd_fired[k] = 0xFFFFu;
        sk_seq_k[k] = sk_seq_tm[k] = 0u;
        sk_seq_h2[k] = 0u;
        sk_seq_rev[k] = 0u;
        sk_thr_rel[k] = 0u;
        for (uint32_t i = 0u; i < 4u; i++) sk_thr_off[k][i] = sk_thr_cur[k][i] = 0;
    }
    sk_thr_held = 0u;
    for (k = 0u; k < SK_STRUM_Q; k++) sk_strum_q[k].active = 0u;

    memset(&ts_cfg, 0, sizeof ts_cfg);
    memset(ts_step_acc, 0, sizeof ts_step_acc);
    memset(ts_acc_cur, 0, sizeof ts_acc_cur);
    ts_rt.inited = 0u;
    ts_ensure_defaults();
    for (k = 0u; k < NTRK; k++) ts_dx7_sel[k] = 0u;

    memset(&sgen, 0, sizeof sgen);
    sgen_ensure_defaults();

    memset(ul_smat, 0, sizeof ul_smat);
    memset(ul_opq, 0, sizeof ul_opq);
    memset(&ul_mpe_cfg, 0, sizeof ul_mpe_cfg);
    ul_mpe_inited = 0u;
    ul_mpe_ensure_defaults();
    for (k = 0u; k < NTRK; k++) ul_smat_refresh_flags(k);

    memset(ul_kmpx_cfg, 0, sizeof ul_kmpx_cfg);
    memset(ul_flav_cfg, 0, sizeof ul_flav_cfg);
    memset(ul_nlock, 0, sizeof ul_nlock);
    memset(ul_nlock_ui_note, 0, sizeof ul_nlock_ui_note);
    memset(ul_nlock_ui_oct, 0, sizeof ul_nlock_ui_oct);
    memset(ul_nlock_ui_page, 0, sizeof ul_nlock_ui_page);
    memset(ul_nlock_ui_var, 0, sizeof ul_nlock_ui_var);
    memset(ul_kmpx_ui_sel, 0, sizeof ul_kmpx_ui_sel);
    memset(ul_kmpx_ui_mode, 0, sizeof ul_kmpx_ui_mode);
    memset(ul_smat_ui_slot, 0, sizeof ul_smat_ui_slot);
    ul_modpro_inited = 0u;
    ul_modpro_ensure_defaults();
#ifdef UL_NLOCK_V2_DEFINED
    memset(ul_nlock_vars, 0, sizeof ul_nlock_vars);
    ul_nlock_v2_inited = 0u;
    ul_nlock_v2_ensure_defaults();
#endif

    memset(ul_ar_cfg, 0, sizeof ul_ar_cfg);
    memset(ul_zdf_v, 0, sizeof ul_zdf_v);
    memset(ul_t2_blk, 0, sizeof ul_t2_blk);

    memset(ul_lfo_shp, 0, sizeof ul_lfo_shp);
    memset(ul_mseg_cfg, 0, sizeof ul_mseg_cfg);
    memset(ul_mseg_rt, 0, sizeof ul_mseg_rt);
    memset(ul_mlane_cfg, 0, sizeof ul_mlane_cfg);
    memset(ul_mlane_val, 0, sizeof ul_mlane_val);
    memset(ul_mlane_rt, 0, sizeof ul_mlane_rt);
    memset(ul_spice_cfg, 0, sizeof ul_spice_cfg);
    memset(ul_spice_mod_off, 0, sizeof ul_spice_mod_off);

    memset(ul_dual_cfg, 0, sizeof ul_dual_cfg);
    memset(ul_dual_v, 0, sizeof ul_dual_v);
    memset(ul_dual_telem, 0, sizeof ul_dual_telem);

    memset(ul_xyz_cfg, 0, sizeof ul_xyz_cfg);
    memset(ul_xyz_cur, 0, sizeof ul_xyz_cur);
    memset(ul_voc_cfg, 0, sizeof ul_voc_cfg);
    memset(ul_voc_trk_buf, 0, sizeof ul_voc_trk_buf);
    memset(ul_voc_telem, 0, sizeof ul_voc_telem);
    memset(ul_voc_bypassed, 0, sizeof ul_voc_bypassed);
    ul_ain_w = ul_ain_r = 0u;
    ul_voc_ext_active_frames = 0u;

    memset(ul_ins3, 0, sizeof ul_ins3);
    memset(ul_usr_pend, 0, sizeof ul_usr_pend);
    memset(ul_arp_cfg, 0, sizeof ul_arp_cfg);
    memset(ul_arp_rt, 0, sizeof ul_arp_rt);

    memset(ul_sing_cfg, 0, sizeof ul_sing_cfg);
    memset(ul_sing_rt, 0, sizeof ul_sing_rt);
    memset(ul_h8_cfg, 0, sizeof ul_h8_cfg);
    memset(ul_lv_cfg, 0, sizeof ul_lv_cfg);
    memset(ul_lv_rt, 0, sizeof ul_lv_rt);

    memset(ul_sx2_cfg, 0, sizeof ul_sx2_cfg);
    memset(ul_sx2_active, 0, sizeof ul_sx2_active);
    memset(ul_sx2_wt_bind, 0, sizeof ul_sx2_wt_bind);

    memset(ul_wpt_cfg, 0, sizeof ul_wpt_cfg);
    memset(ul_h8_tmpl_cfg, 0, sizeof ul_h8_tmpl_cfg);
#ifdef UNLEASHED_UL_MODX_STATE_H
    ul_modx_reset_all();
#endif
#ifdef UNLEASHED_UL_FFB914_H
    ul_ffb914_reset_all();
#endif
    memset(ul_fav_slots, 0, sizeof ul_fav_slots);
    memset(ul_tape_cfg, 0, sizeof ul_tape_cfg);

    memset(lfo2_cfg, 0, sizeof lfo2_cfg);
    lfo2_ensure_defaults();
    memset(cext_cfg, 0, sizeof cext_cfg);
    memset(crv_filt, 0, sizeof crv_filt);
    for (k = 0u; k < NTRK; k++) ul_slc_user_pat[k] = 0x5555u;

    memset(&mifx, 0, sizeof mifx);
    mifx_ensure_defaults();

    memset(ul_vitalis_dual, 0, sizeof ul_vitalis_dual);
    memset(ul_lfo_v100, 0, sizeof ul_lfo_v100);
    memset(ul_draw_flt, 0, sizeof ul_draw_flt);
    memset(ul_ins_v100, 0, sizeof ul_ins_v100);
    memset(&ul_scene_mat, 0, sizeof ul_scene_mat);
    memset(ul_user_dsp_cfg, 0, sizeof ul_user_dsp_cfg);
    memset(ul_osc_view_mode, 0, sizeof ul_osc_view_mode);
    ul_v100_ensure_defaults();
#ifdef UNLEASHED_UL_ENV_LFO_PRO_H
    ul_env_lfo_pro_reset();
#endif
    memset(ul_smat_via, 0, sizeof ul_smat_via);
    memset(ul_smat_key_lo, 0, sizeof ul_smat_key_lo);
    memset(ul_smat_key_hi, 0, sizeof ul_smat_key_hi);
#ifdef UL_STEP_MOD_H
    ul_smod_reset();
#endif
#ifdef UL_CHORD_COND_H
    ul_ccond_reset();
#endif
#ifdef UL_CANON_H
    ul_canon_reset();
#endif
#ifdef UL_POLYRHYTHM_H
    memset(ul_poly_clk, 0, sizeof ul_poly_clk);
#endif
#ifdef UL_STEP_MPE_H
    ul_smpe_reset();
#endif
#ifdef UL_AI_SEQ_H
    memset(&ul_groove_tensor, 0, sizeof ul_groove_tensor);
#endif
#ifdef UL_SEQ_PRO_RT_H
    ul_seq_arb_mask = UL_SEQ_ARB_DEFAULT;
    ul_seq_link_lmid = 1u;
#endif
#ifdef UNLEASHED_UL_TUBE_RACK_H
    ul_tube_rack_init();
#endif
#ifdef UNLEASHED_UL_DUELL_VA_H
    ul_duell_va_init();
#endif
#ifdef UNLEASHED_UL_AMBI_VBAP_H
    ul_spatial_init();
#endif
#ifdef UNLEASHED_UL_FEM_CAVITY3D_H
    ul_fem_trk_init();
#endif
#ifdef UNLEASHED_UL_ADD512_NEON_H
    for (uint32_t ti_a = 0u; ti_a < 8u; ti_a++) {
        ul_add64_density[ti_a] = 0u;
        ul_add64_sethares[ti_a] = 0u;
    }
#endif
#ifdef UNLEASHED_UL_WAVESCAN_H
    ul_ws_init();
#endif
#ifdef WSEQ_USR_NSEQ
    wseq_usr_inited = 0u;
    wseq_ensure_usr_defaults();
    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) wseq_trk_cfg[ti_p].sync_div = 0u;
#endif
#if FELUCCA_SLICE
    slc_scfg_inited = 0u;
    slc_scfg_ensure();
    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) slc_timelock[ti_p] = 0u;
#endif
#ifdef UNLEASHED_ENG_SEEDS_C
    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) {
        memset(&seeds_trk_cfg[ti_p], 0, sizeof(seeds_trk_cfg[ti_p]));
        seeds_ensure_cfg(ti_p);
    }
#endif
#ifdef VEC_NW
    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) {
        memset(&vec_trk_cfg[ti_p], 0, sizeof(vec_trk_cfg[ti_p]));
        vec_ensure_cfg(ti_p);
    }
#endif
#ifdef UNLEASHED_UL_WHEEL_B3_C
    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) ul_wheel_b3_reset(ti_p);
#endif
#ifdef UNLEASHED_ENG_SUBHARM_C
    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) ul_subharm_reset(ti_p);
#endif
}

static uint32_t proj_save_f12(uint8_t *buf, uint32_t cap)
{
    ul_tlv_wr_t w;
    uint32_t h_top, h_sub, f, i, t, k;
    step_t empty_step;

    if (!buf || cap < F12_HDR_SZ)
        return 0u;

    memset(&empty_step, 0, sizeof empty_step);
    empty_step.time = ST_REST;

    ul_tlv_wr_init(&w, buf, cap, F12_HDR_SZ);

    f = motion_guard();

    /* 1. CORE: globals, sel, parts masks, mch, name, macros */
    h_top = ul_tlv_begin(&w, "CORE");
    {
        char nm[PROJ_NAME_LEN];
        uint32_t nlen = (uint32_t)str_len(proj_name);
        if (nlen > PROJ_NAME_LEN) nlen = PROJ_NAME_LEN;
        memset(nm, 0, sizeof nm);
        if (nlen) memcpy(nm, proj_name, nlen);

        ul_tlv_put_u16(&w, (uint16_t)G_COUNT);
        ul_tlv_put_u16(&w, (uint16_t)song.sel);
        ul_tlv_put_u8(&w, (uint8_t)parts_off_mask());
        ul_tlv_put_u8(&w, (uint8_t)parts_lyr_mask());
        ul_tlv_put_u8(&w, (uint8_t)parts_spl_lo());
        ul_tlv_put_u8(&w, (uint8_t)parts_spl_hi());
        ul_tlv_put_u8(&w, (uint8_t)P_COUNT);
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_u16(&w, 0u);
        for (i = 0u; i < G_COUNT; i++)
            ul_tlv_put_u16(&w, (uint16_t)song.g[i]);
        for (i = 0u; i < NTRK; i++)
            ul_tlv_put_u8(&w, song.mch[i]);
        ul_tlv_put_bytes(&w, nm, PROJ_NAME_LEN);
        for (i = 0u; i < NTRK; i++)
            for (k = 0u; k < 8u; k++)
                ul_tlv_put_u8(&w, (uint8_t)ul_mac_v[i][k]);
    }
    ul_tlv_end(&w, h_top);

    /* 2. TRKS: per-track sound, sparse step_t, sparse sk_step, fm6 */
    h_top = ul_tlv_begin(&w, "TRKS");
    for (t = 0u; t < NTRK; t++) {
        uint8_t fm6[FM6_PACKED];
        uint16_t st_cnt = 0u, sk_cnt = 0u;
        h_sub = ul_tlv_begin(&w, "TRK0");
        ul_tlv_put_u8(&w, (uint8_t)t);
        ul_tlv_put_u8(&w, trk[t].eng_req);
        ul_tlv_put_u8(&w, trk[t].preset);
        ul_tlv_put_u8(&w, trk[t].user);
        ul_tlv_put_u8(&w, trk_init_flag[t]);
        ul_tlv_put_u8(&w, 0u);
        ul_tlv_put_u16(&w, trk_ext_lib[t]);
        ul_tlv_put_u16(&w, (uint16_t)P_COUNT);
        for (k = 0u; k < P_COUNT; k++)
            ul_tlv_put_u16(&w, (uint16_t)motion_base_value(&trk[t], k));
        fm6_pack(fm6_patch[t], fm6);
        ul_tlv_put_bytes(&w, fm6, FM6_PACKED);

        for (i = 0u; i < NSTEP; i++)
            if (memcmp(&trk[t].step[i], &empty_step, sizeof(step_t)) != 0)
                st_cnt++;
        ul_tlv_put_u16(&w, (uint16_t)NSTEP);
        ul_tlv_put_u16(&w, st_cnt);
        for (i = 0u; i < NSTEP; i++) {
            if (memcmp(&trk[t].step[i], &empty_step, sizeof(step_t)) != 0) {
                ul_tlv_put_u16(&w, (uint16_t)i);
                ul_tlv_put_bytes(&w, &trk[t].step[i], sizeof(step_t));
            }
        }

        for (i = 0u; i < NSTEP; i++)
            if (sk_step[t][i] != 0u)
                sk_cnt++;
        ul_tlv_put_u16(&w, sk_cnt);
        for (i = 0u; i < NSTEP; i++) {
            if (sk_step[t][i] != 0u) {
                ul_tlv_put_u16(&w, (uint16_t)i);
                ul_tlv_put_u16(&w, sk_step[t][i]);
            }
        }
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_end(&w, h_top);

    /* 3. SEQX: chain, motion, sgen (GEN LAB), ts_cfg/ts_step_acc, ul_arp_cfg, ul_mlane, ul_spice, sk_song_snd */
    h_top = ul_tlv_begin(&w, "SEQX");
    ul_tlv_write_chunk(&w, "CHIN", &chain_config, sizeof chain_config);
    ul_tlv_write_chunk(&w, "MOTN", &motion, sizeof motion);
    ul_tlv_write_chunk(&w, "SGEN", &sgen, sizeof sgen);
    {
        uint16_t n_acc = 0u;
        h_sub = ul_tlv_begin(&w, "TESS");
        /* v5.57 versioned TSV2 header (legacy unversioned TESS still loaded cleanly below) */
        ul_tlv_put_bytes(&w, "TSV2", 4u);
        ul_tlv_put_u16(&w, (uint16_t)sizeof ts_cfg);
        ul_tlv_put_bytes(&w, &ts_cfg, sizeof ts_cfg);
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        for (t = 0u; t < NTRK; t++)
            for (i = 0u; i < NSTEP; i++)
                if (ts_step_acc[t][i] != 0) n_acc++;
        ul_tlv_put_u16(&w, n_acc);
        for (t = 0u; t < NTRK; t++)
            for (i = 0u; i < NSTEP; i++)
                if (ts_step_acc[t][i] != 0) {
                    ul_tlv_put_u8(&w, (uint8_t)t);
                    ul_tlv_put_u16(&w, (uint16_t)i);
                    ul_tlv_put_u8(&w, (uint8_t)ts_step_acc[t][i]);
                }
        ul_tlv_end(&w, h_sub);
        /* v5.57 GLAB subchunk: unified 40-engine GEN LAB PRO + FL-GEN-EDIT + DX7 bank meta */
        h_sub = ul_tlv_begin(&w, "GLAB");
        ul_tlv_put_bytes(&w, "GLB1", 4u);
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_bytes(&w, ul_gen_trk, sizeof ul_gen_trk);
        ul_tlv_put_bytes(&w, ul_gen_expr, sizeof ul_gen_expr);
        ul_tlv_put_bytes(&w, ul_gen_quad, sizeof ul_gen_quad);
        ul_tlv_put_bytes(&w, ul_gen_row12, sizeof ul_gen_row12);
        ul_tlv_put_bytes(&w, ul_gen_life16, sizeof ul_gen_life16);
        ul_tlv_put_bytes(&w, ts_dx7_sel, sizeof ts_dx7_sel);
        ul_tlv_put_u32(&w, ts_dx7_used);
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_write_chunk(&w, "ARPC", ul_arp_cfg, sizeof ul_arp_cfg);
    {
        uint16_t n_ml = 0u;
        uint32_t l;
        h_sub = ul_tlv_begin(&w, "MLAN");
        ul_tlv_put_bytes(&w, ul_mlane_cfg, sizeof ul_mlane_cfg);
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_u8(&w, (uint8_t)UL_MLANES);
        for (t = 0u; t < NTRK; t++)
            for (l = 0u; l < UL_MLANES; l++)
                for (i = 0u; i < NSTEP; i++)
                    if (ul_mlane_val[t][l][i] != 0) n_ml++;
        ul_tlv_put_u16(&w, n_ml);
        for (t = 0u; t < NTRK; t++)
            for (l = 0u; l < UL_MLANES; l++)
                for (i = 0u; i < NSTEP; i++)
                    if (ul_mlane_val[t][l][i] != 0) {
                        ul_tlv_put_u8(&w, (uint8_t)t);
                        ul_tlv_put_u8(&w, (uint8_t)l);
                        ul_tlv_put_u16(&w, (uint16_t)i);
                        ul_tlv_put_u8(&w, (uint8_t)ul_mlane_val[t][l][i]);
                    }
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_write_chunk(&w, "SPIC", ul_spice_cfg, sizeof ul_spice_cfg);
    ul_tlv_write_chunk(&w, "FXRT", &ul_fx_route, sizeof ul_fx_route);
    ul_tlv_write_chunk(&w, "XMRP", &ul_xmorph, sizeof ul_xmorph);
#ifdef UNLEASHED_UL_ENV_LFO_PRO_H
    {
        uint8_t elpr_buf[sizeof ul_env_pro + sizeof ul_lfo_pro + sizeof ul_envf_pro + sizeof ul_mseg_sync];
        uint32_t eoff = 0u;
        memcpy(elpr_buf + eoff, ul_env_pro, sizeof ul_env_pro); eoff += (uint32_t)sizeof ul_env_pro;
        memcpy(elpr_buf + eoff, ul_lfo_pro, sizeof ul_lfo_pro); eoff += (uint32_t)sizeof ul_lfo_pro;
        memcpy(elpr_buf + eoff, ul_envf_pro, sizeof ul_envf_pro); eoff += (uint32_t)sizeof ul_envf_pro;
        memcpy(elpr_buf + eoff, ul_mseg_sync, sizeof ul_mseg_sync); eoff += (uint32_t)sizeof ul_mseg_sync;
        ul_tlv_write_chunk(&w, "ELPR", elpr_buf, eoff);
    }
    {
        uint8_t smx4_buf[sizeof ul_smat_via + sizeof ul_smat_key_lo + sizeof ul_smat_key_hi + sizeof ul_smat_slew];
        uint32_t soff = 0u;
        memcpy(smx4_buf + soff, ul_smat_via, sizeof ul_smat_via); soff += (uint32_t)sizeof ul_smat_via;
        memcpy(smx4_buf + soff, ul_smat_key_lo, sizeof ul_smat_key_lo); soff += (uint32_t)sizeof ul_smat_key_lo;
        memcpy(smx4_buf + soff, ul_smat_key_hi, sizeof ul_smat_key_hi); soff += (uint32_t)sizeof ul_smat_key_hi;
        memcpy(smx4_buf + soff, ul_smat_slew, sizeof ul_smat_slew); soff += (uint32_t)sizeof ul_smat_slew;
        ul_tlv_write_chunk(&w, "SMX4", smx4_buf, soff);
    }
#endif
#ifdef UNLEASHED_UL_TUBE_RACK_H
    {
        uint8_t tb[8u * 6u];
        for (t = 0u; t < 8u; t++) {
            tb[t * 6u + 0u] = ul_tube_rack[t].model;
            tb[t * 6u + 1u] = ul_tube_rack[t].adaa2;
            tb[t * 6u + 2u] = ul_tube_rack[t].drive;
            tb[t * 6u + 3u] = ul_tube_rack[t].bias;
            tb[t * 6u + 4u] = ul_tube_rack[t].sag;
            tb[t * 6u + 5u] = ul_tube_rack[t].mix;
        }
        ul_tlv_write_chunk(&w, "TUBR", tb, (uint32_t)sizeof tb);
    }
#endif
#ifdef UNLEASHED_UL_DUELL_VA_H
    {
        uint8_t db[8u * 6u];
        for (t = 0u; t < 8u; t++) {
            db[t * 6u + 0u] = ul_duell_va[t].enabled;
            db[t * 6u + 1u] = ul_duell_va[t].self_osc;
            db[t * 6u + 2u] = ul_duell_va[t].wavefold;
            db[t * 6u + 3u] = ul_duell_va[t].bass_guard;
            db[t * 6u + 4u] = ul_duell_va[t].unison_n;
            db[t * 6u + 5u] = ul_duell_va[t].unison_detune;
        }
        ul_tlv_write_chunk(&w, "DLVA", db, (uint32_t)sizeof db);
    }
#endif
#ifdef UNLEASHED_UL_AMBI_VBAP_H
    {
        uint8_t sb[8u * 4u];
        for (t = 0u; t < 8u; t++) {
            sb[t * 4u + 0u] = ul_spatial_cfg[t].mode;
            sb[t * 4u + 1u] = ul_spatial_cfg[t].az_q7;
            sb[t * 4u + 2u] = ul_spatial_cfg[t].el_q7;
            sb[t * 4u + 3u] = ul_spatial_cfg[t].rsv;
        }
        ul_tlv_write_chunk(&w, "SPAT", sb, (uint32_t)sizeof sb);
    }
#endif
#ifdef UNLEASHED_UL_FEM_CAVITY3D_H
    {
        uint8_t fb[8u * 5u];
        for (t = 0u; t < 8u; t++) {
            fb[t * 5u + 0u] = ul_fem_trk[t].enabled;
            fb[t * 5u + 1u] = ul_fem_trk[t].cav_id;
            fb[t * 5u + 2u] = ul_fem_trk[t].scale_q7;
            fb[t * 5u + 3u] = ul_fem_trk[t].damp_q7;
            fb[t * 5u + 4u] = ul_fem_trk[t].mix;
        }
        ul_tlv_write_chunk(&w, "FEM3", fb, (uint32_t)sizeof fb);
    }
#endif
#ifdef UNLEASHED_UL_ADD512_NEON_H
    {
        uint8_t ab[16];
        for (t = 0u; t < 8u; t++) {
            ab[t] = ul_add64_density[t];
            ab[8u + t] = ul_add64_sethares[t];
        }
        ul_tlv_write_chunk(&w, "ADD5", ab, (uint32_t)sizeof ab);
    }
#endif
#ifdef WSEQ_USR_NSEQ
    {
        uint8_t wb[4u * (1u + 16u * 5u) + NTRK];
        uint32_t o = 0u;
        wseq_ensure_usr_defaults();
        for (uint32_t u = 0u; u < 4u; u++) {
            wb[o++] = wseq_usr_seq[u].n;
            for (k = 0u; k < 16u; k++) {
                wb[o++] = wseq_usr_seq[u].st[k].wave;
                wb[o++] = (uint8_t)((int32_t)wseq_usr_seq[u].st[k].semi + 24);
                wb[o++] = wseq_usr_seq[u].st[k].lvl;
                wb[o++] = wseq_usr_seq[u].st[k].xfade_shape;
                wb[o++] = wseq_usr_seq[u].st[k].dur_q4;
            }
        }
        for (t = 0u; t < NTRK; t++) wb[o++] = wseq_trk_cfg[t].sync_div;
        ul_tlv_write_chunk(&w, "WSEQ", wb, o);
    }
#endif
#if FELUCCA_SLICE
    {
        uint8_t sb[NTRK * (SLC_AUTO * 4u + 1u)];
        uint32_t o = 0u;
        slc_scfg_ensure();
        for (t = 0u; t < NTRK; t++) {
            sb[o++] = slc_timelock[t] ? 1u : 0u;
            for (k = 0u; k < SLC_AUTO; k++) {
                sb[o++] = (uint8_t)((int32_t)slc_scfg[t][k].pitch_st + 24);
                sb[o++] = slc_scfg[t][k].gain;
                sb[o++] = slc_scfg[t][k].rev;
                sb[o++] = slc_scfg[t][k].choke_grp;
            }
        }
        ul_tlv_write_chunk(&w, "SLCF", sb, o);
    }
#endif
#ifdef UNLEASHED_ENG_SEEDS_C
    {
        /* Per track: 6 flags + 4*2 ms + 4*(4 ratio + 4 amp + mod + color) = 54 B */
        uint8_t sdb[NTRK * 54u];
        uint32_t o = 0u;
        for (t = 0u; t < NTRK; t++) {
            seeds_ensure_cfg(t);
            const seeds_trk_cfg_t *sc = &seeds_trk_cfg[t];
            sdb[o++] = sc->custom_wp_en ? 1u : 0u;
            sdb[o++] = sc->wp_auto_traj ? 1u : 0u;
            sdb[o++] = sc->wp_loop;
            sdb[o++] = sc->seed_env_mode;
            sdb[o++] = sc->seed_decay;
            sdb[o++] = sc->stereo_spread;
            for (k = 0u; k < 4u; k++) {
                sdb[o++] = (uint8_t)(sc->wp_ms[k] & 0xFFu);
                sdb[o++] = (uint8_t)((sc->wp_ms[k] >> 8) & 0xFFu);
            }
            for (uint32_t wi = 0u; wi < 4u; wi++) {
                const seeds_wp_t *wp = &sc->wp[wi];
                for (k = 0u; k < 4u; k++)
                    sdb[o++] = (uint8_t)clamp((int32_t)((wp->ratio[k] - 0.125f) * (255.0f / 15.875f) + 0.5f), 0, 255);
                for (k = 0u; k < 4u; k++)
                    sdb[o++] = (uint8_t)clamp((int32_t)(wp->amp[k] * 255.0f + 0.5f), 0, 255);
                sdb[o++] = (uint8_t)clamp((int32_t)(wp->mod_depth * (255.0f / 1.5f) + 0.5f), 0, 255);
                sdb[o++] = (uint8_t)clamp((int32_t)(wp->color * 255.0f + 0.5f), 0, 255);
            }
        }
        ul_tlv_write_chunk(&w, "SEED", sdb, o);
    }
#endif
#ifdef VEC_NW
    {
        /* Per track: 2 flags + 4x + 4y + 4*2 ms = 18 B */
        uint8_t vb[NTRK * 18u];
        uint32_t o = 0u;
        for (t = 0u; t < NTRK; t++) {
            vec_ensure_cfg(t);
            const vec_trk_cfg_t *vc = &vec_trk_cfg[t];
            vb[o++] = vc->env4_en ? 1u : 0u;
            vb[o++] = vc->env4_loop;
            for (k = 0u; k < 4u; k++) vb[o++] = (uint8_t)((int32_t)vc->env4_x[k] + 64);
            for (k = 0u; k < 4u; k++) vb[o++] = (uint8_t)((int32_t)vc->env4_y[k] + 64);
            for (k = 0u; k < 4u; k++) {
                vb[o++] = (uint8_t)(vc->env4_ms[k] & 0xFFu);
                vb[o++] = (uint8_t)((vc->env4_ms[k] >> 8) & 0xFFu);
            }
        }
        ul_tlv_write_chunk(&w, "VEC4", vb, o);
    }
#endif
#ifdef UNLEASHED_UL_WHEEL_B3_C
    {
        uint8_t b3[NTRK * 12u];
        uint32_t o = 0u;
        for (t = 0u; t < NTRK; t++) {
            wheel_b3_custom_t wc;
            ul_wheel_b3_get(t, &wc);
            b3[o++] = wc.custom_en ? 1u : 0u;
            for (k = 0u; k < 9u; k++) b3[o++] = wc.bars[k];
            b3[o++] = wc.cv_override;
            b3[o++] = wc.leslie_mic;
        }
        ul_tlv_write_chunk(&w, "B3CW", b3, o);
    }
#endif
#ifdef UNLEASHED_ENG_SUBHARM_C
    {
        uint8_t sh[NTRK * 9u];
        uint32_t o = 0u;
        for (t = 0u; t < NTRK; t++) {
            sh[o++] = subharm_trk_cfg[t].custom_en ? 1u : 0u;
            for (k = 0u; k < 4u; k++) sh[o++] = subharm_trk_cfg[t].div[k];
            for (k = 0u; k < 4u; k++) sh[o++] = subharm_trk_cfg[t].lvl[k];
        }
        ul_tlv_write_chunk(&w, "SHDV", sh, o);
    }
#endif
    {
        uint8_t ir[NTRK];
        for (t = 0u; t < NTRK; t++) ir[t] = ul_convl_trk_usr_sel[t];
        ul_tlv_write_chunk(&w, "IRCV", ir, NTRK);
    }
    {
        uint8_t fv[1u + NTRK * 51u];
        uint32_t o = 0u;
        fv[o++] = ul_sss_enabled ? 1u : 0u;
        for (t = 0u; t < NTRK; t++) {
            fv[o++] = ul_flavour[t].flavour;
            fv[o++] = (uint8_t)(ul_flavour[t].lock_mask & 0xFFu);
            fv[o++] = (uint8_t)((ul_flavour[t].lock_mask >> 8) & 0x0Fu);
            for (k = 0u; k < 12u; k++) {
                fv[o++] = (uint8_t)(ul_flavour[t].lock[k].cut + 64);
                fv[o++] = (uint8_t)(ul_flavour[t].lock[k].shp + 64);
                fv[o++] = (uint8_t)(ul_flavour[t].lock[k].pan + 64);
                fv[o++] = (uint8_t)(ul_flavour[t].lock[k].dec + 64);
            }
        }
        ul_tlv_write_chunk(&w, "FLVK", fv, o);
    }
    {
        uint32_t h_sq = ul_tlv_begin(&w, "SEQP");
        uint8_t seq_ver = 1u;
        ul_tlv_put_u8(&w, seq_ver);
#ifdef UL_SEQ_PRO_RT_H
        ul_tlv_put_u8(&w, ul_seq_arb_mask);
        ul_tlv_put_u8(&w, ul_seq_link_lmid);
#else
        ul_tlv_put_u8(&w, 0u);
        ul_tlv_put_u8(&w, 1u);
#endif
#ifdef UL_AI_SEQ_H
        ul_tlv_put_u8(&w, ul_groove_tensor.feel_idx);
        ul_tlv_put_u8(&w, ul_groove_tensor.intensity);
#else
        ul_tlv_put_u8(&w, 0u);
        ul_tlv_put_u8(&w, 0u);
#endif
#ifdef UL_CHORD_COND_H
        ul_tlv_put_u16(&w, (uint16_t)sizeof ul_ccond);
        ul_tlv_put_bytes(&w, &ul_ccond, (uint32_t)sizeof ul_ccond);
#else
        ul_tlv_put_u16(&w, 0u);
#endif
#ifdef UL_CANON_H
        ul_tlv_put_u16(&w, (uint16_t)sizeof ul_canon);
        ul_tlv_put_bytes(&w, ul_canon, (uint32_t)sizeof ul_canon);
#else
        ul_tlv_put_u16(&w, 0u);
#endif
#ifdef UL_POLYRHYTHM_H
        ul_tlv_put_u16(&w, (uint16_t)sizeof ul_poly_clk);
        ul_tlv_put_bytes(&w, ul_poly_clk, (uint32_t)sizeof ul_poly_clk);
#else
        ul_tlv_put_u16(&w, 0u);
#endif
#ifdef UL_STEP_MOD_H
        {
            uint16_t n_sm = 0u;
            uint32_t st, ch;
            for (t = 0u; t < 8u; t++)
                for (st = 0u; st < 1024u; st++)
                    if (ul_smod.mod[t][st]) n_sm++;
            ul_tlv_put_u16(&w, n_sm);
            for (t = 0u; t < 8u; t++)
                for (st = 0u; st < 1024u; st++)
                    if (ul_smod.mod[t][st]) {
                        ul_tlv_put_u8(&w, (uint8_t)t);
                        ul_tlv_put_u16(&w, (uint16_t)st);
                        ul_tlv_put_u16(&w, ul_smod.mod[t][st]);
                    }
            uint16_t n_ch = 0u;
            for (t = 0u; t < 8u; t++)
                for (ch = 0u; ch < UL_SCHAIN_MAX; ch++)
                    if (ul_smod.chains[t][ch].active) n_ch++;
            ul_tlv_put_u16(&w, n_ch);
            for (t = 0u; t < 8u; t++)
                for (ch = 0u; ch < UL_SCHAIN_MAX; ch++)
                    if (ul_smod.chains[t][ch].active) {
                        ul_tlv_put_u8(&w, (uint8_t)t);
                        ul_tlv_put_bytes(&w, &ul_smod.chains[t][ch], (uint32_t)sizeof(ul_stoch_chain_t));
                    }
        }
#else
        ul_tlv_put_u16(&w, 0u);
        ul_tlv_put_u16(&w, 0u);
#endif
#ifdef UL_STEP_MPE_H
        ul_tlv_put_u8(&w, ul_smpe.enabled_mask);
        ul_tlv_put_u16(&w, ul_smpe.count);
        for (i = 0u; i < ul_smpe.count && i < UL_SMPE_MAX; i++)
            ul_tlv_put_bytes(&w, &ul_smpe.rec[i], (uint32_t)sizeof(ul_smpe_rec_t));
#else
        ul_tlv_put_u8(&w, 0u);
        ul_tlv_put_u16(&w, 0u);
#endif
        ul_tlv_end(&w, h_sq);
    }
    ul_tlv_write_chunk(&w, "ARPS", ul_arp_v536, sizeof ul_arp_v536);
    ul_tlv_write_chunk(&w, "ARPP", ul_arp_snap, sizeof ul_arp_snap);
#ifdef UNLEASHED_UL_STRING_ARTIC_H
    ul_tlv_write_chunk(&w, "SART", ul_sartic_cfg, sizeof ul_sartic_cfg);
#endif
#ifdef UNLEASHED_UL_WAVESCAN_H
    ul_tlv_write_chunk(&w, "WSH8", ul_h8_ws, sizeof ul_h8_ws);
    ul_tlv_write_chunk(&w, "WSVT", ul_vtl_ws, sizeof ul_vtl_ws);
#endif
    {
        uint8_t auto_buf[768];
        uint32_t auto_len = ul_auto_serialize(auto_buf, (uint32_t)sizeof auto_buf);
        if (auto_len > 0u)
            ul_tlv_write_chunk(&w, "AUTO", auto_buf, auto_len);
    }
    {
        uint16_t n_ss = 0u;
        uint32_t r;
        h_sub = ul_tlv_begin(&w, "SKSS");
        for (r = 0u; r < CHAIN_ROWS; r++)
            for (t = 0u; t < NTRK; t++)
                if (sk_song_snd[r][t].on) n_ss++;
        ul_tlv_put_u16(&w, n_ss);
        for (r = 0u; r < CHAIN_ROWS; r++)
            for (t = 0u; t < NTRK; t++)
                if (sk_song_snd[r][t].on) {
                    ul_tlv_put_u16(&w, (uint16_t)r);
                    ul_tlv_put_u8(&w, (uint8_t)t);
                    ul_tlv_put_bytes(&w, &sk_song_snd[r][t], sizeof(sk_song_snd_t));
                }
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_end(&w, h_top);

    /* 4. MODX: 40-slot SMAT, ModPro (Komplex/Flavour/NLock+vars), LFO_SHP, MSEG, AR, Waypoints, Tape, OPQ, MPE, LFO2/CEXT */
    h_top = ul_tlv_begin(&w, "MODX");
    {
        h_sub = ul_tlv_begin(&w, "SMAT");
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_u8(&w, (uint8_t)UL_SMAT_SLOTS);
        ul_tlv_put_bytes(&w, ul_smat, sizeof ul_smat);
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_write_chunk(&w, "KMPX", ul_kmpx_cfg, sizeof ul_kmpx_cfg);
    ul_tlv_write_chunk(&w, "FLAV", ul_flav_cfg, sizeof ul_flav_cfg);
    {
        h_sub = ul_tlv_begin(&w, "NLOK");
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_u8(&w, (uint8_t)UL_NLOCK_MAX);
#ifdef UL_NLOCK_V2_DEFINED
        ul_tlv_put_u8(&w, (uint8_t)UL_NLOCK_VAR_MAX);
#else
        ul_tlv_put_u8(&w, 0u);
#endif
        ul_tlv_put_u8(&w, 0u);
        ul_tlv_put_bytes(&w, ul_nlock, sizeof ul_nlock);
#ifdef UL_NLOCK_V2_DEFINED
        ul_tlv_put_bytes(&w, ul_nlock_vars, sizeof ul_nlock_vars);
#endif
        ul_tlv_put_bytes(&w, ul_nlock_ui_note, NTRK);
        ul_tlv_put_bytes(&w, ul_nlock_ui_oct, NTRK);
        ul_tlv_put_bytes(&w, ul_nlock_ui_page, NTRK);
        ul_tlv_put_bytes(&w, ul_nlock_ui_var, NTRK);
        ul_tlv_put_bytes(&w, ul_kmpx_ui_sel, NTRK);
        ul_tlv_put_bytes(&w, ul_kmpx_ui_mode, NTRK);
        ul_tlv_put_bytes(&w, ul_smat_ui_slot, NTRK);
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_write_chunk(&w, "LSHP", ul_lfo_shp, sizeof ul_lfo_shp);
    ul_tlv_write_chunk(&w, "MSEG", ul_mseg_cfg, sizeof ul_mseg_cfg);
    ul_tlv_write_chunk(&w, "ARCF", ul_ar_cfg, sizeof ul_ar_cfg);
    {
        h_sub = ul_tlv_begin(&w, "WPTS");
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_u8(&w, (uint8_t)UL_FAV_N);
        ul_tlv_put_bytes(&w, ul_wpt_cfg, sizeof ul_wpt_cfg);
        ul_tlv_put_bytes(&w, ul_h8_tmpl_cfg, sizeof ul_h8_tmpl_cfg);
        ul_tlv_put_bytes(&w, ul_fav_slots, sizeof ul_fav_slots);
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_write_chunk(&w, "TAPE", ul_tape_cfg, sizeof ul_tape_cfg);
    {
        h_sub = ul_tlv_begin(&w, "OPQM");
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_bytes(&w, ul_opq, sizeof ul_opq);
        ul_tlv_put_bytes(&w, &ul_mpe_cfg, sizeof ul_mpe_cfg);
        ul_tlv_end(&w, h_sub);
    }
    {
        h_sub = ul_tlv_begin(&w, "LFO2");
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_bytes(&w, lfo2_cfg, sizeof lfo2_cfg);
        ul_tlv_put_bytes(&w, cext_cfg, sizeof cext_cfg);
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_end(&w, h_top);

    /* 5. ENGX: ul_ext, ul_ins3, ul_dual_cfg, ul_sx2_cfg+WTBL, h8, sing, lv, draw_flt, xyz, voc, usr_proj, mifx, v100, userdsp */
    h_top = ul_tlv_begin(&w, "ENGX");
    ul_tlv_write_chunk(&w, "ULEX", &ul_ext, sizeof ul_ext);
    ul_tlv_write_chunk(&w, "INS3", ul_ins3, sizeof ul_ins3);
    ul_tlv_write_chunk(&w, "DUAL", ul_dual_cfg, sizeof ul_dual_cfg);
#ifdef UNLEASHED_UL_MODX_STATE_H
    ul_tlv_write_chunk(&w, "MODX", ul_modx_cfg, sizeof ul_modx_cfg);
#endif
#ifdef UNLEASHED_UL_FFB914_H
    ul_tlv_write_chunk(&w, "F914", ul_ffb914_cfg, sizeof ul_ffb914_cfg);
#endif
    {
        h_sub = ul_tlv_begin(&w, "SX2C");
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_bytes(&w, ul_sx2_cfg, sizeof ul_sx2_cfg);
        ul_tlv_put_bytes(&w, ul_sx2_active, sizeof ul_sx2_active);
        ul_tlv_end(&w, h_sub);
    }
    {
        uint16_t nw = 0u;
        uint32_t s, o;
        h_sub = ul_tlv_begin(&w, "WTBL");
        for (t = 0u; t < NTRK; t++)
            for (s = 0u; s < 2u; s++)
                for (o = 0u; o < 3u; o++)
                    if (ul_sx2_wt_bind[t][s][o].wt_hash || ul_sx2_wt_bind[t][s][o].wt_name[0])
                        nw++;
        ul_tlv_put_u16(&w, nw);
        for (t = 0u; t < NTRK; t++)
            for (s = 0u; s < 2u; s++)
                for (o = 0u; o < 3u; o++) {
                    const ul_sx2_wt_bind_t *wb = &ul_sx2_wt_bind[t][s][o];
                    if (wb->wt_hash || wb->wt_name[0]) {
                        ul_tlv_put_u8(&w, (uint8_t)t);
                        ul_tlv_put_u8(&w, (uint8_t)s);
                        ul_tlv_put_u8(&w, (uint8_t)o);
                        ul_tlv_put_u8(&w, 0u);
                        ul_tlv_put_u32(&w, wb->wt_hash);
                        ul_tlv_put_bytes(&w, wb->wt_name, 24u);
                    }
                }
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_write_chunk(&w, "H8CF", ul_h8_cfg, sizeof ul_h8_cfg);
    ul_tlv_write_chunk(&w, "SING", ul_sing_cfg, sizeof ul_sing_cfg);
    ul_tlv_write_chunk(&w, "LVCF", ul_lv_cfg, sizeof ul_lv_cfg);
    ul_tlv_write_chunk(&w, "DFLT", ul_draw_flt, sizeof ul_draw_flt);
    ul_tlv_write_chunk(&w, "XYZC", ul_xyz_cfg, sizeof ul_xyz_cfg);
    ul_tlv_write_chunk(&w, "VOCC", ul_voc_cfg, sizeof ul_voc_cfg);
    {
        ul_usr_proj_t us[UL_USR_SMP_SLOTS];
        uint32_t s;
        memset(us, 0, sizeof us);
        for (s = 0u; s < UL_USR_SMP_SLOTS; s++) {
            if (ul_usr_meta[s].loaded) {
                us[s].active = 1u;
                memcpy(us[s].name, ul_usr_meta[s].name, UL_USR_NAME_LEN);
                us[s].root16 = ul_usr_meta[s].root16;
                us[s].loop_on = ul_usr_meta[s].loop_on;
                us[s].loop_s = ul_usr_meta[s].loop_s;
                us[s].loop_e = ul_usr_meta[s].loop_e;
            } else {
                us[s] = ul_usr_pend[s];
            }
        }
        ul_tlv_write_chunk(&w, "USRP", us, sizeof us);
    }
    ul_tlv_write_chunk(&w, "MIFX", &mifx, sizeof mifx);
    {
        h_sub = ul_tlv_begin(&w, "V100");
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_bytes(&w, ul_vitalis_dual, sizeof ul_vitalis_dual);
        ul_tlv_put_bytes(&w, ul_lfo_v100, sizeof ul_lfo_v100);
        ul_tlv_put_bytes(&w, ul_ins_v100, sizeof ul_ins_v100);
        ul_tlv_put_bytes(&w, &ul_scene_mat, sizeof ul_scene_mat);
        ul_tlv_put_bytes(&w, ul_osc_view_mode, sizeof ul_osc_view_mode);
        ul_tlv_end(&w, h_sub);
    }
    ul_tlv_write_chunk(&w, "UDSP", ul_user_dsp_cfg, sizeof ul_user_dsp_cfg);
    {
        h_sub = ul_tlv_begin(&w, "CRVF");
        ul_tlv_put_u8(&w, (uint8_t)NTRK);
        ul_tlv_put_bytes(&w, crv_filt, sizeof crv_filt);
        ul_tlv_put_bytes(&w, ul_slc_user_pat, sizeof ul_slc_user_pat);
        ul_tlv_end(&w, h_sub);
    }
    {
        h_sub = ul_tlv_begin(&w, "GENL");
        ul_tlv_put_u8(&w, 1u);
        ul_tlv_put_bytes(&w, &sgen, sizeof sgen);
        ul_tlv_put_bytes(&w, &sgen_th, sizeof sgen_th);
        ul_tlv_put_bytes(&w, &sgen_ma, sizeof sgen_ma);
        ul_tlv_put_bytes(&w, &sgen_sp, sizeof sgen_sp);
        ul_tlv_put_bytes(&w, &sgen_ch, sizeof sgen_ch);
        ul_tlv_put_u8(&w, sgen_l2d_custom);
        ul_tlv_put_bytes(&w, sgen_l2d_grid, sizeof sgen_l2d_grid);
        ul_tlv_end(&w, h_sub);
    }
    {
        uint32_t n_upnm = 0u;
        for (k = 0u; k < UP_SLOTS; k++)
            if (up_used(k) && up_long_name[k][0])
                n_upnm++;
        if (n_upnm > 0u) {
            h_sub = ul_tlv_begin(&w, "UPNM");
            ul_tlv_put_u8(&w, (uint8_t)n_upnm);
            for (k = 0u; k < UP_SLOTS; k++) {
                if (up_used(k) && up_long_name[k][0]) {
                    ul_tlv_put_u8(&w, (uint8_t)k);
                    ul_tlv_put_bytes(&w, up_long_name[k], 28u);
                }
            }
            ul_tlv_end(&w, h_sub);
        }
    }
    ul_tlv_end(&w, h_top);

    motion_unguard(f);

    if (w.overflow)
        return 0u;

    memcpy(buf, F12_MAGIC_STR, 4u);
    ul_f12_wr16(buf + 4u, (uint16_t)F12_VERSION);
    ul_f12_wr16(buf + 6u, (uint16_t)NTRK);
    ul_f12_wr32(buf + 8u, w.pos);
    ul_f12_wr32(buf + 12u, 0u);
    ul_f12_wr32(buf + 12u, ul_f12_hdr_crc32(buf, w.pos, 12u));
    return w.pos;
}

static int proj_load_f12(const uint8_t *buf, uint32_t len)
{
    uint16_t ver, hdr_ntrk;
    uint32_t total_len, crc_got, crc_exp, pos;
    char tag[4];
    const uint8_t *cd;
    uint32_t clen;
    int has_core = 0, has_trks = 0;
    uint32_t k, i;

    if (!buf || len < F12_HDR_SZ)
        return 0;
    if (memcmp(buf, F12_MAGIC_STR, 4u) != 0)
        return 0;
    ver = ul_f12_rd16(buf + 4u);
    hdr_ntrk = ul_f12_rd16(buf + 6u);
    total_len = ul_f12_rd32(buf + 8u);
    crc_got = ul_f12_rd32(buf + 12u);

    if (ver != F12_VERSION || hdr_ntrk == 0u || hdr_ntrk > 8u)
        return 0;
    if (total_len < F12_HDR_SZ || total_len > len)
        return 0;
    crc_exp = ul_f12_hdr_crc32(buf, total_len, 12u);
    if (crc_got != crc_exp)
        return 0;

    /* Pre-scan TLV framing and critical track engine validity before mutating runtime state */
    pos = F12_HDR_SZ;
    while (1) {
        int r = ul_tlv_next(buf, total_len, &pos, tag, &cd, &clen);
        if (r < 0) return 0;
        if (r == 0) break;
        if (memcmp(tag, "CORE", 4u) == 0) {
            if (clen < 12u) return 0;
            has_core = 1;
        } else if (memcmp(tag, "TRKS", 4u) == 0) {
            uint32_t sp = 0u;
            char stag[4];
            const uint8_t *sd;
            uint32_t slen;
            has_trks = 1;
            while (1) {
                int sr = ul_tlv_next(cd, clen, &sp, stag, &sd, &slen);
                if (sr < 0) return 0;
                if (sr == 0) break;
                if (memcmp(stag, "TRK0", 4u) == 0) {
                    if (slen < 10u) return 0;
                    if (sd[1] >= NENGINES) return 0;
                }
            }
        }
    }
    if (!has_core || !has_trks)
        return 0;

    /* Safe to swap live workstation state */
    mom_back(0);
    memset(drum_mute, 0, sizeof drum_mute);
    transport_req = 2;
    panic_req = (1u << NTRK) - 1u;
    fm1_irq_off();
    seq_stop();
    transport_req = 0;

    memset(motion_active, 0, sizeof motion_active);
    motion_base_valid = 0;
    chain_defaults(&chain_config);
    memset(&motion, 0, sizeof motion);
    ui.song_row = 0;

    for (k = 0u; k < NTRK; k++) {
        uint8_t de = (uint8_t)trk_def_engine(k);
        trk[k].eng_req = de;
        trk[k].preset = 0u;
        trk[k].user = 0u;
        trk_init_flag[k] = 0u;
        trk_ext_lib[k] = 0u;
        for (i = 0u; i < P_COUNT; i++)
            trk[k].p[i] = param_desc_of(de, i)->def;
        for (i = 0u; i < NSTEP; i++) {
            memset(&trk[k].step[i], 0, sizeof trk[k].step[i]);
            trk[k].step[i].time = ST_REST;
        }
        {
            uint8_t fv[FP_SIZE + 1u];
            fm6_unpack(FM6_INIT, fv);
            fm6_set_patch(k, fv);
            fm6_adopt(k);
        }
        ul_mac_v[k][0] = ul_mac_v[k][1] = ul_mac_v[k][2] = ul_mac_v[k][3] = 0;
        ul_mac_v[k][4] = ul_mac_v[k][5] = ul_mac_v[k][6] = ul_mac_v[k][7] = 0;
    }
    proj_f12_reset_ext_defaults();

    pos = F12_HDR_SZ;
    while (1) {
        int r = ul_tlv_next(buf, total_len, &pos, tag, &cd, &clen);
        if (r <= 0) break;

        if (memcmp(tag, "CORE", 4u) == 0) {
            uint16_t gc = ul_f12_rd16(cd);
            uint16_t sel = ul_f12_rd16(cd + 2u);
            uint8_t p_off = cd[4], p_lyr = cd[5], p_slo = cd[6], p_shi = cd[7];
            uint8_t c_ntrk = cd[9];
            uint32_t off = 12u;
            uint32_t g_lim = (gc < G_COUNT) ? gc : G_COUNT;
            if (off + (uint32_t)gc * 2u <= clen) {
                for (i = 0u; i < g_lim; i++) {
                    if (i != G_SLOT && i != G_LOAD && i != G_SAVE)
                        song.g[i] = (int16_t)clamp((int16_t)ul_f12_rd16(cd + off + i * 2u), GP[i].min, GP[i].max);
                }
                off += (uint32_t)gc * 2u;
            }
            if (off + c_ntrk <= clen) {
                for (i = 0u; i < c_ntrk && i < NTRK; i++)
                    song.mch[i] = (cd[off + i] < MCH_N) ? cd[off + i] : 0u;
                off += c_ntrk;
            }
            if (off + PROJ_NAME_LEN <= clen) {
                proj_name_get(proj_name, cd + off);
                off += PROJ_NAME_LEN;
            }
            if (off + (uint32_t)c_ntrk * 8u <= clen) {
                for (i = 0u; i < c_ntrk && i < NTRK; i++)
                    for (k = 0u; k < 8u; k++)
                        ul_mac_v[i][k] = (int8_t)cd[off + i * 8u + k];
            }
            song.sel = (uint8_t)(sel < NTRK ? sel : 0u);
            if (c_ntrk <= 4u && NTRK > 4u)
                p_off |= (uint8_t)PARTS_DEFAULT_OFF_MASK;
            parts_write(p_off, p_lyr, p_slo, p_shi);
            parts_normalize();
        } else if (memcmp(tag, "TRKS", 4u) == 0) {
            uint32_t sp = 0u;
            char stag[4];
            const uint8_t *sd;
            uint32_t slen;
            while (ul_tlv_next(cd, clen, &sp, stag, &sd, &slen) > 0) {
                if (memcmp(stag, "TRK0", 4u) == 0 && slen >= 10u) {
                    uint32_t ti = sd[0];
                    uint32_t e = ul_engine_resolve_alias(sd[1]);
                    uint8_t preset = sd[2], user = sd[3], init_f = sd[4];
                    uint16_t ext_l = ul_f12_rd16(sd + 6u);
                    uint16_t np = ul_f12_rd16(sd + 8u);
                    uint32_t off = 10u;
                    if (ti >= NTRK) continue;
                    trk[ti].eng_req = (uint8_t)e;
                    trk[ti].preset = (uint8_t)(ENGINES[e]->npresets ? (preset % ENGINES[e]->npresets) : 0u);
                    trk[ti].user = user;
                    trk_init_flag[ti] = init_f;
                    trk_ext_lib[ti] = ext_l;
                    if (off + (uint32_t)np * 2u <= slen) {
                        uint32_t plim = (np < P_COUNT) ? np : P_COUNT;
                        for (i = 0u; i < plim; i++) {
                            const param_desc_t *d = param_desc_of(e, i);
                            trk[ti].p[i] = (int16_t)param_fit(d, (int16_t)ul_f12_rd16(sd + off + i * 2u));
                        }
                        off += (uint32_t)np * 2u;
                    }
                    if (off + FM6_PACKED <= slen) {
                        uint8_t fv[FP_SIZE + 1u];
                        fm6_unpack(sd + off, fv);
                        fm6_set_patch(ti, fv);
                        fm6_adopt(ti);
                        off += FM6_PACKED;
                    }
                    if (off + 4u <= slen) {
                        uint16_t st_cnt = ul_f12_rd16(sd + off + 2u);
                        off += 4u;
                        for (i = 0u; i < st_cnt && off + 2u + sizeof(step_t) <= slen; i++) {
                            uint16_t si = ul_f12_rd16(sd + off);
                            off += 2u;
                            if (si < NSTEP)
                                memcpy(&trk[ti].step[si], sd + off, sizeof(step_t));
                            off += (uint32_t)sizeof(step_t);
                        }
                        proj_steps(trk[ti].step);
                    }
                    if (off + 2u <= slen) {
                        uint16_t sk_cnt = ul_f12_rd16(sd + off);
                        off += 2u;
                        for (i = 0u; i < sk_cnt && off + 4u <= slen; i++) {
                            uint16_t si = ul_f12_rd16(sd + off);
                            uint16_t val = ul_f12_rd16(sd + off + 2u);
                            off += 4u;
                            if (si < NSTEP)
                                sk_step[ti][si] = val;
                        }
                    }
                }
            }
        } else if (memcmp(tag, "SEQX", 4u) == 0) {
            uint32_t sp = 0u;
            char stag[4];
            const uint8_t *sd;
            uint32_t slen;
            while (ul_tlv_next(cd, clen, &sp, stag, &sd, &slen) > 0) {
                if (memcmp(stag, "CHIN", 4u) == 0 && slen == sizeof chain_config) {
                    memcpy(&chain_config, sd, sizeof chain_config);
                    chain_valid(&chain_config);
                } else if (memcmp(stag, "MOTN", 4u) == 0 && slen == sizeof motion) {
                    memcpy(&motion, sd, sizeof motion);
                    motion_valid(&motion);
                } else if (memcmp(stag, "SGEN", 4u) == 0 && slen > 0u && slen <= sizeof sgen) {
                    memset(&sgen, 0, sizeof sgen);
                    memcpy(&sgen, sd, slen);
                    sgen_ensure_defaults();
                } else if (memcmp(stag, "TESS", 4u) == 0 && slen >= 7u) {
                    uint32_t off = 0u, cfg_sz = (uint32_t)sizeof ts_cfg;
                    uint16_t n_acc;
                    if (slen >= 6u && memcmp(sd, "TSV2", 4u) == 0) {
                        uint16_t saved_sz = ul_f12_rd16(sd + 4u);
                        off = 6u;
                        if (off + saved_sz + 3u <= slen) {
                            memset(&ts_cfg, 0, sizeof ts_cfg);
                            memcpy(&ts_cfg, sd + off, saved_sz < cfg_sz ? saved_sz : cfg_sz);
                            off += saved_sz;
                        }
                    } else if (slen >= cfg_sz + 3u) {
                        memcpy(&ts_cfg, sd, cfg_sz);
                        off = cfg_sz;
                    } else if (slen >= (cfg_sz - 4u) + 3u) {
                        /* Legacy pre-v5.57 unversioned TESS chunk without 4-byte Architect tail */
                        memset(&ts_cfg, 0, sizeof ts_cfg);
                        memcpy(&ts_cfg, sd, cfg_sz - 4u);
                        off = cfg_sz - 4u;
                    }
                    if (off > 0u && off + 3u <= slen) {
                        off += 1u; /* ntrk */
                        n_acc = ul_f12_rd16(sd + off);
                        off += 2u;
                        for (i = 0u; i < n_acc && off + 4u <= slen; i++) {
                            uint8_t ti = sd[off];
                            uint16_t si = ul_f12_rd16(sd + off + 1u);
                            int8_t av = (int8_t)sd[off + 3u];
                            off += 4u;
                            if (ti < NTRK && si < NSTEP)
                                ts_step_acc[ti][si] = av;
                        }
                    }
                    ts_ensure_defaults();
                } else if (memcmp(stag, "GLAB", 4u) == 0 && slen >= 5u && memcmp(sd, "GLB1", 4u) == 0) {
                    uint32_t off = 5u; /* "GLB1" + ntrk */
                    if (off + sizeof ul_gen_trk <= slen) { memcpy(ul_gen_trk, sd + off, sizeof ul_gen_trk); off += (uint32_t)sizeof ul_gen_trk; }
                    if (off + sizeof ul_gen_expr <= slen) { memcpy(ul_gen_expr, sd + off, sizeof ul_gen_expr); off += (uint32_t)sizeof ul_gen_expr; }
                    if (off + sizeof ul_gen_quad <= slen) { memcpy(ul_gen_quad, sd + off, sizeof ul_gen_quad); off += (uint32_t)sizeof ul_gen_quad; }
                    if (off + sizeof ul_gen_row12 <= slen) { memcpy(ul_gen_row12, sd + off, sizeof ul_gen_row12); off += (uint32_t)sizeof ul_gen_row12; }
                    if (off + sizeof ul_gen_life16 <= slen) { memcpy(ul_gen_life16, sd + off, sizeof ul_gen_life16); off += (uint32_t)sizeof ul_gen_life16; }
                    if (off + sizeof ts_dx7_sel <= slen) { memcpy(ts_dx7_sel, sd + off, sizeof ts_dx7_sel); off += (uint32_t)sizeof ts_dx7_sel; }
                    if (off + 4u <= slen) {
                        ts_dx7_used = (uint32_t)sd[off] | ((uint32_t)sd[off+1u] << 8) | ((uint32_t)sd[off+2u] << 16) | ((uint32_t)sd[off+3u] << 24);
                    }
                    ul_gen_unified_inited = 1u;
                } else if (memcmp(stag, "ARPC", 4u) == 0 && slen <= sizeof ul_arp_cfg) {
                    memcpy(ul_arp_cfg, sd, slen);
                } else if (memcmp(stag, "MLAN", 4u) == 0 && slen >= sizeof ul_mlane_cfg + 4u) {
                    uint32_t off = (uint32_t)sizeof ul_mlane_cfg;
                    uint16_t n_ml;
                    memcpy(ul_mlane_cfg, sd, sizeof ul_mlane_cfg);
                    off += 2u; /* ntrk, lanes */
                    n_ml = ul_f12_rd16(sd + off);
                    off += 2u;
                    for (i = 0u; i < n_ml && off + 5u <= slen; i++) {
                        uint8_t ti = sd[off], li = sd[off + 1u];
                        uint16_t si = ul_f12_rd16(sd + off + 2u);
                        int8_t mv = (int8_t)sd[off + 4u];
                        off += 5u;
                        if (ti < NTRK && li < UL_MLANES && si < NSTEP)
                            ul_mlane_val[ti][li][si] = mv;
                    }
                } else if (memcmp(stag, "SPIC", 4u) == 0 && slen <= sizeof ul_spice_cfg) {
                    memcpy(ul_spice_cfg, sd, slen);
                } else if (memcmp(stag, "FXRT", 4u) == 0 && slen == sizeof ul_fx_route) {
                    memcpy(&ul_fx_route, sd, sizeof ul_fx_route);
                } else if (memcmp(stag, "XMRP", 4u) == 0 && slen == sizeof ul_xmorph) {
                    memcpy(&ul_xmorph, sd, sizeof ul_xmorph);
#ifdef UNLEASHED_UL_ENV_LFO_PRO_H
                } else if (memcmp(stag, "ELPR", 4u) == 0) {
                    const uint32_t full_sz = (uint32_t)(sizeof ul_env_pro + sizeof ul_lfo_pro + sizeof ul_envf_pro + sizeof ul_mseg_sync);
                    if (slen == full_sz) {
                        uint32_t eoff = 0u;
                        memcpy(ul_env_pro, sd + eoff, sizeof ul_env_pro); eoff += (uint32_t)sizeof ul_env_pro;
                        memcpy(ul_lfo_pro, sd + eoff, sizeof ul_lfo_pro); eoff += (uint32_t)sizeof ul_lfo_pro;
                        memcpy(ul_envf_pro, sd + eoff, sizeof ul_envf_pro); eoff += (uint32_t)sizeof ul_envf_pro;
                        memcpy(ul_mseg_sync, sd + eoff, sizeof ul_mseg_sync);
                    } else if (slen == sizeof ul_env_pro) {
                        memcpy(ul_env_pro, sd, sizeof ul_env_pro);
                        memset(ul_lfo_pro, 0, sizeof ul_lfo_pro);
                        memset(ul_mseg_sync, 0, sizeof ul_mseg_sync);
                    }
                } else if (memcmp(stag, "SMX4", 4u) == 0 &&
                           slen == sizeof ul_smat_via + sizeof ul_smat_key_lo + sizeof ul_smat_key_hi + sizeof ul_smat_slew) {
                    uint32_t soff = 0u;
                    memcpy(ul_smat_via, sd + soff, sizeof ul_smat_via); soff += (uint32_t)sizeof ul_smat_via;
                    memcpy(ul_smat_key_lo, sd + soff, sizeof ul_smat_key_lo); soff += (uint32_t)sizeof ul_smat_key_lo;
                    memcpy(ul_smat_key_hi, sd + soff, sizeof ul_smat_key_hi); soff += (uint32_t)sizeof ul_smat_key_hi;
                    memcpy(ul_smat_slew, sd + soff, sizeof ul_smat_slew);
#endif
#ifdef UNLEASHED_UL_TUBE_RACK_H
                } else if (memcmp(stag, "TUBR", 4u) == 0 && slen == 8u * 6u) {
                    ul_tube_rack_init();
                    for (uint32_t ti_r = 0u; ti_r < 8u; ti_r++) {
                        ul_tube_rack[ti_r].model = sd[ti_r * 6u + 0u];
                        ul_tube_rack[ti_r].adaa2 = sd[ti_r * 6u + 1u];
                        ul_tube_rack[ti_r].drive = sd[ti_r * 6u + 2u];
                        ul_tube_rack[ti_r].bias  = sd[ti_r * 6u + 3u];
                        ul_tube_rack[ti_r].sag   = sd[ti_r * 6u + 4u];
                        ul_tube_rack[ti_r].mix   = sd[ti_r * 6u + 5u];
                    }
#endif
#ifdef UNLEASHED_UL_DUELL_VA_H
                } else if (memcmp(stag, "DLVA", 4u) == 0 && slen == 8u * 6u) {
                    ul_duell_va_init();
                    for (uint32_t ti_d = 0u; ti_d < 8u; ti_d++) {
                        ul_duell_va[ti_d].enabled       = sd[ti_d * 6u + 0u];
                        ul_duell_va[ti_d].self_osc      = sd[ti_d * 6u + 1u];
                        ul_duell_va[ti_d].wavefold      = sd[ti_d * 6u + 2u];
                        ul_duell_va[ti_d].bass_guard    = sd[ti_d * 6u + 3u];
                        ul_duell_va[ti_d].unison_n      = sd[ti_d * 6u + 4u];
                        ul_duell_va[ti_d].unison_detune = sd[ti_d * 6u + 5u];
                    }
#endif
#ifdef UNLEASHED_UL_AMBI_VBAP_H
                } else if (memcmp(stag, "SPAT", 4u) == 0 && slen == 8u * 4u) {
                    ul_spatial_init();
                    for (uint32_t ti_s = 0u; ti_s < 8u; ti_s++) {
                        ul_spatial_cfg[ti_s].mode  = sd[ti_s * 4u + 0u];
                        ul_spatial_cfg[ti_s].az_q7 = sd[ti_s * 4u + 1u];
                        ul_spatial_cfg[ti_s].el_q7 = sd[ti_s * 4u + 2u];
                        ul_spatial_cfg[ti_s].rsv   = sd[ti_s * 4u + 3u];
                    }
#endif
#ifdef UNLEASHED_UL_FEM_CAVITY3D_H
                } else if (memcmp(stag, "FEM3", 4u) == 0 && slen == 8u * 5u) {
                    ul_fem_trk_init();
                    for (uint32_t ti_f = 0u; ti_f < 8u; ti_f++) {
                        ul_fem_trk[ti_f].enabled  = sd[ti_f * 5u + 0u];
                        ul_fem_trk[ti_f].cav_id   = sd[ti_f * 5u + 1u];
                        ul_fem_trk[ti_f].scale_q7 = sd[ti_f * 5u + 2u];
                        ul_fem_trk[ti_f].damp_q7  = sd[ti_f * 5u + 3u];
                        ul_fem_trk[ti_f].mix      = sd[ti_f * 5u + 4u];
                        ul_fem_trk[ti_f].dirty    = 1u;
                    }
#endif
#ifdef UNLEASHED_UL_ADD512_NEON_H
                } else if (memcmp(stag, "ADD5", 4u) == 0 && slen == 16u) {
                    for (uint32_t ti_a = 0u; ti_a < 8u; ti_a++) {
                        ul_add64_density[ti_a] = sd[ti_a] > 2u ? 2u : sd[ti_a];
                        ul_add64_sethares[ti_a] = sd[8u + ti_a] ? 1u : 0u;
                    }
#endif
#ifdef WSEQ_USR_NSEQ
                } else if (memcmp(stag, "WSEQ", 4u) == 0 && slen == (4u * (1u + 16u * 5u) + NTRK)) {
                    uint32_t o = 0u;
                    wseq_ensure_usr_defaults();
                    for (uint32_t u = 0u; u < 4u; u++) {
                        ul_wseq_set_seq_len(u, sd[o++]);
                        for (uint32_t st = 0u; st < 16u; st++) {
                            uint8_t wv = sd[o++];
                            int8_t sm = (int8_t)((int32_t)sd[o++] - 24);
                            uint8_t lv = sd[o++];
                            uint8_t xf = sd[o++];
                            uint8_t dq = sd[o++];
                            ul_wseq_set_step(u, st, wv, sm, lv, xf, dq);
                        }
                    }
                    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++)
                        ul_wseq_set_sync_div(ti_p, sd[o++]);
#endif
#if FELUCCA_SLICE
                } else if (memcmp(stag, "SLCF", 4u) == 0 && slen == NTRK * (SLC_AUTO * 4u + 1u)) {
                    uint32_t o = 0u;
                    slc_scfg_ensure();
                    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) {
                        slc_set_timelock(ti_p, sd[o++]);
                        for (uint32_t j = 0u; j < SLC_AUTO; j++) {
                            int8_t ps = (int8_t)((int32_t)sd[o++] - 24);
                            uint8_t gn = sd[o++];
                            uint8_t rv = sd[o++];
                            uint8_t ch = sd[o++];
                            slc_set_slice_cfg(ti_p, j, ps, gn, rv, ch);
                        }
                    }
#endif
#ifdef UNLEASHED_ENG_SEEDS_C
                } else if (memcmp(stag, "SEED", 4u) == 0 && slen == NTRK * 54u) {
                    uint32_t o = 0u;
                    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) {
                        seeds_ensure_cfg(ti_p);
                        uint8_t cen = sd[o++] ? 1u : 0u;
                        uint8_t atj = sd[o++];
                        uint8_t lp  = sd[o++];
                        uint8_t em  = sd[o++];
                        uint8_t dc  = sd[o++];
                        uint8_t sp  = sd[o++];
                        uint16_t ms4[4];
                        for (uint32_t j = 0u; j < 4u; j++) {
                            ms4[j] = (uint16_t)(sd[o] | ((uint16_t)sd[o + 1u] << 8));
                            o += 2u;
                        }
                        ul_seeds_set_wp_traj(ti_p, atj, lp, ms4);
                        ul_seeds_set_seed_env(ti_p, em, dc, sp);
                        for (uint32_t wi = 0u; wi < 4u; wi++) {
                            float r4[4], a4[4];
                            for (uint32_t j = 0u; j < 4u; j++) r4[j] = 0.125f + ((float)sd[o++] / 255.0f) * 15.875f;
                            for (uint32_t j = 0u; j < 4u; j++) a4[j] = (float)sd[o++] / 255.0f;
                            float md = ((float)sd[o++] / 255.0f) * 1.5f;
                            float cl = (float)sd[o++] / 255.0f;
                            ul_seeds_set_waypoint(ti_p, wi, r4, a4, md, cl);
                        }
                        seeds_trk_cfg[ti_p].custom_wp_en = cen;
                    }
#endif
#ifdef VEC_NW
                } else if (memcmp(stag, "VEC4", 4u) == 0 && slen == NTRK * 18u) {
                    uint32_t o = 0u;
                    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) {
                        uint8_t en = sd[o++];
                        uint8_t lp = sd[o++];
                        int8_t x4[4], y4[4];
                        uint16_t ms4[4];
                        for (uint32_t j = 0u; j < 4u; j++) x4[j] = (int8_t)((int32_t)sd[o++] - 64);
                        for (uint32_t j = 0u; j < 4u; j++) y4[j] = (int8_t)((int32_t)sd[o++] - 64);
                        for (uint32_t j = 0u; j < 4u; j++) {
                            ms4[j] = (uint16_t)(sd[o] | ((uint16_t)sd[o + 1u] << 8));
                            o += 2u;
                        }
                        ul_vec_set_env4(ti_p, en, lp, x4, y4, ms4);
                    }
#endif
#ifdef UNLEASHED_UL_WHEEL_B3_C
                } else if (memcmp(stag, "B3CW", 4u) == 0 && slen == NTRK * 12u) {
                    uint32_t o = 0u;
                    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) {
                        uint8_t en = sd[o++];
                        uint8_t b9[9];
                        for (uint32_t j = 0u; j < 9u; j++) b9[j] = sd[o++];
                        uint8_t cv = sd[o++];
                        uint8_t mc = sd[o++];
                        ul_wheel_b3_set_custom(ti_p, en, b9, cv, mc);
                    }
#endif
#ifdef UNLEASHED_ENG_SUBHARM_C
                } else if (memcmp(stag, "SHDV", 4u) == 0 && slen == NTRK * 9u) {
                    uint32_t o = 0u;
                    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) {
                        uint8_t en = sd[o++];
                        uint8_t d4[4], l4[4];
                        for (uint32_t j = 0u; j < 4u; j++) d4[j] = sd[o++];
                        for (uint32_t j = 0u; j < 4u; j++) l4[j] = sd[o++];
                        ul_subharm_set_cfg(ti_p, en, d4, l4);
                    }
#endif
                } else if (memcmp(stag, "IRCV", 4u) == 0 && slen == NTRK) {
                    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++)
                        ul_convl_trk_usr_sel[ti_p] = sd[ti_p] < UL_UPOLS_TOTAL_IRS ? sd[ti_p] : 0u;
                } else if (memcmp(stag, "FLVK", 4u) == 0 && slen == (1u + NTRK * 51u)) {
                    uint32_t o = 0u;
                    ul_sss_enabled = sd[o++] ? 1u : 0u;
                    for (uint32_t ti_p = 0u; ti_p < NTRK; ti_p++) {
                        uint8_t flv = sd[o++];
                        uint16_t mk = (uint16_t)(sd[o] | ((uint16_t)sd[o + 1u] << 8));
                        o += 2u;
                        ul_flavour_set_amt(ti_p, flv);
                        ul_flavour[ti_p].lock_mask = mk & 0x0FFFu;
                        for (uint32_t j = 0u; j < 12u; j++) {
                            ul_flavour[ti_p].lock[j].cut = (int8_t)((int32_t)sd[o++] - 64);
                            ul_flavour[ti_p].lock[j].shp = (int8_t)((int32_t)sd[o++] - 64);
                            ul_flavour[ti_p].lock[j].pan = (int8_t)((int32_t)sd[o++] - 64);
                            ul_flavour[ti_p].lock[j].dec = (int8_t)((int32_t)sd[o++] - 64);
                        }
                    }
                } else if (memcmp(stag, "SEQP", 4u) == 0 && slen >= 11u) {
                    uint32_t off = 1u; /* skip version byte */
#ifdef UL_SEQ_PRO_RT_H
                    ul_seq_arb_mask = sd[off];
                    ul_seq_link_lmid = sd[off + 1u];
#endif
                    off += 2u;
#ifdef UL_AI_SEQ_H
                    ul_groove_feel_set(sd[off], sd[off + 1u]);
#endif
                    off += 2u;
                    if (off + 2u <= slen) {
                        uint16_t sz = ul_f12_rd16(sd + off); off += 2u;
                        if (off + sz > slen) break;
#ifdef UL_CHORD_COND_H
                        if (sz == sizeof ul_ccond) memcpy(&ul_ccond, sd + off, sz);
#endif
                        off += sz;
                    }
                    if (off + 2u <= slen) {
                        uint16_t sz = ul_f12_rd16(sd + off); off += 2u;
                        if (off + sz > slen) break;
#ifdef UL_CANON_H
                        if (sz == sizeof ul_canon) memcpy(ul_canon, sd + off, sz);
#endif
                        off += sz;
                    }
                    if (off + 2u <= slen) {
                        uint16_t sz = ul_f12_rd16(sd + off); off += 2u;
                        if (off + sz > slen) break;
#ifdef UL_POLYRHYTHM_H
                        if (sz == sizeof ul_poly_clk) memcpy(ul_poly_clk, sd + off, sz);
#endif
                        off += sz;
                    }
                    if (off + 2u <= slen) {
                        uint16_t n_sm = ul_f12_rd16(sd + off); off += 2u;
                        for (uint32_t mi = 0u; mi < n_sm && off + 5u <= slen; mi++) {
                            uint8_t ti_m = sd[off];
                            uint16_t si_m = ul_f12_rd16(sd + off + 1u);
                            uint16_t val_m = ul_f12_rd16(sd + off + 3u);
                            off += 5u;
#ifdef UL_STEP_MOD_H
                            if (ti_m < 8u && si_m < 1024u) ul_smod.mod[ti_m][si_m] = val_m;
#else
                            (void)ti_m; (void)si_m; (void)val_m;
#endif
                        }
                    }
                    if (off + 2u <= slen) {
                        uint16_t n_ch = ul_f12_rd16(sd + off); off += 2u;
#ifdef UL_STEP_MOD_H
                        uint8_t ch_cnt[8] = {0};
                        for (uint32_t ci = 0u; ci < n_ch && off + 1u + sizeof(ul_stoch_chain_t) <= slen; ci++) {
                            uint8_t ti_c = sd[off++];
                            if (ti_c < 8u && ch_cnt[ti_c] < UL_SCHAIN_MAX) {
                                memcpy(&ul_smod.chains[ti_c][ch_cnt[ti_c]++], sd + off, sizeof(ul_stoch_chain_t));
                            }
                            off += (uint32_t)sizeof(ul_stoch_chain_t);
                        }
#else
                        (void)n_ch;
#endif
                    }
                    if (off + 3u <= slen) {
                        uint8_t emask = sd[off++];
                        uint16_t n_mp = ul_f12_rd16(sd + off); off += 2u;
#ifdef UL_STEP_MPE_H
                        ul_smpe.enabled_mask = emask;
                        ul_smpe.count = 0u;
                        for (uint32_t pi = 0u; pi < n_mp && pi < UL_SMPE_MAX && off + sizeof(ul_smpe_rec_t) <= slen; pi++) {
                            memcpy(&ul_smpe.rec[ul_smpe.count++], sd + off, sizeof(ul_smpe_rec_t));
                            off += (uint32_t)sizeof(ul_smpe_rec_t);
                        }
#else
                        (void)emask; (void)n_mp;
#endif
                    }
                } else if (memcmp(stag, "ARPS", 4u) == 0 && slen == sizeof ul_arp_v536) {
                    memcpy(ul_arp_v536, sd, sizeof ul_arp_v536);
                } else if (memcmp(stag, "ARPP", 4u) == 0 && slen == sizeof ul_arp_snap) {
                    memcpy(ul_arp_snap, sd, sizeof ul_arp_snap);
#ifdef UNLEASHED_UL_STRING_ARTIC_H
                } else if (memcmp(stag, "SART", 4u) == 0 && slen == sizeof ul_sartic_cfg) {
                    memcpy(ul_sartic_cfg, sd, sizeof ul_sartic_cfg);
#endif
#ifdef UNLEASHED_UL_WAVESCAN_H
                } else if (memcmp(stag, "WSH8", 4u) == 0 && slen == sizeof ul_h8_ws) {
                    memcpy(ul_h8_ws, sd, sizeof ul_h8_ws);
                } else if (memcmp(stag, "WSVT", 4u) == 0 && slen == sizeof ul_vtl_ws) {
                    memcpy(ul_vtl_ws, sd, sizeof ul_vtl_ws);
#endif
                } else if (memcmp(stag, "AUTO", 4u) == 0) {
                    (void)ul_auto_deserialize(sd, slen);
                } else if (memcmp(stag, "SKSS", 4u) == 0 && slen >= 2u) {
                    uint16_t n_ss = ul_f12_rd16(sd);
                    uint32_t off = 2u;
                    for (i = 0u; i < n_ss && off + 3u + sizeof(sk_song_snd_t) <= slen; i++) {
                        uint16_t r = ul_f12_rd16(sd + off);
                        uint8_t ti = sd[off + 2u];
                        off += 3u;
                        if (r < CHAIN_ROWS && ti < NTRK)
                            memcpy(&sk_song_snd[r][ti], sd + off, sizeof(sk_song_snd_t));
                        off += (uint32_t)sizeof(sk_song_snd_t);
                    }
                }
            }
        } else if (memcmp(tag, "MODX", 4u) == 0) {
            uint32_t sp = 0u;
            char stag[4];
            const uint8_t *sd;
            uint32_t slen;
            while (ul_tlv_next(cd, clen, &sp, stag, &sd, &slen) > 0) {
                if (memcmp(stag, "SMAT", 4u) == 0 && slen >= 2u) {
                    uint8_t s_ntrk = sd[0], s_slots = sd[1];
                    uint32_t off = 2u, t, sl;
                    for (t = 0u; t < s_ntrk; t++) {
                        for (sl = 0u; sl < s_slots; sl++) {
                            if (off + sizeof(ul_smod_slot_t) > slen) break;
                            if (t < NTRK && sl < UL_SMAT_SLOTS)
                                memcpy(&ul_smat[t][sl], sd + off, sizeof(ul_smod_slot_t));
                            off += (uint32_t)sizeof(ul_smod_slot_t);
                        }
                    }
                    for (t = 0u; t < NTRK; t++) ul_smat_refresh_flags(t);
                } else if (memcmp(stag, "KMPX", 4u) == 0 && slen <= sizeof ul_kmpx_cfg) {
                    memcpy(ul_kmpx_cfg, sd, slen);
                } else if (memcmp(stag, "FLAV", 4u) == 0 && slen <= sizeof ul_flav_cfg) {
                    memcpy(ul_flav_cfg, sd, slen);
                } else if (memcmp(stag, "NLOK", 4u) == 0 && slen >= 4u) {
                    uint8_t n_ntrk = sd[0], n_max = sd[1], n_vmax = sd[2];
                    uint32_t off = 4u, t;
                    uint32_t r_bytes = (uint32_t)n_ntrk * (uint32_t)n_max * (uint32_t)sizeof(ul_nlock_rule_t);
                    if (off + r_bytes <= slen) {
                        for (t = 0u; t < n_ntrk && t < NTRK; t++) {
                            uint32_t cp = (n_max < UL_NLOCK_MAX) ? n_max : UL_NLOCK_MAX;
                            memcpy(ul_nlock[t], sd + off + t * n_max * sizeof(ul_nlock_rule_t), cp * sizeof(ul_nlock_rule_t));
                        }
                        off += r_bytes;
                    }
#ifdef UL_NLOCK_V2_DEFINED
                    if (n_vmax > 0u) {
                        uint32_t v_bytes = (uint32_t)n_ntrk * (uint32_t)n_vmax * (uint32_t)sizeof(ul_nlock_var_t);
                        if (off + v_bytes <= slen) {
                            for (t = 0u; t < n_ntrk && t < NTRK; t++) {
                                uint32_t cp = (n_vmax < UL_NLOCK_VAR_MAX) ? n_vmax : UL_NLOCK_VAR_MAX;
                                memcpy(ul_nlock_vars[t], sd + off + t * n_vmax * sizeof(ul_nlock_var_t), cp * sizeof(ul_nlock_var_t));
                            }
                            off += v_bytes;
                        }
                    }
                    ul_nlock_v2_inited = 1u;
#endif
                    if (off + n_ntrk * 7u <= slen) {
                        uint32_t cp = (n_ntrk < NTRK) ? n_ntrk : NTRK;
                        memcpy(ul_nlock_ui_note, sd + off, cp); off += n_ntrk;
                        memcpy(ul_nlock_ui_oct,  sd + off, cp); off += n_ntrk;
                        memcpy(ul_nlock_ui_page, sd + off, cp); off += n_ntrk;
                        memcpy(ul_nlock_ui_var,  sd + off, cp); off += n_ntrk;
                        memcpy(ul_kmpx_ui_sel,   sd + off, cp); off += n_ntrk;
                        memcpy(ul_kmpx_ui_mode,  sd + off, cp); off += n_ntrk;
                        memcpy(ul_smat_ui_slot,  sd + off, cp); off += n_ntrk;
                    }
                    ul_modpro_inited = 1u;
                    for (t = 0u; t < NTRK; t++) {
                        ul_nlock_rebuild_lut(t);
#ifdef UL_NLOCK_V2_DEFINED
                        ul_nlock_v2_refresh_flags(t);
#endif
                    }
                } else if (memcmp(stag, "LSHP", 4u) == 0 && slen <= sizeof ul_lfo_shp) {
                    memcpy(ul_lfo_shp, sd, slen);
                } else if (memcmp(stag, "MSEG", 4u) == 0 && slen <= sizeof ul_mseg_cfg) {
                    memcpy(ul_mseg_cfg, sd, slen);
                } else if (memcmp(stag, "ARCF", 4u) == 0 && slen <= sizeof ul_ar_cfg) {
                    memcpy(ul_ar_cfg, sd, slen);
                } else if (memcmp(stag, "WPTS", 4u) == 0 && slen >= 2u) {
                    uint8_t wn = sd[0], fn = sd[1];
                    uint32_t off = 2u;
                    uint32_t wb = (uint32_t)wn * (uint32_t)sizeof(ul_wp_trk_t);
                    uint32_t hb = (uint32_t)wn * (uint32_t)sizeof(ul_h8_tmpl_trk_t);
                    uint32_t fb = (uint32_t)fn * (uint32_t)sizeof(ul_fav_slot_t);
                    if (off + wb <= slen) {
                        memcpy(ul_wpt_cfg, sd + off, wb <= sizeof ul_wpt_cfg ? wb : sizeof ul_wpt_cfg);
                        off += wb;
                    }
                    if (off + hb <= slen) {
                        memcpy(ul_h8_tmpl_cfg, sd + off, hb <= sizeof ul_h8_tmpl_cfg ? hb : sizeof ul_h8_tmpl_cfg);
                        off += hb;
                    }
                    if (off + fb <= slen)
                        memcpy(ul_fav_slots, sd + off, fb <= sizeof ul_fav_slots ? fb : sizeof ul_fav_slots);
                } else if (memcmp(stag, "TAPE", 4u) == 0 && slen <= sizeof ul_tape_cfg) {
                    memcpy(ul_tape_cfg, sd, slen);
                } else if (memcmp(stag, "OPQM", 4u) == 0 && slen >= 1u) {
                    uint8_t on = sd[0];
                    uint32_t off = 1u;
                    uint32_t ob = (uint32_t)on * (uint32_t)sizeof ul_opq[0];
                    if (off + ob <= slen) {
                        memcpy(ul_opq, sd + off, ob <= sizeof ul_opq ? ob : sizeof ul_opq);
                        off += ob;
                    }
                    if (off + sizeof ul_mpe_cfg <= slen)
                        memcpy(&ul_mpe_cfg, sd + off, sizeof ul_mpe_cfg);
                    ul_mpe_inited = 0u;
                    ul_mpe_ensure_defaults();
                } else if (memcmp(stag, "LFO2", 4u) == 0 && slen >= 1u) {
                    uint8_t ln = sd[0];
                    uint32_t off = 1u;
                    uint32_t lb = (uint32_t)ln * (uint32_t)sizeof(lfo2_cfg_t);
                    uint32_t cb = (uint32_t)ln * (uint32_t)sizeof(cext_cfg_t);
                    if (off + lb <= slen) {
                        memcpy(lfo2_cfg, sd + off, lb <= sizeof lfo2_cfg ? lb : sizeof lfo2_cfg);
                        off += lb;
                    }
                    if (off + cb <= slen)
                        memcpy(cext_cfg, sd + off, cb <= sizeof cext_cfg ? cb : sizeof cext_cfg);
                }
            }
        } else if (memcmp(tag, "ENGX", 4u) == 0) {
            uint32_t sp = 0u;
            char stag[4];
            const uint8_t *sd;
            uint32_t slen;
            while (ul_tlv_next(cd, clen, &sp, stag, &sd, &slen) > 0) {
                if (memcmp(stag, "ULEX", 4u) == 0 && slen == sizeof ul_ext) {
                    memcpy(&ul_ext, sd, sizeof ul_ext);
                    ul_ext_ins2_normalize();
                } else if (memcmp(stag, "INS3", 4u) == 0 && slen <= sizeof ul_ins3) {
                    memcpy(ul_ins3, sd, slen);
                } else if (memcmp(stag, "DUAL", 4u) == 0 && slen <= sizeof ul_dual_cfg) {
                    memcpy(ul_dual_cfg, sd, slen);
#ifdef UNLEASHED_UL_MODX_STATE_H
                } else if (memcmp(stag, "MODX", 4u) == 0 && slen <= sizeof ul_modx_cfg) {
                    memcpy(ul_modx_cfg, sd, slen);
#endif
#ifdef UNLEASHED_UL_FFB914_H
                } else if (memcmp(stag, "F914", 4u) == 0 && slen <= sizeof ul_ffb914_cfg) {
                    memcpy(ul_ffb914_cfg, sd, slen);
#endif
                } else if (memcmp(stag, "SX2C", 4u) == 0 && slen >= 1u) {
                    uint8_t sn = sd[0];
                    uint32_t off = 1u;
                    uint32_t sb = (uint32_t)sn * (uint32_t)sizeof(ul_sx2_cfg_t);
                    if (off + sb <= slen) {
                        memcpy(ul_sx2_cfg, sd + off, sb <= sizeof ul_sx2_cfg ? sb : sizeof ul_sx2_cfg);
                        off += sb;
                    }
                    if (off + sn <= slen)
                        memcpy(ul_sx2_active, sd + off, sn <= NTRK ? sn : NTRK);
                } else if (memcmp(stag, "WTBL", 4u) == 0 && slen >= 2u) {
                    uint16_t nw = ul_f12_rd16(sd);
                    uint32_t off = 2u;
                    for (i = 0u; i < nw && off + 32u <= slen; i++) {
                        uint8_t ti = sd[off], s = sd[off + 1u], o = sd[off + 2u];
                        uint32_t wh = ul_f12_rd32(sd + off + 4u);
                        if (ti < NTRK && s < 2u && o < 3u) {
                            ul_sx2_wt_bind[ti][s][o].wt_hash = wh;
                            memcpy(ul_sx2_wt_bind[ti][s][o].wt_name, sd + off + 8u, 24u);
                            ul_sx2_wt_bind[ti][s][o].wt_name[23] = 0;
                        }
                        off += 32u;
                    }
                    for (k = 0u; k < NTRK; k++) sg2_resolve_wt_bindings(k);
                } else if (memcmp(stag, "H8CF", 4u) == 0 && slen <= sizeof ul_h8_cfg) {
                    memcpy(ul_h8_cfg, sd, slen);
                } else if (memcmp(stag, "SING", 4u) == 0 && slen <= sizeof ul_sing_cfg) {
                    memcpy(ul_sing_cfg, sd, slen);
                    for (k = 0u; k < NTRK; k++)
                        ul_sing_cfg[k].text[UL_SING_TXT_MAX - 1u] = 0;
                } else if (memcmp(stag, "LVCF", 4u) == 0 && slen <= sizeof ul_lv_cfg) {
                    memcpy(ul_lv_cfg, sd, slen);
                } else if (memcmp(stag, "DFLT", 4u) == 0 && slen <= sizeof ul_draw_flt) {
                    memcpy(ul_draw_flt, sd, slen);
                    for (k = 0u; k < NTRK; k++) {
                        uint8_t on_sv = ul_draw_flt[k].on;
                        uint16_t am_sv = ul_draw_flt[k].active_mask;
                        uint32_t b;
                        ul_draw_flt[k].inited = 1u;
                        for (b = 0u; b < UL_DRAW_FLT_BANDS; b++)
                            ul_draw_flt_set_band(k, b, ul_draw_flt[k].gain_p50[b], ul_draw_flt[k].q[b]);
                        ul_draw_flt[k].on = on_sv;
                        ul_draw_flt[k].active_mask = am_sv;
                        memset(ul_draw_flt[k].z1, 0, sizeof ul_draw_flt[k].z1);
                        memset(ul_draw_flt[k].z2, 0, sizeof ul_draw_flt[k].z2);
                        memset(ul_draw_flt[k].z1_sd, 0, sizeof ul_draw_flt[k].z1_sd);
                        memset(ul_draw_flt[k].z2_sd, 0, sizeof ul_draw_flt[k].z2_sd);
                    }
                } else if (memcmp(stag, "XYZC", 4u) == 0 && slen <= sizeof ul_xyz_cfg) {
                    memcpy(ul_xyz_cfg, sd, slen);
                } else if (memcmp(stag, "VOCC", 4u) == 0 && slen <= sizeof ul_voc_cfg) {
                    memcpy(ul_voc_cfg, sd, slen);
                    for (k = 0u; k < NTRK; k++) {
                        if (ul_voc_cfg[k].src == VOC_EXT || (ul_voc_cfg[k].src == VOC_FILE && !ul_voc_file.loaded))
                            ul_voc_cfg[k].src = VOC_OFF;
                    }
                } else if (memcmp(stag, "USRP", 4u) == 0 && slen <= sizeof ul_usr_pend) {
                    memcpy(ul_usr_pend, sd, slen);
                } else if (memcmp(stag, "MIFX", 4u) == 0 && slen == sizeof mifx) {
                    memcpy(&mifx, sd, sizeof mifx);
                    mifx_ensure_defaults();
                } else if (memcmp(stag, "V100", 4u) == 0 && slen >= 1u) {
                    uint8_t vn = sd[0];
                    uint32_t off = 1u;
                    uint32_t b0 = (uint32_t)vn * (uint32_t)sizeof(ul_vitalis_dual_t);
                    uint32_t b1 = (uint32_t)vn * 2u * (uint32_t)sizeof(ul_lfo_v100_t);
                    uint32_t b2 = (uint32_t)vn * (uint32_t)sizeof(ul_ins_v100_t);
                    uint32_t b3 = (uint32_t)sizeof(ul_scene_mat_t);
                    uint32_t b4 = (uint32_t)vn;
                    if (off + b0 <= slen) { memcpy(ul_vitalis_dual, sd + off, b0 <= sizeof ul_vitalis_dual ? b0 : sizeof ul_vitalis_dual); off += b0; }
                    if (off + b1 <= slen) { memcpy(ul_lfo_v100, sd + off, b1 <= sizeof ul_lfo_v100 ? b1 : sizeof ul_lfo_v100); off += b1; }
                    if (off + b2 <= slen) { memcpy(ul_ins_v100, sd + off, b2 <= sizeof ul_ins_v100 ? b2 : sizeof ul_ins_v100); off += b2; }
                    if (off + b3 <= slen) { memcpy(&ul_scene_mat, sd + off, b3); off += b3; }
                    if (off + b4 <= slen) { memcpy(ul_osc_view_mode, sd + off, b4 <= NTRK ? b4 : NTRK); }
                    ul_v100_ensure_defaults();
                } else if (memcmp(stag, "UDSP", 4u) == 0 && slen <= sizeof ul_user_dsp_cfg) {
                    memcpy(ul_user_dsp_cfg, sd, slen);
                    for (k = 0u; k < NTRK; k++) ul_user_dsp_ensure(k);
                } else if (memcmp(stag, "CRVF", 4u) == 0 && slen >= 1u) {
                    uint8_t cn = sd[0];
                    uint32_t off = 1u;
                    if (off + cn <= slen) { memcpy(crv_filt, sd + off, cn <= NTRK ? cn : NTRK); off += cn; }
                    if (off + (uint32_t)cn * 2u <= slen) {
                        uint32_t cp = (cn < NTRK) ? cn : NTRK;
                        memcpy(ul_slc_user_pat, sd + off, cp * 2u);
                    }
                } else if (memcmp(stag, "GENL", 4u) == 0 && slen >= 1u) {
                    uint32_t off = 1u;
                    if (off + sizeof sgen <= slen) { memcpy(&sgen, sd + off, sizeof sgen); off += (uint32_t)sizeof sgen; }
                    if (off + sizeof sgen_th <= slen) { memcpy(&sgen_th, sd + off, sizeof sgen_th); off += (uint32_t)sizeof sgen_th; }
                    if (off + sizeof sgen_ma <= slen) { memcpy(&sgen_ma, sd + off, sizeof sgen_ma); off += (uint32_t)sizeof sgen_ma; }
                    if (off + sizeof sgen_sp <= slen) { memcpy(&sgen_sp, sd + off, sizeof sgen_sp); off += (uint32_t)sizeof sgen_sp; }
                    if (off + sizeof sgen_ch <= slen) { memcpy(&sgen_ch, sd + off, sizeof sgen_ch); off += (uint32_t)sizeof sgen_ch; }
                    if (off + 1u + sizeof sgen_l2d_grid <= slen) {
                        sgen_l2d_custom = sd[off++];
                        memcpy(sgen_l2d_grid, sd + off, sizeof sgen_l2d_grid);
                    }
                    sgen_ensure_defaults();
                } else if (memcmp(stag, "UPNM", 4u) == 0 && slen >= 1u) {
                    uint8_t un = sd[0];
                    uint32_t off = 1u;
                    for (i = 0u; i < un && off + 29u <= slen; i++, off += 29u) {
                        uint8_t slot = sd[off];
                        if (slot < UP_SLOTS) {
                            memcpy(up_long_name[slot], sd + off + 1u, 28u);
                            up_long_name[slot][27] = 0;
                        }
                    }
                }
            }
        }
        /* Unknown top-level TLV chunks are skipped cleanly via ul_tlv_next */
    }

    midi_route = MIDI_ROUTE_AGAIN;
    duell_mph_trk = 0;
    duell_mph_pos = 0;
    fm1_irq_on();

    proj_cur = PROJ_NO_SLOT;
    pat_from_set(0);
    undo.trk = 0;
    for (k = 0u; k < NTRK; k++) {
        pat_sig[k] = ~steps_sig(&trk[k]);
        ul_preset_base_capture(&trk[k]);
    }
    sync_reload = 1;
    ui.force = 1;
    proj_kept_now();
    ui_message("LOADED");
    memset(snd_said, 0, sizeof snd_said);
    return 1;
}

#endif /* FL_PROJECT_F12_C */
