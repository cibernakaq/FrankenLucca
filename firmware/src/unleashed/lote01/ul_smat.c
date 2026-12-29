/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote 01 (v0.18 / Wave 3 Carril 3A): Unified 40-Slot Per-Track Super-Matrix, Shaping Curves,
 * Ctrl Scaling, Slot Bypass, M1..M40 VCA/Add Self-Modulation, and Per-Voice MPE Bend/Poly-AT/CC74 Slide. */
#ifndef UNLEASHED_UL_SMAT_C
#define UNLEASHED_UL_SMAT_C

static int32_t ul_smat_eff_amt[NTRK][UL_SMAT_SLOTS] __attribute__((section(".pool")));

static int sm_src_is_voice(uint32_t s)
{
    return s == SM_SRC_ENV || s == SM_SRC_VEL || s == SM_SRC_KEY || s == SM_SRC_RAND ||
           s == SM_SRC_CYC || s == SM_SRC_ENV2 || s == SM_SRC_POLY_AT || s == SM_SRC_SLIDE ||
           s == SM_SRC_MSEG || s == SM_SRC_ALT || s == SM_SRC_VMOD;
}

static int sm_src_is_bipolar(uint32_t s)
{
    return s == SM_SRC_LFO || s == SM_SRC_KEY || s == SM_SRC_RAND || s == SM_SRC_SH || s == SM_SRC_SLEW ||
           s == SM_SRC_LFO2 || s == SM_SRC_SH2 || s == SM_SRC_SLEW2 ||
           s == SM_SRC_NOTE || s == SM_SRC_DRIFT || (s >= SM_SRC_TIDE1 && s <= SM_SRC_SWARM8) ||
           s == SM_SRC_ENERGY || s == SM_SRC_BUSA || s == SM_SRC_BUSB ||
           (s >= SM_SRC_MAC1 && s <= SM_SRC_MAC5) ||
           (s >= SM_SRC_MAC6 && s <= SM_SRC_MAC8) ||
           s == SM_SRC_MSEG || (s >= SM_SRC_ML1 && s <= SM_SRC_ML4) ||
           s == SM_SRC_PADX || s == SM_SRC_PADY || s == SM_SRC_ALT ||
           s == SM_SRC_VMOD || s == SM_SRC_SLFO ||
           s == SM_SRC_KMPX1 || s == SM_SRC_KMPX2 ||
           s == SM_SRC_PATHX || s == SM_SRC_PATHY || s == SM_SRC_CHAOS;
}

static int32_t sm_shape_val(int32_t raw, uint8_t curve, uint8_t pol, int is_bip)
{
    int32_t x = raw;
    if (pol == SM_POL_UNI && is_bip)
        x = (x + 32768) >> 1;
    else if (pol == SM_POL_ABS)
        x = x < 0 ? -x : x;
    else if (pol == SM_POL_GATE)
        return (x > 4096) ? 32767 : 0;

    x = clamp(x, -32767, 32767);
    if (curve == SM_CRV_LIN) return x;

    int32_t sgn = x < 0 ? -1 : 1;
    int32_t ax = x < 0 ? -x : x;
    if (curve == SM_CRV_EXP)
        return sgn * ((ax * ax) / 32767);
    if (curve == SM_CRV_LOG)
        return sgn * (2 * ax - (ax * ax) / 32767);
    if (curve == SM_CRV_SCURVE) {
        int32_t s = (int32_t)(((uint32_t)((ax * ax) >> 15) * (uint32_t)(98301 - 2 * ax)) >> 15);
        return sgn * clamp(s, 0, 32767);
    }
    /* SM_CRV_STEP: 8 discrete steps */
    return (x / 4096) * 4096;
}

