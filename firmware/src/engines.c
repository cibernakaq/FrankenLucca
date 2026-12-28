/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Engine table (order = PRESETS browsing order and the engine numbers of the editor protocol), the
 * factory patterns (SAVE > PHRASES) and the parts' sounds at power-on. */
#include "../engines/src/dsp.c"   /* Felucca-Engines (MIT): the shared DSP blocks */
#include "unleashed/ul_dsp_compat.h"
#if FELUCCA_UNLEASHED
#include "unleashed/dsp_float.h"
#endif

/* The parts' engine memory (1.5): a part plays one engine at a time, so the engines with large per-part state
 * (engine_t.mem: PHYS's slots, GRAIN's grains and index, DRUM's lanes, FM6's notes, SLICE's reverse windows)
 * keep it in one region per part instead of an array each. The region holds the state of the engine that
 * last claimed it (eng_mem_owner); a switch to another such engine zeroes its engine_t.mem bytes, which is
 * the state each had at power-on, so a switch sounds as it did with the arrays (tests/union_test.c). State
 * that runs on across notes and switches stays outside (WHEEL's wheels, GRAIN's random numbers).
 * Sized by the largest, ADPCM when it is built (else PHYS, 3 x SYMP's slot); an engine that needs more than ENG_MEM_PART grows it for
 * every part (x NPART of the pool). Zero-initialised pool section: main.c fm1_cstart clears it. */
#if FELUCCA_UNLEASHED
#define ENG_MEM_PART 34816u    /* Unleashed 32-voice pool: SLICE (32 KiB), PHYS (6 slots ~25.8 KiB), ADPCM (32v ~16.2 KiB) */
#elif FELUCCA_ADPCM
#define ENG_MEM_PART 13344u    /* ADPCM: its 192 ms echo line, 8 voices and the DSP (13288 B; the host's pointers 13320) */
#else
#define ENG_MEM_PART 12888u
#endif
static union {
    uint64_t align;
    uint8_t b[ENG_MEM_PART];
} eng_mem[NPART] __attribute__((section(".pool")));
static uint8_t eng_mem_owner[NPART];       /* engine index + 1 whose state is in the region, 0 = none (zeros) */
#define ENG_MEM(p) ((void *)eng_mem[p].b)  /* part p's region (p < NPART) */
#define ENG_MEM_FITS(name, size) _Static_assert((size) <= ENG_MEM_PART, name " state over ENG_MEM_PART")

#if FELUCCA_UNLEASHED
#include "unleashed/stallion/stallion_banks.h"
#endif
#include "eng_analog.c"   /* Local copy of Felucca-Engines (MIT) with v5.28 BLAMP tri */
#if FELUCCA_UNLEASHED
#include "unleashed/ul_analog_bank.h"
#endif
#include "../engines/src/eng_phase.c"   /* Felucca-Engines (MIT): PHASE */
#include "../engines/src/eng_lofi.c"
#if FELUCCA_UNLEASHED
#include "unleashed/ul_lofi_bank.h"
#endif
#include "eng_sample.c"
#include "eng_formant.c"
#include "../engines/src/eng_trio.c"
#if FELUCCA_UNLEASHED
typedef struct {
    dsp_hiir_2x_t hiir_up, hiir_dn;
    fm_adaa2_t adaa;
    float dc_x1, dc_y1;
} ul_mi_voice_t;

typedef struct {
    ul_mi_voice_t v[NVOICE];
} ul_mi_part_t;

ENG_MEM_FITS("MI_WRAP", sizeof(ul_mi_part_t));

static inline ul_mi_voice_t *ul_mi_claim_voice(track_t *t, const voice_t *v, uint32_t eng_id, int reset)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    ul_mi_part_t *mp;
    if (t < trk || p >= NPART || v < t->v || vi >= NVOICE)
        return 0;
    mp = (ul_mi_part_t *)ENG_MEM(p);
    if (eng_mem_owner[p] != (uint8_t)(eng_id + 1u)) {
        memset(mp, 0, sizeof(*mp));
        eng_mem_owner[p] = (uint8_t)(eng_id + 1u);
    } else if (reset) {
        dsp_hiir_2x_init(&mp->v[vi].hiir_up);
        dsp_hiir_2x_init(&mp->v[vi].hiir_dn);
        fm_adaa2_init(&mp->v[vi].adaa);
        mp->v[vi].dc_x1 = 0.0f;
        mp->v[vi].dc_y1 = 0.0f;
    }
    return &mp->v[vi];
}

static inline ul_mi_voice_t *ul_mi_get_voice(const track_t *t, const voice_t *v, uint32_t eng_id)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    if (t < trk || p >= NPART || v < t->v || vi >= NVOICE)
        return 0;
    if (eng_mem_owner[p] != (uint8_t)(eng_id + 1u))
        return 0;
    return &((ul_mi_part_t *)ENG_MEM(p))->v[vi];
}

static void ul_mi_post_add(ul_mi_voice_t *st, const int32_t *tmp, int32_t *out, uint32_t n, float drv, float makeup)
{
    uint32_t i;
    const float sc = drv * (1.0f / 32768.0f);
    const float out_sc = 32768.0f * makeup;
    for (i = 0; i < n; i++) {
        float x = (float)tmp[i] * sc;
        float u0, u1, y0, y1, s, d;
        dsp_hiir_2x_up(&st->hiir_up, x, &u0, &u1);
        y0 = fm_tanh_adaa2(u0, &st->adaa);
        y1 = fm_tanh_adaa2(u1, &st->adaa);
        s = dsp_hiir_2x_down(&st->hiir_dn, y0, y1);
        d = s - st->dc_x1 + 0.9993f * st->dc_y1;
        st->dc_x1 = s;
        st->dc_y1 = d;
        out[i] += (int32_t)(d * out_sc);
    }
}

static void analog_ul_note_on(track_t *t, voice_t *v)
{
    ul_mi_claim_voice(t, v, 0u, !v->active);
    analog_note_on(t, v);
}

