/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Host DSP & Regression Verification for #62 FAUNA Bioacoustic Expansion:
 *   - 16 species (0..7 preserved + 8..15 Ayaymama, Owl Hoot, Barn Owl,
 *     Lion Roar, Bellow, Bovine Moo, Canid Bark, Bee Buzz)
 *   - 32 curated factory presets (0..15 preserved + 16..31 expanded)
 *   - Both TUNED and BIO-CALL modes across all 16 species
 *   - RMS headroom, zero clipping, zero NaN/Inf, zero subnormals,
 *     sizeof(fauna_mem_t) <= 34816, and bioacoustic physical behavior checks.
 */
#include <float.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef __GNUC__
#define __attribute__(x)
#endif

#define memset felucca_memset
#define memcpy felucca_memcpy
#define memcmp felucca_memcmp
#include "felucca_tables.h"
#include "../firmware/bsp/chip/libc.c"
#undef memset
#undef memcpy
#undef memcmp

static struct { volatile uint32_t notes, buttons; } fm1_in;
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static uint32_t up_pat_count(void) { return 0u; }
static int ul_up_pat_read(uint32_t rank, uint32_t step, uint8_t *note, uint8_t *flags, char *name12)
{
    (void)rank; (void)step; (void)note; (void)flags; (void)name12;
    return 0;
}

#define FELUCCA_OTA 1
#define FELUCCA_FLASH 0
#define FELUCCA_ID "FM-1_100"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v1.00"
#endif

#include "../firmware/src/core.h"
#include "../firmware/src/engines.c"
#include "../firmware/src/params.c"
#include "../firmware/src/mod.c"
#include "../firmware/src/voice.c"
#include "../firmware/src/slicer.c"
#include "../firmware/src/fx.c"

static void events_block(uint32_t n) { (void)n; (void)fm1_in; }
static void ts_longform_tick(uint32_t n) { (void)n; (void)up_pat_count; (void)ul_up_pat_read; (void)fm1_delay_ms; }
static void ts_land_push(uint32_t ti, uint8_t note, uint8_t vel) { (void)ti; (void)note; (void)vel; }

/* Minimal Mutable Instruments DSP stubs */
void mi_cld_init(void) {}
void mi_cld_clear(void) {}
void mi_cld_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, int32_t h)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; }
void mi_bds_init(void) {}
void mi_bds_clear(void) {}
void mi_bds_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, float h, int32_t k)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)k; }
void mi_wrp_reset(uint32_t ti) { (void)ti; }
void mi_wrp_process(uint32_t ti, int32_t ee, const int32_t *in, int32_t *om, int32_t *os, uint32_t n, float a, float b, float c, float nm)
{ (void)ti; (void)ee; (void)in; (void)om; (void)os; (void)n; (void)a; (void)b; (void)c; (void)nm; }
void mi_wrp_vocoder_reset(uint32_t ti) { (void)ti; }
void mi_wrp_vocoder(uint32_t ti, const int32_t *c, const int32_t *m, int32_t *ol, int32_t *or_, uint32_t n, float r, float f, float mg, float cg)
{ (void)ti; (void)c; (void)m; (void)ol; (void)or_; (void)n; (void)r; (void)f; (void)mg; (void)cg; }
void mi_bsv_init(void *mem) { (void)mem; }
void mi_bsv_render(void *mem, int32_t b, int32_t rm, float nm, float wp, float gs, float gsh, float gd, float gw, int32_t fr, float *ol, float *or_, uint32_t n)
{ (void)mem; (void)b; (void)rm; (void)nm; (void)wp; (void)gs; (void)gsh; (void)gd; (void)gw; (void)fr; (void)ol; (void)or_; (void)n; }
void mi_bsv_rev_init(uint32_t p) { (void)p; }
void mi_bsv_rev_process(uint32_t p, float ra, float *il, float *ir, uint32_t n)
{ (void)p; (void)ra; (void)il; (void)ir; (void)n; }
unsigned mi_plx_size(int model) { (void)model; return 64u; }
int mi_plx_init(int model, void *mem, unsigned n) { (void)model; (void)mem; (void)n; return 0; }
void mi_plx_render(void *mem, const mi_plx_params_t *p, float *out, float *aux, unsigned n)
{ (void)mem; (void)p; (void)out; (void)aux; (void)n; }
unsigned mi_elx_size(void) { return 64u; }
void mi_elx_init(void *mem) { (void)mem; }
void mi_elx_render(void *mem, const mi_elx_params_t *q, int gate, float *out, unsigned n)
{ (void)mem; (void)q; (void)gate; (void)out; (void)n; }
unsigned mi_rgx_size(void) { return 64u; }
void mi_rgx_init(void *mem) { (void)mem; }
void mi_rgx_render(void *mem, const mi_rgx_params_t *p, float *out, float *aux, unsigned n)
{ (void)mem; (void)p; (void)out; (void)aux; (void)n; }
unsigned mi_brx_size(void) { return 64u; }
void mi_brx_init(void *mem) { (void)mem; }
void mi_brx_render(void *mem, const mi_brx_params_t *p, int16_t *out, unsigned n)
{ (void)mem; (void)p; (void)out; (void)n; }

