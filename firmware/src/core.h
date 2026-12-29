/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FELUCCA core types: tracks, voices, engines, parameters.
 * Four tracks, each a synth part: its own engine, preset, parameters, voices and 64-step
 * pattern. The parts share one budget of NVOICE sounding voices (voice.c). Drums are the DRUM
 * engine (General MIDI map) on any part; the SAMPLE engine's PERC set is retired (drum_from_perc).
 * Sections: sizes, parameters, voices and engines, tracks and the song, system. */
#include <stdint.h>

/* ------------------------------------------------------------ sizes --- */
#ifndef FELUCCA_UNLEASHED
#define FELUCCA_UNLEASHED 1      /* Felucca Unleashed extra engines, 32-voice polyphony and 4-timbral PARTS */
#endif
#if FELUCCA_UNLEASHED
#define NVOICE 32                /* voices per part, and the budget shared by all parts */
#define NSTEP 1024u              /* 64 pages x 16 steps per track (Fantasy CFW expanded limit) */
#define PROJ_SLOTS 8u            /* quick flash/RAM project slots A..H (+ unlimited /data/ via fs1) */
#define UL_PNAME_MAX 32u         /* long preset name buffer size (31 chars + NUL) */
#else
#define NVOICE 8                 /* voices per part, and the budget shared by all parts */
#define NSTEP 64
#define PROJ_SLOTS 4u
#define UL_PNAME_MAX 16u         /* legacy preset name buffer size (15 chars + NUL) */
#endif
#define UNISON_MAX 8u            /* UNISON voice cap: preserves Felucca's 8-voice detune spread and gain */
#if !defined(__PI32V2__)
#define NPART 8u                 /* synth parts: tracks 1..8 */
#else
#define NPART 4u                 /* synth parts: tracks 1..4 on Pico/PI32V2 */
#endif
#define NTRK NPART               /* tracks (the formats and the protocol count these): every track is a part */
#define HALF_FRAMES 128          /* I2S half buffer: 2.9 ms at 44.1 kHz (a key waits 0..1 half, then plays 1 half later) */
#ifndef FELUCCA_SLICE
#define FELUCCA_SLICE 1          /* the SLICE engine (eng_slice.c), engine 13; FELUCCA_SLICE=0 builds without it */
#endif
#ifndef FELUCCA_FM4
#define FELUCCA_FM4 0            /* the DIGITAL engine (eng_digital.c, four-operator FM): kept in the tree, not built
                                  * by default; replaced by FM6, its sounds convert (fm4_convert.c) */
#endif
#ifndef FELUCCA_CPU2
#define FELUCCA_CPU2 1           /* portable parallel DSP / per-part state: 1 = enabled (NATIVE MC via fl_mc_posix);
                                  * 0 = single-core legacy build */
#endif
#ifndef FELUCCA_FM1_CPU1
#define FELUCCA_FM1_CPU1 (FELUCCA_CPU2 && !FELUCCA_UNLEASHED) /* legacy JieLi PI32V2 FM-1 2ND CORE menu/boot only */
#endif
#define C1_NP (FELUCCA_CPU2 ? NPART : 1)   /* the copies of the state a part's render writes that parts shared before the
                                            * second core (mod.c, voice.c SPREAD, eng_formant.c): one each with two cores,
                                            * one for all with one, as up to 1.6 */
#define C1_PI(t) ((uint32_t)((t) - trk) % C1_NP)   /* a part's copy */
#define ENG_CAP_NO_PAR_VOICES (1u << 0)    /* engine render() mutates shared part/global state: keep single-part safe */
#if FELUCCA_CPU2
#define MC_MAX_WORKERS 6u                  /* persistent multi-core host/Android worker ceiling */
#define MC_PART_SLOTS NPART                /* mixsum_t slots (coordinator mx[0] + up to 3 part workers mx[1..3]) */
typedef void (*mc_job_fn_t)(uintptr_t arg);
static uint32_t mc_parts_busy;             /* 1 while part workers are in flight (suppresses nested voice fan-out) */
#ifndef MC_WORKERS
#define MC_WORKERS() (0u)                  /* persistent MC workers available (0 = legacy C1 or single core) */
#define MC_SUBMIT(fn, arg) (0)             /* submit mc_job_fn_t(uintptr_t arg) to worker pool: 1 = taken */
#define MC_WAIT_ALL() ((void)0)            /* join all pending MC_SUBMIT jobs */
#endif
#else
#define MC_MAX_WORKERS 0u
#define MC_PART_SLOTS 1u
#endif
#ifndef FELUCCA_ADPCM
#define FELUCCA_ADPCM 1          /* the ADPCM engine (eng_adpcm.c), engine 14: enabled in Felucca Unleashed */
#endif
#if FELUCCA_ADPCM && !FELUCCA_SLICE
#error "FELUCCA_ADPCM needs FELUCCA_SLICE (ADPCM is engine 14, after SLICE)"
#endif
#if FELUCCA_UNLEASHED && !FELUCCA_ADPCM
#error "FELUCCA_UNLEASHED needs FELUCCA_ADPCM (Unleashed engines start at index 15, after ADPCM)"
#endif
#define UNLEASHED_NENG (FELUCCA_UNLEASHED ? 82 : 0)
#define NENGINES (13 + FELUCCA_SLICE + FELUCCA_ADPCM + UNLEASHED_NENG)
#define PRESET_INIT_SLOT 0xFFFEu
#define ENGI_WHEEL   7u
#define ENGI_ADPCM   14u
#define ENGI_VPS     15u
#define ENGI_STRINGS 16u
#define ENGI_WSEQ    17u
#define ENGI_CS80    18u
#define ENGI_DRONE   19u
#define ENGI_SUPER   20u
#define ENGI_TERRAIN 21u
#define ENGI_VECTOR  22u
#define ENGI_SID     23u
#define ENGI_PROPHET 24u
#define ENGI_PLAITS  25u
#define ENGI_JUNO    26u
#define ENGI_CZ      27u
#define ENGI_ACID    28u
#define ENGI_WAVE    29u
#define ENGI_STRETCH 30u
#define ENGI_TONE    31u
#define ENGI_P5      32u
#define ENGI_ADDTV   33u
#define ENGI_DRUMX   34u
#define ENGI_PRISM   35u
#define ENGI_ELEM    36u
#define ENGI_RINGS   37u
#define ENGI_MACRO   38u
#define ENGI_BEADS    39u
#define ENGI_HEX      40u
#define ENGI_SEM      41u
#define ENGI_HADES    42u
#define ENGI_ENSEMBLE 43u
#define ENGI_RODEO    44u
#define ENGI_MARE     45u
#define ENGI_FMX      46u
#define ENGI_HYBRID   47u
#define ENGI_P600     48u
#define ENGI_DWAVE    49u
#define ENGI_GRNSM    50u
#define ENGI_PHYS2    51u
#define ENGI_VOXPRO   52u
#define ENGI_SURGE    53u
#define ENGI_VOXSING  54u
#define ENGI_HYPER8   55u
#define ENGI_VAPRO    56u
#define ENGI_SEEDS    57u
#define ENGI_FRODHES  58u
#define ENGI_BSMONO   59u
#define ENGI_GRIMM    60u
#define ENGI_VITALIS  61u
#define ENGI_FAUNA    62u
#define ENGI_USERDSP  63u
#define ENGI_NOISEPRO 64u
#define ENGI_PULSAR    65u
#define ENGI_SCANNED   66u
#define ENGI_NEURAL    67u
#define ENGI_MOSAIC    68u
#define ENGI_ATTRACTOR 69u
#define ENGI_SPECTRA   70u
#define ENGI_TZFM_LPG  71u
#define ENGI_WIND_BOW  72u
#define ENGI_TEXTURA   73u
#define ENGI_BRASS_LIP 74u
#define ENGI_SUBHARM   75u
#define ENGI_GENDYN    76u
#define ENGI_CHEBYSHEV 77u
#define ENGI_GLISSON   78u
#define ENGI_LPC_BEND  79u
#define ENGI_BYTEBEAT  80u
#define ENGI_PHASE_VOC 81u
#define ENGI_PLATE_2D  82u
#define ENGI_WAVELET   83u
#define ENGI_RAVE_AI    84u
#define ENGI_TAPETRON   85u
#define ENGI_COLLIDE_NL 86u
#define ENGI_SWARM_3D   87u
#define ENGI_MODULARX   88u
#define ENGI_PIANO_PM   89u
#define ENGI_ADDITIVE64  90u
#define ENGI_WASSERSTEIN 91u
#define ENGI_PHISEM      92u
#define ENGI_ITER_MOD    93u
#define ENGI_QUANTUM     94u
#define ENGI_PORT_HAM    95u
#define ENGI_MORPHO_RD   96u
#define ENGI_DIGITAL 1u          /* reserved without FELUCCA_FM4: never selectable (eng_ok), its sounds load as FM6 */
#if FELUCCA_UNLEASHED
#define NENG_SHOWN (73u + FELUCCA_FM4)         /* 73 active engines incl. #54 LYRIC-VOX, #88..#90, #91..#96 (+ DIGITAL with FELUCCA_FM4) */
#else
#define NENG_SHOWN (NENGINES - !FELUCCA_FM4)   /* the engines one can pick: PRESETS, the EDIT layer, the editor,
                                                * in the display order of engines.c ENGINE_ORDER */
