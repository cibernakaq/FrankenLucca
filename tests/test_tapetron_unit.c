/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Standalone Verification Suite for #85 TAPE-TRON (ENG_TAPETRON, ENGI_TAPETRON = 85u):
 *   1. Memory budget check (<= 34816 B) & 32 presets (ZERO "INIT")
 *   2. All 10 Tape Strips (0..9): non-silent, distinct RMS, zero NaN/clip, pitch C2/C4/C6
 *   3. A/B Crossfade (P_E2 = 0 vs 64 vs 127)
 *   4. 8-Second Finite Stop (TT_PLAY_8S_STOP) + Virtual Spring-Return Rewind on release
 *   5. Stochastic per-voice Wow & Flutter independence across polyphonic voices
 *   6. Velocity 30..127 scaling, Solo C4 peak < 0.48, and int32 wrapper parity
 *   7. All 32 Presets: Legato, Retrigger, 4-note Chord RMS (~ -17 LUFS pocket) + Sweep
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _MSC_VER
#pragma section(".pool", read, write)
#endif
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

#include "../firmware/src/core.h"
#include "../firmware/engines/src/dsp.c"
#include "../firmware/src/unleashed/unleashed_dsp.h"

#define ENG_MEM_PART 34816u
static union {
    uint64_t align;
    uint8_t b[ENG_MEM_PART];
} test_eng_mem[NPART];
#define ENG_MEM(p) ((void *)test_eng_mem[p].b)
#define ENG_MEM_FITS(name, size) _Static_assert((size) <= ENG_MEM_PART, name " state over ENG_MEM_PART")

#include "../firmware/src/unleashed/wave8/eng_tapetron.c"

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
    t->engine   = ENGI_TAPETRON;
    t->eng_req  = ENGI_TAPETRON;
    t->p[P_LEVEL] = 100;
    t->p[P_PAN]   = 0;
    t->p[P_FTYPE] = 0;
    for (i = 0u; i < 8u; i++)
        t->p[P_E0 + i] = pr->e[i];
    t->p[P_ATK]    = pr->env[0];
    t->p[P_DEC]    = pr->env[1];
    t->p[P_SUS]    = pr->env[2];
    t->p[P_REL]    = pr->env[3];
    t->p[P_ED_FLT] = pr->fenv;
    t->p[P_VOICE]  = pr->mono ? V_LEGATO : V_POLY;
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
    ENG_TAPETRON.note_on(t, v);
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
        break;
    }
    {
        int32_t next = v->env >> 9;
        m->amp0    = v->env_out;
        m->amp1    = next;
        v->env_out = next;
        m->envq15  = next;
    }
}

static void host_make_vmod(track_t *t, voice_t *v, vmod_t *m, int32_t cut_q8, int32_t fine)
{
    memset(m, 0, sizeof *m);
    host_step_env(t, v, m);
    m->pitch16 = clamp(v->pitch_cur, 0, 2047);
    m->inc     = pitch_inc((uint32_t)m->pitch16);
    m->fine    = fine;
    if (m->fine)
        m->inc += (uint32_t)((int32_t)(m->inc >> 12) * m->fine);
    m->cutoff = cut_q8 + ((m->envq15 * t->p[P_ED_FLT]) >> 7);
    m->shape  = 64 << 8;
}

