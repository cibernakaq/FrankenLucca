/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote 04 (v0.21) State & Data Model:
 *   - Auxiliary Polyphonic Engine B per track (7 synth modes across all 49 main engines)
 *   - 5 Audio-Rate Dual Topologies (LAYER, ENG B -> Filter FM, Cross-PM/FM, MI Warps XMOD, Vel/Key Split) */
#ifndef UNLEASHED_UL_DUAL_STATE_H
#define UNLEASHED_UL_DUAL_STATE_H

#define UL_DUAL_KS_LEN 2048u
#define UL_DUAL_PM_LEN 32u

enum {
    DU_OFF = 0,
    DU_VA = 1,       /* Sine -> Tri -> PolyBLEP Saw -> PWM */
    DU_WTBL = 2,     /* 4-bank morphing harmonic wavetable */
    DU_FM2 = 3,      /* 2-operator feedback FM */
    DU_PLUCK = 4,    /* Karplus-Strong polyphonic physical string */
    DU_PRISM = 5,    /* Stacked partial / Chebyshev formant core */
    DU_SAWS = 6,     /* 5-voice detuned Supersaw */
    DU_NOISE = 7,    /* Note-tracked SVF resonant noise */
    DU_ENG_N = 8
};

enum {
    DTOPO_LAYER = 0, /* Balanced A + B mix */
    DTOPO_FLTFM = 1, /* Audio-rate ENG B -> Filter FM */
    DTOPO_XFM = 2,   /* 44.1 kHz Through-Zero fractional PM/FM of Engine A */
    DTOPO_WARPS = 3, /* MI Warps XMOD (Fold / Diode Ring / Digital Ring / XOR-Comp) */
    DTOPO_VELKEY = 4,/* Velocity (<50) or Keyboard Pitch (>=50) crossfade split */
    DTOPO_N = 5
};

#define DU_F_NOKEY 1u

typedef struct {
    uint8_t eng;     /* DU_OFF .. DU_NOISE */
    uint8_t topo;    /* DTOPO_LAYER .. DTOPO_VELKEY */
    int8_t  coarse;  /* -24..+24 semitones */
    int8_t  fine;    /* -50..+50 cents */
    uint8_t shape;   /* 0..100% timbre / morph / ratio / brightness */
    uint8_t mix;     /* 0..100% Engine B blend / wet balance */
    uint8_t xmod;    /* 0..100% cross-FM / Warps algo / Filter FM / Split pivot */
    int8_t  env_amt; /* -100..+100% voice envelope -> shape & index */
    uint8_t flags;   /* DU_F_NOKEY etc. */
    int8_t  trim;    /* optional stereo/level trim (-50..+50) */
} ul_dual_trk_t;

typedef struct {
    float ph[5];     /* main + unison / modulator phases */
    float blep;      /* PolyBLEP residual */
    float fb;        /* FM / KS damping filter state */
    float svf_ic1, svf_ic2;
    float env_f;     /* smoothed envelope follower for ownenv engines (FM6/CZ) */
    float mix_s;     /* smoothed mix 0..1 */
    float xmod_s;    /* smoothed xmod 0..1 */
    float prev_dly;  /* slew-limited XFM fractional delay */
    uint32_t rng;    /* deterministic per-voice RNG for NOISE / KS excitation */
    uint16_t ks_w;   /* Karplus-Strong delay index */
    uint8_t  pm_w;   /* Cross-PM circular delay index */
    uint8_t  eng_snap; /* last active DU_* engine for clean live-enable reset */
} ul_dual_voice_t;

static ul_dual_trk_t   ul_dual_cfg[NTRK] __attribute__((section(".pool")));
static ul_dual_voice_t ul_dual_v[NTRK][NVOICE] __attribute__((section(".pool")));
static int16_t         ul_dual_ks[NTRK][NVOICE][UL_DUAL_KS_LEN] __attribute__((section(".pool")));
static int32_t         ul_dual_pm[NTRK][NVOICE][UL_DUAL_PM_LEN] __attribute__((section(".pool")));
static int16_t         ul_dual_telem[NTRK]; /* live Engine B peak Q15 for telemetry/UI */

static int ul_dual_eng_compat(uint32_t eng);
static void ul_dual_voice_start(uint32_t ti, uint32_t vi, uint32_t note, int retrig);
static void ul_dual_process_voice(const track_t *t, const voice_t *v, uint32_t ti, uint32_t vi,
                                  const vmod_t *m, int ownenv, int32_t *a_buf, int32_t *b_mod_out, uint32_t n);
#if !defined(__PI32V2__)
static void ul_dual_process_voice_f32(const track_t *t, const voice_t *v, uint32_t ti, uint32_t vi,
                                      const vmod_t *m, int ownenv, float *a_l, float *a_r, int32_t *b_mod_out, uint32_t n);
#endif

#endif /* UNLEASHED_UL_DUAL_STATE_H */
