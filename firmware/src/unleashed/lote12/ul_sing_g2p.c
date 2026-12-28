/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Bilingual clean-room Grapheme-to-Phoneme (G2P) & Syllabifier for #54 VOX SING (<= 60 chars, ES/EN). */
#ifndef UNLEASHED_UL_SING_G2P_C
#define UNLEASHED_UL_SING_G2P_C

static inline int sing_is_alpha(char c) { return c >= 'A' && c <= 'Z'; }
static inline int sing_is_vowel_ch(char c)
{
    return c == 'A' || c == 'E' || c == 'I' || c == 'O' || c == 'U' || c == 'Y';
}

static uint8_t sing_cons_char(char c, uint32_t lang)
{
    switch (c) {
    case 'P': return SC_P;
    case 'T': return SC_T;
    case 'K': case 'Q': return SC_K;
    case 'B': return SC_B;
    case 'V': return (lang == SING_LANG_ES) ? SC_B : SC_V;
    case 'D': return SC_D;
    case 'G': return SC_G;
    case 'F': return SC_F;
    case 'S': return SC_S;
    case 'Z': return (lang == SING_LANG_ES) ? SC_S : SC_Z;
    case 'J': return (lang == SING_LANG_ES) ? SC_H : SC_JH;
    case 'H': return (lang == SING_LANG_ES) ? SC_NONE : SC_H;
    case 'M': return SC_M;
    case 'N': return SC_N_CONS;
    case 'L': return SC_L;
    case 'R': return SC_R;
    case 'C': return SC_K;
    case 'X': return (lang == SING_LANG_ES) ? SC_S : SC_Z;
    case 'W': return SC_W;
    case 'Y': return (lang == SING_LANG_ES) ? SC_Y : SC_Y;
    default:  return SC_NONE;
    }
}

/* Match 2-char consonant cluster at src[p], return SC_* and advance *step (1 or 2). */
static uint8_t sing_parse_cons(const char *s, uint32_t len, uint32_t p, uint32_t lang, uint32_t *step)
{
    char c0 = s[p], c1 = (p + 1u < len) ? s[p + 1u] : 0;
    *step = 1u;
    if (c0 == 'C' && c1 == 'H') { *step = 2u; return SC_CH; }
    if (c0 == 'S' && c1 == 'H') { *step = 2u; return SC_SH; }
    if (c0 == 'T' && c1 == 'H') { *step = 2u; return SC_TH; }
    if (c0 == 'P' && c1 == 'H') { *step = 2u; return SC_F; }
    if (c0 == 'C' && c1 == 'K') { *step = 2u; return SC_K; }
    if (c0 == 'R' && c1 == 'R') { *step = 2u; return SC_R; }
    if (c0 == 'L' && c1 == 'L') { *step = 2u; return (lang == SING_LANG_ES) ? SC_Y : SC_L; }
    if (c0 == 'G' && c1 == 'H') { *step = 2u; return (lang == SING_LANG_EN) ? SC_NONE : SC_G; }
    if (c0 == 'W' && c1 == 'H') { *step = 2u; return SC_W; }
    if (c0 == 'T' && c1 == 'R') { *step = 1u; return SC_T; }
    if (c0 == 'S' && (c1 == 'P' || c1 == 'T' || c1 == 'K')) { *step = 1u; return SC_S; }
    if (c0 == 'N' && c1 == 'Y') { *step = 2u; return SC_N_CONS; }
    if (c0 == 'Q' && c1 == 'U') { *step = 2u; return SC_K; }
    if (c0 == 'G' && c1 == 'U' && (p + 2u < len) && (s[p + 2u] == 'E' || s[p + 2u] == 'I')) {
        *step = 2u;
        return SC_G;
    }
    if (c0 == 'C' && (c1 == 'E' || c1 == 'I')) return SC_S;
    if (c0 == 'G' && (c1 == 'E' || c1 == 'I')) return (lang == SING_LANG_ES) ? SC_H : SC_CH;
    if (c0 == 'N' && c1 == 'G') { *step = 2u; return SC_N_CONS; }
    return sing_cons_char(c0, lang);
}

static uint8_t sing_map_single_vowel(char v, uint32_t lang)
{
    if (lang == SING_LANG_ES) {
        switch (v) {
        case 'A': return SV_AA;
        case 'E': return SV_EH;
        case 'I': case 'Y': return SV_IY;
        case 'O': return SV_OH;
        case 'U': return SV_OO;
        default:  return SV_AA;
        }
    }
    switch (v) {
    case 'A': return SV_AE;
    case 'E': return SV_EH;
    case 'I': case 'Y': return SV_IH;
    case 'O': return SV_AO;
    case 'U': return SV_UH;
    default:  return SV_AH;
    }
}

/* Parse vowel nucleus at s[p..], sets v1, v2 (0xFF if none), returns chars consumed. */
static uint32_t sing_parse_vowel(const char *s, uint32_t len, uint32_t p, uint32_t lang, uint8_t *v1, uint8_t *v2)
{
    char c0 = s[p], c1 = (p + 1u < len) ? s[p + 1u] : 0;
    *v2 = 0xFFu;
    if (lang == SING_LANG_EN) {
        if ((c0 == 'E' && c1 == 'E') || (c0 == 'E' && c1 == 'A')) { *v1 = SV_IY; return 2u; }
        if (c0 == 'O' && c1 == 'O') { *v1 = SV_UW; return 2u; }
        if (c0 == 'O' && (c1 == 'A' || c1 == 'W')) { *v1 = SV_OH; *v2 = SV_OO; return 2u; }
        if ((c0 == 'A' && (c1 == 'I' || c1 == 'Y')) || (c0 == 'E' && c1 == 'I')) { *v1 = SV_EH; *v2 = SV_IY; return 2u; }
        if (c0 == 'O' && c1 == 'U') { *v1 = SV_AA; *v2 = SV_OO; return 2u; }
        if (c0 == 'O' && (c1 == 'I' || c1 == 'Y')) { *v1 = SV_AO; *v2 = SV_IY; return 2u; }
        if ((c0 == 'A' && c1 == 'W') || (c0 == 'A' && c1 == 'U')) { *v1 = SV_AO; return 2u; }
        if (c0 == 'I' && c1 == 'G' && (p + 2u < len) && s[p + 2u] == 'H') { *v1 = SV_AA; *v2 = SV_IY; return 3u; }
        if ((c0 == 'E' || c0 == 'I' || c0 == 'U') && c1 == 'R') {
            char c2 = (p + 2u < len) ? s[p + 2u] : 0;
            if (!sing_is_vowel_ch(c2)) { *v1 = SV_ER; return 2u; }
        }
        /* English magic-E (CVCe): e.g. TIME, NOTE, MAKE, TUNE */
        if (p + 2u < len && !sing_is_vowel_ch(c1) && s[p + 1u] != ' ' && s[p + 1u] != '-' &&
            s[p + 2u] == 'E' &&
            (p + 3u == len || s[p + 3u] == ' ' || s[p + 3u] == '-')) {
            if (c0 == 'A') { *v1 = SV_EH; *v2 = SV_IY; return 1u; }
            if (c0 == 'I') { *v1 = SV_AA; *v2 = SV_IY; return 1u; }
            if (c0 == 'O') { *v1 = SV_OH; *v2 = SV_OO; return 1u; }
            if (c0 == 'U') { *v1 = SV_IY; *v2 = SV_UW; return 1u; }
        }
        *v1 = sing_map_single_vowel(c0, lang);
        return 1u;
    }
    /* Spanish diphthongs */
    if (sing_is_vowel_ch(c1) && c1 != 'Y') {
        uint8_t a = sing_map_single_vowel(c0, SING_LANG_ES);
        uint8_t b = sing_map_single_vowel(c1, SING_LANG_ES);
        if (a != b) {
            *v1 = a;
            *v2 = b;
            return 2u;
        }
        *v1 = a;
        return 2u;
    }
    *v1 = sing_map_single_vowel(c0, SING_LANG_ES);
    return 1u;
}

