/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Batch 2 — Track 2B: Exhaustive ENV, LFO & Modulator Test Suite & Audit
 *
 * Covers:
 *   1. ENV 1 & ENV 2 (ADSR monotonicity across short/medium/long times, PRO/STOCK curves,
 *      ENV SYNC across BPMs, ENV LOOP & QUANT, legato retrigger without zero-snap jumps,
 *      release tail to exact zero, ENV 2 standalone in SMAT 40 and legacy matrix)
 *   2. MSEG (multi-segment breakpoints, ONE / LOOP / PING modes, curve shaping -100..+100,
 *      rate scaling, zero discontinuities)
 *   3. LFO 1 & LFO 2 (all 11 waveforms 0..10, phase/retrigger NOTE vs FREE, fade-in,
 *      bipolar/unipolar range, tempo-sync division accuracy across BPMs 60..240)
 *   4. LFO Shaper (RAMP/STEP/SMOOTH, steps 2..16), Komplex Modulator (8 shapes, morph,
 *      entropy coherence, 1x rate/sync accuracy through mix_block), Tides2 (AD/AR/LOOP/AUDIO,
 *      slope/shape/smoothness/LP/wavefold, 1V/oct frequency scaling, zero NaNs, finite slew)
 *   5. SMAT 40 (all 40 slots simultaneously active, +/- depths, 5 curves, 4 polarities,
 *      unipolar AMP/DEP gain, LFO2 UNI handling, per-voice/per-block/VEL destination scaling,
 *      parameter backup/restore, M1..M40 ADD & VCA self-mod, ctrl_src scaling, bypass)
 *   6. Flavour (analog saturation/warmth/drift/detune across 0..100%, zero DC on silence,
 *      0% bit-identical bypass, bounded output, SM_DST_FLAV & SM_SRC_FLAV integration)
 *   7. Legacy mod.c invariants (bit-identical off, per-voice/per-block, MIDI CC1/CC11/AT/CC121,
 *      UNI LFO -> MD_CUT2/MD_MRPH fix)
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
#define FELUCCA_ID "FM-1_MOD_AUDIT"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v2.60-AUDIT"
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

/* Minimal Mutable Instruments DSP stubs */
void mi_cld_init(void) {}
void mi_cld_clear(void) {}
void mi_cld_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, int32_t h)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; }
void mi_bds_init(void) {}
void mi_bds_clear(void) {}
void mi_bds_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, float h, int32_t k)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)k; }
void mi_wrp_reset(uint32_t ti) { (void)ti; }
void mi_wrp_process(uint32_t ti, int32_t ee, const int32_t *in, int32_t *om, int32_t *os, uint32_t n, float a, float b, float c, float nm)
{ (void)ti; (void)ee; (void)in; (void)om; (void)os; (void)n; (void)a; (void)b; (void)c; (void)nm; }
void mi_wrp_vocoder_reset(uint32_t ti) { (void)ti; }
void mi_wrp_vocoder(uint32_t ti, const int32_t *c, const int32_t *m, int32_t *ol, int32_t *or_, uint32_t n, float r, float f, float mg, float cg)
{ (void)ti; (void)c; (void)m; (void)ol; (void)or_; (void)n; (void)r; (void)f; (void)mg; (void)cg; }
void mi_bsv_init(void *mem) { (void)mem; }
void mi_bsv_render(void *mem, int32_t b, int32_t rm, float nm, float wp, float gs, float gsh, float gd, float gw, int32_t fr, float *ol, float *or_, uint32_t n)
{ (void)mem; (void)b; (void)rm; (void)nm; (void)wp; (void)gs; (void)gsh; (void)gd; (void)gw; (void)fr; (void)ol; (void)or_; (void)n; }
void mi_bsv_rev_init(uint32_t p) { (void)p; }
void mi_bsv_rev_process(uint32_t p, float ra, float *il, float *ir, uint32_t n)
{ (void)p; (void)ra; (void)il; (void)ir; (void)n; }
unsigned mi_plx_size(int model) { (void)model; return 64u; }
int mi_plx_init(int model, void *mem, unsigned n) { (void)model; (void)mem; (void)n; return 0; }
void mi_plx_render(void *mem, const mi_plx_params_t *p, float *out, float *aux, unsigned n)
{ (void)mem; (void)p; (void)out; (void)aux; (void)n; }
unsigned mi_elx_size(void) { return 64u; }
void mi_elx_init(void *mem) { (void)mem; }
void mi_elx_render(void *mem, const mi_elx_params_t *q, int gate, float *out, unsigned n)
{ (void)mem; (void)q; (void)gate; (void)out; (void)n; }
unsigned mi_rgx_size(void) { return 64u; }
void mi_rgx_init(void *mem) { (void)mem; }
void mi_rgx_render(void *mem, const mi_rgx_params_t *p, float *out, float *aux, unsigned n)
{ (void)mem; (void)p; (void)out; (void)aux; (void)n; }
unsigned mi_brx_size(void) { return 64u; }
void mi_brx_init(void *mem) { (void)mem; }
void mi_brx_render(void *mem, const mi_brx_params_t *p, int16_t *out, unsigned n)
{ (void)mem; (void)p; (void)out; (void)n; }

/* ------------------------------------------------------------------ Helpers --- */
static int g_pass = 0, g_fail = 0;

static void check(const char *what, int ok)
{
    if (ok) {
        g_pass++;
    } else {
        g_fail++;
        printf("FAIL: %s\n", what);
    }
}

static uint32_t eng_by_name(const char *n)
{
    uint32_t e;
    for (e = 0u; e < NENGINES; e++)
        if (str_eq(ENGINES[e]->name, n))
            return e;
    return 0u;
}

static void host_reset_all(uint32_t eng, uint32_t preset)
{
    uint32_t i, k;
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&fx, 0, sizeof fx);
    memset(dly_buf, 0, sizeof dly_buf);
    memset(cho_buf, 0, sizeof cho_buf);
    memset(rev_comb, 0, sizeof rev_comb);
    memset(rev_ap, 0, sizeof rev_ap);
    memset(eng_mem, 0, sizeof eng_mem);
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);
    memset(ins, 0, sizeof ins);
    memset(ins_ul, 0, sizeof ins_ul);
    memset(&ul_ext, 0, sizeof ul_ext);
    memset(ul_smat, 0, sizeof ul_smat);
    memset(ul_smat_has, 0, sizeof ul_smat_has);
    memset(ul_smat_out, 0, sizeof ul_smat_out);
    memset(ul_smat_eff_amt, 0, sizeof ul_smat_eff_amt);
    memset((void *)ul_mac_v, 0, sizeof ul_mac_v);
    memset((void *)ul_mac_block_mrph, 0, sizeof ul_mac_block_mrph);
    memset((void *)ul_f2_mod_cut, 0, sizeof ul_f2_mod_cut);
    memset((void *)ul_f2_mod_res, 0, sizeof ul_f2_mod_res);
    memset(ul_envfol_q15, 0, sizeof ul_envfol_q15);
    memset(ul_alt_trk, 0, sizeof ul_alt_trk);
    memset(ul_alt_voice, 0, sizeof ul_alt_voice);
    memset(ul_spice_mod_off, 0, sizeof ul_spice_mod_off);
    memset(ul_kmpx_mrp_off, 0, sizeof ul_kmpx_mrp_off);
    memset(ul_kmpx_ent_off, 0, sizeof ul_kmpx_ent_off);
    memset(ul_flav_mod_off, 0, sizeof ul_flav_mod_off);
    memset(ul_kmpx_ent_rng, 0, sizeof ul_kmpx_ent_rng);
    rng_state = 0x12345678u;
    mod_seed = 0x2545F491u;
    ul_blk_id = 1u;
    memset(ul_lfo_shp, 0, sizeof ul_lfo_shp);
    memset(ul_mseg_cfg, 0, sizeof ul_mseg_cfg);
    memset(ul_mseg_rt, 0, sizeof ul_mseg_rt);
    memset(ul_mlane_cfg, 0, sizeof ul_mlane_cfg);
    memset(ul_mlane_rt, 0, sizeof ul_mlane_rt);
    memset(ul_mlane_val, 0, sizeof ul_mlane_val);
    memset(ul_spice_cfg, 0, sizeof ul_spice_cfg);
    memset(ul_ar_cfg, 0, sizeof ul_ar_cfg);
    memset(ul_zdf_v, 0, sizeof ul_zdf_v);
    memset(ul_t2_blk, 0, sizeof ul_t2_blk);
    memset(ul_lv_cfg, 0, sizeof ul_lv_cfg);
    memset(ul_lv_rt, 0, sizeof ul_lv_rt);
    memset(ul_kmpx_cfg, 0, sizeof ul_kmpx_cfg);
    memset(ul_kmpx_rt, 0, sizeof ul_kmpx_rt);
    memset(ul_kmpx_out, 0, sizeof ul_kmpx_out);
    memset(ul_flav_cfg, 0, sizeof ul_flav_cfg);
    memset(ul_flav_lp, 0, sizeof ul_flav_lp);
    memset(ul_flav_drift_ph, 0, sizeof ul_flav_drift_ph);
    memset(ul_nlock, 0, sizeof ul_nlock);
    memset(ul_nlock_lut, 0, sizeof ul_nlock_lut);
    memset(ul_nlock_has, 0, sizeof ul_nlock_has);
    ul_modpro_inited = 0u;
    lfo2_inited = 0u;
    ul_mpe_inited = 0u;
    memset(ul_lfo_v100, 0, sizeof ul_lfo_v100);
    memset(ul_xyz_cfg, 0, sizeof ul_xyz_cfg);
    memset(ul_xyz_cur, 0, sizeof ul_xyz_cur);
    memset(sk_v_env2, 0, sizeof sk_v_env2);
    memset(sk_v_stage2, 0, sizeof sk_v_stage2);
    memset(sk_m_env2, 0, sizeof sk_m_env2);
    memset(cy_lin, 0, sizeof cy_lin);
    memset(cy_y, 0, sizeof cy_y);
    memset(cy_st, 0, sizeof cy_st);
    memset(lfo_perlin_cyc, 0, sizeof lfo_perlin_cyc);
    memset(lfo2_perlin_cyc, 0, sizeof lfo2_perlin_cyc);
    memset(lfo_delay_ms, 0, sizeof lfo_delay_ms);
    memset(lfo_delay_cnt, 0, sizeof lfo_delay_cnt);
    memset(lfo_fade_q24, 0, sizeof lfo_fade_q24);
    memset(ul_v_env_f, 0, sizeof ul_v_env_f);
    memset(ul_v_env_q24_snap, 0, sizeof ul_v_env_q24_snap);
    memset(ul_pf_init, 0, sizeof ul_pf_init);
    memset(ul_trk_slew, 0, sizeof ul_trk_slew);
    memset(ul_voice_slew, 0, sizeof ul_voice_slew);
    memset(v_dc, 0, sizeof v_dc);
    memset(v_dce, 0, sizeof v_dce);
    memset(lfo_chao_y, 0, sizeof lfo_chao_y);
    memset(lfo_chao_cx, 0, sizeof lfo_chao_cx);
    memset(lfo_chao_half, 0, sizeof lfo_chao_half);
    memset(track_dist_adaa, 0, sizeof track_dist_adaa);
    lc_l1 = lc_l2 = lc_r1 = lc_r2 = dc_l = dc_r = dce_l = dce_r = 0;
    memset(lce, 0, sizeof lce);
    sb_lp1 = sb_lp2 = sb_lp3 = sb_lp4 = sb_env = sb_h1 = sb_h2 = sb_hl = 0;
    ul_lim_env = UL_LIM_T;
    ul_lim_hold = 0u;
    ul_master_f32_reset_state();
    memset(steal_on, 0, sizeof steal_on);
    memset(steal_sd_on, 0, sizeof steal_sd_on);
    memset(steal_dpan_on, 0, sizeof steal_dpan_on);
    memset(steal_pos, 0, sizeof steal_pos);
    memset(steal_len, 0, sizeof steal_len);
    MOD_W_CLEAR();

    lim_env = LIM_T;
    ul_curve_pro = 1u;
    for (i = 0u; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    song.g[G_BPM] = 120;
    song.g[G_RTYPE] = 0;
    song.master_q12 = MASTER_FULL;
    for (k = 0u; k < NTRK; k++) {
        track_t *t = &trk[k];
        for (i = 0u; i < P_E0; i++)
            t->p[i] = TP[i].def;
        t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
        t->p[P_LEVEL] = (k == 0u) ? 104 : 0;
        t->engine = t->eng_req = (uint8_t)(k == 0u ? eng : 0u);
        const engine_t *e = ENGINES[t->engine];
        for (i = 0u; i < 8u; i++)
            t->p[P_E0 + i] = e->edit[i].def;
        if (k == 0u && preset < e->npresets) {
            for (i = 0u; i < 8u; i++)
                t->p[P_E0 + i] = e->presets[preset].e[i];
        }
        t->lfo_fade = 32767;
        t->lfo_rnd = 0x517CC1B7u ^ ((k + 1u) * 0x9E3779B9u);
        eng_mem_claim(t);
    }
    lfo2_ensure_defaults();
    ul_modpro_ensure_defaults();
    ul_mpe_ensure_defaults();
}

