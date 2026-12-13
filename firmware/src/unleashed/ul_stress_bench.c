/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Felucca Unleashed Contributors
 * Core C 3-Tier 32-Voice DSP Stress Benchmark (Quick / Detailed / Maximum).
 * Included into felucca/fl_android_native/fl_daw_core after fx.c / seq.c. */
#ifndef UNLEASHED_UL_STRESS_BENCH_C
#define UNLEASHED_UL_STRESS_BENCH_C

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "ul_stress_bench.h"

#define UL_BENCH_FRAMES_PER_BUF 256u
#define UL_BENCH_CTLS_PER_BUF   (UL_BENCH_FRAMES_PER_BUF / CTL)
#define UL_BENCH_MAX_BUFS       384u

static uint64_t ul_bench_now_ns(void)
{
#if defined(_WIN32)
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
#endif
}

static int ul_bench_cmp_double(const void *a, const void *b)
{
    double da = *(const double *)a;
    double db = *(const double *)b;
    return (da < db) ? -1 : (da > db) ? 1 : 0;
}

typedef struct {
    song_t song;
    track_t trk[NTRK];
    uint8_t ul_ext_raw[sizeof(ul_ext)];
    ul_ins2_cfg_t ul_ins3[NTRK];
    ul_smod_slot_t ul_smat[NTRK][UL_SMAT_SLOTS];
    uint8_t ul_smat_has[NTRK];
    int16_t ul_smat_out[NTRK][UL_SMAT_SLOTS];
    int16_t ul_f2_mod_cut[NTRK];
    int16_t ul_f2_mod_res[NTRK];
    int8_t ul_mac_v[NTRK][8];
    uint8_t eng_mem_owner[NPART];
    uint32_t vage;
    uint8_t chain_running;
    uint8_t fx_all_off;
    int16_t rev_comb[1116 + 1188 + 1277 + 1356];
    int16_t dly_buf[DLY_LEN];
    int16_t cho_buf[CHO_LEN];
    uint8_t fx_raw[sizeof(fx)];
    uint8_t hl_raw[sizeof(hl)];
    uint8_t ins_raw[sizeof(ins)];
    uint8_t parts_off_save;
    double tim_us[UL_BENCH_MAX_BUFS];
} ul_bench_ctx_t;

static void ul_bench_snapshot(ul_bench_ctx_t *ctx)
{
    memcpy(&ctx->song, &song, sizeof song);
    memcpy(ctx->trk, trk, sizeof trk);
    ctx->parts_off_save = parts_off_mask();
    memcpy(ctx->ul_ext_raw, &ul_ext, sizeof ul_ext);
    memcpy(ctx->ul_ins3, ul_ins3, sizeof ul_ins3);
    memcpy(ctx->ul_smat, ul_smat, sizeof ul_smat);
    memcpy(ctx->ul_smat_has, ul_smat_has, sizeof ul_smat_has);
    memcpy(ctx->ul_smat_out, ul_smat_out, sizeof ul_smat_out);
    memcpy(ctx->ul_f2_mod_cut, (const void *)ul_f2_mod_cut, sizeof ul_f2_mod_cut);
    memcpy(ctx->ul_f2_mod_res, (const void *)ul_f2_mod_res, sizeof ul_f2_mod_res);
    memcpy(ctx->ul_mac_v, (const void *)ul_mac_v, sizeof ul_mac_v);
    memcpy(ctx->eng_mem_owner, eng_mem_owner, sizeof eng_mem_owner);
    ctx->vage = vage;
    ctx->chain_running = chain.running;
    ctx->fx_all_off = fx_all_off;
    memcpy(ctx->rev_comb, rev_comb, sizeof rev_comb);
    memcpy(ctx->dly_buf, dly_buf, sizeof dly_buf);
    memcpy(ctx->cho_buf, cho_buf, sizeof cho_buf);
    memcpy(ctx->fx_raw, &fx, sizeof fx);
    memcpy(ctx->hl_raw, &hl, sizeof hl);
    memcpy(ctx->ins_raw, ins, sizeof ins);
}