static int32_t sm_read_block_src(const track_t *t, uint32_t ti, uint32_t s)
{
    int32_t lfo = mulq15(t->lfo_val, t->lfo_fade);
    int32_t lfo_bi = t->p[P_LPOL] ? (t->lfo_val * 2 - 32768) : t->lfo_val;
    if (lfo_bi > 32767) lfo_bi = 32767;
    switch (s) {
    case SM_SRC_LFO:     return mulq15(lfo_bi, t->lfo_fade);
    case SM_SRC_ENV:     return clamp(t->m_env, 0, 32767);
    case SM_SRC_VEL:     return (int32_t)t->m_vel * 258;
    case SM_SRC_KEY:     return mod_key(t->m_key);
    case SM_SRC_RAND:    return t->m_rnd;
    case SM_SRC_MODW:    return clamp(((int32_t)t->mw * (int32_t)ul_mw_range_pct * 258) / 100, 0, 32767);
    case SM_SRC_AT:      return t->at * 258;
    case SM_SRC_EXPR:    return (127 - t->ex_off) * 258;
    case SM_SRC_SH:      return mod_sh(t);
    case SM_SRC_SLEW:    return t->lfo_prev + (((mod_sh(t) - t->lfo_prev) * (int32_t)(t->lfo_ph >> 17)) >> 15);
    case SM_SRC_LFO2: {
        uint32_t t_i = ti % NTRK;
        const lfo2_st_t *ls2 = &lfo2_st[t_i];
        int32_t v2;
        if (ul_lfo_pro[t_i][1].poly_mode && t->m_vi < UL_ELP_NVOICE) {
            uint32_t vph = ul_lfo_vph[t_i][t->m_vi][1];
            uint8_t wv = lfo2_cfg[t_i].p[L2_WAVE];
            if (ul_lfo_vdly_rem[t_i][t->m_vi][1] > 0u) {
                v2 = 0;
            } else if (wv == 1u) v2 = ul_osc_tri_blamp(vph, 0u);
            else if (wv == 2u) v2 = (int32_t)(vph >> 16) - 32768;
            else if (wv == 3u) v2 = vph < 0x80000000u ? 32767 : -32767;
            else v2 = osc_sine(vph);
        } else {
            v2 = lfo2_is_uni(ti) ? clamp(ls2->val * 2 - 32768, -32767, 32767) : ls2->val;
        }
        v2 = mulq15(v2, ls2->fade);
        return (ul_smat_has[t_i] & 4u) && ul_smat_ldep2[t_i] < 32767 ? mulq15(v2, ul_smat_ldep2[t_i]) : v2;
    }
    case SM_SRC_SH2:     return lfo2_sh_of(ti);
    case SM_SRC_SLEW2:   return lfo2_slew_of(ti);
    case SM_SRC_CYC:     return t->v[t->m_vi].active ? duell_cycle_value((track_t *)t, (voice_t *)&t->v[t->m_vi]) : 0;
    case SM_SRC_ENV2:    return sk_m_env2[ti];
    case SM_SRC_POLY_AT: return (int32_t)ul_v_poly_at[ti][t->m_vi % NVOICE] * 258;
    case SM_SRC_SLIDE:   return clamp(((int32_t)ul_v_cc74[ti][t->m_vi % NVOICE] - 64) * 512, -32767, 32767);
    case SM_SRC_DRIFT:   return ts_rt.drift_a[ti];
    case SM_SRC_TIDE1:   return ts_organic_out(ti, 0u);
    case SM_SRC_TIDE2:   return ts_organic_out(ti, 1u);
    case SM_SRC_TIDE3:   return ts_organic_out(ti, 2u);
    case SM_SRC_EOC:     return ts_rt.eoc_cnt[ti] ? 32767 : 0;
    case SM_SRC_ENERGY:  return ts_rt.energy_q15;
    case SM_SRC_BUSA:    return ts_rt.bus_val[0];
    case SM_SRC_BUSB:    return ts_rt.bus_val[1];
    case SM_SRC_GATE:    return (ts_run[ti].gate_on || t->seq_n || t->arp_note) ? 32767 : 0;
    case SM_SRC_NOTE:    return ts_run[ti].last_note ? mod_key(ts_run[ti].last_note) : 0;
    case SM_SRC_CV:      return (int32_t)ts_run[ti].cv_q7 * 258;
    case SM_SRC_MSEG:    return ul_mseg_val_of(ti, t->m_vi);
    case SM_SRC_ENVF:    return clamp((int32_t)ul_envfol_q15[ti], 0, 32767);
    case SM_SRC_ALT:     return (int32_t)ul_alt_voice[ti][t->m_vi % NVOICE] * 32767;
    case SM_SRC_VMOD:    return ul_l4_vmod_q15(ti, t->m_vi % NVOICE);
    case SM_SRC_SLFO:    return ul_l5_step_lfo_q15(ti, t->lfo_ph);
    case SM_SRC_KMPX1:   return ul_kmpx_q15(ti, 0u);
    case SM_SRC_KMPX2:   return ul_kmpx_q15(ti, 1u);
    case SM_SRC_FLAV:    return ul_flav_q15(ti);
    case SM_SRC_PATHX:   return ul_lfo_v100_get_pathx(ti);
    case SM_SRC_PATHY:   return ul_lfo_v100_get_pathy(ti);
    case SM_SRC_CHAOS:   return ul_lfo_v100_get_chaos(ti);
    default:
        if (s >= SM_SRC_SWARM1 && s <= SM_SRC_SWARM8)
            return ts_organic_out(ti, 3u + (s - SM_SRC_SWARM1));
        if (s >= SM_SRC_MAC1 && s <= SM_SRC_MAC5)
            return clamp((int32_t)ul_mac_v[ti][s - SM_SRC_MAC1] * 327, -32767, 32767);
        if (s >= SM_SRC_MAC6 && s <= SM_SRC_MAC8)
            return clamp((int32_t)ul_mac_v[ti][5u + (s - SM_SRC_MAC6)] * 327, -32767, 32767);
        if (s >= SM_SRC_ML1 && s <= SM_SRC_ML4)
            return ul_mlane_val_of(ti, s - SM_SRC_ML1);
        if (s >= SM_SRC_PADX && s <= SM_SRC_PADZ)
            return ul_xyz_cur[ti][s - SM_SRC_PADX];
        (void)lfo;
        return 0;
    }
}

static int32_t sm_read_voice_src(const track_t *t, const voice_t *v, uint32_t ti, uint32_t vi, uint32_t s, int32_t envq15)
{
    switch (s) {
    case SM_SRC_ENV:     return envq15;
    case SM_SRC_VEL:     return (int32_t)v->mvel * 258;
    case SM_SRC_KEY:     return mod_key(v->note);
    case SM_SRC_CYC:     return duell_cycle_value((track_t *)t, (voice_t *)v);
    case SM_SRC_ENV2:    return sk_v_env2[ti][vi] >> 9;
    case SM_SRC_POLY_AT: return (int32_t)ul_v_poly_at[ti][vi] * 258;
    case SM_SRC_SLIDE:   return clamp(((int32_t)ul_v_cc74[ti][vi] - 64) * 512, -32767, 32767);
    case SM_SRC_MSEG:    return ul_mseg_val_of(ti, vi);
    case SM_SRC_ALT:     return (int32_t)ul_alt_voice[ti][vi] * 32767;
    case SM_SRC_VMOD:    return ul_l4_vmod_q15(ti, vi);
    default:             return v->mrnd;
    }
}

static int sm_dst_self_idx(uint32_t d);
static void ul_smat_refresh_flags(uint32_t ti)
{
    uint32_t i;
    uint8_t f = 0u;
    uint8_t self_tgt[UL_SMAT_SLOTS];
    ti %= NTRK;
    memset(self_tgt, 0, sizeof self_tgt);
    for (i = 0; i < UL_SMAT_SLOTS; i++) {
        const ul_smod_slot_t *sl = &ul_smat[ti][i];
        int sidx;
        if (!sl->src || !sl->dst || (sl->flags & SM_FLG_BYPASS) || (!sl->amt && !sl->scale_vca)) continue;
        sidx = sm_dst_self_idx(sl->dst);
        if (sidx >= 0 && !sl->scale_vca)
            self_tgt[(uint32_t)sidx] = 1u;
    }
    for (i = 0; i < UL_SMAT_SLOTS; i++) {
        const ul_smod_slot_t *sl = &ul_smat[ti][i];
        if (!sl->src || !sl->dst || (sl->flags & SM_FLG_BYPASS) || (!sl->amt && !sl->scale_vca && !self_tgt[i])) continue;
        f |= 1u;
        if (sl->dst >= SM_DST_PITCH && sl->dst <= SM_DST_AMP) f |= 2u;
        else if (sl->dst == SM_DST_VEL) f |= 8u;
        else f |= 4u;
    }
    const ul_xyz_trk_t *xc = &ul_xyz_cfg[ti];
    for (i = 0u; i < 3u; i++) {
        uint8_t zd = i == 0u ? xc->x_dst : (i == 1u ? xc->y_dst : xc->z_dst);
        int8_t  za = i == 0u ? xc->x_amt : (i == 1u ? xc->y_amt : xc->z_amt);
        if (!zd || !za) continue;
        f |= 1u;
        if (zd >= SM_DST_PITCH && zd <= SM_DST_AMP) f |= 2u;
        else if (zd == SM_DST_VEL) f |= 8u;
        else f |= 4u;
    }
    ul_smat_has[ti] = f;
}

