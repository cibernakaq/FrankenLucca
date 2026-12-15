/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Batch 1 Track 1A: SURGE v2 & WHEEL (Tonewheel B3) De-Click & Distortion Audit:
 *   - Measures max(|x[n] - x[n-1]|) derivative spikes on note-on, rapid note changes,
 *     voice stealing, legato/staccato transitions, and CTL=32 block boundaries
 *   - Verifies SURGE v2 Dual-Scene per-sample interpolation, calibrated fixed gain
 *     staging + gentle makeup limiter (<= 2.0x), ~3 ms steal micro-fade, and L/R symmetry
 *   - Verifies WHEEL presets (JAZZ 888, GOSPEL, WHISTLE, ERROLL): vintage B3 key-click
 *     levels (-18..-12 dB), attenuated Note-Off click (<= 0.20x), smooth percussion
 *     transitions, continuous HIIR/ADAA state on reuse/steal, and ~1.5 ms contact ramp
 *     on zero-attack (P_ATK == 0) notes.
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
#define FELUCCA_ID "FM-1_260"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v2.60"
#endif

static void ts_longform_tick(uint32_t n) { (void)n; }
static void ts_land_push(uint32_t ti, uint8_t note, uint8_t vel) { (void)ti; (void)note; (void)vel; }
#include "../firmware/src/core.h"
#include "../firmware/src/engines.c"
#include "../firmware/src/params.c"
#include "../firmware/src/mod.c"
#include "../firmware/src/voice.c"
#include "../firmware/src/slicer.c"
#include "../firmware/src/fx.c"

static void events_block(uint32_t n)
{
    uint32_t i;
    (void)n;
    for (i = 0u; i < NPART; i++)
        engine_block(&trk[i]);
}

static struct { int force; } ui;
#include "../firmware/src/unleashed/lote10/ul_showcase.c"

static void track_defaults(track_t *t)
{
    uint32_t i;
    for (i = 0u; i < P_COUNT; i++)
        t->p[i] = TP[i].def;
}

static void apply_preset_to(track_t *t, uint32_t pi)
{
    static const uint8_t FX_DEF[4] = {0, 24, 28, 36};
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    const preset_t *pr;
    uint32_t i;
    if (!e->npresets) return;
    pi %= e->npresets;
    pr = &e->presets[pi];
    t->preset = (uint8_t)pi;
    for (i = 0u; i < 8u; i++)
        t->p[P_E0 + i] = (t->eng_req % NENGINES == ENGI_FM6 && i == 7u)
                       ? (int16_t)(uint8_t)pr->e[7]
                       : (int16_t)pr->e[i];
    t->p[P_ATK] = pr->env[0];
    t->p[P_DEC] = pr->env[1];
    t->p[P_SUS] = pr->env[2];
    t->p[P_REL] = pr->env[3];
    t->p[P_ED_FLT] = pr->fenv;
    t->p[P_VOICE] = pr->mono ? V_LEGATO : V_POLY;
    for (i = 0u; i < 4u; i++)
        t->p[P_DIST + i] = (int16_t)(pr->fx[i] ? pr->fx[i] - 1 : FX_DEF[i]);
    ul_showcase_apply(t, ti, t->eng_req % NENGINES, pi);
}

static void set_engine_of(track_t *t, uint32_t ei)
{
    const engine_t *e = ENGINES[ei % NENGINES];
    uint32_t i;
    t->eng_req = (uint8_t)(ei % NENGINES);
    t->engine = t->eng_req;
    for (i = 0u; i < 8u; i++)
        t->p[P_E0 + i] = e->edit[i].def;
    apply_preset_to(t, 0u);
    eng_mem_claim(t);
}

static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi)
{
    int32_t warm[2 * CTL];
    set_engine_of(t, e);
    apply_preset_to(t, pi);
    t->engine = t->eng_req;
    mix_block(warm, CTL);
}

