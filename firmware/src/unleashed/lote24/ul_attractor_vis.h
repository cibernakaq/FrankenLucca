/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #69 ATTRACTOR (ENG_ATTRACTOR, ENGI_ATTRACTOR = 69u) Shared Telemetry & 240px Visualizer:
 *   - 6 Chaotic ODE & Cellular Synthesis Systems:
 *       0: LORENZ   (RK2 pitch-normalized Lorenz butterfly + tanh energy trap)
 *       1: CHUA     (Chua double-scroll circuit diode nonlinearity)
 *       2: ROSSLER  (Rossler spiral-fold chaos)
 *       3: HALVOR   (Halvorsen cyclically symmetric 3-axis attractor)
 *       4: CA-R110  (1D Elementary Cellular Automata Rule 30 / 110 wavetable-step osc)
 *       5: GRAY-RD  (1D Gray-Scott reaction-diffusion driving 16 complex-phasor harmonics)
 *   - Live telemetry buffer ul_attractor_vis[4] (32 orbit points + 16-bit CA row + system ID)
 *   - ul_attractor_draw_240(): renders Phase-Space XZ Glow Trail + Bifurcating Head
 *     or Cellular Lattice Grid + system parameters (SYSTEM, CHAOS, COUPLE, BIFURC, DAMP).
 */
#ifndef UNLEASHED_UL_ATTRACTOR_VIS_H
#define UNLEASHED_UL_ATTRACTOR_VIS_H

#include <stdint.h>
#include "../dsp_float.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef ENGI_ATTRACTOR
#define ENGI_ATTRACTOR 69u
#endif

#define N_ATTRACTOR_PRESETS 24u

enum {
    ATT_LORENZ = 0,
    ATT_CHUA,
    ATT_ROSSLER,
    ATT_HALVOR,
    ATT_CA_R110,
    ATT_GRAY_RD,
    ATT_SYS_N
};

static const char *const N_ATTRACTOR_SYSTEM[ATT_SYS_N] = {
    "LORENZ", "CHUA", "ROSSLER", "HALVOR", "CA-R110", "GRAY-RD"
};

#define UL_ATTRACTOR_ORBIT_N 32u
#define UL_ATTRACTOR_CA_ROWS 8u

typedef struct {
    float    ox[UL_ATTRACTOR_ORBIT_N];       /* 32 recent 2D projected orbit X coords in [-1, 1] */
    float    oy[UL_ATTRACTOR_ORBIT_N];       /* 32 recent 2D projected orbit Z/Y coords in [-1, 1] */
    uint16_t ca_row;                         /* Latest 16-bit cellular automata state row */
    uint16_t ca_hist[UL_ATTRACTOR_CA_ROWS];  /* Recent 8 cellular lattice generations */
    float    rd_u[16];                       /* 16-cell Gray-Scott activator profile [0, 1] */
    float    bifurc;                         /* Live bifurcation intensity [0, 1] */
    uint8_t  head;                           /* Orbit ring-buffer head index [0, 31] */
    uint8_t  system;                         /* Active system ID [0, 5] */
    uint8_t  active;                         /* 1 = live voice telemetry active */
    uint8_t  rsv;
} ul_attractor_vis_t;

#ifndef UL_VIS_NTRK
#ifdef NTRK
#define UL_VIS_NTRK NTRK
#elif !defined(__PI32V2__)
#define UL_VIS_NTRK 8u
#else
#define UL_VIS_NTRK 4u
#endif
#endif
static ul_attractor_vis_t ul_attractor_vis[UL_VIS_NTRK] __attribute__((section(".pool")));

#ifdef __cplusplus
}
#endif

#endif /* UNLEASHED_UL_ATTRACTOR_VIS_H */

/* ============================================================================
 * 240px Vector Phase-Space & Cellular Lattice Visualizer (enabled in ui_graph.c)
 * ============================================================================ */
#if defined(T_SURF) && !defined(UNLEASHED_UL_ATTRACTOR_VIS_UI_H)
#define UNLEASHED_UL_ATTRACTOR_VIS_UI_H

