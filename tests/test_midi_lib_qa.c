/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.32 QA: Portable MIDI Library Manager (ul_midi_lib.c):
 *   - Playlist CRUD, reordering, FLM1 serialization roundtrip
 *   - Per-song track -> Engine/Preset map (.fmr / FMR1) roundtrip & live apply
 *   - Non-destructive linear MIDI load + Pause/Resume/Stop tick preservation
 *   - On-demand export to 1024-step sequencer (ul_mlib_export_to_seq)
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

#include "../platform/fl_mc_posix.h"

static struct { volatile uint32_t notes, buttons; } fm1_in;
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static uint32_t up_pat_count(void) { return 0u; }
static int ul_up_pat_read(uint32_t rank, uint32_t step, uint8_t *note, uint8_t *flags, char *name12)
{ (void)rank; (void)step; (void)note; (void)flags; (void)name12; return 0; }

#define FELUCCA_OTA 1
#define FELUCCA_FLASH 0
#define FELUCCA_ID "FM-1_400"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v5.32"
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
static int32_t host_enc[7];
static uint32_t fm1_ticks(void) { return host_ticks; }
static uint32_t fm1_input_edges(int x) { uint32_t p = host_pressed; (void)x; host_pressed = 0; return p; }
static uint32_t fm1_input_note_edges(void) { uint32_t n = host_notes; host_notes = 0; return n; }
static int32_t fm1_enc_take(uint32_t e) { int32_t s = host_enc[e % 7u]; host_enc[e % 7u] = 0; return s; }
static void fm1_wdt_feed(void) { fm1_ms++; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void fm1_enter_update(const uint8_t *parm) { (void)parm; }
static uint16_t host_screen[480 * 360];
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) { (void)x; (void)y; (void)w; (void)h; (void)p; }
static struct { uint32_t stage; } felucca_dbg;
#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
#include "../firmware/src/menu_items.c"
#include "../firmware/src/icons.c"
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
static uint32_t host_slots[3u * 0x14000u / 4u];
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)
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
#define ST_PAYLOAD_MAX 3840u
#include "../firmware/src/project.c"
#include "../firmware/src/unleashed/fs1_ul.c"

/* Minimal valid SMF Type 0 file: 480 PPQN, 120 BPM, 4 quarter notes C4-E4-G4-C5 */
static const uint8_t TINY_MID[] = {
    'M','T','h','d', 0,0,0,6, 0,0, 0,1, 0x01,0xE0,
    'M','T','r','k', 0,0,0,39,
    0x00, 0xFF,0x51,0x03, 0x07,0xA1,0x20, /* 120 BPM */
    0x00, 0x90,60,100, 0x83,0x60, 0x80,60,0,
    0x00, 0x90,64,100, 0x83,0x60, 0x80,64,0,
    0x00, 0x90,67,100, 0x83,0x60, 0x80,67,0,
    0x00, 0x90,72,100, 0x83,0x60, 0x80,72,0,
    0x00, 0xFF,0x2F,0x00
};