static void analog_ul_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    ul_mi_voice_t *st = ul_mi_get_voice(t, v, 0u);
    int32_t tmp[CTL];
    float dn;
    if (!st) {
        analog_render(t, v, out, n, m);
        return;
    }
    if (n > CTL) n = CTL;
    memset(tmp, 0, n * sizeof(tmp[0]));
    analog_render(t, v, tmp, n, m);
    dn = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);
    ul_mi_post_add(st, tmp, out, n, 1.0f + 0.40f * dn, 1.0f / (1.0f + 0.25f * dn));
}

static const engine_t ENG_ANALOG_W2 = {
    .name = "ANALOG",
    .page_title = {"OSC", "FLT"},
    .edit = {
        {"WAVE", F_ENUM, 0, 6, 0, N_ANALOG_WAVE, 0},
        {"DTN", F_INT, 0, 127, 10, 0, "ct"},
        {"MIX", F_PCT, 0, 127, 64, 0, 0},
        {"NOIS", F_PCT, 0, 127, 0, 0, 0},
        {"CUT", F_CUTOFF, 0, 127, 90, 0, 0},
        {"RES", F_PCT, 0, 127, 30, 0, 0},
        {"DRV", F_PCT, 0, 127, 0, 0, 0},
        {"KTR", F_PCT, 0, 127, 64, 0, 0},
    },
    .presets = UL_ANALOG_PRESETS,
    .npresets = NELEM(UL_ANALOG_PRESETS),
    .note_on = analog_ul_note_on,
    .render = analog_ul_render,
    .desc = analog_desc,
    .knob = {P_E4, P_E5, P_ATK, P_REL},
    .keep = 0x03,
    .mem = sizeof(ul_mi_part_t),
};

static void phase_ul_note_on(track_t *t, voice_t *v)
{
    ul_mi_claim_voice(t, v, 2u, !v->active);
    phase_note_on(t, v);
}

static void phase_ul_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    ul_mi_voice_t *st = ul_mi_get_voice(t, v, 2u);
    int32_t tmp[CTL];
    float fn;
    if (!st) {
        phase_render(t, v, out, n, m);
        return;
    }
    if (n > CTL) n = CTL;
    memset(tmp, 0, n * sizeof(tmp[0]));
    phase_render(t, v, tmp, n, m);
    fn = (float)clamp(t->p[P_E7], 0, 127) * (1.0f / 127.0f);
    ul_mi_post_add(st, tmp, out, n, 1.0f + 0.35f * fn, 1.0f / (1.0f + 0.20f * fn));
}

static const engine_t ENG_PHASE_UL = {
    .name = "PHASE",
    .page_title = {"PHS", "LINE"},
    .edit = {
        {"WAVE", F_ENUM, 0, 7, 0, N_PD_WAVE, 0},
        {"WAVE2", F_ENUM, 0, 8, 0, N_PD_WAVE2, 0},
        {"DCW", F_PCT, 0, 127, 60, 0, 0},
        {"ENV", F_PCT, 0, 127, 64, 0, 0},
        {"DTN", F_INT, 0, 127, 0, 0, "ct"},
        {"LINE", F_ENUM, 0, 1, 0, N_PD_LINE, 0},
        {"SUB", F_PCT, 0, 127, 0, 0, 0},
        {"FOLD", F_PCT, 0, 127, 0, 0, 0},
    },
    .presets = PHASE_PRESETS,
    .npresets = NELEM(PHASE_PRESETS),
    .note_on = phase_ul_note_on,
    .render = phase_ul_render,
    .keep = 0x30,
    .knob = {P_E2, P_E3, P_E4, P_REL},
    .mem = sizeof(ul_mi_part_t),
};

static void trio_ul_note_on(track_t *t, voice_t *v)
{
    ul_mi_claim_voice(t, v, 6u, !v->active);
    trio_note_on(t, v);
}

static void trio_ul_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    ul_mi_voice_t *st = ul_mi_get_voice(t, v, 6u);
    int32_t tmp[CTL];
    if (!st) {
        trio_render(t, v, out, n, m);
        return;
    }
    if (n > CTL) n = CTL;
    memset(tmp, 0, n * sizeof(tmp[0]));
    trio_render(t, v, tmp, n, m);
    ul_mi_post_add(st, tmp, out, n, 1.0f, 1.0f);
}

