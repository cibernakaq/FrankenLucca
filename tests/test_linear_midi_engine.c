/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Unit tests for Linear MIDI Track Engine (ul_midi_linear.h / ul_midi_linear.c):
 *   a) Long piece > 64 bars (> 1024 steps) with zero truncation
 *   b) Overlapping same-pitch/poly notes + CC64/CC1/CC7/CC11 + PitchBend + ChAT + PolyAT + Program
 *   c) Mid-song Tempo Change (0xFF 0x51) sample-accurate rate adaptation
 *   d) Seek bar & Loop A-B wrap + Pause/Stop releasing held notes & CC64 cleanly (zero stuck notes)
 *   e) Per-track Mute/Solo isolation, transpose, T1..T8 & GM BUS smart auto-routing
 *   f) EXTRACT A-B -> STEP (bars 2..5 & 1024-step span, chords, ST_TIE, drums)
 *   g) Chunked upload staging & ED_CRV op 92 subops 0..8
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../firmware/src/unleashed/ul_midi_linear.c"

/* ------------------------ Minimal Dynamic SMF Builder -------------------- */

typedef struct {
    uint8_t *data;
    uint32_t len;
    uint32_t cap;
} smf_buf_t;

static void sb_init(smf_buf_t *b)
{
    b->cap  = 4096u;
    b->len  = 0u;
    b->data = (uint8_t *)malloc(b->cap);
}

static void sb_free(smf_buf_t *b)
{
    free(b->data);
    b->data = NULL;
    b->len  = 0u;
    b->cap  = 0u;
}

static void sb_push(smf_buf_t *b, uint8_t v)
{
    if (b->len >= b->cap) {
        b->cap *= 2u;
        b->data = (uint8_t *)realloc(b->data, b->cap);
    }
    b->data[b->len++] = v;
}

static void sb_push_bytes(smf_buf_t *b, const void *p, uint32_t n)
{
    const uint8_t *s = (const uint8_t *)p;
    uint32_t i;
    for (i = 0u; i < n; i++) sb_push(b, s[i]);
}

static void sb_be16(smf_buf_t *b, uint16_t v)
{
    sb_push(b, (uint8_t)((v >> 8) & 0xFFu));
    sb_push(b, (uint8_t)(v & 0xFFu));
}

static void sb_be32(smf_buf_t *b, uint32_t v)
{
    sb_push(b, (uint8_t)((v >> 24) & 0xFFu));
    sb_push(b, (uint8_t)((v >> 16) & 0xFFu));
    sb_push(b, (uint8_t)((v >> 8) & 0xFFu));
    sb_push(b, (uint8_t)(v & 0xFFu));
}

static void sb_vlq(smf_buf_t *b, uint32_t v)
{
    uint8_t tmp[4];
    uint32_t n = 0u;
    tmp[n++] = (uint8_t)(v & 0x7Fu);
    while (v >= 0x80u && n < 4u) {
        v >>= 7;
        tmp[n++] = (uint8_t)((v & 0x7Fu) | 0x80u);
    }
    while (n > 0u) sb_push(b, tmp[--n]);
}

static uint32_t sb_begin_mtrk(smf_buf_t *b)
{
    sb_push_bytes(b, "MTrk", 4u);
    uint32_t len_pos = b->len;
    sb_be32(b, 0u);
    return len_pos;
}

static void sb_end_mtrk(smf_buf_t *b, uint32_t len_pos, uint32_t delta_eot)
{
    sb_vlq(b, delta_eot);
    sb_push(b, 0xFFu);
    sb_push(b, 0x2Fu);
    sb_push(b, 0x00u);
    uint32_t chunk_len = b->len - (len_pos + 4u);
    b->data[len_pos + 0u] = (uint8_t)((chunk_len >> 24) & 0xFFu);
    b->data[len_pos + 1u] = (uint8_t)((chunk_len >> 16) & 0xFFu);
    b->data[len_pos + 2u] = (uint8_t)((chunk_len >> 8) & 0xFFu);
    b->data[len_pos + 3u] = (uint8_t)(chunk_len & 0xFFu);
}

static void sb_meta_name(smf_buf_t *b, uint32_t delta, const char *name)
{
    uint32_t nl = (uint32_t)strlen(name);
    sb_vlq(b, delta);
    sb_push(b, 0xFFu);
    sb_push(b, 0x03u);
    sb_vlq(b, nl);
    sb_push_bytes(b, name, nl);
}

static void sb_meta_tempo(smf_buf_t *b, uint32_t delta, uint32_t us_per_q)
{
    sb_vlq(b, delta);
    sb_push(b, 0xFFu);
    sb_push(b, 0x51u);
    sb_push(b, 0x03u);
    sb_push(b, (uint8_t)((us_per_q >> 16) & 0xFFu));
    sb_push(b, (uint8_t)((us_per_q >> 8) & 0xFFu));
    sb_push(b, (uint8_t)(us_per_q & 0xFFu));
}

static void sb_meta_timesig(smf_buf_t *b, uint32_t delta, uint8_t num, uint8_t den_pow)
{
    sb_vlq(b, delta);
    sb_push(b, 0xFFu);
    sb_push(b, 0x58u);
    sb_push(b, 0x04u);
    sb_push(b, num);
    sb_push(b, den_pow);
    sb_push(b, 24u);
    sb_push(b, 8u);
}

static void sb_note_on(smf_buf_t *b, uint32_t delta, uint8_t ch, uint8_t note, uint8_t vel)
{
    sb_vlq(b, delta);
    sb_push(b, (uint8_t)(0x90u | (ch & 15u)));
    sb_push(b, (uint8_t)(note & 0x7Fu));
    sb_push(b, (uint8_t)(vel & 0x7Fu));
}

static void sb_note_off(smf_buf_t *b, uint32_t delta, uint8_t ch, uint8_t note)
{
    sb_vlq(b, delta);
    sb_push(b, (uint8_t)(0x80u | (ch & 15u)));
    sb_push(b, (uint8_t)(note & 0x7Fu));
    sb_push(b, 0u);
}

static void sb_cc(smf_buf_t *b, uint32_t delta, uint8_t ch, uint8_t cc, uint8_t val)
{
    sb_vlq(b, delta);
    sb_push(b, (uint8_t)(0xB0u | (ch & 15u)));
    sb_push(b, (uint8_t)(cc & 0x7Fu));
    sb_push(b, (uint8_t)(val & 0x7Fu));
}

static void sb_prog(smf_buf_t *b, uint32_t delta, uint8_t ch, uint8_t prog)
{
    sb_vlq(b, delta);
    sb_push(b, (uint8_t)(0xC0u | (ch & 15u)));
    sb_push(b, (uint8_t)(prog & 0x7Fu));
}