static void ul_bench_restore(const ul_bench_ctx_t *ctx)
{
    uint32_t i;
    memcpy(&song, &ctx->song, sizeof song);
    memcpy(trk, ctx->trk, sizeof trk);
    memcpy(&ul_ext, ctx->ul_ext_raw, sizeof ul_ext);
    memcpy(ul_ins3, ctx->ul_ins3, sizeof ul_ins3);
    memcpy(ul_smat, ctx->ul_smat, sizeof ul_smat);
    memcpy(ul_smat_has, ctx->ul_smat_has, sizeof ul_smat_has);
    memcpy(ul_smat_out, ctx->ul_smat_out, sizeof ul_smat_out);
    memcpy((void *)ul_f2_mod_cut, ctx->ul_f2_mod_cut, sizeof ul_f2_mod_cut);
    memcpy((void *)ul_f2_mod_res, ctx->ul_f2_mod_res, sizeof ul_f2_mod_res);
    memcpy((void *)ul_mac_v, ctx->ul_mac_v, sizeof ul_mac_v);
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);
    vage = ctx->vage;
    chain.running = ctx->chain_running;
    fx_all_off = ctx->fx_all_off;
    memcpy(rev_comb, ctx->rev_comb, sizeof rev_comb);
    memcpy(dly_buf, ctx->dly_buf, sizeof dly_buf);
    memcpy(cho_buf, ctx->cho_buf, sizeof cho_buf);
    memcpy(&fx, ctx->fx_raw, sizeof fx);
    memcpy(&hl, ctx->hl_raw, sizeof hl);
    memcpy(ins, ctx->ins_raw, sizeof ins);
    for (i = 0u; i < NTRK; i++) {
        parts_set_off(i, (ctx->parts_off_save >> i) & 1u);
        eng_mem_claim(&trk[i]);
        trk_all_off(&trk[i]);
    }
    (void)ctx->eng_mem_owner;
}

static void ul_bench_init_track(uint32_t ti, uint32_t eng)
{
    track_t *t = &trk[ti % NTRK];
    const engine_t *e;
    uint32_t i;
    eng = ul_engine_resolve_alias((uint8_t)(eng % NENGINES));
    e = ENGINES[eng];
    memset(t, 0, sizeof *t);
    for (i = 0u; i < P_E0; i++)
        t->p[i] = TP[i].def;
    for (i = 0u; i < 8u; i++)
        t->p[P_E0 + i] = e->edit[i].def;
    t->eng_req = (uint8_t)eng;
    t->engine = (uint8_t)eng;
    t->preset = 0u;
    if (e->presets && e->npresets > 0u) {
        const preset_t *pr = &e->presets[0];
        for (i = 0u; i < 8u; i++)
            t->p[P_E0 + i] = (int16_t)pr->e[i];
        t->p[P_ATK] = pr->env[0];
        t->p[P_DEC] = pr->env[1];
        t->p[P_SUS] = pr->env[2];
        t->p[P_REL] = pr->env[3];
        t->p[P_ED_FLT] = pr->fenv;
    }
    t->p[P_MUTE] = 0;
    t->p[P_LEVEL] = 100;
    t->p[P_VOICE] = V_POLY;
    t->p[P_ATK] = 4;
    t->p[P_DEC] = 64;
    t->p[P_SUS] = 105;
    t->p[P_REL] = 48;
    t->p[P_CHOR] = 0;
    t->p[P_DLY] = 0;
    t->p[P_REV] = 0;
    t->p[P_ITYPE] = IT_OFF;
    t->p[P_IMIX] = 0;
    eng_mem_claim(t);
}

static void ul_bench_clear_state(void)
{
    uint32_t i;
    seq_stop();
    chain.running = 0u;
    song.playing = 0u;
    song.rec = 0u;
    song.master_q12 = 2048;
    song.g[G_BPM] = 120;
    song.g[G_RTYPE] = 2;  /* HALL */
    song.g[G_RSIZE] = 72;
    song.g[G_RDAMP] = 48;
    song.g[G_CDEPTH] = 40;
    song.g[G_CRATE] = 40;
    song.g[G_DTIME] = 4;
    song.g[G_DFDBK] = 40;
    song.g[G_DMIX] = 64;
    fx_all_off = 0u;
    memset(&ul_ext, 0, sizeof ul_ext);
    memset(ul_ins3, 0, sizeof ul_ins3);
    memset(ul_smat, 0, sizeof ul_smat);
    memset(ul_smat_has, 0, sizeof ul_smat_has);
    memset(ul_smat_out, 0, sizeof ul_smat_out);
    memset((void *)ul_mac_v, 0, sizeof ul_mac_v);
    memset(ins, 0, sizeof ins);
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);

    for (i = 0u; i < NTRK; i++)
        ul_bench_init_track(i, 0u);
}

