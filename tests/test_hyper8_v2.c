/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Host Unit, DSP & Stress Test Suite for Lote 2 T2-B:
 *   #55 HYPER8 v2 (Leviasynth-Class 8-Op Depth in Float32)
 *
 * Tests:
 *   1. Memory footprint (sizeof(h8_part_t) <= ENG_MEM_PART) & v2 metadata
 *   2. All 96 waveforms (0..95) non-zero, distinct, bounded, NaN-free
 *   3. Dual Filter: all 12 FLT1 modes + FLT2 ZDF 24 dB Ladder + SERIES vs PARALLEL vs SPLIT
 *   4. All 13 DAHDSR envelopes (8 Operator + 5 Assignable Group DAHDSRs)
 *   5. All 3 Polyphonic Per-Voice LFOs (incl. 8-Step programmable Step-LFO)
 *   6. ADAA2 self-feedback stability at fb_amt=127, key-scaling, stereo op pan, ED_CRV op 90
 *   7. All 48 presets single-note RMS, 4/6-note chord headroom, & 16-voice polyphonic stress + CPU budget
 */
#include <math.h>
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

#include "../firmware/src/core.h"
#include "../firmware/engines/src/dsp.c"
#include "../firmware/src/unleashed/unleashed_dsp.h"

/* Standalone host ENG_MEM pool matching firmware/src/engines.c */
#define ENG_MEM_PART 34816u
static union {
    uint64_t align;
    uint8_t b[ENG_MEM_PART];
} test_eng_mem[NPART];
#define ENG_MEM(p) ((void *)test_eng_mem[p].b)
#define ENG_MEM_FITS(name, size) _Static_assert((size) <= ENG_MEM_PART, name " state over ENG_MEM_PART")

static void part_silence_track(uint32_t ti) { (void)ti; }
static void ul_duck_hit(void) {}
static uint32_t beat_samples(void) { return 22050u; }
static uint32_t voices_busy(void) { return 0u; }

#include "../firmware/src/unleashed/ul_dsp_compat.h"
#include "../firmware/src/unleashed/caravel/va_blocks.c"
enum { FXW_SINE, FXW_TRI, FXW_SAW, FXW_SQR, FXW_HALF, FXW_ABS, FXW_QUART, FXW_PULSE, FXW_SIN8, FXW_NOISE };
#include "../firmware/src/unleashed/stallion/stallion_compat.h"
#include "../firmware/src/unleashed/stallion/eng_fmx_st.c"
#include "../firmware/src/unleashed/stallion/eng_hybrid_st.c"
#include "../firmware/src/unleashed/lote12/eng_hyper8.c"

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

static uint8_t crv_rx[64];
static uint32_t crv_rx_n = 0u;
static void test_emit_b(uint8_t b)
{
    if (crv_rx_n < sizeof(crv_rx))
        crv_rx[crv_rx_n++] = b;
}

static void host_init_track(uint32_t ti, uint32_t pi)
{
    track_t *t = &trk[ti];
    const preset_t *pr = &HYPER8_PRESETS[pi % H8_NPRESET];
    uint32_t i;
    memset(t, 0, sizeof *t);
    memset(test_eng_mem[ti].b, 0, sizeof test_eng_mem[ti].b);
    memset(&ul_h8_cfg[ti], 0, sizeof ul_h8_cfg[ti]);
    memset(&h8_eff[ti], 0, sizeof h8_eff[ti]);
    h8_preset_seen[ti] = 0;
    t->p[P_LEVEL] = 104;
    t->p[P_VOICE] = pr->mono ? V_LEGATO : V_POLY;
    for (i = 0u; i < 8u; i++)
        t->p[P_E0 + i] = pr->e[i];
    t->p[P_ATK] = pr->env[0];
    t->p[P_DEC] = pr->env[1];
    t->p[P_SUS] = pr->env[2];
    t->p[P_REL] = pr->env[3];
    h8_block(t);
}

static void host_start_voice(track_t *t, uint32_t vi, uint8_t note, uint8_t vel, uint32_t age)
{
    voice_t *v = &t->v[vi];
    memset(v, 0, sizeof *v);
    v->note = note;
    v->vel  = vel;
    v->gate = 1u;
    v->active = 1u;
    v->stage = 1u;
    v->env = 1 << 24;
    v->env_out = 32767;
    v->pitch16 = (int32_t)note * 16;
    v->pitch_cur = v->pitch16;
    v->age = age;
    h8_note_on(t, v);
}

