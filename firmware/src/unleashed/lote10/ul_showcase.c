/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote D (v0.28):
 *   1. Calibrated Per-Preset Loudness Trim Table (ul_preset_trim_tab.h)
 *   2. 34 Curated "UL ..." Showcase Presets exploiting Dual-Engine B, ZDF Twin Filter,
 *      Tides2 Audio-Rate Filter FM, FolderADAA, Loopable MSEG, LFO Shaper,
 *      24-Slot Super-Matrix, Insert 1/2/3 Rack (OTT, WARPS, FREQS, PHAS8, TDRV, MAXM) */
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

static void ul_showcase_set_mseg_pad(ul_mseg_t *m)
{
    static const int8_t  LVL[8] = { 0, 75, 100, 65, 85, 45, 70, 0 };
    static const uint8_t DUR[8] = { 1, 24, 32, 28, 32, 28, 36, 48 };
    uint32_t k;
    m->mode = MSEG_PING;
    m->pts = 8u;
    m->loop_s = 1u;
    m->loop_e = 6u;
    m->rate = 56u;
    for (k = 0; k < 8u; k++) {
        m->lvl[k] = LVL[k];
        m->dur[k] = DUR[k];
        m->crv[k] = 24;
    }
}

static void ul_showcase_apply(track_t *t, uint32_t ti, uint32_t eng, uint32_t pi)
{
    ti %= NTRK;
    ul_showcase_clear(ti);
    /* Always apply calibrated loudness trim for every factory preset (0 if already in pocket) */
    ul_ext.duell[ti].trim_off = ul_preset_trim_for(eng, pi);

    const engine_t *en = ENGINES[eng % NENGINES];
    if (!en || pi >= en->npresets || !en->presets[pi].name) return;
    const char *pnm = en->presets[pi].name;
    int is_ul = (pnm[0] == 'U' && pnm[1] == 'L' && pnm[2] == ' ');
    int is_sx = (pnm[0] == 'S' && pnm[1] == 'X' && pnm[2] == ' ');
    int is_sx_pack = (eng == ENGI_SURGE && pi >= 28u && pi < 28u + NELEM(UL_SX_PACK_CFG));
    if (!is_ul && !is_sx && !is_sx_pack) {
        if (ul_preset_rig_apply(t, ti, eng, pi)) {
            ul_smat_refresh_flags(ti);
            ul_showcase_active[ti] = 1u;
            ui.force = 1;
        }
        return;
    }
    uint32_t slot = 0u;
    if (is_ul && pi > 0u && en->presets[pi - 1u].name &&
        en->presets[pi - 1u].name[0] == 'U' && en->presets[pi - 1u].name[1] == 'L' && en->presets[pi - 1u].name[2] == ' ')
        slot = 1u;

    ul_duell_trk_t *d = &ul_ext.duell[ti];
    ul_ar_trk_t *ar = &ul_ar_cfg[ti];
    ul_dual_trk_t *du = &ul_dual_cfg[ti];
    ul_ins2_cfg_t *i2 = &ul_ext.ins2[ti];
    ul_ins2_cfg_t *i3 = &ul_ins3[ti];
    ul_smod_slot_t *sm = ul_smat[ti];
    int hit = 1;

    if (is_sx_pack) {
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

    if (is_sx) {
        switch (eng) {
        case ENGI_SURGE:
            if (pi == 1u) { /* SX REESE: CWARP + ASYM + Sub -1 */
                d->f2_type = F2_CWARP; duell_f2_cut_set(d, 74); d->f2_res = 42; d->f2_drv = 36;
                d->sub_lvl = 64; d->sub_oct = 1; ar->fold_type = AR_SHP_ASYM; ar->fold_amt = 24;
            } else if (pi == 24u) { /* SX TAPRTR: TAPE+ -> ROTRY -> EXCIT + TRIPL */
                d->f2_type = F2_TRIPL; duell_f2_cut_set(d, 88); d->f2_res = 34; d->drift = 32;
                t->p[P_ITYPE] = 42; t->p[P_IA] = 76; t->p[P_IB] = 52; t->p[P_IC] = 36; t->p[P_IMIX] = 112;
                i2->type = 43; i2->a = 48; i2->b = 96; i2->c = 78; i2->mix = 116;
                i3->type = 44; i3->a = 68; i3->b = 72; i3->c = 84; i3->mix = 96;
            } else if (pi == 25u) { /* SX CWARP: Cutoff Warp ZDF + WEST Shaper + TAPE+ */
                d->f2_type = F2_CWARP; duell_f2_cut_set(d, 78); d->f2_res = 58; d->f2_env = 44;
                ar->fold_type = AR_SHP_WEST; ar->fold_amt = 48;
                i2->type = 42; i2->a = 88; i2->b = 44; i2->c = 28; i2->mix = 104;
            } else if (pi == 26u) { /* SX RWARP: Resonance Warp + ALT + ENVF + ROTRY */
                d->f2_type = F2_RWARP; duell_f2_cut_set(d, 98); d->f2_res = 48; d->f2_drv = 36; d->trim_off = 24;
                sm[0] = (ul_smod_slot_t){ SM_SRC_ALT, SM_DST_CUT2, 34, SM_CRV_LIN, SM_POL_BI, 0 };
                sm[1] = (ul_smod_slot_t){ SM_SRC_ENVF, SM_DST_SHP, 38, SM_CRV_LIN, SM_POL_UNI, 0 };
                i2->type = 43; i2->a = 40; i2->b = 88; i2->c = 72; i2->mix = 102;
            } else if (pi == 27u) { /* SX TRIPL: Tri-Pole ZDF + CHEB Shaper + EXCIT */
                d->f2_type = F2_TRIPL; duell_f2_cut_set(d, 94); d->f2_res = 44; d->f2_env = 38; d->trim_off = 16;
                ar->fold_type = AR_SHP_CHEB; ar->fold_amt = 40;
                i3->type = 44; i3->a = 72; i3->b = 84; i3->c = 96; i3->mix = 104;
            } else {
                hit = 0;
            }
            break;
        case ENGI_DWAVE: /* SX ROTWT: Dual PRISM + CWARP + ROTRY */
            du->eng = DU_PRISM; du->topo = DTOPO_LAYER; du->mix = 44; du->shape = 64;
            d->f2_type = F2_CWARP; duell_f2_cut_set(d, 86); d->f2_res = 40;
            i2->type = 43; i2->a = 52; i2->b = 92; i2->c = 76; i2->mix = 110;
            break;
        case ENGI_PRISM: /* SX EXCIT: RWARP + WEST + EXCIT */
            d->f2_type = F2_RWARP; duell_f2_cut_set(d, 90); d->f2_res = 44;
            ar->fold_type = AR_SHP_WEST; ar->fold_amt = 36;
            i2->type = 44; i2->a = 68; i2->b = 88; i2->c = 104; i2->mix = 112;
            break;
        case ENGI_FMX: /* SX FMWSH: TRIPL + CHEB + TAPE+ */
            d->f2_type = F2_TRIPL; duell_f2_cut_set(d, 84); d->f2_res = 46;
            ar->fold_type = AR_SHP_CHEB; ar->fold_amt = 38;
            t->p[P_ITYPE] = 42; t->p[P_IA] = 84; t->p[P_IB] = 56; t->p[P_IC] = 32; t->p[P_IMIX] = 108;
            break;
        case ENGI_RODEO: /* SX CWARP: CWARP + ALT->CUT2 + ROTRY */
            d->f2_type = F2_CWARP; duell_f2_cut_set(d, 76); d->f2_res = 56; d->f2_env = 40;
            sm[0] = (ul_smod_slot_t){ SM_SRC_ALT, SM_DST_CUT2, 38, SM_CRV_LIN, SM_POL_BI, 0 };
            i2->type = 43; i2->a = 46; i2->b = 88; i2->c = 68; i2->mix = 100;
            break;
        case ENGI_MARE: /* SX TAPRTR: Dual SAWS + TAPE+ + ROTRY + EXCIT */
            du->eng = DU_SAWS; du->topo = DTOPO_LAYER; du->mix = 42; du->shape = 62; d->drift = 36;
            t->p[P_ITYPE] = 42; t->p[P_IA] = 74; t->p[P_IB] = 60; t->p[P_IC] = 42; t->p[P_IMIX] = 104;
            i2->type = 43; i2->a = 44; i2->b = 90; i2->c = 72; i2->mix = 106;
            i3->type = 44; i3->a = 70; i3->b = 76; i3->c = 92; i3->mix = 96;
            break;
        default:
            hit = 0;
            break;
        }
        if (hit)
            ul_showcase_active[ti] = 1u;
        return;
    }

    switch (eng) {
    case ENGI_JUNO:
        if (slot == 0u) { /* UL TWIN JN: OB-Xd 24dB + Sub Osc + Drift + Juno Chorus + MAXM */
            d->f2_type = F2_OBXD24; duell_f2_cut_set(d, 74); d->f2_res = 62; d->f2_drv = 36; d->f2_env = 42;
            d->sub_lvl = 64; d->sub_wave = 2; d->sub_oct = 1; d->drift = 38;
            t->p[P_ITYPE] = 18; t->p[P_IA] = 2; t->p[P_IB] = 100; t->p[P_IMIX] = 110;
            i3->type = 41; i3->a = 48; i3->b = 98; i3->c = 54; i3->mix = 96;
        } else { /* UL DUAL JN: ENG B SAWS Warps + FilterFM */
            du->eng = DU_SAWS; du->topo = DTOPO_WARPS; du->mix = 52; du->shape = 64; du->xmod = 42; du->coarse = 12;
            d->drift = 32; d->f2_type = F2_ZPLANE; duell_f2_cut_set(d, 96); d->f2_res = 40;
            i2->type = 36; i2->a = 48; i2->b = 96; i2->c = 110; i2->mix = 110;
        }
        break;

    case ENGI_PROPHET:
        if (slot == 0u) { /* UL OBXPRF: Twin OBX12 Parallel + Poly Drift + OTT */
            d->f2_type = F2_OBXD12; d->f2_route = 1; d->f2_blend = 0; duell_f2_cut_set(d, 86); d->f2_res = 54; d->f2_env = 36;
            d->drift = 46;
            i2->type = 38; i2->a = 60; i2->b = 76; i2->c = 64; i2->mix = 96;
        } else { /* UL TIDES P: Tides2 AUDIO Filter FM + ADAA Folder */
            d->f2_type = F2_LADDER; duell_f2_cut_set(d, 82); d->f2_res = 58;
            ar->t2_mode = T2M_AUDIO; ar->t2_shape = 68; ar->t2_slope = 36; ar->t2_ktrk = 100; ar->t2_tune = 12;
            ar->fm_src = AR_FMS_TIDES; ar->fm_amt = 48; ar->fold_amt = 28;
        }
        break;

    case ENGI_CS80:
        if (slot == 0u) { /* UL BLADE: Drift + ZPlane + Clouds Granular Wash */
            d->f2_type = F2_ZPLANE; duell_f2_cut_set(d, 88); d->f2_res = 34; d->f2_env = 38; d->drift = 54;
            t->p[P_REV] = 88; d->sub_lvl = 48; d->sub_oct = 1;
            sm[0] = (ul_smod_slot_t){ SM_SRC_AT, SM_DST_CUT2, 48, SM_CRV_LIN, SM_POL_UNI, 0 };
        } else { /* UL MSEG CS: Loopable MSEG -> E3/CUT2 + Warps Insert */
            ul_showcase_set_mseg_pad(&ul_mseg_cfg[ti]);
            d->f2_type = F2_OBXD24; duell_f2_cut_set(d, 64); d->f2_res = 48;
            sm[0] = (ul_smod_slot_t){ SM_SRC_MSEG, SM_DST_CUT2, 54, SM_CRV_SCURVE, SM_POL_BI, 0 };
            sm[1] = (ul_smod_slot_t){ SM_SRC_MSEG, SM_DST_SHP, 40, SM_CRV_LIN, SM_POL_UNI, 0 };
        }
        break;

    case ENGI_SUPER:
        if (slot == 0u) { /* UL OTT LD: OTT + MAXM + Sub Osc + Diode Ladder */
            d->f2_type = F2_DIODE; duell_f2_cut_set(d, 98); d->f2_res = 44; d->sub_lvl = 80; d->sub_wave = 2; d->sub_oct = 1;
            i2->type = 38; i2->a = 72; i2->b = 96; i2->c = 70; i2->mix = 112;
            i3->type = 41; i3->a = 52; i3->b = 104; i3->c = 64; i3->mix = 100;
        } else { /* UL XFM SP: Dual ENG B FM2 XFM + Stereo APAN */
            du->eng = DU_FM2; du->topo = DTOPO_XFM; du->mix = 50; du->shape = 72; du->xmod = 38;
            i2->type = 27; i2->a = 44; i2->b = 88; i2->c = 0; i2->mix = 90;
        }
        break;

    case ENGI_DWAVE:
        if (slot == 0u) { /* UL PHAS8W: PHAS8 8-stage + TWID + LFO Shaper */
            d->f2_type = F2_OBXD12; duell_f2_cut_set(d, 92); d->f2_res = 46;
            i2->type = 40; i2->a = 42; i2->b = 92; i2->c = 74; i2->mix = 108;
            i3->type = 36; i3->a = 44; i3->b = 96; i3->c = 110; i3->mix = 104;
            sm[0] = (ul_smod_slot_t){ SM_SRC_LFO2, SM_DST_E2, 44, SM_CRV_SCURVE, SM_POL_BI, 0 };
        } else { /* UL DUAL WT: ENG B PRISM Layer + TDRV */
            du->eng = DU_PRISM; du->topo = DTOPO_LAYER; du->mix = 48; du->shape = 68; du->coarse = 12;
            t->p[P_ITYPE] = 37; t->p[P_IA] = 56; t->p[P_IB] = 44; t->p[P_IMIX] = 88;
        }
        break;

    case ENGI_FMX:
        if (slot == 0u) { /* UL WARP F: ENG B PLUCK Warps + MSEG */
            du->eng = DU_PLUCK; du->topo = DTOPO_WARPS; du->mix = 54; du->shape = 74; du->xmod = 48;
            ul_showcase_set_mseg_pad(&ul_mseg_cfg[ti]);
            sm[0] = (ul_smod_slot_t){ SM_SRC_MSEG, SM_DST_EB_XMOD, 40, SM_CRV_LIN, SM_POL_BI, 0 };
        } else { /* UL MSEG F: K35 Saturated Filter + FolderADAA */
            d->f2_type = F2_K35; duell_f2_cut_set(d, 84); d->f2_res = 62; d->f2_drv = 48;
            ar->fold_amt = 42;
            ul_showcase_set_mseg_pad(&ul_mseg_cfg[ti]);
            sm[0] = (ul_smod_slot_t){ SM_SRC_MSEG, SM_DST_CUT2, 48, SM_CRV_EXP, SM_POL_UNI, 0 };
        }
        break;

    case ENGI_RODEO:
        if (slot == 0u) { /* UL SYNC80: Analog Drift + Sub + Juno Chorus + OTT */
            d->drift = 44; d->sub_lvl = 58; d->sub_oct = 1; d->f2_type = F2_OBXD24; duell_f2_cut_set(d, 84); d->f2_res = 52;
            t->p[P_ITYPE] = 18; t->p[P_IA] = 2; t->p[P_IB] = 96; t->p[P_IMIX] = 100;
            i2->type = 38; i2->a = 64; i2->b = 88; i2->c = 64; i2->mix = 84;
        } else { /* UL ZPLANE: Z-Plane Filter + Audio-Rate Noise Filter FM */
            d->f2_type = F2_ZPLANE; duell_f2_cut_set(d, 76); d->f2_res = 68;
            ar->fm_src = AR_FMS_OSC; ar->fm_amt = 36; ar->ring_amt = 24;
        }
        break;

    case ENGI_PRISM:
        if (slot == 0u) { /* UL SWMRG: Dual SAWS + Twin COMBB + PHAS8 */
            du->eng = DU_SAWS; du->topo = DTOPO_LAYER; du->mix = 44; du->shape = 64;
            d->f2_type = F2_COMB_BIP; duell_f2_cut_set(d, 68); d->f2_res = 58;
            i2->type = 40; i2->a = 38; i2->b = 88; i2->c = 68; i2->mix = 96;
        } else { /* UL CLD PR: Sub + Drift + MSEG Morph + OTT */
            d->sub_lvl = 54; d->sub_oct = 1; d->drift = 28;
            ul_showcase_set_mseg_pad(&ul_mseg_cfg[ti]);
            sm[0] = (ul_smod_slot_t){ SM_SRC_MSEG, SM_DST_E3, 48, SM_CRV_SCURVE, SM_POL_BI, 0 };
            i3->type = 38; i3->a = 60; i3->b = 82; i3->c = 64; i3->mix = 90;
        }
        break;

    case ENGI_MACRO:
        if (slot == 0u) { /* UL FLDFM: FolderADAA + Tides2 AUDIO Filter FM */
            d->f2_type = F2_DIODE; duell_f2_cut_set(d, 78); d->f2_res = 56;
            ar->t2_mode = T2M_AUDIO; ar->t2_shape = 54; ar->t2_ktrk = 100; ar->fm_src = AR_FMS_TIDES; ar->fm_amt = 52;
            ar->fold_amt = 48;
        } else { /* UL FREQS: Bode Frequency Shifter + Dual VA */
            du->eng = DU_VA; du->topo = DTOPO_LAYER; du->mix = 46; du->shape = 72;
            t->p[P_ITYPE] = 29; t->p[P_IA] = 74; t->p[P_IB] = 64; t->p[P_IC] = 20; t->p[P_IMIX] = 72;
        }
        break;

    case ENGI_BEADS:
        if (slot == 0u) { /* UL BEDMX: Dual PLUCK Layer + MSEG Scan + TWID + MAXM */
            du->eng = DU_PLUCK; du->topo = DTOPO_LAYER; du->mix = 42; du->shape = 70;
            ul_showcase_set_mseg_pad(&ul_mseg_cfg[ti]);
            sm[0] = (ul_smod_slot_t){ SM_SRC_MSEG, SM_DST_E2, 42, SM_CRV_LIN, SM_POL_BI, 0 };
            i2->type = 36; i2->a = 50; i2->b = 100; i2->c = 110; i2->mix = 110;
            i3->type = 41; i3->a = 48; i3->b = 100; i3->c = 60; i3->mix = 92;
        } else { /* UL SHIMR: Sub + Tides2 Loop -> Cut + PHAS8 */
            d->sub_lvl = 50; d->sub_oct = 1; d->f2_type = F2_ZPLANE; duell_f2_cut_set(d, 90);
            ar->t2_mode = T2M_LOOP; ar->t2_shape = 48; ar->t2_tune = -24;
            i2->type = 40; i2->a = 32; i2->b = 84; i2->c = 70; i2->mix = 94;
        }
        break;

    case ENGI_ELEM:
        if (slot == 0u) { /* UL BOWWRP: Dual FM2 Warps + Twin K35 + TWID */
            du->eng = DU_FM2; du->topo = DTOPO_WARPS; du->mix = 48; du->shape = 66; du->xmod = 40;
            d->f2_type = F2_K35; duell_f2_cut_set(d, 88); d->f2_res = 42;
            i2->type = 36; i2->a = 46; i2->b = 96; i2->c = 112; i2->mix = 104;
        } else { /* UL CLOUDM: Drift + MSEG + VINYL + OTT */
            d->drift = 36; ul_showcase_set_mseg_pad(&ul_mseg_cfg[ti]);
            sm[0] = (ul_smod_slot_t){ SM_SRC_MSEG, SM_DST_E3, 38, SM_CRV_SCURVE, SM_POL_BI, 0 };
            i2->type = 35; i2->a = 24; i2->b = 20; i2->c = 18; i2->mix = 68;
            i3->type = 38; i3->a = 52; i3->b = 76; i3->c = 64; i3->mix = 80;
        }
        break;

    case ENGI_RINGS:
        if (slot == 0u) { /* UL RNGDUO: Dual WTBL Layer + PHAS8 + Twin ZPlane */
            du->eng = DU_WTBL; du->topo = DTOPO_LAYER; du->mix = 44; du->shape = 58; du->coarse = -12;
            d->f2_type = F2_ZPLANE; duell_f2_cut_set(d, 96); d->f2_res = 32;
            i2->type = 40; i2->a = 36; i2->b = 88; i2->c = 64; i2->mix = 96;
        } else { /* UL BEDS R: Twin OBX12 + MSEG -> Strc + TWID */
            d->f2_type = F2_OBXD12; duell_f2_cut_set(d, 94); d->f2_res = 44;
            ul_showcase_set_mseg_pad(&ul_mseg_cfg[ti]);
            sm[0] = (ul_smod_slot_t){ SM_SRC_MSEG, SM_DST_E2, 40, SM_CRV_LIN, SM_POL_BI, 0 };
            i3->type = 36; i3->a = 50; i3->b = 98; i3->c = 112; i3->mix = 112;
        }
        break;

    case ENGI_SEM:
        if (slot == 0u) { /* UL SM K35: Dual VA + Twin K35 + Drift + Juno Chorus */
            du->eng = DU_VA; du->topo = DTOPO_LAYER; du->mix = 48; du->shape = 74; du->coarse = 7;
            d->f2_type = F2_K35; duell_f2_cut_set(d, 82); d->f2_res = 58; d->drift = 38;
            t->p[P_ITYPE] = 18; t->p[P_IA] = 2; t->p[P_IB] = 96; t->p[P_IMIX] = 104;
        } else { /* UL SM SHP: Tides2 AUDIO Filter FM + FolderADAA */
            ar->t2_mode = T2M_AUDIO; ar->t2_shape = 62; ar->t2_ktrk = 100; ar->fm_src = AR_FMS_TIDES; ar->fm_amt = 46;
            ar->fold_amt = 38;
            i2->type = 38; i2->a = 56; i2->b = 80; i2->c = 64; i2->mix = 84;
        }
        break;

    case ENGI_HADES:
        if (slot == 0u) { /* UL DIOD B: Sub -1 + Diode 24dB + FolderADAA + TDRV + MAXM */
            d->sub_lvl = 86; d->sub_wave = 2; d->sub_oct = 1;
            d->f2_type = F2_DIODE; duell_f2_cut_set(d, 68); d->f2_res = 54; d->f2_drv = 52; d->f2_env = 46;
            ar->fold_amt = 36;
            i2->type = 37; i2->a = 68; i2->b = 48; i2->c = 108; i2->mix = 88;
            i3->type = 41; i3->a = 56; i3->b = 104; i3->c = 64; i3->mix = 108;
        } else { /* UL SUBAD: FilterFM OSC + Dual SAWS Bass */
            du->eng = DU_SAWS; du->topo = DTOPO_FLTFM; du->mix = 52; du->shape = 48; du->xmod = 54;
            d->f2_type = F2_K35; duell_f2_cut_set(d, 72); d->f2_res = 60;
            ar->fm_src = AR_FMS_OSC; ar->fm_amt = 44;
        }
        break;

    case ENGI_GRNSM:
        if (slot == 0u) { /* UL GRNLSH: Cloud/Scan + Dual PRISM + MSEG + TWID + MAXM */
            du->eng = DU_PRISM; du->topo = DTOPO_LAYER; du->mix = 44; du->shape = 68; du->coarse = 12;
            ul_showcase_set_mseg_pad(&ul_mseg_cfg[ti]);
            sm[0] = (ul_smod_slot_t){ SM_SRC_MSEG, SM_DST_E3, 46, SM_CRV_SCURVE, SM_POL_BI, 0 };
            i2->type = 36; i2->a = 48; i2->b = 98; i2->c = 112; i2->mix = 110;
            i3->type = 41; i3->a = 48; i3->b = 98; i3->c = 64; i3->mix = 90;
        } else { /* UL SPLATX: ZPlane Twin Filter + PHAS8 + OTT */
            d->f2_type = F2_ZPLANE; duell_f2_cut_set(d, 86); d->f2_res = 48;
            i2->type = 40; i2->a = 40; i2->b = 92; i2->c = 68; i2->mix = 98;
            i3->type = 38; i3->a = 58; i3->b = 84; i3->c = 64; i3->mix = 88;
        }
        break;

    case ENGI_PHYS2:
        if (slot == 0u) { /* UL HELMHZ: Dual WTBL + PHAS8 + TWID */
            du->eng = DU_WTBL; du->topo = DTOPO_LAYER; du->mix = 40; du->shape = 62;
            d->f2_type = F2_OBXD12; duell_f2_cut_set(d, 96); d->f2_res = 34; d->drift = 32;
            i2->type = 40; i2->a = 34; i2->b = 86; i2->c = 64; i2->mix = 96;
            i3->type = 36; i3->a = 44; i3->b = 94; i3->c = 110; i3->mix = 104;
        } else { /* UL SHKCLD: MSEG -> DAMP/SYMP + VINYL + MAXM */
            ul_showcase_set_mseg_pad(&ul_mseg_cfg[ti]);
            sm[0] = (ul_smod_slot_t){ SM_SRC_MSEG, SM_DST_E5, 44, SM_CRV_LIN, SM_POL_BI, 0 };
            sm[1] = (ul_smod_slot_t){ SM_SRC_AT, SM_DST_E8, 48, SM_CRV_LIN, SM_POL_UNI, 0 };
            i2->type = 35; i2->a = 20; i2->b = 16; i2->c = 22; i2->mix = 64;
            i3->type = 41; i3->a = 44; i3->b = 98; i3->c = 64; i3->mix = 92;
        }
        break;

    case ENGI_VOXPRO:
        if (slot == 0u) { /* UL VXPDUO: Dual SAWS + Twin ZPlane + JUNO Chorus + OTT */
            du->eng = DU_SAWS; du->topo = DTOPO_LAYER; du->mix = 46; du->shape = 54;
            d->f2_type = F2_ZPLANE; duell_f2_cut_set(d, 92); d->f2_res = 42; d->drift = 30;
            t->p[P_ITYPE] = 18; t->p[P_IA] = 2; t->p[P_IB] = 98; t->p[P_IMIX] = 106;
            i2->type = 38; i2->a = 56; i2->b = 84; i2->c = 64; i2->mix = 86;
        } else { /* UL FRMNTP: MSEG -> VOWEL/FSHFT + TWID + MAXM */
            ul_showcase_set_mseg_pad(&ul_mseg_cfg[ti]);
            sm[0] = (ul_smod_slot_t){ SM_SRC_MSEG, SM_DST_E2, 60, SM_CRV_SCURVE, SM_POL_BI, 0 };
            sm[1] = (ul_smod_slot_t){ SM_SRC_LFO2, SM_DST_E5, 36, SM_CRV_LIN, SM_POL_BI, 0 };
            i2->type = 36; i2->a = 48; i2->b = 96; i2->c = 112; i2->mix = 112;
            i3->type = 41; i3->a = 46; i3->b = 98; i3->c = 64; i3->mix = 92;
        }
        break;

    default:
        hit = 0;
        break;
    }

    if (hit) {
        ul_smat_refresh_flags(ti);
        ul_showcase_active[ti] = 1u;
    }
}

#endif /* UNLEASHED_UL_SHOWCASE_C */
