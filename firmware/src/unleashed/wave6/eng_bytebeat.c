/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #80 BYTEBEAT (ENG_BYTEBEAT, ENGI_BYTEBEAT = 80u) — thin Felucca adapter
 * delegating pure C11 expression compiler, VM, and audio synthesis to
 * firmware/src/fl_orig/kernels/bytebeat_kernel.h. */
#ifndef UNLEASHED_ENG_BYTEBEAT_C
#define UNLEASHED_ENG_BYTEBEAT_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "../../fl_orig/kernels/bytebeat_kernel.h"

#ifndef ENGI_BYTEBEAT
#define ENGI_BYTEBEAT 80u
#endif

#define BYTEBEAT_FORMULA_N FL_BB_FORMULA_N
#define BYTEBEAT_DLY_LEN   FL_BB_DLY_LEN
#define N_BYTEBEAT_PRESETS 26u
#define BB_MAX_OPS         FL_BB_MAX_OPS
#define BB_EXPR_CAP        FL_BB_EXPR_CAP

static const char *const N_BYTEBEAT_FORMULA[BYTEBEAT_FORMULA_N] = {
    "42 MELOD", "SIERPNSK", "ATARI BS", "GLITCH T",
    "CHIP LD",  "CYBER IN", "DRONE MX", "FM BITWS",
    "POLY BIT", "ACID BYT", "BELL BIT", "CHOIR GL",
    "PERC LOG", "8BIT HRO", "XOR ORGN", "CHAOS LT",
    "USER EXP"
};

enum { BB_OUT_BYTE = FL_BB_OUT_BYTE, BB_OUT_SBYTE = FL_BB_OUT_SBYTE, BB_OUT_FLOAT = FL_BB_OUT_FLOAT, BB_OUT_N = FL_BB_OUT_N };
enum { BB_CLK_KEY  = FL_BB_CLK_KEY,  BB_CLK_LOCK  = FL_BB_CLK_LOCK,  BB_CLK_11K   = FL_BB_CLK_11K,   BB_CLK_SYNC = FL_BB_CLK_SYNC, BB_CLK_N = FL_BB_CLK_N };

typedef fl_bb_ins_t     bb_ins_t;
typedef fl_bb_user_vm_t bb_user_vm_t;

static bb_user_vm_t      bb_user_vm[2];
static volatile uint32_t bb_user_vm_idx = 0u;
static volatile uint8_t  bb_out_mode = BB_OUT_BYTE;
static volatile uint8_t  bb_clk_mode = BB_CLK_KEY;
static volatile uint8_t  bb_chaos    = 0u;
static uint32_t          bb_last_seed = 42u;

static inline const bb_user_vm_t *bb_vm_read(void)
{
#if defined(__GNUC__) || defined(__clang__)
    uint32_t idx = __atomic_load_n(&bb_user_vm_idx, __ATOMIC_ACQUIRE) & 1u;
#else
    uint32_t idx = bb_user_vm_idx & 1u;
#endif
    return &bb_user_vm[idx];
}

static inline bb_user_vm_t *bb_vm_write_slot(uint32_t *next_idx)
{
#if defined(__GNUC__) || defined(__clang__)
    uint32_t cur = __atomic_load_n(&bb_user_vm_idx, __ATOMIC_ACQUIRE) & 1u;
#else
    uint32_t cur = bb_user_vm_idx & 1u;
#endif
    *next_idx = cur ^ 1u;
    return &bb_user_vm[*next_idx];
}

static inline void bb_vm_publish(uint32_t next_idx)
{
#if defined(__GNUC__) || defined(__clang__)
    __atomic_store_n(&bb_user_vm_idx, next_idx & 1u, __ATOMIC_RELEASE);
#else
    bb_user_vm_idx = next_idx & 1u;
#endif
}

int ul_bytebeat_set_expr(const char *expr)
{
    bb_ins_t out[BB_MAX_OPS];
    uint8_t nout = 0u, has_f = 0u;
    int rc = fl_bb_compile_to(expr, out, &nout, &has_f);
    if (rc != 0) return rc;
    uint32_t next_idx = 0u, slen = 0u;
    bb_user_vm_t *dst = bb_vm_write_slot(&next_idx);
    for (uint32_t k = 0u; k < nout; k++) dst->code[k] = out[k];
    dst->len = nout;
    dst->valid = 1u;
    dst->has_float_ops = has_f;
    while (expr[slen] && slen + 1u < BB_EXPR_CAP) { dst->src[slen] = expr[slen]; slen++; }
    dst->src[slen] = '\0';
    bb_vm_publish(next_idx);
    return 0;
}

