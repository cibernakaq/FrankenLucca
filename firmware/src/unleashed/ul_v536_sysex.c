/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.36 Collision-Free SysEx Handlers (ED_CRV op 94 sub 36..43):
 *   sub 36: Unified FX Rack (INS1/2/3 type/A/B/C/mix + ul_fx_route topo/split/pre/send2send/master width/EQ)
 *   sub 37: Global Sends & Master FX (Chorus/Delay/Reverb/Afterburner/Master Comp/Duck/Vinyl/Mic Bus)
 *   sub 38: Universal ENV Pro (Amp/ENV2 DAHDSR/curve/vel/key/rel_trig + Envelope Follower Pro)
 *   sub 39: MSEG 8-pt sync/loop/dur & Shaper 16-node bulk GET/SET
 *   sub 40: Track LFO 1/2 + Poly-LFO (GLOBAL/POLY, oneshot, delay, dotted) GET/SET
 *   sub 41: SMAT 40 Extended Sync (CTRL/CAMT/VCA/VIA/Key Lo-Hi/Slew GET/SET)
 *   sub 42: ARP Core + Pro + Rhythm Lane 16-step + Vel Contour + Sync + 8 Snapshots (replaces CC 90)
 *   sub 43: FX Pads 27-slot Extended (full 32-bit mask incl. DJFX/BRAKE/GATE/DUB)
 *
 * Included from editor_crv.c inside ed_crv_handle() dispatch. Zero heap, zero locks.
 */
#ifndef UNLEASHED_UL_V536_SYSEX_C
#define UNLEASHED_UL_V536_SYSEX_C

/* v5.38: Shared keyboard-free SEQ UTIL executor (called by both op 94 sub 44 and Core UI) */
static step_t   ul_su_clip_step __attribute__((section(".pool")));
static step_t   ul_su_clip_page[16] __attribute__((section(".pool")));
static uint8_t  ul_su_clip_flags __attribute__((section(".pool"))); /* bit0=step, bit1=page */

static uint8_t ul_seq_util_exec(uint32_t ti, uint32_t act, uint32_t a0, uint32_t a1)
{
    uint32_t abs_st = ((a1 & 7u) << 7) | (a0 & 0x7Fu);
    track_t *t = &trk[ti & 7u];
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint8_t rc = 0u;
    static const uint8_t ACT_TO_TL[13] = {
        TL_CLEAR, TL_REV, TL_LEFT, TL_RIGHT, TL_RANDOM, TL_COOK, TL_BEAT,
        TL_DOUBLE, TL_HALF, TL_LCLR, TL_LREV, TL_LFILL, TL_LRND
    };
    if (act <= 12u) {
        if (!tl_do(t, ACT_TO_TL[act], a0 & 7u))
            rc = 1u;
        ui.force = 1;
    } else if (act == 13u) { /* CLR_STEP */
        if (abs_st < NSTEP) {
            tl_undo_take(t);
            step_clear(&t->step[abs_st]);
#if FELUCCA_UNLEASHED
            sk_step_clear_ext(ti & 7u, abs_st);
#endif
            (void)motion_clear_locks(t, abs_st);
            ui.force = 1;
        } else rc = 1u;
    } else if (act == 14u) { /* CLR_PAGE */
        uint32_t base = (a0 & 63u) * 16u;
        if (base < NSTEP) {
            tl_undo_take(t);
            for (uint32_t k = 0u; k < 16u && base + k < NSTEP; k++) {
                step_clear(&t->step[base + k]);
#if FELUCCA_UNLEASHED
                sk_step_clear_ext(ti & 7u, base + k);
#endif
                (void)motion_clear_locks(t, base + k);
            }
            ui.force = 1;
        } else rc = 1u;
    } else if (act == 15u) { /* CPY_STEP */
        if (abs_st < NSTEP) {
            ul_su_clip_step = t->step[abs_st];
            ul_su_clip_flags |= 1u;
        } else rc = 1u;
    } else if (act == 16u) { /* PST_STEP */
        if ((ul_su_clip_flags & 1u) && abs_st < NSTEP) {
            tl_undo_take(t);
            t->step[abs_st] = ul_su_clip_step;
            ui.force = 1;
        } else rc = 1u;
    } else if (act == 17u) { /* CPY_PAGE */
        uint32_t base = (a0 & 63u) * 16u;
        if (base < NSTEP) {
            for (uint32_t k = 0u; k < 16u && base + k < NSTEP; k++)
                ul_su_clip_page[k] = t->step[base + k];
            ul_su_clip_flags |= 2u;
        } else rc = 1u;
    } else if (act == 18u) { /* PST_PAGE */
        uint32_t base = (a0 & 63u) * 16u;
        if ((ul_su_clip_flags & 2u) && base < NSTEP) {
            tl_undo_take(t);
            for (uint32_t k = 0u; k < 16u && base + k < NSTEP; k++)
                t->step[base + k] = ul_su_clip_page[k];
            ui.force = 1;
        } else rc = 1u;
    } else if (act == 19u) { /* CLR_LOCKS */
        tl_undo_take(t);
        if (a0 == 127u && a1 == 0u) {
            for (uint32_t k = 0u; k < len && k < NSTEP; k++)
                (void)motion_clear_locks(t, k);
        } else if (abs_st < NSTEP) {
            (void)motion_clear_locks(t, abs_st);
        } else rc = 1u;
        ui.force = 1;
    } else if (act == 20u) { /* UNDO */
        undo_swap();
        ui.force = 1;
    } else {
        rc = 1u;
    }
    return rc;
}

