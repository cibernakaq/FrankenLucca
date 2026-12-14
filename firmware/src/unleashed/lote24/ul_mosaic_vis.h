/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #68 MOSAIC (ENG_MOSAIC, ENGI_MOSAIC = 68u) — Corpus-Based Concatenative Synthesis
 * Telemetry & 240x241 AA Vector Scatter Map Visualizer (FluCoMa / CataRT-inspired).
 *
 * Included both by eng_mosaic.c (DSP telemetry writer) and by ui_graph.c
 * (once T_SURF & cv_* canvas primitives are defined, enabling the 240x241 UI).
 */
#ifndef UNLEASHED_UL_MOSAIC_VIS_H
#define UNLEASHED_UL_MOSAIC_VIS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef ENGI_MOSAIC
#define ENGI_MOSAIC 68u
#endif

#define N_MOSAIC_PRESETS  24u
#define MOSAIC_VIS_GRAINS 16u
#define MOSAIC_ATOMS_N    64u

/* ---- #68 ENG_MOSAIC Corpus Sources ---- */
enum {
    MOSAIC_VOCAL = 0,
    MOSAIC_GLASS,
    MOSAIC_PLUCK,
    MOSAIC_BRASS,
    MOSAIC_METAL,
    MOSAIC_TAPE,
    MOSAIC_LIVE_AIN,
    MOSAIC_USR1,
    MOSAIC_USR2,
    MOSAIC_USR3,
    MOSAIC_USR4,
    MOSAIC_SRC_N
};

static const char *const N_MOSAIC_SRC[MOSAIC_SRC_N] = {
    "VOCAL CHOP", "GLASS BELL", "ACOUST PLK", "BRASS BITE",
    "INDUST MTL", "TAPE FIELD", "LIVE AIN",
    "USR1", "USR2", "USR3", "USR4"
};

/* ---- #68 ENG_MOSAIC Pitch-Lock Modes ---- */
enum {
    MOSAIC_LOCK_FREE = 0,
    MOSAIC_LOCK_SOFT,
    MOSAIC_LOCK_HARD,
    MOSAIC_LOCK_N
};

static const char *const N_MOSAIC_LOCK[MOSAIC_LOCK_N] = {
    "FREE", "SOFT", "LOCK"
};

/* ---- Per-Part Corpus & Micro-Grain Telemetry ---- */
typedef struct {
    float   x_cent;    /* Normalized spectral centroid [0..1] */
    float   y_f0;      /* Normalized log pitch estimate [0..1] */
    float   env;       /* Current/peak grain envelope [0..1] */
    uint8_t atom_idx;  /* Triggered micro-atom index [0..63] */
    uint8_t active;    /* 1 = sounding / recently triggered */
} ul_mosaic_grain_vis_t;

typedef struct {
    ul_mosaic_grain_vis_t grains[MOSAIC_VIS_GRAINS]; /* Ring of 16 recent micro-grains */
    uint8_t ring_wr;                                 /* Ring write cursor [0..15] */
    uint8_t active_grains;                           /* Currently active micro-grains across voices */
    uint8_t src_id;                                  /* Selected corpus source [0..MOSAIC_SRC_N-1] */
    uint8_t lock_mode;                               /* 0=FREE, 1=SOFT, 2=LOCK */
    uint8_t active;                                  /* 1 = live telemetry updated */
    float   target_x;                                /* Query Centroid X [0..1] */
    float   target_y;                                /* Query Pitch Y [0..1] */
    float   atom_len_ms;                             /* Grain duration in ms [15..75] */
    float   dens01;                                  /* Density [0..1] */
    float   knn_rad01;                               /* k-NN search radius [0..1] */
    uint8_t knn_k;                                   /* Active neighbor count k [1..6] */
    char    src_label[16];                           /* Active corpus source label */
    uint8_t atom_x[MOSAIC_ATOMS_N];                  /* Quantized [0..255] atom Centroid X */
    uint8_t atom_y[MOSAIC_ATOMS_N];                  /* Quantized [0..255] atom Pitch Y */
    uint8_t atoms_ready;                             /* 1 = atom scatter coords populated */
} ul_mosaic_vis_t;