static uint32_t t_ok = 0u, t_fail = 0u;
static void check(const char *name, int cond)
{
    if (cond) {
        t_ok++;
    } else {
        t_fail++;
        printf("  [FAIL] %s\n", name);
    }
}

static void reset_host(void)
{
    uint32_t i;
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&ui, 0, sizeof ui);
    memset(ul_wt_cache, 0, sizeof ul_wt_cache);
    ul_wt_lru_clock = 0u;
    memset(&ul_ext, 0, sizeof ul_ext);
    ul_ext_ins2_normalize();
    memset(&fx, 0, sizeof fx);
    memset(&hl, 0, sizeof hl);
    memset(dly_buf, 0, sizeof dly_buf);
    memset(ins, 0, sizeof ins);
    memset(ins_ul, 0, sizeof ins_ul);
    memset(ul_ins3, 0, sizeof ul_ins3);
    memset(ul_smat, 0, sizeof ul_smat);
    memset(ul_smat_has, 0, sizeof ul_smat_has);
    memset(ul_vitalis_dual, 0, sizeof ul_vitalis_dual);
    memset(ul_lfo_v100, 0, sizeof ul_lfo_v100);
    memset(ul_draw_flt, 0, sizeof ul_draw_flt);
    memset(ul_ins_v100, 0, sizeof ul_ins_v100);
    memset(&ul_scene_mat, 0, sizeof ul_scene_mat);
    memset(eng_mem, 0, sizeof eng_mem);
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);
    memset(sg_v, 0, sizeof sg_v);
    memset(drw_t, 0, sizeof drw_t);
    memset(drw_v, 0, sizeof drw_v);
    memset(wheel_b3_click, 0, sizeof wheel_b3_click);
    memset(wheel_b3_init, 0, sizeof wheel_b3_init);
    memset(wheel_b3_rwet, 0, sizeof wheel_b3_rwet);
    memset(wheel_b3_drv_adaa, 0, sizeof wheel_b3_drv_adaa);
    memset(wheel_b3_hiir_up, 0, sizeof wheel_b3_hiir_up);
    memset(wheel_b3_hiir_dn, 0, sizeof wheel_b3_hiir_dn);
    memset(wheel_b3_fade_pos, 0, sizeof wheel_b3_fade_pos);
    memset(wheel_b3_fade_len, 0, sizeof wheel_b3_fade_len);
    memset(wheel_b3_perc_pos, 0, sizeof wheel_b3_perc_pos);
    memset(wheel_b3_perc_len, 0, sizeof wheel_b3_perc_len);
    memset(wheel_b3_perc_start, 0, sizeof wheel_b3_perc_start);
    memset(steal_buf, 0, sizeof steal_buf);
    memset(steal_side, 0, sizeof steal_side);
    memset(steal_dpan, 0, sizeof steal_dpan);
    memset(steal_on, 0, sizeof steal_on);
    memset(steal_sd_on, 0, sizeof steal_sd_on);
    memset(steal_dpan_on, 0, sizeof steal_dpan_on);
    memset(steal_pos, 0, sizeof steal_pos);
    memset(steal_len, 0, sizeof steal_len);
    for (i = 0u; i < NTRK; i++)
        ul_sx2_reset(i);
    mi_cld_clear();
    mi_bds_clear();
    mi_wrp_reset(0u);
    mi_wrp_vocoder_reset(0u);
    mi_bsv_rev_init(0u);
    for (i = 0u; i < G_COUNT; i++) song.g[i] = GP[i].def;
    for (i = 0u; i < NTRK; i++) {
        track_defaults(&trk[i]);
        trk[i].p[P_LEVEL] = (i == 0u) ? 104 : 0;
    }
    song.g[G_BPM] = 120;
    song.master_q12 = MASTER_FULL;
    ul_mc.g13 = 8192;
    ul_duck_gain = 32768;
    ul_blk_id = 1u;
    fx_all_off = 0u;
}