static void ul_bench_setup_track_fx(uint32_t ti, int ins_level, int with_reverb)
{
    track_t *t = &trk[ti % NTRK];
    if (ins_level >= 1) {
        t->p[P_ITYPE] = IT_CHORUS;
        t->p[P_IA] = 48;
        t->p[P_IB] = 64;
        t->p[P_IC] = 56;
        t->p[P_IMIX] = 72;
    }
    if (ins_level >= 2) {
        ul_ext.ins2[ti].type = IT_PHAS6;
        ul_ext.ins2[ti].a = 56;
        ul_ext.ins2[ti].b = 64;
        ul_ext.ins2[ti].c = 48;
        ul_ext.ins2[ti].mix = 64;
    }
    if (ins_level >= 3) {
        ul_ins3[ti].type = IT_OTT;
        ul_ins3[ti].a = 64;
        ul_ins3[ti].b = 64;
        ul_ins3[ti].c = 64;
        ul_ins3[ti].mix = 56;
    }
    if (with_reverb) {
        t->p[P_CHOR] = 28;
        t->p[P_DLY] = 32;
        t->p[P_REV] = 48;
    }
}

static void ul_bench_setup_smat40(uint32_t ti)
{
    static const uint8_t SRCS[6] = {SM_SRC_LFO, SM_SRC_ENV, SM_SRC_VEL, SM_SRC_KEY, SM_SRC_LFO2, SM_SRC_CHAOS};
    static const uint8_t DSTS[6] = {SM_DST_CUT, SM_DST_PITCH, SM_DST_SHP, SM_DST_PAN, SM_DST_AMP, SM_DST_E1};
    uint32_t s;
    ti %= NTRK;
    for (s = 0u; s < UL_SMAT_SLOTS; s++) {
        ul_smod_slot_t *sl = &ul_smat[ti][s];
        sl->src = SRCS[s % 6u];
        sl->dst = DSTS[(s / 6u + s) % 6u];
        sl->amt = (int8_t)((s & 1u) ? 24 : -18);
        sl->curve = (uint8_t)(s % SM_CRV_N);
        sl->pol = SM_POL_BI;
        sl->scale_vca = 0u;
        sl->flags = 0u;
        sl->ctrl_src = 0u;
        sl->ctrl_amt = 0;
    }
    ul_smat_refresh_flags(ti);
}

static void ul_bench_trigger_voices(uint32_t ti, uint32_t count, uint8_t base_note)
{
    track_t *t = &trk[ti % NTRK];
    uint32_t k;
    for (k = 0u; k < count; k++) {
        uint8_t note = (uint8_t)(base_note + (k % 24u) * 2u);
        if (note > 108u) note = (uint8_t)(36u + (k % 48u));
        trk_note_on(t, note, (uint32_t)(92u + (k & 31u)));
    }
}

