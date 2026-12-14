/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Batch 3A / v2.30 Clean-Room 480x360 Modular UI Panels:
 *   1. Multi-Mode Oscillator Visuals & Touch Switcher (`[W | 3D | SP | XY]`):
 *      - `ul_osc_view_mode[NTRK]` (`0=WAVE`, `1=3D-WT`, `2=SPEC`, `3=XY`)
 *      - `ul_v230_osc_view_touch(ti, rx, ry, gh)`
 *      - `ul_v230_osc_view_draw(t, col, gh)`
 *        * Mode 0 (WAVE): dual-curve + zero-line + dual-warp `WA->WB` indicator
 *        * Mode 1 (3D-WT): 12-slice isometric 3D wavetable waterfall (painter's algo)
 *        * Mode 2 (SPEC): 32-bin harmonic spectrum + `[LO ... HI]` focus brackets
 *        * Mode 3 (XY): stereo Lissajous goniometer (`L+R` vs `L-R`) + correlation meter
 *   2. Dual-Filter Routing Diagram (`ul_v230_draw_dual_filter_diagram`):
 *      - `FLT 1` -> `FLT 2` in `SER`, `PAR`, or `SPLIT L/R` with Orange + Cyan cutoffs
 *   3. Compact Mixer Bus Overview (`ul_v230_draw_mixer_bus_card`):
 *      - 4-track + `GM` Bus horizontal faders + `INS / DLY / REV` activity summary
 *
 * Zero heap allocations, zero libm calls, strict C99/C11 & lint-clean (`ink/oob/ovl == 0`).
 */
#ifndef UNLEASHED_UL_V230_UI_PANELS_H
#define UNLEASHED_UL_V230_UI_PANELS_H

#ifndef UL_OSC_VIEW_STATE_DEFINED
#define UL_OSC_VIEW_STATE_DEFINED
enum {
    UL_OSC_VIEW_WAVE = 0,
    UL_OSC_VIEW_3DWT = 1,
    UL_OSC_VIEW_SPEC = 2,
    UL_OSC_VIEW_XY   = 3,
    UL_OSC_VIEW_N    = 4
};
static uint8_t ul_osc_view_mode[NTRK]; /* 0=WAVE, 1=3D-WT, 2=SPEC, 3=XY */
#endif

enum {
    UL_F2_ROUTE_SER   = 0,
    UL_F2_ROUTE_PAR   = 1,
    UL_F2_ROUTE_SPLIT = 2
};

#define UL_V230_WT_SLICES 12u
#define UL_V230_WT_PTS    36u

static uint32_t ul_v230_isqrt64(uint64_t v)
{
    uint64_t r = 0u, bit = 1ull << 62;
    while (bit > v)
        bit >>= 2;
    while (bit) {
        if (v >= r + bit) {
            v -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
        bit >>= 2;
    }
    return (uint32_t)r;
}

static inline void ul_v230_osc_colors(uint16_t *orange, uint16_t *cyan, uint16_t *ink_dark)
{
    if (ux.mono) {
        *orange   = T_TEXT;
        *cyan     = T_MID;
        *ink_dark = T_INK;
    } else {
        *orange   = RGB(255, 148, 32);
        *cyan     = RGB(0, 216, 248);
        *ink_dark = RGB(14, 18, 24);
    }
}

static int32_t ul_v230_osc_pane_w(void)
{
#ifdef UL_VIEW_H
    if (cv_w >= 460u)
        return (int32_t)(cv_w / 2u);
    if (cv_w > 0u)
        return (int32_t)cv_w;
    return ul_is_hd() ? (int32_t)ul_half_w() : 240;
#else
    return 240;
#endif
}

/* Hit-test top-right 4-pill switcher `W | 3D | SP | XY` in local graph coordinates (rx, ry). */
static int ul_v230_osc_view_touch(uint32_t ti, int32_t rx, int32_t ry, int32_t gh)
{
    int32_t pw = 240;
#ifdef UL_VIEW_H
    pw = ul_is_hd() ? (int32_t)ul_half_w() : 240;
#endif
    if (gh < 60 || ry < 0 || ry >= gh)
        return 0;
    if (pw >= 340) {
        int32_t px0 = pw - 12 - 4 * 36 + 2;
        if (ry >= 4 && ry < 30 && rx >= px0 && rx < pw - 12) {
            int32_t idx = (rx - px0) / 36;
            if (idx >= 0 && idx < (int32_t)UL_OSC_VIEW_N && ((rx - px0) % 36) < 34) {
                ul_osc_view_mode[ti % NTRK] = (uint8_t)idx;
                ui.force = 1;
                return 1;
            }
        }
    } else if (ry >= 0 && ry < 19 && rx >= 134 && rx < 234) {
        int32_t idx = (rx - 134) / 25;
        if (idx >= 0 && idx < (int32_t)UL_OSC_VIEW_N) {
            ul_osc_view_mode[ti % NTRK] = (uint8_t)idx;
            ui.force = 1;
            return 1;
        }
    }
    return 0;
}

/* Sample 64-point unwarped/Warp-A reference curve + dual-warp telemetry label. */
static void ul_v230_osc_build_ref_wave(const track_t *t, uint32_t ti, uint8_t ref64[64],
                                       char *warp_lbl, uint32_t lbl_sz)
{
    uint32_t i;
#ifdef UNLEASHED_ENG_VITALIS_C
    float in_re[VITALIS_HARM + 1u], in_im[VITALIS_HARM + 1u];
    float spec_re[VITALIS_FFT_M], spec_im[VITALIS_FFT_M];
    float wt_tmp[VITALIS_WT_N];
    float frame01 = (float)clamp(t->p[P_E0], 0, 127) * (1.0f / 127.0f);
    uint32_t spct_m = (uint32_t)clamp(t->p[P_E1], 0, VTL_SPCT_N - 1);
    float spct01 = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
    uint32_t warp_m = (uint32_t)clamp(t->p[P_E3], 0, VTL_WARP_N - 1);
    float warp01 = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);

    vitalis_eval_bank_trk(ti, frame01, in_re, in_im);
    vitalis_spectral_morph(spct_m, spct01, VITALIS_FFT_M - 1u, in_re, in_im, spec_re, spec_im);
    vitalis_ifft256(spec_re, spec_im, wt_tmp);

    for (i = 0u; i < 64u; i++) {
        float y = vtl_warp_sample(wt_tmp, (float)i * (1.0f / 64.0f), warp_m, warp01, 0.0f);
        int32_t q = 128 + (int32_t)(vtl_clampf(y, -1.0f, 1.0f) * 120.0f);
        ref64[i] = (uint8_t)clamp(q, 0, 255);
    }

#ifdef UNLEASHED_UL_V100_SERUM2_H
    {
        const ul_vitalis_dual_t *vd = &ul_vitalis_dual[ti % NTRK];
        uint32_t wb_m = vtl_map_warp_b_mode(vd->warp_b_mode);
        if (wb_m != VTL_WARP_NONE && vd->warp_b_amt > 0u) {
            str_cpy(warp_lbl, vd->chain_order ? "WB>WA:" : "WA>WB:", lbl_sz);
            str_cpy(warp_lbl + 6, N_VTL_WARP[wb_m], lbl_sz - 6u);
        } else {
            str_cpy(warp_lbl, vd->chain_order ? "WB>WA:OFF" : "WA>WB:OFF", lbl_sz);
        }
    }
#else
    str_cpy(warp_lbl, "WA>WB:OFF", lbl_sz);
#endif
#else
    (void)t;
    (void)ti;
    for (i = 0u; i < 64u; i++) {
        int32_t ph = (int32_t)((i * 67108864u) >> 0);
        ref64[i] = (uint8_t)(128 + ((sine_i((uint32_t)ph) * 100) >> 15));
    }
    str_cpy(warp_lbl, "WA>WB:OFF", lbl_sz);
#endif
}

/* Mode 0 (WAVE): dual-curve + zero-line + dual-warp `WA->WB` indicator. */
static void ul_v230_draw_osc_wave(const track_t *t, uint32_t ti, uint16_t col,
                                  int32_t vx0, int32_t vy0, int32_t vw, int32_t vh)
{
    uint8_t wave64[64], ref64[64];
    char warp_lbl[20], frm_s[12];
    int32_t hd_f = (AF_S.h >= 18);
    int32_t hdr_h = hd_f ? 24 : 16;
    int32_t wy0 = vy0 + hdr_h, wh = vh - hdr_h - 4;
    int32_t mid_y, amp_h, px, py, rx_prev, ry_prev;
    uint16_t c_ghost, c_fill;
    uint32_t i;

#ifdef UNLEASHED_ENG_VITALIS_C
    ul_vitalis_vis_spec(ti, 0, wave64);
#else
    for (i = 0u; i < 64u; i++)
        wave64[i] = (uint8_t)(128 + ((sine_i(i * 0x04000000u) * 110) >> 15));
#endif
    ul_v230_osc_build_ref_wave(t, ti, ref64, warp_lbl, sizeof warp_lbl);

    cv_text_on(vx0 + 6, vy0 + (hd_f ? 4 : 2), &AF_S, warp_lbl, T_MID, T_BG);
    str_cpy(frm_s, "FRM ", sizeof frm_s);
    fmt_int(frm_s + 4, clamp(t->p[P_E0], 0, 127));
    cv_text_r(vx0 + vw - 6, vy0 + (hd_f ? 4 : 2), &AF_S, frm_s, T_ACCENT, T_BG);

    if (wh < 18)
        return;
    mid_y = wy0 + wh / 2;
    amp_h = clamp((wh - 8) / 2, 6, 170);
    c_ghost = ux_mix(T_BG, col, 55);
    c_fill  = ux_mix(T_BG, col, 18);

    cv_rect(vx0 + 3, mid_y, vw - 6, 1, T_RAISE);
    cv_rect(vx0 + vw / 2, wy0 + 2, 1, wh - 4, T_RAISE);

    px = vx0 + 4;
    py = mid_y;
    rx_prev = px;
    ry_prev = mid_y;
    for (i = 0u; i < 64u; i++) {
        int32_t x = vx0 + 4 + (int32_t)i * (vw - 9) / 63;
        int32_t y_ref = clamp(mid_y - (((int32_t)ref64[i] - 128) * amp_h) / 120, wy0 + 2, wy0 + wh - 3);
        int32_t y_act = clamp(mid_y - (((int32_t)wave64[i] - 128) * amp_h) / 120, wy0 + 2, wy0 + wh - 3);
        int32_t fy = y_act < mid_y ? y_act : mid_y;
        int32_t fh = y_act < mid_y ? (mid_y - y_act) : (y_act - mid_y);
        if (fh > 0)
            cv_rect(x, fy, 2, fh, c_fill);
        if (i > 0u) {
            cv_line(rx_prev, ry_prev, x, y_ref, c_ghost);
            cv_line_t(px, py, x, y_act, T_ACCENT, 2);
        }
        rx_prev = x;
        ry_prev = y_ref;
        px = x;
        py = y_act;
    }
}

/* Evaluate 12 wavetable slices around FRM (36 Q7 samples/slice) for 3D waterfall. */
static void ul_v230_eval_3d_slices(const track_t *t, uint32_t ti,
                                   int8_t slices[UL_V230_WT_SLICES][UL_V230_WT_PTS],
                                   uint32_t *out_active_slice)
{
    float frame01 = (float)clamp(t->p[P_E0], 0, 127) * (1.0f / 127.0f);
    float base = frame01 - 0.30f;
    uint32_t s, k, act;
    if (base < 0.0f) base = 0.0f;
    if (base > 0.40f) base = 0.40f;
    {
        float rel = (frame01 - base) * (1.0f / 0.60f) * (float)(UL_V230_WT_SLICES - 1u);
        int32_t a = (int32_t)(rel + 0.5f);
        act = (uint32_t)clamp(a, 0, (int32_t)(UL_V230_WT_SLICES - 1u));
    }
    *out_active_slice = act;

#ifdef UNLEASHED_ENG_VITALIS_C
    {
        uint32_t spct_m = (uint32_t)clamp(t->p[P_E1], 0, VTL_SPCT_N - 1);
        float spct01 = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
        uint32_t warp_m = (uint32_t)clamp(t->p[P_E3], 0, VTL_WARP_N - 1);
        float warp01 = (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f);
#ifdef UNLEASHED_UL_V100_SERUM2_H
        const ul_vitalis_dual_t *vd = &ul_vitalis_dual[ti % NTRK];
        uint32_t wb_m = vtl_map_warp_b_mode(vd->warp_b_mode);
        float wb_w = vtl_clampf((float)vd->warp_b_amt * 0.01f, 0.0f, 1.0f);
        int use_dual = (wb_m != VTL_WARP_NONE && wb_w >= 1e-4f);
#endif
        for (s = 0u; s < UL_V230_WT_SLICES; s++) {
            float u = (s == act) ? frame01 : (base + ((float)s / (float)(UL_V230_WT_SLICES - 1u)) * 0.60f);
            float in_re[VITALIS_HARM + 1u], in_im[VITALIS_HARM + 1u];
            float spec_re[VITALIS_FFT_M], spec_im[VITALIS_FFT_M];
            float wt_tmp[VITALIS_WT_N];
            vitalis_eval_bank_trk(ti, u, in_re, in_im);
            vitalis_spectral_morph(spct_m, spct01, VITALIS_FFT_M - 1u, in_re, in_im, spec_re, spec_im);
            vitalis_ifft256(spec_re, spec_im, wt_tmp);
            for (k = 0u; k < UL_V230_WT_PTS; k++) {
                float ph = (float)k * (1.0f / (float)(UL_V230_WT_PTS - 1u));
                float y;
#ifdef UNLEASHED_UL_V100_SERUM2_H
                if (use_dual) {
                    float ms = fm_sin_turns(ph * 2.0f);
                    float mc = fm_sin_turns(ph * 1.5f + 0.25f);
                    y = vtl_dual_warp_sample(wt_tmp, ph, warp_m, warp01, wb_m, wb_w, vd->chain_order, ms, mc, 0.0f);
                } else
#endif
                {
                    y = vtl_warp_sample(wt_tmp, ph, warp_m, warp01, 0.0f);
                }
                slices[s][k] = (int8_t)clamp((int32_t)(vtl_clampf(y, -1.0f, 1.0f) * 127.0f), -127, 127);
            }
        }
    }
#else
    (void)ti;
    for (s = 0u; s < UL_V230_WT_SLICES; s++) {
        uint32_t blend = (s * 255u) / (UL_V230_WT_SLICES - 1u);
        for (k = 0u; k < UL_V230_WT_PTS; k++) {
            uint32_t ph = (k * 0x100000000ull) / (UL_V230_WT_PTS - 1u);
            int32_t y1 = sine_i(ph) >> 8;
            int32_t y2 = (sine_i(ph * 2u) + (sine_i(ph * 3u) >> 1)) >> 8;
            slices[s][k] = (int8_t)clamp((y1 * (int32_t)(255u - blend) + y2 * (int32_t)blend) / 255, -127, 127);
        }
    }
#endif
}

/* Mode 1 (3D-WT): Isometric 12-slice 3D Wavetable Waterfall (back-to-front painter's algo). */
static void ul_v230_draw_osc_3dwt(const track_t *t, uint32_t ti, uint16_t col,
                                  int32_t vx0, int32_t vy0, int32_t vw, int32_t vh)
{
    int8_t slices[UL_V230_WT_SLICES][UL_V230_WT_PTS];
    uint32_t act_s = 0u;
    int32_t s, k;
    int32_t hd_f = (AF_S.h >= 18);
    int32_t hdr_h = hd_f ? 24 : 16;
    int32_t ox0 = vx0 + (vw >= 300 ? 14 : 8);
    int32_t oy0 = vy0 + vh - (vw >= 300 ? 24 : 12);
    int32_t ox_back = vx0 + (vw >= 300 ? 78 : 50);
    int32_t oy_back = vy0 + hdr_h + (vw >= 300 ? 22 : 10);
    int32_t slice_w = vw - (vw >= 300 ? 94 : 58);
    int32_t amp_px = clamp((vh - hdr_h - 18) / 4, 6, 46);
    uint16_t c_orange, c_cyan, c_ink;
    char frm_s[12];

    ul_v230_osc_colors(&c_orange, &c_cyan, &c_ink);
    (void)c_ink;
    ul_v230_eval_3d_slices(t, ti, slices, &act_s);

    cv_text_on(vx0 + 6, vy0 + (hd_f ? 4 : 2), &AF_S, "3D WT", T_MID, T_BG);
    str_cpy(frm_s, "FRM ", sizeof frm_s);
    fmt_int(frm_s + 4, clamp(t->p[P_E0], 0, 127));
    cv_text_r(vx0 + vw - 6, vy0 + (hd_f ? 4 : 2), &AF_S, frm_s, T_ACCENT, T_BG);

    if (vh < 48 || slice_w < 40)
        return;

    /* Isometric base rails */
    cv_line(ox0, oy0, ox_back, oy_back, T_RAISE);
    cv_line(ox0 + slice_w, oy0, ox_back + slice_w, oy_back, T_RAISE);
    cv_line(ox_back, oy_back, ox_back + slice_w, oy_back, T_RAISE);

    /* Back-to-front painter's loop: s = 11 (far) down to s = 0 (near) */
    for (s = (int32_t)UL_V230_WT_SLICES - 1; s >= 0; s--) {
        int32_t ox = ox0 + (s * (ox_back - ox0)) / (int32_t)(UL_V230_WT_SLICES - 1u);
        int32_t oy = oy0 - (s * (oy0 - oy_back)) / (int32_t)(UL_V230_WT_SLICES - 1u);
        int is_act = (s == (int32_t)act_s);
        uint16_t r_col = is_act ? T_ACCENT : ux_mix(T_DIM, col, 22 + (11 - s) * 6);
        uint16_t occ_col = is_act ? ux_mix(T_BG, T_ACCENT, 16) : T_BG;
        int32_t px_arr[UL_V230_WT_PTS], py_arr[UL_V230_WT_PTS];
        int32_t base_y = clamp(oy + 2, vy0 + hdr_h, vy0 + vh - 3);

        for (k = 0; k < (int32_t)UL_V230_WT_PTS; k++) {
            int32_t px = ox + (k * slice_w) / (int32_t)(UL_V230_WT_PTS - 1u);
            int32_t py = oy - ((int32_t)slices[s][k] * amp_px) / 127;
            px_arr[k] = px;
            py_arr[k] = clamp(py, vy0 + hdr_h, vy0 + vh - 3);
        }

        /* Painter occlusion curtain between consecutive points so front slices hide rear ones */
        for (k = 0; k < (int32_t)UL_V230_WT_PTS - 1; k++) {
            int32_t x_a = px_arr[k], x_b = px_arr[k + 1];
            int32_t y_a = py_arr[k], y_b = py_arr[k + 1];
            int32_t seg_w = (x_b > x_a) ? (x_b - x_a + 1) : 1;
            int32_t y_top = (y_a + y_b) >> 1;
            if (base_y > y_top)
                cv_rect(x_a, y_top, seg_w, base_y - y_top, occ_col);
        }

        /* Draw slice waveform ridge */
        for (k = 1; k < (int32_t)UL_V230_WT_PTS; k++) {
            if (is_act) {
                cv_line_t(px_arr[k - 1], py_arr[k - 1], px_arr[k], py_arr[k], c_cyan, 2);
                cv_line(px_arr[k - 1], py_arr[k - 1], px_arr[k], py_arr[k], T_ACCENT);
            } else {
                cv_line(px_arr[k - 1], py_arr[k - 1], px_arr[k], py_arr[k], r_col);
            }
        }
    }
}

/* Mode 2 (SPEC): 32-bin harmonic spectrum with `[LO ... HI]` filter/morph focus brackets. */
static void ul_v230_draw_osc_spec(const track_t *t, uint32_t ti, uint16_t col,
                                  int32_t vx0, int32_t vy0, int32_t vw, int32_t vh)
{
    uint8_t bins32[32];
    int32_t cut = clamp(t->p[P_E6], 0, 127);
    int32_t spct_amt = clamp(t->p[P_E2], 0, 127);
    int32_t hi_bin = clamp((cut * 31) / 127, 2, 31);
    int32_t lo_bin = clamp((spct_amt * (hi_bin - 2)) / 254, 0, hi_bin - 2);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t spec_top = vy0 + (hd_f ? 26 : 16);
    int32_t spec_bot = vy0 + vh - (hd_f ? 22 : 14);
    int32_t spec_h = spec_bot - spec_top;
    int32_t bx0 = vx0 + 6, span_w = vw - 12;
    int32_t bar_w = clamp(span_w / 32 - 2, 3, 9);
    int32_t x_lo, x_hi;
    char rng_s[18];
    uint32_t i;

#ifdef UNLEASHED_ENG_VITALIS_C
    ul_vitalis_vis_spec(ti, bins32, 0);
#else
    (void)ti;
    for (i = 0u; i < 32u; i++)
        bins32[i] = (uint8_t)clamp(240 - (int32_t)i * 7, 16, 240);
#endif

    cv_text_on(vx0 + 6, vy0 + (hd_f ? 4 : 2), &AF_S, "SPEC 32", T_MID, T_BG);
    str_cpy(rng_s, "LO:", sizeof rng_s);
    fmt_int(rng_s + 3, lo_bin + 1);
    str_cpy(rng_s + str_len(rng_s), " HI:", sizeof rng_s - str_len(rng_s));
    fmt_int(rng_s + str_len(rng_s), hi_bin + 1);
    cv_text_r(vx0 + vw - 6, vy0 + (hd_f ? 4 : 2), &AF_S, rng_s, T_ACCENT, T_BG);

    if (spec_h < 16)
        return;

    x_lo = bx0 + (lo_bin * span_w) / 32;
    x_hi = bx0 + ((hi_bin + 1) * span_w) / 32 - 1;
    if (x_hi < x_lo + 12)
        x_hi = clamp(x_lo + 12, x_lo, vx0 + vw - 5);

    /* Focus region tint + [LO ... HI] bracket markers */
    cv_rect(x_lo, spec_top, x_hi - x_lo + 1, 2, ux_mix(T_BG, T_ACCENT, 50));
    cv_rect(x_lo, spec_top, 1, spec_bot - spec_top, T_ACCENT);
    cv_rect(x_hi, spec_top, 1, spec_bot - spec_top, T_ACCENT);
    cv_rect(x_lo, spec_top, 5, 2, T_ACCENT);
    cv_rect(x_hi - 4, spec_top, 5, 2, T_ACCENT);

    cv_rect(bx0, spec_bot + 1, span_w, 1, T_RAISE);
    for (i = 0u; i < 32u; i++) {
        int32_t bx = bx0 + ((int32_t)i * span_w) / 32;
        int32_t in_focus = ((int32_t)i >= lo_bin && (int32_t)i <= hi_bin);
        int32_t bh = ((int32_t)bins32[i] * (spec_h - 4)) / 255;
        uint16_t bc = !in_focus ? T_DIM : (bins32[i] > 180u ? T_ACCENT : col);
        if (bh < 2 && bins32[i] > 0u) bh = 2;
        if (bh > 0)
            cv_rrect(bx, spec_bot - bh, bar_w, bh, 1, bc, T_BG);
    }

    if (vh >= 64) {
        int32_t lx_lo = clamp(x_lo, vx0 + 4, vx0 + vw - 48);
        int32_t lx_hi = clamp(x_hi, lx_lo + 28, vx0 + vw - 4);
        cv_text_on(lx_lo, spec_bot + (hd_f ? 3 : 2), &AF_S, "LO", T_ACCENT, T_BG);
        cv_text_r(lx_hi, spec_bot + (hd_f ? 3 : 2), &AF_S, "HI", T_ACCENT, T_BG);
    }
}

/* Mode 3 (XY): Stereo Lissajous Goniometer (`L+R` vs `L-R`) + Correlation Meter (`-1 .. +1`). */
static void ul_v230_draw_osc_xy(uint16_t col, int32_t vx0, int32_t vy0, int32_t vw, int32_t vh)
{
    uint32_t w = scope_w, i;
    int32_t pk = 256;
    int64_t sum_lr = 0, sum_l2 = 0, sum_r2 = 0;
    int32_t corr_pct = 0;
    int has_sig = 0;
    int32_t hd_f = (AF_S.h >= 18);
    int32_t box_top = vy0 + (hd_f ? 24 : 14);
    int32_t box_bot = vy0 + vh - (hd_f ? 26 : 16);
    int32_t box_h = box_bot - box_top;
    int32_t cx = vx0 + vw / 2;
    int32_t cy = box_top + box_h / 2;
    int32_t rad = clamp((box_h < (vw - 24) ? box_h : (vw - 24)) / 2 - 4, 12, 160);
    char cor_s[16];

    for (i = 0u; i < SCOPE_N; i++) {
        int32_t l = scope_buf[(w + i) & (SCOPE_N - 1u)];
        int32_t r = scope_buf_r[(w + i) & (SCOPE_N - 1u)];
        int32_t m = (l + r) >> 1;
        int32_t s = (l - r) >> 1;
        int32_t am = m < 0 ? -m : m;
        int32_t as = s < 0 ? -s : s;
        if (am > pk) pk = am;
        if (as > pk) pk = as;
        sum_lr += (int64_t)l * (int64_t)r;
        sum_l2 += (int64_t)l * (int64_t)l;
        sum_r2 += (int64_t)r * (int64_t)r;
    }
    if (sum_l2 + sum_r2 > (int64_t)SCOPE_N * 64) {
        uint64_t den = (uint64_t)ul_v230_isqrt64((uint64_t)sum_l2) *
                       (uint64_t)ul_v230_isqrt64((uint64_t)sum_r2);
        has_sig = 1;
        if (den > 0u) {
            int64_t scaled = (sum_lr * 100) / (int64_t)den;
            corr_pct = clamp((int32_t)scaled, -100, 100);
        }
    }

    cv_text_on(vx0 + 6, vy0 + (hd_f ? 4 : 2), &AF_S, "XY GONIOM", T_MID, T_BG);
    if (!has_sig) {
        str_cpy(cor_s, "COR:IDLE", sizeof cor_s);
    } else {
        str_cpy(cor_s, corr_pct >= 0 ? "COR:+" : "COR:-", sizeof cor_s);
        fmt_int(cor_s + 5, corr_pct < 0 ? -corr_pct : corr_pct);
        str_cpy(cor_s + str_len(cor_s), "%", sizeof cor_s - str_len(cor_s));
    }
    cv_text_r(vx0 + vw - 6, vy0 + (hd_f ? 4 : 2), &AF_S, cor_s,
              !has_sig ? T_DIM : (corr_pct >= 0 ? T_ACCENT : T_WARN), T_BG);

    if (box_h >= 24) {
        int32_t px_prev = cx, py_prev = cy, first = 1;
        uint16_t trace_c = ux_mix(T_BG, col, 72);
        /* M/S crosshair + L/R 45-deg diagonals */
        cv_line(cx, cy - rad, cx, cy + rad, T_RAISE);
        cv_line(cx - rad, cy, cx + rad, cy, T_RAISE);
        cv_line(cx - (rad * 7) / 10, cy - (rad * 7) / 10, cx + (rad * 7) / 10, cy + (rad * 7) / 10, T_GRID);
        cv_line(cx - (rad * 7) / 10, cy + (rad * 7) / 10, cx + (rad * 7) / 10, cy - (rad * 7) / 10, T_GRID);

        if (!has_sig) {
            cv_rrect(cx - 2, cy - 2, 5, 5, -2, T_DIM, T_BG);
        } else {
            for (i = 0u; i < SCOPE_N; i += 2u) {
                int32_t l = scope_buf[(w + i) & (SCOPE_N - 1u)];
                int32_t r = scope_buf_r[(w + i) & (SCOPE_N - 1u)];
                int32_t m = (l + r) >> 1;
                int32_t s = (l - r) >> 1;
                int32_t px = clamp(cx + (s * rad) / pk, vx0 + 4, vx0 + vw - 5);
                int32_t py = clamp(cy - (m * rad) / pk, box_top + 1, box_bot - 2);
                if (!first)
                    cv_line(px_prev, py_prev, px, py, trace_c);
                if ((i & 7u) == 0u)
                    cv_pset(px, py, T_ACCENT);
                px_prev = px;
                py_prev = py;
                first = 0;
            }
            cv_rrect(px_prev - 1, py_prev - 1, 3, 3, -1, T_ACCENT, T_BG);
        }
    }

    /* Correlation bar (-1 .. +1) */
    {
        int32_t my = vy0 + vh - (hd_f ? 22 : 13);
        int32_t bx = vx0 + (hd_f ? 30 : 24), bw = vw - (hd_f ? 60 : 48), mid_x = bx + bw / 2;
        cv_text_on(vx0 + 6, my - 2, &AF_S, "-1", T_DIM, T_BG);
        cv_text_r(vx0 + vw - 6, my - 2, &AF_S, "+1", T_DIM, T_BG);
        cv_rrect(bx, my + (hd_f ? 4 : 1), bw, hd_f ? 8 : 6, 2, T_RAISE, T_BG);
        if (has_sig && corr_pct != 0) {
            int32_t len = clamp(((corr_pct < 0 ? -corr_pct : corr_pct) * (bw / 2)) / 100, 2, bw / 2);
            int32_t fx = corr_pct >= 0 ? mid_x : (mid_x - len);
            cv_rrect(fx, my + (hd_f ? 4 : 1), len, hd_f ? 8 : 6, 1, corr_pct >= 0 ? T_OK : T_WARN, T_RAISE);
        }
        cv_rect(mid_x, my + (hd_f ? 2 : 0), 1, hd_f ? 12 : 8, T_TEXT);
    }
}

/* Multi-mode oscillator panel renderer (240px or 400x414 HD left pane). */
static void ul_v230_osc_view_draw(const track_t *t, uint16_t col, int32_t gh)
{
    static const char *const PILL_LBL[UL_OSC_VIEW_N] = {"W", "3D", "SP", "XY"};
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t mode = ul_osc_view_mode[ti] % UL_OSC_VIEW_N;
    int32_t pw = ul_v230_osc_pane_w();
    int32_t hd = (pw >= 340);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t wide = (gh >= 150);
    int32_t pad_x = hd ? 12 : 10;
    int32_t vw = pw - 2 * pad_x;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 18);
    int32_t vy0 = hdr_div + 4;
    int32_t foot_h = wide ? (hd_f ? 26 : 18) : 4;
    int32_t vh = gh - vy0 - foot_h;
    int32_t pill_w = hd ? 34 : 23;
    int32_t pill_step = hd ? 36 : 25;
    int32_t pill_h = hd ? 22 : (hd_f ? 19 : 14);
    int32_t pill_y = hd ? 6 : 2;
    int32_t pill_x0 = hd ? (pw - pad_x - 4 * pill_step + 2) : 134;
    uint32_t m;
    char hdr[32];

#ifdef UNLEASHED_ENG_VITALIS_C
    {
        uint32_t spct_m = (uint32_t)clamp(t->p[P_E1], 0, VTL_SPCT_N - 1);
        uint32_t warp_m = (uint32_t)clamp(t->p[P_E3], 0, VTL_WARP_N - 1);
        str_cpy(hdr, N_VTL_SPCT[spct_m], 8);
        str_cpy(hdr + str_len(hdr), "/", 2);
        str_cpy(hdr + str_len(hdr), N_VTL_WARP[warp_m], 8);
    }
#else
    str_cpy(hdr, ENGINES[t->eng_req % NENGINES]->name, sizeof hdr);
#endif
    cv_free_text(pad_x, hd ? 6 : 3, hd ? &AF_M : &AF_S, hdr, col, T_SURF, pill_x0 - pad_x - 6);

    /* Top-right crisp 4-pill switcher: W | 3D | SP | XY */
    for (m = 0u; m < UL_OSC_VIEW_N; m++) {
        int32_t px = pill_x0 + (int32_t)m * pill_step;
        int act = (m == mode);
        uint16_t bg = act ? T_ACCENT : T_BG;
        uint16_t fg = act ? T_INK : T_MID;
        cv_rrect(px, pill_y, pill_w, pill_h, 2, bg, T_SURF);
        if (!act)
            cv_frame(px, pill_y, pill_w, pill_h, T_RAISE);
        cv_text_in(px, pill_y + (pill_h > 14 ? CAP_IN(S, pill_h) : 1), pill_w, &AF_S, PILL_LBL[m], fg, bg);
    }
    cv_rect(pad_x, hdr_div, vw, 1, T_RAISE);

    if (vh >= 36) {
        cv_rrect(pad_x, vy0, vw, vh, 4, T_BG, T_SURF);
        switch (mode) {
        case UL_OSC_VIEW_3DWT:
            ul_v230_draw_osc_3dwt(t, ti, col, pad_x, vy0, vw, vh);
            break;
        case UL_OSC_VIEW_SPEC:
            ul_v230_draw_osc_spec(t, ti, col, pad_x, vy0, vw, vh);
            break;
        case UL_OSC_VIEW_XY:
            ul_v230_draw_osc_xy(col, pad_x, vy0, vw, vh);
            break;
        case UL_OSC_VIEW_WAVE:
        default:
            ul_v230_draw_osc_wave(t, ti, col, pad_x, vy0, vw, vh);
            break;
        }
    }

    if (wide) {
        char foot_l[20], foot_r[16];
        int32_t fy = gh - (hd_f ? 22 : 15);
        str_cpy(foot_l, "UNI ", sizeof foot_l);
        fmt_int(foot_l + 4, clamp(t->p[P_E5], 1, 8));
        cv_text_on(pad_x, fy, &AF_S, foot_l, T_MID, T_SURF);

#ifdef UNLEASHED_ENG_VITALIS_C
        {
            const vtl_trk_cfg_t *cfg = &vtl_trk_cfg[ti];
            if (cfg->usr_bank >= 1u && cfg->usr_bank <= VTL_USR_SLOTS) {
                str_cpy(foot_r, "USR", sizeof foot_r);
                foot_r[3] = (char)('0' + cfg->usr_bank);
                foot_r[4] = 0;
            } else {
                str_cpy(foot_r, "BLT WT", sizeof foot_r);
            }
        }
#else
        str_cpy(foot_r, "LIVE", sizeof foot_r);
#endif
        cv_text_r(pw - pad_x, fy, &AF_S, foot_r, T_DIM, T_SURF);
    }
}

