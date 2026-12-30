/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 Bilingual Clean-Room Grapheme-to-Phoneme (G2P), Syllabifier & WAV Resampler
 * for #54 LYRIC-VOX (VOX SING, <= 60 chars, ES/EN).
 * Zero dependency on core.h, dsp_float.h, ul_dsp_compat.h, or any GPL shell;
 * zero mutable static/global variables. */
#ifndef FL_ORIG_VOXSING_G2P_KERNEL_H
#define FL_ORIG_VOXSING_G2P_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_SING_TXT_MAX   60u
#define FL_SING_MAX_UNITS 64u
#define FL_SING_MAX_PHON  160u
#define FL_SING_POLY      12u

enum {
    FL_SING_LANG_ES = 0,
    FL_SING_LANG_EN = 1,
    FL_SING_LANG_N  = 2
};

enum {
    FL_SING_ADV_SYLL = 0,
    FL_SING_ADV_WORD = 1,
    FL_SING_ADV_PHON = 2,
    FL_SING_ADV_AUTO = 3,
    FL_SING_ADV_WAV  = 4,
    FL_SING_ADV_N    = 5
};

enum {
    FL_SV_AA = 0,
    FL_SV_AE = 1,
    FL_SV_EH = 2,
    FL_SV_IY = 3,
    FL_SV_OH = 4,
    FL_SV_OO = 5,
    FL_SV_AH = 6,
    FL_SV_ER = 7,
    FL_SV_IH = 8,
    FL_SV_UH = 9,
    FL_SV_AO = 10,
    FL_SV_UW = 11,
    FL_SV_N  = 12
};

enum {
    FL_SC_NONE = 0,
    FL_SC_P, FL_SC_T, FL_SC_K,
    FL_SC_B, FL_SC_D, FL_SC_G,
    FL_SC_F, FL_SC_S, FL_SC_SH, FL_SC_CH, FL_SC_TH, FL_SC_H,
    FL_SC_M, FL_SC_N_CONS, FL_SC_L, FL_SC_R,
    FL_SC_V, FL_SC_Z, FL_SC_W, FL_SC_Y,
    FL_SC_JH, FL_SC_DH, FL_SC_R_ES,
    FL_SC_N
};

enum {
    FL_SPH_SIL = 0,
    FL_SPH_STOP_VL,
    FL_SPH_STOP_V,
    FL_SPH_AA, FL_SPH_AE, FL_SPH_EH, FL_SPH_IY, FL_SPH_OH, FL_SPH_OO,
    FL_SPH_AH, FL_SPH_ER, FL_SPH_IH, FL_SPH_UH, FL_SPH_AO, FL_SPH_UW,
    FL_SPH_P, FL_SPH_T, FL_SPH_K, FL_SPH_B, FL_SPH_D, FL_SPH_G,
    FL_SPH_F, FL_SPH_V, FL_SPH_TH, FL_SPH_DH, FL_SPH_S, FL_SPH_Z,
    FL_SPH_SH, FL_SPH_CH, FL_SPH_JH, FL_SPH_H,
    FL_SPH_M, FL_SPH_N, FL_SPH_L, FL_SPH_R, FL_SPH_R_ES, FL_SPH_W, FL_SPH_Y,
    FL_SPH_N_PHON
};

enum {
    FL_SPH_FLG_STRESSED   = 1u,
    FL_SPH_FLG_WORD_START = 2u,
    FL_SPH_FLG_WORD_END   = 4u,
    FL_SPH_FLG_DIPHTH_2ND = 8u
};

typedef struct {
    uint8_t onset;
    uint8_t onset2;
    uint8_t v1;
    uint8_t v2;
    uint8_t coda_flags;
    char    lbl[5];
} fl_sing_unit_t;

typedef struct {
    char           text[FL_SING_TXT_MAX + 1u];
    uint8_t        lang;
    uint8_t        adv_mode;
    uint8_t        speed;
    uint8_t        txt_len;
    uint8_t        unit_cnt;
    fl_sing_unit_t units[FL_SING_MAX_UNITS];
} fl_sing_cfg_t;

typedef struct {
    uint8_t  cursor;
    uint8_t  chord_unit;
    uint32_t chord_win;
    uint32_t auto_cnt;
    uint8_t  last_unit;
} fl_sing_rt_t;

typedef struct {
    uint8_t ph;
    uint8_t dur_ms;
    uint8_t unit_idx;
    uint8_t flags;
} fl_sing_phon_t;

typedef struct {
    uint16_t       n_phon;
    uint8_t        src_backend;
    uint8_t        rsv;
    fl_sing_phon_t ph[FL_SING_MAX_PHON];
} fl_sing_stream_t;

static inline uint32_t fl_sing_strlen(const char *s)
{
    uint32_t n = 0u;
    if (!s) {
        return 0u;
    }
    while (s[n]) {
        n++;
    }
    return n;
}

