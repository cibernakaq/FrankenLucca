/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Lote 18 (Wave 4 Track 4C):
 *   1. Vector Waypoints (Seeds-style 4-corner A/B/C/D bilinear morph + Orbit LFO)
 *   2. HYPER8 Curated Macro Templates (8 templates x 5 expressive non-destructive pots)
 *   3. Smart Musical Explorer (ul_mut_smart_apply: bounded FX & ENV style presets)
 *   4. UI Pages (GR_WAYPNTS, GR_H8_TMPL) + Touch + ED_CRV SysEx (108, 109, 110) */
#include "ul_waypoints.h"

#ifndef UL_WAYPOINTS_DSP_DONE
#define UL_WAYPOINTS_DSP_DONE

/* Match ui.c param_kept() so DSP & SysEx paths work identically with or without ui.c */
static inline int ul_wp_param_kept(uint32_t i)
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE || (i >= P_AMODE && i <= P_SGATE) ||
           (i >= P_SLCR && i <= P_SLDEPTH) || i == P_CHRD || i == P_VOICE || i == P_SQNT;
}

static inline int32_t ul_wp_f2_cut_get(const ul_duell_trk_t *d)
{
    return clamp(90 + (int32_t)d->f2_cut_off, 0, 127);
}

static inline void ul_wp_f2_cut_set(ul_duell_trk_t *d, int32_t v)
{
    d->f2_cut_off = (int8_t)(clamp(v, 0, 127) - 90);
}

static uint32_t ul_wp_rng_next(void)
{
    uint32_t x = ul_mut_smart_rng ? ul_mut_smart_rng : 0xA53C9E17u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    ul_mut_smart_rng = x;
    return x;
}

static int32_t ul_wp_bilerp(int32_t a, int32_t b, int32_t c, int32_t d, uint8_t x, uint8_t y)
{
    int32_t wx = clamp((int32_t)x, 0, 127);
    int32_t wy = clamp((int32_t)y, 0, 127);
    int32_t ix = 127 - wx;
    int32_t iy = 127 - wy;
    int32_t num = a * ix * iy + b * wx * iy + c * ix * wy + d * wx * wy;
    if (num >= 0)
        return (num + 8064) / 16129;
    return -((-num + 8064) / 16129);
}

static void ul_wp_clamp_corner(const track_t *t, ul_wp_corner_t *c)
{
    uint32_t k;
    for (k = 0u; k < 8u; k++) {
        const param_desc_t *d = track_desc(t, P_E0 + k);
        c->e[k] = (int16_t)clamp(c->e[k], d->min, d->max);
    }
    c->atk    = (int16_t)clamp(c->atk,    0, 127);
    c->dec    = (int16_t)clamp(c->dec,    0, 127);
    c->sus    = (int16_t)clamp(c->sus,    0, 127);
    c->rel    = (int16_t)clamp(c->rel,    0, 127);
    c->ed_flt = (int16_t)clamp(c->ed_flt, -64, 63);
    c->ed_pit = (int16_t)clamp(c->ed_pit, -64, 63);
    c->ed_shp = (int16_t)clamp(c->ed_shp, -64, 63);
    c->dist   = (int16_t)clamp(c->dist,   0, 127);
    c->chor   = (int16_t)clamp(c->chor,   0, 127);
    c->dly    = (int16_t)clamp(c->dly,    0, 127);
    c->rev    = (int16_t)clamp(c->rev,    0, 127);
    c->f2_cut = (uint8_t)clamp(c->f2_cut, 0, 127);
    c->f2_res = (uint8_t)clamp(c->f2_res, 0, 127);
}

static void ul_wp_snap_to(uint32_t ti, ul_wp_corner_t *dst)
{
    const track_t *t = &trk[ti % NTRK];
    const ul_duell_trk_t *dl = &ul_ext.duell[ti % NTRK];
    uint32_t k;
    for (k = 0u; k < 8u; k++)
        dst->e[k] = t->p[P_E0 + k];
    dst->atk    = t->p[P_ATK];
    dst->dec    = t->p[P_DEC];
    dst->sus    = t->p[P_SUS];
    dst->rel    = t->p[P_REL];
    dst->ed_flt = t->p[P_ED_FLT];
    dst->ed_pit = t->p[P_ED_PIT];
    dst->ed_shp = t->p[P_ED_SHP];
    dst->dist   = t->p[P_DIST];
    dst->chor   = t->p[P_CHOR];
    dst->dly    = t->p[P_DLY];
    dst->rev    = t->p[P_REV];
    dst->f2_cut = (uint8_t)ul_wp_f2_cut_get(dl);
    dst->f2_res = dl->f2_res;
    dst->valid  = 1u;
}

static void ul_wp_offset_engine_param(const track_t *t, ul_wp_corner_t *c, uint32_t k, int32_t pct_delta)
{
    const param_desc_t *d = track_desc(t, P_E0 + k);
    int32_t span = d->max - d->min;
    if (d->fmt == F_ENUM || span <= 8)
        return;
    c->e[k] = (int16_t)clamp((int32_t)c->e[k] + (span * pct_delta) / 100, d->min, d->max);
}

static void ul_wp_seed_corners(uint32_t ti)
{
    ti %= NTRK;
    const track_t *t = &trk[ti];
    ul_wp_trk_t *w = &ul_wpt_cfg[ti];
    uint32_t k;

    /* Corner A (0,0): exact snapshot of current track sound */
    ul_wp_snap_to(ti, &w->corner[0]);

    /* Corner B (127,0): BRIGHT / HARMONIC EDGE */
    w->corner[1] = w->corner[0];
    for (k = 1u; k < 8u; k++)
        ul_wp_offset_engine_param(t, &w->corner[1], k, (k & 1u) ? 22 : 14);
    w->corner[1].ed_flt = (int16_t)(w->corner[0].ed_flt + 24);
    w->corner[1].ed_shp = (int16_t)(w->corner[0].ed_shp + 20);
    w->corner[1].atk    = (int16_t)(w->corner[0].atk - 8);
    w->corner[1].dec    = (int16_t)(w->corner[0].dec - 10);
    w->corner[1].dist   = (int16_t)(w->corner[0].dist + 18);
    w->corner[1].f2_cut = (uint8_t)clamp((int32_t)w->corner[0].f2_cut + 22, 0, 127);
    w->corner[1].f2_res = (uint8_t)clamp((int32_t)w->corner[0].f2_res + 12, 0, 110);
    ul_wp_clamp_corner(t, &w->corner[1]);

    /* Corner C (0,127): DEEP / WARM BODY */
    w->corner[2] = w->corner[0];
    for (k = 1u; k < 8u; k++)
        ul_wp_offset_engine_param(t, &w->corner[2], k, (k == 4u || k == 7u) ? -18 : -10);
    w->corner[2].ed_flt = (int16_t)(w->corner[0].ed_flt - 22);
    w->corner[2].atk    = (int16_t)(w->corner[0].atk + 18);
    w->corner[2].dec    = (int16_t)(w->corner[0].dec + 16);
    w->corner[2].rel    = (int16_t)(w->corner[0].rel + 24);
    w->corner[2].chor   = (int16_t)(w->corner[0].chor + 28);
    w->corner[2].rev    = (int16_t)(w->corner[0].rev + 24);
    w->corner[2].f2_cut = (uint8_t)clamp((int32_t)w->corner[0].f2_cut - 26, 16, 127);
    w->corner[2].f2_res = (uint8_t)clamp((int32_t)w->corner[0].f2_res + 16, 0, 110);
    ul_wp_clamp_corner(t, &w->corner[2]);

    /* Corner D (127,127): SHIMMER / WIDE SPACE */
    w->corner[3] = w->corner[0];
    for (k = 1u; k < 8u; k++)
        ul_wp_offset_engine_param(t, &w->corner[3], k, (k == 7u || k == 1u) ? 28 : 16);
    w->corner[3].ed_flt = (int16_t)(w->corner[0].ed_flt + 12);
    w->corner[3].ed_shp = (int16_t)(w->corner[0].ed_shp + 26);
    w->corner[3].atk    = (int16_t)(w->corner[0].atk + 12);
    w->corner[3].sus    = (int16_t)(w->corner[0].sus + 16);
    w->corner[3].rel    = (int16_t)(w->corner[0].rel + 34);
    w->corner[3].chor   = (int16_t)(w->corner[0].chor + 38);
    w->corner[3].dly    = (int16_t)(w->corner[0].dly + 32);
    w->corner[3].rev    = (int16_t)(w->corner[0].rev + 44);
    w->corner[3].f2_cut = (uint8_t)clamp((int32_t)w->corner[0].f2_cut + 10, 0, 127);
    w->corner[3].f2_res = (uint8_t)clamp((int32_t)w->corner[0].f2_res + 20, 0, 110);
    ul_wp_clamp_corner(t, &w->corner[3]);

    w->eng_sig = (uint8_t)(t->eng_req + 1u);
}

static const char *const UL_FAV_DEF_TAGS[UL_FAV_N] = {
    "A:INIT", "B:WARM", "C:BELL", "D:BASS", "E:LEAD", "F:PAD", "G:PLUK", "H:FX"
};

static void ul_wp_ensure_defaults(void)
{
    uint32_t ti, k;
    if (!ul_wp_inited) {
        ul_wp_inited = 1u;
        if (!ul_mut_smart_rng)
            ul_mut_smart_rng = 0x5A17D391u;
        for (ti = 0u; ti < NTRK; ti++) {
            ul_wp_trk_t *w = &ul_wpt_cfg[ti];
            if (!w->orbit_rate) w->orbit_rate = 32u;
            if (!w->orbit_amt)  w->orbit_amt  = 45u;
            w->eff_x = w->x;
            w->eff_y = w->y;
            for (k = 0u; k < UL_WP_TRAIL_N; k++) {
                w->trail_x[k] = w->x;
                w->trail_y[k] = w->y;
            }
        }
        for (k = 0u; k < UL_FAV_N; k++) {
            if (!ul_fav_slots[k].valid && !ul_fav_slots[k].label[0])
                str_cpy(ul_fav_slots[k].label, UL_FAV_DEF_TAGS[k], sizeof ul_fav_slots[k].label);
        }
    }
    for (ti = 0u; ti < NTRK; ti++) {
        ul_wp_trk_t *w = &ul_wpt_cfg[ti];
        if (!w->corner[0].valid && !w->corner[1].valid && !w->corner[2].valid && !w->corner[3].valid)
            ul_wp_seed_corners(ti);
    }
}

static void ul_fav_save(uint32_t ti, uint32_t slot, const char *label)
{
    ti %= NTRK;
    slot %= UL_FAV_N;
    ul_wp_ensure_defaults();
    const track_t *t = &trk[ti];
    const ul_duell_trk_t *dl = &ul_ext.duell[ti];
    const ul_wp_trk_t *w = &ul_wpt_cfg[ti];
    ul_fav_slot_t *f = &ul_fav_slots[slot];
    uint32_t k;

    for (k = 0u; k < 8u; k++)
        f->p[k] = t->p[P_E0 + k];
    f->atk    = t->p[P_ATK];
    f->dec    = t->p[P_DEC];
    f->sus    = t->p[P_SUS];
    f->rel    = t->p[P_REL];
    f->ed_flt = t->p[P_ED_FLT];
    f->ed_pit = t->p[P_ED_PIT];
    f->ed_shp = t->p[P_ED_SHP];
    f->eng    = (uint8_t)eng_idx(t->eng_req);
    f->preset = t->preset;
    f->f2_cut = (uint8_t)ul_wp_f2_cut_get(dl);
    f->f2_res = dl->f2_res;
    f->wp_x   = (uint8_t)clamp((int32_t)w->x, 0, 127);
    f->wp_y   = (uint8_t)clamp((int32_t)w->y, 0, 127);
    f->valid  = 1u;

    if (label && label[0])
        str_cpy(f->label, label, sizeof f->label);
    else if (!f->label[0])
        str_cpy(f->label, UL_FAV_DEF_TAGS[slot], sizeof f->label);

    ul_fav_active[ti] = (uint8_t)(slot + 1u);
    ul_fav_sel = (uint8_t)slot;
}

static int ul_fav_recall(uint32_t ti, uint32_t slot)
{
    ti %= NTRK;
    slot %= UL_FAV_N;
    ul_wp_ensure_defaults();
    const ul_fav_slot_t *f = &ul_fav_slots[slot];
    if (!f->valid)
        return 0;

    track_t *t = &trk[ti];
    ul_duell_trk_t *dl = &ul_ext.duell[ti];
    ul_wp_trk_t *w = &ul_wpt_cfg[ti];
    uint32_t e = eng_idx(f->eng);
    uint32_t k;

    if (!eng_ok(e))
        e = 0u;
    t->eng_req = (uint8_t)e;
    if (ENGINES[e] && ENGINES[e]->npresets)
        t->preset = (uint8_t)(f->preset % ENGINES[e]->npresets);

    for (k = 0u; k < 8u; k++) {
        uint32_t id = P_E0 + k;
        if (!ul_wp_param_kept(id)) {
            const param_desc_t *d = track_desc(t, id);
            t->p[id] = (int16_t)clamp(f->p[k], d->min, d->max);
        }
    }
    if (!ul_wp_param_kept(P_ATK))    t->p[P_ATK]    = (int16_t)clamp(f->atk, 0, 127);
    if (!ul_wp_param_kept(P_DEC))    t->p[P_DEC]    = (int16_t)clamp(f->dec, 0, 127);
    if (!ul_wp_param_kept(P_SUS))    t->p[P_SUS]    = (int16_t)clamp(f->sus, 0, 127);
    if (!ul_wp_param_kept(P_REL))    t->p[P_REL]    = (int16_t)clamp(f->rel, 0, 127);
    if (!ul_wp_param_kept(P_ED_FLT)) t->p[P_ED_FLT] = (int16_t)clamp(f->ed_flt, -64, 63);
    if (!ul_wp_param_kept(P_ED_PIT)) t->p[P_ED_PIT] = (int16_t)clamp(f->ed_pit, -64, 63);
    if (!ul_wp_param_kept(P_ED_SHP)) t->p[P_ED_SHP] = (int16_t)clamp(f->ed_shp, -64, 63);

    ul_wp_f2_cut_set(dl, f->f2_cut);
    dl->f2_res = (uint8_t)clamp(f->f2_res, 0, 127);
    w->x = (uint8_t)clamp(f->wp_x, 0, 127);
    w->y = (uint8_t)clamp(f->wp_y, 0, 127);
    w->eff_x = w->x;
    w->eff_y = w->y;
    w->active = 0u;

    ul_fav_active[ti] = (uint8_t)(slot + 1u);
    ul_fav_sel = (uint8_t)slot;
    return 1;
}

