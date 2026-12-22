/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.34 Electro-Charango (WG_ECHAR), City Pop & Nu Metal End-to-End QA (EC1..EC5).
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
#define FELUCCA_VERSION "v5.34"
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
#include "../firmware/src/unleashed/ul_seq_phrases.h"

static void apply_preset_fields(track_t *t, uint32_t eid, uint32_t pi)
{
    if (ENGINES[eid] && ENGINES[eid]->presets && pi < ENGINES[eid]->npresets) {
        const preset_t *ps = &ENGINES[eid]->presets[pi];
        for (uint32_t i = 0u; i < 8u; i++) t->p[P_E0 + i] = ps->e[i];
        t->p[P_ATK] = ps->env[0]; t->p[P_DEC] = ps->env[1];
        t->p[P_SUS] = ps->env[2]; t->p[P_REL] = ps->env[3];
        t->preset = (uint8_t)pi;
    }
    t->p[P_LEVEL] = 100;
}

static double render_echar_buf(uint32_t eid, uint32_t pi, int16_t override_e1, int16_t override_e2,
                               int16_t override_e5, int16_t override_e7, uint8_t note,
                               uint32_t blocks, float *out_mono, int *out_bad)
{
    int32_t tmp[CTL * 2];
    memset(trk, 0, sizeof trk);
    song.g[G_BPM] = 120;
    song.master_q12 = MASTER_FULL;
    for (uint32_t i = 0u; i < P_COUNT; i++) trk[0].p[i] = param_desc_of(eid, i)->def;
    trk[0].engine = (uint8_t)((eid + 1u) % NENGINES);
    trk[0].eng_req = (uint8_t)eid;
    for (uint32_t w = 0u; w < 2u; w++) mix_block(tmp, CTL);
    apply_preset_fields(&trk[0], eid, pi);
    if (eid == 51u) wg_apply_preset(0u, pi);
    if (override_e1 >= 0) trk[0].p[P_E1] = override_e1;
    if (override_e2 >= 0) trk[0].p[P_E2] = override_e2;
    if (override_e5 >= 0) trk[0].p[P_E5] = override_e5;
    if (override_e7 >= 0) trk[0].p[P_E7] = override_e7;
    trk_note_on(&trk[0], note, 112u);
    double e = 0.0;
    int bad = 0;
    for (uint32_t b = 0u; b < blocks; b++) {
        mix_block(tmp, CTL);
        for (uint32_t i = 0u; i < CTL; i++) {
            float v = (float)(tmp[i * 2] + tmp[i * 2 + 1]) * (0.5f / 32768.0f);
            if (!isfinite(v)) bad = 1;
            if (out_mono) out_mono[b * CTL + i] = v;
            e += (double)v * (double)v;
        }
    }
    if (out_bad) *out_bad = bad;
    return sqrt(e / (double)(blocks * CTL));
}

static int check_range(const char *tag, uint32_t eid, uint32_t expected_np, uint32_t start_pi)
{
    if (eid >= NENGINES || !ENGINES[eid] || ENGINES[eid]->npresets != expected_np) {
        fprintf(stderr, "FAIL [%s]: eng %u npresets=%u != %u\n", tag, eid,
                (eid < NENGINES && ENGINES[eid]) ? ENGINES[eid]->npresets : 0u, expected_np);
        return 1;
    }
    int fails = 0;
    for (uint32_t pi = start_pi; pi < expected_np; pi++) {
        int bad = 0;
        uint8_t note = (eid == 10u || eid == 34u) ? 36u : (eid == 59u ? 40u : 60u);
        if (eid == 51u && pi == 123u) note = 48u; /* RONROCO */
        if (eid == 51u && pi == 127u) note = 45u; /* DROP-A */
        double rms = render_echar_buf(eid, pi, -1, -1, -1, -1, note, 128u, NULL, &bad);
        if (bad || rms < 1e-4) {
            fprintf(stderr, "FAIL [%s]: eng %u p%u (%s) bad=%d rms=%.6f\n",
                    tag, eid, pi, ENGINES[eid]->presets[pi].name, bad, rms);
            fails++;
        }
    }
    if (!fails) printf("  PASS [%s]: eng %u presets %u..%u ok\n", tag, eid, start_pi, expected_np - 1u);
    return fails;
}

