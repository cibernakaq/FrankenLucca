/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance bioacoustic synthesis kernel: #62 FAUNA
 *   - 47 species specs (Mindlin & Laje Hopf/Bogdanov-Takens avian syrinx ODEs,
 *     asymmetric 2-mass mammalian vocal-fold ODE, Helmholtz vocal sac,
 *     multi-rib cicada tymbal, cetacean IPI coda & terminal buzz, bi-phasic
 *     wing-clap impulse trains, 3-formant ZDF vocal tract & 192-sample waveguide)
 *   - Zero dependency on core.h, dsp_float.h, or any GPL shell; zero mutable globals. */
#ifndef FL_ORIG_FAUNA_KERNEL_H
#define FL_ORIG_FAUNA_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_FAUNA_POLY        16u
#define FL_FAUNA_TRACHEA_MAX 192u

enum {
    FL_FNA_SP_SONGBIRD = 0,
    FL_FNA_SP_CICADA,
    FL_FNA_SP_CRICKET,
    FL_FNA_SP_TREEFROG,
    FL_FNA_SP_BULLFROG,
    FL_FNA_SP_WOLF,
    FL_FNA_SP_GROWL,
    FL_FNA_SP_CETACEAN,
    FL_FNA_SP_AYAYMAMA,
    FL_FNA_SP_OWL_HOOT,
    FL_FNA_SP_BARN_OWL,
    FL_FNA_SP_LION_ROAR,
    FL_FNA_SP_BELLOW,
    FL_FNA_SP_BOVINE_MOO,
    FL_FNA_SP_CANID_BARK,
    FL_FNA_SP_BEE_BUZZ,
    /* FAUNA Pro + MYTHOS expansion (16..27) */
    FL_FNA_SP_MACAW,
    FL_FNA_SP_HOWLER,
    FL_FNA_SP_SIREN,
    FL_FNA_SP_DOLPHIN,
    FL_FNA_SP_WHALE,
    FL_FNA_SP_PRIMATE,
    FL_FNA_SP_WATERFOWL,
    FL_FNA_SP_DRAGON,
    FL_FNA_SP_KRAKEN,
    FL_FNA_SP_PHOENIX,
    FL_FNA_SP_BANSHEE,
    FL_FNA_SP_QUETZAL,
    /* FAUNA v2 Bio-Lab Species Expansion (28..36) */
    FL_FNA_SP_ROOSTER,
    FL_FNA_SP_DUCK,
    FL_FNA_SP_GOOSE,
    FL_FNA_SP_HEN,
    FL_FNA_SP_CHIMP,
    FL_FNA_SP_GIBBON,
    FL_FNA_SP_TITI,
    FL_FNA_SP_GRIFFIN,
    FL_FNA_SP_AMARU,
    /* FAUNA v2 Bioacoustic Overhaul + Cosmic Horror Expansion (37..46) */
    FL_FNA_SP_TOUCAN,
    FL_FNA_SP_DOG_SMALL,
    FL_FNA_SP_COYOTE,
    FL_FNA_SP_SIREN_VOX,
    FL_FNA_SP_LEVIATHAN,
    FL_FNA_SP_EAGLE,
    FL_FNA_SP_ELEPHANT,
    FL_FNA_SP_SERPENT,
    FL_FNA_SP_ELDRITCH,
    FL_FNA_SP_WASP,
    FL_FNA_SP_N
};

enum {
    FL_FNA_PLAY_TUNED = 0,
    FL_FNA_PLAY_BIOCALL,
    FL_FNA_PLAY_N
};

typedef struct {
    float base_hz;          /* Natural fundamental / carrier register in BIO-CALL (Hz) */
    float f1_hz;            /* Primary vocal-tract formant F1 (Hz) */
    float f2_hz;            /* Secondary vocal-tract formant F2 (Hz) */
    float f3_hz;            /* Tertiary vocal-tract formant F3 (Hz) */
    float k_f1, k_f2, k_f3; /* Formant SVF damping */
    float trachea_len;      /* Base tracheal waveguide delay (samples at 44.1 kHz) */
    float trachea_refl;     /* Waveguide reflection feedback */
    float breath_amt;       /* Aspiration turbulence weight */
    float click_rate;       /* Base biological click-train rate (Hz, 0 = phrase-only) */
    float chaos_amt;        /* Subglottal chaos / growl modulation depth (0..1) */
    float out_gain;         /* Output calibration gain */
} fl_fauna_sp_spec_t;

static const fl_fauna_sp_spec_t FL_FAUNA_SPEC[FL_FNA_SP_N] = {
    /* 0: SONGBIRD — Mindlin/Laje avian syrinx + bright trachea & OEC horn */
    { 2150.0f, 2400.0f, 4300.0f, 6400.0f, 0.34f, 0.42f, 0.46f,   7.5f, 0.24f, 0.14f,   0.0f, 0.04f, 1.08f },
    /* 1: CICADA   — High-Q thoracic tympanum stridulation + swarm */
    { 3850.0f, 3400.0f, 6200.0f, 8200.0f, 0.22f, 0.30f, 0.38f,   5.0f, 0.30f, 0.10f, 110.0f, 0.10f, 2.45f },
    /* 2: CRICKET  — Wing-file tooth-scrape resonant syllable bursts */
    { 4200.0f, 3900.0f, 5400.0f, 7600.0f, 0.18f, 0.26f, 0.34f,   4.2f, 0.26f, 0.06f,  68.0f, 0.06f, 1.28f },
    /* 3: TREEFROG — Resonant nasal vocal-sac peep/croak */
    { 1320.0f, 1450.0f, 2850.0f, 4400.0f, 0.24f, 0.32f, 0.40f,  11.0f, 0.32f, 0.08f,   0.0f, 0.08f, 1.06f },
    /* 4: BULLFROG — Deep gular Helmholtz vocal sac + subharmonic glottal pulse */
    {   96.0f,  260.0f,  780.0f, 2100.0f, 0.28f, 0.36f, 0.42f,  28.0f, 0.36f, 0.12f,   0.0f, 0.22f, 1.10f },
    /* 5: WOLF HWL — High-HNR resonant LF-glottal howl + active F1 tracking & rounded oo->aw->oo F2 */
    {  240.0f,  420.0f,  900.0f, 2650.0f, 0.24f, 0.32f, 0.44f,  24.0f, 0.28f, 0.08f,   0.0f, 0.05f, 1.12f },
    /* 6: GROWL    — Chaotic diplophonic fold pair + guttural throat cavity */
    {   86.0f,  340.0f,  980.0f, 2450.0f, 0.32f, 0.40f, 0.44f,  32.0f, 0.34f, 0.24f,   0.0f, 0.68f, 1.10f },
    /* 7: CETACEAN — Whale/dolphin harmonic whistle + echolocation clicks */
    {  460.0f,  720.0f, 2100.0f, 3800.0f, 0.32f, 0.40f, 0.44f,  48.0f, 0.34f, 0.10f,  32.0f, 0.08f, 1.08f },
    /* 8: AYAYMAMA — Nyctibius griseus pure Hopf whistle descending phrase */
    { 1180.0f, 1450.0f, 2900.0f, 4600.0f, 0.38f, 0.48f, 0.50f,  11.5f, 0.22f, 0.07f,   0.0f, 0.03f, 1.12f },
    /* 9: OWL HOOT — Paired breathy low syrinx resonators ("HOO -- hoo-hoo-HOOOO") */
    {  410.0f,  430.0f,  920.0f, 2250.0f, 0.24f, 0.42f, 0.48f,  20.0f, 0.34f, 0.24f,   0.0f, 0.08f, 1.16f },
    /* 10: BARN OWL — Lechuza / Tyto alba broadband turbulent shriek + metallic fold */
    { 1950.0f, 1750.0f, 3450.0f, 5400.0f, 0.24f, 0.26f, 0.34f,   8.5f, 0.38f, 0.62f,  42.0f, 0.42f, 1.04f },
    /* 11: LION ROAR — Subharmonic fold bifurcation + open-to-closed tract + chest waveguide */
    {  105.0f,  560.0f, 1050.0f, 2550.0f, 0.26f, 0.34f, 0.42f,  44.0f, 0.42f, 0.48f,   0.0f, 0.72f, 1.12f },
    /* 12: BELLOW — Stag / Moose / Alligator thoracic-horn bellow + breathing swell */
    {   96.0f,  390.0f, 1180.0f, 2400.0f, 0.20f, 0.26f, 0.36f,  36.0f, 0.40f, 0.22f,   0.0f, 0.34f, 1.12f },
    /* 13: BOVINE MOO — Bilabial nasal murmur (250 Hz) -> sustained oral tract (500/950 Hz) */
    {  138.0f,  500.0f,  950.0f, 2350.0f, 0.24f, 0.32f, 0.42f,  26.0f, 0.32f, 0.14f,   0.0f, 0.14f, 1.14f },
    /* 14: CANID BARK — Explosive plosive onset + jaw-opening W-AU-F! + chaotic f/2 roughness */
    {  175.0f,  520.0f,  980.0f, 2550.0f, 0.24f, 0.30f, 0.40f,  22.0f, 0.30f, 0.32f,   0.0f, 0.46f, 1.18f },
    /* 15: BEE BUZZ — 232 Hz bi-phasic wing-clap impulse + warm thoracic formants + 3D fly-by */
    {  232.0f,  540.0f, 1380.0f, 2950.0f, 0.28f, 0.34f, 0.40f,  12.0f, 0.28f, 0.16f,   0.0f, 0.14f, 1.48f },
    /* 16: MACAW — Harsh Psittaciformes broadband squawk + 55-85 Hz AM/FM roughness */
    { 1350.0f, 1300.0f, 2900.0f, 4800.0f, 0.22f, 0.26f, 0.30f,  13.0f, 0.36f, 0.42f,  24.0f, 0.56f, 1.06f },
    /* 17: HOWLER — Alouatta / Gorilla giant hyoid bone resonating cavern */
    {  118.0f,  340.0f,  860.0f, 2200.0f, 0.24f, 0.30f, 0.38f,  68.0f, 0.44f, 0.32f,   0.0f, 0.64f, 1.08f },
    /* 18: SIREN — Canto de Sirena: hypnotic aquatic-vocal 3-formant vowel morph */
    {  380.0f,  620.0f, 1650.0f, 3050.0f, 0.24f, 0.30f, 0.34f,  26.0f, 0.38f, 0.16f,   0.0f, 0.05f, 1.08f },
    /* 19: DOLPHIN — High-rate echolocation click-train + agile underwater whistles */
    { 1480.0f, 1620.0f, 3300.0f, 5200.0f, 0.26f, 0.32f, 0.38f,  24.0f, 0.34f, 0.10f,  64.0f, 0.10f, 1.06f },
    /* 20: WHALE — Giant Mysticete (Humpback / Blue Whale) 102-sample abyssal tract */
    {  125.0f,  290.0f,  740.0f, 1850.0f, 0.26f, 0.34f, 0.40f, 102.0f, 0.44f, 0.14f,   8.0f, 0.14f, 2.25f },
    /* 21: PRIMATE — Chimp pant-hoot / Gibbon whoop / Titi register break */
    {  520.0f,  680.0f, 1780.0f, 3250.0f, 0.24f, 0.30f, 0.36f,  20.0f, 0.34f, 0.20f,   0.0f, 0.30f, 1.06f },
    /* 22: WATERFOWL — Duck quack / Goose honk / Rooster crow nasal F1-F2-F3 */
    {  340.0f,  860.0f, 1680.0f, 3150.0f, 0.20f, 0.26f, 0.32f,  17.0f, 0.36f, 0.16f,  18.0f, 0.26f, 1.06f },
    /* 23: MYTH:DRGN — Colossal winged wyrm: subharmonic fire roar + 108-sample cavern */
    {   82.0f,  420.0f, 1120.0f, 2650.0f, 0.24f, 0.30f, 0.38f, 108.0f, 0.46f, 0.44f,  14.0f, 0.78f, 0.94f },
    /* 24: MYTH:KRKN — Abyssal Kraken / Leviathan: sub-bass horn + cavitation clicks */
    {   68.0f,  240.0f,  660.0f, 1780.0f, 0.24f, 0.32f, 0.40f, 112.0f, 0.48f, 0.30f,  22.0f, 0.62f, 1.10f },
    /* 25: MYTH:PHNX — Mindlin/Laje Hopf avian syrinx raptor/swan cry + fiery wing crackle */
    { 1750.0f, 1850.0f, 3400.0f, 5400.0f, 0.22f, 0.28f, 0.34f,  10.5f, 0.34f, 0.36f,  34.0f, 0.22f, 1.10f },
    /* 26: MYTH:BNSH — Spectral Banshee wail: gliding vocal shriek + wind chaos */
    {  720.0f,  820.0f, 2150.0f, 3750.0f, 0.22f, 0.28f, 0.34f,  28.0f, 0.40f, 0.46f,   0.0f, 0.48f, 1.04f },
    /* 27: MYTH:QZT — Quetzalcoatl / Amaru: feathered-serpent wind syrinx + scale clicks */
    {  540.0f,  680.0f, 1920.0f, 3600.0f, 0.24f, 0.30f, 0.34f,  46.0f, 0.42f, 0.24f,  36.0f, 0.28f, 1.06f },
    /* 28: ROOSTER — 4-syllable Ki-ki-ri-KIII syrinx crow + high-Q nasal F1/F2/F3 */
    {  450.0f,  920.0f, 2080.0f, 3320.0f, 0.15f, 0.19f, 0.24f,  14.0f, 0.34f, 0.34f,   0.0f, 0.22f, 1.16f },
    /* 29: DUCK    — Nasal descending quack bursts */
    {  310.0f,  920.0f, 1740.0f, 3100.0f, 0.16f, 0.22f, 0.30f,  18.0f, 0.36f, 0.14f,  16.0f, 0.28f, 1.10f },
    /* 30: GOOSE   — Brassy two-formant honking call */
    {  245.0f,  640.0f, 1480.0f, 2850.0f, 0.20f, 0.26f, 0.34f,  24.0f, 0.38f, 0.18f,  12.0f, 0.32f, 1.10f },
    /* 31: HEN     — Dry staccato cluck-cluck-bawk with 8 ms plosive burst & f/2 roughness */
    {  410.0f,  820.0f, 1820.0f, 3400.0f, 0.20f, 0.26f, 0.34f,  12.0f, 0.30f, 0.16f,   0.0f, 0.22f, 1.18f },
    /* 32: CHIMP   — Pant-hoot escalating cadence into high scream */
    {  480.0f,  740.0f, 1850.0f, 3300.0f, 0.22f, 0.28f, 0.36f,  22.0f, 0.36f, 0.24f,  14.0f, 0.48f, 1.08f },
    /* 33: GIBBON  — Pure soaring sinusoidal whoop great-call */
    {  620.0f,  720.0f, 1680.0f, 3050.0f, 0.16f, 0.24f, 0.34f,  18.0f, 0.32f, 0.12f,   0.0f, 0.06f, 1.14f },
    /* 34: TITI    — Bright territorial chirping duet */
    { 1450.0f, 1580.0f, 3150.0f, 4900.0f, 0.20f, 0.28f, 0.34f,   9.0f, 0.28f, 0.12f,  34.0f, 0.14f, 1.08f },
    /* 35: MYTH:GRIF — Griffin: raptor screech morphing into feline subharmonic chest roar */
    {  280.0f,  680.0f, 1620.0f, 3250.0f, 0.22f, 0.28f, 0.34f,  48.0f, 0.42f, 0.36f,  22.0f, 0.56f, 1.06f },
    /* 36: MYTH:AMRU — Amaru: Andean condor glide + serpentine scale rattle + earth subharm */
    {  160.0f,  440.0f, 1280.0f, 2950.0f, 0.22f, 0.28f, 0.34f,  76.0f, 0.44f, 0.42f,  38.0f, 0.62f, 1.08f },
    /* 37: TOUCAN — Ramphastos low dry pulsed croak/rattle + hollow keratin bill <= 3.8 kHz */
    {  290.0f,  480.0f, 1150.0f, 2300.0f, 0.24f, 0.30f, 0.42f,  24.0f, 0.42f, 0.16f,  22.0f, 0.28f, 1.18f },
    /* 38: SM DOG — Crisp terrier YIP-YAP-YAP + nasal snout formants */
    {  410.0f,  780.0f, 1850.0f, 3400.0f, 0.24f, 0.28f, 0.36f,  11.5f, 0.26f, 0.28f,   0.0f, 0.24f, 1.16f },
    /* 39: COYOTE — Staccato high yip-yip-yeee-ooow! */
    {  480.0f,  640.0f, 1650.0f, 3100.0f, 0.26f, 0.32f, 0.40f,  16.0f, 0.30f, 0.24f,   0.0f, 0.22f, 1.14f },
    /* 40: SIREN2 — Human soprano singing voice: clean Rosenberg/LF + Singer's Formant 2950 Hz */
    {  440.0f,  520.0f, 1350.0f, 2950.0f, 0.20f, 0.24f, 0.22f,  19.0f, 0.24f, 0.12f,   0.0f, 0.01f, 1.24f },
    /* 41: LEVIAT — Colossal abyssal giant roar: 46->28-32 Hz, 122-smp cavern, ZERO clicks */
    {   46.0f,  165.0f,  420.0f,  920.0f, 0.28f, 0.34f, 0.42f, 122.0f, 0.48f, 0.38f,   0.0f, 0.65f, 1.28f },
    /* 42: EAGLE — Piercing Aquila raptor cry: soaring 2.0-3.8 kHz + 32 Hz syrinx scream */
    { 2250.0f, 2150.0f, 3600.0f, 5600.0f, 0.20f, 0.26f, 0.34f,   8.0f, 0.32f, 0.20f,   0.0f, 0.18f, 1.08f },
    /* 43: ELEPH — Brassy lip-reed trunk trumpet 310->580 Hz + 26 Hz chest rumble */
    {  310.0f,  420.0f, 1120.0f, 2450.0f, 0.22f, 0.28f, 0.36f,  58.0f, 0.46f, 0.28f,   0.0f, 0.38f, 1.16f },
    /* 44: SERPNT — Broadband sibilant 4-7 kHz hiss + 68 Hz keratin tail-rattle bursts */
    {  280.0f, 1200.0f, 4600.0f, 6400.0f, 0.34f, 0.26f, 0.22f,  15.0f, 0.32f, 0.78f,  68.0f, 0.28f, 1.18f },
    /* 45: ELDRCH — Cosmic Horror entity: 28-55 Hz geological sub-bass, irrational FM/RM, hydro-chitin */
    {   38.0f,  140.0f,  380.0f,  960.0f, 0.26f, 0.32f, 0.38f, 138.0f, 0.50f, 0.42f,  11.0f, 0.72f, 1.25f },
    /* 46: WASP   — Narrow chitin wing-clap (duty=0.16), darting bursts, metallic thorax formants */
    {  158.0f,  480.0f, 1650.0f, 3450.0f, 0.24f, 0.16f, 0.20f,  10.0f, 0.30f, 0.18f,   0.0f, 0.22f, 1.85f },
};