static void ul_sing_normalize_str(const char *in, char *out, uint32_t cap)
{
    uint32_t i = 0u, w = 0u;
    int prev_sp = 1;
    if (!cap) return;
    while (in && in[i] && w + 1u < cap) {
        unsigned char uc = (unsigned char)in[i++];
        char c = (char)uc;
        /* UTF-8 Spanish accents C3 xx */
        if (uc == 0xC3u && in[i]) {
            unsigned char u2 = (unsigned char)in[i++];
            if (u2 == 0xA1u || u2 == 0x81u) c = 'A';
            else if (u2 == 0xA9u || u2 == 0x89u) c = 'E';
            else if (u2 == 0xADu || u2 == 0x8Du) c = 'I';
            else if (u2 == 0xB3u || u2 == 0x93u) c = 'O';
            else if (u2 == 0xBAu || u2 == 0x9Au || u2 == 0xBCu || u2 == 0x9Cu) c = 'U';
            else if (u2 == 0xB1u || u2 == 0x91u) {
                if (w + 2u < cap) { out[w++] = 'N'; out[w++] = 'Y'; prev_sp = 0; }
                continue;
            } else c = ' ';
        }
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if (c == '\r' || c == '\n' || c == '\t' || c == '_' || c == ',' || c == '.') c = ' ';
        if (c == ' ') {
            if (!prev_sp) { out[w++] = ' '; prev_sp = 1; }
        } else if ((c >= 'A' && c <= 'Z') || c == '-' || (c >= '0' && c <= '9')) {
            out[w++] = c;
            prev_sp = 0;
        }
    }
    while (w > 0u && out[w - 1u] == ' ') w--;
    out[w] = 0;
}

/* v5.30 HNM-6F v2: Word-level G2P exception dictionary with double-coda clusters,
 * explicit stressed-syllable index, /dZ/ (SC_JH), /D/ (SC_DH), and Spanish tap /r/ (SC_R_ES). */
typedef struct {
    const char *word;
    uint8_t     lang;
    uint8_t     n_units;
    int8_t      stress_syl; /* -1 = rule default, else 0..n_units-1 */
    struct { uint8_t o1, o2, v1, v2, coda, coda2; const char *lbl; } u[4];
} sing_exc_t;

