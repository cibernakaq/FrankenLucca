/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Portions adapted from KARMA (Ariel Muchnik, GPL-3.0-only).
 * Wraps Emilie Gillet's Mutable Instruments Elements (MIT):
 *   - 0 BOUNC: bouncing particles strike exciter on modal bank (strike_dsp.c)
 *   - 1 PICK : plectrum strike exciter with GAP & string muting (strike_dsp.c)
 *   - 2 BOW  : banded waveguide bow friction exciter at full 44.1 kHz (bow_dsp.c)
 *   - 3 BLOW : breath + reed tube + diffuser at full 44.1 kHz (bow_dsp.c)
 *   - 4 OMIN : official Elements Ominous Voice C++ via mi_elx_*
 * Unlocked in Felucca Unleashed to 8 polyphonic voices on ALL 5 models (vs 1 voice in KARMA)! */
#include "mi_synth.h"
#include "strike_dsp.c"
#include "bow_dsp.c"
#include "elem_modal_dsp.c"

enum { MIE_BOUNC, MIE_PICK, MIE_BOW, MIE_BLOW, MIE_OMIN, MIE_COUNT };

static const char *const N_MIE_MODEL[MIE_COUNT] = {"BOUNC", "PICK", "BOW", "BLOW", "OMIN"};
static const int32_t MIE_GAIN[4] = {56000, 56000, 18000, 42000};

#define MIE_POLY 8u
#define MIE_OMIN_STRIDE 8192u

typedef struct {
    uint8_t model;
    uint8_t fade_rem;
    uint8_t last_note;
    int32_t last_y;
    int32_t fade_y;
    em_modal_t m;
    union {
        em_bow_t bow;
        em_blow_t blow;
    } ex;
} mie_slot_t;

static struct {
    mie_slot_t slot[NPART][MIE_POLY];
    uint8_t omin_mem[NPART][MIE_POLY][MIE_OMIN_STRIDE] __attribute__((aligned(8)));
    uint8_t omin_ready[NPART][MIE_POLY];
    int16_t omin_dl[NPART][MIE_POLY][32];
    uint8_t omin_wp[NPART][MIE_POLY];
    uint32_t omin_ph[NPART][MIE_POLY];
    int32_t omin_ap[NPART][MIE_POLY];
    uint32_t rng;
} mie;

static inline uint32_t mie_model(const track_t *t)
{
    return (uint32_t)clamp(t->p[P_E0], 0, (int32_t)MIE_COUNT - 1);
}

static uint32_t mie_rand(void)
{
    mie.rng = (mie.rng ? mie.rng : 0x51A7BEEFu) * 1664525u + 1013904223u;
    return mie.rng | 1u;
}

static void mie_reset_slot(mie_slot_t *S, uint32_t md)
{
    uint32_t seed = mie_rand();
    memset(S, 0, sizeof(*S));
    S->model = (uint8_t)md;
    S->m.rng = seed;
    S->m.bn.rng = seed;
    if (md == MIE_BOW)
        S->ex.bow.fl.rng = seed;
    else if (md == MIE_BLOW)
        S->ex.blow.rng = seed;
}

static void *mie_omin_slot(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk), vi = (uint32_t)(v - t->v);
    if (p >= NPART || vi >= MIE_POLY || mi_elx_size() > MIE_OMIN_STRIDE)
        return 0;
    if (!mie.omin_ready[p][vi]) {
        memset(mie.omin_mem[p][vi], 0, MIE_OMIN_STRIDE);
        mi_elx_init(mie.omin_mem[p][vi]);
        mie.omin_ready[p][vi] = 1;
    }
    return mie.omin_mem[p][vi];
}

static void mie_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk), vi = (uint32_t)(v - t->v), md = mie_model(t);
    if (p >= NPART || vi >= MIE_POLY)
        return;
    if (md == MIE_OMIN) {
        (void)mie_omin_slot(t, v);
        if (!v->env && !v->env_out) {
            memset(mie.omin_dl[p][vi], 0, sizeof(mie.omin_dl[p][vi]));
            mie.omin_wp[p][vi] = 0u;
            mie.omin_ap[p][vi] = 0;
            mie.omin_ph[p][vi] = vi * 0x40000000u;
        }
        return;
    }
    {
        mie_slot_t *S = &mie.slot[p][vi];
        if ((!v->env && !v->env_out) || S->model != md || (md == MIE_BOW && S->last_note != v->note)) {
            int32_t py = S->last_y;
            mie_reset_slot(S, md);
            if (py != 0) {
                S->fade_y = py;
                S->fade_rem = 48u;
            }
        }
        S->last_note = v->note;
        if (md == MIE_BOUNC || md == MIE_PICK)
            S->m.trig = 1;
    }
}

