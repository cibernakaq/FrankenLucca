/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance synthesis kernel: #51 PHYS 2 (WGUIDE)
 * Polyphonic Extended Physical Modeling Waveguide + Modal + Ocarina +
 * Electro-Charango + Electric Guitar Amp/Cab + Yaybahar Coil-Spring Membrane.
 * Zero dependency on core.h, dsp_float.h, ul_dsp_compat.h, or any GPL shell;
 * zero mutable static/global variables. */
#ifndef FL_ORIG_WGUIDE_KERNEL_H
#define FL_ORIG_WGUIDE_KERNEL_H

#include "../fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_WG_POLY       16u
#define FL_WG_DLEN       960u
#define FL_WG_ECHAR_DLEN (FL_WG_DLEN / 2u) /* 480 + 480 dual-course strings (~92 Hz floor) */
#define FL_WG_SYM_N      512u

enum {
    FL_WG_BOW = 0,
    FL_WG_JET,
    FL_WG_PLK,
    FL_WG_BAR,
    FL_WG_OCARINA,
    FL_WG_EGTR,
    FL_WG_ECHAR,
    FL_WG_MOD_N
};

/* Mirror of ul_sartic_cfg_t flags/techniques for pure zero-GPL callers */
enum {
    FL_WG_SART_PICK_ALT    = 0u,
    FL_WG_SART_FINGERSTYLE = 1u,
    FL_WG_SART_PALM_MUTE   = 2u,
    FL_WG_SART_STRUM_DU    = 3u,
    FL_WG_SART_RASGUEO     = 4u,
    FL_WG_SART_LEGATO_HP   = 5u,
    FL_WG_SART_SLIDE_GLISS = 6u,
    FL_WG_SART_PINCH_HARM  = 7u,
    FL_WG_SART_NAT_HARM    = 8u,
    FL_WG_SART_TREM_DEAD   = 9u
};

#define FL_WG_SART_FLAG_LATCH    (1u << 0)
#define FL_WG_SART_FLAG_AT_PM    (1u << 1)
#define FL_WG_SART_FLAG_MW_PINCH (1u << 2)

typedef struct {
    uint8_t tech;
    uint8_t pick_pos;
    uint8_t depth;
    uint8_t flags;
    uint8_t stroke_tog;
    uint8_t oneshot;
    uint8_t pick_override;
    uint8_t pad_;
} fl_wg_sartic_cfg_t;

#if !defined(__PI32V2__)
#define FL_WG_BAR_MODES  8u
#define FL_WG_BODY_MODES 6u
#else
#define FL_WG_BAR_MODES  4u
#define FL_WG_BODY_MODES 3u
#endif

/* Group int64_t fields together to avoid alignment padding so sizeof(fl_wg_mem_t)
 * stays strictly within Felucca's 34816 B ENG_MEM_PART budget on 64-bit hosts. */
typedef struct {
    int64_t  adaa_loop_F1;
    int64_t  adaa_out_F1;
    int32_t  ap_x[3], ap_y[3];
    int32_t  lp_z, dc_x, dc_y;
    int32_t  jet_lp;
#if !defined(__PI32V2__)
    union {
        int32_t bar_s1[FL_WG_BAR_MODES];
        float   bar_f1[FL_WG_BAR_MODES];
    };
    union {
        int32_t bar_s2[FL_WG_BAR_MODES];
        float   bar_f2[FL_WG_BAR_MODES];
    };
#else
    int32_t  bar_s1[FL_WG_BAR_MODES], bar_s2[FL_WG_BAR_MODES];
#endif
    int32_t  nz_lp, nz_hp;
    uint32_t wp, ex_rem, rng;
    uint32_t oca_age, oca_vib_ph;
    int32_t  oca_scoop;
    int32_t  adaa_loop_x1;
    int32_t  adaa_out_x1;
#if !defined(__PI32V2__)
    float    th_s1, th_s2;
    float    body_shelf;
#endif
    int16_t  slide_c;
    uint16_t rasg_tm;
    uint8_t  rasg_left;
    uint8_t  eff_tech;
} fl_wg_voice_t;

typedef struct {
    int16_t       dl[FL_WG_POLY][FL_WG_DLEN];
    fl_wg_voice_t vst[FL_WG_POLY];
    int16_t       sym[FL_WG_SYM_N];
    uint32_t      sym_wp;
    int32_t       body_b1[FL_WG_BODY_MODES], body_b2[FL_WG_BODY_MODES];
    int32_t       sym_lp;
    uint32_t      tail_env;
} fl_wg_mem_t;

#if !defined(__PI32V2__)
#define FL_WG_YB_SP1_N     1852u /* ~42.0 ms helical spring @ 44.1 kHz */
#define FL_WG_YB_SP2_N     2249u /* ~51.0 ms asymmetric coil spring */
#define FL_WG_YB_AP_STAGES 12u   /* 12 stretched AP stages/spring (24 total) */
#define FL_WG_YB_AP_D      4u    /* 4-sample inner stretch -> ~30-45 ms chirp < 3 kHz */
#define FL_WG_YB_MEM_MODES 6u    /* 6-mode circular Bessel + wood frame-drum radiator */

typedef struct {
    float    dl1[FL_WG_YB_SP1_N];
    float    dl2[FL_WG_YB_SP2_N];
    float    ap1[FL_WG_YB_AP_STAGES][FL_WG_YB_AP_D];
    float    ap2[FL_WG_YB_AP_STAGES][FL_WG_YB_AP_D];
    float    lp1, lp2;
    float    dc_x1, dc_y1, dc_x2, dc_y2;
    float    mem_re[FL_WG_YB_MEM_MODES];
    float    mem_im[FL_WG_YB_MEM_MODES];
    float    env_prev;
    uint16_t wp1, wp2;
    uint8_t  ap_idx;
    uint8_t  last_preset;
    uint8_t  last_eng;
    uint8_t  inited;
} fl_wg_yb_spring_t;

static inline void fl_wg_yb_spring_reset(fl_wg_yb_spring_t *ys, uint8_t eng, uint8_t preset)
{
    if (!ys) return;
    memset(ys, 0, sizeof(*ys));
    ys->last_eng = eng;
    ys->last_preset = preset;
    ys->inited = 1u;
}
#endif

static inline uint32_t fl_wg_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline int32_t fl_wg_sine_i(uint32_t ph)
{
    float s = flm_sin_turns((float)ph * (1.0f / 4294967296.0f));
    return flm_clampi((int32_t)(s * 32767.0f), -32767, 32767);
}

static inline int32_t fl_wg_softclip_i(int32_t y)
{
    float xf = (float)y * (1.0f / 32768.0f);
    float t = flm_tanhf(xf);
    return flm_clampi((int32_t)(t * 32767.0f), -32767, 32767);
}

static inline int32_t fl_wg_soft_knee(int32_t y, int32_t k)
{
    int32_t a = y < 0 ? -y : y;
    if (a <= k) {
        return y;
    }
    a = k + (fl_wg_softclip_i((a - k) * 2) >> 1);
    return y < 0 ? -a : a;
}

static inline int32_t fl_wg_fe_t(int32_t n_44k, float fs)
{
    if (fs <= 1000.0f) {
        return n_44k;
    }
    return (int32_t)((float)n_44k * (fs * (1.0f / 44100.0f)) + 0.5f);
}

static inline int32_t fl_wg_hermite4_q15(int32_t f, int32_t y0, int32_t y1, int32_t y2, int32_t y3)
{
    int32_t c1 = (y2 - y0) >> 1;
    int32_t c2 = y0 - ((5 * y1) >> 1) + 2 * y2 - (y3 >> 1);
    int32_t c3 = ((y3 - y0) >> 1) + ((3 * (y1 - y2)) >> 1);
    int32_t r = (int32_t)((((int64_t)c3 * f >> 15) + c2) * f >> 15) + c1;
    return y1 + (int32_t)(((int64_t)r * f) >> 15);
}

static inline int32_t fl_wg_softclip_adaa1(int32_t x, int32_t *x1, int64_t *F1_io)
{
#if !defined(__PI32V2__)
    double xd = (double)x * (1.0 / 32768.0);
    double x1d = (double)(*x1) * (1.0 / 32768.0);
    double ax = xd < 0.0 ? -xd : xd;
    double ax1 = x1d < 0.0 ? -x1d : x1d;
    double Fx = (ax < 1.5) ? (xd * xd * (0.5 - (1.0 / 27.0) * xd * xd)) : (ax - 0.5625);
    double F1 = (ax1 < 1.5) ? (x1d * x1d * (0.5 - (1.0 / 27.0) * x1d * x1d)) : (ax1 - 0.5625);
    double dx = xd - x1d;
    double yd;
    if ((dx < 0.0 ? -dx : dx) < 1e-3) {
        double m = 0.5 * (xd + x1d);
        double am = m < 0.0 ? -m : m;
        yd = (am >= 1.5) ? (m < 0.0 ? -1.0 : 1.0) : (m * (1.0 - (4.0 / 27.0) * m * m));
    } else {
        yd = (Fx - F1) / dx;
    }
    *x1 = x;
    *F1_io = (int64_t)(Fx * 32768.0 * 32768.0);
    return flm_clampi((int32_t)(yd >= 0.0 ? (yd * 32768.0 + 0.5) : (yd * 32768.0 - 0.5)), -32767, 32767);
#else
    int32_t ax = x < 0 ? -x : x;
    int64_t Fx;
    int32_t dx = x - *x1;
    int32_t y;
    if (ax < 49152) {
        int64_t x2 = (int64_t)x * x;
        int64_t x2_15 = x2 >> 15;
        Fx = (x2 >> 1) - (x2_15 * x2_15) / 27;
    } else {
        Fx = ((int64_t)(ax - 18432)) << 15;
    }
    if (dx > -64 && dx < 64) {
        int32_t m = (x + *x1) >> 1;
        int32_t am = m < 0 ? -m : m;
        if (am >= 49152) {
            y = m < 0 ? -32767 : 32767;
        } else {
            int64_t m2_15 = ((int64_t)m * m) >> 15;
            int32_t m3 = (int32_t)((m2_15 * m) >> 15);
            y = m - ((m3 * 4) / 27);
        }
    } else {
        y = (int32_t)((Fx - *F1_io) / dx);
    }
    *x1 = x;
    *F1_io = Fx;
    return flm_clampi(y, -32767, 32767);
#endif
}

static inline int32_t fl_wg_bow_pump(int32_t y_ac, int32_t target_amp, int32_t drive)
{
    int32_t ay = y_ac < 0 ? -y_ac : y_ac;
    int32_t norm = (ay * 128) / (target_amp > 256 ? target_amp : 256);
    int32_t denom = 256 + ((norm * norm) >> 6);
    int32_t pump = (y_ac * drive) / (denom > 32 ? denom : 32);
    int32_t bite = ((y_ac * (ay - (target_amp >> 2))) >> 17);
    return flm_clampi(pump + (bite >> 2), -12000, 12000);
}

static inline uint8_t fl_wg_effective_tech(const fl_wg_sartic_cfg_t *sart, uint32_t mw_val, uint32_t at_val)
{
    if (!sart) {
        return FL_WG_SART_PICK_ALT;
    }
    if ((sart->flags & FL_WG_SART_FLAG_AT_PM) && at_val >= 82u) {
        return FL_WG_SART_PALM_MUTE;
    }
    if ((sart->flags & FL_WG_SART_FLAG_MW_PINCH) && mw_val >= 96u) {
        return FL_WG_SART_PINCH_HARM;
    }
    return sart->tech;
}

static inline uint32_t fl_wg_freq_to_inc(float freq_hz, float fs)
{
    if (fs < 1000.0f) {
        fs = 44100.0f;
    }
    if (freq_hz < 1.0f) {
        freq_hz = 1.0f;
    }
    float ratio = freq_hz / fs;
    if (ratio > 0.48f) {
        ratio = 0.48f;
    }
    return (uint32_t)(ratio * 4294967296.0f);
}

static inline void fl_wg_init(fl_wg_mem_t *wm)
{
    if (wm) {
        memset(wm, 0, sizeof(*wm));
    }
}