static void ul_wp_set_mode(uint8_t fav_mode)
{
    ul_wp_fav_mode = fav_mode ? 1u : 0u;
    if (!ul_wp_fav_mode)
        ul_fav_save_arm = 0u;
}

static void ul_wp_capture(uint32_t ti, uint32_t corner)
{
    ti %= NTRK;
    corner %= UL_WP_CORNERS;
    ul_wp_ensure_defaults();
    ul_wp_snap_to(ti, &ul_wpt_cfg[ti].corner[corner]);
    ul_wpt_cfg[ti].sel_corner = (uint8_t)corner;
}

static void ul_wp_apply_xy(uint32_t ti, uint8_t x, uint8_t y)
{
    ti %= NTRK;
    ul_wp_ensure_defaults();
    track_t *t = &trk[ti];
    ul_duell_trk_t *dl = &ul_ext.duell[ti];
    const ul_wp_trk_t *w = &ul_wpt_cfg[ti];
    const ul_wp_corner_t *ca = &w->corner[0];
    const ul_wp_corner_t *cb = &w->corner[1];
    const ul_wp_corner_t *cc = &w->corner[2];
    const ul_wp_corner_t *cd = &w->corner[3];
    uint32_t k;

    if (!ca->valid || !cb->valid || !cc->valid || !cd->valid)
        return;

    for (k = 0u; k < 8u; k++) {
        uint32_t id = P_E0 + k;
        if (!ul_wp_param_kept(id)) {
            const param_desc_t *d = track_desc(t, id);
            int32_t v = ul_wp_bilerp(ca->e[k], cb->e[k], cc->e[k], cd->e[k], x, y);
            t->p[id] = (int16_t)clamp(v, d->min, d->max);
        }
    }
    if (!ul_wp_param_kept(P_ATK))    t->p[P_ATK]    = (int16_t)clamp(ul_wp_bilerp(ca->atk,    cb->atk,    cc->atk,    cd->atk,    x, y), 0, 127);
    if (!ul_wp_param_kept(P_DEC))    t->p[P_DEC]    = (int16_t)clamp(ul_wp_bilerp(ca->dec,    cb->dec,    cc->dec,    cd->dec,    x, y), 0, 127);
    if (!ul_wp_param_kept(P_SUS))    t->p[P_SUS]    = (int16_t)clamp(ul_wp_bilerp(ca->sus,    cb->sus,    cc->sus,    cd->sus,    x, y), 0, 127);
    if (!ul_wp_param_kept(P_REL))    t->p[P_REL]    = (int16_t)clamp(ul_wp_bilerp(ca->rel,    cb->rel,    cc->rel,    cd->rel,    x, y), 0, 127);
    if (!ul_wp_param_kept(P_ED_FLT)) t->p[P_ED_FLT] = (int16_t)clamp(ul_wp_bilerp(ca->ed_flt, cb->ed_flt, cc->ed_flt, cd->ed_flt, x, y), -64, 63);
    if (!ul_wp_param_kept(P_ED_PIT)) t->p[P_ED_PIT] = (int16_t)clamp(ul_wp_bilerp(ca->ed_pit, cb->ed_pit, cc->ed_pit, cd->ed_pit, x, y), -64, 63);
    if (!ul_wp_param_kept(P_ED_SHP)) t->p[P_ED_SHP] = (int16_t)clamp(ul_wp_bilerp(ca->ed_shp, cb->ed_shp, cc->ed_shp, cd->ed_shp, x, y), -64, 63);
    if (!ul_wp_param_kept(P_DIST))   t->p[P_DIST]   = (int16_t)clamp(ul_wp_bilerp(ca->dist,   cb->dist,   cc->dist,   cd->dist,   x, y), 0, 127);
    if (!ul_wp_param_kept(P_CHOR))   t->p[P_CHOR]   = (int16_t)clamp(ul_wp_bilerp(ca->chor,   cb->chor,   cc->chor,   cd->chor,   x, y), 0, 127);
    if (!ul_wp_param_kept(P_DLY))    t->p[P_DLY]    = (int16_t)clamp(ul_wp_bilerp(ca->dly,    cb->dly,    cc->dly,    cd->dly,    x, y), 0, 127);
    if (!ul_wp_param_kept(P_REV))    t->p[P_REV]    = (int16_t)clamp(ul_wp_bilerp(ca->rev,    cb->rev,    cc->rev,    cd->rev,    x, y), 0, 127);

    ul_wp_f2_cut_set(dl, ul_wp_bilerp(ca->f2_cut, cb->f2_cut, cc->f2_cut, cd->f2_cut, x, y));
    dl->f2_res = (uint8_t)clamp(ul_wp_bilerp(ca->f2_res, cb->f2_res, cc->f2_res, cd->f2_res, x, y), 0, 127);
}

static void ul_wp_apply(uint32_t ti)
{
    ti %= NTRK;
    ul_wp_ensure_defaults();
    ul_wp_trk_t *w = &ul_wpt_cfg[ti];
    w->x = (uint8_t)clamp((int32_t)w->x, 0, 127);
    w->y = (uint8_t)clamp((int32_t)w->y, 0, 127);
    if (!w->orbit_on) {
        w->eff_x = w->x;
        w->eff_y = w->y;
    }
    if (w->active)
        ul_wp_apply_xy(ti, w->eff_x, w->eff_y);
}

static void ul_wp_orbit_tick(uint32_t ti)
{
    ti %= NTRK;
    ul_wp_ensure_defaults();
    ul_wp_trk_t *w = &ul_wpt_cfg[ti];
    ul_wp_rt_t *rt = &ul_wp_rt[ti];

    if (!w->orbit_on || !w->orbit_amt) {
        w->eff_x = w->x;
        w->eff_y = w->y;
        return;
    }

    {
        uint32_t inc = LFO_INC[w->orbit_rate & 127u];
        int32_t rad = ((int32_t)clamp(w->orbit_amt, 0, 100) * 63) / 100;
        int32_t ox = 0, oy = 0;
        uint32_t ph;

        rt->ph += inc;
        ph = rt->ph;
        switch (w->orbit_shape % UL_WP_ORB_N) {
        case UL_WP_ORB_FIG8:
            ox = (osc_sine(ph) * rad) >> 15;
            oy = (osc_sine(ph << 1) * rad) >> 15;
            break;
        case UL_WP_ORB_DIAMOND:
            ox = (ul_osc_tri_blamp(ph + 0x40000000u, 0u) * rad) >> 15;
            oy = (ul_osc_tri_blamp(ph, 0u) * rad) >> 15;
            break;
        case UL_WP_ORB_WANDER:
            ox = (((osc_sine(ph) * 3 + osc_sine(ph * 3u)) >> 2) * rad) >> 15;
            oy = (((osc_sine(ph + 0x40000000u) * 3 + osc_sine(ph * 2u + 0x30000000u)) >> 2) * rad) >> 15;
            break;
        default: /* UL_WP_ORB_CIRCLE */
            ox = (osc_sine(ph + 0x40000000u) * rad) >> 15;
            oy = (osc_sine(ph) * rad) >> 15;
            break;
        }
        w->eff_x = (uint8_t)clamp((int32_t)w->x + ox, 0, 127);
        w->eff_y = (uint8_t)clamp((int32_t)w->y + oy, 0, 127);

        if ((++rt->trail_div & 15u) == 0u) {
            w->trail_head = (uint8_t)((w->trail_head + 1u) % UL_WP_TRAIL_N);
            w->trail_x[w->trail_head] = w->eff_x;
            w->trail_y[w->trail_head] = w->eff_y;
        }
        if (w->active)
            ul_wp_apply_xy(ti, w->eff_x, w->eff_y);
    }
}

static void ul_wp_block_tick(uint32_t ti)
{
    ul_wp_orbit_tick(ti);
}

/* ---------------------------------------------------------------------------
 * 2. HYPER8 Curated Macro Templates (8 Templates x 5 Non-Destructive Pots)
 * --------------------------------------------------------------------------- */
typedef struct {
    const char *name;
    const char *abbr;
    int8_t base_e[7];   /* P_E1..P_E7 base template offset */
    int8_t base_env[4]; /* P_ATK, P_DEC, P_SUS, P_REL base template offset */
    /* Pot sensitivity weights (in % of full sweep at pot=63): [pot 0..4] */
    int8_t w_morph[UL_H8_TMPL_POTS];
    int8_t w_mod[UL_H8_TMPL_POTS];
    int8_t w_fb[UL_H8_TMPL_POTS];
    int8_t w_pw[UL_H8_TMPL_POTS];
    int8_t w_elvl[UL_H8_TMPL_POTS];
    int8_t w_etim[UL_H8_TMPL_POTS];
    int8_t w_dtn[UL_H8_TMPL_POTS];
    int8_t w_atk[UL_H8_TMPL_POTS];
    int8_t w_dec[UL_H8_TMPL_POTS];
    int8_t w_sus[UL_H8_TMPL_POTS];
    int8_t w_rel[UL_H8_TMPL_POTS];
} ul_h8_tmpl_def_t;

static const ul_h8_tmpl_def_t UL_H8_TMPLS[UL_H8_TMPL_N] = {
    /* 0: CUSTOM — neutral baseline + direct expressive 5-pot mapping */
    { "CUSTOM", "CUSTOM",
      {0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0},
      { 36,   0,  10,   0,  22}, /* morph */
      { 32,  24,   0,  14,   0}, /* mod */
      { 10,  36,   0,   8,   0}, /* fb */
      { 14,  18,  42,   0,  16}, /* pw/pd */
      { 20,  16,   0,  20,   0}, /* elvl */
      {  0,   0,  14, -24,   0}, /* etim */
      {  0,   0,  16,   0,  46}, /* detun */
      {  0,  -6,  14, -24,   0}, /* atk */
      {  0,   0,  12, -22,   0}, /* dec */
      {  0,   0,  18, -16,   0}, /* sus */
      {  0,   0,  34, -14,  10}  /* rel */
    },
    /* 1: POLY BRASS — warm detuned swells + brassy PD bite */
    { "POLY BRASS", "PBRASS",
      {6, 8, 4, 10, 4, 4, 14}, {12, 8, 12, 10},
      { 30,  10,   8,   0,  24},
      { 28,  26,   0,  16,   0},
      {  8,  32,   0,  10,   0},
      { 22,  24,  34,   0,  14},
      { 24,  18,   0,  22,   0},
      {  0,   0,  10, -20,   0},
      {  0,   0,  18,   0,  44},
      { -8, -10,  12, -26,   0},
      {  0,   0,  14, -16,   0},
      {  0,   0,  16, -12,   0},
      {  0,   0,  36, -12,   8}
    },
    /* 2: DX BELLS — crystalline inharmonic chime + sparkling decay */
    { "DX BELLS", "DXBELL",
      {8, 14, -2, 6, 2, 10, 8}, {-10, 14, -28, 22},
      { 40,   0,  12,   0,  26},
      { 34,  22,   0,  18,   0},
      {  6,  28,   0,   6,   0},
      { 18,  12,  38,   0,  18},
      { 26,  14,   0,  24,   0},
      {  0,   0,  18, -22,   0},
      {  0,   0,  14,   0,  42},
      {  0,   0,   8, -14,   0},
      {  0,   0,  20, -28,   0},
      {  0,   0,  10, -18,   0},
      {  0,   0,  40, -16,  12}
    },
    /* 3: ACID FM — tight squelchy FM/PD bassline with high bite & punch */
    { "ACID FM", "ACIDFM",
      {10, 20, 18, 22, 8, -12, -4}, {-12, -14, -18, -14},
      { 28,  16,   0,   8,  20},
      { 30,  34,   0,  22,   0},
      { 14,  42,   0,  14,   0},
      { 24,  28,  36,   0,  18},
      { 22,  24,   0,  26,   0},
      {  0,   0,   8, -28,   0},
      {  0,   0,  10,   0,  36},
      {  0,  -4,   4, -16,   0},
      {  0,   8,  14, -26,   0},
      {  0,   0,  12, -20,   0},
      {  0,   0,  24, -18,   6}
    },
    /* 4: GLASS PAD — airy stereo shimmer + slow bloom & long tails */
    { "GLASS PAD", "GLASPD",
      {18, 6, 0, 18, -2, 14, 18}, {22, 16, 18, 26},
      { 42,   0,  16,   0,  30},
      { 24,  18,   0,  12,   0},
      {  6,  24,   0,   4,   0},
      { 22,  14,  44,   0,  24},
      { 18,  12,   0,  16,   0},
      {  0,   0,  16, -20,   0},
      {  0,   0,  22,   0,  48},
      { -6,  -8,  18, -28,   0},
      {  0,   0,  18, -18,   0},
      {  0,   0,  20, -14,   0},
      {  0,   0,  42, -16,  14}
    },
    /* 5: WOOD PERC — woody transient strike + fast natural decay */
    { "WOOD PERC", "WDPERC",
      {4, 12, 6, -8, 4, -10, -2}, {-14, -20, -40, -10},
      { 32,   8,   6,  10,  18},
      { 28,  26,   0,  20,   0},
      {  8,  30,   0,  12,   0},
      { 18,  16,  30,   0,  12},
      { 22,  18,   0,  28,   0},
      {  0,   0,  12, -26,   0},
      {  0,   0,  10,   0,  38},
      {  0,   0,   6, -12,   0},
      {  0,   0,  18, -26,   0},
      {  0,   0,  10, -18,   0},
      {  0,   0,  28, -16,   8}
    },
    /* 6: CHOIR AIR — formant vocal bloom + wide ensemble chorus motion */
    { "CHOIR AIR", "CHOIR",
      {14, 4, -2, 14, -2, 12, 16}, {20, 14, 20, 22},
      { 38,   0,  14,   0,  28},
      { 24,  16,   0,  10,   0},
      {  6,  22,   0,   4,   0},
      { 28,  14,  42,   0,  20},
      { 18,  10,   0,  14,   0},
      {  0,   0,  16, -18,   0},
      {  0,   0,  20,   0,  46},
      { -6,  -6,  16, -26,   0},
      {  0,   0,  16, -16,   0},
      {  0,   0,  20, -12,   0},
      {  0,   0,  38, -14,  12}
    },
    /* 7: METL IND — aggressive cross-feedback + metallic clang & grit */
    { "METL IND", "METL",
      {16, 24, 24, 18, 10, 4, 20}, {-8, 8, -12, 12},
      { 34,  14,   8,  10,  26},
      { 32,  36,   0,  20,   0},
      { 16,  46,   0,  14,   0},
      { 20,  24,  38,   0,  22},
      { 24,  22,   0,  22,   0},
      {  0,   0,  12, -24,   0},
      {  0,   0,  18,   0,  48},
      {  0,  -6,   8, -16,   0},
      {  0,   0,  16, -22,   0},
      {  0,   0,  14, -18,   0},
      {  0,   0,  34, -16,  10}
    },
};