/* Evaluate normalized lowpass magnitude response for Dual-Filter Bode overlay */
static float ul_v230_bode_mag(float f_hz, int32_t cut_i, int32_t res_i, int is_bp_or_hp)
{
    float fc_hz = 28.0f * fm_exp2f(((float)clamp(cut_i, 0, 127) / 127.0f) * 9.4f);
    float u = f_hz / (fc_hz > 10.0f ? fc_hz : 10.0f);
    float u2 = u * u;
    float q = 0.7071f + ((float)clamp(res_i, 0, 127) / 127.0f) * 5.2f;
    float re = 1.0f - u2;
    float im = u / q;
    float den = fm_sqrtf(re * re + im * im + 1e-4f);
    float mag = (is_bp_or_hp == 1) ? (u / den) : (is_bp_or_hp == 2 ? (u2 / den) : (1.0f / den));
    return mag;
}

/* -------------------------------------------------------------------------
 * 2. Dual-Filter Routing Diagram (`SER` / `PAR` / `SPLIT L/R`) + HD Bode Plot
 * ------------------------------------------------------------------------- */
static void ul_v230_draw_dual_filter_diagram(const track_t *t, int32_t x, int32_t y,
                                             int32_t w, int32_t h, uint16_t under)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    const ul_duell_trk_t *d = &ul_ext.duell[ti];
    uint32_t route = (d->f2_route == 2u) ? (uint32_t)UL_F2_ROUTE_SPLIT : (uint32_t)(d->f2_route & 1u);
    static const char *const ROUTE_LBL[3] = {"SER", "PAR", "SPLIT L/R"};
    int32_t f1_cut, f2_raw, f2_eff;
    uint32_t f2_on = (d->f2_type != 0u);
    uint16_t c_f1, c_f2, c_ink;
    char c1_s[10], c2_s[10];
    int32_t hd_f = (AF_S.h >= 18);
    int32_t hd_w = (w >= 300);
    int32_t hdr_h = hd_f ? 26 : 16;

    if (w < 140 || h < 48)
        return;

