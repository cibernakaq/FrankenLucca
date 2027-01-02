/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote 17 (Carril 3A) ModPro DSP & SysEx:
 *   - 2 Komplex Morph LFOs (LFO 3 & LFO 4): Shape A/B morph + Entropy organic chaos
 *   - Flavour Macro (0..100%): analog harmonic saturation, drift & cutoff silk (0 overhead at 0)
 *   - Per-Note Parameter Locks (ul_nlock): O(1) LUT voice parameter offsets
 *   - ED_CRV SysEx opcodes 90..95 for deterministic control & inspection */
#ifndef UNLEASHED_UL_MODPRO_C
#define UNLEASHED_UL_MODPRO_C

static uint32_t div_samples(uint32_t div);
static uint32_t ul_kmpx_ent_rng[NTRK][UL_KMPX_N];

static uint32_t ul_modpro_xorshift(uint32_t *st)
{
    uint32_t x = *st ? *st : 0x6D2B79F5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return x;
}

static void ul_modpro_ensure_defaults(void)
{
    uint32_t ti, k;
    if (ul_modpro_inited)
        return;
    ul_modpro_inited = 1u;
    for (ti = 0; ti < NTRK; ti++) {
        for (k = 0; k < UL_KMPX_N; k++) {
            ul_kmpx_cfg_t *c = &ul_kmpx_cfg[ti][k];
            if (!c->shape_a && !c->shape_b && !c->rate) {
                c->shape_a = (uint8_t)(k == 0u ? KMPX_SINE : KMPX_TRI);
                c->shape_b = (uint8_t)(k == 0u ? KMPX_FOLD : KMPX_SAW);
                c->rate    = (uint8_t)(k == 0u ? 42u : 28u);
            }
            ul_kmpx_rt[ti][k].ph = (uint32_t)c->phase << 25;
            ul_kmpx_rt[ti][k].rng = 0x9E3779B9u ^ ((ti + 1u) * 0x85EBCA6Bu) ^ ((k + 1u) * 0xC2B2AE35u);
            ul_kmpx_ent_rng[ti][k] = 0x517CC1B7u ^ ((ti + 1u) * 0xC2B2AE35u) ^ ((k + 1u) * 0x85EBCA6Bu);
        }
        if (!ul_nlock_ui_note[ti])
            ul_nlock_ui_note[ti] = 60u;
        if (!ul_nlock_ui_oct[ti])
            ul_nlock_ui_oct[ti] = 48u;
    }
    ul_nlock_v2_ensure_defaults();
}

static int32_t ul_kmpx_eval_shape(uint32_t shp, uint32_t ph, uint32_t seed)
{
    switch (shp % KMPX_SHP_N) {
    case KMPX_SINE:
        return osc_sine(ph);
    case KMPX_TRI:
        return ul_osc_tri_blamp(ph, 0u);
    case KMPX_SAW:
        return (int32_t)(ph >> 16) - 32768;
    case KMPX_SQR:
        return (ph < 0x80000000u) ? 32767 : -32767;
    case KMPX_EXP: {
        int32_t u = (int32_t)(ph >> 17);
        return ((u * u) >> 14) - 32768;
    }
    case KMPX_STEP: {
        uint32_t st = (ph >> 29) & 7u;
        uint32_t h = ((st + 1u) * 2654435761u) ^ seed;
        return (int32_t)(h >> 16) - 32768;
    }
    case KMPX_CHAO: {
        int32_t a = ul_osc_tri_blamp(ph, 0u);
        int32_t b = osc_sine(ph * 3u + (seed << 16));
        int32_t m = ((a * b) >> 14);
        return clamp(m, -32767, 32767);
    }
    case KMPX_FOLD: {
        int32_t s = osc_sine(ph) * 2;
        if (s > 32767)       s = 65534 - s;
        else if (s < -32767) s = -65534 - s;
        return clamp(s, -32767, 32767);
    }
    default:
        return osc_sine(ph);
    }
}

static int32_t ul_kmpx_eval_preview(const ul_kmpx_cfg_t *c, uint32_t ph, int32_t mrp_off, int32_t ent_off, uint32_t seed)
{
    int32_t em = clamp((int32_t)c->morph + mrp_off, 0, 100);
    int32_t ee = clamp((int32_t)c->entropy + ent_off, 0, 100);
    uint32_t ph_w = ph;
    int32_t va, vb, vm;
    if (ee > 0) {
        int32_t wob = osc_sine(ph * 5u + seed);
        ph_w += (uint32_t)(((int64_t)wob * ee) << 12);
    }
    va = ul_kmpx_eval_shape(c->shape_a, ph_w, seed);
    vb = ul_kmpx_eval_shape(c->shape_b, ph_w, seed ^ 0xA5A5u);
    vm = va + (((vb - va) * em) / 100);
    if (ee > 0) {
        int32_t r = ul_osc_tri_blamp(ph * 7u + (seed >> 1), 0u);
        vm = clamp(vm + ((r * ee) / 260), -32767, 32767);
    }
    return vm;
}

static uint32_t ul_kmpx_sync_inc(uint32_t sync_val)
{
    uint32_t cyc = div_samples(LSYNC_DIV[sync_val % NELEM(LSYNC_DIV)]);
    uint32_t q, r;
    cyc = cyc ? cyc : 1u;
    q = 0xFFFFFFFFu / cyc;
    r = 0xFFFFFFFFu % cyc;
    return q * CTL + (r * CTL + CTL) / cyc;
}

static void ul_modpro_block_tick(uint32_t ti)
{
    uint32_t k;
    ti %= NTRK;
    ul_modpro_ensure_defaults();
    for (k = 0; k < UL_KMPX_N; k++) {
        const ul_kmpx_cfg_t *c = &ul_kmpx_cfg[ti][k];
        ul_kmpx_rt_t *rt = &ul_kmpx_rt[ti][k];
        uint32_t old = rt->ph;
        uint32_t inc = c->sync ? ul_kmpx_sync_inc(c->sync) : LFO_INC[c->rate & 127u];
        int32_t em = clamp((int32_t)c->entropy + ul_kmpx_ent_off[ti], 0, 100);
        int32_t mm = clamp((int32_t)c->morph + ul_kmpx_mrp_off[ti], 0, 100);
        uint32_t ph_w;
        int32_t va, vb, vm;

        if (em > 0) {
            if (!ul_kmpx_ent_rng[ti][k])
                ul_kmpx_ent_rng[ti][k] = 0x517CC1B7u ^ ((ti + 1u) * 0xC2B2AE35u) ^ ((k + 1u) * 0x85EBCA6Bu);
            uint32_t rnd = ul_modpro_xorshift(&ul_kmpx_ent_rng[ti][k]);
            int32_t tgt = (int32_t)(rnd >> 16) - 32768;
            int32_t jit = (int32_t)((inc >> 10) * (uint32_t)em) / 100;
            rt->drift_q15 += (tgt - rt->drift_q15) >> 6;
            rt->chaos_q15 += (((int32_t)((rnd & 0xFFFFu)) - 32768) - rt->chaos_q15) >> 4;
            inc = (uint32_t)((int32_t)inc + ((jit * (rt->drift_q15 >> 8)) >> 7));
        } else {
            rt->drift_q15 = 0;
            rt->chaos_q15 = 0;
        }
        rt->ph += inc;
        if (rt->ph < old)
            (void)ul_modpro_xorshift(&rt->rng);

        ph_w = rt->ph;
        if (em > 0)
            ph_w += (uint32_t)(((int64_t)rt->drift_q15 * em) << 12);

        va = ul_kmpx_eval_shape(c->shape_a, ph_w, rt->rng);
        vb = ul_kmpx_eval_shape(c->shape_b, ph_w, rt->rng ^ 0xA5A5u);
        vm = va + (((vb - va) * mm) / 100);
        if (em > 0)
            vm = clamp(vm + ((rt->chaos_q15 * em) / 260), -32767, 32767);
        ul_kmpx_out[ti][k] = (int16_t)clamp(vm, -32767, 32767);
    }
    if (ul_flav_eff(ti) > 0)
        ul_flav_drift_ph[ti] += LFO_INC[22];
}

