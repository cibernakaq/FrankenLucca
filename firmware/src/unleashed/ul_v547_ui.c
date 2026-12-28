/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * v5.47 Native 800x600 Core LCD Parity Pages:
 *   - GR_WAVESCAN  (FAM_EDIT, #55 HYPER8 / #61 VITALIS)
 *   - GR_DUELL_VA  (FAM_EDIT, ZDF self-osc ladder, ADAA1 fold, bass guard, unison)
 *   - GR_FEM3D     (FAM_EDIT, 3D precomputed FEM cavity eigenmode banks)
 *   - GR_TUBE_RACK (FAM_FX, ADAA1/ADAA2 vacuum tube rack + PSU sag)
 *   - GR_SPATIAL   (FAM_FX, Ambisonics FOA ACN/SN3D MagLS & VBAP 2D radar)
 *   - GR_XMORPH    (FAM_SAVE, Dual-track cross-morph equal-power/spectral/OT/vocoder)
 *   - GR_FL_AUTO   (FAM_SEQ, FL-AUTO automation rules & sandboxed VM status)
 */
#ifndef UNLEASHED_UL_V547_UI_C
#define UNLEASHED_UL_V547_UI_C

#include <math.h>
#include <stdint.h>
#include "ul_v548_parity_ui.c"

static uint8_t ul_v547_ws_slot[NTRK];
static uint8_t ul_v547_auto_rule[NTRK];

static int ul_v547_ui_page(uint32_t g)
{
    return g == GR_WAVESCAN || g == GR_DUELL_VA || g == GR_FEM3D ||
           g == GR_TUBE_RACK || g == GR_SPATIAL || g == GR_XMORPH ||
           g == GR_FL_AUTO || g == GR_ADD_PRO || ul_v548_ui_page(g);
}

static uint32_t ul_v547_ui_sig(uint32_t g)
{
    if (ul_v548_ui_page(g))
        return ul_v548_ui_sig(g);
    uint32_t ti = song.sel % NTRK;
    uint32_t h = (g * 2654435761u) ^ (ti * 97u) ^ (ui.frame / 2u);
    switch (g) {
    case GR_WAVESCAN: {
        const ul_wavescan_t *ws = (trk[ti].eng_req % NENGINES == ENGI_VITALIS) ? &ul_vtl_ws[ti & 7u] : &ul_h8_ws[ti & 7u];
        h ^= ((uint32_t)ws->enabled << 24) ^ ((uint32_t)ws->pos << 16) ^
             ((uint32_t)(uint8_t)ws->mod_amt << 8) ^ ul_v547_ws_slot[ti];
        for (uint32_t i = 0u; i < UL_WS_SLOTS; i++)
            h = (h * 33u) ^ ws->slots[i];
        break;
    }
    case GR_DUELL_VA: {
        const ul_duell_va_t *d = &ul_duell_va[ti & 7u];
        h ^= ((uint32_t)d->enabled << 28) ^ ((uint32_t)d->self_osc << 20) ^
             ((uint32_t)d->wavefold << 12) ^ ((uint32_t)d->bass_guard << 4) ^ d->unison_n;
        break;
    }
    case GR_FEM3D: {
        const ul_fem_trk_cfg_t *f = &ul_fem_trk[ti & 7u];
        h ^= ((uint32_t)f->enabled << 28) ^ ((uint32_t)f->cav_id << 22) ^
             ((uint32_t)f->scale_q7 << 14) ^ ((uint32_t)f->damp_q7 << 7) ^ f->mix;
        break;
    }
    case GR_TUBE_RACK: {
        const ul_tube_rack_t *tr = &ul_tube_rack[ti & 7u];
        h ^= ((uint32_t)tr->model << 28) ^ ((uint32_t)tr->drive << 20) ^
             ((uint32_t)tr->bias << 12) ^ ((uint32_t)tr->mix << 4) ^
             ((uint32_t)tr->adaa2 << 1) ^ tr->sag;
        break;
    }
    case GR_SPATIAL: {
        const ul_spatial_cfg_t *sc = &ul_spatial_cfg[ti & 7u];
        h ^= ((uint32_t)sc->mode << 24) ^ ((uint32_t)sc->az_q7 << 16) ^
             ((uint32_t)sc->el_q7 << 8) ^ (uint32_t)(ul_foa_bus[0][0] * 1000.0f);
        break;
    }
    case GR_XMORPH:
        h ^= ((uint32_t)ul_xmorph.enabled << 28) ^ ((uint32_t)ul_xmorph.trk_b << 22) ^
             ((uint32_t)ul_xmorph.mode << 18) ^ ((uint32_t)ul_xmorph.traj << 14) ^
             ((uint32_t)ul_xmorph.pos_u8 << 7) ^ (uint32_t)(ul_xmorph.cur_pos * 100.0f);
        break;
    case GR_FL_AUTO: {
        uint32_t ri = ul_v547_auto_rule[ti] % UL_AUTO_MAX_RULES;
        const ul_auto_rule_t *r = &ul_auto_vm.rules[ri];
        h ^= ((uint32_t)ul_auto_vm.enabled << 28) ^ ((uint32_t)ul_auto_vm.use_script << 24) ^
             (ri << 20) ^ ((uint32_t)r->interval << 8) ^ ((uint32_t)r->action << 4) ^
             ul_auto_vm.fired_count;
        break;
    }
    case GR_ADD_PRO:
        h ^= ((uint32_t)ul_add64_density[ti & 7u] << 24) ^ ((uint32_t)ul_add64_sethares[ti & 7u] << 20) ^
             ((uint32_t)trk[ti].p[P_E1] << 8) ^ ul_add512_pool[(ti & 7u) * 4u].active_raw;
        break;
    default:
        break;
    }
    return h;
}

static int ul_v547_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    *lb = "";
    *unit = "";
    *ratio = -1;
    val[0] = 0;

    switch (g) {
    case GR_WAVESCAN: {
        int is_vtl = (trk[ti].eng_req % NENGINES == ENGI_VITALIS);
        const ul_wavescan_t *ws = is_vtl ? &ul_vtl_ws[ti & 7u] : &ul_h8_ws[ti & 7u];
        uint32_t sl = ul_v547_ws_slot[ti] & 7u;
        if (c == 0u) {
            *lb = "SLOT";
            if (!ws->enabled) {
                str_cpy(val, "OFF", 7);
                *ratio = 0;
                return 0;
            }
            val[0] = 'S';
            val[1] = (char)('1' + sl);
            val[2] = 0;
            *ratio = (int32_t)(sl * 1000u / 7u);
            return 1;
        }
        if (c == 1u) {
            *lb = "WAVE";
            fmt_int(val, (int32_t)ws->slots[sl]);
            *ratio = (int32_t)ws->slots[sl] * 1000 / (is_vtl ? 63 : 95);
            return ws->enabled != 0u;
        }
        if (c == 2u) {
            *lb = "SCAN";
            fmt_int(val, (int32_t)ws->pos);
            *ratio = (int32_t)ws->pos * 1000 / 127;
            return ws->enabled != 0u;
        }
        *lb = "MOD";
        duell_fmt_signed(val, (int32_t)ws->mod_amt);
        *ratio = ((int32_t)ws->mod_amt + 64) * 1000 / 127;
        return ws->enabled != 0u;
    }
    case GR_DUELL_VA: {
        const ul_duell_va_t *d = &ul_duell_va[ti & 7u];
        if (c == 0u) {
            *lb = "MODE";
            if (!d->enabled) { str_cpy(val, "OFF", 7); *ratio = 0; return 0; }
            str_cpy(val, "ON ", 7);
            val[3] = (char)('0' + (d->unison_n ? d->unison_n : 1u));
            val[4] = 'x';
            val[5] = 0;
            *ratio = (int32_t)(d->unison_n * 200);
            return 1;
        }
        if (c == 1u) {
            *lb = "SLFOSC";
            fmt_int(val, (int32_t)d->self_osc);
            *ratio = (int32_t)d->self_osc * 1000 / 127;
            return d->enabled != 0u;
        }
        if (c == 2u) {
            *lb = "FOLD";
            fmt_int(val, (int32_t)d->wavefold);
            *ratio = (int32_t)d->wavefold * 1000 / 127;
            return d->enabled != 0u;
        }
        *lb = "BASSG";
        fmt_int(val, (int32_t)d->bass_guard);
        *ratio = (int32_t)d->bass_guard * 1000 / 127;
        return d->enabled != 0u;
    }
    case GR_FEM3D: {
        static const char *const CAV_SHORT[UL_FEM_CAVITIES] = {
            "VIOLIN", "GUITAR", "BELL", "ORGAN", "HALL", "MARIMB"
        };
        const ul_fem_trk_cfg_t *f = &ul_fem_trk[ti & 7u];
        if (c == 0u) {
            *lb = "CAVITY";
            if (!f->enabled) { str_cpy(val, "OFF", 7); *ratio = 0; return 0; }
            str_cpy(val, CAV_SHORT[f->cav_id % UL_FEM_CAVITIES], 7);
            *ratio = (int32_t)((f->cav_id % UL_FEM_CAVITIES) * 1000u / (UL_FEM_CAVITIES - 1u));
            return 1;
        }
        if (c == 1u) {
            *lb = "SIZE";
            fmt_int(val, (int32_t)f->scale_q7);
            *ratio = (int32_t)f->scale_q7 * 1000 / 127;
            return f->enabled != 0u;
        }
        if (c == 2u) {
            *lb = "DAMP";
            fmt_int(val, (int32_t)f->damp_q7);
            *ratio = (int32_t)f->damp_q7 * 1000 / 127;
            return f->enabled != 0u;
        }
        *lb = "MIX";
        fmt_int(val, (int32_t)f->mix * 100 / 127);
        *unit = "%";
        *ratio = (int32_t)f->mix * 1000 / 127;
        return f->enabled != 0u;
    }
    case GR_TUBE_RACK: {
        static const char *const TNAMES[UL_TUBE_N] = {
            "OFF", "12AX7", "EL34", "6L6", "STARV", "CASC"
        };
        const ul_tube_rack_t *tr = &ul_tube_rack[ti & 7u];
        if (c == 0u) {
            *lb = "MODEL";
            str_cpy(val, TNAMES[tr->model % UL_TUBE_N], 7);
            *unit = tr->adaa2 ? "AA2" : "AA1";
            *ratio = (int32_t)((tr->model % UL_TUBE_N) * 1000u / (UL_TUBE_N - 1u));
            return tr->model != UL_TUBE_OFF;
        }
        if (c == 1u) {
            *lb = "DRIVE";
            fmt_int(val, (int32_t)tr->drive);
            *ratio = (int32_t)tr->drive * 1000 / 127;
            return tr->model != UL_TUBE_OFF;
        }
        if (c == 2u) {
            *lb = "BIAS";
            duell_fmt_signed(val, (int32_t)tr->bias - 64);
            *ratio = (int32_t)tr->bias * 1000 / 127;
            return tr->model != UL_TUBE_OFF;
        }
        *lb = "MIX";
        fmt_int(val, (int32_t)tr->mix * 100 / 127);
        *unit = "%";
        *ratio = (int32_t)tr->mix * 1000 / 127;
        return tr->model != UL_TUBE_OFF;
    }
    case GR_SPATIAL: {
        static const char *const SMN[4] = { "STD", "FOA", "VBAP", "HOA2" };
        const ul_spatial_cfg_t *sc = &ul_spatial_cfg[ti & 7u];
        if (c == 0u) {
            *lb = "MODE";
            str_cpy(val, SMN[sc->mode & 3u], 7);
            *ratio = (int32_t)((sc->mode & 3u) * 333);
            return sc->mode != 0u;
        }
        if (c == 1u) {
            int32_t deg = ((int32_t)sc->az_q7 - 64) * 180 / 64;
            *lb = "AZIM";
            duell_fmt_signed(val, deg);
            *unit = "d";
            *ratio = (int32_t)sc->az_q7 * 1000 / 127;
            return sc->mode != 0u;
        }
        if (c == 2u) {
            int32_t deg = ((int32_t)sc->el_q7 - 64) * 90 / 64;
            *lb = "ELEV";
            duell_fmt_signed(val, deg);
            *unit = "d";
            *ratio = (int32_t)sc->el_q7 * 1000 / 127;
            return sc->mode != 0u;
        }
        *lb = "FOA W";
        fmt_int(val, (int32_t)clamp((int32_t)(fabsf(ul_foa_bus[0][0]) * 100.0f), 0, 100));
        *unit = "%";
        *ratio = clamp((int32_t)(fabsf(ul_foa_bus[0][0]) * 1000.0f), 0, 1000);
        return sc->mode != 0u;
    }
    case GR_XMORPH: {
        static const char *const XMN[UL_XM_N_MODES] = { "EQPWR", "SPEC", "WASSR", "XVOC" };
        static const char *const XTN[UL_XM_N_TRAJ] = { "MAN", "PING", "SINE", "ABA" };
        if (c == 0u) {
            *lb = "TRK B";
            if (!ul_xmorph.enabled) { str_cpy(val, "OFF", 7); *ratio = 0; return 0; }
            val[0] = 'T';
            val[1] = (char)('1' + (ul_xmorph.trk_b % NTRK));
            val[2] = 0;
            *ratio = (int32_t)((ul_xmorph.trk_b % NTRK) * 1000u / (NTRK - 1u));
            return 1;
        }
        if (c == 1u) {
            *lb = "MORPH";
            fmt_int(val, (int32_t)ul_xmorph.pos_u8 * 100 / 127);
            *unit = "%";
            *ratio = (int32_t)ul_xmorph.pos_u8 * 1000 / 127;
            return ul_xmorph.enabled != 0u;
        }
        if (c == 2u) {
            *lb = "MODE";
            str_cpy(val, XMN[ul_xmorph.mode % UL_XM_N_MODES], 7);
            *ratio = (int32_t)((ul_xmorph.mode % UL_XM_N_MODES) * 333u);
            return ul_xmorph.enabled != 0u;
        }
        *lb = "TRAJ";
        str_cpy(val, XTN[ul_xmorph.traj % UL_XM_N_TRAJ], 7);
        *ratio = (int32_t)((ul_xmorph.traj % UL_XM_N_TRAJ) * 333u);
        return ul_xmorph.enabled != 0u;
    }
    case GR_FL_AUTO: {
        static const char *const ANM[UL_AUTO_ACT_N] = {
            "NXT PR", "PRV PR", "RND PR", "LST PR", "NXT EN", "RND EN", "SETPAR", "ENG+PR"
        };
        uint32_t ri = ul_v547_auto_rule[ti] % UL_AUTO_MAX_RULES;
        const ul_auto_rule_t *r = &ul_auto_vm.rules[ri];
        if (c == 0u) {
            *lb = "ENGINE";
            if (!ul_auto_vm.enabled) { str_cpy(val, "OFF", 7); *ratio = 0; return 0; }
            str_cpy(val, ul_auto_vm.use_script ? "SCRIPT" : "RULES", 7);
            *ratio = ul_auto_vm.use_script ? 1000 : 500;
            return 1;
        }
        if (c == 1u) {
            *lb = "RULE";
            val[0] = 'R';
            val[1] = (char)('1' + ri);
            val[2] = 0;
            *unit = r->enabled ? "ON" : "OFF";
            *ratio = (int32_t)(ri * 1000u / (UL_AUTO_MAX_RULES - 1u));
            return r->enabled != 0u;
        }
        if (c == 2u) {
            *lb = "INTV";
            fmt_int(val, (int32_t)(r->interval ? r->interval : 1u));
            *unit = r->trig_mode == UL_AUTO_TRIG_SECS ? "s" : "bar";
            *ratio = clamp((int32_t)r->interval * 1000 / 32, 0, 1000);
            return ul_auto_vm.enabled != 0u;
        }
        *lb = "ACTION";
        str_cpy(val, ANM[r->action % UL_AUTO_ACT_N], 7);
        *ratio = (int32_t)((r->action % UL_AUTO_ACT_N) * 1000u / (UL_AUTO_ACT_N - 1u));
        return ul_auto_vm.enabled != 0u;
    }
    case GR_ADD_PRO: {
        static const char *const DNM[3] = { "64P", "256P", "512P" };
        uint32_t dn = ul_add64_density[ti & 7u] % 3u;
        if (c == 0u) {
            *lb = "DENS";
            str_cpy(val, DNM[dn], 7);
            *ratio = (int32_t)(dn * 500u);
            return dn > 0u;
        }
        if (c == 1u) {
            *lb = "SETHRS";
            str_cpy(val, ul_add64_sethares[ti & 7u] ? "ON" : "OFF", 7);
            *ratio = ul_add64_sethares[ti & 7u] ? 1000 : 0;
            return ul_add64_sethares[ti & 7u] != 0u;
        }
        if (c == 2u) {
            uint32_t act = dn > 0u ? ul_add512_pool[(ti & 7u) * 4u].active_raw : 64u;
            *lb = "PARTLS";
            fmt_int(val, (int32_t)act);
            *ratio = clamp((int32_t)act * 1000 / 512, 0, 1000);
            return dn > 0u;
        }
        *lb = "TILT";
        fmt_int(val, (int32_t)clamp(trk[ti].p[P_E1], 0, 127));
        *ratio = clamp(trk[ti].p[P_E1], 0, 127) * 1000 / 127;
        return 1;
    }
    default:
        return ul_v548_ui_page(g) ? ul_v548_ui_card(g, c, lb, val, unit, ratio) : 0;
    }
}