#ifdef UNLEASHED_DUELL_CHAIN_C
    f1_cut = duell_f1_cut_get(t);
    f2_raw = duell_f2_cut_get(d);
    {
        uint32_t lm = d->f2_link < F2L_N ? d->f2_link : (uint32_t)F2L_TWIN;
        f2_eff = f2_raw;
        if (lm == F2L_TWIN) f2_eff = clamp(f2_raw + (f1_cut - 64) / 2, 0, 127);
        else if (lm == F2L_ESC || lm == F2L_OPP) f2_eff = clamp(f2_raw - (f1_cut - 64), 0, 127);
        else if (lm == F2L_BST) f2_eff = clamp(f2_raw + (f1_cut - 64) / 2 + 7, 0, 127);
    }
#else
    f1_cut = clamp(t->p[P_E4], 0, 127);
    f2_eff = clamp(90 + (int32_t)d->f2_cut_off, 0, 127);
#endif

    ul_v230_osc_colors(&c_f1, &c_f2, &c_ink);

    cv_rrect(x, y, w, h, 4, T_BG, under);
    cv_text_on(x + 8, y + (hd_f ? 5 : 3), &AF_S, "DUAL FLT", T_MID, T_BG);
    cv_text_r(x + w - 8, y + (hd_f ? 5 : 3), &AF_S, ROUTE_LBL[route], T_ACCENT, T_BG);
    cv_rect(x + 6, y + hdr_h, w - 12, 1, T_RAISE);

    /* Topology schematic: IN -> FLT 1 (Orange) & FLT 2 (Cyan) -> OUT */
    {
        int32_t sy = y + hdr_h + 4;
        int32_t box_w = hd_w ? clamp((w - 140) / 2, 56, 92) : clamp((w - 92) / 2, 34, 58);
        int32_t box_h = hd_f ? 22 : 16;
        int32_t io_w = hd_w ? 36 : 26;
        int32_t out_w = hd_w ? 38 : 28;
        int32_t in_x = x + 8;
        int32_t out_x = x + w - out_w - 8;

        if (route == UL_F2_ROUTE_SER) {
            int32_t span = out_x - (in_x + io_w);
            int32_t gap = (span - 2 * box_w) / 3;
            int32_t f1_x = in_x + io_w + gap;
            int32_t f2_x = f1_x + box_w + gap;
            int32_t cy_s = sy + 3 + box_h / 2;
            cv_rrect(in_x, sy + 3, io_w, box_h, 2, T_RAISE, T_BG);
            cv_text_in(in_x, sy + 3 + CAP_IN(S, box_h), io_w, &AF_S, "IN", T_TEXT, T_RAISE);
            cv_line(in_x + io_w, cy_s, f1_x - 1, cy_s, c_f1);

            cv_rrect(f1_x, sy + 3, box_w, box_h, 2, c_f1, T_BG);
            cv_text_in(f1_x, sy + 3 + CAP_IN(S, box_h), box_w, &AF_S, "FLT 1", c_ink, c_f1);
            cv_line(f1_x + box_w, cy_s, f2_x - 1, cy_s, f2_on ? c_f2 : T_DIM);

            cv_rrect(f2_x, sy + 3, box_w, box_h, 2, f2_on ? c_f2 : T_RAISE, T_BG);
            cv_text_in(f2_x, sy + 3 + CAP_IN(S, box_h), box_w, &AF_S, "FLT 2", f2_on ? c_ink : T_MID, f2_on ? c_f2 : T_RAISE);
            cv_line(f2_x + box_w, cy_s, out_x - 1, cy_s, f2_on ? c_f2 : c_f1);

            cv_rrect(out_x, sy + 3, out_w, box_h, 2, T_RAISE, T_BG);
            cv_text_in(out_x, sy + 3 + CAP_IN(S, box_h), out_w, &AF_S, "OUT", T_TEXT, T_RAISE);
        } else {
            int32_t pbox_w = hd_w ? clamp((w - 120) / 2, 64, 110) : clamp((w - 86) / 2, 40, 64);
            int32_t mid_x = x + w / 2 - pbox_w / 2;
            int32_t in_w = (route == UL_F2_ROUTE_SPLIT) ? (hd_w ? 38 : 28) : (hd_w ? 34 : 24);
            int32_t bh = hd_f ? 20 : ((h >= 72) ? 13 : 12);
            int32_t y_top = sy + 1;
            int32_t y_bot = sy + bh + (hd_f ? 4 : 2);
            int32_t cy_mid = (y_top + y_bot + bh) / 2;
            const char *lbl_in  = (route == UL_F2_ROUTE_SPLIT) ? "L/R" : "IN";
            const char *lbl_f1  = (route == UL_F2_ROUTE_SPLIT) ? "F1:L" : "FLT 1";
            const char *lbl_f2  = (route == UL_F2_ROUTE_SPLIT) ? "F2:R" : "FLT 2";
            const char *lbl_out = (route == UL_F2_ROUTE_SPLIT) ? "L/R" : "SUM";

            cv_rrect(in_x, cy_mid - box_h / 2, in_w, box_h, 2, T_RAISE, T_BG);
            cv_text_in(in_x, cy_mid - box_h / 2 + CAP_IN(S, box_h), in_w, &AF_S, lbl_in, T_TEXT, T_RAISE);

            cv_line(in_x + in_w, cy_mid, mid_x - 2, y_top + bh / 2, c_f1);
            cv_line(in_x + in_w, cy_mid, mid_x - 2, y_bot + bh / 2, f2_on ? c_f2 : T_DIM);

            cv_rrect(mid_x, y_top, pbox_w, bh, 2, c_f1, T_BG);
            cv_text_in(mid_x, y_top + CAP_IN(S, bh), pbox_w, &AF_S, lbl_f1, c_ink, c_f1);

            cv_rrect(mid_x, y_bot, pbox_w, bh, 2, f2_on ? c_f2 : T_RAISE, T_BG);
            cv_text_in(mid_x, y_bot + CAP_IN(S, bh), pbox_w, &AF_S, lbl_f2, f2_on ? c_ink : T_MID, f2_on ? c_f2 : T_RAISE);

            cv_line(mid_x + pbox_w, y_top + bh / 2, out_x - 2, cy_mid, c_f1);
            cv_line(mid_x + pbox_w, y_bot + bh / 2, out_x - 2, cy_mid, f2_on ? c_f2 : T_DIM);

            cv_rrect(out_x, cy_mid - box_h / 2, out_w, box_h, 2, T_RAISE, T_BG);
            cv_text_in(out_x, cy_mid - box_h / 2 + CAP_IN(S, box_h), out_w, &AF_S, lbl_out, T_TEXT, T_RAISE);
        }
    }

    /* HD Dual-Filter Bode Magnitude Plot when 400px right pane has space */
    {
        int32_t bar_y = y + h - (hd_f ? 14 : 11);
        int32_t lbl_y = bar_y - (hd_f ? 22 : 13);
        int32_t top_used = hdr_h + 4 + (route == UL_F2_ROUTE_SER ? (hd_f ? 30 : 22) : (hd_f ? 48 : 34));
        int32_t bode_y = y + top_used + 4;
        int32_t bode_h = lbl_y - bode_y - 6;

        if (hd_w && bode_h >= 36) {
            int32_t gx = x + 10, gw = w - 20;
            int32_t gy = bode_y + 2, gh_b = bode_h - 4;
            int32_t bot = gy + gh_b, px1 = gx, py1 = bot, px2 = gx, py2 = bot, i;
            int32_t f1_res = clamp(t->p[P_E5], 0, 127);
            int32_t f2_res = clamp((int32_t)d->f2_res, 0, 127);
            cv_rrect(gx, gy, gw, gh_b, 3, T_SURF, T_BG);
            cv_rect(gx + gw / 4, gy + 2, 1, gh_b - 4, T_RAISE);
            cv_rect(gx + gw / 2, gy + 2, 1, gh_b - 4, T_RAISE);
            cv_rect(gx + (gw * 3) / 4, gy + 2, 1, gh_b - 4, T_RAISE);
            cv_rect(gx + 2, gy + gh_b / 3, gw - 4, 1, T_RAISE);
            for (i = 0; i <= 56; i++) {
                float pos = (float)i / 56.0f;
                float f_hz = 20.0f * fm_exp2f(pos * 9.96578f);
                float m1 = ul_v230_bode_mag(f_hz, f1_cut, f1_res, 0);
                float db1 = (fm_log2f(m1 > 0.04f ? m1 : 0.04f) + 4.6f) * (1.0f / 6.6f);
                int32_t xx = gx + 2 + (i * (gw - 4)) / 56;
                int32_t yy1 = clamp(bot - 2 - (int32_t)(db1 * (float)(gh_b - 6)), gy + 2, bot - 2);
                if (i > 0)
                    cv_line_t(px1, py1, xx, yy1, c_f1, 2);
                px1 = xx; py1 = yy1;
                if (f2_on) {
                    int f2_kind = (d->f2_type == 3u) ? 2 : (d->f2_type == 2u ? 1 : 0);
                    float m2 = ul_v230_bode_mag(f_hz, f2_eff, f2_res, f2_kind);
                    float mc = (route == UL_F2_ROUTE_SER) ? (m1 * m2) : m2;
                    float db2 = (fm_log2f(mc > 0.04f ? mc : 0.04f) + 4.6f) * (1.0f / 6.6f);
                    int32_t yy2 = clamp(bot - 2 - (int32_t)(db2 * (float)(gh_b - 6)), gy + 2, bot - 2);
                    if (i > 0)
                        cv_line_t(px2, py2, xx, yy2, c_f2, 2);
                    px2 = xx; py2 = yy2;
                }
            }
        }

        /* Live Dual Cutoff Bar (Orange FLT1 + Cyan FLT2) */
        {
            int32_t bx = x + 8, bw = w - 16;
            int32_t x1 = bx + (f1_cut * (bw - 4)) / 127;
            int32_t x2 = bx + (f2_eff * (bw - 4)) / 127;
            if (h >= (hd_f ? 96 : 76)) {
                str_cpy(c1_s, "C1:", sizeof c1_s);
                fmt_int(c1_s + 3, f1_cut);
                cv_text_on(x + 8, lbl_y, &AF_S, c1_s, c_f1, T_BG);

                if (f2_on) {
                    str_cpy(c2_s, "C2:", sizeof c2_s);
                    fmt_int(c2_s + 3, f2_eff);
                } else {
                    str_cpy(c2_s, "F2:OFF", sizeof c2_s);
                }
                cv_text_r(x + w - 8, lbl_y, &AF_S, c2_s, f2_on ? c_f2 : T_DIM, T_BG);
            }
            cv_rrect(bx, bar_y, bw, hd_f ? 8 : 6, 2, T_RAISE, T_BG);
            cv_rrect(x1, bar_y - 2, 4, hd_f ? 12 : 10, 1, c_f1, T_BG);
            if (f2_on)
                cv_rrect(x2, bar_y - 2, 4, hd_f ? 12 : 10, 1, c_f2, T_BG);
        }
    }
}