static const sing_exc_t SING_EXC[] = {
    { "WE",           SING_LANG_EN, 1, -1, { {SC_W, SC_NONE, SV_IY, 0xFF, SC_NONE, SC_NONE, "WE"} } },
    { "THE",          SING_LANG_EN, 1, -1, { {SC_DH, SC_NONE, SV_AH, 0xFF, SC_NONE, SC_NONE, "THE"} } },
    { "CHOIR",        SING_LANG_EN, 2,  0, { {SC_K, SC_W, SV_AA, SV_IY, SC_NONE, SC_NONE, "KWAI"}, {SC_NONE, SC_NONE, SV_ER, 0xFF, SC_NONE, SC_NONE, "ER"} } },
    { "CYBORG",       SING_LANG_EN, 2,  0, { {SC_S, SC_NONE, SV_AA, SV_IY, SC_NONE, SC_NONE, "SY"}, {SC_B, SC_NONE, SV_AO, 0xFF, SC_R, SC_G, "BORG"} } },
    { "RECEIVED",     SING_LANG_EN, 2,  1, { {SC_R, SC_NONE, SV_IH, 0xFF, SC_NONE, SC_NONE, "RE"}, {SC_S, SC_NONE, SV_IY, 0xFF, SC_V, SC_D, "CEIV"} } },
    { "TRANSMISSION", SING_LANG_EN, 3,  1, { {SC_T, SC_R, SV_AE, 0xFF, SC_N_CONS, SC_S, "TRAN"}, {SC_M, SC_NONE, SV_IH, 0xFF, SC_NONE, SC_NONE, "MI"}, {SC_SH, SC_NONE, SV_AH, 0xFF, SC_N_CONS, SC_NONE, "SHUN"} } },
    { "FLUYEN",       SING_LANG_ES, 2,  0, { {SC_F, SC_L, SV_OO, 0xFF, SC_NONE, SC_NONE, "FLU"}, {SC_Y, SC_NONE, SV_EH, 0xFF, SC_N_CONS, SC_NONE, "YEN"} } },
    { "HELLO",        SING_LANG_EN, 2,  1, { {SC_H, SC_NONE, SV_EH, 0xFF, SC_NONE, SC_NONE, "HE"}, {SC_L, SC_NONE, SV_OH, SV_OO, SC_NONE, SC_NONE, "LLO"} } },
    { "WORLD",        SING_LANG_EN, 1,  0, { {SC_W, SC_NONE, SV_ER, 0xFF, SC_L, SC_D, "WRLD"} } },
    { "VOICE",        SING_LANG_EN, 1,  0, { {SC_V, SC_NONE, SV_AO, SV_IY, SC_S, SC_NONE, "VOIS"} } },
    { "MUSIC",        SING_LANG_EN, 2,  0, { {SC_M, SC_Y, SV_UW, 0xFF, SC_NONE, SC_NONE, "MYU"}, {SC_Z, SC_NONE, SV_IH, 0xFF, SC_K, SC_NONE, "ZIK"} } },
    { "SYNTH",        SING_LANG_EN, 1,  0, { {SC_S, SC_NONE, SV_IH, 0xFF, SC_N_CONS, SC_TH, "SYNT"} } },
    { "SYSTEM",       SING_LANG_EN, 2,  0, { {SC_S, SC_NONE, SV_IH, 0xFF, SC_S, SC_NONE, "SYS"}, {SC_T, SC_NONE, SV_AH, 0xFF, SC_M, SC_NONE, "TEM"} } },
    { "FUTURE",       SING_LANG_EN, 2,  0, { {SC_F, SC_Y, SV_UW, 0xFF, SC_NONE, SC_NONE, "FYU"}, {SC_CH, SC_NONE, SV_ER, 0xFF, SC_NONE, SC_NONE, "CHER"} } },
    { "CLEAR",        SING_LANG_EN, 1,  0, { {SC_K, SC_L, SV_IH, SV_ER, SC_NONE, SC_NONE, "CLER"} } },
    { "SOUND",        SING_LANG_EN, 1,  0, { {SC_S, SC_NONE, SV_AA, SV_OO, SC_N_CONS, SC_D, "SUND"} } },
    { "LIGHT",        SING_LANG_EN, 1,  0, { {SC_L, SC_NONE, SV_AA, SV_IY, SC_T, SC_NONE, "LITE"} } },
    { "TIME",         SING_LANG_EN, 1,  0, { {SC_T, SC_NONE, SV_AA, SV_IY, SC_M, SC_NONE, "TIME"} } },
    { "NIGHT",        SING_LANG_EN, 1,  0, { {SC_N_CONS, SC_NONE, SV_AA, SV_IY, SC_T, SC_NONE, "NITE"} } },
    { "HOLA",         SING_LANG_ES, 2,  0, { {SC_NONE, SC_NONE, SV_OH, 0xFF, SC_NONE, SC_NONE, "HO"}, {SC_L, SC_NONE, SV_AA, 0xFF, SC_NONE, SC_NONE, "LA"} } },
    { "CIELO",        SING_LANG_ES, 2,  0, { {SC_S, SC_NONE, SV_IY, SV_EH, SC_NONE, SC_NONE, "CIE"}, {SC_L, SC_NONE, SV_OH, 0xFF, SC_NONE, SC_NONE, "LO"} } },
    { "SUENO",        SING_LANG_ES, 2,  0, { {SC_S, SC_NONE, SV_OO, SV_EH, SC_NONE, SC_NONE, "SUE"}, {SC_N_CONS, SC_NONE, SV_OH, 0xFF, SC_NONE, SC_NONE, "NO"} } },
    { "TIERRA",       SING_LANG_ES, 2,  0, { {SC_T, SC_NONE, SV_IY, SV_EH, SC_NONE, SC_NONE, "TIE"}, {SC_R_ES, SC_NONE, SV_AA, 0xFF, SC_NONE, SC_NONE, "RRA"} } },
    { "VIENTO",       SING_LANG_ES, 2,  0, { {SC_B, SC_NONE, SV_IY, SV_EH, SC_N_CONS, SC_NONE, "VIEN"}, {SC_T, SC_NONE, SV_OH, 0xFF, SC_NONE, SC_NONE, "TO"} } },
    { "ONE",          SING_LANG_EN, 1,  0, { {SC_W, SC_NONE, SV_AH, 0xFF, SC_N_CONS, SC_NONE, "ONE"} } },
    { "TWO",          SING_LANG_EN, 1,  0, { {SC_T, SC_NONE, SV_UW, 0xFF, SC_NONE, SC_NONE, "TWO"} } },
    { "THREE",        SING_LANG_EN, 1,  0, { {SC_TH, SC_R, SV_IY, 0xFF, SC_NONE, SC_NONE, "THRE"} } },
    { "FOUR",         SING_LANG_EN, 1,  0, { {SC_F, SC_NONE, SV_AO, 0xFF, SC_R, SC_NONE, "FOUR"} } },
    { "FIVE",         SING_LANG_EN, 1,  0, { {SC_F, SC_NONE, SV_AA, SV_IY, SC_V, SC_NONE, "FIVE"} } },
    { "ALIVE",        SING_LANG_EN, 2,  1, { {SC_NONE, SC_NONE, SV_AH, 0xFF, SC_NONE, SC_NONE, "A"}, {SC_L, SC_NONE, SV_AA, SV_IY, SC_V, SC_NONE, "LIVE"} } },
    { "SING",         SING_LANG_EN, 1,  0, { {SC_S, SC_NONE, SV_IH, 0xFF, SC_N_CONS, SC_NONE, "SING"} } },
    { "NOW",          SING_LANG_EN, 1,  0, { {SC_N_CONS, SC_NONE, SV_AA, SV_OO, SC_NONE, SC_NONE, "NOW"} } },
    { "OPEN",         SING_LANG_EN, 2,  0, { {SC_NONE, SC_NONE, SV_OH, SV_OO, SC_NONE, SC_NONE, "O"}, {SC_P, SC_NONE, SV_AH, 0xFF, SC_N_CONS, SC_NONE, "PEN"} } },
    { "SKY",          SING_LANG_EN, 1,  0, { {SC_S, SC_K, SV_AA, SV_IY, SC_NONE, SC_NONE, "SKY"} } },
    { "GOLDEN",       SING_LANG_EN, 2,  0, { {SC_G, SC_NONE, SV_OH, SV_OO, SC_L, SC_NONE, "GOL"}, {SC_D, SC_NONE, SV_AH, 0xFF, SC_N_CONS, SC_NONE, "DEN"} } },
    { "MUNDO",        SING_LANG_ES, 2,  0, { {SC_M, SC_NONE, SV_OO, 0xFF, SC_N_CONS, SC_NONE, "MUN"}, {SC_D, SC_NONE, SV_OH, 0xFF, SC_NONE, SC_NONE, "DO"} } },
    { "MUSICA",       SING_LANG_ES, 3,  0, { {SC_M, SC_NONE, SV_OO, 0xFF, SC_NONE, SC_NONE, "MU"}, {SC_S, SC_NONE, SV_IY, 0xFF, SC_NONE, SC_NONE, "SI"}, {SC_K, SC_NONE, SV_AA, 0xFF, SC_NONE, SC_NONE, "CA"} } },
    { "VIVA",         SING_LANG_ES, 2,  0, { {SC_B, SC_NONE, SV_IY, 0xFF, SC_NONE, SC_NONE, "VI"}, {SC_B, SC_NONE, SV_AA, 0xFF, SC_NONE, SC_NONE, "VA"} } },
    { "CANTA",        SING_LANG_ES, 2,  0, { {SC_K, SC_NONE, SV_AA, 0xFF, SC_N_CONS, SC_NONE, "CAN"}, {SC_T, SC_NONE, SV_AA, 0xFF, SC_NONE, SC_NONE, "TA"} } },
    { "CONMIGO",      SING_LANG_ES, 3,  1, { {SC_K, SC_NONE, SV_OH, 0xFF, SC_N_CONS, SC_NONE, "CON"}, {SC_M, SC_NONE, SV_IY, 0xFF, SC_NONE, SC_NONE, "MI"}, {SC_G, SC_NONE, SV_OH, 0xFF, SC_NONE, SC_NONE, "GO"} } },
    { "LIBRE",        SING_LANG_ES, 2,  0, { {SC_L, SC_NONE, SV_IY, 0xFF, SC_NONE, SC_NONE, "LI"}, {SC_B, SC_R_ES, SV_EH, 0xFF, SC_NONE, SC_NONE, "BRE"} } },
    /* v5.30 HNM-6F v2: full preset lexicon coverage (EN/ES) */
    { "FRANKENLUCCA", SING_LANG_ES, 4,  2, { {SC_F, SC_R_ES, SV_AA, 0xFF, SC_N_CONS, SC_NONE, "FRAN"}, {SC_K, SC_NONE, SV_EH, 0xFF, SC_N_CONS, SC_NONE, "KEN"}, {SC_L, SC_NONE, SV_OO, 0xFF, SC_NONE, SC_NONE, "LU"}, {SC_K, SC_NONE, SV_AA, 0xFF, SC_NONE, SC_NONE, "KA"} } },
    { "CANTANDO",     SING_LANG_ES, 3,  1, { {SC_K, SC_NONE, SV_AA, 0xFF, SC_N_CONS, SC_NONE, "CAN"}, {SC_T, SC_NONE, SV_AA, 0xFF, SC_N_CONS, SC_NONE, "TAN"}, {SC_D, SC_NONE, SV_OH, 0xFF, SC_NONE, SC_NONE, "DO"} } },
    { "CORO",         SING_LANG_ES, 2,  0, { {SC_K, SC_NONE, SV_OH, 0xFF, SC_NONE, SC_NONE, "CO"}, {SC_R_ES, SC_NONE, SV_OH, 0xFF, SC_NONE, SC_NONE, "RO"} } },
    { "CELESTIAL",    SING_LANG_ES, 3,  2, { {SC_S, SC_NONE, SV_EH, 0xFF, SC_NONE, SC_NONE, "CE"}, {SC_L, SC_NONE, SV_EH, 0xFF, SC_S, SC_NONE, "LES"}, {SC_T, SC_NONE, SV_IY, SV_AA, SC_L, SC_NONE, "TIAL"} } },
    { "DE",           SING_LANG_ES, 1, -1, { {SC_D, SC_NONE, SV_EH, 0xFF, SC_NONE, SC_NONE, "DE"} } },
    { "DEL",          SING_LANG_ES, 1, -1, { {SC_D, SC_NONE, SV_EH, 0xFF, SC_L, SC_NONE, "DEL"} } },
    { "LA",           SING_LANG_ES, 1, -1, { {SC_L, SC_NONE, SV_AA, 0xFF, SC_NONE, SC_NONE, "LA"} } },
    { "EL",           SING_LANG_ES, 1, -1, { {SC_NONE, SC_NONE, SV_EH, 0xFF, SC_L, SC_NONE, "EL"} } },
    { "EN",           SING_LANG_ES, 1, -1, { {SC_NONE, SC_NONE, SV_EH, 0xFF, SC_N_CONS, SC_NONE, "EN"} } },
    { "LUZ",          SING_LANG_ES, 1,  0, { {SC_L, SC_NONE, SV_OO, 0xFF, SC_S, SC_NONE, "LUZ"} } },
    { "VOZ",          SING_LANG_ES, 1,  0, { {SC_B, SC_NONE, SV_OH, 0xFF, SC_S, SC_NONE, "VOZ"} } },
    { "NOCHE",        SING_LANG_ES, 2,  0, { {SC_N_CONS, SC_NONE, SV_OH, 0xFF, SC_NONE, SC_NONE, "NO"}, {SC_CH, SC_NONE, SV_EH, 0xFF, SC_NONE, SC_NONE, "CHE"} } },
    { "PALABRAS",     SING_LANG_ES, 3,  1, { {SC_P, SC_NONE, SV_AA, 0xFF, SC_NONE, SC_NONE, "PA"}, {SC_L, SC_NONE, SV_AA, 0xFF, SC_NONE, SC_NONE, "LA"}, {SC_B, SC_R_ES, SV_AA, 0xFF, SC_S, SC_NONE, "BRAS"} } },
    { "QUE",          SING_LANG_ES, 1, -1, { {SC_K, SC_NONE, SV_EH, 0xFF, SC_NONE, SC_NONE, "QUE"} } },
    { "LIBRES",       SING_LANG_ES, 2,  0, { {SC_L, SC_NONE, SV_IY, 0xFF, SC_NONE, SC_NONE, "LI"}, {SC_B, SC_R_ES, SV_EH, 0xFF, SC_S, SC_NONE, "BRES"} } },
    { "SUENA",        SING_LANG_ES, 2,  0, { {SC_S, SC_NONE, SV_OO, SV_EH, SC_NONE, SC_NONE, "SUE"}, {SC_N_CONS, SC_NONE, SV_AA, 0xFF, SC_NONE, SC_NONE, "NA"} } },
    { "Y",            SING_LANG_ES, 1, -1, { {SC_NONE, SC_NONE, SV_IY, 0xFF, SC_NONE, SC_NONE, "Y"} } },
    { "ARE",          SING_LANG_EN, 1, -1, { {SC_NONE, SC_NONE, SV_AA, 0xFF, SC_R, SC_NONE, "ARE"} } },
    { "AND",          SING_LANG_EN, 1, -1, { {SC_NONE, SC_NONE, SV_AE, 0xFF, SC_N_CONS, SC_D, "AND"} } },
    { "IN",           SING_LANG_EN, 1, -1, { {SC_NONE, SC_NONE, SV_IH, 0xFF, SC_N_CONS, SC_NONE, "IN"} } },
    { "ON",           SING_LANG_EN, 1, -1, { {SC_NONE, SC_NONE, SV_AO, 0xFF, SC_N_CONS, SC_NONE, "ON"} } },
    { "I",            SING_LANG_EN, 1,  0, { {SC_NONE, SC_NONE, SV_AA, SV_IY, SC_NONE, SC_NONE, "I"} } },
    { "AM",           SING_LANG_EN, 1,  0, { {SC_NONE, SC_NONE, SV_AE, 0xFF, SC_M, SC_NONE, "AM"} } },
    { "ROBOT",        SING_LANG_EN, 2,  0, { {SC_R, SC_NONE, SV_OH, SV_OO, SC_NONE, SC_NONE, "RO"}, {SC_B, SC_NONE, SV_AA, 0xFF, SC_T, SC_NONE, "BOT"} } },
    { "ONLINE",       SING_LANG_EN, 2,  1, { {SC_NONE, SC_NONE, SV_AO, 0xFF, SC_N_CONS, SC_NONE, "ON"}, {SC_L, SC_NONE, SV_AA, SV_IY, SC_N_CONS, SC_NONE, "LINE"} } },
    { "SIGNAL",       SING_LANG_EN, 2,  0, { {SC_S, SC_NONE, SV_IH, 0xFF, SC_G, SC_NONE, "SIG"}, {SC_N_CONS, SC_NONE, SV_AH, 0xFF, SC_L, SC_NONE, "NAL"} } },
    { "ACTIVATED",    SING_LANG_EN, 4,  0, { {SC_NONE, SC_NONE, SV_AE, 0xFF, SC_K, SC_NONE, "AK"}, {SC_T, SC_NONE, SV_IH, 0xFF, SC_NONE, SC_NONE, "TI"}, {SC_V, SC_NONE, SV_EH, SV_IY, SC_NONE, SC_NONE, "VAY"}, {SC_T, SC_NONE, SV_IH, 0xFF, SC_D, SC_NONE, "TED"} } },
    { "ANGEL",        SING_LANG_EN, 2,  0, { {SC_NONE, SC_NONE, SV_EH, SV_IY, SC_N_CONS, SC_NONE, "AYN"}, {SC_JH, SC_NONE, SV_AH, 0xFF, SC_L, SC_NONE, "JEL"} } },
    { "ANGELS",       SING_LANG_EN, 2,  0, { {SC_NONE, SC_NONE, SV_EH, SV_IY, SC_N_CONS, SC_NONE, "AYN"}, {SC_JH, SC_NONE, SV_AH, 0xFF, SC_L, SC_Z, "JELZ"} } },
    { "RISE",         SING_LANG_EN, 1,  0, { {SC_R, SC_NONE, SV_AA, SV_IY, SC_Z, SC_NONE, "RISE"} } },
    { "SILVER",       SING_LANG_EN, 2,  0, { {SC_S, SC_NONE, SV_IH, 0xFF, SC_L, SC_NONE, "SIL"}, {SC_V, SC_NONE, SV_ER, 0xFF, SC_NONE, SC_NONE, "VER"} } },
    { "ECHO",         SING_LANG_EN, 2,  0, { {SC_NONE, SC_NONE, SV_EH, 0xFF, SC_NONE, SC_NONE, "EH"}, {SC_K, SC_NONE, SV_OH, SV_OO, SC_NONE, SC_NONE, "KO"} } },
    { "VOID",         SING_LANG_EN, 1,  0, { {SC_V, SC_NONE, SV_AO, SV_IY, SC_D, SC_NONE, "VOID"} } },
    { "GORILLA",      SING_LANG_EN, 3,  1, { {SC_G, SC_NONE, SV_AH, 0xFF, SC_NONE, SC_NONE, "GA"}, {SC_R, SC_NONE, SV_IH, 0xFF, SC_NONE, SC_NONE, "RI"}, {SC_L, SC_NONE, SV_AH, 0xFF, SC_NONE, SC_NONE, "LA"} } },
    { "ROARS",        SING_LANG_EN, 1,  0, { {SC_R, SC_NONE, SV_AO, 0xFF, SC_R, SC_Z, "RORZ"} } },
    { "JUNGLE",       SING_LANG_EN, 2,  0, { {SC_JH, SC_NONE, SV_AH, 0xFF, SC_N_CONS, SC_NONE, "JUN"}, {SC_G, SC_NONE, SV_AH, 0xFF, SC_L, SC_NONE, "GAL"} } },
    { "ALIEN",        SING_LANG_EN, 3,  0, { {SC_NONE, SC_NONE, SV_EH, SV_IY, SC_NONE, SC_NONE, "AY"}, {SC_L, SC_NONE, SV_IY, 0xFF, SC_NONE, SC_NONE, "LI"}, {SC_NONE, SC_NONE, SV_AH, 0xFF, SC_N_CONS, SC_NONE, "AN"} } },
    { "MESSAGE",      SING_LANG_EN, 2,  0, { {SC_M, SC_NONE, SV_EH, 0xFF, SC_S, SC_NONE, "MES"}, {SC_S, SC_NONE, SV_IH, 0xFF, SC_JH, SC_NONE, "SIJ"} } },
    { "IN",           SING_LANG_ES, 1, -1, { {SC_NONE, SC_NONE, SV_IY, 0xFF, SC_N_CONS, SC_NONE, "IN"} } },
};

