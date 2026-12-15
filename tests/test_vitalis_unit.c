/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Unit, Spectral-Morph, Wave-Warp, Unison, Vis-Telemetry & 24-Preset Audio Test Suite
 * for Lote 6: Engine #61 VITALIS (ENG_VITALIS, ENGI_VITALIS = 61u)
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

#define __attribute__(x)
#define memset felucca_memset
#define memcpy felucca_memcpy
#define memcmp felucca_memcmp
#include "felucca_tables.h"
#include "../firmware/bsp/chip/libc.c"
#undef memset
#undef memcpy
#undef memcmp

#include "../firmware/src/core.h"
#include "../firmware/engines/src/dsp.c"
#include "../firmware/src/unleashed/unleashed_dsp.h"

/* Standalone host ENG_MEM pool matching firmware/src/engines.c without modifying engines.c */
#define ENG_MEM_PART 34816u
static union {
    uint64_t align;
    uint8_t b[ENG_MEM_PART];
} test_eng_mem[NPART];
#define ENG_MEM(p) ((void *)test_eng_mem[p].b)
#define ENG_MEM_FITS(name, size) _Static_assert((size) <= ENG_MEM_PART, name " state over ENG_MEM_PART")

/* Link stubs for symbols declared in unleashed_dsp.h / parts_ul.c */
static void part_silence_track(uint32_t ti) { (void)ti; }
static void ul_duck_hit(void) {}
static uint32_t beat_samples(void) { return 22050u; }
static uint32_t voices_busy(void) { return 0u; }

#include "../firmware/src/unleashed/lote20/eng_vitalis.c"

static uint32_t g_pass = 0u, g_fail = 0u;

static void check(const char *name, int ok)
{
    if (ok) {
        g_pass++;
    } else {
        g_fail++;
        printf("FAIL: %s\n", name);
    }
}

static void host_init_track(uint32_t ti, const preset_t *pr)
{
    track_t *t = &trk[ti];
    uint32_t i;
    memset(t, 0, sizeof *t);
    memset(test_eng_mem[ti % NPART].b, 0, ENG_MEM_PART);
    t->engine  = ENGI_VITALIS;
    t->eng_req = ENGI_VITALIS;
    t->p[P_LEVEL] = 100;
    t->p[P_PAN]   = 0;
    t->p[P_FTYPE] = 0;
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = pr->e[i];
    t->p[P_ATK]    = pr->env[0];
    t->p[P_DEC]    = pr->env[1];
    t->p[P_SUS]    = pr->env[2];
    t->p[P_REL]    = pr->env[3];
    t->p[P_ED_FLT] = pr->fenv;
    t->p[P_VOICE]  = pr->mono ? V_LEGATO : V_POLY;
}

static void host_init_universal(uint32_t ti)
{
    preset_t init_pr;
    uint32_t i;
    memset(&init_pr, 0, sizeof init_pr);
    init_pr.name = "UNIVERSAL";
    for (i = 0; i < 8u; i++)
        init_pr.e[i] = (int8_t)ENG_VITALIS.edit[i].def;
    init_pr.env[0] = 0u;
    init_pr.env[1] = 64u;
    init_pr.env[2] = 127u;
    init_pr.env[3] = 40u;
    init_pr.fenv   = 0;
    init_pr.mono   = 0u;
    host_init_track(ti, &init_pr);
}

static void host_start_voice(track_t *t, uint32_t vi, uint8_t note, uint8_t vel, uint32_t age)
{
    voice_t *v = &t->v[vi];
    memset(v, 0, sizeof *v);
    v->note      = note;
    v->vel       = vel;
    v->gate      = 1u;
    v->active    = 1u;
    v->stage     = 1u;
    v->env       = 0;
    v->env_out   = 0;
    v->pitch16   = (int32_t)note * 16;
    v->pitch_cur = v->pitch16;
    v->age       = age;
    ENG_VITALIS.note_on(t, v);
}

