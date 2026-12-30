/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #83 WAVELET: Dyadic Wavelet Packet Synthesizer.
 * Zero globals, zero mutable statics, zero heap, zero dependency on core.h / dsp_float.h / ul_dsp_compat.h. */
#ifndef FL_ORIG_WAVELET_KERNEL_H
#define FL_ORIG_WAVELET_KERNEL_H

#include "../fl_orig_dsp.h"
#include "../fl_orig_wdf.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_WV_MOTHER_N 6u
#define FL_WV_BANDS    5u

enum {
    FL_WV_HAAR = 0,
    FL_WV_DB4,
    FL_WV_SYM4,
    FL_WV_MORLET,
    FL_WV_MEXHAT,
    FL_WV_MEYER
};

/* 256-entry (+1 guard) L1-hot immutable LUTs for Morlet Gaussian window & Mexican Hat Ricker wavelet */
static const float FL_WV_MORLET_WIN[257] = {
    3.01973834e-02f, 3.18879806e-02f, 3.36588420e-02f, 3.55128702e-02f, 3.74530186e-02f, 3.94822894e-02f, 4.16037309e-02f, 4.38204345e-02f,
    4.61355316e-02f, 4.85521905e-02f, 5.10736125e-02f, 5.37030282e-02f, 5.64436932e-02f, 5.92988839e-02f, 6.22718926e-02f, 6.53660227e-02f,
    6.85845835e-02f, 7.19308844e-02f, 7.54082294e-02f, 7.90199110e-02f, 8.27692040e-02f, 8.66593586e-02f, 9.06935938e-02f, 9.48750903e-02f,
    9.92069829e-02f, 1.03692353e-01f, 1.08334222e-01f, 1.13135541e-01f, 1.18099184e-01f, 1.23227938e-01f, 1.28524499e-01f, 1.33991455e-01f,
    1.39631286e-01f, 1.45446349e-01f, 1.51438869e-01f, 1.57610933e-01f, 1.63964479e-01f, 1.70501284e-01f, 1.77222960e-01f, 1.84130938e-01f,
    1.91226465e-01f, 1.98510588e-01f, 2.05984150e-01f, 2.13647779e-01f, 2.21501876e-01f, 2.29546611e-01f, 2.37781911e-01f, 2.46207449e-01f,
    2.54822641e-01f, 2.63626636e-01f, 2.72618304e-01f, 2.81796234e-01f, 2.91158724e-01f, 3.00703774e-01f, 3.10429081e-01f, 3.20332033e-01f,
    3.30409701e-01f, 3.40658837e-01f, 3.51075868e-01f, 3.61656893e-01f, 3.72397678e-01f, 3.83293656e-01f, 3.94339923e-01f, 4.05531238e-01f,
    4.16862020e-01f, 4.28326350e-01f, 4.39917974e-01f, 4.51630299e-01f, 4.63456398e-01f, 4.75389017e-01f, 4.87420573e-01f, 4.99543159e-01f,
    5.11748557e-01f, 5.24028233e-01f, 5.36373354e-01f, 5.48774791e-01f, 5.61223129e-01f, 5.73708676e-01f, 5.86221475e-01f, 5.98751314e-01f,
    6.11287739e-01f, 6.23820064e-01f, 6.36337391e-01f, 6.48828617e-01f, 6.61282453e-01f, 6.73687441e-01f, 6.86031966e-01f, 6.98304279e-01f,
    7.10492509e-01f, 7.22584685e-01f, 7.34568755e-01f, 7.46432602e-01f, 7.58164068e-01f, 7.69750970e-01f, 7.81181125e-01f, 7.92442368e-01f,
    8.03522574e-01f, 8.14409679e-01f, 8.25091704e-01f, 8.35556773e-01f, 8.45793137e-01f, 8.55789195e-01f, 8.65533517e-01f, 8.75014865e-01f,
    8.84222214e-01f, 8.93144773e-01f, 9.01772007e-01f, 9.10093658e-01f, 9.18099764e-01f, 9.25780679e-01f, 9.33127093e-01f, 9.40130052e-01f,
    9.46780971e-01f, 9.53071659e-01f, 9.58994329e-01f, 9.64541621e-01f, 9.69706608e-01f, 9.74482821e-01f, 9.78864253e-01f, 9.82845378e-01f,
    9.86421161e-01f, 9.89587065e-01f, 9.92339066e-01f, 9.94673659e-01f, 9.96587866e-01f, 9.98079240e-01f, 9.99145873e-01f, 9.99786400e-01f,
    1.00000000e+00f, 9.99786400e-01f, 9.99145873e-01f, 9.98079240e-01f, 9.96587866e-01f, 9.94673659e-01f, 9.92339066e-01f, 9.89587065e-01f,
    9.86421161e-01f, 9.82845378e-01f, 9.78864253e-01f, 9.74482821e-01f, 9.69706608e-01f, 9.64541621e-01f, 9.58994329e-01f, 9.53071659e-01f,
    9.46780971e-01f, 9.40130052e-01f, 9.33127093e-01f, 9.25780679e-01f, 9.18099764e-01f, 9.10093658e-01f, 9.01772007e-01f, 8.93144773e-01f,
    8.84222214e-01f, 8.75014865e-01f, 8.65533517e-01f, 8.55789195e-01f, 8.45793137e-01f, 8.35556773e-01f, 8.25091704e-01f, 8.14409679e-01f,
    8.03522574e-01f, 7.92442368e-01f, 7.81181125e-01f, 7.69750970e-01f, 7.58164068e-01f, 7.46432602e-01f, 7.34568755e-01f, 7.22584685e-01f,
    7.10492509e-01f, 6.98304279e-01f, 6.86031966e-01f, 6.73687441e-01f, 6.61282453e-01f, 6.48828617e-01f, 6.36337391e-01f, 6.23820064e-01f,
    6.11287739e-01f, 5.98751314e-01f, 5.86221475e-01f, 5.73708676e-01f, 5.61223129e-01f, 5.48774791e-01f, 5.36373354e-01f, 5.24028233e-01f,
    5.11748557e-01f, 4.99543159e-01f, 4.87420573e-01f, 4.75389017e-01f, 4.63456398e-01f, 4.51630299e-01f, 4.39917974e-01f, 4.28326350e-01f,
    4.16862020e-01f, 4.05531238e-01f, 3.94339923e-01f, 3.83293656e-01f, 3.72397678e-01f, 3.61656893e-01f, 3.51075868e-01f, 3.40658837e-01f,
    3.30409701e-01f, 3.20332033e-01f, 3.10429081e-01f, 3.00703774e-01f, 2.91158724e-01f, 2.81796234e-01f, 2.72618304e-01f, 2.63626636e-01f,
    2.54822641e-01f, 2.46207449e-01f, 2.37781911e-01f, 2.29546611e-01f, 2.21501876e-01f, 2.13647779e-01f, 2.05984150e-01f, 1.98510588e-01f,
    1.91226465e-01f, 1.84130938e-01f, 1.77222960e-01f, 1.70501284e-01f, 1.63964479e-01f, 1.57610933e-01f, 1.51438869e-01f, 1.45446349e-01f,
    1.39631286e-01f, 1.33991455e-01f, 1.28524499e-01f, 1.23227938e-01f, 1.18099184e-01f, 1.13135541e-01f, 1.08334222e-01f, 1.03692353e-01f,
    9.92069829e-02f, 9.48750903e-02f, 9.06935938e-02f, 8.66593586e-02f, 8.27692040e-02f, 7.90199110e-02f, 7.54082294e-02f, 7.19308844e-02f,
    6.85845835e-02f, 6.53660227e-02f, 6.22718926e-02f, 5.92988839e-02f, 5.64436932e-02f, 5.37030282e-02f, 5.10736125e-02f, 4.85521905e-02f,
    4.61355316e-02f, 4.38204345e-02f, 4.16037309e-02f, 3.94822894e-02f, 3.74530186e-02f, 3.55128702e-02f, 3.36588420e-02f, 3.18879806e-02f,
    3.01973834e-02f
};

