/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * 480x360 Visual & Touch Editor for Engine #61 VITALIS:
 *   - Left top:  Live 32-bin post-morph harmonic spectrum monitor
 *   - Left bot:  Wave Lines interactive 256-pt waveform editor (drag to paint curve)
 *   - Right top: Harmonic Editor interactive 32/64-bar spectrum (drag to paint partials)
 *   - Right bot: USR1..USR4 / BLT bank selector, F1..F8 frame stepper, 32B/64B, AUD->WT
 *
 * Zero heap allocations, zero libm calls, strict C11/C99 DSP/UI safety.
 */
#ifndef UNLEASHED_UL_VITALIS_UI_C
#define UNLEASHED_UL_VITALIS_UI_C

enum {
    VTL_UI_ZONE_NONE = 0,
    VTL_UI_ZONE_WAVE = 1,
    VTL_UI_ZONE_HARM = 2
};

typedef struct {
    uint8_t harm_64;
    uint8_t edit_slot;
    uint8_t edit_frame;
    uint8_t drag_zone;
    int16_t last_idx;
    int16_t last_val;
} ul_vitalis_ui_st_t;

static ul_vitalis_ui_st_t ul_vtl_ui[NTRK];
static int16_t ul_vtl_ui_wave_tmp[VITALIS_WT_N] __attribute__((section(".pool")));
static int8_t  ul_vtl_ui_re_tmp[VITALIS_HARM] __attribute__((section(".pool")));
static int8_t  ul_vtl_ui_im_tmp[VITALIS_HARM] __attribute__((section(".pool")));
static int16_t ul_vtl_ui_pcm_tmp[1024] __attribute__((section(".pool")));

static uint32_t ul_vitalis_ui_sig(uint32_t ti)
{
    const ul_vitalis_ui_st_t *st = &ul_vtl_ui[ti % NTRK];
    const vtl_trk_cfg_t *cfg = &vtl_trk_cfg[ti % NTRK];
    uint16_t ver = (cfg->usr_bank >= 1u && cfg->usr_bank <= VTL_USR_SLOTS)
                 ? vtl_usr_ver[cfg->usr_bank - 1u]
                 : vtl_usr_ver[st->edit_slot % VTL_USR_SLOTS];
    uint32_t dsig = 0u, ovm = 0u;
#ifdef UNLEASHED_UL_V100_SERUM2_H
    dsig = vtl_dual_sig(ti);
#endif
#ifdef UNLEASHED_UL_V230_UI_PANELS_H
    ovm = ul_osc_view_mode[ti % NTRK];
#endif
    return ((uint32_t)st->harm_64 << 28) ^
           ((uint32_t)st->edit_slot << 24) ^
           ((uint32_t)st->edit_frame << 20) ^
           ((uint32_t)cfg->usr_bank << 16) ^
           ((uint32_t)cfg->mod_mode << 12) ^
           ((uint32_t)cfg->dual_osc_mode << 8) ^
           ((uint32_t)cfg->dual_osc_mix << 4) ^
           ((uint32_t)(uint8_t)cfg->dual_osc_semi << 2) ^
           ((uint32_t)cfg->dual_osc_det * 17u) ^
           ((uint32_t)cfg->cache_slot_p1 * 37u) ^
           ((uint32_t)ovm << 10) ^
           (dsig * 131u) ^
           (uint32_t)ver;
}

static void ul_vitalis_ui_seed_wave(uint32_t ti, uint32_t slot, uint32_t frame)
{
    uint32_t i;
    (void)ti;
    if (vtl_usr_slots[slot].valid) {
        for (i = 0u; i < VITALIS_WT_N; i++) {
            float y = vtl_clampf(vtl_usr_slots[slot].wave[frame][i], -1.0f, 1.0f);
            ul_vtl_ui_wave_tmp[i] = (int16_t)(y * 32760.0f);
        }
    } else {
        float in_re[VITALIS_HARM + 1u], in_im[VITALIS_HARM + 1u];
        float spec_re[VITALIS_FFT_M], spec_im[VITALIS_FFT_M], wt[VITALIS_WT_N];
        float fr01 = (float)frame * (1.0f / (float)(VTL_USR_FRAMES - 1u));
        for (i = 0u; i < VITALIS_FFT_M; i++) {
            spec_re[i] = 0.0f;
            spec_im[i] = 0.0f;
        }
        vitalis_eval_bank(fr01, in_re, in_im);
        for (i = 1u; i <= VITALIS_HARM; i++) {
            spec_re[i] = in_re[i];
            spec_im[i] = in_im[i];
        }
        vitalis_ifft256(spec_re, spec_im, wt);
        for (i = 0u; i < VITALIS_WT_N; i++) {
            float y = vtl_clampf(wt[i], -1.0f, 1.0f);
            ul_vtl_ui_wave_tmp[i] = (int16_t)(y * 32760.0f);
        }
    }
}

static void ul_vitalis_ui_seed_harm(uint32_t slot, uint32_t frame)
{
    uint32_t k;
    if (vtl_usr_slots[slot].valid) {
        for (k = 0u; k < VITALIS_HARM; k++) {
            int32_t rr = (int32_t)(vtl_usr_slots[slot].harm_re[frame][k] * 127.0f);
            int32_t ri = (int32_t)(vtl_usr_slots[slot].harm_im[frame][k] * 127.0f);
            ul_vtl_ui_re_tmp[k] = (int8_t)clamp(rr, -127, 127);
            ul_vtl_ui_im_tmp[k] = (int8_t)clamp(ri, -127, 127);
        }
    } else {
        float in_re[VITALIS_HARM + 1u], in_im[VITALIS_HARM + 1u];
        float fr01 = (float)frame * (1.0f / (float)(VTL_USR_FRAMES - 1u));
        vitalis_eval_bank(fr01, in_re, in_im);
        for (k = 0u; k < VITALIS_HARM; k++) {
            int32_t rr = (int32_t)(in_re[k + 1u] * 127.0f);
            int32_t ri = (int32_t)(in_im[k + 1u] * 127.0f);
            ul_vtl_ui_re_tmp[k] = (int8_t)clamp(rr, -127, 127);
            ul_vtl_ui_im_tmp[k] = (int8_t)clamp(ri, -127, 127);
        }
    }
}

