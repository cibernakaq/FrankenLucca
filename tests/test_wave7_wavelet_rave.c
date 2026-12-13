/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Standalone Verification Suite for Wave 7 Frontier Float32 Engines:
 *   - #83 WAVELET (ENG_WAVELET, ENGI_WAVELET = 83u)
 *   - #84 RAVE-AI (ENG_RAVE_AI, ENGI_RAVE_AI = 84u)
 *
 * Audits:
 *   1. Struct memory budgets (<= 16384 B per part, well within ENG_MEM_PART = 34816 B)
 *   2. Pitch accuracy across C2 (36), C4 (60), C6 (84)
 *   3. Velocity 30..127 scaling + solo C4 peak <= 0.44 + int32 wrapper mid/side parity
 *   4. All 26 presets per engine (no "INIT"): Legato, Retrigger, 4-note Chord
 *      (RMS ~ 0.08..0.22, peak <= 0.55, 0 NaN/clip/silent)
 *   5. Extreme parameter sweep & continuous vibrato stability
 *   6. RAVE-AI external LiteRT hook API: ul_rave_inject_latent() / ul_rave_read_latent()
 *      seqlock parity, audible timbre shift, and NaN/Inf/out-of-range clamping safety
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

/* Standalone host ENG_MEM pool matching firmware/src/engines.c without modifying engines.c */
#define ENG_MEM_PART 34816u
static union {
    uint64_t align;
    uint8_t b[ENG_MEM_PART];
} test_eng_mem[NPART];
#define ENG_MEM(p) ((void *)test_eng_mem[p].b)
#define ENG_MEM_FITS(name, size) _Static_assert((size) <= ENG_MEM_PART, name " state over ENG_MEM_PART")

#include "../firmware/src/unleashed/wave7/eng_wavelet.c"
#include "../firmware/src/unleashed/wave7/eng_rave_ai.c"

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

static void host_init_track(uint32_t ti, uint32_t eng_id, const preset_t *pr)
{
    track_t *t = &trk[ti];
    uint32_t i;
    memset(t, 0, sizeof *t);
    memset(test_eng_mem[ti % NPART].b, 0, ENG_MEM_PART);
    t->engine   = (uint8_t)eng_id;
    t->eng_req  = (uint8_t)eng_id;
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

static void host_start_voice(const engine_t *eng, track_t *t, uint32_t vi, uint8_t note, uint8_t vel, uint32_t age)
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
    eng->note_on(t, v);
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

typedef void (*render_f32_fn_t)(track_t *, voice_t *, float *, float *, uint32_t, const vmod_t *);

static double estimate_f0_hz(const float *buf, uint32_t len, double f_expected)
{
    uint32_t lag_exp = (uint32_t)((double)FS / f_expected + 0.5);
    uint32_t lag_lo  = (lag_exp * 75u) / 100u;
    uint32_t lag_hi  = (lag_exp * 133u) / 100u;
    uint32_t start   = len / 2u;
    uint32_t win     = 1024u;
    uint32_t lag, best_lag = lag_exp;
    double best_r = -1e9, r_prev = 0.0, r_next = 0.0;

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
        r_prev = r_vals[0];
        r_next = r_vals[1];
        double denom = 2.0 * (r_prev - 2.0 * best_r + r_next);
        double delta = (fabs(denom) > 1e-9) ? ((r_prev - r_next) / denom) : 0.0;
        if (delta < -0.5) delta = -0.5;
        if (delta >  0.5) delta =  0.5;
        return (double)FS / ((double)best_lag + delta);
    }
}