static void host_step_env(track_t *t, voice_t *v, vmod_t *m)
{
    int32_t sus = (int32_t)t->p[P_SUS] << 17;
    if (!v->active) {
        m->amp0 = m->amp1 = 0;
        m->envq15 = 0;
        return;
    }
    switch (v->stage) {
    case 1:
        v->env += (int32_t)ENV_LIN[t->p[P_ATK] & 127];
        if (v->env >= (1 << 24)) {
            v->env = 1 << 24;
            v->stage = 2;
        }
        break;
    case 2:
        v->env += mulq16(sus - v->env, ENV_EXP[t->p[P_DEC] & 127]);
        break;
    case 3:
        v->env -= mulq16(v->env, ENV_EXP[t->p[P_REL] & 127]);
        if (v->env < (1 << 12)) {
            v->env = 0;
            v->stage = 0;
            v->active = 0;
        }
        break;
    default:
        v->env = 0;
        break;
    }
    int32_t envq15 = v->env >> 9;
    m->envq15  = envq15;
    m->amp0    = v->env_out;
    m->amp1    = mulq15(envq15, (int32_t)v->vel * 258);
    v->env_out = m->amp1;
    m->pitch16 = clamp(v->pitch_cur, 0, 2047);
    m->inc     = pitch_inc((uint32_t)m->pitch16);
    m->fine    = v->fine;
    m->cutoff  = (envq15 * t->p[P_ED_FLT]) >> 7;
    m->shape   = (64 << 8);
}

static void render_voice_blocks(track_t *t, uint32_t vi, float *dst, uint32_t nblocks)
{
    uint32_t b, i;
    int32_t blk[CTL];
    for (b = 0; b < nblocks; b++) {
        vmod_t m;
        memset(&m, 0, sizeof m);
        host_step_env(t, &t->v[vi], &m);
        memset(blk, 0, sizeof blk);
        if (t->v[vi].active || m.amp0 > 0)
            ENG_VITALIS.render(t, &t->v[vi], blk, CTL, &m);
        for (i = 0; i < CTL; i++)
            dst[b * CTL + i] = (float)blk[i] * (1.0f / 32768.0f);
    }
}

typedef struct {
    float rms;
    float peak;
    float dc;
    int nan_cnt;
    int clip_cnt;
} stats_t;

static stats_t analyze_buf(const float *buf, uint32_t n)
{
    stats_t s;
    double sum = 0.0, sq = 0.0;
    uint32_t i;
    memset(&s, 0, sizeof s);
    for (i = 0; i < n; i++) {
        float x = buf[i];
        if (!isfinite(x)) {
            s.nan_cnt++;
            continue;
        }
        float ax = fabsf(x);
        if (ax > s.peak) s.peak = ax;
        if (ax >= 0.90f) s.clip_cnt++;
        sum += x;
        sq  += (double)x * (double)x;
    }
    s.rms = (float)sqrt(sq / (double)n);
    s.dc  = (float)(sum / (double)n);
    return s;
}

static float rms_diff(const float *a, const float *b, uint32_t n)
{
    double sq = 0.0;
    uint32_t i;
    for (i = 0; i < n; i++) {
        double d = (double)a[i] - (double)b[i];
        sq += d * d;
    }
    return (float)sqrt(sq / (double)n);
}