static inline void fl_wg_note_on(fl_wg_mem_t *wm, uint32_t vi, const fl_orig_voice_in_t *in,
                                 uint32_t inc_init, uint32_t age, int32_t mw, int32_t at,
                                 fl_wg_sartic_cfg_t *sart)
{
    if (!wm || !in || vi >= FL_WG_POLY) {
        return;
    }
    fl_wg_voice_t *st = &wm->vst[vi];
    int model = flm_clampi((int32_t)in->p[0], 0, FL_WG_MOD_N - 1);
    float fs = (in->sample_rate >= 8000.0f) ? in->sample_rate : 44100.0f;
    uint32_t inc = inc_init ? inc_init : fl_wg_freq_to_inc(in->freq_hz > 0.0f ? in->freq_hz : 220.0f, fs);
    uint8_t sart_t = fl_wg_effective_tech(sart, (uint32_t)flm_clampi(mw, 0, 127), (uint32_t)flm_clampi(at, 0, 127));
    uint8_t stroke_tog = sart ? sart->stroke_tog : 0u;
    uint8_t pick_override = sart ? sart->pick_override : 0u;
    uint8_t pick_pos = sart ? sart->pick_pos : 48u;
    uint8_t sart_oneshot = sart ? sart->oneshot : 0u;
    uint32_t i;

    st->eff_tech = sart_t;
    st->slide_c = (sart_t == FL_WG_SART_SLIDE_GLISS) ? -300 : 0;
    st->rasg_tm = (sart_t == FL_WG_SART_RASGUEO) ? 1u : 0u;
    st->rasg_left = (sart_t == FL_WG_SART_RASGUEO) ? 3u : 0u;
    if (sart) {
        if (sart_t == FL_WG_SART_PICK_ALT || sart_t == FL_WG_SART_STRUM_DU || sart_t == FL_WG_SART_TREM_DEAD) {
            sart->stroke_tog ^= 1u;
            stroke_tog = sart->stroke_tog;
        }
        if (!(sart->flags & FL_WG_SART_FLAG_LATCH) && sart->oneshot) {
            sart->oneshot = 0u;
        }
    }

    st->rng = (age * 2654435761u) ^ ((uint32_t)in->note * 40503u) ^ 0xA55A1234u;
    if (model == FL_WG_ECHAR) {
        int16_t *dl_a = &wm->dl[vi][0];
        int16_t *dl_b = &wm->dl[vi][FL_WG_ECHAR_DLEN];
        int32_t d_q8 = (int32_t)((1ULL << 40) / (inc ? inc : 65536u));
        uint32_t ex_a = (uint32_t)flm_clampi(d_q8 >> 8, 16, (int32_t)(FL_WG_ECHAR_DLEN - 4u));
        int32_t timb = flm_clampi((int32_t)in->p[5], 0, 127);
        int32_t exct = flm_clampi((int32_t)in->p[1], 0, 127);
        int32_t eff_pos = pick_override ? (int32_t)pick_pos : flm_clampi((int32_t)in->p[3], 0, 127);
        if (sart_t == FL_WG_SART_PINCH_HARM) {
            eff_pos = 18;
        } else if (sart_t == FL_WG_SART_NAT_HARM) {
            eff_pos = 64;
        }
        for (i = 0u; i < FL_WG_DLEN; i++) {
            wm->dl[vi][i] >>= 2;
        }
        for (i = 0u; i < 3u; i++) {
            st->ap_x[i] = 0;
            st->ap_y[i] = 0;
        }
        st->adaa_loop_x1 = 0;
        st->adaa_loop_F1 = 0;
        st->adaa_out_x1 = 0;
        st->adaa_out_F1 = 0;
        st->lp_z = 0;
        st->dc_x = 0;
        st->dc_y = 0;
        st->jet_lp = 0;
        for (i = 0u; i < FL_WG_BAR_MODES; i++) {
            st->bar_s1[i] = 0;
            st->bar_s2[i] = 0;
        }
#if !defined(__PI32V2__)
        st->th_s1 = 0.0f;
        st->th_s2 = 0.0f;
        st->body_shelf = 0.0f;
        for (i = 0u; i < FL_WG_BAR_MODES; i++) {
            st->bar_f1[i] = 0.0f;
            st->bar_f2[i] = 0.0f;
        }
#endif
        int32_t b_gain = 215 + exct;
        if (sart_t == FL_WG_SART_FINGERSTYLE || sart_t == FL_WG_SART_LEGATO_HP) {
            b_gain = (b_gain * 3) >> 2;
        } else if (sart_t == FL_WG_SART_PINCH_HARM) {
            b_gain = (b_gain * 5) >> 2;
        }
        int32_t sign_pol = ((sart_t == FL_WG_SART_PICK_ALT || sart_t == FL_WG_SART_STRUM_DU ||
                             sart_t == FL_WG_SART_TREM_DEAD) && stroke_tog) ? -1 : 1;
        int32_t lp_k = (sart_t == FL_WG_SART_FINGERSTYLE || sart_t == FL_WG_SART_PALM_MUTE) ? 460 : (920 + exct * 10);
        uint32_t pos_a = (uint32_t)flm_clampi((eff_pos * (int32_t)ex_a) >> 8, 2, (int32_t)(ex_a - 1u));
        int32_t prev = 0, prev2 = 0;
        for (i = 0u; i < ex_a && i < FL_WG_ECHAR_DLEN; i++) {
            int32_t nz = (int32_t)(fl_wg_rng(&st->rng) & 0xFFFFu) - 32768;
            prev  = prev  + (((nz   - prev)  * lp_k) >> 12);
            prev2 = prev2 + (((prev - prev2) * (lp_k + 220)) >> 12);
            int32_t win = (i >= pos_a && ex_a > pos_a) ? (int32_t)(ex_a - i) : (int32_t)i;
            int32_t env_w = (win < 4) ? (win * 64) : 256;
            int32_t sh = (prev2 * env_w * sign_pol) >> 8;
            int32_t idx = (int32_t)(st->wp % FL_WG_ECHAR_DLEN) - (int32_t)i;
            while (idx < 0) {
                idx += (int32_t)FL_WG_ECHAR_DLEN;
            }
            dl_a[idx] = (int16_t)flm_clampi(dl_a[idx] + ((sh * b_gain) >> 8), -22000, 22000);
        }
        uint32_t b_delay = (uint32_t)(48u + (uint32_t)timb * 2u);
        prev = 0;
        prev2 = 0;
        for (i = 0u; i < ex_a && i < FL_WG_ECHAR_DLEN; i++) {
            int32_t nz = (int32_t)(fl_wg_rng(&st->rng) & 0xFFFFu) - 32768;
            prev  = prev  + (((nz   - prev)  * (lp_k + 160)) >> 12);
            prev2 = prev2 + (((prev - prev2) * (lp_k + 300)) >> 12);
            int32_t win = (i >= pos_a && ex_a > pos_a) ? (int32_t)(ex_a - i) : (int32_t)i;
            int32_t env_w = (win < 4) ? (win * 64) : 256;
            int32_t sh = (prev2 * env_w * -sign_pol) >> 8;
            int32_t idx = (int32_t)((st->wp + b_delay) % FL_WG_ECHAR_DLEN) - (int32_t)i;
            while (idx < 0) {
                idx += (int32_t)FL_WG_ECHAR_DLEN;
            }
            dl_b[idx] = (int16_t)flm_clampi(dl_b[idx] + ((sh * (b_gain - 18)) >> 8), -22000, 22000);
        }
        st->nz_lp = 0;
        st->nz_hp = 0;
        st->ex_rem = (uint32_t)(fs / 13.0f);
        st->oca_age = 0u;
        st->oca_vib_ph = 0u;
        st->oca_scoop = 0;
#if !defined(__PI32V2__)
        st->bar_f1[2] = (float)b_delay;
#endif
        return;
    }
    if (model == FL_WG_OCARINA) {
        int32_t exct = flm_clampi((int32_t)in->p[1], 0, 127);
        int32_t vel = flm_clampi((int32_t)(in->vel_raw > 0.0f ? in->vel_raw : (in->vel * 127.0f)), 1, 127);
        int32_t mag_c = 8 + ((exct * 10 + vel * 4) / 127);
        int32_t jit = (int32_t)(fl_wg_rng(&st->rng) & 7u) - 3;
        int32_t sign = (vel >= 84) ? 1 : -1;
        for (i = 0u; i < 3u; i++) {
            st->ap_x[i] = 0;
            st->ap_y[i] = 0;
        }
        st->adaa_loop_x1 = 0;
        st->adaa_loop_F1 = 0;
        st->adaa_out_x1 = 0;
        st->adaa_out_F1 = 0;
        st->lp_z = 0;
        st->dc_x = 0;
        st->dc_y = 0;
        st->jet_lp = 0;
        for (i = 0u; i < FL_WG_BAR_MODES; i++) {
            st->bar_s1[i] = 0;
            st->bar_s2[i] = 0;
        }
#if !defined(__PI32V2__)
        st->th_s1 = 0.0f;
        st->th_s2 = 0.0f;
        st->body_shelf = 0.0f;
        for (i = 0u; i < FL_WG_BAR_MODES; i++) {
            st->bar_f1[i] = 0.0f;
            st->bar_f2[i] = 0.0f;
        }
#endif
        int32_t seed = 650000 + exct * 3000 + vel * 2000;
        st->bar_s1[0] = ((vi ^ age) & 1u) ? -seed : seed;
        st->bar_s2[0] = 0;
        st->lp_z = (3800 * 3800);
        if (in->p[7] > 0) {
            int32_t symp = flm_clampi((int32_t)in->p[7], 0, 127);
            st->bar_s1[1] = (seed * symp) >> 9;
        }
        st->nz_lp = 0;
        st->nz_hp = 0;
        st->ex_rem = 0u;
        st->oca_age = 0u;
        st->oca_vib_ph = fl_wg_rng(&st->rng);
        st->oca_scoop = sign * flm_clampi(mag_c + jit, 8, 22) * 256;
        return;
    }

    int32_t d_q8 = (int32_t)((1ULL << 40) / (inc ? inc : 65536u));
    uint32_t ex_len = (uint32_t)flm_clampi(d_q8 >> 8, 24, (int32_t)(FL_WG_DLEN - 4u));
    if (model == FL_WG_PLK || model == FL_WG_BAR) {
        for (i = 0u; i < FL_WG_DLEN; i++) {
            wm->dl[vi][i] >>= 2;
        }
    } else {
        int32_t seed_amp = (model == FL_WG_BOW) ? 14000 : 10000;
        for (i = 0u; i < ex_len && i < FL_WG_DLEN; i++) {
            int32_t ramp = (int32_t)((i * 2u * (uint32_t)seed_amp) / (ex_len ? ex_len : 1u)) - seed_amp;
            int32_t nz = (int32_t)(fl_wg_rng(&st->rng) & 4095u) - 2048;
            int32_t idx = (int32_t)st->wp - (int32_t)i;
            while (idx < 0) {
                idx += (int32_t)FL_WG_DLEN;
            }
            wm->dl[vi][idx] = (int16_t)flm_clampi(ramp + nz, -28000, 28000);
        }
    }
    for (i = 0u; i < 3u; i++) {
        st->ap_x[i] = 0;
        st->ap_y[i] = 0;
    }
    st->adaa_loop_x1 = 0;
    st->adaa_loop_F1 = 0;
    st->adaa_out_x1 = 0;
    st->adaa_out_F1 = 0;
    st->lp_z = 0;
    st->dc_x = 0;
    st->dc_y = 0;
    st->jet_lp = 0;
    for (i = 0u; i < FL_WG_BAR_MODES; i++) {
        st->bar_s1[i] = 0;
        st->bar_s2[i] = 0;
    }
#if !defined(__PI32V2__)
    st->th_s1 = 0.0f;
    st->th_s2 = 0.0f;
    st->body_shelf = 0.0f;
    for (i = 0u; i < FL_WG_BAR_MODES; i++) {
        st->bar_f1[i] = 0.0f;
        st->bar_f2[i] = 0.0f;
    }
#endif

    if (model == FL_WG_PLK) {
        st->ex_rem = ex_len;
    } else if (model == FL_WG_BAR) {
        st->ex_rem = (uint32_t)flm_clampi(128 - (int32_t)in->p[1], 16, 160);
    } else if (model == FL_WG_JET) {
        st->ex_rem = (uint32_t)(2800u + (uint32_t)flm_clampi((int32_t)in->p[1], 0, 127) * 16u);
    } else {
        st->ex_rem = 64u;
    }
    st->nz_lp = 0;
    st->nz_hp = 0;
    st->oca_age = 0u;
    st->oca_vib_ph = 0u;
    st->oca_scoop = 0;

    if (model == FL_WG_PLK || model == FL_WG_BAR || model == FL_WG_EGTR) {
        int32_t eff_pos = ((model == FL_WG_PLK || model == FL_WG_EGTR) && pick_override)
                        ? (int32_t)pick_pos : (int32_t)in->p[3];
        if (sart_t == FL_WG_SART_PICK_ALT && (pick_override || sart_oneshot) && stroke_tog) {
            eff_pos = flm_clampi(eff_pos - 18, 4, 124);
        } else if (sart_t == FL_WG_SART_PINCH_HARM) {
            eff_pos = 18;
        } else if (sart_t == FL_WG_SART_NAT_HARM) {
            eff_pos = 64;
        }
        uint32_t pos = (uint32_t)flm_clampi((eff_pos * (int32_t)ex_len) >> 8, 2, (int32_t)(ex_len - 1u));
        int32_t p1 = (int32_t)in->p[1];
        int32_t b_gain = (model == FL_WG_EGTR) ? (190 + ((p1 * 3) >> 2))
                       : (model == FL_WG_PLK)  ? (150 + ((p1 * 3) >> 2))
                                               : (120 + ((p1 * 3) >> 2));
        if (sart_t == FL_WG_SART_LEGATO_HP) {
            b_gain = (b_gain * 5) >> 3;
        } else if (sart_t == FL_WG_SART_FINGERSTYLE) {
            b_gain = (b_gain * 7) >> 3;
        } else if (sart_t == FL_WG_SART_TREM_DEAD) {
            b_gain = (b_gain * 3) >> 2;
        } else if (sart_t == FL_WG_SART_PINCH_HARM) {
            b_gain = (b_gain * 10) >> 3;
        }
        int32_t sign_pol = (((sart_t == FL_WG_SART_PICK_ALT && (pick_override || sart_oneshot)) ||
                             sart_t == FL_WG_SART_STRUM_DU) && stroke_tog) ? -1 : 1;
        int32_t lp_a = (sart_t == FL_WG_SART_FINGERSTYLE || sart_t == FL_WG_SART_PALM_MUTE) ? 380 : (720 + p1 * 10);
        int32_t lp_b = (sart_t == FL_WG_SART_FINGERSTYLE || sart_t == FL_WG_SART_PALM_MUTE) ? 520 : (960 + p1 * 8);
        int32_t prev = 0, prev2 = 0;
        for (i = 0u; i < ex_len && i < FL_WG_DLEN; i++) {
            int32_t nz = (int32_t)(fl_wg_rng(&st->rng) & 0xFFFFu) - 32768;
            prev  = prev  + (((nz   - prev)  * lp_a) >> 12);
            prev2 = prev2 + (((prev - prev2) * lp_b) >> 12);
            int32_t win = (i >= pos && ex_len > pos) ? (int32_t)(ex_len - i) : (int32_t)i;
            int32_t env_w = (win < 4) ? (win * 64) : 256;
            int32_t shaped = (prev2 * env_w * sign_pol) >> 8;
            if (sart_t == FL_WG_SART_NAT_HARM) {
                int32_t ph_h = (int32_t)((i * 256u) / (ex_len ? ex_len : 1u));
                shaped = (shaped >> 2) + ((ph_h & 64) ? 5500 : -5500) / 3;
            }
            int32_t idx = (int32_t)st->wp - (int32_t)i;
            while (idx < 0) {
                idx += (int32_t)FL_WG_DLEN;
            }
            wm->dl[vi][idx] = (int16_t)flm_clampi(wm->dl[vi][idx] + ((shaped * b_gain) >> 8), -18000, 18000);
        }
#if !defined(__PI32V2__)
        if (model == FL_WG_BAR) {
            float vel_f = (float)flm_clampi((int32_t)(in->vel_raw > 0.0f ? in->vel_raw : (in->vel * 127.0f)), 16, 127) * (1.0f / 127.0f);
            float strk = (0.30f + 0.50f * ((float)p1 * (1.0f / 127.0f))) * vel_f;
            for (i = 0u; i < FL_WG_BAR_MODES; i++) {
                float mw_f = 1.0f / (1.0f + 0.45f * (float)i);
                st->bar_f1[i] = strk * mw_f * (i == 0u ? 0.52f : 0.30f);
                st->bar_f2[i] = 0.0f;
            }
        } else if (model == FL_WG_EGTR) {
            for (i = 0u; i < FL_WG_BAR_MODES; i++) {
                st->bar_f1[i] = 0.0f;
                st->bar_f2[i] = 0.0f;
            }
        }
#else
        if (model == FL_WG_BAR) {
            int32_t imp = (11000 * b_gain) >> 7;
            for (i = 0u; i < 4u; i++) {
                st->bar_s1[i] += imp >> (i > 1u ? 1u : 0u);
            }
        }
#endif
    }
}

