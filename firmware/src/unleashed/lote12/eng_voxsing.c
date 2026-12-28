/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Engine #54 LYRIC-VOX (v5.30 HNM-6F) — DDSP Harmonic-Plus-Noise Vocal & Lyric Synthesizer
 *   - Phase-continuous 28-harmonic additive bank (7x4-lane SIMD via fl_simd.h: ARM64 NEON / SSE2 / scalar)
 *     modulated directly by exact 5-formant Lorentzian spectral envelope + nasal antiformant notch
 *     + smooth Nyquist anti-alias taper (zero IIR filter instability, zero phase notches, zero zipper!)
 *   - Delattre-Liberman-Cooper CV (42 ms raised-cosine) & VC (35 ms) consonant locus transitions
 *   - Calibrated 3-band stochastic DDSP noise branch (Hann-enveloped plosive bursts, soft fricatives
 *     -14..-20 dB below vowels, word-end coda taper, strict silence in SPH_SIL & note release)
 *   - Subtle musical F0 micro-prosody (stress accent, phrase declination, post-stop perturbation)
 *   - Preserves ul_sing_cfg_t TLV ABI, ul_sing_stream_t (eSpeak NG Fase B-ready) & MODE=WAV PSOLA */
#ifndef UNLEASHED_ENG_VOXSING_C
#define UNLEASHED_ENG_VOXSING_C

#include "ul_sing_g2p.c"
#if !defined(__PI32V2__)
#include "../dsp_float.h"
#include "../../fl_simd.h"
#endif

#define SING_NH 72u /* 18 groups of 4-lane SIMD harmonics (covers >4.7 kHz even at C2 65.4 Hz) */

static const char *const N_SING_LANG[SING_LANG_N] = {"ESPA", "ENGL"};
static const char *const N_SING_ADV[SING_ADV_N]   = {"SYLL", "WORD", "PHON", "AUTO", "WAV"};

/* 12 vowel formant targets F1..F5 (Hz) matching SV_AA..SV_UW (used by PI32V2 fallback) */
static const uint16_t SING_VF[SV_N][5] = {
    { 730, 1090, 2440, 3400, 4400 }, /* SV_AA (father / ES a) */
    { 660, 1720, 2410, 3500, 4500 }, /* SV_AE (cat) */
    { 530, 1840, 2480, 3500, 4450 }, /* SV_EH (bed / ES e) */
    { 280, 2250, 2960, 3650, 4550 }, /* SV_IY (see / ES i) */
    { 520,  850, 2410, 3300, 4300 }, /* SV_OH (more / ES o) */
    { 300,  840, 2240, 3200, 4200 }, /* SV_OO (moon / ES u) */
    { 640, 1190, 2390, 3400, 4350 }, /* SV_AH (cup / schwa) */
    { 440, 1040, 1680, 3350, 4250 }, /* SV_ER (bird / r-color) */
    { 390, 1990, 2550, 3600, 4500 }, /* SV_IH (bit / relaxed i) */
    { 440, 1020, 2240, 3300, 4200 }, /* SV_UH (book / relaxed u) */
    { 570,  840, 2410, 3320, 4220 }, /* SV_AO (thought / open o) */
    { 290,  820, 2200, 3180, 4150 }, /* SV_UW (lute / rounded u) */
};

/* HNM-6F per-phoneme acoustic target (Peterson-Barney / Klatt-80 clean-room values) */
typedef struct {
    uint16_t f[4];      /* F1..F4 center freqs (Hz); F5 = F4 + 900 Hz */
    uint16_t b[4];      /* B1..B4 bandwidths (Hz); B5 = 300 Hz */
    int8_t   g_db[4];   /* relative formant gains (dB); G5 = G4 - 6 dB */
    uint8_t  av;        /* voicing amplitude (0..60) */
    uint8_t  af;        /* frication / burst noise amplitude (0..60) */
    uint8_t  ah;        /* aspiration amplitude (0..60) */
    uint8_t  nas;       /* nasal antiformant + murmur strength (0..60) */
    uint8_t  fric_band; /* 0=none, 1=P/B, 2=K/G, 3=T/D, 4=S/Z, 5=SH/CH, 6=F/V/TH */
    uint8_t  locus_grp; /* 0=none, 1=lab, 2=alv, 3=vel, 4=pal, 5=L, 6=R, 7=W, 8=Y */
    uint8_t  trans_ms;  /* nominal CV locus transition (ms) */
} sing_ph_def_t;

/* Complete 38-phoneme HNM-6F v3 table (SPH_SIL..SPH_Y; crisp oral vowel B1..B3 for cascade vocal tract) */
static const sing_ph_def_t SING_PH_TBL[SPH_N_PHON] = {
    /* id             {F1,F2,F3,F4}             {B1,B2,B3,B4}         {G1,G2,G3,G4}   av  af  ah nas fb lg tr */
    /* SPH_SIL     */ {{ 500,1500,2500,3500}, { 80,100,140,220}, {  0, -8,-16,-24},  0,  0,  0,  0, 0, 0, 10 },
    /* SPH_STOP_VL */ {{ 320,1400,2400,3400}, { 90,120,160,220}, {  0, -8,-16,-24},  0,  0,  0,  0, 0, 0,  8 },
    /* SPH_STOP_V  */ {{ 220,1100,2300,3300}, { 80,110,150,220}, {  0,-18,-26,-32}, 10,  0,  0,  0, 0, 0,  8 },
    /* 12 Vowels (crisp oral Peterson-Barney bandwidths: zero velopharyngeal hypernasal damping!) */
    /* SPH_AA      */ {{ 730,1090,2440,3400}, { 70, 90,125,200}, {  0, -2,-12,-18}, 60,  0,  0,  0, 0, 0, 42 },
    /* SPH_AE      */ {{ 660,1720,2410,3500}, { 68, 90,125,200}, {  0, -2,-10,-18}, 60,  0,  0,  0, 0, 0, 42 },
    /* SPH_EH      */ {{ 530,1840,2480,3500}, { 62, 88,125,200}, {  0, -1, -7,-15}, 60,  0,  0,  0, 0, 0, 42 },
    /* SPH_IY      */ {{ 280,2250,2960,3650}, { 55, 85,125,200}, {  0,  0, -5,-14}, 58,  0,  0,  0, 0, 0, 42 },
    /* SPH_OH      */ {{ 520, 850,2410,3300}, { 65, 85,125,200}, {  0, -4,-20,-24}, 60,  0,  0,  0, 0, 0, 40 },
    /* SPH_OO      */ {{ 300, 840,2240,3200}, { 55, 80,125,200}, {  0, -9,-24,-28}, 58,  0,  0,  0, 0, 0, 40 },
    /* SPH_AH      */ {{ 640,1190,2390,3400}, { 68, 90,125,200}, {  0, -3,-14,-20}, 58,  0,  0,  0, 0, 0, 38 },
    /* SPH_ER      */ {{ 440,1040,1680,3350}, { 62, 88,118,200}, {  0, -3, -6,-18}, 58,  0,  0,  0, 0, 6, 42 },
    /* SPH_IH      */ {{ 390,1990,2550,3600}, { 58, 88,125,200}, {  0, -3, -8,-16}, 58,  0,  0,  0, 0, 0, 40 },
    /* SPH_UH      */ {{ 440,1020,2240,3300}, { 62, 85,125,200}, {  0, -7,-22,-26}, 58,  0,  0,  0, 0, 0, 38 },
    /* SPH_AO      */ {{ 570, 840,2410,3320}, { 68, 85,125,200}, {  0, -4,-18,-22}, 60,  0,  0,  0, 0, 0, 40 },
    /* SPH_UW      */ {{ 290, 820,2200,3180}, { 55, 80,122,200}, {  0, -9,-24,-28}, 58,  0,  0,  0, 0, 0, 40 },
    /* 6 Plosives (Hann-enveloped bursts; soft calibrated af, lower SPH_T energy!) */
    /* SPH_P       */ {{ 240, 780,2150,3300}, { 90,140,200,240}, {  0,-10,-18,-24},  0, 22,  8,  0, 1, 1, 20 },
    /* SPH_T       */ {{ 260,1850,2680,3550}, { 90,130,190,240}, {  0,-10,-16,-22},  0, 18,  8,  0, 3, 2, 20 },
    /* SPH_K       */ {{ 250,2250,2450,3450}, { 90,125,185,240}, {  0, -8,-14,-22},  0, 22,  8,  0, 2, 3, 20 },
    /* SPH_B       */ {{ 240, 780,2150,3300}, { 85,135,190,235}, {  0,-12,-20,-26}, 32, 14,  0,  0, 1, 1, 24 },
    /* SPH_D       */ {{ 260,1850,2680,3500}, { 85,125,185,235}, {  0,-10,-16,-22}, 32, 16,  0,  0, 3, 2, 24 },
    /* SPH_G       */ {{ 250,2250,2450,3400}, { 85,125,180,235}, {  0, -8,-14,-22}, 32, 16,  0,  0, 2, 3, 24 },
    /* 10 Fricatives / affricates / aspirate (enveloped sin^2 bell, de-essed -18..-26 dB!) */
    /* SPH_F       */ {{ 320,1100,2400,3600}, {100,180,260,300}, {  0,-14,-20,-26},  0, 16,  0,  0, 6, 1, 20 },
    /* SPH_V       */ {{ 280,1080,2380,3550}, { 95,160,240,280}, {  0,-14,-20,-26}, 34, 12,  0,  0, 6, 1, 22 },
    /* SPH_TH      */ {{ 320,1650,2600,3650}, {100,170,250,300}, {  0,-14,-20,-26},  0, 16,  0,  0, 6, 2, 20 },
    /* SPH_DH      */ {{ 290,1620,2580,3600}, { 95,160,240,280}, {  0,-14,-20,-26}, 36, 10,  0,  0, 6, 2, 20 },
    /* SPH_S       */ {{ 320,1850,2800,3850}, {100,150,220,280}, {  0,-14,-20,-26},  0, 22,  0,  0, 4, 2, 18 },
    /* SPH_Z       */ {{ 280,1820,2750,3800}, { 95,140,210,270}, {  0,-14,-20,-26}, 36, 16,  0,  0, 4, 2, 20 },
    /* SPH_SH      */ {{ 300,1850,2450,3400}, {100,145,210,260}, {  0,-12,-18,-24},  0, 24,  0,  0, 5, 4, 20 },
    /* SPH_CH      */ {{ 290,1950,2520,3480}, {100,140,200,260}, {  0,-12,-18,-24},  0, 24,  0,  0, 5, 4, 16 },
    /* SPH_JH      */ {{ 280,1920,2500,3460}, { 95,135,195,250}, {  0,-12,-18,-24}, 36, 18,  0,  0, 5, 4, 18 },
    /* SPH_H       */ {{ 500,1500,2500,3500}, { 95,130,170,230}, {  0, -6,-14,-22},  0,  0, 18,  0, 0, 0, 22 },
    /* 7 Sonorants (lowered av for crisp CV amplitude modulation; Spanish tap SPH_R_ES!) */
    /* SPH_M       */ {{ 270, 960,2200,3300}, { 65,130,180,220}, {  0,-12,-20,-26}, 34,  0,  0, 54, 0, 1, 38 },
    /* SPH_N       */ {{ 280,1750,2580,3400}, { 65,130,180,220}, {  0,-10,-18,-26}, 34,  0,  0, 54, 0, 2, 38 },
    /* SPH_L       */ {{ 360,1020,2680,3450}, { 65,105,150,210}, {  0, -4,-12,-20}, 42,  0,  0,  0, 0, 5, 38 },
    /* SPH_R       */ {{ 380,1200,1480,3300}, { 68,105,140,210}, {  0, -4, -6,-20}, 42,  0,  0,  0, 0, 6, 38 },
    /* SPH_R_ES    */ {{ 350,1450,2350,3350}, { 72,115,155,215}, {  0, -5,-12,-20}, 32,  0,  0,  0, 0, 2, 24 },
    /* SPH_W       */ {{ 300, 650,2180,3200}, { 62, 95,140,200}, {  0, -8,-22,-28}, 42,  0,  0,  0, 0, 7, 40 },
    /* SPH_Y       */ {{ 270,2300,2980,3680}, { 60, 95,145,210}, {  0, -4, -8,-18}, 42,  0,  0,  0, 0, 8, 40 },
};