int main(void)
{
    int fails = 0;
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("=== test_electro_charango_genres_qa (v5.34 EC1..EC5) ===\n");

    /* EC1: WG_ECHAR dual-course unison vs re-entrant octave */
    {
        float uni[128u * CTL], oct[128u * CTL];
        int bu = 0, bo = 0;
        double ru = render_echar_buf(51u, 113u, -1, -1, 24, -1, 69u, 128u, uni, &bu);
        double ro = render_echar_buf(51u, 113u, -1, -1, 110, -1, 69u, 128u, oct, &bo);
        double d2 = 0.0;
        for (uint32_t i = 0u; i < 128u * CTL; i++) { double d = uni[i] - oct[i]; d2 += d * d; }
        double diff = sqrt(d2 / (double)(128u * CTL));
        if (bu || bo || ru < 1e-3 || ro < 1e-3 || diff < 1e-3 || WG_ECHAR != 6 || WG_MOD_N != 7) {
            fprintf(stderr, "FAIL [EC1]: ru=%.4f ro=%.4f diff=%.4f WG_MOD_N=%d\n", ru, ro, diff, WG_MOD_N);
            fails++;
        } else {
            printf("  PASS [EC1]: Dual-course 480+480 unison vs re-entrant octave diff=%.4f (ru=%.4f ro=%.4f)\n", diff, ru, ro);
        }
    }

    /* EC2: 5 electrification stages (DISP 10, 38, 64, 90, 118) finite & distinct */
    {
        static const int16_t STG[5] = { 10, 38, 64, 90, 118 };
        float prev[128u * CTL], cur[128u * CTL];
        int bad_any = 0;
        double min_d = 99.0;
        for (int s = 0; s < 5; s++) {
            int b = 0;
            double r = render_echar_buf(51u, 115u, 88, STG[s], 64, 24, 64u, 128u, cur, &b);
            if (b || r < 1e-3) bad_any = 1;
            if (s > 0) {
                double d2 = 0.0;
                for (uint32_t i = 0u; i < 128u * CTL; i++) { double d = cur[i] - prev[i]; d2 += d * d; }
                double df = sqrt(d2 / (double)(128u * CTL));
                if (df < min_d) min_d = df;
            }
            memcpy(prev, cur, sizeof cur);
        }
        if (bad_any || min_d < 5e-4) {
            fprintf(stderr, "FAIL [EC2]: bad_any=%d min_stage_diff=%.5f\n", bad_any, min_d);
            fails++;
        } else {
            printf("  PASS [EC2]: All 5 Electro-Charango stages finite & distinct (min_diff=%.4f)\n", min_d);
        }
    }

    /* EC3: Repique continuous & Sustainiac E-Bow hold energy */
    {
        int br = 0, bs = 0;
        double rr = render_echar_buf(51u, 122u, 112, 54, 98, 42, 69u, 600u, NULL, &br);
        double rs = render_echar_buf(51u, 124u, 84, 118, 96, 104, 64u, 600u, NULL, &bs);
        if (br || bs || rr < 0.01 || rs < 0.01) {
            fprintf(stderr, "FAIL [EC3]: repique=%.4f sustainiac=%.4f br=%d bs=%d\n", rr, rs, br, bs);
            fails++;
        } else {
            printf("  PASS [EC3]: Repique rms=%.4f & Sustainiac E-Bow rms=%.4f sustained cleanly\n", rr, rs);
        }
    }

    /* EC4: All 27 new v5.34 presets across 8 engines */
    fails += check_range("EC4-PHYS2",   51u, 130u, 113u);
    fails += check_range("EC4-BSMONO",  59u,  50u,  48u);
    fails += check_range("EC4-DRUM",    10u,  31u,  29u);
    fails += check_range("EC4-DRUMX",   34u,  24u,  23u);
    fails += check_range("EC4-VAPRO",   56u,  69u,  67u);
    fails += check_range("EC4-BRASS",   74u,  35u,  34u);
    fails += check_range("EC4-WINDBOW", 72u,  41u,  40u);
    fails += check_range("EC4-HYPER8",  55u,  92u,  91u);

    /* EC5: >=16 step phrases including CITY POP 116 & NU METAL 96 (72 in v5.36) */
    if (N_UL_SEQ_PHRASES < 16u ||
        strcmp(UL_SEQ_PHRASES[14].name, "CITY POP 116") != 0 ||
        strcmp(UL_SEQ_PHRASES[15].name, "NU METAL 96") != 0) {
        fprintf(stderr, "FAIL [EC5]: N_UL_SEQ_PHRASES=%u p14=%s p15=%s\n",
                (unsigned)N_UL_SEQ_PHRASES, UL_SEQ_PHRASES[14].name, UL_SEQ_PHRASES[15].name);
        fails++;
    } else {
        printf("  PASS [EC5]: %u seq phrases incl. CITY POP 116 & NU METAL 96 ok\n", (unsigned)N_UL_SEQ_PHRASES);
    }

    printf("=== test_electro_charango_genres_qa: %s (%d fail) ===\n", fails ? "FAILED" : "PASSED", fails);
    return fails ? 1 : 0;
}
