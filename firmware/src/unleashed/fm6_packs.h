/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Optimist contributors */
/* Felucca Unleashed: 80 DX7 voice pack patches (KEYS, BASS, BELLS, PADS, 80S)
 * for Felucca's built-in FM6 engine. Appended as SLOT 41..120 (after F1..F8, OWN, B1..B32)
 * and as FM6_PRESETS[8..87], preserving Felucca 1.8.4's F1..F8 / OWN / B1..B32 indices untouched. */
#ifndef UNLEASHED_FM6_PACKS_H
#define UNLEASHED_FM6_PACKS_H

#include "eng_fm6_pk_dict.h"
#include "eng_fm6_pk_keys.h"
#include "eng_fm6_pk_bass.h"
#include "eng_fm6_pk_bells.h"
#include "eng_fm6_pk_pads.h"
#include "eng_fm6_pk_80s.h"
#include "eng_fm6_pk_fumi.h"
#include "tessera/eng_fm6_pk_zen.h"

#define FM6_PACK0 (FM6_OWN + FM6_NBANK + 1u)   /* 41 */
#define FM6_NPACK (80u + FM6_FUMI_N + FM6_ZEN_N) /* 5 packs x 16 + 21 FuMi-1 + 9 ZEN-1 = 110 (slots 41..150) */

typedef struct {
    const uint8_t *z;
    const uint16_t *at;
    const char (*n)[11];
} fm6_ul_pack_t;

static const fm6_ul_pack_t FM6_UL_PACKS[5] = {
    {FM6_PK_KEYS_Z,  FM6_PK_KEYS_AT,  FM6_PK_KEYS_N},
    {FM6_PK_BASS_Z,  FM6_PK_BASS_AT,  FM6_PK_BASS_N},
    {FM6_PK_BELLS_Z, FM6_PK_BELLS_AT, FM6_PK_BELLS_N},
    {FM6_PK_PADS_Z,  FM6_PK_PADS_AT,  FM6_PK_PADS_N},
    {FM6_PK_80S_Z,   FM6_PK_80S_AT,   FM6_PK_80S_N},
};

/* SLOT value s is an Unleashed pack slot (41..141): its 0..100 index, else -1 */
static inline int32_t fm6_pack_slot(int32_t s)
{
    return s >= (int32_t)FM6_PACK0 && s < (int32_t)(FM6_PACK0 + FM6_NPACK) ? s - (int32_t)FM6_PACK0 : -1;
}

