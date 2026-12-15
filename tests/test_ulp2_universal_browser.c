/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Batch 2B / v2.50 Universal ULP2/ULB2 Browser Verification:
 *   1. Real ULB2 & standalone ULP2 import via fs1_import_prst_blob_dedup() & fs1_lib_import_mem()
 *      from data_pack/presets/{SX_BRASS,SX_POLYSYNT,SX_SEQUENCE,SX_BASSES}.u2p (+ deduplication).
 *   2. fs1_lib_meta() retention of >12-char full_name, author, tags, rich cat2
 *      (CAT2_BRASS == 10, CAT2_POLY == 12, CAT2_SEQ == 13, not collapsed to PAD), has_smat, has_sx2p.
 *   3. Unified preset_all_pos() / preset_at() across all 70 internal engines + UP_SLOTS + external .u2p,
 *      LIST_N == 22 mode cycling, FIND queries matching >12-char full_name & author, and track apply
 *      preserving sound_name().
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

#define FELUCCA_OTA 1
#define FELUCCA_FLASH 0
#define FELUCCA_ID "FM-1_250"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v2.50"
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
static uint32_t host_ticks, host_pressed, host_notes;
static uint32_t fm1_ticks(void) { return host_ticks; }
static uint32_t fm1_input_edges(int x) { uint32_t p = host_pressed; (void)x; host_pressed = 0; return p; }
static uint32_t fm1_input_note_edges(void) { uint32_t n = host_notes; host_notes = 0; return n; }
static int32_t fm1_enc_take(uint32_t e) { (void)e; return 0; }
static void fm1_wdt_feed(void) {}
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}

static uint16_t host_screen[480 * 360];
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
#define ST_PAYLOAD_MAX 3840u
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
    int32_t warm[2 * CTL];
    set_engine_of(t, e);
    apply_preset_to(t, pi);
    t->engine = t->eng_req;
    mix_block(warm, CTL);
}

static uint32_t t_ok = 0u, t_fail = 0u;
static void check(const char *name, int cond)
{
    if (cond) {
        t_ok++;
    } else {
        t_fail++;
        printf("FAIL: %s\n", name);
    }
}

static void reset_host(void)
{
    uint32_t i;
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&ui, 0, sizeof ui);
    memset(&favorites, 0, sizeof favorites);
    memset(&settings, 0, sizeof settings);
    memset(&up_bank, 0, sizeof up_bank);
    memset(&fs1, 0, sizeof fs1);
    memset(lib_blob_pool, 0, sizeof lib_blob_pool);
    memset(trk_init_flag, 0, sizeof trk_init_flag);
    memset(trk_ext_lib, 0, sizeof trk_ext_lib);
    memset(ul_wt_cache, 0, sizeof ul_wt_cache);
    ul_wt_lru_clock = 0u;
    memset(&ul_ext, 0, sizeof ul_ext);
    ul_ext_ins2_normalize();
    memset(&fx, 0, sizeof fx);
    memset(&hl, 0, sizeof hl);
    memset(dly_buf, 0, sizeof dly_buf);
    memset(ins, 0, sizeof ins);
    memset(ins_ul, 0, sizeof ins_ul);
    memset(eng_mem, 0, sizeof eng_mem);
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);
    memset(br_find, 0, sizeof br_find);
    br_sort_az = 0u;
    br_sig = 0u;
    br_n = 0u;
    for (i = 0u; i < NTRK; i++)
        ul_sx2_reset(i);
    for (i = 0u; i < G_COUNT; i++) song.g[i] = GP[i].def;
    for (i = 0u; i < NTRK; i++) {
        track_defaults(&trk[i]);
        trk[i].p[P_LEVEL] = (i == 0u) ? 104 : 0;
    }
    song.g[G_BPM] = 120;
    song.master_q12 = MASTER_FULL;
    ul_mc.g13 = 8192;
    ul_duck_gain = 32768;
    ul_blk_id = 1u;
    settings_init();
    palette_set(UI_DEFAULT_INDEX);
}

static uint8_t *read_file_bytes(const char *path, uint32_t *out_len)
{
    FILE *fp = fopen(path, "rb");
    long sz;
    uint8_t *buf;
    if (!fp) {
        if (out_len) *out_len = 0u;
        return 0;
    }
    fseek(fp, 0, SEEK_END);
    sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (sz <= 0) {
        fclose(fp);
        if (out_len) *out_len = 0u;
        return 0;
    }
    buf = (uint8_t *)malloc((size_t)sz);
    if (!buf) {
        fclose(fp);
        if (out_len) *out_len = 0u;
        return 0;
    }
    if (fread(buf, 1u, (size_t)sz, fp) != (size_t)sz) {
        free(buf);
        fclose(fp);
        if (out_len) *out_len = 0u;
        return 0;
    }
    fclose(fp);
    if (out_len) *out_len = (uint32_t)sz;
    return buf;
}