#endif
#define UP_SLOTS 32u             /* user presets (upreset.c) */

/* Zero-breakage engine consolidation (Batch 3 + v5.24): 24 retired IDs remain in enum & ENGINES[88]
 * for binary .f11/.ulp2/SysEx compatibility, are excluded from ENGINE_ORDER / eng_ok(),
 * and remap transparently to their consolidated parent engine via ul_engine_resolve_alias(). */
static inline int ul_engine_is_retired(uint32_t e)
{
#if FELUCCA_UNLEASHED
    switch (e) {
    case 2u:            /* PHASE      -> ENGI_CZ (27) */
    case 3u:            /* LOFI       -> ENGI_SID (23) */
    case 5u:            /* VOICE      -> ENGI_VOXPRO (52) */
    case 6u:            /* TRIO       -> ENGI_VAPRO (56) */
    case 8u:            /* GRAIN      -> ENGI_GRNSM (50) */
    case 9u:            /* PHYS       -> ENGI_PHYS2 (51) */
    case 11u:           /* NOISE      -> ENGI_NOISEPRO (64) */
    case 14u:           /* ADPCM      -> SAMPLE (4) */
    case ENGI_SUPER:    /* SUPER (20) -> ENGI_VAPRO (56) */
    case ENGI_PROPHET:  /* PROPHET    -> ENGI_P5 (32) */
    case ENGI_PLAITS:   /* PL:LIT     -> ENGI_PRISM (35 "PLAITS") */
    case ENGI_ACID:     /* ACID       -> ENGI_BSMONO (59) */
    case ENGI_STRETCH:  /* STRETCH    -> ENGI_GRNSM (50) */
    case ENGI_TONE:     /* TONE       -> ENGI_HYPER8 (55) */
    case ENGI_ADDTV:    /* ADDTV      -> ENGI_SPECTRA (70) */
    case ENGI_ENSEMBLE: /* ENSEMB     -> ENGI_STRINGS (16) */
    case ENGI_RODEO:    /* RODEO      -> ENGI_VAPRO (56) */
    case ENGI_FMX:      /* FMX        -> ENGI_HYPER8 (55) */
    case ENGI_HYBRID:   /* HYBRID     -> ENGI_SURGE (41) */
    case ENGI_DWAVE:    /* DWAVE      -> ENGI_WAVE (29) */
    case ENGI_SEM:      /* SVF-ANALOG -> ENGI_VAPRO (56) */
    case ENGI_HADES:    /* BASS-DRIVE -> ENGI_BSMONO (59) */
    case ENGI_NEURAL:   /* NEURAL     -> ENGI_RAVE_AI (84) */
        return 1;
    default:
        return 0;
    }
#else
    (void)e;
    return 0;
#endif
}

static inline uint8_t ul_engine_resolve_alias(uint8_t id)
{
#if FELUCCA_UNLEASHED
    switch (id) {
    case 2u:            return ENGI_CZ;
    case 3u:            return ENGI_SID;
    case 5u:            return ENGI_VOXPRO;
    case 6u:            return ENGI_VAPRO;
    case 8u:            return ENGI_GRNSM;
    case 9u:            return ENGI_PHYS2;
    case 11u:           return ENGI_NOISEPRO;
    case 14u:           return 4u;
    case ENGI_SUPER:    return ENGI_VAPRO;
    case ENGI_PROPHET:  return ENGI_P5;
    case ENGI_PLAITS:   return ENGI_PRISM;
    case ENGI_ACID:     return ENGI_BSMONO;
    case ENGI_STRETCH:  return ENGI_GRNSM;
    case ENGI_TONE:     return ENGI_HYPER8;
    case ENGI_ADDTV:    return ENGI_SPECTRA;
    case ENGI_ENSEMBLE: return ENGI_STRINGS;
    case ENGI_RODEO:    return ENGI_VAPRO;
    case ENGI_FMX:      return ENGI_HYPER8;
    case ENGI_HYBRID:   return ENGI_SURGE;
    case ENGI_DWAVE:    return ENGI_WAVE;
    case ENGI_SEM:      return ENGI_VAPRO;
    case ENGI_HADES:    return ENGI_BSMONO;
    case ENGI_NEURAL:   return ENGI_RAVE_AI;
    default:            return id;
    }
#else
    return id;
#endif
}

/* ------------------------------------------------------- parameters --- */
/* the engine interface (Felucca-Engines, MIT: engines/, a git submodule): param_desc_t and F_*, voice_t,
 * vmod_t, preset_t with FX() / PAT(), engine_t, NELEM */
#include "../engines/src/felucca_engine.h"