static int32_t out_lr[2 * CTL];
static void step_blocks(uint32_t n, int *clip_out, int32_t *peak_out)
{
    uint32_t b, i;
    for (b = 0u; b < n; b++) {
        mix_block(out_lr, CTL);
        for (i = 0u; i < 2u * CTL; i++) {
            int32_t v = out_lr[i];
            int32_t av = v < 0 ? -v : v;
            if (peak_out && av > *peak_out) *peak_out = av;
            if (clip_out && av > 32767) (*clip_out)++;
        }
    }
}

static void legacy_slot(track_t *t, uint32_t k, int32_t s, int32_t d, int32_t a)
{
    t->p[P_M1SRC + 3u * k] = (int16_t)s;
    t->p[P_M1DST + 3u * k] = (int16_t)d;
    t->p[P_M1AMT + 3u * k] = (int16_t)a;
}

/* ==================================================================
 * 1. ENV 1 & ENV 2
 * ================================================================== */
static uint32_t measure_env1_atk_blocks(int32_t atk_val, uint8_t curve_pro)
{
    track_t *t = &trk[0];
    uint32_t b;
    host_reset_all(0u, 0u);
    ul_curve_pro = curve_pro;
    t->p[P_ATK] = (int16_t)atk_val;
    t->p[P_DEC] = 64;
    t->p[P_SUS] = 100;
    t->p[P_REL] = 32;
    t->p[P_ESYNC] = 0;
    trk_note_on(t, 60u, 127u);
    for (b = 1u; b <= 30000u; b++) {
        esync_coef(t);
        int32_t e = env_tick(t, &t->v[0], 4096);
        if (t->v[0].stage >= 2u || e >= 32767)
            return b;
    }
    return 0u;
}

static uint32_t measure_env1_dec_blocks(int32_t dec_val, int32_t sus_val, uint8_t curve_pro)
{
    track_t *t = &trk[0];
    uint32_t b;
    int32_t target = (sus_val * 32767) / 128 + 1024;
    host_reset_all(0u, 0u);
    ul_curve_pro = curve_pro;
    t->p[P_ATK] = 0;
    t->p[P_DEC] = (int16_t)dec_val;
    t->p[P_SUS] = (int16_t)sus_val;
    t->p[P_REL] = 32;
    trk_note_on(t, 60u, 127u);
    for (b = 1u; b <= 40000u; b++) {
        esync_coef(t);
        int32_t e = env_tick(t, &t->v[0], 4096);
        if (t->v[0].stage == 2u && e <= target)
            return b;
    }
    return 0u;
}

static uint32_t measure_env1_rel_blocks(int32_t rel_val, uint8_t curve_pro)
{
    track_t *t = &trk[0];
    uint32_t b;
    host_reset_all(0u, 0u);
    ul_curve_pro = curve_pro;
    t->p[P_ATK] = 0;
    t->p[P_DEC] = 0;
    t->p[P_SUS] = 127;
    t->p[P_REL] = (int16_t)rel_val;
    trk_note_on(t, 60u, 127u);
    for (b = 0u; b < 32u; b++) {
        esync_coef(t);
        (void)env_tick(t, &t->v[0], 4096);
    }
    trk_note_off(t, 60u);
    for (b = 1u; b <= 40000u; b++) {
        esync_coef(t);
        int32_t e = env_tick(t, &t->v[0], 4096);
        if (e == 0 && !t->v[0].active && t->v[0].stage == 0u)
            return b;
    }
    return 0u;
}