static void ul_bench_run_stage(
    ul_bench_ctx_t *ctx,
    ul_stress_report_t *rep,
    const char *label,
    const char *eng_name,
    const uint32_t engines[NTRK],
    const uint32_t voices_per_trk[NTRK],
    int ins_level,
    int with_reverb,
    int smat_tracks,
    uint32_t num_bufs,
    uint64_t wall_cap_ns)
{
    ul_stress_stage_t *st;
    uint32_t ti, b, c, i, total_v = 0u, timed = 0u, xruns = 0u;
    int32_t pcm[2u * CTL];
    double sum_us = 0.0, max_us = 0.0, peak = 0.0, sum_sq = 0.0;
    uint64_t sample_cnt = 0ull, stage_t0;
    double budget_us = ((double)UL_BENCH_FRAMES_PER_BUF * 1000000.0) / (double)FS;

    if (rep->stage_count >= UL_BENCH_MAX_STAGES)
        return;
    if (num_bufs > UL_BENCH_MAX_BUFS)
        num_bufs = UL_BENCH_MAX_BUFS;

    ul_bench_clear_state();

    for (ti = 0u; ti < NTRK; ti++) {
        if (voices_per_trk[ti] > 0u) {
            parts_set_off(ti, 0);
            ul_bench_init_track(ti, engines[ti]);
            trk[ti].p[P_VOICE] = V_POLY;
            trk[ti].p[P_MUTE] = 0;
            trk[ti].p[P_LEVEL] = 96;
            trk[ti].p[P_ATK] = 2;
            trk[ti].p[P_DEC] = 64;
            trk[ti].p[P_SUS] = 110;
            trk[ti].p[P_REL] = 48;
            ul_bench_setup_track_fx(ti, ins_level, with_reverb);
            if ((int)ti < smat_tracks)
                ul_bench_setup_smat40(ti);
            ul_bench_trigger_voices(ti, voices_per_trk[ti], (uint8_t)(42u + ti * 5u));
            total_v += voices_per_trk[ti];
        } else {
            trk[ti].p[P_MUTE] = 1;
        }
    }

    /* Warmup 4 blocks so engine init & voice ramps settle before timing */
    for (b = 0u; b < 4u; b++) {
        for (c = 0u; c < UL_BENCH_CTLS_PER_BUF; c++)
            mix_block(pcm, CTL);
    }

    stage_t0 = ul_bench_now_ns();
    for (b = 0u; b < num_bufs; b++) {
        uint64_t t0 = ul_bench_now_ns();
        for (c = 0u; c < UL_BENCH_CTLS_PER_BUF; c++) {
            mix_block(pcm, CTL);
#if !defined(__PI32V2__) && FELUCCA_UNLEASHED
            if (ul_f32_out_valid) {
                for (i = 0u; i < CTL; i++) {
                    float fl = ul_f32_out_l[i];
                    float fr = ul_f32_out_r[i];
                    if (!isfinite(fl) || !isfinite(fr)) {
                        rep->nan_detected = 1;
                        fl = fr = 0.0f;
                    }
                    double al = fabs((double)fl);
                    double ar = fabs((double)fr);
                    if (al > peak) peak = al;
                    if (ar > peak) peak = ar;
                    sum_sq += (double)fl * (double)fl + (double)fr * (double)fr;
                    sample_cnt += 2ull;
                }
            } else
#endif
            {
                for (i = 0u; i < CTL; i++) {
                    double fl = (double)pcm[2u * i] * (1.0 / 32768.0);
                    double fr = (double)pcm[2u * i + 1u] * (1.0 / 32768.0);
                    double al = fabs(fl), ar = fabs(fr);
                    if (al > peak) peak = al;
                    if (ar > peak) peak = ar;
                    sum_sq += fl * fl + fr * fr;
                    sample_cnt += 2ull;
                }
            }
        }
        {
            uint64_t t1 = ul_bench_now_ns();
            double us = (double)(t1 > t0 ? (t1 - t0) : 0ull) * 0.001;
            ctx->tim_us[timed++] = us;
            sum_us += us;
            if (us > max_us) max_us = us;
            if (us > budget_us) xruns++;
            if (wall_cap_ns > 0ull && timed >= 16u && (t1 - stage_t0) >= wall_cap_ns)
                break;
        }
    }

    st = &rep->stages[rep->stage_count++];
    memset(st, 0, sizeof *st);
    snprintf(st->label, sizeof st->label, "%s", label);
    snprintf(st->engine, sizeof st->engine, "%s", eng_name);
    st->voices = total_v;
    st->budget_us = budget_us;
    st->virtual_xruns = xruns;
    st->peak = peak;
    st->rms = sample_cnt ? sqrt(sum_sq / (double)sample_cnt) : 0.0;
    st->max_block_us = max_us;

    if (timed > 0u) {
        uint32_t i95, i99;
        qsort(ctx->tim_us, timed, sizeof(double), ul_bench_cmp_double);
        i95 = (uint32_t)((double)(timed - 1u) * 0.95);
        i99 = (uint32_t)((double)(timed - 1u) * 0.99);
        st->avg_block_us = sum_us / (double)timed;
        st->p95_block_us = ctx->tim_us[i95 < timed ? i95 : timed - 1u];
        st->p99_block_us = ctx->tim_us[i99 < timed ? i99 : timed - 1u];
        st->cpu_pct = (st->avg_block_us / budget_us) * 100.0;
    }
}