static inline int32_t fl_wg_oca_tan_q20(uint32_t inc)
{
    uint64_t x = ((uint64_t)inc * 52707179ULL) >> 32;
    if (x > 13421772ULL) {
        x = 13421772ULL;
    }
    uint64_t x2 = (x * x) >> 24;
    uint64_t x3 = (x2 * x) >> 24;
    uint64_t x5 = (x3 * x2) >> 24;
    uint64_t tq24 = x + (x3 / 3ULL) + ((x5 * 2ULL) / 15ULL);
    int32_t g = (int32_t)(tq24 >> 4);
    return g > 16 ? g : 16;
}

static inline void fl_wg_ocarina_render_raw(fl_wg_voice_t *st, uint32_t vi, const fl_orig_voice_in_t *in,
                                            uint32_t inc_base_in, int32_t mod_shape_raw,
                                            int32_t *out_raw, uint32_t n)
{
    float fs = (in->sample_rate >= 8000.0f) ? in->sample_rate : 44100.0f;
    uint32_t fs_u = (uint32_t)fs;
    int32_t exct   = flm_clampi((int32_t)in->p[1], 0, 127);
    int32_t disp   = flm_clampi((int32_t)in->p[2], 0, 127);
    int32_t pos_p  = flm_clampi((int32_t)in->p[3], 0, 127);
    int32_t bright = flm_clampi((int32_t)in->p[4] + (in->mod_cutoff >> 9), 0, 127);
    int32_t timb   = flm_clampi((int32_t)in->p[5] + ((mod_shape_raw >> 8) - 64), 0, 127);
    int32_t symp   = flm_clampi((int32_t)in->p[7], 0, 127);

    uint32_t inc_base = inc_base_in ? inc_base_in : 65536u;
    uint32_t scoop_len = (uint32_t)fl_wg_fe_t(1984, fs);
    uint32_t chiff_len = (uint32_t)fl_wg_fe_t(660 + exct * 7, fs);
    uint32_t chiff_atk = (uint32_t)fl_wg_fe_t(132, fs);
    uint32_t vib_dly   = (uint32_t)fl_wg_fe_t(2205, fs);
    uint32_t vib_ramp  = (uint32_t)fl_wg_fe_t(8820, fs);

    int32_t scoop_c_q8 = 0;
    if (st->oca_age < scoop_len) {
        uint32_t rem = scoop_len - st->oca_age;
        scoop_c_q8 = (int32_t)(((int64_t)st->oca_scoop * (int64_t)rem * (int64_t)rem) /
                               ((int64_t)scoop_len * (int64_t)scoop_len));
    }
    uint32_t vib_step = (uint32_t)(((220000000ULL + (uint64_t)(vi & 3u) * 9000000ULL) * n) / (fs_u ? fs_u : 44100u));
    st->oca_vib_ph += vib_step;
    int32_t vib_env_q15 = 0;
    if (st->oca_age > vib_dly) {
        uint32_t el = st->oca_age - vib_dly;
        vib_env_q15 = (el >= vib_ramp) ? 32767 : (int32_t)((el * 32767u) / (vib_ramp ? vib_ramp : 1u));
    }
    int32_t vib_max_q8 = disp ? ((disp * 60) + (timb * 12)) : 0;
    int32_t vib_c_q8 = (int32_t)((((int64_t)fl_wg_sine_i(st->oca_vib_ph) * vib_env_q15) >> 15) * vib_max_q8 >> 15);
    int32_t total_c_q8 = scoop_c_q8 + vib_c_q8;

    int32_t ratio_q24 = total_c_q8 * 38;
    uint32_t inc_mod = (uint32_t)flm_clampi((int32_t)((int64_t)inc_base + (((int64_t)inc_base * ratio_q24) >> 24)),
                                            65536, 0x60000000);

    int32_t g_q20 = fl_wg_oca_tan_q20(inc_mod);
    int32_t k_q12 = flm_clampi(660 - (bright * 3) + (timb * 2), 240, 880);
    int32_t tgt_amp = 10800 + exct * 26;
    int32_t tgt_sq = tgt_amp * tgt_amp;
    int32_t k_eff_q12;
    if (in->gate) {
        int32_t err_q12 = (int32_t)(((int64_t)(st->lp_z - tgt_sq) << 12) / (tgt_sq > 1 ? tgt_sq : 1));
        err_q12 = flm_clampi(err_q12, -3200, 6400);
        k_eff_q12 = flm_clampi((k_q12 * err_q12) >> 11, -560, 1800);
    } else {
        k_eff_q12 = flm_clampi(k_q12 >> 2, 70, 260);
    }
    int64_t den1 = (1LL << 20) + (((int64_t)g_q20 * (int64_t)(g_q20 + (k_eff_q12 << 8))) >> 20);
    if (den1 < (1LL << 18)) {
        den1 = (1LL << 18);
    }
    int32_t a1_q20 = (int32_t)((1ULL << 40) / (uint64_t)den1);

    int32_t g5_q20 = 0, a5_q20 = 0;
    if (symp > 0) {
        uint32_t inc5 = inc_mod + (inc_mod >> 1);
        if (inc5 > 0x54000000u) {
            inc5 = inc_mod - (inc_mod >> 2);
        }
        g5_q20 = fl_wg_oca_tan_q20(inc5);
        int32_t c5s1 = st->bar_s1[1] >> 8, c5s2 = st->bar_s2[1] >> 8;
        int32_t e5_sq = c5s1 * c5s1 + c5s2 * c5s2;
        int32_t tgt5_amp = (tgt_amp * symp) >> 9;
        int32_t tgt5_sq = tgt5_amp * tgt5_amp + 1;
        int32_t k5_eff_q12;
        if (in->gate) {
            int32_t err5 = (int32_t)(((int64_t)(e5_sq - tgt5_sq) << 12) / tgt5_sq);
            err5 = flm_clampi(err5, -3200, 6400);
            k5_eff_q12 = flm_clampi((240 * err5) >> 11, -360, 1200);
        } else {
            k5_eff_q12 = 160;
        }
        int64_t den5 = (1LL << 20) + (((int64_t)g5_q20 * (int64_t)(g5_q20 + (k5_eff_q12 << 8))) >> 20);
        if (den5 < (1LL << 18)) {
            den5 = (1LL << 18);
        }
        a5_q20 = (int32_t)((1ULL << 40) / (uint64_t)den5);
    }

    int32_t g_nz_q20 = flm_clampi((g_q20 * (5 + (pos_p >> 4))) >> 1, 32000, 340000);
    int32_t k_nz_q20 = (2600 << 8);
    int64_t den_nz = (1LL << 20) + (((int64_t)g_nz_q20 * (int64_t)(g_nz_q20 + k_nz_q20)) >> 20);
    int32_t a_nz_q20 = (int32_t)((1ULL << 40) / (uint64_t)den_nz);
    int32_t harm_lp_q14 = flm_clampi((g_q20 >> 5) + 1400 + (bright * 24) + (timb * 18), 1800, 13200);

    int32_t s1 = st->bar_s1[0], s2 = st->bar_s2[0];
    int32_t c5_1 = st->bar_s1[1], c5_2 = st->bar_s2[1];
    int32_t nz_1 = st->bar_s1[2], nz_2 = st->bar_s2[2];
    int32_t edge_drive = 7600 + exct * 24 + timb * 96;
    int32_t even_mix = (pos_p * 28) / 127;
    int32_t harm_mix = 2200 + timb * 62;
    int32_t nz_sustain_g = 90 + exct + timb;
    int32_t out_gain = 10400 + exct * 6 - (symp * 6);
    uint32_t i;

    for (i = 0u; i < n; i++) {
        uint32_t age = st->oca_age++;
        int32_t chiff_env = 0;
        if (age < chiff_len) {
            if (age < chiff_atk) {
                chiff_env = (int32_t)((age * 4096u) / (chiff_atk ? chiff_atk : 1u));
            } else {
                uint32_t rem = chiff_len - age;
                uint32_t span = chiff_len - chiff_atk;
                chiff_env = (int32_t)(((uint64_t)rem * rem * 4096ULL) / ((uint64_t)span * span + 1ULL));
            }
        }

        int32_t nz_w = (int32_t)(fl_wg_rng(&st->rng) & 0xFFFFu) - 32768;
        int32_t nz_v3 = (nz_w >> 1) - nz_2;
        int32_t nz_v1 = (int32_t)(((int64_t)(nz_1 + (int32_t)(((int64_t)g_nz_q20 * nz_v3) >> 20)) * a_nz_q20) >> 20);
        int32_t nz_v2 = nz_2 + (int32_t)(((int64_t)g_nz_q20 * nz_v1) >> 20);
        nz_1 = flm_clampi(2 * nz_v1 - nz_1, -32000, 32000);
        nz_2 = flm_clampi(2 * nz_v2 - nz_2, -32000, 32000);
        int32_t nz_bp = nz_v1;

        int32_t flow_abs = (s1 < 0 ? -s1 : s1) >> 10;
        int32_t nz_mod = (nz_bp * (2048 + (flow_abs >> 2))) >> 11;
        int32_t chiff_imp = (nz_bp * chiff_env) >> 13;
        int32_t u_cav = in->gate
            ? ((nz_mod * (24 + (timb >> 2))) + (chiff_imp * (36 + (exct >> 1))))
            : (nz_mod * 6);
        int64_t v3 = (int64_t)u_cav - (int64_t)s2;
        int64_t num = (int64_t)s1 + (((int64_t)g_q20 * v3) >> 20);
        int32_t v1 = (int32_t)((num * (int64_t)a1_q20) >> 20);
        int32_t v2 = s2 + (int32_t)(((int64_t)g_q20 * (int64_t)v1) >> 20);
        s1 = flm_clampi(2 * v1 - s1, -16000000, 16000000);
        s2 = flm_clampi(2 * v2 - s2, -16000000, 16000000);

        int32_t v1s = v1 >> 8;
        int32_t v2s = v2 >> 8;
        int32_t esq = v1s * v1s + v2s * v2s;
        st->lp_z += (esq - st->lp_z) >> 4;

        int32_t drv_in = flm_clampi((v1s * edge_drive) >> 13, -30000, 30000);
        int32_t odd_edge = drv_in - fl_wg_softclip_adaa1(drv_in, &st->adaa_loop_x1, &st->adaa_loop_F1);
        int32_t even_edge = (((v1s * v1s) >> 15) * even_mix) >> 5;
        int32_t edge_raw = (odd_edge << 1) + even_edge;
        st->jet_lp += ((edge_raw - st->jet_lp) * harm_lp_q14) >> 14;

        int32_t air = (in->gate ? ((nz_mod * nz_sustain_g) >> 12) : ((nz_mod * 24) >> 12)) +
                      ((chiff_imp * (48 + (exct >> 1))) >> 9);
        int32_t sig = v2s + ((st->jet_lp * harm_mix) >> 14) + air;

        if (symp > 0) {
            int32_t drv5 = ((nz_bp >> 2) + (st->jet_lp >> 3)) << 4;
            int64_t v3_5 = (int64_t)drv5 - (int64_t)c5_2;
            int64_t num5 = (int64_t)c5_1 + (((int64_t)g5_q20 * v3_5) >> 20);
            int32_t v1_5 = (int32_t)((num5 * (int64_t)a5_q20) >> 20);
            int32_t v2_5 = c5_2 + (int32_t)(((int64_t)g5_q20 * (int64_t)v1_5) >> 20);
            c5_1 = flm_clampi(2 * v1_5 - c5_1, -16000000, 16000000);
            c5_2 = flm_clampi(2 * v2_5 - c5_2, -16000000, 16000000);
            sig += (v2_5 >> 8);
        }

        int32_t dc = sig - st->dc_x + ((st->dc_y * 16300) >> 14);
        st->dc_x = sig;
        st->dc_y = flm_clampi(dc, -32000, 32000);

        int32_t dry = (int32_t)(((int64_t)st->dc_y * out_gain) >> 13);
        out_raw[i] = fl_wg_soft_knee(dry, 16500);
    }

    st->bar_s1[0] = s1;
    st->bar_s2[0] = s2;
    st->bar_s1[1] = c5_1;
    st->bar_s2[1] = c5_2;
    st->bar_s1[2] = nz_1;
    st->bar_s2[2] = nz_2;
}

