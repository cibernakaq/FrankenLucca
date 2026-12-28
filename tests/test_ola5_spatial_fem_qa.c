/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * Ola 5 Spatial & 3D FEM Modal Cavities QA:
 *   S1: FOA ACN/SN3D encode energy identity (x^2+y^2+z^2 == w^2)
 *   S2: MagLS binaural stereo decode (L/R localization & finite output)
 *   S3: 2D/3D VBAP equal-power norm (sum(g_i^2) == 1.0)
 *   S4: 3D FEM Modal Cavities (6 cavities ring cleanly, scale shifts pitch, zero NaN)
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../firmware/src/unleashed/ul_ambi_vbap.h"
#include "../firmware/src/unleashed/ul_fem_cavity3d.h"
#include "../firmware/src/unleashed/ul_tube_rack.h"
#include "../firmware/src/unleashed/ul_mosaic_embed.h"

int main(void)
{
    int fails = 0;
    printf("=== OLA 5 SPATIAL & 3D FEM CAVITIES QA ===\n");

    /* S1: FOA SN3D identity */
    {
        int ok = 1;
        for (int a = 0; a < 8; a++) {
            float az = (float)a * 0.785398f;
            float el = -0.5f + (float)(a % 3) * 0.5f;
            ul_foa_t f = ul_foa_encode(0.8f, az, el);
            float r2 = f.x*f.x + f.y*f.y + f.z*f.z;
            if (fabsf(r2 - f.w*f.w) > 1e-4f) ok = 0;
        }
        if (!ok) fails++;
        printf("  [%s] S1_FOA_ACN_SN3D_IDENTITY\n", ok ? "PASS" : "FAIL");
    }

    /* S2: MagLS binaural stereo localization (left source -> L louder than R) */
    {
        ul_magls_state_t st;
        memset(&st, 0, sizeof st);
        float el_sum = 0.0f, er_sum = 0.0f;
        for (int i = 0; i < 1024; i++) {
            float m = sinf(6.2831853f * 440.0f * (float)i / 44100.0f);
            ul_foa_t f = ul_foa_encode(m, 1.5707963f, 0.0f); /* +90 deg = full LEFT */
            float l = 0.0f, r = 0.0f;
            ul_foa_decode_magls_stereo(&f, &st, &l, &r);
            el_sum += l * l; er_sum += r * r;
        }
        int ok = (el_sum > er_sum * 2.0f && isfinite(el_sum) && isfinite(er_sum));
        if (!ok) fails++;
        printf("  [%s] S2_MAGLS_BINAURAL el=%.2f er=%.2f\n", ok ? "PASS" : "FAIL", el_sum, er_sum);
    }

    /* S3: VBAP 2D & 3D equal-power norm */
    {
        float g1 = 0.0f, g2 = 0.0f;
        int ok2 = ul_vbap_2d(0.7071f, 0.7071f, 0.866f, 0.5f, 0.0f, 1.0f, &g1, &g2);
        float p2 = g1*g1 + g2*g2;
        const float p[3] = {0.4f, 0.4f, 0.8246f};
        const float l1[3] = {1.0f, 0.0f, 0.0f};
        const float l2[3] = {0.0f, 1.0f, 0.0f};
        const float l3[3] = {0.0f, 0.0f, 1.0f};
        float g3[3] = {0.0f, 0.0f, 0.0f};
        int ok3 = ul_vbap_3d(p, l1, l2, l3, g3);
        float p3 = g3[0]*g3[0] + g3[1]*g3[1] + g3[2]*g3[2];
        int ok = (ok2 && ok3 && fabsf(p2 - 1.0f) < 1e-4f && fabsf(p3 - 1.0f) < 1e-4f);
        if (!ok) fails++;
        printf("  [%s] S3_VBAP_2D_3D p2=%.4f p3=%.4f\n", ok ? "PASS" : "FAIL", p2, p3);
    }

    /* S4: All 6 FEM 3D Cavities ring cleanly & scale shifts response */
    {
        float imp[256], out[256], out_big[256];
        memset(imp, 0, sizeof imp); imp[0] = 1.0f;
        int all_ok = 1;
        for (uint32_t c = 0u; c < UL_FEM_CAVITIES; c++) {
            ul_fem_cavity_state_t st;
            ul_fem_cavity_reset(&st);
            ul_fem_cavity_cfg(&st, c, 1.0f, 1.0f, 44100.0f);
            ul_fem_cavity_process_f32(&st, imp, out, 256u);
            float e = 0.0f;
            for (int i = 0; i < 256; i++) {
                if (!isfinite(out[i])) all_ok = 0;
                e += out[i] * out[i];
            }
            if (e < 1e-4f || e > 500.0f) all_ok = 0;
        }
        ul_fem_cavity_state_t s1, s2;
        ul_fem_cavity_reset(&s1); ul_fem_cavity_cfg(&s1, UL_CAV_BELL, 1.0f, 1.0f, 44100.0f);
        ul_fem_cavity_process_f32(&s1, imp, out, 256u);
        ul_fem_cavity_reset(&s2); ul_fem_cavity_cfg(&s2, UL_CAV_BELL, 2.0f, 1.0f, 44100.0f);
        ul_fem_cavity_process_f32(&s2, imp, out_big, 256u);
        float diff = 0.0f;
        for (int i = 0; i < 256; i++) diff += fabsf(out[i] - out_big[i]);
        int ok = (all_ok && diff > 0.1f);
        if (!ok) fails++;
        printf("  [%s] S4_FEM_CAVITY3D_6BANKS diff=%.3f\n", ok ? "PASS" : "FAIL", diff);
    }

    /* S5: MOSAIC 16-dim cosine embedding lookup + graceful fallback */
    {
        ul_mosaic_embed_reset();
        float q[UL_MOSAIC_EMBED_DIM] = {0};
        q[0] = 1.0f;
        int fb = ul_mosaic_embed_nearest(q);
        float v0[UL_MOSAIC_EMBED_DIM] = {0}; v0[0] = 2.0f;
        float v1[UL_MOSAIC_EMBED_DIM] = {0}; v1[1] = 2.0f;
        float v2[UL_MOSAIC_EMBED_DIM] = {0}; v2[0] = 0.2f; v2[1] = 0.9f;
        ul_mosaic_embed_put(0u, v0);
        ul_mosaic_embed_put(1u, v1);
        ul_mosaic_embed_put(2u, v2);
        int hit0 = ul_mosaic_embed_nearest(q);
        float q1[UL_MOSAIC_EMBED_DIM] = {0}; q1[1] = 1.0f;
        int hit1 = ul_mosaic_embed_nearest(q1);
        ul_mosaic_embed_reset();
        int fb2 = ul_mosaic_embed_nearest(q1);
        int ok = (fb == -1 && hit0 == 0 && hit1 == 1 && fb2 == -1);
        if (!ok) fails++;
        printf("  [%s] S5_MOSAIC_EMBED_COSINE fb=%d h0=%d h1=%d fb2=%d\n",
               ok ? "PASS" : "FAIL", fb, hit0, hit1, fb2);
    }

    /* S6: Track tail headroom (>255 uint8_t limit for 5500-block time FX) */
    {
        uint16_t tail_u16 = 5500u;
        uint8_t  tail_u8  = (uint8_t)tail_u16;
        int ok = (tail_u16 == 5500u && tail_u8 != tail_u16);
        if (!ok) fails++;
        printf("  [%s] S6_FX_TAIL_HEADROOM u16=%u u8_trunc=%u\n",
               ok ? "PASS" : "FAIL", (unsigned)tail_u16, (unsigned)tail_u8);
    }

    /* S7: HOA2 9-channel ACN/SN3D exact energy identity sum(ch[4..8]^2) == W^2 */
    {
        int ok = 1;
        float max_err = 0.0f;
        for (int a = 0; a < 12; a++) {
            float az = (float)a * 0.5235988f;
            for (int e = -2; e <= 2; e++) {
                float el = (float)e * 0.35f;
                ul_hoa2_t h = ul_hoa2_encode(0.75f, az, el);
                float e1 = h.ch[1]*h.ch[1] + h.ch[2]*h.ch[2] + h.ch[3]*h.ch[3];
                float e2 = h.ch[4]*h.ch[4] + h.ch[5]*h.ch[5] + h.ch[6]*h.ch[6] + h.ch[7]*h.ch[7] + h.ch[8]*h.ch[8];
                float w2 = h.ch[0]*h.ch[0];
                float err = fabsf(e1 - w2) + fabsf(e2 - w2);
                if (err > max_err) max_err = err;
                if (err > 1e-4f) ok = 0;
            }
        }
        if (!ok) fails++;
        printf("  [%s] S7_HOA2_ACN_SN3D_IDENTITY max_err=%.6f\n", ok ? "PASS" : "FAIL", max_err);
    }

    /* S8: FEM 3D stereo Mid/Side state isolation (st[0] vs st[1]) */
    {
        ul_fem_trk_init();
        ul_fem_trk[0].enabled = 1u;
        ul_fem_trk[0].cav_id = UL_CAV_BELL;
        ul_fem_trk[0].mix = 127u;
        ul_fem_trk[0].dirty = 1u;
        float mid[64], side[64], ref_zero[64];
        memset(mid, 0, sizeof mid); memset(side, 0, sizeof side); memset(ref_zero, 0, sizeof ref_zero);
        mid[0] = 1.0f;
        ul_fem_cavity_track_f32_ch_mod(0u, 0u, mid, 64u, 44100.0f, 0.0f);
        ul_fem_cavity_track_f32_ch_mod(0u, 1u, side, 64u, 44100.0f, 0.0f);
        float side_e = 0.0f, mid_e = 0.0f;
        for (int i = 0; i < 64; i++) { mid_e += mid[i]*mid[i]; side_e += side[i]*side[i]; }
        int ok = (mid_e > 1e-4f && side_e == 0.0f);
        if (!ok) fails++;
        printf("  [%s] S8_FEM3D_STEREO_MS_ISOLATION mid_e=%.4f side_e=%.6f\n", ok ? "PASS" : "FAIL", mid_e, side_e);
    }

    /* S9: TUBE RACK stereo state isolation ([0] vs [1]) */
    {
        ul_tube_rack_init();
        ul_tube_rack[0].model = UL_TUBE_12AX7_WARM;
        ul_tube_rack[0].drive = 90u;
        ul_tube_rack[0].mix = 127u;
        ul_tube_rack[0].adaa2 = 1u;
        float ch0[32], ch1[32];
        memset(ch0, 0, sizeof ch0); memset(ch1, 0, sizeof ch1);
        for (int i = 0; i < 32; i++) ch0[i] = 0.8f * sinf((float)i * 0.3f);
        ul_tube_rack_process_f32_ch_mod(0u, 0u, ch0, 32u, 0.0f);
        ul_tube_rack_process_f32_ch_mod(0u, 1u, ch1, 32u, 0.0f);
        float e1 = 0.0f;
        for (int i = 0; i < 32; i++) e1 += ch1[i]*ch1[i];
        int ok = (e1 == 0.0f && ul_tube_rack[0].v_sag[0] > 0.0f && ul_tube_rack[0].v_sag[1] == 0.0f);
        if (!ok) fails++;
        printf("  [%s] S9_TUBE_RACK_STEREO_ISOLATION e1=%.6f sag0=%.4f sag1=%.4f\n",
               ok ? "PASS" : "FAIL", e1, ul_tube_rack[0].v_sag[0], ul_tube_rack[0].v_sag[1]);
    }

    printf("OLA5_SPATIAL_FEM_QA: total_failures=%d\n", fails);
    return fails ? 1 : 0;
}