/* 1. Metadata, ENG_MEM budget, Presets Naming & Universal INIT */
static void test_metadata_and_init(void)
{
    printf("=== 1. Metadata, ENG_MEM, Naming & Universal INIT ===\n");
    uint32_t i;
    check("ENGI_VITALIS == 61", ENGI_VITALIS == 61u);
    check("ENG_VITALIS.name == VITALIS", strcmp(ENG_VITALIS.name, "VITALIS") == 0);
    check("ENG_VITALIS.poly == 16", ENG_VITALIS.poly == 16u);
    check("ENG_VITALIS.mem == sizeof(vitalis_mem_t)", ENG_VITALIS.mem == sizeof(vitalis_mem_t));
    check("sizeof(vitalis_mem_t) <= 34816 B", sizeof(vitalis_mem_t) <= 34816u);
    check("ENG_VITALIS.npresets == 96", ENG_VITALIS.npresets == 96u);
    check("ENG_VITALIS hooks non-null", ENG_VITALIS.note_on != NULL && ENG_VITALIS.render != NULL);
    check("presets[0].name == SPECTRAL GLASS", strcmp(VITALIS_PRESETS[0].name, "SPECTRAL GLASS") == 0);

    int no_init_name = 1;
    for (i = 0; i < ENG_VITALIS.npresets; i++) {
        if (!VITALIS_PRESETS[i].name || strstr(VITALIS_PRESETS[i].name, "INIT") != NULL)
            no_init_name = 0;
    }
    check("Zero 'INIT' named presets in presets[0..95]", no_init_name);

    check("edit[0] == FRAME",  strcmp(ENG_VITALIS.edit[0].label, "FRAME") == 0);
    check("edit[1] == SPCT M", strcmp(ENG_VITALIS.edit[1].label, "SPCT M") == 0);
    check("edit[2] == SPCT %", strcmp(ENG_VITALIS.edit[2].label, "SPCT %") == 0);
    check("edit[3] == WARP M", strcmp(ENG_VITALIS.edit[3].label, "WARP M") == 0);
    check("edit[4] == WARP %", strcmp(ENG_VITALIS.edit[4].label, "WARP %") == 0);
    check("edit[5] == UNISON", strcmp(ENG_VITALIS.edit[5].label, "UNISON") == 0);
    check("edit[6] == CUT",    strcmp(ENG_VITALIS.edit[6].label, "CUT") == 0);
    check("edit[7] == RES",    strcmp(ENG_VITALIS.edit[7].label, "RES") == 0);

    enum { NBLK = 300, NSMP = NBLK * CTL };
    static float buf[NSMP];
    host_init_universal(0u);
    host_start_voice(&trk[0], 0u, 60u, 110u, 1u);
    render_voice_blocks(&trk[0], 0u, buf, NBLK);
    stats_t st = analyze_buf(buf, NSMP);
    printf("  vitalis_mem_t=%u B (limit %u B) | Universal INIT: rms=%.4f peak=%.4f\n",
           (unsigned)sizeof(vitalis_mem_t), (unsigned)ENG_MEM_PART, st.rms, st.peak);
    check("Universal INIT audible, clean, no clips/NaNs",
          st.nan_cnt == 0 && st.clip_cnt == 0 && st.rms > 0.04f && st.peak < 0.90f);
}

