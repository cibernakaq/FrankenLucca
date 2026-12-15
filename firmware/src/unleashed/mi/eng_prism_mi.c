/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Portions adapted from KARMA (Ariel Muchnik, GPL-3.0-only).
 * Engine #35 PLAITS: Mutable Instruments Plaits (Copyright 2016 Emilie Gillet, MIT License)
 * 24 synthesis models + PLAITS+ deep sound design parameters:
 *   - Models 0..4 (FOLD, SWARM, WAVE, HARM, CHORD): fixed-point prism_dsp.c
 *   - Models 5..23 (VA..HIHAT, incl. 6OP A/B/C & SPEECH): official C++ via mi_plx_*
 * Unlocked polyphony for Felucca Unleashed (8..12 voices per part in private BSS pool)
 * with live AUX output blend (EDIT 2 > AUX) and stereo AUX width. */
#include "mi_synth.h"
#include "prism_tables.h"
#define plx_waves mi_plx_waves
#include "prism_dsp.c"
#undef plx_waves

/* ---- Shared PLAITS+ (#35) & BRAIDS+ (#38) per-track configuration in .pool ----
 * All fields zero-initialized at boot = 100% bit-exact backward compatibility. */
enum {
    MI_PL_TRIG_GATE = 0,
    MI_PL_TRIG_TRIG = 1,
    MI_PL_TRIG_LEGATO = 2,
    MI_PL_TRIG_N = 3
};

enum {
    MI_BR_STRK_NOTE = 0,
    MI_BR_STRK_PLUS = 1,
    MI_BR_STRK_META = 2,
    MI_BR_STRK_N = 3
};

enum {
    MI_BR_FLT_LP = 0,
    MI_BR_FLT_BP = 1,
    MI_BR_FLT_HP = 2,
    MI_BR_FLT_N = 3
};

typedef struct {
    /* PLAITS+ (ENGI_PRISM) */
    uint8_t pl_lpg_dec;    /* 0..127: 0 = legacy static LPG; >0 = real Plaits LPG decay */
    int8_t  pl_fm_amt;     /* -64..+63: Plaits internal envelope -> pitch FM depth */
    int8_t  pl_timb_env;   /* -64..+63: extra voice envelope depth -> TIMBRE */
    int8_t  pl_mrph_env;   /* -64..+63: extra voice envelope depth -> MORPH */
    int8_t  pl_oct;        /* -2..+2: octave transpose */
    uint8_t pl_trig_mode;  /* 0=GATE, 1=TRIG, 2=LEGATO */
    uint8_t pl_aux_width;  /* 0..127: stereo AUX pan/width when AUX > 0 */
    uint8_t pl_lpg_col;    /* 0..127: optional LPG colour (0 = use P_E6 or 64) */

    /* BRAIDS+ (ENGI_MACRO) */
    uint8_t br_drift;      /* 0..127: VCO analog pitch drift/jitter */
    uint8_t br_srate;      /* 0..127: post-Braids sample-rate / bit-depth decimation */
    uint8_t br_strike;     /* 0=NOTE, 1=STRK+, 2=META */
    int8_t  br_timb_env;   /* -64..+63: extra voice envelope depth -> TIMBRE */
    int8_t  br_colr_env;   /* -64..+63: extra voice envelope depth -> COLOR */
    uint8_t br_sub_oct;    /* 0=-1oct, 1=-2oct */
    uint8_t br_flt_mode;   /* 0=LP, 1=BP, 2=HP on post-Braids tsvf */
    uint8_t inited;
} mi_pro_cfg_t;

static mi_pro_cfg_t mi_pro_cfg[NTRK] __attribute__((section(".pool")));
static uint8_t mi_pro_sub_pg[NTRK] __attribute__((section(".pool")));

