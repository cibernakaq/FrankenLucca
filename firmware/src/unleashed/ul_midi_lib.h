/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Portable MIDI Library Manager (v5.32):
 *   - Up to 64 scanned songs under /data/midi/ (non-destructive linear playback)
 *   - 8 named playlists (List 0 = virtual ALL, Lists 1..7 = editable user playlists
 *     persisted as /data/midi/_lists.flm)
 *   - Per-song track -> Engine/Preset map persisted as /data/midi/<song>.fmr
 *   - Transport controls (PLAY / PAUSE / STOP / LOOP / AUTO-NEXT / PREV / NEXT)
 *   - On-demand export to the 1024-step sequencer (ALL or BAR A..B, 1/4..1/32)
 *   - Native Core UI pages inside FAM_SEQ: MIDI LIB, MIDI MIX, MIDI>SEQ
 * Zero Android/JNI/Windows headers.
 */
#ifndef UNLEASHED_UL_MIDI_LIB_H
#define UNLEASHED_UL_MIDI_LIB_H

#include <stdint.h>

#define UL_MLIB_MAX_SONGS   256u
#define UL_MLIB_NONE        0xFFFFu
#define UL_MLIB_MAX_LISTS   8u
#define UL_MLIB_LIST_CAP    32u
#define UL_MLIB_MAX_SRC     16u
#define UL_MLIB_NAME_LEN    64u
#define UL_MLIB_LNAME_LEN   16u

typedef struct {
    char     name[UL_MLIB_LNAME_LEN];
    uint8_t  count;
    uint16_t items[UL_MLIB_LIST_CAP]; /* indices into mlib.songs[] */
} ul_mlib_list_t;

typedef struct {
    uint8_t  dst_mode;  /* 0=TRK, 1=GM, 2=OFF */
    uint8_t  dst_idx;   /* 0..7 (TRK) or 0..15 (GM) */
    uint8_t  engine;    /* 0..96 */
    uint8_t  preset;    /* 0..255 */
    uint8_t  mute;      /* 0/1 */
    uint8_t  solo;      /* 0/1 */
    int8_t   transpose; /* -24..+24 */
    uint8_t  valid;     /* 1 = explicitly mapped */
    uint8_t  custom_patch; /* v5.42: 1 = user explicitly chose engine/preset via MIDI MIX / op 92 sub 23 */
} ul_mlib_map_entry_t;

typedef struct {
    uint16_t song_count;
    char     songs[UL_MLIB_MAX_SONGS][UL_MLIB_NAME_LEN];
    uint8_t  cur_list;     /* 0 = ALL, 1..7 = user playlist */
    uint16_t cur_pos;      /* cursor inside active playlist */
    uint16_t list_scroll;  /* v5.45: independent scroll top row for MIDI LIB */
    uint16_t loaded_song;  /* UL_MLIB_NONE (0xFFFF) = none */
    uint32_t last_fs1_ver; /* v5.45: tracks fs1.ui_ver for full add+delete rebuild */
    uint8_t  auto_next;    /* 0/1 advance to next song when playback reaches end */
    uint8_t  ui_src;       /* selected source 0..15 in MIDI MIX */
    uint8_t  ui_op;        /* cursor for K4 action in MIDI LIB */
    uint8_t  exp_qdiv;     /* 0=1/4, 1=1/8, 2=1/16, 3=1/32 */
    uint8_t  solo_multi;   /* v5.41: 0=EXCLUSIVE SOLO (default), 1=MULTI-SOLO */
    uint8_t  play_on_load; /* v5.41: auto-start linear player once fs1 read completes */
    uint8_t  export_on_load; /* v5.42: auto-import ALL tracks to STEP once fs1 read completes */
    uint8_t  exp_mode;     /* v5.42: 0=ACTIVE (mute/solo), 1=ALL, 2=SELECTED->TSEL */
    uint8_t  src_scroll;   /* v5.41: scroll offset for MIDI MIX 16-source table */
    uint16_t exp_start_bar;
    uint16_t exp_end_bar;
    ul_mlib_list_t lists[UL_MLIB_MAX_LISTS];
    ul_mlib_map_entry_t map[UL_MLIB_MAX_SRC];
    uint8_t  inited;
} ul_mlib_state_t;

static ul_mlib_state_t ul_mlib;

static void ul_mlib_init(void);
static int  ul_mlib_add_song(const char *name);
static uint32_t ul_mlib_list_len(uint32_t list_idx);
static int  ul_mlib_list_song_idx(uint32_t list_idx, uint32_t pos);
static int  ul_mlib_list_add(uint32_t list_idx, uint16_t song_idx);
static int  ul_mlib_list_remove(uint32_t list_idx, uint32_t pos);
static int  ul_mlib_list_move(uint32_t list_idx, uint32_t pos, int delta);
static int  ul_mlib_list_rename(uint32_t list_idx, const char *name);
static uint32_t ul_mlib_serialize_lists(char *dst, uint32_t cap);
static int  ul_mlib_parse_lists(const char *src, uint32_t len);
static uint32_t ul_mlib_serialize_map(char *dst, uint32_t cap);
static int  ul_mlib_parse_map(const char *src, uint32_t len);
static void ul_mlib_set_map_entry(uint32_t src, uint8_t dst_mode, uint8_t dst_idx,
                                  uint8_t engine, uint8_t preset, uint8_t mute,
                                  uint8_t solo, int8_t transpose);
static uint32_t ul_mlib_export_to_seq_ex(uint32_t start_bar, uint32_t end_bar, uint32_t qdiv, uint32_t mode);
static uint32_t ul_mlib_split_to_song_chain(uint32_t qdiv, uint32_t mode);
static int  ul_mlib_is_playing(void);
static int  ul_mlib_is_paused(void);
static void ul_mlib_transport_btn(uint32_t action);

#endif /* UNLEASHED_UL_MIDI_LIB_H */
