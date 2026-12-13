/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 bonszaimusic (Caravel), Felucca Unleashed Contributors
 * UI handlers for Caravel Lote 13 & Lote 14 pages/controls:
 *   - FX > AFTER (GR_AFTER):     ON | TIME (10..60 s) | AMT (%) | DAMP (%)
 *   - FX > INSERT 2 Knob 4:      FILT (bipolar DJ LP/HP per track, -64..+63)
 *   - LFO > LFO 2A (GR_LFO2A):   RATE | WAVE | PHS | FADE
 *   - LFO > LFO 2B (GR_LFO2B):   SYNC | TRIG | POL | --
 *   - SCL > EXT (GR_CEXT):       SRC (OFF/T1..T4) | EXT (7/7+9/7+9+13) | OCT (-2..+2) | MODE (AUTO/KEY)
 *   - SEQ > CAPTURE (GR_CAP):    LEN (1..32 BAR) | QUANT (OFF..1/1) | LOOP (REC/PLAY/PAUSE) | WIPE */
#ifndef UNLEASHED_CARAVEL_UI_H
#define UNLEASHED_CARAVEL_UI_H

static int afbu_card(uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    static const char *const L[4] = {"AFTER", "TIME", "AMT", "DAMP"};
    afb_ensure_defaults();
    *lb = L[c & 3u];
    *unit = "";
    switch (c & 3u) {
    case 0u:
        str_cpy(val, afb_cfg.on ? "ON" : "OFF", 7);
        *ratio = afb_cfg.on ? 1000 : 0;
        return 1;
    case 1u:
        fmt_int(val, afb_cfg.time);
        *unit = "s";
        *ratio = ((int32_t)(afb_cfg.time - 10) * 1000) / 50;
        return afb_cfg.on ? 1 : 0;
    case 2u:
        fmt_int(val, ((int32_t)afb_cfg.amt * 100 + 63) / 127);
        *unit = "%";
        *ratio = ((int32_t)afb_cfg.amt * 1000) / 127;
        return afb_cfg.on ? 1 : 0;
    default:
        fmt_int(val, ((int32_t)afb_cfg.damp * 100 + 63) / 127);
        *unit = "%";
        *ratio = ((int32_t)afb_cfg.damp * 1000) / 127;
        return afb_cfg.on ? 1 : 0;
    }
}

static void afbu_knob(uint32_t c, int32_t s)
{
    afb_ensure_defaults();
    if (!s)
        return;
    switch (c & 3u) {
    case 0u:
        afb_cfg.on = (uint8_t)(s > 0 ? 1u : 0u);
        break;
    case 1u:
        afb_cfg.time = (uint8_t)clamp((int32_t)afb_cfg.time + s, 10, 60);
        break;
    case 2u:
        afb_cfg.amt = (uint8_t)clamp((int32_t)afb_cfg.amt + s * 2, 0, 127);
        break;
    default:
        afb_cfg.damp = (uint8_t)clamp((int32_t)afb_cfg.damp + s * 2, 0, 127);
        break;
    }
    ui.force = 1;
}

static void crv_filt_card(const char **lb, char *val, const char **unit, int32_t *ratio)
{
    int32_t v = clamp((int32_t)crv_filt[song.sel % NTRK], -64, 63);
    *lb = "FILT";
    *ratio = ((v + 64) * 1000) / 127;
    if (v == 0) {
        str_cpy(val, "OFF", 7);
        *unit = "";
    } else if (v < 0) {
        fmt_int(val, (-v * 100 + 32) / 64);
        *unit = "LP";
    } else {
        fmt_int(val, (v * 100 + 31) / 63);
        *unit = "HP";
    }
}

static void crv_filt_knob(int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    if (!s)
        return;
    crv_filt[ti] = (int8_t)clamp((int32_t)crv_filt[ti] + s * 2, -64, 63);
    ui.force = 1;
}