typedef struct {
    float    x, y;          /* Primary Mindlin/Laje syrinx ODE state */
    float    x2, y2;        /* Secondary bronchus / swarm oscillator state */
    float    ph, ph2, ph3;  /* Carrier / subharmonic / swarm phase accumulators */
    float    mod_ph;        /* Rib / flutter / modulator phase */
    float    trill_ph;      /* Rapid vibrato / trill phase */
    float    dop_ph;        /* Spatial Doppler AM / wingbeat micro-LFO phase */
    float    dop_ph2;       /* Secondary irrational fly-by trajectory oscillator phase */
    float    prox_lp;       /* Smoothed 3D fly-by proximity in [0.22, 1.0] */
    float    prox_prev;     /* Previous proximity sample for d(prox)/dt Doppler */
    float    traj_drift;    /* Smoothed chaos trajectory drift */
    float    click_ph;      /* Dedicated biological click-train phase accumulator */
    float    rattle_ph;     /* Dedicated rattle / micro-trill / slow swell phase accumulator */
    float    lpf_st;        /* Auxiliary 1-pole cascade LP state for steep rolloff */
    float    chaos_z;       /* Bounded subglottal logistic chaos oscillator (-1..1) */
    float    call_t;        /* Elapsed BIO-CALL phrase clock (seconds) */
    float    note_t;        /* Elapsed note-on clock (seconds) for TUNED articulation */
    float    env_g;         /* Smoothed bio-call excitation envelope */
    float    env_p;         /* Smoothed bio-call pitch offset (semitones) */
    float    tract_open;    /* Smoothed pharyngeal / oral openness (0..1) */
    float    click_env;     /* Transient click / tooth-impact / plosive burst state */
    float    f1_s1, f1_s2;  /* Vocal-tract Formant 1 ZDF SVF */
    float    f2_s1, f2_s2;  /* Vocal-tract Formant 2 ZDF SVF */
    float    f3_s1, f3_s2;  /* Vocal-tract Formant 3 ZDF SVF */
    float    bp_s1, bp_s2;  /* Broadband turbulence bandpass ZDF SVF */
    float    lp_s1, lp_s2;  /* Output damping ZDF SVF */
    float    tr_dl[FL_FAUNA_TRACHEA_MAX];
    uint32_t tr_wp;
    float    tr_lp;
    float    dc_x, dc_y;
    float    adaa_src_x1, adaa_src_F1;
    float    adaa_out_x1, adaa_out_F1;
    float    nz_lp;
    float    m1_x, m1_v, m2_x, m2_v; /* Asymmetric 2-mass mammalian vocal-fold ODE */
    float    sac_y, sac_v;           /* Elastic Helmholtz vocal-sac resonator */
    float    ipi_ph;                 /* Cetacean IPI coda / terminal buzz clock */
    uint8_t  rib_idx;                /* Cicada multi-rib buckling counter */
    uint32_t rng;
    uint16_t fade_pos;
    uint16_t fade_len;
    uint8_t  species;
    uint8_t  inited;
} fl_fauna_vst_t;

typedef struct {
    float    fs;
    int16_t  p[8];
    int16_t  ftype;
    uint32_t base_inc;
    int32_t  fine;
    int32_t  shape_mod;
    int32_t  cutoff_mod;
    int32_t  env_q15;
    int32_t  pitch16;
    /* Bio-Lab v2 extended parameters (f2_active == 0 -> classic v1 defaults) */
    uint8_t  f2_active;
    uint8_t  f2_species_b;
    uint8_t  f2_hybrid_morph;
    uint8_t  f2_subharm;
    uint8_t  f2_chaos;
    uint8_t  f2_breath_fire;
    uint8_t  f2_click_rattle;
    uint8_t  f2_phrase_shape;
    uint8_t  f2_tract_size;
    uint8_t  f2_formant_q;
    uint8_t  f2_stereo_w;
} fl_fauna_params_t;

static inline float fl_fauna_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float fl_fauna_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return flm_flush(x);
}

static inline float fl_fauna_wrap01(float p)
{
    return p - flm_floorf(p);
}