static void ul_vitalis_ui_paint_wave(uint32_t ti, int32_t idx, int32_t val, int interpolate)
{
    ul_vitalis_ui_st_t *st = &ul_vtl_ui[ti % NTRK];
    uint32_t slot = st->edit_slot % VTL_USR_SLOTS;
    uint32_t frame = st->edit_frame % VTL_USR_FRAMES;
    int32_t i0 = idx, i1 = idx, v0 = val, v1 = val, i;

    ul_vitalis_ui_seed_wave(ti, slot, frame);
    if (interpolate && st->last_idx >= 0 && st->last_idx < (int16_t)VITALIS_WT_N) {
        i0 = st->last_idx;
        v0 = st->last_val;
        if (i0 > i1) {
            int32_t ti_s = i0, tv_s = v0;
            i0 = i1; v0 = v1;
            i1 = ti_s; v1 = tv_s;
        }
    }
    int32_t span = i1 - i0;
    for (i = i0; i <= i1; i++) {
        int32_t s = (span > 0) ? (v0 + ((v1 - v0) * (i - i0)) / span) : v1;
        ul_vtl_ui_wave_tmp[i] = (int16_t)clamp(s, -32760, 32760);
    }
    ul_vitalis_set_usr_wave(slot, frame, ul_vtl_ui_wave_tmp);
    if (vtl_trk_cfg[ti % NTRK].usr_bank == 0u)
        ul_vitalis_set_usr_bank(ti, slot + 1u, 0u);
    st->last_idx = (int16_t)idx;
    st->last_val = (int16_t)val;
    ui.force = 1;
}

static void ul_vitalis_ui_set_harm_mag(uint32_t k, int32_t mag)
{
    int32_t rr = ul_vtl_ui_re_tmp[k], ri = ul_vtl_ui_im_tmp[k];
    int32_t m2 = rr * rr + ri * ri;
    if (mag <= 0) {
        ul_vtl_ui_re_tmp[k] = 0;
        ul_vtl_ui_im_tmp[k] = 0;
    } else if (m2 > 4) {
        float cur = fm_sqrtf((float)m2);
        float sc = (float)mag / cur;
        ul_vtl_ui_re_tmp[k] = (int8_t)clamp((int32_t)((float)rr * sc), -127, 127);
        ul_vtl_ui_im_tmp[k] = (int8_t)clamp((int32_t)((float)ri * sc), -127, 127);
    } else {
        ul_vtl_ui_re_tmp[k] = (int8_t)clamp(mag, 0, 127);
        ul_vtl_ui_im_tmp[k] = 0;
    }
}

static void ul_vitalis_ui_paint_harm(uint32_t ti, int32_t bar, int32_t mag, int interpolate)
{
    ul_vitalis_ui_st_t *st = &ul_vtl_ui[ti % NTRK];
    uint32_t slot = st->edit_slot % VTL_USR_SLOTS;
    uint32_t frame = st->edit_frame % VTL_USR_FRAMES;
    int32_t nb = st->harm_64 ? 64 : 32;
    int32_t b0 = bar, b1 = bar, m0 = mag, m1 = mag, b;

    ul_vitalis_ui_seed_harm(slot, frame);
    if (interpolate && st->last_idx >= 0 && st->last_idx < nb) {
        b0 = st->last_idx;
        m0 = st->last_val;
        if (b0 > b1) {
            int32_t tb = b0, tm = m0;
            b0 = b1; m0 = m1;
            b1 = tb; m1 = tm;
        }
    }
    int32_t span = b1 - b0;
    for (b = b0; b <= b1; b++) {
        int32_t mv = clamp((span > 0) ? (m0 + ((m1 - m0) * (b - b0)) / span) : m1, 0, 127);
        if (st->harm_64) {
            ul_vitalis_ui_set_harm_mag((uint32_t)b, mv);
        } else {
            ul_vitalis_ui_set_harm_mag((uint32_t)(b * 2), mv);
            ul_vitalis_ui_set_harm_mag((uint32_t)(b * 2 + 1), mv);
        }
    }
    ul_vitalis_set_usr_harm(slot, frame, ul_vtl_ui_re_tmp, ul_vtl_ui_im_tmp);
    if (vtl_trk_cfg[ti % NTRK].usr_bank == 0u)
        ul_vitalis_set_usr_bank(ti, slot + 1u, 0u);
    st->last_idx = (int16_t)bar;
    st->last_val = (int16_t)mag;
    ui.force = 1;
}

