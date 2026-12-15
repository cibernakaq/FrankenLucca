/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Standalone Verification Suite for #86 COLLIDE-NL (ENG_COLLIDE_NL, ENGI_COLLIDE_NL = 86u):
 *   1. Memory budget check (<= 24576 B) & 32 presets (ZERO "INIT")
 *   2. All 6 topologies (0..5): non-silent, distinct RMS/waveforms, zero NaN/clip, solo peak < 0.55
 *   3. Nonlinear Duffing spring spectral shift (NL SPRING = 110 vs 0)
 *   4. Unilateral Bilbao collision barrier rattle difference (COLLISION = 115 vs 0)
 *   5. Extreme corner stress test (NL=127, COL=127, MASS=0/127, vel=127) + rapid 8-note chords/steals
 *   6. Live Sidechain ring (ul_trk_sc_ring) excitation raising RMS measurably
 *   7. Pitch tracking (C2/C4/C6), velocity scaling, & int32 render vs render_f32 wrapper parity
 *   8. All 32 presets: Legato, Staccato retrigger, 4-note Chord RMS (~0.10..0.25), 0 silent, 0 NaN/clip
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

#include "../firmware/src/unleashed/wave8/eng_collide_nl.c"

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
    memset(ul_trk_sc_ring, 0, sizeof ul_trk_sc_ring);
    memset(ul_trk_sc_valid, 0, sizeof ul_trk_sc_valid);
    t->engine   = ENGI_COLLIDE_NL;
    t->eng_req  = ENGI_COLLIDE_NL;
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
    ENG_COLLIDE_NL.note_on(t, v);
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

static double compute_spectral_centroid_hz(const float *buf, uint32_t n_fft)
{
    double num = 0.0, den = 0.0;
    uint32_t k, n;
    uint32_t half = n_fft / 2u;
    for (k = 1u; k < half; k++) {
        double re = 0.0, im = 0.0;
        double w = 2.0 * 3.14159265358979323846 * (double)k / (double)n_fft;
        for (n = 0u; n < n_fft; n++) {
            double hann = 0.5 * (1.0 - cos(2.0 * 3.14159265358979323846 * (double)n / (double)n_fft));
            double x = (double)buf[n] * hann;
            re += x * cos(w * (double)n);
            im -= x * sin(w * (double)n);
        }
        double mag = sqrt(re * re + im * im);
        double hz = (double)k * (double)FS / (double)n_fft;
        num += hz * mag;
        den += mag;
    }
    return (den > 1e-9) ? (num / den) : 0.0;
}

static void test_all_6_topologies(void)
{
    uint32_t tp, b, i;
    float topo_seg[N_COLLIDE_TOPO][CTL * 16u];

    printf("\n[1] Testing All 6 Topologies (0..5)...\n");
    for (tp = 0u; tp < N_COLLIDE_TOPO; tp++) {
        preset_t pr = COLLIDE_NL_PRESETS[0];
        track_t *t = &trk[0];
        double sq = 0.0, pk = 0.0;
        uint32_t nans = 0u, clips = 0u;
        pr.e[0] = (int16_t)tp;
        host_init_track(0u, &pr);
        host_start_voice(t, 0u, 57u, 112u, 10u + tp);
        for (b = 0u; b < 140u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            collide_nl_render_f32(t, &t->v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++) {
                if (!isfinite(bl[i]) || !isfinite(br[i])) { nans++; continue; }
                double al = fabs((double)bl[i]), ar = fabs((double)br[i]);
                double am = al > ar ? al : ar;
                if (am > pk) pk = am;
                if (am >= 0.98) clips++;
                sq += 0.5 * ((double)bl[i] * bl[i] + (double)br[i] * br[i]);
                if (b < 16u)
                    topo_seg[tp][b * CTL + i] = bl[i];
            }
        }
        double rms = sqrt(sq / (140.0 * CTL));
        printf("  Topo %u (%-8s): rms=%.4f pk=%.4f nan=%u clp=%u\n",
               tp, N_COLLIDE_TOPO_NAME[tp], rms, pk, nans, clips);
        check("Topology zero NaN", nans == 0u);
        check("Topology zero clip", clips == 0u);
        check("Topology non-silent (rms >= 0.08)", rms >= 0.08);
        check("Topology solo peak < 0.55", pk < 0.55);
    }

    for (tp = 1u; tp < N_COLLIDE_TOPO; tp++) {
        double diff = 0.0;
        for (i = 0u; i < CTL * 16u; i++)
            diff += fabs((double)topo_seg[tp][i] - (double)topo_seg[0][i]);
        diff /= (double)(CTL * 16u);
        check("Topology distinct from PLT-BAR", diff > 0.006);
    }
}