static double estimate_f0_hz(const float *buf, uint32_t len, double f_expected)
{
    uint32_t lag_exp = (uint32_t)((double)FS / f_expected + 0.5);
    uint32_t lag_lo  = (lag_exp * 75u) / 100u;
    uint32_t lag_hi  = (lag_exp * 133u) / 100u;
    uint32_t start   = len / 2u;
    uint32_t win     = 1024u;
    uint32_t lag, best_lag = lag_exp;
    double best_r = -1e9;

    if (lag_lo < 8u) lag_lo = 8u;
    if (start + win + lag_hi + 2u >= len)
        win = (len > start + lag_hi + 6u) ? (len - start - lag_hi - 6u) : 256u;

    for (lag = lag_lo; lag <= lag_hi; lag++) {
        double num = 0.0, e0 = 0.0, e1 = 0.0;
        uint32_t k;
        for (k = 0u; k < win; k++) {
            double a = buf[start + k];
            double b = buf[start + k + lag];
            num += a * b;
            e0  += a * a;
            e1  += b * b;
        }
        {
            double r = num / (sqrt(e0 * e1) + 1e-12);
            if (r > best_r) {
                best_r = r;
                best_lag = lag;
            }
        }
    }
    {
        double r_vals[2] = { 0.0, 0.0 };
        int s_idx;
        for (s_idx = 0; s_idx < 2; s_idx++) {
            uint32_t l2 = (s_idx == 0) ? (best_lag - 1u) : (best_lag + 1u);
            double num = 0.0, e0 = 0.0, e1 = 0.0;
            uint32_t k;
            for (k = 0u; k < win; k++) {
                double a = buf[start + k];
                double b = buf[start + k + l2];
                num += a * b;
                e0  += a * a;
                e1  += b * b;
            }
            r_vals[s_idx] = num / (sqrt(e0 * e1) + 1e-12);
        }
        double denom = 2.0 * (r_vals[0] - 2.0 * best_r + r_vals[1]);
        double delta = (fabs(denom) > 1e-9) ? ((r_vals[0] - r_vals[1]) / denom) : 0.0;
        if (delta < -0.5) delta = -0.5;
        if (delta >  0.5) delta =  0.5;
        return (double)FS / ((double)best_lag + delta);
    }
}

static void test_all_10_strips(void)
{
    uint32_t s, b, i;
    float strip_first[TT_STRIP_N][CTL * 8u];

    printf("\n[1] Testing All 10 Tape Strips (0..9)...\n");
    for (s = 0u; s < TT_STRIP_N; s++) {
        preset_t pr = TAPETRON_PRESETS[0];
        track_t *t = &trk[0];
        double sq = 0.0, pk = 0.0;
        uint32_t nans = 0u, clips = 0u;
        pr.e[0] = (int16_t)s;
        pr.e[1] = (int16_t)s;
        pr.e[2] = 0;
        pr.e[4] = 0; /* zero wow for deterministic pitch check */
        host_init_track(0u, &pr);
        host_start_voice(t, 0u, 60u, 110u, 10u + s);
        for (b = 0u; b < 120u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            tapetron_render_f32(t, &t->v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++) {
                if (!isfinite(bl[i]) || !isfinite(br[i])) { nans++; continue; }
                double al = fabs((double)bl[i]), ar = fabs((double)br[i]);
                double am = al > ar ? al : ar;
                if (am > pk) pk = am;
                if (am >= 0.98) clips++;
                sq += 0.5 * ((double)bl[i] * bl[i] + (double)br[i] * br[i]);
                if (b >= 16u && b < 24u)
                    strip_first[s][(b - 16u) * CTL + i] = bl[i];
            }
        }
        double rms = sqrt(sq / (120.0 * CTL));
        printf("  Strip %u (%-12s): rms=%.4f pk=%.4f nan=%u clp=%u\n",
               s, N_TT_STRIP[s], rms, pk, nans, clips);
        check("Strip zero NaN", nans == 0u);
        check("Strip zero clip", clips == 0u);
        check("Strip non-silent (rms >= 0.07)", rms >= 0.07);
        check("Strip solo C4 peak < 0.48", pk < 0.48);
    }

    /* Verify distinctness across strips */
    for (s = 1u; s < TT_STRIP_N; s++) {
        double diff = 0.0;
        for (i = 0u; i < CTL * 8u; i++)
            diff += fabs((double)strip_first[s][i] - (double)strip_first[0][i]);
        diff /= (double)(CTL * 8u);
        check("Strip distinct from 3-VIOLINS", diff > 0.005);
    }
}