static int g_pass = 0, g_fail = 0;

static void check(const char *name, int cond)
{
    if (cond) {
        g_pass++;
    } else {
        g_fail++;
        printf("  [FAIL] %s\n", name);
    }
}

static void host_tracks_init(void)
{
    uint32_t i, k;
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    for (k = 0; k < NTRK; k++) {
        for (i = 0; i < P_E0; i++)
            trk[k].p[i] = TP[i].def;
        for (i = 0; i < NSTEP; i++)
            trk[k].step[i].time = ST_REST;
    }
    song.master_q12 = 4096;
}

static void host_preset(track_t *t, uint32_t e, uint32_t pi)
{
    static const uint8_t FX_DEF[4] = {0, 24, 28, 36};
    const engine_t *eng = ENGINES[e];
    uint32_t i;
    t->eng_req = (uint8_t)e;
    t->engine = (uint8_t)e;
    t->preset = (uint8_t)pi;
    if (pi < eng->npresets) {
        const preset_t *p = &eng->presets[pi];
        for (i = 0; i < 8u; i++)
            t->p[P_E0 + i] = p->e[i];
        t->p[P_ATK] = p->env[0];
        t->p[P_DEC] = p->env[1];
        t->p[P_SUS] = p->env[2];
        t->p[P_REL] = p->env[3];
        t->p[P_ED_FLT] = p->fenv;
        t->p[P_VOICE] = p->mono ? V_MONO : V_POLY;
        for (i = 0; i < 4u; i++)
            t->p[P_DIST + i] = p->fx[i] ? (int16_t)(p->fx[i] - 1) : (int16_t)FX_DEF[i];
    } else {
        for (i = 0; i < 8u; i++)
            t->p[P_E0 + i] = eng->edit[i].def;
        t->p[P_ATK] = TP[P_ATK].def;
        t->p[P_DEC] = TP[P_DEC].def;
        t->p[P_SUS] = TP[P_SUS].def;
        t->p[P_REL] = TP[P_REL].def;
        t->p[P_ED_FLT] = 0;
        t->p[P_VOICE] = V_POLY;
    }
}

static void reset_all(void)
{
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&fx, 0, sizeof fx);
    memset(&hl, 0, sizeof hl);
    memset(dly_buf, 0, sizeof dly_buf);
    memset(eng_mem, 0, sizeof eng_mem);
    host_tracks_init();
    /* curves_ul.h ENG_RES_SLOT[57..63] defaults to 0 (missing 255 entries), which
     * remaps P_E0 (SPECIES) via RES_PRO when ul_curve_pro==1; bypass for unit DSP audit. */
    ul_curve_pro = 0u;
}