#ifdef __GNUC__
#define UL_MOSAIC_POOL __attribute__((section(".pool")))
#else
#define UL_MOSAIC_POOL
#endif

#ifndef UL_VIS_NTRK
#ifdef NTRK
#define UL_VIS_NTRK NTRK
#elif !defined(__PI32V2__)
#define UL_VIS_NTRK 8u
#else
#define UL_VIS_NTRK 4u
#endif
#endif
static ul_mosaic_vis_t ul_mosaic_vis[UL_VIS_NTRK] UL_MOSAIC_POOL;

#ifdef __cplusplus
}
#endif

#endif /* UNLEASHED_UL_MOSAIC_VIS_H */

/* ============================================================================
 * 240x241 AA Vector Scatter Map & Grain Telemetry UI (enabled inside ui_graph.c)
 * ============================================================================ */
#if defined(T_SURF) && !defined(UNLEASHED_UL_MOSAIC_VIS_UI_H)
#define UNLEASHED_UL_MOSAIC_VIS_UI_H

static void ul_mosaic_disc(int32_t cx, int32_t cy, int32_t r, uint16_t fill, uint16_t under)
{
    if (r <= 0) {
        cv_pset(cx, cy, fill);
        return;
    }
    if (r <= 6) {
        cv_rrect(cx - r, cy - r, 2 * r + 1, 2 * r + 1, -r, fill, under);
        return;
    }
    {
        int32_t dy;
        for (dy = -r; dy <= r; dy++) {
            int32_t dx = (int32_t)fm_sqrtf((float)(r * r - dy * dy) + 0.25f);
            cv_rect(cx - dx, cy + dy, 2 * dx + 1, 1, fill);
        }
    }
}

static void ul_mosaic_ring(int32_t cx, int32_t cy, int32_t r, uint16_t col)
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
        if (err < 0) {
            err += 2 * y + 1;
        } else {
            x--;
            err += 2 * (y - x + 1);
        }
    }
}

static void ul_mosaic_fmt_kv(char *out, int32_t cap, const char *prefix, int32_t val, const char *suffix)
{
    int32_t p = 0, s = 0;
    while (prefix[p] && p < cap - 1) {
        out[p] = prefix[p];
        p++;
    }
    out[p] = 0;
    if (p < cap - 4) {
        fmt_int(out + p, val);
        p = (int32_t)str_len(out);
    }
    while (suffix && suffix[s] && p < cap - 1) {
        out[p++] = suffix[s++];
    }
    out[p] = 0;
}

/* Primary 240x241 Left/Right Corpus Scatter Map + Grain Telemetry Drawer */
static void ul_mosaic_draw_240(const track_t *t, uint16_t col, int32_t gh)
{
    uint32_t ti = trk_index(t) % UL_VIS_NTRK;
    const ul_mosaic_vis_t *mv = &ul_mosaic_vis[ti];
    uint32_t src = (uint32_t)clamp(t->p[P_E0], 0, MOSAIC_SRC_N - 1);
    float qx = mv->active ? fm_clampf(mv->target_x, 0.0f, 1.0f) : ((float)clamp(t->p[P_E1], 0, 127) * (1.0f / 127.0f));
    float qy = mv->active ? fm_clampf(mv->target_y, 0.0f, 1.0f) : ((float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f));
    float len_ms = mv->active ? mv->atom_len_ms : (15.0f + 60.0f * ((float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f)));
    float dens01 = mv->active ? mv->dens01 : ((float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f));
    float rad01 = mv->active ? mv->knn_rad01 : ((float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f));
    uint32_t lock_m = mv->active ? (uint32_t)(mv->lock_mode % MOSAIC_LOCK_N) : (uint32_t)clamp(t->p[P_E6], 0, MOSAIC_LOCK_N - 1);
    uint32_t knn_k = mv->active && mv->knn_k ? mv->knn_k : (1u + (uint32_t)(rad01 * 5.0f + 0.5f));
    const char *src_lbl = (mv->active && mv->src_label[0]) ? mv->src_label : N_MOSAIC_SRC[src];

    const uint16_t c_cyan   = RGB(48, 224, 248);
    const uint16_t c_orange = RGB(255, 148, 40);
#ifdef UL_VIEW_H
    int32_t W = (cv_w > 0u) ? (int32_t)cv_w : (ul_is_hd() ? (int32_t)ul_half_w() : 240);
#else
    int32_t W = 240;
#endif
    int32_t hd = (W >= 340);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 18);
    int32_t h = gh > 72 ? gh : 100;
    int32_t wide = (h >= 140);
    int32_t foot_h = wide ? (hd_f ? 24 : 18) : 4;
    int32_t body_y = hdr_div + 5;
    int32_t body_h = h - body_y - foot_h;

    /* Left: Corpus 2D Scatter Map (Centroid X x Pitch Y) */
    int32_t tw = hd ? 140 : 92;
    int32_t mx = pad, my = body_y, mw = W - 2 * pad - tw - (hd ? 8 : 4), mh = body_h;
    /* Right: Grain Telemetry Panel */
    int32_t tx = mx + mw + (hd ? 8 : 4), ty = body_y;

    uint32_t i;
    char buf[24];

    if (mh < 40) mh = 40;

    /* Header */