static void test_env1_and_env2(void)
{
    printf("[1] ENV 1 & ENV 2 (ADSR monotonicity, SYNC, LOOP, legato retrigger, release tail)...\n");

    /* 1A. ENV 1 Attack monotonicity (PRO & STOCK) */
    static const int32_t ATK_VALS[7] = {0, 16, 32, 64, 96, 112, 127};
    for (uint8_t cpro = 0u; cpro <= 1u; cpro++) {
        uint32_t prev = 0u;
        int mono_ok = 1;
        for (uint32_t k = 0u; k < 7u; k++) {
            uint32_t t_b = measure_env1_atk_blocks(ATK_VALS[k], cpro);
            if (t_b == 0u || (k > 0u && (ATK_VALS[k] > 16 ? t_b <= prev : t_b < prev)))
                mono_ok = 0;
            prev = t_b;
        }
        check(cpro ? "ENV 1 PRO Attack monotonicity (0..127)" : "ENV 1 STOCK Attack monotonicity (0..127)", mono_ok);
    }

    /* 1B. ENV 1 Decay monotonicity (PRO & STOCK) */
    static const int32_t DEC_VALS[5] = {8, 32, 64, 96, 120};
    for (uint8_t cpro = 0u; cpro <= 1u; cpro++) {
        uint32_t prev = 0u;
        int mono_ok = 1;
        for (uint32_t k = 0u; k < 5u; k++) {
            uint32_t t_b = measure_env1_dec_blocks(DEC_VALS[k], 32, cpro);
            if (t_b == 0u || (k > 0u && t_b <= prev))
                mono_ok = 0;
            prev = t_b;
        }
        check(cpro ? "ENV 1 PRO Decay monotonicity (8..120)" : "ENV 1 STOCK Decay monotonicity (8..120)", mono_ok);
    }

    /* 1C. ENV 1 Sustain levels monotonicity */
    {
        static const int32_t SUS_VALS[5] = {0, 32, 64, 96, 127};
        int32_t prev_s = -1;
        int sus_ok = 1;
        for (uint32_t k = 0u; k < 5u; k++) {
            track_t *t = &trk[0];
            uint32_t b;
            int32_t e = 0;
            host_reset_all(0u, 0u);
            t->p[P_ATK] = 0; t->p[P_DEC] = 0; t->p[P_SUS] = (int16_t)SUS_VALS[k];
            trk_note_on(t, 60u, 127u);
            for (b = 0u; b < 64u; b++) { esync_coef(t); e = env_tick(t, &t->v[0], 4096); }
            if (k == 0u && e > 32) sus_ok = 0;
            if (k > 0u && e <= prev_s) sus_ok = 0;
            prev_s = e;
        }
        check("ENV 1 Sustain convergence monotonic across 0..127", sus_ok && prev_s > 32000);
    }

    /* 1D. ENV 1 Release monotonicity & tail to exact 0 */
    {
        static const int32_t REL_VALS[5] = {8, 32, 64, 96, 120};
        for (uint8_t cpro = 0u; cpro <= 1u; cpro++) {
            uint32_t prev = 0u;
            int rel_ok = 1;
            for (uint32_t k = 0u; k < 5u; k++) {
                uint32_t t_b = measure_env1_rel_blocks(REL_VALS[k], cpro);
                if (t_b == 0u || (k > 0u && t_b <= prev))
                    rel_ok = 0;
                prev = t_b;
            }
            check(cpro ? "ENV 1 PRO Release monotonicity & zero tail" : "ENV 1 STOCK Release monotonicity & zero tail", rel_ok);
        }
    }

    /* 1E. ENV 1 Tempo SYNC accuracy across BPMs 60 / 120 / 240 */
    {
        static const int32_t BPMS[3] = {60, 120, 240};
        uint32_t atk_b[3] = {0u, 0u, 0u};
        for (uint32_t i = 0u; i < 3u; i++) {
            track_t *t = &trk[0];
            uint32_t b;
            host_reset_all(0u, 0u);
            song.g[G_BPM] = (int16_t)BPMS[i];
            t->p[P_ESYNC] = 1;
            t->p[P_ATK] = 64; /* 1/4 note = 1 beat */
            t->p[P_DEC] = 64;
            t->p[P_SUS] = 100;
            t->p[P_REL] = 32;
            trk_note_on(t, 60u, 127u);
            for (b = 1u; b <= 10000u; b++) {
                esync_coef(t);
                (void)env_tick(t, &t->v[0], 4096);
                if (t->v[0].stage >= 2u) { atk_b[i] = b; break; }
            }
        }
        check("ENV 1 SYNC halves attack time when BPM doubles (60->120->240)",
              atk_b[0] > atk_b[1] && atk_b[1] > atk_b[2] &&
              abs((int32_t)atk_b[0] - 2 * (int32_t)atk_b[1]) <= 4 &&
              abs((int32_t)atk_b[1] - 2 * (int32_t)atk_b[2]) <= 4);
    }

    /* 1F. ENV 1 Legato & Glide Retrigger (no harsh zero-snap) + ENV LOOP & QUANT */
    {
        track_t *t = &trk[0];
        int32_t e_before, e_after;
        uint32_t b;
        /* V_LEGATO: held note transition keeps envelope level smoothly */
        host_reset_all(0u, 0u);
        t->p[P_VOICE] = V_LEGATO;
        t->p[P_ATK] = 16; t->p[P_DEC] = 32; t->p[P_SUS] = 96; t->p[P_REL] = 40;
        trk_note_on(t, 60u, 120u);
        for (b = 0u; b < 120u; b++) { esync_coef(t); e_before = env_tick(t, &t->v[0], 4096); }
        trk_note_on(t, 64u, 110u);
        esync_coef(t);
        e_after = env_tick(t, &t->v[0], 4096);
        check("ENV 1 V_LEGATO note transition preserves envelope without zero-snap",
              e_before > 20000 && abs(e_after - e_before) < 1024 && t->v[0].note == 64u);

        /* V_MONO with GLIDE retrigger: sounding voice continues rising from current level */
        host_reset_all(0u, 0u);
        t->p[P_VOICE] = V_MONO;
        t->p[P_GLIDE] = 20;
        t->p[P_ATK] = 48; t->p[P_DEC] = 40; t->p[P_SUS] = 80;
        trk_note_on(t, 60u, 120u);
        for (b = 0u; b < 80u; b++) { esync_coef(t); e_before = env_tick(t, &t->v[0], 4096); }
        trk_note_on(t, 67u, 120u);
        esync_coef(t);
        e_after = env_tick(t, &t->v[0], 4096);
        check("ENV 1 V_MONO glide retrigger avoids harsh zero-snap jump",
              e_before > 18000 && e_after >= e_before - 512);

        /* ENV LOOP & QUANT */
        host_reset_all(0u, 0u);
        t->p[P_ATK] = 12; t->p[P_DEC] = 20; t->p[P_SUS] = 80;
        ul_lv_cfg[0].env_loop = 1u;
        ul_lv_cfg[0].env_quant = 16u;
        trk_note_on(t, 60u, 127u);
        uint32_t transitions = 0u;
        uint8_t prev_st = t->v[0].stage;
        for (b = 0u; b < 600u; b++) {
            esync_coef(t);
            (void)env_tick(t, &t->v[0], 4096);
            if (t->v[0].stage != prev_st) {
                transitions++;
                prev_st = t->v[0].stage;
            }
        }
        check("ENV 1 LOOP cycles ATK<->DEC repeatedly while gated", transitions >= 4u);
    }

    /* 1G. ENV 2 ADSR monotonicity, retrigger without zero-snap, release to 0, & SMAT standalone */
    {
        static const int32_t VALS[5] = {8, 32, 64, 96, 120};
        uint32_t prev_a = 0u, prev_d = 0u, prev_r = 0u;
        int e2_ok = 1;
        for (uint32_t k = 0u; k < 5u; k++) {
            track_t *t = &trk[0];
            uint32_t b, ta = 0u, td = 0u, tr = 0u;
            /* Attack */
            host_reset_all(0u, 0u);
            ul_ext.sk[0].eg2_atk = (uint8_t)VALS[k];
            ul_ext.sk[0].eg2_dec = 32u; ul_ext.sk[0].eg2_sus = 64u; ul_ext.sk[0].eg2_rel = 32u;
            legacy_slot(t, 0u, MS_ENV2, MD_CUT, 40);
            trk_note_on(t, 60u, 120u);
            for (b = 1u; b <= 30000u; b++) {
                int32_t q = env2_tick(0u, 0u, &ul_ext.sk[0]);
                if (sk_v_stage2[0][0] >= 2u || q >= 32767) { ta = b; break; }
            }
            if (!ta || (k > 0u && ta <= prev_a)) e2_ok = 0;
            prev_a = ta;

            /* Decay */
            host_reset_all(0u, 0u);
            ul_ext.sk[0].eg2_atk = 0u;
            ul_ext.sk[0].eg2_dec = (uint8_t)VALS[k];
            ul_ext.sk[0].eg2_sus = 20u; ul_ext.sk[0].eg2_rel = 32u;
            trk_note_on(t, 60u, 120u);
            for (b = 1u; b <= 40000u; b++) {
                int32_t q = env2_tick(0u, 0u, &ul_ext.sk[0]);
                if (sk_v_stage2[0][0] == 2u && q <= (20 * 32767) / 128 + 1024) { td = b; break; }
            }
            if (!td || (k > 0u && td <= prev_d)) e2_ok = 0;
            prev_d = td;

            /* Release to 0 */
            host_reset_all(0u, 0u);
            ul_ext.sk[0].eg2_atk = 0u; ul_ext.sk[0].eg2_dec = 0u;
            ul_ext.sk[0].eg2_sus = 127u;
            ul_ext.sk[0].eg2_rel = (uint8_t)VALS[k];
            trk_note_on(t, 60u, 120u);
            for (b = 0u; b < 16u; b++) (void)env2_tick(0u, 0u, &ul_ext.sk[0]);
            trk_note_off(t, 60u);
            for (b = 1u; b <= 40000u; b++) {
                int32_t q = env2_tick(0u, 0u, &ul_ext.sk[0]);
                if (q == 0 && sk_v_stage2[0][0] == 0u) { tr = b; break; }
            }
            if (!tr || (k > 0u && tr <= prev_r)) e2_ok = 0;
            prev_r = tr;
        }
        check("ENV 2 Attack/Decay/Release monotonicity & release tail to 0", e2_ok);

        /* ENV 2 retrigger without zero-snap + standalone SMAT SM_SRC_ENV2 tick */
        {
            track_t *t = &trk[0];
            int32_t e2_before, e2_after;
            uint32_t b;
            host_reset_all(0u, 0u);
            t->p[P_VOICE] = V_MONO;
            t->p[P_GLIDE] = 20;
            ul_ext.sk[0].eg2_atk = 40u; ul_ext.sk[0].eg2_dec = 40u;
            ul_ext.sk[0].eg2_sus = 96u; ul_ext.sk[0].eg2_rel = 40u;
            /* Route ONLY in SMAT 40 (no legacy P_M1..4 slot!) */
            ul_smat_fast_assign(0u, SM_SRC_ENV2, SM_DST_CUT, 60);
            trk_note_on(t, 60u, 120u);
            for (b = 0u; b < 40u; b++)
                step_blocks(1u, NULL, NULL);
            e2_before = sk_m_env2[0];
            trk_note_on(t, 64u, 120u);
            step_blocks(1u, NULL, NULL);
            e2_after = sk_m_env2[0];
            check("ENV 2 standalone in SMAT 40 ticks & retriggers without zero-snap",
                  e2_before > 10000 && e2_after >= e2_before);
        }
    }
}

/* ==================================================================
 * 2. MSEG
 * ================================================================== */