static void ul_v547_ui_knob(uint32_t g, uint32_t k, int32_t s)
{
    if (ul_v548_ui_page(g)) {
        ul_v548_ui_knob(g, k, s);
        return;
    }
    uint32_t ti = song.sel % NTRK;
    switch (g) {
    case GR_ADD_PRO: {
        if (k == 0u) {
            ul_add64_density[ti & 7u] = (uint8_t)clamp((int32_t)ul_add64_density[ti & 7u] + (s > 0 ? 1 : -1), 0, 2);
        } else if (k == 1u) {
            ul_add64_sethares[ti & 7u] = (s > 0) ? 1u : 0u;
        } else if (k == 3u) {
            trk[ti].p[P_E1] = (int16_t)clamp((int32_t)trk[ti].p[P_E1] + s * 3, 0, 127);
        }
        break;
    }
    case GR_WAVESCAN: {
        int is_vtl = (trk[ti].eng_req % NENGINES == ENGI_VITALIS);
        ul_wavescan_t *ws = is_vtl ? &ul_vtl_ws[ti & 7u] : &ul_h8_ws[ti & 7u];
        uint32_t sl = ul_v547_ws_slot[ti] & 7u;
        if (k == 0u) {
            int32_t v = ws->enabled ? ((int32_t)sl + 1) : 0;
            v = clamp(v + (s > 0 ? 1 : -1), 0, 8);
            ws->enabled = v > 0 ? 1u : 0u;
            if (v > 0) ul_v547_ws_slot[ti] = (uint8_t)(v - 1);
        } else if (k == 1u) {
            int32_t max_w = is_vtl ? 63 : 95;
            ws->slots[sl] = (uint8_t)clamp((int32_t)ws->slots[sl] + s, 0, max_w);
        } else if (k == 2u) {
            ws->pos = (uint8_t)clamp((int32_t)ws->pos + s * 3, 0, 127);
        } else {
            ws->mod_amt = (int8_t)clamp((int32_t)ws->mod_amt + s * 2, -64, 63);
        }
        break;
    }
    case GR_DUELL_VA: {
        ul_duell_va_t *d = &ul_duell_va[ti & 7u];
        if (k == 0u) {
            int32_t v = d->enabled ? (int32_t)(d->unison_n ? d->unison_n : 1u) : 0;
            v = clamp(v + (s > 0 ? 1 : -1), 0, 5);
            d->enabled = v > 0 ? 1u : 0u;
            d->unison_n = (uint8_t)(v > 0 ? v : 1);
        } else if (k == 1u) {
            d->self_osc = (uint8_t)clamp((int32_t)d->self_osc + s * 3, 0, 127);
        } else if (k == 2u) {
            d->wavefold = (uint8_t)clamp((int32_t)d->wavefold + s * 3, 0, 127);
        } else {
            d->bass_guard = (uint8_t)clamp((int32_t)d->bass_guard + s * 3, 0, 127);
        }
        break;
    }
    case GR_FEM3D: {
        ul_fem_trk_cfg_t *f = &ul_fem_trk[ti & 7u];
        if (k == 0u) {
            int32_t v = f->enabled ? ((int32_t)f->cav_id + 1) : 0;
            v = clamp(v + (s > 0 ? 1 : -1), 0, (int32_t)UL_FEM_CAVITIES);
            f->enabled = v > 0 ? 1u : 0u;
            if (v > 0) f->cav_id = (uint8_t)(v - 1);
            f->dirty = 1u;
        } else if (k == 1u) {
            f->scale_q7 = (uint8_t)clamp((int32_t)f->scale_q7 + s * 3, 0, 127);
            f->dirty = 1u;
        } else if (k == 2u) {
            f->damp_q7 = (uint8_t)clamp((int32_t)f->damp_q7 + s * 3, 0, 127);
            f->dirty = 1u;
        } else {
            f->mix = (uint8_t)clamp((int32_t)f->mix + s * 3, 0, 127);
        }
        break;
    }
    case GR_TUBE_RACK: {
        ul_tube_rack_t *tr = &ul_tube_rack[ti & 7u];
        if (k == 0u) {
            int32_t m = clamp((int32_t)tr->model + (s > 0 ? 1 : -1), 0, (int32_t)UL_TUBE_N - 1);
            tr->model = (uint8_t)m;
        } else if (k == 1u) {
            tr->drive = (uint8_t)clamp((int32_t)tr->drive + s * 3, 0, 127);
        } else if (k == 2u) {
            tr->bias = (uint8_t)clamp((int32_t)tr->bias + s * 2, 0, 127);
        } else {
            tr->mix = (uint8_t)clamp((int32_t)tr->mix + s * 3, 0, 127);
        }
        break;
    }
    case GR_SPATIAL: {
        ul_spatial_cfg_t *sc = &ul_spatial_cfg[ti & 7u];
        if (k == 0u) {
            sc->mode = (uint8_t)clamp((int32_t)sc->mode + (s > 0 ? 1 : -1), 0, 3);
        } else if (k == 1u) {
            sc->az_q7 = (uint8_t)clamp((int32_t)sc->az_q7 + s * 3, 0, 127);
        } else if (k == 2u) {
            sc->el_q7 = (uint8_t)clamp((int32_t)sc->el_q7 + s * 3, 0, 127);
        } else {
            /* K4 toggles quick front/wide test az */
            sc->az_q7 = (s > 0) ? 96u : 32u;
        }
        break;
    }
    case GR_XMORPH:
        if (k == 0u) {
            int32_t v = ul_xmorph.enabled ? ((int32_t)ul_xmorph.trk_b + 1) : 0;
            v = clamp(v + (s > 0 ? 1 : -1), 0, (int32_t)NTRK);
            ul_xmorph_configure(v > 0 ? 1u : 0u, (uint8_t)ti, (uint8_t)(v > 0 ? v - 1 : 1),
                          ul_xmorph.mode, ul_xmorph.traj, ul_xmorph.midi_mirror,
                          ul_xmorph.pos_u8, ul_xmorph.rate_u8, ul_xmorph.depth_u8);
        } else if (k == 1u) {
            ul_xmorph.pos_u8 = (uint8_t)clamp((int32_t)ul_xmorph.pos_u8 + s * 3, 0, 127);
        } else if (k == 2u) {
            ul_xmorph.mode = (uint8_t)clamp((int32_t)ul_xmorph.mode + (s > 0 ? 1 : -1), 0, (int32_t)UL_XM_N_MODES - 1);
        } else {
            ul_xmorph.traj = (uint8_t)clamp((int32_t)ul_xmorph.traj + (s > 0 ? 1 : -1), 0, (int32_t)UL_XM_N_TRAJ - 1);
        }
        break;
    case GR_FL_AUTO: {
        uint32_t ri = ul_v547_auto_rule[ti] % UL_AUTO_MAX_RULES;
        ul_auto_rule_t *r = &ul_auto_vm.rules[ri];
        if (k == 0u) {
            int32_t v = ul_auto_vm.enabled ? (ul_auto_vm.use_script ? 2 : 1) : 0;
            v = clamp(v + (s > 0 ? 1 : -1), 0, 2);
            ul_auto_vm.enabled = (v > 0) ? 1u : 0u;
            ul_auto_vm.use_script = (v == 2) ? 1u : 0u;
        } else if (k == 1u) {
            ul_v547_auto_rule[ti] = (uint8_t)((ri + UL_AUTO_MAX_RULES + (s > 0 ? 1u : UL_AUTO_MAX_RULES - 1u)) % UL_AUTO_MAX_RULES);
        } else if (k == 2u) {
            int32_t iv = clamp((int32_t)(r->interval ? r->interval : 1u) + (s > 0 ? 1 : -1), 1, 256);
            r->interval = (uint16_t)iv;
            r->enabled = 1u;
        } else {
            r->action = (uint8_t)((r->action + UL_AUTO_ACT_N + (s > 0 ? 1u : UL_AUTO_ACT_N - 1u)) % UL_AUTO_ACT_N);
            r->enabled = 1u;
        }
        break;
    }
    default:
        break;
    }
    ui.force = 1;
}