static int32_t ul_smat_fast_assign(uint32_t ti, uint32_t src, uint32_t dst, int32_t amt)
{
    uint32_t i;
    int32_t free_idx = -1;
    ti %= NTRK;
    if (!src || src >= SM_SRC_N || !dst || dst >= SM_DST_N)
        return -1;
    amt = clamp(amt, -100, 100);
    for (i = 0; i < UL_SMAT_SLOTS; i++) {
        ul_smod_slot_t *sl = &ul_smat[ti][i];
        if (sl->src == src && sl->dst == dst) {
            sl->amt = (int8_t)amt;
            sl->flags &= (uint8_t)~SM_FLG_BYPASS;
            ul_smat_ui_slot[ti] = (uint8_t)i;
            ul_smat_refresh_flags(ti);
            return (int32_t)i;
        }
        if (free_idx < 0 && (!sl->src || !sl->dst))
            free_idx = (int32_t)i;
    }
    if (free_idx < 0)
        return -1;
    {
        ul_smod_slot_t *sl = &ul_smat[ti][(uint32_t)free_idx];
        sl->src = (uint8_t)src;
        sl->dst = (uint8_t)dst;
        sl->amt = (int8_t)amt;
        sl->curve = SM_CRV_LIN;
        sl->pol = SM_POL_BI;
        sl->scale_vca = 0u;
        sl->flags = 0u;
        sl->ctrl_src = 0u;
        sl->ctrl_amt = 0;
        ul_smat_ui_slot[ti] = (uint8_t)free_idx;
        ul_smat_refresh_flags(ti);
    }
    return free_idx;
}

static int ul_smat_toggle_active(uint32_t ti, uint32_t slot)
{
    ti %= NTRK;
    slot %= UL_SMAT_SLOTS;
    ul_smat[ti][slot].flags ^= SM_FLG_BYPASS;
    ul_smat_refresh_flags(ti);
    return (ul_smat[ti][slot].flags & SM_FLG_BYPASS) == 0u;
}

static int32_t sm_gain_q15(uint8_t pol, int is_bip, int32_t raw_q15, int32_t amt_100)
{
    int32_t u = (pol == SM_POL_BI && is_bip) ? ((raw_q15 + 32768) >> 1) : clamp(raw_q15, 0, 32767);
    int32_t a64 = (amt_100 * 64) / 100;
    return clamp(32767 - (a64 > 0 ? (((32767 - u) * a64) >> 6) : ((u * -a64) >> 6)), 0, 32767);
}

static int32_t sm_ctrl_scale_q15(uint32_t ctrl_src, int32_t raw_q15, int32_t ctrl_amt)
{
    int is_bip = sm_src_is_bipolar(ctrl_src);
    return sm_gain_q15(is_bip ? SM_POL_BI : SM_POL_UNI, is_bip, raw_q15, clamp(ctrl_amt, -100, 100));
}

/* Backup buffers in .pool for safe per-block restoration (CPU2-safe by track index) */
static int16_t       sm_bak_p[NTRK][UL_SMAT_SLOTS] __attribute__((section(".pool")));
static uint8_t       sm_bak_id[NTRK][UL_SMAT_SLOTS] __attribute__((section(".pool")));
static uint8_t       sm_bak_n[NTRK];
static ul_duell_trk_t sm_duell_bak[NTRK] __attribute__((section(".pool")));
static ul_ins2_cfg_t  sm_ins2_bak[NTRK] __attribute__((section(".pool")));
static uint8_t        sm_l2rate_bak[NTRK] __attribute__((section(".pool")));
static ul_ar_trk_t    sm_ar_bak[NTRK] __attribute__((section(".pool")));
static uint8_t        sm_mseg_rate_bak[NTRK];
static ul_dual_trk_t  sm_dual_bak[NTRK] __attribute__((section(".pool")));
static ul_voc_trk_t   sm_voc_bak[NTRK] __attribute__((section(".pool")));
static ul_ins2_cfg_t  sm_ins3_bak[NTRK] __attribute__((section(".pool")));
static ul_arp_cfg_t   sm_arp_bak[NTRK] __attribute__((section(".pool")));
static uint16_t       sm_extra_bak[NTRK];

static uint32_t sm_dst_to_pid(uint32_t d)
{
    switch (d) {
    case SM_DST_SLFO_RTE: return P_LRATE;
    case SM_DST_PAN:      return P_PAN;
    case SM_DST_LEVEL:    return P_LEVEL;
    case SM_DST_DIST:     return P_DIST;
    case SM_DST_CHO:      return P_CHOR;
    case SM_DST_DLY:      return P_DLY;
    case SM_DST_REV:      return P_REV;
    case SM_DST_LFO1_RTE: return P_LRATE;
    case SM_DST_LFO1_VIB: return P_LD_PIT;
    case SM_DST_ATK:      return P_ATK;
    case SM_DST_DEC:      return P_DEC;
    case SM_DST_SUS:      return P_SUS;
    case SM_DST_REL:      return P_REL;
    case SM_DST_INS1_A:   return P_IA;
    case SM_DST_INS1_B:   return P_IB;
    case SM_DST_INS1_C:   return P_IC;
    case SM_DST_INS1_MIX: return P_IMIX;
    default:
        if (d >= SM_DST_E1 && d <= SM_DST_E8) return P_E0 + (d - SM_DST_E1);
        return 0xFFu;
    }
}