static void test_mseg(void)
{
    printf("[2] MSEG (multi-segment breakpoints, ONE/LOOP/PING, curve shaping, rate, continuity)...\n");

    /* 2A. Curve shaping monotonicity & endpoints (-100, -50, 0, +50, +100) */
    {
        static const int32_t CRVS[5] = {-100, -50, 0, 50, 100};
        int32_t mid[5];
        int crv_ok = 1;
        for (uint32_t i = 0u; i < 5u; i++) {
            int32_t c0 = ul_mseg_curve(0, CRVS[i]);
            int32_t c1 = ul_mseg_curve(32767, CRVS[i]);
            mid[i] = ul_mseg_curve(16384, CRVS[i]);
            if (c0 != 0 || c1 < 32700) crv_ok = 0;
            if (i > 0u && mid[i] >= mid[i - 1u]) crv_ok = 0;
        }
        check("MSEG curve shaping (-100..+100) endpoints exact & monotonic at midpoint",
              crv_ok && mid[2] == 16384 && mid[0] > 22000 && mid[4] < 10000);
    }

    /* 2B. MSEG_ONE multi-segment breakpoints (pts=2, 4, 8), hits peak, stops cleanly, continuous */
    {
        static const uint8_t PTS[3] = {2u, 4u, 8u};
        int one_ok = 1;
        for (uint32_t p = 0u; p < 3u; p++) {
            uint32_t pts = PTS[p], b;
            int32_t prev_v = 0, max_step = 0, peak_v = -32768;
            memset(&ul_mseg_cfg[0], 0, sizeof ul_mseg_cfg[0]);
            memset(&ul_mseg_rt[0][0], 0, sizeof ul_mseg_rt[0][0]);
            ul_mseg_cfg[0].mode = MSEG_ONE;
            ul_mseg_cfg[0].pts = (uint8_t)pts;
            ul_mseg_cfg[0].rate = 4u;
            for (uint32_t k = 0u; k < pts; k++) {
                ul_mseg_cfg[0].dur[k] = 64u;
                ul_mseg_cfg[0].crv[k] = (k & 1u) ? 40 : -40;
            }
            ul_mseg_cfg[0].lvl[0] = 0;
            ul_mseg_cfg[0].lvl[1] = 100;
            if (pts >= 4u) { ul_mseg_cfg[0].lvl[2] = -50; ul_mseg_cfg[0].lvl[3] = 0; }
            if (pts == 8u) {
                ul_mseg_cfg[0].lvl[2] = 60; ul_mseg_cfg[0].lvl[3] = -80;
                ul_mseg_cfg[0].lvl[4] = 90; ul_mseg_cfg[0].lvl[5] = -40;
                ul_mseg_cfg[0].lvl[6] = 30; ul_mseg_cfg[0].lvl[7] = 0;
            }
            if (pts == 2u) { ul_mseg_cfg[0].lvl[0] = 0; ul_mseg_cfg[0].lvl[1] = 0; }
            ul_mseg_voice_start(0u, 0u, 1);
            prev_v = ul_mseg_val_of(0u, 0u);
            for (b = 0u; b < 4000u; b++) {
                ul_mseg_tick_voice(0u, 0u, 1, CTL);
                int32_t v = ul_mseg_val_of(0u, 0u);
                int32_t dv = abs(v - prev_v);
                if (dv > max_step) max_step = dv;
                if (v > peak_v) peak_v = v;
                prev_v = v;
            }
            if (ul_mseg_rt[0][0].active != 0u || ul_mseg_val_of(0u, 0u) != 0) one_ok = 0;
            if (pts >= 4u && peak_v < 30000) one_ok = 0;
            if (max_step > 5500) one_ok = 0;
        }
        /* Sample-by-sample (n=1) continuity check at rate=32, dur=32 */
        {
            int32_t prev_v, max_s1 = 0;
            memset(&ul_mseg_cfg[0], 0, sizeof ul_mseg_cfg[0]);
            memset(&ul_mseg_rt[0][0], 0, sizeof ul_mseg_rt[0][0]);
            ul_mseg_cfg[0].mode = MSEG_ONE;
            ul_mseg_cfg[0].pts = 4u;
            ul_mseg_cfg[0].rate = 32u;
            for (uint32_t k = 0u; k < 4u; k++) ul_mseg_cfg[0].dur[k] = 32u;
            ul_mseg_cfg[0].lvl[0] = 0; ul_mseg_cfg[0].lvl[1] = 100;
            ul_mseg_cfg[0].lvl[2] = -100; ul_mseg_cfg[0].lvl[3] = 0;
            ul_mseg_voice_start(0u, 0u, 1);
            prev_v = ul_mseg_val_of(0u, 0u);
            for (uint32_t s = 0u; s < 5000u; s++) {
                ul_mseg_tick_voice(0u, 0u, 1, 1u);
                int32_t v = ul_mseg_val_of(0u, 0u);
                int32_t dv = abs(v - prev_v);
                if (dv > max_s1) max_s1 = dv;
                prev_v = v;
            }
            if (max_s1 > 1600 || ul_mseg_rt[0][0].active != 0u) one_ok = 0;
        }
        check("MSEG_ONE multi-segment breakpoints (2/4/8 pts), reaches peak & stops smoothly", one_ok);
    }

    /* 2C. MSEG_LOOP: sustains loop ls..le continuously while gated, releases to end on gate=0 */
    {
        uint32_t b;
        int32_t max_step_loop = 0, prev_v;
        int min_v = 32767, max_v = -32768;
        memset(&ul_mseg_cfg[0], 0, sizeof ul_mseg_cfg[0]);
        memset(&ul_mseg_rt[0][0], 0, sizeof ul_mseg_rt[0][0]);
        ul_mseg_cfg[0].mode = MSEG_LOOP;
        ul_mseg_cfg[0].pts = 6u;
        ul_mseg_cfg[0].loop_s = 1u;
        ul_mseg_cfg[0].loop_e = 4u;
        ul_mseg_cfg[0].rate = 4u;
        for (uint32_t k = 0u; k < 6u; k++) ul_mseg_cfg[0].dur[k] = 64u;
        ul_mseg_cfg[0].lvl[0] = 0;   ul_mseg_cfg[0].lvl[1] = 100;
        ul_mseg_cfg[0].lvl[2] = -60; ul_mseg_cfg[0].lvl[3] = 80;
        ul_mseg_cfg[0].lvl[4] = 20;  ul_mseg_cfg[0].lvl[5] = 0;
        ul_mseg_voice_start(0u, 0u, 1);
        prev_v = ul_mseg_val_of(0u, 0u);
        uint32_t wraps = 0u;
        uint8_t prev_seg = ul_mseg_rt[0][0].seg;
        for (b = 0u; b < 3000u; b++) {
            ul_mseg_tick_voice(0u, 0u, 1, CTL);
            int32_t v = ul_mseg_val_of(0u, 0u);
            int32_t dv = abs(v - prev_v);
            if (dv > max_step_loop) max_step_loop = dv;
            if (v < min_v) min_v = v;
            if (v > max_v) max_v = v;
            if (ul_mseg_rt[0][0].seg < prev_seg) wraps++;
            prev_seg = ul_mseg_rt[0][0].seg;
            prev_v = v;
        }
        /* Release gate at loop start to verify clean exit */
        while (ul_mseg_rt[0][0].seg != 1u) {
            ul_mseg_tick_voice(0u, 0u, 1, CTL);
        }
        for (b = 0u; b < 3000u; b++) {
            ul_mseg_tick_voice(0u, 0u, 0, CTL);
        }
        check("MSEG_LOOP loops ls..le continuously without jumps & exits on gate=0",
              wraps >= 2u && max_step_loop < 3500 && min_v < -15000 && max_v > 30000 &&
              ul_mseg_rt[0][0].active == 0u && ul_mseg_val_of(0u, 0u) == 0);
    }

    /* 2D. MSEG_PING: bounces forward & backward ls<->le with zero discontinuities */
    {
        uint32_t b, dir_flips = 0u;
        int32_t max_step_ping = 0, prev_v;
        int8_t prev_dir;
        memset(&ul_mseg_cfg[0], 0, sizeof ul_mseg_cfg[0]);
        memset(&ul_mseg_rt[0][0], 0, sizeof ul_mseg_rt[0][0]);
        ul_mseg_cfg[0].mode = MSEG_PING;
        ul_mseg_cfg[0].pts = 6u;
        ul_mseg_cfg[0].loop_s = 1u;
        ul_mseg_cfg[0].loop_e = 4u;
        ul_mseg_cfg[0].rate = 4u;
        for (uint32_t k = 0u; k < 6u; k++) ul_mseg_cfg[0].dur[k] = 64u;
        ul_mseg_cfg[0].lvl[0] = 0;  ul_mseg_cfg[0].lvl[1] = 100;
        ul_mseg_cfg[0].lvl[2] = 40; ul_mseg_cfg[0].lvl[3] = -80;
        ul_mseg_cfg[0].lvl[4] = 90; ul_mseg_cfg[0].lvl[5] = 0;
        ul_mseg_voice_start(0u, 0u, 1);
        prev_v = ul_mseg_val_of(0u, 0u);
        prev_dir = ul_mseg_rt[0][0].dir;
        for (b = 0u; b < 4000u; b++) {
            ul_mseg_tick_voice(0u, 0u, 1, CTL);
            int32_t v = ul_mseg_val_of(0u, 0u);
            int32_t dv = abs(v - prev_v);
            if (dv > max_step_ping) max_step_ping = dv;
            if (ul_mseg_rt[0][0].dir != prev_dir) {
                dir_flips++;
                prev_dir = ul_mseg_rt[0][0].dir;
            }
            prev_v = v;
        }
        check("MSEG_PING bounces ls<->le across multiple cycles with zero discontinuities",
              dir_flips >= 4u && max_step_ping < 3500 && ul_mseg_rt[0][0].active == 1u);
    }

    /* 2E. MSEG rate scaling (16 < 64 < 127 speed) */
    {
        static const uint8_t RATES[3] = {16u, 64u, 127u};
        uint32_t done_b[3] = {0u, 0u, 0u};
        for (uint32_t r = 0u; r < 3u; r++) {
            memset(&ul_mseg_cfg[0], 0, sizeof ul_mseg_cfg[0]);
            memset(&ul_mseg_rt[0][0], 0, sizeof ul_mseg_rt[0][0]);
            ul_mseg_cfg[0].mode = MSEG_ONE;
            ul_mseg_cfg[0].pts = 4u;
            ul_mseg_cfg[0].rate = RATES[r];
            for (uint32_t k = 0u; k < 4u; k++) ul_mseg_cfg[0].dur[k] = 32u;
            ul_mseg_cfg[0].lvl[0] = 0; ul_mseg_cfg[0].lvl[1] = 100;
            ul_mseg_cfg[0].lvl[2] = 50; ul_mseg_cfg[0].lvl[3] = 0;
            ul_mseg_voice_start(0u, 0u, 1);
            for (uint32_t b = 1u; b <= 10000u; b++) {
                ul_mseg_tick_voice(0u, 0u, 1, CTL);
                if (!ul_mseg_rt[0][0].active) { done_b[r] = b; break; }
            }
        }
        check("MSEG rate scaling monotonic (rate 127 faster than 64 faster than 16)",
              done_b[2] > 0u && done_b[2] < done_b[1] && done_b[1] < done_b[0]);
    }
}

/* ==================================================================
 * 3. LFO 1 & LFO 2
 * ================================================================== */
