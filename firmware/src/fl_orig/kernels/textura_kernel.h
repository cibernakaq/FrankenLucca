/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #73 TEXTURA
 * Procedural Biome, Nature, Foley & Harmonic Soundscape Synthesizer (8 biomes, 3 layers).
 * Zero dependency on core.h, dsp_float.h, or any GPL shell; zero static globals. */
#ifndef FL_ORIG_TEXTURA_KERNEL_H
#define FL_ORIG_TEXTURA_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_TX_EV_SLOTS 6u
#define FL_TX_MODES    6u

enum {
    FL_TX_BIOME_RAIN = 0,
    FL_TX_BIOME_STORM,
    FL_TX_BIOME_WIND,
    FL_TX_BIOME_FIRE,
    FL_TX_BIOME_STREAM,
    FL_TX_BIOME_OCEAN,
    FL_TX_BIOME_FOREST,
    FL_TX_BIOME_URBAN,
    FL_TX_BIOME_N
};

enum {
    FL_TX_EV_NONE = 0,
    FL_TX_EV_BUBBLE,
    FL_TX_EV_CRACKLE,
    FL_TX_EV_SNAP,
    FL_TX_EV_LEAF_TIN,
    FL_TX_EV_THUMP,
    FL_TX_EV_CHIME,
    FL_TX_EV_GUST,
    FL_TX_EV_FOAM,
    FL_TX_EV_HUM,
    FL_TX_EV_SHIMMER,
    FL_TX_EV_DROPLET
};

typedef struct {
    float    ph, inc, dinc, env, att, dec;
    float    bp_s1, bp_s2, pan_l, pan_r, amp;
    uint8_t  type;
    uint8_t  rsv[3];
} fl_tx_ev_t;

typedef struct {
    uint32_t         rng_l, rng_r;
    float            pk_l[3], pk_r[3];
    float            perlin_ph[3], perlin_g0[3], perlin_g1[3];
    float            perlin_r_ph[2], perlin_r_g0[2], perlin_r_g1[2];
    float            brown_l, brown_r;
    float            swell_ph, wind_ph;
    float            shear1_s1_l, shear1_s2_l, shear1_s1_r, shear1_s2_r;
    float            shear2_s1_l, shear2_s2_l, shear2_s1_r, shear2_s2_r;
    float            sub_lp_l, sub_lp_r;
    float            halo_ph[4];
    float            velvet_cnt, velvet_hold_l, velvet_hold_r;
    float            ev_timer;
    fl_tx_ev_t       ev[FL_TX_EV_SLOTS];
    float            mod_s1_l[FL_TX_MODES], mod_s2_l[FL_TX_MODES];
    float            mod_s1_r[FL_TX_MODES], mod_s2_r[FL_TX_MODES];
    flm_tpt_smooth_t sm_dens, sm_tone, sm_atmos, sm_bright, sm_reso, sm_motion, sm_spread;
    float            dc_x_l, dc_y_l, dc_x_r, dc_y_r;
    float            adaa_l_x1, adaa_l_F1, adaa_r_x1, adaa_r_F1;
    uint8_t          biome, inited, rsv[2];
} fl_tx_voice_t;

typedef struct {
    float bed_pink_w, bed_brown_w, bed_velvet_w;
    float shear1_hz, shear1_span, shear1_k;
    float shear2_hz, shear2_span, shear2_k;
    float gust_hz, swell_hz, swell_depth;
    float ev_base_hz, ev_gain, res_gain, norm_gain;
    float mode_hz[FL_TX_MODES];
} fl_tx_biome_cfg_t;

static const fl_tx_biome_cfg_t FL_TX_BIOMES[FL_TX_BIOME_N] = {
    { 0.74f, 0.30f, 0.08f,  360.0f, 460.0f, 1.15f, 1850.0f, 2200.0f, 1.25f, 0.28f, 0.14f, 0.24f, 28.0f, 1.15f, 0.85f, 1.48f, { 220.0f, 440.0f, 780.0f, 1320.0f, 2400.0f, 4100.0f } },
    { 0.62f, 0.56f, 0.06f,  190.0f, 340.0f, 0.90f, 1250.0f, 1900.0f, 0.85f, 0.44f, 0.19f, 0.44f, 22.0f, 1.15f, 0.82f, 0.98f, {  72.0f, 135.0f, 290.0f,  620.0f, 1480.0f, 3100.0f } },
    { 0.80f, 0.38f, 0.00f,  280.0f, 620.0f, 0.64f, 1100.0f, 2400.0f, 0.55f, 0.36f, 0.16f, 0.48f, 11.0f, 0.95f, 0.96f, 1.68f, { 165.0f, 310.0f, 560.0f,  980.0f, 1850.0f, 3400.0f } },
    { 0.58f, 0.52f, 0.26f,  210.0f, 260.0f, 1.10f, 1600.0f, 2100.0f, 0.95f, 0.65f, 0.32f, 0.34f, 30.0f, 1.25f, 0.76f, 1.18f, {  95.0f, 210.0f, 470.0f, 1150.0f, 2600.0f, 5200.0f } },
    { 0.62f, 0.28f, 0.32f,  460.0f, 540.0f, 0.92f, 2150.0f, 1800.0f, 0.90f, 0.52f, 0.26f, 0.24f, 34.0f, 1.25f, 0.92f, 1.50f, { 280.0f, 510.0f, 890.0f, 1450.0f, 2300.0f, 3800.0f } },
    { 0.64f, 0.62f, 0.00f,  145.0f, 420.0f, 0.95f, 1380.0f, 2600.0f, 1.05f, 0.22f, 0.13f, 0.52f, 15.0f, 0.95f, 0.80f, 1.02f, {  58.0f, 118.0f, 240.0f,  540.0f, 1280.0f, 2900.0f } },
    { 0.66f, 0.34f, 0.03f,  320.0f, 380.0f, 1.00f, 1700.0f, 1600.0f, 0.82f, 0.30f, 0.15f, 0.30f, 24.0f, 1.20f, 0.96f, 1.44f, { 261.6f, 392.0f, 523.3f,  659.3f,  784.0f, 1174.7f } },
    { 0.60f, 0.52f, 0.015f, 160.0f, 300.0f, 0.78f, 1950.0f, 2400.0f, 0.72f, 0.25f, 0.18f, 0.28f, 20.0f, 1.10f, 0.92f, 1.14f, {  64.0f, 128.0f, 320.0f,  960.0f, 2150.0f, 4800.0f } }
};

