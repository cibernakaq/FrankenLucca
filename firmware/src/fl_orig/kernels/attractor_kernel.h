/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #69 ATTRACTOR — Audio-Rate Chaotic ODEs & Cellular Automata Kernel:
 *   - 6 Synthesis Systems:
 *       0: LORENZ   - RK2 continuous chaotic butterfly, pitch-normalized step rate + soft tanh trap
 *       1: CHUA     - Chua double-scroll circuit with smooth C-inf diode nonlinearity
 *       2: ROSSLER  - Smooth spiral-fold chaos
 *       3: HALVOR   - Halvorsen cyclically symmetric 3-axis harmonic attractor
 *       4: CA-R110  - 1D Elementary Cellular Automata Rule 30/110 wavetable-step osc + cubic smoothing
 *       5: GRAY-RD  - 1D Gray-Scott reaction-diffusion standing wave field -> 16 complex-phasor harmonics
 *   - Dedicated LF chaotic Lorenz modulator driving 6 sonic destinations
 *   - Key-tracked ZDF SVF damping + 2x-oversampled HIIR / ADAA2 tanh drive stage
 * Zero mutable globals, zero heap, zero dependency on Felucca core headers. */
#ifndef FL_ORIG_ATTRACTOR_KERNEL_H
#define FL_ORIG_ATTRACTOR_KERNEL_H

#include "../fl_orig_dsp.h"
#include "../fl_orig_wdf.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    FL_ATT_LORENZ = 0,
    FL_ATT_CHUA,
    FL_ATT_ROSSLER,
    FL_ATT_HALVOR,
    FL_ATT_CA_R110,
    FL_ATT_GRAY_RD,
    FL_ATT_SYS_N
};

typedef struct {
    uint8_t depth;  /* 0..127 master chaos modulation depth (default 84) */
    uint8_t rate;   /* 0..127 LF chaotic orbit speed (0.35..10 Hz, default 52) */
    uint8_t d_pit;  /* 0..127 pitch drift/vibrato depth (default 58) */
    uint8_t d_flt;  /* 0..127 ZDF SVF cutoff & res depth (default 96) */
    uint8_t d_fld;  /* 0..127 wavefold/PM symmetry depth (default 72) */
    uint8_t d_amp;  /* 0..127 amplitude breathing/tremolo depth (default 44) */
    uint8_t d_pan;  /* 0..127 3D orbital stereo pan depth (default 78) */
    uint8_t d_sub;  /* 0..127 chaotic sub-harmonic depth (default 38) */
} fl_attractor_mod_cfg_t;

typedef struct {
    float    ox;
    float    oy;
    float    bifurc;
    float    rd_u[16];
    uint16_t ca_state;
    uint16_t rd_mask;
    uint8_t  sys;
    uint8_t  ca_pushed;
} fl_attractor_vis_out_t;

typedef struct {
    float           x, y, z;             /* 3D chaotic ODE state */
    float           lx, ly, lz;          /* Dedicated LF chaotic modulator (0.35..10 Hz) */
    float           mod_x, mod_y, mod_z; /* Slow smoothed chaos modulators */
    float           ph;                  /* Fundamental phase [0, 1) */
    float           ph_cr, ph_ci;        /* Unit-circle complex phasor for GRAY-RD */
    fl_tpt_smooth_t sm_chaos;
    fl_tpt_smooth_t sm_couple;
    fl_tpt_smooth_t sm_bifurc;
    fl_tpt_smooth_t sm_damp;
    float           svf_s1, svf_s2;
    float           svf_s1_s, svf_s2_s;
    float           dc_x, dc_y;
    float           dc_xs, dc_ys;
#if !defined(__PI32V2__)
    flm_hiir_2x_t   hiir_l_up;
    flm_hiir_2x_t   hiir_l_dn;
    flm_hiir_2x_t   hiir_s_up;
    flm_hiir_2x_t   hiir_s_dn;
    flm_adaa2_t     adaa_l;
    flm_adaa2_t     adaa_s;
#else
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_s_x1, adaa_s_F1;
#endif
    float           rd_u[16];            /* Gray-Scott activator */
    float           rd_v[16];            /* Gray-Scott inhibitor */
    float           harm_cur[16];        /* Smoothed 16 harmonic weights */
    float           ca_cur[16];          /* Current CA 16-pt zero-DC wavetable */
    float           ca_prev[16];         /* Previous CA 16-pt zero-DC wavetable */
    float           ca_xfade;            /* Crossfade progress [0, 1] */
    uint32_t        rng;
    uint32_t        ca_gen;
    uint16_t        ca_state;
    uint8_t         sys;
    uint8_t         inited;
    float           sub_ph;
} fl_attractor_vst_t;

static inline float fl_att_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float fl_att_flushf(float x)
{
    if (!(x >= -64.0f && x <= 64.0f))
        return 0.0f;
    return flm_flush(x);
}

static inline float fl_att_wrap01(float x)
{
    x -= flm_floorf(x);
    if (x < 0.0f) x += 1.0f;
    if (x >= 1.0f) x -= 1.0f;
    return x;
}

static inline uint32_t fl_att_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x41545452u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float fl_att_rand01(uint32_t *s)
{
    return (float)(fl_att_rng(s) >> 8) * (1.0f / 16777216.0f);
}

static inline void fl_att_mod_cfg_default(fl_attractor_mod_cfg_t *cfg)
{
    cfg->depth = 84u;
    cfg->rate  = 52u;
    cfg->d_pit = 58u;
    cfg->d_flt = 96u;
    cfg->d_fld = 72u;
    cfg->d_amp = 44u;
    cfg->d_pan = 78u;
    cfg->d_sub = 38u;
}