static void test_lfo1_and_lfo2(void)
{
    printf("[3] LFO 1 & LFO 2 (all 11 waves, phase/retrig, fade, BI/UNI, tempo-sync across BPMs)...\n");

    /* 3A. All 11 waveforms (0..10) on LFO 1 & LFO 2: bounded, varying, distinct */
    {
        int32_t sig1[11][8], sig2[11][8];
        int all_ok = 1;
        for (uint32_t w = 0u; w < 11u; w++) {
            track_t *t = &trk[0];
            int32_t min1 = 32767, max1 = -32768, min2 = 32767, max2 = -32768;
            host_reset_all(0u, 0u);
            t->p[P_LWAVE] = (int16_t)w;
            t->p[P_LRATE] = 88;
            t->p[P_LPOL] = 0;
            lfo2_cfg[0].p[L2_WAVE] = (uint8_t)w;
            lfo2_cfg[0].p[L2_RATE] = 88u;
            lfo2_cfg[0].p[L2_POL] = 0u;
            /* Populate Shaper for wave 6 */
            for (uint32_t i = 0u; i < UL_SHP_NODES; i++) {
                int8_t sv = (int8_t)((i & 1u) ? 85 : -85);
                ul_lfo_shp[0][0].val[i] = sv;
                ul_lfo_shp[0][1].val[i] = sv;
            }
            ul_lfo_shp[0][0].mode = SHP_RAMP;
            ul_lfo_shp[0][1].mode = SHP_RAMP;

            for (uint32_t b = 0u; b < 600u; b++) {
                track_lfo_tick(t);
                int32_t v1 = t->lfo_val;
                int32_t v2 = lfo2_val_of(0u);
                if (v1 < -32768 || v1 > 32767 || v2 < -32768 || v2 > 32767) all_ok = 0;
                if (v1 < min1) min1 = v1;
                if (v1 > max1) max1 = v1;
                if (v2 < min2) min2 = v2;
                if (v2 > max2) max2 = v2;
                if (b < 8u) {
                    sig1[w][b] = v1;
                    sig2[w][b] = v2;
                }
            }
            if ((max1 - min1) < 1000 || (max2 - min2) < 1000) {
                printf("  LFO wave %u degenerate range: LFO1 [%d..%d] LFO2 [%d..%d]\n", w, min1, max1, min2, max2);
                all_ok = 0;
            }
        }
        /* Verify LFO 2 waves 7..10 (PERLIN/LORENZ/ROSSLER/PATH2D) are NOT identical to Sine (wave 0) */
        int lfo2_ext_distinct = 1;
        for (uint32_t w = 7u; w <= 10u; w++) {
            int diff = 0;
            for (uint32_t k = 0u; k < 8u; k++)
                if (abs(sig2[w][k] - sig2[0][k]) > 100) diff = 1;
            if (!diff) lfo2_ext_distinct = 0;
        }
        /* Verify LFO 1 waves 7..10 distinct from Sine (wave 0) */
        int lfo1_ext_distinct = 1;
        for (uint32_t w = 7u; w <= 10u; w++) {
            int diff = 0;
            for (uint32_t k = 0u; k < 8u; k++)
                if (abs(sig1[w][k] - sig1[0][k]) > 100) diff = 1;
            if (!diff) lfo1_ext_distinct = 0;
        }
        check("LFO 1 & LFO 2 all 11 waveforms bounded and non-degenerate", all_ok);
        check("LFO 1 & LFO 2 waves 7..10 (PERLIN/LORENZ/ROSSLER/PATH2D) distinct from SINE",
              lfo1_ext_distinct && lfo2_ext_distinct);
    }

    /* 3B. Phase / Retrigger (NOTE vs FREE), Fade-in, Bipolar vs Unipolar range */
    {
        track_t *t = &trk[0];
        host_reset_all(0u, 0u);
        t->p[P_LWAVE] = 0; /* SIN */
        t->p[P_LRATE] = 64;
        t->p[P_LPHASE] = 64; /* 180 deg */
        t->p[P_LTRIG] = 0;   /* NOTE */
        t->p[P_LFADE] = 32;
        lfo2_cfg[0].p[L2_WAVE] = 0u;
        lfo2_cfg[0].p[L2_RATE] = 64u;
        lfo2_cfg[0].p[L2_PHASE] = 32u; /* 90 deg */
        lfo2_cfg[0].p[L2_TRIG] = 0u;
        lfo2_cfg[0].p[L2_FADE] = 32u;

        /* Advance phases away from start */
        for (uint32_t b = 0u; b < 50u; b++) track_lfo_tick(t);
        uint32_t ph1_before = t->lfo_ph, ph2_before = lfo2_st[0].ph;
        (void)ph1_before; (void)ph2_before;
        /* Fresh note-on triggers voice_lfo_trig_reset */
        trk_note_on(t, 60u, 100u);
        check("LFO 1 & LFO 2 TRIG=NOTE resets phase to PHASE<<25 and fade=0",
              t->lfo_ph == (64u << 25) && t->lfo_fade == 0 &&
              lfo2_st[0].ph == (32u << 25) && lfo2_st[0].fade == 0);

        /* Fade ramps monotonically up to 32767 */
        int fade_ok = 1;
        int32_t pf1 = t->lfo_fade, pf2 = lfo2_st[0].fade;
        for (uint32_t b = 0u; b < 2000u; b++) {
            track_lfo_tick(t);
            if (t->lfo_fade < pf1 || lfo2_st[0].fade < pf2) fade_ok = 0;
            pf1 = t->lfo_fade; pf2 = lfo2_st[0].fade;
        }
        check("LFO 1 & LFO 2 FADE ramps monotonically to 32767",
              fade_ok && t->lfo_fade == 32767 && lfo2_st[0].fade == 32767);

        /* TRIG=FREE does not reset phase on new phrase */
        trk_note_off(t, 60u);
        t->p[P_LTRIG] = 1;
        lfo2_cfg[0].p[L2_TRIG] = 1u;
        uint32_t free_ph1 = t->lfo_ph, free_ph2 = lfo2_st[0].ph;
        trk_note_on(t, 64u, 100u);
        check("LFO 1 & LFO 2 TRIG=FREE preserves running phase on note-on",
              t->lfo_ph == free_ph1 && lfo2_st[0].ph == free_ph2);

        /* Bipolar vs Unipolar */
        host_reset_all(0u, 0u);
        t->p[P_LWAVE] = 2; /* SAW */
        t->p[P_LRATE] = 90;
        t->p[P_LPOL] = 1; /* UNI */
        lfo2_cfg[0].p[L2_WAVE] = 2u;
        lfo2_cfg[0].p[L2_RATE] = 90u;
        lfo2_cfg[0].p[L2_POL] = 1u; /* UNI */
        int32_t umin1 = 32767, umax1 = -32768, umin2 = 32767, umax2 = -32768;
        for (uint32_t b = 0u; b < 400u; b++) {
            track_lfo_tick(t);
            if (t->lfo_val < umin1) umin1 = t->lfo_val;
            if (t->lfo_val > umax1) umax1 = t->lfo_val;
            if (lfo2_val_of(0u) < umin2) umin2 = lfo2_val_of(0u);
            if (lfo2_val_of(0u) > umax2) umax2 = lfo2_val_of(0u);
        }
        check("LFO 1 & LFO 2 POL=UNI strictly in [0..32767]",
              umin1 >= 0 && umax1 > 30000 && umin2 >= 0 && umax2 > 30000);
    }

    /* 3C. Tempo-sync division accuracy across BPMs 60 / 120 / 173 / 240 */
    {
        static const int32_t BPMS[4] = {60, 120, 173, 240};
        static const uint8_t SYNCS[6] = {3u, 4u, 5u, 6u, 7u, 8u}; /* 1/1, 1/2, 1/4, 1/8, 8T, 1/16 */
        int sync_ok = 1;
        for (uint32_t bi = 0u; bi < 4u; bi++) {
            for (uint32_t si = 0u; si < 6u; si++) {
                track_t *t = &trk[0];
                uint8_t sdiv = SYNCS[si];
                host_reset_all(0u, 0u);
                song.g[G_BPM] = (int16_t)BPMS[bi];
                t->p[P_LSYNC] = sdiv;
                lfo2_cfg[0].p[L2_SYNC] = sdiv;
                uint32_t expected_samp = div_samples(LSYNC_DIV[sdiv]);
                uint32_t expected_blk = (expected_samp + CTL / 2u) / CTL;
                uint32_t w1 = 0u, w2 = 0u;
                uint32_t prev1 = t->lfo_ph, prev2 = lfo2_st[0].ph;
                for (uint32_t b = 1u; b <= expected_blk + 50u; b++) {
                    track_lfo_tick(t);
                    if (!w1 && t->lfo_ph < prev1) w1 = b;
                    if (!w2 && lfo2_st[0].ph < prev2) w2 = b;
                    prev1 = t->lfo_ph; prev2 = lfo2_st[0].ph;
                    if (w1 && w2) break;
                }
                int32_t err1 = abs((int32_t)w1 - (int32_t)expected_blk);
                int32_t err2 = abs((int32_t)w2 - (int32_t)expected_blk);
                if (!w1 || !w2 || err1 > 1 || err2 > 1) {
                    printf("  SYNC fail BPM=%d sync=%u: w1=%u w2=%u exp=%u\n", BPMS[bi], sdiv, w1, w2, expected_blk);
                    sync_ok = 0;
                }
            }
        }
        check("LFO 1 & LFO 2 tempo-sync accuracy within 1 block across BPMs 60..240", sync_ok);
    }
}

/* ==================================================================
 * 4. LFO SHAPER, KOMPLEX MODULATOR & TIDES2
 * ================================================================== */