static const float FL_WV_MEXHAT_RAW[257] = {
    -6.33000633e-02f, -6.65436082e-02f, -6.99603206e-02f, -7.35557459e-02f, -7.73352987e-02f, -8.13042298e-02f, -8.54675914e-02f, -8.98302002e-02f,
    -9.43965988e-02f, -9.91710147e-02f, -1.04157318e-01f, -1.09358977e-01f, -1.14779012e-01f, -1.20419950e-01f, -1.26283772e-01f, -1.32371867e-01f,
    -1.38684977e-01f, -1.45223149e-01f, -1.51985678e-01f, -1.58971057e-01f, -1.66176925e-01f, -1.73600007e-01f, -1.81236071e-01f, -1.89079865e-01f,
    -1.97125075e-01f, -2.05364271e-01f, -2.13788858e-01f, -2.22389032e-01f, -2.31153737e-01f, -2.40070622e-01f, -2.49126006e-01f, -2.58304842e-01f,
    -2.67590689e-01f, -2.76965689e-01f, -2.86410544e-01f, -2.95904501e-01f, -3.05425349e-01f, -3.14949410e-01f, -3.24451547e-01f, -3.33905174e-01f,
    -3.43282278e-01f, -3.52553442e-01f, -3.61687879e-01f, -3.70653480e-01f, -3.79416861e-01f, -3.87943427e-01f, -3.96197439e-01f, -4.04142096e-01f,
    -4.11739618e-01f, -4.18951351e-01f, -4.25737866e-01f, -4.32059081e-01f, -4.37874382e-01f, -4.43142761e-01f, -4.47822954e-01f, -4.51873597e-01f,
    -4.55253381e-01f, -4.57921222e-01f, -4.59836430e-01f, -4.60958895e-01f, -4.61249268e-01f, -4.60669153e-01f, -4.59181303e-01f, -4.56749820e-01f,
    -4.53340350e-01f, -4.48920294e-01f, -4.43459006e-01f, -4.36927996e-01f, -4.29301136e-01f, -4.20554851e-01f, -4.10668322e-01f, -3.99623670e-01f,
    -3.87406145e-01f, -3.74004296e-01f, -3.59410145e-01f, -3.43619343e-01f, -3.26631313e-01f, -3.08449392e-01f, -2.89080949e-01f, -2.68537491e-01f,
    -2.46834756e-01f, -2.23992792e-01f, -2.00036009e-01f, -1.74993223e-01f, -1.48897677e-01f, -1.21787040e-01f, -9.37033885e-02f, -6.46931703e-02f,
    -3.48071391e-02f, -4.10027494e-03f, 2.73683205e-02f, 5.95355489e-02f, 9.23344621e-02f, 1.25694430e-01f, 1.59541331e-01f, 1.93797759e-01f,
    2.28383253e-01f, 2.63214547e-01f, 2.98205835e-01f, 3.33269056e-01f, 3.68314190e-01f, 4.03249576e-01f, 4.37982238e-01f, 4.72418224e-01f,
    5.06462958e-01f, 5.40021599e-01f, 5.72999404e-01f, 6.05302102e-01f, 6.36836266e-01f, 6.67509694e-01f, 6.97231778e-01f, 7.25913884e-01f,
    7.53469714e-01f, 7.79815676e-01f, 8.04871232e-01f, 8.28559247e-01f, 8.50806316e-01f, 8.71543088e-01f, 8.90704564e-01f, 9.08230385e-01f,
    9.24065095e-01f, 9.38158389e-01f, 9.50465336e-01f, 9.60946579e-01f, 9.69568512e-01f, 9.76303430e-01f, 9.81129656e-01f, 9.84031633e-01f,
    9.85000000e-01f, 9.84031633e-01f, 9.81129656e-01f, 9.76303430e-01f, 9.69568512e-01f, 9.60946579e-01f, 9.50465336e-01f, 9.38158389e-01f,
    9.24065095e-01f, 9.08230385e-01f, 8.90704564e-01f, 8.71543088e-01f, 8.50806316e-01f, 8.28559247e-01f, 8.04871232e-01f, 7.79815676e-01f,
    7.53469714e-01f, 7.25913884e-01f, 6.97231778e-01f, 6.67509694e-01f, 6.36836266e-01f, 6.05302102e-01f, 5.72999404e-01f, 5.40021599e-01f,
    5.06462958e-01f, 4.72418224e-01f, 4.37982238e-01f, 4.03249576e-01f, 3.68314190e-01f, 3.33269056e-01f, 2.98205835e-01f, 2.63214547e-01f,
    2.28383253e-01f, 1.93797759e-01f, 1.59541331e-01f, 1.25694430e-01f, 9.23344621e-02f, 5.95355489e-02f, 2.73683205e-02f, -4.10027494e-03f,
    -3.48071391e-02f, -6.46931703e-02f, -9.37033885e-02f, -1.21787040e-01f, -1.48897677e-01f, -1.74993223e-01f, -2.00036009e-01f, -2.23992792e-01f,
    -2.46834756e-01f, -2.68537491e-01f, -2.89080949e-01f, -3.08449392e-01f, -3.26631313e-01f, -3.43619343e-01f, -3.59410145e-01f, -3.74004296e-01f,
    -3.87406145e-01f, -3.99623670e-01f, -4.10668322e-01f, -4.20554851e-01f, -4.29301136e-01f, -4.36927996e-01f, -4.43459006e-01f, -4.48920294e-01f,
    -4.53340350e-01f, -4.56749820e-01f, -4.59181303e-01f, -4.60669153e-01f, -4.61249268e-01f, -4.60958895e-01f, -4.59836430e-01f, -4.57921222e-01f,
    -4.55253381e-01f, -4.51873597e-01f, -4.47822954e-01f, -4.43142761e-01f, -4.37874382e-01f, -4.32059081e-01f, -4.25737866e-01f, -4.18951351e-01f,
    -4.11739618e-01f, -4.04142096e-01f, -3.96197439e-01f, -3.87943427e-01f, -3.79416861e-01f, -3.70653480e-01f, -3.61687879e-01f, -3.52553442e-01f,
    -3.43282278e-01f, -3.33905174e-01f, -3.24451547e-01f, -3.14949410e-01f, -3.05425349e-01f, -2.95904501e-01f, -2.86410544e-01f, -2.76965689e-01f,
    -2.67590689e-01f, -2.58304842e-01f, -2.49126006e-01f, -2.40070622e-01f, -2.31153737e-01f, -2.22389032e-01f, -2.13788858e-01f, -2.05364271e-01f,
    -1.97125075e-01f, -1.89079865e-01f, -1.81236071e-01f, -1.73600007e-01f, -1.66176925e-01f, -1.58971057e-01f, -1.51985678e-01f, -1.45223149e-01f,
    -1.38684977e-01f, -1.32371867e-01f, -1.26283772e-01f, -1.20419950e-01f, -1.14779012e-01f, -1.09358977e-01f, -1.04157318e-01f, -9.91710147e-02f,
    -9.43965988e-02f, -8.98302002e-02f, -8.54675914e-02f, -8.13042298e-02f, -7.73352987e-02f, -7.35557459e-02f, -6.99603206e-02f, -6.65436082e-02f,
    -6.33000633e-02f
};

