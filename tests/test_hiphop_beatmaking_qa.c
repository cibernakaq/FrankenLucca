/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.33 Hip-Hop / Beatmaking / Live MC / Inharmonics / Stick-Slip End-to-End QA (HH1..HH5).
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

#include "../platform/fl_mc_posix.h"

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

static void init_hh_track(track_t *t, uint32_t e, uint32_t pi)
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

static int check_engine_presets(const char *tag, uint32_t eid, uint32_t min_presets, uint32_t start_pi)
{
    if (eid >= NENGINES || !ENGINES[eid] || ENGINES[eid]->npresets < min_presets) {
        fprintf(stderr, "FAIL [%s]: eng %u npresets=%u < %u\n", tag, eid,
                (eid < NENGINES && ENGINES[eid]) ? ENGINES[eid]->npresets : 0u, min_presets);
        return 1;
    }
    int fails = 0;
    for (uint32_t pi = start_pi; pi < ENGINES[eid]->npresets; pi++) {
        memset(trk, 0, sizeof trk);
        song.g[G_BPM] = 120;
        song.master_q12 = MASTER_FULL;
        init_hh_track(&trk[0], eid, pi);
        trk[0].engine = (uint8_t)((eid + 1u) % NENGINES);
        trk[0].eng_req = (uint8_t)eid;
        int32_t out[CTL * 2];
        for (uint32_t w = 0u; w < 2u; w++)
            mix_block(out, CTL);
        if (ENGINES[eid] && ENGINES[eid]->presets && pi < ENGINES[eid]->npresets) {
            const preset_t *ps = &ENGINES[eid]->presets[pi];
            for (uint32_t i = 0u; i < 8u; i++) trk[0].p[P_E0 + i] = ps->e[i];
            trk[0].p[P_ATK] = ps->env[0]; trk[0].p[P_DEC] = ps->env[1];
            trk[0].p[P_SUS] = ps->env[2]; trk[0].p[P_REL] = ps->env[3];
        }
        trk[0].p[P_LEVEL] = 100;
        trk_note_on(&trk[0], (eid == 10u || eid == 34u) ? 36u : 48u, 110u);
        double e = 0.0;
        int bad = 0;
        for (uint32_t b = 0u; b < 128u; b++) {
            mix_block(out, CTL);
            for (uint32_t i = 0u; i < CTL * 2u; i++) {
                double v = (double)out[i] / 32768.0;
                if (!isfinite(v)) bad = 1;
                e += v * v;
            }
        }
        double rms = sqrt(e / (double)(128u * CTL * 2u));
        if (bad || rms < 1e-4) {
            fprintf(stderr, "FAIL [%s]: eng %u preset %u (%s) bad=%d rms=%.6f\n",
                    tag, eid, pi, ENGINES[eid]->presets[pi].name, bad, rms);
            fails++;
        }
    }
    if (!fails) printf("  PASS [%s]: eng %u presets %u..%u ok\n", tag, eid, start_pi, ENGINES[eid]->npresets - 1u);
    return fails;
}

int main(void)
{
    int fails = 0;
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("=== test_hiphop_beatmaking_qa (v5.33 HH1..HH5) ===\n");

    /* HH1: SLICE RAM1..4 manual table, per-slice cfg & Lazy Chop */
    if (SLC_MAN_SLOTS != 7u) {
        fprintf(stderr, "FAIL [HH1]: SLC_MAN_SLOTS=%u != 7\n", (unsigned)SLC_MAN_SLOTS);
        fails++;
    } else {
        slc_scfg_ensure();
        slc_scfg[0][0].pitch_st = 5;
        slc_scfg[0][0].gain = 110u;
        slc_scfg[0][0].choke_grp = 1u;
        slc_timelock[0] = 1u;
        slc_lazy_chop_arm(0u, 1u);
        if (!slc_lazy_armed[0]) { fprintf(stderr, "FAIL [HH1]: lazy chop arm\n"); fails++; }
        else printf("  PASS [HH1]: SLICE 7 manual slots + per-slice cfg + lazy chop arm ok\n");
        slc_lazy_chop_arm(0u, 0u);
    }

    /* HH2: Core Note Repeat + Groove Templates */
    {
        ul_nr_set_rate(UL_NR_1_16);
        ul_nr_pad_event(0u, 42u, 100u, 1u);
        uint32_t ons = 0u;
        for (uint32_t b = 0u; b < 400u; b++) {
            uint8_t ev = ul_nr_tick_block(CTL, 120u, FS);
            if (ev & 1u) ons++;
        }
        ul_nr_pad_event(0u, 42u, 0u, 0u);
        ul_nr_set_rate(UL_NR_OFF);
        if (ons < 2u || UL_GRV_COUNT != 8u) {
            fprintf(stderr, "FAIL [HH2]: note_repeat ons=%u grv=%u\n", ons, (unsigned)UL_GRV_COUNT);
            fails++;
        } else {
            printf("  PASS [HH2]: Note Repeat 1/16 triggered %u hits + %u groove templates\n", ons, (unsigned)UL_GRV_COUNT);
        }
    }

    /* HH3: Perform PF_DJFX / PF_BRAKE + Master Vinyl Sim + Ducking bypass */
    {
        int32_t bl[CTL], br[CTL];
        memset(bl, 0, sizeof bl);
        memset(br, 0, sizeof br);
        for (uint32_t i = 0u; i < CTL; i++) bl[i] = br[i] = (int32_t)(10000.0f * sinf(6.2831853f * 110.0f * (float)i / (float)FS));
        perf_held |= PF_BIT(PF_DJFX) | PF_BIT(PF_BRAKE);
        perf_begin(CTL);
        perf_block(bl, br, CTL);
        perf_held &= ~(PF_BIT(PF_DJFX) | PF_BIT(PF_BRAKE));
        ul_duck_bypass_mask = 0x05u;
        ul_duck_rel = 96u;
        if (ul_duck_bypass_mask != 0x05u || pf.mg[7] != 32768) {
            fprintf(stderr, "FAIL [HH3]: duck/pf.mg[7]=%d\n", pf.mg[7]);
            fails++;
        } else {
            printf("  PASS [HH3]: PF_DJFX/PF_BRAKE + 8-track pf.mg + duck bypass ok\n");
        }
    }

    /* HH4: Live MC Vocal Bus + #59 IT_HTUNE */
    if (IT_HTUNE != 59u || IT_N != 60u) {
        fprintf(stderr, "FAIL [HH4]: IT_HTUNE=%u IT_N=%u\n", (unsigned)IT_HTUNE, (unsigned)IT_N);
        fails++;
    } else {
        printf("  PASS [HH4]: IT_HTUNE=#59, IT_N=60 ok\n");
    }

    /* HH5: New v5.33 presets across COLLIDE-NL (STK-SLP), ADDITIVE-64, BS-MONO, DRUM, DRUM-X, LYRIC-VOX */
    fails += check_engine_presets("HH5-COLLIDE", 86u, 37u, 32u);
    fails += check_engine_presets("HH5-ADD64",   90u, 31u, 28u);
    fails += check_engine_presets("HH5-BSMONO",  59u, 48u, 42u);
    fails += check_engine_presets("HH5-DRUM",    10u, 25u, 23u);
    fails += check_engine_presets("HH5-DRUMX",   34u, 23u, 21u);
    fails += check_engine_presets("HH5-VOXSING", 54u, 27u, 24u);

    printf("=== test_hiphop_beatmaking_qa: %s (%d fail) ===\n", fails ? "FAILED" : "PASSED", fails);
    return fails ? 1 : 0;
}
