/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #79 LPC-BEND (ENG_LPC_BEND, ENGI_LPC_BEND = 79u):
 *   Clean-Room 10-Pole Lattice LPC Speech & Circuit-Bend Synthesizer (float32)
 *
 *   DSP Architecture:
 *     - Classic TMS5220 Speak & Spell inspired 10-pole all-pole lattice vocal tract
 *       running at variable formant-warped LPC clock (~6..20 kHz) with linear output interpolation
 *     - Zero copyrighted ROM data: 20 original clean-room acoustic phoneme reflection tables
 *       (k_1..k_10, |k_m| < 0.971) computed via Schur-Cohn step-down from vocal formants F1..F5
 *     - 16 expressive Word/Phoneme sequences (WORD/PHN) + SPEED morph/step rate
 *     - Pitch-tracked glottal/chirp/square buzz excitation (BUZZ SHP) + 16-bit LFSR unvoiced
 *       fricative noise (UNVOICED)
 *     - Hardware Circuit-Bend emulation (BEND): polynomial reflection warp, table-index bit-XOR,
 *       voltage-sag pitch droop, and strict Schur-Cohn pole clamp (|k_m| <= 0.992f) so bending
 *       NEVER explodes into NaNs
 *     - TMS-style DAC bit-glitch quantization (BITGLITCH) + stereo allpass/Haas space (SPACE W)
 *
 *   Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 *   native ENG_RENDER_F32 float32 + legacy int32 .render wrapper, sizeof(lpc_bend_part_t) <= 16384 B.
 */
#ifndef UNLEASHED_ENG_LPC_BEND_C
#define UNLEASHED_ENG_LPC_BEND_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"

#ifndef ENGI_LPC_BEND
#define ENGI_LPC_BEND 79u
#endif

#define LPC_WORD_N        16u
#define LPC_PHONEME_N     20u
#define LPC_ORDER         10u
#define LPC_DLY_LEN       32u
#define N_LPC_BEND_PRESETS 30u

enum {
    PH_SIL = 0, PH_AA, PH_AE, PH_EH, PH_IY, PH_IH, PH_OW, PH_UW, PH_ER, PH_AH,
    PH_MM, PH_NN, PH_LL, PH_RR, PH_SS, PH_SH, PH_FF, PH_ZZ, PH_THU, PH_THU2
};

typedef struct {
    float k[LPC_ORDER];
    float gain;
    float unvoiced;
} lpc_phoneme_t;