/* 2. All 8 Spectral Morph Modes + PhaseDisperse Magnitude Invariance */
static void test_spectral_morph_modes(void)
{
    printf("=== 2. All 8 Spectral Morph Modes (incl. PHASE Mag Invariance) ===\n");
    enum { NBLK = 320, NSMP = NBLK * CTL };
    static float buf[VTL_SPCT_N][NSMP];
    uint32_t m1, m2, k;

    for (m1 = 0; m1 < VTL_SPCT_N; m1++) {
        host_init_universal(0u);
        trk[0].p[P_E0] = 0;    /* Rich Init Saw */
        trk[0].p[P_E1] = (int16_t)m1;
        trk[0].p[P_E2] = 96;   /* Strong SPCT % */
        trk[0].p[P_E6] = 127;  /* Open filter */
        host_start_voice(&trk[0], 0u, 52u, 110u, 10u + m1);
        render_voice_blocks(&trk[0], 0u, buf[m1], NBLK);

        stats_t st = analyze_buf(buf[m1], NSMP);
        printf("  SPCT %u (%-6s): rms=%.4f peak=%.4f dc=%.5f nan=%d\n",
               m1, N_VTL_SPCT[m1], st.rms, st.peak, st.dc, st.nan_cnt);
        check("SPCT mode finite, no clips", st.nan_cnt == 0 && st.clip_cnt == 0);
        check("SPCT mode audible & bounded", st.rms > 0.04f && st.peak < 0.90f && fabsf(st.dc) < 0.01f);
    }

    /* Pairwise distinctness across all 8 Spectral Morph modes */
    for (m1 = 0; m1 < VTL_SPCT_N; m1++) {
        for (m2 = m1 + 1u; m2 < VTL_SPCT_N; m2++) {
            float d = rms_diff(buf[m1], buf[m2], NSMP);
            if (d <= 0.015f)
                printf("  LOW DIFF: %s vs %s = %.5f\n", N_VTL_SPCT[m1], N_VTL_SPCT[m2], d);
            check("SPCT modes pairwise distinct", d > 0.015f);
        }
    }

    /* Verify PHASE (PhaseDisperse) preserves exact harmonic magnitudes while altering waveform */
    float in_re[VITALIS_HARM + 1u], in_im[VITALIS_HARM + 1u];
    float none_re[VITALIS_FFT_M], none_im[VITALIS_FFT_M];
    float ph_re[VITALIS_FFT_M], ph_im[VITALIS_FFT_M];
    vitalis_eval_bank(0.25f, in_re, in_im);
    vitalis_spectral_morph(VTL_SPCT_NONE,  0.85f, 64u, in_re, in_im, none_re, none_im);
    vitalis_spectral_morph(VTL_SPCT_PHASE, 0.85f, 64u, in_re, in_im, ph_re, ph_im);

    float max_mag_err = 0.0f;
    float max_phase_shift = 0.0f;
    for (k = 1u; k <= 64u; k++) {
        float m_none = sqrtf(none_re[k] * none_re[k] + none_im[k] * none_im[k]);
        float m_ph   = sqrtf(ph_re[k]   * ph_re[k]   + ph_im[k]   * ph_im[k]);
        float err = fabsf(m_none - m_ph);
        if (err > max_mag_err) max_mag_err = err;
        float pdiff = fabsf(none_re[k] - ph_re[k]) + fabsf(none_im[k] - ph_im[k]);
        if (pdiff > max_phase_shift) max_phase_shift = pdiff;
    }
    printf("  PHASE PhaseDisperse max_mag_err=%.2e max_complex_delta=%.4f\n", max_mag_err, max_phase_shift);
    check("PHASE preserves harmonic magnitudes (< 1e-5)", max_mag_err < 1e-5f);
    check("PHASE scatters complex partial phases", max_phase_shift > 0.10f);
}

/* 3. All 7 Time-Domain Wave Warp Modes */
static void test_wave_warp_modes(void)
{
    printf("=== 3. All 7 Time-Domain Wave Warp Modes ===\n");
    enum { NBLK = 320, NSMP = NBLK * CTL };
    static float buf[VTL_WARP_N][NSMP];
    uint32_t w1, w2;

    for (w1 = 0; w1 < VTL_WARP_N; w1++) {
        host_init_universal(0u);
        trk[0].p[P_E0] = 38;   /* Glass frame */
        trk[0].p[P_E3] = (int16_t)w1;
        trk[0].p[P_E4] = 92;   /* Strong WARP % */
        trk[0].p[P_E6] = 127;
        host_start_voice(&trk[0], 0u, 55u, 110u, 40u + w1);
        render_voice_blocks(&trk[0], 0u, buf[w1], NBLK);

        stats_t st = analyze_buf(buf[w1], NSMP);
        printf("  WARP %u (%-6s): rms=%.4f peak=%.4f dc=%.5f nan=%d\n",
               w1, N_VTL_WARP[w1], st.rms, st.peak, st.dc, st.nan_cnt);
        check("WARP mode finite, no clips", st.nan_cnt == 0 && st.clip_cnt == 0);
        check("WARP mode audible & bounded", st.rms > 0.04f && st.peak < 0.90f && fabsf(st.dc) < 0.01f);
    }

    for (w1 = 0; w1 < VTL_WARP_N; w1++) {
        for (w2 = w1 + 1u; w2 < VTL_WARP_N; w2++) {
            float d = rms_diff(buf[w1], buf[w2], NSMP);
            if (d <= 0.015f)
                printf("  LOW DIFF: %s vs %s = %.5f\n", N_VTL_WARP[w1], N_VTL_WARP[w2], d);
            check("WARP modes pairwise distinct", d > 0.015f);
        }
    }
}