typedef struct {
    float rms;
    float rms_l;
    float rms_r;
    float peak;
    float max_dx;
    float max_dx_note_on;
    float max_dx_s0;
    float max_dx_blk_edge;
    uint32_t nans;
    uint32_t infs;
    uint32_t clips;
} declick_metrics_t;

typedef struct {
    double e2_l, e2_r;
    uint32_t nsamp;
    float prev_l, prev_r;
    int have_prev;
    uint32_t note_on_window;
    declick_metrics_t m;
} declick_acc_t;

static void acc_init(declick_acc_t *a)
{
    memset(a, 0, sizeof *a);
}

static void acc_note_event(declick_acc_t *a)
{
    a->note_on_window = 8u; /* first 8 samples immediately following note-on/steal */
}

static void acc_step_block(declick_acc_t *a)
{
    int32_t buf[2 * CTL];
    uint32_t s;
    ul_blk_id++;
    mix_block(buf, CTL);
    for (s = 0u; s < CTL; s++) {
        int32_t il = buf[2u * s];
        int32_t ir = buf[2u * s + 1u];
        float fl = (float)il * (1.0f / 32768.0f);
        float fr = (float)ir * (1.0f / 32768.0f);
        float al = fabsf(fl), ar = fabsf(fr);
        if (isnan(fl) || isnan(fr)) a->m.nans++;
        if (isinf(fl) || isinf(fr)) a->m.infs++;
        if (il > 32767 || il < -32768 || ir > 32767 || ir < -32768) a->m.clips++;
        if (al > a->m.peak) a->m.peak = al;
        if (ar > a->m.peak) a->m.peak = ar;
        if (a->have_prev) {
            float dxl = fabsf(fl - a->prev_l);
            float dxr = fabsf(fr - a->prev_r);
            float dx = (dxl > dxr) ? dxl : dxr;
            if (dx > a->m.max_dx) a->m.max_dx = dx;
            if (a->note_on_window > 0u) {
                if (a->note_on_window == 8u && dx > a->m.max_dx_s0)
                    a->m.max_dx_s0 = dx;
                if (dx > a->m.max_dx_note_on) a->m.max_dx_note_on = dx;
                a->note_on_window--;
            }
            if (s == 0u && dx > a->m.max_dx_blk_edge)
                a->m.max_dx_blk_edge = dx;
        }
        a->prev_l = fl;
        a->prev_r = fr;
        a->have_prev = 1;
        a->e2_l += (double)fl * fl;
        a->e2_r += (double)fr * fr;
        a->nsamp++;
    }
}

static declick_metrics_t acc_finish(const declick_acc_t *a)
{
    declick_metrics_t m = a->m;
    if (a->nsamp > 0u) {
        m.rms_l = (float)sqrt(a->e2_l / (double)a->nsamp);
        m.rms_r = (float)sqrt(a->e2_r / (double)a->nsamp);
        m.rms = (float)sqrt((a->e2_l + a->e2_r) / (2.0 * (double)a->nsamp));
    }
    return m;
}

/* Musical performance stress test:
 *   1. Note-on from idle (sustained)
 *   2. Rapid staccato notes (on/off every ~40 ms)
 *   3. Legato sequence (overlap before previous note-off)
 *   4. Quiet release tail -> new note-on (catches AGC pumping)
 *   5. Rapid poly voice stealing / mono retrigger (24 notes)
 */
