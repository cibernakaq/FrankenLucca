/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #71 TZFM-LPG (ENG_TZFM_LPG, ENGI_TZFM_LPG = 71u):
 *   West Coast Through-Zero FM + Multi-Stage Buchla Wavefolder + Vactrol LPG
 *
 *   DSP Architecture:
 *     1. Dual-Oscillator Complex Through-Zero FM (2x HIIR oversampled):
 *        - Carrier + Modulator with continuous Symmetry/Morph (Sine -> Tri -> Complex)
 *        - 16-ratio West Coast quantizer (1:2 .. 7:1, PHI, SQ2, BELL) + free DETUNE
 *        - Bipolar FM IDX: (+) Linear TZFM reversing carrier phase cleanly through zero,
 *          (-) Exponential + Linear TZFM with pitch-compensated exponential core
 *     2. Multi-Stage Buchla Wavefolder (ADAA2 periodic Chebyshev fold + diode round-off):
 *        - FOLD drive + ASYM symmetry bias (even/odd harmonics) + HF tilt presence
 *        - HIIR 4-coeff polyphase halfband 2x -> 1x decimation (-63.8 dB stopband)
 *     3. Vactrol Low Pass Gate (LPG):
 *        - 3 modes: BOTH (VCA+Filter), LPF (Filter Only), PING (Vactrol Ping)
 *        - Nonlinear CdS optical memory decay (~1.8 ms LED attack, slow S-curve tail,
 *          brightness closing faster than amplitude, soft tanh-saturated liquid resonance)
 *
 *   Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal guarded,
 *   native ENG_RENDER_F32 float32 + legacy int32 .render wrapper, sizeof(tzfm_lpg_part_t) <= 34816 B.
 */
#ifndef UNLEASHED_ENG_TZFM_LPG_C
#define UNLEASHED_ENG_TZFM_LPG_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"

#ifndef ENGI_TZFM_LPG
#define ENGI_TZFM_LPG 71u
#endif

#define TZFM_LPG_RATIO_N 16u
#define TZFM_LPG_MODE_N  3u

enum {
    TZFM_LPG_BOTH = 0,
    TZFM_LPG_LPF,
    TZFM_LPG_PING
};

static const char *const N_TZFM_RATIO[TZFM_LPG_RATIO_N] = {
    "1:2", "2:3", "3:4", "1:1", "5:4", "4:3", "3:2", "2:1",
    "5:2", "3:1", "4:1", "5:1", "7:1", "PHI", "SQ2", "BELL"
};

static const float TZFM_RATIO_VAL[TZFM_LPG_RATIO_N] = {
    0.5000000f, 0.6666667f, 0.7500000f, 1.0000000f,
    1.2500000f, 1.3333333f, 1.5000000f, 2.0000000f,
    2.5000000f, 3.0000000f, 4.0000000f, 5.0000000f,
    7.0000000f, 1.6180340f, 1.4142136f, 2.7560000f
};

static const char *const N_TZFM_LPG_MODE[TZFM_LPG_MODE_N] = {
    "BOTH", "LPF", "PING"
};

typedef struct {
    float           ph_c;
    float           ph_m;
    float           vac_env;
    float           vac_slow;
    float           ping_trig;
    float           lpg_s1;
    float           lpg_s2;
    float           tilt_lp;
    float           ap_side;
    float           dc_x;
    float           dc_y;
    float           vel01;
    ul_tpt_smooth_t sm_fm;
    ul_tpt_smooth_t sm_fold;
    ul_tpt_smooth_t sm_asym;
    ul_tpt_smooth_t sm_cut;
#if !defined(__PI32V2__)
    dsp_hiir_2x_t   hiir_down;
    fm_adaa2_t      adaa2_fold;
    fm_adaa2_t      adaa2_out;
#else
    float           adaa1_fold_x1;
    float           adaa1_fold_F1;
    float           adaa1_out_x1;
    float           adaa1_out_F1;
#endif
    uint8_t         inited;
} tzfm_lpg_vst_t;