static inline void fl_att_build_ca_table(uint16_t state, float sync01, float bifurc01, float *out_tbl)
{
    float sum = 0.0f;
    uint32_t k;
    for (k = 0u; k < 16u; k++) {
        float bit = ((state >> k) & 1u) ? 0.78f : -0.78f;
        float fund = (0.35f + 0.55f * sync01) * flm_sin_turns((float)k * (1.0f / 16.0f));
        float fold = (bifurc01 > 0.05f) ? (0.28f * bifurc01 * flm_sin_turns((float)k * (3.0f / 16.0f))) : 0.0f;
        float v = bit + fund + fold;
        out_tbl[k] = v;
        sum += v;
    }
    sum *= (1.0f / 16.0f);
    for (k = 0u; k < 16u; k++)
        out_tbl[k] = fl_att_clampf(out_tbl[k] - sum, -1.35f, 1.35f);
}

static inline uint16_t fl_att_step_ca(uint16_t cur, float chaos01, float bifurc01, uint32_t *rng)
{
    uint16_t nxt = 0u;
    uint32_t c;
    uint8_t use_r30_prob = (chaos01 > 0.35f) ? 1u : 0u;
    float r30_mix = fl_att_clampf((chaos01 - 0.35f) * 1.65f, 0.0f, 1.0f);

    for (c = 0u; c < 16u; c++) {
        uint32_t l = (cur >> ((c + 15u) & 15u)) & 1u;
        uint32_t m = (cur >> c) & 1u;
        uint32_t r = (cur >> ((c + 1u) & 15u)) & 1u;
        uint32_t pat = (l << 2) | (m << 1) | r;
        uint32_t b110 = (110u >> pat) & 1u;
        uint32_t b30  = (30u >> pat) & 1u;
        uint32_t bit = (use_r30_prob && fl_att_rand01(rng) < r30_mix) ? b30 : b110;
        if (bifurc01 > 0.15f && fl_att_rand01(rng) < (bifurc01 * 0.08f))
            bit ^= 1u;
        if (bit)
            nxt |= (uint16_t)(1u << c);
    }
    if (nxt == 0u || nxt == 0xFFFFu)
        nxt = (uint16_t)(0x2492u ^ (uint16_t)(fl_att_rng(rng) & 0x0FFFu));
    return nxt;
}

static inline void fl_att_seed_system(fl_attractor_vst_t *vs, uint32_t sys, uint32_t vi,
                                      float chaos01, float sync01, float bifurc01)
{
    float jit = ((float)(vi & 7u) - 3.5f) * 0.03f;
    uint32_t k;
    vs->sys = (uint8_t)sys;

    switch (sys) {
    case FL_ATT_LORENZ:
        vs->x = 8.2f + jit * 4.0f;
        vs->y = 9.0f - jit * 3.0f;
        vs->z = 26.5f + jit * 2.0f;
        break;
    case FL_ATT_CHUA:
        vs->x = 1.15f + jit * 0.25f;
        vs->y = 0.08f - jit * 0.05f;
        vs->z = -1.25f + jit * 0.30f;
        break;
    case FL_ATT_ROSSLER:
        vs->x = 4.2f + jit * 1.5f;
        vs->y = -3.4f - jit * 1.2f;
        vs->z = 0.24f;
        break;
    case FL_ATT_HALVOR:
        vs->x = -1.48f + jit * 0.35f;
        vs->y = -1.51f - jit * 0.30f;
        vs->z = 2.04f + jit * 0.25f;
        break;
    case FL_ATT_CA_R110:
        vs->ca_state = (uint16_t)(0x0116u ^ (uint16_t)((vi * 0x1357u) & 0x3FFFu));
        if (vs->ca_state == 0u || vs->ca_state == 0xFFFFu)
            vs->ca_state = 0x2492u;
        fl_att_build_ca_table(vs->ca_state, sync01, bifurc01, vs->ca_cur);
        for (k = 0u; k < 16u; k++)
            vs->ca_prev[k] = vs->ca_cur[k];
        vs->ca_xfade = 1.0f;
        vs->ca_gen = 0u;
        break;
    case FL_ATT_GRAY_RD:
    default:
        for (k = 0u; k < 16u; k++) {
            vs->rd_u[k] = 1.0f;
            vs->rd_v[k] = 0.0f;
        }
        for (k = 5u; k <= 10u; k++) {
            vs->rd_u[k] = 0.48f + 0.06f * jit;
            vs->rd_v[k] = 0.26f + 0.05f * flm_sin_turns((float)k * 0.25f + chaos01);
        }
        for (k = 0u; k < 16u; k++)
            vs->harm_cur[k] = (k == 0u) ? 0.85f : (0.35f / (float)(k + 1u));
        break;
    }
}