const char *ul_bytebeat_get_expr(void)
{
    const bb_user_vm_t *vm = bb_vm_read();
    if (!vm->valid) {
        ul_bytebeat_set_expr("t*((t>>12|t>>8)&63&t>>4)");
        vm = bb_vm_read();
    }
    return vm->src;
}

uint32_t ul_bytebeat_get_op_count(void) { return bb_vm_read()->len; }

static inline uint32_t bb_eval_user_vm(uint32_t t, uint32_t pa, uint32_t pb)
{
    return fl_bb_eval_user_vm_ex(bb_vm_read(), t, pa, pb, 48u, 64u);
}

int ul_bytebeat_validate_expr(const char *expr, uint32_t *out_ops)
{
    bb_ins_t tmp[BB_MAX_OPS];
    uint8_t nout = 0u, hf = 0u;
    int rc = fl_bb_compile_to(expr, tmp, &nout, &hf);
    if (out_ops) *out_ops = (rc == 0) ? (uint32_t)nout : 0u;
    return rc;
}

static int bb_expr_passes_audio_filter(const char *expr)
{
    if (ul_bytebeat_set_expr(expr) != 0) return 0;
    const bb_user_vm_t *vm = bb_vm_read();
    float sum = 0.0f, sq = 0.0f;
    for (uint32_t i = 0u; i < 256u; i++) {
        uint32_t tv = 0x1200u + i * 7u;
        float s = (((fl_bb_eval_user_vm_ex(vm, tv, 48u, 32u, 16u, 80u) & 255u) - 127.5f) * (1.0f / 128.0f));
        if (!(s >= -2.0f && s <= 2.0f)) return 0;
        sum += s;
        sq += s * s;
    }
    float mean = sum * (1.0f / 256.0f);
    float var = sq * (1.0f / 256.0f) - mean * mean;
    if (mean < 0.0f) mean = -mean;
    return (var > 0.002f && mean < 0.72f);
}

static inline uint32_t bb_seed_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0xB7EBEA75u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

int ul_bytebeat_generate(uint32_t seed)
{
    static const char *const OPS[4] = { "^", "&", "|", "+" };
    static const char *const SH1[4] = { "4", "6", "8", "10" };
    static const char *const SH2[4] = { "7", "9", "11", "13" };
    static const char *const MSK[4] = { "63", "127", "31", "255" };
    uint32_t rng = seed ^ 0x9E3779B9u;
    bb_last_seed = seed;
    for (uint32_t tries = 0u; tries < 16u; tries++) {
        char buf[BB_EXPR_CAP];
        uint32_t r0 = bb_seed_rng(&rng), r1 = bb_seed_rng(&rng), r2 = bb_seed_rng(&rng);
        uint32_t tmpl = r0 & 3u;
        const char *o1 = OPS[r1 & 3u], *o2 = OPS[(r1 >> 2) & 3u];
        const char *s1 = SH1[r2 & 3u], *s2 = SH2[(r2 >> 2) & 3u], *mk = MSK[(r2 >> 4) & 3u];
        if (tmpl == 0u) snprintf(buf, sizeof buf, "t*((t>>%s%st>>%s)&%s%st>>4)", s2, o1, s1, mk, o2);
        else if (tmpl == 1u) snprintf(buf, sizeof buf, "((t*(1+(a>>4)))%s(t>>%s))%s((t>>%s)&%s)", o1, s1, o2, s2, mk);
        else if (tmpl == 2u) snprintf(buf, sizeof buf, "(t%s(t>>%s))*((t>>%s)|%s)+(b>>1)", o1, s1, s2, mk);
        else snprintf(buf, sizeof buf, "((t>>%s)*((t>>%s)%s%s))%s(t&%s)", s1, s2, o1, mk, o2, mk);
        if (bb_expr_passes_audio_filter(buf)) return 0;
    }
    return ul_bytebeat_set_expr("t*((t>>12|t>>8)&63&t>>4)");
}

