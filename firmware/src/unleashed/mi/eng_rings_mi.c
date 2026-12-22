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
    uint8_t last_vi;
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
    st->last_vi = (uint8_t)(v - t->v);
}

static void mir_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t p = (uint32_t)(t - trk);
    (void)out;
    (void)n;
    if (p < NPART && !mir.trk[p].count && (uint8_t)(v - t->v) == mir.trk[p].last_vi)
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
        /* v5.31 light string articulation hook on #37 RINGS */
        ul_sartic_ensure_init(pi);
        {
            uint8_t rt = ul_sartic_effective_tech(pi, (uint32_t)clamp(t->mw, 0, 127), (uint32_t)clamp(t->at, 0, 127));
            float rd = (float)ul_sartic_cfg[pi].depth * (1.0f / 127.0f);
            if (ul_sartic_cfg[pi].pick_override)
                q.position = 0.2f * (float)ul_sartic_cfg[pi].pick_pos * (1.0f / 127.0f) + 0.8f * q.position;
            if (rt == SART_PALM_MUTE) { q.damping *= (1.0f - 0.50f * rd); q.brightness *= (1.0f - 0.45f * rd); }
            else if (rt == SART_FINGERSTYLE) { q.brightness *= (1.0f - 0.25f * rd); }
            else if (rt == SART_TREM_DEAD) { q.damping *= 0.35f; }
            else if (rt == SART_PINCH_HARM) { q.note += 12.0f; q.brightness = q.brightness * 0.5f + 0.5f; }
            else if (rt == SART_NAT_HARM) { q.note += 12.0f; q.damping = q.damping * 0.5f + 0.45f; }
        }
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

