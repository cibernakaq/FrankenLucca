/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #80 BYTEBEAT (ENG_BYTEBEAT, ENGI_BYTEBEAT = 80u):
 *   Clean-Room Pitch-Tracked Anti-Aliased Algorithmic Bytebeat Synthesizer (float32)
 *
 *   DSP Architecture:
 *     - Exact MIDI Note Pitch Tracking via fractional phase accumulator (t advances at
 *       256 * f_note * rate_mul Hz, playing musically in tune across C2..C6)
 *     - 16 Curated Algorithmic Bytebeat Formulas (Viznut & classic bitwise synthesis
 *       patterns parameterized by PARAM A, PARAM B, and non-destructive BITMASK glitch)
 *     - 2x Oversampling + HIIR 4-Coeff Elliptic Polyphase Halfband Decimator (-63.8 dB
 *       Nyquist stopband) + CRUSH/LP linear-to-ZOH edge smoothing
 *     - Key-Tracked 2-Pole ZDF State Variable Post-Filter (FILTER)
 *     - Stereo Bit-XOR Circular Delay Width (STEREO W) + DC Blocker + Adaptive RMS
 *       Leveler + ADAA1 Soft Limiter
 *
 *   Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 *   native ENG_RENDER_F32 float32 + legacy int32 .render wrapper, sizeof(bytebeat_part_t) <= 16384 B.
 */
#ifndef UNLEASHED_ENG_BYTEBEAT_C
#define UNLEASHED_ENG_BYTEBEAT_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"

#ifndef ENGI_BYTEBEAT
#define ENGI_BYTEBEAT 80u
#endif

#define BYTEBEAT_FORMULA_N 16u
#define BYTEBEAT_DLY_LEN   64u
#define N_BYTEBEAT_PRESETS 26u

static const char *const N_BYTEBEAT_FORMULA[BYTEBEAT_FORMULA_N] = {
    "42 MELOD", "SIERPNSK", "ATARI BS", "GLITCH T",
    "CHIP LD",  "CYBER IN", "DRONE MX", "FM BITWS",
    "POLY BIT", "ACID BYT", "BELL BIT", "CHOIR GL",
    "PERC LOG", "8BIT HRO", "XOR ORGN", "CHAOS LT"
};

typedef struct {
    float           dly[BYTEBEAT_DLY_LEN];
    uint32_t        t_cnt;
    float           ph_t;
    float           y_prev;
    float           y_curr;
    float           os_lp;
    float           svf_s1;
    float           svf_s2;
    float           dc_xl, dc_yl;
    float           dc_xr, dc_yr;
    float           rms_env;
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_r_x1, adaa_r_F1;
#if !defined(__PI32V2__)
    dsp_hiir_2x_t   hiir_down;
#endif
    ul_tpt_smooth_t sm_cut;
    ul_tpt_smooth_t sm_pa;
    ul_tpt_smooth_t sm_pb;
    ul_tpt_smooth_t sm_crush;
    uint8_t         wp;
    uint8_t         inited;
    uint8_t         rsv[2];
} bytebeat_vst_t;

typedef struct {
    bytebeat_vst_t v[NVOICE];
} bytebeat_part_t;

_Static_assert(sizeof(bytebeat_part_t) <= 16384u, "BYTEBEAT state over 16384 B");
#ifdef ENG_MEM_FITS
ENG_MEM_FITS("BYTEBEAT", sizeof(bytebeat_part_t));
#endif