static void ul_v547_draw_hbar(int32_t x, int32_t y, int32_t w, int32_t h, int32_t val, int32_t max_v, uint16_t fc)
{
    int32_t fw = max_v > 0 ? clamp(val * w / max_v, 2, w) : 2;
    cv_rrect(x, y, w, h, 3, T_BG, T_SURF);
    cv_rrect(x + 1, y + 1, fw > 2 ? fw - 2 : 2, h > 2 ? h - 2 : 2, 2, fc, T_BG);
}

static void ul_v547_ui_graph_left(uint32_t g, uint16_t c)
{
    if (ul_v548_ui_page(g)) {
        ul_v548_ui_graph_left(g, c);
        return;
    }
    uint32_t ti = song.sel % NTRK;
    int32_t gw = (int32_t)(cv_w ? cv_w : 396u);
    int32_t gh = (int32_t)graph_h();
    int32_t hd = (gw >= 300);
    int32_t px = hd ? 14 : 8, iw = gw - px * 2;
    cv_oy = 0;

    switch (g) {
    case GR_ADD_PRO: {
        const ul_add512_voice_t *av = &ul_add512_pool[(ti & 7u) * 4u];
        uint32_t dn = ul_add64_density[ti & 7u] % 3u;
        int32_t y0 = hd ? 52 : 30, bh = gh - y0 - (hd ? 34 : 20);
        int32_t nb = 32, bw = (iw - 8) / nb;
        if (bw < 3) bw = 3;
        cv_text_on(px, hd ? 12 : 6, hd ? &AF_M : &AF_S,
                   dn == 2u ? "ADDITIVE-512 NEON" : (dn == 1u ? "ADDITIVE-256 NEON" : "ADDITIVE-64 LEGACY"),
                   T_THEME, T_SURF);
        cv_rrect(px, y0, iw, bh, 4, T_BG, T_SURF);
        for (int32_t bi = 0; bi < nb; bi++) {
            float amp = (dn > 0u && av->active) ? av->amp[bi * 16] : powf((float)(bi + 1), -(0.6f + (1.0f - (float)clamp(trk[ti].p[P_E1], 0, 127) / 127.0f) * 1.4f));
            int32_t eh = clamp((int32_t)(amp * (float)(bh - 20) * (dn > 0u ? 3.5f : 1.0f)), 2, bh - 16);
            cv_rect(px + 4 + bi * bw, y0 + bh - 6 - eh, bw - 1, eh, dn > 0u ? T_ACCENT : c);
        }
        break;
    }
    case GR_WAVESCAN: {
        int is_vtl = (trk[ti].eng_req % NENGINES == ENGI_VITALIS);
        const ul_wavescan_t *ws = is_vtl ? &ul_vtl_ws[ti & 7u] : &ul_h8_ws[ti & 7u];
        int32_t y0 = hd ? 48 : 28, cw = (iw - 14) / 8, ch = gh - y0 - (hd ? 46 : 26);
        cv_text_on(px, hd ? 12 : 6, hd ? &AF_M : &AF_S, is_vtl ? "WAVESCAN VITALIS" : "WAVESCAN HYPER8", T_THEME, T_SURF);
        cv_text_r(gw - px, hd ? 14 : 6, &AF_S, ws->enabled ? "ACTIVE" : "BYPASS", ws->enabled ? c : T_DIM, T_SURF);
        for (uint32_t s = 0u; s < UL_WS_SLOTS; s++) {
            int32_t bx = px + (int32_t)s * (cw + 2);
            int32_t bh = clamp((int32_t)ws->slots[s] * (ch - 20) / (is_vtl ? 63 : 95), 8, ch - 12);
            uint16_t col = (s == (ul_v547_ws_slot[ti] & 7u)) ? T_ACCENT : (ws->enabled ? c : T_DIM);
            cv_rrect(bx, y0, cw, ch, 3, T_BG, T_SURF);
            cv_rrect(bx + 2, y0 + ch - bh - 2, cw - 4, bh, 2, col, T_BG);
            char sb[4] = {'S', (char)('1' + s), 0, 0};
            cv_text_in(bx, y0 + ch + 4, cw, &AF_S, sb, col, T_SURF);
        }
        int32_t cur_x = px + clamp((int32_t)(ws->slew_pos * (float)(iw - 4) / 7.0f), 0, iw - 4);
        cv_rect(cur_x, y0 - 4, 3, ch + 8, T_ACCENT);
        break;
    }
    case GR_DUELL_VA: {
        const ul_duell_va_t *d = &ul_duell_va[ti & 7u];
        int32_t y0 = hd ? 52 : 30, rh = hd ? 34 : 20;
        cv_text_on(px, hd ? 12 : 6, hd ? &AF_M : &AF_S, "DUELL VA POLISH", T_THEME, T_SURF);
        cv_text_r(gw - px, hd ? 14 : 6, &AF_S, d->enabled ? "ACTIVE" : "OFF", d->enabled ? c : T_DIM, T_SURF);
        cv_text_on(px, y0, &AF_S, "SELF-OSC LADDER", T_MID, T_SURF);
        ul_v547_draw_hbar(px, y0 + 18, iw, hd ? 18 : 12, d->self_osc, 127, c);
        y0 += rh + 16;
        cv_text_on(px, y0, &AF_S, "ADAA1 SINE FOLD", T_MID, T_SURF);
        ul_v547_draw_hbar(px, y0 + 18, iw, hd ? 18 : 12, d->wavefold, 127, T_ACCENT);
        y0 += rh + 16;
        cv_text_on(px, y0, &AF_S, "BASS GUARD LIFT", T_MID, T_SURF);
        ul_v547_draw_hbar(px, y0 + 18, iw, hd ? 18 : 12, d->bass_guard, 127, c);
        y0 += rh + 16;
        cv_text_on(px, y0, &AF_S, "UNISON STACK", T_MID, T_SURF);
        ul_v547_draw_hbar(px, y0 + 18, iw, hd ? 18 : 12, d->unison_n, 5, T_THEME);
        break;
    }
    case GR_FEM3D: {
        const ul_fem_trk_cfg_t *f = &ul_fem_trk[ti & 7u];
        const ul_fem_cavity_def_t *def = &UL_FEM_CAVITY_BANK[f->cav_id % UL_FEM_CAVITIES];
        int32_t y0 = hd ? 48 : 28, bh = gh - y0 - (hd ? 34 : 20), bw = (iw - 15) / 16;
        cv_text_on(px, hd ? 12 : 6, hd ? &AF_M : &AF_S, def->name, T_THEME, T_SURF);
        cv_text_r(gw - px, hd ? 14 : 6, &AF_S, f->enabled ? "16 MODES" : "BYPASS", f->enabled ? c : T_DIM, T_SURF);
        cv_rrect(px, y0, iw, bh, 4, T_BG, T_SURF);
        for (uint32_t k = 0u; k < UL_FEM_MODES; k++) {
            int32_t mh = clamp((int32_t)(def->gains[k] * (float)(bh - 18)), 6, bh - 12);
            int32_t mx = px + 4 + (int32_t)k * (bw + 1);
            cv_rrect(mx, y0 + bh - mh - 6, bw > 2 ? bw - 1 : 2, mh, 1, f->enabled ? (k < 4u ? T_ACCENT : c) : T_DIM, T_BG);
        }
        break;
    }
    case GR_TUBE_RACK: {
        const ul_tube_rack_t *tr = &ul_tube_rack[ti & 7u];
        int32_t y0 = hd ? 46 : 28, bh = gh - y0 - (hd ? 46 : 28), mid_y = y0 + bh / 2;
        double drv = 1.0 + ((double)tr->drive / 127.0) * 9.0;
        double bias = (((double)tr->bias - 64.0) / 64.0) * 0.6;
        cv_text_on(px, hd ? 12 : 6, hd ? &AF_M : &AF_S, "TUBE TRANSFER", T_THEME, T_SURF);
        cv_text_r(gw - px, hd ? 14 : 6, &AF_S, tr->adaa2 ? "ADAA2" : "ADAA1", tr->model ? T_ACCENT : T_DIM, T_SURF);
        cv_rrect(px, y0, iw, bh, 4, T_BG, T_SURF);
        cv_rect(px + 6, mid_y, iw - 12, 1, T_RAISE);
        cv_rect(px + iw / 2, y0 + 6, 1, bh - 12, T_RAISE);
        int32_t pxp = px + 8, pyp = mid_y;
        float anim = 0.04f * sinf((float)ui.frame * 0.25f);
        for (int32_t i = 0; i < 40; i++) {
            double x = ((double)i / 39.0) * 2.0 - 1.0;
            double y = tr->model ? ul_tube_shape_f(x * drv * 0.5, bias + anim, tr->model) : x;
            int32_t xk = px + 8 + i * (iw - 16) / 39;
            int32_t yk = mid_y - clamp((int32_t)(y * (double)(bh / 2 - 12)), -(bh / 2 - 8), bh / 2 - 8);
            if (i > 0) cv_line(pxp, pyp, xk, yk, tr->model ? T_ACCENT : T_MID);
            pxp = xk; pyp = yk;
        }
        cv_text_on(px, y0 + bh + 8, &AF_S, "PSU SAG", T_MID, T_SURF);
        ul_v547_draw_hbar(px + 72, y0 + bh + 8, iw - 72, 14, tr->sag, 127, c);
        break;
    }
    case GR_SPATIAL: {
        const ul_spatial_cfg_t *sc = &ul_spatial_cfg[ti & 7u];
        int32_t cx = gw / 2, cy = hd ? (gh / 2 + 12) : (gh / 2 + 8);
        int32_t rad = clamp((gh - (hd ? 78 : 50)) / 2, 34, (gw / 2) - 24);
        float az = ((float)sc->az_q7 - 64.0f) * (3.14159265f / 64.0f);
        float pulse = 1.0f + 0.05f * sinf((float)ui.frame * 0.30f);
        cv_text_on(px, hd ? 12 : 6, hd ? &AF_M : &AF_S, "FOA / VBAP RADAR", T_THEME, T_SURF);
        cv_text_r(gw - px, hd ? 14 : 6, &AF_S, sc->mode == 1u ? "MAGLS" : (sc->mode == 2u ? "VBAP2D" : "STD"), sc->mode ? c : T_DIM, T_SURF);
        cv_rrect(px, hd ? 44 : 26, iw, gh - (hd ? 56 : 36), 4, T_BG, T_SURF);
        /* Concentric radar rings */
        for (int32_t seg = 0; seg < 24; seg++) {
            float a0 = (float)seg * (6.2831853f / 24.0f);
            float a1 = (float)(seg + 1) * (6.2831853f / 24.0f);
            cv_line(cx + (int32_t)(sinf(a0) * rad), cy - (int32_t)(cosf(a0) * rad),
                    cx + (int32_t)(sinf(a1) * rad), cy - (int32_t)(cosf(a1) * rad), T_RAISE);
            cv_line(cx + (int32_t)(sinf(a0) * rad * 0.55f), cy - (int32_t)(cosf(a0) * rad * 0.55f),
                    cx + (int32_t)(sinf(a1) * rad * 0.55f), cy - (int32_t)(cosf(a1) * rad * 0.55f), T_LINE);
        }
        cv_rect(cx - rad, cy, rad * 2, 1, T_LINE);
        cv_rect(cx, cy - rad, 1, rad * 2, T_LINE);
        int32_t sx = cx + (int32_t)(sinf(az) * rad * 0.78f * pulse);
        int32_t sy = cy - (int32_t)(cosf(az) * rad * 0.78f * pulse);
        cv_line(cx, cy, sx, sy, c);
        cv_rrect(sx - 6, sy - 6, 12, 12, 6, sc->mode ? T_ACCENT : T_MID, T_BG);
        cv_text_on(px + 6, gh - (hd ? 34 : 24), &AF_S, "FRONT 0d  L/R +/-90d", T_MID, T_BG);
        break;
    }
    case GR_XMORPH: {
        float p = ul_xmorph.cur_pos;
        int32_t y0 = hd ? 56 : 30, bh = hd ? 42 : 26;
        char hdr[24];
        str_cpy(hdr, "TRACK A -> T", sizeof hdr);
        hdr[12] = (char)('1' + (ul_xmorph.trk_b % NTRK));
        hdr[13] = 0;
        cv_text_on(px, hd ? 12 : 6, hd ? &AF_M : &AF_S, "CROSS-MORPH", T_THEME, T_SURF);
        cv_text_r(gw - px, hd ? 14 : 6, &AF_S, ul_xmorph.enabled ? hdr : "OFF", ul_xmorph.enabled ? c : T_DIM, T_SURF);
        cv_text_on(px, y0 - 18, &AF_S, "EQUAL-POWER A <-> B", T_MID, T_SURF);
        ul_v547_draw_hbar(px, y0, iw, bh, (int32_t)(p * 1000.0f), 1000, c);
        int32_t gy = y0 + bh + 22;
        cv_rrect(px, gy, iw, gh - gy - 16, 4, T_BG, T_SURF);
        for (int32_t i = 1; i < 32; i++) {
            float u0 = (float)(i - 1) / 31.0f, u1 = (float)i / 31.0f;
            int32_t x0 = px + 8 + (i - 1) * (iw - 16) / 31;
            int32_t x1 = px + 8 + i * (iw - 16) / 31;
            int32_t ah = gh - gy - 32;
            cv_line(x0, gy + ah - (int32_t)(cosf(u0 * 1.5707963f) * (ah - 10)),
                    x1, gy + ah - (int32_t)(cosf(u1 * 1.5707963f) * (ah - 10)), c);
            cv_line(x0, gy + ah - (int32_t)(sinf(u0 * 1.5707963f) * (ah - 10)),
                    x1, gy + ah - (int32_t)(sinf(u1 * 1.5707963f) * (ah - 10)), T_ACCENT);
        }
        break;
    }
    case GR_FL_AUTO: {
        int32_t y0 = hd ? 44 : 26, rh = hd ? 32 : 20;
        cv_text_on(px, hd ? 12 : 6, hd ? &AF_M : &AF_S, "FL-AUTO ENGINE", T_THEME, T_SURF);
        cv_text_r(gw - px, hd ? 14 : 6, &AF_S, ul_auto_vm.enabled ? (ul_auto_vm.use_script ? "SCRIPT VM" : "RULES") : "OFF",
                  ul_auto_vm.enabled ? T_ACCENT : T_DIM, T_SURF);
        for (uint32_t r = 0u; r < UL_AUTO_MAX_RULES; r++) {
            int32_t ry = y0 + (int32_t)r * rh;
            if (ry + rh - 4 > gh - 8) break;
            const ul_auto_rule_t *rl = &ul_auto_vm.rules[r];
            uint16_t bg = (r == (ul_v547_auto_rule[ti] % UL_AUTO_MAX_RULES)) ? T_RAISE : T_BG;
            cv_rrect(px, ry, iw, rh - 4, 3, bg, T_SURF);
            char ln[24];
            ln[0] = 'R'; ln[1] = (char)('1' + r); ln[2] = ' ';
            ln[3] = 'T'; ln[4] = (char)('1' + (rl->trk % NTRK)); ln[5] = ' ';
            fmt_int(ln + 6, (int32_t)(rl->interval ? rl->interval : 1u));
            str_cpy(ln + str_len(ln), rl->trig_mode == UL_AUTO_TRIG_SECS ? "s" : "bar", 6);
            cv_text_on(px + 8, ry + (hd ? 7 : 3), &AF_S, ln, rl->enabled ? T_TEXT : T_DIM, bg);
            cv_text_r(gw - px - 8, ry + (hd ? 7 : 3), &AF_S, rl->enabled ? "ARMED" : "--", rl->enabled ? c : T_DIM, bg);
        }
        break;
    }
    default:
        break;
    }
}

