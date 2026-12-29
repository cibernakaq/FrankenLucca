/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Parameter descriptors, formatting and the page table. */
#define F_INVPCT (F_STEPS + 1u)
static const char *const N_LWAVE[] = {"SIN", "TRI", "SAW", "SQR", "S&H"
#if FELUCCA_UNLEASHED
                                      , "CHAO", "SHAP", "PERLIN", "LORENZ", "ROSSLER", "PATH2D"
#endif
};
/* LFO 2 (1.2, #154). SYNC: OFF (RATE), or one cycle per note value of the tempo, longest first (LSYNC_DIV: its N_DIV);
 * TRIG: NOTE restarts it at PHS on a fresh phrase (as before), FREE never; POL: BI -1..+1 (as before), UNI 0..+1 */
static const char *const N_LSYNC[] = {"OFF", "4BAR", "2BAR", "1/1", "1/2", "1/4", "1/8", "8T", "1/16", "16T", "1/32"};
static const uint8_t LSYNC_DIV[11] = {0, 9, 8, 7, 6, 0, 1, 4, 2, 5, 3};
static const char *const N_LTRIG[] = {"NOTE", "FREE"};
static const char *const N_LPOL[] = {"BI", "UNI"};
static const char *const N_AMODE[] = {"OFF", "UP", "DN", "UPDN", "RND", "ORD", "REPEAT",   /* (append-only: seq.c AM_*) */
                                       "DNUP", "UP+8", "CONV", "DIVG", "PINKY", "THUMB", "WALK", "CHORD"
#if FELUCCA_UNLEASHED
                                       , "TURING", "INCL", "TRILL", "OROSHI"
                                       , "POLY", "EUCLID", "MARKOV", "BROKEN", "HOLLOW", "SEQARP"
                                       , "STRUM"
                                       , "LSYS", "CA1D", "MARKOV2", "NEUCLD"
#endif
};
static const char *const N_DIV[] = {"1/4", "1/8", "1/16", "1/32", "8T", "16T", "1/2", "1/1", "2BAR", "4BAR"};
/* the delay's TIME (G_DTIME): N_DIV's ten (their values kept), then 1.5.1's dotted ones appended (stored values:
 * append-only). A list of its own: ARP RATE, SEQ DIV and LFO SYNC keep N_DIV's ten (fx.c delay_samples) */
static const char *const N_DTIME[] = {"1/4", "1/8", "1/16", "1/32", "8T", "16T", "1/2", "1/1", "2BAR", "4BAR",
                                      "1/8D", "1/16D", "1/4D"
#if FELUCCA_UNLEASHED
                                      , "35ms", "50ms", "75ms", "100ms", "150ms", "200ms",
                                      "300ms", "400ms", "500ms", "600ms", "700ms", "780ms"
#endif
};
static const char *const N_SCALE[] = {"CHR", "MAJ", "MIN", "DOR", "MIX", "PEN", "MPEN", "HARM",
                                    "PHRY", "LYD", "LOC", "MEL", "BLUES", "WHOLE", "DIMHW", "DIMWH"
#if FELUCCA_UNLEASHED
                                    , "IN", "YO", "MINYO", "HIRA", "IWATO", "KUMOI", "RYUKYU"
#endif
};
static const char *const N_ONOFF[] = {"OFF", "ON"};
/* ANALOG's filter TYPE (1.5, #104; eng_analog.c): the SVF's low-pass (as always), band-pass, high-pass output */
static const char *const N_FTYPE[] = {"LP", "BP", "HP"};
/* ENV SYNC (1.5, #175; voice.c esync_coef): ATK DEC REL as note values of the tempo, shortest first. 0..127 split
 * evenly over these 25 (param_format's F_INT name list: value v is ESYNC_NAMES[v * 25 / 128]); ESYNC_UNITS: each in
 * 1/384 of a bar of 4/4 (a quarter 96), 0 = the shortest time ATK / DEC / REL 0 has. 0-terminated (param_format) */
#define ESYNC_N 25u
static const char *const ESYNC_NAMES[ESYNC_N + 1u] = {
    "0", "1/64T", "1/64", "1/32T", "1/64D", "1/32", "1/16T", "1/32D", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D",
    "1/4", "1/2T", "1/4D", "1/2", "1/1T", "1/2D", "1/1", "1/1D", "2BAR", "3BAR", "4BAR", 0};
static const uint16_t ESYNC_UNITS[ESYNC_N] = {0, 4, 6, 8, 9, 12, 16, 18, 24, 32, 36, 48, 64, 72,
                                              96, 128, 144, 192, 256, 288, 384, 576, 768, 1152, 1536};
static const param_desc_t ESYNC_DESC[3] = {   /* ATK DEC REL with ENV SYNC on: the range and defaults as ever */
    {"ATK", F_INT, 0, 127, 10, ESYNC_NAMES, 0},
    {"DEC", F_INT, 0, 127, 70, ESYNC_NAMES, 0},
    {"REL", F_INT, 0, 127, 60, ESYNC_NAMES, 0},
};
static uint32_t esync_idx(int32_t v) { return (uint32_t)(v & 127) * ESYNC_N >> 7; }   /* (param_format's split) */
/* seq.c kb_map; 1 = SNAP (stored projects: the former ON); 3 = SEQ: SNAP, and the sequencer's notes snap too as
 * they play (seq.c seq_step; the steps keep what was written). Append-only: older projects hold 0..2 */
static const char *const N_QUANT[] = {"OFF", "SNAP", "WHITE", "SEQ", "SEQ+T"};
/* chord keys (chord.c): OFF, the diatonic triad / seventh of the track's ROOT and SCALE on the key, fixed shapes */
static const char *const N_CHRD[] = {"OFF", "DIA3", "DIA7", "MAJ", "MIN", "DOM7", "MAJ7", "MIN7", "SUS4", "POW", "MEM"
#if FELUCCA_UNLEASHED
                                     , "2NDS", "4THS", "5THS"
#endif
};
#if FELUCCA_UNLEASHED
static const char *const N_LATCH[] = {"OFF", "NEW", "STACK"};
#endif
static const char *const N_VOIC[] = {"CLOSE", "OPEN", "INV1", "INV2", "+OCT"};   /* VC_CLOSE .. VC_BASS */
static const char *const N_VOICE[] = {"POLY", "MONO", "LEG", "UNI"};   /* V_POLY .. V_UNISON */
static const char *const N_GLMODE[] = {"RATE", "TIME"};
static const char *const N_PRIO[] = {"LAST", "LOW", "HIGH"};
static const char *const N_ALLOC[] = {"ROT", "REUSE"
#if FELUCCA_UNLEASHED
                                      , "POLY2", "ACTIVE"
#endif
};
static const char *const N_ORDER[] = {"NOTE", "PLAY"};
static const char *const N_CLOCK[] = {"INT", "USB", "TRS"};
static const char *const N_MIDI_INPUT[] = {"USB", "TRS"};
/* MIDI IN (seq.c midi_base): 1..4 -> parts, 5..16 ignored / all -> selected / (1.2, append-only) 5..8, 9..12, 13..16 -> parts
 * / (1.5.5, #202) TRACK: each track its own channel (song.mch, MENU > MIDI > T1..T4 CHANNEL) */