static inline void fl_wg_echar_render_raw(fl_wg_mem_t *wm, uint32_t vi, const fl_orig_voice_in_t *in,
                                          const fl_wg_sartic_cfg_t *sart, int32_t mw, int32_t at,
                                          uint32_t inc_in, int32_t mod_shape_raw,
                                          int32_t *out_raw, uint32_t n)
{
    fl_wg_voice_t *st = &wm->vst[vi];
    int16_t *dl_a = &wm->dl[vi][0];
    int16_t *dl_b = &wm->dl[vi][FL_WG_ECHAR_DLEN];
    float fs = (in->sample_rate >= 8000.0f) ? in->sample_rate : 44100.0f;

    int32_t exct   = flm_clampi((int32_t)in->p[1], 0, 127);
    int32_t stage  = flm_clampi((int32_t)in->p[2], 0, 127);
    int32_t pos_p  = flm_clampi((int32_t)in->p[3], 0, 127);
    int32_t mat_p  = flm_clampi((int32_t)in->p[4] + ((in->mod_cutoff >> 8) - 64) / 2, 0, 127);
    int32_t timb   = flm_clampi(((mod_shape_raw >> 8) + (int32_t)in->p[5]) >> 1, 0, 127);
    int32_t body_p = flm_clampi((int32_t)in->p[6], 0, 127);
    int32_t symp   = flm_clampi((int32_t)in->p[7], 0, 127);

    uint8_t sart_t = fl_wg_effective_tech(sart, (uint32_t)flm_clampi(mw, 0, 127), (uint32_t)flm_clampi(at, 0, 127));
    float sart_d01 = (float)(sart ? sart->depth : 96u) * (1.0f / 127.0f);

    uint32_t inc = inc_in ? inc_in : 65536u;
    if (sart_t == FL_WG_SART_PINCH_HARM) {
        inc = (inc < 0x3FFFFFFFu) ? (inc * 3u) : inc;
    } else if (sart_t == FL_WG_SART_NAT_HARM) {
        inc = (inc < 0x7FFFFFFFu) ? (inc * 2u) : inc;
    } else if (sart_t == FL_WG_SART_SLIDE_GLISS && st->slide_c < 0) {
        float ratio = flm_exp2f((float)st->slide_c * (1.0f / 1200.0f) * sart_d01);
        inc = (uint32_t)((float)inc * ratio);
        st->slide_c = (int16_t)(st->slide_c + 8);
        if (st->slide_c > 0) {
            st->slide_c = 0;
        }
    }

    float f0_hz = ((float)inc * (1.0f / 4294967296.0f)) * fs;
    if (f0_hz < 92.6f) {
        f0_hz = 92.6f;
    }
    float d_a_f = fs / f0_hz;
    if (d_a_f < 10.0f) {
        d_a_f = 10.0f;
    }
    if (d_a_f > (float)(FL_WG_ECHAR_DLEN - 6u)) {
        d_a_f = (float)(FL_WG_ECHAR_DLEN - 6u);
    }

    float d_b_f;
    if (timb >= 85) {
        d_b_f = (f0_hz < 320.0f) ? (d_a_f * 0.5f) : (d_a_f * 2.0f);
    } else {
        float cents = 1.5f + ((float)timb * (6.0f / 84.0f));
        d_b_f = d_a_f * flm_exp2f(-cents * (1.0f / 1200.0f));
    }
    if (d_b_f < 10.0f) {
        d_b_f = 10.0f;
    }
    if (d_b_f > (float)(FL_WG_ECHAR_DLEN - 6u)) {
        d_b_f = (float)(FL_WG_ECHAR_DLEN - 6u);
    }

    float mat01   = (float)mat_p * (1.0f / 127.0f);
    float stage01 = (float)stage * (1.0f / 127.0f);
#if !defined(__PI32V2__)
    float pos01   = (float)pos_p * (1.0f / 127.0f);
    float body01  = (float)body_p * (1.0f / 127.0f);
    float symp01  = (float)symp * (1.0f / 127.0f);
    float mw01    = (float)flm_clampi(mw, 0, 127) * (1.0f / 127.0f);
#else
    (void)pos_p;
    (void)body_p;
    (void)symp;
#endif

    float lp_g = 0.24f + 0.58f * mat01;
    if (sart_t == FL_WG_SART_PALM_MUTE) {
        lp_g *= (1.0f - 0.58f * sart_d01);
    } else if (sart_t == FL_WG_SART_FINGERSTYLE) {
        lp_g *= (1.0f - 0.28f * sart_d01);
    }
    lp_g = flm_clampf(lp_g, 0.12f, 0.94f);

    float fb = 0.9865f + 0.0105f * (0.45f * mat01 + 0.55f * stage01);
    if (sart_t == FL_WG_SART_PALM_MUTE) {
        fb -= 0.060f * sart_d01;
    } else if (!in->gate) {
        fb -= 0.018f;
    }
    fb = flm_clampf(fb, 0.88f, 0.9978f);

#if !defined(__PI32V2__)
    int is_piezo    = (stage < 26);
    int is_p90      = (stage >= 26 && stage < 52);
    int is_solid_sc = (stage >= 52 && stage < 77);
    int is_minihb   = (stage >= 77 && stage < 103);
    int is_sustain  = (stage >= 103);

    float ap_d = is_minihb ? 12.0f : (is_solid_sc ? 6.0f : (is_p90 ? 8.5f : 2.0f));
    float rlc_f = is_minihb ? 0.34f : (is_solid_sc ? 0.54f : (is_p90 ? 0.46f : 0.62f));
    float rlc_q = is_piezo ? 0.42f : (is_minihb ? 0.52f : 0.68f);
    float drv_amt = is_piezo ? (0.04f + 0.18f * stage01)
                  : is_p90   ? (0.12f + 0.45f * (stage01 - 0.20f))
                  : is_solid_sc ? (0.18f + 0.55f * (stage01 - 0.40f))
                  : is_minihb   ? (0.40f + 1.35f * (stage01 - 0.60f))
                                : (0.75f + 1.60f * (stage01 - 0.80f));
    if (drv_amt < 0.05f) {
        drv_amt = 0.05f;
    }
    float pu_wet = is_piezo ? (stage01 * 1.4f) : 1.0f;
    if (pu_wet > 1.0f) {
        pu_wet = 1.0f;
    }
    float sust_drv = (is_sustain && in->gate) ? (0.0085f + 0.018f * (0.5f * symp01 + 0.5f * mw01)) : 0.0f;
    int32_t ap_a_q14 = -(int32_t)(mat01 * (is_piezo ? 1200.0f : 3200.0f));
#else
    (void)fb;
#endif
    int do_repique = ((exct >= 96 || sart_t == FL_WG_SART_TREM_DEAD || sart_t == FL_WG_SART_RASGUEO) && in->gate);
    uint32_t rep_period = (uint32_t)(fs / (float)(11u + (uint32_t)(exct >> 4)));
    if (rep_period < 1600u) {
        rep_period = 1600u;
    }

    float lp_pd = (lp_g > 0.05f) ? ((1.0f - lp_g) / lp_g) : 0.0f;
    if (d_a_f > 10.0f + lp_pd) {
        d_a_f -= lp_pd;
    }
    if (d_b_f > 10.0f + lp_pd) {
        d_b_f -= lp_pd;
    }
    uint32_t wp = st->wp % FL_WG_ECHAR_DLEN;
    uint32_t i;

    for (i = 0u; i < n; i++) {
        int32_t rep_imp_a = 0, rep_imp_b = 0;
        if (do_repique) {
            if (st->ex_rem == 0u) {
                st->ex_rem = rep_period;
                st->oca_vib_ph ^= 1u;
                int32_t r_amp = 4200 + exct * 28;
                int32_t pol = (st->oca_vib_ph & 1u) ? -1 : 1;
                rep_imp_a = r_amp * pol;
                rep_imp_b = (r_amp * 8 / 10) * (-pol);
            } else {
                st->ex_rem--;
            }
        }

#if !defined(__PI32V2__)
        float ra = (float)wp - d_a_f;
        while (ra < 0.0f) {
            ra += (float)FL_WG_ECHAR_DLEN;
        }
        uint32_t ia0 = (uint32_t)ra % FL_WG_ECHAR_DLEN;
        uint32_t ia1 = (ia0 + 1u) % FL_WG_ECHAR_DLEN;
        float fa = ra - (float)((uint32_t)ra);
        float ya = (float)dl_a[ia0] * (1.0f - fa) + (float)dl_a[ia1] * fa;

        float rb = (float)wp - d_b_f;
        while (rb < 0.0f) {
            rb += (float)FL_WG_ECHAR_DLEN;
        }
        uint32_t ib0 = (uint32_t)rb % FL_WG_ECHAR_DLEN;
        uint32_t ib1 = (ib0 + 1u) % FL_WG_ECHAR_DLEN;
        float fb_t = rb - (float)((uint32_t)rb);
        float yb = (float)dl_b[ib0] * (1.0f - fb_t) + (float)dl_b[ib1] * fb_t;

        st->bar_f1[0] += lp_g * (ya - st->bar_f1[0]);
        st->bar_f1[1] += lp_g * (yb - st->bar_f1[1]);
        float la = st->bar_f1[0];
        float lb = st->bar_f1[1];

        if (ap_a_q14 != 0) {
            float a = (float)ap_a_q14 * (1.0f / 16384.0f);
            float xq = la;
            float yq = a * (xq - (float)st->ap_y[0]) + (float)st->ap_x[0];
            st->ap_x[0] = flm_clampi((int32_t)xq, -28000, 28000);
            st->ap_y[0] = flm_clampi((int32_t)yq, -28000, 28000);
            la = yq;
        }

        float sust_in = 0.0f;
        if (sust_drv > 0.0f) {
            float src = (la + lb) * (0.5f / 16384.0f);
            st->th_s1 += 0.14f * (src - st->th_s1);
            float harm = st->th_s1 + symp01 * 0.45f * (st->th_s1 * st->th_s1 - 0.12f);
            st->th_s2 += 0.008f * ((src < 0.0f ? -src : src) - st->th_s2);
            float agc = 1.0f / (1.0f + 3.2f * st->th_s2);
            sust_in = harm * agc * sust_drv * 32768.0f;
        }

        float wa = la * fb + (float)rep_imp_a + sust_in;
        float wb = lb * fb + (float)rep_imp_b + sust_in * 0.85f;
        wa += (lb - la) * 0.0025f;
        wb += (la - lb) * 0.0025f;
        dl_a[wp] = (int16_t)flm_clampi((int32_t)wa, -28000, 28000);
        dl_b[wp] = (int16_t)flm_clampi((int32_t)wb, -28000, 28000);

        float raw_sum = (ya * 0.56f + yb * 0.48f) * (1.0f / 20000.0f);
        float tap_off = (float)((uint32_t)(2.0f + pos01 * (d_a_f * 0.42f)) % (FL_WG_ECHAR_DLEN - 16u));
        float r_pu = (float)wp - tap_off;
        while (r_pu < 0.0f) {
            r_pu += (float)FL_WG_ECHAR_DLEN;
        }
        uint32_t ipu = (uint32_t)r_pu % FL_WG_ECHAR_DLEN;
        uint32_t ipu2 = ((uint32_t)(r_pu + ap_d)) % FL_WG_ECHAR_DLEN;
        float comb_mag = (float)(dl_a[ipu] - (int32_t)((float)dl_a[ipu2] * 0.55f)) * (1.0f / 20000.0f);
        if (is_solid_sc && pos01 > 0.30f && pos01 < 0.70f) {
            uint32_t iquack = ((uint32_t)(r_pu + d_a_f * 0.22f)) % FL_WG_ECHAR_DLEN;
            comb_mag = 0.65f * comb_mag + 0.35f * (float)dl_a[iquack] * (1.0f / 20000.0f);
        }
        float pu_sig = raw_sum * (1.0f - pu_wet * 0.55f) + comb_mag * (pu_wet * 0.78f);

        float sv_v = pu_sig - st->bar_f1[4];
        st->bar_f1[3] += rlc_f * (sv_v - rlc_q * st->bar_f1[3]);
        st->bar_f1[4] += rlc_f * st->bar_f1[3];
        pu_sig = pu_sig * 0.72f + st->bar_f1[3] * (0.48f * pu_wet + 0.14f);

        float gx = pu_sig;
        float hpf_k = 0.012f + 0.018f * stage01 * stage01;
        st->bar_f1[5] += hpf_k * (gx - st->bar_f1[5]);
        gx -= st->bar_f1[5];

        float drv1 = 0.85f + 11.5f * drv_amt * drv_amt;
        float drv2 = 0.75f + 5.2f * drv_amt;
        float s1 = flm_tanh_adaa1(gx * drv1 + 0.08f * drv_amt, &st->bar_f2[4], &st->bar_f2[5]);
        st->bar_f1[6] += 0.36f * (s1 - st->bar_f1[6]);
        float sag_a = s1 < 0.0f ? -s1 : s1;
        st->bar_f1[7] += 0.008f * (sag_a - st->bar_f1[7]);
        float sag_g = 1.0f / (1.0f + 0.28f * drv_amt * st->bar_f1[7]);
        float s2 = flm_tanh_adaa1(st->bar_f1[6] * drv2 * sag_g - 0.04f * drv_amt, &st->bar_f2[6], &st->bar_f2[7]);

        float cab_k = 0.36f + 0.22f * (1.0f - body01 * 0.52f) + 0.08f * mat01;
        if (cab_k > 0.62f) {
            cab_k = 0.62f;
        }
        st->bar_f2[0] += cab_k * (s2 - st->bar_f2[0]);
        st->bar_f2[1] += cab_k * (st->bar_f2[0] - st->bar_f2[1]);
        st->bar_f2[2] += cab_k * (st->bar_f2[1] - st->bar_f2[2]);
        st->bar_f2[3] += cab_k * (st->bar_f2[2] - st->bar_f2[3]);

        float amp_wet = is_piezo ? (0.18f + 0.55f * body01) : (0.55f + 0.45f * body01);
        float y = raw_sum * (1.0f - amp_wet * 0.72f) + st->bar_f2[3] * amp_wet;
        float dc = y - st->body_shelf;
        st->body_shelf += 0.005f * dc;
        float norm = (0.85f / (1.0f + 0.42f * drv_amt)) * (0.95f + 0.25f * (1.0f - body01));
        int32_t yi = flm_clampi((int32_t)(dc * norm * 64000.0f), -28000, 28000);
        out_raw[i] = fl_wg_softclip_adaa1(yi, &st->adaa_out_x1, &st->adaa_out_F1);
#else
        uint32_t ra = (wp + FL_WG_ECHAR_DLEN - (uint32_t)d_a_f) % FL_WG_ECHAR_DLEN;
        uint32_t rb = (wp + FL_WG_ECHAR_DLEN - (uint32_t)d_b_f) % FL_WG_ECHAR_DLEN;
        int32_t ya = dl_a[ra], yb = dl_b[rb];
        st->bar_s1[0] += ((ya - st->bar_s1[0]) * 10000) >> 14;
        st->bar_s1[1] += ((yb - st->bar_s1[1]) * 10000) >> 14;
        dl_a[wp] = (int16_t)flm_clampi(((st->bar_s1[0] * 16200) >> 14) + rep_imp_a, -28000, 28000);
        dl_b[wp] = (int16_t)flm_clampi(((st->bar_s1[1] * 16200) >> 14) + rep_imp_b, -28000, 28000);
        int32_t y = (ya + yb) >> 1;
        out_raw[i] = fl_wg_soft_knee(y, 18000);
#endif
        wp = (wp + 1u) % FL_WG_ECHAR_DLEN;
    }
    st->wp = wp;
    st->oca_age += n;
}

