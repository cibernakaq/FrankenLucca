/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hugelton Instruments
 * Copyright (C) 2026 OSCILL/R (DUELL 1.5.1)
 * Adapted for Felucca Unleashed v0.14:
 *   1. BBD CHORUS (stereo 80s analog bucket-brigade chorus w/ ~9 kHz pre/post LPF & HISS toggle)
 *   2. ANALOG WARMTH (master ~96 Hz low lift, asymmetric tanh color, HF rolloff, DC blocker)
 *   3. BASS MONO (stereo sub-bass ~120 Hz mono summing on master bus)
 *   4. REVERB LOW CUT (clean 1-pole HPF on shared reverb return)
 *   5. STOP ALL FX Tail Flush (25 ms click-free buffer clear) */
#ifndef UNLEASHED_DUELL_FX_C
#define UNLEASHED_DUELL_FX_C

/* ----------------------------------------------------------- BBD CHORUS --- */
#define BBD_CHO_BASE 75u
#define BBD_CHO_LPK  23700

static struct {
    int32_t bl, lpl, lpr;
    uint32_t rng;
    int32_t side[CTL];
    uint8_t has_side;
} duell_bbd;

static inline uint32_t duell_fx_noise32(uint32_t *st)
{
    uint32_t x = *st ? *st : 0x6D2B79F5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return x;
}

static void duell_bbd_block(const int32_t *cho_in, int32_t *wet, uint32_t n,
                            int32_t cdepth, uint32_t cinc, int add_to_wet)
{
    uint32_t i;
    int32_t span = (cdepth * 22) >> 1;   /* Q8 samples modulation swing around 5.3 ms */
    int32_t hiss_amp = ul_ext.bbd_hiss ? 5 : 0;
    int32_t bl = duell_bbd.bl, lpl = duell_bbd.lpl, lpr = duell_bbd.lpr;
    duell_bbd.has_side = 1u;
    for (i = 0; i < n; i++) {
        int32_t x = clamp(soft_knee(cho_in[i] >> 1, 16384), -32767, 32767), lfo, rl, rr, cl, cr, mid, sd, ns = 0;
        uint32_t ril, rir;
        int32_t fl, fr;
        bl += ((x - bl) * BBD_CHO_LPK) >> 15;
        cho_buf[fx.cho_w & (CHO_LEN - 1u)] = (int16_t)clamp(bl, -32768, 32767);
        fx.cho_ph += cinc;
        lfo = osc_sine(fx.cho_ph);
        rl = (int32_t)(235 << 8) + ((lfo * span) >> 15);
        rr = (int32_t)(235 << 8) - ((lfo * span) >> 15);
        if (rl < (int32_t)(BBD_CHO_BASE << 8)) rl = (int32_t)(BBD_CHO_BASE << 8);
        if (rr < (int32_t)(BBD_CHO_BASE << 8)) rr = (int32_t)(BBD_CHO_BASE << 8);
        ril = (uint32_t)rl >> 8;
        rir = (uint32_t)rr >> 8;
        fl = rl & 255;
        fr = rr & 255;
        cl = cho_buf[(fx.cho_w - ril) & (CHO_LEN - 1u)];
        cl += ((cho_buf[(fx.cho_w - ril - 1u) & (CHO_LEN - 1u)] - cl) * fl) >> 8;
        cr = cho_buf[(fx.cho_w - rir) & (CHO_LEN - 1u)];
        cr += ((cho_buf[(fx.cho_w - rir - 1u) & (CHO_LEN - 1u)] - cr) * fr) >> 8;
        if (hiss_amp)
            ns = ((int32_t)(duell_fx_noise32(&duell_bbd.rng) >> 24) - 128) * hiss_amp >> 6;
        lpl += (((cl + ns - lpl) * BBD_CHO_LPK) >> 15);
        lpr += (((cr - ns - lpr) * BBD_CHO_LPK) >> 15);
        fx.cho_w++;
        mid = (lpl + lpr);
        sd = (lpl - lpr);
        if (add_to_wet)
            wet[i] += mid;
        else
            wet[i] = mid;
        duell_bbd.side[i] = sd;
    }
    duell_bbd.bl = bl;
    duell_bbd.lpl = lpl;
    duell_bbd.lpr = lpr;
}

/* -------------------------------------------------------- REVERB LOW CUT --- */
static struct {
    int32_t lp_m, lp_s;
#if !defined(__PI32V2__)
    float svf_m, svf_s;
#endif
} duell_rlc;

