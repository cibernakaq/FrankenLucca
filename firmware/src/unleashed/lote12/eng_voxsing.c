/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Engine #54 LYRIC-VOX (v5.30 HNM-6F) — Thin Felucca adapter delegating pure C11
 * HNM-6F SIMD DSP & PSOLA WAV playback to firmware/src/fl_orig/kernels/voxsing_kernel.h. */
#ifndef UNLEASHED_ENG_VOXSING_C
#define UNLEASHED_ENG_VOXSING_C

#include "ul_sing_g2p.c"
#include "../../fl_orig/kernels/voxsing_kernel.h"

#define SING_NH FL_SING_NH

static const char *const N_SING_LANG[SING_LANG_N] = {"ESPA", "ENGL"};
static const char *const N_SING_ADV[SING_ADV_N]   = {"SYLL", "WORD", "PHON", "AUTO", "WAV"};

/* 12 vowel formant targets F1..F5 (Hz) matching SV_AA..SV_UW (used by PI32V2 fallback) */
static const uint16_t SING_VF[SV_N][5] = {
    { 730, 1090, 2440, 3400, 4400 },
    { 660, 1720, 2410, 3500, 4500 },
    { 530, 1840, 2480, 3500, 4450 },
    { 280, 2250, 2960, 3650, 4550 },
    { 520,  850, 2410, 3300, 4300 },
    { 300,  840, 2240, 3200, 4200 },
    { 640, 1190, 2390, 3400, 4350 },
    { 440, 1040, 1680, 3350, 4250 },
    { 390, 1990, 2550, 3600, 4500 },
    { 440, 1020, 2240, 3300, 4200 },
    { 570,  840, 2410, 3320, 4220 },
    { 290,  820, 2200, 3180, 4150 },
};

static fl_sing_voice_t sing_vst[NTRK][UL_SING_POLY] __attribute__((section(".pool")));

static inline void sing_fill_in(const track_t *t, const voice_t *v, const vmod_t *m, fl_orig_voice_in_t *in)
{
    uint32_t k;
    in->sample_rate = (float)FS;
    in->freq_hz     = 0.0f;
    in->pitch_mul   = 1.0f;
    in->vel         = (float)clamp((int32_t)v->vel, 0, 127) * (1.0f / 127.0f);
    in->vel_raw     = (float)clamp((int32_t)v->vel, 0, 127);
    in->aftertouch  = (float)clamp((int32_t)t->at, 0, 127) * (1.0f / 127.0f);
    in->mod_cutoff  = m ? m->cutoff : 0;
    in->mod_timbre  = m ? m->shape : (64 << 8);
    in->env_amp_q15 = m ? m->envq15 : 32767;
    for (k = 0u; k < 8u; k++) {
        in->p[k] = t->p[P_E0 + k];
    }
    in->note       = v->note;
    in->preset_idx = t->preset;
    in->gate       = (uint8_t)(v->gate ? 1u : 0u);
    in->pad_       = 0u;
}

static void sing_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= UL_SING_POLY) {
        return;
    }
    fl_sing_voice_t *st = &sing_vst[ti][vi];

    ul_sing_cfg_t *cfg = &ul_sing_cfg[ti];
    uint8_t kl = (uint8_t)clamp(t->p[P_E2], 0, SING_LANG_N - 1);
    if (cfg->text[0] && cfg->lang != kl) {
        cfg->lang = kl;
        ul_sing_reparse(ti);
    }
    uint8_t adv = (uint8_t)clamp(t->p[P_E1], 0, SING_ADV_N - 1);
    cfg->adv_mode = adv;
    cfg->speed = (uint8_t)clamp(t->p[P_E3], 0, 127);

    ul_sing_ensure_default(ti);
    uint16_t p_end = 0u;
    uint16_t p_start = fl_sing_pick_start_phon((const fl_sing_stream_t *)&ul_sing_stream[ti],
                                               (fl_sing_rt_t *)&ul_sing_rt[ti],
                                               adv, &p_end);
    int has_env = (v->env || v->env_out) ? 1 : 0;
    if (!has_env) {
        v->ph[0] = 0u;
        v->ph[1] = 0u;
        v->ph[2] = 0u;
        v->s[0] = 0;
        v->s[1] = 0;
    }
    fl_sing_note_on(st, (const fl_sing_stream_t *)&ul_sing_stream[ti],
                    p_start, p_end, adv, v->note, v->age, (float)FS, has_env);
}

