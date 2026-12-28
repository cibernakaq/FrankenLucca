/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * P2 Ambisonics FOA (ACN/SN3D + MagLS Binaural Decode) & 2D/3D VBAP (Pulkki 1997).
 * Academic references (docs/ENGINE_ACADEMIC_REFERENCES.md):
 *   - Schorkhuber, Zaunschirm & Holdrich (2018), DAGA (MagLS binaural decoding)
 *   - Zotter & Frank (2019), Ambisonics (Springer, ACN/SN3D convention)
 *   - Pulkki (1997), JAES 45(6) (Vector Base Amplitude Panning)
 * Pure portable C11, zero heap, zero locks.
 */
#ifndef UNLEASHED_UL_AMBI_VBAP_H
#define UNLEASHED_UL_AMBI_VBAP_H

#include <math.h>
#include <stdint.h>

typedef struct {
    float w, y, z, x; /* ACN 0=W, 1=Y, 2=Z, 3=X (SN3D normalized) */
} ul_foa_t;

/* 2nd-Order Ambisonics (HOA2, 9-channel ACN/SN3D: W,Y,Z,X,V,T,R,S,U) */
typedef struct {
    float ch[9];
} ul_hoa2_t;

typedef struct {
    float    itd_buf[2][64]; /* short fractional ITD delay for LF binaural alignment */
    uint32_t wpos;
    float    lp_l, lp_r;     /* crossover LF/HF for MagLS magnitude-only HF branch */
} ul_magls_state_t;

/* Encode mono sample at azimuth (rad, 0=front, +left) & elevation (rad, +up) in ACN/SN3D. */
static inline ul_foa_t ul_foa_encode(float mono, float az_rad, float el_rad)
{
    float ce = cosf(el_rad);
    float se = sinf(el_rad);
    float ca = cosf(az_rad);
    float sa = sinf(az_rad);
    ul_foa_t f;
    f.w = mono;              /* Y_0^0 = 1 (SN3D) */
    f.y = mono * (sa * ce);  /* Y_1^-1 = sin(az) cos(el) */
    f.z = mono * se;         /* Y_1^0  = sin(el) */
    f.x = mono * (ca * ce);  /* Y_1^1  = cos(az) cos(el) */
    return f;
}

/* Encode mono sample into 2nd-Order Ambisonics (9ch ACN/SN3D).
 * Exact SN3D spherical harmonics (Zotter & Frank 2019, Ambisonics, Springer):
 *   ACN 0 (W): 1
 *   ACN 1 (Y): sin(az)*cos(el)
 *   ACN 2 (Z): sin(el)
 *   ACN 3 (X): cos(az)*cos(el)
 *   ACN 4 (V): sqrt(3)*sin(az)*cos(az)*cos^2(el)
 *   ACN 5 (T): sqrt(3)*sin(az)*sin(el)*cos(el)
 *   ACN 6 (R): 0.5*(3*sin^2(el) - 1)
 *   ACN 7 (S): sqrt(3)*cos(az)*sin(el)*cos(el)
 *   ACN 8 (U): (sqrt(3)/2)*(cos^2(az) - sin^2(az))*cos^2(el)
 * Satisfies exact SN3D energy identity: sum(ch[4..8]^2) == ch[0]^2 for every (az, el)! */
static inline ul_hoa2_t ul_hoa2_encode(float mono, float az_rad, float el_rad)
{
    float ce = cosf(el_rad);
    float se = sinf(el_rad);
    float ca = cosf(az_rad);
    float sa = sinf(az_rad);
    float ce2 = ce * ce;
    const float kS3 = 1.73205081f;
    const float kS3_2 = 0.86602540f;
    ul_hoa2_t h;
    h.ch[0] = mono;
    h.ch[1] = mono * (sa * ce);
    h.ch[2] = mono * se;
    h.ch[3] = mono * (ca * ce);
    h.ch[4] = mono * (kS3 * sa * ca * ce2);
    h.ch[5] = mono * (kS3 * sa * se * ce);
    h.ch[6] = mono * (0.5f * (3.0f * se * se - 1.0f));
    h.ch[7] = mono * (kS3 * ca * se * ce);
    h.ch[8] = mono * (kS3_2 * (ca * ca - sa * sa) * ce2);
    return h;
}

