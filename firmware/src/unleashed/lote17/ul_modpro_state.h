/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote 17 (Carril 3A) ModPro State & Data Model:
 *   - 2 Komplex Morph LFOs per track (LFO 3 & LFO 4): Shape A/B morph + Entropy chaos
 *   - Track Flavour Macro (0..100%): subtle analog saturation, micro-drift & cutoff warmth
 *   - Per-Note Parameter Locks (ul_nlock): up to 24 rules/track with O(1) note LUT */
#ifndef UNLEASHED_UL_MODPRO_STATE_H
#define UNLEASHED_UL_MODPRO_STATE_H

#define UL_KMPX_N           2u
#define UL_NLOCK_MAX        24u
#define UL_NLOCK_VAR_MAX    16u
#define UL_NLOCK_V2_DEFINED 1

enum {
    KMPX_SINE = 0,
    KMPX_TRI,
    KMPX_SAW,
    KMPX_SQR,
    KMPX_EXP,
    KMPX_STEP,
    KMPX_CHAO,
    KMPX_FOLD,
    KMPX_SHP_N
};

typedef struct {
    uint8_t shape_a; /* KMPX_SINE..KMPX_FOLD */
    uint8_t shape_b; /* KMPX_SINE..KMPX_FOLD */
    uint8_t morph;   /* 0..100% morph between shape_a and shape_b */
    uint8_t entropy; /* 0..100% organic drift/chaos */
    uint8_t rate;    /* 0..127 */
    uint8_t sync;    /* 0 = FREE, 1..10 = LSYNC_DIV */
    uint8_t phase;   /* 0..127 start phase */
    uint8_t rsv;
} ul_kmpx_cfg_t;

typedef struct {
    uint32_t ph;
    uint32_t rng;
    int32_t  drift_q15;
    int32_t  chaos_q15;
} ul_kmpx_rt_t;

typedef struct {
    uint8_t note;    /* 0..127 MIDI note */
    int8_t  cut_off; /* -64..+63 */
    int8_t  res_off; /* -64..+63 */
    int8_t  env_off; /* -64..+63 */
    int8_t  pan_off; /* -64..+63 */
    int8_t  tune_st; /* -24..+24 */
    uint8_t active;  /* 0 = empty, 1 = active */
    union {
        uint8_t rsv;
        uint8_t var_id; /* 0 = none / legacy rule, 1..16 = variation 0..15 */
    };
} ul_nlock_rule_t;
_Static_assert(sizeof(ul_nlock_rule_t) == 8u, "ul_nlock_rule_t ABI 8 bytes");

typedef struct {
    uint8_t  active;       /* 1 = enabled variation */
    uint8_t  e_mask;       /* bitmask of overridden E0..E7 params (bits 0..7) */
    int16_t  e[8];         /* absolute or override E0..E7 values */
    int16_t  env[4];       /* ATK, DEC, SUS, REL override (-1 = keep) */
    int8_t   cut_off;      /* -64..+63 */
    int8_t   res_off;      /* -64..+63 */
    int8_t   pan_off;      /* -64..+63 */
    int8_t   tune_st;      /* -24..+24 */
    uint8_t  vel_scale;    /* 100 = 1.0x (25..200) */
    int8_t   fx_send_off;  /* -64..+63 */
    uint8_t  dual_sub_eng; /* 0xFF = keep track ENG B, else DU_* override */
    uint8_t  route_trk;    /* 0xFF = current track, 0..NTRK-1 = delegate note trigger to neighbor track (true Iridium any-engine-per-key!) */
    char     label[8];     /* e.g., "VAR01" */
} ul_nlock_var_t;

typedef struct {
    uint8_t  applied;      /* bit0=e_mask, bit1=env, bit2=dual_sub_eng, bit3=v2 active */
    uint8_t  e_mask;       /* bitmask of swapped t->p[P_E0..P_E7] */
    uint8_t  env_mask;     /* bitmask of swapped t->p[P_ATK..P_REL] */
    uint8_t  dual_sub_eng; /* saved ul_dual_cfg[ti].eng */
    uint8_t  ti;           /* track index */
    int16_t  e[8];         /* saved t->p[P_E0..P_E7] */
    int16_t  env[4];       /* saved t->p[P_ATK..P_REL] */
    int8_t   fx_send_off;  /* cached variation FX send offset */
} ul_nlock_saved_t;