static void ul_vitalis_ui_audio_to_wt(uint32_t ti, uint32_t slot, uint32_t mode)
{
    uint32_t s;
    const int16_t *src = 0;
    uint32_t len = 0u;
    for (s = 0u; s < UL_USR_SMP_SLOTS; s++) {
        if (ul_usr_meta[s].loaded && ul_usr_meta[s].len >= 16u) {
            src = ul_usr_pcm[s];
            len = ul_usr_meta[s].len < 16384u ? ul_usr_meta[s].len : 16384u;
            break;
        }
    }
    if (!src) {
        uint32_t i;
        for (i = 0u; i < 1024u; i++) {
            float ph = (float)i * (1.0f / 128.0f);
            float fr = (float)i * (1.0f / 1023.0f);
            float y = (1.0f - fr) * fm_sin_turns(ph) + fr * (0.65f * fm_sin_turns(ph) + 0.35f * fm_sin_turns(ph * 3.0f));
            ul_vtl_ui_pcm_tmp[i] = (int16_t)(y * 28000.0f);
        }
        src = ul_vtl_ui_pcm_tmp;
        len = 1024u;
    }
    ul_vitalis_import_pcm_wt(slot % VTL_USR_SLOTS, src, len, mode % VTL_PCM_N);
    ul_vitalis_set_usr_bank(ti, (slot % VTL_USR_SLOTS) + 1u, 0u);
    ui.force = 1;
}

static void ul_vitalis_draw_480_inner(const track_t *t, uint16_t col, int32_t gh, uint32_t w)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    ul_vitalis_ui_st_t *st = &ul_vtl_ui[ti];
    const vtl_trk_cfg_t *cfg = &vtl_trk_cfg[ti];
    uint8_t bins32[32], wave64[64];
    uint32_t spct_m = (uint32_t)clamp(t->p[P_E1], 0, VTL_SPCT_N - 1);
    uint32_t warp_m = (uint32_t)clamp(t->p[P_E3], 0, VTL_WARP_N - 1);
    uint32_t active_slot = (cfg->usr_bank >= 1u && cfg->usr_bank <= VTL_USR_SLOTS)
                         ? (cfg->usr_bank - 1u) : (st->edit_slot % VTL_USR_SLOTS);
    uint32_t frame = st->edit_frame % VTL_USR_FRAMES;
    int has_usr = (cfg->usr_bank >= 1u && cfg->usr_bank <= VTL_USR_SLOTS && vtl_usr_slots[active_slot].valid);
    uint32_t i;
    char hdr[32], fr_s[12], bank_s[16], foot_s[24];
    int hd = (w >= 640u);
    int32_t pad_x = hd ? 14 : 10;
    int32_t lx1 = hd ? 390 : 232;
    int32_t lw = lx1 - pad_x;
    int32_t rx0 = hd ? 408 : 246;
    int32_t rx1 = hd ? 786 : 470;
    int32_t rw = rx1 - rx0;
    int32_t hdr_div = hd ? 32 : 18;

#ifdef UNLEASHED_UL_V230_UI_PANELS_H
    uint32_t osc_mode = ul_osc_view_mode[ti] % UL_OSC_VIEW_N;
#else
    uint32_t osc_mode = 0u;
