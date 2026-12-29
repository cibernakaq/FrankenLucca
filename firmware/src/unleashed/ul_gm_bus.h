/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * 16-Channel General MIDI Backing Bus (32-voice polyphonic SoundFont PCM renderer)
 * running in lockstep with Felucca's 4 live synthesis tracks (T1..T4).
 */
#ifndef UNLEASHED_UL_GM_BUS_H
#define UNLEASHED_UL_GM_BUS_H

#include <stdint.h>

#define UL_GM_CH     16u
#define UL_GM_VOICES 32u

enum {
    UL_GM_MODE_BUS  = 0,
    UL_GM_MODE_T1   = 1,
    UL_GM_MODE_T2   = 2,
    UL_GM_MODE_T3   = 3,
    UL_GM_MODE_T4   = 4,
    UL_GM_MODE_MUTE = 5,
    UL_GM_MODE_T5   = 6,
    UL_GM_MODE_T6   = 7,
    UL_GM_MODE_T7   = 8,
    UL_GM_MODE_T8   = 9
};

#if NTRK >= 8u
#define UL_GM_MODE_MAX UL_GM_MODE_T8
#else
#define UL_GM_MODE_MAX UL_GM_MODE_MUTE
#endif

static inline uint8_t ul_gm_mode_for_trk(uint32_t ti)
{
    return (uint8_t)(ti < 4u ? (UL_GM_MODE_T1 + ti) : (UL_GM_MODE_T5 + (ti - 4u)));
}

static inline int32_t ul_gm_trk_for_mode(uint8_t mode)
{
    if (mode >= UL_GM_MODE_T1 && mode <= UL_GM_MODE_T4) return (int32_t)(mode - UL_GM_MODE_T1);
    if (mode >= UL_GM_MODE_T5 && mode <= UL_GM_MODE_T8) return (int32_t)(4u + (mode - UL_GM_MODE_T5));
    return -1;
}

enum {
    UL_GM_ST_OFF = 0,
    UL_GM_ST_ATK = 1,
    UL_GM_ST_DEC = 2,
    UL_GM_ST_REL = 3
};

typedef struct {
    uint64_t pos_q16;
    uint32_t inc_q16;
    int32_t  env;       /* Q15 envelope (0..32767) */
    int32_t  lp_z;      /* 1-pole velocity LPF state */
    int32_t  l_gain;    /* Q12 left gain */
    int32_t  r_gain;    /* Q12 right gain */
    uint32_t end_tick;  /* sequencer note-off tick */
    uint16_t zone;      /* index into ul_gm_bank.zones[] */
    uint8_t  stage;     /* UL_GM_ST_* */
    uint8_t  note;      /* 0..127 */
    uint8_t  vel;       /* 0..127 */
    uint8_t  ch;        /* 0..15 */
    uint8_t  gate;      /* 1=held, 0=released */
    uint8_t  seq_note;  /* 1=started by sequencer stream */
} bgm_voice_t;

typedef struct {
    uint8_t     ch_mode[UL_GM_CH];
    uint8_t     ch_prog[UL_GM_CH];
    uint8_t     ch_vol[UL_GM_CH];
    uint8_t     ch_mod[UL_GM_CH];
    uint8_t     ch_expr[UL_GM_CH];
    int8_t      ch_pan[UL_GM_CH];
    uint16_t    mute_mask;
    uint16_t    solo_mask;
    uint8_t     bus_enabled;
    uint8_t     master_vol;
    uint8_t     initialized;
    uint8_t     seq_loaded;
    uint8_t     was_playing;
    uint16_t    ppqn;
    uint32_t    ev_count;
    uint32_t    loop_ticks;
    uint32_t    cur_tick;
    uint64_t    tick_q16;
    uint32_t    ev_cursor;
    uint8_t     fs1_load_state; /* 0=idle, 1=gm_default, 2=datapack2, 3=done */
    uint8_t     fs1_dp_idx;
    uint8_t     fs1_dp_tried[16];
    bgm_voice_t voices[UL_GM_VOICES];
} ul_gm_bus_t;

static ul_gm_bus_t ul_gm_bus __attribute__((section(".pool")));

static void     ul_gm_bus_init(void);
static void     ul_gm_bus_ensure_init(void);
static void     ul_gm_bus_reset_router(void);
static uint32_t ul_gm_bus_active_voices(void);
static int      ul_gm_bus_ch_audible(uint8_t ch);
static void     ul_gm_bus_note_on(uint8_t ch, uint8_t note, uint8_t vel);
static void     ul_gm_bus_note_off(uint8_t ch, uint8_t note);
static void     ul_gm_bus_all_notes_off(void);
static void     ul_gm_bus_arm_smf(uint32_t ev_n, uint16_t ppqn, uint32_t loop_ticks);
static void     ul_gm_bus_tick_step(uint32_t tick480);
static void     ul_gm_bus_sync_transport(uint32_t nsamp);
static void     ul_gm_bus_render(int32_t *out_l, int32_t *out_r, uint32_t nsamp);

#endif /* UNLEASHED_UL_GM_BUS_H */