enum {                          /* per-track parameters */
    P_LEVEL,
    P_ATK, P_DEC, P_SUS, P_REL,
    P_ED_FLT, P_ED_PIT, P_ED_SHP, P_ED_FX,     /* P_ED_FX: unused in stock Felucca; reused as P_LATCH in Unleashed */
    P_LRATE, P_LWAVE, P_LPHASE, P_LFADE,
    P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LD_AMP,
    P_AMODE, P_ARATE, P_AOCT, P_AGATE,
    P_ASWING, P_APROB, P_AHOLD, P_AORDER,
    P_ROOT, P_SCALE, P_QUANT, P_TRANS,
    P_SLEN, P_SDIV, P_SSWING, P_SGATE,
    P_DIST, P_CHOR, P_DLY, P_REV,
    P_VOICE, P_GLIDE, P_PAN, P_MUTE,
    P_GLMODE, P_PRIO, P_ALLOC, P_DETUNE,
    P_SLCR, P_SLPAT, P_SLRATE, P_SLDEPTH,      /* SLICER insert (slicer.c) */
    P_M1SRC, P_M1DST, P_M1AMT,                 /* modulation matrix (mod.c): 4 slots of SRC, DST, AMT; */
    P_M2SRC, P_M2DST, P_M2AMT,                 /* new common parameters go just before P_E0 (user presets */
    P_M3SRC, P_M3DST, P_M3AMT,                 /* and projects map by count) */
    P_M4SRC, P_M4DST, P_M4AMT,
    P_FM1_ATK, P_FM1_DEC, P_FM1_SUS, P_FM1_REL, P_FM1_LEVEL,
    P_FM2_ATK, P_FM2_DEC, P_FM2_SUS, P_FM2_REL, P_FM2_LEVEL,
    P_FM3_ATK, P_FM3_DEC, P_FM3_SUS, P_FM3_REL, P_FM3_LEVEL,
    P_FM4_ATK, P_FM4_DEC, P_FM4_SUS, P_FM4_REL, P_FM4_LEVEL,
    P_CHRD, P_VOIC,                            /* chord keys (chord.c): one key plays a chord; its voicing */
    P_LN0, P_LN1, P_LN2, P_LN3, P_LN4, P_LN5, P_LN6, P_LN7,   /* DRUM lane levels (eng_drum.c, #97): KICK .. BELL */
    P_LSYNC, P_LTRIG, P_LPOL,                  /* 1.2 (#154): LFO SYNC (OFF, a note value), TRIG (NOTE, FREE), POL (BI, UNI) */
    P_SQNT,                                    /* 1.2 (#162): QUANTIZE, the steps' recorded / nudged timing (ON: none) */
    P_SPRD,                                    /* (#148): SPREAD, the voices of a POLY / UNISON track around PAN (fx.c) */
    P_ITYPE, P_IA, P_IB, P_IC, P_IMIX,         /* 1.5 (#78, #177): the INSERT, its TYPE, three values and MIX (fx.c) */
    P_FTYPE,                                   /* 1.5 (#104): ANALOG's filter TYPE, LP (as before) / BP / HP (eng_analog.c) */
    P_ESYNC,                                   /* 1.5 (#175): ENV SYNC: ATK DEC REL as note values of the tempo (voice.c) */
    P_ATSNS, P_ATDST, P_ATAMT,                 /* 1.8: AFTERTOUCH: the keys' pressure (keytouch.c) and its routing (mod.c) */
    P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7,
    P_COUNT
};
#if FELUCCA_UNLEASHED
#define P_LATCH P_ED_FX
#endif

enum {                          /* global parameters */
    G_BPM, G_SWING, G_CLOCK, G_TUNE,
    G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX,
    G_RSIZE, G_RDAMP, G_CRATE, G_CDEPTH,
    G_MIDI, G_SYNC, G_ROUTE, G_INFO,   /* G_ROUTE: MIDI IN, 0 CH1-4 (channels 1..4 -> parts 1..4, 5..16 ignored), 1 SEL;
                                        * 1.2: 2..4 CH5-8 CH9-12 CH13-16 (seq.c midi_base); 1.5.5: 5 TRACK (song.mch) */
    G_SLOT, G_NAME, G_LOAD, G_SAVE,
    G_ENGSEL, G_ENGGO,          /* no page: the editor switches the engine with a SET of G_ENGSEL; G_ENGGO is
                                 * unused (ids are fixed by the formats and the protocol) */
    G_CLRSEQ, G_INITSND,
    G_RTYPE,                    /* REVERB TYPE: 0 ROOM, 1 SPRING, 2 HALL (1.2, the power-on default) (fx.c). Was
                                 * G_DRCH, the GM drum part's MIDI channel (inert since 1.0, never read); projects
                                 * of formats before FUN7 load it as ROOM (project.c proj_rtype_room) */
    G_DRLVL, G_DRREV,           /* inert (label "-", on no page): the GM drum part they set is gone; kept
                                 * because the ids and G_COUNT are fixed by the formats and the protocol (only
                                 * the import of an old project reads them: proj_drums_to_part) */
    G_COUNT
};

/* stored parameters of an older layout -> today's P_* order. A store keeps np = the P_COUNT it was
 * written with; common parameters are only ever added just before P_E0, so the first np - 8 are
 * P_LEVEL.. in order and the last 8 are P_E0..P_E7; the parameters a store does not have take def[]
 * (user presets, projects of formats 1 and 2) */
static void params_by_count(int16_t *out, const int16_t *in, uint32_t np, const int16_t *def)
{
    uint32_t i, nc = np - 8u;
    for (i = 0; i < P_E0; i++)
        out[i] = i < nc ? in[i] : def[i];
    for (i = 0; i < 8u; i++)
        out[P_E0 + i] = in[nc + i];
}

/* engine indices the stores name (engines.c ENGINES[]: append-only) */
#define ENGI_PHYS 9u
#define ENGI_DRUM 10u
/* PHYS MODEL DRUM (MODEL 4, before 1.0) -> the DRUM engine, its E values in place: {MODEL, TUNE, TONE, DECY,
 * SNAP, ACC, KICK 0..127, PERC 0..127} -> {KIT, TUNE, TONE, DECY, SNAP, ACC, KICK 0..1, DRV 0}. 1 = it was one
 * (its engine is ENGI_DRUM now); projects (project.c) and user presets (upreset.c) */
static int drum_from_phys(uint32_t engine, int16_t *e)
{
    if (engine != ENGI_PHYS || e[0] != 4)
        return 0;
    e[0] = (int16_t)((e[7] < 0 ? 0 : e[7] > 127 ? 127 : e[7]) >> 5);   /* PERC -> KIT: STD HAND CYM H+CYM */
    e[6] = (int16_t)(e[6] >= 64);                                       /* KICK: PUNCH, ROUND */
    e[7] = 0;
    return 1;
}

