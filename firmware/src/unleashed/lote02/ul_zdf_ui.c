/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote 02 UI Pages: Audio-Rate Filter FM + ADAA Folder + Ring Mod (GR_AR_FM)
 * and Tides2 PolySlopeGenerator Audio-Rate / Envelope (GR_TIDES). */
#ifndef UNLEASHED_UL_ZDF_UI_C
#define UNLEASHED_UL_ZDF_UI_C

static const char *const AR_FMS_NAMES[AR_FMS_N] = {"OFF", "OSC", "SUB", "TIDES", "NOISE"};
static const char *const T2M_NAMES[T2M_N] = {"CLAS", "AD", "AR", "LOOP", "AUDI"};
static const char *const AR_SHP_NAMES[AR_SHP_N] = {"FOLD", "ASYM", "SIN", "WEST", "CHEB", "SOFT"};
static const char *const AR_SHP_CARD[AR_SHP_N] = {"FOLD", "ASYM", "SIN", "WEST", "CHEB", "SOFT"};

static int ul_zdf_ui_page(uint32_t g)
{
    if (g == GR_DIGI_FRM) return 1;
    return g == GR_AR_FM || g == GR_TIDES;
}

static int ul_digi_frm_card(uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    const ul_ar_trk_t *ar = &ul_ar_cfg[ti];
    *lb = ""; *unit = ""; *ratio = -1; val[0] = 0;
    if (c == 0u) {
        *lb = "SHAPE";
        str_cpy(val, AR_SHP_NAMES[ar->fold_type % AR_SHP_N], 7);
        *ratio = (int32_t)(ar->fold_type % AR_SHP_N) * 1000 / (AR_SHP_N - 1u);
        return ar->fold_amt > 0u || ar->bit_crush > 0u;
    }
    if (c == 1u) {
        *lb = "FOLD";
        fmt_int(val, ar->fold_amt);
        *unit = "%";
        *ratio = (int32_t)ar->fold_amt * 10;
        return ar->fold_amt > 0u;
    }
    if (c == 2u) {
        *lb = "CRUSH";
        fmt_int(val, ar->bit_crush);
        *ratio = (int32_t)ar->bit_crush * 1000 / 127;
        return ar->bit_crush > 0u;
    }
    *lb = "RING";
    fmt_int(val, ar->ring_amt);
    *unit = "%";
    *ratio = (int32_t)ar->ring_amt * 10;
    return ar->fm_src && ar->ring_amt > 0u;
}

static void ul_digi_frm_knob(uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    ul_ar_trk_t *ar = &ul_ar_cfg[ti];
    int32_t step = s > 0 ? 1 : -1;
    if (!s) return;
    c &= 3u;
    if (c == 0u)      ar->fold_type = (uint8_t)((ar->fold_type + (step > 0 ? 1u : AR_SHP_N - 1u)) % AR_SHP_N);
    else if (c == 1u) ar->fold_amt  = (uint8_t)clamp((int32_t)ar->fold_amt + s * 4, 0, 100);
    else if (c == 2u) ar->bit_crush = (uint8_t)clamp((int32_t)ar->bit_crush + s * 4, 0, 127);
    else              ar->ring_amt  = (uint8_t)clamp((int32_t)ar->ring_amt + s * 4, 0, 100);
    ui.force = 1;
}

static int ul_zdf_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio)
{
    uint32_t ti = song.sel % NTRK;
    const ul_ar_trk_t *ar = &ul_ar_cfg[ti];
    *lb = "";
    *unit = "";
    *ratio = -1;
    val[0] = 0;

    if (g == GR_DIGI_FRM)
        return ul_digi_frm_card(c, lb, val, unit, ratio);

    if (g == GR_AR_FM) {
        if (c == 0u) {
            *lb = "FM SRC";
            str_cpy(val, AR_FMS_NAMES[ar->fm_src % AR_FMS_N], 7);
            *ratio = (int32_t)ar->fm_src * 1000 / (AR_FMS_N - 1u);
            return ar->fm_src != 0u;
        }
        if (c == 1u) {
            *lb = "FM AMT";
            fmt_int(val, ar->fm_amt);
            *unit = "%";
            *ratio = ((int32_t)ar->fm_amt + 100) * 5;
            return ar->fm_src && ar->fm_amt != 0;
        }
        if (c == 2u) {
            *lb = AR_SHP_CARD[ar->fold_type % AR_SHP_N];
            fmt_int(val, ar->fold_amt);
            *unit = "%";
            *ratio = (int32_t)ar->fold_amt * 10;
            return ar->fold_amt > 0u;
        }
        if (((fm1_in.buttons >> panel.btn[B_GLO]) & 1u) || (ar->bit_crush > 0u && ar->ring_amt == 0u)) {
            *lb = "CRUSH";
            fmt_int(val, ar->bit_crush);
            *ratio = (int32_t)ar->bit_crush * 1000 / 127;
            return ar->bit_crush > 0u;
        }
        *lb = "RING";
        fmt_int(val, ar->ring_amt);
        *unit = "%";
        *ratio = (int32_t)ar->ring_amt * 10;
        return ar->fm_src && ar->ring_amt > 0u;
    }

    if (g == GR_TIDES) {
        if (c == 0u) {
            *lb = "MODE";
            str_cpy(val, T2M_NAMES[ar->t2_mode % T2M_N], 7);
            *ratio = (int32_t)ar->t2_mode * 1000 / (T2M_N - 1u);
            return ar->t2_mode != 0u;
        }
        if (c == 1u) {
            *lb = "SHAPE";
            fmt_int(val, ar->t2_shape);
            *unit = "%";
            *ratio = (int32_t)ar->t2_shape * 10;
            return ar->t2_mode != 0u;
        }
        if (c == 2u) {
            *lb = "SMTH";
            fmt_int(val, ar->t2_smooth);
            *unit = "%";
            *ratio = (int32_t)ar->t2_smooth * 10;
            return ar->t2_mode != 0u;
        }
        *lb = "KTRK";
        fmt_int(val, ar->t2_ktrk);
        *unit = "%";
        *ratio = (int32_t)ar->t2_ktrk * 10;
        return ar->t2_mode != 0u && ar->t2_ktrk > 0u;
    }
    return 0;
}

