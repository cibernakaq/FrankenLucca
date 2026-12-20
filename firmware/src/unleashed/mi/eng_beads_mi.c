/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Engine #39 BEADS: Mutable Instruments Beads Hidden Wavetable Granular Synth (MIT, Emilie Gillet)
 * - 12 authentic wavetable banks (B1..B12) from beads/resources.cc
 * - Continuous WavetableVoice + stereo WavetableGranularPlayer cloud per voice
 * - 4 authentic bit-depth qualities (4BIT, 16+6, 7BIT, 16BT)
 * - 8-voice polyphony per part (vs. monophonic on Eurorack)
 * - Per-voice post-SVF (CC74 cutoff) + built-in Beads stereo Reverb via engine_t.post() */
#include "mi_fx.h"

static const char *const N_BDS_BANK[12] = {
    "B01", "B02", "B03", "B04", "B05", "B06",
    "B07", "B08", "B09", "B10", "B11", "B12"
};

static const char *const N_BDS_QUAL[4] = {
    "4BIT", "16+6", "7BIT", "16BT"
};

#define BSV_POLY 8u

static struct {
    uint8_t mem[NPART][BSV_POLY][MI_BSV_STRIDE] __attribute__((aligned(8)));
    uint8_t ready[NPART][BSV_POLY];
} bsv;

static void *bsv_slot(uint32_t p, uint32_t vi)
{
    if (p >= NPART || vi >= BSV_POLY)
        return 0;
    if (!bsv.ready[p][vi]) {
        memset(bsv.mem[p][vi], 0, MI_BSV_STRIDE);
        mi_bsv_init(bsv.mem[p][vi]);
        bsv.ready[p][vi] = 1;
    }
    return bsv.mem[p][vi];
}

static void bsv_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk), vi = (uint32_t)(v - t->v);
    if (p < NPART && vi < BSV_POLY)
        (void)bsv_slot(p, vi);
    v->s[0] = 0; /* SVF ic1 (mono) */
    v->s[1] = 0; /* SVF ic2 (mono) */
    v->s[2] = 0; /* SVF ic1 (side) */
    v->s[3] = 0; /* SVF ic2 (side) */
}

static void bsv_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t pi = (uint32_t)(t - trk), vi = (uint32_t)(v - t->v), i;
    const int16_t *p = t->p;
    void *inst;
    float fl[CTL], fr[CTL];
    float note_midi, wave_pos, g_size, g_shape, g_dens, g_wet;
    int32_t bank = clamp(p[P_E0], 0, 11);
    int32_t qual = clamp(p[P_E5], 0, 3);
    int32_t cut_q8 = clamp((p[P_E6] << 8) + m->cutoff, 0, 127 << 8);
    int32_t ic1 = v->s[0], ic2 = v->s[1], ic1_s = v->s[2], ic2_s = v->s[3];
    int32_t *vside = ul_voice_side_ptr();
    tsvf_t flt;
    int use_flt = (cut_q8 < (126 << 8));

    if (pi >= NPART || vi >= BSV_POLY)
        return;
    inst = bsv_slot(pi, vi);
    if (!inst)
        return;
    if (n > CTL)
        n = CTL;

    note_midi = (float)clamp(m->pitch16, 12 * 16, 116 * 16) * (1.0f / 16.0f);
    wave_pos = (float)clamp((p[P_E1] << 8) + m->shape - (64 << 8), 0, 127 << 8) * (1.0f / (float)(127 << 8));
    g_wet = (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f);
    g_dens = (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f);
    g_size = 0.08f + (float)clamp(p[P_E4], 0, 127) * (0.84f / 127.0f);
    g_shape = 0.45f;

    mi_bsv_render(inst, bank, qual, note_midi, wave_pos, g_size, g_shape, g_dens, g_wet, 0, fl, fr, n);

    if (use_flt)
        tsvf_coef(&flt, cut_q8, 16);

    for (i = 0; i < n; i++) {
        float mono = (fl[i] + fr[i]) * 0.5f;
        float side = (fr[i] - fl[i]) * 0.5f;
        int32_t x = clamp((int32_t)(mono * 28000.0f), -32767, 32767);
        int32_t sx = clamp((int32_t)(side * 28000.0f), -32767, 32767);
        if (use_flt) {
            x = soft_knee(tsvf_lp(&flt, x >> 1, &ic1, &ic2), 16000) * 2;
            sx = soft_knee(tsvf_lp(&flt, sx >> 1, &ic1_s, &ic2_s), 16000) * 2;
        }
        out[i] += voice_amp(x, m, i);
        vside[i] = voice_amp(sx, m, i);
    }
    ul_voice_side_commit();
    v->s[0] = ic1;
    v->s[1] = ic2;
    v->s[2] = ic1_s;
    v->s[3] = ic2_s;
}