static void sb_bend(smf_buf_t *b, uint32_t delta, uint8_t ch, uint16_t val14)
{
    sb_vlq(b, delta);
    sb_push(b, (uint8_t)(0xE0u | (ch & 15u)));
    sb_push(b, (uint8_t)(val14 & 0x7Fu));
    sb_push(b, (uint8_t)((val14 >> 7) & 0x7Fu));
}

static void sb_ch_at(smf_buf_t *b, uint32_t delta, uint8_t ch, uint8_t press)
{
    sb_vlq(b, delta);
    sb_push(b, (uint8_t)(0xD0u | (ch & 15u)));
    sb_push(b, (uint8_t)(press & 0x7Fu));
}

static void sb_poly_at(smf_buf_t *b, uint32_t delta, uint8_t ch, uint8_t note, uint8_t press)
{
    sb_vlq(b, delta);
    sb_push(b, (uint8_t)(0xA0u | (ch & 15u)));
    sb_push(b, (uint8_t)(note & 0x7Fu));
    sb_push(b, (uint8_t)(press & 0x7Fu));
}

/* ------------------------ Sink Event Capture ----------------------------- */

typedef struct {
    uint8_t  kind; /* 0=off,1=on,2=cc,3=bend,4=chat,5=polyat,6=prog */
    uint8_t  dst_mode;
    uint8_t  dst_idx;
    uint8_t  ch;
    uint8_t  d1;
    uint8_t  d2;
    uint16_t val14;
} cap_ev_t;

#define CAP_MAX 4096u
static cap_ev_t g_cap[CAP_MAX];
static uint32_t g_cap_n = 0u;
static uint32_t g_cnt_on = 0u, g_cnt_off = 0u, g_cnt_cc = 0u;
static uint32_t g_cnt_bend = 0u, g_cnt_chat = 0u, g_cnt_poly = 0u, g_cnt_prog = 0u;

static void cap_reset(void)
{
    g_cap_n = 0u;
    g_cnt_on = g_cnt_off = g_cnt_cc = 0u;
    g_cnt_bend = g_cnt_chat = g_cnt_poly = g_cnt_prog = 0u;
}

static void cap_push(uint8_t kind, uint8_t dm, uint8_t di, uint8_t ch, uint8_t d1, uint8_t d2, uint16_t v14)
{
    if (g_cap_n < CAP_MAX) {
        g_cap[g_cap_n].kind = kind;
        g_cap[g_cap_n].dst_mode = dm;
        g_cap[g_cap_n].dst_idx = di;
        g_cap[g_cap_n].ch = ch;
        g_cap[g_cap_n].d1 = d1;
        g_cap[g_cap_n].d2 = d2;
        g_cap[g_cap_n].val14 = v14;
        g_cap_n++;
    }
}

static void sink_note_on(uint8_t dm, uint8_t di, uint8_t ch, uint8_t n, uint8_t v)
{
    g_cnt_on++;
    cap_push(1u, dm, di, ch, n, v, 0u);
}

static void sink_note_off(uint8_t dm, uint8_t di, uint8_t ch, uint8_t n)
{
    g_cnt_off++;
    cap_push(0u, dm, di, ch, n, 0u, 0u);
}

static void sink_cc(uint8_t dm, uint8_t di, uint8_t ch, uint8_t cc, uint8_t val)
{
    g_cnt_cc++;
    cap_push(2u, dm, di, ch, cc, val, 0u);
}

static void sink_bend(uint8_t dm, uint8_t di, uint8_t ch, uint16_t v14)
{
    g_cnt_bend++;
    cap_push(3u, dm, di, ch, 0u, 0u, v14);
}

static void sink_chat(uint8_t dm, uint8_t di, uint8_t ch, uint8_t p)
{
    g_cnt_chat++;
    cap_push(4u, dm, di, ch, p, 0u, 0u);
}

static void sink_polyat(uint8_t dm, uint8_t di, uint8_t ch, uint8_t n, uint8_t p)
{
    g_cnt_poly++;
    cap_push(5u, dm, di, ch, n, p, 0u);
}

static void sink_prog(uint8_t dm, uint8_t di, uint8_t ch, uint8_t pr)
{
    g_cnt_prog++;
    cap_push(6u, dm, di, ch, pr, 0u, 0u);
}

static const ul_lmid_sink_t g_test_sink = {
    sink_note_on, sink_note_off, sink_cc, sink_bend, sink_chat, sink_polyat, sink_prog
};

/* ------------------------ CRV Reply Capture ------------------------------ */

static uint8_t  g_crv_buf[512];
static uint32_t g_crv_len = 0u;

static void crv_emit_b(uint8_t b)
{
    if (g_crv_len < sizeof(g_crv_buf))
        g_crv_buf[g_crv_len++] = b;
}

static int g_failures = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        printf("FAIL [%s:%d]: %s\n", __FILE__, __LINE__, (msg)); \
        g_failures++; \
    } \
} while (0)

/* ------------------------ Test A: >64 Bars (>1024 Steps) ----------------- */