static void set_find_query(const char *s)
{
    uint32_t i;
    memset(br_find, 0, sizeof br_find);
    for (i = 0u; i < 4u && s && s[i]; i++) {
        char c = br_up(s[i]);
        uint32_t j;
        for (j = 1u; j < BR_ALPHA_N; j++) {
            if (BR_ALPHA[j] == c) {
                br_find[i] = (uint8_t)j;
                break;
            }
        }
    }
    br_sig = 0u;
}

static void populate_user_slot0(void)
{
    up_rec_t *r;
    uint32_t i;
    up_bank[0].magic = UP_BANK_MAGIC;
    up_bank[0].rsize = sizeof(up_rec_t);
    up_bank[0].nslot = UP_PER_BANK;
    r = up_rec(0u);
    memset(r, 0, sizeof *r);
    r->used = UP_USED;
    r->ver = UP_VER;
    r->engine = 0u;
    r->np = P_COUNT;
    memcpy(r->name, "USRTEST0", 8u);
    for (i = 0u; i < P_COUNT; i++) {
        int16_t val = (i < P_E0) ? TP[i].def : ENGINES[0u]->edit[i - P_E0].def;
        up_set_value(r, i, val);
    }
    up_set_cat(r, CAT_LEAD);
    up_gen++;
}

