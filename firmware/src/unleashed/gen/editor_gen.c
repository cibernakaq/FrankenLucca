/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Editor Command 98 (ED_GEN): Generative Sequencers control & inspection
 *   op 0: GET          [0]                              -> [0, mode, p0, p1, p2, p3, p4]
 *   op 1: SET & APPLY  [1, trk, mode, p0, p1, p2, p3, p4] -> [1, rc, active_steps]
 *   op 2: INSPECT TRK  [2, trk]                         -> [2, trk, note_st, hit_st, acc_st, sld_st, poly_st, lanes, hash7] */
#define ED_GEN 98u

static int ed_gen_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint32_t op;
    if (cmd != ED_GEN)
        return 0;
    sgen_ensure_defaults();
    op = n ? a[0] : 127u;

    if (op == 0u) {
        ed_b(0u);
        ed_b(sgen.mode);
        switch (sgen.mode) {
        case SGEN_GRIDS:    ed_b(sgen.g_x); ed_b(sgen.g_y); ed_b(sgen.g_fill); ed_b(sgen.g_chaos); ed_b(0u); break;
        case SGEN_MARBL:    ed_b(sgen.m_deja); ed_b(sgen.m_bias); ed_b(sgen.m_steps); ed_b(sgen.m_seed); ed_b(0u); break;
        case SGEN_TB3PO:    ed_b(sgen.t_dens); ed_b(sgen.t_acc); ed_b(sgen.t_slide); ed_b(sgen.t_oct); ed_b(sgen.t_seed); break;
        case SGEN_HARM:     ed_b(sgen.h_prog); ed_b(sgen.h_dens); ed_b(sgen.h_oct); ed_b(sgen.h_seed); ed_b(sgen.h_all); break;
        case SGEN_CA1D:     ed_b(sgen.ca_rule); ed_b(sgen.ca_dens); ed_b(sgen.ca_oct); ed_b(sgen.ca_seed); ed_b(0u); break;
        case SGEN_EUCMKV:   ed_b(sgen.em_steps); ed_b(sgen.em_pulses); ed_b(sgen.em_leap); ed_b(sgen.em_seed); ed_b(0u); break;
        case SGEN_CNTRPT:   ed_b(sgen.cp_motion); ed_b(sgen.cp_ref); ed_b(sgen.cp_dens); ed_b(sgen.cp_seed); ed_b(0u); break;
        case SGEN_TONNETZ:  ed_b(sgen_th.tn_root); ed_b(sgen_th.tn_rule); ed_b(sgen_th.tn_voicing); ed_b(sgen_th.tn_oct); ed_b(sgen_th.tn_seed); break;
        case SGEN_LSYS:     ed_b(sgen_th.ls_axiom); ed_b(sgen_th.ls_gen); ed_b(sgen_th.ls_angle); ed_b(sgen_th.ls_dens); ed_b(sgen_th.ls_seed); break;
        case SGEN_TINTIN:   ed_b(sgen_th.tt_mode); ed_b(sgen_th.tt_m_dir); ed_b(sgen_th.tt_t_chord); ed_b(sgen_th.tt_dens); ed_b(sgen_th.tt_seed); break;
        case SGEN_SIEVES:   ed_b(sgen_ma.sv_expr); ed_b(sgen_ma.sv_m1); ed_b(sgen_ma.sv_m2); ed_b(sgen_ma.sv_op); ed_b(sgen_ma.sv_seed); ed_b(sgen_ma.sv_order); break;
        case SGEN_MESSIAEN: ed_b(sgen_ma.ms_mode); ed_b(sgen_ma.ms_transp); ed_b(sgen_ma.ms_palin); ed_b(sgen_ma.ms_dens); ed_b(sgen_ma.ms_seed); break;
        case SGEN_VOICELDR: ed_b(sgen_ma.vl_prog); ed_b(sgen_ma.vl_orn); ed_b(sgen_ma.vl_bass); ed_b(sgen_ma.vl_dens); ed_b(sgen_ma.vl_seed); break;
        case SGEN_LIFE2D:   ed_b(sgen_sp.l2_preset); ed_b(sgen_sp.l2_rule); ed_b(sgen_sp.l2_gens); ed_b(sgen_sp.l2_dens); ed_b(sgen_sp.l2_seed); break;
        case SGEN_PENDULUM: ed_b(sgen_sp.pd_count); ed_b(sgen_sp.pd_spread); ed_b(sgen_sp.pd_grav); ed_b(sgen_sp.pd_dens); ed_b(sgen_sp.pd_seed); break;
        case SGEN_BOIDS:    ed_b(sgen_sp.bd_sep); ed_b(sgen_sp.bd_align); ed_b(sgen_sp.bd_cohes); ed_b(sgen_sp.bd_speed); ed_b(sgen_sp.bd_seed); break;
        case SGEN_RUNGLER:       ed_b(sgen_ch.rg_chaos); ed_b(sgen_ch.rg_ratio); ed_b(sgen_ch.rg_bits); ed_b(sgen_ch.rg_dens); ed_b(sgen_ch.rg_seed); break;
        case SGEN_GENETIC:       ed_b(sgen_ch.gn_target); ed_b(sgen_ch.gn_gen); ed_b(sgen_ch.gn_mut); ed_b(sgen_ch.gn_xover); ed_b(sgen_ch.gn_seed); break;
        case SGEN_FACTOR_ORACLE: sgen_ac_ensure_defaults(); ed_b(sgen_ac.fo_recomb); ed_b(sgen_ac.fo_min_lrs); ed_b(sgen_ac.fo_ref); ed_b(sgen_ac.fo_dens); ed_b(sgen_ac.fo_seed); break;
        case SGEN_HMM_VITERBI:   sgen_ac_ensure_defaults(); ed_b(sgen_ac.hv_ref); ed_b(sgen_ac.hv_style); ed_b(sgen_ac.hv_apply_ccond); ed_b(sgen_ac.hv_dens); ed_b(sgen_ac.hv_seed); break;
        case SGEN_PCFG_HARM:     sgen_ac_ensure_defaults(); ed_b(sgen_ac.pc_depth); ed_b(sgen_ac.pc_sec_dom); ed_b(sgen_ac.pc_bars); ed_b(sgen_ac.pc_dens); ed_b(sgen_ac.pc_seed); break;
        case SGEN_WITEK_SYNC:    sgen_ac_ensure_defaults(); ed_b(sgen_ac.wk_target); ed_b(sgen_ac.wk_bars); ed_b(sgen_ac.wk_mode); ed_b(sgen_ac.wk_dens); ed_b(sgen_ac.wk_seed); break;
        case SGEN_XRONOMORPH:    sgen_ac_ensure_defaults(); ed_b(sgen_ac.xm_mode); ed_b(sgen_ac.xm_a); ed_b(sgen_ac.xm_b); ed_b(sgen_ac.xm_n); ed_b(sgen_ac.xm_seed); break;
        case SGEN_SCHILLINGER:   sgen_ac_ensure_defaults(); ed_b(sgen_ac.sc_a); ed_b(sgen_ac.sc_b); ed_b(sgen_ac.sc_kind); ed_b(sgen_ac.sc_oct); ed_b(sgen_ac.sc_seed); break;
        case SGEN_HAWKES:        sgen_ac_ensure_defaults(); ed_b(sgen_ac.hk_mu); ed_b(sgen_ac.hk_alpha); ed_b(sgen_ac.hk_beta); ed_b(sgen_ac.hk_oct); ed_b(sgen_ac.hk_seed); break;
        case SGEN_XENAKIS_CLOUD: sgen_ac_ensure_defaults(); ed_b(sgen_ac.xc_dist); ed_b(sgen_ac.xc_shape); ed_b(sgen_ac.xc_rate); ed_b(sgen_ac.xc_disp); ed_b(sgen_ac.xc_seed); break;
        case SGEN_PINK_1F:       sgen_ac_ensure_defaults(); ed_b(sgen_ac.pk_exp); ed_b(sgen_ac.pk_oct); ed_b(sgen_ac.pk_dens); ed_b(sgen_ac.pk_vel); ed_b(sgen_ac.pk_seed); break;
        case SGEN_MAP_ELITES:    sgen_fr_ensure_defaults(); ed_b(sgen_fr.me_dens_bin); ed_b(sgen_fr.me_sync_bin); ed_b(sgen_fr.me_iters); ed_b(sgen_fr.me_mut); ed_b(sgen_fr.me_seed); break;
        case SGEN_CHIMERA_SPIKE: sgen_fr_ensure_defaults(); ed_b(sgen_fr.cs_mode); ed_b(sgen_fr.cs_preset); ed_b(sgen_fr.cs_drive); ed_b(sgen_fr.cs_coup); ed_b(sgen_fr.cs_seed); break;
        case SGEN_HILBERT_TONNETZ: sgen_fr_ensure_defaults(); ed_b(sgen_fr.hb_order); ed_b(sgen_fr.hb_vel_map); ed_b(sgen_fr.hb_cut_map); ed_b(sgen_fr.hb_oct); ed_b(sgen_fr.hb_seed); break;
        default:                 sgen_fr_ensure_defaults(); ed_b(sgen_fr.pn_topo); ed_b(sgen_fr.pn_tokens); ed_b(sgen_fr.pn_prob); ed_b(sgen_fr.pn_oct); ed_b(sgen_fr.pn_seed); break;
        }
        return 1;
    }

    if (op == 1u) {
        uint32_t rc = (n < 8u || a[1] >= NTRK || a[2] >= SGEN_N ||
                       a[3] > 127u || a[4] > 127u || a[5] > 127u || a[6] > 127u || a[7] > 127u) ? 1u : 0u;
        uint32_t active = 0u;
        if (!rc) {
            track_t *t = &trk[a[1]];
            uint32_t i, len;
            sgen.mode = a[2];
            switch (sgen.mode) {
            case SGEN_GRIDS:
                sgen.g_x = a[3]; sgen.g_y = a[4]; sgen.g_fill = a[5]; sgen.g_chaos = a[6];
                break;
            case SGEN_MARBL:
                sgen.m_deja = a[3]; sgen.m_bias = a[4]; sgen.m_steps = a[5]; sgen.m_seed = a[6] ? a[6] : 1u;
                break;
            case SGEN_TB3PO:
                sgen.t_dens = (uint8_t)clamp((int32_t)a[3], 5, 100);
                sgen.t_acc = (uint8_t)clamp((int32_t)a[4], 0, 100);
                sgen.t_slide = (uint8_t)clamp((int32_t)a[5], 0, 100);
                sgen.t_oct = (uint8_t)clamp((int32_t)a[6], 1, 3);
                sgen.t_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_HARM:
                sgen.h_prog = (uint8_t)(a[3] % 6u);
                sgen.h_dens = (uint8_t)clamp((int32_t)a[4], 16, 127);
                sgen.h_oct = (uint8_t)clamp((int32_t)a[5], 1, 5);
                sgen.h_seed = a[6] ? a[6] : 1u;
                sgen.h_all = a[7] ? 1u : 0u;
                break;
            case SGEN_CA1D:
                sgen.ca_rule = (uint8_t)(a[3] & 3u);
                sgen.ca_dens = (uint8_t)clamp((int32_t)a[4], 10, 100);
                sgen.ca_oct = (uint8_t)clamp((int32_t)a[5], 1, 3);
                sgen.ca_seed = a[6] ? a[6] : 1u;
                break;
            case SGEN_EUCMKV:
                sgen.em_steps = (uint8_t)clamp((int32_t)a[3], 4, 32);
                sgen.em_pulses = (uint8_t)clamp((int32_t)a[4], 1, sgen.em_steps);
                sgen.em_leap = (uint8_t)clamp((int32_t)a[5], 0, 100);
                sgen.em_seed = a[6] ? a[6] : 1u;
                break;
            case SGEN_CNTRPT:
                sgen.cp_motion = (uint8_t)(a[3] & 3u);
                sgen.cp_ref = (uint8_t)clamp((int32_t)a[4], 0, (int32_t)NTRK);
                sgen.cp_dens = (uint8_t)clamp((int32_t)a[5], 16, 100);
                sgen.cp_seed = a[6] ? a[6] : 1u;
                break;
            case SGEN_TONNETZ:
                sgen_th.tn_root = (uint8_t)(a[3] % 12u);
                sgen_th.tn_rule = (uint8_t)(a[4] % 6u);
                sgen_th.tn_voicing = (uint8_t)(a[5] & 3u);
                sgen_th.tn_oct = (uint8_t)clamp((int32_t)a[6], 1, 5);
                sgen_th.tn_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_LSYS:
                sgen_th.ls_axiom = (uint8_t)(a[3] % 6u);
                sgen_th.ls_gen = (uint8_t)clamp((int32_t)a[4], 1, 4);
                sgen_th.ls_angle = (uint8_t)clamp((int32_t)a[5], 1, 7);
                sgen_th.ls_dens = (uint8_t)clamp((int32_t)a[6], 1, 100);
                sgen_th.ls_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_TINTIN:
                sgen_th.tt_mode = (uint8_t)(a[3] % 6u);
                sgen_th.tt_m_dir = (uint8_t)(a[4] % 5u);
                sgen_th.tt_t_chord = (uint8_t)(a[5] & 3u);
                sgen_th.tt_dens = (uint8_t)clamp((int32_t)a[6], 1, 100);
                sgen_th.tt_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_SIEVES:
                sgen_ma.sv_expr = (uint8_t)(a[3] % SV_EXPR_N);
                sgen_ma.sv_m1 = (uint8_t)clamp((int32_t)a[4], 2, 13);
                sgen_ma.sv_m2 = (uint8_t)clamp((int32_t)a[5], 2, 13);
                sgen_ma.sv_op = (uint8_t)(a[6] % SV_OP_N);
                sgen_ma.sv_seed = a[7] ? a[7] : 1u;
                if (n >= 9u) sgen_ma.sv_order = (uint8_t)(a[8] % SV_ORD_N);
                break;
            case SGEN_MESSIAEN:
                sgen_ma.ms_mode = (uint8_t)(a[3] % 7u);
                sgen_ma.ms_transp = (uint8_t)(a[4] % 12u);
                sgen_ma.ms_palin = (uint8_t)(a[5] % 6u);
                sgen_ma.ms_dens = (uint8_t)clamp((int32_t)a[6], 10, 100);
                sgen_ma.ms_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_VOICELDR:
                sgen_ma.vl_prog = (uint8_t)(a[3] % VL_PROG_N);
                sgen_ma.vl_orn = (uint8_t)clamp((int32_t)a[4], 0, 100);
                sgen_ma.vl_bass = a[5] ? 1u : 0u;
                sgen_ma.vl_dens = (uint8_t)clamp((int32_t)a[6], 20, 100);
                sgen_ma.vl_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_LIFE2D:
                sgen_sp.l2_preset = (uint8_t)(a[3] % SGEN_L2_PRESET_N);
                sgen_sp.l2_rule = (uint8_t)(a[4] % SGEN_L2_RULE_N);
                sgen_sp.l2_gens = (uint8_t)clamp((int32_t)a[5], 0, 32);
                sgen_sp.l2_dens = (uint8_t)clamp((int32_t)a[6], 1, 100);
                sgen_sp.l2_seed = a[7] ? a[7] : 1u;
                sgen_l2d_custom = 0u;
                break;
            case SGEN_PENDULUM:
                sgen_sp.pd_count = (uint8_t)clamp((int32_t)a[3], 3, 8);
                sgen_sp.pd_spread = (uint8_t)clamp((int32_t)a[4], 1, 127);
                sgen_sp.pd_grav = (uint8_t)clamp((int32_t)a[5], 1, 127);
                sgen_sp.pd_dens = (uint8_t)clamp((int32_t)a[6], 1, 100);
                sgen_sp.pd_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_BOIDS:
                sgen_sp.bd_sep = a[3];
                sgen_sp.bd_align = a[4];
                sgen_sp.bd_cohes = a[5];
                sgen_sp.bd_speed = (uint8_t)clamp((int32_t)a[6], 1, 127);
                sgen_sp.bd_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_RUNGLER:
                sgen_ch.rg_chaos = a[3];
                sgen_ch.rg_ratio = (uint8_t)clamp((int32_t)a[4], 1, 16);
                sgen_ch.rg_bits = (uint8_t)clamp((int32_t)a[5], 4, 16);
                sgen_ch.rg_dens = (uint8_t)clamp((int32_t)a[6], 0, 100);
                sgen_ch.rg_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_GENETIC:
                sgen_ch.gn_target = (uint8_t)(a[3] % SGEN_GN_TARGET_N);
                sgen_ch.gn_gen = (uint8_t)clamp((int32_t)a[4], 1, 32);
                sgen_ch.gn_mut = (uint8_t)clamp((int32_t)a[5], 0, 100);
                sgen_ch.gn_xover = (uint8_t)clamp((int32_t)a[6], 0, 100);
                sgen_ch.gn_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_FACTOR_ORACLE:
                sgen_ac_ensure_defaults();
                sgen_ac.fo_recomb = (uint8_t)clamp((int32_t)a[3], 0, 100);
                sgen_ac.fo_min_lrs = (uint8_t)clamp((int32_t)a[4], 0, 8);
                sgen_ac.fo_ref = (uint8_t)(a[5] % NTRK);
                sgen_ac.fo_dens = (uint8_t)clamp((int32_t)a[6], 10, 100);
                sgen_ac.fo_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_HMM_VITERBI:
                sgen_ac_ensure_defaults();
                sgen_ac.hv_ref = (uint8_t)(a[3] % NTRK);
                sgen_ac.hv_style = (uint8_t)(a[4] & 1u);
                sgen_ac.hv_apply_ccond = a[5] ? 1u : 0u;
                sgen_ac.hv_dens = (uint8_t)clamp((int32_t)a[6], 10, 100);
                sgen_ac.hv_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_PCFG_HARM:
                sgen_ac_ensure_defaults();
                sgen_ac.pc_depth = (uint8_t)clamp((int32_t)a[3], 1, 3);
                sgen_ac.pc_sec_dom = (uint8_t)clamp((int32_t)a[4], 0, 100);
                sgen_ac.pc_bars = (uint8_t)clamp((int32_t)a[5], 2, 16);
                sgen_ac.pc_dens = (uint8_t)clamp((int32_t)a[6], 10, 100);
                sgen_ac.pc_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_WITEK_SYNC:
                sgen_ac_ensure_defaults();
                sgen_ac.wk_target = (uint8_t)clamp((int32_t)a[3], 0, 100);
                sgen_ac.wk_bars = (uint8_t)clamp((int32_t)a[4], 1, 4);
                sgen_ac.wk_mode = (uint8_t)(a[5] & 1u);
                sgen_ac.wk_dens = (uint8_t)clamp((int32_t)a[6], 20, 100);
                sgen_ac.wk_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_XRONOMORPH:
                sgen_ac_ensure_defaults();
                sgen_ac.xm_mode = (uint8_t)(a[3] % 3u);
                sgen_ac.xm_a = (uint8_t)clamp((int32_t)a[4], 1, 32);
                sgen_ac.xm_b = (uint8_t)clamp((int32_t)a[5], 1, 16);
                sgen_ac.xm_n = (uint8_t)clamp((int32_t)a[6], 4, 32);
                sgen_ac.xm_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_SCHILLINGER:
                sgen_ac_ensure_defaults();
                sgen_ac.sc_a = (uint8_t)clamp((int32_t)a[3], 2, 9);
                sgen_ac.sc_b = (uint8_t)clamp((int32_t)a[4], 2, 9);
                sgen_ac.sc_kind = (uint8_t)(a[5] & 1u);
                sgen_ac.sc_oct = (uint8_t)clamp((int32_t)a[6], 1, 3);
                sgen_ac.sc_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_HAWKES:
                sgen_ac_ensure_defaults();
                sgen_ac.hk_mu = (uint8_t)clamp((int32_t)a[3], 1, 100);
                sgen_ac.hk_alpha = (uint8_t)clamp((int32_t)a[4], 0, 100);
                sgen_ac.hk_beta = (uint8_t)clamp((int32_t)a[5], 5, 100);
                sgen_ac.hk_oct = (uint8_t)clamp((int32_t)a[6], 1, 3);
                sgen_ac.hk_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_XENAKIS_CLOUD:
                sgen_ac_ensure_defaults();
                sgen_ac.xc_dist = (uint8_t)(a[3] & 1u);
                sgen_ac.xc_shape = (uint8_t)clamp((int32_t)a[4], 1, 100);
                sgen_ac.xc_rate = (uint8_t)clamp((int32_t)a[5], 1, 100);
                sgen_ac.xc_disp = (uint8_t)clamp((int32_t)a[6], 1, 100);
                sgen_ac.xc_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_PINK_1F:
                sgen_ac_ensure_defaults();
                sgen_ac.pk_exp = (uint8_t)clamp((int32_t)a[3], 0, 100);
                sgen_ac.pk_oct = (uint8_t)clamp((int32_t)a[4], 1, 3);
                sgen_ac.pk_dens = (uint8_t)clamp((int32_t)a[5], 10, 100);
                sgen_ac.pk_vel = (uint8_t)clamp((int32_t)a[6], 0, 100);
                sgen_ac.pk_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_MAP_ELITES:
                sgen_fr_ensure_defaults();
                sgen_fr.me_dens_bin = (uint8_t)(a[3] % SGEN_ME_BINS);
                sgen_fr.me_sync_bin = (uint8_t)(a[4] % SGEN_ME_BINS);
                sgen_fr.me_iters = (uint8_t)clamp((int32_t)a[5], 16, 127);
                sgen_fr.me_mut = (uint8_t)clamp((int32_t)a[6], 1, 100);
                sgen_fr.me_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_CHIMERA_SPIKE:
                sgen_fr_ensure_defaults();
                sgen_fr.cs_mode = (uint8_t)(a[3] & 1u);
                sgen_fr.cs_preset = (uint8_t)(a[4] % 3u);
                sgen_fr.cs_drive = (uint8_t)clamp((int32_t)a[5], 1, 100);
                sgen_fr.cs_coup = (uint8_t)clamp((int32_t)a[6], 1, 100);
                sgen_fr.cs_seed = a[7] ? a[7] : 1u;
                break;
            case SGEN_HILBERT_TONNETZ:
                sgen_fr_ensure_defaults();
                sgen_fr.hb_order = (a[3] >= 4u) ? 4u : 3u;
                sgen_fr.hb_vel_map = (uint8_t)clamp((int32_t)a[4], 0, 100);
                sgen_fr.hb_cut_map = (uint8_t)clamp((int32_t)a[5], 0, 100);
                sgen_fr.hb_oct = (uint8_t)clamp((int32_t)a[6], 1, 3);
                sgen_fr.hb_seed = a[7] ? a[7] : 1u;
                break;
            default:
                sgen_fr_ensure_defaults();
                sgen_fr.pn_topo = (uint8_t)(a[3] % 6u);
                sgen_fr.pn_tokens = (uint8_t)clamp((int32_t)a[4], 1, 6);
                sgen_fr.pn_prob = (uint8_t)clamp((int32_t)a[5], 10, 100);
                sgen_fr.pn_oct = (uint8_t)clamp((int32_t)a[6], 1, 3);
                sgen_fr.pn_seed = a[7] ? a[7] : 1u;
                break;
            }
            sgen_apply(t);
            ui.force = 1;
            len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
            for (i = 0; i < len; i++) {
                if (t->step[i].time == ST_NOTE && (t->step[i].n || t->step[i].hit))
                    active++;
            }
        }
        ed_b(1u);
        ed_b(rc);
        ed_b(active > 127u ? 127u : active);
        return 1;
    }

    if (op == 2u) {
        if (n < 2u || a[1] >= NTRK) {
            ed_b(2u);
            ed_b(127u);
            return 1;
        }
        {
            const track_t *t = &trk[a[1]];
            uint32_t i, len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
            uint32_t n_note = 0, n_hit = 0, n_acc = 0, n_sld = 0, n_poly = 0;
            uint32_t lane_or = 0, lanes = 0, h = 2166136261u;
            for (i = 0; i < len; i++) {
                const step_t *s = &t->step[i];
                if (s->time == ST_NOTE) {
                    if (s->n > 0u) n_note++;
                    if (s->n >= 2u) n_poly++;
                    if (s->hit) {
                        n_hit++;
                        lane_or |= s->hit;
                    }
                    if ((s->flags & SF_ACCENT) || s->acc) n_acc++;
                    if (s->flags & SF_SLIDE) n_sld++;
                }
                h = (h ^ (uint32_t)s->time ^ ((uint32_t)s->hit << 3) ^ ((uint32_t)s->note[0] << 8) ^
                     ((uint32_t)s->flags << 16)) * 16777619u;
            }
            for (i = 0; i < 8u; i++)
                lanes += (lane_or >> i) & 1u;
            ed_b(2u);
            ed_b(a[1]);
            ed_b(n_note > 127u ? 127u : n_note);
            ed_b(n_hit > 127u ? 127u : n_hit);
            ed_b(n_acc > 127u ? 127u : n_acc);
            ed_b(n_sld > 127u ? 127u : n_sld);
            ed_b(n_poly > 127u ? 127u : n_poly);
            ed_b(lanes);
            ed_b((h ^ (h >> 7) ^ (h >> 14)) & 127u);
            return 1;
        }
    }

    ed_b(op);
    ed_b(1u);
    return 1;
}
