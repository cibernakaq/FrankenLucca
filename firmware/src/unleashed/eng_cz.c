/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio), Optimist contributors
 * Native playback (cz_native.c) after Devin Acker's uPD933 model (MAME, BSD-3-Clause). */
/* CZ: Casio CZ-1 style phase distortion with 8-step DCO/DCW/DCA envelopes (Melodee via Optimist,
 * ported to Felucca Unleashed).
 * EDIT 1 (TONE): TONE, DCW, W.TIM, DTN   EDIT 2 (LINE): A.TIM, LINE, MOD, VIB */
#define CZ_NUSER 0
#define CZ_GAIN 1
static const uint8_t CZ_ENV_BASE[2][3] = {{55,38,21},{112,95,78}};
static const uint8_t CZ_ENV_END[2][3] = {{54,37,20},{111,94,77}};

typedef struct { uint32_t rate[8]; int32_t level[8]; uint8_t sustain, end; } cz_env_def_t;
typedef struct { int32_t level; uint8_t stage, gate; } cz_env_t;
typedef struct { cz_env_t eg[2][3]; uint32_t vib_phase, vib_ticks, noise; int16_t hb_z[2]; } cz_voice_t;
typedef struct { uint8_t line, mod, vib, tone; int32_t dcw, det16, detf, wtim, atim; } cz_ed_t;

typedef struct {
    cz_voice_t v[NVOICE];
    uint8_t tone[128];
    cz_env_def_t defs[2][3];
    cz_ed_t ed;
    uint32_t key;
} cz_mem_t;
ENG_MEM_FITS("CZ", sizeof(cz_mem_t));
AINL cz_mem_t *cz_mem(uint32_t p) { return (cz_mem_t *)ENG_MEM(p); }
#define cz_tone(p) (cz_mem(p)->tone)
#define cz_defs(p) (cz_mem(p)->defs)
#define cz_ed(p) (cz_mem(p)->ed)
#define cz_key_of(p) (cz_mem(p)->key)

static FASTI(cz) cz_voice_t *cz_voice(track_t *t, voice_t *v)
{
    return &cz_mem((uint32_t)(t - trk) % NPART)->v[(uint32_t)(v - t->v) % NVOICE];
}
#define cz_cos neg_cos16

static FAST(cz) int32_t cz_env_tick(cz_env_t *e, const cz_env_def_t *d, uint32_t gate)
{
    uint32_t left = 65536u;
    if (e->gate && !gate && d->sustain <= d->end && e->stage <= d->sustain)
        e->stage = d->sustain + 1u;
    e->gate = (uint8_t)gate;
    for (uint32_t k = 0; k < 8u && e->stage <= d->end; k++) {
        uint32_t st = e->stage, rate = d->rate[st];
        int32_t target = st == d->end ? 0 : d->level[st];
        int32_t delta = target - e->level;
        uint32_t dist = (uint32_t)(delta < 0 ? -delta : delta);
        uint32_t step = (uint32_t)mulq16((int32_t)rate, left);
        if (dist > step) {
            e->level += delta < 0 ? -(int32_t)step : (int32_t)step;
            break;
        }
        e->level = target;
        if (gate && st == d->sustain) break;
        e->stage++;
        if (dist && rate) {
            uint32_t used = (uint32_t)(((uint64_t)dist << 16) / rate);
            left = used < left ? left - used : 0;
        }
        if (!left) break;
    }
    return e->level;
}

#include "cz_native.c"

typedef struct { uint8_t r[8], l[8], sus, end; } cz_pe_t;
typedef struct { uint8_t w1, w2, win, kw, ka, level, vp, vw, va; cz_pe_t env[3]; } cz_pl_t;
typedef struct {
    uint8_t line, mod, oct, sign, doct, note, fine, vwave, vrate, vdep, vdelay;
    cz_pl_t ln[2];
} cz_panel_t;