static void test_ab_crossfade(void)
{
    float buf_a[32u * CTL], buf_m[32u * CTL], buf_b[32u * CTL];
    uint32_t b, i;
    double d_am = 0.0, d_bm = 0.0, d_ab = 0.0;

    printf("\n[2] Testing A/B Strip Crossfade (P_E2 = 0, 64, 127)...\n");
    for (uint32_t mode = 0u; mode < 3u; mode++) {
        preset_t pr = TAPETRON_PRESETS[0];
        track_t *t = &trk[0];
        float *dst = (mode == 0u) ? buf_a : (mode == 1u ? buf_m : buf_b);
        pr.e[0] = TT_STRIP_0; /* 3-VIOLINS */
        pr.e[1] = TT_STRIP_1; /* MKII FLUTE */
        pr.e[2] = (mode == 0u) ? 0 : (mode == 1u ? 64 : 127);
        pr.e[4] = 0;
        pr.e[5] = 0;
        host_init_track(0u, &pr);
        host_start_voice(t, 0u, 60u, 108u, 100u);
        for (b = 0u; b < 32u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            tapetron_render_f32(t, &t->v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++)
                dst[b * CTL + i] = bl[i];
        }
    }
    for (i = 0u; i < 32u * CTL; i++) {
        d_am += fabs((double)buf_a[i] - (double)buf_m[i]);
        d_bm += fabs((double)buf_b[i] - (double)buf_m[i]);
        d_ab += fabs((double)buf_a[i] - (double)buf_b[i]);
    }
    d_am /= (32.0 * CTL);
    d_bm /= (32.0 * CTL);
    d_ab /= (32.0 * CTL);
    printf("  mean|A-B|=%.4f, mean|A-Mid|=%.4f, mean|B-Mid|=%.4f\n", d_ab, d_am, d_bm);
    check("A and B strips differ clearly", d_ab > 0.02);
    check("Mid blend differs from A and B", d_am > 0.01 && d_bm > 0.01);
}

