/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #91 WASSERSTEIN (ENG_WASSERSTEIN, ENGI_WASSERSTEIN = 91u) — v5.30
 * Clean-room 64-Partial 1D Optimal Transport (Wasserstein-2 CDF Inverse Geodesic)
 * Spectral Morphing Synthesizer:
 *   - 64 complex-phasor harmonic/stretched partials vectorized with fl_simd.h (NEON/SSE2/scalar)
 *   - Exact 1D Wasserstein-2 transport: spectral energy peaks physically *glide* across frequency
 *     from archetype A to archetype B along CDF quantile geodesics (zero linear crossfade hollowness)
 *   - Live Sidechain spectral envelope tilt tracking (ul_sc_read_sample fallback safe)
 *   - Zero heap, zero libm/Android/Win headers, native stereo float32 via ENG_RENDER_F32. */
#ifndef UNLEASHED_ENG_WASSERSTEIN_C
#define UNLEASHED_ENG_WASSERSTEIN_C

#include "../ul_dsp_compat.h"
#include "../../fl_simd.h"

#ifndef ENGI_WASSERSTEIN
#define ENGI_WASSERSTEIN 91u
#endif

#define WST_POLY      8u
#define WST_PARTIALS  64u
#define WST_ARCH_N    8u
#define WST_N_PRESETS 26u

static const char *const N_WST_ARCH[] = {
    "WARM SAW", "REED ODD", "CHOIR AH", "GLASS BL", "CELLO BW", "BRASS FM", "FORM EE", "NOIS AIR", 0
};

/* 8 normalized spectral density archetypes (sum > 0) compressed to 16 anchor bins */
static const float WST_ARCH_SPEC[WST_ARCH_N][16] = {
    /* 0 WARM SAW */ { 1.00f,0.75f,0.58f,0.46f,0.38f,0.32f,0.27f,0.22f,0.18f,0.15f,0.12f,0.10f,0.08f,0.06f,0.04f,0.03f },
    /* 1 REED ODD */ { 1.00f,0.08f,0.72f,0.06f,0.50f,0.05f,0.34f,0.04f,0.22f,0.04f,0.14f,0.03f,0.09f,0.02f,0.06f,0.02f },
    /* 2 CHOIR AH */ { 0.35f,0.92f,1.00f,0.45f,0.72f,0.88f,0.32f,0.16f,0.12f,0.28f,0.22f,0.08f,0.05f,0.04f,0.03f,0.02f },
    /* 3 GLASS BL */ { 0.85f,0.05f,0.08f,0.78f,0.10f,0.06f,0.68f,0.08f,0.05f,0.52f,0.04f,0.04f,0.38f,0.03f,0.28f,0.15f },
    /* 4 CELLO BW */ { 1.00f,0.82f,0.52f,0.68f,0.40f,0.28f,0.36f,0.22f,0.16f,0.12f,0.10f,0.08f,0.06f,0.05f,0.04f,0.03f },
    /* 5 BRASS FM */ { 0.45f,0.78f,0.95f,1.00f,0.88f,0.72f,0.58f,0.44f,0.34f,0.25f,0.18f,0.13f,0.09f,0.06f,0.04f,0.03f },
    /* 6 FORM EE  */ { 0.90f,0.25f,0.08f,0.06f,0.10f,0.28f,0.78f,0.95f,0.62f,0.26f,0.14f,0.10f,0.08f,0.05f,0.04f,0.02f },
    /* 7 NOIS AIR */ { 0.22f,0.30f,0.38f,0.45f,0.52f,0.60f,0.68f,0.74f,0.78f,0.72f,0.64f,0.55f,0.46f,0.38f,0.30f,0.24f },
};

typedef struct {
    float ph[WST_PARTIALS];
    float inc[WST_PARTIALS];
    float amp[WST_PARTIALS];
    float amp_tgt[WST_PARTIALS];
    float dc_lx, dc_ly, dc_rx, dc_ry;
    float sc_env;
    float f0;
    float vel_g;
    uint32_t param_hash;
    uint8_t note;
    uint8_t active;
} wst_voice_t;

typedef struct {
    wst_voice_t v[WST_POLY];
} wst_mem_t;

ENG_MEM_FITS("WASSERSTEIN", sizeof(wst_mem_t));
_Static_assert(sizeof(wst_mem_t) <= 34816u, "WASSERSTEIN state over ENG_MEM_PART");

