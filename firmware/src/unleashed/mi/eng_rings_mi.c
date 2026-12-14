/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Engine #37 RINGS: Mutable Instruments Rings (MIT, Emilie Gillet) all 6 official modes at 44.1 kHz:
 *   0 MODAL  : 64-mode modal resonator
 *   1 SYMP   : 8 sympathetic strings
 *   2 STRNG  : modulated / inharmonic Karplus-Strong string with dispersion
 *   3 FM     : hidden 2-op FM voice with envelope follower
 *   4 SYMPQ  : sympathetic strings quantized to musical chord intervals
 *   5 STRRV  : inharmonic string + integrated Dattorro disaster reverb
 * Uses Felucca's engine_t.post() hook so Rings' internal 4-voice polyphonic resonator & reverb
 * ring out naturally across blocks, while taking zero CPU when idle. */
#include "mi_synth.h"

static const char *const N_MIR_MODEL[MI_RGX_COUNT] = {
    "MODAL", "SYMP", "STRNG", "FM", "SYMPQ", "STRRV"
};
static const char *const N_MIR_POLY[] = {"1", "2", "4"};

#define MIR_STRIDE MI_RGX_STRIDE
#define MIR_QCAP   8u

typedef struct {
    uint8_t note[MIR_QCAP];
    uint8_t vel[MIR_QCAP];
    uint8_t head, tail, count;
    float cur_note, cur_vel;
    uint32_t quiet_blks;
    uint8_t active;
} mir_trk_t;

static struct {
    uint8_t mem[NPART][MIR_STRIDE] __attribute__((aligned(8)));
    uint8_t ready[NPART];
    mir_trk_t trk[NPART];
} mir;

static void *mir_inst(uint32_t p)
{
    if (p >= NPART || mi_rgx_size() > MIR_STRIDE)
        return 0;
    if (!mir.ready[p]) {
        memset(mir.mem[p], 0, MIR_STRIDE);
        mi_rgx_init(mir.mem[p]);
        mir.ready[p] = 1;
    }
    return mir.mem[p];
}

static void mir_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    mir_trk_t *st;
    if (p >= NPART)
        return;
    (void)mir_inst(p);
    st = &mir.trk[p];
    if (st->count < MIR_QCAP) {
        st->note[st->tail] = v->note;
        st->vel[st->tail] = v->vel;
        st->tail = (uint8_t)((st->tail + 1u) % MIR_QCAP);
        st->count++;
    } else {
        st->note[(st->tail + MIR_QCAP - 1u) % MIR_QCAP] = v->note;
        st->vel[(st->tail + MIR_QCAP - 1u) % MIR_QCAP] = v->vel;
    }
    st->active = 1;
    st->quiet_blks = 0;
}

static void mir_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    (void)v;
    (void)out;
    (void)n;
    if (p < NPART && !mir.trk[p].count)
        mir.trk[p].cur_note = (float)m->pitch16 * (1.0f / 16.0f);
}