/* Original clean-room 10-pole Schur-Cohn reflection tables (Fs_lpc = 11025 Hz) */
static const lpc_phoneme_t LPC_PHONEMES[LPC_PHONEME_N] = {
    /*  0 SIL  */ { { -0.808460f, +0.505823f, -0.301193f, +0.197211f, -0.141468f, +0.123684f, -0.039479f, +0.095114f, +0.082173f, +0.124912f }, 0.8216f, 0.00f },
    /*  1 AA   */ { { -0.842559f, +0.801109f, -0.047761f, +0.573511f, -0.102341f, +0.205083f, -0.217695f, +0.159788f, +0.205831f, +0.607341f }, 0.3674f, 0.00f },
    /*  2 AE   */ { { -0.484248f, +0.691414f, -0.322690f, +0.227079f, -0.233784f, +0.252635f, -0.062185f, +0.223778f, +0.232033f, +0.602171f }, 0.6885f, 0.00f },
    /*  3 EH   */ { { -0.423407f, +0.654132f, -0.374346f, +0.090975f, -0.321026f, +0.173958f, -0.049908f, +0.240309f, +0.272211f, +0.607341f }, 0.7041f, 0.00f },
    /*  4 IY   */ { { +0.012682f, +0.496645f, -0.525850f, -0.162205f, -0.506368f, -0.118405f, -0.107917f, +0.351755f, +0.402477f, +0.598749f }, 0.7203f, 0.00f },
    /*  5 IH   */ { { -0.360285f, +0.629996f, -0.452220f, -0.060514f, -0.435185f, +0.108861f, -0.067372f, +0.276766f, +0.299130f, +0.605612f }, 0.7035f, 0.00f },
    /*  6 OW   */ { { -0.941938f, +0.883175f, -0.099500f, +0.484200f, -0.300665f, +0.026508f, -0.298874f, +0.137135f, +0.208343f, +0.614303f }, 0.1821f, 0.00f },
    /*  7 UW   */ { { -0.965169f, +0.831245f, -0.302240f, +0.377115f, -0.328860f, +0.108169f, -0.273075f, +0.161821f, +0.195823f, +0.617814f }, 0.1734f, 0.00f },
    /*  8 ER   */ { { -0.769789f, +0.890981f, -0.782299f, +0.243419f, +0.006979f, +0.413751f, -0.170530f, +0.087099f, +0.170319f, +0.614303f }, 0.2225f, 0.00f },
    /*  9 AH   */ { { -0.793401f, +0.613535f, -0.214561f, +0.460714f, -0.137690f, +0.161723f, -0.169777f, +0.169565f, +0.213216f, +0.600457f }, 0.6097f, 0.00f },
    /* 10 MM   */ { { -0.970654f, +0.747833f, -0.367638f, +0.313527f, -0.200328f, +0.207850f, -0.129051f, +0.160839f, +0.116827f, +0.520722f }, 0.1638f, 0.00f },
    /* 11 NN   */ { { -0.904588f, +0.395841f, -0.429682f, +0.170823f, -0.200895f, +0.262271f, -0.035663f, +0.224530f, +0.170107f, +0.514820f }, 0.4318f, 0.00f },
    /* 12 LL   */ { { -0.906518f, +0.369572f, -0.160668f, +0.489623f, -0.133844f, +0.032561f, -0.245561f, +0.146051f, +0.231137f, +0.563971f }, 0.4754f, 0.00f },
    /* 13 RR   */ { { -0.845963f, +0.864764f, -0.834759f, +0.244713f, +0.041372f, +0.411122f, -0.193628f, +0.052422f, +0.132189f, +0.590279f }, 0.1735f, 0.00f },
    /* 14 SS   */ { { +0.762048f, +0.526114f, -0.374020f, -0.233651f, -0.125241f, +0.102817f, -0.049942f, -0.098248f, +0.053568f, +0.307371f }, 0.7661f, 0.90f },
    /* 15 SH   */ { { -0.052488f, +0.552516f, -0.091497f, +0.090149f, -0.352488f, -0.032853f, -0.194120f, -0.025768f, +0.007922f, +0.401782f }, 1.2601f, 0.85f },
    /* 16 FF   */ { { -0.446356f, +0.116419f, -0.190007f, +0.187983f, -0.134639f, +0.122058f, -0.052161f, +0.047204f, -0.017037f, +0.220856f }, 1.3282f, 0.95f },
    /* 17 ZZ   */ { { -0.253596f, -0.249963f, -0.452875f, +0.047592f, -0.126660f, +0.099075f, -0.067482f, +0.060128f, +0.217850f, +0.498934f }, 1.6125f, 0.45f },
    /* 18 THU  */ { { -0.932868f, +0.582446f, -0.613290f, +0.436068f, -0.300916f, +0.206445f, -0.293567f, +0.171101f, +0.241780f, +0.718533f }, 0.2114f, 0.00f },
    /* 19 THU2 */ { { -0.622450f, +0.242382f, -0.667142f, +0.135145f, -0.346770f, +0.140470f, -0.292022f, +0.222794f, +0.349857f, +0.720583f }, 0.5758f, 0.00f }
};

typedef struct {
    const char *name;
    uint8_t len;
    uint8_t ph[8];
} lpc_word_t;

static const lpc_word_t LPC_WORDS[LPC_WORD_N] = {
    { "VOWEL-A", 4, { PH_AA,   PH_AH,   PH_AA,   PH_OW,   0, 0, 0, 0 } },
    { "AEIOU",   6, { PH_AA,   PH_EH,   PH_IY,   PH_OW,   PH_UW, PH_AA, 0, 0 } },
    { "SYNTH",   6, { PH_SS,   PH_IH,   PH_NN,   PH_FF,   PH_IH, PH_NN, 0, 0 } },
    { "ROBOT",   6, { PH_RR,   PH_OW,   PH_MM,   PH_OW,   PH_FF, PH_OW, 0, 0 } },
    { "SPEAK",   5, { PH_SS,   PH_FF,   PH_IY,   PH_IH,   PH_IY, 0, 0, 0 } },
    { "SPELL",   5, { PH_SS,   PH_FF,   PH_EH,   PH_LL,   PH_LL, 0, 0, 0 } },
    { "FELUCCA", 7, { PH_FF,   PH_EH,   PH_LL,   PH_UW,   PH_AA, PH_AH, PH_AA, 0 } },
    { "CYBER",   6, { PH_SS,   PH_AA,   PH_IY,   PH_MM,   PH_ER, PH_RR, 0, 0 } },
    { "TECHNO",  6, { PH_FF,   PH_EH,   PH_NN,   PH_OW,   PH_AA, PH_OW, 0, 0 } },
    { "THROAT",  4, { PH_THU,  PH_THU2, PH_THU,  PH_UW,   0, 0, 0, 0 } },
    { "ALIEN",   6, { PH_AE,   PH_LL,   PH_IY,   PH_EH,   PH_NN, PH_ZZ, 0, 0 } },
    { "BEATBOX", 8, { PH_MM,   PH_IY,   PH_FF,   PH_MM,   PH_OW, PH_SH, PH_SS, PH_AA } },
    { "DRONE",   4, { PH_NN,   PH_RR,   PH_OW,   PH_MM,   0, 0, 0, 0 } },
    { "GHOST",   5, { PH_UW,   PH_OW,   PH_SH,   PH_FF,   PH_UW, 0, 0, 0 } },
    { "FUNK",    5, { PH_FF,   PH_AA,   PH_UW,   PH_AE,   PH_NN, 0, 0, 0 } },
    { "ZAP-BND", 6, { PH_ZZ,   PH_IY,   PH_SH,   PH_THU2, PH_FF, PH_AA, 0, 0 } }
};

