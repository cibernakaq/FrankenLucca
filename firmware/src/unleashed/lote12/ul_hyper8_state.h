/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote L3: #55 HYPER8 — 8-Operator Hybrid FM / PM / PW-Mod / HTE-Sync / PD1-3 / Algo-Morph Synth */
#ifndef UNLEASHED_UL_HYPER8_STATE_H
#define UNLEASHED_UL_HYPER8_STATE_H

#define H8_NOP    8u
#define H8_POLY   16u
#define H8_NALG   32u
#define H8_MORPH_SLOTS 8u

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
    H8W_N = 64
};

enum {
    H8F_BYPASS = 0,
    H8F_LP12,
    H8F_BP12,
    H8F_HP12,
    H8F_NOTCH,
    H8F_N
};

typedef struct {
    uint8_t wave;      /* H8W_* (0..63) */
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
} h8_op_t;

typedef struct {
    uint8_t active_custom;                 /* 0 = use preset template/morph, 1 = custom 8x8 matrix */
    uint8_t morph_algs[H8_MORPH_SLOTS];    /* 8 algorithm template IDs (0..H8_NALG-1) */
    uint8_t mat[H8_NOP][H8_NOP];           /* [dst][src] modulation depth 0..127 */
    uint8_t direct_out[H8_NOP];            /* 0..127 explicit carrier/Direct-Out level */
    h8_op_t op[H8_NOP];
    uint8_t flt_mode;                      /* H8F_* multimode voice filter */
    uint8_t flt_cut;                       /* 0..127 cutoff */
    uint8_t flt_res;                       /* 0..127 resonance */
    uint8_t flt_env;                       /* 0..127 env->cutoff depth */
#if H8_KERNEL_EXT
    uint8_t kernel_fb;                     /* 0..127: Kernel per-op cross-feedback boost (0 = bit-exact classic) */
#endif
} ul_h8_trk_t;

static ul_h8_trk_t ul_h8_cfg[NTRK] __attribute__((section(".pool")));

#endif /* UNLEASHED_UL_HYPER8_STATE_H */
