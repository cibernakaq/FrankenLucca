/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote L3 / Lote 2 T2-B: #55 HYPER8 v2 — 8-Operator Hybrid FM/PM/PW-Mod/HTE-Sync/PD1-3/Algo-Morph Synth
 *   - 96 band-limited waveforms (0..95)
 *   - 13 DAHDSR envelopes per voice (8 operator + 5 assignable group DAHDSRs)
 *   - Dual Voice Filter (FLT1 12 digital modes + FLT2 ZDF 24 dB Ladder with ADAA2 drive)
 *   - 3 Polyphonic per-voice LFOs (incl. 8-step Step-LFO)
 *   - Per-operator key-scaling, ADAA2 self-feedback, and stereo pan */
#ifndef UNLEASHED_UL_HYPER8_STATE_H
#define UNLEASHED_UL_HYPER8_STATE_H

#define H8_NOP         8u
#define H8_POLY        16u
#define H8_NALG        32u
#define H8_MORPH_SLOTS 8u
#define H8_GRP_ENV_N   5u
#define H8_LFO_N       3u
#define H8_LFO_STEPS   8u

#ifndef H8_WAVE_WT
#define H8_WAVE_WT 1
#endif
#ifndef H8_KERNEL_EXT
#define H8_KERNEL_EXT 1
#endif

enum {
    H8M_PM = 0,    /* Phase Modulation */
    H8M_FM,        /* True Linear Frequency Modulation */
    H8M_PW,        /* Pulse-Width / Duty Phase Warping on any waveform */
    H8M_SYNC,      /* Edge Hard-Sync driven by modulator phase wrap */
    H8M_PD1,       /* Phase Distortion Square/Pulse resonant knee */
    H8M_PD2,       /* Phase Distortion Sawtooth asymmetry */
    H8M_PD3,       /* Phase Distortion Double-Pulse/Formant */
    H8M_N
};