static void ul_zdf_ui_knob(uint32_t g, uint32_t c, int32_t s)
{
    uint32_t ti = song.sel % NTRK;
    ul_ar_trk_t *ar = &ul_ar_cfg[ti];
    int32_t step = s > 0 ? 1 : -1;
    if (!s) return;
    c &= 3u;

    if (g == GR_DIGI_FRM) {
        ul_digi_frm_knob(c, s);
        return;
    }

    if (g == GR_AR_FM) {
        if (c == 0u)      ar->fm_src   = (uint8_t)clamp((int32_t)ar->fm_src + step, 0, AR_FMS_N - 1);
        else if (c == 1u) ar->fm_amt   = (int8_t)clamp((int32_t)ar->fm_amt + s * 4, -100, 100);
        else if (c == 2u) {
            if ((fm1_in.buttons >> panel.btn[B_GLO]) & 1u) {
                ar->fold_type = (uint8_t)((ar->fold_type + (step > 0 ? 1u : AR_SHP_N - 1u)) % AR_SHP_N);
                ui_message(AR_SHP_NAMES[ar->fold_type]);
            } else {
                ar->fold_amt = (uint8_t)clamp((int32_t)ar->fold_amt + s * 4, 0, 100);
            }
        } else {
            if ((fm1_in.buttons >> panel.btn[B_GLO]) & 1u) {
                ar->bit_crush = (uint8_t)clamp((int32_t)ar->bit_crush + s * 4, 0, 127);
                ui_message(ar->bit_crush ? "CRUSH ON" : "CRUSH OFF");
            } else {
                ar->ring_amt = (uint8_t)clamp((int32_t)ar->ring_amt + s * 4, 0, 100);
            }
        }
    } else if (g == GR_TIDES) {
        if (c == 0u) {
            uint8_t prev = ar->t2_mode;
            ar->t2_mode = (uint8_t)clamp((int32_t)ar->t2_mode + step, 0, T2M_N - 1);
            if (!prev && ar->t2_mode && !ar->t2_slope && !ar->t2_shape && !ar->t2_smooth) {
                ar->t2_shape = 50u; ar->t2_slope = 50u; ar->t2_smooth = 50u; ar->t2_ktrk = 100u;
            }
        } else if (c == 1u) ar->t2_shape  = (uint8_t)clamp((int32_t)ar->t2_shape + s * 4, 0, 100);
        else if (c == 2u)   ar->t2_smooth = (uint8_t)clamp((int32_t)ar->t2_smooth + s * 4, 0, 100);
        else                ar->t2_ktrk   = (uint8_t)clamp((int32_t)ar->t2_ktrk + s * 4, 0, 100);
    }
    ui.force = 1;
}

static float ul_zdf_ui_bessel_j(int n, float x)
{
    /* Convergent power series for |Jn(x)|, exact for small/medium FM index beta <= 6. */
    float ax = x < 0.0f ? -x : x;
    float half = 0.5f * ax;
    float term = 1.0f;
    float sum;
    int k;
    if (n < 0) n = -n;
    for (k = 1; k <= n; k++)
        term *= half / (float)k;
    sum = term;
    for (k = 1; k <= 10; k++) {
        term *= -(half * half) / (float)(k * (k + n));
        sum += term;
    }
    return sum < 0.0f ? -sum : sum;
}

