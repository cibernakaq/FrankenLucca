/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Lote 5C: #7 WHEEL (ENG_WHEEL_UL) — OrganVave B3 Upgrades
 * Wraps upstream firmware/engines/src/eng_wheel.c without modifying the
 * Felucca-Engines submodule:
 *   - 32 curated B3 registrations & 32 B3 presets (UL_OV_B3_PRESETS)
 *   - 9-drawbar Q15 gain table (UL_OV_B3_LV_Q15)
 *   - Multi-contact key-click transient (ul_ov_b3_click_t)
 *   - 9-stage Scanner Chorus/Vibrato V1..V3, C1..C3 (ul_ov_b3_cv_t)
 *   - Dual-rotor Leslie Horn/Drum crossover + stereo Doppler/AM (ul_ov_b3_leslie_t)
 */
#ifndef UNLEASHED_UL_WHEEL_B3_C
#define UNLEASHED_UL_WHEEL_B3_C

#include "ul_guru_b3_ext.h"

static int32_t wheel_b3_side[NPART][CTL];
static uint8_t wheel_b3_sd[NPART];

static ul_ov_b3_click_t wheel_b3_click[NPART][NVOICE];
static ul_ov_b3_cv_t    wheel_b3_cv[NPART];
static ul_ov_b3_leslie_t wheel_b3_leslie[NPART];
static uint8_t          wheel_b3_init[NPART];
static int32_t          wheel_b3_rwet[NPART];
static fm_adaa2_t       wheel_b3_drv_adaa[NPART][NVOICE];
static dsp_hiir_2x_t    wheel_b3_hiir_up[NPART][NVOICE];
static dsp_hiir_2x_t    wheel_b3_hiir_dn[NPART][NVOICE];
static uint16_t         wheel_b3_fade_pos[NPART][NVOICE];
static uint16_t         wheel_b3_fade_len[NPART][NVOICE];
static uint16_t         wheel_b3_perc_pos[NPART][NVOICE];
static uint16_t         wheel_b3_perc_len[NPART][NVOICE];
static int32_t          wheel_b3_perc_start[NPART][NVOICE];

/* Cubic Hermite4 Scanner Chorus/Vibrato (replaces linear delay read in ul_guru_b3_ext.h) */
static inline float wheel_cv_tick_h4(ul_ov_b3_cv_t *cv, float in, uint32_t mode, float fs_hz)
{
    static const float DEPTH_SMP[UL_B3_CV_N] = { 0.0f, 3.2f, 3.2f, 6.4f, 6.4f, 10.5f, 10.5f };
    static const float WET_MIX[UL_B3_CV_N]   = { 0.0f, 1.0f, 0.50f, 1.0f, 0.50f, 1.0f, 0.50f };
    uint32_t m = mode % UL_B3_CV_N;
    uint32_t mask = UL_OV_B3_CV_DLEN - 1u;
    cv->line[cv->w & mask] = in;
    if (m == UL_B3_CV_OFF) {
        cv->w++;
        return in;
    }
    float fs = (fs_hz > 1000.0f) ? fs_hz : 44100.0f;
    uint32_t inc = (uint32_t)(6.90f / fs * 4294967296.0f);
    cv->ph += inc;
    float lfo = 0.5f + 0.5f * fm_sin_turns((float)cv->ph * (1.0f / 4294967296.0f));
    float d = 4.0f + lfo * DEPTH_SMP[m];
    uint32_t di = (uint32_t)d;
    float df = d - (float)di;
    float s0 = cv->line[(cv->w - di + 1u) & mask];
    float s1 = cv->line[(cv->w - di)      & mask];
    float s2 = cv->line[(cv->w - di - 1u) & mask];
    float s3 = cv->line[(cv->w - di - 2u) & mask];
    float vib = fm_hermite4(df, s0, s1, s2, s3);
    cv->w++;
    float w = WET_MIX[m];
    return fm_flush(in * (1.0f - w) + vib * w);
}

static inline float wheel_leslie_rd_h4(const float *buf, uint32_t w, float d)
{
    uint32_t mask = UL_OV_B3_LESLIE_DLEN - 1u;
    uint32_t di = (uint32_t)d;
    float df = d - (float)di;
    return fm_hermite4(df,
                       buf[(w - di + 1u) & mask],
                       buf[(w - di)      & mask],
                       buf[(w - di - 1u) & mask],
                       buf[(w - di - 2u) & mask]);
}