static void duell_rev_locut_apply(int32_t *wet_m, int32_t *wet_s, const int32_t *pre_m, uint32_t n)
{
    int32_t lc = clamp(ul_ext.rev_locut, 0, 127);
    int32_t k, lpm = duell_rlc.lp_m, lps = duell_rlc.lp_s;
    uint32_t i;
    if (!lc) {
        duell_rlc.lp_m = duell_rlc.lp_s = 0;
        return;
    }
    /* Q15 coefficient ~ 30 Hz (lc=1) .. ~750 Hz (lc=127) at 44.1 kHz */
    k = 140 + (lc * lc * 3400) / (127 * 127);
    for (i = 0; i < n; i++) {
        int32_t rm = wet_m[i] - pre_m[i];
        int32_t hm;
        lpm += (rm * 256 - lpm > 0) ? ((rm * 256 - lpm) * k) >> 15 : -(((lpm - rm * 256) * k) >> 15);
        hm = rm - (lpm >> 8);
        wet_m[i] = pre_m[i] + hm;
        if (wet_s) {
            int32_t rs = wet_s[i];
            lps += ((rs * 256 - lps) * k) >> 15;
            wet_s[i] = rs - (lps >> 8);
        }
    }
    duell_rlc.lp_m = lpm;
    duell_rlc.lp_s = lps;
}

#if !defined(__PI32V2__)
/* Float32 TPT 1-pole SVF high-pass on shared reverb return (~30 Hz .. ~750 Hz) */
static void duell_rev_locut_apply_f32(float *rm, float *rs, uint32_t n)
{
    int32_t lc = clamp(ul_ext.rev_locut, 0, 127);
    float fc, g, k, sm = duell_rlc.svf_m, ss = duell_rlc.svf_s;
    uint32_t i;
    if (!lc) {
        duell_rlc.svf_m = duell_rlc.svf_s = 0.0f;
        return;
    }
    fc = 30.0f + (float)(lc * lc) * (720.0f / (127.0f * 127.0f));
    g = fm_tanf(FM_PI * fc / (float)FS);
    k = g / (1.0f + g);
    for (i = 0u; i < n; i++) {
        float xm = rm[i];
        float vm = (xm - sm) * k;
        float lpm = vm + sm;
        sm = lpm + vm;
        rm[i] = xm - lpm;
        if (rs) {
            float xs = rs[i];
            float vs = (xs - ss) * k;
            float lps = vs + ss;
            ss = lps + vs;
            rs[i] = xs - lps;
        }
    }
    duell_rlc.svf_m = fm_flush(sm);
    duell_rlc.svf_s = fm_flush(ss);
}
#endif

/* -------------------------------------------------------- ANALOG WARMTH --- */
static struct {
    int32_t a, lp[2], top[2], dx[2], dy[2];
} duell_aw;

static void duell_warm_stage(int32_t *l, int32_t *r, uint32_t n)
{
    int32_t tgt = clamp(ul_ext.warm_amt, 0, 100) << 8, a, g, ginv, bias, s0, sh, c, k;
    uint32_t i, ch;
    duell_aw.a += clamp(tgt - duell_aw.a, -64, 64);
    a = duell_aw.a;
    if (!a) {
        memset(&duell_aw, 0, sizeof duell_aw);
        return;
    }
    g = 4096 + a * 5734 / 25600;
    ginv = 16777216 / g;
    bias = a * 7864 / 25600;
    s0 = softclip((bias * g) >> 12);
    sh = a * 17039 / 25600;
    c = 32768 - a * 7864 / 25600;
    k = a >= 2560 ? 32768 : a * 32768 / 2560;
    for (ch = 0; ch < 2u; ch++) {
        int32_t *b = ch ? r : l;
        int32_t lp = duell_aw.lp[ch], top = duell_aw.top[ch], dx = duell_aw.dx[ch], dy = duell_aw.dy[ch];
        for (i = 0; i < n; i++) {
            int32_t x = b[i], u, y, d;
            d = (x << 8) - lp;
            lp += (d >> 6) - (d >> 9);
            u = clamp(x + (((clamp(lp >> 8, -200000, 200000) >> 1) * sh) >> 14), -200000, 200000);
            y = ((softclip(((u + bias) * g) >> 12) - s0) * ginv) >> 12;
            top += (((y - top) >> 1) * c) >> 14;
            y = top - dx + dy - (dy >> 10);
            dx = top;
            dy = y;
            b[i] = k == 32768 ? y : x + ((((y - x) >> 4) * (k >> 4)) >> 7);
        }
        duell_aw.lp[ch] = lp;
        duell_aw.top[ch] = top;
        duell_aw.dx[ch] = dx;
        duell_aw.dy[ch] = dy;
    }
}