static int32_t ul_kmpx_q15(uint32_t ti, uint32_t idx)
{
    return (int32_t)ul_kmpx_out[ti % NTRK][idx % UL_KMPX_N];
}

static int32_t ul_flav_eff(uint32_t ti)
{
    ti %= NTRK;
    return clamp((int32_t)ul_flav_cfg[ti] + (int32_t)ul_flav_mod_off[ti], 0, 100);
}

static int32_t ul_flav_q15(uint32_t ti)
{
    return (ul_flav_eff(ti) * 32767) / 100;
}

static void ul_modpro_flavour_block(uint32_t ti, int32_t *buf, uint32_t n)
{
    int32_t eff = ul_flav_eff(ti);
    int32_t drv, bias, silk, lp;
    uint32_t i;
    if (eff <= 0 || !buf || !n)
        return;
    ti %= NTRK;
    drv  = 4096 + eff * 24;              /* 1.0x .. 1.58x gentle analog drive */
    bias = eff * 14;                     /* subtle 2nd harmonic warmth */
    silk = 32000 - eff * 110;            /* gentle HF silk LP coefficient */
    lp   = ul_flav_lp[ti];
    for (i = 0; i < n; i++) {
        int32_t x  = clamp(buf[i], -131072, 131072);
        int32_t xd = ((x * drv) >> 12) + bias;
        int32_t ax = xd < 0 ? -xd : xd;
        int32_t y  = (int32_t)(((int64_t)xd * 32768) / (32768 + (ax >> 1)));
        int32_t b0 = (int32_t)(((int64_t)bias * 32768) / (32768 + (bias >> 1)));
        int32_t sat = x + (((y - b0 - x) * eff) / 100);
        lp += ((sat - lp) * silk) >> 15;
        buf[i] = sat + (((lp - sat) * eff) / 220);
    }
    ul_flav_lp[ti] = lp;
}

static void ul_modpro_voice_nudge(uint32_t ti, uint32_t vi, vmod_t *m)
{
    int32_t eff = ul_flav_eff(ti);
    uint32_t ph;
    int32_t drift;
    if (eff <= 0)
        return;
    ti %= NTRK;
    vi %= NVOICE;
    ph = ul_flav_drift_ph[ti] + vi * 0x2B194C13u;
    drift = osc_sine(ph);
    m->fine += (drift * eff) / 280000;
    if (m->fine)
        m->inc = pitch_inc(m->pitch16) + (uint32_t)((int32_t)(pitch_inc(m->pitch16) >> 12) * m->fine);
    m->cutoff = clamp(m->cutoff + ((drift * eff) / 1200) - (eff * 12), -150 * 256, 150 * 256);
}

static void ul_nlock_var_init_slot(ul_nlock_var_t *vr, uint32_t vi)
{
    memset(vr, 0, sizeof *vr);
    vr->env[0] = vr->env[1] = vr->env[2] = vr->env[3] = -1;
    vr->vel_scale = 100u;
    vr->dual_sub_eng = 0xFFu;
    vr->route_trk = 0xFFu;
    vr->label[0] = 'V';
    vr->label[1] = 'A';
    vr->label[2] = 'R';
    vr->label[3] = (char)('0' + (((vi % UL_NLOCK_VAR_MAX) + 1u) / 10u));
    vr->label[4] = (char)('0' + (((vi % UL_NLOCK_VAR_MAX) + 1u) % 10u));
    vr->label[5] = 0;
}

static void ul_nlock_v2_refresh_flags(uint32_t ti)
{
    uint32_t i;
    uint8_t has_e = 0u;
    ti %= NTRK;
    for (i = 0u; i < UL_NLOCK_MAX; i++) {
        const ul_nlock_rule_t *r = &ul_nlock[ti][i];
        if (!r->active || r->var_id == 0u || r->var_id > UL_NLOCK_VAR_MAX)
            continue;
        {
            const ul_nlock_var_t *vr = &ul_nlock_vars[ti][r->var_id - 1u];
            if (!vr->active)
                continue;
            if (vr->e_mask != 0u ||
                vr->env[0] >= 0 || vr->env[1] >= 0 || vr->env[2] >= 0 || vr->env[3] >= 0 ||
                (vr->dual_sub_eng != 0xFFu && vr->dual_sub_eng < DU_ENG_N)) {
                has_e = 1u;
                break;
            }
        }
    }
    ul_nlock_e_ovr_flag[ti] = has_e;
}

static void ul_nlock_v2_ensure_defaults(void)
{
    uint32_t ti, vi;
    if (ul_nlock_v2_inited) {
        /* Still sanitize zeroed variation slots if .pool was cleared externally */
        for (ti = 0u; ti < NTRK; ti++) {
            for (vi = 0u; vi < UL_NLOCK_VAR_MAX; vi++) {
                ul_nlock_var_t *vr = &ul_nlock_vars[ti][vi];
                if (!vr->active && vr->vel_scale == 0u && vr->dual_sub_eng == 0u && vr->route_trk == 0u && vr->label[0] == 0)
                    ul_nlock_var_init_slot(vr, vi);
            }
            ul_nlock_v2_refresh_flags(ti);
        }
        return;
    }
    ul_nlock_v2_inited = 1u;
    for (ti = 0u; ti < NTRK; ti++) {
        for (vi = 0u; vi < UL_NLOCK_VAR_MAX; vi++) {
            ul_nlock_var_t *vr = &ul_nlock_vars[ti][vi];
            if (!vr->active && vr->vel_scale == 0u && vr->dual_sub_eng == 0u && vr->route_trk == 0u && vr->label[0] == 0)
                ul_nlock_var_init_slot(vr, vi);
        }
        ul_nlock_v2_refresh_flags(ti);
    }
}

static void ul_nlock_rebuild_lut(uint32_t ti)
{
    uint32_t i;
    uint8_t cnt = 0u;
    ti %= NTRK;
    for (i = 0; i < 128u; i++)
        ul_nlock_lut[ti][i] = 0;
    for (i = 0; i < UL_NLOCK_MAX; i++) {
        const ul_nlock_rule_t *r = &ul_nlock[ti][i];
        if (!r->active)
            continue;
        ul_nlock_lut[ti][r->note & 127u] = (int8_t)(i + 1u);
        cnt++;
    }
    ul_nlock_has[ti] = cnt;
    ul_nlock_v2_refresh_flags(ti);
}

static int32_t ul_nlock_set(uint32_t ti, uint8_t note, int8_t cut_off, int8_t res_off,
                            int8_t env_off, int8_t pan_off, int8_t tune_st)
{
    uint32_t i;
    int32_t free_i = -1;
    ti %= NTRK;
    note &= 127u;
    for (i = 0; i < UL_NLOCK_MAX; i++) {
        ul_nlock_rule_t *r = &ul_nlock[ti][i];
        if (r->active && r->note == note) {
            r->cut_off = (int8_t)clamp(cut_off, -64, 63);
            r->res_off = (int8_t)clamp(res_off, -64, 63);
            r->env_off = (int8_t)clamp(env_off, -64, 63);
            r->pan_off = (int8_t)clamp(pan_off, -64, 63);
            r->tune_st = (int8_t)clamp(tune_st, -24, 24);
            ul_nlock_rebuild_lut(ti);
            return (int32_t)i;
        }
        if (free_i < 0 && !r->active)
            free_i = (int32_t)i;
    }
    if (free_i < 0)
        return -1;
    {
        ul_nlock_rule_t *r = &ul_nlock[ti][(uint32_t)free_i];
        r->note    = note;
        r->cut_off = (int8_t)clamp(cut_off, -64, 63);
        r->res_off = (int8_t)clamp(res_off, -64, 63);
        r->env_off = (int8_t)clamp(env_off, -64, 63);
        r->pan_off = (int8_t)clamp(pan_off, -64, 63);
        r->tune_st = (int8_t)clamp(tune_st, -24, 24);
        r->active  = 1u;
        r->var_id  = 0u;
        ul_nlock_rebuild_lut(ti);
    }
    return free_i;
}

