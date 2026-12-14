/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * 480x360 Dedicated UI & Touch Controller for Mutable Instruments PLAITS+ (#35) & BRAIDS+ (#38):
 *   - GR_PLAITS_PRO: 24-model Plaits matrix, authentic LPG vactrol curve, FM/Timbre/Morph env depths,
 *     Octave, Trigger Mode (GATE/TRIG/LEGATO), Stereo AUX Width, and Model Reference Card.
 *   - GR_BRAIDS_PRO: 48-shape Braids matrix, shape/decimation/drift visualizer, Strike/Meta mode,
 *     Post-SVF Mode (LP/BP/HP), Timbre/Color env depths, Sub Octave, and Shape Reference Card. */
#ifndef UNLEASHED_MI_UI_PRO_C
#define UNLEASHED_MI_UI_PRO_C

#define MI_PRO_TOUCH_DOWN 0
#define MI_PRO_TOUCH_MOVE 1
#define MI_PRO_TOUCH_UP   2

static const char *const N_MI_PL_TRIG[MI_PL_TRIG_N] = {"GATE", "TRIG", "LEGAT"};
static const char *const N_MI_BR_STRK[MI_BR_STRK_N] = {"NOTE", "STRK+", "META"};
static const char *const N_MI_BR_FLT[MI_BR_FLT_N]   = {"LP", "BP", "HP"};

/* Compact 3-char tags for the 6x4 (35x20 px) Plaits 24-model selector grid */
static const char *const N_MIP_SHORT[24] = {
    "FLD", "SWM", "WAV", "HRM", "CHD", "VA",
    "VCF", "PHD", "FM",  "6OA", "6OB", "6OC",
    "GRN", "TER", "STM", "CHP", "STR", "MDL",
    "NOI", "SPC", "PRT", "KCK", "SNR", "HAT"
};

/* Model parameter routing descriptions for the right-hand 240x240 Engine Reference Card */
typedef struct {
    const char *bank;
    const char *harm;
    const char *timb;
    const char *mrph;
} mi_pl_ref_t;

static const mi_pl_ref_t MI_PL_REF[24] = {
    {"GREEN/FP", "WAVEFORM", "FOLD AMT", "ASYMMETRY"}, /* 0 FOLD */
    {"GREEN/FP", "PITCH SP", "DENSITY",  "DETUNE"},    /* 1 SWARM */
    {"GREEN/FP", "BANK X",   "ROW Y",    "INTERP"},    /* 2 WAVE */
    {"GREEN/FP", "BUMPS",    "PEAK",     "SHAPE"},     /* 3 HARM */
    {"GREEN/FP", "CHORD",    "INVERT",   "WAVEFORM"},  /* 4 CHORD */
    {"GREEN/VA", "DETUNE",   "PWM/SQU",  "SAW/TRI"},   /* 5 VA */
    {"GREEN/VA", "RESO",     "CUTOFF",   "MODE"},      /* 6 VCF */
    {"GREEN/FM", "DISTORT",  "MODULAT",  "HARMONIC"},  /* 7 PHDIS */
    {"GREEN/FM", "RATIO",    "MOD IDX",  "FEEDBACK"},  /* 8 FM */
    {"DX7 6OP",  "PATCH",    "ENV/MOD",  "VEL/TIMB"},  /* 9 6OP A */
    {"DX7 6OP",  "PATCH",    "ENV/MOD",  "VEL/TIMB"},  /* 10 6OP B */
    {"DX7 6OP",  "PATCH",    "ENV/MOD",  "VEL/TIMB"},  /* 11 6OP C */
    {"GREEN/WT", "FORMNT R", "FORMNT F", "WIDTH"},     /* 12 GRAIN */
    {"GREEN/WT", "TERRAIN",  "PATH X",   "PATH Y"},    /* 13 TERRN */
    {"GREEN/WT", "CHORD",    "FILTER",   "ENSEMBLE"},  /* 14 STRMC */
    {"GREEN/WT", "ARPEGGIO", "WAVE",     "DUTY/WAV"},  /* 15 CHIP */
    {"RED/PHYS", "INHARM",   "BRIGHT",   "DAMPING"},   /* 16 STRNG */
    {"RED/PHYS", "INHARM",   "BRIGHT",   "DAMPING"},   /* 17 MODAL */
    {"RED/NOIS", "LP / HP",  "CLOCK",    "RESONANC"},  /* 18 NOISE */
    {"RED/VOX",  "FORMANT",  "SPECIES",  "PHONEME"},   /* 19 SPECH */
    {"RED/PHYS", "FREQ RND", "DENSITY",  "FILTER Q"},  /* 20 PARTC */
    {"RED/DRUM", "ATTACK",   "BRIGHT",   "DECAY"},     /* 21 KICK */
    {"RED/DRUM", "SNAPPY",   "TONE",     "DECAY"},     /* 22 SNARE */
    {"RED/DRUM", "METALLIC", "BRIGHT",   "DECAY"},     /* 23 HIHAT */
};

typedef struct {
    const char *cat;
    const char *timb;
    const char *colr;
} mi_br_ref_t;

static const mi_br_ref_t MI_BR_REF[48] = {
    {"ANALOG", "PULSE",    "SHIFT"},    /* 0 CSAW */
    {"ANALOG", "WAVE",     "LPF/FUZ"},  /* 1 MRPH */
    {"ANALOG", "DETUNE",   "WAVE"},     /* 2 SW2S */
    {"ANALOG", "FOLD",     "DRIVE"},    /* 3 SNTR */
    {"ANALOG", "HARM",     "BUMP"},     /* 4 BUZZ */
    {"SUB",    "SUB LVL",  "PWM"},      /* 5 SQSB */
    {"SUB",    "SUB LVL",  "DETUNE"},   /* 6 SWSB */
    {"SYNC",   "SYNC FRQ", "PWM"},      /* 7 SQSY */
    {"SYNC",   "SYNC FRQ", "DETUNE"},   /* 8 SWSY */
    {"TRIPLE", "PITCH 2",  "PITCH 3"},  /* 9 3SAW */
    {"TRIPLE", "PITCH 2",  "PITCH 3"},  /* 10 3SQR */
    {"TRIPLE", "PITCH 2",  "PITCH 3"},  /* 11 3TRI */
    {"TRIPLE", "PITCH 2",  "PITCH 3"},  /* 12 3SIN */
    {"TRIPLE", "RING 2",   "RING 3"},   /* 13 3RNG */
    {"SWARM",  "SPREAD",   "DENSITY"},  /* 14 SWRM */
    {"COMB",   "COMB FRQ", "FEEDBCK"},  /* 15 COMB */
    {"LO-FI",  "CLOCK",    "CRUSH"},    /* 16 TOY */
    {"Z-FLT",  "CUTOFF",   "RESON"},    /* 17 ZLPF */
    {"Z-FLT",  "CUTOFF",   "RESON"},    /* 18 ZPKF */
    {"Z-FLT",  "CUTOFF",   "RESON"},    /* 19 ZBPF */
    {"Z-FLT",  "CUTOFF",   "RESON"},    /* 20 ZHPF */
    {"VOCAL",  "FORMNT 1", "FORMNT 2"}, /* 21 VOSM */
    {"VOCAL",  "VOWEL",    "TONE"},     /* 22 VOWL */
    {"VOCAL",  "VOWEL",    "BRIGHT"},   /* 23 VFOF */
    {"ADDTV",  "BUMPS",    "SLOPE"},    /* 24 HARM */
    {"FM",     "MOD IDX",  "RATIO"},    /* 25 FM */
    {"FM",     "MOD IDX",  "FEEDBCK"},  /* 26 FBFM */
    {"FM",     "MOD IDX",  "CHAOS"},    /* 27 WTFM */
    {"PHYS",   "DAMPING",  "BRIGHT"},   /* 28 PLUK */
    {"PHYS",   "PRESSURE", "BOW POS"},  /* 29 BOWD */
    {"PHYS",   "BREATH",   "EMBOUCH"},  /* 30 BLOW */
    {"PHYS",   "BREATH",   "JET DLY"},  /* 31 FLUT */
    {"PHYS",   "STRIKE",   "DECAY"},    /* 32 BELL */
    {"PHYS",   "STRIKE",   "DECAY"},    /* 33 DRUM */
    {"DRUM",   "TONE",     "DECAY"},    /* 34 KICK */
    {"DRUM",   "METALLIC", "DECAY"},    /* 35 CYMB */
    {"DRUM",   "SNAPPY",   "DECAY"},    /* 36 SNAR */
    {"WAVE",   "SCAN",     "BANK"},     /* 37 WTBL */
    {"WAVE",   "MAP X",    "MAP Y"},    /* 38 WMAP */
    {"WAVE",   "STEP",     "INTERP"},   /* 39 WLIN */
    {"WAVE",   "CHORD",    "SCAN"},     /* 40 WTx4 */
    {"NOISE",  "CUTOFF",   "RESON"},    /* 41 NOIS */
    {"NOISE",  "PEAK 1",   "PEAK 2"},   /* 42 TWNQ */
    {"NOISE",  "CLOCK",    "BAND"},     /* 43 CLKN */
    {"GRAIN",  "DENSITY",  "WINDOW"},   /* 44 CLOU */
    {"GRAIN",  "DENSITY",  "RESON"},    /* 45 PRTC */
    {"MODEM",  "CARRIER",  "BAUD"},     /* 46 QPSK */
    {"SECRET", "PARAM 1",  "PARAM 2"},  /* 47 ? */
};

static int mi_pro_ui_page(uint32_t g)
{
    return g == GR_PLAITS_PRO || g == GR_BRAIDS_PRO;
}

static int mi_pro_ui_visible(uint32_t g, uint32_t eng)
{
    uint32_t e = eng % NENGINES;
    if (g == GR_PLAITS_PRO) return e == ENGI_PRISM;
    if (g == GR_BRAIDS_PRO) return e == ENGI_MACRO;
    return 0;
}

static uint32_t mi_pro_ui_sig(uint32_t ti)
{
    uint32_t t = ti % NTRK;
    const mi_pro_cfg_t *c = &mi_pro_cfg[t];
    uint32_t h = 2166136261u;
    const uint8_t *raw = (const uint8_t *)c;
    uint32_t i;
    mi_pro_ensure_defaults();
    for (i = 0; i < (uint32_t)sizeof(*c); i++)
        h = (h ^ raw[i]) * 16777619u;
    h ^= ((uint32_t)mi_pro_sub_pg[t] << 24) ^ ((uint32_t)(uint16_t)trk[t].p[P_E0] << 8) ^
         ((uint32_t)(uint16_t)trk[t].p[P_E6] << 16) ^ (uint32_t)trk[t].eng_req;
    return h;
}

static void mi_pro_fmt_signed(char *val, int32_t v)
{
    if (v > 0) {
        char t[8];
        fmt_int(t, v);
        val[0] = '+';
        str_cpy(val + 1, t, 6);
    } else {
        fmt_int(val, v);
    }
}

static int mi_pro_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    const mi_pro_cfg_t *cfg = &mi_pro_cfg[ti];
    uint32_t sub = mi_pro_sub_pg[ti] & 1u;
    mi_pro_ensure_defaults();
    *lb = "";
    *unit = "";
    *ratio = -1;
    val[0] = 0;
    fmt_named = 0;
    c &= 3u;

    if (g == GR_PLAITS_PRO) {
        if (!sub) {
            if (c == 0u) {
                *lb = "LPGDEC";
                if (!cfg->pl_lpg_dec) {
                    str_cpy(val, "OFF", 7);
                    fmt_named = 1;
                    *ratio = 0;
                    return 0;
                }
                fmt_int(val, ((int32_t)cfg->pl_lpg_dec * 100 + 63) / 127);
                *unit = "%";
                *ratio = (int32_t)cfg->pl_lpg_dec * 1000 / 127;
                return 1;
            }
            if (c == 1u) {
                int32_t pct = cfg->pl_fm_amt >= 0 ? (cfg->pl_fm_amt * 100 / 63) : (cfg->pl_fm_amt * 100 / 64);
                *lb = "FM AMT";
                mi_pro_fmt_signed(val, pct);
                *unit = "%";
                *ratio = ((int32_t)cfg->pl_fm_amt + 64) * 1000 / 127;
                return cfg->pl_fm_amt != 0;
            }
            if (c == 2u) {
                int32_t pct = cfg->pl_timb_env >= 0 ? (cfg->pl_timb_env * 100 / 63) : (cfg->pl_timb_env * 100 / 64);
                *lb = "TIMB.E";
                mi_pro_fmt_signed(val, pct);
                *unit = "%";
                *ratio = ((int32_t)cfg->pl_timb_env + 64) * 1000 / 127;
                return cfg->pl_timb_env != 0;
            }
            {
                int32_t pct = cfg->pl_mrph_env >= 0 ? (cfg->pl_mrph_env * 100 / 63) : (cfg->pl_mrph_env * 100 / 64);
                *lb = "MRPH.E";
                mi_pro_fmt_signed(val, pct);
                *unit = "%";
                *ratio = ((int32_t)cfg->pl_mrph_env + 64) * 1000 / 127;
                return cfg->pl_mrph_env != 0;
            }
        } else {
            if (c == 0u) {
                *lb = "OCTAVE";
                mi_pro_fmt_signed(val, cfg->pl_oct);
                *unit = "oct";
                *ratio = ((int32_t)cfg->pl_oct + 2) * 250;
                return cfg->pl_oct != 0;
            }
            if (c == 1u) {
                *lb = "TRIG";
                str_cpy(val, N_MI_PL_TRIG[cfg->pl_trig_mode % MI_PL_TRIG_N], 7);
                fmt_named = 1;
                *ratio = -1;
                return 1;
            }
            if (c == 2u) {
                *lb = "AUX W";
                if (!cfg->pl_aux_width) {
                    str_cpy(val, "OFF", 7);
                    fmt_named = 1;
                    *ratio = 0;
                    return 0;
                }
                fmt_int(val, ((int32_t)cfg->pl_aux_width * 100 + 63) / 127);
                *unit = "%";
                *ratio = (int32_t)cfg->pl_aux_width * 1000 / 127;
                return 1;
            }
            {
                uint32_t md = mip_model(TSEL);
                *lb = "MODEL";
                str_cpy(val, N_MIP_MODEL[md], 7);
                fmt_named = 1;
                *ratio = (int32_t)md * 1000 / (MIP_COUNT - 1u);
                return 1;
            }
        }
    }

    if (g == GR_BRAIDS_PRO) {
        if (!sub) {
            if (c == 0u) {
                *lb = "DRIFT";
                if (!cfg->br_drift) {
                    str_cpy(val, "OFF", 7);
                    fmt_named = 1;
                    *ratio = 0;
                    return 0;
                }
                fmt_int(val, ((int32_t)cfg->br_drift * 100 + 63) / 127);
                *unit = "%";
                *ratio = (int32_t)cfg->br_drift * 1000 / 127;
                return 1;
            }
            if (c == 1u) {
                *lb = "SRATE";
                if (!cfg->br_srate) {
                    str_cpy(val, "OFF", 7);
                    fmt_named = 1;
                    *ratio = 0;
                    return 0;
                }
                fmt_int(val, ((int32_t)cfg->br_srate * 100 + 63) / 127);
                *unit = "%";
                *ratio = (int32_t)cfg->br_srate * 1000 / 127;
                return 1;
            }
            if (c == 2u) {
                *lb = "STRIKE";
                str_cpy(val, N_MI_BR_STRK[cfg->br_strike % MI_BR_STRK_N], 7);
                fmt_named = 1;
                *ratio = -1;
                return 1;
            }
            *lb = "FLT MD";
            str_cpy(val, N_MI_BR_FLT[cfg->br_flt_mode % MI_BR_FLT_N], 7);
            fmt_named = 1;
            *ratio = -1;
            return 1;
        } else {
            if (c == 0u) {
                int32_t pct = cfg->br_timb_env >= 0 ? (cfg->br_timb_env * 100 / 63) : (cfg->br_timb_env * 100 / 64);
                *lb = "TIMB.E";
                mi_pro_fmt_signed(val, pct);
                *unit = "%";
                *ratio = ((int32_t)cfg->br_timb_env + 64) * 1000 / 127;
                return cfg->br_timb_env != 0;
            }
            if (c == 1u) {
                int32_t pct = cfg->br_colr_env >= 0 ? (cfg->br_colr_env * 100 / 63) : (cfg->br_colr_env * 100 / 64);
                *lb = "COLR.E";
                mi_pro_fmt_signed(val, pct);
                *unit = "%";
                *ratio = ((int32_t)cfg->br_colr_env + 64) * 1000 / 127;
                return cfg->br_colr_env != 0;
            }
            if (c == 2u) {
                *lb = "SUBOCT";
                str_cpy(val, cfg->br_sub_oct ? "-2OCT" : "-1OCT", 7);
                fmt_named = 1;
                *ratio = cfg->br_sub_oct ? 1000 : 0;
                return 1;
            }
            {
                int32_t sh = clamp(TSEL->p[P_E0], 0, (int32_t)MI_BRX_NSHAPES - 1);
                *lb = "SHAPE";
                str_cpy(val, N_MIB_SHAPE[sh], 7);
                fmt_named = 1;
                *ratio = sh * 1000 / ((int32_t)MI_BRX_NSHAPES - 1);
                return 1;
            }
        }
    }
    return 0;
}