static void test_long_song_no_truncation(void)
{
    smf_buf_t b;
    ul_lmid_status_t st;
    uint32_t lp, bar;
    uint32_t sr = 44100u;

    printf("Test A: Long song (>64 bars / >1024 steps) zero truncation...\n");
    sb_init(&b);
    sb_push_bytes(&b, "MThd", 4u);
    sb_be32(&b, 6u);
    sb_be16(&b, 1u);   /* Type 1 */
    sb_be16(&b, 2u);   /* 2 MTrks */
    sb_be16(&b, 480u); /* 480 PPQN */

    /* Track 0: Meta */
    lp = sb_begin_mtrk(&b);
    sb_meta_name(&b, 0u, "LongMaster");
    sb_meta_timesig(&b, 0u, 4u, 2u); /* 4/4 */
    sb_meta_tempo(&b, 0u, 500000u);  /* 120 BPM */
    sb_end_mtrk(&b, lp, 0u);

    /* Track 1: 80 bars (1280 16th steps), 4 quarter notes per bar = 320 notes */
    lp = sb_begin_mtrk(&b);
    sb_meta_name(&b, 0u, "PianoLead");
    sb_prog(&b, 0u, 0u, 0u);
    for (bar = 0u; bar < 80u; bar++) {
        uint32_t beat;
        for (beat = 0u; beat < 4u; beat++) {
            uint8_t note = (uint8_t)(48u + ((bar + beat) % 24u));
            sb_note_on(&b, 0u, 0u, note, 100u);
            sb_note_off(&b, 240u, 0u, note);
            /* Advance remainder of beat (240 ticks) before next note */
            if (beat + 1u < 4u || bar + 1u < 80u) {
                /* Put delta on next event by writing a dummy? Easier: delta on next note_on! */
            }
            /* Wait: to advance 240 ticks cleanly before next note_on, pass delta=240 on next note_on:
             * we can do note_on(delta=beat_gap), note_off(240) */
            break;
        }
        break;
    }
    /* Rewrite Track 1 cleanly with exact delta=240 gaps */
    b.len = lp - 4u;
    lp = sb_begin_mtrk(&b);
    sb_meta_name(&b, 0u, "PianoLead");
    sb_prog(&b, 0u, 0u, 0u);
    for (bar = 0u; bar < 80u; bar++) {
        uint32_t beat;
        for (beat = 0u; beat < 4u; beat++) {
            uint8_t note = (uint8_t)(48u + ((bar + beat) % 24u));
            uint32_t gap = (bar == 0u && beat == 0u) ? 0u : 240u;
            sb_note_on(&b, gap, 0u, note, (uint8_t)(80u + (bar == 78u ? 30u : 0u)));
            sb_note_off(&b, 240u, 0u, note);
        }
    }
    sb_end_mtrk(&b, lp, 240u); /* Total ticks = 80 * 1920 = 153600 */

    ul_lmid_init();
    CHECK(ul_lmid_load(b.data, b.len) == 0, "load 80-bar SMF succeeds");
    ul_lmid_get_status(&st);
    CHECK(st.loaded == 1u, "loaded == 1");
    CHECK(st.total_bars == 80u, "total_bars == 80");
    CHECK(st.total_ticks == 80u * 1920u, "total_ticks == 153600");
    CHECK(st.total_events > 640u, "all 640+ events preserved without truncation");

    /* Seek past step 1024 (bar 64 = step 1024) to bar 78 (step 1248) and play 2 bars */
    cap_reset();
    ul_lmid_seek_bar(78u);
    ul_lmid_play();
    /* At 120 BPM, 2 bars = 4 seconds */
    for (uint32_t k = 0u; k < (sr * 4u + 127u) / 128u; k++)
        ul_lmid_process_block(sr, 128u, &g_test_sink);

    CHECK(g_cnt_on == 8u, "bars 78..79 emitted all 8 quarter notes past step 1024");
    CHECK(g_cnt_off == 8u, "bars 78..79 emitted all 8 note-offs");
    CHECK(g_cap[0].d2 == 110u, "bar 78 note velocity preserved accurately");

    ul_lmid_get_status(&st);
    CHECK(st.state == UL_LMID_STOPPED, "song auto-stops cleanly at end");
    CHECK(st.active_notes_count == 0u, "zero active notes at song end");

    ul_lmid_unload();
    sb_free(&b);
}

/* ------------------------ Test B: Expressive & Overlapping Polyphony ----- */

static void test_expressive_and_overlapping_notes(void)
{
    smf_buf_t b;
    ul_lmid_status_t st;
    uint32_t lp;
    uint32_t sr = 48000u; /* 120 BPM, 480 PPQN => 960 ticks/sec => 1 tick = 50 samples */

    printf("Test B: Overlapping same-pitch notes + expressive CC/Bend/AT...\n");
    sb_init(&b);
    sb_push_bytes(&b, "MThd", 4u);
    sb_be32(&b, 6u);
    sb_be16(&b, 1u);
    sb_be16(&b, 1u);   /* Single Type 1 MTrk with Tempo + Channel 2 events */
    sb_be16(&b, 480u);

    lp = sb_begin_mtrk(&b);
    sb_meta_name(&b, 0u, "ExpressiveLead");
    sb_meta_tempo(&b, 0u, 500000u);
    sb_prog(&b, 0u, 2u, 42u);         /* Program 42 on ch 2 */
    sb_cc(&b, 0u, 2u, 7u, 110u);      /* CC7 Volume */
    sb_cc(&b, 0u, 2u, 11u, 100u);     /* CC11 Expression */
    sb_cc(&b, 0u, 2u, 1u, 88u);       /* CC1 Mod Wheel */
    sb_cc(&b, 0u, 2u, 64u, 127u);     /* CC64 Sustain Down */
    sb_bend(&b, 0u, 2u, 12288u);      /* Pitch Bend +50% */
    sb_note_on(&b, 0u, 2u, 60u, 90u); /* C4 #1 ON at tick 0 */
    sb_poly_at(&b, 120u, 2u, 60u, 73u); /* Poly AT at tick 120 */
    sb_ch_at(&b, 0u, 2u, 65u);        /* Channel AT at tick 120 */
    sb_note_on(&b, 120u, 2u, 60u, 115u); /* Overlapping C4 #2 ON at tick 240 */
    sb_note_on(&b, 0u, 2u, 64u, 95u);    /* E4 ON at tick 240 */
    sb_note_off(&b, 240u, 2u, 60u);   /* C4 #1 OFF at tick 480 (C4 #2 still held!) */
    sb_note_off(&b, 240u, 2u, 60u);   /* C4 #2 OFF at tick 720 */
    sb_note_off(&b, 0u, 2u, 64u);     /* E4 OFF at tick 720 */
    sb_cc(&b, 120u, 2u, 64u, 0u);     /* CC64 Sustain Up at tick 840 */
    sb_end_mtrk(&b, lp, 120u);        /* End at tick 960 */

    ul_lmid_init();
    CHECK(ul_lmid_load(b.data, b.len) == 0, "load expressive SMF");
    cap_reset();
    ul_lmid_play();

    /* Advance 600 ticks = 30000 samples (after C4 #1 NoteOff at 480, before C4 #2 NoteOff at 720) */
    ul_lmid_process_block(sr, 30000u, &g_test_sink);
    ul_lmid_get_status(&st);
    CHECK(g_cnt_prog == 1u && g_cap[0].d1 == 42u, "Program Change 42 received");
    CHECK(g_cnt_cc == 4u, "CC7, CC11, CC1, CC64=127 received");
    CHECK(g_cnt_bend == 1u, "Pitch Bend received");
    CHECK(g_cnt_poly == 1u, "Poly Aftertouch received");
    CHECK(g_cnt_chat == 1u, "Channel Aftertouch received");
    CHECK(g_cnt_on == 3u, "both overlapping C4 NoteOns + E4 NoteOn received");
    CHECK(g_cnt_off == 0u, "C4 not prematurely killed at tick 480 while second C4 overlaps");
    CHECK(st.active_notes_count == 2u, "C4 (count 1) + E4 (count 1) remain active at tick 600");

    /* Advance remaining 400 ticks = 20000 samples */
    ul_lmid_process_block(sr, 20000u, &g_test_sink);
    ul_lmid_get_status(&st);
    CHECK(g_cnt_off == 2u, "C4 & E4 NoteOffs emitted at tick 720");
    CHECK(g_cnt_cc == 5u, "CC64=0 sustain release emitted at tick 840");
    CHECK(st.active_notes_count == 0u, "all notes released");

    /* Verify Pitch Bend value */
    int found_bend = 0, found_cc1 = 0, found_cc11 = 0, found_poly = 0, found_chat = 0;
    for (uint32_t i = 0u; i < g_cap_n; i++) {
        if (g_cap[i].kind == 3u && g_cap[i].val14 == 12288u) found_bend = 1;
        if (g_cap[i].kind == 2u && g_cap[i].d1 == 1u && g_cap[i].d2 == 88u) found_cc1 = 1;
        if (g_cap[i].kind == 2u && g_cap[i].d1 == 11u && g_cap[i].d2 == 100u) found_cc11 = 1;
        if (g_cap[i].kind == 5u && g_cap[i].d1 == 60u && g_cap[i].d2 == 73u) found_poly = 1;
        if (g_cap[i].kind == 4u && g_cap[i].d1 == 65u) found_chat = 1;
    }
    CHECK(found_bend && found_cc1 && found_cc11 && found_poly && found_chat,
          "all expressive MIDI values matched exactly");

    ul_lmid_unload();
    sb_free(&b);
}