static const engine_t ENG_TRIO_UL = {
    .name = "TRIO",
    .page_title = {"OSC", "TONE"},
    .edit = {
        {"WAVE", F_ENUM, 0, 15, 0, N_TRIO_WAVE, 0},
        {"INT2", F_SEMI, -24, 24, 0, 0, 0},
        {"INT3", F_SEMI, -24, 24, -12, 0, 0},
        {"DTN", F_INT, 0, 50, 6, 0, "ct"},
        {"MODE", F_ENUM, 0, 3, 0, N_TRIO_MODE, 0},
        {"CUT", F_CUTOFF, 0, 127, 80, 0, 0},
        {"RES", F_PCT, 0, 127, 40, 0, 0},
        {"PW", F_PCT, 0, 127, 64, 0, 0},
    },
    .presets = TRIO_PRESETS,
    .npresets = NELEM(TRIO_PRESETS),
    .keep = 0x03,
    .note_on = trio_ul_note_on,
    .render = trio_ul_render,
    .knob = {P_E5, P_E6, P_E7, P_E1},
    .mem = sizeof(ul_mi_part_t),
};
#endif
#include "../engines/src/eng_wheel.c"
#if FELUCCA_UNLEASHED
#include "unleashed/lote20/ul_wheel_b3.c"
#endif
#include "eng_grain.c"
#include "eng_phys.c"           /* PHYS: DaisySP physical models (phys_dsp.c, MIT) */
#include "eng_drum.c"           /* DRUM: the 8-lane kit (drum_voice.c) */
#include "../engines/src/eng_noise.c"
#if FELUCCA_UNLEASHED
#include "unleashed/ul_noise_bank.h"
#endif
#include "eng_fm6.c"            /* FM6: 6-operator FM, msfa ported (fm6_core.c, Apache-2.0) */
#include "fm4_convert.c"        /* DIGITAL's tables, and its sounds -> FM6 */
#if FELUCCA_FM4
#include "eng_digital.c"        /* DIGITAL: four-operator FM (retired; FELUCCA_FM4=1 builds it) */
#endif
#if FELUCCA_SLICE
#include "eng_slice.c"
#endif
#if FELUCCA_ADPCM
#include "eng_adpcm.c"           /* ADPCM: BRR waves and an FIR echo, its DSP ported from snes_spc (adpcm_dsp.c, LGPL-2.1+) */
#endif
#if FELUCCA_UNLEASHED
#include "unleashed/unleashed_dsp.h"
#include "unleashed/eng_vps.c"       /* 15 VPS: vector phaseshaping (Clipper) */
#include "unleashed/eng_strings.c"   /* 16 STRINGS: 1970s string ensemble (Clipper) */
#include "unleashed/eng_wseq.c"      /* 17 WSEQ: wave sequencing (Clipper) */
#include "unleashed/eng_cs80.c"      /* 18 CS80: dual-channel CS-80 style synth (CS-1) */
#include "unleashed/eng_drone.c"     /* 19 DRONE: coupled drone network + binaural beats (Caravel) */
#include "unleashed/eng_super.c"     /* 20 SUPER: polyphonic 7-saw superwave (Jangada) */
#include "unleashed/eng_terrain.c"   /* 21 TERRAIN: wave terrain synthesis (Clipper) */
#include "unleashed/eng_vector.c"    /* 22 VECTOR: 4-corner vector synthesis (Clipper) */
#include "unleashed/eng_sid.c"       /* 23 SID: MOS 6581/8580 reSID voice (Mini-Tone) */
#include "unleashed/eng_prophet.c"   /* 24 PROPHET: Prophet-5 Rev 4 style synth (Melodee) */
#include "unleashed/eng_plaits.c"    /* 25 PLAITS: 4 Mutable Instruments Plaits models (MIT) */
#include "unleashed/eng_juno.c"      /* 26 JUNO: Juno-106 DCO + OTA ladder + HPF (fm-106 / KR-106) */
#include "unleashed/eng_cz.c"        /* 27 CZ: Casio CZ-1 phase distortion + uPD933 (Melodee / MAME) */
#include "unleashed/eng_acid.c"      /* 28 ACID: TB-303 bass voice + Soft/RAT drive (X0X / Open303) */
#include "unleashed/eng_wave.c"      /* 29 WAVE: band-limited wavetable synthesis (Clipper) */
#include "unleashed/eng_stretch.c"   /* 30 STRETCH: PaulStretch-style real-FFT time stretcher (Optimist) */
#include "unleashed/eng_tone.c"      /* 31 TONE: 4-op FM with X/Y dual-output routings (Optimist) */
#include "unleashed/p5_saadet/eng_p5_saadet.c"   /* 32 P5 REV4: full Prophet-5 Rev 4 engine (Saadet, MPL-2.0) */
#include "unleashed/qg/eng_addtv_qg.c"           /* 33 ADDTV: 32v 8-partial additive synth (Quantum GammaWave) */
#include "unleashed/qg/eng_drumx_qg.c"           /* 34 DRUM-X: Microtonic A/B morphable drums (Quantum GammaWave) */
#include "unleashed/mi/eng_prism_mi.c"           /* 35 PRISM: Mutable Instruments Plaits 24 models (MIT / KARMA) */
#include "unleashed/mi/eng_elem_mi.c"            /* 36 ELEM: Mutable Instruments Elements + Ominous Voice (MIT / KARMA) */
#include "unleashed/mi/eng_rings_mi.c"           /* 37 RINGS: Mutable Instruments Rings 6 official modes (MIT) */
#include "unleashed/mi/eng_macro_mi.c"           /* 38 MACRO: Mutable Instruments Braids 48 shapes 2x OS (MIT) */
#include "unleashed/mi/eng_beads_mi.c"           /* 39 BEADS: Mutable Instruments Beads Wavetable Granular Synth (MIT) */
#include "unleashed/gen/eng_hex.c"               /* 40 HEX: 8-lane digital drum synth (LXR DSP / KARMA, GPL-3.0-only) */
#include "unleashed/caravel/va_blocks.c"         /* Caravel fixed-point VA blocks (bonszaimusic, GPL-3.0-only) */
#include "unleashed/caravel/eng_sem_crv.c"       /* 41 SEM: Oberheim SEM 2-osc + STATE LP-Notch-HP SVF (Caravel) */
#include "unleashed/caravel/eng_hades_crv.c"     /* 42 HADES: Dreadbox Hades 2-sub + 3-pole LP + BODY/DRV (Caravel) */
#include "unleashed/caravel/eng_ensemble_crv.c"  /* 43 ENSEMB: String/Choir/Dark + 6-tap stereo ensemble (Caravel) */
#include "unleashed/stallion/stallion_compat.h"  /* Stallion 1.1 shared fixed-point DSP helpers */
#include "unleashed/stallion/eng_rodeo_st.c"     /* 44 RODEO: Oberheim OB-Xa/OB-8 2-VCO Sync/X-MOD + 6-mode SVF */
#include "unleashed/stallion/eng_mare_st.c"      /* 45 MARE: Moog Matriarch 4-VCO + dual stereo ladder + paraphonic */
#include "unleashed/stallion/eng_fmx_st.c"       /* 46 FMX: 6-op multi-wave PM/FM/RING synthesizer */
#include "unleashed/stallion/eng_hybrid_st.c"    /* 47 HYBRID: 3-osc + 2-filter + 16-slot matrix + 4 macros */
#include "unleashed/p600/eng_p600.c"             /* 48 P600: Prophet-600 voice + 255 presets + SysEx (Guru-600) */
#include "unleashed/lote11/ul_wt_cache.h"       /* Shared 64-slot On-Demand Wavetable LRU Cache (.wt/.wav) */
#include "unleashed/eng_dwave.c"                 /* 49 DWAVE: DUELL band-limited wavetable engine + USR1..3 */
#include "unleashed/lote06/ul_multisample.c"     /* Lote 3 Carril 3A: Clean-room .sfz multi-sample & WAV loader */
#include "unleashed/lote06/eng_grnsm.c"          /* 50 GRNSM: Lote 06 8-mode polyphonic Sample / Grain / Stretch / Live-In */
#include "unleashed/lote09/eng_wguide.c"         /* 51 PHYS 2: Waveguide + Modal + Body Physical Modeling */
#include "unleashed/lote09/eng_voxpro.c"         /* 52 VOX PRO: Extended FOF + 5-Formant Vocal Tract */
#include "unleashed/lote11/ul_surge2_state.h"    /* SURGE XT v2 Dual-Scene 12-Oscillator State & Bindings */
#include "unleashed/lote11/eng_surge.c"          /* 53 SURGE: Surge XT v2 Dual-Scene 12-Algo Synth */
#include "unleashed/lote12/eng_voxsing.c"        /* 54 VOX SING: Bilingual Text-to-Singing Formant & FOF */
#include "unleashed/ul_wavescan.h"
#include "unleashed/lote12/eng_hyper8.c"         /* 55 HYPER8: 8-Op PM/FM/PW-Mod/HTE-Sync/PD1-3/Algo-Morph */
#include "unleashed/lote18/eng_vapro.c"          /* 56 VA PRO: 5-Model WDF/RK2 Nonlinear Virtual Analog */
#include "unleashed/lote19/eng_seeds.c"          /* 57 SEEDS: 4-Seed Waypoint Morph Synthesizer */
#include "unleashed/lote20/eng_frodhes.c"        /* 58 FRODHES: Physical-Modeling Electric Piano & Tuned Mallet */
#include "unleashed/lote20/eng_bs2.c"            /* 59 BS-MONO: Mono/Paraphonic Bass & Acid + K-WASUB */
#include "unleashed/lote20/eng_grimm.c"          /* 60 GRIMM: Dark Ambient / Ghost-Choir / Cavernous FDN */
#include "unleashed/lote22/ul_v100_serum2.h"     /* Wave 3A / v1.00 Serum 2 DSP Core & State */
#include "unleashed/lote22/ul_v100_serum2.c"     /* Wave 3A / v1.00 Chaos, Path2D, DrawFlt, Convl/NN, SceneMat */
#include "unleashed/lote20/eng_vitalis.c"        /* 61 VITALIS: Spectral Warping Wavetable (256-pt IFFT) */
#include "unleashed/lote21/eng_fauna.c"          /* 62 FAUNA: Bioacoustic Synthesis (Avian Syrinx, Insects, Frogs, Wolf, Whale) */
#include "unleashed/lote22/eng_userdsp.c"        /* 63 USER DSP: Programmable Micro-DSP Synthesizer */
#include "unleashed/lote22/eng_noisepro.c"       /* 64 NOISE PRO: 8-Algo Procedural Noise Synthesizer */
#include "unleashed/lote23/eng_pulsar.c"         /* 65 PULSAR: Pulsar, IRCAM FOF, VOSIM & Stochastic Microsound */
#include "unleashed/lote23/eng_scanned.c"        /* 66 SCANNED: Scanned Synthesis & 2D Mass-Spring Membrane */
#include "unleashed/lote23/eng_neural.c"         /* 67 NEURAL: Real-Time RTNeural DDSP Resonator */
#include "unleashed/ul_mosaic_embed.h"
#include "unleashed/lote24/eng_mosaic.c"         /* 68 MOSAIC: Corpus-Based Concatenative Synthesis */
#include "unleashed/lote24/eng_attractor.c"      /* 69 ATTRACTOR: Audio-Rate Chaotic ODEs & Cellular Automata */
#include "unleashed/lote24/eng_spectra_sms.c"    /* 70 SPECTRA: Sinusoidal + Noise + Transient SMS */
#include "unleashed/wave5/eng_tzfm_lpg.c"        /* 71 TZFM-LPG: West Coast TZFM + Buchla Wavefolder + Vactrol LPG */
#include "unleashed/wave5/eng_wind_bow.c"        /* 72 WIND-BOW: Coupled Waveguide Winds & Helmholtz Bowed Strings */
#include "unleashed/wave5/eng_textura.c"         /* 73 TEXTURA: Clean-Room Procedural Biome, Nature & Foley Soundscape */
#include "unleashed/wave6/eng_brass_lip.c"       /* 74 BRASS-LIP: Physical Lip-Reed + Flaring Brass Bell Waveguide */
#include "unleashed/wave6/eng_subharm.c"         /* 75 SUBHARM: Trautonium / Subharmonicon Subharmonic Mixture Synth */
#include "unleashed/wave6/eng_gendyn.c"          /* 76 GENDYN: Xenakis Dynamic Stochastic Waveform Synthesis */
#include "unleashed/wave6/eng_chebyshev.c"       /* 77 CHEBYSHEV: Harmonic Chebyshev Polynomial T1..T8 Morph Synth */
#include "unleashed/wave6/eng_glisson.c"         /* 78 GLISSON: Curtis Roads Glissando Microsound Swarm */
#include "unleashed/wave6/eng_lpc_bend.c"        /* 79 LPC-BEND: 10-Pole Lattice LPC Speech & Circuit-Bend Synth */
#include "unleashed/wave6/eng_bytebeat.c"        /* 80 BYTEBEAT: Anti-Aliased Algorithmic Bitwise Synthesis */
#include "unleashed/wave7/eng_phase_voc.c"       /* 81 PHASE-VOC: 1024-pt STFT Phase Vocoder & Spectral Freeze */
#include "unleashed/wave7/eng_plate_2d.c"        /* 82 PLATE-2D: 2D Kirchhoff Stiff Plate & Membrane FDTD Model */
#include "unleashed/wave7/eng_wavelet.c"         /* 83 WAVELET: Dyadic Haar/DB4/Sym4/Morlet Wavelet Packet Synth */
#include "unleashed/wave7/eng_rave_ai.c"         /* 84 RAVE-AI: Clean-Room 8D Neural Latent Timbre Decoder */
#include "unleashed/wave8/eng_tapetron.c"        /* 85 TAPE-TRON: Clean-Room Mechanical Tape-Replay Synthesizer */
#include "unleashed/wave8/eng_collide_nl.c"      /* 86 COLLIDE-NL: Nonlinear Collision & Cubic Duffing Physics */
#include "unleashed/ul_ambi_vbap.h"
#include "unleashed/wave8/eng_swarm_3d.c"        /* 87 SWARM-3D: Binaural 3D Spatial Particle Swarm Synth */
#include "unleashed/eng_modular_x.c"             /* 88 MODULAR-X: Polyphonic Semi-Modular Patchable Synth */
#include "unleashed/wave8/eng_piano_pm.c"        /* 89 PIANO-PM: 3-String Stiff Waveguide + NEON Soundboard Piano */
#include "unleashed/wave8/eng_additive64.c"      /* 90 ADDITIVE-64: 64-Partial NEON Additive Spectral Synth */
#include "unleashed/wave9/eng_wasserstein.c"     /* 91 WASSERSTEIN: 64-Partial 1D Optimal Transport Morph */
#include "unleashed/wave9/eng_phisem.c"          /* 92 PHISEM: Stochastic Particle Physical Modeling */
#include "unleashed/wave9/eng_iter_mod.c"        /* 93 ITER-MOD: Di Scipio FIS + ModFM + WPPM (4x OS) */
#include "unleashed/wave9/eng_quantum.c"         /* 94 QUANTUM: 1D Schrodinger Split-Step FFT (64-pt) */
#include "unleashed/wave9/eng_port_ham.c"        /* 95 PORT-HAM: Port-Hamiltonian Coupled Nonlinear Synth */
#include "unleashed/wave9/eng_morpho_rd.c"       /* 96 MORPHO-RD: Reaction-Diffusion + CA + Walsh-Hadamard */
#endif

