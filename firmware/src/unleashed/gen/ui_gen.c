/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * UI handler for Generative Sequencer pages (SEQ > GEN, GEN 2 & GEN 3)
 * + Wave 3 480x360 Full-Height Left-Pane Visualizers (GR_GEN, GR_GEN2, GR_GEN3, GR_CAP, GR_OPQ):
 *   GR_GEN  (page_idx = 0): GEN | Param 1 | Param 2 | Param 3 (Grids/Marbles/TB3PO/HARM/CA1D/EUCMKV/CNTRPT)
 *   GR_GEN2 (page_idx = 1): Secondary param | Scope/Oct | REGEN | PRINT->STEP
 *   GR_GEN3 (page_idx = 2): Frontier Mode (CA 1D/EUCMK/CNTPT) | Frontier P1 | Frontier P2 | PRINT->STEP */
#ifndef UNLEASHED_UI_GEN_H
#define UNLEASHED_UI_GEN_H

static uint32_t sgenu_page3_mode(uint32_t m)
{
    if ((m >= SGEN_CA1D && m <= SGEN_CNTRPT) || (m >= SGEN_LIFE2D && m <= SGEN_BOIDS))
        return m;
    return SGEN_LIFE2D;
}

static uint32_t sgenu_page4_mode(uint32_t m)
{
    if ((m >= SGEN_TONNETZ && m <= SGEN_VOICELDR) || m >= SGEN_RUNGLER)
        return m;
    return SGEN_TONNETZ;
}