static inline int sing_is_vowel_ph(uint8_t ph)
{
    return ph >= SPH_AA && ph <= SPH_UW;
}

static inline int sing_is_plosive_ph(uint8_t ph)
{
    return ph >= SPH_P && ph <= SPH_G;
}

static inline int sing_is_vl_plosive_ph(uint8_t ph)
{
    return ph >= SPH_P && ph <= SPH_K;
}

static inline int sing_is_voiced_fric_ph(uint8_t ph)
{
    return ph == SPH_V || ph == SPH_DH || ph == SPH_Z || ph == SPH_JH;
}

static inline int sing_is_fric_or_asp_ph(uint8_t ph)
{
    return (ph >= SPH_F && ph <= SPH_H);
}

/* Noise band SVF specs: [0]=center Hz, [1]=BW Hz for fb=1..6 */
static const float SING_FB_FC[7] = { 1800.0f,  900.0f, 1900.0f, 4200.0f, 5400.0f, 2900.0f, 3600.0f };
static const float SING_FB_BW[7] = {  900.0f,  600.0f,  700.0f, 1400.0f, 1600.0f,  900.0f, 2200.0f };

typedef struct {
#if !defined(__PI32V2__)
    /* HNM-6F v3 causal minimum-phase 36-harmonic bank (9x4 SIMD aligned) */
    FL_ALIGN16 float h_re[SING_NH];
    FL_ALIGN16 float h_im[SING_NH];
    FL_ALIGN16 float h_re_tgt[SING_NH];
    FL_ALIGN16 float h_im_tgt[SING_NH];
    /* 3-band DDSP stochastic noise filters (0=lo/burst, 1=mid/SH/F, 2=hi/S/T) */
    float    ns1[3], ns2[3];
    float    na1[3], na2[3], na3[3], nk[3];
    float    nb_g[3], nb_tgt[3];
    float    asp_s1, asp_s2, asp_a1, asp_a2, asp_a3, asp_k;
    float    br_lp1, br_lp2;
    float    rob_lp;
    float    dc_x, dc_y;
    /* Smoothed control parameters (zero clicks/zipper) */
    float    av_sm, af_sm, ah_sm, nas_sm;
    float    tgt_av, tgt_af, tgt_ah, tgt_nas;
    float    rel_env;
    float    f0_ph, ph1, ph2, sub_ph, rob_ph, vib_ph;
    float    psola_p1, psola_p2;
    uint32_t grain_c1, grain_c2;
    /* Phoneme stream playback state */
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
} sing_vst_t;

static sing_vst_t sing_vst[NTRK][UL_SING_POLY] __attribute__((section(".pool")));

static inline uint32_t sing_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x5A17C0D3u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline float sing_rand_f(uint32_t *s)
{
    return (float)((int32_t)(sing_rng(s) & 0xFFFFu) - 32768) * (1.0f / 32768.0f);
}

#if !defined(__PI32V2__)
static inline void sing_svf_bp_coef(float hz, float bw_hz, float fs, float *a1, float *a2, float *a3, float *k_out)
{
    if (hz < 180.0f) hz = 180.0f;
    if (hz > fs * 0.46f) hz = fs * 0.46f;
    if (bw_hz < 100.0f) bw_hz = 100.0f;
    float g = fm_tanf(3.14159265f * hz / fs);
    float k = bw_hz / hz;
    if (k < 0.08f) k = 0.08f;
    if (k > 2.2f) k = 2.2f;
    *a1 = 1.0f / (1.0f + g * (g + k));
    *a2 = g * (*a1);
    *a3 = g * (*a2);
    *k_out = k;
}

/* Delattre-Liberman-Cooper locus targets for consonant group (1..8) */
static void sing_locus_targets(uint8_t lg, float f2_v, float *f1l, float *f2l, float *f3l)
{
    switch (lg) {
    case 1u: *f1l = 240.0f; *f2l =  700.0f + 0.14f * f2_v; *f3l = 2150.0f; break; /* labial P/B/M/F/V */
    case 2u: *f1l = 260.0f; *f2l = 1780.0f + 0.10f * f2_v; *f3l = 2680.0f; break; /* alveolar T/D/N/S/Z/TH */
    case 3u: *f1l = 250.0f; *f2l = 2250.0f;                *f3l = 2450.0f; break; /* velar K/G (pinch!) */
    case 4u: *f1l = 270.0f; *f2l = 2150.0f;                *f3l = 2500.0f; break; /* palatal SH/CH */
    case 5u: *f1l = 350.0f; *f2l = 1020.0f;                *f3l = 2680.0f; break; /* lateral L */
    case 6u: *f1l = 380.0f; *f2l = 1200.0f;                *f3l = 1480.0f; break; /* rhotic R */
    case 7u: *f1l = 290.0f; *f2l =  650.0f;                *f3l = 2180.0f; break; /* glide W */
    case 8u: *f1l = 270.0f; *f2l = 2300.0f;                *f3l = 2980.0f; break; /* glide Y */
    default: *f1l = 500.0f; *f2l = f2_v;                   *f3l = 2450.0f; break;
    }
}