static const float FL_TX_PENTATONIC[8] = { 1.0f, 1.125f, 1.25f, 1.5f, 1.666667f, 2.0f, 2.5f, 3.0f };
static const float FL_TX_HARMONIC_RATIOS[FL_TX_MODES] = { 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 4.0f };

static inline float fl_tx_flushf(float x) { return (!(x >= -16.0f && x <= 16.0f)) ? 0.0f : flm_flush(x); }
static inline uint32_t fl_tx_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x54455854u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}
static inline float fl_tx_uni(uint32_t *s) { return (float)(fl_tx_rng(s) >> 8) * (1.0f / 16777216.0f); }
static inline float fl_tx_bipo(uint32_t *s) { return fl_tx_uni(s) * 2.0f - 1.0f; }
static inline float fl_tx_fade5(float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); }

static inline float fl_tx_perlin_step(float *ph, float *g0, float *g1, float inc, uint32_t *rng)
{
    float p = *ph + inc;
    while (p >= 1.0f) { p -= 1.0f; *g0 = *g1; *g1 = fl_tx_bipo(rng); }
    *ph = p;
    float u = fl_tx_fade5(p);
    float a = (*g0) * p;
    float b = (*g1) * (p - 1.0f);
    return (a + u * (b - a)) * 1.85f;
}

static inline void fl_tx_svf_coef(float fc_hz, float k, float inv_fs, float *a1, float *a2, float *a3)
{
    float fc = flm_clampf(fc_hz, 24.0f, 0.42f / inv_fs);
    float g = flm_tanf(FLM_PI * fc * inv_fs);
    float aa1 = 1.0f / (1.0f + g * (g + k));
    *a1 = aa1; *a2 = g * aa1; *a3 = g * (*a2);
}

static inline void fl_tx_svf_step(float x, float a1, float a2, float a3, float *s1, float *s2, float *lp, float *bp)
{
    float v3 = x - *s2;
    float v1 = a1 * (*s1) + a2 * v3;
    float v2 = (*s2) + a2 * (*s1) + a3 * v3;
    *s1 = flm_clampf(2.0f * v1 - (*s1), -12.0f, 12.0f);
    *s2 = flm_clampf(2.0f * v2 - (*s2), -12.0f, 12.0f);
    *bp = v1; *lp = v2;
}