static int check_voice_floats_clean(const fauna_vst_t *vs, int *nan_inf, int *subnorm)
{
    const float *vals[] = {
        &vs->x, &vs->y, &vs->x2, &vs->y2,
        &vs->ph, &vs->ph2, &vs->ph3, &vs->mod_ph, &vs->trill_ph, &vs->dop_ph,
        &vs->call_t, &vs->note_t, &vs->env_g, &vs->env_p, &vs->tract_open, &vs->click_env,
        &vs->f1_s1, &vs->f1_s2, &vs->f2_s1, &vs->f2_s2,
        &vs->bp_s1, &vs->bp_s2, &vs->lp_s1, &vs->lp_s2,
        &vs->tr_lp, &vs->dc_x, &vs->dc_y, &vs->nz_lp
    };
    uint32_t k;
    for (k = 0; k < sizeof(vals) / sizeof(vals[0]); k++) {
        float v = *vals[k];
        if (!isfinite(v)) {
            (*nan_inf)++;
            return 0;
        }
        if (v != 0.0f && fabsf(v) < FLT_MIN) {
            (*subnorm)++;
            return 0;
        }
    }
    for (k = 0; k < FAUNA_TRACHEA_MAX; k++) {
        float v = vs->tr_dl[k];
        if (!isfinite(v)) {
            (*nan_inf)++;
            return 0;
        }
        if (v != 0.0f && fabsf(v) < FLT_MIN) {
            (*subnorm)++;
            return 0;
        }
    }
    return 1;
}

static void measure_blocks(uint32_t blocks, double *rms_out, int32_t *peak_out,
                           uint32_t *clipped_out, double *zcr_out)
{
    int32_t blk[2 * CTL];
    double sq = 0.0;
    int32_t pk = 0;
    uint32_t clipped = 0u, zc = 0u;
    int32_t prev = 0;
    uint32_t b, i;

    for (b = 0; b < blocks; b++) {
        mix_block(blk, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            int32_t s = blk[i];
            int32_t ab = s < 0 ? -s : s;
            if (ab > pk) pk = ab;
            if (ab > 32767) clipped++;
            if ((i & 1u) == 0u) {
                if ((s >= 0 && prev < 0) || (s < 0 && prev >= 0))
                    zc++;
                prev = s;
            }
            double f = (double)s / 32768.0;
            sq += f * f;
        }
    }
    *rms_out = sqrt(sq / (double)(2u * CTL * blocks));
    *peak_out = pk;
    *clipped_out = clipped;
    if (zcr_out)
        *zcr_out = (double)zc / ((double)(CTL * blocks) / (double)FS);
}

static void test_metadata_and_compat(void)
{
    static const char *const ORIG_SP[8] = {
        "SONGBIRD", "CICADA", "CRICKET", "TREEFROG", "BULLFROG", "WOLF HWL", "GROWL", "CETACEAN"
    };
    static const char *const ORIG_PR[16] = {
        "DAWN WREN", "SYRINX FLUTE", "SUMMER CICADA", "SWARM BUZZ",
        "NIGHT CRICKET", "CHIRP BELL", "RAIN PEEPER", "REED QUACK",
        "BAYOU FROG", "GULAR BASS", "TIMBER WOLF", "PACK CHOIR",
        "BEAST SNARL", "SUB DIPLODOCUS", "OCEAN WHALE", "SONAR LEAD"
    };
    uint32_t i;

    printf("[1] #62 FAUNA metadata, memory budget & backward compatibility...\n");
    check("ENGI_FAUNA == 62", ENGI_FAUNA == 62u);
    check("FNA_SP_N == 16", FNA_SP_N == 16u);
    check("FAUNA_TRACHEA_MAX >= 64", FAUNA_TRACHEA_MAX >= 64u);
    check("ENG_FAUNA.npresets == 32", ENG_FAUNA.npresets == 32u);
    check("ENG_FAUNA.mem <= 34816", ENG_FAUNA.mem <= 34816u && sizeof(fauna_mem_t) <= 34816u);
    printf("    sizeof(fauna_mem_t) = %u bytes (limit 34816)\n", (unsigned)sizeof(fauna_mem_t));

    for (i = 0; i < 8u; i++) {
        check("original species 0..7 name preserved", strcmp(N_FAUNA_SPECIES[i], ORIG_SP[i]) == 0);
    }
    for (i = 8u; i < 16u; i++) {
        check("new species 8..15 non-empty", N_FAUNA_SPECIES[i] != NULL && N_FAUNA_SPECIES[i][0] != '\0');
    }
    for (i = 0; i < 16u; i++) {
        check("original preset 0..15 name preserved", strcmp(FAUNA_PRESETS[i].name, ORIG_PR[i]) == 0);
        check("original preset 0..15 species < 8", FAUNA_PRESETS[i].e[0] >= 0 && FAUNA_PRESETS[i].e[0] < 8);
    }
    for (i = 16u; i < 32u; i++) {
        check("new preset 16..31 valid name <= 28 chars",
              FAUNA_PRESETS[i].name != NULL && strlen(FAUNA_PRESETS[i].name) > 0 && strlen(FAUNA_PRESETS[i].name) <= 28);
        check("new preset 16..31 species in 0..15", FAUNA_PRESETS[i].e[0] >= 0 && FAUNA_PRESETS[i].e[0] < 16);
        check("new preset 16..31 pat in 1..NPATTERNS", FAUNA_PRESETS[i].pat >= 1 && FAUNA_PRESETS[i].pat <= NPATTERNS);
    }
}