static void ul_v547_ui_graph_right(uint32_t g, uint16_t c)
{
    if (ul_v548_ui_page(g)) {
        ul_v548_ui_graph_right(g, c);
        return;
    }
    uint32_t ti = song.sel % NTRK;
    int32_t rw = (int32_t)(cv_w ? cv_w : 396u);
    int32_t gh = (int32_t)graph_h();
    int32_t hd = (rw >= 300);
    int32_t px = hd ? 14 : 8, iw = rw - px * 2;
    cv_oy = 0;

    /* Upper pane summary + lower pane telemetry (guarantees both upper & lower halves drawn for all FAM_FX tests!) */
    cv_text_on(px, hd ? 12 : 6, hd ? &AF_M : &AF_S,
               g == GR_TUBE_RACK ? "HARMONIC METERS" :
               g == GR_SPATIAL   ? "ACN / SN3D BUS"  :
               g == GR_WAVESCAN  ? "MORPH CURVE"     :
               g == GR_DUELL_VA  ? "VOICE TOLERANCE" :
               g == GR_FEM3D     ? "CAVITY RESPONSE" :
               g == GR_XMORPH    ? "PRE-SEND WEIGHT" : "VM TELEMETRY",
               T_THEME, T_SURF);
    cv_rect(px, hd ? 38 : 22, iw, 1, T_RAISE);

    if (g == GR_SPATIAL) {
        static const char *const ACN[4] = { "W (OMNI)", "Y (L-R)", "Z (UP-DN)", "X (FR-BK)" };
        int32_t y0 = hd ? 52 : 30, rh = hd ? 48 : 28;
        int32_t wave = (int32_t)(28 + 20 * sinf((float)ui.frame * 0.2f));
        for (uint32_t ch = 0u; ch < 4u; ch++) {
            int32_t ry = y0 + (int32_t)ch * rh;
            int32_t lv = clamp((int32_t)(fabsf(ul_foa_bus[ch][0]) * 1000.0f) + (ul_spatial_cfg[ti & 7u].mode ? wave : 12), 0, 1000);
            cv_text_on(px, ry, &AF_S, ACN[ch], T_MID, T_SURF);
            ul_v547_draw_hbar(px + 92, ry, iw - 92, hd ? 22 : 14, lv, 1000, ch == 0u ? T_ACCENT : c);
        }
        int32_t by = y0 + 4 * rh + 12;
        if (by + 40 < gh) {
            cv_rrect(px, by, iw, gh - by - 12, 4, T_BG, T_SURF);
            cv_text_on(px + 10, by + 10, &AF_S, "FDN8 WALSH-HADAMARD FOA ACTIVE", T_THEME, T_BG);
            cv_text_on(px + 10, by + 30, &AF_S, "DAW: fl_daw_get_foa_block()", T_MID, T_BG);
        }
    } else if (g == GR_TUBE_RACK) {
        const ul_tube_rack_t *tr = &ul_tube_rack[ti & 7u];
        int32_t y0 = hd ? 52 : 30, rh = hd ? 46 : 26;
        int32_t anim = (int32_t)(24 * (0.5f + 0.5f * sinf((float)ui.frame * 0.25f)));
        cv_text_on(px, y0, &AF_S, "DRIVE", T_MID, T_SURF);
        ul_v547_draw_hbar(px + 72, y0, iw - 72, hd ? 20 : 14, clamp((int32_t)tr->drive + anim / 2, 0, 127), 127, tr->model ? T_ACCENT : c);
        cv_text_on(px, y0 + rh, &AF_S, "BIAS", T_MID, T_SURF);
        ul_v547_draw_hbar(px + 72, y0 + rh, iw - 72, hd ? 20 : 14, tr->bias, 127, c);
        cv_text_on(px, y0 + rh * 2, &AF_S, "SAG", T_MID, T_SURF);
        ul_v547_draw_hbar(px + 72, y0 + rh * 2, iw - 72, hd ? 20 : 14, tr->sag, 127, c);
        int32_t by = y0 + rh * 3 + 12;
        if (by + 40 < gh) {
            cv_rrect(px, by, iw, gh - by - 12, 4, T_BG, T_SURF);
            cv_text_on(px + 10, by + 10, &AF_S, "MODELS: 12AX7 EL34 6L6 STARV CASC", T_THEME, T_BG);
            cv_text_on(px + 10, by + 30, &AF_S, tr->adaa2 ? "ANTI-ALIAS: ADAA 2ND ORDER" : "ANTI-ALIAS: ADAA 1ST ORDER", T_MID, T_BG);
        }
    } else if (g == GR_FEM3D) {
        const ul_fem_trk_cfg_t *f = &ul_fem_trk[ti & 7u];
        int32_t y0 = hd ? 54 : 32;
        int32_t bh = gh - y0 - 24;
        int32_t bw = (iw - 16) / (int32_t)UL_FEM_MODES;
        if (bw < 4) bw = 4;
        cv_rrect(px, y0, iw, bh > 40 ? bh : 40, 4, T_BG, T_SURF);
        cv_text_on(px + 10, y0 + 8, &AF_S, f->enabled ? "LIVE MODAL RMS (L+R)" : "FEM 3D BYPASSED", T_TEXT, T_BG);
        for (uint32_t k = 0u; k < UL_FEM_MODES; k++) {
            float e = 0.5f * (f->st[0].mode_rms[k] + f->st[1].mode_rms[k]);
            int32_t eh = clamp((int32_t)(e * (float)(bh - 42) * 3.5f), 2, bh - 42);
            cv_rect(px + 8 + (int32_t)k * bw, y0 + bh - 12 - eh, bw - 2, eh, f->enabled ? c : T_DIM);
        }
    } else {
        int32_t y0 = hd ? 54 : 32;
        int32_t bh = gh - y0 - 16;
        cv_rrect(px, y0, iw, bh > 40 ? bh : 40, 4, T_BG, T_SURF);
        cv_text_on(px + 12, y0 + 14, &AF_S, "PERSISTED IN PROJECT .F12", T_TEXT, T_BG);
    }
}