/* SAMPLE SET 4 was PERC, the GM-mapped drum kit (tools/gen_samples.py); retired after 1.0.2: its index stays
 * (SET / GRAIN SRC 4 is an alias of PIANO, USR1..3 keep 5..7). A sound that selected it is the DRUM engine with
 * its default kit (eng_drum.c DRUM_PRESETS[0]: the same GM key map, so its patterns still play as drums): its E
 * values become the kit's, the rest of the sound (mix, sends, matrix, ..) stays. 1 = it was one (its engine is
 * ENGI_DRUM now); projects (project.c proj_perc), user presets (upreset.c up_migrate), factory preset 4 and
 * favourites (ui.c, settings_persist.c). Idempotent */
#define ENGI_SAMPLE 4u
#define SMP_SET_PERC 4u
#define DRUM_KIT_E {0, 64, 70, 64, 64, 100, 0, 0}   /* {KIT STD, TUNE, TONE, DECY, SNAP, ACC, KICK PUNCH, DRV} */
static int drum_from_perc(uint32_t engine, int16_t *e)
{
    static const int16_t KIT[8] = DRUM_KIT_E;
    uint32_t i;
    if (engine != ENGI_SAMPLE || e[0] != (int16_t)SMP_SET_PERC)
        return 0;
    for (i = 0; i < 8u; i++)
        e[i] = KIT[i];
    return 1;
}

/* ------------------------------------------------- voices, engines --- */
enum { V_POLY, V_MONO, V_LEGATO, V_UNISON };   /* P_VOICE */
/* voice_t, vmod_t, preset_t, engine_t: felucca_engine.h (above) */

/* ------------------------------------------------- tracks, the song --- */
enum { ST_NOTE, ST_TIE, ST_REST };
#define SF_ACCENT 1u
#define SF_SLIDE 2u
#define SF_RATCH_SH 3u                   /* RATCH: the hits of a NOTE step - 1 (0..3: x1..x4, seq.c seq_ratchet); */
#define SF_RATCH (3u << SF_RATCH_SH)     /* bits 3..4, so a user preset's pattern (flag 4 = tie) carries it too */
#define NLANE 8                  /* drum lanes of a step (the DRUM engine's: eng_drum.c DRUM_LANE_NOTE) */
typedef struct {                 /* acid-style step: up to 4 notes (POLY), time, accent, slide; drum hits */
    uint8_t note[4];
    uint8_t n;                   /* notes in use, 0 = empty */
    uint8_t time;                /* ST_NOTE / ST_TIE / ST_REST */
    uint8_t flags;               /* SF_ACCENT | SF_SLIDE | SF_RATCH */
    uint8_t vel;
    uint8_t hit;                 /* bit l: lane l hits (its GM note, on any engine): the DRUM grid */
    uint8_t acc;                 /* bit l: that hit is accented (velocity 127) */
    uint8_t probability;         /* 0 = legacy 100%; 1..100 = percent, 101 = silent; 1.5.5: 102..112 a condition */
} step_t;
typedef struct {                 /* a step as formats 1..4 (projects to FUN4) stored it: no hits */
    uint8_t note[4];
    uint8_t n, time, flags, vel;
} step8_t;

/* Probability keeps zero-initialized and legacy patterns at 100%. */
/* 1.5.5 (#209): CONDITIONS, in the chance byte's free values (no format change): COND_FIRST + c - 1 is condition c
 * (1..NCOND): a:b (1:2 2:2 1:3 2:3 3:3 1:4 2:4 3:4 4:4) plays on loop a of every b of its track (seq.c seq_cond), FILL
 * while FILL is held (GLO + E4), !FILL while not. A step has a chance or a condition (one byte): a condition plays at
 * 100 %. Firmware before 1.5.5 refuses a project holding one (its proj_unpack wants 0..101): the slot reads empty there.
 * The knobs and the lists show the two as one value (step_chance_v): 0..100 %, then 101..100 + NCOND the conditions */
#define COND_FIRST 102u
#if FELUCCA_UNLEASHED
#define NCOND 17u
#else
#define NCOND 11u
#endif
#define COND_FILL 10u                    /* FILL, NOT FILL */
#define COND_NFILL 11u
#if FELUCCA_UNLEASHED
#define COND_PRE   12u                   /* Elektron PRE: previous evaluated step fired */
#define COND_NPRE  13u                   /* Elektron !PRE */
#define COND_1ST   14u                   /* Elektron 1ST: first loop pass only */
#define COND_N1ST  15u                   /* Elektron !1ST */
#define COND_NEI   16u                   /* Elektron NEI: neighbor track ti-1 last step fired */
#define COND_NNEI  17u                   /* Elektron !NEI */
#endif
#define CHANCE_V_MAX (100u + NCOND)
static uint32_t step_cond(const step_t *s)   /* its condition 1..NCOND, 0 none */
{
    return s->probability >= COND_FIRST && s->probability < COND_FIRST + NCOND ? s->probability - COND_FIRST + 1u : 0u;
}
static uint32_t step_chance(const step_t *s)
{
    return !s->probability ? 100u : s->probability <= 100u ? s->probability : s->probability == 101u ? 0u : 100u;
}
static void step_set_chance(step_t *s, uint32_t chance) { s->probability = (uint8_t)(chance >= 100u ? 0u : chance ? chance : 101u); }
static uint32_t step_chance_v(const step_t *s) { uint32_t c = step_cond(s); return c ? 100u + c : step_chance(s); }
static void step_set_chance_v(step_t *s, uint32_t v)
{
    if (v > 100u)
        s->probability = (uint8_t)(COND_FIRST - 101u + (v < CHANCE_V_MAX ? v : CHANCE_V_MAX));
    else
        step_set_chance(s, v);
}
/* RATCH: a NOTE step plays its notes and hits this many times (1..4 stock; Unleashed extends to 1..8 using
 * bit 7 of step_t.vel, which is unused by 0..127 MIDI velocity; bit 7 = 0 is 100% legacy-compatible) */
#define STEP_VEL_MASK 0x7Fu
#define STEP_RATCH_HI 0x80u
static inline uint32_t step_vel(const step_t *s) { return (uint32_t)(s->vel & STEP_VEL_MASK); }
static inline void step_set_vel(step_t *s, uint32_t v)
{
    s->vel = (uint8_t)((s->vel & STEP_RATCH_HI) | (v & STEP_VEL_MASK));
}
static uint32_t step_ratchet(const step_t *s)
{
#if FELUCCA_UNLEASHED
    return (((s->flags & SF_RATCH) >> SF_RATCH_SH) | ((s->vel & STEP_RATCH_HI) ? 4u : 0u)) + 1u;
#else
    return ((s->flags & SF_RATCH) >> SF_RATCH_SH) + 1u;
#endif
}
static void step_set_ratchet(step_t *s, uint32_t hits)
{
#if FELUCCA_UNLEASHED
    uint32_t r = hits < 1u ? 0u : hits > 8u ? 7u : hits - 1u;
    s->flags = (uint8_t)((s->flags & ~SF_RATCH) | ((r & 3u) << SF_RATCH_SH));
    s->vel = (uint8_t)((s->vel & STEP_VEL_MASK) | ((r & 4u) ? STEP_RATCH_HI : 0u));
#else
    s->flags = (uint8_t)((s->flags & ~SF_RATCH) | ((hits < 1u ? 0u : hits > 4u ? 3u : hits - 1u) << SF_RATCH_SH));
#endif
}
/* NUDGE (1.2, #162, D98): a step's timing, in 1/NUDGE_DIV of the track's DIV, -8..+7 (half a step early .. 7/16 late);
 * live recording keeps it, SEQ > AUTOMATION's NUDGE rows and STEP (steps held + PRESETS) set it, the track's QUANTIZE
 * OFF (P_SQNT, AUTOMATION's QUANTIZE row) plays it (seq.c seq_tick).
 * Four bits of the flags no other field uses: 4 (bit 3 of the nudge, its sign) and 32 64 128 (bits 0..2). 0 = on the
 * step: every older pattern. A user preset's pattern keeps none (upreset.c up_pat_norm) */