static void sm_apply_ins_fields(ul_ins2_cfg_t *c, uint32_t sub, int32_t o)
{
    int32_t d = (o * 127) >> 15;
    if (sub == 0u)      c->a   = (uint8_t)clamp((int32_t)c->a + d, 0, 127);
    else if (sub == 1u) c->b   = (uint8_t)clamp((int32_t)c->b + d, 0, 127);
    else if (sub == 2u) c->c   = (uint8_t)clamp((int32_t)c->c + d, 0, 127);
    else                c->mix = (uint8_t)clamp((int32_t)c->mix + d, 0, 127);
}

static void sm_apply_block_dest(track_t *t, uint32_t ti, uint8_t dst, uint8_t pol, int is_bip, int32_t sx, int32_t o, int32_t a)
{
    uint32_t j, pid;
    if (dst == SM_DST_LFO1_DEP) {
        ul_smat_ldep1[ti] = mulq15(ul_smat_ldep1[ti], sm_gain_q15(pol, is_bip, sx, a));
        return;
    }
    if (dst == SM_DST_LFO2_DEP) {
        ul_smat_ldep2[ti] = mulq15(ul_smat_ldep2[ti], sm_gain_q15(pol, is_bip, sx, a));
        return;
    }
    if (dst == SM_DST_CUT2) {
        ul_f2_mod_cut[ti] = (int16_t)clamp((int32_t)ul_f2_mod_cut[ti] + (o >> 1), -(127 << 8), (127 << 8));
        return;
    }
    if (dst == SM_DST_RES2) {
        ul_f2_mod_res[ti] = (int16_t)clamp((int32_t)ul_f2_mod_res[ti] + ((o * 127) >> 15), -127, 127);
        return;
    }
    if (dst == SM_DST_MRPH) {
        ul_mac_block_mrph[ti] = (int8_t)clamp((int32_t)ul_mac_block_mrph[ti] + ((o * 100) >> 15), -100, 100);
        return;
    }
    if (dst == SM_DST_BLEND2 || (dst >= SM_DST_SUB_LVL && dst <= SM_DST_CYC_FALL)) {
        if (!(sm_extra_bak[ti] & 1u)) { sm_duell_bak[ti] = ul_ext.duell[ti]; sm_extra_bak[ti] |= 1u; }
        if (dst == SM_DST_BLEND2)   ul_ext.duell[ti].f2_blend     = (int8_t)clamp((int32_t)ul_ext.duell[ti].f2_blend + ((o * 127) >> 15), -64, 63);
        if (dst == SM_DST_SUB_LVL)  ul_ext.duell[ti].sub_lvl      = (uint8_t)clamp((int32_t)ul_ext.duell[ti].sub_lvl + ((o * 127) >> 15), 0, 127);
        if (dst == SM_DST_SUB_HARM) ul_ext.duell[ti].sub_harm     = (uint8_t)clamp((int32_t)ul_ext.duell[ti].sub_harm + ((o * 127) >> 15), 0, 127);
        if (dst == SM_DST_DRIFT)    ul_ext.duell[ti].drift        = (uint8_t)clamp((int32_t)ul_ext.duell[ti].drift + ((o * 100) >> 15), 0, 100);
        if (dst == SM_DST_CYC_RISE) ul_ext.duell[ti].cyc_rise_off = (int8_t)clamp((int32_t)ul_ext.duell[ti].cyc_rise_off + ((o * 64) >> 15), -64, 63);
        if (dst == SM_DST_CYC_FALL) ul_ext.duell[ti].cyc_fall_off = (int8_t)clamp((int32_t)ul_ext.duell[ti].cyc_fall_off + ((o * 64) >> 15), -64, 63);
        return;
    }
    if (dst >= SM_DST_INS2_A && dst <= SM_DST_INS2_MIX) {
        if (!(sm_extra_bak[ti] & 2u)) { sm_ins2_bak[ti] = ul_ext.ins2[ti]; sm_extra_bak[ti] |= 2u; }
        sm_apply_ins_fields(&ul_ext.ins2[ti], (uint32_t)(dst - SM_DST_INS2_A), o);
        return;
    }
    if (dst >= SM_DST_INS3_A && dst <= SM_DST_INS3_MIX) {
        if (!(sm_extra_bak[ti] & 128u)) { sm_ins3_bak[ti] = ul_ins3[ti]; sm_extra_bak[ti] |= 128u; }
        sm_apply_ins_fields(&ul_ins3[ti], (uint32_t)(dst - SM_DST_INS3_A), o);
        return;
    }
    if (dst == SM_DST_LFO2_RTE) {
        if (!(sm_extra_bak[ti] & 4u)) { sm_l2rate_bak[ti] = lfo2_cfg[ti].p[L2_RATE]; sm_extra_bak[ti] |= 4u; }
        lfo2_cfg[ti].p[L2_RATE] = (uint8_t)clamp((int32_t)lfo2_cfg[ti].p[L2_RATE] + ((o * 127) >> 15), 0, 127);
        return;
    }
    if (dst >= SM_DST_FM_AMT && dst <= SM_DST_TIDE_SMT) {
        if (!(sm_extra_bak[ti] & 8u)) { sm_ar_bak[ti] = ul_ar_cfg[ti]; sm_extra_bak[ti] |= 8u; }
        if (dst == SM_DST_FM_AMT)   ul_ar_cfg[ti].fm_amt    = (int8_t)clamp((int32_t)ul_ar_cfg[ti].fm_amt + ((o * 100) >> 15), -100, 100);
        if (dst == SM_DST_FOLD)     ul_ar_cfg[ti].fold_amt  = (uint8_t)clamp((int32_t)ul_ar_cfg[ti].fold_amt + ((o * 100) >> 15), 0, 100);
        if (dst == SM_DST_RING)     ul_ar_cfg[ti].ring_amt  = (uint8_t)clamp((int32_t)ul_ar_cfg[ti].ring_amt + ((o * 100) >> 15), 0, 100);
        if (dst == SM_DST_TIDE_SHP) ul_ar_cfg[ti].t2_shape  = (uint8_t)clamp((int32_t)ul_ar_cfg[ti].t2_shape + ((o * 100) >> 15), 0, 100);
        if (dst == SM_DST_TIDE_SMT) ul_ar_cfg[ti].t2_smooth = (uint8_t)clamp((int32_t)ul_ar_cfg[ti].t2_smooth + ((o * 100) >> 15), 0, 100);
        return;
    }
    if (dst == SM_DST_SPICE) {
        ul_spice_mod_off[ti] = (int8_t)clamp((int32_t)ul_spice_mod_off[ti] + ((o * 100) >> 15), -100, 100);
        return;
    }
    if (dst == SM_DST_MSEG_RTE) {
        if (!(sm_extra_bak[ti] & 16u)) { sm_mseg_rate_bak[ti] = ul_mseg_cfg[ti].rate; sm_extra_bak[ti] |= 16u; }
        ul_mseg_cfg[ti].rate = (uint8_t)clamp((int32_t)ul_mseg_cfg[ti].rate + ((o * 127) >> 15), 1, 127);
        return;
    }
    if (dst >= SM_DST_EB_MIX && dst <= SM_DST_EB_COAR) {
        if (!(sm_extra_bak[ti] & 32u)) { sm_dual_bak[ti] = ul_dual_cfg[ti]; sm_extra_bak[ti] |= 32u; }
        if (dst == SM_DST_EB_MIX)  ul_dual_cfg[ti].mix    = (uint8_t)clamp((int32_t)ul_dual_cfg[ti].mix + ((o * 100) >> 15), 0, 100);
        if (dst == SM_DST_EB_SHP)  ul_dual_cfg[ti].shape  = (uint8_t)clamp((int32_t)ul_dual_cfg[ti].shape + ((o * 100) >> 15), 0, 100);
        if (dst == SM_DST_EB_XMOD) ul_dual_cfg[ti].xmod   = (uint8_t)clamp((int32_t)ul_dual_cfg[ti].xmod + ((o * 100) >> 15), 0, 100);
        if (dst == SM_DST_EB_COAR) ul_dual_cfg[ti].coarse = (int8_t)clamp((int32_t)ul_dual_cfg[ti].coarse + ((o * 24) >> 15), -24, 24);
        return;
    }
    if (dst >= SM_DST_VOC_MIX && dst <= SM_DST_VOC_REL) {
        if (!(sm_extra_bak[ti] & 64u)) { sm_voc_bak[ti] = ul_voc_cfg[ti]; sm_extra_bak[ti] |= 64u; }
        if (dst == SM_DST_VOC_MIX) ul_voc_cfg[ti].mix     = (uint8_t)clamp((int32_t)ul_voc_cfg[ti].mix + ((o * 100) >> 15), 0, 100);
        if (dst == SM_DST_VOC_FRM) ul_voc_cfg[ti].formant = (int8_t)clamp((int32_t)ul_voc_cfg[ti].formant + ((o * 50) >> 15), -50, 50);
        if (dst == SM_DST_VOC_REL) ul_voc_cfg[ti].release = (uint8_t)clamp((int32_t)ul_voc_cfg[ti].release + ((o * 100) >> 15), 0, 100);
        return;
    }
    if (dst == SM_DST_ARP_ENT || dst == SM_DST_ARP_OFF) {
        if (!(sm_extra_bak[ti] & 256u)) { sm_arp_bak[ti] = ul_arp_cfg[ti]; sm_extra_bak[ti] |= 256u; }
        if (dst == SM_DST_ARP_ENT) ul_arp_cfg[ti].entropy = (uint8_t)clamp((int32_t)ul_arp_cfg[ti].entropy + ((o * 100) >> 15), 0, 100);
        if (dst == SM_DST_ARP_OFF) ul_arp_cfg[ti].step_off = (int8_t)clamp((int32_t)ul_arp_cfg[ti].step_off + ((o * 16) >> 15), -16, 16);
        return;
    }
    if (dst == SM_DST_KMPX_MRP) {
        ul_kmpx_mrp_off[ti] = (int8_t)clamp((int32_t)ul_kmpx_mrp_off[ti] + ((o * 100) >> 15), -100, 100);
        return;
    }
    if (dst == SM_DST_KMPX_ENT) {
        ul_kmpx_ent_off[ti] = (int8_t)clamp((int32_t)ul_kmpx_ent_off[ti] + ((o * 100) >> 15), -100, 100);
        return;
    }
    if (dst == SM_DST_FLAV) {
        ul_flav_mod_off[ti] = (int8_t)clamp((int32_t)ul_flav_mod_off[ti] + ((o * 100) >> 15), -100, 100);
        return;
    }
    if (dst == SM_DST_SCENE_MORPH) {
        ul_scene_morph.smat_bias_trk[ti] += (float)o * (1.0f / 32768.0f);
        return;
    }
    if (dst == SM_DST_WSCAN) {
        ul_smat_wscan_off[ti] += (float)o * (1.0f / 32768.0f);
        return;
    }
    if (dst == SM_DST_TUBE) {
        ul_smat_tube_off[ti] += (float)o * (1.0f / 32768.0f);
        return;
    }
    if (dst == SM_DST_FEM) {
        ul_smat_fem_off[ti] += (float)o * (1.0f / 32768.0f);
        return;
    }
    if (dst == SM_DST_XMORPH) {
        ul_smat_xmorph_off[ti] += (float)o * (1.0f / 32768.0f);
        return;
    }
    if (dst == SM_DST_SPAT_AZ) {
        ul_smat_spataz_off[ti] += (float)o * (1.0f / 32768.0f);
        return;
    }
    if (dst == SM_DST_SCMP) {
        if (t->p[P_ITYPE] == IT_SCMP) {
            pid = P_IB;
        } else if (ul_ins3[ti].type == IT_SCMP) {
            if (!(sm_extra_bak[ti] & 128u)) { sm_ins3_bak[ti] = ul_ins3[ti]; sm_extra_bak[ti] |= 128u; }
            sm_apply_ins_fields(&ul_ins3[ti], 1u, o);
            return;
        } else {
            if (!(sm_extra_bak[ti] & 2u)) { sm_ins2_bak[ti] = ul_ext.ins2[ti]; sm_extra_bak[ti] |= 2u; }
            sm_apply_ins_fields(&ul_ext.ins2[ti], 1u, o);
            return;
        }
    } else {
        pid = sm_dst_to_pid(dst);
    }
    if (pid < P_COUNT) {
        const param_desc_t *pd = pid >= P_E0 ? &ENGINES[t->engine]->edit[pid - P_E0] : &TP[pid];
        if (pd->max <= pd->min) return;
        for (j = 0; j < sm_bak_n[ti] && sm_bak_id[ti][j] != pid; j++) ;
        if (j == sm_bak_n[ti] && j < UL_SMAT_SLOTS) {
            sm_bak_id[ti][j] = (uint8_t)pid;
            sm_bak_p[ti][j] = t->p[pid];
            sm_bak_n[ti]++;
        } else if (j >= UL_SMAT_SLOTS) {
            return; /* never mutate without backup */
        }
        int32_t rng = pd->max - pd->min;
        t->p[pid] = (int16_t)clamp((int32_t)t->p[pid] + ((o * rng) >> 15), pd->min, pd->max);
    }
}

