/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #91 WASSERSTEIN
 * 64-partial 1D Optimal Transport (Wasserstein-2 CDF geodesic) spectral morpher.
 * Zero dependency on core.h, dsp_float.h, or any GPL shell; zero static globals. */
#ifndef FL_ORIG_WASSERSTEIN_KERNEL_H
#define FL_ORIG_WASSERSTEIN_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_WST_PARTIALS 64u
#define FL_WST_ARCH_N   8u

static const float FL_WST_ARCH_SPEC[FL_WST_ARCH_N][16] = {
    { 1.00f,0.75f,0.58f,0.46f,0.38f,0.32f,0.27f,0.22f,0.18f,0.15f,0.12f,0.10f,0.08f,0.06f,0.04f,0.03f },
    { 1.00f,0.08f,0.72f,0.06f,0.50f,0.05f,0.34f,0.04f,0.22f,0.04f,0.14f,0.03f,0.09f,0.02f,0.06f,0.02f },
    { 0.35f,0.92f,1.00f,0.45f,0.72f,0.88f,0.32f,0.16f,0.12f,0.28f,0.22f,0.08f,0.05f,0.04f,0.03f,0.02f },
    { 0.85f,0.05f,0.08f,0.78f,0.10f,0.06f,0.68f,0.08f,0.05f,0.52f,0.04f,0.04f,0.38f,0.03f,0.28f,0.15f },
    { 1.00f,0.82f,0.52f,0.68f,0.40f,0.28f,0.36f,0.22f,0.16f,0.12f,0.10f,0.08f,0.06f,0.05f,0.04f,0.03f },
    { 0.45f,0.78f,0.95f,1.00f,0.88f,0.72f,0.58f,0.44f,0.34f,0.25f,0.18f,0.13f,0.09f,0.06f,0.04f,0.03f },
    { 0.90f,0.25f,0.08f,0.06f,0.10f,0.28f,0.78f,0.95f,0.62f,0.26f,0.14f,0.10f,0.08f,0.05f,0.04f,0.02f },
    { 0.22f,0.30f,0.38f,0.45f,0.52f,0.60f,0.68f,0.74f,0.78f,0.72f,0.64f,0.55f,0.46f,0.38f,0.30f,0.24f },
};

typedef struct {
    float ph[FL_WST_PARTIALS];
    float inc[FL_WST_PARTIALS];
    float amp[FL_WST_PARTIALS];
    float amp_tgt[FL_WST_PARTIALS];
    float dc_lx, dc_ly, dc_rx, dc_ry;
    float sc_env;
    float f0;
    float vel_g;
    float air_lp1;
    float air_lp2;
    uint32_t air_rng;
    uint32_t param_hash;
    uint8_t note;
    uint8_t active;
} fl_wst_voice_t;

