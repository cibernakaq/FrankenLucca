/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 * Thin adapter delegating pure C11 Ambisonics FOA/HOA2 & VBAP math to
 * firmware/src/fl_orig/fx/ambi_vbap_kernel.h. */
#ifndef UNLEASHED_UL_AMBI_VBAP_H
#define UNLEASHED_UL_AMBI_VBAP_H

#include "../fl_orig/fx/ambi_vbap_kernel.h"

typedef fl_foa_t         ul_foa_t;
typedef fl_hoa2_t        ul_hoa2_t;
typedef fl_magls_state_t ul_magls_state_t;

static inline ul_foa_t ul_foa_encode(float mono, float az_rad, float el_rad)
{
    return fl_foa_encode(mono, az_rad, el_rad);
}

static inline ul_hoa2_t ul_hoa2_encode(float mono, float az_rad, float el_rad)
{
    return fl_hoa2_encode(mono, az_rad, el_rad);
}

static inline void ul_foa_decode_magls_stereo_sr(const ul_foa_t *f, ul_magls_state_t *st,
                                                 float fs, float *out_l, float *out_r)
{
    fl_foa_decode_magls_stereo_sr(f, st, fs, out_l, out_r);
}

static inline void ul_foa_decode_magls_stereo(const ul_foa_t *f, ul_magls_state_t *st,
                                              float *out_l, float *out_r)
{
    fl_foa_decode_magls_stereo(f, st, out_l, out_r);
}

static inline int ul_vbap_2d(float px, float py,
                             float l1x, float l1y, float l2x, float l2y,
                             float *g1_out, float *g2_out)
{
    return fl_vbap_2d(px, py, l1x, l1y, l2x, l2y, g1_out, g2_out);
}

static inline int ul_vbap_3d(const float p[3],
                             const float l1[3], const float l2[3], const float l3[3],
                             float g_out[3])
{
    return fl_vbap_3d(p, l1, l2, l3, g_out);
}

static inline void ul_foa_encode_block(const float *mono, uint32_t n, float az_rad, float el_rad,
                                       float *w, float *y, float *z, float *x)
{
    fl_foa_encode_block(mono, n, az_rad, el_rad, w, y, z, x);
}

#define UL_FOA_BUS_MAX 32u
#define UL_HOA2_CH     9u
typedef struct {
    uint8_t mode;
    uint8_t az_q7;
    uint8_t el_q7;
    uint8_t rsv;
    ul_magls_state_t magls;
} ul_spatial_cfg_t;

static ul_spatial_cfg_t ul_spatial_cfg[8];
static float ul_foa_bus[4][UL_FOA_BUS_MAX];
static float ul_foa_trk_bus[8][4][UL_FOA_BUS_MAX];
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
    for (uint32_t ch = 0u; ch < 4u; ch++) {
        for (uint32_t s = 0u; s < UL_FOA_BUS_MAX; s++) ul_foa_bus[ch][s] = 0.0f;
    }
    for (uint32_t ti = 0u; ti < 8u; ti++) {
        for (uint32_t ch = 0u; ch < 4u; ch++) {
            for (uint32_t s = 0u; s < UL_FOA_BUS_MAX; s++) ul_foa_trk_bus[ti][ch][s] = 0.0f;
        }
    }
    for (uint32_t ch = 0u; ch < UL_HOA2_CH; ch++) {
        for (uint32_t s = 0u; s < UL_FOA_BUS_MAX; s++) ul_hoa2_bus[ch][s] = 0.0f;
    }
}

#endif /* UNLEASHED_UL_AMBI_VBAP_H */
