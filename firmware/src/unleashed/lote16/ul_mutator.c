/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Lote 16 / Lote 3 (T3-B): Configurable Smart Mutator Engine:
 *   - 8-Group combinable bitmask (OSC, FLT, ENV, MOD, FX, ARP, DEEP, SPACE)
 *   - Intensity 5..100% + Musical Guardrails (KEEP_PLAYABLE, LOCK_PITCH, LOCK_FX)
 *   - 4-Step LIFO Undo ring + A/B Compare + Revert to origin
 *   - ED_CRV op 91 7-bit SysEx protocol handler
 */
#ifndef UL_MUTATOR_C
#define UL_MUTATOR_C

typedef struct {
    uint8_t       valid;
    uint8_t       trk;
    uint8_t       sect;
    uint8_t       eng;
    int16_t       p[P_COUNT];
    ul_duell_trk_t duell;
    ul_ins2_cfg_t ins2;
#ifdef UNLEASHED_UL_PERF6_STATE_H
    ul_ins2_cfg_t ins3;
#endif
    uint8_t       eg2_atk, eg2_dec, eg2_sus, eg2_rel;
#ifdef UNLEASHED_UL_MODSEQ_STATE_H
    ul_mseg_t     mseg;
#endif
#ifdef UNLEASHED_CARAVEL_LFO2_H
    lfo2_cfg_t    lfo2;
#endif
#ifdef UNLEASHED_UL_SMAT_STATE_H
    ul_smod_slot_t smat[UL_SMAT_SLOTS];
#endif
#ifdef UNLEASHED_UL_SEQ_ARP_STATE_H
    ul_arp_cfg_t  arp;
#endif
#ifdef UNLEASHED_UL_PERF5_STATE_H
    ul_xyz_trk_t  xyz;
#endif
#ifdef UNLEASHED_UL_AR_STATE_H
    ul_ar_trk_t   ar;
#endif
#ifdef UNLEASHED_UL_HYPER8_STATE_H
    ul_h8_trk_t   h8;
#endif
} ul_mut_snap_t;

typedef struct {
    ul_mut_snap_t ring[UL_MUT_UNDO_CAP];
    ul_mut_snap_t orig_snap;
    ul_mut_snap_t ab_alt;
    uint8_t       undo_head;
    uint8_t       undo_cnt;
    uint8_t       orig_valid;
    uint8_t       ab_active;
} ul_mut_trk_st_t;

static ul_mut_trk_st_t ul_mut_st[NTRK] __attribute__((section(".pool")));

static ul_mut_cfg_t *ul_mut_cfg_ptr(uint32_t ti)
{
    ul_mut_cfg_t *c = &ul_mut_cfg[ti % NTRK];
    if (!c->inited) {
        if (c->group_mask == 0u && c->intensity_pct == 0u && c->guard_flags == 0u) {
            c->group_mask = UL_MG_DEFAULT;
            c->intensity_pct = UL_MUT_INTENSITY_DEF;
            c->guard_flags = UL_MGUARD_PLAYABLE;
        } else if (c->intensity_pct == 0u) {
            c->intensity_pct = UL_MUT_INTENSITY_DEF;
        }
        c->inited = 1u;
    }
    if (c->intensity_pct < UL_MUT_INTENSITY_MIN)
        c->intensity_pct = UL_MUT_INTENSITY_MIN;
    if (c->intensity_pct > UL_MUT_INTENSITY_MAX)
        c->intensity_pct = UL_MUT_INTENSITY_MAX;
    return c;
}

static void ul_mut_set_cfg(uint32_t ti, uint8_t mask, uint8_t intensity_pct, uint8_t guard_flags)
{
    ul_mut_cfg_t *c = &ul_mut_cfg[ti % NTRK];
    c->group_mask = mask;
    c->intensity_pct = (uint8_t)clamp((int32_t)intensity_pct, UL_MUT_INTENSITY_MIN, UL_MUT_INTENSITY_MAX);
    c->guard_flags = (uint8_t)(guard_flags & (UL_MGUARD_PLAYABLE | UL_MGUARD_PITCH | UL_MGUARD_FX));
    c->inited = 1u;
}

static void ul_mut_capture_snap(uint32_t ti, ul_mut_snap_t *s)
{
    uint32_t k;
    ti %= NTRK;
    s->valid = 1u;
    s->trk = (uint8_t)ti;
    s->sect = ul_mut_sect % UL_MUT_SECT_N;
    s->eng = trk[ti].eng_req;
    for (k = 0; k < P_COUNT; k++)
        s->p[k] = trk[ti].p[k];
    s->duell = ul_ext.duell[ti];
    s->ins2 = ul_ext.ins2[ti];
#ifdef UNLEASHED_UL_PERF6_STATE_H
    s->ins3 = ul_ins3[ti];
#endif
    s->eg2_atk = ul_ext.sk[ti].eg2_atk;
    s->eg2_dec = ul_ext.sk[ti].eg2_dec;
    s->eg2_sus = ul_ext.sk[ti].eg2_sus;
    s->eg2_rel = ul_ext.sk[ti].eg2_rel;
#ifdef UNLEASHED_UL_MODSEQ_STATE_H
    s->mseg = ul_mseg_cfg[ti];
#endif
#ifdef UNLEASHED_CARAVEL_LFO2_H
    s->lfo2 = lfo2_cfg[ti];
#endif
#ifdef UNLEASHED_UL_SMAT_STATE_H
    for (k = 0; k < UL_SMAT_SLOTS; k++)
        s->smat[k] = ul_smat[ti][k];
#endif
#ifdef UNLEASHED_UL_SEQ_ARP_STATE_H
    s->arp = ul_arp_cfg[ti];
#endif
#ifdef UNLEASHED_UL_PERF5_STATE_H
    s->xyz = ul_xyz_cfg[ti];
#endif
#ifdef UNLEASHED_UL_AR_STATE_H
    s->ar = ul_ar_cfg[ti];
#endif
#ifdef UNLEASHED_UL_HYPER8_STATE_H
    s->h8 = ul_h8_cfg[ti];
#endif
}

static void ul_mut_restore_snap(uint32_t ti, const ul_mut_snap_t *s)
{
    uint32_t k;
    track_t *t;
    ti %= NTRK;
    t = &trk[ti];
    fm1_irq_off();
    for (k = 0; k < P_COUNT; k++)
        t->p[k] = s->p[k];
    ul_ext.duell[ti] = s->duell;
    ul_ext.ins2[ti] = s->ins2;
#ifdef UNLEASHED_UL_PERF6_STATE_H
    ul_ins3[ti] = s->ins3;
#endif
    ul_ext.sk[ti].eg2_atk = s->eg2_atk;
    ul_ext.sk[ti].eg2_dec = s->eg2_dec;
    ul_ext.sk[ti].eg2_sus = s->eg2_sus;
    ul_ext.sk[ti].eg2_rel = s->eg2_rel;
#ifdef UNLEASHED_UL_MODSEQ_STATE_H
    ul_mseg_cfg[ti] = s->mseg;
#endif
#ifdef UNLEASHED_CARAVEL_LFO2_H
    lfo2_cfg[ti] = s->lfo2;
#endif
#ifdef UNLEASHED_UL_SMAT_STATE_H
    for (k = 0; k < UL_SMAT_SLOTS; k++)
        ul_smat[ti][k] = s->smat[k];
    ul_smat_refresh_flags(ti);
#endif
#ifdef UNLEASHED_UL_SEQ_ARP_STATE_H
    ul_arp_cfg[ti] = s->arp;
#endif
#ifdef UNLEASHED_UL_PERF5_STATE_H
    ul_xyz_cfg[ti] = s->xyz;
#endif
#ifdef UNLEASHED_UL_AR_STATE_H
    ul_ar_cfg[ti] = s->ar;
#endif
#ifdef UNLEASHED_UL_HYPER8_STATE_H
    ul_h8_cfg[ti] = s->h8;
#endif
    fm1_irq_on();
}

static uint32_t ul_mut_undo_count(uint32_t ti)
{
    return (uint32_t)ul_mut_st[ti % NTRK].undo_cnt;
}

static int ul_mut_undo_avail(uint32_t ti)
{
    return ul_mut_st[ti % NTRK].undo_cnt > 0u;
}

static int ul_mut_ab_active(uint32_t ti)
{
    return ul_mut_st[ti % NTRK].ab_active != 0u;
}

static int ul_mut_orig_avail(uint32_t ti)
{
    return ul_mut_st[ti % NTRK].orig_valid != 0u;
}

static int ul_mut_has_active_mutation(uint32_t ti)
{
    const ul_mut_trk_st_t *st = &ul_mut_st[ti % NTRK];
    return (st->undo_cnt > 0u || st->orig_valid != 0u) ? 1 : 0;
}

static void ul_mut_on_reset(uint32_t ti, int restore_arp)
{
    ul_mut_trk_st_t *st = &ul_mut_st[ti % NTRK];
#ifdef UNLEASHED_UL_SEQ_ARP_STATE_H
    if (restore_arp && st->orig_valid)
        ul_arp_cfg[ti % NTRK] = st->orig_snap.arp;
#else
    (void)restore_arp;
#endif
    st->undo_cnt = 0u;
    st->orig_valid = 0u;
    st->ab_active = 0u;
    st->ab_alt.valid = 0u;
}

static void ul_mut_snapshot(uint32_t ti)
{
    ul_mut_trk_st_t *st;
    ti %= NTRK;
    st = &ul_mut_st[ti];
    if (st->orig_valid && st->orig_snap.eng != trk[ti].eng_req) {
        st->orig_valid = 0u;
        st->ab_active = 0u;
        st->ab_alt.valid = 0u;
        st->undo_cnt = 0u;
        st->undo_head = 0u;
    }
    if (!st->orig_valid) {
        ul_mut_capture_snap(ti, &st->orig_snap);
        st->orig_valid = 1u;
    }
    ul_mut_capture_snap(ti, &st->ring[st->undo_head % UL_MUT_UNDO_CAP]);
    st->undo_head = (uint8_t)((st->undo_head + 1u) % UL_MUT_UNDO_CAP);
    if (st->undo_cnt < UL_MUT_UNDO_CAP)
        st->undo_cnt++;
    st->ab_active = 0u;
    st->ab_alt.valid = 0u;
}

static int ul_mut_undo_trk(uint32_t ti)
{
    ul_mut_trk_st_t *st;
    uint32_t idx;
    ti %= NTRK;
    st = &ul_mut_st[ti];
    if (st->undo_cnt == 0u) {
        ui_message("NO MUTATE UNDO");
        return 0;
    }
    idx = (st->undo_head + UL_MUT_UNDO_CAP - 1u) % UL_MUT_UNDO_CAP;
    if (!st->ring[idx].valid) {
        st->undo_cnt = 0u;
        ui_message("NO MUTATE UNDO");
        return 0;
    }
    ul_mut_restore_snap(ti, &st->ring[idx]);
    st->ring[idx].valid = 0u;
    st->undo_head = (uint8_t)idx;
    st->undo_cnt--;
    st->ab_active = 0u;
    st->ab_alt.valid = 0u;
    ui.force = 1;
    ui_message("MUTATE UNDONE");
    return 1;
}

static int ul_mut_undo(void)
{
    return ul_mut_undo_trk(song.sel % NTRK);
}

static int ul_mut_ab_toggle(uint32_t ti)
{
    ul_mut_trk_st_t *st;
    ti %= NTRK;
    st = &ul_mut_st[ti];
    if (!st->orig_valid || st->orig_snap.eng != trk[ti].eng_req) {
        ul_mut_capture_snap(ti, &st->orig_snap);
        st->orig_valid = 1u;
        st->ab_active = 0u;
        st->ab_alt.valid = 0u;
    }
    if (!st->ab_active) {
        ul_mut_capture_snap(ti, &st->ab_alt);
        ul_mut_restore_snap(ti, &st->orig_snap);
        st->ab_active = 1u;
        ui.force = 1;
        ui_message("MUTATE A (ORIG)");
    } else {
        if (st->ab_alt.valid)
            ul_mut_restore_snap(ti, &st->ab_alt);
        st->ab_active = 0u;
        ui.force = 1;
        ui_message("MUTATE B (MUT)");
    }
    return 1;
}