typedef struct {
    float           ph[6];         /* [0]=a5 fundamental, [1..5]=d5..d1 dyadic scales */
    float           env_d[FL_WV_BANDS];
    float           tr_ping;
    float           vel01;
    fl_tpt_smooth_t sm_tilt;
    fl_tpt_smooth_t sm_detail;
    fl_tpt_smooth_t sm_thresh;
    fl_tpt_smooth_t sm_morph;
    float           dc_xl;
    float           dc_yl;
    float           dc_xr;
    float           dc_yr;
#if !defined(__PI32V2__)
    flm_hiir_2x_t   hiir_l;
    flm_hiir_2x_t   hiir_r;
    flm_adaa2_t     adaa2_l;
    flm_adaa2_t     adaa2_r;
#else
    float           adaa1_lx1, adaa1_lF1;
    float           adaa1_rx1, adaa1_rF1;
#endif
    uint8_t         inited;
    uint8_t         rsv[3];
} fl_wavelet_vst_t;

static inline float fl_wv_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) {
        return 0.0f;
    }
    return flm_flush(x);
}

static inline float fl_wv_wrap01(float x)
{
    x -= flm_floorf(x);
    if (x < 0.0f) {
        x += 1.0f;
    }
    if (x >= 1.0f) {
        x -= 1.0f;
    }
    return x;
}