static int sing_try_exception(uint32_t ti, const char *s, uint32_t len, uint32_t *p_io, uint32_t lang, ul_sing_unit_t *units, uint32_t *u_io)
{
    uint32_t p = *p_io, wend = p, e, k;
    while (wend < len && s[wend] != ' ' && s[wend] != '-') wend++;
    uint32_t wlen = wend - p;
    if (wlen == 0u || wlen > 14u) return 0;
    for (e = 0u; e < NELEM(SING_EXC); e++) {
        if (SING_EXC[e].lang != lang) continue;
        const char *w = SING_EXC[e].word;
        if ((uint32_t)str_len(w) != wlen) continue;
        if (memcmp(s + p, w, wlen) != 0) continue;
        if (*u_io + SING_EXC[e].n_units > UL_SING_MAX_UNITS) return 0;
        for (k = 0u; k < SING_EXC[e].n_units; k++) {
            uint32_t ui = (*u_io)++;
            ul_sing_unit_t *ut = &units[ui];
            ut->onset      = SING_EXC[e].u[k].o1;
            ut->onset2     = SING_EXC[e].u[k].o2;
            ut->v1         = SING_EXC[e].u[k].v1;
            ut->v2         = SING_EXC[e].u[k].v2;
            ut->coda_flags = (uint8_t)((SING_EXC[e].u[k].coda & 31u) | (k == 0u ? 32u : 0u));
            ul_sing_coda2[ti][ui] = SING_EXC[e].u[k].coda2;
            ul_sing_stress_ovr[ti][ui] = (SING_EXC[e].stress_syl >= 0)
                ? ((int32_t)k == (int32_t)SING_EXC[e].stress_syl ? 1u : 2u) : 0u;
            str_cpy(ut->lbl, SING_EXC[e].u[k].lbl, 5);
        }
        *p_io = wend;
        return 1;
    }
    return 0;
}