static inline float bb_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float bb_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float bb_eval(uint32_t t, uint32_t formula, uint32_t pa, uint32_t pb, uint32_t mask_v)
{
    uint32_t v = 0u;
    uint32_t a1 = (pa >> 4) & 7u;   /* 0..7 */
    uint32_t b1 = (pb >> 4) & 7u;   /* 0..7 */
    uint32_t a4 = (pa >> 3) & 15u;  /* 0..15 */
    uint32_t b4 = (pb >> 3) & 15u;  /* 0..15 */

    switch (formula & 15u) {
    case 0: /* 42 MELOD: classic Viznut algorithmic melody */
        v = t * (((t >> 12) | (t >> (8u + (a1 & 3u)))) & ((47u + b4) & (t >> 4)));
        v = (v & 255u) ^ ((t << 1) & 128u);
        break;
    case 1: /* SIERPNSK: pitch-locked Sierpinski fractal arp */
        v = (t & (t >> (4u + (a1 & 3u)))) * (1u + (b1 & 3u));
        v += (t & 255u) >> 1;
        break;
    case 2: /* ATARI BS: bitwise octave & sub-harmonic bass */
        v = ((t ^ (t >> (2u + (a1 & 3u)))) + ((t >> 1) & (t >> (5u + (b1 & 3u))))) ^ ((t << 1) & 0x7Fu);
        break;
    case 3: /* GLITCH T: rhythmic techno bit-gate */
        v = ((t * (3u + a1)) & (t >> (5u + (b1 & 3u)))) | ((t & 255u) >> (1u + (a1 & 1u)));
        break;
    case 4: /* CHIP LD: chiptune arpeggio pulse-saw */
        v = (t * (((t >> 9) | (t >> 13)) & (9u + a4))) ^ ((t * 2u) & (128u + (pb & 127u)));
        break;
    case 5: /* CYBER IN: metallic industrial bitwise ring */
        v = (((t >> 4) * (t >> (2u + (a1 & 3u)))) ^ (t * (3u + b1))) + (t & 127u);
        break;
    case 6: /* DRONE MX: slowly evolving harmonic bit-matrix */
        v = (((t >> (1u + (a1 & 1u))) ^ (t >> (3u + (b1 & 3u)))) * ((t & 64u) ? 3u : 1u)) + (t & 255u);
        break;
    case 7: /* FM BITWS: bitwise phase modulation */
        v = t + (((t & 255u) >> (a1 & 3u)) * ((t >> (5u + (b1 & 3u))) & 15u));
        break;
    case 8: /* POLY BIT: polyrhythmic counter-gate */
        v = ((t * (5u + (a4 & 7u) & (t >> (4u + (b1 & 3u))))) | (t >> 2)) + ((t >> 1) & 127u);
        break;
    case 9: /* ACID BYT: squelchy harmonic fold */
        v = (t * (1u + ((t >> 8) & a1))) ^ ((t >> 3) + (pb << 1));
        v = (v & 255u) ^ ((t * 2u) & 255u);
        break;
    case 10: /* BELL BIT: inharmonic metallic XOR chime */
        v = (((t * (3u + a1)) ^ (t * (5u + b1))) >> 2) + ((t & 255u) >> 2);
        break;
    case 11: /* CHOIR GL: vowel-like formant bitwise pattern */
        v = (((t >> (a1 & 3u)) + (t >> (3u + (b1 & 3u)))) & ((t >> 2) ^ (t >> 6))) + ((t & 255u) >> 1);
        break;
    case 12: /* PERC LOG: logic-gate percussion & tone */
        v = (((t * (t >> (7u + (a1 & 3u)))) ^ (t >> (2u + (b1 & 3u)))) & ((t >> 9) | 127u)) ^ (t & 255u);
        break;
    case 13: /* 8BIT HRO: classic hero square/XOR lead */
        v = (t * ((36u + a4) & (t >> (8u + (b1 & 3u))))) ^ (t >> 4) ^ (t & 255u);
        break;
    case 14: /* XOR ORGN: hollow bitwise drawbar organ */
        v = ((t & 255u) ^ ((t >> 1) & (96u + pa))) + (((t * 2u) & 255u) ^ (pb << 1));
        break;
    case 15: /* CHAOS LT: chaotic bit-lattice matrix */
    default:
        v = (((t * (t >> 11)) ^ ((t + pa) * (t >> 6))) | (t >> (4u + (b1 & 3u)))) + (t & 191u);
        break;
    }

    {
        uint32_t b = v & 0xFFu;
        if (mask_v > 0u) {
            /* Non-destructive bitmask glitch: preserves MSB & LSB activity so signal never drops silent */
            uint32_t drop = (mask_v >> 2) & 0x3Cu;
            uint32_t xorm = (mask_v << 1) & 0x7Eu;
            b = ((b & (~drop | 0x81u)) ^ xorm) & 0xFFu;
        }
        return ((float)b - 127.5f) * (1.0f / 128.0f);
    }
}

