/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.26 Full-Scene Morphing A<->B (all 8 tracks) + 60 fps RT Modulation Telemetry Publisher */
#ifndef UNLEASHED_UL_SCENE_MORPH_C
#define UNLEASHED_UL_SCENE_MORPH_C

static const uint8_t UL_SM_PIDS[UL_SM_NP] = {
    P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7,
    P_ATK, P_DEC, P_SUS, P_REL,
    P_LEVEL, P_PAN, P_DIST, P_CHOR, P_DLY, P_REV,
    P_LD_FLT, P_LD_SHP, P_LD_PIT, P_ED_FLT, P_ED_SHP, P_LRATE
};

static void ul_scene_morph_capture(uint32_t slot)
{
    uint32_t s = slot % UL_SM_SLOTS, ti, k;
    ul_scene_snap_t *sn = &ul_scene_snaps[s];
    for (ti = 0u; ti < NTRK; ti++) {
        const track_t *t = &trk[ti];
        sn->eng[ti] = (uint8_t)(t->eng_req % NENGINES);
        for (k = 0u; k < UL_SM_NP; k++)
            sn->p[ti][k] = t->p[UL_SM_PIDS[k]];
    }
    sn->valid = 1u;
}

static void ul_scene_morph_set(uint32_t slot_a, uint32_t slot_b, float pos01, uint8_t en)
{
    if (pos01 < 0.0f) pos01 = 0.0f;
    if (pos01 > 1.0f) pos01 = 1.0f;
    ul_scene_morph.slot_a = (uint8_t)(slot_a % UL_SM_SLOTS);
    ul_scene_morph.slot_b = (uint8_t)(slot_b % UL_SM_SLOTS);
    ul_scene_morph.target_pos = pos01;
    ul_scene_morph.active = en ? 1u : 0u;
    if (!en)
        ul_scene_morph.cur_pos = pos01;
}

static void ul_scene_morph_block_step(void)
{
    uint32_t ti;
    float bias = 0.0f;
    if (!ul_scene_morph.active)
        return;
    for (ti = 0u; ti < NTRK; ti++) {
        bias += ul_scene_morph.smat_bias_trk[ti];
        ul_scene_morph.smat_bias_trk[ti] = 0.0f;
    }
    float tgt = ul_scene_morph.target_pos + bias;
    if (tgt < 0.0f) tgt = 0.0f;
    if (tgt > 1.0f) tgt = 1.0f;
    /* Smooth ~25 ms 1-pole transition at block rate (before MC_SUBMIT so all workers see identical cur_pos) */
    ul_scene_morph.cur_pos += (tgt - ul_scene_morph.cur_pos) * 0.14f;
    if (ul_scene_morph.cur_pos < 0.0f) ul_scene_morph.cur_pos = 0.0f;
    if (ul_scene_morph.cur_pos > 1.0f) ul_scene_morph.cur_pos = 1.0f;
}

static inline int ul_sm_is_enum_pid(const track_t *t, uint32_t pid)
{
    if (pid >= P_E0 && pid <= P_E7) {
        const engine_t *e = ENGINES[t->engine % NENGINES];
        if (e && e->edit[pid - P_E0].fmt == F_ENUM)
            return 1;
    }
    return 0;
}

static void ul_scene_morph_begin(track_t *t, uint32_t ti)
{
    uint32_t k;
    ti %= NTRK;
    ul_scene_morph.bak_valid[ti] = 0u;
    if (!ul_scene_morph.active)
        return;
    const ul_scene_snap_t *sa = &ul_scene_snaps[ul_scene_morph.slot_a % UL_SM_SLOTS];
    const ul_scene_snap_t *sb = &ul_scene_snaps[ul_scene_morph.slot_b % UL_SM_SLOTS];
    if (!sa->valid || !sb->valid)
        return;
    float pos = ul_scene_morph.cur_pos;
    for (k = 0u; k < UL_SM_NP; k++) {
        uint32_t pid = UL_SM_PIDS[k];
        ul_scene_morph.bak[ti][k] = t->p[pid];
        if (ul_sm_is_enum_pid(t, pid))
            continue;
        /* Only morph engine-specific E0..E7 when track engine matches snapshot pair */
        if (pid >= P_E0 && (sa->eng[ti] != sb->eng[ti] || sa->eng[ti] != (t->eng_req % NENGINES)))
            continue;
        const param_desc_t *pd = (pid >= P_E0) ? &ENGINES[t->engine % NENGINES]->edit[pid - P_E0] : &TP[pid];
        if (pd->max <= pd->min)
            continue;
        float vf = (float)sa->p[ti][k] + ((float)sb->p[ti][k] - (float)sa->p[ti][k]) * pos;
        int32_t vi = (int32_t)(vf + (vf >= 0.0f ? 0.5f : -0.5f));
        t->p[pid] = (int16_t)clamp(vi, pd->min, pd->max);
#if !defined(__PI32V2__)
        ul_pf_set(t, pid, vf, pd->min, pd->max);
#endif
    }
    ul_scene_morph.bak_valid[ti] = 1u;
}