/* 1D Wasserstein-2 optimal transport: interpolate quantile positions q_m between A and B */
static void wst_rebuild(wst_voice_t *vs, const track_t *t, float f0, float morph_eff, float tilt_eff)
{
    uint32_t a_idx = (uint32_t)clamp(t->p[P_E0], 0, (int32_t)(WST_ARCH_N - 1u));
    uint32_t b_idx = (uint32_t)clamp(t->p[P_E1], 0, (int32_t)(WST_ARCH_N - 1u));
    float morph01  = fm_clampf(morph_eff, 0.0f, 1.0f);
    float stretch  = (float)clamp(t->p[P_E3], 0, 127) * (1.0f / 127.0f);
    float tilt01   = fm_clampf(tilt_eff, 0.0f, 1.0f);
    float warp01   = (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    float damp01   = (float)clamp(t->p[P_E6], 0, 127) * (1.0f / 127.0f);

    float cdf_a[16], cdf_b[16];
    float sa = 0.0f, sb = 0.0f;
    uint32_t j, k;
    for (j = 0u; j < 16u; j++) {
        sa += WST_ARCH_SPEC[a_idx][j];
        sb += WST_ARCH_SPEC[b_idx][j];
        cdf_a[j] = sa;
        cdf_b[j] = sb;
    }
    for (j = 0u; j < 16u; j++) {
        cdf_a[j] /= (sa + 1e-6f);
        cdf_b[j] /= (sb + 1e-6f);
    }

    float inv_fs = 1.0f / (float)FS;
    float nyq = (float)FS * 0.43f;
    float st_b = stretch * stretch * 0.0042f;
    float slope = 0.35f + (1.0f - tilt01) * 1.35f + damp01 * 0.35f;
    float w_pow = 0.65f + warp01 * 0.75f;
    float sum_a = 0.0f;

    /* Clear target bins then deposit transported mass (true push-forward geodesic!) */
    for (k = 0u; k < WST_PARTIALS; k++) vs->amp_tgt[k] = 0.0f;

    for (j = 0u; j < 64u; j++) {
        float u = ((float)j + 0.5f) * (1.0f / 64.0f);
        /* Inverse CDF lookup in A and B */
        float pa = 0.0f, pb = 0.0f;
        uint32_t m;
        for (m = 0u; m < 15u; m++) {
            if (u <= cdf_a[m]) break;
        }
        float lo_a = (m == 0u) ? 0.0f : cdf_a[m - 1u];
        pa = (float)m + fm_clampf((u - lo_a) / (cdf_a[m] - lo_a + 1e-5f), 0.0f, 1.0f);

        for (m = 0u; m < 15u; m++) {
            if (u <= cdf_b[m]) break;
        }
        float lo_b = (m == 0u) ? 0.0f : cdf_b[m - 1u];
        pb = (float)m + fm_clampf((u - lo_b) / (cdf_b[m] - lo_b + 1e-5f), 0.0f, 1.0f);

        /* Wasserstein-2 geodesic barycenter coordinate x_t = (1-t)*pa + t*pb */
        float xt = pa + morph01 * (pb - pa);
        float bin_f = fm_clampf(xt * (63.0f / 16.0f), 0.0f, 62.99f);
        float warped = fm_powf(bin_f * (1.0f / 63.0f), w_pow) * 62.99f;
        uint32_t k0 = (uint32_t)warped;
        float frac = warped - (float)k0;
        float mass = 1.0f / 64.0f;
        vs->amp_tgt[k0] += mass * (1.0f - frac);
        if (k0 + 1u < WST_PARTIALS) vs->amp_tgt[k0 + 1u] += mass * frac;
    }

    for (k = 0u; k < WST_PARTIALS; k++) {
        float h = (float)(k + 1u);
        float h_eff = h * fm_exp2f(0.5f * fm_log2f(1.0f + st_b * h * h));
        float fk = f0 * h_eff;
        if (fk >= nyq) {
            vs->inc[k] = 0.0f;
            vs->amp_tgt[k] = 0.0f;
            continue;
        }
        vs->inc[k] = fk * inv_fs;
        /* v5.38: preserve sharper spectral contrast between archetypes (less sqrt/slope flattening) */
        float a = fm_powf(vs->amp_tgt[k] + 1e-6f, 0.72f) * fm_exp2f(-(slope * 0.78f) * fm_log2f(h));
        if (fk > nyq * 0.78f) a *= fm_clampf((nyq - fk) / (nyq * 0.22f), 0.0f, 1.0f);
        vs->amp_tgt[k] = a;
        sum_a += a;
    }

    float norm = (sum_a > 0.04f) ? (1.18f / fm_sqrtf(sum_a)) : 0.45f;
    for (k = 0u; k < WST_PARTIALS; k++) vs->amp_tgt[k] *= norm;
}

static uint32_t wst_air_rng = 0x57415353u;
static float wst_air_lp1 = 0.0f, wst_air_lp2 = 0.0f;

static void wst_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % WST_POLY;
    if (p >= NPART) return;
    wst_mem_t *mem = (wst_mem_t *)ENG_MEM(p);
    wst_voice_t *vs = &mem->v[vi];
    float f0 = 440.0f * fm_exp2f(((float)v->note - 69.0f) * (1.0f / 12.0f));
    uint32_t k;
    vs->f0 = f0;
    vs->note = v->note;
    vs->vel_g = 0.28f + 0.72f * ((float)(v->vel ? v->vel : 100u) * (1.0f / 127.0f));
    vs->dc_lx = vs->dc_ly = vs->dc_rx = vs->dc_ry = 0.0f;
    vs->sc_env = 0.0f; /* v5.38: repurposed as live morph sweep phase (0..1+) */
    vs->active = 1u;
    for (k = 0u; k < WST_PARTIALS; k++) {
        vs->ph[k] = (float)((k * 53u + v->note * 19u) & 255u) * (1.0f / 256.0f);
        vs->amp[k] = 0.0f;
    }
    wst_rebuild(vs, t, f0, 0.0f, (float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f));
    for (k = 0u; k < WST_PARTIALS; k++) vs->amp[k] = vs->amp_tgt[k];
    vs->param_hash = 0xFFFFFFFFu;
}