static int ul_mut_revert_orig(uint32_t ti)
{
    ul_mut_trk_st_t *st;
    ti %= NTRK;
    st = &ul_mut_st[ti];
    if (!st->orig_valid) {
        ui_message("NO ORIGIN SNAP");
        return 0;
    }
    ul_mut_restore_snap(ti, &st->orig_snap);
    st->ab_active = 0u;
    st->ab_alt.valid = 0u;
    st->orig_valid = 0u;
    ui.force = 1;
    ui_message("MUTATE REVERTED");
    return 1;
}

static void ul_mut_step_sect(int32_t dir)
{
    int32_t s = (int32_t)ul_mut_sect + (dir > 0 ? 1 : -1);
    if (s < 0) s = UL_MUT_SECT_N - 1;
    if (s >= UL_MUT_SECT_N) s = 0;
    ul_mut_sect = (uint8_t)s;
    ui.force = 1;
}

static int32_t ul_mut_delta(int32_t cur, int32_t lo, int32_t hi, uint32_t amt_127)
{
    int32_t span = hi - lo;
    int32_t r;
    if (span <= 0 || amt_127 == 0u)
        return clamp(cur, lo, hi);
    r = span * (int32_t)amt_127 / 256 + 1;
    cur += (int32_t)(mph_rng() % (uint32_t)(2 * r + 1)) - r;
    return clamp(cur, lo, hi);
}

static int ul_mut_is_switch(const track_t *t, uint32_t id)
{
    const param_desc_t *d = track_desc(t, id);
    return d->fmt == F_ENUM || d->fmt == F_ONOFF || d->max - d->min <= 3;
}

static int32_t ul_mut_step_param(const track_t *t, uint32_t id, int32_t cur, int32_t orig, uint32_t amt, int wild)
{
    const param_desc_t *d = track_desc(t, id);
    int32_t span = d->max - d->min, v = cur;
    if (span <= 0 || amt == 0u)
        return v;
    if (ul_mut_is_switch(t, id)) {
        if (!wild)
            return v;
        if ((uint32_t)(mph_rng() % 384u) < amt)
            v = d->min + (int32_t)(mph_rng() % (uint32_t)(span + 1));
    } else {
        int32_t r = span * (int32_t)amt / 381 + 1;
        v += (int32_t)(mph_rng() % (uint32_t)(2 * r + 1)) - r;
    }
    v = clamp(v, d->min, d->max);
    if (!wild) {
        uint32_t eng = t->eng_req % NENGINES;
        uint32_t cut_id = duell_eng_cut_id(eng);
        if (id == P_ATK && v > (orig > 88 ? orig : 88)) v = orig > 88 ? orig : 88;
        if (id == P_SUS && v < (orig < 24 ? orig : 24)) v = orig < 24 ? orig : 24;
        if (id == P_DIST && v > orig + 40) v = orig + 40;
        if ((id == P_CHOR || id == P_DLY || id == P_REV) && v > 114) v = orig > 114 ? orig : 114;
        if (cut_id < P_COUNT && id == cut_id && v < (orig < 24 ? orig : 24)) v = orig < 24 ? orig : 24;
    }
    return v;
}

static int ul_mut_is_pitch_param(const track_t *t, uint32_t id)
{
    uint32_t eng = t->eng_req % NENGINES;
    if (id == P_ED_PIT || id == P_LD_PIT || id == P_DETUNE ||
        id == P_TRANS || id == P_ROOT || id == P_SCALE || id == P_QUANT ||
        id == P_GLIDE || id == P_GLMODE || id == P_AOCT)
        return 1;
    if (eng == ENGI_P600 && id == P_FM2_SUS)
        return 1; /* B FIN (osc B fine tuning) */
    if (id >= P_M1AMT && id <= P_M4AMT && ((id - P_M1AMT) % 3u) == 0u) {
        int32_t dst = t->p[id - 1u];
        if (dst == MD_PITCH || dst == MD_VIB)
            return 1;
    }
    if (id >= P_E0 && id < P_E0 + 8u) {
        const param_desc_t *d = track_desc(t, id);
        const char *nm = d->label;
        if (d->fmt == F_SEMI || d->fmt == F_NOTE)
            return 1;
        if (d->unit && (duell_str_has(d->unit, "ct") || duell_str_has(d->unit, "st")))
            return 1;
        if (nm && (duell_str_has(nm, "PIT") || duell_str_has(nm, "TUN") ||
                   duell_str_has(nm, "COAR") || duell_str_has(nm, "FINE") ||
                   duell_str_has(nm, "RATI") || duell_str_has(nm, "DTN") ||
                   duell_str_has(nm, "DET") || duell_str_has(nm, "TRAN") ||
                   duell_str_has(nm, "OCT") || duell_str_has(nm, "SEMI") ||
                   duell_str_has(nm, "VIB") ||
                   (nm[0] == 'I' && nm[1] == 'N' && nm[2] == 'T')))
            return 1;
    }
    return 0;
}

static int ul_mut_is_fx_mdst(int32_t dst)
{
    return dst == MD_DIST || dst == MD_CHO || dst == MD_DLY || dst == MD_REV;
}

static int ul_mut_is_pitch_smat_dst(uint32_t dst)
{
#ifdef UNLEASHED_UL_SMAT_STATE_H
    return dst == SM_DST_PITCH || dst == SM_DST_LFO1_VIB || dst == SM_DST_EB_COAR;
#else
    (void)dst;
    return 0;
#endif
}

static int ul_mut_is_fx_smat_dst(uint32_t dst)
{
#ifdef UNLEASHED_UL_SMAT_STATE_H
    return dst == SM_DST_DIST || dst == SM_DST_CHO || dst == SM_DST_DLY || dst == SM_DST_REV ||
           (dst >= SM_DST_INS1_A && dst <= SM_DST_INS2_MIX) ||
           (dst >= SM_DST_INS3_A && dst <= SM_DST_INS3_MIX);
#else
    (void)dst;
    return 0;
#endif
}

static void ul_mut_osc(track_t *t, int16_t *dst, const int16_t *ref, uint32_t amt, int wild, uint8_t guard)
{
    static const uint8_t OSC_IDS[6] = {P_E0, P_E0 + 1, P_E0 + 2, P_E0 + 3, P_DETUNE, P_SPRD};
    static const uint8_t P6_OSC[4] = {P_FM4_ATK, P_M4AMT, P_M3AMT, P_FM4_LEVEL};
    uint32_t k, ti = trk_index(t), eng = t->eng_req % NENGINES;
    uint32_t cut_id = duell_eng_cut_id(eng);
    uint32_t res_id = duell_eng_res_id(eng);
    int lock_pitch = (guard & UL_MGUARD_PITCH) != 0u;
    for (k = 0; k < NELEM(OSC_IDS); k++) {
        uint32_t id = OSC_IDS[k];
        if ((id == cut_id || id == res_id) && !wild)
            continue;
        if (lock_pitch && ul_mut_is_pitch_param(t, id))
            continue;
        dst[id] = (int16_t)ul_mut_step_param(t, id, dst[id], ref[id], amt, wild);
    }
    /* Engine-specific extra tonal knobs E6/E7 when not filter/cut/pitch */
    for (k = P_E0 + 6u; k <= P_E0 + 7u; k++) {
        if ((k == cut_id || k == res_id) && !wild)
            continue;
        if (lock_pitch && ul_mut_is_pitch_param(t, k))
            continue;
        dst[k] = (int16_t)ul_mut_step_param(t, k, dst[k], ref[k], amt, wild);
    }
    if (eng == ENGI_P600) {
        for (k = 0; k < NELEM(P6_OSC); k++) {
            uint32_t id = P6_OSC[k];
            if (lock_pitch && ul_mut_is_pitch_param(t, id))
                continue;
            dst[id] = (int16_t)ul_mut_step_param(t, id, dst[id], ref[id], amt, wild);
        }
        if (!dst[P_E0] && !dst[P_E0 + 2])
            dst[P_E0] = 1;
    }
    if (dst == t->p) {
        ul_duell_trk_t *d = &ul_ext.duell[ti];
        if (d->sub_lvl > 0 || wild) {
            int32_t sl = ul_mut_delta((int32_t)d->sub_lvl, 0, wild ? 110 : 88, amt);
            d->sub_lvl = (uint8_t)sl;
            d->sub_harm = (uint8_t)ul_mut_delta((int32_t)d->sub_harm, 0, 127, amt);
        }
        if (!lock_pitch)
            d->drift = (uint8_t)ul_mut_delta((int32_t)d->drift, 0, wild ? 127 : 64, amt);
    }
}

static void ul_mut_flt(track_t *t, int16_t *dst, const int16_t *ref, uint32_t amt, int wild, uint8_t guard)
{
    uint32_t ti = trk_index(t), eng = t->eng_req % NENGINES;
    uint32_t cut_id = duell_eng_cut_id(eng);
    uint32_t res_id = duell_eng_res_id(eng);
    int lock_pitch = (guard & UL_MGUARD_PITCH) != 0u;
    if (cut_id < P_COUNT && !(lock_pitch && ul_mut_is_pitch_param(t, cut_id)))
        dst[cut_id] = (int16_t)ul_mut_step_param(t, cut_id, dst[cut_id], ref[cut_id], amt, wild);
    if (res_id < P_COUNT && res_id != cut_id && !(lock_pitch && ul_mut_is_pitch_param(t, res_id)))
        dst[res_id] = (int16_t)ul_mut_step_param(t, res_id, dst[res_id], ref[res_id], amt, wild);
    if (P_E4 != cut_id && P_E4 != res_id && !(lock_pitch && ul_mut_is_pitch_param(t, P_E4)))
        dst[P_E4] = (int16_t)ul_mut_step_param(t, P_E4, dst[P_E4], ref[P_E4], amt, wild);
    if (P_E5 != cut_id && P_E5 != res_id && !(lock_pitch && ul_mut_is_pitch_param(t, P_E5)))
        dst[P_E5] = (int16_t)ul_mut_step_param(t, P_E5, dst[P_E5], ref[P_E5], amt, wild);
    if (wild)
        dst[P_FTYPE] = (int16_t)ul_mut_step_param(t, P_FTYPE, dst[P_FTYPE], ref[P_FTYPE], amt, wild);
    dst[P_ED_FLT] = (int16_t)ul_mut_step_param(t, P_ED_FLT, dst[P_ED_FLT], ref[P_ED_FLT], amt, wild);
    if (!wild) {
        if (cut_id < P_COUNT && dst[cut_id] < 28)
            dst[cut_id] = 28;
        if (eng == ENGI_P600 && dst[P_E4] < 28)
            dst[P_E4] = 28;
        if (res_id < P_COUNT && dst[res_id] > 104)
            dst[res_id] = 104;
    }
    if (dst == t->p) {
        ul_duell_trk_t *d = &ul_ext.duell[ti];
        if (d->f2_type != F2_OFF || (wild && (mph_rng() & 3u) == 0u)) {
            int32_t c, r, drv;
            if (d->f2_type == F2_OFF)
                d->f2_type = (uint8_t)(1u + (mph_rng() % (F2_N - 1u)));
            c = ul_mut_delta(duell_f2_cut_get(d), wild ? 0 : 28, 127, amt);
            r = ul_mut_delta((int32_t)d->f2_res, 0, wild ? 127 : 102, amt);
            drv = ul_mut_delta((int32_t)d->f2_drv, 0, wild ? 127 : 80, amt);
            duell_f2_cut_set(d, c);
            d->f2_res = (uint8_t)r;
            d->f2_drv = (uint8_t)drv;
            d->f2_env = (int8_t)ul_mut_delta((int32_t)d->f2_env, wild ? -64 : -48, wild ? 63 : 56, amt);
        }
    }
}

