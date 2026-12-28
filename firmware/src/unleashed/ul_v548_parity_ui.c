/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.48 Native 800x600 Core LCD Parity Pages (14 engines):
 *   GR_WSEQ_USR   (#17 WSEQ user sequences + sync_div)
 *   GR_SLICE_PRO  (#13 SLICE per-slice pitch/gain/rev/choke/timelock/lazy chop)
 *   GR_SEEDS_PRO  (#57 SEEDS waypoints, auto-traj, seed env & spread)
 *   GR_VEC_ENV    (#22 VECTOR editable 4-stage XY env)
 *   GR_B3_BARS    (#7  TONEWHEEL 9 drawbars + C/V + Leslie mic)
 *   GR_SUBH_DIV   (#75 SUBHARM 4 independent dividers 1..16 + levels)
 *   GR_SURGE_SCN  (#53 SURGE Dual-Scene A/B)
 *   GR_VOX_SATB   (#52 VOX PRO SATB / Registers / Artic / Humanize)
 *   GR_MODX_PB    (#88 MODULAR-X 16-cord Patchbay)
 *   GR_FAUNA_EXT  (#62 FAUNA+ remaining 6 Bio-Lab params)
 *   GR_VTL_WARPB  (#61 VITALIS Dual-Warp B & chain order)
 *   GR_MRD_TRAJ   (#96 MORPHO-RD Impact & A<->B trajectory)
 *   GR_J106_PRO   (#26 J-106 Chorus, VCA mode, VCF polarity, LFO delay)
 *   GR_GTR_ARTIC  (#51/#37/#95 String/Guitar articulations)
 */
#ifndef UNLEASHED_UL_V548_PARITY_UI_C
#define UNLEASHED_UL_V548_PARITY_UI_C

static uint8_t ul_v548_wseq_u[NTRK];
static uint8_t ul_v548_wseq_st[NTRK];
static uint8_t ul_v548_slc_idx[NTRK];
static uint8_t ul_v548_seeds_wp[NTRK];
static uint8_t ul_v548_vec_st[NTRK];
static uint8_t ul_v548_b3_bar[NTRK];
static uint8_t ul_v548_subh_k[NTRK];
static uint8_t ul_v548_modx_slot[NTRK];
static uint8_t ul_v549_flav_pc[NTRK];

static inline int ul_v548_ui_page(uint32_t g)
{
    return g >= GR_WSEQ_USR && g <= GR_FLAV_LOCK;
}

static uint32_t ul_v548_ui_sig(uint32_t g)
{
    uint32_t ti = song.sel % NTRK;
    uint32_t h = (g * 2246822519u) ^ (ti * 131u);
    switch (g) {
    case GR_WSEQ_USR:
        h ^= ((uint32_t)ul_v548_wseq_u[ti] << 12) ^ ((uint32_t)ul_v548_wseq_st[ti] << 4);
#ifdef WSEQ_USR_NSEQ
        h ^= wseq_trk_cfg[ti].sync_div ^ ((uint32_t)wseq_usr_seq[ul_v548_wseq_u[ti] & 3u].n << 16);
#endif
        break;
    case GR_SLICE_PRO:
        h ^= ul_v548_slc_idx[ti];
#if FELUCCA_SLICE
        h ^= ((uint32_t)slc_timelock[ti] << 8) ^ ((uint32_t)slc_lazy_armed[ti] << 9) ^
             ((uint32_t)(uint8_t)slc_scfg[ti][ul_v548_slc_idx[ti] & 31u].pitch_st << 16) ^
             ((uint32_t)slc_scfg[ti][ul_v548_slc_idx[ti] & 31u].gain << 24);
#endif
        break;
    case GR_SEEDS_PRO:
        h ^= ul_v548_seeds_wp[ti];
#ifdef UNLEASHED_ENG_SEEDS_C
        h ^= ((uint32_t)seeds_trk_cfg[ti].wp_auto_traj << 8) ^
             ((uint32_t)seeds_trk_cfg[ti].seed_env_mode << 12) ^
             ((uint32_t)seeds_trk_cfg[ti].stereo_spread << 16);
#endif
        break;
    case GR_VEC_ENV:
        h ^= ul_v548_vec_st[ti] ^ (ui.frame >> 2);
#ifdef VEC_NW
        h ^= ((uint32_t)vec_trk_cfg[ti].env4_en << 8) ^ ((uint32_t)vec_trk_cfg[ti].env4_loop << 10) ^
             ((uint32_t)(uint8_t)vec_trk_cfg[ti].env4_x[ul_v548_vec_st[ti] & 3u] << 16);
#endif
        break;
    case GR_B3_BARS:
        h ^= ul_v548_b3_bar[ti];
#ifdef UNLEASHED_UL_WHEEL_B3_C
        h ^= ((uint32_t)wheel_b3_custom[ti].custom_en << 8) ^
             ((uint32_t)wheel_b3_custom[ti].cv_override << 10) ^
             ((uint32_t)wheel_b3_custom[ti].leslie_mic << 14);
        for (uint32_t k = 0u; k < 9u; k++) h = (h * 17u) ^ wheel_b3_custom[ti].bars[k];
#endif
        break;
    case GR_SUBH_DIV:
        h ^= ul_v548_subh_k[ti];
#ifdef UNLEASHED_ENG_SUBHARM_C
        h ^= ((uint32_t)subharm_trk_cfg[ti].custom_en << 8);
        for (uint32_t k = 0u; k < 4u; k++) h = (h * 31u) ^ subharm_trk_cfg[ti].div[k] ^ (subharm_trk_cfg[ti].lvl[k] << 5);
#endif
        break;
    case GR_SURGE_SCN:
#ifdef UNLEASHED_UL_SURGE2_STATE_H
        h ^= ((uint32_t)ul_sx2_cfg[ti].scene_mode << 8) ^ ((uint32_t)ul_sx2_cfg[ti].split_key << 12) ^
             ((uint32_t)ul_sx2_cfg[ti].scene_mix << 20);
#endif
        break;
    case GR_VOX_SATB:
#ifdef UNLEASHED_UL_VOXPRO_STATE_H
        h ^= ((uint32_t)ul_vxp2_cfg[ti].poly_mode << 8) ^ ((uint32_t)ul_vxp2_cfg[ti].reg_mode << 12) ^
             ((uint32_t)ul_vxp2_cfg[ti].artic_type << 16) ^ ((uint32_t)ul_vxp2_cfg[ti].humanize << 22);
#endif
        break;
    case GR_MODX_PB:
        h ^= ul_v548_modx_slot[ti];
#ifdef UNLEASHED_UL_MODX_STATE_H
        {
            const ul_modx_cord_t *mc = &ul_modx_cfg[ti].cords[ul_v548_modx_slot[ti] & 15u];
            h ^= ((uint32_t)mc->src << 8) ^ ((uint32_t)mc->dst << 14) ^ ((uint32_t)(uint8_t)mc->amt << 20);
        }
#endif
        break;
    case GR_FAUNA_EXT:
#ifdef UNLEASHED_UL_FAUNA2_STATE_H
        h ^= ((uint32_t)ul_fna2_cfg[ti].breath_fire << 8) ^ ((uint32_t)ul_fna2_cfg[ti].click_rattle << 16) ^
             ((uint32_t)ul_fna2_cfg[ti].stereo_w << 24) ^ ul_fna2_cfg[ti].active;
#endif
        break;
    case GR_VTL_WARPB:
#ifdef UNLEASHED_UL_V100_SERUM2_H
        h ^= ((uint32_t)ul_vitalis_dual[ti].warp_b_mode << 8) ^ ((uint32_t)ul_vitalis_dual[ti].warp_b_amt << 14) ^
             ((uint32_t)ul_vitalis_dual[ti].smooth_cubic << 22) ^ ((uint32_t)ul_vitalis_dual[ti].chain_order << 23);
#endif
        break;
    case GR_MRD_TRAJ:
#ifdef UNLEASHED_ENG_MORPHO_RD_C
        h ^= ((uint32_t)ul_mrd_cfg[ti].impact << 8) ^ ((uint32_t)ul_mrd_cfg[ti].traj << 16) ^
             ((uint32_t)ul_mrd_cfg[ti].manual_pos << 20);
#endif
        break;
    case GR_J106_PRO:
#ifdef UNLEASHED_ENG_JUNO_C
        h ^= ((uint32_t)ul_juno_cfg[ti].cho_mode << 8) ^ ((uint32_t)ul_juno_cfg[ti].vca_mode << 12) ^
             ((uint32_t)ul_juno_cfg[ti].vcf_inv << 14) ^ ((uint32_t)ul_juno_cfg[ti].lfo_delay << 18);
#endif
        break;
    case GR_GTR_ARTIC:
#ifdef UNLEASHED_UL_STRING_ARTIC_H
        h ^= ((uint32_t)ul_sartic_cfg[ti].tech << 8) ^ ((uint32_t)ul_sartic_cfg[ti].pick_pos << 14) ^
             ((uint32_t)ul_sartic_cfg[ti].depth << 22) ^ ul_sartic_cfg[ti].flags;
#endif
        break;
    case GR_FLAV_LOCK:
#ifdef UNLEASHED_UL_FLAVOUR_LOCKS_H
        {
            uint32_t pc = ul_v549_flav_pc[ti] % 12u;
            h ^= ((uint32_t)ul_flavour[ti].flavour << 8) ^ ((uint32_t)ul_flavour[ti].lock_mask << 16) ^
                 (pc << 4) ^ ((uint32_t)(uint8_t)ul_flavour[ti].lock[pc].cut << 24);
        }
#endif
        break;
    default:
        break;
    }
    return h;
}

static int ul_v548_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    *lb = ""; *unit = ""; *ratio = -1; val[0] = 0; c &= 3u;

    switch (g) {
    case GR_WSEQ_USR: {
#ifdef WSEQ_USR_NSEQ
        static const char *const DIVN[8] = { "1X","/2","/3","/4","X2","X3","X4","FREE" };
        static const char *const XFN[4] = { "LIN","EXP","LOG","EQP" };
        uint32_t u = ul_v548_wseq_u[ti] % WSEQ_USR_NSEQ;
        uint32_t st = ul_v548_wseq_st[ti] % WSEQ_MAXST;
        wseq_ensure_usr_defaults();
        const wseq_usr_step_t *s = &wseq_usr_seq[u].st[st];
        if (c == 0u) { *lb = "USR/DIV"; val[0] = 'U'; val[1] = (char)('1' + u); val[2] = ' '; str_cpy(val + 3, DIVN[wseq_trk_cfg[ti].sync_div % 8u], 5); *ratio = (int32_t)(wseq_trk_cfg[ti].sync_div * 1000u / 7u); return 1; }
        if (c == 1u) { *lb = "STEP"; fmt_int(val, (int32_t)(st + 1u)); *ratio = (int32_t)(st * 1000u / 15u); return 1; }
        if (c == 2u) { *lb = "WAVE/N"; fmt_int(val, (int32_t)s->semi); *ratio = clamp(((int32_t)s->semi + 24) * 1000 / 48, 0, 1000); return 1; }
        *lb = XFN[s->xfade_shape % 4u]; fmt_int(val, (int32_t)s->lvl); *ratio = (int32_t)(s->lvl * 1000u / 15u); return 1;
#else
        return 0;
#endif
    }
    case GR_SLICE_PRO: {
#if FELUCCA_SLICE
        uint32_t j = ul_v548_slc_idx[ti] % SLC_AUTO;
        slc_scfg_ensure();
        const slc_slice_cfg_t *sc = &slc_scfg[ti][j];
        if (c == 0u) { *lb = "SLICE"; fmt_int(val, (int32_t)(j + 1u)); *ratio = (int32_t)(j * 1000u / (SLC_AUTO - 1u)); return 1; }
        if (c == 1u) { *lb = "PITCH"; fmt_int(val, (int32_t)sc->pitch_st); *ratio = ((int32_t)sc->pitch_st + 24) * 1000 / 48; return sc->pitch_st != 0; }
        if (c == 2u) { *lb = sc->rev ? "GAIN R" : "GAIN"; fmt_int(val, (int32_t)sc->gain); *ratio = (int32_t)sc->gain * 1000 / 127; return 1; }
        *lb = slc_timelock[ti] ? "CHK TL" : "CHOKE"; fmt_int(val, (int32_t)sc->choke_grp); *ratio = (int32_t)sc->choke_grp * 250; return sc->choke_grp > 0u || slc_timelock[ti];
#else
        return 0;
#endif
    }
    case GR_SEEDS_PRO: {
#ifdef UNLEASHED_ENG_SEEDS_C
        static const char *const LPN[3] = { "ONCE","LOOP","PING" };
        static const char *const EMN[4] = { "CLD","PLK","SWL","SPK" };
        seeds_ensure_cfg(ti);
        const seeds_trk_cfg_t *sc = &seeds_trk_cfg[ti];
        if (c == 0u) { *lb = sc->wp_auto_traj ? "TRAJ" : "MAN"; str_cpy(val, LPN[sc->wp_loop % 3u], 7); *ratio = sc->wp_auto_traj ? 1000 : 0; return sc->wp_auto_traj; }
        if (c == 1u) { *lb = EMN[sc->seed_env_mode % 4u]; fmt_int(val, (int32_t)sc->seed_decay); *ratio = (int32_t)sc->seed_decay * 1000 / 127; return 1; }
        if (c == 2u) { *lb = "SPREAD"; fmt_int(val, (int32_t)sc->stereo_spread); *ratio = (int32_t)sc->stereo_spread * 1000 / 127; return 1; }
        *lb = "WP MS"; fmt_int(val, (int32_t)sc->wp_ms[ul_v548_seeds_wp[ti] & 3u]); *ratio = clamp((int32_t)sc->wp_ms[ul_v548_seeds_wp[ti] & 3u] * 1000 / 4000, 0, 1000); return 1;
#else
        return 0;
#endif
    }
    case GR_VEC_ENV: {
#ifdef VEC_NW
        static const char *const LPN[3] = { "ONCE","LOOP","PING" };
        vec_ensure_cfg(ti);
        const vec_trk_cfg_t *vc = &vec_trk_cfg[ti];
        uint32_t st = ul_v548_vec_st[ti] & 3u;
        if (c == 0u) { *lb = vc->env4_en ? "ENV ON" : "AUTO"; str_cpy(val, LPN[vc->env4_loop % 3u], 7); *ratio = vc->env4_en ? 1000 : 0; return vc->env4_en; }
        if (c == 1u) { *lb = "STAGE"; fmt_int(val, (int32_t)(st + 1u)); *ratio = (int32_t)(st * 333u); return 1; }
        if (c == 2u) { *lb = "STG X"; fmt_int(val, (int32_t)vc->env4_x[st]); *ratio = ((int32_t)vc->env4_x[st] + 64) * 1000 / 127; return 1; }
        *lb = "STG Y"; fmt_int(val, (int32_t)vc->env4_y[st]); *ratio = ((int32_t)vc->env4_y[st] + 64) * 1000 / 127; return 1;
#else
        return 0;
#endif
    }
    case GR_B3_BARS: {
#ifdef UNLEASHED_UL_WHEEL_B3_C
        static const char *const BN[9] = { "16'","5-1","8'","4'","2-2","2'","1-3","1-1","1'" };
        static const char *const CVN[8] = { "AUTO","OFF","V1","V2","V3","C1","C2","C3" };
        static const char *const MCN[4] = { "AUTO","CLS","MID","FAR" };
        wheel_b3_custom_t wc; ul_wheel_b3_get(ti, &wc);
        uint32_t bk = ul_v548_b3_bar[ti] % 9u;
        if (c == 0u) { *lb = wc.custom_en ? "CST ON" : "LEG"; str_cpy(val, BN[bk], 7); *ratio = (int32_t)(bk * 125u); return wc.custom_en; }
        if (c == 1u) { int32_t lv = wheel_ul_level_trk(ti, trk[ti].p, bk); *lb = BN[bk]; fmt_int(val, lv); *ratio = lv * 1000 / 8; return lv > 0; }
        if (c == 2u) { *lb = "C/V"; str_cpy(val, CVN[wc.cv_override & 7u], 7); *ratio = (int32_t)(wc.cv_override * 1000u / 7u); return wc.cv_override > 0u; }
        *lb = "LESLIE"; str_cpy(val, MCN[wc.leslie_mic & 3u], 7); *ratio = (int32_t)(wc.leslie_mic * 333u); return wc.leslie_mic > 0u;
#else
        return 0;
#endif
    }
    case GR_SUBH_DIV: {
#ifdef UNLEASHED_ENG_SUBHARM_C
        const subharm_trk_cfg_t *sc = &subharm_trk_cfg[ti];
        uint32_t k = ul_v548_subh_k[ti] & 3u;
        uint32_t dset = (uint32_t)clamp(trk[ti].p[P_E1], 0, (int)SH_MIX_N - 1);
        uint8_t dv = sc->custom_en ? sc->div[k] : SH_DIV_RATIOS[dset][k];
        uint8_t lv = sc->custom_en ? sc->lvl[k] : 100u;
        if (c == 0u) { *lb = sc->custom_en ? "CST ON" : "SET"; val[0] = 'S'; val[1] = (char)('1' + k); val[2] = 0; *ratio = (int32_t)(k * 333u); return sc->custom_en; }
        if (c == 1u) { *lb = "DIV"; fmt_int(val, (int32_t)dv); *ratio = ((int32_t)dv - 1) * 1000 / 15; return 1; }
        if (c == 2u) { *lb = "LEVEL"; fmt_int(val, (int32_t)lv); *ratio = (int32_t)lv * 1000 / 127; return 1; }
        *lb = "PRESET"; fmt_int(val, (int32_t)dset); *ratio = (int32_t)(dset * 1000u / 15u); return 1;
#else
        return 0;
#endif
    }
    case GR_SURGE_SCN: {
#ifdef UNLEASHED_UL_SURGE2_STATE_H
        static const char *const SMN[4] = { "SNGL","DUAL","KSPL","CSPL" };
        const ul_sx2_cfg_t *sc = &ul_sx2_cfg[ti];
        if (c == 0u) { *lb = "MODE"; str_cpy(val, SMN[sc->scene_mode & 3u], 7); *ratio = (int32_t)((sc->scene_mode & 3u) * 333u); return sc->scene_mode > 0u; }
        if (c == 1u) { *lb = "SPLIT"; fmt_int(val, (int32_t)sc->split_key); *ratio = (int32_t)sc->split_key * 1000 / 127; return 1; }
        if (c == 2u) { *lb = "A<>B"; fmt_int(val, (int32_t)sc->scene_mix); *ratio = (int32_t)sc->scene_mix * 1000 / 127; return 1; }
        *lb = "B CUT"; fmt_int(val, (int32_t)sc->scene[1].flt1_cut); *ratio = (int32_t)sc->scene[1].flt1_cut * 1000 / 127; return 1;
#else
        return 0;
#endif
    }
    case GR_VOX_SATB: {
#ifdef UNLEASHED_UL_VOXPRO_STATE_H
        static const char *const PNM[3] = { "SOLO","SATB","SATB8" };
        const ul_vxp2_cfg_t *vc = &ul_vxp2_cfg[ti];
        if (c == 0u) { *lb = "POLY"; str_cpy(val, PNM[vc->poly_mode % 3u], 7); *ratio = (int32_t)((vc->poly_mode % 3u) * 500u); return vc->poly_mode > 0u; }
        if (c == 1u) { *lb = "REGIST"; fmt_int(val, (int32_t)vc->reg_mode); *ratio = (int32_t)(vc->reg_mode * 1000u / 5u); return 1; }
        if (c == 2u) { *lb = "ARTIC"; fmt_int(val, (int32_t)vc->artic_type); *ratio = (int32_t)(vc->artic_type * 1000u / 6u); return 1; }
        *lb = "HUMAN"; fmt_int(val, (int32_t)vc->humanize); *ratio = (int32_t)vc->humanize * 1000 / 127; return 1;
#else
        return 0;
#endif
    }
    case GR_MODX_PB: {
#ifdef UNLEASHED_UL_MODX_STATE_H
        ul_modx_cfg_ensure_init(ti);
        uint32_t sl = ul_v548_modx_slot[ti] & 15u;
        const ul_modx_cord_t *mc = &ul_modx_cfg[ti].cords[sl];
        if (c == 0u) { *lb = "CORD"; fmt_int(val, (int32_t)(sl + 1u)); *ratio = (int32_t)(sl * 1000u / 15u); return (mc->flags & 1u) != 0u; }
        if (c == 1u) { *lb = "SRC"; fmt_int(val, (int32_t)mc->src); *ratio = (int32_t)(mc->src * 1000u / 15u); return mc->src > 0u; }
        if (c == 2u) { *lb = "DST"; fmt_int(val, (int32_t)mc->dst); *ratio = (int32_t)(mc->dst * 1000u / 15u); return mc->dst > 0u; }
        *lb = "AMT"; fmt_int(val, (int32_t)mc->amt); *ratio = ((int32_t)mc->amt + 100) * 1000 / 200; return mc->amt != 0;
#else
        return 0;
#endif
    }
    case GR_FAUNA_EXT: {
#ifdef UNLEASHED_UL_FAUNA2_STATE_H
        const ul_fna2_cfg_t *fc = &ul_fna2_cfg[ti];
        if (c == 0u) { *lb = "BRTH/F"; fmt_int(val, (int32_t)fc->breath_fire); *ratio = (int32_t)fc->breath_fire * 1000 / 127; return fc->active; }
        if (c == 1u) { *lb = "RATTLE"; fmt_int(val, (int32_t)fc->click_rattle); *ratio = (int32_t)fc->click_rattle * 1000 / 127; return fc->active; }
        if (c == 2u) { *lb = "TRACT"; fmt_int(val, (int32_t)fc->tract_size); *ratio = (int32_t)fc->tract_size * 1000 / 127; return fc->active; }
        *lb = "WIDE"; fmt_int(val, (int32_t)fc->stereo_w); *ratio = (int32_t)fc->stereo_w * 1000 / 127; return fc->active;
#else
        return 0;
#endif
    }
    case GR_VTL_WARPB: {
#ifdef UNLEASHED_UL_V100_SERUM2_H
        const ul_vitalis_dual_t *vd = &ul_vitalis_dual[ti];
        if (c == 0u) { *lb = "MODE B"; fmt_int(val, (int32_t)vd->warp_b_mode); *ratio = (int32_t)(vd->warp_b_mode * 1000u / 15u); return vd->warp_b_amt > 0u; }
        if (c == 1u) { *lb = "AMT B"; fmt_int(val, (int32_t)vd->warp_b_amt); *ratio = (int32_t)vd->warp_b_amt * 10; return vd->warp_b_amt > 0u; }
        if (c == 2u) { *lb = "CUBIC"; str_cpy(val, vd->smooth_cubic ? "ON" : "LIN", 7); *ratio = vd->smooth_cubic ? 1000 : 0; return vd->smooth_cubic; }
        *lb = "ORDER"; str_cpy(val, vd->chain_order ? "B>A" : "A>B", 7); *ratio = vd->chain_order ? 1000 : 0; return 1;
#else
        return 0;
#endif
    }
    case GR_MRD_TRAJ: {
#ifdef UNLEASHED_ENG_MORPHO_RD_C
        static const char *const TRN[4] = { "EVOLV","PING","SINE","MAN" };
        ul_mrd_ensure_init(ti);
        const ul_mrd_cfg_t *mc = &ul_mrd_cfg[ti];
        if (c == 0u) { *lb = "IMPACT"; fmt_int(val, (int32_t)mc->impact); *ratio = (int32_t)mc->impact * 1000 / 127; return 1; }
        if (c == 1u) { *lb = "TRAJ"; str_cpy(val, TRN[mc->traj & 3u], 7); *ratio = (int32_t)((mc->traj & 3u) * 333u); return 1; }
        if (c == 2u) { *lb = "POS"; fmt_int(val, (int32_t)mc->manual_pos); *ratio = (int32_t)mc->manual_pos * 1000 / 127; return mc->traj == 3u; }
        *lb = "RESET"; str_cpy(val, "DEF", 7); *ratio = 0; return 0;
#else
        return 0;
#endif
    }
    case GR_J106_PRO: {
#ifdef UNLEASHED_ENG_JUNO_C
        static const char *const CHN[4] = { "OFF","I","II","I+II" };
        const ul_juno_cfg_t *jc = &ul_juno_cfg[ti];
        if (c == 0u) { *lb = "CHORUS"; str_cpy(val, CHN[jc->cho_mode & 3u], 7); *ratio = (int32_t)((jc->cho_mode & 3u) * 333u); return jc->cho_mode > 0u; }
        if (c == 1u) { *lb = "VCA"; str_cpy(val, jc->vca_mode ? "GATE" : "ENV", 7); *ratio = jc->vca_mode ? 1000 : 0; return jc->vca_mode; }
        if (c == 2u) { *lb = "VCF"; str_cpy(val, jc->vcf_inv ? "INV" : "POS", 7); *ratio = jc->vcf_inv ? 1000 : 0; return jc->vcf_inv; }
        *lb = "LFODLY"; fmt_int(val, (int32_t)jc->lfo_delay); *ratio = (int32_t)jc->lfo_delay * 1000 / 127; return jc->lfo_delay > 0u;
#else
        return 0;
#endif
    }
    case GR_GTR_ARTIC: {
#ifdef UNLEASHED_UL_STRING_ARTIC_H
        static const char *const TCN[10] = { "ALT","MUTE","SLID","HAMR","BEND","HARM","TREM","SLAP","PNCH","DEAD" };
        ul_sartic_ensure_init(ti);
        const ul_sartic_cfg_t *sc = &ul_sartic_cfg[ti];
        if (c == 0u) { *lb = "TECH"; str_cpy(val, TCN[sc->tech % 10u], 7); *ratio = (int32_t)(sc->tech * 1000u / 9u); return 1; }
        if (c == 1u) { *lb = "PICK"; fmt_int(val, (int32_t)sc->pick_pos); *ratio = (int32_t)sc->pick_pos * 1000 / 127; return 1; }
        if (c == 2u) { *lb = "DEPTH"; fmt_int(val, (int32_t)sc->depth); *ratio = (int32_t)sc->depth * 1000 / 127; return 1; }
        *lb = "FLAGS"; fmt_int(val, (int32_t)(sc->flags & 15u)); *ratio = (int32_t)((sc->flags & 15u) * 1000u / 15u); return sc->flags != 0u;
#else
        return 0;
#endif
    }
    case GR_FLAV_LOCK: {
#ifdef UNLEASHED_UL_FLAVOUR_LOCKS_H
        static const char *const NCN[12] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
        uint32_t pc = ul_v549_flav_pc[ti] % 12u;
        const ul_note_lock_t *nl = &ul_flavour[ti].lock[pc];
        if (c == 0u) { *lb = "FLAVOUR"; fmt_int(val, (int32_t)ul_flavour[ti].flavour); *unit = "%"; *ratio = (int32_t)ul_flavour[ti].flavour * 10; return ul_flavour[ti].flavour > 0u; }
        if (c == 1u) { *lb = "KEY"; str_cpy(val, NCN[pc], 7); *ratio = (int32_t)(pc * 1000u / 11u); return ((ul_flavour[ti].lock_mask >> pc) & 1u) != 0u; }
        if (c == 2u) { *lb = "CUT OFF"; fmt_int(val, (int32_t)nl->cut); *ratio = clamp(((int32_t)nl->cut + 64) * 1000 / 127, 0, 1000); return nl->cut != 0; }
        *lb = "DEC OFF"; fmt_int(val, (int32_t)nl->dec); *ratio = clamp(((int32_t)nl->dec + 64) * 1000 / 127, 0, 1000); return nl->dec != 0;
#else
        return 0;
#endif
    }
    default:
        return 0;
    }
}

static void ul_v548_ui_knob(uint32_t g, uint32_t k, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    int32_t d = s > 0 ? 1 : (s < 0 ? -1 : 0);
    if (!d) return;

    switch (g) {
    case GR_WSEQ_USR: {
#ifdef WSEQ_USR_NSEQ
        uint32_t u = ul_v548_wseq_u[ti] % WSEQ_USR_NSEQ;
        uint32_t st = ul_v548_wseq_st[ti] % WSEQ_MAXST;
        wseq_ensure_usr_defaults();
        wseq_usr_step_t *cur = &wseq_usr_seq[u].st[st];
        if (k == 0u) ul_wseq_set_sync_div(ti, (uint8_t)clamp((int32_t)wseq_trk_cfg[ti].sync_div + d, 0, (int32_t)WSEQ_DIV_N - 1));
        else if (k == 1u) ul_v548_wseq_st[ti] = (uint8_t)clamp((int32_t)st + d, 0, 15);
        else if (k == 2u) ul_wseq_set_step(u, st, cur->wave, (int8_t)clamp((int32_t)cur->semi + s, -24, 24), cur->lvl, cur->xfade_shape, cur->dur_q4);
        else ul_wseq_set_step(u, st, cur->wave, cur->semi, (uint8_t)clamp((int32_t)cur->lvl + d, 0, 15), cur->xfade_shape, cur->dur_q4);
#endif
        break;
    }
    case GR_SLICE_PRO: {
#if FELUCCA_SLICE
        uint32_t j = ul_v548_slc_idx[ti] % SLC_AUTO;
        slc_scfg_ensure();
        slc_slice_cfg_t *sc = &slc_scfg[ti][j];
        if (k == 0u) ul_v548_slc_idx[ti] = (uint8_t)clamp((int32_t)j + d, 0, (int32_t)SLC_AUTO - 1);
        else if (k == 1u) slc_set_slice_cfg(ti, j, (int8_t)clamp((int32_t)sc->pitch_st + d, -24, 24), sc->gain, sc->rev, sc->choke_grp);
        else if (k == 2u) slc_set_slice_cfg(ti, j, sc->pitch_st, (uint8_t)clamp((int32_t)sc->gain + s * 2, 0, 127), sc->rev, sc->choke_grp);
        else slc_set_slice_cfg(ti, j, sc->pitch_st, sc->gain, sc->rev, (uint8_t)clamp((int32_t)sc->choke_grp + d, 0, 4));
#endif
        break;
    }
    case GR_SEEDS_PRO: {
#ifdef UNLEASHED_ENG_SEEDS_C
        seeds_ensure_cfg(ti);
        seeds_trk_cfg_t *sc = &seeds_trk_cfg[ti];
        if (k == 0u) ul_seeds_set_wp_traj(ti, sc->wp_auto_traj ? 0u : 1u, (uint8_t)((sc->wp_loop + (d > 0 ? 1u : 0u)) % 3u), sc->wp_ms);
        else if (k == 1u) ul_seeds_set_seed_env(ti, sc->seed_env_mode, (uint8_t)clamp((int32_t)sc->seed_decay + s * 2, 0, 127), sc->stereo_spread);
        else if (k == 2u) ul_seeds_set_seed_env(ti, sc->seed_env_mode, sc->seed_decay, (uint8_t)clamp((int32_t)sc->stereo_spread + s * 2, 0, 127));
        else { uint32_t wi = ul_v548_seeds_wp[ti] & 3u; sc->wp_ms[wi] = (uint16_t)clamp((int32_t)sc->wp_ms[wi] + s * 40, 20, 4000); }
#endif
        break;
    }
    case GR_VEC_ENV: {
#ifdef VEC_NW
        vec_ensure_cfg(ti);
        vec_trk_cfg_t *vc = &vec_trk_cfg[ti];
        uint32_t st = ul_v548_vec_st[ti] & 3u;
        if (k == 0u) vc->env4_en = d > 0 ? 1u : 0u;
        else if (k == 1u) ul_v548_vec_st[ti] = (uint8_t)clamp((int32_t)st + d, 0, 3);
        else if (k == 2u) { vc->env4_x[st] = (int8_t)clamp((int32_t)vc->env4_x[st] + s * 2, -64, 63); vc->env4_en = 1u; }
        else { vc->env4_y[st] = (int8_t)clamp((int32_t)vc->env4_y[st] + s * 2, -64, 63); vc->env4_en = 1u; }
#endif
        break;
    }
    case GR_B3_BARS: {
#ifdef UNLEASHED_UL_WHEEL_B3_C
        uint32_t bk = ul_v548_b3_bar[ti] % 9u;
        if (k == 0u) ul_v548_b3_bar[ti] = (uint8_t)clamp((int32_t)bk + d, 0, 8);
        else if (k == 1u) {
            int32_t lv = clamp(wheel_ul_level_trk(ti, trk[ti].p, bk) + d, 0, 8);
            ul_wheel_b3_set_bar(ti, (uint8_t)bk, (uint8_t)lv);
        } else if (k == 2u) {
            wheel_b3_custom[ti].custom_en = 1u;
            wheel_b3_custom[ti].cv_override = (uint8_t)clamp((int32_t)wheel_b3_custom[ti].cv_override + d, 0, 7);
        } else {
            wheel_b3_custom[ti].custom_en = 1u;
            wheel_b3_custom[ti].leslie_mic = (uint8_t)clamp((int32_t)wheel_b3_custom[ti].leslie_mic + d, 0, 3);
        }
#endif
        break;
    }
    case GR_SUBH_DIV: {
#ifdef UNLEASHED_ENG_SUBHARM_C
        subharm_trk_cfg_t *sc = &subharm_trk_cfg[ti];
        uint32_t kk = ul_v548_subh_k[ti] & 3u;
        if (k == 0u) ul_v548_subh_k[ti] = (uint8_t)clamp((int32_t)kk + d, 0, 3);
        else if (k == 1u) {
            if (!sc->custom_en) {
                uint32_t dset = (uint32_t)clamp(trk[ti].p[P_E1], 0, (int)SH_MIX_N - 1);
                for (uint32_t j = 0u; j < 4u; j++) { sc->div[j] = SH_DIV_RATIOS[dset][j]; sc->lvl[j] = 100u; }
                sc->custom_en = 1u;
            }
            sc->div[kk] = (uint8_t)clamp((int32_t)sc->div[kk] + d, 1, 16);
        } else if (k == 2u) {
            sc->custom_en = 1u;
            sc->lvl[kk] = (uint8_t)clamp((int32_t)sc->lvl[kk] + s * 3, 0, 127);
        } else {
            trk[ti].p[P_E1] = (int16_t)clamp((int32_t)trk[ti].p[P_E1] + d, 0, (int32_t)SH_MIX_N - 1);
            sc->custom_en = 0u;
        }
#endif
        break;
    }
    case GR_SURGE_SCN: {
#ifdef UNLEASHED_UL_SURGE2_STATE_H
        ul_sx2_cfg_t *sc = &ul_sx2_cfg[ti];
        ul_sx2_active[ti] = 1u;
        if (k == 0u) sc->scene_mode = (uint8_t)clamp((int32_t)sc->scene_mode + d, 0, 3);
        else if (k == 1u) sc->split_key = (uint8_t)clamp((int32_t)sc->split_key + s, 0, 127);
        else if (k == 2u) sc->scene_mix = (uint8_t)clamp((int32_t)sc->scene_mix + s * 3, 0, 127);
        else sc->scene[1].flt1_cut = (uint8_t)clamp((int32_t)sc->scene[1].flt1_cut + s * 3, 0, 127);
#endif
        break;
    }
    case GR_VOX_SATB: {
#ifdef UNLEASHED_UL_VOXPRO_STATE_H
        ul_vxp2_cfg_t *vc = &ul_vxp2_cfg[ti];
        if (k == 0u) vc->poly_mode = (uint8_t)clamp((int32_t)vc->poly_mode + d, 0, 2);
        else if (k == 1u) vc->reg_mode = (uint8_t)clamp((int32_t)vc->reg_mode + d, 0, 5);
        else if (k == 2u) vc->artic_type = (uint8_t)clamp((int32_t)vc->artic_type + d, 0, 6);
        else vc->humanize = (uint8_t)clamp((int32_t)vc->humanize + s * 3, 0, 127);
#endif
        break;
    }
    case GR_MODX_PB: {
#ifdef UNLEASHED_UL_MODX_STATE_H
        ul_modx_cfg_ensure_init(ti);
        uint32_t sl = ul_v548_modx_slot[ti] & 15u;
        ul_modx_cord_t *mc = &ul_modx_cfg[ti].cords[sl];
        if (k == 0u) ul_v548_modx_slot[ti] = (uint8_t)clamp((int32_t)sl + d, 0, 15);
        else if (k == 1u) ul_modx_set_cord(ti, sl, (uint8_t)clamp((int32_t)mc->src + d, 0, 15), mc->dst, mc->amt);
        else if (k == 2u) ul_modx_set_cord(ti, sl, mc->src, (uint8_t)clamp((int32_t)mc->dst + d, 0, 15), mc->amt);
        else ul_modx_set_cord(ti, sl, mc->src, mc->dst, (int8_t)clamp((int32_t)mc->amt + s * 4, -100, 100));
#endif
        break;
    }
    case GR_FAUNA_EXT: {
#ifdef UNLEASHED_UL_FAUNA2_STATE_H
        ul_fna2_cfg_t *fc = &ul_fna2_cfg[ti];
        fc->active = 1u;
        if (k == 0u) fc->breath_fire = (uint8_t)clamp((int32_t)fc->breath_fire + s * 3, 0, 127);
        else if (k == 1u) fc->click_rattle = (uint8_t)clamp((int32_t)fc->click_rattle + s * 3, 0, 127);
        else if (k == 2u) fc->tract_size = (uint8_t)clamp((int32_t)fc->tract_size + s * 3, 0, 127);
        else fc->stereo_w = (uint8_t)clamp((int32_t)fc->stereo_w + s * 3, 0, 127);
#endif
        break;
    }
    case GR_VTL_WARPB: {
#ifdef UNLEASHED_UL_V100_SERUM2_H
        ul_vitalis_dual_t *vd = &ul_vitalis_dual[ti];
        if (k == 0u) vd->warp_b_mode = (uint8_t)clamp((int32_t)vd->warp_b_mode + d, 0, 15);
        else if (k == 1u) vd->warp_b_amt = (uint8_t)clamp((int32_t)vd->warp_b_amt + s * 3, 0, 100);
        else if (k == 2u) vd->smooth_cubic = d > 0 ? 1u : 0u;
        else vd->chain_order = d > 0 ? 1u : 0u;
#endif
        break;
    }
    case GR_MRD_TRAJ: {
#ifdef UNLEASHED_ENG_MORPHO_RD_C
        ul_mrd_ensure_init(ti);
        ul_mrd_cfg_t *mc = &ul_mrd_cfg[ti];
        if (k == 0u) mc->impact = (uint8_t)clamp((int32_t)mc->impact + s * 3, 0, 127);
        else if (k == 1u) mc->traj = (uint8_t)clamp((int32_t)mc->traj + d, 0, 3);
        else if (k == 2u) mc->manual_pos = (uint8_t)clamp((int32_t)mc->manual_pos + s * 3, 0, 127);
        else { mc->impact = 88u; mc->traj = 0u; mc->manual_pos = 64u; }
#endif
        break;
    }
    case GR_J106_PRO: {
#ifdef UNLEASHED_ENG_JUNO_C
        if (k == 0u) ul_juno_set_chorus(ti, (uint8_t)clamp((int32_t)ul_juno_cfg[ti].cho_mode + d, 0, 3), 96u);
        else if (k == 1u) ul_juno_set_vca_mode(ti, d > 0 ? 1u : 0u);
        else if (k == 2u) ul_juno_set_vcf_pol(ti, d > 0 ? 1u : 0u);
        else ul_juno_set_lfo_delay(ti, (uint8_t)clamp((int32_t)ul_juno_cfg[ti].lfo_delay + s * 3, 0, 127));
#endif
        break;
    }
    case GR_GTR_ARTIC: {
#ifdef UNLEASHED_UL_STRING_ARTIC_H
        ul_sartic_ensure_init(ti);
        ul_sartic_cfg_t *sc = &ul_sartic_cfg[ti];
        if (k == 0u) ul_sartic_set_cfg(ti, (uint8_t)clamp((int32_t)sc->tech + d, 0, 9), sc->pick_pos, sc->depth, sc->flags);
        else if (k == 1u) ul_sartic_set_cfg(ti, sc->tech, (uint8_t)clamp((int32_t)sc->pick_pos + s * 3, 0, 127), sc->depth, sc->flags);
        else if (k == 2u) ul_sartic_set_cfg(ti, sc->tech, sc->pick_pos, (uint8_t)clamp((int32_t)sc->depth + s * 3, 0, 127), sc->flags);
        else ul_sartic_set_cfg(ti, sc->tech, sc->pick_pos, sc->depth, (uint8_t)((sc->flags + d) & 15u));
#endif
        break;
    }
    case GR_FLAV_LOCK: {
#ifdef UNLEASHED_UL_FLAVOUR_LOCKS_H
        uint32_t pc = ul_v549_flav_pc[ti] % 12u;
        ul_note_lock_t *nl = &ul_flavour[ti].lock[pc];
        if (k == 0u) ul_flavour_set_amt(ti, (uint32_t)clamp((int32_t)ul_flavour[ti].flavour + s * 2, 0, 100));
        else if (k == 1u) ul_v549_flav_pc[ti] = (uint8_t)clamp((int32_t)pc + d, 0, 11);
        else if (k == 2u) ul_notelock_set(ti, pc, 1, (int8_t)clamp((int32_t)nl->cut + s * 2, -64, 63), nl->shp, nl->pan, nl->dec);
        else ul_notelock_set(ti, pc, 1, nl->cut, nl->shp, nl->pan, (int8_t)clamp((int32_t)nl->dec + s * 2, -64, 63));
#endif
        break;
    }
    default:
        break;
    }
}

static void ul_v548_ui_graph_left(uint32_t g, uint16_t c)
{
    uint32_t ti = song.sel % NTRK;
    int32_t gw = (int32_t)(cv_w ? cv_w : 440u);
    int32_t gh = (int32_t)graph_h();
    int32_t hd = (gw >= 300);
    int32_t px = hd ? 14 : 8, iw = gw - px * 2;
    int32_t y0 = hd ? 52 : 30, bh = gh - y0 - (hd ? 28 : 16);
    cv_oy = 0;

    if (bh < 32) bh = 32;
    cv_text_on(px, hd ? 12 : 6, hd ? &AF_M : &AF_S, cur_page()->title, T_THEME, T_SURF);
    cv_rrect(px, y0, iw, bh, 4, T_BG, T_SURF);

    if (g == GR_FLAV_LOCK) {
#ifdef UNLEASHED_UL_FLAVOUR_LOCKS_H
        int32_t kw = (iw - 24) / 12;
        uint32_t sel_pc = ul_v549_flav_pc[ti] % 12u;
        for (uint32_t k = 0u; k < 12u; k++) {
            int32_t x = px + 12 + (int32_t)k * kw;
            int en = ((ul_flavour[ti].lock_mask >> k) & 1u) != 0u;
            int32_t cut_off = (int32_t)ul_flavour[ti].lock[k].cut;
            int32_t bar_h = clamp(((cut_off + 64) * (bh - 34)) / 127, 4, bh - 34);
            uint16_t fill = en ? (k == sel_pc ? T_THEME : c) : T_SURF;
            cv_rrect(x, y0 + 12 + (bh - 34 - bar_h), kw > 3 ? kw - 2 : 2, bar_h, 2, fill, T_BG);
        }
        cv_text_on(px + 12, y0 + bh - 18, &AF_S, "FLAVOUR / 12-KEY LOCKS (C..B)", T_TEXT, T_BG);
        return;
#endif
    }
    if (g == GR_B3_BARS) {
#ifdef UNLEASHED_UL_WHEEL_B3_C
        int32_t bw = (iw - 18) / 9;
        for (uint32_t k = 0u; k < 9u; k++) {
            int32_t lv = wheel_ul_level_trk(ti, trk[ti].p, k);
            int32_t x = px + 9 + (int32_t)k * bw;
            int32_t eh = lv * (bh - 28) / 8;
            cv_rrect(x + 2, y0 + 10, bw - 4, bh - 28, 3, T_RAISE, T_BG);
            cv_rrect(x + 2, y0 + 10 + (bh - 28) - eh, bw - 4, eh > 3 ? eh : 3, 2,
                     k == ul_v548_b3_bar[ti] ? T_ACCENT : c, T_RAISE);
        }
        return;
#endif
    }
    if (g == GR_SUBH_DIV) {
#ifdef UNLEASHED_ENG_SUBHARM_C
        const subharm_trk_cfg_t *sc = &subharm_trk_cfg[ti];
        uint32_t dset = (uint32_t)clamp(trk[ti].p[P_E1], 0, (int)SH_MIX_N - 1);
        int32_t bw = (iw - 20) / 4;
        for (uint32_t k = 0u; k < 4u; k++) {
            uint8_t dv = sc->custom_en ? sc->div[k] : SH_DIV_RATIOS[dset][k];
            int32_t x = px + 10 + (int32_t)k * bw;
            int32_t eh = clamp((int32_t)dv * (bh - 32) / 16, 4, bh - 32);
            cv_rrect(x + 6, y0 + bh - 16 - eh, bw - 12, eh, 3, k == ul_v548_subh_k[ti] ? T_ACCENT : c, T_BG);
        }
        return;
#endif
    }
    /* Generic clean 4-card live telemetry bars */
    for (uint32_t k = 0u; k < 4u; k++) {
        const char *lb = ""; const char *un = ""; int32_t rat = 0; char vb[16];
        ul_v548_ui_card(g, k, &lb, vb, &un, &rat);
        int32_t ry = y0 + 14 + (int32_t)k * ((bh - 24) / 4);
        int32_t bar_w = clamp(rat * (iw - 110) / 1000, 2, iw - 110);
        cv_text_on(px + 10, ry, &AF_S, lb, T_MID, T_BG);
        cv_rrect(px + 72, ry + 3, iw - 110, 10, 2, T_RAISE, T_BG);
        cv_rrect(px + 72, ry + 3, bar_w, 10, 2, c, T_RAISE);
        cv_text_r(px + iw - 8, ry, &AF_S, vb, T_TEXT, T_BG);
    }
}

static void ul_v548_ui_graph_right(uint32_t g, uint16_t c)
{
    int32_t rw = (int32_t)(cv_w ? cv_w : 396u);
    int32_t gh = (int32_t)graph_h();
    int32_t hd = (rw >= 300);
    int32_t px = hd ? 14 : 8, iw = rw - px * 2;
    int32_t y0 = hd ? 52 : 30, bh = gh - y0 - 16;
    cv_oy = 0;
    cv_text_on(px, hd ? 12 : 6, hd ? &AF_M : &AF_S, "CORE PARITY", T_THEME, T_SURF);
    cv_rrect(px, y0, iw, bh > 40 ? bh : 40, 4, T_BG, T_SURF);
    cv_text_on(px + 12, y0 + 16, &AF_S, "DRAG BARS OR TURN K1-K4", T_TEXT, T_BG);
    cv_text_on(px + 12, y0 + 36, &AF_S, "SYNCED WITH STUDIO DECK", c, T_BG);
}

static int ul_v548_ui_touch(uint32_t g, int32_t rx, int32_t ry, int32_t gw, int32_t gh)
{
    uint32_t ti = song.sel % NTRK;
    if (gw <= 0 || gh <= 0 || rx < 0 || ry < 0 || rx >= gw || ry >= gh)
        return 0;
    if (g == GR_B3_BARS) {
#ifdef UNLEASHED_UL_WHEEL_B3_C
        uint32_t bk = (uint32_t)clamp(rx * 9 / gw, 0, 8);
        uint8_t lv = (uint8_t)clamp(8 - (ry * 9 / gh), 0, 8);
        ul_v548_b3_bar[ti] = (uint8_t)bk;
        ul_wheel_b3_set_bar(ti, (uint8_t)bk, lv);
        ui.force = 1;
        return 1;
#endif
    }
    if (g == GR_SUBH_DIV) {
#ifdef UNLEASHED_ENG_SUBHARM_C
        uint32_t kk = (uint32_t)clamp(rx * 4 / gw, 0, 3);
        uint8_t dv = (uint8_t)clamp(16 - (ry * 16 / gh), 1, 16);
        subharm_trk_cfg_t *sc = &subharm_trk_cfg[ti];
        if (!sc->custom_en) {
            uint32_t dset = (uint32_t)clamp(trk[ti].p[P_E1], 0, (int)SH_MIX_N - 1);
            for (uint32_t j = 0u; j < 4u; j++) { sc->div[j] = SH_DIV_RATIOS[dset][j]; sc->lvl[j] = 100u; }
            sc->custom_en = 1u;
        }
        ul_v548_subh_k[ti] = (uint8_t)kk;
        sc->div[kk] = dv;
        ui.force = 1;
        return 1;
#endif
    }
    if (g == GR_SLICE_PRO) {
#if FELUCCA_SLICE
        slc_lazy_chop_tap(ti);
        ui.force = 1;
        return 1;
#endif
    }
    if (g == GR_FLAV_LOCK) {
#ifdef UNLEASHED_UL_FLAVOUR_LOCKS_H
        uint32_t pc = (uint32_t)clamp(rx * 12 / gw, 0, 11);
        ul_v549_flav_pc[ti] = (uint8_t)pc;
        ul_flavour[ti].lock_mask ^= (uint16_t)(1u << pc);
        ui.force = 1;
        return 1;
#endif
    }
    return 0;
}

#endif /* UNLEASHED_UL_V548_PARITY_UI_C */
