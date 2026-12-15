/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Wave 4 / v2.20 Frontier Synthesis Engines Shared Header & 240x241 Visualizers:
 *   - #65 ENG_PULSAR  (ENGI_PULSAR  = 65u): Pulsar + IRCAM FOF + VOSIM + Stochastic Mask
 *   - #66 ENG_SCANNED (ENGI_SCANNED = 66u): Scanned Synthesis + 2D Passive Mass-Spring Membrane
 *   - #67 ENG_NEURAL  (ENGI_NEURAL  = 67u): Real-Time RTNeural DDSP Resonator + Hexagon NPU Hook
 *
 * Included both by eng_*.c / ul_neural_ddsp.cc (DSP & hook layer) and by ui_graph.c
 * (once T_SURF & cv_* canvas primitives are defined, enabling the 240x241 vector UI).
 */
#ifndef UNLEASHED_UL_V220_ENGINES_H
#define UNLEASHED_UL_V220_ENGINES_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef ENGI_PULSAR
#define ENGI_PULSAR  65u
#endif
#ifndef ENGI_SCANNED
#define ENGI_SCANNED 66u
#endif
#ifndef ENGI_NEURAL
#define ENGI_NEURAL  67u
#endif

#define N_PULSAR_PRESETS  40u
#define N_SCANNED_PRESETS 24u
#define N_NEURAL_PRESETS  28u

/* ---- #65 ENG_PULSAR Modes ---- */
enum {
    PLS_PULSAR = 0,
    PLS_FOF,
    PLS_VOSIM,
    PLS_STOCH_MASK,
    PLS_GLISS,
    PLS_DUAL_FORM,
    PLS_VOWEL_3F,
    PLS_BURST_SUB,
    PLS_MODE_N
};

static const char *const N_PULSAR_MODE[PLS_MODE_N] = {
    "PULSAR", "FOF", "VOSIM", "STOCH", "GLISS", "DUAL-F", "VOWEL-3F", "BURST-SUB"
};

/* ---- #66 ENG_SCANNED Topologies ---- */
enum {
    SCN_RING = 0,
    SCN_TORUS,
    SCN_MEMB2D,
    SCN_PINNED,
    SCN_TOPO_N
};

static const char *const N_SCANNED_TOPO[SCN_TOPO_N] = {
    "RING", "TORUS", "MEMB-2D", "PINNED"
};

/* ---- #67 ENG_NEURAL Timbre Models ---- */
enum {
    NRL_CELLO = 0,
    NRL_BRASS,
    NRL_MARIMBA,
    NRL_MOOG,
    NRL_REED,
    NRL_TABLA,
    NRL_FM_MORPH,
    NRL_BIOMECH,
    NRL_NEUR_WT,
    NRL_DDSP_PERC,
    NRL_MODEL_N
};

static const char *const N_NEURAL_MODEL[NRL_MODEL_N] = {
    "CELLO BOW", "NEUR BRS", "MARIMBA", "WARM MOOG",
    "VOCL REED", "TABLA SKN", "FM MORPH", "BIOMECH",
    "NEUR-WT", "DDSP-PERC"
};

/* ---- RTNeural DDSP & Hexagon NPU C/C++ Hook Bridge ---- */
#define UL_NEURAL_HARM_N    16u
#define UL_NEURAL_CURVE_N   33u
#define UL_NEURAL_CTRL_N    6u
#define UL_NEURAL_LATENT_N  4u
#define UL_NEURAL_WT_CTRL_N 32u
#define UL_NEURAL_WT_SIZE   256u

typedef struct {
    void (*ddsp_step)(uint32_t model_id, const float *in_ctrl6, float x_audio,
                      float *out_harm16, float *out_noise_amt, float *out_wave_sample);
    void (*set_hex_latent)(uint32_t part, const float *latent4, uint32_t active);
    void (*get_hex_latent)(uint32_t part, float *out_latent4, uint32_t *out_active);
    void (*eval_curve)(uint32_t model_id, float morph, float drive,
                       const float *latent4, float *out_curve33);
    /* Appended at tail for 100% ABI compatibility with existing hook structs */
    void (*set_wt32)(uint32_t part, const float *wt32, uint32_t active);
    void (*get_wt32)(uint32_t part, float *out32, uint32_t *out_active);
    void (*get_wt256)(uint32_t part, float *out256, uint32_t *out_active);
} ul_v220_neural_hooks_t;

void ul_neural_ddsp_step(uint32_t model_id, const float *in_ctrl6, float x_audio,
                         float *out_harm16, float *out_noise_amt, float *out_wave_sample);
void ul_neural_set_hexagon_latent(uint32_t part, const float *latent4, uint32_t active);
void ul_neural_get_hexagon_latent(uint32_t part, float *out_latent4, uint32_t *out_active);
void ul_neural_eval_curve(uint32_t model_id, float morph, float drive,
                          const float *latent4, float *out_curve33);
void ul_neural_set_wt32(uint32_t part, const float *wt32, uint32_t active);
void ul_neural_get_wt32(uint32_t part, float *out32, uint32_t *out_active);
void ul_neural_get_wt256(uint32_t part, float *out256, uint32_t *out_active);
void mi_v220_bind_neural(ul_v220_neural_hooks_t *h);

#ifdef __cplusplus
}
#endif

/* ---- Host Firmware / Engine Shared Telemetry & Hooks (requires core.h) ---- */
#ifdef NPART

static ul_v220_neural_hooks_t ul_v220_neural_hooks;

/* C-side Hexagon NPU latent fallback storage (synchronized if C++ backend absent) */
typedef struct {
    float   latent[UL_NEURAL_LATENT_N];
    uint8_t active;
} ul_v220_hex_slot_t;

static ul_v220_hex_slot_t ul_v220_hex_fallback[NPART] __attribute__((section(".pool")));

static inline void ul_v220_set_hexagon_latent(uint32_t part, const float *latent4, uint32_t active)
{
    uint32_t p = part % NPART;
    uint32_t k;
    if (latent4) {
        for (k = 0u; k < UL_NEURAL_LATENT_N; k++) {
            float v = latent4[k];
            if (!(v >= -2.0f && v <= 2.0f)) v = 0.0f;
            ul_v220_hex_fallback[p].latent[k] = v;
        }
    }
    ul_v220_hex_fallback[p].active = active ? 1u : 0u;
    if (ul_v220_neural_hooks.set_hex_latent)
        ul_v220_neural_hooks.set_hex_latent(p, ul_v220_hex_fallback[p].latent, active);
}

static inline void ul_v220_get_hexagon_latent(uint32_t part, float *out_latent4, uint32_t *out_active)
{
    uint32_t p = part % NPART;
    uint32_t k;
    if (ul_v220_neural_hooks.get_hex_latent) {
        ul_v220_neural_hooks.get_hex_latent(p, out_latent4, out_active);
        return;
    }
    if (out_latent4) {
        for (k = 0u; k < UL_NEURAL_LATENT_N; k++)
            out_latent4[k] = ul_v220_hex_fallback[p].latent[k];
    }
    if (out_active)
        *out_active = ul_v220_hex_fallback[p].active;
}

/* C-side Neural-INR 32-to-256 Catmull-Rom Wavetable fallback storage */
typedef struct {
    float   wt32[UL_NEURAL_WT_CTRL_N];
    float   frame256[UL_NEURAL_WT_SIZE];
    uint8_t active;
} ul_v220_wt_slot_t;

static ul_v220_wt_slot_t ul_v220_wt_fallback[NPART] __attribute__((section(".pool")));