static void wasserstein_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v) % WST_POLY;
    if (p >= NPART || !out_l || !out_r || n == 0u || n > CTL) return;
    wst_mem_t *mem = (wst_mem_t *)ENG_MEM(p);
    wst_voice_t *vs = &mem->v[vi];
    if (!vs->active) return;

    float spread = (float)clamp(t->p[P_E7], 0, 127) * (1.0f / 127.0f);
    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float da = (a1 - a0) / (float)n;
    float gain_cur = a0 * vs->vel_g;
    float gain_step = da * vs->vel_g;
    if (a0 <= 1e-6f && a1 <= 1e-6f && !v->gate) return;

    /* v5.38: live time-varying A->B / A<->B Wasserstein morph sweep + mod routing (cutoff, shape, MW, AT) */
    uint32_t a_idx = (uint32_t)clamp(t->p[P_E0], 0, (int32_t)(WST_ARCH_N - 1u));
    uint32_t b_idx = (uint32_t)clamp(t->p[P_E1], 0, (int32_t)(WST_ARCH_N - 1u));
    float base_morph = (float)clamp(t->p[P_E2], 0, 127) * (1.0f / 127.0f);
    float cut_mod = m ? ((float)m->cutoff * (0.45f / (127.0f * 256.0f))) : 0.0f;
    float shp_mod = m ? ((float)(m->shape - (64 << 8)) * (0.55f / 16384.0f)) : 0.0f;
    float mw_mod  = (float)clamp(t->mw, 0, 127) * (0.65f / 127.0f);
    float at_mod  = (float)clamp(t->at, 0, 127) * (0.45f / 127.0f);
    /* Advance internal morph sweep: slow sinusoidal A<->B geodesic oscillation (0.28..0.90 Hz scaled by base_morph) */
    float sweep_hz = 0.25f + 0.55f * (float)clamp(t->p[P_E5], 0, 127) * (1.0f / 127.0f);
    vs->sc_env += sweep_hz * (float)n * (1.0f / (float)FS);
    if (vs->sc_env >= 1.0f) vs->sc_env -= 1.0f;
    float lfo_m = 0.5f - 0.5f * fm_cosf(FM_TWO_PI * vs->sc_env);
    /* Blend toward full A<->B oscillation whenever A != B, while keeping user knob/MW/shape dominant */
    float auto_depth = (a_idx != b_idx) ? 0.65f : 0.20f;
    float morph_eff = fm_clampf(base_morph * (1.0f - auto_depth) + lfo_m * auto_depth + shp_mod + mw_mod + at_mod, 0.0f, 1.0f);
    float tilt_eff  = fm_clampf((float)clamp(t->p[P_E4], 0, 127) * (1.0f / 127.0f) + cut_mod, 0.05f, 1.0f);
    uint32_t m_q = (uint32_t)(morph_eff * 63.0f);
    uint32_t t_q = (uint32_t)(tilt_eff * 31.0f);
    uint32_t phash = (((uint32_t)(a_idx) | ((uint32_t)(b_idx) << 3) |
                      ((m_q & 63u) << 6) | ((uint32_t)(t->p[P_E3] & 127) << 12) |
                      ((t_q & 31u) << 19)) ^ ((uint32_t)(t->p[P_E5] & 127) * 2654435761u) ^
                      ((uint32_t)(t->p[P_E6] & 127) * 40503u));
    if (phash != vs->param_hash) {
        wst_rebuild(vs, t, vs->f0, morph_eff, tilt_eff);
        vs->param_hash = phash;
    }
    /* Real smooth bandpass breath/air component proportional to NOIS AIR (arch 7) mass */
    float air_w = ((a_idx == 7u) ? (1.0f - morph_eff) : 0.0f) + ((b_idx == 7u) ? morph_eff : 0.0f);
    air_w = fm_clampf(air_w, 0.0f, 1.0f) * 0.065f;

    float pitch_mul = 1.0f;
    if (vs->f0 > 1.0f && m && m->inc > 0u) {
        float tgt_hz = (float)m->inc * ((float)FS / 4294967296.0f);
        pitch_mul = fm_clampf(tgt_hz / vs->f0, 0.25f, 4.0f);
    }

    fl_f32x4_t vpm = fl_vsplat4(pitch_mul);
    fl_f32x4_t vpan_l = fl_vloadu4((const float[4]){0.5f + 0.44f * spread, 0.5f - 0.44f * spread, 0.5f + 0.30f * spread, 0.5f - 0.30f * spread});
    fl_f32x4_t vpan_r = fl_vloadu4((const float[4]){0.5f - 0.44f * spread, 0.5f + 0.44f * spread, 0.5f - 0.30f * spread, 0.5f + 0.30f * spread});
    fl_f32x4_t vslew = fl_vsplat4(0.012f);

    float dclx = vs->dc_lx, dcly = vs->dc_ly, dcrx = vs->dc_rx, dcry = vs->dc_ry;
    uint32_t i, k;
    for (i = 0u; i < n; i++) {
        fl_f32x4_t acc_l = fl_vsplat4(0.0f);
        fl_f32x4_t acc_r = fl_vsplat4(0.0f);
        for (k = 0u; k < WST_PARTIALS; k += 4u) {
            fl_f32x4_t vph   = fl_vloadu4(&vs->ph[k]);
            fl_f32x4_t vinc  = fl_vmul4(fl_vloadu4(&vs->inc[k]), vpm);
            fl_f32x4_t vamp  = fl_vloadu4(&vs->amp[k]);
            fl_f32x4_t vtgt  = fl_vloadu4(&vs->amp_tgt[k]);
            vamp = fl_vfma4(fl_vsub4(vtgt, vamp), vslew, vamp);
            vph = fl_vwrap01_4(fl_vadd4(vph, vinc));
            fl_f32x4_t s = fl_vmul4(fl_vsin_turns4(vph), vamp);
            acc_l = fl_vfma4(s, vpan_l, acc_l);
            acc_r = fl_vfma4(s, vpan_r, acc_r);
            fl_vstoreu4(&vs->ph[k], vph);
            fl_vstoreu4(&vs->amp[k], vamp);
        }
        float air_l = 0.0f, air_r = 0.0f;
        if (air_w > 0.002f) {
            wst_air_rng = wst_air_rng * 1664525u + 1013904223u;
            float wn = ((float)(int32_t)(wst_air_rng >> 16) - 32768.0f) * (1.0f / 32768.0f);
            wst_air_lp1 += 0.16f * (wn - wst_air_lp1); /* ~1.1 kHz LP */
            wst_air_lp2 += 0.035f * (wst_air_lp1 - wst_air_lp2); /* ~240 Hz HP */
            float bp = wst_air_lp1 - wst_air_lp2;
            air_l = bp * air_w * (0.7f + 0.3f * spread);
            air_r = bp * air_w * (0.7f - 0.3f * spread);
        }
        float sl = fm_tanhf((fl_vhsum4(acc_l) + air_l) * 1.18f) * 0.84f;
        float sr = fm_tanhf((fl_vhsum4(acc_r) + air_r) * 1.18f) * 0.84f;
        float yl = sl - dclx + 0.996f * dcly; dclx = sl; dcly = yl;
        float yr = sr - dcrx + 0.996f * dcry; dcrx = sr; dcry = yr;
        out_l[i] += yl * gain_cur;
        out_r[i] += yr * gain_cur;
        gain_cur += gain_step;
    }
    vs->dc_lx = fm_flush(dclx);
    vs->dc_ly = fm_flush(dcly);
    vs->dc_rx = fm_flush(dcrx);
    vs->dc_ry = fm_flush(dcry);
}

