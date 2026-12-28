/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.31 CROSS-MORPH — Real-time Same-Engine & Cross-Engine Morphing Implementation.
 * Portable C11 float32, zero heap, zero locks, zero Android/Windows headers.
 */
#ifndef UNLEASHED_UL_CROSS_MORPH_C
#define UNLEASHED_UL_CROSS_MORPH_C

#include "ul_cross_morph.h"
#include "dsp_float.h"

/* 3 staggered crossover freqs for SPEC-BAND: 220 Hz, 880 Hz, 3200 Hz (at 44.1 kHz) */
static const float UL_XM_XOVER_HZ[3] = { 220.0f, 880.0f, 3200.0f };

/* 16 Bark-spaced center frequencies for WASSER-OT (100 Hz .. 9.6 kHz) */
static const float UL_XM_BARK_HZ[UL_XM_N_BARK] = {
    105.0f, 165.0f, 240.0f, 330.0f, 440.0f, 570.0f, 720.0f, 900.0f,
    1120.0f, 1400.0f, 1750.0f, 2200.0f, 2800.0f, 3650.0f, 4900.0f, 7200.0f
};

/* 12 vocal/formant-friendly bands for CROSS-VOC (140 Hz .. 6.8 kHz) */
static const float UL_XM_VOC_HZ[UL_XM_N_VOC] = {
    140.0f, 230.0f, 350.0f, 520.0f, 740.0f, 1020.0f,
    1380.0f, 1850.0f, 2480.0f, 3300.0f, 4500.0f, 6400.0f
};

static inline float ul_xm_flush(float x)
{
    if (!(x == x) || x > 32.0f || x < -32.0f) return 0.0f;
    return (x < 1e-18f && x > -1e-18f) ? 0.0f : x;
}

static void ul_xmorph_reset_filters(void)
{
    memset(ul_xmorph.sb_lp1, 0, sizeof(ul_xmorph.sb_lp1));
    memset(ul_xmorph.sb_lp2, 0, sizeof(ul_xmorph.sb_lp2));
    memset(ul_xmorph.ot_bp1, 0, sizeof(ul_xmorph.ot_bp1));
    memset(ul_xmorph.ot_lp1, 0, sizeof(ul_xmorph.ot_lp1));
    memset(ul_xmorph.ot_env, 0, sizeof(ul_xmorph.ot_env));
    memset(ul_xmorph.ot_g_l, 0, sizeof(ul_xmorph.ot_g_l));
    memset(ul_xmorph.ot_g_r, 0, sizeof(ul_xmorph.ot_g_r));
    memset(ul_xmorph.ot_bp_s, 0, sizeof(ul_xmorph.ot_bp_s));
    memset(ul_xmorph.ot_lp_s, 0, sizeof(ul_xmorph.ot_lp_s));
    memset(ul_xmorph.vc_bp, 0, sizeof(ul_xmorph.vc_bp));
    memset(ul_xmorph.vc_lp, 0, sizeof(ul_xmorph.vc_lp));
    memset(ul_xmorph.vc_env, 0, sizeof(ul_xmorph.vc_env));
    memset(ul_xmorph.vc_gain, 0, sizeof(ul_xmorph.vc_gain));
}

static void ul_xmorph_configure(uint8_t en, uint8_t ta, uint8_t tb, uint8_t mode,
                                uint8_t traj, uint8_t mirror, uint8_t pos,
                                uint8_t rate, uint8_t depth)
{
    uint8_t prev_mode = ul_xmorph.mode;
    uint8_t prev_en = ul_xmorph.enabled;
    ul_xmorph.enabled = en ? 1u : 0u;
    ul_xmorph.trk_a = (uint8_t)(ta % NTRK);
    ul_xmorph.trk_b = (uint8_t)(tb % NTRK);
    ul_xmorph.mode = (uint8_t)(mode % UL_XM_N_MODES);
    ul_xmorph.traj = (uint8_t)(traj % UL_XM_N_TRAJ);
    ul_xmorph.midi_mirror = mirror ? 1u : 0u;
    ul_xmorph.pos_u8 = pos > 127u ? 127u : pos;
    ul_xmorph.rate_u8 = rate > 127u ? 127u : rate;
    ul_xmorph.depth_u8 = depth > 127u ? 127u : depth;
    if (ul_xmorph.mode != prev_mode || (!prev_en && ul_xmorph.enabled)) {
        ul_xmorph_reset_filters();
    }
    if (!ul_xmorph.enabled) {
        ul_xmorph.cur_pos = (float)ul_xmorph.pos_u8 * (1.0f / 127.0f);
    }
}