/* Cubic Hermite4 Dual-Rotor Leslie Horn & Drum Stereo Simulator */
static inline void wheel_leslie_tick_h4(ul_ov_b3_leslie_t *ls, float in, uint32_t speed, float fs_hz,
                                        float *out_l, float *out_r)
{
    static const float HORN_TGT[3] = { 0.0f, 0.80f, 6.70f };
    static const float DRUM_TGT[3] = { 0.0f, 0.70f, 5.80f };
    float fs = (fs_hz > 1000.0f) ? fs_hz : 44100.0f;
    uint32_t sp = speed % 3u;
    float g_xo = 1.0f - fm_expf(-FM_TWO_PI * 800.0f / fs);
    ls->xover_lp = fm_flush(ls->xover_lp + g_xo * (in - ls->xover_lp));
    float low  = ls->xover_lp;
    float high = in - low;
    uint32_t mask = UL_OV_B3_LESLIE_DLEN - 1u;
    ls->horn_line[ls->w & mask] = high;
    ls->drum_line[ls->w & mask] = low;
    ls->horn_hz += (HORN_TGT[sp] - ls->horn_hz) * (1.0f / (0.90f * fs));
    ls->drum_hz += (DRUM_TGT[sp] - ls->drum_hz) * (1.0f / (3.20f * fs));
    ls->horn_ph += ls->horn_hz / fs;
    if (ls->horn_ph >= 1.0f) ls->horn_ph -= 1.0f;
    ls->drum_ph += ls->drum_hz / fs;
    if (ls->drum_ph >= 1.0f) ls->drum_ph -= 1.0f;
    float hs_l = fm_sin_turns(ls->horn_ph);
    float hs_r = fm_sin_turns(ls->horn_ph + 0.25f);
    float ds_l = fm_sin_turns(ls->drum_ph);
    float ds_r = fm_sin_turns(ls->drum_ph + 0.25f);
    float h_l = wheel_leslie_rd_h4(ls->horn_line, ls->w, 16.0f + 9.5f * hs_l) * (0.76f + 0.24f * hs_l);
    float h_r = wheel_leslie_rd_h4(ls->horn_line, ls->w, 16.0f + 9.5f * hs_r) * (0.76f + 0.24f * hs_r);
    float d_l = wheel_leslie_rd_h4(ls->drum_line, ls->w, 12.0f + 5.0f * ds_l) * (0.86f + 0.14f * ds_l);
    float d_r = wheel_leslie_rd_h4(ls->drum_line, ls->w, 12.0f + 5.0f * ds_r) * (0.86f + 0.14f * ds_r);
    ls->w++;
    *out_l = fm_flush(h_l + d_l);
    *out_r = fm_flush(h_r + d_r);
}

static inline int32_t wheel_ul_level(const int16_t *p, uint32_t k)
{
    int32_t d = (int32_t)ul_ov_b3_reg_digit((uint32_t)p[P_E0], k);
    d += k < 2u ? p[P_E1] : k < 4u ? p[P_E2] : p[P_E3];
    return clamp(d, 0, 8);
}

static void wheel_ul_ensure_part(uint32_t p_idx)
{
    if (!wheel_b3_init[p_idx]) {
        uint32_t vi;
        ul_ov_b3_cv_reset(&wheel_b3_cv[p_idx]);
        ul_ov_b3_leslie_reset(&wheel_b3_leslie[p_idx]);
        wheel_b3_rwet[p_idx] = 0;
        for (vi = 0u; vi < NVOICE; vi++) {
            fm_adaa2_init(&wheel_b3_drv_adaa[p_idx][vi]);
            dsp_hiir_2x_init(&wheel_b3_hiir_up[p_idx][vi]);
            dsp_hiir_2x_init(&wheel_b3_hiir_dn[p_idx][vi]);
            wheel_b3_click[p_idx][vi].env = 0.0f;
            wheel_b3_click[p_idx][vi].ramp = 0.0f;
            wheel_b3_click[p_idx][vi].hp_z = 0.0f;
            wheel_b3_click[p_idx][vi].bp_z1 = 0.0f;
            wheel_b3_click[p_idx][vi].bp_z2 = 0.0f;
            wheel_b3_click[p_idx][vi].rng = 0u;
            wheel_b3_fade_pos[p_idx][vi] = 0u;
            wheel_b3_fade_len[p_idx][vi] = 0u;
            wheel_b3_perc_pos[p_idx][vi] = 0u;
            wheel_b3_perc_len[p_idx][vi] = 0u;
            wheel_b3_perc_start[p_idx][vi] = 0;
        }
        wheel_b3_init[p_idx] = 1u;
    }
}