static void render_preset_audit(const engine_t *eng, uint32_t eng_id, render_f32_fn_t fn,
                                uint32_t pi, int is_bass,
                                double *out_rms_leg, double *out_rms_ret, double *out_rms_chd,
                                double *out_peak, double *out_dc,
                                uint32_t *out_nans, uint32_t *out_clips)
{
    const preset_t *pr = &eng->presets[pi];
    track_t *t = &trk[0];
    uint8_t mel_notes[4];
    uint32_t b, i, k;
    double sq_leg = 0.0, sq_ret = 0.0, sq_chd = 0.0;
    double sum_dc = 0.0, pk = 0.0;
    uint64_t n_leg = 0u, n_ret = 0u, n_chd = 0u;
    uint32_t nans = 0u, clips = 0u;

    if (is_bass) {
        mel_notes[0] = 36u; mel_notes[1] = 43u; mel_notes[2] = 48u; mel_notes[3] = 43u;
    } else {
        mel_notes[0] = 60u; mel_notes[1] = 64u; mel_notes[2] = 67u; mel_notes[3] = 71u;
    }

    host_init_track(0u, eng_id, pr);

    /* Phase 1: Legato melody (4 notes x 300 blocks) */
    for (k = 0u; k < 4u; k++) {
        host_start_voice(eng, t, 0u, mel_notes[k], 104u, 10u + k);
        for (b = 0u; b < 300u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            if (b == 240u) {
                t->v[0].gate = 0u;
                t->v[0].stage = 3u;
            }
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            fn(t, &t->v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++) {
                if (!isfinite(bl[i]) || !isfinite(br[i])) {
                    nans++;
                    continue;
                }
                double s = 0.5 * ((double)bl[i] + (double)br[i]);
                double al = fabs((double)bl[i]), ar = fabs((double)br[i]);
                double am = al > ar ? al : ar;
                if (am > pk) pk = am;
                if (am >= 0.98) clips++;
                sq_leg += 0.5 * ((double)bl[i] * bl[i] + (double)br[i] * br[i]);
                sum_dc += s;
                n_leg++;
            }
        }
    }

    /* Phase 2: Rapid staccato retriggers */
    host_init_track(0u, eng_id, pr);
    for (k = 0u; k < 8u; k++) {
        host_start_voice(eng, t, 0u, mel_notes[k & 3u], 98u, 100u + k);
        for (b = 0u; b < 110u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            if (b == 70u) {
                t->v[0].gate = 0u;
                t->v[0].stage = 3u;
            }
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            fn(t, &t->v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++) {
                if (!isfinite(bl[i]) || !isfinite(br[i])) {
                    nans++;
                    continue;
                }
                double al = fabs((double)bl[i]), ar = fabs((double)br[i]);
                double am = al > ar ? al : ar;
                if (am > pk) pk = am;
                if (am >= 0.98) clips++;
                sq_ret += 0.5 * ((double)bl[i] * bl[i] + (double)br[i] * br[i]);
                n_ret++;
            }
        }
    }

    /* Phase 3: 4-note polyphonic chord */
    host_init_track(0u, eng_id, pr);
    t->p[P_VOICE] = V_POLY;
    {
        uint8_t chd[4];
        chd[0] = is_bass ? 36u : 60u;
        chd[1] = is_bass ? 43u : 64u;
        chd[2] = is_bass ? 48u : 67u;
        chd[3] = is_bass ? 55u : 71u;
        for (k = 0u; k < 4u; k++)
            host_start_voice(eng, t, k, chd[k], 96u, 300u + k);
        for (b = 0u; b < 420u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            if (b == 340u) {
                for (k = 0u; k < 4u; k++) {
                    t->v[k].gate = 0u;
                    t->v[k].stage = 3u;
                }
            }
            for (k = 0u; k < 4u; k++) {
                vmod_t m;
                host_make_vmod(t, &t->v[k], &m, 0, 0);
                fn(t, &t->v[k], bl, br, CTL, &m);
            }
            for (i = 0u; i < CTL; i++) {
                if (!isfinite(bl[i]) || !isfinite(br[i])) {
                    nans++;
                    continue;
                }
                double al = fabs((double)bl[i]), ar = fabs((double)br[i]);
                double am = al > ar ? al : ar;
                if (am > pk) pk = am;
                if (am >= 0.98) clips++;
                sq_chd += 0.5 * ((double)bl[i] * bl[i] + (double)br[i] * br[i]);
                n_chd++;
            }
        }
    }

    *out_rms_leg = sqrt(sq_leg / (double)(n_leg ? n_leg : 1u));
    *out_rms_ret = sqrt(sq_ret / (double)(n_ret ? n_ret : 1u));
    *out_rms_chd = sqrt(sq_chd / (double)(n_chd ? n_chd : 1u));
    *out_peak    = pk;
    *out_dc      = sum_dc / (double)(n_leg ? n_leg : 1u);
    *out_nans    = nans;
    *out_clips   = clips;
}

