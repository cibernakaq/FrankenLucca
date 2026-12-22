/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 3dSam (Clipper), Optimist contributors */
/* STRINGS: 1970s divide-down string ensemble (Solina/ARP/Elka style, Clipper 1.1 via Optimist).
 * EDIT 1 (REG): 16', 8', 4', ENS   EDIT 2 (TONE): CUT, RATE, SHP, RES */
typedef struct { uint32_t lfo[2]; } str_mem_t;
static str_mem_t str_st[NPART];

static void strings_block(track_t *t)
{
    uint32_t part = (uint32_t)(t - trk) % NPART;
    int32_t rate = t->p[P_E5];
    uint32_t k = 8192u + (uint32_t)rate * 448u;
    str_mem_t *sm = &str_st[part];
    sm->lfo[0] += (uint32_t)(((uint64_t)(58000u * CTL) * k) >> 15);
    sm->lfo[1] += (uint32_t)(((uint64_t)(584000u * CTL) * k) >> 15);
}

static void strings_note_on(track_t *t, voice_t *v)
{
    (void)t;
    if (!v->env && !v->env_out) {
        v->ph[0] = v->ph[1] = v->ph[2] = 0;
        v->s[0] = v->s[1] = 0;
    }
}

AINL int32_t str_reg(uint32_t ph, uint32_t inc, int32_t x)
{
    int32_t a = osc_saw(ph, inc);
    return x ? a + mulq15(((a - osc_saw(ph + 0x80000000u, inc)) >> 1) - a, x) : a;
}

static void strings_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    int32_t acc[CTL];
    uint32_t part = (uint32_t)(t - trk) % NPART, i, k;
    int32_t g16 = p[P_E0] * 34, g8 = p[P_E1] * 34, g4 = p[P_E2] * 34;
    int32_t ens = p[P_E3], shp = p[P_E6] * 258;
    int32_t ic1 = v->s[0], ic2 = v->s[1];
    uint32_t inc16 = m->inc >> 1;
    tsvf_t flt;
    const str_mem_t *sm = &str_st[part];
    if (n > CTL)
        return;
    for (i = 0; i < n; i++)
        acc[i] = 0;
    for (k = 0; k < 3u; k++) {
        int32_t s1 = osc_sine(sm->lfo[0] + k * 0x55555555u), s2 = osc_sine(sm->lfo[1] + k * 0x55555555u);
        int32_t dq = ((s1 * 14 + s2 * 4) >> 4) * ens;
        int32_t fq = dq * 38 / 260096;
        uint32_t inc = inc16 + (uint32_t)(((int64_t)(int32_t)inc16 * fq) >> 16), ph = v->ph[k];
        for (i = 0; i < n; i++, ph += inc) {
            int32_t s = 0;
            if (g16)
                s += mulq15(str_reg(ph, inc, shp), g16);
            if (g8)
                s += mulq15(str_reg(ph << 1, inc << 1, shp), g8);
            if (g4 && inc < 0x20000000u)
                s += mulq15(str_reg(ph << 2, inc << 2, shp), g4);
            acc[i] += s;
        }
        v->ph[k] = ph;
    }
    tsvf_coef(&flt, (p[P_E4] << 8) + m->cutoff + ((v->pitch16 - 60 * 16) << 3), p[P_E7]);
    for (i = 0; i < n; i++) {
        int32_t y = tsvf_lp(&flt, acc[i] >> 1, &ic1, &ic2);
        if (y > 16000 || y < -16000)
            y = soft_knee(y, 16000);
        out[i] += VOICE_OUT(y << 1, amp_at(m, i), 1);
    }
    v->s[0] = ic1;
    v->s[1] = ic2;
}