int main(void)
{
    uint32_t len_br = 0u, len_po = 0u, len_sq = 0u, len_ba = 0u;
    uint8_t *buf_br, *buf_po, *buf_sq, *buf_ba;
    uint32_t total_after_one, add_br, add_po, add_sq, add_ba;
    uint32_t lib_n, i;
    int found_brass_long = 0, found_poly_long = 0, found_seq_long = 0, found_bass_long = 0;
    uint32_t brass_idx = 0xFFFFFFFFu, poly_idx = 0xFFFFFFFFu;

    printf("=== Batch 2B: Universal ULP2/ULB2 Preset & Browser Test ===\n");
    reset_host();

    buf_br = read_file_bytes("data_pack/presets/SX_BRASS.u2p", &len_br);
    buf_po = read_file_bytes("data_pack/presets/SX_POLYSYNT.u2p", &len_po);
    buf_sq = read_file_bytes("data_pack/presets/SX_SEQUENCE.u2p", &len_sq);
    buf_ba = read_file_bytes("data_pack/presets/SX_BASSES.u2p", &len_ba);

    check("Loaded all 4 .u2p bank files from data_pack/presets/",
          buf_br && len_br > 128u && buf_po && len_po > 128u &&
          buf_sq && len_sq > 128u && buf_ba && len_ba > 128u);
    if (!buf_br || !buf_po || !buf_sq || !buf_ba) {
        free(buf_br); free(buf_po); free(buf_sq); free(buf_ba);
        printf("RESULT: %u passed, %u failed\n", (unsigned)t_ok, (unsigned)t_fail);
        return 1;
    }

    /* 1. Extract & import single standalone ULP2 record from SX_BRASS.u2p via fs1_lib_import_mem */
    {
        ul_ulp2_hdr_t hdr;
        uint32_t rec0_len;
        uint32_t out_idx = 0xFFFFFFFFu;
        int rv;
        memcpy(&hdr, buf_br + 8u, sizeof hdr);
        rec0_len = (uint32_t)(sizeof(ul_ulp2_hdr_t) + sizeof(ul_ulp1_rec_t)) + hdr.payload_sz;
        rv = fs1_lib_import_mem(buf_br + 8u, rec0_len, "SX_BRASS_0", &out_idx);
        check("Standalone ULP2 import via fs1_lib_import_mem adds 1 record",
              rv == 1 && out_idx == 0u && fs1_lib_count() == 1u);
        total_after_one = fs1_lib_count();
    }

    /* 2. Import full ULB2 banks with deduplication */
    add_br = (uint32_t)fs1_import_prst_blob_dedup(buf_br, len_br, "SX_BRASS.u2p");
    check("SX_BRASS.u2p dedups first record and adds remaining 10",
          add_br == 10u && fs1_lib_count() == total_after_one + 10u);
    check("Re-importing SX_BRASS.u2p adds 0 duplicates",
          fs1_import_prst_blob_dedup(buf_br, len_br, "SX_BRASS.u2p") == 0 &&
          fs1_lib_import_mem(buf_br, len_br, "SX_BRASS.u2p", 0) == 0);

    add_po = (uint32_t)fs1_lib_import_mem(buf_po, len_po, "SX_POLYSYNT.u2p", 0);
    add_sq = (uint32_t)fs1_import_prst_blob_dedup(buf_sq, len_sq, "SX_SEQUENCE.u2p");
    add_ba = (uint32_t)fs1_lib_import_mem(buf_ba, len_ba, "SX_BASSES.u2p", 0);
    lib_n = fs1_lib_count();
    check("SX_POLYSYNT, SX_SEQUENCE, SX_BASSES imported cleanly",
          add_po > 90u && add_sq > 40u && add_ba > 50u && lib_n > 190u);

    /* 3. Verify fs1_lib_meta() metadata retention & rich CAT2 taxonomy */
    for (i = 0u; i < lib_n; i++) {
        const ul_lib_meta_t *m = fs1_lib_meta(i);
        if (!m) continue;
        if (strcmp(m->full_name, "Crisp noise brass") == 0) {
            found_brass_long = 1;
            brass_idx = i;
            check("SX_BRASS >12-char meta: author/tags/CAT2_BRASS/smat/sx2p",
                  strlen(m->full_name) > 12u &&
                  strcmp(m->author, "Claes") == 0 &&
                  m->tags[0] != '\0' &&
                  m->cat2 == CAT2_BRASS && CAT2_BRASS == 10u &&
                  m->cat2 != CAT2_PAD &&
                  m->has_smat == 1u && m->has_sx2p == 1u);
        } else if (strcmp(m->full_name, "Disturbing Resonance") == 0) {
            found_poly_long = 1;
            poly_idx = i;
            check("SX_POLYSYNT >12-char meta: author/tags/CAT2_POLY/smat/sx2p",
                  strlen(m->full_name) > 12u &&
                  strcmp(m->author, "Claes") == 0 &&
                  strcmp(m->tags, "Polysynth") == 0 &&
                  m->cat2 == CAT2_POLY && CAT2_POLY == 12u &&
                  m->cat2 != CAT2_PAD &&
                  m->has_smat == 1u && m->has_sx2p == 1u);
        } else if (strcmp(m->full_name, "Burial Ground") == 0) {
            found_seq_long = 1;
            check("SX_SEQUENCE >12-char meta: author/tags/CAT2_SEQ/smat/sx2p",
                  strlen(m->full_name) > 12u &&
                  strcmp(m->author, "Claes") == 0 &&
                  strcmp(m->tags, "Sequence") == 0 &&
                  m->cat2 == CAT2_SEQ && CAT2_SEQ == 13u &&
                  m->cat2 != CAT2_PAD &&
                  m->has_smat == 1u && m->has_sx2p == 1u);
        } else if (strcmp(m->full_name, "Distorted bass 01") == 0) {
            found_bass_long = 1;
            check("SX_BASSES >12-char meta: author/tags/CAT2_BASS/smat/sx2p",
                  strlen(m->full_name) > 12u &&
                  strcmp(m->author, "Claes") == 0 &&
                  strcmp(m->tags, "Bass") == 0 &&
                  m->cat2 == CAT2_BASS &&
                  m->has_smat == 1u && m->has_sx2p == 1u);
        }
    }
    check("Found all 4 expected >12-char named presets in fs1_lib_meta()",
          found_brass_long && found_poly_long && found_seq_long && found_bass_long);

    /* 4. Populate a user slot and check preset_all_pos() / preset_all_at() / preset_at() */
    populate_user_slot0();
    check("UP_SLOTS == 32 and up_count() == 1", UP_SLOTS == 32u && up_count() == 1u);

    {
        uint32_t all_tot = 0u, cur_pos;
        uint8_t seen_eng[NENGINES];
        uint32_t eng_cnt = 0u, up_seen = 0u, ext_seen = 0u;
        memset(seen_eng, 0, sizeof seen_eng);
        list_set(0u);
        set_find_query("");
        cur_pos = preset_all_pos(&all_tot);
        check("preset_all_pos() spans factory + UP_SLOTS + external .u2p",
              cur_pos < all_tot && all_tot > 2000u + lib_n);

        for (i = 0u; i < all_tot; i++) {
            uint32_t k = 0u;
            uint32_t e = preset_all_at(i, &k);
            if (e < NENGINES) {
                if (!seen_eng[e]) {
                    seen_eng[e] = 1u;
                    eng_cnt++;
                }
            } else if (e == NENGINES) {
                if (k < UP_SLOTS) up_seen++;
            } else if (e == NENGINES + 1u) {
                if (k < lib_n) ext_seen++;
            }
        }
        check("preset_all_at() covers all 72 consolidated engines + UP_SLOTS + external .u2p",
              eng_cnt == NENG_SHOWN && NENG_SHOWN == (72u + FELUCCA_FM4) &&
              up_seen == 1u && ext_seen == lib_n);
    }

    /* 5. Cycle cleanly through all LIST_N == 22 modes */
    check("LIST_N == 22", LIST_N == 22u);
    {
        uint32_t m, brass_cnt = 0u, poly_cnt = 0u, seq_cnt = 0u;
        int all_modes_ok = 1;
        for (m = 0u; m < LIST_N; m++) {
            uint32_t tot = 0u, pos, j;
            const char *nm;
            list_set(m);
            nm = list_name(m);
            if (list_mode() != m || !nm || !nm[0])
                all_modes_ok = 0;
            pos = preset_pos(&tot);
            if (pos > tot)
                all_modes_ok = 0;
            if (m >= 3u) {
                uint32_t exp_cat = LIST_CAT2_ORDER[m - 2u];
                for (j = 0u; j < tot; j++) {
                    uint32_t k = 0u, e = preset_at(j, &k);
                    if (sound_cat(e, k) != exp_cat)
                        all_modes_ok = 0;
                }
                if (exp_cat == CAT2_BRASS) brass_cnt = tot;
                if (exp_cat == CAT2_POLY)  poly_cnt = tot;
                if (exp_cat == CAT2_SEQ)   seq_cnt = tot;
            }
        }
        check("Cycling all 22 LIST_N modes succeeds with non-empty BRASS/POLY/SEQ",
              all_modes_ok && brass_cnt >= 10u && poly_cnt >= 50u && seq_cnt >= 40u);
        list_set(0u);
    }

    /* 6. FIND queries against >12-char full_name and author */
    {
        uint32_t tot_q = 0u, j;
        int matched_poly_tail = 0, matched_author = 0;
        list_set(0u);
        /* "Disturbing Resonance": 12-char base.name is "Disturbing R"; "RESO" is only in full_name */
        set_find_query("RESO");
        (void)preset_pos(&tot_q);
        for (j = 0u; j < tot_q; j++) {
            uint32_t k = 0u, e = preset_at(j, &k);
            if (e == NENGINES + 1u && k == poly_idx)
                matched_poly_tail = 1;
        }
        check("FIND 'RESO' matches >12-char full_name ('Disturbing Resonance')",
              tot_q > 0u && matched_poly_tail == 1);

        /* "CLAE" matches author "Claes" on external ULP2 presets (not in preset name "Buggy Brass") */
        set_find_query("CLAE");
        (void)preset_pos(&tot_q);
        for (j = 0u; j < tot_q; j++) {
            uint32_t k = 0u, e = preset_at(j, &k);
            if (e == NENGINES + 1u && k == brass_idx)
                matched_author = 1;
        }
        check("FIND 'CLAE' matches ULP2 author 'Claes'",
              tot_q >= 100u && matched_author == 1);
        set_find_query("");
    }

    /* 7. Apply external ULP2 preset onto track 0 and verify sound_name() + preset_all_pos() */
    if (brass_idx != 0xFFFFFFFFu) {
        uint32_t all_tot = 0u, target_pos = 0xFFFFFFFFu, cur_pos;
        char sn[UL_PNAME_MAX];
        list_set(0u);
        set_find_query("");
        (void)preset_pos(&all_tot);
        for (i = 0u; i < all_tot; i++) {
            uint32_t k = 0u, e = preset_at(i, &k);
            if (e == NENGINES + 1u && k == brass_idx) {
                target_pos = i;
                break;
            }
        }
        check("Located external ULP2 'Crisp noise brass' in unified preset list", target_pos < all_tot);
        if (target_pos < all_tot) {
            preset_go(target_pos);
            cur_pos = preset_all_pos(&all_tot);
            sound_name(&trk[0], sn);
            check("Applying external ULP2 sets ENGI_SURGE, ext_lib_of, preset_all_pos & sound_name",
                  trk[0].eng_req == ENGI_SURGE &&
                  ext_lib_of(&trk[0]) == brass_idx &&
                  cur_pos == target_pos &&
                  strcmp(sn, "Crisp noise brass") == 0);
        }
    }

    free(buf_br);
    free(buf_po);
    free(buf_sq);
    free(buf_ba);

    printf("RESULT: %u passed, %u failed\n", (unsigned)t_ok, (unsigned)t_fail);
    return t_fail ? 1 : 0;
}