static void audit_engine(const char *tag, const engine_t *eng, uint32_t eng_id,
                         render_f32_fn_t fn, const char *const *cats,
                         uint32_t pitch_pi)
{
    uint32_t i, b;
    double min_rms = 99.0, max_rms = 0.0, sum_rms = 0.0, global_peak = 0.0;
    uint32_t total_nans = 0u, total_clips = 0u;

    printf("\n=== %s ===\n", tag);

    /* Ensure no "INIT" preset */
    for (i = 0u; i < eng->npresets; i++) {
        check("No INIT preset", strcmp(eng->presets[i].name, "INIT") != 0);
    }

    /* 1. Pitch Accuracy across C2 (36), C4 (60), C6 (84) */
    printf("[1] Pitch Accuracy (C2=65.41 Hz, C4=261.63 Hz, C6=1046.50 Hz)...\n");
    {
        static const uint8_t notes[3] = { 36u, 60u, 84u };
        static const double exp_hz[3] = { 65.40639, 261.62557, 1046.50226 };
        uint32_t ni;
        for (ni = 0u; ni < 3u; ni++) {
            float buf[4096];
            track_t *t = &trk[0];
            host_init_track(0u, eng_id, &eng->presets[pitch_pi]);
            host_start_voice(eng, t, 0u, notes[ni], 112u, 1u + ni);
            for (b = 0u; b < 4096u / CTL; b++) {
                float bl[CTL] = {0}, br[CTL] = {0};
                vmod_t m;
                host_make_vmod(t, &t->v[0], &m, 0, 0);
                fn(t, &t->v[0], bl, br, CTL, &m);
                for (i = 0u; i < CTL; i++)
                    buf[b * CTL + i] = 0.5f * (bl[i] + br[i]);
            }
            {
                double f_meas = estimate_f0_hz(buf, 4096u, exp_hz[ni]);
                double cents = 1200.0 * log2(f_meas / exp_hz[ni]);
                printf("  note=%u exp=%.2f Hz meas=%.2f Hz err=%+.1f cents\n",
                       notes[ni], exp_hz[ni], f_meas, cents);
                check("Pitch within +-25 cents", fabs(cents) < 25.0);
            }
        }
    }

    /* 2. Velocity 30..127, Solo C4 peak <= 0.44, and int32 wrapper parity */
    printf("[2] Velocity 30..127, Solo C4 Peak & int32 Wrapper Parity...\n");
    {
        track_t *t = &trk[0];
        double rms_30 = 0.0, rms_127 = 0.0, solo_c4_pk = 0.0;

        host_init_track(0u, eng_id, &eng->presets[0]);
        host_start_voice(eng, t, 0u, 60u, 30u, 11u);
        for (b = 0u; b < 256u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            fn(t, &t->v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++)
                rms_30 += (double)bl[i] * bl[i];
        }
        rms_30 = sqrt(rms_30 / (256.0 * CTL));

        host_init_track(0u, eng_id, &eng->presets[0]);
        host_start_voice(eng, t, 0u, 60u, 127u, 12u);
        for (b = 0u; b < 256u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            fn(t, &t->v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++) {
                double al = fabs((double)bl[i]), ar = fabs((double)br[i]);
                if (al > solo_c4_pk) solo_c4_pk = al;
                if (ar > solo_c4_pk) solo_c4_pk = ar;
                rms_127 += (double)bl[i] * bl[i];
            }
        }
        rms_127 = sqrt(rms_127 / (256.0 * CTL));

        printf("  vel=30 rms=%.4f, vel=127 rms=%.4f, solo C4 peak=%.4f\n", rms_30, rms_127, solo_c4_pk);
        check("Velocity 127 > Velocity 30 * 1.35", rms_127 > rms_30 * 1.35);
        check("Solo C4 pre-limiter peak <= 0.44", solo_c4_pk <= 0.44);

        /* int32 wrapper parity check */
        int32_t out_i[CTL] = {0};
        float fl[CTL] = {0}, fr[CTL] = {0};
        vmod_t m1, m2;

        host_init_track(0u, eng_id, &eng->presets[0]);
        host_start_voice(eng, t, 0u, 60u, 100u, 55u);
        for (b = 0u; b < 64u; b++) {
            host_make_vmod(t, &t->v[0], &m1, 0, 0);
            memset(out_i, 0, sizeof out_i);
            eng->render(t, &t->v[0], out_i, CTL, &m1);
        }
        host_init_track(0u, eng_id, &eng->presets[0]);
        host_start_voice(eng, t, 0u, 60u, 100u, 55u);
        for (b = 0u; b < 64u; b++) {
            host_make_vmod(t, &t->v[0], &m2, 0, 0);
            memset(fl, 0, sizeof fl);
            memset(fr, 0, sizeof fr);
            fn(t, &t->v[0], fl, fr, CTL, &m2);
        }
        {
            double max_diff = 0.0;
            for (i = 0u; i < CTL; i++) {
                double mf = 0.5 * ((double)fl[i] + (double)fr[i]);
                double mi = (double)out_i[i] / 32768.0;
                double d = fabs(mf - mi);
                if (d > max_diff) max_diff = d;
            }
            printf("  int32 wrapper vs float32 mid parity max_diff=%.6f\n", max_diff);
            check("int32 wrapper matches float32 mid within 1e-4", max_diff < 1e-4);
        }
    }

    /* 3. All 26 Presets RMS, Peak & Zero-NaN/Clip Audit */
    printf("[3] All-%u-Preset Legato / Retrigger / 4-Note Chord RMS Audit...\n", (unsigned)eng->npresets);
    for (i = 0u; i < eng->npresets; i++) {
        double r_leg, r_ret, r_chd, pk, dc;
        uint32_t nans, clips;
        int is_bass = (strcmp(cats[i], "BASS") == 0);
        render_preset_audit(eng, eng_id, fn, i, is_bass,
                            &r_leg, &r_ret, &r_chd, &pk, &dc, &nans, &clips);
        {
            double avg_p = (r_leg + r_ret + r_chd) / 3.0;
            if (r_leg < min_rms) min_rms = r_leg;
            if (r_chd > max_rms) max_rms = r_chd;
            if (r_leg > max_rms) max_rms = r_leg;
            if (pk > global_peak) global_peak = pk;
            sum_rms += avg_p;
            total_nans += nans;
            total_clips += clips;

            printf("  P%02u %-13s [%-6s] leg=%.4f ret=%.4f chd=%.4f avg=%.4f pk=%.4f dc=%+.5f nan=%u clp=%u\n",
                   i, eng->presets[i].name, cats[i],
                   r_leg, r_ret, r_chd, avg_p, pk, dc, nans, clips);

            check("Preset zero NaN", nans == 0u);
            check("Preset zero clip", clips == 0u);
            check("Preset peak <= 0.55", pk <= 0.55);
            check("Preset legato non-silent (>= 0.06)", r_leg >= 0.06);
            check("Preset avg RMS in 0.08..0.22", avg_p >= 0.08 && avg_p <= 0.22);
        }
    }

    /* 4. Extreme Parameter Sweep & Vibrato Stability */
    printf("[4] Extreme Parameter Sweep & Vibrato Stability...\n");
    {
        track_t *t = &trk[0];
        uint32_t nan_s = 0u, clp_s = 0u;
        double max_jump = 0.0, prev_s = 0.0;
        host_init_track(0u, eng_id, &eng->presets[0]);
        host_start_voice(eng, t, 0u, 60u, 118u, 700u);
        for (b = 0u; b < 600u; b++) {
            float u = (float)b / 599.0f;
            int16_t sweep = (int16_t)(u * 127.0f);
            int16_t bisweep = (int16_t)(u * 127.0f - 64.0f);
            t->p[P_E0] = (int16_t)((b / 75u) % (eng->edit[0].max + 1));
            t->p[P_E1] = (eng->edit[1].min < 0) ? bisweep : sweep;
            t->p[P_E2] = (eng->edit[2].min < 0) ? bisweep : sweep;
            t->p[P_E3] = (int16_t)(127 - sweep);
            t->p[P_E4] = sweep;
            t->p[P_E5] = sweep;
            t->p[P_E6] = (eng->edit[6].min < 0) ? bisweep : sweep;
            t->p[P_E7] = sweep;
            t->at = (uint8_t)sweep;
            t->mw = (uint8_t)sweep;
            {
                int32_t vib = (int32_t)(95.0 * sin(2.0 * 3.14159265358979 * 5.8 * (double)b * CTL / (double)FS));
                float bl[CTL] = {0}, br[CTL] = {0};
                vmod_t m;
                host_make_vmod(t, &t->v[0], &m, (int32_t)((u - 0.5f) * 32.0f * 256.0f), vib);
                fn(t, &t->v[0], bl, br, CTL, &m);
                for (i = 0u; i < CTL; i++) {
                    if (!isfinite(bl[i]) || !isfinite(br[i])) {
                        nan_s++;
                        continue;
                    }
                    if (fabs((double)bl[i]) >= 0.98 || fabs((double)br[i]) >= 0.98)
                        clp_s++;
                    if (b > 32u) {
                        double d = fabs((double)bl[i] - prev_s);
                        if (d > max_jump) max_jump = d;
                    }
                    prev_s = (double)bl[i];
                }
            }
        }
        printf("  Sweep: nans=%u clips=%u max_step_jump=%.4f\n", nan_s, clp_s, max_jump);
        check("Sweep zero NaN", nan_s == 0u);
        check("Sweep zero clip", clp_s == 0u);
        check("Sweep max adjacent step jump < 0.35", max_jump < 0.35);
    }

    printf("Summary [%s]: presets=%u min_rms=%.4f avg_rms=%.4f max_rms=%.4f peak=%.4f nans=%u clips=%u\n",
           eng->name, (unsigned)eng->npresets, min_rms, sum_rms / (double)eng->npresets,
           max_rms, global_peak, total_nans, total_clips);
}

