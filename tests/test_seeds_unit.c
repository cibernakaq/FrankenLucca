/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Unit, Audio Sanity & Table Parity Test Suite for Lote 2 Carril 2C:
 *   Engine #57 SEEDS (ENG_SEEDS, ENGI_SEEDS = 57u)
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

#define __attribute__(x)
#define memset felucca_memset
#define memcpy felucca_memcpy
#define memcmp felucca_memcmp
#include "felucca_tables.h"
#include "../firmware/bsp/chip/libc.c"
#undef memset
#undef memcpy
#undef memcmp

#include "../firmware/src/core.h"
#include "../firmware/src/engines.c"
#include "../firmware/src/params.c"
#include "../firmware/src/category.c"

/* Link stubs for symbols defined in voice.c/fx.c/seq.c/mi/*.cpp when testing ENG_SEEDS + tables standalone */
static void part_silence_track(uint32_t ti) { (void)ti; }
static void ul_duck_hit(void) {}
static uint32_t beat_samples(void) { return 22050u; }
static uint32_t voices_busy(void) { return 0u; }
const int16_t *const mi_plx_waves = 0;
unsigned mi_plx_size(int model) { (void)model; return 0u; }
int mi_plx_init(int model, void *mem, unsigned n) { (void)model; (void)mem; (void)n; return 0; }
void mi_plx_render(void *mem, const mi_plx_params_t *p, float *out, float *aux, unsigned n) { (void)mem; (void)p; (void)out; (void)aux; (void)n; }
unsigned mi_elx_size(void) { return 0u; }
void mi_elx_init(void *mem) { (void)mem; }
void mi_elx_render(void *mem, const mi_elx_params_t *q, int gate, float *out, unsigned n) { (void)mem; (void)q; (void)gate; (void)out; (void)n; }
unsigned mi_rgx_size(void) { return 0u; }
void mi_rgx_init(void *mem) { (void)mem; }
void mi_rgx_render(void *mem, const mi_rgx_params_t *p, float *out, float *aux, unsigned n) { (void)mem; (void)p; (void)out; (void)aux; (void)n; }
unsigned mi_brx_size(void) { return 0u; }
void mi_brx_init(void *mem) { (void)mem; }
void mi_brx_render(void *mem, const mi_brx_params_t *p, int16_t *out, unsigned n) { (void)mem; (void)p; (void)out; (void)n; }
void mi_bsv_init(void *mem) { (void)mem; }
void mi_bsv_render(void *mem, int32_t bank, int32_t res_mode, float note, float pos, float size, float shape, float dens, float wet, int freeze, float *out_l, float *out_r, uint32_t n) { (void)mem; (void)bank; (void)res_mode; (void)note; (void)pos; (void)size; (void)shape; (void)dens; (void)wet; (void)freeze; (void)out_l; (void)out_r; (void)n; }
void mi_bsv_rev_init(uint32_t part) { (void)part; }
void mi_bsv_rev_process(uint32_t part, float rev_amt, float *l, float *r, uint32_t n) { (void)part; (void)rev_amt; (void)l; (void)r; (void)n; }

static uint32_t g_pass = 0u, g_fail = 0u;

static void check(const char *name, int ok)
{
    if (ok) {
        g_pass++;
    } else {
        g_fail++;
        printf("FAIL: %s\n", name);
    }
}

/* Minimal faithful Felucca ADSR + vmod_t runner matching voice.c */
static void host_init_track(uint32_t ti, const preset_t *pr)
{
    track_t *t = &trk[ti];
    uint32_t i;
    memset(t, 0, sizeof *t);
    t->engine  = ENGI_SEEDS;
    t->eng_req = ENGI_SEEDS;
    eng_mem_claim(t);
    t->p[P_LEVEL] = 100;
    t->p[P_PAN]   = 0;
    t->p[P_FTYPE] = 0;
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = pr->e[i];
    t->p[P_ATK]    = pr->env[0];
    t->p[P_DEC]    = pr->env[1];
    t->p[P_SUS]    = pr->env[2];
    t->p[P_REL]    = pr->env[3];
    t->p[P_ED_FLT] = pr->fenv;
    t->p[P_VOICE]  = pr->mono ? V_LEGATO : V_POLY;
}

