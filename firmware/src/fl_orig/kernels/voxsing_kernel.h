/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance synthesis kernel: #54 LYRIC-VOX (v5.30 HNM-6F)
 * DDSP Harmonic-Plus-Noise Vocal & Lyric Synthesizer (72-harmonic SIMD bank,
 * Delattre-Liberman CV/VC locus transitions, 3-band stochastic noise, PSOLA WAV).
 * Zero dependency on core.h, dsp_float.h, ul_dsp_compat.h, or any GPL shell;
 * zero mutable static/global variables. */
#ifndef FL_ORIG_VOXSING_KERNEL_H
#define FL_ORIG_VOXSING_KERNEL_H

#include "../fl_orig_dsp.h"
#include "./voxsing_g2p_kernel.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_SING_NH 72u /* 18 groups of 4-lane SIMD harmonics */

enum {
    FL_SING_VXT_SOPR = 0,
    FL_SING_VXT_ALTO,
    FL_SING_VXT_TENR,
    FL_SING_VXT_BASS,
    FL_SING_VXT_CHLD,
    FL_SING_VXT_ROBT,
    FL_SING_VXT_CYBG,
    FL_SING_VXT_BARITN,
    FL_SING_VXT_CONTRL,
    FL_SING_VXT_MONSTR,
    FL_SING_VXT_SPECTR,
    FL_SING_VXT_N
};

static const uint16_t FL_SING_TRACT_SCL[FL_SING_VXT_N] = {
    300u, 274u, 248u, 218u, 336u, 256u, 358u,
    232u, 260u, 172u, 316u
};
static const uint16_t FL_SING_TRACT_BW[FL_SING_VXT_N] = {
    244u, 256u, 260u, 268u, 236u, 144u, 132u,
    264u, 262u, 304u, 118u
};

typedef struct {
    uint16_t f[4];
    uint16_t b[4];
    int8_t   g_db[4];
    uint8_t  av;
    uint8_t  af;
    uint8_t  ah;
    uint8_t  nas;
    uint8_t  fric_band;
    uint8_t  locus_grp;
    uint8_t  trans_ms;
} fl_sing_ph_def_t;

static const fl_sing_ph_def_t FL_SING_PH_TBL[FL_SPH_N_PHON] = {
    /* FL_SPH_SIL     */ {{ 500,1500,2500,3500}, { 80,100,140,220}, {  0, -8,-16,-24},  0,  0,  0,  0, 0, 0, 10 },
    /* FL_SPH_STOP_VL */ {{ 320,1400,2400,3400}, { 90,120,160,220}, {  0, -8,-16,-24},  0,  0,  0,  0, 0, 0,  8 },
    /* FL_SPH_STOP_V  */ {{ 220,1100,2300,3300}, { 80,110,150,220}, {  0,-18,-26,-32}, 10,  0,  0,  0, 0, 0,  8 },
    /* Vowels */
    /* FL_SPH_AA      */ {{ 730,1090,2440,3400}, { 70, 90,125,200}, {  0, -2,-12,-18}, 60,  0,  0,  0, 0, 0, 42 },
    /* FL_SPH_AE      */ {{ 660,1720,2410,3500}, { 68, 90,125,200}, {  0, -2,-10,-18}, 60,  0,  0,  0, 0, 0, 42 },
    /* FL_SPH_EH      */ {{ 530,1840,2480,3500}, { 62, 88,125,200}, {  0, -1, -7,-15}, 60,  0,  0,  0, 0, 0, 42 },
    /* FL_SPH_IY      */ {{ 280,2250,2960,3650}, { 55, 85,125,200}, {  0,  0, -5,-14}, 58,  0,  0,  0, 0, 0, 42 },
    /* FL_SPH_OH      */ {{ 520, 850,2410,3300}, { 65, 85,125,200}, {  0, -4,-20,-24}, 60,  0,  0,  0, 0, 0, 40 },
    /* FL_SPH_OO      */ {{ 300, 840,2240,3200}, { 55, 80,125,200}, {  0, -9,-24,-28}, 58,  0,  0,  0, 0, 0, 40 },
    /* FL_SPH_AH      */ {{ 640,1190,2390,3400}, { 68, 90,125,200}, {  0, -3,-14,-20}, 58,  0,  0,  0, 0, 0, 38 },
    /* FL_SPH_ER      */ {{ 440,1040,1680,3350}, { 62, 88,118,200}, {  0, -3, -6,-18}, 58,  0,  0,  0, 0, 6, 42 },
    /* FL_SPH_IH      */ {{ 390,1990,2550,3600}, { 58, 88,125,200}, {  0, -3, -8,-16}, 58,  0,  0,  0, 0, 0, 40 },
    /* FL_SPH_UH      */ {{ 440,1020,2240,3300}, { 62, 85,125,200}, {  0, -7,-22,-26}, 58,  0,  0,  0, 0, 0, 38 },
    /* FL_SPH_AO      */ {{ 570, 840,2410,3320}, { 68, 85,125,200}, {  0, -4,-18,-22}, 60,  0,  0,  0, 0, 0, 40 },
    /* FL_SPH_UW      */ {{ 290, 820,2200,3180}, { 55, 80,122,200}, {  0, -9,-24,-28}, 58,  0,  0,  0, 0, 0, 40 },
    /* Plosives */
    /* FL_SPH_P       */ {{ 240, 780,2150,3300}, { 90,140,200,240}, {  0,-10,-18,-24},  0, 22,  8,  0, 1, 1, 20 },
    /* FL_SPH_T       */ {{ 260,1850,2680,3550}, { 90,130,190,240}, {  0,-10,-16,-22},  0, 18,  8,  0, 3, 2, 20 },
    /* FL_SPH_K       */ {{ 250,2250,2450,3450}, { 90,125,185,240}, {  0, -8,-14,-22},  0, 22,  8,  0, 2, 3, 20 },
    /* FL_SPH_B       */ {{ 240, 780,2150,3300}, { 85,135,190,235}, {  0,-12,-20,-26}, 32, 14,  0,  0, 1, 1, 24 },
    /* FL_SPH_D       */ {{ 260,1850,2680,3500}, { 85,125,185,235}, {  0,-10,-16,-22}, 32, 16,  0,  0, 3, 2, 24 },
    /* FL_SPH_G       */ {{ 250,2250,2450,3400}, { 85,125,180,235}, {  0, -8,-14,-22}, 32, 16,  0,  0, 2, 3, 24 },
    /* Fricatives / affricates / aspirate */
    /* FL_SPH_F       */ {{ 320,1100,2400,3600}, {100,180,260,300}, {  0,-14,-20,-26},  0, 16,  0,  0, 6, 1, 20 },
    /* FL_SPH_V       */ {{ 280,1080,2380,3550}, { 95,160,240,280}, {  0,-14,-20,-26}, 34, 12,  0,  0, 6, 1, 22 },
    /* FL_SPH_TH      */ {{ 320,1650,2600,3650}, {100,170,250,300}, {  0,-14,-20,-26},  0, 16,  0,  0, 6, 2, 20 },
    /* FL_SPH_DH      */ {{ 290,1620,2580,3600}, { 95,160,240,280}, {  0,-14,-20,-26}, 36, 10,  0,  0, 6, 2, 22 },
    /* FL_SPH_S       */ {{ 320,1850,2800,3850}, {100,150,220,280}, {  0,-14,-20,-26},  0, 22,  0,  0, 4, 2, 18 },
    /* FL_SPH_Z       */ {{ 280,1820,2750,3800}, { 95,140,210,270}, {  0,-14,-20,-26}, 36, 16,  0,  0, 4, 2, 20 },
    /* FL_SPH_SH      */ {{ 300,1850,2450,3400}, {100,145,210,260}, {  0,-12,-18,-24},  0, 24,  0,  0, 5, 4, 20 },
    /* FL_SPH_CH      */ {{ 290,1950,2520,3480}, {100,140,200,260}, {  0,-12,-18,-24},  0, 24,  0,  0, 5, 4, 16 },
    /* FL_SPH_JH      */ {{ 280,1920,2500,3460}, { 95,135,195,250}, {  0,-12,-18,-24}, 36, 18,  0,  0, 5, 4, 18 },
    /* FL_SPH_H       */ {{ 500,1500,2500,3500}, { 95,130,170,230}, {  0, -6,-14,-22},  0,  0, 18,  0, 0, 0, 22 },
    /* Sonorants */
    /* FL_SPH_M       */ {{ 270, 960,2200,3300}, { 65,130,180,220}, {  0,-12,-20,-26}, 34,  0,  0, 54, 0, 1, 38 },
    /* FL_SPH_N       */ {{ 280,1750,2580,3400}, { 65,130,180,220}, {  0,-10,-18,-26}, 34,  0,  0, 54, 0, 2, 38 },
    /* FL_SPH_L       */ {{ 360,1020,2680,3450}, { 65,105,150,210}, {  0, -4,-12,-20}, 42,  0,  0,  0, 0, 5, 38 },
    /* FL_SPH_R       */ {{ 380,1200,1480,3300}, { 68,105,140,210}, {  0, -4, -6,-20}, 42,  0,  0,  0, 0, 6, 38 },
    /* FL_SPH_R_ES    */ {{ 350,1450,2350,3350}, { 72,115,155,215}, {  0, -5,-12,-20}, 32,  0,  0,  0, 0, 2, 24 },
    /* FL_SPH_W       */ {{ 300, 650,2180,3200}, { 62, 95,140,200}, {  0, -8,-22,-28}, 42,  0,  0,  0, 0, 7, 40 },
    /* FL_SPH_Y       */ {{ 270,2300,2980,3680}, { 60, 95,145,210}, {  0, -4, -8,-18}, 42,  0,  0,  0, 0, 8, 40 },
};