static void ul_scene_morph_end(track_t *t, uint32_t ti)
{
    uint32_t k;
    ti %= NTRK;
    if (!ul_scene_morph.bak_valid[ti])
        return;
    for (k = 0u; k < UL_SM_NP; k++)
        t->p[UL_SM_PIDS[k]] = ul_scene_morph.bak[ti][k];
    ul_scene_morph.bak_valid[ti] = 0u;
}

static void ul_scene_morph_bake(void)
{
    uint32_t ti, k;
    const ul_scene_snap_t *sa = &ul_scene_snaps[ul_scene_morph.slot_a % UL_SM_SLOTS];
    const ul_scene_snap_t *sb = &ul_scene_snaps[ul_scene_morph.slot_b % UL_SM_SLOTS];
    if (!sa->valid || !sb->valid) {
        ul_scene_morph.active = 0u;
        return;
    }
    float pos = ul_scene_morph.cur_pos;
    for (ti = 0u; ti < NTRK; ti++) {
        track_t *t = &trk[ti];
        for (k = 0u; k < UL_SM_NP; k++) {
            uint32_t pid = UL_SM_PIDS[k];
            if (ul_sm_is_enum_pid(t, pid))
                continue;
            if (pid >= P_E0 && (sa->eng[ti] != sb->eng[ti] || sa->eng[ti] != (t->eng_req % NENGINES)))
                continue;
            const param_desc_t *pd = (pid >= P_E0) ? &ENGINES[t->engine % NENGINES]->edit[pid - P_E0] : &TP[pid];
            if (pd->max <= pd->min)
                continue;
            float vf = (float)sa->p[ti][k] + ((float)sb->p[ti][k] - (float)sa->p[ti][k]) * pos;
            t->p[pid] = (int16_t)clamp((int32_t)(vf + (vf >= 0.0f ? 0.5f : -0.5f)), pd->min, pd->max);
        }
    }
    ul_scene_morph.active = 0u;
}

static inline int16_t ul_rt_base_of(uint32_t ti, uint32_t pid, int16_t cur_val)
{
    uint32_t j;
    if (ul_scene_morph.bak_valid[ti]) {
        for (j = 0u; j < UL_SM_NP; j++)
            if (UL_SM_PIDS[j] == pid)
                return ul_scene_morph.bak[ti][j];
    }
    for (j = 0u; j < sm_bak_n[ti]; j++) {
        if (sm_bak_id[ti][j] == pid)
            return sm_bak_p[ti][j];
    }
    return cur_val;
}