static void mi_pro_ensure_defaults(void)
{
    uint32_t i;
    for (i = 0; i < NTRK; i++) {
        mi_pro_cfg_t *c = &mi_pro_cfg[i];
        if (!c->inited) {
            c->inited = 1u;
        } else {
            if (c->pl_lpg_dec > 127u) c->pl_lpg_dec = 127u;
            if (c->pl_fm_amt < -64) c->pl_fm_amt = -64;
            if (c->pl_fm_amt > 63) c->pl_fm_amt = 63;
            if (c->pl_timb_env < -64) c->pl_timb_env = -64;
            if (c->pl_timb_env > 63) c->pl_timb_env = 63;
            if (c->pl_mrph_env < -64) c->pl_mrph_env = -64;
            if (c->pl_mrph_env > 63) c->pl_mrph_env = 63;
            if (c->pl_oct < -2) c->pl_oct = -2;
            if (c->pl_oct > 2) c->pl_oct = 2;
            if (c->pl_trig_mode >= MI_PL_TRIG_N) c->pl_trig_mode = 0u;
            if (c->pl_aux_width > 127u) c->pl_aux_width = 127u;
            if (c->pl_lpg_col > 127u) c->pl_lpg_col = 127u;
            if (c->br_drift > 127u) c->br_drift = 127u;
            if (c->br_srate > 127u) c->br_srate = 127u;
            if (c->br_strike >= MI_BR_STRK_N) c->br_strike = 0u;
            if (c->br_timb_env < -64) c->br_timb_env = -64;
            if (c->br_timb_env > 63) c->br_timb_env = 63;
            if (c->br_colr_env < -64) c->br_colr_env = -64;
            if (c->br_colr_env > 63) c->br_colr_env = 63;
            if (c->br_sub_oct > 1u) c->br_sub_oct = 1u;
            if (c->br_flt_mode >= MI_BR_FLT_N) c->br_flt_mode = 0u;
        }
    }
}

enum {
    MIP_FOLD, MIP_SWARM, MIP_WAVE, MIP_HARM, MIP_CHORD,
    MIP_PLX0,
    MIP_COUNT = MIP_PLX0 + MI_PLX_COUNT
};

static const char *const N_MIP_MODEL[] = {
    "FOLD", "SWARM", "WAVE", "HARM", "CHORD",
    "VA", "VCF", "PHDIS", "FM", "6OP A", "6OP B", "6OP C", "GRAIN", "TERRN",
    "STRMC", "CHIP", "STRNG", "MODAL", "NOISE", "SPECH", "PARTC", "KICK",
    "SNARE", "HIHAT"
};

/* Unleashed polyphony caps per C++ model (KARMA had 1..4; Unleashed runs 8..12!) */
static const uint8_t MIP_PLX_POLY[MI_PLX_COUNT] = {
    12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 8, 12, 12, 8, 8, 12, 12, 12
};
static const uint8_t MIP_PLX_BOOST[MI_PLX_COUNT] = {
    0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 1, 1, 0, 0
};

#define MIP_POLY_MAX 12u
#define MIP_ARENA_SZ (164u * 1024u)

typedef union {
    pr_swarm_t swarm;
    pr_wave_t wave;
    pr_harm_t harm;
    pr_chord_t chord;
} mip_fp_slot_t;

static struct {
    uint8_t arena[NPART][MIP_ARENA_SZ] __attribute__((aligned(8)));
    uint8_t ready[NPART][MIP_POLY_MAX];      /* 1 + C++ model index when C++ slot active */
    uint8_t fp_ready[NPART][MIP_POLY_MAX];   /* 1 + FP model index when FP slot active */
    uint8_t mode_is_cxx[NPART];              /* 1 = arena holds C++ slots, 0 = FP slots */
} mip;

static inline uint32_t mip_model(const track_t *t)
{
    return (uint32_t)clamp(t->p[P_E0], 0, (int32_t)MIP_COUNT - 1);
}

static inline uint32_t mip_plx_stride(uint32_t k)
{
    return (mi_plx_size((int)k) + 7u) & ~7u;
}

static mip_fp_slot_t *mip_fp_slot(track_t *t, voice_t *v, uint32_t model)
{
    uint32_t p = (uint32_t)(t - trk), vi = (uint32_t)(v - t->v);
    mip_fp_slot_t *sl;
    if (p >= NPART || vi >= MIP_POLY_MAX)
        return 0;
    if (mip.mode_is_cxx[p]) {
        memset(mip.ready[p], 0, sizeof(mip.ready[p]));
        memset(mip.fp_ready[p], 0, sizeof(mip.fp_ready[p]));
        mip.mode_is_cxx[p] = 0;
    }
    if ((vi + 1u) * sizeof(mip_fp_slot_t) > MIP_ARENA_SZ)
        return 0;
    sl = &((mip_fp_slot_t *)mip.arena[p])[vi];
    if (mip.fp_ready[p][vi] != model + 1u) {
        memset(sl, 0, sizeof(*sl));
        if (model == MIP_SWARM) pr_swarm_init(&sl->swarm);
        else if (model == MIP_WAVE) pr_wave_init(&sl->wave);
        else if (model == MIP_HARM) pr_harm_init(&sl->harm);
        else if (model == MIP_CHORD) pr_chord_init(&sl->chord);
        mip.fp_ready[p][vi] = (uint8_t)(model + 1u);
    }
    return sl;
}

