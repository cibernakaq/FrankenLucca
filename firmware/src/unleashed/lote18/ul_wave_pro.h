/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Wave 4 Track 4B: Super-PPG + Modern Wavetable Engine Pro State & Declarations
 *   - 32 total wavetables (8 factory WT_SPEC + 24 UL_WP_SPEC open-source Surge XT & procedural)
 *   - Scan Modes: SMOOTH, PPG STEP (ZC-quantized + 8-bit DAC), ZC-MORPH, UPPER+SUB (dual-table)
 *   - Phase / Spectral Warp: NONE, FORMANT, PD-KNEE, PWM-WRP, FOLD, SYNC
 *   - Sub-to-Pos Audio-Rate FM (0..100%)
 *   - Filter Models: TSVF (legacy), PPG-24dB (4-pole nonlinear ladder), DIODE (18/24dB bite)
 *   - Deep UI (WAVE+, GR_WAVE_PRO) & ED_CRV op 107 */
#ifndef UNLEASHED_UL_WAVE_PRO_H
#define UNLEASHED_UL_WAVE_PRO_H

#include "ul_wave_pro_tables.h"

#ifndef WT_NFACTORY
#define WT_NFACTORY 8u
#endif
#ifndef WT_NH
#define WT_NH 128u
#endif
#ifndef WT_NF
#define WT_NF 16u
#endif

#define UL_DWV_NTABLES 16u
#define WT_NALL (WT_NFACTORY + UL_WP_NTABLES + UL_DWV_NTABLES)

#define UL_WP_SCAN_N 4u
#define UL_WP_WARP_N 6u
#define UL_WP_FLT_N  3u

enum {
    WP_SCAN_SMOOTH    = 0,
    WP_SCAN_PPG_STEP  = 1,
    WP_SCAN_ZC_MORPH  = 2,
    WP_SCAN_UPPER_SUB = 3
};

enum {
    WP_WARP_NONE    = 0,
    WP_WARP_FORMANT = 1,
    WP_WARP_PD_KNEE = 2,
    WP_WARP_PWM     = 3,
    WP_WARP_FOLD    = 4,
    WP_WARP_SYNC    = 5
};

enum {
    WP_FLT_TSVF  = 0,
    WP_FLT_PPG24 = 1,
    WP_FLT_DIODE = 2
};

typedef struct {
    uint8_t scan_mode;   /* 0: SMOOTH, 1: PPG STEP, 2: ZC-MORPH, 3: UPPER+SUB */
    uint8_t warp_mode;   /* 0: NONE, 1: FORMANT, 2: PD-KNEE, 3: PWM-WRP, 4: FOLD, 5: SYNC */
    uint8_t warp_amt;    /* 0..100% */
    uint8_t flt_mode;    /* 0: TSVF, 1: PPG-24dB, 2: DIODE */
    uint8_t tbl2;        /* 0..(WT_NALL-1) secondary wavetable for UPPER+SUB */
    uint8_t sub_fm;      /* 0..100% audio-rate sub-to-position FM */
    uint8_t pos2;        /* 0..127 secondary table position for UPPER+SUB */
    uint8_t cache_slot_p1; /* 0=OFF, 1..64=ul_wt_cache[slot-1] anti-aliased .wt/.wav */
    /* Lote 5 Carril 5A: Odin 2 WaveDraw & SpecDraw per-track state */
    uint8_t custom_active;   /* 0=table, 1=WaveDraw, 2=SpecDraw */
    int8_t  wdraw[32];       /* -127..+127 32-node drawable single-cycle */
    uint8_t sdraw[16];       /* 0..100 16-harmonic additive spectrum amplitudes */
    int16_t custom_wt[128];  /* derived Q15 single-cycle frame */
} ul_wp_cfg_t;

typedef struct {
    int32_t  lp[4];       /* 4-pole ladder filter stages */
    uint32_t prev_ph[2];  /* zero-crossing / half-cycle detector phases */
    uint16_t zc_pos[2];   /* latched frame position (Q8: 0..(WT_NF-1)<<8) */
} ul_wp_vrt_t;

#define UL_WP_SUB_LEVELS 4u
#define UL_WP_SUB_PTS    (128u + 64u + 32u + 16u)
static const uint16_t UL_WP_SUB_OFF[UL_WP_SUB_LEVELS] = {0u, 128u, 192u, 224u};