static int32_t ul_h8_tmpl_weighted(const int8_t *pots, const int8_t *w)
{
    int32_t acc = 0;
    uint32_t i;
    for (i = 0u; i < UL_H8_TMPL_POTS; i++)
        acc += (int32_t)pots[i] * (int32_t)w[i];
    return acc / 63;
}

static void ul_h8_tmpl_sync_base(uint32_t ti)
{
    ti %= NTRK;
    track_t *t = &trk[ti];
    ul_h8_tmpl_trk_t *cfg = &ul_h8_tmpl_cfg[ti];
    uint32_t k;

    if (!cfg->base_valid || t->p[P_E0] != cfg->app_e[0]) {
        for (k = 0u; k < 8u; k++) {
            cfg->base_e[k] = t->p[P_E0 + k];
            cfg->app_e[k]  = t->p[P_E0 + k];
        }
        for (k = 0u; k < 4u; k++) {
            cfg->base_env[k] = t->p[P_ATK + k];
            cfg->app_env[k]  = t->p[P_ATK + k];
        }
        cfg->base_valid = 1u;
        return;
    }

    for (k = 1u; k < 8u; k++) {
        int32_t diff = (int32_t)t->p[P_E0 + k] - (int32_t)cfg->app_e[k];
        if (diff != 0)
            cfg->base_e[k] = (int16_t)(cfg->base_e[k] + diff);
    }
    for (k = 0u; k < 4u; k++) {
        int32_t diff = (int32_t)t->p[P_ATK + k] - (int32_t)cfg->app_env[k];
        if (diff != 0)
            cfg->base_env[k] = (int16_t)(cfg->base_env[k] + diff);
    }
}

static void ul_h8_tmpl_apply(uint32_t ti)
{
    ti %= NTRK;
    track_t *t = &trk[ti];
    ul_h8_tmpl_trk_t *cfg = &ul_h8_tmpl_cfg[ti];
    const ul_h8_tmpl_def_t *td = &UL_H8_TMPLS[cfg->tmpl % UL_H8_TMPL_N];
    int32_t off_e[7], off_env[4];
    uint32_t k;

    ul_h8_tmpl_sync_base(ti);

    off_e[0] = (int32_t)td->base_e[0] + ul_h8_tmpl_weighted(cfg->pot, td->w_morph);
    off_e[1] = (int32_t)td->base_e[1] + ul_h8_tmpl_weighted(cfg->pot, td->w_mod);
    off_e[2] = (int32_t)td->base_e[2] + ul_h8_tmpl_weighted(cfg->pot, td->w_fb);
    off_e[3] = (int32_t)td->base_e[3] + ul_h8_tmpl_weighted(cfg->pot, td->w_pw);
    off_e[4] = (int32_t)td->base_e[4] + ul_h8_tmpl_weighted(cfg->pot, td->w_elvl);
    off_e[5] = (int32_t)td->base_e[5] + ul_h8_tmpl_weighted(cfg->pot, td->w_etim);
    off_e[6] = (int32_t)td->base_e[6] + ul_h8_tmpl_weighted(cfg->pot, td->w_dtn);

    off_env[0] = (int32_t)td->base_env[0] + ul_h8_tmpl_weighted(cfg->pot, td->w_atk);
    off_env[1] = (int32_t)td->base_env[1] + ul_h8_tmpl_weighted(cfg->pot, td->w_dec);
    off_env[2] = (int32_t)td->base_env[2] + ul_h8_tmpl_weighted(cfg->pot, td->w_sus);
    off_env[3] = (int32_t)td->base_env[3] + ul_h8_tmpl_weighted(cfg->pot, td->w_rel);

    cfg->app_e[0] = t->p[P_E0];
    for (k = 1u; k < 8u; k++) {
        uint32_t id = P_E0 + k;
        const param_desc_t *d = track_desc(t, id);
        int16_t nv = (int16_t)clamp((int32_t)cfg->base_e[k] + off_e[k - 1u], d->min, d->max);
        t->p[id] = nv;
        cfg->app_e[k] = nv;
    }
    for (k = 0u; k < 4u; k++) {
        uint32_t id = P_ATK + k;
        int16_t nv = (int16_t)clamp((int32_t)cfg->base_env[k] + off_env[k], 0, 127);
        t->p[id] = nv;
        cfg->app_env[k] = nv;
    }

#if defined(ENGI_HYPER8) && defined(H8_KERNEL_EXT)
    if ((t->eng_req % NENGINES) == ENGI_HYPER8) {
        int32_t kfb = 0;
        if (cfg->pot[1] > 0)
            kfb = ((int32_t)cfg->pot[1] * 2) + (cfg->tmpl != H8T_CUSTOM ? clamp((int32_t)td->base_e[2], 0, 24) : 0);
        else if (cfg->tmpl != H8T_CUSTOM && cfg->pot[1] == 0 && td->base_e[2] > 12)
            kfb = (int32_t)td->base_e[2];
        ul_h8_cfg[ti].kernel_fb = (uint8_t)clamp(kfb, 0, 127);
    }
#endif
}

static void ul_h8_tmpl_set(uint32_t ti, uint8_t tmpl, const int8_t *pots)
{
    ti %= NTRK;
    ul_h8_tmpl_trk_t *cfg = &ul_h8_tmpl_cfg[ti];
    uint32_t k;
    cfg->tmpl = (uint8_t)(tmpl % UL_H8_TMPL_N);
    if (pots) {
        for (k = 0u; k < UL_H8_TMPL_POTS; k++)
            cfg->pot[k] = (int8_t)clamp((int32_t)pots[k], -64, 63);
    }
    ul_h8_tmpl_apply(ti);
}

static void ul_h8_tmpl_reset(uint32_t ti)
{
    static const int8_t Z[UL_H8_TMPL_POTS] = {0, 0, 0, 0, 0};
    ul_h8_tmpl_set(ti, H8T_CUSTOM, Z);
#if defined(H8_KERNEL_EXT)
    ul_h8_cfg[ti % NTRK].kernel_fb = 0u;
#endif
}

/* ---------------------------------------------------------------------------
 * 3. Smart Musical Explorer (ul_mut_smart_apply, exposed via ED_CRV 110)
 * --------------------------------------------------------------------------- */
typedef struct {
    const char *name;
    uint8_t lo[4]; /* P_DIST, P_CHOR, P_DLY, P_REV */
    uint8_t hi[4];
} ul_smart_fx_style_t;

typedef struct {
    const char *name;
    int16_t lo[5]; /* P_ATK, P_DEC, P_SUS, P_REL, P_ED_FLT */
    int16_t hi[5];
} ul_smart_env_style_t;

static const ul_smart_fx_style_t UL_SMART_FX_STYLES[UL_SFX_N] = {
    /* 0: CLEAN/TAPE */ { "CLEAN/TAPE", { 6, 16, 10, 18}, {20, 34, 26, 36} },
    /* 1: LUSH HALL  */ { "LUSH HALL",  { 0, 46, 26, 62}, { 8, 76, 48, 92} },
    /* 2: DUB SPACE  */ { "DUB SPACE",  {12, 18, 66, 50}, {28, 36, 94, 78} },
    /* 3: GRITTY     */ { "GRITTY",     {42, 10, 12, 14}, {72, 28, 32, 34} },
    /* 4: SHIMMER    */ { "SHIMMER",    { 0, 54, 46, 78}, {10, 86, 74,106} },
};

static const ul_smart_env_style_t UL_SMART_ENV_STYLES[UL_SENV_N] = {
    /* 0: PLUCK */ { "PLUCK", { 0, 26,  0, 20,  8}, { 4, 48, 18, 42, 26} },
    /* 1: STAB  */ { "STAB",  { 0, 32, 22, 16, 16}, { 2, 54, 46, 34, 36} },
    /* 2: PAD   */ { "PAD",   {36, 72, 86, 64,  2}, {68,104,118, 96, 18} },
    /* 3: SWELL */ { "SWELL", {64, 80, 94, 76, 10}, {92,110,122,108, 32} },
    /* 4: ORGAN */ { "ORGAN", { 0, 16,114, 12, -4}, { 3, 32,127, 24,  8} },
};

static int32_t ul_smart_pick(int32_t cur, int32_t lo, int32_t hi, uint32_t amt_127)
{
    int32_t mid = (lo + hi) / 2;
    int32_t half = (hi - lo) / 2;
    int32_t jitter = half > 0 ? ((int32_t)(ul_wp_rng_next() % (uint32_t)(2 * half + 1)) - half) : 0;
    int32_t tgt = mid + (jitter * (int32_t)amt_127) / 127;
    int32_t blend = (amt_127 == 0u) ? mid : (cur + ((tgt - cur) * (int32_t)clamp((int32_t)amt_127 + 32, 32, 127)) / 127);
    return clamp(blend, lo, hi);
}

static void ul_mut_smart_apply(track_t *t, uint32_t kind, uint32_t style, uint32_t amt_127)
{
    uint32_t ti, k;
    if (!t)
        return;
    ti = (uint32_t)(t - trk) % NTRK;
    amt_127 = (uint32_t)clamp((int32_t)amt_127, 0, 127);

    if (kind == UL_SMART_FX || kind == UL_SMART_BOTH) {
        uint32_t fs = style % UL_SFX_N;
        const ul_smart_fx_style_t *st = &UL_SMART_FX_STYLES[fs];
        ul_mut_smart_fx_sel[ti] = (uint8_t)fs;
        for (k = 0u; k < 4u; k++) {
            uint32_t id = P_DIST + k;
            if (!ul_wp_param_kept(id))
                t->p[id] = (int16_t)ul_smart_pick(t->p[id], st->lo[k], st->hi[k], amt_127);
        }
    }
    if (kind == UL_SMART_ENV || kind == UL_SMART_BOTH) {
        uint32_t es = style % UL_SENV_N;
        const ul_smart_env_style_t *st = &UL_SMART_ENV_STYLES[es];
        static const uint8_t EIDS[5] = {P_ATK, P_DEC, P_SUS, P_REL, P_ED_FLT};
        ul_mut_smart_env_sel[ti] = (uint8_t)es;
        for (k = 0u; k < 5u; k++) {
            uint32_t id = EIDS[k];
            if (!ul_wp_param_kept(id))
                t->p[id] = (int16_t)ul_smart_pick(t->p[id], st->lo[k], st->hi[k], amt_127);
        }
    }
}

/* ---------------------------------------------------------------------------
 * 4. ED_CRV SysEx Handlers (opcodes 108, 109, 110)
 * --------------------------------------------------------------------------- */
static void ul_wp_push(uint8_t *out, uint32_t max_out, uint32_t *pos, uint32_t v)
{
    if (*pos < max_out)
        out[(*pos)++] = (uint8_t)(v & 0x7Fu);
}

