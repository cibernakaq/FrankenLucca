/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance kernel: #55 HYPER8 v2
 * 8-Operator FM/PM/PW-Mod/HTE-Sync/PD1-3/Algo-Morph Synthesizer:
 *   - 32 8-Op Topologies (FL_H8_ALGS) + Continuous 8-Slot Morph + Custom 8x8 Grid
 *   - 82 Extended Band-Limited Wavetable Generator (indices 14..95)
 *   - 13 Per-Voice DAHDSR Envelopes (8 Operator + 5 Assignable Group DAHDSRs)
 *   - 7 Modulation Modes per Operator (PM, Linear FM, PW-Mod, HTE Sync, PD1-3)
 *   - Dual Voice Filter: FLT1 (12 Digital Modes) + FLT2 (ZDF 24 dB Ladder w/ ADAA2 Drive)
 *   - 3 Polyphonic Per-Voice LFOs (incl. 8-Step Programmable Step-LFO)
 *   - Portable 4-Lane SIMD Topological Feedforward DAG Pre-Render + 1x/2x HIIR OS
 * Zero dependency on core.h, dsp_float.h, fmx_mipmap.h, or any GPL shell;
 * zero mutable static globals. */
#ifndef FL_ORIG_HYPER8_KERNEL_H
#define FL_ORIG_HYPER8_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_H8_NOP         8u
#define FL_H8_NALG        32u
#define FL_H8_MORPH_SLOTS 8u
#define FL_H8_GRP_ENV_N   5u
#define FL_H8_LFO_N       3u
#define FL_H8_LFO_STEPS   8u
#define FL_H8_COMB_LEN    128u
#define FL_H8_EXT_WT_OFF  14u
#define FL_H8_EXT_WT_N    82u
#define FL_H8_W_N         96u

enum {
    FL_H8M_PM = 0,
    FL_H8M_FM,
    FL_H8M_PW,
    FL_H8M_SYNC,
    FL_H8M_PD1,
    FL_H8M_PD2,
    FL_H8M_PD3,
    FL_H8M_N
};

enum {
    FL_H8W_SINE = 0,
    FL_H8W_TRI,
    FL_H8W_SAW,
    FL_H8W_SQR,
    FL_H8W_HALF,
    FL_H8W_ABS,
    FL_H8W_QUART,
    FL_H8W_PULSE,
    FL_H8W_BENT,
    FL_H8W_HOLLOW,
    FL_H8W_SUPERSW,
    FL_H8W_NOISE,
    FL_H8W_KFOLD,
    FL_H8W_KHYPR,
    /* Extended 64-shape oscillator library (14..63) */
    FL_H8W_TX2 = 14,
    FL_H8W_TX3,
    FL_H8W_TX4,
    FL_H8W_TX5,
    FL_H8W_TX6,
    FL_H8W_TX7,
    FL_H8W_TX8,
    FL_H8W_PARAB,
    FL_H8W_ORG84,
    FL_H8W_ORG822,
    FL_H8W_ORGFULL,
    FL_H8W_REED,
    FL_H8W_FLUTE,
    FL_H8W_CHIME,
    FL_H8W_BELL17,
    FL_H8W_METCL,
    FL_H8W_SUBOCT,
    FL_H8W_FIFTH,
    FL_H8W_VOW_A,
    FL_H8W_VOW_E,
    FL_H8W_VOW_I,
    FL_H8W_VOW_O,
    FL_H8W_VOW_U,
    FL_H8W_FORM_N,
    FL_H8W_FORM_C,
    FL_H8W_FORM_B,
    FL_H8W_CHEB2,
    FL_H8W_CHEB3,
    FL_H8W_CHEB4,
    FL_H8W_CHEB5,
    FL_H8W_SYNCPK,
    FL_H8W_SAWWRM,
    FL_H8W_SAWFAT,
    FL_H8W_PLS25,
    FL_H8W_PLS12,
    FL_H8W_TRIFLD,
    FL_H8W_SINFOLD,
    FL_H8W_HARD,
    FL_H8W_RESPK,
    FL_H8W_RESNT,
    FL_H8W_BIT4,
    FL_H8W_STAIR8,
    FL_H8W_BELLRG,
    FL_H8W_GONG,
    FL_H8W_PINK,
    FL_H8W_CRISP,
    FL_H8W_WARPS,
    FL_H8W_OCTSAW,
    FL_H8W_GLASSH,
    FL_H8W_HYPR,
    /* HYPER8 v2 Expanded Band-Limited Waveforms (64..95) */
    FL_H8W_ORG_B3 = 64,
    FL_H8W_ORG_CHURCH,
    FL_H8W_STR_ENSEM,
    FL_H8W_STR_CELLO,
    FL_H8W_HARP_PLK,
    FL_H8W_CLAV_RICH,
    FL_H8W_CLARINET,
    FL_H8W_OBOE,
    FL_H8W_BASSOON,
    FL_H8W_SAX_WARM,
    FL_H8W_HORN_FR,
    FL_H8W_BELL_TINE,
    FL_H8W_MARIMBA_W,
    FL_H8W_VIBES,
    FL_H8W_GONG_DEEP,
    FL_H8W_GAMELAN,
    FL_H8W_VOX_SOP,
    FL_H8W_VOX_ALTO,
    FL_H8W_VOX_TENOR,
    FL_H8W_VOX_BASS,
    FL_H8W_FOLD_SIN2,
    FL_H8W_FOLD_SIN3,
    FL_H8W_CHEB_ODD,
    FL_H8W_CHEB_EVEN,
    FL_H8W_NOISE_LP,
    FL_H8W_NOISE_BP,
    FL_H8W_NOISE_AIR,
    FL_H8W_NOISE_VELV,
    FL_H8W_ASYM_SIN1,
    FL_H8W_ASYM_SIN2,
    FL_H8W_TYNE_CORE,
    FL_H8W_GLASS_PURE,
    FL_H8W_N = 96
};

enum {
    FL_H8F_BYPASS = 0,
    FL_H8F_LP12,
    FL_H8F_BP12,
    FL_H8F_HP12,
    FL_H8F_NOTCH,
    FL_H8F_LP24,
    FL_H8F_HP24,
    FL_H8F_PEAK,
    FL_H8F_COMB_POS,
    FL_H8F_COMB_NEG,
    FL_H8F_FORMANT_VOW,
    FL_H8F_MORPH_LP_HP,
    FL_H8F_N
};

enum {
    FL_H8_FLT_SERIES = 0,
    FL_H8_FLT_PARALLEL,
    FL_H8_FLT_1_ONLY,
    FL_H8_FLT_SPLIT_OP_03_47,
    FL_H8_FLT_ROUTE_N
};

enum {
    FL_H8_FLT2_BYPASS = 0,
    FL_H8_FLT2_LP24,
    FL_H8_FLT2_LP12,
    FL_H8_FLT2_HP24,
    FL_H8_FLT2_BP24,
    FL_H8_FLT2_N
};

enum {
    FL_H8G_DST_NONE = 0,
    FL_H8G_DST_FLT1_CUT,
    FL_H8G_DST_FLT2_CUT,
    FL_H8G_DST_PITCH,
    FL_H8G_DST_FM_DEPTH,
    FL_H8G_DST_FOLD_MORPH,
    FL_H8G_DST_PAN_WIDTH,
    FL_H8G_DST_N
};

enum {
    FL_H8L_SIN = 0,
    FL_H8L_TRI,
    FL_H8L_SAW,
    FL_H8L_SQR,
    FL_H8L_SH,
    FL_H8L_RND_SMOOTH,
    FL_H8L_EXP_DEC,
    FL_H8L_STEP8,
    FL_H8L_SHAPE_N
};

enum {
    FL_H8L_DST_NONE = 0,
    FL_H8L_DST_FLT1_CUT,
    FL_H8L_DST_FLT2_CUT,
    FL_H8L_DST_PITCH,
    FL_H8L_DST_FM_DEPTH,
    FL_H8L_DST_MORPH,
    FL_H8L_DST_PW_SYNC,
    FL_H8L_DST_AMP,
    FL_H8L_DST_N
};

/* 32 clean 8-Op topologies: [dst 0..7] bitmask of sources (bit s = op s; self-bit = feedback), [8] carrier bitmask */
static const uint16_t FL_H8_ALGS[FL_H8_NALG][9] = {
    /* 1: 8-Carrier Additive Drawbars (clean additive, zero self-feedback) */
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00, 0xFF},
    /* 2: 7-Carriers + Common Sub/Breath Modulator (Op8 -> all 7) */
    {0x80,0x80,0x80,0x80,0x80,0x80,0x80,0x80, 0x7F},
    /* 3: 4x 2-Op Stacks (Electric Piano / Brass) */
    {0x02,0x00,0x08,0x00,0x20,0x00,0x80,0x80, 0x55},
    /* 4: Dual 4-Op Cascade Stacks */
    {0x02,0x04,0x08,0x00,0x20,0x40,0x80,0x80, 0x11},
    /* 5: Full 8-Op Serial Cascade (Op8 -> 7 -> 6 -> 5 -> 4 -> 3 -> 2 -> 1) */
    {0x02,0x04,0x08,0x10,0x20,0x40,0x80,0x80, 0x01},
    /* 6: 7-on-1 Star Hub (Op2..8 all modulate Op1) */
    {0xFE,0x00,0x00,0x00,0x00,0x00,0x00,0x80, 0x01},
    /* 7: Cross-Coupled 4x2 Organ + Perc */
    {0x02,0x00,0x08,0x00,0x20,0x40,0x00,0x80, 0xD5},
    /* 8: Bell & Chime Dual 3-Op + Twin Sub */
    {0x06,0x00,0x00,0x30,0x00,0x00,0x80,0x80, 0x49},
    /* 9: Lattice Pyramid (Deep tree into 2 carriers) */
    {0x06,0x18,0x18,0x80,0x00,0x40,0x80,0x80, 0x21},
    /* 10: Sync/PW Twin Tower */
    {0x02,0x0C,0x00,0x00,0x20,0xC0,0x00,0x80, 0x11},
    /* 11: Quad Y-Merge into Carrier Pair */
    {0x0C,0x00,0x10,0x20,0x00,0x40,0x80,0x80, 0x03},
    /* 12: Asymmetric 5-Op + 3-Op Split */
    {0x02,0x04,0x18,0x00,0x10,0xC0,0x00,0x80, 0x21},
    /* 13: Formant Row (3 carriers modulated by 5 stacked drivers) */
    {0x18,0x30,0x60,0x80,0x80,0x80,0x80,0x80, 0x07},
    /* 14: Feedback Ring Cluster */
    {0x02,0x04,0x01,0x20,0x40,0x80,0x10,0x80, 0x09},
    /* 15: Brass & Strings Wide Blend (4 detuned pairs) */
    {0x02,0x02,0x08,0x08,0x20,0x20,0x80,0x80, 0x55},
    /* 16: Deep Metallic Gong (6 mods -> 2 carriers) */
    {0x3C,0xC0,0x40,0x80,0x00,0x00,0x80,0x80, 0x03},
    /* 17..32 procedural extended variations */
    {0x0E,0x00,0x08,0x00,0xE0,0x00,0x80,0x80, 0x11},
    {0x02,0x0C,0x08,0x00,0x20,0xC0,0x80,0x80, 0x11},
    {0x06,0x08,0x10,0x20,0x40,0x80,0x00,0x80, 0x01},
    {0x02,0x00,0x08,0x00,0x20,0x00,0x80,0x00, 0xFF},
    {0x04,0x08,0x10,0x20,0x40,0x80,0x00,0x80, 0x03},
    {0x02,0x14,0x08,0x20,0x40,0x80,0x80,0x80, 0x01},
    {0x0A,0x04,0x18,0x00,0xA0,0x40,0x80,0x80, 0x11},
    {0x3E,0x00,0x00,0x00,0x00,0xC0,0x00,0x80, 0x21},
    {0x02,0x04,0x08,0x80,0x20,0x40,0x80,0x80, 0x05},
    {0x0C,0x30,0x00,0x00,0xC0,0x00,0x00,0x80, 0x13},
    {0x02,0x04,0x00,0x10,0x20,0x00,0x80,0x80, 0x49},
    {0x06,0x18,0x60,0x80,0x00,0x00,0x00,0x80, 0x01},
    {0xFE,0x80,0x80,0x00,0x00,0x00,0x00,0x80, 0x03},
    {0x02,0x04,0x08,0x10,0x20,0x40,0x80,0x00, 0x05},
    {0x02,0x0C,0x10,0x20,0x40,0x80,0x00,0x80, 0x01},
    {0x12,0x24,0x48,0x80,0x00,0x00,0x80,0x80, 0x0F},
};

typedef uint32_t (*fl_h8_env_lut_fn)(int32_t idx);
typedef float    (*fl_h8_legacy_wave_fn)(void *ctx, uint32_t w, uint32_t ph_u, uint8_t band, uint32_t *rnd);
typedef uint8_t  (*fl_h8_mip_band_fn)(uint32_t inc);

typedef struct {
    uint8_t wave;
    uint8_t mode;
    uint8_t coarse;
    uint8_t fine;
    uint8_t level;
    uint8_t env_lvl;
    uint8_t adsr[4];
    uint8_t vel_sens;
    uint8_t delay;
    uint8_t hold;
    uint8_t env_loop;
    uint8_t env_quant;
    uint8_t dec_shape;
    int8_t  kbd_scale;
    uint8_t fb_amt;
    uint8_t pan;
} fl_h8_op_t;

typedef struct {
    uint8_t delay;
    uint8_t atk;
    uint8_t hold;
    uint8_t dec;
    uint8_t sus;
    uint8_t rel;
    int8_t  amt;
    uint8_t dst;
    uint8_t vel_sens;
} fl_h8_grp_env_t;

typedef struct {
    uint8_t shape;
    uint8_t rate;
    int8_t  depth;
    uint8_t dst;
    uint8_t phase_mode;
    uint8_t fade_in;
} fl_h8_lfo_t;

typedef struct {
    flm_hiir_2x_t hiir;
    flm_hiir_2x_t hiir_r;
    flm_hiir_2x_t hiir_hi_l;
    flm_hiir_2x_t hiir_hi_r;
    float         fb_adaa[FL_H8_NOP][4];
    float         flt2_adaa_l[4];
    float         flt2_adaa_r[4];
    float         y1_f[FL_H8_NOP], y2_f[FL_H8_NOP];
    float         g_f[FL_H8_NOP];
    float         sync_prev[FL_H8_NOP];
    float         n_lp[FL_H8_NOP];
    int32_t       grp_env[FL_H8_GRP_ENV_N];
    uint16_t      grp_tmr[FL_H8_GRP_ENV_N];
    uint8_t       grp_st[FL_H8_GRP_ENV_N];
    float         grp_g[FL_H8_GRP_ENV_N];
    float         lfo_ph[FL_H8_LFO_N];
    float         lfo_fade[FL_H8_LFO_N];
    float         lfo_sh[FL_H8_LFO_N];
    float         lfo_prev[FL_H8_LFO_N];
    float         lfo_val[FL_H8_LFO_N];
    uint32_t      lfo_rnd[FL_H8_LFO_N];
    float         svf1_ic1_l, svf1_ic2_l, svf1_ic1_r, svf1_ic2_r;
    float         svf2_ic1_l, svf2_ic2_l, svf2_ic1_r, svf2_ic2_r;
    float         flt2_s_l[4], flt2_s_r[4];
    float         dc_x_l, dc_y_l, dc_x_r, dc_y_r;
    float         comb_l[FL_H8_COMB_LEN], comb_r[FL_H8_COMB_LEN];
    float         f1_cut_prev, f2_cut_prev;
    uint16_t      fade_pos, fade_len;
    uint8_t       comb_w;
    uint8_t       flt_slew_init;
} fl_h8_voice_state_t;

typedef struct {
    uint32_t            *ph;
    int32_t             *env;
    int32_t             *g;
    uint16_t            *env_tmr;
    uint8_t             *st;
    uint32_t            *rnd;
    fl_h8_voice_state_t *vs;
} fl_h8_voice_io_t;

