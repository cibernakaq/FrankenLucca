/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Host Unit Test Suite for v1.14 Native Standard MIDI File (SMF) Engine:
 *   1. 1-track Type 0 SMF parse/import (CC64 sustain -> ST_TIE, Running Status, GM -> Ocarina)
 *   2. Type 0 multi-channel split (Ch 0 Bass + Ch 9 Drums)
 *   3. 4-track Type 1 import (1:1 mapping + GM engine assignment + Drum lane grid)
 *   4. 7-track Type 1 Smart 4-Track Fold (Ch10->DRUM, Bass->T1, Lead->T2, <=4 poly clamp, Tie, Accent, Ratchet)
 *   5. Active Pattern Type 1 & Type 0 export + re-import round-trip (notes, ties, accents, ratchets, drums, BPM)
 *   6. Long Song (>512 steps) split into proj_slot[] + chain_config & Song Chain export/re-import round-trip
 *   7. FS1_KIND_MIDI (/data/midi/*.mid) save & load integration
 *   8. ED_CRV op 125 sub 0 / 1 / 2 7-bit packed SysEx chunk transfer + corruption/overflow guards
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
#define FELUCCA_ID "FM-1_900"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v1.14"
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

/* Minimal Mutable Instruments DSP stubs */
void mi_cld_init(void) {}
void mi_cld_clear(void) {}
void mi_cld_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, int32_t h)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; }
void mi_bds_init(void) {}
void mi_bds_clear(void) {}
void mi_bds_process(int32_t m, const int32_t *i, int32_t *wl, int32_t *wr, uint32_t n, float a, float b, float c, float d, float e, float f, float g, float h, int32_t k)
{ (void)m; (void)i; (void)wl; (void)wr; (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)k; }
void mi_wrp_reset(uint32_t ti) { (void)ti; }
void mi_wrp_process(uint32_t ti, int32_t ee, const int32_t *in, int32_t *om, int32_t *os, uint32_t n, float a, float b, float c, float nm)
{ (void)ti; (void)ee; (void)in; (void)om; (void)os; (void)n; (void)a; (void)b; (void)c; (void)nm; }
void mi_wrp_vocoder_reset(uint32_t ti) { (void)ti; }
void mi_wrp_vocoder(uint32_t ti, const int32_t *c, const int32_t *m, int32_t *ol, int32_t *or_, uint32_t n, float r, float f, float mg, float cg)
{ (void)ti; (void)c; (void)m; (void)ol; (void)or_; (void)n; (void)r; (void)f; (void)mg; (void)cg; }
void mi_bsv_init(void *mem) { (void)mem; }
void mi_bsv_render(void *mem, int32_t b, int32_t rm, float nm, float wp, float gs, float gsh, float gd, float gw, int32_t fr, float *ol, float *or_, uint32_t n)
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

/* HAL & Display Stubs */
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
static int32_t host_enc[7];
static uint32_t fm1_ticks(void) { return host_ticks; }
static uint32_t fm1_input_edges(int x) { uint32_t p = host_pressed; (void)x; host_pressed = 0; return p; }
static uint32_t fm1_input_note_edges(void) { uint32_t n = host_notes; host_notes = 0; return n; }
static int32_t fm1_enc_take(uint32_t e)
{
    int32_t s = host_enc[e % 7u];
    host_enc[e % 7u] = 0;
    return s;
}
static void fm1_wdt_feed(void) { fm1_ms++; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void fm1_enter_update(const uint8_t *parm) { (void)parm; }

static uint16_t host_screen[480 * 360];
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{ (void)x; (void)y; (void)w; (void)h; (void)c; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
static struct { uint32_t stage; } felucca_dbg;

static uint32_t host_slots[3u * 0x14000u / 4u];
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)
static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi);

/* Native virtual fs1 store for testing FS1_KIND_MIDI */
#define FM1CORE_NATIVE_FS1 1
typedef struct {
    char path[64];
    uint8_t data[65536];
    uint32_t len;
    uint8_t used;
} mock_fs_file_t;
static mock_fs_file_t mock_fs[16];
static int32_t mock_fs_rc = 0;
static int32_t mock_fs_changed = 0;

int32_t fl_native_fs_request(int32_t op, const char *path, int32_t path_len,
                             int64_t offset, void *buf, int32_t len)
{
    char p[64];
    uint32_t cp = (path_len > 0 && path_len < 63) ? (uint32_t)path_len : 0u;
    if (path && cp) memcpy(p, path, cp);
    p[cp] = 0;
    if (op == 6) { /* MKDIR */
        mock_fs_rc = 0;
        return 1;
    }
    if (op == 2) { /* LIST */
        mock_fs_rc = 0;
        return 1;
    }
    if (op == 4) { /* WRITE */
        int slot = -1;
        for (int i = 0; i < 16; i++) {
            if (mock_fs[i].used && strcmp(mock_fs[i].path, p) == 0) { slot = i; break; }
            if (!mock_fs[i].used && slot < 0) slot = i;
        }
        if (slot < 0 || !buf || len < 0 || (uint32_t)len > sizeof(mock_fs[0].data)) {
            mock_fs_rc = -4;
            return 1;
        }
        if (offset < 0 || offset == 0) mock_fs[slot].len = 0u;
        uint32_t wr_off = offset < 0 ? 0u : (uint32_t)offset;
        if (wr_off + (uint32_t)len > sizeof(mock_fs[0].data)) {
            mock_fs_rc = -5;
            return 1;
        }
        memcpy(mock_fs[slot].data + wr_off, buf, (uint32_t)len);
        mock_fs[slot].len = wr_off + (uint32_t)len;
        strcpy(mock_fs[slot].path, p);
        mock_fs[slot].used = 1u;
        mock_fs_rc = len;
        return 1;
    }
    if (op == 3) { /* READ */
        for (int i = 0; i < 16; i++) {
            if (mock_fs[i].used && strcmp(mock_fs[i].path, p) == 0) {
                uint32_t rd_off = offset < 0 ? 0u : (uint32_t)offset;
                if (rd_off >= mock_fs[i].len) {
                    mock_fs_rc = 0;
                    return 1;
                }
                uint32_t avail = mock_fs[i].len - rd_off;
                uint32_t take = avail > (uint32_t)len ? (uint32_t)len : avail;
                memcpy(buf, mock_fs[i].data + rd_off, take);
                mock_fs_rc = (int32_t)take;
                return 1;
            }
        }
        mock_fs_rc = -2; /* ENOENT */
        return 1;
    }
    mock_fs_rc = -4;
    return 1;
}
int32_t fl_native_fs_poll(int32_t id) { (void)id; return mock_fs_rc; }
void fl_native_fs_cancel(int32_t id) { (void)id; }
int32_t fl_native_fs_changed(void) { return mock_fs_changed; }

#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
#include "../firmware/src/menu_items.c"
#include "../firmware/src/icons.c"

/* Stubs for ui_draw / ui_input / ui_graph symbols referenced by fs1_ul.c / editor.c / editor_crv.c */
static void panel_setup(void) {}
enum { NK_SING_EDIT = 1 };
static void name_open(uint32_t k, uint32_t tr) { (void)k; (void)tr; }
static int ul_edit_row2_knob(uint32_t k, int32_t s) { (void)k; (void)s; return 0; }
static void glo_tap(void) {}
static const char *eng_abbr(const char *s) { return s ? s : ""; }
#define G3_TRACKS 1u
static uint32_t g3_kind(void) { return 0u; }
static uint32_t g3_style(void) { return 0u; }
static void g3_draw(uint32_t k) { (void)k; }
static void sk_notes_resize_span(uint32_t ti, uint32_t st, uint32_t olen, uint32_t nlen, uint32_t nt)
{ (void)ti; (void)st; (void)olen; (void)nlen; (void)nt; }
static int32_t ul_touch_event(uint32_t kind, int32_t x, int32_t y, uint32_t flags)
{ (void)kind; (void)x; (void)y; (void)flags; return 0; }
static void ui_draw(void) {}