#define NUDGE_DIV 16
#define SF_NUDGE (4u | 0xE0u)
static int32_t step_nudge(const step_t *s)
{
    uint32_t u = (uint32_t)(s->flags >> 5) | (uint32_t)(s->flags & 4u) << 1;
    return (int32_t)(u ^ 8u) - 8;
}
static void step_set_nudge(step_t *s, int32_t v)
{
    uint32_t u = (uint32_t)(v < -8 ? -8 : v > 7 ? 7 : v) & 15u;
    s->flags = (uint8_t)((s->flags & ~SF_NUDGE) | (u & 7u) << 5 | (u >> 1 & 4u));
}
typedef struct { uint64_t w[(NSTEP + 63u) / 64u]; } step_mask_t;
static inline int sm_has(step_mask_t m, uint32_t i) { return i < NSTEP && ((m.w[i >> 6] >> (i & 63u)) & 1u) != 0u; }
static inline void sm_set(step_mask_t *m, uint32_t i) { if (i < NSTEP) m->w[i >> 6] |= (uint64_t)1 << (i & 63u); }
static inline void sm_clr(step_mask_t *m, uint32_t i) { if (i < NSTEP) m->w[i >> 6] &= ~((uint64_t)1 << (i & 63u)); }
static inline int sm_any(step_mask_t m) {
    uint64_t a = 0; for (uint32_t i = 0; i < (NSTEP + 63u) / 64u; i++) a |= m.w[i]; return a != 0u;
}
#if FELUCCA_UNLEASHED
#define MOTION_MAX 1024u         /* expanded step automation & p-locks */
#define MOTION_LOCK 0x8000u
#define MOTION_ID(e) ((uint32_t)(e)->param & 0x7FFFu)
#define MOTION_TRK(e) ((uint32_t)(e)->place >> 10)
#define MOTION_STEP(e) ((uint32_t)(e)->place & 1023u)
#define MOTION_PLACE(k, s) ((uint16_t)(((uint32_t)(k) << 10) | ((uint32_t)(s) & 1023u)))
typedef struct { uint16_t place, param; int16_t value; } motion_event_t;
typedef struct { uint16_t count; uint8_t on, rsv; motion_event_t event[MOTION_MAX]; } motion_store_t;
#else
#define MOTION_MAX 128u          /* 1.2 (FUN10): 64 before */
#define MOTION_LOCK 0x80u
#define MOTION_ID(e) ((uint32_t)(e)->param & 0x7Fu)
#define MOTION_TRK(e) ((uint32_t)(e)->place >> 6)
#define MOTION_STEP(e) ((uint32_t)(e)->place & 63u)
#define MOTION_PLACE(k, s) ((uint8_t)(((uint32_t)(k) << 6) | ((uint32_t)(s) & 63u)))
typedef struct { uint8_t place, param; int8_t value; } motion_event_t;
typedef struct { uint8_t count, on, rsv[2]; motion_event_t event[MOTION_MAX]; } motion_store_t;
_Static_assert(sizeof(motion_store_t) == 388u, "motion disk layout (FUN10)");
#endif
#if FELUCCA_UNLEASHED
#define CHAIN_ROWS 127u          /* 127 Song sections (7-bit SysEx safe) */
#define CHAIN_REP_MAX 99u
#define CHAIN_SILENT PROJ_SLOTS
#else
#define CHAIN_ROWS 16u
#define CHAIN_REP_MAX 16u
#define CHAIN_SILENT 4u
#endif
typedef struct { uint8_t slot[NTRK], repeat; } chain_row_t;
typedef struct {
    uint8_t count, rsv[3];
    chain_row_t row[CHAIN_ROWS];
} chain_config_t;
typedef struct { uint8_t slot, repeat; } chain_row_v9_t;   /* frozen: the rows of FUN6..FUN9 */
typedef struct {
    uint8_t count, rsv[3];
    chain_row_v9_t row[16u];
} chain_v9_t;
_Static_assert(sizeof(chain_v9_t) == 36u, "song chain layout (FUN6..FUN9)");

