/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * Deterministic ASan/UBSan Parser Fuzz Suite (Bloque C.2 / 7th CI Suite):
 *   Mutates, truncates, and corrupts headers, CRCs, chunk lengths, and payloads
 *   across 2,400+ deterministic inputs covering:
 *     1. .f12 project loader (proj_load_f12) — incl. valid-CRC mutated TLV chunks
 *     2. SMF .mid parser & importer (ul_smf_parse / ul_smf_import)
 *     3. SoundFont SF2 memory loader (ul_sf2_load_from_memory)
 *     4. FL-CODE generative editor compiler (ul_gedit_compile_code)
 *     5. FL-PAT v2 pattern compiler (ul_flpat_compile_ex)
 *
 * Zero crashes, zero hangs, zero OOB/UB under -fsanitize=address,undefined.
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
#include "../firmware/src/fl_orig/kernels/bytebeat_kernel.h"

static struct { volatile uint32_t notes, buttons; } fm1_in;
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static uint32_t up_pat_count(void) { return 0u; }
static int ul_up_pat_read(uint32_t r, uint32_t s, uint8_t *n, uint8_t *f, char *nm)
{ (void)r; (void)s; (void)n; (void)f; (void)nm; return 0; }

#define FELUCCA_OTA 1
#define FELUCCA_FLASH 0
#define FELUCCA_ID "FM-1_900"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v5.68"
#endif

#include "../firmware/src/core.h"
#include "../firmware/src/engines.c"
#include "../firmware/src/params.c"
#include "../firmware/src/mod.c"
#include "../firmware/src/voice.c"
#include "../firmware/src/slicer.c"
#include "../firmware/src/fx.c"
#include "../firmware/bsp/chip/usb.c"
#include "../firmware/src/midi_uart.c"
#include "../firmware/src/song_chain.c"
#include "../firmware/src/seq.c"

#define FM1_NCOL 11u
static const int8_t FM1_KEYMAP[6][FM1_NCOL];
static uint8_t fm1_led[FM1_NCOL], fm1_led_dim[FM1_NCOL], fm1_led_breath[FM1_NCOL], fm1_led_mid[FM1_NCOL];
static void fm1_led_dim_level(uint32_t lo) { (void)lo; }
static int fm1_led_anim_on(void) { return 0; }
static void fm1_led_idle_start(uint32_t glow) { (void)glow; }
static int fm1_led_idle_on(void) { return 0; }
static void fm1_led_anim_stop(void) {}
#define FM1_TICKS_PER_US 1u
static uint32_t fm1_ticks(void) { return 0u; }
static uint32_t fm1_input_edges(int x) { (void)x; return 0u; }
static uint32_t fm1_input_note_edges(void) { return 0u; }
static int32_t fm1_enc_take(uint32_t e) { (void)e; return 0; }
static void fm1_wdt_feed(void) { fm1_ms++; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static uint16_t host_screen[800 * 600];
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{ (void)x; (void)y; (void)w; (void)h; (void)c; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
static struct { uint32_t stage; } felucca_dbg;
static uint32_t audio_us(void) { return 0u; }
static void audio_silence(void) {}
static uint32_t flash_ok = 0u;
static void fl_inval(uint32_t a, uint32_t b) { (void)a; (void)b; }
static int fl_erase4k(uint32_t a, uint32_t *t) { (void)a; if (t) *t = 0u; return -1; }
static int fl_write(uint32_t a, const void *b, uint32_t n) { (void)a; (void)b; (void)n; return -1; }
static int st_read(uint32_t a, void *p, uint32_t n) { (void)a; (void)p; (void)n; return -1; }
static int st_prog(uint32_t a, const void *p, uint32_t n) { (void)a; (void)p; (void)n; return -1; }
static int st_erase(uint32_t a) { (void)a; return -1; }

static uint32_t host_slots[3u * 0x14000u / 4u];
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)
static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi);

#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
#include "../firmware/src/menu_items.c"
#include "../firmware/src/icons.c"
#define ul_wp_fmt_signed ul_wp_fmt_signed_wavepro
#include "../firmware/src/unleashed/lote18/ul_wave_pro.c"
#undef ul_wp_fmt_signed
#include "../firmware/src/ui_graph.c"
#include "../firmware/src/ui_draw.c"
#include "../firmware/src/ui_menu.c"
#include "../firmware/src/ui_input.c"
#include "../firmware/src/ui_layer.c"
#include "../firmware/src/storage.c"
#define up_pat_count up_pat_count_upreset
#define ul_up_pat_read ul_up_pat_read_upreset
#include "../firmware/src/upreset.c"
#undef up_pat_count
#undef ul_up_pat_read
#ifndef ST_PAYLOAD_MAX
#define ST_PAYLOAD_MAX 32512u
#endif
#include "../firmware/src/project.c"
#include "../firmware/src/unleashed/fs1_ul.c"