static void host_init_universal(uint32_t ti)
{
    preset_t init_pr;
    uint32_t i;
    memset(&init_pr, 0, sizeof init_pr);
    init_pr.name = "INIT";
    for (i = 0; i < 8u; i++)
        init_pr.e[i] = (int8_t)ENG_SEEDS.edit[i].def;
    init_pr.env[0] = 0u;
    init_pr.env[1] = 64u;
    init_pr.env[2] = 127u;
    init_pr.env[3] = 40u;
    init_pr.fenv   = 0;
    init_pr.mono   = 0u;
    host_init_track(ti, &init_pr);
}

static void host_start_voice(track_t *t, uint32_t vi, uint8_t note, uint8_t vel, uint32_t age)
{
    voice_t *v = &t->v[vi];
    memset(v, 0, sizeof *v);
    v->note      = note;
    v->vel       = vel;
    v->gate      = 1u;
    v->active    = 1u;
    v->stage     = 1u;
    v->env       = 0;
    v->env_out   = 0;
    v->pitch16   = (int32_t)note * 16;
    v->pitch_cur = v->pitch16;
    v->age       = age;
    ENG_SEEDS.note_on(t, v);
}

static void host_step_env(track_t *t, voice_t *v, vmod_t *m)
{
    int32_t sus = (int32_t)t->p[P_SUS] << 17;
    if (!v->active) {
        m->amp0 = m->amp1 = 0;
        m->envq15 = 0;
        return;
    }
    switch (v->stage) {
    case 1:
        v->env += (int32_t)ENV_LIN[t->p[P_ATK] & 127];
        if (v->env >= (1 << 24)) {
            v->env = 1 << 24;
            v->stage = 2;
        }
        break;
    case 2:
        v->env += mulq16(sus - v->env, ENV_EXP[t->p[P_DEC] & 127]);
        break;
    case 3:
        v->env -= mulq16(v->env, ENV_EXP[t->p[P_REL] & 127]);
        if (v->env < (1 << 12)) {
            v->env = 0;
            v->stage = 0;
            v->active = 0;
        }
        break;
    default:
        v->env = 0;
        break;
    }
    int32_t envq15 = v->env >> 9;
    m->envq15  = envq15;
    m->amp0    = v->env_out;
    m->amp1    = mulq15(envq15, (int32_t)v->vel * 258);
    v->env_out = m->amp1;
    m->pitch16 = clamp(v->pitch_cur, 0, 2047);
    m->inc     = pitch_inc((uint32_t)m->pitch16);
    m->fine    = v->fine;
    m->cutoff  = (envq15 * t->p[P_ED_FLT]) >> 7;
    m->shape   = (64 << 8);
}

static void render_voice_blocks(track_t *t, uint32_t vi, float *dst, uint32_t nblocks)
{
    uint32_t b, i;
    int32_t blk[CTL];
    for (b = 0; b < nblocks; b++) {
        vmod_t m;
        memset(&m, 0, sizeof m);
        host_step_env(t, &t->v[vi], &m);
        memset(blk, 0, sizeof blk);
        if (t->v[vi].active || m.amp0 > 0)
            ENG_SEEDS.render(t, &t->v[vi], blk, CTL, &m);
        for (i = 0; i < CTL; i++)
            dst[b * CTL + i] = (float)blk[i] * (1.0f / 32768.0f);
    }
}