static uint32_t bsv_post(track_t *t, int32_t *out, uint32_t n)
{
    uint32_t pi = (uint32_t)(t - trk), i;
    int32_t rv = clamp(t->p[P_E7], 0, 127), pk = 0;
    float fl[CTL], fr[CTL];
    if (pi >= NPART || rv <= 0)
        return 0u;
    if (n > CTL)
        n = CTL;
    for (i = 0; i < n; i++) {
        float mid = (float)out[i] * (1.0f / 32768.0f);
        float sd  = sk_dpan_on[pi] ? (float)sk_dpan_side[pi][i] * (1.0f / 32768.0f) : 0.0f;
        fl[i] = mid - sd;
        fr[i] = mid + sd;
    }
    mi_bsv_rev_process(pi, (float)rv * (1.0f / 127.0f), fl, fr, n);
    for (i = 0; i < n; i++) {
        float m = (fl[i] + fr[i]) * 0.5f;
        float sd = (fr[i] - fl[i]) * 0.5f;
        int32_t y = clamp((int32_t)(m * 32768.0f), -262144, 262143);
        int32_t ys = clamp((int32_t)(sd * 32768.0f), -262144, 262143);
        int32_t a = y < 0 ? -y : y;
        if (a > pk)
            pk = a;
        out[i] = y;
        sk_dpan_side[pi][i] = ys;
    }
    sk_dpan_on[pi] = 1u;
    return pk > 8 ? 1u : 0u;
}

#if !defined(__PI32V2__)
/* v5.28: Zero-quantization pure float32 stereo render & post paths for #39 BEADS */
static void bsv_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t pi = (uint32_t)(t - trk), vi = (uint32_t)(v - t->v), i;
    const int16_t *p = t->p;
    void *inst;
    float fl[CTL], fr[CTL];
    float note_midi, wave_pos, g_size, g_shape, g_dens, g_wet;
    int32_t bank = clamp(p[P_E0], 0, 11);
    int32_t qual = clamp(p[P_E5], 0, 3);
    int32_t cut_q8 = clamp((p[P_E6] << 8) + m->cutoff, 0, 127 << 8);
    int32_t ic1 = v->s[0], ic2 = v->s[1], ic1_s = v->s[2], ic2_s = v->s[3];
    tsvf_t flt;
    int use_flt = (cut_q8 < (126 << 8));
    float a0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float a1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : a0;
    float da = n ? (a1 - a0) / (float)n : 0.0f;
    if (pi >= NPART || vi >= BSV_POLY || !out_l || !out_r || !n) return;
    inst = bsv_slot(pi, vi);
    if (!inst) return;
    if (n > CTL) n = CTL;
    note_midi = (float)clamp(m->pitch16, 12 * 16, 116 * 16) * (1.0f / 16.0f);
    wave_pos = (float)clamp((p[P_E1] << 8) + m->shape - (64 << 8), 0, 127 << 8) * (1.0f / (float)(127 << 8));
    g_wet = (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f);
    g_dens = (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f);
    g_size = 0.08f + (float)clamp(p[P_E4], 0, 127) * (0.84f / 127.0f);
    g_shape = 0.45f;
    mi_bsv_render(inst, bank, qual, note_midi, wave_pos, g_size, g_shape, g_dens, g_wet, 0, fl, fr, n);
    if (use_flt) tsvf_coef(&flt, cut_q8, 16);
    for (i = 0u; i < n; i++) {
        float mono = (fl[i] + fr[i]) * 0.5f;
        float side = (fr[i] - fl[i]) * 0.5f;
        if (use_flt) {
            int32_t x = clamp((int32_t)(mono * 28000.0f), -32767, 32767);
            int32_t sx = clamp((int32_t)(side * 28000.0f), -32767, 32767);
            mono = (float)(soft_knee(tsvf_lp(&flt, x >> 1, &ic1, &ic2), 16000) * 2) * (1.0f / 32768.0f);
            side = (float)(soft_knee(tsvf_lp(&flt, sx >> 1, &ic1_s, &ic2_s), 16000) * 2) * (1.0f / 32768.0f);
        } else {
            mono *= (28000.0f / 32768.0f);
            side *= (28000.0f / 32768.0f);
        }
        float amp = a0 + da * (float)i;
        out_l[i] += (mono - side) * amp;
        out_r[i] += (mono + side) * amp;
    }
    v->s[0] = ic1; v->s[1] = ic2; v->s[2] = ic1_s; v->s[3] = ic2_s;
}