static int sgenu_card(int page_idx, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    sgen_ensure_defaults();
    *unit = "";
    *ratio = -1;
    val[0] = 0;

    if (page_idx == 2) {
        /* SEQ > GEN 3: Spatial & Frontier Lab (CA1D, EUCMK, CNTPT, LIFE2, PENDL, BOIDS) */
        uint32_t fmode = sgenu_page3_mode(sgen.mode);
        switch (c & 3u) {
        case 0u:
            *lb = "FRONT";
            str_cpy(val, N_SGEN[fmode % SGEN_N], 7);
            *ratio = (int32_t)(fmode * 1000u / (SGEN_N - 1u));
            return 1;
        case 1u:
            if (fmode == SGEN_CA1D) { *lb = "RULE"; str_cpy(val, N_CA_RULE[sgen.ca_rule & 3u], 7); *ratio = (int32_t)(sgen.ca_rule & 3u) * 333; }
            else if (fmode == SGEN_EUCMKV) { *lb = "PULSE"; fmt_int(val, sgen.em_pulses); *ratio = (int32_t)sgen.em_pulses * 1000 / (sgen.em_steps ? sgen.em_steps : 16); }
            else if (fmode == SGEN_CNTRPT) { *lb = "MOTN"; str_cpy(val, N_CP_MOT[sgen.cp_motion & 3u], 7); *ratio = (int32_t)(sgen.cp_motion & 3u) * 333; }
            else if (fmode == SGEN_LIFE2D) { *lb = "PRSET"; str_cpy(val, N_L2_PRESET[sgen_sp.l2_preset % SGEN_L2_PRESET_N], 7); *ratio = (int32_t)sgen_sp.l2_preset * 200; }
            else if (fmode == SGEN_PENDULUM) { *lb = "COUNT"; fmt_int(val, sgen_sp.pd_count); *ratio = (int32_t)(sgen_sp.pd_count - 3) * 200; }
            else { *lb = "COHES"; fmt_int(val, sgen_sp.bd_cohes); *ratio = (int32_t)sgen_sp.bd_cohes * 1000 / 127; }
            return 1;
        case 2u:
            if (fmode == SGEN_CA1D) { *lb = "DENS"; fmt_int(val, sgen.ca_dens); *unit = "%"; *ratio = (int32_t)sgen.ca_dens * 10; }
            else if (fmode == SGEN_EUCMKV) { *lb = "LEAP"; fmt_int(val, sgen.em_leap); *unit = "%"; *ratio = (int32_t)sgen.em_leap * 10; }
            else if (fmode == SGEN_CNTRPT) {
                *lb = "REF";
                if (!sgen.cp_ref) str_cpy(val, "MOTIF", 7);
                else { val[0] = 'T'; fmt_int(val + 1, sgen.cp_ref); }
                *ratio = (int32_t)sgen.cp_ref * 1000 / (int32_t)NTRK;
            }
            else if (fmode == SGEN_LIFE2D) { *lb = "RULE"; str_cpy(val, N_L2_RULE[sgen_sp.l2_rule % SGEN_L2_RULE_N], 7); *ratio = (int32_t)sgen_sp.l2_rule * 333; }
            else if (fmode == SGEN_PENDULUM) { *lb = "SPRD"; fmt_int(val, sgen_sp.pd_spread); *ratio = (int32_t)sgen_sp.pd_spread * 1000 / 127; }
            else { *lb = "SPEED"; fmt_int(val, sgen_sp.bd_speed); *ratio = (int32_t)sgen_sp.bd_speed * 1000 / 127; }
            return 1;
        default:
            *lb = "PRINT";
            str_cpy(val, sgen_prev_valid[song.sel % NTRK] ? "->STP" : "SYNC", 7);
            *ratio = sgen_prev_valid[song.sel % NTRK] ? 1000 : 0;
            return 1;
        }
    }

    if (page_idx == 3) {
        /* SEQ > GEN 4: Theory/Math + Evolve Lab (TONNETZ..VOICELDR, RUNGLER, GENETIC) */
        uint32_t emode = sgenu_page4_mode(sgen.mode);
        switch (c & 3u) {
        case 0u:
            *lb = "EVOLV";
            str_cpy(val, N_SGEN[emode % SGEN_N], 7);
            *ratio = (int32_t)(emode * 1000u / (SGEN_N - 1u));
            return 1;
        case 1u:
            if (emode == SGEN_TONNETZ) { *lb = "RULE"; fmt_int(val, sgen_th.tn_rule); *ratio = (int32_t)sgen_th.tn_rule * 200; }
            else if (emode == SGEN_LSYS) { *lb = "AXIOM"; fmt_int(val, sgen_th.ls_axiom); *ratio = (int32_t)sgen_th.ls_axiom * 200; }
            else if (emode == SGEN_TINTIN) { *lb = "MODE"; fmt_int(val, sgen_th.tt_mode); *ratio = (int32_t)sgen_th.tt_mode * 200; }
            else if (emode == SGEN_SIEVES) { *lb = "EXPR"; str_cpy(val, N_SV_EXPR[sgen_ma.sv_expr % SV_EXPR_N], 7); *ratio = (int32_t)sgen_ma.sv_expr * 200; }
            else if (emode == SGEN_MESSIAEN) { *lb = "MODE"; str_cpy(val, N_MS_MODE[sgen_ma.ms_mode % 7u], 7); *ratio = (int32_t)sgen_ma.ms_mode * 166; }
            else if (emode == SGEN_VOICELDR) { *lb = "PROG"; str_cpy(val, N_VL_PROG[sgen_ma.vl_prog % VL_PROG_N], 7); *ratio = (int32_t)sgen_ma.vl_prog * 200; }
            else if (emode == SGEN_RUNGLER) { *lb = "CHAOS"; fmt_int(val, sgen_ch.rg_chaos); *ratio = (int32_t)sgen_ch.rg_chaos * 1000 / 127; }
            else { *lb = "FIT"; str_cpy(val, N_GN_TARGET[sgen_ch.gn_target % SGEN_GN_TARGET_N], 7); *ratio = (int32_t)sgen_ch.gn_target * 200; }
            return 1;
        case 2u:
            if (emode == SGEN_TONNETZ) { *lb = "VOIC"; fmt_int(val, sgen_th.tn_voicing); *ratio = (int32_t)sgen_th.tn_voicing * 333; }
            else if (emode == SGEN_LSYS) { *lb = "GEN"; fmt_int(val, sgen_th.ls_gen); *ratio = (int32_t)(sgen_th.ls_gen - 1) * 333; }
            else if (emode == SGEN_TINTIN) { *lb = "M-DIR"; fmt_int(val, sgen_th.tt_m_dir); *ratio = (int32_t)sgen_th.tt_m_dir * 250; }
            else if (emode == SGEN_SIEVES) { *lb = "M1/M2"; fmt_int(val, sgen_ma.sv_m1); *ratio = (int32_t)(sgen_ma.sv_m1 - 2) * 90; }
            else if (emode == SGEN_MESSIAEN) { *lb = "TRNSP"; fmt_int(val, sgen_ma.ms_transp); *ratio = (int32_t)sgen_ma.ms_transp * 1000 / 11; }
            else if (emode == SGEN_VOICELDR) { *lb = "ORN"; fmt_int(val, sgen_ma.vl_orn); *unit = "%"; *ratio = (int32_t)sgen_ma.vl_orn * 10; }
            else if (emode == SGEN_RUNGLER) { *lb = "RATIO"; fmt_int(val, sgen_ch.rg_ratio); *ratio = (int32_t)(sgen_ch.rg_ratio - 1) * 66; }
            else { *lb = "GEN+"; fmt_int(val, sgen_ch.gn_gen); *ratio = (int32_t)(sgen_ch.gn_gen - 1) * 1000 / 31; }
            return 1;
        default:
            *lb = "PRINT";
            str_cpy(val, sgen_prev_valid[song.sel % NTRK] ? "->STP" : "SYNC", 7);
            *ratio = sgen_prev_valid[song.sel % NTRK] ? 1000 : 0;
            return 1;
        }
    }

    if (page_idx == 0) {
        switch (c & 3u) {
        case 0u:
            *lb = "GEN";
            str_cpy(val, N_SGEN[sgen.mode % SGEN_N], 7);
            *ratio = (int32_t)((sgen.mode % SGEN_N) * 1000u / (SGEN_N - 1u));
            return 1;
        case 1u:
            switch (sgen.mode) {
            case SGEN_GRIDS:    *lb = "MAP X"; fmt_int(val, ((int32_t)sgen.g_x * 100 + 63) / 127); *unit = "%"; *ratio = ((int32_t)sgen.g_x * 1000) / 127; break;
            case SGEN_MARBL:    *lb = "DEJA";  fmt_int(val, ((int32_t)sgen.m_deja * 100 + 63) / 127); *unit = "%"; *ratio = ((int32_t)sgen.m_deja * 1000) / 127; break;
            case SGEN_TB3PO:    *lb = "DENS";  fmt_int(val, sgen.t_dens); *unit = "%"; *ratio = ((int32_t)sgen.t_dens * 10); break;
            case SGEN_HARM:     *lb = "PROG";  str_cpy(val, N_HPROG[sgen.h_prog % 6u], 7); *ratio = (int32_t)((sgen.h_prog % 6u) * 200u); break;
            case SGEN_CA1D:     *lb = "RULE";  str_cpy(val, N_CA_RULE[sgen.ca_rule & 3u], 7); *ratio = (int32_t)(sgen.ca_rule & 3u) * 333; break;
            case SGEN_EUCMKV:   *lb = "STEPS"; fmt_int(val, sgen.em_steps); *ratio = (int32_t)(sgen.em_steps - 4) * 1000 / 28; break;
            case SGEN_CNTRPT:   *lb = "MOTN";  str_cpy(val, N_CP_MOT[sgen.cp_motion & 3u], 7); *ratio = (int32_t)(sgen.cp_motion & 3u) * 333; break;
            case SGEN_TONNETZ:  *lb = "ROOT";  fmt_int(val, sgen_th.tn_root); *ratio = (int32_t)sgen_th.tn_root * 1000 / 11; break;
            case SGEN_LSYS:     *lb = "AXIOM"; fmt_int(val, sgen_th.ls_axiom); *ratio = (int32_t)sgen_th.ls_axiom * 200; break;
            case SGEN_TINTIN:   *lb = "MODE";  fmt_int(val, sgen_th.tt_mode); *ratio = (int32_t)sgen_th.tt_mode * 200; break;
            case SGEN_SIEVES:   *lb = "EXPR";  str_cpy(val, N_SV_EXPR[sgen_ma.sv_expr % SV_EXPR_N], 7); *ratio = (int32_t)sgen_ma.sv_expr * 200; break;
            case SGEN_MESSIAEN: *lb = "MODE";  str_cpy(val, N_MS_MODE[sgen_ma.ms_mode % 7u], 7); *ratio = (int32_t)sgen_ma.ms_mode * 166; break;
            case SGEN_VOICELDR: *lb = "PROG";  str_cpy(val, N_VL_PROG[sgen_ma.vl_prog % VL_PROG_N], 7); *ratio = (int32_t)sgen_ma.vl_prog * 200; break;
            case SGEN_LIFE2D:   *lb = "PRSET"; str_cpy(val, N_L2_PRESET[sgen_sp.l2_preset % SGEN_L2_PRESET_N], 7); *ratio = (int32_t)sgen_sp.l2_preset * 200; break;
            case SGEN_PENDULUM: *lb = "COUNT"; fmt_int(val, sgen_sp.pd_count); *ratio = (int32_t)(sgen_sp.pd_count - 3) * 200; break;
            case SGEN_BOIDS:    *lb = "SEP";   fmt_int(val, sgen_sp.bd_sep); *ratio = (int32_t)sgen_sp.bd_sep * 1000 / 127; break;
            case SGEN_RUNGLER:       *lb = "CHAOS"; fmt_int(val, sgen_ch.rg_chaos); *ratio = (int32_t)sgen_ch.rg_chaos * 1000 / 127; break;
            case SGEN_GENETIC:       *lb = "FIT";   str_cpy(val, N_GN_TARGET[sgen_ch.gn_target % SGEN_GN_TARGET_N], 7); *ratio = (int32_t)sgen_ch.gn_target * 200; break;
            case SGEN_FACTOR_ORACLE: sgen_ac_ensure_defaults(); *lb = "RCMB"; fmt_int(val, sgen_ac.fo_recomb); *unit = "%"; *ratio = (int32_t)sgen_ac.fo_recomb * 10; break;
            case SGEN_HMM_VITERBI:   sgen_ac_ensure_defaults(); *lb = "REF";  val[0] = 'T'; fmt_int(val + 1, sgen_ac.hv_ref + 1); *ratio = (int32_t)sgen_ac.hv_ref * 1000 / (NTRK > 1u ? (int32_t)NTRK - 1 : 1); break;
            case SGEN_PCFG_HARM:     sgen_ac_ensure_defaults(); *lb = "DPTH"; fmt_int(val, sgen_ac.pc_depth); *ratio = (int32_t)(sgen_ac.pc_depth - 1) * 500; break;
            case SGEN_WITEK_SYNC:    sgen_ac_ensure_defaults(); *lb = "SYNC"; fmt_int(val, sgen_ac.wk_target); *unit = "%"; *ratio = (int32_t)sgen_ac.wk_target * 10; break;
            case SGEN_XRONOMORPH:    sgen_ac_ensure_defaults(); *lb = "MODE"; str_cpy(val, sgen_ac.xm_mode == 0u ? "MOS" : (sgen_ac.xm_mode == 1u ? "BAL" : "NEST"), 7); *ratio = (int32_t)sgen_ac.xm_mode * 500; break;
            case SGEN_SCHILLINGER:   sgen_ac_ensure_defaults(); *lb = "GEN A"; fmt_int(val, sgen_ac.sc_a); *ratio = (int32_t)(sgen_ac.sc_a - 2) * 142; break;
            case SGEN_HAWKES:        sgen_ac_ensure_defaults(); *lb = "BASE"; fmt_int(val, sgen_ac.hk_mu); *unit = "%"; *ratio = (int32_t)sgen_ac.hk_mu * 10; break;
            case SGEN_XENAKIS_CLOUD: sgen_ac_ensure_defaults(); *lb = "DIST"; str_cpy(val, sgen_ac.xc_dist ? "WEIB" : "POIS", 7); *ratio = (int32_t)sgen_ac.xc_dist * 1000; break;
            case SGEN_PINK_1F:       sgen_ac_ensure_defaults(); *lb = "BETA"; fmt_int(val, sgen_ac.pk_exp); *unit = "%"; *ratio = (int32_t)sgen_ac.pk_exp * 10; break;
            case SGEN_MAP_ELITES:    sgen_fr_ensure_defaults(); *lb = "DENS"; fmt_int(val, sgen_fr.me_dens_bin); *ratio = (int32_t)sgen_fr.me_dens_bin * 200; break;
            case SGEN_CHIMERA_SPIKE: sgen_fr_ensure_defaults(); *lb = "MODE"; str_cpy(val, sgen_fr.cs_mode ? "IZHK" : "KURA", 7); *ratio = (int32_t)sgen_fr.cs_mode * 1000; break;
            case SGEN_HILBERT_TONNETZ: sgen_fr_ensure_defaults(); *lb = "ORDR"; fmt_int(val, sgen_fr.hb_order); *ratio = (int32_t)(sgen_fr.hb_order - 2) * 500; break;
            case SGEN_PETRI_NET:     sgen_fr_ensure_defaults(); *lb = "TOPO"; fmt_int(val, sgen_fr.pn_topo); *ratio = (int32_t)sgen_fr.pn_topo * 500; break;
            default:                 *lb = "FIT";   str_cpy(val, N_GN_TARGET[sgen_ch.gn_target % SGEN_GN_TARGET_N], 7); *ratio = (int32_t)sgen_ch.gn_target * 200; break;
            }
            return 1;
        case 2u:
            switch (sgen.mode) {
            case SGEN_GRIDS:    *lb = "MAP Y"; fmt_int(val, ((int32_t)sgen.g_y * 100 + 63) / 127); *unit = "%"; *ratio = ((int32_t)sgen.g_y * 1000) / 127; break;
            case SGEN_MARBL:    *lb = "BIAS";  fmt_int(val, ((int32_t)sgen.m_bias * 100 + 63) / 127); *unit = "%"; *ratio = ((int32_t)sgen.m_bias * 1000) / 127; break;
            case SGEN_TB3PO:    *lb = "ACC";   fmt_int(val, sgen.t_acc); *unit = "%"; *ratio = (int32_t)sgen.t_acc * 10; break;
            case SGEN_HARM:     *lb = "DENS";  fmt_int(val, ((int32_t)sgen.h_dens * 100 + 63) / 127); *unit = "%"; *ratio = ((int32_t)sgen.h_dens * 1000) / 127; break;
            case SGEN_CA1D:     *lb = "DENS";  fmt_int(val, sgen.ca_dens); *unit = "%"; *ratio = (int32_t)sgen.ca_dens * 10; break;
            case SGEN_EUCMKV:   *lb = "PULSE"; fmt_int(val, sgen.em_pulses); *ratio = (int32_t)sgen.em_pulses * 1000 / (sgen.em_steps ? sgen.em_steps : 16); break;
            case SGEN_CNTRPT:
                *lb = "REF";
                if (!sgen.cp_ref) str_cpy(val, "MOTIF", 7);
                else { val[0] = 'T'; fmt_int(val + 1, sgen.cp_ref); }
                *ratio = (int32_t)sgen.cp_ref * 1000 / (int32_t)NTRK;
                break;
            case SGEN_TONNETZ:  *lb = "RULE";  fmt_int(val, sgen_th.tn_rule); *ratio = (int32_t)sgen_th.tn_rule * 200; break;
            case SGEN_LSYS:     *lb = "GEN";   fmt_int(val, sgen_th.ls_gen); *ratio = (int32_t)(sgen_th.ls_gen - 1) * 333; break;
            case SGEN_TINTIN:   *lb = "CHRD";  fmt_int(val, sgen_th.tt_t_chord); *ratio = (int32_t)sgen_th.tt_t_chord * 333; break;
            case SGEN_SIEVES:   *lb = "M1";    fmt_int(val, sgen_ma.sv_m1); *ratio = (int32_t)(sgen_ma.sv_m1 - 2) * 90; break;
            case SGEN_MESSIAEN: *lb = "TRNSP"; fmt_int(val, sgen_ma.ms_transp); *ratio = (int32_t)sgen_ma.ms_transp * 1000 / 11; break;
            case SGEN_VOICELDR: *lb = "ORN";   fmt_int(val, sgen_ma.vl_orn); *unit = "%"; *ratio = (int32_t)sgen_ma.vl_orn * 10; break;
            case SGEN_LIFE2D:   *lb = "RULE";  str_cpy(val, N_L2_RULE[sgen_sp.l2_rule % SGEN_L2_RULE_N], 7); *ratio = (int32_t)sgen_sp.l2_rule * 333; break;
            case SGEN_PENDULUM: *lb = "SPRD";  fmt_int(val, sgen_sp.pd_spread); *ratio = (int32_t)sgen_sp.pd_spread * 1000 / 127; break;
            case SGEN_BOIDS:    *lb = "ALIGN"; fmt_int(val, sgen_sp.bd_align); *ratio = (int32_t)sgen_sp.bd_align * 1000 / 127; break;
            case SGEN_RUNGLER:       *lb = "RATIO"; fmt_int(val, sgen_ch.rg_ratio); *ratio = (int32_t)(sgen_ch.rg_ratio - 1) * 66; break;
            case SGEN_GENETIC:       *lb = "MUT";   fmt_int(val, sgen_ch.gn_mut); *unit = "%"; *ratio = (int32_t)sgen_ch.gn_mut * 10; break;
            case SGEN_FACTOR_ORACLE: sgen_ac_ensure_defaults(); *lb = "LRS";  fmt_int(val, sgen_ac.fo_min_lrs); *ratio = (int32_t)sgen_ac.fo_min_lrs * 125; break;
            case SGEN_HMM_VITERBI:   sgen_ac_ensure_defaults(); *lb = "STYL"; str_cpy(val, sgen_ac.hv_style ? "JAZZ" : "CLAS", 7); *ratio = (int32_t)sgen_ac.hv_style * 1000; break;
            case SGEN_PCFG_HARM:     sgen_ac_ensure_defaults(); *lb = "2DOM"; fmt_int(val, sgen_ac.pc_sec_dom); *unit = "%"; *ratio = (int32_t)sgen_ac.pc_sec_dom * 10; break;
            case SGEN_WITEK_SYNC:    sgen_ac_ensure_defaults(); *lb = "BARS"; fmt_int(val, sgen_ac.wk_bars); *ratio = (int32_t)(sgen_ac.wk_bars - 1) * 333; break;
            case SGEN_XRONOMORPH:    sgen_ac_ensure_defaults(); *lb = "A";    fmt_int(val, sgen_ac.xm_a); *ratio = (int32_t)(sgen_ac.xm_a - 1) * 1000 / 31; break;
            case SGEN_SCHILLINGER:   sgen_ac_ensure_defaults(); *lb = "GEN B"; fmt_int(val, sgen_ac.sc_b); *ratio = (int32_t)(sgen_ac.sc_b - 2) * 142; break;
            case SGEN_HAWKES:        sgen_ac_ensure_defaults(); *lb = "EXCT"; fmt_int(val, sgen_ac.hk_alpha); *unit = "%"; *ratio = (int32_t)sgen_ac.hk_alpha * 10; break;
            case SGEN_XENAKIS_CLOUD: sgen_ac_ensure_defaults(); *lb = "SHAP"; fmt_int(val, sgen_ac.xc_shape); *unit = "%"; *ratio = (int32_t)sgen_ac.xc_shape * 10; break;
            case SGEN_PINK_1F:       sgen_ac_ensure_defaults(); *lb = "OCT";  fmt_int(val, sgen_ac.pk_oct); *ratio = (int32_t)(sgen_ac.pk_oct - 1) * 500; break;
            case SGEN_MAP_ELITES:    sgen_fr_ensure_defaults(); *lb = "SYNC"; fmt_int(val, sgen_fr.me_sync_bin); *ratio = (int32_t)sgen_fr.me_sync_bin * 200; break;
            case SGEN_CHIMERA_SPIKE: sgen_fr_ensure_defaults(); *lb = "DRIV"; fmt_int(val, sgen_fr.cs_drive); *ratio = (int32_t)sgen_fr.cs_drive * 1000 / 127; break;
            case SGEN_HILBERT_TONNETZ: sgen_fr_ensure_defaults(); *lb = "VEL"; fmt_int(val, sgen_fr.hb_vel_map); *unit = "%"; *ratio = (int32_t)sgen_fr.hb_vel_map * 10; break;
            case SGEN_PETRI_NET:     sgen_fr_ensure_defaults(); *lb = "TOKN"; fmt_int(val, sgen_fr.pn_tokens); *ratio = (int32_t)(sgen_fr.pn_tokens - 1) * 142; break;
            default:                 *lb = "MUT";   fmt_int(val, sgen_ch.gn_mut); *unit = "%"; *ratio = (int32_t)sgen_ch.gn_mut * 10; break;
            }
            return 1;
        default: {
            uint8_t sd = 1u;
            switch (sgen.mode) {
            case SGEN_GRIDS:    *lb = "FILL"; fmt_int(val, ((int32_t)sgen.g_fill * 100 + 63) / 127); *unit = "%"; *ratio = ((int32_t)sgen.g_fill * 1000) / 127; return 1;
            case SGEN_MARBL:    sd = sgen.m_seed; break;
            case SGEN_TB3PO:    sd = sgen.t_seed; break;
            case SGEN_HARM:     sd = sgen.h_seed; break;
            case SGEN_CA1D:     sd = sgen.ca_seed; break;
            case SGEN_EUCMKV:   sd = sgen.em_seed; break;
            case SGEN_CNTRPT:   sd = sgen.cp_seed; break;
            case SGEN_TONNETZ:  sd = sgen_th.tn_seed; break;
            case SGEN_LSYS:     sd = sgen_th.ls_seed; break;
            case SGEN_TINTIN:   sd = sgen_th.tt_seed; break;
            case SGEN_SIEVES:   sd = sgen_ma.sv_seed; break;
            case SGEN_MESSIAEN: sd = sgen_ma.ms_seed; break;
            case SGEN_VOICELDR: sd = sgen_ma.vl_seed; break;
            case SGEN_LIFE2D:   sd = sgen_sp.l2_seed; break;
            case SGEN_PENDULUM: sd = sgen_sp.pd_seed; break;
            case SGEN_BOIDS:    sd = sgen_sp.bd_seed; break;
            case SGEN_RUNGLER:       sd = sgen_ch.rg_seed; break;
            case SGEN_GENETIC:       sd = sgen_ch.gn_seed; break;
            case SGEN_FACTOR_ORACLE: sgen_ac_ensure_defaults(); sd = sgen_ac.fo_seed; break;
            case SGEN_HMM_VITERBI:   sgen_ac_ensure_defaults(); sd = sgen_ac.hv_seed; break;
            case SGEN_PCFG_HARM:     sgen_ac_ensure_defaults(); sd = sgen_ac.pc_seed; break;
            case SGEN_WITEK_SYNC:    sgen_ac_ensure_defaults(); sd = sgen_ac.wk_seed; break;
            case SGEN_XRONOMORPH:    sgen_ac_ensure_defaults(); sd = sgen_ac.xm_seed; break;
            case SGEN_SCHILLINGER:   sgen_ac_ensure_defaults(); sd = sgen_ac.sc_seed; break;
            case SGEN_HAWKES:        sgen_ac_ensure_defaults(); sd = sgen_ac.hk_seed; break;
            case SGEN_XENAKIS_CLOUD: sgen_ac_ensure_defaults(); sd = sgen_ac.xc_seed; break;
            case SGEN_PINK_1F:       sgen_ac_ensure_defaults(); sd = sgen_ac.pk_seed; break;
            case SGEN_MAP_ELITES:    sgen_fr_ensure_defaults(); sd = sgen_fr.me_seed; break;
            case SGEN_CHIMERA_SPIKE: sgen_fr_ensure_defaults(); sd = sgen_fr.cs_seed; break;
            case SGEN_HILBERT_TONNETZ: sgen_fr_ensure_defaults(); sd = sgen_fr.hb_seed; break;
            case SGEN_PETRI_NET:     sgen_fr_ensure_defaults(); sd = sgen_fr.pn_seed; break;
            default:                 sd = sgen_ch.gn_seed; break;
            }
            *lb = "SEED";
            fmt_int(val, sd);
            *ratio = ((int32_t)sd * 1000) / 127;
            return 1;
        }
        }
    }

    /* SEQ > GEN 2 */
    switch (c & 3u) {
    case 0u:
        switch (sgen.mode) {
        case SGEN_GRIDS:    *lb = "CHAOS"; fmt_int(val, ((int32_t)sgen.g_chaos * 100 + 63) / 127); *unit = "%"; *ratio = ((int32_t)sgen.g_chaos * 1000) / 127; break;
        case SGEN_MARBL:    *lb = "STEPS"; fmt_int(val, ((int32_t)sgen.m_steps * 100 + 63) / 127); *unit = "%"; *ratio = ((int32_t)sgen.m_steps * 1000) / 127; break;
        case SGEN_TB3PO:    *lb = "SLIDE"; fmt_int(val, sgen.t_slide); *unit = "%"; *ratio = (int32_t)sgen.t_slide * 10; break;
        case SGEN_HARM:     *lb = "OCT";   fmt_int(val, sgen.h_oct); *ratio = ((int32_t)(sgen.h_oct - 1) * 1000) / 4; break;
        case SGEN_CA1D:     *lb = "OCT";   fmt_int(val, sgen.ca_oct); *ratio = ((int32_t)(sgen.ca_oct - 1) * 1000) / 2; break;
        case SGEN_EUCMKV:   *lb = "LEAP";  fmt_int(val, sgen.em_leap); *unit = "%"; *ratio = (int32_t)sgen.em_leap * 10; break;
        case SGEN_CNTRPT:   *lb = "DENS";  fmt_int(val, sgen.cp_dens); *unit = "%"; *ratio = (int32_t)sgen.cp_dens * 10; break;
        case SGEN_TONNETZ:  *lb = "DENS";  fmt_int(val, sgen_th.tn_dens); *unit = "%"; *ratio = (int32_t)sgen_th.tn_dens * 10; break;
        case SGEN_LSYS:     *lb = "ANGL";  fmt_int(val, sgen_th.ls_angle); *ratio = (int32_t)(sgen_th.ls_angle - 1) * 1000 / 6; break;
        case SGEN_TINTIN:   *lb = "DENS";  fmt_int(val, sgen_th.tt_dens); *unit = "%"; *ratio = (int32_t)sgen_th.tt_dens * 10; break;
        case SGEN_SIEVES:   *lb = "M2";    fmt_int(val, sgen_ma.sv_m2); *ratio = (int32_t)(sgen_ma.sv_m2 - 2) * 90; break;
        case SGEN_MESSIAEN: *lb = "PALIN"; fmt_int(val, sgen_ma.ms_palin); *ratio = (int32_t)sgen_ma.ms_palin * 200; break;
        case SGEN_VOICELDR: *lb = "DENS";  fmt_int(val, sgen_ma.vl_dens); *unit = "%"; *ratio = (int32_t)sgen_ma.vl_dens * 10; break;
        case SGEN_LIFE2D:   *lb = "GENS";  fmt_int(val, sgen_sp.l2_gens); *ratio = (int32_t)sgen_sp.l2_gens * 1000 / 32; break;
        case SGEN_PENDULUM: *lb = "DAMP";  fmt_int(val, sgen_sp.pd_damping); *unit = "%"; *ratio = (int32_t)sgen_sp.pd_damping * 10; break;
        case SGEN_BOIDS:    *lb = "COHES"; fmt_int(val, sgen_sp.bd_cohes); *ratio = (int32_t)sgen_sp.bd_cohes * 1000 / 127; break;
        case SGEN_RUNGLER:  *lb = "BITS";  fmt_int(val, sgen_ch.rg_bits); *ratio = (int32_t)(sgen_ch.rg_bits - 4) * 1000 / 12; break;
        default:            *lb = "XOVR";  fmt_int(val, sgen_ch.gn_xover); *unit = "%"; *ratio = (int32_t)sgen_ch.gn_xover * 10; break;
        }
        return 1;
    case 1u:
        if (sgen.mode == SGEN_TB3PO) { *lb = "OCT"; fmt_int(val, sgen.t_oct); *ratio = ((int32_t)(sgen.t_oct - 1) * 1000) / 2; return 1; }
        if (sgen.mode == SGEN_HARM) { *lb = "SCOPE"; str_cpy(val, sgen.h_all ? "ALL" : "TRK", 7); *ratio = sgen.h_all ? 1000 : 0; return 1; }
        if (sgen.mode == SGEN_TONNETZ) { *lb = "OCT"; fmt_int(val, sgen_th.tn_oct); *ratio = (int32_t)(sgen_th.tn_oct - 1) * 250; return 1; }
        if (sgen.mode == SGEN_LSYS) { *lb = "OCT"; fmt_int(val, sgen_th.ls_oct); *ratio = (int32_t)(sgen_th.ls_oct - 1) * 250; return 1; }
        if (sgen.mode == SGEN_TINTIN) { *lb = "OCT"; fmt_int(val, sgen_th.tt_oct); *ratio = (int32_t)(sgen_th.tt_oct - 1) * 250; return 1; }
        if (sgen.mode == SGEN_SIEVES) { *lb = "OP"; str_cpy(val, N_SV_OP[sgen_ma.sv_op % SV_OP_N], 7); *ratio = (int32_t)sgen_ma.sv_op * 333; return 1; }
        if (sgen.mode == SGEN_MESSIAEN) { *lb = "DENS"; fmt_int(val, sgen_ma.ms_dens); *unit = "%"; *ratio = (int32_t)sgen_ma.ms_dens * 10; return 1; }
        if (sgen.mode == SGEN_VOICELDR) { *lb = "BASS"; str_cpy(val, sgen_ma.vl_bass ? "ON" : "OFF", 7); *ratio = sgen_ma.vl_bass ? 1000 : 0; return 1; }
        if (sgen.mode == SGEN_LIFE2D) { *lb = "OCT"; fmt_int(val, sgen_sp.l2_oct); *ratio = (int32_t)(sgen_sp.l2_oct - 1) * 250; return 1; }
        if (sgen.mode == SGEN_PENDULUM) { *lb = "GRAV"; fmt_int(val, sgen_sp.pd_grav); *ratio = (int32_t)sgen_sp.pd_grav * 1000 / 127; return 1; }
        if (sgen.mode == SGEN_BOIDS) { *lb = "OCT"; fmt_int(val, sgen_sp.bd_oct); *ratio = (int32_t)(sgen_sp.bd_oct - 1) * 250; return 1; }
        if (sgen.mode == SGEN_RUNGLER) { *lb = "SLIDE"; fmt_int(val, sgen_ch.rg_slide_pct); *unit = "%"; *ratio = (int32_t)sgen_ch.rg_slide_pct * 10; return 1; }
        if (sgen.mode == SGEN_GENETIC) { *lb = "GEN"; fmt_int(val, sgen_ch.gn_gen); *ratio = (int32_t)(sgen_ch.gn_gen - 1) * 1000 / 31; return 1; }
        *lb = "--";
        str_cpy(val, "--", 7);
        return 0;
    case 2u:
        *lb = "REGEN";
        str_cpy(val, sgen.mode == SGEN_GENETIC ? "BR+1" : (sgen.mode == SGEN_LIFE2D ? "GEN+1" : "VAR"), 7);
        *ratio = 500;
        return 1;
    default:
        *lb = "PRINT";
        str_cpy(val, sgen_prev_valid[song.sel % NTRK] ? "->STP" : "SYNC", 7);
        *ratio = sgen_prev_valid[song.sel % NTRK] ? 1000 : 0;
        return 1;
    }
}