/* Decompress pack voice k (0..109) into 128-byte DX7 VMEM record pk (118 synth bytes + 10-byte name) */
static void fm6_pack_unpack(uint32_t k, uint8_t pk[128])
{
    const uint8_t *b;
    const char *nm;
    if (k >= 80u + FM6_FUMI_N && k < FM6_NPACK) {
        memcpy(pk, FM6_PK_ZEN[k - (80u + FM6_FUMI_N)], 128u);
        return;
    }
    if (k >= 80u && k < 80u + FM6_FUMI_N) {
        uint32_t fi = k - 80u;
        b = FM6_PK_FUMI_Z + FM6_PK_FUMI_AT[fi];
        nm = FM6_PK_FUMI_N[fi];
    } else {
        const fm6_ul_pack_t *p = &FM6_UL_PACKS[(k >> 4) % 5u];
        b = p->z + p->at[k & 15u];
        nm = p->n[k & 15u];
    }
    uint32_t n = 0, t, c, l, d;
    while (n < 118u) {
        t = *b++;
        l = t >> 4;
        if (l == 15u)
            do
                l += c = *b++;
            while (c == 255u);
        for (; l && n < 118u; l--)
            pk[n++] = *b++;
        if (n >= 118u)
            break;
        d = (uint32_t)b[0] | (uint32_t)b[1] << 8;
        b += 2;
        l = (t & 15u) + 4u;
        if ((t & 15u) == 15u)
            do
                l += c = *b++;
            while (c == 255u);
        for (; l && n < 118u; l--, n++)
            pk[n] = n >= d ? pk[n - d] : FM6_PK_DICT[sizeof FM6_PK_DICT + n - d];
    }
    memcpy(pk + 118u, nm, 10u);
    if (k < 80u) {
        static const uint8_t FM6_PK_CAR[32] = {
            0x28, 0x28, 0x24, 0x24, 0x2A, 0x2A, 0x28, 0x28,
            0x28, 0x24, 0x24, 0x28, 0x28, 0x28, 0x28, 0x20,
            0x20, 0x20, 0x26, 0x34, 0x36, 0x2E, 0x36, 0x3E,
            0x3E, 0x34, 0x34, 0x29, 0x3A, 0x39, 0x3E, 0x3F
        };
        uint8_t car = FM6_PK_CAR[pk[110] & 31u];
        uint32_t op, max_ol = 0u;
        for (op = 0u; op < 6u; op++) {
            if (((car >> op) & 1u) && pk[op * 17u + 14u] > max_ol)
                max_ol = pk[op * 17u + 14u];
        }
        if (max_ol > 0u && max_ol < 96u) {
            uint32_t boost = 96u - max_ol;
            for (op = 0u; op < 6u; op++) {
                if ((car >> op) & 1u) {
                    uint8_t ol = pk[op * 17u + 14u];
                    if (ol > 0u) {
                        uint32_t nol = (uint32_t)ol + boost;
                        pk[op * 17u + 14u] = (uint8_t)(nol > 99u ? 99u : nol);
                    }
                }
            }
        }
        for (op = 0u; op < 6u; op++) {
            if (((car >> op) & 1u) && pk[op * 17u + 14u] > 0u && pk[op * 17u + 0u] < 34u)
                pk[op * 17u + 0u] = 34u;
        }
        /* PERCUSSIVE ORGAN (k==13, VMEM alg=32, fb=0): crisp 3rd-harmonic Hammond percussion click on OP4 (op=2, FC=3) */
        if (k == 13u) {
            uint8_t *perc = pk + 2u * 17u;
            perc[0] = 99u;          /* R1: instant Hammond key-click attack */
            perc[1] = 76u;          /* R2 >= 76: crisp Hammond percussion decay */
            perc[2] = 76u;          /* R3 */
            perc[4] = 99u;          /* L1 */
            perc[5] = 0u;           /* L2 = 0 */
            perc[6] = 0u;           /* L3 = 0 */
            perc[13] &= 3u;         /* KVS = 0 so percussion click fires cleanly at normal velocity */
            perc[14] = 99u;         /* OL: distinct 3rd-harmonic percussive transient */
            /* Real Hammond B3 Percussion Normal attenuation on sustaining drawbars + snappy key-on */
            for (op = 0u; op < 6u; op++) {
                if (op != 2u) {
                    if (pk[op * 17u + 0u] < 95u)
                        pk[op * 17u + 0u] = 95u;
                    if (pk[op * 17u + 14u] > 8u)
                        pk[op * 17u + 14u] = (uint8_t)(pk[op * 17u + 14u] - 8u);
                }
            }
        }
    }
}

#define FM6_PACK_NAMES \
    "K1",  "K2",  "K3",  "K4",  "K5",  "K6",  "K7",  "K8",  "K9",  "K10", "K11", "K12", "K13", "K14", "K15", "K16", \
    "BS1", "BS2", "BS3", "BS4", "BS5", "BS6", "BS7", "BS8", "BS9", "BS10","BS11","BS12","BS13","BS14","BS15","BS16", \
    "BL1", "BL2", "BL3", "BL4", "BL5", "BL6", "BL7", "BL8", "BL9", "BL10","BL11","BL12","BL13","BL14","BL15","BL16", \
    "PD1", "PD2", "PD3", "PD4", "PD5", "PD6", "PD7", "PD8", "PD9", "PD10","PD11","PD12","PD13","PD14","PD15","PD16", \
    "80-1","80-2","80-3","80-4","80-5","80-6","80-7","80-8","80-9","8010","8011","8012","8013","8014","8015","8016", \
    "JP1", "JP2", "JP3", "JP4", "JP5", "JP6", "JP7", "JP8", "JP9", "JP10","JP11","JP12","JP13","JP14","JP15","JP16", \
    "JP17","JP18","JP19","JP20","JP21", \
    "ZN1", "ZN2", "ZN3", "ZN4", "ZN5", "ZN6", "ZN7", "ZN8", "ZN9"