static void host_make_vmod(voice_t *v, vmod_t *m, int32_t cutoff_q8, int32_t shape_q8)
{
    memset(m, 0, sizeof *m);
    m->pitch16 = v->pitch_cur;
    m->inc = pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    m->amp0 = 32767;
    m->amp1 = 32767;
    m->cutoff = cutoff_q8;
    m->shape = (64 << 8) + shape_q8;
}

static void test_memory_and_meta(void)
{
    printf("=== 1. Memory Footprint & Metadata ===\n");
    printf("  sizeof(h8_op_t)=%u B, sizeof(ul_h8_trk_t)=%u B, sizeof(h8_voice_t)=%u B, sizeof(h8_part_t)=%u B / %u B\n",
           (unsigned)sizeof(h8_op_t), (unsigned)sizeof(ul_h8_trk_t),
           (unsigned)sizeof(h8_voice_t), (unsigned)sizeof(h8_part_t), (unsigned)ENG_MEM_PART);
    check("sizeof(h8_part_t) <= ENG_MEM_PART", sizeof(h8_part_t) <= ENG_MEM_PART);
    check("H8W_N == 96", H8W_N == 96u);
    check("H8F_N == 12", H8F_N == 12u);
    check("H8_NPRESET == 88", H8_NPRESET == 88u && ENG_HYPER8.npresets == 88u);
}

static void test_all_96_waveforms(void)
{
    uint32_t w, k;
    int all_nonzero = 1, all_finite = 1, all_bounded = 1;
    uint32_t hashes[H8W_N];
    uint32_t distinct = 0u;
    printf("=== 2. All 96 Waveforms (0..95) ===\n");

    fmx_mip_ensure();
    h8_build_ext_tables();

    for (w = 0u; w < H8W_N; w++) {
        uint32_t rnd = 0x13579BDFu + w;
        float nlp = 0.0f;
        double e = 0.0;
        uint32_t h = 2166136261u;
        for (k = 0u; k < 256u; k++) {
            uint32_t ph_u = k << 24;
            float s = h8_wave_eval_f32(w, ph_u, 0.01f, 0u, &rnd, &nlp);
            if (!isfinite(s)) { all_finite = 0; break; }
            if (fabsf(s) > 1.005f) all_bounded = 0;
            e += (double)s * (double)s;
            int32_t q = (int32_t)(s * 10000.0f);
            h ^= (uint32_t)(q + 20000);
            h *= 16777619u;
        }
        if (e < 0.1) {
            all_nonzero = 0;
            printf("  [SILENT WAVE] w=%u e=%.6f\n", (unsigned)w, e);
        }
        hashes[w] = h;
        int seen = 0;
        for (uint32_t j = 0u; j < w; j++)
            if (hashes[j] == h) { seen = 1; break; }
        if (!seen) distinct++;
    }
    printf("  96 waveforms: nonzero=%d finite=%d bounded=%d distinct=%u/96\n",
           all_nonzero, all_finite, all_bounded, (unsigned)distinct);
    check("All 96 waveforms non-zero, finite, bounded in [-1,1]", all_nonzero && all_finite && all_bounded);
    check("All 96 waveforms distinct (>= 92 unique hashes)", distinct >= 92u);
}

static void render_simple_saw_voice(uint32_t ti, uint8_t note, uint32_t nblk, float *out_l, float *out_r)
{
    track_t *t = &trk[ti];
    vmod_t m;
    uint32_t b;
    h8_block(t);
    host_start_voice(t, 0u, note, 110u, 1u);
    for (b = 0u; b < nblk; b++) {
        float *dl = out_l + b * CTL;
        float *dr = out_r + b * CTL;
        memset(dl, 0, sizeof(float) * CTL);
        memset(dr, 0, sizeof(float) * CTL);
        host_make_vmod(&t->v[0], &m, 0, 0);
        hyper8_render_f32(t, &t->v[0], dl, dr, CTL, &m);
    }
}

static double calc_hf_energy_ratio(const float *buf, uint32_t n)
{
    double tot = 1e-12, diff = 0.0;
    for (uint32_t i = 1u; i < n; i++) {
        double d = (double)buf[i] - (double)buf[i - 1u];
        diff += d * d;
        tot += (double)buf[i] * (double)buf[i];
    }
    return diff / tot;
}

static double calc_rms(const float *buf, uint32_t n)
{
    double sq = 0.0;
    for (uint32_t i = 0u; i < n; i++)
        sq += (double)buf[i] * (double)buf[i];
    return sqrt(sq / (double)n);
}