static void ul_sing_reparse(uint32_t ti)
{
    ti %= NTRK;
    ul_sing_cfg_t *cfg = &ul_sing_cfg[ti];
    const char *s = cfg->text;
    uint32_t len = (uint32_t)str_len(s);
    uint32_t p = 0u, u = 0u;
    uint32_t lang = cfg->lang % SING_LANG_N;
    int new_word = 1;

    memset(ul_sing_coda2[ti], 0, sizeof ul_sing_coda2[ti]);
    memset(ul_sing_stress_ovr[ti], 0, sizeof ul_sing_stress_ovr[ti]);
    cfg->txt_len = (uint8_t)(len > UL_SING_TXT_MAX ? UL_SING_TXT_MAX : len);
    while (p < len && u < UL_SING_MAX_UNITS) {
        if (s[p] == ' ') { new_word = 1; p++; continue; }
        if (s[p] == '-') { p++; continue; }

        if (new_word && sing_try_exception(ti, s, len, &p, lang, cfg->units, &u)) {
            new_word = 0;
            continue;
        }

        uint32_t start = p;
        uint8_t onset = SC_NONE, onset2 = SC_NONE, v1 = SV_AA, v2 = 0xFFu, coda = SC_NONE;

        /* Absorb leading consonants up to vowel (v5.28: preserve BOTH consonants in FR/FL/PR/PL/GR/GL/BR/BL/CR/CL/DR/TR/SP/ST/SK) */
        while (p < len && s[p] != ' ' && s[p] != '-' && !sing_is_vowel_ch(s[p])) {
            uint32_t step = 1u;
            uint8_t c = sing_parse_cons(s, len, p, lang, &step);
            if (c != SC_NONE) {
                if (onset == SC_NONE) {
                    onset = c;
                } else if (onset == SC_S && c >= SC_P && c <= SC_K) {
                    onset2 = c;
                } else if (onset < SC_M && (c == SC_L || c == SC_R || c == SC_W || c == SC_Y)) {
                    onset2 = c;
                } else if (onset >= SC_M && c < SC_M) {
                    onset = c;
                    onset2 = SC_NONE;
                } else {
                    onset2 = c;
                }
            }
            p += step;
        }
        /* Handle silent English trailing 'E' after consonant (e.g., "LOVE", "SING") */
        if (lang == SING_LANG_EN && p < len && s[p] == 'E' &&
            (p + 1u == len || s[p + 1u] == ' ' || s[p + 1u] == '-') && u > 0u &&
            !new_word && onset != SC_NONE) {
            /* Append as coda of previous syllable instead of extra fake vowel */
            ul_sing_unit_t *prev = &cfg->units[u - 1u];
            if ((prev->coda_flags & 31u) == SC_NONE)
                prev->coda_flags = (uint8_t)((prev->coda_flags & ~31u) | (onset & 31u));
            p++;
            continue;
        }

        if (p < len && sing_is_vowel_ch(s[p])) {
            p += sing_parse_vowel(s, len, p, lang, &v1, &v2);
        } else {
            /* Consonant-only token (e.g. hum "MMM") */
            v1 = SV_AH;
        }

        /* Optional coda consonant: consume if word ends, hyphen follows, or >= 2 consonants precede next vowel */
        if (p < len && s[p] != ' ' && s[p] != '-' && !sing_is_vowel_ch(s[p])) {
            uint32_t cstep = 1u;
            uint8_t cand = sing_parse_cons(s, len, p, lang, &cstep);
            uint32_t after = p + cstep;
            int at_end = (after >= len || s[after] == ' ' || s[after] == '-');
            int cluster = (after < len && !sing_is_vowel_ch(s[after]) && s[after] != ' ' && s[after] != '-');
            if (at_end || cluster) {
                coda = cand;
                p = after;
            }
        }

        ul_sing_unit_t *ut = &cfg->units[u++];
        ut->onset = onset;
        ut->onset2 = onset2;
        ut->v1 = v1;
        ut->v2 = v2;
        ut->coda_flags = (uint8_t)((coda & 31u) | (new_word ? 32u : 0u));
        uint32_t ln = p - start;
        if (ln > 4u) ln = 4u;
        uint32_t k;
        for (k = 0u; k < ln; k++) ut->lbl[k] = s[start + k];
        ut->lbl[ln] = 0;
        new_word = 0;
    }

    if (u == 0u) {
        cfg->units[0].onset = SC_L;
        cfg->units[0].onset2 = SC_NONE;
        cfg->units[0].v1 = SV_AA;
        cfg->units[0].v2 = 0xFFu;
        cfg->units[0].coda_flags = 32u;
        str_cpy(cfg->units[0].lbl, "LA", 5);
        u = 1u;
    }
    cfg->unit_cnt = (uint8_t)u;
    if (ul_sing_rt[ti].cursor >= u) ul_sing_rt[ti].cursor = 0u;
    ul_sing_compile_stream(ti);
}