int ul_bytebeat_mutate(uint32_t seed)
{
    char base[BB_EXPR_CAP];
    const char *cur = ul_bytebeat_get_expr();
    uint32_t len = 0u, rng = seed ^ 0x517CC1B7u;
    bb_last_seed = seed;
    while (cur && cur[len] && len + 1u < BB_EXPR_CAP) { base[len] = cur[len]; len++; }
    base[len] = '\0';
    for (uint32_t tries = 0u; tries < 12u; tries++) {
        char cand[BB_EXPR_CAP];
        for (uint32_t i = 0u; i <= len; i++) cand[i] = base[i];
        uint32_t pos = bb_seed_rng(&rng) % (len ? len : 1u);
        for (uint32_t k = 0u; k < len; k++) {
            uint32_t idx = (pos + k) % len;
            char ch = cand[idx];
            if (ch == '&' || ch == '|' || ch == '^') {
                const char alts[3] = { '&', '|', '^' };
                cand[idx] = alts[bb_seed_rng(&rng) % 3u];
                break;
            } else if (ch >= '1' && ch <= '8') {
                int delta = (bb_seed_rng(&rng) & 1u) ? 1 : -1;
                int nv = (ch - '0') + delta;
                if (nv >= 1 && nv <= 9) cand[idx] = (char)('0' + nv);
                break;
            }
        }
        if (bb_expr_passes_audio_filter(cand)) return 0;
    }
    return ul_bytebeat_set_expr(base);
}

void ul_bytebeat_set_cfg(uint8_t out_mode, uint8_t clk_mode, uint8_t chaos)
{
    bb_out_mode = (uint8_t)(out_mode % BB_OUT_N);
    bb_clk_mode = (uint8_t)(clk_mode % BB_CLK_N);
    bb_chaos    = (uint8_t)(chaos & 127u);
}

void ul_bytebeat_get_cfg(uint8_t *out_mode, uint8_t *clk_mode, uint8_t *chaos, uint32_t *seed)
{
    if (out_mode) *out_mode = bb_out_mode;
    if (clk_mode) *clk_mode = bb_clk_mode;
    if (chaos)    *chaos    = bb_chaos;
    if (seed)     *seed     = bb_last_seed;
}

typedef fl_bytebeat_vst_t bytebeat_vst_t;

typedef struct {
    bytebeat_vst_t v[NVOICE];
} bytebeat_part_t;

_Static_assert(sizeof(bytebeat_part_t) <= 16384u, "BYTEBEAT state over 16384 B");
#ifdef ENG_MEM_FITS
ENG_MEM_FITS("BYTEBEAT", sizeof(bytebeat_part_t));
#endif

static void bytebeat_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    if (vi >= NVOICE) return;
    bytebeat_part_t *bp = (bytebeat_part_t *)ENG_MEM(ti);
    int16_t pp[8];
    for (int k = 0; k < 8; k++) pp[k] = t->p[P_E0 + k];
    fl_bytebeat_note_on(&bp->v[vi], pp, bb_vm_read(), bb_out_mode, vi, v->age);
}

static void bytebeat_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    if (!out_l || !out_r || n == 0u || n > CTL || vi >= NVOICE) return;
    bytebeat_part_t *bp = (bytebeat_part_t *)ENG_MEM(ti);
    bytebeat_vst_t *vs = &bp->v[vi];
    if (!vs->inited) bytebeat_note_on(t, v);

    int16_t pp[8];
    for (int k = 0; k < 8; k++) pp[k] = t->p[P_E0 + k];
    float shape_mod = m ? ((float)(m->shape - (64 << 8)) * (48.0f / 16384.0f)) : 0.0f;
    float cut_mod   = m ? ((float)m->cutoff * (0.65f / (127.0f * 256.0f))) : 0.0f;
    uint32_t base_inc = (m && m->inc) ? m->inc : pitch_inc((uint32_t)clamp(v->pitch_cur, 0, 2047));
    if (base_inc == 0u) base_inc = 1u;
    float dt_fs = (float)base_inc * (1.0f / 4294967296.0f);
    float amp0 = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    float amp1 = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;
    fl_bytebeat_render_f32(vs, pp, (float)FS, bb_vm_read(), bb_out_mode, bb_clk_mode,
                           bb_chaos, (float)clamp(song.g[G_BPM], 40, 240), vi, dt_fs,
                           shape_mod, cut_mod, (uint8_t)(t->p[P_VOICE] == V_MONO ? 1u : 0u),
                           amp0, amp1, (float)VOICE_FS * (1.0f / 32768.0f), out_l, out_r, n);
}