static void *mip_cxx_slot(track_t *t, voice_t *v, uint32_t k)
{
    uint32_t p = (uint32_t)(t - trk), vi = (uint32_t)(v - t->v);
    uint32_t st = mip_plx_stride(k), fit, n;
    void *slot;
    if (p >= NPART || !st)
        return 0;
    fit = MIP_ARENA_SZ / st;
    n = MIP_PLX_POLY[k] < fit ? MIP_PLX_POLY[k] : fit;
    if (!n)
        return 0;
    vi %= n;
    if (!mip.mode_is_cxx[p]) {
        memset(mip.ready[p], 0, sizeof(mip.ready[p]));
        memset(mip.fp_ready[p], 0, sizeof(mip.fp_ready[p]));
        mip.mode_is_cxx[p] = 1;
    }
    slot = mip.arena[p] + vi * st;
    if (mip.ready[p][vi] != k + 1u) {
        uint32_t j;
        for (j = 0; j < MIP_POLY_MAX; j++)
            if (mip.ready[p][j] && mip.ready[p][j] != k + 1u)
                mip.ready[p][j] = 0;
        memset(slot, 0, st);
        if (mi_plx_init((int)k, slot, st) != 0)
            return 0;
        mip.ready[p][vi] = (uint8_t)(k + 1u);
    }
    return slot;
}

static void mip_block(track_t *t)
{
    uint32_t ti = (t >= &trk[0] && t < &trk[NTRK]) ? (uint32_t)(t - trk) : 0u;
    if (mi_pro_cfg[ti].pl_aux_width > 0u && t->p[P_E4] > 0 && !ul_lv_cfg[ti].pan_map) {
        uint32_t k;
        for (k = 0; k < CTL; k++)
            sk_dpan_side[ti][k] = 0;
    }
}

static void mip_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (t >= &trk[0] && t < &trk[NTRK]) ? (uint32_t)(t - trk) : 0u;
    uint32_t vi = (uint32_t)(v - t->v);
    uint32_t model = mip_model(t);
    const mi_pro_cfg_t *cfg = &mi_pro_cfg[p % NTRK];
    int legato_tie = (cfg->pl_trig_mode == MI_PL_TRIG_LEGATO) && (v->env > 0 || v->env_out > 0);
    v->ph[0] = 0x80000000u;
    v->ph[2] = 0;
    v->s[0] = 0;
    v->s[3] = 1;
    v->s[4] = 0;
    if (!legato_tie) {
        v->s[6] = 1;  /* trigger edge for C++ models */
        v->ph[1] = 32767u; /* Q15 LPG vactrol level for FP models when pl_lpg_dec > 0 */
    }
    v->s[7] = 0;  /* LPG / tone one-pole state */
    if (p < NPART && vi < MIP_POLY_MAX && model < MIP_PLX0) {
        if (!(model == MIP_SWARM && (v->env || v->env_out) && mip.fp_ready[p][vi] == MIP_SWARM + 1u))
            mip.fp_ready[p][vi] = 0;
    }
}