static void test_rave_external_latent_hook(void)
{
    track_t *t = &trk[0];
    float read_z[8] = {0};
    uint32_t seq0, seq1, seq2, b, i;
    double sum_diff = 0.0, max_pk = 0.0;
    uint32_t nans = 0u, clips = 0u;
    float base_buf[64 * CTL];
    float ext_buf[64 * CTL];

    printf("\n=== #84 RAVE-AI External LiteRT Hook API Audit ===\n");

    /* Baseline render without external latent injection */
    ul_rave_inject_latent(0u, NULL, 0u);
    seq0 = ul_rave_read_latent(0u, read_z);
    host_init_track(0u, ENGI_RAVE_AI, &ENG_RAVE_AI.presets[0]);
    host_start_voice(&ENG_RAVE_AI, t, 0u, 60u, 110u, 801u);
    for (b = 0u; b < 64u; b++) {
        float bl[CTL] = {0}, br[CTL] = {0};
        vmod_t m;
        host_make_vmod(t, &t->v[0], &m, 0, 0);
        rave_ai_render_f32(t, &t->v[0], bl, br, CTL, &m);
        for (i = 0u; i < CTL; i++)
            base_buf[b * CTL + i] = bl[i];
    }

    /* Inject distinct external latent vector */
    {
        const float z_inj[8] = { 2.4f, -2.1f, 1.8f, 2.5f, 1.4f, -1.6f, 1.9f, -1.2f };
        ul_rave_inject_latent(0u, z_inj, 8u);
        seq1 = ul_rave_read_latent(0u, read_z);
        printf("  seq0=%u -> seq1=%u, read_z=[%.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f]\n",
               seq0, seq1, read_z[0], read_z[1], read_z[2], read_z[3],
               read_z[4], read_z[5], read_z[6], read_z[7]);
        check("External latent seq increments by 2", seq1 == seq0 + 2u);
        check("External latent values match within 1e-6",
              fabs(read_z[0] - 2.4f) < 1e-6 && fabs(read_z[3] - 2.5f) < 1e-6);

        host_init_track(0u, ENGI_RAVE_AI, &ENG_RAVE_AI.presets[0]);
        host_start_voice(&ENG_RAVE_AI, t, 0u, 60u, 110u, 801u);
        for (b = 0u; b < 64u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            rave_ai_render_f32(t, &t->v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++) {
                ext_buf[b * CTL + i] = bl[i];
                sum_diff += fabs((double)ext_buf[b * CTL + i] - (double)base_buf[b * CTL + i]);
                double am = fabs((double)bl[i]);
                if (am > max_pk) max_pk = am;
                if (!isfinite(bl[i]) || !isfinite(br[i])) nans++;
                if (am >= 0.98) clips++;
            }
        }
        sum_diff /= (double)(64u * CTL);
        printf("  External latent mean |delta|=%.4f peak=%.4f nans=%u clips=%u\n",
               sum_diff, max_pk, nans, clips);
        check("External latent changes rendered audio (> 0.005)", sum_diff > 0.005);
        check("External latent zero NaN", nans == 0u);
        check("External latent peak <= 0.55", max_pk <= 0.55);
    }

    /* Adversarial bad latent injection: NaN, +Inf, -Inf, +1e20, -999 */
    {
        float bad_z[8];
        bad_z[0] = NAN;
        bad_z[1] = INFINITY;
        bad_z[2] = -INFINITY;
        bad_z[3] = 1e20f;
        bad_z[4] = -999.0f;
        bad_z[5] = 4.5f;
        bad_z[6] = -4.5f;
        bad_z[7] = 1.25f;

        ul_rave_inject_latent(0u, bad_z, 8u);
        seq2 = ul_rave_read_latent(0u, read_z);
        printf("  Adversarial seq=%u clamped=[%.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f]\n",
               seq2, read_z[0], read_z[1], read_z[2], read_z[3],
               read_z[4], read_z[5], read_z[6], read_z[7]);

        for (i = 0u; i < 8u; i++) {
            check("Adversarial read_z finite & in [-3, 3]",
                  isfinite(read_z[i]) && read_z[i] >= -3.0f && read_z[i] <= 3.0f);
        }
        check("Adversarial +1e20 clamped to +3.0", fabs(read_z[3] - 3.0f) < 1e-6);
        check("Adversarial -999 clamped to -3.0", fabs(read_z[4] + 3.0f) < 1e-6);

        nans = 0u; clips = 0u; max_pk = 0.0;
        for (b = 0u; b < 64u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(t, &t->v[0], &m, 0, 0);
            rave_ai_render_f32(t, &t->v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++) {
                if (!isfinite(bl[i]) || !isfinite(br[i])) nans++;
                double am = fabs((double)bl[i]) > fabs((double)br[i]) ? fabs((double)bl[i]) : fabs((double)br[i]);
                if (am > max_pk) max_pk = am;
                if (am >= 0.98) clips++;
            }
        }
        printf("  Adversarial render: peak=%.4f nans=%u clips=%u\n", max_pk, nans, clips);
        check("Adversarial render zero NaN", nans == 0u);
        check("Adversarial render zero clip", clips == 0u);
        check("Adversarial render peak <= 0.55", max_pk <= 0.55);

        /* Cleanly deactivate external override */
        ul_rave_inject_latent(0u, NULL, 0u);
        check("Deactivated external slot", ul_rave_ext[0].active == 0u);
    }
}