static void wst_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (!out || n == 0u || n > CTL) return;
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    wasserstein_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++)
        out[i] += clamp((int32_t)(0.5f * (fl[i] + fr[i]) * 32768.0f), -32767, 32767);
}

/* 24 ALL-CAPS English Factory Presets (alphabetical) */
static const preset_t WST_PRESETS[WST_N_PRESETS] = {
    { "AIR CHOIR MORPH",  { 2, 7, 48,  4, 82, 64, 18, 92 }, { 38, 92, 112, 78 }, 16, 0, FX(0, 28, 28, 76), PAT(5) },
    { "BELL TO BRASS",    { 3, 5, 52, 26, 78, 62, 22, 86 }, {  4, 88,  72, 66 }, 18, 0, FX(0, 22, 26, 70), PAT(4) },
    { "BRASS TO AIR",     { 5, 7, 44,  6, 74, 58, 20, 88 }, { 14, 90, 108, 68 }, 20, 0, FX(2, 24, 24, 68), PAT(3) },
    { "CELLO FORMANT",    { 4, 2, 46,  4, 70, 60, 16, 78 }, { 28, 94, 114, 72 }, 14, 0, FX(0, 22, 20, 68), PAT(5) },
    { "CHOIR GEODESIC",   { 2, 6, 56,  2, 80, 64, 16, 94 }, { 42, 96, 118, 82 }, 14, 0, FX(0, 32, 26, 80), PAT(5) },
    { "CRYSTAL GLIDE",    { 3, 6, 62, 34, 92, 72, 26, 98 }, {  2, 86,  48, 74 }, 16, 0, FX(0, 28, 34, 82), PAT(7) },
    { "DARK TRANSPORT",   { 0, 4, 50,  8, 44, 52, 34, 72 }, { 24, 90, 104, 64 }, 18, 0, FX(0, 18, 18, 62), PAT(5) },
    { "EE TO AH DRIFT",   { 6, 2, 50,  4, 76, 64, 18, 88 }, { 32, 92, 114, 74 }, 14, 0, FX(0, 28, 24, 74), PAT(5) },
    { "GLASS HARMONICA",  { 3, 2, 36, 18, 84, 68, 24, 96 }, { 16, 94,  96, 80 }, 16, 0, FX(0, 30, 32, 84), PAT(7) },
    { "HOLLOW REED OT",   { 1, 6, 40,  4, 68, 56, 22, 76 }, { 10, 88,  98, 54 }, 18, 0, FX(0, 16, 20, 56), PAT(6) },
    { "LIQUID BRASS",     { 5, 4, 48,  6, 80, 66, 16, 84 }, { 12, 90, 104, 58 }, 20, 0, FX(2, 22, 22, 62), PAT(4) },
    { "METAL MASS SHIFT", { 3, 5, 68, 62, 88, 78, 30, 96 }, {  2, 84,  42, 70 }, 22, 0, FX(4, 24, 30, 76), PAT(12) },
    { "OBOE TO CHOIR",    { 1, 2, 54,  4, 74, 62, 20, 84 }, { 22, 92, 110, 68 }, 16, 0, FX(0, 24, 22, 72), PAT(5) },
    { "OPTIMAL BASS",     { 0, 1, 38,  0, 58, 48, 28, 38 }, {  0, 78,  84, 36 }, 24, 1, FX(6,  8,  6, 28), PAT(2) },
    { "PRISM TRANSPORT",  { 3, 7, 58, 22, 86, 74, 24, 104},{  8, 92,  82, 76 }, 16, 0, FX(0, 30, 34, 80), PAT(7) },
    { "REED TO GLASS",    { 1, 3, 60, 28, 78, 66, 24, 90 }, {  6, 88,  66, 68 }, 18, 0, FX(0, 24, 28, 72), PAT(6) },
    { "SAW TO CHOIR",     { 0, 2, 52,  4, 76, 60, 18, 88 }, { 26, 94, 112, 74 }, 16, 0, FX(0, 28, 24, 74), PAT(5) },
    { "SILK GEODESIC",    { 4, 7, 42,  6, 68, 60, 16, 92 }, { 34, 94, 116, 78 }, 14, 0, FX(0, 30, 24, 78), PAT(5) },
    { "SPECTRAL WIND",    { 7, 6, 46, 12, 78, 68, 22, 96 }, { 46, 96, 114, 84 }, 16, 0, FX(0, 34, 30, 82), PAT(5) },
    { "STRETCHED BELL",   { 3, 3, 24, 76, 84, 72, 32, 92 }, {  0, 88,  26, 78 }, 18, 0, FX(0, 26, 36, 84), PAT(7) },
    { "SUB CELLO SWEEP",  { 4, 0, 30,  2, 48, 52, 24, 62 }, { 18, 90, 108, 54 }, 20, 0, FX(2, 16, 14, 48), PAT(2) },
    { "VELVET FORMANT",   { 2, 4, 38,  4, 62, 58, 22, 86 }, { 30, 92, 112, 72 }, 14, 0, FX(0, 26, 22, 70), PAT(5) },
    { "VOCAL MONOLITH",   { 6, 5, 60,  8, 72, 64, 20, 90 }, { 24, 94, 116, 76 }, 16, 0, FX(0, 28, 28, 78), PAT(5) },
    { "WARP ORGAN OT",    { 1, 5, 34,  6, 76, 70, 14, 82 }, {  4, 86, 116, 42 }, 14, 0, FX(2, 22, 18, 58), PAT(3) },
    /* 24..25: v5.32 Xenharmonic Spectral Transport (+2) */
    { "SEPTIMAL MORPH",   { 2, 4, 48, 24, 78, 70, 18, 98 }, { 22, 94, 116, 78 }, 16, 0, FX(0, 30, 32, 80), PAT(5) },
    { "XEN SPECTRAL DRIFT",{ 3, 7, 56, 38, 84, 76, 20,108 }, { 34, 96, 118, 86 }, 16, 0, FX(0, 34, 38, 86), PAT(5) },
};