/* the editor protocol, user presets and projects store these indices: append, never reorder */
static const engine_t *const ENGINES[NENGINES] = {
#if FELUCCA_UNLEASHED
    &ENG_ANALOG_W2,              /* 0 */
#else
    &ENG_ANALOG,                 /* 0 */
#endif
#if FELUCCA_FM4
    &ENG_DIGITAL,                /* 1 (ENGI_DIGITAL) */
#else
    &ENG_FM4_GONE,               /* 1: reserved (DIGITAL, retired: its sounds convert to FM6, fm4_convert.c) */
#endif
#if FELUCCA_UNLEASHED
    &ENG_PHASE_UL,               /* 2 */
#else
    &ENG_PHASE,                  /* 2 */
#endif
#if FELUCCA_UNLEASHED
    &ENG_LOFI_UL,                /* 3 (long preset names without touching Felucca-Engines submodule) */
#else
    &ENG_LOFI,                   /* 3 */
#endif
    &ENG_SAMPLE,                 /* 4 */
    &ENG_FORMANT,                /* 5 VOICE (eng_formant.c: "voice" is a sounding note in voice.c) */
#if FELUCCA_UNLEASHED
    &ENG_TRIO_UL,                /* 6 */
#else
    &ENG_TRIO,                   /* 6 */
#endif
#if FELUCCA_UNLEASHED
    &ENG_WHEEL_UL,               /* 7 (OrganVave B3 32 presets/drawbars/click/C-V/Leslie) */
#else
    &ENG_WHEEL,                  /* 7 */
#endif
    &ENG_GRAIN,                  /* 8 */
    &ENG_PHYS,                   /* 9 (ENGI_PHYS) */
    &ENG_DRUM,                   /* 10 (ENGI_DRUM) */
#if FELUCCA_UNLEASHED
    &ENG_NOISE_UL,               /* 11 (16 presets + pan comp without touching submodule) */
#else
    &ENG_NOISE,                  /* 11 */
#endif
    &ENG_FM6,                    /* 12 (ENGI_FM6) */
#if FELUCCA_SLICE
    &ENG_SLICE,                  /* 13 (FELUCCA_SLICE=0 builds without it) */
#endif
#if FELUCCA_ADPCM
    &ENG_ADPCM,                  /* 14 (ENGI_ADPCM; FELUCCA_ADPCM=0 builds without it) */
#endif
#if FELUCCA_UNLEASHED
    &ENG_VPS,                    /* 15 (ENGI_VPS) */
    &ENG_STRINGS,                /* 16 (ENGI_STRINGS) */
    &ENG_WSEQ,                   /* 17 (ENGI_WSEQ) */
    &ENG_CS80,                   /* 18 (ENGI_CS80) */
    &ENG_DRONE,                  /* 19 (ENGI_DRONE) */
    &ENG_SUPER,                  /* 20 (ENGI_SUPER) */
    &ENG_TERRAIN,                /* 21 (ENGI_TERRAIN) */
    &ENG_VECTOR,                 /* 22 (ENGI_VECTOR) */
    &ENG_SID,                    /* 23 (ENGI_SID) */
    &ENG_PROPHET,                /* 24 (ENGI_PROPHET) */
    &ENG_PLAITS,                 /* 25 (ENGI_PLAITS) */
    &ENG_JUNO,                   /* 26 (ENGI_JUNO) */
    &ENG_CZ,                     /* 27 (ENGI_CZ) */
    &ENG_ACID,                   /* 28 (ENGI_ACID) */
    &ENG_WAVE,                   /* 29 (ENGI_WAVE) */
    &ENG_STRETCH,                /* 30 (ENGI_STRETCH) */
    &ENG_TONE,                   /* 31 (ENGI_TONE) */
    &ENG_P5_SAADET,              /* 32 (ENGI_P5) */
    &ENG_ADDTV,                  /* 33 (ENGI_ADDTV) */
    &ENG_DRUMX,                  /* 34 (ENGI_DRUMX) */
    &ENG_PRISM_MI,               /* 35 (ENGI_PRISM) */
    &ENG_ELEM_MI,                /* 36 (ENGI_ELEM) */
    &ENG_RINGS_MI,               /* 37 (ENGI_RINGS) */
    &ENG_MACRO_MI,               /* 38 (ENGI_MACRO) */
    &ENG_BEADS_MI,               /* 39 (ENGI_BEADS) */
    &ENG_HEX,                    /* 40 (ENGI_HEX) */
    &ENG_SEM,                    /* 41 (ENGI_SEM) */
    &ENG_HADES,                  /* 42 (ENGI_HADES) */
    &ENG_ENSEMBLE,               /* 43 (ENGI_ENSEMBLE) */
    &ENG_RODEO,                  /* 44 (ENGI_RODEO) */
    &ENG_MARE,                   /* 45 (ENGI_MARE) */
    &ENG_FMX,                    /* 46 (ENGI_FMX) */
    &ENG_HYBRID,                 /* 47 (ENGI_HYBRID) */
    &ENG_P600,                   /* 48 (ENGI_P600) */
    &ENG_DWAVE,                  /* 49 (ENGI_DWAVE) */
    &ENG_GRNSM,                  /* 50 (ENGI_GRNSM) */
    &ENG_PHYS2,                  /* 51 (ENGI_PHYS2) */
    &ENG_VOXPRO,                 /* 52 (ENGI_VOXPRO) */
    &ENG_SURGE,                  /* 53 (ENGI_SURGE) */
    &ENG_VOXSING,                /* 54 (ENGI_VOXSING) */
    &ENG_HYPER8,                 /* 55 (ENGI_HYPER8) */
    &ENG_VAPRO,                  /* 56 (ENGI_VAPRO) */
    &ENG_SEEDS,                  /* 57 (ENGI_SEEDS) */
    &ENG_FRODHES,                /* 58 (ENGI_FRODHES) */
    &ENG_BSMONO,                 /* 59 (ENGI_BSMONO) */
    &ENG_GRIMM,                  /* 60 (ENGI_GRIMM) */
    &ENG_VITALIS,                /* 61 (ENGI_VITALIS) */
    &ENG_FAUNA,                  /* 62 (ENGI_FAUNA) */
    &ENG_USERDSP,                /* 63 (ENGI_USERDSP) */
    &ENG_NOISEPRO,               /* 64 (ENGI_NOISEPRO) */
    &ENG_PULSAR,                 /* 65 (ENGI_PULSAR) */
    &ENG_SCANNED,                /* 66 (ENGI_SCANNED) */
    &ENG_NEURAL,                 /* 67 (ENGI_NEURAL) */
    &ENG_MOSAIC,                 /* 68 (ENGI_MOSAIC) */
    &ENG_ATTRACTOR,              /* 69 (ENGI_ATTRACTOR) */
    &ENG_SPECTRA,                /* 70 (ENGI_SPECTRA) */
    &ENG_TZFM_LPG,               /* 71 (ENGI_TZFM_LPG) */
    &ENG_WIND_BOW,               /* 72 (ENGI_WIND_BOW) */
    &ENG_TEXTURA,                /* 73 (ENGI_TEXTURA) */
    &ENG_BRASS_LIP,              /* 74 (ENGI_BRASS_LIP) */
    &ENG_SUBHARM,                /* 75 (ENGI_SUBHARM) */
    &ENG_GENDYN,                 /* 76 (ENGI_GENDYN) */
    &ENG_CHEBYSHEV,              /* 77 (ENGI_CHEBYSHEV) */
    &ENG_GLISSON,                /* 78 (ENGI_GLISSON) */
    &ENG_LPC_BEND,               /* 79 (ENGI_LPC_BEND) */
    &ENG_BYTEBEAT,               /* 80 (ENGI_BYTEBEAT) */
    &ENG_PHASE_VOC,              /* 81 (ENGI_PHASE_VOC) */
    &ENG_PLATE_2D,               /* 82 (ENGI_PLATE_2D) */
    &ENG_WAVELET,                /* 83 (ENGI_WAVELET) */
    &ENG_RAVE_AI,                /* 84 (ENGI_RAVE_AI) */
    &ENG_TAPETRON,               /* 85 (ENGI_TAPETRON) */
    &ENG_COLLIDE_NL,             /* 86 (ENGI_COLLIDE_NL) */
    &ENG_SWARM_3D,               /* 87 (ENGI_SWARM_3D) */
    &ENG_MODULARX,               /* 88 (ENGI_MODULARX) */
    &ENG_PIANO_PM,               /* 89 (ENGI_PIANO_PM) */
    &ENG_ADDITIVE64,             /* 90 (ENGI_ADDITIVE64) */
    &ENG_WASSERSTEIN,            /* 91 (ENGI_WASSERSTEIN) */
    &ENG_PHISEM,                 /* 92 (ENGI_PHISEM) */
    &ENG_ITER_MOD,               /* 93 (ENGI_ITER_MOD) */
    &ENG_QUANTUM,                /* 94 (ENGI_QUANTUM) */
    &ENG_PORT_HAM,               /* 95 (ENGI_PORT_HAM) */
    &ENG_MORPHO_RD,              /* 96 (ENGI_MORPHO_RD) */
#endif
};

