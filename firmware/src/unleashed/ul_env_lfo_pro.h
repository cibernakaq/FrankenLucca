/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.36 Universal ENV Pro, Polyphonic LFO, Envelope Follower Pro & SMAT Slew Sidecar
 *   - Per-track DAHDSR extensions (Delay, Hold, Curve incl. BOUNCE, Vel->Atk, Key->Dec, RelTrig)
 *   - Per-track Poly/Global LFO1 & LFO2, One-Shot, Delay, Dotted Sync divisions
 *   - Per-track Envelope Follower Pro (source SELF/AUDIO-IN/TRK1..8, A/R/Gain)
 *   - Per-slot SMAT 40 Slew/Lag
 *   - 100% portable C11, zero heap, zero locks, zero <math.h>, zero track_t ABI change.
 */
#ifndef UNLEASHED_UL_ENV_LFO_PRO_H
#define UNLEASHED_UL_ENV_LFO_PRO_H

#include <stdint.h>

#ifndef UL_ELP_NTRK
#define UL_ELP_NTRK 8u
#endif
#ifndef UL_ELP_NVOICE
#define UL_ELP_NVOICE 32u
#endif
#ifndef UL_ELP_SMAT
#define UL_ELP_SMAT 40u
#endif

enum {
    UL_ENV_CRV_LIN    = 0u,
    UL_ENV_CRV_EXP    = 1u,
    UL_ENV_CRV_LOG    = 2u,
    UL_ENV_CRV_SCRV   = 3u,
    UL_ENV_CRV_BOUNCE = 4u, /* gravity / restitution bouncing-ball envelope */
    UL_ENV_CRV_N      = 5u
};

typedef struct {
    uint8_t delay_ms;   /* 0..127 */
    uint8_t hold_ms;    /* 0..127 */
    uint8_t curve;      /* UL_ENV_CRV_* */
    int8_t  vel_to_atk; /* -64..+63 */
    int8_t  key_to_dec; /* -64..+63 */
    uint8_t rel_trig;   /* 0=OFF, 1=KEY-OFF TRIGGER */
} ul_env_pro_cfg_t;

typedef struct {
    uint8_t poly_mode;  /* 0=GLOBAL, 1=POLY per-voice */
    uint8_t oneshot;    /* 0=LOOP, 1=ONE-SHOT */
    uint8_t delay_ms;   /* 0..127 */
    uint8_t dotted;     /* 0=STD, 1=1/4D, 2=1/8D, 3=1/16D */
} ul_lfo_pro_cfg_t;

typedef struct {
    uint8_t src;        /* 0=SELF, 1=AUDIO-IN, 2..9=TRK 1..8 */
    uint8_t atk;        /* 0..127 */
    uint8_t rel;        /* 0..127 */
    uint8_t gain;       /* 0..127 (64 = 1.0x) */
} ul_envf_pro_cfg_t;

static ul_env_pro_cfg_t  ul_env_pro[UL_ELP_NTRK][2];      /* [0]=AMP, [1]=ENV2 */
static ul_lfo_pro_cfg_t  ul_lfo_pro[UL_ELP_NTRK][2];      /* [0]=LFO1, [1]=LFO2 */
static ul_envf_pro_cfg_t ul_envf_pro[UL_ELP_NTRK];
static uint32_t          ul_lfo_vph[UL_ELP_NTRK][UL_ELP_NVOICE][2];
static uint8_t           ul_lfo_vdone[UL_ELP_NTRK][UL_ELP_NVOICE][2];
static uint16_t          ul_env_dly_rem[UL_ELP_NTRK][UL_ELP_NVOICE];
static uint16_t          ul_env_hld_rem[UL_ELP_NTRK][UL_ELP_NVOICE];
static uint16_t          ul_env2_dly_rem[UL_ELP_NTRK][UL_ELP_NVOICE];
static uint16_t          ul_env2_hld_rem[UL_ELP_NTRK][UL_ELP_NVOICE];
static uint16_t          ul_lfo_vdly_rem[UL_ELP_NTRK][UL_ELP_NVOICE][2];
static uint16_t          ul_lfo2_dly_rem[UL_ELP_NTRK];
static uint8_t           ul_smat_slew[UL_ELP_NTRK][UL_ELP_SMAT];
static int32_t           ul_smat_sm[UL_ELP_NTRK][UL_ELP_SMAT];
static uint8_t           ul_mseg_sync[UL_ELP_NTRK];       /* 0=FREE, 1..8=tempo sync div */
static int8_t            ul_sm_lfo2_rate_d[UL_ELP_NTRK];
static int8_t            ul_sm_arp_ent_d[UL_ELP_NTRK];
static int8_t            ul_sm_arp_off_d[UL_ELP_NTRK];