static void wheel_ul_block(track_t *t)
{
    uint32_t p_idx = drw_part(t);
    drw_trk_t *T = &drw_t[p_idx];
    const int16_t *p = t->p;
    uint32_t k, perc = (uint32_t)p[P_E4] % 7u, rot = (uint32_t)p[P_E7] % 3u;
    int32_t s = 0, lv[DRW_NP];
    uint32_t norm;

    wheel_ul_ensure_part(p_idx);
    for (k = 0; k < DRW_NP; k++) {
        lv[k] = (perc && k == DRW_NP - 1u) ? 0 : (int32_t)UL_OV_B3_LV_Q15[wheel_ul_level(p, k)];
        s += lv[k];
    }
    norm = (uint32_t)(2u * 39322u * 32768u) / (uint32_t)(s + 49152);
    if (perc == 1u || perc == 2u || perc == 5u || perc == 6u)
        norm = (norm * 23170u) >> 15;
    for (k = 0; k < DRW_NP; k++)
        T->g[k] = (int32_t)(((uint32_t)lv[k] * norm) >> 15);
    T->pk = perc ? (int32_t)(3u + ((perc - 1u) & 1u)) : DRW_NP;
    T->plev = (perc == 3u || perc == 4u) ? 12000 : 24000;
    T->pdec = perc >= 5u ? FE_WHEEL_PDEC_SLOW : FE_WHEEL_PDEC_FAST;
    T->clk = p[P_E5] * 180;
    if (p[P_E6]) {
        T->dg = 256 + p[P_E6] * 6;
        T->dcomp = (6 * 256 * 256) / (512 + T->dg);
    } else {
        T->dg = 0;
    }
    wheel_b3_rwet[p_idx] += ((rot ? 32767 : 0) - wheel_b3_rwet[p_idx]) >> (5 + FE_OCT);
    T->rwet = wheel_b3_rwet[p_idx];
}

static void wheel_ul_note_on(track_t *t, voice_t *v)
{
    uint32_t p_idx = drw_part(t);
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE, k, held = 0u;
    drw_vc_t *V = &drw_v[p_idx][vi];
    float clk_amp;
    int32_t prev_perc;

    wheel_ul_ensure_part(p_idx);
    for (k = 0; k < NVOICE; k++)
        if (&t->v[k] != v && t->v[k].active && t->v[k].gate && t->v[k].stage != 4u)
            held = 1u;
    if (!V->init) {
        for (k = 0; k < DRW_NP; k++)
            V->ph[k] = (k * 0x9E3779B9u) ^ (vi * 0x7F4A7C15u);
        V->nz = 0x13579BDF + (int32_t)vi;
        V->init = 1;
    }
    prev_perc = V->perc;
    V->perc = held ? 0 : 32767;
    wheel_b3_perc_start[p_idx][vi] = (v->env_out > 0) ? prev_perc : 0;
    wheel_b3_perc_pos[p_idx][vi] = 0u;
    wheel_b3_perc_len[p_idx][vi] = (!held || prev_perc > 0) ? (uint16_t)((FS * 20u + 5000u) / 10000u) : 0u;
    if (t->p[P_ATK] == 0 && v->env_out == 0) {
        wheel_b3_fade_pos[p_idx][vi] = 0u;
        wheel_b3_fade_len[p_idx][vi] = (uint16_t)((FS * 15u + 5000u) / 10000u);
    } else if (v->env_out == 0) {
        wheel_b3_fade_pos[p_idx][vi] = 0u;
        wheel_b3_fade_len[p_idx][vi] = 0u;
    }
    V->clk = 0;
    V->hp = 0;
    V->gate = 1;
    clk_amp = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    ul_ov_b3_click_trig(&wheel_b3_click[p_idx][vi], clk_amp,
                        0xB307C11Cu ^ (vi * 0x9E3779B9u) ^ (v->age * 2654435761u));
}