static void test_shaper_komplex_tides2(void)
{
    printf("[4] LFO Shaper, Komplex Modulator & Tides2...\n");

    /* 4A. LFO Shaper: RAMP / STEP / SMOOTH across steps=2, 4, 8, 16 */
    {
        static const uint8_t STEPS[4] = {2u, 4u, 8u, 16u};
        int shp_ok = 1;
        for (uint32_t si = 0u; si < 4u; si++) {
            uint8_t n = STEPS[si];
            for (uint32_t li = 0u; li < 2u; li++) {
                ul_shaper_t *sp = &ul_lfo_shp[0][li];
                memset(sp, 0, sizeof *sp);
                sp->steps = n;
                for (uint32_t k = 0u; k < n; k++)
                    sp->val[k] = (int8_t)((k & 1u) ? 80 : -80);

                /* STEP mode: piecewise constant inside each node */
                sp->mode = SHP_STEP;
                for (uint32_t k = 0u; k < n; k++) {
                    uint32_t ph_a = (uint32_t)(((uint64_t)k << 32) / n) + 1000u;
                    uint32_t ph_b = (uint32_t)(((uint64_t)(k + 1u) << 32) / n) - 1000u;
                    int32_t va = ul_shaper_eval(0u, li, ph_a);
                    int32_t vb = ul_shaper_eval(0u, li, ph_b);
                    int32_t exp_v = (int32_t)sp->val[k] * 32767 / 100;
                    if (va != exp_v || vb != exp_v) shp_ok = 0;
                }

                /* RAMP & SMOOTH: continuous across full phase including wrap n-1 -> 0 */
                for (uint32_t md = SHP_RAMP; md <= SHP_SMOOTH; md += (SHP_SMOOTH - SHP_RAMP)) {
                    sp->mode = (uint8_t)md;
                    int32_t prev = ul_shaper_eval(0u, li, 0u);
                    int32_t max_dv = 0;
                    for (uint32_t p = 1u; p <= 512u; p++) {
                        uint32_t ph = (p == 512u) ? 0u : (p << 23);
                        int32_t v = ul_shaper_eval(0u, li, ph);
                        int32_t dv = abs(v - prev);
                        if (dv > max_dv) max_dv = dv;
                        if (v < -32767 || v > 32767) shp_ok = 0;
                        prev = v;
                    }
                    if (max_dv > 3500) shp_ok = 0;
                }
            }
        }
        check("LFO Shaper STEP/RAMP/SMOOTH across steps 2/4/8/16 continuous & exact", shp_ok);
    }

    /* 4B. Komplex Modulator: all 8 shapes, morph 0->50->100, entropy coherence, 1x rate/sync through mix_block */
    {
        int kmpx_ok = 1;
        /* Check all 8 shapes individually */
        for (uint32_t sh = 0u; sh < KMPX_SHP_N; sh++) {
            host_reset_all(0u, 0u);
            ul_kmpx_cfg[0][0].shape_a = (uint8_t)sh;
            ul_kmpx_cfg[0][0].shape_b = (uint8_t)sh;
            ul_kmpx_cfg[0][0].morph = 0u;
            ul_kmpx_cfg[0][0].entropy = 0u;
            ul_kmpx_cfg[0][0].rate = 96u;
            int32_t mn = 32767, mx = -32768;
            for (uint32_t b = 0u; b < 400u; b++) {
                ul_modpro_block_tick(0u);
                int32_t v = ul_kmpx_q15(0u, 0u);
                if (v < -32767 || v > 32767) kmpx_ok = 0;
                if (v < mn) mn = v;
                if (v > mx) mx = v;
            }
            if ((mx - mn) < 5000) kmpx_ok = 0;
        }
        check("Komplex all 8 shapes bounded [-32767..32767] & active", kmpx_ok);

        /* Morph 0% vs 50% vs 100% */
        {
            ul_kmpx_cfg_t c;
            memset(&c, 0, sizeof c);
            c.shape_a = KMPX_SINE; c.shape_b = KMPX_SQR; c.entropy = 0u;
            uint32_t ph = 0x20000000u; /* 45 deg: sine~23170, sqr=32767 */
            c.morph = 0u;   int32_t v0 = ul_kmpx_eval_preview(&c, ph, 0, 0, 1u);
            c.morph = 50u;  int32_t v50 = ul_kmpx_eval_preview(&c, ph, 0, 0, 1u);
            c.morph = 100u; int32_t v100 = ul_kmpx_eval_preview(&c, ph, 0, 0, 1u);
            check("Komplex morph 0/50/100 interpolates A->midpoint->B cleanly",
                  abs(v0 - 23170) < 200 && v100 == 32767 && abs(v50 - (v0 + v100) / 2) <= 2);
        }

        /* Entropy > 0 on KMPX_STEP stays cycle-coherent (doesn't re-seed every block) */
        {
            host_reset_all(0u, 0u);
            ul_kmpx_cfg[0][0].shape_a = KMPX_STEP;
            ul_kmpx_cfg[0][0].shape_b = KMPX_STEP;
            ul_kmpx_cfg[0][0].morph = 0u;
            ul_kmpx_cfg[0][0].entropy = 20u;
            ul_kmpx_cfg[0][0].rate = 24u;
            uint32_t jumps = 0u;
            int32_t prev = 0;
            for (uint32_t b = 0u; b < 64u; b++) {
                ul_modpro_block_tick(0u);
                int32_t v = ul_kmpx_q15(0u, 0u);
                if (b > 0u && abs(v - prev) > 12000) jumps++;
                prev = v;
            }
            check("Komplex entropy > 0 keeps KMPX_STEP cycle-coherent (no per-block random noise)",
                  jumps <= 4u);
        }

        /* Komplex 1x tempo-sync accuracy through FULL mix_block (verifies no 2x double-tick!) */
        {
            host_reset_all(0u, 0u);
            song.g[G_BPM] = 120;
            ul_kmpx_cfg[0][0].shape_a = KMPX_SAW;
            ul_kmpx_cfg[0][0].sync = 6u; /* 1/8 note: 22050 samples = ~689 blocks */
            ul_kmpx_cfg[0][0].entropy = 0u;
            ul_kmpx_rt[0][0].ph = 0u;
            uint32_t expected_blk = (div_samples(LSYNC_DIV[6]) + CTL / 2u) / CTL;
            uint32_t wrap_b = 0u;
            uint32_t prev_ph = ul_kmpx_rt[0][0].ph;
            for (uint32_t b = 1u; b <= expected_blk + 50u; b++) {
                step_blocks(1u, NULL, NULL);
                if (ul_kmpx_rt[0][0].ph < prev_ph) { wrap_b = b; break; }
                prev_ph = ul_kmpx_rt[0][0].ph;
            }
            check("Komplex LFO tempo-sync runs at exact 1x through mix_block (not 2x)",
                  wrap_b > 0u && abs((int32_t)wrap_b - (int32_t)expected_blk) <= 2);
        }
    }

    /* 4C. Tides2: AD / AR / LOOP / AUDIO, slope/shape/smoothness, 1V/oct scaling, zero NaNs, finite slew */
    {
        /* AD & AR gate behavior */
        host_reset_all(0u, 0u);
        ul_ar_cfg[0].t2_mode = T2M_AD;
        ul_ar_cfg[0].t2_slope = 30u;
        ul_ar_cfg[0].t2_shape = 50u;
        ul_ar_cfg[0].t2_smooth = 50u;
        ul_ar_cfg[0].t2_tune = 36;
        trk[0].v[0].note = 60u; trk[0].v[0].gate = 1u;
        float peak_ad = -2.0f;
        int finite_ok = 1;
        for (uint32_t b = 0u; b < 300u; b++) {
            ul_tides2_block(&trk[0], &trk[0].v[0], 0u, 0u, CTL);
            for (uint32_t i = 0u; i < CTL; i++) {
                float s = ul_t2_blk[0][0][i];
                if (!isfinite(s) || s < -1.0001f || s > 1.0001f) finite_ok = 0;
                if (s > peak_ad) peak_ad = s;
            }
        }
        float end_ad = ul_t2_blk[0][0][CTL - 1u];
        check("Tides2 AD rises to peak then completes to -1.0", finite_ok && peak_ad > 0.8f && end_ad < -0.95f);

        /* AR holds peak while gated then releases on gate=0 */
        host_reset_all(0u, 0u);
        ul_ar_cfg[0].t2_mode = T2M_AR;
        ul_ar_cfg[0].t2_slope = 50u;
        ul_ar_cfg[0].t2_shape = 50u;
        ul_ar_cfg[0].t2_smooth = 50u;
        ul_ar_cfg[0].t2_tune = 36;
        trk[0].v[0].note = 60u; trk[0].v[0].gate = 1u;
        for (uint32_t b = 0u; b < 200u; b++)
            ul_tides2_block(&trk[0], &trk[0].v[0], 0u, 0u, CTL);
        float hold_ar = ul_t2_blk[0][0][CTL - 1u];
        trk[0].v[0].gate = 0u;
        for (uint32_t b = 0u; b < 200u; b++)
            ul_tides2_block(&trk[0], &trk[0].v[0], 0u, 0u, CTL);
        float rel_ar = ul_t2_blk[0][0][CTL - 1u];
        check("Tides2 AR sustains high while gated & releases to -1.0 on gate=0",
              hold_ar > 0.95f && rel_ar < -0.95f);

        /* LOOP across shape (0,50,100), slope (10,50,90), smoothness (10 LP, 50 bypass, 95 wavefold) */
        int loop_ok = 1;
        static const uint8_t VAL3[3] = {10u, 50u, 90u};
        for (uint32_t sh = 0u; sh < 3u; sh++) {
            for (uint32_t sl = 0u; sl < 3u; sl++) {
                for (uint32_t sm = 0u; sm < 3u; sm++) {
                    host_reset_all(0u, 0u);
                    ul_ar_cfg[0].t2_mode = T2M_LOOP;
                    ul_ar_cfg[0].t2_shape = VAL3[sh];
                    ul_ar_cfg[0].t2_slope = VAL3[sl];
                    ul_ar_cfg[0].t2_smooth = VAL3[sm];
                    ul_ar_cfg[0].t2_tune = 48;
                    trk[0].v[0].note = 60u; trk[0].v[0].gate = 1u;
                    float prev = 0.0f, max_slew = 0.0f;
                    for (uint32_t b = 0u; b < 250u; b++) {
                        ul_tides2_block(&trk[0], &trk[0].v[0], 0u, 0u, CTL);
                        for (uint32_t i = 0u; i < CTL; i++) {
                            float s = ul_t2_blk[0][0][i];
                            if (!isfinite(s) || s < -1.0001f || s > 1.0001f) loop_ok = 0;
                            if (b > 0u || i > 0u) {
                                float ds = fabsf(s - prev);
                                if (ds > max_slew) max_slew = ds;
                            }
                            prev = s;
                        }
                    }
                    if (max_slew > 0.4f) loop_ok = 0;
                }
            }
        }
        check("Tides2 LOOP all 27 shape/slope/smoothness combos: zero NaN, bounded, finite slew", loop_ok);

        /* AUDIO mode: 1V/oct frequency scaling across notes 48, 60, 72 */
        {
            static const uint8_t NOTES[3] = {48u, 60u, 72u};
            uint32_t zc[3] = {0u, 0u, 0u};
            int aud_ok = 1;
            for (uint32_t ni = 0u; ni < 3u; ni++) {
                host_reset_all(0u, 0u);
                ul_ar_cfg[0].t2_mode = T2M_AUDIO;
                ul_ar_cfg[0].t2_slope = 50u;
                ul_ar_cfg[0].t2_shape = 50u;
                ul_ar_cfg[0].t2_smooth = 50u;
                ul_ar_cfg[0].t2_ktrk = 100u;
                trk[0].v[0].note = NOTES[ni];
                trk[0].v[0].gate = 1u;
                float prev = 0.0f;
                for (uint32_t b = 0u; b < 500u; b++) {
                    ul_tides2_block(&trk[0], &trk[0].v[0], 0u, 0u, CTL);
                    for (uint32_t i = 0u; i < CTL; i++) {
                        float s = ul_t2_blk[0][0][i];
                        if (!isfinite(s) || s < -1.0001f || s > 1.0001f) aud_ok = 0;
                        if (prev <= 0.0f && s > 0.0f) zc[ni]++;
                        prev = s;
                    }
                }
            }
            double r1 = (double)zc[1] / (double)(zc[0] ? zc[0] : 1u);
            double r2 = (double)zc[2] / (double)(zc[1] ? zc[1] : 1u);
            check("Tides2 AUDIO 1V/oct doubles frequency per octave (48->60->72)",
                  aud_ok && zc[0] > 30u && r1 > 1.92 && r1 < 2.08 && r2 > 1.92 && r2 < 2.08);
        }
    }
}

/* ==================================================================
 * 5. SMAT 40
 * ================================================================== */
