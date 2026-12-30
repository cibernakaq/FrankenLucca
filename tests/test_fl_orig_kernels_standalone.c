/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Standalone C11 proof-of-isolation test for ALL 65 isolated zero-GPL modules
 * under firmware/src/fl_orig/:
 *   - 45 engine kernels (10 Tier 1 + 13 Tier 2A + 16 Tier 2B + 6 Tier 2C/V1 Gold) + add512_neon + voxsing_g2p
 *   - fl_orig_wdf.h (4 NR2 ZDF topologies + Vicanek biquads + TPT smoother)
 *   - 9 FX/spatial kernels (DISPR, DYNEQ, EBU R128 4x TP, TUBE RACK, FEM 3D, AMBI/VBAP, MOSAIC_EMBED, SPFRZ, HTUNE)
 *   - 9 sequencer modules (Aksak, FL-PAT v2, Symbolic Groove, Canon, ChordCond, Polyrhythm,
 *     SEQ_GEN_ACAD, SEQ_GEN_FRONTIER, GEN_EDITOR)
 * Includes ONLY firmware/src/fl_orig/ headers (zero core.h / dsp_float.h / ul_dsp_compat.h).
 * Verifies: -std=c11 -O2 -Wall -Wextra -Werror, ADAA2 zero-spike sweep, finite non-silent stereo
 * output across concurrent instances, and deterministic repeatability. */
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

/* 9 FX/spatial kernels */
#include "fx/dispr_kernel.h"
#include "fx/dyneq_kernel.h"
#include "fx/ebur128_tp4x_kernel.h"
#include "fx/tube_rack_kernel.h"
#include "fx/fem_cavity3d_kernel.h"
#include "fx/ambi_vbap_kernel.h"
#include "fx/mosaic_embed_kernel.h"
#include "fx/spfrz_kernel.h"
#include "fx/htune_kernel.h"

/* 9 Sequencer modules */
#include "seq/aksak_kernel.h"
#include "seq/flpat_kernel.h"
#include "seq/symbolic_groove_kernel.h"
#include "seq/canon_kernel.h"
#include "seq/chord_cond_kernel.h"
#include "seq/polyrhythm_kernel.h"
#include "seq/seq_gen_acad_kernel.h"
#include "seq/seq_gen_frontier_kernel.h"
#include "seq/gen_editor_kernel.h"

/* Tier 2B (16 engines = 17 headers) */
#include "kernels/wavelet_kernel.h"
#include "kernels/tapetron_kernel.h"
#include "kernels/plate_2d_kernel.h"
#include "kernels/phase_voc_kernel.h"
#include "kernels/pulsar_kernel.h"
#include "kernels/scanned_kernel.h"
#include "kernels/neural_kernel.h"
#include "kernels/spectra_sms_kernel.h"
#include "kernels/attractor_kernel.h"
#include "kernels/bs2_kernel.h"
#include "kernels/seeds_kernel.h"
#include "kernels/swarm_3d_kernel.h"
#include "kernels/wguide_kernel.h"
#include "kernels/voxpro_kernel.h"
#include "kernels/mosaic_kernel.h"
#include "kernels/voxsing_g2p_kernel.h"
#include "kernels/voxsing_kernel.h"

/* Tier 2C + Bloque A (6 flagship engines) */
#include "kernels/fauna_kernel.h"
#include "kernels/vapro_kernel.h"
#include "kernels/vitalis_spectral_kernel.h"
#include "kernels/grnsm_kernel.h"
#include "kernels/hyper8_kernel.h"
#include "kernels/modular_x_kernel.h"

