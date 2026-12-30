/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Standalone C11 proof-of-isolation test for ALL 35 isolated zero-GPL modules
 * under firmware/src/fl_orig/:
 *   - 23 engine kernels (10 Tier 1 + 13 Tier 2A) + add512_neon_kernel.h
 *   - fl_orig_wdf.h (4 NR2 ZDF topologies + Vicanek biquads + TPT smoother)
 *   - 5 FX kernels (DISPR, DYNEQ, EBU R128 4x TP, TUBE RACK, FEM 3D)
 *   - 6 sequencer primitives (Aksak, FL-PAT v2, Symbolic Groove, Canon, ChordCond, Polyrhythm)
 * Includes ONLY firmware/src/fl_orig/ headers (zero core.h / dsp_float.h / ul_dsp_compat.h).
 * Verifies: -std=c11 -O2 -Wall -Wextra -Werror, 2 concurrent instances at 220/440 Hz,
 * finite non-silent stereo output, and deterministic repeatability. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fl_orig_dsp.h"
#include "fl_orig_wdf.h"

/* Tier 1 (10 engines) */
#include "kernels/iter_mod_kernel.h"
#include "kernels/wasserstein_kernel.h"
#include "kernels/phisem_kernel.h"
#include "kernels/port_ham_kernel.h"
#include "kernels/quantum_kernel.h"
#include "kernels/morpho_rd_kernel.h"
#include "kernels/tzfm_lpg_kernel.h"
#include "kernels/wind_bow_kernel.h"
#include "kernels/textura_kernel.h"
#include "kernels/rave_ai_kernel.h"

/* Tier 2A (13 engines + ADD512 NEON core) */
#include "kernels/add512_neon_kernel.h"
#include "kernels/additive64_kernel.h"
#include "kernels/piano_pm_kernel.h"
#include "kernels/collide_nl_kernel.h"
#include "kernels/chebyshev_kernel.h"
#include "kernels/subharm_kernel.h"
#include "kernels/lpc_bend_kernel.h"
#include "kernels/gendyn_kernel.h"
#include "kernels/glisson_kernel.h"
#include "kernels/brass_lip_kernel.h"
#include "kernels/bytebeat_kernel.h"
#include "kernels/grimm_kernel.h"
#include "kernels/frodhes_kernel.h"
#include "kernels/noisepro_kernel.h"

/* 5 FX kernels */
#include "fx/dispr_kernel.h"
#include "fx/dyneq_kernel.h"
#include "fx/ebur128_tp4x_kernel.h"
#include "fx/tube_rack_kernel.h"
#include "fx/fem_cavity3d_kernel.h"

/* 6 Sequencer primitives */
#include "seq/aksak_kernel.h"
#include "seq/flpat_kernel.h"
#include "seq/symbolic_groove_kernel.h"
#include "seq/canon_kernel.h"
#include "seq/chord_cond_kernel.h"
#include "seq/polyrhythm_kernel.h"

#define FS_TEST   44100.0f
#define BLK       64u
#define N_BLOCKS  64u /* ~93 ms */

static int check_stereo(const char *name, const float *l, const float *r, uint32_t total, float *out_rms)
{
    double sum_sq = 0.0;
    float pk = 0.0f;
    for (uint32_t i = 0u; i < total; i++) {
        if (!isfinite(l[i]) || !isfinite(r[i])) {
            fprintf(stderr, "FAIL %s: non-finite sample at %u (L=%f R=%f)\n", name, i, l[i], r[i]);
            return 1;
        }
        float al = fabsf(l[i]), ar = fabsf(r[i]);
        if (al > pk) pk = al;
        if (ar > pk) pk = ar;
        sum_sq += (double)l[i] * l[i] + (double)r[i] * r[i];
    }
    float rms = (float)sqrt(sum_sq / (double)(2u * total));
    *out_rms = rms;
    if (rms < 1e-4f || pk > 8.0f) {
        fprintf(stderr, "FAIL %s: out-of-range rms=%g pk=%g\n", name, rms, pk);
        return 1;
    }
    return 0;
}

static int check_mono(const char *name, const float *x, uint32_t total, float *out_rms)
{
    double sum_sq = 0.0;
    float pk = 0.0f;
    for (uint32_t i = 0u; i < total; i++) {
        if (!isfinite(x[i])) {
            fprintf(stderr, "FAIL %s: non-finite sample at %u (%f)\n", name, i, x[i]);
            return 1;
        }
        float ax = fabsf(x[i]);
        if (ax > pk) pk = ax;
        sum_sq += (double)x[i] * x[i];
    }
    float rms = (float)sqrt(sum_sq / (double)total);
    *out_rms = rms;
    if (rms < 1e-4f || pk > 8.0f) {
        fprintf(stderr, "FAIL %s: out-of-range rms=%g pk=%g\n", name, rms, pk);
        return 1;
    }
    return 0;
}

static int check_det(const char *name, const float *a, const float *b, uint32_t total)
{
    for (uint32_t i = 0u; i < total; i++) {
        if (fabsf(a[i] - b[i]) > 1e-6f) {
            fprintf(stderr, "FAIL %s: non-deterministic at %u (%g vs %g)\n", name, i, a[i], b[i]);
            return 1;
        }
    }
    return 0;
}