#endif
    uint32_t m;

    ul_vitalis_vis_spec(ti, bins32, wave64);

    if (osc_mode != 0u) {
#ifdef UNLEASHED_UL_V230_UI_PANELS_H
        ul_v230_osc_view_draw(t, col, gh);
#endif
    } else {
        static const char *const PILL_LBL[4] = {"W", "3D", "SP", "XY"};
        str_cpy(hdr, N_VTL_SPCT[spct_m], 8);
        str_cpy(hdr + str_len(hdr), "/", 2);
        str_cpy(hdr + str_len(hdr), N_VTL_WARP[warp_m], 8);
        cv_free_text(pad_x, hd ? 6 : 3, hd ? &AF_M : &AF_S, hdr, col, T_SURF, hd ? 220 : 120);
        for (m = 0u; m < 4u; m++) {
            int32_t pw = hd ? 34 : 23;
            int32_t ph = hd ? 22 : 14;
            int32_t py = hd ? 6 : 2;
            int32_t px = (hd ? 246 : 134) + (int32_t)m * (hd ? 36 : 25);
            int32_t ty = hd ? (py + CAP_IN(S, 22)) : 3;
            int act = (m == 0u);
            uint16_t bg = act ? T_ACCENT : T_BG;
            uint16_t fg = act ? T_INK : T_MID;
            cv_rrect(px, py, pw, ph, hd ? 3 : 2, bg, T_SURF);
            if (!act)
                cv_frame(px, py, pw, ph, T_RAISE);
            cv_text_in(px, ty, pw, &AF_S, PILL_LBL[m], fg, bg);
        }
    }

    cv_text_on(rx0, hd ? 6 : 3, hd ? &AF_M : &AF_S, "HARMONIC EDITOR", T_THEME, T_SURF);
    if (cfg->usr_bank >= 1u && cfg->usr_bank <= VTL_USR_SLOTS) {
        str_cpy(bank_s, "USR", 4);
        bank_s[3] = (char)('0' + cfg->usr_bank);
        bank_s[4] = ' ';
        bank_s[5] = 'F';
        bank_s[6] = (char)('1' + frame);
        bank_s[7] = 0;
    } else {
        str_cpy(bank_s, "BUILT-IN", 9);
    }
    cv_text_r(rx1, hd ? 9 : 3, &AF_S, bank_s, cfg->usr_bank ? T_ACCENT : T_MID, T_SURF);
    cv_rect(pad_x, hdr_div, (int32_t)w - pad_x * 2, 1, T_RAISE);
    if (hd)
        cv_rect(399, hdr_div + 4, 1, gh - hdr_div - 10, T_RAISE);

    if (osc_mode == 0u) {
    /* Left Top: 32-Bin Live Spectral Analyzer */
    {
        int32_t spec_bot = hd ? 172 : 109;
        int32_t spec_h = hd ? 132 : 86;
        int32_t spec_x0 = hd ? 27 : 10;
        int32_t spec_step = hd ? 11 : 7;
        int32_t spec_bw = hd ? 8 : 5;
        cv_rect(pad_x, spec_bot + 1, lw, 1, T_RAISE);
        for (i = 0u; i < 32u; i++) {
            int32_t bh = (int32_t)bins32[i] * spec_h / 255;
            int32_t bx = spec_x0 + (int32_t)i * spec_step;
            uint16_t bc = (bins32[i] > 180u) ? T_ACCENT : (bins32[i] > 64u ? col : T_DIM);
            if (bh < 2 && bins32[i] > 0u) bh = 2;
            if (bh > 0)
                cv_rrect(bx, spec_bot - bh, spec_bw, bh, 1, bc, T_SURF);
        }
    }

    /* Left Mid: Wave Lines Caption */
    {
        int32_t wlbl_y = hd ? 178 : 113;
        cv_text_on(pad_x, wlbl_y, &AF_S, "WAVE LINES", T_MID, T_SURF);
        str_cpy(foot_s, "UNI ", 5);
        fmt_int(foot_s + 4, clamp(t->p[P_E5], 1, 8));
        cv_text_r(lx1, wlbl_y, &AF_S, foot_s, T_MID, T_SURF);
    }

    /* Left Bottom: Wave Lines Interactive Curve Canvas */
    {
        int32_t wave_y0 = hd ? 202 : 127;
        int32_t wave_ybot = hd ? 28 : 18;
        int32_t wave_h = gh - wave_y0 - wave_ybot;
        int32_t w_span = lw - (hd ? 8 : 5);
        if (wave_h >= 24) {
            int32_t mid_y = wave_y0 + wave_h / 2;
            int32_t amp_h = (wave_h - (hd ? 12 : 8)) / 2;
            int32_t px0 = pad_x + (hd ? 4 : 2);
            int32_t px = px0, py = mid_y;
            cv_rrect(pad_x, wave_y0, lw, wave_h, hd ? 4 : 3, T_BG, T_SURF);
            cv_rect(px0, mid_y, lw - (hd ? 8 : 4), 1, T_RAISE);
            for (i = 0u; i < 64u; i++) {
                int32_t x = px0 + (int32_t)i * w_span / 63;
                int32_t s_rel;
                if (has_usr) {
                    float yf = vtl_clampf(vtl_usr_slots[active_slot].wave[frame][(i * 4u) & 255u], -1.0f, 1.0f);
                    s_rel = (int32_t)(yf * 120.0f);
                } else {
                    s_rel = (int32_t)wave64[i] - 128;
                }
                int32_t y = clamp(mid_y - (s_rel * amp_h) / 120, wave_y0 + 4, wave_y0 + wave_h - 5);
                if (i > 0u)
                    cv_line_t(px, py, x, y, T_ACCENT, 2);
                if ((i & 3u) == 0u)
                    cv_rect(x - 1, y - 1, hd ? 4 : 3, hd ? 4 : 3, T_TEXT);
                px = x;
                py = y;
            }
        }
    }
    cv_text_on(pad_x, gh - (hd ? 23 : 15), &AF_S, "DRAG WAVE", T_MID, T_SURF);
    cv_text_r(lx1, gh - (hd ? 23 : 15), &AF_S, has_usr ? "USR LIVE" : "WARPED", T_DIM, T_SURF);
    }
    (void)fr_s;

    /* Right Top: Harmonic Editor (32 or 64 bars) */
    {
        int32_t hy0 = hd ? 38 : 21;
        int32_t h_res = hd ? 126 : 101;
        int32_t hh = gh - hy0 - h_res;
        if (hh >= 32) {
            int32_t hbot = hy0 + hh - (hd ? 8 : 6);
            int32_t hmax = hh - (hd ? 18 : 14);
            int32_t nb = st->harm_64 ? 64 : 32;
            int32_t stride = hd ? (st->harm_64 ? 5 : 11) : (st->harm_64 ? 3 : 6);
            int32_t bw = hd ? (st->harm_64 ? 4 : 8) : (st->harm_64 ? 2 : 5);
            int32_t bx0 = hd ? (st->harm_64 ? 438 : 423) : 262;
            int32_t b;
            cv_rrect(rx0, hy0, rw, hh, hd ? 4 : 3, T_BG, T_SURF);
            cv_rect(rx0 + (hd ? 10 : 8), hbot + 1, rw - (hd ? 20 : 16), 1, T_RAISE);
            for (b = 0; b < nb; b++) {
                int32_t val_q = 0;
                if (vtl_usr_slots[active_slot].valid && (cfg->usr_bank >= 1u || st->edit_slot == active_slot)) {
                    float mag;
                    if (st->harm_64) {
                        float rr = vtl_usr_slots[active_slot].harm_re[frame][b];
                        float ri = vtl_usr_slots[active_slot].harm_im[frame][b];
                        mag = fm_sqrtf(rr * rr + ri * ri);
                    } else {
                        float r0 = vtl_usr_slots[active_slot].harm_re[frame][b * 2];
                        float i0 = vtl_usr_slots[active_slot].harm_im[frame][b * 2];
                        float r1 = vtl_usr_slots[active_slot].harm_re[frame][b * 2 + 1];
                        float i1 = vtl_usr_slots[active_slot].harm_im[frame][b * 2 + 1];
                        mag = 0.5f * (fm_sqrtf(r0 * r0 + i0 * i0) + fm_sqrtf(r1 * r1 + i1 * i1));
                    }
                    val_q = clamp((int32_t)(mag * 320.0f), 0, 255);
                } else {
                    val_q = (int32_t)bins32[st->harm_64 ? (b >> 1) : b];
                }
                int32_t bh = (val_q * hmax) / 255;
                if (bh < 2 && val_q > 0) bh = 2;
                if (bh > 0) {
                    int32_t bx = bx0 + b * stride;
                    uint16_t bc = (val_q > 170) ? T_ACCENT : (has_usr ? T_THEME : col);
                    cv_rect(bx, hbot - bh, bw, bh, bc);
                }
            }
        }
    }

    /* Right Bottom Row -1: Dual-Osc Layer/Morph/Sub (O2:mode, MX:mix%, ST:semi, DT:detune) */
    {
        static const char *const D2_SHORT[VTL_D2_N] = {"OFF", "LYR", "MRP", "SUB"};
        int32_t rym1 = gh - (hd ? 120 : 97);
        int32_t bh = hd ? 24 : 19;
        int32_t ty = hd ? (rym1 + CAP_IN(S, 24)) : (rym1 + 4);
        int32_t x0 = rx0;
        int32_t w0 = hd ? 108 : 66;
        int32_t x1 = hd ? 522 : 315;
        int32_t w1 = hd ? 92 : 52;
        int32_t x2 = hd ? 620 : 370;
        int32_t w2 = hd ? 82 : 50;
        int32_t x3 = hd ? 708 : 423;
        int32_t w3 = hd ? 78 : 47;
        uint32_t d2m = cfg->dual_osc_mode < VTL_D2_N ? cfg->dual_osc_mode : 0u;
        uint32_t d2mix = (uint32_t)cfg->dual_osc_mix * 100u / 127u;
        int d2_on = (d2m != VTL_D2_OFF && cfg->dual_osc_mix > 0u);
        char o2_lbl[12], mx_lbl[10], st_lbl[10], dt_lbl[10];

        str_cpy(o2_lbl, "O2:", 4);
        str_cpy(o2_lbl + 3, D2_SHORT[d2m], 5);
        cv_rrect(x0, rym1, w0, bh, 3, d2_on ? T_ACCENT : T_BG, T_SURF);
        cv_text_in(x0, ty, w0, &AF_S, o2_lbl, d2_on ? T_INK : T_TEXT, d2_on ? T_ACCENT : T_BG);

        str_cpy(mx_lbl, "MX:", 4);
        fmt_int(mx_lbl + 3, (int32_t)d2mix);
        str_cpy(mx_lbl + str_len(mx_lbl), "%", 2);
        cv_rrect(x1, rym1, w1, bh, 3, T_BG, T_SURF);
        cv_text_in(x1, ty, w1, &AF_S, mx_lbl, d2_on ? T_ACCENT : T_MID, T_BG);

        str_cpy(st_lbl, "ST:", 4);
        if (cfg->dual_osc_semi >= 0) {
            str_cpy(st_lbl + 3, "+", 2);
            fmt_int(st_lbl + 4, (int32_t)cfg->dual_osc_semi);
        } else {
            fmt_int(st_lbl + 3, (int32_t)cfg->dual_osc_semi);
        }
        cv_rrect(x2, rym1, w2, bh, 3, T_BG, T_SURF);
        cv_text_in(x2, ty, w2, &AF_S, st_lbl, cfg->dual_osc_semi ? T_TEXT : T_MID, T_BG);

        str_cpy(dt_lbl, "DT:", 4);
        fmt_int(dt_lbl + 3, (int32_t)(cfg->dual_osc_det * 100u / 127u));
        cv_rrect(x3, rym1, w3, bh, 3, T_BG, T_SURF);
        cv_text_in(x3, ty, w3, &AF_S, dt_lbl, cfg->dual_osc_det ? T_THEME : T_MID, T_BG);
    }

    /* Right Bottom Row 0: Dual-Warp (WARP B mode/amt, CUBIC, ORDER A>B/B>A) */