static void wheel_ul_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t p_idx = drw_part(t);
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    const drw_trk_t *T = &drw_t[p_idx];
    drw_vc_t *V = &drw_v[p_idx][vi];
    ul_ov_b3_click_t *clk = &wheel_b3_click[p_idx][vi];
    int32_t acc[CTL], perc1, perc_eff;
    uint32_t i, k;
    float clk_scale;

    if (n > CTL)
        n = CTL;
    for (i = 0; i < n; i++)
        acc[i] = 0;
    perc1 = (int32_t)(((uint32_t)V->perc * T->pdec) >> 16);
    perc_eff = perc1;
    if (wheel_b3_perc_pos[p_idx][vi] < wheel_b3_perc_len[p_idx][vi]) {
        uint32_t ppos = (uint32_t)wheel_b3_perc_pos[p_idx][vi] + n;
        uint32_t plen = (uint32_t)wheel_b3_perc_len[p_idx][vi];
        int32_t pstart = wheel_b3_perc_start[p_idx][vi];
        if (ppos > plen) ppos = plen;
        perc_eff = pstart + (int32_t)(((int64_t)(perc1 - pstart) * (int64_t)ppos) / (int64_t)plen);
        wheel_b3_perc_pos[p_idx][vi] = (uint16_t)ppos;
    }
    for (k = 0; k < DRW_NP; k++) {
        uint32_t x = m->inc, inc, ph = V->ph[k];
        int32_t g1 = T->g[k], g0 = V->gp[k];
        if ((int32_t)k == T->pk)
            g1 += mulq15(T->plev, perc_eff);
        while (x > DRW_FOLD_LIM[k])
            x >>= 1;
        inc = drw_ratio(k, x);
        V->gp[k] = g1;
        if (!g0 && !g1) {
            V->ph[k] = ph + inc * n;
            continue;
        }
        if (g0 == g1) {
            for (i = 0; i < n; i++) {
                ph += inc;
                acc[i] += (sine_i(ph) * g1) >> 15;
            }
        } else {
            int32_t gq = g0 << 5, dg = g1 - g0;
            for (i = 0; i < n; i++) {
                ph += inc;
                gq += dg;
                acc[i] += (sine_i(ph) * (gq >> 5)) >> 15;
            }
        }
        V->ph[k] = ph;
    }
    V->perc = perc1;

    if (wheel_b3_fade_pos[p_idx][vi] < wheel_b3_fade_len[p_idx][vi]) {
        uint32_t fpos = wheel_b3_fade_pos[p_idx][vi];
        uint32_t flen = wheel_b3_fade_len[p_idx][vi];
        for (i = 0; i < n; i++) {
            if (fpos < flen) {
                acc[i] = (int32_t)(((int64_t)acc[i] * (int64_t)fpos) / (int64_t)flen);
                fpos++;
            }
        }
        wheel_b3_fade_pos[p_idx][vi] = (uint16_t)fpos;
    }

    if (V->gate && !v->gate) {
        V->gate = 0;
        clk_scale = (float)clamp(t->p[P_E5], 0, 127) * (0.15f / 127.0f);
        ul_ov_b3_click_trig(clk, clk_scale, 0xB307C11Cu ^ (vi * 0x7F4A7C15u));
    }
    if (clk->env > 1e-4f) {
        for (i = 0; i < n; i++) {
            float cy = ul_ov_b3_click_tick(clk, (float)FS);
            acc[i] += (int32_t)(cy * 17500.0f);
        }
    }
    if (T->dg) {
        float dg_f = (float)T->dg * (1.0f / 256.0f);
        float dcomp_f = (float)T->dcomp * (1.0f / 256.0f);
        fm_adaa2_t *adaa = &wheel_b3_drv_adaa[p_idx][vi];
        dsp_hiir_2x_t *hup = &wheel_b3_hiir_up[p_idx][vi];
        dsp_hiir_2x_t *hdn = &wheel_b3_hiir_dn[p_idx][vi];
        for (i = 0; i < n; i++) {
            float u0, u1;
            dsp_hiir_2x_up(hup, (float)acc[i] * (1.0f / 32768.0f) * dg_f, &u0, &u1);
            u0 = fm_tanh_adaa2(u0, adaa);
            u1 = fm_tanh_adaa2(u1, adaa);
            acc[i] = (int32_t)(dsp_hiir_2x_down(hdn, u0, u1) * 32768.0f * dcomp_f);
        }
    }
    for (i = 0; i < n; i++)
        out[i] += shl(voice_amp(acc[i] >> 1, m, i), 1);
}