static int ul_wp_sysex_exec(uint32_t op, const uint8_t *d, uint32_t len,
                            uint8_t *out, uint32_t max_out, uint32_t *out_len)
{
    uint32_t pos = 0u;
    if (op < 108u || op > 110u || !out || !out_len)
        return 0;

    ul_wp_ensure_defaults();
    if (len >= 1u && d[0] == op) {
        d++;
        len--;
    }

    if (op == 108u) {
        /* [108, act(0=get,1=set_xy,2=capture,3=set_orbit,4=seed_def,5=get_corner), trk, ...] */
        uint32_t act = len >= 1u ? d[0] : 0u;
        uint32_t ti  = (len >= 2u ? d[1] : song.sel) % NTRK;
        ul_wp_trk_t *w = &ul_wpt_cfg[ti];

        if (act == 1u && len >= 4u) {
            w->x = (uint8_t)clamp((int32_t)d[2], 0, 127);
            w->y = (uint8_t)clamp((int32_t)d[3], 0, 127);
            w->active = len >= 5u ? (d[4] ? 1u : 0u) : 1u;
            if (!w->orbit_on) {
                w->eff_x = w->x;
                w->eff_y = w->y;
            }
            if (w->active)
                ul_wp_apply_xy(ti, w->eff_x, w->eff_y);
        } else if (act == 2u && len >= 3u) {
            ul_wp_capture(ti, d[2] % UL_WP_CORNERS);
        } else if (act == 3u && len >= 3u) {
            w->orbit_on = d[2] ? 1u : 0u;
            if (len >= 4u) w->orbit_rate  = (uint8_t)clamp((int32_t)d[3], 0, 127);
            if (len >= 5u) w->orbit_amt   = (uint8_t)clamp((int32_t)d[4], 0, 100);
            if (len >= 6u) w->orbit_shape = (uint8_t)(d[5] % UL_WP_ORB_N);
            if (len >= 7u && d[6]) ul_wp_orbit_tick(ti);
            else if (!w->orbit_on) { w->eff_x = w->x; w->eff_y = w->y; }
        } else if (act == 4u) {
            ul_wp_seed_corners(ti);
        } else if (act == 5u) {
            uint32_t ci = (len >= 3u ? d[2] : w->sel_corner) % UL_WP_CORNERS;
            const ul_wp_corner_t *c = &w->corner[ci];
            uint32_t k;
            ul_wp_push(out, max_out, &pos, 108u);
            ul_wp_push(out, max_out, &pos, 5u);
            ul_wp_push(out, max_out, &pos, ti);
            ul_wp_push(out, max_out, &pos, ci);
            ul_wp_push(out, max_out, &pos, c->valid & 1u);
            for (k = 0u; k < 8u; k++) {
                int32_t v = c->e[k];
                if (k == 3u || k == 5u || k == 6u) v += 64; /* bipolar-capable H8 slots */
                ul_wp_push(out, max_out, &pos, (uint32_t)clamp(v, 0, 127));
            }
            ul_wp_push(out, max_out, &pos, (uint32_t)clamp(c->atk, 0, 127));
            ul_wp_push(out, max_out, &pos, (uint32_t)clamp(c->dec, 0, 127));
            ul_wp_push(out, max_out, &pos, (uint32_t)clamp(c->sus, 0, 127));
            ul_wp_push(out, max_out, &pos, (uint32_t)clamp(c->rel, 0, 127));
            ul_wp_push(out, max_out, &pos, (uint32_t)clamp(c->dist, 0, 127));
            ul_wp_push(out, max_out, &pos, (uint32_t)clamp(c->chor, 0, 127));
            ul_wp_push(out, max_out, &pos, (uint32_t)clamp(c->dly, 0, 127));
            ul_wp_push(out, max_out, &pos, (uint32_t)clamp(c->rev, 0, 127));
            ul_wp_push(out, max_out, &pos, c->f2_cut);
            ul_wp_push(out, max_out, &pos, c->f2_res);
            *out_len = pos;
            return 1;
        } else if (act == 10u) {
            /* sub = 10: get_favs -> [108, 10, ti] (all 8 summary) or [108, 10, ti, slot] (slot detail) */
            uint32_t k, vmask = 0u;
            for (k = 0u; k < UL_FAV_N; k++)
                if (ul_fav_slots[k].valid) vmask |= (1u << k);

            if (len >= 3u && d[2] < UL_FAV_N) {
                uint32_t sl = d[2] % UL_FAV_N;
                const ul_fav_slot_t *f = &ul_fav_slots[sl];
                const track_t *t = &trk[ti];
                ul_wp_push(out, max_out, &pos, 108u);
                ul_wp_push(out, max_out, &pos, 10u);
                ul_wp_push(out, max_out, &pos, ti);
                ul_wp_push(out, max_out, &pos, sl);
                ul_wp_push(out, max_out, &pos, f->valid & 1u);
                ul_wp_push(out, max_out, &pos, f->eng & 0x7Fu);
                for (k = 0u; k < 8u; k++) {
                    const param_desc_t *pd = param_desc_of(eng_idx(f->eng), P_E0 + k);
                    int32_t v = f->p[k];
                    if (pd && pd->min < 0) v += 64;
                    (void)t;
                    ul_wp_push(out, max_out, &pos, (uint32_t)clamp(v, 0, 127));
                }
                ul_wp_push(out, max_out, &pos, (uint32_t)clamp(f->atk, 0, 127));
                ul_wp_push(out, max_out, &pos, (uint32_t)clamp(f->dec, 0, 127));
                ul_wp_push(out, max_out, &pos, (uint32_t)clamp(f->sus, 0, 127));
                ul_wp_push(out, max_out, &pos, (uint32_t)clamp(f->rel, 0, 127));
                ul_wp_push(out, max_out, &pos, (uint32_t)clamp(f->ed_flt + 64, 0, 127));
                ul_wp_push(out, max_out, &pos, (uint32_t)clamp(f->ed_pit + 64, 0, 127));
                ul_wp_push(out, max_out, &pos, (uint32_t)clamp(f->ed_shp + 64, 0, 127));
                ul_wp_push(out, max_out, &pos, f->f2_cut & 0x7Fu);
                ul_wp_push(out, max_out, &pos, f->f2_res & 0x7Fu);
                ul_wp_push(out, max_out, &pos, f->wp_x & 0x7Fu);
                ul_wp_push(out, max_out, &pos, f->wp_y & 0x7Fu);
                for (k = 0u; k < 9u; k++) {
                    uint8_t ch = (uint8_t)f->label[k];
                    ul_wp_push(out, max_out, &pos, ch ? (ch & 0x7Fu) : 0u);
                }
            } else {
                ul_wp_push(out, max_out, &pos, 108u);
                ul_wp_push(out, max_out, &pos, 10u);
                ul_wp_push(out, max_out, &pos, ti);
                ul_wp_push(out, max_out, &pos, vmask & 0x0Fu);
                ul_wp_push(out, max_out, &pos, (vmask >> 4) & 0x0Fu);
                ul_wp_push(out, max_out, &pos, ul_fav_active[ti] & 0x0Fu);
                ul_wp_push(out, max_out, &pos, ul_wp_fav_mode & 1u);
                for (k = 0u; k < UL_FAV_N; k++)
                    ul_wp_push(out, max_out, &pos, ul_fav_slots[k].valid & 1u);
                for (k = 0u; k < UL_FAV_N; k++)
                    ul_wp_push(out, max_out, &pos, ul_fav_slots[k].eng & 0x7Fu);
            }
            *out_len = pos;
            return 1;
        } else if (act == 11u || act == 12u) {
            /* sub = 11: save_fav, sub = 12: recall_fav */
            uint32_t sl = (len >= 3u ? d[2] : ul_fav_sel) % UL_FAV_N;
            uint32_t k, vmask = 0u;
            int ok = 1;
            if (act == 11u) {
                char lbl[10];
                lbl[0] = 0;
                if (len >= 4u) {
                    uint32_t nch = len - 3u;
                    if (nch > 9u) nch = 9u;
                    for (k = 0u; k < nch; k++) {
                        uint8_t ch = d[3u + k];
                        if (ch < 0x20u || ch > 0x7Eu) break;
                        lbl[k] = (char)ch;
                    }
                    lbl[k] = 0;
                }
                ul_fav_save(ti, sl, lbl[0] ? lbl : 0);
            } else {
                ok = ul_fav_recall(ti, sl);
            }
            for (k = 0u; k < UL_FAV_N; k++)
                if (ul_fav_slots[k].valid) vmask |= (1u << k);
            ul_wp_push(out, max_out, &pos, 108u);
            ul_wp_push(out, max_out, &pos, act & 127u);
            ul_wp_push(out, max_out, &pos, ti);
            ul_wp_push(out, max_out, &pos, sl);
            ul_wp_push(out, max_out, &pos, ok ? 1u : 0u);
            ul_wp_push(out, max_out, &pos, eng_idx(trk[ti].eng_req) & 0x7Fu);
            ul_wp_push(out, max_out, &pos, vmask & 0x0Fu);
            ul_wp_push(out, max_out, &pos, (vmask >> 4) & 0x0Fu);
            ul_wp_push(out, max_out, &pos, ul_wp_fav_mode & 1u);
            ul_wp_push(out, max_out, &pos, ul_wpt_cfg[ti].x & 0x7Fu);
            ul_wp_push(out, max_out, &pos, ul_wpt_cfg[ti].y & 0x7Fu);
            ul_wp_push(out, max_out, &pos, (uint32_t)ul_wp_f2_cut_get(&ul_ext.duell[ti]) & 0x7Fu);
            ul_wp_push(out, max_out, &pos, ul_ext.duell[ti].f2_res & 0x7Fu);
            ul_wp_push(out, max_out, &pos, ul_fav_active[ti] & 0x0Fu);
            ul_wp_push(out, max_out, &pos, ul_fav_slots[sl].valid & 1u);
            *out_len = pos;
            return 1;
        }

        {
            uint32_t vmask = 0u, k;
            for (k = 0u; k < UL_WP_CORNERS; k++)
                if (w->corner[k].valid) vmask |= (1u << k);
            ul_wp_push(out, max_out, &pos, 108u);
            ul_wp_push(out, max_out, &pos, act & 127u);
            ul_wp_push(out, max_out, &pos, ti);
            ul_wp_push(out, max_out, &pos, w->active & 1u);
            ul_wp_push(out, max_out, &pos, w->x);
            ul_wp_push(out, max_out, &pos, w->y);
            ul_wp_push(out, max_out, &pos, w->eff_x);
            ul_wp_push(out, max_out, &pos, w->eff_y);
            ul_wp_push(out, max_out, &pos, w->orbit_on & 1u);
            ul_wp_push(out, max_out, &pos, w->orbit_rate);
            ul_wp_push(out, max_out, &pos, w->orbit_amt);
            ul_wp_push(out, max_out, &pos, w->orbit_shape % UL_WP_ORB_N);
            ul_wp_push(out, max_out, &pos, w->sel_corner % UL_WP_CORNERS);
            ul_wp_push(out, max_out, &pos, vmask);
            *out_len = pos;
            return 1;
        }
    }

    if (op == 109u) {
        /* [109, act(0=get,1=set_tmpl_pots,2=set_pot,3=reset), trk, ...] */
        uint32_t act = len >= 1u ? d[0] : 0u;
        uint32_t ti  = (len >= 2u ? d[1] : song.sel) % NTRK;
        ul_h8_tmpl_trk_t *cfg = &ul_h8_tmpl_cfg[ti];
        const track_t *t = &trk[ti];
        uint32_t k;

        if (act == 1u && len >= 3u) {
            int8_t pots[UL_H8_TMPL_POTS];
            for (k = 0u; k < UL_H8_TMPL_POTS; k++)
                pots[k] = (len >= 4u + k) ? (int8_t)clamp((int32_t)d[3u + k] - 64, -64, 63) : cfg->pot[k];
            ul_h8_tmpl_set(ti, (uint8_t)(d[2] % UL_H8_TMPL_N), pots);
        } else if (act == 2u && len >= 4u) {
            uint32_t pi = d[2] % UL_H8_TMPL_POTS;
            cfg->pot[pi] = (int8_t)clamp((int32_t)d[3] - 64, -64, 63);
            ul_h8_tmpl_apply(ti);
        } else if (act == 3u) {
            ul_h8_tmpl_reset(ti);
        }

        ul_wp_push(out, max_out, &pos, 109u);
        ul_wp_push(out, max_out, &pos, act & 127u);
        ul_wp_push(out, max_out, &pos, ti);
        ul_wp_push(out, max_out, &pos, cfg->tmpl % UL_H8_TMPL_N);
        for (k = 0u; k < UL_H8_TMPL_POTS; k++)
            ul_wp_push(out, max_out, &pos, (uint32_t)((int32_t)cfg->pot[k] + 64));
        ul_wp_push(out, max_out, &pos, (uint32_t)clamp(t->p[P_E1], 0, 127));
        ul_wp_push(out, max_out, &pos, (uint32_t)clamp(t->p[P_E2], 0, 127));
        ul_wp_push(out, max_out, &pos, (uint32_t)clamp(t->p[P_E3] + 64, 0, 127));
        ul_wp_push(out, max_out, &pos, (uint32_t)clamp(t->p[P_E4], 0, 127));
        ul_wp_push(out, max_out, &pos, (uint32_t)clamp(t->p[P_E5] + 64, 0, 127));
        ul_wp_push(out, max_out, &pos, (uint32_t)clamp(t->p[P_E6] + 64, 0, 127));
        ul_wp_push(out, max_out, &pos, (uint32_t)clamp(t->p[P_E7], 0, 127));
        *out_len = pos;
        return 1;
    }

    /* op == 110u: Smart Musical Explorer [110, act(0=get,1=fx,2=env,3=both), trk, style, (style2/amt), ...] */
    {
        uint32_t act = len >= 1u ? d[0] : 0u;
        uint32_t ti  = (len >= 2u ? d[1] : song.sel) % NTRK;
        track_t *t = &trk[ti];

        if (act == 1u && len >= 3u) {
            uint32_t amt = len >= 4u ? d[3] : 96u;
            ul_mut_smart_apply(t, UL_SMART_FX, d[2] % UL_SFX_N, amt);
        } else if (act == 2u && len >= 3u) {
            uint32_t amt = len >= 4u ? d[3] : 96u;
            ul_mut_smart_apply(t, UL_SMART_ENV, d[2] % UL_SENV_N, amt);
        } else if (act == 3u && len >= 4u) {
            uint32_t amt = len >= 5u ? d[4] : 96u;
            ul_mut_smart_apply(t, UL_SMART_FX, d[2] % UL_SFX_N, amt);
            ul_mut_smart_apply(t, UL_SMART_ENV, d[3] % UL_SENV_N, amt);
        }

        ul_wp_push(out, max_out, &pos, 110u);
        ul_wp_push(out, max_out, &pos, act & 127u);
        ul_wp_push(out, max_out, &pos, ti);
        ul_wp_push(out, max_out, &pos, ul_mut_smart_fx_sel[ti] % UL_SFX_N);
        ul_wp_push(out, max_out, &pos, ul_mut_smart_env_sel[ti] % UL_SENV_N);
        ul_wp_push(out, max_out, &pos, (uint32_t)clamp(t->p[P_DIST], 0, 127));
        ul_wp_push(out, max_out, &pos, (uint32_t)clamp(t->p[P_CHOR], 0, 127));
        ul_wp_push(out, max_out, &pos, (uint32_t)clamp(t->p[P_DLY],  0, 127));
        ul_wp_push(out, max_out, &pos, (uint32_t)clamp(t->p[P_REV],  0, 127));
        ul_wp_push(out, max_out, &pos, (uint32_t)clamp(t->p[P_ATK],  0, 127));
        ul_wp_push(out, max_out, &pos, (uint32_t)clamp(t->p[P_DEC],  0, 127));
        ul_wp_push(out, max_out, &pos, (uint32_t)clamp(t->p[P_SUS],  0, 127));
        ul_wp_push(out, max_out, &pos, (uint32_t)clamp(t->p[P_REL],  0, 127));
        ul_wp_push(out, max_out, &pos, (uint32_t)clamp(t->p[P_ED_FLT] + 64, 0, 127));
        *out_len = pos;
        return 1;
    }
}

static int ul_wp_sysex_emit(uint32_t op, const uint8_t *d, uint32_t len, void (*emit)(uint32_t))
{
    uint8_t buf[48];
    uint32_t n = 0u, i;
    if (!emit || !ul_wp_sysex_exec(op, d, len, buf, sizeof buf, &n))
        return 0;
    for (i = 0u; i < n; i++)
        emit(buf[i]);
    return 1;
}

#endif /* UL_WAYPOINTS_DSP_DONE */

/* ---------------------------------------------------------------------------
 * 5. UI Helpers (GR_WAYPNTS & GR_H8_TMPL — 240x240 and 480x360)
 * --------------------------------------------------------------------------- */
#if defined(T_SURF) && !defined(UL_WAYPOINTS_UI_DONE)
#define UL_WAYPOINTS_UI_DONE

#include "../lote12/eng_hyper8.c"

#ifndef UL_WAYPOINTS_PAGES_IN_PARAMS
enum ul_waypoints_graph_id {
    GR_WAYPNTS = GR_BRAIDS_PRO + 1,
    GR_H8_TMPL
};
#endif

static const char *const UL_WP_CRN_NAMES[UL_WP_CORNERS] = {"A", "B", "C", "D"};
static const char *const UL_WP_ORB_NAMES[UL_WP_ORB_N] = {"CIRC", "FIG8", "DIAM", "WNDR"};
static const char *const UL_H8_POT_NAMES[UL_H8_TMPL_POTS] = {"TIMBR", "BITE", "SPACE", "PUNCH", "MOTN"};

static void ul_wp_fmt_signed(char *out, int32_t v)
{
    if (v > 0) {
        char t[8];
        fmt_int(t, v);
        out[0] = '+';
        str_cpy(out + 1, t, 6);
    } else {
        fmt_int(out, v);
    }
}

static int ul_wp_ui_page(uint32_t g)
{
    return g == GR_WAYPNTS;
}

static int ul_h8_tmpl_ui_page(uint32_t g)
{
    return g == GR_H8_TMPL;
}

static int ul_h8_tmpl_ui_visible(uint32_t eng)
{
    return (eng % NENGINES) == ENGI_HYPER8;
}