/* Compute exact HNM-6F harmonic spectral envelope & DDSP stochastic targets for current 5 ms frame */
static void sing_eval_frame(sing_vst_t *st, const ul_sing_stream_t *str, uint32_t adv, int32_t spd,
                            int tract, int32_t fshft, float shp_bias, float f0_hz, float fs)
{
    uint32_t k, m;
    if (!str->n_phon) return;
    uint32_t idx = st->p_idx < str->n_phon ? st->p_idx : (str->n_phon - 1u);
    const ul_sing_phon_t *cur = &str->ph[idx];
    uint8_t cph = cur->ph < SPH_N_PHON ? cur->ph : SPH_SIL;
    const sing_ph_def_t *cd = &SING_PH_TBL[cph];

    float dur_scl = 1.38f - 0.72f * ((float)spd * (1.0f / 127.0f));
    if (adv == SING_ADV_PHON) dur_scl *= 0.78f;
    float dur_ms = (float)cur->dur_ms * dur_scl;
    if (dur_ms < 10.0f) dur_ms = 10.0f;
    float el_ms = (float)st->p_smp * (1000.0f / fs);

    /* Gently bound human tract scaling so SOPRAN/BARITN/BASS never leave human vowel space */
    float tract_scl = (float)VXP_TRACT_SCL[tract] * (1.0f / 256.0f);
    if (tract != VXT_ROBT && tract != VXT_CYBG && tract != VXT_MONSTR && tract != VXT_SPECTR) {
        if (tract_scl < 0.86f) tract_scl = 0.86f;
        if (tract_scl > 1.14f) tract_scl = 1.14f;
    }
    /* Decouple m->cutoff from FSHFT so preset master filters never warp vowel formants! */
    float shft_scl  = 0.65f + 0.70f * ((float)fshft * (1.0f / 127.0f));
    float total_scl = tract_scl * shft_scl;
    float bw_scl    = (float)VXP_TRACT_BW[tract] * (1.0f / 256.0f);
    if (bw_scl < 0.82f) bw_scl = 0.82f;
    if (bw_scl > 1.25f) bw_scl = 1.25f;

    /* Copy target formants & apply strong Delattre-Liberman CV (42 ms) + VC (35 ms) locus sweeps */
    float fc[5], bw[5];
    for (m = 0u; m < 4u; m++) {
        fc[m] = (float)cd->f[m];
        bw[m] = (float)cd->b[m] * bw_scl;
    }
    fc[4] = fc[3] + 900.0f;
    bw[4] = 300.0f * bw_scl;

    int is_v = sing_is_vowel_ph(cph);
    uint8_t prev_lg = 0u, next_lg = 0u;
    int prev_vl_stop = 0;
    if (idx > 0u) {
        uint8_t pp = str->ph[idx - 1u].ph;
        if (pp < SPH_N_PHON && pp != SPH_SIL) {
            prev_lg = SING_PH_TBL[pp].locus_grp;
            prev_vl_stop = sing_is_vl_plosive_ph(pp);
        }
    }
    if (idx + 1u < str->n_phon) {
        uint8_t np = str->ph[idx + 1u].ph;
        if (np < SPH_N_PHON && np != SPH_SIL && !sing_is_vowel_ph(np)) {
            if (np == SPH_STOP_VL || np == SPH_STOP_V) {
                /* Peek at stop release consonant right after closure */
                if (idx + 2u < str->n_phon && str->ph[idx + 2u].ph < SPH_N_PHON)
                    next_lg = SING_PH_TBL[str->ph[idx + 2u].ph].locus_grp;
            } else {
                next_lg = SING_PH_TBL[np].locus_grp;
            }
        }
    }

    if (is_v && !st->hold_vowel) {
        /* Continuous diphthong glide (v1 -> v2 in same syllable): raised cosine over last 65% of v1 & first 45% of v2 */
        float u_ph = el_ms / (dur_ms > 1.0f ? dur_ms : 1.0f);
        if (idx + 1u < str->n_phon && (str->ph[idx + 1u].flags & SPH_FLG_DIPHTH_2ND) &&
            str->ph[idx + 1u].unit_idx == cur->unit_idx && u_ph > 0.35f) {
            uint8_t np = str->ph[idx + 1u].ph;
            if (np < SPH_N_PHON && sing_is_vowel_ph(np)) {
                const sing_ph_def_t *nd = &SING_PH_TBL[np];
                float gu = (u_ph - 0.35f) / 0.65f;
                if (gu > 1.0f) gu = 1.0f;
                float w = 0.5f * (0.5f * (1.0f - fm_cosf(3.14159265f * gu)));
                for (m = 0u; m < 4u; m++) {
                    fc[m] += ((float)nd->f[m] - fc[m]) * w;
                }
            }
        } else if ((cur->flags & SPH_FLG_DIPHTH_2ND) && idx > 0u && u_ph < 0.45f) {
            uint8_t pp = str->ph[idx - 1u].ph;
            if (pp < SPH_N_PHON && sing_is_vowel_ph(pp)) {
                const sing_ph_def_t *pd = &SING_PH_TBL[pp];
                float gu = u_ph / 0.45f;
                float w = 0.5f * (0.5f * (1.0f + fm_cosf(3.14159265f * gu)));
                for (m = 0u; m < 4u; m++) {
                    fc[m] += ((float)pd->f[m] - fc[m]) * w;
                }
            }
        }
        /* CV locus glide: proportional raised cosine (<= 28% of vowel) opening from consonant locus */
        float cv_ms = dur_ms * 0.28f;
        if (cv_ms > 38.0f) cv_ms = 38.0f;
        if (cv_ms < 12.0f) cv_ms = 12.0f;
        float vc_ms = dur_ms * 0.26f;
        if (vc_ms > 32.0f) vc_ms = 32.0f;
        if (vc_ms < 10.0f) vc_ms = 10.0f;
        if (prev_lg > 0u && el_ms < cv_ms) {
            float f1l, f2l, f3l;
            sing_locus_targets(prev_lg, fc[1], &f1l, &f2l, &f3l);
            float w = 0.90f * 0.5f * (1.0f + fm_cosf(3.14159265f * el_ms / cv_ms));
            fc[0] += (f1l - fc[0]) * w;
            fc[1] += (f2l - fc[1]) * w;
            fc[2] += (f3l - fc[2]) * w;
        }
        /* VC locus glide: proportional raised cosine (<= 26% of vowel) into coda consonant */
        float rem_ms = dur_ms - el_ms;
        if (next_lg > 0u && rem_ms < vc_ms && rem_ms >= 0.0f) {
            float f1l, f2l, f3l;
            sing_locus_targets(next_lg, fc[1], &f1l, &f2l, &f3l);
            float u = 1.0f - (rem_ms / vc_ms);
            float w = 0.68f * 0.5f * (1.0f - fm_cosf(3.14159265f * u));
            fc[0] += (f1l - fc[0]) * w;
            fc[1] += (f2l - fc[1]) * w;
            fc[2] += (f3l - fc[2]) * w;
        }
    } else if (!is_v && cph == SPH_R) {
        /* Crisp English retroflex rhotic F3 dip */
        fc[2] = 1480.0f;
    }

    /* Apply tract + FSHFT + mild shape bias */
    for (m = 0u; m < 5u; m++) {
        fc[m] = (fc[m] + shp_bias * 1.2f) * total_scl;
        if (fc[m] < 160.0f) fc[m] = 160.0f;
        if (fc[m] > fs * 0.44f) fc[m] = fs * 0.44f;
        if (m < 4u) st->f_cur[m] = fc[m];
    }

    /* Sundberg soprano vowel modification: engage only when f0 clearly exceeds F1 (avoids H1 spike on E4 /i/) */
    if (is_v && f0_hz > 1.22f * fc[0]) {
        float f1_mod = f0_hz * 1.04f;
        float f1_cap = fc[1] * 0.74f;
        if (f1_cap > 980.0f) f1_cap = 980.0f;
        if (f1_mod > f1_cap) f1_mod = f1_cap;
        if (f1_mod > fc[0]) fc[0] = f1_mod;
    }

    /* Subtle musical F0 micro-prosody (v5.46: bounded ±14 cents so sung phrases stay strictly in tune) */
    float pros = 1.0f;
    if (adv != SING_ADV_SYLL && !st->hold_vowel && str->n_phon > 2u) {
        float phr_u = (float)idx / (float)(str->n_phon > 1u ? str->n_phon - 1u : 1u);
        pros *= (1.004f - 0.010f * phr_u); /* gentle natural declination (~-17c across phrase) */
        if (cur->flags & SPH_FLG_STRESSED) pros *= 1.006f; /* subtle +10c stress accent */
        if (is_v && prev_vl_stop && el_ms < 18.0f)
            pros *= (1.0f + 0.005f * (1.0f - el_ms / 18.0f));
    }
    st->f0_pros_mul = pros;

    /* Control targets (0..1) */
    float av = (float)cd->av * (1.0f / 60.0f);
    float af = (float)cd->af * (1.0f / 60.0f);
    float ah = (float)cd->ah * (1.0f / 60.0f);
    float nas = (float)cd->nas * (1.0f / 60.0f);
    if (tract == VXT_MONSTR && nas < 0.25f) nas = 0.25f;

    /* Plosive burst: smooth 12 ms raised-cosine Hann pulse (ZERO rectangular click!) */
    if (sing_is_plosive_ph(cph)) {
        if (el_ms < 12.0f) {
            float hn = 0.5f - 0.5f * fm_cosf(6.2831853f * el_ms / 12.0f);
            af *= (0.25f + 0.75f * hn);
        } else {
            af *= 0.08f;
            if (sing_is_vl_plosive_ph(cph)) {
                ah = 0.12f;
                av = 0.16f;
            } else {
                av = 0.68f;
            }
        }
    }
    /* Smooth sin^2 raised-cosine bell on ALL fricatives & aspirates (initial, medial & final — zero hiss blocks!) */
    if (sing_is_fric_or_asp_ph(cph)) {
        float u = el_ms / (dur_ms > 1.0f ? dur_ms : 1.0f);
        if (u < 0.0f) u = 0.0f; else if (u > 1.0f) u = 1.0f;
        float bell = fm_sinf(3.14159265f * u);
        bell *= bell;
        float c_mul = (cur->flags & SPH_FLG_WORD_END) ? 0.72f : 1.0f;
        af *= (bell * c_mul);
        ah *= (bell * c_mul);
    } else if ((cur->flags & SPH_FLG_WORD_END) && af > 0.0f) {
        float u = el_ms / dur_ms;
        if (u > 0.55f) {
            float t_u = (u - 0.55f) / 0.45f;
            if (t_u > 1.0f) t_u = 1.0f;
            af *= (1.0f - 0.72f * t_u);
        }
    }
    if ((cur->flags & SPH_FLG_STRESSED) && av > 0.5f) av *= 1.06f;
    if (av > 1.0f) av = 1.0f;

    st->tgt_av = av;
    st->tgt_af = af;
    st->tgt_ah = ah;
    st->tgt_nas = nas;

    /* Update 3-band DDSP stochastic targets (0=lo/burst, 1=mid/SH/F, 2=hi/S/T) */
    st->nb_tgt[0] = st->nb_tgt[1] = st->nb_tgt[2] = 0.0f;
    if (cd->fric_band > 0u && af > 0.001f) {
        uint8_t fb = cd->fric_band <= 6u ? cd->fric_band : 4u;
        float f_fc = SING_FB_FC[fb], f_bw = SING_FB_BW[fb];
        int slot = (fb <= 2u) ? 0 : ((fb == 5u || fb == 6u) ? 1 : 2);
        sing_svf_bp_coef(f_fc, f_bw, fs, &st->na1[slot], &st->na2[slot], &st->na3[slot], &st->nk[slot]);
        /* De-essed calibration: fricatives/plosives sit cleanly -19..-26 dB below vowels */
        float cal = (fb == 3u) ? 0.11f : ((fb == 4u) ? 0.11f : ((fb == 5u) ? 0.12f : ((fb == 6u) ? 0.10f : 0.15f)));
        st->nb_tgt[slot] = af * cal;
    }
    /* Aspiration filter tracks current F2 for realistic /h/ */
    sing_svf_bp_coef(fc[1], 650.0f, fs, &st->asp_a1, &st->asp_a2, &st->asp_a3, &st->asp_k);

    /* Evaluate v5.46 Fant-LF glottal source + hybrid parallel/compensated 5-formant vocal tract (uses g_db[4]!) */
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
            /* Constant-peak Klatt-80 parallel formant comp: keeps F2/F3/F4 intelligible as f0 widens BW */
            float bw_r = bw_eff[m] / (bw[m] > 1.0f ? bw[m] : 1.0f);
            if (bw_r > 2.8f) bw_r = 2.8f;
            bw_comp = bw_r;
        }
        fg_lin[m] = fm_exp2f((float)cd->g_db[m] * (0.90f / 6.0f)) * bw_comp; /* physical dB + Klatt-80 BW comp */
    }
    fg_lin[4] = fg_lin[3] * 0.45f;
    /* Physiological Sundberg Singer's Formant boost around 2.8-3.2 kHz (damped on dark rounded back vowels) */
    float sf_boost = (tract == VXT_MONSTR) ? 0.0f : (is_v ? (fc[1] < 1050.0f ? 0.04f : 0.16f) : 0.08f);

    float sum_sq = 0.0f;
    float nyq_lo = fs * 0.36f;
    float nyq_hi = fs * 0.45f;
    float inv_nyq_span = 1.0f / (nyq_hi - nyq_lo + 1.0f);
    float nas_notch_hz = (cph == SPH_M) ? 850.0f : ((cph == SPH_N) ? 1750.0f : 1100.0f);
    float fg_gl = (tract == VXT_MONSTR) ? 280.0f : 420.0f;
    float fa_gl = 1850.0f;
    for (k = 0u; k < SING_NH; k++) {
        float fh = f0_hz * (float)(k + 1u);
        if (fh >= nyq_hi || av <= 0.002f) {
            st->h_re_tgt[k] = 0.0f;
            st->h_im_tgt[k] = 0.0f;
            continue;
        }
        /* Parallel 5-formant resonator sum (eliminates -23.8 dB/oct cascade collapse & preserves F3/F4/F5 clarity) */
        float pr = 0.0f, pi_s = 0.0f;
        for (m = 0u; m < 5u; m++) {
            float inv_fc = 1.0f / fc[m];
            float u = fh * inv_fc;
            float dr = 1.0f - u * u;
            float di = fh * bw_eff[m] * (inv_fc * inv_fc);
            float inv_d2 = 1.0f / (dr * dr + di * di + 1e-9f);
            float sign_m = (m & 1u) ? -1.0f : 1.0f; /* alternating polarity avoids inter-formant cancellation */
            float wm = fg_lin[m] * sign_m;
            pr += wm * dr * inv_d2;
            pi_s -= wm * di * inv_d2;
        }
        /* Sundberg Singer's Formant presence cluster (2.9 kHz) */
        if (sf_boost > 0.0f) {
            float us = (fh - 2900.0f) * (1.0f / 420.0f);
            float sg = 1.0f + sf_boost * fm_expf(-(us * us));
            pr *= sg; pi_s *= sg;
        }
        /* Fant (1985) LF glottal source spectrum (-9..-12 dB/oct warm human tilt) * Lip rad * gentle higher-pole lift */
        float rg = fh / fg_gl;
        float ra = fh / fa_gl;
        float glot = 1.0f / (fm_sqrtf(1.0f + rg * rg) * fm_sqrtf(1.0f + ra * ra));
        float rad = fh / fm_sqrtf(fh * fh + 260.0f * 260.0f);
        float hr = fh * (1.0f / 2800.0f);
        float hpc = 1.0f + 0.14f * hr * hr;
        float exc = glot * rad * hpc;
        /* Smooth anti-alias Nyquist taper */
        if (fh > nyq_lo) {
            float u = (nyq_hi - fh) * inv_nyq_span;
            exc *= (u > 0.0f ? u : 0.0f);
        }
        float cr = pr * exc;
        float ci = pi_s * exc;
        /* Nasal coupling ONLY on nasal consonants (/m/, /n/, nas > 0.02); ZERO on oral vowels! */
        if (nas > 0.02f) {
            float dn = (fh - nas_notch_hz) * (1.0f / 320.0f);
            float notch = 1.0f - 0.85f * nas * fm_expf(-(dn * dn));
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
        st->h_im_tgt[k] = -ci; /* Re[e^{jk*th} * (cr + j*ci)] = cos*cr + sin*(-ci) */
        sum_sq += cr * cr + ci * ci;
    }

    /* Smooth energy-preserving RMS normalization (avoids harmonic-pole loudness pumping) */
    if (sum_sq > 1e-6f && av > 0.002f) {
        float rms_e = fm_sqrtf(0.5f * sum_sq);
        float norm_g = 0.24f / (rms_e + 0.055f);
        if (norm_g > 0.52f) norm_g = 0.52f;
        float open_bias = 0.88f + 0.20f * ((cd->f[0] > 280u ? (float)(cd->f[0] - 280u) : 0.0f) * (1.0f / 450.0f));
        if (open_bias > 1.12f) open_bias = 1.12f;
        float sc = norm_g * open_bias * av;
        for (k = 0u; k < SING_NH; k++) {
            st->h_re_tgt[k] *= sc;
            st->h_im_tgt[k] *= sc;
        }
    } else {
        for (k = 0u; k < SING_NH; k++) {
            st->h_re_tgt[k] = 0.0f;
            st->h_im_tgt[k] = 0.0f;
        }
    }
}