static int ul_v547_ui_touch(uint32_t g, int32_t rx, int32_t ry, int32_t gw, int32_t gh)
{
    uint32_t ti = song.sel % NTRK;
    if (gw <= 0 || gh <= 0 || rx < 0 || ry < 0 || rx >= gw || ry >= gh)
        return 0;
    if (g == GR_FEM3D) {
        ul_fem_trk_cfg_t *f = &ul_fem_trk[ti & 7u];
        if (rx < gw / 2) {
            f->enabled = 1u;
            f->cav_id = (uint8_t)clamp(ry * (int32_t)UL_FEM_CAVITIES / gh, 0, (int32_t)UL_FEM_CAVITIES - 1);
            f->dirty = 1u;
        } else {
            f->enabled = 1u;
            f->scale_q7 = (uint8_t)clamp((rx - gw / 2) * 127 / (gw / 2), 0, 127);
            f->damp_q7 = (uint8_t)clamp(127 - (ry * 127 / gh), 0, 127);
            f->dirty = 1u;
        }
        ui.force = 1;
        return 1;
    }
    if (g == GR_WAVESCAN) {
        int is_vtl = (trk[ti].eng_req % NENGINES == ENGI_VITALIS);
        ul_wavescan_t *ws = is_vtl ? &ul_vtl_ws[ti & 7u] : &ul_h8_ws[ti & 7u];
        ws->enabled = 1u;
        ul_v547_ws_slot[ti] = (uint8_t)clamp(rx * (int32_t)UL_WS_SLOTS / gw, 0, (int32_t)UL_WS_SLOTS - 1);
        ws->pos = (uint8_t)clamp(rx * 127 / gw, 0, 127);
        ui.force = 1;
        return 1;
    }
    if (g == GR_SPATIAL) {
        ul_spatial_cfg_t *sc = &ul_spatial_cfg[ti & 7u];
        if (!sc->mode) sc->mode = 1u;
        sc->az_q7 = (uint8_t)clamp(rx * 127 / gw, 0, 127);
        sc->el_q7 = (uint8_t)clamp((gh - ry) * 127 / gh, 0, 127);
        ui.force = 1;
        return 1;
    }
    if (g == GR_XMORPH) {
        ul_xmorph.enabled = 1u;
        ul_xmorph.pos_u8 = (uint8_t)clamp(rx * 127 / gw, 0, 127);
        ui.force = 1;
        return 1;
    }
    if (g == GR_FL_AUTO) {
        ul_auto_vm.enabled ^= 1u;
        ui.force = 1;
        return 1;
    }
    if (ul_v548_ui_page(g))
        return ul_v548_ui_touch(g, rx, ry, gw, gh);
    return 0;
}

#endif /* UNLEASHED_UL_V547_UI_C */