/* -------------------------------------------------------------------------
 * 3. Compact Mixer Bus Overview (`4/8-Track + GM Bus` + `INS/DLY/REV` Activity)
 * ------------------------------------------------------------------------- */
static void ul_v230_draw_mixer_bus_card(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t under)
{
    int32_t hd_f = (AF_S.h >= 18);
    int32_t hd_w = (w >= 300);
    int32_t hdr_h = hd_f ? 26 : 16;
    uint32_t show_all = (NTRK <= 4u) || (h >= (hd_f ? 245 : 185));
    uint32_t t0 = show_all ? 0u : (((uint32_t)song.sel % NTRK) / 4u) * 4u;
    uint32_t nshow = show_all ? NTRK : (NTRK - t0 < 4u ? (NTRK - t0) : 4u);
    int32_t total_rows = (int32_t)nshow + 1;
    int32_t row_step = clamp((h - hdr_h - 10) / total_rows, hd_f ? 20 : 14, 48);
    int32_t bdg_w = hd_w ? 24 : 18;
    int32_t bdg_step = hd_w ? 28 : 20;
    int32_t bdg_x = x + w - 8 - 3 * bdg_step;
    int32_t bar_x = x + (hd_w ? 40 : 28);
    int32_t bar_w = clamp(bdg_x - bar_x - 10, 40, w);
    int32_t bdg_h = hd_f ? clamp(row_step - 5, 18, 24) : clamp(row_step - 2, 11, 14);
    uint32_t row, i;

    if (w < 160 || h < 92)
        return;

    cv_rrect(x, y, w, h, 4, T_BG, under);
    cv_text_on(x + 8, y + (hd_f ? 5 : 3), &AF_S, "MIXER BUS", T_THEME, T_BG);
    cv_text_r(x + w - 8, y + (hd_f ? 5 : 3), &AF_S, hd_w ? "I   D   R" : "I  D  R", T_MID, T_BG);
    cv_rect(x + 6, y + hdr_h, w - 12, 1, T_RAISE);

    /* Track rows (all NTRK when space permits, otherwise 4-track bank containing song.sel) */
    for (row = 0u; row < nshow; row++) {
        uint32_t trk_i = t0 + row;
        int32_t ry = y + hdr_h + 6 + (int32_t)row * row_step;
        const track_t *tr = &trk[trk_i];
        int muted = part_off(trk_i) || (tr->p[P_MUTE] != 0);
        int32_t lvl = clamp((int32_t)tr->p[P_LEVEL], 0, 127);
        int32_t fill_w = clamp((lvl * bar_w) / 127, 2, bar_w);
        int32_t pk_x = bar_x + clamp(((int32_t)ul_envfol_q15[trk_i] * (bar_w - 2)) / 32768, 0, bar_w - 2);
        int ins_on = (tr->p[P_ITYPE] > 0 && tr->p[P_IMIX] > 0) ||
                     (ul_ext.ins2[trk_i].type > 0u && ul_ext.ins2[trk_i].mix > 0u) ||
                     (ul_ins3[trk_i].type > 0u && ul_ins3[trk_i].mix > 0u);
        int dly_on = (tr->p[P_DLY] > 0);
        int rev_on = (tr->p[P_REV] > 0);
        int32_t bar_h = hd_f ? 10 : (row_step >= 20 ? 8 : 7);
        int32_t bar_y = ry + (bdg_h - bar_h) / 2;
        int32_t txt_y = ry + (hd_f ? CAP_IN(S, bdg_h) : 1);
        char t_lbl[4];
        static const char *const ACT_L[3] = {"I", "D", "R"};
        int act_f[3];
        uint32_t k;

        act_f[0] = ins_on;
        act_f[1] = dly_on;
        act_f[2] = rev_on;

        t_lbl[0] = 'T';
        t_lbl[1] = (char)('1' + trk_i);
        t_lbl[2] = 0;
        cv_text_on(x + 8, txt_y, &AF_S, t_lbl, muted ? T_DIM : T_TRK(trk_i), T_BG);

        cv_rrect(bar_x, bar_y, bar_w, bar_h, 2, T_RAISE, T_BG);
        if (lvl > 0)
            cv_rrect(bar_x, bar_y, fill_w, bar_h, 2, muted ? T_DIM : T_TRK(trk_i), T_RAISE);
        if (!muted && ul_envfol_q15[trk_i] > 256)
            cv_rect(pk_x, bar_y - 1, 2, bar_h + 2, T_ACCENT);

        for (k = 0u; k < 3u; k++) {
            int32_t bx = bdg_x + (int32_t)k * bdg_step;
            uint16_t bbg = act_f[k] ? (k == 0u ? T_THEME : T_ACCENT) : T_RAISE;
            uint16_t bfg = act_f[k] ? T_INK : T_MID;
            cv_rrect(bx, ry, bdg_w, bdg_h, 2, bbg, T_BG);
            cv_text_in(bx, txt_y, bdg_w, &AF_S, ACT_L[k], bfg, bbg);
        }
    }

    /* Final Row: GM Bus horizontal fader + status */
    {
        int32_t ry = y + hdr_h + 6 + (int32_t)nshow * row_step;
        int32_t bar_h = hd_f ? 10 : (row_step >= 20 ? 8 : 7);
        int32_t bar_y = ry + (bdg_h - bar_h) / 2;
        int32_t txt_y = ry + (hd_f ? CAP_IN(S, bdg_h) : 1);
        int32_t gm_bw = 3 * bdg_step - (bdg_step - bdg_w);
        int gm_on = 0;
        int32_t gm_vol = 100;
        uint32_t gm_v = 0u;
        char gm_st[10];

#ifdef UNLEASHED_UL_GM_BUS_H
        gm_on = ul_gm_bus.bus_enabled ? 1 : 0;
        gm_vol = clamp((int32_t)ul_gm_bus.master_vol, 0, 127);
        for (i = 0u; i < UL_GM_VOICES; i++) {
            if (ul_gm_bus.voices[i].stage != UL_GM_ST_OFF)
                gm_v++;
        }
#else
        gm_on = (fx_gm_render_fn != 0);
        gm_vol = clamp((int32_t)((song.master_q12 * 100u) >> 12), 0, 127);
#endif
        cv_text_on(x + 8, txt_y, &AF_S, "GM", gm_on ? T_ACCENT : T_DIM, T_BG);
        cv_rrect(bar_x, bar_y, bar_w, bar_h, 2, T_RAISE, T_BG);
        if (gm_vol > 0) {
            int32_t gw = clamp((gm_vol * bar_w) / 127, 2, bar_w);
            cv_rrect(bar_x, bar_y, gw, bar_h, 2, gm_on ? T_ACCENT : T_DIM, T_RAISE);
        }

        if (!gm_on) {
            str_cpy(gm_st, "OFF", sizeof gm_st);
        } else if (gm_v > 0u) {
            str_cpy(gm_st, "V:", sizeof gm_st);
            fmt_int(gm_st + 2, (int32_t)gm_v);
        } else {
            str_cpy(gm_st, "RDY", sizeof gm_st);
        }
        cv_rrect(bdg_x, ry, gm_bw, bdg_h, 2, gm_on ? T_RAISE : T_BG, T_BG);
        cv_text_in(bdg_x, txt_y, gm_bw, &AF_S, gm_st, gm_on ? T_ACCENT : T_DIM, gm_on ? T_RAISE : T_BG);
    }
}

#endif /* UNLEASHED_UL_V230_UI_PANELS_H */