#if !defined(__PI32V2__)
/* v5.28: Zero-quantization pure float32 stereo post path for #37 RINGS */
static uint32_t mir_post_f32(track_t *t, float *out_m, float *out_s, uint32_t n)
{
    uint32_t pi = (uint32_t)(t - trk), done = 0u;
    const int16_t *p = t->p;
    mir_trk_t *st;
    void *inst;
    mi_rgx_params_t q;
    int strum = 0;
    float peak = 0.0f, aux_mix, gain, vfs;
    if (pi >= NPART || !out_m || !out_s) return 0u;
    st = &mir.trk[pi];
    if (!st->active && !st->count) return 0u;
    inst = mir_inst(pi);
    if (!inst) return 0u;
    if (n > CTL) n = CTL;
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
        /* v5.31 light string articulation hook on #37 RINGS */
        ul_sartic_ensure_init(pi);
        {
            uint8_t rt = ul_sartic_effective_tech(pi, (uint32_t)clamp(t->mw, 0, 127), (uint32_t)clamp(t->at, 0, 127));
            float rd = (float)ul_sartic_cfg[pi].depth * (1.0f / 127.0f);
            if (ul_sartic_cfg[pi].pick_override)
                q.position = 0.2f * (float)ul_sartic_cfg[pi].pick_pos * (1.0f / 127.0f) + 0.8f * q.position;
            if (rt == SART_PALM_MUTE) { q.damping *= (1.0f - 0.50f * rd); q.brightness *= (1.0f - 0.45f * rd); }
            else if (rt == SART_FINGERSTYLE) { q.brightness *= (1.0f - 0.25f * rd); }
            else if (rt == SART_TREM_DEAD) { q.damping *= 0.35f; }
            else if (rt == SART_PINCH_HARM) { q.note += 12.0f; q.brightness = q.brightness * 0.5f + 0.5f; }
            else if (rt == SART_NAT_HARM) { q.note += 12.0f; q.damping = q.damping * 0.5f + 0.45f; }
        }
    }
    aux_mix = (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f);
    gain = (0.75f + (float)clamp(p[P_E7], 0, 127) * (1.65f / 127.0f)) * (0.45f + 0.55f * q.exc_level) * 1.25f;
    vfs = ((float)VOICE_FS * (1.0f / 32768.0f)) * 1.2f;
    while (done < n) {
        float b[MI_RGX_MAX_BLOCK], ax[MI_RGX_MAX_BLOCK];
        uint32_t k = n - done < MI_RGX_MAX_BLOCK ? n - done : MI_RGX_MAX_BLOCK, i;
        float side_w = 0.45f + 0.55f * aux_mix;
        mi_rgx_render(inst, &q, b, ax, k);
        q.strum = 0;
        for (i = 0u; i < k; i++) {
            float mid = (b[i] + ax[i]) * 0.5f * gain;
            float sid = (ax[i] - b[i]) * 0.5f * gain * side_w;
            float am = mid < 0.0f ? -mid : mid;
            float as = sid < 0.0f ? -sid : sid;
            if (am > peak) peak = am;
            if (as > peak) peak = as;
            out_m[done + i] += mid * vfs;
            out_s[done + i] += sid * vfs;
        }
        done += k;
    }
    if (peak < (24.0f / 32768.0f) && !st->count) {
        if (++st->quiet_blks > 120u) {
            st->active = 0;
            return 0u;
        }
    } else {
        st->quiet_blks = 0;
    }
    return 1u;
}
#endif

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
    /* MiniFreak-Inspired Karplus / Sympathetic / FM Resonator Presets (18..25) */
    {"FREAK KARPLUS",  {2,  46, 88,  82, 24, 2, 62, 96}, {0, 78, 127, 60}, 0, 0, FX(0, 16, 22, 44), PAT(3)},
    {"SYMPATHETIC PAD",{1,  62, 74,  96, 42, 2, 76, 92}, {18, 88, 127, 82}, 0, 0, FX(0, 26, 28, 64), PAT(5)},
    {"MODAL CHIME",    {0,  78, 82,  68, 34, 2, 68, 94}, {0, 82, 127, 68}, 0, 0, FX(0, 18, 24, 52), PAT(7)},
    {"FM RESO LEAD",   {3,  58, 90,  64, 52, 0, 48, 98}, {0, 72, 127, 42}, 0, 1, FX(6, 14, 20, 30), PAT(4)},
    {"STRING CHORD",   {4,  88, 78,  92, 36, 2, 84, 90}, {12, 86, 127, 76}, 0, 0, FX(0, 28, 26, 62), PAT(5)},
    {"SPACE COMB FX",  {5,  96, 86,  98, 68, 2, 94, 88}, {6, 88, 127, 86}, 0, 0, FX(0, 24, 34, 72), PAT(13)},
    {"SUB RESO BASS",  {3,  24, 48,  44, 18, 0, 30,104}, {0, 62, 127, 30}, 0, 1, FX(10, 0,  8, 12), PAT(2)},
    {"CRYSTAL HARP",   {1,  72, 86,  90, 28, 2, 72, 94}, {0, 86, 127, 74}, 0, 0, FX(0, 22, 26, 58), PAT(3)},
    /* Lote 3 World Musical Traditions Pack (27..32: Middle Eastern / West African / Indonesian / Tibetan / Indian) */
    {"QANUN ZITHER",   {1,  48, 86,  82, 26, 2, 72, 98}, { 0, 84, 127, 68}, 0, 0, FX( 0, 18, 24, 54), PAT(3)},
    {"OUD SYMPATHY",   {2,  28, 66,  78, 36, 1, 52,114}, { 0, 82, 127, 62}, 0, 0, FX( 0, 16, 20, 50), PAT(4)},
    {"WEST KORA",      {4,  60, 84,  88, 32, 2, 76,120}, { 0, 86, 127, 70}, 0, 0, FX( 0, 20, 24, 56), PAT(3)},
    {"GONG AGENG",     {0,  96, 68, 108, 46, 0, 88, 96}, { 6, 98, 127, 94}, 0, 0, FX( 0, 24, 28, 72), PAT(5)},
    {"SINGING BOWL",   {0,  80, 74, 112, 30, 1, 82, 82}, {14, 98, 127, 96}, 0, 0, FX( 0, 26, 24, 74), PAT(5)},
    {"SURYA SITAR",    {1,  84, 82,  88, 54, 2, 76, 64}, { 0, 88, 127, 76}, 0, 0, FX( 0, 22, 26, 60), PAT(4)},
    /* Lote 3 Karplus / Sympathetic / Modal / FM Resonator Expansion (33..47) */
    {"KARPLUS HARPSI", {2,  22, 92,  76, 18, 2, 64, 98}, { 0, 76, 127, 52}, 0, 0, FX( 0, 14, 18, 38), PAT(3)},
    {"KARPLUS NYLON",  {2,  18, 70,  82, 42, 2, 52,122}, { 0, 82, 127, 64}, 0, 0, FX( 0, 14, 20, 44), PAT(3)},
    {"MODAL STEELPAN", {0,  62, 88,  74, 28, 2, 66, 96}, { 0, 78, 127, 58}, 0, 0, FX( 0, 16, 22, 46), PAT(3)},
    {"MODAL WOODBLOCK",{0,  34, 72,  42, 20, 2, 44,106}, { 0, 64, 127, 36}, 0, 0, FX( 4,  0, 16, 28), PAT(2)},
    {"SYMP FIFTH DRONE",{4, 42, 80,  96, 48, 2, 82,116}, {12, 90, 127, 84}, 0, 0, FX( 0, 24, 26, 62), PAT(5)},
    {"SYMP MINOR CLOUD",{4, 78, 84,  98, 38, 2, 86,118}, {16, 92, 127, 86}, 0, 0, FX( 0, 28, 28, 66), PAT(5)},
    {"DISASTER CELLO", {5,  38, 68,  94, 48, 1, 90,112}, {14, 88, 127, 82}, 0, 0, FX( 0, 22, 24, 62), PAT(5)},
    {"RAIN SHIMMER",   {5,  74, 90,  96, 62, 2, 96,118}, { 6, 90, 127, 88}, 0, 0, FX( 0, 26, 32, 70), PAT(7)},
    {"FM CLAVINET",    {3,  48, 84,  58, 36, 2, 54, 98}, { 0, 70, 127, 40}, 0, 0, FX( 6, 12, 16, 26), PAT(6)},
    {"FM SUB GROWL",   {3,  20, 56,  52, 22, 0, 36,110}, { 0, 66, 127, 32}, 0, 1, FX(10,  0,  8, 14), PAT(2)},
    {"FM CRYSTAL KEY", {3,  84, 88,  78, 58, 2, 74, 96}, { 0, 82, 127, 66}, 0, 0, FX( 0, 22, 24, 52), PAT(3)},
    {"GLASS RESONATOR",{0,  70, 90,  88, 22, 2, 76, 78}, { 0, 86, 127, 74}, 0, 0, FX( 0, 20, 26, 58), PAT(7)},
    {"STRUNG CHORD 7", {4,  94, 82,  92, 30, 2, 84,118}, { 4, 86, 127, 76}, 0, 0, FX( 0, 24, 24, 58), PAT(5)},
    {"BENT WIRE LEAD", {2,  88, 92,  80, 68, 0, 72,104}, { 0, 74, 127, 50}, 0, 1, FX( 8, 14, 22, 36), PAT(1)},
    {"VOID STRING REV",{5, 104, 72, 106, 74, 2, 98, 90}, {20, 94, 127, 92}, 0, 0, FX( 0, 28, 34, 76), PAT(5)},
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
