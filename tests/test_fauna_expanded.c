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
        if (e == ENGI_FAUNA)
            fna2_apply_preset(0u, pi);
    } else {
        for (i = 0; i < 8u; i++)
            t->p[P_E0 + i] = eng->edit[i].def;
        t->p[P_ATK] = TP[P_ATK].def;
        t->p[P_DEC] = TP[P_DEC].def;
        t->p[P_SUS] = TP[P_SUS].def;
        t->p[P_REL] = TP[P_REL].def;
        t->p[P_ED_FLT] = 0;
        t->p[P_VOICE] = V_POLY;
        if (e == ENGI_FAUNA)
            fna2_reset_defaults(0u);
    }
}

static uint8_t g_crv_buf[32];
static uint32_t g_crv_len = 0u;
static void test_emit_b(uint8_t b)
{
    if (g_crv_len < (uint32_t)sizeof(g_crv_buf))
        g_crv_buf[g_crv_len++] = b;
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
        &vs->dop_ph2, &vs->prox_lp, &vs->prox_prev, &vs->traj_drift,
        &vs->click_ph, &vs->rattle_ph, &vs->lpf_st,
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

static void measure_sub120_vs_hi(uint32_t blocks, double *rms_tot_out, double *rms_sub120_out,
                                 double *rms_hi500_out, double *zcr_out)
{
    int32_t blk[2 * CTL];
    double sq_tot = 0.0, sq_sub = 0.0, sq_hi = 0.0;
    uint32_t zc = 0u, b, i;
    int32_t prev = 0;
    /* 1-pole LP @ 120 Hz & HP @ 500 Hz for spectral-band energy verification */
    const double a_sub = 1.0 - exp(-2.0 * 3.14159265358979 * 120.0 / (double)FS);
    const double a_hp  = 1.0 - exp(-2.0 * 3.14159265358979 * 500.0 / (double)FS);
    double lp_sub = 0.0, lp_sub2 = 0.0, lp_500 = 0.0;

    for (b = 0; b < blocks; b++) {
        mix_block(blk, CTL);
        for (i = 0; i < 2u * CTL; i += 2u) {
            int32_t s = blk[i];
            if ((s >= 0 && prev < 0) || (s < 0 && prev >= 0))
                zc++;
            prev = s;
            double f = (double)s / 32768.0;
            lp_sub  += a_sub * (f - lp_sub);
            lp_sub2 += a_sub * (lp_sub - lp_sub2);
            lp_500  += a_hp * (f - lp_500);
            double hi = f - lp_500;
            sq_tot += f * f;
            sq_sub += lp_sub2 * lp_sub2;
            sq_hi  += hi * hi;
        }
    }
    double n_smp = (double)(CTL * blocks);
    if (rms_tot_out)    *rms_tot_out    = sqrt(sq_tot / n_smp);
    if (rms_sub120_out) *rms_sub120_out = sqrt(sq_sub / n_smp);
    if (rms_hi500_out)  *rms_hi500_out  = sqrt(sq_hi / n_smp);
    if (zcr_out)        *zcr_out        = (double)zc / (n_smp / (double)FS);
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

    printf("[1] #62 FAUNA v2 metadata, memory budget & backward compatibility...\n");
    check("ENGI_FAUNA == 62", ENGI_FAUNA == 62u);
    check("FNA_SP_N == 47", FNA_SP_N == 47u);
    check("FAUNA_TRACHEA_MAX >= 64", FAUNA_TRACHEA_MAX >= 64u);
    check("ENG_FAUNA.npresets == 86", ENG_FAUNA.npresets == 86u);
    check("ENG_FAUNA.mem <= 34816", ENG_FAUNA.mem <= 34816u && sizeof(fauna_mem_t) <= 34816u);
    printf("    sizeof(fauna_mem_t) = %u bytes (limit 34816)\n", (unsigned)sizeof(fauna_mem_t));

    for (i = 0; i < 8u; i++) {
        check("original species 0..7 name preserved", strcmp(N_FAUNA_SPECIES[i], ORIG_SP[i]) == 0);
    }
    for (i = 8u; i < FNA_SP_N; i++) {
        check("expanded species 8..46 non-empty", N_FAUNA_SPECIES[i] != NULL && N_FAUNA_SPECIES[i][0] != '\0');
    }
    for (i = 0; i < 16u; i++) {
        check("original preset 0..15 name preserved", strcmp(FAUNA_PRESETS[i].name, ORIG_PR[i]) == 0);
        check("original preset 0..15 species < 8", FAUNA_PRESETS[i].e[0] >= 0 && FAUNA_PRESETS[i].e[0] < 8);
    }
    for (i = 16u; i < ENG_FAUNA.npresets; i++) {
        check("expanded preset 16..85 valid name <= 28 chars",
              FAUNA_PRESETS[i].name != NULL && strlen(FAUNA_PRESETS[i].name) > 0 && strlen(FAUNA_PRESETS[i].name) <= 28);
        check("expanded preset 16..85 species in 0..46", FAUNA_PRESETS[i].e[0] >= 0 && FAUNA_PRESETS[i].e[0] < (int)FNA_SP_N);
        check("expanded preset 16..85 pat in 1..NPATTERNS", FAUNA_PRESETS[i].pat >= 1 && FAUNA_PRESETS[i].pat <= NPATTERNS);
    }
}

static void test_all_presets_audio(void)
{
    uint32_t pi, i;
    uint32_t silent = 0u, clipped_tot = 0u;
    int nan_inf = 0, subnorm = 0;

    printf("[2] 86 presets + INIT audio audit (RMS, peak < 1.0, 0 NaN, 0 denormal)...\n");
    for (pi = 0u; pi <= 86u; pi++) {
        uint32_t p_idx = (pi == 86u) ? PRESET_INIT_SLOT : pi;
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
        uint8_t note = (pi < 86u && FAUNA_PRESETS[pi].mono) ? 48u : 60u;
        trk_note_on(&trk[0], note, 110u);
        measure_blocks(128u, &rms, &pk, &clp, NULL);

        const fauna_mem_t *fm = (const fauna_mem_t *)ENG_MEM(0);
        check_voice_floats_clean(&fm->v[0], &nan_inf, &subnorm);
        if (rms < 0.002)
            silent++;
        clipped_tot += clp;
        printf("    preset %2u %-18s: RMS=%.4f peak=%.4f\n",
               (unsigned)pi, pi < 86u ? FAUNA_PRESETS[pi].name : "INIT",
               rms, (double)pk / 32768.0);
    }
    check("all 86 presets + INIT non-zero RMS (>= 0.002)", silent == 0u);
    check("all 86 presets + INIT zero clipping (peak <= 32767)", clipped_tot == 0u);
    check("all 86 presets + INIT zero NaN/Inf", nan_inf == 0);
    check("all 86 presets + INIT zero subnormals", subnorm == 0);
}

static void test_all_species_modes(void)
{
    uint32_t sp, mode, i;
    uint32_t silent = 0u, clipped_tot = 0u;
    int nan_inf = 0, subnorm = 0;

    printf("[3] All 47 species x {TUNED, BIO-CALL} long-phrase DSP audit...\n");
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
    check("all 94 (species x mode) combinations audible (RMS >= 0.002)", silent == 0u);
    check("all 94 (species x mode) zero clipping", clipped_tot == 0u);
    check("all 94 (species x mode) zero NaN/Inf", nan_inf == 0);
    check("all 94 (species x mode) zero subnormals", subnorm == 0);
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

    /* Dedicated Rooster (GALLO, preset 52) vs Duck (PATO, preset 50) & Hen (GALLINA, preset 53) */
    {
        double rms_rooster = 0.0, zcr_rooster = 0.0, rms_duck = 0.0, zcr_duck = 0.0, rms_hen = 0.0, zcr_hen = 0.0;
        int32_t first_buf[2 * CTL];
        double s0_abs = 0.0;

        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 52u); /* GALLO */
        trk[0].p[P_LEVEL] = 100;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 60u, 110u);
        mix_block(first_buf, CTL);
        s0_abs = fabs((double)first_buf[0]) / 32768.0;
        check("FAUNA v2 64-sample onset fade-in keeps sample 0 soft (< 0.05)", s0_abs < 0.05);
        measure_blocks(3200u, &rms_rooster, &dummy_pk, &dummy_clp, &zcr_rooster);

        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 50u); /* PATO */
        trk[0].p[P_LEVEL] = 100;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 60u, 110u);
        measure_blocks(3200u, &rms_duck, &dummy_pk, &dummy_clp, &zcr_duck);

        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 53u); /* GALLINA */
        trk[0].p[P_LEVEL] = 100;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 60u, 110u);
        measure_blocks(3200u, &rms_hen, &dummy_pk, &dummy_clp, &zcr_hen);

        printf("    Avian separation: ROOSTER ZCR=%.0f Hz, DUCK ZCR=%.0f Hz, HEN ZCR=%.0f Hz\n",
               zcr_rooster, zcr_duck, zcr_hen);
        check("Rooster crow distinct from Duck & Hen (audible + spectral separation)",
              rms_rooster > 0.02 && rms_duck > 0.02 && rms_hen > 0.02 &&
              fabs(zcr_rooster - zcr_duck) > 250.0);
    }

    /* Insect physics overhaul: ABEJA (42) vs AVISPA (43) vs HORNET BUZZ (31) */
    {
        double rms_bee = 0.0, hi_bee = 0.0, zcr_bee2 = 0.0;
        double rms_wasp = 0.0, hi_wasp = 0.0, zcr_wasp = 0.0;
        double rms_hornet = 0.0, hi_hornet = 0.0, zcr_hornet = 0.0;
        double min_w_bee = 1e9, max_w_bee = 0.0, min_w_wasp = 1e9, max_w_wasp = 0.0;
        float min_prox_bee = 10.0f, max_prox_bee = 0.0f;
        uint32_t w;

        check("ABEJA uses FNA_SP_BEE_BUZZ; AVISPA & HORNET BUZZ use FNA_SP_WASP",
              FAUNA_PRESETS[42].e[0] == FNA_SP_BEE_BUZZ &&
              FAUNA_PRESETS[43].e[0] == FNA_SP_WASP &&
              FAUNA_PRESETS[31].e[0] == FNA_SP_WASP);

        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 42u); /* ABEJA */
        trk[0].p[P_LEVEL] = 100;
        trk[0].p[P_CHOR] = 0; trk[0].p[P_DLY] = 0; trk[0].p[P_REV] = 0;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 60u, 110u);
        for (w = 0u; w < 140u; w++) {
            double wr = 0.0;
            measure_blocks(24u, &wr, &dummy_pk, &dummy_clp, NULL);
            if (w >= 4u) {
                if (wr < min_w_bee) min_w_bee = wr;
                if (wr > max_w_bee) max_w_bee = wr;
            }
            float px = ((const fauna_mem_t *)ENG_MEM(0))->v[0].prox_lp;
            if (px < min_prox_bee) min_prox_bee = px;
            if (px > max_prox_bee) max_prox_bee = px;
        }
        measure_sub120_vs_hi(1600u, &rms_bee, NULL, &hi_bee, &zcr_bee2);

        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 43u); /* AVISPA */
        trk[0].p[P_LEVEL] = 100;
        trk[0].p[P_CHOR] = 0; trk[0].p[P_DLY] = 0; trk[0].p[P_REV] = 0;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 60u, 110u);
        for (w = 0u; w < 140u; w++) {
            double wr = 0.0;
            measure_blocks(24u, &wr, &dummy_pk, &dummy_clp, NULL);
            if (w >= 4u) {
                if (wr < min_w_wasp) min_w_wasp = wr;
                if (wr > max_w_wasp) max_w_wasp = wr;
            }
        }
        measure_sub120_vs_hi(1600u, &rms_wasp, NULL, &hi_wasp, &zcr_wasp);

        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 31u); /* HORNET BUZZ */
        trk[0].p[P_LEVEL] = 100;
        trk[0].p[P_CHOR] = 0; trk[0].p[P_DLY] = 0; trk[0].p[P_REV] = 0;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 60u, 110u);
        measure_sub120_vs_hi(2400u, &rms_hornet, NULL, &hi_hornet, &zcr_hornet);

        printf("    Insects: ABEJA ZCR=%.0f Hz (hi500=%.4f, prox=[%.2f,%.2f]), AVISPA ZCR=%.0f Hz (hi500=%.4f, env=[%.4f,%.4f]), HORNET ZCR=%.0f Hz (hi500=%.4f)\n",
               zcr_bee2, hi_bee, min_prox_bee, max_prox_bee, zcr_wasp, hi_wasp, min_w_wasp, max_w_wasp, zcr_hornet, hi_hornet);
        check("ABEJA 3D fly-by proximity modulates smoothly inside [0.22, 1.0]",
              min_prox_bee >= 0.21f && max_prox_bee <= 1.0f && (max_prox_bee - min_prox_bee) > 0.20f);
        check("ABEJA bi-phasic wing-clap has strong >500 Hz harmonic/vortex energy and Doppler envelope",
              hi_bee > 0.015 && max_w_bee > min_w_bee * 1.35);
        check("AVISPA darting bursts modulate envelope strongly and differ spectrally from HORNET BUZZ",
              max_w_wasp > min_w_wasp * 2.2 && zcr_wasp > zcr_hornet * 1.12 && hi_wasp > hi_hornet * 1.12);
        check("ABEJA, AVISPA, HORNET BUZZ all audible and spectrally separated",
              rms_bee > 0.02 && rms_wasp > 0.02 && rms_hornet > 0.02 &&
              fabs(zcr_bee2 - zcr_wasp) > 120.0);
    }

    /* Dedicated Rooster (GALLO) & Hen (GALLINA) silence gaps, 4th-syllable sustain, and staccato plosives */
    {
        double min_w_r = 1e9, max_w_r = 0.0, sust4_r = 0.0;
        double min_w_h = 1e9, max_w_h = 0.0;
        float max_semi_r = -20.0f, min_envg_r = 1.0f, min_envg_h = 1.0f;
        uint32_t w, silent_w_r = 0u, silent_w_h = 0u, active_w_h = 0u;

        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 52u); /* GALLO */
        trk[0].p[P_LEVEL] = 100;
        trk[0].p[P_CHOR] = 0; trk[0].p[P_DLY] = 0; trk[0].p[P_REV] = 0;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 60u, 110u);
        for (w = 0u; w < 180u; w++) {
            double wr = 0.0;
            measure_blocks(20u, &wr, &dummy_pk, &dummy_clp, NULL); /* ~14.5 ms windows over ~2.6s */
            const fauna_vst_t *rv = &((const fauna_mem_t *)ENG_MEM(0))->v[0];
            if (w >= 4u) {
                if (wr < min_w_r) min_w_r = wr;
                if (wr > max_w_r) max_w_r = wr;
                if (wr < 0.005) silent_w_r++;
                if (rv->env_g < min_envg_r) min_envg_r = rv->env_g;
                if (rv->env_p > max_semi_r) max_semi_r = rv->env_p;
            }
            if (w >= 65u && w <= 115u) /* inside 4th sustained syllable */
                sust4_r += wr;
        }
        sust4_r /= 51.0;

        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 53u); /* GALLINA */
        trk[0].p[P_LEVEL] = 100;
        trk[0].p[P_CHOR] = 0; trk[0].p[P_DLY] = 0; trk[0].p[P_REV] = 0;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 60u, 110u);
        for (w = 0u; w < 140u; w++) {
            double wr = 0.0;
            measure_blocks(16u, &wr, &dummy_pk, &dummy_clp, NULL); /* ~11.6 ms windows over ~1.6s */
            const fauna_vst_t *hv = &((const fauna_mem_t *)ENG_MEM(0))->v[0];
            if (w >= 4u) {
                if (wr < min_w_h) min_w_h = wr;
                if (wr > max_w_h) max_w_h = wr;
                if (wr < 0.005) silent_w_h++;
                if (wr > 0.030) active_w_h++;
                if (hv->env_g < min_envg_h) min_envg_h = hv->env_g;
            }
        }
        printf("    Poultry cadence: GALLO min_envg=%.3f min_rms=%.4f sust4=%.4f max_semi=+%.1fst silent_wins=%u | GALLINA min_envg=%.3f min_rms=%.4f max_rms=%.4f silent=%u active=%u\n",
               min_envg_r, min_w_r, sust4_r, max_semi_r, (unsigned)silent_w_r,
               min_envg_h, min_w_h, max_w_h, (unsigned)silent_w_h, (unsigned)active_w_h);
        check("GALLO has true near-zero glottal silences between syllables (env_g < 0.03, min_rms < 0.005)",
              min_envg_r < 0.03f && min_w_r < 0.005 && silent_w_r >= 5u);
        check("GALLO sustains 4th syllable strongly and climbs >= +7.5 st",
              sust4_r > 0.035 && max_semi_r >= 7.5f);
        check("GALLINA has staccato cluck bursts separated by silent gaps",
              min_envg_h < 0.03f && min_w_h < 0.005 && silent_w_h >= 12u && active_w_h >= 6u && max_w_h > min_w_h * 10.0);
    }

    /* Griffin (61) and Amaru (66) distinct Bio-Lab mythic hybrids + ED_CRV op 93 roundtrip */
    {
        double rms_grif = 0.0, zcr_grif = 0.0, rms_amaru = 0.0, zcr_amaru = 0.0;
        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 61u); /* MYTHOS:GRIFO */
        trk[0].p[P_LEVEL] = 100;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 55u, 115u);
        measure_blocks(2500u, &rms_grif, &dummy_pk, &dummy_clp, &zcr_grif);

        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 66u); /* MYTHOS:AMARU */
        trk[0].p[P_LEVEL] = 100;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 48u, 115u);
        measure_blocks(2500u, &rms_amaru, &dummy_pk, &dummy_clp, &zcr_amaru);
        check("Mythic Griffin & Amaru both strong and spectrally distinct",
              rms_grif > 0.02 && rms_amaru > 0.02 && fabs(zcr_grif - zcr_amaru) > 80.0);

        /* ED_CRV op 93 subops 0..2 roundtrip */
        {
            const uint8_t req_set1[5] = {93u, 1u, 0u, 3u, 99u};
            const uint8_t req_get[3]  = {93u, 0u, 0u};
            const uint8_t req_set2[14]= {93u, 2u, 0u, 1u, 35u, 77u, 88u, 66u, 55u, 44u, 90u, 72u, 80u, 96u};
            g_crv_len = 0u;
            check("ED_CRV op 93 subop 1 handled", fauna_crv_handle(req_set1, 5u, test_emit_b) == 1);
            check("ED_CRV op 93 subop 1 sets subharm=99", ul_fna2_cfg[0].subharm == 99u && ul_fna2_cfg[0].active == 1u);
            g_crv_len = 0u;
            check("ED_CRV op 93 subop 2 full struct handled", fauna_crv_handle(req_set2, 14u, test_emit_b) == 1);
            g_crv_len = 0u;
            check("ED_CRV op 93 subop 0 get emits 14 bytes", fauna_crv_handle(req_get, 3u, test_emit_b) == 1 && g_crv_len == 14u);
            check("ED_CRV op 93 subop 0 matches subop 2 write",
                  g_crv_buf[4] == 35u && g_crv_buf[5] == 77u && g_crv_buf[6] == 88u && g_crv_buf[13] == 96u);
        }
    }

    /* Track T1-B Overhaul & Cosmic Horror Acoustic Separation Checks */
    {
        double rms_macaw = 0.0, zcr_macaw = 0.0, rms_toucan = 0.0, zcr_toucan = 0.0;
        double rms_sir1 = 0.0, zcr_sir1 = 0.0, rms_sir2 = 0.0, zcr_sir2 = 0.0;
        double rms_phx = 0.0, zcr_phx = 0.0;
        double rms_lev = 0.0, sub_lev = 0.0, hi_lev = 0.0, zcr_lev = 0.0;
        double rms_cth = 0.0, sub_cth = 0.0, hi_cth = 0.0, zcr_cth = 0.0;
        double rms_lg = 0.0, zcr_lg = 0.0, rms_sm = 0.0, zcr_sm = 0.0, rms_bark = 0.0;
        double rms_wolf = 0.0, zcr_wolf = 0.0;

        /* GUACAMAYO (32) vs TUCAN (33) */
        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 32u);
        trk[0].p[P_LEVEL] = 100;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 60u, 110u);
        measure_blocks(2500u, &rms_macaw, &dummy_pk, &dummy_clp, &zcr_macaw);

        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 33u);
        trk[0].p[P_LEVEL] = 100;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 60u, 110u);
        measure_blocks(2500u, &rms_toucan, &dummy_pk, &dummy_clp, &zcr_toucan);
        printf("    Avian overhaul: GUACAMAYO ZCR=%.0f Hz, TUCAN ZCR=%.0f Hz\n", zcr_macaw, zcr_toucan);
        check("GUACAMAYO broadband squawk ZCR >> TUCAN low dry croak ZCR",
              rms_macaw > 0.02 && rms_toucan > 0.02 && zcr_macaw > zcr_toucan * 1.8);

        /* SIREN SONG (37) vs SIREN SONG 2 (67) */
        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 37u);
        trk[0].p[P_LEVEL] = 100;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 60u, 110u);
        measure_blocks(2500u, &rms_sir1, &dummy_pk, &dummy_clp, &zcr_sir1);

        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 67u);
        trk[0].p[P_LEVEL] = 100;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 60u, 110u);
        measure_blocks(2500u, &rms_sir2, &dummy_pk, &dummy_clp, &zcr_sir2);
        printf("    Siren split: SIREN1 ZCR=%.0f Hz (RMS=%.4f), SIREN2 ZCR=%.0f Hz (RMS=%.4f)\n",
               zcr_sir1, rms_sir1, zcr_sir2, rms_sir2);
        check("SIREN SONG & SIREN SONG 2 both strong and spectrally distinct",
              rms_sir1 > 0.02 && rms_sir2 > 0.02 && fabs(zcr_sir1 - zcr_sir2) > 150.0);

        /* MYTHOS:FENIX (62) avian syrinx BIOCALL range */
        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 62u);
        trk[0].p[P_LEVEL] = 100;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 60u, 110u);
        measure_blocks(2500u, &rms_phx, &dummy_pk, &dummy_clp, &zcr_phx);
        printf("    MYTHOS:FENIX BIOCALL: RMS=%.4f ZCR=%.0f Hz\n", rms_phx, zcr_phx);
        check("MYTHOS:FENIX uses BIOCALL avian syrinx range (ZCR > 1800 Hz)",
              FAUNA_PRESETS[62].e[1] == FNA_PLAY_BIOCALL && rms_phx > 0.02 && zcr_phx > 1800.0);

        /* MYTHOS:LEVIATAN (64) sub-120Hz dominant roar & COSMIC:CTHULHU (83) geological sub-bass */
        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 64u);
        trk[0].p[P_LEVEL] = 100;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 48u, 115u);
        measure_sub120_vs_hi(3000u, &rms_lev, &sub_lev, &hi_lev, &zcr_lev);
        printf("    MYTHOS:LEVIATAN: tot=%.4f sub120=%.4f hi500=%.4f ZCR=%.0f Hz\n",
               rms_lev, sub_lev, hi_lev, zcr_lev);
        check("MYTHOS:LEVIATAN uses BIOCALL sub-120Hz dominant roar (sub120 > hi500, ZCR < 450 Hz)",
              FAUNA_PRESETS[64].e[1] == FNA_PLAY_BIOCALL && rms_lev > 0.02 && sub_lev > hi_lev && zcr_lev < 450.0);

        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 83u);
        trk[0].p[P_LEVEL] = 100;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 60u, 115u);
        measure_sub120_vs_hi(3000u, &rms_cth, &sub_cth, &hi_cth, &zcr_cth);
        printf("    COSMIC:CTHULHU: tot=%.4f sub120=%.4f hi500=%.4f ZCR=%.0f Hz\n",
               rms_cth, sub_cth, hi_cth, zcr_cth);
        check("COSMIC:CTHULHU geological sub-bass + inharmonic texture",
              rms_cth > 0.02 && sub_cth > 0.015 && hi_cth > 0.004);

        /* Canid family: CANID BARK (29), PERRO GRANDE (56), PERRO PEQUENO (57), TIMBER WOLF (10) */
        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 29u);
        trk[0].p[P_LEVEL] = 100;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 48u, 110u);
        measure_blocks(2500u, &rms_bark, &dummy_pk, &dummy_clp, NULL);

        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 56u);
        trk[0].p[P_LEVEL] = 100;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 48u, 110u);
        measure_blocks(2500u, &rms_lg, &dummy_pk, &dummy_clp, &zcr_lg);

        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 57u);
        trk[0].p[P_LEVEL] = 100;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 60u, 110u);
        measure_blocks(2500u, &rms_sm, &dummy_pk, &dummy_clp, &zcr_sm);

        reset_all();
        for (i = 1u; i < NTRK; i++) trk[i].p[P_LEVEL] = 0;
        host_preset(&trk[0], ENGI_FAUNA, 10u);
        trk[0].p[P_LEVEL] = 100;
        { int32_t warm[2 * CTL]; mix_block(warm, CTL); }
        trk_note_on(&trk[0], 60u, 110u);
        measure_blocks(3000u, &rms_wolf, &dummy_pk, &dummy_clp, &zcr_wolf);
        printf("    Canids: BARK=%.4f, LG_DOG=%.4f (ZCR=%.0f), SM_DOG=%.4f (ZCR=%.0f), WOLF=%.4f (ZCR=%.0f)\n",
               rms_bark, rms_lg, zcr_lg, rms_sm, zcr_sm, rms_wolf, zcr_wolf);
        check("Canid Bark / Large Dog / Small Dog / Wolf clear and pitch-separated",
              rms_bark > 0.015 && rms_lg > 0.015 && rms_sm > 0.015 && rms_wolf > 0.02 &&
              zcr_sm > zcr_lg * 1.3);
    }
}

static void test_parameter_extremes(void)
{
    uint32_t sp, corner, i;
    int nan_inf = 0, subnorm = 0;
    uint32_t clipped_tot = 0u;

    printf("[5] Parameter extreme stress check (0 & 127 corners on species 8..46)...\n");
    for (sp = 8u; sp < FNA_SP_N; sp++) {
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