static void ul_wp_eng_tag4(uint8_t eng, char out[5])
{
    const char *nm = (eng < NENGINES && ENGINES[eng] && ENGINES[eng]->name) ? ENGINES[eng]->name : "---";
    uint32_t i, o = 0u;
    for (i = 0u; nm[i] && o < 4u; i++) {
        if (nm[i] != ' ' && nm[i] != ':' && nm[i] != '-')
            out[o++] = nm[i];
    }
    out[o] = 0;
}

static int32_t ul_wpts_pane_w(void)
{
#ifdef UL_VIEW_H
    return (cv_w > 0u) ? (int32_t)cv_w : (ul_is_hd() ? (int32_t)ul_half_w() : 240);
#else
    return 240;
#endif
}

static int32_t ul_wpts_hd_font(void)
{
#ifdef UL_VIEW_H
    return ul_is_hd() ? 1 : 0;
#else
    return 0;
#endif
}

static void ul_fav_pad_rect(uint32_t pad, int32_t W, int32_t gh, int32_t *px, int32_t *py, int32_t *pw, int32_t *ph)
{
    uint32_t col = pad & 3u;
    uint32_t row = (pad >> 2) & 1u;
    int32_t hd = (W >= 340), hd_f = (ul_wpts_hd_font());
    int32_t m_pad = hd ? 12 : 10;
    int32_t inner_w = W - 2 * m_pad;
    int32_t step_x = (inner_w + 4) / 4;
    *px = m_pad + (int32_t)col * step_x;
    *pw = step_x - 4;
    if (gh >= 190) {
        int32_t py0 = hd ? 38 : (hd_f ? 30 : 26);
        int32_t foot = hd_f ? 28 : 22;
        int32_t ph_hd = (gh - py0 - foot - 10) / 2;
        *ph = hd ? clamp(ph_hd, 60, 160) : 60;
        *py = py0 + (int32_t)row * (*ph + (hd ? 10 : 6));
    } else {
        int32_t ph0 = clamp((gh - 32) / 2, 24, 54);
        *py = (hd ? 34 : 24) + (int32_t)row * (ph0 + 4);
        *ph = ph0;
    }
}

static void ul_wp_draw_mode_pills(int32_t W, uint8_t fav_mode)
{
    int32_t hd = (W >= 340), hd_f = (ul_wpts_hd_font());
    int32_t m_pad = hd ? 12 : 10;
    int32_t pw_xy = hd ? 48 : 34, pw_fv = hd ? 62 : 44;
    int32_t ph = hd_f ? 22 : 15;
    int32_t py = hd ? 5 : 3;
    int32_t px_fv = W - m_pad - pw_fv;
    int32_t px_xy = px_fv - 6 - pw_xy;
    int32_t ty = py + (ph - (hd_f ? 16 : 10)) / 2;
    uint16_t xy_bg  = !fav_mode ? T_ACCENT : T_RAISE;
    uint16_t xy_fg  = !fav_mode ? T_INK    : T_MID;
    uint16_t fv_bg  = fav_mode  ? T_ACCENT : T_RAISE;
    uint16_t fv_fg  = fav_mode  ? T_INK    : T_MID;
    cv_rrect(px_xy, py, pw_xy, ph, 3, xy_bg, T_SURF);
    cv_text_in(px_xy, ty, pw_xy, &AF_S, "XY", xy_fg, xy_bg);
    cv_rrect(px_fv, py, pw_fv, ph, 3, fv_bg, T_SURF);
    cv_text_in(px_fv, ty, pw_fv, &AF_S, "FAVS", fv_fg, fv_bg);
}

static int ul_wp_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    const ul_wp_trk_t *w;
    if (g != GR_WAYPNTS)
        return 0;
    ul_wp_ensure_defaults();
    w = &ul_wpt_cfg[ti];
    *lb = "";
    *unit = "";
    *ratio = -1;
    val[0] = 0;
    c &= 3u;

    if (ul_wp_fav_mode) {
        uint32_t sl = ul_fav_sel % UL_FAV_N;
        const ul_fav_slot_t *f = &ul_fav_slots[sl];
        if (c == 0u) {
            *lb = "MODE";
            str_cpy(val, "FAVS", 7);
            *ratio = 1000;
            return 1;
        }
        if (c == 1u) {
            char num[4];
            *lb = "FAV PAD";
            fmt_int(num, (int32_t)sl + 1);
            val[0] = num[0];
            val[1] = ':';
            str_cpy(val + 2, f->label[0] ? f->label : "EMPTY", 5);
            *ratio = (int32_t)sl * 1000 / (UL_FAV_N - 1u);
            return f->valid ? 1 : 0;
        }
        if (c == 2u) {
            int is_act = (ul_fav_active[ti] == sl + 1u);
            *lb = "RECALL";
            str_cpy(val, f->valid ? (is_act ? "LIVE" : "LOAD") : "EMPTY", 7);
            *ratio = is_act ? 1000 : (f->valid ? 500 : 0);
            return is_act;
        }
        *lb = "SAVE";
        str_cpy(val, ul_fav_save_arm ? "ARMED" : "STORE", 7);
        *ratio = ul_fav_save_arm ? 1000 : 0;
        return ul_fav_save_arm ? 1 : 0;
    }

    if (ul_wp_ui_sub[ti] == 0u) {
        if (c == 0u) {
            *lb = "VEC X";
            fmt_int(val, (int32_t)w->x * 100 / 127);
            *unit = "%";
            *ratio = (int32_t)w->x * 1000 / 127;
            return w->active ? 1 : 0;
        }
        if (c == 1u) {
            *lb = "VEC Y";
            fmt_int(val, (int32_t)w->y * 100 / 127);
            *unit = "%";
            *ratio = (int32_t)w->y * 1000 / 127;
            return w->active ? 1 : 0;
        }
        if (c == 2u) {
            *lb = "ORBIT";
            if (!w->orbit_on) {
                str_cpy(val, "OFF", 7);
                *ratio = 0;
                return 0;
            }
            fmt_int(val, w->orbit_rate);
            *ratio = (int32_t)w->orbit_rate * 1000 / 127;
            return 1;
        }
        *lb = "CORNR";
        str_cpy(val, UL_WP_CRN_NAMES[w->sel_corner % UL_WP_CORNERS], 7);
        *ratio = (int32_t)(w->sel_corner % UL_WP_CORNERS) * 333;
        return w->corner[w->sel_corner % UL_WP_CORNERS].valid ? 1 : 0;
    } else {
        if (c == 0u) {
            *lb = "ORB AMT";
            fmt_int(val, w->orbit_amt);
            *unit = "%";
            *ratio = (int32_t)w->orbit_amt * 10;
            return w->orbit_on && w->orbit_amt > 0u;
        }
        if (c == 1u) {
            *lb = "SHAPE";
            str_cpy(val, UL_WP_ORB_NAMES[w->orbit_shape % UL_WP_ORB_N], 7);
            *ratio = (int32_t)(w->orbit_shape % UL_WP_ORB_N) * 1000 / (UL_WP_ORB_N - 1u);
            return w->orbit_on ? 1 : 0;
        }
        if (c == 2u) {
            *lb = "MORPH";
            str_cpy(val, w->active ? "ON" : "OFF", 7);
            *ratio = w->active ? 1000 : 0;
            return w->active ? 1 : 0;
        }
        *lb = "SEED";
        str_cpy(val, "DEF", 7);
        *ratio = 0;
        return 1;
    }
}

static void ul_wp_ui_knob(uint32_t g, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    ul_wp_trk_t *w;
    int32_t dir = s > 0 ? 1 : -1;
    if (g != GR_WAYPNTS || !s)
        return;
    ul_wp_ensure_defaults();
    w = &ul_wpt_cfg[ti];
    c &= 3u;

    if (ul_wp_fav_mode) {
        if (c == 0u) {
            ul_wp_set_mode(s > 0 ? 1u : 0u);
        } else if (c == 1u) {
            ul_fav_sel = (uint8_t)((ul_fav_sel + UL_FAV_N + dir) % UL_FAV_N);
        } else if (c == 2u) {
            if (ul_fav_recall(ti, ul_fav_sel))
                ui_message("FAV RECALLED");
            else
                ui_message("EMPTY PAD");
        } else {
            if (s > 0) {
                ul_fav_save(ti, ul_fav_sel, 0);
                ul_fav_save_arm = 0u;
                ui_message("FAV SAVED");
            } else {
                ul_fav_save_arm ^= 1u;
            }
        }
        ui.force = 1;
        return;
    }

    if (ul_wp_ui_sub[ti] == 0u) {
        if (c == 0u) {
            w->x = (uint8_t)clamp((int32_t)w->x + s * 3, 0, 127);
            w->active = 1u;
            ul_wp_apply(ti);
        } else if (c == 1u) {
            w->y = (uint8_t)clamp((int32_t)w->y + s * 3, 0, 127);
            w->active = 1u;
            ul_wp_apply(ti);
        } else if (c == 2u) {
            if (!w->orbit_on && s > 0) {
                w->orbit_on = 1u;
                w->active = 1u;
                if (!w->orbit_amt) w->orbit_amt = 45u;
            } else if (w->orbit_on && w->orbit_rate <= 2u && s < 0) {
                w->orbit_on = 0u;
                w->eff_x = w->x;
                w->eff_y = w->y;
                ul_wp_apply(ti);
            } else {
                w->orbit_rate = (uint8_t)clamp((int32_t)w->orbit_rate + s * 3, 0, 127);
            }
        } else {
            w->sel_corner = (uint8_t)((w->sel_corner + UL_WP_CORNERS + dir) % UL_WP_CORNERS);
        }
    } else {
        if (c == 0u) {
            w->orbit_amt = (uint8_t)clamp((int32_t)w->orbit_amt + s * 4, 0, 100);
        } else if (c == 1u) {
            w->orbit_shape = (uint8_t)((w->orbit_shape + UL_WP_ORB_N + dir) % UL_WP_ORB_N);
        } else if (c == 2u) {
            w->active = (uint8_t)(s > 0 ? 1u : 0u);
            if (w->active) ul_wp_apply(ti);
        } else {
            ul_wp_seed_corners(ti);
            ui_message("WAYPNTS SEEDED");
        }
    }
    ui.force = 1;
}

static int ul_wp_ui_key(uint32_t g, uint32_t key)
{
    uint32_t ti = song.sel % NTRK;
    if (g != GR_WAYPNTS)
        return 0;
    ul_wp_ensure_defaults();
    if (key == 0xFFu) {
        ul_wp_set_mode(!ul_wp_fav_mode);
        ui.force = 1;
        return 1;
    }
    if (ul_wp_fav_mode && key < UL_FAV_N) {
        if (ul_fav_save_arm) {
            ul_fav_save(ti, key, 0);
            ul_fav_save_arm = 0u;
            ui_message("FAV SAVED");
        } else if (ul_fav_recall(ti, key)) {
            ui_message("FAV RECALLED");
        } else {
            ul_fav_sel = (uint8_t)key;
            ui_message("EMPTY PAD");
        }
        ui.force = 1;
        return 1;
    }
    return 0;
}

static uint32_t ul_fav_down_ms;
static uint8_t ul_fav_hold_done;