static int sm_dst_self_idx(uint32_t d)
{
    if (d >= SM_DST_M1_AMT && d <= SM_DST_M24_AMT)
        return (int)(d - SM_DST_M1_AMT);
    if (d >= SM_DST_M25_AMT && d <= SM_DST_M40_AMT)
        return (int)(24u + (d - SM_DST_M25_AMT));
    return -1;
}

static void ul_smat_block_begin(track_t *t, uint32_t ti)
{
    uint32_t i;
    static int32_t raw_blk[NTRK][UL_SMAT_SLOTS] __attribute__((section(".pool")));
    static int32_t vca_q12[NTRK][UL_SMAT_SLOTS] __attribute__((section(".pool")));
    ti %= NTRK;
    ul_mlane_block_tick(ti);
    ul_xyz_block_tick(ti);
    ul_spice_mod_off[ti] = 0;
    ul_kmpx_mrp_off[ti] = 0;
    ul_kmpx_ent_off[ti] = 0;
    ul_flav_mod_off[ti] = 0;
    ul_scene_morph.smat_bias_trk[ti] = 0.0f;
    ul_smat_wscan_off[ti] = 0.0f;
    ul_smat_tube_off[ti] = 0.0f;
    ul_smat_fem_off[ti] = 0.0f;
    ul_smat_xmorph_off[ti] = 0.0f;
    ul_smat_spataz_off[ti] = 0.0f;
    sm_bak_n[ti] = 0u;
    sm_extra_bak[ti] = 0u;
    ul_smat_ldep1[ti] = 32767;
    ul_smat_ldep2[ti] = 32767;
    if (!(ul_smat_has[ti] & 1u)) return;
    if (!sk_env2_active(t)) {
        int need_e2 = 0;
        for (i = 0; i < UL_SMAT_SLOTS; i++) {
            const ul_smod_slot_t *sl = &ul_smat[ti][i];
            if (!sl->src || !sl->dst || (sl->flags & SM_FLG_BYPASS)) continue;
            if (sl->src == SM_SRC_ENV2 || sl->ctrl_src == SM_SRC_ENV2 || ul_smat_via[ti][i] == SM_SRC_ENV2) { need_e2 = 1; break; }
        }
        if (need_e2) {
            sk_m_env2[ti] = 0;
            for (i = 0; i < NVOICE; i++) {
                if (t->v[i].active) {
                    int32_t e2q = env2_tick(ti, i, &ul_ext.sk[ti]);
                    if (i == t->m_vi) sk_m_env2[ti] = e2q;
                }
            }
        }
    }

    for (i = 0; i < UL_SMAT_SLOTS; i++) {
        const ul_smod_slot_t *sl = &ul_smat[ti][i];
        ul_smat_eff_amt[ti][i] = sl->amt;
        vca_q12[ti][i] = 4096;
        if (!sl->src || !sl->dst || (sl->flags & SM_FLG_BYPASS)) {
            raw_blk[ti][i] = 0;
            ul_smat_out[ti][i] = 0;
            continue;
        }
        int32_t rv = sm_read_block_src(t, ti, sl->src);
        raw_blk[ti][i] = sm_shape_val(rv, sl->curve, sl->pol, sm_src_is_bipolar(sl->src));
    }

    /* Self-Modulation pass: M1..M40 AMT modifiers (additive or VCA) */
    for (i = 0; i < UL_SMAT_SLOTS; i++) {
        const ul_smod_slot_t *sl = &ul_smat[ti][i];
        int self = sm_dst_self_idx(sl->dst);
        if (!sl->src || (sl->flags & SM_FLG_BYPASS) || self < 0) continue;
        uint32_t tgt = (uint32_t)self;
        int32_t mv = (raw_blk[ti][i] * sl->amt) / 32767;
        if (sl->ctrl_src && sl->ctrl_src < SM_SRC_N && !sm_src_is_voice(sl->ctrl_src)) {
            int32_t cv = sm_read_block_src(t, ti, sl->ctrl_src);
            int32_t sc = sm_ctrl_scale_q15(sl->ctrl_src, cv, sl->ctrl_amt);
            mv = (mv * sc + (mv >= 0 ? 16383 : -16383)) / 32767;
        }
        if (sl->scale_vca) {
            int32_t sc = 4096 + (mv * 4096) / 100;
            vca_q12[ti][tgt] = (vca_q12[ti][tgt] * (sc < 0 ? 0 : sc)) >> 12;
        } else {
            ul_smat_eff_amt[ti][tgt] = clamp(ul_smat_eff_amt[ti][tgt] + mv, -100, 100);
        }
    }
    for (i = 0; i < UL_SMAT_SLOTS; i++) {
        const ul_smod_slot_t *sl = &ul_smat[ti][i];
        ul_smat_eff_amt[ti][i] = clamp((ul_smat_eff_amt[ti][i] * vca_q12[ti][i]) >> 12, -100, 100);
        if (sl->ctrl_src && sl->ctrl_src < SM_SRC_N && !(sl->flags & SM_FLG_BYPASS) && !sm_src_is_voice(sl->ctrl_src)) {
            int32_t cv = sm_read_block_src(t, ti, sl->ctrl_src);
            int32_t sc = sm_ctrl_scale_q15(sl->ctrl_src, cv, sl->ctrl_amt);
            int32_t ea = ul_smat_eff_amt[ti][i];
            ul_smat_eff_amt[ti][i] = clamp((ea * sc + (ea >= 0 ? 16383 : -16383)) / 32767, -100, 100);
        }
        /* v5.28 SMAT 40 VIA secondary depth modulator (0 = OFF / 1.0x) */
        {
            uint8_t via = ul_smat_via[ti][i];
            if (via && via < SM_SRC_N && !(sl->flags & SM_FLG_BYPASS) && !sm_src_is_voice(via)) {
                int32_t vv = sm_read_block_src(t, ti, via);
                int32_t vs = sm_src_is_bipolar(via) ? ((vv + 32768) >> 1) : clamp(vv, 0, 32767);
                int32_t ea = ul_smat_eff_amt[ti][i];
                ul_smat_eff_amt[ti][i] = clamp((ea * vs + (ea >= 0 ? 16383 : -16383)) / 32767, -100, 100);
            }
        }
        int32_t target_out = clamp((raw_blk[ti][i] * ul_smat_eff_amt[ti][i]) / 100, -32767, 32767);
        uint8_t slew_v = ul_smat_slew[ti][i];
        if (slew_v > 0u) {
            int32_t shift = 1 + (slew_v >> 4); /* 1..8 -> smooth lag across blocks */
            int32_t prev = ul_smat_sm[ti][i];
            int32_t step = (target_out - prev) >> shift;
            if (!step && target_out != prev) step = (target_out > prev) ? 1 : -1;
            prev += step;
            ul_smat_sm[ti][i] = prev;
            target_out = prev;
        } else {
            ul_smat_sm[ti][i] = target_out;
        }
        ul_smat_out[ti][i] = (int16_t)target_out;
    }

    /* Apply block destinations (40 Super-Matrix slots + 3 XYZ direct routes) */
    ul_sm_lfo2_rate_d[ti] = 0;
    ul_sm_arp_ent_d[ti] = 0;
    ul_sm_arp_off_d[ti] = 0;
    for (i = 0; i < UL_SMAT_SLOTS; i++) {
        const ul_smod_slot_t *sl = &ul_smat[ti][i];
        int32_t a = ul_smat_eff_amt[ti][i], sx = raw_blk[ti][i], o = ul_smat_out[ti][i];
        if (!sl->src || !sl->dst || (sl->flags & SM_FLG_BYPASS) || (!a && !sl->scale_vca)) continue;
        if (sl->dst == SM_DST_LFO2_RTE) {
            ul_sm_lfo2_rate_d[ti] = (int8_t)clamp((int32_t)ul_sm_lfo2_rate_d[ti] + ((o * 64) >> 15), -64, 63);
        } else if (sl->dst == SM_DST_ARP_ENT) {
            ul_sm_arp_ent_d[ti] = (int8_t)clamp((int32_t)ul_sm_arp_ent_d[ti] + ((o * 64) >> 15), -64, 63);
        } else if (sl->dst == SM_DST_ARP_OFF) {
            ul_sm_arp_off_d[ti] = (int8_t)clamp((int32_t)ul_sm_arp_off_d[ti] + ((o * 16) >> 15), -16, 16);
        }
        if (sl->dst >= SM_DST_PITCH && sl->dst <= SM_DST_AMP) continue;
        if (sm_dst_self_idx(sl->dst) >= 0) continue;
        if (sl->dst == SM_DST_VEL) continue;
        sm_apply_block_dest(t, ti, sl->dst, sl->pol, sm_src_is_bipolar(sl->src), sx, o, a);
    }
    const ul_xyz_trk_t *xc = &ul_xyz_cfg[ti];
    for (i = 0u; i < 3u; i++) {
        uint8_t zd = i == 0u ? xc->x_dst : (i == 1u ? xc->y_dst : xc->z_dst);
        int8_t  za = i == 0u ? xc->x_amt : (i == 1u ? xc->y_amt : xc->z_amt);
        int32_t xs = ul_xyz_cur[ti][i];
        if (!zd || !za) continue;
        if (zd >= SM_DST_PITCH && zd <= SM_DST_AMP) continue;
        if (sm_dst_self_idx(zd) >= 0) continue;
        if (zd == SM_DST_VEL) continue;
        sm_apply_block_dest(t, ti, zd, i < 2u ? SM_POL_BI : SM_POL_UNI, i < 2u, xs, (xs * za) / 100, za);
    }
}