static int test_wdf_foundation(void)
{
    float s1 = 0, s2 = 0, s3 = 0, s4 = 0, fb1 = 0, fb2 = 0, fb3 = 0;
    float e_lad = 0, e_dio = 0, e_k35 = 0, e_sem = 0;
    fl_tpt_smooth_t sm;
    fl_tpt_smooth_snap(&sm, 0.0f);
    float G = fl_tpt_smooth_G(80.0f, FS_TEST);
    for (uint32_t i = 0u; i < 512u; i++) {
        float x = sinf((float)i * (6.2831853f * 440.0f / FS_TEST)) * 0.5f;
        float yl = fl_nr2_ladder_tick(&s1, &s2, &s3, &s4, x, 0.25f, 0.65f, 1.2f, 0.5f);
        e_lad += yl * yl;
        (void)fl_tpt_smooth_step(&sm, 1.0f, G);
    }
    s1 = s2 = s3 = s4 = 0;
    for (uint32_t i = 0u; i < 512u; i++) {
        float x = sinf((float)i * (6.2831853f * 440.0f / FS_TEST)) * 0.5f;
        float yd = fl_nr2_diode_tick(&s1, &s2, &s3, &s4, &fb1, &fb2, &fb3, x, 0.25f, 0.65f, 1.2f, 0.15f);
        e_dio += yd * yd;
    }
    s1 = s2 = s3 = 0;
    for (uint32_t i = 0u; i < 512u; i++) {
        float x = sinf((float)i * (6.2831853f * 440.0f / FS_TEST)) * 0.5f;
        float yk = fl_nr2_k35_tick(&s1, &s2, &s3, x, 0.25f, 0.6f, 1.1f, 0.1f, 0u);
        e_k35 += yk * yk;
    }
    s1 = s2 = 0;
    for (uint32_t i = 0u; i < 512u; i++) {
        float x = sinf((float)i * (6.2831853f * 440.0f / FS_TEST)) * 0.5f;
        float ys = fl_nr2_sem_tick(&s1, &s2, x, 0.25f, 0.6f, 0.35f, 4);
        e_sem += ys * ys;
    }
    fl_vicanek_bq_t bqp, bql, bqs;
    fl_vicanek_peaking(&bqp, 1000.0f, FS_TEST, 6.0f, 1.4f);
    fl_vicanek_lowpass(&bql, 2400.0f, FS_TEST, 0.9f);
    fl_vicanek_shelf(&bqs, 4000.0f, FS_TEST, 4.0f, 0.7f, 1);
    int bad = !(isfinite(e_lad) && e_lad > 1e-2f &&
                isfinite(e_dio) && e_dio > 1e-2f &&
                isfinite(e_k35) && e_k35 > 1e-2f &&
                isfinite(e_sem) && e_sem > 1e-2f &&
                isfinite(bqp.b0) && isfinite(bql.b0) && isfinite(bqs.b0) &&
                sm.y > 0.2f);
    printf("%-14s  lad=%.3f  dio=%.3f  k35=%.3f  sem=%.3f  %s\n",
           "WDF/VICANEK", e_lad, e_dio, e_k35, e_sem, bad ? "FAIL" : "PASS");
    return bad;
}

static int test_fx_kernels(void)
{
    int fails = 0;
    float rms = 0.0f;
    float buf[256], ref[256], out[256];
    for (uint32_t i = 0u; i < 256u; i++) {
        float t = (float)i / FS_TEST;
        ref[i] = 0.4f * sinf(6.2831853f * 440.0f * t) + 0.2f * sinf(6.2831853f * 1320.0f * t);
    }

    /* DISPR */
    fl_dispr_st_t *disp = (fl_dispr_st_t *)calloc(1, sizeof(*disp));
    memcpy(buf, ref, sizeof(ref));
    fl_dispr_reset(disp);
    fl_dispr_process_f32(disp, buf, 256u, FS_TEST, 64, 80, 48, 1.0f);
    fails += check_mono("FX:DISPR", buf, 256u, &rms);
    printf("%-14s  rms=%.4f  %s\n", "FX:DISPR", rms, rms > 1e-3f ? "PASS" : "FAIL");
    free(disp);

    /* DYNEQ */
    fl_dyneq_st_t *deq = (fl_dyneq_st_t *)calloc(1, sizeof(*deq));
    memcpy(buf, ref, sizeof(ref));
    fl_dyneq_reset(deq);
    fl_dyneq_process_f32(deq, buf, 256u, FS_TEST, 84, 64, 56, 1.0f);
    float gr[FL_DYNEQ_BANDS]; uint8_t mask = 0u;
    fl_dyneq_get_telemetry(deq, gr, &mask);
    fails += check_mono("FX:DYNEQ", buf, 256u, &rms);
    printf("%-14s  rms=%.4f  mask=0x%02x  %s\n", "FX:DYNEQ", rms, mask, rms > 1e-3f ? "PASS" : "FAIL");
    free(deq);

    /* EBU R128 + 4x FIR TP */
    fl_lufs_state_t *lufs = (fl_lufs_state_t *)calloc(1, sizeof(*lufs));
    fl_lufs_init(lufs, 44100u);
    for (uint32_t b = 0u; b < 80u; b++)
        fl_lufs_process_stereo_f32(lufs, ref, ref, 256u);
    int bad_lufs = !(isfinite(lufs->momentary_lufs) && isfinite(lufs->true_peak_db) && lufs->true_peak_lin > 0.1f);
    printf("%-14s  M=%.2f LUFS  TP=%.2f dBTP  %s\n",
           "FX:EBUR128", lufs->momentary_lufs, lufs->true_peak_db, bad_lufs ? "FAIL" : "PASS");
    fails += bad_lufs;
    free(lufs);

    /* TUBE RACK */
    fl_tube_rack_t *tr = (fl_tube_rack_t *)calloc(1, sizeof(*tr));
    fl_tube_rack_reset(tr);
    fl_tube_apply_macro(tr, FL_HR_MACRO_WARP, 96u);
    memcpy(buf, ref, sizeof(ref));
    fl_tube_rack_process_f32_ch_mod(tr, 0u, buf, 256u, 0.25f);
    fails += check_mono("FX:TUBE_RACK", buf, 256u, &rms);
    printf("%-14s  rms=%.4f  %s\n", "FX:TUBE_RACK", rms, rms > 1e-3f ? "PASS" : "FAIL");
    free(tr);

    /* FEM CAVITY 3D */
    fl_fem_cavity_state_t *fem = (fl_fem_cavity_state_t *)calloc(1, sizeof(*fem));
    fl_fem_cavity_reset(fem);
    fl_fem_cavity_cfg(fem, FL_CAV_DREADNOUGHT, 1.0f, 1.0f, FS_TEST);
    fl_fem_cavity_process_f32(fem, ref, out, 256u);
    fails += check_mono("FX:FEM3D", out, 256u, &rms);
    printf("%-14s  rms=%.4f  %s\n", "FX:FEM3D", rms, rms > 1e-3f ? "PASS" : "FAIL");
    free(fem);
    return fails;
}