static inline void ul_v220_expand_wt32_to_256(const float *wt32, float *out256)
{
    uint32_t i;
    float c[UL_NEURAL_WT_CTRL_N];
    float mean = 0.0f;
    float peak = 0.0f;
    if (!wt32 || !out256)
        return;
    for (i = 0u; i < UL_NEURAL_WT_CTRL_N; i++) {
        float v = wt32[i];
        if (!(v >= -4.0f && v <= 4.0f))
            v = 0.0f;
        c[i] = v;
    }
    for (i = 0u; i < UL_NEURAL_WT_SIZE; i++) {
        float pos = (float)i * ((float)UL_NEURAL_WT_CTRL_N / (float)UL_NEURAL_WT_SIZE);
        uint32_t i1 = ((uint32_t)pos) & (UL_NEURAL_WT_CTRL_N - 1u);
        float t = pos - (float)((uint32_t)pos);
        float y0 = c[(i1 + UL_NEURAL_WT_CTRL_N - 1u) & (UL_NEURAL_WT_CTRL_N - 1u)];
        float y1 = c[i1];
        float y2 = c[(i1 + 1u) & (UL_NEURAL_WT_CTRL_N - 1u)];
        float y3 = c[(i1 + 2u) & (UL_NEURAL_WT_CTRL_N - 1u)];
        float t2 = t * t;
        float t3 = t2 * t;
        float v = 0.5f * ((2.0f * y1) + (-y0 + y2) * t +
                          (2.0f * y0 - 5.0f * y1 + 4.0f * y2 - y3) * t2 +
                          (-y0 + 3.0f * y1 - 3.0f * y2 + y3) * t3);
        out256[i] = v;
        mean += v;
    }
    mean *= (1.0f / (float)UL_NEURAL_WT_SIZE);
    for (i = 0u; i < UL_NEURAL_WT_SIZE; i++) {
        float v = out256[i] - mean;
        float av = v < 0.0f ? -v : v;
        out256[i] = v;
        if (av > peak)
            peak = av;
    }
    if (peak > 1e-4f) {
        float inv = 1.0f / peak;
        for (i = 0u; i < UL_NEURAL_WT_SIZE; i++)
            out256[i] *= inv;
    }
}

static inline void ul_v220_set_wt32(uint32_t part, const float *wt32, uint32_t active)
{
    uint32_t p = part % NPART;
    uint32_t k;
    if (wt32) {
        for (k = 0u; k < UL_NEURAL_WT_CTRL_N; k++) {
            float v = wt32[k];
            if (!(v >= -4.0f && v <= 4.0f)) v = 0.0f;
            ul_v220_wt_fallback[p].wt32[k] = v;
        }
        ul_v220_expand_wt32_to_256(ul_v220_wt_fallback[p].wt32, ul_v220_wt_fallback[p].frame256);
    }
    ul_v220_wt_fallback[p].active = active ? 1u : 0u;
    if (ul_v220_neural_hooks.set_wt32)
        ul_v220_neural_hooks.set_wt32(p, wt32 ? ul_v220_wt_fallback[p].wt32 : 0, active);
}

static inline void ul_v220_get_wt32(uint32_t part, float *out32, uint32_t *out_active)
{
    uint32_t p = part % NPART;
    uint32_t k;
    if (ul_v220_neural_hooks.get_wt32) {
        ul_v220_neural_hooks.get_wt32(p, out32, out_active);
        return;
    }
    if (out32) {
        for (k = 0u; k < UL_NEURAL_WT_CTRL_N; k++)
            out32[k] = ul_v220_wt_fallback[p].wt32[k];
    }
    if (out_active)
        *out_active = ul_v220_wt_fallback[p].active;
}

static inline void ul_v220_get_wt256(uint32_t part, float *out256, uint32_t *out_active)
{
    uint32_t p = part % NPART;
    uint32_t k;
    if (ul_v220_neural_hooks.get_wt256) {
        ul_v220_neural_hooks.get_wt256(p, out256, out_active);
        return;
    }
    if (out256) {
        for (k = 0u; k < UL_NEURAL_WT_SIZE; k++)
            out256[k] = ul_v220_wt_fallback[p].frame256[k];
    }
    if (out_active)
        *out_active = ul_v220_wt_fallback[p].active;
}

typedef struct {
    float    wave[64];
    float    spec[8];
    float    duty01;
    float    formant_ratio;
    float    drive01;
    uint32_t mask_hist;
    uint8_t  mode;
    uint8_t  active;
} ul_pulsar_vis_t;

typedef struct {
    float    node_pos[64];
    float    scan_phase01;
    float    scan_phase_r01;
    float    energy;
    uint8_t  topo;
    uint8_t  touch_req;
    uint8_t  touch_node;
    uint8_t  touch_amp;
    uint8_t  active;
} ul_scanned_vis_t;

typedef struct {
    float   harm[UL_NEURAL_HARM_N];
    float   curve[UL_NEURAL_CURVE_N];
    float   noise_mix;
    float   latent[UL_NEURAL_LATENT_N];
    float   drive01;
    uint8_t model;
    uint8_t npu_active;
    uint8_t active;
} ul_neural_vis_t;

static ul_pulsar_vis_t  ul_pulsar_vis[NPART]  __attribute__((section(".pool")));
static ul_scanned_vis_t ul_scanned_vis[NPART] __attribute__((section(".pool")));
static ul_neural_vis_t  ul_neural_vis[NPART]  __attribute__((section(".pool")));

#endif /* NPART */

#endif /* UNLEASHED_UL_V220_ENGINES_H */

/* ============================================================================
 * 240x241 AA Vector Visualizers & Touch Hooks (enabled inside ui_graph.c)
 * ============================================================================ */
#if defined(T_SURF) && !defined(UNLEASHED_UL_V220_ENGINES_UI_H)
#define UNLEASHED_UL_V220_ENGINES_UI_H

static int32_t ul_v220_pane_w(void)
{
#ifdef UL_VIEW_H
    return (cv_w > 0u) ? (int32_t)cv_w : (ul_is_hd() ? (int32_t)ul_half_w() : 240);
#else
    return 240;
#endif
}

static void ul_v220_disc(int32_t cx, int32_t cy, int32_t r, uint16_t fill, uint16_t under)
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

static void ul_v220_ring(int32_t cx, int32_t cy, int32_t r, uint16_t col)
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

/* ----------------------------------------------------------------------------
 * #65 ENG_PULSAR Visuals (240x241 Left & Right)
 * ---------------------------------------------------------------------------- */