static step_t sgen_snap_tmp[NTRK][NSTEP] __attribute__((section(".pool")));

static void sgenu_build_preview(track_t *t)
{
    uint32_t k, ti = trk_index(t) % NTRK;
    int16_t snap_slen[NTRK];
    if (!t) return;
    /* v5.35 race fix: guard full snapshot/generate/restore so audio ISR never sees half-written steps */
    fm1_irq_off();
    for (k = 0u; k < NTRK; k++) {
        memcpy(sgen_snap_tmp[k], trk[k].step, sizeof sgen_snap_tmp[k]);
        snap_slen[k] = trk[k].p[P_SLEN];
    }
    sgen_apply(t);
    for (k = 0u; k < NTRK; k++)
        memcpy(sgen_prev_steps[k], trk[k].step, sizeof sgen_prev_steps[k]);
    for (k = 0u; k < NTRK; k++) {
        memcpy(trk[k].step, sgen_snap_tmp[k], sizeof trk[k].step);
        trk[k].p[P_SLEN] = snap_slen[k];
    }
    fm1_irq_on();
    if (sgen.mode == SGEN_HARM && sgen.h_all) {
        for (k = 0u; k < NTRK; k++)
            sgen_prev_valid[k] = 1u;
        sgen_prev_all = 1u;
    } else {
        sgen_prev_valid[ti] = 1u;
        sgen_prev_all = 0u;
    }
    sgen_prev_audition = 1u;
}

static int sgenu_print_to_step(track_t *t)
{
    uint32_t ti = trk_index(t) % NTRK, k;
    if (!t) return 0;
    if (chain_busy()) {
        ui_message("STOP TO EDIT");
        return 0;
    }
    if (!sgen_prev_valid[ti])
        sgenu_build_preview(t);
    load_begin(t, UNDO_PAT);
    fm1_irq_off();
    if (sgen.mode == SGEN_HARM && sgen.h_all && sgen_prev_all) {
        for (k = 0u; k < NTRK; k++) {
            if (!drum_track(&trk[k]) && sgen_prev_valid[k]) {
                memcpy(trk[k].step, sgen_prev_steps[k], sizeof trk[k].step);
                memset(sk_step[k], 0, sizeof sk_step[k]);
                sgen_mark_active(&trk[k]);
                sgen_prev_valid[k] = 0u;
                pat_sig[k] = ~steps_sig(&trk[k]);
            }
        }
    } else {
        memcpy(t->step, sgen_prev_steps[ti], sizeof t->step);
        memset(sk_step[ti], 0, sizeof sk_step[ti]);
        sgen_mark_active(t);
        sgen_prev_valid[ti] = 0u;
        pat_sig[ti] = ~steps_sig(t);
    }
    sgen_prev_all = 0u;
    fm1_irq_on();
    load_end(t);
    ui_message("PRINTED TO STEP");
    ui.force = 1;
    return 1;
}

static uint8_t sgenu_wrap_u8(int32_t v, int32_t n)
{
    int32_t r = v % n;
    return (uint8_t)(r < 0 ? r + n : r);
}

static void sgenu_regen_mode(uint32_t mode)
{
    switch (mode) {
    case SGEN_GRIDS:    sgen.g_chaos = (uint8_t)((sgen.g_chaos + 7u) & 127u); break;
    case SGEN_MARBL:    sgen.m_seed = (uint8_t)((sgen.m_seed % 126u) + 1u); break;
    case SGEN_TB3PO:    sgen.t_seed = (uint8_t)((sgen.t_seed % 126u) + 1u); break;
    case SGEN_HARM:     sgen.h_seed = (uint8_t)((sgen.h_seed % 126u) + 1u); break;
    case SGEN_CA1D:     sgen.ca_seed = (uint8_t)((sgen.ca_seed % 126u) + 1u); break;
    case SGEN_EUCMKV:   sgen.em_seed = (uint8_t)((sgen.em_seed % 126u) + 1u); break;
    case SGEN_CNTRPT:   sgen.cp_seed = (uint8_t)((sgen.cp_seed % 126u) + 1u); break;
    case SGEN_TONNETZ:  sgen_th.tn_seed = (uint8_t)((sgen_th.tn_seed % 126u) + 1u); break;
    case SGEN_LSYS:     sgen_th.ls_seed = (uint8_t)((sgen_th.ls_seed % 126u) + 1u); break;
    case SGEN_TINTIN:   sgen_th.tt_seed = (uint8_t)((sgen_th.tt_seed % 126u) + 1u); break;
    case SGEN_SIEVES:   sgen_ma.sv_seed = (uint8_t)((sgen_ma.sv_seed % 126u) + 1u); break;
    case SGEN_MESSIAEN: sgen_ma.ms_seed = (uint8_t)((sgen_ma.ms_seed % 126u) + 1u); break;
    case SGEN_VOICELDR: sgen_ma.vl_seed = (uint8_t)((sgen_ma.vl_seed % 126u) + 1u); break;
    case SGEN_LIFE2D:   sgen_life2d_step_gen(); break;
    case SGEN_PENDULUM: sgen_sp.pd_seed = (uint8_t)((sgen_sp.pd_seed % 126u) + 1u); break;
    case SGEN_BOIDS:    sgen_sp.bd_seed = (uint8_t)((sgen_sp.bd_seed % 126u) + 1u); break;
    case SGEN_RUNGLER:       sgen_ch.rg_seed = (uint8_t)((sgen_ch.rg_seed % 126u) + 1u); break;
    case SGEN_GENETIC:       sgen_genetic_evolve_step(); break;
    case SGEN_FACTOR_ORACLE: sgen_ac_ensure_defaults(); sgen_ac.fo_seed = (uint8_t)((sgen_ac.fo_seed % 126u) + 1u); break;
    case SGEN_HMM_VITERBI:   sgen_ac_ensure_defaults(); sgen_ac.hv_seed = (uint8_t)((sgen_ac.hv_seed % 126u) + 1u); break;
    case SGEN_PCFG_HARM:     sgen_ac_ensure_defaults(); sgen_ac.pc_seed = (uint8_t)((sgen_ac.pc_seed % 126u) + 1u); break;
    case SGEN_WITEK_SYNC:    sgen_ac_ensure_defaults(); sgen_ac.wk_seed = (uint8_t)((sgen_ac.wk_seed % 126u) + 1u); break;
    case SGEN_XRONOMORPH:    sgen_ac_ensure_defaults(); sgen_ac.xm_seed = (uint8_t)((sgen_ac.xm_seed % 126u) + 1u); break;
    case SGEN_SCHILLINGER:   sgen_ac_ensure_defaults(); sgen_ac.sc_seed = (uint8_t)((sgen_ac.sc_seed % 126u) + 1u); break;
    case SGEN_HAWKES:        sgen_ac_ensure_defaults(); sgen_ac.hk_seed = (uint8_t)((sgen_ac.hk_seed % 126u) + 1u); break;
    case SGEN_XENAKIS_CLOUD: sgen_ac_ensure_defaults(); sgen_ac.xc_seed = (uint8_t)((sgen_ac.xc_seed % 126u) + 1u); break;
    case SGEN_PINK_1F:       sgen_ac_ensure_defaults(); sgen_ac.pk_seed = (uint8_t)((sgen_ac.pk_seed % 126u) + 1u); break;
    case SGEN_MAP_ELITES:    sgen_fr_ensure_defaults(); sgen_fr.me_seed = (uint8_t)((sgen_fr.me_seed % 126u) + 1u); break;
    case SGEN_CHIMERA_SPIKE: sgen_fr_ensure_defaults(); sgen_fr.cs_seed = (uint8_t)((sgen_fr.cs_seed % 126u) + 1u); break;
    case SGEN_HILBERT_TONNETZ: sgen_fr_ensure_defaults(); sgen_fr.hb_seed = (uint8_t)((sgen_fr.hb_seed % 126u) + 1u); break;
    case SGEN_PETRI_NET:     sgen_fr_ensure_defaults(); sgen_fr.pn_seed = (uint8_t)((sgen_fr.pn_seed % 126u) + 1u); break;
    default:                 sgen_genetic_evolve_step(); break;
    }
}