static void mie_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t pi = (uint32_t)(t - trk), vi = (uint32_t)(v - t->v), md = mie_model(t), i;
    if (pi >= NPART || vi >= MIE_POLY)
        return;
    if (n > CTL)
        n = CTL;

    static const int32_t MIE_POLY_Q15[9] = {
        32768, 32768, 25200, 20800, 17800, 15800, 14200, 13000, 12000
    };
    uint32_t n_act = 0u, k_v;
    int32_t poly_q15;
    for (k_v = 0u; k_v < MIE_POLY; k_v++) {
        if (t->v[k_v].gate || t->v[k_v].env || t->v[k_v].env_out)
            n_act++;
    }
    poly_q15 = MIE_POLY_Q15[n_act <= 8u ? n_act : 8u];

    if (md == MIE_OMIN) {
        void *o = mie_omin_slot(t, v);
        mi_elx_params_t q;
        uint32_t done = 0;
        int32_t *vside = ul_voice_side_ptr();
        int16_t *dl = mie.omin_dl[pi][vi];
        uint8_t wp = mie.omin_wp[pi][vi];
        uint32_t sph = mie.omin_ph[pi][vi];
        int32_t ap = mie.omin_ap[pi][vi];
        int32_t sp_q15, sp_inc, tap;
        if (!o)
            return;
        q.note = (float)m->pitch16 * (1.0f / 16.0f);
        q.strength = (float)v->vel * (1.0f / 127.0f);
        q.ratio = (float)clamp(p[P_E1], 0, 127) * (1.0f / 127.0f);
        q.fm = (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f);
        q.feedback = (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f);
        q.detune = (float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f);
        q.brightness = (float)clamp((p[P_E5] << 8) + m->cutoff, 0, 127 << 8) * (1.0f / (127 << 8));
        q.shape = (float)clamp((p[P_E6] << 8) + m->shape - (64 << 8), 0, 127 << 8) * (1.0f / (127 << 8));
        q.space = (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f);
        sp_q15 = 7200 + (clamp(p[P_E7], 0, 127) * 22000) / 127;
        sp_inc = 38000 + clamp(p[P_E7], 0, 127) * 900;
        tap = 11 + ((clamp(p[P_E7], 0, 127) * 14) / 127);
        while (done < n) {
            float b[MI_ELX_MAX_BLOCK];
            uint32_t k = n - done < MI_ELX_MAX_BLOCK ? n - done : MI_ELX_MAX_BLOCK;
            mi_elx_render(o, &q, v->gate, b, k);
            for (i = 0; i < k; i++) {
                float f = b[i] * 32767.0f;
                int32_t x = f > 32767.0f ? 32767 : (f < -32767.0f ? -32767 : (int32_t)f);
                x = (x * poly_q15) >> 15;
                int32_t d, ap_o, pan, sx;
                sph += (uint32_t)sp_inc;
                dl[wp & 31u] = (int16_t)x;
                d = (int32_t)dl[(wp - (uint8_t)tap) & 31u];
                wp++;
                ap_o = ((d * -14000) >> 15) + ap;
                ap = d + ((ap_o * 14000) >> 15);
                pan = (vi & 1u) ? -sine_i(sph) : sine_i(sph);
                sx = mulq15(((ap_o * 3) >> 2) + (mulq15(x, pan) >> 1), sp_q15);
                out[done + i] += voice_amp(x, m, done + i);
                vside[done + i] = voice_amp(sx, m, done + i);
            }
            done += k;
        }
        mie.omin_wp[pi][vi] = wp;
        mie.omin_ph[pi][vi] = sph;
        mie.omin_ap[pi][vi] = ap;
        ul_voice_side_commit();
        return;
    }

    {
        mie_slot_t *S = &mie.slot[pi][vi];
        em_modal_blk_t B;
        int32_t y[CTL], ax[CTL];
        int32_t strc = clamp(p[P_E1], 0, 127) * 516;
        int32_t brit = clamp(p[P_E2] * 516 + m->cutoff * 2, 0, 65536);
        int32_t damp = clamp(p[P_E3], 0, 127) * 516;
        int32_t pos = clamp(p[P_E4], 0, 127);
        int32_t acc = clamp(p[P_E5] * v->vel * 4, 0, 65536);
        int32_t exc = clamp(p[P_E7], 0, 127) * 258;
        int32_t g = MIE_GAIN[md];
        if (S->model != md)
            mie_reset_slot(S, md);
        /* v5.39: High-register energy balance for BOUNC/PICK (compensates 1/cut exciter + EM_HR_TOP mode drop above C4) */
        if ((md == MIE_BOUNC || md == MIE_PICK) && m->inc > 25479194u) {
            uint32_t r16 = (uint32_t)(((uint64_t)m->inc << 16) / 25479194u);
            uint32_t c16 = em_isqrt64((uint64_t)r16 << 16);
            if (c16 < 65536u) c16 = 65536u;
            if (c16 > 147456u) c16 = 147456u;
            g = (int32_t)(((int64_t)g * c16) >> 16);
        }

        if (md == MIE_BOUNC || md == MIE_PICK) {
            S->m.gen = md == MIE_BOUNC ? EM_GEN_BOUNCE : EM_GEN_PICK;
            S->m.gate = v->gate;
            S->m.par = clamp(p[P_E6], 0, 127) * 516;
            em_modal_block(&B, &S->m, m->inc, strc, brit,
                           clamp(damp - (md == MIE_PICK ? S->m.pk.damp >> 3 : 0), 0, 65536),
                           acc, pos * 129, 0, 0);
            em_modal_run(&B, &S->m, y, ax, n);
        } else if (md == MIE_BOW) {
            int32_t lv = 16384 + clamp(p[P_E6], 0, 127) * 387;
            int32_t bv = em_m(m->envq15 * 2, lv, 16);
            S->m.gen = EM_GEN_BOW;
            em_modal_block(&B, &S->m, m->inc, strc, brit,
                           clamp(damp - em_m(em_m(65536 - bv, lv, 16), 4096, 16), 0, 65536),
                           acc, pos * 129, 0, 0);
            em_bow_run(&B, &S->m, &S->ex.bow, bv,
                       em_m(clamp(p[P_E7], 0, 127) * 516, 26214 + em_m(brit, 39322, 16), 16),
                       acc, y, ax, n, 0);
            exc = 0;
        } else { /* MIE_BLOW */
            S->m.gen = EM_GEN_BLOW;
            em_modal_block(&B, &S->m, m->inc, strc, brit, damp, acc, pos * 129, 0, 0);
            em_blow_run(&B, &S->m, &S->ex.blow, m->inc, 16384 + clamp(p[P_E6], 0, 127) * 387,
                        clamp(p[P_E7], 0, 127) * 516, damp, m->envq15 * 2, acc, y, ax, n, 0);
            exc = 0;
        }
        for (i = 0; i < n; i++) {
            int32_t s = em_m(y[i] + em_m(ax[i], exc, 15), g, 20);
            int32_t a = s < 0 ? -s : s;
            if (a > 24000) {
                a = 24000 + (softclip(clamp(a - 24000, 0, 1 << 20) * 2) >> 1);
                s = s < 0 ? -a : a;
            }
            s = (s * poly_q15) >> 15;
            if (S->fade_rem > 0u) {
                int32_t fw = (int32_t)S->fade_rem;
                s = (s * (48 - fw) + S->fade_y * fw) / 48;
                S->fade_rem--;
            }
            S->last_y = s;
            out[i] += voice_amp(s, m, i);
        }
    }
}