static const float FL_SING_FB_FC[7] = { 1800.0f,  900.0f, 1900.0f, 4200.0f, 5400.0f, 2900.0f, 3600.0f };
static const float FL_SING_FB_BW[7] = {  900.0f,  600.0f,  700.0f, 1400.0f, 1600.0f,  900.0f, 2200.0f };

typedef struct {
#if !defined(__PI32V2__)
    FL_ALIGN16 float h_re[FL_SING_NH];
    FL_ALIGN16 float h_im[FL_SING_NH];
    FL_ALIGN16 float h_re_tgt[FL_SING_NH];
    FL_ALIGN16 float h_im_tgt[FL_SING_NH];
    float    ns1[3], ns2[3];
    float    na1[3], na2[3], na3[3], nk[3];
    float    nb_g[3], nb_tgt[3];
    float    asp_s1, asp_s2, asp_a1, asp_a2, asp_a3, asp_k;
    float    br_lp1, br_lp2;
    float    rob_lp;
    float    dc_x, dc_y;
    float    av_sm, af_sm, ah_sm, nas_sm;
    float    tgt_av, tgt_af, tgt_ah, tgt_nas;
    float    rel_env;
    float    f0_ph, ph1, ph2, sub_ph, rob_ph, vib_ph;
    float    psola_p1, psola_p2;
    uint32_t grain_c1, grain_c2;
    uint16_t p_idx;
    uint16_t p_end;
    uint32_t p_smp;
    uint32_t frame_rem;
    uint32_t hold_loop_smp;
    uint8_t  hold_vowel;
    uint8_t  phrase_done;
    uint8_t  prev_was_vl_stop;
    float    f0_pros_mul;
    float    f0_pros_sm;
    float    vib_age;
    float    f_cur[4];
#else
    int32_t  s1[5], s2[5];
#endif
    uint32_t wav_pos_q8;
    uint32_t rng;
} fl_sing_voice_t;

static inline int fl_sing_is_vowel_ph(uint8_t ph)
{
    return ph >= FL_SPH_AA && ph <= FL_SPH_UW;
}

static inline int fl_sing_is_plosive_ph(uint8_t ph)
{
    return ph >= FL_SPH_P && ph <= FL_SPH_G;
}

static inline int fl_sing_is_vl_plosive_ph(uint8_t ph)
{
    return ph >= FL_SPH_P && ph <= FL_SPH_K;
}

static inline int fl_sing_is_voiced_fric_ph(uint8_t ph)
{
    return ph == FL_SPH_V || ph == FL_SPH_DH || ph == FL_SPH_Z || ph == FL_SPH_JH;
}

static inline int fl_sing_is_fric_or_asp_ph(uint8_t ph)
{
    return ph >= FL_SPH_F && ph <= FL_SPH_H;
}

static inline uint32_t fl_sing_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x5A17C0D3u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float fl_sing_rand_f(uint32_t *s)
{
    return (float)((int32_t)(fl_sing_rng(s) & 0xFFFFu) - 32768) * (1.0f / 32768.0f);
}

#if !defined(__PI32V2__)
static inline void fl_sing_svf_bp_coef(float hz, float bw_hz, float fs,
                                       float *a1, float *a2, float *a3, float *k_out)
{
    if (hz < 180.0f) {
        hz = 180.0f;
    }
    if (hz > fs * 0.46f) {
        hz = fs * 0.46f;
    }
    if (bw_hz < 100.0f) {
        bw_hz = 100.0f;
    }
    float g = flm_tanf(FLM_PI * hz / fs);
    float k = bw_hz / hz;
    if (k < 0.08f) {
        k = 0.08f;
    }
    if (k > 2.2f) {
        k = 2.2f;
    }
    *a1 = 1.0f / (1.0f + g * (g + k));
    *a2 = g * (*a1);
    *a3 = g * (*a2);
    *k_out = k;
}

static inline void fl_sing_locus_targets(uint8_t lg, float f2_v,
                                         float *f1l, float *f2l, float *f3l)
{
    switch (lg) {
    case 1u: *f1l = 240.0f; *f2l =  700.0f + 0.14f * f2_v; *f3l = 2150.0f; break;
    case 2u: *f1l = 260.0f; *f2l = 1780.0f + 0.10f * f2_v; *f3l = 2680.0f; break;
    case 3u: *f1l = 250.0f; *f2l = 2250.0f;                *f3l = 2450.0f; break;
    case 4u: *f1l = 270.0f; *f2l = 2150.0f;                *f3l = 2500.0f; break;
    case 5u: *f1l = 350.0f; *f2l = 1020.0f;                *f3l = 2680.0f; break;
    case 6u: *f1l = 380.0f; *f2l = 1200.0f;                *f3l = 1480.0f; break;
    case 7u: *f1l = 290.0f; *f2l =  650.0f;                *f3l = 2180.0f; break;
    case 8u: *f1l = 270.0f; *f2l = 2300.0f;                *f3l = 2980.0f; break;
    default: *f1l = 500.0f; *f2l = f2_v;                   *f3l = 2450.0f; break;
    }
}