static uint32_t wheel_ul_post(track_t *t, int32_t *out, uint32_t n)
{
    uint32_t p_idx = drw_part(t), i;
    uint32_t rot = (uint32_t)t->p[P_E7] % 3u;
    uint32_t cv_mode = UL_B3_CV_OFF;
    float rwet_f;
    int any = 0;

    wheel_ul_ensure_part(p_idx);
    wheel_b3_sd[p_idx] = 0u;
    if (n == 0u || n > CTL)
        return 0u;

    if (t->p[P_FTYPE] == 1)
        cv_mode = UL_B3_CV_C2;
    else if (t->p[P_FTYPE] == 2)
        cv_mode = UL_B3_CV_C3;
    else if (t->p[P_CHOR] > 0)
        cv_mode = 1u + ((uint32_t)clamp(t->p[P_CHOR], 1, 127) * (UL_B3_CV_N - 2u)) / 127u;

    for (i = 0; i < n; i++) {
        if (out[i] != 0) {
            any = 1;
            break;
        }
    }
    if (!any && wheel_b3_rwet[p_idx] == 0)
        return 0u;

    rwet_f = (float)wheel_b3_rwet[p_idx] * (1.0f / 32768.0f);
    for (i = 0; i < n; i++) {
        float x = (float)out[i] * (1.0f / 32768.0f);
        float cv_out = wheel_cv_tick_h4(&wheel_b3_cv[p_idx], x, cv_mode, (float)FS);
        float ls_l = cv_out, ls_r = cv_out;
        wheel_leslie_tick_h4(&wheel_b3_leslie[p_idx], cv_out, rot, (float)FS, &ls_l, &ls_r);
        float mid = cv_out + rwet_f * (0.5f * (ls_l + ls_r) - cv_out);
        float side = rwet_f * (0.5f * (ls_l - ls_r));
        out[i] = (int32_t)(fm_flush(mid) * 32768.0f);
        wheel_b3_side[p_idx][i] = (int32_t)(fm_flush(side) * 32768.0f);
    }
    if (wheel_b3_rwet[p_idx] > 0)
        wheel_b3_sd[p_idx] = 1u;
    return 0u;
}

static const engine_t ENG_WHEEL_UL = {
    .name = "TONEWHEEL",
    .page_title = {"BARS", "TONE"},
    .edit = {
        {"REG", F_ENUM, 0, UL_OV_B3_NPRESETS - 1, 0, N_UL_OV_B3_REG, 0},
        {"SUB", F_INT, -8, 8, 0, 0, 0},
        {"BODY", F_INT, -8, 8, 0, 0, 0},
        {"TOP", F_INT, -8, 8, 0, 0, 0},
        {"PERC", F_ENUM, 0, 6, 0, N_DRW_PERC, 0},
        {"CLICK", F_PCT, 0, 127, 40, 0, 0},
        {"DRV", F_PCT, 0, 127, 0, 0, 0},
        {"ROTR", F_ENUM, 0, 2, 1, N_DRW_ROTR, 0},
    },
    .presets = UL_OV_B3_PRESETS,
    .npresets = NELEM(UL_OV_B3_PRESETS),
    .note_on = wheel_ul_note_on,
    .render = wheel_ul_render,
    .knob = {P_E0, P_E4, P_E6, P_E7},
    .block = wheel_ul_block,
    .post = wheel_ul_post,
};

#endif /* UNLEASHED_UL_WHEEL_B3_C */
