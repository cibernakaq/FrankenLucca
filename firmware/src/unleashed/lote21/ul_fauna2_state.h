/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Contributors */
/* FAUNA v2 Deep Bio-Lab Track State + ED_CRV Op 93 Remote Control
 * Companion modulation, dual-species bio-morphing, vocal-fry subharmonics,
 * chaos bifurcation, breath/fire turbulence, and click/rattle sculpting. */
#ifndef UNLEASHED_UL_FAUNA2_STATE_H
#define UNLEASHED_UL_FAUNA2_STATE_H

#include <stdint.h>
#include <string.h>

#ifndef FNA2_MAX_SP
#define FNA2_MAX_SP 47u
#endif

typedef struct {
    uint8_t active;        /* 0 = classic v1 defaults, 1 = Bio-Lab overrides active */
    uint8_t species_b;     /* 0..46: Secondary species for continuous bio-morph */
    uint8_t hybrid_morph;  /* 0..127: 0 = 100% Species A, 127 = 100% Species B */
    uint8_t subharm;       /* 0..127: Sub-octave / f/3 vocal-fry bifurcation */
    uint8_t chaos;         /* 0..127: Subglottal Duffing/logistic roughness */
    uint8_t breath_fire;   /* 0..127: Broadband turbulence / breath / fire */
    uint8_t click_rattle;  /* 0..127: Biological click / scale-rattle transient */
    uint8_t phrase_shape;  /* 0..127: Call phrase swing / contour contrast */
    uint8_t tract_size;    /* 0..127: 64 = 1.0x vocal-tract & tracheal scale */
    uint8_t formant_q;     /* 0..127: 64 = neutral SVF Q factor */
    uint8_t stereo_w;      /* 0..127: Stereo doppler / binaural dispersion */
} ul_fna2_cfg_t;

static ul_fna2_cfg_t ul_fna2_cfg[NTRK] __attribute__((section(".pool")));

static void fna2_reset_defaults(uint32_t ti)
{
    ul_fna2_cfg_t *c = &ul_fna2_cfg[ti % NTRK];
    c->active       = 0u;
    c->species_b    = 0u;
    c->hybrid_morph = 0u;
    c->subharm      = 12u;
    c->chaos        = 16u;
    c->breath_fire  = 24u;
    c->click_rattle = 20u;
    c->phrase_shape = 64u;
    c->tract_size   = 64u;
    c->formant_q    = 64u;
    c->stereo_w     = 36u;
}