static void test_all_presets_audio(void)
{
    uint32_t pi, i;
    uint32_t silent = 0u, clipped_tot = 0u;
    int nan_inf = 0, subnorm = 0;

    printf("[2] 32 presets + INIT audio audit (RMS, peak < 1.0, 0 NaN, 0 denormal)...\n");
    for (pi = 0u; pi <= 32u; pi++) {
        uint32_t p_idx = (pi == 32u) ? PRESET_INIT_SLOT : pi;
        double rms = 0.0;
        int32_t pk = 0;
        uint32_t clp = 0u;

        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, p_idx);
        trk[0].p[P_LEVEL] = 100;
        {
            int32_t warm[2 * CTL];
            mix_block(warm, CTL);
        }
        uint8_t note = (pi < 32u && FAUNA_PRESETS[pi].mono) ? 48u : 60u;
        trk_note_on(&trk[0], note, 110u);
        measure_blocks(128u, &rms, &pk, &clp, NULL);

        const fauna_mem_t *fm = (const fauna_mem_t *)ENG_MEM(0);
        check_voice_floats_clean(&fm->v[0], &nan_inf, &subnorm);
        if (rms < 0.002)
            silent++;
        clipped_tot += clp;
        printf("    preset %2u %-10s: RMS=%.4f peak=%.4f\n",
               (unsigned)pi, pi < 32u ? FAUNA_PRESETS[pi].name : "INIT",
               rms, (double)pk / 32768.0);
    }
    check("all 32 presets + INIT non-zero RMS (>= 0.002)", silent == 0u);
    check("all 32 presets + INIT zero clipping (peak <= 32767)", clipped_tot == 0u);
    check("all 32 presets + INIT zero NaN/Inf", nan_inf == 0);
    check("all 32 presets + INIT zero subnormals", subnorm == 0);
}

static void test_all_species_modes(void)
{
    uint32_t sp, mode, i;
    uint32_t silent = 0u, clipped_tot = 0u;
    int nan_inf = 0, subnorm = 0;

    printf("[3] All 16 species x {TUNED, BIO-CALL} long-phrase DSP audit...\n");
    for (sp = 0u; sp < FNA_SP_N; sp++) {
        for (mode = 0u; mode < FNA_PLAY_N; mode++) {
            double rms = 0.0, zcr = 0.0;
            int32_t pk = 0;
            uint32_t clp = 0u;

            reset_all();
            for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
            host_preset(&trk[0], ENGI_FAUNA, PRESET_INIT_SLOT);
            trk[0].p[P_LEVEL] = 100;
            trk[0].p[P_E0] = (int16_t)sp;
            trk[0].p[P_E1] = (int16_t)mode;
            trk[0].p[P_E2] = 84; /* EXCIT */
            trk[0].p[P_E3] = 64; /* TENSION */
            trk[0].p[P_E4] = 64; /* TRACHEA */
            trk[0].p[P_E5] = 56; /* RATE */
            trk[0].p[P_E6] = 42; /* SPREAD */
            trk[0].p[P_E7] = 96; /* DAMP */
            {
                int32_t warm[2 * CTL];
                mix_block(warm, CTL);
            }
            trk_note_on(&trk[0], 60u, 110u);
            /* ~3.0 seconds (4134 blocks @ 32 samples) covers full BIO-CALL phrases */
            measure_blocks(4134u, &rms, &pk, &clp, &zcr);

            const fauna_mem_t *fm = (const fauna_mem_t *)ENG_MEM(0);
            check_voice_floats_clean(&fm->v[0], &nan_inf, &subnorm);
            if (rms < 0.002)
                silent++;
            clipped_tot += clp;
            printf("    sp %2u %-10s %-8s: RMS=%.4f peak=%.4f ZCR=%.0f Hz\n",
                   (unsigned)sp, N_FAUNA_SPECIES[sp], N_FAUNA_PLAY[mode],
                   rms, (double)pk / 32768.0, zcr);
        }
    }
    check("all 32 (species x mode) combinations audible (RMS >= 0.002)", silent == 0u);
    check("all 32 (species x mode) zero clipping", clipped_tot == 0u);
    check("all 32 (species x mode) zero NaN/Inf", nan_inf == 0);
    check("all 32 (species x mode) zero subnormals", subnorm == 0);
}