static uint32_t mir_post(track_t *t, int32_t *out, uint32_t n)
{
    uint32_t pi = (uint32_t)(t - trk), done = 0;
    const int16_t *p = t->p;
    mir_trk_t *st;
    void *inst;
    mi_rgx_params_t q;
    int strum = 0;
    int32_t peak = 0;
    float aux_mix, gain;
    if (pi >= NPART)
        return 0;
    st = &mir.trk[pi];
    if (!st->active && !st->count)
        return 0;
    inst = mir_inst(pi);
    if (!inst)
        return 0;
    if (n > CTL)
        n = CTL;

    if (st->count > 0) {
        st->cur_note = (float)st->note[st->head];
        st->cur_vel = (float)st->vel[st->head] * (1.0f / 127.0f);
        st->head = (uint8_t)((st->head + 1u) % MIR_QCAP);
        st->count--;
        strum = 1;
        st->quiet_blks = 0;
    }

    {
        static const int POLY_MAP[3] = {1, 2, 4};
        int32_t lfo = mulq15(t->lfo_val, t->lfo_fade);
        int32_t lfo_flt = (lfo * p[P_LD_FLT]) >> 15;
        int32_t lfo_shp = (lfo * p[P_LD_SHP]) >> 15;
        q.model = clamp(p[P_E0], 0, (int32_t)MI_RGX_COUNT - 1);
        q.poly = POLY_MAP[clamp(p[P_E5], 0, 2)];
        q.strum = strum;
        q.note = st->cur_note;
        q.structure = (float)clamp(p[P_E1] + lfo_shp, 0, 127) * (1.0f / 127.0f);
        q.brightness = (float)clamp(p[P_E2] + lfo_flt, 0, 127) * (1.0f / 127.0f);
        q.damping = (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f);
        q.position = (float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f);
        q.exc_level = st->cur_vel > 0.05f ? st->cur_vel : 0.75f;
    }

    aux_mix = (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f);
    gain = (0.75f + (float)clamp(p[P_E7], 0, 127) * (1.65f / 127.0f)) * (0.45f + 0.55f * q.exc_level) * 1.25f;

    while (done < n) {
        float b[MI_RGX_MAX_BLOCK], ax[MI_RGX_MAX_BLOCK];
        uint32_t k = n - done < MI_RGX_MAX_BLOCK ? n - done : MI_RGX_MAX_BLOCK, i;
        float side_w = 0.45f + 0.55f * aux_mix;
        mi_rgx_render(inst, &q, b, ax, k);
        q.strum = 0;
        for (i = 0; i < k; i++) {
            float mid = (b[i] + ax[i]) * 0.5f * gain;
            float sid = (ax[i] - b[i]) * 0.5f * gain * side_w;
            float fm = mid * 32767.0f;
            float fs = sid * 32767.0f;
            int32_t x = fm > 32767.0f ? 32767 : (fm < -32767.0f ? -32767 : (int32_t)fm);
            int32_t sx = fs > 32767.0f ? 32767 : (fs < -32767.0f ? -32767 : (int32_t)fs);
            int32_t a = x < 0 ? -x : x;
            int32_t as = sx < 0 ? -sx : sx;
            if (a > peak)
                peak = a;
            if (as > peak)
                peak = as;
            out[done + i] += (mulq15(x, VOICE_FS) * 6) / 5;
            sk_dpan_side[pi][done + i] += (mulq15(sx, VOICE_FS) * 6) / 5;
            sk_dpan_on[pi] = 1u;
        }
        done += k;
    }

    if (peak < 24 && !st->count) {
        if (++st->quiet_blks > 120u) {
            st->active = 0;
            return 0;
        }
    } else {
        st->quiet_blks = 0;
    }
    return 1;
}

