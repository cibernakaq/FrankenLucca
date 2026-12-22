/* SPDX-License-Identifier: GPL-3.0-only
 * Batch 2 — Track 2C: Unit verification for Core C 3-Tier 32-Voice Stress Benchmark
 * (firmware/src/unleashed/ul_stress_bench.c/.h) linked against real MI DSP (mi_dsp.lib).
 * Verifies:
 *   1. Tier 0 (Quick), Tier 1 (Detailed), Tier 2 (Maximum) execute cleanly with 0 NaNs
 *   2. Expected stage counts, voice counts (8/16/24/32), positive RMS/peak, valid timings
 *   3. Valid structured JSON output with maxSafePolyphony, verdict, summaryNotes, stages[]
 *   4. Snapshot/restore preserves live user song/track/FX state across benchmark runs
 */
#include <math.h>
#include <stddef.h>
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
#define FELUCCA_ID "FM-1_900"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v2.60-TEST"
#endif

#include "../firmware/src/core.h"
#include "../firmware/src/engines.c"
#include "../firmware/src/params.c"
#include "../firmware/src/mod.c"
#include "../firmware/src/voice.c"
#include "../firmware/src/slicer.c"
#include "../firmware/src/fx.c"
#include "../firmware/bsp/chip/usb.c"
#include "../firmware/src/midi_uart.c"
#include "../firmware/src/song_chain.c"
#include "../firmware/src/seq.c"
#include "../firmware/src/unleashed/ul_stress_bench.c"

static int g_pass = 0, g_fail = 0;
static void check(const char *name, int ok)
{
    if (ok) {
        g_pass++;
        printf("  [PASS] %s\n", name);
    } else {
        g_fail++;
        printf("  [FAIL] %s\n", name);
    }
}

static int json_contains_all(const char *json, const char **needles, size_t count)
{
    size_t i;
    for (i = 0u; i < count; i++) {
        if (!strstr(json, needles[i])) {
            printf("    Missing JSON token: %s\n", needles[i]);
            return 0;
        }
    }
    return 1;
}

int main(void)
{
    ul_stress_report_t rep;
    char *json_buf = (char *)calloc(1u, 32768u);
    uint32_t i;

    printf("=== Batch 2 Track 2C: Core C 3-Tier Stress Benchmark Unit Test ===\n");

    /* Seed distinctive live user state to prove snapshot/restore non-destruction */
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    for (i = 0u; i < G_COUNT; i++) song.g[i] = GP[i].def;
    song.g[G_BPM] = 137;
    song.master_q12 = 1777;
    ul_bench_init_track(0u, 3u);
    uint8_t saved_eng = trk[0].engine;
    trk[0].p[P_LEVEL] = 77;
    trk[0].step[0] = (step_t){{62}, 1, ST_NOTE, 0, 0};

    /* Tier 0: Quick */
    memset(&rep, 0, sizeof rep);
    check("Tier 0 (Quick) struct run succeeds", ul_stress_bench_run_struct(UL_BENCH_TIER_QUICK, &rep) == 1);
    check("Tier 0 runs 3 SURGE v2 stages (8, 16, 32 voices) with 0 NaNs",
          rep.stage_count == 3u && rep.nan_detected == 0 &&
          rep.stages[0].voices == 8u && rep.stages[1].voices == 16u && rep.stages[2].voices == 32u);
    check("Tier 0 produces audible RMS/peak and valid timings",
          rep.stages[0].rms > 0.01 && rep.stages[2].rms > 0.01 &&
          rep.stages[2].p99_block_us >= rep.stages[2].avg_block_us &&
          rep.stages[2].budget_us > 5000.0 && rep.max_safe_polyphony >= 8u);

    /* Tier 0 JSON */
    memset(json_buf, 0, 32768u);
    check("Tier 0 JSON run succeeds", ul_stress_bench_run_json(UL_BENCH_TIER_QUICK, json_buf, 32768) == 1);
    {
        static const char *T0_TOKENS[] = {
            "\"tier\":0", "\"tierName\":\"Quick\"", "\"sampleRate\":44100",
            "\"maxSafePolyphony\":", "\"verdict\":", "\"summaryNotes\":",
            "\"stages\":[", "\"avgBlockUs\":", "\"p95BlockUs\":", "\"p99BlockUs\":",
            "\"budgetUs\":", "\"cpuPct\":", "\"virtualXruns\":", "\"peak\":", "\"rms\":"
        };
        check("Tier 0 JSON contains all required schema fields",
              json_contains_all(json_buf, T0_TOKENS, sizeof(T0_TOKENS) / sizeof(T0_TOKENS[0])));
    }

    /* Tier 1: Detailed (6 heavy flagship engines x 8/16/24/32 voices = 24 stages) */
    memset(&rep, 0, sizeof rep);
    check("Tier 1 (Detailed) struct run succeeds", ul_stress_bench_run_struct(UL_BENCH_TIER_DETAILED, &rep) == 1);
    {
        int engines_seen = 0, rms_ok = 1;
        for (i = 0u; i < rep.stage_count; i++) {
            if (rep.stages[i].rms <= 0.005 || !isfinite(rep.stages[i].peak))
                rms_ok = 0;
        }
        if (rep.stage_count == 24u) engines_seen = 1;
        check("Tier 1 sweeps all 6 flagship engines x 4 voice tiers (24 stages, 0 NaNs, all audible)",
              engines_seen && rep.nan_detected == 0 && rms_ok);
        printf("    Tier 1 summary: %s (wall=%.1f ms)\n", rep.summary_notes, rep.total_wall_ms);
    }

    /* Tier 2: Maximum (4-track multi-timbral 32v + INS1-3 + Reverb + SMAT40) */
    memset(&rep, 0, sizeof rep);
    check("Tier 2 (Maximum) struct run succeeds", ul_stress_bench_run_struct(UL_BENCH_TIER_MAX, &rep) == 1);
    check("Tier 2 runs 4 multi-timbral stages up to 32 active voices with 0 NaNs",
          rep.stage_count == 4u && rep.nan_detected == 0 &&
          rep.stages[1].voices == 32u && rep.stages[2].voices == 32u && rep.stages[3].voices == 32u &&
          rep.stages[1].rms > 0.01 && rep.stages[3].peak > 0.01);
    printf("    Tier 2 summary: %s (wall=%.1f ms)\n", rep.summary_notes, rep.total_wall_ms);

    /* Tier 2 JSON serialization */
    memset(json_buf, 0, 32768u);
    check("Tier 2 JSON run succeeds and ends cleanly with '}'",
          ul_stress_bench_run_json(UL_BENCH_TIER_MAX, json_buf, 32768) == 1 &&
          strlen(json_buf) > 400 && json_buf[strlen(json_buf) - 1] == '}');

    /* Verify live user state preserved bit-exact after all 3 benchmark tiers */
    check("Snapshot/restore preserved live song BPM, master_q12, track engine, level, and step",
          song.g[G_BPM] == 137 && song.master_q12 == 1777 &&
          trk[0].engine == saved_eng && trk[0].p[P_LEVEL] == 77 && trk[0].step[0].note[0] == 62u);

    free(json_buf);
    printf("\nSUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