static inline float fl_fauna_tanhf(float x)
{
    if (x >= 3.0f) return 1.0f;
    if (x <= -3.0f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

static inline uint32_t fl_fauna_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0xFA0A6201u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float fl_fauna_rand_bi(uint32_t *s)
{
    return ((int32_t)(fl_fauna_rng(s) >> 16) - 32768) * (1.0f / 32768.0f);
}

/* Bi-phasic asymmetric wing-clap impulse train: sharp downstroke + smaller upstroke rebound */
static inline float fl_fauna_wing_clap(float p, float duty)
{
    if (p < duty) {
        float q = p / duty;
        return flm_sin_turns(0.5f * q) + 0.42f * flm_sin_turns(q);
    }
    if (p > 0.48f && p < 0.64f) {
        float q = (p - 0.48f) * (1.0f / 0.16f);
        return -0.44f * flm_sin_turns(0.5f * q);
    }
    return 0.0f;
}

/* Smooth syllable window inside [t0, t1) with raised-cosine edges */
static inline float fl_fauna_syll(float u, float t0, float t1, float edge)
{
    if (u < t0 || u >= t1)
        return 0.0f;
    float d0 = u - t0;
    float d1 = t1 - u;
    float w = 1.0f;
    if (d0 < edge)
        w = 0.5f - 0.5f * flm_cosf(FLM_PI * (d0 / edge));
    else if (d1 < edge)
        w = 0.5f - 0.5f * flm_cosf(FLM_PI * (d1 / edge));
    return w;
}

/* Per-block bio-call phrase generator for BIO-CALL play mode */
static inline void fl_fauna_biocall_eval(uint32_t sp, float call_t, float rate01, float tens01,
                                         float *amp_out, float *semi_out, float *trill_amt,
                                         float *click_prob, float *tract_out)
{
    float rate_mul = 0.55f + 1.45f * rate01;
    float amp = 1.0f, semi = 0.0f, trill = 0.0f, clk = 0.0f, tract = 1.0f;
    float tc = tens01 - 0.5f;

    switch (sp) {
    case FL_FNA_SP_SONGBIRD: {
        float u = fl_fauna_wrap01(call_t * 0.62f * rate_mul);
        float s1 = fl_fauna_syll(u, 0.00f, 0.21f, 0.03f);
        float s2 = fl_fauna_syll(u, 0.26f, 0.47f, 0.03f);
        float s3 = fl_fauna_syll(u, 0.52f, 0.88f, 0.04f);
        amp = s1 + s2 + s3;
        if (s1 > 0.0f) {
            float p = u / 0.21f;
            semi = (-2.0f + 9.5f * p) * (0.6f + 0.8f * tens01);
        } else if (s2 > 0.0f) {
            float p = (u - 0.26f) / 0.21f;
            semi = (7.5f - 6.5f * p) * (0.6f + 0.8f * tens01);
        } else if (s3 > 0.0f) {
            float p = (u - 0.52f) / 0.36f;
            semi = (2.0f + 3.5f * flm_sin_turns(p * 1.5f)) + tc * 4.0f;
            trill = 0.65f + 0.35f * tens01;
        }
        break;
    }
    case FL_FNA_SP_CICADA: {
        float u = fl_fauna_wrap01(call_t * 0.42f * rate_mul);
        float swell = fl_fauna_syll(u, 0.00f, 0.88f, 0.06f);
        amp = 0.25f + 0.75f * swell;
        semi = (u > 0.55f ? -2.8f * ((u - 0.55f) / 0.35f) : 1.2f * flm_sin_turns(u)) + tc * 5.0f;
        trill = 0.45f;
        break;
    }
    case FL_FNA_SP_CRICKET: {
        float u = fl_fauna_wrap01(call_t * 1.05f * rate_mul);
        float c0 = fl_fauna_syll(u, 0.00f, 0.11f, 0.015f);
        float c1 = fl_fauna_syll(u, 0.15f, 0.26f, 0.015f);
        float c2 = fl_fauna_syll(u, 0.30f, 0.41f, 0.015f);
        float c3 = fl_fauna_syll(u, 0.45f, 0.56f, 0.015f);
        amp = c0 + c1 + c2 + c3;
        float sub = fl_fauna_wrap01(u / 0.15f);
        semi = 1.8f * sub + tc * 4.0f;
        clk = (amp > 0.2f) ? 0.30f : 0.0f;
        break;
    }
    case FL_FNA_SP_TREEFROG: {
        float u = fl_fauna_wrap01(call_t * 1.15f * rate_mul);
        float q0 = fl_fauna_syll(u, 0.00f, 0.18f, 0.025f);
        float q1 = fl_fauna_syll(u, 0.24f, 0.42f, 0.025f);
        float q2 = fl_fauna_syll(u, 0.48f, 0.68f, 0.025f);
        amp = q0 + q1 + q2;
        float sub = fl_fauna_wrap01(u / 0.24f);
        semi = (-2.0f + (6.5f + 5.0f * tens01) * flm_sqrtf(fl_fauna_clampf(sub, 0.0f, 1.0f)));
        break;
    }
    case FL_FNA_SP_BULLFROG: {
        float u = fl_fauna_wrap01(call_t * 0.65f * rate_mul);
        float b0 = fl_fauna_syll(u, 0.00f, 0.22f, 0.04f);
        float b1 = fl_fauna_syll(u, 0.28f, 0.48f, 0.04f);
        float b2 = fl_fauna_syll(u, 0.54f, 0.88f, 0.05f);
        amp = b0 + 0.90f * b1 + 1.00f * b2;
        if (b2 > 0.0f) {
            float p = (u - 0.54f) / 0.34f;
            semi = 1.5f - (4.5f + 3.0f * tens01) * p;
        } else {
            semi = 1.0f * flm_sin_turns(u * 2.0f) + tc * 3.0f;
        }
        break;
    }
    case FL_FNA_SP_WOLF: {
        /* Slow organic 4.8 s howl contour: chesty scoop (-5 -> +4.5 st), slow 0.5-1.1 Hz wander plateau, soft descent */
        float u = fl_fauna_wrap01(call_t * 0.2083f * rate_mul);
        amp = 0.08f + 0.92f * fl_fauna_syll(u, 0.00f, 0.92f, 0.11f);
        if (u < 0.24f) {
            float p = u / 0.24f;
            semi = -5.0f + (9.5f + 2.5f * tens01) * (p * p * (3.0f - 2.0f * p));
        } else if (u < 0.70f) {
            float q = u - 0.24f;
            semi = (4.5f + 2.5f * tens01) + 0.55f * flm_sin_turns(q * 2.6f) + 0.28f * flm_sin_turns(q * 4.3f);
        } else {
            float p = (u - 0.70f) / 0.30f;
            semi = (4.5f + 2.5f * tens01) - 10.5f * p;
        }
        trill = 0.0f; /* No robotic 6 Hz vibrato */
        tract = 0.15f + 0.85f * flm_sin_turns(fl_fauna_clampf(u / 0.92f, 0.0f, 1.0f) * 0.5f);
        break;
    }
    case FL_FNA_SP_GROWL: {
        float u = fl_fauna_wrap01(call_t * 0.72f * rate_mul);
        amp = 0.22f + 0.78f * fl_fauna_syll(u, 0.00f, 0.88f, 0.08f);
        semi = 2.5f * flm_sin_turns(u * 1.25f) - 2.0f * u + tc * 5.0f;
        trill = 0.60f;
        break;
    }
    case FL_FNA_SP_CETACEAN: {
        float u = fl_fauna_wrap01(call_t * 0.40f * rate_mul);
        float song_w = fl_fauna_syll(u, 0.00f, 0.64f, 0.08f);
        float click_w = fl_fauna_syll(u, 0.68f, 0.96f, 0.03f);
        amp = song_w + 0.85f * click_w;
        if (song_w > 0.0f) {
            float p = u / 0.64f;
            semi = -3.0f + (10.0f + 5.0f * tens01) * flm_sin_turns(p * 0.65f);
            trill = 0.18f;
        } else {
            semi = 4.0f + tc * 4.0f;
            clk = click_w * (0.35f + 0.55f * rate01);
        }
        break;
    }
    case FL_FNA_SP_AYAYMAMA: {
        /* Nyctibius griseus: 6-note descending step/slide whistle (~2.2 kHz -> 700 Hz)
         * with progressive exponential syllable amplitude decay fading to a ghostly whisper */
        static const float ay_t0[6]   = { 0.00f, 0.21f, 0.34f, 0.46f, 0.58f, 0.69f };
        static const float ay_t1[6]   = { 0.19f, 0.32f, 0.44f, 0.56f, 0.67f, 0.79f };
        static const float ay_amp[6]  = { 1.00f, 0.72f, 0.50f, 0.34f, 0.21f, 0.12f };
        static const float ay_semi[6] = { 10.5f,  6.5f,  3.0f, -1.0f, -5.0f, -8.8f };
        float u = fl_fauna_wrap01(call_t * 0.24f * rate_mul);
        float span = 0.75f + 0.50f * tens01;
        uint32_t k;
        amp = 0.0f;
        semi = ay_semi[5] * span;
        for (k = 0u; k < 6u; k++) {
            float w = fl_fauna_syll(u, ay_t0[k], ay_t1[k], 0.022f);
            if (w > 0.0f) {
                float p = (u - ay_t0[k]) / (ay_t1[k] - ay_t0[k]);
                amp = w * ay_amp[k];
                semi = (ay_semi[k] - 0.65f * p) * span;
                trill = (k == 0u || k == 5u) ? 0.14f : 0.06f;
                break;
            }
            if (u < ay_t0[k]) {
                semi = ay_semi[k] * span;
                break;
            }
        }
        break;
    }
    case FL_FNA_SP_OWL_HOOT: {
        /* Authentic "HOO -- hoo-hoo-HOOOO" phrasing (~340-520 Hz) */
        float u = fl_fauna_wrap01(call_t * 0.30f * rate_mul);
        float s0 = fl_fauna_syll(u, 0.00f, 0.18f, 0.045f);
        float s1 = fl_fauna_syll(u, 0.30f, 0.40f, 0.030f);
        float s2 = fl_fauna_syll(u, 0.42f, 0.52f, 0.030f);
        float s3 = fl_fauna_syll(u, 0.55f, 0.88f, 0.055f);
        amp = 0.94f * s0 + 0.72f * s1 + 0.78f * s2 + 1.00f * s3;
        if (s0 > 0.0f) {
            float p = u / 0.18f;
            semi = (0.8f + 1.4f * p - 0.7f * p * p) + tc * 3.0f;
        } else if (s1 > 0.0f) {
            semi = 0.5f + tc * 3.0f;
        } else if (s2 > 0.0f) {
            semi = 1.0f + tc * 3.0f;
        } else if (s3 > 0.0f) {
            float p = (u - 0.55f) / 0.33f;
            semi = (2.0f - 2.4f * p * p) + tc * 3.0f;
            trill = 0.14f;
        } else {
            semi = 1.0f + tc * 3.0f;
        }
        break;
    }
    case FL_FNA_SP_BARN_OWL: {
        /* Lechuza / Tyto alba eerie nocturnal broadband shriek */
        float u = fl_fauna_wrap01(call_t * 0.42f * rate_mul);
        float s0 = fl_fauna_syll(u, 0.00f, 0.56f, 0.030f);
        float s1 = fl_fauna_syll(u, 0.65f, 0.86f, 0.030f);
        amp = s0 + 0.78f * s1;
        if (s0 > 0.0f) {
            float p = u / 0.56f;
            semi = (-1.5f + 5.5f * flm_sin_turns(p * 0.60f) - 2.5f * p) + tc * 5.0f;
        } else if (s1 > 0.0f) {
            float p = (u - 0.65f) / 0.21f;
            semi = (1.5f - 4.0f * p) + tc * 5.0f;
        } else {
            semi = tc * 5.0f;
        }
        trill = 0.65f;
        clk = (amp > 0.15f) ? 0.35f : 0.0f;
        break;
    }
    case FL_FNA_SP_LION_ROAR: {
        /* Predator roar: F0 sweep 115 -> 48 Hz + open-to-closed pharyngeal sweep */
        float u = fl_fauna_wrap01(call_t * 0.28f * rate_mul);
        float r0 = fl_fauna_syll(u, 0.00f, 0.64f, 0.035f);
        float r1 = fl_fauna_syll(u, 0.69f, 0.89f, 0.040f);
        amp = r0 + 0.58f * r1;
        if (r0 > 0.0f) {
            float p = u / 0.64f;
            semi = (p < 0.18f)
                 ? (-1.0f + 2.6f * (p / 0.18f))
                 : (1.6f - 15.1f * ((p - 0.18f) / 0.82f));
            semi += tc * 3.0f;
            tract = 1.0f - fl_fauna_clampf((p - 0.08f) / 0.85f, 0.0f, 1.0f);
        } else if (r1 > 0.0f) {
            float p = (u - 0.69f) / 0.20f;
            semi = (-10.5f - 3.0f * p) + tc * 3.0f;
            tract = 0.22f * (1.0f - 0.5f * p);
        } else {
            semi = -11.0f + tc * 3.0f;
            tract = 0.15f;
        }
        trill = 0.55f;
        break;
    }
    case FL_FNA_SP_BELLOW: {
        /* Sustained thoracic-horn bellow (70-130 Hz) + slow breathing swell */
        float u = fl_fauna_wrap01(call_t * 0.32f * rate_mul);
        float b0 = fl_fauna_syll(u, 0.00f, 0.88f, 0.055f);
        float p = fl_fauna_clampf(u / 0.88f, 0.0f, 1.0f);
        float swell = 0.62f + 0.38f * flm_sin_turns(p * 1.5f);
        amp = b0 * swell;
        semi = (p < 0.35f)
             ? (-3.5f + 8.0f * (p / 0.35f))
             : (4.5f - 6.5f * ((p - 0.35f) / 0.65f));
        semi += tc * 4.0f;
        trill = 0.24f;
        tract = 0.45f + 0.55f * swell;
        break;
    }
    case FL_FNA_SP_BOVINE_MOO: {
        /* Bilabial nasal murmur MM (~250 Hz) opening into sustained vocal tract (500/950 Hz) */
        float u = fl_fauna_wrap01(call_t * 0.34f * rate_mul);
        float m0 = fl_fauna_syll(u, 0.00f, 0.86f, 0.045f);
        float p = fl_fauna_clampf(u / 0.86f, 0.0f, 1.0f);
        amp = m0;
        tract = fl_fauna_clampf((p - 0.08f) / 0.16f, 0.0f, 1.0f);
        semi = (-1.2f + 3.2f * flm_sin_turns(p * 0.55f) - 1.5f * p) + tc * 4.0f;
        trill = 0.14f;
        break;
    }
    case FL_FNA_SP_CANID_BARK: {
        /* Explosive plosive onset + rapid "W-AU-F!" jaw sweep (-2 -> +4 -> -5 st) + organic uneven cadence */
        float u = fl_fauna_wrap01(call_t * 0.55f * rate_mul);
        float k0 = fl_fauna_syll(u, 0.00f, 0.13f, 0.011f);
        float k1 = fl_fauna_syll(u, 0.22f, 0.33f, 0.010f);
        float k2 = fl_fauna_syll(u, 0.52f, 0.66f, 0.012f);
        amp = k0 + 0.86f * k1 + 0.94f * k2;
        if (k0 > 0.0f || k1 > 0.0f || k2 > 0.0f) {
            float p = (k0 > 0.0f) ? (u / 0.13f)
                    : ((k1 > 0.0f) ? ((u - 0.22f) / 0.11f) : ((u - 0.52f) / 0.14f));
            semi = (p < 0.28f) ? (-2.0f + 6.0f * (p / 0.28f)) : (4.0f - 9.0f * ((p - 0.28f) / 0.72f));
            semi += tc * 4.0f;
            tract = (p < 0.35f) ? (p / 0.35f) : (1.0f - (p - 0.35f) / 0.65f);
            clk = (p < 0.20f) ? 0.95f : 0.0f;
        } else {
            semi = -4.0f + tc * 4.0f;
            tract = 0.10f;
        }
        break;
    }
    case FL_FNA_SP_BEE_BUZZ: {
        /* Smooth continuous flight trajectory (~232 Hz); 3D fly-by handles proximity & Doppler */
        float u = fl_fauna_wrap01(call_t * 0.38f * rate_mul);
        amp = 0.86f + 0.14f * flm_sin_turns(u);
        semi = 0.55f * flm_sin_turns(u * 2.0f) + tc * 5.0f;
        trill = 0.14f;
        break;
    }
    case FL_FNA_SP_MACAW: {
        /* Harsh Psittaciformes broadband squawk ("KRAAAAWK - KRAAK!") */
        float u = fl_fauna_wrap01(call_t * 0.54f * rate_mul);
        float s0 = fl_fauna_syll(u, 0.00f, 0.34f, 0.022f);
        float s1 = fl_fauna_syll(u, 0.44f, 0.78f, 0.025f);
        amp = s0 + 0.92f * s1;
        if (s0 > 0.0f) {
            float p = u / 0.34f;
            semi = (2.0f + 5.5f * flm_sin_turns(p * 0.5f) - 4.5f * p) + tc * 5.0f;
            tract = (p < 0.30f) ? (p / 0.30f) : (1.0f - 0.55f * ((p - 0.30f) / 0.70f));
        } else if (s1 > 0.0f) {
            float p = (u - 0.44f) / 0.34f;
            semi = (1.5f + 6.5f * flm_sin_turns(p * 0.5f) - 6.0f * p) + tc * 5.0f;
            tract = (p < 0.28f) ? (p / 0.28f) : (1.0f - 0.60f * ((p - 0.28f) / 0.72f));
        } else {
            semi = tc * 5.0f;
            tract = 0.20f;
        }
        trill = 0.45f;
        clk = (amp > 0.22f) ? 0.40f : 0.0f;
        break;
    }
    case FL_FNA_SP_HOWLER: {
        /* Alouatta / Gorilla: booming hyoid-cavern roar swell */
        float u = fl_fauna_wrap01(call_t * 0.30f * rate_mul);
        float h0 = fl_fauna_syll(u, 0.00f, 0.86f, 0.06f);
        float p = fl_fauna_clampf(u / 0.86f, 0.0f, 1.0f);
        amp = 0.20f + 0.80f * h0 * (0.65f + 0.35f * flm_sin_turns(p * 2.0f));
        semi = (2.0f + 4.5f * flm_sin_turns(p * 0.8f) - 6.0f * p * p) + tc * 4.0f;
        trill = 0.48f;
        tract = 0.35f + 0.65f * flm_sin_turns(p * 0.5f);
        break;
    }
    case FL_FNA_SP_SIREN: {
        /* Canto de Sirena: hypnotic legato vocal contour + sweeping vowel formants */
        float u = fl_fauna_wrap01(call_t * 0.22f * rate_mul);
        amp = 0.35f + 0.65f * fl_fauna_syll(u, 0.00f, 0.94f, 0.10f);
        if (u < 0.35f) {
            float p = u / 0.35f;
            semi = 7.0f * (p * p * (3.0f - 2.0f * p));
        } else if (u < 0.70f) {
            float p = (u - 0.35f) / 0.35f;
            semi = 7.0f - 2.0f * flm_sin_turns(p * 0.5f);
        } else {
            float p = (u - 0.70f) / 0.30f;
            semi = 5.0f - 5.0f * (p * p * (3.0f - 2.0f * p));
        }
        semi += tc * 4.0f;
        trill = 0.30f;
        tract = 0.5f + 0.5f * flm_sin_turns(u * 1.5f);
        break;
    }
    case FL_FNA_SP_DOLPHIN: {
        /* Echolocation click-trains + agile rising whistles */
        float u = fl_fauna_wrap01(call_t * 0.46f * rate_mul);
        float w0 = fl_fauna_syll(u, 0.00f, 0.42f, 0.04f);
        float c0 = fl_fauna_syll(u, 0.46f, 0.92f, 0.03f);
        amp = 0.95f * w0 + 0.80f * c0;
        if (w0 > 0.0f) {
            float p = u / 0.42f;
            semi = (-4.0f + 13.0f * p + 2.5f * flm_sin_turns(p * 2.0f)) + tc * 5.0f;
            trill = 0.22f;
            clk = 0.25f;
        } else {
            semi = 2.0f + tc * 4.0f;
            clk = (c0 > 0.1f) ? 0.95f : 0.0f;
        }
        break;
    }
    case FL_FNA_SP_WHALE: {
        /* Giant Mysticete: slow haunting glissando + abyssal formant drift */
        float u = fl_fauna_wrap01(call_t * 0.18f * rate_mul);
        amp = 0.28f + 0.72f * fl_fauna_syll(u, 0.00f, 0.92f, 0.12f);
        semi = (4.5f * flm_sin_turns(u * 0.75f) - 5.5f * u) + tc * 4.0f;
        trill = 0.16f;
        tract = 0.40f + 0.60f * (0.5f + 0.5f * flm_cosf(FLM_TAU * u));
        clk = (u > 0.72f) ? 0.35f : 0.0f;
        break;
    }
    case FL_FNA_SP_PRIMATE: {
        /* Chimp pant-hoot / Gibbon whoop: rhythmic breathy build -> high register break */
        float u = fl_fauna_wrap01(call_t * 0.52f * rate_mul);
        float p0 = fl_fauna_syll(u, 0.00f, 0.18f, 0.025f);
        float p1 = fl_fauna_syll(u, 0.22f, 0.40f, 0.025f);
        float p2 = fl_fauna_syll(u, 0.45f, 0.88f, 0.045f);
        amp = 0.72f * p0 + 0.84f * p1 + 1.00f * p2;
        if (p2 > 0.0f) {
            float q = (u - 0.45f) / 0.43f;
            semi = (2.0f + 10.5f * flm_sin_turns(q * 0.55f)) + tc * 4.0f;
            trill = 0.28f;
        } else {
            semi = (1.5f + 3.0f * fl_fauna_wrap01(u * 4.0f)) + tc * 4.0f;
        }
        break;
    }
    case FL_FNA_SP_WATERFOWL: {
        /* Duck quack / Goose honk / Rooster crow nasal cadence */
        float u = fl_fauna_wrap01(call_t * 0.64f * rate_mul);
        float q0 = fl_fauna_syll(u, 0.00f, 0.16f, 0.02f);
        float q1 = fl_fauna_syll(u, 0.20f, 0.36f, 0.02f);
        float q2 = fl_fauna_syll(u, 0.42f, 0.82f, 0.03f);
        amp = 0.85f * q0 + 0.90f * q1 + 1.00f * q2;
        if (q2 > 0.0f) {
            float p = (u - 0.42f) / 0.40f;
            semi = (3.0f + 4.5f * tens01 * flm_sin_turns(p * 0.5f) - 4.0f * p) + tc * 4.0f;
        } else {
            semi = (2.0f - 3.5f * fl_fauna_wrap01(u * 5.0f)) + tc * 4.0f;
        }
        trill = 0.24f;
        clk = (amp > 0.25f) ? 0.30f : 0.0f;
        break;
    }
    case FL_FNA_SP_DRAGON: {
        /* MYTHOS Dragon: colossal fire-cavern roar */
        float u = fl_fauna_wrap01(call_t * 0.26f * rate_mul);
        float d0 = fl_fauna_syll(u, 0.00f, 0.72f, 0.04f);
        float d1 = fl_fauna_syll(u, 0.76f, 0.94f, 0.03f);
        amp = 0.18f + 0.82f * (d0 + 0.65f * d1);
        if (d0 > 0.0f) {
            float p = u / 0.72f;
            semi = (2.5f - 14.0f * p) + tc * 3.0f;
            tract = 1.0f - 0.75f * p;
        } else {
            semi = -9.0f + tc * 3.0f;
            tract = 0.30f;
        }
        trill = 0.62f;
        clk = (d0 > 0.3f) ? 0.35f : 0.0f;
        break;
    }
    case FL_FNA_SP_KRAKEN: {
        /* MYTHOS Kraken / Leviathan: abyssal sub-bass surge + cavitation clicks */
        float u = fl_fauna_wrap01(call_t * 0.22f * rate_mul);
        amp = 0.22f + 0.78f * fl_fauna_syll(u, 0.00f, 0.90f, 0.08f);
        semi = (3.0f * flm_sin_turns(u) - 8.0f * u) + tc * 4.0f;
        trill = 0.36f;
        tract = 0.25f + 0.75f * flm_sin_turns(u * 0.5f);
        clk = 0.55f;
        break;
    }
    case FL_FNA_SP_PHOENIX: {
        /* MYTHOS Phoenix: soaring melodic arched avian syrinx bird cry + wing-fire crackle */
        float u = fl_fauna_wrap01(call_t * 0.36f * rate_mul);
        float p0 = fl_fauna_syll(u, 0.00f, 0.50f, 0.045f);
        float p1 = fl_fauna_syll(u, 0.56f, 0.92f, 0.045f);
        amp = 0.14f + 0.86f * (p0 + 0.94f * p1);
        if (p0 > 0.0f) {
            float q = u / 0.50f;
            semi = (-1.5f + 10.5f * flm_sin_turns(q * 0.55f)) + tc * 4.0f;
            tract = 0.35f + 0.65f * flm_sin_turns(q * 0.5f);
        } else if (p1 > 0.0f) {
            float q = (u - 0.56f) / 0.36f;
            semi = (3.5f + 8.5f * flm_sin_turns(q * 0.55f) - 4.5f * q) + tc * 4.0f;
            tract = 0.50f + 0.50f * flm_sin_turns(q * 0.5f);
        } else {
            semi = tc * 4.0f;
            tract = 0.35f;
        }
        trill = 0.42f;
        clk = (amp > 0.25f) ? 0.52f : 0.0f;
        break;
    }
    case FL_FNA_SP_BANSHEE: {
        /* MYTHOS Banshee: spectral rising-then-falling wail */
        float u = fl_fauna_wrap01(call_t * 0.32f * rate_mul);
        amp = 0.25f + 0.75f * fl_fauna_syll(u, 0.00f, 0.92f, 0.08f);
        semi = (9.5f * flm_sin_turns(u * 0.70f) - 4.0f * u) + tc * 5.0f;
        trill = 0.52f;
        tract = 0.35f + 0.65f * (1.0f - u);
        break;
    }
    case FL_FNA_SP_ROOSTER: {
        /* Authentic 4-syllable Ki-ki-ri-KIII crow (0.00-0.08, 0.11-0.19, 0.23-0.32, 0.35-0.88)
         * with true near-zero glottal silences between syllables & +9 st -> -10 st 4th syllable */
        float u = fl_fauna_wrap01(call_t * 0.36f * rate_mul);
        float k1 = fl_fauna_syll(u, 0.00f, 0.08f, 0.010f);
        float k2 = fl_fauna_syll(u, 0.11f, 0.19f, 0.010f);
        float ri = fl_fauna_syll(u, 0.23f, 0.32f, 0.012f);
        float ki = fl_fauna_syll(u, 0.35f, 0.88f, 0.022f);
        amp = 0.78f * k1 + 0.84f * k2 + 0.90f * ri + 1.00f * ki;
        if (k1 > 0.0f) {
            semi = 0.5f + 2.5f * (u / 0.08f) + tc * 3.0f;
        } else if (k2 > 0.0f) {
            semi = 2.0f + 2.5f * ((u - 0.11f) / 0.08f) + tc * 3.0f;
        } else if (ri > 0.0f) {
            semi = 4.0f + 4.0f * ((u - 0.23f) / 0.09f) + tc * 3.0f;
        } else if (ki > 0.0f) {
            float p = (u - 0.35f) / 0.53f;
            if (p < 0.70f) {
                semi = 6.5f + 2.5f * (p / 0.70f) + tc * 3.0f;
            } else {
                semi = 9.0f - 10.0f * ((p - 0.70f) / 0.30f) + tc * 3.0f;
            }
            trill = (p > 0.08f && p < 0.86f) ? (0.85f + 0.15f * tens01) : 0.25f;
        }
        clk = (k1 + k2 + ri > 0.25f) ? 0.38f : 0.0f;
        tract = 0.45f + 0.55f * ki;
        break;
    }
    case FL_FNA_SP_DUCK: {
        /* 4 crisp nasal descending quacks */
        float u = fl_fauna_wrap01(call_t * 0.78f * rate_mul);
        float q0 = fl_fauna_syll(u, 0.00f, 0.13f, 0.015f);
        float q1 = fl_fauna_syll(u, 0.17f, 0.30f, 0.015f);
        float q2 = fl_fauna_syll(u, 0.34f, 0.47f, 0.015f);
        float q3 = fl_fauna_syll(u, 0.52f, 0.74f, 0.020f);
        amp = 0.88f * q0 + 0.92f * q1 + 0.96f * q2 + 1.00f * q3;
        float sub = fl_fauna_wrap01(u * 5.8f);
        semi = (1.5f - 5.5f * sub) + tc * 3.0f;
        trill = 0.18f;
        clk = (amp > 0.25f) ? 0.36f : 0.0f;
        break;
    }
    case FL_FNA_SP_GOOSE: {
        /* Heavy brassy double-honk call */
        float u = fl_fauna_wrap01(call_t * 0.52f * rate_mul);
        float h0 = fl_fauna_syll(u, 0.00f, 0.24f, 0.025f);
        float h1 = fl_fauna_syll(u, 0.30f, 0.68f, 0.030f);
        amp = 0.92f * h0 + 1.00f * h1;
        semi = (h1 > 0.0f ? (4.5f - 3.0f * ((u - 0.30f) / 0.38f)) : 3.0f) + tc * 4.0f;
        trill = 0.22f;
        tract = 0.65f + 0.35f * h1;
        break;
    }
    case FL_FNA_SP_HEN: {
        /* Dry staccato "bok-bok-bok-bo-KAWK!" (45-60 ms syllables + silent gaps, +2.5 st flick, +6.5 st open /a/ peak) */
        float u = fl_fauna_wrap01(call_t * 0.70f * rate_mul);
        float c0  = fl_fauna_syll(u, 0.000f, 0.055f, 0.007f);
        float c1  = fl_fauna_syll(u, 0.110f, 0.165f, 0.007f);
        float c2  = fl_fauna_syll(u, 0.220f, 0.280f, 0.007f);
        float bo  = fl_fauna_syll(u, 0.340f, 0.395f, 0.007f);
        float kwk = fl_fauna_syll(u, 0.420f, 0.560f, 0.008f);
        amp = 0.78f * c0 + 0.82f * c1 + 0.85f * c2 + 0.80f * bo + 1.00f * kwk;
        if (c0 > 0.0f || c1 > 0.0f || c2 > 0.0f || bo > 0.0f) {
            float p = (c0 > 0.0f) ? (u / 0.055f)
                    : ((c1 > 0.0f) ? ((u - 0.110f) / 0.055f)
                    : ((c2 > 0.0f) ? ((u - 0.220f) / 0.060f) : ((u - 0.340f) / 0.055f)));
            semi = 2.5f * p + tc * 3.0f;
            tract = 0.25f + 0.35f * p;
            clk = (p < 0.18f) ? 1.0f : 0.0f;
        } else if (kwk > 0.0f) {
            float p = (u - 0.420f) / 0.140f;
            semi = (1.5f + 5.0f * (p < 0.62f ? (p / 0.62f) : (1.0f - 0.35f * ((p - 0.62f) / 0.38f)))) + tc * 3.0f;
            tract = 0.72f + 0.28f * p;
            clk = (p < 0.12f) ? 1.0f : 0.0f;
        } else {
            semi = tc * 3.0f;
            tract = 0.20f;
        }
        break;
    }
    case FL_FNA_SP_CHIMP: {
        /* Escalating pant-hoot rhythm peaking in climactic shriek */
        float u = fl_fauna_wrap01(call_t * 0.56f * rate_mul);
        float p0 = fl_fauna_syll(u, 0.00f, 0.12f, 0.020f);
        float p1 = fl_fauna_syll(u, 0.15f, 0.27f, 0.020f);
        float p2 = fl_fauna_syll(u, 0.30f, 0.42f, 0.020f);
        float sc = fl_fauna_syll(u, 0.46f, 0.88f, 0.040f);
        amp = 0.66f * p0 + 0.76f * p1 + 0.86f * p2 + 1.00f * sc;
        if (sc > 0.0f) {
            float p = (u - 0.46f) / 0.42f;
            semi = 3.0f + (10.5f + 3.0f * tens01) * flm_sin_turns(p * 0.55f);
            trill = 0.42f;
        } else {
            semi = -1.5f + 5.0f * (u / 0.44f) + tc * 3.0f;
        }
        clk = (p0 + p1 + p2 > 0.2f) ? 0.25f : 0.0f;
        break;
    }
    case FL_FNA_SP_GIBBON: {
        /* Pure soaring sinusoidal whoop great-call */
        float u = fl_fauna_wrap01(call_t * 0.32f * rate_mul);
        amp = 0.12f + 0.88f * fl_fauna_syll(u, 0.00f, 0.90f, 0.08f);
        semi = (-3.0f + (14.5f + 4.0f * tens01) * flm_sin_turns(u * 0.58f)) + tc * 3.0f;
        trill = 0.18f;
        tract = 0.35f + 0.65f * flm_sin_turns(u * 0.5f);
        break;
    }
    case FL_FNA_SP_TITI: {
        /* Crisp paired twitter-chirp territorial duet */
        float u = fl_fauna_wrap01(call_t * 1.12f * rate_mul);
        float t0 = fl_fauna_syll(u, 0.00f, 0.17f, 0.02f);
        float t1 = fl_fauna_syll(u, 0.23f, 0.40f, 0.02f);
        float t2 = fl_fauna_syll(u, 0.48f, 0.82f, 0.03f);
        amp = 0.85f * (t0 + t1) + 1.00f * t2;
        semi = (t2 > 0.0f ? (2.5f + 5.5f * flm_sin_turns((u - 0.48f) * 3.0f)) : (4.0f * (1.0f - fl_fauna_wrap01(u * 4.5f)))) + tc * 4.0f;
        trill = 0.48f;
        clk = 0.35f;
        break;
    }
    case FL_FNA_SP_GRIFFIN: {
        /* Hybrid mythic Griffin: raptor screech -> heavy lion chest roar */
        float u = fl_fauna_wrap01(call_t * 0.28f * rate_mul);
        float g0 = fl_fauna_syll(u, 0.00f, 0.36f, 0.035f);
        float g1 = fl_fauna_syll(u, 0.34f, 0.92f, 0.055f);
        amp = 0.16f + 0.84f * (0.94f * g0 + 1.00f * g1);
        if (u < 0.36f) {
            float p = u / 0.36f;
            semi = (8.0f + 4.0f * tens01) - 10.0f * p * p;
            tract = 0.95f - 0.25f * p;
            clk = 0.40f;
        } else {
            float p = (u - 0.36f) / 0.56f;
            semi = -2.0f - 9.5f * p + tc * 3.0f;
            tract = 0.70f - 0.55f * p;
            trill = 0.48f;
        }
        break;
    }
    case FL_FNA_SP_AMARU: {
        /* Andean feathered serpent: condor glide + serpentine rattle + earth tremor */
        float u = fl_fauna_wrap01(call_t * 0.26f * rate_mul);
        float a0 = fl_fauna_syll(u, 0.00f, 0.88f, 0.07f);
        amp = 0.22f + 0.78f * a0;
        semi = (5.0f * flm_sin_turns(u * 0.8f) - 7.5f * u) + tc * 4.0f;
        trill = 0.40f;
        tract = 0.30f + 0.70f * flm_sin_turns(u * 1.4f);
        clk = (amp > 0.22f) ? 0.72f : 0.0f;
        break;
    }
    case FL_FNA_SP_TOUCAN: {
        /* Ramphastos low dry pulsed "KRRK-KRRK-KRRK" 3.5-5 Hz bursts + beak-clack impulse */
        float u = fl_fauna_wrap01(call_t * 1.22f * rate_mul);
        float b0 = fl_fauna_syll(u, 0.00f, 0.17f, 0.015f);
        float b1 = fl_fauna_syll(u, 0.22f, 0.39f, 0.015f);
        float b2 = fl_fauna_syll(u, 0.44f, 0.62f, 0.015f);
        amp = b0 + 0.94f * b1 + 0.98f * b2;
        if (b0 > 0.0f || b1 > 0.0f || b2 > 0.0f) {
            float p = (b0 > 0.0f) ? (u / 0.17f) : ((b1 > 0.0f) ? ((u - 0.22f) / 0.17f) : ((u - 0.44f) / 0.18f));
            semi = (1.5f - 4.0f * p) + tc * 4.0f;
            tract = 0.35f + 0.55f * (1.0f - p);
            clk = (p < 0.22f) ? 0.85f : 0.25f;
        } else {
            semi = -2.0f + tc * 4.0f;
            tract = 0.25f;
        }
        trill = 0.12f;
        break;
    }
    case FL_FNA_SP_DOG_SMALL: {
        /* Crisp terrier "YIP-YAP-YAP" fast 65-85 ms asymmetric bursts */
        float u = fl_fauna_wrap01(call_t * 0.92f * rate_mul);
        float y0 = fl_fauna_syll(u, 0.00f, 0.075f, 0.008f);
        float y1 = fl_fauna_syll(u, 0.14f, 0.220f, 0.008f);
        float y2 = fl_fauna_syll(u, 0.29f, 0.375f, 0.009f);
        float y3 = fl_fauna_syll(u, 0.56f, 0.635f, 0.008f);
        amp = y0 + 0.95f * y1 + 0.98f * y2 + 0.88f * y3;
        if (y0 > 0.0f || y1 > 0.0f || y2 > 0.0f || y3 > 0.0f) {
            float p = (y0 > 0.0f) ? (u / 0.075f)
                    : ((y1 > 0.0f) ? ((u - 0.14f) / 0.080f)
                    : ((y2 > 0.0f) ? ((u - 0.29f) / 0.085f) : ((u - 0.56f) / 0.075f)));
            float asym = (p < 0.20f) ? (p / 0.20f) : (1.0f - 0.45f * ((p - 0.20f) / 0.80f));
            amp *= (0.65f + 0.35f * asym);
            semi = (y0 > 0.0f || y3 > 0.0f)
                 ? (-1.0f + 7.0f * (p < 0.35f ? p / 0.35f : 1.0f - (p - 0.35f) / 0.65f))
                 : (0.0f + 5.0f * (p < 0.30f ? p / 0.30f : 1.0f - 1.3f * (p - 0.30f) / 0.70f));
            semi += tc * 4.0f;
            tract = (p < 0.35f) ? (0.20f + 0.80f * (p / 0.35f)) : (1.0f - 0.60f * ((p - 0.35f) / 0.65f));
            clk = (p < 0.22f) ? 0.65f : 0.0f;
        } else {
            semi = tc * 4.0f;
            tract = 0.20f;
        }
        break;
    }
    case FL_FNA_SP_COYOTE: {
        /* Staccato high yip-yip-yeee-ooow! */
        float u = fl_fauna_wrap01(call_t * 0.42f * rate_mul);
        float y0 = fl_fauna_syll(u, 0.00f, 0.07f, 0.009f);
        float y1 = fl_fauna_syll(u, 0.10f, 0.17f, 0.009f);
        float y2 = fl_fauna_syll(u, 0.21f, 0.30f, 0.011f);
        float hw = fl_fauna_syll(u, 0.34f, 0.86f, 0.045f);
        amp = 0.88f * y0 + 0.92f * y1 + 0.96f * y2 + 1.00f * hw;
        if (y0 > 0.0f || y1 > 0.0f || y2 > 0.0f) {
            float p = (y0 > 0.0f) ? (u / 0.07f) : ((y1 > 0.0f) ? ((u - 0.10f) / 0.07f) : ((u - 0.21f) / 0.09f));
            semi = (0.5f + 7.5f * p) + tc * 4.0f;
            tract = 0.40f + 0.60f * p;
            clk = (p < 0.20f) ? 0.45f : 0.0f;
        } else if (hw > 0.0f) {
            float p = (u - 0.34f) / 0.52f;
            semi = (p < 0.30f) ? (5.5f + 5.5f * (p / 0.30f))
                               : (11.0f + 0.65f * flm_sin_turns((p - 0.30f) * 3.5f) - 14.5f * ((p - 0.30f) / 0.70f));
            semi += tc * 4.0f;
            tract = 0.95f - 0.70f * p;
            trill = 0.20f;
        } else {
            semi = tc * 4.0f;
            tract = 0.25f;
        }
        break;
    }
    case FL_FNA_SP_SIREN_VOX: {
        /* True human soprano lyrical melisma with natural -1.5 -> 0 st scoop */
        float u = fl_fauna_wrap01(call_t * 0.19f * rate_mul);
        amp = 0.15f + 0.85f * fl_fauna_syll(u, 0.00f, 0.94f, 0.09f);
        if (u < 0.07f) {
            float p = u / 0.07f;
            semi = -1.5f + 1.5f * (p * p * (3.0f - 2.0f * p));
        } else if (u < 0.36f) {
            float p = (u - 0.07f) / 0.29f;
            semi = 5.0f * (p * p * (3.0f - 2.0f * p));
        } else if (u < 0.66f) {
            float p = (u - 0.36f) / 0.30f;
            semi = 5.0f + 3.5f * flm_sin_turns(p * 0.65f);
        } else {
            float p = (u - 0.66f) / 0.34f;
            semi = 5.0f - 5.0f * (p * p * (3.0f - 2.0f * p));
        }
        semi += tc * 3.0f;
        trill = 0.25f;
        tract = 0.5f + 0.5f * flm_sin_turns(u * 1.5f);
        break;
    }
    case FL_FNA_SP_LEVIATHAN: {
        /* Colossal abyssal giant roar: 46 Hz sweeping down to 28-32 Hz, ZERO clicks */
        float u = fl_fauna_wrap01(call_t * 0.18f * rate_mul);
        amp = 0.22f + 0.78f * fl_fauna_syll(u, 0.00f, 0.92f, 0.10f);
        semi = (u < 0.16f)
             ? (0.5f * flm_sin_turns(u / 0.16f * 0.5f))
             : (-7.6f * ((u - 0.16f) / 0.84f));
        semi += tc * 2.5f;
        trill = 0.18f;
        tract = 0.95f - 0.80f * fl_fauna_clampf(u / 0.90f, 0.0f, 1.0f);
        clk = 0.0f;
        break;
    }
    case FL_FNA_SP_EAGLE: {
        /* Piercing Aquila raptor cry: soaring arched screech 2.0-3.8 kHz */
        float u = fl_fauna_wrap01(call_t * 0.42f * rate_mul);
        float e0 = fl_fauna_syll(u, 0.00f, 0.38f, 0.030f);
        float e1 = fl_fauna_syll(u, 0.46f, 0.86f, 0.030f);
        amp = 0.12f + 0.88f * (e0 + 0.94f * e1);
        if (e0 > 0.0f) {
            float p = u / 0.38f;
            semi = (-1.5f + 9.0f * flm_sin_turns(p * 0.55f) - 2.5f * p) + tc * 4.0f;
            tract = 0.45f + 0.55f * flm_sin_turns(p * 0.5f);
        } else if (e1 > 0.0f) {
            float p = (u - 0.46f) / 0.40f;
            semi = (-1.0f + 8.5f * flm_sin_turns(p * 0.55f) - 3.5f * p) + tc * 4.0f;
            tract = 0.40f + 0.55f * flm_sin_turns(p * 0.5f);
        } else {
            semi = tc * 4.0f;
            tract = 0.35f;
        }
        trill = 0.35f;
        break;
    }
    case FL_FNA_SP_ELEPHANT: {
        /* Brassy lip-reed trunk trumpet 310 -> 580 Hz + chest rumble */
        float u = fl_fauna_wrap01(call_t * 0.38f * rate_mul);
        amp = 0.18f + 0.82f * fl_fauna_syll(u, 0.00f, 0.86f, 0.045f);
        semi = (u < 0.28f)
             ? (-1.0f + 11.8f * (u / 0.28f))
             : (10.8f - 8.5f * ((u - 0.28f) / 0.72f));
        semi += tc * 3.5f;
        trill = 0.28f;
        tract = 0.35f + 0.65f * fl_fauna_clampf(u / 0.35f, 0.0f, 1.0f);
        break;
    }
    case FL_FNA_SP_SERPENT: {
        /* Broadband 4-7 kHz sibilant hiss + 68 Hz keratin tail-rattle bursts */
        float u = fl_fauna_wrap01(call_t * 0.56f * rate_mul);
        float hiss = fl_fauna_syll(u, 0.00f, 0.48f, 0.035f);
        float ratl = fl_fauna_syll(u, 0.32f, 0.92f, 0.025f);
        amp = 0.20f + 0.80f * (hiss > ratl ? hiss : ratl);
        semi = (-2.0f * u) + tc * 4.0f;
        trill = 0.16f;
        tract = 0.35f + 0.65f * hiss;
        clk = (ratl > 0.15f) ? 0.96f : 0.35f;
        break;
    }
    case FL_FNA_SP_ELDRITCH: {
        /* Cosmic Horror entity: multi-second slow 0.08 Hz pressure swell + deep tectonic drift */
        float u = fl_fauna_wrap01(call_t * 0.08f * rate_mul);
        float swell = 0.42f + 0.58f * (0.5f - 0.5f * flm_cosf(FLM_TAU * u));
        amp = swell;
        semi = (3.5f * flm_sin_turns(u * 1.15f) - 4.2f * flm_sin_turns(u * 0.50f)) + tc * 3.0f;
        trill = 0.24f;
        tract = 0.20f + 0.80f * (0.5f + 0.5f * flm_sin_turns(u * 1.618f));
        clk = 0.55f + 0.40f * swell;
        break;
    }
    case FL_FNA_SP_WASP: {
        /* Erratic darting wasp/hornet flight bursts with fast micro-pauses & aggressive hops */
        float u = fl_fauna_wrap01(call_t * 1.12f * rate_mul);
        float b0 = fl_fauna_syll(u, 0.00f, 0.19f, 0.012f);
        float b1 = fl_fauna_syll(u, 0.26f, 0.43f, 0.012f);
        float b2 = fl_fauna_syll(u, 0.50f, 0.72f, 0.014f);
        float b3 = fl_fauna_syll(u, 0.80f, 0.93f, 0.012f);
        amp = 0.04f + 0.96f * (b0 + 0.92f * b1 + 1.00f * b2 + 0.88f * b3);
        float hop = (b0 > 0.0f) ? (1.4f * (u / 0.19f))
                  : (b1 > 0.0f) ? (-0.9f + 2.2f * ((u - 0.26f) / 0.17f))
                  : (b2 > 0.0f) ? (2.4f - 1.8f * ((u - 0.50f) / 0.22f))
                  : (b3 > 0.0f) ? (0.5f + 1.6f * ((u - 0.80f) / 0.13f)) : -0.4f;
        semi = hop + tc * 5.0f;
        trill = 0.22f;
        break;
    }
    case FL_FNA_SP_QUETZAL:
    default: {
        /* MYTHOS Quetzalcoatl: feathered serpent syrinx + scale-rattle clicks */
        float u = fl_fauna_wrap01(call_t * 0.34f * rate_mul);
        amp = 0.26f + 0.74f * fl_fauna_syll(u, 0.00f, 0.90f, 0.07f);
        semi = (6.0f * flm_sin_turns(u * 1.1f) - 3.0f * u) + tc * 4.0f;
        trill = 0.34f;
        tract = 0.45f + 0.55f * flm_sin_turns(u * 2.0f);
        clk = (amp > 0.25f) ? 0.65f : 0.0f;
        break;
    }
    }

    *amp_out = fl_fauna_clampf(amp, 0.0f, 1.0f);
    *semi_out = fl_fauna_clampf(semi, -18.0f, 24.0f);
    *trill_amt = trill;
    *click_prob = clk;
    *tract_out = fl_fauna_clampf(tract, 0.0f, 1.0f);
}

static inline void fl_fauna_note_on(fl_fauna_vst_t *vs, uint32_t seed, float ph0,
                                    uint8_t species, uint32_t play_mode)
{
    memset(vs, 0, sizeof *vs);

    vs->rng = seed;
    vs->species = species;

    /* Small Hopf/Bogdanov-Takens syrinx seed so dynamical ODE builds cleanly on sample 0 */
    vs->x  = 0.18f + 0.06f * fl_fauna_rand_bi(&vs->rng);
    vs->y  = 0.04f * fl_fauna_rand_bi(&vs->rng);
    vs->x2 = -0.15f + 0.05f * fl_fauna_rand_bi(&vs->rng);
    vs->y2 = 0.03f * fl_fauna_rand_bi(&vs->rng);

    vs->ph  = fl_fauna_wrap01(ph0);
    vs->ph2 = fl_fauna_wrap01(vs->ph + 0.37f);
    vs->ph3 = fl_fauna_wrap01(vs->ph + 0.71f);
    vs->mod_ph   = 0.0f;
    vs->trill_ph = 0.0f;
    vs->dop_ph   = 0.0f;
    vs->dop_ph2  = 0.29f;
    vs->prox_lp  = 0.62f;
    vs->prox_prev = 0.62f;
    vs->traj_drift = 0.0f;
    vs->click_ph = 0.0f;
    vs->rattle_ph = 0.0f;
    vs->lpf_st   = 0.0f;
    vs->chaos_z  = 0.23f + 0.15f * fl_fauna_rand_bi(&vs->rng);
    vs->call_t   = 0.0f;
    vs->note_t   = 0.0f;
    vs->env_g    = (play_mode == FL_FNA_PLAY_BIOCALL)
                 ? ((vs->species == FL_FNA_SP_ROOSTER || vs->species == FL_FNA_SP_HEN) ? 0.12f : 0.85f)
                 : 1.0f;
    vs->env_p    = 0.0f;
    vs->tract_open = (vs->species == FL_FNA_SP_BOVINE_MOO) ? 0.0f : 1.0f;
    vs->click_env = 0.85f;
    vs->fade_pos = 0u;
    vs->fade_len = 64u;
    vs->inited   = 1u;
}

/* Renders n samples of normalized bioacoustic output (out_y[i]) and stereo pan
 * modulation weight (out_pan[i]) for a single voice. Host mixes to float32 stereo
 * or int32 mono+side with envelope gain. */
static inline void fl_fauna_render_core(fl_fauna_vst_t *vs, const fl_fauna_params_t *in,
                                        float *out_y, float *out_pan, uint32_t n)
{
    if (!vs || !in || !out_y || !out_pan || n == 0u)
        return;

    float fs = in->fs > 1000.0f ? in->fs : 44100.0f;
    uint32_t sp   = (uint32_t)flm_clampi((int32_t)in->p[0], 0, (int32_t)(FL_FNA_SP_N - 1));
    uint32_t play = (uint32_t)flm_clampi((int32_t)in->p[1], 0, (int32_t)(FL_FNA_PLAY_N - 1));
    const fl_fauna_sp_spec_t *specA = &FL_FAUNA_SPEC[sp];
    float morph = in->f2_active ? ((float)in->f2_hybrid_morph * (1.0f / 127.0f)) : 0.0f;
    const fl_fauna_sp_spec_t *specB = &FL_FAUNA_SPEC[(morph > 0.01f) ? (uint32_t)(in->f2_species_b % FL_FNA_SP_N) : sp];
    float m_a = 1.0f - morph;
    fl_fauna_sp_spec_t spec_m;
    spec_m.base_hz      = specA->base_hz * m_a + specB->base_hz * morph;
    spec_m.f1_hz        = specA->f1_hz * m_a + specB->f1_hz * morph;
    spec_m.f2_hz        = specA->f2_hz * m_a + specB->f2_hz * morph;
    spec_m.f3_hz        = specA->f3_hz * m_a + specB->f3_hz * morph;
    spec_m.k_f1         = specA->k_f1 * m_a + specB->k_f1 * morph;
    spec_m.k_f2         = specA->k_f2 * m_a + specB->k_f2 * morph;
    spec_m.k_f3         = specA->k_f3 * m_a + specB->k_f3 * morph;
    spec_m.trachea_len  = specA->trachea_len * m_a + specB->trachea_len * morph;
    spec_m.trachea_refl = specA->trachea_refl * m_a + specB->trachea_refl * morph;
    spec_m.breath_amt   = specA->breath_amt * m_a + specB->breath_amt * morph;
    spec_m.click_rate   = specA->click_rate * m_a + specB->click_rate * morph;
    spec_m.chaos_amt    = specA->chaos_amt * m_a + specB->chaos_amt * morph;
    spec_m.out_gain     = specA->out_gain * m_a + specB->out_gain * morph;
    if (in->f2_active) {
        spec_m.breath_amt = fl_fauna_clampf(spec_m.breath_amt + (float)in->f2_breath_fire * (0.45f / 127.0f), 0.0f, 1.0f);
        spec_m.chaos_amt  = fl_fauna_clampf(spec_m.chaos_amt + (float)in->f2_chaos * (0.55f / 127.0f), 0.0f, 1.0f);
    }
    const fl_fauna_sp_spec_t *spec = &spec_m;

    float excit01   = fl_fauna_clampf(((float)in->p[2] + (float)(in->shape_mod - (64 << 8)) * (0.5f / 256.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);
    float tension01 = (float)flm_clampi((int32_t)in->p[3], 0, 127) * (1.0f / 127.0f);
    float trachea01 = (float)flm_clampi((int32_t)in->p[4], 0, 127) * (1.0f / 127.0f);
    float rate01    = (float)flm_clampi((int32_t)in->p[5], 0, 127) * (1.0f / 127.0f);
    float spread01  = (float)flm_clampi((int32_t)in->p[6], 0, 127) * (1.0f / 127.0f);
    float damp01    = (float)flm_clampi((int32_t)in->p[7], 0, 127) * (1.0f / 127.0f);
    float phrase_mul = in->f2_active ? (0.40f + 1.40f * ((float)in->f2_phrase_shape * (1.0f / 127.0f))) : 1.0f;
    float tract_sz_m = in->f2_active ? (0.60f + 0.90f * ((float)in->f2_tract_size * (1.0f / 127.0f))) : 1.0f;
    float fq_scale   = in->f2_active ? (1.42f - 0.72f * ((float)in->f2_formant_q * (1.0f / 127.0f))) : 1.0f;
    float subh_mix   = in->f2_active ? ((float)in->f2_subharm * (0.65f / 127.0f)) : 0.0f;
    float clk_ext    = in->f2_active ? ((float)in->f2_click_rattle * (0.60f / 127.0f)) : 0.0f;
    float stereo_w01 = in->f2_active ? ((float)in->f2_stereo_w * (1.0f / 127.0f)) : (0.28f * spread01);

    /* Base pitch increment from host voice allocator */
    uint32_t base_inc = in->base_inc ? in->base_inc : 1u;
    float fine_mul = 1.0f + (float)in->fine * (1.0f / 4096.0f);
    float dt_tuned = fl_fauna_clampf((float)base_inc * (1.0f / 4294967296.0f) * fine_mul, 1e-5f, 0.42f);

    /* Bio-call phrase modulation */
    float call_amp = 1.0f, call_semi = 0.0f, trill_amt = 0.0f, click_prob = 0.0f, call_tract = 1.0f;
    vs->note_t += (float)n * (1.0f / fs);
    if (vs->note_t > 60.0f)
        vs->note_t = 60.0f;
    if (play == FL_FNA_PLAY_BIOCALL) {
        fl_fauna_biocall_eval(sp, vs->call_t, rate01, tension01, &call_amp, &call_semi, &trill_amt, &click_prob, &call_tract);
        if (morph > 0.02f) {
            float ca2, cs2, tr2, cl2, ct2;
            fl_fauna_biocall_eval(in->f2_species_b % FL_FNA_SP_N, vs->call_t, rate01, tension01, &ca2, &cs2, &tr2, &cl2, &ct2);
            call_amp   = call_amp * m_a + ca2 * morph;
            call_semi  = call_semi * m_a + cs2 * morph;
            trill_amt  = trill_amt * m_a + tr2 * morph;
            click_prob = click_prob * m_a + cl2 * morph;
            call_tract = call_tract * m_a + ct2 * morph;
        }
        call_semi *= phrase_mul;
        click_prob = fl_fauna_clampf(click_prob + clk_ext, 0.0f, 1.0f);
        vs->call_t += (float)n * (1.0f / fs);
        if (vs->call_t > 60.0f)
            vs->call_t -= 60.0f;
    } else {
        /* TUNED mode: RATE adds subtle natural vibrato/flutter; TENSION shapes contour/bite */
        trill_amt = 0.12f * rate01;
        call_amp = 1.0f;
        call_semi = (tension01 - 0.5f) * 0.25f * (float)in->env_q15 * (1.0f / 32768.0f);
        click_prob = clk_ext;
        if (sp == FL_FNA_SP_BOVINE_MOO)
            call_tract = fl_fauna_clampf((vs->note_t - 0.04f) / 0.14f, 0.0f, 1.0f);
        else if (sp == FL_FNA_SP_LION_ROAR || sp == FL_FNA_SP_GRIFFIN)
            call_tract = 1.0f - fl_fauna_clampf(vs->note_t / 0.65f, 0.0f, 1.0f);
        else if (sp == FL_FNA_SP_SIREN_VOX && vs->note_t < 0.12f) {
            float sp_p = vs->note_t / 0.12f;
            call_semi += -1.5f * (1.0f - sp_p * sp_p * (3.0f - 2.0f * sp_p));
        }
    }

    float env_alpha = (sp == FL_FNA_SP_ROOSTER || sp == FL_FNA_SP_HEN) ? 0.42f : 0.28f;
    vs->env_g += env_alpha * (call_amp - vs->env_g);
    vs->env_p += 0.28f * (call_semi - vs->env_p);
    vs->tract_open += 0.22f * (call_tract - vs->tract_open);

    /* Effective carrier/fundamental frequency */
    float f_hz;
    if (play == FL_FNA_PLAY_TUNED) {
        f_hz = dt_tuned * fs * flm_exp2f(vs->env_p * (1.0f / 12.0f));
    } else {
        float key_ratio = (dt_tuned * fs) * (1.0f / 261.625565f);
        key_ratio = fl_fauna_clampf(key_ratio, 0.25f, 4.0f);
        f_hz = spec->base_hz * key_ratio * flm_exp2f((vs->env_p + (tension01 - 0.5f) * 7.0f) * (1.0f / 12.0f));
    }

    float dt_trill = (sp == FL_FNA_SP_SIREN_VOX) ? (5.3f / fs) : ((4.0f + 22.0f * rate01) / fs);
    float trill_depth = (play == FL_FNA_PLAY_BIOCALL) ? (0.045f * trill_amt + 0.020f * tension01) : (0.018f * rate01);
    if (sp == FL_FNA_SP_WOLF) {
        trill_depth = 0.003f;
    } else if (sp == FL_FNA_SP_SIREN_VOX) {
        float vib_ramp = fl_fauna_clampf((vs->note_t - 0.32f) / 0.35f, 0.0f, 1.0f);
        trill_depth = vib_ramp * (0.014f + 0.014f * rate01);
    }

    /* Vocal-tract triple formant ZDF SVF coefficients (F1, F2, F3) */
    float tr_scale = (0.52f + 1.18f * trachea01) / tract_sz_m;
    float f1_base = spec->f1_hz;
    float f2_base = spec->f2_hz;
    float f3_base = spec->f3_hz;
    if (sp == FL_FNA_SP_LION_ROAR || sp == FL_FNA_SP_DRAGON || sp == FL_FNA_SP_GRIFFIN) {
        /* Open-to-closed pharyngeal F1/F2/F3 sweep */
        f1_base = 280.0f + 500.0f * vs->tract_open;
        f2_base = 640.0f + 740.0f * vs->tract_open;
        f3_base = 1850.0f + 850.0f * vs->tract_open;
    } else if (sp == FL_FNA_SP_BOVINE_MOO) {
        /* Bilabial nasal murmur MM (~250 Hz) -> sustained oral tract (500 / 950 / 2350 Hz) */
        f1_base = 250.0f + 250.0f * vs->tract_open;
        f2_base = 600.0f + 350.0f * vs->tract_open;
    } else if (sp == FL_FNA_SP_SIREN || sp == FL_FNA_SP_AMARU) {
        /* Lush liquid vowel morph (U -> A -> I) */
        f1_base = 340.0f + 440.0f * vs->tract_open;
        f2_base = 920.0f + 1280.0f * (1.0f - 0.5f * vs->tract_open);
        f3_base = 2600.0f + 900.0f * vs->tract_open;
    } else if (sp == FL_FNA_SP_PHOENIX) {
        f1_base = 1650.0f + 550.0f * vs->tract_open;
        f2_base = 3100.0f + 950.0f * vs->tract_open;
        f3_base = 5200.0f;
    } else if (sp == FL_FNA_SP_WOLF) {
        /* Active formant tuning: F1 tracks 1.15 * f_hz in 320-580 Hz, rounded oo->aw->oo F2 in 720-1080 Hz */
        f1_base = fl_fauna_clampf(1.15f * f_hz, 320.0f, 580.0f) / (tr_scale > 0.2f ? tr_scale : 1.0f);
        f2_base = (720.0f + 360.0f * vs->tract_open) / 1.125f;
    } else if (sp == FL_FNA_SP_CANID_BARK) {
        /* Rapid W-AU-F! jaw-opening sweep: F1 280->720->300, F2 650->1250->680 */
        f1_base = 280.0f + 440.0f * vs->tract_open;
        f2_base = 650.0f + 600.0f * vs->tract_open;
        f3_base = 2400.0f + 350.0f * vs->tract_open;
    } else if (sp == FL_FNA_SP_MACAW) {
        /* Sharp KRAAAAWK! formant sweep: F1 950->1650, F2 2200->3600, F3 4800 */
        f1_base = 950.0f + 700.0f * vs->tract_open;
        f2_base = 2200.0f + 1400.0f * vs->tract_open;
        f3_base = 4800.0f;
    } else if (sp == FL_FNA_SP_DOG_SMALL) {
        f1_base = 620.0f + 360.0f * vs->tract_open;
        f2_base = 1550.0f + 650.0f * vs->tract_open;
        f3_base = 3400.0f;
    } else if (sp == FL_FNA_SP_COYOTE) {
        f1_base = 420.0f + 320.0f * vs->tract_open;
        f2_base = 980.0f + 970.0f * vs->tract_open;
        f3_base = 3100.0f;
    } else if (sp == FL_FNA_SP_SIREN_VOX) {
        /* Dynamic 5-vowel soprano trajectory /u/->/o/->/a/->/e/->/i/->/a/->/u/ + Singer's Formant 2950 Hz */
        static const float sv_f1[7] = { 320.0f, 460.0f, 780.0f, 500.0f, 330.0f, 760.0f, 320.0f };
        static const float sv_f2[7] = { 750.0f, 920.0f, 1280.0f, 1950.0f, 2300.0f, 1260.0f, 760.0f };
        float vp = (play == FL_FNA_PLAY_BIOCALL)
                 ? fl_fauna_wrap01(vs->call_t * 0.19f * (0.55f + 1.45f * rate01))
                 : fl_fauna_wrap01(vs->note_t * (0.18f + 0.32f * rate01));
        float seg = vp * 6.0f;
        uint32_t vidx = (uint32_t)seg;
        if (vidx >= 6u) vidx = 5u;
        float vfr = seg - (float)vidx;
        f1_base = sv_f1[vidx] + (sv_f1[vidx + 1u] - sv_f1[vidx]) * vfr;
        f2_base = sv_f2[vidx] + (sv_f2[vidx + 1u] - sv_f2[vidx]) * vfr;
        f3_base = 2950.0f;
    } else if (sp == FL_FNA_SP_LEVIATHAN) {
        /* Colossal jaw-sweep formants: F1 120..240, F2 310..580, F3 720..1150 Hz */
        f1_base = 120.0f + 120.0f * vs->tract_open;
        f2_base = 310.0f + 270.0f * vs->tract_open;
        f3_base = 720.0f + 430.0f * vs->tract_open;
    } else if (sp == FL_FNA_SP_ELDRITCH) {
        /* Impossible slowly shifting colossal formants: F1 95..210, F2 260..540, F3 680..1350 Hz */
        float eld_sw = 0.5f - 0.5f * flm_cosf(FLM_TAU * vs->rattle_ph);
        f1_base = 95.0f + 115.0f * eld_sw;
        f2_base = 260.0f + 280.0f * (0.5f + 0.5f * flm_sin_turns(vs->rattle_ph * 1.618f));
        f3_base = 680.0f + 670.0f * vs->tract_open;
    } else if (sp == FL_FNA_SP_HEN) {
        /* Closed /o/ cluck (640 / 1320 Hz) -> open /a/ "bo-KAWK!" (860 / 1820 Hz) */
        f1_base = 640.0f + 220.0f * vs->tract_open;
        f2_base = 1320.0f + 500.0f * vs->tract_open;
        f3_base = 3400.0f;
    }
    float f1_hz = f1_base * tr_scale;
    float f2_hz = f2_base * ((0.60f + 1.05f * trachea01) / tract_sz_m);
    float f3_hz = f3_base * ((0.65f + 0.95f * trachea01) / tract_sz_m);
    if (play == FL_FNA_PLAY_TUNED && sp != FL_FNA_SP_CICADA && sp != FL_FNA_SP_CRICKET) {
        /* Subtle pitch-tracking blend in TUNED mode so higher notes stay full */
        float track_f1 = f_hz * 1.4f;
        if (track_f1 > f1_hz)
            f1_hz = 0.65f * f1_hz + 0.35f * track_f1;
    }
    f1_hz = fl_fauna_clampf(f1_hz, 80.0f, fs * 0.40f);
    f2_hz = fl_fauna_clampf(f2_hz, 160.0f, fs * 0.43f);
    f3_hz = fl_fauna_clampf(f3_hz, 320.0f, fs * 0.44f);

    float g_f1 = flm_tanf(FLM_PI * f1_hz / fs);
    float k_f1 = fl_fauna_clampf(spec->k_f1 * (1.35f - 0.55f * trachea01) * fq_scale, 0.08f, 0.85f);
    float a1_f1 = 1.0f / (1.0f + g_f1 * (g_f1 + k_f1));
    float a2_f1 = g_f1 * a1_f1;
    float a3_f1 = g_f1 * a2_f1;

    float g_f2 = flm_tanf(FLM_PI * f2_hz / fs);
    float k_f2 = fl_fauna_clampf(spec->k_f2 * (1.30f - 0.45f * trachea01) * fq_scale, 0.10f, 0.90f);
    float a1_f2 = 1.0f / (1.0f + g_f2 * (g_f2 + k_f2));
    float a2_f2 = g_f2 * a1_f2;
    float a3_f2 = g_f2 * a2_f2;

    float g_f3 = flm_tanf(FLM_PI * f3_hz / fs);
    float k_f3 = fl_fauna_clampf(spec->k_f3 * (1.25f - 0.40f * trachea01) * fq_scale, 0.12f, 0.95f);
    float a1_f3 = 1.0f / (1.0f + g_f3 * (g_f3 + k_f3));
    float a2_f3 = g_f3 * a1_f3;
    float a3_f3 = g_f3 * a2_f3;

    /* Broadband noise bandpass ZDF SVF (BARN OWL shriek, MACAW 3-9 kHz, SERPENT 4-7 kHz) */
    float fc_bp = (sp == FL_FNA_SP_SERPENT)
                ? fl_fauna_clampf((4400.0f + 2400.0f * tension01) * (0.85f + 0.30f * trachea01), 3800.0f, 7200.0f)
                : (sp == FL_FNA_SP_MACAW)
                  ? fl_fauna_clampf((4200.0f + 2200.0f * tension01) * (0.85f + 0.30f * trachea01), 3000.0f, 8800.0f)
                  : fl_fauna_clampf((2100.0f + 1200.0f * tension01) * (0.75f + 0.50f * trachea01), 900.0f, fs * 0.40f);
    float g_bp = flm_tanf(FLM_PI * fc_bp / fs);
    float k_bp = (sp == FL_FNA_SP_SERPENT) ? 0.32f : 0.42f;
    float a1_bp = 1.0f / (1.0f + g_bp * (g_bp + k_bp));
    float a2_bp = g_bp * a1_bp;
    float a3_bp = g_bp * a2_bp;

    /* Output brightness / damping ZDF SVF (tracks DAMP + cutoff modulation) */
    int32_t cut_q8 = ((int32_t)in->p[7] << 8) + in->cutoff_mod + ((in->pitch16 - 60 * 16) << 1);
    float cut_c = fl_fauna_clampf((float)cut_q8 * (1.0f / 256.0f), 0.0f, 127.0f);
    float fc_lp = 160.0f * flm_exp2f(cut_c * (7.20f / 127.0f));
    if (sp == FL_FNA_SP_TOUCAN && fc_lp > 3800.0f)
        fc_lp = 3800.0f;
    if (fc_lp > fs * 0.44f) fc_lp = fs * 0.44f;
    float g_lp = flm_tanf(FLM_PI * fc_lp / fs);
    float k_lp = 1.45f - 0.35f * damp01;
    float a1_lp = 1.0f / (1.0f + g_lp * (g_lp + k_lp));
    float a2_lp = g_lp * a1_lp;
    float a3_lp = g_lp * a2_lp;

    /* Tracheal waveguide delay length */
    float tr_dly_smp = spec->trachea_len * tract_sz_m * (fs * (1.0f / 44100.0f)) * (0.45f + 1.15f * trachea01);
    tr_dly_smp = fl_fauna_clampf(tr_dly_smp, 2.0f, (float)(FL_FAUNA_TRACHEA_MAX - 3u));
    uint32_t tr_d0 = (uint32_t)tr_dly_smp;
    float tr_frac = tr_dly_smp - (float)tr_d0;
    float tr_refl = spec->trachea_refl * (0.25f + 0.75f * trachea01);

    float det_ratio = flm_exp2f((3.0f + 38.0f * spread01) * (1.0f / 1200.0f));
    float dt_mod = (sp == FL_FNA_SP_CICADA)
                 ? fl_fauna_clampf((120.0f + 210.0f * rate01) / fs, 0.001f, 0.15f)
                 : (sp == FL_FNA_SP_GROWL || sp == FL_FNA_SP_LION_ROAR || sp == FL_FNA_SP_DRAGON || sp == FL_FNA_SP_HOWLER)
                   ? fl_fauna_clampf((24.0f + 38.0f * rate01) / fs, 0.0002f, 0.05f)
                   : (sp == FL_FNA_SP_CRICKET)
                     ? fl_fauna_clampf((32.0f + 65.0f * rate01) / fs, 0.0004f, 0.08f)
                     : fl_fauna_clampf((10.0f + 28.0f * rate01) / fs, 0.0002f, 0.05f);
    float dt_dop = (sp == FL_FNA_SP_BEE_BUZZ)
                 ? fl_fauna_clampf((0.42f + 0.90f * rate01) / fs, 0.000005f, 0.005f)
                 : (sp == FL_FNA_SP_WASP)
                   ? fl_fauna_clampf((0.68f + 1.35f * rate01) / fs, 0.000005f, 0.005f)
                   : fl_fauna_clampf((2.5f + 12.0f * rate01) / fs, 0.00004f, 0.02f);
    float dt_clk = (spec->click_rate > 0.0f || click_prob > 0.01f)
                 ? fl_fauna_clampf(((spec->click_rate > 0.0f ? spec->click_rate : 28.0f) * (0.45f + 1.55f * rate01)) / fs, 0.0001f, 0.25f)
                 : 0.0f;
    if (sp == FL_FNA_SP_HEN || (sp == FL_FNA_SP_LEVIATHAN && (!in->f2_active || in->f2_click_rattle == 0u))) {
        dt_clk = 0.0f;
        if (sp == FL_FNA_SP_LEVIATHAN)
            click_prob = 0.0f;
    }
    if (sp == FL_FNA_SP_HEN && play == FL_FNA_PLAY_BIOCALL) {
        if (call_amp > 0.14f && vs->click_ph < 0.5f) {
            vs->click_env = 1.0f;
            vs->click_ph = 1.0f;
        } else if (call_amp <= 0.10f) {
            vs->click_ph = 0.0f;
        }
    }
    float dt_rat = (sp == FL_FNA_SP_TOUCAN)   ? ((20.0f + 6.0f * rate01) / fs)
                 : (sp == FL_FNA_SP_ROOSTER)  ? (32.0f / fs)
                 : (sp == FL_FNA_SP_MACAW)    ? ((55.0f + 30.0f * rate01) / fs)
                 : (sp == FL_FNA_SP_PHOENIX)  ? ((30.0f + 8.0f * rate01) / fs)
                 : (sp == FL_FNA_SP_EAGLE)    ? ((28.0f + 8.0f * rate01) / fs)
                 : (sp == FL_FNA_SP_ELEPHANT) ? ((24.0f + 4.0f * rate01) / fs)
                 : (sp == FL_FNA_SP_ELDRITCH) ? ((0.06f + 0.04f * rate01) / fs)
                                              : (12.0f / fs);
    float a_prox = 1.0f;
    if (sp == FL_FNA_SP_BEE_BUZZ || sp == FL_FNA_SP_WASP) {
        float prox_norm = fl_fauna_clampf((vs->prox_lp - 0.22f) * (1.0f / 0.78f), 0.0f, 1.0f);
        float fc_prox = 900.0f * flm_exp2f(prox_norm * 2.53051f); /* 900 Hz (far) -> 5200 Hz (close) */
        a_prox = 1.0f - flm_expf(-FLM_TAU * fc_prox / fs);
    }
    float chaos_drive = spec->chaos_amt * (0.20f + 0.80f * excit01) * (0.45f + 0.55f * tension01);

    float x = vs->x, y = vs->y, x2 = vs->x2, y2 = vs->y2;
    float f1_s1 = vs->f1_s1, f1_s2 = vs->f1_s2;
    float f2_s1 = vs->f2_s1, f2_s2 = vs->f2_s2;
    float f3_s1 = vs->f3_s1, f3_s2 = vs->f3_s2;
    float bp_s1 = vs->bp_s1, bp_s2 = vs->bp_s2;
    float lp_s1 = vs->lp_s1, lp_s2 = vs->lp_s2;
    float tr_lp = vs->tr_lp, lpf_st = vs->lpf_st;
    float dc_x = vs->dc_x, dc_y = vs->dc_y, nz_lp = vs->nz_lp;
    float env_g = vs->env_g;
    float click_env = vs->click_env;
    float chaos_z = vs->chaos_z;
    float prox_lp = vs->prox_lp, prox_prev = vs->prox_prev, traj_drift = vs->traj_drift;
    float side_gain = stereo_w01 * 0.45f;
    float fade_f = 1.0f, fade_df = 0.0f;
    if (vs->fade_pos < vs->fade_len && vs->fade_len > 0u) {
        float inv_fl = 1.0f / (float)vs->fade_len;
        fade_f = (float)vs->fade_pos * inv_fl;
        fade_df = inv_fl;
    }

    uint32_t i;
    for (i = 0u; i < n; i++) {
        vs->trill_ph = fl_fauna_wrap01(vs->trill_ph + dt_trill);
        vs->mod_ph   = fl_fauna_wrap01(vs->mod_ph + dt_mod);
        vs->dop_ph   = fl_fauna_wrap01(vs->dop_ph + dt_dop);
        vs->rattle_ph = fl_fauna_wrap01(vs->rattle_ph + dt_rat);

        /* Subglottal chaos / growl nonlinear turbulence oscillator */
        if (chaos_drive > 0.01f) {
            float c_next = 1.0f - (1.68f + 0.26f * tension01) * chaos_z * chaos_z;
            chaos_z = fl_fauna_clampf(chaos_z * 0.65f + c_next * 0.35f, -1.0f, 1.0f);
        }

        float trill_s = flm_sin_turns(vs->trill_ph);
        float dop_pitch = 0.0f;
        if (sp == FL_FNA_SP_BEE_BUZZ || sp == FL_FNA_SP_WASP) {
            vs->dop_ph2 = fl_fauna_wrap01(vs->dop_ph2 + dt_dop * 1.6180339f);
            traj_drift += (sp == FL_FNA_SP_WASP ? 0.0009f : 0.0004f) * (chaos_z - traj_drift);
            float u_traj = 0.52f * flm_sin_turns(vs->dop_ph)
                         + 0.33f * flm_sin_turns(vs->dop_ph2)
                         + (sp == FL_FNA_SP_WASP ? 0.22f : 0.15f) * traj_drift;
            float prox_target = 0.61f + 0.39f * fl_fauna_tanhf(u_traj * 1.35f);
            prox_prev = prox_lp;
            prox_lp += (sp == FL_FNA_SP_WASP ? 0.0022f : 0.0012f) * (prox_target - prox_lp);
            float dprox_dt = (prox_lp - prox_prev) * fs;
            dop_pitch = fl_fauna_clampf(dprox_dt * 0.015f, -0.035f, 0.035f) * (play == FL_FNA_PLAY_BIOCALL ? 1.0f : 0.45f);
        }
        float chaos_fm = chaos_drive * 0.042f * chaos_z;
        float f_inst = f_hz * (1.0f + trill_depth * trill_s + dop_pitch + chaos_fm);
        float dt_c = fl_fauna_clampf(f_inst / fs, 1e-5f, 0.42f);

        /* Aspiration turbulence noise */
        float wn = fl_fauna_rand_bi(&vs->rng);
        nz_lp = nz_lp * 0.72f + wn * 0.28f;
        float breath = (nz_lp + 0.32f * chaos_drive * chaos_z) * spec->breath_amt * (0.30f + 0.90f * excit01);

        /* Dedicated biological click-train excitation generator */
        if (dt_clk > 0.0f) {
            vs->click_ph = fl_fauna_wrap01(vs->click_ph + dt_clk);
            if (vs->click_ph < dt_clk && (click_prob > 0.01f || (play == FL_FNA_PLAY_TUNED && spec->click_rate > 0.0f && excit01 > 0.45f)))
                click_env = 1.0f;
        }
        click_env = (click_env < 1e-12f) ? 0.0f : click_env * (sp == FL_FNA_SP_HEN ? 0.9915f : 0.955f);

        float src = 0.0f;
        switch (sp) {
        case FL_FNA_SP_SONGBIRD: {
            /* Coupled bilateral Mindlin & Laje avian syrinx (L/R biphonation + Bogdanov-Takens coupling) */
            float mu = -0.02f + (0.28f + 1.15f * excit01) * env_g;
            float omega = FLM_TAU * dt_c;
            if (omega > 1.45f) omega = 1.45f;
            float h = omega * 0.25f;
            float k_cpl = 0.08f * (1.0f - 0.85f * spread01);
            float omega2 = omega * (spread01 > 0.02f ? (det_ratio * (1.0f + 0.12f * spread01 * flm_sin_turns(vs->rattle_ph))) : 1.0f);
            if (omega2 > 1.45f) omega2 = 1.45f;
            float h2 = omega2 * 0.25f;
            uint32_t s;
            for (s = 0u; s < 4u; s++) {
                float r2 = x * x + y * y;
                float r2_2 = x2 * x2 + y2 * y2;
                float x_new = x + h * y;
                float x2_new = x2 + h2 * y2;
                float dy  = -x_new  + (mu - r2)   * y  + k_cpl * (x2 - x) + breath * 0.25f;
                float dy2 = -x2_new + (mu - r2_2) * y2 + k_cpl * (x - x2);
                y  = fl_fauna_clampf(y  + h  * dy,  -3.5f, 3.5f);
                x  = fl_fauna_clampf(x_new,  -3.5f, 3.5f);
                y2 = fl_fauna_clampf(y2 + h2 * dy2, -3.5f, 3.5f);
                x2 = fl_fauna_clampf(x2_new, -3.5f, 3.5f);
            }
            float r2_out = x * x + y * y;
            float p_s = flm_tanh_adaa1((x + 0.30f * tension01 * (x * x - 0.5f * r2_out) + 0.38f * tension01 * x * x * x) * 0.78f,
                                       &vs->adaa_src_x1, &vs->adaa_src_F1);
            if (spread01 > 0.02f) {
                float p_s2 = fl_fauna_tanhf(x2 * 0.78f);
                p_s = p_s * (1.0f - 0.42f * spread01) + p_s2 * (0.58f * spread01);
            }
            src = p_s * 0.72f + breath * 0.35f;
            break;
        }
        case FL_FNA_SP_CICADA: {
            /* Multi-rib buckling tymbal impulse train (4 staggered ribs) exciting resonant cavity */
            float prev_mp = vs->mod_ph;
            float rib = flm_sin_turns(vs->mod_ph);
            if (rib > 0.0f && prev_mp > vs->mod_ph) vs->rib_idx = (uint8_t)((vs->rib_idx + 1u) & 3u);
            float rib_pos = vs->mod_ph * 4.0f;
            float rib_frac = rib_pos - flm_floorf(rib_pos);
            float rib_imp = flm_expf(-rib_frac * (6.0f + 6.0f * excit01)) * (0.65f + 0.35f * (float)(vs->rib_idx & 1u));
            float rib_gate = 0.18f + 0.82f * rib_imp;
            float fm_amt = 0.22f + 0.65f * tension01;
            float car1 = flm_sin_turns(vs->ph  + fm_amt * flm_sin_turns(vs->ph * 2.0f));
            float car2 = flm_sin_turns(vs->ph2 + fm_amt * flm_sin_turns(vs->ph2 * 2.0f));
            float car3 = flm_sin_turns(vs->ph3);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * det_ratio);
            vs->ph3 = fl_fauna_wrap01(vs->ph3 + dt_c / det_ratio);
            float sw = car1 + spread01 * 0.55f * (car2 + car3);
            src = (sw / (1.0f + spread01)) * rib_gate * env_g + click_env * 0.22f * wn + breath * 0.20f * rib_gate;
            break;
        }
        case FL_FNA_SP_CRICKET: {
            /* Coupled scraper-file tooth-impact stridulation burst into resonant tegmina */
            float tooth_p = vs->mod_ph * (4.0f + 4.0f * rate01);
            float tooth_f = tooth_p - flm_floorf(tooth_p);
            float tooth_imp = flm_expf(-tooth_f * 9.0f);
            float tooth_env = 0.22f + 0.78f * tooth_imp;
            float car = flm_sin_turns(vs->ph + (0.18f + 0.55f * tension01) * flm_sin_turns(vs->ph));
            float car2 = flm_sin_turns(vs->ph2);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * (1.0f + 0.015f * spread01));
            src = (0.75f * car + 0.35f * spread01 * car2) * tooth_env * env_g + (tooth_imp * 0.14f + click_env * 0.18f) * wn;
            break;
        }
        case FL_FNA_SP_TREEFROG:
        case FL_FNA_SP_BULLFROG: {
            /* Elastic vocal-sac pulse-rate amphibian (f_p = 15..180 Hz into Helmholtz vocal sac) */
            float fp_hz = (sp == FL_FNA_SP_BULLFROG) ? (18.0f + 48.0f * rate01) : (42.0f + 138.0f * rate01);
            vs->ipi_ph = fl_fauna_wrap01(vs->ipi_ph + fp_hz * (1.0f / fs));
            float g_pls = (vs->ipi_ph < 0.22f) ? flm_sin_turns(vs->ipi_ph * (0.5f / 0.22f)) : 0.0f;
            float s_raw = flm_sin_turns(vs->ph + (0.35f + 0.70f * excit01) * flm_sin_turns(vs->ph));
            float sub = flm_sin_turns(vs->ph2);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * ((sp == FL_FNA_SP_BULLFROG) ? 0.50f : det_ratio));
            float sac_w = (sp == FL_FNA_SP_BULLFROG) ? 0.036f : 0.14f;
            float sac_d = 0.045f + 0.05f * (1.0f - tension01);
            float sac_exc = (s_raw * (0.45f + 0.55f * g_pls) + ((sp == FL_FNA_SP_BULLFROG) ? 0.42f * sub : 0.0f));
            vs->sac_v += (sac_exc * sac_w - sac_w * sac_w * vs->sac_y - sac_d * vs->sac_v);
            vs->sac_y = fl_fauna_clampf(vs->sac_y + vs->sac_v, -3.5f, 3.5f);
            vs->sac_v = fl_fauna_clampf(vs->sac_v, -3.5f, 3.5f);
            float pulse = fl_fauna_tanhf((sac_exc * 0.65f + vs->sac_y * (0.85f + 0.60f * tension01)) * (1.2f + 1.0f * excit01));
            src = pulse * env_g + breath * 0.22f;
            break;
        }
        case FL_FNA_SP_WOLF: {
            /* High-HNR clean resonant LF glottal source (te=0.62) + distant 5th pack harmony when SPREAD > 40 */
            float p0 = vs->ph;
            const float te = 0.62f;
            float glot = (p0 < te) ? flm_sin_turns(p0 * (0.5f / te)) : -0.22f * flm_expf(-(p0 - te) * 10.5f);
            float fifth_amt = (spread01 > 0.315f) ? ((spread01 - 0.315f) * 0.72f) : 0.0f;
            float ph2_mul = (spread01 > 0.315f) ? 1.4983f : det_ratio;
            float pack = flm_sin_turns(vs->ph2 + 0.14f * flm_sin_turns(vs->ph2));
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * ph2_mul);
            float osc = fl_fauna_tanhf((glot * 1.18f + (0.28f * spread01 + fifth_amt) * pack) * (1.02f + 0.55f * tension01));
            src = osc * env_g + breath * 0.14f;
            break;
        }
        case FL_FNA_SP_GROWL: {
            /* Diplophonic subharmonic fold oscillation + myoelastic flutter */
            float flutter = 0.65f + 0.35f * flm_sin_turns(vs->mod_ph + 0.18f * nz_lp);
            float p1 = flm_sin_turns(vs->ph  + (0.55f + 0.85f * excit01) * flm_sin_turns(vs->ph2));
            float p2 = flm_sin_turns(vs->ph2 + 0.35f * tension01 * p1);
            float p3 = flm_sin_turns(vs->ph3);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * (0.50f + 0.03f * spread01));
            vs->ph3 = fl_fauna_wrap01(vs->ph3 + dt_c * det_ratio * 1.5f);
            float raw = fl_fauna_tanhf((0.70f * p1 + 0.55f * p2 + 0.30f * spread01 * p3) * (1.4f + 1.5f * excit01));
            src = raw * flutter * env_g + breath * 0.55f;
            break;
        }
        case FL_FNA_SP_CETACEAN: {
            /* Underwater harmonic syrinx whistle + echolocation click bursts */
            float w1 = flm_sin_turns(vs->ph + (0.12f + 0.50f * tension01) * flm_sin_turns(vs->ph * 2.0f));
            float w2 = flm_sin_turns(vs->ph2);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * det_ratio);
            float click = click_env * (flm_sin_turns(vs->ph * 3.0f) + 0.45f * wn) * (0.35f + 0.65f * excit01);
            float whistle = (w1 * (1.0f - 0.30f * spread01) + w2 * 0.45f * spread01) * env_g;
            src = whistle * 0.82f + click * 0.55f + breath * 0.18f;
            break;
        }
        case FL_FNA_SP_AYAYMAMA: {
            /* Pure Hopf limit-cycle syrinx whistle (4x substepped symplectic Euler) */
            float mu = (env_g > 0.01f) ? (0.04f + (0.28f + 1.05f * excit01) * env_g) : -0.04f;
            float omega = FLM_TAU * dt_c;
            if (omega > 1.45f) omega = 1.45f;
            float h = omega * 0.25f;
            uint32_t s;
            for (s = 0u; s < 4u; s++) {
                float r2 = x * x + y * y;
                float x_new = x + h * y;
                float dy = -x_new + (mu - r2) * y + breath * 0.12f;
                y = fl_fauna_clampf(y + h * dy, -3.5f, 3.5f);
                x = fl_fauna_clampf(x_new, -3.5f, 3.5f);
            }
            float p_s = fl_fauna_tanhf((x + 0.12f * tension01 * x * x * x) * 0.72f);
            if (spread01 > 0.02f) {
                float omega2 = omega * det_ratio;
                if (omega2 > 1.45f) omega2 = 1.45f;
                float h2 = omega2 * 0.25f;
                for (s = 0u; s < 4u; s++) {
                    float r2_2 = x2 * x2 + y2 * y2;
                    float x_new = x2 + h2 * y2;
                    float dy = -x_new + (mu - r2_2) * y2;
                    y2 = fl_fauna_clampf(y2 + h2 * dy, -3.5f, 3.5f);
                    x2 = fl_fauna_clampf(x_new, -3.5f, 3.5f);
                }
                p_s = p_s * (1.0f - 0.30f * spread01) + fl_fauna_tanhf(x2 * 0.72f) * (0.45f * spread01);
            }
            float whisper = (play == FL_FNA_PLAY_BIOCALL) ? (0.18f + 0.82f * env_g) : 1.0f;
            src = p_s * 0.78f * whisper + breath * 0.25f * whisper;
            break;
        }
        case FL_FNA_SP_OWL_HOOT: {
            /* Paired breathy low-frequency syrinx resonators + soft breathy onset */
            float o1 = flm_sin_turns(vs->ph) + (0.10f + 0.18f * tension01) * flm_sin_turns(vs->ph * 2.0f);
            float o2 = flm_sin_turns(vs->ph2);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * (1.0f + 0.004f * spread01));
            float puff = (env_g > 0.03f) ? (0.45f + 0.85f * (1.0f - env_g)) : 0.10f;
            float hoot = fl_fauna_tanhf((o1 * (1.0f - 0.25f * spread01) + o2 * (0.35f * spread01)) * (0.85f + 0.55f * excit01));
            src = hoot * 0.76f * env_g + breath * puff * 0.65f;
            break;
        }
        case FL_FNA_SP_BARN_OWL: {
            /* Band-passed broadband aspiration shriek + inharmonic metallic fold modulation */
            float bv3 = wn - bp_s2;
            float bv1 = a1_bp * bp_s1 + a2_bp * bv3;
            float bv2 = bp_s2 + a2_bp * bp_s1 + a3_bp * bv3;
            bp_s1 = 2.0f * bv1 - bp_s1;
            bp_s2 = 2.0f * bv2 - bp_s2;

            float mod_f = flm_sin_turns(vs->ph2 + (0.45f + 0.75f * tension01) * flm_sin_turns(vs->ph3));
            float fold = flm_sin_turns(vs->ph + (0.40f + 0.80f * excit01) * mod_f + 0.16f * bv1);
            float fold2 = flm_sin_turns(vs->ph2);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * (1.414f + 0.18f * spread01));
            vs->ph3 = fl_fauna_wrap01(vs->ph3 + dt_c * 2.732f);
            float shriek = fl_fauna_tanhf((bv1 * (1.20f + 1.10f * excit01) + 0.68f * fold + 0.28f * spread01 * fold2) * 1.15f);
            src = shriek * (0.40f + 0.60f * env_g) * (env_g > 0.02f ? 1.0f : 0.08f) + breath * 0.35f * env_g;
            break;
        }
        case FL_FNA_SP_LION_ROAR: {
            /* Asymmetric 2-mass mammalian vocal-fold ODE (chaos/subharmonics/M1<->M2 breaks) */
            float w1 = FLM_TAU * dt_c;
            if (w1 > 0.72f) w1 = 0.72f;
            float r_asym = 1.0f + 0.16f * tension01 + 0.22f * chaos_drive;
            float w2 = w1 * r_asym;
            float kc = 0.28f * w1 * w1;
            float drive_p = (0.35f + 0.90f * excit01) * env_g;
            float g_d = 0.08f + 0.06f * (1.0f - tension01);
            float a1 = -w1 * w1 * vs->m1_x - g_d * w1 * vs->m1_v - kc * (vs->m1_x - vs->m2_x) + drive_p * (0.22f + 0.28f * vs->m2_x);
            float a2 = -w2 * w2 * vs->m2_x - g_d * w2 * vs->m2_v + kc * (vs->m1_x - vs->m2_x) - 0.15f * drive_p * vs->m1_x;
            vs->m1_v = fl_fauna_clampf(vs->m1_v + a1, -2.5f, 2.5f);
            vs->m2_v = fl_fauna_clampf(vs->m2_v + a2, -2.5f, 2.5f);
            vs->m1_x = fl_fauna_clampf(vs->m1_x + vs->m1_v, -2.0f, 2.0f);
            vs->m2_x = fl_fauna_clampf(vs->m2_x + vs->m2_v, -2.0f, 2.0f);
            if (vs->m1_x < -0.15f) vs->m1_v *= -0.35f;
            float ode_fold = fl_fauna_tanhf((vs->m1_x * 1.4f + vs->m2_x * 0.8f) * (1.1f + 0.8f * tension01));
            float p0 = vs->ph;
            float te = 0.52f - 0.18f * excit01;
            float glot = (p0 < te) ? flm_sin_turns(p0 * (0.5f / te)) : -0.35f * flm_expf(-(p0 - te) * 7.5f);
            float sub1 = flm_sin_turns(vs->ph2 + 0.45f * tension01 * glot);
            float sub2 = flm_sin_turns(vs->ph3 + 0.22f * nz_lp);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * (0.50f + 0.02f * spread01));
            vs->ph3 = fl_fauna_wrap01(vs->ph3 + dt_c * 0.3333f * det_ratio);
            float turb = (nz_lp * 0.70f + wn * 0.30f) * (0.45f + 0.85f * excit01);
            float roar = fl_fauna_tanhf((0.62f * glot + 0.52f * ode_fold + (0.42f + 0.35f * tension01) * sub1 + (0.24f + 0.28f * spread01) * sub2 + 0.40f * turb) * (1.20f + 0.95f * excit01));
            src = roar * env_g + breath * 0.40f;
            break;
        }
        case FL_FNA_SP_BELLOW: {
            /* Resonant thoracic-horn brass-like vocal fold + slow breathing swell */
            float b1 = flm_sin_turns(vs->ph + (0.35f + 0.75f * excit01) * flm_sin_turns(vs->ph));
            float b2 = flm_sin_turns(vs->ph * 2.0f + 0.25f * tension01 * b1);
            float b3 = flm_sin_turns(vs->ph2);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * det_ratio);
            float horn = fl_fauna_tanhf((0.78f * b1 + 0.38f * b2 + 0.34f * spread01 * b3) * (1.15f + 1.05f * tension01));
            src = horn * env_g + breath * 0.24f;
            break;
        }
        case FL_FNA_SP_BOVINE_MOO: {
            /* Warm Rosenberg/LF glottal source feeding bilabial MM -> oral OOO tract */
            float p0 = vs->ph;
            float te = 0.62f - 0.16f * excit01;
            float glot = (p0 < te) ? flm_sin_turns(p0 * (0.5f / te)) : -0.22f * flm_expf(-(p0 - te) * 9.0f);
            float ch2 = flm_sin_turns(vs->ph2);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * det_ratio);
            float nasal_soft = 0.72f + 0.28f * vs->tract_open;
            float moo = fl_fauna_tanhf((glot * 1.12f + 0.30f * spread01 * ch2) * (1.05f + 0.65f * tension01));
            src = moo * nasal_soft * env_g + breath * 0.20f;
            break;
        }
        case FL_FNA_SP_CANID_BARK: {
            /* Explosive 18-28 ms turbulent plosive onset + chaotic f/2 low-HNR roughness + W-AU-F! jaw bark */
            float p0 = vs->ph;
            float te = 0.40f - 0.14f * excit01;
            float glot = (p0 < te) ? flm_sin_turns(p0 * (0.5f / te)) : -0.38f * flm_expf(-(p0 - te) * 11.0f);
            float f_half = flm_sin_turns(vs->ph2 + 0.38f * chaos_z);
            float snp = flm_sin_turns(vs->ph3 + 0.28f * tension01 * glot);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * 0.50f);
            vs->ph3 = fl_fauna_wrap01(vs->ph3 + dt_c * det_ratio);
            float plos = (play == FL_FNA_PLAY_BIOCALL)
                       ? (click_env * (wn * 0.68f + 0.28f * nz_lp))
                       : ((vs->note_t < 0.026f) ? ((1.0f - vs->note_t / 0.026f) * wn * 0.62f) : 0.0f);
            float bark = flm_tanh_adaa1((glot * 1.24f + (0.34f + 0.25f * chaos_drive) * f_half + 0.30f * spread01 * snp + 0.28f * chaos_drive * chaos_z) * (1.22f + 0.90f * tension01),
                                        &vs->adaa_src_x1, &vs->adaa_src_F1);
            src = (bark + plos) * env_g + breath * (0.12f + 0.88f * env_g) * 0.34f;
            break;
        }
        case FL_FNA_SP_BEE_BUZZ:
        case FL_FNA_SP_WASP: {
            /* Bi-phasic asymmetric wing-clap impulse train + wingbeat vortex turbulence + 3D fly-by */
            float duty = (sp == FL_FNA_SP_WASP) ? 0.16f : 0.24f;
            float clap1 = fl_fauna_wing_clap(vs->ph, duty);
            float clap2 = fl_fauna_wing_clap(vs->ph2, duty);
            float clap3 = fl_fauna_wing_clap(vs->ph3, duty);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * det_ratio);
            vs->ph3 = fl_fauna_wrap01(vs->ph3 + dt_c / det_ratio);
            float wb_env = 0.18f + 0.82f * flm_fabsf(clap1);
            float vortex = (wn - nz_lp) * wb_env * ((sp == FL_FNA_SP_WASP ? 0.36f : 0.28f) + 0.38f * excit01);
            float wing_sig = flm_tanh_adaa1((clap1 + spread01 * 0.38f * (clap2 + clap3)) * (0.95f + 0.65f * tension01) / (1.0f + 0.50f * spread01),
                                            &vs->adaa_src_x1, &vs->adaa_src_F1);
            float prox_amp = 0.35f + 0.65f * prox_lp;
            src = (wing_sig + vortex) * prox_amp * env_g;
            break;
        }
        case FL_FNA_SP_MACAW: {
            /* Harsh Psittaciformes broadband squawk: 55-85 Hz AM/FM roughness + 3-9 kHz turbulence */
            float bv3 = wn - bp_s2;
            float bv1 = a1_bp * bp_s1 + a2_bp * bv3;
            float bv2 = bp_s2 + a2_bp * bp_s1 + a3_bp * bv3;
            bp_s1 = 2.0f * bv1 - bp_s1;
            bp_s2 = 2.0f * bv2 - bp_s2;

            float rough = flm_sin_turns(vs->rattle_ph + 0.22f * chaos_z);
            float rough_am = 0.56f + 0.44f * rough;
            float dt_mc = dt_c * (1.0f + 0.085f * rough);
            float p0 = vs->ph;
            float te = 0.36f - 0.12f * excit01;
            float glot = (p0 < te) ? flm_sin_turns(p0 * (0.5f / te)) : -0.45f * flm_expf(-(p0 - te) * 10.0f);
            float sq_fm = flm_sin_turns(vs->ph + (0.55f + 0.85f * tension01) * flm_sin_turns(vs->ph * 2.0f + 0.20f * rough));
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_mc);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_mc * det_ratio);
            float turb_hi = (wn - nz_lp) * 0.45f + bv1 * 0.85f;
            float sqk = flm_tanh_adaa1((0.62f * glot + 0.58f * sq_fm + 0.30f * spread01 * flm_sin_turns(vs->ph2) + 0.32f * chaos_drive * chaos_z) * (1.30f + 0.70f * excit01),
                                       &vs->adaa_src_x1, &vs->adaa_src_F1);
            src = (sqk * rough_am + turb_hi * (0.45f + 0.45f * excit01)) * env_g + click_env * wn * 0.28f;
            break;
        }
        case FL_FNA_SP_WATERFOWL:
        case FL_FNA_SP_DUCK:
        case FL_FNA_SP_GOOSE: {
            /* Sharp nasal syrinx reed + beak/bill harmonic saturation + click articulation */
            float p0 = vs->ph;
            float te = 0.40f - 0.14f * excit01;
            float glot = (p0 < te) ? flm_sin_turns(p0 * (0.5f / te)) : -0.42f * flm_expf(-(p0 - te) * 9.5f);
            float reed = flm_sin_turns(vs->ph + (0.42f + 0.72f * tension01) * flm_sin_turns(vs->ph * 2.0f));
            float ch2 = flm_sin_turns(vs->ph2);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * det_ratio);
            float sqk = flm_tanh_adaa1((0.62f * glot + 0.58f * reed + 0.32f * spread01 * ch2 + 0.25f * chaos_drive * chaos_z) * (1.25f + 0.75f * excit01),
                                       &vs->adaa_src_x1, &vs->adaa_src_F1);
            float clk_p = click_env * (flm_sin_turns(vs->ph * 2.5f) + 0.4f * wn) * (0.35f + clk_ext);
            src = sqk * env_g + clk_p + breath * 0.25f;
            break;
        }
        case FL_FNA_SP_ROOSTER: {
            /* Sharp-closure asymmetric syrinx wave (te=0.24) + nasal reed bite + 28-40% tracheal breath + 32 Hz vibrato/tremolo */
            float vib32 = flm_sin_turns(vs->rattle_ph);
            float trem32 = (play == FL_FNA_PLAY_BIOCALL) ? (1.0f - 0.14f * trill_amt * (0.5f - 0.5f * vib32)) : (1.0f - 0.06f * vib32);
            float dt_r = dt_c * (1.0f + ((play == FL_FNA_PLAY_BIOCALL) ? (0.032f * trill_amt) : (0.015f * rate01)) * vib32);
            float p0 = vs->ph;
            const float te = 0.24f;
            float glot = (p0 < te) ? flm_sin_turns(p0 * (0.5f / te)) : -0.48f * flm_expf(-(p0 - te) * 12.5f);
            float reed = flm_sin_turns(vs->ph + (0.48f + 0.78f * tension01) * flm_sin_turns(vs->ph * 3.0f));
            float ch2 = flm_sin_turns(vs->ph2);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_r);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_r * det_ratio);
            float syrinx = flm_tanh_adaa1((0.72f * glot + 0.52f * reed + 0.28f * spread01 * ch2 + 0.20f * chaos_drive * chaos_z) * (1.25f + 0.70f * excit01),
                                          &vs->adaa_src_x1, &vs->adaa_src_F1);
            float tr_breath = (0.55f * (wn - nz_lp) + 0.45f * nz_lp) * (0.30f + 0.12f * excit01) * (0.55f + 0.45f * spec->breath_amt);
            float onset_clk = click_env * (0.50f * flm_sin_turns(vs->ph * 3.0f) + 0.35f * wn) * 0.24f;
            src = (syrinx * trem32 + tr_breath + onset_clk) * env_g;
            break;
        }
        case FL_FNA_SP_HEN: {
            /* Dry staccato cluck + 8 ms /b/-/k/ plosive burst + 35% subharmonic f/2 glottal roughness */
            float p0 = vs->ph;
            float te = 0.36f - 0.10f * excit01;
            float glot = (p0 < te) ? flm_sin_turns(p0 * (0.5f / te)) : -0.40f * flm_expf(-(p0 - te) * 10.5f);
            float sub_f2 = flm_sin_turns(vs->ph2 + 0.28f * chaos_z);
            float ch2 = flm_sin_turns(vs->ph3);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * 0.50f);
            vs->ph3 = fl_fauna_wrap01(vs->ph3 + dt_c * det_ratio);
            float cluck = flm_tanh_adaa1((0.78f * glot + 0.35f * sub_f2 + 0.28f * spread01 * ch2 + 0.22f * chaos_drive * chaos_z) * (1.22f + 0.72f * excit01),
                                         &vs->adaa_src_x1, &vs->adaa_src_F1);
            float plos = click_env * (0.65f * wn + 0.35f * (wn - nz_lp)) * (0.62f + 0.38f * excit01);
            src = (cluck + breath * 0.45f) * env_g + plos * (0.15f + 0.85f * env_g);
            break;
        }
        case FL_FNA_SP_HOWLER:
        case FL_FNA_SP_DRAGON:
        case FL_FNA_SP_GRIFFIN: {
            /* Subharmonic hyoid/cavern roar + chaos-modulated fold bifurcation */
            float p0 = vs->ph;
            float te = 0.54f - 0.18f * excit01;
            float glot = (p0 < te) ? flm_sin_turns(p0 * (0.5f / te)) : -0.36f * flm_expf(-(p0 - te) * 7.0f);
            float sub1 = flm_sin_turns(vs->ph2 + (0.40f + 0.45f * tension01) * glot);
            float sub2 = flm_sin_turns(vs->ph3 + 0.28f * chaos_z);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * (0.50f + 0.02f * spread01));
            vs->ph3 = fl_fauna_wrap01(vs->ph3 + dt_c * 0.3333f * det_ratio);
            float turb = (nz_lp * 0.60f + chaos_z * 0.40f) * (0.45f + 0.85f * excit01);
            float roar = fl_fauna_tanhf((0.80f * glot + (0.48f + 0.40f * tension01) * sub1 + (0.30f + 0.30f * spread01) * sub2 + 0.45f * chaos_drive * turb) * (1.25f + 0.95f * excit01));
            src = roar * env_g + breath * 0.38f + click_env * wn * 0.18f;
            break;
        }
        case FL_FNA_SP_SIREN: {
            /* Lush dual-syrinx harmonic vocal + liquid chorus spread */
            float fm_i = 0.18f + 0.38f * tension01;
            float v1 = flm_sin_turns(vs->ph + fm_i * flm_sin_turns(vs->ph * 2.0f)) + 0.32f * flm_sin_turns(vs->ph * 3.0f);
            float v2 = flm_sin_turns(vs->ph2 + 0.22f * flm_sin_turns(vs->ph2));
            float v3 = flm_sin_turns(vs->ph3);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * det_ratio);
            vs->ph3 = fl_fauna_wrap01(vs->ph3 + dt_c / det_ratio);
            float vocal = flm_tanh_adaa1((v1 * (1.0f - 0.25f * spread01) + spread01 * 0.45f * (v2 + v3)) * (0.85f + 0.45f * excit01),
                                         &vs->adaa_src_x1, &vs->adaa_src_F1);
            src = vocal * env_g + breath * 0.30f;
            break;
        }
        case FL_FNA_SP_PHOENIX: {
            /* True Mindlin/Laje Hopf avian syrinx raptor/swan cry + 30-38 Hz micro-trill + fiery wing crackle */
            float rat_s = flm_sin_turns(vs->rattle_ph);
            float mu = -0.01f + (0.34f + 1.05f * excit01) * env_g;
            float omega = FLM_TAU * dt_c * (1.0f + 0.042f * rat_s);
            if (omega > 1.45f) omega = 1.45f;
            float h = omega * 0.25f;
            uint32_t s;
            for (s = 0u; s < 4u; s++) {
                float r2 = x * x + y * y;
                float x_new = x + h * y;
                float dy = -x_new + (mu - r2) * y + breath * 0.22f;
                y = fl_fauna_clampf(y + h * dy, -3.5f, 3.5f);
                x = fl_fauna_clampf(x_new, -3.5f, 3.5f);
            }
            float r2_out = x * x + y * y;
            float p_s = flm_tanh_adaa1((x + 0.28f * tension01 * (x * x - 0.5f * r2_out) + 0.32f * tension01 * x * x * x) * 0.80f,
                                       &vs->adaa_src_x1, &vs->adaa_src_F1);
            if (spread01 > 0.02f) {
                float omega2 = omega * det_ratio;
                if (omega2 > 1.45f) omega2 = 1.45f;
                float h2 = omega2 * 0.25f;
                for (s = 0u; s < 4u; s++) {
                    float r2_2 = x2 * x2 + y2 * y2;
                    float x_new = x2 + h2 * y2;
                    float dy = -x_new + (mu - r2_2) * y2;
                    y2 = fl_fauna_clampf(y2 + h2 * dy, -3.5f, 3.5f);
                    x2 = fl_fauna_clampf(x_new, -3.5f, 3.5f);
                }
                p_s = p_s * (1.0f - 0.32f * spread01) + fl_fauna_tanhf(x2 * 0.78f) * (0.48f * spread01);
            }
            float bv3 = wn - bp_s2;
            float bv1 = a1_bp * bp_s1 + a2_bp * bv3;
            float bv2 = bp_s2 + a2_bp * bp_s1 + a3_bp * bv3;
            bp_s1 = 2.0f * bv1 - bp_s1;
            bp_s2 = 2.0f * bv2 - bp_s2;
            float crackle = click_env * (wn * 0.55f + 0.45f * bv1) * (0.35f + 0.45f * excit01) + bv1 * 0.28f * env_g;
            src = p_s * 0.78f * (0.90f + 0.10f * rat_s) + crackle + breath * 0.24f;
            break;
        }
        case FL_FNA_SP_DOLPHIN: {
            /* Concurrent dual phonic-lip (MLDB) cetacean: whistle + accelerating terminal foraging buzz */
            float buzz_hz = 18.0f + 190.0f * rate01 * rate01;
            vs->ipi_ph = fl_fauna_wrap01(vs->ipi_ph + buzz_hz * (1.0f / fs));
            float buzz_clk = (vs->ipi_ph < 0.06f) ? flm_expf(-vs->ipi_ph * 85.0f) : 0.0f;
            float w1 = flm_sin_turns(vs->ph + (0.16f + 0.42f * tension01) * flm_sin_turns(vs->ph * 2.0f));
            float w2 = flm_sin_turns(vs->ph2);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * det_ratio);
            float click_p = (click_env + 0.65f * buzz_clk) * (0.65f * flm_sin_turns(vs->ph * 4.0f) + 0.50f * wn) * (0.40f + 0.55f * excit01);
            float whistle = (w1 * (1.0f - 0.28f * spread01) + w2 * 0.42f * spread01) * env_g;
            src = whistle * 0.72f + click_p * 0.68f + breath * 0.16f;
            break;
        }
        case FL_FNA_SP_WHALE:
        case FL_FNA_SP_KRAKEN: {
            /* Giant abyssal fold + sperm-whale multi-pulse IPI coda (4 decaying reflections @ ~4 ms) */
            float p0 = vs->ph;
            float te = 0.58f - 0.14f * excit01;
            float glot = (p0 < te) ? flm_sin_turns(p0 * (0.5f / te)) : -0.28f * flm_expf(-(p0 - te) * 8.0f);
            float sub = flm_sin_turns(vs->ph2);
            float ch2 = flm_sin_turns(vs->ph3);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * 0.50f);
            vs->ph3 = fl_fauna_wrap01(vs->ph3 + dt_c * det_ratio);
            vs->ipi_ph = fl_fauna_wrap01(vs->ipi_ph + (1.6f + 2.8f * rate01) * (1.0f / fs));
            float ipi_sig = 0.0f;
            if (sp == FL_FNA_SP_WHALE && spread01 > 0.30f) {
                float t_ipi = vs->ipi_ph * 40.0f; /* 0..40 normalized 4 ms windows */
                uint32_t k_p = (uint32_t)t_ipi;
                if (k_p < 4u) {
                    float f_p = t_ipi - (float)k_p;
                    float dec = (k_p == 0u) ? 1.0f : (k_p == 1u ? 0.62f : (k_p == 2u ? 0.36f : 0.20f));
                    ipi_sig = flm_expf(-f_p * 12.0f) * dec * (0.55f * wn + 0.45f * flm_sin_turns(vs->ph * 6.0f)) * 0.55f;
                }
            }
            float body = fl_fauna_tanhf((0.96f * glot + (0.30f + 0.42f * chaos_drive) * sub + 0.36f * spread01 * ch2 + 0.25f * chaos_drive * chaos_z) * (1.15f + 0.78f * tension01));
            float clk_p = click_env * (0.5f * flm_sin_turns(vs->ph * 3.0f) + 0.5f * wn) * (sp == FL_FNA_SP_KRAKEN ? 0.55f : 0.30f);
            src = body * (sp == FL_FNA_SP_WHALE ? 1.18f : 0.88f) * env_g + clk_p + ipi_sig + breath * 0.26f;
            break;
        }
        case FL_FNA_SP_PRIMATE:
        case FL_FNA_SP_BANSHEE:
        case FL_FNA_SP_QUETZAL:
        case FL_FNA_SP_CHIMP:
        case FL_FNA_SP_GIBBON:
        case FL_FNA_SP_TITI:
        case FL_FNA_SP_AMARU: {
            /* Expressive vocal-fold / syrinx oscillator with chaos, subharmonics & click-rattle */
            float p0 = vs->ph;
            float te = (sp == FL_FNA_SP_GIBBON) ? 0.56f : (0.50f - 0.16f * excit01);
            float glot = (p0 < te) ? flm_sin_turns(p0 * (0.5f / te)) : -0.32f * flm_expf(-(p0 - te) * 8.5f);
            float h2 = flm_sin_turns(vs->ph2 + (sp == FL_FNA_SP_GIBBON ? 0.08f : (0.25f + 0.50f * tension01)) * glot);
            float h3 = flm_sin_turns(vs->ph3);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * det_ratio);
            vs->ph3 = fl_fauna_wrap01(vs->ph3 + dt_c * (sp == FL_FNA_SP_QUETZAL || sp == FL_FNA_SP_AMARU ? 1.5f : 0.5f));
            float raw = flm_tanh_adaa1((0.84f * glot + 0.42f * spread01 * h2 + (0.26f * tension01 + subh_mix) * h3 + 0.30f * chaos_drive * chaos_z) * (1.12f + 0.75f * excit01),
                                       &vs->adaa_src_x1, &vs->adaa_src_F1);
            float clk_p = (sp == FL_FNA_SP_QUETZAL || sp == FL_FNA_SP_AMARU || clk_ext > 0.05f)
                        ? (click_env * (0.5f * flm_sin_turns(vs->ph * 3.0f) + 0.5f * wn) * (0.42f + clk_ext)) : 0.0f;
            src = raw * env_g + clk_p + breath * 0.34f;
            break;
        }
        case FL_FNA_SP_TOUCAN: {
            /* Ramphastos low dry pulsed croak/rattle: 20-26 Hz AM + woody beak-clack impulse */
            float rat = 0.28f + 0.72f * (0.5f + 0.5f * flm_sin_turns(vs->rattle_ph));
            float p0 = vs->ph;
            float te = 0.34f - 0.10f * excit01;
            float glot = (p0 < te) ? flm_sin_turns(p0 * (0.5f / te)) : -0.35f * flm_expf(-(p0 - te) * 11.0f);
            float dry = flm_sin_turns(vs->ph + (0.22f + 0.38f * tension01) * flm_sin_turns(vs->ph * 2.0f));
            float ch2 = flm_sin_turns(vs->ph2);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * det_ratio);
            float croak = flm_tanh_adaa1((0.68f * glot + 0.46f * dry + 0.26f * spread01 * ch2) * (1.15f + 0.65f * excit01),
                                         &vs->adaa_src_x1, &vs->adaa_src_F1);
            float clack = click_env * (0.70f * flm_sin_turns(vs->ph * 3.5f) + 0.35f * wn) * 0.58f;
            src = croak * rat * env_g + clack + breath * 0.22f;
            break;
        }
        case FL_FNA_SP_DOG_SMALL:
        case FL_FNA_SP_COYOTE: {
            /* Agile crisp terrier / coyote glottal-plosive snout voice */
            float p0 = vs->ph;
            float te = (sp == FL_FNA_SP_DOG_SMALL) ? (0.38f - 0.12f * excit01) : (0.44f - 0.14f * excit01);
            float glot = (p0 < te) ? flm_sin_turns(p0 * (0.5f / te)) : -0.34f * flm_expf(-(p0 - te) * 10.5f);
            float h2 = flm_sin_turns(vs->ph2 + (0.22f + 0.38f * tension01) * glot);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * det_ratio);
            float plos = (play == FL_FNA_PLAY_BIOCALL) ? (click_env * wn * 0.44f) : ((vs->note_t < 0.025f) ? ((1.0f - vs->note_t / 0.025f) * wn * 0.40f) : 0.0f);
            float voice_d = flm_tanh_adaa1((glot * 1.22f + 0.34f * spread01 * h2 + 0.20f * chaos_drive * chaos_z) * (1.15f + 0.75f * tension01),
                                           &vs->adaa_src_x1, &vs->adaa_src_F1);
            src = (voice_d + plos) * env_g + breath * (0.12f + 0.88f * env_g) * 0.24f;
            break;
        }
        case FL_FNA_SP_SIREN_VOX: {
            /* Clean Rosenberg/LF glottal derivative source with soft -12 dB/oct rolloff */
            float p0 = vs->ph;
            float te = 0.58f - 0.08f * excit01;
            float glot = (p0 < te) ? (0.5f * (1.0f - flm_cosf(FLM_TAU * (p0 / te))))
                                   : (-0.22f * flm_expf(-(p0 - te) * 11.0f));
            float ch2 = flm_sin_turns(vs->ph2);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * det_ratio);
            float raw_v = (glot * 0.88f + 0.24f * spread01 * ch2) * (0.85f + 0.25f * excit01);
            /* Soft 2-pole -12 dB/oct pre-tract glottal rolloff */
            bp_s1 += 0.38f * (raw_v - bp_s1);
            bp_s2 += 0.38f * (bp_s1 - bp_s2);
            src = bp_s2 * env_g + breath * 0.10f;
            break;
        }
        case FL_FNA_SP_LEVIATHAN: {
            /* Colossal abyssal giant roar: heavy f/2 & f/3 infrasonic fold bifurcation + deep turbulence, ZERO clicks */
            float p0 = vs->ph;
            float te = 0.58f - 0.14f * excit01;
            float glot = (p0 < te) ? flm_sin_turns(p0 * (0.5f / te)) : -0.34f * flm_expf(-(p0 - te) * 7.0f);
            float sub2 = flm_sin_turns(vs->ph2 + 0.35f * tension01 * glot);
            float sub3 = flm_sin_turns(vs->ph3 + 0.25f * chaos_z);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * 0.50f);
            vs->ph3 = fl_fauna_wrap01(vs->ph3 + dt_c * 0.333333f);
            float turb = (nz_lp * 0.75f + chaos_z * 0.25f) * (0.35f + 0.55f * excit01);
            float roar = fl_fauna_tanhf((0.92f * glot + (0.64f + 0.30f * tension01) * sub2 + (0.50f + 0.25f * spread01) * sub3 + 0.26f * turb) * (1.22f + 0.85f * excit01));
            src = roar * env_g + breath * (0.10f + 0.90f * env_g) * 0.18f;
            break;
        }
        case FL_FNA_SP_EAGLE: {
            /* Piercing Aquila Mindlin/Laje Hopf syrinx + 32 Hz raptor scream modulation */
            float scr = flm_sin_turns(vs->rattle_ph);
            float mu = -0.01f + (0.34f + 1.05f * excit01) * env_g;
            float omega = FLM_TAU * dt_c * (1.0f + 0.048f * scr);
            if (omega > 1.45f) omega = 1.45f;
            float h = omega * 0.25f;
            uint32_t s;
            for (s = 0u; s < 4u; s++) {
                float r2 = x * x + y * y;
                float x_new = x + h * y;
                float dy = -x_new + (mu - r2) * y + breath * 0.20f;
                y = fl_fauna_clampf(y + h * dy, -3.5f, 3.5f);
                x = fl_fauna_clampf(x_new, -3.5f, 3.5f);
            }
            float r2_out = x * x + y * y;
            float p_s = flm_tanh_adaa1((x + 0.32f * tension01 * (x * x - 0.5f * r2_out) + 0.34f * tension01 * x * x * x) * 0.80f,
                                       &vs->adaa_src_x1, &vs->adaa_src_F1);
            if (spread01 > 0.02f) {
                float omega2 = omega * det_ratio;
                if (omega2 > 1.45f) omega2 = 1.45f;
                float h2 = omega2 * 0.25f;
                for (s = 0u; s < 4u; s++) {
                    float r2_2 = x2 * x2 + y2 * y2;
                    float x_new = x2 + h2 * y2;
                    float dy = -x_new + (mu - r2_2) * y2;
                    y2 = fl_fauna_clampf(y2 + h2 * dy, -3.5f, 3.5f);
                    x2 = fl_fauna_clampf(x_new, -3.5f, 3.5f);
                }
                p_s = p_s * (1.0f - 0.30f * spread01) + fl_fauna_tanhf(x2 * 0.78f) * (0.45f * spread01);
            }
            src = p_s * 0.78f * (0.86f + 0.14f * scr) + breath * 0.26f;
            break;
        }
        case FL_FNA_SP_ELEPHANT: {
            /* Brassy lip-reed trunk trumpet + 26 Hz chest rumble */
            float p0 = vs->ph;
            float reed = (p0 < 0.26f) ? (1.0f - 2.0f * (p0 / 0.26f)) : (-1.0f + 2.0f * ((p0 - 0.26f) / 0.74f));
            float brs = flm_sin_turns(vs->ph + (0.45f + 0.85f * tension01) * flm_sin_turns(vs->ph));
            float rumble = flm_sin_turns(vs->rattle_ph) * 0.35f * flm_sin_turns(vs->ph2);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * 0.50f);
            float trmp = flm_tanh_adaa1((0.55f * reed + 0.65f * brs + 0.42f * rumble + 0.25f * spread01 * flm_sin_turns(vs->ph * det_ratio)) * (1.18f + 0.82f * excit01),
                                        &vs->adaa_src_x1, &vs->adaa_src_F1);
            src = trmp * env_g + breath * 0.30f;
            break;
        }
        case FL_FNA_SP_SERPENT: {
            /* Broadband sibilant 4-7 kHz hiss + 68 Hz keratin tail-rattle bursts */
            float bv3 = wn - bp_s2;
            float bv1 = a1_bp * bp_s1 + a2_bp * bv3;
            float bv2 = bp_s2 + a2_bp * bp_s1 + a3_bp * bv3;
            bp_s1 = 2.0f * bv1 - bp_s1;
            bp_s2 = 2.0f * bv2 - bp_s2;

            float tone = flm_sin_turns(vs->ph + 0.25f * tension01 * flm_sin_turns(vs->ph * 2.0f));
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            float hiss = bv1 * (1.35f + 0.85f * excit01) * (0.45f + 0.55f * vs->tract_open);
            float rattle = click_env * (0.72f * wn + 0.35f * flm_sin_turns(vs->ph * 5.0f)) * (0.65f + 0.35f * excit01);
            float core = (play == FL_FNA_PLAY_TUNED) ? (0.42f * tone) : (0.16f * tone);
            src = (hiss + core) * env_g + rattle * 0.82f;
            break;
        }
        case FL_FNA_SP_ELDRITCH:
        default: {
            /* Cosmic Horror entity: 28-55 Hz geological sub-bass, irrational FM/RM (1:sqrt(2), 1:2.7320508), hydro-chitin & static air */
            float swell = 0.42f + 0.58f * (0.5f - 0.5f * flm_cosf(FLM_TAU * vs->rattle_ph));
            float irr_fm = flm_sin_turns(vs->ph + (0.48f + 0.72f * tension01) * flm_sin_turns(vs->ph2));
            float irr_rm = flm_sin_turns(vs->ph) * flm_sin_turns(vs->ph3);
            float sub_geo = flm_sin_turns(vs->ph * 0.5f + 0.18f * chaos_z);
            vs->ph  = fl_fauna_wrap01(vs->ph + dt_c);
            vs->ph2 = fl_fauna_wrap01(vs->ph2 + dt_c * 1.41421356f);
            vs->ph3 = fl_fauna_wrap01(vs->ph3 + dt_c * 2.7320508f);
            float abyss = fl_fauna_tanhf((0.88f * sub_geo + 0.58f * irr_fm + 0.48f * irr_rm + 0.30f * chaos_drive * chaos_z) * (1.25f + 0.85f * excit01));
            float hydro_clk = click_env * (0.58f * flm_sin_turns(click_env * 6.5f) + 0.46f * wn) * (0.40f + 0.45f * excit01);
            float static_air = (wn - nz_lp) * (0.10f + 0.12f * excit01);
            src = abyss * swell * env_g + hydro_clk + static_air + breath * 0.28f;
            break;
        }
        }
        if (subh_mix > 0.02f && sp < FL_FNA_SP_CHIMP && sp != FL_FNA_SP_AMARU
            && sp != FL_FNA_SP_BEE_BUZZ && sp != FL_FNA_SP_ROOSTER && sp != FL_FNA_SP_HEN
            && sp != FL_FNA_SP_SIREN_VOX && sp != FL_FNA_SP_LEVIATHAN && sp != FL_FNA_SP_ELDRITCH) {
            src += subh_mix * 0.45f * flm_sin_turns(vs->ph3 + 0.15f * chaos_z) * env_g;
        }

        /* Tracheal acoustic waveguide reflection (4-point Catmull-Rom Cubic Hermite) */
        uint32_t r0 = (vs->tr_wp + FL_FAUNA_TRACHEA_MAX - tr_d0) % FL_FAUNA_TRACHEA_MAX;
        uint32_t rm1 = (r0 + 1u) % FL_FAUNA_TRACHEA_MAX;
        uint32_t r1 = (r0 + FL_FAUNA_TRACHEA_MAX - 1u) % FL_FAUNA_TRACHEA_MAX;
        uint32_t r2 = (r1 + FL_FAUNA_TRACHEA_MAX - 1u) % FL_FAUNA_TRACHEA_MAX;
        float d_rd = flm_hermite4(tr_frac, vs->tr_dl[rm1], vs->tr_dl[r0], vs->tr_dl[r1], vs->tr_dl[r2]);
        tr_lp = flm_flush(tr_lp * 0.42f + d_rd * 0.58f);
        float tr_sig = flm_flush(fl_fauna_tanhf(src + tr_refl * tr_lp));
        vs->tr_dl[vs->tr_wp] = tr_sig;
        vs->tr_wp++;
        if (vs->tr_wp >= FL_FAUNA_TRACHEA_MAX)
            vs->tr_wp = 0u;

        /* Triple Vocal-Tract ZDF Formant Resonators (F1 + F2 + F3) */
        float v3_1 = tr_sig - f1_s2;
        float v1_1 = a1_f1 * f1_s1 + a2_f1 * v3_1;
        float v2_1 = f1_s2 + a2_f1 * f1_s1 + a3_f1 * v3_1;
        f1_s1 = 2.0f * v1_1 - f1_s1;
        f1_s2 = 2.0f * v2_1 - f1_s2;

        float v3_2 = tr_sig - f2_s2;
        float v1_2 = a1_f2 * f2_s1 + a2_f2 * v3_2;
        float v2_2 = f2_s2 + a2_f2 * f2_s1 + a3_f2 * v3_2;
        f2_s1 = 2.0f * v1_2 - f2_s1;
        f2_s2 = 2.0f * v2_2 - f2_s2;

        float v3_3 = tr_sig - f3_s2;
        float v1_3 = a1_f3 * f3_s1 + a2_f3 * v3_3;
        float v2_3 = f3_s2 + a2_f3 * f3_s1 + a3_f3 * v3_3;
        f3_s1 = 2.0f * v1_3 - f3_s1;
        f3_s2 = 2.0f * v2_3 - f3_s2;

        float tract_mix = 0.25f + 0.65f * trachea01;
        float dry_w = (sp == FL_FNA_SP_WASP) ? (1.0f - 0.80f * tract_mix) : (1.0f - 0.35f * tract_mix);
        float f1_w = (sp == FL_FNA_SP_WASP) ? 0.24f : 0.58f;
        float f2_w = (sp == FL_FNA_SP_BOVINE_MOO) ? (0.12f + 0.32f * vs->tract_open)
                   : (sp == FL_FNA_SP_SERPENT)    ? 0.48f
                   : (sp == FL_FNA_SP_WASP)       ? 0.85f
                                                  : 0.40f;
        float f3_w = (sp == FL_FNA_SP_SIREN_VOX)  ? 0.32f
                   : (sp == FL_FNA_SP_SERPENT)    ? 0.42f
                   : (sp == FL_FNA_SP_WASP)       ? 0.62f
                   : (sp == FL_FNA_SP_LEVIATHAN)  ? 0.08f
                   : (sp == FL_FNA_SP_TOUCAN)     ? 0.10f
                   : (sp >= FL_FNA_SP_MACAW)      ? 0.24f
                                                  : 0.14f;
        float formed = tr_sig * dry_w + (v1_1 * f1_w + v1_2 * f2_w + v1_3 * f3_w) * tract_mix;

        /* Output brightness / damping ZDF SVF */
        float lv3 = formed - lp_s2;
        float lv1 = a1_lp * lp_s1 + a2_lp * lv3;
        float lv2 = lp_s2 + a2_lp * lp_s1 + a3_lp * lv3;
        lp_s1 = 2.0f * lv1 - lp_s1;
        lp_s2 = 2.0f * lv2 - lp_s2;

        float fout = (in->ftype == 1) ? lv1 : (in->ftype == 2 ? (formed - k_lp * lv1 - lv2) : lv2);
        if (sp == FL_FNA_SP_TOUCAN) {
            lpf_st += 0.36f * (fout - lpf_st);
            fout = lpf_st;
        } else if (sp == FL_FNA_SP_LEVIATHAN) {
            lpf_st += 0.10f * (fout - lpf_st);
            fout = 0.88f * lpf_st + 0.12f * fout;
        } else if (sp == FL_FNA_SP_BEE_BUZZ || sp == FL_FNA_SP_WASP) {
            lpf_st += a_prox * (fout - lpf_st);
            fout = lpf_st;
        }

        /* DC blocker + smooth bioacoustic limiter */
        float dc = fout - dc_x + 0.9965f * dc_y;
        dc_x = fout;
        dc_y = dc;

        out_y[i]   = flm_tanh_adaa1(dc * (spec->out_gain * 1.38f), &vs->adaa_out_x1, &vs->adaa_out_F1) * fade_f;
        out_pan[i] = side_gain * flm_sin_turns(vs->dop_ph);
        if (fade_df > 0.0f) {
            fade_f += fade_df;
            if (fade_f >= 1.0f) { fade_f = 1.0f; fade_df = 0.0f; }
        }
    }

    if (vs->fade_pos < vs->fade_len) {
        uint32_t np_pos = (uint32_t)vs->fade_pos + n;
        vs->fade_pos = (np_pos > vs->fade_len) ? vs->fade_len : (uint16_t)np_pos;
    }

    vs->x = fl_fauna_flushf(x);
    vs->y = fl_fauna_flushf(y);
    vs->x2 = fl_fauna_flushf(x2);
    vs->y2 = fl_fauna_flushf(y2);
    vs->f1_s1 = fl_fauna_flushf(f1_s1);
    vs->f1_s2 = fl_fauna_flushf(f1_s2);
    vs->f2_s1 = fl_fauna_flushf(f2_s1);
    vs->f2_s2 = fl_fauna_flushf(f2_s2);
    vs->f3_s1 = fl_fauna_flushf(f3_s1);
    vs->f3_s2 = fl_fauna_flushf(f3_s2);
    vs->bp_s1 = fl_fauna_flushf(bp_s1);
    vs->bp_s2 = fl_fauna_flushf(bp_s2);
    vs->lp_s1 = fl_fauna_flushf(lp_s1);
    vs->lp_s2 = fl_fauna_flushf(lp_s2);
    vs->tr_lp = fl_fauna_flushf(tr_lp);
    vs->dc_x  = fl_fauna_flushf(dc_x);
    vs->dc_y  = fl_fauna_flushf(dc_y);
    vs->nz_lp = fl_fauna_flushf(nz_lp);
    vs->env_g = fl_fauna_flushf(vs->env_g);
    vs->env_p = fl_fauna_flushf(vs->env_p);
    vs->tract_open = fl_fauna_flushf(vs->tract_open);
    vs->click_env = fl_fauna_flushf(click_env);
    vs->chaos_z = fl_fauna_flushf(chaos_z);
    vs->click_ph = fl_fauna_flushf(vs->click_ph);
    vs->rattle_ph = fl_fauna_flushf(vs->rattle_ph);
    vs->lpf_st = fl_fauna_flushf(lpf_st);
    vs->dop_ph2 = fl_fauna_flushf(vs->dop_ph2);
    vs->prox_lp = fl_fauna_flushf(prox_lp);
    vs->prox_prev = fl_fauna_flushf(prox_prev);
    vs->traj_drift = fl_fauna_flushf(traj_drift);
    vs->m1_x = fl_fauna_flushf(vs->m1_x);
    vs->m1_v = fl_fauna_flushf(vs->m1_v);
    vs->m2_x = fl_fauna_flushf(vs->m2_x);
    vs->m2_v = fl_fauna_flushf(vs->m2_v);
    vs->sac_y = fl_fauna_flushf(vs->sac_y);
    vs->sac_v = fl_fauna_flushf(vs->sac_v);
    vs->ipi_ph = fl_fauna_flushf(vs->ipi_ph);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_FAUNA_KERNEL_H */