static const char *const N_ROUTE[] = {
#if NTRK >= 8u
    "CH1-8", "SEL", "CH5-8", "CH9-12", "CH13-16", "TRACK"
#else
    "CH1-4", "SEL", "CH5-8", "CH9-12", "CH13-16", "TRACK"
#endif
#if FELUCCA_UNLEASHED
    , "MPE", "FOLW"
#endif
};
#if FELUCCA_UNLEASHED
#ifndef ROUTE_FOLW
#define ROUTE_FOLW 7
#endif
#endif
static const char *const N_NOTE[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const N_DASH[] = {"--"};
#if FELUCCA_UNLEASHED
static const char *const N_RTYPE[] = {"ROOM", "SPRING", "HALL", "PLATE", "FDN8", "VTINY",
                                      "SHIMR", "RESO", "CLOUD",
                                      "CLD:GR", "CLD:ST", "CLD:LP", "CLD:SP",
                                      "BDS:DT", "BDS:CT", "BDS:VN", "BDS:DG"};   /* G_RTYPE */
static const char *const N_MCOMP[] = {"OFF", "GLUE", "PUNCH", "PUMP", "LIMIT", "MAX"};        /* G_DRLVL */
#else
static const char *const N_RTYPE[] = {"ROOM", "SPRING", "HALL"};   /* G_RTYPE: the reverb bus's model (fx.c) */
#endif
#if FELUCCA_UNLEASHED
static const char *const N_PMODE[] = {"MONO", "LAYER", "SPLIT", "R-RBN", "RND-R", "DIVIDE"};
#endif
static const char *const N_GO[] = {"--", "GO"};
static const char *const N_SLCR[] = {"OFF", "GATE", "STUT"};             /* SL_OFF .. SL_STUT (slicer.c) */
static const char *const N_SLDIV[] = {"1/8", "1/16", "1/32", "8T", "16T", "32T"};   /* SL_DEN */
/* the INSERT's types (1.5, fx.c IT_*; append-only: stored). Its three values A B C mean what the type says (ins_desc) */
#if FELUCCA_UNLEASHED
static const char *const N_ITYPE[] = {
    "OFF", "SOFT", "HARD", "FOLD", "FUZZ", "CRUSH", "PHASR", "FLANG", "CHOR",
    "SFLD", "RECT", "HARM", "RING", "SUB", "SLEW", "FRMT", "TAPE", "SPIT",
    "JUNO", "EQ3", "WIDE", "COMP",
    "HRTH", "FLUX", "COMB", "SCRM", "NTCH", "APAN",
    "WARPS", "FREQS",
    "PITCH", "PIT2", "PHAS6", "DELAY", "LOCMP", "VINYL", "TWID", "TDRV",
    "OTT", "DSTR", "PHAS8", "MAXM", "TAPE+", "ROTRY", "EXCIT", "SCMP", UL_ORBIT360_NAME,
    "CONVL", "MBSPLT", "NNTUBE", "USER", "INHARM", "P12", "OTT3B", "914FB",
    "SPRNG", "NWDF", "SHFDN", "SPFRZ", "HTUNE", "DISPR", "DYNEQ",
};
static const char *const N_JMODE[] = {"I", "II", "I+II", 0};
static const char *const N_APWAVE[] = {"SIN", "TRI", "SQR", "RND", 0};
static const char *const N_WCARR[] = {"SELF", "SIN", "TRI", "SAW", 0};
static const char *const N_SCMP_SRC[] = {"CLK", "TRK 1", "TRK 2", "TRK 3", "TRK 4", "TRK 5", "TRK 6", "TRK 7", "TRK 8", "SUM"};
static const char *const N_CONVL_IR[] = {"ROOM", "HALL", "SPRG", "PLAT", "CAB", "BODY", "THRT", "METL", 0};
static const char *const N_SPLT_MODE[] = {"LP/HP", "M/S", "SUB", 0};
static const char *const N_SPLT_BYP[] = {"SPLIT", "LOBYP", 0};
static const char *const N_NWDF_MDL[] = {"TWEED", "BRIT", "NEVE", "TAPE", "FUZZ"};
static const char *const N_NN_MODL[] = {"TUBE", "TAPE", "TRNS", 0};
#else
static const char *const N_ITYPE[] = {"OFF", "SOFT", "HARD", "FOLD", "FUZZ", "CRUSH", "PHASR", "FLANG", "CHOR"};
#endif
/* CRUSH: BITS 1..16 and RATE (the held sample's rate, fx.c INS_HOLD) over the range in 16 even parts (0-terminated) */
static const char *const N_IBITS[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15",
                                      "16", 0};
static const char *const N_IRATE[] = {"689", "919", "1.1k", "1.4k", "1.8k", "2.2k", "2.8k", "3.7k", "4.4k", "5.5k",
                                      "7.4k", "8.8k", "11k", "15k", "22k", "44k", 0};
/* modulation matrix (mod.c): sources, destinations (E1..E8 = P_E0..P_E7: shown with the engine's labels).
 * Append-only (stored values keep their meaning): S&H SLEW and DEPTH (#132) came after EXPR and E8; VEL and TIME
 * (1.5.6, #213: at the note) after DEPTH */
static const char *const N_MSRC[] = {"OFF", "LFO", "ENV", "VEL", "KEY", "RAND", "MODW", "AT", "EXPR", "S&H", "SLEW"
#if FELUCCA_UNLEASHED
                                     , "LFO2", "S&H2", "SLEW2", "CYCLE", "ENV2"
#endif
};
static const char *const N_MDST[] = {"OFF", "PITCH", "CUT", "SHP", "AMP", "PAN", "DIST", "CHO", "DLY", "REV", "RATE",
                                     "VIB", "E1", "E2", "E3", "E4", "E5", "E6", "E7", "E8", "DEPTH", "VEL", "TIME"
#if FELUCCA_UNLEASHED
                                     , "TWIN C", "TWIN R", "MORPH"
#endif
};
/* 1.8: AFTERTOUCH SENS, the keys' pressure (keytouch.c): OFF (the keys send none; the routing still takes MIDI's), 1 the
 * firmest lean for full pressure .. 10 the lightest */
static const char *const N_ATSNS[] = {"OFF", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10"};
static const char *const N_ENGNAME[] = {"ANALOG", FELUCCA_FM4 ? "DIGITAL" : "-", "PHASE", "LOFI", "SAMPLE", "VOICE", "TRIO", "TONEWHEEL", "GRAIN", "PHYS",
                                             "DRUM", "NOISE", "FM6",
#if FELUCCA_SLICE
                                             "SLICE",
#endif
#if FELUCCA_ADPCM
                                             "ADPCM",
#endif
#if FELUCCA_UNLEASHED
                                             "VPS", "STRINGS", "WSEQ", "CS-POLY", "DRONE", "SUPER",
                                             "TERRAIN", "VECTOR", "SID", "PROPHET",
                                             "PL:LIT", "J-106", "CZ", "ACID",
                                             "WAVE", "STRETCH", "TONE", "P5", "ADDTV", "DRUM-X",
                                             "PLAITS", "ELEM", "RINGS", "BRAIDS", "BEADS", "HEX",
                                             "SVF-ANALOG", "BASS-DRIVE", "ENSEMB",
                                             "RODEO", "MARE", "FMX", "HYBRID", "POLY-600", "DWAVE", "GRNSM", "PHYS 2", "VOX PRO", "SURGE",
                                             "VOX SING", "HYPER8", "VA PRO", "SEEDS",
                                             "FRODHES", "BS-MONO", "GRIMM", "VITALIS", "FAUNA", "USER DSP", "NOISE PRO",
                                             "PULSAR", "SCANNED", "NEURAL",
                                             "MOSAIC", "ATTRACTOR", "SPECTRA",
                                             "TZFM-LPG", "WIND-BOW", "TEXTURA",
                                             "BRASS-LIP", "SUBHARM", "GENDYN", "CHEBYSHEV",
                                             "GLISSON", "LPC-BEND", "BYTEBEAT", "PHASE-VOC",
                                             "PLATE-2D", "WAVELET", "RAVE-AI", "TAPE-TRON",
                                             "COLLIDE-NL", "SWARM-3D", "MODULAR-X",
                                             "PIANO-PM", "ADDITIVE-64",
                                             "WASSERSTEIN", "PHISEM", "ITER-MOD",
                                             "QUANTUM", "PORT-HAM", "MORPHO-RD",
#endif
};
#if FELUCCA_UNLEASHED
_Static_assert(NELEM(N_ENGNAME) == NENGINES, "N_ENGNAME matches NENGINES");
#endif

#if FELUCCA_UNLEASHED
static const char *const N_SLOT[] = {"A", "B", "C", "D", "E", "F", "G", "H", 0};
#else
static const char *const N_SLOT[] = {"A", "B", "C", "D", 0};   /* G_SLOT 1..4 (F_INT: the names split its range) */
#endif
#define PD(l, f, mn, mx, df) {l, f, mn, mx, df, 0, 0}
#define PE(l, n, df) {l, F_ENUM, 0, (int16_t)(sizeof(n) / sizeof(n[0]) - 1), df, n, 0}

static const param_desc_t TP[P_COUNT] = {
    [P_LEVEL] = PD("LVL", F_DB, 0, 127, 104),
    [P_ATK] = PD("ATK", F_TIME, 0, 127, 10),
    [P_DEC] = PD("DEC", F_TIME, 0, 127, 70),
    [P_SUS] = PD("SUS", F_PCT, 0, 127, 90),
    [P_REL] = PD("REL", F_TIME, 0, 127, 60),
    [P_ED_FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_ED_PIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [P_ED_SHP] = PD("SHP", F_BIPCT, -64, 63, 0),
#if FELUCCA_UNLEASHED
    [P_LATCH] = PE("LATCH", N_LATCH, 0),
#else
    [P_ED_FX] = PD("FX", F_BIPCT, -64, 63, 0),
#endif
    [P_LRATE] = PD("RATE", F_LFOHZ, 0, 127, 60),
    [P_LWAVE] = PE("WAVE", N_LWAVE, 0),
    [P_LPHASE] = PD("PHS", F_INT, 0, 127, 0),
    [P_LFADE] = PD("FADE", F_TIME, 0, 127, 0),
    [P_LD_PIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [P_LD_FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_LD_SHP] = PD("SHP", F_BIPCT, -64, 63, 0),
    [P_LD_AMP] = PD("AMP", F_PCT, 0, 127, 0),
    [P_AMODE] = PE("MODE", N_AMODE, 0),
    [P_ARATE] = PE("RATE", N_DIV, 2),
    [P_AOCT] = PD("OCT", F_INT, 1, 4, 1),
    [P_AGATE] = PD("GATE", F_PCT, 1, 127, 64),
    [P_ASWING] = PD("SWG", F_PCT, 0, 100, 0),
    [P_APROB] = PD("PROB", F_PCT, 0, 127, 127),
    [P_AHOLD] = PE("HOLD", N_ONOFF, 0),
    [P_AORDER] = PE("ORD", N_ORDER, 0),
    [P_ROOT] = PD("ROOT", F_NOTE, 0, 11, 0),
    [P_SCALE] = PE("SCL", N_SCALE, 0),
    [P_QUANT] = PE("QNT", N_QUANT, 0),
    [P_TRANS] = PD("TRN", F_SEMI, -24, 24, 0),
    [P_SLEN] = PD("LEN", F_STEPS, 1, NSTEP, 16),
    [P_SDIV] = PE("DIV", N_DIV, 2),
    [P_SSWING] = PD("SWG", F_PCT, 0, 100, 0),
    [P_SGATE] = PD("GATE", F_PCT, 1, 127, 64),
    [P_DIST] = PD("DST", F_PCT, 0, 127, 0),
    [P_CHOR] = PD("CHO", F_PCT, 0, 127, 0),
    [P_DLY] = PD("DLY", F_PCT, 0, 127, 0),
    [P_REV] = PD("REV", F_PCT, 0, 127, 0),
    [P_VOICE] = PE("VCE", N_VOICE, 0),
    [P_GLIDE] = PD("GLD", F_TIME, 0, 127, 0),
    [P_GLMODE] = PE("GLMOD", N_GLMODE, 0),
    [P_PRIO] = PE("PRIO", N_PRIO, 0),
    [P_ALLOC] = PE("ALLOC", N_ALLOC, 0),
    [P_DETUNE] = PD("DTUNE", F_INT, 0, 127, 40),
    [P_PAN] = PD("PAN", F_BIPCT, -64, 63, 0),
    [P_MUTE] = PE("MUTE", N_ONOFF, 0),
    [P_SLCR] = PE("SLCR", N_SLCR, 0),
    [P_SLPAT] = PD("PAT", F_INT, 1, 17, 1),        /* SL_PAT[] + 17=USER */
    [P_SLRATE] = PE("RATE", N_SLDIV, 1),
    [P_SLDEPTH] = PD("DEPTH", F_PCT, 0, 127, 127),
#define MSLOT(k) [P_M##k##SRC] = PE("SRC" #k, N_MSRC, 0), [P_M##k##DST] = PE("DST" #k, N_MDST, 0), \
                 [P_M##k##AMT] = PD("AMT" #k, F_BIPCT, -64, 63, 0)
    MSLOT(1), MSLOT(2), MSLOT(3), MSLOT(4),
#undef MSLOT
/* the OP ENV / OP LEVEL values of DIGITAL (ids 61..80): with FELUCCA_FM4 its operator envelopes; without it
 * inert, on no page and in no editor layout, read only when a DIGITAL sound converts (fm4_convert.c). Their labels
 * stay: the editor's library files key parameters by label ("ATK#2" ..), so an old file's values still find them */
#define FMOP(k) [P_FM##k##_ATK] = PD("ATK", F_TIME, 0, 127, 0), \
                [P_FM##k##_DEC] = PD("DEC", F_TIME, 0, 127, 0), \
                [P_FM##k##_SUS] = PD("SUS", F_PCT, 0, 127, 127), \
                [P_FM##k##_REL] = PD("REL", F_TIME, 0, 127, 0), \
                [P_FM##k##_LEVEL] = PD("LVL", F_PCT, 0, 127, 127)
    FMOP(1), FMOP(2), FMOP(3), FMOP(4),
#undef FMOP
    [P_CHRD] = PE("CHRD", N_CHRD, 0),
    [P_VOIC] = PE("VOIC", N_VOIC, 0),
/* the DRUM engine's lane levels (eng_drum.c, #97): 100 % = the kit as designed (the sound before 1.1) */
#define LANE(k, l) [P_LN0 + (k)] = PD(l, F_PCT, 0, 127, 127)
    LANE(0, "KICK"), LANE(1, "SNARE"), LANE(2, "CLAP"), LANE(3, "HATCL"),
    LANE(4, "HATOP"), LANE(5, "TOM"), LANE(6, "RIM"), LANE(7, "BELL"),
#undef LANE
    [P_LSYNC] = PE("SYNC", N_LSYNC, 0),
    [P_LTRIG] = PE("TRIG", N_LTRIG, 0),
    [P_LPOL] = PE("POL", N_LPOL, 0),
    [P_SQNT] = PE("QNTZ", N_ONOFF, 1),            /* ON: every step on its start, as before 1.2 */
    [P_SPRD] = PD("SPRD", F_PCT, 0, 127, 0),      /* #148: 0 = every voice on PAN, as before (fx.c mix_spread) */
    /* the INSERT (1.5, fx.c track_insert): TYPE OFF = as before. A B C as the editor protocol names them; the device
     * shows the type's own labels (ins_desc) */
    [P_ITYPE] = PE("INSRT", N_ITYPE, 0),
    [P_IA] = PD("INS A", F_PCT, 0, 127, 64),
    [P_IB] = PD("INS B", F_PCT, 0, 127, 96),
    [P_IC] = PD("INS C", F_PCT, 0, 127, 96),
    [P_IMIX] = PD("MIX", F_PCT, 0, 127, 127),
    [P_FTYPE] = PE("TYPE", N_FTYPE, 0),           /* 1.5 (#104): ANALOG's filter, LP = as before (eng_analog.c) */
    [P_ESYNC] = PE("ESYNC", N_ONOFF, 0),          /* 1.5 (#175): OFF = ATK DEC REL in ms, as before (voice.c esync) */
    /* 1.8 AFTERTOUCH: the track's aftertouch (the keys', MIDI's) to DEST by AMT, a modulation slot of its own (mod.c);
     * DEST OFF = as before */
    [P_ATSNS] = PE("AT", N_ATSNS, 0),
    [P_ATDST] = PE("ATDST", N_MDST, 0),
    [P_ATAMT] = PD("ATAMT", F_BIPCT, -64, 63, 0),
};

/* the INSERT's A B C as its TYPE means them (TP's ranges and defaults): the drives DRIVE TONE LEVEL, CRUSH BITS RATE
 * LPF, the swept ones RATE DEPTH FDBK; OFF TP's own */
#undef PU
#define PU(l, f, df, n, u) {l, f, 0, 127, df, n, u}
static const param_desc_t INS_DESC[][3] = {
    {PU("DRIVE", F_PCT, 64, 0, 0), PU("TONE", F_CUTOFF, 96, 0, 0), PU("LEVEL", F_DB, 96, 0, 0)},
    {PU("BITS", F_INT, 64, N_IBITS, 0), PU("RATE", F_INT, 96, N_IRATE, "Hz"), PU("LPF", F_CUTOFF, 96, 0, 0)},
    {PU("RATE", F_LFOHZ, 64, 0, 0), PU("DEPTH", F_PCT, 96, 0, 0), PU("FDBK", F_PCT, 96, 0, 0)},
#if FELUCCA_UNLEASHED
    {PU("FREQ", F_PCT, 64, 0, 0), PU("TONE", F_CUTOFF, 112, 0, 0), PU("LEVEL", F_DB, 112, 0, 0)},     /* 3 RING */
    {PU("SUB", F_PCT, 80, 0, 0), PU("TONE", F_CUTOFF, 112, 0, 0), PU("LEVEL", F_DB, 112, 0, 0)},      /* 4 SUB */
    {PU("SLEW", F_PCT, 64, 0, 0), PU("TONE", F_CUTOFF, 112, 0, 0), PU("LEVEL", F_DB, 112, 0, 0)},     /* 5 SLEW */
    {PU("VOWEL", F_PCT, 64, 0, 0), PU("TONE", F_CUTOFF, 112, 0, 0), PU("LEVEL", F_DB, 112, 0, 0)},    /* 6 FRMT */
    {PU("CHAR", F_PCT, 64, 0, 0), PU("RATE", F_PCT, 64, 0, 0), PU("TONE", F_PCT, 96, 0, 0)},          /* 7 TAPE/SPIT */
    {PU("MODE", F_INT, 0, N_JMODE, 0), PU("DEPTH", F_PCT, 100, 0, 0), PU("LEVEL", F_DB, 112, 0, 0)},  /* 8 JUNO */
    {PU("LOW", F_PCT, 64, 0, 0), PU("MID", F_PCT, 64, 0, 0), PU("HIGH", F_PCT, 64, 0, 0)},            /* 9 EQ3 */
    {PU("WIDE", F_PCT, 80, 0, 0), PU("RATE", F_PCT, 40, 0, 0), PU("LEVEL", F_DB, 112, 0, 0)},         /* 10 WIDE */
    {PU("THRS", F_PCT, 48, 0, 0), PU("RATIO", F_PCT, 54, 0, 0), PU("GAIN", F_PCT, 32, 0, 0)},         /* 11 COMP */
    {PU("FREQ", F_PCT, 56, 0, 0), PU("FDBK", F_PCT, 86, 0, 0), PU("DAMP", F_PCT, 40, 0, 0)},          /* 12 COMB */
    {PU("CUT", F_CUTOFF, 64, 0, 0), PU("RES", F_PCT, 72, 0, 0), PU("DRIVE", F_PCT, 48, 0, 0)},        /* 13 SCRM */
    {PU("FREQ", F_CUTOFF, 64, 0, 0), PU("RES", F_PCT, 64, 0, 0), PU("SHLF", F_PCT, 0, 0, 0)},         /* 14 NTCH */
    {PU("RATE", F_LFOHZ, 48, 0, 0), PU("DEPTH", F_PCT, 96, 0, 0), PU("WAVE", F_INT, 0, N_APWAVE, 0)}, /* 15 APAN */
    {PU("ALGO", F_PCT, 36, 0, 0), PU("TIMB", F_PCT, 64, 0, 0), PU("CARR", F_INT, 48, N_WCARR, 0)},    /* 16 WARPS */
    {PU("SHFT", F_PCT, 80, 0, 0), PU("SIDE", F_PCT, 64, 0, 0), PU("FDBK", F_PCT, 24, 0, 0)},          /* 17 FREQS */
    {PU("SEMI", F_PCT, 64, 0, 0), PU("FINE", F_PCT, 64, 0, 0), PU("FDBK", F_PCT, 0, 0, 0)},           /* 18 PITCH */
    {PU("INT1", F_PCT, 76, 0, 0), PU("INT2", F_PCT, 84, 0, 0), PU("BAL", F_PCT, 64, 0, 0)},           /* 19 PIT2 */
    {PU("TIME", F_PCT, 48, 0, 0), PU("FDBK", F_PCT, 48, 0, 0), PU("TONE", F_CUTOFF, 96, 0, 0)},       /* 20 DELAY */
    {PU("COMP", F_PCT, 64, 0, 0), PU("LOFI", F_PCT, 48, 0, 0), PU("TONE", F_CUTOFF, 96, 0, 0)},       /* 21 LOCMP */
    {PU("DUST", F_PCT, 32, 0, 0), PU("NOIS", F_PCT, 36, 0, 0), PU("WARP", F_PCT, 24, 0, 0)},          /* 22 VINYL */
    {PU("RATE", F_LFOHZ, 36, 0, 0), PU("DPTH", F_PCT, 96, 0, 0), PU("LEVEL", F_DB, 112, 0, 0)},        /* 23 TWID */
    {PU("DRIV", F_PCT, 64, 0, 0), PU("FOLD", F_PCT, 48, 0, 0), PU("LEVEL", F_DB, 112, 0, 0)},          /* 24 TDRV */
    {PU("DEPTH", F_PCT, 64, 0, 0), PU("AMT", F_PCT, 96, 0, 0), PU("GAIN", F_PCT, 64, 0, 0)},           /* 25 OTT */
    {PU("FOLD", F_PCT, 64, 0, 0), PU("TONE", F_CUTOFF, 96, 0, 0), PU("GRIT", F_PCT, 64, 0, 0)},        /* 26 DSTR */
    {PU("RATE", F_LFOHZ, 48, 0, 0), PU("DPTH", F_PCT, 96, 0, 0), PU("FDBK", F_PCT, 64, 0, 0)},         /* 27 PHAS8 */
    {PU("PUSH", F_PCT, 64, 0, 0), PU("CEIL", F_PCT, 100, 0, 0), PU("REL", F_PCT, 64, 0, 0)},           /* 28 MAXM */
    {PU("DRIVE", F_PCT, 64, 0, 0), PU("BIAS", F_PCT, 64, 0, 0), PU("FLUTT", F_PCT, 32, 0, 0)},          /* 29 TAPE+ */
    {PU("RATE", F_PCT, 56, 0, 0), PU("DEPTH", F_PCT, 88, 0, 0), PU("HORN", F_PCT, 64, 0, 0)},           /* 30 ROTRY */
    {PU("FREQ", F_PCT, 72, 0, 0), PU("DRIVE", F_PCT, 64, 0, 0), PU("BLEND", F_PCT, 64, 0, 0)},          /* 31 EXCIT */
    {PE("SRC", N_SCMP_SRC, 0), PU("DUCK", F_PCT, 80, 0, 0), PU("REL", F_PCT, 45, 0, 0)},                /* 32 SCMP */
    {PU("RATE", F_INT, 24, 0, 0), PU("DPTH", F_PCT, 96, 0, 0), PU("AZIM", F_PCT, 0, 0, 0)},               /* 33 ORB360 */
    {PU("IR", F_INT, 0, N_CONVL_IR, 0), PU("DAMP", F_PCT, 32, 0, 0), PU("LVL", F_DB, 112, 0, 0)},         /* 34 CONVL */
    {PU("MODE", F_INT, 0, N_SPLT_MODE, 0), PU("FREQ", F_CUTOFF, 64, 0, 0), PU("ROUTE", F_INT, 96, N_SPLT_BYP, 0)}, /* 35 MBSPLT */
    {PU("MODL", F_INT, 0, N_NN_MODL, 0), PU("DRIV", F_PCT, 50, 0, 0), PU("BIAS", F_PCT, 50, 0, 0)},        /* 36 NNTUBE */
    {PU("PRM1", F_PCT, 64, 0, 0), PU("MRPH", F_PCT, 64, 0, 0), PU("LVL", F_DB, 112, 0, 0)},                /* 37 USER */
    {PU("STRC", F_PCT, 58, 0, 0), PU("DCAY", F_PCT, 68, 0, 0), PU("DAMP", F_PCT, 48, 0, 0)},               /* 38 INHARM */
    {PU("DRIV", F_PCT, 40, 0, 0), PU("HACK", F_PCT, 20, 0, 0), PU("TFBK", F_PCT, 32, 0, 0)},               /* 39 P12 */
    {PU("DPTH", F_PCT, 72, 0, 0), PU("UPWD", F_PCT, 64, 0, 0), PU("TIME", F_PCT, 52, 0, 0)},               /* 40 OTT3B */
    {PU("CRV", F_PCT, 24, 0, 0), PU("TILT", F_PCT, 64, 0, 0), PU("RESO", F_PCT, 58, 0, 0)},                /* 41 914FB */
    {PU("DRIP", F_PCT, 56, 0, 0), PU("TENS", F_PCT, 62, 0, 0), PU("DAMP", F_PCT, 44, 0, 0)},               /* 42 SPRNG */
    {PE("CIRC", N_NWDF_MDL, 0), PU("DRIV", F_PCT, 48, 0, 0), PU("TONE", F_PCT, 68, 0, 0)},                 /* 43 NWDF */
    {PU("SIZE", F_PCT, 68, 0, 0), PU("SHIM", F_PCT, 40, 0, 0), PU("DAMP", F_PCT, 42, 0, 0)},               /* 44 SHFDN */
    {PU("FREZ", F_PCT, 64, 0, 0), PU("BLUR", F_PCT, 58, 0, 0), PU("SHFT", F_PCT, 64, 0, 0)},               /* 45 SPFRZ */
    {PU("RTUN", F_PCT, 96, 0, 0), PU("HUMN", F_PCT, 24, 0, 0), PU("CORR", F_PCT, 100, 0, 0)},              /* 46 HTUNE */
    {PU("FREQ", F_CUTOFF, 56, 0, 0), PU("PNCH", F_PCT, 72, 0, 0), PU("STAG", F_PCT, 64, 0, 0)},           /* 47 DISPR */
    {PU("DPTH", F_PCT, 64, 0, 0), PU("FREQ", F_CUTOFF, 64, 0, 0), PU("SHRP", F_PCT, 56, 0, 0)},           /* 48 DYNEQ */
#endif
};
#undef PU
static const param_desc_t *ins_desc(int32_t type, uint32_t k)
{
    if (type <= 0 || type >= (int32_t)NELEM(N_ITYPE))
        return &TP[P_IA + k];
#if FELUCCA_UNLEASHED
    if ((type >= 9 && type <= 11) || type == 22 || type == 23)
        return &INS_DESC[0][k];
    if (type == 12) return &INS_DESC[3][k];
    if (type == 13) return &INS_DESC[4][k];
    if (type == 14) return &INS_DESC[5][k];
    if (type == 15) return &INS_DESC[6][k];
    if (type == 16 || type == 17) return &INS_DESC[7][k];
    if (type == 18) return &INS_DESC[8][k];
    if (type == 19) return &INS_DESC[9][k];
    if (type == 20) return &INS_DESC[10][k];
    if (type == 21) return &INS_DESC[11][k];
    if (type == 24) return &INS_DESC[12][k];
    if (type == 25) return &INS_DESC[13][k];
    if (type == 26) return &INS_DESC[14][k];
    if (type == 27) return &INS_DESC[15][k];
    if (type == 28) return &INS_DESC[16][k];
    if (type == 29) return &INS_DESC[17][k];
    if (type == 30) return &INS_DESC[18][k];
    if (type == 31) return &INS_DESC[19][k];
    if (type == 32) return &INS_DESC[2][k];  /* PHAS6: RATE / DEPTH / FDBK */
    if (type == 33) return &INS_DESC[20][k];
    if (type == 34) return &INS_DESC[21][k];
    if (type == 35) return &INS_DESC[22][k];
    if (type == 36) return &INS_DESC[23][k];
    if (type == 37) return &INS_DESC[24][k];
    if (type >= 38 && type <= 45) return &INS_DESC[type - 13][k];
    if (type == (int32_t)UL_ORBIT360_INS_ID) return &INS_DESC[33][k];
    if (type >= 47 && type <= 61) return &INS_DESC[type - 13][k];
#endif
    return &INS_DESC[type < 5 ? 0 : type == 5 ? 1 : 2][k];   /* (IT_SOFT .. IT_FUZZ, IT_CRUSH, the swept ones) */
}

static const param_desc_t GP[G_COUNT] = {
    [G_BPM] = PD("BPM", F_BPM, 40, 240, 120),
    [G_SWING] = PD("SWG", F_PCT, 0, 100, 0),
    [G_CLOCK] = PE("CLK", N_CLOCK, 0),
    [G_TUNE] = PD("TUNE", F_INT, -50, 50, 0),     /* cents; edited on MENU > AUDIO TUNE (1.2: menu_items.c MI_TUNE) */
    [G_DTIME] = PE("TIME", N_DTIME, 1),
    [G_DFDBK] = PD("FDBK", F_PCT, 0, 120, 60),
    [G_DCOLOR] = PD("COLR", F_PCT, 0, 127, 70),
    [G_DMIX] = PD("MIX", F_PCT, 0, 127, 90),
    [G_RSIZE] = PD("SIZE", F_PCT, 0, 127, 68),
    [G_RDAMP] = PD("DAMP", F_PCT, 0, 127, 60),
    [G_CRATE] = PD("CRT", F_LFOHZ, 0, 127, 40),
    [G_CDEPTH] = PD("CDP", F_PCT, 0, 127, 60),
    /* G_MIDI, G_SYNC, G_INFO: the old SYSTEM page's (gone in 1.2), on no page: MIDI's value was never read (its card
     * showed the USB state), SYNC was a placeholder, CPU a reading; the USB state and the CPU load are MENU > SYSTEM >
     * INFO's now (ui_menu.c). Kept: the ids and G_COUNT are fixed by the formats and the protocol */
    [G_MIDI] = PE("MIDI", N_MIDI_INPUT, 0),
#if FELUCCA_UNLEASHED
    [G_SYNC] = PE("MODE", N_PMODE, 0),
    [G_ROUTE] = PE("ROUT", N_ROUTE, ROUTE_FOLW),
    [G_INFO] = PD("SPLIT", F_NOTE, -36, 36, 0),   /* offset around C4 (60): C1..C7; 0 = C4 for old projects */
#else
    [G_SYNC] = PE("SYNC", N_DASH, 0),
    /* MIDI IN's routing, edited on MENU > MIDI > MIDI IN (1.2: menu_items.c MI_MIDIIN; up to 1.1.5 GLO > SYSTEM ROUT),
     * stored with the project as before. (was "--": stored 0 = CH1-4, as MIDI IN always was) */
    [G_ROUTE] = PE("ROUT", N_ROUTE, 0),
    [G_INFO] = PD("CPU", F_INT, 0, 0, 0),
#endif
    [G_SLOT] = {"SLOT", F_INT, 1, PROJ_SLOTS, 1, N_SLOT, 0},   /* A..H in Unleashed */
    [G_NAME] = PE("NAME", N_DASH, 0),
    [G_LOAD] = PE("LOAD", N_GO, 0),
    [G_SAVE] = PE("SAVE", N_GO, 0),
    [G_ENGSEL] = PE("ENG", N_ENGNAME, 0),
#if FELUCCA_UNLEASHED
    [G_ENGGO] = PD("PCFG", F_INT, -32768, 32767, 0), /* packed PARTS v2 bitmasks (parts_ul.c) */
#else
    [G_ENGGO] = PE("SET", N_GO, 0),
#endif
    [G_CLRSEQ] = PE("CLRSQ", N_GO, 0),
    [G_INITSND] = PE("INIT", N_GO, 0),
    /* the reverb's model on the REVERB page: the id of the old GM drum channel (G_DRCH, inert since 1.0) */
    [G_RTYPE] = PE("TYPE", N_RTYPE, 2),         /* HALL at power-on since 1.2 (ROOM before; projects keep theirs) */
    /* inert: they set the GM drum part (level, reverb send), which is gone (drums are the DRUM engine
     * on any part). On no page; kept so the ids and G_COUNT, which the project format and the
     * editor protocol depend on, do not move */
#if FELUCCA_UNLEASHED
    [G_DRLVL] = PE("COMP", N_MCOMP, 0),          /* Master bus glue compressor + lookahead brickwall limiter */
    [G_DRREV] = PD("DUCK", F_PCT, 0, 127, 0),    /* Kick sidechain ducking on synth tracks */
#else
    [G_DRLVL] = PD("-", F_INT, 0, 0, 0),
    [G_DRREV] = PD("-", F_INT, 0, 0, 0),
#endif
};

#if FELUCCA_UNLEASHED
static const char *const N_P6_POLY[] = {"16", "6", "8"};
static const char *const N_P6_L2DST[] = {"PITCH", "PW A", "PW B", "FILT", "AMP", "OFF"};
static const param_desc_t P600_XDESC[P_FM4_LEVEL - P_FM1_ATK + 1] = {
    [P_FM1_ATK - P_FM1_ATK] = PD("ATK", F_TIME, 0, 127, 0),
    [P_FM1_DEC - P_FM1_ATK] = PD("DEC", F_TIME, 0, 127, 70),
    [P_FM1_SUS - P_FM1_ATK] = PD("SUS", F_PCT, 0, 127, 64),
    [P_FM1_REL - P_FM1_ATK] = PD("REL", F_TIME, 0, 127, 60),
    [P_FM2_ATK - P_FM1_ATK] = PD("A PW", F_PCT, 0, 127, 64),
    [P_FM2_DEC - P_FM1_ATK] = PD("B PW", F_PCT, 0, 127, 64),
    [P_FM2_SUS - P_FM1_ATK] = PD("B FIN", F_INT, 0, 127, 0),
    [P_FM2_REL - P_FM1_ATK] = PE("SYNC", N_ONOFF, 0),
    [P_FM3_ATK - P_FM1_ATK] = PD("PM EN", F_PCT, 0, 127, 0),
    [P_FM3_DEC - P_FM1_ATK] = PD("PM B", F_PCT, 0, 127, 0),
    [P_FM3_SUS - P_FM1_ATK] = PE("PM DS", N_P6_PMDST, 0),
    [P_FM3_REL - P_FM1_ATK] = PE("KBD", N_P6_KBD, 2),
    [P_FM4_ATK - P_FM1_ATK] = PD("VINT", F_PCT, 0, 127, 24),
    [P_FM4_DEC - P_FM1_ATK] = PD("HPF", F_PCT, 0, 127, 0),
    [P_FM4_SUS - P_FM1_ATK] = PD("SUB", F_INVPCT, 0, 127, 127),
    [P_FM4_REL - P_FM1_ATK] = PD("NOISE", F_PCT, 0, 127, 0),
    [P_FM1_LEVEL - P_FM1_ATK] = PD("RATE", F_LFOHZ, 0, 127, 60),
    [P_FM2_LEVEL - P_FM1_ATK] = PD("DEPTH", F_INVPCT, 0, 127, 127),
    [P_FM3_LEVEL - P_FM1_ATK] = PE("DEST", N_P6_L2DST, 5),
    [P_FM4_LEVEL - P_FM1_ATK] = PE("POLY", N_P6_POLY, 0),
};
static const param_desc_t P6_WHEEL_DESC = PD("AMT4", F_INVPCT, 0, 63, 63);
static const param_desc_t P6_SLOPE_DESC = PE("SLOPE", N_UL_GURU_SLOPE, 0);
#endif

static const param_desc_t *track_desc(const track_t *t, uint32_t id)
{
#if FELUCCA_UNLEASHED
    if (id == P_M4AMT && t->eng_req % NENGINES == ENGI_P600)
        return &P6_WHEEL_DESC;
    if (id == P_FTYPE && t->eng_req % NENGINES == ENGI_P600)
        return &P6_SLOPE_DESC;
    if (id >= P_FM1_ATK && id <= P_FM4_LEVEL && t->eng_req % NENGINES == ENGI_P600 && P600_XDESC[id - P_FM1_ATK].label)
        return &P600_XDESC[id - P_FM1_ATK];
#endif
    if (id >= P_E0 && id <= P_E7) {                   /* the engine asked for (t->engine follows after a fade) */
        const engine_t *e = ENGINES[eng_idx(t->eng_req)];
        const param_desc_t *d = e->desc ? e->desc(t, id - P_E0) : 0;   /* a mode-dependent label / names */
        return d ? d : &e->edit[id - P_E0];
    }
    if (id >= P_IA && id <= P_IC)                     /* the INSERT's values as its TYPE names them */
        return ins_desc(t->p[P_ITYPE], id - P_IA);
    if (t->p[P_ESYNC] && (id == P_ATK || id == P_DEC || id == P_REL))   /* ENV SYNC: note values (1.5, #175) */
        return &ESYNC_DESC[id == P_ATK ? 0 : id == P_DEC ? 1 : 2];
    return &TP[id];
}

/* the descriptor of parameter id for engine e without the engine's desc hook (the device display
 * only; range and default are the same): what the editor protocol, user presets and projects use */
static const param_desc_t *param_desc_of(uint32_t e, uint32_t id)
{
    if (id >= P_IA && id <= P_IC)
        return ins_desc(TSEL->p[P_ITYPE], id - P_IA);
    if (TSEL->p[P_ESYNC] && (id == P_ATK || id == P_DEC || id == P_REL))
        return &ESYNC_DESC[id == P_ATK ? 0 : id == P_DEC ? 1 : 2];
#if FELUCCA_UNLEASHED
    if (e == ENGI_P600 && id >= P_FM1_ATK && id <= P_FM4_REL)
        return &P600_XDESC[id - P_FM1_ATK];
#endif
    return id >= P_E0 ? &ENGINES[e]->edit[id - P_E0] : &TP[id];
}

/* a retired F_ENUM value kept as an alias, so stored values stay valid: SAMPLE SET and GRAIN SRC 1, once
 * TRANH, and 4, once PERC (a SAMPLE sound of it loads as DRUM: core.h drum_from_perc), play PIANO
 * (tools/gen_samples.py SMP_SET_ORIG); DRUM KIT 1..3, once HAND CYM H+CYM, play 66 10 77 (eng_drum.c DK_PLAYS).
 * It shows the original's name; knobs step over it and the editor's SET lands on the original. -> the value v
 * stands for */
static int32_t enum_orig(const param_desc_t *d, int32_t v)
{
    if (d->names == N_DRUM_KIT)
        return v >= 0 && v < DK_COUNT ? (int32_t)DK_PLAYS[v] : v;
    return d->names == SMP_ALL_NAMES && v >= 0 && v < SMP_NSETS ? SMP_SET_ORIG[v] : v;
}

/* a stored value as the parameter takes it (projects, user presets, motion): inside d's range, and a retired
 * DRUM KIT (1..3) as the kit it plays, so KIT never holds one again. (SAMPLE / GRAIN's aliases keep their
 * number: they are what the sound was saved with, and play the original anyway.) FM6's SLOT is never stored as a
 * bank slot: 9..40 (1.4.1's B1..B32; 1.0.2's B1..B27 were 8..34) is 8, OWN, and the patch comes with what is loaded */
static int32_t param_fit(const param_desc_t *d, int32_t v)
{
    v = clamp(v, d->min, d->max);
    if (d->names == N_FM6_PATCH)
        return v > (int32_t)FM6_OWN
#if FELUCCA_UNLEASHED
               && fm6_pack_slot(v) < 0
#endif
               ? (int32_t)FM6_OWN : v;
    return d->names == N_DRUM_KIT ? enum_orig(d, v) : v;
}

/* v is a value a knob passes over: an alias, or one of FM6's bank slots without a voice */
static int enum_skip(const param_desc_t *d, int32_t v)
{
    return enum_orig(d, v) != v || (d->names == N_FM6_PATCH && !fm6_slot_ok(v));
}
/* a knob moved an F_ENUM from `from` to v: past any value it skips in that direction; with none left to the end, the
 * last one it does not skip on the way from `from` (else `from`) */
static int32_t enum_step(const param_desc_t *d, int32_t from, int32_t v)
{
    int32_t dir = v > from ? 1 : -1, w = v;
    while (w != from && enum_skip(d, w))
        w = w + dir > d->max || w + dir < d->min ? from : w + dir;
    while (w == from && v != from && enum_skip(d, v))
        v -= dir;
    return w == from ? v : w;
}

/* #48: the note divisions in the order of their length, longest first (triplets between their neighbours), on the
 * knobs and the gauges; the stored values (N_DIV, N_SLDIV indices: projects, presets, the editor protocol) stay.
 * -> the shown order of d's values (index: position, entry: value), 0 = the values' own order */
static const uint8_t DIV_ORDER[10] = {9, 8, 7, 6, 0, 1, 4, 2, 5, 3};   /* 4BAR 2BAR 1/1 1/2 1/4 1/8 8T 1/16 16T 1/32 */
static const uint8_t SLDIV_ORDER[6] = {0, 3, 1, 4, 2, 5};              /* 1/8 8T 1/16 16T 1/32 32T */
#if FELUCCA_UNLEASHED
static const uint8_t DTIME_ORDER[25] = {9, 8, 7, 6, 12, 0, 10, 1, 11, 4, 2, 5, 3,
                                        24, 23, 22, 21, 20, 19, 18, 17, 16, 15, 14, 13};
#else
static const uint8_t DTIME_ORDER[13] = {9, 8, 7, 6, 12, 0, 10, 1, 11, 4, 2, 5, 3};   /* 4BAR 2BAR 1/1 1/2 1/4D 1/4 1/8D
                                                                                      * 1/8 1/16D 8T 1/16 16T 1/32 */
#endif
static const uint8_t *enum_order(const param_desc_t *d)
{
    return d->names == N_DIV ? DIV_ORDER : d->names == N_SLDIV ? SLDIV_ORDER : d->names == N_DTIME ? DTIME_ORDER : 0;
}
static int32_t enum_rank(const param_desc_t *d, int32_t v)   /* v's place in the shown order (+ min): the gauges */
{
    const uint8_t *o = enum_order(d);
    int32_t r;
    for (r = 0; o && r < d->max - d->min; r++)
        if (o[r] == v - d->min)
            break;
    return o ? r + d->min : v;
}
/* a knob turned `steps` (signed) from v: clamped, over the shown order, past aliases (enum_step) */
static int32_t param_turn(const param_desc_t *d, int32_t v, int32_t steps)
{
    const uint8_t *o = enum_order(d);
    if (o)
        return o[clamp(enum_rank(d, v) - d->min + steps, 0, d->max - d->min)] + d->min;
    if (d->names == ESYNC_NAMES) {                    /* ENV SYNC: a note value a step (the first value showing it) */
        int32_t k = clamp((int32_t)esync_idx(v) + steps, 0, ESYNC_N - 1);
        return (k * 128 + ESYNC_N - 1) / ESYNC_N;
    }
    return enum_step(d, v, clamp(v + steps, d->min, d->max));
}

static uint8_t fmt_named;        /* the last param_format was a name (F_ENUM, even "4"): ui_draw.c's digits do not roll it */

/* value string (<= 5 chars) and unit for a parameter value */
static void param_format(const param_desc_t *d, int32_t v, char *val, const char **unit)
{
    *unit = "";
    fmt_named = d->fmt == F_ENUM;
    switch (d->fmt) {
    case F_PCT:                                     /* a 0..100 range (SWG) is its value, others a share of 127 */
        fmt_int(val, d->max == 100 ? v : (v * 100 + 63) / 127);
        *unit = "%";
        break;
    case F_INVPCT:
        fmt_int(val, (d->max - clamp(v, d->min, d->max)) * 100 / (d->max - d->min));
        *unit = "%";
        break;
    case F_BIPCT:                                   /* -64..63 as -100..+100 % (1.5.5, #199: each side over its own
                                                     * range; up to 1.5.1 / 64 both ways, the top read +98) */
        fmt_int(val, v * 100 / 64);
        if (v > 0) {
            char t[8];
            fmt_int(t, v * 100 / 63);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "%";
        break;
    case F_TIME: {
        uint32_t ms10 = TIME_MS_X10[v & 127];
        if (ms10 < 100u) {
            fmt_fix(val, (int32_t)ms10, 1);
            *unit = "ms";
        } else if (ms10 < 10000u) {
            fmt_int(val, (int32_t)((ms10 + 5u) / 10u));
            *unit = "ms";
        } else {
            fmt_fix(val, (int32_t)(ms10 / 100u), 2);
            if (ms10 >= 100000u)
                fmt_fix(val, (int32_t)(ms10 / 1000u), 1);
            *unit = "s";
        }
        break;
    }
    case F_LFOHZ: {
        uint32_t h = LFO_HZ_X100[v & 127];
        if (h < 1000u)
            fmt_fix(val, (int32_t)h, 2);
        else
            fmt_fix(val, (int32_t)(h / 10u), 1);
        *unit = "Hz";
        break;
    }
    case F_CUTOFF: {
        uint32_t h = CUTOFF_HZ[v & 127];
        if (h < 1000u) {
            fmt_int(val, (int32_t)h);
            *unit = "Hz";
        } else {
            fmt_fix(val, (int32_t)(h / 100u), 1);
            *unit = "kHz";
        }
        break;
    }
    case F_DB:
        if (v <= 0) {
            str_cpy(val, "OFF", 6);
        } else {
#if FELUCCA_UNLEASHED
            fmt_fix(val, ul_level_db10(v), 1);
#else
            fmt_fix(val, LEVEL_DB_X10[v], 1);
#endif
            *unit = "dB";
        }
        break;
    case F_SEMI:
        fmt_int(val, v);
        if (v > 0) {
            char t[8];
            fmt_int(t, v);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "st";
        break;
    case F_ENUM:
        str_cpy(val, d->names[v < d->min ? d->min : v > d->max ? d->max : v], 7);
        if (d->unit)
            *unit = d->unit;
        break;
    case F_BPM:
        fmt_int(val, v);
        *unit = "BPM";
        break;
    case F_NOTE:
#if FELUCCA_UNLEASHED
        if (d == &GP[G_INFO]) {
            int32_t mn = PARTS_SPLIT_BASE + clamp(v, -36, 36);
            uint32_t pc = (uint32_t)mn % 12u, len = 0;
            const char *nm = N_NOTE[pc];
            while (nm[len] && len < 4u) {
                val[len] = nm[len];
                len++;
            }
            fmt_int(val + len, mn / 12 - 1);
            fmt_named = 1;
            break;
        }
#endif
        str_cpy(val, N_NOTE[v % 12], 7);
        break;
    case F_ONOFF:
        str_cpy(val, N_ONOFF[v ? 1 : 0], 7);
        break;
    case F_STEPS:
        fmt_int(val, v);
        *unit = "STEP";
        break;
    default:
        if (d->names) {                               /* F_INT with a 0-terminated name list: the range */
            uint32_t k = 0;                           /* split evenly over the names (engine desc hooks) */
            while (d->names[k])
                k++;
            str_cpy(val, d->names[(uint32_t)(clamp(v, d->min, d->max) - d->min) * k / (uint32_t)(d->max - d->min + 1)], 7);
        } else {
            fmt_int(val, v);
        }
        if (d->unit)
            *unit = d->unit;
        break;
    }
}

/* ------------------------------------------------------------ pages --- */
enum { FAM_HOME, FAM_ENV, FAM_LFO, FAM_FX, FAM_SCL, FAM_EDIT, FAM_GLO, FAM_SAVE, FAM_ARP, FAM_SEQ, FAM_TRK,
       FAM_COUNT };
enum { SC_TRACK, SC_GLOBAL, SC_ENGINE, SC_STEP, SC_TRK };   /* SC_TRK: the TRACKS page (ui_input.c tracks_edit) */
#define TS_PAGES_IN_PARAMS 1
#define UL_MODPRO_PAGES_IN_PARAMS 1
#define UL_VAPRO_PAGES_IN_PARAMS 1
#define UL_WAVE_PRO_PAGES_IN_PARAMS 1
#define UL_WAYPOINTS_PAGES_IN_PARAMS 1
enum { GR_NONE, GR_ADSR, GR_LFO, GR_STEPS, GR_ARP, GR_SCALE, GR_FX, GR_ROLL, GR_BROWSE, GR_SLOTS, GR_USER, GR_TRK,
       GR_SLCR, GR_MOD, GR_PATS, GR_SONG, GR_TOOLS, GR_CHORD, GR_SLICES, GR_EVENTS,
       GR_FMOP, GR_FMOP2, GR_FMENV, GR_INS,
       GR_P5OSC, GR_P5FLT, GR_P5ENV, GR_P5MOD, GR_QGDLY, GR_MIFX, GR_GEN, GR_GEN2, GR_AFTER,
       GR_LFO2A, GR_LFO2B, GR_CEXT, GR_CAP, GR_PARTS, GR_PARTS2,
       GR_FILES, GR_INS2, GR_INS2M, GR_MORPH,
       GR_SUB, GR_TWIN1, GR_TWIN2, GR_VOICE4, GR_CYC1, GR_CYC2,
       GR_DLY3, GR_MAS2, GR_MAC1, GR_MAC2,
       GR_FUMI_TUN, GR_FUMI_MIC, GR_FUMI_ART, GR_FUMI_BND, GR_FUMI_ARP,
       GR_SK_NOTES, GR_SK_FEEL, GR_SK_TAKE, GR_SK_LANE, GR_SK_ENV2,
       GR_SK_STRUM, GR_SK_FOL, GR_SK_SONG, GR_SK_OPS,
       GR_TS_GEN, GR_TS_GEN2, GR_TS_SEVO, GR_TS_TWK1, GR_TS_TWK2,
       GR_TS_CORDS, GR_TS_ORG, GR_TS_PIECE, GR_TS_LONG, GR_TS_MAKE,
       GR_TS_LAND, GR_TS_SCL,
       GR_SMAT, GR_SMGRID, GR_OPQ,
       GR_AR_FM, GR_TIDES,
       GR_SHAPER, GR_MSEG, GR_MLANES, GR_SPICE,
       GR_DUAL_A, GR_DUAL_B,
       GR_XYZ, GR_XYZ_MAP, GR_VOCOD,
       GR_INS3, GR_INS3M, GR_BFIND, GR_FILT, GR_TS_MIX, GR_ARP_PRO, GR_ARP_SEQ,
       GR_VOICE5, GR_LFO_STEP, GR_MAC3, GR_ARP_TAP, GR_CLOCK,
       GR_TS_FORM, GR_TS_LEN, GR_TS_TIMING, GR_TS_ENERGY,
       GR_TS_MATRIX, GR_TS_KEY, GR_TS_CHAIN, GR_TS_PERF,
       GR_KOMPLEX, GR_NLOCK, GR_FFT_SPEC, GR_DIGI_FRM, GR_PLAITS_PRO, GR_BRAIDS_PRO,
       GR_VAPRO_PRO, GR_WAVE_PRO, GR_WAYPNTS, GR_H8_TMPL, GR_TAPE_MOT, GR_ARP2, GR_VITALIS, GR_GEN3, GR_GEN4, GR_FAUNA_PRO,
       GR_BB_EXPR, GR_ATTR_MOD, GR_MIDI_LIB, GR_MIDI_MIX, GR_MIDI_SEQ,
       GR_WAVESCAN, GR_DUELL_VA, GR_FEM3D, GR_TUBE_RACK, GR_SPATIAL, GR_XMORPH, GR_FL_AUTO, GR_ADD_PRO,
       GR_WSEQ_USR, GR_SLICE_PRO, GR_SEEDS_PRO, GR_VEC_ENV, GR_B3_BARS, GR_SUBH_DIV,
       GR_SURGE_SCN, GR_VOX_SATB, GR_MODX_PB, GR_FAUNA_EXT, GR_VTL_WARPB, GR_MRD_TRAJ,
       GR_J106_PRO, GR_GTR_ARTIC, GR_FLAV_LOCK,
       GR_FM6_DX7, GR_GEN_EDIT
}; /* (+ Skiff..Wave4 + v5.47..v5.57) */

typedef struct {
    const char *title;
    uint8_t fam, scope, graph;
    uint8_t id[4];               /* param ids; 0xFF = empty slot */
    uint8_t eng;                 /* 0 = any engine; else only engine eng - 1 */
} page_t;

static const page_t PAGES[] = {
    /* 1. ENVELOPES (Amp -> Dest -> Mod Env 2 -> Cycle -> MSEG -> Audio-Rate Tides2) */
    {"ENV", FAM_ENV, SC_TRACK, GR_ADSR, {P_ATK, P_DEC, P_SUS, P_REL}},
    {"ENV DEST", FAM_ENV, SC_TRACK, GR_NONE, {P_ED_FLT, P_ED_PIT, P_ED_SHP, P_ESYNC}},
#if FELUCCA_UNLEASHED
    {"ENV 2", FAM_ENV, SC_TRACK, GR_SK_ENV2, {0xFF, 0xFF, 0xFF, 0xFF}},     /* Skiff ENV 2 ADSR -> MOD MS_ENV2 */
    {"CYCLE", FAM_ENV, SC_TRACK, GR_CYC1, {0xFF, 0xFF, 0xFF, 0xFF}},        /* DUELL Per-Voice Cycle Env */
    {"CYCLE 2", FAM_ENV, SC_TRACK, GR_CYC2, {0xFF, 0xFF, 0xFF, 0xFF}},      /* DUELL Cycle Env Sync */
    {"MSEG", FAM_ENV, SC_TRACK, GR_MSEG, {0xFF, 0xFF, 0xFF, 0xFF}},         /* Loopable 8-Point MSEG */
    {"TIDES 2", FAM_ENV, SC_TRACK, GR_TIDES, {0xFF, 0xFF, 0xFF, 0xFF}},     /* Tides2 Slope Generator (Audio-Rate kHz) */
#endif
    /* 2. LFOs & MODULATION MATRIX (LFO1 -> LFO2/LFO B -> Shaper -> LFO Step -> Komplex -> Matrices) */
    {"LFO", FAM_LFO, SC_TRACK, GR_LFO, {P_LRATE, P_LWAVE, P_LPHASE, P_LFADE}},
    {"LFO 2", FAM_LFO, SC_TRACK, GR_LFO, {P_LSYNC, P_LTRIG, P_LPOL, 0xFF}},
    {"LFO DEST", FAM_LFO, SC_TRACK, GR_NONE, {P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LD_AMP}},
#if FELUCCA_UNLEASHED
    {"LFO 2A", FAM_LFO, SC_TRACK, GR_LFO2A, {0xFF, 0xFF, 0xFF, 0xFF}},       /* Independent LFO 2: RATE WAVE PHS FADE */
    {"LFO 2B", FAM_LFO, SC_TRACK, GR_LFO2B, {0xFF, 0xFF, 0xFF, 0xFF}},       /* Independent LFO 2: SYNC TRIG POL -- */
    {"LFO B", FAM_LFO, SC_TRACK, GR_NONE, {P_FM1_LEVEL, P_FM2_LEVEL, P_FM3_LEVEL, 0xFF}, ENGI_P600 + 1u},
    {"SHAPER", FAM_LFO, SC_TRACK, GR_SHAPER, {0xFF, 0xFF, 0xFF, 0xFF}},      /* 16-Node Custom LFO Shaper (LFO1 & LFO2) */
    {"LFO STEP", FAM_LFO, SC_TRACK, GR_LFO_STEP, {0xFF, 0xFF, 0xFF, 0xFF}},  /* L5 64-Step LFO + Semi + Stagger + EnvLoop */
    {"KOMPLEX", FAM_LFO, SC_TRACK, GR_KOMPLEX, {0xFF, 0xFF, 0xFF, 0xFF}},    /* Komplex Morph LFO 3/4 + Flavour */
#endif
    {"MOD", FAM_LFO, SC_TRACK, GR_MOD, {0xFF, P_M1SRC, P_M1DST, P_M1AMT}},
#if FELUCCA_UNLEASHED
    {"MOD 40", FAM_LFO, SC_TRACK, GR_SMAT, {0xFF, 0xFF, 0xFF, 0xFF}},        /* 40-Slot Super-Matrix Slot/Src/Dst/Amt */
    {"MOD ADV", FAM_LFO, SC_TRACK, GR_SMGRID, {0xFF, 0xFF, 0xFF, 0xFF}},     /* Super-Matrix Curve/Polar/CTRL + MPE Scope */
    {"CORDS", FAM_LFO, SC_TRACK, GR_TS_CORDS, {0xFF, 0xFF, 0xFF, 0xFF}},     /* Tessera Modular CORDS + MOD SCOPE */
    {"TIDE SWM", FAM_LFO, SC_TRACK, GR_TS_ORG, {0xFF, 0xFF, 0xFF, 0xFF}},    /* Tessera TIDE 1..3 + SWARM 1..8 + BUS A/B */
    {"MATRIX", FAM_LFO, SC_TRACK, GR_TS_MATRIX, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera 4x4 Track Mod Matrix */
    {"NOTE LOCK", FAM_LFO, SC_TRACK, GR_NLOCK, {0xFF, 0xFF, 0xFF, 0xFF}},    /* Per-Note MIDI Parameter Locks */
#endif
    /* 3. EFFECTS SIGNAL CHAIN (Track Sends -> Insert 1/2/3 -> Vocoder/Slicer -> Chorus -> MI FX -> Delays -> Reverb/After -> Master) */
    {"FX", FAM_FX, SC_TRACK, GR_FX, {P_DIST, P_CHOR, P_DLY, P_REV}},
    {"INSERT", FAM_FX, SC_TRACK, GR_INS, {P_ITYPE, P_IA, P_IB, P_IC}},
#if FELUCCA_UNLEASHED
    {"INSRT 1M", FAM_FX, SC_TRACK, GR_INS, {P_IMIX, 0xFF, 0xFF, 0xFF}},     /* Insert 1 Mix + Track DJ Filter */
    {"INSERT 2", FAM_FX, SC_TRACK, GR_INS2, {0xFF, 0xFF, 0xFF, 0xFF}},       /* Second serial per-track insert */
    {"INSRT 2M", FAM_FX, SC_TRACK, GR_INS2M, {0xFF, 0xFF, 0xFF, 0xFF}},      /* INSERT 2 dry/wet MIX */
    {"INSERT 3", FAM_FX, SC_TRACK, GR_INS3, {0xFF, 0xFF, 0xFF, 0xFF}},       /* Third serial per-track insert */
    {"INSRT 3M", FAM_FX, SC_TRACK, GR_INS3M, {0xFF, 0xFF, 0xFF, 0xFF}},      /* INSERT 3 dry/wet MIX */
    {"VOCODER", FAM_FX, SC_TRACK, GR_VOCOD, {0xFF, 0xFF, 0xFF, 0xFF}},       /* MI 20-Band Vocoder */
    {"SLICER", FAM_FX, SC_TRACK, GR_SLCR, {P_SLCR, P_SLPAT, P_SLRATE, P_SLDEPTH}},
    {"CHORUS", FAM_FX, SC_GLOBAL, GR_NONE, {G_CRATE, G_CDEPTH, 0xFF, 0xFF}},
    {"MI FX", FAM_FX, SC_GLOBAL, GR_MIFX, {0xFF, 0xFF, 0xFF, 0xFF}},         /* Clouds/Beads pitch/dens/pos/freeze */
    {"DLY", FAM_FX, SC_GLOBAL, GR_NONE, {G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX}},
    {"DLY 2", FAM_FX, SC_GLOBAL, GR_QGDLY, {0xFF, 0xFF, 0xFF, 0xFF}},        /* Quantum GammaWave extended delay */
    {"DLY 3", FAM_FX, SC_GLOBAL, GR_DLY3, {0xFF, 0xFF, 0xFF, 0xFF}},         /* EV RAND / OCT+ */
    {"REVERB", FAM_FX, SC_GLOBAL, GR_NONE, {G_RTYPE, G_RSIZE, G_RDAMP, 0xFF}},
    {"AFTER", FAM_FX, SC_GLOBAL, GR_AFTER, {0xFF, 0xFF, 0xFF, 0xFF}},        /* Post-rev Afterburner 10..60s */
    {"MASTER", FAM_FX, SC_GLOBAL, GR_NONE, {G_DRLVL, G_DRREV, 0xFF, 0xFF}},
    {"MASTER 2", FAM_FX, SC_GLOBAL, GR_MAS2, {0xFF, 0xFF, 0xFF, 0xFF}},      /* DUCK SRC / CH / NOTE */
    {"FFT SPEC", FAM_FX, SC_GLOBAL, GR_FFT_SPEC, {0xFF, 0xFF, 0xFF, 0xFF}},  /* Real-Time 480x360 FFT Analyzer */
    {"TUBE RACK", FAM_FX, SC_TRACK, GR_TUBE_RACK, {0xFF, 0xFF, 0xFF, 0xFF}}, /* v5.47 ADAA1/ADAA2 Tube Processor */
    {"SPATIAL", FAM_FX, SC_TRACK, GR_SPATIAL, {0xFF, 0xFF, 0xFF, 0xFF}},     /* v5.47 FOA ACN/SN3D & VBAP 2D */
#else
    {"INSERT 2", FAM_FX, SC_TRACK, GR_INS, {P_IMIX, 0xFF, 0xFF, 0xFF}},
    {"SLICER", FAM_FX, SC_TRACK, GR_SLCR, {P_SLCR, P_SLPAT, P_SLRATE, P_SLDEPTH}},
    {"DLY", FAM_FX, SC_GLOBAL, GR_NONE, {G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX}},
    {"REVERB", FAM_FX, SC_GLOBAL, GR_NONE, {G_RTYPE, G_RSIZE, G_RDAMP, 0xFF}},
    {"CHORUS", FAM_FX, SC_GLOBAL, GR_NONE, {G_CRATE, G_CDEPTH, 0xFF, 0xFF}},
#endif
    /* 4. SCALES, CHORDS & TUNING (Scale -> Chord -> Ext -> Tuning -> Microtonal -> Strum -> Follow) */
    {"SCL", FAM_SCL, SC_TRACK, GR_SCALE, {P_ROOT, P_SCALE, P_QUANT, P_TRANS}},
#if FELUCCA_UNLEASHED
    {"CHORD", FAM_SCL, SC_TRACK, GR_CHORD, {P_CHRD, P_VOIC, P_LATCH, 0xFF}},
    {"EXT", FAM_SCL, SC_TRACK, GR_CEXT, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"TUNING", FAM_SCL, SC_TRACK, GR_FUMI_TUN, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MICRO", FAM_SCL, SC_TRACK, GR_FUMI_MIC, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MICRO 77", FAM_SCL, SC_TRACK, GR_TS_SCL, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"KEY", FAM_SCL, SC_TRACK, GR_TS_KEY, {0xFF, 0xFF, 0xFF, 0xFF}},         /* Tessera Key Link Scale Coupling */
    {"STRUM", FAM_SCL, SC_TRACK, GR_SK_STRUM, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"FOLLOW", FAM_SCL, SC_TRACK, GR_SK_FOL, {0xFF, 0xFF, 0xFF, 0xFF}},
#else
    {"CHORD", FAM_SCL, SC_TRACK, GR_CHORD, {P_CHRD, P_VOIC, 0xFF, 0xFF}},
#endif
    /* 5. SOUND SYNTHESIS SIGNAL FLOW (Oscillators -> Sub/Dual Eng -> Mix -> Filter/Twin ZDF/Audio FM -> Engine Deep Edit -> Articulation/Bend/Voice -> Out) */
    {"EDIT 1", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E0, P_E1, P_E2, P_E3}},
    {"EDIT 2", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E4, P_E5, P_E6, P_E7}},
#if FELUCCA_UNLEASHED
    {"OSC 2", FAM_EDIT, SC_TRACK, GR_NONE, {P_FM2_ATK, P_FM2_DEC, P_FM2_SUS, P_FM2_REL}, ENGI_P600 + 1u},
    {"P5 OSC", FAM_EDIT, SC_TRACK, GR_P5OSC, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"LANES", FAM_EDIT, SC_TRACK, GR_NONE, {P_LN0, P_LN1, P_LN2, P_LN3}},
    {"LANES 2", FAM_EDIT, SC_TRACK, GR_NONE, {P_LN4, P_LN5, P_LN6, P_LN7}},
    {"SLICES", FAM_EDIT, SC_TRACK, GR_SLICES, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"SUB OSC", FAM_EDIT, SC_TRACK, GR_SUB, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"DUAL ENG", FAM_EDIT, SC_TRACK, GR_DUAL_A, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"DUAL MOD", FAM_EDIT, SC_TRACK, GR_DUAL_B, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MIXER", FAM_EDIT, SC_TRACK, GR_NONE, {P_E6, P_GLIDE, P_VOICE, P_FM4_LEVEL}, ENGI_P600 + 1u},
    {"LANE MIX", FAM_EDIT, SC_TRACK, GR_SK_LANE, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"FILTER", FAM_EDIT, SC_TRACK, GR_FILT, {P_FTYPE, P_E4, P_E5, P_E7}},
    {"FILTER", FAM_EDIT, SC_TRACK, GR_NONE, {P_E4, P_E5, P_E7, P_FM3_REL}, ENGI_P600 + 1u},
    {"P5 FLT", FAM_EDIT, SC_TRACK, GR_P5FLT, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"FLT ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM1_ATK, P_FM1_DEC, P_FM1_SUS, P_FM1_REL}, ENGI_P600 + 1u},
    {"TWIN FLT", FAM_EDIT, SC_TRACK, GR_TWIN1, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"TWIN 2/2", FAM_EDIT, SC_TRACK, GR_TWIN2, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"DUELL VA", FAM_EDIT, SC_TRACK, GR_DUELL_VA, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"FEM 3D", FAM_EDIT, SC_TRACK, GR_FEM3D, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"AUDIO FM", FAM_EDIT, SC_TRACK, GR_AR_FM, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"DIGI FRM", FAM_EDIT, SC_TRACK, GR_DIGI_FRM, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"POLY MOD", FAM_EDIT, SC_TRACK, GR_NONE, {P_FM3_ATK, P_FM3_DEC, P_FM3_SUS, 0xFF}, ENGI_P600 + 1u},
    {"EXTRAS", FAM_EDIT, SC_TRACK, GR_NONE, {P_FM4_ATK, P_M4AMT, P_M3AMT, P_DETUNE}, ENGI_P600 + 1u},
    {"EXTRAS 2", FAM_EDIT, SC_TRACK, GR_NONE, {P_FM4_DEC, P_FM4_SUS, P_FM4_REL, P_FTYPE}, ENGI_P600 + 1u},
    {"P5 ENV", FAM_EDIT, SC_TRACK, GR_P5ENV, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"P5 MOD", FAM_EDIT, SC_TRACK, GR_P5MOD, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"OPERATOR", FAM_EDIT, SC_TRACK, GR_FMOP, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"OP ENV", FAM_EDIT, SC_TRACK, GR_FMENV, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"OPERATOR 2", FAM_EDIT, SC_TRACK, GR_FMOP2, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"ALL OPS", FAM_EDIT, SC_TRACK, GR_SK_OPS, {0xFF, 0xFF, 0xFF, 0xFF}, ENGI_FM6 + 1u},
    {"PLAITS+", FAM_EDIT, SC_TRACK, GR_PLAITS_PRO, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"BRAIDS+", FAM_EDIT, SC_TRACK, GR_BRAIDS_PRO, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"VA PRO+", FAM_EDIT, SC_TRACK, GR_VAPRO_PRO, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"WAVE+", FAM_EDIT, SC_TRACK, GR_WAVE_PRO, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"H8 MACRO", FAM_EDIT, SC_TRACK, GR_H8_TMPL, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"FAUNA+", FAM_EDIT, SC_TRACK, GR_FAUNA_PRO, {P_E0, P_E1, P_E2, P_E3}, ENGI_FAUNA + 1u},
    {"VITALIS", FAM_EDIT, SC_TRACK, GR_VITALIS, {P_E1, P_E2, P_E3, P_E4}, ENGI_VITALIS + 1u},
    {"WAVESCAN", FAM_EDIT, SC_TRACK, GR_WAVESCAN, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"ADD PRO", FAM_EDIT, SC_ENGINE, GR_ADD_PRO, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"WSEQ USR", FAM_EDIT, SC_ENGINE, GR_WSEQ_USR, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"SLICE PRO", FAM_EDIT, SC_ENGINE, GR_SLICE_PRO, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"SEEDS PRO", FAM_EDIT, SC_ENGINE, GR_SEEDS_PRO, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"VEC ENV", FAM_EDIT, SC_ENGINE, GR_VEC_ENV, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"B3 BARS", FAM_EDIT, SC_ENGINE, GR_B3_BARS, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"SUBH DIV", FAM_EDIT, SC_ENGINE, GR_SUBH_DIV, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"SURGE SCN", FAM_EDIT, SC_ENGINE, GR_SURGE_SCN, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"VOX SATB", FAM_EDIT, SC_ENGINE, GR_VOX_SATB, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MODX BAY", FAM_EDIT, SC_ENGINE, GR_MODX_PB, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"FAUNA EXT", FAM_EDIT, SC_ENGINE, GR_FAUNA_EXT, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"VTL WARPB", FAM_EDIT, SC_ENGINE, GR_VTL_WARPB, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MRD TRAJ", FAM_EDIT, SC_ENGINE, GR_MRD_TRAJ, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"J106 PRO", FAM_EDIT, SC_ENGINE, GR_J106_PRO, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"GTR ARTIC", FAM_EDIT, SC_ENGINE, GR_GTR_ARTIC, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"FLAV LOCK", FAM_EDIT, SC_TRACK, GR_FLAV_LOCK, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"BB EXPR", FAM_EDIT, SC_TRACK, GR_BB_EXPR, {P_E0, P_E1, P_E3, P_E4}, ENGI_BYTEBEAT + 1u},
    {"CHAOS MOD", FAM_EDIT, SC_TRACK, GR_ATTR_MOD, {P_E0, P_E1, P_E2, P_E3}, ENGI_ATTRACTOR + 1u},
    {"OP1 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM1_ATK, P_FM1_DEC, P_FM1_SUS, P_FM1_REL}},
    {"OP2 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM2_ATK, P_FM2_DEC, P_FM2_SUS, P_FM2_REL}},
    {"OP3 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM3_ATK, P_FM3_DEC, P_FM3_SUS, P_FM3_REL}},
    {"OP4 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM4_ATK, P_FM4_DEC, P_FM4_SUS, P_FM4_REL}},
    {"OP LEVEL", FAM_EDIT, SC_TRACK, GR_NONE, {P_FM1_LEVEL, P_FM2_LEVEL, P_FM3_LEVEL, P_FM4_LEVEL}},
    {"DX7 BANK", FAM_EDIT, SC_TRACK, GR_FM6_DX7, {0xFF, 0xFF, 0xFF, 0xFF}, ENGI_FM6 + 1u},
    {"FUMI ART", FAM_EDIT, SC_TRACK, GR_FUMI_ART, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"FUMI BND", FAM_EDIT, SC_TRACK, GR_FUMI_BND, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"VOICE", FAM_EDIT, SC_TRACK, GR_NONE, {P_VOICE, P_GLIDE, P_GLMODE, P_PRIO}},
    {"VOICE 2", FAM_EDIT, SC_TRACK, GR_NONE, {P_ALLOC, P_DETUNE, P_PAN, P_MUTE}},
    {"VOICE 3", FAM_EDIT, SC_TRACK, GR_NONE, {P_SPRD, P_ATSNS, P_ATDST, P_ATAMT}},
    {"VOICE 4", FAM_EDIT, SC_TRACK, GR_VOICE4, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"VOICE PRO", FAM_EDIT, SC_TRACK, GR_VOICE5, {0xFF, 0xFF, 0xFF, 0xFF}},
#else
    {"FILTER", FAM_EDIT, SC_TRACK, GR_NONE, {P_FTYPE, P_E4, P_E5, P_E7}},
    {"LANES", FAM_EDIT, SC_TRACK, GR_NONE, {P_LN0, P_LN1, P_LN2, P_LN3}},
    {"LANES 2", FAM_EDIT, SC_TRACK, GR_NONE, {P_LN4, P_LN5, P_LN6, P_LN7}},
    {"SLICES", FAM_EDIT, SC_TRACK, GR_SLICES, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"OPERATOR", FAM_EDIT, SC_TRACK, GR_FMOP, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"OP ENV", FAM_EDIT, SC_TRACK, GR_FMENV, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"OPERATOR 2", FAM_EDIT, SC_TRACK, GR_FMOP2, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"OP1 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM1_ATK, P_FM1_DEC, P_FM1_SUS, P_FM1_REL}},
    {"OP2 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM2_ATK, P_FM2_DEC, P_FM2_SUS, P_FM2_REL}},
    {"OP3 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM3_ATK, P_FM3_DEC, P_FM3_SUS, P_FM3_REL}},
    {"OP4 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM4_ATK, P_FM4_DEC, P_FM4_SUS, P_FM4_REL}},
    {"OP LEVEL", FAM_EDIT, SC_TRACK, GR_NONE, {P_FM1_LEVEL, P_FM2_LEVEL, P_FM3_LEVEL, P_FM4_LEVEL}},
    {"DX7 BANK", FAM_EDIT, SC_TRACK, GR_FM6_DX7, {0xFF, 0xFF, 0xFF, 0xFF}, ENGI_FM6 + 1u},
    {"VOICE", FAM_EDIT, SC_TRACK, GR_NONE, {P_VOICE, P_GLIDE, P_GLMODE, P_PRIO}},
    {"VOICE 2", FAM_EDIT, SC_TRACK, GR_NONE, {P_ALLOC, P_DETUNE, P_PAN, P_MUTE}},
    {"VOICE 3", FAM_EDIT, SC_TRACK, GR_NONE, {P_SPRD, P_ATSNS, P_ATDST, P_ATAMT}},
#endif
    /* 6. GLOBAL SONG / ARRANGEMENT */
    {"SONG", FAM_GLO, SC_GLOBAL, GR_SONG, {0xFF, 0xFF, 0xFF, 0xFF}},
#if FELUCCA_UNLEASHED
    {"SONG SND", FAM_GLO, SC_GLOBAL, GR_SK_SONG, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"PIECE", FAM_GLO, SC_GLOBAL, GR_TS_PIECE, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"CHAIN", FAM_GLO, SC_GLOBAL, GR_TS_CHAIN, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"ENTRIES", FAM_GLO, SC_GLOBAL, GR_TS_LONG, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"ENERGY", FAM_GLO, SC_GLOBAL, GR_TS_ENERGY, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"GENERATE", FAM_GLO, SC_GLOBAL, GR_TS_MAKE, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"LANDSCPE", FAM_GLO, SC_GLOBAL, GR_TS_LAND, {0xFF, 0xFF, 0xFF, 0xFF}},
#endif
    /* 7. LIBRARY, PRESET BROWSER (A-Z + 4-CHAR FIND) & PERFORMANCE HUBS */
    {"USER", FAM_SAVE, SC_GLOBAL, GR_USER, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"PRESETS", FAM_SAVE, SC_GLOBAL, GR_BROWSE, {0xFF, 0xFF, 0xFF, 0xFF}},
#if FELUCCA_UNLEASHED
    {"PRST FIND", FAM_SAVE, SC_GLOBAL, GR_BFIND, {0xFF, 0xFF, 0xFF, 0xFF}},
#endif
#if !FELUCCA_UNLEASHED
    {"PHRASES", FAM_SAVE, SC_GLOBAL, GR_PATS, {0xFF, 0xFF, 0xFF, 0xFF}},
#endif
    {"PROJECT", FAM_SAVE, SC_GLOBAL, GR_SLOTS, {G_SLOT, 0xFF, G_LOAD, G_SAVE}},
    {"TOOLS", FAM_SAVE, SC_GLOBAL, GR_TOOLS, {G_CLRSEQ, G_INITSND, 0xFF, 0xFF}},
#if FELUCCA_UNLEASHED
    {"FILES", FAM_SAVE, SC_GLOBAL, GR_FILES, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MORPH", FAM_SAVE, SC_TRACK, GR_MORPH, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"XMORPH", FAM_SAVE, SC_TRACK, GR_XMORPH, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MACROS", FAM_SAVE, SC_TRACK, GR_MAC1, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MACROS 2", FAM_SAVE, SC_TRACK, GR_MAC2, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MACROS 3", FAM_SAVE, SC_TRACK, GR_MAC3, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"PERF", FAM_SAVE, SC_GLOBAL, GR_TS_PERF, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"XYZ PAD", FAM_SAVE, SC_TRACK, GR_XYZ, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"XYZ MAP", FAM_SAVE, SC_TRACK, GR_XYZ_MAP, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"WAYPNTS", FAM_SAVE, SC_TRACK, GR_WAYPNTS, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"TAPE MOT", FAM_SAVE, SC_TRACK, GR_TAPE_MOT, {0xFF, 0xFF, 0xFF, 0xFF}},
#endif
    /* 8. ARPEGGIATOR */
    {"ARP", FAM_ARP, SC_TRACK, GR_ARP, {P_AMODE, P_ARATE, P_AOCT, P_AGATE}},
    {"ARP 2", FAM_ARP, SC_TRACK, GR_ARP2, {P_ASWING, P_APROB, P_AHOLD, P_AORDER}},
#if FELUCCA_UNLEASHED
    {"ARP 3", FAM_ARP, SC_TRACK, GR_FUMI_ARP, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"ARP PRO", FAM_ARP, SC_TRACK, GR_ARP_PRO, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"ARP SEQ", FAM_ARP, SC_TRACK, GR_ARP_SEQ, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"ARP TAP", FAM_ARP, SC_TRACK, GR_ARP_TAP, {0xFF, 0xFF, 0xFF, 0xFF}},
#endif
    /* 9. SEQUENCER: 3 Contiguous Groups — G1:STEP -> G2:TESSERA -> G3:GEN LAB */
    /* 9A. Group 1: STEP / SKIFF */
    {"STEP", FAM_SEQ, SC_STEP, GR_ROLL, {0, 1, 2, 3}},
#if FELUCCA_UNLEASHED
    {"PATTERN", FAM_SEQ, SC_TRACK, GR_NONE, {P_SLEN, P_SDIV, P_SSWING, P_SGATE}},
#endif
    {"DETAIL", FAM_SEQ, SC_STEP, GR_ROLL, {0, 1, 2, 3}},
#if FELUCCA_UNLEASHED
    {"PHRASES", FAM_SEQ, SC_TRACK, GR_PATS, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"NOTES", FAM_SEQ, SC_TRACK, GR_SK_NOTES, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"FEEL", FAM_SEQ, SC_TRACK, GR_SK_FEEL, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"TAKE", FAM_SEQ, SC_TRACK, GR_SK_TAKE, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"AUTOMATION", FAM_SEQ, SC_TRACK, GR_EVENTS, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MOD LNS", FAM_SEQ, SC_TRACK, GR_MLANES, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"SPICE", FAM_SEQ, SC_TRACK, GR_SPICE, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"CAPTURE", FAM_SEQ, SC_TRACK, GR_CAP, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"CHNCE+TX", FAM_SEQ, SC_TRACK, GR_OPQ, {0xFF, 0xFF, 0xFF, 0xFF}},
    /* 9B. Group 2: TESSERA PRO */
    {"SEQ MIX", FAM_SEQ, SC_TRACK, GR_TS_MIX, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"LIVE GEN", FAM_SEQ, SC_TRACK, GR_TS_GEN, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"GEN MOD", FAM_SEQ, SC_TRACK, GR_TS_GEN2, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"EVOLVE", FAM_SEQ, SC_TRACK, GR_TS_SEVO, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"TWEAK", FAM_SEQ, SC_TRACK, GR_TS_TWK1, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"LOGIC", FAM_SEQ, SC_TRACK, GR_TS_TWK2, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"FORM", FAM_SEQ, SC_TRACK, GR_TS_FORM, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"LENGTH", FAM_SEQ, SC_TRACK, GR_TS_LEN, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"TIMING", FAM_SEQ, SC_TRACK, GR_TS_TIMING, {0xFF, 0xFF, 0xFF, 0xFF}},
    /* 9C. Group 3: GEN LAB */
    {"GEN", FAM_SEQ, SC_TRACK, GR_GEN, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"GEN 2", FAM_SEQ, SC_TRACK, GR_GEN2, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"GEN 3", FAM_SEQ, SC_TRACK, GR_GEN3, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"GEN 4", FAM_SEQ, SC_TRACK, GR_GEN4, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"GEN EDIT", FAM_SEQ, SC_TRACK, GR_GEN_EDIT, {0xFF, 0xFF, 0xFF, 0xFF}},
    /* 9D. Group 4: MIDI LIBRARY MANAGER (v5.32) */
    {"MIDI LIB", FAM_SEQ, SC_GLOBAL, GR_MIDI_LIB, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MIDI MIX", FAM_SEQ, SC_GLOBAL, GR_MIDI_MIX, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MIDI>SEQ", FAM_SEQ, SC_GLOBAL, GR_MIDI_SEQ, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"FL-AUTO", FAM_SEQ, SC_GLOBAL, GR_FL_AUTO, {0xFF, 0xFF, 0xFF, 0xFF}},
#else
    {"AUTOMATION", FAM_SEQ, SC_TRACK, GR_EVENTS, {0xFF, 0xFF, 0xFF, 0xFF}},
#endif
    /* 10. HOME CYCLE */
    {"MIXER", FAM_TRK, SC_TRK, GR_TRK, {0, 1, 2, 3}},
#if FELUCCA_UNLEASHED
    {"CLOCK", FAM_TRK, SC_GLOBAL, GR_CLOCK, {G_BPM, G_SWING, G_CLOCK, 0xFF}},
#else
    {"CLOCK", FAM_TRK, SC_GLOBAL, GR_NONE, {G_BPM, G_SWING, G_CLOCK, 0xFF}},
#endif
#if FELUCCA_UNLEASHED
    {"PARTS", FAM_TRK, SC_GLOBAL, GR_PARTS, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"PARTS 2", FAM_TRK, SC_GLOBAL, GR_PARTS2, {0xFF, 0xFF, 0xFF, 0xFF}},
#endif
};
#define NPAGES (sizeof(PAGES) / sizeof(PAGES[0]))
static uint8_t mod_ui_slot;      /* the MOD page: the matrix slot (0..3) KNOB 2..4 edit */

static const param_desc_t *page_desc(const page_t *pg, uint32_t slot, int16_t **valp)
{
    uint32_t id = pg->id[slot];
    if (id == 0xFFu) {
        *valp = 0;
        return 0;
    }
    if (pg->scope == SC_STEP || pg->scope == SC_TRK) {
        *valp = 0;
        return 0;
    }
    if (pg->scope == SC_GLOBAL) {
        *valp = &song.g[id];
        return &GP[id];
    }
    if (pg->graph == GR_MOD)                          /* SRC DST AMT of the slot shown */
        id += 3u * mod_ui_slot;
    *valp = &TSEL->p[id];
    return track_desc(TSEL, id);
}

#if FELUCCA_UNLEASHED
static volatile uint8_t ul_takeover_join;   /* 0 = JUMP (default), 1 = JOIN (soft takeover) */
typedef struct {
    int16_t deck_val;
    uint8_t have_deck;
    uint8_t caught;
} param_takeover_t;
static param_takeover_t param_to[NTRK][P_COUNT] __attribute__((section(".pool")));
static uint8_t *qr_persist_tab;             /* favorites.factory[ENGI_DIGITAL] when UI/persistence is present */

static void param_takeover_reset_track(uint32_t ti)
{
    uint32_t id;
    if (ti >= NTRK)
        return;
    for (id = 0; id < P_COUNT; id++)
        param_to[ti][id].caught = 0u;
}

static void param_takeover_reset_all(void)
{
    uint32_t ti;
    for (ti = 0; ti < NTRK; ti++)
        param_takeover_reset_track(ti);
}

static void param_deck_record(track_t *t, uint32_t id, int16_t val)
{
    uint32_t ti = (uint32_t)(t - trk);
    if (ti >= NTRK || id >= P_COUNT)
        return;
    param_to[ti][id].deck_val = val;
    param_to[ti][id].have_deck = 1u;
}

static int32_t param_takeover_abs(track_t *t, uint32_t id, int32_t incoming)
{
    uint32_t ti = (uint32_t)(t - trk);
    param_takeover_t *s;
    int32_t cur, prev;
    if (ti >= NTRK || id >= P_COUNT)
        return incoming;
    s = &param_to[ti][id];
    cur = t->p[id];
    if (!ul_takeover_join || s->caught) {
        s->deck_val = (int16_t)incoming;
        s->have_deck = 1u;
        s->caught = 1u;
        return incoming;
    }
    if (!s->have_deck) {
        s->deck_val = (int16_t)incoming;
        s->have_deck = 1u;
        if (incoming == cur) {
            s->caught = 1u;
            return incoming;
        }
        return cur;
    }
    prev = s->deck_val;
    s->deck_val = (int16_t)incoming;
    if (incoming == cur || (prev < cur && incoming >= cur) || (prev > cur && incoming <= cur)) {
        s->caught = 1u;
        return incoming;
    }
    return cur;
}

static int32_t param_takeover_step(track_t *t, uint32_t id, const param_desc_t *d, int32_t steps)
{
    uint32_t ti = (uint32_t)(t - trk);
    param_takeover_t *s;
    int32_t prev, next;
    if (!d || ti >= NTRK || id >= P_COUNT)
        return d ? param_turn(d, 0, steps) : 0;
    s = &param_to[ti][id];
    if (!ul_takeover_join || s->caught) {
        next = param_turn(d, t->p[id], steps);
        s->deck_val = (int16_t)next;
        s->have_deck = 1u;
        s->caught = 1u;
        return next;
    }
    prev = s->have_deck ? s->deck_val : d->def;
    next = param_turn(d, prev, steps);
    return param_takeover_abs(t, id, next);
}

/* JN-80 MANUAL workflow: apply current physical/UI knob deck values to active sound */
static void param_manual_snapshot(track_t *t)
{
    uint32_t ti = (uint32_t)(t - trk), id;
    if (!t || ti >= NTRK)
        return;
    for (id = 0; id < P_COUNT; id++) {
        param_takeover_t *s = &param_to[ti][id];
        if (s->have_deck) {
            const param_desc_t *d = track_desc(t, id);
            int32_t v = param_fit(d, s->deck_val);
            t->p[id] = (int16_t)v;
            s->deck_val = (int16_t)v;
        } else {
            s->deck_val = t->p[id];
            s->have_deck = 1u;
        }
        s->caught = 1u;
    }
    t->user = 0u;
}

/* Quick Recall 1-4 (slots 0..3 -> A/B/C/D): instant RAM + persistent settings preset+engine recall */
typedef struct {
    uint8_t valid;
    uint8_t engine;
    uint8_t preset;
    uint8_t user;
    int16_t p[P_COUNT];
} quick_recall_slot_t;
static quick_recall_slot_t qr_slots[4] __attribute__((section(".pool")));

static void quick_recall_save(uint32_t slot)
{
    uint32_t i;
    const track_t *t = TSEL;
    quick_recall_slot_t *q;
    if (slot >= 4u)
        return;
    q = &qr_slots[slot];
    q->valid = 1u;
    q->engine = eng_idx(t->eng_req);
    q->preset = t->preset;
    q->user = t->user;
    for (i = 0; i < P_COUNT; i++)
        q->p[i] = t->p[i];
    if (qr_persist_tab) {
        qr_persist_tab[16u + slot] = q->engine;
        qr_persist_tab[20u + slot] = q->preset;
        qr_persist_tab[24u + slot] = q->user;
        qr_persist_tab[28] |= (uint8_t)(1u << slot);
    }
}

static void (*ul_qr_post_load)(const track_t *);

static int quick_recall_load(uint32_t slot)
{
    static const uint8_t FX_DEF[4] = {0, 24, 28, 36};
    uint32_t ti = song.sel % NTRK, i;
    track_t *t = &trk[ti];
    if (slot >= 4u)
        return 0;
    if (qr_slots[slot].valid) {
        const quick_recall_slot_t *q = &qr_slots[slot];
        t->eng_req = eng_idx(q->engine);
        t->preset = q->preset;
        t->user = q->user;
        for (i = 0; i < P_COUNT; i++)
            t->p[i] = q->p[i];
        param_takeover_reset_track(ti);
        if (ul_qr_post_load)
            ul_qr_post_load(t);
        return 1;
    }
    if (qr_persist_tab && ((qr_persist_tab[28] >> slot) & 1u)) {
        uint8_t eng = eng_idx(qr_persist_tab[16u + slot]);
        uint8_t pr = qr_persist_tab[20u + slot];
        const engine_t *e = ENGINES[eng];
        t->eng_req = eng;
        t->user = qr_persist_tab[24u + slot];
        if (e->npresets && pr < e->npresets) {
            const preset_t *ps = &e->presets[pr];
            t->preset = pr;
            for (i = 0; i < 8u; i++)
                t->p[P_E0 + i] = ps->e[i];
            t->p[P_ATK] = ps->env[0];
            t->p[P_DEC] = ps->env[1];
            t->p[P_SUS] = ps->env[2];
            t->p[P_REL] = ps->env[3];
            t->p[P_ED_FLT] = ps->fenv;
            t->p[P_VOICE] = ps->mono ? V_LEGATO : V_POLY;
            for (i = 0; i < 4u; i++)
                t->p[P_DIST + i] = (int16_t)(ps->fx[i] ? ps->fx[i] - 1 : FX_DEF[i]);
        } else {
            t->preset = 0u;
            for (i = 0; i < 8u; i++)
                t->p[P_E0 + i] = e->edit[i].def;
        }
        param_takeover_reset_track(ti);
        if (ul_qr_post_load)
            ul_qr_post_load(t);
        return 1;
    }
    return 0;
}
#endif