#if !defined(__PI32V2__)
static struct {
    float a;
    float lp[2], top[2], dx[2], dy[2];
    float ax1[2], aF1[2];
} duell_aw_f32;

/* Float32 Analog Warmth: TPT ~96 Hz low shelf lift, asymmetric ADAA1 tanh color, HF rolloff, DC blocker */
static void duell_warm_stage_f32(float *l, float *r, uint32_t n)
{
    float tgt = (float)clamp(ul_ext.warm_amt, 0, 100) * 0.01f;
    float da = fm_clampf(tgt - duell_aw_f32.a, -0.0025f, 0.0025f);
    float a, g, ginv, bias, sh, k_top, mix_k, k_lo;
    uint32_t ch, i;
    duell_aw_f32.a += da;
    a = duell_aw_f32.a;
    if (a <= 1e-5f) {
        memset(&duell_aw_f32, 0, sizeof duell_aw_f32);
        return;
    }
    k_lo = 0.01368f; /* ~96 Hz @ 44.1 kHz */
    g = 1.0f + a * 1.40f;
    ginv = 1.0f / g;
    bias = a * 0.24f;
    sh = a * 0.52f;
    k_top = 1.0f - a * 0.24f;
    mix_k = a >= 0.10f ? 1.0f : a * 10.0f;
    for (ch = 0u; ch < 2u; ch++) {
        float *b = ch ? r : l;
        float lp = duell_aw_f32.lp[ch];
        float top = duell_aw_f32.top[ch];
        float dx = duell_aw_f32.dx[ch];
        float dy = duell_aw_f32.dy[ch];
        float x1 = duell_aw_f32.ax1[ch];
        float F1 = duell_aw_f32.aF1[ch];
        for (i = 0u; i < n; i++) {
            float x = b[i];
            float u, y;
            lp += (x - lp) * k_lo;
            u = fm_clampf(x + lp * sh, -6.0f, 6.0f);
            y = fm_asym_tanh_adaa1(u * g, bias, &x1, &F1) * ginv;
            top += (y - top) * k_top;
            y = top - dx + dy * (1.0f - 1.0f / 1024.0f);
            dx = top;
            dy = y;
            b[i] = (mix_k >= 1.0f) ? y : (x + (y - x) * mix_k);
        }
        duell_aw_f32.lp[ch] = fm_flush(lp);
        duell_aw_f32.top[ch] = fm_flush(top);
        duell_aw_f32.dx[ch] = fm_flush(dx);
        duell_aw_f32.dy[ch] = fm_flush(dy);
        duell_aw_f32.ax1[ch] = x1;
        duell_aw_f32.aF1[ch] = F1;
    }
}
#endif

/* ----------------------------------------------------------- BASS MONO --- */
static int32_t duell_bm_lp;

static void duell_bass_mono(int32_t *l, int32_t *r, uint32_t n)
{
    int32_t amt = clamp(ul_ext.bass_mono, 0, 100);
    int32_t lp = duell_bm_lp, att;
    uint32_t i;
    if (!amt) {
        duell_bm_lp = 0;
        return;
    }
    att = amt * 32768 / 100;   /* 0..32768 (100% attenuates low side completely) */
    for (i = 0; i < n; i++) {
        int32_t side = (l[i] - r[i]) >> 1;
        int32_t rm;
        lp += ((side << 8) - lp) >> 6;   /* ~110 Hz side low-pass */
        rm = ((lp >> 8) * att) >> 15;
        l[i] -= rm;
        r[i] += rm;
    }
    duell_bm_lp = lp;
}

#if !defined(__PI32V2__)
typedef struct {
    float z1, z2;
} duell_bq_st_t;

typedef struct {
    float b0, b1, b2, a1, a2;
} duell_bq_coef_t;

static struct {
    uint8_t inited;
    float att;
    duell_bq_coef_t lp, hp;
    /* Cascaded 2x Butterworth biquads (LR4, 24 dB/oct @ 120 Hz) for M and S */
    duell_bq_st_t m_lp[2], m_hp[2];
    duell_bq_st_t s_lp[2], s_hp[2];
} duell_bm_f32;