/* a track's engine number as an index (the audio paths: a compare, cheaper than % NENGINES; a bad number: 0) */
static inline uint32_t eng_idx(uint32_t e) { return e < NENGINES ? e : 0u; }

/* part t's engine memory goes to its engine (t->engine; voice.c engine_block, once a block: on a switch, after
 * the old engine's fade, before any note on the new one): zeroed (its engine_t.mem bytes) when another
 * engine's state is in it. An engine without memory leaves it as it is: a switch back finds its state. */
static void eng_mem_claim(const track_t *t)
{
    uint32_t p = (uint32_t)(t - trk), e, k, n;
    uint32_t *w;
    if (p >= NPART)
        return;
    e = eng_idx(t->engine);
    n = ENGINES[e]->mem;
    if (!n || eng_mem_owner[p] == e + 1u)
        return;
    w = (uint32_t *)ENG_MEM(p);
    for (k = 0; k < (n + 3u) / 4u; k++)
        w[k] = 0;
    eng_mem_owner[p] = (uint8_t)(e + 1u);
}

/* the sample source a track's sound plays that has no data (SAMPLE's SET, GRAIN's SRC, SLICE's SRC: an empty or
 * invalid user slot, a set or PIANO this build lacks): its name (it plays a sine: eng_sample.c smp_sine), 0 = none;
 * *code a small number for it (1.., per engine and source) so the UI says it once (ui_input.c sample_notice) */