static uint32_t bsv_post_f32(track_t *t, float *out_m, float *out_s, uint32_t n)
{
    uint32_t pi = (uint32_t)(t - trk), i;
    int32_t rv = clamp(t->p[P_E7], 0, 127);
    float fl[CTL], fr[CTL], pk = 0.0f;
    if (pi >= NPART || rv <= 0 || !out_m || !out_s) return 0u;
    if (n > CTL) n = CTL;
    for (i = 0u; i < n; i++) {
        fl[i] = out_m[i] - out_s[i];
        fr[i] = out_m[i] + out_s[i];
    }
    mi_bsv_rev_process(pi, (float)rv * (1.0f / 127.0f), fl, fr, n);
    for (i = 0u; i < n; i++) {
        float m = (fl[i] + fr[i]) * 0.5f;
        float sd = (fr[i] - fl[i]) * 0.5f;
        float am = m < 0.0f ? -m : m;
        if (am > pk) pk = am;
        out_m[i] = m;
        out_s[i] = sd;
    }
    return pk > (8.0f / 32768.0f) ? 1u : 0u;
}
#endif

static const preset_t BSV_PRESETS[] = {
    /* 16 curated presets spanning all 12 wavetable banks & 4 bit-depth qualities
     * name, {BANK, WAVE, GRAIN, DENS, SIZE, QUAL, CUT, VERB}, {A D S R}, fenv, mono */
    {"GLASS CLOUD",  { 0,  48,  68,  86,  64, 3, 124,  48}, {14, 86, 118, 64}, 0, 0, FX( 0, 22, 18, 36), PAT(5)},
    {"SILK PAD",     { 1,  62,  76,  80,  82, 3, 112,  58}, {36, 92, 122, 80}, 0, 0, FX( 0, 32, 20, 44), PAT(5)},
    {"ORGAN WAVE",   { 2,  36,  24,  72,  48, 3, 118,  28}, { 2, 76, 112, 38}, 0, 0, FX( 0, 24, 16, 26), PAT(1)},
    {"LO-FI 4BIT",   { 3,  54,  62,  92,  44, 0, 108,  36}, { 0, 72,  96, 42}, 0, 0, FX( 6, 12, 22, 32), PAT(6)},
    {"CRYSTAL BELL", { 4,  76,  84,  88,  56, 3, 127,  64}, { 0, 88,  84, 72}, 0, 0, FX( 0, 16, 24, 48), PAT(7)},
    {"7BIT CHIME",   { 5,  44,  70,  84,  52, 2, 122,  52}, { 4, 84, 104, 58}, 0, 0, FX( 0, 20, 20, 40), PAT(3)},
    {"WARM HYBRID",  { 6,  58,  54,  78,  68, 1, 104,  44}, {22, 88, 116, 66}, 0, 0, FX( 0, 28, 18, 38), PAT(4)},
    {"GRANULAR HARP",    { 7,  32,  92,  96,  38, 3, 126,  56}, { 0, 82,  76, 56}, 0, 0, FX( 0, 18, 22, 42), PAT(3)},
    {"VOWEL DRIFT",  { 8,  68,  64,  76,  74, 3, 116,  54}, {30, 90, 120, 74}, 0, 0, FX( 0, 34, 20, 48), PAT(5)},
    {"CHIP GRAIN",   { 9,  82,  48, 104,  30, 0, 127,  24}, { 0, 68,  92, 30}, 0, 0, FX( 4,  8, 18, 24), PAT(6)},
    {"ICE CHOIR",    {10,  72,  86,  82,  86, 3, 120,  68}, {42, 92, 124, 84}, 0, 0, FX( 0, 38, 24, 54), PAT(5)},
    {"DEEP METALLIC",  {11,  64,  74,  90,  60, 2, 114,  50}, { 8, 86, 106, 62}, 0, 0, FX( 2, 20, 22, 44), PAT(7)},
    {"PURE TABLE",   { 2,  52,   0,  64,  50, 3, 127,   0}, { 0, 78, 114, 34}, 0, 0, FX( 0, 16, 12, 20), PAT(1)},
    {"SWARM SHIMMER",  { 4,  88, 112, 100,  72, 1, 124,  72}, {26, 90, 120, 78}, 0, 0, FX( 0, 30, 26, 56), PAT(5)},
    {"PLUCK SEED",   { 7,  40,  58,  94,  34, 3, 116,  34}, { 0, 66,  42, 36}, 0, 0, FX( 0, 14, 18, 30), PAT(2)},
    {"CAVEMAN PAD",  {11,  46,  96,  74,  90, 1,  96,  78}, {46, 94, 124, 88}, 0, 0, FX( 0, 36, 22, 60), PAT(5)},
    {"BEADS MATRIX",    { 6,  52,  76,  86,  64, 3, 112,  68}, {28, 92, 120, 76}, 0, 0, FX( 0, 32, 30, 70), PAT(5)},
    {"BEADS SHIMMER",    { 8,  64,  84,  68,  88, 2, 104,  82}, {34, 96, 122, 84}, 0, 0, FX( 0, 28, 34, 78), PAT(5)},
    /* MiniFreak-Inspired Granular & Texture Presets (18..25) */
    {"GRAIN SHIMMER",  { 4,  92,  96,  94,  76, 3, 124,  74}, {22, 90, 118, 78}, 0, 0, FX( 0, 30, 28, 66), PAT(5)},
    {"LOFI TAPE PAD",  { 6,  44,  68,  78,  84, 1,  94,  58}, {36, 94, 120, 82}, 0, 0, FX( 4, 34, 24, 58), PAT(5)},
    {"BITCRUSH LEAD",  { 9,  76,  42,  96,  36, 0, 118,  28}, { 0, 70, 104, 32}, 0, 1, FX( 8, 10, 20, 24), PAT(4)},
    {"CRYSTAL DRIFT",  { 0,  62,  82,  88,  72, 3, 122,  66}, {26, 92, 118, 76}, 0, 0, FX( 0, 28, 26, 62), PAT(5)},
    {"WARM HYBRID KEY",{ 2,  54,  48,  80,  54, 3, 112,  40}, { 0, 78,  98, 44}, 0, 0, FX( 0, 22, 18, 36), PAT(6)},
    {"VOWEL CLOUD",    { 8,  74,  78,  84,  82, 3, 116,  62}, {30, 92, 122, 80}, 0, 0, FX( 0, 36, 26, 60), PAT(5)},
    {"GLITCH PLUCK",   { 7,  58, 104,  98,  32, 2, 124,  48}, { 0, 76,  46, 48}, 0, 0, FX( 4, 14, 28, 44), PAT(3)},
    {"DEEP AMBIENT",   {11,  38,  92,  76,  96, 1,  90,  84}, {44, 96, 124, 92}, 0, 0, FX( 0, 38, 30, 72), PAT(5)},
    /* Lote 3 Granular Wavetable Expansion (26..43) */
    {"SUPERCLOUD PAD", { 0,  74, 102,  92,  82, 3, 118,  72}, {38, 94, 122, 84}, 0, 0, FX( 0, 34, 28, 66), PAT(5)},
    {"WARM CASSETTE",  { 1,  48,  72,  76,  76, 1,  96,  56}, {32, 92, 120, 78}, 0, 0, FX( 4, 30, 22, 54), PAT(5)},
    {"ORGAN SHIMMER",  { 2,  64,  88,  84,  68, 3, 118,  68}, { 6, 88, 120, 60}, 0, 0, FX( 0, 28, 24, 58), PAT(5)},
    {"DESTROYER 4BIT", { 3,  86,  54,  98,  38, 0, 114,  28}, { 0, 70, 102, 30}, 0, 1, FX(14, 10, 18, 24), PAT(1)},
    {"RAIN DROPLETS",  { 4,  58, 108, 102,  34, 3, 126,  70}, { 0, 88,  98, 68}, 0, 0, FX( 0, 22, 34, 64), PAT(7)},
    {"BELL FRACTURE",  { 5,  78,  94,  90,  48, 2, 124,  62}, { 0, 90,  96, 70}, 0, 0, FX( 0, 20, 28, 56), PAT(7)},
    {"TAPE CHORD KEY", { 6,  42,  62,  78,  60, 1, 108,  44}, { 4, 80,  96, 48}, 0, 0, FX( 2, 26, 20, 40), PAT(3)},
    {"NYLON GRANULES", { 7,  48,  86,  94,  42, 3, 122,  52}, { 0, 88,  96, 56}, 0, 0, FX( 0, 18, 24, 46), PAT(3)},
    {"FORMANT MIST",   { 8,  82,  88,  82,  84, 3, 114,  72}, {34, 94, 122, 82}, 0, 0, FX( 0, 34, 26, 64), PAT(5)},
    {"ARCADE CRUSH",   { 9,  68,  46, 106,  28, 0, 124,  22}, { 0, 68,  88, 26}, 0, 0, FX( 8, 12, 22, 22), PAT(6)},
    {"GLACIER CHOIR",  {10,  54,  96,  80,  92, 3, 112,  80}, {44, 96, 124, 90}, 0, 0, FX( 0, 38, 28, 72), PAT(5)},
    {"METALLIC SWARM", {11,  84,  82,  92,  62, 2, 118,  58}, {12, 88, 110, 66}, 0, 0, FX( 4, 24, 26, 52), PAT(4)},
    {"SUB WAVETABLE",  { 1,  24,  18,  68,  46, 3,  84,  14}, { 0, 66,  98, 24}, 0, 1, FX(10,  0,  8, 12), PAT(2)},
    {"7BIT SUB GRIT",  { 3,  32,  34,  74,  42, 2,  90,  20}, { 0, 68,  94, 26}, 0, 1, FX(12,  6, 10, 16), PAT(2)},
    {"NEBULA DRIFT",   { 0,  88,  98,  86,  88, 1, 106,  76}, {40, 94, 124, 88}, 0, 0, FX( 0, 36, 30, 70), PAT(5)},
    {"MICRO PLUCK",    { 7,  66,  74, 100,  26, 3, 126,  42}, { 0, 86,  92, 46}, 0, 0, FX( 0, 16, 22, 38), PAT(3)},
    {"SHATTERED VOX",  { 8,  52, 106,  96,  40, 2, 120,  64}, { 8, 84,  92, 64}, 0, 0, FX( 4, 22, 32, 58), PAT(7)},
    {"CATHEDRAL CLOUD",{10,  62, 104,  76,  94, 1, 100,  88}, {48, 96, 124, 94}, 0, 0, FX( 0, 40, 32, 78), PAT(5)},
};

static const engine_t ENG_BEADS_MI = {
    .name = "BEADS",
    .page_title = {"WAVE", "GRAIN"},
    .edit = {
        {"BANK", F_ENUM, 0, 11,   0, N_BDS_BANK, 0},
        {"WAVE", F_PCT,  0, 127, 48, 0, 0},
        {"GRN",  F_PCT,  0, 127, 68, 0, 0},
        {"DENS", F_PCT,  0, 127, 86, 0, 0},
        {"SIZE", F_PCT,  0, 127, 64, 0, 0},
        {"QUAL", F_ENUM, 0, 3,    3, N_BDS_QUAL, 0},
        {"CUT",  F_PCT,  0, 127, 124, 0, 0},
        {"VERB", F_PCT,  0, 127, 48, 0, 0},
    },
    .presets = BSV_PRESETS,
    .npresets = NELEM(BSV_PRESETS),
    .note_on = bsv_note_on,
    .render = bsv_render,
    .post = bsv_post,
    .knob = {P_E1, P_E2, P_E6, P_E7},
    .poly = BSV_POLY,
    .keep = 0x03,
};