static uint8_t sing_cons_to_sph(uint8_t sc)
{
    switch (sc) {
    case SC_P:      return SPH_P;
    case SC_T:      return SPH_T;
    case SC_K:      return SPH_K;
    case SC_B:      return SPH_B;
    case SC_D:      return SPH_D;
    case SC_G:      return SPH_G;
    case SC_F:      return SPH_F;
    case SC_V:      return SPH_V;
    case SC_TH:     return SPH_TH;
    case SC_DH:     return SPH_DH;
    case SC_S:      return SPH_S;
    case SC_Z:      return SPH_Z;
    case SC_SH:     return SPH_SH;
    case SC_CH:     return SPH_CH;
    case SC_JH:     return SPH_JH;
    case SC_H:      return SPH_H;
    case SC_M:      return SPH_M;
    case SC_N_CONS: return SPH_N;
    case SC_L:      return SPH_L;
    case SC_R:      return SPH_R;
    case SC_R_ES:   return SPH_R_ES;
    case SC_W:      return SPH_W;
    case SC_Y:      return SPH_Y;
    default:        return SPH_SIL;
    }
}

static inline uint8_t sing_vowel_to_sph(uint8_t sv)
{
    return (uint8_t)(SPH_AA + (sv % SV_N));
}

static inline void sing_emit_ph(ul_sing_stream_t *st, uint8_t ph, uint8_t dur_ms, uint8_t unit_idx, uint8_t flags)
{
    if (st->n_phon >= UL_SING_MAX_PHON) return;
    ul_sing_phon_t *p = &st->ph[st->n_phon++];
    p->ph = ph;
    p->dur_ms = dur_ms;
    p->unit_idx = unit_idx;
    p->flags = flags;
}

static void sing_emit_cons(ul_sing_stream_t *st, uint8_t sc, uint32_t lang, uint8_t unit_idx, uint8_t flags, int is_coda)
{
    uint8_t ph = sing_cons_to_sph(sc);
    if (ph == SPH_SIL) return;
    if (ph == SPH_R && lang == SING_LANG_ES) ph = SPH_R_ES;
    if (ph == SPH_P || ph == SPH_T || ph == SPH_K) {
        sing_emit_ph(st, SPH_STOP_VL, is_coda ? 40u : 54u, unit_idx, flags);
        sing_emit_ph(st, ph, is_coda ? 14u : 22u, unit_idx, (uint8_t)(flags & ~SPH_FLG_WORD_START));
    } else if (ph == SPH_B || ph == SPH_D || ph == SPH_G) {
        sing_emit_ph(st, SPH_STOP_V, is_coda ? 28u : 34u, unit_idx, flags);
        sing_emit_ph(st, ph, is_coda ? 14u : 20u, unit_idx, (uint8_t)(flags & ~SPH_FLG_WORD_START));
    } else if (ph == SPH_CH) {
        /* True voiceless affricate /tS/: stop closure + tight release */
        sing_emit_ph(st, SPH_STOP_VL, 26u, unit_idx, flags);
        sing_emit_ph(st, SPH_CH, 34u, unit_idx, (uint8_t)(flags & ~SPH_FLG_WORD_START));
    } else if (ph == SPH_JH) {
        /* True voiced affricate /dZ/: voiced stop closure + tight release */
        sing_emit_ph(st, SPH_STOP_V, 22u, unit_idx, flags);
        sing_emit_ph(st, SPH_JH, 32u, unit_idx, (uint8_t)(flags & ~SPH_FLG_WORD_START));
    } else if (ph == SPH_S || ph == SPH_Z) {
        sing_emit_ph(st, ph, is_coda ? 36u : 42u, unit_idx, flags);
    } else if (ph == SPH_SH) {
        sing_emit_ph(st, ph, is_coda ? 34u : 38u, unit_idx, flags);
    } else if (ph == SPH_F || ph == SPH_V || ph == SPH_TH || ph == SPH_DH) {
        sing_emit_ph(st, ph, is_coda ? 32u : 36u, unit_idx, flags);
    } else if (ph == SPH_H) {
        sing_emit_ph(st, ph, 34u, unit_idx, flags);
    } else if (ph == SPH_M || ph == SPH_N) {
        sing_emit_ph(st, ph, is_coda ? 50u : 46u, unit_idx, flags);
    } else if (ph == SPH_R_ES) {
        sing_emit_ph(st, SPH_R_ES, 26u, unit_idx, flags);
    } else if (ph == SPH_L || ph == SPH_R) {
        sing_emit_ph(st, ph, 46u, unit_idx, flags);
    } else {
        /* W, Y glides */
        sing_emit_ph(st, ph, 42u, unit_idx, flags);
    }
}