/* Per-track configuration & runtime state in .pool (zero-initialized = 100% legacy parity) */
static ul_wp_cfg_t ul_wp_cfg[NTRK] __attribute__((section(".pool")));
static ul_wp_vrt_t ul_wp_vrt[NTRK][NVOICE] __attribute__((section(".pool")));
static int16_t     ul_wp_sub_mip[WT_NF][UL_WP_SUB_PTS] __attribute__((section(".pool")));
static int16_t     ul_wp_sub_have = -1;
static uint8_t     ul_wp_sub_pg[NTRK] __attribute__((section(".pool")));
static uint8_t     ul_wp_last_preset_p1[NTRK] __attribute__((section(".pool")));
static uint8_t     ul_wp_draw_cur[NTRK] __attribute__((section(".pool")));
static uint8_t     ul_wp_spec_cur[NTRK] __attribute__((section(".pool")));
static uint8_t     ul_wp_draw_tool[NTRK] __attribute__((section(".pool")));
static uint8_t     ul_wp_spec_preset[NTRK] __attribute__((section(".pool")));
static int8_t      ul_wp_touch_last_node[NTRK] __attribute__((section(".pool")));
static uint32_t    ul_wp_rng __attribute__((section(".pool")));

/* SysEx reply buffer & dirty flag for ED_CRV 107 */
static uint8_t     ul_wp_syx_rep[32];
static uint8_t     ul_wp_syx_len;
static uint8_t     ul_wp_ui_dirty;

static inline int ul_wp_is_zero_cfg(const ul_wp_cfg_t *c)
{
    return c->scan_mode == 0u && c->warp_mode == 0u && c->warp_amt == 0u &&
           c->flt_mode == 0u && c->tbl2 == 0u && c->sub_fm == 0u && c->pos2 == 0u &&
           c->custom_active == 0u;
}

static inline int ul_wp_is_legacy(uint32_t ti)
{
    const ul_wp_cfg_t *c = &ul_wp_cfg[ti % NTRK];
    return c->scan_mode == 0u &&
           (c->warp_mode == 0u || c->warp_amt == 0u) &&
           c->flt_mode == 0u &&
           c->sub_fm == 0u &&
           c->custom_active == 0u;
}

/* DSP + SysEx entry points (implemented in lote18/ul_wave_pro.c) */
static void    ul_wp_rebuild_wdraw(uint32_t ti);
static void    ul_wp_rebuild_sdraw(uint32_t ti);
static void    ul_wp_wdraw_preset(uint32_t ti, uint32_t kind);
static void    ul_wp_sdraw_preset(uint32_t ti, uint32_t kind);
static int32_t ul_wp_custom_sample(uint32_t ti, uint32_t ph);
static void ul_wave_pro_ensure_defaults(void);
static void ul_wave_pro_sync_preset(const track_t *t);
static void ul_wave_pro_note_on(uint32_t ti, uint32_t vi);
static void ul_wave_pro_block(track_t *t);
static void ul_wave_pro_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m);
static int  ul_wave_pro_sysex_exec(uint32_t op, const uint8_t *d, uint32_t len,
                                   uint8_t *out, uint32_t max_out, uint32_t *out_len);
static int  ul_wave_pro_sysex_emit(uint32_t op, const uint8_t *d, uint32_t len,
                                   void (*emit)(uint32_t));

#define ul_wave_pro_sysex(op, d, len) \
    (ul_wave_pro_sysex_emit((op), (d), (len), ed_b) ? (ui.force = 1, 1) : 0)

/* UI entry points (available when gfx.c / T_SURF is included) */
#ifdef T_SURF
static int      ul_wave_pro_ui_page(uint32_t g);
static int      ul_wave_pro_ui_visible(uint32_t g, uint32_t eng);
static uint32_t ul_wave_pro_ui_sig(uint32_t ti);
static int      ul_wave_pro_ui_card(uint32_t g, uint32_t c, const char **lb, char *val, const char **unit, int32_t *ratio);
static void     ul_wave_pro_ui_knob(uint32_t g, uint32_t c, int32_t s);
static void     ul_wave_pro_glo_knob(uint32_t c, int32_t s);
static void     ul_wave_pro_ui_graph(uint32_t g, uint32_t c);
static void     ul_wave_pro_ui_graph_right(uint32_t g, uint32_t c);
static int      ul_wave_pro_touch(int32_t rx, int32_t ry, int32_t gw, int32_t gh);
static int      ul_wave_pro_ui_touch(uint32_t g, int32_t kind, int32_t x, int32_t y);
#endif

#endif /* UNLEASHED_UL_WAVE_PRO_H */