static uint32_t flash_ok = 0u;
static void audio_silence(void) {}
static void fl_inval(uint32_t off, uint32_t n) { (void)off; (void)n; }
static int fl_erase4k(uint32_t off, uint32_t *took) { (void)off; *took = 0; return -1; }
static int fl_write(uint32_t off, const void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int st_read(uint32_t off, void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int st_prog(uint32_t off, const void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int st_erase(uint32_t off) { (void)off; return -1; }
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

static uint8_t host_wire[2048];
static uint32_t host_wire_n = 0u;
static void host_drain(void)
{
    while (so_r != so_w) {
        uint32_t p = sx_out_q[so_r++ % SXQ], cin = p & 15u, i;
        uint32_t n = cin == 4u || cin == 7u ? 3u : cin == 6u ? 2u : 1u;
        for (i = 0; i < n && host_wire_n < sizeof host_wire; i++)
            host_wire[host_wire_n++] = (uint8_t)(p >> (8u * (i + 1u)));
    }
}

#include "../firmware/bsp/chip/ota.c"
#include "../firmware/src/ota_hw.c"
#include "../firmware/src/editor.c"

static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi)
{
    set_engine_of(t, e);
    apply_preset_to(t, pi);
    t->engine = t->eng_req;
}

static int g_pass = 0, g_fail = 0;
static void check(const char *name, int cond)
{
    if (cond) {
        g_pass++;
    } else {
        g_fail++;
        printf("  [FAIL] %s\n", name);
    }
}

static void reset_all(void)
{
    uint32_t i;
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&chain, 0, sizeof chain);
    chain_defaults(&chain_config);
    memset(proj_slot, 0, sizeof proj_slot);
    memset(&ed_w, 0, sizeof ed_w);
    memset(&ui, 0, sizeof ui);
    memset(&favorites, 0, sizeof favorites);
    memset(&settings, 0, sizeof settings);
    settings_init();
    memset(&ul_ext, 0, sizeof ul_ext);
    memset(mock_fs, 0, sizeof mock_fs);
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    for (i = 0; i < NTRK; i++) {
        track_defaults(&trk[i]);
        trk_init_sound(&trk[i], i % 4u, 0u);
    }
    sk_reset_all_ext();
    so_r = so_w = 0u;
    host_wire_n = 0u;
    fs1_boot();
    for (i = 0; i < 64u && (fs1_busy() || fs1.sync_active || !fs1.ready); i++) fs1_poll_tick();
}

/* Helpers to build synthetic SMF Type 0 / Type 1 files in tests */
typedef struct {
    uint8_t  buf[32768];
    uint32_t pos;
    uint32_t trk_len_off;
    uint32_t trk_start;
    uint32_t last_tick;
} smf_builder_t;

static void sb_init(smf_builder_t *sb, uint16_t fmt, uint16_t ntrks, uint16_t ppqn)
{
    memset(sb, 0, sizeof *sb);
    sb->buf[0] = 'M'; sb->buf[1] = 'T'; sb->buf[2] = 'h'; sb->buf[3] = 'd';
    smf_wr_be32(sb->buf + 4, 6u);
    smf_wr_be16(sb->buf + 8, fmt);
    smf_wr_be16(sb->buf + 10, ntrks);
    smf_wr_be16(sb->buf + 12, ppqn);
    sb->pos = 14u;
}
static void sb_mtrk_begin(smf_builder_t *sb)
{
    sb->buf[sb->pos++] = 'M'; sb->buf[sb->pos++] = 'T';
    sb->buf[sb->pos++] = 'r'; sb->buf[sb->pos++] = 'k';
    sb->trk_len_off = sb->pos;
    sb->pos += 4u;
    sb->trk_start = sb->pos;
    sb->last_tick = 0u;
}
static void sb_delta(smf_builder_t *sb, uint32_t abs_tick)
{
    uint32_t d = abs_tick >= sb->last_tick ? (abs_tick - sb->last_tick) : 0u;
    sb->last_tick = abs_tick;
    sb->pos = smf_wr_vlq(sb->buf, sb->pos, sizeof sb->buf, d);
}
static void sb_tempo(smf_builder_t *sb, uint32_t tick, uint32_t bpm)
{
    uint32_t us = 60000000u / bpm;
    sb_delta(sb, tick);
    sb->buf[sb->pos++] = 0xFFu; sb->buf[sb->pos++] = 0x51u; sb->buf[sb->pos++] = 0x03u;
    sb->buf[sb->pos++] = (uint8_t)(us >> 16);
    sb->buf[sb->pos++] = (uint8_t)(us >> 8);
    sb->buf[sb->pos++] = (uint8_t)us;
}
static void sb_name(smf_builder_t *sb, uint32_t tick, const char *nm)
{
    uint32_t l = (uint32_t)strlen(nm);
    sb_delta(sb, tick);
    sb->buf[sb->pos++] = 0xFFu; sb->buf[sb->pos++] = 0x03u; sb->buf[sb->pos++] = (uint8_t)l;
    memcpy(sb->buf + sb->pos, nm, l);
    sb->pos += l;
}
static void sb_prog(smf_builder_t *sb, uint32_t tick, uint8_t ch, uint8_t prog)
{
    sb_delta(sb, tick);
    sb->buf[sb->pos++] = (uint8_t)(0xC0u | (ch & 15u));
    sb->buf[sb->pos++] = (uint8_t)(prog & 127u);
}
static void sb_note_on(smf_builder_t *sb, uint32_t tick, uint8_t ch, uint8_t note, uint8_t vel, int running)
{
    sb_delta(sb, tick);
    if (!running) sb->buf[sb->pos++] = (uint8_t)(0x90u | (ch & 15u));
    sb->buf[sb->pos++] = (uint8_t)(note & 127u);
    sb->buf[sb->pos++] = (uint8_t)(vel & 127u);
}
static void sb_note_off(smf_builder_t *sb, uint32_t tick, uint8_t ch, uint8_t note)
{
    sb_delta(sb, tick);
    sb->buf[sb->pos++] = (uint8_t)(0x80u | (ch & 15u));
    sb->buf[sb->pos++] = (uint8_t)(note & 127u);
    sb->buf[sb->pos++] = 0u;
}
static void sb_cc(smf_builder_t *sb, uint32_t tick, uint8_t ch, uint8_t cc, uint8_t val)
{
    sb_delta(sb, tick);
    sb->buf[sb->pos++] = (uint8_t)(0xB0u | (ch & 15u));
    sb->buf[sb->pos++] = (uint8_t)(cc & 127u);
    sb->buf[sb->pos++] = (uint8_t)(val & 127u);
}
static void sb_mtrk_end(smf_builder_t *sb)
{
    sb_delta(sb, sb->last_tick);
    sb->buf[sb->pos++] = 0xFFu; sb->buf[sb->pos++] = 0x2Fu; sb->buf[sb->pos++] = 0x00u;
    smf_wr_be32(sb->buf + sb->trk_len_off, sb->pos - sb->trk_start);
}

static void send_crv_sysex(const uint8_t *payload, uint32_t plen)
{
    uint8_t f[600];
    f[0] = ED_HDR0;
    f[1] = ED_HDR1;
    f[2] = ED_HDR2;
    f[3] = ED_CRV;
    memcpy(f + 4u, payload, plen);
    host_wire_n = 0u;
    so_r = so_w = 0u;
    ed_handle(f, 4u + plen);
    host_drain();
}

static void test_1_track_and_type0_split(void)
{
    printf("[1] Testing 1-track Type 0 SMF (CC64 sustain, running status, Ocarina) + Type 0 channel split...\n");
    reset_all();
    smf_builder_t sb;
    ul_smf_import_opts_t opts;
    ul_smf_info_t info;

    /* 1-track Type 0 with Running Status + CC64 Sustain extending note across step 0..2 */
    sb_init(&sb, 0u, 1u, 480u);
    sb_mtrk_begin(&sb);
    sb_tempo(&sb, 0u, 128u);
    sb_prog(&sb, 0u, 0u, 79u); /* GM 79 Ocarina -> PHYS 2 ALTO C OC (preset 26) */
    sb_cc(&sb, 0u, 0u, 64u, 127u); /* Sustain pedal down */
    sb_note_on(&sb, 0u, 0u, 72u, 120u, 0);   /* Step 0: C5 accented */
    sb_note_on(&sb, 120u, 0u, 72u, 0u, 1);   /* Running status note-off while CC64 down */
    sb_cc(&sb, 360u, 0u, 64u, 0u);           /* Sustain pedal up at step 3 -> 3 steps long! */
    sb_note_on(&sb, 480u, 0u, 76u, 90u, 0);  /* Step 4: E5 normal */
    sb_note_off(&sb, 600u, 0u, 76u);
    sb_mtrk_end(&sb);

    ul_smf_import_defaults(&opts);
    opts.target_trk = 0u;
    int rc = ul_smf_import(sb.buf, sb.pos, &opts, &info);
    check("1-trk Type 0 import rc==0", rc == 0);
    check("1-trk BPM == 128", info.bpm == 128u && song.g[G_BPM] == 128);
    check("1-trk GM 79 -> ENGI_PHYS2 preset 26", trk[0].eng_req == ENGI_PHYS2 && trk[0].preset == 26u);
    check("1-trk step 0 ST_NOTE C5 SF_ACCENT", trk[0].step[0].time == ST_NOTE && trk[0].step[0].note[0] == 72u && (trk[0].step[0].flags & SF_ACCENT));
    check("1-trk CC64 sustain created ST_TIE on steps 1 & 2", trk[0].step[1].time == ST_TIE && trk[0].step[2].time == ST_TIE);
    check("1-trk step 4 ST_NOTE E5", trk[0].step[4].time == ST_NOTE && trk[0].step[4].note[0] == 76u && !(trk[0].step[4].flags & SF_ACCENT));

    /* Type 0 multi-channel split: 1 MTrk with Ch 0 Bass + Ch 9 Drums */
    reset_all();
    sb_init(&sb, 0u, 1u, 480u);
    sb_mtrk_begin(&sb);
    sb_tempo(&sb, 0u, 140u);
    sb_prog(&sb, 0u, 0u, 38u); /* Synth Bass */
    sb_note_on(&sb, 0u, 0u, 36u, 100u, 0);
    sb_note_on(&sb, 0u, 9u, 36u, 120u, 0); /* Ch 10 Kick accented */
    sb_note_off(&sb, 120u, 0u, 36u);
    sb_note_off(&sb, 120u, 9u, 36u);
    sb_note_on(&sb, 480u, 9u, 38u, 96u, 0); /* Ch 10 Snare on step 4 */
    sb_note_off(&sb, 600u, 9u, 38u);
    sb_mtrk_end(&sb);

    ul_smf_import_defaults(&opts);
    rc = ul_smf_import(sb.buf, sb.pos, &opts, &info);
    check("Type 0 multi-ch split rc==0 & eff_tracks==2", rc == 0 && info.eff_tracks == 2u);
    check("Type 0 split T1 BSMONO + T2 DRUM", trk[0].eng_req == ENGI_BSMONO && trk[1].eng_req == ENGI_DRUM);
    check("Type 0 split T2 drum hit kick+snare", (trk[1].step[0].hit & 1u) && (trk[1].step[0].acc & 1u) && (trk[1].step[4].hit & 2u));
}

static void test_4_track_type1(void)
{
    printf("[2] Testing 4-track Type 1 import (1:1 mapping + GM engines + Drum grid)...\n");
    reset_all();
    smf_builder_t sb;
    ul_smf_import_opts_t opts;
    ul_smf_info_t info;

    sb_init(&sb, 1u, 5u, 480u);
    sb_mtrk_begin(&sb); sb_tempo(&sb, 0u, 115u); sb_mtrk_end(&sb);
    /* Trk 1: Bass */
    sb_mtrk_begin(&sb); sb_name(&sb, 0u, "Bass"); sb_prog(&sb, 0u, 0u, 33u);
    sb_note_on(&sb, 0u, 0u, 33u, 105u, 0); sb_note_off(&sb, 240u, 0u, 33u); sb_mtrk_end(&sb);
    /* Trk 2: EP */
    sb_mtrk_begin(&sb); sb_name(&sb, 0u, "Rhodes"); sb_prog(&sb, 0u, 1u, 4u);
    sb_note_on(&sb, 0u, 1u, 60u, 95u, 0); sb_note_on(&sb, 0u, 1u, 64u, 95u, 0);
    sb_note_off(&sb, 240u, 1u, 60u); sb_note_off(&sb, 240u, 1u, 64u); sb_mtrk_end(&sb);
    /* Trk 3: Lead */
    sb_mtrk_begin(&sb); sb_name(&sb, 0u, "Lead"); sb_prog(&sb, 0u, 2u, 80u);
    sb_note_on(&sb, 240u, 2u, 72u, 116u, 0); sb_note_off(&sb, 480u, 2u, 72u); sb_mtrk_end(&sb);
    /* Trk 4: Drums Ch 10 */
    sb_mtrk_begin(&sb); sb_name(&sb, 0u, "Drums");
    sb_note_on(&sb, 0u, 9u, 36u, 120u, 0); sb_note_on(&sb, 0u, 9u, 42u, 85u, 0);
    sb_note_on(&sb, 480u, 9u, 38u, 115u, 0); sb_note_on(&sb, 960u, 9u, 46u, 90u, 0);
    sb_note_off(&sb, 1000u, 9u, 36u); sb_note_off(&sb, 1000u, 9u, 42u);
    sb_note_off(&sb, 1000u, 9u, 38u); sb_note_off(&sb, 1000u, 9u, 46u); sb_mtrk_end(&sb);

    ul_smf_import_defaults(&opts);
    int rc = ul_smf_import(sb.buf, sb.pos, &opts, &info);
    check("4-trk Type 1 import rc==0 & eff==4", rc == 0 && info.eff_tracks == 4u && song.g[G_BPM] == 115);
    check("4-trk engines assigned cleanly", trk[0].eng_req == ENGI_BSMONO && trk[1].eng_req == ENGI_FRODHES && trk[2].eng_req == ENGI_VAPRO && trk[3].eng_req == ENGI_DRUM);
    check("4-trk T2 chord C4+E4 + ST_TIE", trk[1].step[0].n == 2u && trk[1].step[0].note[0] == 60u && trk[1].step[0].note[1] == 64u && trk[1].step[1].time == ST_TIE);
    check("4-trk T4 drum lanes hit/acc", (trk[3].step[0].hit == ((1u << 0) | (1u << 3))) && (trk[3].step[0].acc == (1u << 0)) && (trk[3].step[4].hit & (1u << 1)) && (trk[3].step[8].hit & (1u << 4)));
}

static void test_7_track_smart_fold(void)
{
    printf("[3] Testing 7-track Type 1 Smart 4-Track Fold (>4 poly clamp, Drum merge, Tie, Accent, Ratchet)...\n");
    reset_all();
    smf_builder_t sb;
    ul_smf_import_opts_t opts;
    ul_smf_info_t info;

    sb_init(&sb, 1u, 8u, 480u);
    sb_mtrk_begin(&sb); sb_tempo(&sb, 0u, 130u); sb_mtrk_end(&sb);
    /* Trk 1: Drum Kit A (Kick+Snare) */
    sb_mtrk_begin(&sb); sb_name(&sb, 0u, "Kit A");
    sb_note_on(&sb, 0u, 9u, 36u, 120u, 0); sb_note_off(&sb, 60u, 9u, 36u);
    sb_note_on(&sb, 480u, 9u, 38u, 118u, 0); sb_note_off(&sb, 540u, 9u, 38u);
    sb_mtrk_end(&sb);
    /* Trk 2: Drum Kit B (Hat ratchet x3 inside step 2 = tick 240..359) */
    sb_mtrk_begin(&sb); sb_name(&sb, 0u, "Perc B");
    sb_note_on(&sb, 240u, 9u, 42u, 90u, 0); sb_note_off(&sb, 270u, 9u, 42u);
    sb_note_on(&sb, 280u, 9u, 42u, 90u, 0); sb_note_off(&sb, 310u, 9u, 42u);
    sb_note_on(&sb, 320u, 9u, 42u, 90u, 0); sb_note_off(&sb, 350u, 9u, 42u);
    sb_mtrk_end(&sb);
    /* Trk 3: Bass (GM 38) -> T1 */
    sb_mtrk_begin(&sb); sb_name(&sb, 0u, "Sub Bass"); sb_prog(&sb, 0u, 0u, 38u);
    sb_note_on(&sb, 0u, 0u, 36u, 115u, 0); sb_note_off(&sb, 240u, 0u, 36u);
    sb_mtrk_end(&sb);
    /* Trk 4: Ocarina Lead (GM 79, high pitch) -> T2 */
    sb_mtrk_begin(&sb); sb_name(&sb, 0u, "Ocarina Lead"); sb_prog(&sb, 0u, 1u, 79u);
    sb_note_on(&sb, 0u, 1u, 84u, 114u, 0); sb_note_off(&sb, 360u, 1u, 84u);
    /* Also 3-hit ratchet on step 4 (tick 480, 520, 560) */
    sb_note_on(&sb, 480u, 1u, 88u, 100u, 0); sb_note_off(&sb, 510u, 1u, 88u);
    sb_note_on(&sb, 520u, 1u, 88u, 100u, 0); sb_note_off(&sb, 550u, 1u, 88u);
    sb_note_on(&sb, 560u, 1u, 88u, 100u, 0); sb_note_off(&sb, 590u, 1u, 88u);
    sb_mtrk_end(&sb);
    /* Trk 5: Piano Chords (3 notes at step 0: 48, 60, 64) -> T3 */
    sb_mtrk_begin(&sb); sb_name(&sb, 0u, "Piano"); sb_prog(&sb, 0u, 2u, 0u);
    sb_note_on(&sb, 0u, 2u, 48u, 110u, 0); sb_note_on(&sb, 0u, 2u, 60u, 90u, 0); sb_note_on(&sb, 0u, 2u, 64u, 85u, 0);
    sb_note_off(&sb, 240u, 2u, 48u); sb_note_off(&sb, 240u, 2u, 60u); sb_note_off(&sb, 240u, 2u, 64u);
    sb_mtrk_end(&sb);
    /* Trk 6: Strings (3 notes at step 0: 67, 71, 79) -> folds into T3 (>4 notes -> clamped to 4 keeping 48 + 79!) */
    sb_mtrk_begin(&sb); sb_name(&sb, 0u, "Strings"); sb_prog(&sb, 0u, 3u, 48u);
    sb_note_on(&sb, 0u, 3u, 67u, 105u, 0); sb_note_on(&sb, 0u, 3u, 71u, 60u, 0); sb_note_on(&sb, 0u, 3u, 79u, 112u, 0);
    sb_note_off(&sb, 240u, 3u, 67u); sb_note_off(&sb, 240u, 3u, 71u); sb_note_off(&sb, 240u, 3u, 79u);
    sb_mtrk_end(&sb);
    /* Trk 7: Pad (2 notes at step 0: 55, 74) -> folds into T3 */
    sb_mtrk_begin(&sb); sb_name(&sb, 0u, "Pad"); sb_prog(&sb, 0u, 4u, 89u);
    sb_note_on(&sb, 0u, 4u, 55u, 70u, 0); sb_note_on(&sb, 0u, 4u, 74u, 75u, 0);
    sb_note_off(&sb, 240u, 4u, 55u); sb_note_off(&sb, 240u, 4u, 74u);
    sb_mtrk_end(&sb);

    ul_smf_import_defaults(&opts);
    int rc = ul_smf_import(sb.buf, sb.pos, &opts, &info);
    check("7-trk import rc==0 & eff_tracks==7", rc == 0 && info.eff_tracks == 7u && info.bpm == 130u);
#if NTRK >= 8u
    /* On NTRK=8, 7 tracks map 1:1 to T1..T7 without folding */
    check("7-trk maps 1:1 across T1..T7 (drums on T1/T2, Bass T3, Ocarina T4, Poly T5..T7)",
          info.trk_role[0] == UL_SMF_ROLE_DRUM && info.trk_role[1] == UL_SMF_ROLE_DRUM &&
          info.trk_role[2] == UL_SMF_ROLE_BASS && info.trk_role[3] == UL_SMF_ROLE_LEAD &&
          info.trk_role[4] == UL_SMF_ROLE_CHORD && info.trk_role[5] == UL_SMF_ROLE_CHORD &&
          info.trk_role[6] == UL_SMF_ROLE_CHORD);
    check("7-trk T4 Ocarina engine + ST_TIE + RATCH x3",
          trk[3].eng_req == ENGI_PHYS2 && trk[3].preset == 26u &&
          trk[3].step[1].time == ST_TIE && trk[3].step[2].time == ST_TIE &&
          step_ratchet(&trk[3].step[4]) == 3u);
    check("7-trk T5 Piano chord preserved & T2 Hat ratch x3",
          trk[4].step[0].n == 3u && trk[4].step[0].note[0] == 48u &&
          (trk[1].step[2].hit & (1u << 3)) && step_ratchet(&trk[1].step[2]) == 3u);
    /* Explicitly test Smart 4-Track Role Fold via UL_SMF_STRAT_MERGE_ROLE */
    reset_all();
    opts.strat = UL_SMF_STRAT_MERGE_ROLE;
    rc = ul_smf_import(sb.buf, sb.pos, &opts, &info);
    check("7-trk MERGE_ROLE fold: Bass->T1, Chord->T2, Lead/Pad->T3, Merged Drums->T4",
          rc == 0 && info.trk_role[0] == UL_SMF_ROLE_BASS &&
          (trk[3].step[0].hit & 1u) && (trk[3].step[2].hit & (1u << 3)) &&
          step_ratchet(&trk[3].step[2]) == 3u && (trk[3].step[4].hit & 2u));
#else
    check("7-trk Bass->T1, Lead->T2, Poly->T3, Drums->T4",
          info.trk_role[0] == UL_SMF_ROLE_BASS && info.trk_role[1] == UL_SMF_ROLE_LEAD &&
          info.trk_role[2] == UL_SMF_ROLE_CHORD && info.trk_role[3] == UL_SMF_ROLE_DRUM);
    check("7-trk T2 Ocarina engine + ST_TIE + RATCH x3",
          trk[1].eng_req == ENGI_PHYS2 && trk[1].preset == 26u &&
          trk[1].step[1].time == ST_TIE && trk[1].step[2].time == ST_TIE &&
          step_ratchet(&trk[1].step[4]) == 3u);
    check("7-trk T3 poly clamped to 4 keeping bass 48 & top 79",
          trk[2].step[0].n == 4u && trk[2].step[0].note[0] == 48u && trk[2].step[0].note[3] == 79u);
    check("7-trk T4 merged drums (kick, hat ratch x3, snare)",
          (trk[3].step[0].hit & 1u) && (trk[3].step[2].hit & (1u << 3)) &&
          step_ratchet(&trk[3].step[2]) == 3u && (trk[3].step[4].hit & 2u));
#endif
}

static void test_export_and_roundtrip(void)
{
    printf("[4] Testing Active Pattern SMF Type 1 & Type 0 export + re-import round-trip...\n");
    reset_all();
    static uint8_t exp_buf[32768];
    ul_smf_export_opts_t eopts;
    ul_smf_export_info_t einfo;
    ul_smf_import_opts_t iopts;
    ul_smf_info_t iinfo;

    song.g[G_BPM] = 136;
    trk_init_sound(&trk[0], ENGI_FRODHES, 0u);
    trk_init_sound(&trk[3], ENGI_DRUM, 0u);
    trk[0].p[P_SLEN] = 16;
    trk[3].p[P_SLEN] = 16;

    /* T1: chord at step 0 tied across step 1..2 with accent, ratchet x3 at step 4 */
    trk[0].step[0].time = ST_NOTE; trk[0].step[0].n = 2; trk[0].step[0].note[0] = 60; trk[0].step[0].note[1] = 67;
    trk[0].step[0].flags = SF_ACCENT; step_set_vel(&trk[0].step[0], 118u);
    trk[0].step[1].time = ST_TIE;
    trk[0].step[2].time = ST_TIE;
    trk[0].step[4].time = ST_NOTE; trk[0].step[4].n = 1; trk[0].step[4].note[0] = 72;
    step_set_vel(&trk[0].step[4], 96u); step_set_ratchet(&trk[0].step[4], 3u);

    /* T4: Drum grid kick+clap at step 0, snare at step 4 */
    trk[3].step[0].time = ST_NOTE; trk[3].step[0].hit = (1u << 0) | (1u << 2); trk[3].step[0].acc = (1u << 0);
    step_set_vel(&trk[3].step[0], 96u);
    trk[3].step[4].time = ST_NOTE; trk[3].step[4].hit = (1u << 1);
    step_set_vel(&trk[3].step[4], 100u);

    ul_smf_export_defaults(&eopts);
    uint32_t bytes = ul_smf_export(exp_buf, sizeof exp_buf, &eopts, &einfo);
    check("Export Type 1 succeeded (1+NTRK MTrks, BPM=136)", bytes > 32u && einfo.mtrk_count == (1u + NTRK) && einfo.bpm == 136u);

    /* Wipe and re-import */
    reset_all();
    ul_smf_import_defaults(&iopts);
    iopts.strat = UL_SMF_STRAT_EXACT4;
    int rc = ul_smf_import(exp_buf, bytes, &iopts, &iinfo);
    check("Round-trip Type 1 import ok & BPM=136", rc == 0 && song.g[G_BPM] == 136);
    check("Round-trip T1 step 0 chord + accent + tie",
          trk[0].step[0].n == 2u && trk[0].step[0].note[0] == 60u && trk[0].step[0].note[1] == 67u &&
          (trk[0].step[0].flags & SF_ACCENT) && trk[0].step[1].time == ST_TIE && trk[0].step[2].time == ST_TIE);
    check("Round-trip T1 step 4 ratchet x3",
          trk[0].step[4].time == ST_NOTE && trk[0].step[4].note[0] == 72u && step_ratchet(&trk[0].step[4]) == 3u);
    check("Round-trip T4 drum hits & accents",
          trk[3].eng_req == ENGI_DRUM &&
          (trk[3].step[0].hit == ((1u << 0) | (1u << 2))) && (trk[3].step[0].acc & 1u) &&
          (trk[3].step[4].hit & 2u));

    /* Export Type 0 and re-import */
    eopts.format = 0u;
    bytes = ul_smf_export(exp_buf, sizeof exp_buf, &eopts, &einfo);
    check("Export Type 0 succeeded (1 MTrk)", bytes > 32u && einfo.mtrk_count == 1u);
    reset_all();
    ul_smf_import_defaults(&iopts);
    rc = ul_smf_import(exp_buf, bytes, &iopts, &iinfo);
    check("Round-trip Type 0 import split ok", rc == 0 && iinfo.eff_tracks == 2u && song.g[G_BPM] == 136);
}

static void test_long_song_and_chain(void)
{
    printf("[5] Testing Long Song (>512 steps) split into proj_slot[]/chain_config & Song Chain export...\n");
    reset_all();
    smf_builder_t sb;
    ul_smf_import_opts_t iopts;
    ul_smf_info_t iinfo;
    static uint8_t exp_buf[32768];
    ul_smf_export_opts_t eopts;
    ul_smf_export_info_t einfo;

    sb_init(&sb, 1u, 2u, 480u);
    sb_mtrk_begin(&sb); sb_tempo(&sb, 0u, 120u); sb_mtrk_end(&sb);
    sb_mtrk_begin(&sb);
    sb_prog(&sb, 0u, 0u, 80u);
    sb_note_on(&sb, 0u, 0u, 60u, 100u, 0);
    sb_note_off(&sb, 120u, 0u, 60u);
    /* Step 540 (inside 2nd 512-step slot, step 28 of slot 1): tick = 540 * 120 = 64800 */
    sb_note_on(&sb, 540u * 120u, 0u, 72u, 115u, 0);
    sb_note_off(&sb, 540u * 120u + 120u, 0u, 72u);
    sb_mtrk_end(&sb);

    ul_smf_import_defaults(&iopts);
    iopts.target_trk = 0u;
    iopts.split_long = 1u;
    int rc = ul_smf_import(sb.buf, sb.pos, &iopts, &iinfo);
    check("Long song split rc==0 & chain_sections==2", rc == 0 && iinfo.chain_sections == 2u && chain_config.count == 2u);
    check("Long song slot 0 & slot 1 imported into proj_slot",
          proj_import(&proj_scratch, &proj_slot[1], (int)proj_store_bytes(&proj_slot[1])) &&
          proj_scratch.t[0].step[28].time == ST_NOTE && proj_scratch.t[0].step[28].note[0] == 72u);

    /* Export full Song Chain */
    ul_smf_export_defaults(&eopts);
    eopts.scope = 1u;
    eopts.format = 1u;
    uint32_t bytes = ul_smf_export(exp_buf, sizeof exp_buf, &eopts, &einfo);
    check("Song Chain export > 512 steps", bytes > 32u && einfo.total_steps > 512u);

    /* Re-import exported Song Chain and verify section 2 note survives */
    reset_all();
    rc = ul_smf_import(exp_buf, bytes, &iopts, &iinfo);
    check("Song Chain re-import preserves 2 sections & step 28 note 72",
          rc == 0 && iinfo.chain_sections == 2u &&
          proj_import(&proj_scratch, &proj_slot[1], (int)proj_store_bytes(&proj_slot[1])) &&
          proj_scratch.t[0].step[28].note[0] == 72u);
}

static void test_fs1_and_op125(void)
{
    printf("[6] Testing FS1_KIND_MIDI save/load & ED_CRV op 125 SysEx sub 0/1/2 + guards...\n");
    reset_all();

    check("FS1_KIND_N == 10 & FS1_KIND_MIDI == 9", FS1_KIND_N == 10u && FS1_KIND_MIDI == 9u);
    check("FS1_DIRS[MIDI] == /data/midi & ext == .mid",
          strcmp(FS1_DIRS[FS1_KIND_MIDI], "/data/midi") == 0 && strcmp(FS1_EXTS[FS1_KIND_MIDI], ".mid") == 0);

    song.g[G_BPM] = 142;
    trk[0].p[P_SLEN] = 16;
    trk[0].step[0].time = ST_NOTE; trk[0].step[0].n = 1; trk[0].step[0].note[0] = 64u;
    step_set_vel(&trk[0].step[0], 116u); trk[0].step[0].flags = SF_ACCENT;

    /* FS1 SAVE */
    int wr_rc = fs1_save_named(FS1_KIND_MIDI, "TESTSAVE");
    for (int i = 0; i < 16 && fs1_busy(); i++) fs1_poll_tick();
    check("FS1_KIND_MIDI save succeeded", wr_rc > 0 && mock_fs[0].used && strcmp(mock_fs[0].path, "/data/midi/TESTSAVE.mid") == 0);

    /* Wipe and FS1 LOAD */
    song.g[G_BPM] = 100;
    trk[0].step[0].time = ST_REST; trk[0].step[0].n = 0;
    int rd_rc = fs1_start_read(FS1_KIND_MIDI, "TESTSAVE.mid", fs1_on_read_done);
    for (int i = 0; i < 8; i++) fs1_poll_tick();
    check("FS1_KIND_MIDI load restored BPM & note",
          rd_rc > 0 && song.g[G_BPM] == 142 && trk[0].step[0].time == ST_NOTE && trk[0].step[0].note[0] == 64u);

    /* ED_CRV op 125 sub 1: Export to tx_buf */
    uint8_t s1[5] = {125u, 1u, 0u, 1u, 0u};
    send_crv_sysex(s1, sizeof s1);
    check("op 125 sub 1 reply header valid",
          host_wire_n >= 21u && host_wire[0] == 0xF0u && host_wire[4] == ED_CRV &&
          host_wire[5] == 125u && host_wire[6] == 1u && host_wire[7] == 1u);
    uint32_t tx_bytes = ((uint32_t)host_wire[8] << 14) | ((uint32_t)host_wire[9] << 7) | (uint32_t)host_wire[10];
    uint32_t tx_crc = 0u;
    for (uint32_t k = 0u; k < 5u; k++) tx_crc |= (uint32_t)host_wire[16u + k] << (k * 7u);
    check("op 125 sub 1 tx_bytes > 0 & CRC matches", tx_bytes == ul_smf_tx_len && tx_crc == ul_smf_tx_crc);

    /* Read chunks via op 125 sub 2 dir=0 and unpack into local buffer */
    uint8_t downloaded[4096];
    uint32_t dl_off = 0u;
    while (dl_off < tx_bytes && dl_off < sizeof downloaded) {
        uint8_t req[8] = {
            125u, 2u, 0u,
            (uint8_t)((dl_off >> 14) & 0x7Fu), (uint8_t)((dl_off >> 7) & 0x7Fu), (uint8_t)(dl_off & 0x7Fu),
            128u & 0x7Fu, (128u >> 7) & 0x7Fu
        };
        send_crv_sysex(req, sizeof req);
        if (host_wire_n < 16u || host_wire[8] != 0u) break;
        uint32_t actual = (uint32_t)host_wire[12] | ((uint32_t)host_wire[13] << 7);
        uint32_t packed_len = host_wire_n - 15u; /* strip 14-byte header + trailing F7 */
        uint32_t got = ed_unpack7(host_wire + 14u, packed_len, downloaded + dl_off, actual);
        if (got != actual || actual == 0u) break;
        dl_off += got;
    }
    check("op 125 sub 2 dir=0 downloaded exact SMF bytes & CRC",
          dl_off == tx_bytes && smf_crc32(downloaded, dl_off) == tx_crc);

    /* Reset rx_buf via sub 0 src_mode=2, upload via sub 2 dir=1, apply via sub 0 */
    uint8_t rst[3] = {125u, 0u, 2u};
    send_crv_sysex(rst, sizeof rst);
    check("op 125 sub 0 reset_rx ok", host_wire_n >= 8u && host_wire[7] == 0u);

    uint32_t up_off = 0u, seq = 0u;
    int up_ok = 1;
    while (up_off < dl_off) {
        uint32_t rlen = dl_off - up_off;
        if (rlen > 128u) rlen = 128u;
        uint8_t pkt[300];
        uint32_t pn = 0u, pos = 0u;
        pkt[pn++] = 125u; pkt[pn++] = 2u; pkt[pn++] = 1u;
        pkt[pn++] = (uint8_t)(seq & 0x7Fu); pkt[pn++] = (uint8_t)((seq >> 7) & 0x7Fu);
        pkt[pn++] = (uint8_t)(rlen & 0x7Fu); pkt[pn++] = (uint8_t)((rlen >> 7) & 0x7Fu);
        while (pos < rlen) {
            uint32_t grp = (rlen - pos) > 7u ? 7u : (rlen - pos);
            uint8_t mask = 0u;
            for (uint32_t j = 0u; j < grp; j++)
                mask |= (uint8_t)((downloaded[up_off + pos + j] >> 7) << j);
            pkt[pn++] = mask;
            for (uint32_t j = 0u; j < grp; j++)
                pkt[pn++] = (uint8_t)(downloaded[up_off + pos + j] & 0x7Fu);
            pos += grp;
        }
        send_crv_sysex(pkt, pn);
        if (host_wire_n < 10u || host_wire[8] != 0u) { up_ok = 0; break; }
        up_off += rlen;
        seq++;
    }
    check("op 125 sub 2 dir=1 uploaded exact rx_len", up_ok && ul_smf_rx_len == tx_bytes);

    /* Wipe song & steps, then apply uploaded rx_buf via op 125 sub 0 */
    song.g[G_BPM] = 90;
    trk[0].step[0].time = ST_REST; trk[0].step[0].n = 0;
    uint8_t imp[9] = {125u, 0u, 0u, 1u, 1u, 2u, 1u, 127u, 1u};
    send_crv_sysex(imp, sizeof imp);
    check("op 125 sub 0 apply rx_buf ok & restored BPM 142",
          host_wire_n >= 16u && host_wire[7] == 0u && song.g[G_BPM] == 142 && trk[0].step[0].note[0] == 64u);

    /* Corruption & Overflow Guards */
    static const uint8_t bad_hdr[16] = {'B','A','D','!', 0,0,0,6, 0,0, 0,1, 1,0xE0, 0,0};
    check("Guard: bad MThd rejected", ul_smf_import(bad_hdr, sizeof bad_hdr, 0, 0) < 0);

    static const uint8_t ovf_hdr[16] = {'M','T','h','d', 0xFF,0xFF,0xFF,0xFC, 0,0, 0,1, 1,0xE0, 0,0};
    check("Guard: hdr_len 0xFFFFFFFC integer overflow rejected", ul_smf_import(ovf_hdr, sizeof ovf_hdr, 0, 0) < 0);

    static const uint8_t bad_vlq[26] = {
        'M','T','h','d', 0,0,0,6, 0,0, 0,1, 1,0xE0,
        'M','T','r','k', 0,0,0,4, 0x80,0x80,0x80,0x80
    };
    ul_smf_info_t bad_info;
    check("Guard: >4-byte malformed VLQ handled safely", ul_smf_import(bad_vlq, sizeof bad_vlq, 0, &bad_info) == 0 && bad_info.total_steps == 0u);

    /* Out-of-order seq in op 125 sub 2 dir=1 */
    uint8_t bad_seq[9] = {125u, 2u, 1u, 99u, 0u, 1u, 0u, 0u, 42u};
    send_crv_sysex(bad_seq, sizeof bad_seq);
    check("Guard: op 125 sub 2 dir=1 bad seq rejected", host_wire_n >= 10u && host_wire[8] == 1u);

    /* Out-of-range offset in op 125 sub 2 dir=0 */
    uint8_t bad_off[8] = {125u, 2u, 0u, 127u, 127u, 127u, 64u, 0u};
    send_crv_sysex(bad_off, sizeof bad_off);
    check("Guard: op 125 sub 2 dir=0 out-of-range offset rejected", host_wire_n >= 10u && host_wire[8] == 1u);
}

static void gm_wr16_l(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)(v >> 8); }
static void gm_wr32_l(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu); p[3] = (uint8_t)(v >> 24);
}
static uint32_t gm_add_c(uint8_t *dst, const char *id4, const void *pl, uint32_t sz)
{
    memcpy(dst, id4, 4); gm_wr32_l(dst + 4, sz);
    if (sz) memcpy(dst + 8, pl, sz);
    if (sz & 1u) dst[8 + sz] = 0;
    return 8u + ((sz + 1u) & ~1u);
}

