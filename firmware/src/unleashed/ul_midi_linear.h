/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Linear MIDI Track Engine (Core C Step 3 / T3-C):
 *   - Dynamic-heap SMF Type 0 / Type 1 parser & chronological event stream
 *     (unlimited length, zero 512/1024-step truncation)
 *   - Sample-accurate mid-song Tempo Map (0xFF 0x51) & Time Signature Map (0xFF 0x58)
 *   - Full expressive MIDI stream: Note On/Off, CC (CC1/7/11/64 + passthrough),
 *     Pitch Bend (14-bit), Channel Aftertouch, Poly Aftertouch, Program Change
 *   - 16 logical sources routed independently to T1..T8, GM BUS, or OFF
 *     with Mute/Solo, Transpose, Channel Remap, and zero-stuck-note tracking
 *   - EXTRACT A-B -> STEP quantizer & ED_CRV op 92 handler
 */
#ifndef UNLEASHED_UL_MIDI_LINEAR_H
#define UNLEASHED_UL_MIDI_LINEAR_H

#include <stdint.h>

#define UL_LMID_MAX_SOURCES  16u
#define UL_LMID_NAME_LEN     24u
#define UL_LMID_PPQN_DEFAULT 480u
#define UL_LMID_MAX_TRK      8u

/* Standalone compatibility when compiled outside core.h */
#ifndef SF_ACCENT
enum { ST_NOTE = 0, ST_TIE = 1, ST_REST = 2 };
#define SF_ACCENT     1u
#define SF_SLIDE      2u
#define SF_RATCH_SH   3u
#define SF_RATCH      (3u << SF_RATCH_SH)
#define NLANE         8
#define STEP_VEL_MASK 0x7Fu
#define STEP_RATCH_HI 0x80u
#define NUDGE_DIV     16
#define SF_NUDGE      (4u | 0xE0u)

typedef struct {
    uint8_t note[4];
    uint8_t n;
    uint8_t time;
    uint8_t flags;
    uint8_t vel;
    uint8_t hit;
    uint8_t acc;
    uint8_t probability;
} step_t;

static inline uint32_t step_vel(const step_t *s) { return (uint32_t)(s->vel & STEP_VEL_MASK); }
static inline void step_set_vel(step_t *s, uint32_t v)
{
    s->vel = (uint8_t)((s->vel & STEP_RATCH_HI) | (v & STEP_VEL_MASK));
}
static inline void step_set_ratchet(step_t *s, uint32_t hits)
{
    uint32_t r = hits < 1u ? 0u : hits > 8u ? 7u : hits - 1u;
    s->flags = (uint8_t)((s->flags & ~SF_RATCH) | ((r & 3u) << SF_RATCH_SH));
    s->vel = (uint8_t)((s->vel & STEP_VEL_MASK) | ((r & 4u) ? STEP_RATCH_HI : 0u));
}
static inline void step_set_nudge(step_t *s, int32_t v)
{
    uint32_t u = (uint32_t)(v < -8 ? -8 : v > 7 ? 7 : v) & 15u;
    s->flags = (uint8_t)((s->flags & ~SF_NUDGE) | ((u & 7u) << 5) | ((u >> 1) & 4u));
}
#endif /* !SF_ACCENT */

typedef enum {
    UL_LMID_DST_TRK = 0, /* Synth tracks T1..T8 (dst_idx 0..7) */
    UL_LMID_DST_GM  = 1, /* 16-ch General MIDI Backing Bus (dst_idx 0..15) */
    UL_LMID_DST_OFF = 2  /* Source disabled / unrouted */
} ul_lmid_dst_mode_t;

typedef enum {
    UL_LMID_STOPPED = 0,
    UL_LMID_PLAYING = 1,
    UL_LMID_PAUSED  = 2
} ul_lmid_transport_t;

typedef enum {
    UL_LMID_EV_NOTE_OFF   = 0,
    UL_LMID_EV_NOTE_ON    = 1,
    UL_LMID_EV_CC         = 2,
    UL_LMID_EV_PROGRAM    = 3,
    UL_LMID_EV_POLY_AT    = 4,
    UL_LMID_EV_CH_AT      = 5,
    UL_LMID_EV_PITCH_BEND = 6
} ul_lmid_ev_type_t;

typedef struct {
    uint32_t tick;
    uint32_t seq_id;   /* Parse order tie-breaker for deterministic stable sort */
    uint8_t  type;     /* ul_lmid_ev_type_t */
    uint8_t  src_idx;  /* Logical source 0..15 */
    uint8_t  ch;       /* Original MIDI channel 0..15 */
    uint8_t  sort_ord; /* 0=Program, 1=CC/Bend/AT, 2=NoteOff, 3=NoteOn, 4=SameTickOff */
    uint8_t  d1;       /* Note / CC# / Program / Channel pressure */
    uint8_t  d2;       /* Velocity / CC value / Poly AT pressure */
    uint16_t val14;    /* 14-bit Pitch Bend (0..16383, center 8192) */
} ul_lmid_ev_t;

typedef struct {
    uint32_t tick;
    uint32_t us_per_quarter;
    double   start_sec;
} ul_lmid_tempo_pt_t;

typedef struct {
    uint32_t tick;
    uint8_t  num;
    uint8_t  den;
    uint32_t start_bar;
} ul_lmid_timesig_pt_t;