static void ul_nlock_clear_note(uint32_t ti, uint8_t note)
{
    uint32_t i;
    ti %= NTRK;
    note &= 127u;
    for (i = 0; i < UL_NLOCK_MAX; i++) {
        if (ul_nlock[ti][i].active && ul_nlock[ti][i].note == note)
            memset(&ul_nlock[ti][i], 0, sizeof ul_nlock[ti][i]);
    }
    ul_nlock_rebuild_lut(ti);
}

static void ul_nlock_clear_track(uint32_t ti)
{
    ti %= NTRK;
    memset(ul_nlock[ti], 0, sizeof ul_nlock[ti]);
    ul_nlock_rebuild_lut(ti);
}

static int32_t ul_nlock_var_set(uint32_t ti, uint32_t vi, const ul_nlock_var_t *src)
{
    ul_nlock_var_t *dst;
    uint32_t k;
    ti %= NTRK;
    vi %= UL_NLOCK_VAR_MAX;
    ul_nlock_v2_ensure_defaults();
    dst = &ul_nlock_vars[ti][vi];
    if (!src) {
        ul_nlock_var_init_slot(dst, vi);
        ul_nlock_v2_refresh_flags(ti);
        return (int32_t)vi;
    }
    dst->active = src->active ? 1u : 0u;
    dst->e_mask = src->e_mask;
    for (k = 0u; k < 8u; k++)
        dst->e[k] = src->e[k];
    for (k = 0u; k < 4u; k++)
        dst->env[k] = src->env[k] < 0 ? -1 : (int16_t)clamp((int32_t)src->env[k], 0, 127);
    dst->cut_off      = (int8_t)clamp((int32_t)src->cut_off, -64, 63);
    dst->res_off      = (int8_t)clamp((int32_t)src->res_off, -64, 63);
    dst->pan_off      = (int8_t)clamp((int32_t)src->pan_off, -64, 63);
    dst->tune_st      = (int8_t)clamp((int32_t)src->tune_st, -24, 24);
    dst->vel_scale    = src->vel_scale ? (uint8_t)clamp((int32_t)src->vel_scale, 25, 200) : 100u;
    dst->fx_send_off  = (int8_t)clamp((int32_t)src->fx_send_off, -64, 63);
    dst->dual_sub_eng = (src->dual_sub_eng < DU_ENG_N) ? src->dual_sub_eng : 0xFFu;
    dst->route_trk    = (src->route_trk < NTRK) ? src->route_trk : 0xFFu;
    if (src->label[0]) {
        for (k = 0u; k < 7u && src->label[k]; k++)
            dst->label[k] = src->label[k];
        dst->label[k] = 0;
    } else {
        dst->label[0] = 'V';
        dst->label[1] = 'A';
        dst->label[2] = 'R';
        dst->label[3] = (char)('0' + ((vi + 1u) / 10u));
        dst->label[4] = (char)('0' + ((vi + 1u) % 10u));
        dst->label[5] = 0;
    }
    ul_nlock_v2_refresh_flags(ti);
    return (int32_t)vi;
}

static void ul_nlock_var_clear(uint32_t ti, uint32_t vi)
{
    ti %= NTRK;
    vi %= UL_NLOCK_VAR_MAX;
    ul_nlock_v2_ensure_defaults();
    ul_nlock_var_init_slot(&ul_nlock_vars[ti][vi], vi);
    ul_nlock_v2_refresh_flags(ti);
}

static int32_t ul_nlock_bind_note_var(uint32_t ti, uint8_t note, uint8_t var_id)
{
    uint32_t i;
    int32_t free_i = -1;
    ti %= NTRK;
    note &= 127u;
    ul_nlock_v2_ensure_defaults();
    if (var_id > UL_NLOCK_VAR_MAX)
        var_id = (uint8_t)UL_NLOCK_VAR_MAX;
    for (i = 0u; i < UL_NLOCK_MAX; i++) {
        ul_nlock_rule_t *r = &ul_nlock[ti][i];
        if (r->active && r->note == note) {
            r->var_id = var_id;
            ul_nlock_rebuild_lut(ti);
            return (int32_t)i;
        }
        if (free_i < 0 && !r->active)
            free_i = (int32_t)i;
    }
    if (var_id == 0u)
        return -1;
    if (free_i < 0)
        return -1;
    {
        ul_nlock_rule_t *r = &ul_nlock[ti][(uint32_t)free_i];
        memset(r, 0, sizeof *r);
        r->note   = note;
        r->active = 1u;
        r->var_id = var_id;
        ul_nlock_rebuild_lut(ti);
    }
    return free_i;
}

static int32_t ul_nlock_bind_range_var(uint32_t ti, uint8_t lo_note, uint8_t hi_note, uint8_t var_id)
{
    uint32_t nt;
    int32_t bound = 0;
    ti %= NTRK;
    lo_note &= 127u;
    hi_note &= 127u;
    if (hi_note < lo_note) {
        uint8_t tmp = lo_note;
        lo_note = hi_note;
        hi_note = tmp;
    }
    for (nt = lo_note; nt <= hi_note; nt++) {
        int32_t res = ul_nlock_bind_note_var(ti, (uint8_t)nt, var_id);
        if (res < 0 && var_id != 0u)
            break;
        if (res >= 0)
            bound++;
    }
    return (bound > 0 || var_id == 0u) ? bound : -1;
}

static uint8_t ul_nlock_route_track_for_note(uint32_t ti, uint8_t note)
{
    int8_t lut;
    const ul_nlock_rule_t *r;
    const ul_nlock_var_t *vr;
    ti %= NTRK;
    if (!ul_nlock_has[ti])
        return 0xFFu;
    lut = ul_nlock_lut[ti][note & 127u];
    if (lut <= 0)
        return 0xFFu;
    r = &ul_nlock[ti][(uint32_t)(lut - 1)];
    if (!r->active || r->var_id == 0u || r->var_id > UL_NLOCK_VAR_MAX)
        return 0xFFu;
    vr = &ul_nlock_vars[ti][r->var_id - 1u];
    if (!vr->active || vr->route_trk >= NTRK)
        return 0xFFu;
    return vr->route_trk;
}

static uint8_t ul_nlock_vel_scale_note(uint32_t ti, uint8_t note, uint8_t vel)
{
    int8_t lut;
    const ul_nlock_rule_t *r;
    const ul_nlock_var_t *vr;
    ti %= NTRK;
    if (!ul_nlock_has[ti])
        return vel;
    lut = ul_nlock_lut[ti][note & 127u];
    if (lut <= 0)
        return vel;
    r = &ul_nlock[ti][(uint32_t)(lut - 1)];
    if (!r->active || r->var_id == 0u || r->var_id > UL_NLOCK_VAR_MAX)
        return vel;
    vr = &ul_nlock_vars[ti][r->var_id - 1u];
    if (!vr->active || !vr->vel_scale || vr->vel_scale == 100u)
        return vel;
    return (uint8_t)clamp(((int32_t)vel * clamp((int32_t)vr->vel_scale, 25, 200) + 50) / 100, 1, 127);
}