#if !defined(__PI32V2__)
static void voxsing_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti, vi, k, act_v = 0u;
    fl_orig_voice_in_t in;
    uint32_t inc_u;
    float f0_hz, rel_ms, a0, a1, shp_bias;

    if (!t || !v || !out_l || !out_r || n == 0u || n > CTL) {
        return;
    }
    ti = (uint32_t)(t - trk) % NTRK;
    vi = (uint32_t)(v - t->v);
    if (vi >= UL_SING_POLY) {
        return;
    }
    if (ul_sing_stream[ti].n_phon == 0u) {
        return;
    }

    for (k = 0u; k < UL_SING_POLY; k++) {
        if (t->v[k].active) {
            act_v++;
        }
    }
    inc_u = (m && m->inc) ? m->inc : (uint32_t)(((uint64_t)220u << 32) / FS);
    f0_hz = (float)((double)inc_u * (double)FS / 4294967296.0);
    rel_ms = 25.0f + (float)clamp(t->p[P_REL], 0, 127) * 5.0f;
    a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    shp_bias = m ? (float)(((m->shape >> 8) - 64) * 2) : 0.0f;
    sing_fill_in(t, v, m, &in);

    fl_sing_render_core(&sing_vst[ti][vi],
                        (const fl_sing_stream_t *)&ul_sing_stream[ti],
                        &ul_sing_rt[ti].last_unit,
                        ul_sing_wav_buf, ul_sing_wav_len, ul_sing_wav_loaded,
                        &in, f0_hz, rel_ms, a0, a1, shp_bias,
                        act_v, vi, out_l, out_r, n);
}
#endif

static void sing_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
#if !defined(__PI32V2__)
    float fl[CTL], fr[CTL];
    uint32_t i;
    if (n > CTL) {
        n = CTL;
    }
    memset(fl, 0, n * sizeof(float));
    memset(fr, 0, n * sizeof(float));
    voxsing_render_f32(t, v, fl, fr, n, m);
    for (i = 0u; i < n; i++) {
        float y = 0.5f * (fl[i] + fr[i]) * 32768.0f;
        out[i] += clamp((int32_t)y, -32767, 32767);
    }
#else
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= UL_SING_POLY) {
        return;
    }
    fl_sing_voice_t *st = &sing_vst[ti][vi];
    const ul_sing_cfg_t *cfg = &ul_sing_cfg[ti];
    if (!cfg->unit_cnt) {
        return;
    }
    const ul_sing_unit_t *ut = &cfg->units[ul_sing_rt[ti].last_unit % cfg->unit_cnt];
    uint32_t v_idx = ut->v1 % SV_N;
    int32_t fa1[3], fa2[3], fa3[3], fkq[3];
    uint32_t k, i;
    for (k = 0u; k < 3u; k++) {
        vxp_svf_coef((int32_t)SING_VF[v_idx][k], (int32_t)VXP_BASE_BW[k], &fa1[k], &fa2[k], &fa3[k], &fkq[k]);
    }
    for (i = 0u; i < n; i++) {
        v->ph[0] += m->inc;
        int32_t x = osc_saw(v->ph[0], m->inc) >> 3;
        int32_t sum = 0;
        for (k = 0u; k < 3u; k++) {
            int32_t v3 = x - st->s2[k];
            int32_t v1 = (fa1[k] * st->s1[k] + fa2[k] * v3) >> 13;
            int32_t v2 = st->s2[k] + ((fa2[k] * st->s1[k] + fa3[k] * v3) >> 13);
            st->s1[k] = clamp(2 * v1 - st->s1[k], -120000, 120000);
            st->s2[k] = clamp(2 * v2 - st->s2[k], -120000, 120000);
            sum += (v1 * fkq[k]) >> 12;
        }
        out[i] += voice_amp(soft_knee(sum, 20000), m, i);
    }
#endif
}