static const preset_t MIR_PRESETS[] = {
    /* 12 curated presets covering all 6 official Rings modes
     * name, {MODL, STRC, BRIT, DAMP, POS, POLY, ODD, GAIN}, {A D S R}, fenv, mono */
    {"MODAL BELL",  {0,  46, 82,  76, 36, 2, 64, 90}, {0, 80, 127, 60}, 0, 0, FX(0, 12, 22, 46), PAT(3)},
    {"MARIMBA 64",  {0,  28, 64,  52, 24, 2, 48, 96}, {0, 70, 127, 48}, 0, 0, FX(0,  8, 16, 34), PAT(3)},
    {"SYMPATHETIC HARP",   {1,  56, 78,  84, 34, 2, 72, 92}, {0, 80, 127, 70}, 0, 0, FX(0, 16, 24, 52), PAT(5)},
    {"SITAR DRONE", {1,  92, 86,  96, 58, 2, 80, 90}, {0, 80, 127, 80}, 0, 0, FX(0, 20, 26, 58), PAT(4)},
    {"PLUCKED STRING", {2,  34, 72,  74, 28, 2, 56, 94}, {0, 76, 127, 56}, 0, 0, FX(0, 10, 18, 38), PAT(3)},
    {"INHARMONIC WIRE", {2, 102, 88,  86, 66, 2, 76, 92}, {0, 80, 127, 68}, 0, 0, FX(0, 18, 26, 48), PAT(7)},
    {"RINGS FM BELL", {3,  72, 76,  72, 48, 2, 64, 92}, {0, 76, 127, 58}, 0, 0, FX(0, 14, 22, 44), PAT(6)},
    {"RINGS FM BASS", {3,  32, 54,  48, 26, 0, 32, 98}, {0, 64, 127, 36}, 0, 0, FX(6,  0, 10, 18), PAT(2)},
    {"SYMPATHETIC CHORD",  {4,  68, 80,  86, 40, 2, 78, 90}, {0, 80, 127, 72}, 0, 0, FX(0, 22, 24, 56), PAT(5)},
    {"MAJOR 9 HARP",   {4, 104, 84,  88, 32, 2, 80, 90}, {0, 80, 127, 74}, 0, 0, FX(0, 24, 26, 60), PAT(5)},
    {"DISASTER STRING",  {5,  48, 76,  86, 44, 2, 88, 88}, {0, 80, 127, 80}, 0, 0, FX(0, 20, 20, 42), PAT(5)},
    {"CATHEDRAL KARPLUS", {5,  82, 68, 100, 62, 2, 96, 86}, {0, 84, 127, 90}, 0, 0, FX(0, 26, 24, 54), PAT(4)},
    {"RINGS DUO RESONATOR",   {1,  64, 82,  86, 38, 2, 74, 94}, {0, 84, 127, 72}, 0, 0, FX(0, 30, 28, 66), PAT(5)},
    {"RINGS BEADS CLOUD",   {4,  76, 86,  90, 44, 2, 82, 92}, {0, 86, 127, 78}, 0, 0, FX(0, 28, 32, 74), PAT(5)},
    /* World Musical Traditions Pack (sympathetic strings / bells / marimba) */
    {"CHARANGO",    {2,  58, 86,  92, 38, 1, 64,124}, {0, 92, 127, 76}, 0, 0, FX(0, 20, 22, 54), PAT(5)},
    {"WORLD KOTO",    {1,  66, 76,  84, 30, 2, 68, 92}, {0, 84, 127, 68}, 0, 0, FX(0, 24, 26, 62), PAT(4)},
    {"TANPURA",     {1,  82, 72,  98, 22, 2, 88, 90}, {16, 98, 127, 88}, 0, 0, FX(0, 28, 30, 68), PAT(4)},
    {"KALIMBA",     {0,  56, 78,  86, 48, 1, 56,122}, {0, 90, 127, 72}, 0, 0, FX(0, 20, 24, 56), PAT(2)},
    {"BONANG",      {0,  84, 74,  90, 40, 2, 78, 90}, {0, 92, 127, 78}, 0, 0, FX(0, 28, 32, 68), PAT(4)},
};

static const engine_t ENG_RINGS_MI = {
    .name = "RINGS",
    .page_title = {"RESON", "POLY"},
    .edit = {
        {"MODL", F_ENUM, 0, MI_RGX_COUNT - 1, 0, N_MIR_MODEL, 0},
        {"STRC", F_PCT,  0, 127, 46, 0, 0},
        {"BRIT", F_PCT,  0, 127, 78, 0, 0},
        {"DAMP", F_PCT,  0, 127, 74, 0, 0},
        {"POS",  F_PCT,  0, 127, 36, 0, 0},
        {"POLY", F_ENUM, 0,   2,  2, N_MIR_POLY, 0},
        {"ODD",  F_PCT,  0, 127, 64, 0, 0},
        {"GAIN", F_PCT,  0, 127, 90, 0, 0},
    },
    .presets = MIR_PRESETS,
    .npresets = NELEM(MIR_PRESETS),
    .note_on = mir_note_on,
    .render = mir_render,
    .post = mir_post,
    .knob = {P_E1, P_E2, P_E3, P_E4},
    .poly = 4,
};