static float ul_zdf_ui_mag(uint32_t ty, float f_hz, float fc_hz, float res01, float drv01)
{
    float u = f_hz / (fc_hz > 10.0f ? fc_hz : 10.0f);
    float u2 = u * u;
    if (ty == F2_OFF || ty == F2_OBXD24 || ty == F2_LADDER || ty == F2_ZPLANE || ty == F2_CWARP || ty == F2_RWARP) {
        float k = res01 * (ty == F2_ZPLANE ? 3.45f : 3.88f);
        float re = 1.0f - 6.0f * u2 + u2 * u2 + k;
        float im = 4.0f * u * (1.0f - u2);
        float mag = (1.0f + 0.28f * k) / fm_sqrtf(re * re + im * im + 1e-4f);
        if ((ty == F2_CWARP || ty == F2_RWARP || drv01 > 0.05f) && mag > 1.6f)
            mag = 1.6f + (mag - 1.6f) / (1.0f + drv01 * 1.4f);
        return mag;
    }
    if (ty == F2_DIODE) {
        /* 303 Diode Ladder: distinct passband tilt & bright self-oscillation peak */
        float kd = res01 * 15.2f;
        float g1 = 1.0f / (1.0f + u2);
        float re = 1.0f - 3.3f * u2 + u2 * u2 + kd * 0.24f;
        float im = 3.55f * u - 3.1f * u * u2;
        return (1.0f + 0.08f * kd) * (0.85f + 0.15f * g1) / fm_sqrtf(re * re + im * im + 1e-4f);
    }
    if (ty == F2_K35) {
        /* K35 MS-20 Sallen-Key: aggressive resonant peak & 12dB slope */
        float mk = res01 * 1.94f;
        float re = 1.0f - u2;
        float im = (2.0f - mk) * u;
        return (1.0f + 0.35f * res01) / fm_sqrtf(re * re + im * im + 1e-4f);
    }
    if (ty == F2_OBXD12 || ty == F2_LP || ty == F2_LPG) {
        float q = 0.7071f + res01 * 5.8f;
        float re = 1.0f - u2;
        float im = u / q;
        return 1.0f / fm_sqrtf(re * re + im * im + 1e-4f);
    }
    if (ty == F2_HP) {
        float q = 0.7071f + res01 * 5.8f;
        float re = 1.0f - u2;
        float im = u / q;
        return u2 / fm_sqrtf(re * re + im * im + 1e-4f);
    }
    if (ty == F2_BP) {
        float q = 0.7071f + res01 * 6.0f;
        float re = 1.0f - u2;
        float im = u / q;
        return u / fm_sqrtf(re * re + im * im + 1e-4f);
    }
    if (ty == F2_NOTCH) {
        float q = 0.7071f + res01 * 5.5f;
        float re = 1.0f - u2;
        float im = u / q;
        return (re < 0.0f ? -re : re) / fm_sqrtf(re * re + im * im + 1e-4f);
    }
    if (ty == F2_TRIPL) {
        float k = res01 * 2.85f;
        float re = 1.0f - 3.0f * u2 + k;
        float im = 3.0f * u - u * u2;
        return (1.0f + 0.22f * k) / fm_sqrtf(re * re + im * im + 1e-4f);
    }
    if (ty == F2_8POLE) {
        float k = res01 * 3.55f;
        float re = 1.0f - 6.0f * u2 + u2 * u2 + k;
        float im = 4.0f * u * (1.0f - u2);
        float m4 = (1.0f + 0.25f * k) / fm_sqrtf(re * re + im * im + 1e-4f);
        return m4 * m4;
    }
    if (ty == F2_VOWEL) {
        static const float VW_F[5][3] = {
            {800.0f, 1150.0f, 2900.0f}, {400.0f, 1600.0f, 2700.0f}, {350.0f, 1700.0f, 2700.0f},
            {450.0f,  800.0f, 2830.0f}, {325.0f,  700.0f, 2700.0f}
        };
        float morph = ul_clampf((fm_log2f(fc_hz / 20.0f) / 9.96578f) * 4.0f, 0.0f, 4.0f);
        uint32_t v0 = (uint32_t)morph;
        float fr, sum = 0.0f, q = 2.4f + res01 * 9.0f;
        uint32_t b;
        if (v0 > 3u) v0 = 3u;
        fr = morph - (float)v0;
        for (b = 0u; b < 3u; b++) {
            float bf = VW_F[v0][b] + (VW_F[v0 + 1u][b] - VW_F[v0][b]) * fr;
            float ub = f_hz / bf;
            float re = 1.0f - ub * ub;
            float im = ub / q;
            sum += (ub * (b == 0u ? 0.85f : b == 1u ? 0.65f : 0.45f)) / fm_sqrtf(re * re + im * im + 1e-4f);
        }
        return sum;
    }
    /* Comb / Bipolar Comb */
    {
        float gfb = 0.25f + res01 * 0.68f;
        float cyc = f_hz / (fc_hz > 20.0f ? fc_hz : 20.0f);
        uint32_t ph = (uint32_t)(cyc * 65536.0f) << 16;
        float cs = (float)sine_i(ph + 0x40000000u) * (1.0f / 32768.0f);
        if (ty == F2_COMB_BIP) cs = -cs;
        return (1.0f - gfb * 0.5f) / fm_sqrtf(1.0f + gfb * gfb - 2.0f * gfb * cs + 1e-4f);
    }
}

static void ul_zdf_fmt_hz(char *b, uint32_t cap, float hz)
{
    if (hz >= 1000.0f) {
        int32_t khz10 = (int32_t)(hz * 0.01f + 0.5f);
        fmt_int(b, khz10 / 10);
        str_cpy(b + str_len(b), ".", cap - str_len(b));
        fmt_int(b + str_len(b), khz10 % 10);
        str_cpy(b + str_len(b), "k", cap - str_len(b));
    } else {
        fmt_int(b, (int32_t)(hz + 0.5f));
        str_cpy(b + str_len(b), "Hz", cap - str_len(b));
    }
}