int main(void)
{
    printf("=== Wave 7 Frontier Float32 Engines Verification (#83 WAVELET & #84 RAVE-AI) ===\n");
    printf("sizeof(wavelet_part_t) = %u B (limit 16384 B)\n", (unsigned)sizeof(wavelet_part_t));
    printf("sizeof(rave_ai_part_t) = %u B (limit 16384 B)\n", (unsigned)sizeof(rave_ai_part_t));

    check("WAVELET memory <= 16384 B", sizeof(wavelet_part_t) <= 16384u);
    check("RAVE-AI memory <= 16384 B", sizeof(rave_ai_part_t) <= 16384u);
    check("WAVELET npresets == 26", ENG_WAVELET.npresets == 26u);
    check("RAVE-AI npresets == 26", ENG_RAVE_AI.npresets == 26u);

    audit_engine("#83 WAVELET", &ENG_WAVELET, ENGI_WAVELET, wavelet_render_f32, WAVELET_CAT, 0u);
    audit_engine("#84 RAVE-AI", &ENG_RAVE_AI, ENGI_RAVE_AI, rave_ai_render_f32, RAVE_AI_CAT, 0u);
    test_rave_external_latent_hook();

    printf("\n=== TOTAL CHECKS: %u passed, %u failed ===\n", g_pass, g_fail);
    return (g_fail == 0u) ? 0 : 1;
}