/* ------------------------ Test C: Mid-Song Tempo Change ------------------ */

static void test_mid_song_tempo_change(void)
{
    smf_buf_t b;
    ul_lmid_status_t st;
    uint32_t lp;
    uint32_t sr = 44100u;

    printf("Test C: Mid-song Tempo Change (120 BPM -> 240 BPM)...\n");
    sb_init(&b);
    sb_push_bytes(&b, "MThd", 4u);
    sb_be32(&b, 6u);
    sb_be16(&b, 1u);
    sb_be16(&b, 2u);
    sb_be16(&b, 480u);

    /* Track 0: 120 BPM at tick 0, 240 BPM at tick 1920 (bar 1) */
    lp = sb_begin_mtrk(&b);
    sb_meta_tempo(&b, 0u, 500000u);    /* 120 BPM = 960 ticks/sec */
    sb_meta_tempo(&b, 1920u, 250000u); /* 240 BPM = 1920 ticks/sec */
    sb_end_mtrk(&b, lp, 3840u);

    /* Track 1: notes at tick 0, 1920, 3840, 5760 */
    lp = sb_begin_mtrk(&b);
    sb_note_on(&b, 0u, 0u, 60u, 100u);
    sb_note_off(&b, 480u, 0u, 60u);
    sb_note_on(&b, 1440u, 0u, 62u, 100u); /* tick 1920 */
    sb_note_off(&b, 480u, 0u, 62u);
    sb_note_on(&b, 1440u, 0u, 64u, 100u); /* tick 3840 */
    sb_note_off(&b, 480u, 0u, 64u);
    sb_note_on(&b, 1440u, 0u, 65u, 100u); /* tick 5760 */
    sb_note_off(&b, 480u, 0u, 65u);
    sb_end_mtrk(&b, lp, 0u);

    ul_lmid_init();
    CHECK(ul_lmid_load(b.data, b.len) == 0, "load multi-tempo SMF");
    cap_reset();
    ul_lmid_play();

    /* Process exactly 2.0 seconds at 44100 Hz: at 120 BPM (960 ticks/s) => tick 1920 */
    ul_lmid_process_block(sr, sr * 2u, &g_test_sink);
    ul_lmid_get_status(&st);
    CHECK(st.cur_tick >= 1919u && st.cur_tick <= 1921u, "2.0s at 120 BPM reaches tick 1920");
    CHECK(st.cur_bpm_x10 == 2400u, "active tempo updated to 240.0 BPM at tick 1920");

    /* Process 1.0 more second: at 240 BPM (1920 ticks/s) => tick 3840 */
    ul_lmid_process_block(sr, sr, &g_test_sink);
    ul_lmid_get_status(&st);
    CHECK(st.cur_tick >= 3839u && st.cur_tick <= 3841u, "next 1.0s at 240 BPM advances +1920 ticks to 3840");

    /* Also test mid-block tempo boundary crossing with a single 3.0s block from start */
    ul_lmid_stop();
    cap_reset();
    ul_lmid_play();
    ul_lmid_process_block(sr, sr * 3u, &g_test_sink);
    ul_lmid_get_status(&st);
    CHECK(st.cur_tick >= 3839u && st.cur_tick <= 3841u, "single block crossing tempo boundary hits tick 3840 accurately");
    CHECK(g_cnt_on == 3u, "notes at ticks 0, 1920, 3840 emitted on exact boundary");

    ul_lmid_unload();
    sb_free(&b);
}

/* ------------------------ Test D: Seek & Loop A-B Zero Stuck Notes ------- */