/* FOA -> MagLS-style binaural stereo decode (LF cardioid+ITD, HF diffuse-field energy preserving). */
static inline void ul_foa_decode_magls_stereo_sr(const ul_foa_t *f, ul_magls_state_t *st,
                                                 float fs, float *out_l, float *out_r)
{
    /* Virtual cardioid ears at +-90 deg (az = +pi/2, -pi/2) with elevation warmth */
    float lf_l = 0.5f * (f->w + 0.7071068f * f->y + 0.30f * f->x + 0.15f * f->z);
    float lf_r = 0.5f * (f->w - 0.7071068f * f->y + 0.30f * f->x + 0.15f * f->z);
    /* Sample-rate-invariant ~1.5 kHz 1-pole crossover */
    float sr = fs > 8000.0f ? fs : 44100.0f;
    float alpha = 1.0f - expf(-2.0f * 3.14159265f * 1500.0f / sr);
    st->lp_l += alpha * (lf_l - st->lp_l);
    st->lp_r += alpha * (lf_r - st->lp_r);
    float hf_l = lf_l - st->lp_l;
    float hf_r = lf_r - st->lp_r;
    /* HF magnitude-least-squares compensation (diffuse energy restoration) */
    float mag_l = st->lp_l + 1.28f * hf_l;
    float mag_r = st->lp_r + 1.28f * hf_r;
    /* Subtle ~0.18 ms interaural delay on cross-component for externalization */
    uint32_t d_s = (uint32_t)(0.000181f * sr);
    if (d_s < 1u) d_s = 1u;
    if (d_s > 60u) d_s = 60u;
    uint32_t wp = st->wpos & 63u;
    st->itd_buf[0][wp] = mag_l;
    st->itd_buf[1][wp] = mag_r;
    uint32_t rp = (wp - d_s) & 63u;
    *out_l = 0.90f * mag_l + 0.10f * st->itd_buf[1][rp];
    *out_r = 0.90f * mag_r + 0.10f * st->itd_buf[0][rp];
    st->wpos = wp + 1u;
}

static inline void ul_foa_decode_magls_stereo(const ul_foa_t *f, ul_magls_state_t *st,
                                              float *out_l, float *out_r)
{
    ul_foa_decode_magls_stereo_sr(f, st, 44100.0f, out_l, out_r);
}

/* 2D VBAP (Pulkki 1997): stereo/arbitrary pair (l1, l2) unit vectors -> equal-power (g1, g2). */
static inline int ul_vbap_2d(float px, float py,
                             float l1x, float l1y, float l2x, float l2y,
                             float *g1_out, float *g2_out)
{
    float det = l1x * l2y - l1y * l2x;
    if (fabsf(det) < 1e-6f) {
        *g1_out = *g2_out = 0.7071068f;
        return 0;
    }
    float inv_d = 1.0f / det;
    float g1 = (l2y * px - l2x * py) * inv_d;
    float g2 = (-l1y * px + l1x * py) * inv_d;
    if (g1 < 0.0f) g1 = 0.0f;
    if (g2 < 0.0f) g2 = 0.0f;
    float nrm = sqrtf(g1 * g1 + g2 * g2);
    if (nrm < 1e-6f) { *g1_out = *g2_out = 0.0f; return 0; }
    *g1_out = g1 / nrm;
    *g2_out = g2 / nrm;
    return 1;
}