#define CZ_E(r1, l1, r2, l2, r3, l3, r4, l4, sus, end) {{r1, r2, r3, r4, 99, 99, 99, 99}, {l1, l2, l3, l4, 0, 0, 0, 0}, sus, end}
#define CZ_FLAT CZ_E(99, 0, 99, 0, 99, 0, 99, 0, 8, 0)
enum {
    CZT_INIT, CZT_BASS, CZT_RESO, CZT_BELL, CZT_BRASS, CZT_PAD, CZT_BREATH, CZT_KEYS,
    CZT_STR, CZT_ORGAN, CZT_SLAP, CZT_LEAD, CZT_CHOIR, CZT_PLUCK, CZT_MARIMB, CZT_CLAV,
    CZT_N
};
static const char *const N_CZ_TONE[CZT_N] = {
    "INIT", "BASS", "RESO", "BELL", "BRASS", "PAD", "BREATH", "KEYS",
    "STR", "ORGAN", "SLAP", "LEAD", "CHOIR", "PLUCK", "MARIMB", "CLAV"
};

static const cz_panel_t CZ_TONES[CZT_N] = {
    [CZT_INIT] = {0, 0, 0, 0, 0, 0, 0, 0, 50, 0, 0, {
        {0, 0, 0, 0, 0, 15, 0, 0, 0, {CZ_FLAT, CZ_E(99, 55, 50, 35, 60, 0, 0, 0, 1, 2), CZ_E(99, 99, 50, 88, 60, 0, 0, 0, 1, 2)}},
        {0, 0, 0, 0, 0, 15, 0, 0, 0, {CZ_FLAT, CZ_E(99, 55, 50, 35, 60, 0, 0, 0, 1, 2), CZ_E(99, 99, 50, 88, 60, 0, 0, 0, 1, 2)}}}},
    [CZT_BASS] = {0, 0, 0, 0, 0, 0, 0, 0, 50, 0, 0, {
        {1, 2, 0, 2, 0, 15, 0, 5, 4, {CZ_FLAT, CZ_E(99, 92, 62, 18, 64, 0, 0, 0, 1, 2), CZ_E(99, 99, 48, 78, 72, 0, 0, 0, 1, 2)}},
        {0, 0, 0, 0, 0, 15, 0, 0, 0, {CZ_FLAT, CZ_FLAT, CZ_FLAT}}}},
    [CZT_RESO] = {0, 0, 1, 0, 0, 12, 0, 0, 50, 0, 0, {
        {2, 0, 3, 0, 0, 15, 0, 4, 2, {CZ_FLAT, CZ_E(44, 99, 32, 22, 58, 0, 0, 0, 1, 2), CZ_E(92, 99, 42, 86, 60, 0, 0, 0, 1, 2)}},
        {0, 0, 0, 0, 0, 15, 0, 0, 0, {CZ_FLAT, CZ_FLAT, CZ_FLAT}}}},
    [CZT_BELL] = {3, 1, 0, 0, 1, 7, 14, 0, 46, 0, 0, {
        {2, 4, 1, 0, 0, 15, 0, 2, 4, {CZ_FLAT, CZ_E(99, 86, 26, 24, 34, 0, 0, 0, 1, 2), CZ_E(99, 99, 22, 68, 38, 0, 0, 0, 8, 2)}},
        {5, 0, 2, 0, 0, 13, 0, 1, 4, {CZ_FLAT, CZ_E(99, 72, 32, 16, 36, 0, 0, 0, 1, 2), CZ_E(99, 99, 28, 60, 40, 0, 0, 0, 8, 2)}}}},
    [CZT_BRASS] = {2, 0, 0, 0, 0, 0, 7, 0, 56, 10, 26, {
        {0, 1, 0, 0, 0, 15, 0, 5, 3, {CZ_FLAT, CZ_E(58, 86, 52, 68, 56, 0, 0, 0, 1, 2), CZ_E(70, 99, 52, 92, 62, 0, 0, 0, 1, 2)}},
        {0, 0, 0, 0, 0, 15, 0, 0, 0, {CZ_FLAT, CZ_FLAT, CZ_FLAT}}}},
    [CZT_PAD] = {2, 0, 0, 0, 0, 0, 14, 0, 42, 8, 42, {
        {1, 2, 2, 0, 0, 15, 0, 2, 2, {CZ_FLAT, CZ_E(48, 72, 28, 48, 42, 0, 0, 0, 1, 2), CZ_E(64, 99, 36, 94, 42, 0, 0, 0, 1, 2)}},
        {1, 3, 0, 0, 0, 14, 0, 2, 2, {CZ_FLAT, CZ_E(50, 64, 30, 44, 42, 0, 0, 0, 1, 2), CZ_E(64, 96, 38, 92, 42, 0, 0, 0, 1, 2)}}}},
    [CZT_BREATH] = {3, 2, 0, 0, 0, 0, 0, 0, 50, 0, 0, {
        {4, 1, 4, 0, 0, 15, 0, 0, 2, {CZ_FLAT, CZ_E(64, 62, 48, 36, 52, 0, 0, 0, 1, 2), CZ_E(52, 99, 44, 88, 54, 0, 0, 0, 1, 2)}},
        {6, 0, 1, 0, 0, 11, 0, 0, 2, {CZ_FLAT, CZ_E(60, 74, 48, 44, 52, 0, 0, 0, 1, 2), CZ_E(56, 99, 44, 82, 54, 0, 0, 0, 1, 2)}}}},
    [CZT_KEYS] = {0, 0, 0, 0, 0, 0, 0, 0, 50, 0, 0, {
        {2, 3, 0, 2, 2, 15, 0, 5, 6, {CZ_FLAT, CZ_E(99, 82, 50, 32, 58, 0, 0, 0, 1, 2), CZ_E(99, 99, 44, 84, 60, 0, 0, 0, 1, 2)}},
        {0, 0, 0, 0, 0, 15, 0, 0, 0, {CZ_FLAT, CZ_FLAT, CZ_FLAT}}}},
    [CZT_STR] = {2, 0, 0, 0, 0, 0, 9, 0, 44, 12, 36, {
        {0, 5, 0, 0, 0, 15, 0, 2, 2, {CZ_FLAT, CZ_E(52, 78, 32, 58, 44, 0, 0, 0, 1, 2), CZ_E(66, 99, 36, 94, 46, 0, 0, 0, 1, 2)}},
        {5, 1, 0, 0, 0, 14, 0, 2, 2, {CZ_FLAT, CZ_E(54, 72, 34, 52, 44, 0, 0, 0, 1, 2), CZ_E(66, 98, 38, 92, 46, 0, 0, 0, 1, 2)}}}},
    [CZT_ORGAN] = {2, 0, 0, 0, 0, 0, 4, 0, 52, 14, 18, {
        {4, 1, 0, 0, 0, 15, 0, 0, 0, {CZ_FLAT, CZ_E(99, 68, 60, 64, 62, 0, 0, 0, 1, 2), CZ_E(99, 99, 72, 99, 66, 0, 0, 0, 1, 2)}},
        {1, 5, 0, 0, 0, 12, 0, 0, 0, {CZ_FLAT, CZ_E(99, 54, 58, 50, 62, 0, 0, 0, 1, 2), CZ_E(99, 96, 70, 96, 66, 0, 0, 0, 1, 2)}}}},
    [CZT_SLAP] = {0, 0, 0, 0, 0, 0, 0, 0, 50, 0, 0, {
        {6, 2, 1, 2, 0, 15, 0, 6, 4, {CZ_FLAT, CZ_E(99, 94, 58, 12, 68, 0, 0, 0, 1, 2), CZ_E(99, 99, 52, 68, 74, 0, 0, 0, 1, 2)}},
        {0, 0, 0, 0, 0, 15, 0, 0, 0, {CZ_FLAT, CZ_FLAT, CZ_FLAT}}}},
    [CZT_LEAD] = {2, 0, 0, 0, 0, 0, 5, 0, 58, 18, 20, {
        {1, 6, 0, 0, 0, 15, 0, 4, 3, {CZ_FLAT, CZ_E(88, 90, 54, 66, 60, 0, 0, 0, 1, 2), CZ_E(96, 99, 60, 95, 64, 0, 0, 0, 1, 2)}},
        {2, 0, 0, 0, 0, 13, 0, 4, 3, {CZ_FLAT, CZ_E(82, 80, 50, 58, 60, 0, 0, 0, 1, 2), CZ_E(92, 96, 58, 92, 64, 0, 0, 0, 1, 2)}}}},
    [CZT_CHOIR] = {2, 0, 0, 0, 0, 0, 11, 0, 40, 10, 40, {
        {5, 0, 2, 0, 0, 15, 0, 2, 2, {CZ_FLAT, CZ_E(48, 74, 26, 56, 40, 0, 0, 0, 1, 2), CZ_E(64, 99, 32, 94, 42, 0, 0, 0, 1, 2)}},
        {4, 3, 2, 0, 0, 13, 0, 2, 2, {CZ_FLAT, CZ_E(50, 66, 28, 48, 40, 0, 0, 0, 1, 2), CZ_E(64, 96, 34, 90, 42, 0, 0, 0, 1, 2)}}}},
    [CZT_PLUCK] = {0, 0, 0, 0, 0, 0, 0, 0, 50, 0, 0, {
        {7, 1, 0, 0, 0, 15, 0, 5, 4, {CZ_FLAT, CZ_E(99, 88, 48, 10, 56, 0, 0, 0, 1, 2), CZ_E(99, 99, 44, 24, 58, 0, 0, 0, 8, 2)}},
        {0, 0, 0, 0, 0, 15, 0, 0, 0, {CZ_FLAT, CZ_FLAT, CZ_FLAT}}}},
    [CZT_MARIMB] = {3, 0, 0, 0, 0, 12, 4, 0, 46, 0, 0, {
        {4, 0, 1, 0, 0, 15, 0, 4, 4, {CZ_FLAT, CZ_E(99, 76, 54,  8, 58, 0, 0, 0, 1, 2), CZ_E(99, 99, 42, 16, 60, 0, 0, 0, 8, 2)}},
        {0, 5, 0, 0, 0, 11, 0, 3, 4, {CZ_FLAT, CZ_E(99, 64, 50,  6, 56, 0, 0, 0, 1, 2), CZ_E(99, 92, 46, 12, 58, 0, 0, 0, 8, 2)}}}},
    [CZT_CLAV] = {0, 0, 0, 0, 0, 0, 0, 0, 50, 0, 0, {
        {2, 6, 0, 1, 0, 15, 0, 6, 4, {CZ_FLAT, CZ_E(99, 90, 46, 18, 62, 0, 0, 0, 1, 2), CZ_E(99, 99, 42, 34, 64, 0, 0, 0, 1, 2)}},
        {0, 0, 0, 0, 0, 15, 0, 0, 0, {CZ_FLAT, CZ_FLAT, CZ_FLAT}}}},
};