/* 1. Metadata, ENG_MEM, category.c & ENGINE_ORDER Parity */
static void test_firmware_parity(void)
{
    printf("=== 1. Firmware Table, category.c & ENGINE_ORDER Parity ===\n");
    uint32_t e, i, k;
    uint8_t seen[NENGINES];
    memset(seen, 0, sizeof seen);

    check("UNLEASHED_NENG == 70", UNLEASHED_NENG == 70);
    check("NENGINES == 85", NENGINES == 85);
    check("NENG_SHOWN == 69", NENG_SHOWN == 69);
    check("ENGI_SEEDS == 57", ENGI_SEEDS == 57u);
    check("ENGINES[57] == &ENG_SEEDS", ENGINES[ENGI_SEEDS] == &ENG_SEEDS);
    check("ENG_SEEDS.name == SEEDS", strcmp(ENG_SEEDS.name, "SEEDS") == 0);
    check("ENG_SEEDS.poly == 16", ENG_SEEDS.poly == 16u);
    check("ENG_SEEDS.mem == sizeof(seeds_mem_t)", ENG_SEEDS.mem == sizeof(seeds_mem_t));
    check("ENG_SEEDS.mem fits ENG_MEM_PART", sizeof(seeds_mem_t) <= ENG_MEM_PART);
    check("ENG_SEEDS.npresets == 80", ENG_SEEDS.npresets == 80u);
    check("ENG_SEEDS K1 HOME == MORPH (P_E0)", ENG_SEEDS.knob[0] == P_E0 && strcmp(ENG_SEEDS.edit[0].label, "MORPH") == 0);

    /* ENGINE_ORDER parity: every pickable engine appears once, no DIGITAL */
    int order_ok = 1;
    int seeds_in_order = 0;
    for (i = 0; i < NENG_SHOWN; i++) {
        uint32_t idx = ENGINE_ORDER[i];
        if (idx >= NENGINES || !eng_ok(idx) || seen[idx]) {
            order_ok = 0;
            break;
        }
        seen[idx] = 1u;
        if (idx == ENGI_SEEDS)
            seeds_in_order = 1;
    }
    for (e = 0; e < NENGINES; e++) {
        if (eng_ok(e) && !seen[e])
            order_ok = 0;
        if (!eng_ok(e) && seen[e])
            order_ok = 0;
    }
    check("ENGINE_ORDER covers every eng_ok() engine exactly once", order_ok);
    check("ENGI_SEEDS present in ENGINE_ORDER", seeds_in_order);
    check("ENG_SEEDS rank valid", eng_rank(ENGI_SEEDS) < NENG_SHOWN && eng_vis(eng_rank(ENGI_SEEDS)) == ENGI_SEEDS);

    /* category.c parity for ENGI_VAPRO (#56) & ENGI_SEEDS (#57) + table length == NENGINES */
    check("NELEM(PRESET_CAT) == NENGINES", NELEM(PRESET_CAT) == NENGINES);
    check("VAPRO PRESET_CAT len >= 24", strlen(PRESET_CAT[ENGI_VAPRO]) >= 24u);
    check("SEEDS PRESET_CAT len == npresets (80)", strlen(PRESET_CAT[ENGI_SEEDS]) == ENG_SEEDS.npresets);
    uint32_t cat_counts[CAT_N];
    memset(cat_counts, 0, sizeof cat_counts);
    int seeds_cat_ok = 1;
    for (k = 0; k < ENG_SEEDS.npresets; k++) {
        uint32_t c = preset_cat(ENGI_SEEDS, k);
        if (c != CAT_PAD && c != CAT_LEAD && c != CAT_PLUCK && c != CAT_KEYS && c != CAT_FX && c != CAT_BASS)
            seeds_cat_ok = 0;
        else if (k < 48u)
            cat_counts[c]++;
    }
    check("SEEDS 0..47 presets cover PAD/LEAD/PLUCK/KEYS/FX/BASS (8 each)",
          seeds_cat_ok && cat_counts[CAT_PAD] == 8u && cat_counts[CAT_LEAD] == 8u &&
          cat_counts[CAT_PLUCK] == 8u && cat_counts[CAT_KEYS] == 8u &&
          cat_counts[CAT_FX] == 8u && cat_counts[CAT_BASS] == 8u);

    int names_ok = 1;
    for (k = 0; k < ENG_SEEDS.npresets; k++) {
        const char *nm = SEEDS_PRESETS[k].name;
        if (!nm || !nm[0] || strlen(nm) > 32u) {
            names_ok = 0;
            break;
        }
        for (uint32_t j = k + 1u; j < ENG_SEEDS.npresets; j++) {
            if (strcmp(nm, SEEDS_PRESETS[j].name) == 0) {
                names_ok = 0;
                break;
            }
        }
        if (!names_ok) break;
    }
    check("SEEDS all 80 preset names non-empty, <= 32 chars, unique", names_ok);
    printf("  ENGI_SEEDS=%u rank=%u mem=%u B (limit %u B)\n",
           ENGI_SEEDS, eng_rank(ENGI_SEEDS), (unsigned)ENG_SEEDS.mem, (unsigned)ENG_MEM_PART);
}