static const preset_t VOXSING_PRESETS[] = {
    /* TRACT, MODE, LANG, SPEED, FSHFT, BREAT, GROWL, CHOIR */
    {"SING INIT",       {VXT_ALTO,   SING_ADV_AUTO, SING_LANG_ES, 64, 64,  0,  0, 18}, { 4, 88, 120, 22}, 18, 0, FX(0,  8,  4, 14), PAT(5)},
    {"SPANISH CHOIR",   {VXT_SOPR,   SING_ADV_AUTO, SING_LANG_ES, 60, 64,  0,  0, 56}, { 8, 90, 120, 32}, 20, 0, FX(0, 16,  8, 24), PAT(5)},
    {"ENGLISH CHOIR",   {VXT_ALTO,   SING_ADV_AUTO, SING_LANG_EN, 66, 64,  0,  0, 52}, { 8, 88, 118, 30}, 20, 0, FX(0, 14,  8, 22), PAT(5)},
    {"WORD FLOW",       {VXT_TENR,   SING_ADV_WORD, SING_LANG_ES, 64, 62,  0,  4, 24}, { 4, 92, 122, 22}, 22, 0, FX(0,  8,  4, 14), PAT(5)},
    {"AUTO PHRASE",     {VXT_SOPR,   SING_ADV_AUTO, SING_LANG_ES, 62, 64,  0,  0, 36}, { 6, 94, 124, 26}, 20, 0, FX(0, 12,  6, 18), PAT(5)},
    {"ROBOT TEXT",      {VXT_ROBT,   SING_ADV_AUTO, SING_LANG_EN, 78, 64,  0, 16,  6}, { 0, 78, 118, 18}, 24, 0, FX(2,  8,  4, 12), PAT(13)},
    {"CYBORG SING",     {VXT_CYBG,   SING_ADV_PHON, SING_LANG_EN, 84, 68,  2, 20, 16}, { 2, 76, 116, 20}, 28, 0, FX(4, 10,  6, 16), PAT(3)},
    {"GREGORIAN TEXT",  {VXT_BASS,   SING_ADV_WORD, SING_LANG_ES, 48, 56,  0, 10, 56}, {12, 94, 122, 34}, 16, 0, FX(0, 16, 10, 28), PAT(5)},
    {"ANGEL SING",      {VXT_CHLD,   SING_ADV_AUTO, SING_LANG_EN, 58, 66,  2,  0, 68}, {10, 92, 122, 36}, 18, 0, FX(0, 18, 10, 28), PAT(5)},
    {"WHISPER SING",    {VXT_SOPR,   SING_ADV_AUTO, SING_LANG_ES, 68, 64, 62,  0, 38}, {10, 92, 116, 36}, 16, 0, FX(0, 14, 10, 24), PAT(5)},
    {"SPANISH BARITONE",{VXT_BARITN, SING_ADV_WORD, SING_LANG_ES, 60, 62,  0,  6, 32}, { 6, 88, 120, 26}, 20, 0, FX(0, 10,  6, 18), PAT(5)},
    {"CONTRALTO",       {VXT_CONTRL, SING_ADV_AUTO, SING_LANG_ES, 58, 64,  0,  4, 46}, {10, 90, 120, 30}, 18, 0, FX(0, 12,  6, 20), PAT(5)},
    {"GREGORIAN MONK",  {VXT_BARITN, SING_ADV_WORD, SING_LANG_ES, 46, 56,  0, 10, 60}, {16, 94, 122, 36}, 14, 0, FX(0, 16, 10, 28), PAT(5)},
    {"SPECTRAL TEXT",   {VXT_SPECTR, SING_ADV_AUTO, SING_LANG_EN, 56, 66, 18,  0, 62}, {16, 94, 118, 38}, 16, 0, FX(0, 18, 12, 26), PAT(5)},
    {"GORILLA SING",    {VXT_MONSTR, SING_ADV_WORD, SING_LANG_EN, 66, 54, 12, 68, 12}, { 4, 82, 116, 24}, 24, 1, FX(4,  8,  6, 18), PAT(8)},
    {"ALIEN MESSAGE",   {VXT_MONSTR, SING_ADV_PHON, SING_LANG_EN, 84, 86, 12, 40, 44}, { 4, 84, 116, 28}, 28, 0, FX(4, 14, 12, 24), PAT(3)},
    {"PHRASE HELLO WORLD",{VXT_ALTO,  SING_ADV_AUTO, SING_LANG_EN, 58, 64,  0,  0,  6}, { 4, 90, 124, 16}, 18, 0, FX(0,  0,  0,  6), PAT(5)},
    {"PHRASE CLEAR MUSIC",{VXT_TENR,  SING_ADV_AUTO, SING_LANG_EN, 56, 64,  0,  0,  6}, { 4, 90, 124, 16}, 18, 0, FX(0,  0,  0,  6), PAT(5)},
    {"PHRASE FUTURE",    {VXT_SOPR,   SING_ADV_AUTO, SING_LANG_EN, 54, 64,  0,  0,  8}, { 6, 90, 124, 18}, 18, 0, FX(0,  0,  0,  8), PAT(5)},
    {"PHRASE COUNT 1-5", {VXT_BARITN, SING_ADV_AUTO, SING_LANG_EN, 52, 62,  0,  0,  4}, { 4, 90, 124, 14}, 18, 0, FX(0,  0,  0,  4), PAT(5)},
    {"PHRASE OPEN SKY",  {VXT_CONTRL, SING_ADV_AUTO, SING_LANG_EN, 54, 64,  0,  0,  8}, { 6, 90, 124, 18}, 18, 0, FX(0,  0,  0,  8), PAT(5)},
    {"PHRASE HOLA MUNDO",{VXT_TENR,   SING_ADV_AUTO, SING_LANG_ES, 58, 64,  0,  0,  6}, { 4, 90, 124, 16}, 18, 0, FX(0,  0,  0,  6), PAT(5)},
    {"PHRASE CANTA LUZ", {VXT_SOPR,   SING_ADV_AUTO, SING_LANG_ES, 56, 64,  0,  0,  8}, { 6, 90, 124, 18}, 18, 0, FX(0,  0,  0,  8), PAT(5)},
    {"PHRASE TIERRA",    {VXT_BARITN, SING_ADV_AUTO, SING_LANG_ES, 50, 62,  0,  0,  6}, { 6, 92, 124, 18}, 18, 0, FX(0,  0,  0,  6), PAT(5)},
    {"PRODUCER TAG",     {VXT_ALTO,   SING_ADV_WORD, SING_LANG_EN, 72, 68,  0,  4, 18}, { 2, 86, 120, 22}, 22, 0, FX(4, 12, 26, 24), PAT(5)},
    {"HYPE CHANT",       {VXT_TENR,   SING_ADV_AUTO, SING_LANG_EN, 64, 62,  0,  0, 16}, { 2, 92, 124, 16}, 22, 0, FX(0,  4,  0,  6), PAT(5)},
    {"RAP CHOP VOX",     {VXT_BARITN, SING_ADV_SYLL, SING_LANG_EN, 84, 62,  0,  0,  8}, { 2, 90, 124, 12}, 20, 0, FX(0,  2,  0,  4), PAT(5)},
};