typedef struct {
    uint8_t  used;
    uint8_t  dst_mode;   /* ul_lmid_dst_mode_t */
    uint8_t  dst_idx;    /* 0..7 (TRK) or 0..15 (GM) */
    uint8_t  mute;       /* 0/1 */
    uint8_t  solo;       /* 0/1 */
    int8_t   transpose;  /* -24..+24 semitones */
    uint8_t  ch_remap;   /* 0..15 */
    uint8_t  program;    /* 0..127, 0xFF = unset */
    uint8_t  is_drum;    /* 0/1 */
    uint8_t  primary_ch; /* 0..15 */
    uint16_t ch_mask;    /* Bitmask of raw MIDI channels seen on source */
    uint32_t note_count; /* Total Note-On events in source */
    char     name[UL_LMID_NAME_LEN];
} ul_lmid_source_t;

typedef struct {
    void (*note_on)(uint8_t dst_mode, uint8_t dst_idx, uint8_t ch, uint8_t note, uint8_t vel);
    void (*note_off)(uint8_t dst_mode, uint8_t dst_idx, uint8_t ch, uint8_t note);
    void (*cc)(uint8_t dst_mode, uint8_t dst_idx, uint8_t ch, uint8_t cc, uint8_t val);
    void (*pitch_bend)(uint8_t dst_mode, uint8_t dst_idx, uint8_t ch, uint16_t val14);
    void (*aftertouch)(uint8_t dst_mode, uint8_t dst_idx, uint8_t ch, uint8_t pressure);
    void (*poly_at)(uint8_t dst_mode, uint8_t dst_idx, uint8_t ch, uint8_t note, uint8_t pressure);
    void (*program)(uint8_t dst_mode, uint8_t dst_idx, uint8_t ch, uint8_t prog);
} ul_lmid_sink_t;

typedef struct {
    uint8_t  loaded;
    uint8_t  state;        /* ul_lmid_transport_t */
    uint8_t  format;       /* 0 or 1 */
    uint8_t  num_sources;  /* 0..16 */
    uint8_t  ts_num;
    uint8_t  ts_den;
    uint8_t  loop_enabled;
    uint8_t  oom;
    uint16_t ppqn;
    uint16_t raw_tracks;
    uint32_t cur_tick;
    uint32_t total_ticks;
    uint32_t cur_bar;
    uint32_t total_bars;
    uint32_t cur_beat;
    uint32_t loop_start_bar;
    uint32_t loop_end_bar;
    uint32_t loop_start_tick;
    uint32_t loop_end_tick;
    uint32_t cur_tempo_us;
    uint32_t cur_bpm_x10;
    uint32_t total_events;
    uint32_t ev_cursor;
    uint32_t active_notes_count;
} ul_lmid_status_t;

typedef void (*ul_lmid_step_apply_fn)(uint32_t dst_trk, const step_t *steps, uint16_t slen, uint16_t nnotes, uint32_t quant_div);

/* Lifecycle & loading */
static void ul_lmid_init(void);
static void ul_lmid_unload(void);
static int  ul_lmid_load(const uint8_t *data, uint32_t len);

/* Chunked dynamic upload staging */
static int  ul_lmid_upload_begin(uint32_t expected_bytes);
static int  ul_lmid_upload_chunk(uint32_t seq, const uint8_t *data, uint32_t len);
static int  ul_lmid_upload_commit(void);

/* Transport & loop control */
static void ul_lmid_set_sink(const ul_lmid_sink_t *sink);
static void ul_lmid_set_step_apply_cb(ul_lmid_step_apply_fn fn);
static void ul_lmid_play(void);
static void ul_lmid_pause(void);
static void ul_lmid_stop(void);
static void ul_lmid_seek_tick(uint32_t tick);
static void ul_lmid_seek_bar(uint32_t bar);
static void ul_lmid_set_loop(uint8_t enabled, uint32_t start_bar, uint32_t end_bar);

/* Source routing & mixer */
static int  ul_lmid_set_route(uint32_t src_idx, uint8_t dst_mode, uint8_t dst_idx,
                              uint8_t mute, uint8_t solo, int8_t transpose, uint8_t ch_remap);
static int  ul_lmid_get_source(uint32_t src_idx, ul_lmid_source_t *out);
static void ul_lmid_all_on(void);
static void ul_lmid_solo_exclusive(uint32_t src_idx);
static void ul_lmid_solo_multi_toggle(uint32_t src_idx);
static void ul_lmid_mute_all(void);
static void ul_lmid_unmute_all(void);
static uint16_t ul_lmid_activity_mask(void);

/* Real-time sample/block processing & status */
static void ul_lmid_process_block(uint32_t sample_rate, uint32_t nsamples, const ul_lmid_sink_t *sink);
static void ul_lmid_get_status(ul_lmid_status_t *out);

/* EXTRACT A-B -> STEP quantizer */
static int  ul_lmid_extract_to_steps(uint32_t src_idx, uint32_t start_bar, uint32_t end_bar,
                                     step_t *dst_steps, uint32_t max_steps, uint32_t quant_div,
                                     uint16_t *out_slen, uint16_t *out_notes);

/* ED_CRV op 92 handler */
static int  ul_lmid_crv_handle(const uint8_t *a, uint32_t n, void (*emit_b)(uint8_t));

#endif /* UNLEASHED_UL_MIDI_LINEAR_H */