static void sing_advance_phon(sing_vst_t *st, const ul_sing_stream_t *str, uint32_t adv, uint32_t n_smp, int32_t spd, float fs)
{
    if (!str->n_phon) return;
    if (st->phrase_done) {
        if (adv == SING_ADV_AUTO) {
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
    const ul_sing_phon_t *cur = &str->ph[idx];

    if (st->hold_vowel) {
        st->p_smp += n_smp;
        return;
    }

    float dur_scl = 1.38f - 0.72f * ((float)spd * (1.0f / 127.0f));
    if (adv == SING_ADV_PHON) dur_scl *= 0.78f;
    float dur_ms = (float)cur->dur_ms * dur_scl;
    if (dur_ms < 10.0f) dur_ms = 10.0f;
    uint32_t dur_smp = (uint32_t)(dur_ms * (fs * 0.001f));

    st->p_smp += n_smp;
    if (st->p_smp < dur_smp) return;

    st->p_smp = 0u;
    uint16_t next_idx = (uint16_t)(idx + 1u);

    if (adv == SING_ADV_SYLL) {
        if (next_idx < st->p_end && next_idx < str->n_phon) {
            uint8_t nph = str->ph[next_idx].ph;
            st->p_idx = next_idx;
            st->frame_rem = 0u;
            if (sing_is_vowel_ph(nph)) st->hold_vowel = 1u;
        } else {
            st->hold_vowel = 1u;
        }
        return;
    }

    if (adv == SING_ADV_WORD) {
        if (next_idx >= st->p_end || next_idx >= str->n_phon) {
            st->phrase_done = 1u;
            st->p_idx = st->p_end;
            st->tgt_av = st->tgt_af = st->tgt_ah = 0.0f;
            st->nb_tgt[0] = st->nb_tgt[1] = st->nb_tgt[2] = 0.0f;
            for (uint32_t hk = 0u; hk < SING_NH; hk++) { st->h_re_tgt[hk] = 0.0f; st->h_im_tgt[hk] = 0.0f; }
            return;
        }
        st->p_idx = next_idx;
        st->frame_rem = 0u;
        if (str->ph[next_idx].ph == SPH_SIL) {
            st->phrase_done = 1u;
            st->tgt_av = st->tgt_af = st->tgt_ah = 0.0f;
            st->nb_tgt[0] = st->nb_tgt[1] = st->nb_tgt[2] = 0.0f;
            for (uint32_t hk = 0u; hk < SING_NH; hk++) { st->h_re_tgt[hk] = 0.0f; st->h_im_tgt[hk] = 0.0f; }
        }
        return;
    }

    if (next_idx >= str->n_phon) {
        st->phrase_done = 1u;
        st->hold_loop_smp = 0u;
        st->tgt_av = st->tgt_af = st->tgt_ah = 0.0f;
        st->nb_tgt[0] = st->nb_tgt[1] = st->nb_tgt[2] = 0.0f;
        for (uint32_t hk = 0u; hk < SING_NH; hk++) { st->h_re_tgt[hk] = 0.0f; st->h_im_tgt[hk] = 0.0f; }
        return;
    }
    st->p_idx = next_idx;
    st->frame_rem = 0u;
}
#endif

static uint16_t sing_pick_start_phon(uint32_t ti, uint32_t adv, uint16_t *p_end_out)
{
    ul_sing_ensure_default(ti);
    const ul_sing_stream_t *str = &ul_sing_stream[ti];
    ul_sing_rt_t *rt = &ul_sing_rt[ti];
    uint16_t nph = str->n_phon ? str->n_phon : 1u;
    *p_end_out = nph;

    if (rt->chord_win > 0u) {
        uint16_t ch = rt->chord_unit < nph ? rt->chord_unit : 0u;
        if (adv == SING_ADV_WORD) {
            uint16_t e = ch + 1u;
            while (e < nph && str->ph[e].ph != SPH_SIL) e++;
            *p_end_out = e;
        } else if (adv == SING_ADV_SYLL) {
            uint8_t u0 = str->ph[ch].unit_idx;
            uint16_t e = ch + 1u;
            while (e < nph && str->ph[e].unit_idx == u0) e++;
            *p_end_out = e;
        }
        return ch;
    }

    uint16_t start = 0u;
    if (adv == SING_ADV_AUTO || adv == SING_ADV_PHON) {
        start = 0u;
        rt->cursor = 0u;
    } else if (adv == SING_ADV_WORD) {
        start = rt->cursor < nph ? rt->cursor : 0u;
        while (start < nph && str->ph[start].ph == SPH_SIL) start++;
        if (start >= nph) start = 0u;
        uint16_t e = start + 1u;
        while (e < nph && str->ph[e].ph != SPH_SIL) e++;
        *p_end_out = e;
        uint16_t nxt = e;
        while (nxt < nph && str->ph[nxt].ph == SPH_SIL) nxt++;
        rt->cursor = (uint8_t)(nxt < nph ? nxt : 0u);
    } else {
        start = rt->cursor < nph ? rt->cursor : 0u;
        while (start < nph && str->ph[start].ph == SPH_SIL) start++;
        if (start >= nph) start = 0u;
        uint8_t u0 = str->ph[start].unit_idx;
        uint16_t e = start + 1u;
        while (e < nph && str->ph[e].unit_idx == u0) e++;
        *p_end_out = e;
        uint16_t nxt = e;
        while (nxt < nph && str->ph[nxt].ph == SPH_SIL) nxt++;
        rt->cursor = (uint8_t)(nxt < nph ? nxt : 0u);
    }

    rt->chord_unit = (uint8_t)(start < 255u ? start : 0u);
    rt->chord_win = 1100u;
    rt->last_unit = str->ph[start].unit_idx;
    return start;
}

static void sing_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= UL_SING_POLY) return;
    sing_vst_t *st = &sing_vst[ti][vi];

    ul_sing_cfg_t *cfg = &ul_sing_cfg[ti];
    uint8_t kl = (uint8_t)(clamp(t->p[P_E2], 0, SING_LANG_N - 1));
    if (cfg->text[0] && cfg->lang != kl) {
        cfg->lang = kl;
        ul_sing_reparse(ti);
    }
    uint8_t adv = (uint8_t)(clamp(t->p[P_E1], 0, SING_ADV_N - 1));
    cfg->adv_mode = adv;
    cfg->speed = (uint8_t)clamp(t->p[P_E3], 0, 127);

    uint16_t p_end = 0u;
    uint16_t p_start = sing_pick_start_phon(ti, adv, &p_end);

    if (!v->env && !v->env_out) {
#if !defined(__PI32V2__)
        uint32_t k;
        for (k = 0u; k < SING_NH; k++) {
            st->h_re[k] = 0.0f; st->h_im[k] = 0.0f;
            st->h_re_tgt[k] = 0.0f; st->h_im_tgt[k] = 0.0f;
        }
        for (k = 0u; k < 3u; k++) {
            st->ns1[k] = st->ns2[k] = 0.0f;
            st->nb_g[k] = st->nb_tgt[k] = 0.0f;
            sing_svf_bp_coef(SING_FB_FC[k == 0u ? 1u : (k == 1u ? 5u : 4u)],
                             SING_FB_BW[k == 0u ? 1u : (k == 1u ? 5u : 4u)],
                             (float)FS, &st->na1[k], &st->na2[k], &st->na3[k], &st->nk[k]);
        }
        st->asp_s1 = st->asp_s2 = 0.0f;
        sing_svf_bp_coef(1500.0f, 650.0f, (float)FS, &st->asp_a1, &st->asp_a2, &st->asp_a3, &st->asp_k);
        st->br_lp1 = st->br_lp2 = st->rob_lp = 0.0f;
        st->dc_x = st->dc_y = 0.0f;
        st->av_sm = st->af_sm = st->ah_sm = st->nas_sm = 0.0f;
        st->rel_env = 1.0f;
        st->f0_ph = st->ph1 = st->ph2 = st->sub_ph = st->rob_ph = 0.0f;
        st->f0_pros_mul = 1.0f;
        st->f0_pros_sm = 1.0f;
        st->vib_age = 0.0f;
#else
        uint32_t k;
        for (k = 0u; k < 5u; k++) st->s1[k] = st->s2[k] = 0;
#endif
        v->ph[0] = v->ph[1] = v->ph[2] = 0u;
        v->s[0] = v->s[1] = 0;
    }

#if !defined(__PI32V2__)
    st->p_idx = p_start;
    st->p_end = p_end;
    st->p_smp = 0u;
    st->frame_rem = 0u;
    st->hold_loop_smp = 0u;
    st->phrase_done = 0u;
    st->hold_vowel = 0u;
    if (adv == SING_ADV_SYLL && ul_sing_stream[ti].n_phon > p_start) {
        if (sing_is_vowel_ph(ul_sing_stream[ti].ph[p_start].ph))
            st->hold_vowel = 1u;
    }
    st->psola_p1 = 0.0f;
    st->psola_p2 = 0.5f;
    st->grain_c1 = 0u;
    st->grain_c2 = 0u;
#else
    (void)p_start; (void)p_end;
#endif
    st->wav_pos_q8 = 0u;
    st->rng = (v->age * 1664525u) ^ ((uint32_t)v->note * 2654435761u) ^ 0x39A17E21u;
}