static inline void fl_sing_eval_frame(fl_sing_voice_t *st, const fl_sing_stream_t *str,
                                      uint32_t adv, int32_t spd, int tract, int32_t fshft,
                                      float shp_bias, float f0_hz, float fs)
{
    uint32_t k, m;
    if (!str->n_phon) {
        return;
    }
    uint32_t idx = st->p_idx < str->n_phon ? st->p_idx : (str->n_phon - 1u);
    const fl_sing_phon_t *cur = &str->ph[idx];
    uint8_t cph = cur->ph < FL_SPH_N_PHON ? cur->ph : FL_SPH_SIL;
    const fl_sing_ph_def_t *cd = &FL_SING_PH_TBL[cph];

    float dur_scl = 1.38f - 0.72f * ((float)spd * (1.0f / 127.0f));
    if (adv == FL_SING_ADV_PHON) {
        dur_scl *= 0.78f;
    }
    float dur_ms = (float)cur->dur_ms * dur_scl;
    if (dur_ms < 10.0f) {
        dur_ms = 10.0f;
    }
    float el_ms = (float)st->p_smp * (1000.0f / fs);

    float tract_scl = (float)FL_SING_TRACT_SCL[tract] * (1.0f / 256.0f);
    if (tract != FL_SING_VXT_ROBT && tract != FL_SING_VXT_CYBG &&
        tract != FL_SING_VXT_MONSTR && tract != FL_SING_VXT_SPECTR) {
        if (tract_scl < 0.86f) {
            tract_scl = 0.86f;
        }
        if (tract_scl > 1.14f) {
            tract_scl = 1.14f;
        }
    }
    float shft_scl  = 0.65f + 0.70f * ((float)fshft * (1.0f / 127.0f));
    float total_scl = tract_scl * shft_scl;
    float bw_scl    = (float)FL_SING_TRACT_BW[tract] * (1.0f / 256.0f);
    if (bw_scl < 0.82f) {
        bw_scl = 0.82f;
    }
    if (bw_scl > 1.25f) {
        bw_scl = 1.25f;
    }

    float fc[5], bw[5];
    for (m = 0u; m < 4u; m++) {
        fc[m] = (float)cd->f[m];
        bw[m] = (float)cd->b[m] * bw_scl;
    }
    fc[4] = fc[3] + 900.0f;
    bw[4] = 300.0f * bw_scl;

    int is_v = fl_sing_is_vowel_ph(cph);
    uint8_t prev_lg = 0u, next_lg = 0u;
    int prev_vl_stop = 0;
    if (idx > 0u) {
        uint8_t pp = str->ph[idx - 1u].ph;
        if (pp < FL_SPH_N_PHON && pp != FL_SPH_SIL) {
            prev_lg = FL_SING_PH_TBL[pp].locus_grp;
            prev_vl_stop = fl_sing_is_vl_plosive_ph(pp);
        }
    }
    if (idx + 1u < str->n_phon) {
        uint8_t np = str->ph[idx + 1u].ph;
        if (np < FL_SPH_N_PHON && np != FL_SPH_SIL && !fl_sing_is_vowel_ph(np)) {
            if (np == FL_SPH_STOP_VL || np == FL_SPH_STOP_V) {
                if (idx + 2u < str->n_phon && str->ph[idx + 2u].ph < FL_SPH_N_PHON) {
                    next_lg = FL_SING_PH_TBL[str->ph[idx + 2u].ph].locus_grp;
                }
            } else {
                next_lg = FL_SING_PH_TBL[np].locus_grp;
            }
        }
    }

    if (is_v && !st->hold_vowel) {
        float u_ph = el_ms / (dur_ms > 1.0f ? dur_ms : 1.0f);
        if (idx + 1u < str->n_phon && (str->ph[idx + 1u].flags & FL_SPH_FLG_DIPHTH_2ND) &&
            str->ph[idx + 1u].unit_idx == cur->unit_idx && u_ph > 0.35f) {
            uint8_t np = str->ph[idx + 1u].ph;
            if (np < FL_SPH_N_PHON && fl_sing_is_vowel_ph(np)) {
                const fl_sing_ph_def_t *nd = &FL_SING_PH_TBL[np];
                float gu = (u_ph - 0.35f) / 0.65f;
                if (gu > 1.0f) {
                    gu = 1.0f;
                }
                float w = 0.5f * (0.5f * (1.0f - flm_cosf(FLM_PI * gu)));
                for (m = 0u; m < 4u; m++) {
                    fc[m] += ((float)nd->f[m] - fc[m]) * w;
                }
            }
        } else if ((cur->flags & FL_SPH_FLG_DIPHTH_2ND) && idx > 0u && u_ph < 0.45f) {
            uint8_t pp = str->ph[idx - 1u].ph;
            if (pp < FL_SPH_N_PHON && fl_sing_is_vowel_ph(pp)) {
                const fl_sing_ph_def_t *pd = &FL_SING_PH_TBL[pp];
                float gu = u_ph / 0.45f;
                float w = 0.5f * (0.5f * (1.0f + flm_cosf(FLM_PI * gu)));
                for (m = 0u; m < 4u; m++) {
                    fc[m] += ((float)pd->f[m] - fc[m]) * w;
                }
            }
        }
        float cv_ms = dur_ms * 0.28f;
        if (cv_ms > 38.0f) { cv_ms = 38.0f; }
        if (cv_ms < 12.0f) { cv_ms = 12.0f; }
        float vc_ms = dur_ms * 0.26f;
        if (vc_ms > 32.0f) { vc_ms = 32.0f; }
        if (vc_ms < 10.0f) { vc_ms = 10.0f; }
        if (prev_lg > 0u && el_ms < cv_ms) {
            float f1l, f2l, f3l;
            fl_sing_locus_targets(prev_lg, fc[1], &f1l, &f2l, &f3l);
            float w = 0.90f * 0.5f * (1.0f + flm_cosf(FLM_PI * el_ms / cv_ms));
            fc[0] += (f1l - fc[0]) * w;
            fc[1] += (f2l - fc[1]) * w;
            fc[2] += (f3l - fc[2]) * w;
        }
        float rem_ms = dur_ms - el_ms;
        if (next_lg > 0u && rem_ms < vc_ms && rem_ms >= 0.0f) {
            float f1l, f2l, f3l;
            fl_sing_locus_targets(next_lg, fc[1], &f1l, &f2l, &f3l);
            float u = 1.0f - (rem_ms / vc_ms);
            float w = 0.68f * 0.5f * (1.0f - flm_cosf(FLM_PI * u));
            fc[0] += (f1l - fc[0]) * w;
            fc[1] += (f2l - fc[1]) * w;
            fc[2] += (f3l - fc[2]) * w;
        }
    } else if (!is_v && cph == FL_SPH_R) {
        fc[2] = 1480.0f;
    }

    for (m = 0u; m < 5u; m++) {
        fc[m] = (fc[m] + shp_bias * 1.2f) * total_scl;
        if (fc[m] < 160.0f) {
            fc[m] = 160.0f;
        }
        if (fc[m] > fs * 0.44f) {
            fc[m] = fs * 0.44f;
        }
        if (m < 4u) {
            st->f_cur[m] = fc[m];
        }
    }

    if (is_v && f0_hz > 1.22f * fc[0]) {
        float f1_mod = f0_hz * 1.04f;
        float f1_cap = fc[1] * 0.74f;
        if (f1_cap > 980.0f) {
            f1_cap = 980.0f;
        }
        if (f1_mod > f1_cap) {
            f1_mod = f1_cap;
        }
        if (f1_mod > fc[0]) {
            fc[0] = f1_mod;
        }
    }

    float pros = 1.0f;
    if (adv != FL_SING_ADV_SYLL && !st->hold_vowel && str->n_phon > 2u) {
        float phr_u = (float)idx / (float)(str->n_phon > 1u ? str->n_phon - 1u : 1u);
        pros *= (1.004f - 0.010f * phr_u);
        if (cur->flags & FL_SPH_FLG_STRESSED) {
            pros *= 1.006f;
        }
        if (is_v && prev_vl_stop && el_ms < 18.0f) {
            pros *= (1.0f + 0.005f * (1.0f - el_ms / 18.0f));
        }
    }
    st->f0_pros_mul = pros;

    float av = (float)cd->av * (1.0f / 60.0f);
    float af = (float)cd->af * (1.0f / 60.0f);
    float ah = (float)cd->ah * (1.0f / 60.0f);
    float nas = (float)cd->nas * (1.0f / 60.0f);
    if (tract == FL_SING_VXT_MONSTR && nas < 0.25f) {
        nas = 0.25f;
    }

    if (fl_sing_is_plosive_ph(cph)) {
        if (el_ms < 12.0f) {
            float hn = 0.5f - 0.5f * flm_cosf(FLM_TAU * el_ms / 12.0f);
            af *= (0.25f + 0.75f * hn);
        } else {
            af *= 0.08f;
            if (fl_sing_is_vl_plosive_ph(cph)) {
                ah = 0.12f;
                av = 0.16f;
            } else {
                av = 0.68f;
            }
        }
    }
    if (fl_sing_is_fric_or_asp_ph(cph)) {
        float u = flm_clampf(el_ms / (dur_ms > 1.0f ? dur_ms : 1.0f), 0.0f, 1.0f);
        float bell = flm_sinf(FLM_PI * u);
        bell *= bell;
        float c_mul = (cur->flags & FL_SPH_FLG_WORD_END) ? 0.72f : 1.0f;
        af *= (bell * c_mul);
        ah *= (bell * c_mul);
    } else if ((cur->flags & FL_SPH_FLG_WORD_END) && af > 0.0f) {
        float u = el_ms / dur_ms;
        if (u > 0.55f) {
            float t_u = (u - 0.55f) / 0.45f;
            if (t_u > 1.0f) {
                t_u = 1.0f;
            }
            af *= (1.0f - 0.72f * t_u);
        }
    }
    if ((cur->flags & FL_SPH_FLG_STRESSED) && av > 0.5f) {
        av *= 1.06f;
    }
    if (av > 1.0f) {
        av = 1.0f;
    }

    st->tgt_av = av;
    st->tgt_af = af;
    st->tgt_ah = ah;
    st->tgt_nas = nas;

    st->nb_tgt[0] = 0.0f;
    st->nb_tgt[1] = 0.0f;
    st->nb_tgt[2] = 0.0f;
    if (cd->fric_band > 0u && af > 0.001f) {
        uint8_t fb = cd->fric_band <= 6u ? cd->fric_band : 4u;
        float f_fc = FL_SING_FB_FC[fb], f_bw = FL_SING_FB_BW[fb];
        int slot = (fb <= 2u) ? 0 : ((fb == 5u || fb == 6u) ? 1 : 2);
        fl_sing_svf_bp_coef(f_fc, f_bw, fs, &st->na1[slot], &st->na2[slot], &st->na3[slot], &st->nk[slot]);
        float cal = (fb == 3u) ? 0.11f : ((fb == 4u) ? 0.11f : ((fb == 5u) ? 0.12f : ((fb == 6u) ? 0.10f : 0.15f)));
        st->nb_tgt[slot] = af * cal;
    }
    fl_sing_svf_bp_coef(fc[1], 650.0f, fs, &st->asp_a1, &st->asp_a2, &st->asp_a3, &st->asp_k);

    static const float K_F0_BW[5] = { 0.30f, 0.52f, 0.50f, 0.52f, 0.55f };
    float bw_eff[5];
    for (m = 0u; m < 5u; m++) {
        float adapt = K_F0_BW[m] * f0_hz;
        bw_eff[m] = bw[m] > adapt ? bw[m] : adapt;
    }
    float fg_lin[5];
    for (m = 0u; m < 4u; m++) {
        float bw_comp = 1.0f;
        if (m >= 1u) {
            float bw_r = bw_eff[m] / (bw[m] > 1.0f ? bw[m] : 1.0f);
            if (bw_r > 2.8f) {
                bw_r = 2.8f;
            }
            bw_comp = bw_r;
        }
        fg_lin[m] = flm_exp2f((float)cd->g_db[m] * (0.90f / 6.0f)) * bw_comp;
    }
    fg_lin[4] = fg_lin[3] * 0.45f;
    float sf_boost = (tract == FL_SING_VXT_MONSTR) ? 0.0f : (is_v ? (fc[1] < 1050.0f ? 0.04f : 0.16f) : 0.08f);

    float sum_sq = 0.0f;
    float nyq_lo = fs * 0.36f;
    float nyq_hi = fs * 0.45f;
    float inv_nyq_span = 1.0f / (nyq_hi - nyq_lo + 1.0f);
    float nas_notch_hz = (cph == FL_SPH_M) ? 850.0f : ((cph == FL_SPH_N) ? 1750.0f : 1100.0f);
    float fg_gl = (tract == FL_SING_VXT_MONSTR) ? 280.0f : 420.0f;
    float fa_gl = 1850.0f;
    for (k = 0u; k < FL_SING_NH; k++) {
        float fh = f0_hz * (float)(k + 1u);
        if (fh >= nyq_hi || av <= 0.002f) {
            st->h_re_tgt[k] = 0.0f;
            st->h_im_tgt[k] = 0.0f;
            continue;
        }
        float pr = 0.0f, pi_s = 0.0f;
        for (m = 0u; m < 5u; m++) {
            float inv_fc = 1.0f / fc[m];
            float u = fh * inv_fc;
            float dr = 1.0f - u * u;
            float di = fh * bw_eff[m] * (inv_fc * inv_fc);
            float inv_d2 = 1.0f / (dr * dr + di * di + 1e-9f);
            float sign_m = (m & 1u) ? -1.0f : 1.0f;
            float wm = fg_lin[m] * sign_m;
            pr += wm * dr * inv_d2;
            pi_s -= wm * di * inv_d2;
        }
        if (sf_boost > 0.0f) {
            float us = (fh - 2900.0f) * (1.0f / 420.0f);
            float sg = 1.0f + sf_boost * flm_expf(-(us * us));
            pr *= sg;
            pi_s *= sg;
        }
        float rg = fh / fg_gl;
        float ra = fh / fa_gl;
        float glot = 1.0f / (flm_sqrtf(1.0f + rg * rg) * flm_sqrtf(1.0f + ra * ra));
        float rad = fh / flm_sqrtf(fh * fh + 260.0f * 260.0f);
        float hr = fh * (1.0f / 2800.0f);
        float hpc = 1.0f + 0.14f * hr * hr;
        float exc = glot * rad * hpc;
        if (fh > nyq_lo) {
            float u = (nyq_hi - fh) * inv_nyq_span;
            exc *= (u > 0.0f ? u : 0.0f);
        }
        float cr = pr * exc;
        float ci = pi_s * exc;
        if (nas > 0.02f) {
            float dn = (fh - nas_notch_hz) * (1.0f / 320.0f);
            float notch = 1.0f - 0.85f * nas * flm_expf(-(dn * dn));
            cr *= notch;
            ci *= notch;
            float um = fh * (1.0f / 260.0f);
            float mr = 1.0f - um * um;
            float mi = fh * 68.0f * (1.0f / (260.0f * 260.0f));
            float inv_m2 = 1.0f / (mr * mr + mi * mi + 1e-9f);
            float mg = 0.55f * nas * rad * inv_m2;
            cr += mr * mg;
            ci -= mi * mg;
        }
        st->h_re_tgt[k] = cr;
        st->h_im_tgt[k] = -ci;
        sum_sq += cr * cr + ci * ci;
    }

    if (sum_sq > 1e-6f && av > 0.002f) {
        float rms_e = flm_sqrtf(0.5f * sum_sq);
        float norm_g = 0.24f / (rms_e + 0.055f);
        if (norm_g > 0.52f) {
            norm_g = 0.52f;
        }
        float open_bias = 0.88f + 0.20f * ((cd->f[0] > 280u ? (float)(cd->f[0] - 280u) : 0.0f) * (1.0f / 450.0f));
        if (open_bias > 1.12f) {
            open_bias = 1.12f;
        }
        float sc = norm_g * open_bias * av;
        for (k = 0u; k < FL_SING_NH; k++) {
            st->h_re_tgt[k] *= sc;
            st->h_im_tgt[k] *= sc;
        }
    } else {
        for (k = 0u; k < FL_SING_NH; k++) {
            st->h_re_tgt[k] = 0.0f;
            st->h_im_tgt[k] = 0.0f;
        }
    }
}