static FAST(cz) uint32_t cz_sx_rate(uint32_t e, uint32_t a) { return e == 0 ? a * 127u / 99u : e == 1 ? 8u + a * 119u / 99u : a * 119u / 99u; }
static FAST(cz) uint32_t cz_sx_level(uint32_t e, uint32_t a) { return e == 0 ? a + (a > 63u ? 4u : 0u) : e == 1 ? a * 127u / 99u : a ? a + 28u : 0u; }
static FAST(cz) __attribute__((noinline)) void cz_encode(const cz_panel_t *p, uint8_t *d)
{
    static const uint8_t VW[4] = {8, 4, 32, 2};
    static const uint8_t KA[10] = {0, 8, 17, 26, 36, 47, 58, 69, 82, 95}, KW[10] = {0, 31, 44, 57, 70, 83, 96, 111, 146, 255};
    uint32_t j, l, e, v;
    FAST_ZERO(cz, d, 128);
    d[0] = (uint8_t)((p->line & 3u) | (p->oct & 3u) << 2);
    d[1] = p->sign & 1u;
    d[2] = (uint8_t)((p->fine + (p->fine ? (p->fine - 1u) / 15u : 0u)) << 2);
    d[3] = (uint8_t)(p->doct * 12u + p->note);
    d[4] = VW[p->vwave & 3u];
    for (j = 0; j < 3u; j++) {
        uint32_t n = j == 0 ? p->vdelay : j == 1 ? p->vrate : p->vdep;
        uint32_t group = n < 32u ? 0u : (n - 16u) / 16u, step = 1u << group;
        if (j == 1) {
            static const uint16_t START[6] = {0x20, 0x460, 0x8e0, 0x11e0, 0x23e0, 0x47e0};
            v = START[group] + 32u * step * (n - (group ? 16u + 16u * group : 0u));
        } else {
            v = group ? ((n - 16u - 16u * group) * step + ((17u << group) - 1u)) : n;
            if (j == 2)
                v = n == 99u ? 0x300u : v + step;
        }
        d[5 + j * 3] = (uint8_t)n;
        d[6 + j * 3] = (uint8_t)v;
        d[7 + j * 3] = (uint8_t)(v >> 8);
    }
    for (l = 0; l < 2u; l++) {
        const cz_pl_t *q = &p->ln[l];
        uint32_t o = l ? 71u : 14u, mod = l ? 0u : p->mod;
        d[o] = (uint8_t)(q->w1 << 5 | (q->w2 ? (q->w2 - 1u) << 2 | 2u : 0u) | q->win >> 2);
        d[o + 1] = (uint8_t)((q->win & 3u) << 6 | (mod == 1u ? 4u : mod == 2u ? 3u : 0u) << 3);
        d[o + 2] = (uint8_t)(q->ka | (15u - q->level) << 4);
        d[o + 3] = KA[q->ka % 10u];
        d[o + 4] = q->kw;
        d[o + 5] = KW[q->kw % 10u];
        for (e = 0; e < 3u; e++) {
            const cz_pe_t *ep = &q->env[e];
            uint32_t off = o + (e == 2u ? 6u : e == 1u ? 23u : 40u), prev = 0;
            uint32_t vel = e == 0u ? q->vp : e == 1u ? q->vw : q->va;
            d[off] = (uint8_t)(ep->end | (15u - vel) << 4);
            for (j = 0; j < 8u; j++) {
                uint32_t val = j == ep->end ? 0u : ep->l[j];
                d[off + 1 + 2 * j] = (uint8_t)(cz_sx_rate(e, ep->r[j]) | (val < prev ? 128u : 0u));
                d[off + 2 + 2 * j] = (uint8_t)(cz_sx_level(e, val) | (ep->sus == j ? 128u : 0u));
                prev = val;
            }
        }
    }
}