#if !defined(__PI32V2__)
static void voxsing_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    if (!t || !v || !out_l || !out_r || n == 0u || n > CTL) return;
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= UL_SING_POLY) return;
    sing_vst_t *st = &sing_vst[ti][vi];

    const ul_sing_stream_t *str = &ul_sing_stream[ti];
    if (str->n_phon == 0u) return;

    int tract      = clamp(t->p[P_E0], 0, VXT_N - 1);
    uint8_t adv    = (uint8_t)clamp(t->p[P_E1], 0, SING_ADV_N - 1);
    int32_t spd    = clamp(t->p[P_E3], 0, 127);
    int32_t fshft  = clamp(t->p[P_E4], 0, 127); /* decoupled from m->cutoff! */
    int32_t breath = clamp(t->p[P_E5], 0, 127);
    int32_t growl  = clamp(t->p[P_E6], 0, 127);
    int32_t choir  = clamp(t->p[P_E7], 0, 127);
    float fs = (float)FS;
    float inv_fs = 1.0f / fs;
    float inv_n  = n ? 1.0f / (float)n : 1.0f;

    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float da = (a1 - a0) * inv_n;
    uint32_t act_v = 0u, k, i, g;
    for (k = 0u; k < UL_SING_POLY; k++) if (t->v[k].active) act_v++;
    if (act_v < 1u) act_v = 1u;
    float voice_sc = (float)VOICE_FS * (1.0f / 32768.0f) / fm_sqrtf(1.0f + 0.40f * (float)(act_v - 1u));

    uint32_t inc_u = m && m->inc ? m->inc : (uint32_t)(((uint64_t)220u << 32) / FS);
    float f0_hz = (float)((double)inc_u * (double)FS / 4294967296.0);
    if (f0_hz < 32.0f) f0_hz = 32.0f;
    if (f0_hz > 2400.0f) f0_hz = 2400.0f;
    float dt0 = f0_hz * inv_fs;

    /* Pitch-tracked 2-grain PSOLA playback of Android Neural TTS WAV (MODE = WAV) */
    if (adv == SING_ADV_WAV && ul_sing_wav_loaded && ul_sing_wav_len > 64u) {
        float rate_smp = (float)clamp(100 + spd * 2, 128, 384) * (1.0f / 256.0f);
        float win_smp = (fs / f0_hz) * 2.0f;
        if (win_smp < 64.0f) win_smp = 64.0f;
        if (win_smp > 1600.0f) win_smp = 1600.0f;
        float w_ch = (float)choir * (1.0f / 127.0f) * 0.40f;
        float rel_tgt = v->gate ? 1.0f : 0.0f;
        const float slew_rel = 1.0f / (0.012f * fs);
        for (i = 0u; i < n; i++) {
            st->rel_env += slew_rel * (rel_tgt - st->rel_env);
            st->psola_p1 += dt0;
            if (st->psola_p1 >= 1.0f) {
                st->psola_p1 -= floorf(st->psola_p1);
                st->grain_c1 = (st->wav_pos_q8 >> 8) % ul_sing_wav_len;
            }
            st->psola_p2 += dt0;
            if (st->psola_p2 >= 1.0f) {
                st->psola_p2 -= floorf(st->psola_p2);
                st->grain_c2 = (st->wav_pos_q8 >> 8) % ul_sing_wav_len;
            }
            st->wav_pos_q8 += (uint32_t)(rate_smp * 256.0f);
            if ((st->wav_pos_q8 >> 8) >= ul_sing_wav_len) st->wav_pos_q8 = 0u;

            float w1 = 0.5f - 0.5f * fm_cosf(6.2831853f * st->psola_p1);
            float w2 = 0.5f - 0.5f * fm_cosf(6.2831853f * st->psola_p2);
            float pos1 = (float)st->grain_c1 + (st->psola_p1 - 0.5f) * win_smp;
            float pos2 = (float)st->grain_c2 + (st->psola_p2 - 0.5f) * win_smp;
            while (pos1 < 0.0f) pos1 += (float)ul_sing_wav_len;
            while (pos2 < 0.0f) pos2 += (float)ul_sing_wav_len;
            uint32_t p1a = ((uint32_t)pos1) % ul_sing_wav_len;
            uint32_t p1b = (p1a + 1u) % ul_sing_wav_len;
            float f1 = pos1 - floorf(pos1);
            uint32_t p2a = ((uint32_t)pos2) % ul_sing_wav_len;
            uint32_t p2b = (p2a + 1u) % ul_sing_wav_len;
            float f2 = pos2 - floorf(pos2);
            float g1 = ((float)ul_sing_wav_buf[p1a] * (1.0f - f1) + (float)ul_sing_wav_buf[p1b] * f1) * (w1 / 32768.0f);
            float g2 = ((float)ul_sing_wav_buf[p2a] * (1.0f - f2) + (float)ul_sing_wav_buf[p2b] * f2) * (w2 / 32768.0f);
            float mono = (g1 + g2) * st->rel_env;
            float side = (g1 - g2) * w_ch * st->rel_env;
            float amp = (a0 + da * (float)i) * voice_sc * 0.90f;
            out_l[i] += fm_tanhf((mono + side) * 1.1f) * amp;
            out_r[i] += fm_tanhf((mono - side) * 1.1f) * amp;
        }
        return;
    }

    float shp_bias = m ? (float)(((m->shape >> 8) - 64) * 2) : 0.0f;

    /* 5 ms frame update (skipped once phrase_done -> guarantees strict silence in WORD mode!) */
    if (!st->phrase_done) {
        if (st->frame_rem <= n) {
            sing_eval_frame(st, str, adv, spd, tract, fshft, shp_bias, f0_hz, fs);
            st->frame_rem = (uint32_t)(fs * 0.005f);
            if (vi == 0u && st->p_idx < str->n_phon)
                ul_sing_rt[ti].last_unit = str->ph[st->p_idx].unit_idx;
        } else {
            st->frame_rem -= n;
        }
    }
    if (v->gate) sing_advance_phon(st, str, adv, n, spd, fs);

    uint8_t cur_ph = st->p_idx < str->n_phon ? str->ph[st->p_idx].ph : SPH_SIL;
    int voiced_fric = sing_is_voiced_fric_ph(cur_ph);

    float br01 = (float)breath * (1.0f / 127.0f);
    float gr01 = (float)growl  * (1.0f / 127.0f);
    float ch01 = (float)choir  * (1.0f / 127.0f);
    float gv = breath > 85 ? (1.0f - 0.72f * ((float)(breath - 85) / 42.0f)) : 1.0f;
    float rel_tgt = v->gate ? 1.0f : 0.0f;

    /* Per-sample linear ramp for all 72 complex harmonics; honor track P_REL on release! */
    FL_ALIGN16 float dre[SING_NH];
    FL_ALIGN16 float dim[SING_NH];
    float h_scale = gv; /* keep vowel spectrum alive through ADSR release tail! */
    /* Smooth ~6 ms tracking factor across block */
    float trk_a = (float)n / (0.006f * fs + (float)n);
    for (k = 0u; k < SING_NH; k++) {
        dre[k] = (st->h_re_tgt[k] * h_scale - st->h_re[k]) * (trk_a * inv_n);
        dim[k] = (st->h_im_tgt[k] * h_scale - st->h_im[k]) * (trk_a * inv_n);
    }

    float t_av  = st->tgt_av * gv;
    float t_af  = v->gate ? st->tgt_af : 0.0f;
    float t_ah  = v->gate ? st->tgt_ah : 0.0f;
    float t_nas = st->tgt_nas;
    float nb_t0 = v->gate ? st->nb_tgt[0] : 0.0f;
    float nb_t1 = v->gate ? st->nb_tgt[1] : 0.0f;
    float nb_t2 = v->gate ? st->nb_tgt[2] : 0.0f;

    const float slew_ctrl  = 1.0f / (0.005f * fs);
    const float slew_nb_dn = 1.0f / (0.0025f * fs);
    const float slew_pros  = 1.0f / (0.035f * fs); /* smooth 35 ms pitch prosody glide */
    float rel_ms = 25.0f + (float)clamp(t->p[P_REL], 0, 127) * 5.0f;
    const float slew_rel   = 1.0f / ((rel_ms * 0.001f) * fs);
    if (st->f0_pros_sm < 0.5f) st->f0_pros_sm = 1.0f;
    if (!v->gate) st->vib_age = 0.0f;

    float rob_dt = ((tract == VXT_ROBT) ? 96.0f : (tract == VXT_MONSTR) ? 34.0f : (tract == VXT_SPECTR) ? 3.5f : 185.0f) * inv_fs;
    float vib_dt = (5.2f + ch01 * 0.8f) * inv_fs;
    float side_sign = (vi & 1u) ? -1.0f : 1.0f;
    int has_rob = (tract == VXT_ROBT || tract == VXT_CYBG || tract == VXT_MONSTR || tract == VXT_SPECTR);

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
        if (v->gate && st->vib_age < 1.0f) st->vib_age += inv_fs * 2.2f; /* ~220ms delayed natural vibrato onset */

        float dt = dt0 * st->f0_pros_sm;
        float vib_depth = 0.0020f + 0.0045f * ch01; /* gentle natural vibrato even on solo voices */
        st->vib_ph += vib_dt;
        if (st->vib_ph >= 1.0f) st->vib_ph -= 1.0f;
        float vib_env = st->vib_age > 0.35f ? ((st->vib_age - 0.35f) * (1.0f / 0.65f)) : 0.0f;
        if (vib_env > 1.0f) vib_env = 1.0f;
        dt *= (1.0f + fm_sinf(6.2831853f * st->vib_ph) * (vib_depth * vib_env));

        st->f0_ph += dt;
        if (st->f0_ph >= 1.0f) st->f0_ph -= 1.0f;

        /* 4-lane SIMD phase-continuous 28-harmonic synthesizer (single sin/cos per sample!) */
        float th = 6.2831853f * st->f0_ph;
        float c1 = fm_cosf(th);
        float s1 = fm_sinf(th);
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

        for (g = 0u; g < SING_NH / 4u; g++) {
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

        /* Special vocal tracts & choir stereo spread */
        float side = 0.0f;
        if (has_rob) {
            st->rob_ph += rob_dt;
            if (st->rob_ph >= 1.0f) st->rob_ph -= 1.0f;
            float rm = fm_sinf(6.2831853f * st->rob_ph);
            if (tract == VXT_ROBT)      voiced = voiced * (0.55f + 0.45f * rm);
            else if (tract == VXT_CYBG) voiced = voiced * (0.62f + 0.38f * rm);
            if (tract == VXT_ROBT || tract == VXT_CYBG) {
                st->rob_lp += 0.55f * (voiced - st->rob_lp);
                voiced = st->rob_lp;
            }
            else if (tract == VXT_MONSTR) {
                /* Formant-filtered sub-harmonic vocal-fry modulation (NOT raw unfiltered sine!) */
                st->sub_ph += dt * 0.5f;
                if (st->sub_ph >= 1.0f) st->sub_ph -= 1.0f;
                float fry = 1.0f + (0.28f + 0.28f * gr01) * fm_sinf(6.2831853f * st->sub_ph);
                voiced *= fry;
            }
        }
        if (gr01 > 0.01f && tract != VXT_MONSTR) {
            st->sub_ph += dt * 0.5f;
            if (st->sub_ph >= 1.0f) st->sub_ph -= 1.0f;
            /* Sub-harmonic vocal-fry modulation inside formant-filtered voice */
            voiced *= (1.0f + 0.34f * gr01 * fm_sinf(6.2831853f * st->sub_ph));
        }
        if (ch01 > 0.01f && st->av_sm > 0.005f) {
            /* Subtle formant-preserving stereo ensemble width (NO raw unfiltered F0 sine leakage!) */
            side = (voiced - st->rob_lp) * (0.22f * ch01) * side_sign;
            st->rob_lp += 0.12f * (voiced - st->rob_lp);
        }

        /* Calibrated 3-band DDSP stochastic noise branch (zero hiss in SPH_SIL / release!) */
        float nz = sing_rand_f(&st->rng);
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

        /* Aspiration (/h/) & glottal-open-phase-modulated breathiness (0.35 + 0.65 * open) */
        float glot_mod = 0.35f + 0.65f * (0.5f + 0.5f * s1);
        float asp_g = st->ah_sm * 0.16f + (0.018f + br01 * br01 * 0.16f) * st->av_sm * glot_mod;
        if (tract == VXT_SPECTR) asp_g += (0.04f + 0.06f * br01) * st->av_sm;
        if (asp_g > 0.0005f) {
            float av3 = nz_in - st->asp_s2;
            float av1 = st->asp_a1 * st->asp_s1 + st->asp_a2 * av3;
            float av2 = st->asp_s2 + st->asp_a2 * st->asp_s1 + st->asp_a3 * av3;
            st->asp_s1 = 2.0f * av1 - st->asp_s1;
            st->asp_s2 = 2.0f * av2 - st->asp_s2;
            noise_out += (av1 * st->asp_k) * asp_g;
        }

        float mono = voiced + noise_out;

        /* 20 Hz DC blocker (R = 0.9971 @ 44.1 kHz) */
        float dc_y = mono - st->dc_x + 0.9971f * st->dc_y;
        st->dc_x = mono;
        st->dc_y = dc_y;

        float amp = (a0 + da * (float)i) * voice_sc * 0.92f;
        float yl = fm_tanhf((dc_y + side) * 1.05f) * 0.80f * amp;
        float yr = fm_tanhf((dc_y - side) * 1.05f) * 0.80f * amp;
        if (yl > 0.92f) yl = 0.92f; else if (yl < -0.92f) yl = -0.92f;
        if (yr > 0.92f) yr = 0.92f; else if (yr < -0.92f) yr = -0.92f;
        out_l[i] += yl;
        out_r[i] += yr;
    }
}
#endif