#if !defined(__PI32V2__)
/* v5.28: Stereo F32 3-phase Solina BBD Ensemble for #16 STRINGS */
static void strings_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    float acc_l[CTL], acc_r[CTL];
    uint32_t part = (uint32_t)(t - trk) % NPART, i, k;
    float g16 = (float)p[P_E0] * (34.0f / 32768.0f);
    float g8  = (float)p[P_E1] * (34.0f / 32768.0f);
    float g4  = (float)p[P_E2] * (34.0f / 32768.0f);
    float ens = (float)p[P_E3];
    int32_t shp = p[P_E6] * 258;
    int32_t ic1 = v->s[0], ic2 = v->s[1];
    int32_t ic1_r = v->s[2], ic2_r = v->s[3];
    uint32_t inc16 = m->inc >> 1;
    tsvf_t flt;
    const str_mem_t *sm = &str_st[part];
    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float da = n ? (a1 - a0) / (float)n : 0.0f;
    /* 3-phase stereo Solina BBD pan weights (0 deg = L, 120 deg = C, 240 deg = R) */
    static const float PAN_L[3] = { 0.88f, 0.50f, 0.16f };
    static const float PAN_R[3] = { 0.16f, 0.50f, 0.88f };
    if (n > CTL || !out_l || !out_r) return;
    for (i = 0u; i < n; i++) { acc_l[i] = 0.0f; acc_r[i] = 0.0f; }
    for (k = 0u; k < 3u; k++) {
        int32_t s1 = osc_sine(sm->lfo[0] + k * 0x55555555u);
        int32_t s2 = osc_sine(sm->lfo[1] + k * 0x55555555u);
        int32_t dq = ((s1 * 14 + s2 * 4) >> 4) * (int32_t)ens;
        int32_t fq = dq * 38 / 260096;
        uint32_t inc = inc16 + (uint32_t)(((int64_t)(int32_t)inc16 * fq) >> 16), ph = v->ph[k];
        float pl = PAN_L[k] * 1.32f, pr = PAN_R[k] * 1.32f;
        for (i = 0u; i < n; i++, ph += inc) {
            float sf = 0.0f;
            if (g16 > 0.0f) sf += (float)str_reg(ph, inc, shp) * (g16 * (1.0f / 32768.0f));
            if (g8  > 0.0f) sf += (float)str_reg(ph << 1, inc << 1, shp) * (g8  * (1.0f / 32768.0f));
            if (g4  > 0.0f && inc < 0x20000000u) sf += (float)str_reg(ph << 2, inc << 2, shp) * (g4  * (1.0f / 32768.0f));
            acc_l[i] += sf * pl;
            acc_r[i] += sf * pr;
        }
        v->ph[k] = ph;
    }
    tsvf_coef(&flt, (p[P_E4] << 8) + m->cutoff + ((v->pitch16 - 60 * 16) << 3), p[P_E7]);
    float vfs = (float)VOICE_FS * (1.0f / 32768.0f);
    for (i = 0u; i < n; i++) {
        int32_t xl = clamp((int32_t)(acc_l[i] * 16384.0f), -65535, 65535);
        int32_t xr = clamp((int32_t)(acc_r[i] * 16384.0f), -65535, 65535);
        float yl = (float)(soft_knee(tsvf_lp(&flt, xl, &ic1, &ic2), 16000) << 1) * (1.0f / 32768.0f);
        float yr = (float)(soft_knee(tsvf_lp(&flt, xr, &ic1_r, &ic2_r), 16000) << 1) * (1.0f / 32768.0f);
        /* Violin / Cello wooden body presence EQ tilt driven by 16'/4' register balance */
        float body_tilt = (g16 - g4) * 0.18f;
        float mid_s = 0.5f * (yl + yr);
        yl += body_tilt * mid_s * 0.4f;
        yr += body_tilt * mid_s * 0.4f;
        float amp = (a0 + da * (float)i) * vfs;
        out_l[i] += yl * amp;
        out_r[i] += yr * amp;
    }
    v->s[0] = ic1; v->s[1] = ic2; v->s[2] = ic1_r; v->s[3] = ic2_r;
}
#endif