static const param_desc_t *mie_desc(const track_t *t, uint32_t k)
{
    static const param_desc_t OMIN_D[7] = {
        {"RATO", F_PCT, 0, 127, 64, 0, 0}, {"FM",   F_PCT, 0, 127, 64, 0, 0},
        {"FDBK", F_PCT, 0, 127, 40, 0, 0}, {"DTUN", F_PCT, 0, 127, 30, 0, 0},
        {"BRIT", F_PCT, 0, 127, 64, 0, 0}, {"SHAP", F_PCT, 0, 127, 40, 0, 0},
        {"SPAC", F_PCT, 0, 127, 50, 0, 0},
    };
    static const param_desc_t D_LAST = {"LAST", F_PCT, 0, 127, 70, 0, 0};
    static const param_desc_t D_GAP  = {"GAP",  F_PCT, 0, 127, 50, 0, 0};
    static const param_desc_t D_BLOW = {"BLOW", F_PCT, 0, 127, 96, 0, 0};
    static const param_desc_t D_TONE = {"TONE", F_PCT, 0, 127, 80, 0, 0};
    uint32_t md = mie_model(t);
    if (md == MIE_OMIN)
        return k >= 1u && k <= 7u ? &OMIN_D[k - 1u] : 0;
    if (k == 6u) {
        if (md == MIE_BOUNC) return &D_LAST;
        if (md == MIE_PICK)  return &D_GAP;
        if (md == MIE_BLOW)  return &D_BLOW;
    }
    if (k == 7u && (md == MIE_BOW || md == MIE_BLOW))
        return &D_TONE;
    return 0;
}