static inline void fl_sing_advance_phon(fl_sing_voice_t *st, const fl_sing_stream_t *str,
                                        uint32_t adv, uint32_t n_smp, int32_t spd, float fs)
{
    if (!str->n_phon) {
        return;
    }
    if (st->phrase_done) {
        if (adv == FL_SING_ADV_AUTO) {
            st->hold_loop_smp += n_smp;
            if (st->hold_loop_smp >= (uint32_t)(fs * 0.22f)) {
                st->p_idx = 0u;
                st->p_smp = 0u;
                st->hold_loop_smp = 0u;
                st->phrase_done = 0u;
                st->frame_rem = 0u;
            }
        }
        return;
    }

    uint32_t idx = st->p_idx < str->n_phon ? st->p_idx : (str->n_phon - 1u);
    const fl_sing_phon_t *cur = &str->ph[idx];

    if (st->hold_vowel) {
        st->p_smp += n_smp;
        return;
    }

    float dur_scl = 1.38f - 0.72f * ((float)spd * (1.0f / 127.0f));
    if (adv == FL_SING_ADV_PHON) {
        dur_scl *= 0.78f;
    }
    float dur_ms = (float)cur->dur_ms * dur_scl;
    if (dur_ms < 10.0f) {
        dur_ms = 10.0f;
    }
    uint32_t dur_smp = (uint32_t)(dur_ms * (fs * 0.001f));

    st->p_smp += n_smp;
    if (st->p_smp < dur_smp) {
        return;
    }

    st->p_smp = 0u;
    uint16_t next_idx = (uint16_t)(idx + 1u);

    if (adv == FL_SING_ADV_SYLL) {
        if (next_idx < st->p_end && next_idx < str->n_phon) {
            uint8_t nph = str->ph[next_idx].ph;
            st->p_idx = next_idx;
            st->frame_rem = 0u;
            if (fl_sing_is_vowel_ph(nph)) {
                st->hold_vowel = 1u;
            }
        } else {
            st->hold_vowel = 1u;
        }
        return;
    }

    if (adv == FL_SING_ADV_WORD) {
        if (next_idx >= st->p_end || next_idx >= str->n_phon) {
            st->phrase_done = 1u;
            st->p_idx = st->p_end;
            st->tgt_av = 0.0f;
            st->tgt_af = 0.0f;
            st->tgt_ah = 0.0f;
            st->nb_tgt[0] = 0.0f;
            st->nb_tgt[1] = 0.0f;
            st->nb_tgt[2] = 0.0f;
            for (uint32_t hk = 0u; hk < FL_SING_NH; hk++) {
                st->h_re_tgt[hk] = 0.0f;
                st->h_im_tgt[hk] = 0.0f;
            }
            return;
        }
        st->p_idx = next_idx;
        st->frame_rem = 0u;
        if (str->ph[next_idx].ph == FL_SPH_SIL) {
            st->phrase_done = 1u;
            st->tgt_av = 0.0f;
            st->tgt_af = 0.0f;
            st->tgt_ah = 0.0f;
            st->nb_tgt[0] = 0.0f;
            st->nb_tgt[1] = 0.0f;
            st->nb_tgt[2] = 0.0f;
            for (uint32_t hk = 0u; hk < FL_SING_NH; hk++) {
                st->h_re_tgt[hk] = 0.0f;
                st->h_im_tgt[hk] = 0.0f;
            }
        }
        return;
    }

    if (next_idx >= str->n_phon) {
        st->phrase_done = 1u;
        st->hold_loop_smp = 0u;
        st->tgt_av = 0.0f;
        st->tgt_af = 0.0f;
        st->tgt_ah = 0.0f;
        st->nb_tgt[0] = 0.0f;
        st->nb_tgt[1] = 0.0f;
        st->nb_tgt[2] = 0.0f;
        for (uint32_t hk = 0u; hk < FL_SING_NH; hk++) {
            st->h_re_tgt[hk] = 0.0f;
            st->h_im_tgt[hk] = 0.0f;
        }
        return;
    }
    st->p_idx = next_idx;
    st->frame_rem = 0u;
}
#endif