static int ul_v536_sysex_handle(const uint8_t *a, uint32_t n)
{
    uint32_t sub = a[1];

    /* sub 36: Unified FX Rack & Routing */
    if (sub == 36u) {
        uint32_t act = (n >= 3u) ? (uint32_t)(a[2] & 0x7Fu) : 0u;
        uint32_t ti  = (n >= 4u) ? (uint32_t)(a[3] & 7u) : (uint32_t)(song.sel % NTRK);
        track_t *t = &trk[ti];
        if (act == 1u && n >= 9u) {
            /* Set INS1: [94, 36, 1, ti, type, a, b, c, mix] */
            t->p[P_ITYPE] = (int16_t)clamp((int32_t)a[4], 0, (int32_t)IT_N - 1);
            t->p[P_IA]    = (int16_t)(a[5] & 0x7Fu);
            t->p[P_IB]    = (int16_t)(a[6] & 0x7Fu);
            t->p[P_IC]    = (int16_t)(a[7] & 0x7Fu);
            t->p[P_IMIX]  = (int16_t)(a[8] & 0x7Fu);
            ui.force = 1;
        } else if (act == 2u && n >= 9u) {
            /* Set INS2 */
            ul_ext.ins2[ti].type = (uint8_t)clamp((int32_t)a[4], 0, (int32_t)IT_N - 1);
            ul_ext.ins2[ti].a    = (uint8_t)(a[5] & 0x7Fu);
            ul_ext.ins2[ti].b    = (uint8_t)(a[6] & 0x7Fu);
            ul_ext.ins2[ti].c    = (uint8_t)(a[7] & 0x7Fu);
            ul_ext.ins2[ti].mix  = (uint8_t)(a[8] & 0x7Fu);
            ui.force = 1;
        } else if (act == 3u && n >= 9u) {
            /* Set INS3 */
            ul_ins3[ti].type = (uint8_t)clamp((int32_t)a[4], 0, (int32_t)IT_N - 1);
            ul_ins3[ti].a    = (uint8_t)(a[5] & 0x7Fu);
            ul_ins3[ti].b    = (uint8_t)(a[6] & 0x7Fu);
            ul_ins3[ti].c    = (uint8_t)(a[7] & 0x7Fu);
            ul_ins3[ti].mix  = (uint8_t)(a[8] & 0x7Fu);
            ui.force = 1;
        } else if (act == 4u && n >= 10u) {
            /* Set Routing: [94, 36, 4, ti, topo(0..3), split_idx, send_pre, dly_to_rev, cho_to_dly, master_width] */
            ul_fx_route.ins_topo[ti]  = (uint8_t)(a[4] & 3u);
            ul_fx_route.split_idx[ti] = (uint8_t)(a[5] & 0x7Fu);
            ul_fx_route.send_pre[ti]  = (uint8_t)(a[6] & 7u);
            ul_fx_route.dly_to_rev    = (uint8_t)(a[7] & 0x7Fu);
            ul_fx_route.cho_to_dly    = (uint8_t)(a[8] & 0x7Fu);
            ul_fx_route.master_width  = (uint8_t)(a[9] & 0x7Fu);
            if (n >= 13u) {
                ul_fx_route.master_eq_lo  = (int8_t)clamp((int32_t)a[10] - 64, -12, 12);
                ul_fx_route.master_eq_mid = (int8_t)clamp((int32_t)a[11] - 64, -12, 12);
                ul_fx_route.master_eq_hi  = (int8_t)clamp((int32_t)a[12] - 64, -12, 12);
            }
            ui.force = 1;
        }
        ed_b(94u); ed_b(36u); ed_b(act & 0x7Fu); ed_b(ti & 7u);
        ed_b((uint32_t)clamp(t->p[P_ITYPE], 0, 127));
        ed_b((uint32_t)clamp(t->p[P_IA], 0, 127));
        ed_b((uint32_t)clamp(t->p[P_IB], 0, 127));
        ed_b((uint32_t)clamp(t->p[P_IC], 0, 127));
        ed_b((uint32_t)clamp(t->p[P_IMIX], 0, 127));
        ed_b(ul_ext.ins2[ti].type & 0x7Fu);
        ed_b(ul_ext.ins2[ti].mix & 0x7Fu);
        ed_b(ul_ins3[ti].type & 0x7Fu);
        ed_b(ul_ins3[ti].mix & 0x7Fu);
        ed_b(ul_fx_route.ins_topo[ti] & 3u);
        ed_b(ul_fx_route.dly_to_rev & 0x7Fu);
        ed_b(ul_fx_route.master_width & 0x7Fu);
        return 1;
    }

    /* sub 37: Global Sends & Master FX full GET/SET */
    if (sub == 37u) {
        uint32_t act = (n >= 3u) ? (uint32_t)(a[2] & 0x7Fu) : 0u;
        if (act == 1u && n >= 10u) {
            song.g[G_RTYPE] = (int16_t)clamp((int32_t)a[3], 0, 16);
            song.g[G_RSIZE] = (int16_t)(a[4] & 0x7Fu);
            song.g[G_RDAMP] = (int16_t)(a[5] & 0x7Fu);
            song.g[G_DTIME] = (int16_t)clamp((int32_t)a[6], 0, 9);
            song.g[G_DFDBK] = (int16_t)(a[7] & 0x7Fu);
            song.g[G_DRLVL] = (int16_t)clamp((int32_t)a[8], 0, 5);
            song.g[G_DRREV] = (int16_t)(a[9] & 0x7Fu);
            ui.force = 1;
        }
        ed_b(94u); ed_b(37u); ed_b(act & 0x7Fu);
        ed_b((uint32_t)clamp(song.g[G_RTYPE], 0, 127));
        ed_b((uint32_t)clamp(song.g[G_RSIZE], 0, 127));
        ed_b((uint32_t)clamp(song.g[G_RDAMP], 0, 127));
        ed_b((uint32_t)clamp(song.g[G_DTIME], 0, 127));
        ed_b((uint32_t)clamp(song.g[G_DFDBK], 0, 127));
        ed_b((uint32_t)clamp(song.g[G_DRLVL], 0, 127));
        ed_b((uint32_t)clamp(song.g[G_DRREV], 0, 127));
        ed_b(ul_vinyl_on & 1u);
        ed_b(ul_vinyl_amt & 0x7Fu);
        ed_b(ul_mic_bus.enabled & 1u);
        ed_b(ul_mic_bus.gain & 0x7Fu);
        return 1;
    }

    /* sub 38: Universal ENV Pro + ENV Follower Pro */
    if (sub == 38u) {
        uint32_t act = (n >= 3u) ? (uint32_t)(a[2] & 0x7Fu) : 0u;
        uint32_t ti  = (n >= 4u) ? (uint32_t)(a[3] & 7u) : (uint32_t)(song.sel % NTRK);
        uint32_t ei  = (n >= 5u) ? (uint32_t)(a[4] & 1u) : 0u;
        if (act == 1u && n >= 11u) {
            ul_env_pro[ti][ei].delay_ms   = (uint8_t)(a[5] & 0x7Fu);
            ul_env_pro[ti][ei].hold_ms    = (uint8_t)(a[6] & 0x7Fu);
            ul_env_pro[ti][ei].curve      = (uint8_t)clamp((int32_t)a[7], 0, (int32_t)UL_ENV_CRV_N - 1);
            ul_env_pro[ti][ei].vel_to_atk = (int8_t)clamp((int32_t)a[8] - 64, -64, 63);
            ul_env_pro[ti][ei].key_to_dec = (int8_t)clamp((int32_t)a[9] - 64, -64, 63);
            ul_env_pro[ti][ei].rel_trig   = (uint8_t)(a[10] & 1u);
            ui.force = 1;
        } else if (act == 2u && n >= 8u) {
            ul_envf_pro[ti].src  = (uint8_t)clamp((int32_t)a[4], 0, 9);
            ul_envf_pro[ti].atk  = (uint8_t)(a[5] & 0x7Fu);
            ul_envf_pro[ti].rel  = (uint8_t)(a[6] & 0x7Fu);
            ul_envf_pro[ti].gain = (uint8_t)(a[7] & 0x7Fu);
            ui.force = 1;
        }
        ed_b(94u); ed_b(38u); ed_b(act & 0x7Fu); ed_b(ti & 7u); ed_b(ei & 1u);
        ed_b(ul_env_pro[ti][ei].delay_ms & 0x7Fu);
        ed_b(ul_env_pro[ti][ei].hold_ms & 0x7Fu);
        ed_b(ul_env_pro[ti][ei].curve & 0x7Fu);
        ed_b((uint32_t)(ul_env_pro[ti][ei].vel_to_atk + 64) & 0x7Fu);
        ed_b((uint32_t)(ul_env_pro[ti][ei].key_to_dec + 64) & 0x7Fu);
        ed_b(ul_env_pro[ti][ei].rel_trig & 1u);
        ed_b(ul_envf_pro[ti].src & 0x7Fu);
        return 1;
    }

    /* sub 39: MSEG 8-pt sync/mode/rate/loop */
    if (sub == 39u) {
        uint32_t act = (n >= 3u) ? (uint32_t)(a[2] & 0x7Fu) : 0u;
        uint32_t ti  = (n >= 4u) ? (uint32_t)(a[3] & 7u) : (uint32_t)(song.sel % NTRK);
        if (act == 1u && n >= 8u) {
            ul_mseg_cfg[ti].mode   = (uint8_t)clamp((int32_t)a[4], 0, 3);
            ul_mseg_cfg[ti].rate   = (uint8_t)(a[5] & 0x7Fu);
            ul_mseg_sync[ti]       = (uint8_t)clamp((int32_t)a[6], 0, 8);
            ul_mseg_cfg[ti].loop_e = (uint8_t)clamp((int32_t)a[7], 1, 7);
            ui.force = 1;
        }
        ed_b(94u); ed_b(39u); ed_b(act & 0x7Fu); ed_b(ti & 7u);
        ed_b(ul_mseg_cfg[ti].mode & 3u);
        ed_b(ul_mseg_cfg[ti].rate & 0x7Fu);
        ed_b(ul_mseg_sync[ti] & 0x7Fu);
        ed_b(ul_mseg_cfg[ti].loop_e & 7u);
        return 1;
    }

    /* sub 40: Track LFO 1/2 + Poly-LFO / One-Shot / Delay / Dotted */
    if (sub == 40u) {
        uint32_t act = (n >= 3u) ? (uint32_t)(a[2] & 0x7Fu) : 0u;
        uint32_t ti  = (n >= 4u) ? (uint32_t)(a[3] & 7u) : (uint32_t)(song.sel % NTRK);
        uint32_t li  = (n >= 5u) ? (uint32_t)(a[4] & 1u) : 0u;
        track_t *t = &trk[ti];
        if (act == 1u && n >= 10u) {
            ul_lfo_pro[ti][li].poly_mode = (uint8_t)(a[5] & 1u);
            ul_lfo_pro[ti][li].oneshot   = (uint8_t)(a[6] & 1u);
            ul_lfo_pro[ti][li].delay_ms  = (uint8_t)(a[7] & 0x7Fu);
            ul_lfo_pro[ti][li].dotted    = (uint8_t)(a[8] & 3u);
            if (li == 0u) t->p[P_LWAVE] = (int16_t)clamp((int32_t)a[9], 0, 10);
            else          lfo2_cfg[ti].p[L2_WAVE] = (uint8_t)clamp((int32_t)a[9], 0, 10);
            ui.force = 1;
        }
        ed_b(94u); ed_b(40u); ed_b(act & 0x7Fu); ed_b(ti & 7u); ed_b(li & 1u);
        ed_b(ul_lfo_pro[ti][li].poly_mode & 1u);
        ed_b(ul_lfo_pro[ti][li].oneshot & 1u);
        ed_b(ul_lfo_pro[ti][li].delay_ms & 0x7Fu);
        ed_b(ul_lfo_pro[ti][li].dotted & 3u);
        ed_b(li == 0u ? (uint32_t)clamp(t->p[P_LWAVE], 0, 10) : (uint32_t)lfo2_cfg[ti].p[L2_WAVE]);
        ed_b(li == 0u ? (uint32_t)clamp(t->p[P_LRATE], 0, 127) : (uint32_t)lfo2_cfg[ti].p[L2_RATE]);
        return 1;
    }

    /* sub 41: SMAT 40 Extended Sync (CTRL/CAMT/VIA/Key Lo-Hi/Slew) */
    if (sub == 41u) {
        uint32_t act = (n >= 3u) ? (uint32_t)(a[2] & 0x7Fu) : 0u;
        uint32_t ti  = (n >= 4u) ? (uint32_t)(a[3] & 7u) : (uint32_t)(song.sel % NTRK);
        uint32_t sl  = (n >= 5u) ? (uint32_t)clamp((int32_t)a[4], 0, (int32_t)UL_SMAT_SLOTS - 1) : 0u;
        if (act == 1u && n >= 11u) {
            ul_smat[ti][sl].ctrl_src = (uint8_t)(a[5] & 0x7Fu);
            ul_smat[ti][sl].ctrl_amt = (int8_t)clamp((int32_t)a[6] - 64, -64, 63);
            ul_smat_via[ti][sl]      = (uint8_t)(a[7] & 0x7Fu);
            ul_smat_key_lo[ti][sl]   = (uint8_t)(a[8] & 0x7Fu);
            ul_smat_key_hi[ti][sl]   = (uint8_t)(a[9] & 0x7Fu);
            ul_smat_slew[ti][sl]     = (uint8_t)(a[10] & 0x7Fu);
            ul_smat_refresh_flags(ti);
            ui.force = 1;
        }
        ed_b(94u); ed_b(41u); ed_b(act & 0x7Fu); ed_b(ti & 7u); ed_b(sl & 0x7Fu);
        ed_b(ul_smat[ti][sl].ctrl_src & 0x7Fu);
        ed_b((uint32_t)clamp((int32_t)ul_smat[ti][sl].ctrl_amt + 64, 0, 127));
        ed_b(ul_smat_via[ti][sl] & 0x7Fu);
        ed_b(ul_smat_key_lo[ti][sl] & 0x7Fu);
        ed_b(ul_smat_key_hi[ti][sl] & 0x7Fu);
        ed_b(ul_smat_slew[ti][sl] & 0x7Fu);
        return 1;
    }

    /* sub 42: ARP Core + Pro + Rhythm Lane + Vel Contour + Sync + 8 Snapshots (replaces CC 90) */
    if (sub == 42u) {
        uint32_t act = (n >= 3u) ? (uint32_t)(a[2] & 0x7Fu) : 0u;
        uint32_t ti  = (n >= 4u) ? (uint32_t)(a[3] & 7u) : (uint32_t)(song.sel % NTRK);
        track_t *t = &trk[ti];
        if (act == 1u && n >= 11u) {
            t->p[P_AMODE] = (int16_t)clamp((int32_t)a[4], 0, (int32_t)(sizeof(N_AMODE) / sizeof(N_AMODE[0])) - 1);
            t->p[P_ARATE] = (int16_t)clamp((int32_t)a[5], 0, 9);
            t->p[P_AOCT]  = (int16_t)clamp((int32_t)a[6], 1, 4);
            t->p[P_AGATE] = (int16_t)clamp((int32_t)a[7], 1, 127);
            ul_arp_v536[ti].vel_contour = (uint8_t)(a[8] % 6u);
            ul_arp_v536[ti].clk_sync    = (uint8_t)(a[9] % 3u);
            ul_arp_v536[ti].legato_gate = (uint8_t)(a[10] & 1u);
            ui.force = 1;
        } else if (act == 2u && n >= 5u) {
            /* Save Snapshot (0..7) */
            ul_arp_snap_save(ti, (uint32_t)(a[4] & 7u));
        } else if (act == 3u && n >= 5u) {
            /* Recall Snapshot (0..7) */
            ul_arp_snap_recall(ti, (uint32_t)(a[4] & 7u));
            ui.force = 1;
        } else if (act == 4u && n >= 9u) {
            /* Set Rhythm Lane step: [94, 42, 4, ti, step(0..15), gate, acc, oct+2, ratch] */
            uint32_t st = a[4] & 15u;
            ul_arp_v536[ti].lane_en = 1u;
            ul_arp_v536[ti].lane[st].gate_pct = (uint8_t)((a[5] == 127u) ? 128u : clamp((int32_t)a[5], 0, 126));
            ul_arp_v536[ti].lane[st].accent   = (uint8_t)(a[6] & 1u);
            ul_arp_v536[ti].lane[st].oct_off  = (int8_t)clamp((int32_t)a[7] - 2, -2, 2);
            ul_arp_v536[ti].lane[st].ratch    = (uint8_t)clamp((int32_t)a[8], 1, 4);
        }
        uint32_t snap_mask = 0u;
        for (uint32_t s = 0u; s < 8u; s++)
            if (ul_arp_snap[ti][s].valid) snap_mask |= (1u << s);
        ed_b(94u); ed_b(42u); ed_b(act & 0x7Fu); ed_b(ti & 7u);
        ed_b((uint32_t)clamp(t->p[P_AMODE], 0, 127));
        ed_b((uint32_t)clamp(t->p[P_ARATE], 0, 9));
        ed_b((uint32_t)clamp(t->p[P_AOCT], 1, 4));
        ed_b((uint32_t)clamp(t->p[P_AGATE], 1, 127));
        ed_b(ul_arp_v536[ti].vel_contour & 7u);
        ed_b(ul_arp_v536[ti].clk_sync & 3u);
        ed_b(ul_arp_v536[ti].legato_gate & 1u);
        ed_b(snap_mask & 0x7Fu);
        ed_b((snap_mask >> 7) & 1u);
        return 1;
    }

    /* sub 43: FX Pads 27-slot Extended (full 32-bit mask incl. DJFX/BRAKE/GATE/DUB) */
    if (sub == 43u) {
        uint32_t act = (n >= 3u) ? (uint32_t)(a[2] & 0x7Fu) : 0u;
        uint32_t id  = (n >= 4u) ? (uint32_t)(a[3] & 0x7Fu) : 0u;
        if (id < PF_NFX) {
            if (act == 1u) perf_press(id, 1);
            else if (act == 2u) perf_press(id, 0);
        }
        uint32_t m32 = (uint32_t)(perf_act & 0x07FFFFFFu);
        ed_b(94u); ed_b(43u); ed_b(act & 0x7Fu);
        ed_b(m32 & 0x7Fu);
        ed_b((m32 >> 7) & 0x7Fu);
        ed_b((m32 >> 14) & 0x7Fu);
        ed_b((m32 >> 21) & 0x7Fu);
        return 1;
    }

    /* sub 44: Keyboard-Free SEQ UTIL (v5.37)
     * Payload: [94, 44, trk, act, arg0, arg1]
     * Actions: 0=CLR_ALL 1=REV 2=SHF_L 3=SHF_R 4=RND 5=COOK 6=BEAT 7=DOUBLE 8=HALF
     *          9=LANE_CLR 10=LANE_REV 11=LANE_FILL 12=LANE_RND
     *          13=CLR_STEP 14=CLR_PAGE 15=CPY_STEP 16=PST_STEP 17=CPY_PAGE 18=PST_PAGE
     *          19=CLR_LOCKS(arg0=absStep,127=all) 20=UNDO
     * Reply:   [94, 44, rc, trk, act, clip_flags, slen_lo, slen_hi] */
    if (sub == 44u) {
        uint32_t ti  = (n >= 3u) ? (uint32_t)(a[2] & 7u) : (uint32_t)(song.sel % NTRK);
        uint32_t act = (n >= 4u) ? (uint32_t)(a[3] & 0x7Fu) : 0u;
        uint32_t a0  = (n >= 5u) ? (uint32_t)(a[4] & 0x7Fu) : 0u;
        uint32_t a1  = (n >= 6u) ? (uint32_t)(a[5] & 0x7Fu) : 0u;
        uint8_t rc = ul_seq_util_exec(ti, act, a0, a1);
        uint32_t new_len = (uint32_t)clamp(trk[ti].p[P_SLEN], 1, NSTEP);
        ed_b(94u); ed_b(44u); ed_b(rc); ed_b((uint8_t)(ti & 7u));
        ed_b((uint8_t)(act & 0x7Fu)); ed_b((uint8_t)(ul_su_clip_flags & 3u));
        ed_b((uint8_t)(new_len & 0x7Fu)); ed_b((uint8_t)((new_len >> 7) & 0x0Fu));
        return 1;
    }

    return 0;
}

