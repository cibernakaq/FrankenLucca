/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Lote 16 / Wave 1-4 / v0.50: Contextual 480x360 Help Overlay.
 * Triggered by HOLD [GLO] + [EDIT]. Documents all 56/57 synthesis engines
 * (incl. #0 ANALOG 48 OSS, #5/#52 vocal tracts, #25 PL:LIT, #35 PLAITS,
 * #38 BRAIDS, #55 HYPER8 K-FOLD/K-HYPR, #56 VA PRO COMB/FORMNT), Wave 1-4 &
 * Lote 3/5 pages (WAVE+ WaveDraw/SpecDraw, TAPE MOT, WAYPNTS FAVS 1-8,
 * 26-mode ARP STRUM/ROAM/8 SNAP, 13-row GR_BROWSE), ORB360 (#46), Slicer #17.
 */
#ifndef UL_HELP_C
#define UL_HELP_C

typedef struct {
    const char *method;
    const char *character;
    const char *pages;
} ul_help_eng_t;

/* Indexed 0..57 matching ENGINES[] in engines.c */
static const ul_help_eng_t UL_HELP_ENG[] = {
    /*  0 ANALOG  */ {"VIRTUAL ANALOG (48 OSS PRESETS)", "2x VA osc + sub/pwm + 6-mode VCF + 48 OSS presets.", "EDIT 1..2, FILTER, SUB, DUAL, TWIN, VOICE"},
    /*  1 DIGITAL */ {"4-OP FM (LEGACY)", "Classic 4-operator FM/PM synthesis.", "EDIT 1..2, OP1..4 ENV, OP LEVEL"},
    /*  2 PHASE   */ {"PHASE DISTORTION (CZ-STYLE)", "Resonant phase-shaped waveforms with crisp harmonics.", "EDIT 1..2, SUB, TWIN FLT, VOICE"},
    /*  3 LOFI    */ {"LO-FI / BIT-CRUSHED WAVE", "Aliased 8-bit wavetables, sample-rate crunch & grit.", "EDIT 1..2, SUB, TWIN FLT, VOICE"},
    /*  4 SAMPLE  */ {"ROMPLER / USER SAMPLE PLAYER", "Built-in PCM sets & custom flash sample playback.", "EDIT 1..2, SUB, TWIN FLT, VOICE"},
    /*  5 VOICE   */ {"FORMANT VOCAL (CALIBRATED)", "4-pole calibrated vocal formant bank + glottal pulse.", "EDIT 1..2, TWIN FLT, DIGI FRM, VOICE"},
    /*  6 TRIO    */ {"3-OSC UNISON CHORD / LEAD", "Triple detuned oscillators for thick chords & leads.", "EDIT 1..2, SUB, TWIN FLT, VOICE"},
    /*  7 TONEWHEEL */ {"TONEWHEEL ORGAN (9 DRAWBARS)", "Additive drawbars, percussion & rotary character.", "EDIT 1..2 (drawbar visual), VOICE"},
    /*  8 GRAIN   */ {"GRANULAR SAMPLE CLOUD", "Micro-sound grain spray, density, jitter & pitch.", "EDIT 1..2, TWIN FLT, VOICE"},
    /*  9 PHYS    */ {"PHYSICAL MODEL (KARPLUS/STR)", "Plucked string & bowed resonator waveguide.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 10 DRUM    */ {"8-LANE PERCUSSION KIT", "BD/SD/CP/CH/OH/TM/RS/CB synth + sample kits.", "EDIT 1..2, LANES 1..2, LANE MIX"},
    /* 11 NOISE   */ {"NOISE & TEXTURE GENERATOR", "Filtered pink/white/metallic noise & sweeps.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 12 FM6     */ {"6-OP DX7 FM SYNTHESIS", "32 algorithms, 6 ops, feedback & .syx bank import.", "EDIT 1..2, OPERATOR, OP ENV, OP2, ALL OPS"},
#if FELUCCA_SLICE
    /* 13 SLICE   */ {"BEAT SLICER / TRANSIENT LOOP", "BREAK/PIANO/USR1-3 slicer with AUTO/MAN/REV & LOOP.", "EDIT 1..2, SLICES, VOICE"},
#endif
#if FELUCCA_ADPCM
    /* 14 ADPCM   */ {"ADPCM RETRO PCM / CHIPS", "4-bit compressed hardware sampler voices.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
    /* 15 VPS     */ {"VECTOR PHASE SHAPING", "Dual-inflection phase shaper for vocal & formant sweeps.", "EDIT 1..2, SUB, TWIN FLT, VOICE"},
    /* 16 STRINGS */ {"ENSEMBLE STRING MACHINE", "Divide-down octave oscillators + lush BBD ensemble.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 17 WSEQ    */ {"WAVE SEQUENCER (WAVESTATION)", "Step-morphing wave sequences with crossfade.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 18 CS-POLY */ {"CS-STYLE DUAL ANALOG EXPRESSIVE", "Dual HP/LP resonant filters, brass/string bloom.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 19 DRONE   */ {"LATCHING DRONE / HARMONIC", "Self-sustaining polyphonic drone oscillators & latch.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 20 SUPER   */ {"7-SAW SUPERSAW STACK", "JP-style detuned multi-saw wall of sound.", "EDIT 1..2, SUB, TWIN FLT, VOICE"},
    /* 21 TERRAIN */ {"2D WAVE TERRAIN SYNTH", "Orbital trajectories across 2D harmonic surfaces.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 22 VECTOR  */ {"4-CORNER VECTOR SYNTH", "XY morphing across 4 oscillator waves + auto orbit.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 23 SID     */ {"C64 6581/8580 CHIPTUNES", "3-oscillator SID waves, ring mod, sync & multi-mode VCF.", "EDIT 1..2, SUB, TWIN FLT, VOICE"},
    /* 24 PROPHET */ {"PROPHET-STYLE POLY ANALOG", "Warm dual-oscillator subtractive with poly-mod feel.", "EDIT 1..2, SUB, TWIN FLT, VOICE"},
    /* 25 PL:LIT  */ {"MI PLAITS LITE (4 MODELS)", "Fixed-point Wavefold, Swarm, Harmonics & Chord synth.", "EDIT 1..2, TWIN FLT, DIGI FRM, VOICE"},
    /* 26 J-106   */ {"J-STYLE DCO + SUB + CHORUS", "Classic DCO saw/pulse + sub + lush analog chorus.", "EDIT 1..2, SUB, TWIN FLT, VOICE"},
    /* 27 CZ      */ {"CASIO CZ-101 PHASE DISTORT", "Double-DCW phase distortion timbres & ring/noise.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 28 ACID    */ {"TB-303 BASSLINE + ACCENT", "Acid saw/square, diode ladder VCF, slide & accent.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 29 WAVE    */ {"SURGE / PROCEDURAL WAVETABLE", "64-slot wavetable sweep + WAVE+ morph & phase warp.", "EDIT 1..2, WAVE+, SUB, TWIN FLT, VOICE"},
    /* 30 STRETCH */ {"PAULSTRETCH SPECTRAL FREEZE", "Ultra-long lush spectral pad resynthesis.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 31 TONE    */ {"UPD933 CZ-STYLE PHASE/RING", "Crispy digital phase/ring modulation synthesis.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 32 P5      */ {"5-VOICE REV POLY ANALOG (SAADET)", "Authentic SSM/CEM VCOs, Poly-Mod & 4-pole LP VCF.", "EDIT 1..2, P5 OSC, P5 FLT, P5 ENV, P5 MOD"},
    /* 33 ADDTV   */ {"16-PARTIAL ADDITIVE SYNTH", "Spectral partial tilt, odd/even & harmonic warp.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 34 DRUM-X  */ {"EXTENDED 8-LANE DRUM SYNTH", "Synthesized analog/FM drums with per-lane tune/decay.", "EDIT 1..2, LANES 1..2, LANE MIX"},
    /* 35 PLAITS  */ {"MI PLAITS 24-MODEL DSP (MIT)", "Official 24 Plaits engines incl. DX7, speech & chords.", "EDIT 1..2, PLAITS+, TWIN FLT, VOICE"},
    /* 36 ELEM    */ {"MI ELEMENTS + OMINOUS", "Bow/blow/strike exciter into modal resonator.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 37 RINGS   */ {"MI RINGS 6-MODE RESONATOR", "Modal, sympathetic, string & FM physical modeling.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 38 BRAIDS  */ {"MI BRAIDS 48-SHAPE MACRO (MIT)", "48 iconic digital/analog macro oscillator models.", "EDIT 1..2, BRAIDS+, TWIN FLT, VOICE"},
    /* 39 BEADS   */ {"MI BEADS WAVETABLE GRANULAR", "Wavetable granular synth with density, pitch & seed.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 40 HEX     */ {"LXR-02 6-VOICE DRUM DSP", "Punchy FM/VA/karplus percussion synthesis.", "EDIT 1..2, LANES 1..2, LANE MIX"},
    /* 41 SVF-ANALOG */ {"ANALOG 12DB STATE-VARIABLE VCF", "Classic 12dB state-variable LP/BP/HP/Notch VCF.", "EDIT 1..2, SUB, TWIN FLT, VOICE"},
    /* 42 BASS-DRIVE */ {"MONOPHONIC BASS / SUB", "Thick sub-harmonic bass synthesizer + drive.", "EDIT 1..2, SUB, TWIN FLT, VOICE"},
    /* 43 ENSEMB  */ {"6-TAP STEREO ENSEMBLE", "Multi-tap string & choir ensemble synthesizer.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 44 RODEO   */ {"STALLION VA/WAVE SYNTH", "Expressive analog/digital lead & pad engine.", "EDIT 1..2, SUB, TWIN FLT, VOICE"},
    /* 45 MARE    */ {"STALLION DUAL VCO + VCF", "Thick dual-VCO analog modeling with snappy VCF.", "EDIT 1..2, SUB, TWIN FLT, VOICE"},
    /* 46 FMX     */ {"STALLION MULTI-ALGO FM", "Clean 4-op FM with harmonic shaping & feedback.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 47 HYBRID  */ {"STALLION HYBRID WAVETABLE", "Wavetable oscillator into resonant analog filter.", "EDIT 1..2, SUB, TWIN FLT, VOICE"},
    /* 48 POLY-600 */ {"600-SERIES DUAL VCO POLYSYNTH", "16v/6v/8v dual VCO, resonant VCF & Poly-Mod.", "EDIT 1..2, OSC2, MIXER, FILTER, FLT ENV, POLYMOD"},
    /* 49 DWAVE   */ {"DUELL WAVETABLE + USER .WT", "26 tables + user .wt/.wav slots with phase/fold.", "EDIT 1..2, SUB, DUAL, TWIN, VOICE"},
    /* 50 GRNSM   */ {"GRANULAR + RESONATOR SM", "Stereo granular cloud with feedback comb filter.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 51 PHYS 2  */ {"WAVEGUIDE + MODAL + BODY", "Coupled acoustic body & dispersion physical model.", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 52 VOX PRO */ {"5-FORMANT VOCAL + FOF (7 TRACT)", "Extended FOF + 7 calibrated vocal tracts (5 formants).", "EDIT 1..2, TWIN FLT, VOICE"},
    /* 53 SURGE   */ {"SURGE XT MULTI-ALGO", "Classic/Modern/Window/Alias/FM3/WT + 700+ presets.", "EDIT 1..2, SUB, DUAL, TWIN, VOICE"},
    /* 54 VOXSING */ {"BILINGUAL TEXT-TO-SINGING", "Phoneme G2P singing synthesizer (ES/EN <= 60 chars).", "EDIT 1..2 (syllable), TWIN FLT, VOICE"},
    /* 55 HYPER8  */ {"8-OP PM/FM/PD + KERNEL MATRIX", "8-op FM/PM/PW/Sync + K-FOLD/K-HYPR + H8 MACRO rigs.", "EDIT 1..2 (8-op graph), H8 MACRO, TWIN FLT, VOICE"},
#ifdef ENGI_VAPRO
    /* 56 VA PRO  */ {"VA PRO (7 WDF/COMB/FORMNT)", "5 WDF/ZDF Ladder/SVF/K35 + COMB/FORMNT (7 models).", "EDIT 1..2, VA PRO+, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_SEEDS
    /* 57 SEEDS   */ {"4-SEED WAYPOINT MORPH SYNTH", "4-seed A->B->C->D morph, ADD/RM/FM/HYBRD, scatter & dust.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_FRODHES
    /* 58 FRODHES */ {"PHYSICAL TINE & MALLET MODEL", "MK1/Dyno/Wurli/Vibes/Marimba modal tines + pickup bark & tremolo.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_BSMONO
    /* 59 BS-MONO */ {"DUAL DCO + K-WASUB BASS / ACID", "2x PolyBLEP DCO + sub-osc + FLT FM + 12/24dB OTA/Diode + LFO GRID.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_GRIMM
    /* 60 GRIMM   */ {"DARK AMBIENT & GHOST CHOIR FDN", "Detuned dark osc + 3-band ghost formants + tape dust + 4-line FDN.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_VITALIS
    /* 61 VITALIS */ {"SPECTRAL WARP WAVETABLE (IFFT)", "8x8 harmonic tables, 8 spectral morphs, 7 wave warps & unison.", "EDIT 1..2 (spec+warp), TWIN FLT, VOICE"},
#endif
#ifdef ENGI_FAUNA
    /* 62 FAUNA   */ {"BIOACOUSTIC SYRINX & VOCAL TRACT", "8 species (songbird, cicada, cricket, frogs, wolf, growl, whale) + BIO-CALL.", "EDIT 1..2 (species/play), TWIN FLT, VOICE"},
#endif
#ifdef ENGI_USERDSP
    /* 63 USER DSP */ {"PROGRAMMABLE MICRO-DSP CORE", "8 DSP topologies (VA-FOLD, PM-BELL, SUPR-WT, PHAS-PD, FORMNT, ADD, RING, NOIS).", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_NOISEPRO
    /* 64 NOISE PRO */ {"8-ALGO PROCEDURAL NOISE SYNTH", "VELVET/PERLIN/WDF-NZ/RESO-3/SHPRD/CRACKL/BITGLCH/DUST3D.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_PULSAR
    /* 65 PULSAR  */ {"PULSAR, FOF & MICROSOUND TRAIN", "Curtis Roads pulsaret duty/formant, 5 windows, stoch mask & ADAA2.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_SCANNED
    /* 66 SCANNED */ {"64-NODE SCANNED 2D MEMBRANE", "Damped symplectic spring-mesh scanned at audio f0 (touch-pluck!).", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_NEURAL
    /* 67 NEURAL  */ {"RTNEURAL DDSP & HEXAGON RESONATOR", "Compile-time RTNeural DDSP harmonic+noise+shaper + Hexagon NPU latents.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_MOSAIC
    /* 68 MOSAIC  */ {"CORPUS CONCATENATIVE GRAIN SYNTH", "64-atom MFCC/centroid corpus grain matcher w/ k-NN scatter & LIVE AIN.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_ATTRACTOR
    /* 69 ATTRACTOR */ {"CHAOTIC ODE & CELLULAR LATTICE", "Lorenz/Chua/Rossler/Halvorsen RK2 orbits, CA Rule-110 & Gray-Scott.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_SPECTRA
    /* 70 SPECTRA */ {"SINUSOIDAL + NOISE + TRANSIENT SMS", "32-partial harmonic stretch + formant tilt + bark residual + punch.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_TZFM_LPG
    /* 71 TZFM-LPG */ {"WEST COAST TZFM + BUCHLA WAVEFOLDER", "2x HIIR through-zero linear/exp FM, ADAA2 folder & Vactrol LPG.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_WIND_BOW
    /* 72 WIND-BOW */ {"WAVEGUIDE WINDS & HELMHOLTZ BOW", "Air-jet, Reed, Lip Brass & Helmholtz Bow + 3-mode acoustic body.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_TEXTURA
    /* 73 TEXTURA  */ {"PROCEDURAL BIOME & FOLEY ENGINE", "8 biomes (Rain/Storm/Wind/Fire/Stream/Ocean/Forest/Urban) + 6-mode SVF.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_BRASS_LIP
    /* 74 BRASS-LIP */ {"WAVEGUIDE LIP-REED BRASS MODEL", "Elastic sprung-mass lip reed, flaring bell & 8 mutes / world horns.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_SUBHARM
    /* 75 SUBHARM   */ {"TRAUTONIUM SUBHARMONIC MIXTURES", "PolyBLEP osc + 4 integer frequency dividers f/N + 3-band formant filter.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_GENDYN
    /* 76 GENDYN    */ {"XENAKIS STOCHASTIC SYNTHESIS", "Elastic-barrier breakpoint walks (Cauchy/Uniform/Logistic) + ZDF SVF.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_CHEBYSHEV
    /* 77 CHEBYSHEV */ {"CHEBYSHEV POLYNOMIAL MORPH", "T1..T8 harmonic waveshaper banks, odd/even balance & 2x HIIR OS.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_GLISSON
    /* 78 GLISSON   */ {"ROADS GLISSANDO MICROSOUND", "16 overlapping pitched glissando grains with trajectory & freeze.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_LPC_BEND
    /* 79 LPC-BEND  */ {"10-POLE LPC SPEECH & BEND", "All-pole Schur-Cohn vowel/consonant lattice + safe circuit bending.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_BYTEBEAT
    /* 80 BYTEBEAT  */ {"ANTI-ALIASED BITWISE BYTEBEAT", "16 musical algorithmic formulas + 2x HIIR decimation + SVF post-filter.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_PHASE_VOC
    /* 81 PHASE-VOC */ {"1024-PT STFT PHASE VOCODER", "Real-FFT spectral freeze, blur, +-24st formant shift & robotize.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_PLATE_2D
    /* 82 PLATE-2D  */ {"2D KIRCHHOFF PLATE & MEMBRANE", "Coupled 20x20 FDTD plate/gong/tabla physical model with stereo pickups.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_WAVELET
    /* 83 WAVELET   */ {"DYADIC WAVELET PACKET SYNTH", "Haar/Daubechies-4/Symlet/Morlet multi-scale packet synthesis.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_RAVE_AI
    /* 84 RAVE-AI   */ {"8D NEURAL LATENT SYNTHESIZER", "Clean-room float32 latent decoder + live LiteRT TFLite latent hook.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_TAPETRON
    /* 85 TAPE-TRON */ {"CLEAN-ROOM TAPE-REPLAY SYNTH", "10 classic magnetic tape strips, A/B blend, wow/flutter & 8s strip.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_COLLIDE_NL
    /* 86 COLLIDE-NL*/ {"BILBAO NONLINEAR COLLISION PHYS", "IEQ/SAV modal plate/bar collision + Duffing cubic springs + SC excite.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_SWARM_3D
    /* 87 SWARM-3D  */ {"3D BINAURAL SPATIAL PARTICLE SWARM", "24-particle 3D trajectories w/ ITD/ILD head-shadow, Doppler & moving mic.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_MODULARX
    /* 88 MODULAR-X */ {"14-MODULE SEMI-MODULAR PATCHBAY", "3 VCO, noise, wavefolder, ring mod, S&H, ZDF SVF, LPG & 16 z^-1 cords.", "EDIT 1..2, PATCHBAY, VOICE"},
#endif
#ifdef ENGI_PIANO_PM
    /* 89 PIANO-PM  */ {"STIFF-STRING PHYSICAL PIANO", "3-string unison waveguide, dispersion allpass, hammer & NEON soundboard.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_ADDITIVE64
    /* 90 ADDITIVE-64 */ {"64-PARTIAL NEON ADDITIVE SYNTH", "64 SIMD harmonic oscillators w/ tilt, stretch, comb, warp & stereo spread.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_WASSERSTEIN
    /* 91 WASSERSTEIN */ {"64-PARTIAL OPTIMAL TRANSPORT SYNTH", "1D Wasserstein-2 CDF geodesic morphing across 64 NEON partials.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_PHISEM
    /* 92 PHISEM */ {"STOCHASTIC PARTICLE MODELING", "Perry Cook Poisson particle collisions & 4-mode NEON biquad resonators.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_ITER_MOD
    /* 93 ITER-MOD */ {"FIS + MODFM + WPPM (4X OS)", "Di Scipio iterative sine, Lazzarini Bessel ModFM & wavelet-packet PM.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_QUANTUM
    /* 94 QUANTUM */ {"1D SCHRODINGER SSFM SYNTH", "Unitary 64-pt Split-Step FFT wavepackets in 6 potentials w/ J(x) stereo.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_PORT_HAM
    /* 95 PORT-HAM */ {"PORT-HAMILTONIAN MULTIPHYSICS", "Passive energy-conserving coupled nonlinear resonators (2x OS).", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
#ifdef ENGI_MORPHO_RD
    /* 96 MORPHO-RD */ {"REACTION-DIFFUSION + WALSH", "Gray-Scott/FHN Turing PDEs, Wolfram CA & band-limited FWHT synthesis.", "EDIT 1..2, TWIN FLT, VOICE"},
#endif
};
#if defined(ENGI_VAPRO) && defined(ENGI_SEEDS) && defined(ENGI_FRODHES) && defined(ENGI_BSMONO) && defined(ENGI_GRIMM) && defined(ENGI_VITALIS) && defined(ENGI_FAUNA) && defined(ENGI_USERDSP) && defined(ENGI_NOISEPRO) && defined(ENGI_PULSAR) && defined(ENGI_SCANNED) && defined(ENGI_NEURAL) && defined(ENGI_MOSAIC) && defined(ENGI_ATTRACTOR) && defined(ENGI_SPECTRA) && defined(ENGI_TZFM_LPG) && defined(ENGI_WIND_BOW) && defined(ENGI_TEXTURA) && defined(ENGI_RAVE_AI) && defined(ENGI_TAPETRON) && defined(ENGI_COLLIDE_NL) && defined(ENGI_SWARM_3D) && defined(ENGI_MODULARX) && defined(ENGI_PIANO_PM) && defined(ENGI_ADDITIVE64) && FELUCCA_SLICE && FELUCCA_ADPCM
_Static_assert(NELEM(UL_HELP_ENG) == NENGINES, "UL_HELP_ENG matches NENGINES");
#endif

static int ul_help_streq(const char *a, const char *b)
{
    uint32_t i = 0u;
    if (!a || !b)
        return 0;
    while (a[i] && b[i]) {
        if (a[i] != b[i])
            return 0;
        i++;
    }
    return a[i] == b[i];
}

static int ul_help_on(void)
{
    return ul_help_active != 0u;
}

static void ul_help_open(uint32_t tab)
{
    ul_help_active = 1u;
    ul_help_tab = (uint8_t)(tab % UL_HELP_TAB_N);
    ul_help_scroll = 0u;
    ui.force = 1;
}

static void ul_help_close(void)
{
    ul_help_active = 0u;
    ui.head_sig = ~0u;
    ui.foot_sig = ~0u;
    ui.graph_sig = ~0u;
    ui.force = 1;
}

static void ul_help_toggle(void)
{
    if (ul_help_active)
        ul_help_close();
    else
        ul_help_open(UL_HELP_TAB_ENG);
}

static const char *ul_help_page_desc_by_title(const char *title)
{
    if (!title || !title[0])
        return 0;
    if (ul_help_streq(title, "VA PRO+"))
        return "VA PRO+ Deep Design: 7 filters (5 WDF/ZDF + COMB/FORMNT), VCO drift, drive & x-mod.";
    if (ul_help_streq(title, "WAVE+"))
        return "WAVE+ Pro: Surge/PPG+ tables, WaveDraw (32pt) / SpecDraw (16h), phase warp & sub.";
    if (ul_help_streq(title, "WAYPNTS") || ul_help_streq(title, "WAYPOINTS"))
        return "WAYPNTS: 4-corner A/B/C/D morph + Orbit LFO & FAVS 1-8 instant matrix.";
    if (ul_help_streq(title, "TAPE MOT"))
        return "TAPE MOT: 4-track A22 knob motion recorder (FILT/TIMB/MOD/FX, 1/2/4 BAR).";
    if (ul_help_streq(title, "H8 MACRO"))
        return "H8 MACRO: 8-op HYPER8 macro templates, K-FOLD/K-HYPR & BITE/FB cross-feedback.";
    if (ul_help_streq(title, "MOD 40"))
        return "40-Slot Super-Matrix: K1 Slot, K2 Src, K3 Dst, K4 Amt; touch 8x5 grid or OCT+ Active.";
    if (ul_help_streq(title, "KOMPLEX"))
        return "Komplex Morph LFO 3/4 (A<->B + Entropy) & Flavour analog warmth/drift macro.";
    if (ul_help_streq(title, "NOTE LOCK"))
        return "Per-Note Parameter Locks (0..127 MIDI): tap keys to lock filter/env/pan/tune.";
    if (ul_help_streq(title, "DIGI FRM"))
        return "Digital Former: 6 ADAA wavefolder/clipper curves + bitcrush/decimation + Ring Mod.";
    if (ul_help_streq(title, "FFT SPEC"))
        return "Real-time 128-pt FFT spectrum analyzer, peak-hold trace & stereo L/R balance.";
    if (ul_help_streq(title, "PLAITS+"))
        return "PLAITS+ Deep Design: real LPG decay/color, FM amt, env depths, Oct/Trig, Aux width.";
    if (ul_help_streq(title, "BRAIDS+"))
        return "BRAIDS+ Deep Design: VCO drift, sample-rate decimate, Strike/Meta & post-SVF mode.";
    if (ul_help_streq(title, "SLICER"))
        return "16-step Gate/Stutter Slicer. Pattern #17=USER: tap tiles on screen to toggle.";
    return 0;
}

static const char *ul_help_page_desc(uint32_t g, uint32_t fam, const char *title)
{
    const char *by_title;
    if (ui.home)
        return "Live performance hub. K1-4 edit Synth or Track Levels; [ARP]+K1-4 edit companion row.";
    by_title = ul_help_page_desc_by_title(title);
    if (by_title)
        return by_title;
    switch (g) {
    case GR_ROLL:     return "Piano Roll / Drum Grid / Detail. K1 cursor, K2..4 pitch/len/vel or detail lane.";
    case GR_SK_NOTES: return "Polyphonic note spans & per-note ties. K1 voice slot, K2 len, K3 pitch, K4 tie.";
    case GR_SK_FEEL:  return "1/64 micro-timing, velocity, flam & step direction per step.";
    case GR_SK_TAKE:  return "Capture free-time playing (stopped) then commit as quantized steps with OCT+.";
    case GR_EVENTS:   return "Step parameter locks, motion automation, Chance, Ratchet, Nudge & Velocity.";
    case GR_MLANES:   return "4x 512-step continuous modulation lanes with per-lane smoothing.";
    case GR_SPICE:    return "Non-destructive randomizer & variation lock over step & mod patterns.";
    case GR_TS_MIX:   return "Tessera Seq Mix: blend Skiff step sequencer & Tessera generative streams.";
    case GR_TS_GEN:
    case GR_TS_GEN2:  return "Tessera Live Generator: Turing, Euclid, Markov, Bounce, Quad, Atlas & Answer.";
    case GR_TS_SEVO:  return "Tessera Self-Evolve: controlled pattern drift, mutation lock & accent limits.";
    case GR_TS_TWK1:
    case GR_TS_TWK2:  return "Tessera Tweak & Logic: transpose, drop, humanize, follow & boolean gates.";
    case GR_GEN:
    case GR_GEN2:
    case GR_GEN3:
    case GR_GEN4:     return "G3:GEN LAB (18 engines): Classic/CA/Euclid, Tonnetz/L-Sys/Tintin/Sieves/Messiaen/VoiceLdr, Life2D/Pendulum/Boids & Rungler/Genetic.";
    case GR_CAP:      return "Retrospective MIDI/Key looper: captures recent playing without arming REC.";
    case GR_OPQ:      return "Chance + TX: step probability gates & MIDI output channel transposition.";
    case GR_MORPH:    return "Preset Morph A<->B + Section-Wise Mutator (OSC/FLT/ENV/MOD/FX/ALL) + 1-Step Undo.";
    case GR_SMAT:     return "40-Slot Super-Matrix: K1 Slot, K2 Src, K3 Dst, K4 Amt; touch 8x5 grid or OCT+ Active.";
    case GR_SMGRID:   return "Matrix Adv: K1 Ctrl Src, K2 Ctrl Amt, K3 Curve, K4 Polarity / VCA self-mod.";
    case GR_KOMPLEX:  return "Komplex Morph LFO 3/4 (A<->B + Entropy) & Flavour analog warmth/drift macro.";
    case GR_NLOCK:    return "Per-Note Parameter Locks (0..127 MIDI): tap keys to lock filter/env/pan/tune.";
    case GR_DIGI_FRM: return "Digital Former: 6 ADAA wavefolder/clipper curves + bitcrush/decimation + Ring Mod.";
    case GR_FFT_SPEC: return "Real-time 128-pt FFT spectrum analyzer, peak-hold trace & stereo L/R balance.";
    case GR_SLCR:     return "16-step Gate/Stutter Slicer. Pattern #17=USER: tap tiles on screen to toggle.";
    case GR_PLAITS_PRO: return "PLAITS+ Deep Design: real LPG decay/color, FM amt, env depths, Oct/Trig, Aux width.";
    case GR_BRAIDS_PRO: return "BRAIDS+ Deep Design: VCO drift, sample-rate decimate, Strike/Meta & post-SVF mode.";
    case GR_PARTS:
    case GR_PARTS2:   return "4-Track Multi-timbral router: MONO, LAYER, SPLIT, ROUND-ROBIN & RANDOM-ROBIN.";
    case GR_VAPRO_PRO: return "VA PRO+ Deep Design: 7 filters (5 WDF/ZDF + COMB/FORMNT), VCO drift & cross-mod.";
    case GR_WAVE_PRO:  return "WAVE+ Pro: Surge/PPG+ tables, WaveDraw (32pt) / SpecDraw (16h), warp & sub.";
    case GR_WAYPNTS:   return "WAYPNTS: 4-corner A/B/C/D morph + Orbit LFO & FAVS 1-8 instant bank (tap pads).";
    case GR_TAPE_MOT:  return "TAPE MOT: 4-track A22 knob motion recorder (FILT/TIMB/MOD/FX, 32 steps, 1/2/4 BAR).";
    case GR_H8_TMPL:   return "H8 MACRO: 8-op HYPER8 macro templates, K-FOLD/K-HYPR & BITE/FB kernel feedback.";
    case GR_VITALIS:   return "VITALIS: Live 32-bin harmonic spectrum & 64-pt warped waveform canvas.";
    case GR_ARP:      return "Arp Core: 26 modes (incl. STRUM via MW CC1/AT), Rate, Oct tiers & Gate % fill.";
    case GR_ARP2:     return "Arp Groove: Swing timing, Probability survival, Hold latch, Order & ROAM/SNAP.";
    case GR_ARP_PRO:  return "Arp Pro: Euclid ring, Ratchet, Oct+, Mutate, ROAM & 8 Snapshots (CC89/90, LK4).";
    case GR_ARP_SEQ:  return "Seq Arp: Polyphonic pattern transpose, Root Anchor, Scale/Cont & Entropy %.";
    case GR_ARP_TAP:  return "Arp Tap: Live Tap BPM pendulum, beat ledger, Division & timing Drift envelope.";
    case GR_BROWSE:
    case GR_BFIND:    return "Preset browser (13 rows on 480x360) & 4-char search. K1-4 pick; OCT+ A-Z sort.";
    default:
        if (fam == FAM_EDIT) return "Synthesis path: Osc -> Filter -> Sub/Dual -> Twin -> DIGI FRM -> Audio FM -> Voice.";
        if (fam == FAM_ENV)  return "Envelopes: Amp ADSR -> Env Dest -> Env 2 -> Cycle -> 8-Pt MSEG -> Tides 2.";
        if (fam == FAM_LFO)  return "Modulation: LFO1-4 (KOMPLEX) -> Shaper -> MOD 40 -> NOTE LOCK -> Step LFO.";
        if (fam == FAM_FX)   return "FX Chain: Sends -> Ins 1..3 (ORB360 #46) -> Vocoder/Slicer(#17) -> Chorus -> Dly/Rev -> FFT SPEC.";
        if (fam == FAM_SCL)  return "Pitch & Harmony: Scale, Chord, Chord Ext, Tuning, Microtonal, Strum & Follow.";
        if (fam == FAM_ARP)  return "Arp: 26 modes incl. STRUM + ROAM + 8 SNAP (CC89/90) + FuMi/PRO/SEQ/TAP.";
        if (fam == FAM_SAVE) return "Library, Projects, Files, Morph, WAYPNTS (FAVS 1-8), TAPE MOT, H8 MACRO & XYZ.";
        return "Global Track Mixer, Master Clock & Multitimbral Parts configuration.";
    }
}

static void ul_help_draw_content(uint32_t sw, uint32_t sh)
{
    static const char *const TABS[UL_HELP_TAB_N] = {"1:ENGINE", "2:FX CHAIN", "3:PAGE & KEYS"};
    uint32_t ti = song.sel % NTRK;
    const track_t *t = &trk[ti];
    uint32_t eng = t->eng_req % NENGINES;
    const engine_t *e = ENGINES[eng];
    const ul_help_eng_t *eh = (eng < NELEM(UL_HELP_ENG)) ? &UL_HELP_ENG[eng] : &UL_HELP_ENG[0];
    uint32_t i;
    int32_t w = (int32_t)sw, h = (int32_t)sh;
    char buf[96];

    /* Top Header Bar (y=0..28) */
    cv_rect(0, 0, w, 28, T_SURF);
    cv_rect(0, 28, w, 1, T_LINE);
    str_cpy(buf, "HELP  T", sizeof buf);
    buf[7] = (char)('1' + ti);
    buf[8] = ' ';
    str_cpy(buf + 9, e->name, sizeof buf - 9);
    cv_text_on(10, 7, &AF_M, buf, T_THEME, T_SURF);

    /* Tab Pills on top right */
    for (i = 0; i < UL_HELP_TAB_N; i++) {
        int32_t tx = w - 266 + (int32_t)i * 86;
        int act = (i == (ul_help_tab % UL_HELP_TAB_N));
        cv_rrect(tx, 4, 82, 20, 4, act ? T_ACCENT : T_RAISE, T_SURF);
        cv_text_in(tx, 8, 82, &AF_S, TABS[i], act ? T_INK : T_TEXT, act ? T_ACCENT : T_RAISE);
    }

    if (ul_help_tab == UL_HELP_TAB_ENG) {
        char pn[20];
        sound_name(t, pn);
        /* Engine Summary Card */
        cv_rrect(8, 34, w - 16, 58, 5, T_SURF, T_BG);
        str_cpy(buf, e->name, sizeof buf);
        str_cpy(buf + str_len(buf), "  [", sizeof buf - str_len(buf));
        str_cpy(buf + str_len(buf), pn[0] ? pn : "INIT", sizeof buf - str_len(buf));
        str_cpy(buf + str_len(buf), "]", sizeof buf - str_len(buf));
        cv_text_on(16, 39, &AF_M, buf, T_ACCENT, T_SURF);
        cv_free_text(16, 56, &AF_S, eh->method, T_THEME, T_SURF, w - 32);
        cv_free_text(16, 72, &AF_S, eh->character, T_TEXT, T_SURF, w - 32);

        /* KNOB 1..4 Live Parameter Cards */
        cv_text(12, 97, &AF_S, "KNOB 1..4 LIVE CONTROLS (EDIT 1):", T_MID);
        for (i = 0; i < 4u; i++) {
            uint32_t pid = e->knob[i];
            const param_desc_t *d = track_desc(t, pid);
            char val[12];
            const char *u = "";
            int32_t kx = 8 + (int32_t)i * ((w - 16) / 4);
            int32_t kw = (w - 16) / 4 - 4;
            param_format(d, t->p[pid], val, &u);
            cv_rrect(kx, 112, kw, 44, 4, T_SURF, T_BG);
            str_cpy(buf, "K", sizeof buf);
            buf[1] = (char)('1' + i);
            buf[2] = ' ';
            str_cpy(buf + 3, d && d->label ? d->label : "--", sizeof buf - 3);
            cv_free_text(kx + 6, 117, &AF_S, buf, T_THEME, T_SURF, kw - 12);
            str_cpy(buf, val, sizeof buf);
            if (u && u[0]) str_cpy(buf + str_len(buf), u, sizeof buf - str_len(buf));
            cv_free_text(kx + 6, 134, &AF_M, buf, T_TEXT, T_SURF, kw - 12);
        }

        /* Edit 2 & Deep Pages */
        cv_rrect(8, 162, w - 16, 58, 5, T_SURF, T_BG);
        cv_text_on(16, 168, &AF_S, "EDIT 2 PARAMETERS:", T_MID, T_SURF);
        buf[0] = 0;
        for (i = 0; i < 4u; i++) {
            const param_desc_t *d = track_desc(t, P_E4 + i);
            if (i) str_cpy(buf + str_len(buf), "   |   ", sizeof buf - str_len(buf));
            str_cpy(buf + str_len(buf), "K", sizeof buf - str_len(buf));
            buf[str_len(buf) + 1u] = 0;
            buf[str_len(buf)] = (char)('1' + i);
            str_cpy(buf + str_len(buf), ": ", sizeof buf - str_len(buf));
            str_cpy(buf + str_len(buf), d && d->label ? d->label : "--", sizeof buf - str_len(buf));
        }
        cv_free_text(16, 184, &AF_S, buf, T_TEXT, T_SURF, w - 32);
        str_cpy(buf, "DEEP PAGES: ", sizeof buf);
        str_cpy(buf + 12, eh->pages, sizeof buf - 12);
        cv_free_text(16, 201, &AF_S, buf, T_THEME, T_SURF, w - 32);

        /* Engine Signal Path & HOLD+EDIT 6 Families Cheat-Sheet */
        if (h >= 300) {
            cv_rrect(8, 226, w - 16, 92, 5, T_SURF, T_BG);
            cv_text_on(16, 232, &AF_S, "PER-VOICE FLOW & HOLD [EDIT] 7 ENGINE FAMILIES:", T_MID, T_SURF);
            cv_free_text(16, 248, &AF_S, "OSC->SUB->DUAL->VCF->TWIN ZDF->DIGI FRM->AUDIO FM->VCA", T_TEXT, T_SURF, w - 32);
            cv_free_text(16, 266, &AF_S, "FAM: 1:HYB 2:VA 3:FM 4:PHYS 5:SMP 6:BIO 7:MOD", T_ACCENT, T_SURF, w - 32);
            cv_free_text(16, 284, &AF_S, "MOD: LFO1-4(KOMPLEX)/SHAPER/MOD 40/NOTE LOCK  ENV: MSEG/TIDES2", T_DIM, T_SURF, w - 32);
            cv_free_text(16, 301, &AF_S, "#0 ANALOG(48) #52 VOX PRO #55 HYPER8(K-FOLD/HYPR) #56 VA PRO(7)", T_THEME, T_SURF, w - 32);
        }
    } else if (ul_help_tab == UL_HELP_TAB_FX) {
        const ul_ins2_cfg_t *c2 = &ul_ext.ins2[ti];
        const ul_ins2_cfg_t *c3 = &ul_ins3[ti];
        const char *in1 = N_ITYPE[(uint32_t)clamp(t->p[P_ITYPE], 0, (int32_t)NELEM(N_ITYPE) - 1)];
        const char *in2 = N_ITYPE[(uint32_t)clamp(c2->type, 0, (int32_t)NELEM(N_ITYPE) - 1)];
        const char *in3 = N_ITYPE[(uint32_t)clamp(c3->type, 0, (int32_t)NELEM(N_ITYPE) - 1)];
        const char *rvn = N_RTYPE[(uint32_t)clamp(song.g[G_RTYPE], 0, (int32_t)NELEM(N_RTYPE) - 1)];

        cv_rrect(8, 34, w - 16, 78, 5, T_SURF, T_BG);
        cv_text_on(16, 39, &AF_S, "TRACK SERIAL INSERTS & SENDS:", T_THEME, T_SURF);
        str_cpy(buf, "INS 1: ", sizeof buf); str_cpy(buf + str_len(buf), in1, sizeof buf - str_len(buf));
        str_cpy(buf + str_len(buf), "  |  INS 2: ", sizeof buf - str_len(buf)); str_cpy(buf + str_len(buf), in2, sizeof buf - str_len(buf));
        str_cpy(buf + str_len(buf), "  |  INS 3: ", sizeof buf - str_len(buf)); str_cpy(buf + str_len(buf), in3, sizeof buf - str_len(buf));
        cv_free_text(16, 56, &AF_M, buf, T_TEXT, T_SURF, w - 32);

        str_cpy(buf, "DIST:", sizeof buf); fmt_int(buf + str_len(buf), t->p[P_DIST]);
        str_cpy(buf + str_len(buf), "  CHOR:", sizeof buf - str_len(buf)); fmt_int(buf + str_len(buf), t->p[P_CHOR]);
        str_cpy(buf + str_len(buf), "  DLY:", sizeof buf - str_len(buf)); fmt_int(buf + str_len(buf), t->p[P_DLY]);
        str_cpy(buf + str_len(buf), "  REV:", sizeof buf - str_len(buf)); fmt_int(buf + str_len(buf), t->p[P_REV]);
        cv_free_text(16, 77, &AF_S, buf, T_MID, T_SURF, w - 32);
        cv_free_text(16, 94, &AF_S, "INS #46 ORB360: 360 Orbit | SLICER PAT #17 USER: 16-tile gate", T_ACCENT, T_SURF, w - 32);

        cv_rrect(8, 118, w - 16, 98, 5, T_SURF, T_BG);
        cv_text_on(16, 124, &AF_S, "GLOBAL MASTER FX & BUS CHAIN:", T_THEME, T_SURF);
        cv_free_text(16, 142, &AF_S, "TRK -> INS1..3(ORB360) -> VOCOD/SLCR#17 -> CHOR -> MIFX -> REV", T_TEXT, T_SURF, w - 32);
        str_cpy(buf, "REVERB: ", sizeof buf); str_cpy(buf + str_len(buf), rvn, sizeof buf - str_len(buf));
        str_cpy(buf + str_len(buf), "  |  DLY MIX: ", sizeof buf - str_len(buf)); fmt_int(buf + str_len(buf), song.g[G_DMIX]);
        str_cpy(buf + str_len(buf), "  |  AFTER: ", sizeof buf - str_len(buf)); str_cpy(buf + str_len(buf), afb_cfg.on ? "ON" : "OFF", sizeof buf - str_len(buf));
        cv_free_text(16, 160, &AF_S, buf, T_ACCENT, T_SURF, w - 32);
        cv_free_text(16, 178, &AF_S, "TOOLS: FX > FFT SPEC (128pt L/R) | EDIT > DIGI FRM (ADAA)", T_TEXT, T_SURF, w - 32);
        cv_free_text(16, 196, &AF_S, "MASTER: COMP/LIMITER + SIDECHAIN DUCK + BBD WARMTH + BASS MONO", T_DIM, T_SURF, w - 32);

        if (h >= 300) {
            cv_rrect(8, 222, w - 16, 96, 5, T_SURF, T_BG);
            cv_text_on(16, 229, &AF_S, "FX PERFORMANCE LAYER (HOLD [FX] + KEYS):", T_MID, T_SURF);
            cv_free_text(16, 247, &AF_S, "WHITE KEYS: Latch/Momentary FX | BLACK 1-4: Mute T1..T4", T_TEXT, T_SURF, w - 32);
            cv_free_text(16, 265, &AF_S, "PLAY x2 (DOUBLE TAP): STOP ALL + Smooth 25ms FX Flush", T_ACCENT, T_SURF, w - 32);
            cv_free_text(16, 283, &AF_S, "SAVE > MORPH / WAYPNTS(FAVS 1-8) / TAPE MOT / H8 MACRO", T_DIM, T_SURF, w - 32);
            cv_free_text(16, 300, &AF_S, "SLICER: PAT #1..16 Factory | PAT #17 USER (touch tile editor)", T_THEME, T_SURF, w - 32);
        }
    } else {
        const page_t *pg = cur_page();
        const char *sec = (!ui.home && pg->fam == FAM_SEQ)
                          ? ul_seq_group_tag(pg->graph)
                          : "PAGE GUIDE";
        cv_rrect(8, 34, w - 16, 76, 5, T_SURF, T_BG);
        str_cpy(buf, ui.home ? "HOME" : pg->title, sizeof buf);
        str_cpy(buf + str_len(buf), "   [", sizeof buf - str_len(buf));
        str_cpy(buf + str_len(buf), sec, sizeof buf - str_len(buf));
        str_cpy(buf + str_len(buf), "]", sizeof buf - str_len(buf));
        cv_text_on(16, 39, &AF_M, buf, T_ACCENT, T_SURF);
        cv_free_text(16, 58, &AF_S, ul_help_page_desc(pg->graph, pg->fam, ui.home ? "HOME" : pg->title), T_TEXT, T_SURF, w - 32);

        cv_rrect(8, 116, w - 16, (h >= 300) ? 202 : (h - 150), 5, T_SURF, T_BG);
        cv_text_on(16, 122, &AF_S, "HARDWARE SHORTCUTS & WAVE 1-4 GUIDE:", T_THEME, T_SURF);
        cv_free_text(16, 140, &AF_S, "[GLO]+[EDIT]   Toggle Contextual Help (this overlay)", T_ACCENT, T_SURF, w - 32);
        cv_free_text(16, 158, &AF_S, "[EDIT] HOLD    1:HYB 2:VA 3:FM 4:PHYS 5:SMP 6:BIO 7:MOD", T_THEME, T_SURF, w - 32);
        cv_free_text(16, 176, &AF_S, "[GLO]+[HOME]   480x360 Dual View | [GLO]+[SEL] Tempo BPM", T_TEXT, T_SURF, w - 32);
        cv_free_text(16, 194, &AF_S, "[ARP]+K1-4     Companion Row 2 | [PLAY] HOLD: Src / x2: STOP", T_TEXT, T_SURF, w - 32);
        cv_free_text(16, 212, &AF_S, "[SAVE] HOLD    Undo Load/Clear | [HOME] HOLD: Settings/About", T_TEXT, T_SURF, w - 32);
        if (h >= 300) {
            cv_free_text(16, 234, &AF_S, "WAVE 1-2: MOD 40, DIGI FRM, PLAITS+(#35), BRAIDS+(#38)", T_MID, T_SURF, w - 32);
            cv_free_text(16, 252, &AF_S, "WAVE 3:   KOMPLEX, NOTE LOCK, FFT SPEC, ORB360, SLICER #17", T_MID, T_SURF, w - 32);
            cv_free_text(16, 270, &AF_S, "WAVE+/v0.50: WaveDraw/SpecDraw, VA PRO COMB/FORMNT, 13-row BROWSE", T_ACCENT, T_SURF, w - 32);
            cv_free_text(16, 288, &AF_S, "ARP: STRUM/ROAM/8 SNAP | TAPE MOT | FAVS 1-8 | K-FOLD/K-HYPR", T_DIM, T_SURF, w - 32);
        }
    }

    /* Bottom Footer Hint Bar */
    cv_rect(0, h - 36, w, 1, T_LINE);
    cv_rect(0, h - 35, w, 35, T_SURF);
    cv_text_on(10, h - 24, &AF_S, "K1 / SEL / OCT+: TAB    K2 / ALGO: TRACK    EDIT / GLO / HOME / OCT-: CLOSE", T_MID, T_SURF);
}

static void ul_help_draw(void)
{
    uint32_t sw = UI_W, sh = UI_H;
    uint32_t band_h = 120u, y0;
    for (y0 = 0u; y0 < sh; y0 += band_h) {
        uint32_t bh = (y0 + band_h <= sh) ? band_h : (sh - y0);
        cv_begin(sw, bh, T_BG);
        cv_oy = -(int32_t)y0;
        ul_help_draw_content(sw, sh);
        cv_oy = 0;
        cv_blit(0u, y0);
    }
}

#endif /* UL_HELP_C */