static void ul_smat_block_end(track_t *t, uint32_t ti)
{
    uint32_t j;
    ti %= NTRK;
    for (j = 0; j < sm_bak_n[ti]; j++)
        t->p[sm_bak_id[ti][j]] = sm_bak_p[ti][j];
    sm_bak_n[ti] = 0u;
    if (sm_extra_bak[ti] & 1u) ul_ext.duell[ti] = sm_duell_bak[ti];
    if (sm_extra_bak[ti] & 2u) ul_ext.ins2[ti]  = sm_ins2_bak[ti];
    if (sm_extra_bak[ti] & 4u) lfo2_cfg[ti].p[L2_RATE] = sm_l2rate_bak[ti];
    if (sm_extra_bak[ti] & 8u) ul_ar_cfg[ti] = sm_ar_bak[ti];
    if (sm_extra_bak[ti] & 16u) ul_mseg_cfg[ti].rate = sm_mseg_rate_bak[ti];
    if (sm_extra_bak[ti] & 32u) ul_dual_cfg[ti] = sm_dual_bak[ti];
    if (sm_extra_bak[ti] & 64u) ul_voc_cfg[ti] = sm_voc_bak[ti];
    if (sm_extra_bak[ti] & 128u) ul_ins3[ti] = sm_ins3_bak[ti];
    if (sm_extra_bak[ti] & 256u) ul_arp_cfg[ti] = sm_arp_bak[ti];
    sm_extra_bak[ti] = 0u;
}