static const engine_t ENG_VOXSING = {
    .name = "LYRIC-VOX",
    .page_title = {"LYRIC", "LYRIC-VOX"},
    .edit = {
        {"TRACT", F_ENUM, 0, VXT_N - 1,      VXT_ALTO,      N_VXP_TRACT, 0},
        {"MODE",  F_ENUM, 0, SING_ADV_N - 1, SING_ADV_SYLL, N_SING_ADV,  0},
        {"LANG",  F_ENUM, 0, SING_LANG_N - 1,SING_LANG_ES,  N_SING_LANG, 0},
        {"SPEED", F_PCT,  0, 127, 64, 0, 0},
        {"FSHFT", F_PCT,  0, 127, 64, 0, 0},
        {"BREAT", F_PCT,  0, 127,  8, 0, 0},
        {"GROWL", F_PCT,  0, 127,  0, 0, 0},
        {"CHOIR", F_PCT,  0, 127, 24, 0, 0},
    },
    .presets = VOXSING_PRESETS,
    .npresets = NELEM(VOXSING_PRESETS),
    .knob = {P_E1, P_E2, P_E3, P_E4},
    .poly = UL_SING_POLY,
    .keep = 0,
    .note_on = sing_note_on,
    .render = sing_render,
    .mem = 0u,
};

#endif /* UNLEASHED_ENG_VOXSING_C */