static void ul_nlock_apply_voice(const track_t *t, const voice_t *v, vmod_t *m, int8_t *vpan)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    int8_t lut;
    const ul_nlock_rule_t *r;
    if (!ul_nlock_has[ti])
        return;
    lut = ul_nlock_lut[ti][v->note & 127u];
    if (lut <= 0)
        return;
    r = &ul_nlock[ti][(uint32_t)(lut - 1)];
    if (!r->active)
        return;
    if (r->tune_st) {
        m->pitch16 = clamp(m->pitch16 + (int32_t)r->tune_st * 16, 0, 2047);
        m->inc = pitch_inc(m->pitch16);
        if (m->fine)
            m->inc += (uint32_t)((int32_t)(m->inc >> 12) * m->fine);
    }
    if (r->cut_off)
        m->cutoff = clamp(m->cutoff + ((int32_t)r->cut_off << 8), -150 * 256, 150 * 256);
    if (r->res_off)
        m->shape = clamp(m->shape + ((int32_t)r->res_off << 8), -62 * 256, 190 * 256);
    if (r->env_off) {
        int32_t gq12 = clamp(4096 + (int32_t)r->env_off * 32, 512, 6144);
        m->cutoff = clamp(m->cutoff + ((m->envq15 * (int32_t)r->env_off) >> 6), -150 * 256, 150 * 256);
        m->amp1 = (m->amp1 * gq12) >> 12;
    }
    if (r->pan_off && vpan)
        *vpan = (int8_t)clamp((int32_t)(*vpan) + (int32_t)r->pan_off, -64, 63);
}

static void ul_nlock_v2_pre_render(track_t *t, const voice_t *v, vmod_t *m, ul_nlock_saved_t *bak)
{
    uint32_t ti, k;
    int8_t lut;
    const ul_nlock_rule_t *r;
    const ul_nlock_var_t *vr;
    if (!bak)
        return;
    memset(bak, 0, sizeof *bak);
    bak->dual_sub_eng = 0xFFu;
    if (!t || !v)
        return;
    ti = (uint32_t)(t - trk) % NTRK;
    bak->ti = (uint8_t)ti;
    if (!ul_nlock_has[ti])
        return;
    lut = ul_nlock_lut[ti][v->note & 127u];
    if (lut <= 0)
        return;
    r = &ul_nlock[ti][(uint32_t)(lut - 1)];
    if (!r->active || r->var_id == 0u || r->var_id > UL_NLOCK_VAR_MAX)
        return;
    vr = &ul_nlock_vars[ti][r->var_id - 1u];
    if (!vr->active)
        return;
    bak->applied |= 0x08u;
    bak->fx_send_off = vr->fx_send_off;
    if (m) {
        if (vr->tune_st) {
            m->pitch16 = clamp(m->pitch16 + (int32_t)vr->tune_st * 16, 0, 2047);
            m->inc = pitch_inc(m->pitch16);
            if (m->fine)
                m->inc += (uint32_t)((int32_t)(m->inc >> 12) * m->fine);
        }
        if (vr->cut_off)
            m->cutoff = clamp(m->cutoff + ((int32_t)vr->cut_off << 8), -150 * 256, 150 * 256);
        if (vr->res_off)
            m->shape = clamp(m->shape + ((int32_t)vr->res_off << 8), -62 * 256, 190 * 256);
        if (vr->vel_scale && vr->vel_scale != 100u) {
            int32_t vs = clamp((int32_t)vr->vel_scale, 25, 200);
            m->amp1 = (int32_t)(((int64_t)m->amp1 * vs) / 100);
            m->amp0 = (int32_t)(((int64_t)m->amp0 * vs) / 100);
        }
    }
    if (vr->e_mask) {
        bak->e_mask = vr->e_mask;
        bak->applied |= 0x01u;
        for (k = 0u; k < 8u; k++) {
            if (vr->e_mask & (1u << k)) {
                bak->e[k] = t->p[P_E0 + k];
                t->p[P_E0 + k] = vr->e[k];
            }
        }
    }
    for (k = 0u; k < 4u; k++) {
        if (vr->env[k] >= 0) {
            bak->env_mask |= (uint8_t)(1u << k);
            bak->env[k] = t->p[P_ATK + k];
            t->p[P_ATK + k] = (int16_t)clamp((int32_t)vr->env[k], 0, 127);
        }
    }
    if (bak->env_mask)
        bak->applied |= 0x02u;
    if (vr->dual_sub_eng != 0xFFu && vr->dual_sub_eng < DU_ENG_N) {
        bak->dual_sub_eng = ul_dual_cfg[ti].eng;
        ul_dual_cfg[ti].eng = vr->dual_sub_eng;
        bak->applied |= 0x04u;
    }
}

static void ul_nlock_v2_post_render(track_t *t, const ul_nlock_saved_t *bak)
{
    uint32_t k;
    if (!t || !bak || !bak->applied)
        return;
    if (bak->applied & 0x01u) {
        for (k = 0u; k < 8u; k++) {
            if (bak->e_mask & (1u << k))
                t->p[P_E0 + k] = bak->e[k];
        }
    }
    if (bak->applied & 0x02u) {
        for (k = 0u; k < 4u; k++) {
            if (bak->env_mask & (1u << k))
                t->p[P_ATK + k] = bak->env[k];
        }
    }
    if (bak->applied & 0x04u) {
        uint32_t ti = (uint32_t)(t - trk) % NTRK;
        ul_dual_cfg[ti].eng = bak->dual_sub_eng;
    }
}

static void ul_nlock_v2_apply_voice(track_t *t, const voice_t *v, vmod_t *m, int8_t *vpan, ul_nlock_saved_t *bak)
{
    ul_nlock_v2_pre_render(t, v, m, bak);
    if (vpan && t && v && bak && (bak->applied & 0x08u)) {
        uint32_t ti = (uint32_t)(t - trk) % NTRK;
        int8_t lut = ul_nlock_lut[ti][v->note & 127u];
        if (lut > 0) {
            const ul_nlock_rule_t *r = &ul_nlock[ti][(uint32_t)(lut - 1)];
            if (r->active && r->var_id >= 1u && r->var_id <= UL_NLOCK_VAR_MAX) {
                const ul_nlock_var_t *vr = &ul_nlock_vars[ti][r->var_id - 1u];
                if (vr->active && vr->pan_off)
                    *vpan = (int8_t)clamp((int32_t)(*vpan) + (int32_t)vr->pan_off, -64, 63);
            }
        }
    }
}

static void ul_nlock_v2_restore_voice(track_t *t, const ul_nlock_saved_t *bak)
{
    ul_nlock_v2_post_render(t, bak);
}

static void ul_modpro_voice_hook(const track_t *t, const voice_t *v, vmod_t *m, int8_t *vpan)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    ul_modpro_voice_nudge(ti, vi, m);
    ul_nlock_apply_voice(t, v, m, vpan);
}

static uint8_t ul_smat_active_count(uint32_t ti)
{
    uint32_t i;
    uint8_t n = 0u;
    ti %= NTRK;
    for (i = 0; i < UL_SMAT_SLOTS; i++) {
        const ul_smod_slot_t *sl = &ul_smat[ti][i];
        if (sl->src && sl->dst && !(sl->flags & SM_FLG_BYPASS) && (sl->amt || sl->scale_vca))
            n++;
    }
    return n;
}

