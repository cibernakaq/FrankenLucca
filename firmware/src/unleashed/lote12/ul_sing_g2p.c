/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Thin Felucca adapter delegating bilingual G2P, syllabification, phoneme stream
 * compilation, and WAV resampling to firmware/src/fl_orig/kernels/voxsing_g2p_kernel.h. */
#ifndef UNLEASHED_UL_SING_G2P_C
#define UNLEASHED_UL_SING_G2P_C

#include "../../fl_orig/kernels/voxsing_g2p_kernel.h"

_Static_assert(sizeof(ul_sing_unit_t) == sizeof(fl_sing_unit_t), "sing unit ABI");
_Static_assert(sizeof(ul_sing_cfg_t) == sizeof(fl_sing_cfg_t), "sing cfg ABI");
_Static_assert(sizeof(ul_sing_phon_t) == sizeof(fl_sing_phon_t), "sing phon ABI");
_Static_assert(sizeof(ul_sing_stream_t) == sizeof(fl_sing_stream_t), "sing stream ABI");
_Static_assert(sizeof(ul_sing_rt_t) == sizeof(fl_sing_rt_t), "sing rt ABI");

static void ul_sing_normalize_str(const char *in, char *out, uint32_t cap)
{
    fl_sing_normalize_str(in, out, cap);
}

static void ul_sing_compile_stream(uint32_t ti)
{
    ti %= NTRK;
    fl_sing_compile_stream((const fl_sing_cfg_t *)&ul_sing_cfg[ti],
                           ul_sing_coda2[ti],
                           ul_sing_stress_ovr[ti],
                           (fl_sing_stream_t *)&ul_sing_stream[ti]);
}

static void ul_sing_reparse(uint32_t ti)
{
    ti %= NTRK;
    fl_sing_reparse((fl_sing_cfg_t *)&ul_sing_cfg[ti],
                    (fl_sing_stream_t *)&ul_sing_stream[ti],
                    ul_sing_coda2[ti],
                    ul_sing_stress_ovr[ti],
                    (fl_sing_rt_t *)&ul_sing_rt[ti]);
}

#define VOXSING_NPRESETS_TXT 27u
static const char *const VOXSING_PRESET_TEXT[VOXSING_NPRESETS_TXT] = {
    "HOLA FRANKENLUCCA CANTANDO",          /* 0: SING INIT */
    "CORO CELESTIAL DE LUZ",               /* 1: SPANISH CHOIR */
    "WE ARE THE GOLDEN CHOIR",             /* 2: ENGLISH CHOIR */
    "PALABRAS QUE FLUYEN LIBRES",          /* 3: WORD FLOW */
    "SUENA LA VOZ DEL VIENTO",             /* 4: AUTO PHRASE */
    "ROBOT SYSTEM ONLINE NOW",             /* 5: ROBOT TEXT */
    "CYBORG SIGNAL ACTIVATED",             /* 6: CYBORG SING */
    "CANTUS SANCTUS IN PACE",              /* 7: GREGORIAN TEXT */
    "ANGELS RISE IN SILVER LIGHT",         /* 8: ANGEL SING */
    "SUSURRO SUAVE EN LA NOCHE",           /* 9: WHISPER SING */
    "VOZ PROFUNDA DE TIERRA",              /* 10: SPANISH BARITONE */
    "SOMBRA DULCE Y ETERNA",               /* 11: CONTRALTO */
    "MONJE GREGORIANO DEL SUR",            /* 12: GREGORIAN MONK */
    "SPECTRAL ECHO IN THE VOID",           /* 13: SPECTRAL TEXT */
    "GORILLA ROARS IN JUNGLE",             /* 14: GORILLA SING */
    "ALIEN TRANSMISSION RECEIVED",         /* 15: ALIEN MESSAGE */
    "HELLO WORLD I AM ALIVE",              /* 16: PHRASE HELLO WORLD */
    "WE SING CLEAR MUSIC NOW",             /* 17: PHRASE CLEAR MUSIC */
    "FUTURE SOUND IN THE NIGHT",           /* 18: PHRASE FUTURE SOUND */
    "ONE TWO THREE FOUR FIVE",             /* 19: PHRASE COUNT 1 TO 5 */
    "OPEN SKY AND GOLDEN TIME",            /* 20: PHRASE OPEN SKY */
    "HOLA MUNDO MUSICA VIVA",              /* 21: PHRASE HOLA MUNDO */
    "CANTA CONMIGO EN LA LUZ",             /* 22: PHRASE CANTA CONMIGO */
    "TIERRA CIELO VIENTO LIBRE",           /* 23: PHRASE TIERRA CIELO */
    "FRANKENLUCCA ON THE BEAT",            /* 24: PRODUCER TAG */
    "HANDS UP MAKE SOME NOISE",            /* 25: HYPE CHANT */
    "CHOP THE SOUND RIGHT NOW",            /* 26: RAP CHOP VOX */
};