/* Bandlimited PolyBLEP square for Haar mother wavelet */
static inline float fl_wv_polyblep_haar(float ph, float dt)
{
    float y = (ph < 0.5f) ? 1.0f : -1.0f;
    if (dt > 1e-6f && dt < 0.48f) {
        if (ph < dt) {
            float t = ph / dt;
            y += t + t - t * t - 1.0f;
        } else if (ph > 1.0f - dt) {
            float t = (ph - 1.0f) / dt;
            y += t * t + t + t + 1.0f;
        }
        {
            float p2 = fl_wv_wrap01(ph + 0.5f);
            if (p2 < dt) {
                float t = p2 / dt;
                y -= t + t - t * t - 1.0f;
            } else if (p2 > 1.0f - dt) {
                float t = (p2 - 1.0f) / dt;
                y -= t * t + t + t + 1.0f;
            }
        }
    }
    return y * 0.72f;
}

/* Nyquist taper factor for k-th harmonic of a wavelet atom at normalized frequency dt */
static inline float fl_wv_nyq_w(float k_dt)
{
    if (k_dt >= 0.47f) {
        return 0.0f;
    }
    if (k_dt <= 0.34f) {
        return 1.0f;
    }
    return (0.47f - k_dt) * (1.0f / 0.13f);
}

static inline float fl_wv_lut_lerp(const float tbl[257], float ph)
{
    float p = fl_wv_wrap01(ph) * 256.0f;
    uint32_t idx = ((uint32_t)p) & 255u;
    float fr = p - (float)idx;
    return tbl[idx] + fr * (tbl[idx + 1u] - tbl[idx]);
}

/* Fast mother wavelet evaluator using precomputed Nyquist weights, LUTs & Chebyshev trig identities */
static inline float fl_wv_eval_mother_fast(uint32_t m, float ph, float dt,
                                           float nyq1, float g2, float g3, float g4, float mx_blend)
{
    if (nyq1 <= 0.0f) {
        return 0.0f;
    }

    switch (m) {
    case FL_WV_HAAR:
        return fl_wv_polyblep_haar(ph, dt) * nyq1;

    case FL_WV_DB4: {
        float s1 = flm_sin_turns(ph);
        float c1 = flm_sin_turns(ph + 0.25f);
        float s2 = 2.0f * s1 * c1;
        float c2 = 2.0f * c1 * c1 - 1.0f;
        float s3 = s1 * (3.0f - 4.0f * s1 * s1);
        float c3 = c1 * (4.0f * c1 * c1 - 3.0f);
        float s4 = 2.0f * s2 * c2;
        float c4 = 2.0f * c2 * c2 - 1.0f;
        float h2 = s2 * 0.8443279f + c2 * 0.5358268f;
        float h3 = s3 * 0.3681246f + c3 * 0.9297765f;
        float h4 = s4 * (-0.1873813f) + c4 * 0.9822873f;
        return (0.72f * s1 + 0.44f * g2 * h2 + 0.25f * g3 * h3 + 0.13f * g4 * h4) * 0.90f * nyq1;
    }

    case FL_WV_SYM4: {
        float c1 = flm_sin_turns(ph + 0.25f);
        float c1_2 = c1 * c1;
        float c2 = 2.0f * c1_2 - 1.0f;
        float c3 = c1 * (4.0f * c1_2 - 3.0f);
        float c4 = 2.0f * c2 * c2 - 1.0f;
        return (0.76f * c1 - 0.36f * g2 * c2 + 0.19f * g3 * c3 - 0.08f * g4 * c4) * 0.92f * nyq1;
    }

    case FL_WV_MORLET: {
        float win = fl_wv_lut_lerp(FL_WV_MORLET_WIN, ph);
        float c1 = flm_sin_turns(ph + 0.25f);
        float c1_2 = c1 * c1;
        float c2 = 2.0f * c1_2 - 1.0f;
        float c3 = c1 * (4.0f * c1_2 - 3.0f);
        float carrier = (1.0f - 0.55f * g3) * c1
                      + (0.45f * g2 * (1.0f - 0.5f * g3)) * c2
                      + (0.78f * g3) * c3;
        return (win * carrier - 0.08f * (1.0f - 0.6f * g3)) * 1.18f * nyq1;
    }

    case FL_WV_MEXHAT: {
        float raw = fl_wv_lut_lerp(FL_WV_MEXHAT_RAW, ph);
        float s1 = flm_sin_turns(ph + 0.25f);
        return (raw * mx_blend - s1 * (1.0f - mx_blend) * 0.80f) * 1.05f * nyq1;
    }

    default: /* FL_WV_MEYER */ {
        float s1 = flm_sin_turns(ph);
        float c1 = flm_sin_turns(ph + 0.25f);
        float s2 = 2.0f * s1 * c1;
        float s3 = s1 * (3.0f - 4.0f * s1 * s1);
        return (0.68f * s1 + 0.46f * g2 * s2 - 0.22f * g3 * s3) * 0.96f * nyq1;
    }
    }
}