static uint8_t snd_said[NTRK];   /* per track: the code last said, 0 = none (a project load clears them: said again) */
static const char *snd_missing(const track_t *t, uint32_t *code)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    uint32_t si = (uint32_t)t->p[P_E0] % SMP_NALL;
#if FELUCCA_SLICE
    if (e == &ENG_SLICE) {
        si = slc_src_of(t->p);
        *code = 64u + si;
        return slc_get(si) ? 0 : N_SLC_SRC[si];
    }
#endif
    if (e != &ENG_SAMPLE && e != &ENG_GRAIN)
        return 0;
    *code = (e == &ENG_GRAIN ? 32u : 1u) + si % 32u;
    return smp_set_missing(si) ? SMP_ALL_NAMES[si] : 0;
}

/* the order the engines are shown in (PRESETS browsing and its ENG knob, the EDIT layer's keys, the editor's list):
 * engine indices, never DIGITAL's reserved 1 (with FELUCCA_FM4 it follows FM6). The indices stay as they are (the
 * stores and the protocol hold them); only this table orders them */
static const uint8_t ENGINE_ORDER[NENG_SHOWN] = {
#if FELUCCA_UNLEASHED
    /* Family 1: Flagship Hybrid & Wavetable (11) */
    ENGI_SURGE,                  /* SURGE */
    ENGI_VITALIS,                /* VITALIS */
    ENGI_WAVE,                   /* WAVE */
    ENGI_HYPER8,                 /* HYPER8 */
    ENGI_SEEDS,                  /* SEEDS */
    ENGI_SPECTRA,                /* SPECTRA */
    ENGI_WSEQ,                   /* WSEQ */
    ENGI_VECTOR,                 /* VECTOR */
    ENGI_VPS,                    /* VPS */
    ENGI_TERRAIN,                /* TERRAIN */
    ENGI_MOSAIC,                 /* MOSAIC */
    /* Family 2: Virtual Analog & Classics (10) */
    ENGI_P5,                     /* P5 */
    ENGI_P600,                   /* POLY-600 */
    ENGI_JUNO,                   /* J-106 */
    ENGI_CS80,                   /* CS-POLY */
    ENGI_VAPRO,                  /* VA PRO */
    ENGI_BSMONO,                 /* BS-MONO */
    ENGI_MARE,                   /* MARE */
    0,                           /* ANALOG */
    ENGI_STRINGS,                /* STRINGS */
    ENGI_SID,                    /* SID */
    /* Family 3: FM, Phase, Waveshaping & Chaos (5 + FM4) */
    12,                          /* FM6 */
#if FELUCCA_FM4
    1,                           /* DIGITAL */
#endif
    ENGI_CZ,                     /* CZ */
    ENGI_CHEBYSHEV,              /* CHEBYSHEV */
    ENGI_TZFM_LPG,               /* TZFM-LPG */
    ENGI_ATTRACTOR,              /* ATTRACTOR */
    /* Family 4: Physical Modeling, Winds, Keys & Organs (13) */
    ENGI_FRODHES,                /* FRODHES */
    7,                           /* TONEWHEEL */
    ENGI_TAPETRON,               /* TAPE-TRON */
    ENGI_PIANO_PM,               /* PIANO-PM */
    ENGI_PHYS2,                  /* PHYS 2 */
    ENGI_WIND_BOW,               /* WIND-BOW */
    ENGI_BRASS_LIP,              /* BRASS-LIP */
    ENGI_PLATE_2D,               /* PLATE-2D */
    ENGI_COLLIDE_NL,             /* COLLIDE-NL */
    ENGI_RINGS,                  /* RINGS */
    ENGI_ELEM,                   /* ELEM */
    ENGI_MACRO,                  /* BRAIDS */
    ENGI_SCANNED,                /* SCANNED */
    ENGI_PULSAR,                 /* PULSAR */
    /* Family 5: Granular, Sampler & Vocoder (9) */
    ENGI_GRNSM,                  /* GRNSM */
    ENGI_BEADS,                  /* BEADS */
    4,                           /* SAMPLE */
    13,                          /* SLICE */
    ENGI_GRIMM,                  /* GRIMM */
    ENGI_VOXPRO,                 /* VOX PRO */
    ENGI_VOXSING,                /* LYRIC-VOX (#54 HNM-6F DDSP + Neural WAV) */
    ENGI_LPC_BEND,               /* LPC-BEND */
    ENGI_DRONE,                  /* DRONE */
    /* Family 6: Bio-Acoustic, Organic & Percussion (6) */
    ENGI_FAUNA,                  /* FAUNA */
    ENGI_TEXTURA,                /* TEXTURA */
    ENGI_NOISEPRO,               /* NOISE PRO */
    ENGI_DRUMX,                  /* DRUM-X */
    ENGI_HEX,                    /* HEX */
    10,                          /* DRUM */
    /* Family 7: Modular, AI & User WASM (4) */
    ENGI_PRISM,                  /* PLAITS */
    ENGI_MODULARX,               /* MODULAR-X */
    ENGI_RAVE_AI,                /* RAVE-AI */
    ENGI_USERDSP,                /* USER DSP */
    /* Family 8: Experimental, Spectral & Microsound (7) */
    ENGI_SUBHARM,                /* SUBHARM */
    ENGI_GENDYN,                 /* GENDYN */
    ENGI_GLISSON,                /* GLISSON */
    ENGI_BYTEBEAT,               /* BYTEBEAT */
    ENGI_PHASE_VOC,              /* PHASE-VOC */
    ENGI_WAVELET,                /* WAVELET */
    ENGI_SWARM_3D,               /* SWARM-3D */
    ENGI_ADDITIVE64,             /* ADDITIVE-64 */
    ENGI_WASSERSTEIN,            /* WASSERSTEIN */
    ENGI_PHISEM,                 /* PHISEM */
    ENGI_ITER_MOD,               /* ITER-MOD */
    ENGI_QUANTUM,                /* QUANTUM */
    ENGI_PORT_HAM,               /* PORT-HAM */
    ENGI_MORPHO_RD,              /* MORPHO-RD */
#else
    0,                           /* ANALOG */
    12,                          /* FM6 */
#if FELUCCA_FM4
    1,                           /* DIGITAL */
#endif
    2, 3, 4, 5, 6, 7, 8, 9,      /* PHASE LOFI SAMPLE VOICE TRIO WHEEL GRAIN PHYS */
    11,                          /* NOISE */
#if FELUCCA_SLICE
    13,                          /* SLICE */
#endif
    10,                          /* DRUM */
#if FELUCCA_ADPCM
    14,                          /* ADPCM (1.8): after the 13 classic Felucca engines */
#endif
#endif
};