static void ul_bench_assign_split(uint32_t eng, uint32_t voices, uint32_t engines[NTRK], uint32_t v_trk[NTRK])
{
    uint32_t i;
    for (i = 0u; i < NTRK; i++) {
        engines[i] = 0u;
        v_trk[i] = 0u;
    }
    if (voices <= 16u) {
        engines[0] = eng;
        v_trk[0] = voices;
    } else {
        uint32_t v0 = voices / 2u;
        uint32_t v1 = voices - v0;
        engines[0] = eng;
        engines[1] = eng;
        v_trk[0] = v0;
        v_trk[1] = v1;
    }
}

static void ul_bench_finalize(ul_stress_report_t *rep, double wall_ms)
{
    uint32_t i, total_xruns = 0u;
    double worst_cpu = 0.0, worst_p99 = 0.0, budget = 5804.99;
    const ul_stress_stage_t *worst_st = NULL;
    static const uint32_t LEVELS[4] = {8u, 16u, 24u, 32u};
    uint32_t safe_poly = 0u;
    int all_pass = 1;

    rep->total_wall_ms = wall_ms;
    for (i = 0u; i < rep->stage_count; i++) {
        const ul_stress_stage_t *s = &rep->stages[i];
        budget = s->budget_us;
        total_xruns += s->virtual_xruns;
        if (s->cpu_pct > worst_cpu) {
            worst_cpu = s->cpu_pct;
            worst_st = s;
        }
        if (s->p99_block_us > worst_p99)
            worst_p99 = s->p99_block_us;
        if (s->virtual_xruns > 0u || s->p99_block_us > s->budget_us)
            all_pass = 0;
    }

    for (i = 0u; i < 4u; i++) {
        uint32_t lv = LEVELS[i], j;
        int lv_tested = 0, lv_ok = 1;
        for (j = 0u; j < rep->stage_count; j++) {
            const ul_stress_stage_t *s = &rep->stages[j];
            if (s->voices == lv) {
                lv_tested = 1;
                if (s->virtual_xruns > 0u || s->p99_block_us > s->budget_us)
                    lv_ok = 0;
            }
        }
        if (lv_tested && lv_ok)
            safe_poly = lv;
        else if (lv_tested && !lv_ok)
            break;
    }
    rep->max_safe_polyphony = safe_poly;

    if (rep->nan_detected || safe_poly < 16u) {
        snprintf(rep->verdict, sizeof rep->verdict, "OVERLOAD");
    } else if (!all_pass || safe_poly < 32u || worst_p99 > budget * 0.80) {
        snprintf(rep->verdict, sizeof rep->verdict, "HEADROOM_TIGHT");
    } else {
        snprintf(rep->verdict, sizeof rep->verdict, "PASS");
    }

    snprintf(
        rep->summary_notes,
        sizeof rep->summary_notes,
        "%s (%uv max safe): peak %.1f%% CPU on %s, p99 %.0fus / %.0fus budget, %u xruns (%u MC workers)%s.",
        rep->verdict,
        rep->max_safe_polyphony,
        worst_cpu,
        worst_st ? worst_st->label : "DSP",
        worst_p99,
        budget,
        total_xruns,
        rep->mc_workers,
        rep->nan_detected ? " [NaN DETECTED]" : "");
}

