/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * v5.35 ED_CRV op 94 sub 30..35 SysEx Handlers (ZERO opcode collisions):
 *   sub 30: 10-bit 0..1023 step/motion CRUD, page summary, seq state sync, mute toggle, bank set
 *   sub 31: Step Modifiers & Stochastic Chains
 *   sub 32: Chord Conductor (global harmonic transpose track)
 *   sub 33: Canon 4-Playhead, True M:N Polyrhythm, Per-Note MPE Step Lanes
 *   sub 34: FL-PAT Mini-Notation live compiler & recipe loader
 *   sub 35: Portable C11 AI SEQ + Non-Destructive Groove Feel (CPU/NPU seqlock)
 * Pure portable C11, zero heap, zero locks.
 */
#ifndef UL_SEQ_PRO_SYSEX_C
#define UL_SEQ_PRO_SYSEX_C

static int ed_crv_seq_pro(uint32_t sub_grp, const uint8_t *a, uint32_t n)
{
    if (sub_grp == 30u) { /* 10-bit 0..1023 Step/Motion/Sync Protocol */
        uint32_t sub = n >= 1u ? a[0] : 5u;
        uint32_t ti = (n >= 2u ? a[1] : song.sel) % NTRK;
        track_t *t = &trk[ti];
        if (sub == 0u && n >= 4u) { /* STEP10_GET [94, 30, 0, trk, lo7, hi3] */
            uint32_t si = (((uint32_t)a[3] & 7u) << 7) | (a[2] & 127u);
            if (si >= NSTEP) si = NSTEP - 1u;
            const step_t *s = &t->step[si];
            uint32_t ratch = step_ratchet(s);
            uint32_t ch = step_chance_v(s);
            uint32_t vel = step_vel(s);
            int32_t nd = sk_step_nudge64(ti, si, s);
            ed_b(94u); ed_b(30u); ed_b(0u); ed_b(ti); ed_b(si & 127u); ed_b((si >> 7) & 7u);
            ed_b(s->time & 3u);
            ed_b(s->n & 7u);
            ed_b(s->note[0] & 127u); ed_b(s->note[1] & 127u); ed_b(s->note[2] & 127u); ed_b(s->note[3] & 127u);
            ed_b(s->hit & 127u); ed_b((s->hit >> 7) & 1u);
            ed_b(s->acc & 127u); ed_b((s->acc >> 7) & 1u);
            ed_b(s->flags & 127u);
            ed_b(vel & 127u);
            ed_b(ch & 127u);
            ed_b(ratch & 15u);
            ed_b((uint32_t)clamp(nd + 64, 0, 127));
            ed_b(sk_step[ti][si] & 127u);
            return 1;
        }
        if (sub == 1u && n >= 19u) { /* STEP10_SET [94, 30, 1, trk, lo7, hi3, time, n, n0..n3, hitLo, hitHi, accLo, accHi, flags, vel, chance, ratch, nudge64+64] */
            uint32_t si = (((uint32_t)a[3] & 7u) << 7) | (a[2] & 127u);
            if (si < NSTEP) {
                step_t *s = &t->step[si];
                uint8_t time_v = a[4] & 3u;
                uint8_t nc = (uint8_t)(a[5] > 4u ? 4u : a[5]);
                s->time = time_v;
                s->n = nc;
                s->note[0] = a[6] & 127u;
                s->note[1] = a[7] & 127u;
                s->note[2] = a[8] & 127u;
                s->note[3] = a[9] & 127u;
                s->hit = (uint8_t)((a[10] & 127u) | ((a[11] & 1u) << 7));
                s->acc = (uint8_t)((a[12] & 127u) | ((a[13] & 1u) << 7));
                s->flags = a[14] & 0x7Fu;
                step_set_vel(s, a[15] & 127u);
                step_set_chance_v(s, a[16] & 127u);
                step_set_ratchet(s, (uint32_t)clamp((int32_t)a[17], 1, 8));
                sk_step_set_nudge64(ti, si, s, (int32_t)a[18] - 64);
                if (time_v == ST_NOTE && (nc || s->hit)) t->seq_active = 1u;
                if (si >= (uint32_t)t->p[P_SLEN]) t->p[P_SLEN] = (int16_t)(si + 1u);
                pat_sig[ti] = ~steps_sig(t);
                ui.force = 1;
            }
            ed_b(94u); ed_b(30u); ed_b(1u); ed_b(ti); ed_b(si & 127u); ed_b((si >> 7) & 7u); ed_b(0u);
            return 1;
        }
        if (sub == 2u && n >= 3u) { /* STEP10_PAGE_SUMMARY [94, 30, 2, trk, bank(0..63)] */
            uint32_t bank = a[2] & 63u;
            uint32_t base = bank * 16u;
            uint32_t act_lo = 0u, act_hi = 0u, acc_lo = 0u, acc_hi = 0u;
            for (uint32_t i = 0u; i < 16u; i++) {
                uint32_t si = base + i;
                if (si >= NSTEP) break;
                const step_t *s = &seq_eff_steps(t)[si];
                if (step_on(s)) {
                    if (i < 8u) act_lo |= (1u << i);
                    else act_hi |= (1u << (i - 8u));
                    if (s->flags & SF_ACCENT) {
                        if (i < 8u) acc_lo |= (1u << i);
                        else acc_hi |= (1u << (i - 8u));
                    }
                }
            }
            ed_b(94u); ed_b(30u); ed_b(2u); ed_b(ti); ed_b(bank);
            ed_b(act_lo & 127u); ed_b((act_lo >> 7) & 1u);
            ed_b(act_hi & 127u); ed_b((act_hi >> 7) & 1u);
            ed_b(acc_lo & 127u); ed_b((acc_lo >> 7) & 1u);
            ed_b(acc_hi & 127u); ed_b((acc_hi >> 7) & 1u);
            ed_b(t->seq_idx & 127u); ed_b((t->seq_idx >> 7) & 7u);
            ed_b((uint32_t)t->p[P_SLEN] & 127u); ed_b(((uint32_t)t->p[P_SLEN] >> 7) & 7u);
            return 1;
        }
        if (sub == 3u && n >= 5u) { /* MOTION10_GET [94, 30, 3, trk, lo7, hi3, param] */
            uint32_t si = (((uint32_t)a[3] & 7u) << 7) | (a[2] & 127u);
            uint32_t pid = a[4] & 127u;
            int16_t v = 0;
            int ok = motion_lock_get(t, si, pid, &v);
            ed_b(94u); ed_b(30u); ed_b(3u); ed_b(ti); ed_b(ok ? 1u : 0u);
            ed_b((uint32_t)clamp(v + 64, 0, 127));
            return 1;
        }
        if (sub == 9u && n >= 2u) { /* v5.45 SEQ_CLEAR [94, 30, 9, scope(0..7 or 127=ALL)] */
            uint32_t scope = a[1];
            uint32_t cleared_mask = 0u;
            if (scope == 127u) {
                seq_clear_all_tracks();
                cleared_mask = (1u << NTRK) - 1u;
            } else {
                uint32_t cti = scope % NTRK;
                track_t *ct = &trk[cti];
                load_begin(ct, UNDO_PAT);
                track_defaults_steps(ct);
                load_end(ct);
                ct->nheld = 0;
                ct->arp_phys = 0;
                pat_sig[cti] = ~steps_sig(ct);
                cleared_mask = 1u << cti;
            }
            ui.force = 1;
            ed_b(94u); ed_b(30u); ed_b(9u); ed_b((uint8_t)(scope & 127u)); ed_b((uint8_t)(cleared_mask & 127u)); ed_b((uint8_t)((cleared_mask >> 7) & 1u));
            return 1;
        }
        if (sub == 4u && n >= 6u) { /* MOTION10_SET [94, 30, 4, trk, lo7, hi3, param, val+64] */
            uint32_t si = (((uint32_t)a[3] & 7u) << 7) | (a[2] & 127u);
            uint32_t pid = a[4] & 127u;
            int16_t val = (int16_t)((int32_t)a[5] - 64);
            int rc = motion_put(t, si, pid, val, MOTION_LOCK);
            if (rc == 0) motion_set_enabled(t, 1u);
            ed_b(94u); ed_b(30u); ed_b(4u); ed_b(ti); ed_b((uint32_t)(rc & 127));
            return 1;
        }
        if (sub == 5u) { /* SEQ_STATE_SYNC [94, 30, 5, (opt trk)] */
            uint8_t ep = 0u, ez = 0u;
            uint32_t bpm = (uint32_t)clamp(song.g[G_BPM], 30, 300);
            uint32_t slen = (uint32_t)clamp((int32_t)seq_eff_len(t), 1, NSTEP);
            uint32_t sidx = (uint32_t)(t->seq_idx % slen);
            ul_transport_eff_state(&ep, &ez);
            ed_b(94u); ed_b(30u); ed_b(5u);
            ed_b(ep);
            ed_b(ez);
            ed_b(song.rec & 127u);
            ed_b((song.rec >> 7) & 1u);
            ed_b(ui.bank & 63u);
            ed_b(slen & 127u); ed_b((slen >> 7) & 7u);
            ed_b(sidx & 127u); ed_b((sidx >> 7) & 7u);
            ed_b(bpm & 127u); ed_b((bpm >> 7) & 7u);
            ed_b(ul_seq_arb_mask & 127u);
            ed_b(ul_groove_tensor.npu_active & 1u);
            ed_b(ul_groove_tensor.feel_idx & 15u);
            ed_b(ul_groove_tensor.intensity & 127u);
            return 1;
        }
        if (sub == 6u) { /* TRACK_MUTE_TOGGLE [94, 30, 6, trk] — preserves level, pan & FX sends! */
            int now_off = part_off(ti) ? 0 : 1;
            parts_set_off(ti, now_off);
            ed_b(94u); ed_b(30u); ed_b(6u); ed_b(ti); ed_b(part_off(ti) ? 1u : 0u);
            ui.force = 1;
            return 1;
        }
        if (sub == 7u && n >= 3u) { /* BANK_SET [94, 30, 7, trk, bank(0..63)] */
            uint32_t max_b = (uint32_t)((clamp(t->p[P_SLEN], 1, NSTEP) - 1) / 16);
            uint32_t nb = a[2] & 63u;
            if (nb > max_b) nb = max_b;
            ui.bank = (uint8_t)nb;
            ui.cursor = (uint16_t)(nb * 16u + (ui.cursor & 15u));
            ed_b(94u); ed_b(30u); ed_b(7u); ed_b(ti); ed_b(ui.bank & 63u);
            ui.force = 1;
            return 1;
        }
        if (sub == 8u && n >= 3u) { /* ARB_MASK_SET [94, 30, 8, (opt trk), mask] */
            ul_seq_arb_mask = a[2] & 0x1Fu;
            ed_b(94u); ed_b(30u); ed_b(8u); ed_b(ul_seq_arb_mask & 127u);
            return 1;
        }
        return 1;
    }

    if (sub_grp == 31u) { /* Step Modifiers & Stochastic Chains */
        uint32_t sub = n >= 1u ? a[0] : 0u;
        uint32_t ti = (n >= 2u ? a[1] : song.sel) % NTRK;
        if (sub == 1u && n >= 6u) { /* [94, 31, 1, trk, lo7, hi3, type, param] */
            uint32_t si = (((uint32_t)a[3] & 7u) << 7) | (a[2] & 127u);
            ul_smod_set(ti, si, a[4], a[5]);
        } else if (sub == 2u && n >= 9u) { /* [94, 31, 2, trk, slot, src_lo, src_hi, dst_lo, dst_hi, dprob+64, alt_note, act] */
            uint32_t slot = a[2] % UL_SCHAIN_MAX;
            uint16_t src = (uint16_t)((((uint32_t)a[4] & 7u) << 7) | (a[3] & 127u));
            uint16_t dst = (uint16_t)((((uint32_t)a[6] & 7u) << 7) | (a[5] & 127u));
            int8_t dprob = (int8_t)((int32_t)a[7] - 64);
            uint8_t alt = a[8] & 127u;
            uint8_t act = n >= 10u ? (a[9] ? 1u : 0u) : 1u;
            ul_schain_set(ti, slot, src, dst, dprob, alt, act);
        }
        ed_b(94u); ed_b(31u); ed_b(sub & 7u); ed_b(ti); ed_b(ul_smod.pass_cnt[ti] & 127u);
        return 1;
    }

    if (sub_grp == 32u) { /* Chord Conductor */
        uint32_t sub = n >= 1u ? a[0] : 0u;
        if (sub == 1u && n >= 4u) { /* [94, 32, 1, enabled, follow_lo7, follow_hi1, (opt voice_lead)] */
            ul_ccond.enabled = a[1] ? 1u : 0u;
            ul_ccond.follow_mask = (uint8_t)((a[2] & 127u) | ((a[3] & 1u) << 7));
            if (n >= 5u) ul_ccond.voice_lead = (uint8_t)(a[4] % 3u);
        } else if (sub == 2u && n >= 2u) { /* [94, 32, 2, preset_idx] */
            ul_ccond_load_preset(a[1]);
        } else if (sub == 3u && n >= 6u) { /* [94, 32, 3, slot, root, qual, inv, bars] */
            uint32_t sl = a[1] % UL_CCOND_MAX_SLOTS;
            ul_ccond.slots[sl].root = (uint8_t)(a[2] % 12u);
            ul_ccond.slots[sl].quality = (uint8_t)(a[3] % UL_CCOND_QUAL_N);
            ul_ccond.slots[sl].inversion = (uint8_t)(a[4] & 3u);
            ul_ccond.slots[sl].bars = (uint8_t)clamp((int32_t)a[5], 1, 8);
            if (sl + 1u > ul_ccond.count) ul_ccond.count = (uint8_t)(sl + 1u);
        }
        ed_b(94u); ed_b(32u); ed_b(ul_ccond.enabled & 1u);
        ed_b(ul_ccond.follow_mask & 127u); ed_b((ul_ccond.follow_mask >> 7) & 1u);
        ed_b(ul_ccond.preset_idx & 7u); ed_b(ul_ccond.cur_slot & 15u); ed_b(ul_ccond.count & 31u);
        return 1;
    }

    if (sub_grp == 33u) { /* Canon 4-Playhead + M:N Polyrhythm + Per-Note MPE Step Lanes */
        uint32_t sub = n >= 1u ? a[0] : 0u;
        uint32_t ti = (n >= 2u ? a[1] : song.sel) % NTRK;
        if (sub == 0u && n >= 3u) { /* [94, 33, 0, trk, on] */
            ul_canon[ti].master_on = a[2] ? 1u : 0u;
        } else if (sub == 1u && n >= 8u) { /* [94, 33, 1, trk, head, en, spd, dir, trans+24, off_lo7] */
            uint32_t hi = a[2] & 3u;
            ul_canon_head_t *hd = &ul_canon[ti].head[hi];
            hd->enabled = a[3] ? 1u : 0u;
            hd->speed_idx = (uint8_t)(a[4] % 6u);
            hd->dir = (uint8_t)(a[5] % 3u);
            hd->transpose = (int8_t)clamp((int32_t)a[6] - 24, -24, 24);
            hd->offset = (uint16_t)(a[7] & 127u);
        } else if (sub == 2u && n >= 4u) { /* [94, 33, 2, trk, num(1..16), den(1..16)] */
            ul_poly_set(ti, a[2], a[3]);
        } else if (sub == 3u && n >= 7u) { /* [94, 33, 3, trk, lo7, hi3, pitch+24, cc74, pressure] */
            uint32_t si = (((uint32_t)a[3] & 7u) << 7) | (a[2] & 127u);
            ul_smpe_set(ti, si, (int8_t)clamp((int32_t)a[4] - 24, -24, 24), a[5], a[6]);
        }
        ed_b(94u); ed_b(33u); ed_b(sub & 7u); ed_b(ti);
        ed_b(ul_canon[ti].master_on & 1u);
        ed_b(ul_poly_clk[ti].num & 31u); ed_b(ul_poly_clk[ti].den & 31u);
        ed_b(ul_smpe.count & 127u);
        return 1;
    }

    if (sub_grp == 34u) { /* FL-PAT Mini-Notation Compiler [94, 34, trk, mode(0=expr,1=recipe), ...] */
        uint32_t ti = (n >= 1u ? a[0] : song.sel) % NTRK;
        uint32_t mode = n >= 2u ? a[1] : 1u;
        char buf[UL_FLPAT_MAX_LEN];
        uint32_t len = (uint32_t)clamp(trk[ti].p[P_SLEN], 1, 64);
        memset(buf, 0, sizeof(buf));
        if (mode == 1u && n >= 3u) {
            uint32_t ri = a[2] % UL_FLPAT_RECIPES;
            strncpy(buf, UL_FLPAT_RECIPES_TXT[ri], sizeof(buf) - 1u);
        } else if (mode == 0u && n >= 3u) {
            uint32_t ln = n - 2u;
            if (ln >= sizeof(buf)) ln = sizeof(buf) - 1u;
            for (uint32_t i = 0u; i < ln; i++) buf[i] = (char)(a[2u + i] & 0x7Fu);
        }
        ul_flpat_tok_t tmp[64];
        int hits = ul_flpat_compile(buf, len, tmp, 64u);
        if (hits >= 0) {
            track_t *t = &trk[ti];
            load_begin(t, UNDO_PAT);
            for (uint32_t i = 0u; i < len; i++) {
                step_t *s = &t->step[i];
                memset(s, 0, sizeof(*s));
                if (tmp[i].is_rest) { s->time = ST_REST; continue; }
                s->time = ST_NOTE;
                step_set_chance_v(s, tmp[i].chance);
                step_set_vel(s, 100u);
                if (tmp[i].is_drum) { s->hit = tmp[i].notes[0]; }
                else {
                    s->n = tmp[i].nchord;
                    for (uint32_t k = 0u; k < s->n && k < 4u; k++) s->note[k] = tmp[i].notes[k];
                }
            }
            t->seq_active = hits > 0 ? 1u : 0u;
            pat_sig[ti] = ~steps_sig(t);
            load_end(t);
            ui.force = 1;
        }
        ed_b(94u); ed_b(34u); ed_b(ti); ed_b(hits >= 0 ? 0u : 1u); ed_b(hits >= 0 ? (uint32_t)(hits & 127) : 0u);
        return 1;
    }

    if (sub_grp == 35u) { /* Portable C11 AI SEQ + Non-Destructive Groove Feel */
        uint32_t sub = n >= 1u ? a[0] : 1u;
        uint32_t ti = (n >= 2u ? a[1] : song.sel) % NTRK;
        if (sub == 0u && n >= 7u) { /* [94, 35, 0, trk, role, genre, dens, root, seed, (opt slen)] */
            uint8_t notes[64], vels[64];
            uint32_t slen = n >= 8u ? (uint32_t)clamp((int32_t)a[7], 16, 64) : 16u;
            uint32_t hits = ul_aiseq_generate(a[2], a[3], a[4], a[5], a[6], slen, notes, vels);
            track_t *t = &trk[ti];
            load_begin(t, UNDO_PAT);
            for (uint32_t i = 0u; i < slen; i++) {
                step_t *s = &t->step[i];
                memset(s, 0, sizeof(*s));
                if (!notes[i]) { s->time = ST_REST; continue; }
                s->time = ST_NOTE;
                step_set_vel(s, vels[i]);
                if (a[2] == UL_AISEQ_ROLE_DRUM) s->hit = notes[i];
                else { s->n = 1u; s->note[0] = notes[i]; }
            }
            t->p[P_SLEN] = (int16_t)slen;
            t->seq_active = hits > 0u ? 1u : 0u;
            pat_sig[ti] = ~steps_sig(t);
            load_end(t);
            ui.force = 1;
            ed_b(94u); ed_b(35u); ed_b(0u); ed_b(ti); ed_b(hits & 127u);
            return 1;
        }
        if (sub == 1u && n >= 3u) { /* [94, 35, 1, feel_idx(0..11), intensity(0..100)] */
            ul_groove_feel_set(a[1], a[2]);
            ui.force = 1;
        }
        ed_b(94u); ed_b(35u); ed_b(1u);
        ed_b(ul_groove_tensor.feel_idx & 15u);
        ed_b(ul_groove_tensor.intensity & 127u);
        ed_b(ul_groove_tensor.npu_active & 1u);
        return 1;
    }

    return 0;
}

#endif /* UL_SEQ_PRO_SYSEX_C */