/* 2. All 4 TOPO Modes & 4 WAVE Shapes: Stability, Boundedness & Distinctness */
static void test_topo_and_wave(void)
{
    printf("=== 2. TOPO Modes (ADD/RM/FM/HYBRD) & WAVE Bank ===\n");
    enum { NBLK = 350, NSMP = NBLK * CTL };
    static float buf[SEEDS_TOPO_N][NSMP];
    uint32_t t1, t2, w, i;

    for (t1 = 0; t1 < SEEDS_TOPO_N; t1++) {
        host_init_universal(0);
        trk[0].p[P_E0] = 54; /* MORPH mid */
        trk[0].p[P_E1] = (int16_t)t1;
        trk[0].p[P_E2] = 28; /* SCATTR */
        trk[0].p[P_E3] = 16; /* DUST */
        trk[0].p[P_E4] = 96; /* TONE */
        trk[0].p[P_E5] = 36; /* RES */
        trk[0].p[P_E6] = 28; /* FEEDB */
        host_start_voice(&trk[0], 0, 60, 100, 1u + t1);
        render_voice_blocks(&trk[0], 0, buf[t1], NBLK);

        double sum = 0.0, sq = 0.0;
        float pk = 0.0f;
        int nan_cnt = 0;
        for (i = 0; i < NSMP; i++) {
            float x = buf[t1][i];
            if (!isfinite(x)) nan_cnt++;
            float ax = fabsf(x);
            if (ax > pk) pk = ax;
            sum += x;
            sq += (double)x * (double)x;
        }
        float rms = (float)sqrt(sq / NSMP);
        float dc  = (float)(sum / NSMP);
        printf("  TOPO %u (%-5s): rms=%.4f peak=%.4f dc=%.5f nan=%d\n",
               t1, N_SEEDS_TOPO[t1], rms, pk, dc, nan_cnt);
        check("TOPO finite", nan_cnt == 0);
        check("TOPO audible rms", rms > 0.05f && rms < 0.40f);
        check("TOPO bounded (no clip)", pk < 0.85f);
        check("TOPO low DC", fabsf(dc) < 0.005f);
    }

    for (t1 = 0; t1 < SEEDS_TOPO_N; t1++) {
        for (t2 = t1 + 1u; t2 < SEEDS_TOPO_N; t2++) {
            double dsq = 0.0;
            for (i = 0; i < NSMP; i++) {
                double d = (double)buf[t1][i] - (double)buf[t2][i];
                dsq += d * d;
            }
            float dr = (float)sqrt(dsq / NSMP);
            check("TOPO modes pairwise distinct", dr > 0.02f);
        }
    }

    /* Check all 4 WAVE bank shapes across extreme parameter corners */
    for (w = 0; w < SEEDS_WAVE_N; w++) {
        host_init_universal(0);
        trk[0].p[P_E0] = 127; /* MORPH D */
        trk[0].p[P_E1] = SEEDS_TOPO_HYBRD;
        trk[0].p[P_E2] = 127; /* max SCATTR */
        trk[0].p[P_E3] = 127; /* max DUST */
        trk[0].p[P_E4] = 127; /* max TONE */
        trk[0].p[P_E5] = 127; /* max RES */
        trk[0].p[P_E6] = 127; /* max FEEDB */
        trk[0].p[P_E7] = (int16_t)w;
        host_start_voice(&trk[0], 0, 72, 127, 10u + w);
        static float wbuf[NSMP];
        render_voice_blocks(&trk[0], 0, wbuf, NBLK);
        float pk = 0.0f;
        int nan_cnt = 0;
        for (i = 0; i < NSMP; i++) {
            if (!isfinite(wbuf[i])) nan_cnt++;
            float ax = fabsf(wbuf[i]);
            if (ax > pk) pk = ax;
        }
        printf("  WAVE %u (%-4s) corner stress: peak=%.4f nan=%d\n", w, N_SEEDS_WAVE[w], pk, nan_cnt);
        check("WAVE corner finite & unclipped", nan_cnt == 0 && pk > 0.02f && pk < 0.99f);
    }
}

