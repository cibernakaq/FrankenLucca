/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #70 ENG_SPECTRA (ENGI_SPECTRA = 70u) Shared Telemetry & 240x241 Dual-Pane Visualizer:
 *   - 32-Partial Spectral Envelope + Inharmonic Stretch Spacing (f_k = f0 * k^(1 + stretch))
 *   - 4-Band Stochastic Residual Contour (SIN vs NOISE) + Onset Transient Spike Meter
 *   - Included both by eng_spectra_sms.c (DSP layer) and by ui_graph.c (480x360 vector UI)
 *
 * Zero heap allocations, zero libm calls (uses dsp_float.h).
 */
#ifndef UNLEASHED_UL_SPECTRA_VIS_H
#define UNLEASHED_UL_SPECTRA_VIS_H

#include <stdint.h>
#include "../dsp_float.h"

#ifndef ENGI_SPECTRA
#define ENGI_SPECTRA 70u
#endif

#define N_SPECTRA_PRESETS 24u
#define UL_SPECTRA_HARM_N 24u
#define UL_SPECTRA_VIS_N  32u

enum {
    SPC_CELLO = 0,
    SPC_FLUTE,
    SPC_BRASS,
    SPC_CHOIR,
    SPC_BELL,
    SPC_GLASS,
    SPC_MODEL_N
};

static const char *const N_SPECTRA_MODEL[SPC_MODEL_N] = {
    "CELLO-SMS", "FLUTE-AIR", "BRASS-FLR", "CHOIR-FRM", "BELL-INH", "GLASS-RES"
};

typedef struct {
    float   part32[UL_SPECTRA_VIS_N]; /* 32 harmonic partial amplitudes [0..1] */
    float   residual_lvl;             /* Stochastic residual level [0..1] */
    float   transient_spike;          /* Sharp physical onset transient spike [0..1] */
    float   stretch_ratio;            /* Inharmonic stretch exponent [0..0.35] */
    float   formant01;                /* Smoothed formant position [0..1] */
    float   odd_even01;               /* Odd/even harmonic balance [0..1] */
    float   smear01;                  /* Phase-dispersion smear [0..1] */
    float   band4[4];                 /* 4-band stochastic residual contour [0..1] */
    uint8_t model;
    uint8_t active;
} ul_spectra_vis_t;

#ifndef UL_VIS_NTRK
#ifdef NTRK
#define UL_VIS_NTRK NTRK
#elif !defined(__PI32V2__)
#define UL_VIS_NTRK 8u
#else
#define UL_VIS_NTRK 4u
#endif
#endif
static ul_spectra_vis_t ul_spectra_vis[UL_VIS_NTRK] __attribute__((section(".pool")));

#endif /* UNLEASHED_UL_SPECTRA_VIS_H */

/* ============================================================================
 * 240x241 Vector Spectral Visualizer (enabled inside ui_graph.c when T_SURF set)
 * ============================================================================ */
#if defined(T_SURF) && !defined(UNLEASHED_UL_SPECTRA_UI_H)
#define UNLEASHED_UL_SPECTRA_UI_H