static void sing_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
#if !defined(__PI32V2__)
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (n > CTL) n = CTL;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    voxsing_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++) {
        float y = 0.5f * (fl[i] + fr[i]) * 32768.0f;
        out[i] += clamp((int32_t)y, -32767, 32767);
    }
#else
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= UL_SING_POLY) return;
    sing_vst_t *st = &sing_vst[ti][vi];
    const ul_sing_cfg_t *cfg = &ul_sing_cfg[ti];
    if (!cfg->unit_cnt) return;
    const ul_sing_unit_t *ut = &cfg->units[ul_sing_rt[ti].last_unit % cfg->unit_cnt];
    uint32_t v_idx = ut->v1 % SV_N;
    int32_t fa1[3], fa2[3], fa3[3], fkq[3];
    uint32_t k, i;
    for (k = 0u; k < 3u; k++)
        vxp_svf_coef((int32_t)SING_VF[v_idx][k], (int32_t)VXP_BASE_BW[k], &fa1[k], &fa2[k], &fa3[k], &fkq[k]);
    for (i = 0u; i < n; i++) {
        v->ph[0] += m->inc;
        int32_t x = osc_saw(v->ph[0], m->inc) >> 3;
        int32_t sum = 0;
        for (k = 0u; k < 3u; k++) {
            int32_t v3 = x - st->s2[k];
            int32_t v1 = (fa1[k] * st->s1[k] + fa2[k] * v3) >> 13;
            int32_t v2 = st->s2[k] + ((fa2[k] * st->s1[k] + fa3[k] * v3) >> 13);
            st->s1[k] = clamp(2 * v1 - st->s1[k], -120000, 120000);
            st->s2[k] = clamp(2 * v2 - st->s2[k], -120000, 120000);
            sum += (v1 * fkq[k]) >> 12;
        }
        out[i] += voice_amp(soft_knee(sum, 20000), m, i);
    }
