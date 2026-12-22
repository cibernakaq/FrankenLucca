/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote L2: #54 VOX SING — Polyphonic Text-to-Singing Formant & FOF Engine (<= 60 chars, ES/EN) */
#ifndef UNLEASHED_UL_SING_STATE_H
#define UNLEASHED_UL_SING_STATE_H

#define UL_SING_TXT_MAX   60u
#define UL_SING_MAX_UNITS 64u
#define UL_SING_POLY      12u

enum {
    SING_LANG_ES = 0,
    SING_LANG_EN = 1,
    SING_LANG_N  = 2
};

enum {
    SING_ADV_SYLL = 0, /* 1 syllable (or unison chord) per keypress */
    SING_ADV_WORD = 1, /* 1 full word per keypress (cycles word syllables while held) */
    SING_ADV_PHON = 2, /* rapid consonant/vowel phonetic step per keypress */
    SING_ADV_AUTO = 3, /* auto-advance entire phrase smoothly while note held */
    SING_ADV_WAV  = 4, /* v5.26: pitch-tracked 2-grain PSOLA playback of tts_slot.wav */
    SING_ADV_N    = 5
};

enum {
    SV_AA = 0, /* father / a */
    SV_AE = 1, /* cat / bright ae */
    SV_EH = 2, /* bed / e */
    SV_IY = 3, /* see / i */
    SV_OH = 4, /* more / o */
    SV_OO = 5, /* moon / u */
    SV_AH = 6, /* cup / schwa */
    SV_ER = 7, /* bird / r-color */
    SV_IH = 8, /* bit / relaxed i */
    SV_UH = 9, /* book / relaxed u */
    SV_AO = 10,/* thought / open o */
    SV_UW = 11,/* lute / high rounded u */
    SV_N  = 12
};

enum {
    SC_NONE = 0,
    SC_P, SC_T, SC_K,
    SC_B, SC_D, SC_G,
    SC_F, SC_S, SC_SH, SC_CH, SC_TH, SC_H,
    SC_M, SC_N_CONS, SC_L, SC_R,
    SC_V, SC_Z, SC_W, SC_Y,
    SC_JH, SC_DH, SC_R_ES,
    SC_N
};

typedef struct {
    uint8_t onset;      /* SC_* initial consonant (0 = none) */
    uint8_t onset2;     /* SC_* optional 2nd consonant in cluster (e.g. FR/FL/PR/GR/SP/TR/BR) */
    uint8_t v1;         /* SV_* primary vowel */
    uint8_t v2;         /* SV_* diphthong target (0xFF = steady vowel) */
    uint8_t coda_flags; /* bits 0..4: SC_* coda; bit 5: word_start; bits 6..7: label hint */
    char    lbl[5];     /* compact display token of this syllable (NUL-terminated) */
} ul_sing_unit_t;

typedef struct {
    char           text[UL_SING_TXT_MAX + 1u];
    uint8_t        lang;     /* SING_LANG_* */
    uint8_t        adv_mode; /* SING_ADV_* */
    uint8_t        speed;    /* 0..127 articulation & progression speed */
    uint8_t        txt_len;  /* 0..UL_SING_TXT_MAX */
    uint8_t        unit_cnt; /* 1..UL_SING_MAX_UNITS */
    ul_sing_unit_t units[UL_SING_MAX_UNITS];
} ul_sing_cfg_t;

typedef struct {
    uint8_t  cursor;
    uint8_t  chord_unit;
    uint32_t chord_win; /* ~25 ms chord synchronization window in samples */
    uint32_t auto_cnt;
    uint8_t  last_unit;
} ul_sing_rt_t;

static ul_sing_cfg_t ul_sing_cfg[NTRK] __attribute__((section(".pool")));
static ul_sing_rt_t  ul_sing_rt[NTRK]  __attribute__((section(".pool")));

/* v5.30 Fase A: Clean-room Klatt-80 atomic phoneme stream (Fase B eSpeak NG-ready ABI).
 * Kept strictly separate from ul_sing_cfg_t so "SING" project/preset TLV layout is unchanged. */
#define UL_SING_MAX_PHON 160u

enum {
    SPH_SIL = 0,
    SPH_STOP_VL,  /* voiceless stop closure (silent) */
    SPH_STOP_V,   /* voiced stop closure (low voice bar) */
    /* 12 vowels (aligned with SV_AA..SV_UW) */
    SPH_AA, SPH_AE, SPH_EH, SPH_IY, SPH_OH, SPH_OO,
    SPH_AH, SPH_ER, SPH_IH, SPH_UH, SPH_AO, SPH_UW,
    /* 6 plosives */
    SPH_P, SPH_T, SPH_K, SPH_B, SPH_D, SPH_G,
    /* 8 fricatives / affricates / aspirate */
    SPH_F, SPH_V, SPH_TH, SPH_DH, SPH_S, SPH_Z, SPH_SH, SPH_CH, SPH_JH, SPH_H,
    /* 7 sonorants (nasals, liquids, Spanish tap, glides) */
    SPH_M, SPH_N, SPH_L, SPH_R, SPH_R_ES, SPH_W, SPH_Y,
    SPH_N_PHON
};

enum {
    SPH_FLG_STRESSED   = 1u,
    SPH_FLG_WORD_START = 2u,
    SPH_FLG_WORD_END   = 4u,
    SPH_FLG_DIPHTH_2ND = 8u
};

typedef struct {
    uint8_t ph;       /* SPH_* phoneme ID */
    uint8_t dur_ms;   /* nominal duration in ms */
    uint8_t unit_idx; /* parent syllable unit index (0..unit_cnt-1) */
    uint8_t flags;    /* SPH_FLG_* */
} ul_sing_phon_t;

typedef struct {
    uint16_t       n_phon;
    uint8_t        src_backend; /* 0 = internal G2P, 1 = reserved Fase B eSpeak NG */
    uint8_t        rsv;
    ul_sing_phon_t ph[UL_SING_MAX_PHON];
} ul_sing_stream_t;

static ul_sing_stream_t ul_sing_stream[NTRK] __attribute__((section(".pool")));
static uint8_t ul_sing_coda2[NTRK][UL_SING_MAX_UNITS] __attribute__((section(".pool")));
static uint8_t ul_sing_stress_ovr[NTRK][UL_SING_MAX_UNITS] __attribute__((section(".pool")));

#if !defined(__PI32V2__)
#define UL_SING_WAV_MAX (44100u * 10u)
static int16_t  ul_sing_wav_buf[UL_SING_WAV_MAX] __attribute__((section(".pool")));
static uint32_t ul_sing_wav_len;
static uint32_t ul_sing_wav_sr;
static uint8_t  ul_sing_wav_loaded;
#endif

static void ul_sing_compile_stream(uint32_t ti);
static void ul_sing_reparse(uint32_t ti);
static void ul_sing_set_text(uint32_t ti, const char *txt, int32_t lang_or_neg);
static void ul_sing_apply_preset(uint32_t ti, uint32_t pi);
static int  ul_sing_load_wav_mem(uint32_t ti, const uint8_t *data, uint32_t len);
static void ul_sing_ensure_default(uint32_t ti);
static void ul_sing_block_tick(uint32_t n);

#endif /* UNLEASHED_UL_SING_STATE_H */