#ifdef UL_VIEW_H
    cv_text_on(pad + 2, hd ? 6 : 4, hd ? &AF_M : &AF_S, "MOSAIC CORPUS", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, hd ? 6 : 4, hd ? &AF_M : &AF_S, src_lbl, T_ACCENT, T_SURF);
#else
    cv_text_on(pad + 2, 4, &AF_S, "MOSAIC CORPUS", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, 4, &AF_S, src_lbl, T_ACCENT, T_SURF);
#endif
    cv_rect(pad, hdr_div, W - 2 * pad, 1, T_RAISE);

    /* ---- Left Scatter Box ---- */
    cv_rrect(mx, my, mw, mh, 4, T_BG, T_SURF);
    cv_rect(mx + 6, my + mh / 2, mw - 12, 1, T_RAISE);
    cv_rect(mx + mw / 2, my + 6, 1, mh - 12, T_RAISE);

    /* 64 corpus micro-atoms background constellation */
    for (i = 0u; i < MOSAIC_ATOMS_N; i++) {
        float ax = mv->atoms_ready ? ((float)mv->atom_x[i] * (1.0f / 255.0f)) : ((float)(i & 7u) * (1.0f / 7.0f));
        float ay = mv->atoms_ready ? ((float)mv->atom_y[i] * (1.0f / 255.0f)) : ((float)(i >> 3) * (1.0f / 7.0f));
        int32_t px = mx + 7 + (int32_t)(ax * (float)(mw - 15));
        int32_t py = my + mh - 8 - (int32_t)(ay * (float)(mh - 16));
        uint16_t dc = ux_mix(T_BG, col, 42);
        cv_pset(px, py, dc);
        if (wide) cv_pset(px + 1, py, ux_mix(T_BG, col, 26));
    }

    /* Query Crosshair & k-NN Radius Ring */
    {
        int32_t qpx = clamp(mx + 7 + (int32_t)(qx * (float)(mw - 15)), mx + 6, mx + mw - 7);
        int32_t qpy = clamp(my + mh - 8 - (int32_t)(qy * (float)(mh - 16)), my + 6, my + mh - 7);
        int32_t max_r = hd ? 44 : 30;
        int32_t rad_px = clamp(6 + (int32_t)(rad01 * (float)(max_r - 6)), 6, max_r);
        ul_mosaic_ring(qpx, qpy, rad_px, ux_mix(T_BG, col, 58));
        cv_rect(qpx - 4, qpy, 9, 1, T_TEXT);
        cv_rect(qpx, qpy - 4, 1, 9, T_TEXT);
    }

    /* Glowing cyan / orange active triggered micro-atoms (up to 16 recent grains) */
    for (i = 0u; i < MOSAIC_VIS_GRAINS; i++) {
        const ul_mosaic_grain_vis_t *gv = &mv->grains[i];
        if (!gv->active) continue;
        {
            float e = fm_clampf(gv->env, 0.0f, 1.0f);
            int32_t gx = clamp(mx + 7 + (int32_t)(fm_clampf(gv->x_cent, 0.0f, 1.0f) * (float)(mw - 15)),
                               mx + 5, mx + mw - 6);
            int32_t gy = clamp(my + mh - 8 - (int32_t)(fm_clampf(gv->y_f0, 0.0f, 1.0f) * (float)(mh - 16)),
                               my + 5, my + mh - 6);
            uint16_t core_c = (gv->atom_idx & 1u) ? c_orange : c_cyan;
            uint16_t halo_c = ux_mix(T_BG, core_c, (int32_t)(30.0f + 55.0f * e));
            int32_t r_core = (e > 0.55f) ? (hd ? 3 : 2) : (hd ? 2 : 1);
            if (e > 0.15f)
                ul_mosaic_ring(gx, gy, r_core + (hd ? 3 : 2), halo_c);
            ul_mosaic_disc(gx, gy, r_core, ux_mix(core_c, T_TEXT, (int32_t)(e * 35.0f)), T_BG);
        }
    }

    /* ---- Right Grain Telemetry Panel ---- */
    {
        int32_t n_rows = wide ? 5 : 3;
        int32_t gap = wide ? (hd ? 6 : 4) : 2;
        int32_t row_h = (mh - gap * (n_rows - 1)) / n_rows;
        int32_t ry = ty;
        int32_t lbl_off = hd_f ? 6 : 3;
        int32_t bar_h = hd_f ? 6 : 4;
        int32_t bar_off = hd_f ? 13 : 8;
        if (row_h < (hd_f ? 20 : 14)) row_h = hd_f ? 20 : 14;

        /* Row 0: ATOM LEN */
        cv_rrect(tx, ry, tw, row_h, 3, T_BG, T_SURF);
        cv_text_on(tx + 6, ry + lbl_off, &AF_S, "LEN", T_MID, T_BG);
        ul_mosaic_fmt_kv(buf, sizeof buf, "", (int32_t)(len_ms + 0.5f), "ms");
        cv_text_r(tx + tw - 6, ry + lbl_off, &AF_S, buf, T_TEXT, T_BG);
        if (row_h >= (hd_f ? 32 : 24)) {
            int32_t bw = clamp((int32_t)(((len_ms - 15.0f) / 60.0f) * (float)(tw - 14)), 2, tw - 14);
            cv_rrect(tx + 6, ry + row_h - bar_off, tw - 12, bar_h, 1, T_RAISE, T_BG);
            cv_rrect(tx + 7, ry + row_h - bar_off + 1, bw, bar_h - 2, 1, c_cyan, T_RAISE);
        }
        ry += row_h + gap;

        /* Row 1: DENS */
        cv_rrect(tx, ry, tw, row_h, 3, T_BG, T_SURF);
        cv_text_on(tx + 6, ry + lbl_off, &AF_S, "DENS", T_MID, T_BG);
        ul_mosaic_fmt_kv(buf, sizeof buf, "", (int32_t)(dens01 * 100.0f + 0.5f), "%");
        cv_text_r(tx + tw - 6, ry + lbl_off, &AF_S, buf, T_TEXT, T_BG);
        if (row_h >= (hd_f ? 32 : 24)) {
            int32_t bw = clamp((int32_t)(dens01 * (float)(tw - 14)), 2, tw - 14);
            cv_rrect(tx + 6, ry + row_h - bar_off, tw - 12, bar_h, 1, T_RAISE, T_BG);
            cv_rrect(tx + 7, ry + row_h - bar_off + 1, bw, bar_h - 2, 1, c_orange, T_RAISE);
        }
        ry += row_h + gap;

        /* Row 2: K-NN RAD */
        cv_rrect(tx, ry, tw, row_h, 3, T_BG, T_SURF);
        ul_mosaic_fmt_kv(buf, sizeof buf, "K", (int32_t)knn_k, "");
        cv_text_on(tx + 6, ry + lbl_off, &AF_S, buf, T_ACCENT, T_BG);
        ul_mosaic_fmt_kv(buf, sizeof buf, "", (int32_t)(rad01 * 100.0f + 0.5f), "%");
        cv_text_r(tx + tw - 6, ry + lbl_off, &AF_S, buf, T_TEXT, T_BG);
        if (row_h >= (hd_f ? 32 : 24)) {
            int32_t bw = clamp((int32_t)(rad01 * (float)(tw - 14)), 2, tw - 14);
            cv_rrect(tx + 6, ry + row_h - bar_off, tw - 12, bar_h, 1, T_RAISE, T_BG);
            cv_rrect(tx + 7, ry + row_h - bar_off + 1, bw, bar_h - 2, 1, col, T_RAISE);
        }
        ry += row_h + gap;

        if (wide && ry + row_h <= my + mh + 2) {
            /* Row 3: LOCK */
            uint16_t lc = (lock_m == MOSAIC_LOCK_HARD) ? T_ACCENT : (lock_m == MOSAIC_LOCK_SOFT ? c_cyan : T_MID);
            int32_t cy_txt = ry + (row_h - (hd_f ? 16 : 10)) / 2;
            cv_rrect(tx, ry, tw, row_h, 3, T_BG, T_SURF);
            cv_text_on(tx + 6, cy_txt, &AF_S, "LOCK", T_MID, T_BG);
            cv_text_r(tx + tw - 6, cy_txt, &AF_S, N_MOSAIC_LOCK[lock_m], lc, T_BG);
            ry += row_h + gap;
        }

        if (wide && ry + row_h <= my + mh + 2) {
            /* Row 4: Active Grain Count */
            uint32_t act_cnt = mv->active ? (uint32_t)mv->active_grains : 0u;
            cv_rrect(tx, ry, tw, row_h, 3, T_BG, T_SURF);
            cv_text_on(tx + 6, ry + lbl_off, &AF_S, "GRNS", T_MID, T_BG);
            ul_mosaic_fmt_kv(buf, sizeof buf, "", (int32_t)act_cnt, "");
            cv_text_r(tx + tw - 6, ry + lbl_off, &AF_S, buf, act_cnt ? c_cyan : T_DIM, T_BG);
            if (row_h >= (hd_f ? 32 : 24)) {
                int32_t dstep = (tw - 14) / 12;
                int32_t dw = dstep > 3 ? (dstep - 2) : 3;
                for (i = 0u; i < 12u; i++) {
                    int32_t dx = tx + 7 + (int32_t)i * dstep;
                    int32_t dy = ry + row_h - (hd_f ? 11 : 7);
                    uint16_t dc = (i < act_cnt) ? ((i & 1u) ? c_orange : c_cyan) : T_RAISE;
                    cv_rect(dx, dy, dw, hd_f ? 5 : 3, dc);
                }
            }
        }
    }

    if (wide) {
        cv_text_on(pad + 2, h - (hd_f ? 21 : 14), &AF_S, "X:CENT  Y:PITCH", T_MID, T_SURF);
        cv_text_r(W - pad - 2, h - (hd_f ? 21 : 14), &AF_S, mv->active ? "LIVE" : "IDLE", mv->active ? T_OK : T_DIM, T_SURF);
    }
}