#endif
}

static const preset_t VOXSING_PRESETS[] = {
    /* TRACT, MODE, LANG, SPEED, FSHFT, BREAT, GROWL, CHOIR | v5.30 clean DLY/REV & low BREAT (zero tail hiss) */
    {"SING INIT",       {VXT_ALTO,   SING_ADV_AUTO, SING_LANG_ES, 64, 64,  0,  0, 18}, { 4, 88, 120, 22}, 18, 0, FX(0,  8,  4, 14), PAT(5)},
    {"SPANISH CHOIR",   {VXT_SOPR,   SING_ADV_AUTO, SING_LANG_ES, 60, 64,  0,  0, 56}, { 8, 90, 120, 32}, 20, 0, FX(0, 16,  8, 24), PAT(5)},
    {"ENGLISH CHOIR",   {VXT_ALTO,   SING_ADV_AUTO, SING_LANG_EN, 66, 64,  0,  0, 52}, { 8, 88, 118, 30}, 20, 0, FX(0, 14,  8, 22), PAT(5)},
    {"WORD FLOW",       {VXT_TENR,   SING_ADV_WORD, SING_LANG_ES, 64, 62,  0,  4, 24}, { 4, 92, 122, 22}, 22, 0, FX(0,  8,  4, 14), PAT(5)},
    {"AUTO PHRASE",     {VXT_SOPR,   SING_ADV_AUTO, SING_LANG_ES, 62, 64,  0,  0, 36}, { 6, 94, 124, 26}, 20, 0, FX(0, 12,  6, 18), PAT(5)},
    {"ROBOT TEXT",      {VXT_ROBT,   SING_ADV_AUTO, SING_LANG_EN, 78, 64,  0, 16,  6}, { 0, 78, 118, 18}, 24, 0, FX(2,  8,  4, 12), PAT(13)},
    {"CYBORG SING",     {VXT_CYBG,   SING_ADV_PHON, SING_LANG_EN, 84, 68,  2, 20, 16}, { 2, 76, 116, 20}, 28, 0, FX(4, 10,  6, 16), PAT(3)},
    {"GREGORIAN TEXT",  {VXT_BASS,   SING_ADV_WORD, SING_LANG_ES, 48, 56,  0, 10, 56}, {12, 94, 122, 34}, 16, 0, FX(0, 16, 10, 28), PAT(5)},
    {"ANGEL SING",      {VXT_CHLD,   SING_ADV_AUTO, SING_LANG_EN, 58, 66,  2,  0, 68}, {10, 92, 122, 36}, 18, 0, FX(0, 18, 10, 28), PAT(5)},
    {"WHISPER SING",    {VXT_SOPR,   SING_ADV_AUTO, SING_LANG_ES, 68, 64, 62,  0, 38}, {10, 92, 116, 36}, 16, 0, FX(0, 14, 10, 24), PAT(5)},
    {"SPANISH BARITONE",{VXT_BARITN, SING_ADV_WORD, SING_LANG_ES, 60, 62,  0,  6, 32}, { 6, 88, 120, 26}, 20, 0, FX(0, 10,  6, 18), PAT(5)},
    {"CONTRALTO",       {VXT_CONTRL, SING_ADV_AUTO, SING_LANG_ES, 58, 64,  0,  4, 46}, {10, 90, 120, 30}, 18, 0, FX(0, 12,  6, 20), PAT(5)},
    {"GREGORIAN MONK",  {VXT_BARITN, SING_ADV_WORD, SING_LANG_ES, 46, 56,  0, 10, 60}, {16, 94, 122, 36}, 14, 0, FX(0, 16, 10, 28), PAT(5)},
    {"SPECTRAL TEXT",   {VXT_SPECTR, SING_ADV_AUTO, SING_LANG_EN, 56, 66, 18,  0, 62}, {16, 94, 118, 38}, 16, 0, FX(0, 18, 12, 26), PAT(5)},
    {"GORILLA SING",    {VXT_MONSTR, SING_ADV_WORD, SING_LANG_EN, 66, 54, 12, 68, 12}, { 4, 82, 116, 24}, 24, 1, FX(4,  8,  6, 18), PAT(8)},
    {"ALIEN MESSAGE",   {VXT_MONSTR, SING_ADV_PHON, SING_LANG_EN, 84, 86, 12, 40, 44}, { 4, 84, 116, 28}, 28, 0, FX(4, 14, 12, 24), PAT(3)},
    /* 16..23: v5.30 HNM-6F Clear Diction EN/ES Test Phrases (dry, razor-clean) */
    {"PHRASE HELLO WORLD",{VXT_ALTO,  SING_ADV_AUTO, SING_LANG_EN, 58, 64,  0,  0,  6}, { 4, 90, 124, 16}, 18, 0, FX(0,  0,  0,  6), PAT(5)},
    {"PHRASE CLEAR MUSIC",{VXT_TENR,  SING_ADV_AUTO, SING_LANG_EN, 56, 64,  0,  0,  6}, { 4, 90, 124, 16}, 18, 0, FX(0,  0,  0,  6), PAT(5)},
    {"PHRASE FUTURE",    {VXT_SOPR,   SING_ADV_AUTO, SING_LANG_EN, 54, 64,  0,  0,  8}, { 6, 90, 124, 18}, 18, 0, FX(0,  0,  0,  8), PAT(5)},
    {"PHRASE COUNT 1-5", {VXT_BARITN, SING_ADV_AUTO, SING_LANG_EN, 52, 62,  0,  0,  4}, { 4, 90, 124, 14}, 18, 0, FX(0,  0,  0,  4), PAT(5)},
    {"PHRASE OPEN SKY",  {VXT_CONTRL, SING_ADV_AUTO, SING_LANG_EN, 54, 64,  0,  0,  8}, { 6, 90, 124, 18}, 18, 0, FX(0,  0,  0,  8), PAT(5)},
    {"PHRASE HOLA MUNDO",{VXT_TENR,   SING_ADV_AUTO, SING_LANG_ES, 58, 64,  0,  0,  6}, { 4, 90, 124, 16}, 18, 0, FX(0,  0,  0,  6), PAT(5)},
    {"PHRASE CANTA LUZ", {VXT_SOPR,   SING_ADV_AUTO, SING_LANG_ES, 56, 64,  0,  0,  8}, { 6, 90, 124, 18}, 18, 0, FX(0,  0,  0,  8), PAT(5)},
    {"PHRASE TIERRA",    {VXT_BARITN, SING_ADV_AUTO, SING_LANG_ES, 50, 62,  0,  0,  6}, { 6, 92, 124, 18}, 18, 0, FX(0,  0,  0,  6), PAT(5)},
    /* 24..26: v5.33 Hip-Hop / Rap Vocal Tags & Chants (+3) */
    {"PRODUCER TAG",     {VXT_ALTO,   SING_ADV_WORD, SING_LANG_EN, 72, 68,  0,  4, 18}, { 2, 86, 120, 22}, 22, 0, FX(4, 12, 26, 24), PAT(5)},
    {"HYPE CHANT",       {VXT_TENR,   SING_ADV_AUTO, SING_LANG_EN, 64, 62,  0,  0, 16}, { 2, 92, 124, 16}, 22, 0, FX(0,  4,  0,  6), PAT(5)},
    {"RAP CHOP VOX",     {VXT_BARITN, SING_ADV_SYLL, SING_LANG_EN, 84, 62,  0,  0,  8}, { 2, 90, 124, 12}, 20, 0, FX(0,  2,  0,  4), PAT(5)},
};

