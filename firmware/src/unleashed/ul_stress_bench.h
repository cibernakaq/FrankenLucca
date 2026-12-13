/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Felucca Unleashed Contributors
 * Core C 3-Tier 32-Voice DSP Stress Benchmark (Quick / Detailed / Maximum).
 * Safe offline/snapshot execution over real mix_block() + float32 master DSP. */
#ifndef UNLEASHED_UL_STRESS_BENCH_H
#define UNLEASHED_UL_STRESS_BENCH_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    UL_BENCH_TIER_QUICK = 0,
    UL_BENCH_TIER_DETAILED = 1,
    UL_BENCH_TIER_MAX = 2
};

#define UL_BENCH_MAX_STAGES 32u

typedef struct {
    char label[48];
    char engine[24];
    uint32_t voices;
    double avg_block_us;
    double p95_block_us;
    double p99_block_us;
    double max_block_us;
    double budget_us;
    double cpu_pct;
    uint32_t virtual_xruns;
    double peak;
    double rms;
} ul_stress_stage_t;

typedef struct {
    int tier;
    uint32_t sample_rate;
    uint32_t block_frames;
    uint32_t mc_workers;
    uint32_t stage_count;
    ul_stress_stage_t stages[UL_BENCH_MAX_STAGES];
    uint32_t max_safe_polyphony;
    char verdict[32];
    char summary_notes[256];
    double total_wall_ms;
    int nan_detected;
} ul_stress_report_t;

static int ul_stress_bench_run_struct(int tier, ul_stress_report_t *out);
static int ul_stress_bench_run_json(int tier, char *json_out, int max_len);

#ifdef __cplusplus
}
#endif

#endif /* UNLEASHED_UL_STRESS_BENCH_H */
