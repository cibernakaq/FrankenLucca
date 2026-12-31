/* SPDX-License-Identifier: GPL-3.0-only */
/* Unleashed page reset & category helpers — extracted from ui.c (Ola R8 unity-build split). */

static void ul_reset_page_fields(track_t *t, uint32_t pg_idx, const ul_preset_base_t *b)
{
    uint32_t ti = trk_index(t) % NTRK, slot;
    if (pg_idx == 0xFFu) {
        if (home_levels()) {
            int16_t cur_lvl = t->p[P_LEVEL];
            int16_t cand = (b && b->valid) ? b->p[P_LEVEL] : TP[P_LEVEL].def;
            t->p[P_LEVEL] = cand >= 80 ? cand : (cur_lvl >= 80 ? cur_lvl : 100);
            t->p[P_MUTE] = 0;
        } else {
            for (slot = 0u; slot < 8u; slot++) {
                track_t *ht = t;
                int is_lvl = 0;
                uint32_t id = ul_home_slot_param(slot, &ht, &is_lvl);
                if (!ht || id >= P_COUNT)
                    continue;
                if (id == P_LEVEL) {
                    int16_t cur_lvl = ht->p[P_LEVEL];
                    int16_t cand = (ht == t && b && b->valid) ? b->p[P_LEVEL] : TP[P_LEVEL].def;
                    ht->p[P_LEVEL] = cand >= 80 ? cand : (cur_lvl >= 80 ? cur_lvl : 100);
                } else if (id == P_MUTE) {
                    ht->p[P_MUTE] = 0;
                } else {
                    const ul_preset_base_t *hb = &ul_preset_base[trk_index(ht) % NTRK];
                    ht->p[id] = (hb && hb->valid) ? hb->p[id] : track_desc(ht, id)->def;
                }
            }
        }
        return;
    }
    if (pg_idx >= NPAGES)
        return;
    {
        const page_t *pg = &PAGES[pg_idx];
        for (slot = 0u; slot < 4u; slot++) {
            uint32_t id = pg->id[slot];
            if (id == 0xFFu)
                continue;
            if (pg->scope == SC_GLOBAL) {
                if ((id >= G_DTIME && id <= G_CDEPTH) || id == G_RTYPE || id == G_DRLVL || id == G_DRREV) {
                    if (id >= G_CRATE && id <= G_DRREV && b && b->valid)
                        song.g[id] = b->g_fx[id - G_CRATE];
                    else
                        song.g[id] = GP[id].def;
                }
            } else if (pg->scope == SC_TRACK || pg->scope == SC_ENGINE) {
                uint32_t pid = (pg->graph == GR_MOD) ? (id + 3u * mod_ui_slot) : id;
                if (pid < P_COUNT) {
                    if (pid == P_LEVEL) {
                        int16_t cur_lvl = t->p[P_LEVEL];
                        int16_t cand = (b && b->valid) ? b->p[P_LEVEL] : TP[P_LEVEL].def;
                        t->p[P_LEVEL] = cand >= 80 ? cand : (cur_lvl >= 80 ? cur_lvl : 100);
                    } else if (pid == P_MUTE) {
                        t->p[P_MUTE] = 0;
                    } else {
                        t->p[pid] = (b && b->valid) ? b->p[pid] : track_desc(t, pid)->def;
                    }
                }
            }
        }
        if (pg->scope == SC_TRK) {
            static const uint8_t MIX_ID[4] = {P_LEVEL, P_PAN, P_REV, P_MUTE};
            for (slot = 0u; slot < 4u; slot++) {
                uint32_t pid = MIX_ID[slot];
                if (pid == P_LEVEL) {
                    int16_t cur_lvl = t->p[P_LEVEL];
                    int16_t cand = (b && b->valid) ? b->p[P_LEVEL] : TP[P_LEVEL].def;
                    t->p[P_LEVEL] = cand >= 80 ? cand : (cur_lvl >= 80 ? cur_lvl : 100);
                } else if (pid == P_MUTE) {
                    t->p[P_MUTE] = 0;
                } else {
                    t->p[pid] = (b && b->valid) ? b->p[pid] : TP[pid].def;
                }
            }
        }
        switch (pg->graph) {
        case GR_INS:
            crv_filt[ti] = (b && b->valid) ? b->crv_filt : 0;
            ins_ul_reset(0u, ti);
            break;
        case GR_INS2:
        case GR_INS2M:
            if (b && b->valid) ul_ext.ins2[ti] = b->ins2;
            else memset(&ul_ext.ins2[ti], 0, sizeof ul_ext.ins2[ti]);
            ins_ul_reset(1u, ti);
            break;
        case GR_INS3:
        case GR_INS3M:
            if (b && b->valid) ul_ins3[ti] = b->ins3;
            else memset(&ul_ins3[ti], 0, sizeof ul_ins3[ti]);
            ins_ul_reset(2u, ti);
            break;
        case GR_VOCOD:
            if (b && b->valid) ul_voc_cfg[ti] = b->voc;
            else memset(&ul_voc_cfg[ti], 0, sizeof ul_voc_cfg[ti]);
            break;
        case GR_DUAL_A:
        case GR_DUAL_B:
            if (b && b->valid) ul_dual_cfg[ti] = b->dual;
            else memset(&ul_dual_cfg[ti], 0, sizeof ul_dual_cfg[ti]);
            break;
        case GR_SMAT:
            if (b && b->valid) memcpy(ul_smat[ti], b->smat, sizeof ul_smat[ti]);
            else memset(ul_smat[ti], 0, sizeof ul_smat[ti]);
            ul_smat_refresh_flags(ti);
            break;
        case GR_SHAPER:
            if (b && b->valid) ul_ar_cfg[ti] = b->ar;
            else memset(&ul_ar_cfg[ti], 0, sizeof ul_ar_cfg[ti]);
            break;
        case GR_MSEG:
            if (b && b->valid) ul_mseg_cfg[ti] = b->mseg;
            else memset(&ul_mseg_cfg[ti], 0, sizeof ul_mseg_cfg[ti]);
            break;
        case GR_XYZ:
        case GR_XYZ_MAP:
            if (b && b->valid) ul_xyz_cfg[ti] = b->xyz;
            else memset(&ul_xyz_cfg[ti], 0, sizeof ul_xyz_cfg[ti]);
            break;
        case GR_LFO2A:
        case GR_LFO2B:
            if (b && b->valid) {
                lfo2_cfg[ti] = b->lfo2;
            } else {
                memset(&lfo2_cfg[ti], 0, sizeof lfo2_cfg[ti]);
                lfo2_cfg[ti].p[L2_RATE] = 48u;
            }
            break;
        case GR_SUB:
            ul_ext.duell[ti].sub_lvl = (b && b->valid) ? b->duell.sub_lvl : 0u;
            ul_ext.duell[ti].sub_wave = (b && b->valid) ? b->duell.sub_wave : 0u;
            ul_ext.duell[ti].sub_oct = (b && b->valid) ? b->duell.sub_oct : 0u;
            ul_ext.duell[ti].sub_harm = (b && b->valid) ? b->duell.sub_harm : 0u;
            break;
        case GR_TWIN1:
            ul_ext.duell[ti].f2_type = (b && b->valid) ? b->duell.f2_type : 0u;
            ul_ext.duell[ti].f2_cut_off = (b && b->valid) ? b->duell.f2_cut_off : 0;
            ul_ext.duell[ti].f2_res = (b && b->valid) ? b->duell.f2_res : 0u;
            ul_ext.duell[ti].f2_drv = (b && b->valid) ? b->duell.f2_drv : 0u;
            break;
        case GR_TWIN2:
            ul_ext.duell[ti].f2_route = (b && b->valid) ? b->duell.f2_route : 0u;
            ul_ext.duell[ti].f2_blend = (b && b->valid) ? b->duell.f2_blend : 0;
            ul_ext.duell[ti].f2_env = (b && b->valid) ? b->duell.f2_env : 0;
            ul_ext.duell[ti].f2_ktrk = (b && b->valid) ? b->duell.f2_ktrk : 0u;
            ul_ext.duell[ti].f2_link = (b && b->valid) ? b->duell.f2_link : 0u;
            break;
        case GR_CYC1:
            ul_ext.duell[ti].cyc_mode = (b && b->valid) ? b->duell.cyc_mode : 0u;
            ul_ext.duell[ti].cyc_rise_off = (b && b->valid) ? b->duell.cyc_rise_off : 0;
            ul_ext.duell[ti].cyc_fall_off = (b && b->valid) ? b->duell.cyc_fall_off : 0;
            ul_ext.duell[ti].cyc_curve = (b && b->valid) ? b->duell.cyc_curve : 0;
            break;
        case GR_CYC2:
            ul_ext.duell[ti].cyc_sync = (b && b->valid) ? b->duell.cyc_sync : 0u;
            break;
        case GR_VOICE4:
            ul_ext.duell[ti].drift = (b && b->valid) ? b->duell.drift : 0u;
            ul_ext.duell[ti].trim_off = (b && b->valid) ? b->duell.trim_off : 0;
            break;
        case GR_FUMI_ART:
            if (b && b->valid) ul_ext.fumi[ti] = b->fumi;
            else memset(&ul_ext.fumi[ti], 0, sizeof ul_ext.fumi[ti]);
            break;
        case GR_SK_ENV2:
            ul_ext.sk[ti].eg2_atk = (b && b->valid) ? b->sk.eg2_atk : 0u;
            ul_ext.sk[ti].eg2_dec = (b && b->valid) ? b->sk.eg2_dec : 0u;
            ul_ext.sk[ti].eg2_sus = (b && b->valid) ? b->sk.eg2_sus : 0u;
            ul_ext.sk[ti].eg2_rel = (b && b->valid) ? b->sk.eg2_rel : 0u;
            break;
#ifdef UNLEASHED_VAPRO_DSP_DONE
        case GR_VAPRO_PRO:
            if (b && b->valid) ul_vapro_cfg[ti] = b->vapro;
            else {
                memset(&ul_vapro_cfg[ti], 0, sizeof ul_vapro_cfg[ti]);
                vp_rt[ti].synced = 0u;
                ul_vapro_ensure_defaults();
            }
            ul_vapro_dirty = 1u;
            break;
#endif
#ifdef UNLEASHED_UL_HYPER8_STATE_H
        case GR_H8_TMPL:
            if (b && b->valid) ul_h8_cfg[ti] = b->h8;
            else memset(&ul_h8_cfg[ti], 0, sizeof ul_h8_cfg[ti]);
            h8_eff[ti].ok = 0u;
            break;
#endif
#ifdef UNLEASHED_UL_FAUNA2_STATE_H
        case GR_FAUNA_PRO:
            if (b && b->valid) ul_fna2_cfg[ti] = b->fna2;
            else fna2_reset_defaults(ti);
            break;
#endif
        default:
            break;
        }
    }
}