static inline uint16_t fl_sing_pick_start_phon(const fl_sing_stream_t *str, fl_sing_rt_t *rt,
                                               uint32_t adv, uint16_t *p_end_out)
{
    uint16_t nph = (str && str->n_phon) ? str->n_phon : 1u;
    *p_end_out = nph;
    if (!str || !rt || !str->n_phon) {
        return 0u;
    }

    if (rt->chord_win > 0u) {
        uint16_t ch = rt->chord_unit < nph ? rt->chord_unit : 0u;
        if (adv == FL_SING_ADV_WORD) {
            uint16_t e = ch + 1u;
            while (e < nph && str->ph[e].ph != FL_SPH_SIL) {
                e++;
            }
            *p_end_out = e;
        } else if (adv == FL_SING_ADV_SYLL) {
            uint8_t u0 = str->ph[ch].unit_idx;
            uint16_t e = ch + 1u;
            while (e < nph && str->ph[e].unit_idx == u0) {
                e++;
            }
            *p_end_out = e;
        }
        return ch;
    }

    uint16_t start = 0u;
    if (adv == FL_SING_ADV_AUTO || adv == FL_SING_ADV_PHON) {
        start = 0u;
        rt->cursor = 0u;
    } else if (adv == FL_SING_ADV_WORD) {
        start = rt->cursor < nph ? rt->cursor : 0u;
        while (start < nph && str->ph[start].ph == FL_SPH_SIL) {
            start++;
        }
        if (start >= nph) {
            start = 0u;
        }
        uint16_t e = start + 1u;
        while (e < nph && str->ph[e].ph != FL_SPH_SIL) {
            e++;
        }
        *p_end_out = e;
        uint16_t nxt = e;
        while (nxt < nph && str->ph[nxt].ph == FL_SPH_SIL) {
            nxt++;
        }
        rt->cursor = (uint8_t)(nxt < nph ? nxt : 0u);
    } else {
        start = rt->cursor < nph ? rt->cursor : 0u;
        while (start < nph && str->ph[start].ph == FL_SPH_SIL) {
            start++;
        }
        if (start >= nph) {
            start = 0u;
        }
        uint8_t u0 = str->ph[start].unit_idx;
        uint16_t e = start + 1u;
        while (e < nph && str->ph[e].unit_idx == u0) {
            e++;
        }
        *p_end_out = e;
        uint16_t nxt = e;
        while (nxt < nph && str->ph[nxt].ph == FL_SPH_SIL) {
            nxt++;
        }
        rt->cursor = (uint8_t)(nxt < nph ? nxt : 0u);
    }

    rt->chord_unit = (uint8_t)(start < 255u ? start : 0u);
    rt->chord_win = 1100u;
    rt->last_unit = str->ph[start].unit_idx;
    return start;
}