static int sing_is_func_word(const ul_sing_unit_t *u, uint32_t lang)
{
    if (lang == SING_LANG_ES) {
        if ((u->lbl[0] == 'D' && u->lbl[1] == 'E' && u->lbl[2] == 0) ||
            (u->lbl[0] == 'D' && u->lbl[1] == 'E' && u->lbl[2] == 'L') ||
            (u->lbl[0] == 'L' && u->lbl[1] == 'A' && u->lbl[2] == 0) ||
            (u->lbl[0] == 'E' && u->lbl[1] == 'L' && u->lbl[2] == 0) ||
            (u->lbl[0] == 'E' && u->lbl[1] == 'N' && u->lbl[2] == 0) ||
            (u->lbl[0] == 'Y' && u->lbl[1] == 0)) return 1;
    } else {
        if ((u->lbl[0] == 'T' && u->lbl[1] == 'H' && u->lbl[2] == 'E') ||
            (u->lbl[0] == 'A' && u->lbl[1] == 'N' && u->lbl[2] == 'D') ||
            (u->lbl[0] == 'I' && u->lbl[1] == 'N' && u->lbl[2] == 0) ||
            (u->lbl[0] == 'O' && u->lbl[1] == 'N' && u->lbl[2] == 0)) return 1;
    }
    return 0;
}

/* Compile cfg->units[] into atomic Klatt-80 phoneme stream with ES/EN stress & inter-word silence. */
static void ul_sing_compile_stream(uint32_t ti)
{
    ti %= NTRK;
    const ul_sing_cfg_t *cfg = &ul_sing_cfg[ti];
    ul_sing_stream_t *st = &ul_sing_stream[ti];
    st->n_phon = 0u;
    st->src_backend = 0u;
    st->rsv = 0u;
    uint32_t ucnt = cfg->unit_cnt;
    if (ucnt == 0u) return;

    uint32_t u = 0u;
    while (u < ucnt && st->n_phon < UL_SING_MAX_PHON) {
        /* Find word span [w0, w1) */
        uint32_t w0 = u;
        uint32_t w1 = u + 1u;
        while (w1 < ucnt && !(cfg->units[w1].coda_flags & 32u)) w1++;
        uint32_t w_syll = w1 - w0;
        uint32_t last_u = w1 - 1u;
        uint8_t last_coda = (uint8_t)(cfg->units[last_u].coda_flags & 31u);

        /* Determine stressed syllable inside word */
        uint32_t stress_idx = w0;
        int func_word = 0;
        if (w_syll == 1u) {
            func_word = sing_is_func_word(&cfg->units[w0], cfg->lang);
            stress_idx = w0;
        } else if (cfg->lang == SING_LANG_ES) {
            /* Spanish rule: ends in vowel/N/S -> penultimate; else -> final */
            int ends_vns = (last_coda == SC_NONE || last_coda == SC_N_CONS || last_coda == SC_S);
            stress_idx = ends_vns ? (w1 - 2u) : (w1 - 1u);
        } else {
            /* English heuristic: 2-syll -> first (except common iambs like A-LIVE); 3+ -> penultimate if 3 else first */
            if (w_syll == 2u && cfg->units[w0].onset == SC_NONE && cfg->units[w0].v1 == SV_AH)
                stress_idx = w0 + 1u;
            else
                stress_idx = w0;
        }

        /* Insert crisp inter-word silence before every word after the first */
        if (w0 > 0u) {
            sing_emit_ph(st, SPH_SIL, 112u, (uint8_t)w0, 0u);
        }

        for (u = w0; u < w1; u++) {
            const ul_sing_unit_t *ut = &cfg->units[u];
            uint8_t base_f = 0u;
            uint8_t sovr = ul_sing_stress_ovr[ti][u];
            if (!func_word && (sovr == 1u || (sovr == 0u && u == stress_idx))) base_f |= SPH_FLG_STRESSED;
            int is_wstart = (u == w0);
            int is_wend   = (u == last_u);
            int is_pend   = (u + 1u == ucnt);
            uint8_t coda  = (uint8_t)(ut->coda_flags & 31u);
            uint8_t coda2 = ul_sing_coda2[ti][u];
            int emitted_ws = 0;

            if (ut->onset != SC_NONE) {
                uint8_t cf = (uint8_t)(base_f | (is_wstart ? SPH_FLG_WORD_START : 0u));
                sing_emit_cons(st, ut->onset, cfg->lang, (uint8_t)u, cf, 0);
                emitted_ws = is_wstart;
            }
            if (ut->onset2 != SC_NONE) {
                uint8_t cf = (uint8_t)(base_f | ((is_wstart && !emitted_ws) ? SPH_FLG_WORD_START : 0u));
                sing_emit_cons(st, ut->onset2, cfg->lang, (uint8_t)u, cf, 0);
                emitted_ws = 1;
            }

            uint8_t vf = (uint8_t)(base_f | ((is_wstart && !emitted_ws) ? SPH_FLG_WORD_START : 0u));
            int stressed = (base_f & SPH_FLG_STRESSED) != 0u;
            if (ut->v2 < SV_N && ut->v2 != ut->v1) {
                uint8_t d1 = (uint8_t)(stressed ? 115u : 90u);
                uint8_t d2 = (uint8_t)(stressed ? 84u  : 70u);
                if (is_pend && coda == SC_NONE) d2 = (uint8_t)(d2 + 40u);
                sing_emit_ph(st, sing_vowel_to_sph(ut->v1), d1, (uint8_t)u, vf);
                uint8_t vf2 = (uint8_t)(base_f | SPH_FLG_DIPHTH_2ND | ((is_wend && coda == SC_NONE) ? SPH_FLG_WORD_END : 0u));
                sing_emit_ph(st, sing_vowel_to_sph(ut->v2), d2, (uint8_t)u, vf2);
            } else {
                uint8_t dv = (uint8_t)(func_word ? 108u : (stressed ? 158u : 118u));
                if (is_pend && coda == SC_NONE) dv = (uint8_t)(dv + 45u);
                if (is_wend && coda == SC_NONE) vf |= SPH_FLG_WORD_END;
                sing_emit_ph(st, sing_vowel_to_sph(ut->v1), dv, (uint8_t)u, vf);
            }

            if (coda != SC_NONE) {
                uint8_t cf = (uint8_t)(base_f | ((is_wend && coda2 == SC_NONE) ? SPH_FLG_WORD_END : 0u));
                sing_emit_cons(st, coda, cfg->lang, (uint8_t)u, cf, 1);
            }
            if (coda2 != SC_NONE) {
                uint8_t cf2 = (uint8_t)(base_f | (is_wend ? SPH_FLG_WORD_END : 0u));
                sing_emit_cons(st, coda2, cfg->lang, (uint8_t)u, cf2, 1);
            }
            /* Smooth legato intra-word coarticulation (v5.46): no hard 14 ms silence cutout inside words! */
        }
    }

    /* Trailing phrase silence for clean WORD-stop and clean AUTO loop wrap */
    sing_emit_ph(st, SPH_SIL, 140u, (uint8_t)(ucnt - 1u), 0u);
}