/* 3D VBAP (Pulkki 1997): speaker triplet (l1, l2, l3) -> equal-power (g1, g2, g3). */
static inline int ul_vbap_3d(const float p[3],
                             const float l1[3], const float l2[3], const float l3[3],
                             float g_out[3])
{
    /* Determinant = l1 . (l2 x l3) */
    float c1x = l2[1]*l3[2] - l2[2]*l3[1];
    float c1y = l2[2]*l3[0] - l2[0]*l3[2];
    float c1z = l2[0]*l3[1] - l2[1]*l3[0];
    float det = l1[0]*c1x + l1[1]*c1y + l1[2]*c1z;
    if (fabsf(det) < 1e-6f) { g_out[0] = g_out[1] = g_out[2] = 0.0f; return 0; }
    float inv = 1.0f / det;
    float c2x = l3[1]*l1[2] - l3[2]*l1[1];
    float c2y = l3[2]*l1[0] - l3[0]*l1[2];
    float c2z = l3[0]*l1[1] - l3[1]*l1[0];
    float c3x = l1[1]*l2[2] - l1[2]*l2[1];
    float c3y = l1[2]*l2[0] - l1[0]*l2[2];
    float c3z = l1[0]*l2[1] - l1[1]*l2[0];
    float g1 = (p[0]*c1x + p[1]*c1y + p[2]*c1z) * inv;
    float g2 = (p[0]*c2x + p[1]*c2y + p[2]*c2z) * inv;
    float g3 = (p[0]*c3x + p[1]*c3y + p[2]*c3z) * inv;
    int inside = (g1 >= -1e-4f && g2 >= -1e-4f && g3 >= -1e-4f);
    if (g1 < 0.0f) g1 = 0.0f;
    if (g2 < 0.0f) g2 = 0.0f;
    if (g3 < 0.0f) g3 = 0.0f;
    float nrm = sqrtf(g1*g1 + g2*g2 + g3*g3);
    if (nrm < 1e-6f) { g_out[0] = g_out[1] = g_out[2] = 0.0f; return 0; }
    g_out[0] = g1 / nrm;
    g_out[1] = g2 / nrm;
    g_out[2] = g3 / nrm;
    return inside;
}

/* Convenience 4-ch FOA block encoder for DAW discrete output buses */
static inline void ul_foa_encode_block(const float *mono, uint32_t n, float az_rad, float el_rad,
                                       float *w, float *y, float *z, float *x)
{
    for (uint32_t i = 0u; i < n; i++) {
        ul_foa_t f = ul_foa_encode(mono[i], az_rad, el_rad);
        w[i] = f.w; y[i] = f.y; z[i] = f.z; x[i] = f.x;
    }
}

/* Per-track spatial output configuration & shared 4-ch FOA / 9-ch HOA2 buses (CTL <= 32). */
#define UL_FOA_BUS_MAX 32u
#define UL_HOA2_CH     9u
typedef struct {
    uint8_t mode;   /* 0 = STD, 1 = FOA_MAGLS, 2 = VBAP_2D, 3 = HOA2_MAGLS */
    uint8_t az_q7;  /* 0..127 -> -pi..+pi (64 = 0 front) */
    uint8_t el_q7;  /* 0..127 -> -pi/2..+pi/2 (64 = 0 horizon) */
    uint8_t rsv;
    ul_magls_state_t magls;
} ul_spatial_cfg_t;

static ul_spatial_cfg_t ul_spatial_cfg[8];
static float ul_foa_bus[4][UL_FOA_BUS_MAX];
static float ul_hoa2_bus[UL_HOA2_CH][UL_FOA_BUS_MAX];

static inline void ul_spatial_init(void)
{
    for (uint32_t i = 0u; i < 8u; i++) {
        ul_spatial_cfg[i].mode = 0u;
        ul_spatial_cfg[i].az_q7 = 64u;
        ul_spatial_cfg[i].el_q7 = 64u;
        ul_spatial_cfg[i].rsv = 0u;
        ul_spatial_cfg[i].magls.wpos = 0u;
        ul_spatial_cfg[i].magls.lp_l = 0.0f;
        ul_spatial_cfg[i].magls.lp_r = 0.0f;
        for (uint32_t s = 0u; s < 64u; s++) {
            ul_spatial_cfg[i].magls.itd_buf[0][s] = 0.0f;
            ul_spatial_cfg[i].magls.itd_buf[1][s] = 0.0f;
        }
    }
    for (uint32_t ch = 0u; ch < 4u; ch++)
        for (uint32_t s = 0u; s < UL_FOA_BUS_MAX; s++)
            ul_foa_bus[ch][s] = 0.0f;
    for (uint32_t ch = 0u; ch < UL_HOA2_CH; ch++)
        for (uint32_t s = 0u; s < UL_FOA_BUS_MAX; s++)
            ul_hoa2_bus[ch][s] = 0.0f;
}

#endif /* UNLEASHED_UL_AMBI_VBAP_H */