typedef struct {
    tzfm_lpg_vst_t v[NVOICE];
    uint8_t        inited;
} tzfm_lpg_part_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("TZFM-LPG", sizeof(tzfm_lpg_part_t));
#else
_Static_assert(sizeof(tzfm_lpg_part_t) <= 34816u, "TZFM-LPG state over ENG_MEM_PART");
#endif

static inline float tzfm_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float tzfm_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f))
        return 0.0f;
    return fm_flush(x);
}

static inline float tzfm_wrap01(float x)
{
    x -= fm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

/* Bandlimited morphing oscillator: 0.0 Sine -> 0.5 PolyBLAMP Tri -> 1.0 West Coast Complex */
static inline float tzfm_osc_morph(float ph, float dt_abs, float morph01)
{
    float s1 = fm_sin_turns(ph);
    float tri = fm_tri_blamp(ph, dt_abs < 0.48f ? dt_abs : 0.48f);
    if (morph01 <= 0.5f) {
        float w = morph01 * 2.0f;
        return s1 + w * (tri - s1);
    }
    {
        float w = (morph01 - 0.5f) * 2.0f;
        /* Nyquist-tapered 2nd + 3rd harmonics for zero-DC West Coast complex shape */
        float g2 = (dt_abs < 0.24f) ? tzfm_clampf((0.24f - dt_abs) * 12.0f, 0.0f, 1.0f) : 0.0f;
        float g3 = (dt_abs < 0.16f) ? tzfm_clampf((0.16f - dt_abs) * 16.0f, 0.0f, 1.0f) : 0.0f;
        float cpx = 0.64f * s1
                  + 0.26f * g2 * fm_sin_turns(tzfm_wrap01(ph * 2.0f + 0.11f))
                  + 0.18f * g3 * fm_sin_turns(tzfm_wrap01(ph * 3.0f));
        return tri + w * (cpx - tri);
    }
}

static inline float tzfm_detune_mul(int16_t det_raw)
{
    float d = (float)clamp(det_raw, -64, 63);
    if (d == 0.0f)
        return 1.0f;
    float ad = fm_fabsf(d);
    float semis;
    if (ad <= 24.0f) {
        /* Fine detune up to +-35 cents for smooth beating */
        semis = (d / 24.0f) * 0.35f;
    } else {
        /* Wider West Coast detune up to +-7 semitones */
        float sgn = (d > 0.0f) ? 1.0f : -1.0f;
        semis = sgn * (0.35f + ((ad - 24.0f) / 40.0f) * 6.65f);
    }
    return fm_exp2f(semis * (1.0f / 12.0f));
}

static void tzfm_lpg_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    tzfm_lpg_part_t *pm;
    tzfm_lpg_vst_t *vs;
    const int16_t *p = t->p;
    float vel01;

    if (ti >= NPART)
        ti %= NPART;
    if (vi >= NVOICE)
        return;

    pm = (tzfm_lpg_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    vel01 = tzfm_clampf((float)v->vel * (1.0f / 127.0f), 0.12f, 1.0f);

    if (!vs->inited) {
        memset(vs, 0, sizeof *vs);
        vs->inited = 1u;
#if !defined(__PI32V2__)
        dsp_hiir_2x_init(&vs->hiir_down);
        fm_adaa2_init(&vs->adaa2_fold);
        fm_adaa2_init(&vs->adaa2_out);
#endif
        ul_tpt_smooth_snap(&vs->sm_fm, (float)clamp(p[P_E2], -64, 63) * (1.0f / 63.0f));
        ul_tpt_smooth_snap(&vs->sm_fold, (float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f));
        ul_tpt_smooth_snap(&vs->sm_asym, (float)clamp(p[P_E5], -64, 63) * (1.0f / 63.0f));
        ul_tpt_smooth_snap(&vs->sm_cut, (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f));
    }

    /* Per-voice deterministic initial phase spread prevents artificial 4-voice chord sum spikes */
    vs->ph_c = tzfm_wrap01((float)(vi & 7u) * 0.125f);
    vs->ph_m = tzfm_wrap01((float)(vi & 7u) * 0.193f);
    vs->vel01 = vel01;
    vs->ping_trig = 0.85f + 0.30f * vel01;
    if (vs->vac_env < 0.12f)
        vs->vac_env = 0.12f;
}

static void tzfm_lpg_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    tzfm_lpg_part_t *pm;
    tzfm_lpg_vst_t *vs;
    const int16_t *p = t->p;
    float fs = (float)FS;
    float inv_fs = 1.0f / fs;
    float inv_2fs = 0.5f * inv_fs;

    if (!out_l || !out_r || n == 0u || n > CTL || vi >= NVOICE)
        return;
    if (ti >= NPART)
        ti %= NPART;

    pm = (tzfm_lpg_part_t *)ENG_MEM(ti);
    vs = &pm->v[vi];
    if (!vs->inited)
        tzfm_lpg_note_on(t, v);

    uint32_t ratio_idx = (uint32_t)clamp(p[P_E0], 0, (int)TZFM_LPG_RATIO_N - 1);
    float ratio = TZFM_RATIO_VAL[ratio_idx] * tzfm_detune_mul(p[P_E1]);
    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (0.55f / 16384.0f)) : 0.0f;
    float cut_mod   = m ? ((float)m->cutoff * (1.0f / (127.0f * 256.0f))) : 0.0f;

    float fm_tgt   = tzfm_clampf((float)clamp(p[P_E2], -64, 63) * (1.0f / 63.0f) + shape_mod * 0.65f, -1.0f, 1.0f);
    float morph01  = tzfm_clampf((float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float fold_tgt = tzfm_clampf((float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f) + shape_mod * 0.55f, 0.0f, 1.0f);
    float asym_tgt = tzfm_clampf((float)clamp(p[P_E5], -64, 63) * (1.0f / 63.0f), -1.0f, 1.0f);
    uint32_t lpg_mode = (uint32_t)clamp(p[P_E6], 0, (int)TZFM_LPG_MODE_N - 1);
    float cut_tgt  = tzfm_clampf((float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f) + cut_mod, 0.0f, 1.25f);

    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u)
        base_inc = 1u;
    float dt_c_1x = tzfm_clampf((float)base_inc * (1.0f / 4294967296.0f), 1e-5f, 0.42f);
    float dt_c_os = 0.5f * dt_c_1x;
    float dt_m_os = tzfm_clampf(dt_c_os * ratio, 1e-6f, 0.44f);
    float f0_hz   = dt_c_1x * fs;

    /* Nyquist anti-aliasing taper on extreme FM index at very high notes */
    float aa_fm = (dt_c_1x > 0.08f) ? tzfm_clampf((0.40f - dt_c_1x) / 0.32f, 0.14f, 1.0f) : 1.0f;
    float g_sm  = ul_tpt_smooth_G(85.0f, fs);

    /* Vactrol optical dynamics */
    float dec01 = (float)clamp(p[P_DEC], 0, 127) * (1.0f / 127.0f);
    float atk_g = 1.0f - fm_expf(-inv_fs / (0.0012f + 0.0012f * (1.0f - vs->vel01)));
    float tau_fast = (lpg_mode == TZFM_LPG_PING)
        ? (0.048f + 0.240f * dec01 * dec01 + 0.070f * tzfm_clampf(cut_tgt, 0.0f, 1.0f))
        : (0.080f + 0.600f * dec01 * dec01 + 0.200f * tzfm_clampf(cut_tgt, 0.0f, 1.0f));
    float tau_slow = tau_fast * ((lpg_mode == TZFM_LPG_PING) ? 1.95f : 2.35f);
    float dec_slow = fm_expf(-inv_fs / (tau_slow > 0.020f ? tau_slow : 0.020f));
    float dec_fast_blk = fm_expf(-inv_fs / (tau_fast > 0.008f ? tau_fast : 0.008f));
    float a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
    float ping_dec = fm_expf(-inv_fs / (0.012f + 0.022f * dec01));
    float env_q15_01 = m ? tzfm_clampf((float)m->envq15 * (1.0f / 32768.0f), 0.0f, 1.0f) : 1.0f;

    /* Outer voice_amp ramp matching voice.c VOICE_FS scale (calibrated for 1-voice & 4-chord headroom) */
    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    float d_amp = (amp1 - amp0) / (float)n;
    float vfs_scale = (float)VOICE_FS * (1.0f / 32768.0f) * 0.38f;

    /* Key-tracked LPG base / peak cutoff & liquid resonance */
    float kt_hz = tzfm_clampf(f0_hz * 1.4f, 90.0f, 2400.0f);
    float fc_lo = tzfm_clampf(42.0f + 0.35f * kt_hz, 42.0f, 900.0f);
    float cut_clamped = tzfm_clampf(cut_tgt, 0.0f, 1.25f);
    float fc_hi = tzfm_clampf((260.0f + 0.85f * kt_hz) * fm_exp2f(cut_clamped * 5.2f), fc_lo + 80.0f, fs * 0.42f);

    /* Subtle mono-compatible stereo shimmer (centered mono for bass or V_MONO) */
    float stereo_w = (p[P_VOICE] == V_MONO || f0_hz < 95.0f) ? 0.0f : (0.14f + 0.14f * morph01 + 0.10f * fold_tgt);
    float pan_sgn  = (vi & 1u) ? 1.0f : -1.0f;

    /* HF tilt filter coefficient at 2x rate */
    float tilt_g = 1.0f - fm_expf(-inv_2fs * FM_TWO_PI * 1900.0f);

    float ph_c = vs->ph_c;
    float ph_m = vs->ph_m;
    float vac_env = vs->vac_env;
    float vac_slow = vs->vac_slow;
    float ping_trig = vs->ping_trig;
    float s1 = vs->lpg_s1;
    float s2 = vs->lpg_s2;
    float tilt_lp = vs->tilt_lp;
    float ap_side = vs->ap_side;
    float dc_x = vs->dc_x;
    float dc_y = vs->dc_y;
    uint32_t i;

    for (i = 0u; i < n; i++) {
        float fm_cur   = ul_tpt_smooth_step(&vs->sm_fm, fm_tgt, g_sm);
        float fold_cur = ul_tpt_smooth_step(&vs->sm_fold, fold_tgt, g_sm);
        float asym_cur = ul_tpt_smooth_step(&vs->sm_asym, asym_tgt, g_sm);
        float cut_cur  = tzfm_clampf(ul_tpt_smooth_step(&vs->sm_cut, cut_tgt, g_sm), 0.0f, 1.25f);

        float fm_abs  = fm_fabsf(fm_cur);
        float is_exp  = (fm_cur < 0.0f) ? 1.0f : 0.0f;
        float lin_idx = (0.35f + 5.85f * fm_abs * fm_abs) * (fm_abs > 0.002f ? 1.0f : 0.0f) * aa_fm;
        float exp_idx = is_exp * (1.85f * fm_abs) * aa_fm;
        float exp_comp = is_exp ? (1.0f / (1.0f + 0.14f * exp_idx * exp_idx)) : 1.0f;

        float fold_drv  = 0.92f + 5.10f * fold_cur * fold_cur;
        float fold_comp = 1.0f / (1.0f + 0.42f * fold_cur);
        float asym_bias = asym_cur * 0.90f;
        float tilt_amt  = 0.18f + 0.36f * fold_cur + 0.18f * fm_fabsf(asym_cur);

        /* 2x oversampled TZFM + Multi-Stage Buchla Wavefolder */
        float os_out[2];
        float os_mod_last = 0.0f;
        uint32_t s;
        for (s = 0u; s < 2u; s++) {
            ph_m += dt_m_os;
            if (ph_m >= 1.0f)
                ph_m -= fm_floorf(ph_m);
            float mod_sig = tzfm_osc_morph(ph_m, dt_m_os, morph01);
            os_mod_last = mod_sig;

            float exp_mul = is_exp ? (fm_exp2f(exp_idx * mod_sig) * exp_comp) : 1.0f;
            float dt_inst = dt_c_os * exp_mul * (1.0f + lin_idx * mod_sig);
            ph_c = tzfm_wrap01(ph_c + dt_inst);

            float car_sig = tzfm_osc_morph(ph_c, fm_fabsf(dt_inst), morph01);

            /* Buchla wavefolder stage (ADAA2 Chebyshev periodic fold + soft diode round-off) */
            float x_pre = car_sig * fold_drv + asym_bias;
#if !defined(__PI32V2__)
            float f_raw = fm_fold_adaa2(x_pre, &vs->adaa2_fold);
#else
            float f_raw = fm_fold_adaa1(x_pre, &vs->adaa1_fold_x1, &vs->adaa1_fold_F1);
#endif
            float f_warm = (0.76f * f_raw + 0.24f * fm_tanhf(f_raw * 1.35f)) * fold_comp;

            /* Subtle HF presence tilt */
            tilt_lp += tilt_g * (f_warm - tilt_lp);
            float hf = f_warm - tilt_lp;
            os_out[s] = f_warm + tilt_amt * hf;
        }

#if !defined(__PI32V2__)
        float wave_1x = dsp_hiir_2x_down(&vs->hiir_down, os_out[0], os_out[1]);
#else
        float wave_1x = 0.5f * (os_out[0] + os_out[1]);
#endif

        /* Vactrol optical excitation & nonlinear memory decay */
        float exc;
        if (lpg_mode == TZFM_LPG_PING) {
            exc = ping_trig;
            ping_trig *= ping_dec;
        } else {
            float gate_v = v->gate ? (0.45f + 0.55f * env_q15_01) : 0.0f;
            exc = tzfm_clampf(fm_maxf(gate_v, env_q15_01 * (0.65f + 0.35f * vs->vel01)), 0.0f, 1.0f);
        }

        if (exc > vac_env) {
            vac_env += atk_g * (exc - vac_env);
        } else {
            /* Nonlinear CdS optical decay: update expf every 8 samples (~5.5 kHz) */
            if ((i & 7u) == 0u) {
                float nl_mul = (lpg_mode == TZFM_LPG_PING) ? 1.35f : 1.85f;
                float tau_nl = tau_fast * (0.46f + nl_mul * (1.0f - vac_env));
                dec_fast_blk = fm_expf(-inv_fs / (tau_nl > 0.008f ? tau_nl : 0.008f));
            }
            vac_env *= dec_fast_blk;
        }
        if (vac_env > vac_slow) {
            vac_slow += (atk_g * 0.35f) * (vac_env - vac_slow);
        } else {
            vac_slow *= dec_slow;
        }
        vac_env  = tzfm_clampf(vac_env, 0.0f, 1.15f);
        vac_slow = tzfm_clampf(vac_slow, 0.0f, 1.15f);

        float vac_amp    = tzfm_clampf(0.72f * vac_env + 0.28f * vac_slow, 0.0f, 1.05f);
        /* Physical vactrol brightness closes noticeably faster than amplitude */
        float vac_bright = vac_amp * vac_amp * (0.35f + 0.65f * vac_amp);
        if (lpg_mode == TZFM_LPG_LPF && v->gate)
            vac_bright = fm_maxf(vac_bright, 0.16f + 0.24f * cut_cur);

        /* ZDF 2-pole LPG Filter with soft liquid resonance (v5.28: sub-block tanf every 8 samples) */
        if ((i & 7u) == 0u) {
            float fc_lpg = tzfm_clampf(fc_lo + (fc_hi - fc_lo) * vac_bright, 32.0f, fs * 0.42f);
            float g_lpg  = fm_tanf(FM_PI * fc_lpg * inv_fs);
            float res_amt = (lpg_mode == TZFM_LPG_PING)
                ? (0.28f + 0.52f * cut_cur)
                : (0.14f + 0.46f * fm_maxf(0.0f, cut_cur - 0.35f) * 1.35f);
            res_amt = tzfm_clampf(res_amt, 0.05f, 0.82f);
            float k_lpg = 1.55f - 1.05f * res_amt; /* Damping 1.50 down to 0.50 (soft liquid resonance) */
            a1 = 1.0f / (1.0f + g_lpg * (g_lpg + k_lpg));
            a2 = g_lpg * a1;
            a3 = g_lpg * a2;
        }
        /* Soft nonlinearity on damping/bandpass state (stable, never diverges!) */
        float v3 = wave_1x - s2;
        float v1 = a1 * s1 + a2 * v3;
        float v2 = s2 + a2 * s1 + a3 * v3;
        float v1_nl = fm_tanhf(v1 * 0.85f) * (1.0f / 0.85f);
        s1 = tzfm_clampf(2.0f * v1_nl - s1, -6.0f, 6.0f);
        s2 = tzfm_clampf(2.0f * v2 - s2, -6.0f, 6.0f);
        float lpg_sig = v2;

        /* LPG VCA stage by mode (level-matched across BOTH / LPF / PING) */
        float vca_gate;
        float sat_drv;
        if (lpg_mode == TZFM_LPG_LPF) {
            vca_gate = 0.96f;
            sat_drv  = 1.95f;
        } else if (lpg_mode == TZFM_LPG_PING) {
            vca_gate = vac_amp * 1.24f;
            sat_drv  = 3.00f;
        } else {
            /* BOTH: combined VCA + Filter */
            vca_gate = (0.20f + 0.80f * vac_amp) * 0.98f;
            sat_drv  = 2.35f;
        }

        /* DC Blocker & ADAA soft limiter */
        float dc_in = lpg_sig * vca_gate;
        float dc = dc_in - dc_x + 0.9965f * dc_y;
        dc_x = dc_in;
        dc_y = dc;

#if !defined(__PI32V2__)
        float y_mid = fm_tanh_adaa2(dc * sat_drv, &vs->adaa2_out);
#else
        float y_mid = fm_tanh_adaa1(dc * sat_drv, &vs->adaa1_out_x1, &vs->adaa1_out_F1);
#endif
        float amp_cur = amp0 + d_amp * (float)i;
        float g_voice = amp_cur * vfs_scale;

        /* Mono-compatible stereo side shimmer (post-LPG only, zero raw aliased mod leak) */
        float ap_in = ((wave_1x - lpg_sig) * 0.35f) * vca_gate * 0.45f;
        float ap_out = -0.45f * ap_in + ap_side;
        ap_side = ap_in + 0.45f * ap_out;
        float y_side = ap_out * stereo_w * pan_sgn;

        out_l[i] += (y_mid + y_side) * g_voice;
        out_r[i] += (y_mid - y_side) * g_voice;
    }

    vs->ph_c      = ph_c;
    vs->ph_m      = ph_m;
    vs->vac_env   = tzfm_flushf(vac_env);
    vs->vac_slow  = tzfm_flushf(vac_slow);
    vs->ping_trig = tzfm_flushf(ping_trig);
    vs->lpg_s1    = tzfm_flushf(s1);
    vs->lpg_s2    = tzfm_flushf(s2);
    vs->tilt_lp   = tzfm_flushf(tilt_lp);
    vs->ap_side   = tzfm_flushf(ap_side);
    vs->dc_x      = tzfm_flushf(dc_x);
    vs->dc_y      = tzfm_flushf(dc_y);
}

