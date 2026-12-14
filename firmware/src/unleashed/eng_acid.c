/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Charles Vestal (X0X: charlesvestal/fm1-x0x 80b7d40; dsp/bass303.c)
 * Open303: Copyright (c) 2009 Robin Schmidt (www.rs-met.com), MIT */
/* ACID: X0X / Open303 TB-303 bass voice with Devilfish ranges and Soft / RAT drive
 * (via Optimist, ported to Felucca Unleashed).
 * EDIT 1 (FILT): CUT, RESO, ENV, DEC   EDIT 2 (VOICE): ACC, WAVE, DRV, SLD */
#define BASS303_LITE 0
#ifndef DSPF_FAST
#define DSPF_FAST FAST(acid)
#endif
#define blep acid_blep
#include "bass303.c"
#undef blep

typedef struct {
    uint8_t ready, gate;
    struct {
        uint8_t on, note, acc;
        int16_t e[8];
    } pend;
    bass303_t b;
} acid_mem_t;
ENG_MEM_FITS("ACID", sizeof(acid_mem_t));
AINL acid_mem_t *acid_pm(int k) { return (k >= 0 && k < NPART) ? (acid_mem_t *)ENG_MEM((uint32_t)k) : 0; }

static const uint8_t ACID_POT[8] = {BASS303_CUTOFF, BASS303_RESO, BASS303_ENVMOD, BASS303_DECAY, BASS303_ACCENT,
                                    BASS303_WAVE, BASS303_DRIVE, BASS303_SLIDE};

static FASTI(acid) bass303_t *acid_part(int k)
{
    acid_mem_t *am = acid_pm(k);
    if (!am)
        return 0;
    if (!am->ready) {
        bass303_init(&am->b);
        am->ready = 1;
    }
    return &am->b;
}

static FAST(acid) FM_SETUP void acid_pots(int k, const int16_t *e)
{
    bass303_t *b = acid_part(k);
    int i;
    int16_t v, drv;
    if (!b)
        return;
    for (i = 0; i < 8; i++) {
        v = ACID_POT[i] == BASS303_WAVE ? (int16_t)(e[i] & 1) : e[i];
        if (bass303_get(b, ACID_POT[i]) != v)
            bass303_set(b, ACID_POT[i], v);
    }
    drv = (e[5] & 2) ? BASS303_DRV_RAT : BASS303_DRV_SOFT;
    if (bass303_get(b, BASS303_DRVTYPE) != drv)
        bass303_set(b, BASS303_DRVTYPE, drv);
}

static FAST(acid) FM_SETUP void acid_note0(int k, int note, int accent, int slide)
{
    acid_mem_t *am = acid_pm(k);
    bass303_t *b = acid_part(k);
    if (!b || !am)
        return;
    bass303_note_on(b, note, accent, slide);
    am->gate = 1;
}

static FAST(acid) FM_SETUP void acid_due(int k)
{
    acid_mem_t *am = acid_pm(k);
    if (!am || !am->pend.on)
        return;
    am->pend.on = 0;
    acid_pots(k, am->pend.e);
    acid_note0(k, am->pend.note, am->pend.acc, 0);
}

static FAST(acid) FM_SETUP void acid_start(int k, const int16_t *e, int note, int accent)
{
    acid_mem_t *am = acid_pm(k);
    int i;
    if (!am)
        return;
    acid_due(k);
    for (i = 0; i < 8; i++)
        am->pend.e[i] = e[i];
    am->pend.note = (uint8_t)note, am->pend.acc = (uint8_t)(accent != 0), am->pend.on = 1;
}

static FAST(acid) FM_SETUP void acid_note(int k, int note, int accent, int slide)
{
    acid_due(k);
    acid_note0(k, note, accent, slide);
}

static FAST(acid) FM_SETUP void acid_off(int k)
{
    acid_mem_t *am = acid_pm(k);
    bass303_t *b;
    acid_due(k);
    b = acid_part(k);
    if (b && am && am->gate) {
        bass303_note_off(b);
        am->gate = 0;
    }
}