static void mi_pro_ui_sub_knob(uint32_t g, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    mi_pro_cfg_t *cfg = &mi_pro_cfg[ti];
    int32_t dir = s > 0 ? 1 : -1;
    mi_pro_ensure_defaults();
    if (!s)
        return;
    c &= 3u;
    if (g == GR_PLAITS_PRO) {
        if (c == 0u) {
            cfg->pl_oct = (int8_t)clamp((int32_t)cfg->pl_oct + dir, -2, 2);
        } else if (c == 1u) {
            cfg->pl_trig_mode = (uint8_t)((cfg->pl_trig_mode + MI_PL_TRIG_N + dir) % MI_PL_TRIG_N);
        } else if (c == 2u) {
            cfg->pl_aux_width = (uint8_t)clamp((int32_t)cfg->pl_aux_width + accel(EN_K1 + 2u, s, 127), 0, 127);
        } else {
            TSEL->p[P_E0] = (int16_t)clamp((int32_t)TSEL->p[P_E0] + dir, 0, (int32_t)MIP_COUNT - 1);
        }
    } else if (g == GR_BRAIDS_PRO) {
        if (c == 0u) {
            cfg->br_timb_env = (int8_t)clamp((int32_t)cfg->br_timb_env + accel(EN_K1, s, 127), -64, 63);
        } else if (c == 1u) {
            cfg->br_colr_env = (int8_t)clamp((int32_t)cfg->br_colr_env + accel(EN_K1 + 1u, s, 127), -64, 63);
        } else if (c == 2u) {
            cfg->br_sub_oct = (uint8_t)(s > 0 ? 1u : 0u);
        } else {
            TSEL->p[P_E0] = (int16_t)clamp((int32_t)TSEL->p[P_E0] + dir, 0, (int32_t)MI_BRX_NSHAPES - 1);
        }
    }
    ui.force = 1;
}