static inline void fl_wg_render_raw(fl_wg_mem_t *wm, uint32_t vi, const fl_orig_voice_in_t *in,
                                    const fl_wg_sartic_cfg_t *sart, int32_t mw, int32_t at,
                                    uint32_t inc_in, int32_t mod_shape_raw,
                                    int32_t *out_raw, uint32_t n)
{
    if (!wm || !in || !out_raw || vi >= FL_WG_POLY || n == 0u) {
        return;
    }
    fl_wg_voice_t *st = &wm->vst[vi];
    int16_t *dl = wm->dl[vi];
    float fs = (in->sample_rate >= 8000.0f) ? in->sample_rate : 44100.0f;
    uint32_t inc_base = inc_in ? inc_in : fl_wg_freq_to_inc(in->freq_hz > 0.0f ? in->freq_hz : 220.0f, fs);

    int model = flm_clampi((int32_t)in->p[0], 0, FL_WG_MOD_N - 1);
    if (model == FL_WG_ECHAR) {
        fl_wg_echar_render_raw(wm, vi, in, sart, mw, at, inc_base, mod_shape_raw, out_raw, n);
        return;
    }
    if (model == FL_WG_OCARINA) {
        fl_wg_ocarina_render_raw(st, vi, in, inc_base, mod_shape_raw, out_raw, n);
        return;
    }

    int32_t exct   = flm_clampi((int32_t)in->p[1], 0, 127);
    int32_t disp   = flm_clampi((int32_t)in->p[2], 0, 127);
    int32_t pos_p  = flm_clampi((int32_t)in->p[3], 0, 127);
    int32_t damp_p = flm_clampi((int32_t)in->p[4] + ((in->mod_cutoff >> 8) - 64) / 2, 0, 127);
    int32_t timb   = flm_clampi(((mod_shape_raw >> 8) + (int32_t)in->p[5]) >> 1, 0, 127);
    int32_t body_p = flm_clampi((int32_t)in->p[6], 0, 127);
    int32_t symp   = flm_clampi((int32_t)in->p[7], 0, 127);

    uint8_t sart_t = ((model == FL_WG_PLK || model == FL_WG_EGTR)
                      ? fl_wg_effective_tech(sart, (uint32_t)flm_clampi(mw, 0, 127), (uint32_t)flm_clampi(at, 0, 127))
                      : 255u);
    float sart_d01 = (float)(sart ? sart->depth : 96u) * (1.0f / 127.0f);

    uint32_t inc = inc_base ? inc_base : 65536u;
    if (sart_t == FL_WG_SART_PINCH_HARM) {
        inc = (inc < 0x3FFFFFFFu) ? (inc * 3u) : inc;
    } else if (sart_t == FL_WG_SART_NAT_HARM) {
        inc = (inc < 0x7FFFFFFFu) ? (inc * 2u) : inc;
    } else if (sart_t == FL_WG_SART_SLIDE_GLISS && st->slide_c < 0) {
        float ratio = flm_exp2f((float)st->slide_c * (1.0f / 1200.0f) * sart_d01);
        inc = (uint32_t)((float)inc * ratio);
        st->slide_c = (int16_t)(st->slide_c + 8);
        if (st->slide_c > 0) {
            st->slide_c = 0;
        }
    }
    uint32_t d_q8 = (uint32_t)flm_clampi((int32_t)((1ULL << 40) / inc), (int32_t)(10u << 8), (int32_t)((FL_WG_DLEN - 4u) << 8));
    if (model == FL_WG_JET) {
        d_q8 = (uint32_t)flm_clampi((int32_t)(d_q8 >> 1), (int32_t)(8u << 8), (int32_t)((FL_WG_DLEN - 4u) << 8));
    }

    int use_ap3 = (model == FL_WG_PLK || model == FL_WG_BOW) && (disp > 0);
    int32_t ap_a = use_ap3 ? ((disp * 5734) / 127) : ((disp * 11000) / 127);
    if (use_ap3) {
        uint32_t ap3_dc_q8 = (uint32_t)((3 * ((16384 + ap_a) << 8)) / (16384 - ap_a));
        if (d_q8 > ap3_dc_q8 + (8u << 8)) {
            d_q8 -= ap3_dc_q8;
        }
    }

    float f0_hz = ((float)inc * (1.0f / 4294967296.0f)) * fs;
    float reg_up = (f0_hz > 261.63f) ? ((f0_hz - 261.63f) * (1.0f / 780.0f)) : 0.0f;
    if (reg_up > 1.0f) {
        reg_up = 1.0f;
    }
    float reg_gain = 1.0f + ((model == FL_WG_PLK) ? (0.62f * reg_up) : (0.18f * reg_up));
    int32_t plk_timb_boost = (model == FL_WG_PLK) ? ((timb - 48) * 32) : 0;
    int32_t reg_lp_boost = (model == FL_WG_PLK) ? (int32_t)(reg_up * 3400.0f) : 0;
    int32_t lp_g = 3600 + ((damp_p * 12000) / 127) + plk_timb_boost + reg_lp_boost;
    if (sart_t == FL_WG_SART_PALM_MUTE) {
        lp_g = (int32_t)((float)lp_g * (1.0f - 0.58f * sart_d01));
    } else if (sart_t == FL_WG_SART_FINGERSTYLE) {
        lp_g = (int32_t)((float)lp_g * (1.0f - 0.30f * sart_d01));
    } else if (sart_t == FL_WG_SART_TREM_DEAD) {
        lp_g = (int32_t)((float)lp_g * (1.0f - 0.65f * sart_d01));
    } else if (sart_t == FL_WG_SART_NAT_HARM) {
        lp_g = (int32_t)((float)lp_g * 0.72f);
    }
    lp_g = flm_clampi(lp_g, 1800, 16100);

    int32_t fb_q14 = (model == FL_WG_BOW || model == FL_WG_JET)
        ? (in->gate ? 16260 : 15600)
        : (model == FL_WG_EGTR)
            ? (16290 + (timb * 82) / 127 - (in->gate ? 0 : 380))
            : (16180 + (symp * 180) / 127 + (int32_t)(reg_up * 70.0f));
    if (sart_t == FL_WG_SART_PALM_MUTE) {
        fb_q14 -= (int32_t)(950.0f * sart_d01);
    } else if (sart_t == FL_WG_SART_TREM_DEAD) {
        fb_q14 -= (int32_t)(1900.0f * sart_d01);
    } else if (sart_t == FL_WG_SART_PINCH_HARM || sart_t == FL_WG_SART_NAT_HARM) {
        fb_q14 += 36;
    }
    fb_q14 = flm_clampi(fb_q14, 12000, 16372);

#if !defined(__PI32V2__)
    static const float MAR_RF[8] = { 1.000f, 2.756f, 5.404f, 8.933f, 13.34f, 18.60f, 24.70f, 31.60f };
    static const float BEL_RF[8] = { 1.000f, 2.000f, 2.756f, 3.850f,  4.070f,  5.404f,  6.780f,  8.150f };
    float bar_rc[FL_WG_BAR_MODES], bar_rs[FL_WG_BAR_MODES], bar_mg[FL_WG_BAR_MODES];
    float timb01 = (float)timb * (1.0f / 127.0f);
    float damp01 = (float)damp_p * (1.0f / 127.0f);
    float inv_fs = 1.0f / fs;
    uint32_t k, i;
    for (k = 0u; k < FL_WG_BAR_MODES; k++) {
        float ratio = MAR_RF[k] * (1.0f - timb01) + BEL_RF[k] * timb01;
        float fc = f0_hz * ratio;
        if (fc >= fs * 0.40f) {
            bar_rc[k] = 0.0f;
            bar_rs[k] = 0.0f;
            bar_mg[k] = 0.0f;
            continue;
        }
        float bw = (1.2f + 9.0f * (1.0f - damp01)) * (1.0f + 0.55f * (float)k);
        float r = flm_expf(-FLM_PI * bw * inv_fs);
        float w = FLM_TAU * fc * inv_fs;
        bar_rc[k] = r * flm_cosf(w);
        bar_rs[k] = r * flm_sinf(w);
        float hf_t = fc / (fs * 0.40f);
        float taper = (hf_t > 0.65f) ? (1.0f - (hf_t - 0.65f) / 0.35f) : 1.0f;
        bar_mg[k] = (k == 0u ? 0.58f : (k < 4u ? 0.28f : 0.14f)) * taper;
    }
#else
    static const uint16_t MAR_R[4] = { 256u, 706u, 1383u, 2286u };
    static const uint16_t BEL_R[4] = { 256u, 512u, 624u,  986u  };
    int32_t bar_g[FL_WG_BAR_MODES], bar_q;
    uint32_t k, i;
    bar_q = 16320 - ((127 - damp_p) * 180) / 127;
    for (k = 0u; k < FL_WG_BAR_MODES; k++) {
        uint32_t ratio = ((uint32_t)MAR_R[k] * (127u - (uint32_t)timb) + (uint32_t)BEL_R[k] * (uint32_t)timb) / 127u;
        uint32_t mf = (uint32_t)(((uint64_t)inc * ratio) >> 24);
        bar_g[k] = flm_clampi((int32_t)((mf * 6u) >> 2), 16, 11800);
    }
#endif

    uint32_t bridge_tap_q8 = (uint32_t)flm_clampi((int32_t)((d_q8 * (uint32_t)(16 + pos_p)) >> 8),
                                                  2 << 8, ((int32_t)FL_WG_DLEN - 4) << 8);
    int32_t jet_hp_g = flm_clampi((int32_t)((inc >> 15) + (inc >> 17)), 96, 7800);
    int32_t jet_lp_g = flm_clampi((int32_t)(((inc >> 14) * (uint32_t)(8 + (timb >> 5))) >> 3), 180, 11800);
    int32_t jet_t_curve = 6 + ((timb * timb) >> 7) + (timb >> 3);
    int32_t jet_nz_g = ((40 + exct) * jet_t_curve) >> 5;
    int is_yb_bow = (model == FL_WG_BOW && body_p >= 108 && symp >= 96);
    int32_t bow_lp_g = is_yb_bow ? 1850 : flm_clampi(1200 + timb * 12 + exct * 4, 1100, 2200);
    uint32_t wp = st->wp;

    for (i = 0u; i < n; i++) {
        uint32_t rd_i = d_q8 >> 8;
        uint32_t frac = d_q8 & 255u;
#if !defined(__PI32V2__)
        int32_t y_dl;
        if (rd_i >= 4u) {
            float df = 2.0f + (float)frac * (1.0f / 256.0f);
            float a1 = -2.0f * (df - 2.0f) / (df + 1.0f);
            float a2 = (df - 1.0f) * (df - 2.0f) / ((df + 1.0f) * (df + 2.0f));
            uint32_t p_th = (wp + FL_WG_DLEN - (rd_i - 2u)) % FL_WG_DLEN;
            float x_f = (float)dl[p_th];
            float y_f = a2 * x_f + st->th_s1;
            st->th_s1 = a1 * x_f - a1 * y_f + st->th_s2;
            st->th_s2 = x_f - a2 * y_f;
            if (!(st->th_s1 >= -1e7f && st->th_s1 <= 1e7f)) {
                st->th_s1 = 0.0f;
                st->th_s2 = 0.0f;
            }
            y_dl = flm_clampi((int32_t)y_f, -32767, 32767);
        } else {
            uint32_t p1 = (wp + FL_WG_DLEN - rd_i) % FL_WG_DLEN;
            uint32_t p0 = (p1 + 1u) % FL_WG_DLEN;
            uint32_t p2 = (p1 + FL_WG_DLEN - 1u) % FL_WG_DLEN;
            uint32_t p3 = (p2 + FL_WG_DLEN - 1u) % FL_WG_DLEN;
            y_dl = fl_wg_hermite4_q15((int32_t)(frac << 7), dl[p0], dl[p1], dl[p2], dl[p3]);
        }
#else
        uint32_t p1 = (wp + FL_WG_DLEN - rd_i) % FL_WG_DLEN;
        uint32_t p0 = (p1 + 1u) % FL_WG_DLEN;
        uint32_t p2 = (p1 + FL_WG_DLEN - 1u) % FL_WG_DLEN;
        uint32_t p3 = (p2 + FL_WG_DLEN - 1u) % FL_WG_DLEN;
        int32_t y_dl = fl_wg_hermite4_q15((int32_t)(frac << 7), dl[p0], dl[p1], dl[p2], dl[p3]);
#endif

        uint32_t bt_i = bridge_tap_q8 >> 8;
        uint32_t bt_f = bridge_tap_q8 & 255u;
        uint32_t bp1 = (wp + FL_WG_DLEN - bt_i) % FL_WG_DLEN;
        uint32_t bp0 = (bp1 + 1u) % FL_WG_DLEN;
        uint32_t bp2 = (bp1 + FL_WG_DLEN - 1u) % FL_WG_DLEN;
        uint32_t bp3 = (bp2 + FL_WG_DLEN - 1u) % FL_WG_DLEN;
        int32_t y_bridge = fl_wg_hermite4_q15((int32_t)(bt_f << 7), dl[bp0], dl[bp1], dl[bp2], dl[bp3]);
        int32_t y_pick = (y_dl * 3 - y_bridge) >> 2;

        st->lp_z += ((y_dl - st->lp_z) * lp_g) >> 14;
        int32_t ap_sig = st->lp_z;
#if !defined(__PI32V2__)
        {
            float xf = (float)ap_sig;
            st->body_shelf += 0.055f * (xf - st->body_shelf);
            if (!(st->body_shelf >= -1e7f && st->body_shelf <= 1e7f)) {
                st->body_shelf = 0.0f;
            }
            ap_sig = flm_clampi((int32_t)(xf - 0.025f * (xf - st->body_shelf)), -32767, 32767);
        }
#endif
        int ap_stages = use_ap3 ? 3 : 1;
        int st_idx;
        for (st_idx = 0; st_idx < ap_stages; st_idx++) {
            int32_t ap_out = ((-ap_a * ap_sig) >> 14) + st->ap_x[st_idx] + ((ap_a * st->ap_y[st_idx]) >> 14);
            st->ap_x[st_idx] = ap_sig;
            st->ap_y[st_idx] = flm_clampi(ap_out, -32000, 32000);
            ap_sig = st->ap_y[st_idx];
        }

        int32_t dc = ap_sig - st->dc_x + ((st->dc_y * 16300) >> 14);
        st->dc_x = ap_sig;
        st->dc_y = flm_clampi(dc, -32000, 32000);
        int32_t loop_s = (st->dc_y * fb_q14) >> 14;

        int32_t ex = 0;
        int32_t nz = (int32_t)(fl_wg_rng(&st->rng) & 0xFFFFu) - 32768;
        if (model == FL_WG_BOW) {
            if (in->gate) {
                int32_t amp_tgt = 6500 + exct * 110;
                int32_t drv = 10 + (exct >> 3) + (timb >> 4);
                st->nz_lp += ((nz - st->nz_lp) * bow_lp_g) >> 14;
                st->nz_hp += ((st->nz_lp - st->nz_hp) * bow_lp_g) >> 14;
                int32_t rosin_nz = is_yb_bow
                    ? ((st->nz_lp * (18 + (timb >> 2))) >> 12)
                    : ((st->nz_lp * (20 + (timb >> 2) + (exct >> 3))) >> 13);
                if (st->ex_rem > 0u) {
                    st->ex_rem--;
                    rosin_nz += is_yb_bow ? ((st->nz_lp * 6) >> 12) : ((st->nz_lp * (8 + (exct >> 4))) >> 13);
                }
                ex = fl_wg_bow_pump(y_pick, amp_tgt, drv) + rosin_nz;
            }
            loop_s = fl_wg_softclip_adaa1(flm_clampi(loop_s + ex, -48000, 48000), &st->adaa_loop_x1, &st->adaa_loop_F1);
        } else if (model == FL_WG_JET) {
            if (in->gate) {
                int32_t amp_tgt = 5500 + exct * 95;
                int32_t inv_loop = -((loop_s * 15950) >> 14);
                st->jet_lp += ((inv_loop - st->jet_lp) * 7200) >> 14;
                int32_t drv = 14 + (exct >> 3) + (disp >> 4);
                st->nz_lp += ((nz - st->nz_lp) * jet_lp_g) >> 14;
                st->nz_hp += ((st->nz_lp - st->nz_hp) * jet_hp_g) >> 14;
                int32_t nz_bp = st->nz_lp - st->nz_hp;
                int32_t breath = (nz_bp * jet_nz_g) >> 10;
                if (exct >= 98 && timb >= 80) {
                    int32_t buzz = (y_pick * y_pick) >> 15;
                    breath += (buzz * (timb - 72)) >> 8;
                }
                if (st->ex_rem > 0u) {
                    st->ex_rem--;
                    int32_t chiff_env = (int32_t)(st->ex_rem > 2048u ? 2048u : st->ex_rem);
                    breath += (breath * chiff_env) >> 11;
                }
                ex = fl_wg_bow_pump(st->jet_lp, amp_tgt, drv) + breath;
                loop_s = fl_wg_softclip_adaa1(flm_clampi(inv_loop + ex, -48000, 48000), &st->adaa_loop_x1, &st->adaa_loop_F1);
            } else {
                loop_s = fl_wg_softclip_adaa1(flm_clampi(-((loop_s * 15400) >> 14), -48000, 48000),
                                              &st->adaa_loop_x1, &st->adaa_loop_F1);
            }
        } else {
            if (st->ex_rem > 0u) {
                int32_t taper = (int32_t)(st->ex_rem > 32u ? 32u : st->ex_rem);
                st->ex_rem--;
                st->nz_lp += ((nz - st->nz_lp) * (model == FL_WG_EGTR ? 780 : 540)) >> 12;
                ex = (((st->nz_lp * (18 + (exct >> 1))) >> 11) * taper) >> 5;
            }
            loop_s = fl_wg_softclip_adaa1(flm_clampi(loop_s + ex, -48000, 48000), &st->adaa_loop_x1, &st->adaa_loop_F1);
        }

        dl[wp] = (int16_t)flm_clampi(loop_s, -32000, 32000);
        wp = (wp + 1u) % FL_WG_DLEN;

        int32_t dry = y_pick;
        if (model == FL_WG_BAR) {
#if !defined(__PI32V2__)
            float b_acc = 0.0f;
            float drv_f = ((float)y_dl * (1.0f / 32768.0f)) * 0.032f;
            for (k = 0u; k < FL_WG_BAR_MODES; k++) {
                float mg = bar_mg[k];
                if (mg <= 0.0f) {
                    st->bar_f1[k] = 0.0f;
                    st->bar_f2[k] = 0.0f;
                    continue;
                }
                float re = st->bar_f1[k], im = st->bar_f2[k];
                float rc = bar_rc[k], rs = bar_rs[k];
                float re_n = rc * re - rs * im + drv_f * (k == 0u ? 1.0f : 0.45f);
                float im_n = rs * re + rc * im;
                st->bar_f1[k] = re_n;
                st->bar_f2[k] = im_n;
                b_acc += re_n * mg;
            }
            int32_t bell_i = flm_clampi((int32_t)(b_acc * 18000.0f), -28000, 28000);
            int32_t bmix = flm_clampi(56 + ((timb * 68) / 127), 0, 124);
            dry = (dry * (127 - bmix) + bell_i * bmix) >> 7;
#else
            int32_t b_acc = 0;
            int32_t drv = y_dl >> 1;
            for (k = 0u; k < FL_WG_BAR_MODES; k++) {
                int32_t mq = (k < 4u) ? bar_q : (bar_q - 45 * (int32_t)(k - 3u));
                int32_t bs1 = st->bar_s1[k] + (((drv - ((st->bar_s2[k] * bar_g[k]) >> 14)) * bar_g[k]) >> 14);
                int32_t bs2 = st->bar_s2[k] + ((bs1 * bar_g[k]) >> 14);
                st->bar_s1[k] = flm_clampi((bs1 * mq) >> 14, -32000, 32000);
                st->bar_s2[k] = flm_clampi((bs2 * mq) >> 14, -32000, 32000);
                b_acc += st->bar_s2[k] >> (k == 0u ? 0 : (k < 4u ? 1 : 2));
            }
            dry = (dry * (127 - (timb >> 1)) + b_acc * (80 + (timb >> 1))) >> 7;
#endif
        }
#if !defined(__PI32V2__)
        if (model == FL_WG_EGTR) {
            float gain01 = (float)flm_clampi((int32_t)in->p[2], 0, 127) * (1.0f / 127.0f);
            float body01 = (float)body_p * (1.0f / 127.0f);
            float tone01 = (float)flm_clampi((int32_t)in->p[4], 0, 127) * (1.0f / 127.0f);
            float gx = (float)dry * (1.0f / 20000.0f);
            float hpf_k = 0.011f + 0.022f * gain01 * gain01;
            st->bar_f1[0] += hpf_k * (gx - st->bar_f1[0]);
            gx -= st->bar_f1[0];
            float pk_k = 0.30f + 0.16f * (1.0f - (float)in->p[3] * (1.0f / 127.0f));
            st->bar_f2[0] += pk_k * (gx - st->bar_f2[0]);
            st->bar_f2[1] += pk_k * (st->bar_f2[0] - st->bar_f2[1]);
            gx = gx * 0.55f + (st->bar_f2[0] - st->bar_f2[1]) * 1.45f;
            float drv1 = 0.85f + 16.0f * gain01 * gain01;
            float drv2 = 0.70f + 7.5f  * gain01;
            float s1 = flm_tanh_adaa1((gx * drv1) + (0.14f * gain01), &st->bar_f2[4], &st->bar_f2[5]);
            st->bar_f1[1] += 0.026f * (s1 - st->bar_f1[1]);
            s1 -= st->bar_f1[1];
            st->bar_f1[2] += 0.44f * (s1 - st->bar_f1[2]);
            float sag_a = s1 < 0.0f ? -s1 : s1;
            st->bar_f1[7] += 0.008f * (sag_a - st->bar_f1[7]);
            float sag_g = 1.0f / (1.0f + 0.35f * gain01 * st->bar_f1[7]);
            float s2 = flm_tanh_adaa1(st->bar_f1[2] * drv2 * sag_g - 0.06f * gain01, &st->bar_f2[6], &st->bar_f2[7]);
            st->bar_f2[2] += 0.085f * (s2 - st->bar_f2[2]);
            float mid_scoop = (body01 > 0.45f) ? (0.36f * (body01 - 0.45f) / 0.55f) : 0.0f;
            s2 = s2 - mid_scoop * (st->bar_f2[2] * 0.55f) + (tone01 - 0.5f) * 0.28f * (s2 - st->bar_f2[2]);
            float cab_k = 0.34f + 0.16f * (1.0f - body01 * 0.55f) + 0.08f * tone01;
            if (cab_k > 0.58f) {
                cab_k = 0.58f;
            }
            st->bar_f1[3] += cab_k * (s2 - st->bar_f1[3]);
            st->bar_f1[4] += cab_k * (st->bar_f1[3] - st->bar_f1[4]);
            st->bar_f1[5] += cab_k * (st->bar_f1[4] - st->bar_f1[5]);
            st->bar_f1[6] += cab_k * (st->bar_f1[5] - st->bar_f1[6]);
            st->bar_f2[3] += 0.016f * (st->bar_f1[6] - st->bar_f2[3]);
            float cab_out = st->bar_f1[6] + 0.18f * st->bar_f2[3];
            float gain_norm = 0.92f / (1.0f + 0.28f * gain01);
            dry = flm_clampi((int32_t)(cab_out * gain_norm * 24000.0f), -29000, 29000);
        }
#endif
        float wg_gain = (model == FL_WG_EGTR) ? 1.15f : ((model == FL_WG_BOW) ? 1.55f : 1.85f);
        dry = (int32_t)((float)dry * (wg_gain * reg_gain));
        out_raw[i] = fl_wg_softclip_adaa1(flm_clampi(dry, -48000, 48000), &st->adaa_out_x1, &st->adaa_out_F1);
    }
    st->wp = wp;
    if (sart_t == FL_WG_SART_RASGUEO && st->rasg_left > 0u) {
        st->rasg_tm++;
        if (st->rasg_tm >= 28u) {
            st->rasg_tm = 0u;
            st->rasg_left--;
            st->ex_rem = 26u;
        }
    }
    uint32_t fs_u = (uint32_t)fs;
    if (model == FL_WG_PLK && exct >= 92 && symp >= 70 &&
        (st->oca_age == (fs_u / 12u) || st->oca_age == (fs_u / 6u))) {
        st->ex_rem = 18u;
    }
    st->oca_age += n;
}