static void test_8s_stop_and_spring_rewind(void)
{
    preset_t pr = TAPETRON_PRESETS[16]; /* 8S STOP VIOLINS */
    track_t *t = &trk[0];
    uint32_t b, i;
    /* 1 second = 44100 / 32 = 1378.125 blocks; 8.0s = 11025 blocks */
    uint32_t blk_1s = (uint32_t)FS / CTL;
    uint32_t blk_82s = (uint32_t)(8.2 * (double)FS / (double)CTL);
    uint32_t blk_805s = (uint32_t)(8.05 * (double)FS / (double)CTL);
    double rms_early = 0.0, rms_late = 0.0;

    printf("\n[3] Testing 8-Second Finite Stop + Virtual Spring-Return Rewind...\n");
    pr.e[7] = TT_PLAY_8S_STOP;
    pr.env[0] = 0; pr.env[2] = 127; pr.env[3] = 48;
    host_init_track(0u, &pr);
    host_start_voice(t, 0u, 60u, 110u, 200u);

    for (b = 0u; b < blk_82s; b++) {
        float bl[CTL] = {0}, br[CTL] = {0};
        vmod_t m;
        host_make_vmod(t, &t->v[0], &m, 0, 0);
        tapetron_render_f32(t, &t->v[0], bl, br, CTL, &m);
        if (b >= blk_1s && b < blk_1s + 300u) {
            for (i = 0u; i < CTL; i++) rms_early += (double)bl[i] * bl[i];
        } else if (b >= blk_805s) {
            for (i = 0u; i < CTL; i++) rms_late += (double)bl[i] * bl[i];
        }
    }
    rms_early = sqrt(rms_early / (300.0 * CTL));
    rms_late  = sqrt(rms_late / ((double)(blk_82s - blk_805s) * CTL));
    printf("  8S STOP: early(1s) rms=%.4f, past-8s rms=%.6f\n", rms_early, rms_late);
    check("8S STOP early audio active", rms_early >= 0.07);
    check("8S STOP cuts off cleanly past 8.0s", rms_late < 1e-4);

    /* Spring-return rewind test: hold 5.0s, release 0.25s (rewinds ~0.8s to ~4.2s),
     * then retrigger: it should now hit 8S STOP at ~3.8s instead of 8.0s! */
    uint32_t blk_50s = (uint32_t)(5.0 * (double)FS / (double)CTL);
    uint32_t blk_025s = (uint32_t)(0.25 * (double)FS / (double)CTL);
    uint32_t blk_41s = (uint32_t)(4.1 * (double)FS / (double)CTL);
    uint32_t blk_43s = (uint32_t)(4.3 * (double)FS / (double)CTL);
    host_init_track(0u, &pr);
    host_start_voice(t, 0u, 60u, 110u, 210u);
    for (b = 0u; b < blk_50s; b++) {
        float bl[CTL] = {0}, br[CTL] = {0};
        vmod_t m;
        host_make_vmod(t, &t->v[0], &m, 0, 0);
        tapetron_render_f32(t, &t->v[0], bl, br, CTL, &m);
    }
    t->v[0].gate = 0u;
    t->v[0].stage = 3u;
    for (b = 0u; b < blk_025s; b++) {
        float bl[CTL] = {0}, br[CTL] = {0};
        vmod_t m;
        host_make_vmod(t, &t->v[0], &m, 0, 0);
        tapetron_render_f32(t, &t->v[0], bl, br, CTL, &m);
    }
    /* Re-trigger mid-tape */
    host_start_voice(t, 0u, 60u, 110u, 211u);
    double rms_mid_after_retrig = 0.0, rms_past_mid_stop = 0.0;
    for (b = 0u; b < blk_43s; b++) {
        float bl[CTL] = {0}, br[CTL] = {0};
        vmod_t m;
        host_make_vmod(t, &t->v[0], &m, 0, 0);
        tapetron_render_f32(t, &t->v[0], bl, br, CTL, &m);
        if (b >= 300u && b < 700u) {
            for (i = 0u; i < CTL; i++) rms_mid_after_retrig += (double)bl[i] * bl[i];
        } else if (b >= blk_41s) {
            for (i = 0u; i < CTL; i++) rms_past_mid_stop += (double)bl[i] * bl[i];
        }
    }
    rms_mid_after_retrig = sqrt(rms_mid_after_retrig / (400.0 * CTL));
    rms_past_mid_stop = sqrt(rms_past_mid_stop / ((double)(blk_43s - blk_41s) * CTL));
    printf("  Spring Rewind: retrigger mid-tape rms=%.4f, stops early at ~4.1s rms=%.6f\n",
           rms_mid_after_retrig, rms_past_mid_stop);
    check("Spring rewind retrigger plays mid-tape", rms_mid_after_retrig >= 0.06);
    check("Spring rewind stops proportionally earlier", rms_past_mid_stop < 1e-4);
}

static void test_stochastic_per_voice_wow(void)
{
    preset_t pr = TAPETRON_PRESETS[24]; /* WARPED CASSETTE (high wow/flt) */
    track_t *t = &trk[0];
    uint32_t b, i;
    double diff_sum = 0.0;

    printf("\n[4] Testing Independent Per-Voice Stochastic Wow & Flutter...\n");
    pr.e[4] = 110;
    host_init_track(0u, &pr);
    host_start_voice(t, 0u, 60u, 108u, 301u);
    host_start_voice(t, 1u, 60u, 108u, 302u);

    for (b = 0u; b < 160u; b++) {
        float l0[CTL] = {0}, r0[CTL] = {0}, l1[CTL] = {0}, r1[CTL] = {0};
        vmod_t m0, m1;
        host_make_vmod(t, &t->v[0], &m0, 0, 0);
        host_make_vmod(t, &t->v[1], &m1, 0, 0);
        tapetron_render_f32(t, &t->v[0], l0, r0, CTL, &m0);
        tapetron_render_f32(t, &t->v[1], l1, r1, CTL, &m1);
        for (i = 0u; i < CTL; i++)
            diff_sum += fabs((double)l0[i] - (double)l1[i]);
    }
    diff_sum /= (160.0 * CTL);
    printf("  Voice 0 vs Voice 1 stochastic wow mean|delta|=%.5f\n", diff_sum);
    check("Voices have independent stochastic wow/flutter", diff_sum > 0.01);
}