static void setup_custom_saw(uint32_t ti)
{
    host_init_track(ti, 0u);
    ul_h8_trk_t *c = &ul_h8_cfg[ti];
    memset(c, 0, sizeof *c);
    c->active_custom = 1u;
    c->v2_flags = 1u;
    c->direct_out[0] = 110u;
    c->op[0].wave = H8W_SAW;
    c->op[0].coarse = 1u;
    c->op[0].level = 120u;
    c->op[0].adsr[1] = 60u;
    c->op[0].adsr[2] = 120u;
    c->op[0].adsr[3] = 40u;
    c->op[0].pan = 64u;
    c->flt_mode = H8F_BYPASS;
    c->flt_cut = 100u;
    h8_eff[ti].ok = 0u;
}

static void test_dual_filter(void)
{
    enum { NBLK = 80u, NSAMP = NBLK * CTL };
    float buf_l[NSAMP], buf_r[NSAMP];
    double hf_ratios[H8F_N];
    double rms_vals[H8F_N];
    uint32_t fm;
    int all_ok = 1;
    printf("=== 3. Dual Filter (12 FLT1 Modes + FLT2 ZDF 24 dB Ladder + SERIES/PARALLEL/SPLIT) ===\n");

    for (fm = 0u; fm < H8F_N; fm++) {
        setup_custom_saw(0u);
        ul_h8_cfg[0].flt_mode = (uint8_t)fm;
        ul_h8_cfg[0].flt_cut  = (fm == H8F_HP12 || fm == H8F_HP24) ? 54u : 38u;
        ul_h8_cfg[0].flt_res  = 46u;
        render_simple_saw_voice(0u, 48u, NBLK, buf_l, buf_r);
        double r = calc_rms(buf_l, NSAMP);
        double hf = calc_hf_energy_ratio(buf_l, NSAMP);
        hf_ratios[fm] = hf;
        rms_vals[fm] = r;
        int fin = 1;
        for (uint32_t i = 0u; i < NSAMP; i++)
            if (!isfinite(buf_l[i]) || !isfinite(buf_r[i])) fin = 0;
        if (!fin || r < 0.01) all_ok = 0;
        printf("  FLT1 mode %2u: rms=%.4f hf_ratio=%.4f\n", (unsigned)fm, r, hf);
    }
    check("All 12 FLT1 modes render finite non-zero audio", all_ok);
    check("FLT1 LP24 attenuates HF more than LP12", hf_ratios[H8F_LP24] < hf_ratios[H8F_LP12]);
    check("FLT1 HP24 has higher HF ratio than BYPASS", hf_ratios[H8F_HP24] > hf_ratios[H8F_BYPASS]);
    check("FLT1 COMB_POS differs spectrally from COMB_NEG", fabs(hf_ratios[H8F_COMB_POS] - hf_ratios[H8F_COMB_NEG]) > 0.005);

    /* SERIES vs PARALLEL with FLT1=HP12 + FLT2=ZDF_LP24 */
    float ser_l[NSAMP], ser_r[NSAMP], par_l[NSAMP], par_r[NSAMP];
    setup_custom_saw(0u);
    ul_h8_cfg[0].flt_mode   = H8F_HP12;
    ul_h8_cfg[0].flt_cut    = 70u; /* HP above fundamental */
    ul_h8_cfg[0].flt_res    = 20u;
    ul_h8_cfg[0].flt2_mode  = H8_FLT2_LP24;
    ul_h8_cfg[0].flt2_cut   = 32u; /* LP below HP */
    ul_h8_cfg[0].flt2_res   = 32u;
    ul_h8_cfg[0].flt2_drive = 48u;
    ul_h8_cfg[0].flt_route  = H8_FLT_SERIES;
    ul_h8_cfg[0].flt_mix    = 127u;
    render_simple_saw_voice(0u, 48u, NBLK, ser_l, ser_r);

    setup_custom_saw(0u);
    ul_h8_cfg[0].flt_mode   = H8F_HP12;
    ul_h8_cfg[0].flt_cut    = 70u;
    ul_h8_cfg[0].flt_res    = 20u;
    ul_h8_cfg[0].flt2_mode  = H8_FLT2_LP24;
    ul_h8_cfg[0].flt2_cut   = 32u;
    ul_h8_cfg[0].flt2_res   = 32u;
    ul_h8_cfg[0].flt2_drive = 48u;
    ul_h8_cfg[0].flt_route  = H8_FLT_PARALLEL;
    ul_h8_cfg[0].flt_mix    = 64u;
    render_simple_saw_voice(0u, 48u, NBLK, par_l, par_r);

    double rms_ser = calc_rms(ser_l, NSAMP);
    double rms_par = calc_rms(par_l, NSAMP);
    printf("  SERIES (HP->LP) rms=%.4f vs PARALLEL (HP+LP) rms=%.4f\n", rms_ser, rms_par);
    check("Dual Filter PARALLEL passes more energy than opposed SERIES HP->LP", rms_par > rms_ser * 1.4);

    /* SPLIT_OP_03_47 routing check */
    setup_custom_saw(0u);
    ul_h8_cfg[0].direct_out[4] = 110u;
    ul_h8_cfg[0].op[4].wave = H8W_SINE;
    ul_h8_cfg[0].op[4].coarse = 2u;
    ul_h8_cfg[0].op[4].level = 120u;
    ul_h8_cfg[0].op[4].adsr[2] = 120u;
    ul_h8_cfg[0].op[4].pan = 64u;
    ul_h8_cfg[0].flt_mode = H8F_LP12;
    ul_h8_cfg[0].flt_cut = 80u;
    ul_h8_cfg[0].flt2_mode = H8_FLT2_LP24;
    ul_h8_cfg[0].flt2_cut = 44u;
    ul_h8_cfg[0].flt_route = H8_FLT_SPLIT_OP_03_47;
    ul_h8_cfg[0].flt_mix = 64u;
    render_simple_saw_voice(0u, 48u, NBLK, buf_l, buf_r);
    check("Dual Filter SPLIT_OP_03_47 renders clean non-zero audio", calc_rms(buf_l, NSAMP) > 0.05);
}