static inline void fl_sing_strcpy(char *dst, const char *src, uint32_t cap)
{
    uint32_t i = 0u;
    if (!dst || cap == 0u) {
        return;
    }
    if (src) {
        while (src[i] && i + 1u < cap) {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = 0;
}

static inline int fl_sing_is_vowel_ch(char c)
{
    return c == 'A' || c == 'E' || c == 'I' || c == 'O' || c == 'U' || c == 'Y';
}

static inline uint8_t fl_sing_cons_char(char c, uint32_t lang)
{
    switch (c) {
    case 'P': return FL_SC_P;
    case 'T': return FL_SC_T;
    case 'K': case 'Q': return FL_SC_K;
    case 'B': return FL_SC_B;
    case 'V': return (lang == FL_SING_LANG_ES) ? FL_SC_B : FL_SC_V;
    case 'D': return FL_SC_D;
    case 'G': return FL_SC_G;
    case 'F': return FL_SC_F;
    case 'S': return FL_SC_S;
    case 'Z': return (lang == FL_SING_LANG_ES) ? FL_SC_S : FL_SC_Z;
    case 'J': return (lang == FL_SING_LANG_ES) ? FL_SC_H : FL_SC_JH;
    case 'H': return (lang == FL_SING_LANG_ES) ? FL_SC_NONE : FL_SC_H;
    case 'M': return FL_SC_M;
    case 'N': return FL_SC_N_CONS;
    case 'L': return FL_SC_L;
    case 'R': return FL_SC_R;
    case 'C': return FL_SC_K;
    case 'X': return (lang == FL_SING_LANG_ES) ? FL_SC_S : FL_SC_Z;
    case 'W': return FL_SC_W;
    case 'Y': return FL_SC_Y;
    default:  return FL_SC_NONE;
    }
}

static inline uint8_t fl_sing_parse_cons(const char *s, uint32_t len, uint32_t p, uint32_t lang, uint32_t *step)
{
    char c0 = s[p], c1 = (p + 1u < len) ? s[p + 1u] : 0;
    *step = 1u;
    if (c0 == 'C' && c1 == 'H') { *step = 2u; return FL_SC_CH; }
    if (c0 == 'S' && c1 == 'H') { *step = 2u; return FL_SC_SH; }
    if (c0 == 'T' && c1 == 'H') { *step = 2u; return FL_SC_TH; }
    if (c0 == 'P' && c1 == 'H') { *step = 2u; return FL_SC_F; }
    if (c0 == 'C' && c1 == 'K') { *step = 2u; return FL_SC_K; }
    if (c0 == 'R' && c1 == 'R') { *step = 2u; return FL_SC_R; }
    if (c0 == 'L' && c1 == 'L') { *step = 2u; return (lang == FL_SING_LANG_ES) ? FL_SC_Y : FL_SC_L; }
    if (c0 == 'G' && c1 == 'H') { *step = 2u; return (lang == FL_SING_LANG_EN) ? FL_SC_NONE : FL_SC_G; }
    if (c0 == 'W' && c1 == 'H') { *step = 2u; return FL_SC_W; }
    if (c0 == 'T' && c1 == 'R') { *step = 1u; return FL_SC_T; }
    if (c0 == 'S' && (c1 == 'P' || c1 == 'T' || c1 == 'K')) { *step = 1u; return FL_SC_S; }
    if (c0 == 'N' && c1 == 'Y') { *step = 2u; return FL_SC_N_CONS; }
    if (c0 == 'Q' && c1 == 'U') { *step = 2u; return FL_SC_K; }
    if (c0 == 'G' && c1 == 'U' && (p + 2u < len) && (s[p + 2u] == 'E' || s[p + 2u] == 'I')) {
        *step = 2u;
        return FL_SC_G;
    }
    if (c0 == 'C' && (c1 == 'E' || c1 == 'I')) {
        return FL_SC_S;
    }
    if (c0 == 'G' && (c1 == 'E' || c1 == 'I')) {
        return (lang == FL_SING_LANG_ES) ? FL_SC_H : FL_SC_CH;
    }
    if (c0 == 'N' && c1 == 'G') { *step = 2u; return FL_SC_N_CONS; }
    return fl_sing_cons_char(c0, lang);
}

static inline uint8_t fl_sing_map_single_vowel(char v, uint32_t lang)
{
    if (lang == FL_SING_LANG_ES) {
        switch (v) {
        case 'A': return FL_SV_AA;
        case 'E': return FL_SV_EH;
        case 'I': case 'Y': return FL_SV_IY;
        case 'O': return FL_SV_OH;
        case 'U': return FL_SV_OO;
        default:  return FL_SV_AA;
        }
    }
    switch (v) {
    case 'A': return FL_SV_AE;
    case 'E': return FL_SV_EH;
    case 'I': case 'Y': return FL_SV_IH;
    case 'O': return FL_SV_AO;
    case 'U': return FL_SV_UH;
    default:  return FL_SV_AH;
    }
}

static inline uint32_t fl_sing_parse_vowel(const char *s, uint32_t len, uint32_t p,
                                           uint32_t lang, uint8_t *v1, uint8_t *v2)
{
    char c0 = s[p], c1 = (p + 1u < len) ? s[p + 1u] : 0;
    *v2 = 0xFFu;
    if (lang == FL_SING_LANG_EN) {
        if ((c0 == 'E' && c1 == 'E') || (c0 == 'E' && c1 == 'A')) { *v1 = FL_SV_IY; return 2u; }
        if (c0 == 'O' && c1 == 'O') { *v1 = FL_SV_UW; return 2u; }
        if (c0 == 'O' && (c1 == 'A' || c1 == 'W')) { *v1 = FL_SV_OH; *v2 = FL_SV_OO; return 2u; }
        if ((c0 == 'A' && (c1 == 'I' || c1 == 'Y')) || (c0 == 'E' && c1 == 'I')) { *v1 = FL_SV_EH; *v2 = FL_SV_IY; return 2u; }
        if (c0 == 'O' && c1 == 'U') { *v1 = FL_SV_AA; *v2 = FL_SV_OO; return 2u; }
        if (c0 == 'O' && (c1 == 'I' || c1 == 'Y')) { *v1 = FL_SV_AO; *v2 = FL_SV_IY; return 2u; }
        if ((c0 == 'A' && c1 == 'W') || (c0 == 'A' && c1 == 'U')) { *v1 = FL_SV_AO; return 2u; }
        if (c0 == 'I' && c1 == 'G' && (p + 2u < len) && s[p + 2u] == 'H') { *v1 = FL_SV_AA; *v2 = FL_SV_IY; return 3u; }
        if ((c0 == 'E' || c0 == 'I' || c0 == 'U') && c1 == 'R') {
            char c2 = (p + 2u < len) ? s[p + 2u] : 0;
            if (!fl_sing_is_vowel_ch(c2)) {
                *v1 = FL_SV_ER;
                return 2u;
            }
        }
        if (p + 2u < len && !fl_sing_is_vowel_ch(c1) && s[p + 1u] != ' ' && s[p + 1u] != '-' &&
            s[p + 2u] == 'E' &&
            (p + 3u == len || s[p + 3u] == ' ' || s[p + 3u] == '-')) {
            if (c0 == 'A') { *v1 = FL_SV_EH; *v2 = FL_SV_IY; return 1u; }
            if (c0 == 'I') { *v1 = FL_SV_AA; *v2 = FL_SV_IY; return 1u; }
            if (c0 == 'O') { *v1 = FL_SV_OH; *v2 = FL_SV_OO; return 1u; }
            if (c0 == 'U') { *v1 = FL_SV_IY; *v2 = FL_SV_UW; return 1u; }
        }
        *v1 = fl_sing_map_single_vowel(c0, lang);
        return 1u;
    }
    if (fl_sing_is_vowel_ch(c1) && c1 != 'Y') {
        uint8_t a = fl_sing_map_single_vowel(c0, FL_SING_LANG_ES);
        uint8_t b = fl_sing_map_single_vowel(c1, FL_SING_LANG_ES);
        if (a != b) {
            *v1 = a;
            *v2 = b;
            return 2u;
        }
        *v1 = a;
        return 2u;
    }
    *v1 = fl_sing_map_single_vowel(c0, FL_SING_LANG_ES);
    return 1u;
}

static inline void fl_sing_normalize_str(const char *in, char *out, uint32_t cap)
{
    uint32_t i = 0u, w = 0u;
    int prev_sp = 1;
    if (!out || cap == 0u) {
        return;
    }
    while (in && in[i] && w + 1u < cap) {
        unsigned char uc = (unsigned char)in[i++];
        char c = (char)uc;
        if (uc == 0xC3u && in[i]) {
            unsigned char u2 = (unsigned char)in[i++];
            if (u2 == 0xA1u || u2 == 0x81u) { c = 'A'; }
            else if (u2 == 0xA9u || u2 == 0x89u) { c = 'E'; }
            else if (u2 == 0xADu || u2 == 0x8Du) { c = 'I'; }
            else if (u2 == 0xB3u || u2 == 0x93u) { c = 'O'; }
            else if (u2 == 0xBAu || u2 == 0x9Au || u2 == 0xBCu || u2 == 0x9Cu) { c = 'U'; }
            else if (u2 == 0xB1u || u2 == 0x91u) {
                if (w + 2u < cap) {
                    out[w++] = 'N';
                    out[w++] = 'Y';
                    prev_sp = 0;
                }
                continue;
            } else {
                c = ' ';
            }
        }
        if (c >= 'a' && c <= 'z') {
            c = (char)(c - 'a' + 'A');
        }
        if (c == '\r' || c == '\n' || c == '\t' || c == '_' || c == ',' || c == '.') {
            c = ' ';
        }
        if (c == ' ') {
            if (!prev_sp) {
                out[w++] = ' ';
                prev_sp = 1;
            }
        } else if ((c >= 'A' && c <= 'Z') || c == '-' || (c >= '0' && c <= '9')) {
            out[w++] = c;
            prev_sp = 0;
        }
    }
    while (w > 0u && out[w - 1u] == ' ') {
        w--;
    }
    out[w] = 0;
}

typedef struct {
    const char *word;
    uint8_t     lang;
    uint8_t     n_units;
    int8_t      stress_syl;
    struct { uint8_t o1, o2, v1, v2, coda, coda2; const char *lbl; } u[4];
} fl_sing_exc_t;

static const fl_sing_exc_t FL_SING_EXC[] = {
    { "WE",           FL_SING_LANG_EN, 1, -1, { {FL_SC_W, FL_SC_NONE, FL_SV_IY, 0xFF, FL_SC_NONE, FL_SC_NONE, "WE"} } },
    { "THE",          FL_SING_LANG_EN, 1, -1, { {FL_SC_DH, FL_SC_NONE, FL_SV_AH, 0xFF, FL_SC_NONE, FL_SC_NONE, "THE"} } },
    { "CHOIR",        FL_SING_LANG_EN, 2,  0, { {FL_SC_K, FL_SC_W, FL_SV_AA, FL_SV_IY, FL_SC_NONE, FL_SC_NONE, "KWAI"}, {FL_SC_NONE, FL_SC_NONE, FL_SV_ER, 0xFF, FL_SC_NONE, FL_SC_NONE, "ER"} } },
    { "CYBORG",       FL_SING_LANG_EN, 2,  0, { {FL_SC_S, FL_SC_NONE, FL_SV_AA, FL_SV_IY, FL_SC_NONE, FL_SC_NONE, "SY"}, {FL_SC_B, FL_SC_NONE, FL_SV_AO, 0xFF, FL_SC_R, FL_SC_G, "BORG"} } },
    { "RECEIVED",     FL_SING_LANG_EN, 2,  1, { {FL_SC_R, FL_SC_NONE, FL_SV_IH, 0xFF, FL_SC_NONE, FL_SC_NONE, "RE"}, {FL_SC_S, FL_SC_NONE, FL_SV_IY, 0xFF, FL_SC_V, FL_SC_D, "CEIV"} } },
    { "TRANSMISSION", FL_SING_LANG_EN, 3,  1, { {FL_SC_T, FL_SC_R, FL_SV_AE, 0xFF, FL_SC_N_CONS, FL_SC_S, "TRAN"}, {FL_SC_M, FL_SC_NONE, FL_SV_IH, 0xFF, FL_SC_NONE, FL_SC_NONE, "MI"}, {FL_SC_SH, FL_SC_NONE, FL_SV_AH, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "SHUN"} } },
    { "FLUYEN",       FL_SING_LANG_ES, 2,  0, { {FL_SC_F, FL_SC_L, FL_SV_OO, 0xFF, FL_SC_NONE, FL_SC_NONE, "FLU"}, {FL_SC_Y, FL_SC_NONE, FL_SV_EH, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "YEN"} } },
    { "HELLO",        FL_SING_LANG_EN, 2,  1, { {FL_SC_H, FL_SC_NONE, FL_SV_EH, 0xFF, FL_SC_NONE, FL_SC_NONE, "HE"}, {FL_SC_L, FL_SC_NONE, FL_SV_OH, FL_SV_OO, FL_SC_NONE, FL_SC_NONE, "LLO"} } },
    { "WORLD",        FL_SING_LANG_EN, 1,  0, { {FL_SC_W, FL_SC_NONE, FL_SV_ER, 0xFF, FL_SC_L, FL_SC_D, "WRLD"} } },
    { "VOICE",        FL_SING_LANG_EN, 1,  0, { {FL_SC_V, FL_SC_NONE, FL_SV_AO, FL_SV_IY, FL_SC_S, FL_SC_NONE, "VOIS"} } },
    { "MUSIC",        FL_SING_LANG_EN, 2,  0, { {FL_SC_M, FL_SC_Y, FL_SV_UW, 0xFF, FL_SC_NONE, FL_SC_NONE, "MYU"}, {FL_SC_Z, FL_SC_NONE, FL_SV_IH, 0xFF, FL_SC_K, FL_SC_NONE, "ZIK"} } },
    { "SYNTH",        FL_SING_LANG_EN, 1,  0, { {FL_SC_S, FL_SC_NONE, FL_SV_IH, 0xFF, FL_SC_N_CONS, FL_SC_TH, "SYNT"} } },
    { "SYSTEM",       FL_SING_LANG_EN, 2,  0, { {FL_SC_S, FL_SC_NONE, FL_SV_IH, 0xFF, FL_SC_S, FL_SC_NONE, "SYS"}, {FL_SC_T, FL_SC_NONE, FL_SV_AH, 0xFF, FL_SC_M, FL_SC_NONE, "TEM"} } },
    { "FUTURE",       FL_SING_LANG_EN, 2,  0, { {FL_SC_F, FL_SC_Y, FL_SV_UW, 0xFF, FL_SC_NONE, FL_SC_NONE, "FYU"}, {FL_SC_CH, FL_SC_NONE, FL_SV_ER, 0xFF, FL_SC_NONE, FL_SC_NONE, "CHER"} } },
    { "CLEAR",        FL_SING_LANG_EN, 1,  0, { {FL_SC_K, FL_SC_L, FL_SV_IH, FL_SV_ER, FL_SC_NONE, FL_SC_NONE, "CLER"} } },
    { "SOUND",        FL_SING_LANG_EN, 1,  0, { {FL_SC_S, FL_SC_NONE, FL_SV_AA, FL_SV_OO, FL_SC_N_CONS, FL_SC_D, "SUND"} } },
    { "LIGHT",        FL_SING_LANG_EN, 1,  0, { {FL_SC_L, FL_SC_NONE, FL_SV_AA, FL_SV_IY, FL_SC_T, FL_SC_NONE, "LITE"} } },
    { "TIME",         FL_SING_LANG_EN, 1,  0, { {FL_SC_T, FL_SC_NONE, FL_SV_AA, FL_SV_IY, FL_SC_M, FL_SC_NONE, "TIME"} } },
    { "NIGHT",        FL_SING_LANG_EN, 1,  0, { {FL_SC_N_CONS, FL_SC_NONE, FL_SV_AA, FL_SV_IY, FL_SC_T, FL_SC_NONE, "NITE"} } },
    { "HOLA",         FL_SING_LANG_ES, 2,  0, { {FL_SC_NONE, FL_SC_NONE, FL_SV_OH, 0xFF, FL_SC_NONE, FL_SC_NONE, "HO"}, {FL_SC_L, FL_SC_NONE, FL_SV_AA, 0xFF, FL_SC_NONE, FL_SC_NONE, "LA"} } },
    { "CIELO",        FL_SING_LANG_ES, 2,  0, { {FL_SC_S, FL_SC_NONE, FL_SV_IY, FL_SV_EH, FL_SC_NONE, FL_SC_NONE, "CIE"}, {FL_SC_L, FL_SC_NONE, FL_SV_OH, 0xFF, FL_SC_NONE, FL_SC_NONE, "LO"} } },
    { "SUENO",        FL_SING_LANG_ES, 2,  0, { {FL_SC_S, FL_SC_NONE, FL_SV_OO, FL_SV_EH, FL_SC_NONE, FL_SC_NONE, "SUE"}, {FL_SC_N_CONS, FL_SC_NONE, FL_SV_OH, 0xFF, FL_SC_NONE, FL_SC_NONE, "NO"} } },
    { "TIERRA",       FL_SING_LANG_ES, 2,  0, { {FL_SC_T, FL_SC_NONE, FL_SV_IY, FL_SV_EH, FL_SC_NONE, FL_SC_NONE, "TIE"}, {FL_SC_R_ES, FL_SC_NONE, FL_SV_AA, 0xFF, FL_SC_NONE, FL_SC_NONE, "RRA"} } },
    { "VIENTO",       FL_SING_LANG_ES, 2,  0, { {FL_SC_B, FL_SC_NONE, FL_SV_IY, FL_SV_EH, FL_SC_N_CONS, FL_SC_NONE, "VIEN"}, {FL_SC_T, FL_SC_NONE, FL_SV_OH, 0xFF, FL_SC_NONE, FL_SC_NONE, "TO"} } },
    { "ONE",          FL_SING_LANG_EN, 1,  0, { {FL_SC_W, FL_SC_NONE, FL_SV_AH, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "ONE"} } },
    { "TWO",          FL_SING_LANG_EN, 1,  0, { {FL_SC_T, FL_SC_NONE, FL_SV_UW, 0xFF, FL_SC_NONE, FL_SC_NONE, "TWO"} } },
    { "THREE",        FL_SING_LANG_EN, 1,  0, { {FL_SC_TH, FL_SC_R, FL_SV_IY, 0xFF, FL_SC_NONE, FL_SC_NONE, "THRE"} } },
    { "FOUR",         FL_SING_LANG_EN, 1,  0, { {FL_SC_F, FL_SC_NONE, FL_SV_AO, 0xFF, FL_SC_R, FL_SC_NONE, "FOUR"} } },
    { "FIVE",         FL_SING_LANG_EN, 1,  0, { {FL_SC_F, FL_SC_NONE, FL_SV_AA, FL_SV_IY, FL_SC_V, FL_SC_NONE, "FIVE"} } },
    { "ALIVE",        FL_SING_LANG_EN, 2,  1, { {FL_SC_NONE, FL_SC_NONE, FL_SV_AH, 0xFF, FL_SC_NONE, FL_SC_NONE, "A"}, {FL_SC_L, FL_SC_NONE, FL_SV_AA, FL_SV_IY, FL_SC_V, FL_SC_NONE, "LIVE"} } },
    { "SING",         FL_SING_LANG_EN, 1,  0, { {FL_SC_S, FL_SC_NONE, FL_SV_IH, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "SING"} } },
    { "NOW",          FL_SING_LANG_EN, 1,  0, { {FL_SC_N_CONS, FL_SC_NONE, FL_SV_AA, FL_SV_OO, FL_SC_NONE, FL_SC_NONE, "NOW"} } },
    { "OPEN",         FL_SING_LANG_EN, 2,  0, { {FL_SC_NONE, FL_SC_NONE, FL_SV_OH, FL_SV_OO, FL_SC_NONE, FL_SC_NONE, "O"}, {FL_SC_P, FL_SC_NONE, FL_SV_AH, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "PEN"} } },
    { "SKY",          FL_SING_LANG_EN, 1,  0, { {FL_SC_S, FL_SC_K, FL_SV_AA, FL_SV_IY, FL_SC_NONE, FL_SC_NONE, "SKY"} } },
    { "GOLDEN",       FL_SING_LANG_EN, 2,  0, { {FL_SC_G, FL_SC_NONE, FL_SV_OH, FL_SV_OO, FL_SC_L, FL_SC_NONE, "GOL"}, {FL_SC_D, FL_SC_NONE, FL_SV_AH, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "DEN"} } },
    { "MUNDO",        FL_SING_LANG_ES, 2,  0, { {FL_SC_M, FL_SC_NONE, FL_SV_OO, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "MUN"}, {FL_SC_D, FL_SC_NONE, FL_SV_OH, 0xFF, FL_SC_NONE, FL_SC_NONE, "DO"} } },
    { "MUSICA",       FL_SING_LANG_ES, 3,  0, { {FL_SC_M, FL_SC_NONE, FL_SV_OO, 0xFF, FL_SC_NONE, FL_SC_NONE, "MU"}, {FL_SC_S, FL_SC_NONE, FL_SV_IY, 0xFF, FL_SC_NONE, FL_SC_NONE, "SI"}, {FL_SC_K, FL_SC_NONE, FL_SV_AA, 0xFF, FL_SC_NONE, FL_SC_NONE, "CA"} } },
    { "VIVA",         FL_SING_LANG_ES, 2,  0, { {FL_SC_B, FL_SC_NONE, FL_SV_IY, 0xFF, FL_SC_NONE, FL_SC_NONE, "VI"}, {FL_SC_B, FL_SC_NONE, FL_SV_AA, 0xFF, FL_SC_NONE, FL_SC_NONE, "VA"} } },
    { "CANTA",        FL_SING_LANG_ES, 2,  0, { {FL_SC_K, FL_SC_NONE, FL_SV_AA, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "CAN"}, {FL_SC_T, FL_SC_NONE, FL_SV_AA, 0xFF, FL_SC_NONE, FL_SC_NONE, "TA"} } },
    { "CONMIGO",      FL_SING_LANG_ES, 3,  1, { {FL_SC_K, FL_SC_NONE, FL_SV_OH, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "CON"}, {FL_SC_M, FL_SC_NONE, FL_SV_IY, 0xFF, FL_SC_NONE, FL_SC_NONE, "MI"}, {FL_SC_G, FL_SC_NONE, FL_SV_OH, 0xFF, FL_SC_NONE, FL_SC_NONE, "GO"} } },
    { "LIBRE",        FL_SING_LANG_ES, 2,  0, { {FL_SC_L, FL_SC_NONE, FL_SV_IY, 0xFF, FL_SC_NONE, FL_SC_NONE, "LI"}, {FL_SC_B, FL_SC_R_ES, FL_SV_EH, 0xFF, FL_SC_NONE, FL_SC_NONE, "BRE"} } },
    { "FRANKENLUCCA", FL_SING_LANG_ES, 4,  2, { {FL_SC_F, FL_SC_R_ES, FL_SV_AA, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "FRAN"}, {FL_SC_K, FL_SC_NONE, FL_SV_EH, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "KEN"}, {FL_SC_L, FL_SC_NONE, FL_SV_OO, 0xFF, FL_SC_NONE, FL_SC_NONE, "LU"}, {FL_SC_K, FL_SC_NONE, FL_SV_AA, 0xFF, FL_SC_NONE, FL_SC_NONE, "KA"} } },
    { "CANTANDO",     FL_SING_LANG_ES, 3,  1, { {FL_SC_K, FL_SC_NONE, FL_SV_AA, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "CAN"}, {FL_SC_T, FL_SC_NONE, FL_SV_AA, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "TAN"}, {FL_SC_D, FL_SC_NONE, FL_SV_OH, 0xFF, FL_SC_NONE, FL_SC_NONE, "DO"} } },
    { "CORO",         FL_SING_LANG_ES, 2,  0, { {FL_SC_K, FL_SC_NONE, FL_SV_OH, 0xFF, FL_SC_NONE, FL_SC_NONE, "CO"}, {FL_SC_R_ES, FL_SC_NONE, FL_SV_OH, 0xFF, FL_SC_NONE, FL_SC_NONE, "RO"} } },
    { "CELESTIAL",    FL_SING_LANG_ES, 3,  2, { {FL_SC_S, FL_SC_NONE, FL_SV_EH, 0xFF, FL_SC_NONE, FL_SC_NONE, "CE"}, {FL_SC_L, FL_SC_NONE, FL_SV_EH, 0xFF, FL_SC_S, FL_SC_NONE, "LES"}, {FL_SC_T, FL_SC_NONE, FL_SV_IY, FL_SV_AA, FL_SC_L, FL_SC_NONE, "TIAL"} } },
    { "DE",           FL_SING_LANG_ES, 1, -1, { {FL_SC_D, FL_SC_NONE, FL_SV_EH, 0xFF, FL_SC_NONE, FL_SC_NONE, "DE"} } },
    { "DEL",          FL_SING_LANG_ES, 1, -1, { {FL_SC_D, FL_SC_NONE, FL_SV_EH, 0xFF, FL_SC_L, FL_SC_NONE, "DEL"} } },
    { "LA",           FL_SING_LANG_ES, 1, -1, { {FL_SC_L, FL_SC_NONE, FL_SV_AA, 0xFF, FL_SC_NONE, FL_SC_NONE, "LA"} } },
    { "EL",           FL_SING_LANG_ES, 1, -1, { {FL_SC_NONE, FL_SC_NONE, FL_SV_EH, 0xFF, FL_SC_L, FL_SC_NONE, "EL"} } },
    { "EN",           FL_SING_LANG_ES, 1, -1, { {FL_SC_NONE, FL_SC_NONE, FL_SV_EH, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "EN"} } },
    { "LUZ",          FL_SING_LANG_ES, 1,  0, { {FL_SC_L, FL_SC_NONE, FL_SV_OO, 0xFF, FL_SC_S, FL_SC_NONE, "LUZ"} } },
    { "VOZ",          FL_SING_LANG_ES, 1,  0, { {FL_SC_B, FL_SC_NONE, FL_SV_OH, 0xFF, FL_SC_S, FL_SC_NONE, "VOZ"} } },
    { "NOCHE",        FL_SING_LANG_ES, 2,  0, { {FL_SC_N_CONS, FL_SC_NONE, FL_SV_OH, 0xFF, FL_SC_NONE, FL_SC_NONE, "NO"}, {FL_SC_CH, FL_SC_NONE, FL_SV_EH, 0xFF, FL_SC_NONE, FL_SC_NONE, "CHE"} } },
    { "PALABRAS",     FL_SING_LANG_ES, 3,  1, { {FL_SC_P, FL_SC_NONE, FL_SV_AA, 0xFF, FL_SC_NONE, FL_SC_NONE, "PA"}, {FL_SC_L, FL_SC_NONE, FL_SV_AA, 0xFF, FL_SC_NONE, FL_SC_NONE, "LA"}, {FL_SC_B, FL_SC_R_ES, FL_SV_AA, 0xFF, FL_SC_S, FL_SC_NONE, "BRAS"} } },
    { "QUE",          FL_SING_LANG_ES, 1, -1, { {FL_SC_K, FL_SC_NONE, FL_SV_EH, 0xFF, FL_SC_NONE, FL_SC_NONE, "QUE"} } },
    { "LIBRES",       FL_SING_LANG_ES, 2,  0, { {FL_SC_L, FL_SC_NONE, FL_SV_IY, 0xFF, FL_SC_NONE, FL_SC_NONE, "LI"}, {FL_SC_B, FL_SC_R_ES, FL_SV_EH, 0xFF, FL_SC_S, FL_SC_NONE, "BRES"} } },
    { "SUENA",        FL_SING_LANG_ES, 2,  0, { {FL_SC_S, FL_SC_NONE, FL_SV_OO, FL_SV_EH, FL_SC_NONE, FL_SC_NONE, "SUE"}, {FL_SC_N_CONS, FL_SC_NONE, FL_SV_AA, 0xFF, FL_SC_NONE, FL_SC_NONE, "NA"} } },
    { "Y",            FL_SING_LANG_ES, 1, -1, { {FL_SC_NONE, FL_SC_NONE, FL_SV_IY, 0xFF, FL_SC_NONE, FL_SC_NONE, "Y"} } },
    { "ARE",          FL_SING_LANG_EN, 1, -1, { {FL_SC_NONE, FL_SC_NONE, FL_SV_AA, 0xFF, FL_SC_R, FL_SC_NONE, "ARE"} } },
    { "AND",          FL_SING_LANG_EN, 1, -1, { {FL_SC_NONE, FL_SC_NONE, FL_SV_AE, 0xFF, FL_SC_N_CONS, FL_SC_D, "AND"} } },
    { "IN",           FL_SING_LANG_EN, 1, -1, { {FL_SC_NONE, FL_SC_NONE, FL_SV_IH, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "IN"} } },
    { "ON",           FL_SING_LANG_EN, 1, -1, { {FL_SC_NONE, FL_SC_NONE, FL_SV_AO, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "ON"} } },
    { "I",            FL_SING_LANG_EN, 1,  0, { {FL_SC_NONE, FL_SC_NONE, FL_SV_AA, FL_SV_IY, FL_SC_NONE, FL_SC_NONE, "I"} } },
    { "AM",           FL_SING_LANG_EN, 1,  0, { {FL_SC_NONE, FL_SC_NONE, FL_SV_AE, 0xFF, FL_SC_M, FL_SC_NONE, "AM"} } },
    { "ROBOT",        FL_SING_LANG_EN, 2,  0, { {FL_SC_R, FL_SC_NONE, FL_SV_OH, FL_SV_OO, FL_SC_NONE, FL_SC_NONE, "RO"}, {FL_SC_B, FL_SC_NONE, FL_SV_AA, 0xFF, FL_SC_T, FL_SC_NONE, "BOT"} } },
    { "ONLINE",       FL_SING_LANG_EN, 2,  1, { {FL_SC_NONE, FL_SC_NONE, FL_SV_AO, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "ON"}, {FL_SC_L, FL_SC_NONE, FL_SV_AA, FL_SV_IY, FL_SC_N_CONS, FL_SC_NONE, "LINE"} } },
    { "SIGNAL",       FL_SING_LANG_EN, 2,  0, { {FL_SC_S, FL_SC_NONE, FL_SV_IH, 0xFF, FL_SC_G, FL_SC_NONE, "SIG"}, {FL_SC_N_CONS, FL_SC_NONE, FL_SV_AH, 0xFF, FL_SC_L, FL_SC_NONE, "NAL"} } },
    { "ACTIVATED",    FL_SING_LANG_EN, 4,  0, { {FL_SC_NONE, FL_SC_NONE, FL_SV_AE, 0xFF, FL_SC_K, FL_SC_NONE, "AK"}, {FL_SC_T, FL_SC_NONE, FL_SV_IH, 0xFF, FL_SC_NONE, FL_SC_NONE, "TI"}, {FL_SC_V, FL_SC_NONE, FL_SV_EH, FL_SV_IY, FL_SC_NONE, FL_SC_NONE, "VAY"}, {FL_SC_T, FL_SC_NONE, FL_SV_IH, 0xFF, FL_SC_D, FL_SC_NONE, "TED"} } },
    { "ANGEL",        FL_SING_LANG_EN, 2,  0, { {FL_SC_NONE, FL_SC_NONE, FL_SV_EH, FL_SV_IY, FL_SC_N_CONS, FL_SC_NONE, "AYN"}, {FL_SC_JH, FL_SC_NONE, FL_SV_AH, 0xFF, FL_SC_L, FL_SC_NONE, "JEL"} } },
    { "ANGELS",       FL_SING_LANG_EN, 2,  0, { {FL_SC_NONE, FL_SC_NONE, FL_SV_EH, FL_SV_IY, FL_SC_N_CONS, FL_SC_NONE, "AYN"}, {FL_SC_JH, FL_SC_NONE, FL_SV_AH, 0xFF, FL_SC_L, FL_SC_Z, "JELZ"} } },
    { "RISE",         FL_SING_LANG_EN, 1,  0, { {FL_SC_R, FL_SC_NONE, FL_SV_AA, FL_SV_IY, FL_SC_Z, FL_SC_NONE, "RISE"} } },
    { "SILVER",       FL_SING_LANG_EN, 2,  0, { {FL_SC_S, FL_SC_NONE, FL_SV_IH, 0xFF, FL_SC_L, FL_SC_NONE, "SIL"}, {FL_SC_V, FL_SC_NONE, FL_SV_ER, 0xFF, FL_SC_NONE, FL_SC_NONE, "VER"} } },
    { "ECHO",         FL_SING_LANG_EN, 2,  0, { {FL_SC_NONE, FL_SC_NONE, FL_SV_EH, 0xFF, FL_SC_NONE, FL_SC_NONE, "EH"}, {FL_SC_K, FL_SC_NONE, FL_SV_OH, FL_SV_OO, FL_SC_NONE, FL_SC_NONE, "KO"} } },
    { "VOID",         FL_SING_LANG_EN, 1,  0, { {FL_SC_V, FL_SC_NONE, FL_SV_AO, FL_SV_IY, FL_SC_D, FL_SC_NONE, "VOID"} } },
    { "GORILLA",      FL_SING_LANG_EN, 3,  1, { {FL_SC_G, FL_SC_NONE, FL_SV_AH, 0xFF, FL_SC_NONE, FL_SC_NONE, "GA"}, {FL_SC_R, FL_SC_NONE, FL_SV_IH, 0xFF, FL_SC_NONE, FL_SC_NONE, "RI"}, {FL_SC_L, FL_SC_NONE, FL_SV_AH, 0xFF, FL_SC_NONE, FL_SC_NONE, "LA"} } },
    { "ROARS",        FL_SING_LANG_EN, 1,  0, { {FL_SC_R, FL_SC_NONE, FL_SV_AO, 0xFF, FL_SC_R, FL_SC_Z, "RORZ"} } },
    { "JUNGLE",       FL_SING_LANG_EN, 2,  0, { {FL_SC_JH, FL_SC_NONE, FL_SV_AH, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "JUN"}, {FL_SC_G, FL_SC_NONE, FL_SV_AH, 0xFF, FL_SC_L, FL_SC_NONE, "GAL"} } },
    { "ALIEN",        FL_SING_LANG_EN, 3,  0, { {FL_SC_NONE, FL_SC_NONE, FL_SV_EH, FL_SV_IY, FL_SC_NONE, FL_SC_NONE, "AY"}, {FL_SC_L, FL_SC_NONE, FL_SV_IY, 0xFF, FL_SC_NONE, FL_SC_NONE, "LI"}, {FL_SC_NONE, FL_SC_NONE, FL_SV_AH, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "AN"} } },
    { "MESSAGE",      FL_SING_LANG_EN, 2,  0, { {FL_SC_M, FL_SC_NONE, FL_SV_EH, 0xFF, FL_SC_S, FL_SC_NONE, "MES"}, {FL_SC_S, FL_SC_NONE, FL_SV_IH, 0xFF, FL_SC_JH, FL_SC_NONE, "SIJ"} } },
    { "IN",           FL_SING_LANG_ES, 1, -1, { {FL_SC_NONE, FL_SC_NONE, FL_SV_IY, 0xFF, FL_SC_N_CONS, FL_SC_NONE, "IN"} } },
};

static inline int fl_sing_try_exception(const char *s, uint32_t len, uint32_t *p_io, uint32_t lang,
                                        fl_sing_unit_t *units, uint8_t *coda2, uint8_t *stress_ovr,
                                        uint32_t *u_io)
{
    uint32_t p = *p_io, wend = p, e, k;
    uint32_t n_exc = (uint32_t)(sizeof(FL_SING_EXC) / sizeof(FL_SING_EXC[0]));
    while (wend < len && s[wend] != ' ' && s[wend] != '-') {
        wend++;
    }
    uint32_t wlen = wend - p;
    if (wlen == 0u || wlen > 14u) {
        return 0;
    }
    for (e = 0u; e < n_exc; e++) {
        if (FL_SING_EXC[e].lang != lang) {
            continue;
        }
        const char *w = FL_SING_EXC[e].word;
        if (fl_sing_strlen(w) != wlen) {
            continue;
        }
        if (memcmp(s + p, w, wlen) != 0) {
            continue;
        }
        if (*u_io + FL_SING_EXC[e].n_units > FL_SING_MAX_UNITS) {
            return 0;
        }
        for (k = 0u; k < FL_SING_EXC[e].n_units; k++) {
            uint32_t ui = (*u_io)++;
            fl_sing_unit_t *ut = &units[ui];
            ut->onset      = FL_SING_EXC[e].u[k].o1;
            ut->onset2     = FL_SING_EXC[e].u[k].o2;
            ut->v1         = FL_SING_EXC[e].u[k].v1;
            ut->v2         = FL_SING_EXC[e].u[k].v2;
            ut->coda_flags = (uint8_t)((FL_SING_EXC[e].u[k].coda & 31u) | (k == 0u ? 32u : 0u));
            if (coda2) {
                coda2[ui] = FL_SING_EXC[e].u[k].coda2;
            }
            if (stress_ovr) {
                stress_ovr[ui] = (FL_SING_EXC[e].stress_syl >= 0)
                               ? ((int32_t)k == (int32_t)FL_SING_EXC[e].stress_syl ? 1u : 2u) : 0u;
            }
            fl_sing_strcpy(ut->lbl, FL_SING_EXC[e].u[k].lbl, 5u);
        }
        *p_io = wend;
        return 1;
    }
    return 0;
}

static inline uint8_t fl_sing_cons_to_sph(uint8_t sc)
{
    switch (sc) {
    case FL_SC_P:      return FL_SPH_P;
    case FL_SC_T:      return FL_SPH_T;
    case FL_SC_K:      return FL_SPH_K;
    case FL_SC_B:      return FL_SPH_B;
    case FL_SC_D:      return FL_SPH_D;
    case FL_SC_G:      return FL_SPH_G;
    case FL_SC_F:      return FL_SPH_F;
    case FL_SC_V:      return FL_SPH_V;
    case FL_SC_TH:     return FL_SPH_TH;
    case FL_SC_DH:     return FL_SPH_DH;
    case FL_SC_S:      return FL_SPH_S;
    case FL_SC_Z:      return FL_SPH_Z;
    case FL_SC_SH:     return FL_SPH_SH;
    case FL_SC_CH:     return FL_SPH_CH;
    case FL_SC_JH:     return FL_SPH_JH;
    case FL_SC_H:      return FL_SPH_H;
    case FL_SC_M:      return FL_SPH_M;
    case FL_SC_N_CONS: return FL_SPH_N;
    case FL_SC_L:      return FL_SPH_L;
    case FL_SC_R:      return FL_SPH_R;
    case FL_SC_R_ES:   return FL_SPH_R_ES;
    case FL_SC_W:      return FL_SPH_W;
    case FL_SC_Y:      return FL_SPH_Y;
    default:           return FL_SPH_SIL;
    }
}

static inline uint8_t fl_sing_vowel_to_sph(uint8_t sv)
{
    return (uint8_t)(FL_SPH_AA + (sv % FL_SV_N));
}

static inline void fl_sing_emit_ph(fl_sing_stream_t *st, uint8_t ph, uint8_t dur_ms,
                                   uint8_t unit_idx, uint8_t flags)
{
    if (!st || st->n_phon >= FL_SING_MAX_PHON) {
        return;
    }
    fl_sing_phon_t *p = &st->ph[st->n_phon++];
    p->ph = ph;
    p->dur_ms = dur_ms;
    p->unit_idx = unit_idx;
    p->flags = flags;
}

static inline void fl_sing_emit_cons(fl_sing_stream_t *st, uint8_t sc, uint32_t lang,
                                     uint8_t unit_idx, uint8_t flags, int is_coda)
{
    uint8_t ph = fl_sing_cons_to_sph(sc);
    if (ph == FL_SPH_SIL) {
        return;
    }
    if (ph == FL_SPH_R && lang == FL_SING_LANG_ES) {
        ph = FL_SPH_R_ES;
    }
    if (ph == FL_SPH_P || ph == FL_SPH_T || ph == FL_SPH_K) {
        fl_sing_emit_ph(st, FL_SPH_STOP_VL, is_coda ? 40u : 54u, unit_idx, flags);
        fl_sing_emit_ph(st, ph, is_coda ? 14u : 22u, unit_idx, (uint8_t)(flags & (~FL_SPH_FLG_WORD_START)));
    } else if (ph == FL_SPH_B || ph == FL_SPH_D || ph == FL_SPH_G) {
        fl_sing_emit_ph(st, FL_SPH_STOP_V, is_coda ? 28u : 34u, unit_idx, flags);
        fl_sing_emit_ph(st, ph, is_coda ? 14u : 20u, unit_idx, (uint8_t)(flags & (~FL_SPH_FLG_WORD_START)));
    } else if (ph == FL_SPH_CH) {
        fl_sing_emit_ph(st, FL_SPH_STOP_VL, 26u, unit_idx, flags);
        fl_sing_emit_ph(st, FL_SPH_CH, 34u, unit_idx, (uint8_t)(flags & (~FL_SPH_FLG_WORD_START)));
    } else if (ph == FL_SPH_JH) {
        fl_sing_emit_ph(st, FL_SPH_STOP_V, 22u, unit_idx, flags);
        fl_sing_emit_ph(st, FL_SPH_JH, 32u, unit_idx, (uint8_t)(flags & (~FL_SPH_FLG_WORD_START)));
    } else if (ph == FL_SPH_S || ph == FL_SPH_Z) {
        fl_sing_emit_ph(st, ph, is_coda ? 36u : 42u, unit_idx, flags);
    } else if (ph == FL_SPH_SH) {
        fl_sing_emit_ph(st, ph, is_coda ? 34u : 38u, unit_idx, flags);
    } else if (ph == FL_SPH_F || ph == FL_SPH_V || ph == FL_SPH_TH || ph == FL_SPH_DH) {
        fl_sing_emit_ph(st, ph, is_coda ? 32u : 36u, unit_idx, flags);
    } else if (ph == FL_SPH_H) {
        fl_sing_emit_ph(st, ph, 34u, unit_idx, flags);
    } else if (ph == FL_SPH_M || ph == FL_SPH_N) {
        fl_sing_emit_ph(st, ph, is_coda ? 50u : 46u, unit_idx, flags);
    } else if (ph == FL_SPH_R_ES) {
        fl_sing_emit_ph(st, FL_SPH_R_ES, 26u, unit_idx, flags);
    } else if (ph == FL_SPH_L || ph == FL_SPH_R) {
        fl_sing_emit_ph(st, ph, 46u, unit_idx, flags);
    } else {
        fl_sing_emit_ph(st, ph, 42u, unit_idx, flags);
    }
}

static inline int fl_sing_is_func_word(const fl_sing_unit_t *u, uint32_t lang)
{
    if (lang == FL_SING_LANG_ES) {
        if ((u->lbl[0] == 'D' && u->lbl[1] == 'E' && u->lbl[2] == 0) ||
            (u->lbl[0] == 'D' && u->lbl[1] == 'E' && u->lbl[2] == 'L') ||
            (u->lbl[0] == 'L' && u->lbl[1] == 'A' && u->lbl[2] == 0) ||
            (u->lbl[0] == 'E' && u->lbl[1] == 'L' && u->lbl[2] == 0) ||
            (u->lbl[0] == 'E' && u->lbl[1] == 'N' && u->lbl[2] == 0) ||
            (u->lbl[0] == 'Y' && u->lbl[1] == 0)) {
            return 1;
        }
    } else {
        if ((u->lbl[0] == 'T' && u->lbl[1] == 'H' && u->lbl[2] == 'E') ||
            (u->lbl[0] == 'A' && u->lbl[1] == 'N' && u->lbl[2] == 'D') ||
            (u->lbl[0] == 'I' && u->lbl[1] == 'N' && u->lbl[2] == 0) ||
            (u->lbl[0] == 'O' && u->lbl[1] == 'N' && u->lbl[2] == 0)) {
            return 1;
        }
    }
    return 0;
}

static inline void fl_sing_compile_stream(const fl_sing_cfg_t *cfg,
                                          const uint8_t *coda2_tab,
                                          const uint8_t *stress_ovr_tab,
                                          fl_sing_stream_t *st)
{
    if (!cfg || !st) {
        return;
    }
    st->n_phon = 0u;
    st->src_backend = 0u;
    st->rsv = 0u;
    uint32_t ucnt = cfg->unit_cnt;
    if (ucnt == 0u) {
        return;
    }

    uint32_t u = 0u;
    while (u < ucnt && st->n_phon < FL_SING_MAX_PHON) {
        uint32_t w0 = u;
        uint32_t w1 = u + 1u;
        while (w1 < ucnt && !(cfg->units[w1].coda_flags & 32u)) {
            w1++;
        }
        uint32_t w_syll = w1 - w0;
        uint32_t last_u = w1 - 1u;
        uint8_t last_coda = (uint8_t)(cfg->units[last_u].coda_flags & 31u);

        uint32_t stress_idx = w0;
        int func_word = 0;
        if (w_syll == 1u) {
            func_word = fl_sing_is_func_word(&cfg->units[w0], cfg->lang);
            stress_idx = w0;
        } else if (cfg->lang == FL_SING_LANG_ES) {
            int ends_vns = (last_coda == FL_SC_NONE || last_coda == FL_SC_N_CONS || last_coda == FL_SC_S);
            stress_idx = ends_vns ? (w1 - 2u) : (w1 - 1u);
        } else {
            if (w_syll == 2u && cfg->units[w0].onset == FL_SC_NONE && cfg->units[w0].v1 == FL_SV_AH) {
                stress_idx = w0 + 1u;
            } else {
                stress_idx = w0;
            }
        }

        if (w0 > 0u) {
            fl_sing_emit_ph(st, FL_SPH_SIL, 112u, (uint8_t)w0, 0u);
        }

        for (u = w0; u < w1; u++) {
            const fl_sing_unit_t *ut = &cfg->units[u];
            uint8_t base_f = 0u;
            uint8_t sovr = stress_ovr_tab ? stress_ovr_tab[u] : 0u;
            if (!func_word && (sovr == 1u || (sovr == 0u && u == stress_idx))) {
                base_f |= FL_SPH_FLG_STRESSED;
            }
            int is_wstart = (u == w0);
            int is_wend   = (u == last_u);
            int is_pend   = (u + 1u == ucnt);
            uint8_t coda  = (uint8_t)(ut->coda_flags & 31u);
            uint8_t coda2 = coda2_tab ? coda2_tab[u] : 0u;
            int emitted_ws = 0;

            if (ut->onset != FL_SC_NONE) {
                uint8_t cf = (uint8_t)(base_f | (is_wstart ? FL_SPH_FLG_WORD_START : 0u));
                fl_sing_emit_cons(st, ut->onset, cfg->lang, (uint8_t)u, cf, 0);
                emitted_ws = is_wstart;
            }
            if (ut->onset2 != FL_SC_NONE) {
                uint8_t cf = (uint8_t)(base_f | ((is_wstart && !emitted_ws) ? FL_SPH_FLG_WORD_START : 0u));
                fl_sing_emit_cons(st, ut->onset2, cfg->lang, (uint8_t)u, cf, 0);
                emitted_ws = 1;
            }

            uint8_t vf = (uint8_t)(base_f | ((is_wstart && !emitted_ws) ? FL_SPH_FLG_WORD_START : 0u));
            int stressed = (base_f & FL_SPH_FLG_STRESSED) != 0u;
            if (ut->v2 < FL_SV_N && ut->v2 != ut->v1) {
                uint8_t d1 = (uint8_t)(stressed ? 115u : 90u);
                uint8_t d2 = (uint8_t)(stressed ? 84u  : 70u);
                if (is_pend && coda == FL_SC_NONE) {
                    d2 = (uint8_t)(d2 + 40u);
                }
                fl_sing_emit_ph(st, fl_sing_vowel_to_sph(ut->v1), d1, (uint8_t)u, vf);
                uint8_t vf2 = (uint8_t)(base_f | FL_SPH_FLG_DIPHTH_2ND |
                                        ((is_wend && coda == FL_SC_NONE) ? FL_SPH_FLG_WORD_END : 0u));
                fl_sing_emit_ph(st, fl_sing_vowel_to_sph(ut->v2), d2, (uint8_t)u, vf2);
            } else {
                uint8_t dv = (uint8_t)(func_word ? 108u : (stressed ? 158u : 118u));
                if (is_pend && coda == FL_SC_NONE) {
                    dv = (uint8_t)(dv + 45u);
                }
                if (is_wend && coda == FL_SC_NONE) {
                    vf |= FL_SPH_FLG_WORD_END;
                }
                fl_sing_emit_ph(st, fl_sing_vowel_to_sph(ut->v1), dv, (uint8_t)u, vf);
            }

            if (coda != FL_SC_NONE) {
                uint8_t cf = (uint8_t)(base_f | ((is_wend && coda2 == FL_SC_NONE) ? FL_SPH_FLG_WORD_END : 0u));
                fl_sing_emit_cons(st, coda, cfg->lang, (uint8_t)u, cf, 1);
            }
            if (coda2 != FL_SC_NONE) {
                uint8_t cf2 = (uint8_t)(base_f | (is_wend ? FL_SPH_FLG_WORD_END : 0u));
                fl_sing_emit_cons(st, coda2, cfg->lang, (uint8_t)u, cf2, 1);
            }
        }
    }

    fl_sing_emit_ph(st, FL_SPH_SIL, 140u, (uint8_t)(ucnt - 1u), 0u);
}

static inline void fl_sing_reparse(fl_sing_cfg_t *cfg, fl_sing_stream_t *st,
                                   uint8_t *coda2_tab, uint8_t *stress_ovr_tab,
                                   fl_sing_rt_t *rt)
{
    if (!cfg || !st) {
        return;
    }
    const char *s = cfg->text;
    uint32_t len = fl_sing_strlen(s);
    uint32_t p = 0u, u = 0u;
    uint32_t lang = cfg->lang % FL_SING_LANG_N;
    int new_word = 1;

    if (coda2_tab) {
        memset(coda2_tab, 0, FL_SING_MAX_UNITS);
    }
    if (stress_ovr_tab) {
        memset(stress_ovr_tab, 0, FL_SING_MAX_UNITS);
    }
    cfg->txt_len = (uint8_t)(len > FL_SING_TXT_MAX ? FL_SING_TXT_MAX : len);
    while (p < len && u < FL_SING_MAX_UNITS) {
        if (s[p] == ' ') {
            new_word = 1;
            p++;
            continue;
        }
        if (s[p] == '-') {
            p++;
            continue;
        }
        if (new_word && fl_sing_try_exception(s, len, &p, lang, cfg->units, coda2_tab, stress_ovr_tab, &u)) {
            new_word = 0;
            continue;
        }

        uint32_t start = p;
        uint8_t onset = FL_SC_NONE, onset2 = FL_SC_NONE, v1 = FL_SV_AA, v2 = 0xFFu, coda = FL_SC_NONE;

        while (p < len && s[p] != ' ' && s[p] != '-' && !fl_sing_is_vowel_ch(s[p])) {
            uint32_t step = 1u;
            uint8_t c = fl_sing_parse_cons(s, len, p, lang, &step);
            if (c != FL_SC_NONE) {
                if (onset == FL_SC_NONE) {
                    onset = c;
                } else if (onset == FL_SC_S && c >= FL_SC_P && c <= FL_SC_K) {
                    onset2 = c;
                } else if (onset < FL_SC_M && (c == FL_SC_L || c == FL_SC_R || c == FL_SC_W || c == FL_SC_Y)) {
                    onset2 = c;
                } else if (onset >= FL_SC_M && c < FL_SC_M) {
                    onset = c;
                    onset2 = FL_SC_NONE;
                } else {
                    onset2 = c;
                }
            }
            p += step;
        }

        if (lang == FL_SING_LANG_EN && p < len && s[p] == 'E' &&
            (p + 1u == len || s[p + 1u] == ' ' || s[p + 1u] == '-') && u > 0u &&
            !new_word && onset != FL_SC_NONE) {
            fl_sing_unit_t *prev = &cfg->units[u - 1u];
            if ((prev->coda_flags & 31u) == FL_SC_NONE) {
                prev->coda_flags = (uint8_t)((prev->coda_flags & (~31u)) | (onset & 31u));
            }
            p++;
            continue;
        }

        if (p < len && fl_sing_is_vowel_ch(s[p])) {
            p += fl_sing_parse_vowel(s, len, p, lang, &v1, &v2);
        } else {
            v1 = FL_SV_AH;
        }

        if (p < len && s[p] != ' ' && s[p] != '-' && !fl_sing_is_vowel_ch(s[p])) {
            uint32_t cstep = 1u;
            uint8_t cand = fl_sing_parse_cons(s, len, p, lang, &cstep);
            uint32_t after = p + cstep;
            int at_end = (after >= len || s[after] == ' ' || s[after] == '-');
            int cluster = (after < len && !fl_sing_is_vowel_ch(s[after]) && s[after] != ' ' && s[after] != '-');
            if (at_end || cluster) {
                coda = cand;
                p = after;
            }
        }

        fl_sing_unit_t *ut = &cfg->units[u++];
        ut->onset = onset;
        ut->onset2 = onset2;
        ut->v1 = v1;
        ut->v2 = v2;
        ut->coda_flags = (uint8_t)((coda & 31u) | (new_word ? 32u : 0u));
        uint32_t ln = p - start;
        if (ln > 4u) {
            ln = 4u;
        }
        for (uint32_t k = 0u; k < ln; k++) {
            ut->lbl[k] = s[start + k];
        }
        ut->lbl[ln] = 0;
        new_word = 0;
    }

    if (u == 0u) {
        cfg->units[0].onset = FL_SC_L;
        cfg->units[0].onset2 = FL_SC_NONE;
        cfg->units[0].v1 = FL_SV_AA;
        cfg->units[0].v2 = 0xFFu;
        cfg->units[0].coda_flags = 32u;
        fl_sing_strcpy(cfg->units[0].lbl, "LA", 5u);
        u = 1u;
    }
    cfg->unit_cnt = (uint8_t)u;
    if (rt && rt->cursor >= u) {
        rt->cursor = 0u;
    }
    fl_sing_compile_stream(cfg, coda2_tab, stress_ovr_tab, st);
}

static inline void fl_sing_set_text(fl_sing_cfg_t *cfg, fl_sing_stream_t *st,
                                    uint8_t *coda2_tab, uint8_t *stress_ovr_tab,
                                    fl_sing_rt_t *rt, const char *txt, int32_t lang_or_neg)
{
    if (!cfg || !st) {
        return;
    }
    fl_sing_normalize_str(txt, cfg->text, (uint32_t)sizeof(cfg->text));
    if (!cfg->text[0]) {
        fl_sing_strcpy(cfg->text, "LA LE LI LO LU", (uint32_t)sizeof(cfg->text));
    }
    if (lang_or_neg >= 0) {
        cfg->lang = (uint8_t)((uint32_t)lang_or_neg % FL_SING_LANG_N);
    }
    fl_sing_reparse(cfg, st, coda2_tab, stress_ovr_tab, rt);
    if (rt) {
        rt->cursor = 0u;
    }
}

static inline uint16_t fl_sing_rd16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static inline uint32_t fl_sing_rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline int fl_sing_decode_wav_mem(const uint8_t *data, uint32_t len, float fs,
                                         int16_t *out_buf, uint32_t out_cap)
{
    if (!data || len < 44u || !out_buf || out_cap == 0u || fs < 4000.0f) {
        return 0;
    }
    if (memcmp(data, "RIFF", 4u) != 0 || memcmp(data + 8u, "WAVE", 4u) != 0) {
        return 0;
    }
    uint32_t pos = 12u, sr = 22050u, nch = 1u, bits = 16u, fmt_tag = 1u;
    const uint8_t *pcm = NULL;
    uint32_t pcm_bytes = 0u;
    while (pos + 8u <= len) {
        uint32_t csz = fl_sing_rd32(data + pos + 4u);
        if (pos + 8u + csz > len) {
            csz = len - (pos + 8u);
        }
        if (memcmp(data + pos, "fmt ", 4u) == 0 && csz >= 16u) {
            fmt_tag = fl_sing_rd16(data + pos + 8u);
            nch     = fl_sing_rd16(data + pos + 10u);
            sr      = fl_sing_rd32(data + pos + 12u);
            bits    = fl_sing_rd16(data + pos + 22u);
        } else if (memcmp(data + pos, "data", 4u) == 0) {
            pcm = data + pos + 8u;
            pcm_bytes = csz;
        }
        pos += 8u + csz + (csz & 1u);
    }
    if (!pcm || !pcm_bytes || nch == 0u || sr < 4000u || sr > 192000u) {
        return 0;
    }
    if (fmt_tag != 1u && fmt_tag != 3u) {
        return 0;
    }
    uint32_t bps = (bits == 8u) ? 1u : (bits == 16u) ? 2u : (bits == 24u) ? 3u : 4u;
    uint32_t frame_bytes = bps * nch;
    uint32_t nframes = pcm_bytes / frame_bytes;
    if (nframes < 32u) {
        return 0;
    }
    uint32_t out_n = (uint32_t)(((uint64_t)nframes * (uint64_t)fs) / (uint64_t)sr);
    if (out_n > out_cap) {
        out_n = out_cap;
    }
    for (uint32_t i = 0u; i < out_n; i++) {
        float src_f = (float)i * (float)sr / fs;
        uint32_t idx0 = (uint32_t)src_f;
        uint32_t idx1 = idx0 + 1u < nframes ? idx0 + 1u : idx0;
        float frac = src_f - (float)idx0;
        float s0 = 0.0f, s1 = 0.0f;
        for (uint32_t c = 0u; c < nch; c++) {
            const uint8_t *p0 = pcm + idx0 * frame_bytes + c * bps;
            const uint8_t *p1 = pcm + idx1 * frame_bytes + c * bps;
            float v0 = 0.0f, v1 = 0.0f;
            if (fmt_tag == 3u && bps == 4u) {
                memcpy(&v0, p0, 4u);
                memcpy(&v1, p1, 4u);
            } else if (bps == 2u) {
                v0 = (float)(int16_t)fl_sing_rd16(p0) * (1.0f / 32768.0f);
                v1 = (float)(int16_t)fl_sing_rd16(p1) * (1.0f / 32768.0f);
            } else if (bps == 1u) {
                v0 = ((float)p0[0] - 128.0f) * (1.0f / 128.0f);
                v1 = ((float)p1[0] - 128.0f) * (1.0f / 128.0f);
            } else if (bps == 3u) {
                int32_t w0 = (int32_t)(((uint32_t)p0[0] << 8) | ((uint32_t)p0[1] << 16) | ((uint32_t)p0[2] << 24));
                int32_t w1 = (int32_t)(((uint32_t)p1[0] << 8) | ((uint32_t)p1[1] << 16) | ((uint32_t)p1[2] << 24));
                v0 = (float)w0 * (1.0f / 2147483648.0f);
                v1 = (float)w1 * (1.0f / 2147483648.0f);
            } else if (bps == 4u) {
                int32_t w0 = (int32_t)fl_sing_rd32(p0);
                int32_t w1 = (int32_t)fl_sing_rd32(p1);
                v0 = (float)w0 * (1.0f / 2147483648.0f);
                v1 = (float)w1 * (1.0f / 2147483648.0f);
            }
            s0 += v0;
            s1 += v1;
        }
        float sm = (s0 + frac * (s1 - s0)) / (float)nch;
        sm = flm_clampf(sm, -1.0f, 1.0f);
        out_buf[i] = (int16_t)(sm * 32767.0f);
    }
    return (int)out_n;
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_VOXSING_G2P_KERNEL_H */