static void ul_mut_env(track_t *t, int16_t *dst, const int16_t *ref, uint32_t amt, int wild, uint8_t guard)
{
    static const uint8_t ENV_IDS[7] = {P_ATK, P_DEC, P_SUS, P_REL, P_ED_FLT, P_ED_PIT, P_ED_SHP};
    static const uint8_t P6_ENV[14] = {
        P_FM1_ATK, P_FM1_DEC, P_FM1_SUS, P_FM1_REL,
        P_FM2_ATK, P_FM2_DEC, P_FM2_SUS, P_FM2_REL,
        P_FM3_ATK, P_FM3_DEC, P_FM3_SUS,
        P_FM4_DEC, P_FM4_SUS, P_FM4_REL
    };
    uint32_t k, ti = trk_index(t), eng = t->eng_req % NENGINES;
    int lock_pitch = (guard & UL_MGUARD_PITCH) != 0u;
    for (k = 0; k < NELEM(ENV_IDS); k++) {
        uint32_t id = ENV_IDS[k];
        if (lock_pitch && ul_mut_is_pitch_param(t, id))
            continue;
        dst[id] = (int16_t)ul_mut_step_param(t, id, dst[id], ref[id], amt, wild);
    }
    /* Smart Envelope Explorer guard: ensure playable attack & sustain/decay body */
    if (!wild) {
        if (dst[P_ATK] > 88) dst[P_ATK] = 88;
        if (dst[P_SUS] < 24 && dst[P_DEC] < 36) dst[P_DEC] = 36;
        if (dst[P_REL] < 12) dst[P_REL] = 12;
        if (!lock_pitch) {
            if (dst[P_ED_PIT] > 28) dst[P_ED_PIT] = 28;
            if (dst[P_ED_PIT] < -28) dst[P_ED_PIT] = -28;
        }
    }
    if (eng == ENGI_P600) {
        for (k = 0; k < NELEM(P6_ENV); k++) {
            uint32_t id = P6_ENV[k];
            if (lock_pitch && ul_mut_is_pitch_param(t, id))
                continue;
            dst[id] = (int16_t)ul_mut_step_param(t, id, dst[id], ref[id], amt, wild);
        }
    }
    if (dst == t->p) {
        ul_skiff_trk_t *sk = &ul_ext.sk[ti];
        sk->eg2_atk = (uint8_t)ul_mut_delta((int32_t)sk->eg2_atk, 0, wild ? 127 : 96, amt);
        sk->eg2_dec = (uint8_t)ul_mut_delta((int32_t)sk->eg2_dec, 12, 127, amt);
        sk->eg2_sus = (uint8_t)ul_mut_delta((int32_t)sk->eg2_sus, 0, 127, amt);
        sk->eg2_rel = (uint8_t)ul_mut_delta((int32_t)sk->eg2_rel, 8, 127, amt);
#ifdef UNLEASHED_UL_MODSEQ_STATE_H
        {
            ul_mseg_t *ms = &ul_mseg_cfg[ti];
            if (ms->mode != 0u) {
                for (k = 1u; k < UL_MSEG_PTS - 1u; k++)
                    ms->lvl[k] = (int8_t)ul_mut_delta((int32_t)ms->lvl[k], -100, 100, amt);
            }
        }
#endif
    }
}

static void ul_mut_mod(track_t *t, int16_t *dst, const int16_t *ref, uint32_t amt, int wild, uint8_t guard)
{
    static const uint8_t MOD_IDS[5] = {P_LRATE, P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LD_AMP};
    uint32_t k, ti = trk_index(t);
    int lock_pitch = (guard & UL_MGUARD_PITCH) != 0u;
    int lock_fx = (guard & UL_MGUARD_FX) != 0u;
    for (k = 0; k < NELEM(MOD_IDS); k++) {
        uint32_t id = MOD_IDS[k];
        if (lock_pitch && ul_mut_is_pitch_param(t, id))
            continue;
        dst[id] = (int16_t)ul_mut_step_param(t, id, dst[id], ref[id], amt, wild);
    }
    if (!wild && !lock_pitch) {
        if (dst[P_LD_PIT] > 28) dst[P_LD_PIT] = 28;
        if (dst[P_LD_PIT] < -28) dst[P_LD_PIT] = -28;
    }
    for (k = 0; k < 4u; k++) {
        uint32_t aid = P_M1AMT + 3u * k;
        int32_t mdst = t->p[P_M1DST + 3u * k];
        if (lock_pitch && (mdst == MD_PITCH || mdst == MD_VIB))
            continue;
        if (lock_fx && ul_mut_is_fx_mdst(mdst))
            continue;
        if (wild || ref[aid] != 0)
            dst[aid] = (int16_t)ul_mut_step_param(t, aid, dst[aid], ref[aid], amt, wild);
    }
    if (dst == t->p) {
#ifdef UNLEASHED_CARAVEL_LFO2_H
        lfo2_cfg_t *l2 = &lfo2_cfg[ti];
        l2->p[L2_RATE] = (uint8_t)ul_mut_delta((int32_t)l2->p[L2_RATE], 0, 127, amt);
        l2->p[L2_PHASE] = (uint8_t)ul_mut_delta((int32_t)l2->p[L2_PHASE], 0, 127, amt);
        if (wild)
            l2->p[L2_WAVE] = (uint8_t)(mph_rng() % 5u);
#endif
#ifdef UNLEASHED_UL_SMAT_STATE_H
        for (k = 0; k < UL_SMAT_SLOTS; k++) {
            uint32_t sdst = ul_smat[ti][k].dst;
            if (sdst == SM_DST_OFF)
                continue;
            if (lock_pitch && ul_mut_is_pitch_smat_dst(sdst))
                continue;
            if (lock_fx && ul_mut_is_fx_smat_dst(sdst))
                continue;
            if (wild || ul_smat[ti][k].amt != 0)
                ul_smat[ti][k].amt = (int8_t)ul_mut_delta((int32_t)ul_smat[ti][k].amt, -100, 100, amt);
        }
        ul_smat_refresh_flags(ti);
#endif
    }
}

static void ul_mut_fx(track_t *t, int16_t *dst, const int16_t *ref, uint32_t amt, int wild, uint8_t guard)
{
    /* Smart FX Explorer: tasteful musical sends + Insert 1/2/3 shaping without runaway gain/feedback */
    static const uint8_t FX_IDS[4] = {P_DIST, P_CHOR, P_DLY, P_REV};
    static const uint8_t SAFE_INS_TYPES[8] = {1, 6, 7, 8, 9, 10, 13, 17}; /* SOFT, PHASR, FLANG, CHOR, TREM, WAH, LOFI, SHIM */
    uint32_t k, ti = trk_index(t);
    if (guard & UL_MGUARD_FX)
        return;
    for (k = 0; k < NELEM(FX_IDS); k++) {
        uint32_t id = FX_IDS[k];
        dst[id] = (int16_t)ul_mut_step_param(t, id, dst[id], ref[id], amt, wild);
    }
    if (!wild) {
        if (dst[P_DIST] > 76) dst[P_DIST] = 76;
        if (dst[P_CHOR] > 104) dst[P_CHOR] = 104;
        if (dst[P_DLY] > 96) dst[P_DLY] = 96;
        if (dst[P_REV] > 108) dst[P_REV] = 108;
    }
    if (dst[P_ITYPE] > 0 || (amt >= 32u && (mph_rng() % 3u) == 0u)) {
        if (dst[P_ITYPE] == 0) {
            dst[P_ITYPE] = SAFE_INS_TYPES[mph_rng() % NELEM(SAFE_INS_TYPES)];
            dst[P_IMIX] = (int16_t)(36 + (int32_t)(mph_rng() % 56u));
        }
        dst[P_IA] = (int16_t)ul_mut_delta(dst[P_IA], 12, wild ? 127 : 108, amt);
        dst[P_IB] = (int16_t)ul_mut_delta(dst[P_IB], 12, wild ? 127 : 108, amt);
        dst[P_IC] = (int16_t)ul_mut_delta(dst[P_IC], 12, wild ? 127 : 108, amt);
        dst[P_IMIX] = (int16_t)ul_mut_delta(dst[P_IMIX], 24, wild ? 127 : 100, amt);
    }
    if (dst == t->p) {
        ul_ins2_cfg_t *c2 = &ul_ext.ins2[ti];
        if (c2->type > 0u) {
            c2->a = (uint8_t)ul_mut_delta((int32_t)c2->a, 8, wild ? 127 : 108, amt);
            c2->b = (uint8_t)ul_mut_delta((int32_t)c2->b, 8, wild ? 127 : 108, amt);
            c2->mix = (uint8_t)ul_mut_delta((int32_t)c2->mix, 16, wild ? 127 : 96, amt);
        }
#ifdef UNLEASHED_UL_PERF6_STATE_H
        {
            ul_ins2_cfg_t *c3 = &ul_ins3[ti];
            if (c3->type > 0u) {
                c3->a = (uint8_t)ul_mut_delta((int32_t)c3->a, 8, wild ? 127 : 108, amt);
                c3->b = (uint8_t)ul_mut_delta((int32_t)c3->b, 8, wild ? 127 : 108, amt);
                c3->mix = (uint8_t)ul_mut_delta((int32_t)c3->mix, 16, wild ? 127 : 96, amt);
            }
        }
#endif
    }
}

static void ul_mut_arp(track_t *t, int16_t *dst, const int16_t *ref, uint32_t amt, int wild, uint8_t guard)
{
    uint32_t ti = trk_index(t);
    int lock_pitch = (guard & UL_MGUARD_PITCH) != 0u;
    if (!lock_pitch) {
        dst[P_AOCT] = (int16_t)ul_mut_delta(dst[P_AOCT], 1, wild ? 4 : 3, amt);
    }
    dst[P_AGATE] = (int16_t)ul_mut_delta(dst[P_AGATE], wild ? 1 : 24, wild ? 127 : 116, amt);
    dst[P_ASWING] = (int16_t)ul_mut_delta(dst[P_ASWING], 0, wild ? 100 : 75, amt);
    dst[P_APROB] = (int16_t)ul_mut_delta(dst[P_APROB], wild ? 0 : 48, 127, amt);
    if (wild || amt >= 48u) {
        int32_t r = ul_mut_delta(ref[P_ARATE], 0, wild ? 9 : 5, amt);
        dst[P_ARATE] = (int16_t)clamp(r, 0, 9);
    }
#ifdef UNLEASHED_UL_SEQ_ARP_STATE_H
    if (dst == t->p) {
        ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
        ac->ratch_prob = (uint8_t)ul_mut_delta((int32_t)ac->ratch_prob, 0, wild ? 100 : 55, amt);
        ac->entropy = (uint8_t)ul_mut_delta((int32_t)ac->entropy, 0, wild ? 100 : 65, amt);
        ac->step_drift = (uint8_t)ul_mut_delta((int32_t)ac->step_drift, 0, wild ? 100 : 45, amt);
        if (ac->euclid_k > 0u || wild || amt >= 40u) {
            int32_t ek = ac->euclid_k ? (int32_t)ac->euclid_k : 5;
            ac->euclid_k = (uint8_t)ul_mut_delta(ek, wild ? 1 : 3, wild ? 16 : 13, amt);
        }
        if (!lock_pitch) {
            ac->oct_prob = (uint8_t)ul_mut_delta((int32_t)ac->oct_prob, 0, wild ? 100 : 60, amt);
            ac->mutate = (uint8_t)ul_mut_delta((int32_t)ac->mutate, 0, wild ? 100 : 60, amt);
            ac->roam = (uint8_t)ul_mut_delta((int32_t)ac->roam, 0, wild ? 100 : 50, amt);
        }
    }
#else
    (void)ti;
#endif
}