static uint32_t ul_reset_apply(uint32_t ti, uint32_t mode)
{
    track_t *t = &trk[ti % NTRK];
    const ul_preset_base_t *b = &ul_preset_base[ti % NTRK];
    uint8_t old_eng;
    int16_t old_voice, prev_level;
    uint32_t i, eff_mode = mode;
    ti %= NTRK;
    if (mode == 3u)
        return b->valid ? 0u : 1u;
    if (mode > 3u)
        return 1u;
    if (eff_mode == 0u && ul_mut_has_active_mutation(ti)) {
        if (b->valid) {
            eff_mode = 2u;
        } else {
            ul_mut_revert_orig(ti);
            return 0u;
        }
    }
    if (eff_mode == 2u && !b->valid)
        return 1u;
    old_eng = t->eng_req;
    old_voice = t->p[P_VOICE];
    prev_level = t->p[P_LEVEL];
    ul_base_skip = 1u;
    load_begin(t, UNDO_SOUND);
    fm1_irq_off();
    if (eff_mode == 0u) {
        ul_reset_page_fields(t, ui.home ? 0xFFu : ui.page, b);
    } else if (eff_mode == 1u) {
        uint32_t fam = ui.home ? (uint32_t)FAM_TRK : (uint32_t)cur_page()->fam;
        for (i = 0u; i < NPAGES; i++)
            if (PAGES[i].fam == fam && page_visible(i))
                ul_reset_page_fields(t, i, b);
        if (ui.home)
            ul_reset_page_fields(t, 0xFFu, b);
    } else {
        t->eng_req = b->eng_req;
        t->preset = b->preset;
        t->user = b->user;
        trk_init_flag[ti] = b->trk_init;
        trk_ext_lib[ti] = b->ext_lib;
        for (i = 0u; i < P_COUNT; i++)
            if (!param_kept(i))
                t->p[i] = b->p[i];
        ul_ext.duell[ti] = b->duell;
        ul_ext.ins2[ti] = b->ins2;
        ul_ext.p6[ti] = b->p6;
        ul_ext.fumi[ti] = b->fumi;
        ul_ext.sk[ti] = b->sk;
        crv_filt[ti] = b->crv_filt;
        lfo2_cfg[ti] = b->lfo2;
        ul_dual_cfg[ti] = b->dual;
        ul_ins3[ti] = b->ins3;
        ul_voc_cfg[ti] = b->voc;
        memcpy(ul_smat[ti], b->smat, sizeof ul_smat[ti]);
        ul_smat_refresh_flags(ti);
        ul_ar_cfg[ti] = b->ar;
        ul_mseg_cfg[ti] = b->mseg;
        ul_xyz_cfg[ti] = b->xyz;
        ins_ul_reset(0u, ti);
        ins_ul_reset(1u, ti);
        ins_ul_reset(2u, ti);
#ifdef UNLEASHED_UL_VOXPRO_STATE_H
        ul_vxp2_cfg[ti] = b->vxp2;
#endif
#ifdef UNLEASHED_UL_HYPER8_STATE_H
        ul_h8_cfg[ti] = b->h8;
        h8_eff[ti].ok = 0u;
#endif
#ifdef UNLEASHED_VAPRO_DSP_DONE
        ul_vapro_cfg[ti] = b->vapro;
        ul_vapro_dirty = 1u;
#endif
#ifdef UNLEASHED_UL_SURGE2_STATE_H
        ul_sx2_cfg[ti] = b->sx2;
        ul_sx2_active[ti] = b->sx2_active;
#endif
        song.g[G_CRATE] = b->g_fx[0];
        song.g[G_CDEPTH] = b->g_fx[G_CDEPTH - G_CRATE];
        song.g[G_RTYPE] = b->g_fx[G_RTYPE - G_CRATE];
        song.g[G_DRLVL] = b->g_fx[G_DRLVL - G_CRATE];
        song.g[G_DRREV] = b->g_fx[G_DRREV - G_CRATE];
#ifdef UNLEASHED_UL_WHEEL_B3_C
        ul_wheel_b3_reset(ti);
#endif
#ifdef UNLEASHED_ENG_SUBHARM_C
        ul_subharm_reset(ti);
#endif
        ul_mut_on_reset(ti, 1);
        ui.mph_pos = 0u;
    }
    if (t->p[P_LEVEL] < 80)
        t->p[P_LEVEL] = prev_level >= 80 ? prev_level : 100;
    t->p[P_MUTE] = 0;
    t->mw = 0u;
    if (song.master_q12 == 0) {
        if (ul_master_pot_sync <= 0) {
            song.master_q12 = master_of_pot(768u);
            ul_master_pot_sync = -1;
        } else {
            song.master_q12 = master_of_pot((uint32_t)ul_master_pot_sync);
        }
    }
    if (t->eng_req != old_eng || t->p[P_VOICE] != old_voice)
        panic_req |= (uint8_t)(1u << ti);
    fm1_irq_on();
    if (eff_mode == 2u) {
        fm6_set_patch(ti, b->fm6);
        fm6_slot[ti] = b->fm6_slot;
        fm6_own_ok &= (uint8_t)~(1u << ti);
        ui_message("PRESET RESET");
    }
    load_end(t);
    ul_base_skip = 0u;
    if (t == TSEL)
        sync_reload = 1;
    ui.force = 1;
    return 0u;
}