static inline void fl_wst_rebuild(fl_wst_voice_t *vs, const int16_t p[8], float fs, float f0, float morph_eff, float tilt_eff)
{
    uint32_t a_idx = (uint32_t)flm_clampi(p[0], 0, (int32_t)(FL_WST_ARCH_N - 1u));
    uint32_t b_idx = (uint32_t)flm_clampi(p[1], 0, (int32_t)(FL_WST_ARCH_N - 1u));
    float morph01  = flm_clampf(morph_eff, 0.0f, 1.0f);
    float stretch  = (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f);
    float tilt01   = flm_clampf(tilt_eff, 0.0f, 1.0f);
    float warp01   = (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f);
    float damp01   = (float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f);

    float cdf_a[16], cdf_b[16];
    float sa = 0.0f, sb = 0.0f;
    uint32_t j, k;
    for (j = 0u; j < 16u; j++) {
        sa += FL_WST_ARCH_SPEC[a_idx][j];
        sb += FL_WST_ARCH_SPEC[b_idx][j];
        cdf_a[j] = sa;
        cdf_b[j] = sb;
    }
    for (j = 0u; j < 16u; j++) {
        cdf_a[j] /= (sa + 1e-6f);
        cdf_b[j] /= (sb + 1e-6f);
    }

    float inv_fs = 1.0f / fs;
    float nyq = fs * 0.43f;
    float st_b = stretch * stretch * 0.0042f;
    float slope = 0.35f + (1.0f - tilt01) * 1.35f + damp01 * 0.35f;
    float w_pow = 0.65f + warp01 * 0.75f;
    float sum_a = 0.0f;

    for (k = 0u; k < FL_WST_PARTIALS; k++) vs->amp_tgt[k] = 0.0f;

    for (j = 0u; j < 64u; j++) {
        float u = ((float)j + 0.5f) * (1.0f / 64.0f);
        float pa, pb;
        uint32_t m;
        for (m = 0u; m < 15u; m++) if (u <= cdf_a[m]) break;
        float lo_a = (m == 0u) ? 0.0f : cdf_a[m - 1u];
        pa = (float)m + flm_clampf((u - lo_a) / (cdf_a[m] - lo_a + 1e-5f), 0.0f, 1.0f);

        for (m = 0u; m < 15u; m++) if (u <= cdf_b[m]) break;
        float lo_b = (m == 0u) ? 0.0f : cdf_b[m - 1u];
        pb = (float)m + flm_clampf((u - lo_b) / (cdf_b[m] - lo_b + 1e-5f), 0.0f, 1.0f);

        float xt = pa + morph01 * (pb - pa);
        float bin_f = flm_clampf(xt * (63.0f / 16.0f), 0.0f, 62.99f);
        float warped = flm_powf(bin_f * (1.0f / 63.0f), w_pow) * 62.99f;
        uint32_t k0 = (uint32_t)warped;
        float frac = warped - (float)k0;
        float mass = 1.0f / 64.0f;
        vs->amp_tgt[k0] += mass * (1.0f - frac);
        if (k0 + 1u < FL_WST_PARTIALS) vs->amp_tgt[k0 + 1u] += mass * frac;
    }

    for (k = 0u; k < FL_WST_PARTIALS; k++) {
        float h = (float)(k + 1u);
        float h_eff = h * flm_exp2f(0.5f * flm_log2f(1.0f + st_b * h * h));
        float fk = f0 * h_eff;
        if (fk >= nyq) {
            vs->inc[k] = 0.0f;
            vs->amp_tgt[k] = 0.0f;
            continue;
        }
        vs->inc[k] = fk * inv_fs;
        float a = flm_powf(vs->amp_tgt[k] + 1e-6f, 0.72f) * flm_exp2f(-(slope * 0.78f) * flm_log2f(h));
        if (fk > nyq * 0.78f) a *= flm_clampf((nyq - fk) / (nyq * 0.22f), 0.0f, 1.0f);
        vs->amp_tgt[k] = a;
        sum_a += a;
    }

    float norm = (sum_a > 0.04f) ? (1.18f / flm_sqrtf(sum_a)) : 0.45f;
    for (k = 0u; k < FL_WST_PARTIALS; k++) vs->amp_tgt[k] *= norm;
}

static inline void fl_wst_note_on(fl_wst_voice_t *vs, const int16_t p[8], float fs, uint8_t note, uint8_t vel, uint32_t seed)
{
    float f0 = 440.0f * flm_exp2f(((float)note - 69.0f) * (1.0f / 12.0f));
    uint32_t k;
    vs->f0 = f0;
    vs->note = note;
    vs->vel_g = 0.28f + 0.72f * ((float)(vel ? vel : 100u) * (1.0f / 127.0f));
    vs->dc_lx = vs->dc_ly = vs->dc_rx = vs->dc_ry = 0.0f;
    vs->sc_env = 0.0f;
    vs->air_lp1 = vs->air_lp2 = 0.0f;
    vs->air_rng = seed ? seed : (0x57415353u ^ ((uint32_t)note * 2654435761u));
    vs->active = 1u;
    for (k = 0u; k < FL_WST_PARTIALS; k++) {
        vs->ph[k] = (float)((k * 53u + note * 19u) & 255u) * (1.0f / 256.0f);
        vs->amp[k] = 0.0f;
    }
    fl_wst_rebuild(vs, p, fs, f0, 0.0f, (float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f));
    for (k = 0u; k < FL_WST_PARTIALS; k++) vs->amp[k] = vs->amp_tgt[k];
    vs->param_hash = 0xFFFFFFFFu;
}