#ifdef UNLEASHED_UL_V100_SERUM2_H
    {
        static const char *const WB_SHORT[VTL_WARP_N] = {
            "OFF", "SYNC", "FMS", "BEND", "SQZ", "PWM", "QNT", "FMO", "RMO"
        };
        const ul_vitalis_dual_t *vd = &ul_vitalis_dual[ti];
        uint32_t wb_m = vtl_map_warp_b_mode(vd->warp_b_mode);
        uint32_t wb_amt = vd->warp_b_amt <= 100u ? vd->warp_b_amt : 100u;
        int wb_on = (wb_m != VTL_WARP_NONE && wb_amt > 0u);
        int32_t ry0 = gh - (hd ? 90 : 75);
        int32_t bh = hd ? 24 : 20;
        int32_t ty = hd ? (ry0 + CAP_IN(S, 24)) : (ry0 + 4);
        int32_t x0 = rx0, w0 = hd ? 114 : 72;
        int32_t x1 = hd ? 528 : 321, w1 = hd ? 88 : 54;
        int32_t x2 = hd ? 622 : 378, w2 = hd ? 84 : 46;
        int32_t x3 = hd ? 712 : 427, w3 = hd ? 74 : 43;
        char wb_lbl[12], amt_lbl[10];

        str_cpy(wb_lbl, "WB:", 4);
        str_cpy(wb_lbl + 3, WB_SHORT[wb_m % VTL_WARP_N], 6);
        cv_rrect(x0, ry0, w0, bh, 3, wb_on ? T_THEME : T_BG, T_SURF);
        cv_text_in(x0, ty, w0, &AF_S, wb_lbl, wb_on ? T_INK : T_TEXT, wb_on ? T_THEME : T_BG);

        str_cpy(amt_lbl, "A:", 3);
        fmt_int(amt_lbl + 2, (int32_t)wb_amt);
        str_cpy(amt_lbl + str_len(amt_lbl), "%", 2);
        cv_rrect(x1, ry0, w1, bh, 3, T_BG, T_SURF);
        cv_text_in(x1, ty, w1, &AF_S, amt_lbl, wb_on ? T_ACCENT : T_MID, T_BG);

        cv_rrect(x2, ry0, w2, bh, 3, vd->smooth_cubic ? T_THEME : T_BG, T_SURF);
        cv_text_in(x2, ty, w2, &AF_S, "CUBIC",
                   vd->smooth_cubic ? T_INK : T_MID, vd->smooth_cubic ? T_THEME : T_BG);

        cv_rrect(x3, ry0, w3, bh, 3, vd->chain_order ? T_ACCENT : T_BG, T_SURF);
        cv_text_in(x3, ty, w3, &AF_S, vd->chain_order ? "B>A" : "A>B",
                   vd->chain_order ? T_INK : T_TEXT, vd->chain_order ? T_ACCENT : T_BG);
    }