static int ul_stress_bench_run_struct(int tier, ul_stress_report_t *out)
{
    ul_bench_ctx_t *ctx;
    uint64_t t_start;
    uint32_t engines[NTRK], v_trk[NTRK];

    if (!out)
        return 0;
    memset(out, 0, sizeof *out);
    if (tier < UL_BENCH_TIER_QUICK) tier = UL_BENCH_TIER_QUICK;
    if (tier > UL_BENCH_TIER_MAX) tier = UL_BENCH_TIER_MAX;

    out->tier = tier;
    out->sample_rate = FS;
    out->block_frames = UL_BENCH_FRAMES_PER_BUF;
#if FELUCCA_CPU2
    out->mc_workers = MC_WORKERS();
#else
    out->mc_workers = 0u;
#endif

    ctx = (ul_bench_ctx_t *)calloc(1u, sizeof(ul_bench_ctx_t));
    if (!ctx)
        return 0;

    ul_bench_snapshot(ctx);
    t_start = ul_bench_now_ns();

    if (tier == UL_BENCH_TIER_QUICK) {
        static const uint32_t VOICES[3] = {8u, 16u, 32u};
        uint32_t vi;
        for (vi = 0u; vi < 3u; vi++) {
            char lbl[48];
            snprintf(lbl, sizeof lbl, "SURGE v2 · %uv + INS1", VOICES[vi]);
            ul_bench_assign_split(ENGI_SURGE, VOICES[vi], engines, v_trk);
            ul_bench_run_stage(ctx, out, lbl, "SURGE", engines, v_trk, 1, 0, 0, 128u, 1600000000ull);
        }
    } else if (tier == UL_BENCH_TIER_DETAILED) {
        static const struct { uint32_t id; const char *nm; } HEAVY[6] = {
            { ENGI_SURGE,     "SURGE"     },
            { ENGI_VITALIS,   "VITALIS"   },
            { ENGI_HYPER8,    "HYPER8"    },
            { ENGI_SEEDS,     "SEEDS"     },
            { ENGI_ATTRACTOR, "ATTRACTOR" },
            { ENGI_FAUNA,     "FAUNA"     },
        };
        static const uint32_t VOICES[4] = {8u, 16u, 24u, 32u};
        uint32_t ei, vi;
        for (ei = 0u; ei < 6u; ei++) {
            for (vi = 0u; vi < 4u; vi++) {
                char lbl[48];
                snprintf(lbl, sizeof lbl, "%s · %uv + INS1-3", HEAVY[ei].nm, VOICES[vi]);
                ul_bench_assign_split(HEAVY[ei].id, VOICES[vi], engines, v_trk);
                ul_bench_run_stage(ctx, out, lbl, HEAVY[ei].nm, engines, v_trk, 3, 0, 0, 56u, 650000000ull);
            }
        }
    } else {
        /* Tier 2: Maximum — 4 simultaneous heavy multi-timbral tracks (32v) + INS1..3 + Reverb + SMAT40 */
        static const uint32_t MT_A[NTRK] = {
            ENGI_SURGE, ENGI_VITALIS, ENGI_HYPER8, ENGI_SEEDS,
#if NTRK >= 8u
            ENGI_SURGE, ENGI_VITALIS, ENGI_HYPER8, ENGI_SEEDS,
#endif
        };
        static const uint32_t MT_B[NTRK] = {
            ENGI_VITALIS, ENGI_ATTRACTOR, ENGI_FAUNA, ENGI_SURGE,
#if NTRK >= 8u
            ENGI_VITALIS, ENGI_ATTRACTOR, ENGI_FAUNA, ENGI_SURGE,
#endif
        };
        static const uint32_t MT_C[NTRK] = {
            ENGI_HYPER8, ENGI_SEEDS, ENGI_VITALIS, ENGI_ATTRACTOR,
#if NTRK >= 8u
            ENGI_HYPER8, ENGI_SEEDS, ENGI_VITALIS, ENGI_ATTRACTOR,
#endif
        };
        static const uint32_t V8[NTRK] = {
            8u, 8u, 8u, 8u,
#if NTRK >= 8u
            0u, 0u, 0u, 0u,
#endif
        };
        static const uint32_t V4_1[NTRK] = {
            4u, 4u, 4u, 4u,
#if NTRK >= 8u
            0u, 0u, 0u, 0u,
#endif
        };
        ul_bench_run_stage(ctx, out, "4-Trk 16v Warmup + INS1-3 + Rev", "MULTI-4T", MT_A, V4_1, 3, 1, 1, 96u, 3000000000ull);
        ul_bench_run_stage(ctx, out, "4-Trk 32v Heavy A + INS1-3 + SMAT40", "MULTI-4T", MT_A, V8, 3, 1, 4, 172u, 6000000000ull);
        ul_bench_run_stage(ctx, out, "4-Trk 32v Heavy B + INS1-3 + SMAT40", "MULTI-4T", MT_B, V8, 3, 1, 4, 172u, 6000000000ull);
        ul_bench_run_stage(ctx, out, "4-Trk 32v Soak C + HALL + SMAT40", "MULTI-4T", MT_C, V8, 3, 1, 4, 172u, 6000000000ull);
    }

    {
        uint64_t t_end = ul_bench_now_ns();
        double wall_ms = (double)(t_end > t_start ? (t_end - t_start) : 0ull) * 1e-6;
        ul_bench_finalize(out, wall_ms);
    }

    ul_bench_restore(ctx);
    free(ctx);
    return 1;
}