static void ul_mut_deep(track_t *t, int16_t *dst, uint32_t amt, int wild, uint8_t guard)
{
    uint32_t ti = trk_index(t);
    int lock_pitch = (guard & UL_MGUARD_PITCH) != 0u;
    if (dst != t->p)
        return;
    {
        ul_duell_trk_t *d = &ul_ext.duell[ti];
        d->sub_lvl = (uint8_t)ul_mut_delta((int32_t)d->sub_lvl, 0, wild ? 127 : 88, amt);
        d->sub_harm = (uint8_t)ul_mut_delta((int32_t)d->sub_harm, 0, 127, amt);
        if (!lock_pitch)
            d->drift = (uint8_t)ul_mut_delta((int32_t)d->drift, 0, wild ? 127 : 64, amt);
        d->f2_res = (uint8_t)ul_mut_delta((int32_t)d->f2_res, 0, wild ? 127 : 102, amt);
        d->f2_drv = (uint8_t)ul_mut_delta((int32_t)d->f2_drv, 0, wild ? 127 : 80, amt);
        d->cyc_rise_off = (int8_t)ul_mut_delta((int32_t)d->cyc_rise_off, -28, 63, amt);
        d->cyc_fall_off = (int8_t)ul_mut_delta((int32_t)d->cyc_fall_off, -40, 63, amt);
    }
#ifdef UNLEASHED_UL_AR_STATE_H
    {
        ul_ar_trk_t *ar = &ul_ar_cfg[ti];
        ar->fold_amt = (uint8_t)ul_mut_delta((int32_t)ar->fold_amt, 0, wild ? 100 : 85, amt);
        if (wild || amt >= 32u || ar->fold_amt > 0u)
            ar->fold_type = (uint8_t)(mph_rng() % AR_SHP_N);
        ar->ring_amt = (uint8_t)ul_mut_delta((int32_t)ar->ring_amt, 0, wild ? 100 : 75, amt);
    }
#endif
#ifdef UNLEASHED_UL_HYPER8_STATE_H
    {
        ul_h8_trk_t *h8 = &ul_h8_cfg[ti];
        uint32_t k;
        for (k = 0u; k < H8_NOP; k++) {
            h8_op_t *op = &h8->op[k];
            op->level = (uint8_t)ul_mut_delta((int32_t)op->level, (!wild && k == 0u) ? 48 : 0, 127, amt);
            op->env_lvl = (uint8_t)ul_mut_delta((int32_t)op->env_lvl, 0, 127, amt);
            op->adsr[0] = (uint8_t)ul_mut_delta((int32_t)op->adsr[0], 0, wild ? 127 : 88, amt);
            op->adsr[1] = (uint8_t)ul_mut_delta((int32_t)op->adsr[1], wild ? 0 : 24, 127, amt);
            op->adsr[2] = (uint8_t)ul_mut_delta((int32_t)op->adsr[2], 0, 127, amt);
            op->adsr[3] = (uint8_t)ul_mut_delta((int32_t)op->adsr[3], wild ? 0 : 12, 127, amt);
            if (!lock_pitch) {
                op->coarse = (uint8_t)ul_mut_delta((int32_t)op->coarse, 0, 15, amt);
                op->fine = (uint8_t)ul_mut_delta((int32_t)op->fine, 0, 99, amt);
            }
            if (wild || amt >= 45u)
                op->wave = (uint8_t)(mph_rng() % H8W_N);
        }
        h8->flt_cut = (uint8_t)ul_mut_delta((int32_t)h8->flt_cut, wild ? 0 : 28, 127, amt);
        h8->flt_res = (uint8_t)ul_mut_delta((int32_t)h8->flt_res, 0, wild ? 127 : 100, amt);
        h8->flt_env = (uint8_t)ul_mut_delta((int32_t)h8->flt_env, 0, 127, amt);
#if H8_KERNEL_EXT
        h8->kernel_fb = (uint8_t)ul_mut_delta((int32_t)h8->kernel_fb, 0, wild ? 127 : 80, amt);
#endif
    }
#endif
}

static void ul_mut_space(track_t *t, int16_t *dst, const int16_t *ref, uint32_t amt, int wild, uint8_t guard)
{
    uint32_t ti = trk_index(t);
    int lock_fx = (guard & UL_MGUARD_FX) != 0u;
    int lock_pitch = (guard & UL_MGUARD_PITCH) != 0u;
    dst[P_PAN] = (int16_t)ul_mut_delta(dst[P_PAN], wild ? -64 : -48, wild ? 63 : 48, amt);
    dst[P_SPRD] = (int16_t)ul_mut_step_param(t, P_SPRD, dst[P_SPRD], ref[P_SPRD], amt, wild);
    if (!lock_fx) {
        dst[P_CHOR] = (int16_t)ul_mut_step_param(t, P_CHOR, dst[P_CHOR], ref[P_CHOR], amt, wild);
        dst[P_REV] = (int16_t)ul_mut_step_param(t, P_REV, dst[P_REV], ref[P_REV], amt, wild);
        if (!wild) {
            if (dst[P_CHOR] > 104) dst[P_CHOR] = 104;
            if (dst[P_REV] > 108) dst[P_REV] = 108;
        }
    }
#ifdef UNLEASHED_UL_PERF5_STATE_H
    if (dst == t->p) {
        ul_xyz_trk_t *xc = &ul_xyz_cfg[ti];
        xc->x_off = (int8_t)ul_mut_delta((int32_t)xc->x_off, -64, 63, amt);
        xc->y_off = (int8_t)ul_mut_delta((int32_t)xc->y_off, -64, 63, amt);
        xc->z = (uint8_t)ul_mut_delta((int32_t)xc->z, 0, 127, amt);
        if (xc->x_dst != 0u &&
            !(lock_pitch && ul_mut_is_pitch_smat_dst(xc->x_dst)) &&
            !(lock_fx && ul_mut_is_fx_smat_dst(xc->x_dst)))
            xc->x_amt = (int8_t)ul_mut_delta((int32_t)xc->x_amt, -100, 100, amt);
        if (xc->y_dst != 0u &&
            !(lock_pitch && ul_mut_is_pitch_smat_dst(xc->y_dst)) &&
            !(lock_fx && ul_mut_is_fx_smat_dst(xc->y_dst)))
            xc->y_amt = (int8_t)ul_mut_delta((int32_t)xc->y_amt, -100, 100, amt);
        if (xc->z_dst != 0u &&
            !(lock_pitch && ul_mut_is_pitch_smat_dst(xc->z_dst)) &&
            !(lock_fx && ul_mut_is_fx_smat_dst(xc->z_dst)))
            xc->z_amt = (int8_t)ul_mut_delta((int32_t)xc->z_amt, -100, 100, amt);
    }
#else
    (void)ti;
    (void)lock_pitch;
#endif
}

static void ul_mut_enforce_playable(track_t *t, uint32_t ti, uint8_t mask, uint8_t guard)
{
    uint32_t eng = t->eng_req % NENGINES;
    uint32_t cut_id = duell_eng_cut_id(eng);
    uint32_t res_id = duell_eng_res_id(eng);
    if (mask == 0u || !(guard & UL_MGUARD_PLAYABLE))
        return;
    if (t->p[P_LEVEL] < 80)
        t->p[P_LEVEL] = 80;
    if (mask & UL_MG_ENV) {
        if (t->p[P_ATK] > 88)
            t->p[P_ATK] = 88;
        if (t->p[P_SUS] < 24 && t->p[P_DEC] < 36)
            t->p[P_DEC] = 36;
        if (t->p[P_REL] < 12)
            t->p[P_REL] = 12;
    }
    if (mask & UL_MG_FLT) {
        if (cut_id < P_COUNT && t->p[cut_id] < 28)
            t->p[cut_id] = 28;
        if (eng == ENGI_P600 && t->p[P_E4] < 28)
            t->p[P_E4] = 28;
        if (res_id < P_COUNT && t->p[res_id] > 104)
            t->p[res_id] = 104;
        if (ul_ext.duell[ti].f2_type != F2_OFF) {
            if (duell_f2_cut_get(&ul_ext.duell[ti]) < 28)
                duell_f2_cut_set(&ul_ext.duell[ti], 28);
            if (ul_ext.duell[ti].f2_res > 102)
                ul_ext.duell[ti].f2_res = 102;
        }
    }
    if ((mask & (UL_MG_FX | UL_MG_SPACE)) && !(guard & UL_MGUARD_FX)) {
        if (t->p[P_DIST] > 76) t->p[P_DIST] = 76;
        if (t->p[P_CHOR] > 104) t->p[P_CHOR] = 104;
        if (t->p[P_DLY] > 96) t->p[P_DLY] = 96;
        if (t->p[P_REV] > 108) t->p[P_REV] = 108;
        if (t->p[P_ITYPE] > 0 && t->p[P_IMIX] > 100) t->p[P_IMIX] = 100;
        if (ul_ext.ins2[ti].type > 0u && ul_ext.ins2[ti].mix > 96u)
            ul_ext.ins2[ti].mix = 96u;
#ifdef UNLEASHED_UL_PERF6_STATE_H
        if (ul_ins3[ti].type > 0u && ul_ins3[ti].mix > 96u)
            ul_ins3[ti].mix = 96u;
#endif
    }
}

static void ul_mut_apply_mask_ex(track_t *t, int16_t *dst, const int16_t *ref,
                                 uint8_t mask, uint32_t amt_127, int wild, uint8_t guard)
{
    if (mask & UL_MG_OSC)   ul_mut_osc(t, dst, ref, amt_127, wild, guard);
    if (mask & UL_MG_FLT)   ul_mut_flt(t, dst, ref, amt_127, wild, guard);
    if (mask & UL_MG_ENV)   ul_mut_env(t, dst, ref, amt_127, wild, guard);
    if (mask & UL_MG_MOD)   ul_mut_mod(t, dst, ref, amt_127, wild, guard);
    if (mask & UL_MG_FX)    ul_mut_fx(t, dst, ref, amt_127, wild, guard);
    if (mask & UL_MG_ARP)   ul_mut_arp(t, dst, ref, amt_127, wild, guard);
    if (mask & UL_MG_DEEP)  ul_mut_deep(t, dst, amt_127, wild, guard);
    if (mask & UL_MG_SPACE) ul_mut_space(t, dst, ref, amt_127, wild, guard);
}

static void ul_mut_apply(track_t *t, int16_t *dst, const int16_t *ref, uint32_t sect, uint32_t amt_127, int wild)
{
    uint32_t s = sect % UL_MUT_SECT_N;
    uint32_t ti = trk_index(t);
    const ul_mut_cfg_t *cfg = ul_mut_cfg_ptr(ti);
    uint8_t guard = cfg->guard_flags;
    uint8_t mask = 0u;
    if (s == UL_MUT_ALL)      mask = UL_MG_DEFAULT;
    else if (s == UL_MUT_OSC) mask = UL_MG_OSC;
    else if (s == UL_MUT_FLT) mask = UL_MG_FLT;
    else if (s == UL_MUT_ENV) mask = UL_MG_ENV;
    else if (s == UL_MUT_MOD) mask = UL_MG_MOD;
    else if (s == UL_MUT_FX)  mask = UL_MG_FX;
    ul_mut_last_sect = (uint8_t)s;
    ul_mut_count++;
    ul_mut_apply_mask_ex(t, dst, ref, mask, amt_127, wild, guard);
    if (dst == t->p && !wild)
        ul_mut_enforce_playable(t, ti, mask, (uint8_t)(guard | UL_MGUARD_PLAYABLE));
}

static void ul_mut_apply_masked(uint32_t ti)
{
    track_t *t;
    const ul_mut_cfg_t *cfg;
    uint32_t amt_127;
    int wild;
    uint8_t mask;
    ti %= NTRK;
    t = &trk[ti];
    cfg = ul_mut_cfg_ptr(ti);
    mask = cfg->group_mask;
    if (mask == 0u)
        return;
    ul_mut_snapshot(ti);
    amt_127 = ((uint32_t)cfg->intensity_pct * 127u + 50u) / 100u;
    if (amt_127 < 1u) amt_127 = 1u;
    if (amt_127 > 127u) amt_127 = 127u;
    wild = (cfg->guard_flags & UL_MGUARD_PLAYABLE) ? 0 : 1;
    if (mask == UL_MG_OSC)      ul_mut_last_sect = UL_MUT_OSC;
    else if (mask == UL_MG_FLT) ul_mut_last_sect = UL_MUT_FLT;
    else if (mask == UL_MG_ENV) ul_mut_last_sect = UL_MUT_ENV;
    else if (mask == UL_MG_MOD) ul_mut_last_sect = UL_MUT_MOD;
    else if (mask == UL_MG_FX)  ul_mut_last_sect = UL_MUT_FX;
    else                        ul_mut_last_sect = UL_MUT_ALL;
    ul_mut_count++;
    ul_mut_apply_mask_ex(t, t->p, t->p, mask, amt_127, wild, cfg->guard_flags);
    ul_mut_enforce_playable(t, ti, mask, cfg->guard_flags);
    ui.force = 1;
}

/* =========================================================================
 * Genopatch Evolver Prototype (ED_CRV op 91 sub 6)
 *   - Zero heap allocations, zero libm calls
 *   - 5D acoustic target extraction (LIVE AIN or 4 curated archetypes)
 *   - 16-candidate x 3-generation parameter-space evolutionary optimizer
 *   - Integrates natively with Smart Mutate undo ring, A/B, and guardrails
 * ========================================================================= */
#define UL_GENO_POP_N   16u
#define UL_GENO_ELITE_N 4u
#define UL_GENO_GEN_N   3u

enum {
    UL_GROLE_BODY = 0,
    UL_GROLE_CUT,
    UL_GROLE_RES,
    UL_GROLE_INHARM,
    UL_GROLE_PITCH,
    UL_GROLE_DECAY,
    UL_GROLE_ATK
};

typedef struct {
    float bright;
    float inharm;
    float decay;
    float mod_idx;
    float atk;
} ul_geno_feat_t;