#endif

    /* Right Bottom Row 1: Bank Pills (BLT, USR1..USR4) */
    {
        static const char *const B_LBL[5] = {"BLT", "USR1", "USR2", "USR3", "USR4"};
        int32_t ry1 = gh - (hd ? 60 : 50);
        int32_t bh = hd ? 24 : 20;
        int32_t ty = hd ? (ry1 + CAP_IN(S, 24)) : (ry1 + 4);
        int32_t step = hd ? 76 : 45;
        int32_t bw = hd ? 72 : 42;
        for (i = 0u; i < 5u; i++) {
            int32_t bx = rx0 + (int32_t)i * step;
            int sel = (cfg->usr_bank == i);
            int val_u = (i >= 1u && vtl_usr_slots[i - 1u].valid);
            uint16_t bgc = sel ? T_THEME : T_BG;
            uint16_t fgc = sel ? T_INK : (val_u ? T_TEXT : T_MID);
            cv_rrect(bx, ry1, bw, bh, 3, bgc, T_SURF);
            if (!sel && val_u)
                cv_frame(bx, ry1, bw, bh, T_RAISE);
            cv_text_in(bx, ty, bw, &AF_S, B_LBL[i], fgc, bgc);
        }
    }

    /* Right Bottom Row 2: Frame Stepper, 32B/64B Toggle, AUD->WT */
    {
        int32_t ry2 = gh - (hd ? 30 : 25);
        int32_t bh = hd ? 24 : 20;
        int32_t ty = hd ? (ry2 + CAP_IN(S, 24)) : (ry2 + 4);
        int32_t x0 = rx0, w0 = hd ? 48 : 26;
        int32_t x1 = hd ? 462 : 275, w1 = hd ? 68 : 38;
        int32_t x2 = hd ? 536 : 316, w2 = hd ? 48 : 26;
        int32_t x3 = hd ? 590 : 346, w3 = hd ? 68 : 42;
        int32_t x4 = hd ? 664 : 392, w4 = hd ? 122 : 78;
        char f_lbl[8];
        cv_rrect(x0, ry2, w0, bh, 3, T_BG, T_SURF);
        cv_text_in(x0, ty, w0, &AF_S, "F-", T_TEXT, T_BG);

        str_cpy(f_lbl, "F", 2);
        f_lbl[1] = (char)('1' + frame);
        f_lbl[2] = '/';
        f_lbl[3] = '8';
        f_lbl[4] = 0;
        cv_rrect(x1, ry2, w1, bh, 3, T_BG, T_SURF);
        cv_text_in(x1, ty, w1, &AF_S, f_lbl, T_ACCENT, T_BG);

        cv_rrect(x2, ry2, w2, bh, 3, T_BG, T_SURF);
        cv_text_in(x2, ty, w2, &AF_S, "F+", T_TEXT, T_BG);

        cv_rrect(x3, ry2, w3, bh, 3, st->harm_64 ? T_THEME : T_BG, T_SURF);
        cv_text_in(x3, ty, w3, &AF_S, st->harm_64 ? "64B" : "32B",
                   st->harm_64 ? T_INK : T_TEXT, st->harm_64 ? T_THEME : T_BG);

        cv_rrect(x4, ry2, w4, bh, 3, T_BG, T_SURF);
        cv_frame(x4, ry2, w4, bh, T_RAISE);
        cv_text_in(x4, ty, w4, &AF_S, "AUD->WT", T_ACCENT, T_BG);
    }
}

static void ul_vitalis_draw_480(const track_t *t, uint16_t col)
{
    uint32_t gh = graph_h();
    uint32_t w = 480u;
#ifdef UL_VIEW_H
    if (ul_is_hd())
        w = ul_lay.host_w >= 640u ? ul_lay.host_w : UL_NATIVE_W;
#endif
    int hd = (w >= 640u);
    uint32_t slice_h = CV_MAX / w;
    uint32_t y0 = 0u;
    if (!slice_h) slice_h = 1u;
    while (y0 < gh) {
        uint32_t sh = (gh - y0) > slice_h ? slice_h : (gh - y0);
        cv_begin(w, sh, T_BG);
        cv_oy = -(int32_t)y0;
        cv_rrect(hd ? 6 : 3, 0, (int32_t)w - (hd ? 12 : 6), (int32_t)gh, hd ? 6 : 5, T_SURF, T_BG);
        cv_bg = T_SURF;
        ul_vitalis_draw_480_inner(t, col, (int32_t)gh, w);
        cv_oy = 0;
        cv_blit(0u, graph_y() + y0);
        y0 += sh;
    }
}