static void ul_pulsar_draw_left(const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    const ul_pulsar_vis_t *pv = &ul_pulsar_vis[ti % NPART];
    uint32_t mode = (uint32_t)clamp(t->p[P_E0], 0, PLS_MODE_N - 1);
    float duty = pv->active ? pv->duty01 : (0.06f + 0.94f * ((float)clamp(t->p[P_E1], 0, 127) / 127.0f));
    float frm = pv->active ? pv->formant_ratio : (0.5f + 15.5f * ((float)clamp(t->p[P_E2], 0, 127) / 127.0f));
    float shp01 = (float)clamp(t->p[P_E3], 0, 127) / 127.0f;
    int32_t W = ul_v220_pane_w();
    int32_t hd = (W >= 340), hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10, inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t mask_h = hd_f ? 28 : 22;
    int32_t foot_h = hd_f ? 24 : 18;
    int32_t box_x = pad, box_y = hdr_div + 5, box_w = inner_w;
    int32_t box_h = h >= 120 ? (h - box_y - mask_h - foot_h - 10) : (h > 90 ? (h - box_y - foot_h - 6) : 44);
    int32_t mid_y, amp_h, duty_px, px, py;
    uint32_t i;
    char hdr[32];

    if (box_h < 36) box_h = 36;
    mid_y = box_y + box_h / 2 + 4;
    amp_h = (box_h - (hd_f ? 28 : 24)) / 2;
    if (amp_h < 8) amp_h = 8;
    duty_px = clamp((int32_t)(duty * (float)(box_w - 8)), 6, box_w - 8);
    px = box_x + 4;
    py = mid_y;

#ifdef UL_VIEW_H
    cv_text_on(pad + 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, "PULSAR TRAIN", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, N_PULSAR_MODE[mode], T_ACCENT, T_SURF);
#else
    cv_text_on(pad + 2, 5, &AF_S, "PULSAR TRAIN", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, 5, &AF_S, N_PULSAR_MODE[mode], T_ACCENT, T_SURF);
#endif
    cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

    cv_rrect(box_x, box_y, box_w, box_h, 4, T_BG, T_SURF);
    /* Duty gate bar along top of period frame */
    cv_rrect(box_x + 4, box_y + 4, box_w - 8, hd_f ? 8 : 7, 2, T_RAISE, T_BG);
    cv_rrect(box_x + 4, box_y + 4, duty_px, hd_f ? 8 : 7, 2, c, T_RAISE);
    cv_rect(box_x + 4 + duty_px, box_y + 13, 1, box_h - 17, ux_mix(T_BG, T_ACCENT, 45));
    cv_rect(box_x + 4, mid_y, box_w - 8, 1, T_RAISE);

    for (i = 0u; i < 64u; i++) {
        int32_t x = box_x + 4 + (int32_t)i * (box_w - 9) / 63;
        float y_val;
        if (pv->active) {
            y_val = fm_clampf(pv->wave[i], -1.0f, 1.0f);
        } else {
            float p = (float)i * (1.0f / 63.0f);
            if (p < duty) {
                float u = p / duty;
                float win = 0.5f - 0.5f * fm_cosf(FM_TWO_PI * u);
                if (shp01 > 0.5f)
                    win = win * (1.0f - (shp01 - 0.5f) * 0.7f) + fm_expf(-4.0f * u) * fm_sin_turns(u * 0.5f) * ((shp01 - 0.5f) * 1.4f);
                if (mode == PLS_VOWEL_3F) {
                    y_val = (0.55f * fm_sin_turns(u * (1.6f + frm * 0.25f)) +
                             0.30f * fm_sin_turns(u * (3.2f + frm * 0.35f)) +
                             0.18f * fm_sin_turns(u * 6.5f)) * win;
                } else if (mode == PLS_BURST_SUB) {
                    float ph_c = u * frm + 0.35f * shp01 * fm_sin_turns(u * frm * (1.0f + 2.0f * shp01));
                    y_val = fm_sin_turns(ph_c) * win;
                } else {
                    y_val = fm_sin_turns(u * frm) * win;
                }
            } else {
                y_val = 0.0f;
            }
        }
        int32_t y = clamp(mid_y - (int32_t)(y_val * (float)amp_h), box_y + 15, box_y + box_h - 5);
        if (i > 0u)
            cv_line_t(px, py, x, y, T_ACCENT, 2);
        px = x;
        py = y;
    }

    /* Mask trigger dots row */
    if (h >= 120) {
        int32_t dy = box_y + box_h + 6;
        uint32_t mhist = pv->active ? pv->mask_hist : 0xFFFFu;
        int32_t lbl_w = hd_f ? 62 : 48;
        int32_t dstep = (inner_w - lbl_w - 6) / 16;
        cv_rrect(pad, dy, inner_w, mask_h, 3, T_BG, T_SURF);
        cv_text_on(pad + 6, dy + (mask_h - (hd_f ? 16 : 10)) / 2, &AF_S, "MASK", T_MID, T_BG);
        for (i = 0u; i < 16u; i++) {
            int hit = (int)((mhist >> (15u - i)) & 1u);
            int32_t dx = pad + lbl_w + (int32_t)i * dstep + dstep / 2;
            ul_v220_disc(dx, dy + mask_h / 2, hit ? (hd ? 4 : 3) : 2, hit ? T_ACCENT : T_DIM, T_BG);
        }
    }

    if (mode == PLS_VOWEL_3F) {
        static const char *const VOW_LBL[5] = {"A", "E", "I", "O", "U"};
        uint32_t vi_lbl = (uint32_t)clamp((int32_t)((float)clamp(t->p[P_E2], 0, 127) * (4.0f / 127.0f) + 0.5f), 0, 4);
        str_cpy(hdr, "DTY:", sizeof hdr);
        fmt_int(hdr + 4, (int32_t)(duty * 100.0f + 0.5f));
        str_cpy(hdr + str_len(hdr), "%  VOW:", sizeof hdr - str_len(hdr));
        str_cpy(hdr + str_len(hdr), VOW_LBL[vi_lbl], sizeof hdr - str_len(hdr));
    } else {
        str_cpy(hdr, "DTY:", sizeof hdr);
        fmt_int(hdr + 4, (int32_t)(duty * 100.0f + 0.5f));
        str_cpy(hdr + str_len(hdr), "%  FRM:", sizeof hdr - str_len(hdr));
        fmt_int(hdr + str_len(hdr), (int32_t)(frm * 10.0f + 0.5f));
    }
    cv_text_on(pad + 2, h - (hd_f ? 22 : 16), &AF_S, hdr, T_MID, T_SURF);
    cv_text_r(W - pad - 2, h - (hd_f ? 22 : 16), &AF_S, pv->active ? "LIVE" : "IDLE", pv->active ? T_OK : T_DIM, T_SURF);
}

static void ul_pulsar_draw_right(const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    const ul_pulsar_vis_t *pv = &ul_pulsar_vis[ti % NPART];
    uint32_t mode = (uint32_t)clamp(t->p[P_E0], 0, PLS_MODE_N - 1);
    float frm01 = (float)clamp(t->p[P_E2], 0, 127) / 127.0f;
    float shp01 = (float)clamp(t->p[P_E3], 0, 127) / 127.0f;
    float drv01 = (float)clamp(t->p[P_E7], 0, 127) / 127.0f;
    int32_t W = ul_v220_pane_w();
    int32_t hd = (W >= 340), hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10, inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t sy = hdr_div + 5;
    int32_t row_h = hd_f ? 28 : 20, row_step = hd_f ? 34 : 24;
    int32_t sh = h >= 220 ? (h - sy - (4 * row_step + 14)) : (h > 160 ? 96 : 64);
    int32_t bstep = (inner_w - 16) / 8;
    int32_t bw = bstep > 8 ? (bstep - (hd ? 10 : 7)) : 12;
    int32_t bx0 = pad + (inner_w - (8 * bstep - (hd ? 10 : 7))) / 2;
    uint32_t i;
    char b[24];

    if (sh < 48) sh = 48;
#ifdef UL_VIEW_H
    cv_text_on(pad + 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, "FORMANT SPECTRUM", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, N_PULSAR_MODE[mode], c, T_SURF);
#else
    cv_text_on(pad + 2, 5, &AF_S, "FORMANT SPECTRUM", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, 5, &AF_S, N_PULSAR_MODE[mode], c, T_SURF);
#endif
    cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

    cv_rrect(pad, sy, inner_w, sh, 4, T_BG, T_SURF);
    cv_rect(pad + 6, sy + sh - 10, inner_w - 12, 1, T_RAISE);
    for (i = 0u; i < 8u; i++) {
        float lvl;
        if (pv->active) {
            lvl = fm_clampf(pv->spec[i], 0.04f, 1.0f);
        } else if (mode == PLS_VOWEL_3F) {
            static const float VF[5][3] = {
                { 730.0f, 1090.0f, 2440.0f },
                { 530.0f, 1840.0f, 2480.0f },
                { 270.0f, 2290.0f, 3010.0f },
                { 570.0f,  840.0f, 2410.0f },
                { 300.0f,  870.0f, 2240.0f },
            };
            float vp = frm01 * 4.0f;
            uint32_t v0 = (uint32_t)vp;
            if (v0 >= 4u) v0 = 3u;
            float vf = vp - (float)v0;
            float tr = 0.84f + 0.34f * shp01;
            float f1 = (VF[v0][0] + vf * (VF[v0 + 1u][0] - VF[v0][0])) * tr;
            float f2 = (VF[v0][1] + vf * (VF[v0 + 1u][1] - VF[v0][1])) * tr;
            float f3 = (VF[v0][2] + vf * (VF[v0 + 1u][2] - VF[v0][2])) * tr;
            float b1 = fm_clampf(fm_log2f(f1 / 180.0f) * 1.507f, 0.2f, 7.2f);
            float b2 = fm_clampf(fm_log2f(f2 / 180.0f) * 1.507f, 0.2f, 7.2f);
            float b3 = fm_clampf(fm_log2f(f3 / 180.0f) * 1.507f, 0.2f, 7.2f);
            float d1 = (float)i - b1, d2 = (float)i - b2, d3 = (float)i - b3;
            float e = fm_expf(-1.25f * d1 * d1) + 0.72f * fm_expf(-1.15f * d2 * d2) + 0.46f * fm_expf(-1.05f * d3 * d3);
            lvl = fm_clampf(0.06f + 0.90f * e, 0.04f, 1.0f);
        } else {
            float center = 1.0f + frm01 * 6.2f;
            float d = (float)i - center;
            lvl = fm_expf(-0.35f * d * d) * 0.85f + 0.10f / (float)(i + 1u);
            if (mode == PLS_BURST_SUB) {
                float sb = 0.22f * (shp01 + drv01) * fm_expf(-0.18f * (d - 1.5f) * (d - 1.5f));
                lvl = fm_clampf(lvl + sb, 0.04f, 1.0f);
            }
        }
        int32_t bh = clamp((int32_t)(lvl * (float)(sh - 22)), 4, sh - 22);
        int32_t bx = bx0 + (int32_t)i * bstep;
        uint16_t bc = (lvl > 0.68f) ? T_ACCENT : c;
        cv_rrect(bx, sy + sh - 11 - bh, bw, bh, 2, bc, T_BG);
    }

    if (h >= 160) {
        static const char *const LBL[4] = {"DUTY", "MASK", "JITT", "DRIV"};
        static const uint8_t PID[4] = {P_E1, P_E4, P_E5, P_E7};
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
            cv_rrect(trk_x + 2, ry + (row_h - 6) / 2, fw, 6, 1, (i == 3u && drv01 > 0.6f) ? T_ACCENT : c, T_RAISE);
            fmt_int(b, (val * 100) / 127);
            str_cpy(b + str_len(b), "%", 2);
            cv_text_r(pad + inner_w - 6, ty, &AF_S, b, T_TEXT, T_BG);
        }
    }
}