static void mi_pro_ui_knob(uint32_t g, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    mi_pro_cfg_t *cfg = &mi_pro_cfg[ti];
    int32_t dir = s > 0 ? 1 : -1;
    mi_pro_ensure_defaults();
    if (!s)
        return;
    c &= 3u;
    if (mi_pro_sub_pg[ti] & 1u) {
        mi_pro_ui_sub_knob(g, c, s);
        return;
    }
    if (g == GR_PLAITS_PRO) {
        if (c == 0u)
            cfg->pl_lpg_dec = (uint8_t)clamp((int32_t)cfg->pl_lpg_dec + accel(EN_K1, s, 127), 0, 127);
        else if (c == 1u)
            cfg->pl_fm_amt = (int8_t)clamp((int32_t)cfg->pl_fm_amt + accel(EN_K1 + 1u, s, 127), -64, 63);
        else if (c == 2u)
            cfg->pl_timb_env = (int8_t)clamp((int32_t)cfg->pl_timb_env + accel(EN_K1 + 2u, s, 127), -64, 63);
        else
            cfg->pl_mrph_env = (int8_t)clamp((int32_t)cfg->pl_mrph_env + accel(EN_K1 + 3u, s, 127), -64, 63);
    } else if (g == GR_BRAIDS_PRO) {
        if (c == 0u)
            cfg->br_drift = (uint8_t)clamp((int32_t)cfg->br_drift + accel(EN_K1, s, 127), 0, 127);
        else if (c == 1u)
            cfg->br_srate = (uint8_t)clamp((int32_t)cfg->br_srate + accel(EN_K1 + 1u, s, 127), 0, 127);
        else if (c == 2u)
            cfg->br_strike = (uint8_t)((cfg->br_strike + MI_BR_STRK_N + dir) % MI_BR_STRK_N);
        else
            cfg->br_flt_mode = (uint8_t)((cfg->br_flt_mode + MI_BR_FLT_N + dir) % MI_BR_FLT_N);
    }
    ui.force = 1;
}