static void test_smat40(void)
{
    printf("[5] SMAT 40 (40 active slots, +/- depth, 5 curves, 4 pols, unipolar AMP/DEP, cross-mod)...\n");

    /* 5A. Curves (LIN, EXP, LOG, SCURVE, STEP) & Polarities (BI, UNI, ABS, GATE) */
    {
        int32_t lin_p = sm_shape_val(16384, SM_CRV_LIN, SM_POL_BI, 1);
        int32_t exp_p = sm_shape_val(16384, SM_CRV_EXP, SM_POL_BI, 1);
        int32_t log_p = sm_shape_val(16384, SM_CRV_LOG, SM_POL_BI, 1);
        int32_t scv_p = sm_shape_val(16384, SM_CRV_SCURVE, SM_POL_BI, 1);
        int32_t stp_p = sm_shape_val(15000, SM_CRV_STEP, SM_POL_BI, 1);
        check("SMAT curves at +0.5: EXP < LIN < LOG, SCURVE=0.5, STEP quantized to 4096",
              lin_p == 16384 && exp_p < lin_p && log_p > lin_p && abs(scv_p - 16384) <= 4 &&
              stp_p == (15000 / 4096) * 4096);

        int32_t u_neg = sm_shape_val(-32768, SM_CRV_LIN, SM_POL_UNI, 1);
        int32_t u_zer = sm_shape_val(0, SM_CRV_LIN, SM_POL_UNI, 1);
        int32_t a_neg = sm_shape_val(-20000, SM_CRV_LIN, SM_POL_ABS, 1);
        int32_t g_lo  = sm_shape_val(4096, SM_CRV_LIN, SM_POL_GATE, 1);
        int32_t g_hi  = sm_shape_val(4097, SM_CRV_LIN, SM_POL_GATE, 1);
        check("SMAT polarities UNI/ABS/GATE map ranges & gate threshold accurately",
              u_neg == 0 && u_zer == 16384 && a_neg == 20000 && g_lo == 0 && g_hi == 32767);
    }

    /* 5B. Unipolar source (MODW/ENV) on SM_DST_AMP & LFO1_DEP closes to 0 at 0 (default SM_POL_BI),
     *     and SM_SRC_LFO2 with L2_POL=1 works without double-unipolarization */
    {
        track_t *t = &trk[0];
        vmod_t m;
        int32_t pit = 0, cut = 0, shp = 0, gain = 32767;
        host_reset_all(0u, 0u);
        t->mw = 0u;
        ul_smat_fast_assign(0u, SM_SRC_MODW, SM_DST_AMP, 100);
        ul_smat_fast_assign(0u, SM_SRC_MODW, SM_DST_LFO1_DEP, 100);
        ul_smat_block_begin(t, 0u);
        ul_smat_voice(t, &t->v[0], &pit, &cut, &shp, &gain, 0);
        check("SMAT unipolar MODW=0 -> AMP +100 closes gain to 0 & LFO1_DEP to 0",
              gain == 0 && ul_smat_ldep1[0] == 0);
        ul_smat_block_end(t, 0u);

        t->mw = 127u;
        gain = 32767;
        ul_smat_block_begin(t, 0u);
        ul_smat_voice(t, &t->v[0], &pit, &cut, &shp, &gain, 0);
        check("SMAT unipolar MODW=127 -> AMP +100 opens gain to full", gain >= 32760 && ul_smat_ldep1[0] >= 32760);
        ul_smat_block_end(t, 0u);

        /* LFO2 UNI + SMAT SM_POL_UNI should span [0..32767] (min near 0, not 16384!) */
        host_reset_all(0u, 0u);
        lfo2_cfg[0].p[L2_WAVE] = 2u; /* SAW */
        lfo2_cfg[0].p[L2_RATE] = 96u;
        lfo2_cfg[0].p[L2_POL] = 1u;  /* UNI */
        int32_t idx = ul_smat_fast_assign(0u, SM_SRC_LFO2, SM_DST_PAN, 100);
        ul_smat[0][idx].pol = SM_POL_UNI;
        int32_t min_o = 32767, max_o = -32768;
        for (uint32_t b = 0u; b < 300u; b++) {
            lfo2_tick(0u);
            ul_smat_block_begin(t, 0u);
            int32_t o = ul_smat_out[0][idx];
            if (o < min_o) min_o = o;
            if (o > max_o) max_o = o;
            ul_smat_block_end(t, 0u);
        }
        check("SMAT SM_SRC_LFO2 with L2_POL=1 & SM_POL_UNI spans full [0..32767]",
              min_o < 1500 && max_o > 31000);
        (void)m;
    }

    /* 5C. All 40 slots simultaneously active: +/- depths, destination scaling, backup/restore,
     *     M1..M40 ADD & VCA self-modulation, ctrl_src scaling, bypass, note-time VEL */
    {
        track_t *t = &trk[0];
        host_reset_all(0u, 0u);
        t->p[P_PAN] = 0;
        t->p[P_DIST] = 40;
        t->p[P_CHOR] = 50;
        t->p[P_DLY] = 60;
        t->p[P_REV] = 70;
        t->p[P_E0] = 64;
        t->mw = 127u;
        t->at = 64u;

        /* Positive vs Negative depth symmetry on PAN */
        int32_t s_pos = ul_smat_fast_assign(0u, SM_SRC_MODW, SM_DST_PAN, 50);
        ul_smat_block_begin(t, 0u);
        int16_t pan_pos = t->p[P_PAN];
        ul_smat_block_end(t, 0u);
        check("SMAT PAN +50 with MODW=127 moves PAN positive & restores to 0",
              pan_pos > 55 && pan_pos <= 63 && t->p[P_PAN] == 0);

        ul_smat[0][s_pos].amt = -50;
        ul_smat_block_begin(t, 0u);
        int16_t pan_neg = t->p[P_PAN];
        ul_smat_block_end(t, 0u);
        check("SMAT PAN -50 with MODW=127 moves PAN symmetrically negative & restores",
              pan_neg < -55 && pan_neg >= -64 && t->p[P_PAN] == 0);

        /* Bypass toggle */
        int active_after = ul_smat_toggle_active(0u, (uint32_t)s_pos);
        ul_smat_block_begin(t, 0u);
        int16_t pan_byp = t->p[P_PAN];
        ul_smat_block_end(t, 0u);
        check("SMAT bypass disables slot cleanly", active_after == 0 && pan_byp == 0);

        /* Populate ALL 40 slots simultaneously (including ADD & VCA self-mod, ctrl_src, voice & block dests) */
        host_reset_all(0u, 0u);
        t->mw = 127u;
        t->at = 127u;
        t->p[P_PAN] = 0;
        t->p[P_E0] = 50;
        ul_flav_cfg[0] = 20u;
        ul_kmpx_cfg[0][0].morph = 40u;

        /* Slot 0: MODW -> CUT +80, scaled by ctrl_src=AT (+100) */
        ul_smat[0][0] = (ul_smod_slot_t){SM_SRC_MODW, SM_DST_CUT, 80, SM_CRV_LIN, SM_POL_UNI, 0, 0, SM_SRC_AT, 100};
        /* Slot 1: AT -> PITCH +50, ADD self-modulated by Slot 2 (even from base amt=0? keep 20 + +40) */
        ul_smat[0][1] = (ul_smod_slot_t){SM_SRC_AT, SM_DST_PITCH, 20, SM_CRV_LIN, SM_POL_UNI, 0, 0, 0, 0};
        /* Slot 2: MODW -> SM_DST_M2_AMT (+40 ADD onto Slot 1!) */
        ul_smat[0][2] = (ul_smod_slot_t){SM_SRC_MODW, SM_DST_M1_AMT + 1u, 40, SM_CRV_LIN, SM_POL_UNI, 0, 0, 0, 0};
        /* Slot 3: MODW -> PAN +100, VCA self-modulated by Slot 4 to 50% */
        ul_smat[0][3] = (ul_smod_slot_t){SM_SRC_MODW, SM_DST_PAN, 100, SM_CRV_LIN, SM_POL_UNI, 0, 0, 0, 0};
        /* Slot 4: EXPR -> SM_DST_M4_AMT (-50 VCA onto Slot 3 -> 50% scale!) */
        ul_smat[0][4] = (ul_smod_slot_t){SM_SRC_EXPR, SM_DST_M1_AMT + 3u, -50, SM_CRV_LIN, SM_POL_UNI, 1u, 0, 0, 0};
        /* Slot 5: ENV -> SHP +60 */
        ul_smat[0][5] = (ul_smod_slot_t){SM_SRC_ENV, SM_DST_SHP, 60, SM_CRV_SCURVE, SM_POL_UNI, 0, 0, 0, 0};
        /* Slot 6: KEY -> VEL +50 */
        ul_smat[0][6] = (ul_smod_slot_t){SM_SRC_KEY, SM_DST_VEL, 50, SM_CRV_LIN, SM_POL_BI, 0, 0, 0, 0};
        /* Slots 7..39: fill remaining 33 slots across diverse sources & destinations */
        static const uint8_t EXTRA_DSTS[12] = {
            SM_DST_E1, SM_DST_E2, SM_DST_DIST, SM_DST_CHO, SM_DST_DLY, SM_DST_REV,
            SM_DST_CUT2, SM_DST_RES2, SM_DST_MRPH, SM_DST_KMPX_MRP, SM_DST_KMPX_ENT, SM_DST_FLAV
        };
        for (uint32_t k = 7u; k < UL_SMAT_SLOTS; k++) {
            uint8_t src = (uint8_t)(SM_SRC_LFO + ((k - 7u) % 12u));
            uint8_t dst = EXTRA_DSTS[(k - 7u) % 12u];
            int8_t amt = (int8_t)((k & 1u) ? -12 : 12);
            if (k == 38u) dst = SM_DST_M25_AMT + 15u; /* M40_AMT self-mod! */
            ul_smat[0][k] = (ul_smod_slot_t){src, dst, amt, (uint8_t)(k % SM_CRV_N), (uint8_t)(k % SM_POL_N), 0, 0, 0, 0};
        }
        ul_smat_refresh_flags(0u);
        check("SMAT 40 active count == 40", ul_smat_active_count(0u) == 40u);

        int16_t keep_p[P_COUNT];
        memcpy(keep_p, t->p, sizeof keep_p);

        ul_smat_block_begin(t, 0u);
        int32_t eff1 = ul_smat_eff_amt[0][1];
        int32_t eff3 = ul_smat_eff_amt[0][3];
        int16_t pan_vca = t->p[P_PAN];
        int32_t pit = 0, cut = 0, shp = 0, gain = 32767;
        ul_smat_voice(t, &t->v[0], &pit, &cut, &shp, &gain, 16384);
        ul_smat_block_end(t, 0u);

        check("SMAT 40 ADD self-mod (20 + 39 = 59) & VCA self-mod (100 * 0.5 ~ 51)",
              eff1 == 59 && eff3 >= 50 && eff3 <= 51 && pan_vca >= 60 && pan_vca <= 63 && cut > 8000 && pit > 100);
        check("SMAT 40 block_end restores all track parameters bit-identically",
              memcmp(keep_p, t->p, sizeof keep_p) == 0);

        /* SM_DST_VEL on note-on */
        uint32_t modv_hi = mod_note(t, 84u, 64u); /* +24 st -> positive VEL offset */
        uint32_t modv_lo = mod_note(t, 36u, 64u); /* -24 st -> negative VEL offset */
        check("SMAT SM_DST_VEL offsets note-on velocity cleanly & clamps 1..127",
              modv_hi > 64u && modv_hi <= 127u && modv_lo < 64u && modv_lo >= 1u);

        /* Full 40-slot audio render stability (0 clips, 0 NaN, clean release) */
        trk_note_on(t, 60u, 100u);
        trk_note_on(t, 64u, 100u);
        int clip_c = 0; int32_t pk = 0;
        step_blocks(200u, &clip_c, &pk);
        trk_note_off(t, 60u);
        trk_note_off(t, 64u);
        step_blocks(200u, &clip_c, &pk);
        check("SMAT 40 full audio mix_block render bounded (no clip, finite output, params intact)",
              clip_c == 0 && pk > 500 && memcmp(keep_p, t->p, sizeof keep_p) == 0);
    }
}