static void bytebeat_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    bytebeat_part_t *bp;
    bytebeat_vst_t *vs;
    const int16_t *p = t->p;

    if (vi >= NVOICE)
        return;
    bp = (bytebeat_part_t *)ENG_MEM(ti);
    vs = &bp->v[vi];

    memset(vs, 0, sizeof *vs);
#if !defined(__PI32V2__)
    dsp_hiir_2x_init(&vs->hiir_down);
#endif
    /* Seed t_cnt past initial 0-shift deadzone & spread across voices for clean 4-note chords */
    vs->t_cnt = 0x1240u + (vi & 7u) * 0x140u + ((v->age & 15u) << 4);
    vs->ph_t = (float)(vi & 7u) * 0.125f;
    vs->rms_env = 0.25f;
    vs->inited = 1u;

    uint32_t formula = (uint32_t)clamp(p[P_E0], 0, (int)BYTEBEAT_FORMULA_N - 1);
    uint32_t mask_v  = (uint32_t)clamp(p[P_E2], 0, 127);
    uint32_t pa      = (uint32_t)clamp(p[P_E3], 0, 127);
    uint32_t pb      = (uint32_t)clamp(p[P_E4], 0, 127);
    vs->y_prev = bb_eval(vs->t_cnt - 1u, formula, pa, pb, mask_v);
    vs->y_curr = bb_eval(vs->t_cnt,      formula, pa, pb, mask_v);

    ul_tpt_smooth_snap(&vs->sm_pa,    (float)pa);
    ul_tpt_smooth_snap(&vs->sm_pb,    (float)pb);
    ul_tpt_smooth_snap(&vs->sm_cut,   (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f));
    ul_tpt_smooth_snap(&vs->sm_crush, (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f));
}