static int32_t mi_pro_pane_w(void)
{
#ifdef UL_VIEW_H
    return (cv_w > 0u) ? (int32_t)cv_w : (ul_is_hd() ? (int32_t)ul_half_w() : 240);
#else
    return 240;
#endif
}

static void mi_pro_ui_graph(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    const track_t *t = &trk[ti];
    const mi_pro_cfg_t *cfg = &mi_pro_cfg[ti];
    int32_t W = mi_pro_pane_w();
    int32_t h = (int32_t)(cv_h ? cv_h : graph_h());
    int32_t hd = (W >= 340);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10;
    int32_t inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t wide = (h >= 180);
    char b[32];
    (void)c;
    mi_pro_ensure_defaults();
    cv_oy = 0;

    if (g == GR_PLAITS_PRO) {
        uint32_t md = mip_model(t);
        int32_t mat_y0 = hdr_div + 5;
        int32_t step_x = hd ? ((inner_w + 4) / 6) : 37;
        int32_t cell_w = step_x - (hd ? 4 : 2);
        int32_t step_y = hd ? 34 : (wide ? 23 : 21);
        int32_t ch_cell = step_y - (hd ? 5 : 3);
        int32_t ty_off = (ch_cell - (hd_f ? 16 : 10)) / 2;
#ifdef UL_VIEW_H
        cv_text_on(pad, hd ? 6 : 4, hd ? &AF_M : &AF_S, "PLAITS+  24 MODELS", T_TRK(ti), T_SURF);
#else
        cv_text_on(pad, 4, &AF_S, "PLAITS+  24 MODELS", T_TRK(ti), T_SURF);
#endif
        str_cpy(b, "#", sizeof b);
        fmt_int(b + 1, (int32_t)md);
        str_cpy(b + str_len(b), " ", sizeof b - str_len(b));
        str_cpy(b + str_len(b), N_MIP_MODEL[md], sizeof b - str_len(b));
#ifdef UL_VIEW_H
        cv_text_r(W - pad, hd ? 6 : 4, hd ? &AF_M : &AF_S, b, T_ACCENT, T_SURF);
#else
        cv_text_r(W - pad, 4, &AF_S, b, T_ACCENT, T_SURF);
#endif
        if (hd) cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

        /* 6x4 Model Matrix (24 models) */
        for (i = 0; i < 24u; i++) {
            int32_t col = (int32_t)(i % 6u), row = (int32_t)(i / 6u);
            int32_t cx = pad + col * step_x, cy = mat_y0 + row * step_y;
            int sel = (i == md);
            uint16_t fill = sel ? T_ACCENT : T_BG;
            uint16_t fg = sel ? T_INK : (i >= 16u ? T_THEME : T_TEXT);
            cv_rrect(cx, cy, cell_w, ch_cell, 3, fill, T_SURF);
            cv_text_in(cx + 2, cy + ty_off, cell_w - 4, &AF_S, N_MIP_SHORT[i], fg, fill);
        }

        if (wide) {
            int32_t div_y = mat_y0 + 4 * step_y + 4;
            int32_t gx0 = pad;
            int32_t gy0 = div_y + (hd_f ? 26 : 18);
            int32_t gw = inner_w;
            int32_t foot_h = hd_f ? 26 : 20;
            int32_t gh_b = h - gy0 - foot_h;
            int32_t px, py_prev;
            uint8_t dec_v = cfg->pl_lpg_dec ? cfg->pl_lpg_dec : (uint8_t)clamp(t->p[P_E6], 0, 127);
            if (gh_b < 40) gh_b = 40;
            py_prev = gy0 + (hd_f ? 24 : 12);
            cv_rect(pad, div_y, inner_w, 1, T_RAISE);
            cv_text_on(pad, div_y + 4, &AF_S, cfg->pl_lpg_dec ? "VACTROL LPG DECAY" : "STATIC LPG (TURN K1)",
                       cfg->pl_lpg_dec ? T_THEME : T_MID, T_SURF);
            cv_rrect(gx0, gy0, gw, gh_b, 4, T_BG, T_SURF);
            /* Plot authentic Plaits exponential vactrol LPG decay curve */
            for (px = 0; px < gw - 16; px += 4) {
                int32_t x1 = gx0 + 8 + px;
                int32_t span = (gw > 32) ? (gw - 16) : 1;
                int32_t px_norm = (px * 204) / span;
                int32_t rate = 18 + (127 - (int32_t)dec_v) * 2;
                int32_t env = dec_v ? clamp(1000 - (px_norm * rate) / 10, 0, 1000) : (px < 4 ? 1000 : 880);
                int32_t env2 = (env * env) / 1000;
                int32_t top_pad = hd_f ? 28 : 20;
                int32_t py = gy0 + gh_b - 6 - (env2 * (gh_b - top_pad - 6)) / 1000;
                if (px > 0)
                    cv_line_t(x1 - 4, py_prev, x1, py, cfg->pl_lpg_dec ? T_ACCENT : T_MID, hd ? 2 : 1);
                py_prev = py;
            }
            /* FM / TIMB.E / MRPH.E mini indicators inside top of graph box */
            cv_text_on(gx0 + 6, gy0 + 4, &AF_S, cfg->pl_fm_amt ? "FM+" : "FM", cfg->pl_fm_amt ? T_ACCENT : T_MID, T_BG);
            cv_text_on(gx0 + (hd ? 64 : 46), gy0 + 4, &AF_S, cfg->pl_timb_env ? "T.E+" : "T.E", cfg->pl_timb_env ? T_THEME : T_MID, T_BG);
            cv_text_on(gx0 + (hd ? 128 : 88), gy0 + 4, &AF_S, cfg->pl_mrph_env ? "M.E+" : "M.E", cfg->pl_mrph_env ? T_THEME : T_MID, T_BG);
            cv_text_on(pad, h - (hd_f ? 22 : 18), &AF_S, "TAP MATRIX: MODEL  |  DRAG: LPG", T_DIM, T_SURF);
        }
        return;
    }

    if (g == GR_BRAIDS_PRO) {
        int32_t sh = clamp(t->p[P_E0], 0, (int32_t)MI_BRX_NSHAPES - 1);
        int32_t mat_y0 = hdr_div + 5;
        int32_t step_x = hd ? ((inner_w + 4) / 8) : 27;
        int32_t cell_w = step_x - (hd ? 4 : 2);
        int32_t step_y = hd ? 27 : (wide ? 18 : 16);
        int32_t ch_cell = step_y - (hd ? 4 : 2);
        int32_t ty_off = (ch_cell - (hd_f ? 16 : 10)) / 2;
#ifdef UL_VIEW_H
        cv_text_on(pad, hd ? 6 : 4, hd ? &AF_M : &AF_S, "BRAIDS+  48 SHAPES", T_TRK(ti), T_SURF);
#else
        cv_text_on(pad, 4, &AF_S, "BRAIDS+  48 SHAPES", T_TRK(ti), T_SURF);
#endif
        str_cpy(b, "#", sizeof b);
        fmt_int(b + 1, sh);
        str_cpy(b + str_len(b), " ", sizeof b - str_len(b));
        str_cpy(b + str_len(b), N_MIB_SHAPE[sh], sizeof b - str_len(b));
#ifdef UL_VIEW_H
        cv_text_r(W - pad, hd ? 6 : 4, hd ? &AF_M : &AF_S, b, T_ACCENT, T_SURF);
#else
        cv_text_r(W - pad, 4, &AF_S, b, T_ACCENT, T_SURF);
#endif
        if (hd) cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

        /* 8x6 Shape Matrix (48 shapes) */
        for (i = 0; i < MI_BRX_NSHAPES; i++) {
            int32_t col = (int32_t)(i & 7u), row = (int32_t)(i >> 3);
            int32_t cx = pad + col * step_x, cy = mat_y0 + row * step_y;
            int sel = ((int32_t)i == sh);
            uint16_t fill = sel ? T_ACCENT : T_BG;
            uint16_t fg = sel ? T_INK : T_TEXT;
            char nb[4];
            nb[0] = (char)('0' + (i / 10u));
            nb[1] = (char)('0' + (i % 10u));
            nb[2] = 0;
            cv_rrect(cx, cy, cell_w, ch_cell, 2, fill, T_SURF);
            cv_text_in(cx + 2, cy + ty_off, cell_w - 4, &AF_S, nb, fg, fill);
        }

        if (wide) {
            int32_t div_y = mat_y0 + 6 * step_y + 4;
            int32_t gx0 = pad;
            int32_t gy0 = div_y + (hd_f ? 26 : 18);
            int32_t gw = inner_w;
            int32_t foot_h = hd_f ? 26 : 20;
            int32_t gh_b = h - gy0 - foot_h;
            int32_t mid_y, px, py_prev;
            int32_t sr_step = 4 + ((int32_t)cfg->br_srate * 14) / 127;
            int32_t timb_n = clamp(t->p[P_E1], 0, 127), colr_n = clamp(t->p[P_E2], 0, 127);
            if (gh_b < 40) gh_b = 40;
            mid_y = gy0 + gh_b / 2;
            py_prev = mid_y;
            cv_rect(pad, div_y, inner_w, 1, T_RAISE);
            cv_text_on(pad, div_y + 4, &AF_S, "SHAPE WAVE & DECIMATION", T_MID, T_SURF);
            cv_rrect(gx0, gy0, gw, gh_b, 4, T_BG, T_SURF);
            cv_line(gx0 + 6, mid_y, gx0 + gw - 6, mid_y, T_RAISE);
            for (px = 0; px < gw - 16; px += sr_step) {
                int32_t x1 = gx0 + 8 + px;
                uint32_t ph = ((uint32_t)px * 0x10000000u / (uint32_t)(gw - 16)) * 16u;
                int32_t s_val = sine_i(ph + ((uint32_t)sh * 0x13579BDu));
                int32_t fold = clamp(s_val + ((sine_i(ph * (1u + ((uint32_t)timb_n >> 4))) * colr_n) >> 7), -32767, 32767);
                int32_t py = mid_y - (fold * (gh_b / 2 - 8)) / 32768;
                if (px > 0) {
                    if (cfg->br_srate) {
                        cv_line_t(x1 - sr_step, py_prev, x1, py_prev, T_ACCENT, hd ? 2 : 1);
                        cv_line_t(x1, py_prev, x1, py, T_ACCENT, hd ? 2 : 1);
                    } else {
                        cv_line_t(x1 - sr_step, py_prev, x1, py, T_THEME, hd ? 2 : 1);
                    }
                }
                py_prev = py;
            }
            cv_text_on(pad, h - (hd_f ? 22 : 18), &AF_S, "TAP SHAPE 0..47  |  DRAG: SRATE", T_DIM, T_SURF);
        }
    }
}

