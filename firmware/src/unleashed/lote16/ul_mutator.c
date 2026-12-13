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