static inline void fl_wavelet_note_on(fl_wavelet_vst_t *vs, const int16_t p[8],
                                      uint32_t voice_idx, uint8_t vel)
{
    float vel01 = flm_clampf((float)vel * (1.0f / 127.0f), 0.10f, 1.0f);
    uint32_t k;

    if (!vs->inited) {
        memset(vs, 0, sizeof(*vs));
        vs->inited = 1u;
#if !defined(__PI32V2__)
        flm_hiir_2x_init(&vs->hiir_l);
        flm_hiir_2x_init(&vs->hiir_r);
        flm_adaa2_init(&vs->adaa2_l);
        flm_adaa2_init(&vs->adaa2_r);
#endif
        fl_tpt_smooth_snap(&vs->sm_tilt,   (float)flm_clampi(p[1], -64, 63) * (1.0f / 63.0f));
        fl_tpt_smooth_snap(&vs->sm_detail, (float)flm_clampi(p[2], 0, 127)  * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&vs->sm_thresh, (float)flm_clampi(p[3], 0, 127)  * (1.0f / 127.0f));
        fl_tpt_smooth_snap(&vs->sm_morph,  (float)flm_clampi(p[4], 0, 127)  * (1.0f / 127.0f));
    }

    {
        float p0 = fl_wv_wrap01((float)(voice_idx & 7u) * 0.125f);
        vs->ph[0] = p0;
        for (k = 1u; k <= FL_WV_BANDS; k++) {
            vs->ph[k] = fl_wv_wrap01(p0 * (float)(1u << k) + (float)k * 0.07f);
        }
    }

    for (k = 0u; k < FL_WV_BANDS; k++) {
        vs->env_d[k] = 0.65f + 0.35f * vel01;
    }
    vs->tr_ping = 0.55f + 0.45f * vel01;
    vs->vel01 = vel01;
}