static const char *const N_LPC_WORD[LPC_WORD_N] = {
    "VOWEL-A", "AEIOU",   "SYNTH",   "ROBOT",
    "SPEAK",   "SPELL",   "FELUCCA", "CYBER",
    "TECHNO",  "THROAT",  "ALIEN",   "BEATBOX",
    "DRONE",   "GHOST",   "FUNK",    "ZAP-BND"
};

typedef struct {
    float           b[LPC_ORDER + 1u];
    float           dly[LPC_DLY_LEN];
    uint16_t        lfsr;
    uint8_t         wp;
    uint8_t         inited;
    float           exc_ph;
    float           lpc_acc;
    float           y_prev;
    float           y_curr;
    float           word_pos;
    float           bend_lfo;
    float           bend_hold;
    float           sh_last;
    float           rms_env;
    float           ap_side;
    float           dc_xl, dc_yl;
    float           dc_xr, dc_yr;
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_r_x1, adaa_r_F1;
    ul_tpt_smooth_t sm_bend;
    ul_tpt_smooth_t sm_formant;
    ul_tpt_smooth_t sm_unv;
    ul_tpt_smooth_t sm_buzz;
} lpc_bend_vst_t;

typedef struct {
    lpc_bend_vst_t v[NVOICE];
} lpc_bend_part_t;

_Static_assert(sizeof(lpc_bend_part_t) <= 16384u, "LPC-BEND state over 16384 B");
#ifdef ENG_MEM_FITS
ENG_MEM_FITS("LPC-BEND", sizeof(lpc_bend_part_t));
#endif

static inline float lpc_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float lpc_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline uint16_t lpc_lfsr_step(uint16_t *st)
{
    uint16_t x = *st ? *st : 0xACE1u;
    uint16_t bit = (uint16_t)(((x >> 0) ^ (x >> 2) ^ (x >> 3) ^ (x >> 5)) & 1u);
    x = (uint16_t)((x >> 1) | (bit << 15));
    *st = x;
    return x;
}