static const engine_t ENG_WASSERSTEIN = {
    .name       = "WASSERSTEIN",
    .page_title = { "TRANSPORT", "SPECTRUM" },
    .edit = {
        { "SPEC A", F_ENUM, 0, (int16_t)(WST_ARCH_N - 1u), 0, N_WST_ARCH, 0 },
        { "SPEC B", F_ENUM, 0, (int16_t)(WST_ARCH_N - 1u), 2, N_WST_ARCH, 0 },
        { "MORPH",  F_PCT,  0, 127, 50, 0, 0 },
        { "STRTCH", F_PCT,  0, 127,  4, 0, 0 },
        { "TILT",   F_PCT,  0, 127, 74, 0, 0 },
        { "WARP",   F_PCT,  0, 127, 64, 0, 0 },
        { "DAMP",   F_PCT,  0, 127, 20, 0, 0 },
        { "SPREAD", F_PCT,  0, 127, 86, 0, 0 },
    },
    .presets  = WST_PRESETS,
    .npresets = NELEM(WST_PRESETS),
    .knob     = { P_E2, P_E4, P_E3, P_E7 },
    .poly     = WST_POLY,
    .mem      = (uint16_t)sizeof(wst_mem_t),
    .note_on  = wst_note_on,
    .render   = wst_render,
};

#endif /* UNLEASHED_ENG_WASSERSTEIN_C */