static void ul_wp_ui_graph(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    const ul_wp_trk_t *w;
    uint16_t tc = T_TRK(ti);
    int32_t W = ul_wpts_pane_w();
    int32_t h = (int32_t)graph_h();
    int32_t hd = (W >= 340), hd_f = (ul_wpts_hd_font());
    int32_t pad = hd ? 12 : 8;
    int32_t inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 20);
    int32_t wx, wy, ix, iy, wA, wB, wC, wD;
    char b[32], num[8];
    (void)g;
    (void)c;

    ul_wp_ensure_defaults();
    w = &ul_wpt_cfg[ti];
    cv_oy = 0;

    if (ul_wp_fav_mode) {
        int32_t pill_h = hd_f ? 22 : 15;
        int32_t pw_sav = hd ? 96 : 74, pw_xy = hd ? 92 : 68;
        int32_t px_sav = W - (hd ? 12 : 8) - pw_sav;
        int32_t px_xy  = px_sav - 6 - pw_xy;
        int32_t pty    = (hd ? 5 : 3) + (pill_h - (hd_f ? 16 : 10)) / 2;
        if (ul_fav_down_pad_p1 > 0u && ul_fav_down_pad_p1 <= UL_FAV_N && !ul_fav_hold_done &&
            (uint32_t)(fm1_ms - ul_fav_down_ms) >= 500u) {
            ul_fav_save(ti, (uint32_t)(ul_fav_down_pad_p1 - 1u), 0);
            ul_fav_save_arm = 0u;
            ul_fav_hold_done = 1u;
            ul_fav_down_pad_p1 = 0u;
            ui_message("FAV SAVED");
            ui.force = 1;
        }
#ifdef UL_VIEW_H
        cv_text_on(pad, hd ? 6 : 4, hd ? &AF_M : &AF_S, "FAVS 1-8", T_THEME, T_SURF);
#else
        cv_text_on(pad, 4, &AF_S, "FAVS 1-8", T_THEME, T_SURF);
#endif
        cv_rrect(px_xy, hd ? 5 : 3, pw_xy, pill_h, 3, T_RAISE, T_SURF);
        cv_text_in(px_xy, pty, pw_xy, &AF_S, "XY MORPH", T_TEXT, T_RAISE);
        cv_rrect(px_sav, hd ? 5 : 3, pw_sav, pill_h, 3, ul_fav_save_arm ? T_ACCENT : T_THEME, T_SURF);
        cv_text_in(px_sav, pty, pw_sav, &AF_S, ul_fav_save_arm ? "ARM:TAP" : "SAVE FAV",
                   T_INK, ul_fav_save_arm ? T_ACCENT : T_THEME);
        if (hd) cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

        for (i = 0u; i < UL_FAV_N; i++) {
            const ul_fav_slot_t *f = &ul_fav_slots[i];
            int32_t px, py, pw, ph;
            int pop = f->valid != 0u;
            int is_act = (ul_fav_active[ti] == i + 1u);
            int is_sel = ((ul_fav_sel % UL_FAV_N) == i);
            uint16_t bg = is_act ? T_RAISE : T_BG;
            uint16_t glow = ul_fav_save_arm ? T_THEME : (is_act ? T_ACCENT : (pop ? tc : T_DIM));
            uint16_t frm = (is_act || is_sel) ? T_ACCENT : (pop ? tc : T_DIM);
            char eng4[5];
            ul_fav_pad_rect(i, W, h, &px, &py, &pw, &ph);

            cv_rrect(px, py, pw, ph, 4, bg, T_SURF);
            cv_rrect(px + 2, py + 2, pw - 4, 4, 1, glow, bg);
            cv_frame(px, py, pw, ph, frm);

            fmt_int(num, (int32_t)i + 1);
            b[0] = num[0];
            b[1] = ' ';
            if (pop) {
                ul_wp_eng_tag4(f->eng, eng4);
                str_cpy(b + 2, eng4, sizeof b - 2);
            } else {
                str_cpy(b + 2, "---", sizeof b - 2);
            }
            cv_text_in(px + 2, py + (hd_f ? 11 : 9), pw - 4, &AF_S, b, pop ? (is_act ? T_ACCENT : T_TEXT) : T_DIM, bg);

            if (ph >= (hd_f ? 56 : 42)) {
                cv_text_in(px + 2, py + (hd_f ? 34 : 24), pw - 4, &AF_S,
                           f->label[0] ? f->label : UL_FAV_DEF_TAGS[i],
                           pop ? T_TEXT : T_DIM, bg);
            }
            if (ph >= (hd_f ? 84 : 56)) {
                cv_text_in(px + 2, py + ph - (hd_f ? 26 : 19), pw - 4, &AF_S,
                           pop ? (is_act ? "LIVE" : "READY") : "EMPTY",
                           is_act ? T_ACCENT : (pop ? T_THEME : T_DIM), bg);
            }
        }
        if (h >= 190) {
            cv_text_on(pad, h - (hd_f ? 22 : 18), &AF_S,
                       ul_fav_save_arm ? "SAVE ARMED: TAP PAD 1-8" : "TAP PAD RECALL / HOLD SAVE",
                       ul_fav_save_arm ? T_ACCENT : T_DIM, T_SURF);
        }
        return;
    }

    wx = w->eff_x;
    wy = w->eff_y;
    ix = 127 - wx;
    iy = 127 - wy;
    wA = (ix * iy * 100 + 8064) / 16129;
    wB = (wx * iy * 100 + 8064) / 16129;
    wC = (ix * wy * 100 + 8064) / 16129;
    wD = clamp(100 - wA - wB - wC, 0, 100);

    {
        int32_t pill_h = hd_f ? 22 : 15;
        int32_t pw_orb = hd ? 84 : 66, pw_fav = hd ? 56 : 38;
        int32_t px_orb = W - (hd ? 12 : 8) - pw_orb;
        int32_t px_fav = px_orb - 6 - pw_fav;
        int32_t pty    = (hd ? 5 : 3) + (pill_h - (hd_f ? 16 : 10)) / 2;
#ifdef UL_VIEW_H
        cv_text_on(pad, hd ? 6 : 4, hd ? &AF_M : &AF_S, hd ? "WAYPOINTS" : "VECTOR WAYPOINTS", T_THEME, T_SURF);
#else
        cv_text_on(pad, 4, &AF_S, "VECTOR WAYPOINTS", T_THEME, T_SURF);
#endif
        cv_rrect(px_fav, hd ? 5 : 3, pw_fav, pill_h, 3, T_RAISE, T_SURF);
        cv_text_in(px_fav, pty, pw_fav, &AF_S, "FAVS", T_TEXT, T_RAISE);
        cv_rrect(px_orb, hd ? 5 : 3, pw_orb, pill_h, 3, w->orbit_on ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(px_orb, pty, pw_orb, &AF_S, w->orbit_on ? "ORB ON" : "STATIC",
                   w->orbit_on ? T_INK : T_MID, w->orbit_on ? T_ACCENT : T_RAISE);
        if (hd) cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);
    }

    if (h >= 190) {
        int32_t bdg_w = hd ? 22 : 14, bdg_h = hd_f ? 22 : 16;
        int32_t px0 = pad + bdg_w + 4;
        int32_t pw = W - 2 * px0;
        int32_t py0 = hdr_div + 5;
        int32_t bot_res = hd_f ? 70 : 48;
        int32_t ph = h - py0 - bot_res;
        int32_t cx = px0 + 4 + (wx * (pw - 8)) / 127;
        int32_t cy = py0 + 4 + (wy * (ph - 8)) / 127;
        int32_t mx = px0 + pw / 2, my = py0 + ph / 2;

        cv_rrect(px0, py0, pw, ph, 4, T_BG, T_SURF);
        cv_frame(px0, py0, pw, ph, T_DIM);
        /* Diamond + crosshairs */
        cv_line(mx, py0 + 2, px0 + pw - 2, my, T_RAISE);
        cv_line(px0 + pw - 2, my, mx, py0 + ph - 2, T_RAISE);
        cv_line(mx, py0 + ph - 2, px0 + 2, my, T_RAISE);
        cv_line(px0 + 2, my, mx, py0 + 2, T_RAISE);
        cv_line(mx, py0, mx, py0 + ph, T_RAISE);
        cv_line(px0, my, px0 + pw, my, T_RAISE);

        /* Bilinear tension lines from cursor to A, B, C, D */
        cv_line(cx, cy, px0 + 4,      py0 + 4,      T_DIM);
        cv_line(cx, cy, px0 + pw - 4, py0 + 4,      T_DIM);
        cv_line(cx, cy, px0 + 4,      py0 + ph - 4, T_DIM);
        cv_line(cx, cy, px0 + pw - 4, py0 + ph - 4, T_DIM);

        /* Orbit trail */
        if (w->orbit_on) {
            for (i = 0u; i < UL_WP_TRAIL_N; i++) {
                uint32_t idx = (w->trail_head + 1u + i) % UL_WP_TRAIL_N;
                int32_t tx = px0 + 4 + ((int32_t)w->trail_x[idx] * (pw - 8)) / 127;
                int32_t ty = py0 + 4 + ((int32_t)w->trail_y[idx] * (ph - 8)) / 127;
                cv_rrect(tx - 1, ty - 1, 3, 3, 1, (i > 4u) ? tc : T_DIM, T_BG);
            }
        }

        /* Corner badges A(0,0), B(127,0), C(0,127), D(127,127) */
        {
            const int32_t bx[4] = {px0 - bdg_w - 2, px0 + pw + 2, px0 - bdg_w - 2, px0 + pw + 2};
            const int32_t by[4] = {py0,             py0,          py0 + ph - bdg_h, py0 + ph - bdg_h};
            for (i = 0u; i < UL_WP_CORNERS; i++) {
                int sel = (i == (w->sel_corner % UL_WP_CORNERS));
                uint16_t bg = sel ? T_ACCENT : (w->corner[i].valid ? T_RAISE : T_BG);
                uint16_t fg = sel ? T_INK : T_TEXT;
                cv_rrect(bx[i], by[i], bdg_w, bdg_h, 3, bg, T_SURF);
                cv_text_in(bx[i], by[i] + (bdg_h - (hd_f ? 16 : 10)) / 2, bdg_w, &AF_S, UL_WP_CRN_NAMES[i], fg, bg);
            }
        }

        /* Live cursor */
        cv_line(cx, py0 + 1, cx, py0 + ph - 1, tc);
        cv_line(px0 + 1, cy, px0 + pw - 1, cy, tc);
        cv_rrect(cx - 5, cy - 5, 10, 10, 5, T_ACCENT, T_BG);
        cv_rrect(cx - 2, cy - 2, 4, 4, 2, T_INK, T_ACCENT);

        /* Bottom bar: 4 corner weight readouts + CAPTURE pill */
        {
            const int32_t wt[4] = {wA, wB, wC, wD};
            int32_t ry = py0 + ph + 8;
            int32_t cap_w = hd ? 76 : 50, cap_h = hd_f ? 28 : 22;
            int32_t wt_area = inner_w - cap_w - 10;
            int32_t wstep = wt_area / 4;
            int32_t wb_w = wstep - 8;
            for (i = 0u; i < 4u; i++) {
                int32_t rx = pad + (int32_t)i * wstep;
                int32_t bw = clamp((wt[i] * wb_w) / 100, 2, wb_w);
                str_cpy(b, UL_WP_CRN_NAMES[i], sizeof b);
                fmt_int(num, wt[i]);
                str_cpy(b + 1, num, sizeof b - 1);
                cv_text_on(rx, ry, &AF_S, b, (i == w->sel_corner) ? T_ACCENT : T_MID, T_SURF);
                cv_rrect(rx, ry + (hd_f ? 20 : 14), wb_w, 5, 2, T_BG, T_SURF);
                cv_rrect(rx, ry + (hd_f ? 20 : 14), bw, 5, 2, (i == w->sel_corner) ? T_ACCENT : tc, T_BG);
            }
            cv_rrect(W - pad - cap_w, ry, cap_w, cap_h, 4, T_THEME, T_SURF);
            str_cpy(b, "CAP ", sizeof b);
            str_cpy(b + 4, UL_WP_CRN_NAMES[w->sel_corner % UL_WP_CORNERS], sizeof b - 4);
            cv_text_in(W - pad - cap_w, ry + (cap_h - (hd_f ? 16 : 10)) / 2, cap_w, &AF_S, b, T_INK, T_THEME);

            cv_text_on(pad, h - (hd_f ? 20 : 14), &AF_S, "DRAG PAD / [CAP] SNAP SOUND", T_DIM, T_SURF);
        }
    } else {
        int32_t px0 = pad + 4, py0 = hdr_div + 3, pw = (inner_w * 56) / 100, ph = h - py0 - 6;
        int32_t cx = px0 + 3 + (wx * (pw - 6)) / 127;
        int32_t cy = py0 + 3 + (wy * (ph - 6)) / 127;
        int32_t rx_w = px0 + pw + 8;
        int32_t rw_w = pad + inner_w - rx_w;
        const int32_t wt[4] = {wA, wB, wC, wD};
        cv_rrect(px0, py0, pw, ph, 3, T_BG, T_SURF);
        cv_frame(px0, py0, pw, ph, T_DIM);
        cv_line(px0 + pw / 2, py0, px0 + pw / 2, py0 + ph, T_RAISE);
        cv_line(px0, py0 + ph / 2, px0 + pw, py0 + ph / 2, T_RAISE);
        cv_line(cx, py0 + 1, cx, py0 + ph - 1, tc);
        cv_line(px0 + 1, cy, px0 + pw - 1, cy, tc);
        cv_rrect(cx - 4, cy - 4, 8, 8, 4, T_ACCENT, T_BG);

        for (i = 0u; i < 4u; i++) {
            int32_t ry = py0 + 2 + (int32_t)i * ((ph - 4) / 4);
            int32_t bw = clamp((wt[i] * rw_w) / 100, 2, rw_w);
            str_cpy(b, UL_WP_CRN_NAMES[i], sizeof b);
            str_cpy(b + 1, ":", sizeof b - 1);
            fmt_int(num, wt[i]);
            str_cpy(b + 2, num, sizeof b - 2);
            cv_text_on(rx_w, ry, &AF_S, b, (i == w->sel_corner) ? T_ACCENT : T_TEXT, T_SURF);
            cv_rrect(rx_w, ry + (hd_f ? 18 : 13), rw_w, 5, 2, T_BG, T_SURF);
            cv_rrect(rx_w, ry + (hd_f ? 18 : 13), bw, 5, 2, (i == w->sel_corner) ? T_ACCENT : tc, T_BG);
        }
    }
}

static void ul_wp_ui_graph_right(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    const ul_wp_trk_t *w;
    uint16_t tc = T_TRK(ti);
    int32_t W = ul_wpts_pane_w();
    int32_t h = (int32_t)graph_h();
    int32_t hd = (W >= 340), hd_f = (ul_wpts_hd_font());
    int32_t pad = hd ? 12 : 10;
    int32_t inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 20);
    char b[32], num[8];
    (void)g;
    (void)c;

    ul_wp_ensure_defaults();
    w = &ul_wpt_cfg[ti];
    cv_oy = 0;

    if (ul_wp_fav_mode) {
        uint32_t sl = ul_fav_sel % UL_FAV_N;
        const ul_fav_slot_t *f = &ul_fav_slots[sl];
        int pop = f->valid != 0u;
        const char *ename = (f->eng < NENGINES && ENGINES[f->eng]) ? ENGINES[f->eng]->name : "EMPTY";
        int32_t card_y = hdr_div + 6, card_h = hd_f ? 48 : 34;
#ifdef UL_VIEW_H
        cv_text_on(pad, hd ? 6 : 4, hd ? &AF_M : &AF_S, "FAV SNAPSHOT", T_THEME, T_SURF);
#else
        cv_text_on(pad, 4, &AF_S, "FAV SNAPSHOT", T_THEME, T_SURF);
#endif
        ul_wp_draw_mode_pills(W, 1u);
        cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

        cv_rrect(pad, card_y, inner_w, card_h, 4, T_BG, T_SURF);
        cv_frame(pad, card_y, inner_w, card_h, pop ? T_ACCENT : T_DIM);
        b[0] = 'P';
        fmt_int(num, (int32_t)sl + 1);
        b[1] = num[0];
        b[2] = ' ';
        str_cpy(b + 3, f->label[0] ? f->label : UL_FAV_DEF_TAGS[sl], sizeof b - 3);
        cv_text_on(pad + 6, card_y + 5, &AF_S, b, pop ? T_ACCENT : T_DIM, T_BG);
        cv_text_r(pad + inner_w - 6, card_y + 5, &AF_S, pop ? ename : "EMPTY", pop ? T_TEXT : T_DIM, T_BG);
        if (pop) {
            str_cpy(b, "FLT:", sizeof b);
            ul_wp_fmt_signed(num, f->ed_flt);
            str_cpy(b + 4, num, sizeof b - 4);
            str_cpy(b + str_len(b), " F2:", sizeof b - str_len(b));
            fmt_int(num, f->f2_cut);
            str_cpy(b + str_len(b), num, sizeof b - str_len(b));
            str_cpy(b + str_len(b), " XY:", sizeof b - str_len(b));
            fmt_int(num, f->wp_x);
            str_cpy(b + str_len(b), num, sizeof b - str_len(b));
            cv_text_on(pad + 6, card_y + (hd_f ? 25 : 19), &AF_S, b, T_MID, T_BG);
        }

        if (pop) {
            static const char *const FL[4] = {"E1", "E2", "ATK", "REL"};
            int32_t vals[4] = {f->p[1], f->p[2], f->atk, f->rel};
            int32_t row_h = hd_f ? 28 : 18, row_step = hd_f ? 36 : 22;
            int32_t bar_x = pad + (hd_f ? 58 : 42);
            int32_t bar_w = inner_w - (hd_f ? 114 : 96);
            int32_t y0 = card_y + card_h + 8;
            for (i = 0u; i < 4u; i++) {
                int32_t ry = y0 + (int32_t)i * row_step;
                int32_t bw = clamp(vals[i] * bar_w / 127, 2, bar_w);
                int32_t ty = ry + (row_h - (hd_f ? 16 : 10)) / 2;
                if (ry + row_h > h - (hd_f ? 38 : 34)) break;
                cv_rrect(pad, ry, inner_w, row_h, 3, T_BG, T_SURF);
                cv_text_on(pad + 6, ty, &AF_S, FL[i], T_MID, T_BG);
                cv_rrect(bar_x, ry + (row_h - 6) / 2, bar_w, 6, 2, T_RAISE, T_BG);
                cv_rrect(bar_x, ry + (row_h - 6) / 2, bw, 6, 2, tc, T_RAISE);
                fmt_int(num, vals[i]);
                cv_text_r(pad + inner_w - 6, ty, &AF_S, num, T_TEXT, T_BG);
            }
        }
        if (h >= 190) {
            int32_t bh = hd_f ? 28 : 22, by = h - bh - 6;
            int32_t hw = (inner_w - 10) / 2;
            cv_rrect(pad, by, hw, bh, 4, T_THEME, T_SURF);
            cv_text_in(pad, by + (bh - (hd_f ? 16 : 10)) / 2, hw, &AF_S, "SAVE PAD", T_INK, T_THEME);
            cv_rrect(pad + hw + 10, by, inner_w - hw - 10, bh, 4, pop ? T_ACCENT : T_RAISE, T_SURF);
            cv_text_in(pad + hw + 10, by + (bh - (hd_f ? 16 : 10)) / 2, inner_w - hw - 10, &AF_S,
                       "RECALL", pop ? T_INK : T_DIM, pop ? T_ACCENT : T_RAISE);
        }
        return;
    }