static inline void fl_wavelet_render_f32(
    fl_wavelet_vst_t *vs, const int16_t p[8], float fs, uint32_t voice_idx,
    float dt_1x_in, float cut_mod, float shape_mod, float dec_01, uint8_t is_mono,
    uint32_t n_act, float amp0, float amp1, float voice_fs_scale,
    float *out_l, float *out_r, uint32_t n)
{
    if (!vs || !out_l || !out_r || n == 0u) {
        return;
    }

    fl_audio_ftz_state_t ftz = fl_audio_ftz_enter();
    float inv_fs = 1.0f / fs;

    uint32_t m0 = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_WV_MOTHER_N - 1);
    uint32_t m1 = (m0 + 1u) % FL_WV_MOTHER_N;

    float tilt_tgt   = flm_clampf((float)flm_clampi(p[1], -64, 63) * (1.0f / 63.0f) + cut_mod, -1.0f, 1.0f);
    float detail_tgt = flm_clampf((float)flm_clampi(p[2], 0, 127)  * (1.0f / 127.0f) + shape_mod * 0.5f, 0.0f, 1.0f);
    float thresh_tgt = flm_clampf((float)flm_clampi(p[3], 0, 127)  * (1.0f / 127.0f), 0.0f, 1.0f);
    float morph_tgt  = flm_clampf((float)flm_clampi(p[4], 0, 127)  * (1.0f / 127.0f) + shape_mod * 0.5f, 0.0f, 1.0f);
    float trans_01   = flm_clampf((float)flm_clampi(p[5], 0, 127)  * (1.0f / 127.0f), 0.0f, 1.0f);
    float poct_bi    = flm_clampf((float)flm_clampi(p[6], -64, 63) * (1.0f / 63.0f), -1.0f, 1.0f);
    float stereo01   = flm_clampf((float)flm_clampi(p[7], 0, 127)  * (1.0f / 127.0f), 0.0f, 1.0f);

    float dt_1x = flm_clampf(dt_1x_in, 1e-5f, 0.42f);
    float dt_os = 0.5f * dt_1x;
    float f0_hz = dt_1x * fs;
    float detail_oct_mul = flm_exp2f(poct_bi * 1.0f);

    float poly_comp = (n_act > 1u) ? flm_rsqrtf(1.0f + 0.85f * (float)(n_act - 1u)) : 1.0f;
    float vel_gain  = 0.28f + 0.72f * vs->vel01;
    float d_amp = (amp1 - amp0) / (float)n;
    float vfs_scale = voice_fs_scale * 0.48f * poly_comp * vel_gain;

    if (is_mono || f0_hz < 80.0f) {
        stereo01 *= 0.15f;
    }

    float tau_base = 0.06f + 0.75f * dec_01 * dec_01 + 0.25f * (1.0f - trans_01);
    FL_ALIGN16 float band_dec4[8] = {0};
    FL_ALIGN16 float nyq_k_blk[8] = {0};
    FL_ALIGN16 float dt_k_os_blk[8] = {0};
    FL_ALIGN16 float base_oct_blk[8] = {0};
    FL_ALIGN16 float env_d[8] = {0};
    float nyq1_b[FL_WV_BANDS], g2_b[FL_WV_BANDS], g3_b[FL_WV_BANDS], g4_b[FL_WV_BANDS], mx_blend_b[FL_WV_BANDS];
    uint32_t k;
    for (k = 0u; k < FL_WV_BANDS; k++) {
        float tau_k = tau_base * flm_exp2f(-0.48f * (float)k);
        if (tau_k < 0.012f) {
            tau_k = 0.012f;
        }
        float bd1 = flm_expf(-inv_fs / tau_k);
        float bd2 = bd1 * bd1;
        band_dec4[k] = bd2 * bd2;
        float dt_k_1x = dt_1x * (float)(2u << k) * detail_oct_mul;
        nyq_k_blk[k] = (dt_k_1x >= 0.47f) ? 0.0f :
                       (dt_k_1x > 0.34f ? (0.47f - dt_k_1x) * (1.0f / 0.13f) : 1.0f);
        float dko = dt_os * (float)(2u << k) * detail_oct_mul;
        dt_k_os_blk[k] = dko;
        nyq1_b[k] = fl_wv_nyq_w(dko);
        g2_b[k] = fl_wv_nyq_w(2.0f * dko);
        g3_b[k] = fl_wv_nyq_w(3.0f * dko);
        g4_b[k] = fl_wv_nyq_w(4.0f * dko);
        mx_blend_b[k] = fl_wv_nyq_w(2.5f * dko);
        base_oct_blk[k] = 0.65f / (1.0f + 0.45f * (float)k);
        env_d[k] = vs->env_d[k];
    }
    const fl_f32x4_t v_band_dec4 = fl_vload4(band_dec4);
    const fl_f32x4_t v_nyq_k     = fl_vload4(nyq_k_blk);
    const fl_f32x4_t v_base_oct  = fl_vload4(base_oct_blk);
    const fl_f32x4_t v_km14      = { -1.4f * 0.52f, -0.4f * 0.52f, 0.6f * 0.52f, 1.6f * 0.52f };
    const fl_f32x4_t v_alt_sgn   = { 1.0f, -1.0f, 1.0f, -1.0f };
    fl_f32x4_t v_env_d = fl_vload4(env_d);

    float tr_dec1 = flm_expf(-inv_fs / (0.008f + 0.025f * (1.0f - trans_01)));
    float tr_dec4 = tr_dec1 * tr_dec1;
    tr_dec4 *= tr_dec4;
    float g_sm4 = fl_tpt_smooth_G(90.0f, fs * 0.25f);

    float ph[6];
    for (k = 0u; k < 6u; k++) {
        ph[k] = vs->ph[k];
    }
    float tr_ping = vs->tr_ping;
    float dc_xl = vs->dc_xl, dc_yl = vs->dc_yl;
    float dc_xr = vs->dc_xr, dc_yr = vs->dc_yr;
    float pan_sgn = (voice_idx & 1u) ? 1.0f : -1.0f;
    float side_w = stereo01 * 0.55f;
    float side_norm = (stereo01 > 0.002f) ? flm_rsqrtf(1.0f + side_w * side_w * 0.65f) : 1.0f;
    float side_w_pan = side_w * pan_sgn;
    float tf_base = 1.0f - 0.72f * trans_01;
    float tf_tr0  = 0.72f * trans_01;

    float morph_cur = vs->sm_morph.y;
    float w_a5 = 0.56f, band_norm = 1.0f, lam = 0.0f, lam_comp = 1.0f, tr_boost = 1.0f;
    fl_f32x4_t v_wk = fl_vsplat4(0.0f);
    FL_ALIGN16 float w_d[8] = {0};
    uint32_t i;

    for (i = 0u; i < n; i++) {
        if ((i & 3u) == 0u) {
            float tilt_cur   = flm_clampf(fl_tpt_smooth_step(&vs->sm_tilt,   tilt_tgt,   g_sm4), -1.0f, 1.0f);
            float detail_cur = flm_clampf(fl_tpt_smooth_step(&vs->sm_detail, detail_tgt, g_sm4),  0.0f, 1.0f);
            float thresh_cur = flm_clampf(fl_tpt_smooth_step(&vs->sm_thresh, thresh_tgt, g_sm4),  0.0f, 1.0f);
            morph_cur        = flm_clampf(fl_tpt_smooth_step(&vs->sm_morph,  morph_tgt,  g_sm4),  0.0f, 1.0f);

            v_env_d = fl_vmul4(v_env_d, v_band_dec4);
            env_d[4] *= band_dec4[4];
            tr_ping *= tr_dec4;

            w_a5 = 0.56f + 0.24f * flm_maxf(0.0f, -tilt_cur) + 0.16f * (1.0f - detail_cur);
            fl_f32x4_t v_tilt_w = fl_vexp2_4(fl_vmul4(fl_vsplat4(tilt_cur), v_km14));
            fl_f32x4_t v_tf_env = fl_vfma4(fl_vsplat4(tf_tr0 + 0.35f * tr_ping), v_env_d, fl_vsplat4(tf_base));
            v_wk = fl_vmul4(fl_vmul4(fl_vmul4(fl_vsplat4(detail_cur), v_base_oct), v_tilt_w),
                            fl_vmul4(v_tf_env, v_nyq_k));
            fl_vstore4(w_d, v_wk);
            float w_sq = w_a5 * w_a5 + fl_vhsum4(fl_vmul4(v_wk, v_wk));
            {
                float tilt_w4 = flm_exp2f(tilt_cur * (4.0f - 1.4f) * 0.52f);
                float tf_env4 = tf_base + (tf_tr0 + 0.35f * tr_ping) * env_d[4];
                float wk4 = detail_cur * base_oct_blk[4] * tilt_w4 * tf_env4 * nyq_k_blk[4];
                w_d[4] = wk4;
                w_sq += wk4 * wk4;
            }
            band_norm = flm_rsqrtf(w_sq + 0.12f) * 0.96f;
            lam = thresh_cur * thresh_cur * 0.52f;
            lam_comp = 1.0f / (1.0f - 0.55f * thresh_cur);
            tr_boost = 1.0f + 0.35f * trans_01 * tr_ping;
        }

        float os_l[2], os_r[2];
        uint32_t s;
        for (s = 0u; s < 2u; s++) {
            ph[0] = fl_wv_wrap01(ph[0] + dt_os);
            float a5_sig = flm_sin_turns(ph[0]);
            if (poct_bi < -0.15f) {
                float sub_w = (-poct_bi - 0.15f) * 0.40f;
                a5_sig = a5_sig * (1.0f - 0.3f * sub_w) + sub_w * flm_sin_turns(ph[0] * 0.5f);
            }

            float sum_mid = a5_sig * w_a5;
            float sum_side = 0.0f;

            if (morph_cur <= 0.002f) {
                FL_ALIGN16 float psi_b[4] = {0};
                for (k = 0u; k < 4u; k++) {
                    float dt_k_os = dt_k_os_blk[k];
                    if (w_d[k] <= 1e-4f || dt_k_os >= 0.46f) {
                        continue;
                    }
                    ph[1u + k] = fl_wv_wrap01(ph[1u + k] + dt_k_os);
                    psi_b[k] = fl_wv_eval_mother_fast(m0, ph[1u + k], dt_k_os,
                                                      nyq1_b[k], g2_b[k], g3_b[k], g4_b[k], mx_blend_b[k]);
                }
                fl_f32x4_t v_psi = fl_vload4(psi_b);
                if (lam > 1e-4f) {
                    fl_f32x4_t v_lam = fl_vsplat4(lam);
                    fl_f32x4_t v_ap = fl_vabs4(v_psi);
                    fl_f32x4_t v_sgn = fl_vselect_gt4(v_psi, fl_vsplat4(0.0f), fl_vsplat4(1.0f), fl_vsplat4(-1.0f));
                    fl_f32x4_t v_sh = fl_vmul4(fl_vmul4(v_sgn, fl_vsub4(v_ap, v_lam)), fl_vsplat4(lam_comp));
                    v_psi = fl_vselect_gt4(v_ap, v_lam, v_sh, fl_vsplat4(0.0f));
                }
                fl_f32x4_t v_dj = fl_vmul4(v_psi, v_wk);
                sum_mid += fl_vhsum4(v_dj);
                sum_side += fl_vhsum4(fl_vmul4(v_dj, v_alt_sgn)) * side_w_pan;

                if (w_d[4] > 1e-4f && dt_k_os_blk[4] < 0.46f) {
                    ph[5] = fl_wv_wrap01(ph[5] + dt_k_os_blk[4]);
                    float psi = fl_wv_eval_mother_fast(m0, ph[5], dt_k_os_blk[4],
                                                       nyq1_b[4], g2_b[4], g3_b[4], g4_b[4], mx_blend_b[4]);
                    if (lam > 1e-4f) {
                        float ap = flm_fabsf(psi);
                        psi = (ap > lam) ? ((psi > 0.0f ? 1.0f : -1.0f) * (ap - lam) * lam_comp) : 0.0f;
                    }
                    float dj4 = psi * w_d[4];
                    sum_mid += dj4;
                    sum_side += dj4 * side_w_pan;
                }
            } else {
                float pm_coup = 0.0f;
                float m_coup_g = morph_cur * 0.14f;
                for (k = 0u; k < FL_WV_BANDS; k++) {
                    float dt_k_os = dt_k_os_blk[k];
                    if (w_d[k] <= 1e-4f || dt_k_os >= 0.46f) {
                        continue;
                    }
                    ph[1u + k] = fl_wv_wrap01(ph[1u + k] + dt_k_os);

                    float ph_mod = fl_wv_wrap01(ph[1u + k] + pm_coup * m_coup_g);
                    float psi;
                    if (m0 == FL_WV_MORLET && m1 == FL_WV_MEXHAT) {
                        float c1 = flm_sin_turns(ph_mod + 0.25f);
                        float c1_2 = c1 * c1;
                        float c2 = 2.0f * c1_2 - 1.0f;
                        float c3 = c1 * (4.0f * c1_2 - 3.0f);
                        float win = fl_wv_lut_lerp(FL_WV_MORLET_WIN, ph_mod);
                        float raw = fl_wv_lut_lerp(FL_WV_MEXHAT_RAW, ph_mod);
                        float carrier = (1.0f - 0.55f * g3_b[k]) * c1
                                      + (0.45f * g2_b[k] * (1.0f - 0.5f * g3_b[k])) * c2
                                      + (0.78f * g3_b[k]) * c3;
                        float psi0 = (win * carrier - 0.08f * (1.0f - 0.6f * g3_b[k])) * 1.18f * nyq1_b[k];
                        float psi1 = (raw * mx_blend_b[k] - c1 * (1.0f - mx_blend_b[k]) * 0.80f) * 1.05f * nyq1_b[k];
                        psi = psi0 + morph_cur * (psi1 - psi0);
                    } else {
                        float psi0 = fl_wv_eval_mother_fast(m0, ph_mod, dt_k_os,
                                                            nyq1_b[k], g2_b[k], g3_b[k], g4_b[k], mx_blend_b[k]);
                        float psi1 = fl_wv_eval_mother_fast(m1, ph_mod, dt_k_os,
                                                            nyq1_b[k], g2_b[k], g3_b[k], g4_b[k], mx_blend_b[k]);
                        psi = psi0 + morph_cur * (psi1 - psi0);
                    }
                    pm_coup = psi;

                    if (lam > 1e-4f) {
                        float ap = flm_fabsf(psi);
                        psi = (ap > lam) ? ((psi > 0.0f ? 1.0f : -1.0f) * (ap - lam) * lam_comp) : 0.0f;
                    }

                    float dj = psi * w_d[k];
                    sum_mid += dj;
                    sum_side += ((k & 1u) ? -dj : dj) * side_w_pan;
                }
            }

            float l_s = (sum_mid + sum_side) * band_norm * side_norm;
            float r_s = (sum_mid - sum_side) * band_norm * side_norm;
            os_l[s] = l_s * tr_boost;
            os_r[s] = r_s * tr_boost;
        }

#if !defined(__PI32V2__)
        float y_l_raw = flm_hiir_2x_down(&vs->hiir_l, os_l[0], os_l[1]);
        float y_r_raw = (stereo01 > 0.002f) ? flm_hiir_2x_down(&vs->hiir_r, os_r[0], os_r[1]) : y_l_raw;
        float y_l_sat = flm_softclip_adaa2(y_l_raw * 1.15f, &vs->adaa2_l);
        float y_r_sat = (stereo01 > 0.002f) ? flm_softclip_adaa2(y_r_raw * 1.15f, &vs->adaa2_r) : y_l_sat;
#else
        float y_l_raw = 0.5f * (os_l[0] + os_l[1]);
        float y_r_raw = (stereo01 > 0.002f) ? 0.5f * (os_r[0] + os_r[1]) : y_l_raw;
        float y_l_sat = flm_tanh_adaa1(y_l_raw * 1.15f, &vs->adaa1_lx1, &vs->adaa1_lF1);
        float y_r_sat = (stereo01 > 0.002f) ? flm_tanh_adaa1(y_r_raw * 1.15f, &vs->adaa1_rx1, &vs->adaa1_rF1) : y_l_sat;
#endif

        /* 18 Hz DC blocker */
        float dc_l = y_l_sat - dc_xl + 0.9965f * dc_yl;
        dc_xl = y_l_sat;
        dc_yl = dc_l;

        float dc_r = y_r_sat - dc_xr + 0.9965f * dc_yr;
        dc_xr = y_r_sat;
        dc_yr = dc_r;

        float out_lf = flm_tanhf(dc_l * 1.08f) * 0.90f;
        float out_rf = (stereo01 > 0.002f) ? (flm_tanhf(dc_r * 1.08f) * 0.90f) : out_lf;

        float amp_cur = amp0 + d_amp * (float)i;
        float g_voice = amp_cur * vfs_scale;

        out_l[i] += out_lf * g_voice;
        out_r[i] += out_rf * g_voice;
    }

    fl_vstore4(env_d, v_env_d);
    for (k = 0u; k < 6u; k++) {
        vs->ph[k] = ph[k];
    }
    for (k = 0u; k < FL_WV_BANDS; k++) {
        vs->env_d[k] = fl_wv_flushf(env_d[k]);
    }
    vs->tr_ping = fl_wv_flushf(tr_ping);
    vs->dc_xl = fl_wv_flushf(dc_xl);
    vs->dc_yl = fl_wv_flushf(dc_yl);
    vs->dc_xr = fl_wv_flushf(dc_xr);
    vs->dc_yr = fl_wv_flushf(dc_yr);
    fl_audio_ftz_leave(ftz);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_WAVELET_KERNEL_H */