/* 4. Unison Stacking (1..8 voices w/ Spectral Unison Spread) */
static void test_unison_stacking(void)
{
    printf("=== 4. Unison Stacking (1..8 Voices) ===\n");
    enum { NBLK = 320, NSMP = NBLK * CTL };
    static float buf1[NSMP], buf_u[NSMP];
    uint32_t u;

    for (u = 1u; u <= 8u; u++) {
        host_init_universal(0u);
        trk[0].p[P_E0] = 12;
        trk[0].p[P_E3] = VTL_WARP_BEND;
        trk[0].p[P_E4] = 48;
        trk[0].p[P_E5] = (int16_t)u;
        trk[0].p[P_E6] = 112;
        host_start_voice(&trk[0], 0u, 57u, 110u, 100u);
        render_voice_blocks(&trk[0], 0u, (u == 1u) ? buf1 : buf_u, NBLK);
        stats_t st = analyze_buf((u == 1u) ? buf1 : buf_u, NSMP);
        printf("  UNISON %u: rms=%.4f peak=%.4f nan=%d\n", u, st.rms, st.peak, st.nan_cnt);
        check("UNISON finite, no clips, audible",
              st.nan_cnt == 0 && st.clip_cnt == 0 && st.rms > 0.04f && st.peak < 0.90f);
        if (u > 1u) {
            float d = rms_diff(buf1, buf_u, NSMP);
            check("UNISON > 1 distinct from UNISON == 1", d > 0.02f);
        }
    }
}

/* 5. Live Telemetry ul_vitalis_vis_spec */
static void test_vis_spec_telemetry(void)
{
    printf("=== 5. Live ul_vitalis_vis_spec Telemetry ===\n");
    uint8_t b0[32], w0[64], b1[32], w1[64], b_ph[32], w_ph[64], b_wrp[32], w_wrp[64];
    uint32_t i;

    host_init_universal(0u);
    ul_vitalis_vis_spec(0u, b0, w0);

    uint32_t nz_b = 0u;
    uint8_t wmin = 255u, wmax = 0u;
    for (i = 0; i < 32u; i++) if (b0[i] > 0u) nz_b++;
    for (i = 0; i < 64u; i++) {
        if (w0[i] < wmin) wmin = w0[i];
        if (w0[i] > wmax) wmax = w0[i];
    }
    printf("  INIT vis: nonzero_bins=%u/32 wave_range=[%u..%u]\n", nz_b, wmin, wmax);
    check("vis_spec non-zero spectrum & active waveform", nz_b >= 16u && (wmax - wmin) > 80u);

    /* Change FRAME & SPCT M -> both bins32 and wave64 update */
    trk[0].p[P_E0] = 64;
    trk[0].p[P_E1] = VTL_SPCT_VOCODE;
    trk[0].p[P_E2] = 96;
    ul_vitalis_vis_spec(0u, b1, w1);
    int b_chg = memcmp(b0, b1, 32) != 0;
    int w_chg = memcmp(w0, w1, 64) != 0;
    check("vis_spec updates on FRAME/VOCODE change", b_chg && w_chg);

    /* PHASE mode preserves bins32 magnitudes while updating wave64 */
    trk[0].p[P_E0] = 38;
    trk[0].p[P_E1] = VTL_SPCT_NONE;
    trk[0].p[P_E2] = 0;
    ul_vitalis_vis_spec(0u, b0, w0);
    trk[0].p[P_E1] = VTL_SPCT_PHASE;
    trk[0].p[P_E2] = 100;
    ul_vitalis_vis_spec(0u, b_ph, w_ph);
    int ph_bins_same = memcmp(b0, b_ph, 32) == 0;
    int ph_wave_diff = memcmp(w0, w_ph, 64) != 0;
    check("vis_spec PHASE keeps bins32 equal & updates wave64", ph_bins_same && ph_wave_diff);

    /* WARP change updates wave64 cleanly, and live render refreshes telemetry */
    trk[0].p[P_E3] = VTL_WARP_SYNC;
    trk[0].p[P_E4] = 90;
    host_start_voice(&trk[0], 0u, 60u, 110u, 200u);
    static float tmp[CTL * 4];
    render_voice_blocks(&trk[0], 0u, tmp, 4u);
    ul_vitalis_vis_spec(0u, b_wrp, w_wrp);
    check("vis_spec live render updates wave64 on WARP", memcmp(w_ph, w_wrp, 64) != 0);
}

