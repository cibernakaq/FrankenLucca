/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 * Extracted ED_CRV op 117 (FX pad throw) and op 37 (THROW/PERFORM/Beatmaking) from editor_crv.c. */
#ifndef UNLEASHED_ED_CRV_FX_PERF_C
#define UNLEASHED_ED_CRV_FX_PERF_C

static int ed_crv_op117_fx_pad(const uint8_t *a, uint32_t n)
{
    typedef struct {
        uint8_t fx_id, pa, pb, mix;
    } ul_fx_pad_cfg_t;
    static ul_fx_pad_cfg_t pad_cfg[16] __attribute__((section(".pool")));
    static uint8_t pad_inited __attribute__((section(".pool")));
    static uint16_t ul_fx_pad_mask;
    static uint8_t ul_fx_pad_pressure;
    (void)ul_fx_pad_pressure;
    static int8_t ul_fx_pad_prev_k2;
    static uint8_t ul_fx_pad_throw_by_pat;
    static struct {
        uint8_t saved_sl, saved_ins, saved_filt;
        int16_t sl[4];
        int16_t ins[5];
        int8_t filt;
    } pad_bak[NTRK] __attribute__((section(".pool")));
    uint32_t action = n >= 2u ? a[1] : 127u;
    uint32_t pad = n >= 3u ? a[2] : 127u;
    uint32_t ti = song.sel % NTRK;
    track_t *t = &trk[ti];
    uint32_t rc = 0u, fx_id = 0u, i;

    if (!pad_inited) {
        for (i = 0u; i < 16u; i++) {
            pad_cfg[i].fx_id = PF_DEF[i];
            pad_cfg[i].pa = 64u;
            pad_cfg[i].pb = 64u;
            pad_cfg[i].mix = 96u;
        }
        pad_inited = 1u;
    }

    if (action > 4u || pad >= 16u || (action == 4u && n < 4u)) {
        rc = 1u;
        fx_id = pad < 16u ? pad_cfg[pad].fx_id : 0u;
    } else if (action == 4u) {
        ul_fx_pad_cfg_t *cfg = &pad_cfg[pad];
        uint32_t was_on = (ul_fx_pad_mask >> pad) & 1u;
        uint32_t pressure7 = a[3] & 127u;
        fx_id = cfg->fx_id;
        ul_fx_pad_pressure = (uint8_t)pressure7;
        if (was_on) {
            if (fx_id == PF_LPF) {
                perf_k[0] = (int8_t)-(15 + ((int32_t)pressure7 * 85) / 127);
            } else if (fx_id == PF_HPF) {
                perf_k[0] = (int8_t)(15 + ((int32_t)pressure7 * 85) / 127);
            } else if (fx_id == PF_FLG || fx_id == PF_PHS || fx_id == PF_OUP || fx_id == PF_ODN) {
                perf_k[3] = (int8_t)(20 + ((int32_t)pressure7 * 80) / 127);
            } else if (fx_id == PF_RTHR || fx_id == PF_ETHR || fx_id == PF_REV ||
                       fx_id == PF_R8 || fx_id == PF_R16 || fx_id == PF_R32 ||
                       fx_id == PF_TAPE || fx_id == PF_FRZ || fx_id == 34u) {
                if (!ul_fx_pad_throw_by_pat) {
                    ul_fx_pad_prev_k2 = perf_k[2];
                    ul_fx_pad_throw_by_pat = 1u;
                }
                perf_k[2] = (int8_t)(35 + ((int32_t)pressure7 * 65) / 127);
            } else if (fx_id >= 40u && fx_id < 40u + NELEM(N_ITYPE)) {
                int32_t v = 32 + ((int32_t)pressure7 * 95) / 127;
                t->p[P_IA] = (int16_t)v;
                t->p[P_IMIX] = (int16_t)v;
            }
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
        }
    } else {
        ul_fx_pad_cfg_t *cfg = &pad_cfg[pad];
        uint32_t was_on = (ul_fx_pad_mask >> pad) & 1u;
        uint32_t want_on = action == 0u ? 1u : action == 1u ? 0u : action == 2u ? (was_on ^ 1u) : was_on;
        if (action == 3u || (n >= 4u && (action == 0u || action == 2u))) {
            if (n >= 4u) cfg->fx_id = a[3];
            if (n >= 5u) cfg->pa = a[4];
            if (n >= 6u) cfg->pb = a[5];
            if (n >= 7u) cfg->mix = a[6];
        }
        fx_id = cfg->fx_id;
        if (was_on && !want_on) {
            ul_fx_pad_mask &= (uint16_t)~(1u << pad);
            if (fx_id < PF_NFX) {
                int shared = 0;
                for (i = 0u; i < 16u; i++)
                    if (((ul_fx_pad_mask >> i) & 1u) && pad_cfg[i].fx_id == fx_id)
                        shared = 1;
                if (!shared)
                    perf_held &= ~PF_BIT(fx_id);
                if (fx_id == PF_LPF || fx_id == PF_HPF) {
                    int f_shared = 0;
                    for (i = 0u; i < 16u; i++)
                        if (((ul_fx_pad_mask >> i) & 1u) && (pad_cfg[i].fx_id == PF_LPF || pad_cfg[i].fx_id == PF_HPF))
                            f_shared = 1;
                    if (!f_shared)
                        perf_k[0] = 0;
                }
                if (fx_id == PF_FLG || fx_id == PF_PHS || fx_id == PF_OUP || fx_id == PF_ODN) {
                    int d_shared = 0;
                    for (i = 0u; i < 16u; i++)
                        if (((ul_fx_pad_mask >> i) & 1u) &&
                            (pad_cfg[i].fx_id == PF_FLG || pad_cfg[i].fx_id == PF_PHS ||
                             pad_cfg[i].fx_id == PF_OUP || pad_cfg[i].fx_id == PF_ODN))
                            d_shared = 1;
                    if (!d_shared)
                        perf_k[3] = 0;
                }
            } else if (fx_id == 32u || fx_id == 33u) {
                int sl_shared = 0;
                for (i = 0u; i < 16u; i++)
                    if (((ul_fx_pad_mask >> i) & 1u) && (pad_cfg[i].fx_id == 32u || pad_cfg[i].fx_id == 33u))
                        sl_shared = 1;
                if (!sl_shared && pad_bak[ti].saved_sl) {
                    t->p[P_SLCR] = pad_bak[ti].sl[0];
                    t->p[P_SLPAT] = pad_bak[ti].sl[1];
                    t->p[P_SLRATE] = pad_bak[ti].sl[2];
                    t->p[P_SLDEPTH] = pad_bak[ti].sl[3];
                    pad_bak[ti].saved_sl = 0u;
                }
            } else if (fx_id == 34u) {
                int frz_shared = 0;
                for (i = 0u; i < 16u; i++)
                    if (((ul_fx_pad_mask >> i) & 1u) && (pad_cfg[i].fx_id == 34u || pad_cfg[i].fx_id == PF_FRZ))
                        frz_shared = 1;
                if (!frz_shared)
                    perf_held &= ~PF_BIT(PF_FRZ);
            } else if (fx_id == 35u) {
                int dj_shared = 0;
                for (i = 0u; i < 16u; i++)
                    if (((ul_fx_pad_mask >> i) & 1u) && pad_cfg[i].fx_id == 35u)
                        dj_shared = 1;
                if (!dj_shared && pad_bak[ti].saved_filt) {
                    crv_filt[ti] = pad_bak[ti].filt;
                    pad_bak[ti].saved_filt = 0u;
                }
            } else if (fx_id >= 40u && fx_id < 40u + NELEM(N_ITYPE)) {
                int ins_shared = 0;
                for (i = 0u; i < 16u; i++)
                    if (((ul_fx_pad_mask >> i) & 1u) && pad_cfg[i].fx_id >= 40u)
                        ins_shared = 1;
                if (!ins_shared && pad_bak[ti].saved_ins) {
                    t->p[P_ITYPE] = pad_bak[ti].ins[0];
                    t->p[P_IA] = pad_bak[ti].ins[1];
                    t->p[P_IB] = pad_bak[ti].ins[2];
                    t->p[P_IC] = pad_bak[ti].ins[3];
                    t->p[P_IMIX] = pad_bak[ti].ins[4];
                    pad_bak[ti].saved_ins = 0u;
                }
            }
            if (ul_fx_pad_throw_by_pat &&
                (fx_id == PF_RTHR || fx_id == PF_ETHR || fx_id == PF_REV ||
                 fx_id == PF_R8 || fx_id == PF_R16 || fx_id == PF_R32 ||
                 fx_id == PF_TAPE || fx_id == PF_FRZ || fx_id == 34u)) {
                int thr_shared = 0;
                for (i = 0u; i < 16u; i++) {
                    if ((ul_fx_pad_mask >> i) & 1u) {
                        uint8_t fid = pad_cfg[i].fx_id;
                        if (fid == PF_RTHR || fid == PF_ETHR || fid == PF_REV ||
                            fid == PF_R8 || fid == PF_R16 || fid == PF_R32 ||
                            fid == PF_TAPE || fid == PF_FRZ || fid == 34u)
                            thr_shared = 1;
                    }
                }
                if (!thr_shared) {
                    perf_k[2] = ul_fx_pad_prev_k2;
                    ul_fx_pad_throw_by_pat = 0u;
                }
            }
        }
        if (want_on) {
            ul_fx_pad_mask |= (uint16_t)(1u << pad);
            if (fx_id < PF_NFX) {
                perf_held |= PF_BIT(fx_id);
                perf_ord[fx_id] = ++perf_seq;
                if (fx_id == PF_LPF && cfg->mix)
                    perf_k[0] = (int8_t)-clamp((int32_t)cfg->mix * 100 / 127, 0, 100);
                else if (fx_id == PF_HPF && cfg->mix)
                    perf_k[0] = (int8_t)clamp((int32_t)cfg->mix * 100 / 127, 0, 100);
                if ((fx_id == PF_FLG || fx_id == PF_PHS || fx_id == PF_OUP || fx_id == PF_ODN) && cfg->mix)
                    perf_k[3] = (int8_t)clamp((int32_t)cfg->mix * 100 / 127, 0, 100);
            } else if (fx_id == 32u || fx_id == 33u) {
                if (!pad_bak[ti].saved_sl) {
                    pad_bak[ti].sl[0] = t->p[P_SLCR];
                    pad_bak[ti].sl[1] = t->p[P_SLPAT];
                    pad_bak[ti].sl[2] = t->p[P_SLRATE];
                    pad_bak[ti].sl[3] = t->p[P_SLDEPTH];
                    pad_bak[ti].saved_sl = 1u;
                }
                t->p[P_SLCR] = (int16_t)(fx_id == 32u ? SL_GATE : SL_STUT);
                t->p[P_SLPAT] = (int16_t)(cfg->pa % SL_NPAT);
                t->p[P_SLRATE] = (int16_t)(cfg->pb % 6u);
                t->p[P_SLDEPTH] = (int16_t)clamp((int32_t)cfg->mix, 0, 127);
            } else if (fx_id == 34u) {
                perf_held |= PF_BIT(PF_FRZ);
                perf_ord[PF_FRZ] = ++perf_seq;
            } else if (fx_id == 35u) {
                if (!pad_bak[ti].saved_filt) {
                    pad_bak[ti].filt = crv_filt[ti];
                    pad_bak[ti].saved_filt = 1u;
                }
                crv_filt[ti] = (int8_t)clamp((int32_t)cfg->pa - 64, -64, 63);
            } else if (fx_id >= 40u && fx_id < 40u + NELEM(N_ITYPE)) {
                if (!pad_bak[ti].saved_ins) {
                    pad_bak[ti].ins[0] = t->p[P_ITYPE];
                    pad_bak[ti].ins[1] = t->p[P_IA];
                    pad_bak[ti].ins[2] = t->p[P_IB];
                    pad_bak[ti].ins[3] = t->p[P_IC];
                    pad_bak[ti].ins[4] = t->p[P_IMIX];
                    pad_bak[ti].saved_ins = 1u;
                }
                t->p[P_ITYPE] = (int16_t)(fx_id - 40u);
                t->p[P_IA] = (int16_t)clamp((int32_t)cfg->pa, 0, 127);
                t->p[P_IB] = (int16_t)clamp((int32_t)cfg->pb, 0, 127);
                t->p[P_IMIX] = (int16_t)clamp((int32_t)(cfg->mix ? cfg->mix : 127u), 0, 127);
            } else {
                rc = 1u;
                ul_fx_pad_mask &= (uint16_t)~(1u << pad);
            }
        }
        if (action == 1u && ul_fx_pad_mask == 0u) {
            ul_fx_pad_pressure = 0u;
            if (ul_fx_pad_throw_by_pat) {
                perf_k[2] = ul_fx_pad_prev_k2;
                ul_fx_pad_throw_by_pat = 0u;
            }
        }
        ul_ws_telem.dirty = 1u;
        ui.force = 1;
    }
    ed_b(117u);
    ed_b(action & 127u);
    ed_b((pad < 16u ? pad : 0u) & 127u);
    ed_b(fx_id & 127u);
    ed_b(rc & 127u);
    ed_b(ul_fx_pad_mask & 0x7Fu);
    ed_b((ul_fx_pad_mask >> 7) & 0x7Fu);
    return 1;
}