static void ul_att_disc(int32_t cx, int32_t cy, int32_t r, uint16_t fill, uint16_t under)
{
    int32_t dy;
    if (r <= 0) {
        cv_pset(cx, cy, fill);
        return;
    }
    if (r <= 6) {
        cv_rrect(cx - r, cy - r, 2 * r + 1, 2 * r + 1, -r, fill, under);
        return;
    }
    for (dy = -r; dy <= r; dy++) {
        int32_t dx = (int32_t)fm_sqrtf((float)(r * r - dy * dy) + 0.25f);
        cv_rect(cx - dx, cy + dy, 2 * dx + 1, 1, fill);
    }
}

static void ul_att_ring(int32_t cx, int32_t cy, int32_t r, uint16_t col)
{
    int32_t x = r, y = 0, err = 1 - r;
    if (r <= 0) {
        cv_pset(cx, cy, col);
        return;
    }
    while (x >= y) {
        cv_pset(cx + x, cy + y, col); cv_pset(cx + y, cy + x, col);
        cv_pset(cx - y, cy + x, col); cv_pset(cx - x, cy + y, col);
        cv_pset(cx - x, cy - y, col); cv_pset(cx - y, cy - x, col);
        cv_pset(cx + y, cy - x, col); cv_pset(cx + x, cy - y, col);
        y++;
        if (err < 0) err += 2 * y + 1;
        else { x--; err += 2 * (y - x + 1); }
    }
}

static uint16_t ul_att_ca_step_idle(uint16_t row, uint8_t rule)
{
    uint16_t nxt = 0u;
    uint32_t c;
    for (c = 0u; c < 16u; c++) {
        uint32_t l = (row >> ((c + 15u) & 15u)) & 1u;
        uint32_t m = (row >> c) & 1u;
        uint32_t r = (row >> ((c + 1u) & 15u)) & 1u;
        uint32_t pat = (l << 2) | (m << 1) | r;
        if ((rule >> pat) & 1u)
            nxt |= (uint16_t)(1u << c);
    }
    return nxt;
}

