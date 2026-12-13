/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Native Standard MIDI File (.mid, SMF Type 0 & Type 1) parser, smart 4-track
 * importer (1, 4, and 7+ tracks), and bidirectional exporter for Felucca Unleashed.
 * Zero dynamic allocation (uses static .pool working buffers).
 */
#ifndef UNLEASHED_UL_MIDI_FILE_H
#define UNLEASHED_UL_MIDI_FILE_H

#include <stdint.h>

#define UL_SMF_MAX_TRK      16u
#define UL_SMF_MAX_EV       4096u
#define UL_SMF_MAX_OUT_EV   8192u
#define UL_SMF_NAME_LEN     24u
#define UL_SMF_PPQN_DEFAULT 480u
#define UL_SMF_SYX_CAP      (128u * 1024u)

typedef enum {
    UL_SMF_STRAT_AUTO        = 0, /* 1-trk, Type 0 ch split, 2-4 1:1, >4 Smart Fold */
    UL_SMF_STRAT_EXACT4      = 1, /* Direct 1:1 virtual tracks 0..3 -> T1..T4 */
    UL_SMF_STRAT_MERGE_ROLE  = 2, /* Role fold: Bass->T1, Chords->T2, Lead->T3, Drum->T4 */
    UL_SMF_STRAT_HYBRID_16CH = 3  /* Top 4 tracks -> T1..T4; remaining active channels -> 16-ch GM Bus */
} ul_smf_strat_t;

typedef enum {
    UL_SMF_ROLE_NONE  = 0,
    UL_SMF_ROLE_BASS  = 1,
    UL_SMF_ROLE_CHORD = 2,
    UL_SMF_ROLE_LEAD  = 3,
    UL_SMF_ROLE_DRUM  = 4
} ul_smf_role_t;

typedef struct {
    uint8_t strat;          /* ul_smf_strat_t */
    uint8_t assign_engines; /* 1 = map GM Program -> Felucca engine/preset */
    uint8_t target_trk;     /* 0..3 for 1-track import, or 0xFF = auto/song.sel */
    uint8_t quant_div;      /* 0=1/4, 1=1/8, 2=1/16 (default), 3=1/32 */
    uint8_t split_long;     /* 1 = split >NSTEP (1024) steps into proj_slot[] + chain_config */
    uint8_t clear_unused;   /* 1 = clear unmapped tracks */
} ul_smf_import_opts_t;

typedef struct {
    uint16_t format;        /* 0 or 1 */
    uint16_t raw_tracks;    /* MTrk chunks in file */
    uint16_t eff_tracks;    /* effective virtual tracks after Type 0 split */
    uint16_t ppqn;
    uint16_t bpm;           /* clamped 40..240 */
    uint32_t bpm_x10;       /* 400..2400 */
    uint8_t  ts_num;
    uint8_t  ts_den;
    uint32_t total_steps;
    uint16_t imported_steps[NTRK];
    uint16_t imported_notes[NTRK];
    uint8_t  trk_role[NTRK];   /* ul_smf_role_t assigned to T1..T8 */
    uint8_t  chain_sections;/* > 0 if split into Song Chain */
    uint8_t  truncated;     /* 1 if events or steps hit capacity */
    uint16_t gm_ch_mask;    /* 16-bit mask of MIDI channels armed on ul_gm_bus */
    uint8_t  gm_channels;   /* count of active GM backing bus channels */
} ul_smf_info_t;

typedef struct {
    uint8_t  format;              /* 1 = SMF Type 1 (default), 0 = SMF Type 0 */
    uint8_t  scope;               /* 0 = active pattern (T1..T4), 1 = SONG Chain */
    uint16_t ppqn;                /* 0 -> UL_SMF_PPQN_DEFAULT (480) */
    uint8_t  include_swing_nudge; /* 1 = emit swing & nudge timing offsets */
    uint8_t  include_ratchet;     /* 1 = emit SF_RATCH sub-step triggers */
} ul_smf_export_opts_t;

typedef struct {
    uint32_t bytes;
    uint32_t crc32;
    uint16_t mtrk_count;
    uint16_t total_steps;
    uint16_t bars;
    uint16_t bpm;
} ul_smf_export_info_t;

static void ul_smf_import_defaults(ul_smf_import_opts_t *o);
static void ul_smf_export_defaults(ul_smf_export_opts_t *o);
static void ul_smf_gm_to_engine(uint8_t gm_prog, uint8_t is_drum, uint8_t *out_eng, uint8_t *out_preset);
static uint8_t ul_smf_engine_to_gm(uint8_t eng, uint8_t preset);
static int ul_smf_import(const uint8_t *buf, uint32_t len, const ul_smf_import_opts_t *opts, ul_smf_info_t *out_info);
static uint32_t ul_smf_export(uint8_t *dst, uint32_t cap, const ul_smf_export_opts_t *opts, ul_smf_export_info_t *out_info);

#endif /* UNLEASHED_UL_MIDI_FILE_H */