/* 3. MORPH (0..127) Smooth Continuity Test across A->B->C->D */
static void test_morph_continuity(void)
{
    printf("=== 3. MORPH 0..127 Smooth Continuity (A->B->C->D) ===\n");
    uint32_t topo;
    for (topo = 0; topo < SEEDS_TOPO_N; topo++) {
        host_init_universal(0);
        trk[0].p[P_E1] = (int16_t)topo;
        trk[0].p[P_E2] = 24;
        trk[0].p[P_E4] = 110;
        trk[0].p[P_E7] = SEEDS_WAVE_SINE;
        host_start_voice(&trk[0], 0, 57, 100, 100u + topo);

        float prev = 0.0f, max_step = 0.0f;
        int nan_cnt = 0;
        uint32_t mval, b, i;
        int32_t blk[CTL];
        /* Sweep MORPH smoothly from 0..127 (4 blocks per step) */
        for (mval = 0; mval <= 127u; mval++) {
            trk[0].p[P_E0] = (int16_t)mval;
            for (b = 0; b < 4u; b++) {
                vmod_t vm;
                memset(&vm, 0, sizeof vm);
                host_step_env(&trk[0], &trk[0].v[0], &vm);
                memset(blk, 0, sizeof blk);
                ENG_SEEDS.render(&trk[0], &trk[0].v[0], blk, CTL, &vm);
                for (i = 0; i < CTL; i++) {
                    float x = (float)blk[i] * (1.0f / 32768.0f);
                    if (!isfinite(x)) nan_cnt++;
                    if (mval > 0u || b > 0u || i > 0u) {
                        float d = fabsf(x - prev);
                        if (d > max_step) max_step = d;
                    }
                    prev = x;
                }
            }
        }
        printf("  MORPH 0..127 sweep TOPO %-5s: max_delta=%.4f nan=%d\n",
               N_SEEDS_TOPO[topo], max_step, nan_cnt);
        check("MORPH sweep finite", nan_cnt == 0);
        check("MORPH sweep smooth (no step clicks)", max_step < 0.25f);
    }
}