static void sgenu_knob(int page_idx, uint32_t c, int32_t s)
{
    int dir = s > 0 ? 1 : -1;
    sgen_ensure_defaults();
    if (!s)
        return;

    if (page_idx == 2) {
        /* SEQ > GEN 3: Frontier & Spatial Lab Knobs (non-destructive preview) */
        static const uint8_t P3_MODES[6] = {
            SGEN_CA1D, SGEN_EUCMKV, SGEN_CNTRPT, SGEN_LIFE2D, SGEN_PENDULUM, SGEN_BOIDS
        };
        uint32_t fmode = sgenu_page3_mode(sgen.mode);
        switch (c & 3u) {
        case 0u: {
            uint32_t idx = 3u, k;
            for (k = 0u; k < 6u; k++) if (P3_MODES[k] == fmode) { idx = k; break; }
            sgen.mode = P3_MODES[sgenu_wrap_u8((int32_t)idx + dir, 6)];
            break;
        }
        case 1u:
            sgen.mode = (uint8_t)fmode;
            if (fmode == SGEN_CA1D) sgen.ca_rule = (uint8_t)((sgen.ca_rule + 4u + dir) & 3u);
            else if (fmode == SGEN_EUCMKV) sgen.em_pulses = (uint8_t)clamp((int32_t)sgen.em_pulses + dir, 1, sgen.em_steps ? sgen.em_steps : 16);
            else if (fmode == SGEN_CNTRPT) sgen.cp_motion = (uint8_t)((sgen.cp_motion + 4u + dir) & 3u);
            else if (fmode == SGEN_LIFE2D) { sgen_sp.l2_preset = sgenu_wrap_u8((int32_t)sgen_sp.l2_preset + dir, SGEN_L2_PRESET_N); sgen_l2d_custom = 0u; }
            else if (fmode == SGEN_PENDULUM) sgen_sp.pd_count = (uint8_t)clamp((int32_t)sgen_sp.pd_count + dir, 3, 8);
            else sgen_sp.bd_cohes = (uint8_t)clamp((int32_t)sgen_sp.bd_cohes + s * 3, 0, 127);
            break;
        case 2u:
            sgen.mode = (uint8_t)fmode;
            if (fmode == SGEN_CA1D) sgen.ca_dens = (uint8_t)clamp((int32_t)sgen.ca_dens + s * 2, 10, 100);
            else if (fmode == SGEN_EUCMKV) sgen.em_leap = (uint8_t)clamp((int32_t)sgen.em_leap + s * 2, 0, 100);
            else if (fmode == SGEN_CNTRPT) sgen.cp_ref = (uint8_t)((sgen.cp_ref + (NTRK + 1u) + dir) % (NTRK + 1u));
            else if (fmode == SGEN_LIFE2D) sgen_sp.l2_rule = sgenu_wrap_u8((int32_t)sgen_sp.l2_rule + dir, SGEN_L2_RULE_N);
            else if (fmode == SGEN_PENDULUM) sgen_sp.pd_spread = (uint8_t)clamp((int32_t)sgen_sp.pd_spread + s * 3, 1, 127);
            else sgen_sp.bd_speed = (uint8_t)clamp((int32_t)sgen_sp.bd_speed + s * 3, 1, 127);
            break;
        default:
            sgen.mode = (uint8_t)fmode;
            sgenu_regen_mode(fmode);
            break;
        }
    } else if (page_idx == 3) {
        /* SEQ > GEN 4: Theory/Math + Evolve Lab Knobs */
        static const uint8_t P4_MODES[8] = {
            SGEN_TONNETZ, SGEN_LSYS, SGEN_TINTIN, SGEN_SIEVES,
            SGEN_MESSIAEN, SGEN_VOICELDR, SGEN_RUNGLER, SGEN_GENETIC
        };
        uint32_t emode = sgenu_page4_mode(sgen.mode);
        switch (c & 3u) {
        case 0u: {
            uint32_t idx = 0u, k;
            for (k = 0u; k < 8u; k++) if (P4_MODES[k] == emode) { idx = k; break; }
            sgen.mode = P4_MODES[sgenu_wrap_u8((int32_t)idx + dir, 8)];
            break;
        }
        case 1u:
            sgen.mode = (uint8_t)emode;
            if (emode == SGEN_TONNETZ) sgen_th.tn_rule = sgenu_wrap_u8((int32_t)sgen_th.tn_rule + dir, 6);
            else if (emode == SGEN_LSYS) sgen_th.ls_axiom = sgenu_wrap_u8((int32_t)sgen_th.ls_axiom + dir, 6);
            else if (emode == SGEN_TINTIN) sgen_th.tt_mode = sgenu_wrap_u8((int32_t)sgen_th.tt_mode + dir, 6);
            else if (emode == SGEN_SIEVES) sgen_ma.sv_expr = sgenu_wrap_u8((int32_t)sgen_ma.sv_expr + dir, SV_EXPR_N);
            else if (emode == SGEN_MESSIAEN) sgen_ma.ms_mode = sgenu_wrap_u8((int32_t)sgen_ma.ms_mode + dir, 7);
            else if (emode == SGEN_VOICELDR) sgen_ma.vl_prog = sgenu_wrap_u8((int32_t)sgen_ma.vl_prog + dir, VL_PROG_N);
            else if (emode == SGEN_RUNGLER) sgen_ch.rg_chaos = (uint8_t)clamp((int32_t)sgen_ch.rg_chaos + s * 3, 0, 127);
            else sgen_ch.gn_target = sgenu_wrap_u8((int32_t)sgen_ch.gn_target + dir, SGEN_GN_TARGET_N);
            break;
        case 2u:
            sgen.mode = (uint8_t)emode;
            if (emode == SGEN_TONNETZ) sgen_th.tn_voicing = (uint8_t)((sgen_th.tn_voicing + 4u + dir) & 3u);
            else if (emode == SGEN_LSYS) sgen_th.ls_gen = (uint8_t)clamp((int32_t)sgen_th.ls_gen + dir, 1, 4);
            else if (emode == SGEN_TINTIN) sgen_th.tt_m_dir = sgenu_wrap_u8((int32_t)sgen_th.tt_m_dir + dir, 5);
            else if (emode == SGEN_SIEVES) sgen_ma.sv_m1 = (uint8_t)clamp((int32_t)sgen_ma.sv_m1 + dir, 2, 13);
            else if (emode == SGEN_MESSIAEN) sgen_ma.ms_transp = sgenu_wrap_u8((int32_t)sgen_ma.ms_transp + dir, 12);
            else if (emode == SGEN_VOICELDR) sgen_ma.vl_orn = (uint8_t)clamp((int32_t)sgen_ma.vl_orn + s * 4, 0, 100);
            else if (emode == SGEN_RUNGLER) sgen_ch.rg_ratio = (uint8_t)clamp((int32_t)sgen_ch.rg_ratio + dir, 1, 16);
            else sgen_genetic_evolve_step();
            break;
        default:
            sgen.mode = (uint8_t)emode;
            sgenu_regen_mode(emode);
            break;
        }
    } else if (page_idx == 0) {
        switch (c & 3u) {
        case 0u:
            sgen.mode = (uint8_t)clamp((int32_t)sgen.mode + dir, 0, SGEN_N - 1);
            break;
        case 1u:
            switch (sgen.mode) {
            case SGEN_GRIDS:    sgen.g_x = (uint8_t)clamp((int32_t)sgen.g_x + s * 2, 0, 127); break;
            case SGEN_MARBL:    sgen.m_deja = (uint8_t)clamp((int32_t)sgen.m_deja + s * 2, 0, 127); break;
            case SGEN_TB3PO:    sgen.t_dens = (uint8_t)clamp((int32_t)sgen.t_dens + s * 2, 5, 100); break;
            case SGEN_HARM:     sgen.h_prog = (uint8_t)clamp((int32_t)sgen.h_prog + dir, 0, 5); break;
            case SGEN_CA1D:     sgen.ca_rule = (uint8_t)((sgen.ca_rule + 4u + dir) & 3u); break;
            case SGEN_EUCMKV:
                sgen.em_steps = (uint8_t)clamp((int32_t)sgen.em_steps + dir, 4, 32);
                if (sgen.em_pulses > sgen.em_steps) sgen.em_pulses = sgen.em_steps;
                break;
            case SGEN_CNTRPT:   sgen.cp_motion = (uint8_t)((sgen.cp_motion + 4u + dir) & 3u); break;
            case SGEN_TONNETZ:  sgen_th.tn_root = sgenu_wrap_u8((int32_t)sgen_th.tn_root + dir, 12); break;
            case SGEN_LSYS:     sgen_th.ls_axiom = sgenu_wrap_u8((int32_t)sgen_th.ls_axiom + dir, 6); break;
            case SGEN_TINTIN:   sgen_th.tt_mode = sgenu_wrap_u8((int32_t)sgen_th.tt_mode + dir, 6); break;
            case SGEN_SIEVES:   sgen_ma.sv_expr = sgenu_wrap_u8((int32_t)sgen_ma.sv_expr + dir, SV_EXPR_N); break;
            case SGEN_MESSIAEN: sgen_ma.ms_mode = sgenu_wrap_u8((int32_t)sgen_ma.ms_mode + dir, 7); break;
            case SGEN_VOICELDR: sgen_ma.vl_prog = sgenu_wrap_u8((int32_t)sgen_ma.vl_prog + dir, VL_PROG_N); break;
            case SGEN_LIFE2D:   sgen_sp.l2_preset = sgenu_wrap_u8((int32_t)sgen_sp.l2_preset + dir, SGEN_L2_PRESET_N); sgen_l2d_custom = 0u; break;
            case SGEN_PENDULUM: sgen_sp.pd_count = (uint8_t)clamp((int32_t)sgen_sp.pd_count + dir, 3, 8); break;
            case SGEN_BOIDS:    sgen_sp.bd_sep = (uint8_t)clamp((int32_t)sgen_sp.bd_sep + s * 3, 0, 127); break;
            case SGEN_RUNGLER:       sgen_ch.rg_chaos = (uint8_t)clamp((int32_t)sgen_ch.rg_chaos + s * 3, 0, 127); break;
            case SGEN_GENETIC:       sgen_ch.gn_target = sgenu_wrap_u8((int32_t)sgen_ch.gn_target + dir, SGEN_GN_TARGET_N); break;
            case SGEN_FACTOR_ORACLE: sgen_ac_ensure_defaults(); sgen_ac.fo_recomb = (uint8_t)clamp((int32_t)sgen_ac.fo_recomb + s * 3, 0, 100); break;
            case SGEN_HMM_VITERBI:   sgen_ac_ensure_defaults(); sgen_ac.hv_ref = sgenu_wrap_u8((int32_t)sgen_ac.hv_ref + dir, (int32_t)NTRK); break;
            case SGEN_PCFG_HARM:     sgen_ac_ensure_defaults(); sgen_ac.pc_depth = (uint8_t)clamp((int32_t)sgen_ac.pc_depth + dir, 1, 3); break;
            case SGEN_WITEK_SYNC:    sgen_ac_ensure_defaults(); sgen_ac.wk_target = (uint8_t)clamp((int32_t)sgen_ac.wk_target + s * 3, 0, 100); break;
            case SGEN_XRONOMORPH:    sgen_ac_ensure_defaults(); sgen_ac.xm_mode = sgenu_wrap_u8((int32_t)sgen_ac.xm_mode + dir, 3); break;
            case SGEN_SCHILLINGER:   sgen_ac_ensure_defaults(); sgen_ac.sc_a = (uint8_t)clamp((int32_t)sgen_ac.sc_a + dir, 2, 9); break;
            case SGEN_HAWKES:        sgen_ac_ensure_defaults(); sgen_ac.hk_mu = (uint8_t)clamp((int32_t)sgen_ac.hk_mu + s * 3, 1, 100); break;
            case SGEN_XENAKIS_CLOUD: sgen_ac_ensure_defaults(); sgen_ac.xc_dist = (uint8_t)(sgen_ac.xc_dist ^ 1u); break;
            case SGEN_PINK_1F:       sgen_ac_ensure_defaults(); sgen_ac.pk_exp = (uint8_t)clamp((int32_t)sgen_ac.pk_exp + s * 3, 0, 100); break;
            case SGEN_MAP_ELITES:    sgen_fr_ensure_defaults(); sgen_fr.me_dens_bin = sgenu_wrap_u8((int32_t)sgen_fr.me_dens_bin + dir, (int32_t)SGEN_ME_BINS); break;
            case SGEN_CHIMERA_SPIKE: sgen_fr_ensure_defaults(); sgen_fr.cs_mode = (uint8_t)(sgen_fr.cs_mode ^ 1u); break;
            case SGEN_HILBERT_TONNETZ: sgen_fr_ensure_defaults(); sgen_fr.hb_order = (uint8_t)clamp((int32_t)sgen_fr.hb_order + dir, 2, 4); break;
            case SGEN_PETRI_NET:     sgen_fr_ensure_defaults(); sgen_fr.pn_topo = sgenu_wrap_u8((int32_t)sgen_fr.pn_topo + dir, 3); break;
            default:                 sgen_ch.gn_target = sgenu_wrap_u8((int32_t)sgen_ch.gn_target + dir, SGEN_GN_TARGET_N); break;
            }
            break;
        case 2u:
            switch (sgen.mode) {
            case SGEN_GRIDS:    sgen.g_y = (uint8_t)clamp((int32_t)sgen.g_y + s * 2, 0, 127); break;
            case SGEN_MARBL:    sgen.m_bias = (uint8_t)clamp((int32_t)sgen.m_bias + s * 2, 0, 127); break;
            case SGEN_TB3PO:    sgen.t_acc = (uint8_t)clamp((int32_t)sgen.t_acc + s * 2, 0, 100); break;
            case SGEN_HARM:     sgen.h_dens = (uint8_t)clamp((int32_t)sgen.h_dens + s * 2, 16, 127); break;
            case SGEN_CA1D:     sgen.ca_dens = (uint8_t)clamp((int32_t)sgen.ca_dens + s * 2, 10, 100); break;
            case SGEN_EUCMKV:   sgen.em_pulses = (uint8_t)clamp((int32_t)sgen.em_pulses + dir, 1, sgen.em_steps ? sgen.em_steps : 16); break;
            case SGEN_CNTRPT:   sgen.cp_ref = (uint8_t)((sgen.cp_ref + (NTRK + 1u) + dir) % (NTRK + 1u)); break;
            case SGEN_TONNETZ:  sgen_th.tn_rule = sgenu_wrap_u8((int32_t)sgen_th.tn_rule + dir, 6); break;
            case SGEN_LSYS:     sgen_th.ls_gen = (uint8_t)clamp((int32_t)sgen_th.ls_gen + dir, 1, 4); break;
            case SGEN_TINTIN:   sgen_th.tt_t_chord = (uint8_t)((sgen_th.tt_t_chord + 4u + dir) & 3u); break;
            case SGEN_SIEVES:   sgen_ma.sv_m1 = (uint8_t)clamp((int32_t)sgen_ma.sv_m1 + dir, 2, 13); break;
            case SGEN_MESSIAEN: sgen_ma.ms_transp = sgenu_wrap_u8((int32_t)sgen_ma.ms_transp + dir, 12); break;
            case SGEN_VOICELDR: sgen_ma.vl_orn = (uint8_t)clamp((int32_t)sgen_ma.vl_orn + s * 4, 0, 100); break;
            case SGEN_LIFE2D:   sgen_sp.l2_rule = sgenu_wrap_u8((int32_t)sgen_sp.l2_rule + dir, SGEN_L2_RULE_N); break;
            case SGEN_PENDULUM: sgen_sp.pd_spread = (uint8_t)clamp((int32_t)sgen_sp.pd_spread + s * 3, 1, 127); break;
            case SGEN_BOIDS:    sgen_sp.bd_align = (uint8_t)clamp((int32_t)sgen_sp.bd_align + s * 3, 0, 127); break;
            case SGEN_RUNGLER:       sgen_ch.rg_ratio = (uint8_t)clamp((int32_t)sgen_ch.rg_ratio + dir, 1, 16); break;
            case SGEN_GENETIC:       sgen_ch.gn_mut = (uint8_t)clamp((int32_t)sgen_ch.gn_mut + s * 4, 0, 100); break;
            case SGEN_FACTOR_ORACLE: sgen_ac_ensure_defaults(); sgen_ac.fo_min_lrs = (uint8_t)clamp((int32_t)sgen_ac.fo_min_lrs + dir, 0, 8); break;
            case SGEN_HMM_VITERBI:   sgen_ac_ensure_defaults(); sgen_ac.hv_style = (uint8_t)(sgen_ac.hv_style ^ 1u); break;
            case SGEN_PCFG_HARM:     sgen_ac_ensure_defaults(); sgen_ac.pc_sec_dom = (uint8_t)clamp((int32_t)sgen_ac.pc_sec_dom + s * 3, 0, 100); break;
            case SGEN_WITEK_SYNC:    sgen_ac_ensure_defaults(); sgen_ac.wk_bars = (uint8_t)clamp((int32_t)sgen_ac.wk_bars + dir, 1, 4); break;
            case SGEN_XRONOMORPH:    sgen_ac_ensure_defaults(); sgen_ac.xm_a = (uint8_t)clamp((int32_t)sgen_ac.xm_a + dir, 1, 32); break;
            case SGEN_SCHILLINGER:   sgen_ac_ensure_defaults(); sgen_ac.sc_b = (uint8_t)clamp((int32_t)sgen_ac.sc_b + dir, 2, 9); break;
            case SGEN_HAWKES:        sgen_ac_ensure_defaults(); sgen_ac.hk_alpha = (uint8_t)clamp((int32_t)sgen_ac.hk_alpha + s * 3, 0, 100); break;
            case SGEN_XENAKIS_CLOUD: sgen_ac_ensure_defaults(); sgen_ac.xc_shape = (uint8_t)clamp((int32_t)sgen_ac.xc_shape + s * 3, 1, 100); break;
            case SGEN_PINK_1F:       sgen_ac_ensure_defaults(); sgen_ac.pk_oct = (uint8_t)clamp((int32_t)sgen_ac.pk_oct + dir, 1, 3); break;
            case SGEN_MAP_ELITES:    sgen_fr_ensure_defaults(); sgen_fr.me_sync_bin = sgenu_wrap_u8((int32_t)sgen_fr.me_sync_bin + dir, (int32_t)SGEN_ME_BINS); break;
            case SGEN_CHIMERA_SPIKE: sgen_fr_ensure_defaults(); sgen_fr.cs_drive = (uint8_t)clamp((int32_t)sgen_fr.cs_drive + s * 3, 1, 127); break;
            case SGEN_HILBERT_TONNETZ: sgen_fr_ensure_defaults(); sgen_fr.hb_vel_map = (uint8_t)clamp((int32_t)sgen_fr.hb_vel_map + s * 3, 0, 100); break;
            case SGEN_PETRI_NET:     sgen_fr_ensure_defaults(); sgen_fr.pn_tokens = (uint8_t)clamp((int32_t)sgen_fr.pn_tokens + dir, 1, 8); break;
            default:                 sgen_ch.gn_mut = (uint8_t)clamp((int32_t)sgen_ch.gn_mut + s * 4, 0, 100); break;
            }
            break;
        default:
            switch (sgen.mode) {
            case SGEN_GRIDS:    sgen.g_fill = (uint8_t)clamp((int32_t)sgen.g_fill + s * 2, 0, 127); break;
            case SGEN_MARBL:    sgen.m_seed = (uint8_t)clamp((int32_t)sgen.m_seed + s, 1, 127); break;
            case SGEN_TB3PO:    sgen.t_seed = (uint8_t)clamp((int32_t)sgen.t_seed + s, 1, 127); break;
            case SGEN_HARM:     sgen.h_seed = (uint8_t)clamp((int32_t)sgen.h_seed + s, 1, 127); break;
            case SGEN_CA1D:     sgen.ca_seed = (uint8_t)clamp((int32_t)sgen.ca_seed + s, 1, 127); break;
            case SGEN_EUCMKV:   sgen.em_seed = (uint8_t)clamp((int32_t)sgen.em_seed + s, 1, 127); break;
            case SGEN_CNTRPT:   sgen.cp_seed = (uint8_t)clamp((int32_t)sgen.cp_seed + s, 1, 127); break;
            case SGEN_TONNETZ:  sgen_th.tn_seed = (uint8_t)clamp((int32_t)sgen_th.tn_seed + s, 1, 127); break;
            case SGEN_LSYS:     sgen_th.ls_seed = (uint8_t)clamp((int32_t)sgen_th.ls_seed + s, 1, 127); break;
            case SGEN_TINTIN:   sgen_th.tt_seed = (uint8_t)clamp((int32_t)sgen_th.tt_seed + s, 1, 127); break;
            case SGEN_SIEVES:   sgen_ma.sv_seed = (uint8_t)clamp((int32_t)sgen_ma.sv_seed + s, 1, 127); break;
            case SGEN_MESSIAEN: sgen_ma.ms_seed = (uint8_t)clamp((int32_t)sgen_ma.ms_seed + s, 1, 127); break;
            case SGEN_VOICELDR: sgen_ma.vl_seed = (uint8_t)clamp((int32_t)sgen_ma.vl_seed + s, 1, 127); break;
            case SGEN_LIFE2D:   sgen_sp.l2_seed = (uint8_t)clamp((int32_t)sgen_sp.l2_seed + s, 1, 127); sgen_l2d_custom = 0u; break;
            case SGEN_PENDULUM: sgen_sp.pd_seed = (uint8_t)clamp((int32_t)sgen_sp.pd_seed + s, 1, 127); break;
            case SGEN_BOIDS:    sgen_sp.bd_seed = (uint8_t)clamp((int32_t)sgen_sp.bd_seed + s, 1, 127); break;
            case SGEN_RUNGLER:       sgen_ch.rg_seed = (uint8_t)clamp((int32_t)sgen_ch.rg_seed + s, 1, 127); break;
            case SGEN_GENETIC:       sgen_ch.gn_seed = (uint8_t)clamp((int32_t)sgen_ch.gn_seed + s, 1, 127); break;
            case SGEN_FACTOR_ORACLE: sgen_ac_ensure_defaults(); sgen_ac.fo_seed = (uint8_t)clamp((int32_t)sgen_ac.fo_seed + s, 1, 127); break;
            case SGEN_HMM_VITERBI:   sgen_ac_ensure_defaults(); sgen_ac.hv_seed = (uint8_t)clamp((int32_t)sgen_ac.hv_seed + s, 1, 127); break;
            case SGEN_PCFG_HARM:     sgen_ac_ensure_defaults(); sgen_ac.pc_seed = (uint8_t)clamp((int32_t)sgen_ac.pc_seed + s, 1, 127); break;
            case SGEN_WITEK_SYNC:    sgen_ac_ensure_defaults(); sgen_ac.wk_seed = (uint8_t)clamp((int32_t)sgen_ac.wk_seed + s, 1, 127); break;
            case SGEN_XRONOMORPH:    sgen_ac_ensure_defaults(); sgen_ac.xm_seed = (uint8_t)clamp((int32_t)sgen_ac.xm_seed + s, 1, 127); break;
            case SGEN_SCHILLINGER:   sgen_ac_ensure_defaults(); sgen_ac.sc_seed = (uint8_t)clamp((int32_t)sgen_ac.sc_seed + s, 1, 127); break;
            case SGEN_HAWKES:        sgen_ac_ensure_defaults(); sgen_ac.hk_seed = (uint8_t)clamp((int32_t)sgen_ac.hk_seed + s, 1, 127); break;
            case SGEN_XENAKIS_CLOUD: sgen_ac_ensure_defaults(); sgen_ac.xc_seed = (uint8_t)clamp((int32_t)sgen_ac.xc_seed + s, 1, 127); break;
            case SGEN_PINK_1F:       sgen_ac_ensure_defaults(); sgen_ac.pk_seed = (uint8_t)clamp((int32_t)sgen_ac.pk_seed + s, 1, 127); break;
            case SGEN_MAP_ELITES:    sgen_fr_ensure_defaults(); sgen_fr.me_seed = (uint8_t)clamp((int32_t)sgen_fr.me_seed + s, 1, 127); break;
            case SGEN_CHIMERA_SPIKE: sgen_fr_ensure_defaults(); sgen_fr.cs_seed = (uint8_t)clamp((int32_t)sgen_fr.cs_seed + s, 1, 127); break;
            case SGEN_HILBERT_TONNETZ: sgen_fr_ensure_defaults(); sgen_fr.hb_seed = (uint8_t)clamp((int32_t)sgen_fr.hb_seed + s, 1, 127); break;
            case SGEN_PETRI_NET:     sgen_fr_ensure_defaults(); sgen_fr.pn_seed = (uint8_t)clamp((int32_t)sgen_fr.pn_seed + s, 1, 127); break;
            default:                 sgen_ch.gn_seed = (uint8_t)clamp((int32_t)sgen_ch.gn_seed + s, 1, 127); break;
            }
            break;
        }
    } else {
        /* SEQ > GEN 2 */
        switch (c & 3u) {
        case 0u:
            switch (sgen.mode) {
            case SGEN_GRIDS:    sgen.g_chaos = (uint8_t)clamp((int32_t)sgen.g_chaos + s * 2, 0, 127); break;
            case SGEN_MARBL:    sgen.m_steps = (uint8_t)clamp((int32_t)sgen.m_steps + s * 2, 0, 127); break;
            case SGEN_TB3PO:    sgen.t_slide = (uint8_t)clamp((int32_t)sgen.t_slide + s * 2, 0, 100); break;
            case SGEN_HARM:     sgen.h_oct = (uint8_t)clamp((int32_t)sgen.h_oct + dir, 1, 5); break;
            case SGEN_CA1D:     sgen.ca_oct = (uint8_t)clamp((int32_t)sgen.ca_oct + dir, 1, 3); break;
            case SGEN_EUCMKV:   sgen.em_leap = (uint8_t)clamp((int32_t)sgen.em_leap + s * 2, 0, 100); break;
            case SGEN_CNTRPT:   sgen.cp_dens = (uint8_t)clamp((int32_t)sgen.cp_dens + s * 2, 16, 100); break;
            case SGEN_TONNETZ:  sgen_th.tn_dens = (uint8_t)clamp((int32_t)sgen_th.tn_dens + s * 3, 1, 100); break;
            case SGEN_LSYS:     sgen_th.ls_angle = (uint8_t)clamp((int32_t)sgen_th.ls_angle + dir, 1, 7); break;
            case SGEN_TINTIN:   sgen_th.tt_dens = (uint8_t)clamp((int32_t)sgen_th.tt_dens + s * 3, 1, 100); break;
            case SGEN_SIEVES:   sgen_ma.sv_m2 = (uint8_t)clamp((int32_t)sgen_ma.sv_m2 + dir, 2, 13); break;
            case SGEN_MESSIAEN: sgen_ma.ms_palin = sgenu_wrap_u8((int32_t)sgen_ma.ms_palin + dir, 6); break;
            case SGEN_VOICELDR: sgen_ma.vl_dens = (uint8_t)clamp((int32_t)sgen_ma.vl_dens + s * 4, 20, 100); break;
            case SGEN_LIFE2D:   sgen_sp.l2_gens = (uint8_t)clamp((int32_t)sgen_sp.l2_gens + dir, 0, 32); sgen_l2d_custom = 0u; break;
            case SGEN_PENDULUM: sgen_sp.pd_damping = (uint8_t)clamp((int32_t)sgen_sp.pd_damping + s * 3, 0, 100); break;
            case SGEN_BOIDS:    sgen_sp.bd_cohes = (uint8_t)clamp((int32_t)sgen_sp.bd_cohes + s * 3, 0, 127); break;
            case SGEN_RUNGLER:  sgen_ch.rg_bits = (uint8_t)clamp((int32_t)sgen_ch.rg_bits + dir, 4, 16); break;
            default:            sgen_ch.gn_xover = (uint8_t)clamp((int32_t)sgen_ch.gn_xover + s * 4, 0, 100); break;
            }
            break;
        case 1u:
            if (sgen.mode == SGEN_TB3PO) sgen.t_oct = (uint8_t)clamp((int32_t)sgen.t_oct + dir, 1, 3);
            else if (sgen.mode == SGEN_HARM) sgen.h_all = (uint8_t)(s > 0 ? 1u : 0u);
            else if (sgen.mode == SGEN_TONNETZ) sgen_th.tn_oct = (uint8_t)clamp((int32_t)sgen_th.tn_oct + dir, 1, 5);
            else if (sgen.mode == SGEN_LSYS) sgen_th.ls_oct = (uint8_t)clamp((int32_t)sgen_th.ls_oct + dir, 1, 5);
            else if (sgen.mode == SGEN_TINTIN) sgen_th.tt_oct = (uint8_t)clamp((int32_t)sgen_th.tt_oct + dir, 1, 5);
            else if (sgen.mode == SGEN_SIEVES) sgen_ma.sv_op = sgenu_wrap_u8((int32_t)sgen_ma.sv_op + dir, SV_OP_N);
            else if (sgen.mode == SGEN_MESSIAEN) sgen_ma.ms_dens = (uint8_t)clamp((int32_t)sgen_ma.ms_dens + s * 4, 10, 100);
            else if (sgen.mode == SGEN_VOICELDR) sgen_ma.vl_bass = (uint8_t)(s > 0 ? 1u : 0u);
            else if (sgen.mode == SGEN_LIFE2D) sgen_sp.l2_oct = (uint8_t)clamp((int32_t)sgen_sp.l2_oct + dir, 1, 5);
            else if (sgen.mode == SGEN_PENDULUM) sgen_sp.pd_grav = (uint8_t)clamp((int32_t)sgen_sp.pd_grav + s * 3, 1, 127);
            else if (sgen.mode == SGEN_BOIDS) sgen_sp.bd_oct = (uint8_t)clamp((int32_t)sgen_sp.bd_oct + dir, 1, 5);
            else if (sgen.mode == SGEN_RUNGLER) sgen_ch.rg_slide_pct = (uint8_t)clamp((int32_t)sgen_ch.rg_slide_pct + s * 4, 0, 100);
            else if (sgen.mode == SGEN_GENETIC) sgen_ch.gn_gen = (uint8_t)clamp((int32_t)sgen_ch.gn_gen + dir, 1, 32);
            else return;
            break;
        case 2u:
        default:
            /* REGEN / PRINT knob turns always update non-destructive preview; PRINT tap commits */
            sgenu_regen_mode(sgen.mode);
            break;
        }
    }

    sgenu_build_preview(TSEL);
    ui.force = 1;
}