int main(void)
{
    int fails = 0;
    printf("=== v5.32 MIDI LIBRARY MANAGER QA ===\n");

    memset(&song, 0, sizeof song);
    for (uint32_t i = 0u; i < G_COUNT; i++) song.g[i] = GP[i].def;
    song.g[G_BPM] = 120;
    memset(trk, 0, sizeof trk);
    memset(&ul_mlib, 0, sizeof ul_mlib);
    ul_mlib_init();

    /* L1: Playlist CRUD, reorder, and FLM1 roundtrip */
    {
        char buf[1024];
        int s0 = ul_mlib_add_song("INTRO.MID");
        int s1 = ul_mlib_add_song("ROCK_JAM.MID");
        int s2 = ul_mlib_add_song("MICRO_ETUDE.MID");
        ul_mlib_list_rename(2u, "LIVE SET");
        ul_mlib_list_add(2u, (uint8_t)s0);
        ul_mlib_list_add(2u, (uint8_t)s1);
        ul_mlib_list_add(2u, (uint8_t)s2);
        ul_mlib_list_move(2u, 2u, -1); /* swap s2 & s1 -> [s0, s2, s1] */
        uint32_t len = ul_mlib_serialize_lists(buf, sizeof buf);
        memset(&ul_mlib, 0, sizeof ul_mlib);
        ul_mlib_init();
        int prc = ul_mlib_parse_lists(buf, len);
        uint8_t si_pos1 = ul_mlib_list_song_idx(2u, 1u);
        int ok = (prc == 0 && strcmp(ul_mlib.lists[2].name, "LIVE SET") == 0 &&
                  ul_mlib_list_len(2u) == 3u &&
                  si_pos1 < ul_mlib.song_count &&
                  strcmp(ul_mlib.songs[si_pos1], "MICRO_ETUDE.MID") == 0);
        if (!ok) fails++;
        printf("  [%s] L1_PLAYLIST_FLM1_ROUNDTRIP len=%u items=%u\n",
               ok ? "PASS" : "FAIL", (unsigned)len, (unsigned)ul_mlib_list_len(2u));
    }

    /* L2: Per-song FMR1 engine/preset map roundtrip & live track apply */
    {
        char buf[512];
        ul_mlib_set_map_entry(0u, UL_LMID_DST_TRK, 0u, ENGI_PHYS2, 108u, 0u, 0u, 0);
        ul_mlib_set_map_entry(1u, UL_LMID_DST_TRK, 1u, ENGI_MORPHO_RD, 24u, 0u, 0u, -12);
        uint32_t len = ul_mlib_serialize_map(buf, sizeof buf);
        memset(ul_mlib.map, 0, sizeof ul_mlib.map);
        int prc = ul_mlib_parse_map(buf, len);
        ul_mlib_apply_map_to_tracks();
        int ok = (prc == 0 && ul_mlib.map[0].engine == ENGI_PHYS2 && ul_mlib.map[0].preset == 108u &&
                  trk[0].eng_req == ENGI_PHYS2 && trk[1].eng_req == ENGI_MORPHO_RD);
        if (!ok) fails++;
        printf("  [%s] L2_MAP_FMR1_APPLY t0=%u t1=%u\n",
               ok ? "PASS" : "FAIL", (unsigned)trk[0].eng_req, (unsigned)trk[1].eng_req);
    }

    /* L3: Linear playback load + Pause/Resume + on-demand EXPORT -> STEP */
    {
        ul_lmid_host_ensure_bound();
        int lrc = ul_lmid_load(TINY_MID, (uint32_t)sizeof TINY_MID);
        ul_lmid_play();
        ul_lmid_process_block(44100u, 22050u, NULL); /* advance ~0.5 s */
        ul_lmid_pause();
        ul_lmid_status_t st_p;
        ul_lmid_get_status(&st_p);
        uint32_t tick_p = st_p.cur_tick;
        ul_lmid_process_block(44100u, 4410u, NULL); /* paused: must NOT advance */
        ul_lmid_status_t st_p2;
        ul_lmid_get_status(&st_p2);
        ul_lmid_set_route(0u, UL_LMID_DST_TRK, 0u, 0u, 0u, 0, 0u);
        uint32_t ex = ul_mlib_export_to_seq(1u, 1u, 2u); /* 1-based inclusive Bar 1 -> 0-based [0,1) */
        int ok = (lrc == 0 && st_p.state == UL_LMID_PAUSED && tick_p > 0u && st_p2.cur_tick == tick_p && ex >= 1u);
        if (!ok) fails++;
        printf("  [%s] L3_LINEAR_PAUSE_EXPORT lrc=%d tick=%u paused_same=%d exported=%u\n",
               ok ? "PASS" : "FAIL", lrc, (unsigned)tick_p, st_p2.cur_tick == tick_p, (unsigned)ex);
        ul_lmid_stop();
    }

    /* L4: Verify 3 native FAM_SEQ MIDI Library pages registered in PAGES[] */
    {
        int found = 0;
        for (uint32_t i = 0u; i < NPAGES; i++) {
            if (PAGES[i].fam == FAM_SEQ &&
                (PAGES[i].graph == GR_MIDI_LIB || PAGES[i].graph == GR_MIDI_MIX || PAGES[i].graph == GR_MIDI_SEQ))
                found++;
        }
        int ok = (found == 3);
        if (!ok) fails++;
        printf("  [%s] L4_FAM_SEQ_PAGES found=%d/3\n", ok ? "PASS" : "FAIL", found);
    }

    /* L5: v5.44 regression - long .mid filenames, extension filter, and host tick binding on fs1 MIDI load */
    {
        const char *long_mid = "Johann Pachelbel - Canon in D___WWW.MIDISFREE.COM.mid";
        int s_long = ul_mlib_add_song(long_mid);
        int name_ok = (UL_MLIB_NAME_LEN >= 64u && FS1_NAME_LEN >= 64u &&
                       s_long >= 0 && strcmp(ul_mlib.songs[s_long], long_mid) == 0);
        int flt_ok = (ul_mlib_is_midi_name(long_mid) &&
                      ul_mlib_is_midi_name("demo.MIDI") &&
                      !ul_mlib_is_midi_name("_lists.flm") &&
                      !ul_mlib_is_midi_name("song.fmr"));
        fx_lmid_tick_fn = NULL;
        fs1.job_kind = FS1_KIND_MIDI;
        snprintf(fs1.job_path, sizeof fs1.job_path, "/data/midi/%s", long_mid);
        memcpy(fs1.buf, TINY_MID, sizeof TINY_MID);
        fs1_on_read_done(FS1_OK, (uint32_t)sizeof TINY_MID);
        int bind_ok = (fx_lmid_tick_fn != NULL && ul_lmid.loaded);
        int ok = (name_ok && flt_ok && bind_ok);
        if (!ok) fails++;
        printf("  [%s] L5_LONG_NAME_FILTER_AND_BIND name_ok=%d flt_ok=%d bind_ok=%d\n",
               ok ? "PASS" : "FAIL", name_ok, flt_ok, bind_ok);
    }

    /* L6: v5.45 - 256 songs, live delete sync, USR phrase save/preview/load, SPLIT->SONG */
    {
        memset(&ul_mlib, 0, sizeof ul_mlib);
        ul_mlib_init();
        int cap_ok = (UL_MLIB_MAX_SONGS >= 256u);
        for (int i = 0; i < 150; i++) {
            char nm[32];
            snprintf(nm, sizeof nm, "SONG_%03d.MID", i);
            if (ul_mlib_add_song(nm) < 0) cap_ok = 0;
        }
        int added_ok = (ul_mlib.song_count == 150u);
        /* Simulate fs1 rescan containing only 2 files (live deletion of other 148) */
        fs1.available = 1u;
        fs1.scanned[FS1_KIND_MIDI] = 1u;
        fs1.count[FS1_KIND_MIDI] = 2u;
        strcpy(fs1.names[FS1_KIND_MIDI][0], "SONG_042.MID");
        strcpy(fs1.names[FS1_KIND_MIDI][1], "NEW_TRACK.MID");
        ul_mlib.loaded_song = 42u; /* "SONG_042.MID" */
        fs1.ui_ver++;
        ul_mlib.last_fs1_ver = 0xFFFFFFFFu;
        ul_mlib_sync_from_fs1();
        int del_ok = (ul_mlib.song_count == 2u &&
                      ul_mlib.loaded_song < ul_mlib.song_count &&
                      strcmp(ul_mlib.songs[ul_mlib.loaded_song], "SONG_042.MID") == 0);
        /* USR Pattern Phrase save -> preview -> load */
        ul_usr_phr_sync_clear();
        step_clear(&trk[0].step[0]);
        trk[0].step[0].time = ST_NOTE; trk[0].step[0].n = 1u; trk[0].step[0].note[0] = 60u;
        step_set_vel(&trk[0].step[0], 100u);
        trk[0].p[P_SLEN] = 16; trk[0].p[P_SDIV] = 2;
        int save_rc = ul_usr_phr_save_track(&trk[0], "MY_GROOVE");
        step_t pv[128]; uint16_t plen = 0; uint8_t pdiv = 0, pswg = 0, pgat = 0;
        int pv_ok = ul_usr_phr_fill_preview(0u, pv, &plen, &pdiv, &pswg, &pgat) && step_on(&pv[0]) && pv[0].note[0] == 60u;
        int ld_ok = ul_usr_phr_load_to_track(&trk[1], 0u) && step_on(&trk[1].step[0]) && trk[1].step[0].note[0] == 60u;
        int usr_ok = (save_rc == 0 && ul_usr_phr_count() == 1u &&
                      strcmp(ul_usr_phr_label(0u), "MY_GROOVE") == 0 && pv_ok && ld_ok);
        /* SPLIT -> SONG CHAIN */
        ul_lmid_host_ensure_bound();
        (void)ul_lmid_load(TINY_MID, (uint32_t)sizeof TINY_MID);
        uint32_t sects = ul_mlib_split_to_song_chain(2u, 1u);
        int split_ok = (sects >= 1u);
        int ok = (cap_ok && added_ok && del_ok && usr_ok && split_ok);
        if (!ok) fails++;
        printf("  [%s] L6_V545_256_RESCAN_USR_SPLIT cap=%d added=%d del=%d usr=%d split=%u\n",
               ok ? "PASS" : "FAIL", cap_ok, added_ok, del_ok, usr_ok, (unsigned)sects);
    }

    printf("MIDI_LIB_QA: total_failures=%d\n", fails);
    return fails ? 1 : 0;
}