/* 4. 16-Voice Polyphony + ENG_MEM Isolation Test */
static void test_16voice_polyphony(void)
{
    printf("=== 4. 16-Voice Polyphony Stress ===\n");
    enum { HOLD_BLK = 800, TOT_BLK = 1600 };
    uint32_t vi, b, i;
    int32_t mix[CTL];

    host_init_track(0, &SEEDS_PRESETS[0]);
    trk[0].p[P_E1] = SEEDS_TOPO_HYBRD;
    trk[0].p[P_E2] = 48;
    trk[0].p[P_E3] = 40;
    trk[0].p[P_ATK] = 0;
    trk[0].p[P_DEC] = 64;
    trk[0].p[P_SUS] = 110;
    trk[0].p[P_REL] = 28;

    for (vi = 0; vi < SEEDS_POLY; vi++)
        host_start_voice(&trk[0], vi, (uint8_t)(36u + vi * 3u), 100u, 200u + vi);

    int nan_cnt = 0;
    float pk = 0.0f, tail_pk = 0.0f;
    double sq = 0.0;
    for (b = 0; b < TOT_BLK; b++) {
        if (b == HOLD_BLK) {
            for (vi = 0; vi < SEEDS_POLY; vi++) {
                trk[0].v[vi].gate  = 0u;
                trk[0].v[vi].stage = 3u;
            }
        }
        memset(mix, 0, sizeof mix);
        for (vi = 0; vi < SEEDS_POLY; vi++) {
            vmod_t vm;
            memset(&vm, 0, sizeof vm);
            host_step_env(&trk[0], &trk[0].v[vi], &vm);
            if (trk[0].v[vi].active || vm.amp0 > 0)
                ENG_SEEDS.render(&trk[0], &trk[0].v[vi], mix, CTL, &vm);
        }
        for (i = 0; i < CTL; i++) {
            float s = (float)mix[i] * (1.0f / (32768.0f * 4.0f));
            if (!isfinite(s)) nan_cnt++;
            float ax = fabsf(s);
            if (ax > pk) pk = ax;
            if (b >= TOT_BLK - 32u && ax > tail_pk) tail_pk = ax;
            sq += (double)s * (double)s;
        }
    }
    printf("  16-voice HYBRD mix: rms=%.4f pk=%.4f tail=%.6f nan=%d\n",
           (float)sqrt(sq / (TOT_BLK * CTL)), pk, tail_pk, nan_cnt);
    check("16-voice finite", nan_cnt == 0);
    check("16-voice clean tail", tail_pk < 0.002f);

    /* SCATTER, DUST, FEEDB, TONE/RES & ENG_MEM switch verification */
    enum { PBLK = 200, PSMP = PBLK * CTL };
    static float ref_buf[PSMP], mod_buf[PSMP];
    host_init_universal(0);
    trk[0].p[P_E2] = 0; trk[0].p[P_E3] = 0; trk[0].p[P_E6] = 0;
    host_start_voice(&trk[0], 0, 60, 100, 900u);
    render_voice_blocks(&trk[0], 0, ref_buf, PBLK);

    /* SCATTER=96 */
    host_init_universal(0);
    trk[0].p[P_E2] = 96; trk[0].p[P_E3] = 0; trk[0].p[P_E6] = 0;
    host_start_voice(&trk[0], 0, 60, 100, 900u);
    render_voice_blocks(&trk[0], 0, mod_buf, PBLK);
    double d_scat = 0.0;
    for (i = 0; i < PSMP; i++) d_scat += ((double)ref_buf[i] - (double)mod_buf[i]) * ((double)ref_buf[i] - (double)mod_buf[i]);
    check("SCATTER modulates seed pitch/spectral spread", sqrt(d_scat / PSMP) > 0.01f);

    /* DUST=96 */
    host_init_universal(0);
    trk[0].p[P_E2] = 0; trk[0].p[P_E3] = 96; trk[0].p[P_E6] = 0;
    host_start_voice(&trk[0], 0, 60, 100, 900u);
    render_voice_blocks(&trk[0], 0, mod_buf, PBLK);
    double d_dust = 0.0;
    for (i = 0; i < PSMP; i++) d_dust += ((double)ref_buf[i] - (double)mod_buf[i]) * ((double)ref_buf[i] - (double)mod_buf[i]);
    check("DUST adds sparkle excitation", sqrt(d_dust / PSMP) > 0.004f);

    /* FEEDB=110 */
    host_init_universal(0);
    trk[0].p[P_E2] = 0; trk[0].p[P_E3] = 0; trk[0].p[P_E6] = 110;
    host_start_voice(&trk[0], 0, 60, 100, 900u);
    render_voice_blocks(&trk[0], 0, mod_buf, PBLK);
    double d_fb = 0.0;
    for (i = 0; i < PSMP; i++) d_fb += ((double)ref_buf[i] - (double)mod_buf[i]) * ((double)ref_buf[i] - (double)mod_buf[i]);
    check("FEEDB alters cross-seed harmonic feedback", sqrt(d_fb / PSMP) > 0.01f);

    /* ENG_MEM isolation: switch track 0 to PHYS 2 and back to SEEDS */
    trk[0].engine = ENGI_PHYS2;
    eng_mem_claim(&trk[0]);
    memset(ENG_MEM(0), 0x5Au, 512u);
    trk[0].engine = ENGI_SEEDS;
    eng_mem_claim(&trk[0]);
    uint8_t *mbytes = (uint8_t *)ENG_MEM(0);
    int zero_ok = 1;
    for (i = 0; i < ENG_SEEDS.mem; i++) {
        if (mbytes[i] != 0u) { zero_ok = 0; break; }
    }
    check("ENG_MEM switch zeroes SEEDS state cleanly", zero_ok);
}