static inline void fl_wst_render_f32(
    fl_wst_voice_t *vs,
    const fl_orig_voice_in_t *in,
    float a0,
    float a1,
    float pitch_mul,
    float cut_mod,
    float shp_mod,
    float mw01,
    float at01,
    float *out_l,
    float *out_r,
    uint32_t n)
{
    if (!vs || !vs->active || !in || !out_l || !out_r || n == 0u) return;
    if (a0 <= 1e-6f && a1 <= 1e-6f && !in->gate) return;

    float fs = in->sample_rate > 1000.0f ? in->sample_rate : 44100.0f;
    float spread = (float)flm_clampi(in->p[7], 0, 127) * (1.0f / 127.0f);
    float da = (a1 - a0) / (float)n;
    float gain_cur = a0 * vs->vel_g;
    float gain_step = da * vs->vel_g;

    uint32_t a_idx = (uint32_t)flm_clampi(in->p[0], 0, (int32_t)(FL_WST_ARCH_N - 1u));
    uint32_t b_idx = (uint32_t)flm_clampi(in->p[1], 0, (int32_t)(FL_WST_ARCH_N - 1u));
    float base_morph = (float)flm_clampi(in->p[2], 0, 127) * (1.0f / 127.0f);
    float sweep_hz = 0.25f + 0.55f * (float)flm_clampi(in->p[5], 0, 127) * (1.0f / 127.0f);
    vs->sc_env += sweep_hz * (float)n * (1.0f / fs);
    if (vs->sc_env >= 1.0f) vs->sc_env -= 1.0f;
    float lfo_m = 0.5f - 0.5f * flm_cosf(FLM_TAU * vs->sc_env);
    float auto_depth = (a_idx != b_idx) ? 0.65f : 0.20f;
    float morph_eff = flm_clampf(base_morph * (1.0f - auto_depth) + lfo_m * auto_depth + shp_mod + mw01 + at01, 0.0f, 1.0f);
    float tilt_eff  = flm_clampf((float)flm_clampi(in->p[4], 0, 127) * (1.0f / 127.0f) + cut_mod, 0.05f, 1.0f);
    uint32_t m_q = (uint32_t)(morph_eff * 63.0f);
    uint32_t t_q = (uint32_t)(tilt_eff * 31.0f);
    uint32_t phash = ((a_idx | (b_idx << 3) | ((m_q & 63u) << 6) |
                      ((uint32_t)(in->p[3] & 127) << 12) | ((t_q & 31u) << 19)) ^
                      ((uint32_t)(in->p[5] & 127) * 2654435761u) ^
                      ((uint32_t)(in->p[6] & 127) * 40503u));
    if (phash != vs->param_hash) {
        fl_wst_rebuild(vs, in->p, fs, vs->f0, morph_eff, tilt_eff);
        vs->param_hash = phash;
    }
    float air_w = ((a_idx == 7u) ? (1.0f - morph_eff) : 0.0f) + ((b_idx == 7u) ? morph_eff : 0.0f);
    air_w = flm_clampf(air_w, 0.0f, 1.0f) * 0.065f;

    fl_f32x4_t vpm = fl_vsplat4(flm_clampf(pitch_mul, 0.25f, 4.0f));
    fl_f32x4_t vpan_l = fl_vloadu4((const float[4]){0.5f + 0.44f * spread, 0.5f - 0.44f * spread, 0.5f + 0.30f * spread, 0.5f - 0.30f * spread});
    fl_f32x4_t vpan_r = fl_vloadu4((const float[4]){0.5f - 0.44f * spread, 0.5f + 0.44f * spread, 0.5f - 0.30f * spread, 0.5f + 0.30f * spread});
    fl_f32x4_t vslew = fl_vsplat4(0.012f);

    float dclx = vs->dc_lx, dcly = vs->dc_ly, dcrx = vs->dc_rx, dcry = vs->dc_ry;
    uint32_t i, k;
    for (i = 0u; i < n; i++) {
        fl_f32x4_t acc_l = fl_vsplat4(0.0f);
        fl_f32x4_t acc_r = fl_vsplat4(0.0f);
        for (k = 0u; k < FL_WST_PARTIALS; k += 4u) {
            fl_f32x4_t vph  = fl_vloadu4(&vs->ph[k]);
            fl_f32x4_t vinc = fl_vmul4(fl_vloadu4(&vs->inc[k]), vpm);
            fl_f32x4_t vamp = fl_vloadu4(&vs->amp[k]);
            fl_f32x4_t vtgt = fl_vloadu4(&vs->amp_tgt[k]);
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
            vs->air_rng = vs->air_rng * 1664525u + 1013904223u;
            float wn = ((float)(int32_t)(vs->air_rng >> 16) - 32768.0f) * (1.0f / 32768.0f);
            vs->air_lp1 += 0.16f * (wn - vs->air_lp1);
            vs->air_lp2 += 0.035f * (vs->air_lp1 - vs->air_lp2);
            float bp = vs->air_lp1 - vs->air_lp2;
            air_l = bp * air_w * (0.7f + 0.3f * spread);
            air_r = bp * air_w * (0.7f - 0.3f * spread);
        }
        float sl = flm_tanhf((fl_vhsum4(acc_l) + air_l) * 1.18f) * 0.84f;
        float sr = flm_tanhf((fl_vhsum4(acc_r) + air_r) * 1.18f) * 0.84f;
        float yl = sl - dclx + 0.996f * dcly; dclx = sl; dcly = yl;
        float yr = sr - dcrx + 0.996f * dcry; dcrx = sr; dcry = yr;
        out_l[i] += yl * gain_cur;
        out_r[i] += yr * gain_cur;
        gain_cur += gain_step;
    }
    vs->dc_lx = flm_flush(dclx);
    vs->dc_ly = flm_flush(dcly);
    vs->dc_rx = flm_flush(dcrx);
    vs->dc_ry = flm_flush(dcry);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_WASSERSTEIN_KERNEL_H */