/* v5.45 FL-AUTO SysEx handler: ED_CRV op 94 sub 45
 *   mode 0: STATUS -> [94, 45, 0, enabled, use_script, fired_lo, fired_hi, err_line, fuel_trips, bad_ops]
 *   mode 1: SET_ENABLED [94, 45, 1, en]
 *   mode 2: SET_RULE [94, 45, 2, ri(0..7), en, trk, trig_mode, iv_lo, iv_hi, act, param_id, param_val]
 *   mode 3: SET_RULE_LIST [94, 45, 3, ri, len(0..8), eng0, prst0, ...]
 *   mode 4: COMPILE_SCRIPT [94, 45, 4, ascii_bytes...] -> [94, 45, 4, ok, insn_cnt, err_line]
 *   mode 5: SET_USE_SCRIPT [94, 45, 5, flag]
 *   mode 6: GET_RULE [94, 45, 6, ri] -> [94, 45, 6, ri, en, trk, trig_mode, iv_lo, iv_hi, act, list_len]
 */
static int ul_auto_sysex_handle(const uint8_t *a, uint32_t n)
{
    uint32_t mode = (n >= 3u) ? (uint32_t)(a[2] & 0x7Fu) : 0u;
    if (mode == 1u && n >= 4u) {
        ul_auto_vm.enabled = a[3] ? 1u : 0u;
        if (ul_auto_vm.enabled) ul_auto_reset_clock();
    } else if (mode == 2u && n >= 12u) {
        uint32_t ri = (uint32_t)(a[3] & 7u);
        ul_auto_rule_t *r = &ul_auto_vm.rules[ri];
        r->enabled   = a[4] ? 1u : 0u;
        r->trk       = (uint8_t)(a[5] & 7u);
        r->trig_mode = a[6] ? UL_AUTO_TRIG_SECS : UL_AUTO_TRIG_BARS;
        r->interval  = (uint16_t)clamp((int32_t)((a[7] & 127u) | ((a[8] & 1u) << 7)) + 1, 1, 256);
        r->action    = (uint8_t)((a[9] < UL_AUTO_ACT_N) ? a[9] : 0u);
        r->param_id  = (uint8_t)(a[10] & 127u);
        r->param_val = (int16_t)(a[11] & 127u);
        r->cursor    = 0u;
    } else if (mode == 3u && n >= 5u) {
        uint32_t ri = (uint32_t)(a[3] & 7u);
        uint32_t ll = (uint32_t)(a[4] <= UL_AUTO_LIST_MAX ? a[4] : UL_AUTO_LIST_MAX);
        ul_auto_rule_t *r = &ul_auto_vm.rules[ri];
        r->list_len = (uint8_t)ll;
        r->cursor = 0u;
        for (uint32_t k = 0u; k < ll && 5u + k * 2u + 1u < n; k++) {
            uint8_t e = a[5u + k * 2u];
            r->list_eng[k]  = (e == 127u) ? 0xFFu : (uint8_t)(e & 127u);
            r->list_prst[k] = (uint8_t)(a[5u + k * 2u + 1u] & 127u);
        }
    } else if (mode == 4u) {
        char scr[UL_AUTO_SCRIPT_MAX];
        uint32_t sl = (n > 3u) ? (n - 3u) : 0u;
        if (sl >= UL_AUTO_SCRIPT_MAX) sl = UL_AUTO_SCRIPT_MAX - 1u;
        for (uint32_t k = 0u; k < sl; k++) scr[k] = (char)(a[3u + k] & 0x7Fu);
        scr[sl] = 0;
        int rc = ul_auto_compile_script(scr, sl);
        ed_b(94u); ed_b(45u); ed_b(4u);
        ed_b(rc > 0 ? 1u : 0u);
        ed_b(rc > 0 ? (uint8_t)(rc & 127u) : 0u);
        ed_b((uint8_t)(ul_auto_vm.last_err_line & 127u));
        return 1;
    } else if (mode == 5u && n >= 4u) {
        ul_auto_vm.use_script = a[3] ? 1u : 0u;
    } else if (mode == 6u && n >= 4u) {
        uint32_t ri = (uint32_t)(a[3] & 7u);
        const ul_auto_rule_t *r = &ul_auto_vm.rules[ri];
        ed_b(94u); ed_b(45u); ed_b(6u); ed_b((uint8_t)ri);
        ed_b(r->enabled ? 1u : 0u);
        ed_b(r->trk & 7u);
        ed_b(r->trig_mode & 1u);
        ed_b((uint8_t)(r->interval & 127u));
        ed_b((uint8_t)((r->interval >> 7) & 1u));
        ed_b(r->action & 7u);
        ed_b(r->list_len & 15u);
        return 1;
    }
    ed_b(94u); ed_b(45u); ed_b(0u);
    ed_b(ul_auto_vm.enabled ? 1u : 0u);
    ed_b(ul_auto_vm.use_script ? 1u : 0u);
    ed_b((uint8_t)(ul_auto_vm.fired_count & 127u));
    ed_b((uint8_t)((ul_auto_vm.fired_count >> 7) & 127u));
    ed_b((uint8_t)(ul_auto_vm.last_err_line & 127u));
    ed_b((uint8_t)(ul_auto_vm.fuel_trips & 127u));
    ed_b((uint8_t)(ul_auto_vm.bad_ops & 127u));
    return 1;
}

