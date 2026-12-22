/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lotes L4 & L5 State Model:
 *   - L4: 16 Panner Maps, VoiceMod (per-voice 1..16 offsets), Snap DCA Transient, Sostenuto (CC66)
 *   - L5: 64-Step LFO w/ Semi Lock & Note Advance, Phase Stagger (0..360 deg), Env Loop & Quantize */
#ifndef UNLEASHED_UL_L45_STATE_H
#define UNLEASHED_UL_L45_STATE_H

#define UL_LFO_STEP_N 64u

enum {
    PMAP_OFF = 0, PMAP_ALT, PMAP_ALT50, PMAP_ROT4, PMAP_ROT8, PMAP_SIDES,
    PMAP_MIRROR, PMAP_REV, PMAP_SPREAD, PMAP_CNTR, PMAP_PING3, PMAP_TRIO,
    PMAP_SWARM, PMAP_WIDE2, PMAP_STEP2, PMAP_OCTLR, PMAP_N
};

enum {
    VMOD_OFF = 0,
    VMOD_ANALOG,
    VMOD_SPREAD,
    VMOD_HARM,
    VMOD_CUST,
    VMOD_N
};

typedef struct {
    /* Lote L4 */
    uint8_t pan_map;            /* PMAP_OFF .. PMAP_OCTLR (0..15) */
    uint8_t vmod_mode;          /* VMOD_OFF .. VMOD_CUST */
    uint8_t vmod_amt;           /* 0..100% VoiceMod offset depth */
    uint8_t snap_mode;          /* 0 = VCA soft attack, 1 = Instant DCA Snap */
    int8_t  vmod_val[NVOICE];   /* -64..+63 per-voice explicit offsets */
    /* Lote L5 */
    uint8_t step_lfo_mode;      /* 0 = OFF, 1 = FREE/CLK, 2 = SEMI LOCK (-24..+24 st) */
    uint8_t step_lfo_len;       /* 2..64 (0 => 16) */
    uint8_t step_lfo_adv;       /* 0 = continuous LFO clock, 1 = Step Advance per Note-On */
    uint8_t step_lfo_slew;      /* 0..100% */
    int8_t  step_lfo_val[UL_LFO_STEP_N]; /* -64..+63 (or semitones -24..+24) */
    uint8_t lfo_stagger;        /* 0..100% -> 0..360 deg per-voice LFO phase stagger */
    uint8_t env_quant;          /* 0 = smooth, 1..64 = quantized stepped "spit" attack/decay */
    uint8_t env_loop;           /* 0 = OFF, 1 = AD loop while gated */
} ul_lv_cfg_t;

typedef struct {
    int8_t   v_pan[NVOICE];     /* resolved Q6 stereo pan -64..+64 per voice */
    uint8_t  pan_rr;            /* sequential voice counter for ROT4/ROT8/PING3 */
    uint8_t  sost_on;           /* CC66 Sostenuto pedal active */
    uint32_t sost_mask;         /* bit v: voice v is sostenuto-sustained (32 voices) */
    uint8_t  step_pos;          /* current 64-step LFO index */
    int32_t  step_q15;          /* slewed Q15 step LFO value */
    uint32_t last_ph;           /* wrap detection for clock step advance */
} ul_lv_rt_t;

static ul_lv_cfg_t ul_lv_cfg[NTRK] __attribute__((section(".pool")));
static ul_lv_rt_t  ul_lv_rt[NTRK]  __attribute__((section(".pool")));

static int8_t  ul_l4_pan_for(uint32_t ti, uint32_t vi, uint32_t note);
static int32_t ul_l4_vmod_q15(uint32_t ti, uint32_t vi);
static void    ul_l4_sost_cc(uint32_t ti, uint32_t val);
static int32_t ul_l5_step_block_tick(uint32_t ti, uint32_t ph);
static int32_t ul_l5_step_lfo_q15(uint32_t ti, uint32_t ph);
static void    ul_l5_step_on_note(uint32_t ti);

#endif /* UNLEASHED_UL_L45_STATE_H */