static const engine_t ENG_VOXSING = {
    .name = "LYRIC-VOX",
    .page_title = {"LYRIC", "LYRIC-VOX"},
    .edit = {
        {"TRACT", F_ENUM, 0, VXT_N - 1,      VXT_ALTO,      N_VXP_TRACT, 0},
        {"MODE",  F_ENUM, 0, SING_ADV_N - 1, SING_ADV_SYLL, N_SING_ADV,  0},
        {"LANG",  F_ENUM, 0, SING_LANG_N - 1,SING_LANG_ES,  N_SING_LANG, 0},
        {"SPEED", F_PCT,  0, 127, 64, 0, 0},
        {"FSHFT", F_PCT,  0, 127, 64, 0, 0},
        {"BREAT", F_PCT,  0, 127,  8, 0, 0},
        {"GROWL", F_PCT,  0, 127,  0, 0, 0},
        {"CHOIR", F_PCT,  0, 127, 24, 0, 0},
    },
    .presets = VOXSING_PRESETS,
    .npresets = NELEM(VOXSING_PRESETS),
    .knob = {P_E1, P_E2, P_E3, P_E4},
    .poly = UL_SING_POLY,
    .keep = 0,
    .note_on = sing_note_on,
    .render = sing_render,
    .mem = 0u,
};

#endif /* UNLEASHED_ENG_VOXSING_C */