static int test_seq_primitives(void)
{
    int fails = 0;
    /* 1. Aksak + Friberg-Sundstrom 2002 */
    uint32_t s0 = fl_aksak_step_len_for_mode(FL_AKSAK_223, 0u, 1000u);
    uint32_t s2 = fl_aksak_step_len_for_mode(FL_AKSAK_223, 2u, 1000u);
    int32_t swd = fl_fs2002_swing_delta(120, 60, 1000u);
    int bad_ak = !(s2 > s0 && swd != 0);
    printf("%-14s  len[0]=%u len[2]=%u swd=%d  %s\n", "SEQ:AKSAK", s0, s2, swd, bad_ak ? "FAIL" : "PASS");
    fails += bad_ak;

    /* 2. FL-PAT v2 */
    fl_flpat_tok_t toks[16];
    int ntok = fl_flpat_compile("bd(3,8) sn(2,8,2)", 8u, toks, 16u);
    int bad_fp = !(ntok == 5 && fl_euclid_hit(0u, 3u, 8u, 0u));
    printf("%-14s  hits=%d  %s\n", "SEQ:FLPAT", ntok, bad_fp ? "FAIL" : "PASS");
    fails += bad_fp;

    /* 3. Symbolic Groove */
    uint8_t in_v[16], out_v[16], notes[16];
    int8_t nud[16];
    memset(in_v, 96, sizeof(in_v));
    memset(notes, 60, sizeof(notes));
    fl_sg_humanize_groove(1u, 80u, in_v, nud, out_v);
    uint32_t fill = fl_sg_inpaint(16u, 4u, 11u, 85u, 0u, 0xAB5u, 42u, notes, out_v);
    int bad_sg = !(fill > 0u && fl_sg_snap_mask(61, 0u, 0xAB5u) != 61);
    printf("%-14s  inpaint=%u  %s\n", "SEQ:SYMGROOVE", fill, bad_sg ? "FAIL" : "PASS");
    fails += bad_sg;

    /* 4. Canon */
    fl_canon_lane_t cn;
    fl_canon_lane_reset(&cn);
    cn.master_on = 1u;
    cn.head[0].enabled = 1u;
    uint16_t stp = 0u;
    int hit = fl_canon_lane_advance_head(&cn, 0u, 16u, &stp);
    int bad_cn = !(hit == 1 && stp == 1u);
    printf("%-14s  hit=%d step=%u  %s\n", "SEQ:CANON", hit, stp, bad_cn ? "FAIL" : "PASS");
    fails += bad_cn;

    /* 5. Chord Conductor */
    fl_chord_cond_t cc;
    fl_ccond_inst_reset(&cc);
    cc.enabled = 1u;
    cc.follow_mask = 0xFFu;
    fl_ccond_inst_eval_bar(&cc, 2u);
    int32_t cn_note = fl_ccond_inst_apply(&cc, 0u, 60);
    int bad_cc = !(cn_note >= 12 && cn_note <= 115);
    printf("%-14s  slot=%u note=%d  %s\n", "SEQ:CHORDCOND", cc.cur_slot, cn_note, bad_cc ? "FAIL" : "PASS");
    fails += bad_cc;

    /* 6. Polyrhythm */
    fl_poly_clk_t pc;
    fl_poly_clk_reset(&pc);
    fl_poly_clk_set(&pc, 5u, 4u);
    uint32_t sum = 0u;
    for (uint32_t i = 0u; i < 4u; i++) sum += fl_poly_clk_scale(&pc, 100u);
    int bad_pr = !(sum == 500u);
    printf("%-14s  5:4x400=%u  %s\n", "SEQ:POLYRHYTHM", sum, bad_pr ? "FAIL" : "PASS");
    fails += bad_pr;
    return fails;
}

int main(void)
{
    const uint32_t total = BLK * N_BLOCKS;
    float *l1 = (float *)calloc(total, sizeof(float));
    float *r1 = (float *)calloc(total, sizeof(float));
    float *l2 = (float *)calloc(total, sizeof(float));
    float *r2 = (float *)calloc(total, sizeof(float));
    float *ld = (float *)calloc(total, sizeof(float));
    float *rd = (float *)calloc(total, sizeof(float));
    if (!l1 || !r1 || !l2 || !r2 || !ld || !rd) return 2;

    int fails = 0;
    float rms1 = 0.0f, rms2 = 0.0f;

    fl_orig_voice_in_t in1, in2;
    memset(&in1, 0, sizeof(in1));
    memset(&in2, 0, sizeof(in2));
    in1.sample_rate = FS_TEST; in1.note = 57u; in1.vel_raw = 108.0f; in1.vel = 108.0f / 127.0f; in1.gate = 1u;
    in2.sample_rate = FS_TEST; in2.note = 69u; in2.vel_raw = 108.0f; in2.vel = 108.0f / 127.0f; in2.gate = 1u;

#define RUN_BEGIN(name, p0, p1, p2, p3, p4, p5, p6, p7) do { \
    const int16_t _pp[8] = { p0, p1, p2, p3, p4, p5, p6, p7 }; \
    for (int _k = 0; _k < 8; _k++) { in1.p[_k] = _pp[_k]; in2.p[_k] = _pp[_k]; } \
    memset(l1, 0, total * sizeof(float)); memset(r1, 0, total * sizeof(float)); \
    memset(l2, 0, total * sizeof(float)); memset(r2, 0, total * sizeof(float)); \
    memset(ld, 0, total * sizeof(float)); memset(rd, 0, total * sizeof(float)); \
} while (0)

