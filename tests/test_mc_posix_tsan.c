/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Deterministic concurrency & ThreadSanitizer (TSan) stress test for platform/fl_mc_posix.c.
 * Exercises:
 *   1. Rapid fl_mc_submit() + fl_mc_wait_all() waves across disjoint float32 slices.
 *   2. Brief sleep pauses between bursts to trigger spin -> futex/condvar sleep -> wake paths.
 *   3. Full fl_mc_init() -> work -> fl_mc_shutdown() -> re-init -> work -> shutdown lifecycle. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#  define _POSIX_C_SOURCE 200809L
#endif
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
static void fl_test_sleep_ms(uint32_t ms) { Sleep(ms); }
#else
#  include <time.h>
static void fl_test_sleep_ms(uint32_t ms)
{
    struct timespec ts;
    ts.tv_sec = (time_t)(ms / 1000u);
    ts.tv_nsec = (long)((ms % 1000u) * 1000000u);
    (void)nanosleep(&ts, NULL);
}
#endif

#include "fl_mc_posix.h"

#define MAX_JOBS   16u
#define SLICE_LEN  64u
#define WAVES      500u

typedef struct {
    float   *out;
    uint32_t job_id;
    uint32_t wave;
    uint32_t checksum;
} job_arg_t;

static void job_fn(uintptr_t raw)
{
    job_arg_t *a = (job_arg_t *)raw;
    uint32_t s = a->wave * 131u + a->job_id * 17u + 1u;
    float base = (float)(a->job_id + 1u) * 0.25f + (float)(a->wave & 15u) * 0.0625f;
    uint32_t chk = 2166136261u;
    for (uint32_t i = 0u; i < SLICE_LEN; i++) {
        float v = base + (float)i * 0.001f;
        a->out[i] = v;
        s = s * 1664525u + 1013904223u;
        chk ^= (s >> 24) ^ i;
        chk *= 16777619u;
    }
    a->checksum = chk;
}

static int run_cycle(int cycle_idx)
{
    float buf[MAX_JOBS][SLICE_LEN];
    job_arg_t args[MAX_JOBS];
    uint32_t fails = 0u;

    fl_mc_init();
    uint32_t nw = fl_mc_workers();
    uint32_t njobs = nw > 0u ? (nw < MAX_JOBS ? nw + 1u : MAX_JOBS) : 1u;
    printf("[cycle %d] online=%d workers=%u njobs=%u big=%d/%d\n",
           cycle_idx, fl_mc_is_online(), nw, njobs, fl_mc_big_pinned(), fl_mc_big_cores());

    for (uint32_t w = 0u; w < WAVES; w++) {
        memset(buf, 0, sizeof(buf));
        for (uint32_t j = 0u; j < njobs; j++) {
            args[j].out = buf[j];
            args[j].job_id = j;
            args[j].wave = w + (uint32_t)cycle_idx * 1000u;
            args[j].checksum = 0u;
            if (!fl_mc_submit(job_fn, (uintptr_t)&args[j])) {
                /* Execute inline when all workers are busy or pool is offline. */
                job_fn((uintptr_t)&args[j]);
            }
        }
        fl_mc_wait_all();

        for (uint32_t j = 0u; j < njobs; j++) {
            float exp0 = (float)(j + 1u) * 0.25f + (float)(args[j].wave & 15u) * 0.0625f;
            float exp_last = exp0 + (float)(SLICE_LEN - 1u) * 0.001f;
            if (fabsf(buf[j][0] - exp0) > 1e-6f ||
                fabsf(buf[j][SLICE_LEN - 1u] - exp_last) > 1e-6f ||
                args[j].checksum == 0u) {
                fprintf(stderr, "FAIL cycle=%d wave=%u job=%u got=%g/%g exp=%g/%g chk=%u\n",
                        cycle_idx, w, j, buf[j][0], buf[j][SLICE_LEN - 1u], exp0, exp_last, args[j].checksum);
                fails++;
            }
        }

        /* Periodically sleep briefly so idle workers transition spin -> futex/condvar sleep. */
        if ((w % 50u) == 49u)
            fl_test_sleep_ms(2u);
    }

    fl_mc_shutdown();
    return fails ? 1 : 0;
}

static int run_shutdown_in_flight(void)
{
    float buf[MAX_JOBS][SLICE_LEN];
    job_arg_t args[MAX_JOBS];
    uint32_t fails = 0u;

    fl_mc_init();
    uint32_t nw = fl_mc_workers();
    uint32_t njobs = nw > 0u ? (nw < MAX_JOBS ? nw + 1u : MAX_JOBS) : 1u;
    memset(buf, 0, sizeof(buf));
    for (uint32_t j = 0u; j < njobs; j++) {
        args[j].out = buf[j];
        args[j].job_id = j;
        args[j].wave = 777u;
        args[j].checksum = 0u;
        if (!fl_mc_submit(job_fn, (uintptr_t)&args[j]))
            job_fn((uintptr_t)&args[j]);
    }
    /* Deliberately call shutdown WITHOUT a preceding fl_mc_wait_all(). */
    fl_mc_shutdown();
    for (uint32_t j = 0u; j < njobs; j++) {
        if (args[j].checksum == 0u) {
            fprintf(stderr, "FAIL shutdown_in_flight job=%u did not finish\n", j);
            fails++;
        }
    }
    printf("[shutdown_in_flight] workers=%u njobs=%u %s\n", nw, njobs, fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}

int main(void)
{
    int rc = 0;
    rc |= run_cycle(0);
    rc |= run_cycle(1);
    rc |= run_shutdown_in_flight();
    printf("FL_MC_POSIX_TSAN: %s\n", rc ? "FAIL" : "PASS");
    return rc;
}