static int32_t ul_zdf_pane_w(void)
{
#ifdef UL_VIEW_H
    return (cv_w > 0u) ? (int32_t)cv_w : (ul_is_hd() ? (int32_t)ul_half_w() : 240);
#else
    return 240;
#endif
}

static void ul_digi_frm_graph(uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    uint16_t tc = T_TRK(ti);
    int32_t W = ul_zdf_pane_w();
    int32_t h = (int32_t)(cv_h ? cv_h : graph_h());
    int32_t hd = (W >= 340);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 8;
    int32_t inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t tall = (h >= 150);
    int32_t foot_h = hd_f ? 26 : 20;
    int32_t top = hdr_div + 4;
    int32_t bot = tall ? (top + ((h - top - foot_h - 10) * 56) / 100) : (h - 10);
    int32_t mid = (top + bot) / 2;
    const ul_ar_trk_t *ar = &ul_ar_cfg[ti];
    int32_t px = pad + 6, py = mid;
    float drv = 1.0f + (float)ar->fold_amt * 0.055f;
    float mix = ul_clampf((float)ar->fold_amt * 0.02f, 0.0f, 1.0f);
    (void)c;

#ifdef UL_VIEW_H
    cv_text_on(pad, hd ? 6 : 3, hd ? &AF_M : &AF_S, "DIGI FORMER", tc, T_SURF);
    cv_text_r(W - pad, hd ? 6 : 3, hd ? &AF_M : &AF_S, AR_SHP_NAMES[ar->fold_type % AR_SHP_N], T_ACCENT, T_SURF);
#else
    cv_text_on(pad, 3, &AF_S, "DIGI FORMER", tc, T_SURF);
    cv_text_r(W - pad, 3, &AF_S, AR_SHP_NAMES[ar->fold_type % AR_SHP_N], T_ACCENT, T_SURF);
#endif
    if (hd) cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

    cv_rrect(pad, top - 2, inner_w, bot - top + 4, 4, T_BG, T_SURF);
    cv_frame(pad, top - 2, inner_w, bot - top + 4, T_LINE);
    cv_line(pad + 6, mid, pad + inner_w - 6, mid, T_LINE);
    cv_line(pad + inner_w / 2, top + 2, pad + inner_w / 2, bot - 2, T_GRID);

    for (i = 0u; i <= 56u; i++) {
        float dry = -1.0f + 2.0f * ((float)i / 56.0f);
        float f, ad;
        ul_ws_eval(ar->fold_type, dry * drv, &f, &ad);
        float y = ul_bitcrush_quant(dry + mix * (f - dry), ar->bit_crush);
        y = ul_clampf(y, -1.0f, 1.0f);
        int32_t x = pad + 6 + (int32_t)(i * (uint32_t)(inner_w - 12) / 56u);
        int32_t yy = clamp(mid - (int32_t)(y * (float)((bot - top) / 2 - 4)), top + 2, bot - 2);
        if (i > 0u) cv_line_t(px, py, x, yy, (ar->fold_amt || ar->bit_crush) ? T_ACCENT : tc, 2);
        px = x; py = yy;
    }

    if (tall) {
        /* ADAA Harmonic Distortion Spectrum (H1..H8 via 16-pt real DFT of shaped sine) */
        int32_t sy = bot + 8, sh = h - sy - foot_h;
        int32_t bstep = (inner_w - 16) / 8;
        int32_t bw = bstep > 8 ? (bstep - (hd ? 10 : 8)) : 14;
        int32_t bx0 = pad + (inner_w - (8 * bstep - (hd ? 10 : 8))) / 2;
        int32_t top_pad = hd_f ? 28 : 22;
        cv_rrect(pad, sy, inner_w, sh, 4, T_BG, T_SURF);
        cv_frame(pad, sy, inner_w, sh, T_LINE);
        cv_text_on(pad + 5, sy + (hd_f ? 4 : 2), &AF_S, "HARMONICS H1-H8", T_MID, T_BG);
        {
            uint32_t harm, npt = 16u;
            float max_a = 0.05f;
            float amps[8];
            for (harm = 0u; harm < 8u; harm++) {
                float re = 0.0f, im = 0.0f;
                for (i = 0u; i < npt; i++) {
                    float ph = (float)i * (6.2831853f / (float)npt);
                    float dry = fm_sinf(ph);
                    float f, ad;
                    ul_ws_eval(ar->fold_type, dry * drv, &f, &ad);
                    float y = ul_bitcrush_quant(dry + mix * (f - dry), ar->bit_crush);
                    float a = (float)(harm + 1u) * ph;
                    re += y * fm_cosf(a);
                    im += y * fm_sinf(a);
                }
                amps[harm] = fm_sqrtf(re * re + im * im) * (2.0f / (float)npt);
                if (amps[harm] > max_a) max_a = amps[harm];
            }
            for (harm = 0u; harm < 8u; harm++) {
                int32_t bx = bx0 + (int32_t)harm * bstep;
                int32_t bh = clamp((int32_t)((amps[harm] / max_a) * (float)(sh - top_pad)), 2, sh - top_pad);
                cv_rrect(bx, sy + sh - 5 - bh, bw, bh, 2, harm == 0u ? tc : T_ACCENT, T_BG);
            }
        }
        {
            char info[24];
            int32_t fy = h - (hd_f ? 22 : 17);
            str_cpy(info, "FOLD:", sizeof info);
            fmt_int(info + 5, ar->fold_amt);
            str_cpy(info + str_len(info), "%", sizeof info - str_len(info));
            cv_text_on(pad, fy, &AF_S, info, ar->fold_amt ? T_TEXT : T_MID, T_SURF);
            str_cpy(info, "CR:", sizeof info);
            fmt_int(info + 3, ar->bit_crush);
            cv_text_r(W - pad, fy, &AF_S, info, ar->bit_crush ? T_ACCENT : T_DIM, T_SURF);
        }
    }
}