static void sm_apply_voice_dest(uint8_t dst, uint8_t pol, int is_bip, int32_t sx, int32_t o, int32_t a,
                                int32_t *pit, int32_t *cut, int32_t *shp, int32_t *gain)
{
    if (dst == SM_DST_PITCH)    *pit += (o * 192) >> 15;
    else if (dst == SM_DST_CUT) *cut += o >> 1;
    else if (dst == SM_DST_SHP) *shp += o >> 1;
    else if (dst == SM_DST_AMP) *gain = mulq15(*gain, sm_gain_q15(pol, is_bip, sx, a));
}

static void ul_smat_voice(const track_t *t, const voice_t *v, int32_t *pit, int32_t *cut, int32_t *shp, int32_t *gain, int32_t envq15)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK, vi = (uint32_t)(v - t->v) % NVOICE, i;
    if (!(ul_smat_has[ti] & 2u)) return;
    for (i = 0; i < UL_SMAT_SLOTS; i++) {
        const ul_smod_slot_t *sl = &ul_smat[ti][i];
        int32_t a = ul_smat_eff_amt[ti][i];
        int ctrl_v = 0;
        if (!sl->src || !sl->dst || (sl->flags & SM_FLG_BYPASS) || !a) continue;
        if (sl->dst < SM_DST_PITCH || sl->dst > SM_DST_AMP) continue;
        {
            uint8_t klo = ul_smat_key_lo[ti][i], khi = ul_smat_key_hi[ti][i];
            if ((klo > 0u || khi > 0u) && (v->note < klo || v->note > (khi ? khi : 127u)))
                continue;
        }

        if (sl->ctrl_src && sl->ctrl_src < SM_SRC_N && sm_src_is_voice(sl->ctrl_src)) {
            int32_t cv = sm_read_voice_src(t, v, ti, vi, sl->ctrl_src, envq15);
            int32_t sc = sm_ctrl_scale_q15(sl->ctrl_src, cv, sl->ctrl_amt);
            a = (a * sc + (a >= 0 ? 16383 : -16383)) / 32767;
            if (!a) continue;
            ctrl_v = 1;
        }
        {
            uint8_t via = ul_smat_via[ti][i];
            if (via && via < SM_SRC_N && sm_src_is_voice(via)) {
                int32_t vv = sm_read_voice_src(t, v, ti, vi, via, envq15);
                int32_t vs = sm_src_is_bipolar(via) ? ((vv + 32768) >> 1) : clamp(vv, 0, 32767);
                a = (a * vs + (a >= 0 ? 16383 : -16383)) / 32767;
                if (!a) continue;
                ctrl_v = 1;
            }
        }

        int32_t rv, sx, o;
        if (sm_src_is_voice(sl->src)) {
            rv = sm_read_voice_src(t, v, ti, vi, sl->src, envq15);
            sx = sm_shape_val(rv, sl->curve, sl->pol, sm_src_is_bipolar(sl->src));
            o = (sx * a) / 100;
        } else {
            sx = sm_read_block_src(t, ti, sl->src);
            sx = sm_shape_val(sx, sl->curve, sl->pol, sm_src_is_bipolar(sl->src));
            o = ctrl_v ? ((sx * a) / 100) : ul_smat_out[ti][i];
        }
        sm_apply_voice_dest(sl->dst, sl->pol, sm_src_is_bipolar(sl->src), sx, o, a, pit, cut, shp, gain);
    }
    const ul_xyz_trk_t *xc = &ul_xyz_cfg[ti];
    for (i = 0u; i < 3u; i++) {
        uint8_t zd = i == 0u ? xc->x_dst : (i == 1u ? xc->y_dst : xc->z_dst);
        int8_t  za = i == 0u ? xc->x_amt : (i == 1u ? xc->y_amt : xc->z_amt);
        if (!zd || !za || zd < SM_DST_PITCH || zd > SM_DST_AMP) continue;
        int32_t sx = ul_xyz_cur[ti][i];
        sm_apply_voice_dest(zd, i < 2u ? SM_POL_BI : SM_POL_UNI, i < 2u, sx, (sx * za) / 100, za, pit, cut, shp, gain);
    }
}