enum {
    H8W_SINE = 0,
    H8W_TRI,
    H8W_SAW,
    H8W_SQR,
    H8W_HALF,
    H8W_ABS,
    H8W_QUART,
    H8W_PULSE,
    H8W_BENT,      /* Asymmetric bent sine */
    H8W_HOLLOW,    /* Odd-harmonic organ hollow wave */
    H8W_SUPERSW,   /* Harmonic rich saw blend */
    H8W_NOISE,     /* Deterministic crisp noise */
#if H8_WAVE_WT
    H8W_KFOLD,     /* K-FOLD: Iridium Kernel self-warped sine-fold */
    H8W_KHYPR,     /* K-HYPR: Iridium Kernel rich asymmetric harmonic operator */
#endif
    /* Extended 64-shape oscillator library (14..63) */
    H8W_TX2 = 14,  /* TX81Z W2: Half-cycle clipped sine */
    H8W_TX3,       /* TX81Z W3: Rectified positive pulse-sine */
    H8W_TX4,       /* TX81Z W4: Alternating half-sine */
    H8W_TX5,       /* TX81Z W5: Octave-gated odd pulse */
    H8W_TX6,       /* TX81Z W6: Double-frequency positive */
    H8W_TX7,       /* TX81Z W7: Crisp octave-even formant */
    H8W_TX8,       /* TX81Z W8: Stepped digital sine */
    H8W_PARAB,     /* Smooth parabolic wave */
    H8W_ORG84,     /* Organ 8'+4' */
    H8W_ORG822,    /* Organ 8'+2-2/3'+2' */
    H8W_ORGFULL,   /* Full drawbar harmonic chord */
    H8W_REED,      /* Oboe/clarinet nasal reed */
    H8W_FLUTE,     /* Warm breathy flute harmonics */
    H8W_CHIME,     /* 1 + 2.76 + 5.4 harmonic chime */
    H8W_BELL17,    /* 1 + 7 + 14 FM tine cluster */
    H8W_METCL,     /* Metallic clang inharmonic */
    H8W_SUBOCT,    /* Sub + fundamental + 5th */
    H8W_FIFTH,     /* Power fifth harmonic stack */
    H8W_VOW_A,     /* Vowel Formant AH */
    H8W_VOW_E,     /* Vowel Formant EH */
    H8W_VOW_I,     /* Vowel Formant EE */
    H8W_VOW_O,     /* Vowel Formant OH */
    H8W_VOW_U,     /* Vowel Formant OO */
    H8W_FORM_N,    /* Nasal formant peak */
    H8W_FORM_C,    /* Choir ensemble formant */
    H8W_FORM_B,    /* Brass formant burst */
    H8W_CHEB2,     /* Chebyshev T2+T3 warmth */
    H8W_CHEB3,     /* Chebyshev T3+T5 bite */
    H8W_CHEB4,     /* Chebyshev T4+T6 glass */
    H8W_CHEB5,     /* Chebyshev T5+T7 edge */
    H8W_SYNCPK,    /* Synced harmonic spike */
    H8W_SAWWRM,    /* Warm 8-harmonic analog saw */
    H8W_SAWFAT,    /* Fat 16-harmonic bright saw */
    H8W_PLS25,     /* 25% pulse spectrum */
    H8W_PLS12,     /* 12% narrow clav pulse */
    H8W_TRIFLD,    /* Wavefolded triangle */
    H8W_SINFOLD,   /* West-coast sine wavefolder */
    H8W_HARD,      /* Saturated odd-harmonic drive */
    H8W_RESPK,     /* Resonant bandpass peak wave */
    H8W_RESNT,     /* Spectral notch comb */
    H8W_BIT4,      /* 4-bit stepped quantize */
    H8W_STAIR8,    /* 8-step digital stair */
    H8W_BELLRG,    /* Ring-mod glassy partial */
    H8W_GONG,      /* Deep metallic gong partials */
    H8W_PINK,      /* Filtered warm pink noise */
    H8W_CRISP,     /* Band-limited air transient */
    H8W_WARPS,     /* Asymmetric phase-warped sine */
    H8W_OCTSAW,    /* Octave-stacked dual saw */
    H8W_GLASSH,    /* High shimmer crystal partials */
    H8W_HYPR,      /* Hyper-harmonic rich stack */
    /* HYPER8 v2 Expanded Band-Limited Waveforms (64..95) */
    H8W_ORG_B3 = 64, /* 64: Hammond 888000008 drawbar warmth */
    H8W_ORG_CHURCH,  /* 65: Principal + octave + quint pipe organ */
    H8W_STR_ENSEM,   /* 66: Lush string harmonic series */
    H8W_STR_CELLO,   /* 67: Rich bowed cello harmonic spectrum */
    H8W_HARP_PLK,    /* 68: Warm plucked harp 1/n^1.5 spectrum */
    H8W_CLAV_RICH,   /* 69: Bright clavinet harmonic spectrum */
    H8W_CLARINET,    /* 70: Odd-only woodwind reed harmonics */
    H8W_OBOE,        /* 71: Double-reed nasal formant harmonics */
    H8W_BASSOON,     /* 72: Deep warm double-reed spectrum */
    H8W_SAX_WARM,    /* 73: Warm tenor reed harmonic blend */
    H8W_HORN_FR,     /* 74: Mellow French horn spectrum */
    H8W_BELL_TINE,   /* 75: Clean 1+2.756+5.404+8.93 bell partials */
    H8W_MARIMBA_W,   /* 76: Woody marimba 1+4+9.2 bar partials */
    H8W_VIBES,       /* 77: Vibraphone shimmer partials */
    H8W_GONG_DEEP,   /* 78: Deep bronze gong inharmonic partials */
    H8W_GAMELAN,     /* 79: Paired bronze shimmer partials */
    H8W_VOX_SOP,     /* 80: Bright soprano vocal formant */
    H8W_VOX_ALTO,    /* 81: Warm alto choral formant */
    H8W_VOX_TENOR,   /* 82: Rich tenor vowel formant */
    H8W_VOX_BASS,    /* 83: Deep resonant bass vocal */
    H8W_FOLD_SIN2,   /* 84: 2-stage clean sine wavefolder */
    H8W_FOLD_SIN3,   /* 85: 3-stage west-coast sine wavefolder */
    H8W_CHEB_ODD,    /* 86: Odd Chebyshev T1+T3+T5 warm edge */
    H8W_CHEB_EVEN,   /* 87: Even Chebyshev T2+T4+T6 glassy bloom */
    H8W_NOISE_LP,    /* 88: Band-limited warm lowpass breath noise */
    H8W_NOISE_BP,    /* 89: Bandpass woody/wind chiff transient */
    H8W_NOISE_AIR,   /* 90: Silky high-shelf air shimmer noise */
    H8W_NOISE_VELV,  /* 91: Crisp velvet impulse noise texture */
    H8W_ASYM_SIN1,   /* 92: Smooth asymmetric FM core 1 */
    H8W_ASYM_SIN2,   /* 93: Warm even-harmonic FM core 2 */
    H8W_TYNE_CORE,   /* 94: Clean tine EP fundamental + soft 7th */
    H8W_GLASS_PURE,  /* 95: Pure crystalline 1 + 4th + 8th partials */
    H8W_N = 96
};