static void bytebeat_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    if (!out || n == 0u || n > CTL) return;
    for (uint32_t i = 0u; i < n; i++) fl[i] = fr[i] = 0.0f;
    bytebeat_render_f32(t, v, fl, fr, n, m);
    for (uint32_t i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]);
        float sf = 0.5f * (fr[i] - fl[i]);
        out[i] += (int32_t)(mf >= 0.0f ? (mf * 32768.0f + 0.5f) : (mf * 32768.0f - 0.5f));
        if (vside) {
            int32_t ss = (int32_t)(sf >= 0.0f ? (sf * 32768.0f + 0.5f) : (sf * 32768.0f - 0.5f));
            vside[i] = ss;
            if (ss != 0) has_side = 1;
        }
    }
    if (has_side) ul_voice_side_commit();
}

static const preset_t BYTEBEAT_PRESETS[N_BYTEBEAT_PRESETS] = {
    { "42 MELODY",   {  0,   0,   0,  48,  32,  92,  44,  78 }, {  0, 84, 114, 42 }, 22, 0, FX(2, 20, 32, 58), PAT(4)  },
    { "SIERPINSKI ARP", {  1,   0,  12,  32,  48,  98,  36,  86 }, {  0, 82, 110, 44 }, 24, 0, FX(2, 24, 34, 62), PAT(13) },
    { "ATARI BASS",  {  2, -32,   8,  24,  40,  64,  28,  32 }, {  0, 78, 112, 26 }, 30, 1, FX(6, 10, 14, 24), PAT(2)  },
    { "GLITCH TECH", {  3,   0,  42,  64,  56,  88,  18,  92 }, {  0, 80, 104, 34 }, 28, 0, FX(6, 18, 30, 48), PAT(1)  },
    { "CHIP LEAD",   {  4,   0,   0,  44,  28, 104,  48,  72 }, {  0, 82, 114, 38 }, 24, 1, FX(4, 22, 28, 52), PAT(4)  },
    { "CYBER INDUSTRIAL",   {  5,   0,  58,  80,  72,  82,  22,  96 }, {  0, 84, 112, 42 }, 26, 0, FX(8, 20, 32, 56), PAT(1)  },
    { "DRONE MATRIX", {  6, -32,  16,  36,  44,  74,  72, 104 }, { 26, 94, 118, 78 }, 16, 0, FX(0, 36, 36, 80), PAT(5)  },
    { "FM BITWISE",  {  7,   0,   6,  52,  64,  94,  54,  84 }, {  2, 86, 114, 48 }, 22, 0, FX(2, 26, 30, 62), PAT(6)  },
    { "POLY BIT",    {  8,   0,  28,  40,  52,  90,  32,  94 }, {  0, 84, 110, 44 }, 24, 0, FX(2, 22, 34, 60), PAT(13) },
    { "ACID BYTE",   {  9, -32,  14,  72,  48,  72,  34,  48 }, {  0, 76, 102, 26 }, 38, 1, FX(8, 14, 24, 36), PAT(1)  },
    { "BELL BITS",   { 10,  32,  10,  28,  42, 108,  62,  96 }, {  0, 92,  98, 72 }, 20, 0, FX(0, 28, 38, 82), PAT(7)  },
    { "CHOIR GLITCH", { 11,   0,  24,  44,  68,  84,  64, 106 }, { 20, 92, 118, 74 }, 18, 0, FX(0, 34, 34, 78), PAT(5)  },
    { "PERC LOGIC",  { 12,   0,  64,  56,  36,  96,  14,  82 }, {  0, 86,  72, 28 }, 28, 0, FX(6, 12, 24, 42), PAT(12) },
    { "8BIT HERO",   { 13,   0,   0,  50,  24, 102,  42,  76 }, {  0, 82, 114, 36 }, 22, 0, FX(2, 22, 28, 54), PAT(4)  },
    { "XOR ORGAN",   { 14,   0,   4,  38,  48,  86,  68,  88 }, {  2, 86, 118, 44 }, 16, 0, FX(0, 26, 26, 62), PAT(6)  },
    { "CHAOS LATTICE",  { 15,   0,  74,  88,  60,  84,  24, 108 }, {  4, 88, 114, 54 }, 26, 0, FX(6, 24, 38, 66), PAT(13) },
    { "SUB BYTE",    {  2, -64,   0,  16,  24,  56,  48,  24 }, {  0, 80, 116, 30 }, 24, 1, FX(6,  8, 10, 20), PAT(8)  },
    { "PIXEL PLUCK",  {  1,   0,  18,  48,  32,  96,  38,  80 }, {  0, 88,  82, 42 }, 26, 0, FX(0, 18, 32, 56), PAT(3)  },
    { "NES ARPEGGIO", {  4,  32,   8,  64,  40, 100,  32,  78 }, {  0, 82, 112, 38 }, 24, 0, FX(2, 22, 30, 52), PAT(13) },
    { "DARK MATRIX",  {  6, -32,  34,  76,  84,  68,  58,  96 }, { 18, 92, 118, 72 }, 18, 1, FX(4, 28, 30, 66), PAT(2)  },
    { "LASER BITS",  { 12,  32,  48,  82,  66, 106,  20, 102 }, {  0, 84, 104, 44 }, 28, 0, FX(4, 22, 36, 58), PAT(13) },
    { "BIT CHORD",   { 14,   0,  12,  54,  36,  92,  60,  94 }, {  8, 88, 116, 56 }, 18, 0, FX(0, 30, 30, 68), PAT(6)  },
    { "RETRO KEYS",  {  0,   0,   6,  34,  28,  88,  56,  82 }, {  0, 86, 108, 48 }, 20, 0, FX(0, 24, 28, 60), PAT(6)  },
    { "INDUSTRIAL",  {  5, -32,  82,  94,  88,  76,  16, 104 }, {  2, 84, 114, 44 }, 28, 0, FX(8, 18, 32, 54), PAT(1)  },
    { "VIZNUT PAD",  {  0, -32,   8,  42,  52,  78,  84, 110 }, { 30, 96, 120, 82 }, 14, 0, FX(0, 38, 36, 84), PAT(5)  },
    { "GAMEBOY LEAD",  { 13,  32,  16,  62,  34,  98,  26,  68 }, {  0, 80, 114, 34 }, 24, 1, FX(4, 18, 26, 46), PAT(4)  }
};