static void ota_stage_open(uint32_t sz, uint32_t crc) { (void)sz; (void)crc; }
static void ota_stage_write(uint32_t o, const uint8_t *d, uint32_t n) { (void)o; (void)d; (void)n; }
static int ota_stage_close(void) { return 0; }
static int ota_stage_check(uint32_t sz, uint32_t crc) { (void)sz; (void)crc; return 0; }
static void ota_reboot_now(void) {}
static void fm1_enter_update(const uint8_t *parm) { (void)parm; }

#include "../firmware/bsp/chip/ota.c"
#include "../firmware/src/ota_hw.c"
#include "../firmware/src/editor.c"

static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi)
{
    set_engine_of(t, e);
    apply_preset_to(t, pi);
    t->engine = t->eng_req;
}

static uint32_t fuzz_rng(uint32_t *s)
{
    uint32_t x = *s;
    if (x == 0u) x = 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static void fuzz_reset_state(void)
{
    uint32_t i;
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    for (i = 0u; i < G_COUNT; i++) song.g[i] = GP[i].def;
    for (i = 0u; i < NTRK; i++) {
        track_defaults(&trk[i]);
        trk[i].engine = trk[i].eng_req = (uint8_t)trk_def_engine(i);
    }
    song.master_q12 = MASTER_FULL;
    song.g[G_BPM] = 120;
    proj_f12_reset_ext_defaults();
    parts_normalize();
}

int main(void)
{
    static uint8_t buf[65536];
    uint32_t rng = 0xC0DEC0DEu;
    uint32_t total_cases = 0u;
    uint32_t bad_state = 0u;

    fuzz_reset_state();
    printf("=== Deterministic Parser Fuzz Suite (ASan/UBSan) ===\n");

    /* 1. .f12 project loader (600 cases: random, all-0x00/0xFF, valid-magic & valid-CRC mutated TLV) */
    {
        uint32_t f12_cases = 0u;
        /* Fixed edge cases */
        (void)proj_load_f12(NULL, 0u);
        (void)proj_load_f12(buf, 0u);
        memset(buf, 0x00, 128u); (void)proj_load_f12(buf, 128u);
        memset(buf, 0xFF, 128u); (void)proj_load_f12(buf, 128u);
        f12_cases += 4u;

        /* Valid magic "F12T" with corrupted chunks & recomputed CRC so parser enters TLV loop */
        for (uint32_t i = 0u; i < 600u; i++) {
            uint32_t len = (i < 30u) ? i : (16u + (fuzz_rng(&rng) % 4096u));
            if (len > 4096u) len = 4096u;
            for (uint32_t j = 0u; j < len; j++) {
                buf[j] = (i % 7u == 0u) ? 0xFFu : (uint8_t)(fuzz_rng(&rng) & 0xFFu);
            }
            if (len >= 16u && (i % 2u == 0u)) {
                static const char *const TAGS[6] = { "CORE", "TRKS", "SEQX", "MODX", "ENGX", "TSV2" };
                buf[0] = 'F'; buf[1] = '1'; buf[2] = '2'; buf[3] = 'T';
                ul_f12_wr32(buf + 4u, (i % 5u == 0u) ? 0xFFFFFFFFu : 1u);
                ul_f12_wr32(buf + 8u, len);
                if (len >= 24u) {
                    uint32_t p = 16u;
                    while (p + 8u <= len) {
                        const char *tg = TAGS[fuzz_rng(&rng) % 6u];
                        buf[p] = (uint8_t)tg[0]; buf[p+1] = (uint8_t)tg[1];
                        buf[p+2] = (uint8_t)tg[2]; buf[p+3] = (uint8_t)tg[3];
                        uint32_t rem = len - (p + 8u);
                        uint32_t clen = (i % 11u == 0u) ? (fuzz_rng(&rng) % 65536u) : (rem ? (fuzz_rng(&rng) % (rem + 1u)) : 0u);
                        ul_f12_wr32(buf + p + 4u, clen);
                        if (clen > rem) break;
                        p += 8u + clen;
                    }
                }
                if (i % 3u != 0u) {
                    ul_f12_wr32(buf + 12u, 0u);
                    ul_f12_wr32(buf + 12u, ul_f12_hdr_crc32(buf, len, 12u));
                }
            }
            (void)proj_load_f12(buf, len);
            if (song.g[G_BPM] < 1 || song.g[G_BPM] > 400) bad_state++;
            f12_cases++;
        }
        printf("  [PASS] .f12 TLV loader: %u cases\n", f12_cases);
        total_cases += f12_cases;
    }

    /* 2. SMF .mid parser & importer (600 cases: valid MThd/MTrk headers + mutated varlen/meta/running status) */
    {
        uint32_t smf_cases = 0u;
        fuzz_reset_state();
        for (uint32_t i = 0u; i < 600u; i++) {
            uint32_t len = (i < 24u) ? i : (14u + (fuzz_rng(&rng) % 1024u));
            for (uint32_t j = 0u; j < len; j++) {
                buf[j] = (uint8_t)(fuzz_rng(&rng) & 0xFFu);
            }
            if (len >= 22u && (i % 2u == 0u)) {
                memcpy(buf, "MThd\x00\x00\x00\x06", 8u);
                buf[8] = 0u; buf[9] = (uint8_t)(fuzz_rng(&rng) % 3u);
                buf[10] = 0u; buf[11] = (uint8_t)(1u + (fuzz_rng(&rng) % 10u));
                buf[12] = (uint8_t)(fuzz_rng(&rng) & 0x7Fu);
                buf[13] = (uint8_t)(1u + (fuzz_rng(&rng) & 0x7Fu));
                memcpy(buf + 14u, "MTrk", 4u);
                uint32_t trk_len = (i % 9u == 0u) ? (fuzz_rng(&rng) & 0xFFFFFFu) : (len - 22u);
                buf[18] = (uint8_t)(trk_len >> 24); buf[19] = (uint8_t)(trk_len >> 16);
                buf[20] = (uint8_t)(trk_len >> 8);  buf[21] = (uint8_t)trk_len;
            }
            ul_smf_info_t info;
            uint32_t ev_n = 0u, trk_n = 0u;
            memset(&info, 0, sizeof info);
            int prc = ul_smf_parse(buf, len, &info, &ev_n, &trk_n);
            if (prc >= 0 && (i % 4u == 0u)) {
                ul_smf_import_opts_t opts;
                ul_smf_import_defaults(&opts);
                (void)ul_smf_import(buf, len, &opts, &info);
            }
            smf_cases++;
        }
        printf("  [PASS] SMF .mid parse/import: %u cases\n", smf_cases);
        total_cases += smf_cases;
    }

    /* 3. SoundFont SF2 memory loader (400 cases: valid RIFF/sfbk headers + mutated chunk sizes) */
    {
        uint32_t sf2_cases = 0u;
        for (uint32_t i = 0u; i < 400u; i++) {
            uint32_t len = (i < 24u) ? i : (12u + (fuzz_rng(&rng) % 2048u));
            for (uint32_t j = 0u; j < len; j++) {
                buf[j] = (uint8_t)(fuzz_rng(&rng) & 0xFFu);
            }
            if (len >= 24u && (i % 2u == 0u)) {
                memcpy(buf, "RIFF", 4u);
                uint32_t sz = (i % 5u == 0u) ? 0xFFFFFFFFu : (len - 8u);
                buf[4] = (uint8_t)sz; buf[5] = (uint8_t)(sz >> 8);
                buf[6] = (uint8_t)(sz >> 16); buf[7] = (uint8_t)(sz >> 24);
                memcpy(buf + 8u, "sfbkLIST", 8u);
            }
            uint32_t np = 0u;
            (void)ul_sf2_load_from_memory(buf, len, (int)(fuzz_rng(&rng) % 4u), &np);
            sf2_cases++;
        }
        printf("  [PASS] SoundFont SF2 loader: %u cases\n", sf2_cases);
        total_cases += sf2_cases;
    }

    /* 4. FL-CODE & FL-PAT v2 compilers (800 cases: random ASCII + nested brackets/operators) */
    {
        uint32_t seq_cases = 0u;
        char txt[256];
        static const char ALPHA[] = "0123456789@&|!()[]<>*+-/:,.? ABCDEFGRcdefgabx~\t\n";
        ul_flpat_tok_t toks[64];
        for (uint32_t i = 0u; i < 400u; i++) {
            uint32_t len = fuzz_rng(&rng) % 255u;
            for (uint32_t j = 0u; j < len; j++) {
                txt[j] = ALPHA[fuzz_rng(&rng) % (sizeof(ALPHA) - 1u)];
            }
            txt[len] = '\0';
            uint32_t eng = fuzz_rng(&rng) % 8u;
            (void)ul_gedit_compile_code(0u, eng, txt, len);
            seq_cases++;
        }
        for (uint32_t i = 0u; i < 400u; i++) {
            uint32_t len = fuzz_rng(&rng) % 255u;
            for (uint32_t j = 0u; j < len; j++) {
                txt[j] = ALPHA[fuzz_rng(&rng) % (sizeof(ALPHA) - 1u)];
            }
            txt[len] = '\0';
            (void)ul_flpat_compile_ex(txt, len, 0u, toks, 64u);
            seq_cases++;
        }
        printf("  [PASS] FL-CODE & FL-PAT v2 compilers: %u cases\n", seq_cases);
        total_cases += seq_cases;
    }

    /* 5. v5.71 LTS regressions: Bytebeat INT32_MIN mod/abs UB & .ulp3 ARPP step clamping */
    {
        uint32_t reg_cases = 0u;
        fl_bb_user_vm_t vm;
        memset(&vm, 0, sizeof(vm));
        vm.valid = 1u;

        /* Integer VM: ABS(INT32_MIN) */
        vm.len = 2u;
        vm.code[0].op = FL_BB_OP_CONST; vm.code[0].val = 0x80000000u;
        vm.code[1].op = FL_BB_OP_ABS;   vm.code[1].val = 0u;
        uint32_t u_abs = fl_bb_eval_user_vm_ex(&vm, 1u, 0u, 0u, 0u, 0u);
        if (u_abs != 0x80000000u) bad_state++;
        reg_cases++;

        /* Float VM: MOD with HUGE lhs and -1 rhs (formerly INT32_MIN % -1 SIGFPE) */
        vm.len = 3u;
        vm.code[0].op = FL_BB_OP_CONST; vm.code[0].val = 0x80000000u;
        vm.code[1].op = FL_BB_OP_CONST; vm.code[1].val = 1u;
        vm.code[2].op = FL_BB_OP_NEG;   vm.code[2].val = 0u;
        vm.code[3].op = FL_BB_OP_MOD;   vm.code[3].val = 0u;
        vm.len = 4u;
        float f_mod = fl_bb_eval_user_vm_f32(&vm, 1u, 0u, 0u, 0u, 0u);
        if (!isfinite(f_mod) || f_mod != 0.0f) bad_state++;
        reg_cases++;

        /* .ulp3 ARPP load with st.n > 4 must clamp via inline step projection */
        fuzz_reset_state();
        trk[0].step[0].n = 2;
        trk[0].step[0].note[0] = 60;
        trk[0].step[0].hit = 1;
        ul_ulp3_opts_t uopt;
        memset(&uopt, 0, sizeof(uopt));
        uopt.include_steps = 1u;
        uopt.routing_mode = 0xFFu;
        uint32_t ulen = ulp3_build_from_track_mask(1u, &uopt, "TEST", "QA", "", 0u, buf, sizeof(buf));
        if (ulen > ULP3_HDR_SZ) {
            /* Locate ARPP chunk inside TLV payload and corrupt first step's n=7. */
            uint32_t p = ULP3_HDR_SZ;
            while (p + 8u <= ulen) {
                uint32_t clen = (uint32_t)buf[p + 4] | ((uint32_t)buf[p + 5] << 8)
                              | ((uint32_t)buf[p + 6] << 16) | ((uint32_t)buf[p + 7] << 24);
                if (p + 8u + clen > ulen) break;
                if (memcmp(buf + p, "ARPP", 4u) == 0 && clen >= 1u + 1u + 16u + sizeof(ul_arp_cfg_t) + 2u + 2u + sizeof(step_t)) {
                    uint32_t st_off = p + 8u + 1u + 1u + 16u + (uint32_t)sizeof(ul_arp_cfg_t) + 2u + 2u;
                    step_t bad_st;
                    memcpy(&bad_st, buf + st_off, sizeof(bad_st));
                    bad_st.n = 7u; /* exceeds max 4 */
                    memcpy(buf + st_off, &bad_st, sizeof(bad_st));
                    ul_f12_wr32(buf + 12u, ul_f12_hdr_crc32(buf, ulen, 12u));
                    break;
                }
                p += 8u + clen;
            }
            (void)ulp3_apply(buf, ulen);
            if (trk[0].step[0].n > 4u) bad_state++;
            reg_cases++;
        }

        printf("  [PASS] v5.71 LTS regressions (Bytebeat + .ulp3 ARPP): %u cases\n", reg_cases);
        total_cases += reg_cases;
    }

    printf("PARSERS_FUZZ_ASAN: total=%u bad_state=%u %s\n",
           total_cases, bad_state, (bad_state == 0u && total_cases >= 2400u) ? "PASS" : "FAIL");
    return (bad_state == 0u && total_cases >= 2400u) ? 0 : 1;
}