static void ul_mosaic_draw_left(const track_t *t, uint16_t col, int32_t gh)
{
    ul_mosaic_draw_240(t, col, gh);
}

static void ul_mosaic_draw_right(const track_t *t, uint16_t col, int32_t gh)
{
    uint32_t ti = trk_index(t) % UL_VIS_NTRK;
    const ul_mosaic_vis_t *mv = &ul_mosaic_vis[ti];
    uint32_t src = (uint32_t)clamp(t->p[P_E0], 0, MOSAIC_SRC_N - 1);
    const char *src_lbl = (mv->active && mv->src_label[0]) ? mv->src_label : N_MOSAIC_SRC[src];
    const uint16_t c_cyan   = RGB(48, 224, 248);
    const uint16_t c_orange = RGB(255, 148, 40);
#ifdef UL_VIEW_H
    int32_t W = (cv_w > 0u) ? (int32_t)cv_w : (ul_is_hd() ? (int32_t)ul_half_w() : 240);
#else
    int32_t W = 240;
#endif
    int32_t hd = (W >= 340);
    int32_t hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t h = gh > 90 ? gh : 120;
    int32_t sy = hdr_div + 5;
    int32_t row_h = hd_f ? 28 : 20;
    int32_t row_step = hd_f ? 34 : 24;
    int32_t sh = h >= 220 ? (h - sy - (4 * row_step + 14)) : (h > 160 ? 92 : 58);
    uint32_t i;
    char buf[24];
    int32_t inner_w = W - 2 * pad;
    int32_t bstep = (inner_w - 12) / 16;
    int32_t bw = bstep > 4 ? (bstep - 4) : 7;
    int32_t bx0 = pad + (inner_w - (16 * bstep - 4)) / 2;

    if (sh < 48) sh = 48;

#ifdef UL_VIEW_H
    cv_text_on(pad + 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, "GRAIN TELEMETRY", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, src_lbl, col, T_SURF);
#else
    cv_text_on(pad + 2, 5, &AF_S, "GRAIN TELEMETRY", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, 5, &AF_S, src_lbl, col, T_SURF);
#endif
    cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

    cv_rrect(pad, sy, inner_w, sh, 4, T_BG, T_SURF);
    cv_rect(pad + 6, sy + sh - 10, inner_w - 12, 1, T_RAISE);
    for (i = 0u; i < MOSAIC_VIS_GRAINS; i++) {
        const ul_mosaic_grain_vis_t *gv = &mv->grains[i];
        float lvl = (gv->active) ? fm_clampf(gv->env, 0.05f, 1.0f) : 0.06f;
        int32_t bh = clamp((int32_t)(lvl * (float)(sh - 22)), 3, sh - 22);
        int32_t bx = bx0 + (int32_t)i * bstep;
        uint16_t bc = gv->active ? ((gv->atom_idx & 1u) ? c_orange : c_cyan) : T_RAISE;
        cv_rrect(bx, sy + sh - 11 - bh, bw, bh, 2, bc, T_BG);
    }

    if (h >= 160) {
        static const char *const LBL[4] = {"CENT", "PTCH", "LEN", "DENS"};
        static const uint8_t PID[4] = {P_E1, P_E2, P_E3, P_E4};
        int32_t y0 = sy + sh + 8;
        int32_t trk_x = pad + (hd_f ? 62 : 46);
        int32_t trk_w = inner_w - (hd_f ? 120 : 92);
        for (i = 0u; i < 4u; i++) {
            int32_t ry = y0 + (int32_t)i * row_step;
            int32_t val = clamp((int32_t)t->p[PID[i]], 0, 127);
            int32_t fw = clamp((val * (trk_w - 4)) / 127, 2, trk_w - 4);
            int32_t ty = ry + (row_h - (hd_f ? 16 : 10)) / 2;
            if (ry + row_h > h - 4) break;
            cv_rrect(pad, ry, inner_w, row_h, 3, T_BG, T_SURF);
            cv_text_on(pad + 6, ty, &AF_S, LBL[i], T_MID, T_BG);
            cv_rrect(trk_x, ry + (row_h - 8) / 2, trk_w, 8, 2, T_RAISE, T_BG);
            cv_rrect(trk_x + 2, ry + (row_h - 6) / 2, fw, 6, 1, (i == 2u) ? c_cyan : ((i == 3u) ? c_orange : col), T_RAISE);
            ul_mosaic_fmt_kv(buf, sizeof buf, "", (val * 100) / 127, "%");
            cv_text_r(pad + inner_w - 6, ty, &AF_S, buf, T_TEXT, T_BG);
        }
    }
}

#endif /* T_SURF && !UNLEASHED_UL_MOSAIC_VIS_UI_H */
