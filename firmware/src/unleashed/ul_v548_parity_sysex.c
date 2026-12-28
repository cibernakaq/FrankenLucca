/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.48 Parity SysEx Hub — ED_CRV op 94 sub 64..68:
 *   sub 64: #17 WSEQ user sequences (USR1..USR4, sync_div, len, steps)
 *   sub 65: #57 SEEDS custom waypoints, auto trajectory & seed envelope
 *   sub 66: #22 VECTOR editable 4-stage XY envelope
 *   sub 67: #7  TONEWHEEL 9 drawbars + C/V override + Leslie mic distance
 *   sub 68: #75 SUBHARM 4 independent integer dividers (1..16) + levels
 *
 * Note: #13 SLICE already exposes live ED_CRV op 37 sub 6 & 7.
 *       sub 50..54 (Ola 5) remain untouched in editor_crv.c.
 */
#ifndef UNLEASHED_UL_V548_PARITY_SYSEX_C
#define UNLEASHED_UL_V548_PARITY_SYSEX_C

static inline uint16_t ul_v548_rd14(uint8_t lo7, uint8_t hi7)
{
    return (uint16_t)((lo7 & 127u) | ((uint16_t)(hi7 & 127u) << 7));
}

static inline void ul_v548_ed14(uint16_t v)
{
    ed_b((uint8_t)(v & 127u));
    ed_b((uint8_t)((v >> 7) & 127u));
}