/* ----------------------------------------------------------------------------
 * #66 ENG_SCANNED Visuals & Touch-to-Pluck Hook (240x241 or 400x414 HD)
 * ---------------------------------------------------------------------------- */
static void ul_scanned_draw_left(const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    const ul_scanned_vis_t *sv = &ul_scanned_vis[ti % NPART];
    uint32_t topo = (uint32_t)clamp(t->p[P_E0], 0, SCN_TOPO_N - 1);
    int32_t W = ul_v220_pane_w();
    int32_t hd = (W >= 340), hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10, inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t foot_h = hd_f ? 24 : 18;
    int32_t px0 = pad, py0 = hdr_div + 5, pw = inner_w;
    int32_t ph = h > 80 ? (h - py0 - foot_h - 4) : 50;
    int32_t cx = px0 + pw / 2, cy = py0 + ph / 2;
    uint32_t i;
    char b[24];

    if (ph < 40) ph = 40;
#ifdef UL_VIEW_H
    cv_text_on(pad + 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, "SCANNED MEMBRANE", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, N_SCANNED_TOPO[topo], T_ACCENT, T_SURF);
#else
    cv_text_on(pad + 2, 5, &AF_S, "SCANNED MEMBRANE", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, 5, &AF_S, N_SCANNED_TOPO[topo], T_ACCENT, T_SURF);
#endif
    cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);
    cv_rrect(px0, py0, pw, ph, 4, T_BG, T_SURF);

    if (topo == SCN_TORUS || topo == SCN_MEMB2D) {
        /* 8x8 perspective-deformed 2D membrane mesh */
        int32_t gx[64], gy[64];
        int32_t r, col_i;
        float sx = (float)(pw - (hd ? 68 : 44)) / 7.0f;
        float sy_step = (float)(ph - (hd ? 68 : 44)) / 7.0f;
        int32_t ox = px0 + (hd ? 34 : 22), oy = py0 + (hd ? 34 : 24);
        for (r = 0; r < 8; r++) {
            for (col_i = 0; col_i < 8; col_i++) {
                uint32_t idx = (uint32_t)(r * 8 + col_i);
                float d = sv->active ? fm_clampf(sv->node_pos[idx], -1.0f, 1.0f)
                                     : 0.25f * fm_sin_turns((float)col_i * 0.18f) * fm_sin_turns((float)r * 0.18f);
                float tilt = ((float)r - 3.5f) * (hd ? 4.5f : 3.0f);
                gx[idx] = clamp(ox + (int32_t)((float)col_i * sx + tilt), px0 + 4, px0 + pw - 5);
                gy[idx] = clamp(oy + (int32_t)((float)r * sy_step - d * (hd ? 28.0f : 18.0f)), py0 + 4, py0 + ph - 5);
            }
        }
        for (r = 0; r < 8; r++) {
            for (col_i = 0; col_i < 8; col_i++) {
                uint32_t idx = (uint32_t)(r * 8 + col_i);
                if (col_i < 7)
                    cv_line(gx[idx], gy[idx], gx[idx + 1u], gy[idx + 1u], ux_mix(T_BG, c, 65));
                if (r < 7)
                    cv_line(gx[idx], gy[idx], gx[idx + 8u], gy[idx + 8u], ux_mix(T_BG, T_THEME, 55));
                ul_v220_disc(gx[idx], gy[idx], hd ? 2 : 1, T_TEXT, T_BG);
            }
        }
        /* Scanner cursor dot on 8x8 path */
        {
            uint32_t sn = (uint32_t)(sv->scan_phase01 * 64.0f) & 63u;
            ul_v220_ring(gx[sn], gy[sn], hd ? 8 : 6, T_ACCENT);
            ul_v220_disc(gx[sn], gy[sn], hd ? 4 : 3, T_ACCENT, T_BG);
        }
    } else {
        /* 64-node closed circular / pinned ring */
        int32_t base_r = (ph < pw ? ph : pw) * 34 / 100;
        int32_t px_a[64], py_a[64];
        ul_v220_ring(cx, cy, base_r, T_RAISE);
        for (i = 0u; i < 64u; i++) {
            float th = (float)i * (1.0f / 64.0f);
            float cs = fm_cosf(th * FM_TWO_PI);
            float sn = fm_sin_turns(th);
            float disp = sv->active ? fm_clampf(sv->node_pos[i], -1.0f, 1.0f)
                                    : 0.22f * fm_sin_turns(th * 3.0f);
            float rr = (float)base_r + disp * (float)(base_r * 38 / 100);
            if (rr < 8.0f) rr = 8.0f;
            px_a[i] = clamp(cx + (int32_t)(cs * rr), px0 + 4, px0 + pw - 5);
            py_a[i] = clamp(cy + (int32_t)(sn * rr), py0 + 4, py0 + ph - 5);
        }
        for (i = 0u; i < 64u; i++) {
            uint32_t nxt = (i + 1u) & 63u;
            if (topo == SCN_PINNED && i == 63u) continue;
            cv_line_t(px_a[i], py_a[i], px_a[nxt], py_a[nxt], c, 2);
        }
        {
            uint32_t s0 = (uint32_t)(sv->scan_phase01 * 64.0f) & 63u;
            uint32_t s1 = (uint32_t)(sv->scan_phase_r01 * 64.0f) & 63u;
            ul_v220_ring(px_a[s0], py_a[s0], hd ? 8 : 6, T_ACCENT);
            ul_v220_disc(px_a[s0], py_a[s0], hd ? 4 : 3, T_ACCENT, T_BG);
            if (t->p[P_E6] > 6)
                ul_v220_disc(px_a[s1], py_a[s1], hd ? 3 : 2, T_THEME, T_BG);
        }
    }

    str_cpy(b, "ENG:", sizeof b);
    fmt_int(b + 4, clamp((int32_t)(sv->energy * 100.0f), 0, 100));
    str_cpy(b + str_len(b), "%", 2);
    cv_text_on(pad + 2, h - (hd_f ? 22 : 16), &AF_S, "TOUCH TO PLUCK", T_MID, T_SURF);
    cv_text_r(W - pad - 2, h - (hd_f ? 22 : 16), &AF_S, b, sv->active ? T_ACCENT : T_DIM, T_SURF);
}

static void ul_scanned_draw_right(const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    const ul_scanned_vis_t *sv = &ul_scanned_vis[ti % NPART];
    int32_t W = ul_v220_pane_w();
    int32_t hd = (W >= 340), hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10, inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t wy = hdr_div + 5;
    int32_t row_h = hd_f ? 28 : 20, row_step = hd_f ? 34 : 24;
    int32_t wh = h >= 220 ? (h - wy - (4 * row_step + 14)) : (h > 160 ? 86 : 56);
    int32_t mid_y, amp_h, px, py;
    uint32_t i;
    char b[24];

    if (wh < 48) wh = 48;
    mid_y = wy + wh / 2;
    amp_h = (wh - 12) / 2;
    px = pad + 4;
    py = mid_y;

#ifdef UL_VIEW_H
    cv_text_on(pad + 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, "64-MASS SCANNER", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, N_SCANNED_TOPO[clamp(t->p[P_E0], 0, SCN_TOPO_N - 1)], c, T_SURF);
#else
    cv_text_on(pad + 2, 5, &AF_S, "64-MASS SCANNER", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, 5, &AF_S, N_SCANNED_TOPO[clamp(t->p[P_E0], 0, SCN_TOPO_N - 1)], c, T_SURF);
#endif
    cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

    cv_rrect(pad, wy, inner_w, wh, 4, T_BG, T_SURF);
    cv_rect(pad + 4, mid_y, inner_w - 8, 1, T_RAISE);
    for (i = 0u; i < 64u; i++) {
        int32_t x = pad + 4 + (int32_t)i * (inner_w - 9) / 63;
        float d = sv->active ? fm_clampf(sv->node_pos[i], -1.0f, 1.0f) : 0.25f * fm_sin_turns((float)i / 32.0f);
        int32_t y = clamp(mid_y - (int32_t)(d * (float)amp_h), wy + 4, wy + wh - 5);
        if (i > 0u) cv_line_t(px, py, x, y, T_ACCENT, 2);
        px = x; py = y;
    }

    if (h >= 160) {
        static const char *const LBL[4] = {"STIF", "DAMP", "EXCT", "BODY"};
        static const uint8_t PID[4] = {P_E1, P_E2, P_E3, P_E7};
        int32_t y0 = wy + wh + 8;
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
            cv_rrect(trk_x + 2, ry + (row_h - 6) / 2, fw, 6, 1, c, T_RAISE);
            fmt_int(b, (val * 100) / 127);
            str_cpy(b + str_len(b), "%", 2);
            cv_text_r(pad + inner_w - 6, ty, &AF_S, b, T_TEXT, T_BG);
        }
    }
}