static void fna2_apply_preset(uint32_t ti, uint32_t pi)
{
    ul_fna2_cfg_t *c = &ul_fna2_cfg[ti % NTRK];
    fna2_reset_defaults(ti);

    switch (pi) {
    case 46u: /* CHIMPANCE */
        c->active = 1u; c->species_b = 17u; c->hybrid_morph = 26u;
        c->subharm = 34u; c->chaos = 62u; c->breath_fire = 36u; c->click_rattle = 28u;
        c->phrase_shape = 86u; c->tract_size = 58u; c->formant_q = 78u; c->stereo_w = 40u;
        break;
    case 48u: /* GIBON */
        c->active = 1u; c->species_b = 8u; c->hybrid_morph = 18u;
        c->subharm = 4u; c->chaos = 8u; c->breath_fire = 22u; c->click_rattle = 6u;
        c->phrase_shape = 96u; c->tract_size = 52u; c->formant_q = 86u; c->stereo_w = 48u;
        break;
    case 49u: /* TITI MONO */
        c->active = 1u; c->species_b = 0u; c->hybrid_morph = 20u;
        c->subharm = 6u; c->chaos = 18u; c->breath_fire = 16u; c->click_rattle = 42u;
        c->phrase_shape = 92u; c->tract_size = 42u; c->formant_q = 82u; c->stereo_w = 44u;
        break;
    case 50u: /* PATO */
        c->active = 1u; c->species_b = 14u; c->hybrid_morph = 14u;
        c->subharm = 18u; c->chaos = 32u; c->breath_fire = 24u; c->click_rattle = 36u;
        c->phrase_shape = 84u; c->tract_size = 66u; c->formant_q = 92u; c->stereo_w = 32u;
        break;
    case 51u: /* GANSO OCA */
        c->active = 1u; c->species_b = 12u; c->hybrid_morph = 22u;
        c->subharm = 26u; c->chaos = 38u; c->breath_fire = 30u; c->click_rattle = 28u;
        c->phrase_shape = 88u; c->tract_size = 76u; c->formant_q = 88u; c->stereo_w = 42u;
        break;
    case 52u: /* GALLO (Pure 4-syllable syrinx crow with clean silent gaps + high-Q nasal formants) */
        c->active = 1u; c->species_b = 28u; c->hybrid_morph = 0u;
        c->subharm = 8u; c->chaos = 22u; c->breath_fire = 44u; c->click_rattle = 12u;
        c->phrase_shape = 56u; c->tract_size = 62u; c->formant_q = 96u; c->stereo_w = 36u;
        break;
    case 53u: /* GALLINA (Pure staccato cluck cadence with silent gaps + f/2 glottal roughness) */
        c->active = 1u; c->species_b = 31u; c->hybrid_morph = 0u;
        c->subharm = 44u; c->chaos = 26u; c->breath_fire = 22u; c->click_rattle = 64u;
        c->phrase_shape = 58u; c->tract_size = 52u; c->formant_q = 88u; c->stereo_w = 30u;
        break;
    case 56u: /* PERRO GRANDE (Deep mastiff chest/snout tract scale) */
        c->active = 1u; c->species_b = 6u; c->hybrid_morph = 14u;
        c->subharm = 48u; c->chaos = 46u; c->breath_fire = 24u; c->click_rattle = 18u;
        c->phrase_shape = 78u; c->tract_size = 104u; c->formant_q = 72u; c->stereo_w = 34u;
        break;
    case 59u: /* MYTHOS:DRAGON */
        c->active = 1u; c->species_b = 11u; c->hybrid_morph = 36u;
        c->subharm = 92u; c->chaos = 94u; c->breath_fire = 104u; c->click_rattle = 42u;
        c->phrase_shape = 96u; c->tract_size = 98u; c->formant_q = 78u; c->stereo_w = 72u;
        break;
    case 60u: /* MYTHOS:KRAKEN */
        c->active = 1u; c->species_b = 20u; c->hybrid_morph = 40u;
        c->subharm = 106u; c->chaos = 74u; c->breath_fire = 56u; c->click_rattle = 78u;
        c->phrase_shape = 88u; c->tract_size = 114u; c->formant_q = 82u; c->stereo_w = 84u;
        break;
    case 61u: /* MYTHOS:GRIFO (Raptor screech <-> Lion chest roar) */
        c->active = 1u; c->species_b = 11u; c->hybrid_morph = 58u;
        c->subharm = 66u; c->chaos = 68u; c->breath_fire = 52u; c->click_rattle = 48u;
        c->phrase_shape = 104u; c->tract_size = 74u; c->formant_q = 88u; c->stereo_w = 64u;
        break;
    case 62u: /* MYTHOS:FENIX */
        c->active = 1u; c->species_b = 18u; c->hybrid_morph = 38u;
        c->subharm = 18u; c->chaos = 30u; c->breath_fire = 88u; c->click_rattle = 32u;
        c->phrase_shape = 94u; c->tract_size = 60u; c->formant_q = 90u; c->stereo_w = 78u;
        break;
    case 64u: /* MYTHOS:LEVIATAN (Abyssal giant roar, zero clicks) */
        c->active = 1u; c->species_b = 20u; c->hybrid_morph = 14u;
        c->subharm = 108u; c->chaos = 54u; c->breath_fire = 24u; c->click_rattle = 0u;
        c->phrase_shape = 90u; c->tract_size = 116u; c->formant_q = 82u; c->stereo_w = 82u;
        break;
    case 65u: /* MYTHOS:QUETZAL */
        c->active = 1u; c->species_b = 0u; c->hybrid_morph = 34u;
        c->subharm = 44u; c->chaos = 58u; c->breath_fire = 64u; c->click_rattle = 96u;
        c->phrase_shape = 90u; c->tract_size = 70u; c->formant_q = 84u; c->stereo_w = 68u;
        break;
    case 66u: /* MYTHOS:AMARU (Andean feathered serpent + condor + earth tremor) */
        c->active = 1u; c->species_b = 12u; c->hybrid_morph = 52u;
        c->subharm = 88u; c->chaos = 72u; c->breath_fire = 78u; c->click_rattle = 104u;
        c->phrase_shape = 98u; c->tract_size = 92u; c->formant_q = 86u; c->stereo_w = 80u;
        break;
    case 67u: /* SIREN SONG 2 (Pure human soprano lyric resonance) */
        c->active = 1u; c->species_b = 18u; c->hybrid_morph = 14u;
        c->subharm = 0u; c->chaos = 4u; c->breath_fire = 16u; c->click_rattle = 0u;
        c->phrase_shape = 70u; c->tract_size = 62u; c->formant_q = 78u; c->stereo_w = 72u;
        break;
    case 70u: /* HIENA (Cackling pack laughter + chaotic bark) */
        c->active = 1u; c->species_b = 39u; c->hybrid_morph = 42u;
        c->subharm = 18u; c->chaos = 64u; c->breath_fire = 36u; c->click_rattle = 44u;
        c->phrase_shape = 108u; c->tract_size = 54u; c->formant_q = 86u; c->stereo_w = 48u;
        break;
    case 71u: /* CIERVO BRAMA (Rutting stag chest horn) */
        c->active = 1u; c->species_b = 11u; c->hybrid_morph = 26u;
        c->subharm = 44u; c->chaos = 38u; c->breath_fire = 32u; c->click_rattle = 14u;
        c->phrase_shape = 86u; c->tract_size = 82u; c->formant_q = 80u; c->stereo_w = 56u;
        break;
    case 72u: /* BALLENA BELUGA (Melodic canary of the sea) */
        c->active = 1u; c->species_b = 20u; c->hybrid_morph = 38u;
        c->subharm = 10u; c->chaos = 14u; c->breath_fire = 22u; c->click_rattle = 58u;
        c->phrase_shape = 88u; c->tract_size = 68u; c->formant_q = 84u; c->stereo_w = 70u;
        break;
    case 74u: /* PUMA GRITO (Nocturnal mountain-lion scream) */
        c->active = 1u; c->species_b = 6u; c->hybrid_morph = 36u;
        c->subharm = 38u; c->chaos = 58u; c->breath_fire = 56u; c->click_rattle = 18u;
        c->phrase_shape = 94u; c->tract_size = 76u; c->formant_q = 82u; c->stereo_w = 58u;
        break;
    case 76u: /* MYTHOS:CERBERO (Three-headed hellhound roar) */
        c->active = 1u; c->species_b = 11u; c->hybrid_morph = 46u;
        c->subharm = 86u; c->chaos = 78u; c->breath_fire = 72u; c->click_rattle = 44u;
        c->phrase_shape = 96u; c->tract_size = 96u; c->formant_q = 84u; c->stereo_w = 78u;
        break;
    case 77u: /* MYTHOS:BASILISCO (Venomous serpent + crested syrinx) */
        c->active = 1u; c->species_b = 28u; c->hybrid_morph = 38u;
        c->subharm = 48u; c->chaos = 66u; c->breath_fire = 76u; c->click_rattle = 88u;
        c->phrase_shape = 92u; c->tract_size = 78u; c->formant_q = 86u; c->stereo_w = 74u;
        break;
    case 78u: /* MYTHOS:WENDIGO (Frost-bitten stag-wolf spectral howl) */
        c->active = 1u; c->species_b = 26u; c->hybrid_morph = 48u;
        c->subharm = 62u; c->chaos = 74u; c->breath_fire = 82u; c->click_rattle = 34u;
        c->phrase_shape = 98u; c->tract_size = 84u; c->formant_q = 88u; c->stereo_w = 82u;
        break;
    case 79u: /* MYTHOS:BEHEMOTH (Earth-shaking titanic trumpet) */
        c->active = 1u; c->species_b = 41u; c->hybrid_morph = 52u;
        c->subharm = 104u; c->chaos = 72u; c->breath_fire = 64u; c->click_rattle = 12u;
        c->phrase_shape = 90u; c->tract_size = 114u; c->formant_q = 78u; c->stereo_w = 74u;
        break;
    case 80u: /* MYTHOS:HIDRA (Multi-headed aquatic serpent-dragon) */
        c->active = 1u; c->species_b = 44u; c->hybrid_morph = 42u;
        c->subharm = 88u; c->chaos = 82u; c->breath_fire = 78u; c->click_rattle = 68u;
        c->phrase_shape = 94u; c->tract_size = 96u; c->formant_q = 84u; c->stereo_w = 92u;
        break;
    case 81u: /* MYTHOS:QUIMERA (Lion-goat-serpent triple hybrid) */
        c->active = 1u; c->species_b = 44u; c->hybrid_morph = 44u;
        c->subharm = 78u; c->chaos = 84u; c->breath_fire = 86u; c->click_rattle = 58u;
        c->phrase_shape = 98u; c->tract_size = 86u; c->formant_q = 86u; c->stereo_w = 72u;
        break;
    case 82u: /* MYTHOS:AVE TRUENO (Thunderbird storm raptor + solar wing) */
        c->active = 1u; c->species_b = 25u; c->hybrid_morph = 48u;
        c->subharm = 36u; c->chaos = 48u; c->breath_fire = 88u; c->click_rattle = 52u;
        c->phrase_shape = 96u; c->tract_size = 70u; c->formant_q = 88u; c->stereo_w = 88u;
        break;
    case 83u: /* COSMIC:CTHULHU (Geological sub-bass + abyssal hydro-chitin) */
        c->active = 1u; c->species_b = 41u; c->hybrid_morph = 32u;
        c->subharm = 108u; c->chaos = 82u; c->breath_fire = 68u; c->click_rattle = 74u;
        c->phrase_shape = 86u; c->tract_size = 118u; c->formant_q = 88u; c->stereo_w = 96u;
        break;
    case 84u: /* COSMIC:DAGON (Deep-one oceanic ritual drone) */
        c->active = 1u; c->species_b = 20u; c->hybrid_morph = 38u;
        c->subharm = 96u; c->chaos = 68u; c->breath_fire = 56u; c->click_rattle = 86u;
        c->phrase_shape = 92u; c->tract_size = 110u; c->formant_q = 84u; c->stereo_w = 88u;
        break;
    case 85u: /* COSMIC:TIAMAT (Primordial chaos sea-dragon) */
        c->active = 1u; c->species_b = 23u; c->hybrid_morph = 42u;
        c->subharm = 98u; c->chaos = 86u; c->breath_fire = 78u; c->click_rattle = 62u;
        c->phrase_shape = 94u; c->tract_size = 106u; c->formant_q = 86u; c->stereo_w = 92u;
        break;
    case 86u: /* LYREBIRD BIPHONIC */
        c->active = 1u; c->species_b = 16u; c->hybrid_morph = 22u;
        c->subharm = 4u; c->chaos = 16u; c->breath_fire = 18u; c->click_rattle = 38u;
        c->phrase_shape = 106u; c->tract_size = 54u; c->formant_q = 92u; c->stereo_w = 96u;
        break;
    case 87u: /* WHALE IPI CODA */
        c->active = 1u; c->species_b = 19u; c->hybrid_morph = 28u;
        c->subharm = 48u; c->chaos = 22u; c->breath_fire = 24u; c->click_rattle = 94u;
        c->phrase_shape = 88u; c->tract_size = 108u; c->formant_q = 82u; c->stereo_w = 88u;
        break;
    case 88u: /* TERMINAL BUZZ */
        c->active = 1u; c->species_b = 7u; c->hybrid_morph = 20u;
        c->subharm = 6u; c->chaos = 14u; c->breath_fire = 16u; c->click_rattle = 112u;
        c->phrase_shape = 96u; c->tract_size = 58u; c->formant_q = 90u; c->stereo_w = 72u;
        break;
    case 89u: /* CICADA MULTI-RIB */
        c->active = 1u; c->species_b = 2u; c->hybrid_morph = 18u;
        c->subharm = 8u; c->chaos = 24u; c->breath_fire = 20u; c->click_rattle = 88u;
        c->phrase_shape = 92u; c->tract_size = 46u; c->formant_q = 96u; c->stereo_w = 84u;
        break;
    case 90u: /* TWO-MASS ROAR */
        c->active = 1u; c->species_b = 6u; c->hybrid_morph = 26u;
        c->subharm = 86u; c->chaos = 92u; c->breath_fire = 56u; c->click_rattle = 16u;
        c->phrase_shape = 98u; c->tract_size = 96u; c->formant_q = 84u; c->stereo_w = 64u;
        break;
    case 91u: /* TUNGARA SAC CHUCK */
        c->active = 1u; c->species_b = 4u; c->hybrid_morph = 32u;
        c->subharm = 28u; c->chaos = 18u; c->breath_fire = 22u; c->click_rattle = 58u;
        c->phrase_shape = 104u; c->tract_size = 68u; c->formant_q = 94u; c->stereo_w = 48u;
        break;
    case 92u: /* GIBBON GREAT CALL */
        c->active = 1u; c->species_b = 8u; c->hybrid_morph = 24u;
        c->subharm = 4u; c->chaos = 10u; c->breath_fire = 20u; c->click_rattle = 8u;
        c->phrase_shape = 102u; c->tract_size = 52u; c->formant_q = 88u; c->stereo_w = 74u;
        break;
    case 93u: /* ALPINE MARMOT WHISTLE */
        c->active = 1u; c->species_b = 0u; c->hybrid_morph = 16u;
        c->subharm = 2u; c->chaos = 12u; c->breath_fire = 14u; c->click_rattle = 28u;
        c->phrase_shape = 94u; c->tract_size = 44u; c->formant_q = 94u; c->stereo_w = 60u;
        break;
    default:
        break;
    }
}