static FAST(acid) void acid_render(int k, int32_t *out, int n, int32_t gain)
{
    bass303_t *b = acid_part(k);
    float y[64], g = (float)gain;
    int i;
    if (!b || n <= 0)
        return;
    if (n > 64)
        n = 64;
    bass303_render(b, y, n);
    for (i = 0; i < n; i++) {
        float s = y[i] * g;
        s = fm_clip_sym(s, 1048576.0f);
        out[i] += (int32_t)s;
    }
}

static const char *const N_ACID_WAVE[] = {"SAW", "SQR", "SAW R", "SQR R"};

static FASTI(acid) int acid_k(const track_t *t) { return (int)(t - trk); }

static void acid_note_on(track_t *t, voice_t *v)
{
    if (t >= &trk[NPART])
        return;
    acid_start(acid_k(t), &t->p[P_E0], v->note, v->vel >= 120u);
}

static void acid_legato(track_t *t, voice_t *v)
{
    if (t >= &trk[NPART])
        return;
    acid_note(acid_k(t), v->note, v->vel >= 120u, 1);
}

static FAST(acid) void acid_render_v(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    int16_t e[8];
    int32_t c = m->cutoff - (v->vel > 110 ? (m->envq15 * 24) >> 7 : 0), i;
    if (t >= &trk[NPART] || v != &t->v[0])
        return;
    acid_due(acid_k(t));
    for (i = 0; i < 8; i++)
        e[i] = t->p[P_E0 + i];
    e[0] = (int16_t)clamp(e[0] + (c >> 8), 0, 127);
    acid_pots(acid_k(t), e);
    if (!v->gate)
        acid_off(acid_k(t));
    acid_render(acid_k(t), out, (int)n, (VOICE_FS * 29) / 10);
}

static const preset_t ACID_PRESETS[] = {
    /* {CUT, RESO, ENV, DEC, ACC, WAVE, DRV, SLD}, {A D S R}, fenv, mono */
    {"ACID LINE", {40, 100, 70, 50,  80, 0,  0, 21}, {0, 0, 127, 12}, 0, 1, FX(0, 0, 20, 10), PAT(1)},
    {"ACID SQUARE",  {30,  90, 60, 40,  70, 1,  0, 21}, {0, 0, 127, 12}, 0, 1, FX(0, 0, 20, 10), PAT(1)},
    {"ACID RAGE", {55, 115, 90, 60, 100, 0, 70, 30}, {0, 0, 127, 12}, 0, 1, FX(0, 0, 10,  0), PAT(1)},
    {"ACID DUB",  {20,  70, 40, 90,  40, 0,  0, 60}, {0, 0, 127, 20}, 0, 1, FX(0, 0, 50, 30), PAT(1)},
#ifdef STALLION_BANK_ACID
    STALLION_BANK_ACID
#endif
};

static const engine_t ENG_ACID = {
    .name = "ACID",
    .page_title = {"FILT", "VOICE"},
    .edit = {
        PU("CUT",  F_PCT,  0, 127, 64, 0),
        PU("RESO", F_PCT,  0, 127, 64, 0),
        PU("ENV",  F_PCT,  0, 127, 64, 0),
        PU("DEC",  F_PCT,  0, 127, 64, 0),
        PU("ACC",  F_PCT,  0, 127, 64, 0),
        PN("WAVE", F_ENUM, 0,   3,  0, N_ACID_WAVE),
        PU("DRV",  F_PCT,  0, 127,  0, 0),
        PU("SLD",  F_PCT,  0, 127, 21, 0),
    },
    .presets = ACID_PRESETS,
    .npresets = NELEM(ACID_PRESETS),
    .knob = {P_E0, P_E1, P_E2, P_E3},
    .poly = 1,
    .mem = sizeof(acid_mem_t),
    .note_on = acid_note_on,
    .render = acid_render_v,
};