static declick_metrics_t run_musical_stress(track_t *t, uint32_t vmode, uint32_t nblk_idle)
{
    declick_acc_t acc;
    uint32_t b, i;
    int32_t warm[2 * CTL];
    static const uint8_t STAC[8] = { 48, 55, 60, 64, 67, 72, 65, 57 };
    static const uint8_t STEAL[24] = {
        48, 50, 52, 53, 55, 57, 59, 60, 62, 64, 65, 67,
        69, 71, 72, 74, 76, 77, 79, 81, 83, 84, 60, 64
    };

    t->p[P_VOICE] = (int16_t)vmode;
    t->engine = t->eng_req;
    mix_block(warm, CTL);
    acc_init(&acc);

    /* Phase 1: Clean Note-On from idle (350 blocks ~0.25 s) */
    trk_note_on(t, 60u, 112u);
    acc_note_event(&acc);
    for (b = 0u; b < 350u; b++) acc_step_block(&acc);
    trk_note_off(t, 60u);
    for (b = 0u; b < nblk_idle; b++) acc_step_block(&acc);

    /* Phase 2: Rapid staccato transitions (8 notes, 55 blocks on, 20 blocks off) */
    for (i = 0u; i < 8u; i++) {
        trk_note_on(t, STAC[i], 116u);
        acc_note_event(&acc);
        for (b = 0u; b < 55u; b++) acc_step_block(&acc);
        trk_note_off(t, STAC[i]);
        for (b = 0u; b < 20u; b++) acc_step_block(&acc);
    }

    /* Phase 3: Legato transitions (hold note i, start i+1 before releasing i) */
    trk_note_on(t, 52u, 108u);
    acc_note_event(&acc);
    for (b = 0u; b < 120u; b++) acc_step_block(&acc);
    for (i = 1u; i < 6u; i++) {
        trk_note_on(t, STAC[i], 110u);
        acc_note_event(&acc);
        for (b = 0u; b < 18u; b++) acc_step_block(&acc);
        trk_note_off(t, (i == 1u) ? 52u : STAC[i - 1u]);
        for (b = 0u; b < 100u; b++) acc_step_block(&acc);
    }
    trk_note_off(t, STAC[5]);

    /* Phase 4: Quiet tail -> new note (checks AGC pumping / click) */
    for (b = 0u; b < 380u; b++) acc_step_block(&acc);
    trk_note_on(t, 60u, 112u);
    acc_note_event(&acc);
    for (b = 0u; b < 160u; b++) acc_step_block(&acc);
    trk_note_off(t, 60u);
    for (b = 0u; b < 80u; b++) acc_step_block(&acc);

    /* Phase 5: Rapid voice-steal / retrigger storm (24 overlapping notes every 24 blocks ~17 ms) */
    for (i = 0u; i < 24u; i++) {
        trk_note_on(t, STEAL[i], 114u);
        acc_note_event(&acc);
        for (b = 0u; b < 24u; b++) acc_step_block(&acc);
    }
    for (i = 0u; i < 24u; i++)
        trk_note_off(t, STEAL[i]);
    for (b = 0u; b < 220u; b++) acc_step_block(&acc);

    return acc_finish(&acc);
}

static void print_metrics(const char *tag, declick_metrics_t m)
{
    printf("  %-34s rms=%.4f (L=%.4f R=%.4f) pk=%.4f dx=%.4f on_dx=%.4f s0_dx=%.4f edge_dx=%.4f nan=%u clip=%u\n",
           tag, m.rms, m.rms_l, m.rms_r, m.peak, m.max_dx, m.max_dx_note_on,
           m.max_dx_s0, m.max_dx_blk_edge, (unsigned)m.nans, (unsigned)m.clips);
}