static void mip_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t ti = (t >= &trk[0] && t < &trk[NTRK]) ? (uint32_t)(t - trk) : 0u;
    uint32_t vi = (uint32_t)(v - t->v);
    const mi_pro_cfg_t *cfg = &mi_pro_cfg[ti];
    uint32_t model = mip_model(t), ph2 = v->ph[2], done = 0;
    int32_t timb = (p[P_E2] << 8) + m->cutoff + mulq15(m->envq15, p[P_E5] * 256);
    int32_t mrph = (p[P_E3] << 8) + m->shape - (64 << 8);
    int32_t auxm = clamp(p[P_E4], 0, 127);
    int32_t lpg = clamp(p[P_E6], 0, 127), lp = v->s[7];
    int32_t sub = p[P_E7] * 200;
    uint8_t pl_lpg = cfg->pl_lpg_dec;
    uint8_t aux_w = cfg->pl_aux_width;
    int32_t lpg_a = lpg ? clamp(400 + ((127 - lpg) * 180) + ((m->envq15 * lpg) >> 10), 400, 32767) : 32767;

    if (cfg->pl_timb_env)
        timb += mulq15(m->envq15, (int32_t)cfg->pl_timb_env * 512);
    if (cfg->pl_mrph_env)
        mrph += mulq15(m->envq15, (int32_t)cfg->pl_mrph_env * 512);

    if (n > CTL)
        n = CTL;

    if (model >= MIP_PLX0) {
        uint32_t k_id = model - MIP_PLX0;
        void *in = mip_cxx_slot(t, v, k_id);
        mi_plx_params_t q;
        float aux_f = (float)auxm * (1.0f / 127.0f);
        float wid_f = (float)aux_w * (1.0f / 127.0f);
        uint32_t boost = MIP_PLX_BOOST[k_id];
        uint32_t sub_inc = cfg->pl_oct ? pitch_inc(clamp(m->pitch16 + (int32_t)cfg->pl_oct * 192, 0, 2047)) : m->inc;
        if (!in)
            return;
        memset(&q, 0, sizeof q);
        q.note = (float)m->pitch16 * (1.0f / 16.0f) + (cfg->pl_oct ? (float)cfg->pl_oct * 12.0f : 0.0f);
        q.harmonics = (float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f);
        q.timbre = (float)clamp(timb, 0, 127 << 8) * (1.0f / (127 << 8));
        q.morph = (float)clamp(mrph, 0, 127 << 8) * (1.0f / (127 << 8));
        q.accent = (float)v->vel * (1.0f / 127.0f);
        q.decay = pl_lpg ? (float)pl_lpg * (1.0f / 127.0f) : 0.0f;
        q.lpg_colour = pl_lpg ? (float)(cfg->pl_lpg_col ? cfg->pl_lpg_col : (lpg ? lpg : 64)) * (1.0f / 127.0f) : 0.0f;
        q.fm_amt = cfg->pl_fm_amt ? (float)cfg->pl_fm_amt * (1.0f / 64.0f) : 0.0f;
        while (done < n) {
            float b[MI_PLX_MAX_BLOCK], ax[MI_PLX_MAX_BLOCK];
            uint32_t k = n - done < MI_PLX_MAX_BLOCK ? n - done : MI_PLX_MAX_BLOCK, i;
            if (cfg->pl_trig_mode == MI_PL_TRIG_TRIG)
                q.trigger = v->s[6] ? MI_PLX_TRIG_RISE : MI_PLX_TRIG_LOW;
            else
                q.trigger = v->s[6] ? (MI_PLX_TRIG_RISE | MI_PLX_TRIG_HIGH) : (v->gate ? MI_PLX_TRIG_HIGH : MI_PLX_TRIG_LOW);
            v->s[6] = 0;
            mi_plx_render(in, &q, b, ax, k);
            for (i = 0; i < k; i++) {
                float s = auxm ? (b[i] * (1.0f - aux_f) + ax[i] * aux_f) : b[i];
                float f = s * 32767.0f;
                int32_t x = f > 32767.0f ? 32767 : (f < -32767.0f ? -32767 : (int32_t)f);
                if (sub) {
                    ph2 += sub_inc >> 1;
                    x += mulq15(osc_sine(ph2), sub);
                }
                if (lpg && !pl_lpg) {
                    lp += mulq15(x - lp, lpg_a);
                    x = lp;
                }
                out[done + i] += (voice_amp(x, m, done + i) << boost);
                if (auxm && aux_w) {
                    float sd_f = (ax[i] - b[i]) * aux_f * wid_f * 0.5f * 32767.0f;
                    int32_t sx = sd_f > 32767.0f ? 32767 : (sd_f < -32767.0f ? -32767 : (int32_t)sd_f);
                    sk_dpan_side[ti][done + i] += (voice_amp(sx, m, done + i) << boost);
                    sk_dpan_on[ti] = 1u;
                }
            }
            done += k;
        }
        v->ph[2] = ph2;
        v->s[7] = lp;
        return;
    }

    /* Models 0..4: fixed-point Plaits (prism_dsp.c) */
    {
        mip_fp_slot_t *sl = model == MIP_FOLD ? 0 : mip_fp_slot(t, v, model);
        pr_fold_t s;
        int16_t b[CTL];
        uint32_t i;
        int32_t fp_pitch = m->pitch16 + (int32_t)cfg->pl_oct * 192;
        uint32_t fp_inc;
        int32_t fp_lpg_q15 = (int32_t)v->ph[1];
        int32_t fp_lpg_cut = 32767;
        if (cfg->pl_fm_amt)
            fp_pitch += (m->envq15 * (int32_t)cfg->pl_fm_amt * 6) >> 12;
        fp_inc = (cfg->pl_oct || cfg->pl_fm_amt) ? pitch_inc(clamp(fp_pitch, 0, 2047)) : m->inc;
        if (pl_lpg) {
            int32_t dec_k = 32767 - clamp((128 - (int32_t)pl_lpg) * 28, 24, 3600);
            fp_lpg_q15 = mulq15(fp_lpg_q15, dec_k);
            v->ph[1] = (uint32_t)fp_lpg_q15;
            fp_lpg_cut = clamp(600 + ((fp_lpg_q15 * fp_lpg_q15) >> 15), 600, 32767);
        }
        timb = clamp(timb, 0, 127 << 8) * 32767 / (127 << 8);
        mrph = clamp(mrph, 0, 127 << 8) * 32767 / (127 << 8);
        s.phase = v->ph[0];
        s.next = v->s[0];
        s.shape = v->s[1];
        s.gain = v->s[2];
        s.high = (uint8_t)v->s[3];
        s.on = (uint8_t)v->s[4];
        if (sl && model == MIP_SWARM)
            pr_swarm_render(&sl->swarm, fp_inc, p[P_E1] * 258, timb, mrph, b, n);
        else if (sl && model == MIP_WAVE)
            pr_wave_render(&sl->wave, fp_inc, p[P_E1] * 258, timb, mrph, b, n);
        else if (sl && model == MIP_HARM)
            pr_harm_render(&sl->harm, fp_inc, p[P_E1] * 258, timb, mrph, b, n);
        else if (sl && model == MIP_CHORD)
            pr_chord_render(&sl->chord, fp_inc, (2 * (p[P_E1] * 11 / 128) + 1) * 1460, timb, mrph, b, n, 0);
        else
            pr_fold_render(&s, fp_inc, p[P_E1] * 258, timb, mrph, b, n);
        for (i = 0; i < n; i++) {
            int32_t x = b[i];
            if (sub) {
                ph2 += fp_inc >> 1;
                x += mulq15(osc_sine(ph2), sub);
            }
            if (pl_lpg) {
                lp += mulq15(x - lp, fp_lpg_cut);
                x = mulq15(lp, fp_lpg_q15);
            } else if (lpg) {
                lp += mulq15(x - lp, lpg_a);
                x = lp;
            }
            out[i] += voice_amp(x, m, i);
            if (auxm && aux_w) {
                int32_t sx = mulq15(x, (int32_t)auxm * (int32_t)aux_w * 2);
                sk_dpan_side[ti][i] += voice_amp((vi & 1u) ? -sx : sx, m, i);
                sk_dpan_on[ti] = 1u;
            }
        }
        v->ph[0] = s.phase;
        v->ph[2] = ph2;
        v->s[0] = s.next;
        v->s[1] = s.shape;
        v->s[2] = s.gain;
        v->s[3] = s.high;
        v->s[4] = s.on;
        v->s[7] = lp;
    }
}

