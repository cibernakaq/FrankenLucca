/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #90 ADDITIVE-64 64-partial SIMD harmonic synthesizer.
 * Zero globals, zero heap, zero dependency on core.h / dsp_float.h / ul_dsp_compat.h. */
#ifndef FL_ORIG_ADDITIVE64_KERNEL_H
#define FL_ORIG_ADDITIVE64_KERNEL_H

#include "../fl_orig_dsp.h"
#include "add512_neon_kernel.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_ADD64_PARTIALS 64u

typedef struct {
    float ph[FL_ADD64_PARTIALS];
    float inc[FL_ADD64_PARTIALS];
    float amp[FL_ADD64_PARTIALS];
    float dec[FL_ADD64_PARTIALS];
    float dec_env[FL_ADD64_PARTIALS];
    float env_a;
    float vel_g;
    float f0;
    float dc_lx, dc_ly, dc_rx, dc_ry;
    uint32_t age;
    uint32_t param_hash;
    uint8_t note;
    uint8_t active;
} fl_add64_voice_t;

static inline float fl_add64_absf(float x) { return x < 0.0f ? -x : x; }

static inline void fl_add64_build_partials(fl_add64_voice_t *vs, const int16_t p[8],
                                           float fs, float f0, uint8_t seth_on, float period_exp)
{
    uint32_t shape   = (uint32_t)flm_clampi(p[0], 0, 7);
    float tilt01     = (float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f);
    float oddev01    = (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f);
    float stretch01  = (float)flm_clampi(p[3], 0, 127) * (1.0f / 127.0f);
    float comb01     = (float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f);
    float warp01     = (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f);
    float decay01    = (float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f);

    float inv_fs = 1.0f / fs;
    float nyq = fs * 0.44f;
    float slope = 0.55f + (1.0f - tilt01) * 1.45f;
    float st_b = stretch01 * stretch01 * 0.025f;
    float warp_exp = (warp01 >= 0.5f)
        ? (1.0f + (warp01 - 0.5f) * 2.0f * 1.00f)
        : (0.55f + warp01 * 2.0f * 0.45f);
    float sum_a = 0.0f;

    static const float BELL_RATIOS[12] = { 0.500f, 1.000f, 1.189f, 1.500f, 2.000f, 2.514f, 3.000f, 3.742f, 4.205f, 5.146f, 6.082f, 7.210f };
    static const float METL_RATIOS[12] = { 1.000f, 1.593f, 2.136f, 2.295f, 2.653f, 2.756f, 3.155f, 3.647f, 5.404f, 6.512f, 8.933f, 11.41f };
    static const float PRSM_RATIOS[12] = { 1.000f, 1.618f, 2.618f, 3.236f, 4.236f, 5.236f, 6.854f, 8.090f, 9.708f, 11.09f, 13.71f, 16.18f };
    static const float DMASK[12]       = { 1.0f, 0.85f, 0.6f, 0.9f, 0.15f, 0.55f, 0.1f, 0.7f, 0.08f, 0.2f, 0.06f, 0.4f };

    for (uint32_t k = 0u; k < FL_ADD64_PARTIALS; k++) {
        float h = (float)(k + 1u);
        float h_phys = h;
        if (shape == 3u) {
            float pr = (k < 12u) ? BELL_RATIOS[k] : (0.5f + 0.58f * h);
            h_phys = h + stretch01 * (pr - h);
        } else if (shape == 6u) {
            float pr = (k < 12u) ? METL_RATIOS[k] : (h * (1.0f + 0.045f * stretch01 * h));
            h_phys = h + stretch01 * (pr - h);
        } else if (shape == 7u) {
            float h_pair = (float)((k >> 1) + 1u);
            float ombak = (k & 1u) ? (1.0f + 0.012f * stretch01) : (1.0f - 0.008f * stretch01);
            h_phys = h_pair * ombak;
        } else if (shape == 5u) {
            float pr = (k < 12u) ? PRSM_RATIOS[k] : (h * 1.12f);
            h_phys = h + 0.65f * stretch01 * (pr - h);
        }
        float exp_tot = (seth_on ? period_exp : 1.0f) * warp_exp;
        float h_base = (k > 0u) ? flm_exp2f(flm_log2f(h_phys > 0.25f ? h_phys : 0.25f) * exp_tot) : h_phys;
        float h_eff = h_base * flm_exp2f(0.5f * flm_log2f(1.0f + st_b * h * h));
        float fk = f0 * (h_eff > 0.25f ? h_eff : 0.25f);
        if (fk >= nyq) {
            vs->inc[k] = 0.0f;
            vs->amp[k] = 0.0f;
            vs->dec[k] = 0.999f;
            continue;
        }
        vs->inc[k] = fk * inv_fs;

        float a = flm_exp2f(-slope * flm_log2f(h));
        switch (shape) {
        case 0u: break;
        case 1u: a *= (k & 1u) ? 0.12f : 1.15f; break;
        case 2u: a = (k < 12u) ? DMASK[k] : a * 0.18f; break;
        case 3u: a *= (0.45f + 0.55f * fl_add64_absf(flm_sin_turns(h * 0.37f))); break;
        case 4u: {
            float d1 = (fk - 620.0f) * (1.0f / 220.0f);
            float d2 = (fk - 1250.0f) * (1.0f / 320.0f);
            float d3 = (fk - 2650.0f) * (1.0f / 500.0f);
            a *= (0.12f + flm_exp2f(-d1 * d1) + 0.75f * flm_exp2f(-d2 * d2) + 0.45f * flm_exp2f(-d3 * d3));
            break;
        }
        case 5u: a *= 0.3f + 0.7f * fl_add64_absf(flm_sin_turns(h * 0.21f + 0.12f)); break;
        case 6u: a *= (k < 2u ? 0.85f : (0.25f + 0.85f * fl_add64_absf(flm_sin_turns(h * 0.618f)))); break;
        case 7u: a *= ((k == 0u || k == 2u || k == 4u || k == 7u || k == 11u || k == 16u || k == 23u) ? 1.0f : 0.14f); break;
        default: break;
        }

        float odd_g = (k & 1u) ? (oddev01 * 1.6f) : ((1.0f - oddev01) * 1.6f);
        a *= 0.25f + 0.75f * flm_clampf(odd_g, 0.0f, 1.5f);

        if (comb01 > 0.02f) {
            float cfreq = 0.08f + comb01 * 0.45f;
            float cw = 0.5f + 0.5f * flm_sin_turns(h * cfreq);
            a *= (1.0f - comb01 * 0.80f) + comb01 * 0.95f * cw;
        }

        if (fk > nyq * 0.78f)
            a *= flm_clampf((nyq - fk) / (nyq * 0.22f), 0.0f, 1.0f);

        vs->amp[k] = a;
        sum_a += a;

        float d_rate = (0.000004f + decay01 * 0.000055f) * (1.0f + 0.06f * h);
        vs->dec[k] = flm_clampf(1.0f - d_rate, 0.995f, 0.99999f);
    }

    float norm = (sum_a > 0.05f) ? (1.22f / flm_sqrtf(sum_a)) : 0.55f;
    for (uint32_t k = 0u; k < FL_ADD64_PARTIALS; k++)
        vs->amp[k] *= norm;
}