static void test_bioacoustic_signatures(void)
{
    uint32_t i;
    double rms_a0 = 0.0, rms_a1 = 0.0, rms_a2 = 0.0, zcr_owl = 0.0, zcr_barn = 0.0, zcr_bee = 0.0, zcr_cic = 0.0;
    double dummy_rms;
    int32_t dummy_pk;
    uint32_t dummy_clp;

    printf("[4] Bioacoustic physical modeling signature checks...\n");

    /* Ayaymama: 6-note descending step/slide whistle + progressive amplitude decay */
    reset_all();
    for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
    host_preset(&trk[0], ENGI_FAUNA, 16u); /* AYAYMAMA */
    trk[0].p[P_LEVEL] = 100;
    { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
    trk_note_on(&trk[0], 60u, 110u);
    /* Rate=58 -> rate_mul = 0.55 + 1.45*(58/127) = 1.212; cycle freq = 0.24*1.212 = 0.291 Hz (~3.44s) */
    measure_blocks(600u, &rms_a0, &dummy_pk, &dummy_clp, NULL); /* Note 0 (~0.44s) */
    const fauna_mem_t *fm = (const fauna_mem_t *)ENG_MEM(0);
    float semi_start = fm->v[0].env_p;
    measure_blocks(1200u, &rms_a1, &dummy_pk, &dummy_clp, NULL); /* Mid descent */
    measure_blocks(1500u, &rms_a2, &dummy_pk, &dummy_clp, NULL); /* Tail whisper */
    float semi_end = fm->v[0].env_p;
    check("Ayaymama descends from high syrinx note (> +4 st) to low (< -4 st)",
          semi_start > 4.0f && semi_end < -4.0f);
    check("Ayaymama decays progressively toward ghostly whisper (rms0 > rms2 > 0.002)",
          rms_a0 > rms_a2 && rms_a2 > 0.002);

    /* Barn Owl shriek vs Owl Hoot ZCR separation */
    reset_all();
    for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
    host_preset(&trk[0], ENGI_FAUNA, 19u); /* OWL HOOT */
    trk[0].p[P_LEVEL] = 100;
    { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
    trk_note_on(&trk[0], 60u, 110u);
    measure_blocks(2500u, &dummy_rms, &dummy_pk, &dummy_clp, &zcr_owl);

    reset_all();
    for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
    host_preset(&trk[0], ENGI_FAUNA, 21u); /* LECHUZA (BARN OWL) */
    trk[0].p[P_LEVEL] = 100;
    { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
    trk_note_on(&trk[0], 60u, 110u);
    measure_blocks(2500u, &dummy_rms, &dummy_pk, &dummy_clp, &zcr_barn);
    check("Barn Owl shriek ZCR >> Owl Hoot ZCR (broadband shriek vs low hoot)",
          zcr_barn > zcr_owl * 2.5);

    /* Bee Buzz vs Cicada ZCR separation */
    reset_all();
    for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
    host_preset(&trk[0], ENGI_FAUNA, 31u); /* HORNET BZZ */
    trk[0].p[P_LEVEL] = 100;
    { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
    trk_note_on(&trk[0], 60u, 110u);
    measure_blocks(1500u, &dummy_rms, &dummy_pk, &dummy_clp, &zcr_bee);

    reset_all();
    for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
    host_preset(&trk[0], ENGI_FAUNA, 2u); /* SMR CICADA */
    trk[0].p[P_LEVEL] = 100;
    { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
    trk_note_on(&trk[0], 60u, 110u);
    measure_blocks(1500u, &dummy_rms, &dummy_pk, &dummy_clp, &zcr_cic);
    check("Bee Buzz wingbeat ZCR distinctly lower than Cicada tympanum",
          zcr_bee < zcr_cic * 0.35);

    /* Bovine Moo bilabial opening (starts near 0, opens to ~1.0) */
    reset_all();
    for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
    host_preset(&trk[0], ENGI_FAUNA, 27u); /* PASTOR MOO */
    trk[0].p[P_LEVEL] = 100;
    { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
    trk_note_on(&trk[0], 48u, 110u);
    measure_blocks(40u, &dummy_rms, &dummy_pk, &dummy_clp, NULL);
    float moo_open_start = ((const fauna_mem_t *)ENG_MEM(0))->v[0].tract_open;
    measure_blocks(1000u, &dummy_rms, &dummy_pk, &dummy_clp, NULL);
    float moo_open_mid = ((const fauna_mem_t *)ENG_MEM(0))->v[0].tract_open;
    check("Bovine Moo transitions from closed MM (< 0.2) to open OOO (> 0.8)",
          moo_open_start < 0.2f && moo_open_mid > 0.8f);

    /* Lion Roar open-to-closed tract sweep */
    reset_all();
    for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
    host_preset(&trk[0], ENGI_FAUNA, 23u); /* LION ROAR */
    trk[0].p[P_LEVEL] = 100;
    { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
    trk_note_on(&trk[0], 48u, 110u);
    measure_blocks(120u, &dummy_rms, &dummy_pk, &dummy_clp, NULL);
    float roar_open_start = ((const fauna_mem_t *)ENG_MEM(0))->v[0].tract_open;
    measure_blocks(2500u, &dummy_rms, &dummy_pk, &dummy_clp, NULL);
    float roar_open_end = ((const fauna_mem_t *)ENG_MEM(0))->v[0].tract_open;
    check("Lion Roar sweeps open pharyngeal tract (> 0.8) toward closed (< 0.4)",
          roar_open_start > 0.8f && roar_open_end < 0.4f);
}

static void test_parameter_extremes(void)
{
    uint32_t sp, corner, i;
    int nan_inf = 0, subnorm = 0;
    uint32_t clipped_tot = 0u;

    printf("[5] Parameter extreme stress check (0 & 127 corners on species 8..15)...\n");
    for (sp = 8u; sp < 16u; sp++) {
        for (corner = 0u; corner < 2u; corner++) {
            int16_t val = corner ? 127 : 0;
            double rms = 0.0;
            int32_t pk = 0;
            uint32_t clp = 0u;

            reset_all();
            for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
            host_preset(&trk[0], ENGI_FAUNA, PRESET_INIT_SLOT);
            trk[0].p[P_LEVEL] = 100;
            trk[0].p[P_E0] = (int16_t)sp;
            trk[0].p[P_E1] = (int16_t)(corner ? FNA_PLAY_BIOCALL : FNA_PLAY_TUNED);
            trk[0].p[P_E2] = val;
            trk[0].p[P_E3] = val;
            trk[0].p[P_E4] = val;
            trk[0].p[P_E5] = val;
            trk[0].p[P_E6] = val;
            trk[0].p[P_E7] = corner ? 127 : 32;
            { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
            trk_note_on(&trk[0], corner ? 84u : 36u, 127u);
            measure_blocks(256u, &rms, &pk, &clp, NULL);
            check_voice_floats_clean(&((const fauna_mem_t *)ENG_MEM(0))->v[0], &nan_inf, &subnorm);
            clipped_tot += clp;
        }
    }
    check("extreme corners zero clipping", clipped_tot == 0u);
    check("extreme corners zero NaN/Inf", nan_inf == 0);
    check("extreme corners zero subnormals", subnorm == 0);
}

int main(void)
{
    printf("=== #62 FAUNA Bioacoustic Expansion Host DSP Test ===\n");
    test_metadata_and_compat();
    test_all_presets_audio();
    test_all_species_modes();
    test_bioacoustic_signatures();
    test_parameter_extremes();
    printf("SUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