static void test_seek_and_loop_no_stuck_notes(void)
{
    smf_buf_t b;
    ul_lmid_status_t st;
    uint32_t lp;
    uint32_t sr = 48000u;

    printf("Test D: Seek bar & Loop A-B wrap zero stuck notes...\n");
    sb_init(&b);
    sb_push_bytes(&b, "MThd", 4u);
    sb_be32(&b, 6u);
    sb_be16(&b, 1u);
    sb_be16(&b, 2u);
    sb_be16(&b, 480u);

    lp = sb_begin_mtrk(&b);
    sb_meta_tempo(&b, 0u, 500000u);
    sb_end_mtrk(&b, lp, 4u * 1920u); /* 4 bars */

    /* Long held chord + sustain pedal from bar 0 to bar 3, plus bar 1 note, plus bar 2 trailing note */
    lp = sb_begin_mtrk(&b);
    sb_cc(&b, 0u, 0u, 64u, 127u);      /* tick 0: sustain on */
    sb_note_on(&b, 0u, 0u, 60u, 100u); /* tick 0 */
    sb_note_on(&b, 0u, 0u, 67u, 100u); /* tick 0 */
    sb_note_on(&b, 1920u, 0u, 64u, 95u); /* tick 1920 (bar 1) */
    sb_note_off(&b, 480u, 0u, 64u);      /* tick 2400 */
    sb_note_on(&b, 2400u, 0u, 72u, 105u); /* tick 4800 (bar 2 beat 2) */
    sb_note_off(&b, 2400u, 0u, 72u);     /* tick 7200 (bar 3 beat 3 - past bar 3!) */
    sb_note_off(&b, 0u, 0u, 60u);
    sb_note_off(&b, 0u, 0u, 67u);
    sb_cc(&b, 0u, 0u, 64u, 0u);
    sb_end_mtrk(&b, lp, 480u);

    ul_lmid_init();
    CHECK(ul_lmid_load(b.data, b.len) == 0, "load loop test SMF");

    /* Play 0.5 sec into bar 0 so C4, G4 and CC64=127 are held */
    cap_reset();
    ul_lmid_play();
    ul_lmid_process_block(sr, sr / 2u, &g_test_sink);
    ul_lmid_get_status(&st);
    CHECK(st.active_notes_count == 2u, "2 held notes before seek");

    /* Seek to bar 2 -> must flush C4, G4 NoteOffs + CC64=0 immediately */
    ul_lmid_seek_bar(2u);
    ul_lmid_get_status(&st);
    CHECK(st.cur_bar == 2u, "seek_bar(2) landed on bar 2");
    CHECK(st.active_notes_count == 0u, "zero stuck notes after seek_bar");
    CHECK(g_cnt_off == 2u, "both held notes received NoteOff on seek");

    int saw_cc64_zero = 0;
    for (uint32_t i = 0u; i < g_cap_n; i++) {
        if (g_cap[i].kind == 2u && g_cap[i].d1 == 64u && g_cap[i].d2 == 0u)
            saw_cc64_zero = 1;
    }
    CHECK(saw_cc64_zero, "CC64=0 emitted on seek");

    /* Now test Loop A-B [bar 1, bar 3): seek to bar 1, play 4.5s (one full 2-bar loop + wrap) */
    ul_lmid_set_loop(1u, 1u, 3u);
    ul_lmid_seek_bar(1u);
    cap_reset();
    /* 120 BPM in 4/4 => 2 bars = 4.0 sec. Advance 4.5s -> wraps bar 3 -> bar 1 and replays E4! */
    for (uint32_t k = 0u; k < (sr * 45u / 10u) / 128u; k++)
        ul_lmid_process_block(sr, 128u, &g_test_sink);

    ul_lmid_get_status(&st);
    CHECK(st.cur_bar == 1u, "loop wrapped cleanly back to bar 1");
    /* Note 64 (bar 1) played twice, note 72 (bar 2) played once and flushed at wrap -> 3 NoteOns, 2 NoteOffs */
    CHECK(g_cnt_on == 3u, "loop emitted bar 1 twice + bar 2 once");
    CHECK(g_cnt_off >= 2u, "loop wrap flushed bar 2 held note cleanly");

    /* Pause while note might be held, then Stop */
    ul_lmid_seek_bar(2u);
    ul_lmid_process_block(sr, sr, &g_test_sink); /* tick 4800 -> note 72 active */
    ul_lmid_get_status(&st);
    CHECK(st.active_notes_count == 1u, "note 72 active before pause");
    ul_lmid_pause();
    ul_lmid_get_status(&st);
    CHECK(st.active_notes_count == 0u && st.state == UL_LMID_PAUSED, "pause flushes active notes");

    ul_lmid_play();
    ul_lmid_stop();
    ul_lmid_get_status(&st);
    CHECK(st.active_notes_count == 0u && st.state == UL_LMID_STOPPED, "stop flushes and resets");

    ul_lmid_unload();
    sb_free(&b);
}

/* ------------------------ Test E: Mute/Solo & T1..T8 / GM BUS Routing ---- */

static void test_routing_mute_solo_and_gm_bus(void)
{
    smf_buf_t b;
    ul_lmid_source_t src;
    ul_lmid_status_t st;
    uint32_t lp, t;
    uint32_t sr = 44100u;

    printf("Test E: 11-track smart T1..T8 + GM BUS routing & Mute/Solo isolation...\n");
    sb_init(&b);
    sb_push_bytes(&b, "MThd", 4u);
    sb_be32(&b, 6u);
    sb_be16(&b, 1u);
    sb_be16(&b, 12u); /* Track 0 meta + 11 musical tracks (10 melodic + 1 drum) */
    sb_be16(&b, 480u);

    lp = sb_begin_mtrk(&b);
    sb_meta_tempo(&b, 0u, 500000u);
    sb_end_mtrk(&b, lp, 1920u);

    for (t = 0u; t < 11u; t++) {
        uint8_t ch = (t == 10u) ? 9u : (t == 9u ? 10u : (uint8_t)t);
        char tname[16];
        snprintf(tname, sizeof(tname), (t == 10u) ? "Drums" : "Synth%u", (unsigned)t);
        lp = sb_begin_mtrk(&b);
        sb_meta_name(&b, 0u, tname);
        sb_prog(&b, 0u, ch, (uint8_t)(t * 5u));
        sb_note_on(&b, 0u, ch, (uint8_t)(48u + t), 100u);
        sb_note_off(&b, 960u, ch, (uint8_t)(48u + t));
        sb_end_mtrk(&b, lp, 0u);
    }

    ul_lmid_init();
    CHECK(ul_lmid_load(b.data, b.len) == 0, "load 11-source SMF");
    ul_lmid_get_status(&st);
    CHECK(st.num_sources == 11u, "11 logical sources detected");

    /* Verify smart auto-routing: 7 melodic -> T1..T7, drum -> T8 (idx 7), overflow -> GM BUS */
    uint32_t trk_cnt = 0u, gm_cnt = 0u;
    uint8_t drum_dst_mode = 255u, drum_dst_idx = 255u;
    for (t = 0u; t < 11u; t++) {
        CHECK(ul_lmid_get_source(t, &src) == 0, "get_source succeeds");
        if (src.dst_mode == UL_LMID_DST_TRK) trk_cnt++;
        else if (src.dst_mode == UL_LMID_DST_GM) gm_cnt++;
        if (src.is_drum) {
            drum_dst_mode = src.dst_mode;
            drum_dst_idx  = src.dst_idx;
        }
    }
    CHECK(trk_cnt == 8u, "exactly 8 sources routed to T1..T8");
    CHECK(gm_cnt == 3u, "3 overflow sources routed to GM BUS");
    CHECK(drum_dst_mode == UL_LMID_DST_TRK && drum_dst_idx == 7u, "drum track routed to T8");

    /* Start playing so notes turn on at tick 0 */
    cap_reset();
    ul_lmid_play();
    ul_lmid_process_block(sr, 256u, &g_test_sink);
    CHECK(g_cnt_on == 11u, "all 11 sources emitted NoteOn");
    ul_lmid_get_status(&st);
    CHECK(st.active_notes_count == 11u, "11 active notes across TRK + GM");

    /* Mute source 0 -> immediate NoteOff for source 0 only */
    cap_reset();
    CHECK(ul_lmid_set_route(0u, UL_LMID_DST_TRK, 0u, 1u, 0u, 0, 0u) == 0, "mute source 0");
    CHECK(g_cnt_off == 1u && g_cap[0].dst_idx == 0u && g_cap[0].d1 == 48u, "muted source 0 flushed immediately");
    ul_lmid_get_status(&st);
    CHECK(st.active_notes_count == 10u, "10 remaining active notes");

    /* Solo source 1 -> immediate NoteOff for the other 9 active sources! */
    cap_reset();
    CHECK(ul_lmid_set_route(1u, UL_LMID_DST_TRK, 1u, 0u, 1u, 0, 1u) == 0, "solo source 1");
    CHECK(g_cnt_off == 9u, "all 9 non-soloed active sources flushed immediately");
    ul_lmid_get_status(&st);
    CHECK(st.active_notes_count == 1u, "only soloed source 1 active");

    /* Unsolo & test transpose +12 on source 1 from start */
    ul_lmid_stop();
    ul_lmid_set_route(0u, UL_LMID_DST_TRK, 0u, 0u, 0u, 0, 0u);
    ul_lmid_set_route(1u, UL_LMID_DST_TRK, 1u, 0u, 0u, 12, 1u);
    cap_reset();
    ul_lmid_play();
    ul_lmid_process_block(sr, 256u, &g_test_sink);
    int found_transposed = 0;
    for (uint32_t i = 0u; i < g_cap_n; i++) {
        if (g_cap[i].kind == 1u && g_cap[i].dst_idx == 1u && g_cap[i].d1 == (49u + 12u))
            found_transposed = 1;
    }
    CHECK(found_transposed, "source 1 transpose +12 applied to NoteOn");

    ul_lmid_unload();
    sb_free(&b);
}