static inline void fl_att_step_gray_rd(fl_attractor_vst_t *vs, float chaos01, float couple01,
                                       float bifurc01, float damp01, float sync01,
                                       float *out_harm16)
{
    uint32_t step, k;
    float F = 0.022f + 0.036f * chaos01;
    float kk = 0.052f + 0.012f * bifurc01;
    float Du = 0.15f * (0.65f + 0.55f * couple01);
    float Dv = 0.075f * (0.65f + 0.55f * couple01);
    float dt_rd = 0.78f;

    for (step = 0u; step < 4u; step++) {
        float nu[16], nv[16];
        float v_sum = 0.0f;
        for (k = 0u; k < 16u; k++) {
            uint32_t kl = (k + 15u) & 15u;
            uint32_t kr = (k + 1u) & 15u;
            float u = vs->rd_u[k];
            float v = vs->rd_v[k];
            float lu = vs->rd_u[kl] - 2.0f * u + vs->rd_u[kr];
            float lv = vs->rd_v[kl] - 2.0f * v + vs->rd_v[kr];
            float uvv = u * v * v;
            float du = Du * lu - uvv + F * (1.0f - u);
            float dv = Dv * lv + uvv - (F + kk) * v;
            nu[k] = fl_att_clampf(u + dt_rd * du, 0.0f, 1.0f);
            nv[k] = fl_att_clampf(v + dt_rd * dv, 0.0f, 1.0f);
            v_sum += nv[k];
        }
        for (k = 0u; k < 16u; k++) {
            vs->rd_u[k] = nu[k];
            vs->rd_v[k] = nv[k];
        }
        if (v_sum < 0.08f) {
            uint32_t idx = fl_att_rng(&vs->rng) & 15u;
            vs->rd_v[idx] = 0.28f;
            vs->rd_v[(idx + 1u) & 15u] = 0.24f;
            vs->rd_u[idx] = 0.50f;
        }
    }

    {
        float e_sum = 0.0f;
        float norm;
        for (k = 0u; k < 16u; k++) {
            float pat = (1.0f - vs->rd_u[k]) * 0.80f + vs->rd_v[k] * 1.25f;
            float roll = 1.0f / (1.0f + (0.28f + 0.55f * damp01) * (float)k);
            float odd_boost = ((k & 1u) == 0u) ? (1.0f + 0.35f * bifurc01) : (1.0f - 0.18f * bifurc01);
            float h = pat * roll * odd_boost;
            if (k == 0u)
                h = h * 0.45f + 0.55f + 0.35f * sync01;
            out_harm16[k] = fl_att_clampf(h, 0.0f, 1.25f);
            e_sum += out_harm16[k] * out_harm16[k];
        }
        norm = 0.88f / flm_sqrtf(e_sum > 0.12f ? e_sum : 0.12f);
        if (norm > 1.35f) norm = 1.35f;
        for (k = 0u; k < 16u; k++)
            out_harm16[k] *= norm;
    }
}

static inline float fl_att_sample_ca_hermite(const float *tbl, float ph)
{
    float pos = fl_att_wrap01(ph) * 16.0f;
    uint32_t i1 = (uint32_t)pos & 15u;
    float frac = pos - (float)(uint32_t)pos;
    uint32_t i0 = (i1 + 15u) & 15u;
    uint32_t i2 = (i1 + 1u) & 15u;
    uint32_t i3 = (i1 + 2u) & 15u;
    return flm_hermite4(frac, tbl[i0], tbl[i1], tbl[i2], tbl[i3]);
}

static inline void fl_attractor_note_on(fl_attractor_vst_t *vs, uint32_t vi, uint32_t rng_seed,
                                        uint32_t sys, float chaos01, float couple01,
                                        float bifurc01, float damp01, float sync01)
{
    memset(vs, 0, sizeof *vs);
    vs->rng = rng_seed ? rng_seed : 0x41545431u;
    if (sys >= FL_ATT_SYS_N)
        sys = FL_ATT_LORENZ;

    fl_tpt_smooth_snap(&vs->sm_chaos, chaos01);
    fl_tpt_smooth_snap(&vs->sm_couple, couple01);
    fl_tpt_smooth_snap(&vs->sm_bifurc, bifurc01);
    fl_tpt_smooth_snap(&vs->sm_damp, damp01);

    vs->ph = 0.0f;
    vs->ph_cr = 1.0f;
    vs->ph_ci = 0.0f;
    vs->lx = 0.8f + 0.45f * (float)((vi & 3u) + 1u);
    vs->ly = -1.1f + 0.35f * (float)(vi % 5u);
    vs->lz = 18.0f + 1.5f * (float)(vi & 3u);

    fl_att_seed_system(vs, sys, vi, chaos01, sync01, bifurc01);

#if !defined(__PI32V2__)
    flm_hiir_2x_init(&vs->hiir_l_up);
    flm_hiir_2x_init(&vs->hiir_l_dn);
    flm_hiir_2x_init(&vs->hiir_s_up);
    flm_hiir_2x_init(&vs->hiir_s_dn);
    flm_adaa2_init(&vs->adaa_l);
    flm_adaa2_init(&vs->adaa_s);
#endif
    vs->inited = 1u;
}