/* ------------------------------------------- LFO > LFO 2A / LFO 2B --- */
static int lfo2u_card(int p2, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    const lfo2_cfg_t *cfg;
    lfo2_ensure_defaults();
    cfg = &lfo2_cfg[ti];
    *unit = "";
    if (!p2) {
        static const char *const L[4] = {"RATE", "WAVE", "PHS", "FADE"};
        *lb = L[c & 3u];
        switch (c & 3u) {
        case 0u:
            param_format(&TP[P_LRATE], cfg->p[L2_RATE], val, unit);
            *ratio = ((int32_t)cfg->p[L2_RATE] * 1000) / 127;
            return cfg->p[L2_SYNC] ? 0 : 1;
        case 1u:
            str_cpy(val, N_LWAVE[cfg->p[L2_WAVE] % NELEM(N_LWAVE)], 7);
            *ratio = ((int32_t)cfg->p[L2_WAVE] * 1000) / (int32_t)(NELEM(N_LWAVE) - 1u);
            return 1;
        case 2u:
            fmt_int(val, cfg->p[L2_PHASE]);
            *ratio = ((int32_t)cfg->p[L2_PHASE] * 1000) / 127;
            return 1;
        default:
            param_format(&TP[P_LFADE], cfg->p[L2_FADE], val, unit);
            *ratio = ((int32_t)cfg->p[L2_FADE] * 1000) / 127;
            return 1;
        }
    } else {
        static const char *const L[4] = {"SYNC", "TRIG", "POL", ""};
        *lb = L[c & 3u];
        switch (c & 3u) {
        case 0u:
            str_cpy(val, N_LSYNC[cfg->p[L2_SYNC] % NELEM(N_LSYNC)], 7);
            *ratio = ((int32_t)cfg->p[L2_SYNC] * 1000) / (int32_t)(NELEM(N_LSYNC) - 1u);
            return 1;
        case 1u:
            str_cpy(val, N_LTRIG[cfg->p[L2_TRIG] & 1u], 7);
            *ratio = cfg->p[L2_TRIG] ? 1000 : 0;
            return 1;
        case 2u:
            str_cpy(val, N_LPOL[cfg->p[L2_POL] & 1u], 7);
            *ratio = cfg->p[L2_POL] ? 1000 : 0;
            return 1;
        default:
            val[0] = 0;
            *ratio = -1;
            return 0;
        }
    }
}

static void lfo2u_knob(int p2, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    lfo2_cfg_t *cfg;
    lfo2_ensure_defaults();
    if (!s)
        return;
    cfg = &lfo2_cfg[ti];
    if (!p2) {
        switch (c & 3u) {
        case 0u:
            cfg->p[L2_RATE] = (uint8_t)clamp((int32_t)cfg->p[L2_RATE] + s * 2, 0, 127);
            break;
        case 1u:
            cfg->p[L2_WAVE] = (uint8_t)clamp((int32_t)cfg->p[L2_WAVE] + s, 0, (int32_t)NELEM(N_LWAVE) - 1);
            break;
        case 2u:
            cfg->p[L2_PHASE] = (uint8_t)clamp((int32_t)cfg->p[L2_PHASE] + s * 2, 0, 127);
            break;
        default:
            cfg->p[L2_FADE] = (uint8_t)clamp((int32_t)cfg->p[L2_FADE] + s * 2, 0, 127);
            break;
        }
    } else {
        switch (c & 3u) {
        case 0u:
            cfg->p[L2_SYNC] = (uint8_t)clamp((int32_t)cfg->p[L2_SYNC] + s, 0, (int32_t)NELEM(N_LSYNC) - 1);
            break;
        case 1u:
            cfg->p[L2_TRIG] = (uint8_t)(s > 0 ? 1u : 0u);
            break;
        case 2u:
            cfg->p[L2_POL] = (uint8_t)(s > 0 ? 1u : 0u);
            break;
        default:
            return;
        }
    }
    ui.force = 1;
}

/* --------------------------------------------------- SCL > EXT --- */
static int cextu_card(uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    static const char *const L[4] = {"SRC", "EXT", "OCT", "MODE"};
    uint32_t ti = song.sel % NTRK;
    const cext_cfg_t *cfg = &cext_cfg[ti];
    *lb = L[c & 3u];
    *unit = "";
    switch (c & 3u) {
    case 0u:
        str_cpy(val, N_CSRC[cfg->src % (NTRK + 1u)], 7);
        *ratio = ((int32_t)cfg->src * 1000) / (int32_t)NTRK;
        return 1;
    case 1u:
        str_cpy(val, N_CEXT[cfg->ext % 3u], 7);
        *ratio = ((int32_t)cfg->ext * 1000) / 2;
        return cfg->src ? 1 : 0;
    case 2u:
        if (cfg->oct > 0) {
            val[0] = '+';
            fmt_int(val + 1, cfg->oct);
        } else {
            fmt_int(val, cfg->oct);
        }
        *ratio = ((int32_t)(cfg->oct + 2) * 1000) / 4;
        return cfg->src ? 1 : 0;
    default:
        str_cpy(val, N_CMODE[cfg->mode & 1u], 7);
        *ratio = cfg->mode ? 1000 : 0;
        return cfg->src ? 1 : 0;
    }
}

static void cextu_knob(uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    cext_cfg_t *cfg = &cext_cfg[ti];
    if (!s)
        return;
    switch (c & 3u) {
    case 0u:
        cfg->src = (uint8_t)clamp((int32_t)cfg->src + s, 0, (int32_t)NTRK);
        break;
    case 1u:
        cfg->ext = (uint8_t)clamp((int32_t)cfg->ext + s, 0, 2);
        break;
    case 2u:
        cfg->oct = (int8_t)clamp((int32_t)cfg->oct + s, -2, 2);
        break;
    default:
        cfg->mode = (uint8_t)(s > 0 ? 1u : 0u);
        break;
    }
    ui.force = 1;
}