static void test_duffing_spectral_shift(void)
{
    float buf0[1024], buf110[1024];
    uint32_t b, i;
    double mean_delta = 0.0;

    printf("\n[2] Testing Cubic Duffing Spring Spectral Shift (NL SPRING = 110 vs 0)...\n");
    for (int mode = 0; mode < 2; mode++) {
        preset_t pr = COLLIDE_NL_PRESETS[1]; /* DUFFING MARIMBA */
        track_t *t = &trk[0];
        float *dst = (mode == 0) ? buf0 : buf110;
        pr.e[3] = (mode == 0) ? 0 : 110;
        pr.e[4] = 0; /* isolate pure Duffing spring */
        host_init_track(0u, &pr);
        host_start_voice(t, 0u, 60u, 120u, 100u + (uint32_t)mode);
        for (b = 0u; b < 32u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            collide_nl_render_f32(t, &t->v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++)
                dst[b * CTL + i] = 0.5f * (bl[i] + br[i]);
        }
    }
    for (i = 0u; i < 1024u; i++)
        mean_delta += fabs((double)buf110[i] - (double)buf0[i]);
    mean_delta /= 1024.0;
    double c0   = compute_spectral_centroid_hz(buf0, 1024u);
    double c110 = compute_spectral_centroid_hz(buf110, 1024u);
    printf("  NL=0 centroid=%.1f Hz, NL=110 centroid=%.1f Hz, mean|delta|=%.5f\n",
           c0, c110, mean_delta);
    check("Duffing NL=110 differs from NL=0", mean_delta > 0.008);
    check("Duffing NL=110 increases spectral centroid", c110 > c0 + 15.0);
}

static void test_collision_rattle(void)
{
    float buf0[2048], buf115[2048];
    uint32_t b, i;
    double mean_delta = 0.0, hf0 = 0.0, hf115 = 0.0;

    printf("\n[3] Testing Unilateral Bilbao Collision Barrier Rattle (COLLISION = 115 vs 0)...\n");
    for (int mode = 0; mode < 2; mode++) {
        preset_t pr = COLLIDE_NL_PRESETS[4]; /* AFRO RATTLE WIRE */
        track_t *t = &trk[0];
        float *dst = (mode == 0) ? buf0 : buf115;
        pr.e[3] = 24;
        pr.e[4] = (mode == 0) ? 0 : 115;
        host_init_track(0u, &pr);
        host_start_voice(t, 0u, 55u, 118u, 150u + (uint32_t)mode);
        for (b = 0u; b < 64u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            collide_nl_render_f32(t, &t->v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++)
                dst[b * CTL + i] = 0.5f * (bl[i] + br[i]);
        }
    }
    for (i = 1u; i < 2048u; i++) {
        mean_delta += fabs((double)buf115[i] - (double)buf0[i]);
        hf0   += fabs((double)buf0[i]   - (double)buf0[i - 1u]);
        hf115 += fabs((double)buf115[i] - (double)buf115[i - 1u]);
    }
    mean_delta /= 2047.0;
    printf("  COL=0 hf=%.5f, COL=115 hf=%.5f, mean|delta|=%.5f\n",
           hf0 / 2047.0, hf115 / 2047.0, mean_delta);
    check("COLLISION=115 differs clearly from COLLISION=0", mean_delta > 0.008);
    check("COLLISION=115 raises high-frequency rattle activity", hf115 > hf0 * 1.08);
}