/* ED_CRV op 93: FAUNA v2 Bio-Lab Remote Inspection & Control
 *   subop 0: get track state   [93, 0, ti] -> emits 14 bytes
 *   subop 1: set single key    [93, 1, ti, key(0..10), val(0..127)]
 *   subop 2: set full struct   [93, 2, ti, active, sp_b, morph, subharm, chaos, breath, click, phrase, tract, fq, stereo] */
static int fauna_crv_handle(const uint8_t *a, uint32_t n, void (*emit_b)(uint8_t))
{
    if (!a || n < 2u || a[0] != 93u)
        return 0;
    uint32_t sub = a[1];
    uint32_t ti = (n >= 3u ? (uint32_t)a[2] : (uint32_t)song.sel) % NTRK;
    ul_fna2_cfg_t *c = &ul_fna2_cfg[ti];

    switch (sub) {
    case 0u:
        if (emit_b) {
            emit_b(93u);
            emit_b(0u);
            emit_b((uint8_t)(ti & 127u));
            emit_b((uint8_t)(c->active ? 1u : 0u));
            emit_b((uint8_t)(c->species_b % FNA2_MAX_SP));
            emit_b((uint8_t)(c->hybrid_morph & 127u));
            emit_b((uint8_t)(c->subharm & 127u));
            emit_b((uint8_t)(c->chaos & 127u));
            emit_b((uint8_t)(c->breath_fire & 127u));
            emit_b((uint8_t)(c->click_rattle & 127u));
            emit_b((uint8_t)(c->phrase_shape & 127u));
            emit_b((uint8_t)(c->tract_size & 127u));
            emit_b((uint8_t)(c->formant_q & 127u));
            emit_b((uint8_t)(c->stereo_w & 127u));
        }
        return 1;
    case 1u:
        if (n >= 5u) {
            uint8_t key = a[3];
            uint8_t val = (uint8_t)clamp((int32_t)a[4], 0, 127);
            if (key == 0u)      c->active       = val ? 1u : 0u;
            else if (key == 1u) { c->species_b  = (uint8_t)(val % FNA2_MAX_SP); c->active = 1u; }
            else if (key == 2u) { c->hybrid_morph = val; c->active = 1u; }
            else if (key == 3u) { c->subharm      = val; c->active = 1u; }
            else if (key == 4u) { c->chaos        = val; c->active = 1u; }
            else if (key == 5u) { c->breath_fire  = val; c->active = 1u; }
            else if (key == 6u) { c->click_rattle = val; c->active = 1u; }
            else if (key == 7u) { c->phrase_shape = val; c->active = 1u; }
            else if (key == 8u) { c->tract_size   = val; c->active = 1u; }
            else if (key == 9u) { c->formant_q    = val; c->active = 1u; }
            else if (key == 10u){ c->stereo_w     = val; c->active = 1u; }
            if (emit_b) {
                emit_b(93u);
                emit_b(1u);
                emit_b((uint8_t)(ti & 127u));
                emit_b((uint8_t)(key & 127u));
                emit_b(val);
                emit_b(0u);
            }
            return 1;
        }
        if (emit_b) { emit_b(93u); emit_b(1u); emit_b(1u); }
        return 1;
    case 2u:
        if (n >= 14u) {
            c->active       = a[3] ? 1u : 0u;
            c->species_b    = (uint8_t)(a[4] % FNA2_MAX_SP);
            c->hybrid_morph = (uint8_t)clamp((int32_t)a[5], 0, 127);
            c->subharm      = (uint8_t)clamp((int32_t)a[6], 0, 127);
            c->chaos        = (uint8_t)clamp((int32_t)a[7], 0, 127);
            c->breath_fire  = (uint8_t)clamp((int32_t)a[8], 0, 127);
            c->click_rattle = (uint8_t)clamp((int32_t)a[9], 0, 127);
            c->phrase_shape = (uint8_t)clamp((int32_t)a[10], 0, 127);
            c->tract_size   = (uint8_t)clamp((int32_t)a[11], 0, 127);
            c->formant_q    = (uint8_t)clamp((int32_t)a[12], 0, 127);
            c->stereo_w     = (uint8_t)clamp((int32_t)a[13], 0, 127);
            if (emit_b) { emit_b(93u); emit_b(2u); emit_b((uint8_t)(ti & 127u)); emit_b(0u); }
            return 1;
        }
        if (emit_b) { emit_b(93u); emit_b(2u); emit_b(1u); }
        return 1;
    default:
        return 0;
    }
}

#endif /* UNLEASHED_UL_FAUNA2_STATE_H */