static void ul_attractor_draw_240(const track_t *t, uint16_t col, int32_t gh)
{
    uint32_t ti = (t >= trk && t < trk + NTRK) ? (uint32_t)(t - trk) : 0u;
    const ul_attractor_vis_t *av = &ul_attractor_vis[ti % UL_VIS_NTRK];
    uint32_t sys = (uint32_t)clamp((int32_t)t->p[P_E0], 0, ATT_SYS_N - 1);
    float chaos01  = (float)clamp((int32_t)t->p[P_E1], 0, 127) * (1.0f / 127.0f);
    float couple01 = (float)clamp((int32_t)t->p[P_E2], 0, 127) * (1.0f / 127.0f);
    float bifurc01 = (float)clamp((int32_t)t->p[P_E3], 0, 127) * (1.0f / 127.0f);
    float damp01   = (float)clamp((int32_t)t->p[P_E4], 0, 127) * (1.0f / 127.0f);

#ifdef UL_VIEW_H
    int32_t W = (cv_w > 0u) ? (int32_t)cv_w : (ul_is_hd() ? (int32_t)ul_half_w() : 240);
#else
    int32_t W = 240;
#endif
    int32_t hd = (W >= 340);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t tall = (gh >= 184);
    int32_t box_x = pad, box_y = hdr_div + 5, box_w = W - 2 * pad;
    int32_t row_step = hd_f ? 28 : 20;
    int32_t row_h = hd_f ? 24 : 17;
    int32_t rows_res = 4 * row_step + (hd_f ? 32 : 20);
    int32_t box_h = tall ? (gh - box_y - rows_res) : (gh > 56 ? (gh - box_y - (hd_f ? 24 : 19)) : 28);
    int32_t cx = box_x + box_w / 2;
    int32_t cy = box_y + box_h / 2;
    int32_t live_sys = (av->active && av->system == sys) ? 1 : 0;
    uint32_t i;
    char hdr[36];

#ifdef UL_VIEW_H
    cv_text_on(pad + 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, (sys == ATT_CA_R110 || sys == ATT_GRAY_RD) ? "CELL LATTICE" : "PHASE ORBIT",
               T_THEME, T_SURF);
    cv_text_r(W - pad - 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, N_ATTRACTOR_SYSTEM[sys], T_ACCENT, T_SURF);
#else
    cv_text_on(pad + 2, 5, &AF_S, (sys == ATT_CA_R110 || sys == ATT_GRAY_RD) ? "CELL LATTICE" : "PHASE ORBIT",
               T_THEME, T_SURF);
    cv_text_r(W - pad - 2, 5, &AF_S, N_ATTRACTOR_SYSTEM[sys], T_ACCENT, T_SURF);
#endif
    cv_rect(pad, hdr_div, box_w, 1, T_RAISE);

    cv_rrect(box_x, box_y, box_w, box_h, 4, T_BG, T_SURF);

    if (sys == ATT_CA_R110) {
        /* 8 x 16 Elementary Cellular Automata Lattice Grid */
        uint16_t rows[UL_ATTRACTOR_CA_ROWS];
        int32_t cell_w = (box_w - 18) / 16;
        int32_t cell_h = (box_h - 14) / (int32_t)UL_ATTRACTOR_CA_ROWS;
        int32_t ox0 = box_x + (box_w - cell_w * 16) / 2;
        int32_t oy0 = box_y + (box_h - cell_h * (int32_t)UL_ATTRACTOR_CA_ROWS) / 2;
        uint32_t r, k;

        if (cell_h < 3) cell_h = 3;
        if (live_sys) {
            for (r = 0u; r < UL_ATTRACTOR_CA_ROWS; r++)
                rows[r] = av->ca_hist[r];
        } else {
            uint16_t seed = (uint16_t)(0x0116u ^ (uint16_t)(t->p[P_E3] * 17) ^ (uint16_t)(t->p[P_E2] * 5));
            uint8_t rule = (chaos01 > 0.55f) ? 30u : 110u;
            rows[0] = seed ? seed : 0x0116u;
            for (r = 1u; r < UL_ATTRACTOR_CA_ROWS; r++)
                rows[r] = ul_att_ca_step_idle(rows[r - 1u], rule);
        }

        for (r = 0u; r < UL_ATTRACTOR_CA_ROWS; r++) {
            uint16_t rw = rows[r];
            int32_t ry = oy0 + (int32_t)r * cell_h;
            int is_head = (r == UL_ATTRACTOR_CA_ROWS - 1u);
            uint16_t on_col = is_head ? T_ACCENT : ux_mix(T_RAISE, col, 32 + (int32_t)r * 9);
            for (k = 0u; k < 16u; k++) {
                int bit = (int)((rw >> (15u - k)) & 1u);
                int32_t rx = ox0 + (int32_t)k * cell_w;
                uint16_t cc = bit ? on_col : T_RAISE;
                cv_rrect(rx + 1, ry + 1, cell_w - 2, cell_h - 2, 1, cc, T_BG);
            }
        }
    } else if (sys == ATT_GRAY_RD) {
        /* 1D Gray-Scott Reaction-Diffusion Standing Wave Lattice + Harmonic Field */
        int32_t cell_w = (box_w - 18) / 16;
        int32_t ox0 = box_x + (box_w - cell_w * 16) / 2;
        int32_t base_y = box_y + box_h - 8;
        int32_t amp_h = box_h - 18;
        int32_t px = ox0 + cell_w / 2, py = base_y;
        uint32_t k;

        cv_rect(box_x + 6, cy, box_w - 12, 1, T_RAISE);
        for (k = 0u; k < 16u; k++) {
            float u_val;
            if (live_sys) {
                u_val = fm_clampf(av->rd_u[k], 0.0f, 1.0f);
            } else {
                float w1 = 0.5f + 0.45f * fm_sin_turns((float)k * (0.125f + 0.18f * chaos01));
                float w2 = 0.5f + 0.35f * fm_cosf((float)k * (0.6f + 1.4f * couple01));
                u_val = fm_clampf(0.55f * w1 + 0.45f * w2, 0.04f, 1.0f);
            }
            int32_t bh = clamp((int32_t)(u_val * (float)amp_h), 3, amp_h);
            int32_t rx = ox0 + (int32_t)k * cell_w;
            int32_t cur_x = rx + cell_w / 2;
            int32_t cur_y = base_y - bh;
            uint16_t cc = (u_val > 0.65f) ? T_ACCENT : ux_mix(T_RAISE, col, 35 + (int32_t)(u_val * 65.0f));
            cv_rrect(rx + 2, base_y - bh / 2, cell_w - 4, bh / 2, 1, cc, T_BG);
            if (k > 0u)
                cv_line_t(px, py, cur_x, cur_y, T_ACCENT, 2);
            ul_att_disc(cur_x, cur_y, 1, T_TEXT, T_BG);
            px = cur_x;
            py = cur_y;
        }
    } else {
        /* 3D/2D Phase-Space Attractor Trajectory (XZ Glow Trail + Bifurcating Head) */
        int32_t px[UL_ATTRACTOR_ORBIT_N], py[UL_ATTRACTOR_ORBIT_N];
        int32_t span_x = (box_w - 22) / 2;
        int32_t span_y = (box_h - 14) / 2;
        uint32_t head = av->head & 31u;

        cv_rect(box_x + 6, cy, box_w - 12, 1, T_RAISE);
        cv_rect(cx, box_y + 4, 1, box_h - 8, T_RAISE);

        for (i = 0u; i < UL_ATTRACTOR_ORBIT_N; i++) {
            float nx, ny;
            if (live_sys) {
                uint32_t ri = (head + 1u + i) & 31u;
                nx = fm_clampf(av->ox[ri], -1.0f, 1.0f);
                ny = fm_clampf(av->oy[ri], -1.0f, 1.0f);
            } else {
                float u = (float)i * (1.0f / (float)(UL_ATTRACTOR_ORBIT_N - 1u));
                if (sys == ATT_LORENZ) {
                    float a = u * 1.0f;
                    nx = 0.82f * fm_sin_turns(a * (1.0f + 0.5f * bifurc01));
                    ny = -0.68f * fm_cosf(FM_TWO_PI * a * 2.0f) + 0.20f * fm_sin_turns(a * 3.0f * chaos01);
                } else if (sys == ATT_CHUA) {
                    float a = u * 2.0f;
                    float lobe = (u < 0.5f) ? -0.46f : 0.46f;
                    nx = lobe + 0.44f * fm_sin_turns(a * (1.5f + 0.5f * chaos01));
                    ny = 0.72f * fm_cosf(FM_TWO_PI * a * (1.2f + 0.4f * couple01));
                } else if (sys == ATT_ROSSLER) {
                    float rad = 0.35f + 0.55f * u;
                    float fold = 0.28f * bifurc01 * fm_sin_turns(u * 3.0f);
                    nx = rad * fm_cosf(FM_TWO_PI * u * (1.5f + chaos01));
                    ny = rad * fm_sin_turns(u * (1.5f + chaos01)) + fold;
                } else {
                    /* ATT_HALVOR: 3-lobe cyclic symmetry */
                    float a = u * 1.0f;
                    nx = 0.62f * fm_cosf(FM_TWO_PI * a) + 0.30f * fm_cosf(FM_TWO_PI * a * 2.0f + chaos01);
                    ny = 0.62f * fm_sin_turns(a) - 0.30f * fm_sin_turns(a * 2.0f + couple01);
                }
            }
            px[i] = clamp(cx + (int32_t)(fm_clampf(nx, -1.0f, 1.0f) * (float)span_x),
                          box_x + 4, box_x + box_w - 5);
            py[i] = clamp(cy - (int32_t)(fm_clampf(ny, -1.0f, 1.0f) * (float)span_y),
                          box_y + 4, box_y + box_h - 5);
        }

        for (i = 0u; i < UL_ATTRACTOR_ORBIT_N - 1u; i++) {
            if (i < 20u) {
                uint16_t tc = ux_mix(T_BG, col, 22 + (int32_t)i * 3);
                cv_line(px[i], py[i], px[i + 1u], py[i + 1u], tc);
            } else {
                uint16_t tc = ux_mix(col, T_ACCENT, ((int32_t)i - 20) * 9);
                cv_line_t(px[i], py[i], px[i + 1u], py[i + 1u], tc, 2);
            }
        }

        /* Bifurcating head marker + split shadow orbit dot */
        {
            int32_t hx = px[UL_ATTRACTOR_ORBIT_N - 1u];
            int32_t hy = py[UL_ATTRACTOR_ORBIT_N - 1u];
            float bf = live_sys ? av->bifurc : bifurc01;
            if (bf > 0.20f) {
                int32_t dx = clamp((int32_t)((float)(hx - cx) * (0.28f * bf)), -18, 18);
                int32_t dy = clamp((int32_t)((float)(cy - hy) * (0.28f * bf)), -14, 14);
                int32_t bx = clamp(hx - dx + 4, box_x + 4, box_x + box_w - 5);
                int32_t by = clamp(hy + dy + 3, box_y + 4, box_y + box_h - 5);
                cv_line(hx, hy, bx, by, ux_mix(T_BG, T_ACCENT, 45));
                ul_att_disc(bx, by, 2, col, T_BG);
            }
            ul_att_ring(hx, hy, 5, T_ACCENT);
            ul_att_disc(hx, hy, 2, T_TEXT, T_BG);
        }
    }

    if (tall) {
        static const char *const LBL[4] = { "CHAOS", "COUPLE", "BIFURC", "DAMP" };
        static const uint8_t PID[4] = { P_E1, P_E2, P_E3, P_E4 };
        int32_t y0 = box_y + box_h + 6;
        int32_t lbl_w = hd_f ? 76 : 58;
        int32_t trk_w = box_w - lbl_w - (hd_f ? 52 : 46);
        int32_t fy = gh - (hd_f ? 22 : 14);
        char b[16];
        for (i = 0u; i < 4u; i++) {
            int32_t ry = y0 + (int32_t)i * row_step;
            int32_t val = clamp((int32_t)t->p[PID[i]], 0, 127);
            int32_t bw = clamp((val * (trk_w - 4)) / 127, 2, trk_w - 4);
            int32_t ty = ry + (row_h - (hd_f ? 16 : 10)) / 2;
            if (ry + row_h > fy - 2)
                break;
            cv_rrect(box_x, ry, box_w, row_h, 3, T_BG, T_SURF);
            cv_text_on(box_x + 6, ty, &AF_S, LBL[i], T_MID, T_BG);
            cv_rrect(box_x + lbl_w, ry + (row_h - 8) / 2, trk_w, 8, 2, T_RAISE, T_BG);
            cv_rrect(box_x + lbl_w + 2, ry + (row_h - 6) / 2, bw, 6, 1, (i == 0u && chaos01 > 0.65f) ? T_ACCENT : col, T_RAISE);
            fmt_int(b, (val * 100) / 127);
            str_cpy(b + str_len(b), "%", 2);
            cv_text_r(box_x + box_w - 6, ty, &AF_S, b, T_TEXT, T_BG);
        }
        str_cpy(hdr, "SYSTEM:", sizeof hdr);
        str_cpy(hdr + str_len(hdr), N_ATTRACTOR_SYSTEM[sys], sizeof hdr - str_len(hdr));
        cv_text_on(pad + 2, fy, &AF_S, hdr, T_MID, T_SURF);
        cv_text_r(W - pad - 2, fy, &AF_S, live_sys ? "LIVE" : "IDLE", live_sys ? T_OK : T_DIM, T_SURF);
    } else {
        int32_t fy = gh - (hd_f ? 22 : 14);
        str_cpy(hdr, "CH:", sizeof hdr);
        fmt_int(hdr + str_len(hdr), (int32_t)(chaos01 * 100.0f + 0.5f));
        str_cpy(hdr + str_len(hdr), " CP:", sizeof hdr - str_len(hdr));
        fmt_int(hdr + str_len(hdr), (int32_t)(couple01 * 100.0f + 0.5f));
        str_cpy(hdr + str_len(hdr), " BF:", sizeof hdr - str_len(hdr));
        fmt_int(hdr + str_len(hdr), (int32_t)(bifurc01 * 100.0f + 0.5f));
        str_cpy(hdr + str_len(hdr), " DP:", sizeof hdr - str_len(hdr));
        fmt_int(hdr + str_len(hdr), (int32_t)(damp01 * 100.0f + 0.5f));
        cv_text_on(pad + 2, fy, &AF_S, hdr, T_MID, T_SURF);
        cv_text_r(W - pad - 2, fy, &AF_S, live_sys ? "LIVE" : "IDLE", live_sys ? T_OK : T_DIM, T_SURF);
    }
}

#endif /* T_SURF && !UNLEASHED_UL_ATTRACTOR_VIS_UI_H */