static void sgenu_draw_disc(int32_t cx, int32_t cy, int32_t r, uint16_t fill, uint16_t under)
{
    if (r <= 0) {
        cv_pset(cx, cy, fill);
        return;
    }
    cv_rrect(cx - r, cy - r, 2 * r + 1, 2 * r + 1, -r, fill, under);
}

static void sgenu_draw_step_strip(const track_t *t, int32_t x0, int32_t y0, int32_t w, int32_t sh,
                                  uint32_t base_s, uint16_t tc, uint16_t bg)
{
    uint32_t i;
    int32_t cw = w / 16;
    uint32_t ti = trk_index(t) % NTRK;
    const step_t *steps = (sgen_prev_valid[ti] && (ti == (song.sel % NTRK) || (sgen_prev_all && ti < NTRK)))
                          ? sgen_prev_steps[ti] : t->step;
    uint32_t slen = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint32_t ph = song.playing ? (t->seq_idx % slen) : 0xFFFFu;
    int is_drm = drum_track(t);

    if (cw < 4) cw = 4;
    cv_line(x0, y0 + sh / 2, x0 + w, y0 + sh / 2, T_RAISE);
    for (i = 0u; i < 16u; i++) {
        uint32_t si = (base_s + i) % NSTEP;
        const step_t *st = &steps[si];
        int32_t bx = x0 + (int32_t)i * cw;
        int play = (si == ph);
        int active = (st->time == ST_NOTE && (st->n || st->hit));
        int tie = (st->time == ST_TIE);
        if (active) {
            int32_t val = is_drm ? (int32_t)(step_vel(st) ? step_vel(st) : 96u)
                                 : clamp(((int32_t)st->note[0] - 24) * 127 / 72, 12, 127);
            int32_t bh = clamp(val * (sh - 6) / 127, 4, sh - 6);
            int32_t py = y0 + sh - 3 - bh;
            uint16_t col = play ? T_TEXT : ((st->flags & SF_ACCENT) || st->acc) ? T_ACCENT : tc;
            cv_rrect(bx + 1, py, cw - 2, bh, 1, col, bg);
            if (st->flags & SF_SLIDE)
                cv_rect(bx + 1, py, cw, 2, T_THEME);
        } else if (tie) {
            cv_rect(bx + 1, y0 + sh / 2 - 2, cw - 2, 4, play ? T_TEXT : T_MID);
        } else {
            cv_rect(bx + 2, y0 + sh - 5, cw - 4, 2, play ? T_ACCENT : T_DIM);
        }
    }
}