static void test_extreme_stress_and_chords(void)
{
    uint32_t corner, b, k, s;
    uint32_t total_nans = 0u, total_clips = 0u;
    double max_pk = 0.0, max_steal_dv = 0.0;

    printf("\n[4] Extreme Corner Stress (NL=127, COL=127, MASS=0/127, vel=127) + 8-Note Chord/Steal...\n");
    for (corner = 0u; corner < 2u; corner++) {
        preset_t pr = COLLIDE_NL_PRESETS[31]; /* CHAOS BARRAGE */
        track_t *t = &trk[0];
        float prev_l = 0.0f, prev_r = 0.0f;
        int have_prev = 0;
        static const uint8_t notes[8] = { 36u, 43u, 48u, 55u, 60u, 64u, 67u, 74u };

        pr.e[1] = (corner == 0u) ? 0 : 127; /* MASS 0 and 127 */
        pr.e[2] = 127; /* STIFFNESS 127 */
        pr.e[3] = 127; /* NL SPRING 127 */
        pr.e[4] = 127; /* COLLISION 127 */
        pr.e[5] = 0;   /* DAMPING 0 (longest, hottest resonance) */
        host_init_track(0u, &pr);

        for (k = 0u; k < 8u; k++) {
            uint32_t slot = k % COLLIDE_POLY; /* triggers voice steals on k=6,7 */
            host_start_voice(t, slot, notes[k], 127u, 200u + k);
            for (b = 0u; b < 45u; b++) {
                float bl[CTL] = {0}, br[CTL] = {0};
                for (uint32_t vi = 0u; vi < COLLIDE_POLY; vi++) {
                    if (t->v[vi].active) {
                        vmod_t m;
                        host_make_vmod(t, &t->v[vi], &m, 0, 0);
                        collide_nl_render_f32(t, &t->v[vi], bl, br, CTL, &m);
                    }
                }
                for (s = 0u; s < CTL; s++) {
                    if (!isfinite(bl[s]) || !isfinite(br[s])) { total_nans++; continue; }
                    double al = fabs((double)bl[s]), ar = fabs((double)br[s]);
                    double am = al > ar ? al : ar;
                    if (am > max_pk) max_pk = am;
                    if (am >= 0.98) total_clips++;
                    if (have_prev) {
                        double dvl = fabs((double)bl[s] - (double)prev_l);
                        double dvr = fabs((double)br[s] - (double)prev_r);
                        double dv = dvl > dvr ? dvl : dvr;
                        if (dv > max_steal_dv) max_steal_dv = dv;
                    }
                    prev_l = bl[s];
                    prev_r = br[s];
                    have_prev = 1;
                }
            }
        }
    }
    printf("  Extreme corners + 8-note steals: pk=%.4f max_dv=%.4f nans=%u clips=%u\n",
           max_pk, max_steal_dv, total_nans, total_clips);
    check("Extreme stress zero NaN", total_nans == 0u);
    check("Extreme stress zero clip", total_clips == 0u);
    check("Extreme stress smooth max_dv < 0.70", max_steal_dv < 0.70);
}

static void test_sidechain_excitation(void)
{
    preset_t pr = COLLIDE_NL_PRESETS[8]; /* SIDECHAIN HULL */
    track_t *t = &trk[0];
    uint32_t b, i;
    double sq_off = 0.0, sq_on = 0.0;
    uint32_t n_eval = 0u;

    printf("\n[5] Testing ul_trk_sc_ring Live Sidechain Excitation...\n");
    /* Baseline: SC EXCITE = 0, track 1 silent */
    pr.e[6] = 0;
    host_init_track(0u, &pr);
    host_start_voice(t, 0u, 48u, 70u, 300u);
    for (b = 0u; b < 280u; b++) {
        float bl[CTL] = {0}, br[CTL] = {0};
        vmod_t m;
        host_make_vmod(t, &t->v[0], &m, 0, 0);
        collide_nl_render_f32(t, &t->v[0], bl, br, CTL, &m);
        if (b >= 160u) {
            for (i = 0u; i < CTL; i++) {
                sq_off += 0.5 * ((double)bl[i] * bl[i] + (double)br[i] * br[i]);
                n_eval++;
            }
        }
    }
    double rms_off = sqrt(sq_off / (double)n_eval);

    /* Sidechain Active: SC EXCITE = 112, track 1 pulsing external sub/audio into ul_trk_sc_ring[1] */
    pr.e[6] = 112;
    host_init_track(0u, &pr);
    host_start_voice(t, 0u, 48u, 70u, 301u);
    n_eval = 0u;
    for (b = 0u; b < 280u; b++) {
        float sc_blk[CTL], bl[CTL] = {0}, br[CTL] = {0};
        vmod_t m;
        for (i = 0u; i < CTL; i++) {
            double ph = (double)(b * CTL + i) * (2.0 * 3.14159265358979323846 * 130.81 / (double)FS);
            sc_blk[i] = (float)(0.85 * sin(ph));
        }
        ul_sc_write_block(1u, sc_blk, CTL);
        host_make_vmod(t, &t->v[0], &m, 0, 0);
        collide_nl_render_f32(t, &t->v[0], bl, br, CTL, &m);
        if (b >= 160u) {
            for (i = 0u; i < CTL; i++) {
                sq_on += 0.5 * ((double)bl[i] * bl[i] + (double)br[i] * br[i]);
                n_eval++;
            }
        }
    }
    double rms_on = sqrt(sq_on / (double)n_eval);
    printf("  Sidechain tail (b>=160): SC=0 rms=%.4f, SC=112 rms=%.4f (ratio=%.2fx)\n",
           rms_off, rms_on, rms_on / (rms_off + 1e-9));
    check("Sidechain excitation measurably raises RMS", rms_on > rms_off * 1.15 && rms_on > rms_off + 0.015);
}

