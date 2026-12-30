/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 Ambisonics FOA/HOA2 (ACN/SN3D + MagLS Binaural Decode) & 2D/3D VBAP (Pulkki 1997).
 * Zero globals, zero heap, zero Felucca core dependency. */
#ifndef FL_ORIG_AMBI_VBAP_KERNEL_H
#define FL_ORIG_AMBI_VBAP_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float w, y, z, x; /* ACN 0=W, 1=Y, 2=Z, 3=X (SN3D normalized) */
} fl_foa_t;

typedef struct {
    float ch[9]; /* ACN 0..8: W,Y,Z,X,V,T,R,S,U */
} fl_hoa2_t;

typedef struct {
    float    itd_buf[2][64];
    uint32_t wpos;
    float    lp_l, lp_r;
} fl_magls_state_t;

static inline fl_foa_t fl_foa_encode(float mono, float az_rad, float el_rad)
{
    float ce = flm_cosf(el_rad);
    float se = flm_sinf(el_rad);
    float ca = flm_cosf(az_rad);
    float sa = flm_sinf(az_rad);
    fl_foa_t f;
    f.w = mono;
    f.y = mono * (sa * ce);
    f.z = mono * se;
    f.x = mono * (ca * ce);
    return f;
}

static inline fl_hoa2_t fl_hoa2_encode(float mono, float az_rad, float el_rad)
{
    float ce = flm_cosf(el_rad);
    float se = flm_sinf(el_rad);
    float ca = flm_cosf(az_rad);
    float sa = flm_sinf(az_rad);
    float ce2 = ce * ce;
    const float kS3 = 1.73205081f;
    const float kS3_2 = 0.86602540f;
    fl_hoa2_t h;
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

static inline void fl_foa_decode_magls_stereo_sr(const fl_foa_t *f, fl_magls_state_t *st,
                                                 float fs, float *out_l, float *out_r)
{
    float lf_l = 0.5f * (f->w + 0.7071068f * f->y + 0.30f * f->x + 0.15f * f->z);
    float lf_r = 0.5f * (f->w - 0.7071068f * f->y + 0.30f * f->x + 0.15f * f->z);
    float sr = fs > 8000.0f ? fs : 44100.0f;
    float alpha = 1.0f - flm_expf(-2.0f * FLM_PI * 1500.0f / sr);
    st->lp_l += alpha * (lf_l - st->lp_l);
    st->lp_r += alpha * (lf_r - st->lp_r);
    float hf_l = lf_l - st->lp_l;
    float hf_r = lf_r - st->lp_r;
    float mag_l = st->lp_l + 1.28f * hf_l;
    float mag_r = st->lp_r + 1.28f * hf_r;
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

static inline void fl_foa_decode_magls_stereo(const fl_foa_t *f, fl_magls_state_t *st,
                                              float *out_l, float *out_r)
{
    fl_foa_decode_magls_stereo_sr(f, st, 44100.0f, out_l, out_r);
}

static inline int fl_vbap_2d(float px, float py,
                             float l1x, float l1y, float l2x, float l2y,
                             float *g1_out, float *g2_out)
{
    float det = l1x * l2y - l1y * l2x;
    if (flm_fabsf(det) < 1e-6f) {
        *g1_out = 0.7071068f;
        *g2_out = 0.7071068f;
        return 0;
    }
    float inv_d = 1.0f / det;
    float g1 = (l2y * px - l2x * py) * inv_d;
    float g2 = (-l1y * px + l1x * py) * inv_d;
    if (g1 < 0.0f) g1 = 0.0f;
    if (g2 < 0.0f) g2 = 0.0f;
    float nrm = flm_sqrtf(g1 * g1 + g2 * g2);
    if (nrm < 1e-6f) {
        *g1_out = 0.0f;
        *g2_out = 0.0f;
        return 0;
    }
    *g1_out = g1 / nrm;
    *g2_out = g2 / nrm;
    return 1;
}

static inline int fl_vbap_3d(const float p[3],
                             const float l1[3], const float l2[3], const float l3[3],
                             float g_out[3])
{
    float c1x = l2[1] * l3[2] - l2[2] * l3[1];
    float c1y = l2[2] * l3[0] - l2[0] * l3[2];
    float c1z = l2[0] * l3[1] - l2[1] * l3[0];
    float det = l1[0] * c1x + l1[1] * c1y + l1[2] * c1z;
    if (flm_fabsf(det) < 1e-6f) {
        g_out[0] = 0.0f;
        g_out[1] = 0.0f;
        g_out[2] = 0.0f;
        return 0;
    }
    float inv = 1.0f / det;
    float c2x = l3[1] * l1[2] - l3[2] * l1[1];
    float c2y = l3[2] * l1[0] - l3[0] * l1[2];
    float c2z = l3[0] * l1[1] - l3[1] * l1[0];
    float c3x = l1[1] * l2[2] - l1[2] * l2[1];
    float c3y = l1[2] * l2[0] - l1[0] * l2[2];
    float c3z = l1[0] * l2[1] - l1[1] * l2[0];
    float g1 = (p[0] * c1x + p[1] * c1y + p[2] * c1z) * inv;
    float g2 = (p[0] * c2x + p[1] * c2y + p[2] * c2z) * inv;
    float g3 = (p[0] * c3x + p[1] * c3y + p[2] * c3z) * inv;
    int inside = (g1 >= -1e-4f && g2 >= -1e-4f && g3 >= -1e-4f);
    if (g1 < 0.0f) g1 = 0.0f;
    if (g2 < 0.0f) g2 = 0.0f;
    if (g3 < 0.0f) g3 = 0.0f;
    float nrm = flm_sqrtf(g1 * g1 + g2 * g2 + g3 * g3);
    if (nrm < 1e-6f) {
        g_out[0] = 0.0f;
        g_out[1] = 0.0f;
        g_out[2] = 0.0f;
        return 0;
    }
    g_out[0] = g1 / nrm;
    g_out[1] = g2 / nrm;
    g_out[2] = g3 / nrm;
    return inside;
}

static inline void fl_foa_encode_block(const float *mono, uint32_t n, float az_rad, float el_rad,
                                       float *w, float *y, float *z, float *x)
{
    for (uint32_t i = 0u; i < n; i++) {
        fl_foa_t f = fl_foa_encode(mono[i], az_rad, el_rad);
        w[i] = f.w;
        y[i] = f.y;
        z[i] = f.z;
        x[i] = f.x;
    }
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_AMBI_VBAP_KERNEL_H */