typedef struct {
    int16_t e[8];
    int16_t atk, dec, sus, rel;
    int16_t ed_flt, ed_pit, ed_shp;
    int16_t lrate, ld_pit, ld_flt, ld_shp, ld_amp;
    int16_t detune, sprd, ftype;
    uint8_t f2_cut, f2_res, f2_drv;
    float   cost;
} ul_geno_cand_t;

typedef struct {
    const track_t *t;
    uint32_t       eng, cut_id, res_id;
    uint8_t        guard, lock_pitch, playable;
    uint8_t        target_mode, atonality, branch;
    uint8_t        e_role[8], e_locked[8];
    int16_t        e_lo[8], e_hi[8];
    int16_t        atk_lo, atk_hi, dec_lo, dec_hi, sus_lo, sus_hi, rel_lo, rel_hi;
    int16_t        ed_flt_lo, ed_flt_hi, ed_pit_lo, ed_pit_hi, ed_shp_lo, ed_shp_hi;
    int16_t        lrate_lo, lrate_hi, ld_pit_lo, ld_pit_hi;
    int16_t        ld_flt_lo, ld_flt_hi, ld_shp_lo, ld_shp_hi, ld_amp_lo, ld_amp_hi;
    int16_t        det_lo, det_hi, sprd_lo, sprd_hi, ftype_lo, ftype_hi;
    uint8_t        ed_pit_locked, ld_pit_locked, det_locked, ftype_locked, has_f2;
    ul_geno_feat_t tgt;
    float          eff_inharm;
} ul_geno_ctx_t;

static inline float ul_geno_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float ul_geno_absf(float x)
{
    return x < 0.0f ? -x : x;
}

static float ul_geno_sqrtf(float x)
{
    float scale = 1.0f, y;
    int k;
    if (x <= 0.0f)
        return 0.0f;
    for (k = 0; k < 16 && x < 0.25f; k++) {
        x *= 4.0f;
        scale *= 0.5f;
    }
    for (k = 0; k < 16 && x > 1.0f; k++) {
        x *= 0.25f;
        scale *= 2.0f;
    }
    y = 0.75f;
    for (k = 0; k < 5; k++)
        y = 0.5f * (y + x / y);
    return y * scale;
}

static uint32_t ul_geno_hash32(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x ? x : 0x6D2B79F5u;
}

static uint32_t ul_geno_rng(uint32_t *st)
{
    uint32_t x = *st;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x ? x : 0xA5A55A5Au;
    return *st;
}

static float ul_geno_rng_f01(uint32_t *st)
{
    return (float)(ul_geno_rng(st) & 0xFFFFu) * (1.0f / 65535.0f);
}

static float ul_geno_rng_tri(uint32_t *st)
{
    return ul_geno_rng_f01(st) - ul_geno_rng_f01(st);
}

static float ul_geno_norm(int32_t v, int32_t lo, int32_t hi)
{
    if (hi <= lo)
        return 0.5f;
    return ul_geno_clampf((float)(v - lo) / (float)(hi - lo), 0.0f, 1.0f);
}

static int16_t ul_geno_denorm(float u, int32_t lo, int32_t hi)
{
    int32_t span = hi - lo;
    int32_t v;
    if (span <= 0)
        return (int16_t)lo;
    u = ul_geno_clampf(u, 0.0f, 1.0f);
    v = lo + (int32_t)(u * (float)span + 0.5f);
    return (int16_t)clamp(v, lo, hi);
}

static void ul_geno_extract_target(uint8_t target_mode, uint8_t branch, ul_geno_feat_t *out)
{
    static const float LIVE_FALLBACK[8][5] = {
        {0.62f, 0.32f, 0.55f, 0.44f, 0.08f}, /* br 0: Warm Harmonic Pluck */
        {0.24f, 0.58f, 0.80f, 0.60f, 0.45f}, /* br 1: Deep Swell Pad */
        {0.84f, 0.48f, 0.38f, 0.36f, 0.03f}, /* br 2: Crisp Chime */
        {0.42f, 0.76f, 0.64f, 0.82f, 0.22f}, /* br 3: Formant Reed */
        {0.74f, 0.82f, 0.46f, 0.72f, 0.05f}, /* br 4: Metallic Perc */
        {0.30f, 0.40f, 0.72f, 0.52f, 0.14f}, /* br 5: Sub Growl */
        {0.90f, 0.66f, 0.68f, 0.62f, 0.30f}, /* br 6: Shimmer Glass */
        {0.50f, 0.88f, 0.85f, 0.88f, 0.52f}  /* br 7: Evolving Texture */
    };
    static const float MODE_ARCH[4][5] = {
        {0.18f, 0.72f, 0.84f, 0.68f, 0.62f}, /* 1 ABYSSAL */
        {0.54f, 0.86f, 0.58f, 0.90f, 0.34f}, /* 2 VISCOUS FM */
        {0.90f, 0.64f, 0.42f, 0.48f, 0.03f}, /* 3 GLASS */
        {0.36f, 0.78f, 0.66f, 0.82f, 0.18f}  /* 4 BIO GROWL */
    };
    static const float BR_NUDGE[8][5] = {
        { 0.00f,  0.00f,  0.00f,  0.00f,  0.00f},
        {-0.05f,  0.04f,  0.05f,  0.03f,  0.04f},
        { 0.05f, -0.04f, -0.05f, -0.03f, -0.03f},
        { 0.03f,  0.06f, -0.03f,  0.06f,  0.02f},
        {-0.04f, -0.05f,  0.04f,  0.05f, -0.02f},
        { 0.06f,  0.03f,  0.03f, -0.05f,  0.05f},
        {-0.06f,  0.05f, -0.04f,  0.04f, -0.04f},
        { 0.04f, -0.03f,  0.06f,  0.06f,  0.03f}
    };
    uint32_t b = (uint32_t)(branch & 7u);

    if (target_mode == UL_GENO_LIVE) {
        int live_ok = 0;
#ifdef UL_AIN_LEN
        uint32_t n_smp = 1024u;
        uint32_t w = ul_ain_w;
        uint32_t i, zc = 0u;
        float sum_sq = 0.0f, sum_sq_e = 0.0f, sum_sq_l = 0.0f;
        float sum_abs = 0.0f, sum_dx = 0.0f, prev = 0.0f;
        for (i = 0u; i < n_smp; i++) {
            uint32_t idx = (w - n_smp + i) & (UL_AIN_LEN - 1u);
            float x = (float)ul_ain_ring[idx] * (1.0f / 32768.0f);
            float ax = ul_geno_absf(x);
            float xx = x * x;
            sum_sq += xx;
            if (i < (n_smp >> 1)) sum_sq_e += xx;
            else                   sum_sq_l += xx;
            sum_abs += ax;
            if (i > 0u) {
                sum_dx += ul_geno_absf(x - prev);
                if ((prev < 0.0f && x >= 0.0f) || (prev >= 0.0f && x < 0.0f))
                    zc++;
            }
            prev = x;
        }
        {
            float rms = ul_geno_sqrtf(sum_sq * (1.0f / 1024.0f));
            if (rms > 0.0025f) {
                float rms_e = ul_geno_sqrtf(sum_sq_e * (1.0f / 512.0f));
                float rms_l = ul_geno_sqrtf(sum_sq_l * (1.0f / 512.0f));
                float zc_rate = (float)zc * (1.0f / 1023.0f);
                float delta_ratio = sum_dx / (sum_abs + 1e-6f);
                float swell = (rms_l > rms_e * 1.15f)
                    ? ul_geno_clampf((rms_l - rms_e) / (rms_l + 1e-5f), 0.0f, 1.0f)
                    : 0.0f;
                out->bright  = ul_geno_clampf(zc_rate * 2.5f + delta_ratio * 0.22f + BR_NUDGE[b][0], 0.06f, 0.96f);
                out->inharm  = ul_geno_clampf(delta_ratio * 0.55f + (zc_rate > 0.18f ? 0.20f : 0.0f) + BR_NUDGE[b][1], 0.08f, 0.96f);
                out->decay   = ul_geno_clampf(0.28f + rms * 0.65f + (rms_l / (rms_e + 0.01f)) * 0.18f + BR_NUDGE[b][2], 0.16f, 0.92f);
                out->mod_idx = ul_geno_clampf(rms * 1.35f + delta_ratio * 0.35f + BR_NUDGE[b][3], 0.15f, 0.95f);
                out->atk     = ul_geno_clampf(0.06f + swell * 0.55f + (1.0f - ul_geno_clampf(delta_ratio * 0.5f, 0.0f, 1.0f)) * 0.12f + BR_NUDGE[b][4], 0.02f, 0.78f);
                live_ok = 1;
            }
        }
#endif
        if (!live_ok) {
            out->bright  = LIVE_FALLBACK[b][0];
            out->inharm  = LIVE_FALLBACK[b][1];
            out->decay   = LIVE_FALLBACK[b][2];
            out->mod_idx = LIVE_FALLBACK[b][3];
            out->atk     = LIVE_FALLBACK[b][4];
        }
        return;
    }

    {
        uint32_t m = (uint32_t)(target_mode - 1u);
        if (m > 3u) m = 3u;
        out->bright  = ul_geno_clampf(MODE_ARCH[m][0] + BR_NUDGE[b][0], 0.04f, 0.96f);
        out->inharm  = ul_geno_clampf(MODE_ARCH[m][1] + BR_NUDGE[b][1], 0.06f, 0.96f);
        out->decay   = ul_geno_clampf(MODE_ARCH[m][2] + BR_NUDGE[b][2], 0.10f, 0.95f);
        out->mod_idx = ul_geno_clampf(MODE_ARCH[m][3] + BR_NUDGE[b][3], 0.10f, 0.96f);
        out->atk     = ul_geno_clampf(MODE_ARCH[m][4] + BR_NUDGE[b][4], 0.01f, 0.78f);
    }
}

static uint8_t ul_geno_classify_slot(const ul_geno_ctx_t *ctx, uint32_t k)
{
    uint32_t id = P_E0 + k;
    const param_desc_t *d = track_desc(ctx->t, id);
    const char *nm = d ? d->label : 0;
    if (id == ctx->cut_id)
        return UL_GROLE_CUT;
    if (id == ctx->res_id)
        return UL_GROLE_RES;
    if (ul_mut_is_pitch_param(ctx->t, id))
        return UL_GROLE_PITCH;
    if (nm) {
        if (duell_str_has(nm, "CUT") || duell_str_has(nm, "LPF") ||
            duell_str_has(nm, "FILT") || duell_str_has(nm, "BRIG") ||
            duell_str_has(nm, "TONE") || duell_str_has(nm, "DAMP"))
            return UL_GROLE_CUT;
        if (duell_str_has(nm, "RES") || duell_str_has(nm, "PEAK") || duell_str_has(nm, "EMPH"))
            return UL_GROLE_RES;
        if (duell_str_has(nm, "ATK"))
            return UL_GROLE_ATK;
        if (duell_str_has(nm, "DEC") || duell_str_has(nm, "REL") ||
            duell_str_has(nm, "SUS") || duell_str_has(nm, "TAIL"))
            return UL_GROLE_DECAY;
        if (duell_str_has(nm, "FM") || duell_str_has(nm, "MOD") ||
            duell_str_has(nm, "IND") || duell_str_has(nm, "SHP") ||
            duell_str_has(nm, "SHAP") || duell_str_has(nm, "FOLD") ||
            duell_str_has(nm, "WAVE") || duell_str_has(nm, "HARM") ||
            duell_str_has(nm, "GRIT") || duell_str_has(nm, "RING") ||
            duell_str_has(nm, "FB") || duell_str_has(nm, "SYNC") ||
            duell_str_has(nm, "NOIS") || duell_str_has(nm, "FMT") ||
            duell_str_has(nm, "POS") || duell_str_has(nm, "WARP") ||
            duell_str_has(nm, "BITS") || duell_str_has(nm, "MRPH") ||
            duell_str_has(nm, "TIMB") || duell_str_has(nm, "DRV"))
            return UL_GROLE_INHARM;
    }
    return UL_GROLE_BODY;
}