static inline void ul_env_lfo_pro_reset(void)
{
    for (uint32_t t = 0u; t < UL_ELP_NTRK; t++) {
        for (uint32_t e = 0u; e < 2u; e++) {
            ul_env_pro[t][e].delay_ms = 0u;
            ul_env_pro[t][e].hold_ms = 0u;
            ul_env_pro[t][e].curve = UL_ENV_CRV_LIN;
            ul_env_pro[t][e].vel_to_atk = 0;
            ul_env_pro[t][e].key_to_dec = 0;
            ul_env_pro[t][e].rel_trig = 0u;
            ul_lfo_pro[t][e].poly_mode = 0u;
            ul_lfo_pro[t][e].oneshot = 0u;
            ul_lfo_pro[t][e].delay_ms = 0u;
            ul_lfo_pro[t][e].dotted = 0u;
        }
        ul_envf_pro[t].src = 0u;
        ul_envf_pro[t].atk = 24u;
        ul_envf_pro[t].rel = 48u;
        ul_envf_pro[t].gain = 64u;
        ul_mseg_sync[t] = 0u;
        for (uint32_t v = 0u; v < UL_ELP_NVOICE; v++) {
            ul_lfo_vph[t][v][0] = ul_lfo_vph[t][v][1] = 0u;
            ul_lfo_vdone[t][v][0] = ul_lfo_vdone[t][v][1] = 0u;
            ul_env_dly_rem[t][v] = 0u;
            ul_env_hld_rem[t][v] = 0u;
            ul_env2_dly_rem[t][v] = 0u;
            ul_env2_hld_rem[t][v] = 0u;
            ul_lfo_vdly_rem[t][v][0] = ul_lfo_vdly_rem[t][v][1] = 0u;
        }
        ul_lfo2_dly_rem[t] = 0u;
        for (uint32_t s = 0u; s < UL_ELP_SMAT; s++) {
            ul_smat_slew[t][s] = 0u;
            ul_smat_sm[t][s] = 0;
        }
    }
}

/* Shape a normalized Q15 envelope value [0..32767] using curve (incl. BOUNCE gravity/restitution). */
static inline int32_t ul_env_shape_q15(int32_t q15, uint8_t curve)
{
    if (q15 <= 0) return 0;
    if (q15 >= 32767) return 32767;
    if (curve == UL_ENV_CRV_EXP)
        return (q15 * q15) >> 15;
    if (curve == UL_ENV_CRV_LOG)
        return 2 * q15 - ((q15 * q15) >> 15);
    if (curve == UL_ENV_CRV_SCRV) {
        int32_t q2 = (q15 * q15) >> 15;
        return (int32_t)(((uint32_t)q2 * (uint32_t)(98301 - 2 * q15)) >> 15);
    }
    if (curve == UL_ENV_CRV_BOUNCE) {
        /* 4-bounce decaying parabolic restitution profile */
        float t = 1.0f - (float)q15 * (1.0f / 32767.0f);
        float amp = (t < 0.50f) ? (1.0f - 16.0f * (t - 0.25f) * (t - 0.25f))
                  : (t < 0.78f) ? (0.56f * (1.0f - 51.0f * (t - 0.64f) * (t - 0.64f)))
                  : (t < 0.92f) ? (0.28f * (1.0f - 204.0f * (t - 0.85f) * (t - 0.85f)))
                  : (0.12f * (1.0f - 625.0f * (t - 0.96f) * (t - 0.96f)));
        if (amp < 0.0f) amp = 0.0f;
        if (amp > 1.0f) amp = 1.0f;
        return (int32_t)(amp * 32767.0f);
    }
    return q15;
}

#endif /* UNLEASHED_UL_ENV_LFO_PRO_H */