static void test_pitch_vel_wrapper_and_all_presets(void)
{
    uint32_t i, b;
    double min_rms = 99.0, max_rms = 0.0, sum_rms = 0.0, global_peak = 0.0;
    uint32_t total_nans = 0u, total_clips = 0u;

    printf("\n[5] Pitch Accuracy (C2/C4/C6), Velocity, Wrapper & All 32 Presets...\n");
    for (i = 0u; i < ENG_TAPETRON.npresets; i++)
        check("No plain INIT preset", strcmp(TAPETRON_PRESETS[i].name, "INIT") != 0);

    {
        static const uint8_t notes[3] = { 36u, 60u, 84u };
        static const double exp_hz[3] = { 65.40639, 261.62557, 1046.50226 };
        uint32_t ni;
        for (ni = 0u; ni < 3u; ni++) {
            float buf[4096];
            track_t *t = &trk[0];
            preset_t pr = TAPETRON_PRESETS[0];
            pr.e[4] = 0; /* zero wow for exact pitch calibration test */
            host_init_track(0u, &pr);
            host_start_voice(t, 0u, notes[ni], 112u, 1u + ni);
            for (b = 0u; b < 4096u / CTL; b++) {
                float bl[CTL] = {0}, br[CTL] = {0};
                vmod_t m;
                host_make_vmod(t, &t->v[0], &m, 0, 0);
                tapetron_render_f32(t, &t->v[0], bl, br, CTL, &m);
                for (uint32_t k = 0u; k < CTL; k++)
                    buf[b * CTL + k] = 0.5f * (bl[k] + br[k]);
            }
            double f_meas = estimate_f0_hz(buf, 4096u, exp_hz[ni]);
            double cents = 1200.0 * log2(f_meas / exp_hz[ni]);
            printf("  note=%u exp=%.2f Hz meas=%.2f Hz err=%+.1f cents\n",
                   notes[ni], exp_hz[ni], f_meas, cents);
            check("Pitch within +-25 cents", fabs(cents) < 25.0);
        }
    }

    /* Velocity 30 vs 127 & solo C4 peak < 0.48 & wrapper parity */
    {
        track_t *t = &trk[0];
        double rms_30 = 0.0, rms_127 = 0.0, solo_c4_pk = 0.0;
        host_init_track(0u, &TAPETRON_PRESETS[0]);
        host_start_voice(t, 0u, 60u, 30u, 401u);
        for (b = 0u; b < 256u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            tapetron_render_f32(t, &t->v[0], bl, br, CTL, &m);
            for (uint32_t k = 0u; k < CTL; k++) rms_30 += (double)bl[k] * bl[k];
        }
        rms_30 = sqrt(rms_30 / (256.0 * CTL));

        host_init_track(0u, &TAPETRON_PRESETS[0]);
        host_start_voice(t, 0u, 60u, 127u, 402u);
        for (b = 0u; b < 256u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            tapetron_render_f32(t, &t->v[0], bl, br, CTL, &m);
            for (uint32_t k = 0u; k < CTL; k++) {
                double al = fabs((double)bl[k]), ar = fabs((double)br[k]);
                if (al > solo_c4_pk) solo_c4_pk = al;
                if (ar > solo_c4_pk) solo_c4_pk = ar;
                rms_127 += (double)bl[k] * bl[k];
            }
        }
        rms_127 = sqrt(rms_127 / (256.0 * CTL));
        printf("  vel=30 rms=%.4f, vel=127 rms=%.4f, solo C4 pk=%.4f\n", rms_30, rms_127, solo_c4_pk);
        check("Velocity 127 > Velocity 30 * 1.35", rms_127 > rms_30 * 1.35);
        check("Solo C4 peak < 0.48", solo_c4_pk < 0.48);

        /* int32 wrapper parity */
        int32_t out_i[CTL] = {0};
        float fl[CTL] = {0}, fr[CTL] = {0};
        vmod_t m1, m2;
        host_init_track(0u, &TAPETRON_PRESETS[0]);
        host_start_voice(t, 0u, 60u, 100u, 403u);
        for (b = 0u; b < 64u; b++) {
            host_make_vmod(t, &t->v[0], &m1, 0, 0);
            memset(out_i, 0, sizeof out_i);
            tapetron_render(t, &t->v[0], out_i, CTL, &m1);
        }
        host_init_track(0u, &TAPETRON_PRESETS[0]);
        host_start_voice(t, 0u, 60u, 100u, 403u);
        for (b = 0u; b < 64u; b++) {
            host_make_vmod(t, &t->v[0], &m2, 0, 0);
            memset(fl, 0, sizeof fl);
            memset(fr, 0, sizeof fr);
            tapetron_render_f32(t, &t->v[0], fl, fr, CTL, &m2);
        }
        double max_diff = 0.0;
        for (uint32_t k = 0u; k < CTL; k++) {
            double mf = 0.5 * ((double)fl[k] + (double)fr[k]);
            double mi = (double)out_i[k] / 32768.0;
            double d = fabs(mf - mi);
            if (d > max_diff) max_diff = d;
        }
        printf("  int32 wrapper vs float32 mid max_diff=%.6f\n", max_diff);
        check("int32 wrapper matches float32 mid within 1e-4", max_diff < 1e-4);
    }

    /* All 32 Presets */
    for (i = 0u; i < ENG_TAPETRON.npresets; i++) {
        const preset_t *pr = &TAPETRON_PRESETS[i];
        track_t *t = &trk[0];
        double sq_leg = 0.0, sq_ret = 0.0, sq_chd = 0.0, pk = 0.0;
        uint64_t n_leg = 0u, n_ret = 0u, n_chd = 0u;
        uint32_t nans = 0u, clips = 0u;
        uint8_t notes[4] = { 60u, 64u, 67u, 71u };
        if (strcmp(TAPETRON_CAT[i], "BASS") == 0) {
            notes[0] = 36u; notes[1] = 43u; notes[2] = 48u; notes[3] = 55u;
        }

        host_init_track(0u, pr);
        for (uint32_t k = 0u; k < 4u; k++) {
            host_start_voice(t, 0u, notes[k], 104u, 500u + k);
            for (b = 0u; b < 260u; b++) {
                float bl[CTL] = {0}, br[CTL] = {0};
                vmod_t m;
                if (b == 210u) { t->v[0].gate = 0u; t->v[0].stage = 3u; }
                host_make_vmod(t, &t->v[0], &m, 0, 0);
                tapetron_render_f32(t, &t->v[0], bl, br, CTL, &m);
                for (uint32_t s = 0u; s < CTL; s++) {
                    if (!isfinite(bl[s]) || !isfinite(br[s])) { nans++; continue; }
                    double al = fabs((double)bl[s]), ar = fabs((double)br[s]);
                    double am = al > ar ? al : ar;
                    if (am > pk) pk = am;
                    if (am >= 0.98) clips++;
                    sq_leg += 0.5 * ((double)bl[s] * bl[s] + (double)br[s] * br[s]);
                    n_leg++;
                }
            }
        }

        host_init_track(0u, pr);
        for (uint32_t k = 0u; k < 8u; k++) {
            host_start_voice(t, 0u, notes[k & 3u], 98u, 600u + k);
            for (b = 0u; b < 90u; b++) {
                float bl[CTL] = {0}, br[CTL] = {0};
                vmod_t m;
                if (b == 60u) { t->v[0].gate = 0u; t->v[0].stage = 3u; }
                host_make_vmod(t, &t->v[0], &m, 0, 0);
                tapetron_render_f32(t, &t->v[0], bl, br, CTL, &m);
                for (uint32_t s = 0u; s < CTL; s++) {
                    if (!isfinite(bl[s]) || !isfinite(br[s])) { nans++; continue; }
                    double al = fabs((double)bl[s]), ar = fabs((double)br[s]);
                    double am = al > ar ? al : ar;
                    if (am > pk) pk = am;
                    if (am >= 0.98) clips++;
                    sq_ret += 0.5 * ((double)bl[s] * bl[s] + (double)br[s] * br[s]);
                    n_ret++;
                }
            }
        }

        host_init_track(0u, pr);
        t->p[P_VOICE] = V_POLY;
        for (uint32_t k = 0u; k < 4u; k++)
            host_start_voice(t, k, notes[k], 96u, 700u + k);
        for (b = 0u; b < 360u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            if (b == 290u) {
                for (uint32_t k = 0u; k < 4u; k++) { t->v[k].gate = 0u; t->v[k].stage = 3u; }
            }
            for (uint32_t k = 0u; k < 4u; k++) {
                vmod_t m;
                host_make_vmod(t, &t->v[k], &m, 0, 0);
                tapetron_render_f32(t, &t->v[k], bl, br, CTL, &m);
            }
            for (uint32_t s = 0u; s < CTL; s++) {
                if (!isfinite(bl[s]) || !isfinite(br[s])) { nans++; continue; }
                double al = fabs((double)bl[s]), ar = fabs((double)br[s]);
                double am = al > ar ? al : ar;
                if (am > pk) pk = am;
                if (am >= 0.98) clips++;
                sq_chd += 0.5 * ((double)bl[s] * bl[s] + (double)br[s] * br[s]);
                n_chd++;
            }
        }

        double r_leg = sqrt(sq_leg / (double)n_leg);
        double r_ret = sqrt(sq_ret / (double)n_ret);
        double r_chd = sqrt(sq_chd / (double)n_chd);
        double avg_p = (r_leg + r_ret + r_chd) / 3.0;
        if (r_leg < min_rms) min_rms = r_leg;
        if (avg_p > max_rms) max_rms = avg_p;
        if (pk > global_peak) global_peak = pk;
        sum_rms += avg_p;
        total_nans += nans;
        total_clips += clips;

        printf("  P%02u %-16s [%-6s] leg=%.4f ret=%.4f chd=%.4f avg=%.4f pk=%.4f\n",
               i, pr->name, TAPETRON_CAT[i], r_leg, r_ret, r_chd, avg_p, pk);
        check("Preset zero NaN", nans == 0u);
        check("Preset zero clip", clips == 0u);
        check("Preset peak <= 0.55", pk <= 0.55);
        check("Preset avg RMS in 0.08..0.22", avg_p >= 0.08 && avg_p <= 0.22);
    }

    printf("Summary [TAPE-TRON]: presets=%u min_leg=%.4f avg_rms=%.4f max_avg=%.4f pk=%.4f nans=%u clips=%u\n",
           (unsigned)ENG_TAPETRON.npresets, min_rms, sum_rms / (double)ENG_TAPETRON.npresets,
           max_rms, global_peak, total_nans, total_clips);
}

int main(void)
{
    printf("=== #85 TAPE-TRON Standalone Verification Suite ===\n");
    printf("sizeof(tapetron_mem_t) = %u B (limit 34816 B)\n", (unsigned)sizeof(tapetron_mem_t));
    check("TAPE-TRON memory <= 34816 B", sizeof(tapetron_mem_t) <= 34816u);
    check("TAPE-TRON npresets == 32", ENG_TAPETRON.npresets == 32u);

    test_all_10_strips();
    test_ab_crossfade();
    test_8s_stop_and_spring_rewind();
    test_stochastic_per_voice_wow();
    test_pitch_vel_wrapper_and_all_presets();

    printf("\n=== TOTAL CHECKS: %u passed, %u failed ===\n", g_pass, g_fail);
    return (g_fail == 0u) ? 0 : 1;
}
