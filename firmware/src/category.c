/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Sound categories (1.2, Discussion #90): every sound in the PRESETS list belongs to one, so KNOB 4 (LIST) can show
 * only the basses, the pads, .. (ui.c list_mode). Factory presets: a static table here (a letter per preset, in the
 * engine's preset order); user presets: a byte of their record (upreset.c up_cat, set on the NAME screen when saving
 * or renaming, ui_name.c). Included by ui.c and upreset.c (the host build of the user presets needs the numbers only).
 * The numbers are stored (a user preset's record, the editor's UP_LIST / UP_GET / UP_PUT): append-only. CAT_NONE is a
 * record of before (or the editor's without one): its category follows from its engine (cat_of_engine) */
#ifndef FELUCCA_CATEGORY
#define FELUCCA_CATEGORY 1
#if FELUCCA_UNLEASHED
enum { CAT_NONE, CAT_BASS, CAT_LEAD, CAT_PAD, CAT_PLUCK, CAT_KEYS, CAT_DRUM, CAT_FX, CAT_OTHER, CAT_INIT, CAT_N };
static const char *const CAT_NAME[CAT_N] = {"-", "BASS", "LEAD", "PAD", "PLUCK", "KEYS", "DRUM", "FX", "OTHER", "INIT"};
static uint32_t cat_of_engine(uint32_t e) {
    return (e == 10u || e == 13u || e == 34u || e == 40u) ? CAT_DRUM : CAT_OTHER;
}
#else
enum { CAT_NONE, CAT_BASS, CAT_LEAD, CAT_PAD, CAT_PLUCK, CAT_KEYS, CAT_DRUM, CAT_FX, CAT_OTHER, CAT_N };
static const char *const CAT_NAME[CAT_N] = {"-", "BASS", "LEAD", "PAD", "PLUCK", "KEYS", "DRUM", "FX", "OTHER"};
/* the category a sound without one is listed under: a kit (DRUM, SLICE: engines 10, 13) DRUM, any other OTHER */
static uint32_t cat_of_engine(uint32_t e) { return e == 10u || e == 13u ? CAT_DRUM : CAT_OTHER; }
#endif

/* Rich 20-category taxonomy (v2.50): preserves 0..9 == CAT_* indices for 1:1 legacy compatibility */
enum {
    CAT2_NONE = 0,
    CAT2_BASS,
    CAT2_LEAD,
    CAT2_PAD,
    CAT2_PLUCK,
    CAT2_KEYS,
    CAT2_DRUM,
    CAT2_FX,
    CAT2_OTHER,
    CAT2_INIT,
    CAT2_BRASS,
    CAT2_CHORD,
    CAT2_POLY,
    CAT2_SEQ,
    CAT2_MPE,
    CAT2_PERC,
    CAT2_SPLIT,
    CAT2_VOCAL,
    CAT2_WIND,
    CAT2_STRING,
    CAT2_ORGAN,
    CAT2_N
};
static const char *const CAT2_NAME[CAT2_N] = {
    "-", "BASS", "LEAD", "PAD", "PLUCK", "KEYS", "DRUM", "FX", "OTHER", "INIT",
    "BRASS", "CHORD", "POLY", "SEQ", "MPE", "PERC", "SPLIT", "VOCAL", "WIND", "STRING", "ORGAN"
};
_Static_assert(sizeof(CAT2_NAME) / sizeof(CAT2_NAME[0]) == CAT2_N, "CAT2_NAME matches CAT2_N");

static uint32_t cat2_to_legacy(uint32_t c2)
{
    switch (c2) {
    case CAT2_NONE:   return CAT_NONE;
    case CAT2_BASS:   return CAT_BASS;
    case CAT2_LEAD:   return CAT_LEAD;
    case CAT2_PAD:    return CAT_PAD;
    case CAT2_PLUCK:  return CAT_PLUCK;
    case CAT2_KEYS:   return CAT_KEYS;
    case CAT2_DRUM:   return CAT_DRUM;
    case CAT2_FX:     return CAT_FX;
    case CAT2_OTHER:  return CAT_OTHER;
#if FELUCCA_UNLEASHED
    case CAT2_INIT:   return CAT_INIT;
#else
    case CAT2_INIT:   return CAT_OTHER;
#endif
    case CAT2_BRASS:  return CAT_LEAD;
    case CAT2_CHORD:  return CAT_PAD;
    case CAT2_POLY:   return CAT_PAD;
    case CAT2_SEQ:    return CAT_LEAD;
    case CAT2_MPE:    return CAT_OTHER;
    case CAT2_PERC:   return CAT_DRUM;
    case CAT2_SPLIT:  return CAT_OTHER;
    case CAT2_VOCAL:  return CAT_PAD;
    case CAT2_WIND:   return CAT_LEAD;
    case CAT2_STRING: return CAT_PAD;
    case CAT2_ORGAN:  return CAT_KEYS;
    default:          return CAT_OTHER;
    }
}

static uint32_t cat2_from_legacy(uint32_t c1)
{
    return c1 < CAT_N ? c1 : CAT2_OTHER;
}

static char cat2_tolower(char c)
{
    return (c >= 'A' && c <= 'Z') ? (char)(c + ('a' - 'A')) : c;
}

static int cat2_ci_eq(const char *a, const char *b)
{
    uint32_t i = 0;
    if (!a || !b) return 0;
    while (a[i] && b[i]) {
        if (cat2_tolower(a[i]) != cat2_tolower(b[i]))
            return 0;
        i++;
    }
    return a[i] == 0 && b[i] == 0;
}

static int cat2_ci_has(const char *hay, const char *ndl)
{
    uint32_t i, j;
    if (!hay || !ndl || !ndl[0]) return 0;
    for (i = 0; hay[i]; i++) {
        for (j = 0; ndl[j] && hay[i + j]; j++) {
            if (cat2_tolower(hay[i + j]) != cat2_tolower(ndl[j]))
                break;
        }
        if (ndl[j] == 0)
            return 1;
    }
    return 0;
}

static uint32_t cat2_of_name(const char *s)
{
    char tok[32];
    uint32_t n = 0;
    if (!s) return CAT2_NONE;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    while (s[n] && n + 1u < sizeof(tok)) {
        tok[n] = s[n];
        n++;
    }
    while (n > 0u && (tok[n - 1u] == ' ' || tok[n - 1u] == '\t' || tok[n - 1u] == '\r' || tok[n - 1u] == '\n'))
        n--;
    tok[n] = 0;
    if (!tok[0] || (tok[0] == '-' && tok[1] == 0)) return CAT2_NONE;

    if (cat2_ci_eq(tok, "BASS") || cat2_ci_eq(tok, "BASSES")) return CAT2_BASS;
    if (cat2_ci_eq(tok, "BRASS")) return CAT2_BRASS;
    if (cat2_ci_eq(tok, "CHORD") || cat2_ci_eq(tok, "CHORDS")) return CAT2_CHORD;
    if (cat2_ci_eq(tok, "DRUM") || cat2_ci_eq(tok, "DRUMS") || cat2_ci_eq(tok, "KIT") || cat2_ci_eq(tok, "KITS")) return CAT2_DRUM;
    if (cat2_ci_eq(tok, "FX") || cat2_ci_eq(tok, "SFX") || cat2_ci_eq(tok, "EFFECT") || cat2_ci_eq(tok, "EFFECTS")) return CAT2_FX;
    if (cat2_ci_eq(tok, "KEY") || cat2_ci_eq(tok, "KEYS") || cat2_ci_eq(tok, "KEYBOARD") || cat2_ci_eq(tok, "KEYBOARDS") || cat2_ci_eq(tok, "PIANO")) return CAT2_KEYS;
    if (cat2_ci_eq(tok, "LEAD") || cat2_ci_eq(tok, "LEADS")) return CAT2_LEAD;
    if (cat2_ci_eq(tok, "MPE")) return CAT2_MPE;
    if (cat2_ci_eq(tok, "ORGAN") || cat2_ci_eq(tok, "ORGANS")) return CAT2_ORGAN;
    if (cat2_ci_eq(tok, "PAD") || cat2_ci_eq(tok, "PADS")) return CAT2_PAD;
    if (cat2_ci_eq(tok, "PERC") || cat2_ci_eq(tok, "PERCUSSION")) return CAT2_PERC;
    if (cat2_ci_eq(tok, "PLUCK") || cat2_ci_eq(tok, "PLUCKS")) return CAT2_PLUCK;
    if (cat2_ci_eq(tok, "POLY") || cat2_ci_eq(tok, "POLYSYNTH")) return CAT2_POLY;
    if (cat2_ci_eq(tok, "SEQ") || cat2_ci_eq(tok, "SEQUENCE") || cat2_ci_eq(tok, "SEQUENCES") || cat2_ci_eq(tok, "ARP")) return CAT2_SEQ;
    if (cat2_ci_eq(tok, "SPLIT") || cat2_ci_eq(tok, "SPLITS")) return CAT2_SPLIT;
    if (cat2_ci_eq(tok, "STRING") || cat2_ci_eq(tok, "STRINGS")) return CAT2_STRING;
    if (cat2_ci_eq(tok, "VOCAL") || cat2_ci_eq(tok, "VOCALS") || cat2_ci_eq(tok, "VOCODER") || cat2_ci_eq(tok, "VOX") || cat2_ci_eq(tok, "VOICE")) return CAT2_VOCAL;
    if (cat2_ci_eq(tok, "WIND") || cat2_ci_eq(tok, "WINDS") || cat2_ci_eq(tok, "WOODWIND") || cat2_ci_eq(tok, "FLUTE")) return CAT2_WIND;
    if (cat2_ci_eq(tok, "INIT")) return CAT2_INIT;
    if (cat2_ci_eq(tok, "OTHER") || cat2_ci_eq(tok, "MISC")) return CAT2_OTHER;

    if (cat2_ci_has(tok, "VOCOD") || cat2_ci_has(tok, "VOCAL") || cat2_ci_has(tok, "CHOIR")) return CAT2_VOCAL;
    if (cat2_ci_has(tok, "PERC")) return CAT2_PERC;
    if (cat2_ci_has(tok, "BRASS")) return CAT2_BRASS;
    if (cat2_ci_has(tok, "CHORD")) return CAT2_CHORD;
    if (cat2_ci_has(tok, "ORGAN")) return CAT2_ORGAN;
    if (cat2_ci_has(tok, "STRING")) return CAT2_STRING;
    if (cat2_ci_has(tok, "WIND") || cat2_ci_has(tok, "FLUTE")) return CAT2_WIND;
    if (cat2_ci_has(tok, "POLYSYNTH")) return CAT2_POLY;
    if (cat2_ci_has(tok, "SEQUEN") || cat2_ci_has(tok, "ARP")) return CAT2_SEQ;
    if (cat2_ci_has(tok, "SPLIT")) return CAT2_SPLIT;
    if (cat2_ci_has(tok, "MPE")) return CAT2_MPE;
    if (cat2_ci_has(tok, "PLUCK")) return CAT2_PLUCK;
    if (cat2_ci_has(tok, "BASS")) return CAT2_BASS;
    if (cat2_ci_has(tok, "LEAD")) return CAT2_LEAD;
    if (cat2_ci_has(tok, "PAD")) return CAT2_PAD;
    if (cat2_ci_has(tok, "KEY") || cat2_ci_has(tok, "PIANO")) return CAT2_KEYS;
    if (cat2_ci_has(tok, "DRUM")) return CAT2_DRUM;
    if (cat2_ci_has(tok, "FX")) return CAT2_FX;
    return CAT2_NONE;
}

#ifndef UP_HOST
/* the factory presets' categories: per engine number (engines.c ENGINES[]), a letter per preset in its order (B BASS,
 * L LEAD, P PAD, U PLUCK, K KEYS, D DRUM, F FX, O OTHER); a preset past its string (DIGITAL's, FELUCCA_FM4 builds
 * only; SAMPLE's retired PERC, past SMP_NPRESETS): its engine's (cat_of_engine). tests/ui_test.c checks every string
 * against its engine's preset count. A preset's category is a hint for browsing: nothing else reads it */
static const char *const PRESET_CAT[] = {
#if FELUCCA_UNLEASHED
    "LPBPBKLBULLP"
    "LLLLLLLL"
    "BBBBBBBB"
    "PPPPPPP"
    "LLKKKKK"
    "UUUUUU",                    /* 0 ANALOG: 12 stock + 36 Lote 3C (48 total) */
#else
    "LPBPBKLBULLP",              /* 0 ANALOG: SAW LEAD, SOFT PAD, SQR BASS, PWM STR, ACID, SINE KEY, RAVE, SUB BASS,
                                  * PLUCK, BRASS, WIND, STRINGS */
#endif
    "",                          /* 1 DIGITAL (retired) */
    "LKPLUU",                    /* 2 PHASE: BRASS, ORGAN, STRING, RESO, BELL, WIRE */
#if FELUCCA_UNLEASHED
    "LBLLL"
    "LBLLKBLPKPLFFBP",           /* 3 LOFI: 5 stock + 15 chiptune/lofi expansion (20 total) */
#else
    "LBLLL",                     /* 3 LOFI: PULSE LD, WAVE BASS, ARP 8BIT, WAVE LEAD, STEP LEAD */
#endif
#if FELUCCA_UNLEASHED
    "KKLLKBKKPFKB",              /* 4 SAMPLE: PIANO, (alias), FLUTE, SAX, (PERC alias), UP BASS, VIBES, HORN STAB,
                                  * STRING STB, SCRATCH, DUSTY PNO, DEEP BASS */
#else
    "KKLL",                      /* 4 SAMPLE: PIANO, (PIANO: the retired TRANH's alias), FLUTE, SAX */
#endif
#if FELUCCA_UNLEASHED
    "PLBF"                       /* 5 VOICE (4 + 28 Stallion + 6 Lote B = 38) */
    "PPPPPPPPPPPPPPPPPPPLLLLLLLLLPPPPFF",
#else
    "PLBF",                      /* 5 VOICE: CHOIR AAH, VOX LEAD, WOW BASS, WHISPER */
#endif
    "BLLUP",                     /* 6 TRIO: FAT BASS, ARP LEAD, SYNC LEAD, RING BELL, CHIP CHOIR */
#if FELUCCA_UNLEASHED
    "KKKKKKKKKKKKKKKKKKKKBKKKKKKKKKKK"
    "KKKKKKKKKKKKKKKKKKBK",      /* 7 WHEEL: 32 OrganWave + 20 setBfree drawbars (52 total) */
#else
    "KKKKK",                     /* 7 WHEEL: the organs */
#endif
#if FELUCCA_UNLEASHED
    "PFPP"                       /* 8 GRAIN (4 + 30 Stallion = 34) */
    "PPPPPPPKLPPPKPPPPPPPPKLPPPPPPL",
    "UUUPUDDPU"                  /* 9 PHYS (9 + 31 Stallion = 40) */
    "UUUUUUUKKKKKPUBBLLPPPPPPPPBBLLU",
#else
    "PFPP",                      /* 8 GRAIN: CLOUD PAD, GLITCH, FROZEN, SHIMMER */
    "UUUPUDDPU",                 /* 9 PHYS: BELL TREE, MARIMBA, PLUCK, BOWED METAL, KALIMBA, HAND DRUM, TOMS, DRONE
                                  * STRING, HARP */
#endif
#if FELUCCA_UNLEASHED
    "DDDDDDDDDDDDDDDDDDDDDDDDDDDDDDD", /* 10 DRUM: 29 + 2 v5.34 kits (31 total) */
#else
    "DDDD",                      /* 10 DRUM: DRUM KIT; 1.5.6: DEEP KIT, TIGHT KIT, PERC KIT */
#endif
#if FELUCCA_UNLEASHED
    "FFFFPFFPFFFPPUFD",          /* 11 NOISE: 4 stock + 12 expanded (16 total) */
#else
    "FFFF",                      /* 11 NOISE: WIND, RAIN, ARCADE, METAL */
#endif
#if FELUCCA_UNLEASHED
    "KUBLPUKU"                   /* 12 FM6: 8 stock + 80 pack + 21 FuMi-1 + 9 ZEN-1 (118 total) */
    "KKKKKKKKKKKKKKKK"
    "BBBBBBBBBBBBBBBB"
    "UUUUUUUUUUUUUUDU"
    "PPPPPLLLLLLLFFFF"
    "KBULULLKUPPLLBKK"
    "UUUUUUUUUULLLLLLPPDDD"
    "PPPFUUUUU",
#else
    "KUBLPUKU",                  /* 12 FM6: TINE EP, BELL, FM BASS, BRASS, PAD, MARIMBA, ORGAN, PLUCK */
#endif
#if FELUCCA_UNLEASHED
    "DDDDDDDDDDKKKKPB",          /* 13 SLICE (16 presets on BREAK & PIANO ROM) */
#else
    "DD",                        /* 13 SLICE: CHOP, STUTTER */
#endif
    "LLBBKKPD",                  /* 14 ADPCM: SQUARE LEAD, PULSE LEAD, SAW BASS, SUB BASS, SOFT SINE, ORGAN, ECHO PAD,
                                  * NOISE HAT */
#if FELUCCA_UNLEASHED
    "LPBLUKKUBP"                 /* 15 VPS (10 + 22 Stallion = 32) */
    "LLLLBBBBKKKLLPPPPPPUUU",
    "PPPPPPPPPPUPPPPP"           /* 16 STRINGS (16 + 19 Stallion = 35) */
    "PPPPPPPPPPPPPPPPPLL",
    "LLPULLBPULPLFBLP"           /* 17 WSEQ (16 + 13 Stallion = 29) */
    "LLLLLUKBBPPPP",
    "KPPPUFBLKFKPPP"             /* 18 CS80: 14 + 2 UL + 22 expression expansion (36 total) */
    "LLLLLPPPPPPPLLLLLKUUKU",
    "PPPPPPPPPPPPPPPUPFFP",      /* 19 DRONE (9 + 11 Caravel CELL = 20) */
    "LPKULLP",                   /* 20 SUPER (7) */
    "PPUBLPLFKU"                 /* 21 TERRAIN (10 + 25 Stallion = 35) */
    "PPPPPPPPBBBLLLLKKKKUULLLK",
    "PPLKPUBLKPFKLPLP"           /* 22 VECTOR (16 + 25 Stallion = 41) */
    "PPPPPPPPKKLLLBBBBLLLKUPPL",
    "LBLLUDPBBBLLPKLLULPLUBDFLL",/* 23 SID (26) */
    "OLPLUBPKBFLKPP",            /* 24 PROPHET (12 + 2 UL, 0=INIT) */
    "BLUKPULPLFFF"
    "LUPKLBPF",                  /* 25 PL:LIT (20 presets) */
    "OPPLBLPKPP"                 /* 26 JUNO: 10 + 30 kr106/junox + 4 JP-8/JX-8P (44 total) */
    "PPBBLPLBKKLPLBUKPLFPLLUPKFKBPU"
    "LPKB",
    "OBLULPPKLKFU"               /* 27 CZ: 12 + 28 PD classics (40 total) */
    "BPKLPUUKBULPLKBKPLUPBUUFLLKU",
    "BBBB"                       /* 28 ACID (4 + 26 Stallion = 30) */
    "BBBBBBBBBBBBBBBBBBBBBBBBBB",
    "LPPPBBULPBPPL"              /* 29 WAVE (13 + 22 Stallion = 35) */
    "PPPPLKUKKKKKKBBBLLLLLL",
    "PPPPPPPF",                  /* 30 STRETCH (8) */
    "KUBPKB"                     /* 31 TONE: 6 + 14 additive tone-bar/bell expansion (20 total) */
    "KUUKBPKKUBLPBU",
    "OLLLLLLLPPPPPPPPKKKUUUUKBBBBFFFP"
    "LFKFPPLLLKKLLLPPPPKKBBUF",  /* 32 P5 REV4 (32 + 6 + 18 = 56) */
    "KUUPKFKFLPKPLUBP",          /* 33 ADDTV (16) */
    "DDDDDDDDDDDDDDDDDDDDDDDD",  /* 34 DRUM-X (24: +1 v5.34 kit) */
    "LLPKPLBKUUKKPPPPULFFFDDDPPL"
    "LLBKKUULBPFPPLF"
    "LUUPDLPKKPBBULKLUPKPLL",    /* 35 PLAITS (42 + 22 MiniFreak/World = 64 total) */
    "UUUUUUPPPLLUPUPFPPUUUUUUUK"
    "KUPUBUPP"
    "LLLUDUUUULPBKFPKLP",        /* 36 ELEM (34 + 18 MiniFreak/World = 52 total) */
    "UUUPUUUBPUPPPPUUUK"
    "UPLULFBKU"
    "UUUFPUKUUDPPPFKBKUPLP",     /* 37 RINGS (27 + 21 MiniFreak/World = 48 total) */
    "LPLLFBPPLKKLUPPLUDPPPUPFLP"
    "LLBBLKUUPP"
    "LBBLKPUPBLLKKLLFFFDD",      /* 38 MACRO/BRAIDS (36 + 20 MiniFreak = 56 total) */
    "PPKFUUUPPFPFPPUPPP"
    "PPLPKFUP"
    "PPKLFUKUPLPLBBPUFP",        /* 39 BEADS (26 + 18 MiniFreak = 44 total) */
    "DDDDDDDD",                    /* 40 HEX (8) */
    "LPPBPLPKPL"                 /* 41 SEM (10 + 16 SVF analog = 26 total) */
    "LPBBFUPPLPBULBLK",
    "BBBBBBULBB"                 /* 42 HADES (10 + 16 acid/drive = 26 total) */
    "BBBBBBBLLBBBUBBL",
    "PPPPPPPPPPPPPP",              /* 43 ENSEMB (14) */
    "OPLLPLLPPPKPPPPLLKKPLPBLLLBBBUUUPPL", /* 44 RODEO (32 + 2 UL + 1 SX, 0=INIT) */
    "OLLLPPPLPPPLLLLLLBBBBBBPLPPKKPUPP"
    "PLPKBLPLUB",                /* 45 MARE (32 + 1 SX + 10 Matriarch/Memorymoog = 43) */
    "OKKKKKKKKBBBBBBLLPLPPPPPKUUKLLLLPPK", /* 46 FMX (32 + 2 UL + 1 SX, 0=INIT) */
    "OPPBLKKBBPPPUKLBLPLBLUKLBLPPBLPL",   /* 47 HYBRID (32, 0=INIT) */
    /* 48 P600 (Guru-600): 1-100 Prophet-600 factory, 101-200 2022 collection, 201-255 Guru-600 */
    "KLPPFLLLPFKLPKKLKLKKKLPKUULBPFKLPLKULBFLKLPLKLPLUFKLPPUUKBUFKLBFFFLBKUKLLKUPLLUFKKPFULPLFFKBUKPFLLFF"
    "KKKKKKKKKKPPPPPPPPPPLLLLLLPLLLLLLLLLLLLLBBBBBBBBBBLKLKLFKKLLFFPFFFFFFFUUUUUUUUUUUUUUUUUUUUPPPPPPPPPP"
    "BBBBBUUFFKLLLLLLLPPPFUUUPPPPBUUULFFFFFFPPLBUFFUFPPLLUPB",
    "OBBLPUBULULPPLLKPPP",            /* 49 DWAVE (16 + 2 UL + 1 SX, 0=INIT) */
    "OPPPPUKPBBPUKPPPPP"         /* 50 GRNSM (24 + 16 = 40 total) */
    "PPPPFP"
    "PKPLLPKBBFUPPLFP",
    "OLPPPUUUPPPPUKUUUPPPUPPUPP"
    "LLBLPLLLLLLLLL"
    "LLLLLKLBBLPUUUUUUUUUUUUUKKKLLL", /* 51 PHYS 2 (70 presets, 0=INIT) */
    "OPPPPKLLPLBPPKPPLPPPKPPLPPLPPPBLPPPFF", /* 52 VOX PRO (26 + 11 Lote B = 37, 0=INIT) */
    "OBLPUKBLLBPUKPLPPPUBKBFPPLPP"
    "LLLLLLLLLLLLBBBBBBBBBBBBPPPPPPPPPPPPUUUUUUUUUUUUPPPPPPPPPPPPKKKKKKKKPPPPPPPPPPPPPFFFPPPLLLDD"
    "LPLU",                       /* 53 SURGE (24 + 4 SX + 92 Surge Factory + 4 JP-8 = 124) */
    "OPPPPOOPPPPPPPFF"
    "PPPPPPPPPPP",                   /* 54 VOX SING / LYRIC-VOX (27: +3 v5.33) */
    "OPLPKPBUKKPB"
    "KKBBBUULLUPP"
    "OBKULPKUPLLPPPLP"
    "BKLPKLUBBKULPLPF"
    "PLPPBBBBLLLLKKKKPPPPLBUFLUUUPUKL"
    "FFPF",                       /* 55 HYPER8 (92 presets: +1 v5.34 scratch) */
    "OBBBBBLLLLPPPPKKUUFBLBKB"
    "BKLPFLBPBPKU"
    "LPLBLKBLBBLLPPPLUKBLLPPKLUPB", /* 56 VA PRO (64 presets: 24 + 12 Tri-VCO + 6 Super/Trio + 22 Moog/JP-8) */
    "PUBLKFPLUBKFPLUBKFPLUBKF"
    "PFPLUKUBKLBF"
    "LUBKBKLFPUFP"
    "PFPUPFKPUBFKLKBLBFPPPKBLLUUKLUPK"
    "BFP",                        /* 57 SEEDS (83 presets: 48 + 32 Iridium/World + 3 Cosmic) */
    "KKKKKKKKKKKKKKKUUUUUUUUK",  /* 58 FRODHES (24 presets) */
    "BBBBBBBBBBBBBBBBBBBBLBLB"
    "BBBBBBBBBBBBBBBBBBBBBBBBBB",/* 59 BS-MONO (50: +2 v5.34 slap/clank) */
    "PPPPPFPPPFBPPKPFKPPBUFPPPBF", /* 60 GRIMM (27 presets) */
    "KLPLFPUBKPLUPBBFLUKLFBLP"
    "BBBBBBBBPPPPPPPPKUKKUKUKLLLLLLLLPPKKFFPP"
    "LLUUUPULBBBPPPLKUBLBLPPKKKLKPUFP"
    "PBF",                        /* 61 VITALIS (99 presets: 64 + 32 Ext + 3 Cosmic) */
    "FLFLFUFKFBFPFBFLFLFFKFLFBFPFKFUF"
    "FPFPFFFPFFPFFKUFUFLLLLLLLPPPPPPPFUF"
    "LFFFBLFFFBFPBPFLPPP",       /* 62 FAUNA (86 presets) */
    "KLPLBUPFKLUBPFOKBLPFKFFFKFKKBKFFFF", /* 63 USER DSP (22 C/DSL + 12 Faust/PD WASM, v5.38) */
    "PFFUFFFPDPPUFFFPDPLFPDLPFFFF"
    "FFPFFFLDUFPPPFFPBDUP"
    "PFFPBFPFFPFPFPFB",           /* 64 NOISE PRO (64 presets) */
    "PPPPKLFUPPKBPLKUPPKPFUBP"
    "PPPPBBBLKFPBLFFK",          /* 65 PULSAR (40 presets) */
    "KLPBFPKLPBFPKLPBFPUKKPLB",  /* 66 SCANNED (24 presets) */
    "KKLPBFPKUPBFPKLPBFPUKLLB",  /* 67 NEURAL (24 presets) */
    "KLLPBPFKUPBFPKLPBFPUKLLBPFPFFUBP", /* 68 MOSAIC (32 presets) */
    "PKLPBFUPPKBPLKLPBFUPPLKBFB", /* 69 ATTRACTOR (26 presets) */
    "KLPUBPFKKLUPBFOKLPBFPUKB",  /* 70 SPECTRA (24 presets) */
    "UBDKLPFDBUBPKULKULDKPFKP",  /* 71 TZFM-LPG (24 presets) */
    "LLLLLBLLLLLLBBLLLLLBLLLLLBPP"
    "LLLLFLLLBBPLL",               /* 72 WIND-BOW (41 presets: +1 v5.34 sax) */
    "FFPFFPBPFFPLFFPUFUKPFBPFFUPPFBPK"
    "FFFFBPPFPKFF",                     /* 73 TEXTURA (44 presets) */
    "LLLLLBLBLLLBLLLLPPBLLPLLLB"
    "LLLPLLBLL",                        /* 74 BRASS-LIP (35 presets: +1 v5.34 stab) */
    "BLFXKBSPBKBPDPLLBKPBLPOPLKVPOBSLBPLOVV", /* 75 SUBHARM (38 presets, v5.38) */
    "LLPBLKKLFLUFFLOBKLPKDUBLKO",       /* 76 GENDYN (26 presets) */
    "KLKLOKLKLBPBDUULOPKULLBDLK",       /* 77 CHEBYSHEV (26 presets) */
    "PPFUFKULFLOKPUPFPBLKLFPKPU",       /* 78 GLISSON (26 presets) */
    "OOFOOLDLFOPDFLOOFBFBPKLKBF"
    "OPOP",                             /* 79 LPC-BEND (30 presets) */
    "LLBFLFPKLBKPDLKFBULBFPKFPL",       /* 80 BYTEBEAT (26 presets) */
    "POKFLFOOPLUKKBLPBUFLPLPOKPFOBPFPF", /* 81 PHASE-VOC (33 presets) */
    "FDDDKFDKKFPDDKBPKUFDPDBKDPDDDDDDDD"
    "PFDDKDDDDD",                       /* 82 PLATE-2D (44 presets) */
    "KPBULBOKDLUKFPLKLBLKLPULDO",       /* 83 WAVELET (26 presets) */
    "LLKDUULOBLFKLLOPBLBULPUBKKPFFDOB", /* 84 RAVE-AI (32 presets) */
    "PLPPPLPKLUPLPLKUPPLPLPLPFPFKBLUP", /* 85 TAPE-TRON (32 presets) */
    "DKKDDBPPFPFFPDUBUKDDLLBKBDUKLUPF"
    "FFFFF",                            /* 86 COLLIDE-NL (37 presets: +5 STK-SLP) */
    "PFFOPFFFBBBBOOOOKKKKUUUULLLLPPPP"
    "FFFPFPFP",                         /* 87 SWARM-3D (40 presets) */
    "KPPKLPPLPKUBDKPKLFLPKLFO",         /* 88 MODULAR-X (24 presets) */
    "KKKKKKKKKKKKKKKKKKKKKKKK",         /* 89 PIANO-PM (24 presets) */
    "KPUBPPPPPLPPBPPPKPKPPPPP"
    "UUPUUUU",                          /* 90 ADDITIVE-64 (31 presets: +3 inharmonic + 4 v5.32) */
    "OPPPOPPKUPPPPOBFPPOOPBPO",         /* 91 WASSERSTEIN (24 presets) */
    "DDDDDFDKDDDDDDDDDDKDFDDK",         /* 92 PHISEM (24 presets) */
    "KKDFPBPOFOKPLPBLPFPKKUPO",         /* 93 ITER-MOD (24 presets) */
    "PFOPPBPOOPKDFPOPLBPPOOPP",         /* 94 QUANTUM (24 presets) */
    "PPDKPDFKPUKDKDKBKPDKPPFDUU",       /* 95 PORT-HAM (26 presets) */
    "OPPPPBKOPPPOPOPKOPKBPKPK",         /* 96 MORPHO-RD (24 presets) */
#endif
};
#if FELUCCA_UNLEASHED
_Static_assert(sizeof(PRESET_CAT) / sizeof(PRESET_CAT[0]) == NENGINES, "PRESET_CAT matches NENGINES");
_Static_assert(sizeof("PPPPKLFUPPKBPLKUPPKPFUBPPPPPBBBLKFPBLFFK") - 1u == 40u, "PULSAR category string == 40 presets");
_Static_assert(sizeof("KLPBFPKLPBFPKLPBFPUKKPLB") - 1u == 24u, "SCANNED category string == 24 presets");
_Static_assert(sizeof("KKLPBFPKUPBFPKLPBFPUKLLB") - 1u == 24u, "NEURAL category string == 24 presets");
_Static_assert(sizeof("KLLPBPFKUPBFPKLPBFPUKLLBPFPFFUBP") - 1u == 32u, "MOSAIC category string == 32 presets");
_Static_assert(sizeof("PKLPBFUPPKBPLKLPBFUPPLKBFB") - 1u == 26u, "ATTRACTOR category string == 26 presets");
_Static_assert(sizeof("KLPUBPFKKLUPBFOKLPBFPUKB") - 1u == 24u, "SPECTRA category string == 24 presets");
_Static_assert(sizeof("UBDKLPFDBUBPKULKULDKPFKP") - 1u == 24u, "TZFM-LPG category string == 24 presets");
_Static_assert(sizeof("LLLLLBLLLLLLBBLLLLLBLLLLLBPP"
                      "LLLLFLLLBBPLL") - 1u == 41u, "WIND-BOW category string == 41 presets");
_Static_assert(sizeof("FFPFFPBPFFPLFFPUFUKPFBPFFUPPFBPK"
                      "FFFFBPPFPKFF") - 1u == 44u, "TEXTURA category string == 44 presets");
_Static_assert(sizeof("LLLLLBLBLLLBLLLLPPBLLPLLLB"
                      "LLLPLLBLL") - 1u == 35u, "BRASS-LIP category string == 35 presets");
_Static_assert(sizeof("BLFXKBSPBKBPDPLLBKPBLPOPLKVPOBSLBPLOVV") - 1u == 38u, "SUBHARM category string == 38 presets");
_Static_assert(sizeof("LLPBLKKLFLUFFLOBKLPKDUBLKO") - 1u == 26u, "GENDYN category string == 26 presets");
_Static_assert(sizeof("KLKLOKLKLBPBDUULOPKULLBDLK") - 1u == 26u, "CHEBYSHEV category string == 26 presets");
_Static_assert(sizeof("PPFUFKULFLOKPUPFPBLKLFPKPU") - 1u == 26u, "GLISSON category string == 26 presets");
_Static_assert(sizeof("OOFOOLDLFOPDFLOOFBFBPKLKBF"
                      "OPOP") - 1u == 30u, "LPC-BEND category string == 30 presets");
_Static_assert(sizeof("LLBFLFPKLBKPDLKFBULBFPKFPL") - 1u == 26u, "BYTEBEAT category string == 26 presets");
_Static_assert(sizeof("POKFLFOOPLUKKBLPBUFLPLPOKPFOBPFPF") - 1u == 33u, "PHASE-VOC category string == 33 presets");
_Static_assert(sizeof("OLPPPUUUPPPPUKUUUPPPUPPUPPLLBLPLLLLLLLLLLLLLLKLBBLPUUUUUUUUUUUUUKKKLLL") - 1u == 70u, "PHYS 2 category string == 70 presets");
_Static_assert(sizeof("FDDDKFDKKFPDDKBPKUFDPDBKDPDDDDDDDDPFDDKDDDDD") - 1u == 44u, "PLATE-2D category string == 44 presets");
_Static_assert(sizeof("KPBULBOKDLUKFPLKLBLKLPULDO") - 1u == 26u, "WAVELET category string == 26 presets");
_Static_assert(sizeof("LLKDUULOBLFKLLOPBLBULPUBKKPFFDOB") - 1u == 32u, "RAVE-AI category string == 32 presets");
_Static_assert(sizeof("PLPPPLPKLUPLPLKUPPLPLPLPFPFKBLUP") - 1u == 32u, "TAPE-TRON category string == 32 presets");
_Static_assert(sizeof("DKKDDBPPFPFFPDUBUKDDLLBKBDUKLUPF"
                      "FFFFF") - 1u == 37u, "COLLIDE-NL category string == 37 presets");
_Static_assert(sizeof("PFFOPFFFBBBBOOOOKKKKUUUULLLLPPPP"
                      "FFFPFPFP") - 1u == 40u, "SWARM-3D category string == 40 presets");
_Static_assert(sizeof("PUBLKFPLUBKFPLUBKFPLUBKF") - 1u == 24u, "SEEDS base category string == 24 presets");
_Static_assert(sizeof("KKKKKKKKKKKKKKKKKKKKBKKKKKKKKKKK") - 1u == 32u, "WHEEL B3 category string == 32 presets");
_Static_assert(sizeof("KKKKKKKKKKKKKKKUUUUUUUUK") - 1u == 24u, "FRODHES category string == 24 presets");
_Static_assert(sizeof("BBBBBBBBBBBBBBBBBBBBLBLB"
                      "BBBBBBBBBBBBBBBBBBBBBBBBBB") - 1u == 50u, "BS-MONO category string == 50 presets");
_Static_assert(sizeof("PPPPPFPPPFBPPKPFKPPBUFPPPBF") - 1u == 27u, "GRIMM category string == 27 presets");
_Static_assert(sizeof("KLPLFPUBKPLUPBBFLUKLFBLP") - 1u == 24u, "VITALIS base category string == 24 presets");
_Static_assert(sizeof("FLFLFUFKFBFPFBFLFLFFKFLFBFPFKFUF"
                      "FPFPFFFPFFPFFKUFUFLLLLLLLPPPPPPPFUF"
                      "LFFFBLFFFBFPBPFLPPP") - 1u == 86u, "FAUNA category string == 86 presets");
_Static_assert(sizeof("KLPLBUPFKLUBPFOKBLPFKFFFKFKKBKFFFF") - 1u == 34u, "USER DSP category string == 34 presets");
_Static_assert(sizeof("FFFFPFFPFFFPPUFD") - 1u == 16u, "NOISE category string == 16 presets");
_Static_assert(sizeof("PFFUFFFPDPPUFFFPDPLFPDLPFFFF"
                      "FFPFFFLDUFPPPFFPBDUP"
                      "PFFPBFPFFPFPFPFB") - 1u == 64u, "NOISE PRO category string == 64 presets");
_Static_assert(sizeof("PLBFPPPPPPPPPPPPPPPPPPPLLLLLLLLLPPPPFF") - 1u == 38u, "VOICE category string == 38 presets");
_Static_assert(sizeof("OPPPPKLLPLBPPKPPLPPPKPPLPPLPPPBLPPPFF") - 1u == 37u, "VOX PRO category string == 37 presets");
_Static_assert(sizeof("OPPPPOOPPPPPPPFF"
                      "PPPPPPPPPPP") - 1u == 27u, "VOX SING category string == 27 presets");
_Static_assert(sizeof("OBBBBBLLLLPPPPKKUUFBLBKBBKLPFLBPBPKU"
                      "LPLBLKBLBBLLPPPLUKBLLPPKLUPB") - 1u == 64u, "VA PRO category string == 64 presets");
_Static_assert(sizeof("OLLLLLLLPPPPPPPPKKKUUUUKBBBBFFFP"
                      "LFKFPPLLLKKLLLPPPPKKBBUF") - 1u == 56u, "P5 category string == 56 presets");
_Static_assert(sizeof("OLLLPPPLPPPLLLLLLBBBBBBPLPPKKPUPP"
                      "PLPKBLPLUB") - 1u == 43u, "MARE category string == 43 presets");
#endif
static uint32_t preset_cat(uint32_t e, uint32_t k)    /* factory preset k of engine e */
{
    static const char L[] = "?BLPUKDFO";               /* (a letter's index is its CAT_*) */
    const char *s = e < NELEM(PRESET_CAT) && PRESET_CAT[e] ? PRESET_CAT[e] : "";
    uint32_t i, c;
    for (i = 0; i < k && s[i]; i++)
        ;
    for (c = 1; s[i] && L[c] && L[c] != s[i]; c++)
        ;
    return s[i] && L[c] ? c : cat_of_engine(e);
}

static uint32_t preset_cat2(uint32_t e, uint32_t k)
{
    uint32_t c1 = preset_cat(e, k);
    uint32_t base = cat2_from_legacy(c1);
    const char *nm = (e < NENGINES && ENGINES[e] && ENGINES[e]->presets && k < ENGINES[e]->npresets)
                   ? ENGINES[e]->presets[k].name : 0;

    if (nm && nm[0]) {
        if (cat2_ci_eq(nm, "INIT") || cat2_ci_has(nm, "INIT ") || cat2_ci_has(nm, " INIT"))
            return CAT2_INIT;
#if FELUCCA_UNLEASHED
        if (e == ENGI_DRUM || e == ENGI_DRUMX || e == ENGI_HEX) {
            if (cat2_ci_has(nm, "PERC"))
                return CAT2_PERC;
            return CAT2_DRUM;
        }
#else
        if (e == ENGI_DRUM) {
            if (cat2_ci_has(nm, "PERC"))
                return CAT2_PERC;
            return CAT2_DRUM;
        }
#endif
        if (cat2_ci_has(nm, "MPE"))
            return CAT2_MPE;
        if (cat2_ci_has(nm, "SPLIT"))
            return CAT2_SPLIT;
        if (cat2_ci_has(nm, "BRASS") || cat2_ci_has(nm, "HORN") || cat2_ci_has(nm, "TRUMP") || cat2_ci_has(nm, "SAX"))
            return CAT2_BRASS;
        if (cat2_ci_has(nm, "CHORD") || cat2_ci_has(nm, "CHRD"))
            return CAT2_CHORD;
        if (cat2_ci_has(nm, "ORGAN") || cat2_ci_has(nm, "B3") || cat2_ci_has(nm, "DRAWBAR"))
            return CAT2_ORGAN;
        if (cat2_ci_has(nm, "STRING") || cat2_ci_has(nm, "STR ") || cat2_ci_has(nm, "VIOLIN") ||
            cat2_ci_has(nm, "CELLO") || cat2_ci_has(nm, "ENSEMB") || cat2_ci_has(nm, "SOLINA"))
            return CAT2_STRING;
        if (e != 11u && (cat2_ci_has(nm, "FLUTE") || cat2_ci_has(nm, "WIND") || cat2_ci_has(nm, "OBOE") ||
                         cat2_ci_has(nm, "CLARINET") || cat2_ci_has(nm, "OCARINA") || cat2_ci_has(nm, "PIPE")))
            return CAT2_WIND;
        if (cat2_ci_has(nm, "VOCOD") || cat2_ci_has(nm, "VOX") || cat2_ci_has(nm, "VOCAL") ||
            cat2_ci_has(nm, "CHOIR") || cat2_ci_has(nm, "FORMANT") || cat2_ci_has(nm, "SING"))
            return CAT2_VOCAL;
        if (cat2_ci_has(nm, "SEQ") || cat2_ci_has(nm, "ARP") || cat2_ci_has(nm, "STEP"))
            return CAT2_SEQ;
        if (cat2_ci_has(nm, "PERC") || cat2_ci_has(nm, "MARIMB") || cat2_ci_has(nm, "KALIMB") ||
            cat2_ci_has(nm, "HAND DR") || cat2_ci_has(nm, "TOMS") || cat2_ci_has(nm, "BONGO") ||
            cat2_ci_has(nm, "CONGA"))
            return CAT2_PERC;
        if (cat2_ci_has(nm, "POLY"))
            return CAT2_POLY;
    }

    if (e == 7u /* WHEEL */ && c1 != CAT_BASS)
        return CAT2_ORGAN;
#if FELUCCA_UNLEASHED
    if ((e == ENGI_STRINGS || e == ENGI_ENSEMBLE) && (c1 == CAT_PAD || c1 == CAT_OTHER))
        return CAT2_STRING;
    if ((e == 5u /* VOICE */ || e == ENGI_VOXPRO || e == ENGI_VOXSING) && (c1 == CAT_PAD || c1 == CAT_OTHER))
        return CAT2_VOCAL;
#else
    if (e == 5u /* VOICE */ && (c1 == CAT_PAD || c1 == CAT_OTHER))
        return CAT2_VOCAL;
#endif
    return base;
}
#if FELUCCA_UNLEASHED && defined(PRESET_TRIM_LUT_H)
#include "generated/preset_taxonomy_lut.h"
static const ul_tax_entry_t *ul_tax_lookup(uint32_t e, uint32_t k)
{
    if (e >= NELEM(UL_TRIM_OFF) || k >= UL_TRIM_CNT[e])
        return 0;
    uint32_t idx = (uint32_t)UL_TRIM_OFF[e] + k;
    return idx < UL_TAX_COUNT ? &UL_TAX_LUT[idx] : 0;
}
#endif
#endif
#endif