static void ul_spectra_draw_240(const track_t *t, uint16_t col, int32_t gh)
{
    uint32_t ti = trk_index(t) % UL_VIS_NTRK;
    const ul_spectra_vis_t *sv = &ul_spectra_vis[ti];
    uint32_t model = (uint32_t)clamp(t->p[P_E0], 0, SPC_MODEL_N - 1);
    float form01 = sv->active ? fm_clampf(sv->formant01, 0.0f, 1.0f)
                              : ((float)clamp(t->p[P_E1], 0, 127) / 127.0f);
    float str_par = (float)clamp(t->p[P_E2], 0, 127) / 127.0f;
    float stretch = sv->active ? fm_clampf(sv->stretch_ratio, 0.0f, 0.40f)
                               : (0.35f * (str_par * str_par * 0.72f + str_par * 0.28f));
    float odd_evn = sv->active ? fm_clampf(sv->odd_even01, 0.0f, 1.0f)
                               : ((float)clamp(t->p[P_E3], 0, 127) / 127.0f);
    float smear01 = sv->active ? fm_clampf(sv->smear01, 0.0f, 1.0f)
                               : ((float)clamp(t->p[P_E4], 0, 127) / 127.0f);
    float res_lvl = sv->active ? fm_clampf(sv->residual_lvl, 0.0f, 1.0f)
                               : ((float)clamp(t->p[P_E5], 0, 127) / 127.0f);
    float trn_spk = sv->active ? fm_clampf(sv->transient_spike, 0.0f, 1.0f)
                               : ((float)clamp(t->p[P_E6], 0, 127) / 127.0f) * 0.55f;

    int32_t sy = 24;
    int32_t sh = gh >= 165 ? (gh - 92) : (gh >= 90 ? (gh - 42) : (gh - 28));
    if (sh < 30) sh = 30;
    int32_t base_y = sy + sh - 8;
    int32_t plot_h = sh - 20;
    if (plot_h < 16) plot_h = 16;
    int32_t plot_x0 = 16;
    int32_t plot_w = 208;

    float part_lvl[UL_SPECTRA_VIS_N];
    int32_t env_x[UL_SPECTRA_VIS_N];
    int32_t env_y[UL_SPECTRA_VIS_N];
    uint32_t k;
    char b[36];

    cv_text_on(12, 5, &AF_S, "SPECTRA SMS", T_THEME, T_SURF);
    cv_text_r(228, 5, &AF_S, N_SPECTRA_MODEL[model], T_ACCENT, T_SURF);
    cv_rect(10, 19, 220, 1, T_RAISE);

    cv_rrect(10, sy, 220, sh, 4, T_BG, T_SURF);
    cv_rect(plot_x0, base_y, plot_w, 1, T_RAISE);

    /* Harmonic reference grid marks (1, 2, 4, 8, 16, 32) to highlight stretch displacement */
    {
        static const uint8_t REF_H[6] = { 1, 2, 4, 8, 16, 32 };
        for (k = 0u; k < 6u; k++) {
            float u_ref = fm_log2f((float)REF_H[k]) / 5.0f;
            int32_t gx = plot_x0 + (int32_t)(u_ref * (float)(plot_w - 6)) + 2;
            cv_rect(gx, sy + 14, 1, base_y - (sy + 14), ux_mix(T_BG, T_RAISE, 65));
        }
    }

    /* Evaluate 32 partial amplitudes + stretch-mapped X positions */
    {
        float bal = (odd_evn - 0.5f) * 2.0f;
        float fc = 0.8f + form01 * 5.2f;
        float fw = 0.85f + 0.70f * form01;
        float max_log = 5.0f * (1.0f + 0.35f * (stretch / 0.35f));
        if (max_log < 5.0f) max_log = 5.0f;

        for (k = 0u; k < UL_SPECTRA_VIS_N; k++) {
            float kf = (float)(k + 1u);
            float ratio = (stretch < 1e-4f) ? kf : fm_powf(kf, 1.0f + stretch);
            float log_r = fm_log2f(ratio);
            float x_norm = fm_clampf(log_r / 5.6f, 0.0f, 1.0f);
            float amp;
            if (sv->active) {
                amp = fm_clampf(sv->part32[k], 0.0f, 1.0f);
            } else {
                float d = (log_r - (fc * 0.65f)) / fw;
                float roll = 1.0f / fm_powf(kf, 0.62f + 0.25f * (1.0f - form01));
                float oe = (k == 0u) ? 1.0f
                         : (((k & 1u) == 0u)
                            ? ((bal >= 0.0f) ? (1.0f + 0.55f * bal) : (1.0f + 0.82f * bal))
                            : ((bal <= 0.0f) ? (1.0f - 0.55f * bal) : (1.0f - 0.85f * bal)));
                amp = fm_clampf(roll * (0.28f + 0.75f * fm_expf(-0.95f * d * d)) * oe, 0.02f, 1.0f);
            }
            part_lvl[k] = amp;
            env_x[k] = clamp(plot_x0 + 2 + (int32_t)(x_norm * (float)(plot_w - 6)), plot_x0 + 2, plot_x0 + plot_w - 4);
            env_y[k] = clamp(base_y - 2 - (int32_t)(amp * (float)(plot_h - 4)), sy + 14, base_y - 2);
        }
    }

    /* Draw 32 partial stems (odd = col, even = T_THEME mix, peak = T_ACCENT) */
    {
        uint16_t even_c = ux_mix(col, T_THEME, 52);
        for (k = 0u; k < UL_SPECTRA_VIS_N; k++) {
            int32_t bh = base_y - env_y[k];
            if (bh < 2) bh = 2;
            uint16_t bc = (part_lvl[k] > 0.78f) ? T_ACCENT : (((k & 1u) == 0u) ? col : even_c);
            int32_t bw = (k < 6u) ? 3 : 2;
            cv_rect(env_x[k] - (bw >> 1), base_y - bh, bw, bh, bc);
        }
        /* Spectral envelope contour connecting all 32 partials */
        for (k = 1u; k < UL_SPECTRA_VIS_N; k++)
            cv_line_t(env_x[k - 1u], env_y[k - 1u], env_x[k], env_y[k], T_THEME, 2);
    }

    /* Overlay 4-band Stochastic Residual Contour (SIN vs NOISE) */
    {
        float b4[4];
        int32_t rx_p[5], ry_p[5];
        uint16_t nz_col = ux_mix(T_OK, T_ACCENT, 35);
        for (k = 0u; k < 4u; k++) {
            if (sv->active) {
                b4[k] = fm_clampf(sv->band4[k], 0.0f, 1.0f);
            } else {
                float tilt = (k == 0u) ? 0.55f : (k == 1u ? 0.78f : (k == 2u ? 0.92f : 0.70f));
                b4[k] = fm_clampf(res_lvl * tilt * (0.65f + 0.35f * form01 + 0.20f * smear01), 0.02f, 1.0f);
            }
        }
        for (k = 0u; k < 5u; k++) {
            float lvl = (k == 0u) ? b4[0] * 0.85f
                      : (k == 4u ? b4[3] * 0.80f : 0.5f * (b4[k - 1u] + b4[k]));
            rx_p[k] = plot_x0 + 2 + (int32_t)k * (plot_w - 5) / 4;
            ry_p[k] = clamp(base_y - 2 - (int32_t)(lvl * (float)(plot_h - 6)), sy + 16, base_y - 2);
        }
        for (k = 1u; k < 5u; k++) {
            cv_line_t(rx_p[k - 1u], ry_p[k - 1u], rx_p[k], ry_p[k], nz_col, 2);
            cv_rrect(rx_p[k] - 2, ry_p[k] - 2, 5, 5, 2, nz_col, T_BG);
        }
        cv_rrect(rx_p[0] - 2, ry_p[0] - 2, 5, 5, 2, nz_col, T_BG);
    }

    /* Top corner tags inside spectral box */
    {
        int32_t str_pct = (int32_t)(stretch * 100.0f + 0.5f);
        cv_text_on(15, sy + 3, &AF_S, "32-PARTIAL ENV", T_MID, T_BG);
        str_cpy(b, "STR +", sizeof b);
        fmt_int(b + 5, str_pct);
        str_cpy(b + str_len(b), "%", 2);
        cv_text_r(225, sy + 3, &AF_S, b, stretch > 0.02f ? T_ACCENT : T_MID, T_BG);
    }

    /* Lower dual-pane telemetry bars when full graph height is available */
    if (gh >= 165) {
        int32_t ry1 = sy + sh + 6;
        int32_t ry2 = ry1 + 24;
        int32_t sin_pct = clamp((int32_t)((1.0f - res_lvl * 0.65f) * 100.0f + 0.5f), 15, 100);
        int32_t nz_pct = clamp((int32_t)(res_lvl * 100.0f + 0.5f), 0, 100);
        int32_t bar_w = 114;
        int32_t nz_w = clamp((int32_t)(res_lvl * (float)bar_w), 2, bar_w);
        int32_t sin_w = bar_w - nz_w;
        int32_t trn_w = clamp((int32_t)(trn_spk * 84.0f), 2, 84);
        int32_t str_w = clamp((int32_t)((stretch / 0.35f) * 62.0f), 2, 62);
        uint16_t nz_col = ux_mix(T_OK, T_ACCENT, 35);

        /* Row 1: SIN vs NOISE balance bar */
        cv_rrect(10, ry1, 220, 20, 3, T_BG, T_SURF);
        cv_text_on(15, ry1 + 4, &AF_S, "SIN", col, T_BG);
        cv_rrect(44, ry1 + 6, bar_w, 8, 2, T_RAISE, T_BG);
        if (sin_w > 2)
            cv_rrect(44, ry1 + 6, sin_w, 8, 2, col, T_RAISE);
        if (nz_w > 2)
            cv_rrect(44 + sin_w, ry1 + 6, nz_w, 8, 2, nz_col, T_RAISE);
        str_cpy(b, "NZ:", sizeof b);
        fmt_int(b + 3, nz_pct);
        str_cpy(b + str_len(b), "%", 2);
        cv_text_r(225, ry1 + 4, &AF_S, b, nz_col, T_BG);
        (void)sin_pct;

        /* Row 2: TRANSIENT spike + INHARMONIC stretch */
        if (ry2 + 20 <= gh - 18) {
            cv_rrect(10, ry2, 220, 20, 3, T_BG, T_SURF);
            cv_text_on(15, ry2 + 4, &AF_S, "TRN", T_MID, T_BG);
            cv_rrect(42, ry2 + 6, 86, 8, 2, T_RAISE, T_BG);
            cv_rrect(43, ry2 + 7, trn_w, 6, 1, trn_spk > 0.35f ? T_ACCENT : T_THEME, T_RAISE);
            cv_text_on(134, ry2 + 4, &AF_S, "INH", T_MID, T_BG);
            cv_rrect(160, ry2 + 6, 64, 8, 2, T_RAISE, T_BG);
            cv_rrect(161, ry2 + 7, str_w, 6, 1, stretch > 0.04f ? T_ACCENT : col, T_RAISE);
        }
    }

    if (gh >= 90) {
        str_cpy(b, "FRM:", sizeof b);
        fmt_int(b + 4, (int32_t)(form01 * 100.0f + 0.5f));
        str_cpy(b + str_len(b), "%  ODD:", sizeof b - str_len(b));
        fmt_int(b + str_len(b), (int32_t)(odd_evn * 100.0f + 0.5f));
        str_cpy(b + str_len(b), "%", sizeof b - str_len(b));
        cv_text_on(12, gh - 15, &AF_S, b, T_MID, T_SURF);
        cv_text_r(228, gh - 15, &AF_S, sv->active ? "LIVE" : "IDLE", sv->active ? T_OK : T_DIM, T_SURF);
    }
}

#endif /* T_SURF && !UNLEASHED_UL_SPECTRA_UI_H */
