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
            hd->speed_idx = (uint8_t)(a[4] % 10u);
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
        int hits = ul_flpat_compile_ex(buf, len, (uint32_t)ts_bar_cnt, tmp, 64u);
        if (hits >= 0) {
            track_t *t = &trk[ti];
            load_begin(t, UNDO_PAT);
            for (uint32_t i = 0u; i < len; i++) {
                step_t *s = &t->step[i];
                memset(s, 0, sizeof(*s));
                if (tmp[i].is_rest) { s->time = ST_REST; continue; }
                s->time = ST_NOTE;
                step_set_chance_v(s, tmp[i].chance);
                step_set_ratchet(s, tmp[i].ratchet ? tmp[i].ratchet : 1u);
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
            uint8_t ch[64][4], nc[64], vels[64];
            uint32_t slen = n >= 8u ? (uint32_t)clamp((int32_t)a[7], 16, 64) : 16u;
            track_t *t = &trk[ti];
            uint16_t smask = (uint16_t)scale_mask(t);
            uint32_t hits = ul_aiseq_generate_ex(a[2], a[3], a[4], a[5], smask, a[6], slen, ch, nc, vels);
            load_begin(t, UNDO_PAT);
            for (uint32_t i = 0u; i < slen; i++) {
                step_t *s = &t->step[i];
                memset(s, 0, sizeof(*s));
                if (!nc[i]) { s->time = ST_REST; continue; }
                s->time = ST_NOTE;
                step_set_vel(s, vels[i]);
                if (a[2] == UL_AISEQ_ROLE_DRUM) s->hit = ch[i][0];
                else {
                    s->n = nc[i] > 4u ? 4u : nc[i];
                    for (uint32_t v = 0u; v < s->n; v++) s->note[v] = ch[i][v];
                }
            }
            t->p[P_SLEN] = (int16_t)slen;
            t->seq_active = hits > 0u ? 1u : 0u;
            pat_sig[ti] = ~steps_sig(t);
            load_end(t);
            ui.force = 1;
            ed_b(94u); ed_b(35u); ed_b(0u); ed_b(ti); ed_b(hits & 127u);
            return 1;
        }
        if (sub == 5u && n >= 35u) { /* P7 LiteRT GPU push: [94, 35, 5, gpu_flag, inten, nd0..15+64, vo0..15+64] */
            int8_t nd[16], vo[16];
            for (uint32_t i = 0u; i < 16u; i++) {
                nd[i] = (int8_t)((int32_t)(a[3u + i] & 127u) - 64);
                vo[i] = (int8_t)((int32_t)(a[19u + i] & 127u) - 64);
            }
            ul_groove_feel_push_external(a[1] & 1u, a[2] & 127u, nd, vo);
            ui.force = 1;
        }
        if (sub == 6u && n >= 7u) { /* Core C11 Symbolic Inpaint w/ FGG: [94, 35, 6, trk, mStart, mEnd, dens, seed] */
            track_t *t = &trk[ti];
            uint32_t slen = (uint32_t)clamp(t->p[P_SLEN], 1, 64);
            uint8_t notes[64], vels[64];
            for (uint32_t i = 0u; i < slen; i++) {
                notes[i] = (t->step[i].time == ST_NOTE && t->step[i].n) ? t->step[i].note[0] : 0u;
                vels[i] = step_vel(&t->step[i]) ? step_vel(&t->step[i]) : 96u;
            }
            uint32_t filled = ul_sg_inpaint(slen, a[2], a[3], a[4], (uint8_t)(t->p[P_ROOT] & 127),
                                            (uint16_t)scale_mask(t), (uint32_t)a[5] * 2654435761u + 1337u,
                                            notes, vels);
            load_begin(t, UNDO_PAT);
            for (uint32_t i = (a[2] < slen ? a[2] : slen); i <= (a[3] < slen ? a[3] : slen - 1u); i++) {
                step_t *s = &t->step[i];
                memset(s, 0, sizeof(*s));
                if (!notes[i]) { s->time = ST_REST; continue; }
                s->time = ST_NOTE; s->n = 1u; s->note[0] = notes[i];
                step_set_vel(s, vels[i]);
            }
            pat_sig[ti] = ~steps_sig(t);
            load_end(t);
            ui.force = 1;
            ed_b(94u); ed_b(35u); ed_b(6u); ed_b(ti); ed_b(filled & 127u);
            return 1;
        }
        if (sub == 7u && n >= 4u) { /* Core C11 Humanize Groove: [94, 35, 7, trk, style(0..4), strength(0..100)] */
            int8_t nd[16]; uint8_t vo_dummy[16]; int8_t vo[16];
            uint8_t in_v[16];
            for (uint32_t i = 0u; i < 16u; i++) in_v[i] = 96u;
            ul_sg_humanize_groove(a[2], a[3], in_v, nd, vo_dummy);
            for (uint32_t i = 0u; i < 16u; i++) vo[i] = (int8_t)((int32_t)vo_dummy[i] - 96);
            ul_groove_feel_push_external(0u, a[3] & 127u, nd, vo);
            ui.force = 1;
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

    if (sub_grp == 55u) { /* v5.55 Aksak, FS2002 Swing, Step Gate, Motion Smooth, MIDI Clock/Note Out, Canon Drift, Metric Mod */
        uint32_t act = n >= 1u ? (uint32_t)(a[0] & 0x7Fu) : 0u;
        uint32_t ti = (n >= 2u ? a[1] : song.sel) % NTRK;
        if (act == 1u && n >= 7u) { /* [94, 55, 1, ti, aksak, adaptive_sw, motion_smooth, clk_out, midi_out_lo7, (midi_out_hi1)]; 0x7F = keep unchanged */
            if (a[2] != 0x7Fu) ul_aksak_mode[ti] = (uint8_t)(a[2] % UL_AKSAK_COUNT);
            if (a[3] != 0x7Fu) ul_swing_adaptive[ti] = a[3] ? 1u : 0u;
            if (a[4] != 0x7Fu) {
                ul_motion_smooth[ti] = a[4] ? 1u : 0u;
                for (uint32_t ln = 0u; ln < UL_MLANES; ln++)
                    ul_mlane_cfg[ti].smooth[ln] = ul_motion_smooth[ti] ? 35u : 0u;
            }
            if (a[5] != 0x7Fu) ul_midi_clk_out = a[5] ? 1u : 0u;
            if (a[6] != 0x7Fu) {
                uint32_t hi = (n >= 8u) ? ((uint32_t)(a[7] & 1u) << 7) : 0u;
                ul_seq_midi_out_mask = (uint8_t)((a[6] & 0x7Fu) | hi);
            }
            ui.force = 1;
        } else if (act == 2u && n >= 5u) { /* SET_STEP_GATE [94, 55, 2, ti, lo7, hi3, gate(0..127, 127=TIE128)] */
            uint32_t si = (((uint32_t)a[3] & 7u) << 7) | (a[2] & 127u);
            if (si < NSTEP) {
                uint8_t g = a[4] & 127u;
                ul_step_gate[ti][si] = (g == 127u) ? 128u : g;
            }
        } else if (act == 3u && n >= 5u) { /* SET_CANON_DRIFT [94, 55, 3, ti, head(0..3), speed(0..9), drift+64] */
            uint32_t hi = a[2] & 3u;
            ul_canon[ti].head[hi].speed_idx = (uint8_t)(a[3] < 10u ? a[3] : 3u);
            ul_canon[ti].head[hi].drift_pct = (int8_t)clamp((int32_t)(a[4] & 127u) - 64, -100, 100);
        } else if (act == 4u && n >= 2u) { /* METRIC_MOD [94, 55, 4, ratio: 0=3:2, 1=2:3, 2=4:3, 3=3:4] */
            static const uint8_t NUM[4] = { 3, 2, 4, 3 };
            static const uint8_t DEN[4] = { 2, 3, 3, 4 };
            uint32_t ri = a[1] & 3u;
            int32_t nb = ((int32_t)song.g[G_BPM] * NUM[ri] + (DEN[ri] >> 1)) / DEN[ri];
            song.g[G_BPM] = (int16_t)clamp(nb, 40, 240);
            ui.force = 1;
        }
        ed_b(94u); ed_b(55u); ed_b(act); ed_b(ti);
        ed_b(ul_aksak_mode[ti] & 7u);
        ed_b(ul_swing_adaptive[ti] & 1u);
        ed_b(ul_motion_smooth[ti] & 1u);
        ed_b(ul_midi_clk_out & 1u);
        ed_b(ul_seq_midi_out_mask & 127u);
        ed_b((ul_seq_midi_out_mask >> 7) & 1u);
        for (uint32_t hi = 0u; hi < UL_CANON_HEADS; hi++)
            ed_b((uint32_t)clamp((int32_t)ul_canon[ti].head[hi].drift_pct + 64, 0, 127));
        return 1;
    }

    if (sub_grp == 56u) { /* v5.55 Tessera Suite direct Android/Host bridge */
        uint32_t act = n >= 1u ? (uint32_t)(a[0] & 0x7Fu) : 0u;
        uint32_t ti = (n >= 2u ? a[1] : song.sel) % NTRK;
        ts_ensure_defaults();
        ts_trk_cfg_t *tc = &ts_cfg.trk[ti];
        if (act == 1u && n >= 7u) { /* SET_TRK [94, 56, 1, ti, mode, p0, p1, p2, p3] */
            tc->mode = (uint8_t)(a[2] < TS_ENG_COUNT ? a[2] : 0u);
            switch (tc->mode) {
            case TS_ENG_TURING:  tc->tur_len = (uint8_t)clamp(a[3], 2, 16); tc->tur_prob = a[4] > 100u ? 100u : a[4]; tc->tur_span = (uint8_t)clamp(a[5], 1, 4); break;
            case TS_ENG_EUCLID:  tc->euc_steps = (uint8_t)clamp(a[3], 1, 32); tc->euc_pulses = a[4]; tc->euc_rot = a[5]; break;
            case TS_ENG_ATLAS:   tc->grd_x = a[3]; tc->grd_y = a[4]; tc->grd_dens = a[5] > 100u ? 100u : a[5]; tc->grd_chaos = a[6] > 100u ? 100u : a[6]; break;
            case TS_ENG_MARKOV:  tc->mkv_leap = a[3] > 100u ? 100u : a[3]; tc->mkv_dens = a[4] > 100u ? 100u : a[4]; tc->mkv_span = (uint8_t)clamp(a[5], 1, 4); break;
            case TS_ENG_MORPH:   tc->mrp_pos = a[3]; tc->mrp_a = a[4] & 7u; tc->mrp_b = a[5] & 7u; break;
            case TS_ENG_BOUNCE:  tc->bnc_balls = (uint8_t)clamp(a[3], 1, 5); tc->bnc_speed = a[4]; tc->bnc_angle = a[5]; break;
            default:             tc->seed = (uint16_t)(a[3] ? a[3] * 17u + 3u : 1337u); tc->oct_span = (uint8_t)clamp(a[4], 1, 4); break;
            }
            ts_reset_track_seed(ti);
            ui.force = 1;
        } else if (act == 2u && n >= 3u) { /* GENERATE_PIECE [94, 56, 2, style(0..14), seed] */
            ts_cfg.lf.gen_style = (uint8_t)(a[1] % 15u);
            ts_cfg.lf.gen_seed = (uint16_t)(a[2] ? a[2] : 1337u);
            ts_generate_piece();
            ui.force = 1;
        } else if (act == 3u) { /* COMMIT_TO_STEPS [94, 56, 3, ti] */
            (void)ts_commit_to_steps(ti, 1u, TS_PRT_OVR);
            ui.force = 1;
        }
        ed_b(94u); ed_b(56u); ed_b(act); ed_b(ti);
        ed_b(tc->mode & 31u);
        ed_b(tc->tur_prob & 127u);
        ed_b(tc->euc_steps & 127u);
        ed_b(tc->euc_pulses & 127u);
        ed_b(tc->euc_rot & 127u);
        ed_b(tc->grd_x & 127u);
        ed_b(tc->grd_y & 127u);
        ed_b(tc->grd_dens & 127u);
        ed_b(ts_cfg.lf.gen_style & 15u);
        return 1;
    }

    if (sub_grp == 57u) { /* v5.57 Unified GEN LAB PRO (40 eng), FL-GEN-EDIT & TESSERA ARCHITECT */
        uint32_t act = n >= 1u ? (uint32_t)(a[0] & 0x7Fu) : 0u;
        uint32_t ti = (n >= 2u ? a[1] : song.sel) % NTRK;
        ts_ensure_defaults();
        ul_gen_unified_ensure_defaults();
        if (act == 1u && n >= 4u) { /* GEN_TRK: [94, 57, 1, ti, eng(0..39), run_mode(0..2), (p0..p3)] */
            uint32_t eng = a[2] < SGEN_N ? a[2] : 0u;
            uint32_t rm = a[3] % UGRUN_N;
            if (n >= 8u) {
                ul_gen_trk[ti].p[0] = a[4];
                ul_gen_trk[ti].p[1] = a[5];
                ul_gen_trk[ti].p[2] = a[6];
                ul_gen_trk[ti].p[3] = a[7];
            }
            uint32_t ts_m = ul_gen_apply_unified(&trk[ti], ti, eng, rm);
            if (rm == UGRUN_LIVE && ts_m) {
                ts_cfg.trk[ti].mode = (uint8_t)ts_m;
                ts_reset_track_seed(ti);
            } else if (rm != UGRUN_LIVE && eng >= UL_GEN_LIVE_BASE) {
                ts_cfg.trk[ti].mode = (uint8_t)ts_m;
                (void)ts_commit_to_steps(ti, 1u, TS_PRT_OVR);
            } else if (rm == UGRUN_PRINT) {
                ts_cfg.trk[ti].mode = TS_ENG_OFF;
            }
            ui.force = 1;
        } else if (act == 2u && n >= 4u) { /* FL_CODE: [94, 57, 2, ti, eng, len, bytes...] */
            uint32_t eng = a[2] & 0x7Fu;
            uint32_t len = a[3];
            char buf[UL_GEN_EXPR_MAX];
            if (len > UL_GEN_EXPR_MAX - 1u) len = UL_GEN_EXPR_MAX - 1u;
            if (4u + len > n) len = n - 4u;
            for (uint32_t i = 0u; i < len; i++) buf[i] = (char)(a[4u + i] & 0x7Fu);
            buf[len] = 0;
            ul_gedit_res_t r = ul_gedit_compile_code(ti, eng, buf, len);
            ui.force = 1;
            ed_b(94u); ed_b(57u); ed_b(2u); ed_b(ti);
            ed_b(r.ok ? 1u : 0u); ed_b(r.err_code & 127u); ed_b(r.err_col & 127u); ed_b(r.hits & 127u);
            return 1;
        } else if (act == 3u && n >= 6u) { /* FL_GRID: [94, 57, 3, ti, kind(0=QUAD,1=LIFE), x, y, val] */
            ul_gedit_set_grid(ti, a[2], a[3], a[4], a[5]);
            ui.force = 1;
        } else if (act == 4u && n >= 5u) { /* FL_TABLE: [94, 57, 4, ti, kind, idx, val] */
            ul_gedit_set_table(ti, a[2], a[3], a[4]);
            ui.force = 1;
        } else if (act == 5u && n >= 6u) { /* ARCHITECT: [94, 57, 5, sub_op, ...] */
            uint32_t sub_op = a[1] & 127u; /* 0=set+generate, 1=swap, 2=commit, 3=undo, 4=set only */
            uint32_t cur_ti = song.sel % NTRK;
            if (sub_op == 1u) ts_generate_swap();
            else if (sub_op == 2u) (void)ts_commit_to_steps(a[2] % NTRK, (a[3] ? (uint32_t)clamp(a[3], 1, 64) : 1u), a[4] % 3u);
            else if (sub_op == 3u) (void)ts_undo_commit(a[2] % NTRK);
            else {
                ts_cfg.lf.gen_style = (uint8_t)(a[2] % 15u);
                ts_cfg.meter_mode = (uint8_t)(a[3] & 3u);
                ts_cfg.dur_mode = (uint8_t)(a[4] & 3u);
                ts_cfg.speac_en = (uint8_t)(a[5] ? 1u : 0u);
                if (n >= 7u && a[6]) ts_cfg.lf.gen_seed = (uint16_t)(a[6] * 17u + 13u);
                if (sub_op == 0u) ts_generate_piece();
            }
            ti = cur_ti;
            ui.force = 1;
        } else if (act == 6u && n >= 7u) { /* CORDS32: [94, 57, 6, idx(0..31), on, src, dst, amt_biased64, src_trk, dst_trk] */
            uint32_t ci = a[1] % TS_CORD_LIVE;
            ts_cfg.cords[ci].on = a[2] ? 1u : 0u;
            ts_cfg.cords[ci].src = (uint8_t)(a[3] < TS_CS_N ? a[3] : 0u);
            ts_cfg.cords[ci].dst = (uint8_t)(a[4] < TS_CD_N ? a[4] : 0u);
            ts_cfg.cords[ci].amt = (int8_t)clamp((int32_t)a[5] - 64, -100, 100);
            ts_cfg.cords[ci].src_trk = (uint8_t)(a[6] % NTRK);
            if (n >= 8u) ts_cfg.cords[ci].dst_trk = (uint8_t)(a[7] % NTRK);
            ui.force = 1;
        }
        ed_b(94u); ed_b(57u); ed_b(act); ed_b(ti);
        ed_b(ul_gen_trk[ti].engine & 63u);
        ed_b(ul_gen_trk[ti].run_mode & 3u);
        ed_b(ts_cfg.lf.gen_style & 15u);
        ed_b(ts_cfg.meter_mode & 3u);
        ed_b(ts_cfg.dur_mode & 3u);
        ed_b(ts_cfg.speac_en & 1u);
        ed_b(ts_rt.speac_state & 7u);
        ed_b(ts_rt.auto_fill & 1u);
        return 1;
    }

    return 0;
}

#endif /* UL_SEQ_PRO_SYSEX_C */