enum {
    H8F_BYPASS = 0,
    H8F_LP12,
    H8F_BP12,
    H8F_HP12,
    H8F_NOTCH,
    H8F_LP24,
    H8F_HP24,
    H8F_PEAK,
    H8F_COMB_POS,
    H8F_COMB_NEG,
    H8F_FORMANT_VOW,
    H8F_MORPH_LP_HP,
    H8F_N
};

enum {
    H8_FLT_SERIES = 0,     /* FLT1 -> FLT2 */
    H8_FLT_PARALLEL,       /* crossfade FLT1 / FLT2 via flt_mix */
    H8_FLT_1_ONLY,         /* FLT1 only */
    H8_FLT_SPLIT_OP_03_47, /* Ops 0..3 -> FLT1, Ops 4..7 -> FLT2 */
    H8_FLT_ROUTE_N
};

enum {
    H8_FLT2_BYPASS = 0,
    H8_FLT2_LP24,
    H8_FLT2_LP12,
    H8_FLT2_HP24,
    H8_FLT2_BP24,
    H8_FLT2_N
};

enum {
    H8G_DST_NONE = 0,
    H8G_DST_FLT1_CUT,
    H8G_DST_FLT2_CUT,
    H8G_DST_PITCH,
    H8G_DST_FM_DEPTH,
    H8G_DST_FOLD_MORPH,
    H8G_DST_PAN_WIDTH,
    H8G_DST_N
};

enum {
    H8L_SIN = 0,
    H8L_TRI,
    H8L_SAW,
    H8L_SQR,
    H8L_SH,
    H8L_RND_SMOOTH,
    H8L_EXP_DEC,
    H8L_STEP8,
    H8L_SHAPE_N
};

enum {
    H8L_DST_NONE = 0,
    H8L_DST_FLT1_CUT,
    H8L_DST_FLT2_CUT,
    H8L_DST_PITCH,
    H8L_DST_FM_DEPTH,
    H8L_DST_MORPH,
    H8L_DST_PW_SYNC,
    H8L_DST_AMP,
    H8L_DST_N
};

