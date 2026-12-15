/* SPDX-License-Identifier: GPL-3.0-only
 * Export all 69 selectable engines and all factory presets from firmware/src/engines.c
 * and firmware/src/category.c into JSON on stdout.
 *
 * Build & run via: python tools/gen_factory_catalog.py
 */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _MSC_VER
#pragma section(".pool", read, write)
#endif
#ifndef __GNUC__
#define __attribute__(x)
#endif

#define memset felucca_memset
#define memcpy felucca_memcpy
#define memcmp felucca_memcmp
#include "felucca_tables.h"
#include "../firmware/bsp/chip/libc.c"
#undef memset
#undef memcpy
#undef memcmp

static struct { volatile uint32_t notes, buttons; } fm1_in;
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static uint32_t up_pat_count(void) { return 0u; }
static int ul_up_pat_read(uint32_t rank, uint32_t step, uint8_t *note, uint8_t *flags, char *name12)
{
    (void)rank; (void)step; (void)note; (void)flags; (void)name12;
    return 0;
}
#define SMP_USER_XIP(k) ((const uint8_t *)0)
static void ul_duck_hit(void) {}
static uint32_t beat_samples(void) { return 22050u; }
static uint32_t voices_busy(void) { return 0u; }

#include "../firmware/src/core.h"
#include "../firmware/src/engines.c"
#include "../firmware/src/category.c"

/* Stubs for Mutable Instruments / Neural C++ externs referenced by engine_t structs */
void mi_cld_init(void) {}
void mi_cld_clear(void) {}
void mi_cld_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n,
                    float a, float b, float c, float d, float e, float f, float g, int32_t h)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; }
void mi_bds_init(void) {}
void mi_bds_clear(void) {}
void mi_bds_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n,
                    float a, float b, float c, float d, float e, float f, float g, float h, int32_t k)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)k; }
void mi_wrp_reset(uint32_t ti) { (void)ti; }
void mi_wrp_process(uint32_t ti, int32_t ee, const int32_t *in, int32_t *om, int32_t *os,
                    uint32_t n, float a, float b, float c, float nm)
{ (void)ti; (void)ee; (void)in; (void)om; (void)os; (void)n; (void)a; (void)b; (void)c; (void)nm; }
void mi_wrp_vocoder_reset(uint32_t ti) { (void)ti; }
void mi_wrp_vocoder(uint32_t ti, const int32_t *c, const int32_t *m, int32_t *ol, int32_t *or_,
                    uint32_t n, float r, float f, float mg, float cg)
{ (void)ti; (void)c; (void)m; (void)ol; (void)or_; (void)n; (void)r; (void)f; (void)mg; (void)cg; }
void mi_bsv_init(void *mem) { (void)mem; }
void mi_bsv_render(void *mem, int32_t b, int32_t rm, float nm, float wp, float gs, float gsh,
                   float gd, float gw, int32_t fr, float *ol, float *or_, uint32_t n)
{ (void)mem; (void)b; (void)rm; (void)nm; (void)wp; (void)gs; (void)gsh; (void)gd; (void)gw; (void)fr; (void)ol; (void)or_; (void)n; }
void mi_bsv_rev_init(uint32_t p) { (void)p; }
void mi_bsv_rev_process(uint32_t p, float ra, float *il, float *ir, uint32_t n)
{ (void)p; (void)ra; (void)il; (void)ir; (void)n; }
unsigned mi_plx_size(int model) { (void)model; return 64u; }
int mi_plx_init(int model, void *mem, unsigned n) { (void)model; (void)mem; (void)n; return 0; }
void mi_plx_render(void *mem, const mi_plx_params_t *p, float *out, float *aux, unsigned n)
{ (void)mem; (void)p; (void)out; (void)aux; (void)n; }
unsigned mi_elx_size(void) { return 64u; }
void mi_elx_init(void *mem) { (void)mem; }
void mi_elx_render(void *mem, const mi_elx_params_t *q, int gate, float *out, unsigned n)
{ (void)mem; (void)q; (void)gate; (void)out; (void)n; }
unsigned mi_rgx_size(void) { return 64u; }
void mi_rgx_init(void *mem) { (void)mem; }
void mi_rgx_render(void *mem, const mi_rgx_params_t *p, float *out, float *aux, unsigned n)
{ (void)mem; (void)p; (void)out; (void)aux; (void)n; }
unsigned mi_brx_size(void) { return 64u; }
void mi_brx_init(void *mem) { (void)mem; }
void mi_brx_render(void *mem, const mi_brx_params_t *p, int16_t *out, unsigned n)
{ (void)mem; (void)p; (void)out; (void)n; }
unsigned ul_nddsp_size(void) { return 64u; }
void ul_nddsp_init(void *mem, float sr) { (void)mem; (void)sr; }
void ul_nddsp_render(void *mem, int model, float pitch, float timb, float morph, float gate, float *out, unsigned n)
{ (void)mem; (void)model; (void)pitch; (void)timb; (void)morph; (void)gate; (void)out; (void)n; }