static FAST(cz) void cz_block(track_t *t)
{
    uint32_t part = (uint32_t)(t - trk) % NPART, tone = (uint32_t)t->p[P_E0] % CZT_N, key;
    const int16_t *p = t->p;
    cz_ed_t *ed = &cz_ed(part);
    int32_t c = p[P_E3], d16 = c * 16 / 100;
    ed->dcw = p[P_E1] * 8;
    ed->wtim = p[P_E2];
    ed->atim = p[P_E4];
    ed->det16 = d16;
    ed->detf = (c * 16 - d16 * 100) * 2367 / 16000;
    ed->line = (uint8_t)clamp(p[P_E5], 0, 4);
    ed->mod = (uint8_t)clamp(p[P_E6], 0, 3);
    ed->vib = (uint8_t)clamp(p[P_E7], 0, 99);
    key = 1u + tone + ((uint32_t)(ed->wtim + 64) << 4) + ((uint32_t)(ed->atim + 64) << 12);
    if (key != cz_key_of(part)) {
        if (tone != ed->tone || !cz_key_of(part))
            cz_encode(&CZ_TONES[tone], cz_tone(part));
        ed->tone = (uint8_t)tone;
        cz_part_defs(cz_tone(part), cz_defs(part), ed->wtim, ed->atim);
        cz_key_of(part) = key;
    }
}