typedef struct {
    uint8_t wave;      /* H8W_* (0..95) */
    uint8_t mode;      /* H8M_* | (bit7: fixed_freq) */
    uint8_t coarse;    /* ratio step 0..31 (0 = 0.5x, 1 = 1x, 2 = 2x, ...) or fixed freq band */
    uint8_t fine;      /* 0..99 (+detune factor) */
    uint8_t level;     /* 0..127 */
    uint8_t env_lvl;   /* 0..127 envelope target level bias */
    uint8_t adsr[4];   /* A, D, S, R 0..127 */
    uint8_t vel_sens;  /* 0..127 */
    uint8_t delay;     /* 0..127: 0..2s pre-attack delay */
    uint8_t hold;      /* 0..127: 0..2s peak hold before decay */
    uint8_t env_loop;  /* 0=OFF, 1=STAGE (D->A), 2=FULL (A..D while gate held) */
    uint8_t env_quant; /* 0..15: 0=OFF, 1..15=step-quantize env to N discrete amplitude steps */
    uint8_t dec_shape; /* 0=classic, 1=punch exp, 2=snappy pluck, 3=warm log */
    /* v2 per-operator extensions (zero-safe defaults) */
    int8_t  kbd_scale; /* -64..+63 key-tracking level scaling around C4 (MIDI 60) */
    uint8_t fb_amt;    /* 0..127 per-op self-feedback routed through ADAA2 soft saturator */
    uint8_t pan;       /* 0..127 stereo op placement (64 = center; 0 = center when v2_flags==0 and all ops 0) */
} h8_op_t;

typedef struct {
    uint8_t delay;     /* 0..127 */
    uint8_t atk;       /* 0..127 */
    uint8_t hold;      /* 0..127 */
    uint8_t dec;       /* 0..127 */
    uint8_t sus;       /* 0..127 */
    uint8_t rel;       /* 0..127 */
    int8_t  amt;       /* -64..+63 */
    uint8_t dst;       /* H8G_DST_* */
    uint8_t vel_sens;  /* 0..127 */
} h8_grp_env_t;

typedef struct {
    uint8_t shape;      /* H8L_SIN .. H8L_STEP8 */
    uint8_t rate;       /* 0..127 */
    int8_t  depth;      /* -64..+63 */
    uint8_t dst;        /* H8L_DST_* */
    uint8_t phase_mode; /* 0=FREE, 1=KEY_SYNC */
    uint8_t fade_in;    /* 0..127 */
} h8_lfo_t;

typedef struct {
    uint8_t active_custom;                 /* 0 = use preset template/morph, 1 = custom 8x8 matrix */
    uint8_t morph_algs[H8_MORPH_SLOTS];    /* 8 algorithm template IDs (0..H8_NALG-1) */
    uint8_t mat[H8_NOP][H8_NOP];           /* [dst][src] modulation depth 0..127 */
    uint8_t direct_out[H8_NOP];            /* 0..127 explicit carrier/Direct-Out level */
    h8_op_t op[H8_NOP];
    uint8_t flt_mode;                      /* H8F_* multimode voice filter 1 (0..11) */
    uint8_t flt_cut;                       /* 0..127 cutoff */
    uint8_t flt_res;                       /* 0..127 resonance */
    uint8_t flt_env;                       /* 0..127 env->cutoff depth */
#if H8_KERNEL_EXT
    uint8_t kernel_fb;                     /* 0..127: Kernel per-op cross-feedback boost (0 = bit-exact classic) */
#endif
    /* HYPER8 v2 Dual Filter, 5 Group DAHDSRs & 3 Polyphonic LFOs (zero-safe!) */
    uint8_t      flt2_mode;                /* H8_FLT2_* (0 = BYPASS) */
    uint8_t      flt2_cut;                 /* 0..127 */
    uint8_t      flt2_res;                 /* 0..127 */
    uint8_t      flt2_drive;               /* 0..127 ADAA2 drive */
    uint8_t      flt2_env;                 /* 0..127 env->cutoff depth */
    uint8_t      flt_route;                /* H8_FLT_* */
    uint8_t      flt_mix;                  /* 0..127 */
    uint8_t      v2_flags;                 /* bit0: explicit op pan active */
    h8_grp_env_t grp_env[H8_GRP_ENV_N];    /* G1..G5 assignable DAHDSRs */
    h8_lfo_t     lfo[H8_LFO_N];            /* 3 per-voice LFOs */
    int8_t       lfo3_step[H8_LFO_STEPS];  /* -64..+63 8-step programmable Step-LFO */
} ul_h8_trk_t;

static ul_h8_trk_t ul_h8_cfg[NTRK] __attribute__((section(".pool")));

#endif /* UNLEASHED_UL_HYPER8_STATE_H */