/* Stubs for host symbols referenced inside engines.c */
static uint32_t smp_user_ready(uint32_t k) { (void)k; return 0u; }
static uint32_t smp_user_len(uint32_t k) { (void)k; return 0u; }
static uint8_t  smp_user_read(uint32_t k, uint32_t pos) { (void)k; (void)pos; return 0u; }
static void     smp_user_meta(uint32_t k, uint32_t *r, uint32_t *l, uint32_t *e) { (void)k; if (r)*r=0; if (l)*l=0; if (e)*e=0; }

static const char *family_for_rank(uint32_t rank)
{
    if (rank < 11u) return "Flagship Hybrid & Wavetable";
    if (rank < 25u) return "Virtual Analog & Classics";
    if (rank < 32u) return "FM, Phase & Chaos";
    if (rank < 45u) return "Physical Modeling, Keys & Organs";
    if (rank < 55u) return "Granular, Sampler & Vocoder";
    if (rank < 61u) return "Bio-Acoustic, Organic & Percussion";
    if (rank < 65u) return "Modular, AI & User WASM";
    return "Spectral & Experimental";
}

static void print_js_str(const char *s)
{
    putchar('"');
    if (s) {
        while (*s) {
            unsigned char c = (unsigned char)*s++;
            if (c == '"' || c == '\\') {
                putchar('\\');
                putchar((char)c);
            } else if (c >= 0x20u && c <= 0x7Eu) {
                putchar((char)c);
            } else {
                printf("\\u%04x", (unsigned)c);
            }
        }
    }
    putchar('"');
}

int main(void)
{
    uint32_t r, k, total_presets = 0u;
    static const char CAT1_CH[] = "?BLPUKDFO";

    for (r = 0u; r < NENG_SHOWN; r++) {
        uint32_t eid = ENGINE_ORDER[r];
        total_presets += ENGINES[eid]->npresets;
    }

    printf("{\"schema\":1,\"engine_count\":%u,\"preset_count\":%u,\"categories\":[",
           (unsigned)NENG_SHOWN, (unsigned)total_presets);
    for (k = 0u; k < CAT2_N; k++) {
        if (k) putchar(',');
        print_js_str(CAT2_NAME[k]);
    }
    printf("],\"engines\":[");
    for (r = 0u; r < NENG_SHOWN; r++) {
        uint32_t eid = ENGINE_ORDER[r];
        const engine_t *en = ENGINES[eid];
        if (r) putchar(',');
        printf("{\"id\":%u,\"name\":", (unsigned)eid);
        print_js_str(en->name);
        printf(",\"family\":");
        print_js_str(family_for_rank(r));
        printf(",\"rank\":%u,\"npresets\":%u}", (unsigned)r, (unsigned)en->npresets);
    }
    printf("],\"presets\":[");
    {
        int first = 1;
        for (r = 0u; r < NENG_SHOWN; r++) {
            uint32_t eid = ENGINE_ORDER[r];
            const engine_t *en = ENGINES[eid];
            const char *fam = family_for_rank(r);
            for (k = 0u; k < en->npresets; k++) {
                uint32_t c1 = preset_cat(eid, k);
                uint32_t c2 = preset_cat2(eid, k);
                char cat_str[2] = { c1 < 9u ? CAT1_CH[c1] : 'O', 0 };
                if (!first) putchar(',');
                first = 0;
                printf("{\"engine\":%u,\"engine_name\":", (unsigned)eid);
                print_js_str(en->name);
                printf(",\"family\":");
                print_js_str(fam);
                printf(",\"index\":%u,\"name\":", (unsigned)k);
                print_js_str(en->presets[k].name);
                printf(",\"cat\":");
                print_js_str(cat_str);
                printf(",\"cat2\":%u,\"cat_name\":", (unsigned)c2);
                print_js_str(CAT2_NAME[c2 < CAT2_N ? c2 : 0u]);
                putchar('}');
            }
        }
    }
    printf("]}\n");
    return 0;
}