static inline float duell_bq_step(const duell_bq_coef_t *c, duell_bq_st_t *st, float x)
{
    float y = c->b0 * x + st->z1;
    st->z1 = c->b1 * x - c->a1 * y + st->z2;
    st->z2 = c->b2 * x - c->a2 * y;
    return y;
}

static void duell_bm_lr4_init(void)
{
    const double fc = 120.0;
    const double fs = (double)FS;
    const double w0 = 2.0 * 3.14159265358979323846 * fc / fs;
    const double cw = cos(w0);
    const double sw = sin(w0);
    const double alpha = sw * 0.70710678118654752440; /* Butterworth Q = 1 / sqrt(2) */
    const double a0 = 1.0 + alpha;
    duell_bm_f32.lp.b0 = (float)(((1.0 - cw) * 0.5) / a0);
    duell_bm_f32.lp.b1 = (float)((1.0 - cw) / a0);
    duell_bm_f32.lp.b2 = duell_bm_f32.lp.b0;
    duell_bm_f32.lp.a1 = (float)((-2.0 * cw) / a0);
    duell_bm_f32.lp.a2 = (float)((1.0 - alpha) / a0);

    duell_bm_f32.hp.b0 = (float)(((1.0 + cw) * 0.5) / a0);
    duell_bm_f32.hp.b1 = (float)(-(1.0 + cw) / a0);
    duell_bm_f32.hp.b2 = duell_bm_f32.hp.b0;
    duell_bm_f32.hp.a1 = duell_bm_f32.lp.a1;
    duell_bm_f32.hp.a2 = duell_bm_f32.lp.a2;
    duell_bm_f32.inited = 1u;
}

/* Complementary 4th-order Linkwitz-Riley (LR4, 24 dB/oct @ 120 Hz) M/S bass mono:
 * splits both Mid and Side through matched LR4 LP4 + HP4 pairs so M_lo + M_hi has
 * flat 0 dB magnitude and exact allpass phase alignment with S_hi. */
static void duell_bass_mono_f32(float *l, float *r, uint32_t n)
{
    int32_t amt = clamp(ul_ext.bass_mono, 0, 100);
    float tgt = (float)amt * 0.01f;
    uint32_t i;
    if (!amt && duell_bm_f32.att <= 1e-5f) {
        memset(duell_bm_f32.m_lp, 0, sizeof duell_bm_f32.m_lp);
        memset(duell_bm_f32.m_hp, 0, sizeof duell_bm_f32.m_hp);
        memset(duell_bm_f32.s_lp, 0, sizeof duell_bm_f32.s_lp);
        memset(duell_bm_f32.s_hp, 0, sizeof duell_bm_f32.s_hp);
        duell_bm_f32.att = 0.0f;
        return;
    }
    if (!duell_bm_f32.inited)
        duell_bm_lr4_init();
    for (i = 0u; i < n; i++) {
        float m = 0.5f * (l[i] + r[i]);
        float s = 0.5f * (l[i] - r[i]);
        float m_lo, m_hi, s_lo, s_hi, m_out, s_out;
        duell_bm_f32.att += fm_clampf(tgt - duell_bm_f32.att, -0.002f, 0.002f);
        m_lo = duell_bq_step(&duell_bm_f32.lp, &duell_bm_f32.m_lp[1],
                             duell_bq_step(&duell_bm_f32.lp, &duell_bm_f32.m_lp[0], m));
        m_hi = duell_bq_step(&duell_bm_f32.hp, &duell_bm_f32.m_hp[1],
                             duell_bq_step(&duell_bm_f32.hp, &duell_bm_f32.m_hp[0], m));
        s_lo = duell_bq_step(&duell_bm_f32.lp, &duell_bm_f32.s_lp[1],
                             duell_bq_step(&duell_bm_f32.lp, &duell_bm_f32.s_lp[0], s));
        s_hi = duell_bq_step(&duell_bm_f32.hp, &duell_bm_f32.s_hp[1],
                             duell_bq_step(&duell_bm_f32.hp, &duell_bm_f32.s_hp[0], s));
        m_out = m_lo + m_hi;
        s_out = (1.0f - duell_bm_f32.att) * s_lo + s_hi;
        l[i] = m_out + s_out;
        r[i] = m_out - s_out;
    }
    for (i = 0u; i < 2u; i++) {
        duell_bm_f32.m_lp[i].z1 = fm_flush(duell_bm_f32.m_lp[i].z1);
        duell_bm_f32.m_lp[i].z2 = fm_flush(duell_bm_f32.m_lp[i].z2);
        duell_bm_f32.m_hp[i].z1 = fm_flush(duell_bm_f32.m_hp[i].z1);
        duell_bm_f32.m_hp[i].z2 = fm_flush(duell_bm_f32.m_hp[i].z2);
        duell_bm_f32.s_lp[i].z1 = fm_flush(duell_bm_f32.s_lp[i].z1);
        duell_bm_f32.s_lp[i].z2 = fm_flush(duell_bm_f32.s_lp[i].z2);
        duell_bm_f32.s_hp[i].z1 = fm_flush(duell_bm_f32.s_hp[i].z1);
        duell_bm_f32.s_hp[i].z2 = fm_flush(duell_bm_f32.s_hp[i].z2);
    }
}
#endif