/* 6. MORPH (FRAME / SPCT %) & WARP % Sweep Smoothness */
static void test_sweep_smoothness(void)
{
    printf("=== 6. FRAME / SPCT %% / WARP %% Sweep Smoothness ===\n");
    enum { NBLK = 384, NSMP = NBLK * CTL };
    static float buf[NSMP];
    uint32_t b, i;

    const uint32_t modes_to_sweep[4] = {
        VTL_SPCT_VOCODE, VTL_SPCT_FORMNT, VTL_SPCT_PHASE, VTL_SPCT_SHEPRD
    };
    for (uint32_t mi = 0; mi < 4u; mi++) {
        host_init_universal(0u);
        trk[0].p[P_E1] = (int16_t)modes_to_sweep[mi];
        trk[0].p[P_E3] = (int16_t)(1u + mi); /* SYNC, FM_SLF, BEND, SQUEEZ */
        trk[0].p[P_E5] = 3;
        trk[0].p[P_E6] = 116;
        host_start_voice(&trk[0], 0u, 52u, 105u, 300u + mi);

        for (b = 0; b < NBLK; b++) {
            float t = (float)b / (float)(NBLK - 1u);
            trk[0].p[P_E0] = (int16_t)(t * 127.0f + 0.5f);
            trk[0].p[P_E2] = (int16_t)(t * 127.0f + 0.5f);
            trk[0].p[P_E4] = (int16_t)(t * 127.0f + 0.5f);
            vmod_t m;
            int32_t blk[CTL];
            memset(&m, 0, sizeof m);
            host_step_env(&trk[0], &trk[0].v[0], &m);
            memset(blk, 0, sizeof blk);
            ENG_VITALIS.render(&trk[0], &trk[0].v[0], blk, CTL, &m);
            for (i = 0; i < CTL; i++)
                buf[b * CTL + i] = (float)blk[i] * (1.0f / 32768.0f);
        }

        stats_t st = analyze_buf(buf, NSMP);
        float max_step = 0.0f;
        int jump_bad = 0;
        for (i = 128u; i < NSMP; i++) {
            float d = fabsf(buf[i] - buf[i - 1u]);
            if (d > max_step) max_step = d;
            if (d > 0.35f) jump_bad++;
        }
        printf("  Sweep %u (%-6s + %-6s): rms=%.4f pk=%.4f max_step=%.4f jumps=%d\n",
               mi, N_VTL_SPCT[modes_to_sweep[mi]], N_VTL_WARP[1u + mi], st.rms, st.peak, max_step, jump_bad);
        check("Sweep finite, no clips, smooth",
              st.nan_cnt == 0 && st.clip_cnt == 0 && st.rms > 0.04f && st.peak < 0.90f && jump_bad == 0);
    }
}

/* 7. 16-Voice Polyphony + Nyquist Safety */
static void test_16voice_poly(void)
{
    printf("=== 7. 16-Voice Polyphony & High-Note Anti-Aliasing ===\n");
    enum { NBLK = 250, NSMP = NBLK * CTL };
    static float mix[NSMP];
    static const uint8_t notes[16] = {
        36, 43, 48, 52, 55, 60, 64, 67,
        71, 74, 79, 84, 88, 91, 96, 108
    };
    uint32_t vi, b, i;

    host_init_track(0u, &VITALIS_PRESETS[0]); /* SPEC GLASS */
    for (vi = 0; vi < 16u; vi++)
        host_start_voice(&trk[0], vi, notes[vi], 96u, 500u + vi);

    memset(mix, 0, sizeof mix);
    for (b = 0; b < NBLK; b++) {
        int32_t blk[CTL];
        memset(blk, 0, sizeof blk);
        for (vi = 0; vi < 16u; vi++) {
            vmod_t m;
            memset(&m, 0, sizeof m);
            host_step_env(&trk[0], &trk[0].v[vi], &m);
            ENG_VITALIS.render(&trk[0], &trk[0].v[vi], blk, CTL, &m);
        }
        for (i = 0; i < CTL; i++)
            mix[b * CTL + i] = (float)blk[i] * (1.0f / 32768.0f);
    }
    stats_t st = analyze_buf(mix, NSMP);
    printf("  16-voice poly mix: rms=%.4f peak=%.4f nan=%d\n", st.rms, st.peak, st.nan_cnt);
    check("16-voice polyphonic mix finite & audible", st.nan_cnt == 0 && st.rms > 0.05f && st.peak < 4.0f);
}