static void bytebeat_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    bytebeat_part_t *bp;
    bytebeat_vst_t *vs;
    const int16_t *p = t->p;
    float fs = (float)FS;
    float inv_fs = 1.0f / fs;
    float inv_2fs = 0.5f * inv_fs;
    uint32_t i, s;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= NVOICE)
        return;

    bp = (bytebeat_part_t *)ENG_MEM(ti);
    vs = &bp->v[vi];
    if (!vs->inited)
        bytebeat_note_on(t, v);

    uint32_t formula  = (uint32_t)clamp(p[P_E0], 0, (int)BYTEBEAT_FORMULA_N - 1);
    int32_t  rate_raw = clamp(p[P_E1], -64, 63);
    uint32_t mask_v   = (uint32_t)clamp(p[P_E2], 0, 127);

    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (48.0f / 16384.0f)) : 0.0f;
    float cut_mod   = m ? ((float)m->cutoff * (0.65f / (127.0f * 256.0f))) : 0.0f;

    float pa_tgt    = bb_clampf((float)clamp(p[P_E3], 0, 127) + shape_mod, 0.0f, 127.0f);
    float pb_tgt    = bb_clampf((float)clamp(p[P_E4], 0, 127), 0.0f, 127.0f);
    float cut_tgt   = bb_clampf((float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f) + cut_mod, 0.0f, 1.25f);
    float crush_tgt = bb_clampf((float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float stereo01  = (p[P_VOICE] == V_MONO) ? 0.0f : ((float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f));

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u)
        base_inc = 1u;
    float dt_fs = bb_clampf((float)base_inc * (1.0f / 4294967296.0f), 1e-5f, 0.42f);
    float f0_hz = dt_fs * fs;

    /* Musical rate divider / multiplier (-2 oct .. +2 oct around 256 * f_note) */
    float rate_oct = (abs(rate_raw) <= 2) ? 0.0f : ((float)rate_raw * (2.0f / 63.0f));
    float rate_mul = fm_exp2f(rate_oct);
    float dt_t_os  = f0_hz * 256.0f * rate_mul * inv_2fs;
    dt_t_os = bb_clampf(dt_t_os, 0.01f, 32.0f);

    float g_sm = ul_tpt_smooth_G(80.0f, fs);
    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float d_amp = (amp1 - amp0) / (float)n;
    /* Calibrated for C2/C4/C6 + 4-note chord RMS ~ 0.08..0.22 and peak <= 0.55 */
    float vfs_scale = (float)VOICE_FS * (1.0f / 32768.0f) * 0.230f;
    float pan_sgn = (vi & 1u) ? 1.0f : -1.0f;

    for (i = 0u; i < n; i++) {
        float pa_cur    = ul_tpt_smooth_step(&vs->sm_pa,    pa_tgt,    g_sm);
        float pb_cur    = ul_tpt_smooth_step(&vs->sm_pb,    pb_tgt,    g_sm);
        float cut_cur   = bb_clampf(ul_tpt_smooth_step(&vs->sm_cut, cut_tgt, g_sm), 0.0f, 1.25f);
        float crush_cur = ul_tpt_smooth_step(&vs->sm_crush, crush_tgt, g_sm);

        uint32_t pa_i = (uint32_t)bb_clampf(pa_cur + 0.5f, 0.0f, 127.0f);
        uint32_t pb_i = (uint32_t)bb_clampf(pb_cur + 0.5f, 0.0f, 127.0f);

        float os_out[2];
        float lp_a = 0.22f + 0.68f * (1.0f - crush_cur);
        for (s = 0u; s < 2u; s++) {
            vs->ph_t += dt_t_os;
            if (vs->ph_t >= 1.0f) {
                uint32_t steps = (uint32_t)fm_floorf(vs->ph_t);
                vs->ph_t -= (float)steps;
                if (steps > 1u) {
                    vs->t_cnt += steps - 1u;
                    vs->y_prev = bb_eval(vs->t_cnt, formula, pa_i, pb_i, mask_v);
                    vs->t_cnt++;
                    vs->y_curr = bb_eval(vs->t_cnt, formula, pa_i, pb_i, mask_v);
                } else {
                    vs->t_cnt++;
                    vs->y_prev = vs->y_curr;
                    vs->y_curr = bb_eval(vs->t_cnt, formula, pa_i, pb_i, mask_v);
                }
            }
            /* Blend between ZOH stepped bytebeat (crush_cur=0) and smooth linear interp (crush_cur=1) */
            float raw_os = vs->y_curr + crush_cur * ((vs->y_prev + vs->ph_t * (vs->y_curr - vs->y_prev)) - vs->y_curr);
            vs->os_lp += lp_a * (raw_os - vs->os_lp);
            os_out[s] = (1.0f - 0.55f * crush_cur) * raw_os + (0.55f * crush_cur) * vs->os_lp;
        }

#if !defined(__PI32V2__)
        float wave_1x = dsp_hiir_2x_down(&vs->hiir_down, os_out[0], os_out[1]);
#else
        float wave_1x = 0.5f * (os_out[0] + os_out[1]);
#endif

        /* DC blocker before ZDF SVF post-filter (removes bitwise formula DC bias) */
        float dc_pre = wave_1x - vs->dc_xl + 0.9950f * vs->dc_yl;
        vs->dc_xl = wave_1x;
        vs->dc_yl = dc_pre;

        /* Key-tracked ZDF 2-pole SVF post-filter */
        float fc_min = bb_clampf(f0_hz * 1.85f, 120.0f, 4800.0f);
        float fc_svf = bb_clampf(fc_min * fm_exp2f(cut_cur * 5.2f), 110.0f, fs * 0.42f);
        float g_svf  = fm_tanf(FM_PI * fc_svf * inv_fs);
        float k_svf  = 0.85f; /* Warm musical damping */
        float a1 = 1.0f / (1.0f + g_svf * (g_svf + k_svf));
        float a2 = g_svf * a1;
        float a3 = g_svf * a2;
        float v3 = dc_pre - vs->svf_s2;
        float v1 = a1 * vs->svf_s1 + a2 * v3;
        float v2 = vs->svf_s2 + a2 * vs->svf_s1 + a3 * v3;
        vs->svf_s1 = bb_clampf(2.0f * v1 - vs->svf_s1, -6.0f, 6.0f);
        vs->svf_s2 = bb_clampf(2.0f * v2 - vs->svf_s2, -6.0f, 6.0f);
        float flt_sig = v2;

        /* Gentle adaptive RMS leveler across all 16 bitwise formulas */
        vs->rms_env += 0.00085f * (flt_sig * flt_sig - vs->rms_env);
        float rms_cur = fm_sqrtf(vs->rms_env > 1e-5f ? vs->rms_env : 1e-5f);
        float agc_g = bb_clampf(0.68f / (0.075f + rms_cur), 0.70f, 3.20f);
        float y_mid = flt_sig * agc_g;

        /* Stereo bit-XOR circular delay width */
        vs->dly[vs->wp] = y_mid;
        uint8_t tap_off = (uint8_t)(17u + ((vi * 5u + (pa_i & 7u)) & 31u));
        uint8_t rp = (uint8_t)((vs->wp + BYTEBEAT_DLY_LEN - tap_off) & (BYTEBEAT_DLY_LEN - 1u));
        float dly_tap = vs->dly[rp];
        vs->wp = (uint8_t)((vs->wp + 1u) & (BYTEBEAT_DLY_LEN - 1u));

        float y_side = (dly_tap - y_mid) * stereo01 * 0.44f * pan_sgn;
        float in_l = y_mid + y_side;
        float in_r = y_mid - y_side;

        float dcr = in_r - vs->dc_xr + 0.9960f * vs->dc_yr;
        vs->dc_xr = in_r;
        vs->dc_yr = dcr;

        float sat_l = fm_tanh_adaa1(in_l * 2.50f, &vs->adaa_l_x1, &vs->adaa_l_F1);
        float sat_r = fm_tanh_adaa1(dcr  * 2.50f, &vs->adaa_r_x1, &vs->adaa_r_F1);

        float amp_cur = amp0 + d_amp * (float)i;
        float g_voice = amp_cur * vfs_scale;
        out_l[i] += bb_clampf(sat_l * g_voice, -0.50f, 0.50f);
        out_r[i] += bb_clampf(sat_r * g_voice, -0.50f, 0.50f);
    }

    vs->os_lp   = bb_flushf(vs->os_lp);
    vs->svf_s1  = bb_flushf(vs->svf_s1);
    vs->svf_s2  = bb_flushf(vs->svf_s2);
    vs->dc_xl   = bb_flushf(vs->dc_xl); vs->dc_yl = bb_flushf(vs->dc_yl);
    vs->dc_xr   = bb_flushf(vs->dc_xr); vs->dc_yr = bb_flushf(vs->dc_yr);
    vs->rms_env = bb_flushf(vs->rms_env);
}