/* Publish lock-free 40-float modulation telemetry snapshot for active track ti (60 fps UI rings) */
static void ul_rt_telem_publish(const track_t *t, uint32_t ti)
{
    ul_rt_telem_t *dst;
    const engine_t *e = ENGINES[t->engine % NENGINES];
    uint32_t k, vi, act_v = 0u, i;
    float lfo1_f = (float)sm_read_block_src(t, ti, SM_SRC_LFO) * (1.0f / 32768.0f);
    float v_cut_d = 0.0f, v_shp_d = 0.0f;
    ul_rt_telem_write_begin(&dst);

    /* Accumulate voice-level SM_DST_CUT / SM_DST_SHP modulation so cutoff/shape knobs glow live */
    if (ul_smat_has[ti] & 2u) {
        for (i = 0u; i < UL_SMAT_SLOTS; i++) {
            const ul_smod_slot_t *sl = &ul_smat[ti][i];
            if (!sl->src || !sl->dst || (sl->flags & SM_FLG_BYPASS) || !ul_smat_eff_amt[ti][i]) continue;
            if (sl->dst == SM_DST_CUT) v_cut_d += (float)ul_smat_out[ti][i] * (1.0f / 32768.0f);
            else if (sl->dst == SM_DST_SHP) v_shp_d += (float)ul_smat_out[ti][i] * (1.0f / 32768.0f);
        }
        const ul_xyz_trk_t *xc = &ul_xyz_cfg[ti];
        for (i = 0u; i < 3u; i++) {
            uint8_t zd = i == 0u ? xc->x_dst : (i == 1u ? xc->y_dst : xc->z_dst);
            int8_t  za = i == 0u ? xc->x_amt : (i == 1u ? xc->y_amt : xc->z_amt);
            if (!zd || !za) continue;
            float xv = (float)((ul_xyz_cur[ti][i] * za) / 100) * (1.0f / 32768.0f);
            if (zd == SM_DST_CUT) v_cut_d += xv;
            else if (zd == SM_DST_SHP) v_shp_d += xv;
        }
    }
    uint32_t cslot = ul_cut_slot_of(t->engine);
    for (k = 0u; k < 8u; k++) {
        uint32_t pid = P_E0 + k;
        int16_t base = ul_rt_base_of(ti, pid, t->p[pid]);
        int32_t rng = e->edit[k].max - e->edit[k].min;
        float d = (rng > 0) ? ((float)(t->p[pid] - base) / (float)rng) : 0.0f;
        if (k == cslot) d += v_cut_d;
        if (k == 1u) d += v_shp_d * 0.5f;
        if (d < -1.0f) d = -1.0f;
        if (d > 1.0f) d = 1.0f;
        dst->deck_delta[k] = d;
    }
    for (k = 0u; k < 4u; k++) {
        uint32_t kid = e->knob[k];
        float d = 0.0f;
        if (kid >= P_E0 && kid <= P_E7) {
            d = dst->deck_delta[kid - P_E0];
        } else if (kid < P_COUNT) {
            int16_t base = ul_rt_base_of(ti, kid, t->p[kid]);
            int32_t rng = TP[kid].max - TP[kid].min;
            if (rng > 0)
                d = (float)(t->p[kid] - base) / (float)rng;
        }
        dst->ws_knob_delta[k] = d;
        dst->ws_knob_delta[4u + k] = dst->deck_delta[k];
    }
    static const uint8_t DECK_EXTRA_PIDS[10] = {
        P_ATK, P_DEC, P_SUS, P_REL, P_LEVEL, P_PAN, P_DIST, P_CHOR, P_DLY, P_REV
    };
    for (k = 0u; k < 10u; k++) {
        uint32_t pid = DECK_EXTRA_PIDS[k];
        int16_t base = ul_rt_base_of(ti, pid, t->p[pid]);
        int32_t rng = TP[pid].max - TP[pid].min;
        float d = (rng > 0) ? ((float)(t->p[pid] - base) / (float)rng) : 0.0f;
        if (d < -1.0f) d = -1.0f;
        if (d > 1.0f) d = 1.0f;
        dst->deck_delta[8u + k] = d;
    }
    dst->deck_delta[18] = lfo1_f;
    dst->deck_delta[19] = ul_scene_morph.active ? ul_scene_morph.cur_pos : 0.0f;

    dst->mod_src[0] = lfo1_f;
    dst->mod_src[1] = (float)sm_read_block_src(t, ti, SM_SRC_LFO2) * (1.0f / 32768.0f);
    dst->mod_src[2] = (float)t->v[t->m_vi % NVOICE].env * (1.0f / 16777216.0f);
    dst->mod_src[3] = (float)ul_mseg_val_of(ti, t->m_vi % NVOICE) * (1.0f / 32768.0f);
    dst->mod_src[4] = (float)ul_xyz_cur[ti][0] * (1.0f / 32768.0f);
    dst->mod_src[5] = (float)ul_xyz_cur[ti][1] * (1.0f / 32768.0f);
    dst->mod_src[6] = (float)ul_xyz_cur[ti][2] * (1.0f / 32768.0f);
    dst->mod_src[7] = ul_scene_morph.active ? ul_scene_morph.cur_pos : 0.0f;

    for (vi = 0u; vi < NVOICE; vi++)
        if (t->v[vi].active)
            act_v++;
    dst->aux[0] = (float)act_v;
    dst->aux[1] = (float)ul_resamp_pct();
    dst->aux[2] = (float)ul_resamp.state;
    dst->aux[3] = ul_scene_morph.cur_pos;

    for (k = 0u; k < NTRK && k < 8u; k++) {
        float pk = (float)trk[k].peak * (1.0f / 32768.0f);
        if (pk < 0.0f) pk = 0.0f;
        if (pk > 1.5f) pk = 1.5f;
        dst->trk_peak[k] = pk;
    }

    ul_rt_telem_write_commit();

    /* Publish 36-byte lock-free active notes + HOLD state snapshot */
    {
        ul_rt_notes_t *nd;
        uint32_t tk, ntot_v = 0u, flags = 0u;
        ul_rt_notes_write_begin(&nd);
        nd->note_mask[0] = nd->note_mask[1] = nd->note_mask[2] = nd->note_mask[3] = 0u;
        nd->sel_mask[0]  = nd->sel_mask[1]  = nd->sel_mask[2]  = nd->sel_mask[3]  = 0u;
        for (tk = 0u; tk < NTRK; tk++) {
            const track_t *tr = &trk[tk];
            if (tr->p[P_AMODE] && tr->p[P_AHOLD]) flags |= (1u << 9);
            if (tr->engine == ENGI_DRONE && drone_st[tk % NPART].latched) {
                flags |= (1u << 8) | (1u << (tk & 7u));
            }
            for (vi = 0u; vi < NVOICE; vi++) {
                if (tr->v[vi].active && tr->v[vi].note < 128u) {
                    uint8_t nn = tr->v[vi].note;
                    nd->note_mask[nn >> 5] |= (1u << (nn & 31u));
                    if (tk == ti)
                        nd->sel_mask[nn >> 5] |= (1u << (nn & 31u));
                    ntot_v++;
                }
            }
        }
        if (ntot_v > 255u) ntot_v = 255u;
        flags |= (ntot_v << 16);
        {
            int32_t oct_c = song.octave < -4 ? -4 : (song.octave > 4 ? 4 : song.octave);
            flags |= (1u << 14) | ((uint32_t)(oct_c + 4) << 10);
        }
        nd->flags = flags;
        ul_rt_notes_write_commit();
    }
}

#endif /* UNLEASHED_UL_SCENE_MORPH_C */