static void ul_geno_clamp_cand(const ul_geno_ctx_t *ctx, ul_geno_cand_t *c)
{
    uint32_t k;
    for (k = 0u; k < 8u; k++)
        c->e[k] = (int16_t)clamp(c->e[k], ctx->e_lo[k], ctx->e_hi[k]);
    if (ctx->eng == ENGI_P600 && !c->e[0] && !c->e[2] && !ctx->e_locked[0])
        c->e[0] = (int16_t)clamp(1, ctx->e_lo[0], ctx->e_hi[0]);

    c->atk    = (int16_t)clamp(c->atk, ctx->atk_lo, ctx->atk_hi);
    c->dec    = (int16_t)clamp(c->dec, ctx->dec_lo, ctx->dec_hi);
    c->sus    = (int16_t)clamp(c->sus, ctx->sus_lo, ctx->sus_hi);
    c->rel    = (int16_t)clamp(c->rel, ctx->rel_lo, ctx->rel_hi);
    if (ctx->playable && c->sus < 24 && c->dec < 36)
        c->dec = (int16_t)clamp(36, ctx->dec_lo, ctx->dec_hi);

    c->ed_flt = (int16_t)clamp(c->ed_flt, ctx->ed_flt_lo, ctx->ed_flt_hi);
    c->ed_pit = (int16_t)clamp(c->ed_pit, ctx->ed_pit_lo, ctx->ed_pit_hi);
    c->ed_shp = (int16_t)clamp(c->ed_shp, ctx->ed_shp_lo, ctx->ed_shp_hi);
    c->lrate  = (int16_t)clamp(c->lrate,  ctx->lrate_lo,  ctx->lrate_hi);
    c->ld_pit = (int16_t)clamp(c->ld_pit, ctx->ld_pit_lo, ctx->ld_pit_hi);
    c->ld_flt = (int16_t)clamp(c->ld_flt, ctx->ld_flt_lo, ctx->ld_flt_hi);
    c->ld_shp = (int16_t)clamp(c->ld_shp, ctx->ld_shp_lo, ctx->ld_shp_hi);
    c->ld_amp = (int16_t)clamp(c->ld_amp, ctx->ld_amp_lo, ctx->ld_amp_hi);
    c->detune = (int16_t)clamp(c->detune, ctx->det_lo,    ctx->det_hi);
    c->sprd   = (int16_t)clamp(c->sprd,   ctx->sprd_lo,   ctx->sprd_hi);
    c->ftype  = (int16_t)clamp(c->ftype,  ctx->ftype_lo,  ctx->ftype_hi);
    if (ctx->has_f2) {
        if (ctx->playable && c->f2_cut < 28u) c->f2_cut = 28u;
        if (c->f2_cut > 127u) c->f2_cut = 127u;
        if (ctx->playable && c->f2_res > 102u) c->f2_res = 102u;
        if (c->f2_res > 127u) c->f2_res = 127u;
        if (ctx->playable && c->f2_drv > 80u) c->f2_drv = 80u;
        if (c->f2_drv > 127u) c->f2_drv = 127u;
    }
}

static void ul_geno_eval(const ul_geno_ctx_t *ctx, ul_geno_cand_t *c, uint32_t tie_idx)
{
    uint32_t k;
    float bright_sum = 0.0f, bright_w = 0.0f;
    float inh_sum = 0.0f, inh_w = 0.0f;
    float dec_sum = 0.0f, dec_w = 0.0f;
    float atk_sum = 0.0f, atk_w = 0.0f;
    float mod_sum = 0.0f, mod_w = 0.0f;
    float p_bright, p_inharm, p_decay, p_mod, p_atk;
    float db, di, dd, dm, da, cost;

    for (k = 0u; k < 8u; k++) {
        float n;
        if (ctx->e_hi[k] <= ctx->e_lo[k])
            continue;
        n = ul_geno_norm(c->e[k], ctx->e_lo[k], ctx->e_hi[k]);
        switch (ctx->e_role[k]) {
        case UL_GROLE_CUT:
            bright_sum += n * 3.0f;
            bright_w   += 3.0f;
            break;
        case UL_GROLE_RES:
            bright_sum += n * 0.35f;
            bright_w   += 0.35f;
            inh_sum    += n * 1.1f;
            inh_w      += 1.1f;
            break;
        case UL_GROLE_INHARM:
            bright_sum += n * 0.45f;
            bright_w   += 0.45f;
            inh_sum    += n * 1.8f;
            inh_w      += 1.8f;
            mod_sum    += n * 0.9f;
            mod_w      += 0.9f;
            break;
        case UL_GROLE_PITCH:
            /* Non-zero / non-center pitch ratio offsets raise inharmonicity */
            if (!ctx->e_locked[k]) {
                float dev = ul_geno_absf(n - 0.5f) * 2.0f;
                inh_sum += dev * 1.4f;
                inh_w   += 1.4f;
            }
            break;
        case UL_GROLE_DECAY:
            dec_sum += n * 0.8f;
            dec_w   += 0.8f;
            break;
        case UL_GROLE_ATK:
            atk_sum += n * 0.8f;
            atk_w   += 0.8f;
            break;
        default:
            bright_sum += n * 0.25f;
            bright_w   += 0.25f;
            inh_sum    += n * 0.35f;
            inh_w      += 0.35f;
            break;
        }
    }

    if (ctx->has_f2) {
        bright_sum += ((float)c->f2_cut * (1.0f / 127.0f)) * 1.4f;
        bright_w   += 1.4f;
        inh_sum    += ((float)c->f2_res * (1.0f / 127.0f)) * 0.7f + ((float)c->f2_drv * (1.0f / 127.0f)) * 0.9f;
        inh_w      += 1.6f;
    }

    {
        float n_ed_flt = ul_geno_norm(c->ed_flt, -64, 63);
        bright_sum += n_ed_flt * 1.1f;
        bright_w   += 1.1f;
        if (!ctx->ftype_locked && ctx->eng != ENGI_P600) {
            float ft_b = (c->ftype == 0) ? 0.0f : (c->ftype == 1 ? 0.12f : 0.26f);
            bright_sum += ft_b * 1.2f;
            bright_w   += 0.4f;
        }
    }
    p_bright = (bright_w > 0.0f) ? ul_geno_clampf(bright_sum / bright_w, 0.0f, 1.0f) : 0.5f;

    {
        float n_det = ul_geno_norm(c->detune, 0, 127);
        float a_ep  = ul_geno_absf((float)c->ed_pit) * (1.0f / 64.0f);
        float a_lp  = ul_geno_absf((float)c->ld_pit) * (1.0f / 64.0f);
        float a_es  = ul_geno_absf((float)c->ed_shp) * (1.0f / 64.0f);
        inh_sum += n_det * 0.9f + a_ep * 1.1f + a_lp * 1.0f + a_es * 0.7f;
        inh_w   += 3.7f;
    }
    p_inharm = (inh_w > 0.0f) ? ul_geno_clampf(inh_sum / inh_w, 0.0f, 1.0f) : 0.5f;

    {
        float n_dec = ul_geno_norm(c->dec, 0, 127);
        float n_sus = ul_geno_norm(c->sus, 0, 127);
        float n_rel = ul_geno_norm(c->rel, 0, 127);
        dec_sum += n_dec * 1.6f + n_sus * 1.4f + n_rel * 1.0f;
        dec_w   += 4.0f;
        p_decay  = ul_geno_clampf(dec_sum / dec_w, 0.0f, 1.0f);
    }

    {
        float n_atk = ul_geno_norm(c->atk, 0, 127);
        atk_sum += n_atk * 3.0f;
        atk_w   += 3.0f;
        p_atk    = ul_geno_clampf(atk_sum / atk_w, 0.0f, 1.0f);
    }

    {
        float m_lf = ul_geno_absf((float)c->ld_flt) * (1.0f / 64.0f);
        float m_ls = ul_geno_absf((float)c->ld_shp) * (1.0f / 64.0f);
        float m_la = (float)c->ld_amp * (1.0f / 127.0f);
        float m_lp = ul_geno_absf((float)c->ld_pit) * (1.0f / 64.0f);
        float m_lr = (float)c->lrate * (1.0f / 127.0f);
        float m_es = ul_geno_absf((float)c->ed_shp) * (1.0f / 64.0f);
        mod_sum += m_lf * 1.3f + m_ls * 1.3f + m_la * 0.8f + m_lp * 0.9f + m_lr * 0.7f + m_es * 0.8f;
        mod_w   += 5.8f;
        p_mod    = ul_geno_clampf(mod_sum / mod_w, 0.0f, 1.0f);
    }

    db = p_bright - ctx->tgt.bright;
    di = p_inharm - ctx->eff_inharm;
    dd = p_decay  - ctx->tgt.decay;
    dm = p_mod    - ctx->tgt.mod_idx;
    da = p_atk    - ctx->tgt.atk;
    cost = 1.6f * db * db + 1.4f * di * di + 1.2f * dd * dd + 1.2f * dm * dm + 1.0f * da * da;

    /* Archetype structural biases */
    if (ctx->target_mode == UL_GENO_ABYSSAL) {
        if (!ctx->ftype_locked && ctx->eng != ENGI_P600 && c->ftype != 0)
            cost += 0.25f;
    } else if (ctx->target_mode == UL_GENO_GLASS) {
        if (c->sus > 72)
            cost += 0.12f * ((float)(c->sus - 72) * (1.0f / 55.0f));
    } else if (ctx->target_mode == UL_GENO_BIOGROWL) {
        if (!ctx->ftype_locked && ctx->eng != ENGI_P600 && c->ftype == 2)
            cost += 0.18f;
    }

    /* Low-atonality harmonic tidiness */
    if (ctx->atonality <= 25u && !ctx->lock_pitch) {
        float pen = ((float)(25u - ctx->atonality) * (1.0f / 25.0f)) * 0.15f;
        cost += pen * (ul_geno_absf((float)c->ed_pit) * (1.0f / 64.0f) + ul_geno_absf((float)c->ld_pit) * (1.0f / 64.0f));
    }

    c->cost = cost + (float)tie_idx * 1e-5f;
}

static int16_t ul_geno_mut_i16(int16_t cur, int16_t lo, int16_t hi, float step_scale, uint32_t *rng)
{
    int32_t span = (int32_t)hi - (int32_t)lo;
    float d;
    if (span <= 0)
        return lo;
    d = ul_geno_rng_tri(rng) * step_scale * (float)span;
    return (int16_t)clamp((int32_t)cur + (int32_t)(d >= 0.0f ? d + 0.5f : d - 0.5f), lo, hi);
}