static void sgenu_draw_gen(uint32_t g, const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    uint16_t tc = T_TRK(ti);
    uint32_t i, active_n = 0u, acc_n = 0u, sld_n = 0u;
    uint32_t slen = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    const step_t *eff_s = (sgen_prev_valid[ti] && (ti == (song.sel % NTRK) || (sgen_prev_all && ti < NTRK)))
                          ? sgen_prev_steps[ti] : t->step;
    int is_prev = (eff_s != t->step);
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd_w = (gw >= 340), hd_y = (h >= 280);
    int32_t cw_full = gw - 20;
    int32_t hdr_h = hd_y ? 24 : 16, y_top = hdr_h + 8, lbl_h = hd_y ? 24 : 18;
    int32_t pr_w = hd_w ? 102 : 88, pr_x = gw - pr_w - 10;
    char b[32];
    (void)c;

    sgen_ensure_defaults();
    for (i = 0u; i < slen; i++) {
        if (eff_s[i].time == ST_NOTE && (eff_s[i].n || eff_s[i].hit)) {
            active_n++;
            if ((eff_s[i].flags & SF_ACCENT) || eff_s[i].acc) acc_n++;
            if (eff_s[i].flags & SF_SLIDE) sld_n++;
        }
    }

    uint32_t draw_mode = (g == GR_GEN3) ? sgenu_page3_mode(sgen.mode) : ((g == GR_GEN4) ? sgenu_page4_mode(sgen.mode) : sgen.mode);
    /* Header bar + clickable PRINT->STEP pill */
    cv_rrect(8, 4, gw - 16, hdr_h, 3, T_BG, T_SURF);
    str_cpy(b, g == GR_GEN4 ? "GEN4 " : (g == GR_GEN3 ? "GEN3 " : (g == GR_GEN2 ? "GEN2 " : "GEN ")), sizeof b);
    str_cpy(b + str_len(b), N_SGEN[draw_mode % SGEN_N], sizeof b - str_len(b));
    cv_text_on(12, 4 + CAP_IN(S, hdr_h), &AF_S, b, tc, T_BG);
    str_cpy(b, is_prev ? "PRV:" : "ACT:", sizeof b);
    fmt_int(b + 4, (int32_t)active_n);
    cv_text_r(pr_x - 6, 4 + CAP_IN(S, hdr_h), &AF_S, b, is_prev ? T_ACCENT : T_MID, T_BG);
    cv_rrect(pr_x, 5, pr_w, hdr_h - 2, 3, is_prev ? T_ACCENT : T_RAISE, T_BG);
    cv_text_in(pr_x, 5 + CAP_IN(S, hdr_h - 2), pr_w, &AF_S, "PRINT->STEP", is_prev ? T_INK : T_TEXT, is_prev ? T_ACCENT : T_RAISE);

    if (g == GR_GEN || g == GR_GEN3 || g == GR_GEN4) {
        if (draw_mode == SGEN_GRIDS) {
            /* 5x5 Topographic map (left) + 3-lane BD/SD/HH density bars (right) */
            int32_t mx = 10, my = y_top, ms = (hd_w && hd_y) ? 186 : (h >= 190 ? 104 : 76);
            uint32_t gx, gy;
            cv_rrect(mx, my, ms, ms, 4, T_BG, T_SURF);
            cv_frame(mx, my, ms, ms, T_RAISE);
            for (gy = 0u; gy < 5u; gy++) {
                for (gx = 0u; gx < 5u; gx++) {
                    uint32_t lvl = DG_NODE[DG_MAP[gx][gy]][0];
                    int32_t px = mx + 8 + (int32_t)gx * (ms - 16) / 4;
                    int32_t py = my + 8 + (int32_t)gy * (ms - 16) / 4;
                    uint16_t nc = ux_mix(T_DIM, T_THEME, (int32_t)lvl * 100 / 255);
                    sgenu_draw_disc(px, py, 2, nc, T_BG);
                }
            }
            int32_t cx = mx + 6 + ((int32_t)sgen.g_x * (ms - 12)) / 127;
            int32_t cy = my + 6 + ((int32_t)sgen.g_y * (ms - 12)) / 127;
            int32_t ch_r = 3 + ((int32_t)sgen.g_chaos * 10) / 127;
            cv_line(mx + 2, cy, mx + ms - 3, cy, T_RAISE);
            cv_line(cx, my + 2, cx, my + ms - 3, T_RAISE);
            cv_frame(clamp(cx - ch_r, mx + 2, mx + ms - 8), clamp(cy - ch_r, my + 2, my + ms - 8),
                     clamp(ch_r * 2, 4, 24), clamp(ch_r * 2, 4, 24), T_DIM);
            sgenu_draw_disc(cx, cy, 4, T_ACCENT, T_BG);
            cv_text_on(mx + 4, my + 3, &AF_S, "MAP", T_MID, T_BG);

            /* Right panel: live interpolated BD/SD/HH probability bars */
            int32_t rx = mx + ms + 6, rw = gw - 8 - rx;
            int32_t d_lbl_w = hd_w ? 34 : 26;
            static const char *const DNM[3] = {"BD", "SD", "HH"};
            cv_rrect(rx, my, rw, ms, 4, T_BG, T_SURF);
            cv_text_on(rx + 6, my + 4, &AF_S, "TOPOLOGY", T_TEXT, T_BG);
            for (i = 0u; i < 3u; i++) {
                uint32_t dval = grids_read_map(i, (song.playing ? t->seq_idx * 2u : 0u) & 31u,
                                               (uint32_t)sgen.g_x * 2u, (uint32_t)sgen.g_y * 2u);
                int32_t row_s = (ms - lbl_h - 6) / 3;
                int32_t ry = my + lbl_h + 2 + (int32_t)i * row_s;
                int32_t bh = hd_y ? 16 : 10, bar_max = rw - d_lbl_w - 8;
                int32_t bw = clamp((int32_t)dval * bar_max / 255, 2, bar_max);
                cv_text_on(rx + 6, ry + CAP_IN(S, bh), &AF_S, DNM[i], T_MID, T_BG);
                cv_rrect(rx + d_lbl_w, ry, bar_max, bh, 2, T_RAISE, T_BG);
                cv_rrect(rx + d_lbl_w, ry, bw, bh, 2, i == 0u ? tc : (i == 1u ? T_THEME : T_ACCENT), T_RAISE);
            }

            if (h >= 190) {
                int32_t sy = my + ms + 6, sh = h - sy - 6;
                cv_rrect(10, sy, cw_full, sh, 4, T_BG, T_SURF);
                cv_text_on(16, sy + 4, &AF_S, "16-STEP RHYTHM OUTPUT", T_MID, T_BG);
                sgenu_draw_step_strip(t, 14, sy + lbl_h, cw_full - 8, sh - lbl_h - 4, ui.bank * 16u, tc, T_BG);
            }
            return;
        }

        if (draw_mode == SGEN_MARBL) {
            int32_t card_h = hd_y ? 126 : (h >= 190 ? 74 : 56);
            uint32_t loop_n = (sgen.m_deja >= 64u) ? 8u : 16u;
            int32_t ring_step = (cw_full - 24) / 15;
            cv_rrect(10, y_top, cw_full, card_h, 4, T_BG, T_SURF);
            str_cpy(b, "DEJA LOCK: ", sizeof b);
            fmt_int(b + str_len(b), ((int32_t)sgen.m_deja * 100 + 63) / 127);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
            cv_text_on(16, y_top + 4, &AF_S, b, T_TEXT, T_BG);
            str_cpy(b, "RING:", sizeof b);
            fmt_int(b + 5, (int32_t)loop_n);
            cv_text_r(gw - 16, y_top + 4, &AF_S, b, T_ACCENT, T_BG);

            for (i = 0u; i < 16u; i++) {
                int in_ring = i < loop_n;
                int32_t cx = 22 + (int32_t)i * ring_step, cy = y_top + (hd_y ? 56 : 32);
                int cur = song.playing && ((t->seq_idx % loop_n) == i);
                sgenu_draw_disc(cx, cy, cur ? (hd_y ? 6 : 4) : (hd_y ? 4 : 3),
                                cur ? T_ACCENT : (in_ring ? tc : T_DIM), T_BG);
            }
            /* Bias & Steps meters */
            {
                int32_t my = y_top + (hd_y ? 90 : 44), bw_m = (cw_full - 110) / 2;
                int32_t x_b = hd_w ? 64 : 48, x_s = 10 + cw_full / 2, x_sb = x_s + (hd_w ? 48 : 34);
                int32_t sb_w = gw - 16 - x_sb;
                if (bw_m < 32) bw_m = 32;
                if (sb_w < 32) sb_w = 32;
                cv_text_on(16, my, &AF_S, "BIAS", T_MID, T_BG);
                cv_rrect(x_b, my + 2, bw_m, hd_y ? 10 : 7, 2, T_RAISE, T_BG);
                cv_rrect(x_b, my + 2, clamp((int32_t)sgen.m_bias * bw_m / 127, 2, bw_m), hd_y ? 10 : 7, 2, T_THEME, T_RAISE);
                cv_text_on(x_s, my, &AF_S, "STPS", T_MID, T_BG);
                cv_rrect(x_sb, my + 2, sb_w, hd_y ? 10 : 7, 2, T_RAISE, T_BG);
                cv_rrect(x_sb, my + 2, clamp((int32_t)sgen.m_steps * sb_w / 127, 2, sb_w), hd_y ? 10 : 7, 2, T_ACCENT, T_RAISE);
            }

            if (h >= 190) {
                int32_t sy = y_top + card_h + 6, sh = h - sy - 6;
                cv_rrect(10, sy, cw_full, sh, 4, T_BG, T_SURF);
                cv_text_on(16, sy + 4, &AF_S, "STOCHASTIC PITCH CONTOUR", T_MID, T_BG);
                sgenu_draw_step_strip(t, 14, sy + lbl_h, cw_full - 8, sh - lbl_h - 4, ui.bank * 16u, tc, T_BG);
            }
            return;
        }

        if (draw_mode == SGEN_TB3PO) {
            int32_t card_h = hd_y ? 76 : (h >= 190 ? 54 : 44);
            cv_rrect(10, y_top, cw_full, card_h, 4, T_BG, T_SURF);
            str_cpy(b, "DENS:", sizeof b); fmt_int(b + 5, sgen.t_dens);
            str_cpy(b + str_len(b), "%  ACC:", sizeof b - str_len(b)); fmt_int(b + str_len(b), sgen.t_acc);
            str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
            cv_text_on(16, y_top + 8, &AF_S, b, T_TEXT, T_BG);
            str_cpy(b, "OCT:", sizeof b); fmt_int(b + 4, sgen.t_oct);
            cv_text_r(gw - 16, y_top + 8, &AF_S, b, T_ACCENT, T_BG);

            str_cpy(b, "SLIDE:", sizeof b); fmt_int(b + 6, sgen.t_slide);
            str_cpy(b + str_len(b), "%  SD:", sizeof b - str_len(b)); fmt_int(b + str_len(b), sgen.t_seed);
            cv_text_on(16, y_top + (hd_y ? 42 : 26), &AF_S, b, T_MID, T_BG);
            str_cpy(b, "SLD:", sizeof b); fmt_int(b + 4, (int32_t)sld_n);
            cv_text_r(gw - 16, y_top + (hd_y ? 42 : 26), &AF_S, b, sld_n ? T_THEME : T_DIM, T_BG);

            int32_t sy = y_top + card_h + 6, sh = h - sy - 6;
            cv_rrect(10, sy, cw_full, sh, 4, T_BG, T_SURF);
            cv_text_on(16, sy + 4, &AF_S, "303 ACID LINE (ACC / SLIDE)", T_MID, T_BG);
            sgenu_draw_step_strip(t, 14, sy + lbl_h, cw_full - 8, sh - lbl_h - 4, ui.bank * 16u, tc, T_BG);
            return;
        }

        if (draw_mode == SGEN_HARM) {
            uint32_t prog = (uint32_t)(sgen.h_prog % 6u);
            uint32_t nch = HARM_PN[prog];
            int32_t bw = (cw_full - (int32_t)(nch - 1u) * 4) / (int32_t)nch;
            int32_t pill_h = hd_y ? 46 : 34;
            static const char *const ROM[7] = {"i", "ii", "III", "iv", "v", "bVI", "bVII"};
            for (i = 0u; i < nch; i++) {
                uint32_t deg = HARM_PROG[prog][i] % 7u;
                int32_t bx = 10 + (int32_t)i * (bw + 4);
                int cur = song.playing && ((t->seq_idx * nch / slen) == i);
                uint16_t bg = cur ? tc : T_BG;
                cv_rrect(bx, y_top, bw, pill_h, 3, bg, T_SURF);
                cv_text_in(bx, y_top + CAP_IN(S, pill_h), bw, &AF_S, ROM[deg], cur ? T_INK : T_TEXT, bg);
            }
            /* 4-track Bass/Chord/Lead/Counter summary */
            static const char *const RN[4] = {"T1 BAS", "T2 CHD", "T3 LED", "T4 CTR"};
            int32_t ly0 = y_top + pill_h + 8, r_pitch = hd_y ? 26 : 18, r_h = hd_y ? 22 : 15;
            int32_t bar_x = hd_w ? 92 : 72, bar_w = cw_full - (bar_x + 26);
            for (i = 0u; i < NTRK; i++) {
                int32_t ry = ly0 + (int32_t)i * r_pitch;
                uint32_t j, cnt = 0u;
                const step_t *ts_p = (sgen_prev_valid[i] && sgen_prev_all) ? sgen_prev_steps[i] : trk[i].step;
                if (ry + r_h > h - 38) break;
                for (j = 0u; j < 16u; j++)
                    if (ts_p[j].time == ST_NOTE) cnt++;
                cv_rrect(10, ry, cw_full, r_h, 3, T_BG, T_SURF);
                cv_text_on(16, ry + CAP_IN(S, r_h), &AF_S, RN[i], T_TRK(i), T_BG);
                cv_rrect(bar_x, ry + (r_h - 8) / 2, bar_w, 8, 2, T_RAISE, T_BG);
                cv_rrect(bar_x, ry + (r_h - 8) / 2, clamp((int32_t)cnt * bar_w / 16, 2, bar_w), 8, 2, T_TRK(i), T_RAISE);
                fmt_int(b, (int32_t)cnt);
                cv_text_r(gw - 16, ry + CAP_IN(S, r_h), &AF_S, b, T_TEXT, T_BG);
            }
            if (h >= 190) {
                int32_t sy = ly0 + (int32_t)NTRK * r_pitch + 6, sh = h - sy - 6;
                if (sh >= 28) {
                    cv_rrect(10, sy, cw_full, sh, 4, T_BG, T_SURF);
                    sgenu_draw_step_strip(t, 14, sy + 4, cw_full - 8, sh - 8, ui.bank * 16u, tc, T_BG);
                }
            }
            return;
        }

        if (draw_mode == SGEN_CA1D) {
            /* Wolfram 1D Cellular Automaton Space-Time Lattice (16 cols x 8 rows) */
            int32_t lat_h = hd_y ? 172 : (h >= 190 ? 84 : 60);
            int32_t cw = (cw_full - 12) / 16, x0 = 10 + (cw_full - cw * 16) / 2, rh = (lat_h - lbl_h - 4) / 8;
            uint32_t row_i, col_i;
            cv_rrect(10, y_top, cw_full, lat_h, 4, T_BG, T_SURF);
            str_cpy(b, "WOLFRAM ", sizeof b);
            str_cpy(b + 8, N_CA_RULE[sgen.ca_rule & 3u], sizeof b - 8);
            cv_text_on(16, y_top + 4, &AF_S, b, T_TEXT, T_BG);
            str_cpy(b, "D:", sizeof b); fmt_int(b + 2, sgen.ca_dens); str_cpy(b + str_len(b), "%", 2);
            cv_text_r(gw - 16, y_top + 4, &AF_S, b, T_ACCENT, T_BG);
            for (row_i = 0u; row_i < 8u; row_i++) {
                uint16_t rw = sgen_ca_hist[row_i];
                for (col_i = 0u; col_i < 16u; col_i++) {
                    int on = (rw >> col_i) & 1u;
                    int play_c = song.playing && ((t->seq_idx & 15u) == col_i);
                    int32_t px = x0 + (int32_t)col_i * cw;
                    int32_t py = y_top + lbl_h + (int32_t)row_i * rh;
                    cv_rect(px, py, cw - 1, rh - 1, on ? (play_c ? T_TEXT : tc) : T_RAISE);
                }
            }
            if (h >= 190) {
                int32_t sy = y_top + lat_h + 6, sh = h - sy - 6;
                cv_rrect(10, sy, cw_full, sh, 4, T_BG, T_SURF);
                cv_text_on(16, sy + 4, &AF_S, "1D CA QUANTIZED OUTPUT", T_MID, T_BG);
                sgenu_draw_step_strip(t, 14, sy + lbl_h, cw_full - 8, sh - lbl_h - 4, ui.bank * 16u, tc, T_BG);
            }
            return;
        }

        if (draw_mode == SGEN_EUCMKV) {
            /* Dual Polyrhythmic Euclidean + Markov Leap Arcs */
            int32_t card_h = hd_y ? 156 : (h >= 190 ? 84 : 60);
            int32_t sw_c = (cw_full - 12) / 16, x0 = 10 + (cw_full - sw_c * 16) / 2;
            cv_rrect(10, y_top, cw_full, card_h, 4, T_BG, T_SURF);
            str_cpy(b, "EUC ", sizeof b);
            fmt_int(b + 4, sgen.em_pulses);
            str_cpy(b + str_len(b), "/", sizeof b - str_len(b));
            fmt_int(b + str_len(b), sgen.em_steps);
            cv_text_on(16, y_top + 4, &AF_S, b, T_TEXT, T_BG);
            str_cpy(b, "LEAP:", sizeof b); fmt_int(b + 5, sgen.em_leap); str_cpy(b + str_len(b), "%", 2);
            cv_text_r(gw - 16, y_top + 4, &AF_S, b, T_ACCENT, T_BG);
            for (i = 0u; i < 16u; i++) {
                int32_t px = x0 + (int32_t)i * sw_c;
                int h1 = (sgen_em_pri >> i) & 1u;
                int h2 = (sgen_em_sec >> i) & 1u;
                int cur = song.playing && ((t->seq_idx & 15u) == i);
                int32_t y1 = y_top + lbl_h + 4, h1_r = hd_y ? 20 : 12;
                int32_t y2 = y1 + h1_r + 4, h2_r = hd_y ? 16 : 10;
                cv_rrect(px + 1, y1, sw_c - 3, h1_r, 2, cur ? T_TEXT : (h1 ? tc : T_RAISE), T_BG);
                cv_rrect(px + 1, y2, sw_c - 3, h2_r, 2, h2 ? T_ACCENT : T_DIM, T_BG);
                if (h1) {
                    int32_t max_dh = card_h - (y2 + h2_r - y_top) - 10;
                    int32_t dh = clamp((int32_t)sgen_em_deg[i] * max_dh / 13, 3, max_dh > 4 ? max_dh : 4);
                    cv_rrect(px + 3, y_top + card_h - 4 - dh, sw_c - 7 > 2 ? sw_c - 7 : 3, dh, 1, T_THEME, T_BG);
                }
            }
            if (h >= 190) {
                int32_t sy = y_top + card_h + 6, sh = h - sy - 6;
                cv_rrect(10, sy, cw_full, sh, 4, T_BG, T_SURF);
                cv_text_on(16, sy + 4, &AF_S, "EUCLID-MARKOV CONTOUR", T_MID, T_BG);
                sgenu_draw_step_strip(t, 14, sy + lbl_h, cw_full - 8, sh - lbl_h - 4, ui.bank * 16u, tc, T_BG);
            }
            return;
        }

        if (draw_mode == SGEN_CNTRPT) {
            int32_t card_h = hd_y ? 156 : (h >= 190 ? 84 : 60);
            int32_t sw_c = (cw_full - 16) / 15;
            cv_rrect(10, y_top, cw_full, card_h, 4, T_BG, T_SURF);
            str_cpy(b, "CNTRPT: ", sizeof b);
            str_cpy(b + 8, N_CP_MOT[sgen.cp_motion & 3u], sizeof b - 8);
            cv_text_on(16, y_top + 4, &AF_S, b, T_TEXT, T_BG);
            if (!sgen.cp_ref) str_cpy(b, "MOTIF", 7);
            else { str_cpy(b, "REF:T", 6); fmt_int(b + 5, sgen.cp_ref); }
            cv_text_r(gw - 16, y_top + 4, &AF_S, b, T_ACCENT, T_BG);
            for (i = 0u; i < 16u; i++) {
                int32_t px = 18 + (int32_t)i * sw_c;
                if (sgen_cp_v1[i]) {
                    int32_t y1 = y_top + card_h - 8 - clamp(((int32_t)sgen_cp_v1[i] - 36) * (card_h - lbl_h - 10) / 48, 0, card_h - lbl_h - 10);
                    sgenu_draw_disc(px, y1, hd_y ? 3 : 2, T_THEME, T_BG);
                }
                if (sgen_cp_v2[i]) {
                    int32_t y2 = y_top + card_h - 8 - clamp(((int32_t)sgen_cp_v2[i] - 36) * (card_h - lbl_h - 10) / 48, 0, card_h - lbl_h - 10);
                    sgenu_draw_disc(px, y2, hd_y ? 4 : 3, tc, T_BG);
                }
            }
            if (h >= 190) {
                int32_t sy = y_top + card_h + 6, sh = h - sy - 6;
                cv_rrect(10, sy, cw_full, sh, 4, T_BG, T_SURF);
                cv_text_on(16, sy + 4, &AF_S, "2-VOICE COUNTERPOINT", T_MID, T_BG);
                sgenu_draw_step_strip(t, 14, sy + lbl_h, cw_full - 8, sh - lbl_h - 4, ui.bank * 16u, tc, T_BG);
            }
            return;
        }

        /* Visualizers for Lote 3 (TONNETZ..VOICELDR) & Lote 4 (LIFE2D..GENETIC) */
        {
            int32_t card_h = hd_y ? (draw_mode == SGEN_LIFE2D ? 210 : 156) : (h >= 190 ? (draw_mode == SGEN_LIFE2D ? 116 : 86) : 62);
            int32_t sw_16 = (cw_full - 12) / 16, x0_16 = 10 + (cw_full - sw_16 * 16) / 2;
            cv_rrect(10, y_top, cw_full, card_h, 4, T_BG, T_SURF);
            if (draw_mode == SGEN_TONNETZ) {
                static const char *const NTN[12] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
                int32_t step_x = (cw_full - 24) / 7, y_hi = y_top + lbl_h + 12, y_lo = y_top + card_h - 24;
                cv_text_on(16, y_top + 4, &AF_S, "TONNETZ P/L/R LATTICE", T_TEXT, T_BG);
                cv_text_r(gw - 16, y_top + 4, &AF_S, NTN[sgen_th.tn_root % 12u], T_ACCENT, T_BG);
                for (i = 0u; i < 8u; i++) {
                    int32_t bx = 22 + (int32_t)i * step_x;
                    int32_t by = (i & 1u) ? y_lo : y_hi;
                    sgenu_draw_disc(bx, by, (sgen_tn_ops[i] == SGEN_TN_OP_INIT) ? (hd_y ? 7 : 5) : (hd_y ? 5 : 4),
                                    i == 0u ? T_ACCENT : tc, T_BG);
                    if (i < 7u) cv_line(bx, by, bx + step_x, ((i + 1u) & 1u) ? y_lo : y_hi, T_THEME);
                }
            } else if (draw_mode == SGEN_LSYS) {
                cv_text_on(16, y_top + 4, &AF_S, "L-SYSTEM TURTLE GRAMMAR", T_TEXT, T_BG);
                for (i = 0u; i < 16u; i++) {
                    int32_t max_b = card_h - lbl_h - 10;
                    int32_t bh = 8 + ((sgen_ls_syms[i] * 9) % (max_b > 12 ? max_b : 12));
                    cv_rrect(x0_16 + (int32_t)i * sw_16 + 1, y_top + card_h - 6 - bh, sw_16 - 3, bh, 1, sgen_ls_syms[i] ? tc : T_DIM, T_BG);
                }
            } else if (draw_mode == SGEN_TINTIN) {
                int32_t span = card_h - lbl_h - 10;
                cv_text_on(16, y_top + 4, &AF_S, "TINTINNABULI M+T VOICES", T_TEXT, T_BG);
                for (i = 0u; i < 16u; i++) {
                    int32_t px = x0_16 + (int32_t)i * sw_16 + sw_16 / 2;
                    int32_t ym = y_top + card_h - 8 - clamp((int32_t)(sgen_tt_m[i] % 36u) * span / 36, 0, span);
                    int32_t yt = y_top + card_h - 8 - clamp((int32_t)(sgen_tt_t[i] % 36u) * span / 36, 0, span);
                    sgenu_draw_disc(px, ym, hd_y ? 3 : 2, T_THEME, T_BG);
                    sgenu_draw_disc(px, yt, hd_y ? 4 : 3, tc, T_BG);
                }
            } else if (draw_mode == SGEN_SIEVES) {
                cv_text_on(16, y_top + 4, &AF_S, "XENAKIS RESIDUAL SIEVE", T_TEXT, T_BG);
                for (i = 0u; i < 16u; i++) {
                    cv_rrect(x0_16 + (int32_t)i * sw_16 + 1, y_top + lbl_h + 4, sw_16 - 3, card_h - lbl_h - 10, 2,
                             sgen_sv_mask[i] ? tc : T_RAISE, T_BG);
                }
            } else if (draw_mode == SGEN_MESSIAEN) {
                int32_t sw_12 = (cw_full - 12) / 12, x0_12 = 10 + (cw_full - sw_12 * 12) / 2;
                int32_t r1_h = hd_y ? 44 : 18, r2_y = y_top + lbl_h + r1_h + (hd_y ? 14 : 8);
                int32_t r2_h = card_h - (r2_y - y_top) - 8;
                cv_text_on(16, y_top + 4, &AF_S, N_MS_MODE[sgen_ma.ms_mode % 7u], T_TEXT, T_BG);
                for (i = 0u; i < 12u; i++) {
                    int on = (SGEN_MESSIAEN_MASK[sgen_ma.ms_mode % 7u] >> ((i + 12u - (sgen_ma.ms_transp % 12u)) % 12u)) & 1u;
                    cv_rrect(x0_12 + (int32_t)i * sw_12 + 1, y_top + lbl_h + 4, sw_12 - 3, r1_h, 2, on ? tc : T_RAISE, T_BG);
                }
                for (i = 0u; i < 16u; i++) {
                    cv_rrect(x0_16 + (int32_t)i * sw_16 + 1, r2_y, sw_16 - 3, r2_h > 6 ? r2_h : 6, 1,
                             sgen_ms_palin_mask[i] ? T_ACCENT : T_DIM, T_BG);
                }
            } else if (draw_mode == SGEN_VOICELDR) {
                int32_t sw_8 = (cw_full - 24) / 8, span = card_h - lbl_h - 10;
                cv_text_on(16, y_top + 4, &AF_S, "SATB 4-VOICE LEADER", T_TEXT, T_BG);
                for (i = 0u; i < 8u && i < sgen_vl_chord_count; i++) {
                    uint32_t v;
                    for (v = 0u; v < 4u; v++) {
                        int32_t vy = y_top + card_h - 8 - clamp(((int32_t)sgen_vl_chords[i][v] - 36) * span / 48, 0, span);
                        sgenu_draw_disc(22 + (int32_t)i * sw_8 + sw_8 / 2, vy, hd_y ? 4 : 3, v == 3u ? T_ACCENT : tc, T_BG);
                    }
                }
            } else if (draw_mode == SGEN_LIFE2D) {
                int32_t ch = (card_h - lbl_h - 4) / 16;
                uint32_t gy, gx;
                if (ch < 2) ch = 2;
                cv_text_on(16, y_top + 4, &AF_S, "LIFE 2D (TAP CELLS)", T_TEXT, T_BG);
                cv_text_r(gw - 16, y_top + 4, &AF_S, N_L2_RULE[sgen_sp.l2_rule % SGEN_L2_RULE_N], T_ACCENT, T_BG);
                for (gy = 0u; gy < 16u; gy++) {
                    for (gx = 0u; gx < 16u; gx++) {
                        int on = (sgen_l2d_grid[gy] >> gx) & 1u;
                        cv_rect(x0_16 + (int32_t)gx * sw_16 + 1, y_top + lbl_h + (int32_t)gy * ch, sw_16 - 2, ch > 2 ? ch - 1 : 2,
                                on ? ((song.playing && ((t->seq_idx & 15u) == gx)) ? T_TEXT : tc) : T_RAISE);
                    }
                }
            } else if (draw_mode == SGEN_PENDULUM) {
                int32_t sw_8 = (cw_full - 24) / 8, y_piv = y_top + lbl_h + 6, y_mid = y_top + lbl_h + (card_h - lbl_h) / 2;
                cv_text_on(16, y_top + 4, &AF_S, "COUPLED PENDULUM WAVE", T_TEXT, T_BG);
                for (i = 0u; i < sgen_sp.pd_count && i < 8u; i++) {
                    int32_t bx = 22 + (int32_t)i * sw_8 + sw_8 / 2;
                    int32_t y_p = y_mid + ((int32_t)sgen_pd_angles[i] * ((card_h - lbl_h) / 3)) / 100;
                    cv_line(bx, y_piv, bx, y_p, T_MID);
                    sgenu_draw_disc(bx, y_p, hd_y ? 6 : 4, tc, T_BG);
                }
            } else if (draw_mode == SGEN_BOIDS) {
                int32_t bw_p = cw_full - 16, bh_p = card_h - lbl_h - 10;
                cv_text_on(16, y_top + 4, &AF_S, "BOIDS 3D FLOCK + XYZ", T_TEXT, T_BG);
                sgenu_draw_disc(18 + (int32_t)sgen_sp.bd_attr_x * bw_p / 127,
                                y_top + lbl_h + 2 + (int32_t)sgen_sp.bd_attr_y * bh_p / 127, hd_y ? 6 : 4, T_ACCENT, T_BG);
                for (i = 0u; i < 8u; i++) {
                    int32_t bx = 18 + (int32_t)sgen_bd_xy[i][0] * bw_p / 127;
                    int32_t by = y_top + lbl_h + 2 + (int32_t)sgen_bd_xy[i][1] * bh_p / 127;
                    sgenu_draw_disc(bx, by, hd_y ? 4 : 3, tc, T_BG);
                }
            } else if (draw_mode == SGEN_RUNGLER) {
                int32_t span = card_h - lbl_h - 10;
                cv_text_on(16, y_top + 4, &AF_S, "BENJOLIN RUNGLER SR-DAC", T_TEXT, T_BG);
                for (i = 0u; i < 16u; i++) {
                    int32_t dh = 6 + ((int32_t)sgen_rg_dac[i] * span) / 7;
                    cv_rrect(x0_16 + (int32_t)i * sw_16 + 1, y_top + card_h - 6 - dh, sw_16 - 3, dh, 1,
                             sgen_rg_dac[i] >= 5u ? T_ACCENT : tc, T_BG);
                }
            } else {
                int32_t sw_p = (cw_full - 24) / SGEN_GN_POP, span = card_h - lbl_h - 10;
                str_cpy(b, "GENETIC GEN:", sizeof b); fmt_int(b + 12, sgen_ch.gn_gen);
                cv_text_on(16, y_top + 4, &AF_S, b, T_TEXT, T_BG);
                for (i = 0u; i < SGEN_GN_POP; i++) {
                    int32_t fh = clamp((int32_t)sgen_gn_fitness[i] * span / 120, 4, span);
                    cv_rrect(22 + (int32_t)i * sw_p + 2, y_top + card_h - 6 - fh, sw_p - 6, fh, 2, i == 0u ? T_ACCENT : tc, T_BG);
                }
            }

            if (h >= 190) {
                int32_t sy = y_top + card_h + 6, sh = h - sy - 6;
                if (sh >= 34) {
                    cv_rrect(10, sy, cw_full, sh, 4, T_BG, T_SURF);
                    cv_text_on(16, sy + 4, &AF_S, N_SGEN[draw_mode % SGEN_N], T_MID, T_BG);
                    sgenu_draw_step_strip(t, 14, sy + lbl_h, cw_full - 8, sh - lbl_h - 4, ui.bank * 16u, tc, T_BG);
                }
            }
            return;
        }
    }

    /* GR_GEN2: 2-bank 32-step overview + stats */
    {
        int32_t ban_h = hd_y ? 28 : 22, y1 = y_top + ban_h + 6, foot_h = hd_y ? 26 : 18;
        int32_t sh = (h - y1 - foot_h - 8) / 2;
        if (sh < 36) sh = 36;
        cv_rrect(10, y_top, cw_full, ban_h, 3, T_BG, T_SURF);
        str_cpy(b, "ACC:", sizeof b); fmt_int(b + 4, (int32_t)acc_n);
        str_cpy(b + str_len(b), "  SLD:", sizeof b - str_len(b)); fmt_int(b + str_len(b), (int32_t)sld_n);
        cv_text_on(16, y_top + CAP_IN(S, ban_h), &AF_S, b, T_TEXT, T_BG);
        cv_text_r(gw - 16, y_top + CAP_IN(S, ban_h), &AF_S, is_prev ? "PREVIEW LIVE" : "STEP SYNCED",
                  is_prev ? T_ACCENT : T_MID, T_BG);

        cv_rrect(10, y1, cw_full, sh, 4, T_BG, T_SURF);
        cv_text_on(16, y1 + 4, &AF_S, "BAR 1 (ST 01-16)", T_MID, T_BG);
        sgenu_draw_step_strip(t, 14, y1 + lbl_h, cw_full - 8, sh - lbl_h - 2, 0u, tc, T_BG);

        if (y1 + sh + 4 + sh <= h - foot_h) {
            int32_t y2 = y1 + sh + 4;
            cv_rrect(10, y2, cw_full, sh, 4, T_BG, T_SURF);
            cv_text_on(16, y2 + 4, &AF_S, "BAR 2 (ST 17-32)", T_MID, T_BG);
            sgenu_draw_step_strip(t, 14, y2 + lbl_h, cw_full - 8, sh - lbl_h - 2, 16u, tc, T_BG);
        }
        cv_text_on(12, h - (hd_y ? 24 : 16), &AF_S, is_prev ? "TAP PRINT->STEP TO COMMIT" : "TURN KNOBS TO PREVIEW PATTERN",
                   is_prev ? T_ACCENT : T_MID, T_SURF);
    }
}