/* the engines one can pick (engine 1 only with FELUCCA_FM4), in ENGINE_ORDER: eng_ok(e), the n-th of them
 * eng_vis(n), e's place among them eng_rank(e), the next / previous one eng_step(e, dir) (wraps) */
static int eng_ok(uint32_t e)
{
    return e < NENGINES && (FELUCCA_FM4 || e != ENGI_DIGITAL) && !ul_engine_is_retired(e);
}
static uint32_t eng_vis(uint32_t n) { return ENGINE_ORDER[n % NENG_SHOWN]; }
static uint32_t eng_rank(uint32_t e)
{
    uint32_t n;
    if (e < NENGINES && ul_engine_is_retired(e))
        e = ul_engine_resolve_alias((uint8_t)e);
    if (!eng_ok(e))
        e = ENGI_FM6;                            /* (DIGITAL without FELUCCA_FM4: its sounds play as FM6) */
    for (n = 0; n < NENG_SHOWN && ENGINE_ORDER[n] != e; n++)
        ;
    return n < NENG_SHOWN ? n : 0u;
}
static uint32_t eng_step(uint32_t e, int32_t dir)
{
    return eng_vis((eng_rank(e % NENGINES) + (dir > 0 ? 1u : NENG_SHOWN - 1u)) % NENG_SHOWN);
}