#ifdef UL_VIEW_H
    cv_text_on(pad, hd ? 6 : 4, hd ? &AF_M : &AF_S, "CORNER SNAPSHOTS", T_THEME, T_SURF);
#else
    cv_text_on(pad, 4, &AF_S, "CORNER SNAPSHOTS", T_THEME, T_SURF);
#endif
    ul_wp_draw_mode_pills(W, 0u);
    cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

    {
        int32_t rstep = hd ? 78 : 38;
        int32_t rh = hd ? 70 : 34;
        int32_t y0 = hdr_div + 6;
        int32_t bstep = (inner_w - 12) / 4;
        int32_t bw_max = bstep - 6;
        for (i = 0u; i < UL_WP_CORNERS; i++) {
            const ul_wp_corner_t *cr = &w->corner[i];
            int32_t ry = y0 + (int32_t)i * rstep;
            int sel = (i == (w->sel_corner % UL_WP_CORNERS));
            if (ry + rh > h - (hd_f ? 28 : 22)) break;
            cv_rrect(pad, ry, inner_w, rh, 4, T_BG, T_SURF);
            if (sel) cv_frame(pad, ry, inner_w, rh, T_ACCENT);
            str_cpy(b, "CORNER ", sizeof b);
            str_cpy(b + 7, UL_WP_CRN_NAMES[i], sizeof b - 7);
            cv_text_on(pad + 6, ry + (hd ? 6 : 4), &AF_S, b, sel ? T_ACCENT : T_TEXT, T_BG);

            str_cpy(b, "FLT:", sizeof b);
            ul_wp_fmt_signed(num, cr->ed_flt);
            str_cpy(b + 4, num, sizeof b - 4);
            str_cpy(b + str_len(b), " REV:", sizeof b - str_len(b));
            fmt_int(num, cr->rev);
            str_cpy(b + str_len(b), num, sizeof b - str_len(b));
            cv_text_r(pad + inner_w - 6, ry + (hd ? 6 : 4), &AF_S, b, T_MID, T_BG);

            /* Mini E1/E2/ATK/REL bars */
            {
                int32_t vals[4] = {cr->e[1], cr->e[2], cr->atk, cr->rel};
                int32_t by_bar = ry + rh - (hd ? 16 : 12);
                uint32_t j;
                for (j = 0u; j < 4u; j++) {
                    int32_t bx = pad + 6 + (int32_t)j * bstep;
                    int32_t bw = clamp(vals[j] * bw_max / 127, 2, bw_max);
                    cv_rrect(bx, by_bar, bw_max, 6, 2, T_RAISE, T_BG);
                    cv_rrect(bx, by_bar, bw, 6, 2, sel ? T_ACCENT : tc, T_RAISE);
                }
            }
        }
    }

    if (h >= 200) {
        str_cpy(b, "ORBIT RATE:", sizeof b);
        fmt_int(num, w->orbit_rate);
        str_cpy(b + str_len(b), num, sizeof b - str_len(b));
        str_cpy(b + str_len(b), " AMT:", sizeof b - str_len(b));
        fmt_int(num, w->orbit_amt);
        str_cpy(b + str_len(b), num, sizeof b - str_len(b));
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(pad + 2, h - (hd_f ? 22 : 18), &AF_S, b, w->orbit_on ? T_TEXT : T_DIM, T_SURF);
    }
}

/* ---------------------------------------------------------------------------
 * 6. HYPER8 Macro Template UI (GR_H8_TMPL)
 * --------------------------------------------------------------------------- */
static int ul_h8_tmpl_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    const ul_h8_tmpl_trk_t *cfg = &ul_h8_tmpl_cfg[ti];
    uint32_t bank = ul_h8_tmpl_ui_bank[ti] & 3u;
    if (g != GR_H8_TMPL)
        return 0;
    if (bank >= 2u)
        return h8_ui_card(ti, bank, c, lb, val, unit, ratio);
    *lb = "";
    *unit = "";
    *ratio = -1;
    val[0] = 0;
    c &= 3u;

    if (c == 0u) {
        *lb = "TMPL";
        str_cpy(val, UL_H8_TMPLS[cfg->tmpl % UL_H8_TMPL_N].abbr, 7);
        *ratio = (int32_t)(cfg->tmpl % UL_H8_TMPL_N) * 1000 / (UL_H8_TMPL_N - 1u);
        return cfg->tmpl != 0u;
    }
    if (bank == 0u) {
        uint32_t pi = c - 1u; /* 0..2: TIMBR, BITE, SPACE */
        int32_t v = cfg->pot[pi];
        *lb = UL_H8_POT_NAMES[pi];
        ul_wp_fmt_signed(val, v * 100 / 63);
        *unit = "%";
        *ratio = (v + 64) * 1000 / 127;
        return v != 0;
    } else {
        if (c < 3u) {
            uint32_t pi = 2u + c; /* 3..4: PUNCH, MOTN */
            int32_t v = cfg->pot[pi];
            *lb = UL_H8_POT_NAMES[pi];
            ul_wp_fmt_signed(val, v * 100 / 63);
            *unit = "%";
            *ratio = (v + 64) * 1000 / 127;
            return v != 0;
        }
        *lb = "RESET";
        str_cpy(val, "ZERO", 7);
        *ratio = 0;
        return 0;
    }
}

static void ul_h8_tmpl_ui_knob(uint32_t g, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    ul_h8_tmpl_trk_t *cfg = &ul_h8_tmpl_cfg[ti];
    int32_t dir = s > 0 ? 1 : -1;
    uint32_t bank = ul_h8_tmpl_ui_bank[ti] & 3u;
    if (g != GR_H8_TMPL || !s)
        return;
    if (bank >= 2u) {
        h8_ui_knob(ti, bank, c, s);
        return;
    }
    c &= 3u;

    if (c == 0u) {
        cfg->tmpl = (uint8_t)((cfg->tmpl + UL_H8_TMPL_N + dir) % UL_H8_TMPL_N);
        ul_h8_tmpl_apply(ti);
    } else if (bank == 0u) {
        uint32_t pi = c - 1u;
        cfg->pot[pi] = (int8_t)clamp((int32_t)cfg->pot[pi] + s * 3, -64, 63);
        cfg->sel_pot = (uint8_t)pi;
        ul_h8_tmpl_apply(ti);
    } else {
        if (c < 3u) {
            uint32_t pi = 2u + c;
            cfg->pot[pi] = (int8_t)clamp((int32_t)cfg->pot[pi] + s * 3, -64, 63);
            cfg->sel_pot = (uint8_t)pi;
            ul_h8_tmpl_apply(ti);
        } else {
            ul_h8_tmpl_reset(ti);
            ui_message("H8 MACRO RESET");
        }
    }
    ui.force = 1;
}

static void ul_h8_tmpl_ui_graph(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    const ul_h8_tmpl_trk_t *cfg = &ul_h8_tmpl_cfg[ti];
    uint32_t bank = ul_h8_tmpl_ui_bank[ti] & 3u;
    uint16_t tc = T_TRK(ti);
    int32_t W = ul_wpts_pane_w();
    int32_t h = (int32_t)graph_h();
    int32_t hd = (W >= 340), hd_f = (ul_wpts_hd_font());
    int32_t pad = hd ? 12 : 10, inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t bnk_w = hd ? 86 : 66, bnk_h = hd_f ? 22 : 15;
    int32_t tstep = (inner_w + 4) / 4, tw = tstep - 4;
    int32_t th = hd_f ? 26 : 16, trow_step = th + (hd_f ? 6 : 4);
    int32_t ty0 = hdr_div + 5;
    char b[32];
    if (bank >= 2u) {
        h8_ui_graph(ti, bank, c);
        return;
    }
    (void)g;
    (void)c;
    cv_oy = 0;

#ifdef UL_VIEW_H
    cv_text_on(pad, hd ? 6 : 4, hd ? &AF_M : &AF_S, "H8 MACRO TEMPLATES", T_THEME, T_SURF);
#else
    cv_text_on(pad, 4, &AF_S, "H8 MACRO TEMPLATES", T_THEME, T_SURF);
#endif
    cv_rrect(W - pad - bnk_w, hd ? 5 : 3, bnk_w, bnk_h, 3, bank ? T_ACCENT : T_RAISE, T_SURF);
    cv_text_in(W - pad - bnk_w, (hd ? 5 : 3) + (bnk_h - (hd_f ? 16 : 10)) / 2, bnk_w, &AF_S,
               bank ? "BNK 2/4" : "BNK 1/4", bank ? T_INK : T_TEXT, bank ? T_ACCENT : T_RAISE);
    if (hd) cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

    /* 8 Template Pills (2 rows x 4 cols) */
    for (i = 0u; i < UL_H8_TMPL_N; i++) {
        int32_t px = pad + (int32_t)(i % 4u) * tstep;
        int32_t py = ty0 + (int32_t)(i / 4u) * trow_step;
        int act = (i == (cfg->tmpl % UL_H8_TMPL_N));
        cv_rrect(px, py, tw, th, 3, act ? T_ACCENT : T_BG, T_SURF);
        cv_text_in(px, py + (th - (hd_f ? 16 : 10)) / 2, tw, &AF_S, UL_H8_TMPLS[i].abbr, act ? T_INK : T_MID, act ? T_ACCENT : T_BG);
    }

    /* 5 Expressive Macro Pots */
    {
        int32_t py0 = ty0 + 2 * trow_step + 8;
        int32_t ph = (h >= 190) ? (h - py0 - (hd_f ? 46 : 36)) : clamp(h - py0 - 6, 42, 80);
        int32_t mid = py0 + ph / 2;
        int32_t pstep = (inner_w - 16) / (int32_t)UL_H8_TMPL_POTS;
        int32_t pw = pstep > 14 ? (pstep - 12) : 26;
        int32_t px0 = pad + (inner_w - ((int32_t)UL_H8_TMPL_POTS * pstep - 12)) / 2;
        cv_line(pad, mid, pad + inner_w, mid, T_RAISE);
        for (i = 0u; i < UL_H8_TMPL_POTS; i++) {
            int32_t bx = px0 + (int32_t)i * pstep;
            int32_t pv = cfg->pot[i];
            int32_t bh = (pv * (ph / 2 - 6)) / 64;
            int sel = (i == (cfg->sel_pot % UL_H8_TMPL_POTS));
            cv_rrect(bx, py0, pw, ph, 3, T_BG, T_SURF);
            if (bh >= 0) cv_rrect(bx + 4, mid - bh, pw - 8, bh + 2, 2, sel ? T_ACCENT : tc, T_BG);
            else         cv_rrect(bx + 4, mid,      pw - 8, (-bh) + 2, 2, sel ? T_ACCENT : T_THEME, T_BG);
            if (h >= 190) {
                ul_wp_fmt_signed(b, pv);
                cv_text_in(bx - 4, py0 + ph + 4, pw + 8, &AF_S, UL_H8_POT_NAMES[i], sel ? T_ACCENT : T_MID, T_SURF);
                cv_text_in(bx - 4, py0 + ph + (hd_f ? 24 : 17), pw + 8, &AF_S, b, pv ? T_TEXT : T_DIM, T_SURF);
            }
        }
    }
}

static void ul_h8_tmpl_ui_graph_right(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    const track_t *t = &trk[ti];
    const ul_h8_tmpl_trk_t *cfg = &ul_h8_tmpl_cfg[ti];
    uint32_t bank = ul_h8_tmpl_ui_bank[ti] & 3u;
    if (bank >= 2u) {
        h8_ui_graph_right(ti, bank, c);
        return;
    }
    static const char *const E_LBL[7] = {"MORPH", "MOD", "FB", "PW/PD", "E.LVL", "E.TIM", "DETUN"};
    uint16_t tc = T_TRK(ti);
    int32_t W = ul_wpts_pane_w();
    int32_t h = (int32_t)graph_h();
    int32_t hd = (W >= 340), hd_f = (ul_wpts_hd_font());
    int32_t pad = hd ? 12 : 10, inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 20);
    int32_t rstep = hd_f ? 42 : 23, rh = hd_f ? 34 : 19;
    int32_t trk_x = pad + (hd_f ? 78 : 58);
    int32_t trk_w = inner_w - (hd_f ? 132 : 112);
    char num[8];
    (void)g;
    (void)c;
    cv_oy = 0;

#ifdef UL_VIEW_H
    cv_text_on(pad, hd ? 6 : 4, hd ? &AF_M : &AF_S, UL_H8_TMPLS[cfg->tmpl % UL_H8_TMPL_N].name, T_THEME, T_SURF);
    cv_text_r(W - pad, hd ? 6 : 4, hd ? &AF_M : &AF_S, (t->eng_req % NENGINES) == ENGI_HYPER8 ? "HYPER8 LIVE" : "NON-H8 TRK",
              (t->eng_req % NENGINES) == ENGI_HYPER8 ? T_ACCENT : T_DIM, T_SURF);
#else
    cv_text_on(pad, 4, &AF_S, UL_H8_TMPLS[cfg->tmpl % UL_H8_TMPL_N].name, T_THEME, T_SURF);
    cv_text_r(W - pad, 4, &AF_S, (t->eng_req % NENGINES) == ENGI_HYPER8 ? "HYPER8 LIVE" : "NON-H8 TRK",
              (t->eng_req % NENGINES) == ENGI_HYPER8 ? T_ACCENT : T_DIM, T_SURF);