static void ul_geno_init_ctx(ul_geno_ctx_t *ctx, uint32_t ti, uint8_t target_mode, uint8_t atonality, uint8_t branch)
{
    const track_t *t = &trk[ti];
    uint32_t eng = t->eng_req % NENGINES;
    uint32_t k;
    const ul_mut_cfg_t *cfg = ul_mut_cfg_ptr(ti);
    const param_desc_t *d;
    int is_sample_eng;

    memset(ctx, 0, sizeof *ctx);
    ctx->t = t;
    ctx->eng = eng;
    ctx->cut_id = duell_eng_cut_id(eng);
    ctx->res_id = duell_eng_res_id(eng);
    ctx->guard = cfg->guard_flags;
    ctx->lock_pitch = (ctx->guard & UL_MGUARD_PITCH) ? 1u : 0u;
    ctx->playable = (ctx->guard & UL_MGUARD_PLAYABLE) ? 1u : 0u;
    ctx->target_mode = target_mode;
    ctx->atonality = atonality;
    ctx->branch = branch;

    d = track_desc(t, P_E0);
    is_sample_eng = (d && d->label &&
                     (duell_str_has(d->label, "SMP") || duell_str_has(d->label, "KIT") ||
                      duell_str_has(d->label, "BANK") || duell_str_has(d->label, "SLICE")));

    for (k = 0u; k < 8u; k++) {
        uint32_t id = P_E0 + k;
        const param_desc_t *td = track_desc(t, id);
        const param_desc_t *ed = &ENGINES[eng]->edit[k];
        int32_t lo = (td->min > ed->min) ? td->min : ed->min;
        int32_t hi = (td->max < ed->max) ? td->max : ed->max;
        if (lo > hi) {
            lo = ed->min;
            hi = ed->max;
        }
        ctx->e_role[k] = ul_geno_classify_slot(ctx, k);
        if (ctx->playable) {
            if (id == ctx->cut_id && hi >= 28 && lo < 28) lo = 28;
            if (eng == ENGI_P600 && k == 4u && hi >= 28 && lo < 28) lo = 28;
            if (id == ctx->res_id && lo <= 104 && hi > 104) hi = 104;
        }
        ctx->e_lo[k] = (int16_t)lo;
        ctx->e_hi[k] = (int16_t)hi;
        ctx->e_locked[k] = (lo >= hi) ? 1u : 0u;
        if (ctx->lock_pitch && ul_mut_is_pitch_param(t, id))
            ctx->e_locked[k] = 1u;
        if (ul_mut_is_switch(t, id)) {
            if ((ctx->playable && atonality < 50u) || (k == 0u && is_sample_eng))
                ctx->e_locked[k] = 1u;
        }
    }

    ctx->atk_lo = 0; ctx->atk_hi = ctx->playable ? 88 : 127;
    ctx->dec_lo = 0; ctx->dec_hi = 127;
    ctx->sus_lo = 0; ctx->sus_hi = 127;
    ctx->rel_lo = ctx->playable ? 12 : 0; ctx->rel_hi = 127;

    ctx->ed_flt_lo = -64; ctx->ed_flt_hi = 63;
    ctx->ed_shp_lo = -64; ctx->ed_shp_hi = 63;
    ctx->ed_pit_locked = ctx->lock_pitch;
    ctx->ed_pit_lo = (ctx->playable && atonality < 60u) ? -28 : -64;
    ctx->ed_pit_hi = (ctx->playable && atonality < 60u) ?  28 :  63;

    ctx->lrate_lo = 0; ctx->lrate_hi = 127;
    ctx->ld_pit_locked = ctx->lock_pitch;
    ctx->ld_pit_lo = (ctx->playable && atonality < 60u) ? -28 : -64;
    ctx->ld_pit_hi = (ctx->playable && atonality < 60u) ?  28 :  63;
    ctx->ld_flt_lo = -64; ctx->ld_flt_hi = 63;
    ctx->ld_shp_lo = -64; ctx->ld_shp_hi = 63;
    ctx->ld_amp_lo = 0;   ctx->ld_amp_hi = 127;

    ctx->det_locked = ctx->lock_pitch;
    ctx->det_lo = 0;
    ctx->det_hi = ctx->playable ? (int16_t)(40 + ((int32_t)atonality * 87) / 100) : 127;
    ctx->sprd_lo = 0; ctx->sprd_hi = 127;

    d = track_desc(t, P_FTYPE);
    ctx->ftype_lo = d->min;
    ctx->ftype_hi = d->max;
    ctx->ftype_locked = (eng == ENGI_P600 || ctx->ftype_lo >= ctx->ftype_hi || (ctx->playable && atonality < 35u)) ? 1u : 0u;
    ctx->has_f2 = (ul_ext.duell[ti].f2_type != F2_OFF) ? 1u : 0u;

    ul_geno_extract_target(target_mode, branch, &ctx->tgt);
    ctx->eff_inharm = ul_geno_clampf(ctx->tgt.inharm * 0.65f + ((float)atonality * 0.01f) * 0.35f, 0.0f, 1.0f);
}

static void ul_geno_from_track(const ul_geno_ctx_t *ctx, uint32_t ti, ul_geno_cand_t *c)
{
    const track_t *t = ctx->t;
    uint32_t k;
    memset(c, 0, sizeof *c);
    for (k = 0u; k < 8u; k++)
        c->e[k] = t->p[P_E0 + k];
    c->atk = t->p[P_ATK]; c->dec = t->p[P_DEC]; c->sus = t->p[P_SUS]; c->rel = t->p[P_REL];
    c->ed_flt = t->p[P_ED_FLT]; c->ed_pit = t->p[P_ED_PIT]; c->ed_shp = t->p[P_ED_SHP];
    c->lrate  = t->p[P_LRATE];
    c->ld_pit = t->p[P_LD_PIT]; c->ld_flt = t->p[P_LD_FLT];
    c->ld_shp = t->p[P_LD_SHP]; c->ld_amp = t->p[P_LD_AMP];
    c->detune = t->p[P_DETUNE]; c->sprd = t->p[P_SPRD]; c->ftype = t->p[P_FTYPE];
    if (ctx->has_f2) {
        c->f2_cut = (uint8_t)duell_f2_cut_get(&ul_ext.duell[ti]);
        c->f2_res = ul_ext.duell[ti].f2_res;
        c->f2_drv = ul_ext.duell[ti].f2_drv;
    }
    ul_geno_clamp_cand(ctx, c);
}

static void ul_geno_mutate_cand(const ul_geno_ctx_t *ctx, ul_geno_cand_t *c, float step, uint32_t *rng, int explore_wide)
{
    uint32_t k;
    for (k = 0u; k < 8u; k++) {
        if (ctx->e_locked[k])
            continue;
        if (explore_wide && ctx->e_hi[k] > ctx->e_lo[k]) {
            float u = ul_geno_rng_f01(rng);
            if (ctx->e_role[k] == UL_GROLE_CUT)
                u = ul_geno_clampf(ctx->tgt.bright + ul_geno_rng_tri(rng) * 0.35f, 0.0f, 1.0f);
            else if (ctx->e_role[k] == UL_GROLE_INHARM)
                u = ul_geno_clampf(ctx->eff_inharm + ul_geno_rng_tri(rng) * 0.45f, 0.0f, 1.0f);
            c->e[k] = ul_geno_denorm(u, ctx->e_lo[k], ctx->e_hi[k]);
        } else {
            c->e[k] = ul_geno_mut_i16(c->e[k], ctx->e_lo[k], ctx->e_hi[k], step, rng);
        }
    }
    if (explore_wide) {
        c->atk = ul_geno_denorm(ul_geno_clampf(ctx->tgt.atk + ul_geno_rng_tri(rng) * 0.30f, 0.0f, 1.0f), ctx->atk_lo, ctx->atk_hi);
        c->dec = ul_geno_denorm(ul_geno_clampf(ctx->tgt.decay + ul_geno_rng_tri(rng) * 0.35f, 0.0f, 1.0f), ctx->dec_lo, ctx->dec_hi);
        c->sus = ul_geno_denorm(ul_geno_clampf((ctx->target_mode == UL_GENO_GLASS ? ctx->tgt.decay * 0.55f : ctx->tgt.decay) + ul_geno_rng_tri(rng) * 0.40f, 0.0f, 1.0f), ctx->sus_lo, ctx->sus_hi);
        c->rel = ul_geno_denorm(ul_geno_clampf(ctx->tgt.decay * 0.85f + ul_geno_rng_tri(rng) * 0.35f, 0.0f, 1.0f), ctx->rel_lo, ctx->rel_hi);
        c->ed_flt = ul_geno_denorm(ul_geno_clampf(ctx->tgt.bright + ul_geno_rng_tri(rng) * 0.45f, 0.0f, 1.0f), ctx->ed_flt_lo, ctx->ed_flt_hi);
        c->ed_shp = ul_geno_denorm(ul_geno_clampf(0.5f + ul_geno_rng_tri(rng) * (0.25f + 0.25f * ctx->tgt.mod_idx), 0.0f, 1.0f), ctx->ed_shp_lo, ctx->ed_shp_hi);
        c->lrate  = ul_geno_denorm(ul_geno_clampf(ctx->tgt.mod_idx * 0.85f + ul_geno_rng_tri(rng) * 0.35f, 0.0f, 1.0f), ctx->lrate_lo, ctx->lrate_hi);
        c->ld_flt = ul_geno_denorm(ul_geno_clampf(0.5f + ul_geno_rng_tri(rng) * (0.20f + 0.30f * ctx->tgt.mod_idx), 0.0f, 1.0f), ctx->ld_flt_lo, ctx->ld_flt_hi);
        c->ld_shp = ul_geno_denorm(ul_geno_clampf(0.5f + ul_geno_rng_tri(rng) * (0.20f + 0.30f * ctx->tgt.mod_idx), 0.0f, 1.0f), ctx->ld_shp_lo, ctx->ld_shp_hi);
        c->ld_amp = ul_geno_denorm(ul_geno_clampf(ctx->tgt.mod_idx * 0.55f + ul_geno_rng_tri(rng) * 0.30f, 0.0f, 1.0f), ctx->ld_amp_lo, ctx->ld_amp_hi);
        c->sprd   = ul_geno_denorm(ul_geno_rng_f01(rng), ctx->sprd_lo, ctx->sprd_hi);
        if (!ctx->ed_pit_locked)
            c->ed_pit = ul_geno_denorm(ul_geno_clampf(0.5f + ul_geno_rng_tri(rng) * (0.10f + 0.40f * ctx->eff_inharm), 0.0f, 1.0f), ctx->ed_pit_lo, ctx->ed_pit_hi);
        if (!ctx->ld_pit_locked)
            c->ld_pit = ul_geno_denorm(ul_geno_clampf(0.5f + ul_geno_rng_tri(rng) * (0.10f + 0.40f * ctx->eff_inharm), 0.0f, 1.0f), ctx->ld_pit_lo, ctx->ld_pit_hi);
        if (!ctx->det_locked)
            c->detune = ul_geno_denorm(ul_geno_clampf(ctx->eff_inharm + ul_geno_rng_tri(rng) * 0.35f, 0.0f, 1.0f), ctx->det_lo, ctx->det_hi);
        if (!ctx->ftype_locked)
            c->ftype = (int16_t)(ctx->ftype_lo + (int32_t)(ul_geno_rng(rng) % (uint32_t)(ctx->ftype_hi - ctx->ftype_lo + 1)));
    } else {
        c->atk    = ul_geno_mut_i16(c->atk,    ctx->atk_lo,    ctx->atk_hi,    step, rng);
        c->dec    = ul_geno_mut_i16(c->dec,    ctx->dec_lo,    ctx->dec_hi,    step, rng);
        c->sus    = ul_geno_mut_i16(c->sus,    ctx->sus_lo,    ctx->sus_hi,    step, rng);
        c->rel    = ul_geno_mut_i16(c->rel,    ctx->rel_lo,    ctx->rel_hi,    step, rng);
        c->ed_flt = ul_geno_mut_i16(c->ed_flt, ctx->ed_flt_lo, ctx->ed_flt_hi, step, rng);
        c->ed_shp = ul_geno_mut_i16(c->ed_shp, ctx->ed_shp_lo, ctx->ed_shp_hi, step, rng);
        c->lrate  = ul_geno_mut_i16(c->lrate,  ctx->lrate_lo,  ctx->lrate_hi,  step, rng);
        c->ld_flt = ul_geno_mut_i16(c->ld_flt, ctx->ld_flt_lo, ctx->ld_flt_hi, step, rng);
        c->ld_shp = ul_geno_mut_i16(c->ld_shp, ctx->ld_shp_lo, ctx->ld_shp_hi, step, rng);
        c->ld_amp = ul_geno_mut_i16(c->ld_amp, ctx->ld_amp_lo, ctx->ld_amp_hi, step, rng);
        c->sprd   = ul_geno_mut_i16(c->sprd,   ctx->sprd_lo,   ctx->sprd_hi,   step, rng);
        if (!ctx->ed_pit_locked) c->ed_pit = ul_geno_mut_i16(c->ed_pit, ctx->ed_pit_lo, ctx->ed_pit_hi, step, rng);
        if (!ctx->ld_pit_locked) c->ld_pit = ul_geno_mut_i16(c->ld_pit, ctx->ld_pit_lo, ctx->ld_pit_hi, step, rng);
        if (!ctx->det_locked)    c->detune = ul_geno_mut_i16(c->detune, ctx->det_lo,    ctx->det_hi,    step, rng);
        if (!ctx->ftype_locked && (ul_geno_rng(rng) & 7u) == 0u)
            c->ftype = (int16_t)(ctx->ftype_lo + (int32_t)(ul_geno_rng(rng) % (uint32_t)(ctx->ftype_hi - ctx->ftype_lo + 1)));
    }
    if (ctx->has_f2) {
        c->f2_cut = (uint8_t)ul_geno_mut_i16((int16_t)c->f2_cut, ctx->playable ? 28 : 0, 127, step, rng);
        c->f2_res = (uint8_t)ul_geno_mut_i16((int16_t)c->f2_res, 0, ctx->playable ? 102 : 127, step, rng);
        c->f2_drv = (uint8_t)ul_geno_mut_i16((int16_t)c->f2_drv, 0, ctx->playable ? 80 : 127, step, rng);
    }
    ul_geno_clamp_cand(ctx, c);
}