static void test_pitch_vel_wrapper_and_all_presets(void)
{
    uint32_t i, b;
    double min_rms = 99.0, max_rms = 0.0, sum_rms = 0.0, global_peak = 0.0;
    uint32_t total_nans = 0u, total_clips = 0u;

    printf("\n[6] Pitch Calibration (C2/C4/C6), Velocity, Wrapper Parity & All 32 Presets...\n");
    for (i = 0u; i < ENG_COLLIDE_NL.npresets; i++)
        check("No plain INIT preset", strcmp(COLLIDE_NL_PRESETS[i].name, "INIT") != 0);

    {
        static const uint8_t notes[3] = { 36u, 60u, 84u };
        static const double exp_hz[3] = { 65.40639, 261.62557, 1046.50226 };
        uint32_t ni;
        for (ni = 0u; ni < 3u; ni++) {
            float buf[4096];
            track_t *t = &trk[0];
            preset_t pr = COLLIDE_NL_PRESETS[1]; /* DUFFING MARIMBA */
            pr.e[3] = 8;  /* low NL for linear pitch calibration */
            pr.e[4] = 0;
            pr.env[2] = 115;
            host_init_track(0u, &pr);
            host_start_voice(t, 0u, notes[ni], 100u, 1u + ni);
            for (b = 0u; b < 4096u / CTL; b++) {
                float bl[CTL] = {0}, br[CTL] = {0};
                vmod_t m;
                host_make_vmod(t, &t->v[0], &m, 0, 0);
                collide_nl_render_f32(t, &t->v[0], bl, br, CTL, &m);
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

    /* Velocity 30 vs 127, solo C4 peak < 0.55, and render vs render_f32 wrapper parity */
    {
        track_t *t = &trk[0];
        double rms_30 = 0.0, rms_127 = 0.0, solo_c4_pk = 0.0;
        host_init_track(0u, &COLLIDE_NL_PRESETS[0]);
        host_start_voice(t, 0u, 60u, 30u, 401u);
        for (b = 0u; b < 200u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            collide_nl_render_f32(t, &t->v[0], bl, br, CTL, &m);
            for (uint32_t k = 0u; k < CTL; k++) rms_30 += (double)bl[k] * bl[k];
        }
        rms_30 = sqrt(rms_30 / (200.0 * CTL));

        host_init_track(0u, &COLLIDE_NL_PRESETS[0]);
        host_start_voice(t, 0u, 60u, 127u, 402u);
        for (b = 0u; b < 200u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            collide_nl_render_f32(t, &t->v[0], bl, br, CTL, &m);
            for (uint32_t k = 0u; k < CTL; k++) {
                double al = fabs((double)bl[k]), ar = fabs((double)br[k]);
                if (al > solo_c4_pk) solo_c4_pk = al;
                if (ar > solo_c4_pk) solo_c4_pk = ar;
                rms_127 += (double)bl[k] * bl[k];
            }
        }
        rms_127 = sqrt(rms_127 / (200.0 * CTL));
        printf("  vel=30 rms=%.4f, vel=127 rms=%.4f, solo C4 pk=%.4f\n", rms_30, rms_127, solo_c4_pk);
        check("Velocity 127 > Velocity 30 * 1.40", rms_127 > rms_30 * 1.40);
        check("Solo C4 peak < 0.55", solo_c4_pk < 0.55);

        int32_t out_i[CTL] = {0};
        float fl[CTL] = {0}, fr[CTL] = {0};
        vmod_t m1, m2;
        host_init_track(0u, &COLLIDE_NL_PRESETS[0]);
        host_start_voice(t, 0u, 60u, 100u, 403u);
        for (b = 0u; b < 64u; b++) {
            host_make_vmod(t, &t->v[0], &m1, 0, 0);
            memset(out_i, 0, sizeof out_i);
            collide_nl_render(t, &t->v[0], out_i, CTL, &m1);
        }
        host_init_track(0u, &COLLIDE_NL_PRESETS[0]);
        host_start_voice(t, 0u, 60u, 100u, 403u);
        for (b = 0u; b < 64u; b++) {
            host_make_vmod(t, &t->v[0], &m2, 0, 0);
            memset(fl, 0, sizeof fl);
            memset(fr, 0, sizeof fr);
            collide_nl_render_f32(t, &t->v[0], fl, fr, CTL, &m2);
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
    for (i = 0u; i < ENG_COLLIDE_NL.npresets; i++) {
        const preset_t *pr = &COLLIDE_NL_PRESETS[i];
        track_t *t = &trk[0];
        double sq_leg = 0.0, sq_ret = 0.0, sq_chd = 0.0, pk = 0.0, max_dv = 0.0;
        uint64_t n_leg = 0u, n_ret = 0u, n_chd = 0u;
        uint32_t nans = 0u, clips = 0u;
        uint8_t notes[4] = { 60u, 64u, 67u, 71u };
        if (strcmp(COLLIDE_NL_CAT[i], "BASS") == 0) {
            notes[0] = 36u; notes[1] = 43u; notes[2] = 48u; notes[3] = 55u;
        }

        host_init_track(0u, pr);
        float prev_l = 0.0f, prev_r = 0.0f;
        int have_prev = 0;
        for (uint32_t k = 0u; k < 4u; k++) {
            host_start_voice(t, 0u, notes[k], 104u, 500u + k);
            for (b = 0u; b < 240u; b++) {
                float bl[CTL] = {0}, br[CTL] = {0};
                vmod_t m;
                if (b == 195u) { t->v[0].gate = 0u; t->v[0].stage = 3u; }
                host_make_vmod(t, &t->v[0], &m, 0, 0);
                collide_nl_render_f32(t, &t->v[0], bl, br, CTL, &m);
                for (uint32_t s = 0u; s < CTL; s++) {
                    if (!isfinite(bl[s]) || !isfinite(br[s])) { nans++; continue; }
                    double al = fabs((double)bl[s]), ar = fabs((double)br[s]);
                    double am = al > ar ? al : ar;
                    if (am > pk) pk = am;
                    if (am >= 0.98) clips++;
                    if (have_prev) {
                        double dvl = fabs((double)bl[s] - (double)prev_l);
                        double dvr = fabs((double)br[s] - (double)prev_r);
                        double dv = dvl > dvr ? dvl : dvr;
                        if (dv > max_dv) max_dv = dv;
                    }
                    prev_l = bl[s]; prev_r = br[s]; have_prev = 1;
                    sq_leg += 0.5 * ((double)bl[s] * bl[s] + (double)br[s] * br[s]);
                    n_leg++;
                }
            }
        }

        host_init_track(0u, pr);
        prev_l = prev_r = 0.0f; have_prev = 0;
        for (uint32_t k = 0u; k < 8u; k++) {
            host_start_voice(t, 0u, notes[k & 3u], 98u, 600u + k);
            for (b = 0u; b < 85u; b++) {
                float bl[CTL] = {0}, br[CTL] = {0};
                vmod_t m;
                if (b == 55u) { t->v[0].gate = 0u; t->v[0].stage = 3u; }
                host_make_vmod(t, &t->v[0], &m, 0, 0);
                collide_nl_render_f32(t, &t->v[0], bl, br, CTL, &m);
                for (uint32_t s = 0u; s < CTL; s++) {
                    if (!isfinite(bl[s]) || !isfinite(br[s])) { nans++; continue; }
                    double al = fabs((double)bl[s]), ar = fabs((double)br[s]);
                    double am = al > ar ? al : ar;
                    if (am > pk) pk = am;
                    if (am >= 0.98) clips++;
                    if (have_prev) {
                        double dvl = fabs((double)bl[s] - (double)prev_l);
                        double dvr = fabs((double)br[s] - (double)prev_r);
                        double dv = dvl > dvr ? dvl : dvr;
                        if (dv > max_dv) max_dv = dv;
                    }
                    prev_l = bl[s]; prev_r = br[s]; have_prev = 1;
                    sq_ret += 0.5 * ((double)bl[s] * bl[s] + (double)br[s] * br[s]);
                    n_ret++;
                }
            }
        }

        host_init_track(0u, pr);
        t->p[P_VOICE] = V_POLY;
        for (uint32_t k = 0u; k < 4u; k++)
            host_start_voice(t, k, notes[k], 96u, 700u + k);
        prev_l = prev_r = 0.0f; have_prev = 0;
        for (b = 0u; b < 320u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            if (b == 260u) {
                for (uint32_t k = 0u; k < 4u; k++) { t->v[k].gate = 0u; t->v[k].stage = 3u; }
            }
            for (uint32_t k = 0u; k < 4u; k++) {
                vmod_t m;
                host_make_vmod(t, &t->v[k], &m, 0, 0);
                collide_nl_render_f32(t, &t->v[k], bl, br, CTL, &m);
            }
            for (uint32_t s = 0u; s < CTL; s++) {
                if (!isfinite(bl[s]) || !isfinite(br[s])) { nans++; continue; }
                double al = fabs((double)bl[s]), ar = fabs((double)br[s]);
                double am = al > ar ? al : ar;
                if (am > pk) pk = am;
                if (am >= 0.98) clips++;
                if (have_prev) {
                    double dvl = fabs((double)bl[s] - (double)prev_l);
                    double dvr = fabs((double)br[s] - (double)prev_r);
                    double dv = dvl > dvr ? dvl : dvr;
                    if (dv > max_dv) max_dv = dv;
                }
                prev_l = bl[s]; prev_r = br[s]; have_prev = 1;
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

        printf("  P%02u %-20s [%-5s] leg=%.4f ret=%.4f chd=%.4f avg=%.4f pk=%.4f dv=%.4f\n",
               i, pr->name, COLLIDE_NL_CAT[i], r_leg, r_ret, r_chd, avg_p, pk, max_dv);
        check("Preset zero NaN", nans == 0u);
        check("Preset zero clip", clips == 0u);
        check("Preset peak <= 0.65", pk <= 0.65);
        check("Preset max_dv < 0.70", max_dv < 0.70);
        check("Preset avg RMS in 0.10..0.25", avg_p >= 0.10 && avg_p <= 0.25);
    }

    printf("Summary [COLLIDE-NL]: presets=%u min_leg=%.4f avg_rms=%.4f max_avg=%.4f pk=%.4f nans=%u clips=%u\n",
           (unsigned)ENG_COLLIDE_NL.npresets, min_rms, sum_rms / (double)ENG_COLLIDE_NL.npresets,
           max_rms, global_peak, total_nans, total_clips);
}

int main(void)
{
    printf("=== #86 COLLIDE-NL Standalone Verification Suite ===\n");
    printf("sizeof(collide_nl_part_t) = %u B (limit 24576 B)\n", (unsigned)sizeof(collide_nl_part_t));
    check("COLLIDE-NL memory <= 24576 B", sizeof(collide_nl_part_t) <= 24576u);
    check("COLLIDE-NL npresets == 32", ENG_COLLIDE_NL.npresets == 32u);

    test_all_6_topologies();
    test_duffing_spectral_shift();
    test_collision_rattle();
    test_extreme_stress_and_chords();
    test_sidechain_excitation();
    test_pitch_vel_wrapper_and_all_presets();

    printf("\n=== TOTAL CHECKS: %u passed, %u failed ===\n", g_pass, g_fail);
    return (g_fail == 0u) ? 0 : 1;
}