#define RUN_END(name) do { \
    int _f = check_stereo(name "#1(220)", l1, r1, total, &rms1) \
           | check_stereo(name "#2(440)", l2, r2, total, &rms2) \
           | check_det(name, l1, ld, total); \
    printf("%-14s  rms220=%.4f  rms440=%.4f  %s\n", name, rms1, rms2, _f ? "FAIL" : "PASS"); \
    fails += _f; \
} while (0)

    printf("=== WDF / FX / SEQ ===\n");
    fails += test_wdf_foundation();
    fails += test_fx_kernels();
    fails += test_seq_primitives();

    printf("\n=== TIER 1 ENGINE KERNELS (10) ===\n");
    /* 1. ITER-MOD */
    {
        RUN_BEGIN("ITER-MOD", 0, 64, 3, 24, 96, 80, 72, 64);
        fl_itm_voice_t *v1 = (fl_itm_voice_t *)calloc(1, sizeof(*v1));
        fl_itm_voice_t *v2 = (fl_itm_voice_t *)calloc(1, sizeof(*v2));
        fl_itm_voice_t *vd = (fl_itm_voice_t *)calloc(1, sizeof(*vd));
        fl_itm_note_on(v1, 57u, 108u); fl_itm_note_on(v2, 69u, 108u); fl_itm_note_on(vd, 57u, 108u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_itm_render_f32(v1, &in1, 0.8f, 0.8f, 220.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_itm_render_f32(v2, &in2, 0.8f, 0.8f, 440.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_itm_render_f32(vd, &in1, 0.8f, 0.8f, 220.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("ITER-MOD");
    }
    /* 2. WASSERSTEIN */
    {
        RUN_BEGIN("WASSERSTEIN", 0, 2, 64, 80, 32, 0, 64, 64);
        fl_wst_voice_t *v1 = (fl_wst_voice_t *)calloc(1, sizeof(*v1));
        fl_wst_voice_t *v2 = (fl_wst_voice_t *)calloc(1, sizeof(*v2));
        fl_wst_voice_t *vd = (fl_wst_voice_t *)calloc(1, sizeof(*vd));
        fl_wst_note_on(v1, in1.p, FS_TEST, 57u, 108u, 123u);
        fl_wst_note_on(v2, in2.p, FS_TEST, 69u, 108u, 456u);
        fl_wst_note_on(vd, in1.p, FS_TEST, 57u, 108u, 123u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_wst_render_f32(v1, &in1, 0.8f, 0.8f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_wst_render_f32(v2, &in2, 0.8f, 0.8f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_wst_render_f32(vd, &in1, 0.8f, 0.8f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("WASSERSTEIN");
    }
    /* 3. PHISEM */
    {
        RUN_BEGIN("PHISEM", 3, 48, 50, 28, 86, 64, 48, 86);
        fl_phs_voice_t *v1 = (fl_phs_voice_t *)calloc(1, sizeof(*v1));
        fl_phs_voice_t *v2 = (fl_phs_voice_t *)calloc(1, sizeof(*v2));
        fl_phs_voice_t *vd = (fl_phs_voice_t *)calloc(1, sizeof(*vd));
        fl_phs_note_on(v1, in1.p, FS_TEST, 57u, 108u, 101u);
        fl_phs_note_on(v2, in2.p, FS_TEST, 69u, 108u, 202u);
        fl_phs_note_on(vd, in1.p, FS_TEST, 57u, 108u, 101u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_phs_render_f32(v1, &in1, 0.8f, 0.8f, 220.0f, 0.0f, 0.0f, 1.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_phs_render_f32(v2, &in2, 0.8f, 0.8f, 440.0f, 0.0f, 0.0f, 1.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_phs_render_f32(vd, &in1, 0.8f, 0.8f, 220.0f, 0.0f, 0.0f, 1.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("PHISEM");
    }
    /* 4. PORT-HAM */
    {
        RUN_BEGIN("PORT-HAM", 0, 72, 68, 56, 48, 24, 0, 88);
        fl_phm_voice_t *v1 = (fl_phm_voice_t *)calloc(1, sizeof(*v1));
        fl_phm_voice_t *v2 = (fl_phm_voice_t *)calloc(1, sizeof(*v2));
        fl_phm_voice_t *vd = (fl_phm_voice_t *)calloc(1, sizeof(*vd));
        fl_phm_note_on(v1, in1.p, 57u, 108u); fl_phm_note_on(v2, in2.p, 69u, 108u); fl_phm_note_on(vd, in1.p, 57u, 108u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_phm_render_f32(v1, &in1, 0.8f, 0.8f, 220.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_phm_render_f32(v2, &in2, 0.8f, 0.8f, 440.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_phm_render_f32(vd, &in1, 0.8f, 0.8f, 220.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("PORT-HAM");
    }
    /* 5. QUANTUM */
    {
        RUN_BEGIN("QUANTUM", 1, 82, 50, 74, 52, 64, 48, 94);
        fl_qnt_voice_t *v1 = (fl_qnt_voice_t *)calloc(1, sizeof(*v1));
        fl_qnt_voice_t *v2 = (fl_qnt_voice_t *)calloc(1, sizeof(*v2));
        fl_qnt_voice_t *vd = (fl_qnt_voice_t *)calloc(1, sizeof(*vd));
        fl_qnt_note_on(v1, in1.p, FS_TEST, 57u, 108u); fl_qnt_note_on(v2, in2.p, FS_TEST, 69u, 108u); fl_qnt_note_on(vd, in1.p, FS_TEST, 57u, 108u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_qnt_render_f32(v1, &in1, 0.8f, 0.8f, 220.0f, 0.0f, 0.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_qnt_render_f32(v2, &in2, 0.8f, 0.8f, 440.0f, 0.0f, 0.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_qnt_render_f32(vd, &in1, 0.8f, 0.8f, 220.0f, 0.0f, 0.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("QUANTUM");
    }
    /* 6. MORPHO-RD */
    {
        RUN_BEGIN("MORPHO-RD", 0, 64, 54, 58, 76, 62, 34, 92);
        fl_mrd_voice_t *v1 = (fl_mrd_voice_t *)calloc(1, sizeof(*v1));
        fl_mrd_voice_t *v2 = (fl_mrd_voice_t *)calloc(1, sizeof(*v2));
        fl_mrd_voice_t *vd = (fl_mrd_voice_t *)calloc(1, sizeof(*vd));
        fl_mrd_ab_t *ab1 = (fl_mrd_ab_t *)calloc(1, sizeof(*ab1));
        fl_mrd_ab_t *ab2 = (fl_mrd_ab_t *)calloc(1, sizeof(*ab2));
        fl_mrd_ab_t *abd = (fl_mrd_ab_t *)calloc(1, sizeof(*abd));
        fl_mrd_note_on(v1, ab1, in1.p, FS_TEST, 57u, 108u, 88u, 0u, 64u);
        fl_mrd_note_on(v2, ab2, in2.p, FS_TEST, 69u, 108u, 88u, 0u, 64u);
        fl_mrd_note_on(vd, abd, in1.p, FS_TEST, 57u, 108u, 88u, 0u, 64u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_mrd_render_f32(v1, ab1, &in1, 0.8f, 0.8f, 220.0f, 0.0f, 0.0f, 88u, 0u, 64u, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_mrd_render_f32(v2, ab2, &in2, 0.8f, 0.8f, 440.0f, 0.0f, 0.0f, 88u, 0u, 64u, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_mrd_render_f32(vd, abd, &in1, 0.8f, 0.8f, 220.0f, 0.0f, 0.0f, 88u, 0u, 64u, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd); free(ab1); free(ab2); free(abd);
        RUN_END("MORPHO-RD");
    }
    /* 7. TZFM-LPG */
    {
        RUN_BEGIN("TZFM-LPG", 3, 2, 32, 28, 62, 14, 0, 84);
        fl_tzfm_voice_t *v1 = (fl_tzfm_voice_t *)calloc(1, sizeof(*v1));
        fl_tzfm_voice_t *v2 = (fl_tzfm_voice_t *)calloc(1, sizeof(*v2));
        fl_tzfm_voice_t *vd = (fl_tzfm_voice_t *)calloc(1, sizeof(*vd));
        fl_tzfm_note_on(v1, in1.p, 0u, 108u); fl_tzfm_note_on(v2, in2.p, 1u, 108u); fl_tzfm_note_on(vd, in1.p, 0u, 108u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_tzfm_render_f32(v1, &in1, 0u, 220.0f / FS_TEST, 0.7f, 0.8f, 0.8f, 0.9f, 0.35f, 0.0f, 0.0f, 0, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_tzfm_render_f32(v2, &in2, 1u, 440.0f / FS_TEST, 0.7f, 0.8f, 0.8f, 0.9f, 0.35f, 0.0f, 0.0f, 0, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_tzfm_render_f32(vd, &in1, 0u, 220.0f / FS_TEST, 0.7f, 0.8f, 0.8f, 0.9f, 0.35f, 0.0f, 0.0f, 0, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("TZFM-LPG");
    }
    /* 8. WIND-BOW */
    {
        RUN_BEGIN("WIND-BOW", 0, 84, 36, 32, 24, 86, 72, 40);
        fl_wb_voice_t *v1 = (fl_wb_voice_t *)calloc(1, sizeof(*v1));
        fl_wb_voice_t *v2 = (fl_wb_voice_t *)calloc(1, sizeof(*v2));
        fl_wb_voice_t *vd = (fl_wb_voice_t *)calloc(1, sizeof(*vd));
        fl_wb_note_on(v1, in1.p, 220.0f, 108u, 777u); fl_wb_note_on(v2, in2.p, 440.0f, 108u, 888u); fl_wb_note_on(vd, in1.p, 220.0f, 108u, 777u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_wb_render_f32(v1, &in1, 0u, 220.0f, 0.0f, 0.0f, 0.0f, 0.8f, 0.8f, 0.7f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_wb_render_f32(v2, &in2, 1u, 440.0f, 0.0f, 0.0f, 0.0f, 0.8f, 0.8f, 0.7f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_wb_render_f32(vd, &in1, 0u, 220.0f, 0.0f, 0.0f, 0.0f, 0.8f, 0.8f, 0.7f, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("WIND-BOW");
    }
    /* 9. TEXTURA */
    {
        RUN_BEGIN("TEXTURA", 0, 64, 24, 76, 72, 48, 54, 82);
        fl_tx_voice_t *v1 = (fl_tx_voice_t *)calloc(1, sizeof(*v1));
        fl_tx_voice_t *v2 = (fl_tx_voice_t *)calloc(1, sizeof(*v2));
        fl_tx_voice_t *vd = (fl_tx_voice_t *)calloc(1, sizeof(*vd));
        fl_tx_note_on(v1, in1.p, FS_TEST, 57u, 333u); fl_tx_note_on(v2, in2.p, FS_TEST, 69u, 444u); fl_tx_note_on(vd, in1.p, FS_TEST, 57u, 333u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_tx_render_f32(v1, &in1, 220.0f, 0.0f, 0.0f, 0.8f, 0.8f, 0.7f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_tx_render_f32(v2, &in2, 440.0f, 0.0f, 0.0f, 0.8f, 0.8f, 0.7f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_tx_render_f32(vd, &in1, 220.0f, 0.0f, 0.0f, 0.8f, 0.8f, 0.7f, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("TEXTURA");
    }
    /* 10. RAVE-AI */
    {
        RUN_BEGIN("RAVE-AI", 0, 0, 6, 28, 92, 44, 4, 58);
        fl_rave_voice_t *v1 = (fl_rave_voice_t *)calloc(1, sizeof(*v1));
        fl_rave_voice_t *v2 = (fl_rave_voice_t *)calloc(1, sizeof(*v2));
        fl_rave_voice_t *vd = (fl_rave_voice_t *)calloc(1, sizeof(*vd));
        fl_rave_note_on(v1, in1.p, 0u, 108u, 555u); fl_rave_note_on(v2, in2.p, 1u, 108u, 666u); fl_rave_note_on(vd, in1.p, 0u, 108u, 555u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_rave_render_f32(v1, &in1, NULL, 0u, 220.0f / FS_TEST, 0.0f, 0.0f, 0.9f, 0.8f, 0.8f, 0.4f, 1.0f, 0, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_rave_render_f32(v2, &in2, NULL, 1u, 440.0f / FS_TEST, 0.0f, 0.0f, 0.9f, 0.8f, 0.8f, 0.4f, 1.0f, 0, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_rave_render_f32(vd, &in1, NULL, 0u, 220.0f / FS_TEST, 0.0f, 0.0f, 0.9f, 0.8f, 0.8f, 0.4f, 1.0f, 0, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("RAVE-AI");
    }

    printf("\n=== TIER 2A ENGINE KERNELS (13 + ADD512) ===\n");
    /* 11. ADD512 NEON */
    {
        RUN_BEGIN("ADD512", 0, 0, 0, 0, 0, 0, 0, 0);
        fl_add512_voice_t *v1 = (fl_add512_voice_t *)calloc(1, sizeof(*v1));
        fl_add512_voice_t *v2 = (fl_add512_voice_t *)calloc(1, sizeof(*v2));
        fl_add512_voice_t *vd = (fl_add512_voice_t *)calloc(1, sizeof(*vd));
        fl_add512_build_full(v1, 220.0f, FS_TEST, 64u, 0u, 0.4f, 0.2f, 0.1f, 0.0f, 0.0f, 0.5f, 0, 2.0f, 1);
        fl_add512_build_full(v2, 440.0f, FS_TEST, 64u, 0u, 0.4f, 0.2f, 0.1f, 0.0f, 0.0f, 0.5f, 0, 2.0f, 1);
        fl_add512_build_full(vd, 220.0f, FS_TEST, 64u, 0u, 0.4f, 0.2f, 0.1f, 0.0f, 0.0f, 0.5f, 0, 2.0f, 1);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_add512_render_block_spread_mod(v1, l1 + b * BLK, r1 + b * BLK, BLK, 0.6f, 1.0f);
            fl_add512_render_block_spread_mod(v2, l2 + b * BLK, r2 + b * BLK, BLK, 0.6f, 1.0f);
            fl_add512_render_block_spread_mod(vd, ld + b * BLK, rd + b * BLK, BLK, 0.6f, 1.0f);
        }
        free(v1); free(v2); free(vd);
        RUN_END("ADD512");
    }
    /* 12. ADDITIVE-64 */
    {
        RUN_BEGIN("ADDITIVE-64", 1, 64, 16, 48, 84, 72, 24, 64);
        fl_add64_voice_t *v1 = (fl_add64_voice_t *)calloc(1, sizeof(*v1));
        fl_add64_voice_t *v2 = (fl_add64_voice_t *)calloc(1, sizeof(*v2));
        fl_add64_voice_t *vd = (fl_add64_voice_t *)calloc(1, sizeof(*vd));
        fl_add64_note_on(v1, in1.p, FS_TEST, 57u, 108u, 0u, 2.0f);
        fl_add64_note_on(v2, in2.p, FS_TEST, 69u, 108u, 0u, 2.0f);
        fl_add64_note_on(vd, in1.p, FS_TEST, 57u, 108u, 0u, 2.0f);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_add64_render_f32(v1, &in1, 0.8f, 0.8f, 1.0f, 0u, 2.0f, 0u, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_add64_render_f32(v2, &in2, 0.8f, 0.8f, 1.0f, 0u, 2.0f, 0u, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_add64_render_f32(vd, &in1, 0.8f, 0.8f, 1.0f, 0u, 2.0f, 0u, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("ADDITIVE-64");
    }
    /* 13. PIANO-PM */
    {
        RUN_BEGIN("PIANO-PM", 0, 72, 24, 68, 84, 52, 64, 48);
        fl_ppm_voice_t *v1 = (fl_ppm_voice_t *)calloc(1, sizeof(*v1));
        fl_ppm_voice_t *v2 = (fl_ppm_voice_t *)calloc(1, sizeof(*v2));
        fl_ppm_voice_t *vd = (fl_ppm_voice_t *)calloc(1, sizeof(*vd));
        float (*dl1)[FL_PPM_DL_LEN] = (float (*)[FL_PPM_DL_LEN])calloc(FL_PPM_STRINGS, sizeof(*dl1));
        float (*dl2)[FL_PPM_DL_LEN] = (float (*)[FL_PPM_DL_LEN])calloc(FL_PPM_STRINGS, sizeof(*dl2));
        float (*dld)[FL_PPM_DL_LEN] = (float (*)[FL_PPM_DL_LEN])calloc(FL_PPM_STRINGS, sizeof(*dld));
        fl_ppm_note_on(v1, dl1, in1.p, FS_TEST, 57u, 108u);
        fl_ppm_note_on(v2, dl2, in2.p, FS_TEST, 69u, 108u);
        fl_ppm_note_on(vd, dld, in1.p, FS_TEST, 57u, 108u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_ppm_render_f32(v1, dl1, &in1, 0.8f, 0.8f, 220.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_ppm_render_f32(v2, dl2, &in2, 0.8f, 0.8f, 440.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_ppm_render_f32(vd, dld, &in1, 0.8f, 0.8f, 220.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd); free(dl1); free(dl2); free(dld);
        RUN_END("PIANO-PM");
    }
    /* 14. COLLIDE-NL */
    {
        RUN_BEGIN("COLLIDE-NL", 0, 56, 48, 32, 80, 64, 48, 72);
        fl_collide_nl_vst_t *v1 = (fl_collide_nl_vst_t *)calloc(1, sizeof(*v1));
        fl_collide_nl_vst_t *v2 = (fl_collide_nl_vst_t *)calloc(1, sizeof(*v2));
        fl_collide_nl_vst_t *vd = (fl_collide_nl_vst_t *)calloc(1, sizeof(*vd));
        fl_cnl_note_on(v1, in1.p, 220.0f / FS_TEST, 108u, 4, 111u);
        fl_cnl_note_on(v2, in2.p, 440.0f / FS_TEST, 108u, 4, 222u);
        fl_cnl_note_on(vd, in1.p, 220.0f / FS_TEST, 108u, 4, 111u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_cnl_render_f32(v1, in1.p, FS_TEST, 0u, 220.0f / FS_TEST, 0.0f, 0.0f, 0.8f, 0.7f, 0u, 1u, 0.8f, 0.8f, 1u, 1.0f, NULL, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_cnl_render_f32(v2, in2.p, FS_TEST, 1u, 440.0f / FS_TEST, 0.0f, 0.0f, 0.8f, 0.7f, 0u, 1u, 0.8f, 0.8f, 1u, 1.0f, NULL, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_cnl_render_f32(vd, in1.p, FS_TEST, 0u, 220.0f / FS_TEST, 0.0f, 0.0f, 0.8f, 0.7f, 0u, 1u, 0.8f, 0.8f, 1u, 1.0f, NULL, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("COLLIDE-NL");
    }
    /* 15. CHEBYSHEV */
    {
        RUN_BEGIN("CHEBYSHEV", 0, 44, 64, 12, 16, 48, 12, 64);
        fl_chebyshev_vst_t *v1 = (fl_chebyshev_vst_t *)calloc(1, sizeof(*v1));
        fl_chebyshev_vst_t *v2 = (fl_chebyshev_vst_t *)calloc(1, sizeof(*v2));
        fl_chebyshev_vst_t *vd = (fl_chebyshev_vst_t *)calloc(1, sizeof(*vd));
        fl_cheby_note_on(v1, in1.p, 0u, 108u); fl_cheby_note_on(v2, in2.p, 1u, 108u); fl_cheby_note_on(vd, in1.p, 0u, 108u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_cheby_render_f32(v1, in1.p, FS_TEST, 0u, 220.0f / FS_TEST, 0.0f, 0.0f, 0u, 0.8f, 0.8f, 1u, 1.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_cheby_render_f32(v2, in2.p, FS_TEST, 1u, 440.0f / FS_TEST, 0.0f, 0.0f, 0u, 0.8f, 0.8f, 1u, 1.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_cheby_render_f32(vd, in1.p, FS_TEST, 0u, 220.0f / FS_TEST, 0.0f, 0.0f, 0u, 0.8f, 0.8f, 1u, 1.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("CHEBYSHEV");
    }
    /* 16. SUBHARM */
    {
        RUN_BEGIN("SUBHARM", 0, 72, 64, 48, 84, 56, 48, 64);
        fl_subharm_cfg_t shc; memset(&shc, 0, sizeof(shc));
        fl_subharm_vst_t *v1 = (fl_subharm_vst_t *)calloc(1, sizeof(*v1));
        fl_subharm_vst_t *v2 = (fl_subharm_vst_t *)calloc(1, sizeof(*v2));
        fl_subharm_vst_t *vd = (fl_subharm_vst_t *)calloc(1, sizeof(*vd));
        fl_subharm_note_on(v1, in1.p, 0u, 108u); fl_subharm_note_on(v2, in2.p, 1u, 108u); fl_subharm_note_on(vd, in1.p, 0u, 108u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_subharm_render_f32(v1, &shc, in1.p, FS_TEST, 220.0f / FS_TEST, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f, 0u, 0.8f, 0.8f, 1.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_subharm_render_f32(v2, &shc, in2.p, FS_TEST, 440.0f / FS_TEST, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f, 0u, 0.8f, 0.8f, 1.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_subharm_render_f32(vd, &shc, in1.p, FS_TEST, 220.0f / FS_TEST, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f, 0u, 0.8f, 0.8f, 1.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("SUBHARM");
    }
    /* 17. LPC-BEND */
    {
        RUN_BEGIN("LPC-BEND", 0, 12, 48, 32, 64, 88, 24, 64);
        fl_lpc_bend_vst_t *v1 = (fl_lpc_bend_vst_t *)calloc(1, sizeof(*v1));
        fl_lpc_bend_vst_t *v2 = (fl_lpc_bend_vst_t *)calloc(1, sizeof(*v2));
        fl_lpc_bend_vst_t *vd = (fl_lpc_bend_vst_t *)calloc(1, sizeof(*vd));
        fl_lpc_note_on(v1, in1.p, 0u, 0x1111u); fl_lpc_note_on(v2, in2.p, 1u, 0x2222u); fl_lpc_note_on(vd, in1.p, 0u, 0x1111u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_lpc_render_f32(v1, in1.p, FS_TEST, 0u, 220.0f / FS_TEST, 0.0f, 0.0f, 0u, 0.8f, 0.8f, 1.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_lpc_render_f32(v2, in2.p, FS_TEST, 1u, 440.0f / FS_TEST, 0.0f, 0.0f, 0u, 0.8f, 0.8f, 1.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_lpc_render_f32(vd, in1.p, FS_TEST, 0u, 220.0f / FS_TEST, 0.0f, 0.0f, 0u, 0.8f, 0.8f, 1.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("LPC-BEND");
    }
    /* 18. GENDYN */
    {
        RUN_BEGIN("GENDYN", 1, 24, 32, 64, 16, 84, 32, 72);
        fl_gendyn_vst_t *v1 = (fl_gendyn_vst_t *)calloc(1, sizeof(*v1));
        fl_gendyn_vst_t *v2 = (fl_gendyn_vst_t *)calloc(1, sizeof(*v2));
        fl_gendyn_vst_t *vd = (fl_gendyn_vst_t *)calloc(1, sizeof(*vd));
        fl_gendyn_note_on(v1, in1.p, 0u, 108u, 220.0f / FS_TEST, 1001u);
        fl_gendyn_note_on(v2, in2.p, 1u, 108u, 440.0f / FS_TEST, 2002u);
        fl_gendyn_note_on(vd, in1.p, 0u, 108u, 220.0f / FS_TEST, 1001u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_gendyn_render_f32(v1, in1.p, FS_TEST, 220.0f / FS_TEST, 0.0f, 0.0f, 0u, 0.8f, 0.8f, 1u, 1.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_gendyn_render_f32(v2, in2.p, FS_TEST, 440.0f / FS_TEST, 0.0f, 0.0f, 0u, 0.8f, 0.8f, 1u, 1.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_gendyn_render_f32(vd, in1.p, FS_TEST, 220.0f / FS_TEST, 0.0f, 0.0f, 0u, 0.8f, 0.8f, 1u, 1.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("GENDYN");
    }
    /* 19. GLISSON */
    {
        RUN_BEGIN("GLISSON", 84, 68, 26, 42, 1, 2, 0, 96);
        fl_glisson_vst_t *v1 = (fl_glisson_vst_t *)calloc(1, sizeof(*v1));
        fl_glisson_vst_t *v2 = (fl_glisson_vst_t *)calloc(1, sizeof(*v2));
        fl_glisson_vst_t *vd = (fl_glisson_vst_t *)calloc(1, sizeof(*vd));
        fl_glisson_note_on(v1, in1.p, FS_TEST, 3001u, 220.0f / FS_TEST, 0u);
        fl_glisson_note_on(v2, in2.p, FS_TEST, 4002u, 440.0f / FS_TEST, 0u);
        fl_glisson_note_on(vd, in1.p, FS_TEST, 3001u, 220.0f / FS_TEST, 0u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_glisson_render_f32(v1, in1.p, FS_TEST, 220.0f / FS_TEST, 0.0f, 0.0f, 0u, 0.8f, 0.8f, 1.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_glisson_render_f32(v2, in2.p, FS_TEST, 440.0f / FS_TEST, 0.0f, 0.0f, 0u, 0.8f, 0.8f, 1.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_glisson_render_f32(vd, in1.p, FS_TEST, 220.0f / FS_TEST, 0.0f, 0.0f, 0u, 0.8f, 0.8f, 1.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("GLISSON");
    }
    /* 20. BRASS-LIP */
    {
        RUN_BEGIN("BRASS-LIP", 84, -6, 72, 68, 0, 22, 24, 68);
        fl_brass_lip_vst_t *v1 = (fl_brass_lip_vst_t *)calloc(1, sizeof(*v1));
        fl_brass_lip_vst_t *v2 = (fl_brass_lip_vst_t *)calloc(1, sizeof(*v2));
        fl_brass_lip_vst_t *vd = (fl_brass_lip_vst_t *)calloc(1, sizeof(*vd));
        fl_brass_lip_note_on(v1, in1.p, 0u, 1u, 108u, 220.0f / FS_TEST);
        fl_brass_lip_note_on(v2, in2.p, 1u, 2u, 108u, 440.0f / FS_TEST);
        fl_brass_lip_note_on(vd, in1.p, 0u, 1u, 108u, 220.0f / FS_TEST);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_brass_lip_render_f32(v1, in1.p, FS_TEST, 0u, 220.0f / FS_TEST, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1u, 0.0f, 0u, 0.8f, 0.8f, 1.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_brass_lip_render_f32(v2, in2.p, FS_TEST, 1u, 440.0f / FS_TEST, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1u, 0.0f, 0u, 0.8f, 0.8f, 1.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_brass_lip_render_f32(vd, in1.p, FS_TEST, 0u, 220.0f / FS_TEST, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1u, 0.0f, 0u, 0.8f, 0.8f, 1.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("BRASS-LIP");
    }
    /* 21. BYTEBEAT (incl. live expression compiler VM) */
    {
        RUN_BEGIN("BYTEBEAT", 16, 0, 0, 48, 32, 92, 44, 78);
        fl_bb_user_vm_t vm; memset(&vm, 0, sizeof(vm));
        int crc = fl_bb_compile_to("t*((t>>12|t>>8)&63&t>>4)", vm.code, &vm.len, &vm.has_float_ops);
        vm.valid = (crc == 0) ? 1u : 0u;
        fl_bytebeat_vst_t *v1 = (fl_bytebeat_vst_t *)calloc(1, sizeof(*v1));
        fl_bytebeat_vst_t *v2 = (fl_bytebeat_vst_t *)calloc(1, sizeof(*v2));
        fl_bytebeat_vst_t *vd = (fl_bytebeat_vst_t *)calloc(1, sizeof(*vd));
        fl_bytebeat_note_on(v1, in1.p, &vm, FL_BB_OUT_BYTE, 0u, 1u);
        fl_bytebeat_note_on(v2, in2.p, &vm, FL_BB_OUT_BYTE, 1u, 2u);
        fl_bytebeat_note_on(vd, in1.p, &vm, FL_BB_OUT_BYTE, 0u, 1u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_bytebeat_render_f32(v1, in1.p, FS_TEST, &vm, FL_BB_OUT_BYTE, FL_BB_CLK_KEY, 0u, 120.0f, 0u, 220.0f / FS_TEST, 0.0f, 0.0f, 0u, 0.8f, 0.8f, 1.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_bytebeat_render_f32(v2, in2.p, FS_TEST, &vm, FL_BB_OUT_BYTE, FL_BB_CLK_KEY, 0u, 120.0f, 1u, 440.0f / FS_TEST, 0.0f, 0.0f, 0u, 0.8f, 0.8f, 1.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_bytebeat_render_f32(vd, in1.p, FS_TEST, &vm, FL_BB_OUT_BYTE, FL_BB_CLK_KEY, 0u, 120.0f, 0u, 220.0f / FS_TEST, 0.0f, 0.0f, 0u, 0.8f, 0.8f, 1.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        fails += (crc != 0);
        RUN_END("BYTEBEAT");
    }
    /* 22. GRIMM (voice + cavernous FDN post) */
    {
        RUN_BEGIN("GRIMM", 84, 58, 56, 36, 68, 46, 86, 0);
        fl_grimm_vst_t *v1 = (fl_grimm_vst_t *)calloc(1, sizeof(*v1));
        fl_grimm_vst_t *v2 = (fl_grimm_vst_t *)calloc(1, sizeof(*v2));
        fl_grimm_vst_t *vd = (fl_grimm_vst_t *)calloc(1, sizeof(*vd));
        fl_grimm_post_t *p1 = (fl_grimm_post_t *)calloc(1, sizeof(*p1));
        fl_grimm_post_t *p2 = (fl_grimm_post_t *)calloc(1, sizeof(*p2));
        fl_grimm_post_t *pd = (fl_grimm_post_t *)calloc(1, sizeof(*pd));
        fl_grimm_note_on(v1, 0.0f, 5001u); fl_grimm_note_on(v2, 0.1f, 6002u); fl_grimm_note_on(vd, 0.0f, 5001u);
        float tmp[BLK];
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_grimm_render_voice_f32(v1, FS_TEST, FL_GRM_MDL_ABYSS, 0.65f, 0.45f, 0.44f, 0.28f, 68.0f, 220.0f / FS_TEST, tmp, BLK);
            fl_grimm_post_f32(p1, FS_TEST, 0.36f, 0.68f, tmp, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_grimm_render_voice_f32(v2, FS_TEST, FL_GRM_MDL_ABYSS, 0.65f, 0.45f, 0.44f, 0.28f, 68.0f, 440.0f / FS_TEST, tmp, BLK);
            fl_grimm_post_f32(p2, FS_TEST, 0.36f, 0.68f, tmp, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_grimm_render_voice_f32(vd, FS_TEST, FL_GRM_MDL_ABYSS, 0.65f, 0.45f, 0.44f, 0.28f, 68.0f, 220.0f / FS_TEST, tmp, BLK);
            fl_grimm_post_f32(pd, FS_TEST, 0.36f, 0.68f, tmp, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd); free(p1); free(p2); free(pd);
        RUN_END("GRIMM");
    }
    /* 23. FRODHES */
    {
        RUN_BEGIN("FRODHES", 0, 64, 56, 74, 44, 42, 92, 26);
        fl_frodhes_vst_t *v1 = (fl_frodhes_vst_t *)calloc(1, sizeof(*v1));
        fl_frodhes_vst_t *v2 = (fl_frodhes_vst_t *)calloc(1, sizeof(*v2));
        fl_frodhes_vst_t *vd = (fl_frodhes_vst_t *)calloc(1, sizeof(*vd));
        uint32_t inc1 = (uint32_t)((220.0 / FS_TEST) * 4294967296.0);
        uint32_t inc2 = (uint32_t)((440.0 / FS_TEST) * 4294967296.0);
        fl_frodhes_note_on(v1, FS_TEST, FL_FRD_MDL_MK1, 0.5f, 64, 0.44f, 0.58f, 0.85f, 7001u, 220.0f, inc1);
        fl_frodhes_note_on(v2, FS_TEST, FL_FRD_MDL_MK1, 0.5f, 64, 0.44f, 0.58f, 0.85f, 8002u, 440.0f, inc2);
        fl_frodhes_note_on(vd, FS_TEST, FL_FRD_MDL_MK1, 0.5f, 64, 0.44f, 0.58f, 0.85f, 7001u, 220.0f, inc1);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_frodhes_render_voice_f32(v1, FS_TEST, FL_FRD_MDL_MK1, 0.5f, 64, 0.44f, 0.58f, 92.0f, 0.2f, inc1, 220.0f, 1u, 2u, l1 + b * BLK, BLK);
            fl_frodhes_render_voice_f32(v2, FS_TEST, FL_FRD_MDL_MK1, 0.5f, 64, 0.44f, 0.58f, 92.0f, 0.2f, inc2, 440.0f, 1u, 2u, l2 + b * BLK, BLK);
            fl_frodhes_render_voice_f32(vd, FS_TEST, FL_FRD_MDL_MK1, 0.5f, 64, 0.44f, 0.58f, 92.0f, 0.2f, inc1, 220.0f, 1u, 2u, ld + b * BLK, BLK);
            memcpy(r1 + b * BLK, l1 + b * BLK, BLK * sizeof(float));
            memcpy(r2 + b * BLK, l2 + b * BLK, BLK * sizeof(float));
            memcpy(rd + b * BLK, ld + b * BLK, BLK * sizeof(float));
        }
        free(v1); free(v2); free(vd);
        RUN_END("FRODHES");
    }
    /* 24. NOISEPRO (DUST3D stereo) */
    {
        RUN_BEGIN("NOISEPRO", 7, 64, 64, 84, 32, 64, 36, 64);
        fl_noisepro_vst_t *v1 = (fl_noisepro_vst_t *)calloc(1, sizeof(*v1));
        fl_noisepro_vst_t *v2 = (fl_noisepro_vst_t *)calloc(1, sizeof(*v2));
        fl_noisepro_vst_t *vd = (fl_noisepro_vst_t *)calloc(1, sizeof(*vd));
        fl_noisepro_vst_reset(v1, 9001u); fl_noisepro_vst_reset(v2, 9002u); fl_noisepro_vst_reset(vd, 9001u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_noisepro_render_f32(v1, FS_TEST, FL_NP_DUST3D, 0.5f, 0.6f, 84.0f, 0.3f, 0.5f, 0.4f, 0.6f, -3.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_noisepro_render_f32(v2, FS_TEST, FL_NP_DUST3D, 0.5f, 0.6f, 84.0f, 0.3f, 0.5f, 0.4f, 0.6f,  9.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_noisepro_render_f32(vd, FS_TEST, FL_NP_DUST3D, 0.5f, 0.6f, 84.0f, 0.3f, 0.5f, 0.4f, 0.6f, -3.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("NOISEPRO");
    }

    free(l1); free(r1); free(l2); free(r2); free(ld); free(rd);
    printf("\nFL_ORIG_KERNELS_STANDALONE (35 MODULES): %s (%d failures)\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
