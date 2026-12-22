/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.33 Parallel Heavy DSP & FX Real-Time Budget QA:
 *   Tests 2x, 4x, and 8x simultaneous heavy engine + insert FX loads at 32-smp / 44.1 kHz
 *   (RT budget = 725.6 us per 32-sample block). Asserts p99 < 725.6 us and 0 NaN/Inf.
 */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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

#include "../platform/fl_mc_posix.h"

#define FELUCCA_CPU2 1
static int g_mc_on = 1;
#undef MC_WORKERS
#define MC_WORKERS() (g_mc_on ? fl_mc_workers() : 0u)
#undef C1_ON
#define C1_ON() (g_mc_on ? fl_c1_on() : 0)

static struct { volatile uint32_t notes, buttons; } fm1_in;
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static uint32_t up_pat_count(void) { return 0u; }
static int ul_up_pat_read(uint32_t rank, uint32_t step, uint8_t *note, uint8_t *flags, char *name12)
{ (void)rank; (void)step; (void)note; (void)flags; (void)name12; return 0; }

#define FELUCCA_OTA 1
#define FELUCCA_FLASH 0
#define FELUCCA_ID "FM-1_400"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v5.33"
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

static double now_us(void)
{
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec * 1e-3;
}

static int cmp_dbl(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static void init_test_track(track_t *t, uint32_t e, uint32_t pi)
{
    memset(t, 0, sizeof *t);
    for (uint32_t i = 0u; i < P_COUNT; i++)
        t->p[i] = param_desc_of(e, i)->def;
    t->engine = (uint8_t)(e % NENGINES);
    t->eng_req = (uint8_t)(e % NENGINES);
    t->preset = (uint8_t)pi;
    if (ENGINES[t->engine] && ENGINES[t->engine]->presets && pi < ENGINES[t->engine]->npresets) {
        const preset_t *ps = &ENGINES[t->engine]->presets[pi];
        for (uint32_t i = 0u; i < 8u; i++) t->p[P_E0 + i] = ps->e[i];
        t->p[P_ATK] = ps->env[0]; t->p[P_DEC] = ps->env[1];
        t->p[P_SUS] = ps->env[2]; t->p[P_REL] = ps->env[3];
    }
}

static int run_case(const char *label, uint32_t n_parts, const uint32_t *engs, uint32_t vpp, int mc_on)
{
    const uint32_t NBLK = 200u;
    double times[200];
    int32_t out[CTL * 2];
    int bad = 0;

    g_mc_on = mc_on;
    memset(trk, 0, sizeof trk);
    song.g[G_BPM] = 120;
    for (uint32_t p = 0u; p < NPART; p++) {
        trk[p].engine = 0u;
        trk[p].eng_req = 0u;
        trk[p].p[P_LEVEL] = 0;
        if (p < n_parts) {
            uint32_t e = engs[p] % NENGINES;
            init_test_track(&trk[p], e, 0u);
            trk[p].p[P_LEVEL] = 96;
            trk[p].p[P_ITYPE] = (int16_t)(IT_OTT3B);
            trk[p].p[P_IMIX] = 80;
            for (uint32_t v = 0u; v < vpp; v++)
                trk_note_on(&trk[p], (uint8_t)(48u + (v * 4u) % 24u), 100u);
        }
    }

    /* Warmup */
    for (uint32_t b = 0u; b < 16u; b++)
        mix_block(out, CTL);

    double sum = 0.0;
    for (uint32_t b = 0u; b < NBLK; b++) {
        double t0 = now_us();
        mix_block(out, CTL);
        double dt = now_us() - t0;
        times[b] = dt;
        sum += dt;
        for (uint32_t i = 0u; i < CTL * 2u; i++) {
            if (out[i] > 32768 || out[i] < -32768) bad = 1;
        }
    }
    qsort(times, NBLK, sizeof(double), cmp_dbl);
    double avg = sum / (double)NBLK;
    double p99 = times[(NBLK * 99u) / 100u];
    double budget = 1e6 * (double)CTL / (double)FS; /* 725.62 us */
    int pass = (!bad && p99 < budget);
    printf("  [%s] %-26s mc=%d avg=%6.1fus p99=%6.1fus (%.1f%% RT)\n",
           pass ? "PASS" : "FAIL", label, mc_on, avg, p99, (avg / budget) * 100.0);
    return pass ? 0 : 1;
}

int main(void)
{
    int fails = 0;
    const uint32_t e2[2] = {83u, 55u};                       /* WAVELET + HYPER8 */
    const uint32_t e4[4] = {83u, 55u, 82u, 87u};             /* + PLATE-2D + SWARM-3D */
    const uint32_t e8[8] = {83u, 55u, 82u, 87u, 90u, 86u, 51u, 53u};
    printf("=== test_parallel_perf_qa (CTL=%u, budget=725.6us) ===\n", (unsigned)CTL);
    fl_mc_init();
    fails += run_case("2x Heavy 8v + FX", 2u, e2, 4u, 1);
    fails += run_case("4x Heavy 16v + FX", 4u, e4, 4u, 1);
    fails += run_case("8x Full 24v + FX", 8u, e8, 3u, 1);
    printf("=== test_parallel_perf_qa: %s (%d fail) ===\n", fails ? "FAILED" : "PASSED", fails);
    return fails ? 1 : 0;
}