/* Universal Sound Morph & Mutate (ported from Guru-600 and extended to all 48 engines):
 * Interpolates parameters between A (track snapshot when leaving 0%) and B (preset or matching
 * user preset for the same engine). Switches step smoothly over 20..80%; P600 uses smooth p6m fades.
 * Mutate creates a controlled random variation wrapped in UNDO_SOUND (SAVE hold undoes it). */
static int up_eng_morph(uint32_t k, uint32_t eng, int16_t *p);
static void up_slot_label(char *out, uint32_t k);
static int16_t mph_a[P_COUNT], mph_bp[P_COUNT];
static uint8_t mph_a_locked;
static uint16_t mph_a_sel;

static int mph_switch(uint32_t i)
{
    const param_desc_t *d = track_desc(TSEL, i);
    return d->fmt == F_ENUM || d->fmt == F_ONOFF || d->max - d->min <= 3;
}
static uint32_t mph_rng(void)
{
    static uint32_t s = 0x6D727068u;
    s ^= fm1_ms * 747796405u + 2891336453u;
    s = s * 1664525u + 1013904223u;
    return s;
}
static uint32_t mph_b_limit(uint32_t eng) { return ENGINES[eng % NENGINES]->npresets + UP_SLOTS; }
static uint32_t mph_b_norm(uint32_t eng, uint32_t b)
{
    uint32_t np = ENGINES[eng % NENGINES]->npresets, tot = np + UP_SLOTS, n = 0;
    if (!tot)
        return 0u;
    b %= tot;
    while (n < tot) {
        if (b < np ? preset_orig(ENGINES[eng % NENGINES], b) == b : !up_eng_morph(b - np, eng, 0))
            return b;
        b = (b + 1u) % tot;
        n++;
    }
    return 0u;
}
static uint32_t mph_a_code(void);
static void mph_label(char *t, uint32_t c);
static void mph_apply(uint32_t pos)
{
    track_t *t = TSEL;
    uint32_t eng = t->eng_req % NENGINES, i;
    if (pos > 100u)
        pos = 100u;
    ui.mph_pos = (uint8_t)pos;
    for (i = 0; i < P_COUNT; i++) {
        int32_t a, b, v;
        const param_desc_t *d;
        if (param_kept(i))
            continue;
        if (eng != ENGI_P600 && i >= P_FM1_ATK && i <= P_FM4_LEVEL)
            continue;
        a = mph_a[i];
        b = mph_bp[i];
        d = track_desc(t, i);
        if (a == b) {
            t->p[i] = (int16_t)clamp(a, d->min, d->max);
            continue;
        }
        if (mph_switch(i)) {
            uint32_t thr = ul_ext.mph_wild ? 50u : (20u + (i * 37u) % 61u);
            v = (int32_t)(pos < thr ? a : b);
        } else {
            v = a + (b - a) * (int32_t)pos / 100;
        }
        t->p[i] = (int16_t)clamp(v, d->min, d->max);
    }
    memcpy(duell_mph_a, mph_a, sizeof duell_mph_a);
    memcpy(duell_mph_bp, mph_bp, sizeof duell_mph_bp);
    duell_mph_trk = pos ? ui.mph_trk : 0u;
    duell_mph_pos = ui.mph_pos;
    if (eng == ENGI_P600) {
        static const uint8_t F[5] = {P_E0, P_E0 + 2, P_FM2_REL, P_FM3_SUS, P_FM3_REL};
        p6m.t = 0;
        for (i = 0; i < 5u; i++) {
            p6m.a[i] = (uint8_t)mph_a[F[i]];
            p6m.b[i] = (uint8_t)mph_bp[F[i]];
            p6m.s[i] = (uint8_t)t->p[F[i]];
        }
        p6m.k = (uint16_t)(pos * 256u / 100u);
        p6m.t = pos ? t : 0;
    } else {
        p6m.t = 0;
    }
}
static void mph_set(uint32_t target, uint32_t pos)
{
    track_t *t = TSEL;
    uint32_t eng = t->eng_req % NENGINES, np = ENGINES[eng]->npresets;
    if (!mph_b_limit(eng))
        return;
    target = mph_b_norm(eng, target);
    if (pos > 100u)
        pos = 100u;
    if (!ui.mph_amt)
        ui.mph_amt = 40u;
    if (ui.mph_trk != song.sel + 1u || t->eng_req != ui.mph_aeng ||
        (!mph_a_locked && !ui.mph_pos && (t->preset != ui.mph_apre || t->user != ui.mph_auser))) {
        ui.mph_pos = 0u;
        ui.mph_trk = 0u;
        mph_a_locked = 0u;
    }
    if (!ui.mph_trk) {
        memcpy(mph_a, t->p, sizeof mph_a);
        ui.mph_trk = (uint8_t)(song.sel + 1u);
        ui.mph_aeng = t->eng_req;
        ui.mph_apre = t->preset;
        ui.mph_auser = t->user;
        mph_a_sel = (uint16_t)mph_a_code();
    }
    if (target != ui.mph_b || !ui.mph_pos) {
        memcpy(mph_bp, mph_a, sizeof mph_bp);
        if (target < np)
            preset_params(eng, target, mph_bp);
        else
            (void)up_eng_morph(target - np, eng, mph_bp);
    }
    ui.mph_b = (uint16_t)target;
    mph_apply(pos);
}
static void mph_a_snap(void)
{
    track_t *t = TSEL;
    uint32_t eng = t->eng_req % NENGINES, np = ENGINES[eng]->npresets;
    memcpy(mph_a, t->p, sizeof mph_a);
    ui.mph_trk = (uint8_t)(song.sel + 1u);
    ui.mph_aeng = t->eng_req;
    ui.mph_apre = t->preset;
    ui.mph_auser = t->user;
    mph_a_locked = 1u;
    mph_a_sel = (uint16_t)mph_a_code();
    if (!ui.mph_b && mph_b_limit(eng) > 1u)
        ui.mph_b = (uint16_t)mph_b_norm(eng, 1u);
    memcpy(mph_bp, mph_a, sizeof mph_bp);
    if (ui.mph_b < np)
        preset_params(eng, ui.mph_b, mph_bp);
    else if (ui.mph_b < np + UP_SLOTS)
        (void)up_eng_morph(ui.mph_b - np, eng, mph_bp);
    ui.mph_pos = 0u;
    duell_mph_trk = 0u;
    duell_mph_pos = 0u;
    ui.force = 1;
    ui_message("SNAP A LOCKED");
}
static void mph_a_step(int32_t steps)
{
    track_t *t = TSEL;
    uint32_t eng = t->eng_req % NENGINES, np = ENGINES[eng]->npresets, n = mph_b_limit(eng);
    uint32_t a, dir = steps < 0 ? (n ? n - 1u : 0u) : 1u;
    int32_t m = steps < 0 ? -steps : steps;
    if (!n || !steps)
        return;
    if (ui.mph_trk != song.sel + 1u || t->eng_req != ui.mph_aeng) {
        memcpy(mph_a, t->p, sizeof mph_a);
        ui.mph_trk = (uint8_t)(song.sel + 1u);
        ui.mph_aeng = t->eng_req;
        ui.mph_apre = t->preset;
        ui.mph_auser = t->user;
        mph_a_sel = (uint16_t)mph_a_code();
        mph_a_locked = 0u;
    }
    a = mph_a_sel % n;
    while (m-- > 0) {
        uint32_t tries = 0;
        do {
            a = (a + dir) % n;
            tries++;
        } while (tries < n && ((a < np && preset_orig(ENGINES[eng], a) != a) ||
                               (a >= np && up_eng_morph(a - np, eng, 0))));
    }
    mph_a_sel = (uint16_t)a;
    mph_a_locked = 0u;
    if (a < np)
        preset_params(eng, a, mph_a);
    else
        (void)up_eng_morph(a - np, eng, mph_a);
    if (!ui.mph_pos) {
        memcpy(mph_bp, mph_a, sizeof mph_bp);
        if (ui.mph_b < np)
            preset_params(eng, ui.mph_b, mph_bp);
        else
            (void)up_eng_morph(ui.mph_b - np, eng, mph_bp);
    }
    mph_apply(ui.mph_pos);
    ui.force = 1;
}
static void mph_a_label(char *out)
{
    if (ui.mph_trk == song.sel + 1u && TSEL->eng_req == ui.mph_aeng) {
        if (mph_a_locked) {
            str_cpy(out, "SNAP", 8);
            return;
        }
        mph_label(out, mph_a_sel);
        return;
    }
    mph_label(out, mph_a_code());
}
static uint32_t mph_a_code(void)
{
    uint32_t eng = TSEL->eng_req % NENGINES, np = ENGINES[eng]->npresets;
    return TSEL->user ? np + (TSEL->user - 1u) : (TSEL->preset < np ? TSEL->preset : 0u);
}
static uint32_t mph_b_step(int32_t steps)
{
    uint32_t eng = TSEL->eng_req % NENGINES, n = mph_b_limit(eng);
    uint32_t b = n ? ui.mph_b % n : 0u, dir = steps < 0 ? n - 1u : 1u;
    int32_t m = steps < 0 ? -steps : steps;
    if (!n)
        return 0u;
    while (m-- > 0) {
        uint32_t tries = 0;
        do {
            b = (b + dir) % n;
            tries++;
        } while (tries < n && ((b < ENGINES[eng]->npresets && preset_orig(ENGINES[eng], b) != b) ||
                               (b >= ENGINES[eng]->npresets && up_eng_morph(b - ENGINES[eng]->npresets, eng, 0))));
    }
    return b;
}
static void mph_label(char *t, uint32_t c)
{
    uint32_t eng = TSEL->eng_req % NENGINES, np = ENGINES[eng]->npresets;
    if (c >= np && c < np + UP_SLOTS)
        up_slot_label(t, c - np);
    else
        fmt_int(t, (int32_t)c + 1);
}
static int32_t mph_smart_step(const track_t *t, uint32_t id, int32_t cur, int32_t orig, uint32_t amt, int wild)
{
    const param_desc_t *d = track_desc(t, id);
    int32_t span = d->max - d->min, v = cur;
    if (span <= 0)
        return v;
    if (mph_switch(id)) {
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
        if (id == P_ATK && v > (orig > 96 ? orig : 96)) v = orig > 96 ? orig : 96;
        if (id == P_SUS && v < (orig < 24 ? orig : 24)) v = orig < 24 ? orig : 24;
        if (id == P_DIST && v > orig + 40) v = orig + 40;
        if ((id == P_CHOR || id == P_DLY || id == P_REV) && v > 114) v = orig > 114 ? orig : 114;
        if (cut_id < P_COUNT && id == cut_id && v < (orig < 24 ? orig : 24)) v = orig < 24 ? orig : 24;
    }
    return v;
}
#include "unleashed/lote16/ul_mutator.c"
static void mph_mutate(void)
{
    track_t *t = TSEL;
    uint32_t k, eng = t->eng_req % NENGINES, amt = ui.mph_amt ? ui.mph_amt : 40u;
    uint32_t ti = trk_index(t);
    int wild = ul_ext.mph_wild != 0u;
    int chained = (ui.mph_trk == song.sel + 1u && ui.mph_pos > 0u);
    int16_t *dst = chained ? mph_bp : t->p;
    const int16_t *ref = chained ? mph_a : t->p;
    ui.mph_amt = (uint8_t)amt;
    if (!chained) {
        ul_mut_snapshot(ti);
        load_begin(t, UNDO_SOUND);
    }
    ul_mut_apply(t, dst, ref, ul_mut_sect, amt, wild);
    p6m.t = 0;
    if (chained) {
        for (k = 0; k < P_COUNT; k++) {
            const param_desc_t *pd = track_desc(t, k);
            int32_t v;
            if (param_kept(k) || (eng != ENGI_P600 && k >= P_FM1_ATK && k <= P_FM4_LEVEL))
                continue;
            if (mph_switch(k))
                v = (int32_t)(ui.mph_pos < (wild ? 50u : (20u + (k * 37u) % 61u)) ? mph_a[k] : mph_bp[k]);
            else
                v = mph_a[k] + (mph_bp[k] - mph_a[k]) * (int32_t)ui.mph_pos / 100;
            t->p[k] = (int16_t)clamp(v, pd->min, pd->max);
        }
        memcpy(duell_mph_bp, mph_bp, sizeof duell_mph_bp);
        ui_message("ROLL CHAINED");
    } else {
        char m[24];
        ul_base_skip = 1u;
        load_end(t);
        ul_base_skip = 0u;
        ui.mph_pos = 0u;
        if (!mph_a_locked)
            ui.mph_trk = 0u;
        duell_mph_trk = 0u;
        str_cpy(m, "MUT ", sizeof m);
        str_cpy(m + 4, UL_MUT_NAMES[ul_mut_sect % UL_MUT_SECT_N], sizeof m - 4);
        str_cpy(m + str_len(m), wild ? " (WILD)" : " (SMART)", sizeof m - str_len(m));
        ui_message(m);
    }
}
