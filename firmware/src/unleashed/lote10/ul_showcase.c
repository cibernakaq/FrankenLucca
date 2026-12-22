/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Calibrated per-preset loudness trims (ul_preset_trim_tab.h) +
 * 365 curated Showcase rigs (5 x 73 engines, ul_preset_rigs.h) +
 * #53 SURGE SX Pack (pi 28..119) + #88 MODULAR-X Moog Insert-1 bindings. */
#ifndef UNLEASHED_UL_SHOWCASE_C
#define UNLEASHED_UL_SHOWCASE_C

#include "unleashed/lote10/ul_preset_trim_tab.h"
#include "unleashed/ul_preset_rigs.h"

static uint8_t ul_showcase_active[NTRK];

static void ul_track_reset_ext(uint32_t ti)
{
    ti %= NTRK;
    memset(&ul_ext.duell[ti], 0, sizeof ul_ext.duell[ti]);
    memset(&ul_ext.ins2[ti], 0, sizeof ul_ext.ins2[ti]);
    memset(&ul_ins3[ti], 0, sizeof ul_ins3[ti]);
    memset(&ul_ar_cfg[ti], 0, sizeof ul_ar_cfg[ti]);
    memset(&ul_dual_cfg[ti], 0, sizeof ul_dual_cfg[ti]);
    memset(&ul_mseg_cfg[ti], 0, sizeof ul_mseg_cfg[ti]);
    memset(&lfo2_cfg[ti], 0, sizeof lfo2_cfg[ti]);
    lfo2_cfg[ti].p[L2_RATE] = 48u;
    ul_ext.sk[ti].eg2_atk = 0u;
    ul_ext.sk[ti].eg2_dec = 0u;
    ul_ext.sk[ti].eg2_sus = 0u;
    ul_ext.sk[ti].eg2_rel = 0u;
    memset(&ul_smat[ti], 0, sizeof ul_smat[ti]);
    ul_smat_refresh_flags(ti);
    ul_showcase_active[ti] = 0u;
}

static void ul_showcase_clear(uint32_t ti)
{
    ti %= NTRK;
    if (!ul_showcase_active[ti]) return;
    ul_track_reset_ext(ti);
}

static void ul_showcase_apply(track_t *t, uint32_t ti, uint32_t eng, uint32_t pi)
{
    ti %= NTRK;
    ul_showcase_clear(ti);
    /* Always apply legacy calibrated trim for engines 0..52 (0 if already in pocket) */
    ul_ext.duell[ti].trim_off = ul_preset_trim_for(eng, pi);

    const engine_t *en = ENGINES[eng % NENGINES];
    if (!en || pi >= en->npresets || !en->presets[pi].name) return;

    /* East Coast Moog Modular signature Insert-1 bindings on #88 MODULAR-X */
    if (eng == ENGI_MODULARX && (pi == 27u || pi == 28u || pi == 33u || pi == 38u)) {
        if (pi == 27u) { /* CARLOS OBOE 914 -> 914FB */
            t->p[P_ITYPE] = 54; t->p[P_IA] = 18; t->p[P_IB] = 68; t->p[P_IC] = 66; t->p[P_IMIX] = 96;
        } else if (pi == 28u) { /* CARLOS BRASS HORN -> 914FB */
            t->p[P_ITYPE] = 54; t->p[P_IA] = 36; t->p[P_IB] = 64; t->p[P_IC] = 58; t->p[P_IMIX] = 88;
        } else if (pi == 33u) { /* SCHULZE DRONE 55 -> 914FB */
            t->p[P_ITYPE] = 54; t->p[P_IA] = 109; t->p[P_IB] = 56; t->p[P_IC] = 62; t->p[P_IMIX] = 84;
        } else { /* 1630 BODE SCI-FI -> IT_FREQS */
            t->p[P_ITYPE] = 29; t->p[P_IA] = 82; t->p[P_IB] = 64; t->p[P_IC] = 28; t->p[P_IMIX] = 86;
        }
        ul_smat_refresh_flags(ti);
        ul_showcase_active[ti] = 1u;
        ui.force = 1;
        return;
    }

    /* #53 SURGE SX Pack (pi 28..119) */
    if (eng == ENGI_SURGE && pi >= 28u && pi < 28u + NELEM(UL_SX_PACK_CFG)) {
        ul_duell_trk_t *d = &ul_ext.duell[ti];
        ul_ar_trk_t *ar = &ul_ar_cfg[ti];
        ul_dual_trk_t *du = &ul_dual_cfg[ti];
        ul_ins2_cfg_t *i2 = &ul_ext.ins2[ti];
        ul_ins2_cfg_t *i3 = &ul_ins3[ti];
        const ul_sx_pack_cfg_t *c = &UL_SX_PACK_CFG[pi - 28u];
        d->f2_type  = c->f2_type < F2_N ? c->f2_type : 0u;
        duell_f2_cut_set(d, c->f2_cut);
        d->f2_res   = c->f2_res;
        d->f2_drv   = c->f2_drv;
        d->f2_env   = (int8_t)clamp(c->f2_env, 0, 127);
        ar->fold_type = c->fold_type < AR_SHP_N ? c->fold_type : 0u;
        ar->fold_amt  = c->fold_amt;
        d->sub_lvl  = c->sub_lvl;
        d->sub_oct  = c->sub_oct & 3u;
        d->drift    = c->drift;
        d->trim_off = c->trim_off;
        du->eng     = c->du_eng < DU_ENG_N ? c->du_eng : 0u;
        du->topo    = c->du_topo;
        du->mix     = c->du_mix;
        du->shape   = c->du_shape;
        du->xmod    = c->du_xmod;
        t->p[P_ITYPE] = c->ins1[0]; t->p[P_IA] = c->ins1[1]; t->p[P_IB] = c->ins1[2];
        t->p[P_IC] = c->ins1[3]; t->p[P_IMIX] = c->ins1[4];
        i2->type = c->ins2[0]; i2->a = c->ins2[1]; i2->b = c->ins2[2]; i2->c = c->ins2[3]; i2->mix = c->ins2[4];
        i3->type = c->ins3[0]; i3->a = c->ins3[1]; i3->b = c->ins3[2]; i3->c = c->ins3[3]; i3->mix = c->ins3[4];
        ul_smat_refresh_flags(ti);
        ul_showcase_active[ti] = 1u;
        ui.force = 1;
        return;
    }

    /* 365 Curated Showcase Rigs (5 x 73 selectable engines) */
    if (ul_preset_rig_apply(t, ti, eng, pi)) {
        ul_smat_refresh_flags(ti);
        ul_showcase_active[ti] = 1u;
        ui.force = 1;
    }
}

#endif /* UNLEASHED_UL_SHOWCASE_C */