static inline uint32_t fl_wg_post(fl_wg_mem_t *wm,
#if !defined(__PI32V2__)
                                  fl_wg_yb_spring_t *ys,
#endif
                                  const int16_t p[8], uint8_t eng_id, uint8_t preset,
                                  int32_t *out, uint32_t n)
{
    if (!wm || !p || !out || n == 0u) {
        return 0u;
    }
    int model    = flm_clampi((int32_t)p[0], 0, FL_WG_MOD_N - 1);
    int32_t body = flm_clampi((int32_t)p[6], 0, 127);
    int32_t symp = flm_clampi((int32_t)p[7], 0, 127);
    uint32_t i;
    int active = 0;

    if (!body && !symp) {
        return 0u;
    }
    if (model == FL_WG_OCARINA) {
#if !defined(__PI32V2__)
        static const int32_t OC_BG[6] = { 520, 1450, 4200, 910, 2650, 6100 };
        static const int32_t OC_BQ[6] = { 16180, 16080, 15800, 15950, 15750, 15450 };
#else
        static const int32_t OC_BG[3] = { 520, 1450, 4200 };
        static const int32_t OC_BQ[3] = { 16180, 16080, 15800 };
#endif
        int32_t sym_g = (symp * 8200) / 127;
        uint32_t sym_tap_q8 = (180u << 8) + ((uint32_t)flm_clampi((int32_t)p[3], 0, 127) * 444u);

        for (i = 0u; i < n; i++) {
            int32_t x = flm_clampi(out[i], -65535, 65535);
            int32_t acc = x;

            if (symp) {
                uint32_t st_i = sym_tap_q8 >> 8;
                uint32_t st_f = sym_tap_q8 & 255u;
                uint32_t p1 = (wm->sym_wp + FL_WG_SYM_N - st_i) % FL_WG_SYM_N;
                uint32_t p0 = (p1 + 1u) % FL_WG_SYM_N;
                uint32_t p2 = (p1 + FL_WG_SYM_N - 1u) % FL_WG_SYM_N;
                uint32_t p3 = (p2 + FL_WG_SYM_N - 1u) % FL_WG_SYM_N;
                int32_t sy = fl_wg_hermite4_q15((int32_t)(st_f << 7), wm->sym[p0], wm->sym[p1], wm->sym[p2], wm->sym[p3]);
                wm->sym_lp += ((sy - wm->sym_lp) * 4800) >> 14;
                int32_t nw = flm_clampi((x >> 3) + ((wm->sym_lp * sym_g) >> 14), -30000, 30000);
                wm->sym[wm->sym_wp] = (int16_t)nw;
                wm->sym_wp = (wm->sym_wp + 1u) % FL_WG_SYM_N;
                acc += (wm->sym_lp * symp) >> 9;
            }
            if (body) {
                int32_t b_sum = 0, k;
                for (k = 0; k < (int32_t)FL_WG_BODY_MODES; k++) {
                    int32_t b1 = wm->body_b1[k] + ((((acc >> 2) - wm->body_b2[k]) * OC_BG[k]) >> 14);
                    int32_t b2 = wm->body_b2[k] + ((b1 * OC_BG[k]) >> 14);
                    wm->body_b1[k] = flm_clampi((b1 * OC_BQ[k]) >> 14, -32000, 32000);
                    wm->body_b2[k] = flm_clampi((b2 * OC_BQ[k]) >> 14, -32000, 32000);
                    b_sum += (k < 3) ? wm->body_b1[k] : (wm->body_b1[k] >> 1);
                }
                acc = acc + ((b_sum * body) >> 9);
            }
            out[i] = flm_clampi(acc, -65535, 65535);
            int32_t ax = out[i] < 0 ? -out[i] : out[i];
            if (ax > 24) {
                active = 1;
            }
        }
        wm->tail_env = active ? 1u : 0u;
        return active ? 1u : 0u;
    }

    if (model == FL_WG_EGTR) {
        return 0u;
    }
    if (model == FL_WG_ECHAR && body >= 112) {
        return 0u;
    }

#if !defined(__PI32V2__)
    static const int32_t B_G_TAB[6][6] = {
        { 1400, 3200, 7400, 2100, 5100, 9800 },
        { 1150, 2600, 6200, 1850, 4400, 8900 },
        { 2250, 4900, 9600, 3200, 6800, 11400 },
        { 1250, 2850, 6700, 2150, 4800, 9200 },
        { 1700, 3900, 8200, 2650, 5800, 10200 },
        {  900, 2400, 5800, 3800, 7900, 12200 },
    };
    int is_yaybahar = (model == FL_WG_BOW && body >= 108 && symp >= 96 && ys != NULL);
    uint32_t bprof = (model == FL_WG_BAR || is_yaybahar) ? 5u
                   : (model == FL_WG_ECHAR) ? 2u
                   : (model == FL_WG_BOW) ? 1u
                   : (uint32_t)((body * 5) / 128);
    if (bprof > 4u && model != FL_WG_BAR && !is_yaybahar) {
        bprof = 4u;
    }
    const int32_t *B_G = B_G_TAB[bprof];
    static const int32_t B_Q[6] = { 15400, 15100, 14600, 15250, 14800, 14100 };

    if (is_yaybahar) {
        if (!ys->inited || ys->last_preset != preset || ys->last_eng != eng_id) {
            fl_wg_yb_spring_reset(ys, eng_id, preset);
        }
        static const float BM_C[FL_WG_YB_MEM_MODES] = { 0.9996857f, 0.9995029f, 0.9992835f, 0.9991698f, 0.9980500f, 0.9901000f };
        static const float BM_S[FL_WG_YB_MEM_MODES] = { 0.0111101f, 0.0176963f, 0.0237254f, 0.0254890f, 0.0568000f, 0.1350000f };
        static const float BM_G[FL_WG_YB_MEM_MODES] = { 0.0300f,    0.0210f,    0.0145f,    0.0115f,    0.0085f,    0.0055f    };
        static const float BM_O[FL_WG_YB_MEM_MODES] = { 0.98f,      0.66f,      0.42f,      0.32f,      0.24f,      0.16f      };
        const float fb_s = 0.72f * ((float)symp * (1.0f / 127.0f));
        const float body_g = (float)body * (1.0f / 127.0f);
        const float lp_k = 0.240f;
        const float ap_a1 = 0.78f;
        const float ap_a2 = 0.74f;
        const float x_cross = 0.14f;
        float max_e = 0.0f;

        for (i = 0u; i < n; i++) {
            int32_t xi = flm_clampi(out[i], -65535, 65535);
            float xf = (float)xi * (1.0f / 32768.0f);
            float axf = xf < 0.0f ? -xf : xf;
            float diff_e = axf - ys->env_prev;
            ys->env_prev += (diff_e > 0.0f ? 0.12f : 0.002f) * diff_e;
            float s_ramp = (diff_e > 0.0f) ? (diff_e * 8.0f) : 0.0f;
            if (s_ramp > 1.0f) {
                s_ramp = 1.0f;
            }
            float strike = xf * 0.30f * s_ramp;

            float d1 = ys->dl1[ys->wp1];
            float d2 = ys->dl2[ys->wp2];
            uint32_t ai = ys->ap_idx;
            uint32_t k;
            float s1 = d1, s2 = d2;
            for (k = 0u; k < FL_WG_YB_AP_STAGES; k++) {
                float z1 = ys->ap1[k][ai];
                float y1 = -ap_a1 * s1 + z1;
                ys->ap1[k][ai] = s1 + ap_a1 * y1;
                s1 = y1;

                float z2 = ys->ap2[k][ai];
                float y2 = -ap_a2 * s2 + z2;
                ys->ap2[k][ai] = s2 + ap_a2 * y2;
                s2 = y2;
            }
            ys->ap_idx = (uint8_t)((ai + 1u) & (FL_WG_YB_AP_D - 1u));

            ys->lp1 += lp_k * (s1 - ys->lp1);
            ys->lp2 += lp_k * (s2 - ys->lp2);
            float c1 = ys->lp1 - ys->dc_x1 + 0.997f * ys->dc_y1;
            ys->dc_x1 = ys->lp1;
            ys->dc_y1 = c1;
            float c2 = ys->lp2 - ys->dc_x2 + 0.997f * ys->dc_y2;
            ys->dc_x2 = ys->lp2;
            ys->dc_y2 = c2;

            float in_sp = xf + strike;
            float fb1 = (c1 * (1.0f - x_cross) + c2 * x_cross) * fb_s;
            float fb2 = (c2 * (1.0f - x_cross) + c1 * x_cross) * fb_s;
            float w1 = in_sp * 0.52f + fb1 / (1.0f + 0.22f * (fb1 < 0.0f ? -fb1 : fb1));
            float w2 = in_sp * 0.48f - fb2 / (1.0f + 0.22f * (fb2 < 0.0f ? -fb2 : fb2));
            ys->dl1[ys->wp1] = w1;
            ys->dl2[ys->wp2] = w2;
            ys->wp1++;
            if (ys->wp1 >= FL_WG_YB_SP1_N) {
                ys->wp1 = 0u;
            }
            ys->wp2++;
            if (ys->wp2 >= FL_WG_YB_SP2_N) {
                ys->wp2 = 0u;
            }

            float spr_out = 0.54f * (c1 + c2);
            float mem_exc = spr_out + 0.22f * strike;
            float mem_out = 0.0f;
            for (k = 0u; k < FL_WG_YB_MEM_MODES; k++) {
                float re = ys->mem_re[k];
                float im = ys->mem_im[k];
                float nre = re * BM_C[k] - im * BM_S[k] + mem_exc * BM_G[k];
                float nim = re * BM_S[k] + im * BM_C[k];
                ys->mem_re[k] = nre;
                ys->mem_im[k] = nim;
                mem_out += nre * BM_O[k];
            }
            mem_out *= body_g;

            float y = 0.04f * xf + 0.96f * (0.28f * spr_out + 0.88f * mem_out);
            float ay = y < 0.0f ? -y : y;
            if (ay > 0.90f) {
                y = y / (1.0f + 0.5f * (ay - 0.90f));
            }
            out[i] = flm_clampi((int32_t)(y * 32768.0f), -65535, 65535);
            float e_chk = ay + (c1 < 0.0f ? -c1 : c1) + (mem_out < 0.0f ? -mem_out : mem_out);
            if (e_chk > max_e) {
                max_e = e_chk;
            }
        }
        active = (max_e > 1.5e-4f) ? 1 : 0;
        wm->tail_env = active ? 1u : 0u;
        return active ? 1u : 0u;
    }
#else
    (void)eng_id;
    (void)preset;
    static const int32_t B_G[3] = { 1600, 3700, 8100 };
    static const int32_t B_Q[3] = { 15400, 15100, 14600 };
#endif

    int32_t sym_g = (symp * 9500) / 127;
    uint32_t sym_tap_q8 = (140u << 8) + ((uint32_t)flm_clampi((int32_t)p[3], 0, 127) * 444u);

    for (i = 0u; i < n; i++) {
        int32_t x = flm_clampi(out[i], -65535, 65535);
        int32_t acc = x;

        if (symp) {
            uint32_t st_i = sym_tap_q8 >> 8;
            uint32_t st_f = sym_tap_q8 & 255u;
            uint32_t p1 = (wm->sym_wp + FL_WG_SYM_N - st_i) % FL_WG_SYM_N;
            uint32_t p0 = (p1 + 1u) % FL_WG_SYM_N;
            uint32_t p2 = (p1 + FL_WG_SYM_N - 1u) % FL_WG_SYM_N;
            uint32_t p3 = (p2 + FL_WG_SYM_N - 1u) % FL_WG_SYM_N;
            int32_t sy = fl_wg_hermite4_q15((int32_t)(st_f << 7), wm->sym[p0], wm->sym[p1], wm->sym[p2], wm->sym[p3]);
            wm->sym_lp += ((sy - wm->sym_lp) * 9000) >> 14;
            int32_t nw = flm_clampi((x >> 2) + ((wm->sym_lp * sym_g) >> 14), -30000, 30000);
            wm->sym[wm->sym_wp] = (int16_t)nw;
            wm->sym_wp = (wm->sym_wp + 1u) % FL_WG_SYM_N;
            acc += (wm->sym_lp * symp) >> 7;
        }
        if (body) {
            int32_t b_sum = 0, k;
            int32_t b_amt = (model == FL_WG_ECHAR) ? (112 - body) : body;
            if (b_amt < 0) {
                b_amt = 0;
            }
            for (k = 0; k < (int32_t)FL_WG_BODY_MODES; k++) {
                int32_t b1 = wm->body_b1[k] + ((((acc >> 2) - wm->body_b2[k]) * B_G[k]) >> 14);
                int32_t b2 = wm->body_b2[k] + ((b1 * B_G[k]) >> 14);
                wm->body_b1[k] = flm_clampi((b1 * B_Q[k]) >> 14, -32000, 32000);
                wm->body_b2[k] = flm_clampi((b2 * B_Q[k]) >> 14, -32000, 32000);
                b_sum += (k < 3) ? wm->body_b1[k] : (wm->body_b1[k] >> 1);
            }
            acc = acc + ((b_sum * b_amt) >> 8);
        }
        out[i] = flm_clampi(acc, -65535, 65535);
        int32_t ax = out[i] < 0 ? -out[i] : out[i];
        if (ax > 24) {
            active = 1;
        }
    }
    wm->tail_env = active ? 1u : 0u;
    return active ? 1u : 0u;
}