static inline void fl_sing_note_on(fl_sing_voice_t *st, const fl_sing_stream_t *str,
                                   uint16_t p_start, uint16_t p_end, uint8_t adv,
                                   uint8_t note, uint32_t age, float fs, int has_env)
{
    if (!st) {
        return;
    }
    if (!has_env) {
#if !defined(__PI32V2__)
        uint32_t k;
        for (k = 0u; k < FL_SING_NH; k++) {
            st->h_re[k] = 0.0f;
            st->h_im[k] = 0.0f;
            st->h_re_tgt[k] = 0.0f;
            st->h_im_tgt[k] = 0.0f;
        }
        for (k = 0u; k < 3u; k++) {
            st->ns1[k] = 0.0f;
            st->ns2[k] = 0.0f;
            st->nb_g[k] = 0.0f;
            st->nb_tgt[k] = 0.0f;
            uint32_t fb_i = (k == 0u) ? 1u : ((k == 1u) ? 5u : 4u);
            fl_sing_svf_bp_coef(FL_SING_FB_FC[fb_i], FL_SING_FB_BW[fb_i],
                                fs, &st->na1[k], &st->na2[k], &st->na3[k], &st->nk[k]);
        }
        st->asp_s1 = 0.0f;
        st->asp_s2 = 0.0f;
        fl_sing_svf_bp_coef(1500.0f, 650.0f, fs, &st->asp_a1, &st->asp_a2, &st->asp_a3, &st->asp_k);
        st->br_lp1 = 0.0f;
        st->br_lp2 = 0.0f;
        st->rob_lp = 0.0f;
        st->dc_x = 0.0f;
        st->dc_y = 0.0f;
        st->av_sm = 0.0f;
        st->af_sm = 0.0f;
        st->ah_sm = 0.0f;
        st->nas_sm = 0.0f;
        st->rel_env = 1.0f;
        st->f0_ph = 0.0f;
        st->ph1 = 0.0f;
        st->ph2 = 0.0f;
        st->sub_ph = 0.0f;
        st->rob_ph = 0.0f;
        st->f0_pros_mul = 1.0f;
        st->f0_pros_sm = 1.0f;
        st->vib_age = 0.0f;
#else
        uint32_t k;
        (void)fs;
        for (k = 0u; k < 5u; k++) {
            st->s1[k] = 0;
            st->s2[k] = 0;
        }
#endif
    }

#if !defined(__PI32V2__)
    st->p_idx = p_start;
    st->p_end = p_end;
    st->p_smp = 0u;
    st->frame_rem = 0u;
    st->hold_loop_smp = 0u;
    st->phrase_done = 0u;
    st->hold_vowel = 0u;
    if (adv == FL_SING_ADV_SYLL && str && str->n_phon > p_start) {
        if (fl_sing_is_vowel_ph(str->ph[p_start].ph)) {
            st->hold_vowel = 1u;
        }
    }
    st->psola_p1 = 0.0f;
    st->psola_p2 = 0.5f;
    st->grain_c1 = 0u;
    st->grain_c2 = 0u;
#else
    (void)str;
    (void)p_start;
    (void)p_end;
    (void)adv;
#endif
    st->wav_pos_q8 = 0u;
    st->rng = (age * 1664525u) ^ ((uint32_t)note * 2654435761u) ^ 0x39A17E21u;
}

