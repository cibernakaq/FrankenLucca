/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Engine #38 BRAIDS: Mutable Instruments Braids (Copyright 2012 Emilie Gillet, MIT License)
 * All 48 official shapes + BRAIDS+ deep sound design parameters, running 100% integer
 * MacroOscillator at 2x oversampling (88.2 kHz -> 44.1 kHz) with exact concert-pitch
 * compensation (+188) and 12-voice polyphony per part. */
#include "mi_synth.h"
#include "../dsp_float.h"

static const char *const N_MIB_SHAPE[MI_BRX_NSHAPES] = {
    "CSAW", "MRPH", "SW2S", "SNTR", "BUZZ",
    "SQSB", "SWSB", "SQSY", "SWSY", "3SAW",
    "3SQR", "3TRI", "3SIN", "3RNG", "SWRM",
    "COMB", "TOY",  "ZLPF", "ZPKF", "ZBPF",
    "ZHPF", "VOSM", "VOWL", "VFOF", "HARM",
    "FM",   "FBFM", "WTFM", "PLUK", "BOWD",
    "BLOW", "FLUT", "BELL", "DRUM", "KICK",
    "CYMB", "SNAR", "WTBL", "WMAP", "WLIN",
    "WTx4", "NOIS", "TWNQ", "CLKN", "CLOU",
    "PRTC", "QPSK", "?"
};

#define MIB_POLY   12u
#define MIB_STRIDE MI_BRX_STRIDE

static struct {
    uint8_t mem[NPART][MIB_POLY][MIB_STRIDE] __attribute__((aligned(8)));
    uint8_t ready[NPART][MIB_POLY];
#if !defined(__PI32V2__)
    dsp_hiir_2x_t hiir_up[NPART][MIB_POLY];
    dsp_hiir_2x_t hiir_dn[NPART][MIB_POLY];
#endif
    adaa1_q15_t adaa_drv[NPART][MIB_POLY];
    adaa1_q15_t adaa_out[NPART][MIB_POLY];
} mib;

static void *mib_slot(uint32_t p, uint32_t vi)
{
    if (p >= NPART || vi >= MIB_POLY || mi_brx_size() > MIB_STRIDE)
        return 0;
    if (!mib.ready[p][vi]) {
        memset(mib.mem[p][vi], 0, MIB_STRIDE);
        mi_brx_init(mib.mem[p][vi]);
        mib.ready[p][vi] = 1;
    }
    return mib.mem[p][vi];
}

static void mib_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (t >= &trk[0] && t < &trk[NTRK]) ? (uint32_t)(t - trk) : 0u;
    uint32_t vi = (uint32_t)(v - t->v);
    if (p < NPART && vi < MIB_POLY)
        (void)mib_slot(p, vi);
    v->s[0] = 0;  /* SVF ic1 */
    v->s[1] = 0;  /* SVF ic2 */
    v->s[2] = 1;  /* Strike edge */
    v->s[3] = (int32_t)((((uint32_t)v->note * 2654435761u ^ ((uint32_t)vi * 0x9E3779B9u) ^ fm1_ms) >> 24) & 0xFFu) - 128;
    v->s[4] = 0;  /* Sample-rate reducer phase */
    v->s[5] = 0;  /* Sample-rate reducer held sample */
    v->s[6] = 0;  /* Previous LFO sign for STRK+ */
    v->ph[2] = 0; /* Sub phase */
    if (p < NPART && vi < MIB_POLY) {
#if !defined(__PI32V2__)
        dsp_hiir_2x_init(&mib.hiir_up[p][vi]);
        dsp_hiir_2x_init(&mib.hiir_dn[p][vi]);
#endif
        mib.adaa_drv[p][vi].x1 = 0; mib.adaa_drv[p][vi].F1 = 0;
        mib.adaa_out[p][vi].x1 = 0; mib.adaa_out[p][vi].F1 = 0;
    }
}