#define FM6_PK_P(nm, sl, mo, fx_, pt) {nm, {0, 0, 0, 0, 0, 0, 0, (int8_t)(FM6_PACK0 + (sl))}, {0, 0, 127, 0}, 0, mo, fx_, PAT(pt)}

#define FM6_PACK_PRESETS \
    /* KEYS (0..15) */ \
    FM6_PK_P("STAGE EP",   0, 0, FX(0, 40,  6, 14), 6), \
    FM6_PK_P("SUITCASE",   1, 0, FX(0, 45,  6, 14), 6), \
    FM6_PK_P("WURLITZER EDITION",   2, 0, FX(8, 25,  6, 12), 6), \
    FM6_PK_P("DYNO KEYS",  3, 0, FX(0, 45,  8, 16), 6), \
    FM6_PK_P("GLASS EP",   4, 0, FX(0, 35,  8, 18), 6), \
    FM6_PK_P("FM GRAND",   5, 0, FX(0, 15,  6, 14), 6), \
    FM6_PK_P("HONKY",      6, 0, FX(0, 20,  4, 12), 6), \
    FM6_PK_P("UPRIGHT",    7, 0, FX(0, 10,  4, 14), 6), \
    FM6_PK_P("CLAVINET",   8, 0, FX(12, 10, 4,  8), 6), \
    FM6_PK_P("HARPSICHORD", 9, 0, FX(0, 15,  6, 14), 6), \
    FM6_PK_P("TOY PIANO", 10, 0, FX(0, 10,  8, 16), 7), \
    FM6_PK_P("CELESTA",   11, 0, FX(0, 20,  8, 18), 7), \
    FM6_PK_P("TONEWHEEL",        12, 0, FX(8, 45,  0, 12), 6), \
    FM6_PK_P("PERCUSSIVE ORGAN", 13, 0, FX(8, 40,  0, 12), 6), \
    FM6_PK_P("HARMONIUM", 14, 0, FX(0, 25,  4, 14), 5), \
    FM6_PK_P("ACCORDION", 15, 0, FX(0, 25,  4, 14), 4), \
    /* BASS (16..31) */ \
    FM6_PK_P("PLUCK BASS",16, 1, FX(0,  0,  4,  6), 2), \
    FM6_PK_P("SLAP BASS", 17, 1, FX(8,  0,  4,  6), 2), \
    FM6_PK_P("FRETLESS",  18, 1, FX(0, 15,  4,  8), 2), \
    FM6_PK_P("SAW SYNTH",        19, 1, FX(8,  0,  4,  6), 2), \
    FM6_PK_P("SUB BASS",         20, 1, FX(0,  0,  0,  4), 8), \
    FM6_PK_P("SQUARE BASS",      21, 1, FX(8,  0,  4,  6), 2), \
    FM6_PK_P("DETUNE BASS", 22, 1, FX(0, 15,  4,  8), 2), \
    FM6_PK_P("ACID FM",   23, 1, FX(16, 0,  6,  6), 1), \
    FM6_PK_P("FINGERED BASS", 24, 1, FX(0,  0,  2,  6), 2), \
    FM6_PK_P("UPRIGHT BASS",25, 1, FX(0,  0,  2,  8), 2), \
    FM6_PK_P("CLAV BASS", 26, 1, FX(10, 0,  4,  6), 2), \
    FM6_PK_P("MOOG BASS", 27, 1, FX(10, 0,  4,  6), 2), \
    FM6_PK_P("WOBBLE",    28, 1, FX(12, 0,  6,  6), 1), \
    FM6_PK_P("POP BASS",  29, 1, FX(0,  0,  4,  6), 2), \
    FM6_PK_P("BOOM BASS",        30, 1, FX(0,  0,  0,  6), 8), \
    FM6_PK_P("RUBBER BASS", 31, 1, FX(0,  0,  4,  6), 2), \
    /* BELLS (32..47) */ \
    FM6_PK_P("BELL FM",   32, 0, FX(0, 15,  8, 18), 7), \
    FM6_PK_P("TUBULAR",   33, 0, FX(0, 15,  8, 18), 7), \
    FM6_PK_P("VIBES",     34, 0, FX(0, 20,  8, 16), 3), \
    FM6_PK_P("MARIMBA 2",        35, 0, FX(0,  0,  6, 14), 3), \
    FM6_PK_P("XYLOPHONE", 36, 0, FX(0,  0,  6, 14), 3), \
    FM6_PK_P("GLOCKENSPIEL",   37, 0, FX(0, 10,  8, 16), 7), \
    FM6_PK_P("KALIMBA",   38, 0, FX(0, 10,  8, 14), 3), \
    FM6_PK_P("STEEL DRUM",39, 0, FX(0, 15,  8, 14), 3), \
    FM6_PK_P("MUSIC BOX", 40, 0, FX(0, 15,  8, 16), 7), \
    FM6_PK_P("CRYSTAL",   41, 0, FX(0, 25, 10, 18), 7), \
    FM6_PK_P("CHIMES",    42, 0, FX(0, 20, 10, 18), 7), \
    FM6_PK_P("GAMELAN",   43, 0, FX(0, 15,  8, 16), 7), \
    FM6_PK_P("HANDBELLS", 44, 0, FX(0, 15,  8, 18), 7), \
    FM6_PK_P("GLASS HARP",       45, 0, FX(0, 30,  8, 18), 5), \
    FM6_PK_P("TIMPANI",          46, 0, FX(0,  0,  6, 14), 2), \
    FM6_PK_P("DULCIMER",  47, 0, FX(0, 15,  8, 14), 3), \
    /* PADS & LEADS (48..63) */ \
    FM6_PK_P("WARM PAD",         48, 0, FX(0, 55,  8, 18), 5), \
    FM6_PK_P("STRING ENSEMBLE",  49, 0, FX(0, 55,  6, 16), 5), \
    FM6_PK_P("CHOIR AAH",        50, 0, FX(0, 45,  8, 18), 5), \
    FM6_PK_P("SWEEP PAD",        51, 0, FX(0, 50,  8, 18), 5), \
    FM6_PK_P("ICE PAD",          52, 0, FX(0, 50, 10, 18), 5), \
    FM6_PK_P("SOLO SAW",  53, 1, FX(8, 15,  8, 12), 4), \
    FM6_PK_P("SYNC LEAD", 54, 1, FX(10, 15, 8, 12), 4), \
    FM6_PK_P("FM FLUTE",         55, 0, FX(0, 20,  8, 14), 4), \
    FM6_PK_P("CLARINET",  56, 0, FX(0, 15,  6, 14), 4), \
    FM6_PK_P("BRASS SECTION", 57, 0, FX(0, 25,  6, 14), 4), \
    FM6_PK_P("SYNTH BRASS",      58, 0, FX(0, 30,  6, 14), 4), \
    FM6_PK_P("TRUMPET",   59, 0, FX(0, 15,  6, 14), 4), \
    FM6_PK_P("RISER",            60, 0, FX(0, 35, 10, 18), 5), \
    FM6_PK_P("LASER ZAP", 61, 0, FX(0,  0, 10, 14), 3), \
    FM6_PK_P("FM WIND",          62, 0, FX(0, 40, 10, 18), 5), \
    FM6_PK_P("SCI-FI",           63, 0, FX(0, 30, 10, 18), 5), \
    /* 80S (64..79) */ \
    FM6_PK_P("80S EP",    64, 0, FX(0, 45,  8, 14), 6), \
    FM6_PK_P("80S BASS",  65, 1, FX(8,  0,  4,  6), 2), \
    FM6_PK_P("TUBE BELL", 66, 0, FX(0, 20,  8, 18), 7), \
    FM6_PK_P("BRASS 80S", 67, 0, FX(0, 30,  6, 14), 4), \
    FM6_PK_P("MARIMBA 80S",68, 0, FX(0, 10,  8, 14), 3), \
    FM6_PK_P("HARMONICA", 69, 0, FX(0, 20,  6, 12), 4), \
    FM6_PK_P("BREATHY FLUTE",    70, 0, FX(0, 25,  8, 16), 4), \
    FM6_PK_P("FUNK CLAV", 71, 0, FX(12, 10, 4,  8), 6), \
    FM6_PK_P("FM KOTO",   72, 0, FX(0, 15,  8, 14), 3), \
    FM6_PK_P("STRINGS 80S",      73, 0, FX(0, 55,  6, 16), 5), \
    FM6_PK_P("ANGEL VOX",        74, 0, FX(0, 50,  8, 18), 5), \
    FM6_PK_P("LEAD 80S",   75, 1, FX(8, 20,  8, 12), 4), \
    FM6_PK_P("FM STAB",   76, 0, FX(8, 25,  6, 12), 6), \
    FM6_PK_P("FRETLESS 80S",77, 1, FX(0, 15,  4,  8), 2), \
    FM6_PK_P("SMOOTH SAX",78, 0, FX(0, 20,  8, 14), 4), \
    FM6_PK_P("BRIGHT EP", 79, 0, FX(0, 45,  8, 14), 6), \
    /* FUMI / JAPANESE SHIGIN (80..100: FuMi-1 21 curated voices) */ \
    FM6_PK_P("JAPANESE KOTO",   80, 0, FX(0,  0,  6, 14), 3), \
    FM6_PK_P("JAPANESE KOTO 2", 81, 0, FX(0,  0,  6, 16), 3), \
    FM6_PK_P("KOTO PLUCK",82, 0, FX(0,  0,  6, 14), 3), \
    FM6_PK_P("KOTO RING", 83, 0, FX(0,  5,  8, 16), 3), \
    FM6_PK_P("KOTO WARM", 84, 0, FX(0,  8,  6, 14), 3), \
    FM6_PK_P("KUGO HARP",        85, 0, FX(0, 15,  8, 16), 5), \
    FM6_PK_P("JAPANESE CHIMES", 86, 0, FX(0, 15,  8, 18), 7), \
    FM6_PK_P("RIN BELL",  87, 0, FX(0, 10,  8, 18), 7), \
    FM6_PK_P("STEEL BELL",   88, 0, FX(0, 10,  8, 18), 7), \
    FM6_PK_P("ICE BELLS", 89, 0, FX(0, 20, 10, 18), 7), \
    FM6_PK_P("SHAKUHACHI",90, 0, FX(0,  0,  8, 16), 4), \
    FM6_PK_P("BAMBOO FLUTE",91, 0, FX(0,  5,  6, 14), 4), \
    FM6_PK_P("DRAGON FLUTE",92, 0, FX(0,  8,  8, 16), 4), \
    FM6_PK_P("SHO REED",  93, 0, FX(0, 20,  6, 16), 5), \
    FM6_PK_P("KOKYU BOW", 94, 0, FX(0, 15,  8, 16), 4), \
    FM6_PK_P("JAPANESE CLARINET",95, 0, FX(0, 10,  6, 14), 4), \
    FM6_PK_P("JAPANESE STRINGS",96, 0, FX(0, 45,  6, 16), 5), \
    FM6_PK_P("FAIRYTALE", 97, 0, FX(0, 40,  8, 18), 5), \
    FM6_PK_P("JAPANESE TAIKO",  98, 0, FX(0,  0,  4, 14), 2), \
    FM6_PK_P("HYOSHIGI",  99, 0, FX(0,  0,  6, 12), 2), \
    FM6_PK_P("MOKUGYO",  100, 0, FX(0,  0,  4, 12), 2), \
    /* ZEN-1 (101..109: 9 ZEN-1 original ambient/organic voices ported via Tessera) */ \
    FM6_PK_P("SOFT PAD", 101, 0, FX(0, 50,  8, 18), 5), \
    FM6_PK_P("SOFT SWELL",102,0, FX(0, 45,  8, 18), 5), \
    FM6_PK_P("DEEP PAD", 103, 0, FX(0, 55,  8, 18), 5), \
    FM6_PK_P("DROP",     104, 0, FX(0,  0,  8, 16), 3), \
    FM6_PK_P("MALLET",   105, 0, FX(0,  0,  6, 14), 3), \
    FM6_PK_P("ZEN BELL", 106, 0, FX(0, 25,  8, 18), 7), \
    FM6_PK_P("RIN",      107, 0, FX(0, 10,  8, 18), 7), \
    FM6_PK_P("BAMBOO",   108, 0, FX(0,  0,  6, 14), 3), \
    FM6_PK_P("FURIN",    109, 0, FX(0, 20,  8, 18), 7)

#endif /* UNLEASHED_FM6_PACKS_H */