#if !defined(__PI32V2__)
static inline void fl_sing_render_core(fl_sing_voice_t *st, const fl_sing_stream_t *str,
                                       uint8_t *last_unit_io,
                                       const int16_t *wav_buf, uint32_t wav_len, uint8_t wav_loaded,
                                       const fl_orig_voice_in_t *in,
                                       float f0_hz, float rel_ms,
                                       float amp0, float amp1, float shp_bias,
                                       uint32_t act_voices, uint32_t vi,
                                       float *out_l, float *out_r, uint32_t n)
{
    if (!st || !str || !in || !out_l || !out_r || n == 0u || str->n_phon == 0u) {
        return;
    }

    int tract      = flm_clampi((int32_t)in->p[0], 0, FL_SING_VXT_N - 1);
    uint8_t adv    = (uint8_t)flm_clampi((int32_t)in->p[1], 0, FL_SING_ADV_N - 1);
    int32_t spd    = flm_clampi((int32_t)in->p[3], 0, 127);
    int32_t fshft  = flm_clampi((int32_t)in->p[4], 0, 127);
    int32_t breath = flm_clampi((int32_t)in->p[5], 0, 127);
    int32_t growl  = flm_clampi((int32_t)in->p[6], 0, 127);
    int32_t choir  = flm_clampi((int32_t)in->p[7], 0, 127);
    float fs = (in->sample_rate >= 8000.0f) ? in->sample_rate : 44100.0f;
    float inv_fs = 1.0f / fs;
    float inv_n  = 1.0f / (float)n;
    float da = (amp1 - amp0) * inv_n;

    if (act_voices < 1u) {
        act_voices = 1u;
    }
    float voice_sc = (24000.0f / 32768.0f) / flm_sqrtf(1.0f + 0.40f * (float)(act_voices - 1u));

    if (f0_hz < 32.0f) {
        f0_hz = 32.0f;
    }
    if (f0_hz > 2400.0f) {
        f0_hz = 2400.0f;
    }
    float dt0 = f0_hz * inv_fs;

    uint32_t k, i, g;

    if (adv == FL_SING_ADV_WAV && wav_loaded && wav_buf && wav_len > 64u) {
        float rate_smp = (float)flm_clampi(100 + spd * 2, 128, 384) * (1.0f / 256.0f);
        float win_smp = (fs / f0_hz) * 2.0f;
        if (win_smp < 64.0f) { win_smp = 64.0f; }
        if (win_smp > 1600.0f) { win_smp = 1600.0f; }
        float w_ch = (float)choir * (1.0f / 127.0f) * 0.40f;
        float rel_tgt = in->gate ? 1.0f : 0.0f;
        const float slew_rel = 1.0f / (0.012f * fs);
        for (i = 0u; i < n; i++) {
            st->rel_env += slew_rel * (rel_tgt - st->rel_env);
            st->psola_p1 += dt0;
            if (st->psola_p1 >= 1.0f) {
                st->psola_p1 -= flm_floorf(st->psola_p1);
                st->grain_c1 = (st->wav_pos_q8 >> 8) % wav_len;
            }
            st->psola_p2 += dt0;
            if (st->psola_p2 >= 1.0f) {
                st->psola_p2 -= flm_floorf(st->psola_p2);
                st->grain_c2 = (st->wav_pos_q8 >> 8) % wav_len;
            }
            st->wav_pos_q8 += (uint32_t)(rate_smp * 256.0f);
            if ((st->wav_pos_q8 >> 8) >= wav_len) {
                st->wav_pos_q8 = 0u;
            }

            float w1 = 0.5f - 0.5f * flm_cosf(FLM_TAU * st->psola_p1);
            float w2 = 0.5f - 0.5f * flm_cosf(FLM_TAU * st->psola_p2);
            float pos1 = (float)st->grain_c1 + (st->psola_p1 - 0.5f) * win_smp;
            float pos2 = (float)st->grain_c2 + (st->psola_p2 - 0.5f) * win_smp;
            while (pos1 < 0.0f) { pos1 += (float)wav_len; }
            while (pos2 < 0.0f) { pos2 += (float)wav_len; }
            uint32_t p1a = ((uint32_t)pos1) % wav_len;
            uint32_t p1b = (p1a + 1u) % wav_len;
            float f1 = pos1 - flm_floorf(pos1);
            uint32_t p2a = ((uint32_t)pos2) % wav_len;
            uint32_t p2b = (p2a + 1u) % wav_len;
            float f2 = pos2 - flm_floorf(pos2);
            float g1 = ((float)wav_buf[p1a] * (1.0f - f1) + (float)wav_buf[p1b] * f1) * (w1 / 32768.0f);
            float g2 = ((float)wav_buf[p2a] * (1.0f - f2) + (float)wav_buf[p2b] * f2) * (w2 / 32768.0f);
            float mono = (g1 + g2) * st->rel_env;
            float side = (g1 - g2) * w_ch * st->rel_env;
            float amp = (amp0 + da * (float)i) * voice_sc * 0.90f;
            out_l[i] += flm_tanhf((mono + side) * 1.1f) * amp;
            out_r[i] += flm_tanhf((mono - side) * 1.1f) * amp;
        }
        return;
    }

    if (!st->phrase_done) {
        if (st->frame_rem <= n) {
            fl_sing_eval_frame(st, str, adv, spd, tract, fshft, shp_bias, f0_hz, fs);
            st->frame_rem = (uint32_t)(fs * 0.005f);
            if (vi == 0u && last_unit_io && st->p_idx < str->n_phon) {
                *last_unit_io = str->ph[st->p_idx].unit_idx;
            }
        } else {
            st->frame_rem -= n;
        }
    }
    if (in->gate) {
        fl_sing_advance_phon(st, str, adv, n, spd, fs);
    }

    uint8_t cur_ph = st->p_idx < str->n_phon ? str->ph[st->p_idx].ph : FL_SPH_SIL;
    int voiced_fric = fl_sing_is_voiced_fric_ph(cur_ph);

    float br01 = (float)breath * (1.0f / 127.0f);
    float gr01 = (float)growl  * (1.0f / 127.0f);
    float ch01 = (float)choir  * (1.0f / 127.0f);
    float gv = breath > 85 ? (1.0f - 0.72f * ((float)(breath - 85) / 42.0f)) : 1.0f;
    float rel_tgt = in->gate ? 1.0f : 0.0f;

    FL_ALIGN16 float dre[FL_SING_NH];
    FL_ALIGN16 float dim[FL_SING_NH];
    float trk_a = (float)n / (0.006f * fs + (float)n);
    for (k = 0u; k < FL_SING_NH; k++) {
        dre[k] = (st->h_re_tgt[k] * gv - st->h_re[k]) * (trk_a * inv_n);
        dim[k] = (st->h_im_tgt[k] * gv - st->h_im[k]) * (trk_a * inv_n);
    }

    float t_av  = st->tgt_av * gv;
    float t_af  = in->gate ? st->tgt_af : 0.0f;
    float t_ah  = in->gate ? st->tgt_ah : 0.0f;
    float t_nas = st->tgt_nas;
    float nb_t0 = in->gate ? st->nb_tgt[0] : 0.0f;
    float nb_t1 = in->gate ? st->nb_tgt[1] : 0.0f;
    float nb_t2 = in->gate ? st->nb_tgt[2] : 0.0f;

    const float slew_ctrl  = 1.0f / (0.005f * fs);
    const float slew_nb_dn = 1.0f / (0.0025f * fs);
    const float slew_pros  = 1.0f / (0.035f * fs);
    if (rel_ms < 25.0f) {
        rel_ms = 25.0f;
    }
    const float slew_rel   = 1.0f / ((rel_ms * 0.001f) * fs);
    if (st->f0_pros_sm < 0.5f) {
        st->f0_pros_sm = 1.0f;
    }
    if (!in->gate) {
        st->vib_age = 0.0f;
    }

    float rob_dt = ((tract == FL_SING_VXT_ROBT)   ? 96.0f
                  : (tract == FL_SING_VXT_MONSTR) ? 34.0f
                  : (tract == FL_SING_VXT_SPECTR) ? 3.5f : 185.0f) * inv_fs;
    float vib_dt = (5.2f + ch01 * 0.8f) * inv_fs;
    float side_sign = (vi & 1u) ? -1.0f : 1.0f;
    int has_rob = (tract == FL_SING_VXT_ROBT || tract == FL_SING_VXT_CYBG ||
                   tract == FL_SING_VXT_MONSTR || tract == FL_SING_VXT_SPECTR);

    for (i = 0u; i < n; i++) {
        st->av_sm   += slew_ctrl * (t_av  - st->av_sm);
        st->af_sm   += ((t_af < st->af_sm) ? slew_nb_dn : slew_ctrl) * (t_af - st->af_sm);
        st->ah_sm   += ((t_ah < st->ah_sm) ? slew_nb_dn : slew_ctrl) * (t_ah - st->ah_sm);
        st->nas_sm  += slew_ctrl * (t_nas - st->nas_sm);
        st->nb_g[0] += ((nb_t0 < st->nb_g[0]) ? slew_nb_dn : slew_ctrl) * (nb_t0 - st->nb_g[0]);
        st->nb_g[1] += ((nb_t1 < st->nb_g[1]) ? slew_nb_dn : slew_ctrl) * (nb_t1 - st->nb_g[1]);
        st->nb_g[2] += ((nb_t2 < st->nb_g[2]) ? slew_nb_dn : slew_ctrl) * (nb_t2 - st->nb_g[2]);
        st->rel_env += slew_rel  * (rel_tgt - st->rel_env);
        st->f0_pros_sm += slew_pros * (st->f0_pros_mul - st->f0_pros_sm);
        if (in->gate && st->vib_age < 1.0f) {
            st->vib_age += inv_fs * 2.2f;
        }

        float dt = dt0 * st->f0_pros_sm;
        float vib_depth = 0.0020f + 0.0045f * ch01;
        st->vib_ph += vib_dt;
        if (st->vib_ph >= 1.0f) {
            st->vib_ph -= 1.0f;
        }
        float vib_env = st->vib_age > 0.35f ? ((st->vib_age - 0.35f) * (1.0f / 0.65f)) : 0.0f;
        if (vib_env > 1.0f) {
            vib_env = 1.0f;
        }
        dt *= (1.0f + flm_sinf(FLM_TAU * st->vib_ph) * (vib_depth * vib_env));

        st->f0_ph += dt;
        if (st->f0_ph >= 1.0f) {
            st->f0_ph -= 1.0f;
        }

        float th = FLM_TAU * st->f0_ph;
        float c1 = flm_cosf(th);
        float s1 = flm_sinf(th);
        float c2 = c1 * c1 - s1 * s1;
        float s2 = 2.0f * s1 * c1;
        float c3 = c2 * c1 - s2 * s1;
        float s3 = s2 * c1 + c2 * s1;
        float c4 = c2 * c2 - s2 * s2;
        float s4 = 2.0f * s2 * c2;

        FL_ALIGN16 float ci[4] = { c1, c2, c3, c4 };
        FL_ALIGN16 float si[4] = { s1, s2, s3, s4 };
        fl_f32x4_t vc  = fl_vload4(ci);
        fl_f32x4_t vs  = fl_vload4(si);
        fl_f32x4_t vc4 = fl_vsplat4(c4);
        fl_f32x4_t vs4 = fl_vsplat4(s4);
        fl_f32x4_t acc = fl_vsplat4(0.0f);

        for (g = 0u; g < FL_SING_NH / 4u; g++) {
            float *rp = &st->h_re[g * 4u];
            float *ip = &st->h_im[g * 4u];
            fl_f32x4_t hre = fl_vadd4(fl_vload4(rp), fl_vload4(&dre[g * 4u]));
            fl_f32x4_t him = fl_vadd4(fl_vload4(ip), fl_vload4(&dim[g * 4u]));
            fl_vstore4(rp, hre);
            fl_vstore4(ip, him);
            acc = fl_vfma4(vc, hre, fl_vfma4(vs, him, acc));
            fl_f32x4_t vcn = fl_vsub4(fl_vmul4(vc, vc4), fl_vmul4(vs, vs4));
            fl_f32x4_t vsn = fl_vfma4(vc, vs4, fl_vmul4(vs, vc4));
            vc = vcn;
            vs = vsn;
        }
        FL_ALIGN16 float acc_s[4];
        fl_vstore4(acc_s, acc);
        float voiced = (acc_s[0] + acc_s[1] + acc_s[2] + acc_s[3]) * st->rel_env;

        float side = 0.0f;
        if (has_rob) {
            st->rob_ph += rob_dt;
            if (st->rob_ph >= 1.0f) {
                st->rob_ph -= 1.0f;
            }
            float rm = flm_sinf(FLM_TAU * st->rob_ph);
            if (tract == FL_SING_VXT_ROBT) {
                voiced = voiced * (0.55f + 0.45f * rm);
            } else if (tract == FL_SING_VXT_CYBG) {
                voiced = voiced * (0.62f + 0.38f * rm);
            }
            if (tract == FL_SING_VXT_ROBT || tract == FL_SING_VXT_CYBG) {
                st->rob_lp += 0.55f * (voiced - st->rob_lp);
                voiced = st->rob_lp;
            } else if (tract == FL_SING_VXT_MONSTR) {
                st->sub_ph += dt * 0.5f;
                if (st->sub_ph >= 1.0f) {
                    st->sub_ph -= 1.0f;
                }
                float fry = 1.0f + (0.28f + 0.28f * gr01) * flm_sinf(FLM_TAU * st->sub_ph);
                voiced *= fry;
            }
        }
        if (gr01 > 0.01f && tract != FL_SING_VXT_MONSTR) {
            st->sub_ph += dt * 0.5f;
            if (st->sub_ph >= 1.0f) {
                st->sub_ph -= 1.0f;
            }
            voiced *= (1.0f + 0.34f * gr01 * flm_sinf(FLM_TAU * st->sub_ph));
        }
        if (ch01 > 0.01f && st->av_sm > 0.005f) {
            side = (voiced - st->rob_lp) * (0.22f * ch01) * side_sign;
            st->rob_lp += 0.12f * (voiced - st->rob_lp);
        }

        float nz = fl_sing_rand_f(&st->rng);
        float f_mod = voiced_fric ? (0.45f + 0.55f * (0.5f + 0.5f * s1)) : 1.0f;
        float nz_in = nz * f_mod * st->rel_env;
        float noise_out = 0.0f;
        for (g = 0u; g < 3u; g++) {
            if (st->nb_g[g] > 0.0005f) {
                float v3 = nz_in - st->ns2[g];
                float v1 = st->na1[g] * st->ns1[g] + st->na2[g] * v3;
                float v2 = st->ns2[g] + st->na2[g] * st->ns1[g] + st->na3[g] * v3;
                st->ns1[g] = 2.0f * v1 - st->ns1[g];
                st->ns2[g] = 2.0f * v2 - st->ns2[g];
                noise_out += (v1 * st->nk[g]) * st->nb_g[g];
            }
        }

        float glot_mod = 0.35f + 0.65f * (0.5f + 0.5f * s1);
        float asp_g = st->ah_sm * 0.16f + (0.018f + br01 * br01 * 0.16f) * st->av_sm * glot_mod;
        if (tract == FL_SING_VXT_SPECTR) {
            asp_g += (0.04f + 0.06f * br01) * st->av_sm;
        }
        if (asp_g > 0.0005f) {
            float av3 = nz_in - st->asp_s2;
            float av1 = st->asp_a1 * st->asp_s1 + st->asp_a2 * av3;
            float av2 = st->asp_s2 + st->asp_a2 * st->asp_s1 + st->asp_a3 * av3;
            st->asp_s1 = 2.0f * av1 - st->asp_s1;
            st->asp_s2 = 2.0f * av2 - st->asp_s2;
            noise_out += (av1 * st->asp_k) * asp_g;
        }

        float mono = voiced + noise_out;
        float dc_y = mono - st->dc_x + 0.9971f * st->dc_y;
        st->dc_x = mono;
        st->dc_y = dc_y;

        float amp = (amp0 + da * (float)i) * voice_sc * 0.92f;
        float yl = flm_clampf(flm_tanhf((dc_y + side) * 1.05f) * 0.80f * amp, -0.92f, 0.92f);
        float yr = flm_clampf(flm_tanhf((dc_y - side) * 1.05f) * 0.80f * amp, -0.92f, 0.92f);
        out_l[i] += yl;
        out_r[i] += yr;
    }
}

/* Standalone convenience wrapper for pure zero-GPL callers. */
static inline void fl_sing_render_f32(fl_sing_voice_t *st, const fl_sing_stream_t *str,
                                      const fl_orig_voice_in_t *in,
                                      float *out_l, float *out_r, uint32_t frames)
{
    if (!st || !str || !in || !out_l || !out_r || frames == 0u) {
        return;
    }
    float pm = (in->pitch_mul > 0.0f) ? in->pitch_mul : 1.0f;
    float f0 = (in->freq_hz > 0.0f ? in->freq_hz : 220.0f) * pm;
    float amp = (in->env_amp_q15 > 0) ? ((float)in->env_amp_q15 * (1.0f / 32768.0f)) : (in->vel > 0.0f ? in->vel : 0.8f);
    fl_sing_render_core(st, str, NULL, NULL, 0u, 0u, in, f0, 120.0f, amp, amp, 0.0f, 1u, 0u,
                        out_l, out_r, frames);
}
#endif

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_VOXSING_KERNEL_H */