static int ul_scanned_touch(int32_t kind, int32_t rx, int32_t ry, int32_t gw, int32_t gh)
{
    uint32_t ti = song.sel % NTRK;
    const track_t *t = &trk[ti];
    int32_t W = gw > 0 ? (gw >= 480 ? gw / 2 : gw) : ul_v220_pane_w();
    int32_t hd = (W >= 340), hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10, hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t foot_h = hd_f ? 24 : 18;
    int32_t px0 = pad, py0 = hdr_div + 5, pw = W - 2 * pad;
    int32_t ph = gh > 80 ? (gh - py0 - foot_h - 4) : 50;
    uint32_t topo = (uint32_t)clamp(t->p[P_E0], 0, SCN_TOPO_N - 1);

    if (kind != UL_TOUCH_DOWN && kind != UL_TOUCH_MOVE)
        return 0;
    if (rx < px0 || rx >= px0 + pw || ry < py0 || ry >= py0 + ph)
        return 0;

    uint8_t node = 0u;
    if (topo == SCN_TORUS || topo == SCN_MEMB2D) {
        int32_t col_i = clamp(((rx - px0) * 8) / pw, 0, 7);
        int32_t row_i = clamp(((ry - py0) * 8) / ph, 0, 7);
        node = (uint8_t)(row_i * 8 + col_i);
    } else {
        float dx = (float)(rx - (px0 + pw / 2));
        float dy = (float)(ry - (py0 + ph / 2));
        /* Fast quadrant atan2 approximation in [0, 1) turns */
        float ax = dx < 0.0f ? -dx : dx;
        float ay = dy < 0.0f ? -dy : dy;
        float mx = ax > ay ? ax : ay;
        float mn = ax < ay ? ax : ay;
        float ang = (mx > 1e-4f) ? (mn / mx) * 0.125f : 0.0f;
        if (ay > ax) ang = 0.25f - ang;
        if (dx < 0.0f) ang = 0.5f - ang;
        if (dy < 0.0f) ang = 1.0f - ang;
        node = (uint8_t)((uint32_t)(ang * 64.0f) & 63u);
    }

    ul_scanned_vis[ti % NPART].touch_node = node;
    ul_scanned_vis[ti % NPART].touch_amp = (kind == UL_TOUCH_DOWN) ? 115u : 68u;
    ul_scanned_vis[ti % NPART].touch_req = 1u;
    ui.force = 1;
    return 1;
}

/* ----------------------------------------------------------------------------
 * #67 ENG_NEURAL Visuals (240x241 or 400x414 HD Left & Right)
 * ---------------------------------------------------------------------------- */
static void ul_neural_draw_left(const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    const ul_neural_vis_t *nv = &ul_neural_vis[ti % NPART];
    uint32_t model = (uint32_t)clamp(t->p[P_E0], 0, NRL_MODEL_N - 1);
    float morph01 = (float)clamp(t->p[P_E1], 0, 127) / 127.0f;
    float bright01 = (float)clamp(t->p[P_E4], 0, 127) / 127.0f;
    int32_t W = ul_v220_pane_w();
    int32_t hd = (W >= 340), hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10, inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t badge_h = hd_f ? 28 : 22, foot_h = hd_f ? 24 : 18;
    int32_t hy = hdr_div + 5;
    int32_t hh = h >= 120 ? (h - hy - badge_h - foot_h - 10) : (h > 90 ? (h - hy - foot_h - 6) : 44);
    int32_t bstep = (inner_w - 12) / 16;
    int32_t bw = bstep > 4 ? (bstep - 4) : 7;
    int32_t bx0 = pad + (inner_w - (16 * bstep - 4)) / 2;
    uint32_t i;
    char b[28];

    if (hh < 36) hh = 36;
#ifdef UL_VIEW_H
    cv_text_on(pad + 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, "DDSP HARMONICS", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, N_NEURAL_MODEL[model], T_ACCENT, T_SURF);
#else
    cv_text_on(pad + 2, 5, &AF_S, "DDSP HARMONICS", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, 5, &AF_S, N_NEURAL_MODEL[model], T_ACCENT, T_SURF);
#endif
    cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

    cv_rrect(pad, hy, inner_w, hh, 4, T_BG, T_SURF);
    cv_rect(pad + 6, hy + hh - 8, inner_w - 12, 1, T_RAISE);
    for (i = 0u; i < 16u; i++) {
        float mag;
        if (nv->active) {
            mag = fm_clampf(nv->harm[i], 0.02f, 1.0f);
        } else {
            float decay = fm_expf(-0.22f * (1.25f - bright01) * (float)i);
            float mod = 0.5f + 0.5f * fm_sin_turns((float)i * (0.14f + 0.18f * morph01));
            mag = fm_clampf(decay * (0.55f + 0.45f * mod), 0.04f, 1.0f);
        }
        int32_t bh = clamp((int32_t)(mag * (float)(hh - 20)), 3, hh - 20);
        int32_t bx = bx0 + (int32_t)i * bstep;
        cv_rrect(bx, hy + hh - 9 - bh, bw, bh, 1, (i == 0u || mag > 0.72f) ? T_ACCENT : c, T_BG);
    }

    if (h >= 120) {
        int32_t by = hy + hh + 6;
        uint32_t hex_act = 0u;
        float hex_l[4] = {0};
        ul_v220_get_hexagon_latent(ti % NPART, hex_l, &hex_act);
        int is_hex = (nv->npu_active || hex_act);
        int32_t pill_w = inner_w - (hd_f ? 96 : 82);
        int32_t pill_h = badge_h - 6;
        cv_rrect(pad, by, inner_w, badge_h, 3, T_BG, T_SURF);
        cv_rrect(pad + 4, by + 3, pill_w, pill_h, 2, is_hex ? T_ACCENT : T_RAISE, T_BG);
        cv_text_in(pad + 4, by + 3 + (pill_h - (hd_f ? 16 : 10)) / 2, pill_w, &AF_S,
                   ul_v220_neural_hooks.ddsp_step ? "RTNeural / HEXAGON" : "DDSP-C / HEXAGON",
                   is_hex ? T_INK : T_TEXT, is_hex ? T_ACCENT : T_RAISE);
        str_cpy(b, is_hex ? "NPU ON" : "LOCAL", sizeof b);
        cv_text_r(pad + inner_w - 6, by + (badge_h - (hd_f ? 16 : 10)) / 2, &AF_S, b, is_hex ? T_OK : T_MID, T_BG);
    }

    str_cpy(b, "NOISE:", sizeof b);
    fmt_int(b + 6, (int32_t)((nv->active ? nv->noise_mix : (float)t->p[P_E3] / 127.0f) * 100.0f));
    str_cpy(b + str_len(b), "%", 2);
    cv_text_on(pad + 2, h - (hd_f ? 22 : 16), &AF_S, b, T_MID, T_SURF);
    cv_text_r(W - pad - 2, h - (hd_f ? 22 : 16), &AF_S, nv->active ? "ACTIVE" : "READY", nv->active ? T_OK : T_DIM, T_SURF);
}