static void cz_note_on(track_t *t, voice_t *v)
{
    cz_voice_t *c = cz_voice(t, v);
    if (!v->env_out) {
        memset(c, 0, sizeof *c);
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = 0;
        v->ph[0] = v->ph[1] = v->ph[2] = 0;
#if !defined(__PI32V2__) && defined(FELUCCA_FASTMATH_H)
        uint32_t cpart = (uint32_t)(t - trk) % NPART;
        uint32_t cvi = (uint32_t)(v - t->v) % NVOICE;
        cz_adaa_x1[cpart][cvi] = 0.0f;
        cz_adaa_F1[cpart][cvi] = 0.0f;
#endif
    } else {
        c->vib_phase = c->vib_ticks = 0;
    }
    for (uint32_t l = 0; l < 2u; l++)
        for (uint32_t e = 0; e < 3u; e++) {
            c->eg[l][e].gate = 1;
            c->eg[l][e].stage = 0;
        }
    c->noise = 0x6D2B79F5u ^ (uint32_t)v->note * 0x9E3779B9u;
}

static FAST(cz) int cz_done(track_t *t, voice_t *v)
{
    uint32_t part = (uint32_t)(t - trk) % NPART;
    const uint8_t *b = cz_tone(part);
    cz_voice_t *c = cz_voice(t, v);
    uint32_t ls = cz_lines(b, &cz_ed(part));
    uint32_t a = ls == 1u ? 1u : 0u, z = ls >= 2u ? 1u : a;
    return c->eg[a][2].stage > (b[CZ_ENV_END[a][2]] & 7u) &&
           c->eg[z][2].stage > (b[CZ_ENV_END[ls == 2u ? 0u : z][2]] & 7u);
}