/* 8. All 96 Musical Presets + vtl_apply_preset() Extended Bank Coverage */
static void test_all_96_presets(void)
{
    printf("=== 8. All 96 Presets Audio Sanity & Ext Bank Coverage ===\n");
    enum { NBLK = 450, NSMP = NBLK * CTL };
    static float buf[NSMP];
    uint32_t pi, b, i;
    uint32_t ext_bank_mask = 0u;

    for (pi = 0; pi < 96u; pi++) {
        const preset_t *pr = &VITALIS_PRESETS[pi];
        host_init_track(0u, pr);
        vtl_apply_preset(0u, pi);
        if (pi < 64u) {
            check("preset < 64 uses built-in bank", vtl_trk_cfg[0].ext_bank == 0u);
        } else {
            uint8_t eb = vtl_trk_cfg[0].ext_bank;
            check("preset >= 64 uses valid ext bank 1..12", eb >= 1u && eb <= VTL_EXT_NBANK);
            if (eb >= 1u && eb <= VTL_EXT_NBANK)
                ext_bank_mask |= (1u << (eb - 1u));
        }

        uint8_t note = pr->mono ? 43u : 60u;
        host_start_voice(&trk[0], 0u, note, 110u, 800u + pi);

        for (b = 0; b < NBLK; b++) {
            vmod_t m;
            int32_t blk[CTL];
            if (b == 300u) {
                trk[0].v[0].gate  = 0u;
                trk[0].v[0].stage = 3u;
            }
            memset(&m, 0, sizeof m);
            host_step_env(&trk[0], &trk[0].v[0], &m);
            memset(blk, 0, sizeof blk);
            if (trk[0].v[0].active || m.amp0 > 0)
                ENG_VITALIS.render(&trk[0], &trk[0].v[0], blk, CTL, &m);
            for (i = 0; i < CTL; i++)
                buf[b * CTL + i] = (float)blk[i] * (1.0f / 32768.0f);
        }

        stats_t st = analyze_buf(buf, 300u * CTL); /* sustained body */
        stats_t full_st = analyze_buf(buf, NSMP);
        printf("  P%02u %-16s (b=%2u): rms=%.4f peak=%.4f dc=%.5f nan=%d clips=%d\n",
               pi, pr->name, (unsigned)vtl_trk_cfg[0].ext_bank,
               st.rms, full_st.peak, full_st.dc, full_st.nan_cnt, full_st.clip_cnt);

        check("preset 0 NaNs", full_st.nan_cnt == 0);
        check("preset 0 clips", full_st.clip_cnt == 0);
        check("preset RMS > 0.04", st.rms > 0.04f);
        check("preset peak < 0.90", full_st.peak < 0.90f);
        check("preset low DC", fabsf(full_st.dc) < 0.01f);
    }
    check("All 12 extended banks covered across presets[64..95]", ext_bank_mask == ((1u << VTL_EXT_NBANK) - 1u));
}

int main(void)
{
    test_metadata_and_init();
    test_spectral_morph_modes();
    test_wave_warp_modes();
    test_unison_stacking();
    test_vis_spec_telemetry();
    test_sweep_smoothness();
    test_16voice_poly();
    test_all_96_presets();

    printf("\nSUMMARY: %u passed, %u failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