static void test_13_dahdsr_and_3_lfos(void)
{
    uint32_t b, g;
    printf("=== 4. 13 DAHDSR Envelopes (8 Op + 5 Group) & 3 Per-Voice LFOs (incl. Step8) ===\n");

    setup_custom_saw(0u);
    ul_h8_cfg[0].flt_mode = H8F_LP12;
    ul_h8_cfg[0].flt_cut = 42u;
    ul_h8_cfg[0].flt2_mode = H8_FLT2_LP24;
    ul_h8_cfg[0].flt2_cut = 48u;
    /* Configure all 8 operator DAHDSRs with delay/hold/adsr and all 5 Group DAHDSRs */
    for (uint32_t k = 0u; k < H8_NOP; k++) {
        ul_h8_cfg[0].op[k].delay = 4u;
        ul_h8_cfg[0].op[k].hold = 6u;
        ul_h8_cfg[0].op[k].adsr[0] = 10u;
        ul_h8_cfg[0].op[k].adsr[2] = 100u;
    }
    const uint8_t dsts[5] = {
        H8G_DST_FLT1_CUT, H8G_DST_FLT2_CUT, H8G_DST_PITCH, H8G_DST_FM_DEPTH, H8G_DST_PAN_WIDTH
    };
    for (g = 0u; g < H8_GRP_ENV_N; g++) {
        ul_h8_cfg[0].grp_env[g].delay = 4u;
        ul_h8_cfg[0].grp_env[g].atk = 8u;
        ul_h8_cfg[0].grp_env[g].hold = 6u;
        ul_h8_cfg[0].grp_env[g].dec = 40u;
        ul_h8_cfg[0].grp_env[g].sus = 80u;
        ul_h8_cfg[0].grp_env[g].rel = 32u;
        ul_h8_cfg[0].grp_env[g].amt = 24;
        ul_h8_cfg[0].grp_env[g].dst = dsts[g];
    }

    h8_block(&trk[0]);
    host_start_voice(&trk[0], 0u, 60u, 110u, 1u);
    h8_voice_t *xv = h8_voice(&trk[0], &trk[0].v[0]);
    float early_g[5] = {0}, peak_g[5] = {0};
    int32_t early_op[8] = {0}, peak_op[8] = {0};
    for (b = 0u; b < 120u; b++) {
        float dl[CTL] = {0}, dr[CTL] = {0};
        vmod_t m;
        host_make_vmod(&trk[0].v[0], &m, 0, 0);
        hyper8_render_f32(&trk[0], &trk[0].v[0], dl, dr, CTL, &m);
        for (uint32_t k = 0u; k < H8_NOP; k++) {
            if (b == 0u) early_op[k] = xv->env[k];
            if (xv->env[k] > peak_op[k]) peak_op[k] = xv->env[k];
        }
        for (g = 0u; g < H8_GRP_ENV_N; g++) {
            if (b == 0u) early_g[g] = xv->grp_g[g];
            if (xv->grp_g[g] > peak_g[g]) peak_g[g] = xv->grp_g[g];
        }
    }
    int all13_ok = 1;
    for (uint32_t k = 0u; k < H8_NOP; k++)
        if (early_op[k] > 0 || peak_op[k] < (1 << 23)) all13_ok = 0;
    for (g = 0u; g < H8_GRP_ENV_N; g++)
        if (early_g[g] > 0.01f || peak_g[g] < 0.8f) all13_ok = 0;
    check("All 13 DAHDSR envelopes (8 Op + 5 Group) delay, attack & modulate cleanly", all13_ok);

    /* Per-voice independence of 3 LFOs + Step8 */
    setup_custom_saw(0u);
    ul_h8_cfg[0].lfo[0] = (h8_lfo_t){H8L_SIN, 64u, 32, H8L_DST_PITCH, 0u, 0u};
    ul_h8_cfg[0].lfo[1] = (h8_lfo_t){H8L_TRI, 48u, 40, H8L_DST_FLT1_CUT, 1u, 0u};
    ul_h8_cfg[0].lfo[2] = (h8_lfo_t){H8L_STEP8, 96u, 50, H8L_DST_AMP, 1u, 0u};
    {
        static const int8_t stp[8] = {60, -40, 50, -30, 40, -50, 20, -20};
        memcpy(ul_h8_cfg[0].lfo3_step, stp, sizeof stp);
    }
    h8_block(&trk[0]);
    host_start_voice(&trk[0], 0u, 60u, 110u, 10u);
    host_start_voice(&trk[0], 1u, 64u, 110u, 77u);
    h8_voice_t *v0 = h8_voice(&trk[0], &trk[0].v[0]);
    h8_voice_t *v1 = h8_voice(&trk[0], &trk[0].v[1]);

    float v0_lfo0_min = 9.0f, v0_lfo0_max = -9.0f;
    float v0_lfo2_min = 9.0f, v0_lfo2_max = -9.0f;
    float ph_diff_sum = 0.0f;
    for (b = 0u; b < 300u; b++) {
        float dl[CTL] = {0}, dr[CTL] = {0};
        vmod_t m0, m1;
        host_make_vmod(&trk[0].v[0], &m0, 0, 0);
        host_make_vmod(&trk[0].v[1], &m1, 0, 0);
        hyper8_render_f32(&trk[0], &trk[0].v[0], dl, dr, CTL, &m0);
        memset(dl, 0, sizeof dl); memset(dr, 0, sizeof dr);
        hyper8_render_f32(&trk[0], &trk[0].v[1], dl, dr, CTL, &m1);
        if (v0->lfo_val[0] < v0_lfo0_min) v0_lfo0_min = v0->lfo_val[0];
        if (v0->lfo_val[0] > v0_lfo0_max) v0_lfo0_max = v0->lfo_val[0];
        if (v0->lfo_val[2] < v0_lfo2_min) v0_lfo2_min = v0->lfo_val[2];
        if (v0->lfo_val[2] > v0_lfo2_max) v0_lfo2_max = v0->lfo_val[2];
        ph_diff_sum += fabsf(v0->lfo_ph[0] - v1->lfo_ph[0]);
    }
    check("LFO1 (FREE) runs independently per voice", ph_diff_sum > 1.0f && (v0_lfo0_max - v0_lfo0_min) > 0.5f);
    check("LFO3 (STEP8) swings cleanly across positive and negative steps", v0_lfo2_min < -0.3f && v0_lfo2_max > 0.3f);
}