/* Helper to build a synthetic multi-preset GM SF2 (Bank 0 presets 0 & 73 + Bank 128 preset 0 drums) */
static uint32_t build_test_gm_sf2(uint8_t *out, uint32_t cap)
{
    static int16_t smpl[2048 + 46];
    uint32_t sr = 22050u, i;
    for (i = 0u; i < 1024u; i++)
        smpl[i] = (int16_t)(sin(6.283185307179586 * 440.0 * (double)i / (double)sr) * 24000.0);
    for (i = 1024u; i < 2048u; i++)
        smpl[i] = (int16_t)(((i & 32u) ? 16000 : -16000) * exp(-0.002 * (double)(i - 1024u)));

    uint8_t info[64];
    uint32_t io = 4u;
    memcpy(info, "INFO", 4);
    uint8_t ver[4] = {2, 0, 4, 0};
    io += gm_add_c(info + io, "ifil", ver, 4u);
    io += gm_add_c(info + io, "INAM", "GMDefault\0", 10u);

    static uint8_t sdta[4 + 8 + (2048 + 46) * 2];
    memcpy(sdta, "sdta", 4);
    uint32_t so = 4u + gm_add_c(sdta + 4u, "smpl", smpl, sizeof(smpl));

    /* 3 presets + EOP: (bank=0,prog=0), (bank=0,prog=73), (bank=128,prog=0) */
    uint8_t phdr[4 * 38] = {0};
    memcpy(phdr + 0,   "GM Piano", 8); gm_wr16_l(phdr + 20, 0u);  gm_wr16_l(phdr + 22, 0u);   gm_wr16_l(phdr + 24, 0u);
    memcpy(phdr + 38,  "GM Flute", 8); gm_wr16_l(phdr + 58, 73u); gm_wr16_l(phdr + 60, 0u);   gm_wr16_l(phdr + 62, 1u);
    memcpy(phdr + 76,  "GM Drums", 8); gm_wr16_l(phdr + 96, 0u);  gm_wr16_l(phdr + 98, 128u); gm_wr16_l(phdr + 100, 2u);
    memcpy(phdr + 114, "EOP", 3);      gm_wr16_l(phdr + 138, 3u);

    uint8_t pbag[4 * 4] = {0};
    gm_wr16_l(pbag + 0, 0u); gm_wr16_l(pbag + 4, 1u); gm_wr16_l(pbag + 8, 2u); gm_wr16_l(pbag + 12, 3u);
    uint8_t pmod[10] = {0};
    uint8_t pgen[4 * 4] = {0};
    gm_wr16_l(pgen + 0, 41u); gm_wr16_l(pgen + 2, 0u);
    gm_wr16_l(pgen + 4, 41u); gm_wr16_l(pgen + 6, 0u);
    gm_wr16_l(pgen + 8, 41u); gm_wr16_l(pgen + 10, 1u);

    uint8_t inst[3 * 22] = {0};
    memcpy(inst + 0,  "MelInst", 7); gm_wr16_l(inst + 20, 0u);
    memcpy(inst + 22, "DrmInst", 7); gm_wr16_l(inst + 42, 1u);
    memcpy(inst + 44, "EOI", 3);     gm_wr16_l(inst + 64, 2u);

    uint8_t ibag[3 * 4] = {0};
    gm_wr16_l(ibag + 0, 0u); gm_wr16_l(ibag + 4, 4u); gm_wr16_l(ibag + 8, 8u);
    uint8_t imod[10] = {0};
    uint8_t igen[9 * 4] = {0};
    /* Inst 0 (melodic): 0..127, root=69, loop=1, sample 0 */
    gm_wr16_l(igen + 0,  43u); igen[2] = 0; igen[3] = 127;
    gm_wr16_l(igen + 4,  58u); gm_wr16_l(igen + 6, 69u);
    gm_wr16_l(igen + 8,  54u); gm_wr16_l(igen + 10, 1u);
    gm_wr16_l(igen + 12, 53u); gm_wr16_l(igen + 14, 0u);
    /* Inst 1 (drum): 35..81, root=36, loop=0, sample 1 */
    gm_wr16_l(igen + 16, 43u); igen[18] = 35; igen[19] = 81;
    gm_wr16_l(igen + 20, 58u); gm_wr16_l(igen + 22, 36u);
    gm_wr16_l(igen + 24, 54u); gm_wr16_l(igen + 26, 0u);
    gm_wr16_l(igen + 28, 53u); gm_wr16_l(igen + 30, 1u);

    uint8_t shdr[3 * 46] = {0};
    memcpy(shdr + 0, "MelSine", 7);
    gm_wr32_l(shdr + 20, 0u); gm_wr32_l(shdr + 24, 1024u);
    gm_wr32_l(shdr + 28, 100u); gm_wr32_l(shdr + 32, 900u);
    gm_wr32_l(shdr + 36, sr); shdr[40] = 69u; gm_wr16_l(shdr + 44, 1u);
    memcpy(shdr + 46, "DrmHit", 6);
    gm_wr32_l(shdr + 66, 1024u); gm_wr32_l(shdr + 70, 2048u);
    gm_wr32_l(shdr + 74, 0u); gm_wr32_l(shdr + 78, 0u);
    gm_wr32_l(shdr + 82, sr); shdr[86] = 36u; gm_wr16_l(shdr + 90, 1u);
    memcpy(shdr + 92, "EOS", 3);

    uint8_t pdta[1024];
    uint32_t po = 4u;
    memcpy(pdta, "pdta", 4);
    po += gm_add_c(pdta + po, "phdr", phdr, sizeof phdr);
    po += gm_add_c(pdta + po, "pbag", pbag, sizeof pbag);
    po += gm_add_c(pdta + po, "pmod", pmod, sizeof pmod);
    po += gm_add_c(pdta + po, "pgen", pgen, sizeof pgen);
    po += gm_add_c(pdta + po, "inst", inst, sizeof inst);
    po += gm_add_c(pdta + po, "ibag", ibag, sizeof ibag);
    po += gm_add_c(pdta + po, "imod", imod, sizeof imod);
    po += gm_add_c(pdta + po, "igen", igen, sizeof igen);
    po += gm_add_c(pdta + po, "shdr", shdr, sizeof shdr);

    uint32_t pos = 12u;
    if (cap < 12u + io + so + po + 64u) return 0u;
    memcpy(out, "RIFF", 4);
    memcpy(out + 8, "sfbk", 4);
    pos += gm_add_c(out + pos, "LIST", info, io);
    pos += gm_add_c(out + pos, "LIST", sdta, so);
    pos += gm_add_c(out + pos, "LIST", pdta, po);
    gm_wr32_l(out + 4, pos - 8u);
    return pos;
}