static inline void fl_attractor_render(fl_attractor_vst_t *vs,
                                       float sample_rate,
                                       float dt_base,
                                       uint32_t sys,
                                       float tgt_chaos,
                                       float tgt_couple,
                                       float tgt_bifurc,
                                       float tgt_damp,
                                       float sync01,
                                       float spread01,
                                       float drive01,
                                       float mw01,
                                       const fl_attractor_mod_cfg_t *amc_in,
                                       uint32_t vi,
                                       float *mid_out,
                                       float *side_out,
                                       uint32_t n,
                                       fl_attractor_vis_out_t *vis_out)
{
    fl_attractor_mod_cfg_t def_cfg;
    const fl_attractor_mod_cfg_t *amc = amc_in;
    float fs = sample_rate > 1.0f ? sample_rate : 44100.0f;
    float dt_b = fl_att_clampf(dt_base, 1e-5f, 0.25f);
    float f0_hz = dt_b * fs;
    float g_sm = fl_tpt_smooth_G(55.0f, fs);
    int has_stereo = (spread01 > 0.01f);
    float drv_gain = 1.0f + 1.55f * drive01;
    float drv_comp = 1.0f / (1.0f + 0.42f * drive01);
    float k_sync = 0.04f + 0.72f * sync01;
    float tgt_harm[16];
    float h_eff[16];
    float ph, x, y, z, ph_cr, ph_ci;
    float svf_s1, svf_s2, svf_s1_s, svf_s2_s;
    float dc_x, dc_y, dc_xs, dc_ys;
    float vis_ox = 0.0f, vis_oy = 0.0f;
    uint8_t ca_pushed = 0u;
    float a1_svf = 0.0f, a2_svf = 0.0f, a3_svf = 0.0f;
    uint32_t i;

    if (!vs || !mid_out || n == 0u)
        return;

    if (!amc) {
        fl_att_mod_cfg_default(&def_cfg);
        amc = &def_cfg;
    }

    if (sys >= FL_ATT_SYS_N)
        sys = FL_ATT_LORENZ;

    if (sys != vs->sys)
        fl_att_seed_system(vs, sys, vi, tgt_chaos, sync01, tgt_bifurc);

    if (sys == FL_ATT_GRAY_RD) {
        uint32_t k;
        fl_att_step_gray_rd(vs, tgt_chaos, tgt_couple, tgt_bifurc, tgt_damp, sync01, tgt_harm);
        for (k = 0u; k < 16u; k++) {
            float h_dt, aa;
            vs->harm_cur[k] += 0.30f * (tgt_harm[k] - vs->harm_cur[k]);
            h_dt = dt_b * (float)(k + 1u);
            aa = (h_dt >= 0.46f) ? 0.0f : ((h_dt > 0.34f) ? ((0.46f - h_dt) / 0.12f) : 1.0f);
            h_eff[k] = vs->harm_cur[k] * aa;
        }
    }

    ph = vs->ph;
    x = vs->x; y = vs->y; z = vs->z;
    ph_cr = vs->ph_cr; ph_ci = vs->ph_ci;
    svf_s1 = vs->svf_s1; svf_s2 = vs->svf_s2;
    svf_s1_s = vs->svf_s1_s; svf_s2_s = vs->svf_s2_s;
    dc_x = vs->dc_x; dc_y = vs->dc_y;
    dc_xs = vs->dc_xs; dc_ys = vs->dc_ys;

    for (i = 0u; i < n; i++) {
        float chaos  = fl_att_clampf(fl_tpt_smooth_step(&vs->sm_chaos,  tgt_chaos,  g_sm), 0.0f, 1.0f);
        float couple = fl_att_clampf(fl_tpt_smooth_step(&vs->sm_couple, tgt_couple, g_sm), 0.0f, 1.0f);
        float bifurc = fl_att_clampf(fl_tpt_smooth_step(&vs->sm_bifurc, tgt_bifurc, g_sm), 0.0f, 1.0f);
        float damp   = fl_att_clampf(fl_tpt_smooth_step(&vs->sm_damp,   tgt_damp,   g_sm), 0.0f, 1.0f);

        /* Dedicated LF Chaotic Lorenz Modulator (0.35..10 Hz) */
        float lf_rate_hz = 0.35f * flm_exp2f(((float)amc->rate * (1.0f / 127.0f)) * 4.8f);
        float lh = (lf_rate_hz / fs) * 1.45f;
        float lx = vs->lx, ly = vs->ly, lz = vs->lz;
        float ldx = 10.0f * (ly - lx);
        float ldy = lx * ((27.0f + 4.0f * chaos) - lz) - ly;
        float ldz = lx * ly - 2.6667f * lz;
        float mx, my, mz;
        float c_depth, d_pit, d_flt, d_fld, d_amp, d_pan, d_sub;
        float pitch_drift, ph_next;
        uint8_t wrapped = 0u;
        float sig_l = 0.0f, sig_r = 0.0f;
        float filt_l, filt_r;
        float fold_drv, fold_bias, amp_mod, sub_s = 0.0f;
        float mid_in, pan_orb, side_in, mid_drv, mid_dc;

        lx = fl_att_clampf(lx + lh * ldx, -32.0f, 32.0f);
        ly = fl_att_clampf(ly + lh * ldy, -36.0f, 36.0f);
        lz = fl_att_clampf(lz + lh * ldz,   0.0f, 54.0f);
        vs->lx = lx; vs->ly = ly; vs->lz = lz;
        mx = fl_att_clampf(lx * 0.055f, -1.0f, 1.0f);
        my = fl_att_clampf(ly * 0.048f, -1.0f, 1.0f);
        mz = fl_att_clampf((lz - 25.0f) * 0.055f, -1.0f, 1.0f);
        vs->mod_x += 0.008f * (mx - vs->mod_x);
        vs->mod_y += 0.008f * (my - vs->mod_y);
        vs->mod_z += 0.008f * (mz - vs->mod_z);
        c_depth = fl_att_clampf(((float)amc->depth * (1.0f / 127.0f)) * (0.45f + 0.55f * chaos) *
                                (1.0f - 0.55f * sync01) + 0.35f * mw01, 0.0f, 1.25f);
        d_pit = c_depth * ((float)amc->d_pit * (1.0f / 127.0f));
        d_flt = c_depth * ((float)amc->d_flt * (1.0f / 127.0f));
        d_fld = c_depth * ((float)amc->d_fld * (1.0f / 127.0f));
        d_amp = c_depth * ((float)amc->d_amp * (1.0f / 127.0f));
        d_pan = c_depth * ((float)amc->d_pan * (1.0f / 127.0f));
        d_sub = c_depth * ((float)amc->d_sub * (1.0f / 127.0f));

        pitch_drift = 1.0f + (0.042f * d_pit * (1.0f - 0.72f * sync01)) * vs->mod_x;
        ph_next = ph + dt_b * pitch_drift;
        if (ph_next >= 1.0f) {
            ph_next -= flm_floorf(ph_next);
            wrapped = 1u;
        }
        ph = ph_next;

        if (sys <= FL_ATT_HALVOR) {
            float t_nat = (sys == FL_ATT_LORENZ) ? 0.76f :
                          (sys == FL_ATT_CHUA)   ? 2.65f :
                          (sys == FL_ATT_ROSSLER)? 6.08f : 2.15f;
            float speed_mul = 1.0f + 0.30f * (bifurc - 0.5f);
            float h_tot = dt_b * t_nat * speed_mul;
            uint32_t n_sub = (uint32_t)(h_tot / 0.014f) + 1u;
            float h, s_ph, c_ph;
            uint32_t s_i;

            if (n_sub < 2u) n_sub = 2u;
            if (n_sub > 12u) n_sub = 12u;
            h = fl_att_clampf(h_tot / (float)n_sub, 1e-5f, 0.018f);
            s_ph = flm_sin_turns(ph);
            c_ph = flm_cosf(FLM_TAU * ph);

            if (!(x >= -40.0f && x <= 40.0f && y >= -40.0f && y <= 40.0f && z >= -20.0f && z <= 80.0f)) {
                fl_att_seed_system(vs, sys, vi, chaos, sync01, bifurc);
                x = vs->x; y = vs->y; z = vs->z;
            }

            if (sys == FL_ATT_LORENZ) {
                float sigma = 10.0f + 4.5f * couple;
                float rho   = 20.5f + 26.0f * chaos;
                float beta  = 2.6666667f + 0.8f * (bifurc - 0.5f);
                float fx = k_sync * 22.0f * s_ph;
                float fy = k_sync * 16.0f * c_ph;
                float z_eq = rho - 1.0f;
                float ox, oy, oz;

                for (s_i = 0u; s_i < n_sub; s_i++) {
                    float dz0 = z - z_eq;
                    float r2 = x * x + y * y + dz0 * dz0;
                    float trap = (r2 > 750.0f) ? (12.0f * flm_tanhf((r2 - 750.0f) * 0.002f)) : 0.0f;
                    float k1x = sigma * (y - x) + fx - trap * x;
                    float k1y = x * (rho - z) - y + fy - trap * y;
                    float k1z = x * y - beta * z - trap * dz0;

                    float pmx = x + h * k1x;
                    float pmy = y + h * k1y;
                    float pmz = z + h * k1z;
                    float mdz = pmz - z_eq;
                    float mr2 = pmx * pmx + pmy * pmy + mdz * mdz;
                    float mtrap = (mr2 > 750.0f) ? (12.0f * flm_tanhf((mr2 - 750.0f) * 0.002f)) : 0.0f;
                    float k2x = sigma * (pmy - pmx) + fx - mtrap * pmx;
                    float k2y = pmx * (rho - pmz) - pmy + fy - mtrap * pmy;
                    float k2z = pmx * pmy - beta * pmz - mtrap * mdz;

                    x = fl_att_clampf(x + 0.5f * h * (k1x + k2x), -36.0f, 36.0f);
                    y = fl_att_clampf(y + 0.5f * h * (k1y + k2y), -38.0f, 38.0f);
                    z = fl_att_clampf(z + 0.5f * h * (k1z + k2z), -6.0f, 72.0f);
                }
                ox = x * (1.0f / 11.8f);
                oy = y * (1.0f / 14.8f);
                oz = (z - z_eq) * (1.0f / 12.0f);
                sig_l = 0.72f * ox + 0.28f * oz;
                sig_r = 0.68f * oy - 0.32f * oz;
                vis_ox = ox;
                vis_oy = oz;
            } else if (sys == FL_ATT_CHUA) {
                float alpha = 14.6f + 1.35f * chaos;
                float beta  = 25.2f + 2.6f * couple + 1.8f * chaos;
                float m0    = -1.143f - 0.06f * bifurc;
                float m1    = -0.714f;
                float dm    = 0.5f * (m0 - m1);
                float fx    = k_sync * 5.8f * s_ph;
                float fy    = k_sync * 3.4f * c_ph;
                float ox, oy, oz;

                for (s_i = 0u; s_i < n_sub; s_i++) {
                    float ap = flm_sqrtf((x + 1.0f) * (x + 1.0f) + 0.0025f);
                    float am = flm_sqrtf((x - 1.0f) * (x - 1.0f) + 0.0025f);
                    float hx = m1 * x + dm * (ap - am);
                    float r2 = x * x + y * y + z * z;
                    float trap = (r2 > 14.0f) ? (8.0f * flm_tanhf((r2 - 14.0f) * 0.12f)) : 0.0f;
                    float k1x = alpha * (y - x - hx) + fx - trap * x;
                    float k1y = x - y + z + fy - trap * y;
                    float k1z = -beta * y - trap * z;

                    float pmx = x + h * k1x;
                    float pmy = y + h * k1y;
                    float pmz = z + h * k1z;
                    float map = flm_sqrtf((pmx + 1.0f) * (pmx + 1.0f) + 0.0025f);
                    float mam = flm_sqrtf((pmx - 1.0f) * (pmx - 1.0f) + 0.0025f);
                    float mhx = m1 * pmx + dm * (map - mam);
                    float mr2 = pmx * pmx + pmy * pmy + pmz * pmz;
                    float mtrap = (mr2 > 14.0f) ? (8.0f * flm_tanhf((mr2 - 14.0f) * 0.12f)) : 0.0f;
                    float k2x = alpha * (pmy - pmx - mhx) + fx - mtrap * pmx;
                    float k2y = pmx - pmy + pmz + fy - mtrap * pmy;
                    float k2z = -beta * pmy - mtrap * pmz;

                    x = fl_att_clampf(x + 0.5f * h * (k1x + k2x), -4.5f, 4.5f);
                    y = fl_att_clampf(y + 0.5f * h * (k1y + k2y), -2.5f, 2.5f);
                    z = fl_att_clampf(z + 0.5f * h * (k1z + k2z), -5.5f, 5.5f);
                }
                ox = x * 0.62f;
                oy = y * 1.75f;
                oz = z * 0.48f;
                sig_l = 0.66f * ox - 0.34f * oz;
                sig_r = 0.55f * oy + 0.45f * ox;
                vis_ox = ox;
                vis_oy = oz;
            } else if (sys == FL_ATT_ROSSLER) {
                float a = 0.12f + 0.16f * chaos;
                float b = 0.20f + 0.32f * couple;
                float c = 2.8f + 4.4f * bifurc;
                float fx = k_sync * 3.8f * s_ph;
                float fy = k_sync * 3.8f * c_ph;
                float ox, oy, oz;

                for (s_i = 0u; s_i < n_sub; s_i++) {
                    float r2 = x * x + y * y + z * z;
                    float trap = (r2 > 220.0f) ? (6.0f * flm_tanhf((r2 - 220.0f) * 0.008f)) : 0.0f;
                    float k1x = -y - z + fx - trap * x;
                    float k1y = x + a * y + fy - trap * y;
                    float k1z = b + z * (x - c) - trap * z;

                    float pmx = x + h * k1x;
                    float pmy = y + h * k1y;
                    float pmz = z + h * k1z;
                    float mr2 = pmx * pmx + pmy * pmy + pmz * pmz;
                    float mtrap = (mr2 > 220.0f) ? (6.0f * flm_tanhf((mr2 - 220.0f) * 0.008f)) : 0.0f;
                    float k2x = -pmy - pmz + fx - mtrap * pmx;
                    float k2y = pmx + a * pmy + fy - mtrap * pmy;
                    float k2z = b + pmz * (pmx - c) - mtrap * pmz;

                    x = fl_att_clampf(x + 0.5f * h * (k1x + k2x), -22.0f, 22.0f);
                    y = fl_att_clampf(y + 0.5f * h * (k1y + k2y), -22.0f, 22.0f);
                    z = fl_att_clampf(z + 0.5f * h * (k1z + k2z), -4.0f, 28.0f);
                }
                ox = x * 0.135f;
                oy = y * 0.135f;
                oz = (z - 1.5f) * 0.14f;
                sig_l = 0.72f * ox + 0.28f * oz;
                sig_r = 0.72f * oy - 0.28f * oz;
                vis_ox = ox;
                vis_oy = oy;
            } else {
                float a = 1.28f + 0.62f * (1.0f - chaos);
                float cp = 0.16f * couple;
                float fx = k_sync * 5.2f * s_ph;
                float fy = k_sync * 5.2f * c_ph;
                float fz = k_sync * 2.6f * (s_ph - c_ph);
                float ox, oy, oz;

                for (s_i = 0u; s_i < n_sub; s_i++) {
                    float r2 = x * x + y * y + z * z;
                    float trap = (r2 > 110.0f) ? (10.0f * flm_tanhf((r2 - 110.0f) * 0.015f)) : 0.0f;
                    float k1x = -a * x - 4.0f * y - 4.0f * z - y * y + cp * z + fx - trap * x;
                    float k1y = -a * y - 4.0f * z - 4.0f * x - z * z + cp * x + fy - trap * y;
                    float k1z = -a * z - 4.0f * x - 4.0f * y - x * x + cp * y + fz - trap * z;

                    float pmx = x + h * k1x;
                    float pmy = y + h * k1y;
                    float pmz = z + h * k1z;
                    float mr2 = pmx * pmx + pmy * pmy + pmz * pmz;
                    float mtrap = (mr2 > 110.0f) ? (10.0f * flm_tanhf((mr2 - 110.0f) * 0.015f)) : 0.0f;
                    float k2x = -a * pmx - 4.0f * pmy - 4.0f * pmz - pmy * pmy + cp * pmz + fx - mtrap * pmx;
                    float k2y = -a * pmy - 4.0f * pmz - 4.0f * pmx - pmz * pmz + cp * pmx + fy - mtrap * pmy;
                    float k2z = -a * pmz - 4.0f * pmx - 4.0f * pmy - pmx * pmx + cp * pmy + fz - mtrap * pmz;

                    x = fl_att_clampf(x + 0.5f * h * (k1x + k2x), -14.0f, 14.0f);
                    y = fl_att_clampf(y + 0.5f * h * (k1y + k2y), -14.0f, 14.0f);
                    z = fl_att_clampf(z + 0.5f * h * (k1z + k2z), -14.0f, 14.0f);
                }
                ox = (x + 1.0f) * 0.145f;
                oy = (y + 1.0f) * 0.145f;
                oz = (z + 1.0f) * 0.145f;
                sig_l = 0.65f * ox - 0.35f * oz;
                sig_r = 0.65f * oy - 0.35f * oz;
                vis_ox = ox;
                vis_oy = oz;
            }

            if (bifurc > 0.08f) {
                float fld_amt = 0.38f * bifurc;
                float fld_bias = 0.28f * d_fld * vs->mod_z;
                sig_l = sig_l * (1.0f - 0.35f * bifurc) + fld_amt * flm_sin_pi(flm_clampf(sig_l * 2.2f + fld_bias, -2.5f, 2.5f));
                sig_r = sig_r * (1.0f - 0.35f * bifurc) + fld_amt * flm_sin_pi(flm_clampf(sig_r * 2.2f - fld_bias, -2.5f, 2.5f));
            }
        } else if (sys == FL_ATT_CA_R110) {
            float v_prev, v_cur, ca_m, vr_prev, vr_cur, ca_r;
            if (wrapped) {
                uint32_t gen_div = 1u + (uint32_t)((1.0f - couple) * 7.0f + 0.5f);
                vs->ca_gen++;
                if (vs->ca_gen >= gen_div) {
                    uint32_t k;
                    vs->ca_gen = 0u;
                    for (k = 0u; k < 16u; k++)
                        vs->ca_prev[k] = vs->ca_cur[k];
                    vs->ca_state = fl_att_step_ca(vs->ca_state, chaos, bifurc, &vs->rng);
                    fl_att_build_ca_table(vs->ca_state, sync01, bifurc, vs->ca_cur);
                    vs->ca_xfade = 0.0f;
                    ca_pushed = 1u;
                }
            }
            vs->ca_xfade = fl_att_clampf(vs->ca_xfade + dt_b * 1.1f, 0.0f, 1.0f);
            v_prev = fl_att_sample_ca_hermite(vs->ca_prev, ph);
            v_cur  = fl_att_sample_ca_hermite(vs->ca_cur,  ph);
            ca_m = (v_prev + (v_cur - v_prev) * vs->ca_xfade) * 0.70f;
            vr_prev = fl_att_sample_ca_hermite(vs->ca_prev, ph + 0.25f + 0.20f * bifurc);
            vr_cur  = fl_att_sample_ca_hermite(vs->ca_cur,  ph + 0.25f + 0.20f * bifurc);
            ca_r = (vr_prev + (vr_cur - vr_prev) * vs->ca_xfade) * 0.70f;
            sig_l = ca_m;
            sig_r = ca_r;
            vis_ox = ca_m;
            vis_oy = ca_r;
        } else {
            float dt_eff = dt_b * pitch_drift;
            float c_dt, s_dt, ncr, nci, r2, renorm;
            float c_k, s_k, sum_l = 0.0f, sum_r = 0.0f;
            uint32_t k;

            if (dt_eff > 0.44f) dt_eff = 0.44f;
            c_dt = flm_cosf(FLM_TAU * dt_eff);
            s_dt = flm_sin_turns(dt_eff);
            ncr = ph_cr * c_dt - ph_ci * s_dt;
            nci = ph_cr * s_dt + ph_ci * c_dt;
            r2 = ncr * ncr + nci * nci;
            renorm = 1.5f - 0.5f * r2;
            ph_cr = ncr * renorm;
            ph_ci = nci * renorm;

            c_k = ph_cr;
            s_k = ph_ci;
            for (k = 0u; k < 16u; k++) {
                float w = h_eff[k];
                float cn, sn;
                sum_l += s_k * w;
                if (has_stereo)
                    sum_r += ((k & 1u) ? -c_k : s_k) * w;
                cn = c_k * ph_cr - s_k * ph_ci;
                sn = c_k * ph_ci + s_k * ph_cr;
                c_k = cn;
                s_k = sn;
            }
            sig_l = sum_l * 0.72f;
            sig_r = has_stereo ? (sum_r * 0.72f) : sig_l;
            vis_ox = sig_l;
            vis_oy = sig_r;
        }

        if ((i & 7u) == 0u) {
            float bright = fl_att_clampf(1.0f - damp * 0.86f, 0.05f, 1.0f);
            float fc_base = 240.0f * flm_exp2f(bright * 5.8f);
            float fc_kt = f0_hz * (1.8f + 4.2f * bright);
            float fc_c = (fc_base > fc_kt ? fc_base : fc_kt) * flm_exp2f(vs->mod_y * 1.85f * d_flt);
            float fc = fl_att_clampf(fc_c, 95.0f, fs * 0.42f);
            float g_svf = flm_tanf(FLM_PI * fc / fs);
            float k_svf = fl_att_clampf((1.50f - 0.55f * couple) - 0.50f * d_flt * vs->mod_z, 0.25f, 1.85f);
            a1_svf = 1.0f / (1.0f + g_svf * (g_svf + k_svf));
            a2_svf = g_svf * a1_svf;
            a3_svf = g_svf * a2_svf;
        }

        {
            float v3_l = sig_l - svf_s2;
            float v1_l = a1_svf * svf_s1 + a2_svf * v3_l;
            float v2_l = svf_s2 + a2_svf * svf_s1 + a3_svf * v3_l;
            svf_s1 = 2.0f * v1_l - svf_s1;
            svf_s2 = 2.0f * v2_l - svf_s2;
            filt_l = v2_l + 0.12f * couple * v1_l;
        }

        filt_r = filt_l;
        if (has_stereo) {
            float v3_r = sig_r - svf_s2_s;
            float v1_r = a1_svf * svf_s1_s + a2_svf * v3_r;
            float v2_r = svf_s2_s + a2_svf * svf_s1_s + a3_svf * v3_r;
            svf_s1_s = 2.0f * v1_r - svf_s1_s;
            svf_s2_s = 2.0f * v2_r - svf_s2_s;
            filt_r = v2_r + 0.12f * couple * v1_r;
        }

        fold_drv = drv_gain * (1.0f + 0.65f * d_fld * (0.5f + 0.5f * vs->mod_z));
        fold_bias = 0.28f * d_fld * vs->mod_x;
        amp_mod = 1.0f - 0.28f * d_amp * (0.5f - 0.5f * vs->mod_z);
        if (d_sub > 0.01f) {
            vs->sub_ph += 0.5f * dt_b * pitch_drift;
            if (vs->sub_ph >= 1.0f) vs->sub_ph -= flm_floorf(vs->sub_ph);
            sub_s = flm_sin_turns(vs->sub_ph) * 0.22f * d_sub *
                    (0.4f + 0.6f * (vs->mod_z > 0.0f ? vs->mod_z : -vs->mod_z));
        }
        mid_in  = fl_att_clampf((has_stereo ? (filt_l + 0.5f * spread01 * (filt_r - filt_l)) : filt_l) + sub_s, -2.0f, 2.0f);
        pan_orb = 0.55f * d_pan * vs->mod_x + 0.25f * d_pan * vs->mod_y;
        side_in = fl_att_clampf((has_stereo ? (0.5f * spread01 * (filt_r - filt_l)) : 0.0f) + mid_in * pan_orb, -2.0f, 2.0f);

#if !defined(__PI32V2__)
        {
            float u0, u1, d0, d1;
            flm_hiir_2x_up(&vs->hiir_l_up, mid_in, &u0, &u1);
            d0 = flm_tanh_adaa2(u0 * fold_drv + fold_bias, &vs->adaa_l) * drv_comp * amp_mod;
            d1 = flm_tanh_adaa2(u1 * fold_drv + fold_bias, &vs->adaa_l) * drv_comp * amp_mod;
            mid_drv = flm_hiir_2x_down(&vs->hiir_l_dn, d0, d1);
        }
#else
        mid_drv = flm_tanh_adaa1(mid_in * fold_drv + fold_bias, &vs->adaa_l_x1, &vs->adaa_l_F1) * drv_comp * amp_mod;
#endif
        mid_dc = mid_drv - dc_x + 0.9965f * dc_y;
        dc_x = mid_drv;
        dc_y = mid_dc;
        mid_out[i] = fl_att_clampf(mid_dc, -0.96f, 0.96f);

        if (has_stereo) {
            float side_drv, side_dc;
#if !defined(__PI32V2__)
            float su0, su1, sd0, sd1;
            flm_hiir_2x_up(&vs->hiir_s_up, side_in, &su0, &su1);
            sd0 = flm_tanh_adaa2(su0 * drv_gain, &vs->adaa_s) * drv_comp;
            sd1 = flm_tanh_adaa2(su1 * drv_gain, &vs->adaa_s) * drv_comp;
            side_drv = flm_hiir_2x_down(&vs->hiir_s_dn, sd0, sd1);
#else
            side_drv = flm_tanh_adaa1(side_in * drv_gain, &vs->adaa_s_x1, &vs->adaa_s_F1) * drv_comp;
#endif
            side_dc = side_drv - dc_xs + 0.9965f * dc_ys;
            dc_xs = side_drv;
            dc_ys = side_dc;
            if (side_out)
                side_out[i] = fl_att_clampf(side_dc, -0.96f, 0.96f);
        } else if (side_out) {
            side_out[i] = 0.0f;
        }
    }

    vs->ph       = ph;
    vs->x        = fl_att_flushf(x);
    vs->y        = fl_att_flushf(y);
    vs->z        = fl_att_flushf(z);
    vs->ph_cr    = ph_cr;
    vs->ph_ci    = ph_ci;
    vs->svf_s1   = fl_att_flushf(svf_s1);
    vs->svf_s2   = fl_att_flushf(svf_s2);
    vs->svf_s1_s = fl_att_flushf(svf_s1_s);
    vs->svf_s2_s = fl_att_flushf(svf_s2_s);
    vs->dc_x     = fl_att_flushf(dc_x);
    vs->dc_y     = fl_att_flushf(dc_y);
    vs->dc_xs    = fl_att_flushf(dc_xs);
    vs->dc_ys    = fl_att_flushf(dc_ys);

    if (vis_out) {
        uint32_t k;
        vis_out->ox = fl_att_clampf(vis_ox, -1.0f, 1.0f);
        vis_out->oy = fl_att_clampf(vis_oy, -1.0f, 1.0f);
        vis_out->bifurc = tgt_bifurc;
        vis_out->ca_state = vs->ca_state;
        vis_out->rd_mask = 0u;
        vis_out->sys = (uint8_t)sys;
        vis_out->ca_pushed = ca_pushed;
        if (sys == FL_ATT_GRAY_RD) {
            uint16_t mask = 0u;
            for (k = 0u; k < 16u; k++) {
                vis_out->rd_u[k] = fl_att_clampf(vs->rd_u[k], 0.0f, 1.0f);
                if (vs->rd_v[k] > 0.14f)
                    mask |= (uint16_t)(1u << k);
            }
            vis_out->rd_mask = mask;
        }
    }
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_ATTRACTOR_KERNEL_H */