/* ----------------------------------------------- SEQ > CAPTURE --- */
static int capu_card(uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    static const char *const L[4] = {"LEN", "QUANT", "LOOP", "WIPE"};
    uint32_t ti = song.sel % NTRK;
    cap_ensure_defaults();
    *lb = L[c & 3u];
    *unit = "";
    switch (c & 3u) {
    case 0u:
        fmt_int(val, CAP_BARS[cap.len_idx[ti] % 6u]);
        *unit = "BAR";
        *ratio = ((int32_t)cap.len_idx[ti] * 1000) / 5;
        return 1;
    case 1u:
        str_cpy(val, N_CAP_Q[cap.quant[ti] % 6u], 7);
        *ratio = ((int32_t)cap.quant[ti] * 1000) / 5;
        return 1;
    case 2u:
        str_cpy(val, N_CAP_ST[cap.state[ti] % 3u], 7);
        *ratio = cap.state[ti] == 1u ? 1000 : cap.state[ti] == 2u ? 500 : 0;
        return 1;
    default:
        str_cpy(val, cap.state[ti] ? "GO" : "--", 7);
        *ratio = -1;
        return cap.state[ti] ? 1 : 0;
    }
}

static void capu_knob(uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    cap_ensure_defaults();
    if (!s)
        return;
    switch (c & 3u) {
    case 0u:
        cap.len_idx[ti] = (uint8_t)clamp((int32_t)cap.len_idx[ti] + s, 0, 5);
        break;
    case 1u:
        cap_set_quant(ti, (uint32_t)clamp((int32_t)cap.quant[ti] + s, 0, 5));
        break;
    case 2u:
        if (s > 0) {
            if (!cap_rec(ti))
                ui_message("NO EVENTS");
        } else {
            cap_toggle(ti);
        }
        break;
    default:
        if (s > 0 && cap.state[ti]) {
            cap_wipe(ti);
            ui_message("WIPED");
        }
        break;
    }
    ui.force = 1;
}

/* ----------------------------------------- FX > INSERT 2/2M & INSERT 3/3M --- */
static int insxu_card(int slot3, int p2, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    const ul_ins2_cfg_t *cfg = slot3 ? &ul_ins3[ti] : &ul_ext.ins2[ti];
    int32_t ty = clamp((int32_t)cfg->type, 0, IT_N - 1);
    *unit = "";
    *ratio = -1;
    val[0] = 0;
    if (p2) {
        if (c == 0u) {
            *lb = "MIX";
            param_format(&TP[P_IMIX], cfg->mix, val, unit);
            *ratio = (int32_t)cfg->mix * 1000 / 127;
            return ty ? 1 : 0;
        }
        *lb = "";
        return 0;
    }
    if (c == 0u) {
        *lb = slot3 ? "INSRT 3" : "INSRT";
        param_format(&TP[P_ITYPE], ty, val, unit);
        *ratio = ty * 1000 / (IT_N - 1);
        return 1;
    }
    {
        const param_desc_t *d = ins_desc(ty, c - 1u);
        int32_t v = c == 1u ? cfg->a : c == 2u ? cfg->b : cfg->c;
        *lb = d->label;
        param_format(d, v, val, unit);
        *ratio = RATIO(d, enum_rank(d, v));
        return ty ? 1 : 0;
    }
}

static void insxu_knob(int slot3, int p2, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    ul_ins2_cfg_t *cfg = slot3 ? &ul_ins3[ti] : &ul_ext.ins2[ti];
    int32_t ty = clamp((int32_t)cfg->type, 0, IT_N - 1);
    if (!s)
        return;
    if (p2) {
        if (c == 0u)
            cfg->mix = (uint8_t)param_turn(&TP[P_IMIX], cfg->mix, accel(EN_K1, s, 127));
        ui.force = 1;
        return;
    }
    if (c == 0u) {
        cfg->type = (uint8_t)param_turn(&TP[P_ITYPE], ty, accel(EN_K1, s, 0));
    } else {
        const param_desc_t *d = ins_desc(ty, c - 1u);
        uint8_t *vp = c == 1u ? &cfg->a : c == 2u ? &cfg->b : &cfg->c;
        *vp = (uint8_t)param_turn(d, *vp, accel(EN_K1 + c, s, d->fmt == F_ENUM ? 0 : 127));
    }
    ui.force = 1;
}

#endif /* UNLEASHED_CARAVEL_UI_H */