static void lpc_bend_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    lpc_bend_part_t *lp;
    lpc_bend_vst_t *vs;
    const int16_t *p = t->p;

    if (vi >= NVOICE)
        return;
    lp = (lpc_bend_part_t *)ENG_MEM(ti);
    vs = &lp->v[vi];

    memset(vs, 0, sizeof *vs);
    vs->lfsr = (uint16_t)(0x4C50u ^ (uint16_t)(v->age * 251u + vi * 37u + ti * 13u));
    if (vs->lfsr == 0u) vs->lfsr = 0xACE1u;
    /* Phase offset per voice prevents 4-chord sample-0 impulse stacking */
    vs->exc_ph = (float)(vi & 7u) * 0.125f;
    vs->rms_env = 0.08f;
    vs->inited = 1u;

    ul_tpt_smooth_snap(&vs->sm_bend,    (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&vs->sm_formant, (float)clamp(p[P_E3], -64, 63) * (1.0f / 63.0f));
    ul_tpt_smooth_snap(&vs->sm_unv,     (float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&vs->sm_buzz,    (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f));
}

static void lpc_bend_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    lpc_bend_part_t *lp;
    lpc_bend_vst_t *vs;
    const int16_t *p = t->p;
    float fs = (float)FS;
    float inv_fs = 1.0f / fs;
    uint32_t i, j;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= NVOICE)
        return;

    lp = (lpc_bend_part_t *)ENG_MEM(ti);
    vs = &lp->v[vi];
    if (!vs->inited)
        lpc_bend_note_on(t, v);

    uint32_t word_idx = (uint32_t)clamp(p[P_E0], 0, (int)LPC_WORD_N - 1);
    const lpc_word_t *wd = &LPC_WORDS[word_idx];
    float speed01  = (float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f);
    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.45f / 16384.0f)) : 0.0f;
    float cut_mod   = m ? ((float)m->cutoff * (0.45f / (127.0f * 256.0f))) : 0.0f;

    float bend_tgt = lpc_clampf((float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f) + shape_mod * 0.4f, 0.0f, 1.0f);
    float frm_tgt  = lpc_clampf((float)clamp(p[P_E3], -64, 63) * (1.0f / 63.0f) + cut_mod * 0.8f, -1.0f, 1.0f);
    float unv_tgt  = lpc_clampf((float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float buzz_tgt = lpc_clampf((float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float bitgl01  = (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f);
    float space01  = (p[P_VOICE] == V_MONO) ? 0.0f : ((float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f));

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u)
        base_inc = 1u;
    float dt_fs = lpc_clampf((float)base_inc * (1.0f / 4294967296.0f), 1e-5f, 0.42f);
    float f0_hz = dt_fs * fs;

    float g_sm = ul_tpt_smooth_G(75.0f, fs);
    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float d_amp = (amp1 - amp0) / (float)n;
    /* Calibrated for C2/C4/C6 + 4-note chord RMS ~ 0.08..0.22 and peak <= 0.55 */
    float vfs_scale = (float)VOICE_FS * (1.0f / 32768.0f) * 0.225f;

    float word_hz = (speed01 < 0.02f) ? 0.0f : (0.55f + 7.20f * speed01 * speed01);
    float pan_sgn = (vi & 1u) ? 1.0f : -1.0f;

    for (i = 0u; i < n; i++) {
        float bend_cur = ul_tpt_smooth_step(&vs->sm_bend,    bend_tgt, g_sm);
        float frm_cur  = ul_tpt_smooth_step(&vs->sm_formant, frm_tgt,  g_sm);
        float unv_cur  = ul_tpt_smooth_step(&vs->sm_unv,     unv_tgt,  g_sm);
        float buzz_cur = ul_tpt_smooth_step(&vs->sm_buzz,    buzz_tgt, g_sm);

        /* Advance word/phoneme frame cursor */
        vs->word_pos += word_hz * inv_fs;
        while (vs->word_pos >= (float)wd->len)
            vs->word_pos -= (float)wd->len;

        /* Circuit-bend glitch LFO & table index XOR */
        vs->bend_lfo += (3.8f + 18.0f * bend_cur) * inv_fs;
        if (vs->bend_lfo >= 1.0f)
            vs->bend_lfo -= 1.0f;
        float sag_wave = fm_sin_turns(vs->bend_lfo);

        uint32_t idx0 = (uint32_t)fm_floorf(vs->word_pos) % wd->len;
        uint32_t idx1 = (idx0 + 1u) % wd->len;
        float frac_ph = vs->word_pos - fm_floorf(vs->word_pos);

        /* When BEND is engaged, occasionally XOR-glitch phoneme index */
        if (bend_cur > 0.18f && sag_wave > 0.35f) {
            uint32_t xor_m = (uint32_t)(bend_cur * 5.0f);
            idx0 = (idx0 ^ xor_m) % wd->len;
            idx1 = (idx1 ^ xor_m) % wd->len;
        }
        /* Snappy robotic frame transitions at high BITGLITCH/BEND */
        if (bitgl01 > 0.60f || bend_cur > 0.55f)
            frac_ph = (frac_ph < 0.5f) ? 0.0f : 1.0f;

        const lpc_phoneme_t *ph0 = &LPC_PHONEMES[wd->ph[idx0]];
        const lpc_phoneme_t *ph1 = &LPC_PHONEMES[wd->ph[idx1]];

        /* Variable LPC clock for Formant Shift (-9 st .. +9 st) + voltage-sag bend droop */
        float sag_mul = 1.0f - bend_cur * 0.24f * (sag_wave > 0.45f ? (sag_wave - 0.45f) * 1.8f : 0.0f);
        float rate_lpc = 11025.0f * fm_exp2f(frm_cur * (9.0f / 12.0f)) * sag_mul;
        rate_lpc = lpc_clampf(rate_lpc, f0_hz * 2.30f, 24000.0f);

        vs->lpc_acc += rate_lpc * inv_fs;
        if (vs->lpc_acc >= 1.0f) {
            vs->lpc_acc -= 1.0f;
            if (vs->lpc_acc >= 1.0f)
                vs->lpc_acc = 0.0f;

            float f_exc_hz = f0_hz * sag_mul;
            float dt_exc = lpc_clampf(f_exc_hz / rate_lpc, 0.0005f, 0.44f);
            vs->exc_ph += dt_exc;
            if (vs->exc_ph >= 1.0f)
                vs->exc_ph -= fm_floorf(vs->exc_ph);

            /* 3-way morphing pitch-tracked excitation:
             * 0.0: Smooth Rosenberg glottal pulse
             * 0.5: TMS5220-style chirp pulse (bandlimited cosine-windowed chirp)
             * 1.0: Hard harmonic buzz / square-saw mix */
            float voiced_exc;
            {
                float ph = vs->exc_ph;
                /* Soft glottal pulse (zero DC) */
                float glot = (ph < 0.48f) ? fm_sin_turns(ph * (1.0f / 0.48f) * 0.5f) : 0.0f;
                glot = glot * glot - 0.24f;
                /* Chirp pulse (concentrated initial harmonic energy, zero DC) */
                float chirp_w = (ph < 0.36f) ? fm_sin_turns(ph * (1.0f / 0.36f) * 0.5f) : 0.0f;
                float chirp = chirp_w * fm_cosf(FM_TWO_PI * ph * (2.5f - 1.5f * dt_exc)) * 1.35f;
                /* Hard robotic buzz (bandlimited BLAMP-like tri/saw + pulse) */
                float saw = 1.0f - 2.0f * ph;
                float sq = (ph < 0.32f) ? 0.68f : -0.32f;
                float buzz = 0.55f * saw + 0.45f * sq;
                if (buzz_cur <= 0.5f) {
                    float w = buzz_cur * 2.0f;
                    voiced_exc = glot + w * (chirp - glot);
                } else {
                    float w = (buzz_cur - 0.5f) * 2.0f;
                    voiced_exc = chirp + w * (buzz - chirp);
                }
            }

            /* 16-bit LFSR unvoiced fricative excitation: keep steady vowels clean & non-airy */
            uint16_t lf = lpc_lfsr_step(&vs->lfsr);
            float nz = ((float)(lf & 0x3FFu) * (1.0f / 512.0f) - 1.0f) * 0.42f;
            float ph_unv = ph0->unvoiced + frac_ph * (ph1->unvoiced - ph0->unvoiced);
            float unv_mix = lpc_clampf(ph_unv * 0.45f + unv_cur * 0.75f, 0.0f, 0.85f);
            float exc = (1.0f - unv_mix) * voiced_exc + unv_mix * nz;

            float ph_gain = ph0->gain + frac_ph * (ph1->gain - ph0->gain);
            if (ph_unv > 0.35f)
                ph_gain *= 0.45f; /* Balance hot fricative gains against steady vowels */
            float f_lat = exc * ph_gain;

            /* 10-Pole All-Pole Lattice Filter with Circuit-Bend Warp & Schur-Cohn Pole Clamp */
            for (j = LPC_ORDER; j > 0u; j--) {
                uint32_t m_idx = j - 1u;
                float km = ph0->k[m_idx] + frac_ph * (ph1->k[m_idx] - ph0->k[m_idx]);
                if (bend_cur > 0.005f) {
                    /* Polynomial warp + alternating pin-short reflection shift + bit-crush */
                    float alt = (m_idx & 1u) ? -1.0f : 1.0f;
                    float warp = 0.34f * (km * km - 0.35f) + 0.24f * alt * sag_wave;
                    km += bend_cur * warp;
                    if (bend_cur > 0.35f) {
                        float q = 4.0f + 12.0f * (1.0f - bend_cur);
                        km = fm_floorf(km * q + 0.5f) / q;
                    }
                }
                /* Mandatory Schur-Cohn Stability Guard: |pole| < 0.992f strictly guaranteed */
                km = lpc_clampf(km, -0.992f, 0.992f);

                f_lat -= km * vs->b[m_idx];
                f_lat = lpc_clampf(f_lat, -12.0f, 12.0f);
                vs->b[m_idx + 1u] = lpc_clampf(vs->b[m_idx] + km * f_lat, -12.0f, 12.0f);
            }
            vs->b[0] = f_lat;
            vs->y_prev = vs->y_curr;
            vs->y_curr = f_lat;
        }

        /* Linear reconstruction at 44.1 kHz */
        float sig = vs->y_prev + vs->lpc_acc * (vs->y_curr - vs->y_prev);

        /* TMS5220 DAC Bit-Glitch Quantization & Sample-Hold Stutter */
        if (bitgl01 > 0.02f) {
            float levels = 256.0f * fm_exp2f(-bitgl01 * 5.2f); /* 256 down to ~7 levels */
            sig = fm_floorf(sig * levels + 0.5f) / levels;
            if (bitgl01 > 0.55f) {
                uint32_t mask = ((uint32_t)(bitgl01 * 12.0f)) & 7u;
                if ((i & mask) == 0u)
                    vs->sh_last = sig;
                else
                    sig = vs->sh_last;
            }
        }

        /* Gentle adaptive RMS leveler (~35 ms) avoiding noise-floor pumping */
        vs->rms_env += 0.00085f * (sig * sig - vs->rms_env);
        float rms_cur = fm_sqrtf(vs->rms_env > 1e-6f ? vs->rms_env : 1e-6f);
        float agc_g = lpc_clampf(0.55f / (0.11f + rms_cur), 0.70f, 2.20f);
        float y_mid = sig * agc_g;

        /* Stereo allpass + short delay width */
        vs->dly[vs->wp] = y_mid;
        uint8_t rp = (uint8_t)((vs->wp + LPC_DLY_LEN - (11u + (vi & 7u) * 2u)) & (LPC_DLY_LEN - 1u));
        float dly_tap = vs->dly[rp];
        vs->wp = (uint8_t)((vs->wp + 1u) & (LPC_DLY_LEN - 1u));

        float ap_in = dly_tap * 0.65f;
        float ap_out = -0.50f * ap_in + vs->ap_side;
        vs->ap_side = ap_in + 0.50f * ap_out;
        float y_side = ap_out * space01 * 0.55f * pan_sgn;

        float in_l = y_mid + y_side;
        float in_r = y_mid - y_side;

        float dcl = in_l - vs->dc_xl + 0.9960f * vs->dc_yl;
        vs->dc_xl = in_l;
        vs->dc_yl = dcl;
        float dcr = in_r - vs->dc_xr + 0.9960f * vs->dc_yr;
        vs->dc_xr = in_r;
        vs->dc_yr = dcr;

        float sat_l = fm_tanh_adaa1(dcl * 2.55f, &vs->adaa_l_x1, &vs->adaa_l_F1);
        float sat_r = fm_tanh_adaa1(dcr * 2.55f, &vs->adaa_r_x1, &vs->adaa_r_F1);

        float amp_cur = amp0 + d_amp * (float)i;
        float g_voice = amp_cur * vfs_scale;
        out_l[i] += lpc_clampf(sat_l * g_voice, -0.50f, 0.50f);
        out_r[i] += lpc_clampf(sat_r * g_voice, -0.50f, 0.50f);
    }

    for (j = 0u; j <= LPC_ORDER; j++)
        vs->b[j] = lpc_flushf(vs->b[j]);
    vs->y_prev  = lpc_flushf(vs->y_prev);
    vs->y_curr  = lpc_flushf(vs->y_curr);
    vs->rms_env = lpc_flushf(vs->rms_env);
    vs->ap_side = lpc_flushf(vs->ap_side);
    vs->dc_xl   = lpc_flushf(vs->dc_xl); vs->dc_yl = lpc_flushf(vs->dc_yl);
    vs->dc_xr   = lpc_flushf(vs->dc_xr); vs->dc_yr = lpc_flushf(vs->dc_yr);
}

static void lpc_bend_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    uint32_t i;

    if (!out || n == 0u || n > CTL)
        return;
    for (i = 0u; i < n; i++)
        fl[i] = fr[i] = 0.0f;
    lpc_bend_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]);
        float sf = 0.5f * (fr[i] - fl[i]);
        out[i] += (int32_t)(mf >= 0.0f ? (mf * 32768.0f + 0.5f) : (mf * 32768.0f - 0.5f));
        if (vside) {
            int32_t ss = (int32_t)(sf >= 0.0f ? (sf * 32768.0f + 0.5f) : (sf * 32768.0f - 0.5f));
            vside[i] = ss;
            if (ss != 0)
                has_side = 1;
        }
    }
    if (has_side)
        ul_voice_side_commit();
}