/* ------------------------ Test F: EXTRACT A-B -> STEP -------------------- */

static void test_extract_ab_to_step(void)
{
    smf_buf_t b;
    step_t steps[1024];
    uint16_t slen = 0u, nnotes = 0u;
    uint32_t lp;

    printf("Test F: EXTRACT A-B -> STEP (bars 2..5 + 1024-step span)...\n");
    sb_init(&b);
    sb_push_bytes(&b, "MThd", 4u);
    sb_be32(&b, 6u);
    sb_be16(&b, 1u);
    sb_be16(&b, 3u);
    sb_be16(&b, 480u); /* 1/16 step = 120 ticks, 1 bar = 1920 ticks = 16 steps */

    lp = sb_begin_mtrk(&b);
    sb_meta_timesig(&b, 0u, 4u, 2u);
    sb_meta_tempo(&b, 0u, 500000u);
    sb_end_mtrk(&b, lp, 64u * 1920u);

    /* Track 1 (source 0): Melodic chord in bar 2 (tick 3840) + long tied note in bar 3 (tick 5760, dur 480 ticks = 4 steps) */
    lp = sb_begin_mtrk(&b);
    sb_meta_name(&b, 0u, "Keys");
    /* Bar 0 decoy note (should NOT appear in bars 2..5 extract) */
    sb_note_on(&b, 0u, 0u, 36u, 90u);
    sb_note_off(&b, 120u, 0u, 36u);
    /* Bar 2 step 0 (tick 3840): 3-note chord C4, E4, G4 vel 120 (accent!) */
    sb_note_on(&b, 3840u - 120u, 0u, 67u, 120u); /* intentionally unsorted G4, C4, E4 */
    sb_note_on(&b, 0u, 0u, 60u, 115u);
    sb_note_on(&b, 0u, 0u, 64u, 118u);
    sb_note_off(&b, 120u, 0u, 67u);
    sb_note_off(&b, 0u, 0u, 60u);
    sb_note_off(&b, 0u, 0u, 64u);
    /* Bar 3 step 0 (tick 5760): sustained F4 for 4 16th steps (480 ticks) => ST_NOTE + 3x ST_TIE */
    sb_note_on(&b, 1920u - 120u, 0u, 65u, 92u);
    sb_note_off(&b, 480u, 0u, 65u);
    /* Bar 5 decoy note (tick 9600, excluded from [2, 5)) */
    sb_note_on(&b, 9600u - (5760u + 480u), 0u, 79u, 100u);
    sb_note_off(&b, 120u, 0u, 79u);
    /* Bar 60 note for 64-bar extract check */
    sb_note_on(&b, 60u * 1920u - (9600u + 120u), 0u, 72u, 100u);
    sb_note_off(&b, 120u, 0u, 72u);
    sb_end_mtrk(&b, lp, 0u);

    /* Track 2 (source 1): Drums on ch 9 in bar 2 */
    lp = sb_begin_mtrk(&b);
    sb_meta_name(&b, 0u, "Kit");
    sb_note_on(&b, 3840u, 9u, 36u, 120u); /* Kick at step 0 */
    sb_note_on(&b, 0u, 9u, 42u, 85u);     /* CHH at step 0 */
    sb_note_off(&b, 120u, 9u, 36u);
    sb_note_off(&b, 0u, 9u, 42u);
    sb_end_mtrk(&b, lp, 0u);

    ul_lmid_init();
    CHECK(ul_lmid_load(b.data, b.len) == 0, "load extract test SMF");

    /* Extract bars 2..5 (3 bars = 48 steps) from source 0 */
    CHECK(ul_lmid_extract_to_steps(0u, 2u, 5u, steps, 512u, 2u, &slen, &nnotes) == 0,
          "extract bars 2..5 succeeds");
    CHECK(slen == 48u, "3 bars at 1/16 = 48 steps");
    CHECK(nnotes == 4u, "4 notes in bars 2..5 (3 chord + 1 held)");
    CHECK(steps[0].time == ST_NOTE && steps[0].n == 3u, "step 0 has 3-note chord");
    CHECK(steps[0].note[0] == 60u && steps[0].note[1] == 64u && steps[0].note[2] == 67u,
          "chord notes sorted ascending (60, 64, 67)");
    CHECK((steps[0].flags & SF_ACCENT) != 0u && step_vel(&steps[0]) == 120u,
          "accent and max velocity preserved");
    CHECK(steps[16].time == ST_NOTE && steps[16].note[0] == 65u, "bar 3 step 0 has F4");
    CHECK(steps[17].time == ST_TIE && steps[18].time == ST_TIE && steps[19].time == ST_TIE,
          "480-tick F4 extended with 3 ST_TIE steps");
    CHECK(steps[20].time == ST_REST, "step 20 returns to ST_REST");

    /* Extract drums bars 2..3 */
    CHECK(ul_lmid_extract_to_steps(1u, 2u, 3u, steps, 512u, 2u, &slen, &nnotes) == 0,
          "extract drum bar 2..3 succeeds");
    CHECK(slen == 16u && nnotes == 2u, "drum bar 2..3 has 16 steps and 2 hits");
    CHECK(steps[0].time == ST_NOTE && (steps[0].hit & 1u) && (steps[0].hit & 4u),
          "drum kick (lane 0) and CHH (lane 2) mapped to hit mask");
    CHECK((steps[0].acc & 1u) != 0u && (steps[0].acc & 4u) == 0u, "kick accented, CHH unaccented");

    /* Extract 64 bars (1024 steps) to verify full 1024-step extraction capacity */
    CHECK(ul_lmid_extract_to_steps(0u, 0u, 64u, steps, 1024u, 2u, &slen, &nnotes) == 0,
          "extract 64 bars (1024 steps) succeeds");
    CHECK(slen == 1024u, "slen == 1024 steps");
    CHECK(steps[60u * 16u].time == ST_NOTE && steps[60u * 16u].note[0] == 72u,
          "bar 60 note lands at step 960 inside 1024-step extract");

    ul_lmid_unload();
    sb_free(&b);
}