static void tzfm_lpg_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    uint32_t i;

    if (!out || n == 0u || n > CTL)
        return;

    for (i = 0u; i < n; i++) {
        fl[i] = 0.0f;
        fr[i] = 0.0f;
    }
    tzfm_lpg_render_f32(t, v, fl, fr, n, m);

    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]);
        float sf = 0.5f * (fr[i] - fl[i]);
        out[i] += (int32_t)(mf >= 0.0f ? (mf * 32768.0f + 0.5f) : (mf * 32768.0f - 0.5f));
        if (sf != 0.0f) {
            vside[i] = (int32_t)(sf >= 0.0f ? (sf * 32768.0f + 0.5f) : (sf * 32768.0f - 0.5f));
            has_side = 1;
        } else {
            vside[i] = 0;
        }
    }
    if (has_side)
        ul_voice_side_commit();
}

/* 24 Curated, Level-Matched West Coast Presets (ZERO "INIT"):
 * {RATIO, DETUNE, FM_IDX, MORPH, FOLD, ASYM, LPG_MOD, VACTROL}, {A,D,S,R}, fenv, mono, FX, PAT */
static const preset_t TZFM_LPG_PRESETS[24] = {
    { "BUCHLA PLUCK", {  3,   2,  32,  28,  62,  14, TZFM_LPG_BOTH,  84 }, {  0, 92,  72, 54 }, 28, 0, FX(0, 22, 28, 52), PAT(3)  },
    { "TZFM BASS",  {  0,   0,  42,  18,  54, -18, TZFM_LPG_BOTH,  66 }, {  0, 76,  86, 32 }, 34, 1, FX(6, 10, 12, 22), PAT(2)  },
    { "WEST COAST BONGOS",  { 14,   6, -36,  20,  38,  12, TZFM_LPG_PING,  84 }, {  0, 94,  66, 42 }, 30, 0, FX(0, 14, 24, 46), PAT(12) },
    { "VACTROL BELL", { 15,   0,  48,  10,  28,   8, TZFM_LPG_PING,  94 }, {  0, 96,  60, 76 }, 24, 0, FX(0, 26, 36, 70), PAT(7)  },
    { "WEST COAST LEAD",  {  6,   8,  38,  56,  68,  22, TZFM_LPG_LPF,   88 }, {  2, 82, 108, 44 }, 26, 1, FX(4, 24, 26, 44), PAT(4)  },
    { "SOLAR FOLD", {  3,  10,  22,  64,  86, -24, TZFM_LPG_LPF,   72 }, { 38, 94, 118, 82 }, 18, 0, FX(0, 44, 34, 76), PAT(5)  },
    { "METALLIC",   { 13,  14,  56,  42,  78,  32, TZFM_LPG_BOTH,  96 }, {  0, 90,  76, 68 }, 22, 0, FX(4, 28, 38, 68), PAT(7)  },
    { "WOOD LPG",   {  7,  -4,  28,  46,  32, -10, TZFM_LPG_PING,  80 }, {  0, 94,  66, 44 }, 26, 0, FX(0, 12, 22, 48), PAT(3)  },

    { "SUB ZERO",   {  0,   3, -28,  12,  40,  10, TZFM_LPG_BOTH,  56 }, {  0, 78, 100, 28 }, 30, 1, FX(6,  8,  0, 16), PAT(8)  },
    { "KOTO ZERO",  {  9,   4,  44,  52,  58,  26, TZFM_LPG_PING,  86 }, {  0, 94,  64, 56 }, 32, 0, FX(0, 18, 32, 56), PAT(3)  },
    { "ACID FOLD",  {  3,  -6, -48,  78,  96, -34, TZFM_LPG_BOTH,  80 }, {  0, 76,  80, 26 }, 42, 1, FX(10,12, 22, 28), PAT(1)  },
    { "DRIFT PAD",  {  6,  12,  18,  48,  44,  16, TZFM_LPG_LPF,   68 }, { 42, 96, 118, 88 }, 14, 0, FX(0, 48, 36, 80), PAT(5)  },
    { "GLASS TINE", { 10,   2,  34,   8,  32,   6, TZFM_LPG_BOTH,  86 }, {  0, 90,  72, 62 }, 20, 0, FX(0, 26, 26, 56), PAT(6)  },
    { "WEST COAST KALIMBA", {  7,   0,  26,  38,  36, -14, TZFM_LPG_PING,  84 }, {  0, 94,  62, 52 }, 24, 0, FX(0, 18, 28, 54), PAT(3)  },
    { "LIQUID RESONATOR", {  5,  -8, -32,  62,  74,  28, TZFM_LPG_LPF,  108 }, {  2, 78,  98, 42 }, 36, 1, FX(4, 26, 30, 50), PAT(1)  },
    { "THRU FM",    {  3,   5,  58,  16,  36,   0, TZFM_LPG_BOTH,  84 }, {  0, 88,  92, 54 }, 24, 0, FX(0, 28, 24, 52), PAT(6)  },

    { "CYBER PLUCK",  { 11, -10, -52,  84,  88, -28, TZFM_LPG_BOTH,  92 }, {  0, 90,  76, 46 }, 34, 0, FX(6, 22, 34, 48), PAT(13) },
    { "WEST COAST BRASS",   {  3,   4, -34,  72,  76,  20, TZFM_LPG_LPF,   82 }, { 10, 86, 110, 44 }, 30, 0, FX(4, 22, 20, 46), PAT(4)  },
    { "KICK PING",  {  0,   0, -54,  14,  44,   8, TZFM_LPG_PING,  70 }, {  0, 92,  64, 36 }, 38, 1, FX(8,  0,  8, 18), PAT(12) },
    { "VACTROL CHIME",  { 12,   3,  40,  12,  42, -12, TZFM_LPG_PING,  98 }, {  0, 96,  62, 80 }, 22, 0, FX(0, 30, 38, 74), PAT(7)  },
    { "SHIMMER FOLD", {  7,  11,  26,  58,  92,  34, TZFM_LPG_LPF,   78 }, { 36, 94, 118, 84 }, 18, 0, FX(0, 46, 38, 82), PAT(5)  },
    { "RESONANT GONG",  { 15, -16, -46,  44,  82, -30, TZFM_LPG_PING, 104 }, {  4, 96,  66, 86 }, 26, 0, FX(4, 32, 42, 82), PAT(8)  },
    { "DARK ORGAN", {  1,   6,  24,  88,  52,  18, TZFM_LPG_LPF,   62 }, {  2, 84, 118, 42 }, 14, 0, FX(0, 34, 20, 52), PAT(6)  },
    { "WEST COAST TAPE",  {  4,   9,  30,  36,  64, -16, TZFM_LPG_BOTH,  70 }, { 24, 92, 112, 76 }, 16, 0, FX(2, 40, 34, 72), PAT(5)  },
};