typedef struct track {
    int16_t p[P_COUNT];
    uint8_t engine, preset;      /* engine: what the audio ISR renders */
    uint8_t eng_req;             /* engine the UI asked for (the ISR switches at a block start) */
    uint8_t user;                /* user preset slot + 1 the sound came from (UI), 0 = none */
    voice_t v[NVOICE];
    /* LFO */
    uint32_t lfo_ph;
    int32_t lfo_val;             /* Q15 */
    int32_t lfo_fade;            /* Q15 ramp after note-on */
    uint32_t lfo_rnd;
    int16_t lfo_prev;            /* the S&H value of the cycle before (mod.c SLEW glides from it to lfo_rnd's) */
    /* keyboard / arp input: held notes in press order */
    uint8_t held[16];
    uint8_t nheld;
    uint8_t arp_phys;            /* keys physically held for the arp */
    uint8_t latched;             /* HOLD: keep notes after release */
    /* arp runtime */
    uint32_t arp_pos;            /* q8 samples into the current arp step */
    uint32_t arp_idx;
    uint8_t arp_note;            /* sounding arp note, 0 = none */
    uint8_t arp_walk;            /* WALK: the place in the note list it stands on */
    uint8_t arp_ch[3];           /* CHORD: the other notes sounding with arp_note, 0 = none */
    uint32_t arp_off;            /* q8 sample time of its note-off */
    /* sequencer */
    step_t step[NSTEP];
    uint32_t seq_pos;            /* q8 samples into the current step */
    uint16_t seq_idx;
    uint16_t rskip_idx;          /* live recording put notes into the step about to play: */
    uint16_t rh_start, rh_ties, rh_last;   /* live recording held-note TIE range */
    uint8_t seq_notes[4 + NLANE];   /* sounding seq notes (the step's notes, then its hits) */
    uint8_t seq_n;
    uint8_t seq_hold;            /* last step slides: keep the notes until the next step */
    uint8_t slide_glide;         /* next legato note glides (slide) */
    uint8_t rat_left;            /* RATCH: repeats of the playing step still to come (seq.c seq_ratchet) */
    uint32_t seq_off;
    uint8_t seq_active;          /* any step programmed */
    uint8_t rskip_n, rskip[NLANE];   /* do not trigger them again there (they sound already) */
    /* NUDGE (QUANTIZE OFF, seq.c seq_tick): a step plays at its start + its nudge. Latched as a step starts: */
    uint32_t nd_late;            /* the step playing now plays at this seq_pos + 1 (0: it played) */
    uint32_t nd_early;           /* the next step plays early, at this seq_pos + 1 of this one (0: on its start) */
    uint8_t nd_fired;            /* that step + 1 once it played early (its start then plays nothing), 0 = none */
    /* live recording of held notes (seq.c rec_hold): the steps they are held into become TIEs */
    uint8_t rh_n, rh_note[4];    /* recorded notes still held, 0 = none */
    step_t rh_bak;
    /* mono */
    uint8_t mono_stack[8];
    uint8_t nmono;
    uint8_t mono_note;           /* note the MONO / LEGATO / UNISON voice(s) play, 0 = none */
    uint8_t rr;                  /* POLY ROTATE: next voice to try */
    /* mix runtime */
    int32_t peak;
    int32_t dist_hp, dist_lp1, dist_lp2;   /* DIST insert state (fx.c) */
    uint8_t tail;                /* blocks to mix after the last voice (the DIST / INSERT tail) */
    uint8_t ins_run;             /* the INSERT still sounds (fx.c track_insert: its wet share above 0) */
    uint8_t cond_loop;           /* 1.5.5 (#209): the loop of its LEN playing (0..COND_LOOPS - 1, seq.c seq_tick) */
#if FELUCCA_CPU2
    /* the second core: a part's render state, its own, so the two cores' parts share nothing (fx.c mix_block); in
     * the pad that keeps sizeof(track_t) a multiple of 16 (14 bytes before) */
    uint8_t lfo_wrap;            /* the LFO's phase wrapped this block: its S&H is drawn after the parts (voice.c) */
    uint32_t esync_k[3];         /* ATK's step, DEC's and REL's coefficient (Q16) this block (voice.c esync_coef) */
    uint8_t spread_on;           /* SPREAD this block (fx.c mix_part, voice.c track_render) */
    uint8_t rsv_sz[11];          /* (sizeof(track_t) a multiple of 16: below) */
#else
    uint8_t lfo_wrap;            /* kept when FELUCCA_UNLEASHED=1 (ts_cords.c) even with FELUCCA_CPU2=0 */
    uint8_t rsv_sz[7];           /* (sizeof(track_t) a multiple of 16: below) */
#endif
    int16_t armp, aholdp;        /* P_AMODE / P_AHOLD as last seen by the ISR */
    /* engine switch (voice.c engine_block): the old engine's voices fade out, then it switches */
    uint8_t xf_on, xf;           /* fading; blocks of the fade still to render */
    int16_t pe_old[8];           /* P_E0..P_E7 of the sounding engine: the fade renders with these */
    uint8_t xp_n, xp_note[4], xp_vel[4];   /* note-ons during the fade, played on the new engine */
    /* modulation matrix (mod.c): MIDI performance controllers of the track's channel, 0..127 */
    uint8_t mw, at;              /* CC1 mod wheel, channel aftertouch */
    uint8_t ex_off;              /* 127 - CC11 expression (0: full, the MIDI default) */
    uint8_t m_vel, m_key, m_vi;  /* the latest note-on: velocity, note, voice index (per-block destinations) */
    uint8_t sp_alt;              /* SPREAD: the side the next voice starts on (alternating, voice.c voice_start) */
    int16_t m_rnd;               /* .. its RAND */
    int32_t m_env;               /* the amp envelope of voice m_vi, last block (Q15) */
} track_t;
/* the audio ISR indexes trk[] with a multiply by a small immediate and a shift while the size is a multiple of 16; 1.5's
 * new track parameters (the INSERT, the filter TYPE, ENV SYNC) and state would make it no multiple (the constant
 * loaded first: +3 % on the ISR's static cost, target_budget.py): one pad, rsv_sz, keeps it */
_Static_assert(sizeof(track_t) % 16u == 0, "track_t: a multiple of 16 bytes (a cheap trk[] index on the target)");

typedef struct {
    int16_t g[G_COUNT];
    uint8_t playing, seq_mode;
    uint8_t paused;              /* v5.24: paused transport preserving exact playhead */
    uint8_t grid;                /* 1: the keys are the DRUM grid (ui.c grid_on): only the lane keys play (seq.c);
                                  * 2: NAME (ui_name.c): no key plays; 3: SONG, A..D are its (seq.c song_key) */
    uint8_t rec;                 /* live recording armed: bit per track */
    uint8_t sel;                 /* selected track 0..NTRK-1: keys, pages, editor */
    int8_t octave;
    uint32_t tick;               /* sub-blocks since play */
    uint32_t cpu_q8;             /* audio ISR load, 1/256 */
    uint32_t master_q12;
    int32_t batt_raw;            /* smoothed ADC ch3 (battery divider), 0 = not read yet */
    uint8_t mch[NTRK];           /* 1.5.5 (#202): MIDI IN TRACK (G_ROUTE ROUTE_TRACK), each track's channel as stored: 0..15
                                  * the channel's distance up from the track's own (track i: channel (i + v) % 16, so 0, the
                                  * zeroed default, is T1..T4 on channels 1..4), MCH_OMNI (any channel no track has), MCH_OFF
                                  * (none); mch_get / mch_set. The project's, in FUN10's spare bytes (project.c PROJ_MIDI_OFF);
                                  * MENU > MIDI > T1..T4 CHANNEL */
} song_t;
#define ROUTE_SEL 1
#define ROUTE_TRACK 5                /* G_ROUTE: TRACK, each track on its own channel (song.mch) */
#if FELUCCA_UNLEASHED
#define ROUTE_MPE 6                  /* G_ROUTE: MPE lower zone (monch1962/mvave-fm1-mpe) */
#endif
#define MCH_OMNI 16u
#define MCH_OFF 17u
#define MCH_N 18u                    /* channels 1..16, OMNI, OFF */

static track_t trk[NTRK];        /* the instrument: four parts */
static uint8_t trk_init_flag[NTRK];
static uint16_t trk_ext_lib[NTRK];
static song_t song;
#define TSEL (&trk[song.sel])    /* the selected track */
/* MIDI IN TRACK: track i's channel 0..15, MCH_OMNI or MCH_OFF (song.mch), and set */
static inline uint32_t mch_get(uint32_t i)
{
    uint32_t v = song.mch[i % NTRK];
    return v < 16u ? (v + i) & 15u : v < MCH_N ? v : (i & 15u);
}
static inline void mch_set(uint32_t i, uint32_t ch) { song.mch[i % NTRK] = (uint8_t)(ch < 16u ? (ch - i) & 15u : ch < MCH_N ? ch : 0u); }
#if FELUCCA_UNLEASHED
typedef struct {
    uint8_t type, a, b, c, mix;   /* INSERT 2 (per track) */
} ul_ins2_cfg_t;