static const uint8_t VOXSING_PRESET_LANG[VOXSING_NPRESETS_TXT] = {
    SING_LANG_ES, SING_LANG_ES, SING_LANG_EN, SING_LANG_ES,
    SING_LANG_ES, SING_LANG_EN, SING_LANG_EN, SING_LANG_ES,
    SING_LANG_EN, SING_LANG_ES, SING_LANG_ES, SING_LANG_ES,
    SING_LANG_ES, SING_LANG_EN, SING_LANG_EN, SING_LANG_EN,
    SING_LANG_EN, SING_LANG_EN, SING_LANG_EN, SING_LANG_EN,
    SING_LANG_EN, SING_LANG_ES, SING_LANG_ES, SING_LANG_ES,
    SING_LANG_EN, SING_LANG_EN, SING_LANG_EN,
};

static void ul_sing_apply_preset(uint32_t ti, uint32_t pi)
{
    uint32_t idx = pi % VOXSING_NPRESETS_TXT;
    ti %= NTRK;
    ul_sing_set_text(ti, VOXSING_PRESET_TEXT[idx], (int32_t)VOXSING_PRESET_LANG[idx]);
    ul_sing_cfg[ti].adv_mode = (uint8_t)clamp(trk[ti].p[P_E1], 0, SING_ADV_N - 1);
    ul_sing_cfg[ti].speed    = (uint8_t)clamp(trk[ti].p[P_E3], 0, 127);
    ul_sing_rt[ti].cursor    = 0u;
    ul_sing_rt[ti].auto_cnt  = 0u;
    ul_sing_rt[ti].last_unit = 0u;
}

static int ul_sing_load_wav_mem(uint32_t ti, const uint8_t *data, uint32_t len)
{
#if !defined(__PI32V2__)
    int out_n = fl_sing_decode_wav_mem(data, len, (float)FS, ul_sing_wav_buf, UL_SING_WAV_MAX);
    if (out_n <= 0) {
        return 0;
    }
    ul_sing_wav_len = (uint32_t)out_n;
    ul_sing_wav_sr = (uint32_t)FS;
    ul_sing_wav_loaded = 1u;
    ti %= NTRK;
    ul_sing_cfg[ti].adv_mode = SING_ADV_WAV;
    trk[ti].p[P_E1] = SING_ADV_WAV;
    return out_n;
#else
    (void)ti;
    (void)data;
    (void)len;
    return 0;
#endif
}

static void ul_sing_ensure_default(uint32_t ti)
{
    ti %= NTRK;
    ul_sing_cfg_t *cfg = &ul_sing_cfg[ti];
    if (!cfg->text[0]) {
        str_cpy(cfg->text, VOXSING_PRESET_TEXT[0], sizeof cfg->text);
        cfg->speed = 64u;
        ul_sing_reparse(ti);
    } else if (cfg->unit_cnt == 0u) {
        ul_sing_reparse(ti);
    } else if (ul_sing_stream[ti].n_phon == 0u) {
        ul_sing_compile_stream(ti);
    }
}

static void ul_sing_set_text(uint32_t ti, const char *txt, int32_t lang_or_neg)
{
    ti %= NTRK;
    fl_sing_set_text((fl_sing_cfg_t *)&ul_sing_cfg[ti],
                     (fl_sing_stream_t *)&ul_sing_stream[ti],
                     ul_sing_coda2[ti],
                     ul_sing_stress_ovr[ti],
                     (fl_sing_rt_t *)&ul_sing_rt[ti],
                     txt, lang_or_neg);
}

static void ul_sing_block_tick(uint32_t n)
{
    uint32_t ti;
    for (ti = 0u; ti < NTRK; ti++) {
        if (ul_sing_rt[ti].chord_win > n) {
            ul_sing_rt[ti].chord_win -= n;
        } else {
            ul_sing_rt[ti].chord_win = 0u;
        }
#ifdef ENGI_VOXSING
        if (trk[ti].engine == ENGI_VOXSING && ul_sing_cfg[ti].text[0]) {
            uint8_t kl = (uint8_t)clamp(trk[ti].p[P_E2], 0, SING_LANG_N - 1);
            if (ul_sing_cfg[ti].lang != kl) {
                ul_sing_cfg[ti].lang = kl;
                ul_sing_reparse(ti);
            }
        }
#endif
    }
}

#endif /* UNLEASHED_UL_SING_G2P_C */