static void ul_neural_draw_right(const track_t *t, uint16_t c, int32_t h)
{
    uint32_t ti = trk_index(t) % NTRK;
    const ul_neural_vis_t *nv = &ul_neural_vis[ti % NPART];
    float drv01 = (float)clamp(t->p[P_E5], 0, 127) / 127.0f;
    float morph01 = (float)clamp(t->p[P_E1], 0, 127) / 127.0f;
    int32_t W = ul_v220_pane_w();
    int32_t hd = (W >= 340), hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10, inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t cy0 = hdr_div + 5;
    int32_t row_h = hd_f ? 24 : 15, row_step = hd_f ? 28 : 18;
    int32_t ch = h >= 220 ? (h - cy0 - (4 * row_step + (hd_f ? 36 : 28))) : (h > 160 ? 104 : 64);
    int32_t mid_y, mid_x, amp_y, px, py;
    uint32_t i;

    if (ch < 48) ch = 48;
    mid_y = cy0 + ch / 2;
    mid_x = pad + inner_w / 2;
    amp_y = (ch - 14) / 2;
    px = pad + 6;
    py = mid_y;

#ifdef UL_VIEW_H
    cv_text_on(pad + 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, "NEURAL WAVESHAPER", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, ul_v220_neural_hooks.ddsp_step ? "RTNeural" : "C-MLP", T_ACCENT, T_SURF);
#else
    cv_text_on(pad + 2, 5, &AF_S, "NEURAL WAVESHAPER", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, 5, &AF_S, ul_v220_neural_hooks.ddsp_step ? "RTNeural" : "C-MLP", T_ACCENT, T_SURF);
#endif
    cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

    cv_rrect(pad, cy0, inner_w, ch, 4, T_BG, T_SURF);
    cv_rect(pad + 6, mid_y, inner_w - 12, 1, T_RAISE);
    cv_rect(mid_x, cy0 + 6, 1, ch - 12, T_RAISE);
    for (i = 0u; i < UL_NEURAL_CURVE_N; i++) {
        float x_in = -1.0f + 2.0f * (float)i / (float)(UL_NEURAL_CURVE_N - 1u);
        float y_out;
        if (nv->active) {
            y_out = fm_clampf(nv->curve[i], -1.0f, 1.0f);
        } else {
            float g = 1.0f + 3.2f * drv01;
            y_out = fm_tanhf(x_in * g + 0.25f * morph01 * fm_sin_pi(x_in * FM_PI));
        }
        int32_t x = pad + 6 + (int32_t)i * (inner_w - 13) / (int32_t)(UL_NEURAL_CURVE_N - 1u);
        int32_t y = clamp(mid_y - (int32_t)(y_out * (float)amp_y), cy0 + 5, cy0 + ch - 6);
        if (i > 0u) cv_line_t(px, py, x, y, T_ACCENT, 2);
        px = x; py = y;
    }

    if (h >= 160) {
        static const char *const LL[4] = {"L0", "L1", "L2", "L3"};
        int32_t ly0 = cy0 + ch + 10;
        int32_t trk_x = pad + (hd_f ? 42 : 30);
        int32_t trk_w = inner_w - (hd_f ? 52 : 44);
        int32_t trk_mid = trk_x + trk_w / 2;
        int32_t half_s = trk_w / 2 - 2;
        cv_text_on(pad + 2, ly0, &AF_S, "LATENT MORPH VECTOR", T_MID, T_SURF);
        for (i = 0u; i < 4u; i++) {
            int32_t ry = ly0 + (hd_f ? 24 : 16) + (int32_t)i * row_step;
            float lv = nv->active ? fm_clampf(nv->latent[i], -1.0f, 1.0f)
                                  : ((float)t->p[P_E1 + i] / 63.5f - 1.0f);
            int32_t px_b = trk_mid + (int32_t)(lv * (float)half_s);
            int32_t lx = px_b < trk_mid ? px_b : trk_mid;
            int32_t lw = px_b < trk_mid ? (trk_mid - px_b) : (px_b - trk_mid);
            int32_t ty = ry + (row_h - (hd_f ? 16 : 10)) / 2;
            if (lw < 2) lw = 2;
            if (ry + row_h > h - 4) break;
            cv_rrect(pad, ry, inner_w, row_h, 2, T_BG, T_SURF);
            cv_text_on(pad + 6, ty, &AF_S, LL[i], T_MID, T_BG);
            cv_rrect(trk_x, ry + (row_h - 8) / 2, trk_w, 8, 2, T_RAISE, T_BG);
            cv_rect(trk_mid, ry + (row_h - 8) / 2, 1, 8, T_MID);
            cv_rrect(lx, ry + (row_h - 6) / 2, lw, 6, 1, lv < 0.0f ? T_ACCENT : c, T_RAISE);
        }
    }
}

#ifdef UNLEASHED_ENG_PLATE_2D_C
/* ----------------------------------------------------------------------------
 * #82 ENG_PLATE_2D Material Diagram (Cajon WOODBX, Quijada RATTLE, Circular & Chladni)
 * ---------------------------------------------------------------------------- */