static void ul_zdf_ui_graph(uint32_t g, uint32_t c)
{
    uint32_t ti = song.sel % NTRK, i;
    uint16_t tc = T_TRK(ti);
    int32_t W = ul_zdf_pane_w();
    int32_t h = (int32_t)(cv_h ? cv_h : graph_h()), mid = h / 2;
    int32_t hd = (W >= 340);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 8;
    int32_t inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    const ul_ar_trk_t *ar = &ul_ar_cfg[ti];
    const ul_duell_trk_t *d = &ul_ext.duell[ti];
    (void)c;

    if (g == GR_DIGI_FRM) {
        ul_digi_frm_graph(c);
        return;
    }

    if (g == GR_AR_FM) {
        int32_t tall = (h >= 150);
        uint32_t ty = d->f2_type < F2_N ? d->f2_type : (uint32_t)F2_OBXD24;
        int32_t cut_i = duell_f2_cut_get(d);
        int32_t res_i = d->f2_res;
        int32_t drv_i = d->f2_drv;
        float fc_hz = ul_cutq8_to_hz(cut_i << 8);
        float res01 = ul_clampf((float)res_i * (1.0f / 127.0f), 0.0f, 1.0f);
        float drv01 = ul_clampf(((float)drv_i + (float)ar->fold_amt) * (1.0f / 200.0f), 0.0f, 1.0f);
        int is_nr2 = (ty == F2_OBXD12 || ty == F2_OBXD24 || ty == F2_K35 || ty == F2_DIODE || ty == F2_OFF);
        int32_t foot_h = hd_f ? 26 : 20;
        int32_t z_top = hdr_div + 4;
        int32_t z_h = tall ? (hd ? 176 : 104) : (h - z_top - foot_h);
        int32_t gx0 = pad + 4, gw = inner_w - 8;
        int32_t gy0 = z_top + (hd_f ? 24 : 16);
        int32_t bot = z_top + z_h - (tall ? (hd_f ? 22 : 15) : 4);
        int32_t gh = bot - gy0;
        char buf[24];

        if (gh < 16) gh = 16;
#ifdef UL_VIEW_H
        cv_text_on(pad, hd ? 6 : 3, hd ? &AF_M : &AF_S, "ZDF + AUDIO FM", tc, T_SURF);
        cv_text_r(W - pad, hd ? 6 : 3, hd ? &AF_M : &AF_S, ty ? N_F2_TYPE[ty] : "ZDF 24", T_ACCENT, T_SURF);
#else
        cv_text_on(pad, 3, &AF_S, "ZDF + AUDIO FM", tc, T_SURF);
        cv_text_r(W - pad, 3, &AF_S, ty ? N_F2_TYPE[ty] : "ZDF 24", T_ACCENT, T_SURF);
#endif
        if (hd) cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

        /* 1. Analytical ZDF Analog Filter Frequency Response (20 Hz .. 20 kHz Log Grid) */
        cv_rrect(pad, z_top, inner_w, z_h, 4, T_BG, T_SURF);
        cv_frame(pad, z_top, inner_w, z_h, T_LINE);
        {
            static const float TICKS[4] = {50.0f, 200.0f, 1000.0f, 5000.0f};
            for (i = 0u; i < 4u; i++) {
                float lx = fm_log2f(TICKS[i] / 20.0f) / 9.96578f;
                int32_t tx = gx0 + (int32_t)(lx * (float)(gw - 1));
                cv_rect(tx, gy0, 1, gh, T_GRID);
            }
            cv_rect(gx0, gy0 + gh / 3, gw, 1, T_LINE);
        }

        /* Cutoff marker & Audio-Rate FM excursion band */
        {
            float fc_lx = ul_clampf(fm_log2f(fc_hz / 20.0f) / 9.96578f, 0.0f, 1.0f);
            int32_t cx = gx0 + (int32_t)(fc_lx * (float)(gw - 1));
            if (ar->fm_src && ar->fm_amt != 0) {
                float oct = (float)(ar->fm_amt < 0 ? -ar->fm_amt : ar->fm_amt) * (4.0f / 100.0f);
                float lo_lx = ul_clampf(fc_lx - oct / 9.96578f, 0.0f, 1.0f);
                float hi_lx = ul_clampf(fc_lx + oct / 9.96578f, 0.0f, 1.0f);
                int32_t x_lo = gx0 + (int32_t)(lo_lx * (float)(gw - 1));
                int32_t x_hi = gx0 + (int32_t)(hi_lx * (float)(gw - 1));
                if (x_hi > x_lo + 1)
                    cv_rect(x_lo, gy0 + 1, x_hi - x_lo, gh - 2, ux_mix(T_BG, T_ACCENT, 20));
            }
            cv_rect(cx, gy0, 1, gh, T_ACCENT);
        }

        /* Analytical magnitude plot */
        {
            int32_t px = gx0, py = bot;
            uint16_t glow = ux_mix(T_BG, (drv01 > 0.25f || res01 > 0.72f) ? T_ACCENT : tc, 22 + (int32_t)(drv01 * 28.0f));
            for (i = 0u; i <= 72u; i++) {
                float pos = (float)i / 72.0f;
                float f_hz = 20.0f * fm_exp2f(pos * 9.96578f);
                float mag = ul_zdf_ui_mag(ty, f_hz, fc_hz, res01, drv01);
                float db_norm = (fm_log2f(mag > 0.03f ? mag : 0.03f) + 5.0f) * (1.0f / 7.2f);
                int32_t xx = gx0 + (int32_t)(i * (uint32_t)(gw - 1) / 72u);
                int32_t yy = clamp(bot - (int32_t)(db_norm * (float)(gh - 4)), gy0 + 2, bot - 1);
                if (yy < bot - 1) cv_rect(xx, yy, hd ? 5 : 3, bot - yy, glow);
                if (i > 0u) cv_line_t(px, py, xx, yy, (res01 > 0.72f && yy < gy0 + gh / 3) ? T_ACCENT : tc, 2);
                px = xx; py = yy;
            }
        }

        ul_zdf_fmt_hz(buf, sizeof buf, fc_hz);
        cv_text_on(pad + 6, z_top + (hd_f ? 4 : 2), &AF_S, buf, T_TEXT, T_BG);
        if (is_nr2) cv_text_in(pad + inner_w / 2 - 34, z_top + (hd_f ? 4 : 2), 68, &AF_S, "NR2", T_ACCENT, T_BG);
        str_cpy(buf, "Q:", sizeof buf);
        fmt_int(buf + 2, res_i * 100 / 127);
        str_cpy(buf + str_len(buf), "%", sizeof buf - str_len(buf));
        cv_text_r(pad + inner_w - 6, z_top + (hd_f ? 4 : 2), &AF_S, buf, res01 > 0.7f ? T_ACCENT : T_MID, T_BG);

        if (tall) {
            int32_t ly = z_top + z_h - (hd_f ? 20 : 13);
            int32_t by = z_top + z_h + (hd ? 8 : 4);
            int32_t bh = h - by - foot_h;
            int32_t gap = hd ? 8 : 4;
            int32_t op_w = (inner_w - gap) / 2;
            int32_t sb_x = pad + op_w + gap;
            int32_t sb_w = inner_w - op_w - gap;
            int32_t chip_h = hd_f ? 24 : 14;
            int32_t chip_step = hd_f ? 28 : 18;
            int32_t chip_y0 = by + (hd_f ? 26 : 18);

            cv_text_on(pad + 4, ly, &AF_S, "20", T_DIM, T_BG);
            cv_text_on(gx0 + (gw * 25) / 100, ly, &AF_S, "200", T_DIM, T_BG);
            cv_text_on(gx0 + (gw * 50) / 100, ly, &AF_S, "1k", T_DIM, T_BG);
            cv_text_on(gx0 + (gw * 75) / 100, ly, &AF_S, "5k", T_DIM, T_BG);
            cv_text_r(pad + inner_w - 4, ly, &AF_S, "20k", T_DIM, T_BG);

            /* 2. Lower Half: Operator Topology (Left) + Analytical PM/FM Bessel Spectrum (Right) */
            cv_rrect(pad, by, op_w, bh, 4, T_BG, T_SURF);
            cv_frame(pad, by, op_w, bh, T_LINE);
            cv_text_on(pad + 6, by + (hd_f ? 4 : 2), &AF_S, "OPERATOR FLOW", T_MID, T_BG);

            /* Topology chips: FM SRC -> FOLD -> RING/CRUSH */
            {
                int32_t cw_in = op_w - 12;
                int32_t ty_off = (chip_h - (hd_f ? 16 : 10)) / 2;
                uint16_t sbg = ar->fm_src ? T_ACCENT : T_RAISE;
                uint16_t sfg = ar->fm_src ? T_INK : T_TEXT;
                str_cpy(buf, "FM:", sizeof buf);
                str_cpy(buf + 3, AR_FMS_NAMES[ar->fm_src % AR_FMS_N], sizeof buf - 3);
                cv_rrect(pad + 6, chip_y0, cw_in, chip_h, 3, sbg, T_BG);
                cv_text_in(pad + 6, chip_y0 + ty_off, cw_in, &AF_S, buf, sfg, sbg);

                uint16_t fbg = ar->fold_amt ? tc : T_RAISE;
                uint16_t ffg = ar->fold_amt ? T_INK : T_TEXT;
                str_cpy(buf, AR_SHP_NAMES[ar->fold_type % AR_SHP_N], sizeof buf);
                str_cpy(buf + str_len(buf), " ", sizeof buf - str_len(buf));
                fmt_int(buf + str_len(buf), ar->fold_amt);
                str_cpy(buf + str_len(buf), "%", sizeof buf - str_len(buf));
                cv_rrect(pad + 6, chip_y0 + chip_step, cw_in, chip_h, 3, fbg, T_BG);
                cv_text_in(pad + 6, chip_y0 + chip_step + ty_off, cw_in, &AF_S, buf, ffg, fbg);

                uint16_t rbg = (ar->ring_amt || ar->bit_crush) ? T_THEME : T_RAISE;
                uint16_t rfg = (ar->ring_amt || ar->bit_crush) ? T_INK : T_TEXT;
                if (ar->bit_crush && !ar->ring_amt) {
                    str_cpy(buf, "CRUSH:", sizeof buf);
                    fmt_int(buf + 6, ar->bit_crush);
                } else {
                    str_cpy(buf, "RING:", sizeof buf);
                    fmt_int(buf + 5, ar->ring_amt);
                    str_cpy(buf + str_len(buf), "%", sizeof buf - str_len(buf));
                }
                cv_rrect(pad + 6, chip_y0 + 2 * chip_step, cw_in, chip_h, 3, rbg, T_BG);
                cv_text_in(pad + 6, chip_y0 + 2 * chip_step + ty_off, cw_in, &AF_S, buf, rfg, rbg);

                /* NR2 Saturation / Drive Bar inside topology box */
                cv_rrect(pad + 6, by + bh - 10, cw_in, 5, 2, T_RAISE, T_BG);
                cv_rrect(pad + 6, by + bh - 10, clamp((int32_t)(drv01 * (float)cw_in), 4, cw_in), 5, 2,
                         drv01 > 0.35f ? T_ACCENT : tc, T_RAISE);
            }

            /* Right Box: Real Bessel Jn(beta) Sideband Spectrum */
            cv_rrect(sb_x, by, sb_w, bh, 4, T_BG, T_SURF);
            cv_frame(sb_x, by, sb_w, bh, T_LINE);
            cv_text_on(sb_x + 6, by + (hd_f ? 4 : 2), &AF_S, "FM SIDEBANDS", T_MID, T_BG);
            {
                float beta = (float)(ar->fm_amt < 0 ? -ar->fm_amt : ar->fm_amt) * 0.045f;
                int32_t spec_bot = by + bh - (hd_f ? 24 : 16);
                int32_t spec_h = bh - (hd_f ? 50 : 34);
                int32_t bstep = (sb_w - 14) / 11;
                int32_t bw = bstep > 4 ? (bstep - 3) : 6;
                int32_t sb_mid = sb_x + sb_w / 2;
                int32_t k;
                if (spec_h < 14) spec_h = 14;
                if (!ar->fm_src) beta = 0.0f;
                cv_line(sb_x + 6, spec_bot, sb_x + sb_w - 6, spec_bot, T_LINE);
                for (k = -5; k <= 5; k++) {
                    int32_t bx = sb_mid + k * bstep - bw / 2;
                    float jn = ul_zdf_ui_bessel_j(k, beta);
                    if (ar->ring_amt && (k == -1 || k == 1))
                        jn = ul_clampf(jn + (float)ar->ring_amt * 0.004f, 0.0f, 1.0f);
                    int32_t sh = clamp((int32_t)(jn * (float)spec_h), 2, spec_h);
                    uint16_t bcol = (k == 0) ? tc : (jn > 0.12f ? T_ACCENT : T_DIM);
                    cv_rrect(bx, spec_bot - sh, bw, sh, 1, bcol, T_BG);
                }
                str_cpy(buf, "FM:", sizeof buf);
                duell_fmt_signed(buf + 3, ar->fm_amt);
                str_cpy(buf + str_len(buf), "%", sizeof buf - str_len(buf));
                cv_text_on(sb_x + 6, by + bh - (hd_f ? 21 : 14), &AF_S, buf, ar->fm_amt ? T_TEXT : T_DIM, T_BG);
            }

            /* Footer */
            {
                int32_t fy = h - (hd_f ? 22 : 17);
                str_cpy(buf, "DRV:", sizeof buf);
                fmt_int(buf + 4, (int32_t)(drv01 * 100.0f));
                str_cpy(buf + str_len(buf), "%", sizeof buf - str_len(buf));
                cv_text_on(pad, fy, &AF_S, buf, drv01 > 0.25f ? T_ACCENT : T_MID, T_SURF);
                cv_text_r(W - pad, fy, &AF_S, "[GLO+K4] CRUSH", T_DIM, T_SURF);
            }
        } else {
            int32_t fy = h - (hd_f ? 21 : 16);
            str_cpy(buf, "FM:", sizeof buf);
            duell_fmt_signed(buf + 3, ar->fm_amt);
            str_cpy(buf + str_len(buf), "%", sizeof buf - str_len(buf));
            cv_text_on(pad, fy, &AF_S, buf, ar->fm_src ? T_ACCENT : T_DIM, T_SURF);
            cv_text_r(W - pad, fy, &AF_S, AR_FMS_NAMES[ar->fm_src % AR_FMS_N], T_MID, T_SURF);
        }
        return;
    }

    if (g == GR_TIDES) {
        int32_t tall = (h >= 150);
        int32_t card_h = hd_f ? 32 : 24;
        int32_t top = hdr_div + 4, bot = tall ? (h - card_h - 14) : (h - 10), gmid = (top + bot) / 2;
        float pw = ul_clampf((float)(ar->t2_slope ? ar->t2_slope : 50u) * 0.01f, 0.02f, 0.98f);
        float fold01 = ar->t2_smooth > 50u ? ((float)(ar->t2_smooth - 50u) * 0.02f) : 0.0f;
        float lp01 = ar->t2_smooth < 50u ? ((float)(50u - ar->t2_smooth) * 0.016f) : 0.0f;
        int32_t px = pad + 6, py = gmid;
        float lp_y = 0.0f;
        uint16_t fill = ux_mix(T_BG, tc, 22);

#ifdef UL_VIEW_H
        cv_text_on(pad, hd ? 6 : 3, hd ? &AF_M : &AF_S, "TIDES 2 SLOPE", tc, T_SURF);
        cv_text_r(W - pad, hd ? 6 : 3, hd ? &AF_M : &AF_S, T2M_NAMES[ar->t2_mode % T2M_N], T_ACCENT, T_SURF);
#else
        cv_text_on(pad, 3, &AF_S, "TIDES 2 SLOPE", tc, T_SURF);
        cv_text_r(W - pad, 3, &AF_S, T2M_NAMES[ar->t2_mode % T2M_N], T_ACCENT, T_SURF);
#endif
        if (hd) cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

        cv_rrect(pad, top - 2, inner_w, bot - top + 4, 4, T_BG, T_SURF);
        cv_frame(pad, top - 2, inner_w, bot - top + 4, T_LINE);
        cv_line(pad + 6, gmid, pad + inner_w - 6, gmid, T_LINE);
        cv_line(pad + 6 + (int32_t)(pw * (float)(inner_w - 12)), top + 2,
                pad + 6 + (int32_t)(pw * (float)(inner_w - 12)), bot - 2, T_GRID);

        for (i = 0u; i <= 56u; i++) {
            float ph = (float)i / 56.0f;
            float u = t2_shape_ramp(t2_skewed_ramp(ph, pw), ar->t2_shape);
            float b = u * 2.0f - 1.0f;
            if (fold01 > 0.0f) b = t2_fold_wave(b, fold01);
            if (lp01 > 0.0f) { lp_y += (b - lp_y) * (1.0f - lp01 * 0.8f); b = lp_y; }
            int32_t x = pad + 6 + (int32_t)(i * (uint32_t)(inner_w - 12) / 56u);
            int32_t yy = clamp(gmid - (int32_t)(ul_clampf(b, -1.0f, 1.0f) * (float)((bot - top) / 2 - 4)), top + 2, bot - 2);
            if (yy < gmid) cv_rect(x, yy, hd ? 5 : 3, gmid - yy, fill);
            else if (yy > gmid) cv_rect(x, gmid, hd ? 5 : 3, yy - gmid, fill);
            if (i > 0u) cv_line_t(px, py, x, yy, tc, 2);
            px = x; py = yy;
        }

        if (tall) {
            char st[24];
            int32_t ry = bot + 8;
            int32_t rh = h - ry - 6;
            int32_t ty = ry + (rh - (hd_f ? 16 : 10)) / 2;
            cv_rrect(pad, ry, inner_w, rh, 4, T_BG, T_SURF);
            str_cpy(st, "SHP:", sizeof st); fmt_int(st + 4, ar->t2_shape);
            str_cpy(st + str_len(st), "%", sizeof st - str_len(st));
            cv_text_on(pad + 6, ty, &AF_S, st, T_TEXT, T_BG);
            str_cpy(st, "SMTH:", sizeof st); fmt_int(st + 5, ar->t2_smooth);
            str_cpy(st + str_len(st), "%", sizeof st - str_len(st));
            cv_text_in(pad, ty, inner_w, &AF_S, st, T_MID, T_BG);
            str_cpy(st, "KTK:", sizeof st); fmt_int(st + 4, ar->t2_ktrk);
            str_cpy(st + str_len(st), "%", sizeof st - str_len(st));
            cv_text_r(pad + inner_w - 6, ty, &AF_S, st, ar->t2_ktrk ? T_ACCENT : T_DIM, T_BG);
        }
        (void)mid;
    }
}

#endif /* UNLEASHED_UL_ZDF_UI_C */