static uint32_t h8_test_env_lut(int32_t idx)
{
    if (idx < 0) idx = 0;
    if (idx > 127) idx = 127;
    return (uint32_t)(16u + idx * 128u);
}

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
        fl_tzfm_note_on(v1, in1.p, 0u, 108u, 0); fl_tzfm_note_on(v2, in2.p, 1u, 108u, 0); fl_tzfm_note_on(vd, in1.p, 0u, 108u, 0);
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
        fl_cnl_note_on(v1, in1.p, 220.0f / FS_TEST, 108u, 4, 111u, 0);
        fl_cnl_note_on(v2, in2.p, 440.0f / FS_TEST, 108u, 4, 222u, 0);
        fl_cnl_note_on(vd, in1.p, 220.0f / FS_TEST, 108u, 4, 111u, 0);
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

    /* ADAA2 Wavefolder dense continuous sine-sweep regression check (v5.65 TZFM-LPG fix) */
    {
        flm_adaa2_t st;
        flm_adaa2_init(&st);
        float prev = 0.0f, max_step = 0.0f, max_err = 0.0f;
        int ok_sw = 1;
        for (uint32_t i = 0u; i < 8000u; i++) {
            float ph = (float)i * (65.4f / FS_TEST) * (1.0f + (float)i * 0.0005f);
            float amp = 0.25f + 4.25f * 0.5f * (1.0f - flm_cosf(FLM_TAU * (float)i / 8000.0f));
            float x = flm_sin_turns(ph - flm_floorf(ph)) * amp;
            float y = flm_fold_adaa2(x, &st);
            float ref = flm_fold_f(x);
            if (!isfinite(y) || y < -1.001f || y > 1.001f) ok_sw = 0;
            if (i > 2u) {
                float d = flm_fabsf(y - prev);
                float e = flm_fabsf(y - ref);
                if (d > max_step) max_step = d;
                if (e > max_err) max_err = e;
            }
            prev = y;
        }
        int pass = ok_sw && max_step < 0.45f;
        printf("%-15s max_step=%.4f max_err=%.4f  %s\n", "ADAA2:FOLD", max_step, max_err, pass ? "PASS" : "FAIL");
        if (!pass) fails++;
    }

    printf("\n=== TIER 2B FX / SPATIAL / SEQ (7) ===\n");
    {
        fl_foa_t f = fl_foa_encode(1.0f, 0.4f, 0.2f);
        fl_hoa2_t h2 = fl_hoa2_encode(1.0f, 0.4f, 0.2f);
        fl_magls_state_t ms;
        memset(&ms, 0, sizeof(ms));
        float ol = 0.0f, or_ = 0.0f, g1 = 0.0f, g2 = 0.0f;
        fl_foa_decode_magls_stereo_sr(&f, &ms, FS_TEST, &ol, &or_);
        int vb = fl_vbap_2d(0.707f, 0.707f, 1.0f, 0.0f, 0.0f, 1.0f, &g1, &g2);
        float h2_e = 0.0f;
        for (int c = 4; c < 9; c++) h2_e += h2.ch[c] * h2.ch[c];
        int pass = vb && isfinite(ol) && isfinite(or_) && flm_fabsf(h2_e - 1.0f) < 1e-3f;
        printf("%-15s hoa2_e=%.4f vbap=%.3f,%.3f  %s\n", "FX:AMBI_VBAP", h2_e, g1, g2, pass ? "PASS" : "FAIL");
        if (!pass) fails++;
    }
    {
        fl_mosaic_embed_index_t *ix = (fl_mosaic_embed_index_t *)calloc(1, sizeof(*ix));
        float v0[16] = {0}, v1[16] = {0};
        v0[0] = 1.0f; v1[1] = 1.0f;
        fl_mosaic_embed_put(ix, 0u, v0);
        fl_mosaic_embed_put(ix, 1u, v1);
        int near = fl_mosaic_embed_nearest(ix, v1);
        int pass = (near == 1);
        printf("%-15s nearest=%d  %s\n", "FX:MOSAIC_EMB", near, pass ? "PASS" : "FAIL");
        if (!pass) fails++;
        free(ix);
    }
    {
        fl_spfrz_st_t *sf = (fl_spfrz_st_t *)calloc(1, sizeof(*sf));
        int32_t buf[BLK], sw = 32767;
        for (uint32_t i = 0u; i < BLK; i++) buf[i] = (int32_t)(12000.0f * flm_sin_turns((float)i * 440.0f / FS_TEST));
        fl_spfrz_process_q15(sf, buf, BLK, FS_TEST, 96, 64, 64, &sw, 32767, 512);
        double e = 0.0;
        for (uint32_t i = 0u; i < BLK; i++) e += (double)buf[i] * (double)buf[i];
        int pass = e > 1.0 && isfinite(e);
        printf("%-15s rms=%.4f  %s\n", "FX:SPFRZ", sqrt(e / BLK) / 32768.0, pass ? "PASS" : "FAIL");
        if (!pass) fails++;
        free(sf);
    }
    {
        fl_htune_state_t *ht = (fl_htune_state_t *)calloc(1, sizeof(*ht));
        float bl[BLK], br[BLK];
        for (uint32_t b = 0u; b < 8u; b++) {
            for (uint32_t i = 0u; i < BLK; i++) {
                float s = 0.5f * flm_sin_turns((float)(b * BLK + i) * 440.0f / FS_TEST);
                bl[i] = s; br[i] = s;
            }
            fl_htune_process(ht, bl, br, BLK, FS_TEST, 0.8f, 0.1f, 0.8f, 0, fl_ht_scale_mask_12(1));
        }
        int pass = isfinite(bl[0]) && isfinite(br[0]);
        printf("%-15s voiced=%u f0=%.1f  %s\n", "FX:HTUNE", ht->voiced, ht->f0_hz, pass ? "PASS" : "FAIL");
        if (!pass) fails++;
        free(ht);
    }
    {
        fl_fo_t *fo = (fl_fo_t *)calloc(1, sizeof(*fo));
        fl_fo_init(fo);
        for (uint8_t k = 0u; k < 8u; k++) fl_fo_append(fo, k);
        uint8_t hit[16];
        fl_witek_optimize(hit, 60u, 55u, 17u);
        uint32_t ws = fl_witek_score(hit);
        int pass = (fo->len == 9u && ws > 0u);
        printf("%-15s fo_len=%u witek=%u  %s\n", "SEQ:GEN_ACAD", fo->len, ws, pass ? "PASS" : "FAIL");
        if (!pass) fails++;
        free(fo);
    }
    {
        fl_me_cell_t arch[FL_ME_BINS][FL_ME_BINS];
        fl_me_populate(arch, 32u, 41u);
        const fl_me_cell_t *c = fl_me_pick_nearest(arch, 3u, 3u);
        uint32_t hx = 0u, hy = 0u;
        fl_hilbert_d2xy(8u, 15u, &hx, &hy);
        int pass = (c && c->valid && hx < 8u && hy < 8u);
        printf("%-15s me_fit=%d hb=%u,%u  %s\n", "SEQ:GEN_FRONT", c ? c->fitness : -1, hx, hy, pass ? "PASS" : "FAIL");
        if (!pass) fails++;
    }
    {
        uint8_t sm[16], col = 0u;
        uint32_t sh = 0u, rule = 0u;
        uint8_t ec = fl_gedit_eval_sieve("3@0 | 4@1", 9u, 16u, sm, &sh, &col);
        int okc = fl_gedit_parse_ca1d("R110", 4u, &rule, &col);
        int okb = fl_gedit_validate_life2d("B3/S23", 6u);
        int pass = (ec == 0u && sh > 0u && okc && rule == 110u && okb);
        printf("%-15s hits=%u rule=%u  %s\n", "SEQ:GEN_EDIT", sh, rule, pass ? "PASS" : "FAIL");
        if (!pass) fails++;
    }

    printf("\n=== TIER 2B ENGINE KERNELS (16 + G2P) ===\n");
    {
        /* 25. WAVELET */
        RUN_BEGIN("WAVELET", 0, 64, 52, 64, 80, 48, 32, 64);
        fl_wavelet_vst_t v1, v2, vd;
        memset(&v1, 0, sizeof(v1)); memset(&v2, 0, sizeof(v2)); memset(&vd, 0, sizeof(vd));
        fl_wavelet_note_on(&v1, in1.p, 0u, 108u); fl_wavelet_note_on(&v2, in1.p, 1u, 108u); fl_wavelet_note_on(&vd, in1.p, 0u, 108u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_wavelet_render_f32(&v1, in1.p, FS_TEST, 0u, 220.0f / FS_TEST, 0.0f, 0.0f, 0.5f, 0u, 1u, 1.0f, 1.0f, 1.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_wavelet_render_f32(&v2, in1.p, FS_TEST, 1u, 440.0f / FS_TEST, 0.0f, 0.0f, 0.5f, 0u, 1u, 1.0f, 1.0f, 1.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_wavelet_render_f32(&vd, in1.p, FS_TEST, 0u, 220.0f / FS_TEST, 0.0f, 0.0f, 0.5f, 0u, 1u, 1.0f, 1.0f, 1.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        RUN_END("WAVELET");
    }
    {
        /* 26. TAPE-TRON */
        RUN_BEGIN("TAPE-TRON", 0, 64, 52, 64, 72, 40, 32, 64);
        fl_tapetron_vst_t v1, v2, vd;
        float s1 = 0.0f, s2 = 0.0f, sd = 0.0f;
        memset(&v1, 0, sizeof(v1)); memset(&v2, 0, sizeof(v2)); memset(&vd, 0, sizeof(vd));
        fl_tapetron_note_on(&v1, in1.p, 0u, 1u, 108u); fl_tapetron_note_on(&v2, in1.p, 1u, 1u, 108u); fl_tapetron_note_on(&vd, in1.p, 0u, 1u, 108u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_tapetron_render_f32(&v1, &s1, in1.p, FS_TEST, 0u, 220.0f / FS_TEST, 57u, 1u, 0u, 0.0f, 0.0f, 1u, 1.0f, 1.0f, 1.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_tapetron_render_f32(&v2, &s2, in1.p, FS_TEST, 1u, 440.0f / FS_TEST, 69u, 1u, 0u, 0.0f, 0.0f, 1u, 1.0f, 1.0f, 1.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_tapetron_render_f32(&vd, &sd, in1.p, FS_TEST, 0u, 220.0f / FS_TEST, 57u, 1u, 0u, 0.0f, 0.0f, 1u, 1.0f, 1.0f, 1.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        RUN_END("TAPE-TRON");
    }
    {
        /* 27. PLATE-2D (32-sample sub-blocks) */
        RUN_BEGIN("PLATE-2D", 0, 56, 60, 48, 32, 48, 40, 80);
        fl_plate_2d_part_t *m1 = (fl_plate_2d_part_t *)calloc(1, sizeof(*m1));
        fl_plate_2d_part_t *m2 = (fl_plate_2d_part_t *)calloc(1, sizeof(*m2));
        fl_plate_2d_part_t *md = (fl_plate_2d_part_t *)calloc(1, sizeof(*md));
        fl_plate_2d_note_on(m1, in1.p, 0u, 0u, FS_TEST, 1u, 220.0f / FS_TEST, 108u, 0, 0u, 0u, 1u);
        fl_plate_2d_note_on(m2, in1.p, 0u, 0u, FS_TEST, 1u, 440.0f / FS_TEST, 108u, 0, 0u, 0u, 1u);
        fl_plate_2d_note_on(md, in1.p, 0u, 0u, FS_TEST, 1u, 220.0f / FS_TEST, 108u, 0, 0u, 0u, 1u);
        for (uint32_t b = 0u; b < N_BLOCKS * 2u; b++) {
            uint32_t off = b * 32u;
            fl_plate_2d_render_f32(m1, in1.p, 0u, FS_TEST, 2u + b, 0u, 220.0f / FS_TEST, 220.0f / FS_TEST, 0.0f, 0.0f, 0.5f, 0.6f, 0, 0u, 1u, 1.0f, 1.0f, 1.0f, l1 + off, r1 + off, 32u);
            fl_plate_2d_render_f32(m2, in1.p, 0u, FS_TEST, 2u + b, 0u, 440.0f / FS_TEST, 440.0f / FS_TEST, 0.0f, 0.0f, 0.5f, 0.6f, 0, 0u, 1u, 1.0f, 1.0f, 1.0f, l2 + off, r2 + off, 32u);
            fl_plate_2d_render_f32(md, in1.p, 0u, FS_TEST, 2u + b, 0u, 220.0f / FS_TEST, 220.0f / FS_TEST, 0.0f, 0.0f, 0.5f, 0.6f, 0, 0u, 1u, 1.0f, 1.0f, 1.0f, ld + off, rd + off, 32u);
        }
        free(m1); free(m2); free(md);
        RUN_END("PLATE-2D");
    }
    {
        /* 28. PHASE-VOC (32-sample sub-blocks) */
        RUN_BEGIN("PHASE-VOC", 0, 64, 52, 64, 72, 48, 32, 80);
        fl_phase_voc_part_t *m1 = (fl_phase_voc_part_t *)calloc(1, sizeof(*m1));
        fl_phase_voc_part_t *m2 = (fl_phase_voc_part_t *)calloc(1, sizeof(*m2));
        fl_phase_voc_part_t *md = (fl_phase_voc_part_t *)calloc(1, sizeof(*md));
        fl_phase_voc_note_on(m1, in1.p, 0u, 0u, 1u, 57u, 108u, 0u, 0u, 0u, 0u, 0u);
        fl_phase_voc_note_on(m2, in1.p, 0u, 0u, 1u, 69u, 108u, 0u, 0u, 0u, 0u, 0u);
        fl_phase_voc_note_on(md, in1.p, 0u, 0u, 1u, 57u, 108u, 0u, 0u, 0u, 0u, 0u);
        for (uint32_t b = 0u; b < N_BLOCKS * 2u; b++) {
            uint32_t off = b * 32u;
            fl_phase_voc_render_f32(m1, in1.p, 0u, FS_TEST, 2u + b, 0u, 220.0f / FS_TEST, 0u, 0.0f, 0.0f, 0.0f, 0.0f, 0u, 1.0f, 1.0f, 1.0f, NULL, l1 + off, r1 + off, 32u);
            fl_phase_voc_render_f32(m2, in1.p, 0u, FS_TEST, 2u + b, 0u, 440.0f / FS_TEST, 0u, 0.0f, 0.0f, 0.0f, 0.0f, 0u, 1.0f, 1.0f, 1.0f, NULL, l2 + off, r2 + off, 32u);
            fl_phase_voc_render_f32(md, in1.p, 0u, FS_TEST, 2u + b, 0u, 220.0f / FS_TEST, 0u, 0.0f, 0.0f, 0.0f, 0.0f, 0u, 1.0f, 1.0f, 1.0f, NULL, ld + off, rd + off, 32u);
        }
        free(m1); free(m2); free(md);
        RUN_END("PHASE-VOC");
    }
    {
        /* 29. PULSAR */
        RUN_BEGIN("PULSAR", 0, 64, 52, 64, 48, 32, 48, 64);
        fl_pulsar_vst_t v1, v2, vd;
        memset(&v1, 0, sizeof(v1)); memset(&v2, 0, sizeof(v2)); memset(&vd, 0, sizeof(vd));
        fl_pulsar_note_on(&v1, in1.p, 101u, NULL); fl_pulsar_note_on(&v2, in1.p, 202u, NULL); fl_pulsar_note_on(&vd, in1.p, 101u, NULL);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_pulsar_render_f32(&v1, &in1, 220.0f / FS_TEST, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 101u, NULL, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_pulsar_render_f32(&v2, &in2, 440.0f / FS_TEST, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 202u, NULL, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_pulsar_render_f32(&vd, &in1, 220.0f / FS_TEST, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 101u, NULL, ld + b * BLK, rd + b * BLK, BLK);
        }
        RUN_END("PULSAR");
    }
    {
        /* 30. SCANNED */
        RUN_BEGIN("SCANNED", 0, 64, 48, 72, 40, 32, 48, 64);
        fl_scanned_vst_t *v1 = (fl_scanned_vst_t *)calloc(1, sizeof(*v1));
        fl_scanned_vst_t *v2 = (fl_scanned_vst_t *)calloc(1, sizeof(*v2));
        fl_scanned_vst_t *vd = (fl_scanned_vst_t *)calloc(1, sizeof(*vd));
        fl_scanned_note_on(v1, in1.p, 0u, 301u, NULL); fl_scanned_note_on(v2, in1.p, 1u, 302u, NULL); fl_scanned_note_on(vd, in1.p, 0u, 301u, NULL);
        float m1[BLK], s1[BLK], m2[BLK], s2[BLK], md[BLK], sd[BLK];
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_scanned_render_f32(v1, &in1, 220.0f / FS_TEST, 0.0f, 0u, 301u, NULL, m1, s1, BLK);
            fl_scanned_render_f32(v2, &in2, 440.0f / FS_TEST, 0.0f, 1u, 302u, NULL, m2, s2, BLK);
            fl_scanned_render_f32(vd, &in1, 220.0f / FS_TEST, 0.0f, 0u, 301u, NULL, md, sd, BLK);
            for (uint32_t i = 0u; i < BLK; i++) {
                l1[b * BLK + i] = m1[i] + s1[i]; r1[b * BLK + i] = m1[i] - s1[i];
                l2[b * BLK + i] = m2[i] + s2[i]; r2[b * BLK + i] = m2[i] - s2[i];
                ld[b * BLK + i] = md[i] + sd[i]; rd[b * BLK + i] = md[i] - sd[i];
            }
        }
        free(v1); free(v2); free(vd);
        RUN_END("SCANNED");
    }
    {
        /* 31. NEURAL */
        RUN_BEGIN("NEURAL", 0, 64, 52, 64, 72, 48, 32, 64);
        fl_neural_vst_t v1, v2, vd;
        memset(&v1, 0, sizeof(v1)); memset(&v2, 0, sizeof(v2)); memset(&vd, 0, sizeof(vd));
        fl_neural_note_on(&v1, in1.p, 57u, 401u, NULL, NULL); fl_neural_note_on(&v2, in1.p, 69u, 402u, NULL, NULL); fl_neural_note_on(&vd, in1.p, 57u, 401u, NULL, NULL);
        float m1[BLK], s1[BLK], m2[BLK], s2[BLK], md[BLK], sd[BLK];
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_neural_render_f32(&v1, &in1, 220.0f / FS_TEST, 0.0f, 0.0f, 0.8f, 401u, NULL, NULL, NULL, NULL, m1, s1, BLK);
            fl_neural_render_f32(&v2, &in2, 440.0f / FS_TEST, 0.0f, 0.0f, 0.8f, 402u, NULL, NULL, NULL, NULL, m2, s2, BLK);
            fl_neural_render_f32(&vd, &in1, 220.0f / FS_TEST, 0.0f, 0.0f, 0.8f, 401u, NULL, NULL, NULL, NULL, md, sd, BLK);
            for (uint32_t i = 0u; i < BLK; i++) {
                l1[b * BLK + i] = m1[i] + s1[i]; r1[b * BLK + i] = m1[i] - s1[i];
                l2[b * BLK + i] = m2[i] + s2[i]; r2[b * BLK + i] = m2[i] - s2[i];
                ld[b * BLK + i] = md[i] + sd[i]; rd[b * BLK + i] = md[i] - sd[i];
            }
        }
        RUN_END("NEURAL");
    }
    {
        /* 32. SPECTRA */
        RUN_BEGIN("SPECTRA", 0, 64, 52, 64, 48, 32, 48, 64);
        fl_spectra_vst_t v1, v2, vd;
        memset(&v1, 0, sizeof(v1)); memset(&v2, 0, sizeof(v2)); memset(&vd, 0, sizeof(vd));
        fl_spectra_note_on(&v1, in1.p, FS_TEST, 57u, 108u, 501u, NULL);
        fl_spectra_note_on(&v2, in1.p, FS_TEST, 69u, 108u, 502u, NULL);
        fl_spectra_note_on(&vd, in1.p, FS_TEST, 57u, 108u, 501u, NULL);
        float m1[BLK], s1[BLK], m2[BLK], s2[BLK], md[BLK], sd[BLK];
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_spectra_render_f32(&v1, &in1, 220.0f / FS_TEST, 0.0f, 0.0f, 501u, NULL, m1, s1, BLK);
            fl_spectra_render_f32(&v2, &in2, 440.0f / FS_TEST, 0.0f, 0.0f, 502u, NULL, m2, s2, BLK);
            fl_spectra_render_f32(&vd, &in1, 220.0f / FS_TEST, 0.0f, 0.0f, 501u, NULL, md, sd, BLK);
            for (uint32_t i = 0u; i < BLK; i++) {
                l1[b * BLK + i] = m1[i] + s1[i]; r1[b * BLK + i] = m1[i] - s1[i];
                l2[b * BLK + i] = m2[i] + s2[i]; r2[b * BLK + i] = m2[i] - s2[i];
                ld[b * BLK + i] = md[i] + sd[i]; rd[b * BLK + i] = md[i] - sd[i];
            }
        }
        RUN_END("SPECTRA");
    }
    {
        /* 33. ATTRACTOR */
        RUN_BEGIN("ATTRACTOR", 0, 64, 48, 52, 40, 32, 48, 64);
        fl_attractor_vst_t v1, v2, vd;
        memset(&v1, 0, sizeof(v1)); memset(&v2, 0, sizeof(v2)); memset(&vd, 0, sizeof(vd));
        fl_attractor_note_on(&v1, 0u, 601u, 0u, 0.5f, 0.4f, 0.4f, 0.3f, 0.25f);
        fl_attractor_note_on(&v2, 1u, 602u, 0u, 0.5f, 0.4f, 0.4f, 0.3f, 0.25f);
        fl_attractor_note_on(&vd, 0u, 601u, 0u, 0.5f, 0.4f, 0.4f, 0.3f, 0.25f);
        float m1[BLK], s1[BLK], m2[BLK], s2[BLK], md[BLK], sd[BLK];
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_attractor_render(&v1, FS_TEST, 220.0f / FS_TEST, 0u, 0.5f, 0.4f, 0.4f, 0.3f, 0.25f, 0.5f, 0.3f, 0.0f, NULL, 0u, m1, s1, BLK, NULL);
            fl_attractor_render(&v2, FS_TEST, 440.0f / FS_TEST, 0u, 0.5f, 0.4f, 0.4f, 0.3f, 0.25f, 0.5f, 0.3f, 0.0f, NULL, 1u, m2, s2, BLK, NULL);
            fl_attractor_render(&vd, FS_TEST, 220.0f / FS_TEST, 0u, 0.5f, 0.4f, 0.4f, 0.3f, 0.25f, 0.5f, 0.3f, 0.0f, NULL, 0u, md, sd, BLK, NULL);
            for (uint32_t i = 0u; i < BLK; i++) {
                l1[b * BLK + i] = m1[i] + s1[i]; r1[b * BLK + i] = m1[i] - s1[i];
                l2[b * BLK + i] = m2[i] + s2[i]; r2[b * BLK + i] = m2[i] - s2[i];
                ld[b * BLK + i] = md[i] + sd[i]; rd[b * BLK + i] = md[i] - sd[i];
            }
        }
        RUN_END("ATTRACTOR");
    }
    {
        /* 34. BS-MONO */
        RUN_BEGIN("BS-MONO", 0, 64, 52, 64, 80, 48, 32, 64);
        fl_bs2_vst_t v1, v2, vd;
        memset(&v1, 0, sizeof(v1)); memset(&v2, 0, sizeof(v2)); memset(&vd, 0, sizeof(vd));
        fl_bs2_note_on(&v1, 0u, 701u, 0); fl_bs2_note_on(&v2, 0u, 702u, 0); fl_bs2_note_on(&vd, 0u, 701u, 0);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_bs2_render(&v1, FS_TEST, 220.0f / FS_TEST, 0.5f, 0, 0u, 0.0f, 80.0f, 0.4f, 0, 0u, 120.0f, 0, l1 + b * BLK, BLK);
            fl_bs2_render(&v2, FS_TEST, 440.0f / FS_TEST, 0.5f, 0, 0u, 0.0f, 80.0f, 0.4f, 0, 0u, 120.0f, 0, l2 + b * BLK, BLK);
            fl_bs2_render(&vd, FS_TEST, 220.0f / FS_TEST, 0.5f, 0, 0u, 0.0f, 80.0f, 0.4f, 0, 0u, 120.0f, 0, ld + b * BLK, BLK);
            memcpy(r1 + b * BLK, l1 + b * BLK, BLK * sizeof(float));
            memcpy(r2 + b * BLK, l2 + b * BLK, BLK * sizeof(float));
            memcpy(rd + b * BLK, ld + b * BLK, BLK * sizeof(float));
        }
        RUN_END("BS-MONO");
    }
    {
        /* 35. SEEDS */
        RUN_BEGIN("SEEDS", 0, 64, 52, 64, 72, 48, 32, 64);
        fl_seeds_vst_t v1, v2, vd;
        memset(&v1, 0, sizeof(v1)); memset(&v2, 0, sizeof(v2)); memset(&vd, 0, sizeof(vd));
        fl_seeds_note_on(&v1, NULL, 0u, 0.3f, 801u); fl_seeds_note_on(&v2, NULL, 0u, 0.3f, 802u); fl_seeds_note_on(&vd, NULL, 0u, 0.3f, 801u);
        float m1[BLK], s1[BLK], m2[BLK], s2[BLK], md[BLK], sd[BLK];
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_seeds_render(&v1, NULL, FS_TEST, 110.0f / FS_TEST, 0.4f, 0u, 0u, 0.3f, 0.1f, 84.0f, 0.3f, 0.1f, m1, s1, BLK);
            fl_seeds_render(&v2, NULL, FS_TEST, 220.0f / FS_TEST, 0.4f, 0u, 0u, 0.3f, 0.1f, 84.0f, 0.3f, 0.1f, m2, s2, BLK);
            fl_seeds_render(&vd, NULL, FS_TEST, 110.0f / FS_TEST, 0.4f, 0u, 0u, 0.3f, 0.1f, 84.0f, 0.3f, 0.1f, md, sd, BLK);
            for (uint32_t i = 0u; i < BLK; i++) {
                l1[b * BLK + i] = m1[i] + s1[i]; r1[b * BLK + i] = m1[i] - s1[i];
                l2[b * BLK + i] = m2[i] + s2[i]; r2[b * BLK + i] = m2[i] - s2[i];
                ld[b * BLK + i] = md[i] + sd[i]; rd[b * BLK + i] = md[i] - sd[i];
            }
        }
        RUN_END("SEEDS");
    }
    {
        /* 36. SWARM-3D */
        RUN_BEGIN("SWARM-3D", 0, 0, 64, 52, 40, 48, 32, 84);
        fl_swarm3d_part_t *m1 = (fl_swarm3d_part_t *)calloc(1, sizeof(*m1));
        fl_swarm3d_part_t *m2 = (fl_swarm3d_part_t *)calloc(1, sizeof(*m2));
        fl_swarm3d_part_t *md = (fl_swarm3d_part_t *)calloc(1, sizeof(*md));
        fl_swarm3d_note_on(m1, 0u, 1u, 1u, 108u, 901u, 220.0f / FS_TEST, in1.p);
        fl_swarm3d_note_on(m2, 0u, 1u, 1u, 108u, 902u, 440.0f / FS_TEST, in1.p);
        fl_swarm3d_note_on(md, 0u, 1u, 1u, 108u, 901u, 220.0f / FS_TEST, in1.p);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_swarm3d_render_f32(m1, 0u, 1u, 1u, FS_TEST, 220.0f / FS_TEST, 0u, 0u, 0.5f, 0.4f, 0.3f, 0.3f, 0.5f, 0.6f, 0, 1.0f, 1.0f, 1.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_swarm3d_render_f32(m2, 0u, 1u, 1u, FS_TEST, 440.0f / FS_TEST, 0u, 0u, 0.5f, 0.4f, 0.3f, 0.3f, 0.5f, 0.6f, 0, 1.0f, 1.0f, 1.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_swarm3d_render_f32(md, 0u, 1u, 1u, FS_TEST, 220.0f / FS_TEST, 0u, 0u, 0.5f, 0.4f, 0.3f, 0.3f, 0.5f, 0.6f, 0, 1.0f, 1.0f, 1.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(m1); free(m2); free(md);
        RUN_END("SWARM-3D");
    }
    {
        /* 37. WGUIDE (PHYS 2) */
        RUN_BEGIN("WGUIDE", 0, 64, 48, 64, 32, 48, 32, 64);
        fl_wg_mem_t *m1 = (fl_wg_mem_t *)calloc(1, sizeof(*m1));
        fl_wg_mem_t *m2 = (fl_wg_mem_t *)calloc(1, sizeof(*m2));
        fl_wg_mem_t *md = (fl_wg_mem_t *)calloc(1, sizeof(*md));
        fl_wg_init(m1); fl_wg_init(m2); fl_wg_init(md);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_wg_render_f32(m1, 0u, &in1, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_wg_render_f32(m2, 0u, &in2, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_wg_render_f32(md, 0u, &in1, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(m1); free(m2); free(md);
        RUN_END("WGUIDE");
    }
    {
        /* 38. VOXPRO */
        RUN_BEGIN("VOXPRO", 0, 64, 52, 64, 48, 32, 48, 64);
        fl_vxp2_cfg_t cfg;
        fl_vxp2_default_cfg(&cfg);
        fl_vxp2_voice_t *v1 = (fl_vxp2_voice_t *)calloc(1, sizeof(*v1));
        fl_vxp2_voice_t *v2 = (fl_vxp2_voice_t *)calloc(1, sizeof(*v2));
        fl_vxp2_voice_t *vd = (fl_vxp2_voice_t *)calloc(1, sizeof(*vd));
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_vxp2_render_f32(v1, &cfg, &in1, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_vxp2_render_f32(v2, &cfg, &in2, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_vxp2_render_f32(vd, &cfg, &in1, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("VOXPRO");
    }
    {
        /* 39. MOSAIC */
        RUN_BEGIN("MOSAIC", 0, 64, 52, 64, 48, 32, 48, 64);
        int16_t *pcm = (int16_t *)calloc(32768u, sizeof(int16_t));
        fl_mosaic_atom_t *atoms = (fl_mosaic_atom_t *)calloc(FL_MOSAIC_ATOMS, sizeof(*atoms));
        fl_mosaic_synth_bank(0u, pcm, atoms, FS_TEST);
        fl_mosaic_voice_t *v1 = (fl_mosaic_voice_t *)calloc(1, sizeof(*v1));
        fl_mosaic_voice_t *v2 = (fl_mosaic_voice_t *)calloc(1, sizeof(*v2));
        fl_mosaic_voice_t *vd = (fl_mosaic_voice_t *)calloc(1, sizeof(*vd));
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_mosaic_render_f32(v1, pcm, 32767u, atoms, NULL, &in1, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_mosaic_render_f32(v2, pcm, 32767u, atoms, NULL, &in2, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_mosaic_render_f32(vd, pcm, 32767u, atoms, NULL, &in1, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd); free(atoms); free(pcm);
        RUN_END("MOSAIC");
    }
    {
        /* 40. VOXSING + G2P */
        RUN_BEGIN("VOXSING", 0, 64, 52, 64, 48, 32, 48, 64);
        fl_sing_cfg_t cfg;
        fl_sing_rt_t rt;
        fl_sing_stream_t *str = (fl_sing_stream_t *)calloc(1, sizeof(*str));
        uint8_t coda2[FL_SING_MAX_UNITS], stress[FL_SING_MAX_UNITS];
        memset(&cfg, 0, sizeof(cfg)); memset(&rt, 0, sizeof(rt));
        memset(coda2, 0, sizeof(coda2)); memset(stress, 0, sizeof(stress));
        fl_sing_set_text(&cfg, str, coda2, stress, &rt, "HELLO WORLD", 0);
        fl_sing_voice_t *v1 = (fl_sing_voice_t *)calloc(1, sizeof(*v1));
        fl_sing_voice_t *v2 = (fl_sing_voice_t *)calloc(1, sizeof(*v2));
        fl_sing_voice_t *vd = (fl_sing_voice_t *)calloc(1, sizeof(*vd));
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_sing_render_f32(v1, str, &in1, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_sing_render_f32(v2, str, &in2, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_sing_render_f32(vd, str, &in1, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd); free(str);
        RUN_END("VOXSING");
    }

    printf("\n=== TIER 2C + V1 GOLD ENGINE KERNELS (6) ===\n");
    {
        /* 41. FAUNA */
        RUN_BEGIN("FAUNA", 0, 80, 64, 48, 72, 64, 52, 92);
        fl_fauna_vst_t *v1 = (fl_fauna_vst_t *)calloc(1, sizeof(*v1));
        fl_fauna_vst_t *v2 = (fl_fauna_vst_t *)calloc(1, sizeof(*v2));
        fl_fauna_vst_t *vd = (fl_fauna_vst_t *)calloc(1, sizeof(*vd));
        fl_fauna_note_on(v1, 1001u, 0.0f, FL_FNA_SP_WOLF, FL_FNA_PLAY_TUNED);
        fl_fauna_note_on(v2, 2002u, 0.0f, FL_FNA_SP_WOLF, FL_FNA_PLAY_TUNED);
        fl_fauna_note_on(vd, 1001u, 0.0f, FL_FNA_SP_WOLF, FL_FNA_PLAY_TUNED);
        fl_fauna_params_t fp1, fp2;
        memset(&fp1, 0, sizeof(fp1)); memset(&fp2, 0, sizeof(fp2));
        fp1.fs = FS_TEST; fp2.fs = FS_TEST;
        memcpy(fp1.p, in1.p, sizeof(fp1.p)); memcpy(fp2.p, in2.p, sizeof(fp2.p));
        fp1.base_inc = (uint32_t)((220.0 / FS_TEST) * 4294967296.0);
        fp2.base_inc = (uint32_t)((440.0 / FS_TEST) * 4294967296.0);
        fp1.env_q15 = 28000; fp2.env_q15 = 28000;
        fp1.pitch16 = 57 << 16; fp2.pitch16 = 69 << 16;
        float pan1[BLK], pan2[BLK], pand[BLK];
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_fauna_render_core(v1, &fp1, l1 + b * BLK, pan1, BLK);
            fl_fauna_render_core(v2, &fp2, l2 + b * BLK, pan2, BLK);
            fl_fauna_render_core(vd, &fp1, ld + b * BLK, pand, BLK);
            for (uint32_t i = 0u; i < BLK; i++) {
                r1[b * BLK + i] = l1[b * BLK + i];
                r2[b * BLK + i] = l2[b * BLK + i];
                rd[b * BLK + i] = ld[b * BLK + i];
            }
        }
        free(v1); free(v2); free(vd);
        RUN_END("FAUNA");
    }
    {
        /* 42. VA PRO (Tri-VCO + HIIR 2x + WDF Ladder) */
        RUN_BEGIN("VA PRO", 32, 64, 64, 32, 84, 48, 0, 80);
        fl_vapro_osc_state_t *v1 = (fl_vapro_osc_state_t *)calloc(1, sizeof(*v1));
        fl_vapro_osc_state_t *v2 = (fl_vapro_osc_state_t *)calloc(1, sizeof(*v2));
        fl_vapro_osc_state_t *vd = (fl_vapro_osc_state_t *)calloc(1, sizeof(*vd));
        fl_vapro_osc_init(v1, 0u, 1111u); fl_vapro_osc_init(v2, 0u, 2222u); fl_vapro_osc_init(vd, 0u, 1111u);
        fl_vapro_osc_params_t op1, op2;
        memset(&op1, 0, sizeof(op1)); memset(&op2, 0, sizeof(op2));
        op1.dt1 = 220.0f / (2.0f * FS_TEST); op1.dt2 = op1.dt1 * 1.005f; op1.dt3 = op1.dt1 * 0.5f; op1.dts = op1.dt1 * 0.5f;
        op1.inc1 = (uint32_t)(op1.dt1 * 4294967296.0); op1.inc2 = (uint32_t)(op1.dt2 * 4294967296.0);
        op1.inc3 = (uint32_t)(op1.dt3 * 4294967296.0); op1.sub_inc = op1.inc1 >> 1;
        op1.shp01 = 0.5f; op1.pw = 0.5f; op1.shp2_01 = 0.5f; op1.pw2 = 0.5f; op1.shp3_01 = 0.5f; op1.pw3 = 0.5f;
        op1.v1_w = 0.5f; op1.v2_w = 0.4f; op1.v3_w = 0.2f; op1.tri_norm = 0.8f; op1.vco3_active = 1u;
        op2 = op1;
        op2.dt1 *= 2.0f; op2.dt2 *= 2.0f; op2.dt3 *= 2.0f; op2.dts *= 2.0f;
        op2.inc1 <<= 1; op2.inc2 <<= 1; op2.inc3 <<= 1; op2.sub_inc <<= 1;
        float s1[4] = {0}, s2[4] = {0}, sd[4] = {0};
        float dcx1 = 0, dcy1 = 0, dcx2 = 0, dcy2 = 0, dcxd = 0, dcyd = 0;
        for (uint32_t i = 0u; i < total; i++) {
            float u0, u1, f0, f1;
            float x1 = fl_vapro_osc_tick(v1, &op1, NULL);
            fl_vapro_hiir_up(v1, x1, &u0, &u1);
            f0 = fl_nr2_ladder_tick(&s1[0], &s1[1], &s1[2], &s1[3], u0, 0.2f, 0.5f, 1.1f, 0.4f);
            f1 = fl_nr2_ladder_tick(&s1[0], &s1[1], &s1[2], &s1[3], u1, 0.2f, 0.5f, 1.1f, 0.4f);
            l1[i] = r1[i] = fl_vapro_out_tick(v1, f0, f1, 1.0f, &dcx1, &dcy1);
            float x2 = fl_vapro_osc_tick(v2, &op2, NULL);
            fl_vapro_hiir_up(v2, x2, &u0, &u1);
            f0 = fl_nr2_ladder_tick(&s2[0], &s2[1], &s2[2], &s2[3], u0, 0.2f, 0.5f, 1.1f, 0.4f);
            f1 = fl_nr2_ladder_tick(&s2[0], &s2[1], &s2[2], &s2[3], u1, 0.2f, 0.5f, 1.1f, 0.4f);
            l2[i] = r2[i] = fl_vapro_out_tick(v2, f0, f1, 1.0f, &dcx2, &dcy2);
            float xd = fl_vapro_osc_tick(vd, &op1, NULL);
            fl_vapro_hiir_up(vd, xd, &u0, &u1);
            f0 = fl_nr2_ladder_tick(&sd[0], &sd[1], &sd[2], &sd[3], u0, 0.2f, 0.5f, 1.1f, 0.4f);
            f1 = fl_nr2_ladder_tick(&sd[0], &sd[1], &sd[2], &sd[3], u1, 0.2f, 0.5f, 1.1f, 0.4f);
            ld[i] = rd[i] = fl_vapro_out_tick(vd, f0, f1, 1.0f, &dcxd, &dcyd);
        }
        free(v1); free(v2); free(vd);
        RUN_END("VA PRO");
    }
    {
        /* 43. VITALIS */
        RUN_BEGIN("VITALIS", 0, 64, 52, 64, 80, 48, 32, 64);
        float wt[FL_VTL_WT_N + 1u];
        for (uint32_t i = 0u; i < FL_VTL_WT_N; i++) wt[i] = sinf(6.2831853f * (float)i / (float)FL_VTL_WT_N);
        wt[FL_VTL_WT_N] = wt[0];
        float dt1[2] = { 220.0f / FS_TEST, 221.0f / FS_TEST };
        float dt2[2] = { 440.0f / FS_TEST, 442.0f / FS_TEST };
        float unorm[2] = { -1.0f, 1.0f };
        fl_vtl_render_cfg_t cfg1, cfg2;
        memset(&cfg1, 0, sizeof(cfg1));
        cfg1.wt_cur = wt; cfg1.wt_prev = wt; cfg1.dt_u = dt1; cfg1.u_norm = unorm;
        cfg1.uni_n = 2u; cfg1.uni_gain = 0.707f; cfg1.stereo_un = 1;
        fl_vtl_calc_svf_coef(&cfg1.svf, 96.0f, 0.25f, 0u, FS_TEST);
        cfg2 = cfg1; cfg2.dt_u = dt2;
        float up1[8]={0}, up2[8]={0}, upd[8]={0}, mp1=0, mp2=0, mpd=0, o21=0, o22=0, o2d=0;
        float ss1=0,ss2=0,sd1=0,sd2=0,sx1=0,sx2=0,sxd=0,sy1=0,sy2=0,syd=0,lp1=0,lp2=0,lpd=0,sq1=0,sq2=0,sqd=0;
        float ax1=0,af1=0,ax2=0,af2=0,axd=0,afd=0,sxv1=0,sfv1=0,sxv2=0,sfv2=0,sxvd=0,sfvd=0;
        float sv1=0,sv2=0,svd=0,svb1=0,svb2=0,svbd=0,sdx1=0,sdy1=0,sdx2=0,sdy2=0,sdxd=0,sdyd=0;
        uint16_t ag1=32768u, ag2=32768u, agd=32768u;
        flm_hiir_2x_t hi1, hi2, hid;
        flm_hiir_2x_init(&hi1); flm_hiir_2x_init(&hi2); flm_hiir_2x_init(&hid);
        fl_vtl_render_state_t st1 = { up1, &mp1, &o21, &ss1, &sv1, &sx1, &sy1, &lp1, &sq1, &ax1, &af1, &sxv1, &sfv1, &ss2, &svb1, &sdx1, &sdy1, &ag1, &hi1 };
        fl_vtl_render_state_t st2 = { up2, &mp2, &o22, &sd1, &sv2, &sx2, &sy2, &lp2, &sq2, &ax2, &af2, &sxv2, &sfv2, &sd2, &svb2, &sdx2, &sdy2, &ag2, &hi2 };
        fl_vtl_render_state_t std = { upd, &mpd, &o2d, &svd, &svbd, &sxd, &syd, &lpd, &sqd, &axd, &afd, &sxvd, &sfvd, &sdxd, &sdyd, &sdxd, &sdyd, &agd, &hid };
        /* Give std independent side filter buffers */
        float std_s1=0, std_s2=0, std_ss1=0, std_ss2=0, std_dx=0, std_dy=0;
        std.svf_s1 = &std_s1; std.svf_s2 = &std_s2; std.side_svf1 = &std_ss1; std.side_svf2 = &std_ss2;
        std.side_dc_x = &std_dx; std.side_dc_y = &std_dy;
        float m1[BLK], side1[BLK], m2[BLK], side2[BLK], md[BLK], sided[BLK];
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_vtl_render_block_f32(&cfg1, &st1, m1, side1, BLK);
            fl_vtl_render_block_f32(&cfg2, &st2, m2, side2, BLK);
            fl_vtl_render_block_f32(&cfg1, &std, md, sided, BLK);
            for (uint32_t i = 0u; i < BLK; i++) {
                l1[b * BLK + i] = m1[i] + side1[i]; r1[b * BLK + i] = m1[i] - side1[i];
                l2[b * BLK + i] = m2[i] + side2[i]; r2[b * BLK + i] = m2[i] - side2[i];
                ld[b * BLK + i] = md[i] + sided[i]; rd[b * BLK + i] = md[i] - sided[i];
            }
        }
        RUN_END("VITALIS");
    }
    {
        /* 44. GRNSM (Sample mode w/ Catmull-Rom + TPT ZDF) */
        RUN_BEGIN("GRNSM", 0, 64, 52, 64, 72, 48, 32, 64);
        int16_t pcm[256];
        for (uint32_t i = 0u; i < 256u; i++) pcm[i] = (int16_t)(20000.0f * sinf(6.2831853f * (float)i / 256.0f));
        fl_grn_block_env_t env;
        memset(&env, 0, sizeof(env));
        env.fc_0.a1 = 28000; env.fc_0.a2 = 12000; env.fc_0.a3 = 4000;
        env.fc_tgt = env.fc_0;
        env.amp0 = 28000; env.amp1 = 28000; env.voice_fs = 44100; env.ctl = BLK; env.ctl_log2 = 6u;
        int32_t ic1a=0,ic2a=0,fba=0,ic1ar=0,ic2ar=0,fbar=0,lla=0,lra=0,pka=0; uint32_t xfa=0; fl_grn_adaa1_t ada={0}, adar={0};
        int32_t ic1b=0,ic2b=0,fbb=0,ic1br=0,ic2br=0,fbbr=0,llb=0,lrb=0,pkb=0; uint32_t xfb=0; fl_grn_adaa1_t adb={0}, adbr={0};
        int32_t ic1d=0,ic2d=0,fbd=0,ic1dr=0,ic2dr=0,fbdr=0,lld=0,lrd=0,pkd=0; uint32_t xfd=0; fl_grn_adaa1_t add={0}, addr={0};
        fl_grn_post_state_t ps1 = { &ic1a,&ic2a,&fba,&ic1ar,&ic2ar,&fbar,&ada,&adar,&lla,&lra,&xfa,0,0,&pka };
        fl_grn_post_state_t ps2 = { &ic1b,&ic2b,&fbb,&ic1br,&ic2br,&fbbr,&adb,&adbr,&llb,&lrb,&xfb,0,0,&pkb };
        fl_grn_post_state_t psd = { &ic1d,&ic2d,&fbd,&ic1dr,&ic2dr,&fbdr,&add,&addr,&lld,&lrd,&xfd,0,0,&pkd };
        uint32_t pos1 = 0u, pos2 = 0u, posd = 0u;
        int32_t os1 = 0, os2 = 0, osd = 0;
        int32_t o1[BLK], vs1[BLK], o2[BLK], vs2[BLK], od[BLK], vsd[BLK];
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            memset(o1, 0, sizeof(o1)); memset(vs1, 0, sizeof(vs1));
            memset(o2, 0, sizeof(o2)); memset(vs2, 0, sizeof(vs2));
            memset(od, 0, sizeof(od)); memset(vsd, 0, sizeof(vsd));
            fl_grn_render_sample_mode(pcm, NULL, 256u, 0u, 0u, &os1, 1u, 0u, 256u, 0u, 0u, 0u, 0u, 256u, 4096, 0, &pos1, &env, &ps1, o1, vs1, BLK);
            fl_grn_render_sample_mode(pcm, NULL, 256u, 0u, 0u, &os2, 1u, 0u, 256u, 0u, 0u, 0u, 0u, 256u, 8192, 0, &pos2, &env, &ps2, o2, vs2, BLK);
            fl_grn_render_sample_mode(pcm, NULL, 256u, 0u, 0u, &osd, 1u, 0u, 256u, 0u, 0u, 0u, 0u, 256u, 4096, 0, &posd, &env, &psd, od, vsd, BLK);
            for (uint32_t i = 0u; i < BLK; i++) {
                l1[b * BLK + i] = r1[b * BLK + i] = (float)o1[i] * (1.0f / 32768.0f);
                l2[b * BLK + i] = r2[b * BLK + i] = (float)o2[i] * (1.0f / 32768.0f);
                ld[b * BLK + i] = rd[b * BLK + i] = (float)od[i] * (1.0f / 32768.0f);
            }
        }
        RUN_END("GRNSM");
    }
    {
        /* 45. HYPER8 (8-op DAG SIMD + dual filter) */
        RUN_BEGIN("HYPER8", 0, 64, 52, 64, 72, 48, 32, 64);
        int16_t op_lut[128];
        for (int i = 0; i < 128; i++) op_lut[i] = (int16_t)((i * 32767) / 127);
        fl_h8_op_t ops[FL_H8_NOP]; memset(ops, 0, sizeof(ops));
        ops[0].wave = FL_H8W_SAW; ops[0].level = 110; ops[0].env_lvl = 110; ops[0].pan = 64;
        ops[0].adsr[0] = 4; ops[0].adsr[1] = 48; ops[0].adsr[2] = 110; ops[0].adsr[3] = 32;
        uint8_t mat[FL_H8_NOP][FL_H8_NOP]; memset(mat, 0, sizeof(mat));
        uint8_t dir[FL_H8_NOP] = { 1, 0, 0, 0, 0, 0, 0, 0 };
        uint8_t nsrc[FL_H8_NOP] = { 0 };
        uint8_t src[FL_H8_NOP][FL_H8_NOP]; memset(src, 0, sizeof(src));
        int16_t amt[FL_H8_NOP][FL_H8_NOP]; memset(amt, 0, sizeof(amt));
        int16_t outg[FL_H8_NOP] = { 32767, 0, 0, 0, 0, 0, 0, 0 };
        uint32_t ratio[FL_H8_NOP] = { 65536u, 65536u, 65536u, 65536u, 65536u, 65536u, 65536u, 65536u };
        uint8_t wave[FL_H8_NOP] = { FL_H8W_SAW, 0, 0, 0, 0, 0, 0, 0 };
        uint8_t mode[FL_H8_NOP] = { 0 };
        uint8_t adsr[FL_H8_NOP][4]; memset(adsr, 0, sizeof(adsr));
        adsr[0][0] = 4; adsr[0][1] = 48; adsr[0][2] = 110; adsr[0][3] = 32;
        int16_t ec[FL_H8_NOP] = { 28000, 0, 0, 0, 0, 0, 0, 0 };
        fl_h8_grp_env_t genv[FL_H8_GRP_ENV_N]; memset(genv, 0, sizeof(genv));
        fl_h8_lfo_t lfos[FL_H8_LFO_N]; memset(lfos, 0, sizeof(lfos));
        int8_t l3[FL_H8_LFO_STEPS] = { 0 };
        uint8_t malg[FL_H8_MORPH_SLOTS] = { 0 };
        fl_h8_render_cfg_t cfg; memset(&cfg, 0, sizeof(cfg));
        cfg.op = ops; cfg.grp_env = genv; cfg.lfo = lfos; cfg.lfo3_step = l3; cfg.morph_algs = malg;
        cfg.mat = mat; cfg.direct_out = dir; cfg.n_src = nsrc; cfg.src = src; cfg.amt = amt;
        cfg.outg = outg; cfg.ratio = ratio; cfg.wave = wave; cfg.mode = mode; cfg.adsr = adsr;
        cfg.e_cache = ec; cfg.gain_f = 0.8f; cfg.op_lvl_lut = op_lut;
        cfg.env_lin_fn = h8_test_env_lut; cfg.env_exp_fn = h8_test_env_lut;
        cfg.flt_cut = 127; cfg.flt2_cut = 127; cfg.flt_mix = 0;

        uint32_t ph1[8]={0}, ph2[8]={0}, phd[8]={0}, rnd1[8]={1}, rnd2[8]={2}, rndd[8]={1};
        int32_t env1[8]={1<<24}, env2[8]={1<<24}, envd[8]={1<<24};
        int32_t g1[8]={0}, g2[8]={0}, gd[8]={0};
        uint16_t tm1[8]={0}, tm2[8]={0}, tmd[8]={0};
        uint8_t st1[8]={2}, st2[8]={2}, std[8]={2};
        fl_h8_voice_state_t *vs1 = (fl_h8_voice_state_t *)calloc(1, sizeof(*vs1));
        fl_h8_voice_state_t *vs2 = (fl_h8_voice_state_t *)calloc(1, sizeof(*vs2));
        fl_h8_voice_state_t *vsd = (fl_h8_voice_state_t *)calloc(1, sizeof(*vsd));
        fl_h8_voice_state_init(vs1, 57u, 1u); fl_h8_voice_state_init(vs2, 69u, 2u); fl_h8_voice_state_init(vsd, 57u, 1u);
        fl_h8_voice_io_t vio1 = { ph1, env1, g1, tm1, st1, rnd1, vs1 };
        fl_h8_voice_io_t vio2 = { ph2, env2, g2, tm2, st2, rnd2, vs2 };
        fl_h8_voice_io_t viod = { phd, envd, gd, tmd, std, rndd, vsd };
        fl_h8_frame_in_t fi1, fi2; memset(&fi1, 0, sizeof(fi1));
        fi1.fs = FS_TEST; fi1.block_ctl = BLK; fi1.base_inc = (uint32_t)((220.0 / FS_TEST) * 4294967296.0);
        fi1.vel01 = 0.85f; fi1.note = 57.0f; fi1.gate = 1; fi1.amp0 = 0.8f; fi1.amp1 = 0.8f; fi1.vfs_scale = 1.0f;
        fi2 = fi1; fi2.base_inc = (uint32_t)((440.0 / FS_TEST) * 4294967296.0); fi2.note = 69.0f;
        float pre[FL_H8_NOP * 2u * BLK];
        memset(pre, 0, sizeof(pre));
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_hyper8_render_f32(&cfg, &fi1, &vio1, pre, 2u * BLK, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_hyper8_render_f32(&cfg, &fi2, &vio2, pre, 2u * BLK, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_hyper8_render_f32(&cfg, &fi1, &viod, pre, 2u * BLK, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(vs1); free(vs2); free(vsd);
        RUN_END("HYPER8");
    }
    {
        /* 46. MODULAR-X */
        RUN_BEGIN("MODULAR-X", 0, 64, 52, 64, 92, 48, 32, 64);
        fl_modx_cfg_t mcfg; memset(&mcfg, 0, sizeof(mcfg));
        mcfg.active = 1u; mcfg.svf_mode = FL_MODX_FLT_SVF_LP;
        mcfg.vco1_oct = 2u; mcfg.vco2_oct = 2u; mcfg.vco3_oct = 1u;
        fl_modx_voice_t *v1 = (fl_modx_voice_t *)calloc(1, sizeof(*v1));
        fl_modx_voice_t *v2 = (fl_modx_voice_t *)calloc(1, sizeof(*v2));
        fl_modx_voice_t *vd = (fl_modx_voice_t *)calloc(1, sizeof(*vd));
        fl_modx_note_on(v1, 0u, 108u, 57u, 1u, 1);
        fl_modx_note_on(v2, 1u, 108u, 69u, 2u, 1);
        fl_modx_note_on(vd, 0u, 108u, 57u, 1u, 1);
        fl_modx_frame_in_t mi1, mi2; memset(&mi1, 0, sizeof(mi1));
        mi1.fs = FS_TEST; mi1.base_inc = (uint32_t)((220.0 / FS_TEST) * 4294967296.0);
        mi1.amp0 = 0.8f; mi1.amp1 = 0.8f; mi1.vfs_scale = 1.0f; mi1.bpm = 120.0f; mi1.act_v = 1u; mi1.note = 57;
        memcpy(mi1.p, in1.p, sizeof(mi1.p));
        mi2 = mi1; mi2.base_inc = (uint32_t)((440.0 / FS_TEST) * 4294967296.0); mi2.vi = 1u; mi2.note = 69;
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_modx_render_f32(v1, &mcfg, &mi1, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_modx_render_f32(v2, &mcfg, &mi2, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_modx_render_f32(vd, &mcfg, &mi1, ld + b * BLK, rd + b * BLK, BLK);
        }
        free(v1); free(v2); free(vd);
        RUN_END("MODULAR-X");
    }

    free(l1); free(r1); free(l2); free(r2); free(ld); free(rd);
    printf("\nFL_ORIG_KERNELS_STANDALONE (65 MODULES): %s (%d failures)\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