static float ul_xmorph_step_pos(uint32_t n)
{
    float dt = (float)n * (1.0f / (float)FS);
    float r01 = (float)ul_xmorph.rate_u8 * (1.0f / 127.0f);
    /* Musical cycle speed: 0.06 Hz .. 3.5 Hz */
    float hz = 0.06f * fm_exp2f(r01 * 5.87f);
    float d01 = (float)ul_xmorph.depth_u8 * (1.0f / 127.0f);
    float raw = 0.0f;

    switch (ul_xmorph.traj) {
    case UL_XM_TRAJ_PINGPONG:
        ul_xmorph.osc_ph += hz * dt;
        while (ul_xmorph.osc_ph >= 1.0f) ul_xmorph.osc_ph -= 1.0f;
        raw = (ul_xmorph.osc_ph < 0.5f) ? (ul_xmorph.osc_ph * 2.0f) : (2.0f - ul_xmorph.osc_ph * 2.0f);
        break;
    case UL_XM_TRAJ_SINE:
        ul_xmorph.osc_ph += hz * dt;
        while (ul_xmorph.osc_ph >= 1.0f) ul_xmorph.osc_ph -= 1.0f;
        raw = 0.5f - 0.5f * fm_cosf(FM_TWO_PI * ul_xmorph.osc_ph);
        break;
    case UL_XM_TRAJ_NOTE_ABA:
        if (ul_xmorph.note_active) {
            float nhz = 0.15f * fm_exp2f(r01 * 4.2f);
            ul_xmorph.note_ph += nhz * dt;
            if (ul_xmorph.note_ph >= 1.0f) {
                ul_xmorph.note_ph = 1.0f;
                ul_xmorph.note_active = 0u;
            }
            /* Smooth A -> B -> A bell trajectory returning cleanly to A */
            raw = fm_sinf(FM_PI * ul_xmorph.note_ph);
        } else {
            raw = 0.0f;
        }
        break;
    default: /* MANUAL */
        raw = (float)ul_xmorph.pos_u8 * (1.0f / 127.0f);
        break;
    }

    float xm_smat = ul_smat_xmorph_off[ul_xmorph.trk_a % NTRK];
    float tgt = fm_clampf(raw * d01 + xm_smat, 0.0f, 1.0f);
    /* Smooth ~15 ms block slew */
    ul_xmorph.cur_pos += (tgt - ul_xmorph.cur_pos) * 0.22f;
    ul_xmorph.cur_pos = fm_clampf(ul_xmorph.cur_pos, 0.0f, 1.0f);
    return ul_xmorph.cur_pos;
}