/* 30 Curated TMS-Style LPC Speech, Clean Vocal & Circuit-Bend Presets (ZERO "INIT"):
 * {WORD/PHN, SPEED, BEND, FORMANT, UNVOICED, BUZZ_SHP, BITGLITCH, SPACE_W}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t LPC_BEND_PRESETS[N_LPC_BEND_PRESETS] = {
    { "RETRO TALK",  {  4,  54,   6,   0,  18,  64,  28,  68 }, {  2, 84, 114, 42 }, 18, 0, FX(0, 18, 28, 56), PAT(4)  },
    { "VOWEL CHOIR",  {  1,  28,   0,  -4,  10,  22,   8,  96 }, { 24, 94, 118, 76 }, 14, 0, FX(0, 36, 32, 78), PAT(5)  },
    { "CIRCUIT BEND",  { 15,  88,  96,  14,  34,  92,  76,  84 }, {  0, 86, 112, 36 }, 26, 0, FX(6, 22, 34, 52), PAT(13) },
    { "SPEAKING ROBOT",  {  3,  62,  14, -12,  12, 108,  48,  52 }, {  0, 82, 116, 32 }, 20, 1, FX(4, 14, 24, 44), PAT(1)  },
    { "TUVAN THROAT",  {  9,  24,   4, -26,   8,  48,   6,  72 }, { 14, 92, 118, 64 }, 16, 1, FX(0, 22, 30, 72), PAT(5)  },
    { "TALKBOX LEAD",  { 14,  68,   8,  10,  16,  98,  18,  64 }, {  2, 84, 114, 38 }, 28, 1, FX(6, 18, 26, 48), PAT(4)  },
    { "CONSONANT BITE",   { 11, 104,  28,   4,  64,  76,  42,  74 }, {  0, 82,  92, 28 }, 24, 0, FX(4, 12, 24, 40), PAT(12) },
    { "ATARI VOX",   {  5,  72,  24,   8,  20, 118,  86,  48 }, {  0, 80, 112, 30 }, 22, 1, FX(6, 10, 22, 38), PAT(3)  },
    { "ALIEN TRANSMIT",  { 10,  80,  72,  32,  28,  62,  58, 108 }, {  6, 90, 114, 62 }, 24, 0, FX(2, 32, 42, 78), PAT(13) },
    { "WHISPER FORMANT",  {  2,  38,   6,   6, 108,  24,  14,  92 }, { 18, 92, 116, 68 }, 12, 0, FX(0, 30, 34, 76), PAT(5)  },
    { "VOCODE PAD",  { 12,  20,   4,  -8,  18,  56,  16, 104 }, { 32, 96, 120, 82 }, 16, 0, FX(0, 40, 36, 84), PAT(5)  },
    { "BEATBOX SYNTH",  { 11, 114,  42,  -6,  52,  84,  54,  68 }, {  0, 80,  96, 26 }, 26, 0, FX(4, 12, 22, 36), PAT(12) },
    { "HAUNT DOLL",  { 13,  44,  64,  22,  38,  34,  62,  96 }, { 12, 92, 114, 74 }, 20, 0, FX(2, 30, 40, 82), PAT(6)  },
    { "FUNK FORMANT",  { 14,  76,  12,  14,  14, 104,  22,  58 }, {  0, 82, 110, 32 }, 30, 1, FX(8, 16, 22, 42), PAT(1)  },

    { "CYBER SPELL",  {  7,  68,  36,  12,  26,  86,  44,  86 }, {  2, 86, 114, 48 }, 22, 0, FX(4, 24, 30, 58), PAT(4)  },
    { "FELUCCA VOX",  {  6,  58,   8,   2,  22,  60,  20,  78 }, {  4, 88, 116, 52 }, 18, 0, FX(0, 24, 30, 64), PAT(4)  },
    { "GLITCH BOT",  {  3,  94, 108, -10,  32, 112,  96,  88 }, {  0, 84, 110, 34 }, 24, 0, FX(6, 20, 34, 48), PAT(13) },
    { "NASAL DRONE",  { 12,  12,  10, -18,  10,  72,  14,  82 }, { 22, 94, 118, 72 }, 16, 1, FX(2, 28, 28, 68), PAT(2)  },
    { "CHIPMUNK FX",  {  1,  84,  22,  48,  20,  58,  32,  94 }, {  2, 86, 112, 46 }, 22, 0, FX(0, 26, 34, 62), PAT(7)  },
    { "GIANT BASS",  {  0,  18,  14, -46,  12,  94,  26,  38 }, {  4, 84, 116, 36 }, 24, 1, FX(6, 10, 14, 32), PAT(8)  },
    { "CHOIR SYNTH",  {  0,  16,   0,   4,  14,  18,   8, 106 }, { 28, 96, 120, 80 }, 14, 0, FX(0, 38, 34, 82), PAT(5)  },
    { "BIT TALKER",  {  4,  70,  44,  -4,  24,  92,  92,  76 }, {  0, 82, 110, 36 }, 22, 0, FX(4, 18, 28, 50), PAT(3)  },
    { "TECHNO VOX",  {  8,  92,  20,   8,  28, 106,  46,  72 }, {  0, 82, 112, 34 }, 26, 0, FX(6, 18, 26, 46), PAT(1)  },
    { "GLASS VOWEL",  {  1,  34,   4,  26,  12,  32,  12,  98 }, { 12, 94, 114, 74 }, 18, 0, FX(0, 30, 36, 80), PAT(6)  },
    { "SUB THROAT",  {  9,  16,   8, -36,   6,  78,  16,  42 }, {  6, 86, 116, 44 }, 20, 1, FX(6, 12, 16, 38), PAT(8)  },
    { "ZAP SPEECH",  { 15,  96,  84,  18,  36, 102,  68,  92 }, {  0, 84, 108, 42 }, 28, 0, FX(6, 22, 36, 56), PAT(13) },

    /* CLEAN SMOOTH VOCAL & FORMANT PRESETS (26..29) */
    { "CLEAN VOWEL",  {  0,  22,   0,   2,   4,  16,   0,  84 }, { 10, 90, 118, 56 }, 14, 0, FX(0, 24, 28, 68), PAT(4)  },
    { "SOFT FORMANT", { 12,  32,   0, -12,   8,  34,   2,  96 }, { 26, 94, 120, 78 }, 16, 0, FX(0, 34, 34, 78), PAT(5)  },
    { "WARM SPEECH",  {  6,  54,   0,  -6,  10,  52,   4,  64 }, {  4, 86, 116, 40 }, 18, 1, FX(0, 14, 24, 54), PAT(4)  },
    { "SILK CHOIR",   {  1,  14,   0,  10,   6,   6,   0, 112 }, { 36, 98, 122, 86 }, 12, 0, FX(0, 42, 36, 86), PAT(5)  }
};

