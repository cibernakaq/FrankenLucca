/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Standalone C11 proof-of-isolation test for all 10 extracted original DSP kernels.
 * Includes ONLY firmware/src/fl_orig/ headers (zero core.h / dsp_float.h / ul_dsp_compat.h).
 * Verifies: -Wall -Wextra -Werror, 2 concurrent instances at 220/440 Hz, finite non-silent
 * stereo output, and deterministic repeatability. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fl_orig_dsp.h"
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
    if (rms < 1e-4f || pk > 4.0f) {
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
    printf("%-12s  rms220=%.4f  rms440=%.4f  %s\n", name, rms1, rms2, _f ? "FAIL" : "PASS"); \
    fails += _f; \
} while (0)

    /* 1. ITER-MOD */
    {
        RUN_BEGIN("ITER-MOD", 0, 64, 3, 24, 96, 80, 72, 64);
        fl_itm_voice_t v1, v2, vd;
        memset(&v1, 0, sizeof(v1)); memset(&v2, 0, sizeof(v2)); memset(&vd, 0, sizeof(vd));
        fl_itm_note_on(&v1, 57u, 108u); fl_itm_note_on(&v2, 69u, 108u); fl_itm_note_on(&vd, 57u, 108u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_itm_render_f32(&v1, &in1, 0.8f, 0.8f, 220.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_itm_render_f32(&v2, &in2, 0.8f, 0.8f, 440.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_itm_render_f32(&vd, &in1, 0.8f, 0.8f, 220.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        RUN_END("ITER-MOD");
    }

    /* 2. WASSERSTEIN */
    {
        RUN_BEGIN("WASSERSTEIN", 0, 2, 64, 80, 32, 0, 64, 64);
        fl_wst_voice_t v1, v2, vd;
        memset(&v1, 0, sizeof(v1)); memset(&v2, 0, sizeof(v2)); memset(&vd, 0, sizeof(vd));
        fl_wst_note_on(&v1, in1.p, FS_TEST, 57u, 108u, 123u);
        fl_wst_note_on(&v2, in2.p, FS_TEST, 69u, 108u, 456u);
        fl_wst_note_on(&vd, in1.p, FS_TEST, 57u, 108u, 123u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_wst_render_f32(&v1, &in1, 0.8f, 0.8f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_wst_render_f32(&v2, &in2, 0.8f, 0.8f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_wst_render_f32(&vd, &in1, 0.8f, 0.8f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        RUN_END("WASSERSTEIN");
    }

    /* 3. PHISEM */
    {
        RUN_BEGIN("PHISEM", 3, 48, 50, 28, 86, 64, 48, 86);
        fl_phs_voice_t v1, v2, vd;
        memset(&v1, 0, sizeof(v1)); memset(&v2, 0, sizeof(v2)); memset(&vd, 0, sizeof(vd));
        fl_phs_note_on(&v1, in1.p, FS_TEST, 57u, 108u, 101u);
        fl_phs_note_on(&v2, in2.p, FS_TEST, 69u, 108u, 202u);
        fl_phs_note_on(&vd, in1.p, FS_TEST, 57u, 108u, 101u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_phs_render_f32(&v1, &in1, 0.8f, 0.8f, 220.0f, 0.0f, 0.0f, 1.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_phs_render_f32(&v2, &in2, 0.8f, 0.8f, 440.0f, 0.0f, 0.0f, 1.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_phs_render_f32(&vd, &in1, 0.8f, 0.8f, 220.0f, 0.0f, 0.0f, 1.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        RUN_END("PHISEM");
    }

    /* 4. PORT-HAM */
    {
        RUN_BEGIN("PORT-HAM", 0, 72, 68, 56, 48, 24, 0, 88);
        fl_phm_voice_t v1, v2, vd;
        memset(&v1, 0, sizeof(v1)); memset(&v2, 0, sizeof(v2)); memset(&vd, 0, sizeof(vd));
        fl_phm_note_on(&v1, in1.p, 57u, 108u);
        fl_phm_note_on(&v2, in2.p, 69u, 108u);
        fl_phm_note_on(&vd, in1.p, 57u, 108u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_phm_render_f32(&v1, &in1, 0.8f, 0.8f, 220.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_phm_render_f32(&v2, &in2, 0.8f, 0.8f, 440.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_phm_render_f32(&vd, &in1, 0.8f, 0.8f, 220.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        RUN_END("PORT-HAM");
    }

    /* 5. QUANTUM */
    {
        RUN_BEGIN("QUANTUM", 1, 82, 50, 74, 52, 64, 48, 94);
        fl_qnt_voice_t v1, v2, vd;
        memset(&v1, 0, sizeof(v1)); memset(&v2, 0, sizeof(v2)); memset(&vd, 0, sizeof(vd));
        fl_qnt_note_on(&v1, in1.p, FS_TEST, 57u, 108u);
        fl_qnt_note_on(&v2, in2.p, FS_TEST, 69u, 108u);
        fl_qnt_note_on(&vd, in1.p, FS_TEST, 57u, 108u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_qnt_render_f32(&v1, &in1, 0.8f, 0.8f, 220.0f, 0.0f, 0.0f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_qnt_render_f32(&v2, &in2, 0.8f, 0.8f, 440.0f, 0.0f, 0.0f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_qnt_render_f32(&vd, &in1, 0.8f, 0.8f, 220.0f, 0.0f, 0.0f, ld + b * BLK, rd + b * BLK, BLK);
        }
        RUN_END("QUANTUM");
    }

    /* 6. MORPHO-RD */
    {
        RUN_BEGIN("MORPHO-RD", 0, 64, 54, 58, 76, 62, 34, 92);
        fl_mrd_voice_t v1, v2, vd;
        fl_mrd_ab_t ab1, ab2, abd;
        memset(&v1, 0, sizeof(v1)); memset(&v2, 0, sizeof(v2)); memset(&vd, 0, sizeof(vd));
        memset(&ab1, 0, sizeof(ab1)); memset(&ab2, 0, sizeof(ab2)); memset(&abd, 0, sizeof(abd));
        fl_mrd_note_on(&v1, &ab1, in1.p, FS_TEST, 57u, 108u, 88u, 0u, 64u);
        fl_mrd_note_on(&v2, &ab2, in2.p, FS_TEST, 69u, 108u, 88u, 0u, 64u);
        fl_mrd_note_on(&vd, &abd, in1.p, FS_TEST, 57u, 108u, 88u, 0u, 64u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_mrd_render_f32(&v1, &ab1, &in1, 0.8f, 0.8f, 220.0f, 0.0f, 0.0f, 88u, 0u, 64u, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_mrd_render_f32(&v2, &ab2, &in2, 0.8f, 0.8f, 440.0f, 0.0f, 0.0f, 88u, 0u, 64u, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_mrd_render_f32(&vd, &abd, &in1, 0.8f, 0.8f, 220.0f, 0.0f, 0.0f, 88u, 0u, 64u, ld + b * BLK, rd + b * BLK, BLK);
        }
        RUN_END("MORPHO-RD");
    }

    /* 7. TZFM-LPG */
    {
        RUN_BEGIN("TZFM-LPG", 3, 2, 32, 28, 62, 14, 0, 84);
        fl_tzfm_voice_t v1, v2, vd;
        memset(&v1, 0, sizeof(v1)); memset(&v2, 0, sizeof(v2)); memset(&vd, 0, sizeof(vd));
        fl_tzfm_note_on(&v1, in1.p, 0u, 108u);
        fl_tzfm_note_on(&v2, in2.p, 1u, 108u);
        fl_tzfm_note_on(&vd, in1.p, 0u, 108u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_tzfm_render_f32(&v1, &in1, 0u, 220.0f / FS_TEST, 0.7f, 0.8f, 0.8f, 0.9f, 0.35f, 0.0f, 0.0f, 0, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_tzfm_render_f32(&v2, &in2, 1u, 440.0f / FS_TEST, 0.7f, 0.8f, 0.8f, 0.9f, 0.35f, 0.0f, 0.0f, 0, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_tzfm_render_f32(&vd, &in1, 0u, 220.0f / FS_TEST, 0.7f, 0.8f, 0.8f, 0.9f, 0.35f, 0.0f, 0.0f, 0, ld + b * BLK, rd + b * BLK, BLK);
        }
        RUN_END("TZFM-LPG");
    }

    /* 8. WIND-BOW */
    {
        RUN_BEGIN("WIND-BOW", 0, 84, 36, 32, 24, 86, 72, 40);
        fl_wb_voice_t v1, v2, vd;
        memset(&v1, 0, sizeof(v1)); memset(&v2, 0, sizeof(v2)); memset(&vd, 0, sizeof(vd));
        fl_wb_note_on(&v1, in1.p, 220.0f, 108u, 777u);
        fl_wb_note_on(&v2, in2.p, 440.0f, 108u, 888u);
        fl_wb_note_on(&vd, in1.p, 220.0f, 108u, 777u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_wb_render_f32(&v1, &in1, 0u, 220.0f, 0.0f, 0.0f, 0.0f, 0.8f, 0.8f, 0.7f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_wb_render_f32(&v2, &in2, 1u, 440.0f, 0.0f, 0.0f, 0.0f, 0.8f, 0.8f, 0.7f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_wb_render_f32(&vd, &in1, 0u, 220.0f, 0.0f, 0.0f, 0.0f, 0.8f, 0.8f, 0.7f, ld + b * BLK, rd + b * BLK, BLK);
        }
        RUN_END("WIND-BOW");
    }

    /* 9. TEXTURA */
    {
        RUN_BEGIN("TEXTURA", 0, 64, 24, 76, 72, 48, 54, 82);
        fl_tx_voice_t v1, v2, vd;
        memset(&v1, 0, sizeof(v1)); memset(&v2, 0, sizeof(v2)); memset(&vd, 0, sizeof(vd));
        fl_tx_note_on(&v1, in1.p, FS_TEST, 57u, 333u);
        fl_tx_note_on(&v2, in2.p, FS_TEST, 69u, 444u);
        fl_tx_note_on(&vd, in1.p, FS_TEST, 57u, 333u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_tx_render_f32(&v1, &in1, 220.0f, 0.0f, 0.0f, 0.8f, 0.8f, 0.7f, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_tx_render_f32(&v2, &in2, 440.0f, 0.0f, 0.0f, 0.8f, 0.8f, 0.7f, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_tx_render_f32(&vd, &in1, 220.0f, 0.0f, 0.0f, 0.8f, 0.8f, 0.7f, ld + b * BLK, rd + b * BLK, BLK);
        }
        RUN_END("TEXTURA");
    }

    /* 10. RAVE-AI */
    {
        RUN_BEGIN("RAVE-AI", 0, 0, 6, 28, 92, 44, 4, 58);
        fl_rave_voice_t v1, v2, vd;
        memset(&v1, 0, sizeof(v1)); memset(&v2, 0, sizeof(v2)); memset(&vd, 0, sizeof(vd));
        fl_rave_note_on(&v1, in1.p, 0u, 108u, 555u);
        fl_rave_note_on(&v2, in2.p, 1u, 108u, 666u);
        fl_rave_note_on(&vd, in1.p, 0u, 108u, 555u);
        for (uint32_t b = 0u; b < N_BLOCKS; b++) {
            fl_rave_render_f32(&v1, &in1, NULL, 0u, 220.0f / FS_TEST, 0.0f, 0.0f, 0.9f, 0.8f, 0.8f, 0.4f, 1.0f, 0, l1 + b * BLK, r1 + b * BLK, BLK);
            fl_rave_render_f32(&v2, &in2, NULL, 1u, 440.0f / FS_TEST, 0.0f, 0.0f, 0.9f, 0.8f, 0.8f, 0.4f, 1.0f, 0, l2 + b * BLK, r2 + b * BLK, BLK);
            fl_rave_render_f32(&vd, &in1, NULL, 0u, 220.0f / FS_TEST, 0.0f, 0.0f, 0.9f, 0.8f, 0.8f, 0.4f, 1.0f, 0, ld + b * BLK, rd + b * BLK, BLK);
        }
        RUN_END("RAVE-AI");
    }

    free(l1); free(r1); free(l2); free(r2); free(ld); free(rd);
    printf("\nFL_ORIG_KERNELS_STANDALONE: %s (%d failures)\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