static void ul_plate2d_draw_left(const track_t *t, uint16_t c, int32_t h)
{
    uint32_t mat = (uint32_t)clamp((int32_t)t->p[P_E0], 0, (int32_t)P2D_MAT_N - 1);
    float strk01 = (float)clamp((int32_t)t->p[P_E3], 0, 127) * (1.0f / 127.0f);
    float inha01 = (float)clamp((int32_t)t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    float pkp01  = (float)clamp((int32_t)t->p[P_E6], 0, 127) * (1.0f / 127.0f);
    int32_t W = ul_v220_pane_w();
    int32_t hd = (W >= 340), hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10, inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t foot_h = hd_f ? 24 : 18;
    int32_t px0 = pad, py0 = hdr_div + 5, pw = inner_w;
    int32_t ph = h > 80 ? (h - py0 - foot_h - 4) : 48;
    int32_t cx, cy, sx, sy, kx, ky;
    int is_afro = (mat == P2D_MAT_WOODBX || mat == P2D_MAT_RATTLE);
    const char *badge = (mat == P2D_MAT_WOODBX) ? "CAJON WOODBOX"
                      : (mat == P2D_MAT_RATTLE) ? "QUIJADA RATTLE"
                      : (p2d_is_circular(mat) ? "CIRC MEMBRANE" : "CHLADNI PLATE");
    char fbuf[28];

    if (ph < 40) ph = 40;
    cx = px0 + pw / 2;
    cy = py0 + ph / 2 + (hd_f ? 8 : 5);

#ifdef UL_VIEW_H
    cv_text_on(pad + 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, "PLATE-2D BODY", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, N_P2D_MATERIAL[mat], T_ACCENT, T_SURF);
#else
    cv_text_on(pad + 2, 5, &AF_S, "PLATE-2D BODY", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, 5, &AF_S, N_P2D_MATERIAL[mat], T_ACCENT, T_SURF);
#endif
    cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);
    cv_rrect(px0, py0, pw, ph, 4, T_BG, T_SURF);

    /* Top Material Badge inside canvas */
    {
        int32_t bw = clamp(pw - 16, 120, hd ? 186 : 132);
        int32_t bh = hd_f ? 22 : 16;
        uint16_t bbg = is_afro ? T_ACCENT : T_RAISE;
        uint16_t bfg = is_afro ? T_INK : T_TEXT;
        cv_rrect(px0 + 8, py0 + 6, bw, bh, 3, bbg, T_BG);
        cv_text_in(px0 + 8, py0 + 6 + (bh - (hd_f ? 16 : 10)) / 2, bw, &AF_S, badge, bfg, bbg);
    }

    if (mat == P2D_MAT_WOODBX) {
        /* Afro-Peruvian Cajon box: resonant cabinet + tapa soundboard + bass port + snare bordones */
        int32_t bw = clamp(pw * 58 / 100, 96, 230);
        int32_t bh = clamp(ph * 66 / 100, 56, 220);
        int32_t bx = cx - bw / 2, by = cy - bh / 2 + 4;
        int32_t port_r = clamp(bw / 6, 8, 28);
        int32_t i;
        /* Perspective depth side + top bezel */
        cv_rrect(bx + 6, by - 6, bw, bh, 4, ux_mix(T_BG, c, 32), T_BG);
        cv_rrect(bx, by, bw, bh, 4, ux_mix(T_BG, T_THEME, 18), T_BG);
        cv_frame(bx, by, bw, bh, c);
        cv_frame(bx + 6, by + 6, bw - 12, bh - 12, ux_mix(T_BG, c, 55));
        /* Helmholtz bass soundhole port (lower-center) */
        ul_v220_disc(cx, by + bh * 62 / 100, port_r, T_BG, T_BG);
        ul_v220_ring(cx, by + bh * 62 / 100, port_r, T_ACCENT);
        /* Internal bordon snare wires + box cavity resonance lines */
        for (i = 0; i < 4; i++) {
            int32_t wx = bx + 14 + (bw - 28) * i / 3;
            cv_line(wx, by + 10, wx, by + bh / 2 - 4, ux_mix(T_BG, T_ACCENT, 60));
        }
        cv_line(bx + 8, by + bh / 3, bx + bw - 9, by + bh / 3, ux_mix(T_BG, T_MID, 55));
        sx = bx + 12 + (int32_t)(strk01 * (float)(bw - 24));
        sy = by + 14 + (int32_t)(strk01 * (float)(bh / 2));
        kx = bx + bw - 14 - (int32_t)(pkp01 * (float)(bw - 28));
        ky = by + bh * 70 / 100;
    } else if (mat == P2D_MAT_RATTLE) {
        /* Afro-Peruvian Quijada jawbone: U-shaped mandible arms, molar teeth nodes & buzz bar */
        int32_t span_w = clamp(pw * 68 / 100, 100, 260);
        int32_t span_h = clamp(ph * 60 / 100, 50, 200);
        int32_t left_x = cx - span_w / 2, right_x = cx + span_w / 2;
        int32_t top_y = cy - span_h / 2 + 6, bot_y = cy + span_h / 2 + 2;
        int32_t jaw_w = span_w / 5;
        int32_t i;
        /* U-shaped jawbone arms converging toward rounded chin apex */
        cv_line_t(left_x, top_y, cx - jaw_w, bot_y - 6, c, 3);
        cv_line_t(right_x, top_y, cx + jaw_w, bot_y - 6, c, 3);
        cv_line_t(cx - jaw_w, bot_y - 6, cx + jaw_w, bot_y - 6, T_ACCENT, 3);
        /* Resonating tooth-peg rattle nodes along both arms */
        for (i = 0; i < 6; i++) {
            float u = (float)i / 5.0f;
            int32_t lx = left_x + (int32_t)((float)(cx - jaw_w - left_x) * u);
            int32_t rx = right_x - (int32_t)((float)(right_x - (cx + jaw_w)) * u);
            int32_t ty = top_y + (int32_t)((float)(bot_y - 8 - top_y) * u);
            ul_v220_disc(lx, ty, hd ? 4 : 3, (i & 1) ? T_ACCENT : T_TEXT, T_BG);
            ul_v220_disc(rx, ty, hd ? 4 : 3, (i & 1) ? T_TEXT : T_ACCENT, T_BG);
        }
        /* Buzz vibration bar & shimmer arcs */
        cv_line(left_x + 12, top_y + 10, right_x - 12, top_y + 10, ux_mix(T_BG, T_ACCENT, 65));
        ul_v220_ring(cx, cy + 4, clamp(span_w / 6, 10, 32), ux_mix(T_BG, T_THEME, 55));
        sx = left_x + (int32_t)(strk01 * (float)span_w);
        sy = top_y + 10;
        kx = cx + (int32_t)((pkp01 - 0.5f) * (float)jaw_w * 2.0f);
        ky = bot_y - 10;
    } else if (p2d_is_circular(mat)) {
        int32_t rad = clamp((ph < pw ? ph : pw) * 34 / 100, 18, 125);
        ul_v220_ring(cx, cy, rad, c);
        ul_v220_ring(cx, cy, rad * 62 / 100, ux_mix(T_BG, T_THEME, 60));
        ul_v220_ring(cx, cy, rad * 32 / 100, ux_mix(T_BG, T_MID, 50));
        cv_line(cx - rad + 4, cy, cx + rad - 4, cy, T_RAISE);
        cv_line(cx, cy - rad + 4, cx, cy + rad - 4, T_RAISE);
        sx = cx + (int32_t)((strk01 - 0.5f) * (float)rad * 1.4f);
        sy = cy - (int32_t)((0.35f - strk01 * 0.6f) * (float)rad);
        kx = cx - (int32_t)((pkp01 - 0.5f) * (float)rad * 1.2f);
        ky = cy + rad / 3;
    } else {
        int32_t rw = clamp(pw * 66 / 100, 96, 250);
        int32_t rh = clamp(ph * 60 / 100, 56, 200);
        int32_t rx = cx - rw / 2, ry = cy - rh / 2 + 4;
        cv_rrect(rx, ry, rw, rh, 4, ux_mix(T_BG, c, 14), T_BG);
        cv_frame(rx, ry, rw, rh, c);
        /* Chladni nodal diagonals + standing-wave loop */
        cv_line(rx + 6, ry + rh / 2, rx + rw - 7, ry + rh / 2, T_RAISE);
        cv_line(cx, ry + 6, cx, ry + rh - 7, T_RAISE);
        cv_line(rx + 10, ry + 10, rx + rw - 11, ry + rh - 11, ux_mix(T_BG, T_THEME, 55));
        cv_line(rx + 10, ry + rh - 11, rx + rw - 11, ry + 10, ux_mix(T_BG, T_THEME, 55));
        sx = rx + 10 + (int32_t)(strk01 * (float)(rw - 20));
        sy = ry + 12 + (int32_t)((1.0f - inha01) * (float)(rh - 24));
        kx = rx + 10 + (int32_t)(pkp01 * (float)(rw - 20));
        ky = ry + rh - 14;
    }

    /* Strike crosshair (T_ACCENT) & Pickup dot (T_OK) */
    cv_rect(sx - 5, sy, 11, 1, T_ACCENT);
    cv_rect(sx, sy - 5, 1, 11, T_ACCENT);
    ul_v220_disc(kx, ky, hd ? 4 : 3, T_OK, T_BG);

    str_cpy(fbuf, "STRK:", sizeof fbuf);
    fmt_int(fbuf + 5, (int32_t)(strk01 * 100.0f + 0.5f));
    str_cpy(fbuf + str_len(fbuf), "% PK:", sizeof fbuf - str_len(fbuf));
    fmt_int(fbuf + str_len(fbuf), (int32_t)(pkp01 * 100.0f + 0.5f));
    str_cpy(fbuf + str_len(fbuf), "%", sizeof fbuf - str_len(fbuf));
    cv_text_on(pad + 2, h - (hd_f ? 22 : 16), &AF_S, fbuf, T_MID, T_SURF);
    cv_text_r(W - pad - 2, h - (hd_f ? 22 : 16), &AF_S, is_afro ? "AFRO-PERUV" : "2D MODAL",
              is_afro ? T_ACCENT : T_THEME, T_SURF);
}