typedef struct {
    uint8_t hpf, sub, nois, l2rate, l2amt, l2dst, poly, rsv;   /* P600 extended parameters (per track) */
} ul_p6_cfg_t;

typedef struct {
    uint8_t sub_lvl, sub_wave, sub_oct, sub_harm;
    uint8_t f2_type, f2_res, f2_drv, f2_route;
    uint8_t f2_link, f2_ktrk, drift, cyc_mode;
    uint8_t cyc_sync, rsv_b0, rsv_b1, rsv_b2;
    int8_t  f2_cut_off, f2_blend, f2_env, trim_off;   /* offsets so 0 => def (cut=90, blend=0, env=0, trim=64) */
    int8_t  cyc_rise_off, cyc_fall_off, cyc_curve, rsv_s;   /* offsets so 0 => def (rise=32, fall=48, curve=0) */
} ul_duell_trk_t;

typedef struct {
    uint8_t yoin;        /* 0 = OFF, 1..100 = 20ms..8s uniform post-release decay */
    uint8_t hikiiro;     /* 0 = OFF, 1..100 = -40c pluck dip recovering over 150 ms */
    uint8_t atooshi;     /* 0 = OFF, 1..100 = +100c delayed upward pitch push */
    uint8_t oshide;      /* 0..127 = +200c smoothed S-curve finger squeeze */
    uint8_t bend_tgt;    /* 0 = SEMI (+100c), 1 = WHOLE (+200c), 2 = NEXT SCALE DEGREE */
    uint8_t bend_time;   /* 0 => 90 ms default; else 20 + bend_time * 2 ms */
    uint8_t pair_gap;    /* 0 => 42% default; else 30..50 */
    uint8_t ta_lvl;      /* 0 => 64 default; else 30..100 */
    uint8_t jitter;      /* 0 => 5% default; else 1..21 -> 0..20% */
    uint8_t oro_len;     /* 0 = AUTO, 1 = NONE, 2 = SHORT, 3 = MED, 4 = LONG */
    uint8_t rsv[2];
} ul_fumi_trk_t;

enum { DIR_FWD, DIR_REV, DIR_PING, DIR_RAND, DIR_N };
enum { STRUM_DOWN, STRUM_UP, STRUM_ALT, STRUM_N };
enum { FOL_KEY, FOL_SCALE, FOL_FIT, FOL_N };
enum { THR_SNAP, THR_1BEAT, THR_4BEAT, THR_N };

typedef struct {
    uint8_t dir;             /* 0=FWD, 1=REV, 2=PING, 3=RAND */
    uint8_t strum;           /* 0..100 ms CHORD STRUM */
    uint8_t strum_dir;       /* 0=DOWN, 1=UP, 2=ALT */
    uint8_t fol_src;         /* 0=OFF, 1..NTRK = follow track */
    uint8_t fol_map;         /* 0=KEY, 1=SCALE, 2=FIT */
    int8_t  fol_root;        /* -12..+12 transpose offset */
    uint8_t eg2_atk;         /* ENV 2 ADSR (0..127) */
    uint8_t eg2_dec;
    uint8_t eg2_sus;
    uint8_t eg2_rel;
    int8_t  dlane_pan[8];    /* DRUM / DRUM-X LANE MIX Pan (-63..+63) */
    int8_t  dlane_tune[8];   /* DRUM / DRUM-X LANE MIX Tune (-24..+24 st) */
    int8_t  dlane_decay[8];  /* DRUM / DRUM-X LANE MIX Decay (-64..+63) */
    uint8_t thr_ret;         /* THROW return: 0=SNAP, 1=1BEAT, 2=4BEAT */
    uint8_t sk_rsv;
    uint8_t dlane_choke[8];  /* v5.33: per-lane choke group 0..4 (0=default; 1=CHH/OHH) */
} ul_skiff_trk_t;

typedef struct {
    ul_ins2_cfg_t ins2[NTRK];
    uint8_t cmem[NTRK][3];        /* CHORD MEM: 3 learned intervals (1..31 st, 0 = unused) */
    ul_p6_cfg_t p6[NTRK];         /* P600 per-track extended parameters */
    uint8_t fx_off;               /* MENU > AUDIO > EFFECTS OFF */
    uint8_t g3d;                  /* MENU > DISPLAY > 3D visualizer mode */
    uint8_t mknobs_off;           /* MENU > MIDI > MIDI KNOBS OFF */
    uint8_t rsv[NTRK > 7u ? NTRK : 7u];
    /* DUELL 1.5.1 Suite (v0.14): zero-initialized = 100% neutral/bypass */
    ul_duell_trk_t duell[NTRK];
    uint8_t bbd_on, bbd_hiss, rev_locut, warm_amt;
    uint8_t bass_mono, duck_src, duck_ch, duck_note;
    uint8_t dly_ev, lyr_xfade, parts_duel, mph_wild;
    uint8_t mph_smart_flags, duell_rsv[3];
    /* FuMi-1 Suite (v0.15): zero-initialized = 100% neutral/bypass */
    ul_fumi_trk_t fumi[NTRK];
    uint8_t fumi_temper;          /* 0 = EQUAL, 1 = SUIKO, 2 = KOTO, 3 = USER */
    uint8_t fumi_depth_raw;       /* 0 => 100%, 1..151 => v - 1 (0..150%) */
    int8_t  fumi_a4_off;          /* 0 => 440 Hz (-10..+5 => 430..445 Hz) */
    uint8_t fumi_rsv;
    int8_t  fumi_user_cents[12];  /* USER temperament offsets per degree (-50..+50 cents) */
    /* Skiff Suite (v0.16): zero-initialized = 100% neutral/bypass */
    ul_skiff_trk_t sk[NTRK];      /* 144 B */
    uint8_t sk_rec_feel;          /* 0 = OFF, 1 = ON (capture live 1/64 micro-timing) */
    uint8_t sk_usr_kit[8];        /* KIT USR DVT_* role per lane 0..7 (0 = default) */
    uint8_t sk_song_snd_on;       /* SONG per-section preset override active */
    uint8_t sk_g_rsv[5];
} ul_proj_ext_t;