/* ==================================================================
 * 6. FLAVOUR
 * ================================================================== */
static void test_flavour(void)
{
    printf("[6] Flavour (0..100%% saturation/warmth/drift/detune, zero DC, bounded)...\n");

    /* 6A. 0% bit-identical bypass & 0..100% silence has zero DC */
    {
        int32_t buf0[CTL], ref0[CTL], sil[CTL];
        vmod_t m0, mref;
        host_reset_all(0u, 0u);
        for (uint32_t i = 0u; i < CTL; i++) {
            buf0[i] = ref0[i] = (int32_t)(16000.0 * sin(2.0 * 3.141592653589793 * (double)i / 32.0));
            sil[i] = 0;
        }
        memset(&m0, 0, sizeof m0);
        m0.pitch16 = 60 * 16; m0.inc = pitch_inc(m0.pitch16); m0.cutoff = 64 << 8;
        mref = m0;
        ul_flav_cfg[0] = 0u;
        ul_modpro_flavour_block(0u, buf0, CTL);
        ul_modpro_voice_nudge(0u, 0u, &m0);
        check("Flavour 0% is bit-identical bypass on audio & voice nudge",
              memcmp(buf0, ref0, sizeof buf0) == 0 && memcmp(&m0, &mref, sizeof m0) == 0 && ul_flav_q15(0u) == 0);

        int dc_ok = 1;
        for (uint8_t fv = 0u; fv <= 100u; fv += 25u) {
            host_reset_all(0u, 0u);
            ul_flav_cfg[0] = fv;
            memset(sil, 0, sizeof sil);
            for (uint32_t b = 0u; b < 100u; b++) {
                ul_modpro_flavour_block(0u, sil, CTL);
                for (uint32_t i = 0u; i < CTL; i++)
                    if (sil[i] != 0) dc_ok = 0;
            }
        }
        check("Flavour 0..100% produces exact 0 on silence (zero DC offset)", dc_ok);
    }

    /* 6B. Monotonic harmonic warmth/saturation across 0..100%, bounded even on hot input */
    {
        static const uint8_t FLAVS[5] = {0u, 25u, 50u, 75u, 100u};
        double thd_proxy[5];
        int bounded_ok = 1;
        for (uint32_t fi = 0u; fi < 5u; fi++) {
            host_reset_all(0u, 0u);
            ul_flav_cfg[0] = FLAVS[fi];
            double diff_sq = 0.0;
            for (uint32_t b = 0u; b < 40u; b++) {
                int32_t dry[CTL], wet[CTL];
                for (uint32_t i = 0u; i < CTL; i++) {
                    double s = 24000.0 * sin(2.0 * 3.141592653589793 * 440.0 * (double)(b * CTL + i) / (double)FS);
                    dry[i] = wet[i] = (int32_t)s;
                }
                ul_modpro_flavour_block(0u, wet, CTL);
                for (uint32_t i = 0u; i < CTL; i++) {
                    if (abs(wet[i]) > 65535) bounded_ok = 0;
                    if (b >= 10u) {
                        double d = (double)(wet[i] - dry[i]);
                        diff_sq += d * d;
                    }
                }
            }
            thd_proxy[fi] = sqrt(diff_sq / (30.0 * CTL));

            /* Hot input stress */
            int32_t hot[CTL];
            for (uint32_t i = 0u; i < CTL; i++) hot[i] = (i & 1u) ? 65535 : -65535;
            ul_modpro_flavour_block(0u, hot, CTL);
            for (uint32_t i = 0u; i < CTL; i++)
                if (abs(hot[i]) > 65535) bounded_ok = 0;
        }
        check("Flavour 0->100% harmonic shaping grows monotonically & stays strictly bounded",
              bounded_ok && thd_proxy[0] == 0.0 &&
              thd_proxy[1] > thd_proxy[0] && thd_proxy[2] > thd_proxy[1] &&
              thd_proxy[3] > thd_proxy[2] && thd_proxy[4] > thd_proxy[3]);
    }

    /* 6C. Analog drift/detune across voices & time, bounded, plus SM_DST_FLAV / SM_SRC_FLAV */
    {
        host_reset_all(0u, 0u);
        ul_flav_cfg[0] = 100u;
        int32_t max_fine = 0, min_fine = 0;
        int32_t min_cut = 150 * 256, max_cut = -150 * 256;
        int32_t v0_f = 0, v1_f = 0;
        for (uint32_t b = 0u; b < 4000u; b++) {
            ul_modpro_block_tick(0u);
            for (uint32_t vi = 0u; vi < 4u; vi++) {
                vmod_t m;
                memset(&m, 0, sizeof m);
                m.pitch16 = 60 * 16; m.inc = pitch_inc(m.pitch16); m.cutoff = 64 << 8;
                ul_modpro_voice_nudge(0u, vi, &m);
                if (m.fine > max_fine) max_fine = m.fine;
                if (m.fine < min_fine) min_fine = m.fine;
                if (m.cutoff < min_cut) min_cut = m.cutoff;
                if (m.cutoff > max_cut) max_cut = m.cutoff;
                if (b == 500u && vi == 0u) v0_f = m.fine;
                if (b == 500u && vi == 1u) v1_f = m.fine;
            }
        }
        check("Flavour 100% voice drift/detune bounded & staggered across voices",
              max_fine > 5 && min_fine < -5 && max_fine <= 15 && min_fine >= -15 &&
              v0_f != v1_f && min_cut >= -150 * 256 && max_cut <= 150 * 256);

        /* SM_DST_FLAV modulation + SM_SRC_FLAV readback */
        host_reset_all(0u, 0u);
        ul_flav_cfg[0] = 25u;
        trk[0].mw = 127u;
        ul_smat_fast_assign(0u, SM_SRC_MODW, SM_DST_FLAV, 50);
        ul_smat_block_begin(&trk[0], 0u);
        int32_t eff_f = ul_flav_eff(0u);
        int32_t fq15 = ul_flav_q15(0u);
        ul_smat_block_end(&trk[0], 0u);
        check("Flavour modulated via SM_DST_FLAV & readable via SM_SRC_FLAV",
              eff_f >= 70 && eff_f <= 76 && fq15 > 22000 && fq15 < 26000);
    }
}

/* ==================================================================
 * 7. LEGACY mod.c INVARIANTS (Windows-native coverage of mod_test.c + UNI->MD_CUT2/MRPH fix)
 * ================================================================== */
static void test_legacy_mod_invariants(void)
{
    printf("[7] Legacy mod.c invariants (off bit-identical, UNI LFO->CUT2/MRPH, MIDI CC1/11/AT/121)...\n");

    /* 7A. Inactive slots are bit-identical to no matrix */
    {
        int32_t ref[CTL * 4], tst[CTL * 4];
        host_reset_all(0u, 0u);
        trk_note_on(&trk[0], 60u, 100u);
        for (uint32_t b = 0u; b < 4u; b++) {
            mix_block(out_lr, CTL);
            for (uint32_t i = 0u; i < CTL; i++) ref[b * CTL + i] = out_lr[2u * i];
        }
        host_reset_all(0u, 0u);
        legacy_slot(&trk[0], 0u, MS_LFO, MD_CUT, 0);
        legacy_slot(&trk[0], 1u, MS_OFF, MD_PAN, 50);
        legacy_slot(&trk[0], 2u, MS_VEL, MD_OFF, -40);
        trk_note_on(&trk[0], 60u, 100u);
        for (uint32_t b = 0u; b < 4u; b++) {
            mix_block(out_lr, CTL);
            for (uint32_t i = 0u; i < CTL; i++) tst[b * CTL + i] = out_lr[2u * i];
        }
        check("Legacy mod.c inert slots (SRC/DST/AMT=0) bit-identical to matrix off",
              memcmp(ref, tst, sizeof ref) == 0);
    }

    /* 7B. UNI LFO1 & LFO2 routed to MD_CUT2 / MD_MRPH actually read LFO (not m_env!) */
    {
        track_t *t = &trk[0];
        host_reset_all(0u, 0u);
        t->m_env = 0;
        t->p[P_LPOL] = 1; /* UNI LFO 1 */
        t->lfo_val = 32767;
        t->lfo_fade = 32767;
        lfo2_cfg[0].p[L2_POL] = 1u; /* UNI LFO 2 */
        lfo2_st[0].val = 32767;
        lfo2_st[0].fade = 32767;
        legacy_slot(t, 0u, MS_LFO, MD_CUT2, 63);
        legacy_slot(t, 1u, MS_LFO2, MD_MRPH, 63);
        mod_begin(t);
        int32_t c2 = ul_f2_mod_cut[0];
        int32_t mr = ul_mac_block_mrph[0];
        mod_end(t);
        check("Legacy mod.c UNI LFO1->MD_CUT2 & UNI LFO2->MD_MRPH read LFO (not m_env)",
              c2 > 15000 && mr > 90);
    }

    /* 7C. MIDI CC1 (MODW), CC11 (EXPR), AT (0xD0), CC121 reset */
    {
        host_reset_all(0u, 0u);
        mod_midi(&trk[0], 0xB0u, 1u, 100u);
        mod_midi(&trk[0], 0xB0u, 11u, 40u);
        mod_midi(&trk[0], 0xD0u, 77u, 0u);
        check("mod_midi sets MW=100, EX_OFF=87, AT=77",
              trk[0].mw == 100u && trk[0].ex_off == 87u && trk[0].at == 77u);
        mod_midi(&trk[0], 0xB0u, 121u, 0u);
        check("mod_midi CC121 resets MW, EX_OFF, AT to 0",
              trk[0].mw == 0u && trk[0].ex_off == 0u && trk[0].at == 0u);
    }
}

int main(void)
{
    printf("=== Batch 2 Track 2B: Exhaustive ENV, LFO & Modulator Suite ===\n");
    test_env1_and_env2();
    test_mseg();
    test_lfo1_and_lfo2();
    test_shaper_komplex_tides2();
    test_smat40();
    test_flavour();
    test_legacy_mod_invariants();
    printf("\nSUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail != 0 ? 1 : 0;
}