static void bytebeat_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    uint32_t i;

    if (!out || n == 0u || n > CTL)
        return;
    for (i = 0u; i < n; i++)
        fl[i] = fr[i] = 0.0f;
    bytebeat_render_f32(t, v, fl, fr, n, m);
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

/* 26 Curated Pitch-Tracked Bytebeat Presets (ZERO "INIT"):
 * {FORMULA, RATE/DIV, BITMASK, PARAM_A, PARAM_B, FILTER, CRUSH/LP, STEREO_W}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t BYTEBEAT_PRESETS[N_BYTEBEAT_PRESETS] = {
    { "42 MELODY",   {  0,   0,   0,  48,  32,  92,  44,  78 }, {  0, 84, 114, 42 }, 22, 0, FX(2, 20, 32, 58), PAT(4)  },
    { "SIERPINSKI ARP", {  1,   0,  12,  32,  48,  98,  36,  86 }, {  0, 82, 110, 44 }, 24, 0, FX(2, 24, 34, 62), PAT(13) },
    { "ATARI BASS",  {  2, -32,   8,  24,  40,  64,  28,  32 }, {  0, 78, 112, 26 }, 30, 1, FX(6, 10, 14, 24), PAT(2)  },
    { "GLITCH TECH", {  3,   0,  42,  64,  56,  88,  18,  92 }, {  0, 80, 104, 34 }, 28, 0, FX(6, 18, 30, 48), PAT(1)  },
    { "CHIP LEAD",   {  4,   0,   0,  44,  28, 104,  48,  72 }, {  0, 82, 114, 38 }, 24, 1, FX(4, 22, 28, 52), PAT(4)  },
    { "CYBER INDUSTRIAL",   {  5,   0,  58,  80,  72,  82,  22,  96 }, {  0, 84, 112, 42 }, 26, 0, FX(8, 20, 32, 56), PAT(1)  },
    { "DRONE MATRIX", {  6, -32,  16,  36,  44,  74,  72, 104 }, { 26, 94, 118, 78 }, 16, 0, FX(0, 36, 36, 80), PAT(5)  },
    { "FM BITWISE",  {  7,   0,   6,  52,  64,  94,  54,  84 }, {  2, 86, 114, 48 }, 22, 0, FX(2, 26, 30, 62), PAT(6)  },
    { "POLY BIT",    {  8,   0,  28,  40,  52,  90,  32,  94 }, {  0, 84, 110, 44 }, 24, 0, FX(2, 22, 34, 60), PAT(13) },
    { "ACID BYTE",   {  9, -32,  14,  72,  48,  72,  34,  48 }, {  0, 76, 102, 26 }, 38, 1, FX(8, 14, 24, 36), PAT(1)  },
    { "BELL BITS",   { 10,  32,  10,  28,  42, 108,  62,  96 }, {  0, 92,  98, 72 }, 20, 0, FX(0, 28, 38, 82), PAT(7)  },
    { "CHOIR GLITCH", { 11,   0,  24,  44,  68,  84,  64, 106 }, { 20, 92, 118, 74 }, 18, 0, FX(0, 34, 34, 78), PAT(5)  },
    { "PERC LOGIC",  { 12,   0,  64,  56,  36,  96,  14,  82 }, {  0, 86,  72, 28 }, 28, 0, FX(6, 12, 24, 42), PAT(12) },
    { "8BIT HERO",   { 13,   0,   0,  50,  24, 102,  42,  76 }, {  0, 82, 114, 36 }, 22, 0, FX(2, 22, 28, 54), PAT(4)  },

    { "XOR ORGAN",   { 14,   0,   4,  38,  48,  86,  68,  88 }, {  2, 86, 118, 44 }, 16, 0, FX(0, 26, 26, 62), PAT(6)  },
    { "CHAOS LATTICE",  { 15,   0,  74,  88,  60,  84,  24, 108 }, {  4, 88, 114, 54 }, 26, 0, FX(6, 24, 38, 66), PAT(13) },
    { "SUB BYTE",    {  2, -64,   0,  16,  24,  56,  48,  24 }, {  0, 80, 116, 30 }, 24, 1, FX(6,  8, 10, 20), PAT(8)  },
    { "PIXEL PLUCK",  {  1,   0,  18,  48,  32,  96,  38,  80 }, {  0, 88,  82, 42 }, 26, 0, FX(0, 18, 32, 56), PAT(3)  },
    { "NES ARPEGGIO", {  4,  32,   8,  64,  40, 100,  32,  78 }, {  0, 82, 112, 38 }, 24, 0, FX(2, 22, 30, 52), PAT(13) },
    { "DARK MATRIX",  {  6, -32,  34,  76,  84,  68,  58,  96 }, { 18, 92, 118, 72 }, 18, 1, FX(4, 28, 30, 66), PAT(2)  },
    { "LASER BITS",  { 12,  32,  48,  82,  66, 106,  20, 102 }, {  0, 84, 104, 44 }, 28, 0, FX(4, 22, 36, 58), PAT(13) },
    { "BIT CHORD",   { 14,   0,  12,  54,  36,  92,  60,  94 }, {  8, 88, 116, 56 }, 18, 0, FX(0, 30, 30, 68), PAT(6)  },
    { "RETRO KEYS",  {  0,   0,   6,  34,  28,  88,  56,  82 }, {  0, 86, 108, 48 }, 20, 0, FX(0, 24, 28, 60), PAT(6)  },
    { "INDUSTRIAL",  {  5, -32,  82,  94,  88,  76,  16, 104 }, {  2, 84, 114, 44 }, 28, 0, FX(8, 18, 32, 54), PAT(1)  },
    { "VIZNUT PAD",  {  0, -32,   8,  42,  52,  78,  84, 110 }, { 30, 96, 120, 82 }, 14, 0, FX(0, 38, 36, 84), PAT(5)  },
    { "GAMEBOY LEAD",  { 13,  32,  16,  62,  34,  98,  26,  68 }, {  0, 80, 114, 34 }, 24, 1, FX(4, 18, 26, 46), PAT(4)  }
};

static const char *const BYTEBEAT_CAT[N_BYTEBEAT_PRESETS] = {
    "LEAD",  "SEQ",   "BASS",  "FX",    "LEAD",  "FX",    "PAD",   "KEYS",
    "SEQ",   "BASS",  "KEYS",  "PAD",   "PERC",  "LEAD",
    "KEYS",  "FX",    "BASS",  "PLUCK", "SEQ",   "BASS",  "FX",    "CHORD",
    "KEYS",  "FX",    "PAD",   "LEAD"
};
_Static_assert(NELEM(BYTEBEAT_CAT) == NELEM(BYTEBEAT_PRESETS), "BYTEBEAT_CAT matches presets");

static const engine_t ENG_BYTEBEAT = {
    .name       = "BYTEBEAT",
    .page_title = { "ALGO BIT", "ANTI-ALIAS" },
    .edit = {
        { "FORMULA",  F_ENUM,   0, BYTEBEAT_FORMULA_N - 1,  0, N_BYTEBEAT_FORMULA, 0 },
        { "RATE/DIV", F_BIPCT,-64,                     63,  0, 0,                  0 },
        { "BITMASK",  F_PCT,    0,                    127,  0, 0,                  0 },
        { "PARAM A",  F_PCT,    0,                    127, 48, 0,                  0 },
        { "PARAM B",  F_PCT,    0,                    127, 32, 0,                  0 },
        { "FILTER",   F_CUTOFF, 0,                    127, 92, 0,                  0 },
        { "CRUSH/LP", F_PCT,    0,                    127, 44, 0,                  0 },
        { "STEREO W", F_PCT,    0,                    127, 78, 0,                  0 },
    },
    .presets  = BYTEBEAT_PRESETS,
    .npresets = NELEM(BYTEBEAT_PRESETS),
    .knob     = { P_E0, P_E3, P_E5, P_E2 },
    .poly     = NVOICE,
    .mem      = (uint16_t)sizeof(bytebeat_part_t),
    .keep     = 0u,
    .note_on  = bytebeat_note_on,
    .render   = bytebeat_render,
};

#endif /* UNLEASHED_ENG_BYTEBEAT_C */