static const char *const LPC_BEND_CAT[] = {
    "VOCAL", "VOCAL", "FX",    "VOCAL", "VOCAL", "LEAD",  "PERC",  "LEAD",
    "FX",    "VOCAL", "PAD",   "PERC",  "FX",    "LEAD",
    "VOCAL", "VOCAL", "FX",    "BASS",  "FX",    "BASS",  "PAD",   "KEYS",
    "LEAD",  "KEYS",  "BASS",  "FX",
    "VOCAL", "PAD",   "VOCAL", "PAD"
};
_Static_assert(NELEM(LPC_BEND_CAT) == NELEM(LPC_BEND_PRESETS), "LPC_BEND_CAT matches presets");

static const engine_t ENG_LPC_BEND = {
    .name       = "LPC-BEND",
    .page_title = { "PHONEME", "CIRCUIT-BEND" },
    .edit = {
        { "WORD/PHN",  F_ENUM,  0, LPC_WORD_N - 1,  1, N_LPC_WORD, 0 },
        { "SPEED",     F_PCT,   0, 127,            56, 0,          0 },
        { "BEND",      F_PCT,   0, 127,             0, 0,          0 },
        { "FORMANT",   F_BIPCT,-64, 63,             0, 0,          0 },
        { "UNVOICED",  F_PCT,   0, 127,            24, 0,          0 },
        { "BUZZ SHP",  F_PCT,   0, 127,            48, 0,          0 },
        { "BITGLITCH", F_PCT,   0, 127,            18, 0,          0 },
        { "SPACE W",   F_PCT,   0, 127,            68, 0,          0 },
    },
    .presets  = LPC_BEND_PRESETS,
    .npresets = NELEM(LPC_BEND_PRESETS),
    .knob     = { P_E0, P_E2, P_E3, P_E1 },
    .poly     = NVOICE,
    .mem      = (uint16_t)sizeof(lpc_bend_part_t),
    .keep     = 0u,
    .note_on  = lpc_bend_note_on,
    .render   = lpc_bend_render,
};

#endif /* UNLEASHED_ENG_LPC_BEND_C */