static void mib_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t pi = (t >= &trk[0] && t < &trk[NTRK]) ? (uint32_t)(t - trk) : 0u;
    uint32_t vi = (uint32_t)(v - t->v), i;
    const int16_t *p = t->p;
    const mi_pro_cfg_t *cfg = &mi_pro_cfg[pi];
    void *inst;
    mi_brx_params_t q;
    int16_t buf[CTL];
    int32_t timb, colr, cut = clamp(p[P_E4], 0, 127), res = clamp(p[P_E5], 0, 127);
    int32_t drv = clamp(p[P_E6], 0, 127), drive = 32768 + drv * 512;
    int32_t sub = clamp(p[P_E7], 0, 127) * 200;
    int32_t ic1 = v->s[0], ic2 = v->s[1];
    uint32_t sph = v->ph[2];
    uint32_t sub_inc = cfg->br_sub_oct ? (m->inc >> 2) : (m->inc >> 1);
    uint8_t srate = cfg->br_srate;
    uint32_t sr_acc = (uint32_t)v->s[4], sr_inc = 0;
    int32_t sr_hold = v->s[5], bit_sh = 0;
    uint8_t flt_mode = cfg->br_flt_mode;
    int flt_on = (cut < 126 || res > 4 || flt_mode != MI_BR_FLT_LP);
    int32_t k_q12 = 8192 - res * 7600 / 127;
    tsvf_t flt;
    if (pi >= NPART || vi >= MIB_POLY)
        return;
    inst = mib_slot(pi, vi);
    if (!inst)
        return;
    if (n > CTL)
        n = CTL;

    timb = (p[P_E1] << 8) + m->cutoff + mulq15(m->envq15, p[P_E3] * 256);
    if (cfg->br_timb_env)
        timb += mulq15(m->envq15, (int32_t)cfg->br_timb_env * 512);
    colr = (p[P_E2] << 8) + m->shape - (64 << 8);
    if (cfg->br_colr_env)
        colr += mulq15(m->envq15, (int32_t)cfg->br_colr_env * 512);

    memset(&q, 0, sizeof q);
    q.shape = clamp(p[P_E0], 0, (int32_t)MI_BRX_NSHAPES - 1);
    q.strike = v->s[2] != 0;
    v->s[2] = 0;

    if (cfg->br_strike == MI_BR_STRK_PLUS) {
        int32_t lfo_pos = t->lfo_val > 0 ? 1 : 0;
        if (lfo_pos && !v->s[6] && v->gate)
            q.strike = 1;
        v->s[6] = lfo_pos;
        if (q.strike)
            timb += (int32_t)v->vel * 64;
    } else if (cfg->br_strike == MI_BR_STRK_META) {
        int32_t meta_off = ((m->envq15 * (int32_t)v->vel) >> 17) + ((m->shape - (64 << 8)) >> 10);
        if (q.shape < 47)
            q.shape = clamp(q.shape + meta_off, 0, 46);
    }

    q.pitch16 = (int16_t)clamp(m->pitch16 + (cfg->br_drift ? ((v->s[3] * (int32_t)cfg->br_drift) >> 8) : 0), 0, 2047);
    q.timbre = (int16_t)(clamp(timb, 0, 127 << 8) * 32767 / (127 << 8));
    q.color = (int16_t)(clamp(colr, 0, 127 << 8) * 32767 / (127 << 8));
    q.drift = cfg->br_drift;

    mi_brx_render(inst, &q, buf, n);

    if (srate) {
        sr_inc = 65536u - ((uint32_t)srate * 63488u) / 127u;
        bit_sh = srate > 32u ? (int32_t)(((uint32_t)(srate - 32u) * 11u) / 95u) : 0;
    }
    if (flt_on)
        tsvf_coef(&flt, (cut << 8) + ((m->pitch16 - 60 * 16) * 4), res);

    for (i = 0; i < n; i++) {
        int32_t x = q.shape == 47 ? clamp((int32_t)buf[i] * 3, -32767, 32767) : (int32_t)buf[i];
        if (srate) {
            sr_acc += sr_inc;
            if (sr_acc >= 65536u) {
                sr_acc -= 65536u;
                sr_hold = bit_sh ? (x >= 0 ? (x >> bit_sh) << bit_sh : -((-x >> bit_sh) << bit_sh)) : x;
            }
            x = sr_hold;
        }
        if (sub) {
            sph += sub_inc;
            x += mulq15(osc_sine(sph), sub);
        }
        if (drv) {
#if !defined(__PI32V2__)
            float u0, u1;
            dsp_hiir_2x_up(&mib.hiir_up[pi][vi], (float)x, &u0, &u1);
            {
                int32_t d0 = softclip_adaa1((int32_t)((((int32_t)u0) >> 2) * (drive >> 2)) >> 11, &mib.adaa_drv[pi][vi]);
                int32_t d1 = softclip_adaa1((int32_t)((((int32_t)u1) >> 2) * (drive >> 2)) >> 11, &mib.adaa_drv[pi][vi]);
                x = (int32_t)dsp_hiir_2x_down(&mib.hiir_dn[pi][vi], (float)d0, (float)d1);
            }
#else
            x = softclip_adaa1(((x >> 2) * (drive >> 2)) >> 11, &mib.adaa_drv[pi][vi]);
#endif
        }
        if (flt_on) {
            if (flt_mode == MI_BR_FLT_BP) {
                int32_t bp = 0;
                (void)tsvf_tick(&flt, x >> 1, &ic1, &ic2, &bp);
                x = softclip_adaa1(bp << 1, &mib.adaa_out[pi][vi]);
            } else if (flt_mode == MI_BR_FLT_HP) {
                int32_t bp = 0, lp_v = tsvf_tick(&flt, x >> 1, &ic1, &ic2, &bp);
                int32_t hp = (x >> 1) - lp_v - ((k_q12 * bp) >> 12);
                x = softclip_adaa1(hp << 1, &mib.adaa_out[pi][vi]);
            } else {
                x = softclip_adaa1(tsvf_lp(&flt, x >> 1, &ic1, &ic2) << 1, &mib.adaa_out[pi][vi]);
            }
        }
        out[i] += voice_amp(x, m, i);
    }
    v->s[0] = ic1;
    v->s[1] = ic2;
    v->s[4] = (int32_t)sr_acc;
    v->s[5] = sr_hold;
    v->ph[2] = sph;
}