static int ul_v548_parity_sysex_handle(const uint8_t *a, uint32_t n)
{
    uint32_t sub = n >= 2u ? a[1] : 0u;
    uint32_t ti = (n >= 3u ? a[2] : song.sel) % NTRK;
    uint32_t act = n >= 4u ? a[3] : 0u;

    /* sub 64: #17 WSEQ user sequences & sync divider */
    if (sub == 64u) {
#ifdef WSEQ_USR_NSEQ
        uint32_t u = (n >= 5u ? a[4] : 0u) % WSEQ_USR_NSEQ;
        wseq_ensure_usr_defaults();
        if (act == 1u) {
            uint32_t st = (n >= 6u ? a[5] : 0u) % WSEQ_MAXST;
            const wseq_usr_step_t *s = &wseq_usr_seq[u].st[st];
            ed_b(94u); ed_b(64u); ed_b((uint8_t)ti); ed_b(1u);
            ed_b((uint8_t)u); ed_b((uint8_t)st);
            ed_b(s->wave & 127u);
            ed_b((uint8_t)((int32_t)s->semi + 24) & 127u);
            ed_b(s->lvl & 127u);
            ed_b(s->xfade_shape & 127u);
            ed_b(s->dur_q4 & 127u);
            return 1;
        }
        if (act == 2u && n >= 11u) {
            uint32_t st = a[5] % WSEQ_MAXST;
            uint8_t wave = a[6] & 127u;
            int8_t semi = (int8_t)((int32_t)(a[7] & 127u) - 24);
            uint8_t lvl = a[8] & 127u;
            uint8_t xf = a[9] & 127u;
            uint8_t dur = a[10] & 127u;
            ul_wseq_set_step(u, st, wave, semi, lvl, xf, dur);
            ui.force = 1;
            const wseq_usr_step_t *s = &wseq_usr_seq[u].st[st];
            ed_b(94u); ed_b(64u); ed_b((uint8_t)ti); ed_b(1u);
            ed_b((uint8_t)u); ed_b((uint8_t)st);
            ed_b(s->wave & 127u);
            ed_b((uint8_t)((int32_t)s->semi + 24) & 127u);
            ed_b(s->lvl & 127u);
            ed_b(s->xfade_shape & 127u);
            ed_b(s->dur_q4 & 127u);
            return 1;
        }
        if (act == 3u && n >= 7u) {
            ul_wseq_set_seq_len(u, a[5]);
            ul_wseq_set_sync_div(ti, a[6]);
            ui.force = 1;
        }
        ed_b(94u); ed_b(64u); ed_b((uint8_t)ti); ed_b(0u);
        ed_b((uint8_t)u);
        ed_b(wseq_trk_cfg[ti].sync_div & 127u);
        ed_b(wseq_usr_seq[u].n & 127u);
        return 1;
#else
        return 0;
#endif
    }

    /* sub 65: #57 SEEDS custom waypoints, trajectory & seed env */
    if (sub == 65u) {
#ifdef UNLEASHED_ENG_SEEDS_C
        seeds_ensure_cfg(ti);
        seeds_trk_cfg_t *sc = &seeds_trk_cfg[ti];
        if (act == 1u) {
            uint32_t wi = (n >= 5u ? a[4] : 0u) & 3u;
            const seeds_wp_t *wp = &sc->wp[wi];
            ed_b(94u); ed_b(65u); ed_b((uint8_t)ti); ed_b(1u); ed_b((uint8_t)wi);
            for (uint32_t k = 0u; k < 4u; k++) {
                int32_t r7 = (int32_t)((wp->ratio[k] - 0.5f) * (127.0f / 7.5f) + 0.5f);
                ed_b((uint8_t)clamp(r7, 0, 127));
            }
            for (uint32_t k = 0u; k < 4u; k++) {
                int32_t a7 = (int32_t)(wp->amp[k] * 127.0f + 0.5f);
                ed_b((uint8_t)clamp(a7, 0, 127));
            }
            ed_b((uint8_t)clamp((int32_t)(wp->mod_depth * (127.0f / 1.5f) + 0.5f), 0, 127));
            ed_b((uint8_t)clamp((int32_t)(wp->color * 127.0f + 0.5f), 0, 127));
            return 1;
        }
        if (act == 2u && n >= 17u) {
            uint16_t ms4[4];
            for (uint32_t w = 0u; w < 4u; w++)
                ms4[w] = ul_v548_rd14(a[9u + w * 2u], a[10u + w * 2u]);
            ul_seeds_set_wp_traj(ti, a[4], a[5], ms4);
            ul_seeds_set_seed_env(ti, a[6], a[7], a[8]);
            ui.force = 1;
        } else if (act == 3u && n >= 15u) {
            uint32_t wi = a[4] & 3u;
            float r4[4], a4[4];
            for (uint32_t k = 0u; k < 4u; k++) {
                r4[k] = 0.5f + ((float)(a[5u + k] & 127u) / 127.0f) * 7.5f;
                a4[k] = (float)(a[9u + k] & 127u) / 127.0f;
            }
            float md = ((float)(a[13] & 127u) / 127.0f) * 1.5f;
            float cl = (float)(a[14] & 127u) / 127.0f;
            ul_seeds_set_waypoint(ti, wi, r4, a4, md, cl);
            ui.force = 1;
            const seeds_wp_t *wp = &sc->wp[wi];
            ed_b(94u); ed_b(65u); ed_b((uint8_t)ti); ed_b(1u); ed_b((uint8_t)wi);
            for (uint32_t k = 0u; k < 4u; k++)
                ed_b((uint8_t)clamp((int32_t)((wp->ratio[k] - 0.5f) * (127.0f / 7.5f) + 0.5f), 0, 127));
            for (uint32_t k = 0u; k < 4u; k++)
                ed_b((uint8_t)clamp((int32_t)(wp->amp[k] * 127.0f + 0.5f), 0, 127));
            ed_b((uint8_t)clamp((int32_t)(wp->mod_depth * (127.0f / 1.5f) + 0.5f), 0, 127));
            ed_b((uint8_t)clamp((int32_t)(wp->color * 127.0f + 0.5f), 0, 127));
            return 1;
        }
        ed_b(94u); ed_b(65u); ed_b((uint8_t)ti); ed_b(0u);
        ed_b(sc->custom_wp_en & 1u);
        ed_b(sc->wp_auto_traj & 1u);
        ed_b(sc->wp_loop & 3u);
        ed_b(sc->seed_env_mode & 127u);
        ed_b(sc->seed_decay & 127u);
        ed_b(sc->stereo_spread & 127u);
        for (uint32_t w = 0u; w < 4u; w++)
            ul_v548_ed14(sc->wp_ms[w]);
        return 1;
#else
        return 0;
#endif
    }

    /* sub 66: #22 VECTOR editable 4-stage XY env */
    if (sub == 66u) {
#ifdef VEC_NW
        vec_ensure_cfg(ti);
        if (act == 1u && n >= 22u) {
            int8_t x4[4], y4[4];
            uint16_t ms4[4];
            for (uint32_t k = 0u; k < 4u; k++) {
                x4[k] = (int8_t)((int32_t)(a[6u + k] & 127u) - 64);
                y4[k] = (int8_t)((int32_t)(a[10u + k] & 127u) - 64);
                ms4[k] = ul_v548_rd14(a[14u + k * 2u], a[15u + k * 2u]);
            }
            ul_vec_set_env4(ti, a[4], a[5], x4, y4, ms4);
            ui.force = 1;
        }
        const vec_trk_cfg_t *vc = &vec_trk_cfg[ti];
        ed_b(94u); ed_b(66u); ed_b((uint8_t)ti); ed_b(0u);
        ed_b(vc->env4_en & 1u);
        ed_b(vc->env4_loop & 3u);
        for (uint32_t k = 0u; k < 4u; k++) ed_b((uint8_t)((int32_t)vc->env4_x[k] + 64) & 127u);
        for (uint32_t k = 0u; k < 4u; k++) ed_b((uint8_t)((int32_t)vc->env4_y[k] + 64) & 127u);
        for (uint32_t k = 0u; k < 4u; k++) ul_v548_ed14(vc->env4_ms[k]);
        return 1;
#else
        return 0;
#endif
    }

    /* sub 67: #7 TONEWHEEL 9 drawbars + C/V + Leslie mic */
    if (sub == 67u) {
#ifdef UNLEASHED_UL_WHEEL_B3_C
        if (act == 1u && n >= 16u) {
            uint8_t bars[9];
            for (uint32_t k = 0u; k < 9u; k++) bars[k] = a[5u + k] & 127u;
            ul_wheel_b3_set_custom(ti, a[4], bars, a[14], a[15]);
            ui.force = 1;
        }
        wheel_b3_custom_t wc;
        ul_wheel_b3_get(ti, &wc);
        ed_b(94u); ed_b(67u); ed_b((uint8_t)ti);
        ed_b(wc.custom_en & 1u);
        for (uint32_t k = 0u; k < 9u; k++) {
            uint8_t lv = wc.custom_en ? wc.bars[k] : (uint8_t)wheel_ul_level_trk(ti, trk[ti].p, k);
            ed_b(lv & 127u);
        }
        ed_b(wc.cv_override & 7u);
        ed_b(wc.leslie_mic & 3u);
        return 1;
#else
        return 0;
#endif
    }

    /* sub 68: #75 SUBHARM 4 independent dividers (1..16) + levels */
    if (sub == 68u) {
#ifdef UNLEASHED_ENG_SUBHARM_C
        if (act == 1u && n >= 13u) {
            uint8_t d4[4], l4[4];
            for (uint32_t k = 0u; k < 4u; k++) {
                d4[k] = a[5u + k] & 127u;
                l4[k] = a[9u + k] & 127u;
            }
            ul_subharm_set_cfg(ti, a[4], d4, l4);
            ui.force = 1;
        }
        const subharm_trk_cfg_t *sc = &subharm_trk_cfg[ti];
        uint32_t dset = (uint32_t)clamp(trk[ti].p[P_E1], 0, (int)SH_MIX_N - 1);
        ed_b(94u); ed_b(68u); ed_b((uint8_t)ti);
        ed_b(sc->custom_en & 1u);
        for (uint32_t k = 0u; k < 4u; k++) {
            uint8_t dv = sc->custom_en ? sc->div[k] : SH_DIV_RATIOS[dset][k];
            ed_b(dv & 127u);
        }
        for (uint32_t k = 0u; k < 4u; k++) {
            uint8_t lv = sc->custom_en ? sc->lvl[k] : 100u;
            ed_b(lv & 127u);
        }
        return 1;
#else
        return 0;
#endif
    }

    /* sub 69: v5.49 IT_CONVL UPOLS User IR select / file load from /data/irs/<fname>
     *   act=0: GET selected IR (0..11) & loaded bitmask (4 bits)
     *   act=1: SET selected IR (a[4]: 0..11)
     *   act=2: LOAD .wav into user slot (a[4]: 0..3) from ASCII name a[5..] */
    if (sub == 69u) {
#ifdef UNLEASHED_UL_FX_CONVOL_UPOLS_H
        if (act == 1u && n >= 5u) {
            uint8_t sel = a[4] % UL_UPOLS_TOTAL_IRS;
            ul_convl_trk_usr_sel[ti] = sel;
            ui.force = 1;
        } else if (act == 2u && n >= 6u) {
            uint8_t uslot = a[4] % UL_UPOLS_USR_IRS;
            char fname[48];
            uint32_t fl = 0u, j;
            for (j = 5u; j < n && fl + 1u < sizeof(fname); j++) {
                uint8_t ch = a[j] & 127u;
                if (ch < 0x20u || ch > 0x7Eu) break;
                fname[fl++] = (char)ch;
            }
            fname[fl] = 0;
            int rc = fs1_ir_start_read(uslot, fname);
            ul_convl_trk_usr_sel[ti] = (uint8_t)(UL_UPOLS_FAC_IRS + uslot);
            ed_b(94u); ed_b(69u); ed_b((uint8_t)ti); ed_b(2u);
            ed_b(uslot); ed_b(rc > 0 ? 1u : 0u);
            return 1;
        }
        uint8_t mask = 0u;
        for (uint32_t k = 0u; k < UL_UPOLS_USR_IRS; k++)
            if (ul_upols_usr[k].loaded) mask |= (uint8_t)(1u << k);
        ed_b(94u); ed_b(69u); ed_b((uint8_t)ti); ed_b(0u);
        ed_b(ul_convl_trk_usr_sel[ti] & 127u);
        ed_b(mask);
        return 1;
#else
        return 0;
#endif
    }

    /* sub 70: v5.49 Global Voice FLAVOUR, Per-Note Parameter Locks & SSS toggle
     *   act=0: GET flavour, sss_en, lock_mask (lo7, hi5)
     *   act=1: SET flavour (a[4]: 0..100), sss_en (a[5]: 0/1)
     *   act=2: GET note lock pc12 (a[4]: 0..11)
     *   act=3: SET note lock pc12 (a[4]), en (a[5]), cut/shp/pan/dec (a[6..9]: 0..127 -> -64..+63) */
    if (sub == 70u) {
#ifdef UNLEASHED_UL_FLAVOUR_LOCKS_H
        if (act == 1u && n >= 6u) {
            ul_flavour_set_amt(ti, a[4] & 127u);
            ul_sss_enabled = (a[5] & 1u) ? 1u : 0u;
            ui.force = 1;
        } else if (act == 2u && n >= 5u) {
            uint32_t pc = a[4] % 12u;
            const ul_note_lock_t *nl = &ul_flavour[ti].lock[pc];
            ed_b(94u); ed_b(70u); ed_b((uint8_t)ti); ed_b(2u); ed_b((uint8_t)pc);
            ed_b((uint8_t)((ul_flavour[ti].lock_mask >> pc) & 1u));
            ed_b((uint8_t)(nl->cut + 64) & 127u);
            ed_b((uint8_t)(nl->shp + 64) & 127u);
            ed_b((uint8_t)(nl->pan + 64) & 127u);
            ed_b((uint8_t)(nl->dec + 64) & 127u);
            return 1;
        } else if (act == 3u && n >= 10u) {
            uint32_t pc = a[4] % 12u;
            ul_notelock_set(ti, pc, a[5] & 1u,
                            (int8_t)((int32_t)(a[6] & 127u) - 64),
                            (int8_t)((int32_t)(a[7] & 127u) - 64),
                            (int8_t)((int32_t)(a[8] & 127u) - 64),
                            (int8_t)((int32_t)(a[9] & 127u) - 64));
            ui.force = 1;
        }
        ed_b(94u); ed_b(70u); ed_b((uint8_t)ti); ed_b(0u);
        ed_b(ul_flavour[ti].flavour & 127u);
        ed_b(ul_sss_enabled ? 1u : 0u);
        ed_b((uint8_t)(ul_flavour[ti].lock_mask & 127u));
        ed_b((uint8_t)((ul_flavour[ti].lock_mask >> 7) & 31u));
        return 1;
#else
        return 0;
#endif
    }

    return 0;
}

#endif /* UNLEASHED_UL_V548_PARITY_SYSEX_C */