static inline void fl_tx_spawn_event(fl_tx_voice_t *vs, uint32_t biome, float f0_hz, float tone_trk,
                                     float bright01, float spread01, float inv_fs)
{
    uint32_t i, slot = 0u;
    float min_env = 1e9f;
    int found_free = 0;
    for (i = 0u; i < FL_TX_EV_SLOTS; i++) {
        if (vs->ev[i].type == FL_TX_EV_NONE || vs->ev[i].env < 1e-4f) {
            slot = i; found_free = 1; break;
        }
        if (vs->ev[i].env < min_env) { min_env = vs->ev[i].env; slot = i; }
    }
    if (!found_free && min_env > 0.05f) return;

    fl_tx_ev_t *e = &vs->ev[slot];
    float r_type = fl_tx_uni(&vs->rng_l);
    float r_pitch = fl_tx_uni(&vs->rng_r);
    float r_pan = fl_tx_bipo(&vs->rng_l);
    float r_amp = 0.65f + 0.55f * fl_tx_uni(&vs->rng_r);
    uint8_t etype = FL_TX_EV_LEAF_TIN;
    switch (biome) {
    case FL_TX_BIOME_RAIN:   etype = (r_type < 0.58f) ? FL_TX_EV_DROPLET : (r_type < 0.90f ? FL_TX_EV_LEAF_TIN : (r_type < 0.97f ? FL_TX_EV_SNAP : FL_TX_EV_BUBBLE)); break;
    case FL_TX_BIOME_STORM:  etype = (r_type < 0.42f) ? FL_TX_EV_DROPLET : (r_type < 0.66f ? FL_TX_EV_GUST : (r_type < 0.84f ? FL_TX_EV_THUMP : FL_TX_EV_SNAP)); break;
    case FL_TX_BIOME_WIND:   etype = (r_type < 0.72f) ? FL_TX_EV_GUST : (r_type < 0.90f ? FL_TX_EV_SHIMMER : FL_TX_EV_CHIME); break;
    case FL_TX_BIOME_FIRE:   etype = (r_type < 0.62f) ? FL_TX_EV_CRACKLE : (r_type < 0.90f ? FL_TX_EV_SNAP : FL_TX_EV_THUMP); break;
    case FL_TX_BIOME_STREAM: etype = (r_type < 0.52f) ? FL_TX_EV_DROPLET : (r_type < 0.74f ? FL_TX_EV_FOAM : (r_type < 0.88f ? FL_TX_EV_LEAF_TIN : FL_TX_EV_BUBBLE)); break;
    case FL_TX_BIOME_OCEAN:  etype = (r_type < 0.58f) ? FL_TX_EV_FOAM : (r_type < 0.84f ? FL_TX_EV_THUMP : FL_TX_EV_DROPLET); break;
    case FL_TX_BIOME_FOREST: etype = (r_type < 0.46f) ? FL_TX_EV_SHIMMER : (r_type < 0.74f ? FL_TX_EV_CHIME : (r_type < 0.90f ? FL_TX_EV_GUST : FL_TX_EV_SNAP)); break;
    default:                 etype = (r_type < 0.52f) ? FL_TX_EV_HUM : (r_type < 0.76f ? FL_TX_EV_CHIME : (r_type < 0.90f ? FL_TX_EV_THUMP : FL_TX_EV_GUST)); break;
    }

    float pan_turn = (r_pan * spread01 + 1.0f) * 0.125f;
    e->pan_l = flm_sin_turns(0.25f - pan_turn);
    e->pan_r = flm_sin_turns(pan_turn);
    e->type = etype; e->ph = 0.0f; e->bp_s1 = 0.0f; e->bp_s2 = 0.0f; e->env = 1.0f;

    float bright_scale = 0.55f + 1.15f * bright01;
    float f_mus = f0_hz * FL_TX_PENTATONIC[(uint32_t)(r_pitch * 7.99f) & 7u];

    if (etype == FL_TX_EV_BUBBLE) {
        float f_nat = (420.0f + 1280.0f * r_pitch * r_pitch) * bright_scale;
        float f_use = f_nat + tone_trk * (flm_clampf(f_mus * 2.0f, 180.0f, 6400.0f) - f_nat);
        float dur_s = 0.010f + 0.018f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf(f_use * inv_fs, 0.002f, 0.30f);
        e->dinc = 1.0f + (0.14f + 0.16f * (1.0f - tone_trk * 0.6f)) * inv_fs / (dur_s * 1.6f);
        e->att = 0.12f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.20f * r_amp;
    } else if (etype == FL_TX_EV_DROPLET) {
        float dur_s = 0.005f + 0.013f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf((1200.0f + 3400.0f * r_pitch) * bright_scale * inv_fs, 0.01f, 0.36f);
        e->dinc = 1.0f; e->att = 0.22f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.48f * r_amp;
    } else if (etype == FL_TX_EV_CRACKLE) {
        float dur_s = 0.004f + 0.014f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf((1400.0f + 4200.0f * r_pitch) * bright_scale * inv_fs, 0.01f, 0.38f);
        e->dinc = 1.0f; e->att = 0.35f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.72f * r_amp;
    } else if (etype == FL_TX_EV_SNAP) {
        float dur_s = 0.006f + 0.018f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf((850.0f + 2600.0f * r_pitch) * bright_scale * inv_fs, 0.008f, 0.35f);
        e->dinc = 0.9995f; e->att = 0.30f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.62f * r_amp;
    } else if (etype == FL_TX_EV_LEAF_TIN) {
        float f_nat = (650.0f + 3200.0f * r_pitch) * bright_scale;
        float f_use = f_nat + tone_trk * (flm_clampf(f_mus * 2.0f, 220.0f, 6500.0f) - f_nat);
        float dur_s = 0.008f + 0.026f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf(f_use * inv_fs, 0.005f, 0.36f);
        e->dinc = 1.0f; e->att = 0.18f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.56f * r_amp;
    } else if (etype == FL_TX_EV_THUMP) {
        float f_nat = 44.0f + 56.0f * r_pitch;
        float f_use = f_nat + tone_trk * (flm_clampf(f0_hz * 0.5f, 34.0f, 180.0f) - f_nat);
        float dur_s = 0.14f + 0.26f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf(f_use * inv_fs, 0.0006f, 0.04f);
        e->dinc = 1.0f - 0.35f * inv_fs / dur_s; e->att = 0.015f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.78f * r_amp;
    } else if (etype == FL_TX_EV_GUST) {
        float f_nat = (180.0f + 620.0f * r_pitch) * bright_scale;
        float f_use = f_nat + tone_trk * (flm_clampf(f_mus, 110.0f, 2400.0f) - f_nat);
        float dur_s = 0.14f + 0.24f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf(f_use * inv_fs, 0.002f, 0.18f);
        e->dinc = 1.0f + (0.14f * fl_tx_bipo(&vs->rng_r)) * inv_fs / dur_s;
        e->att = 0.01f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.36f * r_amp;
    } else if (etype == FL_TX_EV_FOAM) {
        float f_nat = (280.0f + 920.0f * r_pitch) * bright_scale;
        float f_use = f_nat + tone_trk * (flm_clampf(f_mus * 1.5f, 140.0f, 3200.0f) - f_nat);
        float dur_s = 0.16f + 0.28f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf(f_use * inv_fs, 0.003f, 0.22f);
        e->dinc = 1.0f - 0.16f * inv_fs / dur_s; e->att = 0.01f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.32f * r_amp;
    } else if (etype == FL_TX_EV_HUM) {
        float f_nat = (90.0f + 240.0f * r_pitch) * (0.75f + 0.50f * bright01);
        float f_use = f_nat + tone_trk * (flm_clampf(f_mus, 65.0f, 1600.0f) - f_nat);
        float dur_s = 0.14f + 0.24f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf(f_use * inv_fs, 0.0012f, 0.12f);
        e->dinc = 1.0f; e->att = 0.008f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.36f * r_amp;
    } else if (etype == FL_TX_EV_SHIMMER) {
        float f_nat = (480.0f + 1250.0f * r_pitch) * bright_scale;
        float f_use = f_nat + tone_trk * (flm_clampf(f_mus * 2.0f, 220.0f, 4200.0f) - f_nat);
        float dur_s = 0.11f + 0.20f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf(f_use * inv_fs, 0.004f, 0.24f);
        e->dinc = 1.0f + (0.08f * fl_tx_bipo(&vs->rng_r)) * inv_fs / dur_s;
        e->att = 0.01f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.34f * r_amp;
    } else {
        float f_nat = (380.0f + 980.0f * r_pitch) * bright_scale;
        float f_use = f_nat + tone_trk * (flm_clampf(f_mus * 2.0f, 160.0f, 5200.0f) - f_nat);
        float dur_s = 0.085f + 0.22f * fl_tx_uni(&vs->rng_l);
        e->inc = flm_clampf(f_use * inv_fs, 0.002f, 0.30f);
        e->dinc = 1.0f; e->att = 0.04f; e->dec = flm_expf(-1.0f / (dur_s / inv_fs)); e->amp = 0.52f * r_amp;
    }
}