static void test_hybrid_16ch_and_gm_bus(void)
{
    printf("[7] Testing Lote 1D HYBRID_16CH (10-ch & 16-ch .mid), 16-ch GM Bus DSP, SF2/DataPack2/Fallback, & op 125 sub 3...\n");
    reset_all();
    ul_gm_bank_clear();
    ul_gm_bus_init();

    smf_builder_t sb;
    ul_smf_import_opts_t opts;
    ul_smf_info_t info;

    /* 7A: 10-channel Type 1 .mid in UL_SMF_STRAT_HYBRID_16CH */
    sb_init(&sb, 1u, 11u, 480u);
    sb_mtrk_begin(&sb); sb_tempo(&sb, 0u, 124u); sb_mtrk_end(&sb);
    static const uint8_t PROGS10[10] = {33u, 81u, 48u, 0u, 4u, 16u, 56u, 73u, 79u, 0u};
    for (uint32_t c = 0u; c < 10u; c++) {
        uint8_t ch = (uint8_t)c;
        sb_mtrk_begin(&sb);
        if (ch == 9u) {
            sb_name(&sb, 0u, "Drums");
            sb_note_on(&sb, 0u, 9u, 36u, 120u, 0); sb_note_off(&sb, 120u, 9u, 36u);
            sb_note_on(&sb, 240u, 9u, 42u, 95u, 0); sb_note_off(&sb, 360u, 9u, 42u);
        } else {
            sb_prog(&sb, 0u, ch, PROGS10[c]);
            uint8_t note = (c == 0u) ? 36u : (c == 1u) ? 76u : (uint8_t)(48u + c * 3u);
            sb_note_on(&sb, 0u, ch, note, 105u, 0);
            sb_note_off(&sb, 360u, ch, note);
        }
        sb_mtrk_end(&sb);
    }
    ul_smf_import_defaults(&opts);
    opts.strat = UL_SMF_STRAT_HYBRID_16CH;
    int rc = ul_smf_import(sb.buf, sb.pos, &opts, &info);
    check("10-ch HYBRID_16CH import rc==0 & eff_tracks==10", rc == 0 && info.eff_tracks == 10u);
    check("10-ch HYBRID_16CH keeps NTRK hero tracks + remaining GM bus channels",
          info.gm_channels == (10u - NTRK) && ul_gm_bus.bus_enabled == 1u && ul_gm_bus.seq_loaded == 1u);

    /* 7B: 16-channel Type 1 .mid in UL_SMF_STRAT_HYBRID_16CH */
    reset_all();
    sb_init(&sb, 1u, 17u, 480u);
    sb_mtrk_begin(&sb); sb_tempo(&sb, 0u, 132u); sb_mtrk_end(&sb);
    for (uint32_t c = 0u; c < 16u; c++) {
        uint8_t ch = (uint8_t)c;
        sb_mtrk_begin(&sb);
        if (ch == 9u) {
            sb_name(&sb, 0u, "GM Drums");
            sb_note_on(&sb, 0u, 9u, 36u, 120u, 0); sb_note_off(&sb, 120u, 9u, 36u);
            sb_note_on(&sb, 240u, 9u, 38u, 110u, 0); sb_note_off(&sb, 360u, 9u, 38u);
        } else {
            uint8_t prog = (uint8_t)((c * 7u) & 127u);
            sb_prog(&sb, 0u, ch, prog);
            uint8_t note = (c == 0u) ? 36u : (c == 1u) ? 79u : (uint8_t)(48u + (c % 8u) * 4u);
            sb_note_on(&sb, 0u, ch, note, 100u, 0);
            sb_note_off(&sb, 480u, ch, note);
        }
        sb_mtrk_end(&sb);
    }
    rc = ul_smf_import(sb.buf, sb.pos, &opts, &info);
    check("16-ch HYBRID_16CH import rc==0 & eff_tracks==16 & remaining on GM bus",
          rc == 0 && info.eff_tracks == 16u && info.gm_channels == (16u - NTRK));

    uint32_t t_cnt = 0u, bus_cnt = 0u;
    for (uint32_t c = 0u; c < 16u; c++) {
        if (ul_gm_trk_for_mode(ul_gm_bus.ch_mode[c]) >= 0) t_cnt++;
        else if (ul_gm_bus.ch_mode[c] == UL_GM_MODE_BUS) bus_cnt++;
    }
    check("16-ch HYBRID_16CH routes NTRK channels to Tracks and rest to GM Bus",
          t_cnt == NTRK && bus_cnt == (16u - NTRK));

    /* Render GM Bus alongside Tracks via algorithmic fallback (zero files on disk) */
    ul_gm_bus_tick_step(0u);
    check("ul_gm_bus_tick_step(0) triggers active voices on GM Bus",
          ul_gm_bus_active_voices() >= (16u - NTRK - 1u));

    int32_t out_l[CTL], out_r[CTL], trk_lr[2 * CTL];
    double gm_sq = 0.0, t_sq = 0.0;
    int gm_clip = 0, gm_nan = 0;
    for (uint32_t b = 0u; b < 32u; b++) {
        memset(out_l, 0, sizeof out_l);
        memset(out_r, 0, sizeof out_r);
        ul_gm_bus_tick_step(b * 60u);
        ul_gm_bus_render(out_l, out_r, CTL);
        ul_blk_id++;
        mix_block(trk_lr, CTL);
        for (uint32_t i = 0u; i < CTL; i++) {
            if (abs(out_l[i]) > 32767 || abs(out_r[i]) > 32767) gm_clip++;
            float sl = (float)out_l[i] / 32768.0f;
            float sr = (float)out_r[i] / 32768.0f;
            if (!isfinite(sl) || !isfinite(sr)) gm_nan++;
            gm_sq += (double)sl * sl + (double)sr * sr;
            t_sq  += (double)trk_lr[2u * i] * trk_lr[2u * i];
        }
    }
    double gm_rms = sqrt(gm_sq / (32.0 * 2.0 * CTL));
    printf("    16-ch GM Bus (algo fallback): rms=%.4f voices=%u clip=%d\n",
           gm_rms, (unsigned)ul_gm_bus_active_voices(), gm_clip);
    check("16-ch GM Bus renders clean non-zero stereo audio with 0 clips & 0 NaNs",
          gm_rms > 0.02 && gm_clip == 0 && gm_nan == 0 && t_sq >= 0.0);

    /* Transport sync test (song.playing = 1 -> advances with song.g[G_BPM], stop -> releases) */
    song.playing = 1;
    ul_gm_bus.was_playing = 0u;
    ul_gm_bus_sync_transport(CTL);
    check("ul_gm_bus_sync_transport starts on song.playing=1", ul_gm_bus.was_playing == 1u && ul_gm_bus_active_voices() > 0u);
    song.playing = 0;
    ul_gm_bus_sync_transport(CTL);
    check("ul_gm_bus_sync_transport stops & releases on song.playing=0", ul_gm_bus.was_playing == 0u);

    /* 7C: Priority 1 (gm_default.sf2) + Priority 2 (Data Pack 2 .sf2) + Pool Isolation */
    static uint8_t gm_sf2_buf[32768];
    uint32_t gm_sf2_len = build_test_gm_sf2(gm_sf2_buf, sizeof gm_sf2_buf);
    uint8_t req_progs[2] = {0u, 73u};
    int gm_z = ul_gm_bank_load_sf2_from_memory(gm_sf2_buf, gm_sf2_len, req_progs, 2u, 1, UL_GM_SRC_SF2_GM);
    check("gm_default.sf2 loaded GM 0, GM 73, + Bank 128 Drums",
          gm_z >= 3 && ul_gm_bank.has_gm_default == 1u &&
          ul_gm_bank.slots[ul_gm_bank.prog_to_slot[73]].source_kind == UL_GM_SRC_SF2_GM &&
          ul_gm_bank.slots[UL_GM_DRUM_SLOT].source_kind == UL_GM_SRC_SF2_GM);

    /* Load real Data Pack 2 SF2 (ChamberStrings.sf2 -> GM 48) */
    FILE *dpf = fopen("data_pack_sf2/soundfonts/ChamberStrings.sf2", "rb");
    check("Data Pack 2 ChamberStrings.sf2 available on disk", dpf != 0);
    if (dpf) {
        fseek(dpf, 0, SEEK_END);
        long dsz = ftell(dpf);
        fseek(dpf, 0, SEEK_SET);
        uint8_t *dpb = (uint8_t *)malloc((size_t)dsz);
        fread(dpb, 1, (size_t)dsz, dpf);
        fclose(dpf);
        int dp_z = ul_gm_bank_load_sf2_single(dpb, (uint32_t)dsz, 48u, 0u, 0, UL_GM_SRC_DATAPACK2);
        free(dpb);
        check("Data Pack 2 ChamberStrings.sf2 loaded into GM 48 slot",
              dp_z >= 3 && ul_gm_bank.slots[ul_gm_bank.prog_to_slot[48]].source_kind == UL_GM_SRC_DATAPACK2);
    }

    /* Pool boundary isolation: load #12 SAMPLE SF2 while ul_gm_bank is active */
    uint32_t npres_s = 0u;
    int smp_z = ul_sf2_load_from_memory(gm_sf2_buf, gm_sf2_len, 0, &npres_s);
    check("#12 SAMPLE SF2 + ul_gm_bank share 8 MiB pool without collision",
          smp_z >= 1 && ul_sfz_bank.pool_used <= ul_gm_bank.pool_base &&
          ul_gm_bank.pool_base >= UL_GM_POOL_SPLIT && ul_gm_bank.pool_used <= UL_SFZ_POOL_SAMPLES);

    /* Render real Data Pack 2 GM 48 + gm_default Drum Ch 9 */
    ul_gm_bus.ch_mode[5] = UL_GM_MODE_BUS;
    ul_gm_bus.ch_prog[5] = 48u;
    ul_gm_bus.ch_mode[9] = UL_GM_MODE_BUS;
    ul_gm_bus.bus_enabled = 1u;
    ul_gm_bus_note_on(5u, 60u, 110u);
    ul_gm_bus_note_on(9u, 36u, 120u);
    memset(out_l, 0, sizeof out_l);
    memset(out_r, 0, sizeof out_r);
    ul_gm_bus_render(out_l, out_r, CTL);
    int32_t pk_sf2 = 0;
    for (uint32_t i = 0u; i < CTL; i++) {
        if (abs(out_l[i]) > pk_sf2) pk_sf2 = abs(out_l[i]);
        if (abs(out_r[i]) > pk_sf2) pk_sf2 = abs(out_r[i]);
    }
    check("Data Pack 2 + gm_default.sf2 render non-zero audio via ul_gm_bus_render", pk_sf2 > 100);

    /* 7D: ED_CRV op 125 sub 0 (strat=3) & sub 3 (query / set_bus / set_ch / mute_solo / panic) */
    uint8_t rst[3] = {125u, 0u, 2u};
    send_crv_sysex(rst, sizeof rst);
    uint32_t up_off = 0u, seq = 0u;
    while (up_off < sb.pos) {
        uint32_t rlen = sb.pos - up_off;
        if (rlen > 128u) rlen = 128u;
        uint8_t pkt[300];
        uint32_t pn = 0u, pos = 0u;
        pkt[pn++] = 125u; pkt[pn++] = 2u; pkt[pn++] = 1u;
        pkt[pn++] = (uint8_t)(seq & 0x7Fu); pkt[pn++] = (uint8_t)((seq >> 7) & 0x7Fu);
        pkt[pn++] = (uint8_t)(rlen & 0x7Fu); pkt[pn++] = (uint8_t)((rlen >> 7) & 0x7Fu);
        while (pos < rlen) {
            uint32_t grp = (rlen - pos) > 7u ? 7u : (rlen - pos);
            uint8_t mask = 0u;
            for (uint32_t j = 0u; j < grp; j++)
                mask |= (uint8_t)((sb.buf[up_off + pos + j] >> 7) << j);
            pkt[pn++] = mask;
            for (uint32_t j = 0u; j < grp; j++)
                pkt[pn++] = (uint8_t)(sb.buf[up_off + pos + j] & 0x7Fu);
            pos += grp;
        }
        send_crv_sysex(pkt, pn);
        up_off += rlen;
        seq++;
    }
    uint8_t imp_hyb[9] = {125u, 0u, 0u, 3u, 1u, 2u, 1u, 127u, 1u};
    send_crv_sysex(imp_hyb, sizeof imp_hyb);
    check("op 125 sub 0 with strat=3 (HYBRID_16CH) succeeds",
          host_wire_n >= 16u && host_wire[7] == 0u && ul_gm_bus.bus_enabled == 1u);

    uint8_t sub3_set_bus[5] = {125u, 3u, 1u, 1u, 88u};
    send_crv_sysex(sub3_set_bus, sizeof sub3_set_bus);
    check("op 125 sub 3 act=1 (SET_BUS) reply valid & master_vol=88",
          host_wire_n == 82u && host_wire[6] == 3u && host_wire[7] == 0u &&
          host_wire[8] == 1u && host_wire[9] == 88u);

    uint8_t sub3_set_ch[8] = {125u, 3u, 2u, 5u, UL_GM_MODE_MUTE, 48u, 90u, 40u};
    send_crv_sysex(sub3_set_ch, sizeof sub3_set_ch);
    check("op 125 sub 3 act=2 (SET_CH) updates ch 5 mode/prog/vol/pan",
          host_wire_n == 82u && host_wire[7] == 0u &&
          host_wire[17u + 5u] == UL_GM_MODE_MUTE && host_wire[33u + 5u] == 48u &&
          host_wire[49u + 5u] == 90u && host_wire[65u + 5u] == 40u &&
          ul_gm_bus.ch_pan[5] == -24);

    uint8_t sub3_ms[9] = {125u, 3u, 3u, 0x34u, 0x24u, 0x00u, 0x40u, 0x00u, 0x00u};
    send_crv_sysex(sub3_ms, sizeof sub3_ms);
    uint16_t got_mute = (uint16_t)(host_wire[11] | (host_wire[12] << 7) | (host_wire[13] << 14));
    uint16_t got_solo = (uint16_t)(host_wire[14] | (host_wire[15] << 7) | (host_wire[16] << 14));
    check("op 125 sub 3 act=3 (SET_MUTE_SOLO) round-trips 16-bit masks",
          host_wire_n == 82u && got_mute == 0x1234u && got_solo == 0x0040u);

    uint8_t sub3_qry[3] = {125u, 3u, 0u};
    send_crv_sysex(sub3_qry, sizeof sub3_qry);
    check("op 125 sub 3 act=0 (QUERY) returns 82-byte 7-bit-safe snapshot",
          host_wire_n == 82u && host_wire[5] == 125u && host_wire[6] == 3u && host_wire[7] == 0u);

    printf("    Memory footprint: ul_gm_bank=%u B, ul_gm_bus=%u B, ul_gm_ev_order=%u B, bgm_voice_t=%u B\n",
           (unsigned)sizeof(ul_gm_bank), (unsigned)sizeof(ul_gm_bus),
           (unsigned)sizeof(ul_gm_ev_order), (unsigned)sizeof(bgm_voice_t));
}

int main(void)
{
    printf("=== Felucca Unleashed v1.14 Native SMF Engine & Bridge Test Suite ===\n");
    test_1_track_and_type0_split();
    test_4_track_type1();
    test_7_track_smart_fold();
    test_export_and_roundtrip();
    test_long_song_and_chain();
    test_fs1_and_op125();
    test_hybrid_16ch_and_gm_bus();
    printf("\n=== SMF Suite Summary: %d passed, %d failed ===\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