static void ul_plate2d_draw_right(const track_t *t, uint16_t c, int32_t h)
{
    uint32_t mat = (uint32_t)clamp((int32_t)t->p[P_E0], 0, (int32_t)P2D_MAT_N - 1);
    float mlt01  = (float)clamp((int32_t)t->p[P_E4], 0, 127) * (1.0f / 127.0f);
    float inha01 = (float)clamp((int32_t)t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    int32_t W = ul_v220_pane_w();
    int32_t hd = (W >= 340), hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10, inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t sy = hdr_div + 5;
    int32_t row_h = hd_f ? 28 : 20, row_step = hd_f ? 34 : 24;
    int32_t sh = h >= 220 ? (h - sy - (4 * row_step + 14)) : (h > 160 ? 96 : 64);
    uint32_t k;
    char b[24];

    if (sh < 48) sh = 48;
#ifdef UL_VIEW_H
    cv_text_on(pad + 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, "MODAL SPECTRUM", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, N_P2D_MATERIAL[mat], c, T_SURF);
#else
    cv_text_on(pad + 2, 5, &AF_S, "MODAL SPECTRUM", T_THEME, T_SURF);
    cv_text_r(W - pad - 2, 5, &AF_S, N_P2D_MATERIAL[mat], c, T_SURF);
#endif
    cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

    cv_rrect(pad, sy, inner_w, sh, 4, T_BG, T_SURF);
    cv_rect(pad + 8, sy + sh - 10, inner_w - 16, 1, T_RAISE);
    for (k = 0u; k < P2D_MODES; k++) {
        float ratio = P2D_MODE_RATIOS[mat][k] * (1.0f + 0.12f * inha01 * (float)k);
        float norm_x = fm_clampf((ratio - 0.8f) / 4.2f, 0.0f, 1.0f);
        float amp = fm_clampf((1.0f / (1.0f + 0.45f * (float)k)) * (0.45f + 0.65f * mlt01), 0.12f, 1.0f);
        int32_t bx = pad + 16 + (int32_t)(norm_x * (float)(inner_w - 44));
        int32_t bw = hd ? 16 : 10;
        int32_t bh = clamp((int32_t)(amp * (float)(sh - 24)), 4, sh - 24);
        cv_rrect(bx, sy + sh - 11 - bh, bw, bh, 2, (k == 0u) ? T_ACCENT : c, T_BG);
    }

    if (h >= 160) {
        static const char *const LBL[4] = {"STIF", "DAMP", "MALT", "INHR"};
        static const uint8_t PID[4] = {P_E1, P_E2, P_E4, P_E5};
        int32_t y0 = sy + sh + 8;
        int32_t trk_x = pad + (hd_f ? 62 : 46);
        int32_t trk_w = inner_w - (hd_f ? 120 : 92);
        for (k = 0u; k < 4u; k++) {
            int32_t ry = y0 + (int32_t)k * row_step;
            int32_t val = clamp((int32_t)t->p[PID[k]], 0, 127);
            int32_t fw = clamp((val * (trk_w - 4)) / 127, 2, trk_w - 4);
            int32_t ty = ry + (row_h - (hd_f ? 16 : 10)) / 2;
            if (ry + row_h > h - 4) break;
            cv_rrect(pad, ry, inner_w, row_h, 3, T_BG, T_SURF);
            cv_text_on(pad + 6, ty, &AF_S, LBL[k], T_MID, T_BG);
            cv_rrect(trk_x, ry + (row_h - 8) / 2, trk_w, 8, 2, T_RAISE, T_BG);
            cv_rrect(trk_x + 2, ry + (row_h - 6) / 2, fw, 6, 1, (k == 0u || k == 2u) ? T_ACCENT : c, T_RAISE);
            fmt_int(b, (val * 100) / 127);
            str_cpy(b + str_len(b), "%", 2);
            cv_text_r(pad + inner_w - 6, ty, &AF_S, b, T_TEXT, T_BG);
        }
    }
}
#endif /* UNLEASHED_ENG_PLATE_2D_C */

#ifdef ENGI_TZFM_LPG
/* Wave 5/6/7 (#71..#84) Live Scope + Engine Telemetry Card */
static void ul_wave567_draw_left(uint32_t eng, const track_t *t, uint16_t c, int32_t h)
{
    int32_t W = ul_v220_pane_w();
    int32_t hd = (W >= 340), hd_f = (AF_S.h >= 18);
    int32_t pad = hd ? 12 : 10, inner_w = W - 2 * pad;
    int32_t hdr_div = hd ? 32 : (hd_f ? 26 : 19);
    int32_t wy = hdr_div + 5;
    int32_t foot_h = hd_f ? 24 : 18;
    int32_t wh = h >= 140 ? (h - wy - foot_h - (hd_f ? 32 : 24)) : (h - wy - foot_h - 4);
    int32_t mid_y, amp_h, px, py;
    uint32_t i, w = scope_w;
    int32_t pk = 256;
    char hdr[24];

    if (wh < 32) wh = 32;
    mid_y = wy + wh / 2;
    amp_h = (wh - 12) / 2;
    px = pad + 4;
    py = mid_y;

#ifdef UL_VIEW_H
    cv_text_on(pad + 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, ENGINES[eng % NENGINES]->name, T_THEME, T_SURF);
    cv_text_r(W - pad - 2, hd ? 6 : 5, hd ? &AF_M : &AF_S, eng >= 79u ? "WAVE 7" : "WAVE 6", T_ACCENT, T_SURF);
#else
    cv_text_on(pad + 2, 5, &AF_S, ENGINES[eng % NENGINES]->name, T_THEME, T_SURF);
    cv_text_r(W - pad - 2, 5, &AF_S, eng >= 79u ? "WAVE 7" : "WAVE 6", T_ACCENT, T_SURF);
#endif
    cv_rect(pad, hdr_div, inner_w, 1, T_RAISE);

    cv_rrect(pad, wy, inner_w, wh, 4, T_BG, T_SURF);
    cv_rect(pad + 4, mid_y, inner_w - 8, 1, T_RAISE);
    for (i = 0u; i < SCOPE_N; i++) {
        int32_t v = scope_buf[(w + i) & (SCOPE_N - 1u)];
        int32_t av = v < 0 ? -v : v;
        if (av > pk) pk = av;
    }
    for (i = 0u; i < 64u; i++) {
        int32_t x = pad + 4 + (int32_t)i * (inner_w - 9) / 63;
        int32_t s = scope_buf[(w + i * (SCOPE_N / 64u)) & (SCOPE_N - 1u)];
        int32_t y = clamp(mid_y - (s * amp_h) / pk, wy + 4, wy + wh - 5);
        if (i > 0u) cv_line_t(px, py, x, y, c, 2);
        px = x; py = y;
    }

    if (h >= 140) {
        int32_t ty = wy + wh + 6;
        int32_t cw = (inner_w - 12) / 4;
        int32_t bh = hd_f ? 22 : 16;
        for (i = 0u; i < 4u; i++) {
            int32_t cx = pad + (int32_t)i * (cw + 4);
            int32_t pv = clamp((int32_t)t->p[P_E0 + i], 0, 127) * 100 / 127;
            cv_rrect(cx, ty, cw, bh, 3, T_BG, T_SURF);
            str_cpy(hdr, "E", sizeof hdr);
            hdr[1] = (char)('1' + i);
            hdr[2] = ':';
            fmt_int(hdr + 3, pv);
            cv_text_in(cx, ty + (bh - (hd_f ? 16 : 10)) / 2, cw, &AF_S, hdr, T_TEXT, T_BG);
        }
    }
    cv_text_on(pad + 2, h - (hd_f ? 22 : 16), &AF_S, "DSP TELEMETRY", T_MID, T_SURF);
    cv_text_r(W - pad - 2, h - (hd_f ? 22 : 16), &AF_S, pk > 300 ? "LIVE" : "IDLE", pk > 300 ? T_OK : T_DIM, T_SURF);
}
#endif

/* ---- Unified v2.20 Engine Graph & Touch Dispatchers ---- */
static int ul_v220_eng_graph_left(uint32_t eng, const track_t *t, uint16_t c, int32_t h)
{
    if (eng == ENGI_PULSAR) {
        ul_pulsar_draw_left(t, c, h);
        return 1;
    }
    if (eng == ENGI_SCANNED) {
        ul_scanned_draw_left(t, c, h);
        return 1;
    }
    if (eng == ENGI_NEURAL) {
        ul_neural_draw_left(t, c, h);
        return 1;
    }
#ifdef UNLEASHED_ENG_PLATE_2D_C
    if (eng == ENGI_PLATE_2D) {
        ul_plate2d_draw_left(t, c, h);
        return 1;
    }
#endif
#ifdef UNLEASHED_UL_MOSAIC_VIS_UI_H
    if (eng == ENGI_MOSAIC) {
        ul_mosaic_draw_left(t, c, h);
        return 1;
    }
#endif
#ifdef UNLEASHED_UL_ATTRACTOR_VIS_UI_H
    if (eng == ENGI_ATTRACTOR) {
        ul_attractor_draw_240(t, c, h);
        return 1;
    }
#endif
#ifdef UNLEASHED_UL_SPECTRA_UI_H
    if (eng == ENGI_SPECTRA) {
        ul_spectra_draw_240(t, c, h);
        return 1;
    }
#endif
#ifdef ENGI_TZFM_LPG
    if (eng >= ENGI_TZFM_LPG && eng <= ENGI_RAVE_AI) {
        ul_wave567_draw_left(eng, t, c, h);
        return 1;
    }
#endif
    return 0;
}

static int ul_v220_eng_graph_right(uint32_t eng, const track_t *t, uint16_t c, int32_t h)
{
    if (eng == ENGI_PULSAR) {
        ul_pulsar_draw_right(t, c, h);
        return 1;
    }
    if (eng == ENGI_SCANNED) {
        ul_scanned_draw_right(t, c, h);
        return 1;
    }
    if (eng == ENGI_NEURAL) {
        ul_neural_draw_right(t, c, h);
        return 1;
    }
#ifdef UNLEASHED_ENG_PLATE_2D_C
    if (eng == ENGI_PLATE_2D) {
        ul_plate2d_draw_right(t, c, h);
        return 1;
    }
#endif
#ifdef UNLEASHED_UL_MOSAIC_VIS_UI_H
    if (eng == ENGI_MOSAIC) {
        ul_mosaic_draw_right(t, c, h);
        return 1;
    }
#endif
    return 0;
}

static int ul_v220_eng_touch(uint32_t eng, int32_t kind, int32_t rx, int32_t ry, int32_t gw, int32_t gh)
{
    if (eng == ENGI_SCANNED)
        return ul_scanned_touch(kind, rx, ry, gw, gh);
    return 0;
}

#endif /* T_SURF && !UNLEASHED_UL_V220_ENGINES_UI_H */
