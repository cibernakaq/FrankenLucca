/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Editor Command 99 (ED_CRV): Caravel features control & inspection
 *   op 0: GET AFTERBURNER   [0]                                           -> [0, on, time(10..60), amt, damp]
 *   op 1: SET AFTERBURNER   [1, on, time, amt, damp]                      -> [1, rc]
 *   op 2: GET TRACK FILTER  [2, trk]                                      -> [2, trk, filt+64]
 *   op 3: SET TRACK FILTER  [3, trk, filt+64]                             -> [3, rc]
 *   op 4: GET LFO2          [4, trk]                                      -> [4, trk, rate, wave, phs, fade, sync, trig, pol]
 *   op 5: SET LFO2          [5, trk, rate, wave, phs, fade, sync, trig, pol] -> [5, rc]
 *   op 6: GET CHORD EXT     [6, trk]                                      -> [6, trk, src, ext, oct+2, mode, nactive, n0, n1, n2]
 *   op 7: SET CHORD EXT     [7, trk, src, ext, oct+2, mode]               -> [7, rc]
 *   op 8: CAPTURE INSPECT   [8, trk]                                      -> [8, trk, state, len_idx, quant, rn, ln]
 *   op 9: CAPTURE CMD       [9, trk, subop, val]                          -> [9, rc, state, ln]
 *         subop: 0=REC, 1=TOGGLE, 2=WIPE, 3=SET_LEN(0..5), 4=SET_QUANT(0..5)
 *   op 10: LOAD INIT        [10, trk, eng]                                -> [10, rc, trk, eng]
 *   op 11: BROWSER AUDIT    [11, eng]                                     -> [11, eng, npresets, abbr_len, cat_ok, init_total]
 *   op 12: GET PARTS        [12]                                          -> [12, mode, split+36, off_m, lyr_m, slo_m, shi_m]
 *   op 13: SET PARTS        [13, mode, split+36, off_m, lyr_m, slo_m, shi_m] -> [13, rc]
 *   op 14: GET CURVE        [14]                                          -> [14, pro_flag]
 *   op 15: SET CURVE        [15, pro_flag]                                -> [15, rc] */
#define ED_CRV 99u

static uint8_t ed_crv_v090_mod_delta(uint32_t kti, uint32_t pid);

static uint32_t ed_crv_step_engine_order(uint32_t cur_eng, int32_t dir)
{
    uint32_t r = eng_rank(cur_eng % NENGINES);
    int32_t step = dir > 0 ? 1 : -1;
    uint32_t k;
    for (k = 1u; k <= NENG_SHOWN; k++) {
        uint32_t cand = eng_vis((uint32_t)(((int32_t)r + step * (int32_t)k + (int32_t)NENG_SHOWN * 2) % (int32_t)NENG_SHOWN));
        if (eng_ok(cand))
            return cand;
    }
    return cur_eng % NENGINES;
}

#include "ed_crv_ws_ops.c"
#include "ed_crv_ext_ops.c"

#include "../seq_pro/ul_seq_pro_sysex.c"
#include "../ul_v536_sysex.c"
#include "../ul_v548_parity_sysex.c"

#include "ed_crv_op94_v5.c"
#include "ed_crv_fx_perf.c"

typedef int (*ed_crv_op_fn)(const uint8_t *a, uint32_t n);

static ed_crv_op_fn ed_crv_dispatch_fn(uint32_t op)
{
    static const ed_crv_op_fn tbl[128] = {
        [37]  = ed_crv_op37_perf,
        [82]  = ed_crv_v230_op82,
        [83]  = ed_crv_v250_op83,
        [84]  = ed_crv_v250_op84,
        [85]  = ed_crv_v260_op85,
        [86]  = ed_crv_v260_op86,
        [87]  = ed_crv_op87,
        [94]  = ed_crv_op94_v5_handle,
        [112] = ed_crv_workstation_op112,
        [113] = ed_crv_workstation_op113,
        [114] = ed_crv_workstation_op114,
        [115] = ed_crv_smat_bulk_op115,
        [117] = ed_crv_op117_fx_pad,
        [118] = ed_crv_v090_op118,
        [119] = ed_crv_v100_op119,
        [120] = ed_crv_v100_op120,
        [121] = ed_crv_v100_op121,
        [122] = ed_crv_v100_op122,
        [123] = ed_crv_v100_op123,
        [124] = ed_crv_v100_op124,
        [125] = ed_crv_v114_op125,
        [126] = ed_crv_v126_op126,
    };
    return op < 128u ? tbl[op] : (ed_crv_op_fn)0;
}

static int ed_crv_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint32_t op;
    if (cmd != ED_CRV)
        return 0;
    afb_ensure_defaults();
    lfo2_ensure_defaults();
    cap_ensure_defaults();
    ul_v100_ensure_defaults();
    op = n ? a[0] : 127u;

    if (op == 94u && ul_modpro_sysex(op, n ? a + 1u : a, n ? n - 1u : 0u)) {
        uint32_t k;
        for (k = 0; k < ul_modpro_syx_len; k++)
            ed_b(ul_modpro_syx_rep[k]);
        ui.force = 1;
        return 1;
    }
    if (op >= 96u && op <= 101u && op != 97u && op != 98u &&
        !(op == 96u && ((n == 3u && a[1] == 0u) || (n == 6u && a[1] == 1u)) &&
          trk[(n >= 3u ? a[2] : song.sel) % NTRK].eng_req == ENGI_MORPHO_RD) &&
        ul_wave3_fx_sysex(op, a, n))
        return 1;
    if (op == 97u && n >= 2u && a[1] >= 2u && a[1] <= 3u && ul_wave3_fx_sysex(op, a, n))
        return 1;
    if (op >= 102u && op <= 105u && mi_pro_sysex(op, n ? a + 1u : a, n ? n - 1u : 0u)) {
        ui.force = 1;
        return 1;
    }
    if (op == 106u && ul_vapro_sysex_emit(op, n ? a + 1u : a, n ? n - 1u : 0u, ed_b)) {
        ui.force = 1;
        return 1;
    }
    if (op == 107u && ul_wave_pro_sysex_emit(op, n ? a + 1u : a, n ? n - 1u : 0u, ed_b)) {
        ui.force = 1;
        return 1;
    }
    if (op >= 108u && op <= 110u && ul_wp_sysex(op, n ? a + 1u : a, n ? n - 1u : 0u)) {
        ui.force = 1;
        return 1;
    }
    if (op == 111u && ul_tape_sysex(op, n ? a + 1u : a, n ? n - 1u : 0u)) {
        ui.force = 1;
        return 1;
    }
    {
        ed_crv_op_fn dfn = ed_crv_dispatch_fn(op);
        if (dfn && op != 37u && op != 94u)
            return dfn(a, n);
    }
    if (op == 116u) {
        uint32_t mode = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u && a[2] < NTRK) ? (uint32_t)a[2] : (uint32_t)(song.sel % NTRK);
        uint32_t pageIdx = ui.home ? 127u : (ui.page & 127u);
        uint32_t rc = ul_reset_apply(ti, mode);
        if (rc == 0u && mode != 3u)
            ul_ws_telem.dirty = 1u;
        ed_b(116u);
        ed_b(mode & 127u);
        ed_b(ti & 127u);
        ed_b(rc & 127u);
        ed_b(pageIdx & 127u);
        return 1;
    }
    if (op == 88u) {
        /* Preset FX mode: [88, sub(0=get, 1=set), mode(0=AUTHENTIC, 1=FULL, 2=DRY)]
         * Empty [88] probe keeps reserved rc=1 parity for test_f12_ulp3_roundtrip. */
        if (n < 2u) {
            ed_b(88u);
            ed_b(1u);
            return 1;
        }
        if (a[1] == 0u) {
            ed_b(88u);
            ed_b(0u);
            ed_b(0u);
            ed_b(ul_preset_fx_mode <= 2u ? ul_preset_fx_mode : 0u);
            return 1;
        }
        if (a[1] == 1u) {
            uint32_t rc = (n < 3u || a[2] > 2u) ? 1u : 0u;
            if (!rc) {
                ul_preset_fx_mode = (uint8_t)a[2];
                favorites.factory[ENGI_DIGITAL][28] =
                    (uint8_t)((favorites.factory[ENGI_DIGITAL][28] & 0x3Fu) | ((ul_preset_fx_mode & 3u) << 6));
                settings_later();
                ui.force = 1;
            }
            ed_b(88u);
            ed_b(1u);
            ed_b(rc);
            ed_b(ul_preset_fx_mode <= 2u ? ul_preset_fx_mode : 0u);
            return 1;
        }
        ed_b(88u);
        ed_b(a[1] & 0x7Fu);
        ed_b(1u);
        return 1;
    }
    if (op == 89u)
        return voxpro_crv_handle(a, n, ed_b_u8);
    if (op == 90u)
        return hyper8_crv_handle(a, n, ed_b_u8);
    if (op == 91u)
        return ul_mut_crv_handle(a, n, ed_b_u8);
    if (op == 92u) {
        ul_lmid_host_ensure_bound();
        if (n >= 2u && a[1] >= 20u && a[1] <= 29u)
            return ul_mlib_crv_handle(a, n, ed_b_u8);
        return ul_lmid_crv_handle(a, n, ed_b_u8);
    }
#ifdef UNLEASHED_UL_FAUNA2_STATE_H
    if (op == 93u)
        return fauna_crv_handle(a, n, ed_b_u8);