/* v5.46: Distinct EN/ES phrases for all 27 #54 LYRIC-VOX presets (0..23 + 24..26 Hip-Hop EN tags) */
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
    /* 16..23: v5.28 Clear Diction EN/ES Test Phrases */
    "HELLO WORLD I AM ALIVE",              /* 16: PHRASE HELLO WORLD */
    "WE SING CLEAR MUSIC NOW",             /* 17: PHRASE CLEAR MUSIC */
    "FUTURE SOUND IN THE NIGHT",           /* 18: PHRASE FUTURE SOUND */
    "ONE TWO THREE FOUR FIVE",             /* 19: PHRASE COUNT 1 TO 5 */
    "OPEN SKY AND GOLDEN TIME",            /* 20: PHRASE OPEN SKY */
    "HOLA MUNDO MUSICA VIVA",              /* 21: PHRASE HOLA MUNDO */
    "CANTA CONMIGO EN LA LUZ",             /* 22: PHRASE CANTA CONMIGO */
    "TIERRA CIELO VIENTO LIBRE",           /* 23: PHRASE TIERRA CIELO */
    /* 24..26: v5.46 Native English Hip-Hop Tag/Chant/Chop Phrases */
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

static inline uint16_t sing_rd16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static inline uint32_t sing_rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int ul_sing_load_wav_mem(uint32_t ti, const uint8_t *data, uint32_t len)
{
#if !defined(__PI32V2__)
    if (!data || len < 44u) return 0;
    if (memcmp(data, "RIFF", 4) != 0 || memcmp(data + 8, "WAVE", 4) != 0) return 0;
    uint32_t pos = 12u, sr = 22050u, nch = 1u, bits = 16u, fmt_tag = 1u;
    const uint8_t *pcm = NULL;
    uint32_t pcm_bytes = 0u;
    while (pos + 8u <= len) {
        uint32_t csz = sing_rd32(data + pos + 4u);
        if (pos + 8u + csz > len) csz = len - (pos + 8u);
        if (memcmp(data + pos, "fmt ", 4) == 0 && csz >= 16u) {
            fmt_tag = sing_rd16(data + pos + 8u);
            nch     = sing_rd16(data + pos + 10u);
            sr      = sing_rd32(data + pos + 12u);
            bits    = sing_rd16(data + pos + 22u);
        } else if (memcmp(data + pos, "data", 4) == 0) {
            pcm = data + pos + 8u;
            pcm_bytes = csz;
        }
        pos += 8u + csz + (csz & 1u);
    }
    if (!pcm || !pcm_bytes || nch == 0u || sr < 4000u || sr > 192000u) return 0;
    if (fmt_tag != 1u && fmt_tag != 3u) return 0;
    uint32_t bps = (bits == 8u) ? 1u : (bits == 16u) ? 2u : (bits == 24u) ? 3u : 4u;
    uint32_t frame_bytes = bps * nch;
    uint32_t nframes = pcm_bytes / frame_bytes;
    if (nframes < 32u) return 0;
    uint32_t out_n = (uint32_t)(((uint64_t)nframes * (uint64_t)FS) / (uint64_t)sr);
    if (out_n > UL_SING_WAV_MAX) out_n = UL_SING_WAV_MAX;
    uint32_t i, c;
    for (i = 0u; i < out_n; i++) {
        float src_f = (float)i * (float)sr / (float)FS;
        uint32_t idx0 = (uint32_t)src_f;
        uint32_t idx1 = idx0 + 1u < nframes ? idx0 + 1u : idx0;
        float frac = src_f - (float)idx0;
        float s0 = 0.0f, s1 = 0.0f;
        for (c = 0u; c < nch; c++) {
            const uint8_t *p0 = pcm + idx0 * frame_bytes + c * bps;
            const uint8_t *p1 = pcm + idx1 * frame_bytes + c * bps;
            float v0 = 0.0f, v1 = 0.0f;
            if (fmt_tag == 3u && bps == 4u) {
                memcpy(&v0, p0, 4u); memcpy(&v1, p1, 4u);
            } else if (bps == 2u) {
                v0 = (float)(int16_t)sing_rd16(p0) * (1.0f / 32768.0f);
                v1 = (float)(int16_t)sing_rd16(p1) * (1.0f / 32768.0f);
            } else if (bps == 1u) {
                v0 = ((float)p0[0] - 128.0f) * (1.0f / 128.0f);
                v1 = ((float)p1[0] - 128.0f) * (1.0f / 128.0f);
            } else if (bps == 3u) {
                int32_t w0 = ((int32_t)p0[0] << 8) | ((int32_t)p0[1] << 16) | ((int32_t)p0[2] << 24);
                int32_t w1 = ((int32_t)p1[0] << 8) | ((int32_t)p1[1] << 16) | ((int32_t)p1[2] << 24);
                v0 = (float)w0 * (1.0f / 2147483648.0f);
                v1 = (float)w1 * (1.0f / 2147483648.0f);
            } else if (bps == 4u) {
                int32_t w0 = (int32_t)sing_rd32(p0), w1 = (int32_t)sing_rd32(p1);
                v0 = (float)w0 * (1.0f / 2147483648.0f);
                v1 = (float)w1 * (1.0f / 2147483648.0f);
            }
            s0 += v0; s1 += v1;
        }
        float sm = (s0 + frac * (s1 - s0)) / (float)nch;
        if (sm > 1.0f) sm = 1.0f;
        if (sm < -1.0f) sm = -1.0f;
        ul_sing_wav_buf[i] = (int16_t)(sm * 32767.0f);
    }
    ul_sing_wav_len = out_n;
    ul_sing_wav_sr = (uint32_t)FS;
    ul_sing_wav_loaded = 1u;
    ti %= NTRK;
    ul_sing_cfg[ti].adv_mode = SING_ADV_WAV;
    trk[ti].p[P_E1] = SING_ADV_WAV;
    return (int)out_n;
#else
    (void)ti; (void)data; (void)len;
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
    ul_sing_cfg_t *cfg = &ul_sing_cfg[ti];
    ul_sing_normalize_str(txt, cfg->text, sizeof cfg->text);
    if (!cfg->text[0]) str_cpy(cfg->text, "LA LE LI LO LU", sizeof cfg->text);
    if (lang_or_neg >= 0) cfg->lang = (uint8_t)(lang_or_neg % SING_LANG_N);
    ul_sing_reparse(ti);
    ul_sing_rt[ti].cursor = 0u;
}

static void ul_sing_block_tick(uint32_t n)
{
    uint32_t ti;
    for (ti = 0u; ti < NTRK; ti++) {
        if (ul_sing_rt[ti].chord_win > n) ul_sing_rt[ti].chord_win -= n;
        else ul_sing_rt[ti].chord_win = 0u;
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