static const preset_t STRINGS_PRESETS[] = {
    /* {16', 8', 4', ENS, CUT, RATE, SHP, RES}, {A D S R}, fenv, mono */
    {"SOLINA",      { 40, 127,  70, 100,  92, 50,   0, 10}, { 50, 100, 120,  80},  0, 0, FX(0, 10, 10, 50), PAT(5)},
    {"VIOLINS",     {  0, 127, 100,  90, 100, 60,  20, 15}, { 40, 100, 120,  70},  0, 0, FX(0, 10, 10, 45), PAT(5)},
    {"CELLOS",      {127,  80,   0,  80,  76, 45,  30, 20}, { 50, 100, 120,  80},  0, 0, FX(0,  0,  0, 40), PAT(5)},
    {"ENSEMBLE",    { 90, 110,  90, 127,  96, 55,  10, 10}, { 60, 100, 125,  90},  0, 0, FX(0,  0, 14, 60), PAT(5)},
    {"STRING MACHINE", { 60, 127,  40, 110,  84, 40,   0, 25}, { 30, 100, 120,  60},  0, 0, FX(0, 20,  0, 45), PAT(5)},
    {"GLASS STRINGS",   {  0,  90, 127, 120, 110, 70,  50, 30}, { 70, 100, 120,  95},  0, 0, FX(0,  0, 24, 70), PAT(5)},
    {"DARK ENSEMBLE",    {127, 100,  20, 100,  64, 35,   0, 15}, { 80, 100, 125, 100},  0, 0, FX(0,  0, 10, 65), PAT(5)},
    {"PULSE STRINGS",   { 50, 127,  60,  90,  90, 50, 110, 10}, { 40, 100, 120,  70},  0, 0, FX(0,  0, 10, 50), PAT(5)},
    {"OMNI STRINGS",    { 60, 127,  90, 110,  96, 55,  10, 15}, { 50, 100, 120,  80},  0, 0, FX(0,  0, 10, 55), PAT(5)},
    {"SLOW STRINGS",    { 40, 127,  60, 100,  84, 40,   0, 10}, {100, 100, 125, 105},  0, 0, FX(0,  0, 10, 65), PAT(5)},
    {"STRING STAB",    { 50, 127,  80,  90, 100, 60,   0, 10}, {  0,  80,  60,  50}, 20, 0, FX(0,  0, 20, 40), PAT(6)},
    {"CHOIR STRINGS",   { 20, 127,  90, 127,  80, 30,  60, 30}, { 70, 100, 120,  90},  0, 0, FX(0,  0, 10, 65), PAT(5)},
    {"BRIGHT STRINGS",  {  0, 127, 127, 100, 112, 60,   0, 20}, { 40, 100, 120,  70},  0, 0, FX(0,  0, 10, 50), PAT(5)},
    {"LOW STRINGS",     {127,  60,   0,  90,  70, 40,  10, 10}, { 60, 100, 120,  80},  0, 0, FX(0,  0,  0, 45), PAT(5)},
    {"80S STRINGS",     { 40, 127,  60,  60,  96, 80,  40, 10}, { 40, 100, 120,  70},  0, 0, FX(0, 20, 10, 50), PAT(5)},
    {"TAPE STRINGS",    { 60, 127,  50, 127,  80, 20,   0, 10}, { 60, 100, 120,  80},  0, 0, FX(0,  0, 10, 55), PAT(5)},
    /* Folded standout ENSEMB presets */
    {"VINTAGE ENSEMBLE", { 60, 120,  72, 118,  86, 48,  12, 16}, { 60,  90, 112,  80},  0, 0, FX(0, 12, 10, 50), PAT(5)},
    {"GLASS CHOIR", { 30, 110,  96, 122,  92, 42,  36, 22}, { 80,  90, 115,  95},  0, 0, FX(0, 10, 20, 60), PAT(5)},
    {"DUSK ORCHESTRA",   {100, 110,  64, 127,  84, 36,  24, 18}, { 75,  95, 115,  90},  0, 0, FX(0, 14, 24, 56), PAT(5)},
    {"ABYSS PAD",   {120,  96,  36, 124,  68, 24,  48, 28}, {100, 100, 120, 105},  0, 0, FX(0, 10, 30, 70), PAT(5)},
    {"BREATHY CHOIR", { 48, 118,  84, 127,  74, 45,  72, 26}, { 90,  95, 115, 100},  0, 0, FX(0,  6, 20, 65), PAT(5)},
    {"HUGE ENSEMBLE", {110, 127,  92, 127, 104, 28,  18, 14}, { 70,  90, 115, 100},  0, 0, FX(0,  0, 10, 50), PAT(5)},
#ifdef STALLION_BANK_STRINGS
    STALLION_BANK_STRINGS
#endif
};

static const engine_t ENG_STRINGS = {
    .name = "STRINGS",
    .page_title = {"REG", "TONE"},
    .edit = {
        PU("16'",  F_PCT,    0, 127,  40, 0),
        PU("8'",   F_PCT,    0, 127, 127, 0),
        PU("4'",   F_PCT,    0, 127,  70, 0),
        PU("ENS",  F_PCT,    0, 127, 100, 0),
        PU("CUT",  F_CUTOFF, 0, 127,  92, 0),
        PU("RATE", F_PCT,    0, 127,  50, 0),
        PU("SHP",  F_PCT,    0, 127,   0, 0),
        PU("RES",  F_PCT,    0, 127,  10, 0),
    },
    .presets = STRINGS_PRESETS,
    .npresets = NELEM(STRINGS_PRESETS),
    .knob = {P_E3, P_E4, P_E1, P_ATK},
    .keep = 0x03,
    .note_on = strings_note_on,
    .render = strings_render,
    .block = strings_block,
};