static const preset_t MIE_PRESETS[] = {
    /* BOUNC / PICK / BOW / BLOW / OMIN (16 curated presets) */
    {"BOUNCE BAR",  {0,  68, 74, 102, 24,  84,  88,  4}, { 0, 100, 127, 68}, 0, 0, FX(0,  0, 14, 34), PAT(3)},
    {"MARBLES",     {0,  98, 98,  54, 10, 110,  44, 36}, { 0, 100, 127, 42}, 0, 0, FX(0,  0, 20, 30), PAT(7)},
    {"RATTLE BELL", {0,  70, 90, 110, 12,  92, 110,  8}, { 0, 100, 127, 92}, 0, 0, FX(0, 10, 24, 56), PAT(7)},
    {"PICKED BAR",  {1, 116, 72,  82, 24, 100,  50, 20}, { 0, 100, 127, 56}, 0, 0, FX(0,  0, 16, 32), PAT(3)},
    {"PICK CHIME",  {1,  70, 104,112, 10, 100,  90, 10}, { 0, 100, 127, 92}, 0, 0, FX(0, 12, 26, 60), PAT(3)},
    {"KALIMBA PLUCK",  {1,  34, 86,  78, 18,  96,  36, 18}, { 0, 100, 127, 48}, 0, 0, FX(0,  8, 18, 36), PAT(3)},
    {"BOW STRING",  {2,  34, 62, 100, 12,  82, 100, 80}, {24,  90, 127, 70}, 0, 0, FX(0, 16, 12, 50), PAT(5)},
    {"BOW GLASS",   {2,  98, 82, 118,  8,  64, 110, 90}, {36,  90, 127, 96}, 0, 0, FX(0, 24, 20, 72), PAT(5)},
    {"BOW CELLO",   {2,  34, 48,  96, 16, 110, 100, 72}, {12,  90, 127, 52}, 0, 0, FX(0, 10,  8, 38), PAT(4)},
    {"BLOW FLUTE",  {3,  34, 72,  96, 20,  86, 108, 72}, {16,  90, 127, 54}, 0, 0, FX(0, 12, 20, 48), PAT(4)},
    {"REED PIPE",   {3,  36, 84,  88, 14,  96, 118, 88}, { 8,  90, 127, 46}, 0, 0, FX(0,  8, 16, 36), PAT(6)},
    {"BREATH BELL", {3,  76, 92, 112, 10,  80,  78, 96}, {24,  90, 127, 84}, 0, 0, FX(0, 20, 26, 64), PAT(5)},
    {"OMINOUS PAD", {4,  64, 52,  36, 36,  72,  26, 64}, {36,  90, 127, 82}, 0, 0, FX(0, 24, 22, 62), PAT(5)},
    {"OMEN BELL",   {4,  84, 86,  42, 22,  90,  68, 76}, { 2,  84,  92, 74}, 0, 0, FX(0, 16, 28, 56), PAT(7)},
    {"DARK DRONE",  {4,  38, 72,  68, 48,  48,  18, 84}, {48,  90, 127, 92}, 0, 0, FX(4, 28, 26, 68), PAT(4)},
    {"FM SPECTRE",  {4,  96, 98,  56, 40,  82,  46, 92}, {18,  86, 116, 78}, 0, 0, FX(0, 22, 24, 60), PAT(5)},
    {"ELEMENTS BOW WARP",   {2,  82, 74,  64, 52,  96,  24, 76}, {22,  88, 118, 62}, 0, 0, FX(0, 28, 30, 64), PAT(4)},
    {"ELEMENTS CLOUD MIST",   {4,  68, 86,  72, 36,  72,  32, 84}, {36,  94, 122, 80}, 0, 0, FX(0, 34, 32, 72), PAT(5)},
    /* World Musical Traditions Pack (struck / bowed / plucked) */
    {"SITAR JAW",   {1,  56, 78,  84, 18, 108,  14, 92}, {0,  90, 127, 74}, 0, 0, FX(0, 24, 24, 62), PAT(5)},
    {"SAROD PLUCK",   {1,  40, 62,  80, 32, 112,  18, 98}, {0,  88, 127, 66}, 0, 0, FX(0, 20, 20, 56), PAT(4)},
    {"OUD LUTE",    {1,  46, 66,  82, 42, 110,  22, 96}, {0,  88, 127, 68}, 0, 0, FX(0, 22, 22, 58), PAT(4)},
    {"BAGLAMA",     {1,  52, 76,  90, 20, 118,  18, 96}, {0,  90, 127, 72}, 0, 0, FX(0, 18, 22, 54), PAT(5)},
    {"KORA HARP",   {1,  52, 74,  88, 38, 108,  22, 94}, {0,  90, 127, 70}, 0, 0, FX(0, 24, 26, 62), PAT(4)},
    {"BALAFON",     {0,  48, 72,  78, 48, 116,  32,102}, {0,  86, 127, 62}, 0, 0, FX(0, 20, 22, 54), PAT(2)},
    {"GUZHENG",     {1,  48, 74,  94, 20, 120,  20, 98}, {0,  94, 127, 78}, 0, 0, FX(0, 26, 28, 64), PAT(4)},
    {"GAMELAN",     {0,  86, 78,  94, 44, 108,  26, 94}, {0,  96, 127, 82}, 0, 0, FX(0, 30, 34, 70), PAT(4)},
    /* MiniFreak-Inspired Physical & Modal Hybrid Presets (26..33) */
    {"GLASS MALLET",  {0,  64, 96, 104, 16, 108,  84, 24}, {0,  88,  96, 74}, 0, 0, FX(0, 14, 24, 48), PAT(6)},
    {"METALLIC WIRE", {1,  94, 92,  86, 28,  96,  64, 18}, {0,  86,  92, 68}, 0, 0, FX(0, 16, 22, 46), PAT(3)},
    {"BOWED CELLO FX",{2,  42, 68, 106, 18,  88, 112, 74}, {18, 90, 122, 72}, 0, 0, FX(0, 22, 20, 56), PAT(5)},
    {"CYBER FLUTE",   {3,  56, 84,  92, 24,  76, 114, 92}, {10, 86, 116, 52}, 0, 0, FX(0, 14, 22, 46), PAT(4)},
    {"OMINOUS SUB",   {4,  28, 44,  38, 42,  64,  22, 54}, {12, 82, 114, 48}, 0, 1, FX(8, 16, 14, 34), PAT(2)},
    {"PLUCKED STEEL", {1,  52, 90,  96, 14, 112,  76, 16}, {0,  84,  88, 58}, 0, 0, FX(0, 12, 20, 40), PAT(3)},
    {"BREATH CHORD",  {3,  48, 78, 108, 12,  72,  94, 88}, {28, 92, 122, 80}, 0, 0, FX(0, 28, 26, 62), PAT(5)},
    {"MODAL RESO PAD",{2,  76, 72, 114, 22,  68, 102, 82}, {34, 94, 124, 86}, 0, 0, FX(0, 32, 28, 68), PAT(5)},
    /* Lote 3 World Musical Traditions Pack (34..38: Andean / Japanese / Persian / West African) */
    {"ANDEAN QUENA",   {3, 32, 76,  98, 22,  92, 110, 78}, {14, 88, 122, 58}, 0, 0, FX(0, 14, 24, 56), PAT(4)},
    {"SHAKUHACHI AIR", {3, 38, 76,  96, 34, 114, 120, 84}, {20, 92, 124, 68}, 0, 0, FX(0, 16, 28, 66), PAT(4)},
    {"MIDDLE EAST NEY",{3, 36, 82,  94, 16,  94, 114, 84}, {16, 90, 120, 60}, 0, 0, FX(0, 18, 26, 62), PAT(4)},
    {"SANTOOR HAMMER", {0, 44, 94,  92, 22, 108,  28, 26}, { 0, 92, 127, 74}, 0, 0, FX(0, 22, 26, 58), PAT(3)},
    {"TALKING DRUM",   {0, 56, 68,  84, 42, 124,  54, 48}, { 0, 84, 112, 48}, 0, 1, FX(4,  0, 16, 36), PAT(2)},
    /* Lote 3 Physical & Ominous Hybrid Expansion (39..51) */
    {"STEEL BOUNCE",   {0, 88, 92, 104, 14, 106,  64, 22}, { 0, 92, 127, 78}, 0, 0, FX(0, 16, 26, 54), PAT(7)},
    {"PLASTIC MARIMBA",{0, 42, 68,  68, 36, 112,  32, 16}, { 0, 80, 127, 46}, 0, 0, FX(0, 10, 18, 36), PAT(3)},
    {"CRYSTAL PICK",   {1, 78, 98, 108, 12, 104,  72, 14}, { 0, 92, 127, 82}, 0, 0, FX(0, 22, 28, 62), PAT(3)},
    {"MUTE FUNK PICK", {1, 36, 84,  68, 26, 122,  32, 36}, { 0, 78, 112, 36}, 0, 0, FX(6, 12, 16, 24), PAT(6)},
    {"BOWED VIOLIN",   {2, 34, 76, 102, 14,  96, 104, 84}, {20, 90, 127, 64}, 0, 0, FX(0, 22, 18, 54), PAT(5)},
    {"BOWED BRONZE",   {2, 92, 78, 114, 20, 112, 110, 84}, {26, 94, 127, 88}, 0, 0, FX(0, 26, 24, 68), PAT(5)},
    {"BOWED SUB DRONE",{2, 30, 46,  98, 38, 104,  98, 56}, {24, 88, 127, 68}, 0, 1, FX(6, 14, 14, 42), PAT(2)},
    {"STEAM ORGAN",    {3, 46, 78, 104, 28,  90,  96, 82}, {12, 88, 124, 52}, 0, 0, FX(0, 24, 20, 50), PAT(5)},
    {"GLITCH RAIN BAR",{0,104, 88,  98, 18,  84, 104, 24}, { 0, 94, 127, 86}, 0, 0, FX(0, 18, 32, 66), PAT(7)},
    {"OMINOUS CHORUS", {4, 52, 64,  44, 56,  78,  54, 78}, {30, 92, 124, 80}, 0, 0, FX(0, 32, 24, 66), PAT(5)},
    {"OMINOUS KEYBELL",{4, 76, 88,  48, 28,  96,  52, 72}, { 0, 86, 108, 66}, 0, 0, FX(0, 20, 26, 54), PAT(3)},
    {"OMINOUS REZ LD", {4, 44, 88,  62, 32,  92,  68, 52}, { 2, 78, 112, 42}, 0, 1, FX(8, 18, 22, 38), PAT(1)},
    {"OMINOUS HORIZON",{4, 60, 72,  58, 64,  66,  74, 96}, {44, 96, 127, 92}, 0, 0, FX(0, 34, 30, 74), PAT(5)},
};

static const engine_t ENG_ELEM_MI = {
    .name = "ELEM",
    .page_title = {"BODY", "EXCT"},
    .edit = {
        {"MODL", F_ENUM, 0, MIE_COUNT - 1, 0, N_MIE_MODEL, 0},
        {"STRC", F_PCT,  0, 127,  64, 0, 0},
        {"BRIT", F_PCT,  0, 127,  78, 0, 0},
        {"DAMP", F_PCT,  0, 127,  82, 0, 0},
        {"POS",  F_PCT,  0, 127,  20, 0, 0},
        {"ACC",  F_PCT,  0, 127,  90, 0, 0},
        {"BOW",  F_PCT,  0, 127, 100, 0, 0},
        {"EXC",  F_PCT,  0, 127,  16, 0, 0},
    },
    .presets = MIE_PRESETS,
    .npresets = NELEM(MIE_PRESETS),
    .note_on = mie_note_on,
    .render = mie_render,
    .knob = {P_E1, P_E2, P_E3, P_E4},
    .poly = MIE_POLY,
    .desc = mie_desc,
};