#endif
    if (op == 94u)
        return ed_crv_op94_v5_handle(a, n);
    if (op == 95u) {
        /* v5.26 Internal Resampling / Audio Looper (2-8 bars -> SLICE #13 / GRNSM #50):
         * sub 0: query -> [95,0,state,bars,slot,dest,pct_0_100,peak_0_127]
         * sub 1: arm/start [95,1,bars(2..8),slot(0..3),dest(0=SLICE,1=GRNSM)]
         * sub 2: stop+commit [95,2]
         * sub 3: cancel [95,3]
         * sub 4: route slot to active track [95,4,slot,dest] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        if (sub == 1u) {
            uint32_t bars = n >= 3u ? a[2] : 4u;
            uint32_t slot = (n >= 4u ? a[3] : 0u) % UL_USR_SMP_SLOTS;
            uint32_t dest = (n >= 5u && a[4] != 0u) ? UL_RSMP_DEST_GRNSM : UL_RSMP_DEST_SLICE;
            ul_resamp_arm(bars, slot, dest, (uint32_t)clamp(song.g[G_BPM], 30, 300),
                          song.playing, (uint32_t)trk[song.sel % NTRK].seq_idx);
        } else if (sub == 2u) {
            if (ul_resamp.state == UL_RSMP_REC || ul_resamp.state == UL_RSMP_ARMED)
                ul_resamp_finish_meta();
            if (ul_resamp.commit_pending) {
                uint32_t s = ul_resamp.slot % UL_USR_SMP_SLOTS;
                ul_resamp.commit_pending = 0u;
                if (ul_resamp.dest == UL_RSMP_DEST_SLICE) {
                    slc_scan_pcm(s);
                    if ((TSEL->eng_req % NENGINES) != 13u /* SLICE */) set_engine(13u /* SLICE */);
                    TSEL->p[P_E0] = (int16_t)(SLC_SRC_RAM0 + s);
                } else {
                    if ((TSEL->eng_req % NENGINES) != ENGI_GRNSM) set_engine(ENGI_GRNSM);
                    TSEL->p[P_E1] = (int16_t)(8u + s);
                }
                ui.force = 1;
            }
        } else if (sub == 3u) {
            ul_resamp_cancel();
        } else if (sub == 4u) {
            uint32_t s = (n >= 3u ? a[2] : ul_resamp.slot) % UL_USR_SMP_SLOTS;
            uint32_t dest = (n >= 4u && a[3] != 0u) ? UL_RSMP_DEST_GRNSM : UL_RSMP_DEST_SLICE;
            if (ul_usr_meta[s].loaded) {
                if (dest == UL_RSMP_DEST_SLICE) {
                    slc_scan_pcm(s);
                    if ((TSEL->eng_req % NENGINES) != 13u /* SLICE */) set_engine(13u /* SLICE */);
                    TSEL->p[P_E0] = (int16_t)(SLC_SRC_RAM0 + s);
                } else {
                    if ((TSEL->eng_req % NENGINES) != ENGI_GRNSM) set_engine(ENGI_GRNSM);
                    TSEL->p[P_E1] = (int16_t)(8u + s);
                }
                ui.force = 1;
            }
        }
        if (ul_resamp.commit_pending && ul_resamp.state == UL_RSMP_DONE) {
            uint32_t s = ul_resamp.slot % UL_USR_SMP_SLOTS;
            ul_resamp.commit_pending = 0u;
            if (ul_resamp.dest == UL_RSMP_DEST_SLICE) {
                slc_scan_pcm(s);
                if ((TSEL->eng_req % NENGINES) != 13u /* SLICE */) set_engine(13u /* SLICE */);
                TSEL->p[P_E0] = (int16_t)(SLC_SRC_RAM0 + s);
            } else {
                if ((TSEL->eng_req % NENGINES) != ENGI_GRNSM) set_engine(ENGI_GRNSM);
                TSEL->p[P_E1] = (int16_t)(8u + s);
            }
            ui.force = 1;
        }
        uint32_t pk7 = (uint32_t)(ul_resamp.peak_f * 127.0f);
        if (pk7 > 127u) pk7 = 127u;
        ed_b(95u);
        ed_b(sub & 0x7Fu);
        ed_b(ul_resamp.state & 0x7Fu);
        ed_b(ul_resamp.bars & 0x7Fu);
        ed_b(ul_resamp.slot & 0x7Fu);
        ed_b(ul_resamp.dest & 0x7Fu);
        ed_b(ul_resamp_pct() & 0x7Fu);
        ed_b(pk7 & 0x7Fu);
        return 1;
    }
    if (op == 96u) {
        /* v5.31 #96 MORPHO-RD Impact & A<->B Trajectory:
         * [96, 0, ti] -> [96, 0, ti, impact, traj, manual_pos]
         * [96, 1, ti, impact, traj, manual_pos] -> [96, 1, ti, impact, traj, manual_pos] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_mrd_ensure_init(ti);
        if (sub == 1u && n >= 6u) {
            ul_mrd_cfg[ti].impact = (uint8_t)clamp((int32_t)a[3], 0, 127);
            ul_mrd_cfg[ti].traj = (uint8_t)(a[4] & 3u);
            ul_mrd_cfg[ti].manual_pos = (uint8_t)clamp((int32_t)a[5], 0, 127);
        }
        ed_b(96u);
        ed_b(sub & 0x7Fu);
        ed_b((uint8_t)ti);
        ed_b(ul_mrd_cfg[ti].impact & 0x7Fu);
        ed_b(ul_mrd_cfg[ti].traj & 3u);
        ed_b(ul_mrd_cfg[ti].manual_pos & 0x7Fu);
        return 1;
    }
    if (op == 97u) {
        /* v5.31 CROSS-MORPH (Same & Cross-Engine Track A <-> Track B):
         * [97, 0] -> [97, 0, en, ta, tb, mode, traj, mirror, cur_pos, rate, depth, pos_tgt]
         * [97, 1, en, ta, tb, mode, traj, mirror, pos, rate, depth] -> status */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        ul_xmorph_init_defaults();
        if (sub == 1u && n >= 11u) {
            uint8_t tb_c = (uint8_t)(a[4] % NTRK);
            ul_xmorph_configure(a[2], a[3], tb_c, a[5], a[6], a[7], a[8], a[9], a[10]);
            if (a[2] && part_off(tb_c))
                parts_set_off(tb_c, 0);
        }
        ed_b(97u);
        ed_b(sub & 0x7Fu);
        ed_b(ul_xmorph.enabled & 1u);
        ed_b(ul_xmorph.trk_a & 7u);
        ed_b(ul_xmorph.trk_b & 7u);
        ed_b(ul_xmorph.mode & 3u);
        ed_b(ul_xmorph.traj & 3u);
        ed_b(ul_xmorph.midi_mirror & 1u);
        ed_b((uint8_t)clamp((int32_t)(ul_xmorph.cur_pos * 127.0f + 0.5f), 0, 127));
        ed_b(ul_xmorph.rate_u8 & 0x7Fu);
        ed_b(ul_xmorph.depth_u8 & 0x7Fu);
        ed_b(ul_xmorph.pos_u8 & 0x7Fu);
        return 1;
    }
    if (op == 98u) {
        /* v5.31 Guitar & String Articulations:
         * [98, 0, ti] -> [98, 0, ti, tech, pick_pos, depth, flags]
         * [98, 1, ti, tech, pick_pos, depth, flags] -> status
         * [98, 2, ti, tech] -> momentary trigger */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_sartic_ensure_init(ti);
        if (sub == 1u && n >= 7u) {
            ul_sartic_set_cfg(ti, a[3], a[4], a[5], a[6]);
        } else if (sub == 2u && n >= 4u) {
            ul_sartic_trigger(ti, a[3]);
        }
        ed_b(98u);
        ed_b(sub & 0x7Fu);
        ed_b((uint8_t)ti);
        ed_b(ul_sartic_cfg[ti].tech & 0x0Fu);
        ed_b(ul_sartic_cfg[ti].pick_pos & 0x7Fu);
        ed_b(ul_sartic_cfg[ti].depth & 0x7Fu);
        ed_b(ul_sartic_cfg[ti].flags & 0x0Fu);
        return 1;
    }
    if (op == 127u)
        return ed_crv_v230_op127(a, n);
    if (op == 0u) {
        ed_b(0u);
        ed_b(afb_cfg.on);
        ed_b(afb_cfg.time);
        ed_b(afb_cfg.amt);
        ed_b(afb_cfg.damp);
        return 1;
    }
    if (op == 1u) {
        uint32_t rc = (n < 5u || a[1] > 1u || a[2] < 10u || a[2] > 60u || a[3] > 127u || a[4] > 127u) ? 1u : 0u;
        if (!rc) {
            afb_cfg.on = a[1];
            afb_cfg.time = a[2];
            afb_cfg.amt = a[3];
            afb_cfg.damp = a[4];
            ui.force = 1;
        }
        ed_b(1u);
        ed_b(rc);
        return 1;
    }
    if (op == 2u) {
        if (n < 2u || a[1] >= NTRK) {
            ed_b(2u);
            ed_b(127u);
            return 1;
        }
        ed_b(2u);
        ed_b(a[1]);
        ed_b((uint32_t)((int32_t)crv_filt[a[1]] + 64));
        return 1;
    }
    if (op == 3u) {
        uint32_t rc = (n < 3u || a[1] >= NTRK || a[2] > 127u) ? 1u : 0u;
        if (!rc) {
            crv_filt[a[1]] = (int8_t)((int32_t)a[2] - 64);
            ui.force = 1;
        }
        ed_b(3u);
        ed_b(rc);
        return 1;
    }
    if (op == 4u) {
        if (n < 2u || a[1] >= NTRK) {
            ed_b(4u);
            ed_b(127u);
            return 1;
        }
        {
            const lfo2_cfg_t *c = &lfo2_cfg[a[1]];
            uint32_t k;
            ed_b(4u);
            ed_b(a[1]);
            for (k = 0; k < L2_N; k++)
                ed_b(c->p[k]);
        }
        return 1;
    }
    if (op == 5u) {
        uint32_t rc = (n < 9u || a[1] >= NTRK || a[2] > 127u || a[3] >= NELEM(N_LWAVE) ||
                       a[4] > 127u || a[5] > 127u || a[6] >= NELEM(N_LSYNC) ||
                       a[7] > 1u || a[8] > 1u) ? 1u : 0u;
        if (!rc) {
            lfo2_cfg_t *c = &lfo2_cfg[a[1]];
            uint32_t k;
            for (k = 0; k < L2_N; k++)
                c->p[k] = a[2u + k];
            ui.force = 1;
        }
        ed_b(5u);
        ed_b(rc);
        return 1;
    }
    if (op == 6u) {
        if (n < 2u || a[1] >= NTRK) {
            ed_b(6u);
            ed_b(127u);
            return 1;
        }
        {
            const cext_cfg_t *c = &cext_cfg[a[1]];
            const cext_st_t *st = &cext_st[a[1]];
            ed_b(6u);
            ed_b(a[1]);
            ed_b(c->src);
            ed_b(c->ext);
            ed_b((uint32_t)((int32_t)c->oct + 2));
            ed_b(c->mode);
            ed_b(st->nactive);
            ed_b(st->nactive > 0u ? st->active[0] : 0u);
            ed_b(st->nactive > 1u ? st->active[1] : 0u);
            ed_b(st->nactive > 2u ? st->active[2] : 0u);
        }
        return 1;
    }
    if (op == 7u) {
        uint32_t rc = (n < 6u || a[1] >= NTRK || a[2] > NTRK || a[3] > 2u || a[4] > 4u || a[5] > 1u) ? 1u : 0u;
        if (!rc) {
            cext_cfg_t *c = &cext_cfg[a[1]];
            c->src = a[2];
            c->ext = a[3];
            c->oct = (int8_t)((int32_t)a[4] - 2);
            c->mode = a[5];
            cext_sync_follower(a[1]);
            ui.force = 1;
        }
        ed_b(7u);
        ed_b(rc);
        return 1;
    }
    if (op == 8u) {
        if (n < 2u || a[1] >= NTRK) {
            ed_b(8u);
            ed_b(127u);
            return 1;
        }
        {
            uint32_t ti = a[1];
            ed_b(8u);
            ed_b(ti);
            ed_b(cap.state[ti]);
            ed_b(cap.len_idx[ti]);
            ed_b(cap.quant[ti]);
            ed_b(cap.rn[ti] > 127u ? 127u : cap.rn[ti]);
            ed_b(cap.ln[ti] > 127u ? 127u : cap.ln[ti]);
        }
        return 1;
    }
    if (op == 9u) {
        uint32_t ti = n >= 2u ? a[1] : 255u;
        uint32_t sub = n >= 3u ? a[2] : 255u;
        uint32_t val = n >= 4u ? a[3] : 0u;
        uint32_t rc = (ti >= NTRK || sub > 4u) ? 1u : 0u;
        if (!rc) {
            switch (sub) {
            case 0u:
                if (!cap_rec(ti))
                    rc = 2u;
                break;
            case 1u:
                cap_toggle(ti);
                break;
            case 2u:
                cap_wipe(ti);
                break;
            case 3u:
                if (val > 5u) rc = 1u;
                else cap.len_idx[ti] = (uint8_t)val;
                break;
            default:
                if (val > 5u) rc = 1u;
                else cap_set_quant(ti, val);
                break;
            }
            ui.force = 1;
        }
        ed_b(9u);
        ed_b(rc);
        ed_b(ti < NTRK ? cap.state[ti] : 0u);
        ed_b(ti < NTRK ? (cap.ln[ti] > 127u ? 127u : cap.ln[ti]) : 0u);
        return 1;
    }
    if (op == 10u) {
        uint32_t ti = n >= 2u ? a[1] : 255u;
        uint32_t ei = n >= 3u ? a[2] : 255u;
        if (ei < NENGINES)
            ei = ul_engine_resolve_alias((uint8_t)ei);
        uint32_t rc = (ti >= NTRK || ei >= NENGINES || !eng_ok(ei)) ? 1u : 0u;
        if (!rc)
            preset_load_init_of(&trk[ti], ei);
        ed_b(10u);
        ed_b(rc);
        ed_b(ti < NTRK ? ti : 0u);
        ed_b(ei < NENGINES ? ei : 0u);
        return 1;
    }
    if (op == 11u) {
        uint32_t ei = n >= 2u ? a[1] : 255u;
        if (ei >= NENGINES || !eng_ok(ei)) {
            ed_b(11u);
            ed_b(127u);
            return 1;
        }
        {
            const engine_t *en = ENGINES[ei];
            const char *ab = eng_abbr(en->name);
            const char *cs = ei < NELEM(PRESET_CAT) && PRESET_CAT[ei] ? PRESET_CAT[ei] : "";
            uint32_t alen = str_len(ab), clen = str_len(cs);
            uint32_t cat_ok = (clen >= en->npresets) ? 1u : 0u;
            uint32_t init_cnt = 0u, r;
            for (r = 0; r < NENG_SHOWN; r++) {
                uint32_t e2 = eng_vis(r);
                init_cnt += eng_init_extra(e2) + (eng_has_native_init(e2) ? 1u : 0u);
            }
            ed_b(11u);
            ed_b(ei);
            ed_b(en->npresets > 127u ? 127u : en->npresets);
            ed_b(alen > 127u ? 127u : alen);
            ed_b(cat_ok);
            ed_b(init_cnt > 127u ? 127u : init_cnt);
        }
        return 1;
    }
    if (op == 12u) {
        parts_normalize();
        ed_b(12u);
        ed_b((uint32_t)parts_mode());
        ed_b((uint32_t)(clamp(song.g[G_INFO], -36, 36) + 36));
        ed_b(parts_off_mask() & 0x7Fu);
        ed_b(parts_lyr_mask() & 0x7Fu);
        ed_b(parts_spl_lo() & 0x7Fu);
        ed_b(parts_spl_hi() & 0x7Fu);
        return 1;
    }
    if (op == 13u) {
        uint32_t all7 = parts_all_mask() & 0x7Fu;
        uint32_t rc = (n < 7u || a[1] >= PT_N || a[2] > 72u || a[3] > all7 ||
                       parts_popN(a[3]) >= NTRK || a[4] > all7 || a[5] > all7 || a[6] > all7) ? 1u : 0u;
        if (!rc) {
            uint32_t prev_off = parts_off_mask(), ti;
            song.g[G_SYNC] = (int16_t)a[1];
            song.g[G_INFO] = (int16_t)((int32_t)a[2] - 36);
            parts_write(a[3], a[4], a[5], a[6]);
            for (ti = 0; ti < NTRK; ti++)
                if (((a[3] >> ti) & 1u) && !((prev_off >> ti) & 1u))
                    part_silence_track(ti);
            ui.force = 1;
        }
        ed_b(13u);
        ed_b(rc);
        return 1;
    }
    if (op == 14u) {
        ed_b(14u);
        ed_b(ul_curve_pro ? 1u : 0u);
        return 1;
    }
    if (op == 15u) {
        uint32_t rc = (n < 2u || a[1] > 1u) ? 1u : 0u;
        if (!rc) {
            ui_ul_prefs = (uint8_t)(a[1] ? (ui_ul_prefs & ~UL_PREF_STOCK) : (ui_ul_prefs | UL_PREF_STOCK));
            ul_curve_pro = a[1];
            ui.force = 1;
        }
        ed_b(15u);
        ed_b(rc);
        return 1;
    }
    if (op == 16u) {
        uint32_t k;
        ed_b(16u);
        ed_b(fs1.ready);
        ed_b(fs1.available);
        ed_b(fs1.job);
        ed_b(fs1.kind);
        for (k = 0; k < FS1_KIND_N; k++)
            ed_b(fs1.count[k] > 127u ? 127u : fs1.count[k]);
        return 1;
    }
    if (op == 17u) {
        char nm[FS1_NAME_LEN];
        uint32_t j = 0;
        if (n >= 2u && a[1] < FS1_KIND_N) {
            for (j = 0; j + 2u < n && j < FS1_NAME_LEN - 1u; j++)
                nm[j] = (char)a[j + 2u];
            nm[j] = 0;
            {
                int rc = fs1_save_named(a[1], j ? nm : 0);
                ed_b(17u);
                ed_b(rc > 0 ? 0u : 1u);
                return 1;
            }
        }
        ed_b(17u);
        ed_b(2u);
        return 1;
    }
    if (op == 18u) {
        char nm[FS1_NAME_LEN];
        uint32_t j = 0;
        if (n >= 3u && a[1] < FS1_KIND_N) {
            for (j = 0; j + 2u < n && j < FS1_NAME_LEN - 1u; j++)
                nm[j] = (char)a[j + 2u];
            nm[j] = 0;
            {
                int rc = fs1_start_read(a[1], nm, fs1_on_read_done);
                ed_b(18u);
                ed_b(rc > 0 ? 0u : 1u);
                return 1;
            }
        }
        ed_b(18u);
        ed_b(2u);
        return 1;
    }
    if (op == 19u) {
        uint32_t k = (n >= 2u && a[1] < FS1_KIND_N) ? a[1] : fs1.kind;
        int rc = fs1_start_list(k);
        ed_b(19u);
        ed_b(rc > 0 ? 0u : 1u);
        ed_b(fs1.count[k]);
        return 1;
    }
    if (op == 20u) {
        uint32_t ti = (n >= 2u ? a[1] : song.sel) % NTRK;
        ul_ins2_cfg_t *c2 = &ul_ext.ins2[ti];
        if (n >= 7u) {
            c2->type = a[2] < IT_N ? a[2] : 0u;
            c2->a = a[3] <= 127u ? a[3] : 127u;
            c2->b = a[4] <= 127u ? a[4] : 127u;
            c2->c = a[5] <= 127u ? a[5] : 127u;
            c2->mix = a[6] <= 127u ? a[6] : 127u;
            ui.force = 1;
        }
        ed_b(20u);
        ed_b(ti);
        ed_b(c2->type);
        ed_b(c2->a);
        ed_b(c2->b);
        ed_b(c2->c);
        ed_b(c2->mix);
        return 1;
    }
    if (op == 21u) {
        if (n >= 2u) {
            uint32_t off = a[1] != 0u;
            ui_ul_prefs = (uint8_t)(off ? (ui_ul_prefs | UL_PREF_FX_OFF) : (ui_ul_prefs & ~UL_PREF_FX_OFF));
            fx_all_off = (uint8_t)off;
            ui.force = 1;
        }
        ed_b(21u);
        ed_b(fx_all_off ? 1u : 0u);
        return 1;
    }
    if (op == 22u) {
        uint32_t sub = n >= 2u ? a[1] : 0u;
        if (sub == 1u && n >= 5u) {
            uint32_t b = (uint32_t)a[2] | ((uint32_t)a[3] << 7);
            uint32_t pos = a[4] <= 100u ? a[4] : 100u;
            mph_set(b, pos);
            ui.force = 1;
        } else if (sub == 2u && n >= 3u) {
            ui.mph_amt = (uint8_t)clamp((int32_t)a[2], 1, 127);
            mph_mutate();
            ui.force = 1;
        }
        ed_b(22u);
        ed_b(ui.mph_b & 0x7Fu);
        ed_b(ui.mph_b >> 7);
        ed_b(ui.mph_pos);
        ed_b(ui.mph_amt ? ui.mph_amt : 40u);
        return 1;
    }
    if (op == 23u) {
        uint32_t ti = (n >= 2u ? a[1] : song.sel) % NTRK;
        if (n >= 5u) {
            ul_ext.cmem[ti][0] = a[2] < 32u ? a[2] : 31u;
            ul_ext.cmem[ti][1] = a[3] < 32u ? a[3] : 31u;
            ul_ext.cmem[ti][2] = a[4] < 32u ? a[4] : 31u;
            if (n >= 6u && a[5])
                trk[ti].p[P_CHRD] = CH_MEM;
            ui.force = 1;
        }
        ed_b(23u);
        ed_b(ti);
        ed_b(ul_ext.cmem[ti][0]);
        ed_b(ul_ext.cmem[ti][1]);
        ed_b(ul_ext.cmem[ti][2]);
        ed_b((uint32_t)trk[ti].p[P_CHRD]);
        return 1;
    }
    if (op == 24u) {
        uint32_t i, h = 2166136261u, nz = 0;
        if (n >= 2u) {
            ui_ul_g3d = a[1] < 13u ? a[1] : 0u;
            ui.force = 1;
        }
        if (ui_ul_g3d) {
            uint32_t k = g3_kind();
            cv_begin(240, graph_h(), T_BG);
            cv_rrect(3, 0, 234, graph_h(), 5, T_SURF, T_BG);
            cv_bg = T_SURF;
            if (k && k != G3_TRACKS)
                g3_draw(k);
            for (i = 0; i < 240u * (uint32_t)graph_h(); i++) {
                uint16_t px = cv_px[i];
                if (px != swap16(T_SURF) && px != swap16(T_BG))
                    nz++;
                h = (h ^ px) * 16777619u;
            }
        }
        ed_b(24u);
        ed_b(ui_ul_g3d);
        ed_b(g3_kind());
        ed_b(g3_style());
        ed_b(nz ? 1u : 0u);
        ed_b(h & 0x7Fu);
        ed_b((h >> 7) & 0x7Fu);
        ed_b((h >> 14) & 0x7Fu);
        ed_b((h >> 21) & 0x7Fu);
        return 1;
    }
    if (op == 25u) { /* GET/SET DUELL Voice Chain: [25, subop(0=get,1=set), trk, sub_lvl, sub_w, sub_oct, sub_harm, f2_ty, f2_cut, f2_res, f2_drv, f2_rte, f2_bld+64, f2_lnk, f2_env+64, f2_ktr, drift, trim+64, cyc_m, cyc_r, cyc_f, cyc_c+64, cyc_s] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_duell_trk_t *d = &ul_ext.duell[ti];
        if (sub == 1u && n >= 23u) {
            d->sub_lvl = a[3] & 127u;
            d->sub_wave = a[4] & 3u;
            d->sub_oct = a[5] <= 2u ? a[5] : 2u;
            d->sub_harm = a[6] & 127u;
            d->f2_type = a[7] < F2_N ? a[7] : 0u;
            duell_f2_cut_set(d, (int32_t)(a[8] & 127u));
            d->f2_res = a[9] & 127u;
            d->f2_drv = a[10] & 127u;
            d->f2_route = a[11] & 1u;
            d->f2_blend = (int8_t)(clamp((int32_t)a[12] - 64, -64, 63) - 63);
            d->f2_link = (uint8_t)(a[13] % F2L_N);
            d->f2_env = (int8_t)clamp((int32_t)a[14] - 64, -64, 63);
            d->f2_ktrk = a[15] & 127u;
            d->drift = a[16] & 127u;
            duell_trim_set(d, (int32_t)(a[17] & 127u));
            d->cyc_mode = a[18] & 1u;
            duell_cyc_rise_set(d, (int32_t)(a[19] & 127u));
            duell_cyc_fall_set(d, (int32_t)(a[20] & 127u));
            d->cyc_curve = (int8_t)clamp((int32_t)a[21] - 64, -64, 63);
            d->cyc_sync = a[22] & 1u;
            ui.force = 1;
        }
        ed_b(25u);
        ed_b(ti);
        ed_b(d->sub_lvl); ed_b(d->sub_wave); ed_b(d->sub_oct); ed_b(d->sub_harm);
        ed_b(d->f2_type); ed_b((uint32_t)duell_f2_cut_get(d)); ed_b(d->f2_res); ed_b(d->f2_drv);
        ed_b(d->f2_route); ed_b((uint32_t)(63 + (int32_t)d->f2_blend + 64)); ed_b(d->f2_link); ed_b((uint32_t)((int32_t)d->f2_env + 64));
        ed_b(d->f2_ktrk); ed_b(d->drift); ed_b((uint32_t)duell_trim_get(d));
        ed_b(d->cyc_mode); ed_b((uint32_t)duell_cyc_rise_get(d)); ed_b((uint32_t)duell_cyc_fall_get(d));
        ed_b((uint32_t)((int32_t)d->cyc_curve + 64)); ed_b(d->cyc_sync);
        return 1;
    }
    if (op == 26u) { /* GET/SET DUELL FX/Perf: [26, sub(0=get,1=set), bbd_on, bbd_hiss, rev_lc, warm, bmono, dk_src, dk_ch, dk_not, dly_ev, xfade, duel, wild] */
        if (n >= 2u && a[1] == 1u && n >= 14u) {
            ul_ext.bbd_on = a[2] & 1u;
            ul_ext.bbd_hiss = a[3] & 1u;
            ul_ext.rev_locut = a[4] & 127u;
            ul_ext.warm_amt = a[5] <= 100u ? a[5] : 100u;
            ul_ext.bass_mono = a[6] <= 100u ? a[6] : 100u;
            ul_ext.duck_src = a[7] & 3u;
            ul_ext.duck_ch = a[8] <= 16u ? a[8] : 16u;
            ul_ext.duck_note = a[9] <= 128u ? a[9] : 128u;
            ul_ext.dly_ev = a[10] <= 2u ? a[10] : 2u;
            ul_ext.lyr_xfade = a[11] <= 100u ? a[11] : 100u;
            ul_ext.parts_duel = a[12] & 1u;
            ul_ext.mph_wild = a[13] & 1u;
            ui.force = 1;
        }
        ed_b(26u);
        ed_b(ul_ext.bbd_on); ed_b(ul_ext.bbd_hiss); ed_b(ul_ext.rev_locut); ed_b(ul_ext.warm_amt);
        ed_b(ul_ext.bass_mono); ed_b(ul_ext.duck_src); ed_b(ul_ext.duck_ch); ed_b(ul_ext.duck_note);
        ed_b(ul_ext.dly_ev); ed_b(ul_ext.lyr_xfade); ed_b(ul_ext.parts_duel); ed_b(ul_ext.mph_wild);
        return 1;
    }
    if (op == 27u) { /* GET/SET DUELL 8 Macros: [27, sub(0=get,1=set,2=reset), trk, lo0..4, hi0..4 (, lo5..7, hi5..7)] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        uint32_t k, hi = 0, hi2 = 0;
        if (sub == 1u && n >= 9u) {
            uint32_t hm = a[8];
            for (k = 0; k < 5u; k++) {
                int32_t u = (int32_t)(a[3u + k] & 0x7Fu) | (int32_t)(((hm >> k) & 1u) << 7);
                ul_mac_v[ti][k] = (int8_t)clamp(u - 100, -100, 100);
            }
            if (n >= 13u) {
                uint32_t hm2 = a[12];
                for (k = 0; k < 3u; k++) {
                    int32_t u = (int32_t)(a[9u + k] & 0x7Fu) | (int32_t)(((hm2 >> k) & 1u) << 7);
                    ul_mac_v[ti][5u + k] = (int8_t)clamp(u - 100, -100, 100);
                }
            }
            ui.force = 1;
        } else if (sub == 2u) {
            ul_duell_reset_macros(ti);
            ui.force = 1;
        }
        ed_b(27u);
        ed_b(ti);
        for (k = 0; k < 5u; k++) {
            uint32_t u = (uint32_t)((int32_t)ul_mac_v[ti][k] + 100);
            ed_b(u & 0x7Fu);
            if (u & 0x80u) hi |= 1u << k;
        }
        ed_b(hi);
        for (k = 0; k < 3u; k++) {
            uint32_t u = (uint32_t)((int32_t)ul_mac_v[ti][5u + k] + 100);
            ed_b(u & 0x7Fu);
            if (u & 0x80u) hi2 |= 1u << k;
        }
        ed_b(hi2);
        return 1;
    }
    if (op == 28u) { /* STOP ALL FX Tail Flush trigger [28] -> [28, 1] */
        fx_flush_req = 1u;
        ul_lmid_stop();
        transport_req = 2u;
        ed_b(28u);
        ed_b(1u);
        return 1;
    }
    if (op == 29u) { /* DWAVE user harmonic wavetable inspect/load: [29, sub(0=get,1=set_harm), slot(0..2), harm0..15] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t slot = (n >= 3u ? a[2] : 0u) % DWV_NU;
        if (sub == 1u && n >= 19u) {
            dwv_wt_obj_t obj;
            uint32_t f, i;
            memset(&obj, 0, sizeof obj);
            obj.ver = DWV_WT_VER;
            obj.nf = DWV_F;
            obj.nh = DWV_H;
            str_cpy(obj.name, "USRWT", sizeof obj.name);
            for (f = 0; f < DWV_F; f++)
                for (i = 0; i < 16u; i++)
                    obj.amp[f * DWV_H + i] = (uint8_t)clamp((int32_t)(a[3u + i] & 127u) * 2, 0, 255);
            dwv_set_user_wt(slot, (const uint8_t *)&obj, (uint32_t)sizeof obj);
        }
        ed_b(29u);
        ed_b(slot);
        ed_b((dwv_used >> slot) & 1u);
        ed_b(DWV_NTF + DWV_NU);
        return 1;
    }
    if (op == 30u) { /* GET/SET FuMi-1 Global Tuning: [30, sub(0=get,1=set), temper(0..3), depth_lo7, depth_hi1, a4_hz-430, u0+50..u11+50] */
        uint32_t sub = n >= 2u ? a[1] : 0u, k;
        if (sub == 1u && n >= 6u) {
            ul_ext.fumi_temper = (uint8_t)(a[2] % FUMI_TN_N);
            fumi_depth_set((int32_t)(a[3] & 127u) | ((int32_t)(a[4] & 1u) << 7));
            fumi_a4_set(430 + clamp((int32_t)(a[5] & 127u), 0, 15));
            for (k = 0; k < 12u && 6u + k < n; k++)
                ul_ext.fumi_user_cents[k] = (int8_t)clamp((int32_t)(a[6u + k] & 127u) - 50, -50, 50);
            ui.force = 1;
        }
        int32_t dp = fumi_depth_pct();
        ed_b(30u);
        ed_b(ul_ext.fumi_temper % FUMI_TN_N);
        ed_b((uint32_t)dp & 127u);
        ed_b(((uint32_t)dp >> 7) & 1u);
        ed_b((uint32_t)(fumi_a4_hz() - 430));
        for (k = 0; k < 12u; k++)
            ed_b((uint32_t)(clamp((int32_t)ul_ext.fumi_user_cents[k] + 50, 0, 100)));
        return 1;
    }
    if (op == 31u) { /* GET/SET FuMi-1 Per-Track Art/Trill: [31, sub(0=get,1=set), trk, yoin, hikiiro, atooshi, oshide, b_tgt, b_time_ms/2-10, pair, ta, jit, oro] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t trk_i = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_fumi_trk_t *ft = &ul_ext.fumi[trk_i];
        if (sub == 1u && n >= 13u) {
            ft->yoin = (uint8_t)clamp((int32_t)(a[3] & 127u), 0, 100);
            ft->hikiiro = (uint8_t)clamp((int32_t)(a[4] & 127u), 0, 100);
            ft->atooshi = (uint8_t)clamp((int32_t)(a[5] & 127u), 0, 100);
            ft->oshide = (uint8_t)clamp((int32_t)(a[6] & 127u), 0, 127);
            ft->bend_tgt = (uint8_t)(a[7] % FUMI_BT_N);
            int32_t bms = clamp((int32_t)(a[8] & 127u) * 2 + 20, 20, 274);
            ft->bend_time = (bms == 90) ? 0u : (uint8_t)((bms - 20) / 2);
            ft->pair_gap = (uint8_t)clamp((int32_t)(a[9] & 127u), 30, 50);
            ft->ta_lvl = (uint8_t)clamp((int32_t)(a[10] & 127u), 30, 100);
            ft->jitter = (uint8_t)(clamp((int32_t)(a[11] & 127u), 0, 20) + 1);
            ft->oro_len = (uint8_t)(a[12] % FUMI_ORO_N);
            ui.force = 1;
        }
        ed_b(31u);
        ed_b(trk_i);
        ed_b(ft->yoin);
        ed_b(ft->hikiiro);
        ed_b(ft->atooshi);
        ed_b(ft->oshide);
        ed_b(ft->bend_tgt % FUMI_BT_N);
        ed_b((uint32_t)((fumi_bend_time_ms(ft) - 20) / 2));
        ed_b((uint32_t)fumi_pair_gap(ft));
        ed_b((uint32_t)fumi_ta_lvl(ft));
        ed_b((uint32_t)fumi_jitter_pct(ft));
        ed_b(ft->oro_len % FUMI_ORO_N);
        return 1;
    }
    if (op == 32u) { /* Trigger FuMi-1 Sprung Hermite S-Curve Bend: [32, trk, dir_up(0/1), down(0/1), flick(0/1)] */
        uint32_t trk_i = (n >= 2u ? a[1] : song.sel) % NTRK;
        int dir_up = n >= 3u ? (a[2] != 0u) : 1;
        int down = n >= 4u ? (a[3] != 0u) : 1;
        int flick = n >= 5u ? (a[4] != 0u) : 0;
        fumi_bend_trigger(trk_i, dir_up, down, flick);
        ed_b(32u);
        ed_b(trk_i);
        ed_b((uint32_t)dir_up);
        ed_b((uint32_t)down);
        ed_b((uint32_t)flick);
        return 1;
    }
    if (op == 33u) { /* GET/SET Skiff Step Ext: [33, sub, trk, step_lo7, step_hi3, ties, flam, nudge64+32, dir, rec_feel] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t trk_i = (n >= 3u ? a[2] : song.sel) % NTRK;
        uint32_t st_i = (n >= 5u ? ((uint32_t)(a[3] & 127u) | ((uint32_t)(a[4] & 7u) << 7)) : ui.cursor) % NSTEP;
        step_t *s = &trk[trk_i].step[st_i];
        if (sub == 1u && n >= 8u) {
            sk_step_set_ties(trk_i, st_i, a[5] & 15u);
            sk_step_set_flam(trk_i, st_i, a[6] != 0u);
            sk_step_set_nudge64(trk_i, st_i, s, (int32_t)(a[7] & 63u) - 32);
            if (n >= 9u) ul_ext.sk[trk_i].dir = (uint8_t)(a[8] % DIR_N);
            if (n >= 10u) ul_ext.sk_rec_feel = a[9] != 0u;
            ui.force = 1;
        }
        int32_t n64 = sk_step_nudge64(trk_i, st_i, s);
        ed_b(33u);
        ed_b(trk_i);
        ed_b(st_i & 127u);
        ed_b((st_i >> 7) & 7u);
        ed_b((uint32_t)sk_step[trk_i][st_i] & SK_TIE_MASK);
        ed_b(sk_step_flam(trk_i, st_i));
        ed_b((uint32_t)(n64 + 32) & 63u);
        ed_b(ul_ext.sk[trk_i].dir % DIR_N);
        ed_b(ul_ext.sk_rec_feel != 0u);
        ed_b(trk[trk_i].seq_idx & 127u);
        ed_b((trk[trk_i].seq_idx >> 7) & 3u);
        return 1;
    }
    if (op == 34u) { /* GET/SET Skiff Track Cfg: [34, sub, trk, dir, strum, strum_dir, fol_src, fol_map, fol_root+12, eg2_a..r, thr_ret] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t trk_i = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_skiff_trk_t *sk = &ul_ext.sk[trk_i];
        if (sub == 1u && n >= 14u) {
            sk->dir = (uint8_t)(a[3] % DIR_N);
            sk->strum = (uint8_t)clamp((int32_t)(a[4] & 127u), 0, 100);
            sk->strum_dir = (uint8_t)(a[5] % STRUM_N);
            sk->fol_src = (uint8_t)(a[6] <= NTRK ? a[6] : 0u);
            sk->fol_map = (uint8_t)(a[7] % FOL_N);
            sk->fol_root = (int8_t)clamp((int32_t)(a[8] & 127u) - 12, -12, 12);
            sk->eg2_atk = (uint8_t)(a[9] & 127u);
            sk->eg2_dec = (uint8_t)(a[10] & 127u);
            sk->eg2_sus = (uint8_t)(a[11] & 127u);
            sk->eg2_rel = (uint8_t)(a[12] & 127u);
            sk->thr_ret = (uint8_t)(a[13] % THR_N);
            ui.force = 1;
        }
        ed_b(34u);
        ed_b(trk_i);
        ed_b(sk->dir % DIR_N);
        ed_b(sk->strum);
        ed_b(sk->strum_dir % STRUM_N);
        ed_b(sk->fol_src);
        ed_b(sk->fol_map % FOL_N);
        ed_b((uint32_t)((int32_t)sk->fol_root + 12));
        ed_b(sk->eg2_atk);
        ed_b(sk->eg2_dec);
        ed_b(sk->eg2_sus);
        ed_b(sk->eg2_rel);
        ed_b(sk->thr_ret % THR_N);
        return 1;
    }
    if (op == 35u) { /* GET/SET Drum Lane Mix: [35, sub, trk, lane, pan+63, tune+24, decay+64, usr_role (, choke_grp)] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t trk_i = (n >= 3u ? a[2] : song.sel) % NTRK;
        uint32_t ln = (n >= 4u ? a[3] : 0u) & 7u;
        ul_skiff_trk_t *sk = &ul_ext.sk[trk_i];
        if (sub == 1u && n >= 8u) {
            sk->dlane_pan[ln] = (int8_t)clamp((int32_t)(a[4] & 127u) - 63, -63, 63);
            sk->dlane_tune[ln] = (int8_t)clamp((int32_t)(a[5] & 127u) - 24, -24, 24);
            sk->dlane_decay[ln] = (int8_t)clamp((int32_t)(a[6] & 127u) - 64, -64, 63);
            ul_ext.sk_usr_kit[ln] = (uint8_t)(a[7] <= DVT_COUNT ? a[7] : 0u);
            if (n >= 9u)
                sk->dlane_choke[ln] = (uint8_t)(a[8] <= 4u ? a[8] : 0u);
            ui.force = 1;
        }
        ed_b(35u);
        ed_b(trk_i);
        ed_b(ln);
        ed_b((uint32_t)((int32_t)sk->dlane_pan[ln] + 63));
        ed_b((uint32_t)((int32_t)sk->dlane_tune[ln] + 24));
        ed_b((uint32_t)((int32_t)sk->dlane_decay[ln] + 64));
        ed_b(ul_ext.sk_usr_kit[ln]);
        ed_b(sk->dlane_choke[ln] & 7u);
        return 1;
    }
    if (op == 36u) { /* FREE TAKE: [36, act(0=inspect,1=push,2=analyze,3=commit,4=clear), ...] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        if (act == 4u) {
            sk_take_clear();
        } else if (act == 1u && n >= 8u) {
            uint32_t ti = a[2] % NTRK, nt = a[3] & 127u, vl = a[4] & 127u, on = a[5] != 0u;
            uint32_t dt_ms = ((uint32_t)(a[6] & 127u) << 7) | (a[7] & 127u);
            sk_take_samp_acc += dt_ms * 441u / 10u;
            sk_take_record_ev(ti, nt, vl, on);
        } else if (act == 2u) {
            uint32_t bpm = 120u, bars = 1u; int32_t off = 0;
            sk_take_analyze(&bpm, &off, &bars);
        } else if (act == 3u && n >= 4u) {
            uint32_t ti = a[2] % NTRK;
            int keep_feel = a[3] != 0u;
            uint32_t bpm = sk_free_bpm ? sk_free_bpm : 120u, bars = sk_free_bars ? sk_free_bars : 1u;
            int32_t off = sk_free_off_samp;
            if (n >= 6u) bpm = ((uint32_t)(a[4] & 127u) << 7) | (a[5] & 127u);
            uint32_t wr = sk_take_commit(ti, bpm, off, bars, keep_feel);
            ed_b(36u); ed_b(wr & 127u); ed_b(bpm & 127u); ed_b((bpm >> 7) & 3u);
            ed_b((uint32_t)trk[ti].p[P_SLEN] & 127u); ed_b(((uint32_t)trk[ti].p[P_SLEN] >> 7) & 15u);
            return 1;
        }
        ed_b(36u);
        ed_b(sk_take_cnt & 127u);
        ed_b(sk_free_bpm & 127u);
        ed_b((sk_free_bpm >> 7) & 3u);
        ed_b(sk_free_bars & 127u);
        return 1;
    }
    if (op == 37u)
        return ed_crv_op37_perf(a, n);
    if (op == 38u) { /* SONG SND override: [38, sub, row, trk, on, eng, preset, global_on] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t row = (n >= 3u ? a[2] : 0u) % CHAIN_ROWS;
        uint32_t trk_i = (n >= 4u ? a[3] : 0u) % NTRK;
        sk_song_snd_t *ss = &sk_song_snd[row][trk_i];
        if (sub == 1u && n >= 8u) {
            ss->on = a[4] != 0u;
            ss->engine = ul_engine_resolve_alias((uint8_t)(a[5] % NENGINES));
            ss->preset = a[6] & 127u;
            ul_ext.sk_song_snd_on = a[7] != 0u;
            ui.force = 1;
        }
        ed_b(38u);
        ed_b(row);
        ed_b(trk_i);
        ed_b(ss->on);
        ed_b(ss->engine);
        ed_b(ss->preset);
        ed_b(ul_ext.sk_song_snd_on != 0u);
        return 1;
    }
    if (op == 39u) { /* Palette / Theme / Notes span helper: [39, act(0=info,1=set_pal,2=resize_span), ...] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        if (act == 1u && n >= 3u) {
            palette_choose(a[2] % NPALETTES);
            ui.force = 1;
        } else if (act == 2u && n >= 8u) {
            uint32_t ti = a[2] % NTRK;
            uint32_t st = ((uint32_t)(a[3] & 127u) | ((uint32_t)(a[4] & 7u) << 7)) % NSTEP;
            uint32_t olen = a[5] & 127u, nlen = a[6] & 127u;
            uint8_t nt = a[7] & 127u;
            sk_notes_resize_span(ti, st, olen, nlen, nt);
            ui.force = 1;
        }
        ed_b(39u);
        ed_b(NPALETTES);
        ed_b(palette_cur() & 127u);
        ed_b(ux.skiff);
        ed_b(ux.crypt);
        ed_b(ux.neon);
        ed_b(ux.quark);
        ed_b((uint32_t)(T_TRK(0) & 127u));
        ed_b((uint32_t)(T_TRK(1) & 127u));
        ed_b((uint32_t)(T_TRK(2) & 127u));
        ed_b((uint32_t)(T_TRK(3) & 127u));
        return 1;
    }
    if (op == 40u) { /* Tessera Generator: [40, trk, act(0=info,1=set_mode,2=set_seed,3=set_p), v0, v1, v2] */
        uint32_t ti = (n >= 2u ? a[1] : 0u) % NTRK, act = n >= 3u ? a[2] : 0u;
        ts_trk_cfg_t *tc = &ts_cfg.trk[ti];
        ts_ensure_defaults();
        if (act == 1u && n >= 4u) { tc->mode = (uint8_t)(a[3] % TS_ENG_COUNT); ts_reset_track_seed(ti); ui.force = 1; }
        else if (act == 2u && n >= 5u) { uint32_t s = ((uint32_t)a[3] & 127u) | (((uint32_t)a[4] & 127u) << 7); tc->seed = (uint16_t)(s ? s : 1u); ts_reset_track_seed(ti); ui.force = 1; }
        else if (act == 3u && n >= 5u) {
            uint32_t f = a[3], v = a[4];
            if (f == 0u) tc->tur_len = (uint8_t)clamp(v, 1, 16);
            else if (f == 1u) tc->tur_prob = (uint8_t)clamp(v, 0, 100);
            else if (f == 2u) tc->euc_steps = (uint8_t)clamp(v, 1, 32);
            else if (f == 3u) tc->euc_pulses = (uint8_t)clamp(v, 0, 32);
            else if (f == 4u) tc->euc_rot = (uint8_t)clamp(v, 0, 31);
            else if (f == 5u) tc->mkv_leap = (uint8_t)clamp(v, 1, 7);
            else if (f == 6u) tc->mkv_dens = (uint8_t)clamp(v, 0, 100);
            else if (f == 7u) tc->mrp_pos = (uint8_t)clamp(v, 0, 100);
            else if (f == 8u) tc->grd_x = (uint8_t)clamp(v * 2u, 0, 255);
            else if (f == 9u) tc->grd_y = (uint8_t)clamp(v * 2u, 0, 255);
            else if (f == 10u) tc->grd_dens = (uint8_t)clamp(v, 0, 100);
            else if (f == 11u) tc->grd_toms = (uint8_t)clamp(v, 0, 100);
            else if (f == 12u) tc->bnc_balls = (uint8_t)clamp(v, 1, 5);
            else if (f == 13u) tc->ch_breath = (uint8_t)clamp(v, 0, 8);
            else if (f == 14u) tc->an_mode = (uint8_t)(v & 7u);
            else if (f == 15u) tc->an_vary = (uint8_t)clamp(v, 0, 100);
            ui.force = 1;
        }
        ed_b(40u); ed_b(ti); ed_b(tc->mode); ed_b(tc->seed & 127u); ed_b((tc->seed >> 7) & 127u);
        ed_b(tc->euc_steps & 127u); ed_b(tc->euc_pulses & 127u); ed_b(tc->tur_prob & 127u); ed_b(ts_run[ti].last_note & 127u);
        return 1;
    }
    if (op == 41u) { /* Tessera Print/Freeze to 1024 Steps: [41, trk, bars] */
        uint32_t ti = (n >= 2u ? a[1] : 0u) % NTRK, bars = n >= 3u ? clamp(a[2], 1, NSTEP / 16u) : 4u;
        uint32_t wr = ts_print_to_steps(ti, bars);
        ui.force = 1;
        ed_b(41u); ed_b(ti); ed_b(bars & 127u); ed_b(wr & 127u); ed_b((wr >> 7) & 127u);
        return 1;
    }
    if (op == 42u) { /* Tessera Step Evolve/Acc/Tweak/Dir: [42, trk, act(0=info,1=se,2=acc,3=tweak,4=dir_nl), v0, v1, v2] */
        uint32_t ti = (n >= 2u ? a[1] : 0u) % NTRK, act = n >= 3u ? a[2] : 0u;
        ts_trk_cfg_t *tc = &ts_cfg.trk[ti];
        if (act == 1u && n >= 6u) { tc->se_how = a[3] % TS_SEVO_N; tc->se_amount = (uint8_t)clamp(a[4], 0, 100); tc->se_lock = (uint8_t)clamp(a[5], 0, 100); }
        else if (act == 2u && n >= 7u) {
            uint32_t st = ((uint32_t)a[3] & 127u) | (((uint32_t)a[4] & 7u) << 7);
            if (st < NSTEP) ts_step_acc[ti][st] = (int8_t)((int32_t)clamp(a[5], 0, 24) - 12);
            tc->acc_lim = (uint8_t)clamp(a[6], 1, 14);
        } else if (act == 3u && n >= 7u) {
            tc->tw_shift = (int8_t)((int32_t)clamp(a[3], 0, 48) - 24);
            tc->tw_drop  = (uint8_t)clamp(a[4], 0, 100);
            tc->tw_logic = a[5] % TS_LOG_N;
            tc->tw_logic_src = (uint8_t)clamp(a[6], 0, NTRK);
        } else if (act == 4u && n >= 6u) {
            tc->seq_dir = a[3] % TS_DIR_N;
            tc->nl_mode = a[4] % TS_NL_N;
            tc->sd_gravity = (uint8_t)clamp(a[5], 0, 100);
        }
        ed_b(42u); ed_b(ti); ed_b(tc->seq_dir); ed_b(tc->se_how); ed_b(tc->se_amount & 127u);
        ed_b(tc->acc_lim & 127u); ed_b((uint32_t)(tc->tw_shift + 24) & 127u); ed_b(tc->tw_logic);
        return 1;
    }
    if (op == 43u) { /* Tessera Modular Cord: [43, idx, act(0=info,1=set), on, src, src_trk, dst, dst_trk, kind, amt+100(hi/lo), off+100] */
        uint32_t ci = (n >= 2u ? a[1] : 0u) % TS_CORD_LIVE, act = n >= 3u ? a[2] : 0u;
        ts_cord_t *cd = &ts_cfg.cords[ci];
        if (act == 1u && n >= 11u) {
            cd->on = a[3] != 0u;
            cd->src = a[4] % TS_CS_N;
            cd->src_trk = a[5] % NTRK;
            cd->dst = a[6] % TS_CD_N;
            cd->dst_trk = a[7] % NTRK;
            cd->kind = a[8] % TS_CK_N;
            cd->amt = (int8_t)((int32_t)a[9] - 64);
            cd->off = (int8_t)((int32_t)a[10] - 64);
            if (n >= 12u) cd->scale_mode = a[11] != 0u;
            ui.force = 1;
        }
        ed_b(43u); ed_b(ci); ed_b(cd->on); ed_b(cd->src); ed_b(cd->src_trk); ed_b(cd->dst); ed_b(cd->dst_trk);
        ed_b(cd->kind); ed_b((uint32_t)(cd->amt + 64) & 127u); ed_b((uint32_t)(ts_rt.cord_out[ci] / 258 + 128) & 127u);
        return 1;
    }
    if (op == 44u) { /* Tessera Organic + Bus: [44, trk, act(0=info,1=set), spd, rate, bus0_m, bus0_lag, bus1_m, bus1_lag] */
        uint32_t ti = (n >= 2u ? a[1] : 0u) % NTRK, act = n >= 3u ? a[2] : 0u;
        if (act == 1u && n >= 9u) {
            ts_cfg.trk[ti].org_speed = (uint8_t)clamp(a[3], 1, 100);
            ts_cfg.trk[ti].org_rate  = (uint8_t)clamp(a[4], 1, 100);
            ts_cfg.bus[0].mode = a[5] % TS_BUS_N; ts_cfg.bus[0].lag = (uint8_t)clamp(a[6], 0, 12);
            ts_cfg.bus[1].mode = a[7] % TS_BUS_N; ts_cfg.bus[1].lag = (uint8_t)clamp(a[8], 0, 12);
        }
        ed_b(44u); ed_b(ti);
        ed_b((uint32_t)(ts_organic_out(ti, 0u) / 516 + 64) & 127u);
        ed_b((uint32_t)(ts_organic_out(ti, 3u) / 516 + 64) & 127u);
        ed_b((uint32_t)(ts_rt.bus_val[0] / 516 + 64) & 127u);
        ed_b((uint32_t)(ts_rt.bus_val[1] / 516 + 64) & 127u);
        return 1;
    }
    if (op == 45u) { /* Tessera Long-Form (CHAIN/ENTRIES/ENERGY): [45, act, ch_form, phrase, wander, ent_amt, style, en_arc, en_rests] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        if (act == 1u && n >= 9u) {
            ts_cfg.lf.ch_form   = a[2] % TS_FORM_N;
            ts_cfg.lf.ch_phrase = a[3] % 3u;
            ts_cfg.lf.ch_wander = (uint8_t)clamp(a[4], 0, 100);
            ts_cfg.lf.ent_amt   = (uint8_t)clamp(a[5], 0, 100);
            ts_cfg.lf.ent_style = a[6] ? 1u : 0u;
            ts_cfg.lf.en_arc    = (uint8_t)clamp(a[7], 0, 100);
            ts_cfg.lf.en_rests  = (uint8_t)clamp(a[8], 0, 100);
        }
        ed_b(45u); ed_b(ts_cfg.lf.ch_form); ed_b(ts_cfg.lf.ent_amt); ed_b(ts_cfg.lf.en_arc);
        ed_b((uint32_t)(ts_rt.energy_q15 / 516 + 64) & 127u);
        return 1;
    }
    if (op == 46u) { /* Tessera PIECE Planner: [46, act, len_idx, shape, peak, cnt, end] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        if (act == 1u && n >= 7u) {
            ts_cfg.lf.pl_len_idx = (uint8_t)clamp(a[2], 0, 21);
            ts_cfg.lf.pl_shape   = a[3] % TS_PL_N;
            ts_cfg.lf.pl_peak    = (uint8_t)clamp(a[4], 10, 90);
            ts_cfg.lf.pl_cnt     = (uint8_t)clamp(a[5], 2, 8);
            ts_cfg.lf.pl_end     = a[6] % TS_END_N;
        }
        ed_b(46u); ed_b(ts_cfg.lf.pl_len_idx); ed_b(ts_cfg.lf.pl_shape); ed_b(ts_cfg.lf.pl_peak); ed_b(ts_cfg.lf.pl_end);
        return 1;
    }
    if (op == 47u) { /* Tessera GENERATE: [47, act(0=info,1=go,2=swap), style, seed_lo, seed_hi, var] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        if (act == 1u) {
            if (n >= 6u) {
                ts_cfg.lf.gen_style = a[2] % 15u;
                ts_cfg.lf.gen_seed  = (uint16_t)(((uint32_t)a[3] & 127u) | (((uint32_t)a[4] & 127u) << 7));
                ts_cfg.lf.gen_var   = (uint8_t)clamp(a[5], 5, 100);
            }
            ts_generate_piece();
            ui.force = 1;
        } else if (act == 2u) {
            ts_generate_swap();
            ui.force = 1;
        }
        ed_b(47u); ed_b(ts_cfg.lf.gen_style); ed_b(ts_gen_bak.valid); ed_b(ts_cfg.trk[0].mode); ed_b(ts_cfg.trk[1].mode);
        return 1;
    }
    if (op == 48u) { /* Tessera Microtonal Scales: [48, trk, act(0=info,1=set_scl,2=set_usr), scl, deg, c_lo, c_hi] */
        uint32_t ti = (n >= 2u ? a[1] : 0u) % NTRK, act = n >= 3u ? a[2] : 0u;
        if (act == 1u && n >= 4u) ts_cfg.trk[ti].micro_scl = (uint8_t)(a[3] % (TS_MICRO_COUNT + 2u));
        else if (act == 2u && n >= 6u) {
            uint32_t deg = a[4] % 12u;
            int32_t c10 = ((int32_t)a[5] - 64) * 20;
            ts_cfg.user_scale_c10[deg] = (int16_t)clamp(c10, -1000, 1000);
        }
        int32_t off0 = ts_micro_pitch_c10(ti, &trk[ti], 61u, 0);
        ed_b(48u); ed_b(ti); ed_b(ts_cfg.trk[ti].micro_scl & 127u); ed_b(TS_MICRO_COUNT & 127u);
        ed_b((uint32_t)(off0 / 10 + 64) & 127u);
        return 1;
    }
    if (op == 49u) { /* Tessera DX7 VMEM User Bank: [49, act(0=info,1=fill_slot_test/syx,2=select), trk, slot, alg] */
        uint32_t act = n >= 2u ? a[1] : 0u, ti = (n >= 3u ? a[2] : 0u) % NTRK, sl = (n >= 4u ? a[3] : 0u) & 31u;
        if (act == 1u && n >= 5u) {
            uint8_t vmem[128];
            uint32_t opi;
            memset(vmem, 0, sizeof vmem);
            for (opi = 0; opi < 6u; opi++) {
                uint8_t *o = &vmem[opi * 17u];
                o[0] = o[1] = o[2] = o[3] = 99u; /* R1..R4 */
                o[4] = o[5] = o[6] = 99u;        /* L1..L3 */
                o[8] = 39u; o[12] = 56u;
                o[14] = 95u;                     /* OL */
                o[15] = 2u;                      /* FC=1 ratio mode */
            }
            vmem[102] = vmem[103] = vmem[104] = vmem[105] = 99u;
            vmem[110u] = a[4] & 31u; /* ALG */
            vmem[117u] = 24u;        /* Transpose = 0 st */
            memcpy(ts_dx7_bank[sl], vmem, 128u);
            ts_dx7_used |= 1u << sl;
        } else if (act == 2u) {
            ts_dx7_sel[ti] = (uint8_t)(sl + 1u);
            fm6_load_dx7_user(ti, sl);
        }
        ed_b(49u); ed_b(ti); ed_b(ts_dx7_sel[ti]); ed_b(ts_dx7_used & 127u);
        return 1;
    }
    if (op == 50u) { /* Lote 01 24-Slot Super-Matrix: [50, act(0=get,1=set,2=clr_trk), trk, slot, src, dst, amt_abs, amt_neg, crv, pol, vca] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        uint32_t si = (n >= 4u ? a[3] : 0u) % UL_SMAT_SLOTS;
        ul_smod_slot_t *sl = &ul_smat[ti][si];
        if (act == 1u && n >= 11u) {
            int32_t ab = a[6] > 100u ? 100 : (int32_t)a[6];
            sl->src = a[4] < SM_SRC_N ? a[4] : 0u;
            sl->dst = a[5] < SM_DST_N ? a[5] : 0u;
            sl->amt = (int8_t)(a[7] ? -ab : ab);
            sl->curve = a[8] < SM_CRV_N ? a[8] : 0u;
            sl->pol = a[9] < SM_POL_N ? a[9] : 0u;
            sl->scale_vca = a[10] ? 1u : 0u;
            ul_smat_refresh_flags(ti);
            ui.force = 1;
        } else if (act == 2u) {
            memset(ul_smat[ti], 0, sizeof ul_smat[ti]);
            ul_smat_refresh_flags(ti);
            ui.force = 1;
        }
        int32_t av = sl->amt;
        uint32_t aneg = av < 0 ? 1u : 0u, aabs = (uint32_t)(av < 0 ? -av : av);
        uint32_t uo = (uint32_t)((int32_t)ul_smat_out[ti][si] + 32768);
        ed_b(50u); ed_b(ti); ed_b(si); ed_b(sl->src); ed_b(sl->dst);
        ed_b(aabs & 127u); ed_b(aneg); ed_b(sl->curve); ed_b(sl->pol); ed_b(sl->scale_vca);
        ed_b(ul_smat_has[ti] & 127u);
        ed_b(uo & 127u); ed_b((uo >> 7) & 127u); ed_b((uo >> 14) & 3u);
        return 1;
    }
    if (op == 51u) { /* Lote 01 MPE + Poly-AT + CC74: [51, act(0=get,1=set_cfg,2=get_voice), trk, arg1, arg2, arg3, arg4] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_mpe_ensure_defaults();
        if (act == 1u && n >= 7u) {
            uint32_t k;
            ul_mpe_cfg.base_ch = a[3] & 15u;
            ul_mpe_cfg.bend_semi = a[4] > 96u ? 96u : (a[4] ? a[4] : 48u);
            ul_mpe_cfg.mpe_trk = a[5] % NTRK;
            ul_mpe_cfg.cc74_filt = a[6] ? 1u : 0u;
            for (k = 0; k < 16u; k++) ul_mpe_ch_semi[k] = ul_mpe_cfg.bend_semi;
            ui.force = 1;
        }
        if (act == 2u) {
            uint32_t vi = (n >= 4u ? a[3] : 0u) % NVOICE;
            int32_t bq8 = ul_mpe_voice_bend_q8(ti, vi);
            uint32_t uq = (uint32_t)(bq8 + 32768);
            ed_b(51u); ed_b(ti); ed_b(vi);
            ed_b(trk[ti].v[vi].active ? 1u : 0u);
            ed_b(trk[ti].v[vi].note & 127u);
            ed_b(ul_v_mch[ti][vi] == UL_MCH_NONE ? 127u : (ul_v_mch[ti][vi] & 15u));
            ed_b(ul_v_poly_at[ti][vi] & 127u);
            ed_b(ul_v_cc74[ti][vi] & 127u);
            ed_b(uq & 127u); ed_b((uq >> 7) & 127u); ed_b((uq >> 14) & 3u);
            return 1;
        }
        ed_b(51u); ed_b(ti);
        ed_b(ul_mpe_cfg.base_ch & 15u);
        ed_b(ul_mpe_cfg.bend_semi & 127u);
        ed_b(ul_mpe_cfg.mpe_trk % NTRK);
        ed_b(ul_mpe_cfg.cc74_filt & 1u);
        ed_b((uint32_t)song.g[G_ROUTE] & 127u);
        return 1;
    }
    if (op == 52u) { /* Lote 01 OPQuencer Pitch Chance & TX Channel: [52, act(0=get,1=set), trk, tx_ch, cv_prob, cv_range] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        if (act == 1u && n >= 6u) {
            ul_opq[ti].tx_ch = a[3] <= 16u ? a[3] : 16u;
            ul_opq[ti].cv_prob = a[4] <= 100u ? a[4] : 100u;
            ul_opq[ti].cv_range = a[5] <= 12u ? a[5] : 12u;
            ui.force = 1;
        }
        ed_b(52u); ed_b(ti);
        ed_b(ul_opq[ti].tx_ch);
        ed_b(ul_opq[ti].cv_prob);
        ed_b(ul_opq[ti].cv_range);
        ed_b(trk_midi_ch(ti) & 127u);
        return 1;
    }
    if (op == 53u) { /* Lote 02 Audio-Rate Filter FM + ADAA Fold + Ring + TwinZDF: [53, act, trk, fm_src, fm_abs, fm_neg, fold, ring, f2_type, f2_cut, f2_res] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_ar_trk_t *ar = &ul_ar_cfg[ti];
        ul_duell_trk_t *d = &ul_ext.duell[ti];
        if (act == 1u && n >= 11u) {
            int32_t ab = a[4] > 100u ? 100 : (int32_t)a[4];
            ar->fm_src   = a[3] < AR_FMS_N ? a[3] : 0u;
            ar->fm_amt   = (int8_t)(a[5] ? -ab : ab);
            ar->fold_amt = a[6] <= 100u ? a[6] : 100u;
            ar->ring_amt = a[7] <= 100u ? a[7] : 100u;
            d->f2_type   = a[8] < F2_N ? a[8] : 0u;
            duell_f2_cut_set(d, (int32_t)(a[9] & 127u));
            d->f2_res    = a[10] & 127u;
            ui.force = 1;
        }
        int32_t fv = ar->fm_amt;
        ed_b(53u); ed_b(ti); ed_b(ar->fm_src);
        ed_b((uint32_t)(fv < 0 ? -fv : fv)); ed_b(fv < 0 ? 1u : 0u);
        ed_b(ar->fold_amt); ed_b(ar->ring_amt);
        ed_b(d->f2_type); ed_b((uint32_t)duell_f2_cut_get(d)); ed_b(d->f2_res);
        return 1;
    }
    if (op == 54u) { /* Lote 02 Tides2 Slope Generator: [54, act, trk, mode, shape, slope, smooth, ktrk, tune_p60] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_ar_trk_t *ar = &ul_ar_cfg[ti];
        if (act == 1u && n >= 9u) {
            ar->t2_mode   = a[3] < T2M_N ? a[3] : 0u;
            ar->t2_shape  = a[4] <= 100u ? a[4] : 100u;
            ar->t2_slope  = a[5] <= 100u ? a[5] : 100u;
            ar->t2_smooth = a[6] <= 100u ? a[6] : 100u;
            ar->t2_ktrk   = a[7] <= 100u ? a[7] : 100u;
            ar->t2_tune   = (int8_t)clamp((int32_t)a[8] - 60, -60, 60);
            ui.force = 1;
        }
        uint32_t cy0 = cy_y[ti][0];
        ed_b(54u); ed_b(ti);
        ed_b(ar->t2_mode); ed_b(ar->t2_shape); ed_b(ar->t2_slope);
        ed_b(ar->t2_smooth); ed_b(ar->t2_ktrk);
        ed_b((uint32_t)(ar->t2_tune + 60) & 127u);
        ed_b(cy0 & 127u); ed_b((cy0 >> 7) & 127u);
        return 1;
    }
    if (op == 55u) { /* Lote 02 Audio-Rate Voice Telemetry: [55, trk, vi] */
        uint32_t ti = (n >= 2u ? a[1] : song.sel) % NTRK;
        uint32_t vi = (n >= 3u ? a[2] : 0u) % NVOICE;
        uint32_t cyv = cy_y[ti][vi];
        ed_b(55u); ed_b(ti); ed_b(vi);
        ed_b(ul_ext.duell[ti].f2_type & 127u);
        ed_b(cyv & 127u); ed_b((cyv >> 7) & 127u);
        return 1;
    }
    if (op == 56u) { /* Lote 03 Custom 16-Node LFO Shaper: [56, act(0=get,1=set1,2=bulk16), trk, lfo_idx, mode, steps, node|pairs...] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        uint32_t li = (n >= 4u ? a[3] : 0u) & 1u;
        ul_shaper_t *sp = &ul_lfo_shp[ti][li];
        uint32_t nd = (act != 2u && n >= 7u) ? (a[6] % UL_SHP_NODES) : 0u;
        if (act == 1u && n >= 6u) {
            sp->mode  = a[4] < SHP_MODE_N ? (uint8_t)a[4] : 0u;
            sp->steps = (a[5] == 0u || (a[5] >= 2u && a[5] <= UL_SHP_NODES)) ? (uint8_t)a[5] : UL_SHP_NODES;
            if (n >= 9u) {
                int32_t mag = a[7] <= 100u ? (int32_t)a[7] : 100;
                sp->val[nd] = (int8_t)(a[8] ? -mag : mag);
            }
            ui.force = 1;
        } else if (act == 2u && n >= 38u) {
            uint32_t k;
            sp->mode  = a[4] < SHP_MODE_N ? (uint8_t)a[4] : 0u;
            sp->steps = (a[5] == 0u || (a[5] >= 2u && a[5] <= UL_SHP_NODES)) ? (uint8_t)a[5] : UL_SHP_NODES;
            for (k = 0u; k < UL_SHP_NODES; k++) {
                int32_t mag = a[6u + k * 2u] <= 100u ? (int32_t)a[6u + k * 2u] : 100;
                sp->val[k] = (int8_t)(a[7u + k * 2u] ? -mag : mag);
            }
            ui.force = 1;
        }
        int32_t sv = sp->val[nd];
        ed_b(56u); ed_b(ti); ed_b(li);
        ed_b(sp->mode); ed_b(sp->steps); ed_b(nd);
        ed_b((uint32_t)(sv < 0 ? -sv : sv)); ed_b(sv < 0 ? 1u : 0u);
        return 1;
    }
    if (op == 57u) { /* Lote 03 MSEG: [57, act, trk, mode, pts, ls, le, rate, pt, abs_lvl, neg_lvl, dur, abs_crv, neg_crv] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_mseg_t *cfg = &ul_mseg_cfg[ti];
        uint32_t pt = n >= 9u ? (a[8] % UL_MSEG_PTS) : 0u;
        if (act == 1u && n >= 8u) {
            cfg->mode   = a[3] < MSEG_MODE_N ? (uint8_t)a[3] : 0u;
            cfg->pts    = (a[4] == 0u || (a[4] >= 2u && a[4] <= UL_MSEG_PTS)) ? (uint8_t)a[4] : UL_MSEG_PTS;
            cfg->loop_s = (uint8_t)(a[5] % UL_MSEG_PTS);
            cfg->loop_e = (uint8_t)(a[6] % UL_MSEG_PTS);
            cfg->rate   = (uint8_t)(a[7] <= 127u ? a[7] : 127u);
            if (n >= 14u) {
                int32_t lm = a[9] <= 100u ? (int32_t)a[9] : 100;
                int32_t cm = a[12] <= 100u ? (int32_t)a[12] : 100;
                cfg->lvl[pt] = (int8_t)(a[10] ? -lm : lm);
                cfg->dur[pt] = (uint8_t)clamp((int32_t)a[11], 1, 127);
                cfg->crv[pt] = (int8_t)(a[13] ? -cm : cm);
            }
            ui.force = 1;
        }
        int32_t lv = cfg->lvl[pt], cv = cfg->crv[pt];
        uint32_t v0u = (uint32_t)(ul_mseg_rt[ti][0].val_q15 + 32768);
        ed_b(57u); ed_b(ti);
        ed_b(cfg->mode); ed_b(cfg->pts); ed_b(cfg->loop_s); ed_b(cfg->loop_e); ed_b(cfg->rate);
        ed_b(pt);
        ed_b((uint32_t)(lv < 0 ? -lv : lv)); ed_b(lv < 0 ? 1u : 0u);
        ed_b(cfg->dur[pt] & 127u);
        ed_b((uint32_t)(cv < 0 ? -cv : cv)); ed_b(cv < 0 ? 1u : 0u);
        ed_b(v0u & 127u); ed_b((v0u >> 7) & 127u); ed_b((v0u >> 14) & 3u);
        ed_b(ul_mseg_rt[ti][0].seg & 7u);
        return 1;
    }
    if (op == 58u) { /* Lote 03 Mod Lanes: [58, act, trk, lane, len_lo, len_hi, smooth, div, st_lo, st_hi, abs_val, neg_val] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        uint32_t ln = (n >= 4u ? a[3] : 0u) % UL_MLANES;
        ul_mlane_cfg_t *mc = &ul_mlane_cfg[ti];
        uint32_t st = n >= 10u ? ((a[8] + (a[9] << 7)) % NSTEP) : 0u;
        if (act == 2u) {
            uint32_t bstep = (n >= 6u) ? ((uint32_t)(a[4] + (a[5] << 7)) % NSTEP) : 0u;
            ed_b(58u); ed_b(2u); ed_b((uint8_t)ti); ed_b((uint8_t)ln);
            for (uint32_t s = 0u; s < 16u; s++) {
                int32_t v = (int32_t)ul_mlane_val[ti][ln][(bstep + s) % NSTEP] + 100;
                if (v < 0) v = 0; else if (v > 200) v = 200;
                ed_b((uint8_t)(v >> 1));
            }
            return 1;
        }
        if (act == 3u && n >= 20u) {
            uint32_t bstep = (n >= 22u) ? ((uint32_t)(a[20] + (a[21] << 7)) % NSTEP) : 0u;
            for (uint32_t s = 0u; s < 16u; s++) {
                int32_t v = ((int32_t)(a[4u + s] & 127u) * 2) - 100;
                if (v > 100) v = 100; else if (v < -100) v = -100;
                ul_mlane_val[ti][ln][(bstep + s) % NSTEP] = (int8_t)v;
            }
            if (mc->len[ln] < bstep + 16u)
                mc->len[ln] = (uint16_t)((bstep + 16u <= NSTEP) ? (bstep + 16u) : NSTEP);
            ui.force = 1;
            ed_b(58u); ed_b(3u); ed_b((uint8_t)ti); ed_b((uint8_t)ln); ed_b(1u);
            return 1;
        }
        if (act == 4u) {
            if (n >= 6u) {
                uint32_t bstep = ((uint32_t)(a[4] + (a[5] << 7)) % NSTEP);
                for (uint32_t s = 0u; s < 16u; s++) ul_mlane_val[ti][ln][(bstep + s) % NSTEP] = 0;
            } else {
                for (uint32_t s = 0u; s < NSTEP; s++) ul_mlane_val[ti][ln][s] = 0;
            }
            ui.force = 1;
            ed_b(58u); ed_b(4u); ed_b((uint8_t)ti); ed_b((uint8_t)ln); ed_b(1u);
            return 1;
        }
        if (act == 1u && n >= 8u) {
            uint32_t len = a[4] + (a[5] << 7);
            mc->len[ln]    = (uint16_t)(len <= NSTEP ? len : NSTEP);
            mc->smooth[ln] = (uint8_t)(a[6] <= 100u ? a[6] : 100u);
            mc->div[ln]    = (uint8_t)(a[7] <= 16u ? a[7] : 16u);
            if (n >= 12u) {
                int32_t vm = a[10] <= 100u ? (int32_t)a[10] : 100;
                ul_mlane_val[ti][ln][st] = (int8_t)(a[11] ? -vm : vm);
            }
            ui.force = 1;
        }
        int32_t mv = ul_mlane_val[ti][ln][st];
        uint32_t cu = (uint32_t)(ul_mlane_rt[ti].cur_q15[ln] + 32768);
        uint32_t pos = ul_mlane_rt[ti].pos[ln];
        ed_b(58u); ed_b(ti); ed_b(ln);
        ed_b(mc->len[ln] & 127u); ed_b((mc->len[ln] >> 7) & 127u);
        ed_b(mc->smooth[ln] & 127u); ed_b(mc->div[ln] & 31u);
        ed_b(st & 127u); ed_b((st >> 7) & 127u);
        ed_b((uint32_t)(mv < 0 ? -mv : mv)); ed_b(mv < 0 ? 1u : 0u);
        ed_b(pos & 127u); ed_b((pos >> 7) & 127u);
        ed_b(cu & 127u); ed_b((cu >> 7) & 127u); ed_b((cu >> 14) & 3u);
        return 1;
    }
    if (op == 59u) { /* Lote 03 Spice & Dice: [59, act, trk, spice, locked, seed_lo, seed_mid, seed_hi] (act: 0=get, 1=set, 2=dice, 3=revert) */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_spice_t *sp = &ul_spice_cfg[ti];
        if (act == 1u && n >= 5u) {
            sp->spice  = (uint8_t)(a[3] <= 100u ? a[3] : 100u);
            sp->locked = (uint8_t)(a[4] ? 1u : 0u);
            if (n >= 8u)
                sp->dice_seed = (uint16_t)((a[5] & 127u) | ((a[6] & 127u) << 7) | ((a[7] & 3u) << 14));
            ui.force = 1;
        } else if (act == 2u) {
            if (!sp->locked) {
                if (sp->spice == 0u)
                    sp->spice = 35u;
                sp->dice_seed = (uint16_t)(sp->dice_seed * 25173u + 13849u + (ti + 1u) * 97u);
            }
            ui.force = 1;
        } else if (act == 3u) {
            sp->spice = 0u;
            ui.force = 1;
        }
        ed_b(59u); ed_b(ti);
        ed_b(sp->spice & 127u); ed_b(sp->locked & 1u);
        ed_b(sp->dice_seed & 127u); ed_b((sp->dice_seed >> 7) & 127u);
        ed_b((sp->dice_seed >> 14) & 3u);
        return 1;
    }
    if (op == 60u) { /* Lote 04 Dual-Engine B: [60, act, trk, eng, topo, coarse_p24, fine_p50, shape, mix, xmod, abs_env, neg_env, flags, trim_p50] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_dual_trk_t *du = &ul_dual_cfg[ti];
        if (act == 1u && n >= 12u) {
            int32_t em = a[10] <= 100u ? (int32_t)a[10] : 100;
            du->eng     = a[3] < DU_ENG_N ? (uint8_t)a[3] : 0u;
            du->topo    = a[4] < DTOPO_N ? (uint8_t)a[4] : 0u;
            du->coarse  = (int8_t)clamp((int32_t)a[5] - 24, -24, 24);
            du->fine    = (int8_t)clamp((int32_t)a[6] - 50, -50, 50);
            du->shape   = (uint8_t)(a[7] <= 100u ? a[7] : 100u);
            du->mix     = (uint8_t)(a[8] <= 100u ? a[8] : 100u);
            du->xmod    = (uint8_t)(a[9] <= 100u ? a[9] : 100u);
            du->env_amt = (int8_t)(a[11] ? -em : em);
            du->flags   = n >= 13u ? (uint8_t)(a[12] & 127u) : 0u;
            du->trim    = n >= 14u ? (int8_t)clamp((int32_t)a[13] - 50, -50, 50) : 0;
            ui.force = 1;
        }
        int32_t ea = du->env_amt;
        ed_b(60u); ed_b(ti);
        ed_b(du->eng); ed_b(du->topo);
        ed_b((uint32_t)(du->coarse + 24) & 127u);
        ed_b((uint32_t)(du->fine + 50) & 127u);
        ed_b(du->shape & 127u); ed_b(du->mix & 127u); ed_b(du->xmod & 127u);
        ed_b((uint32_t)(ea < 0 ? -ea : ea)); ed_b(ea < 0 ? 1u : 0u);
        ed_b(du->flags & 127u);
        ed_b((uint32_t)(du->trim + 50) & 127u);
        return 1;
    }
    if (op == 61u) { /* Lote 04 Dual-Engine Telemetry: [61, trk] */
        uint32_t ti = (n >= 2u ? a[1] : song.sel) % NTRK;
        uint32_t tv = (uint32_t)(ul_dual_telem[ti] + 32768);
        ed_b(61u); ed_b(ti);
        ed_b(tv & 127u); ed_b((tv >> 7) & 127u); ed_b((tv >> 14) & 3u);
        return 1;
    }
    if (op == 62u) { /* Lote 05 XYZ Touch Matrix: [62, act, trk, x_p64, y_p64, z, hold, x_dst, |xa|, nxa, y_dst, |ya|, nya, z_dst, |za|, nza, slew] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_xyz_trk_t *xc = &ul_xyz_cfg[ti];
        if (act == 1u && n >= 7u) {
            xc->x_off = (int8_t)clamp((int32_t)a[3] - 64, -64, 63);
            xc->y_off = (int8_t)clamp((int32_t)a[4] - 64, -64, 63);
            xc->z     = (uint8_t)(a[5] <= 127u ? a[5] : 127u);
            xc->hold  = (uint8_t)(a[6] ? 1u : 0u);
            ul_xyz_latched[ti] = 0u;
            if (n >= 16u) {
                xc->x_dst = (uint8_t)(a[7] < SM_DST_N ? a[7] : 0u);
                xc->x_amt = (int8_t)((a[9] ? -1 : 1) * (int32_t)(a[8] <= 100u ? a[8] : 100u));
                xc->y_dst = (uint8_t)(a[10] < SM_DST_N ? a[10] : 0u);
                xc->y_amt = (int8_t)((a[12] ? -1 : 1) * (int32_t)(a[11] <= 100u ? a[11] : 100u));
                xc->z_dst = (uint8_t)(a[13] < SM_DST_N ? a[13] : 0u);
                xc->z_amt = (int8_t)((a[15] ? -1 : 1) * (int32_t)(a[14] <= 100u ? a[14] : 100u));
                xc->slew  = n >= 17u ? (uint8_t)(a[16] <= 100u ? a[16] : 100u) : 0u;
                ul_smat_refresh_flags(ti);
            }
            ui.force = 1;
        }
        if (act == 2u || act == 3u) {
            /* Engine-aware XYZ schema query (act=2) / auto-apply defaults (act=3):
             * Filters ENGINES[eng]->edit[0..7] to continuous params only (skips F_ENUM, F_ONOFF, span<=3, "-"). */
            uint32_t ei = eng_idx(trk[ti].eng_req);
            const engine_t *en = ENGINES[ei];
            uint8_t cand_id[16];
            char    cand_lbl[16][7];
            uint32_t ncand = 0u, ek;
            for (ek = 0u; ek < 8u && ncand < 10u; ek++) {
                const param_desc_t *pd = &en->edit[ek];
                if (!pd->label || pd->label[0] == '\0' || pd->label[0] == '-') continue;
                if (pd->fmt == F_ENUM || pd->fmt == F_ONOFF || (pd->max - pd->min) <= 3) continue;
                cand_id[ncand] = (uint8_t)(SM_DST_E1 + ek);
                memset(cand_lbl[ncand], 0, 7u);
                strncpy(cand_lbl[ncand], pd->label, 6u);
                ncand++;
            }
            /* Curated always-valid non-destructive universal destinations */
            static const struct { uint8_t id; const char *lbl; } UNIV_XYZ[] = {
                { SM_DST_CUT,   "CUTOFF" },
                { SM_DST_SHP,   "SHAPE"  },
                { SM_DST_PITCH, "PITCH"  },
                { SM_DST_AMP,   "AMP"    },
                { SM_DST_DIST,  "DRIVE"  },
                { SM_DST_REV,   "REVERB" },
                { SM_DST_DLY,   "DELAY"  },
                { SM_DST_CHO,   "CHORUS" },
                { SM_DST_PAN,   "PAN"    },
                { SM_DST_FOLD,  "FOLD"   },
                { SM_DST_ATK,   "ATTACK" },
                { SM_DST_REL,   "RELEAS" },
            };
            for (ek = 0u; ek < (uint32_t)(sizeof(UNIV_XYZ) / sizeof(UNIV_XYZ[0])) && ncand < 16u; ek++) {
                cand_id[ncand] = UNIV_XYZ[ek].id;
                memset(cand_lbl[ncand], 0, 7u);
                strncpy(cand_lbl[ncand], UNIV_XYZ[ek].lbl, 6u);
                ncand++;
            }
            if (act == 3u) {
                /* Pick best X/Y/Z automatically for this engine (first continuous E param, CUT/2nd E, REV/3rd E) */
                uint8_t def_x = (ncand > 0u) ? cand_id[0] : (uint8_t)SM_DST_SHP;
                uint8_t def_y = (trk[ti].eng_req == ENGI_DRUM || trk[ti].eng_req == ENGI_DRUMX) ? (uint8_t)SM_DST_DIST
                              : (ncand > 1u && cand_id[1] >= SM_DST_E1) ? cand_id[1] : (uint8_t)SM_DST_CUT;
                uint8_t def_z = (uint8_t)SM_DST_REV;
                xc->x_dst = def_x; xc->x_amt = 65;
                xc->y_dst = def_y; xc->y_amt = 65;
                xc->z_dst = def_z; xc->z_amt = 55;
                ul_smat_refresh_flags(ti);
                ui.force = 1;
            }
            ed_b(62u); ed_b(act & 127u); ed_b(ti); ed_b((uint8_t)(trk[ti].eng_req & 127u));
            ed_b(xc->x_dst & 127u); ed_b(xc->y_dst & 127u); ed_b(xc->z_dst & 127u);
            ed_b((uint8_t)(ncand & 31u));
            for (ek = 0u; ek < ncand; ek++) {
                uint32_t ci;
                ed_b(cand_id[ek] & 127u);
                for (ci = 0u; ci < 6u; ci++)
                    ed_b((uint8_t)(cand_lbl[ek][ci] & 0x7Fu));
            }
            return 1;
        }
        ed_b(62u); ed_b(ti);
        ed_b((uint32_t)(xc->x_off + 64) & 127u);
        ed_b((uint32_t)(xc->y_off + 64) & 127u);
        ed_b(xc->z & 127u); ed_b(xc->hold & 1u);
        ed_b(xc->x_dst & 127u); ed_b((uint32_t)(xc->x_amt < 0 ? -xc->x_amt : xc->x_amt)); ed_b(xc->x_amt < 0 ? 1u : 0u);
        ed_b(xc->y_dst & 127u); ed_b((uint32_t)(xc->y_amt < 0 ? -xc->y_amt : xc->y_amt)); ed_b(xc->y_amt < 0 ? 1u : 0u);
        ed_b(xc->z_dst & 127u); ed_b((uint32_t)(xc->z_amt < 0 ? -xc->z_amt : xc->z_amt)); ed_b(xc->z_amt < 0 ? 1u : 0u);
        ed_b(xc->slew & 127u);
        return 1;
    }
    if (op == 63u) { /* Lote 05 20-Band Vocoder: [63, act, trk, src, mix, frm_p50, rel, mg_p50, flags] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_voc_trk_t *vc = &ul_voc_cfg[ti];
        if (act == 1u && n >= 8u) {
            vc->src      = a[3] < VOC_SRC_N ? (uint8_t)a[3] : 0u;
            vc->mix      = (uint8_t)(a[4] <= 100u ? a[4] : 100u);
            vc->formant  = (int8_t)clamp((int32_t)a[5] - 50, -50, 50);
            vc->release  = (uint8_t)(a[6] <= 100u ? a[6] : 100u);
            vc->mod_gain = (int8_t)clamp((int32_t)a[7] - 50, -50, 50);
            vc->flags    = n >= 9u ? (uint8_t)(a[8] & 127u) : 0u;
            ui.force = 1;
        }
        uint32_t tv = (uint32_t)(ul_voc_telem[ti] + 32768);
        ed_b(63u); ed_b(ti);
        ed_b(vc->src); ed_b(vc->mix & 127u);
        ed_b((uint32_t)(vc->formant + 50) & 127u);
        ed_b(vc->release & 127u);
        ed_b((uint32_t)(vc->mod_gain + 50) & 127u);
        ed_b(vc->flags & 127u);
        ed_b(tv & 127u); ed_b((tv >> 7) & 127u); ed_b((tv >> 14) & 3u);
        return 1;
    }
    if (op == 64u) { /* Lote 06 INSERT 3: [64, act(0=get,1=set), trk, type, a, b, c, mix] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_ins2_cfg_t *c3 = &ul_ins3[ti];
        if (act == 1u && n >= 8u) {
            c3->type = (uint8_t)(a[3] < IT_N ? a[3] : 0u);
            c3->a    = (uint8_t)(a[4] & 127u);
            c3->b    = (uint8_t)(a[5] & 127u);
            c3->c    = (uint8_t)(a[6] & 127u);
            c3->mix  = (uint8_t)(a[7] & 127u);
            ui.force = 1;
        }
        ed_b(64u); ed_b(ti);
        ed_b(c3->type & 127u); ed_b(c3->a & 127u); ed_b(c3->b & 127u);
        ed_b(c3->c & 127u); ed_b(c3->mix & 127u);
        return 1;
    }
    if (op == 65u) { /* Lote 06 #50 GRNSM Telemetry: [65, trk] */
        uint32_t ti = (n >= 2u ? a[1] : song.sel) % NTRK;
        uint32_t pk = (uint32_t)ul_grn_peak[ti];
        ed_b(65u); ed_b(ti);
        ed_b(ul_grn_active_v[ti] & 127u);
        ed_b(ul_grn_cur_bank[ti] & 127u);
        ed_b(pk & 127u); ed_b((pk >> 7) & 127u); ed_b((pk >> 14) & 3u);
        return 1;
    }
    if (op == 66u) { /* Lote 07 User Sample Slots (USR1..4): [66, act(0=get,1=clear,2=bind_trk), slot(0..3), trk] */
        uint32_t act  = n >= 2u ? a[1] : 0u;
        uint32_t slot = (n >= 3u ? a[2] : 0u) % UL_USR_SMP_SLOTS;
        uint32_t ti   = (n >= 4u ? a[3] : song.sel) % NTRK;
        if (act == 1u) {
            ul_usr_clear(slot);
            ui.force = 1;
        } else if (act == 2u) {
            if (trk[ti].eng_req % NENGINES != ENGI_GRNSM)
                trk[ti].eng_req = ENGI_GRNSM;
            trk[ti].p[P_E1] = (int16_t)(8u + slot);
            ui.force = 1;
        } else if (act == 3u) {
            const ul_usr_meta_t *mp = &ul_usr_meta[slot];
            ed_b(66u); ed_b(3u); ed_b((uint8_t)slot);
            for (uint32_t b = 0u; b < 64u; b++) {
                uint32_t pk = 0u;
                if (mp->loaded && mp->len >= 64u) {
                    uint32_t i0 = (mp->len * b) / 64u;
                    uint32_t i1 = (mp->len * (b + 1u)) / 64u;
                    if (i1 <= i0) i1 = i0 + 1u;
                    if (i1 > mp->len) i1 = mp->len;
                    const int16_t *pcm = ul_usr_pcm[slot];
                    uint32_t step = (i1 - i0 > 64u) ? (i1 - i0) / 64u : 1u;
                    for (uint32_t i = i0; i < i1; i += step) {
                        int32_t av = pcm[i] < 0 ? -(int32_t)pcm[i] : (int32_t)pcm[i];
                        if ((uint32_t)av > pk) pk = (uint32_t)av;
                    }
                }
                ed_b((uint8_t)((pk >> 8) & 127u));
            }
            return 1;
        } else if (act == 4u || act == 5u) {
            uint32_t zi = slot;
            if (act == 5u && n >= 7u) {
                ul_sfz_bank.zones[zi % 16u].lokey = a[4] & 127u;
                ul_sfz_bank.zones[zi % 16u].hikey = a[5] & 127u;
                ul_sfz_bank.zones[zi % 16u].pitch_keycenter = a[6] & 127u;
                ui.force = 1;
            }
            ed_b(66u); ed_b((uint8_t)act); ed_b((uint8_t)(zi & 127u));
            ed_b(ul_sfz_bank.zones[zi % 16u].lokey & 127u);
            ed_b(ul_sfz_bank.zones[zi % 16u].hikey & 127u);
            ed_b(ul_sfz_bank.zones[zi % 16u].pitch_keycenter & 127u);
            return 1;
        }
        const ul_usr_meta_t *m = &ul_usr_meta[slot];
        uint32_t len = m->len;
        uint32_t sr = m->sr_hz;
        uint32_t ni = 0u;
        ed_b(66u); ed_b(slot);
        ed_b(m->loaded ? 1u : 0u);
        ed_b(len & 127u); ed_b((len >> 7) & 127u); ed_b((len >> 14) & 127u);
        ed_b((uint32_t)(m->root16 >> 4) & 127u);
        ed_b(m->loop_on ? 1u : 0u);
        ed_b(sr & 127u); ed_b((sr >> 7) & 127u); ed_b((sr >> 14) & 127u);
        while (m->name[ni] && ni < 12u) {
            ed_b((uint8_t)m->name[ni] & 127u);
            ni++;
        }
        return 1;
    }
    if (op == 67u) { /* Lote 07 LiveIn -> USR capture & Loop/Root config: [67, act(0=cap_livein,1=set_root_loop), slot, trk_or_root, loop_on, ls_pct, le_pct] */
        uint32_t act  = n >= 2u ? a[1] : 0u;
        uint32_t slot = (n >= 3u ? a[2] : 0u) % UL_USR_SMP_SLOTS;
        if (act == 0u) {
            uint32_t ti = (n >= 4u ? a[3] : song.sel) % NTRK;
            (void)ul_usr_capture_livein(slot, ti, 0);
            ui.force = 1;
        } else if (act == 1u && n >= 7u && ul_usr_meta[slot].loaded) {
            ul_usr_meta_t *m = &ul_usr_meta[slot];
            uint32_t rmidi = a[3] <= 127u ? a[3] : 60u;
            uint32_t lon   = a[4] ? 1u : 0u;
            uint32_t lsp   = a[5] <= 99u ? a[5] : 0u;
            uint32_t lep   = a[6] <= 100u ? a[6] : 100u;
            uint32_t ls    = (m->len * lsp) / 100u;
            uint32_t le    = (m->len * lep) / 100u;
            m->root16 = (int16_t)(rmidi * 16u);
            if (lon && le > ls + 16u && le <= m->len) {
                m->loop_s  = ls;
                m->loop_e  = le;
                m->loop_on = 1u;
            } else {
                m->loop_on = 0u;
            }
            ui.force = 1;
        } else if (act == 2u && n >= 7u && ul_usr_meta[slot].loaded) {
            ul_usr_meta_t *m = &ul_usr_meta[slot];
            uint32_t ls14 = (uint32_t)(a[3] & 127u) | ((uint32_t)(a[4] & 127u) << 7);
            uint32_t le14 = (uint32_t)(a[5] & 127u) | ((uint32_t)(a[6] & 127u) << 7);
            uint32_t ls = (uint32_t)(((uint64_t)m->len * ls14) >> 14);
            uint32_t le = (uint32_t)(((uint64_t)m->len * le14) >> 14);
            if (le > ls + 16u && le <= m->len) {
                m->loop_s = ls;
                m->loop_e = le;
                m->loop_on = 1u;
            }
            ui.force = 1;
        }
        const ul_usr_meta_t *m = &ul_usr_meta[slot];
        ed_b(67u); ed_b(slot);
        ed_b(m->loaded ? 1u : 0u);
        ed_b((uint32_t)(m->root16 >> 4) & 127u);
        ed_b(m->loop_on ? 1u : 0u);
        ed_b(m->len & 127u); ed_b((m->len >> 7) & 127u); ed_b((m->len >> 14) & 127u);
        return 1;
    }

    if (op == 68u) { /* Lote A Preset Browser Sort, 4-Char Find & v5.28 ENG-only: [68, act(0=get,1=set,2=clear), az, c0, c1, c2, c3, eng_only?] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        if (act == 1u && n >= 7u) {
            br_sort_az = a[2] ? 1u : 0u;
            br_find[0] = a[3] < BR_ALPHA_N ? a[3] : 0u;
            br_find[1] = a[4] < BR_ALPHA_N ? a[4] : 0u;
            br_find[2] = a[5] < BR_ALPHA_N ? a[5] : 0u;
            br_find[3] = a[6] < BR_ALPHA_N ? a[6] : 0u;
            if (n >= 8u) br_eng_only = a[7] ? 1u : 0u;
            br_sig = 0u;
            ui.force = 1;
        } else if (act == 2u) {
            br_sort_az = 0u;
            br_eng_only = 0u;
            br_find[0] = br_find[1] = br_find[2] = br_find[3] = 0u;
            br_sig = 0u;
            ui.force = 1;
        }
        uint32_t total = 0u, cur = preset_pos(&total), ni = 0u, fe = NENGINES, fk = 0u;
        char nm[16] = {0};
        if (total) {
            fe = preset_at(0u, &fk);
            br_entry_name(fe, fk, nm);
        }
        ed_b(68u);
        ed_b(br_sort_az ? 1u : 0u);
        ed_b(br_find[0]); ed_b(br_find[1]); ed_b(br_find[2]); ed_b(br_find[3]);
        ed_b(total & 127u); ed_b((total >> 7) & 127u);
        ed_b(cur & 127u); ed_b((cur >> 7) & 127u);
        ed_b(fe & 127u);
        while (nm[ni] && ni < 12u) {
            ed_b((uint8_t)nm[ni] & 127u);
            ni++;
        }
        return 1;
    }
    if (op == 69u) { /* Lote B Skiff+Tessera Hybrid Sequencer: [69, act(0=get,1=set,2=commit,3=undo), trk, lyr, live_src, prt, bars] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ts_trk_cfg_t *tc = &ts_cfg.trk[ti];
        const ts_trk_run_t *tr = &ts_run[ti];
        if (act == 1u) {
            if (n >= 4u) tc->lyr_mode = a[3] % TS_LYR_N;
            if (n >= 5u) tc->live_src = a[4] % 6u;
            if (n >= 6u) tc->prt_mode = a[5] % TS_PRT_N;
            ui.force = 1;
        } else if (act == 2u) {
            uint32_t bars = (n >= 7u && a[6] >= 1u) ? clamp(a[6], 1, NSTEP / 16u) : 1u;
            uint32_t pm = (n >= 6u) ? (a[5] % TS_PRT_N) : tc->prt_mode;
            ts_commit_to_steps(ti, bars, pm);
            ui.force = 1;
        } else if (act == 3u) {
            ts_undo_commit(ti);
            ui.force = 1;
        }
        uint32_t sl = (uint32_t)clamp(trk[ti].p[P_SLEN], 0, NSTEP);
        ed_b(69u);
        ed_b(ti & 127u);
        ed_b(tc->lyr_mode & 127u);
        ed_b(tc->live_src & 127u);
        ed_b(tc->prt_mode & 127u);
        ed_b(tc->mode & 127u);
        ed_b(sl & 127u); ed_b((sl >> 7) & 127u);
        ed_b(tr->live_root & 127u);
        ed_b(tr->live_cnt & 127u);
        ed_b(tr->last_commit & 127u); ed_b((tr->last_commit >> 7) & 127u);
        ed_b(tr->undo_valid ? 1u : 0u);
        return 1;
    }
    if (op == 70u) { /* Lote B + L1 Arp Pro/Seq: [70, act(0=get,1=set,2=cap,3=undo,4=set_seq,5=get_seq), trk, ...] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_arp_cfg_t *ac = &ul_arp_cfg[ti];
        const ul_arp_rt_t *rt = &ul_arp_rt[ti];
        if (act == 4u || act == 5u) {
            if (act == 4u) {
                if (n >= 4u) ac->pat_src   = (uint8_t)clamp(a[3], 0, 45);
                if (n >= 5u) ac->root_mode = (uint8_t)(a[4] % ARPR_N);
                if (n >= 6u) ac->step_off  = (int8_t)clamp((int32_t)a[5] - 16, -16, 16);
                if (n >= 7u) ac->entropy   = (uint8_t)clamp(a[6], 0, 100);
                if (n >= 8u) ac->seq_flags = (uint8_t)(a[7] & 3u);
                ui.force = 1;
            }
            ed_b(70u);
            ed_b(4u);
            ed_b(ti & 127u);
            ed_b(ac->pat_src & 127u);
            ed_b(ac->root_mode % ARPR_N);
            ed_b((uint32_t)clamp((int32_t)ac->step_off + 16, 0, 32) & 127u);
            ed_b(ac->entropy & 127u);
            ed_b(ac->seq_flags & 3u);
            ed_b((uint32_t)clamp((int32_t)rt->seq_last_trans + 64, 0, 127) & 127u);
            ed_b(rt->seq_root_note & 127u);
            return 1;
        }
        if (act == 1u) {
            if (n >= 4u) ac->ratch_prob = (uint8_t)clamp(a[3], 0, 100);
            if (n >= 5u) ac->oct_prob = (uint8_t)clamp(a[4], 0, 100);
            if (n >= 6u) ac->mutate = (uint8_t)clamp(a[5], 0, 100);
            if (n >= 7u) ac->euclid_k = (uint8_t)clamp(a[6], 0, 16);
            ui.force = 1;
        } else if (act == 2u) {
            uint32_t reps = (n >= 4u) ? (uint32_t)a[3] : (ac->cap_reps == 8u ? 0u : (uint32_t)ac->cap_reps + 1u);
            uint32_t app  = (n >= 5u) ? (a[4] ? 1u : 0u) : (ac->cap_mode ? 1u : 0u);
            ul_arp_capture_to_seq_ex(ti, reps, app);
            ui.force = 1;
        } else if (act == 3u) {
            ul_arp_undo_capture(ti);
            ui.force = 1;
        }
        uint32_t sl = (uint32_t)clamp(trk[ti].p[P_SLEN], 0, NSTEP);
        ed_b(70u);
        ed_b(ti & 127u);
        ed_b(ac->ratch_prob & 127u);
        ed_b(ac->oct_prob & 127u);
        ed_b(ac->mutate & 127u);
        ed_b(ac->euclid_k & 127u);
        ed_b(rt->hist_cnt & 127u);
        ed_b(rt->last_cap > 127u ? 127u : (uint32_t)rt->last_cap);
        ed_b(sl & 127u); ed_b((sl >> 7) & 127u);
        ed_b(rt->undo_valid ? 1u : 0u);
        return 1;
    }
    if (op == 71u) { /* Lote 11 Surge DSP: [71, act(0=get,1=set), trk, fold_type] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_ar_trk_t *ar = &ul_ar_cfg[ti];
        const ul_duell_trk_t *d = &ul_ext.duell[ti];
        if (act == 1u && n >= 4u) {
            ar->fold_type = a[3] < AR_SHP_N ? a[3] : 0u;
            ui.force = 1;
        }
        uint32_t ef = (uint32_t)clamp(ul_envfol_q15[ti], 0, 16383);
        ed_b(71u);
        ed_b(ti & 127u);
        ed_b(ar->fold_type % AR_SHP_N);
        ed_b(d->f2_type % F2_N);
        ed_b(ef & 127u); ed_b((ef >> 7) & 127u);
        ed_b(ul_alt_trk[ti] & 1u);
        return 1;
    }
    if (op == 72u) { /* Lote 12 Surge .wt ("vawt") test/load: [72, slot, test_kind(0=get,1=i16_vawt,2=f32_vawt)] */
        uint32_t slot = (n >= 2u ? a[1] : 0u) % DWV_NU;
        uint32_t kind = n >= 3u ? a[2] : 0u;
        int ok = 1;
        if (kind == 1u || kind == 2u) {
            uint8_t buf[12 + 4 * 64 * 4];
            uint32_t ws = 64u, wc = 4u, f, i;
            buf[0] = 'v'; buf[1] = 'a'; buf[2] = 'w'; buf[3] = 't';
            buf[4] = (uint8_t)ws; buf[5] = 0; buf[6] = 0; buf[7] = 0;
            buf[8] = (uint8_t)wc; buf[9] = 0;
            uint16_t fl = (kind == 1u) ? 4u : 0u;
            buf[10] = (uint8_t)(fl & 255u); buf[11] = (uint8_t)(fl >> 8);
            for (f = 0; f < wc; f++) {
                for (i = 0; i < ws; i++) {
                    float val = fm_sinf(6.2831853f * (float)(i * (f + 1u)) / (float)ws) * 0.85f;
                    uint8_t *dst = buf + 12u + (f * ws + i) * (kind == 1u ? 2u : 4u);
                    if (kind == 1u) {
                        int16_t iv = (int16_t)clamp((int32_t)(val * 32767.0f), -32767, 32767);
                        dst[0] = (uint8_t)(iv & 255); dst[1] = (uint8_t)((iv >> 8) & 255);
                    } else {
                        uint32_t u;
                        memcpy(&u, &val, 4);
                        dst[0] = (uint8_t)(u & 255u); dst[1] = (uint8_t)((u >> 8) & 255u);
                        dst[2] = (uint8_t)((u >> 16) & 255u); dst[3] = (uint8_t)((u >> 24) & 255u);
                    }
                }
            }
            uint32_t blen = 12u + wc * ws * (kind == 1u ? 2u : 4u);
            ok = dwv_import_surge_wt(slot, buf, blen, kind == 1u ? "SXWTI" : "SXWTF");
        }
        ed_b(72u);
        ed_b(ok ? 1u : 0u);
        ed_b(slot);
        ed_b(dwv_used & 127u);
        ed_b(dwv_utab[slot].amp[0] & 127u);
        ed_b(dwv_utab[slot].amp[(DWV_F - 1u) * DWV_H + 2u] & 127u);
        return 1;
    }
    if (op == 73u) { /* Lote 15 /data/presets (.u1p ULP1 & ULB1 banks): [73, subop, ...] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        int rc = 1;
        if (sub == 1u) { /* save TSEL preset as /data/presets/<name>.u1p */
            char nm[FS1_NAME_LEN];
            uint32_t j = 0;
            for (j = 0; j + 2u < n && j < FS1_NAME_LEN - 1u; j++)
                nm[j] = (char)a[j + 2u];
            nm[j] = 0;
            rc = fs1_save_named(FS1_KIND_PRST, j ? nm : 0) > 0 ? 1 : 0;
        } else if (sub == 2u && n >= 3u) { /* read /data/presets/<name> (ULP1 or ULB1 bank) */
            char nm[FS1_NAME_LEN];
            uint32_t j = 0;
            for (j = 0; j + 2u < n && j < FS1_NAME_LEN - 1u; j++)
                nm[j] = (char)a[j + 2u];
            nm[j] = 0;
            rc = fs1_start_read(FS1_KIND_PRST, nm, fs1_on_read_done) > 0 ? 1 : 0;
        } else if (sub == 3u && n >= 3u) { /* load idx from open ULB1 bank (supports 0..199 via 1 or 2 args) */
            uint32_t idx = (uint32_t)a[2] + (n >= 4u ? ((uint32_t)a[3] << 7) : 0u);
            rc = fs1_bank_load_idx(idx);
        } else if (sub == 4u) { /* close open bank */
            fs1_bank_close();
            rc = 1;
        } else if (sub == 5u) { /* in-memory ULP1 pack + wipe ANALOG + ULP1 apply roundtrip */
            ul_ulp1_rec_t rec;
            ul_ulp1_pack(TSEL, "SELFTEST", &rec);
            set_engine_of(TSEL, 0u);
            rc = ul_ulp1_apply(TSEL, &rec);
        } else if (sub == 6u) { /* dedup selftest or trigger sync_start: [73, 6, 0=selftest/1=sync] */
            uint32_t act = n >= 3u ? a[2] : 0u;
            if (act == 1u) {
                fs1_sync_start(1);
                rc = 1;
            } else {
                ul_ulp1_rec_t rec;
                uint16_t p0 = fs1.lib_count, w0 = dwv_xcount;
                ul_ulp1_pack(TSEL, "DEDUPTST", &rec);
                int r_a1 = fs1_lib_add_dedup(&rec);
                int r_a2 = fs1_lib_add_dedup(&rec);
                /* Built-in duplicate check against SURGE preset #28 */
                ul_ulp1_rec_t bdup;
                memset(&bdup, 0, sizeof bdup);
                memcpy(bdup.magic, "ULP1", 4u);
                bdup.engine = ENGI_SURGE;
                bdup.e[0] = ENGINES[ENGI_SURGE]->presets[28].e[0];
                str_cpy(bdup.name, ENGINES[ENGI_SURGE]->presets[28].name, sizeof bdup.name);
                int r_bd = fs1_lib_add_dedup(&bdup);
                /* Tiny valid 'vawt' 64x2 i16 wavetable for DWAVE extended dedup check */
                uint8_t wt[12 + 2 * 64 * 2];
                uint32_t f, i;
                wt[0] = 'v'; wt[1] = 'a'; wt[2] = 'w'; wt[3] = 't';
                wt[4] = 64; wt[5] = 0; wt[6] = 0; wt[7] = 0;
                wt[8] = 2; wt[9] = 0; wt[10] = 4; wt[11] = 0;
                for (f = 0; f < 2u; f++)
                    for (i = 0; i < 64u; i++) {
                        int16_t v = (int16_t)((fm_sinf(6.2831853f * (float)(i * (f + 1u)) / 64.0f)) * 24000.0f);
                        wt[12u + (f * 64u + i) * 2u] = (uint8_t)(v & 255);
                        wt[13u + (f * 64u + i) * 2u] = (uint8_t)((v >> 8) & 255);
                    }
                int w1 = dwv_ext_import_dedup(wt, sizeof wt, "DEDUP.wt");
                int w2 = dwv_ext_import_dedup(wt, sizeof wt, "DEDUP.wt");
                int w3 = dwv_ext_import_dedup(wt, sizeof wt, "DEDUP_CLONE.wt");
                rc = (r_a1 == 1 && r_a2 == 0 && r_bd == 0 && w1 == 1 && w2 == 0 && w3 == 0 &&
                      fs1.lib_count == p0 + 1u && dwv_xcount == w0 + 1u) ? 1 : 0;
            }
        } else if (sub == 7u) { /* query synced library + extended DWAVE stats */
            ed_b(73u);
            ed_b(1u);
            ed_b(fs1.lib_count & 127u);
            ed_b((fs1.lib_count >> 7) & 127u);
            ed_b(dwv_xcount & 127u);
            ed_b((dwv_xcount >> 7) & 127u);
            ed_b(fs1.lib_dedup_skip & 127u);
            ed_b(fs1.wt_dedup_skip & 127u);
            return 1;
        } else if (sub == 8u && n >= 3u) { /* load idx from unified lib_recs */
            uint32_t idx = (uint32_t)a[2] + (n >= 4u ? ((uint32_t)a[3] << 7) : 0u);
            rc = (idx < fs1.lib_count) ? ul_ulp1_apply(TSEL, &fs1.lib_recs[idx]) : 0;
        }
        ed_b(73u);
        ed_b(rc ? 1u : 0u);
        ed_b(fs1.count[FS1_KIND_PRST] > 127u ? 127u : fs1.count[FS1_KIND_PRST]);
        ed_b(fs1.bank_open ? 1u : 0u);
        ed_b(fs1.bank_count > 127u ? 127u : fs1.bank_count);
        ed_b(fs1.bank_cur > 127u ? 127u : fs1.bank_cur);
        ed_b((uint32_t)(TSEL->eng_req % NENGINES) & 127u);
        return 1;
    }
    if (op == 74u) { /* Lote L2 VOX SING: [74, act(0=get,1=set_txt), trk, lang, adv_mode, speed, len, ASCII...] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_sing_ensure_default(ti);
        ul_sing_cfg_t *sg = &ul_sing_cfg[ti];
        const ul_sing_rt_t *rt = &ul_sing_rt[ti];
        if (act == 2u) { /* v5.26: load neural tts_slot.wav into #54 TTS-VOX PSOLA buffer */
            int rc = fs1_tts_start_read(ti);
            ed_b(74u);
            ed_b(ti & 127u);
            ed_b(2u);
            ed_b(rc >= 0 ? 0u : 1u);
            return 1;
        }
        if (act == 1u) {
            if (n >= 4u) { sg->lang = a[3] % SING_LANG_N; trk[ti].p[P_E2] = (int16_t)sg->lang; }
            if (n >= 5u) { sg->adv_mode = a[4] % SING_ADV_N; trk[ti].p[P_E1] = (int16_t)sg->adv_mode; }
            if (n >= 6u) { sg->speed = (uint8_t)clamp(a[5], 0, 127); trk[ti].p[P_E3] = (int16_t)sg->speed; }
            if (n >= 7u) {
                uint32_t tlen = a[6];
                if (tlen > UL_SING_TXT_MAX) tlen = UL_SING_TXT_MAX;
                if (7u + tlen <= n) {
                    char sb[UL_SING_TXT_MAX + 1u];
                    uint32_t k;
                    for (k = 0u; k < tlen; k++) sb[k] = (char)(a[7u + k] & 127u);
                    sb[tlen] = 0;
                    ul_sing_set_text(ti, sb, (int32_t)sg->lang);
                }
            } else {
                ul_sing_reparse(ti);
            }
            ui.force = 1;
        }
        ed_b(74u);
        ed_b(ti & 127u);
        ed_b(sg->lang % SING_LANG_N);
        ed_b(sg->adv_mode % SING_ADV_N);
        ed_b(sg->speed & 127u);
        ed_b(sg->txt_len & 127u);
        ed_b(sg->unit_cnt & 127u);
        ed_b(rt->cursor & 127u);
        ed_b(rt->last_unit & 127u);
        return 1;
    }
    if (op == 75u) { /* Lote L3 HYPER8: [75, act(0=get,1=set_cell,2=set_op,3=set_morph_slot,4=set_custom), trk, ...] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_h8_trk_t *hc = &ul_h8_cfg[ti];
        if (act == 1u && n >= 6u) {
            uint32_t d = a[3] % H8_NOP, s = a[4] % H8_NOP;
            hc->mat[d][s] = (uint8_t)clamp(a[5], 0, 127);
            if (n >= 7u) hc->direct_out[d] = (uint8_t)clamp(a[6], 0, 127);
            hc->active_custom = 1u;
            h8_preset_seen[ti] = 0;
            h8_eff[ti].ok = 0u;
            ui.force = 1;
        } else if (act == 2u && n >= 8u) {
            uint32_t k = a[3] % H8_NOP;
            hc->op[k].wave   = (uint8_t)(a[4] % H8W_N);
            hc->op[k].mode   = (uint8_t)(a[5] % H8M_N);
            hc->op[k].coarse = (uint8_t)clamp(a[6], 0, 31);
            hc->op[k].level  = (uint8_t)clamp(a[7], 0, 127);
            h8_eff[ti].ok = 0u;
            ui.force = 1;
        } else if (act == 3u && n >= 5u) {
            uint32_t sl = a[3] % H8_MORPH_SLOTS;
            hc->morph_algs[sl] = (uint8_t)(a[4] % H8_NALG);
            hc->active_custom = 0u;
            h8_eff[ti].ok = 0u;
            ui.force = 1;
        } else if (act == 4u && n >= 4u) {
            hc->active_custom = a[3] ? 1u : 0u;
            h8_eff[ti].ok = 0u;
            ui.force = 1;
        }
        ed_b(75u);
        ed_b(ti & 127u);
        ed_b(hc->active_custom & 1u);
        ed_b(hc->op[0].wave % H8W_N);
        ed_b(hc->op[0].mode % H8M_N);
        ed_b(hc->op[1].mode % H8M_N);
        ed_b(hc->morph_algs[0] % H8_NALG);
        ed_b(hc->morph_algs[7] % H8_NALG);
        ed_b(hc->direct_out[0] & 127u);
        return 1;
    }
    if (op == 76u) { /* Lotes L4 & L5 Voice Pro + Step LFO: [76, act, trk, ...] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        ul_lv_cfg_t *lv = &ul_lv_cfg[ti];
        const ul_lv_rt_t *rt = &ul_lv_rt[ti];
        if (act == 1u) {
            if (n >= 4u) lv->pan_map = (uint8_t)(a[3] % PMAP_N);
            if (n >= 5u) lv->vmod_mode = (uint8_t)(a[4] % VMOD_N);
            if (n >= 6u) lv->vmod_amt = (uint8_t)clamp(a[5], 0, 100);
            if (n >= 7u) lv->snap_mode = a[6] ? 1u : 0u;
            ui.force = 1;
        } else if (act == 2u) {
            if (n >= 4u) { lv->step_lfo_mode = (uint8_t)(a[3] % 3u); ul_l5_ensure_pattern(ti); }
            if (n >= 5u) lv->step_lfo_len = (uint8_t)(a[4] == 0u ? 16u : clamp(a[4], 2, (int32_t)UL_LFO_STEP_N));
            if (n >= 6u) lv->step_lfo_adv = a[5] ? 1u : 0u;
            if (n >= 7u) lv->step_lfo_slew = (uint8_t)clamp(a[6], 0, 100);
            if (n >= 8u) lv->lfo_stagger = (uint8_t)clamp(a[7], 0, 100);
            if (n >= 9u) lv->env_quant = (uint8_t)clamp(a[8], 0, 64);
            if (n >= 10u) lv->env_loop = a[9] ? 1u : 0u;
            ui.force = 1;
        } else if (act == 3u && n >= 5u) {
            uint32_t st = a[3] % UL_LFO_STEP_N;
            lv->step_lfo_val[st] = (int8_t)clamp((int32_t)a[4] - 64, -64, 63);
            ui.force = 1;
        } else if (act == 4u && n >= 5u) {
            uint32_t vi = a[3] % NVOICE;
            lv->vmod_val[vi] = (int8_t)clamp((int32_t)a[4] - 64, -64, 63);
            ui.force = 1;
        }
        int32_t slq = ul_l5_step_lfo_q15(ti, trk[ti].lfo_ph);
        ed_b(76u);
        ed_b(ti & 127u);
        ed_b(lv->pan_map % PMAP_N);
        ed_b(lv->vmod_mode % VMOD_N);
        ed_b(lv->vmod_amt & 127u);
        ed_b(lv->snap_mode & 1u);
        ed_b(lv->step_lfo_mode % 3u);
        ed_b(lv->step_lfo_len & 127u);
        ed_b(lv->step_lfo_adv & 1u);
        ed_b(lv->lfo_stagger & 127u);
        ed_b(lv->env_quant & 127u);
        ed_b(lv->env_loop & 1u);
        ed_b(rt->sost_on & 1u);
        ed_b(rt->sost_mask & 127u);
        ed_b((uint32_t)clamp((int32_t)rt->v_pan[0] + 64, 0, 127));
        ed_b((uint32_t)clamp((int32_t)rt->v_pan[1] + 64, 0, 127));
        ed_b(rt->step_pos & 127u);
        ed_b((uint32_t)clamp(slq / 512 + 64, 0, 127));
        return 1;
    }
    if (op == 77u) { /* Lote UI-1 VIEW & layout geometry: [77, act(0=get,1=set), on(0/1)] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        if (act == 1u && n >= 3u)
            ul_view_set(a[2] ? 1u : 0u);
        ul_lay_sync();
        ed_b(77u);
        ed_b(ul_lay.view_mode & 127u);
        ed_b(ul_lay.rows_shown & 127u);
        ed_b(ul_lay.card_y & 127u);
        ed_b(ul_lay.card_h & 127u);
        ed_b(ul_lay.card2_y & 127u);
        ed_b(ul_lay.card2_h & 127u);
        ed_b(ul_lay.graph_y & 127u);
        ed_b((ul_lay.graph_y >> 7) & 127u);
        ed_b(ul_lay.graph_h & 127u);
        ed_b(ul_lay.comp_page == 0xFFu ? 127u : (ul_lay.comp_page & 127u));
        ed_b(ul_lay.scr_w & 127u);
        ed_b((ul_lay.scr_w >> 7) & 127u);
        ed_b(ul_lay.scr_h & 127u);
        ed_b((ul_lay.scr_h >> 7) & 127u);
        ed_b(ul_lay.graph_x & 127u);
        ed_b((ul_lay.graph_x >> 7) & 127u);
        ed_b(ul_lay.foot_y & 127u);
        ed_b((ul_lay.foot_y >> 7) & 127u);
        ed_b((ul_lay.graph_h >> 7) & 127u);
        return 1;
    }
    if (op == 78u) { /* Lote UI-2 fb1 control & pixel inspect: [78, act, ...] */
        uint32_t act = n >= 2u ? a[1] : 0u;
        if (act == 1u && n >= 6u) {
            int32_t rw = (int32_t)((uint32_t)a[2] | ((uint32_t)a[3] << 7));
            int32_t rh = (int32_t)((uint32_t)a[4] | ((uint32_t)a[5] << 7));
            (void)ul_fb_resize(rw, rh);
        }
#ifdef RFM1_FB1_H
        if (act == 2u && n >= 6u) {
            uint32_t px = (uint32_t)a[2] | ((uint32_t)a[3] << 7);
            uint32_t py = (uint32_t)a[4] | ((uint32_t)a[5] << 7);
            uint16_t val = (px < web_fb_w && py < web_fb_h) ? web_fb[py * web_fb_w + px] : 0u;
            ed_b(78u);
            ed_b(val & 127u);
            ed_b((val >> 7) & 127u);
            ed_b((val >> 14) & 3u);
            return 1;
        }
        if (act == 3u && n >= 10u) {
            uint32_t rx = (uint32_t)a[2] | ((uint32_t)a[3] << 7);
            uint32_t ry = (uint32_t)a[4] | ((uint32_t)a[5] << 7);
            uint32_t rw = (uint32_t)a[6] | ((uint32_t)a[7] << 7);
            uint32_t rh = (uint32_t)a[8] | ((uint32_t)a[9] << 7);
            uint16_t bg_sw = (uint16_t)((T_BG >> 8) | (T_BG << 8));
            uint32_t non_bg = 0u, trans = 0u, h = 2166136261u, j, i;
            ui_draw();
            for (j = 0; j < rh && ry + j < web_fb_h; j++) {
                uint16_t prev = bg_sw;
                for (i = 0; i < rw && rx + i < web_fb_w; i++) {
                    uint16_t p = web_fb[(ry + j) * web_fb_w + rx + i];
                    if (p != bg_sw) non_bg++;
                    if (i && p != prev) trans++;
                    prev = p;
                    h = (h ^ p) * 16777619u;
                }
            }
            ed_b(78u);
            ed_b(non_bg & 127u);
            ed_b((non_bg >> 7) & 127u);
            ed_b((non_bg >> 14) & 127u);
            ed_b(trans & 127u);
            ed_b((trans >> 7) & 127u);
            ed_b(h & 127u);
            ed_b((h >> 7) & 127u);
            return 1;
        }
        ed_b(78u);
        ed_b(web_fb_w & 127u);
        ed_b((web_fb_w >> 7) & 127u);
        ed_b(web_fb_h & 127u);
        ed_b((web_fb_h >> 7) & 127u);
        ed_b(web_draws & 127u);
        ed_b((web_draws >> 7) & 127u);
        ed_b(ul_view_wide() ? 1u : 0u);
#else
        ed_b(78u);
        ed_b(ul_lay.scr_w & 127u);
        ed_b((ul_lay.scr_w >> 7) & 127u);
        ed_b(ul_lay.scr_h & 127u);
        ed_b((ul_lay.scr_h >> 7) & 127u);
        ed_b(0u);
        ed_b(0u);
        ed_b(ul_view_wide() ? 1u : 0u);
#endif
        return 1;
    }
    if (op == 79u) { /* Lote L6 + v0.39 Scala .scl & .kbm microtuning diagnostics & control */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        if (sub == 1u && n >= 4u) {
            uint32_t total = TS_MICRO_COUNT + 2u + ul_scala_count();
            ts_cfg.trk[ti].micro_scl = (uint8_t)(a[3] < total ? a[3] : 0u);
            ui.force = 1;
        } else if (sub == 2u && n >= 6u) {
            uint8_t slot = 0u;
            int rv = ul_scala_import_dedup(a + 2u, n - 2u, "syx.scl", &slot);
            ed_b(79u);
            ed_b(2u);
            ed_b(rv >= 0 ? 1u : 0u);
            ed_b(slot & 127u);
            ed_b(ul_scala_count() & 127u);
            ui.force = 1;
            return 1;
        } else if (sub == 3u && n >= 4u) {
            int32_t c10 = ts_micro_pitch_c10(ti, &trk[ti], a[3], 0);
            uint32_t u = (uint32_t)(c10 + 16384);
            ed_b(79u);
            ed_b(3u);
            ed_b((u >> 14) & 127u);
            ed_b((u >> 7) & 127u);
            ed_b(u & 127u);
            return 1;
        } else if (sub == 4u && n >= 6u) {
            uint8_t slot = 0u;
            int rv = ul_kbm_import_dedup(a + 2u, n - 2u, "syx.kbm", &slot);
            ed_b(79u);
            ed_b(4u);
            ed_b(rv >= 0 ? 1u : 0u);
            ed_b(slot & 127u);
            ed_b(ul_kbm_count() & 127u);
            ui.force = 1;
            return 1;
        } else if (sub == 5u && n >= 4u) {
            uint32_t ktot = 1u + ul_kbm_count();
            ul_kbm_sel[ti] = (uint8_t)(a[3] < ktot ? a[3] : 0u);
            ui.force = 1;
        } else if (sub == 6u) {
            uint32_t ks = ul_kbm_sel[ti];
            const ul_kbm_map_t *km = (ks && ks <= ul_kbm_count()) ? &ul_kbm_bank[ks - 1u] : 0;
            uint32_t qn = n >= 4u ? a[3] : 60u;
            int mapped = 1;
            int32_t s_slot = ts_cfg.trk[ti].micro_scl >= TS_MICRO_COUNT + 2u
                           ? (int32_t)(ts_cfg.trk[ti].micro_scl - (TS_MICRO_COUNT + 2u)) : -1;
            int32_t c10 = ul_scala_kbm_pitch_c10(ti, s_slot, trk[ti].p[P_ROOT], trk[ti].p[P_TRANS], (uint8_t)qn, &mapped);
            uint32_t u = (uint32_t)(c10 + 16384);
            ed_b(79u);
            ed_b(6u);
            ed_b(ul_kbm_count() & 127u);
            ed_b(ks & 127u);
            ed_b(km ? (km->ref_note & 127u) : 69u);
            ed_b(km ? (km->map_size & 127u) : 0u);
            ed_b(mapped ? 1u : 0u);
            ed_b((u >> 14) & 127u);
            ed_b((u >> 7) & 127u);
            ed_b(u & 127u);
            return 1;
        } else if (sub == 7u) {
            /* v5.32 Sethares Timbre-Scale Coupling for #90 ADDITIVE-64:
             * [79, 7, ti] -> get; [79, 7, ti, on(0/1)] -> set */
#ifdef UNLEASHED_ENG_ADDITIVE64_C
            if (n >= 4u) {
                ul_add64_set_sethares(ti, (uint8_t)(a[3] ? 1u : 0u));
                ui.force = 1;
            }
            ed_b(79u); ed_b(7u); ed_b(ti & 127u); ed_b(ul_add64_sethares[ti] & 1u);
#else
            ed_b(79u); ed_b(7u); ed_b(ti & 127u); ed_b(0u);
#endif
            return 1;
        } else if (sub == 8u) {
            /* v5.32 Active microtonal status query:
             * [79, 8, ti] -> [79, 8, ti, micro_scl, count, period_hi, period_mid, period_lo, sethares, scala_cnt, kbm_cnt, kbm_sel] */
            uint32_t ms = ts_cfg.trk[ti].micro_scl;
            uint32_t cnt = 12u;
            int32_t pc100 = 120000;
            if (ms >= 1u && ms <= TS_MICRO_COUNT) {
                cnt = TS_MICRO_SCALE[ms - 1u].count;
                pc100 = TS_MICRO_SCALE[ms - 1u].pitch[cnt];
            } else if (ms >= TS_MICRO_COUNT + 2u) {
                uint32_t sl = ms - (TS_MICRO_COUNT + 2u);
                if (sl < ul_scala_count() && ul_scala_bank[sl].valid) {
                    cnt = ul_scala_bank[sl].count;
                    pc100 = ul_scala_bank[sl].pitch[cnt];
                }
            }
            uint32_t pu = (uint32_t)clamp(pc100, 0, 400000);
            uint32_t seth = 0u;
#ifdef UNLEASHED_ENG_ADDITIVE64_C
            seth = ul_add64_sethares[ti] & 1u;
#endif
            ed_b(79u); ed_b(8u); ed_b(ti & 127u);
            ed_b(ms & 127u);
            ed_b(cnt & 127u);
            ed_b((pu >> 14) & 127u);
            ed_b((pu >> 7) & 127u);
            ed_b(pu & 127u);
            ed_b(seth);
            ed_b(ul_scala_count() & 127u);
            ed_b(ul_kbm_count() & 127u);
            ed_b(ul_kbm_sel[ti] & 127u);
            return 1;
        }
        {
            uint32_t p0 = ul_scala_count() ? (uint32_t)clamp(ul_scala_bank[0].pitch[ul_scala_bank[0].count], 0, 260000) : 0u;
            ed_b(79u);
            ed_b(ul_scala_count() & 127u);
            ed_b(ts_cfg.trk[ti].micro_scl & 127u);
            ed_b(ul_scala_count() ? (ul_scala_bank[0].count & 127u) : 0u);
            ed_b((p0 >> 14) & 127u);
            ed_b((p0 >> 7) & 127u);
            ed_b(p0 & 127u);
        }
        return 1;
    }
    if (op == 80u) { /* Lote L6 + UI-3 parity diagnostics: [80, sub, trk, ...] */
        uint32_t sub = n >= 2u ? a[1] : 0u;
        uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
        if (sub == 1u && n >= 4u) {
            ul_arp_cfg[ti].step_drift = (uint8_t)clamp((int32_t)a[3], 0, 100);
            ui.force = 1;
        } else if (sub == 2u && n >= 5u) {
            uint32_t gap = ((uint32_t)a[3] << 7) | (uint32_t)a[4];
            ul_arp_rt[ti].tap_last_ms = fm1_ms - gap;
            ul_arp_rhythm_tap(&trk[ti]);
            ed_b(80u);
            ed_b(2u);
            ed_b((uint32_t)trk[ti].p[P_ARATE] & 127u);
            ed_b((ul_arp_rt[ti].tap_bpm >> 7) & 127u);
            ed_b(ul_arp_rt[ti].tap_bpm & 127u);
            return 1;
        }
        ed_b(80u);
        ed_b(0u);
        ed_b(ul_arp_cfg[ti].step_drift & 127u);
        ed_b((ul_arp_rt[ti].tap_bpm >> 7) & 127u);
        ed_b(ul_arp_rt[ti].tap_bpm & 127u);
        ed_b((ul_lay.graph_w >> 7) & 127u);
        ed_b(ul_lay.graph_w & 127u);
        ed_b((ul_lay.graph_h >> 7) & 127u);
        ed_b(ul_lay.graph_h & 127u);
        ed_b(((uint32_t)clamp(ul_scmp_gain_q15[ti], 0, 32767) >> 8) & 127u);
        ed_b(FS1_KIND_N & 127u);
        ed_b(((uint32_t)((int32_t)ul_mac_v[ti][5] + 100) >> 1) & 127u);
        return 1;
    }
    if (op == 81u) { /* Punto 3 touch1 diagnostics: [81, kind, x_lo, x_hi, y_lo, y_hi] */
        int32_t kind = n >= 2u ? (int32_t)a[1] : 0;
        int32_t tx = n >= 4u ? (int32_t)(a[2] | (a[3] << 7)) : 0;
        int32_t ty = n >= 6u ? (int32_t)(a[4] | (a[5] << 7)) : 0;
        int32_t handled = ul_touch_event(kind, tx, ty, 0);
        uint32_t ti = song.sel % NTRK;
        if (handled)
            ui_draw();
        ed_b(81u);
        ed_b(handled ? 1u : 0u);
        ed_b(ui.hot_col & 127u);
        ed_b(ti & 127u);
        ed_b((uint32_t)(ul_xyz_cfg[ti].x_off + 64) & 127u);
        ed_b((uint32_t)(ul_xyz_cfg[ti].y_off + 64) & 127u);
        return 1;
    }

    ed_b(op);
    ed_b(1u);
    return 1;
}