/* factory sequence patterns: SAVE > PHRASES loads one into the selected track (ui.c pat_load); a preset
 * only suggests one with PAT(n), loading a sound never touches the steps. Absolute notes, loaded as they
 * are (DRUM plays them as GM drums, SLICE as slices; SCL TRANS and OCT transpose): 0 = rest;
 * flags 1 = accent, 2 = slide, 4 = tie (holds the previous note). Names: at most 8 characters */
#define T_ 4
static const struct {
    const char *name;
    uint8_t note[16], flags[16];
} PATTERNS[] = {
    {"ACID", {45, 45, 57, 45, 0, 48, 45, 55, 45, 0, 57, 52, 45, 48, 0, 50},          /* 1 */
     {1, 0, 2, 0, 0, 0, 1, 2, 0, 0, 1, 0, 0, 2, 0, 1}},
    {"OFFBEAT", {0, 36, 0, 36, 0, 36, 0, 48, 0, 36, 0, 36, 0, 39, 0, 43},          /* 2 bass */
     {0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0}},
    {"MELODY", {60, 0, 67, 0, 72, 67, 0, 64, 62, 0, 69, 0, 74, 69, 0, 67},         /* 3 pluck */
     {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}},
    {"LEAD", {72, 0, 0, 74, 0, 0, 76, 0, 79, 0, 76, 0, 74, 0, 0, 0},               /* 4 */
     {1, T_, 0, 2, T_, 0, 0, 0, 1, 0, 2, 0, 0, T_, T_, 0}},
    {"PAD", {60, 0, 0, 0, 0, 0, 0, 0, 57, 0, 0, 0, 55, 0, 0, 0},                   /* 5 long notes */
     {0, T_, T_, T_, T_, T_, T_, 0, 0, T_, T_, 0, 0, T_, T_, 0}},
    {"KEYS", {0, 0, 60, 0, 0, 63, 0, 0, 0, 0, 60, 0, 0, 65, 0, 63},                /* 6 offbeat stabs */
     {0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0}},
    {"BELL", {72, 0, 0, 79, 0, 0, 84, 0, 0, 0, 76, 0, 0, 0, 0, 0},                 /* 7 sparse */
     {1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"SUB", {36, 0, 0, 0, 0, 0, 0, 36, 0, 0, 34, 0, 0, 0, 0, 0},                   /* 8 low, held */
     {1, T_, T_, T_, 0, 0, 0, 0, 0, 0, 0, T_, T_, T_, 0, 0}},
    /* SLICE (eng_slice.c): note = C4 + slice */
    {"CHOP", {60, 61, 62, 67, 64, 65, 60, 69, 68, 70, 62, 67, 72, 72, 74, 64},     /* 9 16 slices re-ordered */
     {1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0}},
    {"STUTTER", {60, 60, 61, 61, 62, 0, 63, 63, 64, 65, 65, 0, 66, 66, 66, 67},    /* 10 8 slices, repeats */
     {1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0}},
    {"SLICES", {60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75},   /* 11 in order */
     {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}},
    /* DRUM (General MIDI: 36 kick, 38 snare, 42 closed / 46 open hi-hat) */
    {"BEAT", {36, 42, 42, 42, 38, 42, 36, 42, 36, 42, 42, 36, 38, 42, 46, 42},     /* 12 */
     {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}},
    /* 16ths up a C minor arpeggio, twice: the line the ARP presets (RAVE, ARP 8BIT, ARP LEAD) suggest
     * now that the arpeggiator is the track's and a preset no longer switches it on */
    {"ARP", {48, 51, 55, 60, 63, 67, 72, 75, 48, 51, 55, 60, 63, 67, 72, 75},       /* 13 */
     {1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0}},
};
#undef T_
#define NPATTERNS (sizeof PATTERNS / sizeof PATTERNS[0])

/* the parts at power-on (engine, preset, PATTERNS[n - 1] in the sequencer, 0 = empty: all are): bass, pad, lead, drums */
static const uint8_t TRK_DEF[NPART][3] = {
    {0, 4, 0}, {ENGI_FM6, 4, 0}, {3, 0, 0}, {ENGI_DRUM, 0, 0}, /* ANALOG ACID,
                                                                 * FM6 PAD (was DIGITAL PAD), LOFI PULSE LD, DRUM KIT */
#if NPART >= 8u
#if FELUCCA_UNLEASHED
    {ENGI_SURGE, 0, 0}, {ENGI_FRODHES, 0, 0}, {ENGI_BSMONO, 0, 0}, {ENGI_TEXTURA, 0, 0},
#else
    {0, 4, 0}, {ENGI_FM6, 4, 0}, {3, 0, 0}, {ENGI_DRUM, 0, 0},
#endif
#endif
};
static uint32_t trk_def_engine(uint32_t i) { return TRK_DEF[i % NPART][0]; }