static void ul_bench_json_esc(char *dst, int cap, int *pos, const char *s)
{
    int p = *pos;
    if (p < cap) dst[p++] = '"';
    for (; s && *s && p + 2 < cap; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') {
            dst[p++] = '\\';
            dst[p++] = (char)c;
        } else if (c >= 0x20u) {
            dst[p++] = (char)c;
        }
    }
    if (p < cap) dst[p++] = '"';
    if (p < cap) dst[p] = '\0';
    *pos = p;
}

static int ul_stress_bench_run_json(int tier, char *json_out, int max_len)
{
    ul_stress_report_t *rep;
    int p = 0, ok;
    uint32_t i;
    const char *tname;

    if (!json_out || max_len < 64)
        return 0;

    rep = (ul_stress_report_t *)calloc(1u, sizeof(ul_stress_report_t));
    if (!rep) {
        snprintf(json_out, (size_t)max_len, "{\"error\":\"out of memory\"}");
        return 0;
    }

    ok = ul_stress_bench_run_struct(tier, rep);
    if (!ok) {
        snprintf(json_out, (size_t)max_len, "{\"error\":\"benchmark failed\"}");
        free(rep);
        return 0;
    }

    tname = (rep->tier == UL_BENCH_TIER_QUICK) ? "Quick"
          : (rep->tier == UL_BENCH_TIER_DETAILED) ? "Detailed" : "Maximum";

    p += snprintf(
        json_out + p, (size_t)(max_len - p),
        "{\"tier\":%d,\"tierName\":\"%s\",\"sampleRate\":%u,\"blockFrames\":%u,"
        "\"mcWorkers\":%u,\"totalWallMs\":%.2f,\"nanDetected\":%s,"
        "\"maxSafePolyphony\":%u,\"verdict\":\"%s\",\"summaryNotes\":",
        rep->tier, tname, rep->sample_rate, rep->block_frames,
        rep->mc_workers, rep->total_wall_ms, rep->nan_detected ? "true" : "false",
        rep->max_safe_polyphony, rep->verdict);
    if (p >= max_len) p = max_len - 1;
    ul_bench_json_esc(json_out, max_len, &p, rep->summary_notes);
    p += snprintf(json_out + p, (size_t)(max_len - p), ",\"stages\":[");
    if (p >= max_len) p = max_len - 1;

    for (i = 0u; i < rep->stage_count && p + 32 < max_len; i++) {
        const ul_stress_stage_t *s = &rep->stages[i];
        if (i > 0u && p + 1 < max_len)
            json_out[p++] = ',';
        p += snprintf(json_out + p, (size_t)(max_len - p), "{\"label\":");
        if (p >= max_len) { p = max_len - 1; break; }
        ul_bench_json_esc(json_out, max_len, &p, s->label);
        p += snprintf(json_out + p, (size_t)(max_len - p), ",\"engine\":");
        if (p >= max_len) { p = max_len - 1; break; }
        ul_bench_json_esc(json_out, max_len, &p, s->engine);
        p += snprintf(
            json_out + p, (size_t)(max_len - p),
            ",\"voices\":%u,\"avgBlockUs\":%.2f,\"p95BlockUs\":%.2f,"
            "\"p99BlockUs\":%.2f,\"maxBlockUs\":%.2f,\"budgetUs\":%.2f,"
            "\"cpuPct\":%.2f,\"virtualXruns\":%u,\"peak\":%.4f,\"rms\":%.4f}",
            s->voices, s->avg_block_us, s->p95_block_us,
            s->p99_block_us, s->max_block_us, s->budget_us,
            s->cpu_pct, s->virtual_xruns, s->peak, s->rms);
        if (p >= max_len) { p = max_len - 1; break; }
    }

    if (p + 3 < max_len) {
        json_out[p++] = ']';
        json_out[p++] = '}';
        json_out[p] = '\0';
    } else if (max_len >= 4) {
        json_out[max_len - 3] = ']';
        json_out[max_len - 2] = '}';
        json_out[max_len - 1] = '\0';
    }

    free(rep);
    return 1;
}

#endif /* UNLEASHED_UL_STRESS_BENCH_C */