static void ul_geno_crossover(const ul_geno_cand_t *a, const ul_geno_cand_t *b, ul_geno_cand_t *dst, uint32_t *rng)
{
    uint32_t m = ul_geno_rng(rng);
    uint32_t k;
    for (k = 0u; k < 8u; k++)
        dst->e[k] = ((m >> k) & 1u) ? a->e[k] : b->e[k];
    m = ul_geno_rng(rng);
    dst->atk    = (m & (1u << 0)) ? a->atk    : b->atk;
    dst->dec    = (m & (1u << 1)) ? a->dec    : b->dec;
    dst->sus    = (m & (1u << 2)) ? a->sus    : b->sus;
    dst->rel    = (m & (1u << 3)) ? a->rel    : b->rel;
    dst->ed_flt = (m & (1u << 4)) ? a->ed_flt : b->ed_flt;
    dst->ed_pit = (m & (1u << 5)) ? a->ed_pit : b->ed_pit;
    dst->ed_shp = (m & (1u << 6)) ? a->ed_shp : b->ed_shp;
    dst->lrate  = (m & (1u << 7)) ? a->lrate  : b->lrate;
    dst->ld_pit = (m & (1u << 8)) ? a->ld_pit : b->ld_pit;
    dst->ld_flt = (m & (1u << 9)) ? a->ld_flt : b->ld_flt;
    dst->ld_shp = (m & (1u << 10)) ? a->ld_shp : b->ld_shp;
    dst->ld_amp = (m & (1u << 11)) ? a->ld_amp : b->ld_amp;
    dst->detune = (m & (1u << 12)) ? a->detune : b->detune;
    dst->sprd   = (m & (1u << 13)) ? a->sprd   : b->sprd;
    dst->ftype  = (m & (1u << 14)) ? a->ftype  : b->ftype;
    dst->f2_cut = (m & (1u << 15)) ? a->f2_cut : b->f2_cut;
    dst->f2_res = (m & (1u << 16)) ? a->f2_res : b->f2_res;
    dst->f2_drv = (m & (1u << 17)) ? a->f2_drv : b->f2_drv;
    dst->cost   = 0.0f;
}

static int ul_geno_cand_differs(const ul_geno_cand_t *a, const ul_geno_cand_t *b)
{
    uint32_t k;
    for (k = 0u; k < 8u; k++)
        if (a->e[k] != b->e[k]) return 1;
    return a->atk != b->atk || a->dec != b->dec || a->sus != b->sus || a->rel != b->rel ||
           a->ed_flt != b->ed_flt || a->ed_pit != b->ed_pit || a->ed_shp != b->ed_shp ||
           a->lrate != b->lrate || a->ld_pit != b->ld_pit || a->ld_flt != b->ld_flt ||
           a->ld_shp != b->ld_shp || a->ld_amp != b->ld_amp || a->detune != b->detune ||
           a->sprd != b->sprd || a->ftype != b->ftype;
}

static void ul_mut_genopatch(uint32_t ti, uint8_t target_mode_in, uint8_t atonality_in, uint8_t branch_in)
{
    static const float GEN_STEPS[UL_GENO_GEN_N] = {0.42f, 0.24f, 0.12f};
    track_t *t;
    uint8_t target_mode = target_mode_in >= UL_GENO_MODE_N ? (UL_GENO_MODE_N - 1u) : target_mode_in;
    uint8_t atonality = atonality_in > 100u ? 100u : atonality_in;
    uint8_t branch = branch_in > 7u ? 7u : branch_in;
    ul_geno_ctx_t ctx;
    ul_geno_cand_t pop[UL_GENO_POP_N];
    ul_geno_cand_t next_pop[UL_GENO_POP_N];
    ul_geno_cand_t orig_cand;
    uint32_t rng, i, g, k, best_idx;

    ti %= NTRK;
    t = &trk[ti];

    /* Snapshot current track state so UNDO, A/B, and REVERT work natively */
    ul_mut_snapshot(ti);

    ul_geno_init_ctx(&ctx, ti, target_mode, atonality, branch);
    rng = ul_geno_hash32(
        ((uint32_t)(ti & 0xFFu) << 24) ^
        ((uint32_t)(branch & 0xFFu) << 16) ^
        ((uint32_t)(target_mode & 0xFFu) << 8) ^
        (ul_mut_count * 0x9E3779B1u) ^
        0x47454E4Fu
    );

    ul_geno_from_track(&ctx, ti, &orig_cand);
    pop[0] = orig_cand;
    ul_geno_eval(&ctx, &pop[0], 0u);

    for (i = 1u; i < UL_GENO_POP_N; i++) {
        pop[i] = orig_cand;
        ul_geno_mutate_cand(&ctx, &pop[i], i < 8u ? 0.35f : 0.65f, &rng, i >= 8u);
        ul_geno_eval(&ctx, &pop[i], i);
    }

    for (g = 0u; g < UL_GENO_GEN_N; g++) {
        uint8_t used[UL_GENO_POP_N];
        uint32_t elites[UL_GENO_ELITE_N];
        memset(used, 0, sizeof used);
        for (k = 0u; k < UL_GENO_ELITE_N; k++) {
            uint32_t bi = 0u;
            int found = 0;
            for (i = 0u; i < UL_GENO_POP_N; i++) {
                if (used[i]) continue;
                if (!found || pop[i].cost < pop[bi].cost) {
                    bi = i;
                    found = 1;
                }
            }
            used[bi] = 1u;
            elites[k] = bi;
            next_pop[k] = pop[bi];
        }
        for (i = UL_GENO_ELITE_N; i < UL_GENO_POP_N; i++) {
            uint32_t p1 = elites[ul_geno_rng(&rng) % UL_GENO_ELITE_N];
            uint32_t p2 = elites[ul_geno_rng(&rng) % UL_GENO_ELITE_N];
            ul_geno_crossover(&pop[p1], &pop[p2], &next_pop[i], &rng);
            ul_geno_mutate_cand(&ctx, &next_pop[i], GEN_STEPS[g], &rng, 0);
            ul_geno_eval(&ctx, &next_pop[i], i);
        }
        for (i = 0u; i < UL_GENO_POP_N; i++)
            pop[i] = next_pop[i];
    }

    best_idx = 0u;
    for (i = 1u; i < UL_GENO_POP_N; i++) {
        if (pop[i].cost < pop[best_idx].cost)
            best_idx = i;
    }

    /* Guarantee audible evolution when best candidate happens to match baseline */
    if (!ul_geno_cand_differs(&pop[best_idx], &orig_cand)) {
        uint32_t alt_idx = 0u;
        int found = 0;
        for (i = 0u; i < UL_GENO_POP_N; i++) {
            if (!ul_geno_cand_differs(&pop[i], &orig_cand))
                continue;
            if (!found || pop[i].cost < pop[alt_idx].cost) {
                alt_idx = i;
                found = 1;
            }
        }
        if (found) {
            best_idx = alt_idx;
        } else {
            ul_geno_mutate_cand(&ctx, &pop[best_idx], 0.30f, &rng, 0);
        }
    }

    fm1_irq_off();
    for (k = 0u; k < 8u; k++)
        t->p[P_E0 + k] = pop[best_idx].e[k];
    t->p[P_ATK]    = pop[best_idx].atk;
    t->p[P_DEC]    = pop[best_idx].dec;
    t->p[P_SUS]    = pop[best_idx].sus;
    t->p[P_REL]    = pop[best_idx].rel;
    t->p[P_ED_FLT] = pop[best_idx].ed_flt;
    t->p[P_ED_PIT] = pop[best_idx].ed_pit;
    t->p[P_ED_SHP] = pop[best_idx].ed_shp;
    t->p[P_LRATE]  = pop[best_idx].lrate;
    t->p[P_LD_PIT] = pop[best_idx].ld_pit;
    t->p[P_LD_FLT] = pop[best_idx].ld_flt;
    t->p[P_LD_SHP] = pop[best_idx].ld_shp;
    t->p[P_LD_AMP] = pop[best_idx].ld_amp;
    t->p[P_DETUNE] = pop[best_idx].detune;
    t->p[P_SPRD]   = pop[best_idx].sprd;
    t->p[P_FTYPE]  = pop[best_idx].ftype;
    if (ctx.has_f2) {
        duell_f2_cut_set(&ul_ext.duell[ti], (int32_t)pop[best_idx].f2_cut);
        ul_ext.duell[ti].f2_res = pop[best_idx].f2_res;
        ul_ext.duell[ti].f2_drv = pop[best_idx].f2_drv;
    }
    ul_mut_enforce_playable(t, ti, (uint8_t)(UL_MG_OSC | UL_MG_FLT | UL_MG_ENV | UL_MG_MOD), ctx.guard);
    fm1_irq_on();

    ul_mut_last_sect = UL_MUT_ALL;
    ul_mut_count++;
    ui.force = 1;
}

static int ul_mut_crv_handle(const uint8_t *a, uint32_t n, void (*emit_b)(uint8_t))
{
    uint32_t sub = (a && n >= 2u) ? (uint32_t)a[1] : 0u;
    uint32_t ti = (a && n >= 3u) ? ((uint32_t)a[2] % NTRK) : (song.sel % NTRK);
    const ul_mut_cfg_t *c;
    switch (sub) {
    case 0u: /* GET */
        break;
    case 1u: /* SET: [91, 1, ti, mask_lo7, mask_hi1, intensity_pct(5..100), guard_flags] */
        if (n >= 7u) {
            uint8_t mask = (uint8_t)((a[3] & 0x7Fu) | ((a[4] & 1u) << 7));
            uint8_t inten = (uint8_t)clamp((int32_t)(a[5] & 0x7Fu), UL_MUT_INTENSITY_MIN, UL_MUT_INTENSITY_MAX);
            uint8_t guard = (uint8_t)(a[6] & 0x07u);
            ul_mut_set_cfg(ti, mask, inten, guard);
            ui.force = 1;
        }
        break;
    case 2u: /* MUTATE_NOW: [91, 2, ti, (optional overrides mask_lo7, mask_hi1, inten, guard)] */
        if (n >= 7u) {
            uint8_t mask = (uint8_t)((a[3] & 0x7Fu) | ((a[4] & 1u) << 7));
            uint8_t inten = (uint8_t)clamp((int32_t)(a[5] & 0x7Fu), UL_MUT_INTENSITY_MIN, UL_MUT_INTENSITY_MAX);
            uint8_t guard = (uint8_t)(a[6] & 0x07u);
            ul_mut_set_cfg(ti, mask, inten, guard);
        }
        ul_mut_apply_masked(ti);
        break;
    case 3u: /* UNDO: [91, 3, ti] */
        (void)ul_mut_undo_trk(ti);
        break;
    case 4u: /* AB_TOGGLE: [91, 4, ti] */
        (void)ul_mut_ab_toggle(ti);
        break;
    case 5u: /* REVERT_ORIG: [91, 5, ti] */
        (void)ul_mut_revert_orig(ti);
        break;
    case 6u: /* GENOPATCH: [91, 6, ti, target_mode(0..4), atonality(0..100), branch(0..7)] */
        {
            uint8_t mode = (n >= 4u) ? (uint8_t)clamp((int32_t)(a[3] & 0x7Fu), 0, UL_GENO_MODE_N - 1) : 0u;
            uint8_t aton = (n >= 5u) ? (uint8_t)clamp((int32_t)(a[4] & 0x7Fu), 0, 100) : 35u;
            uint8_t br   = (n >= 6u) ? (uint8_t)clamp((int32_t)(a[5] & 0x7Fu), 0, 7) : 0u;
            ul_mut_genopatch(ti, mode, aton, br);
        }
        break;
    default:
        break;
    }
    c = ul_mut_cfg_ptr(ti);
    if (emit_b) {
        emit_b(91u & 0x7Fu);
        emit_b((uint8_t)(ti & 0x7Fu));
        emit_b((uint8_t)(c->group_mask & 0x7Fu));
        emit_b((uint8_t)((c->group_mask >> 7) & 0x01u));
        emit_b((uint8_t)(c->intensity_pct & 0x7Fu));
        emit_b((uint8_t)(c->guard_flags & 0x7Fu));
        emit_b((uint8_t)(ul_mut_undo_count(ti) & 0x7Fu));
        emit_b((uint8_t)(ul_mut_ab_active(ti) ? 1u : 0u));
        emit_b((uint8_t)(ul_mut_orig_avail(ti) ? 1u : 0u));
        emit_b((uint8_t)(ul_mut_count & 0x7Fu));
    }
    return 1;
}

#endif /* UL_MUTATOR_C */