static void test_adaa2_fb_kbd_pan_and_crv(void)
{
    printf("=== 5. ADAA2 Feedback (fb_amt=127), Key-Scaling, Stereo Pan & ED_CRV Op 90 ===\n");

    /* ADAA2 self-feedback at max fb_amt=127 at high pitch (C7 = 96) */
    setup_custom_saw(0u);
    ul_h8_cfg[0].op[0].wave = H8W_SINE;
    ul_h8_cfg[0].op[0].fb_amt = 127u;
    ul_h8_cfg[0].kernel_fb = 127u;
    enum { NBLK = 200u, NSAMP = NBLK * CTL };
    float bl[NSAMP], br[NSAMP];
    render_simple_saw_voice(0u, 96u, NBLK, bl, br);
    int fb_ok = 1;
    float fb_pk = 0.0f;
    for (uint32_t i = 0u; i < NSAMP; i++) {
        if (!isfinite(bl[i]) || !isfinite(br[i])) { fb_ok = 0; break; }
        float a = fabsf(bl[i]);
        if (a > fb_pk) fb_pk = a;
    }
    printf("  ADAA2 fb_amt=127 @ MIDI 96: rms=%.4f pk=%.4f finite=%d\n", calc_rms(bl, NSAMP), fb_pk, fb_ok);
    check("ADAA2 fb_amt=127 at high pitch stays bounded, non-NaN, non-clipping", fb_ok && fb_pk < 0.90f && calc_rms(bl, NSAMP) > 0.05);

    /* Key-scaling check (-48 vs +48 across C2 vs C6) */
    setup_custom_saw(0u);
    ul_h8_cfg[0].op[0].kbd_scale = -48;
    render_simple_saw_voice(0u, 36u, 80u, bl, br);
    double rms_c2 = calc_rms(bl, 80u * CTL);
    setup_custom_saw(0u);
    ul_h8_cfg[0].op[0].kbd_scale = -48;
    render_simple_saw_voice(0u, 84u, 80u, bl, br);
    double rms_c6 = calc_rms(bl, 80u * CTL);
    check("Negative kbd_scale attenuates C6 vs C2 cleanly", rms_c6 < rms_c2 * 0.70);

    /* Stereo pan check (Op 0 hard left pan=0 vs hard right pan=127) */
    setup_custom_saw(0u);
    ul_h8_cfg[0].op[0].pan = 0u;
    render_simple_saw_voice(0u, 60u, 40u, bl, br);
    double l_left = calc_rms(bl, 40u * CTL), r_left = calc_rms(br, 40u * CTL);
    setup_custom_saw(0u);
    ul_h8_cfg[0].op[0].pan = 127u;
    render_simple_saw_voice(0u, 60u, 40u, bl, br);
    double l_right = calc_rms(bl, 40u * CTL), r_right = calc_rms(br, 40u * CTL);
    check("Stereo op pan places L (pan=0) and R (pan=127) cleanly", l_left > r_left * 10.0 && r_right > l_right * 10.0);

    /* ED_CRV op 90 subops 0..4 */
    host_init_track(0u, 0u);
    {
        const uint8_t m1[14] = {90u, 1u, 0u, H8F_LP24, 60u, 40u, 20u, H8_FLT2_LP24, 52u, 36u, 24u, 30u, H8_FLT_PARALLEL, 64u};
        crv_rx_n = 0u;
        check("ED_CRV op 90 subop 1 (set_dual_flt) succeeds", hyper8_crv_handle(m1, 14u, test_emit_b) == 1 && crv_rx_n == 7u);
        const uint8_t m2[13] = {90u, 2u, 0u, 2u, 10u, 20u, 5u, 50u, 90u, 40u, 64u + 32u, H8G_DST_FLT2_CUT, 20u};
        crv_rx_n = 0u;
        check("ED_CRV op 90 subop 2 (set_grp_env) succeeds", hyper8_crv_handle(m2, 13u, test_emit_b) == 1 && ul_h8_cfg[0].grp_env[2].amt == 32);
        const uint8_t m3[10] = {90u, 3u, 0u, 2u, H8L_STEP8, 80u, 64u + 40u, H8L_DST_FLT1_CUT, 1u, 12u};
        crv_rx_n = 0u;
        check("ED_CRV op 90 subop 3 (set_lfo) succeeds", hyper8_crv_handle(m3, 10u, test_emit_b) == 1 && ul_h8_cfg[0].lfo[2].shape == H8L_STEP8);
        const uint8_t m4[8]  = {90u, 4u, 0u, 1u, H8W_GLASS_PURE, 64u - 16u, 48u, 100u};
        crv_rx_n = 0u;
        check("ED_CRV op 90 subop 4 (set_op_ext) succeeds", hyper8_crv_handle(m4, 8u, test_emit_b) == 1 && ul_h8_cfg[0].op[1].wave == H8W_GLASS_PURE && ul_h8_cfg[0].op[1].pan == 100u);
        const uint8_t m0[3]  = {90u, 0u, 0u};
        crv_rx_n = 0u;
        check("ED_CRV op 90 subop 0 (get_v2_summary) succeeds", hyper8_crv_handle(m0, 3u, test_emit_b) == 1 && crv_rx_n == 17u && crv_rx[3] == 96u && crv_rx[4] == 12u && crv_rx[5] == 88u);
    }
}

