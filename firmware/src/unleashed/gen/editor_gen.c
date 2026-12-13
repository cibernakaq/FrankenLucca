/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Editor Command 98 (ED_GEN): Generative Sequencers control & inspection
 *   op 0: GET          [0]                              -> [0, mode, p0, p1, p2, p3, p4]
 *   op 1: SET & APPLY  [1, trk, mode, p0, p1, p2, p3, p4] -> [1, rc, active_steps]
 *   op 2: INSPECT TRK  [2, trk]                         -> [2, trk, note_st, hit_st, acc_st, sld_st, poly_st, lanes, hash7] */
#define ED_GEN 98u

static int ed_gen_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint32_t op;
    if (cmd != ED_GEN)
        return 0;
    sgen_ensure_defaults();
    op = n ? a[0] : 127u;

    if (op == 0u) {
        ed_b(0u);
        ed_b(sgen.mode);
        if (sgen.mode == SGEN_GRIDS) {
            ed_b(sgen.g_x); ed_b(sgen.g_y); ed_b(sgen.g_fill); ed_b(sgen.g_chaos); ed_b(0u);
        } else if (sgen.mode == SGEN_MARBL) {
            ed_b(sgen.m_deja); ed_b(sgen.m_bias); ed_b(sgen.m_steps); ed_b(sgen.m_seed); ed_b(0u);
        } else if (sgen.mode == SGEN_TB3PO) {
            ed_b(sgen.t_dens); ed_b(sgen.t_acc); ed_b(sgen.t_slide); ed_b(sgen.t_oct); ed_b(sgen.t_seed);
        } else if (sgen.mode == SGEN_HARM) {
            ed_b(sgen.h_prog); ed_b(sgen.h_dens); ed_b(sgen.h_oct); ed_b(sgen.h_seed); ed_b(sgen.h_all);
        } else if (sgen.mode == SGEN_CA1D) {
            ed_b(sgen.ca_rule); ed_b(sgen.ca_dens); ed_b(sgen.ca_oct); ed_b(sgen.ca_seed); ed_b(0u);
        } else if (sgen.mode == SGEN_EUCMKV) {
            ed_b(sgen.em_steps); ed_b(sgen.em_pulses); ed_b(sgen.em_leap); ed_b(sgen.em_seed); ed_b(0u);
        } else {
            ed_b(sgen.cp_motion); ed_b(sgen.cp_ref); ed_b(sgen.cp_dens); ed_b(sgen.cp_seed); ed_b(0u);
        }
        return 1;
    }

    if (op == 1u) {
        uint32_t rc = (n < 8u || a[1] >= NTRK || a[2] >= SGEN_N ||
                       a[3] > 127u || a[4] > 127u || a[5] > 127u || a[6] > 127u || a[7] > 127u) ? 1u : 0u;
        uint32_t active = 0u;
        if (!rc) {
            track_t *t = &trk[a[1]];
            uint32_t i, len;
            sgen.mode = a[2];
            if (sgen.mode == SGEN_GRIDS) {
                sgen.g_x = a[3]; sgen.g_y = a[4]; sgen.g_fill = a[5]; sgen.g_chaos = a[6];
            } else if (sgen.mode == SGEN_MARBL) {
                sgen.m_deja = a[3]; sgen.m_bias = a[4]; sgen.m_steps = a[5]; sgen.m_seed = a[6] ? a[6] : 1u;
            } else if (sgen.mode == SGEN_TB3PO) {
                sgen.t_dens = (uint8_t)clamp((int32_t)a[3], 5, 100);
                sgen.t_acc = (uint8_t)clamp((int32_t)a[4], 0, 100);
                sgen.t_slide = (uint8_t)clamp((int32_t)a[5], 0, 100);
                sgen.t_oct = (uint8_t)clamp((int32_t)a[6], 1, 3);
                sgen.t_seed = a[7] ? a[7] : 1u;
            } else if (sgen.mode == SGEN_HARM) {
                sgen.h_prog = (uint8_t)(a[3] % 6u);
                sgen.h_dens = (uint8_t)clamp((int32_t)a[4], 16, 127);
                sgen.h_oct = (uint8_t)clamp((int32_t)a[5], 1, 5);
                sgen.h_seed = a[6] ? a[6] : 1u;
                sgen.h_all = a[7] ? 1u : 0u;
            } else if (sgen.mode == SGEN_CA1D) {
                sgen.ca_rule = (uint8_t)(a[3] & 3u);
                sgen.ca_dens = (uint8_t)clamp((int32_t)a[4], 10, 100);
                sgen.ca_oct = (uint8_t)clamp((int32_t)a[5], 1, 3);
                sgen.ca_seed = a[6] ? a[6] : 1u;
            } else if (sgen.mode == SGEN_EUCMKV) {
                sgen.em_steps = (uint8_t)clamp((int32_t)a[3], 4, 32);
                sgen.em_pulses = (uint8_t)clamp((int32_t)a[4], 1, sgen.em_steps);
                sgen.em_leap = (uint8_t)clamp((int32_t)a[5], 0, 100);
                sgen.em_seed = a[6] ? a[6] : 1u;
            } else {
                sgen.cp_motion = (uint8_t)(a[3] & 3u);
                sgen.cp_ref = (uint8_t)clamp((int32_t)a[4], 0, (int32_t)NTRK);
                sgen.cp_dens = (uint8_t)clamp((int32_t)a[5], 16, 100);
                sgen.cp_seed = a[6] ? a[6] : 1u;
            }
            sgen_apply(t);
            ui.force = 1;
            len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
            for (i = 0; i < len; i++) {
                if (t->step[i].time == ST_NOTE && (t->step[i].n || t->step[i].hit))
                    active++;
            }
        }
        ed_b(1u);
        ed_b(rc);
        ed_b(active > 127u ? 127u : active);
        return 1;
    }

    if (op == 2u) {
        if (n < 2u || a[1] >= NTRK) {
            ed_b(2u);
            ed_b(127u);
            return 1;
        }
        {
            const track_t *t = &trk[a[1]];
            uint32_t i, len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
            uint32_t n_note = 0, n_hit = 0, n_acc = 0, n_sld = 0, n_poly = 0;
            uint32_t lane_or = 0, lanes = 0, h = 2166136261u;
            for (i = 0; i < len; i++) {
                const step_t *s = &t->step[i];
                if (s->time == ST_NOTE) {
                    if (s->n > 0u) n_note++;
                    if (s->n >= 2u) n_poly++;
                    if (s->hit) {
                        n_hit++;
                        lane_or |= s->hit;
                    }
                    if ((s->flags & SF_ACCENT) || s->acc) n_acc++;
                    if (s->flags & SF_SLIDE) n_sld++;
                }
                h = (h ^ (uint32_t)s->time ^ ((uint32_t)s->hit << 3) ^ ((uint32_t)s->note[0] << 8) ^
                     ((uint32_t)s->flags << 16)) * 16777619u;
            }
            for (i = 0; i < 8u; i++)
                lanes += (lane_or >> i) & 1u;
            ed_b(2u);
            ed_b(a[1]);
            ed_b(n_note > 127u ? 127u : n_note);
            ed_b(n_hit > 127u ? 127u : n_hit);
            ed_b(n_acc > 127u ? 127u : n_acc);
            ed_b(n_sld > 127u ? 127u : n_sld);
            ed_b(n_poly > 127u ? 127u : n_poly);
            ed_b(lanes);
            ed_b((h ^ (h >> 7) ^ (h >> 14)) & 127u);
            return 1;
        }
    }

    ed_b(op);
    ed_b(1u);
    return 1;
}