static void sgenu_draw_cap(const track_t *t, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK, i;
    uint16_t tc = T_TRK(ti);
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd_w = (gw >= 340), hd_y = (h >= 280);
    int32_t cw_full = gw - 20, hdr_h = hd_y ? 24 : 16, y_top = hdr_h + 8;
    int32_t card_h = hd_y ? 56 : 38;
    char b[32];

    cap_ensure_defaults();
    cv_rrect(8, 4, gw - 16, hdr_h, 3, T_BG, T_SURF);
    cv_text_on(14, 4 + CAP_IN(S, hdr_h), &AF_S, "RETRO CAPTURE", tc, T_BG);
    cv_text_r(gw - 14, 4 + CAP_IN(S, hdr_h), &AF_S, N_CAP_ST[cap.state[ti] % 3u],
              cap.state[ti] == 1u ? T_ACCENT : (cap.state[ti] == 2u ? T_THEME : T_DIM), T_BG);

    /* Top telemetry card: LEN, QUANT, RING fill */
    cv_rrect(10, y_top, cw_full, card_h, 4, T_BG, T_SURF);
    str_cpy(b, "LEN:", sizeof b);
    fmt_int(b + 4, CAP_BARS[cap.len_idx[ti] % 6u]);
    str_cpy(b + str_len(b), "b  Q:", sizeof b - str_len(b));
    str_cpy(b + str_len(b), N_CAP_Q[cap.quant[ti] % 6u], sizeof b - str_len(b));
    cv_text_on(16, y_top + 4, &AF_S, b, T_TEXT, T_BG);
    str_cpy(b, "EV:", sizeof b);
    fmt_int(b + 3, (int32_t)cap.ln[ti]);
    cv_text_r(gw - 16, y_top + 4, &AF_S, b, cap.ln[ti] ? T_ACCENT : T_DIM, T_BG);

    {
        int32_t ry = y_top + (hd_y ? 30 : 20);
        int32_t rx = hd_w ? 64 : 50, rw = cw_full - (hd_w ? 124 : 92);
        cv_text_on(16, ry, &AF_S, "RING", T_MID, T_BG);
        cv_rrect(rx, ry + (hd_y ? 4 : 2), rw, hd_y ? 10 : 8, 2, T_RAISE, T_BG);
        cv_rrect(rx, ry + (hd_y ? 4 : 2), clamp((int32_t)cap.rn[ti] * rw / (int32_t)CAP_N, 2, rw),
                 hd_y ? 10 : 8, 2, tc, T_RAISE);
        fmt_int(b, (int32_t)cap.rn[ti]);
        str_cpy(b + str_len(b), "/128", sizeof b - str_len(b));
        cv_text_r(gw - 16, ry, &AF_S, b, T_MID, T_BG);
    }

    /* Loop Timeline / Piano Roll */
    {
        int32_t ty = y_top + card_h + 6;
        int32_t bot_h = hd_y ? 58 : 46;
        int32_t th = (h >= 190) ? (h - ty - bot_h - 6) : (h - ty - 8);
        uint32_t len_u = cap.len_u[ti] ? cap.len_u[ti] : ((uint32_t)CAP_BARS[cap.len_idx[ti] % 6u] * CAP_BAR_U);
        const cap_ev_t *evs = (cap.quant[ti] && cap.ln[ti]) ? cap.qloop[ti] : cap.loop[ti];
        uint32_t n_ev = cap.ln[ti];
        cv_rrect(10, ty, cw_full, th, 4, T_BG, T_SURF);
        for (i = 1u; i < 4u; i++) {
            int32_t gx = 10 + (int32_t)i * (cw_full / 4);
            cv_line(gx, ty + 2, gx, ty + th - 3, T_RAISE);
        }
        if (n_ev > 0u) {
            for (i = 0u; i < n_ev && i < CAP_N; i++) {
                if (evs[i].vel == 0u) continue;
                int32_t ex = 14 + (int32_t)(((uint64_t)(evs[i].t % len_u) * (uint32_t)(cw_full - 10)) / len_u);
                int32_t ey = ty + th - 6 - clamp(((int32_t)evs[i].note - 24) * (th - 14) / 72, 0, th - 14);
                cv_rrect(ex, ey, hd_y ? 8 : 6, hd_y ? 6 : 4, 1, evs[i].vel > 105u ? T_ACCENT : tc, T_BG);
            }
        } else {
            cv_text_in(10, ty + th / 2 - (hd_y ? 10 : 6), cw_full, &AF_S, "PLAY NOTES THEN TURN K3 REC", T_DIM, T_BG);
        }
        if (cap.state[ti] == 1u && len_u > 0u) {
            uint32_t ph = (cap.clock_u - cap.origin_u[ti]) % len_u;
            int32_t px = 14 + (int32_t)(((uint64_t)ph * (uint32_t)(cw_full - 10)) / len_u);
            cv_line(px, ty + 2, px, ty + th - 3, T_TEXT);
        }
    }

    /* Bottom 4/8-track Capture + TX Routing Strip */
    if (h >= 190) {
        int32_t hd_w = (gw >= 340);
        int32_t nshow = (NTRK > 4u && !hd_w) ? 4 : (int32_t)NTRK;
        int32_t ch_b = hd_y ? 52 : 40, by = h - (ch_b + 6);
        int32_t gap = hd_w ? 3 : 4;
        int32_t bw = (cw_full - (nshow - 1) * gap) / nshow;
        int32_t k;
        for (k = 0; k < nshow; k++) {
            uint32_t trk_i = (NTRK > 4u && !hd_w) ? ui_bank_trk((uint32_t)k) : (uint32_t)k;
            int32_t bx = 10 + k * (bw + gap);
            uint16_t bg = (trk_i == ti) ? T_RAISE : T_BG;
            uint8_t tx = ul_opq[trk_i].tx_ch ? ul_opq[trk_i].tx_ch : (uint8_t)(mch_get(trk_i) + 1u);
            cv_rrect(bx, by, bw, ch_b, 3, bg, T_SURF);
            b[0] = 'T'; b[1] = (char)('1' + trk_i); b[2] = ':';
            b[3] = cap.state[trk_i] == 1u ? 'P' : (cap.state[trk_i] == 2u ? 'H' : '-');
            b[4] = 0;
            cv_text_in(bx, by + (hd_y ? 6 : 4), bw, &AF_S, b, T_TRK(trk_i), bg);
            str_cpy(b, "TX", sizeof b);
            fmt_int(b + 2, tx);
            cv_text_in(bx, by + (hd_y ? 28 : 20), bw, &AF_S, b, cap.ln[trk_i] ? T_TEXT : T_DIM, bg);
        }
    }
}