static const char *const TZFM_LPG_CAT[24] = {
    "PLUCK", "BASS", "PERC", "KEYS", "LEAD", "PAD",  "FX",   "PERC",
    "BASS",  "PLUCK","BASS", "PAD",  "KEYS", "PLUCK","LEAD", "KEYS",
    "PLUCK", "LEAD", "PERC", "KEYS", "PAD",  "FX",   "KEYS", "PAD"
};
_Static_assert(NELEM(TZFM_LPG_CAT) == NELEM(TZFM_LPG_PRESETS), "TZFM_LPG_CAT matches presets");

static const engine_t ENG_TZFM_LPG = {
    .name       = "TZFM-LPG",
    .page_title = { "TZFM", "LPG" },
    .edit = {
        { "RATIO",   F_ENUM,   0, TZFM_LPG_RATIO_N - 1,  3, N_TZFM_RATIO,    0 },
        { "DETUNE",  F_BIPCT,-64,                   63,  0, 0,               0 },
        { "FM IDX",  F_BIPCT,-64,                   63, 32, 0,               0 },
        { "MORPH",   F_PCT,    0,                  127, 24, 0,               0 },
        { "FOLD",    F_PCT,    0,                  127, 48, 0,               0 },
        { "ASYM",    F_BIPCT,-64,                   63,  0, 0,               0 },
        { "LPG MOD", F_ENUM,   0,  TZFM_LPG_MODE_N - 1,  0, N_TZFM_LPG_MODE, 0 },
        { "VACTROL", F_CUTOFF, 0,                  127, 78, 0,               0 },
    },
    .presets  = TZFM_LPG_PRESETS,
    .npresets = NELEM(TZFM_LPG_PRESETS),
    .knob     = { P_E2, P_E4, P_E7, P_E0 },
    .poly     = NVOICE,
    .mem      = (uint16_t)sizeof(tzfm_lpg_part_t),
    .keep     = 0u,
    .note_on  = tzfm_lpg_note_on,
    .render   = tzfm_lpg_render,
};

#endif /* UNLEASHED_ENG_TZFM_LPG_C */