/* Persistence & runtime state in .pool */
static ul_kmpx_cfg_t   ul_kmpx_cfg[NTRK][UL_KMPX_N]      __attribute__((section(".pool")));
static ul_kmpx_rt_t    ul_kmpx_rt[NTRK][UL_KMPX_N]       __attribute__((section(".pool")));
static int16_t         ul_kmpx_out[NTRK][UL_KMPX_N]      __attribute__((section(".pool")));
static uint8_t         ul_flav_cfg[NTRK]                 __attribute__((section(".pool")));
static int32_t         ul_flav_lp[NTRK]                  __attribute__((section(".pool")));
static uint32_t        ul_flav_drift_ph[NTRK]            __attribute__((section(".pool")));
static ul_nlock_rule_t ul_nlock[NTRK][UL_NLOCK_MAX]      __attribute__((section(".pool")));
static int8_t          ul_nlock_lut[NTRK][128]           __attribute__((section(".pool")));
static uint8_t         ul_nlock_has[NTRK]                __attribute__((section(".pool")));
static ul_nlock_var_t  ul_nlock_vars[NTRK][UL_NLOCK_VAR_MAX] __attribute__((section(".pool")));
static uint8_t         ul_nlock_e_ovr_flag[NTRK]         __attribute__((section(".pool")));
static uint8_t         ul_nlock_v2_inited                __attribute__((section(".pool")));
static uint8_t         ul_modpro_inited                  __attribute__((section(".pool")));

/* Fast check: 1 if track ti has any active note bound to a variation with e_mask/env/dual_sub_eng overrides */
static inline uint8_t ul_nlock_has_e_ovr(uint32_t ti)
{
    return ul_nlock_e_ovr_flag[ti % NTRK];
}

/* Transient per-block modulation offsets (cleared each block) */
static int8_t          ul_kmpx_mrp_off[NTRK];
static int8_t          ul_kmpx_ent_off[NTRK];
static int8_t          ul_flav_mod_off[NTRK];

/* Deterministic SysEx reply buffer for ED_CRV ops 90..95 & NOTE LOCK v2 */
static uint8_t         ul_modpro_syx_rep[64];
static uint8_t         ul_modpro_syx_len;
static uint8_t         ul_modpro_ui_dirty;

/* UI selection state shared with SysEx/Touch diagnostics */
static uint8_t         ul_kmpx_ui_sel[NTRK];
static uint8_t         ul_kmpx_ui_mode[NTRK];
static uint8_t         ul_nlock_ui_note[NTRK];
static uint8_t         ul_nlock_ui_oct[NTRK];
static uint8_t         ul_nlock_ui_page[NTRK];
static uint8_t         ul_nlock_ui_var[NTRK];

/* Forward declarations (implemented in lote17/ul_modpro.c) */
static void    ul_modpro_ensure_defaults(void);
static void    ul_modpro_block_tick(uint32_t ti);
static int32_t ul_kmpx_q15(uint32_t ti, uint32_t idx);
static int32_t ul_flav_q15(uint32_t ti);
static int32_t ul_flav_eff(uint32_t ti);
static void    ul_modpro_flavour_block(uint32_t ti, int32_t *buf, uint32_t n);
static void    ul_modpro_voice_nudge(uint32_t ti, uint32_t vi, vmod_t *m);
static void    ul_nlock_rebuild_lut(uint32_t ti);
static int32_t ul_nlock_set(uint32_t ti, uint8_t note, int8_t cut_off, int8_t res_off,
                            int8_t env_off, int8_t pan_off, int8_t tune_st);
static void    ul_nlock_clear_note(uint32_t ti, uint8_t note);
static void    ul_nlock_clear_track(uint32_t ti);
static void    ul_nlock_apply_voice(const track_t *t, const voice_t *v, vmod_t *m, int8_t *vpan);
static void    ul_modpro_voice_hook(const track_t *t, const voice_t *v, vmod_t *m, int8_t *vpan);
static int     ul_modpro_sysex(uint32_t op, const uint8_t *d, uint32_t len);

/* NOTE LOCK v2 forward declarations (implemented in lote17/ul_modpro.c) */
static void    ul_nlock_v2_ensure_defaults(void);
static void    ul_nlock_v2_refresh_flags(uint32_t ti);
static int32_t ul_nlock_var_set(uint32_t ti, uint32_t vi, const ul_nlock_var_t *src);
static void    ul_nlock_var_clear(uint32_t ti, uint32_t vi);
static int32_t ul_nlock_bind_note_var(uint32_t ti, uint8_t note, uint8_t var_id);
static int32_t ul_nlock_bind_range_var(uint32_t ti, uint8_t lo_note, uint8_t hi_note, uint8_t var_id);
static uint8_t ul_nlock_route_track_for_note(uint32_t ti, uint8_t note);
static uint8_t ul_nlock_vel_scale_note(uint32_t ti, uint8_t note, uint8_t vel);
static void    ul_nlock_v2_pre_render(track_t *t, const voice_t *v, vmod_t *m, ul_nlock_saved_t *bak);
static void    ul_nlock_v2_post_render(track_t *t, const ul_nlock_saved_t *bak);
static void    ul_nlock_v2_apply_voice(track_t *t, const voice_t *v, vmod_t *m, int8_t *vpan, ul_nlock_saved_t *bak);
static void    ul_nlock_v2_restore_voice(track_t *t, const ul_nlock_saved_t *bak);
static int     ul_nlock_v2_sysex(const uint8_t *a, uint32_t n);
static int     ul_nlock_v2_sysex_emit(const uint8_t *a, uint32_t n, void (*emit)(uint32_t));

#endif /* UNLEASHED_UL_MODPRO_STATE_H */