static inline void fl_tx_note_on(fl_tx_voice_t *vs, const int16_t p[8], float fs, uint8_t note, uint32_t seed)
{
    uint32_t k;
    memset(vs, 0, sizeof *vs);
    vs->rng_l = seed ? seed : 0x54585452u;
    vs->rng_r = (seed ^ 0xA5A55A5Au) ? (seed ^ 0xA5A55A5Au) : 0x2468ACE1u;

    for (k = 0u; k < 3u; k++) {
        vs->perlin_g0[k] = fl_tx_bipo(&vs->rng_l);
        vs->perlin_g1[k] = fl_tx_bipo(&vs->rng_l);
        vs->perlin_ph[k] = fl_tx_uni(&vs->rng_l);
    }
    for (k = 0u; k < 2u; k++) {
        vs->perlin_r_g0[k] = fl_tx_bipo(&vs->rng_r);
        vs->perlin_r_g1[k] = fl_tx_bipo(&vs->rng_r);
        vs->perlin_r_ph[k] = fl_tx_uni(&vs->rng_r);
    }

    vs->swell_ph = fl_tx_uni(&vs->rng_l);
    vs->wind_ph = fl_tx_uni(&vs->rng_r);
    vs->ev_timer = 16.0f + 180.0f * fl_tx_uni(&vs->rng_l);
    vs->biome = (uint8_t)flm_clampi((int32_t)p[0], 0, FL_TX_BIOME_N - 1);

    flm_tpt_smooth_snap(&vs->sm_dens,   (float)flm_clampi((int32_t)p[1], 0, 127) * (1.0f / 127.0f));
    flm_tpt_smooth_snap(&vs->sm_tone,   (float)flm_clampi((int32_t)p[2], 0, 127) * (1.0f / 127.0f));
    flm_tpt_smooth_snap(&vs->sm_atmos,  (float)flm_clampi((int32_t)p[3], 0, 127) * (1.0f / 127.0f));
    flm_tpt_smooth_snap(&vs->sm_bright, (float)flm_clampi((int32_t)p[4], 0, 127) * (1.0f / 127.0f));
    flm_tpt_smooth_snap(&vs->sm_reso,   (float)flm_clampi((int32_t)p[5], 0, 127) * (1.0f / 127.0f));
    flm_tpt_smooth_snap(&vs->sm_motion, (float)flm_clampi((int32_t)p[6], 0, 127) * (1.0f / 127.0f));
    flm_tpt_smooth_snap(&vs->sm_spread, (float)flm_clampi((int32_t)p[7], 0, 127) * (1.0f / 127.0f));

    for (k = 0u; k < 4u; k++) vs->halo_ph[k] = fl_tx_uni(&vs->rng_l) * 0.25f;
    if (vs->sm_dens.y > 0.005f) {
        float f0_hz = 440.0f * flm_exp2f(((float)note - 69.0f) * (1.0f / 12.0f));
        fl_tx_spawn_event(vs, vs->biome, f0_hz, vs->sm_tone.y, vs->sm_bright.y, vs->sm_spread.y, 1.0f / fs);
    }
    vs->inited = 1u;
}