static ul_proj_ext_t ul_ext;
static volatile int8_t ul_mac_v[NTRK][8];     /* DUELL 8 transient macros (-100..+100: TIMBRE, ENV, FILTER, CHAR, MOTION, SPACE, DRIVE, PITCH) */
static volatile int8_t ul_mac_block_mrph[NTRK];   /* matrix modulation offset for MORPH fader (per block) */
static volatile int16_t ul_f2_mod_cut[NTRK], ul_f2_mod_res[NTRK];   /* matrix offsets for Twin Filter (MD_CUT2/RES2) */
static volatile uint8_t fx_flush_req;         /* STOP ALL: smooth 25ms FX buffer flush request */
static int32_t duell_cycle_value(track_t *t, voice_t *v);
static void duell_cycle_start(track_t *t, voice_t *v);
static void duell_chain_voice_start(track_t *t, voice_t *v);
static void duell_duck_midi(uint32_t ch, uint32_t note);
static inline void ul_duell_reset_macros(uint32_t ti)
{
    uint32_t k;
    for (k = 0; k < 8u; k++)
        ul_mac_v[ti % NTRK][k] = 0;
}
static volatile uint8_t ul_curve_pro = 1u;   /* MENU > AUDIO > CURVE: 1 = PRO (default), 0 = STOCK (bit-identical 1.8.4) */
static volatile uint8_t ul_mknobs_off;       /* MENU > MIDI > MIDI KNOBS: 0 = ON (default), 1 = OFF */
static volatile uint8_t mw_default_mode;     /* MENU > MIDI > MW DEFAULT: 0 = VIBRATO (default), 1 = TREMOLO, 2 = CUTOFF, 3 = OFF */
static volatile uint8_t ul_preset_fx_mode;   /* MENU > AUDIO > PRESET FX: 0 = AUTHENTIC (default), 1 = FULL, 2 = DRY */
static uint8_t ul_list_cat;                  /* Browser LIST category (CAT2_*), decoupled from favorites.factory[15][11] */
static int16_t panel_mknob[7];               /* CC16..19 -> KNOB 1..4 delta accumulator (panel.c) */
static volatile int16_t ul_master_pot_sync = -1; /* ED_CRV op 85 sub 0 -> master.c / fl_daw_core.c pot sync */
#include "unleashed/curves_ul.h"
#include "unleashed/parts_ul.c"
#include "unleashed/fumi_suite.c"
#include "unleashed/skiff_state.h"
#include "unleashed/lote13/ul_scala.c"
#include "unleashed/tessera/ts_state.h"
#include "unleashed/lote01/ul_smat_state.h"
#include "unleashed/ul_rt_telem.h"
#include "unleashed/ul_sss_tail.h"
#include "unleashed/ul_fx_convol_upols.h"
#include "unleashed/ul_flavour_locks.h"
#include "unleashed/ul_scene_morph.h"
#include "unleashed/ul_cross_morph.h"
#include "unleashed/ul_string_artic.h"
#include "unleashed/lote02/ul_ar_state.h"
#include "unleashed/lote03/ul_modseq_state.h"
#include "unleashed/lote04/ul_dual_state.h"
#include "unleashed/lote05/ul_perf5_state.h"
#include "unleashed/lote06/ul_perf6_state.h"
#include "unleashed/lote07/ul_usr_smp.h"
#include "unleashed/ul_resample.h"
#include "unleashed/lote08/ul_seq_arp_state.h"
#include "unleashed/lote12/ul_sing_state.h"
#include "unleashed/lote09/ul_voxpro_state.h"
#include "unleashed/lote12/ul_hyper8_state.h"
#include "unleashed/lote12/ul_l45_state.h"
#include "unleashed/lote17/ul_wave3_fx.h"
#include "unleashed/lote18/ul_waypoints.h"

/* Inter-track float32 sidechain & Live Audio-In helper bus (zero heap, 1 KiB static) */
static float   ul_trk_sc_ring[NTRK][CTL];
static uint8_t ul_trk_sc_valid[NTRK];

static inline float ul_sc_sanitize_f32(float x)
{
    if (!(x >= -1.0f && x <= 1.0f))
        return (x > 1.0f) ? 1.0f : (x < -1.0f ? -1.0f : 0.0f);
    return x;
}

static inline void ul_sc_write_block(uint32_t ti, const float *bf, uint32_t n)
{
    uint32_t t = ti % NTRK, i;
    uint32_t cnt = (n <= CTL) ? n : CTL;
    if (!bf) {
        ul_trk_sc_valid[t] = 0u;
        return;
    }
    for (i = 0u; i < cnt; i++)
        ul_trk_sc_ring[t][i] = ul_sc_sanitize_f32(bf[i]);
    for (; i < CTL; i++)
        ul_trk_sc_ring[t][i] = 0.0f;
    ul_trk_sc_valid[t] = 1u;
}

static inline float ul_sc_read_ain(uint32_t i)
{
    uint32_t idx = (ul_ain_w - CTL + (i < CTL ? i : 0u)) & (UL_AIN_LEN - 1u);
    return (float)ul_ain_ring[idx] * (1.0f / 32768.0f);
}

/* src_mode: 0 = auto (prefer active other track, fallback LIVE AIN), 1 = LIVE AIN only, 2..9 = specific track 0..7 */
static inline float ul_sc_read_sample(uint32_t self_ti, uint32_t src_mode, uint32_t i)
{
    uint32_t s_i = (i < CTL) ? i : (CTL - 1u);
    uint32_t st = self_ti % NTRK;
    if (src_mode == 1u)
        return ul_sc_read_ain(s_i);
    if (src_mode >= 2u && src_mode < 2u + NTRK) {
        uint32_t tr = src_mode - 2u;
        if (tr != st && ul_trk_sc_valid[tr])
            return ul_trk_sc_ring[tr][s_i];
        return ul_sc_read_ain(s_i);
    }
    for (uint32_t off = 1u; off < NTRK; off++) {
        uint32_t tr = (st + NTRK - off) % NTRK;
        if (ul_trk_sc_valid[tr])
            return ul_trk_sc_ring[tr][s_i];
    }
    return ul_sc_read_ain(s_i);
}
#endif

/* SWING of a track's step clock: the track's own plus the global one, at most 100 (#31). The sequencer
 * (seq.c step_samples) and the SLICER (slicer.c sl_enter) both time steps with it. At 100 the even
 * steps are 1.4 x the straight length and the odd ones 0.6 x. */
#define SWING_MAX 100
static inline int32_t track_swing(const track_t *t)
{
    int32_t sw = t->p[P_SSWING] + song.g[G_SWING];
    return sw < 0 ? 0 : sw > SWING_MAX ? SWING_MAX : sw;
}
/* the length of step idx of a straight length `base`, swung: even steps longer, odd ones shorter */
static inline uint32_t swing_step_len(const track_t *t, uint32_t base, uint32_t idx)
{
    int32_t sw = track_swing(t) * (int32_t)base / 250;
    return base + (uint32_t)((idx & 1u) ? -sw : sw);
}

/* ----------------------------------------------------------- system --- */
#if FELUCCA_UNLEASHED
#include "unleashed/ul_fx_route.h"
#include "unleashed/ul_env_lfo_pro.h"
#include "unleashed/ul_arp_v536.h"
#endif
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")   /* slot store before the index update */
static volatile uint32_t fm1_ms;  /* milliseconds since boot (TIMER4-based, TIMER5 ISR in main.c) */
/* boot-loop guard (main.c): two boots in a row that die in the first 30 s -> UBOOT */
#define BOOTGUARD_MAGIC 0x42475244u
struct { uint32_t magic, failed, pending; } bootguard __attribute__((section(".noinit")));