/* Standalone float32 stereo render convenience wrapper (zero Felucca dependency). */
static inline void fl_wg_render_f32(fl_wg_mem_t *wm, uint32_t vi, const fl_orig_voice_in_t *in,
                                    float *out_l, float *out_r, uint32_t frames)
{
    if (!wm || !in || !out_l || !out_r || vi >= FL_WG_POLY) {
        return;
    }
    fl_wg_sartic_cfg_t sart;
    sart.tech = FL_WG_SART_PICK_ALT;
    sart.pick_pos = 48u;
    sart.depth = 96u;
    sart.flags = FL_WG_SART_FLAG_LATCH | FL_WG_SART_FLAG_AT_PM | FL_WG_SART_FLAG_MW_PINCH;
    sart.stroke_tog = 0u;
    sart.oneshot = 0u;
    sart.pick_override = 0u;
    sart.pad_ = 0u;
    float fs = (in->sample_rate >= 8000.0f) ? in->sample_rate : 44100.0f;
    float pm = (in->pitch_mul > 0.0f) ? in->pitch_mul : 1.0f;
    uint32_t inc = fl_wg_freq_to_inc((in->freq_hz > 0.0f ? in->freq_hz : 220.0f) * pm, fs);
    float gain = ((in->env_amp_q15 > 0) ? ((float)in->env_amp_q15 * (1.0f / 32768.0f)) : 1.0f)
               * (in->vel > 0.0f ? in->vel : 0.8f) * (24000.0f / (32768.0f * 32768.0f));
    uint32_t pos = 0u;
    while (pos < frames) {
        int32_t tmp[64];
        uint32_t blk = frames - pos;
        if (blk > 64u) {
            blk = 64u;
        }
        fl_wg_render_raw(wm, vi, in, &sart, 0, (int32_t)(in->aftertouch * 127.0f), inc, 64 << 8, tmp, blk);
        for (uint32_t i = 0u; i < blk; i++) {
            float y = (float)tmp[i] * gain;
            out_l[pos + i] += y;
            out_r[pos + i] += y;
        }
        pos += blk;
    }
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_WGUIDE_KERNEL_H */