/* v5.45 Ola 4 DSP SysEx hub: ED_CRV op 94 sub 46..49
 *   sub 46: WaveScan (target 0=H8,1=VTL, trk, mode 0=enable/pos/mod, 1=slots[0..7])
 *   sub 47: TUBE RACK (trk, mode 0=cfg, 1=macro ABYSS/WARP/FRACTURE/SPYRAL)
 *   sub 48: DUELL VA (trk, en, self_osc, wavefold, bass_guard, unison_n, detune)
 *   sub 49: Additive Density (trk, mode 0=64p, 1=256p, 2=512p) */
static int ul_ola4_sysex_handle(const uint8_t *a, uint32_t n)
{
    uint32_t sub = n >= 2u ? a[1] : 0u;
    uint32_t ti = (n >= 3u ? a[2] : song.sel) & 7u;
    if (sub == 46u) {
        uint32_t tgt = (n >= 4u && a[3]) ? 1u : 0u;
        ul_wavescan_t *ws = tgt ? &ul_vtl_ws[ti] : &ul_h8_ws[ti];
        uint32_t mode = n >= 5u ? a[4] : 2u;
        if (mode == 0u && n >= 8u) {
            ws->enabled = a[5] ? 1u : 0u;
            ws->pos = a[6] & 127u;
            ws->mod_amt = (int8_t)((int32_t)(a[7] & 127u) - 64);
        } else if (mode == 1u && n >= 13u) {
            for (uint32_t s = 0u; s < 8u; s++) ws->slots[s] = a[5u + s] & 127u;
        }
        /* Extended 15-byte reply (bytes 0..4 backwards-compatible):
         * [94, 46, ti, enabled, pos, mod_amt+64, target, slots[0..7]] */
        ed_b(94u); ed_b(46u); ed_b((uint8_t)ti); ed_b(ws->enabled & 1u); ed_b(ws->pos & 127u);
        ed_b((uint8_t)(((int32_t)ws->mod_amt + 64) & 127));
        ed_b((uint8_t)tgt);
        for (uint32_t s = 0u; s < 8u; s++) ed_b(ws->slots[s] & 127u);
        return 1;
    }
    if (sub == 47u) {
        uint32_t mode = n >= 4u ? a[3] : 0u;
        if (mode == 1u && n >= 6u) {
            ul_tube_apply_macro(ti, a[4] & 3u, a[5] & 127u);
        } else if (n >= 10u) {
            ul_tube_rack_t *tr = &ul_tube_rack[ti];
            tr->model = (uint8_t)(a[4] < UL_TUBE_N ? a[4] : 0u);
            tr->adaa2 = a[5] ? 1u : 0u;
            tr->drive = a[6] & 127u;
            tr->bias  = a[7] & 127u;
            tr->sag   = a[8] & 127u;
            tr->mix   = a[9] & 127u;
        }
        ed_b(94u); ed_b(47u); ed_b((uint8_t)ti); ed_b(ul_tube_rack[ti].model); ed_b(ul_tube_rack[ti].drive);
        return 1;
    }
    if (sub == 48u) {
        ul_duell_va_t *d = &ul_duell_va[ti];
        if (n >= 9u) {
            d->enabled = a[3] ? 1u : 0u;
            d->self_osc = a[4] & 127u;
            d->wavefold = a[5] & 127u;
            d->bass_guard = a[6] & 127u;
            d->unison_n = (uint8_t)clamp((int32_t)a[7], 1, 5);
            d->unison_detune = a[8] & 127u;
        }
        ed_b(94u); ed_b(48u); ed_b((uint8_t)ti); ed_b(d->enabled); ed_b(d->unison_n);
        return 1;
    }
    if (sub == 49u) {
        if (n >= 4u) ul_add64_density[ti] = (uint8_t)(a[3] > 2u ? 2u : a[3]);
        ed_b(94u); ed_b(49u); ed_b((uint8_t)ti); ed_b(ul_add64_density[ti]);
        return 1;
    }
    return 0;
}