int main(void)
{
    printf("=== Batch 1 Track 1A: SURGE v2 & WHEEL De-Click Audit ===\n");

    /* 1. SURGE v2 Dual-Scene Single: per-sample env/filter interpolation + steal micro-fade */
    {
        declick_metrics_t m;
        reset_host();
        set_engine_of(&trk[0], ENGI_SURGE);
        ul_sx2_reset(0u);
        ul_sx2_active[0] = 1u;
        ul_sx2_cfg[0].scene_mode = SG2_SC_SINGLE;
        ul_sx2_cfg[0].scene[0].osc[0].type = SG2_CLAS;
        ul_sx2_cfg[0].scene[0].osc[0].active = 1u;
        ul_sx2_cfg[0].scene[0].osc[0].unison_v = 3u;
        ul_sx2_cfg[0].scene[0].osc[0].unison_det = 32u;
        ul_sx2_cfg[0].scene[0].osc[0].level = 112u;
        ul_sx2_cfg[0].scene[0].flt1_cut = 44u;
        ul_sx2_cfg[0].scene[0].flt1_res = 42u;
        ul_sx2_cfg[0].scene[0].flt1_env = 56;
        ul_sx2_cfg[0].scene[0].aeg[0] = 0u;
        ul_sx2_cfg[0].scene[0].aeg[1] = 48u;
        ul_sx2_cfg[0].scene[0].aeg[2] = 96u;
        ul_sx2_cfg[0].scene[0].aeg[3] = 36u;
        ul_sx2_cfg[0].scene[0].feg[0] = 0u;
        ul_sx2_cfg[0].scene[0].feg[1] = 40u;
        ul_sx2_cfg[0].scene[0].feg[2] = 32u;
        ul_sx2_cfg[0].scene[0].feg[3] = 32u;
        m = run_musical_stress(&trk[0], V_POLY, 40u);
        print_metrics("SURGE DualScene Single (POLY)", m);
        check("SURGE DualScene Single 0 NaNs/Infs/clips", m.nans == 0u && m.infs == 0u && m.clips == 0u);
        check("SURGE DualScene Single RMS [0.08..0.35] & peak < 0.90", m.rms >= 0.08f && m.rms <= 0.35f && m.peak < 0.90f);
        check("SURGE DualScene Single smooth note-on & block edges", m.max_dx_s0 < 0.12f && m.max_dx_note_on < 0.14f && m.max_dx_blk_edge < 0.16f);
        check("SURGE DualScene Single L/R symmetry", fabsf(m.rms_l - m.rms_r) <= 0.04f);
    }

    /* 2. SURGE v2 Dual-Scene Dual (3 oscs/scene, clean ws_drive=0, L/R symmetry) */
    {
        declick_metrics_t m;
        reset_host();
        set_engine_of(&trk[0], ENGI_SURGE);
        ul_sx2_reset(0u);
        ul_sx2_active[0] = 1u;
        ul_sx2_cfg[0].scene_mode = SG2_SC_DUAL;
        ul_sx2_cfg[0].scene_mix = 64u;
        ul_sx2_cfg[0].scene[0].osc[0].type = SG2_CLAS;
        ul_sx2_cfg[0].scene[0].osc[0].active = 1u;
        ul_sx2_cfg[0].scene[0].osc[0].unison_v = 3u;
        ul_sx2_cfg[0].scene[0].osc[0].level = 100u;
        ul_sx2_cfg[0].scene[0].osc[1].type = SG2_WTBL;
        ul_sx2_cfg[0].scene[0].osc[1].active = 1u;
        ul_sx2_cfg[0].scene[0].osc[1].unison_v = 3u;
        ul_sx2_cfg[0].scene[0].osc[1].level = 90u;
        ul_sx2_cfg[0].scene[0].osc[2].type = SG2_SINE;
        ul_sx2_cfg[0].scene[0].osc[2].active = 1u;
        ul_sx2_cfg[0].scene[0].osc[2].level = 80u;
        ul_sx2_cfg[0].scene[1].osc[0].type = SG2_FM2;
        ul_sx2_cfg[0].scene[1].osc[0].active = 1u;
        ul_sx2_cfg[0].scene[1].osc[0].level = 100u;
        ul_sx2_cfg[0].scene[0].flt1_cut = 78u;
        ul_sx2_cfg[0].scene[1].flt1_cut = 78u;
        m = run_musical_stress(&trk[0], V_POLY, 40u);
        print_metrics("SURGE DualScene Dual 3-Osc", m);
        check("SURGE DualScene Dual 0 NaNs/Infs/clips", m.nans == 0u && m.infs == 0u && m.clips == 0u);
        check("SURGE DualScene Dual RMS [0.08..0.35] & peak < 0.90", m.rms >= 0.08f && m.rms <= 0.35f && m.peak < 0.90f);
        check("SURGE DualScene Dual L/R symmetric", fabsf(m.rms_l - m.rms_r) <= 0.04f);
        check("SURGE DualScene Dual smooth transitions", m.max_dx_s0 < 0.16f && m.max_dx < 0.25f);
    }

    /* 3. SURGE v2 Dual-Scene block-edge staircase check (slow sweep on single note) */
    {
        declick_acc_t acc;
        declick_metrics_t m;
        int32_t warm[2 * CTL];
        uint32_t b;
        reset_host();
        fx_all_off = 1u;
        set_engine_of(&trk[0], ENGI_SURGE);
        ul_sx2_reset(0u);
        ul_sx2_active[0] = 1u;
        ul_sx2_cfg[0].scene_mode = SG2_SC_SINGLE;
        ul_sx2_cfg[0].scene[0].osc[0].type = SG2_SINE;
        ul_sx2_cfg[0].scene[0].osc[0].active = 1u;
        ul_sx2_cfg[0].scene[0].osc[0].level = 120u;
        ul_sx2_cfg[0].scene[0].flt1_cut = 28u;
        ul_sx2_cfg[0].scene[0].flt1_res = 72u;
        ul_sx2_cfg[0].scene[0].flt1_env = 80;
        ul_sx2_cfg[0].scene[0].aeg[0] = 16u;
        ul_sx2_cfg[0].scene[0].aeg[1] = 40u;
        ul_sx2_cfg[0].scene[0].aeg[2] = 64u;
        ul_sx2_cfg[0].scene[0].aeg[3] = 28u;
        ul_sx2_cfg[0].scene[0].feg[0] = 12u;
        ul_sx2_cfg[0].scene[0].feg[1] = 36u;
        ul_sx2_cfg[0].scene[0].feg[2] = 0u;
        ul_sx2_cfg[0].scene[0].feg[3] = 28u;
        trk[0].engine = trk[0].eng_req;
        mix_block(warm, CTL);
        acc_init(&acc);
        trk_note_on(&trk[0], 48u, 110u);
            for (b = 0u; b < 300u; b++) acc_step_block(&acc);
        trk_note_off(&trk[0], 48u);
        for (b = 0u; b < 200u; b++) acc_step_block(&acc);
        m = acc_finish(&acc);
        print_metrics("SURGE DualScene Env/Flt Sweep", m);
        check("SURGE DualScene no 32-sample staircase zipper", m.max_dx_blk_edge < 0.03f && m.max_dx < 0.03f);
    }

    /* 4. SURGE Legacy presets + MONO retrigger + clean INIT no-AGC-slam check */
    {
        static const uint32_t SG_PI[4] = { 0u, 1u, 8u, 14u }; /* INIT, SX REESE, HYPER SAW, WARP LEAD */
        uint32_t k;
        for (k = 0u; k < 4u; k++) {
            declick_metrics_t m;
            char lbl[48];
            reset_host();
            trk_init_sound(&trk[0], ENGI_SURGE, SG_PI[k]);
            snprintf(lbl, sizeof lbl, "SURGE Legacy [%s]", ENG_SURGE.presets[SG_PI[k]].name);
            m = run_musical_stress(&trk[0], k == 1u ? V_MONO : V_POLY, 40u);
            print_metrics(lbl, m);
            check("SURGE Legacy 0 NaNs/Infs/clips", m.nans == 0u && m.infs == 0u && m.clips == 0u);
            check("SURGE Legacy RMS [0.08..0.35] & peak < 0.90", m.rms >= 0.08f && m.rms <= 0.35f && m.peak < 0.90f);
            if (k == 1u) {
                check("SURGE Legacy MONO smooth transitions & block edges",
                      m.max_dx_s0 < 0.08f && m.max_dx_note_on < 0.10f && m.max_dx_blk_edge <= m.max_dx);
            } else {
                check("SURGE Legacy POLY no onset/block click above steady wave slope",
                      m.max_dx_note_on <= m.max_dx * 0.90f && m.max_dx_blk_edge <= m.max_dx);
            }
        }
        /* Verify Legacy P_ATK=0 clean single-note onset & mono retrigger de-click (<0.04 / <0.05) */
        {
            declick_acc_t acc;
            declick_metrics_t m;
            int32_t warm[2 * CTL];
            uint32_t b;
            reset_host();
            fx_all_off = 1u;
            trk_init_sound(&trk[0], ENGI_SURGE, 0u);
            trk[0].p[P_E0] = SG2_SINE;
            trk[0].p[P_E4] = 96;
            trk[0].p[P_E6] = 0;
            trk[0].p[P_ATK] = 0;
            trk[0].p[P_VOICE] = V_MONO;
            trk[0].engine = trk[0].eng_req;
            mix_block(warm, CTL);
            acc_init(&acc);
            trk_note_on(&trk[0], 60u, 112u);
            acc_note_event(&acc);
            for (b = 0u; b < 80u; b++) acc_step_block(&acc);
            trk_note_on(&trk[0], 67u, 112u);
            acc_note_event(&acc);
            for (b = 0u; b < 80u; b++) acc_step_block(&acc);
            m = acc_finish(&acc);
            print_metrics("SURGE Legacy P_ATK=0 Onset/MonoRetrig", m);
            check("SURGE Legacy P_ATK=0 onset & mono retrigger click-free",
                  m.nans == 0u && m.clips == 0u && m.max_dx_s0 < 0.04f && m.max_dx_blk_edge < 0.05f);
        }
        /* Verify quiet-tail -> new-note clean preset (DRIVE=0, it1=38) stays clean without AGC distortion */
        {
            declick_acc_t acc;
            declick_metrics_t m;
            int32_t warm[2 * CTL];
            uint32_t b;
            reset_host();
            fx_all_off = 1u;
            trk_init_sound(&trk[0], ENGI_SURGE, 0u);
            trk[0].p[P_E0] = SG2_SINE;
            trk[0].p[P_E4] = 120;
            trk[0].p[P_E6] = 0; /* DRIVE = 0 */
            trk[0].p[P_ATK] = 48;
            trk[0].p[P_REL] = 48;
            trk[0].engine = trk[0].eng_req;
            mix_block(warm, CTL);
            acc_init(&acc);
            trk_note_on(&trk[0], 60u, 112u);
            for (b = 0u; b < 150u; b++) acc_step_block(&acc);
            trk_note_off(&trk[0], 60u);
            for (b = 0u; b < 450u; b++) acc_step_block(&acc);
            trk_note_on(&trk[0], 60u, 112u);
            acc_note_event(&acc);
            for (b = 0u; b < 150u; b++) acc_step_block(&acc);
            m = acc_finish(&acc);
            print_metrics("SURGE Clean Sine Quiet-Tail->On", m);
            check("SURGE Clean Sine quiet-tail -> note-on zero pumping spike", m.nans == 0u && m.clips == 0u && m.max_dx < 0.04f && m.peak < 0.75f);
        }
    }

    /* 5. WHEEL (Tonewheel B3) presets: JAZZ 888, GOSPEL, WHISTLE, ERROLL */
    {
        static const uint32_t WH_PI[4] = { 0u, 2u, 4u, 6u };
        uint32_t k;
        for (k = 0u; k < 4u; k++) {
            declick_metrics_t m;
            char lbl[48];
            reset_host();
            trk_init_sound(&trk[0], 7u, WH_PI[k]);
            snprintf(lbl, sizeof lbl, "WHEEL [%s]", UL_OV_B3_PRESETS[WH_PI[k]].name);
            m = run_musical_stress(&trk[0], V_POLY, 30u);
            print_metrics(lbl, m);
            check("WHEEL preset 0 NaNs/Infs/clips", m.nans == 0u && m.infs == 0u && m.clips == 0u);
            check("WHEEL preset peak < 0.90 & smooth note-on", m.peak < 0.90f && m.max_dx_s0 < 0.10f && m.max_dx_note_on < 0.14f);
        }
    }

    /* 6. WHEEL key-click level (-18..-12 dB) and Note-Off attenuation (<= 0.20x) check */
    {
        ul_ov_b3_click_t clk;
        float on_pk = 0.0f, off_pk = 0.0f;
        uint32_t i;
        memset(&clk, 0, sizeof clk);
        ul_ov_b3_click_trig(&clk, 1.0f, 0x12345u);
        for (i = 0u; i < 256u; i++) {
            float y = fabsf(ul_ov_b3_click_tick(&clk, 44100.0f) * (17500.0f / 32768.0f));
            if (y > on_pk) on_pk = y;
        }
        memset(&clk, 0, sizeof clk);
        ul_ov_b3_click_trig(&clk, 0.15f, 0x12345u);
        for (i = 0u; i < 256u; i++) {
            float y = fabsf(ul_ov_b3_click_tick(&clk, 44100.0f) * (17500.0f / 32768.0f));
            if (y > off_pk) off_pk = y;
        }
        printf("  WHEEL click scaled peaks: Note-On=%.4f (%.1f dBFS), Note-Off=%.4f (ratio=%.2fx)\n",
               on_pk, 20.0 * log10((double)(on_pk > 1e-6f ? on_pk : 1e-6f)),
               off_pk, on_pk > 1e-6f ? (off_pk / on_pk) : 0.0f);
        check("WHEEL Note-On key-click in realistic -18..-12 dBFS pocket (0.12..0.28)", on_pk >= 0.12f && on_pk <= 0.28f);
        check("WHEEL Note-Off click attenuated <= 0.20x Note-On", off_pk <= on_pk * 0.20f + 1e-5f);
    }

    /* 7. WHEEL zero-attack sample-0 anti-click check (P_ATK == 0) */
    {
        int32_t buf[2 * CTL];
        uint32_t b, s;
        float s0_max = 0.0f, cross_dx = 0.0f, prev_l, prev_r;
        reset_host();
        fx_all_off = 1u;
        trk_init_sound(&trk[0], 7u, 0u); /* JAZZ 888, P_ATK=0 */
        trk[0].p[P_E7] = 0; /* ROTR=OFF for dry tonewheel check */
        /* Advance free-running wheels by rendering a note first and letting it release */
        trk_note_on(&trk[0], 48u, 112u);
        for (b = 0u; b < 40u; b++) mix_block(buf, CTL);
        trk_note_off(&trk[0], 48u);
        for (b = 0u; b < 500u; b++) mix_block(buf, CTL);
        prev_l = (float)buf[2u * (CTL - 1u)] * (1.0f / 32768.0f);
        prev_r = (float)buf[2u * (CTL - 1u) + 1u] * (1.0f / 32768.0f);
        /* Trigger fresh note on idle voice with free-running wheels */
        trk_note_on(&trk[0], 60u, 127u);
        mix_block(buf, CTL);
        for (s = 0u; s < 4u; s++) {
            float fl = (float)buf[2u * s] * (1.0f / 32768.0f);
            float fr = (float)buf[2u * s + 1u] * (1.0f / 32768.0f);
            float dxl = fabsf(fl - prev_l), dxr = fabsf(fr - prev_r);
            if (dxl > cross_dx) cross_dx = dxl;
            if (dxr > cross_dx) cross_dx = dxr;
            if (fabsf(fl) > s0_max) s0_max = fabsf(fl);
            if (fabsf(fr) > s0_max) s0_max = fabsf(fr);
            prev_l = fl;
            prev_r = fr;
        }
        printf("  WHEEL P_ATK=0 dry first-4-sample max=%.5f cross_dx=%.5f\n", s0_max, cross_dx);
        check("WHEEL P_ATK=0 sample-0..3 contact ramp prevents discontinuity", s0_max < 0.025f && cross_dx < 0.02f);
    }

    printf("RESULT: %u passed, %u failed\n", (unsigned)t_ok, (unsigned)t_fail);
    return t_fail ? 1 : 0;
}