static int ul_modpro_sysex(uint32_t op, const uint8_t *d, uint32_t len)
{
    uint32_t n = 0u;
    if (op < 90u || op > 95u)
        return 0;
    ul_modpro_ensure_defaults();
    ul_modpro_syx_len = 0u;

    if (op == 90u) {
        /* [90, act(0=get,1=set_ctrl,2=toggle_active,3=fast_assign,4=get_out), trk, slot/src, ...] */
        uint32_t act = len >= 1u ? d[0] : 0u;
        uint32_t ti  = (len >= 2u ? d[1] : song.sel) % NTRK;
        uint32_t si  = (len >= 3u ? d[2] : 0u) % UL_SMAT_SLOTS;
        if (act == 1u && len >= 7u) {
            ul_smod_slot_t *sl = &ul_smat[ti][si];
            int32_t ca = d[4] > 100u ? 100 : (int32_t)d[4];
            sl->ctrl_src = d[3] < SM_SRC_N ? d[3] : 0u;
            sl->ctrl_amt = (int8_t)(d[5] ? -ca : ca);
            if (d[6]) sl->flags |= SM_FLG_BYPASS;
            else      sl->flags &= (uint8_t)~SM_FLG_BYPASS;
            ul_smat_refresh_flags(ti);
            ul_modpro_ui_dirty = 1u;
        } else if (act == 2u) {
            (void)ul_smat_toggle_active(ti, si);
            ul_modpro_ui_dirty = 1u;
        } else if (act == 3u && len >= 6u) {
            uint32_t src = d[2] < SM_SRC_N ? d[2] : 0u;
            uint32_t dst = d[3] < SM_DST_N ? d[3] : 0u;
            int32_t ab = d[4] > 100u ? 100 : (int32_t)d[4];
            int32_t amt = d[5] ? -ab : ab;
            int32_t res = ul_smat_fast_assign(ti, src, dst, amt);
            ul_modpro_ui_dirty = 1u;
            ul_modpro_syx_rep[n++] = 90u;
            ul_modpro_syx_rep[n++] = 3u;
            ul_modpro_syx_rep[n++] = (uint8_t)ti;
            ul_modpro_syx_rep[n++] = res >= 0 ? (uint8_t)res : 127u;
            ul_modpro_syx_rep[n++] = res >= 0 ? 0u : 1u;
            ul_modpro_syx_rep[n++] = ul_smat_active_count(ti);
            ul_modpro_syx_len = (uint8_t)n;
            return 1;
        } else if (act == 4u) {
            uint32_t uo = (uint32_t)((int32_t)ul_smat_out[ti][si] + 32768);
            ul_modpro_syx_rep[n++] = 90u;
            ul_modpro_syx_rep[n++] = 4u;
            ul_modpro_syx_rep[n++] = (uint8_t)ti;
            ul_modpro_syx_rep[n++] = (uint8_t)si;
            ul_modpro_syx_rep[n++] = (uint8_t)(uo & 127u);
            ul_modpro_syx_rep[n++] = (uint8_t)((uo >> 7) & 127u);
            ul_modpro_syx_rep[n++] = (uint8_t)((uo >> 14) & 3u);
            ul_modpro_syx_rep[n++] = (uint8_t)(ul_smat[ti][si].flags & SM_FLG_BYPASS);
            ul_modpro_syx_len = (uint8_t)n;
            return 1;
        }
        {
            const ul_smod_slot_t *sl = &ul_smat[ti][si];
            int32_t av = sl->amt, cv = sl->ctrl_amt;
            ul_modpro_syx_rep[n++] = 90u;
            ul_modpro_syx_rep[n++] = (uint8_t)(act & 127u);
            ul_modpro_syx_rep[n++] = (uint8_t)ti;
            ul_modpro_syx_rep[n++] = (uint8_t)si;
            ul_modpro_syx_rep[n++] = sl->src & 127u;
            ul_modpro_syx_rep[n++] = sl->dst & 127u;
            ul_modpro_syx_rep[n++] = (uint8_t)(av < 0 ? -av : av) & 127u;
            ul_modpro_syx_rep[n++] = av < 0 ? 1u : 0u;
            ul_modpro_syx_rep[n++] = sl->flags & 127u;
            ul_modpro_syx_rep[n++] = sl->ctrl_src & 127u;
            ul_modpro_syx_rep[n++] = (uint8_t)(cv < 0 ? -cv : cv) & 127u;
            ul_modpro_syx_rep[n++] = cv < 0 ? 1u : 0u;
            ul_modpro_syx_rep[n++] = ul_smat_active_count(ti);
            ul_modpro_syx_len = (uint8_t)n;
            return 1;
        }
    }

    if (op == 91u) {
        /* [91, act(0=get,1=set,2=retrig), trk, lfo(0..1), shp_a, shp_b, morph, ent, rate, sync, phase] */
        uint32_t act = len >= 1u ? d[0] : 0u;
        uint32_t ti  = (len >= 2u ? d[1] : song.sel) % NTRK;
        uint32_t li  = (len >= 3u ? d[2] : 0u) % UL_KMPX_N;
        ul_kmpx_cfg_t *c = &ul_kmpx_cfg[ti][li];
        if (act == 1u && len >= 10u) {
            c->shape_a = d[3] < KMPX_SHP_N ? d[3] : 0u;
            c->shape_b = d[4] < KMPX_SHP_N ? d[4] : 0u;
            c->morph   = (uint8_t)clamp((int32_t)d[5], 0, 100);
            c->entropy = (uint8_t)clamp((int32_t)d[6], 0, 100);
            c->rate    = (uint8_t)clamp((int32_t)d[7], 0, 127);
            c->sync    = (uint8_t)clamp((int32_t)d[8], 0, 10);
            c->phase   = (uint8_t)clamp((int32_t)d[9], 0, 127);
            ul_modpro_ui_dirty = 1u;
        } else if (act == 2u) {
            ul_kmpx_rt[ti][li].ph = (uint32_t)c->phase << 25;
        }
        {
            uint32_t uo = (uint32_t)((int32_t)ul_kmpx_out[ti][li] + 32768);
            ul_modpro_syx_rep[n++] = 91u;
            ul_modpro_syx_rep[n++] = (uint8_t)(act & 127u);
            ul_modpro_syx_rep[n++] = (uint8_t)ti;
            ul_modpro_syx_rep[n++] = (uint8_t)li;
            ul_modpro_syx_rep[n++] = c->shape_a & 127u;
            ul_modpro_syx_rep[n++] = c->shape_b & 127u;
            ul_modpro_syx_rep[n++] = c->morph & 127u;
            ul_modpro_syx_rep[n++] = c->entropy & 127u;
            ul_modpro_syx_rep[n++] = c->rate & 127u;
            ul_modpro_syx_rep[n++] = c->sync & 127u;
            ul_modpro_syx_rep[n++] = c->phase & 127u;
            ul_modpro_syx_rep[n++] = (uint8_t)(uo & 127u);
            ul_modpro_syx_rep[n++] = (uint8_t)((uo >> 7) & 127u);
            ul_modpro_syx_rep[n++] = (uint8_t)((uo >> 14) & 3u);
            ul_modpro_syx_len = (uint8_t)n;
            return 1;
        }
    }

    if (op == 92u) {
        /* [92, act(0=get,1=set), trk, flavour(0..100)] */
        uint32_t act = len >= 1u ? d[0] : 0u;
        uint32_t ti  = (len >= 2u ? d[1] : song.sel) % NTRK;
        if (act == 1u && len >= 3u) {
            ul_flav_cfg[ti] = (uint8_t)clamp((int32_t)d[2], 0, 100);
            ul_modpro_ui_dirty = 1u;
        }
        ul_modpro_syx_rep[n++] = 92u;
        ul_modpro_syx_rep[n++] = (uint8_t)(act & 127u);
        ul_modpro_syx_rep[n++] = (uint8_t)ti;
        ul_modpro_syx_rep[n++] = ul_flav_cfg[ti] & 127u;
        ul_modpro_syx_rep[n++] = (uint8_t)ul_flav_eff(ti) & 127u;
        ul_modpro_syx_len = (uint8_t)n;
        return 1;
    }

    if (op == 93u) {
        /* [93, act(0=get_note,1=set_note,2=clr_note,3=clr_trk,4=get_slot), trk, note/slot, cut+64, res+64, env+64, pan+64, tune+24] */
        uint32_t act = len >= 1u ? d[0] : 0u;
        uint32_t ti  = (len >= 2u ? d[1] : song.sel) % NTRK;
        if (act == 1u && len >= 8u) {
            uint8_t nt = d[2] & 127u;
            int8_t cut = (int8_t)clamp((int32_t)d[3] - 64, -64, 63);
            int8_t res = (int8_t)clamp((int32_t)d[4] - 64, -64, 63);
            int8_t env = (int8_t)clamp((int32_t)d[5] - 64, -64, 63);
            int8_t pan = (int8_t)clamp((int32_t)d[6] - 64, -64, 63);
            int8_t tun = (int8_t)clamp((int32_t)d[7] - 24, -24, 24);
            int32_t idx = ul_nlock_set(ti, nt, cut, res, env, pan, tun);
            ul_nlock_ui_note[ti] = nt;
            ul_modpro_ui_dirty = 1u;
            ul_modpro_syx_rep[n++] = 93u;
            ul_modpro_syx_rep[n++] = 1u;
            ul_modpro_syx_rep[n++] = (uint8_t)ti;
            ul_modpro_syx_rep[n++] = nt;
            ul_modpro_syx_rep[n++] = idx >= 0 ? (uint8_t)idx : 127u;
            ul_modpro_syx_rep[n++] = idx >= 0 ? 0u : 1u;
            ul_modpro_syx_rep[n++] = ul_nlock_has[ti] & 127u;
            ul_modpro_syx_len = (uint8_t)n;
            return 1;
        }
        if (act == 2u && len >= 3u) {
            uint8_t nt = d[2] & 127u;
            ul_nlock_clear_note(ti, nt);
            ul_modpro_ui_dirty = 1u;
            ul_modpro_syx_rep[n++] = 93u;
            ul_modpro_syx_rep[n++] = 2u;
            ul_modpro_syx_rep[n++] = (uint8_t)ti;
            ul_modpro_syx_rep[n++] = nt;
            ul_modpro_syx_rep[n++] = ul_nlock_has[ti] & 127u;
            ul_modpro_syx_len = (uint8_t)n;
            return 1;
        }
        if (act == 3u) {
            ul_nlock_clear_track(ti);
            ul_modpro_ui_dirty = 1u;
            ul_modpro_syx_rep[n++] = 93u;
            ul_modpro_syx_rep[n++] = 3u;
            ul_modpro_syx_rep[n++] = (uint8_t)ti;
            ul_modpro_syx_rep[n++] = 0u;
            ul_modpro_syx_len = (uint8_t)n;
            return 1;
        }
        if (act == 4u) {
            uint32_t si = (len >= 3u ? d[2] : 0u) % UL_NLOCK_MAX;
            const ul_nlock_rule_t *r = &ul_nlock[ti][si];
            ul_modpro_syx_rep[n++] = 93u;
            ul_modpro_syx_rep[n++] = 4u;
            ul_modpro_syx_rep[n++] = (uint8_t)ti;
            ul_modpro_syx_rep[n++] = (uint8_t)si;
            ul_modpro_syx_rep[n++] = r->active & 1u;
            ul_modpro_syx_rep[n++] = r->note & 127u;
            ul_modpro_syx_rep[n++] = (uint8_t)(r->cut_off + 64) & 127u;
            ul_modpro_syx_rep[n++] = (uint8_t)(r->res_off + 64) & 127u;
            ul_modpro_syx_rep[n++] = (uint8_t)(r->env_off + 64) & 127u;
            ul_modpro_syx_rep[n++] = (uint8_t)(r->pan_off + 64) & 127u;
            ul_modpro_syx_rep[n++] = (uint8_t)(r->tune_st + 24) & 127u;
            ul_modpro_syx_len = (uint8_t)n;
            return 1;
        }
        {
            uint8_t nt = (len >= 3u ? d[2] : 60u) & 127u;
            int8_t lut = ul_nlock_lut[ti][nt];
            const ul_nlock_rule_t *r = lut > 0 ? &ul_nlock[ti][(uint32_t)(lut - 1)] : 0;
            ul_modpro_syx_rep[n++] = 93u;
            ul_modpro_syx_rep[n++] = 0u;
            ul_modpro_syx_rep[n++] = (uint8_t)ti;
            ul_modpro_syx_rep[n++] = nt;
            ul_modpro_syx_rep[n++] = (r && r->active) ? 1u : 0u;
            ul_modpro_syx_rep[n++] = (uint8_t)((r ? r->cut_off : 0) + 64) & 127u;
            ul_modpro_syx_rep[n++] = (uint8_t)((r ? r->res_off : 0) + 64) & 127u;
            ul_modpro_syx_rep[n++] = (uint8_t)((r ? r->env_off : 0) + 64) & 127u;
            ul_modpro_syx_rep[n++] = (uint8_t)((r ? r->pan_off : 0) + 64) & 127u;
            ul_modpro_syx_rep[n++] = (uint8_t)((r ? r->tune_st : 0) + 24) & 127u;
            ul_modpro_syx_rep[n++] = ul_nlock_has[ti] & 127u;
            ul_modpro_syx_len = (uint8_t)n;
            return 1;
        }
    }

    if (op == 94u) {
        /* [94, act(0=get,1=set_ui_sel), trk, smat_slot, kmpx_sel, kmpx_mode, nlock_note, nlock_oct, nlock_page] */
        uint32_t act = len >= 1u ? d[0] : 0u;
        if (act >= 2u)
            return 0;
        if (act == 0u && (len <= 1u || (len >= 2u && d[1] <= 5u)))
            return 0;
        if (act == 1u && len < 8u)
            return 0;
        uint32_t ti  = (len >= 2u ? d[1] : song.sel) % NTRK;
        if (act == 1u && len >= 8u) {
            ul_smat_ui_slot[ti]  = d[2] % UL_SMAT_SLOTS;
            ul_kmpx_ui_sel[ti]   = d[3] % UL_KMPX_N;
            ul_kmpx_ui_mode[ti]  = d[4] & 1u;
            ul_nlock_ui_note[ti] = d[5] & 127u;
            ul_nlock_ui_oct[ti]  = (uint8_t)clamp((int32_t)d[6], 0, 96);
            ul_nlock_ui_page[ti] = d[7] & 1u;
            ul_modpro_ui_dirty = 1u;
        }
        ul_modpro_syx_rep[n++] = 94u;
        ul_modpro_syx_rep[n++] = (uint8_t)ti;
        ul_modpro_syx_rep[n++] = ul_smat_ui_slot[ti] % UL_SMAT_SLOTS;
        ul_modpro_syx_rep[n++] = ul_kmpx_ui_sel[ti] % UL_KMPX_N;
        ul_modpro_syx_rep[n++] = ul_kmpx_ui_mode[ti] & 1u;
        ul_modpro_syx_rep[n++] = ul_nlock_ui_note[ti] & 127u;
        ul_modpro_syx_rep[n++] = ul_nlock_ui_oct[ti] & 127u;
        ul_modpro_syx_rep[n++] = ul_nlock_ui_page[ti] & 1u;
        ul_modpro_syx_len = (uint8_t)n;
        return 1;
    }

    /* op == 95u: Capability & status summary */
    {
        uint32_t ti = (len >= 1u ? d[0] : song.sel) % NTRK;
        ul_modpro_syx_rep[n++] = 95u;
        ul_modpro_syx_rep[n++] = 1u;
        ul_modpro_syx_rep[n++] = UL_SMAT_SLOTS & 127u;
        ul_modpro_syx_rep[n++] = UL_KMPX_N & 127u;
        ul_modpro_syx_rep[n++] = UL_NLOCK_MAX & 127u;
        ul_modpro_syx_rep[n++] = SM_SRC_N & 127u;
        ul_modpro_syx_rep[n++] = SM_DST_N & 127u;
        ul_modpro_syx_rep[n++] = ul_nlock_has[ti] & 127u;
        ul_modpro_syx_rep[n++] = ul_flav_cfg[ti] & 127u;
        ul_modpro_syx_len = (uint8_t)n;
        return 1;
    }
}