static int ed_crv_op37_perf(const uint8_t *a, uint32_t n)
{
    uint32_t act = n >= 2u ? a[1] : 0u;
    uint32_t trk_i = (n >= 3u ? a[2] : song.sel) % NTRK;
    if (act == 1u && n >= 5u) sk_throw_add(trk_i, a[3] & 3u, (int32_t)(a[4] & 127u) - 64);
    else if (act == 2u) sk_throw_release();
    else if (act == 3u && n >= 4u) {
        if (a[2]) perf_held |= PF_BIT(PF_GATE); else perf_held &= ~PF_BIT(PF_GATE);
        if (a[3]) perf_held |= PF_BIT(PF_DUB);  else perf_held &= ~PF_BIT(PF_DUB);
    }
#if FELUCCA_UNLEASHED
    else if (act == 4u) {
        if (n >= 4u) ul_nr_set_rate((uint8_t)a[3]);
        if (n >= 7u) {
            if (a[6]) ul_nr_pad_event((uint8_t)trk_i, (uint8_t)(a[5] & 127u), (uint8_t)(a[4] & 127u), 1u);
            else      ul_nr_pad_event((uint8_t)trk_i, (uint8_t)(a[5] & 127u), 0u, 0u);
        } else if (n >= 5u) {
            ul_nr_set_live_vel((uint8_t)(a[4] & 127u));
        }
        ed_b(37u); ed_b(4u); ed_b(trk_i); ed_b(ul_nr_state.rate & 127u);
        ed_b(ul_nr_state.vel & 127u); ed_b(ul_nr_state.note & 127u); ed_b(ul_nr_state.held & 1u);
        return 1;
    }
    else if (act == 5u) {
        if (n >= 4u) {
            uint32_t tpl = a[3] < UL_GRV_COUNT ? a[3] : 0u;
            uint32_t amt = n >= 5u ? (a[4] > 100u ? 100u : a[4]) : 100u;
            const ul_groove_def_t *g = &UL_GROOVE_DEFS[tpl];
            load_begin(&trk[trk_i], UNDO_PAT);
            trk[trk_i].p[P_SSWING] = (int16_t)((g->swing_pct * (int32_t)amt) / 100);
            trk[trk_i].p[P_SQNT] = 0;
            uint32_t sl = (uint32_t)clamp(trk[trk_i].p[P_SLEN], 1, NSTEP);
            for (uint32_t si = 0u; si < sl; si++) {
                step_t *st_s = &trk[trk_i].step[si];
                sk_step_set_nudge64(trk_i, si, st_s, (int32_t)((g->nudge16[si & 15u] * (int32_t)amt) / 100));
            }
            load_end(&trk[trk_i]);
            ui.force = 1;
        }
        ed_b(37u); ed_b(5u); ed_b(trk_i); ed_b((uint32_t)clamp(trk[trk_i].p[P_SSWING], 0, 127));
        return 1;
    }
    else if (act == 6u) {
        slc_scfg_ensure();
        uint32_t sl = n >= 4u ? (a[3] & 31u) : 0u;
        if (n >= 9u) {
            slc_scfg[trk_i][sl].pitch_st  = (int8_t)clamp((int32_t)a[4] - 24, -24, 24);
            slc_scfg[trk_i][sl].gain      = (uint8_t)(a[5] & 127u);
            slc_scfg[trk_i][sl].rev       = (uint8_t)(a[6] ? 1u : 0u);
            slc_scfg[trk_i][sl].choke_grp = (uint8_t)(a[7] <= 4u ? a[7] : 0u);
            slc_timelock[trk_i]           = (uint8_t)(a[8] ? 1u : 0u);
            ui.force = 1;
        }
        ed_b(37u); ed_b(6u); ed_b(trk_i); ed_b(sl);
        ed_b((uint32_t)clamp((int32_t)slc_scfg[trk_i][sl].pitch_st + 24, 0, 48));
        ed_b(slc_scfg[trk_i][sl].gain & 127u);
        ed_b(slc_scfg[trk_i][sl].rev & 1u);
        ed_b(slc_scfg[trk_i][sl].choke_grp & 7u);
        ed_b(slc_timelock[trk_i] & 1u);
        return 1;
    }
    else if (act == 7u) {
        uint32_t cmd = n >= 4u ? a[3] : 0u;
        int res = 0;
        if (cmd == 0u)      slc_lazy_chop_arm(trk_i, 0u);
        else if (cmd == 1u) slc_lazy_chop_arm(trk_i, 1u);
        else if (cmd == 2u) res = slc_lazy_chop_tap(trk_i);
        ed_b(37u); ed_b(7u); ed_b(trk_i); ed_b(slc_lazy_armed[trk_i] & 1u);
        ed_b((uint32_t)(res > 0 ? (res & 127) : 0));
        return 1;
    }
    else if (act == 8u) {
        if (n >= 8u) {
            ul_mic_bus.enabled      = (uint8_t)(a[2] ? 1u : 0u);
            ul_mic_bus.htune_mix    = (uint8_t)(a[3] ? 127u : 0u);
            ul_mic_bus.htune_retune = (uint8_t)(a[4] & 127u);
            ul_mic_bus.throw_amt    = (uint8_t)(a[5] ? 127u : 0u);
            ul_mic_bus.gate_thr     = (uint8_t)(a[6] & 127u);
            ul_mic_bus.comp         = (uint8_t)(a[7] & 127u);
            if (n >= 9u) ul_mic_bus.gain  = (uint8_t)(a[8] & 127u);
            else if (ul_mic_bus.gain == 0u) ul_mic_bus.gain = 72u;
            if (n >= 10u) ul_mic_bus.deess = (uint8_t)(a[9] & 127u);
            ui.force = 1;
        }
        ed_b(37u); ed_b(8u); ed_b(ul_mic_bus.enabled & 1u);
        ed_b(ul_mic_bus.htune_mix ? 1u : 0u);
        ed_b(ul_mic_bus.htune_retune & 127u);
        ed_b(ul_mic_bus.throw_amt ? 1u : 0u);
        ed_b(ul_mic_bus.gate_thr & 127u);
        ed_b(ul_mic_bus.comp & 127u);
        ed_b(ul_mic_bus.gain & 127u);
        ed_b(ul_mic_bus.deess & 127u);
        return 1;
    }
    else if (act == 9u) {
        if (n >= 7u) {
            ul_vinyl_on         = (uint8_t)(a[2] ? 1u : 0u);
            ul_vinyl_amt        = (uint8_t)(a[3] & 127u);
            ul_duck_rel         = (uint8_t)(a[4] & 127u);
            ul_duck_bypass_mask = (uint8_t)((a[5] & 0x7Fu) | ((a[6] & 1u) << 7));
            ui.force = 1;
        }
        ed_b(37u); ed_b(9u); ed_b(ul_vinyl_on & 1u); ed_b(ul_vinyl_amt & 127u);
        ed_b(ul_duck_rel & 127u); ed_b(ul_duck_bypass_mask & 0x7Fu); ed_b((ul_duck_bypass_mask >> 7) & 1u);
        return 1;
    }
    else if (act == 10u) {
        if (n >= 4u) {
            if (a[2]) perf_held |= PF_BIT(PF_DJFX);  else perf_held &= ~PF_BIT(PF_DJFX);
            if (a[3]) perf_held |= PF_BIT(PF_BRAKE); else perf_held &= ~PF_BIT(PF_BRAKE);
        }
        ed_b(37u); ed_b(10u);
        ed_b((perf_held & PF_BIT(PF_DJFX)) != 0u);
        ed_b((perf_held & PF_BIT(PF_BRAKE)) != 0u);
        return 1;
    }
#endif
    ed_b(37u);
    ed_b(trk_i);
    ed_b((uint32_t)clamp(sk_thr_off[trk_i][0] + 64, 0, 127));
    ed_b((uint32_t)clamp(sk_thr_off[trk_i][1] + 64, 0, 127));
    ed_b(sk_thr_rel[trk_i]);
    ed_b((perf_held & PF_BIT(PF_GATE)) != 0u);
    ed_b((perf_held & PF_BIT(PF_DUB)) != 0u);
    return 1;
}

#endif /* UNLEASHED_ED_CRV_FX_PERF_C */