static const char *const BYTEBEAT_CAT[N_BYTEBEAT_PRESETS] = {
    "LEAD",  "SEQ",   "BASS",  "FX",    "LEAD",  "FX",    "PAD",   "KEYS",
    "SEQ",   "BASS",  "KEYS",  "PAD",   "PERC",  "LEAD",
    "KEYS",  "FX",    "BASS",  "PLUCK", "SEQ",   "BASS",  "FX",    "CHORD",
    "KEYS",  "FX",    "PAD",   "LEAD"
};
_Static_assert(NELEM(BYTEBEAT_CAT) == NELEM(BYTEBEAT_PRESETS), "BYTEBEAT_CAT matches presets");

static const engine_t ENG_BYTEBEAT = {
    .name       = "BYTEBEAT",
    .page_title = { "ALGO BIT", "ANTI-ALIAS" },
    .edit = {
        { "FORMULA",  F_ENUM,   0, BYTEBEAT_FORMULA_N - 1,  0, N_BYTEBEAT_FORMULA, 0 },
        { "RATE/DIV", F_BIPCT,-64,                     63,  0, 0,                  0 },
        { "BITMASK",  F_PCT,    0,                    127,  0, 0,                  0 },
        { "PARAM A",  F_PCT,    0,                    127, 48, 0,                  0 },
        { "PARAM B",  F_PCT,    0,                    127, 32, 0,                  0 },
        { "FILTER",   F_CUTOFF, 0,                    127, 92, 0,                  0 },
        { "CRUSH/LP", F_PCT,    0,                    127, 44, 0,                  0 },
        { "STEREO W", F_PCT,    0,                    127, 78, 0,                  0 },
    },
    .presets  = BYTEBEAT_PRESETS,
    .npresets = NELEM(BYTEBEAT_PRESETS),
    .knob     = { P_E0, P_E3, P_E5, P_E2 },
    .poly     = NVOICE,
    .mem      = (uint16_t)sizeof(bytebeat_part_t),
    .keep     = 0u,
    .note_on  = bytebeat_note_on,
    .render   = bytebeat_render,
};

#endif /* UNLEASHED_ENG_BYTEBEAT_C */