/* ----------------------------------------------------- STOP ALL FX FLUSH --- */
static struct {
    uint8_t st;     /* 0 idle, 1 fade down, 2 fade up */
    int32_t g;      /* Q15 gain 32768 -> 0 -> 32768 */
} duell_fl;

static void duell_fx_flush_clear(void)
{
    memset(dly_buf, 0, sizeof dly_buf);
    memset(cho_buf, 0, sizeof cho_buf);
    memset(rev_comb, 0, sizeof rev_comb);
    memset(&rev_u, 0, sizeof rev_u);
    memset(&hl, 0, sizeof hl);
    memset(&duell_bbd, 0, sizeof duell_bbd);
    memset(&duell_rlc, 0, sizeof duell_rlc);
#if FELUCCA_UNLEASHED
    memset(&qgd, 0, sizeof qgd);
    memset(&afb, 0, sizeof afb);
    memset(afb_lines, 0, sizeof afb_lines);
    memset(afb_shim_buf, 0, sizeof afb_shim_buf);
    rev_ul_clear();
#endif
}

static void duell_fx_flush_apply(int32_t *wet_m, int32_t *rev_sd, int32_t *cho_sd, uint32_t n)
{
    uint32_t i;
    if (fx_flush_req) {
        fx_flush_req = 0;
        if (!duell_fl.st) {
            duell_fl.st = 1u;
            duell_fl.g = 32768;
        }
    }
    if (!duell_fl.st)
        return;
    for (i = 0; i < n; i++) {
        if (duell_fl.st == 1u) {
            duell_fl.g -= 32;            /* ~23 ms smooth fade down */
            if (duell_fl.g <= 0) {
                duell_fl.g = 0;
                duell_fx_flush_clear();
                duell_fl.st = 2u;
            }
        } else {
            duell_fl.g += 36;            /* ~20 ms smooth fade up over clean buffers */
            if (duell_fl.g >= 32768) {
                duell_fl.g = 32768;
                duell_fl.st = 0u;
                break;
            }
        }
        wet_m[i] = mulq15(wet_m[i], duell_fl.g);
        if (rev_sd) rev_sd[i] = mulq15(rev_sd[i], duell_fl.g);
        if (cho_sd) cho_sd[i] = mulq15(cho_sd[i], duell_fl.g);
    }
}

/* PATCH TRIM: centered at 64 (trim_off == 0 -> 4096 Q12, 0 dB), -12 dB .. +12 dB */
static inline int32_t duell_trim_q12(int8_t trim_off)
{
    static const uint16_t TRIM_Q12[17] = {
        1028, 1223, 1455, 1730, 2058, 2448, 2911, 3461,
        4096,
        4871, 5793, 6889, 8192, 9742, 11585, 13777, 16307
    };
    int32_t v, idx, frac, a, b;
    if (!trim_off)
        return 4096;
    v = clamp(64 + (int32_t)trim_off, 0, 127);
    if (v <= 64) {
        idx = (v * 8) >> 6;
        frac = (v * 8) & 63;
        a = TRIM_Q12[idx];
        b = TRIM_Q12[idx + 1];
    } else {
        int32_t u = v - 64;
        idx = 8 + ((u * 8) / 63);
        frac = (u * 8) % 63;
        a = TRIM_Q12[idx];
        b = idx < 16 ? TRIM_Q12[idx + 1] : TRIM_Q12[16];
        return a + ((b - a) * frac) / 63;
    }
    return a + (((b - a) * frac) >> 6);
}

#endif /* UNLEASHED_DUELL_FX_C */