/* ------------------------ Test G: Chunked Upload & ED_CRV op 92 ---------- */

static uint32_t g_cb_apply_calls = 0u;
static uint16_t g_cb_slen = 0u, g_cb_notes = 0u;

static void test_step_apply_cb(uint32_t dst_trk, const step_t *steps, uint16_t slen, uint16_t nnotes, uint32_t qdiv)
{
    (void)dst_trk; (void)steps; (void)qdiv;
    g_cb_apply_calls++;
    g_cb_slen = slen;
    g_cb_notes = nnotes;
}

static uint32_t pack7(const uint8_t *in, uint32_t n, uint8_t *out)
{
    uint32_t pos = 0u, out_n = 0u;
    while (pos < n) {
        uint32_t grp = (n - pos) > 7u ? 7u : (n - pos);
        uint8_t mask = 0u;
        uint32_t j;
        for (j = 0u; j < grp; j++)
            mask |= (uint8_t)(((in[pos + j] >> 7) & 1u) << j);
        out[out_n++] = mask;
        for (j = 0u; j < grp; j++)
            out[out_n++] = (uint8_t)(in[pos + j] & 0x7Fu);
        pos += grp;
    }
    return out_n;
}

static void test_upload_and_crv_op92(void)
{
    smf_buf_t b;
    uint32_t lp, off, seq;
    uint8_t cmd[320];

    printf("Test G: Chunked upload & ED_CRV op 92 subops 0..8...\n");
    sb_init(&b);
    sb_push_bytes(&b, "MThd", 4u);
    sb_be32(&b, 6u);
    sb_be16(&b, 1u);
    sb_be16(&b, 2u);
    sb_be16(&b, 480u);

    lp = sb_begin_mtrk(&b);
    sb_meta_tempo(&b, 0u, 500000u);
    sb_end_mtrk(&b, lp, 4u * 1920u);

    lp = sb_begin_mtrk(&b);
    sb_meta_name(&b, 0u, "CrvBass");
    sb_prog(&b, 0u, 0u, 38u);
    sb_note_on(&b, 0u, 0u, 40u, 110u);
    sb_note_off(&b, 480u, 0u, 40u);
    sb_note_on(&b, 1440u, 0u, 43u, 100u);
    sb_note_off(&b, 480u, 0u, 43u);
    sb_end_mtrk(&b, lp, 0u);

    ul_lmid_init();
    ul_lmid_set_step_apply_cb(test_step_apply_cb);

    /* sub 6 act 0: upload_begin */
    g_crv_len = 0u;
    cmd[0] = 92u; cmd[1] = 6u; cmd[2] = 0u;
    cmd[3] = (uint8_t)(b.len & 0x7Fu);
    cmd[4] = (uint8_t)((b.len >> 7) & 0x7Fu);
    cmd[5] = (uint8_t)((b.len >> 14) & 0x7Fu);
    cmd[6] = (uint8_t)((b.len >> 21) & 0x7Fu);
    CHECK(ul_lmid_crv_handle(cmd, 7u, crv_emit_b) == 1, "crv sub 6 begin handled");
    CHECK(g_crv_len == 4u && g_crv_buf[3] == 0u, "upload_begin rc == 0");

    /* sub 6 act 1: upload_chunk in 37-byte chunks */
    off = 0u; seq = 0u;
    while (off < b.len) {
        uint32_t rlen = (b.len - off) > 37u ? 37u : (b.len - off);
        uint32_t plen;
        cmd[0] = 92u; cmd[1] = 6u; cmd[2] = 1u;
        cmd[3] = (uint8_t)(seq & 0x7Fu);
        cmd[4] = (uint8_t)((seq >> 7) & 0x7Fu);
        cmd[5] = (uint8_t)(rlen & 0x7Fu);
        cmd[6] = (uint8_t)((rlen >> 7) & 0x7Fu);
        plen = pack7(b.data + off, rlen, cmd + 7u);
        g_crv_len = 0u;
        CHECK(ul_lmid_crv_handle(cmd, 7u + plen, crv_emit_b) == 1, "crv sub 6 chunk handled");
        CHECK(g_crv_buf[3] == 0u, "upload_chunk rc == 0");
        off += rlen;
        seq++;
    }

    /* sub 6 act 2: upload_commit */
    g_crv_len = 0u;
    cmd[0] = 92u; cmd[1] = 6u; cmd[2] = 2u;
    CHECK(ul_lmid_crv_handle(cmd, 3u, crv_emit_b) == 1, "crv sub 6 commit handled");
    CHECK(g_crv_buf[3] == 0u && g_crv_buf[4] == 1u, "upload_commit rc == 0, 1 source");

    /* sub 0: get_status */
    g_crv_len = 0u;
    cmd[0] = 92u; cmd[1] = 0u;
    ul_lmid_crv_handle(cmd, 2u, crv_emit_b);
    CHECK(g_crv_buf[0] == 92u && g_crv_buf[1] == 0u && g_crv_buf[2] == 1u, "crv sub 0 reports loaded == 1");
    for (uint32_t i = 0u; i < g_crv_len; i++) CHECK(g_crv_buf[i] <= 0x7Fu, "sub 0 7-bit clean");

    /* sub 5: get_track_info */
    g_crv_len = 0u;
    cmd[0] = 92u; cmd[1] = 5u; cmd[2] = 0u;
    ul_lmid_crv_handle(cmd, 3u, crv_emit_b);
    CHECK(g_crv_buf[2] == 0u && g_crv_buf[4] == 1u && g_crv_buf[11] == 38u,
          "crv sub 5 returns used=1, prog=38");

    /* sub 1: transport play/pause/stop */
    g_crv_len = 0u; cmd[0] = 92u; cmd[1] = 1u; cmd[2] = 1u;
    ul_lmid_crv_handle(cmd, 3u, crv_emit_b);
    CHECK(g_crv_buf[2] == 0u && g_crv_buf[3] == UL_LMID_PLAYING, "crv transport play");

    /* sub 2: seek_bar */
    g_crv_len = 0u; cmd[0] = 92u; cmd[1] = 2u; cmd[2] = 1u; cmd[3] = 0u;
    ul_lmid_crv_handle(cmd, 4u, crv_emit_b);
    CHECK(g_crv_buf[2] == 0u && g_crv_buf[3] == 1u, "crv seek_bar 1");

    /* sub 3: set_loop */
    g_crv_len = 0u; cmd[0] = 92u; cmd[1] = 3u; cmd[2] = 1u;
    cmd[3] = 0u; cmd[4] = 0u; cmd[5] = 2u; cmd[6] = 0u;
    ul_lmid_crv_handle(cmd, 7u, crv_emit_b);
    CHECK(g_crv_buf[2] == 0u && g_crv_buf[3] == 1u && g_crv_buf[6] == 2u, "crv set_loop [0..2)");

    /* sub 4: set_route */
    g_crv_len = 0u; cmd[0] = 92u; cmd[1] = 4u;
    cmd[2] = 0u; cmd[3] = UL_LMID_DST_TRK; cmd[4] = 3u; cmd[5] = 0u; cmd[6] = 0u; cmd[7] = 24u; cmd[8] = 0u;
    ul_lmid_crv_handle(cmd, 9u, crv_emit_b);
    CHECK(g_crv_buf[2] == 0u, "crv set_route rc == 0");

    /* sub 7: extract_ab_to_step */
    g_crv_len = 0u; cmd[0] = 92u; cmd[1] = 7u;
    cmd[2] = 0u; cmd[3] = 0u; cmd[4] = 0u; cmd[5] = 2u; cmd[6] = 0u; cmd[7] = 3u; cmd[8] = 2u;
    ul_lmid_crv_handle(cmd, 9u, crv_emit_b);
    CHECK(g_crv_buf[2] == 0u && g_cb_apply_calls == 1u && g_cb_slen == 32u && g_cb_notes == 2u,
          "crv extract_ab_to_step invokes callback with 32 steps & 2 notes");

    /* sub 8: unload */
    g_crv_len = 0u; cmd[0] = 92u; cmd[1] = 8u;
    ul_lmid_crv_handle(cmd, 2u, crv_emit_b);
    CHECK(g_crv_buf[2] == 0u, "crv unload rc == 0");

    sb_free(&b);
}