static const preset_t MIB_PRESETS[] = {
    /* 24 curated presets spotlighting Braids' signature algorithms
     * name, {SHAP, TIMB, COLR, ENV, CUT, RES, DRV, SUB}, {A D S R}, fenv, mono */
    {"CSAW LEAD",   { 0,  64, 52, 48, 127,  0,  8,  0}, { 0, 72, 108, 36}, 0, 0, FX( 4, 16, 18, 24), PAT(1)},
    {"MORPH PAD",   { 1,  56, 72, 24, 114, 10,  0,  0}, {42, 90, 120, 78}, 0, 0, FX( 0, 38, 22, 52), PAT(5)},
    {"TRIPLE SAW",  { 9,  48, 64, 36, 108, 16, 10, 24}, { 4, 78, 114, 46}, 0, 0, FX( 0, 32, 18, 38), PAT(5)},
    {"SAW COMB",    {15,  54, 78, 52, 120,  8,  6, 16}, { 0, 72,  96, 42}, 0, 0, FX( 4, 24, 20, 34), PAT(1)},
    {"CIRCUIT TOY", {16,  72, 84, 40, 127,  0, 16,  0}, { 0, 68,  92, 30}, 0, 0, FX( 8,  0, 24, 24), PAT(6)},
    {"ZLPF ACID",   {17,  44, 76, 72, 127,  0, 12, 32}, { 0, 62,  54, 24}, 0, 0, FX( 8,  0, 12, 16), PAT(2)},
    {"VOSIM VOX",   {21,  62, 56, 36, 127,  0,  0,  0}, {14, 82, 112, 52}, 0, 0, FX( 0, 26, 20, 44), PAT(4)},
    {"VOWEL CHOIR", {22,  52, 68, 28, 127,  0,  0,  0}, {38, 90, 118, 76}, 0, 0, FX( 0, 40, 22, 58), PAT(5)},
    {"VOWEL FOF",   {23,  60, 74, 34, 127,  0,  0,  0}, {22, 84, 114, 62}, 0, 0, FX( 0, 34, 20, 50), PAT(4)},
    {"HARMONICS",   {24,  48, 64, 42, 120,  6,  0,  0}, { 6, 80, 112, 48}, 0, 0, FX( 0, 24, 18, 38), PAT(3)},
    {"FEEDBACK FM", {26,  66, 58, 56, 122,  8,  6,  0}, { 0, 78,  84, 44}, 0, 0, FX( 0, 18, 22, 36), PAT(6)},
    {"CHAOS FM",    {27,  58, 76, 62, 118, 10, 12,  0}, { 0, 74,  76, 48}, 0, 0, FX( 6, 14, 24, 42), PAT(7)},
    {"PLUCKED KS",  {28,  72, 80,  0, 127,  0,  0,  0}, { 0, 88,  96, 62}, 0, 0, FX( 0, 16, 20, 40), PAT(3)},
    {"BOWED STRING",   {29,  64, 72, 18, 120,  6,  0,  0}, {30, 90, 120, 70}, 0, 0, FX( 0, 26, 18, 52), PAT(5)},
    {"BLOWN PIPE",  {30,  68, 62, 20, 124,  4,  0,  0}, {18, 86, 116, 54}, 0, 0, FX( 0, 18, 22, 48), PAT(4)},
    {"FLUTED AIR",  {31,  62, 74, 16, 124,  4,  0,  0}, {16, 86, 116, 56}, 0, 0, FX( 0, 22, 22, 52), PAT(4)},
    {"STRUCK BELL", {32,  66, 82,  0, 127,  0,  0,  0}, { 0, 92,  96, 78}, 0, 0, FX( 0, 14, 26, 56), PAT(7)},
    {"STRUCK DRUM", {33,  58, 68,  0, 127,  0,  8,  0}, { 0, 76,  80, 42}, 0, 0, FX( 4,  0, 14, 24), PAT(2)},
    {"WAVE MAP 2D", {38,  54, 66, 38, 120,  8,  0,  0}, {18, 86, 114, 58}, 0, 0, FX( 0, 30, 20, 46), PAT(4)},
    {"WAVE LINE",   {39,  60, 50, 44, 122,  8,  4,  0}, { 8, 82, 108, 48}, 0, 0, FX( 0, 26, 22, 40), PAT(3)},
    {"WT4X CHORD",  {40,  56, 76, 20, 122,  6,  0,  0}, {34, 90, 120, 74}, 0, 0, FX( 0, 44, 20, 56), PAT(5)},
    {"TWIN PEAKS",  {42,  64, 74, 36, 127,  0,  0,  0}, {24, 88, 112, 66}, 0, 0, FX( 0, 24, 26, 54), PAT(7)},
    {"GRANULAR CLOUD",  {44,  68, 72, 24, 127,  0,  0,  0}, {36, 90, 118, 80}, 0, 0, FX( 0, 32, 28, 64), PAT(5)},
    {"QUESTION ?",  {47,  64, 64, 32, 127,  0,  0,  0}, { 4, 80, 108, 44}, 0, 0, FX( 0, 18, 22, 36), PAT(6)},
    {"BRAIDS FOLD FM",    { 4,  76, 68, 28, 102, 24, 18, 32}, { 0, 76, 102, 40}, 0, 1, FX( 4, 22, 26, 44), PAT(1)},
    {"BRAIDS FREQ SHIFT",    {12,  58, 78, 36, 114, 18,  0, 24}, {12, 84, 114, 56}, 0, 0, FX( 0, 26, 30, 58), PAT(4)},
    /* MiniFreak-Inspired Macro Digital Archetypes (26..35) */
    {"SUPERSAW FREAK", { 9,  68, 82, 32, 116, 18,  8, 28}, { 2, 76, 116, 44}, 0, 0, FX( 4, 30, 22, 40), PAT(4)},
    {"SAWX COMB LEAD", {15,  72, 90, 48, 118, 14, 10, 16}, { 0, 74, 108, 38}, 0, 1, FX( 6, 22, 24, 34), PAT(1)},
    {"ZLPF SQUELCH",   {17,  58, 88, 80, 120,  0, 16, 36}, { 0, 66,  62, 22}, 0, 1, FX(10,  0, 14, 14), PAT(2)},
    {"FOLDED SUB",     { 4,  48, 56, 34,  94, 18, 12, 48}, { 0, 70, 106, 26}, 0, 1, FX( 8,  8,  0, 12), PAT(2)},
    {"VOWEL TALKER",   {22,  76, 82, 42, 124,  0,  0,  0}, { 6, 78, 114, 46}, 0, 0, FX( 0, 28, 24, 48), PAT(4)},
    {"TWO-OP BELL",    {26,  84, 74, 62, 124,  6,  4,  0}, { 0, 84,  58, 58}, 0, 0, FX( 0, 18, 26, 48), PAT(6)},
    {"PLUCKED HARP",   {28,  58, 72,  0, 124,  0,  0,  0}, { 0, 86,  64, 56}, 0, 0, FX( 0, 18, 22, 44), PAT(3)},
    {"WAVEFORM MORPH", { 1,  78, 84, 44, 114, 12,  0,  0}, {24, 90, 118, 74}, 0, 0, FX( 0, 34, 24, 54), PAT(5)},
    {"CHORD MATRIX",   {40,  72, 68, 28, 120,  8,  0,  0}, {28, 88, 118, 70}, 0, 0, FX( 0, 40, 22, 56), PAT(5)},
    {"CLOUD SWARM",    {44,  86, 84, 34, 122,  6,  0,  0}, {32, 92, 120, 82}, 0, 0, FX( 0, 34, 30, 68), PAT(5)},
    /* Lote 3 Macro Digital & Hybrid Expansion (36..55) */
    {"DESTROYER SYNC",  { 8,  76, 84, 58, 116, 18, 24, 24}, { 0, 72, 104, 34}, 0, 1, FX(14, 12, 18, 26), PAT(1)},
    {"SQUARE SUB BASS", { 5,  42, 64, 54,  92, 24, 18, 54}, { 0, 66,  98, 22}, 0, 1, FX(12,  0,  8, 12), PAT(2)},
    {"SAW SUB GROWL",   { 6,  56, 72, 66,  96, 26, 20, 48}, { 0, 68,  94, 24}, 0, 1, FX(14,  0, 10, 14), PAT(2)},
    {"SYNC PULSE LEAD", { 7,  68, 78, 62, 118, 14, 12, 16}, { 0, 74, 108, 36}, 0, 1, FX( 8, 16, 20, 30), PAT(1)},
    {"TRIPLE SQUARE",   {10,  58, 74, 40, 108, 16, 14, 30}, { 2, 76, 112, 42}, 0, 0, FX( 6, 24, 18, 34), PAT(5)},
    {"TRIPLE TRI PAD",  {11,  52, 68, 28, 112, 10,  0, 18}, {34, 92, 120, 78}, 0, 0, FX( 0, 36, 22, 56), PAT(5)},
    {"TRIPLE RING BELL",{13,  74, 82, 52, 122,  8, 14, 12}, { 0, 86,  92, 64}, 0, 0, FX( 0, 18, 26, 54), PAT(7)},
    {"SWARM DETUNE",    {14,  72, 86, 36, 114, 14,  8, 24}, {16, 88, 118, 66}, 0, 0, FX( 2, 34, 24, 52), PAT(5)},
    {"ZERO PEAK ACID",  {18,  52, 82, 74, 124,  0, 26, 48}, { 0, 74,  96, 24}, 0, 1, FX(10,  0, 12, 16), PAT(2)},
    {"ZERO BAND REZ",   {19,  64, 86, 68, 124,  0, 22, 32}, { 4, 78, 108, 38}, 0, 0, FX( 6, 18, 22, 34), PAT(6)},
    {"ZERO HIGH ZING",  {20,  70, 88, 64, 124,  0, 24, 24}, { 0, 78, 108, 36}, 0, 0, FX( 4, 14, 24, 38), PAT(6)},
    {"TWO-OP PURE FM",  {25,  62, 58, 64, 122,  6,  4,  0}, { 0, 80,  68, 48}, 0, 0, FX( 0, 16, 22, 42), PAT(3)},
    {"WAVETABLE KEYS",  {37,  54, 68, 46, 116, 10,  0,  0}, { 0, 82,  92, 48}, 0, 0, FX( 0, 26, 20, 42), PAT(3)},
    {"FOLDED SIN TRI",  { 3,  74, 78, 58, 114, 14, 12, 24}, { 0, 76, 102, 40}, 0, 0, FX( 6, 20, 18, 34), PAT(4)},
    {"DUAL SAW MORPH",  { 2,  64, 76, 44, 112, 16, 10, 28}, { 4, 78, 114, 44}, 0, 0, FX( 4, 28, 20, 40), PAT(5)},
    {"CLOCKED NOISE",   {43,  66, 74, 48, 118, 18, 14,  0}, { 8, 84,  96, 56}, 0, 0, FX( 8, 16, 28, 48), PAT(7)},
    {"PARTICLE SPRAY",  {45,  72, 82, 34, 124,  0, 16, 14}, { 8, 92, 118, 72}, 0, 0, FX( 0, 24, 32, 62), PAT(7)},
    {"QPSK DATA MODEM", {46,  58, 76, 42, 120, 10,  8,  0}, { 0, 72,  86, 36}, 0, 0, FX( 6, 12, 26, 36), PAT(6)},
    {"SYNTH SNARE HIT", {36,  66, 76,  0, 124,  0, 22, 14}, { 0, 78,  96, 42}, 0, 0, FX( 6,  0, 14, 24), PAT(2)},
    {"CYMBAL SHIMMER",  {35,  72, 82,  0, 124,  0, 18,  0}, { 0, 88, 108, 62}, 0, 0, FX( 0, 14, 22, 48), PAT(2)},
};

static const engine_t ENG_MACRO_MI = {
    .name = "BRAIDS",
    .page_title = {"SHAPE", "TONE"},
    .edit = {
        {"SHAP", F_ENUM, 0, MI_BRX_NSHAPES - 1, 0, N_MIB_SHAPE, 0},
        {"TIMB", F_PCT,  0, 127,  64, 0, 0},
        {"COLR", F_PCT,  0, 127,  52, 0, 0},
        {"ENV",  F_PCT,  0, 127,  36, 0, 0},
        {"CUT",  F_PCT,  0, 127, 127, 0, 0},
        {"RES",  F_PCT,  0, 127,   0, 0, 0},
        {"DRV",  F_PCT,  0, 127,   0, 0, 0},
        {"SUB",  F_PCT,  0, 127,   0, 0, 0},
    },
    .presets = MIB_PRESETS,
    .npresets = NELEM(MIB_PRESETS),
    .note_on = mib_note_on,
    .render = mib_render,
    .knob = {P_E1, P_E2, P_E4, P_E7},
    .poly = MIB_POLY,
    .keep = 0x03,
};