/* 5. All 80 Presets + Universal INIT Audio Sanity Audit */
static void test_all_80_presets_and_init(void)
{
    printf("=== 5. All 80 Presets + Universal INIT RMS/Peak Audit ===\n");
    uint32_t pi, b, i;
    int32_t blk[CTL];

    for (pi = 0; pi <= 80u; pi++) {
        const preset_t *pr;
        preset_t init_pr;
        if (pi < 80u) {
            pr = &SEEDS_PRESETS[pi];
            host_init_track(0, pr);
            seeds_apply_preset(0u, pi);
        } else {
            memset(&init_pr, 0, sizeof init_pr);
            init_pr.name = "INIT";
            for (i = 0; i < 8u; i++)
                init_pr.e[i] = (int8_t)ENG_SEEDS.edit[i].def;
            init_pr.env[0] = 0u;
            init_pr.env[1] = 64u;
            init_pr.env[2] = 127u;
            init_pr.env[3] = 40u;
            pr = &init_pr;
            host_init_universal(0);
            seeds_apply_preset(0u, 0xFFFFu);
        }

        uint32_t hold_s = (pr->env[0] > 30) ? 52920u : 26460u;
        uint32_t rel_s  = (pr->env[3] > 70) ? 66150u : 35280u;
        uint32_t hold_b = hold_s / CTL;
        uint32_t tot_b  = (hold_s + rel_s) / CTL;
        uint32_t nsmp   = tot_b * CTL;

        host_start_voice(&trk[0], 0, pr->mono ? 45u : 60u, 100u, 300u + pi);

        int nan_cnt = 0, clip_cnt = 0;
        double sum = 0.0, sq_hold = 0.0;
        float pk = 0.0f, tail_pk = 0.0f;

        for (b = 0; b < tot_b; b++) {
            if (b == hold_b) {
                trk[0].v[0].gate  = 0u;
                trk[0].v[0].stage = 3u;
            }
            vmod_t vm;
            memset(&vm, 0, sizeof vm);
            host_step_env(&trk[0], &trk[0].v[0], &vm);
            memset(blk, 0, sizeof blk);
            if (trk[0].v[0].active || vm.amp0 > 0)
                ENG_SEEDS.render(&trk[0], &trk[0].v[0], blk, CTL, &vm);
            for (i = 0; i < CTL; i++) {
                if (blk[i] > 32767 || blk[i] < -32768)
                    clip_cnt++;
                float x = (float)blk[i] * (1.0f / 32768.0f);
                if (!isfinite(x)) nan_cnt++;
                float ax = fabsf(x);
                if (ax > pk) pk = ax;
                sum += x;
                if (b < hold_b) sq_hold += (double)x * (double)x;
                if (b >= tot_b - 32u && ax > tail_pk) tail_pk = ax;
            }
        }
        float rms = (float)sqrt(sq_hold / (hold_b * CTL));
        float dc  = (float)(sum / nsmp);
        const char *cat_s = (pi < 80u) ? CAT_NAME[preset_cat(ENGI_SEEDS, pi)] : "INIT";
        int ok = (nan_cnt == 0) && (clip_cnt == 0) && (rms >= 0.045f && rms <= 0.300f) &&
                 (pk <= 0.85f) && (fabsf(dc) < 0.005f) && (tail_pk < 0.005f);
        printf("  #%02u %-16s [%-5s/%-5s]: rms=%.4f pk=%.4f dc=%.5f tail=%.5f nan=%d clip=%d %s\n",
               pi, pr->name, cat_s, N_SEEDS_TOPO[(uint8_t)pr->e[1] % SEEDS_TOPO_N],
               rms, pk, dc, tail_pk, nan_cnt, clip_cnt, ok ? "PASS" : "FAIL");
        check("preset/INIT audio sanity", ok);
    }
}