static int ul_vitalis_ui_touch(int32_t kind, int32_t rx, int32_t ry, int32_t gw, int32_t gh)
{
    uint32_t ti = song.sel % NTRK;
    ul_vitalis_ui_st_t *st = &ul_vtl_ui[ti];
    int hd = (gw >= 640);
    int32_t pad_x = hd ? 14 : 10;
    int32_t lx1 = hd ? 390 : 232;
    int32_t lw = lx1 - pad_x;
    int32_t rx0 = hd ? 408 : 246;
    int32_t rx1 = hd ? 786 : 470;
    int32_t wave_y0 = hd ? 202 : 127;
    int32_t wave_ybot = hd ? 28 : 18;
    int32_t w_span = lw - (hd ? 8 : 5);
    int32_t px0 = pad_x + (hd ? 4 : 2);
    int32_t hy0 = hd ? 38 : 21;
    int32_t h_res = hd ? 126 : 101;
    if (gw < 400 || gh < 150)
        return 0;

    if (kind == UL_TOUCH_UP || kind == UL_TOUCH_CANCEL) {
        st->drag_zone = VTL_UI_ZONE_NONE;
        st->last_idx = -1;
        return 1;
    }

    if (kind == UL_TOUCH_DOWN) {
        st->drag_zone = VTL_UI_ZONE_NONE;
        st->last_idx = -1;

#ifdef UNLEASHED_UL_V230_UI_PANELS_H
        if (ul_v230_osc_view_touch(ti, rx, ry, gh))
            return 1;
#endif

        /* Row -1: Dual-Osc Layer/Morph/Sub interactive controls */
        {
            int32_t rym1 = gh - (hd ? 120 : 97);
            int32_t bh = hd ? 24 : 19;
            if (ry >= rym1 && ry < rym1 + bh) {
                vtl_trk_cfg_t *cfg = &vtl_trk_cfg[ti];
                if (rx >= rx0 && rx < (hd ? 516 : 312)) {
                    cfg->dual_osc_mode = (uint8_t)((cfg->dual_osc_mode + 1u) % VTL_D2_N);
                    if (cfg->dual_osc_mode != VTL_D2_OFF && cfg->dual_osc_mix == 0u)
                        cfg->dual_osc_mix = 64u;
                    ui.force = 1;
                    return 1;
                }
                if (rx >= (hd ? 522 : 315) && rx < (hd ? 614 : 367)) {
                    uint32_t next_m = ((uint32_t)cfg->dual_osc_mix + 32u) & 127u;
                    cfg->dual_osc_mix = (uint8_t)(next_m == 0u ? 32u : (next_m > 120u ? 127u : next_m));
                    ui.force = 1;
                    return 1;
                }
                if (rx >= (hd ? 620 : 370) && rx < (hd ? 702 : 420)) {
                    static const int8_t SEMI_STEPS[5] = { 0, 7, 12, -12, 24 };
                    uint32_t si, cur = 0u;
                    for (si = 0u; si < 5u; si++) if (cfg->dual_osc_semi == SEMI_STEPS[si]) cur = si;
                    cfg->dual_osc_semi = SEMI_STEPS[(cur + 1u) % 5u];
                    ui.force = 1;
                    return 1;
                }
                if (rx >= (hd ? 708 : 423) && rx < rx1) {
                    cfg->dual_osc_det = (uint8_t)((cfg->dual_osc_det + 32u) % 128u);
                    ui.force = 1;
                    return 1;
                }
            }
        }

#ifdef UNLEASHED_UL_V100_SERUM2_H
        /* Row 0: Dual-Warp (WARP B mode/amt, CUBIC, ORDER A>B/B>A) */
        {
            int32_t ry0 = gh - (hd ? 90 : 75);
            int32_t bh = hd ? 24 : 20;
            if (ry >= ry0 && ry < ry0 + bh) {
                ul_vitalis_dual_t *vd = &ul_vitalis_dual[ti];
                if (rx >= rx0 && rx < (hd ? 522 : 318)) {
                    uint32_t cur_m = vtl_map_warp_b_mode(vd->warp_b_mode);
                    vd->warp_b_mode = (uint8_t)((cur_m + 1u) % VTL_WARP_N);
                    if (vd->warp_b_mode != 0u && vd->warp_b_amt == 0u)
                        vd->warp_b_amt = 50u;
                    ui.force = 1;
                    return 1;
                }
                if (rx >= (hd ? 528 : 321) && rx < (hd ? 616 : 375)) {
                    uint32_t next_a = ((uint32_t)vd->warp_b_amt / 25u + 1u) * 25u;
                    vd->warp_b_amt = (uint8_t)(next_a > 100u ? 0u : next_a);
                    ui.force = 1;
                    return 1;
                }
                if (rx >= (hd ? 622 : 378) && rx < (hd ? 706 : 424)) {
                    vd->smooth_cubic = (uint8_t)!vd->smooth_cubic;
                    ui.force = 1;
                    return 1;
                }
                if (rx >= (hd ? 712 : 427) && rx < rx1) {
                    vd->chain_order = (uint8_t)!vd->chain_order;
                    ui.force = 1;
                    return 1;
                }
            }
        }
#endif
        /* Row 1: Bank Pills (BLT, USR1..USR4) */
        {
            int32_t ry1 = gh - (hd ? 60 : 50);
            int32_t bh = hd ? 24 : 20;
            int32_t step = hd ? 76 : 45;
            int32_t bw = hd ? 72 : 42;
            if (ry >= ry1 && ry < ry1 + bh && rx >= rx0 && rx < rx0 + 5 * step) {
                int32_t idx = (rx - rx0) / step;
                if (idx >= 0 && idx < 5 && (rx - rx0) % step < bw) {
                    if (idx >= 1)
                        st->edit_slot = (uint8_t)(idx - 1);
                    ul_vitalis_set_usr_bank(ti, (uint32_t)idx, 0u);
                    ui.force = 1;
                    return 1;
                }
            }
        }
        /* Row 2: Frame Stepper, 32B/64B, AUD->WT */
        {
            int32_t ry2 = gh - (hd ? 30 : 25);
            int32_t bh = hd ? 24 : 20;
            if (ry >= ry2 && ry < ry2 + bh) {
                if (rx >= rx0 && rx < (hd ? 456 : 272)) {
                    st->edit_frame = (uint8_t)((st->edit_frame + VTL_USR_FRAMES - 1u) % VTL_USR_FRAMES);
                    trk[ti].p[P_E0] = (int16_t)(st->edit_frame * 127u / (VTL_USR_FRAMES - 1u));
                    ui.force = 1;
                    return 1;
                }
                if (rx >= (hd ? 536 : 316) && rx < (hd ? 584 : 342)) {
                    st->edit_frame = (uint8_t)((st->edit_frame + 1u) % VTL_USR_FRAMES);
                    trk[ti].p[P_E0] = (int16_t)(st->edit_frame * 127u / (VTL_USR_FRAMES - 1u));
                    ui.force = 1;
                    return 1;
                }
                if (rx >= (hd ? 590 : 346) && rx < (hd ? 658 : 388)) {
                    st->harm_64 = (uint8_t)!st->harm_64;
                    ui.force = 1;
                    return 1;
                }
                if (rx >= (hd ? 664 : 392) && rx < rx1) {
                    ul_vitalis_ui_audio_to_wt(ti, st->edit_slot, VTL_PCM_BLEND);
                    return 1;
                }
            }
        }
        /* Wave Lines Canvas */
        if (rx >= pad_x && rx < lx1 && ry >= wave_y0 && ry < gh - wave_ybot) {
            int32_t wave_h = gh - wave_y0 - wave_ybot;
            int32_t mid_y = wave_y0 + wave_h / 2;
            int32_t amp_h = (wave_h - (hd ? 12 : 8)) / 2;
            int32_t idx = clamp(((rx - px0) * 255) / (w_span > 0 ? w_span : 1), 0, 255);
            int32_t val = clamp(((mid_y - ry) * 32760) / (amp_h > 0 ? amp_h : 1), -32760, 32760);
            st->drag_zone = VTL_UI_ZONE_WAVE;
            ul_vitalis_ui_paint_wave(ti, idx, val, 0);
            return 1;
        }
        /* Harmonic Editor Canvas */
        if (rx >= rx0 && rx < rx1 && ry >= hy0 && ry < gh - h_res) {
            int32_t hh = gh - hy0 - h_res;
            int32_t hbot = hy0 + hh - (hd ? 8 : 6);
            int32_t hmax = hh - (hd ? 18 : 14);
            int32_t nb = st->harm_64 ? 64 : 32;
            int32_t stride = hd ? (st->harm_64 ? 5 : 11) : (st->harm_64 ? 3 : 6);
            int32_t bx0 = hd ? (st->harm_64 ? 438 : 423) : 262;
            int32_t bar = clamp((rx - bx0) / stride, 0, nb - 1);
            int32_t mag = clamp(((hbot - ry) * 127) / (hmax > 0 ? hmax : 1), 0, 127);
            st->drag_zone = VTL_UI_ZONE_HARM;
            ul_vitalis_ui_paint_harm(ti, bar, mag, 0);
            return 1;
        }
        return 0;
    }

    if (kind == UL_TOUCH_MOVE) {
        if (st->drag_zone == VTL_UI_ZONE_WAVE) {
            int32_t wave_h = gh - wave_y0 - wave_ybot;
            int32_t mid_y = wave_y0 + wave_h / 2;
            int32_t amp_h = (wave_h - (hd ? 12 : 8)) / 2;
            int32_t idx = clamp(((rx - px0) * 255) / (w_span > 0 ? w_span : 1), 0, 255);
            int32_t val = clamp(((mid_y - ry) * 32760) / (amp_h > 0 ? amp_h : 1), -32760, 32760);
            ul_vitalis_ui_paint_wave(ti, idx, val, 1);
            return 1;
        }
        if (st->drag_zone == VTL_UI_ZONE_HARM) {
            int32_t hh = gh - hy0 - h_res;
            int32_t hbot = hy0 + hh - (hd ? 8 : 6);
            int32_t hmax = hh - (hd ? 18 : 14);
            int32_t nb = st->harm_64 ? 64 : 32;
            int32_t stride = hd ? (st->harm_64 ? 5 : 11) : (st->harm_64 ? 3 : 6);
            int32_t bx0 = hd ? (st->harm_64 ? 438 : 423) : 262;
            int32_t bar = clamp((rx - bx0) / stride, 0, nb - 1);
            int32_t mag = clamp(((hbot - ry) * 127) / (hmax > 0 ? hmax : 1), 0, 127);
            ul_vitalis_ui_paint_harm(ti, bar, mag, 1);
            return 1;
        }
    }
    return 0;
}

#endif /* UNLEASHED_UL_VITALIS_UI_C */