#endif
    cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

    for (i = 0u; i < 7u; i++) {
        int32_t ry = hdr_div + 6 + (int32_t)i * rstep;
        int32_t val = t->p[P_E1 + i];
        int bip = (i == 2u || i == 4u || i == 5u);
        int32_t bw = bip ? ((val + 64) * trk_w / 127) : (val * trk_w / 127);
        int32_t ty = ry + (rh - (hd_f ? 16 : 10)) / 2;
        if (ry + rh > h - (hd_f ? 26 : 18)) break;
        cv_rrect(pad, ry, inner_w, rh, 3, T_BG, T_SURF);
        cv_text_on(pad + 6, ty, &AF_S, E_LBL[i], T_MID, T_BG);
        cv_rrect(trk_x, ry + (rh - 7) / 2, trk_w, 7, 2, T_RAISE, T_BG);
        cv_rrect(trk_x, ry + (rh - 7) / 2, clamp(bw, 2, trk_w), 7, 2, tc, T_RAISE);
        if (bip) ul_wp_fmt_signed(num, val);
        else fmt_int(num, val);
        cv_text_r(pad + inner_w - 6, ty, &AF_S, num, T_TEXT, T_BG);
    }
    if (h >= 200) {
        int32_t fy = h - (hd_f ? 22 : 14);
        cv_text_on(pad, fy, &AF_S, "NON-DESTRUCTIVE H8 OFFSETS", T_DIM, T_SURF);
#if defined(H8_KERNEL_EXT)
        if (ul_h8_cfg[ti].kernel_fb > 0u) {
            char kb[16];
            str_cpy(kb, "K.FB:", sizeof kb);
            fmt_int(num, ul_h8_cfg[ti].kernel_fb);
            str_cpy(kb + 5, num, sizeof kb - 5);
            cv_text_r(W - pad, fy, &AF_S, kb, T_ACCENT, T_SURF);
        }
#endif
    }
}

static int ul_wp_touch(uint32_t g, uint32_t kind, int32_t rx, int32_t ry, int32_t gw, int32_t gh)
{
    uint32_t ti = song.sel % NTRK, i;
    int32_t half_w = (gw >= 480) ? (gw / 2) : 240;
    int32_t hd = (half_w >= 340), hd_f = (ul_wpts_hd_font());
    int32_t pad = hd ? 12 : 8;
    int32_t inner_w = half_w - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 20);

    if (g == GR_WAYPNTS) {
        ul_wp_ensure_defaults();
        ul_wp_trk_t *w = &ul_wpt_cfg[ti];

        if (rx >= half_w && rx < half_w * 2) {
            int32_t lx = rx - half_w;
            int32_t m_pad = hd ? 12 : 10;
            int32_t pw_xy = hd ? 48 : 34, pw_fv = hd ? 62 : 44;
            int32_t px_fv = half_w - m_pad - pw_fv;
            int32_t px_xy = px_fv - 6 - pw_xy;
            if (kind == 0u && ry >= 2 && ry <= hdr_div) {
                if (lx >= px_xy - 4 && lx < px_xy + pw_xy + 3) {
                    ul_wp_set_mode(0u);
                    ui.force = 1;
                    return 1;
                }
                if (lx >= px_fv - 3 && lx <= half_w - 4) {
                    ul_wp_set_mode(1u);
                    ui.force = 1;
                    return 1;
                }
            }
            if (ul_wp_fav_mode) {
                int32_t bh = hd_f ? 28 : 22, by = gh - bh - 6;
                int32_t r_inner = half_w - 2 * m_pad, hw = (r_inner - 10) / 2;
                if (kind == 0u && gh >= 190 && ry >= by - 2 && ry <= gh - 2) {
                    if (lx >= m_pad && lx <= m_pad + hw) {
                        ul_fav_save(ti, ul_fav_sel, 0);
                        ul_fav_save_arm = 0u;
                        ui_message("FAV SAVED");
                        ui.force = 1;
                        return 1;
                    }
                    if (lx >= m_pad + hw + 10 && lx <= m_pad + r_inner) {
                        if (ul_fav_recall(ti, ul_fav_sel))
                            ui_message("FAV RECALLED");
                        else
                            ui_message("EMPTY PAD");
                        ui.force = 1;
                        return 1;
                    }
                }
                return 1;
            }
            if (kind == 0u) {
                int32_t rstep = hd ? 78 : 38, rh = hd ? 70 : 34, y0 = hdr_div + 6;
                for (i = 0u; i < UL_WP_CORNERS; i++) {
                    int32_t cy = y0 + (int32_t)i * rstep;
                    if (ry >= cy && ry < cy + rh) {
                        w->sel_corner = (uint8_t)i;
                        ui.force = 1;
                        break;
                    }
                }
            }
            return 1;
        }
        if (rx < 0 || rx >= half_w || ry < 0 || ry >= gh)
            return 0;

        if (ul_wp_fav_mode) {
            int32_t pw_sav = hd ? 96 : 74, pw_xy = hd ? 92 : 68;
            int32_t px_sav = half_w - pad - pw_sav;
            int32_t px_xy  = px_sav - 6 - pw_xy;
            if (kind == 0u && ry >= 2 && ry <= hdr_div) {
                if (rx >= px_xy - 4 && rx < px_sav - 2) {
                    ul_wp_set_mode(0u);
                    ui.force = 1;
                    return 1;
                }
                if (rx >= px_sav - 2 && rx <= half_w - 4) {
                    ul_fav_save_arm ^= 1u;
                    ui_message(ul_fav_save_arm ? "TAP PAD TO SAVE" : "SAVE CANCELLED");
                    ui.force = 1;
                    return 1;
                }
            }
            for (i = 0u; i < UL_FAV_N; i++) {
                int32_t px, py, pw, ph;
                ul_fav_pad_rect(i, half_w, gh, &px, &py, &pw, &ph);
                if (rx >= px && rx < px + pw && ry >= py && ry < py + ph) {
                    if (kind == 0u) {
                        ul_fav_down_pad_p1 = (uint8_t)(i + 1u);
                        ul_fav_hold_ticks = 0u;
                        ul_fav_down_ms = fm1_ms;
                        ul_fav_hold_done = 0u;
                        if (ul_fav_save_arm) {
                            ul_fav_save(ti, i, 0);
                            ul_fav_save_arm = 0u;
                            ul_fav_down_pad_p1 = 0u;
                            ul_fav_hold_done = 1u;
                            ui_message("FAV SAVED");
                        } else {
                            ul_fav_sel = (uint8_t)i;
                        }
                        ui.force = 1;
                    } else if (kind == 1u) {
                        if (ul_fav_down_pad_p1 == (uint8_t)(i + 1u) && !ul_fav_hold_done) {
                            ul_fav_hold_ticks++;
                            if ((uint32_t)(fm1_ms - ul_fav_down_ms) >= 500u || ul_fav_hold_ticks >= 24u) {
                                ul_fav_save(ti, i, 0);
                                ul_fav_save_arm = 0u;
                                ul_fav_hold_done = 1u;
                                ul_fav_down_pad_p1 = 0u;
                                ui_message("FAV SAVED");
                                ui.force = 1;
                            }
                        }
                    } else {
                        if (ul_fav_down_pad_p1 == (uint8_t)(i + 1u) && !ul_fav_hold_done) {
                            if ((uint32_t)(fm1_ms - ul_fav_down_ms) >= 500u) {
                                ul_fav_save(ti, i, 0);
                                ul_fav_save_arm = 0u;
                                ui_message("FAV SAVED");
                            } else if (kind == 2u) {
                                if (ul_fav_recall(ti, i)) {
                                    ui_message("FAV RECALLED");
                                } else {
                                    ul_fav_sel = (uint8_t)i;
                                    ui_message("EMPTY PAD");
                                }
                            }
                            ui.force = 1;
                        }
                        ul_fav_down_pad_p1 = 0u;
                        ul_fav_hold_ticks = 0u;
                        ul_fav_hold_done = 0u;
                    }
                    return 1;
                }
            }
            if (kind >= 2u) {
                ul_fav_down_pad_p1 = 0u;
                ul_fav_hold_ticks = 0u;
                ul_fav_hold_done = 0u;
            }
            return 1;
        }

        {
            int32_t pw_orb = hd ? 84 : 66, pw_fav = hd ? 56 : 38;
            int32_t px_orb = half_w - pad - pw_orb;
            int32_t px_fav = px_orb - 6 - pw_fav;
            if (kind == 0u && ry >= 2 && ry <= hdr_div && rx >= px_fav - 2 && rx < px_orb - 2) {
                ul_wp_set_mode(1u);
                ui.force = 1;
                return 1;
            }
            if (kind == 0u && ry >= 2 && ry <= hdr_div && rx >= px_orb - 2 && rx <= half_w - 4) {
                w->orbit_on = (uint8_t)!w->orbit_on;
                if (w->orbit_on) {
                    w->active = 1u;
                    if (!w->orbit_amt) w->orbit_amt = 45u;
                } else {
                    w->eff_x = w->x;
                    w->eff_y = w->y;
                    if (w->active) ul_wp_apply(ti);
                }
                ui.force = 1;
                return 1;
            }
        }

        if (gh >= 190) {
            int32_t bdg_w = hd ? 22 : 14;
            int32_t px0 = pad + bdg_w + 4, pw = half_w - 2 * px0;
            int32_t py0 = hdr_div + 5, bot_res = hd_f ? 70 : 48;
            int32_t ph = gh - py0 - bot_res;
            if (rx >= px0 && rx <= px0 + pw && ry >= py0 && ry <= py0 + ph) {
                w->x = (uint8_t)clamp(((rx - px0 - 4) * 127) / (pw > 8 ? pw - 8 : 1), 0, 127);
                w->y = (uint8_t)clamp(((ry - py0 - 4) * 127) / (ph > 8 ? ph - 8 : 1), 0, 127);
                w->active = 1u;
                w->eff_x = w->x;
                w->eff_y = w->y;
                ul_wp_apply(ti);
                ui.force = 1;
                return 1;
            }
            if (kind == 0u && ry >= py0 + ph + 4 && ry <= py0 + ph + (hd_f ? 38 : 28)) {
                int32_t cap_w = hd ? 76 : 50;
                int32_t wt_area = inner_w - cap_w - 10;
                int32_t wstep = wt_area / 4;
                if (rx >= half_w - pad - cap_w - 4 && rx <= half_w - pad + 2) {
                    ul_wp_capture(ti, w->sel_corner);
                    ui_message("CORNER CAPTURED");
                } else {
                    for (i = 0u; i < 4u; i++) {
                        int32_t bx = pad + (int32_t)i * wstep;
                        if (rx >= bx && rx < bx + wstep - 4) {
                            w->sel_corner = (uint8_t)i;
                            break;
                        }
                    }
                }
                ui.force = 1;
                return 1;
            }
        } else {
            int32_t px0 = pad + 4, py0 = hdr_div + 3, pw = (inner_w * 56) / 100, ph = gh - py0 - 6;
            if (rx >= px0 && rx <= px0 + pw && ry >= py0 && ry <= py0 + ph) {
                w->x = (uint8_t)clamp(((rx - px0 - 3) * 127) / (pw > 6 ? pw - 6 : 1), 0, 127);
                w->y = (uint8_t)clamp(((ry - py0 - 3) * 127) / (ph > 6 ? ph - 6 : 1), 0, 127);
                w->active = 1u;
                w->eff_x = w->x;
                w->eff_y = w->y;
                ul_wp_apply(ti);
                ui.force = 1;
                return 1;
            }
        }
        return 1;
    }

    if (g == GR_H8_TMPL) {
        ul_h8_tmpl_trk_t *cfg = &ul_h8_tmpl_cfg[ti];
        uint32_t bank = ul_h8_tmpl_ui_bank[ti] & 3u;
        int32_t m_pad = hd ? 12 : 10, r_inner = half_w - 2 * m_pad;
        int32_t bnk_w = hd ? 86 : 66;
        int32_t tstep = (r_inner + 4) / 4, tw = tstep - 4;
        int32_t th = hd_f ? 26 : 16, trow_step = th + (hd_f ? 6 : 4);
        int32_t ty0 = hdr_div + 5;
        if (bank >= 2u)
            return h8_ui_touch(ti, bank, kind, rx, ry, gw, gh);
        if (rx < 0 || rx >= half_w || ry < 0 || ry >= gh)
            return rx >= half_w && rx < half_w * 2;

        if (kind == 0u && ry >= 2 && ry <= hdr_div && rx >= half_w - m_pad - bnk_w - 4 && rx <= half_w - m_pad + 2) {
            ul_h8_tmpl_ui_bank[ti] = (uint8_t)((bank + 1u) & 3u);
            ui.force = 1;
            return 1;
        }
        if (kind == 0u && ry >= ty0 - 2 && ry < ty0 + 2 * trow_step) {
            for (i = 0u; i < UL_H8_TMPL_N; i++) {
                int32_t px = m_pad + (int32_t)(i % 4u) * tstep;
                int32_t py = ty0 + (int32_t)(i / 4u) * trow_step;
                if (rx >= px && rx < px + tw && ry >= py && ry < py + th) {
                    cfg->tmpl = (uint8_t)i;
                    ul_h8_tmpl_apply(ti);
                    ui.force = 1;
                    return 1;
                }
            }
        }
        {
            int32_t py0 = ty0 + 2 * trow_step + 8;
            int32_t ph = (gh >= 190) ? (gh - py0 - (hd_f ? 46 : 36)) : clamp(gh - py0 - 6, 42, 80);
            int32_t pstep = (r_inner - 16) / (int32_t)UL_H8_TMPL_POTS;
            int32_t pw = pstep > 14 ? (pstep - 12) : 26;
            int32_t px0 = m_pad + (r_inner - ((int32_t)UL_H8_TMPL_POTS * pstep - 12)) / 2;
            if (ry >= py0 && ry <= py0 + ph) {
                for (i = 0u; i < UL_H8_TMPL_POTS; i++) {
                    int32_t bx = px0 + (int32_t)i * pstep;
                    if (rx >= bx - 6 && rx < bx + pw + 6) {
                        int32_t mid = py0 + ph / 2;
                        int32_t v = ((mid - ry) * 64) / (ph / 2 - 6);
                        cfg->pot[i] = (int8_t)clamp(v, -64, 63);
                        cfg->sel_pot = (uint8_t)i;
                        ul_h8_tmpl_apply(ti);
                        ui.force = 1;
                        return 1;
                    }
                }
            }
        }
        return 1;
    }

    return 0;
}

static int ul_h8_tmpl_touch(uint32_t g, uint32_t kind, int32_t rx, int32_t ry, int32_t gw, int32_t gh)
{
    return ul_wp_touch(g, kind, rx, ry, gw, gh);
}

#endif /* T_SURF && !UL_WAYPOINTS_UI_DONE */