static int ul_nlock_v2_sysex(const uint8_t *a, uint32_t n)
{
    uint32_t op, len, sub, ti, k, rep_n = 0u;
    const uint8_t *d;
    if (!a || n == 0u)
        return 0;
    ul_modpro_ensure_defaults();
    ul_nlock_v2_ensure_defaults();
    ul_modpro_syx_len = 0u;

    if (a[0] <= 5u) {
        op = 87u;
        d = a;
        len = n;
    } else {
        op = a[0] & 0x7Fu;
        d = (n > 1u) ? (a + 1u) : a;
        len = (n > 1u) ? (n - 1u) : 0u;
    }
    sub = (len >= 1u) ? d[0] : 0u;
    ti  = (len >= 2u ? d[1] : song.sel) % NTRK;

    if (sub == 0u) {
        uint32_t vi = (len >= 3u ? d[2] : 0u) % UL_NLOCK_VAR_MAX;
        const ul_nlock_var_t *vr = &ul_nlock_vars[ti][vi];
        uint8_t env_mask = 0u;
        ul_modpro_syx_rep[rep_n++] = (uint8_t)op;
        ul_modpro_syx_rep[rep_n++] = 0u;
        ul_modpro_syx_rep[rep_n++] = (uint8_t)ti;
        ul_modpro_syx_rep[rep_n++] = (uint8_t)vi;
        ul_modpro_syx_rep[rep_n++] = vr->active & 1u;
        ul_modpro_syx_rep[rep_n++] = vr->e_mask & 0x7Fu;
        ul_modpro_syx_rep[rep_n++] = (vr->e_mask >> 7) & 1u;
        for (k = 0u; k < 8u; k++) {
            uint16_t u = (uint16_t)((int32_t)vr->e[k] + 8192);
            ul_modpro_syx_rep[rep_n++] = (uint8_t)(u & 0x7Fu);
            ul_modpro_syx_rep[rep_n++] = (uint8_t)((u >> 7) & 0x7Fu);
        }
        for (k = 0u; k < 4u; k++) {
            if (vr->env[k] >= 0)
                env_mask |= (uint8_t)(1u << k);
        }
        ul_modpro_syx_rep[rep_n++] = env_mask;
        for (k = 0u; k < 4u; k++)
            ul_modpro_syx_rep[rep_n++] = (vr->env[k] >= 0) ? (uint8_t)(vr->env[k] & 0x7Fu) : 0u;
        ul_modpro_syx_rep[rep_n++] = (uint8_t)(vr->cut_off + 64) & 0x7Fu;
        ul_modpro_syx_rep[rep_n++] = (uint8_t)(vr->res_off + 64) & 0x7Fu;
        ul_modpro_syx_rep[rep_n++] = (uint8_t)(vr->pan_off + 64) & 0x7Fu;
        ul_modpro_syx_rep[rep_n++] = (uint8_t)(vr->tune_st + 24) & 0x7Fu;
        ul_modpro_syx_rep[rep_n++] = vr->vel_scale & 0x7Fu;
        ul_modpro_syx_rep[rep_n++] = (vr->vel_scale >> 7) & 1u;
        ul_modpro_syx_rep[rep_n++] = (uint8_t)(vr->fx_send_off + 64) & 0x7Fu;
        ul_modpro_syx_rep[rep_n++] = (vr->dual_sub_eng < DU_ENG_N) ? vr->dual_sub_eng : 127u;
        ul_modpro_syx_rep[rep_n++] = (vr->route_trk < NTRK) ? vr->route_trk : 127u;
        for (k = 0u; k < 8u; k++)
            ul_modpro_syx_rep[rep_n++] = (uint8_t)vr->label[k] & 0x7Fu;
        ul_modpro_syx_len = (uint8_t)rep_n;
        return 1;
    }

    if (sub == 1u) {
        uint32_t vi = (len >= 3u ? d[2] : 0u) % UL_NLOCK_VAR_MAX;
        if (len < 36u) {
            ul_modpro_syx_rep[rep_n++] = (uint8_t)op;
            ul_modpro_syx_rep[rep_n++] = 1u;
            ul_modpro_syx_rep[rep_n++] = (uint8_t)ti;
            ul_modpro_syx_rep[rep_n++] = (uint8_t)vi;
            ul_modpro_syx_rep[rep_n++] = 1u;
            ul_modpro_syx_rep[rep_n++] = 0u;
            ul_modpro_syx_rep[rep_n++] = ul_nlock_has_e_ovr(ti) & 1u;
            ul_modpro_syx_len = (uint8_t)rep_n;
            return 1;
        }
        {
            ul_nlock_var_t tmp;
            uint8_t env_mask = d[22] & 0x0Fu;
            uint16_t vs = (uint16_t)((d[31] & 0x7Fu) | ((d[32] & 1u) << 7));
            ul_nlock_var_init_slot(&tmp, vi);
            tmp.active = d[3] & 1u;
            tmp.e_mask = (uint8_t)((d[4] & 0x7Fu) | ((d[5] & 1u) << 7));
            for (k = 0u; k < 8u; k++) {
                uint16_t u = (uint16_t)((d[6u + 2u * k] & 0x7Fu) | ((d[7u + 2u * k] & 0x7Fu) << 7));
                tmp.e[k] = (int16_t)((int32_t)u - 8192);
            }
            for (k = 0u; k < 4u; k++)
                tmp.env[k] = (env_mask & (1u << k)) ? (int16_t)(d[23u + k] & 0x7Fu) : -1;
            tmp.cut_off      = (int8_t)clamp((int32_t)(d[27] & 0x7Fu) - 64, -64, 63);
            tmp.res_off      = (int8_t)clamp((int32_t)(d[28] & 0x7Fu) - 64, -64, 63);
            tmp.pan_off      = (int8_t)clamp((int32_t)(d[29] & 0x7Fu) - 64, -64, 63);
            tmp.tune_st      = (int8_t)clamp((int32_t)(d[30] & 0x7Fu) - 24, -24, 24);
            tmp.vel_scale    = (uint8_t)clamp((int32_t)vs, 25, 200);
            tmp.fx_send_off  = (int8_t)clamp((int32_t)(d[33] & 0x7Fu) - 64, -64, 63);
            tmp.dual_sub_eng = (d[34] >= DU_ENG_N || d[34] == 127u) ? 0xFFu : d[34];
            tmp.route_trk    = (d[35] >= NTRK || d[35] == 127u) ? 0xFFu : d[35];
            if (len > 36u) {
                uint32_t ln = len - 36u;
                if (ln > 7u) ln = 7u;
                for (k = 0u; k < ln && d[36u + k]; k++)
                    tmp.label[k] = (char)d[36u + k];
                if (k > 0u)
                    tmp.label[k] = 0;
            }
            (void)ul_nlock_var_set(ti, vi, &tmp);
            ul_modpro_ui_dirty = 1u;
            ul_modpro_syx_rep[rep_n++] = (uint8_t)op;
            ul_modpro_syx_rep[rep_n++] = 1u;
            ul_modpro_syx_rep[rep_n++] = (uint8_t)ti;
            ul_modpro_syx_rep[rep_n++] = (uint8_t)vi;
            ul_modpro_syx_rep[rep_n++] = 0u;
            ul_modpro_syx_rep[rep_n++] = ul_nlock_vars[ti][vi].active & 1u;
            ul_modpro_syx_rep[rep_n++] = ul_nlock_has_e_ovr(ti) & 1u;
            ul_modpro_syx_len = (uint8_t)rep_n;
            return 1;
        }
    }

    if (sub == 2u) {
        if (len < 4u) {
            ul_modpro_syx_rep[rep_n++] = (uint8_t)op;
            ul_modpro_syx_rep[rep_n++] = 2u;
            ul_modpro_syx_rep[rep_n++] = (uint8_t)ti;
            ul_modpro_syx_rep[rep_n++] = 0u;
            ul_modpro_syx_rep[rep_n++] = 0u;
            ul_modpro_syx_rep[rep_n++] = 0u;
            ul_modpro_syx_rep[rep_n++] = 1u;
            ul_modpro_syx_rep[rep_n++] = ul_nlock_has[ti] & 0x7Fu;
            ul_modpro_syx_rep[rep_n++] = ul_nlock_has_e_ovr(ti) & 1u;
            ul_modpro_syx_len = (uint8_t)rep_n;
            return 1;
        }
        {
            uint8_t lo = d[2] & 0x7Fu;
            uint8_t hi = (len >= 5u) ? (d[3] & 0x7Fu) : lo;
            uint8_t vid = (len >= 5u) ? d[4] : d[3];
            int32_t res;
            if (vid > UL_NLOCK_VAR_MAX)
                vid = (uint8_t)UL_NLOCK_VAR_MAX;
            res = (lo == hi) ? ul_nlock_bind_note_var(ti, lo, vid)
                             : ul_nlock_bind_range_var(ti, lo, hi, vid);
            ul_modpro_ui_dirty = 1u;
            ul_modpro_syx_rep[rep_n++] = (uint8_t)op;
            ul_modpro_syx_rep[rep_n++] = 2u;
            ul_modpro_syx_rep[rep_n++] = (uint8_t)ti;
            ul_modpro_syx_rep[rep_n++] = lo;
            ul_modpro_syx_rep[rep_n++] = hi;
            ul_modpro_syx_rep[rep_n++] = vid;
            ul_modpro_syx_rep[rep_n++] = (res >= 0) ? 0u : 1u;
            ul_modpro_syx_rep[rep_n++] = ul_nlock_has[ti] & 0x7Fu;
            ul_modpro_syx_rep[rep_n++] = ul_nlock_has_e_ovr(ti) & 1u;
            ul_modpro_syx_len = (uint8_t)rep_n;
            return 1;
        }
    }

    if (sub == 3u) {
        uint32_t vi = (len >= 3u ? d[2] : 0u) % UL_NLOCK_VAR_MAX;
        ul_nlock_var_t *vr = &ul_nlock_vars[ti][vi];
        if (len < 4u) {
            ul_modpro_syx_rep[rep_n++] = (uint8_t)op;
            ul_modpro_syx_rep[rep_n++] = 3u;
            ul_modpro_syx_rep[rep_n++] = (uint8_t)ti;
            ul_modpro_syx_rep[rep_n++] = (uint8_t)vi;
            ul_modpro_syx_rep[rep_n++] = 127u;
            ul_modpro_syx_rep[rep_n++] = 127u;
            ul_modpro_syx_rep[rep_n++] = 1u;
            ul_modpro_syx_len = (uint8_t)rep_n;
            return 1;
        }
        vr->route_trk = (d[3] == 127u || d[3] >= NTRK) ? 0xFFu : d[3];
        if (len >= 5u)
            vr->dual_sub_eng = (d[4] == 127u || d[4] >= DU_ENG_N) ? 0xFFu : d[4];
        vr->active = 1u;
        ul_nlock_v2_refresh_flags(ti);
        ul_modpro_ui_dirty = 1u;
        ul_modpro_syx_rep[rep_n++] = (uint8_t)op;
        ul_modpro_syx_rep[rep_n++] = 3u;
        ul_modpro_syx_rep[rep_n++] = (uint8_t)ti;
        ul_modpro_syx_rep[rep_n++] = (uint8_t)vi;
        ul_modpro_syx_rep[rep_n++] = (vr->route_trk < NTRK) ? vr->route_trk : 127u;
        ul_modpro_syx_rep[rep_n++] = (vr->dual_sub_eng < DU_ENG_N) ? vr->dual_sub_eng : 127u;
        ul_modpro_syx_rep[rep_n++] = ul_nlock_has_e_ovr(ti) & 1u;
        ul_modpro_syx_len = (uint8_t)rep_n;
        return 1;
    }

    if (sub == 4u) {
        uint32_t act_mask = 0u, eovr_mask = 0u, route_cnt = 0u;
        for (k = 0u; k < UL_NLOCK_VAR_MAX; k++) {
            const ul_nlock_var_t *vr = &ul_nlock_vars[ti][k];
            if (vr->active) {
                act_mask |= (1u << k);
                if (vr->e_mask || vr->env[0] >= 0 || vr->env[1] >= 0 || vr->env[2] >= 0 || vr->env[3] >= 0 ||
                    (vr->dual_sub_eng != 0xFFu && vr->dual_sub_eng < DU_ENG_N))
                    eovr_mask |= (1u << k);
            }
        }
        for (k = 0u; k < UL_NLOCK_MAX; k++) {
            const ul_nlock_rule_t *r = &ul_nlock[ti][k];
            if (r->active && r->var_id >= 1u && r->var_id <= UL_NLOCK_VAR_MAX) {
                const ul_nlock_var_t *vr = &ul_nlock_vars[ti][r->var_id - 1u];
                if (vr->active && vr->route_trk < NTRK)
                    route_cnt++;
            }
        }
        ul_modpro_syx_rep[rep_n++] = (uint8_t)op;
        ul_modpro_syx_rep[rep_n++] = 4u;
        ul_modpro_syx_rep[rep_n++] = (uint8_t)ti;
        ul_modpro_syx_rep[rep_n++] = (uint8_t)(act_mask & 0x7Fu);
        ul_modpro_syx_rep[rep_n++] = (uint8_t)((act_mask >> 7) & 0x7Fu);
        ul_modpro_syx_rep[rep_n++] = (uint8_t)((act_mask >> 14) & 3u);
        ul_modpro_syx_rep[rep_n++] = (uint8_t)(eovr_mask & 0x7Fu);
        ul_modpro_syx_rep[rep_n++] = (uint8_t)((eovr_mask >> 7) & 0x7Fu);
        ul_modpro_syx_rep[rep_n++] = (uint8_t)((eovr_mask >> 14) & 3u);
        ul_modpro_syx_rep[rep_n++] = ul_nlock_has[ti] & 0x7Fu;
        ul_modpro_syx_rep[rep_n++] = ul_nlock_has_e_ovr(ti) & 1u;
        ul_modpro_syx_rep[rep_n++] = (uint8_t)(route_cnt & 0x7Fu);
        ul_modpro_syx_len = (uint8_t)rep_n;
        return 1;
    }

    if (sub == 5u) {
        uint32_t mode = (len >= 3u) ? d[2] : 0u;
        uint32_t vi   = (len >= 4u ? d[3] : 0u) % UL_NLOCK_VAR_MAX;
        if (mode == 1u) {
            ul_nlock_var_clear(ti, vi);
        } else if (mode == 2u) {
            for (k = 0u; k < UL_NLOCK_VAR_MAX; k++)
                ul_nlock_var_init_slot(&ul_nlock_vars[ti][k], k);
            ul_nlock_v2_refresh_flags(ti);
        } else {
            ul_nlock_clear_track(ti);
            for (k = 0u; k < UL_NLOCK_VAR_MAX; k++)
                ul_nlock_var_init_slot(&ul_nlock_vars[ti][k], k);
            ul_nlock_v2_refresh_flags(ti);
        }
        ul_modpro_ui_dirty = 1u;
        ul_modpro_syx_rep[rep_n++] = (uint8_t)op;
        ul_modpro_syx_rep[rep_n++] = 5u;
        ul_modpro_syx_rep[rep_n++] = (uint8_t)ti;
        ul_modpro_syx_rep[rep_n++] = (uint8_t)(mode & 0x7Fu);
        ul_modpro_syx_rep[rep_n++] = ul_nlock_has[ti] & 0x7Fu;
        ul_modpro_syx_rep[rep_n++] = ul_nlock_has_e_ovr(ti) & 1u;
        ul_modpro_syx_len = (uint8_t)rep_n;
        return 1;
    }

    return 0;
}

static int ul_nlock_v2_sysex_emit(const uint8_t *a, uint32_t n, void (*emit)(uint32_t))
{
    uint32_t k;
    if (!ul_nlock_v2_sysex(a, n))
        return 0;
    if (emit) {
        for (k = 0u; k < ul_modpro_syx_len; k++)
            emit(ul_modpro_syx_rep[k]);
    }
    return 1;
}

#endif /* UNLEASHED_UL_MODPRO_C */