/* 6. Per-Preset Waypoint Profile, Trajectory & Distinctness Verification */
static void test_waypoint_profiles_and_expanded_presets(void)
{
    printf("=== 6. SEEDS_WP_PROFILES[80] & Expanded Preset Trajectory Checks ===\n");
    enum { NBLK = 300, NSMP = NBLK * CTL };
    static float buf_a[NSMP], buf_b[NSMP];
    uint32_t pi, pj, w, k, i;

    check("NELEM(SEEDS_WP_PROFILES) == 80", NELEM(SEEDS_WP_PROFILES) == 80u);

    int bounds_ok = 1;
    int exp_cfg_ok = 1;
    for (pi = 0u; pi < 80u; pi++) {
        seeds_apply_preset(0u, pi);
        const seeds_trk_cfg_t *sc = &seeds_trk_cfg[0];
        if (sc->wp_loop > 2u || sc->seed_env_mode >= SEEDS_ENV_N ||
            sc->seed_decay > 127u || sc->stereo_spread > 127u) {
            bounds_ok = 0;
        }
        for (w = 0u; w < 4u; w++) {
            if (sc->wp_ms[w] < 20u || sc->wp_ms[w] > 4000u)
                bounds_ok = 0;
            if (sc->wp[w].mod_depth < 0.0f || sc->wp[w].mod_depth > 1.5f ||
                sc->wp[w].color < 0.0f || sc->wp[w].color > 1.0f)
                bounds_ok = 0;
            for (k = 0u; k < SEEDS_OSC_N; k++) {
                if (sc->wp[w].ratio[k] < 0.125f || sc->wp[w].ratio[k] > 16.0f ||
                    sc->wp[w].amp[k] < 0.0f || sc->wp[w].amp[k] > 1.0f)
                    bounds_ok = 0;
            }
        }
        if (pi >= 48u && (!sc->custom_wp_en || !sc->wp_auto_traj))
            exp_cfg_ok = 0;
    }
    check("SEEDS_WP_PROFILES[0..79] fields within valid DSP bounds", bounds_ok);
    check("SEEDS_WP_PROFILES[48..79] enable custom_wp_en & wp_auto_traj", exp_cfg_ok);

    /* Ensure expanded presets 48..79 have pairwise-distinct waypoint profiles */
    int wp_unique_ok = 1;
    for (pi = 48u; pi < 80u && wp_unique_ok; pi++) {
        for (pj = pi + 1u; pj < 80u; pj++) {
            if (memcmp(SEEDS_WP_PROFILES[pi].wp, SEEDS_WP_PROFILES[pj].wp, sizeof(SEEDS_WP_PROFILES[pi].wp)) == 0 &&
                SEEDS_WP_PROFILES[pi].seed_env_mode == SEEDS_WP_PROFILES[pj].seed_env_mode &&
                SEEDS_WP_PROFILES[pi].wp_loop == SEEDS_WP_PROFILES[pj].wp_loop) {
                wp_unique_ok = 0;
                break;
            }
        }
    }
    check("SEEDS_WP_PROFILES[48..79] pairwise distinct custom waypoints", wp_unique_ok);

    /* Verify seeds_apply_preset() alters rendered audio vs fallback & between expanded presets */
    int audio_diff_ok = 1;
    for (pi = 48u; pi < 80u; pi++) {
        host_init_track(0, &SEEDS_PRESETS[pi]);
        seeds_apply_preset(0u, 0xFFFFu); /* fallback default waypoints */
        host_start_voice(&trk[0], 0, SEEDS_PRESETS[pi].mono ? 45u : 60u, 100u, 500u + pi);
        render_voice_blocks(&trk[0], 0, buf_a, NBLK);

        host_init_track(0, &SEEDS_PRESETS[pi]);
        seeds_apply_preset(0u, pi); /* custom preset waypoint profile */
        host_start_voice(&trk[0], 0, SEEDS_PRESETS[pi].mono ? 45u : 60u, 100u, 500u + pi);
        render_voice_blocks(&trk[0], 0, buf_b, NBLK);

        double dsq = 0.0;
        for (i = 0u; i < NSMP; i++) {
            double d = (double)buf_a[i] - (double)buf_b[i];
            dsq += d * d;
        }
        float dr = (float)sqrt(dsq / NSMP);
        if (dr <= 0.01f) {
            printf("  Preset #%02u custom waypoint diff too small: %.5f\n", pi, dr);
            audio_diff_ok = 0;
        }
    }
    check("seeds_apply_preset(48..79) produces distinct audio vs default waypoints", audio_diff_ok);

    /* Verify INIT slot (0xFFFF) resets custom_wp_en & wp_auto_traj */
    seeds_apply_preset(0u, 72u);
    check("preset 72 sets custom_wp_en == 1 & wp_auto_traj == 1",
          seeds_trk_cfg[0].custom_wp_en == 1u && seeds_trk_cfg[0].wp_auto_traj == 1u);
    seeds_apply_preset(0u, 0xFFFFu);
    check("INIT (0xFFFF) resets custom_wp_en == 0 & wp_auto_traj == 0",
          seeds_trk_cfg[0].custom_wp_en == 0u && seeds_trk_cfg[0].wp_auto_traj == 0u);
}

int main(void)
{
    test_firmware_parity();
    test_topo_and_wave();
    test_morph_continuity();
    test_16voice_polyphony();
    test_all_80_presets_and_init();
    test_waypoint_profiles_and_expanded_presets();

    printf("\nSUMMARY: %u passed, %u failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