static inline void fl_tx_render_f32(
    fl_tx_voice_t *vs,
    const fl_orig_voice_in_t *in,
    float f0_hz,
    float cut_mod,
    float shp_mod,
    float a0,
    float a1,
    float voice_sc,
    float *out_l,
    float *out_r,
    uint32_t n)
{
    if (!vs || !in || !out_l || !out_r || n == 0u) return;
    float fs = in->sample_rate > 1000.0f ? in->sample_rate : 44100.0f;
    if (!vs->inited) fl_tx_note_on(vs, in->p, fs, in->note, 0x54585452u);

    const int16_t *p = in->p;
    uint32_t biome = (uint32_t)flm_clampi((int32_t)p[0], 0, FL_TX_BIOME_N - 1);
    vs->biome = (uint8_t)biome;
    const fl_tx_biome_cfg_t *bc = &FL_TX_BIOMES[biome];

    float tgt_dens   = flm_clampf((float)flm_clampi((int32_t)p[1], 0, 127) * (1.0f / 127.0f) + shp_mod, 0.0f, 1.0f);
    float tgt_tone   = (float)flm_clampi((int32_t)p[2], 0, 127) * (1.0f / 127.0f);
    float tgt_atmos  = (float)flm_clampi((int32_t)p[3], 0, 127) * (1.0f / 127.0f);
    float tgt_bright = flm_clampf((float)flm_clampi((int32_t)p[4], 0, 127) * (1.0f / 127.0f) + cut_mod, 0.02f, 1.0f);
    float tgt_reso   = (float)flm_clampi((int32_t)p[5], 0, 127) * (1.0f / 127.0f);
    float tgt_motion = (float)flm_clampi((int32_t)p[6], 0, 127) * (1.0f / 127.0f);
    float tgt_spread = (float)flm_clampi((int32_t)p[7], 0, 127) * (1.0f / 127.0f);

    float inv_fs = 1.0f / fs;
    float sm_g = flm_tpt_smooth_G(28.0f, fs);
    f0_hz = flm_clampf(f0_hz, 24.0f, 4800.0f);
    float dt_halo = f0_hz * inv_fs;
    float da = (a1 - a0) / (float)n;

    float cur_bright = vs->sm_bright.y, cur_tone = vs->sm_tone.y;
    float cur_reso = vs->sm_reso.y, cur_spread = vs->sm_spread.y;

    float mod_a1_l[FL_TX_MODES], mod_a2_l[FL_TX_MODES], mod_a3_l[FL_TX_MODES];
    float mod_a1_r[FL_TX_MODES], mod_a2_r[FL_TX_MODES], mod_a3_r[FL_TX_MODES];
    float mod_k = 0.24f - 0.185f * cur_reso;
    float mod_tilt = 0.55f + 0.95f * cur_bright;
    uint32_t k;
    for (k = 0u; k < FL_TX_MODES; k++) {
        float fc_nat = bc->mode_hz[k] * (0.65f + 0.70f * cur_bright);
        float fc_mus = f0_hz * FL_TX_HARMONIC_RATIOS[k];
        if (fc_mus < 36.0f) fc_mus *= 2.0f;
        float fc_m = fc_nat + cur_tone * (flm_clampf(fc_mus, 36.0f, fs * 0.38f) - fc_nat);
        float det = 1.0f + ((k & 1u) ? -1.0f : 1.0f) * (0.016f * cur_spread);
        fl_tx_svf_coef(fc_m, mod_k, inv_fs, &mod_a1_l[k], &mod_a2_l[k], &mod_a3_l[k]);
        fl_tx_svf_coef(fc_m * det, mod_k, inv_fs, &mod_a1_r[k], &mod_a2_r[k], &mod_a3_r[k]);
    }

    float pk_l0 = vs->pk_l[0], pk_l1 = vs->pk_l[1], pk_l2 = vs->pk_l[2];
    float pk_r0 = vs->pk_r[0], pk_r1 = vs->pk_r[1], pk_r2 = vs->pk_r[2];
    float brown_l = vs->brown_l, brown_r = vs->brown_r;
    float sh1_s1_l = vs->shear1_s1_l, sh1_s2_l = vs->shear1_s2_l, sh1_s1_r = vs->shear1_s1_r, sh1_s2_r = vs->shear1_s2_r;
    float sh2_s1_l = vs->shear2_s1_l, sh2_s2_l = vs->shear2_s2_l, sh2_s1_r = vs->shear2_s1_r, sh2_s2_r = vs->shear2_s2_r;
    float sub_lp_l = vs->sub_lp_l, sub_lp_r = vs->sub_lp_r;
    float dc_xl = vs->dc_x_l, dc_yl = vs->dc_y_l, dc_xr = vs->dc_x_r, dc_yr = vs->dc_y_r;

    float cur_motion = vs->sm_motion.y;
    float gust_inc = (bc->gust_hz * (0.45f + 1.55f * cur_motion)) * inv_fs;
    float turb_inc = (7.5f + 16.0f * cur_motion) * inv_fs;
    float flut_inc = (38.0f + 44.0f * cur_bright) * inv_fs;
    float swell_inc = (bc->swell_hz * (0.50f + 1.25f * cur_motion)) * inv_fs;

    float s1_a1l = 0.0f, s1_a2l = 0.0f, s1_a3l = 0.0f, s1_a1r = 0.0f, s1_a2r = 0.0f, s1_a3r = 0.0f;
    float s2_a1l = 0.0f, s2_a2l = 0.0f, s2_a3l = 0.0f, s2_a1r = 0.0f, s2_a2r = 0.0f, s2_a3r = 0.0f;
    uint32_t i;
    for (i = 0u; i < n; i++) {
        float dens   = flm_tpt_smooth_step(&vs->sm_dens,   tgt_dens,   sm_g);
        float tone   = flm_tpt_smooth_step(&vs->sm_tone,   tgt_tone,   sm_g);
        float atmos  = flm_tpt_smooth_step(&vs->sm_atmos,  tgt_atmos,  sm_g);
        float bright = flm_tpt_smooth_step(&vs->sm_bright, tgt_bright, sm_g);
        float reso   = flm_tpt_smooth_step(&vs->sm_reso,   tgt_reso,   sm_g);
        float motion = flm_tpt_smooth_step(&vs->sm_motion, tgt_motion, sm_g);
        float spread = flm_tpt_smooth_step(&vs->sm_spread, tgt_spread, sm_g);

        float g_l = fl_tx_perlin_step(&vs->perlin_ph[0], &vs->perlin_g0[0], &vs->perlin_g1[0], gust_inc, &vs->rng_l);
        float t_l = fl_tx_perlin_step(&vs->perlin_ph[1], &vs->perlin_g0[1], &vs->perlin_g1[1], turb_inc, &vs->rng_l);
        float f_l = fl_tx_perlin_step(&vs->perlin_ph[2], &vs->perlin_g0[2], &vs->perlin_g1[2], flut_inc, &vs->rng_l);
        float g_r = fl_tx_perlin_step(&vs->perlin_r_ph[0], &vs->perlin_r_g0[0], &vs->perlin_r_g1[0], gust_inc * 1.07f, &vs->rng_r);
        float t_r = fl_tx_perlin_step(&vs->perlin_r_ph[1], &vs->perlin_r_g0[1], &vs->perlin_r_g1[1], turb_inc * 0.94f, &vs->rng_r);

        vs->swell_ph += swell_inc;
        if (vs->swell_ph >= 1.0f) vs->swell_ph -= 1.0f;
        float swell_s = 0.5f + 0.5f * flm_sin_turns(vs->swell_ph);
        float swell_mod = (1.0f - bc->swell_depth * (0.4f + 0.6f * motion)) + bc->swell_depth * (0.4f + 0.6f * motion) * (swell_s * swell_s);
        float gust_l = flm_clampf(0.58f + 0.42f * g_l * (0.35f + 0.65f * motion), 0.18f, 1.35f);
        float gust_r = flm_clampf(0.58f + 0.42f * g_r * (0.35f + 0.65f * motion), 0.18f, 1.35f);

        float wl = fl_tx_bipo(&vs->rng_l);
        float wr = wl + spread * (fl_tx_bipo(&vs->rng_r) - wl);

        pk_l0 = 0.99765f * pk_l0 + wl * 0.0990460f;
        pk_l1 = 0.96300f * pk_l1 + wl * 0.2965164f;
        pk_l2 = 0.57000f * pk_l2 + wl * 1.0526913f;
        float pink_l = (pk_l0 + pk_l1 + pk_l2 + wl * 0.1848f) * 0.22f;

        pk_r0 = 0.99765f * pk_r0 + wr * 0.0990460f;
        pk_r1 = 0.96300f * pk_r1 + wr * 0.2965164f;
        pk_r2 = 0.57000f * pk_r2 + wr * 1.0526913f;
        float pink_r = (pk_r0 + pk_r1 + pk_r2 + wr * 0.1848f) * 0.22f;

        brown_l = brown_l * 0.992f + wl * 0.055f;
        brown_r = brown_r * 0.992f + wr * 0.055f;

        vs->velvet_cnt += (220.0f + 2800.0f * dens) * inv_fs;
        float vel_l = 0.0f, vel_r = 0.0f;
        if (vs->velvet_cnt >= 1.0f) {
            vs->velvet_cnt -= 1.0f;
            float sgn = (fl_tx_rng(&vs->rng_l) & 1u) ? 1.0f : -1.0f;
            float side = fl_tx_bipo(&vs->rng_r) * spread;
            vel_l = sgn * (0.75f - 0.35f * side);
            vel_r = sgn * (0.75f + 0.35f * side);
        }
        vs->velvet_hold_l = vs->velvet_hold_l * 0.72f + vel_l * 0.42f;
        vs->velvet_hold_r = vs->velvet_hold_r * 0.72f + vel_r * 0.42f;

        float src_l = pink_l * bc->bed_pink_w + brown_l * bc->bed_brown_w + vs->velvet_hold_l * bc->bed_velvet_w + f_l * 0.14f;
        float src_r = pink_r * bc->bed_pink_w + brown_r * bc->bed_brown_w + vs->velvet_hold_r * bc->bed_velvet_w + t_r * 0.14f;

        if ((i & 7u) == 0u) {
            float fc1_l = (bc->shear1_hz + bc->shear1_span * (0.25f + 0.65f * bright) * (0.5f + 0.45f * g_l)) * (0.55f + 0.85f * bright);
            float fc1_r = (bc->shear1_hz + bc->shear1_span * (0.25f + 0.65f * bright) * (0.5f + 0.45f * g_r * spread + 0.45f * g_l * (1.0f - spread))) * (0.55f + 0.85f * bright);
            float fc2_l = (bc->shear2_hz + bc->shear2_span * (0.25f + 0.65f * bright) * (0.5f + 0.45f * t_l)) * (0.45f + 0.90f * bright);
            float fc2_r = (bc->shear2_hz + bc->shear2_span * (0.25f + 0.65f * bright) * (0.5f + 0.45f * t_r * spread + 0.45f * t_l * (1.0f - spread))) * (0.45f + 0.90f * bright);
            fl_tx_svf_coef(fc1_l, bc->shear1_k, inv_fs, &s1_a1l, &s1_a2l, &s1_a3l);
            fl_tx_svf_coef(fc1_r, bc->shear1_k, inv_fs, &s1_a1r, &s1_a2r, &s1_a3r);
            fl_tx_svf_coef(fc2_l, bc->shear2_k, inv_fs, &s2_a1l, &s2_a2l, &s2_a3l);
            fl_tx_svf_coef(fc2_r, bc->shear2_k, inv_fs, &s2_a1r, &s2_a2r, &s2_a3r);
        }

        float lp1_l, bp1_l, lp1_r, bp1_r, lp2_l, bp2_l, lp2_r, bp2_r;
        fl_tx_svf_step(src_l, s1_a1l, s1_a2l, s1_a3l, &sh1_s1_l, &sh1_s2_l, &lp1_l, &bp1_l);
        fl_tx_svf_step(src_r, s1_a1r, s1_a2r, s1_a3r, &sh1_s1_r, &sh1_s2_r, &lp1_r, &bp1_r);
        fl_tx_svf_step(src_l, s2_a1l, s2_a2l, s2_a3l, &sh2_s1_l, &sh2_s2_l, &lp2_l, &bp2_l);
        fl_tx_svf_step(src_r, s2_a1r, s2_a2r, s2_a3r, &sh2_s1_r, &sh2_s2_r, &lp2_r, &bp2_r);

        sub_lp_l = sub_lp_l * 0.985f + brown_l * 0.045f;
        sub_lp_r = sub_lp_r * 0.985f + brown_r * 0.045f;
        float bed_l = (lp1_l * 0.72f + bp1_l * 0.45f + bp2_l * (0.35f + 0.55f * bright) + sub_lp_l * bc->bed_brown_w) * gust_l * swell_mod;
        float bed_r = (lp1_r * 0.72f + bp1_r * 0.45f + bp2_r * (0.35f + 0.55f * bright) + sub_lp_r * bc->bed_brown_w) * gust_r * swell_mod;

        float halo_l = 0.0f, halo_r = 0.0f;
        if (tone > 0.002f) {
            float det_off = 0.0028f * spread + 0.0012f * g_l * motion;
            float r1 = (biome == FL_TX_BIOME_FOREST || biome == FL_TX_BIOME_OCEAN) ? 1.5f : 2.0f;
            float r2 = 3.0f;
            float r3 = (biome == FL_TX_BIOME_URBAN || biome == FL_TX_BIOME_WIND) ? 4.0f : 5.0f;
            FL_ALIGN16 float inc4[4] = { dt_halo, dt_halo * r1 * (1.0f + det_off), dt_halo * r2 * (1.0f - det_off), dt_halo * r3 * (1.0f + 1.4f * det_off) };
            fl_f32x4_t v_ph = fl_vwrap01_4(fl_vadd4(fl_vloadu4(vs->halo_ph), fl_vload4(inc4)));
            fl_vstoreu4(vs->halo_ph, v_ph);
            fl_f32x4_t v_s = fl_vsin_turns4(v_ph);
            float w1 = 0.42f * (0.4f + 0.6f * bright);
            float w2 = 0.24f * bright;
            float w3 = 0.14f * bright * (0.35f + 0.65f * reso);
            FL_ALIGN16 float wm[4] = { 0.56f, w1, w2, w3 };
            FL_ALIGN16 float ws[4] = { 0.0f, w1 * spread, -w2 * spread, w3 * 0.7f * spread };
            float h_m = fl_vhsum4(fl_vmul4(v_s, fl_vload4(wm)));
            float h_s = fl_vhsum4(fl_vmul4(v_s, fl_vload4(ws)));
            float h_sw = 0.75f + 0.25f * swell_mod;
            halo_l = (h_m - h_s) * h_sw * 0.56f;
            halo_r = (h_m + h_s) * h_sw * 0.56f;
        }

        if (dens > 0.005f) {
            float rate_hz = bc->ev_base_hz * (0.10f + 1.90f * dens) * (0.65f + 0.70f * swell_s);
            vs->ev_timer -= 1.0f;
            if (vs->ev_timer <= 0.0f) {
                fl_tx_spawn_event(vs, biome, f0_hz, tone, bright, spread, inv_fs);
                float u = flm_clampf(fl_tx_uni(&vs->rng_l), 1e-4f, 0.9999f);
                vs->ev_timer = flm_clampf(-flm_logf(u) * (fs / rate_hz), 12.0f, fs * 2.0f);
            }
        }

        float ev_l = 0.0f, ev_r = 0.0f;
        uint32_t s;
        for (s = 0u; s < FL_TX_EV_SLOTS; s++) {
            fl_tx_ev_t *e = &vs->ev[s];
            if (e->type == FL_TX_EV_NONE) continue;
            e->env *= e->dec;
            if (e->env < 1e-4f) { e->type = FL_TX_EV_NONE; continue; }
            e->ph += e->inc;
            if (e->ph >= 1.0f) e->ph -= 1.0f;
            e->inc = flm_clampf(e->inc * e->dinc, 0.0005f, 0.42f);

            float sig = 0.0f;
            if (e->type == FL_TX_EV_BUBBLE || e->type == FL_TX_EV_THUMP || e->type == FL_TX_EV_CHIME) {
                float osc = flm_sin_turns(e->ph);
                float over = (e->type == FL_TX_EV_CHIME) ? 0.25f * flm_sin_turns(e->ph * 2.756f) : 0.0f;
                float shape_env = e->env * (1.0f - e->env * e->env * (1.0f - e->att));
                if (e->type == FL_TX_EV_BUBBLE) {
                    float ea1, ea2, ea3, elp, ebp;
                    fl_tx_svf_coef(e->inc * fs, 0.78f, inv_fs, &ea1, &ea2, &ea3);
                    fl_tx_svf_step(fl_tx_bipo(&vs->rng_l) * e->env, ea1, ea2, ea3, &e->bp_s1, &e->bp_s2, &elp, &ebp);
                    sig = (osc * 0.75f * shape_env + (ebp * 0.7f + elp * 0.3f) * 0.25f) * e->amp;
                } else {
                    sig = (osc + over) * shape_env * e->amp;
                }
            } else if (e->type == FL_TX_EV_DROPLET) {
                float onset = (e->env > 0.86f) ? ((1.0f - e->env) * (1.0f / 0.14f)) : 1.0f;
                float ea1, ea2, ea3, elp, ebp;
                fl_tx_svf_coef(e->inc * fs, 0.78f, inv_fs, &ea1, &ea2, &ea3);
                fl_tx_svf_step(fl_tx_bipo(&vs->rng_l) * e->env * onset, ea1, ea2, ea3, &e->bp_s1, &e->bp_s2, &elp, &ebp);
                sig = (ebp * 0.62f + elp * 0.25f) * e->amp;
            } else if (e->type == FL_TX_EV_HUM) {
                float bell = 2.598f * e->env * (1.0f - e->env * e->env);
                sig = (flm_sin_turns(e->ph) + 0.32f * flm_sin_turns(e->ph * 2.0f)) * bell * e->amp;
            } else if (e->type == FL_TX_EV_GUST || e->type == FL_TX_EV_FOAM || e->type == FL_TX_EV_SHIMMER) {
                float bell = 2.598f * e->env * (1.0f - e->env * e->env);
                float ea1, ea2, ea3, elp, ebp;
                float k_svf = (e->type == FL_TX_EV_GUST) ? 0.28f : ((e->type == FL_TX_EV_FOAM) ? 0.72f : 0.55f);
                fl_tx_svf_coef(e->inc * fs, k_svf, inv_fs, &ea1, &ea2, &ea3);
                fl_tx_svf_step(fl_tx_bipo(&vs->rng_l) * bell, ea1, ea2, ea3, &e->bp_s1, &e->bp_s2, &elp, &ebp);
                if (e->type == FL_TX_EV_FOAM) sig = (elp * 0.55f + ebp * 0.45f) * e->amp;
                else if (e->type == FL_TX_EV_SHIMMER) sig = (ebp * 0.75f + elp * 0.20f + 0.22f * flm_sin_turns(e->ph) * bell) * e->amp;
                else sig = (ebp * 0.85f + elp * 0.20f) * e->amp;
            } else {
                float onset = (e->env > 0.88f) ? ((1.0f - e->env) * (1.0f / 0.12f)) : 1.0f;
                float ea1, ea2, ea3, elp, ebp;
                fl_tx_svf_coef(e->inc * fs, (e->type == FL_TX_EV_CRACKLE) ? 0.32f : 0.52f, inv_fs, &ea1, &ea2, &ea3);
                fl_tx_svf_step(fl_tx_bipo(&vs->rng_l) * e->env * onset, ea1, ea2, ea3, &e->bp_s1, &e->bp_s2, &elp, &ebp);
                sig = (ebp * 0.72f + elp * 0.18f) * e->amp;
            }
            ev_l += sig * e->pan_l;
            ev_r += sig * e->pan_r;
        }
        ev_l *= bc->ev_gain; ev_r *= bc->ev_gain;

        float ev_exc = flm_clampf(dens * 1.6f, 0.0f, 1.0f);
        float exc_l = bed_l * 0.50f + ev_l * (0.90f * ev_exc) + pink_l * 0.14f;
        float exc_r = bed_r * 0.50f + ev_r * (0.90f * ev_exc) + pink_r * 0.14f;
        float can_l = 0.0f, can_r = 0.0f;
        for (k = 0u; k < FL_TX_MODES; k++) {
            float mlp_l, mbp_l, mlp_r, mbp_r;
            fl_tx_svf_step(exc_l, mod_a1_l[k], mod_a2_l[k], mod_a3_l[k], &vs->mod_s1_l[k], &vs->mod_s2_l[k], &mlp_l, &mbp_l);
            fl_tx_svf_step(exc_r, mod_a1_r[k], mod_a2_r[k], mod_a3_r[k], &vs->mod_s1_r[k], &vs->mod_s2_r[k], &mlp_r, &mbp_r);
            float mw = (0.35f + 0.12f * (float)(5u - k)) * (k < 3u ? 1.0f : mod_tilt);
            can_l += mbp_l * mod_k * mw;
            can_r += mbp_r * mod_k * mw;
        }
        can_l *= bc->res_gain * (0.45f + 0.62f * flm_sqrtf(0.28f / mod_k));
        can_r *= bc->res_gain * (0.45f + 0.62f * flm_sqrtf(0.28f / mod_k));

        float bed_mix = (0.42f + 0.58f * atmos) * (1.0f - 0.32f * tone);
        float ev_mix  = dens * (0.45f + 0.55f * dens) * (1.0f - 0.22f * tone);
        float res_mix = 0.26f + 0.96f * reso;
        float halo_mix = tone * (0.76f + 0.24f * atmos);

        float mix_l = (bed_l * bed_mix + ev_l * ev_mix + can_l * res_mix) * bc->norm_gain + halo_l * halo_mix;
        float mix_r = (bed_r * bed_mix + ev_r * ev_mix + can_r * res_mix) * bc->norm_gain + halo_r * halo_mix;

        float sat_l = flm_tanh_adaa1(mix_l * 1.65f, &vs->adaa_l_x1, &vs->adaa_l_F1) * 0.84f;
        float sat_r = flm_tanh_adaa1(mix_r * 1.65f, &vs->adaa_r_x1, &vs->adaa_r_F1) * 0.84f;

        float dcl = sat_l - dc_xl + 0.9965f * dc_yl; dc_xl = sat_l; dc_yl = dcl;
        float dcr = sat_r - dc_xr + 0.9965f * dc_yr; dc_xr = sat_r; dc_yr = dcr;

        float amp = (a0 + da * (float)i) * voice_sc;
        out_l[i] += flm_clampf(dcl * amp, -0.92f, 0.92f);
        out_r[i] += flm_clampf(dcr * amp, -0.92f, 0.92f);
    }

    vs->pk_l[0] = fl_tx_flushf(pk_l0); vs->pk_l[1] = fl_tx_flushf(pk_l1); vs->pk_l[2] = fl_tx_flushf(pk_l2);
    vs->pk_r[0] = fl_tx_flushf(pk_r0); vs->pk_r[1] = fl_tx_flushf(pk_r1); vs->pk_r[2] = fl_tx_flushf(pk_r2);
    vs->brown_l = fl_tx_flushf(brown_l); vs->brown_r = fl_tx_flushf(brown_r);
    vs->shear1_s1_l = fl_tx_flushf(sh1_s1_l); vs->shear1_s2_l = fl_tx_flushf(sh1_s2_l);
    vs->shear1_s1_r = fl_tx_flushf(sh1_s1_r); vs->shear1_s2_r = fl_tx_flushf(sh1_s2_r);
    vs->shear2_s1_l = fl_tx_flushf(sh2_s1_l); vs->shear2_s2_l = fl_tx_flushf(sh2_s2_l);
    vs->shear2_s1_r = fl_tx_flushf(sh2_s1_r); vs->shear2_s2_r = fl_tx_flushf(sh2_s2_r);
    vs->sub_lp_l = fl_tx_flushf(sub_lp_l); vs->sub_lp_r = fl_tx_flushf(sub_lp_r);
    vs->dc_x_l = fl_tx_flushf(dc_xl); vs->dc_y_l = fl_tx_flushf(dc_yl);
    vs->dc_x_r = fl_tx_flushf(dc_xr); vs->dc_y_r = fl_tx_flushf(dc_yr);
    for (k = 0u; k < FL_TX_MODES; k++) {
        vs->mod_s1_l[k] = fl_tx_flushf(vs->mod_s1_l[k]);
        vs->mod_s2_l[k] = fl_tx_flushf(vs->mod_s2_l[k]);
        vs->mod_s1_r[k] = fl_tx_flushf(vs->mod_s1_r[k]);
        vs->mod_s2_r[k] = fl_tx_flushf(vs->mod_s2_r[k]);
    }
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_TEXTURA_KERNEL_H */