static void sgenu_draw_opq(const track_t *t, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK, i;
    uint16_t tc = T_TRK(ti);
    const ul_opq_trk_t *oq = &ul_opq[ti];
    int32_t gw = (int32_t)(cv_w ? cv_w : 240u);
    int32_t hd_w = (gw >= 340), hd_y = (h >= 280);
    int32_t nshow = (NTRK > 4u && !hd_w) ? 4 : (int32_t)NTRK;
    int32_t gap = hd_w ? 3 : 4;
    int32_t cw_full = gw - 20, hdr_h = hd_y ? 24 : 16, y_top = hdr_h + 8;
    int32_t tx_h = hd_y ? 50 : 34, bw = (cw_full - (nshow - 1) * gap) / nshow;
    char b[32];

    ul_mpe_ensure_defaults();
    cv_rrect(8, 4, gw - 16, hdr_h, 3, T_BG, T_SURF);
    cv_text_on(14, 4 + CAP_IN(S, hdr_h), &AF_S, "OPQ CHANCE + TX", tc, T_BG);
    cv_text_r(gw - 14, 4 + CAP_IN(S, hdr_h), &AF_S, song.g[G_ROUTE] == ROUTE_MPE ? "MPE ON" : "TX ROUTE",
              song.g[G_ROUTE] == ROUTE_MPE ? T_ACCENT : T_MID, T_BG);

    /* 4/8-Track TX Channel Matrix */
    for (int32_t k = 0; k < nshow; k++) {
        uint32_t trk_i = (NTRK > 4u && !hd_w) ? ui_bank_trk((uint32_t)k) : (uint32_t)k;
        int32_t bx = 10 + k * (bw + gap);
        uint16_t bg = (trk_i == ti) ? T_RAISE : T_BG;
        cv_rrect(bx, y_top, bw, tx_h, 3, bg, T_SURF);
        b[0] = 'T'; b[1] = (char)('1' + trk_i); b[2] = 0;
        cv_text_in(bx, y_top + (hd_y ? 5 : 3), bw, &AF_S, b, T_TRK(trk_i), bg);
        if (!ul_opq[trk_i].tx_ch) str_cpy(b, "AUTO", 5);
        else { b[0] = 'C'; b[1] = 'H'; fmt_int(b + 2, ul_opq[trk_i].tx_ch); }
        cv_text_in(bx, y_top + (hd_y ? 27 : 18), bw, &AF_S, b, ul_opq[trk_i].tx_ch ? T_TEXT : T_MID, bg);
    }

    /* CV Pitch Scatter Histogram */
    {
        int32_t hy = y_top + tx_h + 6;
        int32_t sy_h = hd_y ? 64 : 44;
        int32_t hh = (h >= 190) ? (h - hy - sy_h - 12) : (h - hy - 8);
        int32_t rng = (int32_t)clamp(oq->cv_range, 0, 12);
        int32_t cx_m = 10 + cw_full / 2, col_s = (cw_full - 24) / 25, lbl_h = hd_y ? 24 : 18;
        if (col_s < 8) col_s = 8;
        cv_rrect(10, hy, cw_full, hh, 4, T_BG, T_SURF);
        str_cpy(b, "CV PROB:", sizeof b); fmt_int(b + 8, oq->cv_prob);
        str_cpy(b + str_len(b), "%  RNG:+/-", sizeof b - str_len(b)); fmt_int(b + str_len(b), rng);
        cv_text_on(16, hy + 4, &AF_S, b, T_TEXT, T_BG);
        cv_line(cx_m, hy + lbl_h, cx_m, hy + hh - 6, T_RAISE);
        for (i = 0u; i < 25u; i++) {
            int32_t st = (int32_t)i - 12;
            int32_t dist = st < 0 ? -st : st;
            int32_t bx = cx_m + st * col_s;
            int32_t bh = 3;
            int32_t span = hh - lbl_h - 8;
            if (dist == 0) {
                bh = clamp((100 - (int32_t)oq->cv_prob / 2) * span / 100, 4, span);
            } else if (dist <= rng && oq->cv_prob > 0u) {
                int32_t w = ((int32_t)oq->cv_prob * (rng + 1 - dist)) / (rng + 1);
                bh = clamp(w * span / 100, 3, span);
            }
            cv_rrect(bx - (col_s > 10 ? 4 : 2), hy + hh - 6 - bh, col_s > 10 ? 9 : 5, bh, 1,
                     dist == 0 ? T_ACCENT : (dist <= rng && oq->cv_prob ? tc : T_DIM), T_BG);
        }
    }

    /* Bottom 16-Step Probability & Condition Gate Map */
    if (h >= 190) {
        int32_t sh_m = hd_y ? 64 : 44, sy = h - (sh_m + 6);
        int32_t sw_16 = (cw_full - 12) / 16, x0_16 = 10 + (cw_full - sw_16 * 16) / 2;
        int32_t max_bh = sh_m - (hd_y ? 28 : 22);
        cv_rrect(10, sy, cw_full, sh_m, 4, T_BG, T_SURF);
        cv_text_on(16, sy + 4, &AF_S, "STEP CHANCE / COND MAP", T_MID, T_BG);
        for (i = 0u; i < 16u; i++) {
            uint32_t si = (ui.bank * 16u + i) % NSTEP;
            const step_t *st = &t->step[si];
            uint32_t ch = step_chance(st);
            uint32_t cd = step_cond(st);
            int32_t bh = clamp((int32_t)ch * max_bh / 100, 2, max_bh);
            int32_t bx = x0_16 + (int32_t)i * sw_16 + 1;
            cv_rrect(bx, sy + sh_m - 5 - bh, sw_16 - 3, bh, 1,
                     cd ? T_THEME : (ch < 100u ? T_ACCENT : (st->time == ST_NOTE ? tc : T_DIM)), T_BG);
        }
    }
}

static int sgenu_touch_left_480(uint32_t g, int32_t rx, int32_t ry, int32_t h)
{
    uint32_t draw_mode = (g == GR_GEN3) ? sgenu_page3_mode(sgen.mode) : ((g == GR_GEN4) ? sgenu_page4_mode(sgen.mode) : sgen.mode);
    int32_t gw = (int32_t)(ul_view_wide() ? ul_half_w() : (ul_lay.graph_w ? ul_lay.graph_w : 240u));
    int32_t hd_w = (gw >= 340), hd_y = (h >= 280);
    int32_t cw_full = gw - 20, hdr_h = hd_y ? 24 : 16, y_top = hdr_h + 8, lbl_h = hd_y ? 24 : 18;
    if ((g == GR_GEN || g == GR_GEN3 || g == GR_GEN4) && draw_mode == SGEN_GRIDS) {
        int32_t mx = 10, my = y_top, ms = (hd_w && hd_y) ? 186 : (h >= 190 ? 104 : 76);
        if (rx >= mx && rx < mx + ms && ry >= my && ry < my + ms) {
            sgen.g_x = (uint8_t)clamp(((rx - mx) * 127) / (ms > 1 ? ms : 1), 0, 127);
            sgen.g_y = (uint8_t)clamp(((ry - my) * 127) / (ms > 1 ? ms : 1), 0, 127);
            sgenu_build_preview(TSEL);
            ui.force = 1;
            return 1;
        }
    }
    if ((g == GR_GEN || g == GR_GEN3 || g == GR_GEN4) && draw_mode == SGEN_LIFE2D) {
        int32_t card_h = hd_y ? 210 : (h >= 190 ? 116 : 62);
        int32_t sw_16 = (cw_full - 12) / 16, x0_16 = 10 + (cw_full - sw_16 * 16) / 2;
        int32_t ch = (card_h - lbl_h - 4) / 16;
        if (ch < 2) ch = 2;
        if (rx >= x0_16 && rx < x0_16 + 16 * sw_16 && ry >= y_top + lbl_h && ry < y_top + lbl_h + 16 * ch) {
            uint32_t gx = (uint32_t)((rx - x0_16) / sw_16);
            uint32_t gy = (uint32_t)((ry - (y_top + lbl_h)) / ch);
            sgen.mode = SGEN_LIFE2D;
            sgen_life2d_toggle_cell(gx, gy);
            sgenu_build_preview(TSEL);
            ui.force = 1;
            return 1;
        }
    }
    return 0;
}

static int sgenu_draw_left_480(uint32_t g, const track_t *t, uint16_t c, int32_t h)
{
    if (g == GR_GEN || g == GR_GEN2 || g == GR_GEN3 || g == GR_GEN4) {
        sgenu_draw_gen(g, t, c, h);
        return 1;
    }
    if (g == GR_CAP) {
        sgenu_draw_cap(t, h);
        return 1;
    }
    if (g == GR_OPQ) {
        sgenu_draw_opq(t, h);
        return 1;
    }
    return 0;
}

#endif /* UNLEASHED_UI_GEN_H */