static const param_desc_t *mip_desc(const track_t *t, uint32_t k)
{
    static const param_desc_t CH_D[3] = {
        {"CHRD", F_PCT, 0, 127, 64, 0, 0},
        {"INVR", F_PCT, 0, 127, 40, 0, 0},
        {"SND",  F_PCT, 0, 127, 64, 0, 0},
    };
    return mip_model(t) == MIP_CHORD && k >= 1u && k <= 3u ? &CH_D[k - 1u] : 0;
}

static const preset_t MIP_PRESETS[] = {
    /* 24 presets: one curated voice per Plaits model (0..23)
     * name, {MODL, HARM, TIMB, MRPH, AUX, ENV, LPG, SUB}, {A D S R}, fenv, mono */
    {"FOLD LEAD",   { 0,  64, 48, 64,  0, 60,  0,  0}, { 0, 70,  96, 36}, 0, 0, FX( 0, 12, 18, 22), PAT(1)},
    {"SUPER SWARM", { 1,  40, 56, 98,  0,  0,  0,  0}, { 6, 80, 118, 52}, 0, 0, FX( 0, 24, 16, 36), PAT(5)},
    {"WAVE 8X8",    { 2,  36, 48, 64,  0, 36,  0,  0}, {16, 86, 116, 62}, 0, 0, FX( 0, 30, 18, 42), PAT(4)},
    {"HARMONIC ORGAN",  { 3,  32, 34, 72,  0, 24,  0,  0}, { 4, 80, 120, 42}, 0, 0, FX( 0, 28, 12, 36), PAT(5)},
    {"SOLINA CHORD", { 4,  51, 40, 24,  0,  0,  0,  0}, {42, 90, 120, 76}, 0, 0, FX( 0, 52, 14, 48), PAT(5)},
    {"VA SAW POLY", { 5,  44, 34, 96, 20, 32,  0,  0}, { 0, 72, 108, 38}, 0, 0, FX( 0, 18, 18, 24), PAT(1)},
    {"VCF ACID",    { 6,  42, 46, 36,  0, 76,  0, 36}, { 0, 62,  56, 24}, 0, 0, FX( 8,  0, 12, 12), PAT(2)},
    {"PHASE DIST KEYS",     { 7,  34, 62, 42, 16, 64,  0,  0}, { 0, 76,  48, 48}, 0, 0, FX( 0, 22, 18, 32), PAT(3)},
    {"FM BELL",     { 8,  96, 68, 26, 24, 76,  0,  0}, { 0, 88,  20, 74}, 0, 0, FX( 0, 14, 24, 48), PAT(3)},
    {"6OP BANK A",  { 9,  16, 64, 64,  0,  0,  0,  0}, { 0,  0, 127, 52}, 0, 0, FX( 0, 14, 16, 32), PAT(6)},
    {"6OP BANK B",  {10,  40, 64, 64,  0,  0,  0,  0}, { 0,  0, 127, 52}, 0, 0, FX( 0, 14, 16, 32), PAT(6)},
    {"6OP BANK C",  {11,  72, 64, 64,  0,  0,  0,  0}, { 0,  0, 127, 52}, 0, 0, FX( 0, 14, 16, 32), PAT(6)},
    {"GRAIN VOX",   {12,  50, 60, 44, 18, 32,  0,  0}, {16, 82, 114, 58}, 0, 0, FX( 0, 28, 18, 40), PAT(4)},
    {"WAVE TERRAIN",  {13,  48, 56, 62, 24, 34,  0,  0}, {18, 84, 112, 60}, 0, 0, FX( 0, 30, 20, 44), PAT(4)},
    {"STRING MACHINE", {14,  54, 62, 44, 20,  0,  0,  0}, {46, 90, 120, 80}, 0, 0, FX( 0, 38, 14, 48), PAT(5)},
    {"CHIP ARP",    {15,  56, 48, 46, 20,  0,  0,  0}, { 0, 70, 108, 24}, 0, 0, FX( 0,  0, 22, 16), PAT(6)},
    {"KS PLUCK",    {16,  32, 66, 78, 16,  0,  0,  0}, { 0,  0, 127, 64}, 0, 0, FX( 0, 16, 20, 38), PAT(3)},
    {"MODAL BELL",  {17,  88, 70, 88, 18,  0,  0,  0}, { 0,  0, 127, 76}, 0, 0, FX( 0, 12, 22, 48), PAT(7)},
    {"NOISE SWEEP", {18,  52, 70, 88, 20, 56,  0,  0}, {26, 90, 108, 68}, 0, 0, FX( 0, 20, 24, 44), PAT(4)},
    {"SPEECH VOX",  {19,  36, 52, 50,  0,  0,  0,  0}, { 0, 74, 114, 32}, 0, 0, FX( 0, 10, 16, 24), PAT(1)},
    {"PARTICLES",   {20,  60, 70, 62, 24,  0,  0,  0}, { 0,  0, 127, 72}, 0, 0, FX( 0, 14, 22, 46), PAT(7)},
    {"MI KICK",     {21,  50, 52, 60,  0,  0,  0,  0}, { 0,  0, 127, 30}, 0, 0, FX( 4,  0,  0,  8), PAT(2)},
    {"MI SNARE",    {22,  60, 62, 52,  0,  0,  0,  0}, { 0,  0, 127, 30}, 0, 0, FX( 0,  0,  0, 12), PAT(2)},
    {"MI HIHAT",    {23,  52, 72, 44,  0,  0,  0,  0}, { 0,  0, 127, 22}, 0, 0, FX( 0,  0,  0, 10), PAT(2)},
    {"PLAITS SWARM RING",    {14,  68, 76, 82, 24, 38,  0, 32}, {18, 86, 116, 62}, 0, 0, FX( 0, 28, 30, 64), PAT(5)},
    {"PLAITS CLOUD PAD",   {15,  54, 84, 72,  0, 44,  0, 40}, {24, 92, 120, 74}, 0, 0, FX( 0, 34, 32, 72), PAT(5)},
    {"PLAITS EXCITER",    {14,  72, 68, 76, 18, 42,  0, 36}, {16, 86, 116, 60}, 0, 0, FX( 0, 22, 28, 52), PAT(5)},
    /* MiniFreak-Inspired Hybrid Digital & Expressive Presets (27..41) */
    {"FREAK SUPERWAVE",   { 1,  48, 82, 92, 12, 34,  0, 24}, { 0, 76, 118, 40}, 0, 0, FX( 4, 28, 22, 36), PAT(4)},
    {"SAWX SCREAMER",     { 5,  62, 76, 84, 24, 58,  0, 36}, { 0, 72, 112, 34}, 0, 1, FX(10, 18, 20, 28), PAT(1)},
    {"ACID RESO BASS",    { 6,  38, 84, 52,  8, 82,  0, 48}, { 0, 66,  64, 20}, 0, 1, FX(14,  8, 12, 12), PAT(2)},
    {"TWO-OP METALLIC",   { 8,  86, 74, 48, 28, 68,  0,  0}, { 0, 82,  52, 58}, 0, 0, FX( 0, 16, 26, 46), PAT(6)},
    {"CHORD STAB 7TH",    { 4,  68, 56, 44, 14, 48,  0,  0}, { 0, 72,  86, 36}, 0, 0, FX( 4, 24, 22, 34), PAT(6)},
    {"KARPLUS NYLON",     {16,  42, 72, 82, 20, 64,  0,  0}, { 0, 84,  64, 60}, 0, 0, FX( 0, 16, 20, 42), PAT(3)},
    {"MODAL MARIMBA",     {17,  64, 62, 78, 22, 60,  0,  0}, { 0, 78,  48, 54}, 0, 0, FX( 0, 14, 22, 40), PAT(3)},
    {"FORMANT ROBOT",     {19,  52, 68, 72, 16, 42,  0, 20}, { 2, 74, 110, 36}, 0, 1, FX( 6, 18, 22, 30), PAT(4)},
    {"WAVEFOLD BASS",     { 0,  72, 88, 42, 10, 74,  0, 44}, { 0, 68,  96, 24}, 0, 1, FX(12,  8,  0, 14), PAT(2)},
    {"HARMO GLASS PAD",   { 3,  56, 46, 86, 20, 36,  0,  0}, {32, 92, 120, 78}, 0, 0, FX( 0, 36, 26, 62), PAT(5)},
    {"NOISE CRUSHER",     {18,  74, 86, 94, 34, 62,  0,  0}, { 6, 86,  98, 66}, 0, 0, FX( 8, 24, 34, 58), PAT(13)},
    {"TERRAIN DRIFT",     {13,  62, 70, 84, 30, 38,  0,  0}, {24, 90, 116, 72}, 0, 0, FX( 0, 32, 24, 54), PAT(5)},
    {"STRING SHIMMER",    {14,  60, 74, 68, 24, 28,  0,  0}, {38, 92, 122, 82}, 0, 0, FX( 0, 40, 28, 66), PAT(5)},
    {"CHIP LEAD 8BIT",    {15,  72, 64, 54, 22, 32,  0,  0}, { 0, 68, 106, 26}, 0, 1, FX( 6,  8, 18, 20), PAT(1)},
    {"PARTICLE RAIN",     {20,  78, 82, 76, 28, 48,  0,  0}, { 8, 94, 112, 78}, 0, 0, FX( 0, 22, 34, 68), PAT(7)},
    /* Lote 3 World Musical Traditions Pack (42..46: Andean / Japanese / Indonesian / Tibetan) */
    {"ANDEAN ZAMPONA",    {18,  36,112,102, 28, 24,  0, 16}, {14, 90, 122, 54}, 0, 0, FX( 0, 16, 26, 56), PAT(4)},
    {"JAPANESE KOTO",     {16,  54, 86, 74, 24, 48,  0,  0}, { 0,  0,127, 64}, 0, 0, FX( 0, 14, 22, 48), PAT(3)},
    {"GAMELAN BRONZE",    {17,  94, 84, 94, 28, 40,  0,  0}, { 0,  0,127, 78}, 0, 0, FX( 0, 22, 26, 62), PAT(4)},
    {"TIBETAN BOWL",      {17,  74, 62,110, 34, 28,  0,  0}, {14,  0,127, 92}, 0, 0, FX( 0, 28, 24, 74), PAT(5)},
    {"TAIKO THUNDER",     {21,  42, 68, 86, 28, 64,  0, 32}, { 0,  0,127, 42}, 0, 1, FX( 6,  0, 18, 46), PAT(2)},
    /* Lote 3 Hybrid Synth Expansion (47..63: Destroyer / Superwave / 6OP / VAnalog / Terrain) */
    {"DESTROYER FOLD",    { 0,  82, 70, 78, 18, 56,  0, 26}, { 0, 74, 104, 34}, 0, 1, FX(14, 12, 18, 22), PAT(1)},
    {"SUPERWAVE UNISON",  { 1,  66, 72,106, 22, 24,  0, 28}, {10, 86, 120, 58}, 0, 0, FX( 2, 34, 24, 46), PAT(5)},
    {"WAVETABLE MATRIX",  { 2,  74, 62, 78, 28, 44,  0,  0}, {12, 84, 114, 54}, 0, 0, FX( 0, 26, 22, 44), PAT(4)},
    {"HARM ORGAN DRAW",   { 3,  48, 46, 78, 16, 14,  0, 16}, { 2, 78, 118, 36}, 0, 0, FX( 0, 24, 14, 34), PAT(5)},
    {"CHORD MINOR 9",     { 4,  58, 52, 68, 24, 42,  0,  0}, {18, 88, 112, 66}, 0, 0, FX( 0, 36, 26, 54), PAT(5)},
    {"VANALOG FAT BASS",  { 5,  36, 28, 86, 18, 62, 24, 48}, { 0, 68,  92, 22}, 0, 1, FX(10,  0,  8, 12), PAT(2)},
    {"VCF SUB ACID",      { 6,  56, 88, 36, 16, 92,  0, 56}, { 0, 74,  84, 22}, 0, 1, FX(12,  0, 12, 14), PAT(2)},
    {"PHDIS GLASS BELL",  { 7,  68, 74, 62, 24, 72,  0,  0}, { 0, 84,  40, 62}, 0, 0, FX( 0, 20, 24, 52), PAT(3)},
    {"TWO-OP CYBER FM",   { 8,  72, 82, 58, 22, 74,  0,  0}, { 0, 78,  86, 42}, 0, 0, FX( 4, 18, 24, 38), PAT(6)},
    {"6OP TINE PIANO",    { 9,   4, 82, 68, 24, 20,  0,  0}, { 0,  0,127, 54}, 0, 0, FX( 0, 26, 18, 40), PAT(3)},
    {"6OP BRASS FANFARE", {10,  28, 84, 72, 20, 32,  0,  0}, { 6,  0,127, 46}, 0, 0, FX( 2, 22, 18, 38), PAT(4)},
    {"6OP MARIMBA HIT",   {11,  60, 86, 68, 22, 24,  0,  0}, { 0,  0,127, 56}, 0, 0, FX( 0, 14, 22, 36), PAT(3)},
    {"GRAIN CHOIR PAD",   {12,  74, 68, 56, 28, 38,  0,  0}, {34, 92, 120, 78}, 0, 0, FX( 0, 34, 24, 64), PAT(5)},
    {"TERRAIN VECTOR",    {13,  84, 78, 64, 34, 54,  0,  0}, {14, 86, 108, 58}, 0, 0, FX( 0, 28, 26, 52), PAT(4)},
    {"STRMC ENSEMBLE",    {14,  78, 72, 62, 28, 22,  0,  0}, {44, 94, 122, 84}, 0, 0, FX( 0, 42, 20, 60), PAT(5)},
    {"CHIP ARCADIA",      {15,  86, 68, 72, 24, 42,  0,  0}, { 0, 68,  96, 24}, 0, 0, FX( 6, 10, 22, 22), PAT(6)},
    {"FORMANT TALKER",    {19,  64, 66, 74, 20, 48,  0, 18}, { 4, 76, 112, 38}, 0, 1, FX( 4, 18, 20, 34), PAT(4)},
};

static const engine_t ENG_PRISM_MI = {
    .name = "PLAITS",
    .page_title = {"MODEL", "OUT"},
    .edit = {
        {"MODL", F_ENUM, 0, MIP_COUNT - 1, 0, N_MIP_MODEL, 0},
        {"HARM", F_PCT,  0, 127, 64, 0, 0},
        {"TIMB", F_PCT,  0, 127, 48, 0, 0},
        {"MRPH", F_PCT,  0, 127, 64, 0, 0},
        {"AUX",  F_PCT,  0, 127,  0, 0, 0},
        {"ENV",  F_PCT,  0, 127, 48, 0, 0},
        {"LPG",  F_PCT,  0, 127,  0, 0, 0},
        {"SUB",  F_PCT,  0, 127,  0, 0, 0},
    },
    .presets = MIP_PRESETS,
    .npresets = NELEM(MIP_PRESETS),
    .note_on = mip_note_on,
    .block = mip_block,
    .render = mip_render,
    .knob = {P_E1, P_E2, P_E3, P_E4},
    .poly = MIP_POLY_MAX,
    .desc = mip_desc,
};