static inline uint32_t fl_add64_param_hash(const int16_t p[8], uint8_t seth_on, uint32_t scale_tag)
{
    return (((uint32_t)(p[0] & 0x7F)) | ((uint32_t)(p[1] & 0x7F) << 7) |
            ((uint32_t)(p[2] & 0x7F) << 14) | ((uint32_t)(p[4] & 0x7F) << 21)) ^
           ((uint32_t)(p[3] & 0x7F) * 2654435761u) ^ ((uint32_t)(p[5] & 0x7F) * 40503u) ^
           ((uint32_t)(p[6] & 0x7F) * 12289u) ^
           ((uint32_t)seth_on * 0x9E3779B9u) ^
           (scale_tag * 65537u);
}

static inline void fl_add64_note_on(fl_add64_voice_t *vs, const int16_t p[8], float fs,
                                    uint8_t note, uint8_t vel, uint8_t seth_on, float period_exp)
{
    float f0 = 440.0f * flm_exp2f(((float)note - 69.0f) * (1.0f / 12.0f));
    vs->f0 = f0;
    vs->note = note;
    vs->vel_g = 0.28f + 0.72f * ((float)(vel ? vel : 100u) * (1.0f / 127.0f));
    vs->env_a = 1.0f;
    vs->age = 0u;
    vs->dc_lx = vs->dc_ly = vs->dc_rx = vs->dc_ry = 0.0f;
    vs->param_hash = 0xFFFFFFFFu;
    vs->active = 1u;
    for (uint32_t k = 0u; k < FL_ADD64_PARTIALS; k++) {
        vs->ph[k] = (float)((k * 37u + (uint32_t)note * 13u) & 255u) * (1.0f / 256.0f);
        vs->dec_env[k] = 1.0f;
    }
    fl_add64_build_partials(vs, p, fs, f0, seth_on, period_exp);
    vs->param_hash = (((uint32_t)(p[0] & 0x7F)) | ((uint32_t)(p[1] & 0x7F) << 7) |
                      ((uint32_t)(p[2] & 0x7F) << 14) | ((uint32_t)(p[4] & 0x7F) << 21)) ^
                     ((uint32_t)(p[3] & 0x7F) * 2654435761u) ^ ((uint32_t)(p[5] & 0x7F) * 40503u) ^
                     ((uint32_t)(p[6] & 0x7F) * 12289u);
}