static float test_fx_bus_limit(float y)
{
    /* Match fx.c track P_LEVEL + master soft ceiling (-2 dBFS knee -> < 0.89 ceiling) */
    float a = fabsf(y);
    if (a <= 0.72f) return y;
    float x = (a - 0.72f) * 2.5f;
    float t = (x >= 3.0f) ? 1.0f : (x * (27.0f + x * x) / (27.0f + 9.0f * x * x));
    float s = 0.72f + 0.16f * t;
    return (y < 0.0f) ? -s : s;
}

static void test_all_88_presets_and_16v_stress(void)
{
    uint32_t pi, b, i, k;
    double min_rms = 99.0, max_rms = 0.0, sum_rms = 0.0, max_1v_pk = 0.0;
    double max_6chd_pk = 0.0;
    uint32_t nan_tot = 0u, clip_tot = 0u, quiet_cnt = 0u, hot_cnt = 0u;
    uint32_t hashes[88];
    uint32_t distinct_audio = 0u, names_ok = 1u;
    printf("=== 6. All-88-Preset Single-Note RMS, Distinctness, 6-Note Chord & 16-Voice Poly Stress ===\n");
    printf("  #  NAME             | 1V_RMS  1V_PK  | 6CHD_PK | STATUS\n");

    for (pi = 0u; pi < H8_NPRESET; pi++) {
        size_t nlen = strlen(HYPER8_PRESETS[pi].name);
        if (nlen == 0u || nlen > 32u || strcmp(HYPER8_PRESETS[pi].name, H8_PRESETS[pi].name) != 0)
            names_ok = 0u;
        for (uint32_t pj = 0u; pj < pi; pj++) {
            if (strcmp(HYPER8_PRESETS[pi].name, HYPER8_PRESETS[pj].name) == 0)
                names_ok = 0u;
        }
        host_init_track(0u, pi);
        uint8_t note = (pi == 6u || pi == 12u || pi == 13u || pi == 30u || pi == 39u ||
                        pi == 48u || pi == 60u || pi == 61u || pi == 62u || pi == 63u || pi == 77u) ? 40u : 60u;
        host_start_voice(&trk[0], 0u, note, 112u, 1u + pi);

        /* Active-window single-note RMS directly at hyper8_render_f32 output (240 blocks = 0.32 s gate-on @ VOICE_FS) */
        double sq = 0.0;
        double pk1 = 0.0;
        uint32_t n_s = 0u;
        uint32_t ah = 2166136261u;
        for (b = 0u; b < 240u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            vmod_t m;
            host_make_vmod(&trk[0].v[0], &m, 0, 0);
            hyper8_render_f32(&trk[0], &trk[0].v[0], bl, br, CTL, &m);
            for (i = 0u; i < CTL; i++) {
                if (!isfinite(bl[i]) || !isfinite(br[i])) { nan_tot++; continue; }
                double al = fabs((double)bl[i]), ar = fabs((double)br[i]);
                double am = al > ar ? al : ar;
                if (am > pk1) pk1 = am;
                if (am >= 0.995) clip_tot++;
                sq += 0.5 * ((double)bl[i] * bl[i] + (double)br[i] * br[i]);
                n_s++;
                int32_t ql = (int32_t)(bl[i] * 8192.0f);
                int32_t qr = (int32_t)(br[i] * 8192.0f);
                ah ^= (uint32_t)(ql + 65536) ^ ((uint32_t)(qr + 65536) << 1);
                ah *= 16777619u;
            }
        }
        hashes[pi] = ah;
        int dup_audio = 0;
        for (uint32_t pj = 0u; pj < pi; pj++) {
            if (hashes[pj] == ah) { dup_audio = 1; break; }
        }
        if (!dup_audio) distinct_audio++;
        double rms = sqrt(sq / (double)n_s);
        if (rms < min_rms) min_rms = rms;
        if (rms > max_rms) max_rms = rms;
        if (pk1 > max_1v_pk) max_1v_pk = pk1;
        sum_rms += rms;
        if (rms < 0.07) quiet_cnt++;
        if (rms > 0.30) hot_cnt++;

        /* 6-note chord headroom check through fx.c track P_LEVEL + master bus ceiling */
        host_init_track(0u, pi);
        float bus_gain = ((float)ul_level_q12(trk[0].p[P_LEVEL]) * (1.0f / 4096.0f)) * 0.71f;
        static const uint8_t ch6[6] = { 48u, 55u, 60u, 64u, 67u, 71u };
        for (k = 0u; k < 6u; k++)
            host_start_voice(&trk[0], k, ch6[k], 96u, 100u + k);
        double pk6 = 0.0;
        for (b = 0u; b < 240u; b++) {
            float bl[CTL] = {0}, br[CTL] = {0};
            for (k = 0u; k < 6u; k++) {
                vmod_t m;
                host_make_vmod(&trk[0].v[k], &m, 0, 0);
                hyper8_render_f32(&trk[0], &trk[0].v[k], bl, br, CTL, &m);
            }
            for (i = 0u; i < CTL; i++) {
                if (!isfinite(bl[i]) || !isfinite(br[i])) { nan_tot++; continue; }
                float yl = test_fx_bus_limit(bl[i] * bus_gain);
                float yr = test_fx_bus_limit(br[i] * bus_gain);
                double am = fmax(fabs((double)yl), fabs((double)yr));
                if (am > pk6) pk6 = am;
                if (am >= 0.995) clip_tot++;
            }
        }
        if (pk6 > max_6chd_pk) max_6chd_pk = pk6;
        if (pi >= 56u || rms < 0.08 || rms > 0.28 || pk6 >= 0.90) {
            printf("  %2u %-16s | %.4f  %.4f | %.4f  | %s\n",
                   (unsigned)pi, HYPER8_PRESETS[pi].name, rms, pk1, pk6,
                   (pk6 < 0.90 && rms >= 0.07 && rms <= 0.30) ? "PASS" : "CHECK");
        }
    }
    double avg_rms = sum_rms / (double)H8_NPRESET;
    printf("  88-preset summary: avg_rms=%.4f [%.4f..%.4f], max_1v_pk=%.4f, max_6chd_pk=%.4f, distinct=%u/88, nan=%u, clip=%u\n",
           avg_rms, min_rms, max_rms, max_1v_pk, max_6chd_pk, (unsigned)distinct_audio, (unsigned)nan_tot, (unsigned)clip_tot);
    check("All 88 preset names unique, <= 32 chars, and match H8_PRESETS", names_ok == 1u);
    check("All 88 presets render distinct audio signatures", distinct_audio == 88u);
    check("All 88 presets average single-note RMS in [0.14, 0.22]", avg_rms >= 0.14 && avg_rms <= 0.22);
    check("All 88 presets zero single-voice unrequested soft-clip (max_1v_pk < 0.72)", max_1v_pk < 0.72);
    check("All 88 presets non-silent & controlled (min >= 0.07, max <= 0.30)", quiet_cnt == 0u && hot_cnt == 0u);
    check("All 88 presets 6-note chord bus peak < 0.90, 0 NaNs, 0 clips", max_6chd_pk < 0.90 && nan_tot == 0u && clip_tot == 0u);

    /* 16-Voice Simultaneous Polyphonic Stress Test + CPU Budget Benchmark (1.0s @ VOICE_FS) */
    host_init_track(0u, 32u); /* LUSH GLASS (v2 dual filter + 2 grp envs + 3 LFOs + stereo pan) */
    float bus_gain16 = ((float)ul_level_q12(trk[0].p[P_LEVEL]) * (1.0f / 4096.0f)) * 0.71f;
    for (k = 0u; k < H8_POLY; k++)
        host_start_voice(&trk[0], k, (uint8_t)(42u + k * 2u), 76u, 500u + k);

    enum { BENCH_BLKS = VOICE_FS / CTL }; /* 1.000 s real-time at compiled VOICE_FS */
    double pk16 = 0.0;
    uint32_t nan16 = 0u, clip16 = 0u;
    clock_t t0 = clock();
    for (b = 0u; b < BENCH_BLKS; b++) {
        float bl[CTL] = {0}, br[CTL] = {0};
        for (k = 0u; k < H8_POLY; k++) {
            vmod_t m;
            host_make_vmod(&trk[0].v[k], &m, 0, 0);
            hyper8_render_f32(&trk[0], &trk[0].v[k], bl, br, CTL, &m);
        }
        for (i = 0u; i < CTL; i++) {
            if (!isfinite(bl[i]) || !isfinite(br[i])) { nan16++; continue; }
            float yl = test_fx_bus_limit(bl[i] * bus_gain16);
            float yr = test_fx_bus_limit(br[i] * bus_gain16);
            double am = fmax(fabs((double)yl), fabs((double)yr));
            if (am > pk16) pk16 = am;
            if (am >= 0.995) clip16++;
        }
    }
    clock_t t1 = clock();
    double cpu_ms = 1000.0 * (double)(t1 - t0) / (double)CLOCKS_PER_SEC;
    double cpu_pct = cpu_ms * 0.1; /* out of 1000 ms real-time budget */
    printf("  16-voice stress (1.0s @ %uHz, %u blks): peak=%.4f, nan=%u, clip=%u, CPU=%.1f ms (%.2f%% RT)\n",
           (unsigned)VOICE_FS, (unsigned)BENCH_BLKS, pk16, (unsigned)nan16, (unsigned)clip16, cpu_ms, cpu_pct);
    check("16-voice polyphonic stress: peak < 0.90, 0 NaNs, 0 clipping", pk16 < 0.90 && nan16 == 0u && clip16 == 0u);
    check("16-voice polyphonic CPU < 15% real-time host budget", cpu_pct < 15.0);
}

int main(void)
{
    test_memory_and_meta();
    test_all_96_waveforms();
    test_dual_filter();
    test_13_dahdsr_and_3_lfos();
    test_adaa2_fb_kbd_pan_and_crv();
    test_all_88_presets_and_16v_stress();

    printf("\nSUMMARY: %u passed, %u failed\n", (unsigned)g_pass, (unsigned)g_fail);
    return g_fail ? 1 : 0;
}