typedef struct {
    const fl_h8_op_t      *op;
    const fl_h8_grp_env_t *grp_env;
    const fl_h8_lfo_t     *lfo;
    const int8_t          *lfo3_step;
    const uint8_t         *morph_algs;
    const uint8_t        (*mat)[FL_H8_NOP];
    const uint8_t         *direct_out;
    const uint8_t         *n_src;
    const uint8_t        (*src)[FL_H8_NOP];
    const int16_t        (*amt)[FL_H8_NOP];
    const int16_t         *outg;
    const uint32_t        *ratio;
    const uint8_t         *wave;
    const uint8_t         *mode;
    const uint8_t        (*adsr)[4];
    const int16_t         *e_cache;
    int32_t                elvl_bias;
    int32_t                pw_bias;
    float                  gain_f;
    float                  kfb_norm;
    uint8_t                active_custom;
    uint8_t                v2_flags;
    uint8_t                flt_mode, flt_cut, flt_res, flt_env;
    uint8_t                flt2_mode, flt2_cut, flt2_res, flt2_drive, flt2_env;
    uint8_t                flt_route, flt_mix;
    const int16_t         *op_lvl_lut;
    const int16_t        (*ext_wt)[256];
    fl_h8_env_lut_fn       env_lin_fn;
    fl_h8_env_lut_fn       env_exp_fn;
    fl_h8_legacy_wave_fn   legacy_wave_fn;
    void                  *legacy_wave_ctx;
    fl_h8_mip_band_fn      mip_band_fn;
} fl_h8_render_cfg_t;

typedef struct {
    float    fs;
    uint32_t block_ctl;
    uint32_t base_inc;
    float    vel01;
    float    note;
    int      gate;
    int      has_mod;
    int32_t  mod_shape;
    int32_t  mod_cutoff;
    float    amp0;
    float    amp1;
    float    vfs_scale;
    uint8_t  ws_on;
    uint8_t  ws0;
    uint8_t  ws1;
    float    wmu;
} fl_h8_frame_in_t;

typedef struct {
    uint8_t mode;
    float g1, k1, a1_1, a2_1, a3_1;
    float g2, k2, a1_2, a2_2, a3_2;
    float morph_m;
    float comb_dly, comb_fb;
} fl_h8_flt1_coeff_t;

static inline uint32_t fl_h8_isqrt(uint32_t v)
{
    uint32_t r = 0u, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
        b >>= 2;
    }
    return r;
}

static inline int32_t fl_h8_mulq16(int32_t a, uint32_t k)
{
    return (int32_t)(((a >> 16) * (int32_t)k) + (int32_t)(((uint32_t)(a & 0xFFFF) * k) >> 16));
}

static inline float fl_h8_softclip_adaa2_4f(float x, float st[4])
{
    flm_adaa2_t a;
    a.x1 = st[0];
    a.x2 = st[1];
    a.F1_1 = 0.0f;
    a.F1_2 = 0.0f;
    a.F2_1 = st[2];
    a.F2_2 = st[3];
    float y = flm_softclip_adaa2(x, &a);
    st[0] = a.x1;
    st[1] = a.x2;
    st[2] = a.F2_1;
    st[3] = a.F2_2;
    return y;
}

static inline void fl_h8_voice_state_init(fl_h8_voice_state_t *vs, uint32_t note, uint32_t age)
{
    uint32_t k;
    vs->fade_pos = 0u;
    vs->fade_len = 64u;
    flm_hiir_2x_init(&vs->hiir);
    flm_hiir_2x_init(&vs->hiir_r);
    flm_hiir_2x_init(&vs->hiir_hi_l);
    flm_hiir_2x_init(&vs->hiir_hi_r);
    for (k = 0u; k < FL_H8_NOP; k++) {
        vs->fb_adaa[k][0] = 0.0f;
        vs->fb_adaa[k][1] = 0.0f;
        vs->fb_adaa[k][2] = 0.0f;
        vs->fb_adaa[k][3] = 0.0f;
    }
    for (k = 0u; k < 4u; k++) {
        vs->flt2_adaa_l[k] = 0.0f;
        vs->flt2_adaa_r[k] = 0.0f;
    }
    for (k = 0u; k < FL_H8_LFO_N; k++) {
        vs->lfo_rnd[k] = 0x9E3779B9u ^ (note * 1664525u + (age + k + 1u) * 2246822519u);
        vs->lfo_prev[k] = ((float)(int32_t)(vs->lfo_rnd[k] >> 16) - 32768.0f) * (1.0f / 32768.0f);
        vs->lfo_rnd[k] = vs->lfo_rnd[k] * 1664525u + 1013904223u;
        vs->lfo_sh[k] = ((float)(int32_t)(vs->lfo_rnd[k] >> 16) - 32768.0f) * (1.0f / 32768.0f);
    }
}

static inline uint16_t fl_h8_dahdsr_blocks(uint8_t val, uint32_t fs, uint32_t ctl)
{
    uint32_t v = val > 127u ? 127u : val;
    if (!v || !ctl) return 0u;
    uint32_t max_blk = (2u * fs) / ctl;
    uint32_t blk = (v * v * max_blk + 8064u) / (127u * 127u);
    return (uint16_t)(blk ? blk : 1u);
}

static inline int32_t fl_h8_adsr_step(int32_t *e, uint8_t *st, const uint8_t adsr[4], int gate,
                                      fl_h8_env_lut_fn env_lin_fn, fl_h8_env_lut_fn env_exp_fn)
{
    int32_t sus = (int32_t)(adsr[2] & 127u) << 17;
    if (!gate && *st && *st != 3u)
        *st = 3u;
    switch (*st) {
    case 1u:
        *e += (int32_t)env_lin_fn((int32_t)adsr[0]);
        if (*e >= (1 << 24)) {
            *e = 1 << 24;
            *st = 2u;
        }
        break;
    case 2u:
        *e += fl_h8_mulq16(sus - *e, env_exp_fn((int32_t)adsr[1]));
        break;
    case 3u:
        *e -= fl_h8_mulq16(*e, env_exp_fn((int32_t)adsr[3]));
        if (*e < (1 << 12)) {
            *e = 0;
            *st = 0u;
        }
        break;
    default:
        *e = 0;
        break;
    }
    return *e >> 9;
}

/* Shared DAHDSR state machine for all 13 per-voice envelopes (8 Operator + 5 Group Envs) */
static inline int32_t fl_h8_dahdsr_step(int32_t *e, uint8_t *st, uint16_t *tmr,
                                        const uint8_t adsr[4], uint8_t dly, uint8_t hld,
                                        uint8_t lp, uint8_t qnt, uint8_t dsh, int gate,
                                        uint32_t fs, uint32_t ctl,
                                        fl_h8_env_lut_fn env_lin_fn,
                                        fl_h8_env_lut_fn env_exp_fn)
{
    if (!dly && !hld && !lp && !qnt && !dsh && *st <= 3u)
        return fl_h8_adsr_step(e, st, adsr, gate, env_lin_fn, env_exp_fn);

    int32_t sus = (int32_t)(adsr[2] & 127u) << 17;
    uint16_t delay_blk = fl_h8_dahdsr_blocks(dly, fs, ctl);
    uint16_t hold_blk  = fl_h8_dahdsr_blocks(hld, fs, ctl);

    if (!gate && *st && *st != 3u)
        *st = 3u;

    switch (*st) {
    case 4u: /* Pre-attack Delay */
        *e = 0;
        if (*tmr < delay_blk) {
            (*tmr)++;
            if (*tmr >= delay_blk) {
                *st = 1u;
                *tmr = 0u;
            }
            break;
        }
        *st = 1u;
        *tmr = 0u;
#if defined(__GNUC__) || defined(__clang__)
        __attribute__((fallthrough));
#endif
    case 1u: /* Attack */
        *e += (int32_t)env_lin_fn((int32_t)adsr[0]);
        if (*e >= (1 << 24)) {
            *e = 1 << 24;
            if (hold_blk > 0u) {
                *st = 5u;
                *tmr = 0u;
            } else {
                *st = 2u;
                *tmr = 0u;
            }
        }
        break;
    case 5u: /* Peak Hold */
        *e = 1 << 24;
        if (*tmr < hold_blk) {
            (*tmr)++;
            if (*tmr >= hold_blk) {
                *st = 2u;
                *tmr = 0u;
            }
        } else {
            *st = 2u;
            *tmr = 0u;
        }
        break;
    case 2u: /* Decay / Sustain (with optional Loop) */
        if (lp == 1u) { /* STAGE D->A loop */
            *e += fl_h8_mulq16(sus - *e, env_exp_fn((int32_t)adsr[1]));
            if (gate && *e <= sus + (1 << 16)) {
                *st = 1u;
                *tmr = 0u;
            }
        } else if (lp == 2u) { /* FULL A..D loop while gate held */
            *e += fl_h8_mulq16(0 - *e, env_exp_fn((int32_t)adsr[1]));
            if (gate && *e <= (1 << 16)) {
                *e = 0;
                *tmr = 0u;
                *st = (delay_blk > 0u) ? 4u : 1u;
            }
        } else {
            uint8_t dec_idx = adsr[1];
            if (dsh == 1u)      dec_idx = (uint8_t)flm_clampi((int32_t)dec_idx - 8, 0, 127);
            else if (dsh == 2u) dec_idx = (uint8_t)flm_clampi((int32_t)dec_idx - 16, 0, 127);
            else if (dsh == 3u) dec_idx = (uint8_t)flm_clampi((int32_t)dec_idx + 10, 0, 127);
            *e += fl_h8_mulq16(sus - *e, env_exp_fn((int32_t)dec_idx));
        }
        break;
    case 3u: /* Release */
        *e -= fl_h8_mulq16(*e, env_exp_fn((int32_t)adsr[3]));
        if (*e < (1 << 12)) {
            *e = 0;
            *st = 0u;
            *tmr = 0u;
        }
        break;
    default:
        *e = 0;
        *tmr = 0u;
        break;
    }

    int32_t q = *e >> 9;
    if (qnt > 0u) {
        int32_t nq = (int32_t)(qnt > 15u ? 15u : qnt);
        int32_t bin = (q * nq + 16384) >> 15;
        if (bin > nq) bin = nq;
        q = (bin << 15) / nq;
    }
    return q;
}

static inline float fl_h8_sum_harmonics(float rad, const float *amp, const float *ratio, int cnt)
{
    float acc = 0.0f;
    int i;
    for (i = 0; i < cnt; i++)
        acc += amp[i] * flm_sinf(ratio[i] * rad);
    return acc;
}