static inline void fl_add64_render_f32(fl_add64_voice_t *vs, const fl_orig_voice_in_t *in,
                                       float a0, float a1, float pitch_mul,
                                       uint8_t seth_on, float period_exp, uint32_t scale_tag,
                                       float *out_l, float *out_r, uint32_t n)
{
    if (!vs || !vs->active || !out_l || !out_r || n == 0u) return;
    if (a0 <= 1e-6f && a1 <= 1e-6f && !in->gate) return;

    float spread = (float)flm_clampi(in->p[7], 0, 127) * (1.0f / 127.0f);
    float da = (a1 - a0) / (float)n;
    float gain_cur = a0 * vs->vel_g;
    float gain_step = da * vs->vel_g;
    float pm = flm_clampf(pitch_mul, 0.25f, 4.0f);
    uint32_t phash = fl_add64_param_hash(in->p, seth_on, scale_tag);

    fl_f32x4_t vpm = fl_vsplat4(pm);
    const float pan_l_arr[4] = { 0.5f + 0.45f * spread, 0.5f - 0.45f * spread, 0.5f + 0.35f * spread, 0.5f - 0.35f * spread };
    const float pan_r_arr[4] = { 0.5f - 0.45f * spread, 0.5f + 0.45f * spread, 0.5f - 0.35f * spread, 0.5f + 0.35f * spread };
    fl_f32x4_t vpan_l = fl_vloadu4(pan_l_arr);
    fl_f32x4_t vpan_r = fl_vloadu4(pan_r_arr);

    if (phash != vs->param_hash && vs->f0 > 1.0f) {
        float prev_amp[FL_ADD64_PARTIALS];
        for (uint32_t kk = 0u; kk < FL_ADD64_PARTIALS; kk++) prev_amp[kk] = vs->amp[kk];
        fl_add64_build_partials(vs, in->p, in->sample_rate, vs->f0, seth_on, period_exp);
        for (uint32_t kk = 0u; kk < FL_ADD64_PARTIALS; kk++)
            vs->amp[kk] = prev_amp[kk] + 0.35f * (vs->amp[kk] - prev_amp[kk]);
        vs->param_hash = phash;
    }

    float dclx = vs->dc_lx, dcly = vs->dc_ly, dcrx = vs->dc_rx, dcry = vs->dc_ry;
    for (uint32_t i = 0u; i < n; i++) {
        fl_f32x4_t acc_l = fl_vsplat4(0.0f);
        fl_f32x4_t acc_r = fl_vsplat4(0.0f);
        for (uint32_t k = 0u; k < FL_ADD64_PARTIALS; k += 4u) {
            fl_f32x4_t vph  = fl_vloadu4(&vs->ph[k]);
            fl_f32x4_t vinc = fl_vmul4(fl_vloadu4(&vs->inc[k]), vpm);
            fl_f32x4_t vamp = fl_vloadu4(&vs->amp[k]);
            fl_f32x4_t venv = fl_vloadu4(&vs->dec_env[k]);
            fl_f32x4_t vdec = fl_vloadu4(&vs->dec[k]);

            vph = fl_vwrap01_4(fl_vadd4(vph, vinc));
            fl_f32x4_t s = fl_vmul4(fl_vsin_turns4(vph), fl_vmul4(vamp, venv));
            acc_l = fl_vfma4(s, vpan_l, acc_l);
            acc_r = fl_vfma4(s, vpan_r, acc_r);
            venv = fl_vmul4(venv, vdec);

            fl_vstoreu4(&vs->ph[k], vph);
            fl_vstoreu4(&vs->dec_env[k], venv);
        }
        float sl = flm_tanhf(fl_vhsum4(acc_l) * 1.25f) * 0.85f;
        float sr = flm_tanhf(fl_vhsum4(acc_r) * 1.25f) * 0.85f;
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

#endif /* FL_ORIG_ADDITIVE64_KERNEL_H */