/* Process one block of stereo A + B -> M (overwrites out_l, out_r) */
static void ul_xmorph_process_block(const float *al, const float *ar,
                                    const float *bl, const float *br,
                                    float *out_l, float *out_r, uint32_t n)
{
    uint32_t i, k, ch;
    float p0 = ul_xmorph.cur_pos;
    float p1 = ul_xmorph_step_pos(n);
    float dp = (p1 - p0) / (float)(n ? n : 1u);

    if (ul_xmorph.mode == UL_XM_MODE_EQPOWER) {
        float pos = p0;
        for (i = 0u; i < n; i++) {
            float ga = fm_cosf(pos * (FM_PI * 0.5f));
            float gb = fm_sinf(pos * (FM_PI * 0.5f));
            out_l[i] = al[i] * ga + bl[i] * gb;
            out_r[i] = ar[i] * ga + br[i] * gb;
            pos += dp;
        }
        return;
    }

    if (ul_xmorph.mode == UL_XM_MODE_SPECBAND) {
        /* 4-band staggered crossover: high air transitions earliest, lows transition last
         * creating a remarkably organic instrument transformation! */
        float c[3];
        for (k = 0u; k < 3u; k++)
            c[k] = fm_clampf(1.0f - fm_exp2f(-FM_TWO_PI * UL_XM_XOVER_HZ[k] * (1.442695f / (float)FS)), 0.01f, 0.92f);
        /* Stagger centers: [0=lows, 1=lo-mid, 2=hi-mid, 3=air] */
        float pos = p0;
        for (i = 0u; i < n; i++) {
            float out_ch[2] = { 0.0f, 0.0f };
            float in_s[2][2] = { { al[i], ar[i] }, { bl[i], br[i] } };
            /* Band-specific equal-power positions (air morphs first, sub stays grounded longer) */
            float bp[4];
            bp[0] = fm_clampf(pos * 1.45f - 0.45f, 0.0f, 1.0f);
            bp[1] = fm_clampf(pos * 1.35f - 0.22f, 0.0f, 1.0f);
            bp[2] = fm_clampf(pos * 1.35f - 0.08f, 0.0f, 1.0f);
            bp[3] = fm_clampf(pos * 1.45f,         0.0f, 1.0f);
            for (ch = 0u; ch < 2u; ch++) {
                float ba[4], bb[4];
                float sa = in_s[0][ch], sb = in_s[1][ch];
                for (k = 0u; k < 3u; k++) {
                    ul_xmorph.sb_lp1[0][ch][k] = ul_xm_flush(ul_xmorph.sb_lp1[0][ch][k] + c[k] * (sa - ul_xmorph.sb_lp1[0][ch][k]));
                    ul_xmorph.sb_lp2[0][ch][k] = ul_xm_flush(ul_xmorph.sb_lp2[0][ch][k] + c[k] * (ul_xmorph.sb_lp1[0][ch][k] - ul_xmorph.sb_lp2[0][ch][k]));
                    ul_xmorph.sb_lp1[1][ch][k] = ul_xm_flush(ul_xmorph.sb_lp1[1][ch][k] + c[k] * (sb - ul_xmorph.sb_lp1[1][ch][k]));
                    ul_xmorph.sb_lp2[1][ch][k] = ul_xm_flush(ul_xmorph.sb_lp2[1][ch][k] + c[k] * (ul_xmorph.sb_lp1[1][ch][k] - ul_xmorph.sb_lp2[1][ch][k]));
                }
                ba[0] = ul_xmorph.sb_lp2[0][ch][0];
                ba[1] = ul_xmorph.sb_lp2[0][ch][1] - ba[0];
                ba[2] = ul_xmorph.sb_lp2[0][ch][2] - ul_xmorph.sb_lp2[0][ch][1];
                ba[3] = sa - ul_xmorph.sb_lp2[0][ch][2];
                bb[0] = ul_xmorph.sb_lp2[1][ch][0];
                bb[1] = ul_xmorph.sb_lp2[1][ch][1] - bb[0];
                bb[2] = ul_xmorph.sb_lp2[1][ch][2] - ul_xmorph.sb_lp2[1][ch][1];
                bb[3] = sb - ul_xmorph.sb_lp2[1][ch][2];
                float acc = 0.0f;
                for (k = 0u; k < 4u; k++) {
                    float ga = fm_cosf(bp[k] * (FM_PI * 0.5f));
                    float gb = fm_sinf(bp[k] * (FM_PI * 0.5f));
                    acc += ba[k] * ga + bb[k] * gb;
                }
                out_ch[ch] = acc;
            }
            out_l[i] = out_ch[0];
            out_r[i] = out_ch[1];
            pos += dp;
        }
        return;
    }

    if (ul_xmorph.mode == UL_XM_MODE_WASSEROT) {
        /* 16-band Bark optimal-transport spectral morph:
         * Computes cumulative spectral energy quantile mass of A and B, then warps
         * spectral envelope brightness smoothly along the Wasserstein barycenter! */
        float q_inv = 0.50f;
        float pos = p1;
        float tot_a = 1e-6f, tot_b = 1e-6f;
        float f_k[UL_XM_N_BARK];
        for (k = 0u; k < UL_XM_N_BARK; k++) {
            float fc = UL_XM_BARK_HZ[k];
            f_k[k] = fm_clampf(2.0f * fm_sinf(FM_PI * fc * (1.0f / (float)FS)), 0.01f, 0.78f);
            tot_a += ul_xmorph.ot_env[0][k];
            tot_b += ul_xmorph.ot_env[1][k];
        }
        /* Compute normalized barycenter spectral tilt per band */
        float cdf_a[UL_XM_N_BARK], cdf_b[UL_XM_N_BARK];
        float ca = 0.0f, cb = 0.0f;
        for (k = 0u; k < UL_XM_N_BARK; k++) {
            ca += ul_xmorph.ot_env[0][k] / tot_a;
            cb += ul_xmorph.ot_env[1][k] / tot_b;
            cdf_a[k] = ca;
            cdf_b[k] = cb;
        }
        float ga_b[UL_XM_N_BARK], gb_b[UL_XM_N_BARK];
        float cos_p = fm_cosf(pos * (FM_PI * 0.5f));
        float sin_p = fm_sinf(pos * (FM_PI * 0.5f));
        for (k = 0u; k < UL_XM_N_BARK; k++) {
            /* Transport factor shifts energy smoothly across Bark centroid matching CDF */
            float da = cdf_a[k] - cdf_b[k];
            float ot_pos = fm_clampf(pos + 0.55f * (1.0f - (float)k * (1.0f / 15.0f)) * da * (4.0f * pos * (1.0f - pos)), 0.0f, 1.0f);
            ga_b[k] = fm_cosf(ot_pos * (FM_PI * 0.5f));
            gb_b[k] = fm_sinf(ot_pos * (FM_PI * 0.5f));
        }

        for (i = 0u; i < n; i++) {
            float sa_l = al[i], sa_r = ar[i], sb_l = bl[i], sb_r = br[i];
            float acc_l = 0.0f, acc_r = 0.0f;
            float res_al = sa_l, res_ar = sa_r, res_bl = sb_l, res_br = sb_r;
            for (k = 0u; k < UL_XM_N_BARK; k++) {
                float f = f_k[k];
                float in_arr[2][2] = { { sa_l, sa_r }, { sb_l, sb_r } };
                float ybp[2][2];
                for (uint32_t s = 0u; s < 2u; s++) {
                    for (ch = 0u; ch < 2u; ch++) {
                        float lp = ul_xmorph.ot_lp_s[s][ch][k];
                        float bp = ul_xmorph.ot_bp_s[s][ch][k];
                        float hp = in_arr[s][ch] - lp - q_inv * bp;
                        bp += f * hp;
                        lp += f * bp;
                        ul_xmorph.ot_bp_s[s][ch][k] = ul_xm_flush(bp);
                        ul_xmorph.ot_lp_s[s][ch][k] = ul_xm_flush(lp);
                        ybp[s][ch] = bp * 0.36f;
                    }
                    float m0 = ybp[s][0] < 0.0f ? -ybp[s][0] : ybp[s][0];
                    float m1 = ybp[s][1] < 0.0f ? -ybp[s][1] : ybp[s][1];
                    float mag = 0.5f * (m0 + m1);
                    ul_xmorph.ot_env[s][k] = ul_xm_flush(ul_xmorph.ot_env[s][k] + 0.015f * (mag - ul_xmorph.ot_env[s][k]));
                }
                acc_l += ybp[0][0] * ga_b[k] + ybp[1][0] * gb_b[k];
                acc_r += ybp[0][1] * ga_b[k] + ybp[1][1] * gb_b[k];
                res_al -= ybp[0][0] * 0.5f; res_ar -= ybp[0][1] * 0.5f;
                res_bl -= ybp[1][0] * 0.5f; res_br -= ybp[1][1] * 0.5f;
            }
            /* Blend filtered transport sum with small phase-clean residual so silence never colors */
            float dry_l = res_al * cos_p + res_bl * sin_p;
            float dry_r = res_ar * cos_p + res_br * sin_p;
            float eq_l = sa_l * cos_p + sb_l * sin_p;
            float eq_r = sa_r * cos_p + sb_r * sin_p;
            out_l[i] = 0.68f * (acc_l + dry_l * 0.45f) + 0.32f * eq_l;
            out_r[i] = 0.68f * (acc_r + dry_r * 0.45f) + 0.32f * eq_r;
        }
        return;
    }

    /* Mode 3: CROSS-VOC (12-band dual cross-vocoder: smoothly morphs carrier AND modulator envelope!) */
    {
        float pos = p1;
        float cos_p = fm_cosf(pos * (FM_PI * 0.5f));
        float sin_p = fm_sinf(pos * (FM_PI * 0.5f));
        /* Vocoder cross-imprint peaks at mid-position pos=0.5 for surreal hybrid instruments */
        float xvoc_wet = fm_sinf(pos * FM_PI);
        float f_v[UL_XM_N_VOC];
        for (k = 0u; k < UL_XM_N_VOC; k++)
            f_v[k] = fm_clampf(2.0f * fm_sinf(FM_PI * UL_XM_VOC_HZ[k] * (1.0f / (float)FS)), 0.01f, 0.72f);

        for (i = 0u; i < n; i++) {
            float sa_l = al[i], sa_r = ar[i], sb_l = bl[i], sb_r = br[i];
            float voc_l = 0.0f, voc_r = 0.0f;
            for (k = 0u; k < UL_XM_N_VOC; k++) {
                float f = f_v[k];
                float in_v[2][2] = { { sa_l, sa_r }, { sb_l, sb_r } };
                float ybp[2][2];
                for (uint32_t s = 0u; s < 2u; s++) {
                    for (ch = 0u; ch < 2u; ch++) {
                        float lp = ul_xmorph.vc_lp[s][ch][k];
                        float bp = ul_xmorph.vc_bp[s][ch][k];
                        float hp = in_v[s][ch] - lp - 0.35f * bp;
                        bp += f * hp;
                        lp += f * bp;
                        ul_xmorph.vc_bp[s][ch][k] = ul_xm_flush(bp);
                        ul_xmorph.vc_lp[s][ch][k] = ul_xm_flush(lp);
                        ybp[s][ch] = bp;
                    }
                    float m0 = ybp[s][0] < 0.0f ? -ybp[s][0] : ybp[s][0];
                    float m1 = ybp[s][1] < 0.0f ? -ybp[s][1] : ybp[s][1];
                    float mag = 0.5f * (m0 + m1);
                    float atk = (mag > ul_xmorph.vc_env[s][k]) ? 0.045f : 0.008f;
                    ul_xmorph.vc_env[s][k] = ul_xm_flush(ul_xmorph.vc_env[s][k] + atk * (mag - ul_xmorph.vc_env[s][k]));
                }
                /* Cross-imprint: carrier A shaped by env B + carrier B shaped by env A */
                float env_a = ul_xmorph.vc_env[0][k];
                float env_b = ul_xmorph.vc_env[1][k];
                float ga = fm_clampf(env_b * 3.8f, 0.0f, 2.2f);
                float gb = fm_clampf(env_a * 3.8f, 0.0f, 2.2f);
                voc_l += (ybp[0][0] * ga * cos_p + ybp[1][0] * gb * sin_p) * 0.42f;
                voc_r += (ybp[0][1] * ga * cos_p + ybp[1][1] * gb * sin_p) * 0.42f;
            }
            float eq_l = sa_l * cos_p + sb_l * sin_p;
            float eq_r = sa_r * cos_p + sb_r * sin_p;
            out_l[i] = eq_l * (1.0f - 0.65f * xvoc_wet) + fm_tanhf(voc_l) * (0.65f * xvoc_wet);
            out_r[i] = eq_r * (1.0f - 0.65f * xvoc_wet) + fm_tanhf(voc_r) * (0.65f * xvoc_wet);
        }
    }
}

#endif /* UNLEASHED_UL_CROSS_MORPH_C */