/* ------------------------ Test H: Type 0 Split, SMPTE, Sink & Errors ---- */

static void test_type0_smpte_sink_and_errors(void)
{
    smf_buf_t b;
    ul_lmid_status_t st;
    ul_lmid_source_t s0, s1;
    uint32_t lp;

    printf("Test H: SMF Type 0 channel split, SMPTE division, set_sink & error guards...\n");

    /* Invalid SMF rejections */
    ul_lmid_init();
    CHECK(ul_lmid_load(NULL, 0u) < 0, "NULL buffer rejected");
    {
        const uint8_t bad[14] = { 'B', 'A', 'D', '!', 0,0,0,6, 0,0, 0,1, 1,0 };
        CHECK(ul_lmid_load(bad, sizeof(bad)) < 0, "non-MThd rejected");
    }

    /* SMF Type 0 with 3 channels (ch 0, ch 2, ch 9 drums) + SMPTE 25fps * 40tpf = 1000 ticks/sec */
    sb_init(&b);
    sb_push_bytes(&b, "MThd", 4u);
    sb_be32(&b, 6u);
    sb_be16(&b, 0u);     /* Type 0 */
    sb_be16(&b, 1u);     /* 1 MTrk */
    sb_be16(&b, 0xE728u); /* -25 (0xE7) fps, 40 tpf => 1000 ticks/sec */

    lp = sb_begin_mtrk(&b);
    sb_meta_name(&b, 0u, "Type0Song");
    sb_prog(&b, 0u, 0u, 1u);
    sb_prog(&b, 0u, 2u, 33u);
    sb_note_on(&b, 0u, 0u, 60u, 100u);
    sb_note_on(&b, 0u, 2u, 48u, 100u);
    sb_note_on(&b, 0u, 9u, 36u, 110u);
    sb_note_off(&b, 1000u, 0u, 60u);
    sb_note_off(&b, 0u, 2u, 48u);
    sb_note_off(&b, 0u, 9u, 36u);
    sb_end_mtrk(&b, lp, 0u);

    CHECK(ul_lmid_load(b.data, b.len) == 0, "load Type 0 SMPTE SMF");
    ul_lmid_get_status(&st);
    CHECK(st.format == 0u && st.num_sources == 3u, "Type 0 split into 3 logical sources");
    CHECK(ul_lmid_get_source(0u, &s0) == 0 && ul_lmid_get_source(2u, &s1) == 0, "sources accessible");
    CHECK(s1.is_drum == 1u, "ch 9 flagged as drum");

    /* Register sink via ul_lmid_set_sink, pass NULL sink to process_block, advance 0.5s (500 ticks) */
    cap_reset();
    ul_lmid_set_sink(&g_test_sink);
    ul_lmid_play();
    ul_lmid_process_block(48000u, 24000u, NULL);
    ul_lmid_get_status(&st);
    CHECK(st.cur_tick >= 499u && st.cur_tick <= 501u, "SMPTE 1000 ticks/sec advanced 500 ticks in 0.5s");
    CHECK(g_cnt_on == 3u && st.active_notes_count == 3u, "3 active notes via cached sink");

    ul_lmid_stop();
    CHECK(g_cnt_off == 3u, "stop flushed all 3 active notes via cached sink");
    ul_lmid_set_sink(NULL);
    ul_lmid_unload();
    sb_free(&b);
}

int main(void)
{
    test_long_song_no_truncation();
    test_expressive_and_overlapping_notes();
    test_mid_song_tempo_change();
    test_seek_and_loop_no_stuck_notes();
    test_routing_mute_solo_and_gm_bus();
    test_extract_ab_to_step();
    test_upload_and_crv_op92();
    test_type0_smpte_sink_and_errors();

    if (g_failures == 0) {
        printf("\nALL LINEAR MIDI ENGINE TESTS PASSED (0 failures)\n");
        return 0;
    }
    printf("\nLINEAR MIDI ENGINE TESTS FAILED: %d failure(s)\n", g_failures);
    return 1;
}