static int32_t ul_smat_vel_off(const track_t *t, uint32_t note, uint32_t vel, int32_t rnd)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK, i;
    int32_t sum = 0;
    if (!(ul_smat_has[ti] & 8u)) return 0;
    for (i = 0; i < UL_SMAT_SLOTS; i++) {
        const ul_smod_slot_t *sl = &ul_smat[ti][i];
        int32_t a = sl->amt;
        if (!sl->src || sl->dst != SM_DST_VEL || (sl->flags & SM_FLG_BYPASS) || !a) continue;
        if (sl->ctrl_src && sl->ctrl_src < SM_SRC_N) {
            int32_t cv = (sl->ctrl_src == SM_SRC_VEL) ? (int32_t)vel * 258
                       : (sl->ctrl_src == SM_SRC_KEY) ? mod_key(note)
                       : (sl->ctrl_src == SM_SRC_RAND) ? rnd
                       : sm_read_block_src(t, ti, sl->ctrl_src);
            int32_t sc = sm_ctrl_scale_q15(sl->ctrl_src, cv, sl->ctrl_amt);
            a = (a * sc + (a >= 0 ? 16383 : -16383)) / 32767;
            if (!a) continue;
        }
        int32_t rv = (sl->src == SM_SRC_VEL) ? (int32_t)vel * 258
                   : (sl->src == SM_SRC_KEY) ? mod_key(note)
                   : (sl->src == SM_SRC_RAND) ? rnd
                   : sm_read_block_src(t, ti, sl->src);
        int32_t sx = sm_shape_val(rv, sl->curve, sl->pol, sm_src_is_bipolar(sl->src));
        sum += (((sx * a) / 100) * 127) >> 15;
    }
    return sum;
}

static void ul_smat_note_on(uint32_t ti, uint32_t vi)
{
    ti %= NTRK; vi %= NVOICE;
    ul_alt_trk[ti] ^= 1u;
    ul_alt_voice[ti][vi] = ul_alt_trk[ti] ? 1 : -1;
}

static int32_t ul_mpe_voice_bend_q8(uint32_t ti, uint32_t vi)
{
    uint8_t ch = ul_v_mch[ti % NTRK][vi % NVOICE];
    if (ch >= 16u) return 0;
    uint32_t semis = ul_mpe_ch_semi[ch] ? ul_mpe_ch_semi[ch] : (ul_mpe_cfg.bend_semi ? ul_mpe_cfg.bend_semi : 48u);
    int32_t b = ul_mpe_ch_bend[ch];
    int32_t range = (int32_t)semis * 256;
    return b * range / (b < 0 ? 8192 : 8191);
}

#endif /* UNLEASHED_UL_SMAT_C */