static const char *const N_CZ_LINE[] = {"TONE", "1", "2", "1+1'", "1+2'"};
static const char *const N_CZ_MOD[] = {"TONE", "OFF", "RING", "NOISE"};

static const preset_t CZ_PRESETS[] = {
    /* {TONE, DCW, W.TIM, DTN, A.TIM, LINE, MOD, VIB}, {A D S R}, fenv, mono */
    {"CZ INIT",          {CZT_INIT,   0,   0,  0,   0, 1, 1,  0}, { 0,  64, 127, 36}, 0, 0, FX(0,  0,  0,  0), PAT(6)},
    {"PHASE DIST BASS",  {CZT_BASS,  18, -14,  3,  -8, 3, 1,  0}, { 0,  46,  64, 18}, 0, 1, FX(6,  0,  0,  6), PAT(2)},
    {"RESO SWEEP",       {CZT_RESO,  24,  18,  8,  10, 4, 1,  6}, { 8,  72, 108, 48}, 0, 0, FX(0,  0, 12, 16), PAT(4)},
    {"GLASS BELL",       {CZT_BELL,  28,  16, 12,   0, 4, 2,  0}, { 0,  52,  24, 72}, 0, 0, FX(0, 22, 14, 22), PAT(7)},
    {"WIRE BRASS",       {CZT_BRASS, 14,   8, 10,  12, 3, 1, 14}, {18,  76, 114, 42}, 0, 0, FX(0, 24,  6, 14), PAT(6)},
    {"SOFT PAD",         {CZT_PAD,   -6,  24, 14,   6, 3, 1, 18}, {46,  86, 118, 82}, 0, 0, FX(0, 48, 12, 22), PAT(5)},
    {"NOISE BREATH",     {CZT_BREATH,12,  14,  6,  20, 4, 3, 12}, {28,  80, 104, 68}, 0, 0, FX(0, 28, 10, 20), PAT(5)},
    {"PULSE KEYS",       {CZT_KEYS,  10, -10,  4,  -6, 1, 1,  0}, { 0,  56,  72, 34}, 0, 0, FX(0, 20,  8, 12), PAT(6)},
    /* Folded PHASE presets */
    {"PHASE DIST BRASS", {CZT_BRASS,-12,  16,  9,  16, 3, 1, 20}, {12,  72,  96, 44}, 0, 0, FX(0, 22,  8, 16), PAT(6)},
    {"PHASE DIST ORGAN", {CZT_KEYS,  16, -12,  5,  -4, 4, 1, 16}, { 0, 127, 127, 26}, 0, 0, FX(0, 42,  0, 14), PAT(6)},
    {"PHASE DIST RESO",  {CZT_RESO,  32,  22, 14, -10, 3, 1,  0}, { 0,  62,  36, 52}, 0, 0, FX(4,  0, 14, 18), PAT(1)},
    {"PHASE DIST WIRE",  {CZT_BELL,  36,  12, 18,  -2, 4, 2, 10}, { 6,  78,  84, 58}, 0, 0, FX(16,30, 10, 16), PAT(4)},
    /* 12..39: Clean-room CZ/PD archive classics */
    {"CZ FUNK SLAP",     {CZT_SLAP,  22, -16,  2, -10, 1, 1,  0}, { 0,  48,  52, 18}, 0, 1, FX(8,  0,  0,  8), PAT(2)},
    {"CZ ENSEMBLE STR",  {CZT_STR,    8,  18, 12,   4, 3, 1, 14}, {36,  86, 114, 78}, 0, 0, FX(0, 52, 10, 24), PAT(5)},
    {"CZ JAZZ ORGAN",    {CZT_ORGAN,  6, -10,  4,  -6, 3, 1, 12}, { 0, 127, 127, 24}, 0, 0, FX(4, 38,  0, 16), PAT(6)},
    {"CZ SOLO LEAD",     {CZT_LEAD,  18,   6,  8,   8, 3, 1, 18}, { 0,  72, 108, 34}, 0, 1, FX(8, 22, 14, 16), PAT(4)},
    {"CZ ANGEL CHOIR",   {CZT_CHOIR, 10,  22, 16,   4, 4, 1, 16}, {44,  90, 116, 84}, 0, 0, FX(0, 48, 16, 28), PAT(5)},
    {"CZ KOTO PLUCK",    {CZT_PLUCK, 26, -12,  4, -12, 1, 1,  0}, { 0,  52,  16, 32}, 0, 0, FX(0, 18, 12, 18), PAT(3)},
    {"CZ MARIMBA PD",    {CZT_MARIMB,14, -14,  6, -14, 3, 1,  0}, { 0,  46,   8, 28}, 0, 0, FX(0, 14, 10, 16), PAT(3)},
    {"CZ CLAVINET PD",   {CZT_CLAV,  24, -18,  2, -10, 1, 1,  0}, { 0,  54,  28, 22}, 0, 0, FX(6, 16,  6, 12), PAT(6)},
    {"CZ SUB MOOG",      {CZT_BASS, -10,  -8,  6,  -4, 3, 1,  0}, { 0,  58,  84, 20}, 0, 1, FX(8,  0,  0,  6), PAT(2)},
    {"CZ RING CHIME",    {CZT_BELL,  20,  10, 14,   0, 4, 2,  4}, { 0,  66,  20, 76}, 0, 0, FX(0, 26, 18, 26), PAT(7)},
    {"CZ SYNTH BRASS",   {CZT_BRASS, 22,  12, 12,  10, 3, 1, 10}, {10,  74, 110, 40}, 0, 0, FX(4, 28,  8, 16), PAT(6)},
    {"CZ SPACE PAD",     {CZT_PAD,   16,  28, 20,   6, 4, 1, 22}, {54,  92, 120, 90}, 0, 0, FX(0, 54, 18, 28), PAT(5)},
    {"CZ NOISE FLUTE",   {CZT_BREATH,-8,  16,  8,  18, 4, 3, 16}, {22,  82, 108, 60}, 0, 0, FX(0, 24, 14, 22), PAT(6)},
    {"CZ TINE EP",       {CZT_KEYS,  14,  10, 10,  12, 3, 1,  8}, { 0,  72,  64, 48}, 0, 0, FX(0, 34, 10, 18), PAT(6)},
    {"CZ ACID RESO",     {CZT_RESO,  38,  -6,  0, -14, 1, 1,  0}, { 0,  52,  24, 22}, 0, 1, FX(12, 0, 10, 12), PAT(1)},
    {"CZ PIPE ORGAN",    {CZT_ORGAN, 18,  14,  8,  10, 4, 1,  6}, { 4, 127, 127, 46}, 0, 0, FX(0, 36, 12, 34), PAT(6)},
    {"CZ STRING WASH",   {CZT_STR,   20,  26, 18,   4, 4, 1, 20}, {50,  92, 118, 88}, 0, 0, FX(0, 58, 14, 26), PAT(5)},
    {"CZ SYNC LEAD",     {CZT_LEAD,  30,  -4,  4,   4, 1, 1, 12}, { 0,  68, 112, 30}, 0, 1, FX(10,18, 12, 14), PAT(4)},
    {"CZ GLASS HARP",    {CZT_PLUCK, 16,   8, 12,  14, 3, 1,  6}, { 0,  64,  28, 52}, 0, 0, FX(0, 30, 16, 24), PAT(7)},
    {"CZ METALLIC PAD",  {CZT_CHOIR, 24,  18, 10,   4, 4, 2, 14}, {36,  88, 112, 76}, 0, 0, FX(0, 42, 18, 26), PAT(5)},
    {"CZ HOUSE BASS",    {CZT_SLAP,  14, -20,  6, -14, 3, 1,  0}, { 0,  44,  38, 16}, 0, 1, FX(6,  0,  0,  8), PAT(2)},
    {"CZ VIBRAPHONE",    {CZT_MARIMB, 8,   6, 10,  16, 4, 1, 24}, { 0,  62,  24, 54}, 0, 0, FX(0, 26, 14, 22), PAT(7)},
    {"CZ DIGITAL HARP",  {CZT_CLAV,  18,  10, 14,  12, 3, 1,  4}, { 0,  68,  32, 46}, 0, 0, FX(0, 28, 14, 20), PAT(3)},
    {"CZ WARP SWEEP",    {CZT_RESO,  42,  26, 16,  14, 3, 2, 12}, {16,  80, 104, 62}, 0, 0, FX(6, 24, 18, 24), PAT(13)},
    {"CZ VELVET BRASS",  {CZT_BRASS,  6,  16, 14,  18, 4, 1, 16}, {22,  82, 112, 52}, 0, 0, FX(0, 32, 10, 18), PAT(6)},
    {"CZ RING LEAD",     {CZT_LEAD,  26,  10, 10,   8, 4, 2, 14}, { 0,  70, 106, 36}, 0, 1, FX(8, 20, 16, 18), PAT(4)},
    {"CZ ICE ORGAN",     {CZT_ORGAN, 28,   8, 12,   8, 4, 2, 10}, { 0, 112, 118, 38}, 0, 0, FX(0, 34, 12, 22), PAT(6)},
    {"CZ DREAM BELL",    {CZT_BELL,  16,  20, 16,  24, 4, 1, 18}, { 4,  76,  38, 82}, 0, 0, FX(0, 38, 18, 28), PAT(7)},
};

static const engine_t ENG_CZ = {
    .name = "CZ",
    .page_title = {"TONE", "LINE"},
    .edit = {
        PN("TONE",  F_ENUM,   0, CZT_N - 1, 0, N_CZ_TONE),
        PU("DCW",   F_BIPCT,-64, 63,        0, 0),
        PU("W.TIM", F_BIPCT,-64, 63,        0, 0),
        PU("DTN",   F_INT,  -64, 63,        0, "ct"),
        PU("A.TIM", F_BIPCT,-64, 63,        0, 0),
        PN("LINE",  F_ENUM,   0,  4,        0, N_CZ_LINE),
        PN("MOD",   F_ENUM,   0,  3,        0, N_CZ_MOD),
        PU("VIB",   F_INT,    0, 99,        0, 0),
    },
    .presets = CZ_PRESETS,
    .npresets = NELEM(CZ_PRESETS),
    .knob = {P_E1, P_E2, P_E3, P_E4},
    .ownenv = 1,
    .done = cz_done,
    .mem = sizeof(cz_mem_t),
    .note_on = cz_note_on,
    .render = cz_native_render,
    .block = cz_block,
};