/* v5.45 Ola 5/6 DSP SysEx hub: ED_CRV op 94 sub 50..52
 *   sub 50: Spatial FOA/MagLS & VBAP [94, 50, trk, mode(0=STD,1=FOA,2=VBAP), az(0..127), el(0..127)]
 *   sub 51: 3D FEM Cavity [94, 51, trk, en, cav_id(0..5), scale(0..127), damp(0..127), mix(0..127)]
 *   sub 52: MOSAIC NPU Embed [94, 52, mode(0=status,1=reset,2=put), slot, d0..d15 (64=0.0)] */
static int ul_ola5_sysex_handle(const uint8_t *a, uint32_t n)
{
    uint32_t sub = n >= 2u ? a[1] : 0u;
    uint32_t ti = (n >= 3u ? a[2] : song.sel) & 7u;
    if (sub == 50u) {
#ifdef UNLEASHED_UL_AMBI_VBAP_H
        ul_spatial_cfg_t *sc = &ul_spatial_cfg[ti];
        if (n >= 6u) {
            sc->mode = (uint8_t)(a[3] > 3u ? 3u : a[3]);
            sc->az_q7 = a[4] & 127u;
            sc->el_q7 = a[5] & 127u;
        }
        ed_b(94u); ed_b(50u); ed_b((uint8_t)ti); ed_b(sc->mode); ed_b(sc->az_q7); ed_b(sc->el_q7);
        return 1;
#endif
    }
    if (sub == 51u) {
#ifdef UNLEASHED_UL_FEM_CAVITY3D_H
        ul_fem_trk_cfg_t *fc = &ul_fem_trk[ti];
        if (n >= 8u) {
            fc->enabled = a[3] ? 1u : 0u;
            fc->cav_id = (uint8_t)(a[4] % UL_FEM_CAVITIES);
            fc->scale_q7 = a[5] & 127u;
            fc->damp_q7 = a[6] & 127u;
            fc->mix = a[7] & 127u;
            fc->dirty = 1u;
            if (!fc->enabled) {
                ul_fem_cavity_reset(&fc->st[0]);
                ul_fem_cavity_reset(&fc->st[1]);
            }
        }
        ed_b(94u); ed_b(51u); ed_b((uint8_t)ti); ed_b(fc->enabled); ed_b(fc->cav_id); ed_b(fc->mix);
        return 1;
#endif
    }
    if (sub == 53u) {
        /* Ribbon MORPH: [94, 53, pos(0..127)] -> updates CROSS-MORPH if enabled, else WaveScan pos */
        uint8_t pos = (n >= 3u ? a[2] : 64u) & 127u;
        if (ul_xmorph.enabled) {
            ul_xmorph.pos_u8 = pos;
            ul_xmorph.cur_pos = (float)pos * (1.0f / 127.0f);
        } else {
#ifdef UNLEASHED_UL_WAVESCAN_H
            uint32_t sel_ti = song.sel & 7u;
            ul_vtl_ws[sel_ti].pos = pos;
            ul_h8_ws[sel_ti].pos = pos;
#endif
        }
        ed_b(94u); ed_b(53u); ed_b(pos); ed_b(ul_xmorph.enabled & 1u);
        return 1;
    }
    if (sub == 54u) {
        /* v5.47 NPU Studio Forge WAV auto-load: [94, 54, target(0..3), slot(0..3), name_ascii...] */
        uint8_t tgt = n >= 3u ? a[2] : 0u;
        uint8_t slt = n >= 4u ? (a[3] & 3u) : 0u;
        char fname[48];
        uint32_t fl = 0u, j;
        for (j = 4u; j < n && fl + 1u < sizeof(fname); j++) {
            uint8_t ch = a[j] & 127u;
            if (ch < 0x20u || ch > 0x7Eu) break;
            fname[fl++] = (char)ch;
        }
        fname[fl] = 0;
        int rc = fs1_forge_start_read(tgt, slt, fname);
        ed_b(94u); ed_b(54u); ed_b(tgt); ed_b(slt); ed_b(rc > 0 ? 1u : 0u);
        return 1;
    }
    if (sub == 52u) {
#ifdef UNLEASHED_UL_MOSAIC_EMBED_H
        uint32_t mode = n >= 3u ? (uint32_t)(a[2] & 3u) : 0u;
        if (mode == 1u) {
            ul_mosaic_embed_reset();
        } else if (mode == 2u && n >= 20u) {
            uint32_t slot = a[3] & 127u;
            float v16[UL_MOSAIC_EMBED_DIM];
            for (uint32_t d = 0u; d < UL_MOSAIC_EMBED_DIM; d++)
                v16[d] = ((float)(a[4u + d] & 127u) - 64.0f) * (1.0f / 63.0f);
            (void)ul_mosaic_embed_put(slot, v16);
        }
        ed_b(94u); ed_b(52u); ed_b(ul_mosaic_embed.npu_ready ? 1u : 0u);
        ed_b((uint8_t)(ul_mosaic_embed.count & 127u));
        return 1;
#endif
    }
    return 0;
}

#endif /* UNLEASHED_UL_V536_SYSEX_C */