static inline void fl_h8_build_ext_tables(int16_t ext_wt[FL_H8_EXT_WT_N][256])
{
    uint32_t wi, n;
    for (wi = 0u; wi < FL_H8_EXT_WT_N; wi++) {
        uint32_t w = FL_H8_EXT_WT_OFF + wi;
        int32_t pk = 1;
        int32_t tmp[256];
        for (n = 0u; n < 256u; n++) {
            float ph = (float)n * (1.0f / 256.0f);
            float rad = ph * 6.28318530718f;
            float s1 = flm_sinf(rad);
            float v = 0.0f;
            switch (w) {
            case FL_H8W_TX2:   v = (ph < 0.5f) ? s1 : 0.0f; break;
            case FL_H8W_TX3:   v = flm_fabsf(s1); break;
            case FL_H8W_TX4:   v = (ph < 0.5f) ? flm_sinf(2.0f * rad) : 0.0f; break;
            case FL_H8W_TX5:   v = (ph < 0.25f) ? flm_sinf(4.0f * rad) : (ph < 0.5f ? -flm_sinf(4.0f * rad) : 0.0f); break;
            case FL_H8W_TX6:   v = flm_sinf(2.0f * rad) * (ph < 0.5f ? 1.0f : -0.5f); break;
            case FL_H8W_TX7:   v = 0.65f * s1 + 0.35f * flm_sinf(2.0f * rad) + 0.25f * flm_sinf(4.0f * rad); break;
            case FL_H8W_TX8: { int q = (int)(ph * 8.0f); v = flm_sinf(((float)q + 0.5f) * (6.2831853f / 8.0f)); break; }
            case FL_H8W_PARAB: { float x = ph * 2.0f - 1.0f; v = 1.0f - 2.0f * x * x; break; }
            case FL_H8W_ORG84:  v = 0.65f * s1 + 0.45f * flm_sinf(2.0f * rad); break;
            case FL_H8W_ORG822: v = 0.55f * s1 + 0.35f * flm_sinf(3.0f * rad) + 0.30f * flm_sinf(4.0f * rad); break;
            case FL_H8W_ORGFULL:v = 0.45f * s1 + 0.30f * flm_sinf(2.0f * rad) + 0.22f * flm_sinf(3.0f * rad) + 0.20f * flm_sinf(4.0f * rad) + 0.14f * flm_sinf(6.0f * rad); break;
            case FL_H8W_REED:   v = 0.55f * s1 + 0.32f * flm_sinf(3.0f * rad) + 0.22f * flm_sinf(5.0f * rad) + 0.12f * flm_sinf(7.0f * rad); break;
            case FL_H8W_FLUTE:  v = 0.78f * s1 + 0.22f * flm_sinf(2.0f * rad) + 0.06f * flm_sinf(3.0f * rad); break;
            case FL_H8W_CHIME:  v = 0.62f * s1 + 0.34f * flm_sinf(2.756f * rad) + 0.18f * flm_sinf(5.404f * rad); break;
            case FL_H8W_BELL17: v = 0.60f * s1 + 0.28f * flm_sinf(7.0f * rad) + 0.16f * flm_sinf(14.0f * rad); break;
            case FL_H8W_METCL:  v = 0.48f * s1 + 0.36f * flm_sinf(2.41f * rad) + 0.28f * flm_sinf(3.87f * rad) + 0.20f * flm_sinf(6.13f * rad); break;
            case FL_H8W_SUBOCT: v = 0.62f * s1 + 0.44f * flm_sinf(2.0f * rad) + 0.18f * flm_sinf(3.0f * rad); break;
            case FL_H8W_FIFTH:  v = 0.65f * s1 + 0.48f * flm_sinf(1.5f * rad) + 0.20f * flm_sinf(3.0f * rad); break;
            case FL_H8W_VOW_A:  v = 0.45f * s1 + 0.42f * flm_sinf(3.0f * rad) + 0.35f * flm_sinf(5.0f * rad) + 0.18f * flm_sinf(9.0f * rad); break;
            case FL_H8W_VOW_E:  v = 0.50f * s1 + 0.38f * flm_sinf(2.0f * rad) + 0.32f * flm_sinf(7.0f * rad) + 0.16f * flm_sinf(11.0f * rad); break;
            case FL_H8W_VOW_I:  v = 0.58f * s1 + 0.22f * flm_sinf(2.0f * rad) + 0.34f * flm_sinf(10.0f * rad); break;
            case FL_H8W_VOW_O:  v = 0.62f * s1 + 0.42f * flm_sinf(2.0f * rad) + 0.22f * flm_sinf(4.0f * rad); break;
            case FL_H8W_VOW_U:  v = 0.72f * s1 + 0.32f * flm_sinf(2.0f * rad) + 0.10f * flm_sinf(5.0f * rad); break;
            case FL_H8W_FORM_N: v = 0.40f * s1 + 0.44f * flm_sinf(4.0f * rad) + 0.36f * flm_sinf(6.0f * rad) + 0.20f * flm_sinf(8.0f * rad); break;
            case FL_H8W_FORM_C: v = 0.54f * s1 + 0.32f * flm_sinf(2.0f * rad) + 0.24f * flm_sinf(3.0f * rad) + 0.16f * flm_sinf(5.0f * rad); break;
            case FL_H8W_FORM_B: v = 0.42f * s1 + 0.36f * flm_sinf(2.0f * rad) + 0.30f * flm_sinf(3.0f * rad) + 0.24f * flm_sinf(4.0f * rad) + 0.18f * flm_sinf(5.0f * rad); break;
            case FL_H8W_CHEB2:  v = 0.65f * s1 + 0.35f * (2.0f * s1 * s1 - 1.0f); break;
            case FL_H8W_CHEB3:  v = 0.55f * s1 + 0.45f * (4.0f * s1 * s1 * s1 - 3.0f * s1); break;
            case FL_H8W_CHEB4:  v = 0.50f * s1 + 0.45f * flm_cosf(4.0f * rad); break;
            case FL_H8W_CHEB5:  v = 0.48f * s1 + 0.32f * flm_sinf(3.0f * rad) + 0.32f * flm_sinf(5.0f * rad); break;
            case FL_H8W_SYNCPK: v = flm_sinf(rad * 3.5f) * (1.0f - ph); break;
            case FL_H8W_SAWWRM: { float a = 0.0f; for (int h = 1; h <= 8; h++) a += flm_sinf((float)h * rad) / (float)h; v = a * 0.55f; break; }
            case FL_H8W_SAWFAT: { float a = 0.0f; for (int h = 1; h <= 16; h++) a += flm_sinf((float)h * rad) / (float)h; v = a * 0.55f; break; }
            case FL_H8W_PLS25:  { float a = 0.0f; for (int h = 1; h <= 12; h++) if (h % 4 != 0) a += flm_sinf((float)h * rad) / (float)h; v = a * 0.65f; break; }
            case FL_H8W_PLS12:  { float a = 0.0f; for (int h = 1; h <= 14; h++) if (h % 8 != 0) a += flm_sinf((float)h * rad) / (float)h; v = a * 0.55f; break; }
            case FL_H8W_TRIFLD: v = flm_sinf(2.4f * (ph < 0.5f ? (4.0f * ph - 1.0f) : (3.0f - 4.0f * ph))); break;
            case FL_H8W_SINFOLD:v = flm_sinf(3.1f * s1); break;
            case FL_H8W_HARD:   v = flm_tanhf(2.8f * s1); break;
            case FL_H8W_RESPK:  v = 0.30f * s1 + 0.48f * flm_sinf(5.0f * rad) + 0.42f * flm_sinf(6.0f * rad) + 0.25f * flm_sinf(7.0f * rad); break;
            case FL_H8W_RESNT:  { float a = 0.0f; for (int h = 1; h <= 12; h++) if (h < 3 || h > 5) a += flm_sinf((float)h * rad) / (float)h; v = a * 0.65f; break; }
            case FL_H8W_BIT4:   v = (float)((int)(s1 * 7.0f)) / 7.0f; break;
            case FL_H8W_STAIR8: v = (float)((int)((1.0f - 2.0f * ph) * 4.0f)) / 4.0f; break;
            case FL_H8W_BELLRG: v = s1 * flm_cosf(3.41f * rad); break;
            case FL_H8W_GONG:   v = 0.45f * s1 + 0.32f * flm_sinf(1.59f * rad) + 0.28f * flm_sinf(2.92f * rad) + 0.22f * flm_sinf(4.15f * rad); break;
            case FL_H8W_PINK:   v = 0.55f * s1 + 0.28f * flm_sinf(3.0f * rad + 0.7f) + 0.22f * flm_sinf(7.0f * rad + 1.9f) + 0.16f * flm_sinf(11.0f * rad + 2.4f); break;
            case FL_H8W_CRISP:  v = 0.35f * s1 + 0.30f * flm_sinf(6.0f * rad + 1.1f) + 0.28f * flm_sinf(9.0f * rad + 0.4f) + 0.24f * flm_sinf(13.0f * rad); break;
            case FL_H8W_WARPS:  v = flm_sinf(rad + 0.65f * flm_sinf(rad)); break;
            case FL_H8W_OCTSAW: { float a = 0.0f; for (int h = 1; h <= 8; h++) a += (flm_sinf((float)h * rad) + 0.6f * flm_sinf((float)(h * 2) * rad)) / (float)h; v = a * 0.42f; break; }
            case FL_H8W_GLASSH: v = 0.50f * s1 + 0.28f * flm_sinf(4.0f * rad) + 0.26f * flm_sinf(8.0f * rad) + 0.22f * flm_sinf(12.0f * rad); break;
            case FL_H8W_HYPR:   v = 0.42f * s1 + 0.30f * flm_sinf(2.0f * rad) + 0.26f * flm_sinf(3.0f * rad) + 0.22f * flm_sinf(5.0f * rad) + 0.16f * flm_sinf(8.0f * rad); break;
            /* HYPER8 v2 Clean-Room Band-Limited Waveforms (64..95) */
            case FL_H8W_ORG_B3: {
                static const float a[6] = {0.50f, 0.45f, 0.40f, 0.12f, 0.08f, 0.26f};
                static const float r[6] = {1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 6);
                break;
            }
            case FL_H8W_ORG_CHURCH: {
                static const float a[6] = {0.55f, 0.40f, 0.28f, 0.24f, 0.16f, 0.12f};
                static const float r[6] = {1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 6);
                break;
            }
            case FL_H8W_STR_ENSEM: {
                float a = 0.0f;
                for (int h = 1; h <= 12; h++) {
                    float roll = 1.0f / (float)h;
                    a += roll * flm_sinf((float)h * rad + 0.15f * (float)(h & 3));
                }
                v = a * 0.55f;
                break;
            }
            case FL_H8W_STR_CELLO: {
                float a = 0.0f;
                for (int h = 1; h <= 10; h++) {
                    float w_c = (h == 1 ? 0.65f : (h == 2 ? 0.52f : (h == 3 ? 0.38f : 0.70f / (float)(h * h))));
                    a += w_c * flm_sinf((float)h * rad);
                }
                v = a * 0.60f;
                break;
            }
            case FL_H8W_HARP_PLK: {
                float a = 0.0f;
                for (int h = 1; h <= 10; h++)
                    a += flm_sinf((float)h * rad) / ((float)h * flm_sqrtf((float)h));
                v = a * 0.72f;
                break;
            }
            case FL_H8W_CLAV_RICH: {
                float a = 0.0f;
                for (int h = 1; h <= 12; h++) {
                    float w_k = (h % 3 == 0) ? 0.25f : 1.0f;
                    a += w_k * flm_sinf((float)h * rad) / (0.6f + 0.4f * (float)h);
                }
                v = a * 0.42f;
                break;
            }
            case FL_H8W_CLARINET: {
                static const float a[6] = {0.65f, 0.42f, 0.28f, 0.18f, 0.11f, 0.06f};
                static const float r[6] = {1.0f, 3.0f, 5.0f, 7.0f, 9.0f, 11.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 6);
                break;
            }
            case FL_H8W_OBOE: {
                static const float a[6] = {0.36f, 0.52f, 0.48f, 0.34f, 0.22f, 0.12f};
                static const float r[6] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 6);
                break;
            }
            case FL_H8W_BASSOON: {
                static const float a[6] = {0.58f, 0.46f, 0.36f, 0.20f, 0.10f, 0.05f};
                static const float r[6] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 6);
                break;
            }
            case FL_H8W_SAX_WARM: {
                static const float a[6] = {0.55f, 0.44f, 0.30f, 0.24f, 0.14f, 0.09f};
                static const float r[6] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 7.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 6);
                break;
            }
            case FL_H8W_HORN_FR: {
                static const float a[5] = {0.68f, 0.38f, 0.22f, 0.12f, 0.06f};
                static const float r[5] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case FL_H8W_BELL_TINE: {
                static const float a[4] = {0.60f, 0.34f, 0.20f, 0.12f};
                static const float r[4] = {1.0f, 2.756f, 5.404f, 8.933f};
                v = fl_h8_sum_harmonics(rad, a, r, 4);
                break;
            }
            case FL_H8W_MARIMBA_W: {
                static const float a[4] = {0.72f, 0.32f, 0.14f, 0.06f};
                static const float r[4] = {1.0f, 4.0f, 9.2f, 2.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 4);
                break;
            }
            case FL_H8W_VIBES: {
                static const float a[4] = {0.66f, 0.28f, 0.18f, 0.10f};
                static const float r[4] = {1.0f, 4.0f, 10.0f, 2.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 4);
                break;
            }
            case FL_H8W_GONG_DEEP: {
                static const float a[5] = {0.48f, 0.34f, 0.26f, 0.20f, 0.14f};
                static const float r[5] = {1.0f, 1.414f, 2.236f, 3.162f, 4.472f};
                v = fl_h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case FL_H8W_GAMELAN: {
                static const float a[5] = {0.50f, 0.34f, 0.24f, 0.20f, 0.14f};
                static const float r[5] = {1.0f, 2.015f, 3.04f, 4.52f, 6.08f};
                v = fl_h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case FL_H8W_VOX_SOP: {
                static const float a[5] = {0.48f, 0.34f, 0.32f, 0.24f, 0.16f};
                static const float r[5] = {1.0f, 2.0f, 4.0f, 7.0f, 9.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case FL_H8W_VOX_ALTO: {
                static const float a[5] = {0.54f, 0.40f, 0.28f, 0.18f, 0.10f};
                static const float r[5] = {1.0f, 2.0f, 3.0f, 5.0f, 7.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case FL_H8W_VOX_TENOR: {
                static const float a[5] = {0.50f, 0.42f, 0.34f, 0.22f, 0.14f};
                static const float r[5] = {1.0f, 2.0f, 3.0f, 6.0f, 8.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case FL_H8W_VOX_BASS: {
                static const float a[5] = {0.62f, 0.44f, 0.28f, 0.16f, 0.08f};
                static const float r[5] = {1.0f, 2.0f, 4.0f, 5.0f, 6.0f};
                v = fl_h8_sum_harmonics(rad, a, r, 5);
                break;
            }
            case FL_H8W_FOLD_SIN2:
                v = 0.72f * flm_sinf(2.2f * s1) + 0.28f * s1;
                break;
            case FL_H8W_FOLD_SIN3:
                v = 0.65f * flm_sinf(3.6f * s1) + 0.35f * flm_sinf(1.5f * s1);
                break;
            case FL_H8W_CHEB_ODD: {
                float s3 = 4.0f * s1 * s1 * s1 - 3.0f * s1;
                float s5 = flm_sinf(5.0f * rad);
                v = 0.56f * s1 + 0.32f * s3 + 0.18f * s5;
                break;
            }
            case FL_H8W_CHEB_EVEN: {
                float t2 = flm_sinf(2.0f * rad);
                float t4 = flm_sinf(4.0f * rad);
                float t6 = flm_sinf(6.0f * rad);
                v = 0.45f * s1 + 0.38f * t2 + 0.24f * t4 + 0.14f * t6;
                break;
            }
            case FL_H8W_NOISE_LP:
                v = 0.62f * s1 + 0.26f * flm_sinf(2.3f * rad + 0.5f) + 0.18f * flm_sinf(3.7f * rad + 1.4f);
                break;
            case FL_H8W_NOISE_BP:
                v = 0.42f * flm_sinf(3.0f * rad + 0.3f) + 0.36f * flm_sinf(5.1f * rad + 1.2f) + 0.28f * flm_sinf(7.3f * rad + 2.1f);
                break;
            case FL_H8W_NOISE_AIR:
                v = 0.32f * s1 + 0.30f * flm_sinf(7.0f * rad + 0.9f) + 0.28f * flm_sinf(11.0f * rad + 1.8f) + 0.24f * flm_sinf(15.0f * rad);
                break;
            case FL_H8W_NOISE_VELV:
                v = 0.38f * s1 + 0.32f * flm_sinf(4.0f * rad + 0.6f) + 0.26f * flm_sinf(9.0f * rad + 2.0f) + 0.20f * flm_sinf(13.0f * rad);
                break;
            case FL_H8W_ASYM_SIN1:
                v = 0.70f * s1 + 0.32f * flm_sinf(2.0f * rad) + 0.14f * flm_cosf(3.0f * rad);
                break;
            case FL_H8W_ASYM_SIN2:
                v = 0.66f * s1 + 0.36f * flm_cosf(2.0f * rad) + 0.16f * flm_sinf(3.0f * rad);
                break;
            case FL_H8W_TYNE_CORE:
                v = 0.78f * s1 + 0.24f * flm_sinf(2.0f * rad) + 0.10f * flm_sinf(7.0f * rad);
                break;
            case FL_H8W_GLASS_PURE:
            default:
                v = 0.58f * s1 + 0.28f * flm_sinf(4.0f * rad) + 0.18f * flm_sinf(8.0f * rad) + 0.10f * flm_sinf(12.0f * rad);
                break;
            }
            int32_t q = (int32_t)(v * 32000.0f);
            tmp[n] = q;
            int32_t aq = q < 0 ? -q : q;
            if (aq > pk) pk = aq;
        }
        for (n = 0u; n < 256u; n++)
            ext_wt[wi][n] = (int16_t)((tmp[n] * 31500) / pk);
    }
}

static inline float fl_h8_wrap01_f32(float p)
{
    return p - flm_floorf(p);
}

static inline float fl_h8_polyblep_f32(float t, float dt)
{
    if (dt <= 0.0f || dt >= 0.5f) return 0.0f;
    if (t < dt) {
        float x = t / dt;
        return x + x - x * x - 1.0f;
    }
    if (t > 1.0f - dt) {
        float x = (t - 1.0f) / dt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

static inline fl_f32x4_t fl_h8_polyblep4_f32(fl_f32x4_t t, fl_f32x4_t dt, fl_f32x4_t inv_dt)
{
    const fl_f32x4_t v_zero = fl_vsplat4(0.0f);
    const fl_f32x4_t v_one  = fl_vsplat4(1.0f);
    const fl_f32x4_t v_two  = fl_vsplat4(2.0f);
    fl_f32x4_t x1 = fl_vmul4(t, inv_dt);
    fl_f32x4_t b1 = fl_vfma4(fl_vsub4(v_two, x1), x1, fl_vsplat4(-1.0f));
    fl_f32x4_t x2 = fl_vmul4(fl_vsub4(t, v_one), inv_dt);
    fl_f32x4_t b2 = fl_vfma4(fl_vadd4(x2, v_two), x2, v_one);
    return fl_vselect_gt4(dt, t, b1,
           fl_vselect_gt4(t, fl_vsub4(v_one, dt), b2, v_zero));
}

static inline fl_f32x4_t fl_h8_tri_blamp4_f32(fl_f32x4_t p, fl_f32x4_t dt, fl_f32x4_t inv_dt)
{
    const fl_f32x4_t v_zero = fl_vsplat4(0.0f);
    const fl_f32x4_t v_half = fl_vsplat4(0.5f);
    const fl_f32x4_t v_one  = fl_vsplat4(1.0f);
    fl_f32x4_t y = fl_vselect_gt4(v_half, p,
                   fl_vfma4(fl_vsplat4(4.0f), p, fl_vsplat4(-1.0f)),
                   fl_vfma4(fl_vsplat4(-4.0f), p, fl_vsplat4(3.0f)));
    fl_f32x4_t k = fl_vmul4(fl_vsplat4(4.0f / 3.0f), dt);
    fl_f32x4_t d0 = fl_vmin4(p, fl_vsub4(v_one, p));
    fl_f32x4_t d1 = fl_vabs4(fl_vsub4(p, v_half));
    fl_f32x4_t c0 = fl_vsub4(v_one, fl_vmul4(d0, inv_dt));
    fl_f32x4_t c1 = fl_vsub4(v_one, fl_vmul4(d1, inv_dt));
    fl_f32x4_t c0_3 = fl_vmul4(fl_vmul4(c0, c0), c0);
    fl_f32x4_t c1_3 = fl_vmul4(fl_vmul4(c1, c1), c1);
    y = fl_vadd4(y, fl_vselect_gt4(dt, d0, fl_vmul4(k, c0_3), v_zero));
    y = fl_vsub4(y, fl_vselect_gt4(dt, d1, fl_vmul4(k, c1_3), v_zero));
    return y;
}

static inline float fl_h8_blamp_f32(float p, float corner, float dt, float inv_dt, float slope_jump)
{
    if (dt <= 1e-6f || dt >= 0.45f) return 0.0f;
    float d = p - corner;
    d -= flm_floorf(d + 0.5f);
    float ad = flm_fabsf(d);
    if (ad < dt) {
        float c = 1.0f - ad * inv_dt;
        return (1.0f / 6.0f) * slope_jump * dt * (c * c * c);
    }
    return 0.0f;
}

static inline float fl_h8_soft_knee_f32(float y, float k)
{
    float a = flm_fabsf(y);
    if (a <= k) return y;
    float x = (a - k) * 2.0f;
    float t = (x >= 3.0f) ? 1.0f : (x * (27.0f + x * x) / (27.0f + 9.0f * x * x));
    float s = k + 0.25f * t;
    return y < 0.0f ? -s : s;
}

static inline float fl_h8_warp_phase_f32(uint32_t mode, float ph01, float mod_acc, float pw_bias, float dt, float inv_dt)
{
    uint32_t m = mode & 7u;
    float amt = flm_clampf((pw_bias - 64.0f) * (0.45f / 64.0f) + mod_acc * 0.38f, -0.44f, 0.44f);
    if (m == FL_H8M_PW) {
        float duty = 0.5f + amt;
        float m1 = 0.5f / duty;
        float m2 = 0.5f / (1.0f - duty);
        float wph = (ph01 < duty) ? (ph01 * m1) : (0.5f + (ph01 - duty) * m2);
        wph += fl_h8_blamp_f32(ph01, duty, dt, inv_dt, m2 - m1) + fl_h8_blamp_f32(ph01, 0.0f, dt, inv_dt, m1 - m2);
        return fl_h8_wrap01_f32(wph);
    }
    if (m == FL_H8M_PD1) {
        float knee = flm_clampf(0.25f - amt * 0.45f, 0.03f, 0.46f);
        float s1 = 0.25f / knee, s2 = 0.5f / knee;
        float wph;
        if (ph01 < knee) wph = ph01 * s1;
        else if (ph01 < 0.5f) wph = 0.25f;
        else if (ph01 < 0.5f + knee) wph = 0.25f + (ph01 - 0.5f) * s2;
        else wph = 0.75f;
        wph += fl_h8_blamp_f32(ph01, knee, dt, inv_dt, -s1) + fl_h8_blamp_f32(ph01, 0.5f, dt, inv_dt, s2)
             + fl_h8_blamp_f32(ph01, 0.5f + knee, dt, inv_dt, -s2) + fl_h8_blamp_f32(ph01, 0.0f, dt, inv_dt, s1);
        return fl_h8_wrap01_f32(wph);
    }
    if (m == FL_H8M_PD2) {
        float knee = flm_clampf(0.5f + amt, 0.06f, 0.94f);
        float m1 = 0.5f / knee;
        float m2 = 0.5f / (1.0f - knee);
        float wph = (ph01 < knee) ? (ph01 * m1) : (0.5f + (ph01 - knee) * m2);
        wph += fl_h8_blamp_f32(ph01, knee, dt, inv_dt, m2 - m1) + fl_h8_blamp_f32(ph01, 0.0f, dt, inv_dt, m1 - m2);
        return fl_h8_wrap01_f32(wph);
    }
    if (m == FL_H8M_PD3) {
        float mul = 1.0f + flm_fabsf(amt) * 2.8f;
        return fl_h8_wrap01_f32(ph01 * mul);
    }
    return ph01;
}

static inline float fl_h8_wave_slow_f32(uint32_t w, uint32_t ph_u, float dt, uint8_t band,
                                        uint32_t *rnd, float *n_lp,
                                        fl_h8_legacy_wave_fn legacy_fn, void *legacy_ctx)
{
    switch (w) {
    case FL_H8W_TRI:
        return flm_tri_blamp((float)ph_u * (1.0f / 4294967296.0f), dt);
    case FL_H8W_SAW: {
        float ph01 = (float)ph_u * (1.0f / 4294967296.0f);
        return (2.0f * ph01 - 1.0f) - fl_h8_polyblep_f32(ph01, dt);
    }
    case FL_H8W_SQR: {
        float ph01 = (float)ph_u * (1.0f / 4294967296.0f);
        float ph02 = (float)(ph_u + 0x80000000u) * (1.0f / 4294967296.0f);
        float y = (ph01 < 0.5f) ? 1.0f : -1.0f;
        y += fl_h8_polyblep_f32(ph01, dt);
        y -= fl_h8_polyblep_f32(ph02, dt);
        return y;
    }
    case FL_H8W_PULSE: {
        float ph01 = (float)ph_u * (1.0f / 4294967296.0f);
        float ph02 = (float)(ph_u + 0xC0000000u) * (1.0f / 4294967296.0f);
        float y = (ph01 < 0.25f) ? 0.75f : -0.25f;
        y += 0.5f * fl_h8_polyblep_f32(ph01, dt);
        y -= 0.5f * fl_h8_polyblep_f32(ph02, dt);
        return y * 1.25f;
    }
    case FL_H8W_NOISE: {
        *rnd = *rnd * 1664525u + 1013904223u;
        return ((float)(int32_t)(*rnd >> 16) - 32768.0f) * (1.0f / 32768.0f);
    }
    case FL_H8W_NOISE_LP: {
        *rnd = *rnd * 1664525u + 1013904223u;
        float wn = ((float)(int32_t)(*rnd >> 16) - 32768.0f) * (1.0f / 32768.0f);
        *n_lp += 0.14f * (wn - *n_lp);
        return flm_clampf(*n_lp * 1.85f, -1.0f, 1.0f);
    }
    case FL_H8W_NOISE_BP: {
        *rnd = *rnd * 1664525u + 1013904223u;
        float wn = ((float)(int32_t)(*rnd >> 16) - 32768.0f) * (1.0f / 32768.0f);
        float prev = *n_lp;
        *n_lp += 0.35f * (wn - *n_lp);
        return flm_clampf((wn - prev) * 0.9f + 0.35f * flm_sin_pi((float)(int32_t)ph_u * (FLM_TAU * (1.0f / 4294967296.0f))), -1.0f, 1.0f);
    }
    case FL_H8W_NOISE_AIR: {
        *rnd = *rnd * 1664525u + 1013904223u;
        float wn = ((float)(int32_t)(*rnd >> 16) - 32768.0f) * (1.0f / 32768.0f);
        *n_lp += 0.42f * (wn - *n_lp);
        return flm_clampf((wn - *n_lp) * 1.15f + 0.25f * flm_sin_pi((float)(int32_t)ph_u * (FLM_TAU * (1.0f / 4294967296.0f))), -1.0f, 1.0f);
    }
    case FL_H8W_NOISE_VELV: {
        *rnd = *rnd * 1664525u + 1013904223u;
        uint32_t r = *rnd;
        float imp = ((r & 7u) == 0u) ? (((r & 8u) ? 0.95f : -0.95f)) : 0.0f;
        *n_lp += 0.22f * (imp - *n_lp);
        return flm_clampf(*n_lp * 1.4f + 0.20f * flm_sin_pi((float)(int32_t)ph_u * (FLM_TAU * (1.0f / 4294967296.0f))), -1.0f, 1.0f);
    }
    case FL_H8W_BENT:
    case FL_H8W_HOLLOW:
    case FL_H8W_SUPERSW:
    case FL_H8W_HALF:
    case FL_H8W_ABS:
    case FL_H8W_QUART:
    case FL_H8W_KFOLD:
    case FL_H8W_KHYPR:
        if (legacy_fn)
            return legacy_fn(legacy_ctx, w, ph_u, band, rnd);
        return flm_sin_pi((float)(int32_t)ph_u * (FLM_TAU * (1.0f / 4294967296.0f)));
    default:
        return flm_sin_pi((float)(int32_t)ph_u * (FLM_TAU * (1.0f / 4294967296.0f)));
    }
}

static inline float fl_h8_wave_eval_f32(uint32_t w, uint32_t ph_u, float dt, uint8_t band,
                                        uint32_t *rnd, float *n_lp,
                                        const int16_t (*ext_wt)[256],
                                        fl_h8_legacy_wave_fn legacy_fn, void *legacy_ctx)
{
    if (w == FL_H8W_SINE)
        return flm_sin_pi((float)(int32_t)ph_u * (FLM_TAU * (1.0f / 4294967296.0f)));
    if (ext_wt && w >= FL_H8_EXT_WT_OFF && w < FL_H8W_N &&
        (w < FL_H8W_NOISE_LP || w > FL_H8W_NOISE_VELV)) {
        const int16_t *T = ext_wt[w - FL_H8_EXT_WT_OFF];
        uint32_t i0 = ph_u >> 24;
        uint32_t i1 = (i0 + 1u) & 255u;
        float mu = (float)((ph_u >> 9) & 0x7FFFu) * (1.0f / 32768.0f);
        float a = (float)T[i0];
        float b = (float)T[i1];
        float v = (a + (b - a) * mu) * (1.0f / 32768.0f);
        if (dt > 0.05f) {
            float nyq_bl = flm_clampf((dt - 0.05f) * 3.8f, 0.0f, 0.88f);
            float s = flm_sin_pi((float)(int32_t)ph_u * (FLM_TAU * (1.0f / 4294967296.0f)));
            v += nyq_bl * (s - v);
        }
        return v;
    }
    return fl_h8_wave_slow_f32(w, ph_u, dt, band, rnd, n_lp, legacy_fn, legacy_ctx);
}

static inline float fl_h8_lfo_eval_shape(const fl_h8_lfo_t *lf, const int8_t *step8,
                                         float ph01, float sh, float prev_sh)
{
    switch (lf->shape % FL_H8L_SHAPE_N) {
    case FL_H8L_SIN:        return flm_sin_turns(ph01);
    case FL_H8L_TRI:        return (ph01 < 0.25f) ? (4.0f * ph01) : (ph01 < 0.75f ? (2.0f - 4.0f * ph01) : (4.0f * ph01 - 4.0f));
    case FL_H8L_SAW:        return 2.0f * ph01 - 1.0f;
    case FL_H8L_SQR:        return (ph01 < 0.5f) ? 1.0f : -1.0f;
    case FL_H8L_SH:         return sh;
    case FL_H8L_RND_SMOOTH: return prev_sh + (sh - prev_sh) * (ph01 * ph01 * (3.0f - 2.0f * ph01));
    case FL_H8L_EXP_DEC:    return 2.0f * flm_expf(-4.5f * ph01) - 1.0f;
    case FL_H8L_STEP8: {
        uint32_t si = (uint32_t)(ph01 * (float)FL_H8_LFO_STEPS) & (FL_H8_LFO_STEPS - 1u);
        return (float)step8[si] * (1.0f / 64.0f);
    }
    default: return 0.0f;
    }
}

static inline void fl_h8_svf_step_f32(float v0, float g, float k, float a1, float a2, float a3,
                                      float *ic1, float *ic2, float *lp, float *bp, float *hp)
{
    (void)g;
    float v3 = v0 - *ic2;
    float v1 = a1 * (*ic1) + a2 * v3;
    float v2 = *ic2 + a2 * (*ic1) + a3 * v3;
    *ic1 = flm_flush(flm_clampf(2.0f * v1 - *ic1, -3.0f, 3.0f));
    *ic2 = flm_flush(flm_clampf(2.0f * v2 - *ic2, -3.0f, 3.0f));
    *lp = v2;
    *bp = v1;
    *hp = v0 - k * v1 - v2;
}

static inline void fl_h8_flt1_calc(uint8_t mode, float cut_norm, float res01, float env_oct, float mod_oct,
                                   float fs, fl_h8_flt1_coeff_t *c)
{
    c->mode = (uint8_t)(mode % FL_H8F_N);
    if (c->mode == FL_H8F_BYPASS) return;
    float inv_fs = 1.0f / fs;
    float key_hz = 100.0f * flm_exp2f(flm_clampf(cut_norm * 7.2f + env_oct + mod_oct, 0.0f, 8.2f));
    float fc = flm_clampf(key_hz, 55.0f, fs * 0.42f);

    if (c->mode == FL_H8F_FORMANT_VOW) {
        static const float F1[5] = { 730.0f, 530.0f, 270.0f, 570.0f, 300.0f };
        static const float F2[5] = { 1090.0f, 1840.0f, 2290.0f, 840.0f, 870.0f };
        float u = flm_clampf(cut_norm + env_oct * 0.16f + mod_oct * 0.16f, 0.0f, 1.0f) * 4.0f;
        uint32_t i0 = (uint32_t)u;
        if (i0 >= 4u) i0 = 3u;
        float fr = u - (float)i0;
        float fc1 = flm_clampf(F1[i0] + (F1[i0 + 1u] - F1[i0]) * fr, 120.0f, fs * 0.40f);
        float fc2 = flm_clampf(F2[i0] + (F2[i0 + 1u] - F2[i0]) * fr, 200.0f, fs * 0.40f);
        float k_f = 0.55f - 0.35f * res01;
        c->g1 = flm_tanf(FLM_PI * fc1 * inv_fs);
        c->k1 = k_f;
        c->a1_1 = 1.0f / (1.0f + c->g1 * (c->g1 + k_f));
        c->a2_1 = c->g1 * c->a1_1;
        c->a3_1 = c->g1 * c->a2_1;
        c->g2 = flm_tanf(FLM_PI * fc2 * inv_fs);
        c->k2 = k_f * 1.15f;
        c->a1_2 = 1.0f / (1.0f + c->g2 * (c->g2 + c->k2));
        c->a2_2 = c->g2 * c->a1_2;
        c->a3_2 = c->g2 * c->a2_2;
        return;
    }

    if (c->mode == FL_H8F_COMB_POS || c->mode == FL_H8F_COMB_NEG) {
        float fc_comb = flm_clampf(360.0f * flm_exp2f(flm_clampf(cut_norm * 4.2f + env_oct * 0.5f + mod_oct * 0.5f, 0.0f, 4.8f)),
                                   360.0f, fs * 0.25f);
        c->comb_dly = flm_clampf(fs / fc_comb, 4.0f, (float)(FL_H8_COMB_LEN - 3u));
        c->comb_fb  = 0.25f + 0.65f * res01;
        return;
    }

    float g = flm_tanf(FLM_PI * fc * inv_fs);
    float k = 2.0f * (1.0f - res01 * 0.88f);
    if (c->mode == FL_H8F_LP24 || c->mode == FL_H8F_HP24)
        k = 2.0f * (1.0f - res01 * 0.72f);
    c->g1 = g; c->k1 = k;
    c->a1_1 = 1.0f / (1.0f + g * (g + k));
    c->a2_1 = g * c->a1_1;
    c->a3_1 = g * c->a2_1;
    c->g2 = g; c->k2 = (c->mode == FL_H8F_LP24 || c->mode == FL_H8F_HP24) ? 1.65f : k;
    c->a1_2 = 1.0f / (1.0f + g * (g + c->k2));
    c->a2_2 = g * c->a1_2;
    c->a3_2 = g * c->a2_2;
    c->morph_m = flm_clampf((cut_norm + env_oct * 0.14f + mod_oct * 0.14f - 0.12f) * 1.32f, 0.0f, 1.0f);
}

static inline float fl_h8_flt1_run_ch(const fl_h8_flt1_coeff_t *c, float v0,
                                      float *ic1_a, float *ic2_a, float *ic1_b, float *ic2_b,
                                      float *comb_buf, uint8_t comb_w)
{
    if (c->mode == FL_H8F_BYPASS) return v0;

    if (c->mode == FL_H8F_COMB_POS || c->mode == FL_H8F_COMB_NEG) {
        float rpos = (float)comb_w - c->comb_dly;
        while (rpos < 0.0f) rpos += (float)FL_H8_COMB_LEN;
        uint32_t i0 = (uint32_t)rpos & (FL_H8_COMB_LEN - 1u);
        uint32_t i1 = (i0 + 1u) & (FL_H8_COMB_LEN - 1u);
        float fr = rpos - (float)(uint32_t)rpos;
        float dly = comb_buf[i0] + (comb_buf[i1] - comb_buf[i0]) * fr;
        float sgn = (c->mode == FL_H8F_COMB_NEG) ? -1.0f : 1.0f;
        float w = flm_clampf(v0 + sgn * c->comb_fb * dly, -2.5f, 2.5f);
        comb_buf[comb_w] = flm_flush(w * 0.92f);
        return 0.72f * w;
    }

    if (c->mode == FL_H8F_FORMANT_VOW) {
        float lp1, bp1, hp1, lp2, bp2, hp2;
        fl_h8_svf_step_f32(v0, c->g1, c->k1, c->a1_1, c->a2_1, c->a3_1, ic1_a, ic2_a, &lp1, &bp1, &hp1);
        fl_h8_svf_step_f32(v0, c->g2, c->k2, c->a1_2, c->a2_2, c->a3_2, ic1_b, ic2_b, &lp2, &bp2, &hp2);
        return 0.88f * bp1 + 0.72f * bp2;
    }

    float lp, bp, hp;
    fl_h8_svf_step_f32(v0, c->g1, c->k1, c->a1_1, c->a2_1, c->a3_1, ic1_a, ic2_a, &lp, &bp, &hp);
    switch (c->mode) {
    case FL_H8F_LP12:  return lp;
    case FL_H8F_BP12:  return bp * (1.85f + 0.25f * (2.0f - c->k1));
    case FL_H8F_HP12:  return hp;
    case FL_H8F_NOTCH: return v0 - c->k1 * bp;
    case FL_H8F_PEAK:  return v0 + (1.0f - 0.35f * c->k1) * bp;
    case FL_H8F_LP24: {
        float lp2, bp2, hp2;
        fl_h8_svf_step_f32(lp, c->g2, c->k2, c->a1_2, c->a2_2, c->a3_2, ic1_b, ic2_b, &lp2, &bp2, &hp2);
        return lp2;
    }
    case FL_H8F_HP24: {
        float lp2, bp2, hp2;
        fl_h8_svf_step_f32(hp, c->g2, c->k2, c->a1_2, c->a2_2, c->a3_2, ic1_b, ic2_b, &lp2, &bp2, &hp2);
        return hp2;
    }
    case FL_H8F_MORPH_LP_HP: {
        float m = c->morph_m;
        float om = 1.0f - m;
        return (om * om) * lp + (2.0f * om * m) * bp + (m * m) * hp;
    }
    default: return v0;
    }
}

/* ZDF 4-Pole 24 dB Ladder Filter with ADAA2 Drive Saturation */
static inline float fl_h8_flt2_ladder_run_ch(uint8_t mode, float G, float G2, float G3, float inv_den,
                                             float k_lad, float drv, float drv_comp,
                                             float x_in, float *s, float adaa[4])
{
    if (mode == FL_H8_FLT2_BYPASS) return x_in;
    float u_in = (drv > 1.01f) ? (fl_h8_softclip_adaa2_4f(x_in * drv, adaa) * drv_comp) : x_in;
    u_in *= (1.0f + 0.25f * k_lad);
    float S = (G3 * s[0] + G2 * s[1] + G * s[2] + s[3]) * (1.0f - G);
    float u = flm_clampf((u_in - k_lad * S) * inv_den, -2.5f, 2.5f);
    float y0, y1, y2, y3;
    {
        float v = G * (u - s[0]);  y0 = v + s[0]; s[0] = flm_flush(y0 + v);
        v = G * (y0 - s[1]); y1 = v + s[1]; s[1] = flm_flush(y1 + v);
        v = G * (y1 - s[2]); y2 = v + s[2]; s[2] = flm_flush(y2 + v);
        v = G * (y2 - s[3]); y3 = v + s[3]; s[3] = flm_flush(y3 + v);
    }
    switch (mode) {
    case FL_H8_FLT2_LP12: return y1;
    case FL_H8_FLT2_HP24: return u - 4.0f * y0 + 6.0f * y1 - 4.0f * y2 + y3;
    case FL_H8_FLT2_BP24: return 4.0f * (y1 - 2.0f * y2 + y3);
    case FL_H8_FLT2_LP24:
    default:              return y3;
    }
}

static inline void fl_h8_finish_sample(
    fl_h8_voice_state_t *x, const fl_h8_flt1_coeff_t *flt1_c,
    uint8_t flt2_mode, float f2_G, float f2_G2, float f2_G3, float f2_inv_den,
    float f2_k, float f2_drv, float f2_comp,
    uint8_t flt_route, uint8_t cfg_flt_mix, float flt_mix01,
    uint32_t os_n, int has_stereo, float gain_f, float amp_cur, float fade_f,
    const float lo_os_l[2], const float lo_os_r[2],
    const float hi_os_l[2], const float hi_os_r[2],
    float *out_l, float *out_r)
{
    float sig_l = (os_n == 2u ? flm_hiir_2x_down(&x->hiir, lo_os_l[0], lo_os_l[1]) : lo_os_l[0]) * gain_f;
    if (!has_stereo && flt_route != FL_H8_FLT_SPLIT_OP_03_47) {
        float f1_l = fl_h8_flt1_run_ch(flt1_c, sig_l, &x->svf1_ic1_l, &x->svf1_ic2_l,
                                       &x->svf2_ic1_l, &x->svf2_ic2_l, x->comb_l, x->comb_w);
        float out_s_l;
        if (flt_route == FL_H8_FLT_PARALLEL && flt2_mode != FL_H8_FLT2_BYPASS) {
            float f2_l = fl_h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                  f2_drv, f2_comp, sig_l, x->flt2_s_l, x->flt2_adaa_l);
            out_s_l = (1.0f - flt_mix01) * f1_l + flt_mix01 * f2_l;
        } else if (flt_route == FL_H8_FLT_SERIES && flt2_mode != FL_H8_FLT2_BYPASS) {
            float f2_l = fl_h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                  f2_drv, f2_comp, f1_l, x->flt2_s_l, x->flt2_adaa_l);
            out_s_l = f1_l + (f2_l - f1_l) * flt_mix01;
        } else {
            out_s_l = f1_l;
        }
        x->comb_w = (uint8_t)((x->comb_w + 1u) & (FL_H8_COMB_LEN - 1u));
        float dc_l = out_s_l - x->dc_x_l + 0.997f * x->dc_y_l;
        x->dc_x_l = out_s_l; x->dc_y_l = flm_flush(dc_l);
        float yl = fl_h8_soft_knee_f32(dc_l * amp_cur, 0.72f) * fade_f;
        *out_l += yl;
        *out_r += yl;
    } else {
        float sig_r = (os_n == 2u ? flm_hiir_2x_down(&x->hiir_r, lo_os_r[0], lo_os_r[1]) : lo_os_r[0]) * gain_f;
        float out_s_l, out_s_r;
        if (flt_route == FL_H8_FLT_SPLIT_OP_03_47) {
            float hi_l = (os_n == 2u ? flm_hiir_2x_down(&x->hiir_hi_l, hi_os_l[0], hi_os_l[1]) : hi_os_l[0]) * gain_f;
            float hi_r = (os_n == 2u ? flm_hiir_2x_down(&x->hiir_hi_r, hi_os_r[0], hi_os_r[1]) : hi_os_r[0]) * gain_f;
            float f1_l = fl_h8_flt1_run_ch(flt1_c, sig_l, &x->svf1_ic1_l, &x->svf1_ic2_l,
                                           &x->svf2_ic1_l, &x->svf2_ic2_l, x->comb_l, x->comb_w);
            float f1_r = fl_h8_flt1_run_ch(flt1_c, sig_r, &x->svf1_ic1_r, &x->svf1_ic2_r,
                                           &x->svf2_ic1_r, &x->svf2_ic2_r, x->comb_r, x->comb_w);
            float f2_l = fl_h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                  f2_drv, f2_comp, hi_l, x->flt2_s_l, x->flt2_adaa_l);
            float f2_r = fl_h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                  f2_drv, f2_comp, hi_r, x->flt2_s_r, x->flt2_adaa_r);
            float m_sp = (cfg_flt_mix == 0u) ? 0.5f : flt_mix01;
            out_s_l = 2.0f * ((1.0f - m_sp) * f1_l + m_sp * f2_l);
            out_s_r = 2.0f * ((1.0f - m_sp) * f1_r + m_sp * f2_r);
        } else if (flt_route == FL_H8_FLT_PARALLEL && flt2_mode != FL_H8_FLT2_BYPASS) {
            float f1_l = fl_h8_flt1_run_ch(flt1_c, sig_l, &x->svf1_ic1_l, &x->svf1_ic2_l,
                                           &x->svf2_ic1_l, &x->svf2_ic2_l, x->comb_l, x->comb_w);
            float f1_r = fl_h8_flt1_run_ch(flt1_c, sig_r, &x->svf1_ic1_r, &x->svf1_ic2_r,
                                           &x->svf2_ic1_r, &x->svf2_ic2_r, x->comb_r, x->comb_w);
            float f2_l = fl_h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                  f2_drv, f2_comp, sig_l, x->flt2_s_l, x->flt2_adaa_l);
            float f2_r = fl_h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                  f2_drv, f2_comp, sig_r, x->flt2_s_r, x->flt2_adaa_r);
            out_s_l = (1.0f - flt_mix01) * f1_l + flt_mix01 * f2_l;
            out_s_r = (1.0f - flt_mix01) * f1_r + flt_mix01 * f2_r;
        } else {
            float f1_l = fl_h8_flt1_run_ch(flt1_c, sig_l, &x->svf1_ic1_l, &x->svf1_ic2_l,
                                           &x->svf2_ic1_l, &x->svf2_ic2_l, x->comb_l, x->comb_w);
            float f1_r = fl_h8_flt1_run_ch(flt1_c, sig_r, &x->svf1_ic1_r, &x->svf1_ic2_r,
                                           &x->svf2_ic1_r, &x->svf2_ic2_r, x->comb_r, x->comb_w);
            if (flt_route == FL_H8_FLT_SERIES && flt2_mode != FL_H8_FLT2_BYPASS) {
                float f2_l = fl_h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                      f2_drv, f2_comp, f1_l, x->flt2_s_l, x->flt2_adaa_l);
                float f2_r = fl_h8_flt2_ladder_run_ch(flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                                      f2_drv, f2_comp, f1_r, x->flt2_s_r, x->flt2_adaa_r);
                out_s_l = f1_l + (f2_l - f1_l) * flt_mix01;
                out_s_r = f1_r + (f2_r - f1_r) * flt_mix01;
            } else {
                out_s_l = f1_l;
                out_s_r = f1_r;
            }
        }
        x->comb_w = (uint8_t)((x->comb_w + 1u) & (FL_H8_COMB_LEN - 1u));
        float dc_l = out_s_l - x->dc_x_l + 0.997f * x->dc_y_l;
        x->dc_x_l = out_s_l; x->dc_y_l = flm_flush(dc_l);
        float dc_r = out_s_r - x->dc_x_r + 0.997f * x->dc_y_r;
        x->dc_x_r = out_s_r; x->dc_y_r = flm_flush(dc_r);
        *out_l += fl_h8_soft_knee_f32(dc_l * amp_cur, 0.72f) * fade_f;
        *out_r += fl_h8_soft_knee_f32(dc_r * amp_cur, 0.72f) * fade_f;
    }
}

static inline void fl_hyper8_render_f32(const fl_h8_render_cfg_t *cfg,
                                        const fl_h8_frame_in_t *in,
                                        fl_h8_voice_io_t *vio,
                                        float *op_pre_ws,
                                        uint32_t op_pre_stride,
                                        float *out_l, float *out_r, uint32_t n)
{
    uint32_t i, k;
    fl_h8_voice_state_t *x;
    fl_audio_ftz_state_t ftz;

    if (!cfg || !in || !vio || !vio->vs || !op_pre_ws || !out_l || !out_r || n == 0u || op_pre_stride < n * 2u)
        return;

    ftz = fl_audio_ftz_enter();
    x = vio->vs;

    float fs = in->fs;
    float inv_fs = 1.0f / fs;
    uint32_t fs_u = (uint32_t)fs;
    float vel01 = in->vel01;

    /* 1. 5 Assignable Group DAHDSRs (Envelopes 8..12) */
    float grp_flt1_oct = 0.0f, grp_flt2_oct = 0.0f;
    float grp_pitch_st = 0.0f, grp_fm_mod = 0.0f;
    float grp_morph_mod = 0.0f, grp_pan_mod = 0.0f;
    for (k = 0u; k < FL_H8_GRP_ENV_N; k++) {
        const fl_h8_grp_env_t *ge = &cfg->grp_env[k];
        if (ge->dst == FL_H8G_DST_NONE || ge->amt == 0) {
            x->grp_g[k] = 0.0f;
            continue;
        }
        uint8_t adsr_g[4] = { ge->atk, ge->dec, ge->sus, ge->rel };
        int32_t eq15 = fl_h8_dahdsr_step(&x->grp_env[k], &x->grp_st[k], &x->grp_tmr[k],
                                         adsr_g, ge->delay, ge->hold, 0u, 0u, 0u, in->gate,
                                         fs_u, in->block_ctl, cfg->env_lin_fn, cfg->env_exp_fn);
        float ev = (float)eq15 * (1.0f / 32768.0f);
        if (ge->vel_sens)
            ev *= 1.0f - ((float)ge->vel_sens * (1.0f / 127.0f)) * (1.0f - vel01);
        x->grp_g[k] = ev;
        float val = ev * ((float)ge->amt * (1.0f / 63.0f));
        switch (ge->dst) {
        case FL_H8G_DST_FLT1_CUT:   grp_flt1_oct  += val * 4.0f;  break;
        case FL_H8G_DST_FLT2_CUT:   grp_flt2_oct  += val * 4.0f;  break;
        case FL_H8G_DST_PITCH:      grp_pitch_st  += val * 12.0f; break;
        case FL_H8G_DST_FM_DEPTH:   grp_fm_mod    += val * 1.25f; break;
        case FL_H8G_DST_FOLD_MORPH: grp_morph_mod += val * 0.50f; break;
        case FL_H8G_DST_PAN_WIDTH:  grp_pan_mod   += val * 1.00f; break;
        default: break;
        }
    }

    /* 2. 3 Per-Voice Polyphonic LFOs (incl. 8-Step Step-LFO) */
    float lfo_flt1_oct = 0.0f, lfo_flt2_oct = 0.0f;
    float lfo_pitch_st = 0.0f, lfo_fm_mod = 0.0f;
    float lfo_morph_mod = 0.0f, lfo_pw_mod = 0.0f, lfo_amp_mod = 0.0f;
    float dt_blk = (float)n * inv_fs;
    for (k = 0u; k < FL_H8_LFO_N; k++) {
        const fl_h8_lfo_t *lf = &cfg->lfo[k];
        if (lf->dst == FL_H8L_DST_NONE || lf->depth == 0) {
            x->lfo_val[k] = 0.0f;
            continue;
        }
        float hz = 0.05f * flm_exp2f((float)lf->rate * (9.12f / 127.0f));
        float nph = x->lfo_ph[k] + hz * dt_blk;
        if (nph >= 1.0f) {
            nph -= flm_floorf(nph);
            x->lfo_prev[k] = x->lfo_sh[k];
            x->lfo_rnd[k] = x->lfo_rnd[k] * 1664525u + 1013904223u;
            x->lfo_sh[k] = ((float)(int32_t)(x->lfo_rnd[k] >> 16) - 32768.0f) * (1.0f / 32768.0f);
        }
        x->lfo_ph[k] = nph;
        if (lf->fade_in == 0u) {
            x->lfo_fade[k] = 1.0f;
        } else {
            float fade_s = 0.02f + ((float)lf->fade_in * (1.0f / 127.0f)) * 3.98f;
            x->lfo_fade[k] = flm_minf(1.0f, x->lfo_fade[k] + dt_blk / fade_s);
        }
        float raw = fl_h8_lfo_eval_shape(lf, cfg->lfo3_step, nph, x->lfo_sh[k], x->lfo_prev[k]);
        float val = raw * ((float)lf->depth * (1.0f / 63.0f)) * x->lfo_fade[k];
        x->lfo_val[k] = val;
        switch (lf->dst) {
        case FL_H8L_DST_FLT1_CUT: lfo_flt1_oct  += val * 3.0f;  break;
        case FL_H8L_DST_FLT2_CUT: lfo_flt2_oct  += val * 3.0f;  break;
        case FL_H8L_DST_PITCH:    lfo_pitch_st  += val * 2.0f;  break;
        case FL_H8L_DST_FM_DEPTH: lfo_fm_mod    += val * 0.85f; break;
        case FL_H8L_DST_MORPH:    lfo_morph_mod += val * 0.50f; break;
        case FL_H8L_DST_PW_SYNC:  lfo_pw_mod    += val * 48.0f; break;
        case FL_H8L_DST_AMP:      lfo_amp_mod   += val * 0.45f; break;
        default: break;
        }
    }

    /* 3. Resolve Mod Matrix & Carrier Gains (supporting per-voice MORPH modulation) */
    float fm_depth_mul = flm_clampf(1.0f + grp_fm_mod + lfo_fm_mod, 0.0f, 3.0f);
    float shp_mod = in->has_mod ? flm_clampf(((float)((in->mod_shape - (64 << 8)) >> 8) + (float)(in->mod_cutoff >> 8)) * (1.0f / 64.0f), -0.92f, 0.98f) : 0.0f;
    float mod_scale = flm_clampf((1.0f + shp_mod) * fm_depth_mul, 0.0f, 3.5f);
    float morph_mod_tot = grp_morph_mod + lfo_morph_mod;

    float amt_f[FL_H8_NOP][FL_H8_NOP];
    float outg_f[FL_H8_NOP];
    uint8_t n_mod[FL_H8_NOP];
    uint8_t src_mod[FL_H8_NOP][FL_H8_NOP];
    float self_fb_pm[FL_H8_NOP];

    if (flm_fabsf(morph_mod_tot) > 1e-3f && !cfg->active_custom) {
        float morph01 = flm_clampf((float)cfg->e_cache[1] * (1.0f / 127.0f) + morph_mod_tot, 0.0f, 1.0f);
        float m_pos = morph01 * (float)(FL_H8_MORPH_SLOTS - 1u);
        uint32_t sl0 = (uint32_t)m_pos;
        if (sl0 >= FL_H8_MORPH_SLOTS - 1u) sl0 = FL_H8_MORPH_SLOTS - 2u;
        float frac = m_pos - (float)sl0;
        uint32_t a0 = cfg->morph_algs[sl0] % FL_H8_NALG;
        uint32_t a1 = cfg->morph_algs[sl0 + 1u] % FL_H8_NALG;
        float modk = (float)flm_clampi((int32_t)cfg->e_cache[2], 0, 127) * (1.0f / 64.0f);
        float fbk = (float)flm_clampi((int32_t)cfg->e_cache[3], -64, 63);
        for (k = 0u; k < FL_H8_NOP; k++) {
            float c0 = ((FL_H8_ALGS[a0][8] >> k) & 1u) ? 100.0f : (float)cfg->direct_out[k];
            float c1 = ((FL_H8_ALGS[a1][8] >> k) & 1u) ? 100.0f : (float)cfg->direct_out[k];
            outg_f[k] = flm_clampf((c0 + (c1 - c0) * frac) * (1.0f / 127.0f), 0.0f, 1.0f);
            n_mod[k] = 0u;
            self_fb_pm[k] = 0.0f;
            uint32_t s;
            uint8_t alg_mask = (uint8_t)(FL_H8_ALGS[a0][k] | FL_H8_ALGS[a1][k]);
            if (alg_mask || cfg->active_custom) {
                for (s = 0u; s < FL_H8_NOP; s++) {
                    if (!((alg_mask >> s) & 1u) && cfg->mat[k][s] == 0u)
                        continue;
                    float w0 = ((FL_H8_ALGS[a0][k] >> s) & 1u) ? (s == k ? 46.0f : 96.0f) : 0.0f;
                    float w1 = ((FL_H8_ALGS[a1][k] >> s) & 1u) ? (s == k ? 46.0f : 96.0f) : 0.0f;
                    float w = w0 + (w1 - w0) * frac;
                    if (cfg->mat[k][s]) w = 0.5f * (w + (float)cfg->mat[k][s]);
                    if (s == k) {
                        if (w > 0.0f) self_fb_pm[k] = flm_clampf(w + fbk, 0.0f, 140.0f) * (1.0f / 256.0f);
                    } else {
                        w *= modk;
                        if (w > 0.5f) {
                            src_mod[k][n_mod[k]] = (uint8_t)s;
                            amt_f[k][n_mod[k]++] = flm_clampf(w * 2.5f * (1.0f / 256.0f) * mod_scale, 0.0f, 3.2f);
                        }
                    }
                }
            }
        }
    } else {
        for (k = 0u; k < FL_H8_NOP; k++) {
            outg_f[k] = (float)cfg->outg[k] * (1.0f / 32512.0f);
            n_mod[k] = 0u;
            self_fb_pm[k] = 0.0f;
            uint32_t j;
            for (j = 0u; j < cfg->n_src[k]; j++) {
                uint32_t s = cfg->src[k][j];
                if (s == k) {
                    self_fb_pm[k] = (float)cfg->amt[k][j] * (1.0f / 256.0f);
                } else {
                    src_mod[k][n_mod[k]] = (uint8_t)s;
                    amt_f[k][n_mod[k]++] = (float)cfg->amt[k][j] * (1.0f / 256.0f) * mod_scale;
                }
            }
        }
    }

    /* 4. 8 Operator DAHDSRs + Per-Op Key-Scaling, Stereo Pan & Phase Increments */
    int all_pan_zero = (cfg->v2_flags & 1u) ? 0 : 1;
    if (all_pan_zero) {
        for (k = 0u; k < FL_H8_NOP; k++)
            if (cfg->op[k].pan != 0u) { all_pan_zero = 0; break; }
    }
    float pan_width = flm_clampf(1.0f + grp_pan_mod, 0.0f, 2.0f);

    float pitch_st_tot = grp_pitch_st + lfo_pitch_st;
    float pitch_mul = (flm_fabsf(pitch_st_tot) > 1e-4f)
                    ? flm_exp2f(flm_clampf(pitch_st_tot * (1.0f / 12.0f), -4.0f, 4.0f))
                    : 1.0f;
    uint32_t base_inc = in->base_inc;
    float semi_c4 = in->note - 60.0f;

    float g0_f[FL_H8_NOP], dg_f[FL_H8_NOP], dt_os[FL_H8_NOP], pan_l[FL_H8_NOP], pan_r[FL_H8_NOP];
    uint32_t inc_os_u32[FL_H8_NOP], inc_1x_u32[FL_H8_NOP];
    uint8_t band_s[FL_H8_NOP];
    uint32_t act = 0u;
    int has_stereo = 0;
    float inv_n = 1.0f / (float)n;

    for (k = 0u; k < FL_H8_NOP; k++) {
        const fl_h8_op_t *op = &cfg->op[k];
        int32_t e_q15 = fl_h8_dahdsr_step(&vio->env[k], &vio->st[k], &vio->env_tmr[k],
                                          cfg->adsr[k], op->delay, op->hold,
                                          op->env_loop, op->env_quant, op->dec_shape,
                                          in->gate, fs_u, in->block_ctl,
                                          cfg->env_lin_fn, cfg->env_exp_fn);

        int32_t lv = (int32_t)op->level;
        if (outg_f[k] <= 0.01f) lv += cfg->elvl_bias;
        float g = (float)cfg->op_lvl_lut[flm_clampi(lv, 0, 127)] * (1.0f / 32768.0f);
        g *= (float)e_q15 * (1.0f / 32768.0f);
        if (op->vel_sens) {
            float vs_w = (outg_f[k] > 0.01f) ? 0.22f : 0.85f;
            g *= 1.0f - ((float)op->vel_sens * (1.0f / 127.0f)) * (1.0f - vel01) * vs_w;
        }
        if (op->kbd_scale != 0)
            g *= flm_exp2f(flm_clampf((float)op->kbd_scale * (1.0f / 64.0f) * (semi_c4 * (1.0f / 12.0f)) * 0.5f, -3.0f, 1.5f));

        g0_f[k] = x->g_f[k];
        dg_f[k] = (g - g0_f[k]) * inv_n;
        x->g_f[k] = g;
        vio->g[k] = (int32_t)(g * 32768.0f);

        if (all_pan_zero) {
            pan_l[k] = 1.0f;
            pan_r[k] = 1.0f;
        } else {
            float pan_norm = flm_clampf(0.5f + (((float)op->pan - 64.0f) * (1.0f / 63.0f)) * 0.5f * pan_width, 0.0f, 1.0f);
            float ang = pan_norm * (0.5f * FLM_PI);
            pan_l[k] = flm_cosf(ang) * 1.41421356f;
            pan_r[k] = flm_sinf(ang) * 1.41421356f;
            if (outg_f[k] > 0.001f && flm_fabsf(pan_l[k] - pan_r[k]) > 1e-3f)
                has_stereo = 1;
        }

        uint32_t inc_1x;
        if (cfg->mode[k] & 0x80u) {
            float f_hz = 25.0f * flm_exp2f((float)op->coarse * 0.28f + (float)op->fine * 0.0028f);
            f_hz = flm_clampf(f_hz * pitch_mul, 10.0f, fs * 0.42f);
            inc_1x = (uint32_t)((f_hz * inv_fs) * 4294967296.0f);
        } else {
            double r_tot = ((double)base_inc * (double)cfg->ratio[k] / 65536.0) * (double)pitch_mul;
            if (r_tot > (double)0x7FFFFFFFu) r_tot = (double)0x7FFFFFFFu;
            inc_1x = (uint32_t)r_tot;
        }
        inc_1x_u32[k] = inc_1x;
        inc_os_u32[k] = inc_1x >> 1;
        dt_os[k] = flm_clampf((float)inc_os_u32[k] * (1.0f / 4294967296.0f), 1e-6f, 0.44f);
        band_s[k] = cfg->mip_band_fn ? cfg->mip_band_fn(inc_os_u32[k]) : 0u;

        if (g0_f[k] > 1e-5f || g > 1e-5f) {
            act |= (1u << k);
        } else {
            vio->ph[k] += inc_1x * n;
            x->y1_f[k] = 0.0f;
            x->y2_f[k] = 0.0f;
        }
    }

    /* Prune unreachable non-carrier operators and choose 1x vs 2x oversampling */
    float kfb_norm = cfg->kfb_norm;
    {
        uint32_t used = 0u, pass;
        for (k = 0u; k < FL_H8_NOP; k++)
            if (outg_f[k] > 0.001f) used |= (1u << k);
        for (pass = 0u; pass < 3u; pass++) {
            for (k = 0u; k < FL_H8_NOP; k++) {
                if ((used >> k) & 1u) {
                    uint32_t j;
                    for (j = 0u; j < n_mod[k]; j++)
                        used |= (1u << src_mod[k][j]);
                }
            }
        }
        if (kfb_norm > 0.0f) used = 0xFFu;
        act &= used;
    }

    /* Compact provably-zero modulation edges (preserves sync slot 0) */
    for (k = 0u; k < FL_H8_NOP; k++) {
        if (!((act >> k) & 1u) || (cfg->mode[k] & 7u) == FL_H8M_SYNC)
            continue;
        uint8_t nw = 0u;
        for (uint32_t j = 0u; j < n_mod[k]; j++) {
            uint32_t q = src_mod[k][j];
            if (flm_fabsf(amt_f[k][j]) > 1e-7f && (((act >> q) & 1u) || x->y1_f[q] != 0.0f)) {
                src_mod[k][nw] = (uint8_t)q;
                amt_f[k][nw] = amt_f[k][j];
                nw++;
            }
        }
        n_mod[k] = nw;
    }

    uint32_t os_n = 1u;
    if (kfb_norm > 0.0f) os_n = 2u;
    for (k = 0u; k < FL_H8_NOP; k++) {
        if ((act >> k) & 1u) {
            uint32_t md = cfg->mode[k] & 7u;
            if (md == FL_H8M_FM || (md == FL_H8M_PM && n_mod[k] > 0u) || md >= FL_H8M_PW ||
                self_fb_pm[k] > 0.0f || cfg->op[k].fb_amt > 0u) {
                os_n = 2u;
                break;
            }
        }
    }
    if (os_n == 1u) {
        for (k = 0u; k < FL_H8_NOP; k++) {
            inc_os_u32[k] = inc_1x_u32[k];
            dt_os[k] = flm_clampf((float)inc_1x_u32[k] * (1.0f / 4294967296.0f), 1e-6f, 0.44f);
            band_s[k] = cfg->mip_band_fn ? cfg->mip_band_fn(inc_1x_u32[k]) : 0u;
        }
    }

    /* 5. Dual Filter Coefficients (FLT1 12 Modes + FLT2 ZDF 24 dB Ladder) */
    float env01 = (float)vio->env[0] * (1.0f / 16777216.0f);
    float m_cut_oct = in->has_mod ? ((float)(in->mod_cutoff >> 8) * (1.0f / 32.0f)) : 0.0f;
    float c1_raw = (float)cfg->flt_cut * (1.0f / 127.0f);
    float c2_raw = (float)cfg->flt2_cut * (1.0f / 127.0f);
    if (!x->flt_slew_init) {
        x->f1_cut_prev = c1_raw;
        x->f2_cut_prev = c2_raw;
        x->flt_slew_init = 1u;
    } else {
        x->f1_cut_prev += 0.45f * (c1_raw - x->f1_cut_prev);
        x->f2_cut_prev += 0.45f * (c2_raw - x->f2_cut_prev);
    }

    fl_h8_flt1_coeff_t flt1_c;
    fl_h8_flt1_calc(cfg->flt_mode,
                    x->f1_cut_prev,
                    flm_clampf((float)cfg->flt_res * (1.0f / 127.0f), 0.0f, 0.92f),
                    ((float)cfg->flt_env * (1.0f / 127.0f)) * env01 * 4.0f,
                    m_cut_oct + grp_flt1_oct + lfo_flt1_oct,
                    fs, &flt1_c);

    uint8_t flt2_mode = (uint8_t)(cfg->flt2_mode % FL_H8_FLT2_N);
    float f2_G = 0.0f, f2_G2 = 0.0f, f2_G3 = 0.0f, f2_inv_den = 1.0f, f2_k = 0.0f, f2_drv = 1.0f, f2_comp = 1.0f;
    if (flt2_mode != FL_H8_FLT2_BYPASS) {
        float c2_norm = x->f2_cut_prev;
        float e2_oct  = ((float)cfg->flt2_env * (1.0f / 127.0f)) * env01 * 4.2f;
        float fc2 = flm_clampf(110.0f * flm_exp2f(flm_clampf(c2_norm * 7.2f + e2_oct + m_cut_oct + grp_flt2_oct + lfo_flt2_oct, 0.0f, 8.2f)),
                               45.0f, fs * 0.42f);
        float g2 = flm_tanf(FLM_PI * fc2 * inv_fs);
        f2_G  = g2 / (1.0f + g2);
        f2_G2 = f2_G * f2_G;
        f2_G3 = f2_G2 * f2_G;
        float f2_G4 = f2_G3 * f2_G;
        f2_k  = 3.85f * flm_clampf((float)cfg->flt2_res * (1.0f / 127.0f), 0.0f, 0.96f);
        f2_inv_den = 1.0f / (1.0f + f2_k * f2_G4);
        f2_drv = 1.0f + 2.8f * ((float)cfg->flt2_drive * (1.0f / 127.0f));
        f2_comp = 1.0f / (1.0f + 0.36f * (f2_drv - 1.0f));
    }

    uint8_t flt_route = (uint8_t)(cfg->flt_route % FL_H8_FLT_ROUTE_N);
    float flt_mix01 = (float)cfg->flt_mix * (1.0f / 127.0f);
    if (flt_route == FL_H8_FLT_SERIES && cfg->flt_mix == 0u)
        flt_mix01 = 1.0f;

    float pw_eff = flm_clampf((float)cfg->pw_bias + lfo_pw_mod, 0.0f, 127.0f);
    float amp0 = in->amp0;
    float amp1 = in->amp1;
    float d_amp = (amp1 - amp0) * inv_n;
    float vfs_scale = in->vfs_scale;
    float lfo_amp_mul = flm_clampf(1.0f + lfo_amp_mod, 0.05f, 1.45f);
    float gain_f = cfg->gain_f;

    /* Precompute block-constant per-operator feedback, wavetable pointers & modulation scaling */
    uint8_t has_fb[FL_H8_NOP];
    float fb_drv_k[FL_H8_NOP], fb_gain_k[FL_H8_NOP], mod_taper_k[FL_H8_NOP], inv_dt_os[FL_H8_NOP], nyq_bl_k[FL_H8_NOP];
    const int16_t *wt_ptr[FL_H8_NOP];
    for (k = 0u; k < FL_H8_NOP; k++) {
        uint8_t fba = cfg->op[k].fb_amt;
        uint32_t wv = cfg->wave[k];
        if (self_fb_pm[k] > 0.0f || fba > 0u || kfb_norm > 0.0f) {
            float op_fb01 = (float)fba * (1.0f / 127.0f);
            float nyq_taper = (dt_os[k] > 0.06f) ? flm_clampf((0.40f - dt_os[k]) / 0.34f, 0.14f, 1.0f) : 1.0f;
            float fg = (self_fb_pm[k] + op_fb01 * 0.88f + kfb_norm * 0.55f) * nyq_taper;
            has_fb[k] = (fg > 1e-6f) ? 1u : 0u;
            fb_drv_k[k]  = 1.0f + 2.4f * op_fb01 + 1.4f * kfb_norm;
            fb_gain_k[k] = fg;
        } else {
            has_fb[k] = 0u;
            fb_drv_k[k] = 1.0f;
            fb_gain_k[k] = 0.0f;
        }
        mod_taper_k[k] = (dt_os[k] > 0.08f) ? flm_clampf((0.42f - dt_os[k]) / 0.34f, 0.15f, 1.0f) : 1.0f;
        inv_dt_os[k] = 1.0f / dt_os[k];
        wt_ptr[k] = (cfg->ext_wt && wv >= FL_H8_EXT_WT_OFF && wv < FL_H8W_N &&
                     (wv < FL_H8W_NOISE_LP || wv > FL_H8W_NOISE_VELV))
                  ? cfg->ext_wt[wv - FL_H8_EXT_WT_OFF] : NULL;
        nyq_bl_k[k] = (dt_os[k] > 0.05f && (cfg->mode[k] & 7u) != FL_H8M_FM)
                    ? flm_clampf((dt_os[k] - 0.05f) * 3.8f, 0.0f, 0.88f) : 0.0f;
    }

    float fade_f = 1.0f, fade_df = 0.0f;
    if (x->fade_pos < x->fade_len && x->fade_len > 0u) {
        float inv_fl = 1.0f / (float)x->fade_len;
        fade_f = (float)x->fade_pos * inv_fl;
        fade_df = inv_fl;
    }

    /* 6. Per-Sample 1x/2x Oversampled Synthesis + Stereo Dual Filter + Clean Headroom */
    FL_ALIGN16 float outg_l[FL_H8_NOP];
    FL_ALIGN16 float outg_r[FL_H8_NOP];
    FL_ALIGN16 float g_cur_a[FL_H8_NOP];
    FL_ALIGN16 float dg_a[FL_H8_NOP];
    FL_ALIGN16 float y_a[FL_H8_NOP];
    uint8_t is_pre[FL_H8_NOP];
    uint32_t total_os = n * os_n;

    for (k = 0u; k < FL_H8_NOP; k++) {
        outg_l[k] = has_stereo ? (outg_f[k] * pan_l[k]) : outg_f[k];
        outg_r[k] = has_stereo ? (outg_f[k] * pan_r[k]) : outg_f[k];
        g_cur_a[k] = g0_f[k];
        dg_a[k] = dg_f[k];
        y_a[k] = 0.0f;
        is_pre[k] = 0u;
    }

    /* Topological feedforward DAG SIMD pre-render (k = 7 down to 0) */
    uint32_t pre_mask = 0u;
    const fl_f32x4_t v_dg_step_os2 = { 0.0f, 0.0f, 1.0f, 1.0f };
    const fl_f32x4_t v_dg_step_os1 = { 0.0f, 1.0f, 2.0f, 3.0f };
    const fl_f32x4_t v_dg_step = (os_n == 2u) ? v_dg_step_os2 : v_dg_step_os1;
    const float dg_adv_mul = (os_n == 2u) ? 2.0f : 4.0f;

    for (k = FL_H8_NOP; k-- > 0;) {
        if (!((act >> k) & 1u) || has_fb[k] || (cfg->mode[k] & 7u) != FL_H8M_PM)
            continue;
        const int16_t *T = wt_ptr[k];
        const uint32_t wv = cfg->wave[k];
        const int is_va_pre = (!in->ws_on && (wv == FL_H8W_SAW || wv == FL_H8W_SQR ||
                                              wv == FL_H8W_TRI || wv == FL_H8W_PULSE));
        if (!T && wv != FL_H8W_SINE && !is_va_pre)
            continue;
        int deps_ok = 1;
        for (uint32_t j = 0u; j < n_mod[k]; j++) {
            uint32_t q = src_mod[k][j];
            if (!(q > k && is_pre[q])) { deps_ok = 0; break; }
        }
        if (!deps_ok)
            continue;

        uint32_t ph_u = vio->ph[k];
        uint32_t inc_u = inc_os_u32[k];
        float g_k = g0_f[k];
        float dg_k = dg_f[k];
        float nbl = nyq_bl_k[k];
        float mod_k = 0.48f * mod_taper_k[k];
        uint32_t nm = n_mod[k];
        float *pre_k = op_pre_ws + (size_t)k * (size_t)op_pre_stride;
        uint32_t idx = 0u;
        is_pre[k] = 1u;
        pre_mask |= (1u << k);

        fl_f32x4_t v_gk = fl_vfma4(fl_vsplat4(dg_k), v_dg_step, fl_vsplat4(g_k));
        const fl_f32x4_t v_dg4 = fl_vsplat4(dg_k * dg_adv_mul);

        if (!T && wv == FL_H8W_SINE) {
            const float inv_u32 = 1.0f / 4294967296.0f;
            const float dt_s = (float)inc_u * inv_u32;
            float ph01 = (float)ph_u * inv_u32;
            const fl_f32x4_t v_ph_off = { 0.0f, dt_s, 2.0f * dt_s, 3.0f * dt_s };
            if (nm == 0u) {
                for (; idx + 4u <= total_os; idx += 4u) {
                    fl_f32x4_t v_ph = fl_vadd4(fl_vsplat4(ph01), v_ph_off);
                    fl_vstoreu4(&pre_k[idx], fl_vmul4(fl_vsin_turns4(v_ph), v_gk));
                    v_gk = fl_vadd4(v_gk, v_dg4);
                    ph01 += 4.0f * dt_s;
                    if (ph01 >= 1.0f) ph01 -= flm_floorf(ph01);
                }
            } else {
                const fl_f32x4_t v_mod_k = fl_vsplat4(mod_k);
                for (; idx + 4u <= total_os; idx += 4u) {
                    fl_f32x4_t v_acc = fl_vsplat4(0.0f);
                    for (uint32_t j = 0u; j < nm; j++) {
                        uint32_t q = src_mod[k][j];
                        const float *pre_q = op_pre_ws + (size_t)q * (size_t)op_pre_stride;
                        v_acc = fl_vfma4(fl_vloadu4(&pre_q[idx]), fl_vsplat4(amt_f[k][j]), v_acc);
                    }
                    fl_f32x4_t v_ph = fl_vfma4(v_acc, v_mod_k, fl_vadd4(fl_vsplat4(ph01), v_ph_off));
                    fl_vstoreu4(&pre_k[idx], fl_vmul4(fl_vsin_turns4(v_ph), v_gk));
                    v_gk = fl_vadd4(v_gk, v_dg4);
                    ph01 += 4.0f * dt_s;
                    if (ph01 >= 1.0f) ph01 -= flm_floorf(ph01);
                }
            }
            for (; idx < total_os; idx++) {
                float acc = 0.0f;
                for (uint32_t j = 0u; j < nm; j++) {
                    uint32_t q = src_mod[k][j];
                    acc += op_pre_ws[(size_t)q * (size_t)op_pre_stride + idx] * amt_f[k][j];
                }
                uint32_t ii = (os_n == 2u) ? (idx >> 1) : idx;
                pre_k[idx] = flm_sin_turns(ph01 + acc * mod_k) * (g_k + dg_k * (float)ii);
                ph01 += dt_s;
            }
        } else if (is_va_pre) {
            const float inv_u32 = 1.0f / 4294967296.0f;
            const float dt_f = dt_os[k];
            const fl_f32x4_t v_dt = fl_vsplat4(dt_f);
            const fl_f32x4_t v_idt = fl_vsplat4(inv_dt_os[k]);
            const fl_f32x4_t v_one = fl_vsplat4(1.0f);
            const fl_f32x4_t v_half = fl_vsplat4(0.5f);
            const fl_f32x4_t v_mod_u32 = fl_vsplat4(mod_k * 4294967296.0f);
            const int blep_ok = (dt_f > 0.0f && dt_f < 0.5f);
            uint32_t p_cur = ph_u;
            for (; idx + 4u <= total_os; idx += 4u) {
                uint32_t p0 = p_cur, p1 = p0 + inc_u, p2 = p1 + inc_u, p3 = p2 + inc_u;
                p_cur = p3 + inc_u;
                if (nm > 0u) {
                    fl_f32x4_t v_acc = fl_vsplat4(0.0f);
                    for (uint32_t j = 0u; j < nm; j++) {
                        uint32_t q = src_mod[k][j];
                        const float *pre_q = op_pre_ws + (size_t)q * (size_t)op_pre_stride;
                        v_acc = fl_vfma4(fl_vloadu4(&pre_q[idx]), fl_vsplat4(amt_f[k][j]), v_acc);
                    }
                    FL_ALIGN16 float pm_off[4];
                    fl_vstore4(pm_off, fl_vmul4(v_acc, v_mod_u32));
                    p0 += (uint32_t)(int32_t)pm_off[0];
                    p1 += (uint32_t)(int32_t)pm_off[1];
                    p2 += (uint32_t)(int32_t)pm_off[2];
                    p3 += (uint32_t)(int32_t)pm_off[3];
                }
                FL_ALIGN16 float ph_v[4] = { (float)p0 * inv_u32, (float)p1 * inv_u32,
                                             (float)p2 * inv_u32, (float)p3 * inv_u32 };
                fl_f32x4_t v_p1 = fl_vload4(ph_v);
                fl_f32x4_t v_w;
                if (wv == FL_H8W_SAW) {
                    v_w = fl_vfma4(fl_vsplat4(2.0f), v_p1, fl_vsplat4(-1.0f));
                    if (blep_ok) v_w = fl_vsub4(v_w, fl_h8_polyblep4_f32(v_p1, v_dt, v_idt));
                } else if (wv == FL_H8W_SQR) {
                    v_w = fl_vselect_gt4(v_half, v_p1, v_one, fl_vsplat4(-1.0f));
                    if (blep_ok) {
                        FL_ALIGN16 float ph2_v[4] = {
                            (float)(p0 + 0x80000000u) * inv_u32,
                            (float)(p1 + 0x80000000u) * inv_u32,
                            (float)(p2 + 0x80000000u) * inv_u32,
                            (float)(p3 + 0x80000000u) * inv_u32
                        };
                        v_w = fl_vadd4(v_w, fl_vsub4(fl_h8_polyblep4_f32(v_p1, v_dt, v_idt),
                                                     fl_h8_polyblep4_f32(fl_vload4(ph2_v), v_dt, v_idt)));
                    }
                } else if (wv == FL_H8W_PULSE) {
                    v_w = fl_vselect_gt4(fl_vsplat4(0.25f), v_p1, fl_vsplat4(0.75f), fl_vsplat4(-0.25f));
                    if (blep_ok) {
                        FL_ALIGN16 float ph2_v[4] = {
                            (float)(p0 + 0xC0000000u) * inv_u32,
                            (float)(p1 + 0xC0000000u) * inv_u32,
                            (float)(p2 + 0xC0000000u) * inv_u32,
                            (float)(p3 + 0xC0000000u) * inv_u32
                        };
                        v_w = fl_vfma4(v_half,
                                       fl_vsub4(fl_h8_polyblep4_f32(v_p1, v_dt, v_idt),
                                                fl_h8_polyblep4_f32(fl_vload4(ph2_v), v_dt, v_idt)),
                                       v_w);
                    }
                    v_w = fl_vmul4(v_w, fl_vsplat4(1.25f));
                } else { /* FL_H8W_TRI */
                    v_w = blep_ok ? fl_h8_tri_blamp4_f32(v_p1, v_dt, v_idt)
                                  : fl_vselect_gt4(v_half, v_p1,
                                                   fl_vfma4(fl_vsplat4(4.0f), v_p1, fl_vsplat4(-1.0f)),
                                                   fl_vfma4(fl_vsplat4(-4.0f), v_p1, fl_vsplat4(3.0f)));
                }
                fl_vstoreu4(&pre_k[idx], fl_vmul4(v_w, v_gk));
                v_gk = fl_vadd4(v_gk, v_dg4);
            }
            for (; idx < total_os; idx++) {
                float acc = 0.0f;
                for (uint32_t j = 0u; j < nm; j++) {
                    uint32_t q = src_mod[k][j];
                    acc += op_pre_ws[(size_t)q * (size_t)op_pre_stride + idx] * amt_f[k][j];
                }
                uint32_t pe = p_cur + (uint32_t)(int32_t)(acc * mod_k * 4294967296.0f);
                float w = fl_h8_wave_slow_f32(wv, pe, dt_f, band_s[k], vio->rnd, &x->n_lp[k],
                                              cfg->legacy_wave_fn, cfg->legacy_wave_ctx);
                uint32_t ii = (os_n == 2u) ? (idx >> 1) : idx;
                pre_k[idx] = w * (g_k + dg_k * (float)ii);
                p_cur += inc_u;
            }
        } else {
            const float inv_s15 = 1.0f / 32768.0f;
            const float inv_u32 = 1.0f / 4294967296.0f;
            const fl_f32x4_t v_inv_s15 = fl_vsplat4(inv_s15);
            const fl_f32x4_t v_mod_u32 = fl_vsplat4(mod_k * 4294967296.0f);
            const fl_f32x4_t v_nbl = fl_vsplat4(nbl);
            uint32_t p_cur = ph_u;
            for (; idx + 4u <= total_os; idx += 4u) {
                uint32_t p0 = p_cur, p1 = p0 + inc_u, p2 = p1 + inc_u, p3 = p2 + inc_u;
                p_cur = p3 + inc_u;
                if (nm > 0u) {
                    fl_f32x4_t v_acc = fl_vsplat4(0.0f);
                    for (uint32_t j = 0u; j < nm; j++) {
                        uint32_t q = src_mod[k][j];
                        const float *pre_q = op_pre_ws + (size_t)q * (size_t)op_pre_stride;
                        v_acc = fl_vfma4(fl_vloadu4(&pre_q[idx]), fl_vsplat4(amt_f[k][j]), v_acc);
                    }
                    FL_ALIGN16 float pm_off[4];
                    fl_vstore4(pm_off, fl_vmul4(v_acc, v_mod_u32));
                    p0 += (uint32_t)(int32_t)pm_off[0];
                    p1 += (uint32_t)(int32_t)pm_off[1];
                    p2 += (uint32_t)(int32_t)pm_off[2];
                    p3 += (uint32_t)(int32_t)pm_off[3];
                }
                uint32_t j0 = p0 >> 24, j1 = p1 >> 24, j2 = p2 >> 24, j3 = p3 >> 24;
                FL_ALIGN16 float a_v[4] = { (float)T[j0], (float)T[j1], (float)T[j2], (float)T[j3] };
                FL_ALIGN16 float b_v[4] = { (float)T[(j0 + 1u) & 255u], (float)T[(j1 + 1u) & 255u],
                                            (float)T[(j2 + 1u) & 255u], (float)T[(j3 + 1u) & 255u] };
                FL_ALIGN16 float mu_v[4] = { (float)((p0 >> 9) & 0x7FFFu) * inv_s15,
                                             (float)((p1 >> 9) & 0x7FFFu) * inv_s15,
                                             (float)((p2 >> 9) & 0x7FFFu) * inv_s15,
                                             (float)((p3 >> 9) & 0x7FFFu) * inv_s15 };
                fl_f32x4_t va = fl_vload4(a_v);
                fl_f32x4_t vw = fl_vmul4(fl_vfma4(fl_vsub4(fl_vload4(b_v), va), fl_vload4(mu_v), va), v_inv_s15);
                if (nbl > 0.0f) {
                    FL_ALIGN16 float sph[4] = { (float)p0 * inv_u32, (float)p1 * inv_u32,
                                                (float)p2 * inv_u32, (float)p3 * inv_u32 };
                    fl_f32x4_t vs = fl_vsin_turns4(fl_vload4(sph));
                    vw = fl_vfma4(v_nbl, fl_vsub4(vs, vw), vw);
                }
                fl_vstoreu4(&pre_k[idx], fl_vmul4(vw, v_gk));
                v_gk = fl_vadd4(v_gk, v_dg4);
            }
            for (; idx < total_os; idx++) {
                float acc = 0.0f;
                for (uint32_t j = 0u; j < nm; j++) {
                    uint32_t q = src_mod[k][j];
                    acc += op_pre_ws[(size_t)q * (size_t)op_pre_stride + idx] * amt_f[k][j];
                }
                uint32_t pe = p_cur + (uint32_t)(int32_t)(acc * mod_k * 4294967296.0f);
                uint32_t jj0 = pe >> 24;
                uint32_t jj1 = (jj0 + 1u) & 255u;
                float mu = (float)((pe >> 9) & 0x7FFFu) * inv_s15;
                float a = (float)T[jj0];
                float w = (a + ((float)T[jj1] - a) * mu) * inv_s15;
                if (nbl > 0.0f) {
                    float s = flm_sin_turns((float)pe * inv_u32);
                    w += nbl * (s - w);
                }
                uint32_t ii = (os_n == 2u) ? (idx >> 1) : idx;
                pre_k[idx] = w * (g_k + dg_k * (float)ii);
                p_cur += inc_u;
            }
        }
        vio->ph[k] = ph_u + inc_u * total_os;
    }

    const int all_pre = ((act & ~pre_mask) == 0u);
    if (all_pre) {
        /* Vectorized chunked carrier reduction when all active ops were SIMD pre-rendered */
        uint8_t car_lo[FL_H8_NOP], car_hi[FL_H8_NOP];
        uint32_t n_car_lo = 0u, n_car_hi = 0u;
        const int is_split = (flt_route == FL_H8_FLT_SPLIT_OP_03_47);
        for (k = 0u; k < FL_H8_NOP; k++) {
            if (!is_pre[k]) continue;
            if (flm_fabsf(outg_l[k]) > 1e-7f || flm_fabsf(outg_r[k]) > 1e-7f) {
                if (is_split && k >= 4u) car_hi[n_car_hi++] = (uint8_t)k;
                else car_lo[n_car_lo++] = (uint8_t)k;
            }
        }
        float amp_cur_b = amp0;
        const float vfs_lfo = vfs_scale * lfo_amp_mul;
        for (uint32_t blk_off = 0u; blk_off < n; blk_off += 64u) {
            uint32_t blk_n = n - blk_off;
            if (blk_n > 64u) blk_n = 64u;
            uint32_t blk_os = blk_n * os_n;
            uint32_t os_off = blk_off * os_n;
            FL_ALIGN16 float m_ll[128], m_lr[128], m_hl[128], m_hr[128];
            uint32_t t = 0u;
            for (; t + 4u <= blk_os; t += 4u) {
                fl_f32x4_t v_ll = fl_vsplat4(0.0f);
                fl_f32x4_t v_lr = fl_vsplat4(0.0f);
                for (uint32_t c = 0u; c < n_car_lo; c++) {
                    uint32_t ck = car_lo[c];
                    fl_f32x4_t v_s = fl_vloadu4(&op_pre_ws[(size_t)ck * (size_t)op_pre_stride + os_off + t]);
                    v_ll = fl_vfma4(v_s, fl_vsplat4(outg_l[ck]), v_ll);
                    if (has_stereo) v_lr = fl_vfma4(v_s, fl_vsplat4(outg_r[ck]), v_lr);
                }
                fl_vstore4(&m_ll[t], v_ll);
                if (has_stereo) fl_vstore4(&m_lr[t], v_lr);
                if (is_split) {
                    fl_f32x4_t v_hl = fl_vsplat4(0.0f);
                    fl_f32x4_t v_hr = fl_vsplat4(0.0f);
                    for (uint32_t c = 0u; c < n_car_hi; c++) {
                        uint32_t ck = car_hi[c];
                        fl_f32x4_t v_s = fl_vloadu4(&op_pre_ws[(size_t)ck * (size_t)op_pre_stride + os_off + t]);
                        v_hl = fl_vfma4(v_s, fl_vsplat4(outg_l[ck]), v_hl);
                        if (has_stereo) v_hr = fl_vfma4(v_s, fl_vsplat4(outg_r[ck]), v_hr);
                    }
                    fl_vstore4(&m_hl[t], v_hl);
                    if (has_stereo) fl_vstore4(&m_hr[t], v_hr);
                }
            }
            for (; t < blk_os; t++) {
                float sl = 0.0f, sr = 0.0f;
                for (uint32_t c = 0u; c < n_car_lo; c++) {
                    uint32_t ck = car_lo[c];
                    float sv = op_pre_ws[(size_t)ck * (size_t)op_pre_stride + os_off + t];
                    sl += sv * outg_l[ck];
                    if (has_stereo) sr += sv * outg_r[ck];
                }
                m_ll[t] = sl;
                if (has_stereo) m_lr[t] = sr;
                if (is_split) {
                    float hl = 0.0f, hr = 0.0f;
                    for (uint32_t c = 0u; c < n_car_hi; c++) {
                        uint32_t ck = car_hi[c];
                        float sv = op_pre_ws[(size_t)ck * (size_t)op_pre_stride + os_off + t];
                        hl += sv * outg_l[ck];
                        if (has_stereo) hr += sv * outg_r[ck];
                    }
                    m_hl[t] = hl;
                    if (has_stereo) m_hr[t] = hr;
                }
            }
            for (uint32_t j = 0u; j < blk_n; j++) {
                uint32_t oi = blk_off + j;
                uint32_t ti = j * os_n;
                float amp_cur = amp_cur_b * vfs_lfo;
                amp_cur_b += d_amp;
                fl_h8_finish_sample(x, &flt1_c, flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                                    f2_drv, f2_comp, flt_route, cfg->flt_mix, flt_mix01,
                                    os_n, has_stereo, gain_f, amp_cur, fade_f,
                                    &m_ll[ti], has_stereo ? &m_lr[ti] : &m_ll[ti],
                                    &m_hl[ti], has_stereo ? &m_hr[ti] : &m_hl[ti],
                                    &out_l[oi], &out_r[oi]);
                if (fade_df > 0.0f) {
                    fade_f += fade_df;
                    if (fade_f >= 1.0f) { fade_f = 1.0f; fade_df = 0.0f; }
                }
            }
        }
        /* Restore exact end-of-block y1_f / y2_f state for next block */
        for (k = 0u; k < FL_H8_NOP; k++) {
            if (is_pre[k]) {
                const float *pre_k = op_pre_ws + (size_t)k * (size_t)op_pre_stride;
                if (total_os >= 2u) {
                    x->y2_f[k] = flm_clampf(pre_k[total_os - 2u], -1.5f, 1.5f);
                    x->y1_f[k] = flm_clampf(pre_k[total_os - 1u], -1.5f, 1.5f);
                } else {
                    x->y2_f[k] = x->y1_f[k];
                    x->y1_f[k] = flm_clampf(pre_k[0], -1.5f, 1.5f);
                }
            } else {
                x->y2_f[k] = (total_os >= 2u) ? 0.0f : x->y1_f[k];
                x->y1_f[k] = 0.0f;
            }
        }
        if (x->fade_pos < x->fade_len) {
            uint32_t np_pos = (uint32_t)x->fade_pos + n;
            x->fade_pos = (np_pos > x->fade_len) ? x->fade_len : (uint16_t)np_pos;
        }
        fl_audio_ftz_leave(ftz);
        return;
    }

    const fl_f32x4_t v_ol0 = fl_vload4(&outg_l[0]);
    const fl_f32x4_t v_ol1 = fl_vload4(&outg_l[4]);
    const fl_f32x4_t v_or0 = fl_vload4(&outg_r[0]);
    const fl_f32x4_t v_or1 = fl_vload4(&outg_r[4]);
    const fl_f32x4_t v_dg0 = fl_vload4(&dg_a[0]);
    const fl_f32x4_t v_dg1 = fl_vload4(&dg_a[4]);
    const fl_f32x4_t v_y_lo = fl_vsplat4(-1.5f);
    const fl_f32x4_t v_y_hi = fl_vsplat4(1.5f);
    fl_f32x4_t v_g0 = fl_vload4(&g_cur_a[0]);
    fl_f32x4_t v_g1 = fl_vload4(&g_cur_a[4]);

    for (i = 0u; i < n; i++) {
        float lo_os_l[2] = {0.0f, 0.0f}, lo_os_r[2] = {0.0f, 0.0f};
        float hi_os_l[2] = {0.0f, 0.0f}, hi_os_r[2] = {0.0f, 0.0f};
        uint32_t os;

        if (i > 0u) {
            v_g0 = fl_vadd4(v_g0, v_dg0);
            v_g1 = fl_vadd4(v_g1, v_dg1);
            fl_vstore4(&g_cur_a[0], v_g0);
            fl_vstore4(&g_cur_a[4], v_g1);
        }

        for (os = 0u; os < os_n; os++) {
            uint32_t os_idx = i * os_n + os;

            for (k = FL_H8_NOP; k-- > 0;) {
                if (!((act >> k) & 1u)) {
                    y_a[k] = 0.0f;
                    continue;
                }
                if (is_pre[k]) {
                    y_a[k] = op_pre_ws[(size_t)k * (size_t)op_pre_stride + os_idx];
                    continue;
                }
                uint32_t ph_u = vio->ph[k];
                uint32_t md = cfg->mode[k] & 7u;
                float acc = 0.0f;
                float sb = 0.0f;
                float dt_eval = dt_os[k];
                uint32_t ph_eval = ph_u;
                uint32_t j;

                for (j = 0u; j < n_mod[k]; j++) {
                    uint32_t q = src_mod[k][j];
                    float in_q = (q > k) ? y_a[q] : x->y1_f[q];
                    acc += in_q * amt_f[k][j];
                }

                /* ADAA2 Per-Op Self-Feedback + Kernel Cross-Feedback */
                if (has_fb[k]) {
                    float self_s = 0.5f * (x->y1_f[k] + x->y2_f[k]);
                    float fb_raw = self_s;
                    if (kfb_norm > 0.0f)
                        fb_raw = 0.75f * self_s + 0.25f * x->y1_f[k ^ 1u];
                    acc += fl_h8_softclip_adaa2_4f(fb_raw * fb_drv_k[k], x->fb_adaa[k]) * fb_gain_k[k];
                }

                if (md == FL_H8M_FM) {
                    float dt_inst = flm_clampf(dt_os[k] * (1.0f + acc * 1.15f * mod_taper_k[k]), -0.45f, 0.45f);
                    dt_eval = flm_fabsf(dt_inst);
                    vio->ph[k] = ph_u + (uint32_t)(int32_t)(dt_inst * 4294967296.0f);
                } else if (md == FL_H8M_SYNC) {
                    uint32_t m_q = n_mod[k] ? src_mod[k][0] : k;
                    float m_sig = (m_q > k) ? y_a[m_q] : x->y1_f[m_q];
                    if (n_mod[k] && m_sig >= 0.0f && x->sync_prev[k] < 0.0f) {
                        float denom = m_sig - x->sync_prev[k];
                        float frac = (denom > 1e-6f) ? flm_clampf(m_sig / denom, 0.0f, 1.0f) : 0.0f;
                        float rem = 1.0f - frac;
                        float ph_aft = dt_os[k] * frac;
                        float ph01 = (float)ph_u * (1.0f / 4294967296.0f);
                        uint32_t ph_bef_u = (uint32_t)(fl_h8_wrap01_f32(ph01 - ph_aft) * 4294967296.0f);
                        float step = fl_h8_wave_eval_f32(cfg->wave[k], 0u, dt_os[k], band_s[k], vio->rnd, &x->n_lp[k],
                                                         cfg->ext_wt, cfg->legacy_wave_fn, cfg->legacy_wave_ctx)
                                   - fl_h8_wave_eval_f32(cfg->wave[k], ph_bef_u, dt_os[k], band_s[k], vio->rnd, &x->n_lp[k],
                                                         cfg->ext_wt, cfg->legacy_wave_fn, cfg->legacy_wave_ctx);
                        sb = -0.5f * step * (rem * rem);
                        ph_u = (uint32_t)(ph_aft * 4294967296.0f);
                        ph_eval = ph_u;
                    }
                    x->sync_prev[k] = m_sig;
                    vio->ph[k] = ph_u + inc_os_u32[k];
                } else if (md >= FL_H8M_PW && md <= FL_H8M_PD3) {
                    float ph01 = (float)ph_u * (1.0f / 4294967296.0f);
                    ph_eval = (uint32_t)(fl_h8_warp_phase_f32(md, ph01, acc, pw_eff, dt_os[k], inv_dt_os[k]) * 4294967296.0f);
                    vio->ph[k] = ph_u + inc_os_u32[k];
                } else {
                    ph_eval = ph_u + (uint32_t)(int32_t)(acc * (0.48f * 4294967296.0f) * mod_taper_k[k]);
                    vio->ph[k] = ph_u + inc_os_u32[k];
                }

                float w;
                if (in->ws_on && md != FL_H8M_FM) {
                    float w0 = fl_h8_wave_eval_f32((uint32_t)(in->ws0 % FL_H8W_N), ph_eval, dt_eval, band_s[k],
                                                    vio->rnd, &x->n_lp[k], cfg->ext_wt, cfg->legacy_wave_fn, cfg->legacy_wave_ctx);
                    float w1 = fl_h8_wave_eval_f32((uint32_t)(in->ws1 % FL_H8W_N), ph_eval, dt_eval, band_s[k],
                                                    vio->rnd, &x->n_lp[k], cfg->ext_wt, cfg->legacy_wave_fn, cfg->legacy_wave_ctx);
                    w = w0 + in->wmu * (w1 - w0);
                } else {
                    const int16_t *T = wt_ptr[k];
                    if (T && md != FL_H8M_FM) {
                        uint32_t i0 = ph_eval >> 24;
                        uint32_t i1 = (i0 + 1u) & 255u;
                        float mu = (float)((ph_eval >> 9) & 0x7FFFu) * (1.0f / 32768.0f);
                        float a = (float)T[i0];
                        w = (a + ((float)T[i1] - a) * mu) * (1.0f / 32768.0f);
                        if (nyq_bl_k[k] > 0.0f) {
                            float s = flm_sin_pi((float)(int32_t)ph_eval * (FLM_TAU * (1.0f / 4294967296.0f)));
                            w += nyq_bl_k[k] * (s - w);
                        }
                    } else if (cfg->wave[k] == FL_H8W_SINE) {
                        w = flm_sin_pi((float)(int32_t)ph_eval * (FLM_TAU * (1.0f / 4294967296.0f)));
                    } else {
                        w = fl_h8_wave_eval_f32(cfg->wave[k], ph_eval, dt_eval, band_s[k], vio->rnd, &x->n_lp[k],
                                                cfg->ext_wt, cfg->legacy_wave_fn, cfg->legacy_wave_ctx);
                    }
                }
                if (sb != 0.0f)
                    w = flm_clampf(w + sb, -1.0f, 1.0f);

                y_a[k] = w * g_cur_a[k];
            }

            /* 4-lane SIMD state shift + clamp and stereo carrier reductions */
            fl_f32x4_t vy0 = fl_vload4(&y_a[0]);
            fl_f32x4_t vy1 = fl_vload4(&y_a[4]);
            fl_vstoreu4(&x->y2_f[0], fl_vloadu4(&x->y1_f[0]));
            fl_vstoreu4(&x->y2_f[4], fl_vloadu4(&x->y1_f[4]));
            fl_vstoreu4(&x->y1_f[0], fl_vclamp4(vy0, v_y_lo, v_y_hi));
            fl_vstoreu4(&x->y1_f[4], fl_vclamp4(vy1, v_y_lo, v_y_hi));

            float ll = fl_vhsum4(fl_vmul4(vy0, v_ol0));
            float hl = fl_vhsum4(fl_vmul4(vy1, v_ol1));

            if (flt_route == FL_H8_FLT_SPLIT_OP_03_47) {
                lo_os_l[os] = ll;
                hi_os_l[os] = hl;
                if (has_stereo) {
                    lo_os_r[os] = fl_vhsum4(fl_vmul4(vy0, v_or0));
                    hi_os_r[os] = fl_vhsum4(fl_vmul4(vy1, v_or1));
                } else {
                    lo_os_r[os] = ll;
                    hi_os_r[os] = hl;
                }
            } else {
                lo_os_l[os] = ll + hl;
                if (has_stereo) {
                    lo_os_r[os] = fl_vhsum4(fl_vmul4(vy0, v_or0)) + fl_vhsum4(fl_vmul4(vy1, v_or1));
                } else {
                    lo_os_r[os] = lo_os_l[os];
                }
            }
        }

        float amp_cur = (amp0 + d_amp * (float)i) * vfs_scale * lfo_amp_mul;
        fl_h8_finish_sample(x, &flt1_c, flt2_mode, f2_G, f2_G2, f2_G3, f2_inv_den, f2_k,
                            f2_drv, f2_comp, flt_route, cfg->flt_mix, flt_mix01,
                            os_n, has_stereo, gain_f, amp_cur, fade_f,
                            lo_os_l, lo_os_r, hi_os_l, hi_os_r, &out_l[i], &out_r[i]);
        if (fade_df > 0.0f) {
            fade_f += fade_df;
            if (fade_f >= 1.0f) { fade_f = 1.0f; fade_df = 0.0f; }
        }
    }
    if (x->fade_pos < x->fade_len) {
        uint32_t np_pos = (uint32_t)x->fade_pos + n;
        x->fade_pos = (np_pos > x->fade_len) ? x->fade_len : (uint16_t)np_pos;
    }
    fl_audio_ftz_leave(ftz);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_HYPER8_KERNEL_H */