static void mi_pro_ui_graph_right(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    const track_t *t = &trk[ti];
    const mi_pro_cfg_t *cfg = &mi_pro_cfg[ti];
    int32_t W = mi_pro_pane_w();
    int32_t h = (int32_t)(cv_h ? cv_h : graph_h());
    int32_t hd = (W >= 340);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10;
    int32_t inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t pill_w = hd ? 136 : 94;
    int32_t pill_h = hd ? 22 : 16;
    int32_t card_y = hdr_div + 5;
    int32_t line_step = hd_f ? 22 : 16;
    int32_t card_h = 4 * line_step + 12;
    int32_t val_x = pad + (hd_f ? 70 : 52);
    int32_t ry0 = card_y + card_h + (hd ? 10 : 6);
    int32_t row_step = hd_f ? 36 : 27;
    int32_t row_h = hd_f ? 30 : 23;
    uint32_t sub = mi_pro_sub_pg[ti] & 1u;
    char b[40], vbuf[12];
    (void)c;
    mi_pro_ensure_defaults();
    cv_oy = 0;
    cv_bg = T_SURF;

    if (g == GR_PLAITS_PRO) {
        uint32_t md = mip_model(t);
        const mi_pl_ref_t *rf = &MI_PL_REF[md];
        cv_rrect(pad, hd ? 5 : 4, pill_w, pill_h, 3, T_THEME, T_SURF);
        cv_text_in(pad + 2, (hd ? 5 : 4) + (pill_h - (hd_f ? 16 : 10)) / 2, pill_w - 4, &AF_S, rf->bank, T_INK, T_THEME);
        str_cpy(b, "PLAITS #", sizeof b);
        fmt_int(b + 8, (int32_t)md);
#ifdef UL_VIEW_H
        cv_text_r(W - pad, hd ? 6 : 5, hd ? &AF_M : &AF_S, b, T_ACCENT, T_SURF);
#else
        cv_text_r(W - pad, 5, &AF_S, b, T_ACCENT, T_SURF);
#endif
        cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

        /* Parameter Routing Reference Card */
        cv_rrect(pad, card_y, inner_w, card_h, 4, T_BG, T_SURF);
        cv_text_on(pad + 6, card_y + 5, &AF_S, "HARM:", T_MID, T_BG);
        cv_text_on(val_x, card_y + 5, &AF_S, rf->harm, T_TEXT, T_BG);
        cv_text_on(pad + 6, card_y + 5 + line_step, &AF_S, "TIMB:", T_MID, T_BG);
        cv_text_on(val_x, card_y + 5 + line_step, &AF_S, rf->timb, T_TEXT, T_BG);
        cv_text_on(pad + 6, card_y + 5 + 2 * line_step, &AF_S, "MRPH:", T_MID, T_BG);
        cv_text_on(val_x, card_y + 5 + 2 * line_step, &AF_S, rf->mrph, T_TEXT, T_BG);
        cv_text_on(pad + 6, card_y + 5 + 3 * line_step, &AF_S, "AUX :", T_MID, T_BG);
        cv_text_on(val_x, card_y + 5 + 3 * line_step, &AF_S, cfg->pl_aux_width ? "STEREO AUX" : "MONO BLEND",
                   cfg->pl_aux_width ? T_ACCENT : T_MID, T_BG);

        /* 4 Companion Sub-Controls ([ARP]+K1..4 / Touch / Page 2) */
        for (i = 0; h >= 180 && i < 4u; i++) {
            int32_t ry = ry0 + (int32_t)i * row_step;
            const char *lbl = "";
            int on = 1;
            vbuf[0] = 0;
            if (ry + row_h > h - (hd ? 34 : 24)) break;
            if (i == 0u) {
                lbl = "A+K1 OCT";
                mi_pro_fmt_signed(vbuf, cfg->pl_oct);
                on = cfg->pl_oct != 0;
            } else if (i == 1u) {
                lbl = "A+K2 TRIG";
                str_cpy(vbuf, N_MI_PL_TRIG[cfg->pl_trig_mode % MI_PL_TRIG_N], sizeof vbuf);
            } else if (i == 2u) {
                lbl = "A+K3 AUXW";
                if (!cfg->pl_aux_width) { str_cpy(vbuf, "OFF", sizeof vbuf); on = 0; }
                else { fmt_int(vbuf, ((int32_t)cfg->pl_aux_width * 100 + 63) / 127); str_cpy(vbuf + str_len(vbuf), "%", 4); }
            } else {
                lbl = "A+K4 MODL";
                str_cpy(vbuf, N_MIP_MODEL[md], sizeof vbuf);
            }
            cv_rrect(pad, ry, inner_w, row_h, 3, T_BG, T_SURF);
            cv_text_on(pad + 6, ry + (row_h - (hd_f ? 16 : 10)) / 2, &AF_S, lbl, T_MID, T_BG);
            cv_text_r(pad + inner_w - 6, ry + (row_h - (hd_f ? 16 : 10)) / 2, &AF_S, vbuf, on ? T_ACCENT : T_TEXT, T_BG);
        }
    } else if (g == GR_BRAIDS_PRO) {
        int32_t sh = clamp(t->p[P_E0], 0, (int32_t)MI_BRX_NSHAPES - 1);
        const mi_br_ref_t *rf = &MI_BR_REF[sh];
        cv_rrect(pad, hd ? 5 : 4, pill_w, pill_h, 3, T_THEME, T_SURF);
        cv_text_in(pad + 2, (hd ? 5 : 4) + (pill_h - (hd_f ? 16 : 10)) / 2, pill_w - 4, &AF_S, rf->cat, T_INK, T_THEME);
        str_cpy(b, "BRAIDS #", sizeof b);
        fmt_int(b + 8, sh);
#ifdef UL_VIEW_H
        cv_text_r(W - pad, hd ? 6 : 5, hd ? &AF_M : &AF_S, b, T_ACCENT, T_SURF);
#else
        cv_text_r(W - pad, 5, &AF_S, b, T_ACCENT, T_SURF);
#endif
        cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

        /* Parameter Routing Reference Card */
        cv_rrect(pad, card_y, inner_w, card_h, 4, T_BG, T_SURF);
        cv_text_on(pad + 6, card_y + 5, &AF_S, "SHAP:", T_MID, T_BG);
        cv_text_on(val_x, card_y + 5, &AF_S, N_MIB_SHAPE[sh], T_TEXT, T_BG);
        cv_text_on(pad + 6, card_y + 5 + line_step, &AF_S, "TIMB:", T_MID, T_BG);
        cv_text_on(val_x, card_y + 5 + line_step, &AF_S, rf->timb, T_TEXT, T_BG);
        cv_text_on(pad + 6, card_y + 5 + 2 * line_step, &AF_S, "COLR:", T_MID, T_BG);
        cv_text_on(val_x, card_y + 5 + 2 * line_step, &AF_S, rf->colr, T_TEXT, T_BG);
        cv_text_on(pad + 6, card_y + 5 + 3 * line_step, &AF_S, "SVF :", T_MID, T_BG);
        cv_text_on(val_x, card_y + 5 + 3 * line_step, &AF_S, N_MI_BR_FLT[cfg->br_flt_mode % MI_BR_FLT_N], T_ACCENT, T_BG);

        /* 4 Companion Sub-Controls ([ARP]+K1..4 / Touch / Page 2) */
        for (i = 0; h >= 180 && i < 4u; i++) {
            int32_t ry = ry0 + (int32_t)i * row_step;
            const char *lbl = "";
            int on = 1;
            vbuf[0] = 0;
            if (ry + row_h > h - (hd ? 34 : 24)) break;
            if (i == 0u) {
                int32_t pct = cfg->br_timb_env >= 0 ? (cfg->br_timb_env * 100 / 63) : (cfg->br_timb_env * 100 / 64);
                lbl = "A+K1 TMB.E";
                mi_pro_fmt_signed(vbuf, pct);
                str_cpy(vbuf + str_len(vbuf), "%", 4);
                on = cfg->br_timb_env != 0;
            } else if (i == 1u) {
                int32_t pct = cfg->br_colr_env >= 0 ? (cfg->br_colr_env * 100 / 63) : (cfg->br_colr_env * 100 / 64);
                lbl = "A+K2 CLR.E";
                mi_pro_fmt_signed(vbuf, pct);
                str_cpy(vbuf + str_len(vbuf), "%", 4);
                on = cfg->br_colr_env != 0;
            } else if (i == 2u) {
                lbl = "A+K3 SUB";
                str_cpy(vbuf, cfg->br_sub_oct ? "-2OCT" : "-1OCT", sizeof vbuf);
            } else {
                lbl = "A+K4 SHAP";
                str_cpy(vbuf, N_MIB_SHAPE[sh], sizeof vbuf);
            }
            cv_rrect(pad, ry, inner_w, row_h, 3, T_BG, T_SURF);
            cv_text_on(pad + 6, ry + (row_h - (hd_f ? 16 : 10)) / 2, &AF_S, lbl, T_MID, T_BG);
            cv_text_r(pad + inner_w - 6, ry + (row_h - (hd_f ? 16 : 10)) / 2, &AF_S, vbuf, on ? T_ACCENT : T_TEXT, T_BG);
        }
    }

    /* Footer Page Flip Pill + Help Hint */
    if (h >= 232) {
        int32_t fp_w = hd ? 132 : 92, fp_h = hd ? 26 : 18;
        int32_t fp_y = h - (hd ? 30 : 22);
        cv_rrect(pad, fp_y, fp_w, fp_h, 3, sub ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(pad + 2, fp_y + (fp_h - (hd_f ? 16 : 10)) / 2, fp_w - 4, &AF_S, sub ? "PAGE 2/2" : "PAGE 1/2",
                   sub ? T_INK : T_TEXT, sub ? T_ACCENT : T_RAISE);
        cv_text_r(W - pad, fp_y + (fp_h - (hd_f ? 16 : 10)) / 2, &AF_S, "[GLO+EDIT] HELP", T_DIM, T_SURF);
    }
}

static int mi_pro_ui_touch(uint32_t g, int32_t kind, int32_t x, int32_t y)
{
    uint32_t ti = song.sel % NTRK;
    mi_pro_cfg_t *cfg = &mi_pro_cfg[ti];
    int32_t gx = (int32_t)ul_lay.graph_x;
    int32_t gy = (int32_t)ul_lay.graph_y;
    int32_t gw = (int32_t)(ul_lay.graph_w ? ul_lay.graph_w : 240u);
    int32_t gh = (int32_t)(ul_lay.graph_h ? ul_lay.graph_h : graph_h());
    int32_t lx = x - gx, ly = y - gy;
    int32_t half_w = (gw >= 480) ? (gw / 2) : 240;
    int32_t hd = (half_w >= 340);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10;
    int32_t inner_w = half_w - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t mat_y0 = hdr_div + 5;
    mi_pro_ensure_defaults();
    if (!mi_pro_ui_page(g) || lx < 0 || lx >= gw || ly < 0 || ly >= gh)
        return 0;
    if (kind == MI_PRO_TOUCH_UP) {
        ui.force = 1;
        return 1;
    }

    /* Left half panel (240 or 400px HD) */
    if (lx < half_w) {
        if (g == GR_PLAITS_PRO) {
            int32_t step_x = hd ? ((inner_w + 4) / 6) : 37;
            int32_t step_y = hd ? 34 : (gh >= 180 ? 23 : 21);
            int32_t div_y = mat_y0 + 4 * step_y + 4;
            int32_t gy0 = div_y + (hd_f ? 26 : 18);
            if (ly >= mat_y0 && ly < mat_y0 + 4 * step_y && lx >= pad && lx < pad + 6 * step_x) {
                int32_t col = clamp((lx - pad) / step_x, 0, 5);
                int32_t row = clamp((ly - mat_y0) / step_y, 0, 3);
                trk[ti].p[P_E0] = (int16_t)(row * 6 + col);
                ui.force = 1;
                return 1;
            }
            if (gh >= 180 && ly >= gy0 && ly < gh - (hd_f ? 26 : 20)) {
                int32_t span = (inner_w > 32) ? (inner_w - 12) : 208;
                cfg->pl_lpg_dec = (uint8_t)clamp((lx - (pad + 6)) * 127 / span, 0, 127);
                ui.force = 1;
                return 1;
            }
        } else if (g == GR_BRAIDS_PRO) {
            int32_t step_x = hd ? ((inner_w + 4) / 8) : 27;
            int32_t step_y = hd ? 27 : (gh >= 180 ? 18 : 16);
            int32_t div_y = mat_y0 + 6 * step_y + 4;
            int32_t gy0 = div_y + (hd_f ? 26 : 18);
            if (ly >= mat_y0 && ly < mat_y0 + 6 * step_y && lx >= pad && lx < pad + 8 * step_x) {
                int32_t col = clamp((lx - pad) / step_x, 0, 7);
                int32_t row = clamp((ly - mat_y0) / step_y, 0, 5);
                trk[ti].p[P_E0] = (int16_t)(row * 8 + col);
                ui.force = 1;
                return 1;
            }
            if (gh >= 180 && ly >= gy0 && ly < gh - (hd_f ? 26 : 20)) {
                int32_t span = (inner_w > 32) ? (inner_w - 12) : 208;
                cfg->br_srate = (uint8_t)clamp((lx - (pad + 6)) * 127 / span, 0, 127);
                ui.force = 1;
                return 1;
            }
        }
        return 0;
    }

    /* Right half panel */
    {
        int32_t rx = lx - half_w;
        int32_t line_step = hd_f ? 22 : 16;
        int32_t card_h = 4 * line_step + 12;
        int32_t ry0 = (hdr_div + 5) + card_h + (hd ? 10 : 6);
        int32_t row_step = hd_f ? 36 : 27;
        int32_t span = (inner_w > 40) ? (inner_w - 20) : 200;
        if (ly >= ry0 && ly < ry0 + 4 * row_step) {
            uint32_t row = (uint32_t)clamp((ly - ry0) / row_step, 0, 3);
            if (g == GR_PLAITS_PRO) {
                if (row == 0u) cfg->pl_oct = (int8_t)clamp(((rx - (pad + 10)) * 5 / span) - 2, -2, 2);
                else if (row == 1u && kind == MI_PRO_TOUCH_DOWN) cfg->pl_trig_mode = (uint8_t)((cfg->pl_trig_mode + 1u) % MI_PL_TRIG_N);
                else if (row == 2u) cfg->pl_aux_width = (uint8_t)clamp((rx - (pad + 10)) * 127 / span, 0, 127);
                else if (row == 3u) trk[ti].p[P_E0] = (int16_t)clamp((rx - (pad + 10)) * ((int32_t)MIP_COUNT - 1) / span, 0, (int32_t)MIP_COUNT - 1);
            } else if (g == GR_BRAIDS_PRO) {
                if (row == 0u) cfg->br_timb_env = (int8_t)clamp(((rx - (pad + 10)) * 127 / span) - 64, -64, 63);
                else if (row == 1u) cfg->br_colr_env = (int8_t)clamp(((rx - (pad + 10)) * 127 / span) - 64, -64, 63);
                else if (row == 2u && kind == MI_PRO_TOUCH_DOWN) cfg->br_sub_oct ^= 1u;
                else if (row == 3u) trk[ti].p[P_E0] = (int16_t)clamp((rx - (pad + 10)) * ((int32_t)MI_BRX_NSHAPES - 1) / span, 0, (int32_t)MI_BRX_NSHAPES - 1);
            }
            ui.force = 1;
            return 1;
        }
        if (kind == MI_PRO_TOUCH_DOWN && ly >= gh - (hd ? 34 : 24) && rx < (hd ? 156 : 110)) {
            mi_pro_sub_pg[ti] ^= 1u;
            ui.force = 1;
            return 1;
        }
    }
    return 0;
}

#endif /* UNLEASHED_MI_UI_PRO_C */
